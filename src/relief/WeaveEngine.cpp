// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "WeaveEngine.hpp"
#include "ReliefCompositor.hpp"
#include "ReliefCurveUtils.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <queue>
#include <utility>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

namespace {

struct WeaveSegment {
    double ax{0.0}, ay{0.0};
    double bx{0.0}, by{0.0};
    double tx{1.0}, ty{0.0};
    double nx{0.0}, ny{1.0};
    double len{0.0};
    double s0{0.0}, s1{0.0};
    double miterStartKx{1.0}, miterStartKy{0.0};
    double miterEndKx{1.0}, miterEndKy{0.0};
    double minX{0.0}, maxX{0.0};
    double minY{0.0}, maxY{0.0};
};

struct CrossingEvent {
    size_t ribbonIdx{0};
    double s{0.0};
    int crossingId{0};
    int sign{0}; // +1 = Over, -1 = Under
    int partnerEventIdx{-1};
};

struct PreparedRibbon {
    std::vector<WeaveSegment> segments;
    core::BoundingBox2D bbox;
    double totalLen{0.0};
    bool isClosed{false};
    std::vector<int> eventIndices;
};

double wrappedArcDistance(double sA, double sB, double totalLen, bool isClosed) noexcept {
    double d = std::abs(sA - sB);
    if (isClosed && totalLen > 1e-6) {
        d = std::min(d, totalLen - d);
    }
    return d;
}

bool segmentIntersect2D(
    const WeaveSegment& a,
    const WeaveSegment& b,
    double& outTA,
    double& outTB
) noexcept {
    const double rx = a.bx - a.ax;
    const double ry = a.by - a.ay;
    const double sx = b.bx - b.ax;
    const double sy = b.by - b.ay;
    const double denom = rx * sy - ry * sx;
    if (std::abs(denom) < 1e-9) {
        return false;
    }
    const double qpx = b.ax - a.ax;
    const double qpy = b.ay - a.ay;
    const double t = (qpx * sy - qpy * sx) / denom;
    const double u = (qpx * ry - qpy * rx) / denom;
    if (t >= -1e-4 && t <= 1.0 + 1e-4 && u >= -1e-4 && u <= 1.0 + 1e-4) {
        outTA = std::clamp(t, 0.0, 1.0);
        outTB = std::clamp(u, 0.0, 1.0);
        return true;
    }
    return false;
}

std::vector<PreparedRibbon> prepareWeaveRibbons(
    const WeaveParameters& params,
    double expandMargin,
    std::vector<CrossingEvent>& outEvents
) {
    std::vector<PreparedRibbon> ribbons;
    ribbons.reserve(params.ribbons.size());

    for (const auto& poly : params.ribbons) {
        if (poly.pointCount() < 2) continue;
        std::vector<core::Point2D> pts = tessellatePolylinePoints(poly, 0.05);
        if (pts.size() < 2) continue;

        PreparedRibbon rib;
        rib.isClosed = poly.isClosed();
        const size_t n = pts.size();
        const size_t segCount = rib.isClosed ? n : (n - 1);
        rib.segments.reserve(segCount);

        double accLen = 0.0;
        for (size_t i = 0; i < segCount; ++i) {
            const auto& a = pts[i];
            const auto& b = pts[(i + 1) % n];
            const double dx = b.x - a.x;
            const double dy = b.y - a.y;
            const double len = std::hypot(dx, dy);
            if (len < 1e-7) continue;

            WeaveSegment seg;
            seg.ax = a.x;
            seg.ay = a.y;
            seg.bx = b.x;
            seg.by = b.y;
            seg.len = len;
            seg.tx = dx / len;
            seg.ty = dy / len;
            seg.nx = -seg.ty;
            seg.ny = seg.tx;
            seg.s0 = accLen;
            accLen += len;
            seg.s1 = accLen;
            seg.minX = std::min(a.x, b.x) - expandMargin;
            seg.maxX = std::max(a.x, b.x) + expandMargin;
            seg.minY = std::min(a.y, b.y) - expandMargin;
            seg.maxY = std::max(a.y, b.y) + expandMargin;
            rib.bbox.expandToInclude(a);
            rib.bbox.expandToInclude(b);
            rib.segments.push_back(seg);
        }

        if (rib.segments.empty() || accLen < 1e-7) continue;
        rib.totalLen = accLen;

        const size_t m = rib.segments.size();
        for (size_t i = 0; i < m; ++i) {
            if (i > 0 || rib.isClosed) {
                const auto& prev = rib.segments[(i + m - 1) % m];
                const double kx = prev.tx + rib.segments[i].tx;
                const double ky = prev.ty + rib.segments[i].ty;
                const double kLen = std::hypot(kx, ky);
                rib.segments[i].miterStartKx = (kLen > 1e-5) ? (kx / kLen) : rib.segments[i].tx;
                rib.segments[i].miterStartKy = (kLen > 1e-5) ? (ky / kLen) : rib.segments[i].ty;
            } else {
                rib.segments[i].miterStartKx = rib.segments[i].tx;
                rib.segments[i].miterStartKy = rib.segments[i].ty;
            }
            if (i + 1 < m || rib.isClosed) {
                const auto& next = rib.segments[(i + 1) % m];
                const double kx = rib.segments[i].tx + next.tx;
                const double ky = rib.segments[i].ty + next.ty;
                const double kLen = std::hypot(kx, ky);
                rib.segments[i].miterEndKx = (kLen > 1e-5) ? (kx / kLen) : rib.segments[i].tx;
                rib.segments[i].miterEndKy = (kLen > 1e-5) ? (ky / kLen) : rib.segments[i].ty;
            } else {
                rib.segments[i].miterEndKx = rib.segments[i].tx;
                rib.segments[i].miterEndKy = rib.segments[i].ty;
            }
        }

        ribbons.push_back(std::move(rib));
    }

    const double minSelfCrossSep = std::max(params.ribbonWidth * 1.5, 1.0);
    const double dupCrossDist = std::max(0.15, params.ribbonWidth * 0.25);
    int nextCrossingId = 0;

    for (size_t rA = 0; rA < ribbons.size(); ++rA) {
        for (size_t rB = rA; rB < ribbons.size(); ++rB) {
            const auto& ribA = ribbons[rA];
            const auto& ribB = ribbons[rB];
            if (ribA.bbox.maxPoint.x < ribB.bbox.minPoint.x - 1e-3 ||
                ribA.bbox.minPoint.x > ribB.bbox.maxPoint.x + 1e-3 ||
                ribA.bbox.maxPoint.y < ribB.bbox.minPoint.y - 1e-3 ||
                ribA.bbox.minPoint.y > ribB.bbox.maxPoint.y + 1e-3) {
                continue;
            }

            const size_t nA = ribA.segments.size();
            const size_t nB = ribB.segments.size();
            for (size_t i = 0; i < nA; ++i) {
                const auto& segA = ribA.segments[i];
                const size_t jStart = (rA == rB) ? (i + 2) : 0;
                for (size_t j = jStart; j < nB; ++j) {
                    if (rA == rB && ribA.isClosed && i == 0 && j + 1 == nB) {
                        continue;
                    }
                    const auto& segB = ribB.segments[j];
                    if (std::max(segA.ax, segA.bx) < std::min(segB.ax, segB.bx) - 1e-4 ||
                        std::min(segA.ax, segA.bx) > std::max(segB.ax, segB.bx) + 1e-4 ||
                        std::max(segA.ay, segA.by) < std::min(segB.ay, segB.by) - 1e-4 ||
                        std::min(segA.ay, segA.by) > std::max(segB.ay, segB.by) + 1e-4) {
                        continue;
                    }

                    double tA = 0.0, tB = 0.0;
                    if (!segmentIntersect2D(segA, segB, tA, tB)) {
                        continue;
                    }
                    const double sA = segA.s0 + tA * segA.len;
                    const double sB = segB.s0 + tB * segB.len;
                    if (rA == rB && wrappedArcDistance(sA, sB, ribA.totalLen, ribA.isClosed) < minSelfCrossSep) {
                        continue;
                    }

                    // Deduplicate nearby vertex-split intersections
                    bool duplicate = false;
                    for (int eIdx : ribA.eventIndices) {
                        const auto& ex = outEvents[static_cast<size_t>(eIdx)];
                        const auto& partner = outEvents[static_cast<size_t>(ex.partnerEventIdx)];
                        if (partner.ribbonIdx == rB &&
                            wrappedArcDistance(ex.s, sA, ribA.totalLen, ribA.isClosed) < dupCrossDist &&
                            wrappedArcDistance(partner.s, sB, ribB.totalLen, ribB.isClosed) < dupCrossDist) {
                            duplicate = true;
                            break;
                        }
                    }
                    if (duplicate) continue;

                    const int cid = nextCrossingId++;
                    const int idxA = static_cast<int>(outEvents.size());
                    const int idxB = idxA + 1;
                    outEvents.push_back({rA, sA, cid, 0, idxB});
                    outEvents.push_back({rB, sB, cid, 0, idxA});
                    ribbons[rA].eventIndices.push_back(idxA);
                    ribbons[rB].eventIndices.push_back(idxB);
                }
            }
        }
    }

    // Order events along each ribbon and propagate alternating Over/Under signs via BFS
    for (auto& rib : ribbons) {
        std::sort(rib.eventIndices.begin(), rib.eventIndices.end(),
                  [&](int a, int b) {
                      return outEvents[static_cast<size_t>(a)].s < outEvents[static_cast<size_t>(b)].s;
                  });
    }

    std::vector<std::vector<int>> ribbonNeighbors(outEvents.size());
    for (const auto& rib : ribbons) {
        const size_t k = rib.eventIndices.size();
        for (size_t idx = 0; idx + 1 < k; ++idx) {
            const int e0 = rib.eventIndices[idx];
            const int e1 = rib.eventIndices[idx + 1];
            ribbonNeighbors[static_cast<size_t>(e0)].push_back(e1);
            ribbonNeighbors[static_cast<size_t>(e1)].push_back(e0);
        }
        if (rib.isClosed && k >= 2) {
            const int e0 = rib.eventIndices.front();
            const int eLast = rib.eventIndices.back();
            ribbonNeighbors[static_cast<size_t>(e0)].push_back(eLast);
            ribbonNeighbors[static_cast<size_t>(eLast)].push_back(e0);
        }
    }

    const int rootSign = params.invertCrossings ? -1 : 1;
    for (size_t start = 0; start < outEvents.size(); ++start) {
        if (outEvents[start].sign != 0) continue;
        std::queue<int> q;
        outEvents[start].sign = rootSign;
        q.push(static_cast<int>(start));

        while (!q.empty()) {
            const int cur = q.front();
            q.pop();
            const int curSign = outEvents[static_cast<size_t>(cur)].sign;
            const int partner = outEvents[static_cast<size_t>(cur)].partnerEventIdx;
            if (partner >= 0 && outEvents[static_cast<size_t>(partner)].sign == 0) {
                outEvents[static_cast<size_t>(partner)].sign = -curSign;
                q.push(partner);
            }
            for (int nb : ribbonNeighbors[static_cast<size_t>(cur)]) {
                if (outEvents[static_cast<size_t>(nb)].sign == 0) {
                    outEvents[static_cast<size_t>(nb)].sign = -curSign;
                    q.push(nb);
                }
            }
        }
    }

    return ribbons;
}

} // anonymous namespace

