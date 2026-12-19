// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ExtrudeEngine.hpp"
#include "ReliefCompositor.hpp"
#include "ReliefCurveUtils.hpp"
#include "ReliefLayer.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

namespace {

using SampledProfile = SampledReliefProfile;

struct DriveSegment {
    double ax{0.0}, ay{0.0};
    double bx{0.0}, by{0.0};
    double tx{1.0}, ty{0.0};
    double nx{0.0}, ny{1.0};
    double len{0.0};
    double u0{0.0}, u1{0.0};
    double miterStartKx{1.0}, miterStartKy{0.0};
    double miterEndKx{1.0}, miterEndKy{0.0};
    double minX{0.0}, maxX{0.0};
    double minY{0.0}, maxY{0.0};
};

struct PreparedDriveCurve {
    std::vector<DriveSegment> segments;
    core::BoundingBox2D bbox;
    bool isClosed{false};
};

PreparedDriveCurve buildDriveCurve(const core::Polyline& poly, bool reverseDrive, double expandMargin) {
    PreparedDriveCurve out;
    out.isClosed = poly.isClosed();
    std::vector<core::Point2D> pts = tessellatePolylinePoints(poly, 0.03);
    if (pts.size() < 2) return out;

    if (reverseDrive) {
        std::reverse(pts.begin(), pts.end());
    }

    const size_t n = pts.size();
    const size_t segCount = out.isClosed ? n : (n - 1);
    out.segments.reserve(segCount);

    double totalLen = 0.0;
    for (size_t i = 0; i < segCount; ++i) {
        const auto& a = pts[i];
        const auto& b = pts[(i + 1) % n];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double len = std::hypot(dx, dy);
        if (len < 1e-7) continue;

        DriveSegment seg;
        seg.ax = a.x;
        seg.ay = a.y;
        seg.bx = b.x;
        seg.by = b.y;
        seg.len = len;
        seg.tx = dx / len;
        seg.ty = dy / len;
        seg.nx = -seg.ty;
        seg.ny = seg.tx;
        seg.u0 = totalLen;
        totalLen += len;
        seg.u1 = totalLen;
        seg.minX = std::min(a.x, b.x) - expandMargin;
        seg.maxX = std::max(a.x, b.x) + expandMargin;
        seg.minY = std::min(a.y, b.y) - expandMargin;
        seg.maxY = std::max(a.y, b.y) + expandMargin;
        out.bbox.expandToInclude(a);
        out.bbox.expandToInclude(b);
        out.segments.push_back(seg);
    }

    if (out.segments.empty() || totalLen < 1e-7) {
        out.segments.clear();
        return out;
    }

    const size_t m = out.segments.size();
    for (size_t i = 0; i < m; ++i) {
        out.segments[i].u0 /= totalLen;
        out.segments[i].u1 /= totalLen;

        // Start miter plane normal K_start
        if (i > 0 || out.isClosed) {
            const auto& prev = out.segments[(i + m - 1) % m];
            const double kx = prev.tx + out.segments[i].tx;
            const double ky = prev.ty + out.segments[i].ty;
            const double kLen = std::hypot(kx, ky);
            if (kLen > 1e-5) {
                out.segments[i].miterStartKx = kx / kLen;
                out.segments[i].miterStartKy = ky / kLen;
            } else {
                out.segments[i].miterStartKx = out.segments[i].tx;
                out.segments[i].miterStartKy = out.segments[i].ty;
            }
        } else {
            out.segments[i].miterStartKx = out.segments[i].tx;
            out.segments[i].miterStartKy = out.segments[i].ty;
        }

        // End miter plane normal K_end
        if (i + 1 < m || out.isClosed) {
            const auto& next = out.segments[(i + 1) % m];
            const double kx = out.segments[i].tx + next.tx;
            const double ky = out.segments[i].ty + next.ty;
            const double kLen = std::hypot(kx, ky);
            if (kLen > 1e-5) {
                out.segments[i].miterEndKx = kx / kLen;
                out.segments[i].miterEndKy = ky / kLen;
            } else {
                out.segments[i].miterEndKx = out.segments[i].tx;
                out.segments[i].miterEndKy = out.segments[i].ty;
            }
        } else {
            out.segments[i].miterEndKx = out.segments[i].tx;
            out.segments[i].miterEndKy = out.segments[i].ty;
        }
    }

    return out;
}

} // namespace

