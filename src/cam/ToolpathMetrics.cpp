// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "cam/ToolpathMetrics.hpp"
#include "core/AppSettings.hpp"
#include <cmath>
#include <cstdio>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <vector>

namespace degmill::cam {

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

ToolpathMetrics ToolpathMetricsCalculator::calculateToolpathMetrics(
    const Toolpath& toolpath,
    double rapidRateMmMin,
    double timeMultiplier,
    const KinematicTimeOptions& kinematics
) {
    ToolpathMetrics metrics;
    const auto& pts = toolpath.points;
    if (pts.empty()) {
        return metrics;
    }

    const double validRapidRate = (rapidRateMmMin > 0.0) ? rapidRateMmMin : 10000.0;
    const double validMultiplier = (timeMultiplier > 0.0) ? timeMultiplier : 1.0;
    const double nominalFeedRate = (toolpath.feedRate > 0.0) ? toolpath.feedRate : 
                                   ((toolpath.tool.feedRate > 0.0) ? toolpath.tool.feedRate : 1500.0);
    const double nominalPlungeRate = (toolpath.plungeRate > 0.0) ? toolpath.plungeRate : 
                                     ((toolpath.tool.plungeRate > 0.0) ? toolpath.tool.plungeRate : 600.0);

    enum class SegKind { Rapid, Plunge, Feed };
    struct MotionSegment {
        SegKind kind{SegKind::Feed};
        double lengthMm{0.0};
        double nominalSpeedMmS{1.0};
        double entryUx{0.0}, entryUy{0.0}, entryUz{0.0};
        double exitUx{0.0}, exitUy{0.0}, exitUz{0.0};
        double effAccelMmS2{500.0};
    };

    const double accelX = std::max(1.0, kinematics.accelXMmS2);
    const double accelY = std::max(1.0, kinematics.accelYMmS2);
    const double accelZ = std::max(1.0, kinematics.accelZMmS2);
    auto computeEffectiveAccel = [accelX, accelY, accelZ](const MotionSegment& seg) noexcept -> double {
        const double cx = std::max(std::abs(seg.entryUx), std::abs(seg.exitUx));
        const double cy = std::max(std::abs(seg.entryUy), std::abs(seg.exitUy));
        const double cz = std::max(std::abs(seg.entryUz), std::abs(seg.exitUz));
        return std::min({
            accelX / std::max(cx, 1e-6),
            accelY / std::max(cy, 1e-6),
            accelZ / std::max(cz, 1e-6)
        });
    };

    std::vector<MotionSegment> segments;
    if (kinematics.enabled) {
        segments.reserve(pts.size() + 2);
    }

    auto pushLinearSegment = [&](SegKind kind, double dx, double dy, double dz, double d, double rateMmMin) {
        if (!kinematics.enabled) return;
        MotionSegment seg;
        seg.kind = kind;
        seg.lengthMm = d;
        seg.nominalSpeedMmS = std::max(0.01, rateMmMin / 60.0);
        seg.entryUx = dx / d;
        seg.entryUy = dy / d;
        seg.entryUz = dz / d;
        seg.exitUx = seg.entryUx;
        seg.exitUy = seg.entryUy;
        seg.exitUz = seg.entryUz;
        seg.effAccelMmS2 = computeEffectiveAccel(seg);
        segments.push_back(seg);
    };

    // Initial rapid move from Home (homeX, homeY, homeZ) to first point
    const double hdx = pts[0].x - toolpath.homeX;
    const double hdy = pts[0].y - toolpath.homeY;
    const double hdz = pts[0].z - toolpath.homeZ;
    const double hdist = std::sqrt(hdx * hdx + hdy * hdy + hdz * hdz);
    if (hdist > 1e-6) {
        metrics.rapidLength += hdist;
        if (kinematics.enabled) {
            pushLinearSegment(SegKind::Rapid, hdx, hdy, hdz, hdist, validRapidRate);
        } else {
            metrics.rapidTimeSeconds += (hdist / validRapidRate) * 60.0;
        }
    }

    for (size_t i = 1; i < pts.size(); ++i) {
        const auto& p0 = pts[i - 1];
        const auto& p1 = pts[i];

        const double dx = p1.x - p0.x;
        const double dy = p1.y - p0.y;
        const double dz = p1.z - p0.z;
        const double distSq = dx * dx + dy * dy + dz * dz;

        if (distSq < 1e-12) {
            continue;
        }

        if (p1.motion == postp::MotionType::Rapid) {
            const double d = std::sqrt(distSq);
            metrics.rapidLength += d;
            if (kinematics.enabled) {
                pushLinearSegment(SegKind::Rapid, dx, dy, dz, d, validRapidRate);
            } else {
                metrics.rapidTimeSeconds += (d / validRapidRate) * 60.0;
            }
        } else if (p1.motion == postp::MotionType::LinearFeed) {
            // Pure vertical plunge: no XY movement and moving downwards
            const double xyDistSq = dx * dx + dy * dy;
            if (xyDistSq < 1e-10 && dz < -1e-6) {
                const double d = std::abs(dz);
                metrics.plungeLength += d;
                const double rate = (nominalPlungeRate > 0.0) ? nominalPlungeRate : 
                                    ((p1.feedRate > 0.0) ? p1.feedRate : 600.0);
                if (kinematics.enabled) {
                    pushLinearSegment(SegKind::Plunge, dx, dy, dz, d, rate);
                } else {
                    metrics.plungeTimeSeconds += (d / rate) * 60.0;
                }
            } else {
                const double d = std::sqrt(distSq);
                metrics.feedCutLength += d;
                // If point has dedicated final pass or ramp feed, respect it; otherwise use nominal toolpath feed
                double rate = nominalFeedRate;
                if (toolpath.hasFinalPass && p1.feedRate > 0.0 && toolpath.finalPassFeedRate > 0.0 &&
                    std::abs(p1.feedRate - toolpath.finalPassFeedRate) < 1.0) {
                    rate = p1.feedRate;
                } else if (p1.feedRate > 0.0 && toolpath.feedRate <= 0.0) {
                    rate = p1.feedRate;
                }
                if (kinematics.enabled) {
                    pushLinearSegment(SegKind::Feed, dx, dy, dz, d, rate);
                } else {
                    metrics.feedTimeSeconds += (d / rate) * 60.0;
                }
            }
        } else if (p1.motion == postp::MotionType::ArcCW || p1.motion == postp::MotionType::ArcCCW) {
            // Arc center offset I, J is relative to p0
            const double cx = p0.x + p1.i;
            const double cy = p0.y + p1.j;
            const double r = std::sqrt(p1.i * p1.i + p1.j * p1.j);

            double d = 0.0;
            double dXY = 0.0;
            double startAngle = 0.0;
            double endAngle = 0.0;
            bool validArc = (r >= 1e-7);
            if (!validArc) {
                d = std::sqrt(distSq);
            } else {
                startAngle = std::atan2(-p1.j, -p1.i);
                endAngle = std::atan2(p1.y - cy, p1.x - cx);

                double sweep = 0.0;
                if (p1.motion == postp::MotionType::ArcCW) {
                    sweep = startAngle - endAngle;
                    while (sweep <= 0.0) sweep += 2.0 * M_PI;
                    while (sweep > 2.0 * M_PI) sweep -= 2.0 * M_PI;
                } else {
                    sweep = endAngle - startAngle;
                    while (sweep <= 0.0) sweep += 2.0 * M_PI;
                    while (sweep > 2.0 * M_PI) sweep -= 2.0 * M_PI;
                }

                dXY = r * sweep;
                d = std::sqrt(dXY * dXY + dz * dz);
            }

            metrics.feedCutLength += d;
            double rate = nominalFeedRate;
            if (toolpath.hasFinalPass && p1.feedRate > 0.0 && toolpath.finalPassFeedRate > 0.0 &&
                std::abs(p1.feedRate - toolpath.finalPassFeedRate) < 1.0) {
                rate = p1.feedRate;
            } else if (p1.feedRate > 0.0 && toolpath.feedRate <= 0.0) {
                rate = p1.feedRate;
            }
            if (kinematics.enabled) {
                if (validArc && d > 1e-9) {
                    const bool isCW = (p1.motion == postp::MotionType::ArcCW);
                    const double xyFrac = dXY / d;
                    const double zFrac = dz / d;
                    auto arcTangentX = [isCW](double ang) noexcept { return isCW ? std::sin(ang) : -std::sin(ang); };
                    auto arcTangentY = [isCW](double ang) noexcept { return isCW ? -std::cos(ang) : std::cos(ang); };
                    MotionSegment seg;
                    seg.kind = SegKind::Feed;
                    seg.lengthMm = d;
                    seg.nominalSpeedMmS = std::max(0.01, rate / 60.0);
                    seg.entryUx = arcTangentX(startAngle) * xyFrac;
                    seg.entryUy = arcTangentY(startAngle) * xyFrac;
                    seg.entryUz = zFrac;
                    seg.exitUx = arcTangentX(endAngle) * xyFrac;
                    seg.exitUy = arcTangentY(endAngle) * xyFrac;
                    seg.exitUz = zFrac;
                    seg.effAccelMmS2 = computeEffectiveAccel(seg);
                    segments.push_back(seg);
                } else if (d > 1e-9) {
                    pushLinearSegment(SegKind::Feed, dx, dy, dz, d, rate);
                }
            } else {
                metrics.feedTimeSeconds += (d / rate) * 60.0;
            }
        }
    }

    // Final rapid return from last point to Home (homeX, homeY, homeZ)
    const double fdx = toolpath.homeX - pts.back().x;
    const double fdy = toolpath.homeY - pts.back().y;
    const double fdz = toolpath.homeZ - pts.back().z;
    const double fdist = std::sqrt(fdx * fdx + fdy * fdy + fdz * fdz);
    if (fdist > 1e-6) {
        metrics.rapidLength += fdist;
        if (kinematics.enabled) {
            pushLinearSegment(SegKind::Rapid, fdx, fdy, fdz, fdist, validRapidRate);
        } else {
            metrics.rapidTimeSeconds += (fdist / validRapidRate) * 60.0;
        }
    }

    if (kinematics.enabled && !segments.empty()) {
        const size_t n = segments.size();
        std::vector<double> vJunc(n + 1, 0.0);
        constexpr double kJunctionDevMm = 0.05;

        for (size_t k = 1; k < n; ++k) {
            const auto& s0 = segments[k - 1];
            const auto& s1 = segments[k];
            const double maxNom = std::min(s0.nominalSpeedMmS, s1.nominalSpeedMmS);
            const double dot = std::clamp(
                s0.exitUx * s1.entryUx + s0.exitUy * s1.entryUy + s0.exitUz * s1.entryUz,
                -1.0, 1.0
            );
            if (dot >= 0.99999) {
                vJunc[k] = maxNom;
            } else if (dot <= -0.999) {
                vJunc[k] = 0.0;
            } else {
                const double sinHalf = std::sqrt(std::max(0.0, 0.5 * (1.0 - dot)));
                const double denom = std::max(1e-6, 1.0 - sinHalf);
                const double aCorner = std::min(s0.effAccelMmS2, s1.effAccelMmS2);
                const double rVirtual = kJunctionDevMm * sinHalf / denom;
                const double vCorner = std::sqrt(std::max(0.0, aCorner * rVirtual));
                vJunc[k] = std::min(vCorner, maxNom);
            }
        }

        // Forward acceleration pass
        for (size_t i = 0; i < n; ++i) {
            const double vs = std::min(vJunc[i], segments[i].nominalSpeedMmS);
            const double vReach = std::sqrt(vs * vs + 2.0 * segments[i].effAccelMmS2 * segments[i].lengthMm);
            if (vJunc[i + 1] > vReach) {
                vJunc[i + 1] = vReach;
            }
        }

        // Backward deceleration pass
        for (size_t i = n; i-- > 0;) {
            const double ve = std::min(vJunc[i + 1], segments[i].nominalSpeedMmS);
            const double vReach = std::sqrt(ve * ve + 2.0 * segments[i].effAccelMmS2 * segments[i].lengthMm);
            if (vJunc[i] > vReach) {
                vJunc[i] = vReach;
            }
        }

        // Trapezoidal / triangular time integration
        for (size_t i = 0; i < n; ++i) {
            const auto& seg = segments[i];
            const double a = seg.effAccelMmS2;
            const double vm = seg.nominalSpeedMmS;
            const double vs = std::min(vJunc[i], vm);
            const double ve = std::min(vJunc[i + 1], vm);
            const double L = seg.lengthMm;

            const double dAcc = std::max(0.0, (vm * vm - vs * vs) / (2.0 * a));
            const double dDec = std::max(0.0, (vm * vm - ve * ve) / (2.0 * a));
            double dt = 0.0;
            if (dAcc + dDec <= L) {
                dt = (vm - vs) / a + (vm - ve) / a + (L - dAcc - dDec) / vm;
            } else {
                const double vPeak = std::sqrt(std::max({vs * vs, ve * ve, a * L + 0.5 * (vs * vs + ve * ve)}));
                dt = std::max(0.0, (vPeak - vs) / a + (vPeak - ve) / a);
            }

            if (seg.kind == SegKind::Rapid) {
                metrics.rapidTimeSeconds += dt;
            } else if (seg.kind == SegKind::Plunge) {
                metrics.plungeTimeSeconds += dt;
            } else {
                metrics.feedTimeSeconds += dt;
            }
        }
    }

    metrics.totalCutLength = metrics.feedCutLength + metrics.plungeLength;
    metrics.totalLength = metrics.totalCutLength + metrics.rapidLength;
    metrics.totalTimeSeconds = metrics.feedTimeSeconds + metrics.plungeTimeSeconds + metrics.rapidTimeSeconds;
    metrics.batchTimeSeconds = metrics.totalTimeSeconds * validMultiplier;

    metrics.formattedUnitTime = formatTimeHHMMSS(metrics.totalTimeSeconds);
    metrics.formattedBatchTime = formatTimeHHMMSS(metrics.batchTimeSeconds);

    return metrics;
}

ToolpathMetrics ToolpathMetricsCalculator::calculateCombinedMetrics(
    const std::vector<const Toolpath*>& toolpaths,
    double rapidRateMmMin,
    double timeMultiplier,
    const KinematicTimeOptions& kinematics
) {
    ToolpathMetrics combined;
    for (const auto* tp : toolpaths) {
        if (!tp) continue;
        const auto m = calculateToolpathMetrics(*tp, rapidRateMmMin, timeMultiplier, kinematics);
        combined.feedCutLength += m.feedCutLength;
        combined.plungeLength += m.plungeLength;
        combined.rapidLength += m.rapidLength;
        combined.totalCutLength += m.totalCutLength;
        combined.totalLength += m.totalLength;

        combined.feedTimeSeconds += m.feedTimeSeconds;
        combined.plungeTimeSeconds += m.plungeTimeSeconds;
        combined.rapidTimeSeconds += m.rapidTimeSeconds;
        combined.totalTimeSeconds += m.totalTimeSeconds;
        combined.batchTimeSeconds += m.batchTimeSeconds;
    }

    combined.formattedUnitTime = formatTimeHHMMSS(combined.totalTimeSeconds);
    combined.formattedBatchTime = formatTimeHHMMSS(combined.batchTimeSeconds);

    return combined;
}

std::string ToolpathMetricsCalculator::formatTimeHHMMSS(double totalSeconds) {
    long long sec = static_cast<long long>(std::round(std::max(0.0, totalSeconds)));
    long long hours = sec / 3600;
    long long minutes = (sec % 3600) / 60;
    long long seconds = sec % 60;

    char buf[64];
    std::snprintf(buf, sizeof(buf), "%02lld:%02lld:%02lld", hours, minutes, seconds);
    return std::string(buf);
}

static const char* toolTypeToString(db::ToolType type) {
    switch (type) {
        case db::ToolType::EndMill:         return "Flat End Mill";
        case db::ToolType::BallNose:        return "Ball Nose";
        case db::ToolType::VBit:            return "V-Bit";
        case db::ToolType::Engraving:       return "Engraving";
        case db::ToolType::BullNose:        return "Bull Nose";
        case db::ToolType::Drill:           return "Drill";
        case db::ToolType::TaperedBallNose: return "Tapered Ball Nose";
        case db::ToolType::Roundover:       return "Roundover";
        case db::ToolType::FormTool:        return "Form Tool";
    }
    return "Custom Tool";
}

std::string ToolpathMetricsCalculator::generateReportText(
    const core::ProjectDocument& doc,
    const std::vector<const Toolpath*>& toolpaths,
    double rapidRateMmMin,
    double timeMultiplier,
    core::Unit displayUnit,
    const KinematicTimeOptions& kinematics
) {
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::fixed;

    const bool isIn = (displayUnit == core::Unit::Inches);
    auto convLen = [displayUnit](double mm) noexcept { return core::AppSettings::mmToUnit(mm, displayUnit); };
    const char* lenSfx = isIn ? " in" : " mm";
    const char* rateSfx = isIn ? " in/min" : " mm/min";
    const int dimPrec = isIn ? 4 : 5;
    const int thickPrec = 4;
    const int lenPrec = isIn ? 4 : 3;
    const int travelPrec = isIn ? 4 : 1;
    const int ratePrec = isIn ? 2 : 3;

    // Header info for clean CAD/CAM clarity
    std::string projName = doc.projectName().toStdString();
    if (projName.empty()) projName = "Untitled";

    std::string filePath = doc.filePath().toStdString();
    if (filePath.empty()) filePath = "(Unsaved Model)";

    const auto& stock = doc.stock();
    const double width = convLen(stock.width);
    const double height = convLen(stock.height);
    const double thickness = convLen(stock.thickness);
    const auto bounds = stock.physicalBounds();

    double zMinMm = -stock.thickness;
    double zMaxMm = 0.0;
    for (const auto* tp : toolpaths) {
        if (!tp) continue;
        for (const auto& pt : tp->points) {
            if (pt.z < zMinMm) zMinMm = pt.z;
            if (pt.z > zMaxMm) zMaxMm = pt.z;
        }
    }

    const auto combined = calculateCombinedMetrics(toolpaths, rapidRateMmMin, timeMultiplier, kinematics);

    oss << "Model Name:\n" << projName << "\n\n";
    oss << "File Name:\n" << filePath << "\n\n";
    oss << "Model Dimensions:\n\n";
    oss << "   Width: " << std::setprecision(dimPrec) << width << lenSfx << "  Height: " << height << lenSfx << "\n";
    oss << "   X Min: " << convLen(bounds.minPoint.x) << lenSfx << "  Y Min: " << convLen(bounds.minPoint.y) << lenSfx << "\n";
    oss << "   Z Min: " << convLen(zMinMm) << lenSfx << "  Z Max: " << convLen(zMaxMm) << lenSfx << "\n\n";

    oss << "Material Thickness = " << std::setprecision(thickPrec) << thickness << lenSfx << "\n\n";
    oss << "Z Zero = Top of material\n\n";

    oss << "Machining Time:  " << combined.formattedUnitTime << "\n";
    if (std::abs(timeMultiplier - 1.0) > 1e-4) {
        oss << "Batch Time (x" << std::setprecision(2) << timeMultiplier << "): " << combined.formattedBatchTime << "\n";
    }

    // Individual toolpaths details
    for (const auto* tp : toolpaths) {
        if (!tp) continue;
        const auto m = calculateToolpathMetrics(*tp, rapidRateMmMin, timeMultiplier, kinematics);

        oss << "\n------------------------------------------------------\n\n";
        oss << tp->name << " - " << tp->tool.name << "\n\n";

        const int toolNum = (tp->tool.toolNumber > 0) ? tp->tool.toolNumber : 1;
        const double feed = (tp->feedRate > 0.0) ? tp->feedRate : ((tp->tool.feedRate > 0.0) ? tp->tool.feedRate : 1500.0);
        const double plunge = (tp->plungeRate > 0.0) ? tp->plungeRate : ((tp->tool.plungeRate > 0.0) ? tp->tool.plungeRate : 600.0);
        const double spindle = (tp->spindleSpeed > 0.0) ? tp->spindleSpeed : ((tp->tool.spindleSpeed > 0.0) ? tp->tool.spindleSpeed : 18000.0);
        const double stepover = (tp->stepover > 0.0) ? tp->stepover : tp->tool.stepover;
        const double stepdown = (tp->stepdown > 0.0) ? tp->stepdown : tp->tool.stepdown;

        oss << "Tool:                   [" << toolNum << "] "
            << std::setprecision(lenPrec) << convLen(tp->tool.diameter) << lenSfx << " dia. "
            << toolTypeToString(tp->tool.type) << "\n";

        oss << "Feed Rate:              " << std::setprecision(ratePrec) << convLen(feed) << rateSfx << "\n";
        oss << "Plunge Rate:            " << std::setprecision(ratePrec) << convLen(plunge) << rateSfx << "\n";
        oss << "Safe Z:                 " << std::setprecision(lenPrec) << convLen(tp->safeZ) << lenSfx << "\n";
        oss << "Spindle Speed:          " << static_cast<long long>(spindle) << " r.p.m\n";
        if (stepdown > 0.0) {
            oss << "Stepdown:               " << std::setprecision(lenPrec) << convLen(stepdown) << lenSfx << "\n";
        }
        oss << "Stepover:               " << std::setprecision(lenPrec) << convLen(stepover) << lenSfx << "\n";
        oss << "Tolerance:              " << std::setprecision(lenPrec) << convLen(tp->tolerance) << lenSfx << "\n";
        oss << "Initial Position:       X:" << std::setprecision(lenPrec) << convLen(tp->homeX)
            << " Y:" << convLen(tp->homeY) << " Z:" << convLen(tp->homeZ) << "\n";

        oss << "Final Depth:            " << std::setprecision(lenPrec) << convLen(std::abs(tp->targetDepth)) << lenSfx << "\n\n";

        oss << "Feed Cut Length:        " << std::setprecision(travelPrec) << convLen(m.feedCutLength) << lenSfx << "\n";
        oss << "Plunge Length:          " << std::setprecision(travelPrec) << convLen(m.plungeLength) << lenSfx << "\n";
        oss << "Rapid Move Length:      " << std::setprecision(travelPrec) << convLen(m.rapidLength) << lenSfx << "\n";
        oss << "Machining Time:         " << m.formattedUnitTime << "\n";
        if (std::abs(timeMultiplier - 1.0) > 1e-4) {
            oss << "Batch Time (x" << std::setprecision(2) << timeMultiplier << "):    " << m.formattedBatchTime << "\n";
        }
    }

    oss << "\n------------------------------------------------------\n\n";
    oss << "Estimated machining time based on rapid rate of "
        << std::setprecision(ratePrec) << convLen(rapidRateMmMin) << rateSfx << "\n"
        << "and a time scale multiplier of  "
        << std::setprecision(2) << timeMultiplier << "\n";
    if (kinematics.enabled) {
        const char* accelSfx = isIn ? " in/s²" : " mm/s²";
        const int accelPrec = isIn ? 2 : 1;
        oss << "Kinematic acceleration limits: X=" << std::setprecision(accelPrec) << convLen(kinematics.accelXMmS2) << accelSfx
            << ", Y=" << convLen(kinematics.accelYMmS2) << accelSfx
            << ", Z=" << convLen(kinematics.accelZMmS2) << accelSfx << "\n";
    }

    return oss.str();
}

} // namespace degmill::cam