bool WeaveEngine::isValidConfig(const WeaveParameters& params, std::string* outReason) {
    bool hasRibbon = false;
    for (const auto& poly : params.ribbons) {
        if (poly.pointCount() >= 2) {
            hasRibbon = true;
            break;
        }
    }
    if (!hasRibbon) {
        if (outReason) *outReason = "Select at least one open or closed vector for weave ribbons.";
        return false;
    }
    if (params.ribbonWidth <= 1e-4) {
        if (outReason) *outReason = "Ribbon width must be greater than zero.";
        return false;
    }
    return true;
}

bool WeaveEngine::generateContribution(
    const WeaveParameters& params,
    const core::StockMaterial& stock,
    int gridWidth,
    int gridHeight,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    if (!isValidConfig(params)) {
        return false;
    }

    const double halfW = std::max(1e-4, params.ribbonWidth * 0.5);
    const double expandMargin = halfW * 2.25 + 1.0;

    std::vector<CrossingEvent> events;
    const std::vector<PreparedRibbon> ribbons = prepareWeaveRibbons(params, expandMargin, events);
    if (ribbons.empty()) {
        return false;
    }

    core::BoundingBox2D combinedBbox;
    for (const auto& rib : ribbons) {
        combinedBbox.expandToInclude(rib.bbox);
    }
    if (!combinedBbox.isValid) {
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

    const bool useSquareMiter = (params.cornerMode == WeaveCornerMode::Square);
    const double miterLimit = halfW * 2.25;
    const double transitionHalfLen = std::max(params.ribbonWidth * 1.6, 1.0);
    const double gap = params.underOverAltitudeGap;

#if defined(_OPENMP)
#pragma omp parallel for schedule(dynamic, 4)
#endif
    for (int gy = gy0; gy <= gy1; ++gy) {
        const double py = y0 + static_cast<double>(gy) * dy;
        const size_t rowOffset = static_cast<size_t>(gy) * static_cast<size_t>(w);
        for (int gx = gx0; gx <= gx1; ++gx) {
            const double px = x0 + static_cast<double>(gx) * dx;

            bool hitAny = false;
            double bestZ = 0.0;

            for (size_t r = 0; r < ribbons.size(); ++r) {
                const auto& rib = ribbons[r];
                if (px < rib.bbox.minPoint.x - expandMargin || px > rib.bbox.maxPoint.x + expandMargin ||
                    py < rib.bbox.minPoint.y - expandMargin || py > rib.bbox.maxPoint.y + expandMargin) {
                    continue;
                }

                bool hitRib = false;
                double minDist = halfW + 1.0;
                double bestS = 0.0;

                for (const auto& seg : rib.segments) {
                    if (px < seg.minX || px > seg.maxX || py < seg.minY || py > seg.maxY) {
                        continue;
                    }

                    const double vx = px - seg.ax;
                    const double vy = py - seg.ay;
                    double dist = 0.0;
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
                        dist = std::abs(vx * seg.nx + vy * seg.ny);
                        t = std::clamp(along / seg.len, 0.0, 1.0);
                    } else {
                        const double along = vx * seg.tx + vy * seg.ty;
                        t = std::clamp(along / seg.len, 0.0, 1.0);
                        const double cx = seg.ax + t * (seg.bx - seg.ax);
                        const double cy = seg.ay + t * (seg.by - seg.ay);
                        dist = std::hypot(px - cx, py - cy);
                    }

                    if (dist <= halfW && (!hitRib || dist < minDist)) {
                        hitRib = true;
                        minDist = dist;
                        bestS = seg.s0 + t * seg.len;
                    }
                }

                if (!hitRib) continue;

                const double u = std::clamp(minDist / halfW, 0.0, 1.0);
                double profFactor = 1.0;
                if (params.profileShape == RibbonProfileShape::Domed) {
                    profFactor = std::sqrt(std::max(0.0, 1.0 - u * u));
                } else if (params.profileShape == RibbonProfileShape::Bevelled) {
                    profFactor = 1.0 - u;
                }

                // Evaluate crossing modulation in [0, 1] (0 = Under, 0.5 = neutral, 1 = Over)
                double crossNorm = 0.5;
                if (!rib.eventIndices.empty()) {
                    double modSum = 0.0;
                    double wSum = 0.0;
                    for (int eIdx : rib.eventIndices) {
                        const auto& ev = events[static_cast<size_t>(eIdx)];
                        const double ds = wrappedArcDistance(bestS, ev.s, rib.totalLen, rib.isClosed);
                        if (ds < transitionHalfLen) {
                            const double wt = 0.5 * (1.0 + std::cos(std::numbers::pi * ds / transitionHalfLen));
                            modSum += wt * static_cast<double>(ev.sign);
                            wSum += wt;
                        }
                    }
                    const double mod = (wSum > 1e-6) ? std::clamp(modSum / std::max(1.0, wSum), -1.0, 1.0) : 0.0;
                    crossNorm = 0.5 + 0.5 * mod;
                }

                const double ribZ = (params.ribbonHeight + crossNorm * gap) * profFactor + params.zOffset;
                if (!hitAny || ribZ > bestZ) {
                    hitAny = true;
                    bestZ = ribZ;
                }
            }

            if (hitAny) {
                const size_t idx = rowOffset + static_cast<size_t>(gx);
                outContribution.data()[idx] = static_cast<float>(bestZ);
                outCoverageMask[idx] = 255;
            }
        }
    }

    return true;
}