bool ExtrudeEngine::isValidConfig(const ExtrudeConfig& config, std::string* outReason) {
    bool hasDrive = false;
    for (const auto& d : config.driveCurves) {
        if (d.pointCount() >= 2) {
            hasDrive = true;
            break;
        }
    }
    if (!hasDrive) {
        if (outReason) *outReason = "Select at least one Drive Curve (2+ nodes).";
        return false;
    }
    if (config.startProfile.pointCount() < 2) {
        if (outReason) *outReason = "Select an open Start Cross-Section profile (2+ nodes).";
        return false;
    }
    if (config.startProfile.isClosed()) {
        if (outReason) *outReason = "Start Cross-Section profile must be an OPEN vector.";
        return false;
    }
    if (config.endProfile.has_value() && config.endProfile->pointCount() >= 2 && config.endProfile->isClosed()) {
        if (outReason) *outReason = "End Cross-Section profile must be an OPEN vector.";
        return false;
    }
    if (config.zModulationCurve.has_value() && config.zModulationCurve->pointCount() >= 2 && config.zModulationCurve->isClosed()) {
        if (outReason) *outReason = "Z Modulation curve must be an OPEN vector.";
        return false;
    }
    SampledProfile prof;
    prof.build(config.startProfile);
    if (!prof.valid) {
        if (outReason) *outReason = "Start Cross-Section profile has near-zero horizontal span.";
        return false;
    }
    return true;
}

double ExtrudeEngine::effectiveProfileWidth(const ExtrudeConfig& config) {
    SampledProfile prof;
    prof.build(config.startProfile);
    if (!prof.valid) return 0.0;
    return config.mirrorHalfProfile ? (prof.width * 2.0) : prof.width;
}

