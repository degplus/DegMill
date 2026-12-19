// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SimulationBlock.hpp"

#include <cmath>
#include <numbers>
#include <queue>
#include <algorithm>
#include <array>

namespace degmill::cam {

namespace {

struct PreparedToolProfile {
    static constexpr int kFormLutBins = 256;

    db::ToolType type{db::ToolType::EndMill};
    double toolRadius{0.0};
    double radiusSq{0.0};
    double tanHalfAngle{1e-4};
    double tipRadius{0.0};
    double rc{0.0};
    double flatR{0.0};
    double rcSq{0.0};
    double tbnTipR{0.0};
    double tbnTanAlpha{1e-4};
    double tbnRTan{0.0};
    double tbnZTan{0.0};
    double tbnTipRSq{0.0};
    double roTipR{0.0};
    double roR{1e-4};
    double roRSq{1e-8};
    double roOuterR{1e-4};
    bool   isConical{false};
    bool   useFormLut{false};
    double minZOffset{0.0};
    std::array<double, kFormLutBins + 1> formLut{};
};

PreparedToolProfile prepareToolProfile(const db::ToolDefinition& tool) {
    PreparedToolProfile p;
    p.type = tool.type;
    p.toolRadius = tool.effectiveOuterDiameter() * 0.5;
    p.radiusSq = p.toolRadius * p.toolRadius;

    const double halfAngleRad = (tool.vAngle * 0.5) * (std::numbers::pi / 180.0);
    p.tanHalfAngle = std::max(1e-4, std::tan(halfAngleRad));
    p.isConical = (tool.type == db::ToolType::VBit || tool.type == db::ToolType::Engraving);
    p.tipRadius = p.isConical
        ? std::clamp(tool.effectiveTipDiameter() * 0.5, 0.0, p.toolRadius)
        : 0.0;
    p.rc = std::clamp(tool.cornerRadius, 0.0, p.toolRadius);
    p.flatR = p.toolRadius - p.rc;
    p.rcSq = p.rc * p.rc;

    p.tbnTipR = (tool.cornerRadius > 0.0) ? std::min(tool.cornerRadius, p.toolRadius) : std::min(0.5, p.toolRadius);
    const double tbnAngleDeg = (tool.vAngle > 0.0) ? tool.vAngle : 5.0;
    const double tbnAlphaRad = tbnAngleDeg * (std::numbers::pi / 180.0);
    p.tbnTanAlpha = std::max(1e-4, std::tan(tbnAlphaRad));
    p.tbnRTan = p.tbnTipR * std::cos(tbnAlphaRad);
    p.tbnZTan = p.tbnTipR * (1.0 - std::sin(tbnAlphaRad));
    p.tbnTipRSq = p.tbnTipR * p.tbnTipR;

    p.roTipR = std::max(0.0, tool.tipDiameter * 0.5);
    p.roR = std::max(1e-4, tool.cornerRadius);
    p.roRSq = p.roR * p.roR;
    p.roOuterR = p.roTipR + p.roR;

    p.useFormLut = (tool.type == db::ToolType::FormTool && !tool.formProfile.empty() && p.toolRadius > 1e-6);
    if (p.useFormLut) {
        for (int bi = 0; bi <= PreparedToolProfile::kFormLutBins; ++bi) {
            const double rSample = p.toolRadius * (static_cast<double>(bi) / PreparedToolProfile::kFormLutBins);
            const double zv = tool.evaluateFormProfileZ(rSample);
            const double val = (zv < 1e8) ? zv : 0.0;
            p.formLut[static_cast<size_t>(bi)] = val;
            p.minZOffset = std::min(p.minZOffset, val);
        }
    }

    return p;
}

inline bool sameToolDefinition(const db::ToolDefinition& a, const db::ToolDefinition& b) noexcept {
    if (a.id != b.id ||
        a.type != b.type ||
        a.diameter != b.diameter ||
        a.vAngle != b.vAngle ||
        a.cornerRadius != b.cornerRadius ||
        a.tipDiameter != b.tipDiameter ||
        a.formProfile.size() != b.formProfile.size()) {
        return false;
    }
    for (size_t i = 0; i < a.formProfile.size(); ++i) {
        if (a.formProfile[i].r != b.formProfile[i].r ||
            a.formProfile[i].z != b.formProfile[i].z ||
            a.formProfile[i].bulge != b.formProfile[i].bulge) {
            return false;
        }
    }
    return true;
}

inline bool computeCapsuleScanlineWorldX(
    double p0x, double p0y,
    double p1x, double p1y,
    double vx, double vy,
    double lenSq, double lenXY,
    double R, double radiusSq,
    double wy,
    double& outMinX, double& outMaxX
) noexcept {
    bool hasSpan = false;
    double xMin = 0.0;
    double xMax = 0.0;

    auto expand = [&](double a, double b) noexcept {
        if (!hasSpan) {
            xMin = a;
            xMax = b;
            hasSpan = true;
        } else {
            xMin = std::min(xMin, a);
            xMax = std::max(xMax, b);
        }
    };

    const double dy0 = wy - p0y;
    if (std::abs(dy0) <= R) {
        const double dx0 = std::sqrt(std::max(0.0, radiusSq - dy0 * dy0));
        expand(p0x - dx0, p0x + dx0);
    }

    const double dy1 = wy - p1y;
    if (std::abs(dy1) <= R) {
        const double dx1 = std::sqrt(std::max(0.0, radiusSq - dy1 * dy1));
        expand(p1x - dx1, p1x + dx1);
    }

    if (lenSq > 1e-12) {
        double rxMin = -1e30;
        double rxMax = 1e30;

        if (std::abs(vy) > 1e-9) {
            const double numA = dy0 * vx - R * lenXY;
            const double numB = dy0 * vx + R * lenXY;
            const double xa = p0x + numA / vy;
            const double xb = p0x + numB / vy;
            rxMin = std::max(rxMin, std::min(xa, xb));
            rxMax = std::min(rxMax, std::max(xa, xb));
        } else if (std::abs(dy0) > R) {
            rxMin = 1.0;
            rxMax = -1.0;
        }

        if (rxMin <= rxMax) {
            if (std::abs(vx) > 1e-9) {
                const double ta = (-dy0 * vy) / vx;
                const double tb = (lenSq - dy0 * vy) / vx;
                rxMin = std::max(rxMin, p0x + std::min(ta, tb));
                rxMax = std::min(rxMax, p0x + std::max(ta, tb));
            } else {
                const double yLo = std::min(p0y, p1y);
                const double yHi = std::max(p0y, p1y);
                if (wy < yLo || wy > yHi) {
                    rxMin = 1.0;
                    rxMax = -1.0;
                } else {
                    rxMin = std::max(rxMin, p0x - R);
                    rxMax = std::min(rxMax, p0x + R);
                }
            }
        }

        if (rxMin <= rxMax) {
            expand(rxMin, rxMax);
        }
    }

    if (!hasSpan) return false;
    outMinX = xMin;
    outMaxX = xMax;
    return true;
}

void applyCutSegmentPreparedInRows(
    relief::HeightfieldMatrix& matrix,
    std::vector<uint16_t>& toolColorMap,
    double originX,
    double originY,
    double zTop,
    double zBottom,
    const postp::ToolpathPoint& p0,
    const postp::ToolpathPoint& p1,
    const PreparedToolProfile& prof,
    int toolId,
    int rowMinClamp,
    int rowMaxClamp,
    SimDirtyRect& outDirty
) {
    if (prof.toolRadius <= 0.0 || matrix.empty()) return;

    const double minPossibleZ = std::min(p0.z, p1.z) + prof.minZOffset;
    if (minPossibleZ >= zTop) return;

    const double maxToolRadius = prof.toolRadius;
    const double radiusSq = prof.radiusSq;

    const double minX = std::min(p0.x, p1.x) - maxToolRadius;
    const double maxX = std::max(p0.x, p1.x) + maxToolRadius;
    const double minY = std::min(p0.y, p1.y) - maxToolRadius;
    const double maxY = std::max(p0.y, p1.y) + maxToolRadius;

    const double blockMinX = originX;
    const double blockMaxX = originX + matrix.physicalWidth();
    const double blockMinY = originY;
    const double blockMaxY = originY + matrix.physicalHeight();

    if (maxX < blockMinX || minX > blockMaxX || maxY < blockMinY || minY > blockMaxY) {
        return;
    }

    const int gridW = matrix.width();
    const int gridH = matrix.height();
    const double dxCell = matrix.deltaX();
    const double dyCell = matrix.deltaY();
    const double invDx = (dxCell > 0.0) ? (1.0 / dxCell) : 1.0;
    const double invDy = (dyCell > 0.0) ? (1.0 / dyCell) : 1.0;

    int gx0 = std::clamp(static_cast<int>(std::floor((minX - originX) * invDx)), 0, gridW - 1);
    int gx1 = std::clamp(static_cast<int>(std::floor((maxX - originX) * invDx)), 0, gridW - 1);
    int gy0 = std::clamp(static_cast<int>(std::floor((minY - originY) * invDy)), 0, gridH - 1);
    int gy1 = std::clamp(static_cast<int>(std::floor((maxY - originY) * invDy)), 0, gridH - 1);

    if (gx0 > gx1) std::swap(gx0, gx1);
    if (gy0 > gy1) std::swap(gy0, gy1);

    gy0 = std::max(gy0, rowMinClamp);
    gy1 = std::min(gy1, rowMaxClamp);
    if (gy0 > gy1) return;

    const double vx = p1.x - p0.x;
    const double vy = p1.y - p0.y;
    const double lenSq = vx * vx + vy * vy;
    const double invLenSq = (lenSq > 1e-12) ? (1.0 / lenSq) : 0.0;
    const double deltaZ = p1.z - p0.z;
    const double lenXY = std::sqrt(lenSq);
    const bool is3DRamp = (prof.isConical && std::abs(deltaZ) > 1e-6 && lenSq > 1e-12);
    const double beta = is3DRamp ? (deltaZ * prof.tanHalfAngle) / lenXY : 0.0;
    const double betaCoeff = (is3DRamp && std::abs(beta) < 0.9999) ? (beta / std::sqrt(1.0 - beta * beta)) : 0.0;
    const float minCutZFloor = static_cast<float>(std::max(zBottom, minPossibleZ));

    float* const zData = matrix.data();
    uint16_t* const toolData = (toolColorMap.size() == static_cast<size_t>(gridW) * gridH) ? toolColorMap.data() : nullptr;
    const uint16_t packedToolId = static_cast<uint16_t>(toolId);

    auto evalZAtT = [&](double ptX, double ptY, double tVal) noexcept -> double {
        const double segX = p0.x + tVal * vx;
        const double segY = p0.y + tVal * vy;
        const double segZ = (lenSq > 1e-12) ? (p0.z + tVal * deltaZ) : std::min(p0.z, p1.z);

        const double dx = ptX - segX;
        const double dy = ptY - segY;
        const double distSq = dx * dx + dy * dy;

        if (distSq > radiusSq) return 1e9;

        switch (prof.type) {
            case db::ToolType::EndMill:
                return segZ;
            case db::ToolType::BallNose: {
                const double rz = std::sqrt(std::max(0.0, radiusSq - distSq));
                return segZ + (maxToolRadius - rz);
            }
            case db::ToolType::TaperedBallNose: {
                const double dist = std::sqrt(distSq);
                if (dist <= prof.tbnRTan) {
                    const double rz = std::sqrt(std::max(0.0, prof.tbnTipRSq - distSq));
                    return segZ + (prof.tbnTipR - rz);
                }
                const double extraR = dist - prof.tbnRTan;
                return segZ + prof.tbnZTan + (extraR / prof.tbnTanAlpha);
            }
            case db::ToolType::VBit:
            case db::ToolType::Engraving: {
                const double dist = std::sqrt(distSq);
                const double effD = std::max(0.0, dist - prof.tipRadius);
                return segZ + (effD / prof.tanHalfAngle);
            }
            case db::ToolType::BullNose: {
                const double dist = std::sqrt(distSq);
                if (dist > prof.flatR) {
                    const double diff = dist - prof.flatR;
                    const double rz = std::sqrt(std::max(0.0, prof.rcSq - diff * diff));
                    return segZ + (prof.rc - rz);
                }
                return segZ;
            }
            case db::ToolType::Roundover: {
                const double dist = std::sqrt(distSq);
                if (dist <= prof.roTipR) return segZ;
                if (dist <= prof.roOuterR) {
                    const double u = prof.roOuterR - dist;
                    const double zArc = std::sqrt(std::max(0.0, prof.roRSq - u * u));
                    return segZ + zArc;
                }
                return 1e9;
            }
            case db::ToolType::FormTool: {
                const double dist = std::sqrt(distSq);
                if (dist <= prof.roTipR) return segZ;
                if (prof.useFormLut && dist <= maxToolRadius) {
                    const double pos = (dist / maxToolRadius) * PreparedToolProfile::kFormLutBins;
                    const int idx0 = std::clamp(static_cast<int>(pos), 0, PreparedToolProfile::kFormLutBins - 1);
                    const double frac = pos - idx0;
                    const double zOff = prof.formLut[static_cast<size_t>(idx0)] * (1.0 - frac)
                                      + prof.formLut[static_cast<size_t>(idx0 + 1)] * frac;
                    return segZ + zOff;
                }
                return 1e9;
            }
            default:
                return segZ;
        }
    };

    for (int gy = gy0; gy <= gy1; ++gy) {
        const double worldY = originY + (static_cast<double>(gy) + 0.5) * dyCell;

        double spanMinX = 0.0;
        double spanMaxX = 0.0;
        if (!computeCapsuleScanlineWorldX(
                p0.x, p0.y, p1.x, p1.y, vx, vy, lenSq, lenXY,
                maxToolRadius, radiusSq, worldY, spanMinX, spanMaxX)) {
            continue;
        }

        const int gxStart = std::max(gx0, static_cast<int>(std::floor((spanMinX - originX) * invDx)) - 1);
        const int gxEnd = std::min(gx1, static_cast<int>(std::floor((spanMaxX - originX) * invDx)) + 1);
        if (gxStart > gxEnd) continue;

        const size_t rowBase = static_cast<size_t>(gy) * static_cast<size_t>(gridW);
        float* const zRow = zData + rowBase;
        uint16_t* const toolRow = toolData ? (toolData + rowBase) : nullptr;

        const double wy = worldY - p0.y;
        double worldX = originX + (static_cast<double>(gxStart) + 0.5) * dxCell;

        for (int gx = gxStart; gx <= gxEnd; ++gx, worldX += dxCell) {
            const float currentZ = zRow[gx];
            if (currentZ <= minCutZFloor) {
                continue;
            }

            const double wx = worldX - p0.x;
            const double tProj = (lenSq > 1e-12)
                ? std::clamp((wx * vx + wy * vy) * invLenSq, 0.0, 1.0)
                : 0.0;

            double zCut = evalZAtT(worldX, worldY, tProj);
            if (is3DRamp) {
                const double uProj = (wx * vx + wy * vy) / lenXY;
                const double hSq = std::max(0.0, wx * wx + wy * wy - uProj * uProj);
                const double h = std::sqrt(hSq);
                if (std::abs(beta) < 0.9999) {
                    const double sStar = betaCoeff * h;
                    const double tStar = std::clamp((uProj - sStar) / lenXY, 0.0, 1.0);
                    zCut = std::min(zCut, evalZAtT(worldX, worldY, tStar));
                }
                zCut = std::min(zCut, std::min(evalZAtT(worldX, worldY, 0.0), evalZAtT(worldX, worldY, 1.0)));
            }

            if (zCut >= 1e8) continue;

            zCut = std::max(zBottom, zCut);
            if (zCut < static_cast<double>(currentZ)) {
                const float zCutF = static_cast<float>(zCut);
                zRow[gx] = std::isfinite(zCutF) ? zCutF : 0.0f;
                if (toolRow) {
                    toolRow[gx] = packedToolId;
                }
                outDirty.expand(gx, gy, gx, gy);
            }
        }
    }
}

} // namespace

bool SimulationBlock::initialize(
    const core::StockMaterial& stock,
    double resolutionMm,
    double zTop,
    double zBottom,
    std::optional<core::BoundingBox2D> bounds
) {
    m_resolutionMm = std::max(0.01, resolutionMm);
    m_zTop = zTop;
    m_zBottom = zBottom;
    m_stock = stock;

    double physW = 100.0;
    double physH = 100.0;

    if (bounds.has_value() && bounds->isValid && bounds->width() > 0.0 && bounds->height() > 0.0) {
        physW = bounds->width();
        physH = bounds->height();
        m_originX = bounds->minPoint.x;
        m_originY = bounds->minPoint.y;
    } else {
        const auto stockBounds = stock.physicalBounds();
        physW = stockBounds.width() > 0.0 ? stockBounds.width() : 100.0;
        physH = stockBounds.height() > 0.0 ? stockBounds.height() : 100.0;
        m_originX = stockBounds.minPoint.x;
        m_originY = stockBounds.minPoint.y;
    }

    const int w = std::max(2, static_cast<int>(std::round(physW / m_resolutionMm)));
    const int h = std::max(2, static_cast<int>(std::round(physH / m_resolutionMm)));

    m_matrix = relief::HeightfieldMatrix(w, h, physW, physH, static_cast<float>(m_zTop));
    m_toolColorMap.assign(static_cast<size_t>(w) * h, 0);
    m_dirtyRect.reset();
    m_dirtyRect.expand(0, 0, w - 1, h - 1);

    m_isValid = !m_matrix.empty();
    return m_isValid;
}

void SimulationBlock::reset() {
    if (!m_isValid || m_matrix.empty()) return;
    m_matrix.fill(static_cast<float>(m_zTop));
    std::fill(m_toolColorMap.begin(), m_toolColorMap.end(), 0);
    m_dirtyRect.reset();
    m_dirtyRect.expand(0, 0, m_matrix.width() - 1, m_matrix.height() - 1);
}

void SimulationBlock::clear() {
    m_matrix.clear();
    m_toolColorMap.clear();
    m_dirtyRect.reset();
    m_isValid = false;
}

core::Point2D SimulationBlock::gridToWorld(int gx, int gy) const noexcept {
    const auto phys = m_matrix.gridToPhysical(gx, gy);
    return core::Point2D(m_originX + phys.x, m_originY + phys.y);
}

std::pair<int, int> SimulationBlock::worldToGrid(double wx, double wy) const noexcept {
    const double px = wx - m_originX;
    const double py = wy - m_originY;
    return m_matrix.physicalToGrid(px, py);
}

void SimulationBlock::appendToolpathSegments(const Toolpath& toolpath, std::vector<SimMotionSegment>& outSegments) {
    if (toolpath.points.empty()) return;

    postp::ToolpathPoint prevPt;
    bool hasPrev = false;

    for (const auto& pt : toolpath.points) {
        if (pt.motion == postp::MotionType::Rapid) {
            prevPt = pt;
            hasPrev = true;
            continue;
        }

        if (hasPrev) {
            if (pt.isArc || pt.motion == postp::MotionType::ArcCW || pt.motion == postp::MotionType::ArcCCW) {
                const double cx = prevPt.x + pt.i;
                const double cy = prevPt.y + pt.j;
                const double r = std::hypot(pt.i, pt.j);
                if (r > 1e-4) {
                    const double th0 = std::atan2(prevPt.y - cy, prevPt.x - cx);
                    double th1 = std::atan2(pt.y - cy, pt.x - cx);
                    const bool isCW = (pt.motion == postp::MotionType::ArcCW);
                    if (isCW && th1 >= th0) th1 -= 2.0 * std::numbers::pi;
                    else if (!isCW && th1 <= th0) th1 += 2.0 * std::numbers::pi;
                    const double sweep = std::abs(th1 - th0);
                    const int steps = std::clamp(static_cast<int>(std::ceil(sweep / (10.0 * (std::numbers::pi / 180.0)))), 8, 36);
                    postp::ToolpathPoint lastSub = prevPt;
                    for (int s = 1; s <= steps; ++s) {
                        const double frac = static_cast<double>(s) / steps;
                        const double th = th0 + frac * (th1 - th0);
                        postp::ToolpathPoint chordPt = pt;
                        chordPt.motion = postp::MotionType::LinearFeed;
                        chordPt.x = cx + r * std::cos(th);
                        chordPt.y = cy + r * std::sin(th);
                        chordPt.z = prevPt.z + frac * (pt.z - prevPt.z);
                        outSegments.push_back({lastSub, chordPt, toolpath.tool, toolpath.id});
                        lastSub = chordPt;
                    }
                } else {
                    outSegments.push_back({prevPt, pt, toolpath.tool, toolpath.id});
                }
            } else {
                outSegments.push_back({prevPt, pt, toolpath.tool, toolpath.id});
            }
        } else {
            // Plunge point without prior feed
            outSegments.push_back({pt, pt, toolpath.tool, toolpath.id});
        }
        prevPt = pt;
        hasPrev = true;
    }
}

void SimulationBlock::applyCutSegment(
    const postp::ToolpathPoint& p0,
    const postp::ToolpathPoint& p1,
    const db::ToolDefinition& tool,
    int toolId
) {
    if (!m_isValid || m_matrix.empty()) return;
    const PreparedToolProfile prof = prepareToolProfile(tool);
    applyCutSegmentPreparedInRows(
        m_matrix, m_toolColorMap, m_originX, m_originY, m_zTop, m_zBottom,
        p0, p1, prof, toolId, 0, m_matrix.height() - 1, m_dirtyRect);
}

void SimulationBlock::applySegmentsBatch(
    const SimMotionSegment* segments,
    size_t count,
    std::function<void(int current, int total)> progress,
    std::function<bool()> cancellationCheck
) {
    if (!m_isValid || m_matrix.empty() || !segments || count == 0) return;

    const int gridH = m_matrix.height();
    const int total = static_cast<int>(count);

    // Precompute distinct tool profiles (usually 1 profile for the entire toolpath)
    std::vector<PreparedToolProfile> profiles;
    std::vector<db::ToolDefinition> profileTools;
    std::vector<size_t> segProfileIdx(count, 0);

    for (size_t i = 0; i < count; ++i) {
        const auto& tool = segments[i].tool;
        size_t found = profiles.size();
        for (size_t k = 0; k < profileTools.size(); ++k) {
            if (sameToolDefinition(profileTools[k], tool)) {
                found = k;
                break;
            }
        }
        if (found == profiles.size()) {
            profileTools.push_back(tool);
            profiles.push_back(prepareToolProfile(tool));
        }
        segProfileIdx[i] = found;
    }

    if (count < 64 || gridH < 64) {
        for (size_t i = 0; i < count; ++i) {
            if (cancellationCheck && ((i & 255) == 0 || i == count - 1) && cancellationCheck()) {
                return;
            }
            const auto& seg = segments[i];
            applyCutSegmentPreparedInRows(
                m_matrix, m_toolColorMap, m_originX, m_originY, m_zTop, m_zBottom,
                seg.p0, seg.p1, profiles[segProfileIdx[i]], seg.toolId,
                0, gridH - 1, m_dirtyRect);
            if (progress && ((i % 200) == 0 || i == count - 1)) {
                progress(static_cast<int>(i + 1), total);
            }
        }
        return;
    }

    const double dyCell = m_matrix.deltaY();
    const double invDy = (dyCell > 0.0) ? (1.0 / dyCell) : 1.0;
    const double blockMinX = m_originX;
    const double blockMaxX = m_originX + m_matrix.physicalWidth();
    const double blockMinY = m_originY;
    const double blockMaxY = m_originY + m_matrix.physicalHeight();

    struct SegYBounds {
        int gy0{0};
        int gy1{-1};
    };
    std::vector<SegYBounds> yBounds(count);

    for (size_t i = 0; i < count; ++i) {
        const auto& seg = segments[i];
        const auto& prof = profiles[segProfileIdx[i]];
        if (prof.toolRadius <= 0.0) continue;

        const double minPossibleZ = std::min(seg.p0.z, seg.p1.z) + prof.minZOffset;
        if (minPossibleZ >= m_zTop) continue;

        const double r = prof.toolRadius;
        const double minX = std::min(seg.p0.x, seg.p1.x) - r;
        const double maxX = std::max(seg.p0.x, seg.p1.x) + r;
        const double minY = std::min(seg.p0.y, seg.p1.y) - r;
        const double maxY = std::max(seg.p0.y, seg.p1.y) + r;

        if (maxX < blockMinX || minX > blockMaxX || maxY < blockMinY || minY > blockMaxY) {
            continue;
        }

        int gy0 = std::clamp(static_cast<int>(std::floor((minY - m_originY) * invDy)), 0, gridH - 1);
        int gy1 = std::clamp(static_cast<int>(std::floor((maxY - m_originY) * invDy)), 0, gridH - 1);
        if (gy0 > gy1) std::swap(gy0, gy1);
        yBounds[i] = {gy0, gy1};
    }

    constexpr int kStripRows = 32;
    const int numStrips = (gridH + kStripRows - 1) / kStripRows;
    std::vector<SimDirtyRect> stripDirty(static_cast<size_t>(numStrips));

    constexpr size_t kChunkSize = 1024;
    for (size_t chunkStart = 0; chunkStart < count; chunkStart += kChunkSize) {
        if (cancellationCheck && cancellationCheck()) {
            return;
        }
        const size_t chunkEnd = std::min(count, chunkStart + kChunkSize);

        for (auto& d : stripDirty) {
            d.reset();
        }

#if defined(_OPENMP)
#pragma omp parallel for schedule(dynamic, 1)
#endif
        for (int stripIdx = 0; stripIdx < numStrips; ++stripIdx) {
            const int r0 = stripIdx * kStripRows;
            const int r1 = std::min(gridH - 1, r0 + kStripRows - 1);
            SimDirtyRect& localDirty = stripDirty[static_cast<size_t>(stripIdx)];

            for (size_t idx = chunkStart; idx < chunkEnd; ++idx) {
                const auto& yb = yBounds[idx];
                if (yb.gy0 > yb.gy1 || yb.gy0 > r1 || yb.gy1 < r0) {
                    continue;
                }
                const auto& seg = segments[idx];
                applyCutSegmentPreparedInRows(
                    m_matrix, m_toolColorMap, m_originX, m_originY, m_zTop, m_zBottom,
                    seg.p0, seg.p1, profiles[segProfileIdx[idx]], seg.toolId,
                    r0, r1, localDirty);
            }
        }

        for (const auto& d : stripDirty) {
            m_dirtyRect.expand(d);
        }

        if (progress) {
            progress(static_cast<int>(chunkEnd), total);
        }
    }
}

void SimulationBlock::applyToolpath(
    const Toolpath& toolpath,
    std::function<void(int current, int total)> progress,
    std::function<bool()> cancellationCheck
) {
    if (!m_isValid || toolpath.points.empty()) return;

    std::vector<SimMotionSegment> segments;
    segments.reserve(toolpath.points.size());
    appendToolpathSegments(toolpath, segments);

    applySegmentsBatch(segments.data(), segments.size(), std::move(progress), std::move(cancellationCheck));
}

bool SimulationBlock::deleteWasteMaterial(double clickX, double clickY, double tolerance) {
    if (!m_isValid || m_matrix.empty()) return false;

    auto [gx, gy] = worldToGrid(clickX, clickY);
    const int w = m_matrix.width();
    const int h = m_matrix.height();

    if (gx < 0 || gx >= w || gy < 0 || gy >= h) return false;

    const double thresholdZ = m_zBottom + tolerance;

    // If clicked cell is already a through-cut, search nearby for an un-erased cell
    if (m_matrix.get(gx, gy) <= thresholdZ) {
        bool found = false;
        for (int dy = -2; dy <= 2 && !found; ++dy) {
            for (int dx = -2; dx <= 2 && !found; ++dx) {
                const int nx = std::clamp(gx + dx, 0, w - 1);
                const int ny = std::clamp(gy + dy, 0, h - 1);
                if (m_matrix.get(nx, ny) > thresholdZ) {
                    gx = nx;
                    gy = ny;
                    found = true;
                }
            }
        }
        if (!found) return false;
    }

    // 2D Breadth-First Search (BFS) Flood Fill over the isolated island
    std::vector<uint8_t> visited(static_cast<size_t>(w) * h, 0);
    std::queue<std::pair<int, int>> q;

    q.push({gx, gy});
    visited[static_cast<size_t>(gy) * w + gx] = 1;

    size_t erasedCount = 0;
    const float erasedZ = static_cast<float>(m_zBottom);

    static constexpr int dX[4] = {1, -1, 0, 0};
    static constexpr int dY[4] = {0, 0, 1, -1};

    while (!q.empty()) {
        const auto [cx, cy] = q.front();
        q.pop();

        m_matrix.set(cx, cy, erasedZ);
        m_dirtyRect.expand(cx, cy, cx, cy);
        ++erasedCount;

        for (int i = 0; i < 4; ++i) {
            const int nx = cx + dX[i];
            const int ny = cy + dY[i];

            if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                const size_t nIdx = static_cast<size_t>(ny) * w + nx;
                if (!visited[nIdx]) {
                    visited[nIdx] = 1;
                    const float zVal = m_matrix.get(nx, ny);
                    // Continue flood filling as long as cell is not a through-cut boundary
                    if (zVal > thresholdZ) {
                        q.push({nx, ny});
                    }
                }
            }
        }
    }

    return erasedCount > 0;
}

relief::ReliefLayer SimulationBlock::toReliefLayer(const std::string& layerName) const {
    return relief::ReliefLayer(layerName, m_matrix, relief::BlendMode::Add);
}

} // namespace degmill::cam