bool WeaveEngine::applyToMatrix(
    HeightfieldMatrix& target,
    const WeaveParameters& params,
    const core::StockMaterial& stock,
    float refZ
) {
    if (target.empty()) return false;
    HeightfieldMatrix contribution;
    std::vector<uint8_t> coverageMask;
    if (!generateContribution(params, stock, target.width(), target.height(), contribution, coverageMask)) {
        return false;
    }

    ReliefCompositor::blendLayer(
        target.data(),
        contribution.data(),
        coverageMask.data(),
        target.width(),
        target.height(),
        params.blendMode,
        1.0f,
        false,
        refZ,
        0);
    return true;
}

HeightfieldMatrix WeaveEngine::generateCelticGrid(
    const CelticGridParameters& params,
    int gridWidth,
    int gridHeight,
    double physicalWidth,
    double physicalHeight
) {
    int w = std::max(1, gridWidth);
    int h = std::max(1, gridHeight);
    HeightfieldMatrix result(w, h, physicalWidth, physicalHeight, 0.0f);

    double dx = result.deltaX();
    double dy = result.deltaY();
    double pX = (params.pitchX > 1e-4) ? params.pitchX : 20.0;
    double pY = (params.pitchY > 1e-4) ? params.pitchY : 20.0;
    double amp = params.amplitude;
    double baseZ = params.baseElevation;

#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        double py = (static_cast<double>(y) + 0.5) * dy;
        size_t rowOffset = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            double px = (static_cast<double>(x) + 0.5) * dx;
            double z1 = std::sin((px / pX) * 2.0 * std::numbers::pi) * amp;
            double z2 = std::cos((py / pY) * 2.0 * std::numbers::pi) * amp;
            double zVal = std::abs(z1 - z2) + baseZ;
            result.data()[rowOffset + x] = static_cast<float>(zVal);
        }
    }

    return result;
}

HeightfieldMatrix WeaveEngine::generateWeave(
    const WeaveParameters& params,
    int gridWidth,
    int gridHeight,
    double physicalWidth,
    double physicalHeight
) {
    if (params.ribbons.empty()) {
        CelticGridParameters cparams;
        cparams.pitchX = params.ribbonWidth * 4.0;
        cparams.pitchY = params.ribbonWidth * 4.0;
        cparams.amplitude = params.ribbonHeight;
        return generateCelticGrid(cparams, gridWidth, gridHeight, physicalWidth, physicalHeight);
    }

    core::StockMaterial stock;
    stock.width = physicalWidth;
    stock.height = physicalHeight;
    stock.origin = core::OriginPosition::BottomLeft;
    HeightfieldMatrix out;
    std::vector<uint8_t> mask;
    if (!generateContribution(params, stock, gridWidth, gridHeight, out, mask)) {
        return HeightfieldMatrix(std::max(1, gridWidth), std::max(1, gridHeight), physicalWidth, physicalHeight, 0.0f);
    }
    return out;
}

} // namespace degmill::relief