bool ExtrudeEngine::generateContribution(
    const ExtrudeConfig& config,
    const core::StockMaterial& stock,
    int gridWidth,
    int gridHeight,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    if (!isValidConfig(config)) {
        return false;
    }

    SampledProfile startProf;
    startProf.build(config.startProfile);
    if (!startProf.valid) return false;

    SampledProfile endProf;
    const bool hasEndProf = config.endProfile.has_value() && config.endProfile->pointCount() >= 2 && !config.endProfile->isClosed();
    if (hasEndProf) {
        endProf.build(*config.endProfile);
    }

    SampledProfile zModProf;
    const bool hasZMod = config.zModulationCurve.has_value() && config.zModulationCurve->pointCount() >= 2 && !config.zModulationCurve->isClosed();
    if (hasZMod) {
        zModProf.build(*config.zModulationCurve);
    }

    const double profileWidth = config.mirrorHalfProfile ? (startProf.width * 2.0) : startProf.width;
    if (profileWidth <= 1e-6) return false;

    const double dMin = (config.sideAlignment == ExtrudeSideAlignment::Center)
        ? (-0.5 * profileWidth)
        : (config.sideAlignment == ExtrudeSideAlignment::InsideLeft ? 0.0 : -profileWidth);
    const double dMax = (config.sideAlignment == ExtrudeSideAlignment::Center)
        ? (0.5 * profileWidth)
        : (config.sideAlignment == ExtrudeSideAlignment::InsideLeft ? profileWidth : 0.0);

    const double expandMargin = profileWidth * 2.5 + 1.0;

    std::vector<PreparedDriveCurve> drives;
    core::BoundingBox2D combinedBbox;
    for (const auto& dc : config.driveCurves) {
        if (dc.pointCount() < 2) continue;
        PreparedDriveCurve prep = buildDriveCurve(dc, config.reverseDrive, expandMargin);
        if (!prep.segments.empty() && prep.bbox.isValid) {
            combinedBbox.expandToInclude(prep.bbox);
            drives.push_back(std::move(prep));
        }
    }
    if (drives.empty() || !combinedBbox.isValid) {
        return false;
    }

    const int w = std::max(1, gridWidth);
    const int h = std::max(1, gridHeight);
    outContribution = HeightfieldMatrix(w, h, stock.width, stock.height, 0.0f);
    outCoverageMask.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

    const auto stockBounds = stock.physicalBounds();
    const double x0 = stockBounds.minPoint.x;
    const double y0 = stockBounds.minPoint.y;
    const double dx = stock.width / (w > 1 ? (w - 1) : 1);
    const double dy = stock.height / (h > 1 ? (h - 1) : 1);

    const int gx0 = std::clamp(static_cast<int>(std::floor((combinedBbox.minPoint.x - expandMargin - x0) / dx)), 0, w - 1);
    const int gx1 = std::clamp(static_cast<int>(std::ceil((combinedBbox.maxPoint.x + expandMargin - x0) / dx)), 0, w - 1);
    const int gy0 = std::clamp(static_cast<int>(std::floor((combinedBbox.minPoint.y - expandMargin - y0) / dy)), 0, h - 1);
    const int gy1 = std::clamp(static_cast<int>(std::ceil((combinedBbox.maxPoint.y + expandMargin - y0) / dy)), 0, h - 1);

    const double miterLimit = profileWidth * 2.25;
    const double tolDist = 1e-4;
    const bool useSquareMiter = (config.cornerMode == ExtrudeCornerMode::SquareMiter);
    const bool useEndProf = hasEndProf && endProf.valid;
    const bool useZMod = hasZMod && zModProf.valid;

#if defined(_OPENMP)
#pragma omp parallel for schedule(dynamic, 4)
#endif
    for (int gy = gy0; gy <= gy1; ++gy) {
        const double py = y0 + static_cast<double>(gy) * dy;
        for (int gx = gx0; gx <= gx1; ++gx) {
            const double px = x0 + static_cast<double>(gx) * dx;

            bool hitAny = false;
            double bestAbsD = std::numeric_limits<double>::max();
            double bestZ = 0.0;

            for (const auto& drive : drives) {
                if (px < drive.bbox.minPoint.x - expandMargin || px > drive.bbox.maxPoint.x + expandMargin ||
                    py < drive.bbox.minPoint.y - expandMargin || py > drive.bbox.maxPoint.y + expandMargin) {
                    continue;
                }

                for (const auto& seg : drive.segments) {
                    if (px < seg.minX || px > seg.maxX || py < seg.minY || py > seg.maxY) {
                        continue;
                    }

                    const double vx = px - seg.ax;
                    const double vy = py - seg.ay;
                    double d = 0.0;
                    double t = 0.0;

                    if (useSquareMiter) {
                        const double dotStart = vx * seg.miterStartKx + vy * seg.miterStartKy;
                        const double dotEnd = (px - seg.bx) * seg.miterEndKx + (py - seg.by) * seg.miterEndKy;
                        if (dotStart < -1e-6 || dotEnd > 1e-6) {
                            continue;
                        }
                        const double along = vx * seg.tx + vy * seg.ty;
                        if (along < -miterLimit || along > seg.len + miterLimit) {
                            continue;
                        }
                        d = vx * seg.nx + vy * seg.ny;
                        t = std::clamp(along / seg.len, 0.0, 1.0);
                    } else {
                        const double along = vx * seg.tx + vy * seg.ty;
                        t = std::clamp(along / seg.len, 0.0, 1.0);
                        const double cx = seg.ax + t * (seg.bx - seg.ax);
                        const double cy = seg.ay + t * (seg.by - seg.ay);
                        const double rx = px - cx;
                        const double ry = py - cy;
                        const double dist = std::hypot(rx, ry);
                        const double signedCheck = rx * seg.nx + ry * seg.ny;
                        d = (signedCheck >= 0.0) ? dist : -dist;
                    }

                    if (d < dMin - tolDist || d > dMax + tolDist) {
                        continue;
                    }

                    const double absD = std::abs(d);
                    const double v = std::clamp((d - dMin) / profileWidth, 0.0, 1.0);
                    const double u = std::clamp(seg.u0 + t * (seg.u1 - seg.u0), 0.0, 1.0);

                    double z = startProf.evalZ(v, config.flipStartProfile, config.mirrorHalfProfile);
                    if (useEndProf) {
                        const double zEnd = endProf.evalZ(v, config.flipEndProfile, config.mirrorHalfProfile);
                        z = z * (1.0 - u) + zEnd * u;
                    }
                    if (useZMod) {
                        z *= zModProf.evalModulation(u);
                    }
                    z = z * config.heightScale + config.zOffset;

                    if (!hitAny || absD < bestAbsD - 1e-6 || (std::abs(absD - bestAbsD) <= 1e-6 && z > bestZ)) {
                        hitAny = true;
                        bestAbsD = absD;
                        bestZ = z;
                    }
                }
            }

            if (hitAny) {
                const size_t idx = static_cast<size_t>(gy) * static_cast<size_t>(w) + static_cast<size_t>(gx);
                outContribution.set(gx, gy, static_cast<float>(bestZ));
                outCoverageMask[idx] = 255;
            }
        }
    }

    return true;
}

bool ExtrudeEngine::applyToMatrix(
    HeightfieldMatrix& target,
    const ExtrudeConfig& config,
    const core::StockMaterial& stock,
    float refZ
) {
    if (target.empty()) return false;
    HeightfieldMatrix contribution;
    std::vector<uint8_t> coverageMask;
    if (!generateContribution(config, stock, target.width(), target.height(), contribution, coverageMask)) {
        return false;
    }

    ReliefCompositor::blendLayer(
        target.data(),
        contribution.data(),
        coverageMask.data(),
        target.width(),
        target.height(),
        config.blendMode,
        1.0f,
        false,
        refZ,
        0);
    return true;
}

} // namespace degmill::relief
