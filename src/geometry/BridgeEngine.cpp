// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "BridgeEngine.hpp"
#include "BezierCurve.hpp"
#include <cmath>
#include <algorithm>
#include <limits>

namespace degmill::geometry {

std::vector<core::Point2D> BridgeEngine::tessellate(const core::Polyline& poly, double tol) {
    std::vector<core::Point2D> result;
    const size_t count = poly.pointCount();
    if (count == 0) return result;

    for (size_t i = 0; i < count; ++i) {
        const auto& nA = poly.nodeAt(i);
        const size_t nextIdx = (i + 1) % count;
        const auto& nB = poly.nodeAt(nextIdx);

        if (i + 1 < count || poly.isClosed()) {
            if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
                const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
                for (const auto& bez : beziers) {
                    CubicBezier cb(bez.p0, bez.p1, bez.p2, bez.p3);
                    auto pts = cb.tessellate(tol);
                    for (size_t k = 0; k + 1 < pts.size(); ++k) {
                        result.push_back(pts[k]);
                    }
                }
                continue;
            }
            if (nA.hasHandleOut || nB.hasHandleIn) {
                core::Point2D hA = nA.hasHandleOut ? nA.handleOut : nA.point;
                core::Point2D hB = nB.hasHandleIn ? nB.handleIn : nB.point;
                CubicBezier bez(nA.point, hA, hB, nB.point);
                auto pts = bez.tessellate(tol);
                for (size_t k = 0; k + 1 < pts.size(); ++k) {
                    result.push_back(pts[k]);
                }
                continue;
            }
        }
        result.push_back(nA.point);
    }

    if (poly.isClosed() && !result.empty() && result.front().distanceTo(result.back()) > 1e-4) {
        result.push_back(result.front());
    }

    return result;
}

namespace {

struct PathCumulative {
    std::vector<double> cumDist;
    double totalLength{0.0};
};

PathCumulative computeCumulativeDistances(const std::vector<core::Point2D>& pts) {
    PathCumulative res;
    if (pts.size() < 2) return res;

    res.cumDist.resize(pts.size(), 0.0);
    double accum = 0.0;
    for (size_t i = 1; i < pts.size(); ++i) {
        accum += pts[i - 1].distanceTo(pts[i]);
        res.cumDist[i] = accum;
    }
    res.totalLength = accum;
    return res;
}

core::Point2D sampleAtDistance(const std::vector<core::Point2D>& pts,
                              const PathCumulative& pc,
                              double dist) {
    if (pts.empty()) return core::Point2D(0.0, 0.0);
    if (pts.size() == 1 || pc.totalLength <= 1e-9) return pts.front();

    double d = dist;
    while (d < 0.0) d += pc.totalLength;
    while (d > pc.totalLength) d -= pc.totalLength;

    auto it = std::lower_bound(pc.cumDist.begin(), pc.cumDist.end(), d);
    if (it == pc.cumDist.begin()) return pts.front();
    if (it == pc.cumDist.end()) return pts.back();

    size_t idx = std::distance(pc.cumDist.begin(), it);
    size_t prevIdx = idx - 1;

    double segLen = pc.cumDist[idx] - pc.cumDist[prevIdx];
    if (segLen < 1e-9) return pts[prevIdx];

    double frac = (d - pc.cumDist[prevIdx]) / segLen;
    return pts[prevIdx] + (pts[idx] - pts[prevIdx]) * frac;
}

bool isCornerVertex(const core::Polyline& poly, const core::Point2D& pt, double radius) {
    const size_t count = poly.pointCount();
    if (count < 3) return false;

    for (size_t i = 0; i < count; ++i) {
        const auto& node = poly.nodeAt(i);
        if (node.point.distanceTo(pt) <= radius) {
            // Check tangent deviation between incoming and outgoing
            size_t prevIdx = (i == 0) ? (poly.isClosed() ? count - 1 : 0) : i - 1;
            size_t nextIdx = (i + 1 == count) ? (poly.isClosed() ? 0 : count - 1) : i + 1;
            if (prevIdx == i || nextIdx == i) continue;

            core::Point2D vIn = node.point - poly.nodeAt(prevIdx).point;
            core::Point2D vOut = poly.nodeAt(nextIdx).point - node.point;
            double lenIn = vIn.length();
            double lenOut = vOut.length();
            if (lenIn > 1e-6 && lenOut > 1e-6) {
                double dot = (vIn.x * vOut.x + vIn.y * vOut.y) / (lenIn * lenOut);
                dot = std::clamp(dot, -1.0, 1.0);
                double angleDeg = std::acos(dot) * (180.0 / 3.14159265358979323846);
                if (angleDeg > 35.0) { // Corner > 35 degrees deflection
                    return true;
                }
            }
        }
    }
    return false;
}

} // namespace

void BridgeEngine::autoAddBridges(core::Polyline& poly, const BridgeParams& params) {
    auto pts = tessellate(poly, 0.02);
    if (pts.size() < 2) return;

    auto pc = computeCumulativeDistances(pts);
    if (pc.totalLength < 1e-3) return;

    // Clear existing bridges first
    poly.clearBridges();

    std::vector<double> targetDistances;

    if (params.distribution == BridgeDistribution::ConstantNumber) {
        const int n = std::max(1, static_cast<int>(std::round(params.value)));
        if (params.onStartPoint) {
            targetDistances.push_back(0.0);
            for (int i = 1; i < n; ++i) {
                targetDistances.push_back(static_cast<double>(i) * (pc.totalLength / n));
            }
        } else {
            for (int i = 0; i < n; ++i) {
                targetDistances.push_back((static_cast<double>(i) + 0.5) * (pc.totalLength / n));
            }
        }
    } else if (params.distribution == BridgeDistribution::ConstantSpacing) {
        const double spacing = std::max(1.0, params.value);
        const int n = std::max(1, static_cast<int>(std::round(pc.totalLength / spacing)));
        const double step = pc.totalLength / n;
        if (params.onStartPoint) {
            for (int i = 0; i < n; ++i) {
                targetDistances.push_back(static_cast<double>(i) * step);
            }
        } else {
            for (int i = 0; i < n; ++i) {
                targetDistances.push_back((static_cast<double>(i) + 0.5) * step);
            }
        }
    } else { // AdaptiveSpacing
        const double spacing = std::max(1.0, params.value);
        const int n = std::max(1, static_cast<int>(std::round(pc.totalLength / spacing)));
        const double step = pc.totalLength / n;
        for (int i = 0; i < n; ++i) {
            double d = (params.onStartPoint && i == 0) ? 0.0 : ((static_cast<double>(i) + 0.5) * step);
            core::Point2D candPt = sampleAtDistance(pts, pc, d);
            if (isCornerVertex(poly, candPt, params.length * 0.6)) {
                // Nudge away from corner along path
                d = std::clamp(d + params.length * 0.8, 0.0, pc.totalLength);
            }
            targetDistances.push_back(d);
        }
    }

    // Populate bridges on the polyline
    for (double d : targetDistances) {
        core::VectorBridge b;
        b.position = sampleAtDistance(pts, pc, d);
        b.length = std::max(0.5, params.length);
        b.thickness = std::max(0.1, params.thickness);
        b.is3D = params.is3D;
        poly.addBridge(b);
    }
}

void BridgeEngine::updateAllBridges(core::Polyline& poly, double length, double thickness, bool is3D) {
    for (auto& b : poly.bridges()) {
        b.length = std::max(0.5, length);
        b.thickness = std::max(0.1, thickness);
        b.is3D = is3D;
    }
}

void BridgeEngine::removeAllBridges(core::Polyline& poly) noexcept {
    poly.clearBridges();
}

core::Point2D BridgeEngine::projectOntoPolyline(const core::Polyline& poly, const core::Point2D& pt) {
    auto pts = tessellate(poly, 0.02);
    if (pts.empty()) return pt;
    if (pts.size() == 1) return pts.front();

    double bestDistSq = std::numeric_limits<double>::max();
    core::Point2D bestProj = pts.front();

    for (size_t i = 1; i < pts.size(); ++i) {
        const auto& A = pts[i - 1];
        const auto& B = pts[i];
        const double dx = B.x - A.x;
        const double dy = B.y - A.y;
        const double lenSq = dx * dx + dy * dy;

        double t = 0.0;
        if (lenSq > 1e-12) {
            t = std::clamp(((pt.x - A.x) * dx + (pt.y - A.y) * dy) / lenSq, 0.0, 1.0);
        }
        core::Point2D proj(A.x + t * dx, A.y + t * dy);
        double distSq = pt.distanceToSq(proj);
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            bestProj = proj;
        }
    }
    return bestProj;
}

core::Point2D BridgeEngine::tangentAtPoint(const core::Polyline& poly, const core::Point2D& pt) {
    auto pts = tessellate(poly, 0.02);
    if (pts.size() < 2) return core::Point2D(1.0, 0.0);

    double bestDistSq = std::numeric_limits<double>::max();
    core::Point2D bestTangent(1.0, 0.0);

    for (size_t i = 1; i < pts.size(); ++i) {
        const auto& A = pts[i - 1];
        const auto& B = pts[i];
        const double dx = B.x - A.x;
        const double dy = B.y - A.y;
        const double lenSq = dx * dx + dy * dy;

        double t = 0.0;
        if (lenSq > 1e-12) {
            t = std::clamp(((pt.x - A.x) * dx + (pt.y - A.y) * dy) / lenSq, 0.0, 1.0);
        }
        core::Point2D proj(A.x + t * dx, A.y + t * dy);
        double distSq = pt.distanceToSq(proj);
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            double len = std::hypot(dx, dy);
            if (len > 1e-6) {
                bestTangent = core::Point2D(dx / len, dy / len);
            }
        }
    }
    return bestTangent;
}

bool BridgeEngine::insertBridgeAtPoint(core::Polyline& poly, const core::Point2D& targetPt,
                                      double length, double thickness, bool is3D) {
    core::Point2D proj = projectOntoPolyline(poly, targetPt);
    core::VectorBridge b;
    b.position = proj;
    b.length = std::max(0.5, length);
    b.thickness = std::max(0.1, thickness);
    b.is3D = is3D;
    poly.addBridge(b);
    return true;
}

int BridgeEngine::findNearestBridge(const core::Polyline& poly, const core::Point2D& pt, double maxDist) {
    const auto& bridges = poly.bridges();
    if (bridges.empty()) return -1;

    int bestIdx = -1;
    double bestDistSq = maxDist * maxDist;

    for (size_t i = 0; i < bridges.size(); ++i) {
        double dSq = pt.distanceToSq(bridges[i].position);
        if (dSq < bestDistSq) {
            bestDistSq = dSq;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

bool BridgeEngine::moveBridge(core::Polyline& poly, size_t bridgeIndex, const core::Point2D& targetPt) {
    if (bridgeIndex >= poly.bridges().size()) return false;
    poly.bridges()[bridgeIndex].position = projectOntoPolyline(poly, targetPt);
    return true;
}

bool BridgeEngine::resizeBridge(core::Polyline& poly, size_t bridgeIndex, double newLength) {
    if (bridgeIndex >= poly.bridges().size()) return false;
    poly.bridges()[bridgeIndex].length = std::max(0.5, newLength);
    return true;
}

} // namespace degmill::geometry
