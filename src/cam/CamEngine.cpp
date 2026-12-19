// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "CamEngine.hpp"
#include "Toolpath.hpp"
#include "ToolpathArcFitter.hpp"
#include "geometry/BezierCurve.hpp"
#include "geometry/ClipperEngine.hpp"
#include "clipper2/clipper.h"
#include <cmath>
#include <cstddef>
#include <numbers>
#include <algorithm>
#include <map>
#include <boost/polygon/voronoi.hpp>

namespace {
struct VoronoiPoint {
    int32_t a;
    int32_t b;
    VoronoiPoint(int32_t x, int32_t y) : a(x), b(y) {}
};

struct VoronoiSegment {
    VoronoiPoint p0;
    VoronoiPoint p1;
    VoronoiSegment(int32_t x1, int32_t y1, int32_t x2, int32_t y2) : p0(x1, y1), p1(x2, y2) {}
};
} // namespace

namespace boost::polygon {
template <>
struct geometry_concept<VoronoiPoint> {
    typedef point_concept type;
};
template <>
struct point_traits<VoronoiPoint> {
    typedef int32_t coordinate_type;
    static coordinate_type get(const VoronoiPoint& point, orientation_2d orient) {
        return (orient == HORIZONTAL) ? point.a : point.b;
    }
};
template <>
struct geometry_concept<VoronoiSegment> {
    typedef segment_concept type;
};
template <>
struct segment_traits<VoronoiSegment> {
    typedef int32_t coordinate_type;
    typedef VoronoiPoint point_type;
    static point_type get(const VoronoiSegment& segment, direction_1d dir) {
        return dir.to_int() ? segment.p1 : segment.p0;
    }
};
} // namespace boost::polygon

namespace degmill::cam {

using namespace Clipper2Lib;

static constexpr double CLIPPER_SCALE = 1000000.0; // 1nm precision integer coordinate scale

static PathD polylineToPathD(const core::Polyline& poly) {
    PathD path;
    const size_t count = poly.pointCount();
    if (count == 0) return path;

    for (size_t i = 0; i < count; ++i) {
        const auto& nA = poly.nodeAt(i);
        const size_t nextIdx = (i + 1) % count;
        const auto& nB = poly.nodeAt(nextIdx);

        if (i + 1 < count || poly.isClosed()) {
            if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
                const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
                for (const auto& bez : beziers) {
                    geometry::CubicBezier cb(bez.p0, bez.p1, bez.p2, bez.p3);
                    auto pts = cb.tessellate(0.01);
                    for (size_t k = 0; k + 1 < pts.size(); ++k) {
                        path.push_back(PointD(pts[k].x, pts[k].y));
                    }
                }
                continue;
            }
            if (nA.hasHandleOut || nB.hasHandleIn) {
                core::Point2D hA = nA.hasHandleOut ? nA.handleOut : nA.point;
                core::Point2D hB = nB.hasHandleIn ? nB.handleIn : nB.point;
                geometry::CubicBezier bez(nA.point, hA, hB, nB.point);
                auto pts = bez.tessellate(0.01);
                for (size_t k = 0; k + 1 < pts.size(); ++k) {
                    path.push_back(PointD(pts[k].x, pts[k].y));
                }
                continue;
            }
        }
        path.push_back(PointD(nA.point.x, nA.point.y));
    }

    // Sanitize closed path: remove coincident duplicate closing vertex to prevent zero-length edge divisions
    if (path.size() >= 2) {
        if (std::hypot(path.front().x - path.back().x, path.front().y - path.back().y) < 1e-5) {
            path.pop_back();
        }
    }

    return path;
}

static double pointSegmentDistanceSq(const PointD& p, const PointD& a, const PointD& b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-12) {
        return (p.x - a.x) * (p.x - a.x) + (p.y - a.y) * (p.y - a.y);
    }
    const double t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / lenSq, 0.0, 1.0);
    const double projX = a.x + t * dx;
    const double projY = a.y + t * dy;
    return (p.x - projX) * (p.x - projX) + (p.y - projY) * (p.y - projY);
}

static double minDistanceToPath(const PointD& pt, const PathD& path, bool isClosed = true) {
    if (path.empty()) return 0.0;
    if (path.size() == 1) {
        return std::hypot(pt.x - path[0].x, pt.y - path[0].y);
    }
    double minD2 = std::numeric_limits<double>::max();
    const size_t segCount = isClosed ? path.size() : (path.size() - 1);
    for (size_t i = 0; i < segCount; ++i) {
        const size_t next = (i + 1) % path.size();
        const double d2 = pointSegmentDistanceSq(pt, path[i], path[next]);
        if (d2 < minD2) minD2 = d2;
    }
    return std::sqrt(minD2);
}

static bool isContainedIn(const PathD& inner, const PathD& outer) {
    if (inner.empty() || outer.empty()) return false;
    const RectD bInner = Clipper2Lib::GetBounds(inner);
    const RectD bOuter = Clipper2Lib::GetBounds(outer);
    if (bInner.left < bOuter.left - 1e-3 || bInner.right > bOuter.right + 1e-3 ||
        bInner.top < bOuter.top - 1e-3 || bInner.bottom > bOuter.bottom + 1e-3) {
        return false;
    }
    const size_t n = inner.size();
    const size_t step = std::max(size_t{1}, n / 32);
    for (size_t k = 0; k < n; k += step) {
        if (Clipper2Lib::PointInPolygon(inner[k], outer) == Clipper2Lib::PointInPolygonResult::IsOutside) {
            return false;
        }
    }
    PathsD normInner = {inner};
    PathsD normOuter = {outer};
    if (!Clipper2Lib::IsPositive(inner)) std::reverse(normInner[0].begin(), normInner[0].end());
    if (!Clipper2Lib::IsPositive(outer)) std::reverse(normOuter[0].begin(), normOuter[0].end());
    const PathsD diff = Clipper2Lib::Difference(normInner, normOuter, FillRule::NonZero);
    double diffArea = 0.0;
    for (const auto& d : diff) diffArea += std::abs(Clipper2Lib::Area(d));
    const double innerArea = std::abs(Clipper2Lib::Area(inner));
    return (diffArea <= 0.02 * innerArea);
}

// ---------------------------------------------------------------------------
// Path Geometry Helpers for Ramping and Subpath Sampling
// ---------------------------------------------------------------------------

struct PathDistances {
    std::vector<double> cumDists;
    double totalLength{0.0};
};

static PathDistances computePathDistances(const PathD& path, bool isClosed) {
    PathDistances pd;
    if (path.empty()) return pd;
    pd.cumDists.resize(path.size(), 0.0);
    double accum = 0.0;
    for (size_t i = 1; i < path.size(); ++i) {
        accum += std::hypot(path[i].x - path[i - 1].x, path[i].y - path[i - 1].y);
        pd.cumDists[i] = accum;
    }
    if (isClosed && path.size() >= 2) {
        accum += std::hypot(path[0].x - path.back().x, path[0].y - path.back().y);
    }
    pd.totalLength = accum;
    return pd;
}

static PointD pointAtDistance(const PathD& path, const PathDistances& pd, bool isClosed, double d) {
    if (path.empty()) return PointD(0.0, 0.0);
    if (path.size() == 1 || d <= 0.0) return path.front();
    if (d >= pd.totalLength) return isClosed ? path.front() : path.back();

    for (size_t i = 0; i + 1 < path.size(); ++i) {
        if (d >= pd.cumDists[i] && d <= pd.cumDists[i + 1]) {
            const double segLen = pd.cumDists[i + 1] - pd.cumDists[i];
            if (segLen < 1e-9) return path[i];
            const double t = (d - pd.cumDists[i]) / segLen;
            return PointD(path[i].x + t * (path[i + 1].x - path[i].x),
                          path[i].y + t * (path[i + 1].y - path[i].y));
        }
    }
    if (isClosed && d >= pd.cumDists.back()) {
        const double segLen = pd.totalLength - pd.cumDists.back();
        if (segLen < 1e-9) return path.front();
        const double t = (d - pd.cumDists.back()) / segLen;
        return PointD(path.back().x + t * (path.front().x - path.back().x),
                      path.back().y + t * (path.front().y - path.back().y));
    }
    return path.back();
}

static std::vector<std::pair<PointD, double>> sampleSubpath(const PathD& path, const PathDistances& pd, bool isClosed, double dStart, double dEnd) {
    std::vector<std::pair<PointD, double>> result;
    if (path.empty() || pd.totalLength < 1e-6) return result;

    const bool forward = (dStart <= dEnd);
    const double d0 = std::clamp(std::min(dStart, dEnd), 0.0, pd.totalLength);
    const double d1 = std::clamp(std::max(dStart, dEnd), 0.0, pd.totalLength);

    result.push_back({ pointAtDistance(path, pd, isClosed, d0), d0 });

    for (size_t i = 1; i < path.size(); ++i) {
        if (pd.cumDists[i] > d0 + 1e-5 && pd.cumDists[i] < d1 - 1e-5) {
            result.push_back({ path[i], pd.cumDists[i] });
        }
    }

    if (d1 > d0 + 1e-5) {
        result.push_back({ pointAtDistance(path, pd, isClosed, d1), d1 });
    }

    if (!forward) {
        std::reverse(result.begin(), result.end());
    }
    return result;
}

// ---------------------------------------------------------------------------
// 0. Sequence Optimization and V-Carve Helpers
// ---------------------------------------------------------------------------

namespace {

template <typename T, typename GetPosFunc>
void sortBoustrophedon(std::vector<T>& items, GetPosFunc getPos, bool vertical, bool forwardPrimary, bool startForwardSecondary) {
    if (items.size() <= 1) return;

    // 1. Sort initially by primary coordinate
    std::sort(items.begin(), items.end(), [&](const T& a, const T& b) {
        const auto pA = getPos(a);
        const auto pB = getPos(b);
        const double vA = vertical ? pA.x : pA.y;
        const double vB = vertical ? pB.x : pB.y;
        if (std::abs(vA - vB) > 1e-5) {
            return forwardPrimary ? (vA < vB) : (vA > vB);
        }
        const double sA = vertical ? pA.y : pA.x;
        const double sB = vertical ? pB.y : pB.x;
        return sA < sB;
    });

    // 2. Determine cluster tolerance along primary axis
    std::vector<double> distinctVals;
    for (const auto& item : items) {
        const auto pt = getPos(item);
        const double v = vertical ? pt.x : pt.y;
        if (distinctVals.empty() || std::abs(v - distinctVals.back()) > 1e-4) {
            distinctVals.push_back(v);
        }
    }

    double minDiff = 1e18;
    for (size_t i = 1; i < distinctVals.size(); ++i) {
        const double diff = std::abs(distinctVals[i] - distinctVals[i - 1]);
        if (diff > 1e-4 && diff < minDiff) {
            minDiff = diff;
        }
    }
    const double tol = (minDiff < 1e17) ? (minDiff * 0.5) : 1.0;

    // 3. Group into stripes (columns or rows)
    std::vector<std::vector<T>> stripes;
    std::vector<T> currentStripe;
    currentStripe.push_back(items[0]);
    double stripeAnchor = vertical ? getPos(items[0]).x : getPos(items[0]).y;

    for (size_t i = 1; i < items.size(); ++i) {
        const double v = vertical ? getPos(items[i]).x : getPos(items[i]).y;
        if (std::abs(v - stripeAnchor) <= tol) {
            currentStripe.push_back(items[i]);
        } else {
            stripes.push_back(std::move(currentStripe));
            currentStripe = {items[i]};
            stripeAnchor = v;
        }
    }
    if (!currentStripe.empty()) {
        stripes.push_back(std::move(currentStripe));
    }

    // 4. Sort each stripe alternating forward / reverse
    items.clear();
    for (size_t sIdx = 0; sIdx < stripes.size(); ++sIdx) {
        auto& stripe = stripes[sIdx];
        const bool forward = (sIdx % 2 == 0) ? startForwardSecondary : !startForwardSecondary;
        std::sort(stripe.begin(), stripe.end(), [&](const T& a, const T& b) {
            const auto pA = getPos(a);
            const auto pB = getPos(b);
            const double sA = vertical ? pA.y : pA.x;
            const double sB = vertical ? pB.y : pB.x;
            return forward ? (sA < sB) : (sA > sB);
        });
        items.insert(items.end(), stripe.begin(), stripe.end());
    }
}

template <typename T, typename GetPosFunc>
void sortSpiral(std::vector<T>& items, GetPosFunc getPos, bool outward) {
    if (items.size() <= 1) return;
    double sumX = 0.0, sumY = 0.0;
    for (const auto& it : items) {
        const auto p = getPos(it);
        sumX += p.x;
        sumY += p.y;
    }
    const core::Point2D center(sumX / static_cast<double>(items.size()), sumY / static_cast<double>(items.size()));

    auto computeScore = [&](const T& item) -> double {
        const auto p = getPos(item);
        const double r = std::hypot(p.x - center.x, p.y - center.y);
        const double angle = std::atan2(p.y - center.y, p.x - center.x);
        const double normAngle = (angle + std::numbers::pi) / (2.0 * std::numbers::pi);
        return r * 1000.0 + normAngle;
    };

    std::sort(items.begin(), items.end(), [&](const T& a, const T& b) {
        const double sa = computeScore(a);
        const double sb = computeScore(b);
        return outward ? (sa < sb) : (sa > sb);
    });
}

} // anonymous namespace

std::vector<core::Polyline> CamEngine::sequenceContours(
    const std::vector<core::Polyline>& input,
    const CutSequenceParams& seqParams
) {
    if (input.size() <= 1) return input;
    std::vector<core::Polyline> result = input;

    switch (seqParams.mode) {
        case CutSequenceMode::TextOrder:
            break;
        case CutSequenceMode::LeftToRight:
            sortBoustrophedon(result, [](const core::Polyline& p) { return p.boundingBox().center(); }, true, true, true);
            break;
        case CutSequenceMode::RightToLeft:
            sortBoustrophedon(result, [](const core::Polyline& p) { return p.boundingBox().center(); }, true, false, true);
            break;
        case CutSequenceMode::BottomToTop:
            sortBoustrophedon(result, [](const core::Polyline& p) { return p.boundingBox().center(); }, false, true, true);
            break;
        case CutSequenceMode::TopToBottom:
            sortBoustrophedon(result, [](const core::Polyline& p) { return p.boundingBox().center(); }, false, false, true);
            break;
        case CutSequenceMode::SpiralOut:
            sortSpiral(result, [](const core::Polyline& p) { return p.boundingBox().center(); }, true);
            break;
        case CutSequenceMode::SpiralIn:
            sortSpiral(result, [](const core::Polyline& p) { return p.boundingBox().center(); }, false);
            break;
        case CutSequenceMode::Manual: {
            if (seqParams.guidePoints.size() >= 2) {
                auto computeParam = [&](const core::Point2D& pt) -> double {
                    double bestDistSq = 1e18;
                    double bestS = 0.0;
                    double accumS = 0.0;
                    for (size_t i = 0; i + 1 < seqParams.guidePoints.size(); ++i) {
                        const auto& pA = seqParams.guidePoints[i];
                        const auto& pB = seqParams.guidePoints[i + 1];
                        const double segLen = std::hypot(pB.x - pA.x, pB.y - pA.y);
                        if (segLen < 1e-6) continue;
                        const double t = std::clamp(((pt.x - pA.x) * (pB.x - pA.x) + (pt.y - pA.y) * (pB.y - pA.y)) / (segLen * segLen), 0.0, 1.0);
                        const double px = pA.x + t * (pB.x - pA.x);
                        const double py = pA.y + t * (pB.y - pA.y);
                        const double dSq = (pt.x - px) * (pt.x - px) + (pt.y - py) * (pt.y - py);
                        if (dSq < bestDistSq) {
                            bestDistSq = dSq;
                            bestS = accumS + t * segLen;
                        }
                        accumS += segLen;
                    }
                    return bestS;
                };

                std::sort(result.begin(), result.end(), [&](const core::Polyline& a, const core::Polyline& b) {
                    return computeParam(a.boundingBox().center()) < computeParam(b.boundingBox().center());
                });
                break;
            }
            [[fallthrough]];
        }
        case CutSequenceMode::Optimise: {
            std::vector<core::Polyline> unvisited = result;
            result.clear();
            core::Point2D currentPos(0.0, 0.0);

            while (!unvisited.empty()) {
                size_t bestIdx = 0;
                double bestDistSq = 1e18;
                size_t bestNodeIdx = 0;

                for (size_t i = 0; i < unvisited.size(); ++i) {
                    const auto& poly = unvisited[i];
                    if (poly.pointCount() == 0) continue;

                    if (seqParams.lockStartPoints || !poly.isClosed()) {
                        const double dSq = poly.nodeAt(0).point.distanceToSq(currentPos);
                        if (dSq < bestDistSq) {
                            bestDistSq = dSq;
                            bestIdx = i;
                            bestNodeIdx = 0;
                        }
                    } else {
                        for (size_t n = 0; n < poly.pointCount(); ++n) {
                            const double dSq = poly.nodeAt(n).point.distanceToSq(currentPos);
                            if (dSq < bestDistSq) {
                                bestDistSq = dSq;
                                bestIdx = i;
                                bestNodeIdx = n;
                            }
                        }
                    }
                }

                auto chosenPoly = unvisited[bestIdx];
                unvisited.erase(unvisited.begin() + bestIdx);

                if (!seqParams.lockStartPoints && chosenPoly.isClosed() && bestNodeIdx > 0 && bestNodeIdx < chosenPoly.pointCount()) {
                    chosenPoly.setStartNode(bestNodeIdx);
                }

                if (chosenPoly.pointCount() > 0) {
                    currentPos = chosenPoly.nodeAt(chosenPoly.pointCount() - 1).point;
                }
                result.push_back(chosenPoly);
            }
            break;
        }
    }
    return result;
}

double CamEngine::calculateVCarveMaxDepth(double maxWidth, double toolAngleDeg) {
    if (maxWidth <= 0.0) return 0.0;
    const double angle = (toolAngleDeg > 0.0 && toolAngleDeg < 180.0) ? toolAngleDeg : 90.0;
    const double halfAngleRad = (angle * 0.5 * std::numbers::pi) / 180.0;
    return (maxWidth * 0.5) / std::tan(halfAngleRad);
}

namespace {

struct VCarveShape {
    core::Polyline boundaryPoly;
    PathsD paths; // outer CCW + child holes CW
    double maxWidth{0.0};
    double maxDepth{0.0};
};

static std::vector<VCarveShape> buildVCarveShapes(
    const std::vector<core::Polyline>& vectors,
    double toolAngleDeg,
    double tolerance = 0.01
) {
    std::vector<VCarveShape> shapes;
    if (vectors.empty()) return shapes;

    struct PolyItem {
        core::Polyline poly;
        PathD path;
        int nestingDepth{0};
    };

    std::vector<PolyItem> items;
    items.reserve(vectors.size());
    for (const auto& poly : vectors) {
        if (!poly.isClosed() || poly.pointCount() < 3) continue;
        PathD p = polylineToPathD(poly);
        if (p.size() >= 3) {
            PolyItem item;
            item.poly = poly;
            item.path = std::move(p);
            items.push_back(std::move(item));
        }
    }

    if (items.empty()) return shapes;

    const size_t n = items.size();
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = 0; j < n; ++j) {
            if (i != j && isContainedIn(items[i].path, items[j].path)) {
                items[i].nestingDepth++;
            }
        }
    }

    for (size_t i = 0; i < n; ++i) {
        if (items[i].nestingDepth % 2 == 0) {
            VCarveShape shape;
            shape.boundaryPoly = items[i].poly;

            auto sanitizePath = [](PathD& p) {
                if (p.size() >= 2 && std::hypot(p.front().x - p.back().x, p.front().y - p.back().y) < 1e-5) {
                    p.pop_back();
                }
            };

            PathD outer = items[i].path;
            if (!Clipper2Lib::IsPositive(outer)) {
                std::reverse(outer.begin(), outer.end());
            }
            sanitizePath(outer);
            shape.paths.push_back(outer);

            for (size_t j = 0; j < n; ++j) {
                if (items[j].nestingDepth == items[i].nestingDepth + 1 &&
                    isContainedIn(items[j].path, items[i].path)) {
                    PathD hole = items[j].path;
                    if (Clipper2Lib::IsPositive(hole)) {
                        std::reverse(hole.begin(), hole.end());
                    }
                    sanitizePath(hole);
                    shape.paths.push_back(hole);
                }
            }

            RectD bounds = Clipper2Lib::GetBounds(shape.paths);
            const double maxDim = std::max(bounds.right - bounds.left, bounds.bottom - bounds.top);
            if (maxDim > 0.0) {
                double low = 0.0;
                double high = maxDim * 0.5;
                const double tol = std::max(0.005, tolerance);
                while ((high - low) > tol) {
                    const double mid = (low + high) * 0.5;
                    PathsD inset = Clipper2Lib::InflatePaths(shape.paths, -mid, JoinType::Miter, EndType::Polygon, 5.0);
                    if (!inset.empty()) {
                        low = mid;
                    } else {
                        high = mid;
                    }
                }
                shape.maxWidth = low * 2.0;
            } else {
                shape.maxWidth = 0.0;
            }

            shape.maxDepth = CamEngine::calculateVCarveMaxDepth(shape.maxWidth, toolAngleDeg);
            shapes.push_back(std::move(shape));
        }
    }

    return shapes;
}

} // anonymous namespace

double CamEngine::calculateMaxInscribedWidth(const std::vector<core::Polyline>& vectors, double tolerance) {
    if (vectors.empty()) return 0.0;

    auto shapes = buildVCarveShapes(vectors, 90.0, tolerance);
    if (shapes.empty()) return 0.0;

    double maxW = 0.0;
    for (const auto& sh : shapes) {
        if (sh.maxWidth > maxW) {
            maxW = sh.maxWidth;
        }
    }
    return maxW;
}

// ---------------------------------------------------------------------------
// 1. 2D Profile Toolpath Generation
// ---------------------------------------------------------------------------

std::vector<postp::ToolpathPoint> CamEngine::generateProfileToolpath(
    const std::vector<core::Polyline>& vectors,
    const db::ToolDefinition& tool,
    const ProfileParams& params
) {
    std::vector<postp::ToolpathPoint> pts;
    if (vectors.empty() || tool.diameter <= 0.0) return pts;

    const auto sequencedVectors = sequenceContours(vectors, params.sequence);

    const double toolRadius = tool.diameter * 0.5;
    const double stepdown = std::max(0.1, tool.stepdown > 0.0 ? tool.stepdown : 3.0);
    const double targetTotalDepth = std::abs(params.targetDepth - params.startDepth);
    const JoinType joinType = params.sharpCorners ? JoinType::Miter : JoinType::Round;

    // Helper struct for multi-stage passes
    struct CutPass {
        double zStart{0.0};
        double z{0.0};
        double delta{0.0};
        double feed{2000.0};
        bool isLastPass{false};
    };
    std::vector<CutPass> passPlan;

    if (params.hasFinalPass) {
        // Final Pass:
        // finalPassThickness = mm in Z reserved for finish pass
        // finalPassAllowance = extra radial stock left during roughing to shave off on finish pass
        // finalPassFeedRate = optional feed rate for finish pass
        const double finishThickness = (params.finalPassThickness > 0.0 && params.finalPassThickness < targetTotalDepth)
                                           ? params.finalPassThickness : stepdown;
        const double roughDepth = std::max(0.0, targetTotalDepth - finishThickness);
        const int numRoughPasses = (roughDepth > 1e-4) ? std::max(1, static_cast<int>(std::ceil(roughDepth / stepdown))) : 0;
        const double roughDelta = (params.side == ProfileSide::Outside) ? (toolRadius + params.allowance + params.finalPassAllowance) :
                                  (params.side == ProfileSide::Inside ? -(toolRadius + params.allowance + params.finalPassAllowance) : 0.0);

        double curZ = params.startDepth;
        for (int p = 1; p <= numRoughPasses; ++p) {
            CutPass cp;
            cp.zStart = curZ;
            cp.z = params.startDepth - std::min(roughDepth, p * stepdown);
            cp.delta = roughDelta;
            cp.feed = params.feedRate;
            cp.isLastPass = false;
            passPlan.push_back(cp);
            curZ = cp.z;
        }

        // Final finish pass at full target depth with nominal allowance and finish feed rate
        CutPass finalPass;
        finalPass.zStart = curZ;
        finalPass.z = params.startDepth - targetTotalDepth;
        finalPass.delta = (params.side == ProfileSide::Outside) ? (toolRadius + params.allowance) :
                          (params.side == ProfileSide::Inside ? -(toolRadius + params.allowance) : 0.0);
        finalPass.feed = params.finalPassFeedRate > 0.0 ? params.finalPassFeedRate : params.feedRate;
        finalPass.isLastPass = true;
        passPlan.push_back(finalPass);
    } else if (params.hasAdvancedMode) {
        // Stage 1: Roughing passes with roughingAllowance and roughingFeedRate down to roughingDepthLimit
        const double roughDepth = std::min(targetTotalDepth, std::abs(params.roughingDepthLimit - params.startDepth));
        const int numRoughPasses = std::max(1, static_cast<int>(std::ceil(roughDepth / stepdown)));
        const double roughDelta = (params.side == ProfileSide::Outside) ? (toolRadius + params.roughingAllowance) :
                                  (params.side == ProfileSide::Inside ? -(toolRadius + params.roughingAllowance) : 0.0);

        double curZ = params.startDepth;
        for (int p = 1; p <= numRoughPasses; ++p) {
            CutPass cp;
            cp.zStart = curZ;
            cp.z = params.startDepth - std::min(roughDepth, p * stepdown);
            cp.delta = roughDelta;
            cp.feed = params.roughingFeedRate > 0.0 ? params.roughingFeedRate : params.feedRate;
            cp.isLastPass = false;
            passPlan.push_back(cp);
            curZ = cp.z;
        }

        // Stage 2: Final finishing pass at target depth with standard allowance and finishingFeedRate
        CutPass finalPass;
        finalPass.zStart = curZ;
        finalPass.z = params.startDepth - targetTotalDepth;
        finalPass.delta = (params.side == ProfileSide::Outside) ? (toolRadius + params.allowance) :
                          (params.side == ProfileSide::Inside ? -(toolRadius + params.allowance) : 0.0);
        finalPass.feed = params.finishingFeedRate > 0.0 ? params.finishingFeedRate : (params.feedRate * 0.5);
        finalPass.isLastPass = true;
        passPlan.push_back(finalPass);
    } else {
        // Standard single-stage profiling
        const int numPasses = std::max(1, static_cast<int>(std::ceil(targetTotalDepth / stepdown)));
        const double standardDelta = (params.side == ProfileSide::Outside) ? (toolRadius + params.allowance) :
                                     (params.side == ProfileSide::Inside ? -(toolRadius + params.allowance) : 0.0);

        double curZ = params.startDepth;
        for (int p = 1; p <= numPasses; ++p) {
            CutPass cp;
            cp.zStart = curZ;
            cp.z = params.startDepth - std::min(targetTotalDepth, p * stepdown);
            cp.delta = standardDelta;
            cp.feed = params.feedRate;
            cp.isLastPass = (p == numPasses);
            passPlan.push_back(cp);
            curZ = cp.z;
        }
    }

    // -----------------------------------------------------------------------
    // Prepare input vectors, tessellate and analyze nesting hierarchy
    // -----------------------------------------------------------------------
    struct VectorItem {
        const core::Polyline* origPoly{nullptr};
        PathD tessPath;
        bool isClosed{false};
        double area{0.0};
        core::Point2D greenStart;
        int depth{0};
        int parentIdx{-1};
    };

    std::vector<VectorItem> items;
    items.reserve(sequencedVectors.size());
    for (const auto& poly : sequencedVectors) {
        VectorItem item;
        item.origPoly = &poly;
        item.tessPath = polylineToPathD(poly);
        item.isClosed = poly.isClosed();
        item.greenStart = poly.pointCount() > 0 ? poly.pointAt(0) : core::Point2D(0.0, 0.0);
        if (item.isClosed && item.tessPath.size() >= 3) {
            item.area = std::abs(Clipper2Lib::Area(item.tessPath));
        }
        items.push_back(item);
    }

    // Determine nesting depth and containment hierarchy
    for (size_t i = 0; i < items.size(); ++i) {
        if (!items[i].isClosed || items[i].tessPath.size() < 3) continue;
        int parent = -1;
        double minParentArea = std::numeric_limits<double>::max();
        int depth = 0;

        for (size_t j = 0; j < items.size(); ++j) {
            if (i == j || !items[j].isClosed || items[j].tessPath.size() < 3) continue;
            if (items[j].area > items[i].area) {
                // Test whether item i is geometrically contained inside container j
                if (isContainedIn(items[i].tessPath, items[j].tessPath)) {
                    depth++;
                    if (items[j].area < minParentArea) {
                        minParentArea = items[j].area;
                        parent = static_cast<int>(j);
                    }
                }
            }
        }
        items[i].depth = depth;
        items[i].parentIdx = parent;
    }

    // Outside profile: If multiple closed root vectors overlap or touch, fuse them into composite outer envelope(s)
    if (params.side == ProfileSide::Outside) {
        std::vector<size_t> closedRootIndices;
        PathsD closedRootPaths;
        double sumArea = 0.0;
        for (size_t i = 0; i < items.size(); ++i) {
            if (items[i].depth == 0 && items[i].isClosed && items[i].tessPath.size() >= 3) {
                closedRootIndices.push_back(i);
                PathD p = items[i].tessPath;
                if (!Clipper2Lib::IsPositive(p)) {
                    std::reverse(p.begin(), p.end());
                }
                closedRootPaths.push_back(p);
                sumArea += items[i].area;
            }
        }

        if (closedRootPaths.size() > 1) {
            PathsD united = Clipper2Lib::Union(closedRootPaths, FillRule::NonZero);
            double unitedArea = 0.0;
            for (const auto& u : united) {
                unitedArea += std::abs(Clipper2Lib::Area(u));
            }

            // If union merged overlapping shapes (area decreased or polygon count decreased)
            if (united.size() < closedRootPaths.size() || (sumArea - unitedArea) > 0.05) {
                std::vector<VectorItem> holesAndOthers;
                for (size_t i = 0; i < items.size(); ++i) {
                    if (items[i].depth > 0 || !items[i].isClosed || items[i].tessPath.size() < 3) {
                        holesAndOthers.push_back(items[i]);
                    }
                }

                // Preserve original greenStarts of root items before items is cleared!
                std::vector<core::Point2D> origRootStarts;
                origRootStarts.reserve(closedRootIndices.size());
                for (size_t rIdx : closedRootIndices) {
                    origRootStarts.push_back(items[rIdx].greenStart);
                }

                items.clear();
                for (const auto& poly : united) {
                    if (poly.size() < 3) continue;
                    VectorItem newItem;
                    newItem.tessPath = poly;
                    newItem.isClosed = true;
                    newItem.area = std::abs(Clipper2Lib::Area(poly));
                    if (Clipper2Lib::IsPositive(poly)) {
                        newItem.depth = 0;
                        newItem.parentIdx = -1;
                    } else {
                        newItem.depth = 1;
                        newItem.parentIdx = 0;
                    }
                    newItem.greenStart = core::Point2D(poly[0].x, poly[0].y);
                    double minD2 = std::numeric_limits<double>::max();
                    for (const auto& gStart : origRootStarts) {
                        for (const auto& pt : poly) {
                            const double d2 = std::hypot(pt.x - gStart.x, pt.y - gStart.y);
                            if (d2 < minD2) {
                                minD2 = d2;
                                newItem.greenStart = core::Point2D(pt.x, pt.y);
                            }
                        }
                    }
                    items.push_back(newItem);
                }

                for (auto& hItem : holesAndOthers) {
                    if (hItem.isClosed && hItem.tessPath.size() >= 3) {
                        int parent = -1;
                        double minParentArea = std::numeric_limits<double>::max();
                        int depth = 0;
                        for (size_t r = 0; r < items.size(); ++r) {
                            if (items[r].depth == 0 && items[r].isClosed && items[r].tessPath.size() >= 3) {
                                if (isContainedIn(hItem.tessPath, items[r].tessPath)) {
                                    depth++;
                                    if (items[r].area < minParentArea) {
                                        minParentArea = items[r].area;
                                        parent = static_cast<int>(r);
                                    }
                                }
                            }
                        }
                        hItem.depth = (parent >= 0) ? depth : 0;
                        hItem.parentIdx = parent;
                    }
                    items.push_back(hItem);
                }
            }
        }
    }

    // Group items into distinct Parts (independent pieces)
    struct Part {
        std::vector<int> rootIndices; // indices of root items (depth == 0)
        std::vector<int> holes;       // indices of items with depth >= 1 contained inside root
    };
    std::vector<Part> parts;

    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].depth == 0) {
            Part p;
            p.rootIndices.push_back(static_cast<int>(i));
            parts.push_back(p);
        }
    }

    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].depth > 0) {
            int curr = items[i].parentIdx;
            while (curr >= 0 && items[curr].depth > 0) {
                curr = items[curr].parentIdx;
            }
            for (auto& part : parts) {
                if (!part.rootIndices.empty() && part.rootIndices[0] == curr) {
                    part.holes.push_back(static_cast<int>(i));
                    break;
                }
            }
        }
    }

    // Fallback if no depth=0 root was recognized
    if (parts.empty()) {
        for (size_t i = 0; i < items.size(); ++i) {
            Part p;
            p.rootIndices.push_back(static_cast<int>(i));
            parts.push_back(p);
        }
    }

    // For Outside profile: merge parts whose outer offset envelopes overlap or touch
    if (params.side == ProfileSide::Outside && parts.size() > 1) {
        PathsD allRoots;
        std::vector<int> partForRoot; // maps index in allRoots to index in parts
        for (size_t p = 0; p < parts.size(); ++p) {
            for (int rIdx : parts[p].rootIndices) {
                if (rIdx >= 0 && rIdx < static_cast<int>(items.size()) && items[rIdx].isClosed && items[rIdx].tessPath.size() >= 3) {
                    PathD path = items[rIdx].tessPath;
                    if (!Clipper2Lib::IsPositive(path)) {
                        std::reverse(path.begin(), path.end());
                    }
                    allRoots.push_back(path);
                    partForRoot.push_back(static_cast<int>(p));
                }
            }
        }

        if (allRoots.size() > 1) {
            const double nominalDelta = passPlan.empty() ? toolRadius : passPlan.back().delta;
            PathsD inflated = Clipper2Lib::InflatePaths(allRoots, nominalDelta, joinType, EndType::Polygon);

            PathsD outerEnvelopes;
            for (const auto& poly : inflated) {
                if (Clipper2Lib::IsPositive(poly)) {
                    outerEnvelopes.push_back(poly);
                }
            }

            if (outerEnvelopes.size() < allRoots.size()) {
                std::vector<Part> weldedParts(outerEnvelopes.size());
                std::vector<bool> partAssigned(parts.size(), false);

                for (size_t r = 0; r < allRoots.size(); ++r) {
                    const int pIdx = partForRoot[r];
                    if (partAssigned[pIdx]) continue;

                    PointD samplePt = allRoots[r][0];
                    for (size_t envIdx = 0; envIdx < outerEnvelopes.size(); ++envIdx) {
                        if (Clipper2Lib::PointInPolygon(samplePt, outerEnvelopes[envIdx]) != Clipper2Lib::PointInPolygonResult::IsOutside) {
                            for (int root : parts[pIdx].rootIndices) {
                                weldedParts[envIdx].rootIndices.push_back(root);
                            }
                            for (int hole : parts[pIdx].holes) {
                                weldedParts[envIdx].holes.push_back(hole);
                            }
                            partAssigned[pIdx] = true;
                            break;
                        }
                    }
                }

                for (size_t p = 0; p < parts.size(); ++p) {
                    if (!partAssigned[p]) {
                        weldedParts.push_back(parts[p]);
                    }
                }

                std::vector<Part> finalParts;
                for (auto& wp : weldedParts) {
                    if (!wp.rootIndices.empty() || !wp.holes.empty()) {
                        finalParts.push_back(std::move(wp));
                    }
                }
                parts = std::move(finalParts);
            }
        }
    }

    // Offset single contour with automatic parity inversion for holes
    auto offsetContour = [&](const VectorItem& item, double rawDelta) -> PathsD {
        if (item.tessPath.empty()) return {};
        if (params.side == ProfileSide::Along || std::abs(rawDelta) < 1e-6) {
            return { item.tessPath };
        }
        if (!item.isClosed) {
            const auto geomJoin = params.sharpCorners ? geometry::JoinType::Miter : geometry::JoinType::Round;
            core::Polyline sourcePoly(false);
            if (item.origPoly) {
                sourcePoly = *item.origPoly;
            } else {
                for (const auto& pt : item.tessPath) {
                    sourcePoly.addNode(core::Node2D(core::Point2D(pt.x, pt.y)));
                }
            }
            core::Polyline offPoly = geometry::ClipperEngine::offsetOpenPolyline(
                sourcePoly, rawDelta, geomJoin, 2.0, params.tolerance);
            PathD pD = polylineToPathD(offPoly);
            if (pD.size() >= 2) {
                return { pD };
            }
            return {};
        }
        // Invert delta sign for holes (odd depths)
        const double delta = (item.depth % 2 == 1) ? -rawDelta : rawDelta;
        PathD inPath = item.tessPath;
        if (item.isClosed && !Clipper2Lib::IsPositive(inPath)) {
            std::reverse(inPath.begin(), inPath.end());
        }
        PathsD in = { inPath };
        return InflatePaths(in, delta, joinType, EndType::Polygon);
    };

    // Prepare path orientation and green start node alignment
    auto preparePath = [&](PathD& path, const core::Point2D& greenNode) {
        if (path.size() >= 3 && params.side != ProfileSide::Along) {
            // In standard CAM:
            // For Outside profile: Climb cutting travels CW (!IsPositive), Conventional travels CCW (IsPositive).
            // For Inside profile:  Climb cutting travels CCW (IsPositive), Conventional travels CW (!IsPositive).
            const bool wantCCW = (params.side == ProfileSide::Inside) ? params.climbCutting : !params.climbCutting;
            if (Clipper2Lib::IsPositive(path) != wantCCW) {
                std::reverse(path.begin(), path.end());
            }
        }
        if (path.size() >= 3) {
            size_t bestIdx = 0;
            double minD2 = std::numeric_limits<double>::max();
            for (size_t k = 0; k < path.size(); ++k) {
                const double dx = path[k].x - greenNode.x;
                const double dy = path[k].y - greenNode.y;
                const double d2 = dx * dx + dy * dy;
                if (d2 < minD2) {
                    minD2 = d2;
                    bestIdx = k;
                }
            }
            if (bestIdx > 0 && bestIdx < path.size()) {
                std::rotate(path.begin(), path.begin() + bestIdx, path.end());
            }
        }
    };

    // Active tabs for holding
    std::vector<HoldingTab> activeTabs = params.tabs;

    // Collect any bridges explicitly stored on input vectors
    for (const auto& poly : sequencedVectors) {
        for (const auto& b : poly.bridges()) {
            HoldingTab tab;
            tab.x = b.position.x;
            tab.y = b.position.y;
            tab.width = b.length;
            tab.thickness = b.thickness;
            tab.is3D = b.is3D;
            activeTabs.push_back(tab);
        }
    }


    const double offsetDist = (params.side == ProfileSide::Along) ? 0.0 : (toolRadius + params.allowance);
    const double offsetDistSq = offsetDist * offsetDist;

    auto isPointNearTab = [&](double x, double y, double& tabThickOut, bool& is3dOut) -> bool {
        bool found = false;
        double maxThick = 0.0;
        bool any3D = false;
        for (const auto& tab : activeTabs) {
            const double dx = x - tab.x;
            const double dy = y - tab.y;
            const double distSq = dx * dx + dy * dy;
            const double halfW = std::max(0.5, tab.width * 0.5);
            const double reach = halfW;
            const double maxDistSq = offsetDistSq + reach * reach;
            if (distSq <= maxDistSq) {
                found = true;
                double curThick = 0.0;
                if (tab.is3D) {
                    const double dParallelSq = std::max(0.0, distSq - offsetDistSq);
                    const double dParallel = std::sqrt(dParallelSq);
                    const double factor = std::clamp(1.0 - (dParallel / reach), 0.0, 1.0);
                    curThick = tab.thickness * factor;
                    any3D = true;
                } else {
                    curThick = tab.thickness;
                }
                if (curThick > maxThick) {
                    maxThick = curThick;
                }
            }
        }
        if (found) {
            tabThickOut = maxThick;
            is3dOut = any3D;
            return true;
        }
        return false;
    };

    auto densifyPathForTabs = [&](PathD& p, bool isClosedContour) {
        if (activeTabs.empty() && !params.addHoldingTabs) return;
        PathD newPath;
        newPath.reserve(p.size() * 2);
        for (size_t i = 0; i < p.size(); ++i) {
            newPath.push_back(p[i]);
            const size_t nextIdx = (i + 1) % p.size();
            if (nextIdx == 0 && !isClosedContour) break;
            const PointD pA = p[i];
            const PointD pB = p[nextIdx];
            const double dx = pB.x - pA.x;
            const double dy = pB.y - pA.y;
            const double len = std::hypot(dx, dy);
            if (len > 0.5) {
                bool nearTab = false;
                for (const auto& tab : activeTabs) {
                    const double halfW = std::max(0.5, tab.width * 0.5);
                    const double reach = halfW + offsetDist + 1.0;
                    const double segDistSq = pointSegmentDistanceSq(PointD(tab.x, tab.y), pA, pB);
                    if (segDistSq <= reach * reach) {
                        nearTab = true;
                        break;
                    }
                }
                if (nearTab) {
                    const int steps = std::max(1, static_cast<int>(std::ceil(len / 0.5)));
                    for (int s = 1; s < steps; ++s) {
                        const double t = static_cast<double>(s) / static_cast<double>(steps);
                        newPath.push_back(PointD(pA.x + t * dx, pA.y + t * dy));
                    }
                }
            }
        }
        p = std::move(newPath);
    };

    // Helper: execute cutting of a single contour pass with Ramping, Lead In/Out, and Holding Tabs
    auto executeContourPass = [&](const PathD& inPath, bool isClosed, const CutPass& pass,
                                  size_t passIdx,
                                  const PointD& N_waste, const PointD& T) {
        PathD path = inPath;
        densifyPathForTabs(path, isClosed);
        if (path.size() < 2) return;
        const PointD p0 = path[0];

        const bool useRamping = (params.addRamping || params.ramp.enabled);
        const auto& ramp = params.ramp;
        const PathDistances pd = computePathDistances(path, isClosed);
        const bool skipRamp = !useRamping || (ramp.useMinLength && pd.totalLength < ramp.minLength) || pd.totalLength < 1e-4;

        auto emitTabPoint = [&](const PointD& pt, double defaultZ) {
            postp::ToolpathPoint pCut;
            pCut.motion = postp::MotionType::LinearFeed;
            pCut.x = pt.x;
            pCut.y = pt.y;
            pCut.feedRate = pass.feed;
            double tabThick = 0.0;
            bool is3DTab = false;
            if ((params.addHoldingTabs || !activeTabs.empty()) &&
                isPointNearTab(pt.x, pt.y, tabThick, is3DTab)) {
                const double tabFloorZ = params.targetDepth;
                const double tabRoofZ = tabFloorZ + tabThick;
                pCut.z = std::clamp(std::max(defaultZ, tabRoofZ), tabFloorZ, params.safeZ);
            } else {
                pCut.z = defaultZ;
            }
            pts.push_back(pCut);
        };

        auto computeExitTangent = [&]() -> PointD {
            if (isClosed) return T;
            for (size_t idx = path.size() - 1; idx > 0; --idx) {
                const double dx = path[idx].x - path[idx - 1].x;
                const double dy = path[idx].y - path[idx - 1].y;
                const double len = std::hypot(dx, dy);
                if (len > 1e-6) return PointD(dx / len, dy / len);
            }
            return T;
        };
        const PointD endPtNominal = isClosed ? p0 : path.back();
        const PointD endTNominal = computeExitTangent();

        PointD exitPt = endPtNominal;
        PointD exitT = endTNominal;

        if (skipRamp) {
            // -------------------------------------------------------------
            // Standard Cutting (Direct Plunge or Lead In/Out)
            // -------------------------------------------------------------
            if (!params.addLeadInOut) {
                const bool isStayDownFromPrev = (passIdx > 0 && isClosed && (!useRamping || skipRamp));
                if (!isStayDownFromPrev) {
                    postp::ToolpathPoint pStartRapid;
                    pStartRapid.motion = postp::MotionType::Rapid;
                    pStartRapid.x = p0.x;
                    pStartRapid.y = p0.y;
                    pStartRapid.z = params.safeZ;
                    pts.push_back(pStartRapid);
                }

                postp::ToolpathPoint pPlunge;
                pPlunge.motion = postp::MotionType::LinearFeed;
                pPlunge.x = p0.x;
                pPlunge.y = p0.y;
                double plungeZ = pass.z;
                double tabThick0 = 0.0;
                bool is3D0 = false;
                if ((params.addHoldingTabs || !activeTabs.empty()) &&
                    isPointNearTab(p0.x, p0.y, tabThick0, is3D0)) {
                    const double tabFloorZ = params.targetDepth;
                    const double tabRoofZ = tabFloorZ + tabThick0;
                    plungeZ = std::clamp(std::max(pass.z, tabRoofZ), tabFloorZ, params.safeZ);
                }
                pPlunge.z = plungeZ;
                pPlunge.feedRate = params.plungeRate;
                pts.push_back(pPlunge);
            } else {
                std::vector<PointD> leadInPts;
                if (params.leadType == LeadType::Linear) {
                    const double angRad = params.leadEntryAngle * (std::numbers::pi / 180.0);
                    const double dist = std::max(0.5, params.leadDistance);
                    const PointD startPt(
                        p0.x - dist * std::cos(angRad) * T.x + dist * std::sin(angRad) * N_waste.x,
                        p0.y - dist * std::cos(angRad) * T.y + dist * std::sin(angRad) * N_waste.y
                    );
                    const int linSteps = params.leadRamp ? 8 : 1;
                    for (int s = 0; s <= linSteps; ++s) {
                        const double t = static_cast<double>(s) / linSteps;
                        leadInPts.push_back(PointD(startPt.x + t * (p0.x - startPt.x),
                                                   startPt.y + t * (p0.y - startPt.y)));
                    }
                } else { // CircularArc
                    const double rArc = std::max(0.5, params.leadRadius);
                    const PointD C(p0.x + rArc * N_waste.x, p0.y + rArc * N_waste.y);
                    const int arcSteps = 12;
                    for (int s = 0; s <= arcSteps; ++s) {
                        const double t = static_cast<double>(s) / arcSteps;
                        const double theta = t * (std::numbers::pi * 0.5);
                        const PointD pt(
                            C.x - rArc * std::cos(theta) * T.x - rArc * std::sin(theta) * N_waste.x,
                            C.y - rArc * std::cos(theta) * T.y - rArc * std::sin(theta) * N_waste.y
                        );
                        leadInPts.push_back(pt);
                    }
                }

                if (!leadInPts.empty()) {
                    const PointD pLeadStart = leadInPts.front();
                    postp::ToolpathPoint pStartRapid;
                    pStartRapid.motion = postp::MotionType::Rapid;
                    pStartRapid.x = pLeadStart.x;
                    pStartRapid.y = pLeadStart.y;
                    pStartRapid.z = params.safeZ;
                    pts.push_back(pStartRapid);

                    if (params.leadRamp) {
                        postp::ToolpathPoint pPlunge;
                        pPlunge.motion = postp::MotionType::LinearFeed;
                        pPlunge.x = pLeadStart.x;
                        pPlunge.y = pLeadStart.y;
                        pPlunge.z = params.startDepth;
                        pPlunge.feedRate = params.plungeRate;
                        pts.push_back(pPlunge);

                        for (size_t s = 1; s < leadInPts.size(); ++s) {
                            const double t = static_cast<double>(s) / static_cast<double>(leadInPts.size() - 1);
                            postp::ToolpathPoint pRamp;
                            pRamp.motion = postp::MotionType::LinearFeed;
                            pRamp.x = leadInPts[s].x;
                            pRamp.y = leadInPts[s].y;
                            pRamp.z = params.startDepth + t * (pass.z - params.startDepth);
                            pRamp.feedRate = pass.feed;
                            pts.push_back(pRamp);
                        }
                    } else {
                        postp::ToolpathPoint pPlunge;
                        pPlunge.motion = postp::MotionType::LinearFeed;
                        pPlunge.x = pLeadStart.x;
                        pPlunge.y = pLeadStart.y;
                        pPlunge.z = pass.z;
                        pPlunge.feedRate = params.plungeRate;
                        pts.push_back(pPlunge);

                        for (size_t s = 1; s < leadInPts.size(); ++s) {
                            postp::ToolpathPoint pFeed;
                            pFeed.motion = postp::MotionType::LinearFeed;
                            pFeed.x = leadInPts[s].x;
                            pFeed.y = leadInPts[s].y;
                            double feedZ = pass.z;
                            double tabThickS = 0.0;
                            bool is3DS = false;
                            if ((params.addHoldingTabs || !activeTabs.empty()) &&
                                isPointNearTab(pFeed.x, pFeed.y, tabThickS, is3DS)) {
                                const double tabFloorZ = params.targetDepth;
                                const double tabRoofZ = tabFloorZ + tabThickS;
                                feedZ = std::clamp(std::max(pass.z, tabRoofZ), tabFloorZ, params.safeZ);
                            }
                            pFeed.z = feedZ;
                            pFeed.feedRate = pass.feed;
                            pts.push_back(pFeed);
                        }
                    }
                }
            }

            bool pathIsCircle = false;
            double cx = 0.0, cy = 0.0;
            if (isClosed && path.size() >= 8 && activeTabs.empty() && !params.addHoldingTabs) {
                double pMinX = path[0].x, pMaxX = path[0].x;
                double pMinY = path[0].y, pMaxY = path[0].y;
                for (const auto& pt : path) {
                    pMinX = std::min(pMinX, pt.x);
                    pMaxX = std::max(pMaxX, pt.x);
                    pMinY = std::min(pMinY, pt.y);
                    pMaxY = std::max(pMaxY, pt.y);
                }
                const double w = pMaxX - pMinX;
                const double h = pMaxY - pMinY;
                cx = (pMinX + pMaxX) * 0.5;
                cy = (pMinY + pMaxY) * 0.5;
                const double rNom = (w + h) * 0.25;
                if (w > 0.5 && std::abs(w - h) < 0.05) {
                    pathIsCircle = true;
                    for (size_t k = 0; k < std::min(path.size(), size_t(16)); ++k) {
                        if (std::abs(std::hypot(path[k].x - cx, path[k].y - cy) - rNom) > 0.05) {
                            pathIsCircle = false;
                            break;
                        }
                    }
                }
            }

            if (pathIsCircle) {
                const PointD pMid(2.0 * cx - p0.x, 2.0 * cy - p0.y);
                const double cross = (p0.x - cx) * T.y - (p0.y - cy) * T.x;
                const bool isCW = (cross < 0.0);
                const postp::MotionType arcMotion = isCW ? postp::MotionType::ArcCW : postp::MotionType::ArcCCW;

                postp::ToolpathPoint arc1;
                arc1.motion = arcMotion;
                arc1.isArc = true;
                arc1.x = pMid.x;
                arc1.y = pMid.y;
                arc1.z = pass.z;
                arc1.feedRate = pass.feed;
                arc1.i = cx - p0.x;
                arc1.j = cy - p0.y;

                postp::ToolpathPoint arcStart0;
                arcStart0.x = p0.x;
                arcStart0.y = p0.y;
                arcStart0.z = pass.z;
                postp::PostProcessor::splitArcAtCardinalAxes(arcStart0, arc1, pts);

                postp::ToolpathPoint arc2;
                arc2.motion = arcMotion;
                arc2.isArc = true;
                arc2.x = p0.x;
                arc2.y = p0.y;
                arc2.z = pass.z;
                arc2.feedRate = pass.feed;
                arc2.i = cx - pMid.x;
                arc2.j = cy - pMid.y;

                postp::ToolpathPoint arcStart1;
                arcStart1.x = pMid.x;
                arcStart1.y = pMid.y;
                arcStart1.z = pass.z;
                postp::PostProcessor::splitArcAtCardinalAxes(arcStart1, arc2, pts);

                exitPt = p0;
                exitT = T;
            } else {
                std::vector<PointD> contour = path;
                if (isClosed) {
                    contour.push_back(p0);
                }

                const size_t nPts = contour.size();
                const double tol = 0.02; // 20 microns tolerance for arc / line fitting

                size_t curr = 0;
                while (curr + 1 < nPts) {
                    // Check if holding tabs affect current position
                    double tabThickI = 0.0;
                    bool is3DI = false;
                    if ((params.addHoldingTabs || !activeTabs.empty()) &&
                        isPointNearTab(contour[curr].x, contour[curr].y, tabThickI, is3DI)) {
                        emitTabPoint(contour[curr + 1], pass.z);
                        ++curr;
                        continue;
                    }

                    // Try to find the longest circular arc starting at curr
                    size_t bestArcEnd = curr;
                    PointD bestArcCenter(0.0, 0.0);
                    bool bestArcIsCW = false;

                    const size_t maxArcLookahead = std::min(nPts, curr + 64);
                    for (size_t j = curr + 2; j < maxArcLookahead; ++j) {
                        bool hitsTab = false;
                        if (params.addHoldingTabs || !activeTabs.empty()) {
                            for (size_t k = curr; k <= j; ++k) {
                                double th = 0.0;
                                bool is3d = false;
                                if (isPointNearTab(contour[k].x, contour[k].y, th, is3d)) {
                                    hitsTab = true;
                                    break;
                                }
                            }
                        }
                        if (hitsTab) break;

                        const PointD pA = contour[curr];
                        const PointD pB = contour[j];
                        const PointD pM = contour[curr + (j - curr) / 2];

                        const double D = 2.0 * (pA.x * (pM.y - pB.y) + pM.x * (pB.y - pA.y) + pB.x * (pA.y - pM.y));
                        if (std::abs(D) < 1e-7) break; // collinear

                        const double Ux = ((pA.x * pA.x + pA.y * pA.y) * (pM.y - pB.y) +
                                           (pM.x * pM.x + pM.y * pM.y) * (pB.y - pA.y) +
                                           (pB.x * pB.x + pB.y * pB.y) * (pA.y - pM.y)) / D;
                        const double Uy = ((pA.x * pA.x + pA.y * pA.y) * (pB.x - pM.x) +
                                           (pM.x * pM.x + pM.y * pM.y) * (pA.x - pB.x) +
                                           (pB.x * pB.x + pB.y * pB.y) * (pM.x - pA.x)) / D;
                        const double R = std::hypot(pA.x - Ux, pA.y - Uy);

                        if (R < 0.2 || R > 5000.0) break;

                        // Sagitta check: must have real curvature compared to straight chord
                        const PointD chordMid((pA.x + pB.x) * 0.5, (pA.y + pB.y) * 0.5);
                        const double dChordMid = std::hypot(chordMid.x - Ux, chordMid.y - Uy);
                        const double sagitta = std::abs(R - dChordMid);
                        if (sagitta < tol) break; // practically a straight line

                        // Cross product for orientation
                        const double cross = (pM.x - pA.x) * (pB.y - pM.y) - (pM.y - pA.y) * (pB.x - pM.x);
                        const bool isCW = (cross < 0.0);

                        // Angular sweep limit <= 180 degrees per arc segment
                        double thA = std::atan2(pA.y - Uy, pA.x - Ux);
                        double thB = std::atan2(pB.y - Uy, pB.x - Ux);
                        double sweep = isCW ? (thA - thB) : (thB - thA);
                        while (sweep < 0.0) sweep += 2.0 * std::numbers::pi;
                        while (sweep > 2.0 * std::numbers::pi) sweep -= 2.0 * std::numbers::pi;
                        if (sweep > std::numbers::pi + 0.05) break;

                        // Every individual segment in the arc must be a true chord of this circle
                        // with sagitta <= tol and chord length <= 2*R
                        bool allFit = true;
                        for (size_t k = curr; k < j; ++k) {
                            const double segLen = std::hypot(contour[k + 1].x - contour[k].x, contour[k + 1].y - contour[k].y);
                            if (segLen > 2.0 * R) {
                                allFit = false;
                                break;
                            }
                            const double segSagitta = R - std::sqrt(std::max(0.0, R * R - (segLen * 0.5) * (segLen * 0.5)));
                            if (segSagitta > tol) {
                                allFit = false;
                                break;
                            }
                        }
                        if (!allFit) break;

                        // Check radial distance of all intermediate points
                        for (size_t k = curr + 1; k < j; ++k) {
                            const double distK = std::hypot(contour[k].x - Ux, contour[k].y - Uy);
                            if (std::abs(distK - R) > tol) {
                                allFit = false;
                                break;
                            }
                        }

                        if (allFit) {
                            bestArcEnd = j;
                            bestArcCenter = PointD(Ux, Uy);
                            bestArcIsCW = isCW;
                        } else {
                            break;
                        }
                    }

                    if (bestArcEnd > curr + 1) {
                        postp::ToolpathPoint arcStartPt;
                        arcStartPt.x = contour[curr].x;
                        arcStartPt.y = contour[curr].y;
                        arcStartPt.z = pass.z;

                        postp::ToolpathPoint arcPt;
                        arcPt.motion = bestArcIsCW ? postp::MotionType::ArcCW : postp::MotionType::ArcCCW;
                        arcPt.isArc = true;
                        arcPt.x = contour[bestArcEnd].x;
                        arcPt.y = contour[bestArcEnd].y;
                        arcPt.z = pass.z;
                        arcPt.feedRate = pass.feed;
                        arcPt.i = bestArcCenter.x - contour[curr].x;
                        arcPt.j = bestArcCenter.y - contour[curr].y;
                        postp::PostProcessor::splitArcAtCardinalAxes(arcStartPt, arcPt, pts);
                        curr = bestArcEnd;
                        continue;
                    }

                    // Otherwise extend straight line segment
                    size_t bestLineEnd = curr + 1;
                    const size_t maxLineLookahead = std::min(nPts, curr + 128);
                    for (size_t j = curr + 2; j < maxLineLookahead; ++j) {
                        const PointD pA = contour[curr];
                        const PointD pB = contour[j];
                        const double chordLen = std::hypot(pB.x - pA.x, pB.y - pA.y);
                        if (chordLen < 1e-6) break;

                        bool allOnLine = true;
                        for (size_t k = curr + 1; k < j; ++k) {
                            const double d = std::abs((pB.y - pA.y) * contour[k].x - (pB.x - pA.x) * contour[k].y + pB.x * pA.y - pB.y * pA.x) / chordLen;
                            if (d > tol) {
                                allOnLine = false;
                                break;
                            }
                            double th = 0.0;
                            bool is3d = false;
                            if ((params.addHoldingTabs || !activeTabs.empty()) &&
                                isPointNearTab(contour[k].x, contour[k].y, th, is3d)) {
                                allOnLine = false;
                                break;
                            }
                        }
                        if (allOnLine) {
                            bestLineEnd = j;
                        } else {
                            break;
                        }
                    }

                    emitTabPoint(contour[bestLineEnd], pass.z);
                    curr = bestLineEnd;
                }

                exitPt = endPtNominal;
                exitT = endTNominal;
            }

        } else if (ramp.type == RampType::Spiral && isClosed) {
            // -------------------------------------------------------------
            // Spiral Ramping (Continuous Helical Descent + Flat Bottom Cleanup)
            // -------------------------------------------------------------
            if (passIdx == 0) {
                postp::ToolpathPoint pRapid;
                pRapid.motion = postp::MotionType::Rapid;
                pRapid.x = p0.x;
                pRapid.y = p0.y;
                pRapid.z = params.safeZ;
                pts.push_back(pRapid);

                postp::ToolpathPoint pPlunge;
                pPlunge.motion = postp::MotionType::LinearFeed;
                pPlunge.x = p0.x;
                pPlunge.y = p0.y;
                pPlunge.z = pass.zStart;
                pPlunge.feedRate = params.plungeRate;
                pts.push_back(pPlunge);
            }

            for (size_t i = 1; i < path.size(); ++i) {
                const double frac = (pd.totalLength > 1e-6) ? (pd.cumDists[i] / pd.totalLength) : 1.0;
                double z = pass.zStart + frac * (pass.z - pass.zStart);
                double tabThick = 0.0;
                bool is3DTab = false;
                if ((params.addHoldingTabs || !activeTabs.empty()) &&
                    isPointNearTab(path[i].x, path[i].y, tabThick, is3DTab)) {
                    const double tabFloorZ = params.targetDepth;
                    const double tabRoofZ = tabFloorZ + tabThick;
                    z = std::clamp(std::max(z, tabRoofZ), tabFloorZ, params.safeZ);
                }
                postp::ToolpathPoint pRamp;
                pRamp.motion = postp::MotionType::LinearFeed;
                pRamp.x = path[i].x;
                pRamp.y = path[i].y;
                pRamp.z = z;
                pRamp.feedRate = pass.feed;
                pts.push_back(pRamp);
            }
            postp::ToolpathPoint pRampClose;
            pRampClose.motion = postp::MotionType::LinearFeed;
            pRampClose.x = p0.x;
            pRampClose.y = p0.y;
            double zClose = pass.z;
            double tabThickClose = 0.0;
            bool is3DClose = false;
            if ((params.addHoldingTabs || !activeTabs.empty()) &&
                isPointNearTab(p0.x, p0.y, tabThickClose, is3DClose)) {
                const double tabFloorZ = params.targetDepth;
                const double tabRoofZ = tabFloorZ + tabThickClose;
                zClose = std::clamp(std::max(zClose, tabRoofZ), tabFloorZ, params.safeZ);
            }
            pRampClose.z = zClose;
            pRampClose.feedRate = pass.feed;
            pts.push_back(pRampClose);

            if (pass.isLastPass) {
                for (size_t i = 1; i < path.size(); ++i) {
                    emitTabPoint(path[i], pass.z);
                }
                emitTabPoint(p0, pass.z);
            }
            exitPt = p0;
            exitT = T;

        } else if (ramp.type == RampType::ZigZag) {
            // -------------------------------------------------------------
            // Zig-Zag Ramping (Oscillating Downward Descent)
            // -------------------------------------------------------------
            const double zEntry = (passIdx == 0 && ramp.useStartHeight)
                                      ? std::min(params.safeZ, pass.zStart + ramp.startHeight)
                                      : pass.zStart;
            const double deltaZ = zEntry - pass.z;

            if (deltaZ <= 1e-4) {
                postp::ToolpathPoint pStartRapid;
                pStartRapid.motion = postp::MotionType::Rapid;
                pStartRapid.x = p0.x;
                pStartRapid.y = p0.y;
                pStartRapid.z = params.safeZ;
                pts.push_back(pStartRapid);

                postp::ToolpathPoint pPlunge;
                pPlunge.motion = postp::MotionType::LinearFeed;
                pPlunge.x = p0.x;
                pPlunge.y = p0.y;
                pPlunge.z = pass.z;
                pPlunge.feedRate = params.plungeRate;
                pts.push_back(pPlunge);

                for (size_t i = 1; i < path.size(); ++i) {
                    emitTabPoint(path[i], pass.z);
                }
                if (isClosed) emitTabPoint(p0, pass.z);
                exitPt = endPtNominal;
                exitT = endTNominal;
            } else {
                double lStroke = pd.totalLength;
                if (ramp.useMaxLength && ramp.maxLength > 1e-3) {
                    lStroke = std::min(ramp.maxLength, pd.totalLength);
                }
                lStroke = std::max(0.1, lStroke);

                const double angRad = (ramp.useMaxAngle && ramp.maxAngle > 0.1)
                                          ? (ramp.maxAngle * std::numbers::pi / 180.0)
                                          : std::atan2(deltaZ, lStroke);
                const double hStroke = std::max(1e-4, lStroke * std::tan(angRad));
                int numStrokes = std::max(1, static_cast<int>(std::ceil(deltaZ / hStroke)));
                if (!isClosed && numStrokes % 2 != 0) {
                    numStrokes++;
                }
                const double dz = deltaZ / static_cast<double>(numStrokes);

                postp::ToolpathPoint pStartRapid;
                pStartRapid.motion = postp::MotionType::Rapid;
                pStartRapid.x = p0.x;
                pStartRapid.y = p0.y;
                pStartRapid.z = params.safeZ;
                pts.push_back(pStartRapid);

                postp::ToolpathPoint pPlunge;
                pPlunge.motion = postp::MotionType::LinearFeed;
                pPlunge.x = p0.x;
                pPlunge.y = p0.y;
                pPlunge.z = zEntry;
                pPlunge.feedRate = params.plungeRate;
                pts.push_back(pPlunge);

                for (int k = 0; k < numStrokes; ++k) {
                    const double z0 = zEntry - k * dz;
                    const double z1 = zEntry - (k + 1) * dz;
                    const bool forward = (k % 2 == 0);
                    const auto sub = forward ? sampleSubpath(path, pd, isClosed, 0.0, lStroke)
                                             : sampleSubpath(path, pd, isClosed, lStroke, 0.0);
                    const double dStart = forward ? 0.0 : lStroke;
                    const double dEnd = forward ? lStroke : 0.0;
                    const double strokeLen = std::abs(dEnd - dStart);

                    for (size_t s = 1; s < sub.size(); ++s) {
                        const double frac = (strokeLen > 1e-6) ? (std::abs(sub[s].second - dStart) / strokeLen) : 1.0;
                        double z = z0 + frac * (z1 - z0);
                        double tabThick = 0.0;
                        bool is3DTab = false;
                        if ((params.addHoldingTabs || !activeTabs.empty()) &&
                            isPointNearTab(sub[s].first.x, sub[s].first.y, tabThick, is3DTab)) {
                            const double tabFloorZ = params.targetDepth;
                            const double tabRoofZ = tabFloorZ + tabThick;
                            z = std::clamp(std::max(z, tabRoofZ), tabFloorZ, params.safeZ);
                        }
                        postp::ToolpathPoint pRamp;
                        pRamp.motion = postp::MotionType::LinearFeed;
                        pRamp.x = sub[s].first.x;
                        pRamp.y = sub[s].first.y;
                        pRamp.z = z;
                        pRamp.feedRate = pass.feed;
                        pts.push_back(pRamp);
                    }
                }

                if (numStrokes % 2 == 0) {
                    for (size_t i = 1; i < path.size(); ++i) {
                        emitTabPoint(path[i], pass.z);
                    }
                    if (isClosed) emitTabPoint(p0, pass.z);
                    exitPt = endPtNominal;
                    exitT = endTNominal;
                } else {
                    const auto subRest = sampleSubpath(path, pd, isClosed, lStroke, pd.totalLength);
                    for (size_t s = 1; s < subRest.size(); ++s) {
                        emitTabPoint(subRest[s].first, pass.z);
                    }
                    if (isClosed) {
                        const auto subLap = sampleSubpath(path, pd, isClosed, 0.0, lStroke);
                        for (size_t s = 1; s < subLap.size(); ++s) {
                            emitTabPoint(subLap[s].first, pass.z);
                        }
                        exitPt = pointAtDistance(path, pd, true, lStroke);
                        const PointD nextSample = pointAtDistance(path, pd, true, std::min(pd.totalLength, lStroke + 0.1));
                        const double edx = nextSample.x - exitPt.x;
                        const double edy = nextSample.y - exitPt.y;
                        const double el = std::hypot(edx, edy);
                        if (el > 1e-6) exitT = PointD(edx / el, edy / el);
                    } else {
                        exitPt = endPtNominal;
                        exitT = endTNominal;
                    }
                }
            }

        } else {
            // -------------------------------------------------------------
            // Smooth Ramping (Unidirectional Ramp + Cleanup Lap)
            // -------------------------------------------------------------
            const double deltaZ = pass.zStart - pass.z;
            const double angRad = (ramp.useMaxAngle && ramp.maxAngle > 0.1)
                                      ? (ramp.maxAngle * std::numbers::pi / 180.0)
                                      : (10.0 * std::numbers::pi / 180.0);
            const double lAngle = deltaZ / std::max(1e-4, std::tan(angRad));
            double lRamp = lAngle;
            if (ramp.useMaxLength && ramp.maxLength > 1e-3) {
                lRamp = std::min(ramp.maxLength, lAngle);
            }
            lRamp = std::clamp(lRamp, 0.1, pd.totalLength);

            postp::ToolpathPoint pStartRapid;
            pStartRapid.motion = postp::MotionType::Rapid;
            pStartRapid.x = p0.x;
            pStartRapid.y = p0.y;
            pStartRapid.z = params.safeZ;
            pts.push_back(pStartRapid);

            postp::ToolpathPoint pPlunge;
            pPlunge.motion = postp::MotionType::LinearFeed;
            pPlunge.x = p0.x;
            pPlunge.y = p0.y;
            pPlunge.z = pass.zStart;
            pPlunge.feedRate = params.plungeRate;
            pts.push_back(pPlunge);

            // Phase 1: Ramp down
            const auto subRamp = sampleSubpath(path, pd, isClosed, 0.0, lRamp);
            for (size_t s = 1; s < subRamp.size(); ++s) {
                const double frac = (lRamp > 1e-6) ? (subRamp[s].second / lRamp) : 1.0;
                double z = pass.zStart + frac * (pass.z - pass.zStart);
                double tabThick = 0.0;
                bool is3DTab = false;
                if ((params.addHoldingTabs || !activeTabs.empty()) &&
                    isPointNearTab(subRamp[s].first.x, subRamp[s].first.y, tabThick, is3DTab)) {
                    const double tabFloorZ = params.targetDepth;
                    const double tabRoofZ = tabFloorZ + tabThick;
                    z = std::clamp(std::max(z, tabRoofZ), tabFloorZ, params.safeZ);
                }
                postp::ToolpathPoint pR;
                pR.motion = postp::MotionType::LinearFeed;
                pR.x = subRamp[s].first.x;
                pR.y = subRamp[s].first.y;
                pR.z = z;
                pR.feedRate = pass.feed;
                pts.push_back(pR);
            }

            // Phase 2: Remainder
            const auto subRest = sampleSubpath(path, pd, isClosed, lRamp, pd.totalLength);
            for (size_t s = 1; s < subRest.size(); ++s) {
                emitTabPoint(subRest[s].first, pass.z);
            }

            // Phase 3: Cleanup lap (if closed)
            if (isClosed) {
                const auto subClean = sampleSubpath(path, pd, isClosed, 0.0, lRamp);
                for (size_t s = 1; s < subClean.size(); ++s) {
                    emitTabPoint(subClean[s].first, pass.z);
                }
                exitPt = pointAtDistance(path, pd, true, lRamp);
                const PointD nextSample = pointAtDistance(path, pd, true, std::min(pd.totalLength, lRamp + 0.1));
                const double edx = nextSample.x - exitPt.x;
                const double edy = nextSample.y - exitPt.y;
                const double el = std::hypot(edx, edy);
                if (el > 1e-6) exitT = PointD(edx / el, edy / el);
            } else {
                exitPt = endPtNominal;
                exitT = endTNominal;
            }
        }

        // -------------------------------------------------------------
        // Overcut and Lead Out / Retract (Skip if continuing Spiral)
        // -------------------------------------------------------------
        const bool isContinuingSpiral = (useRamping && !skipRamp && ramp.type == RampType::Spiral && isClosed && !pass.isLastPass);
        if (!isContinuingSpiral) {
            // Overcut
            if (params.addLeadInOut && params.leadOvercut > 0.0 && isClosed && path.size() >= 2) {
                double remO = params.leadOvercut;
                size_t oIdx = 0;
                while (remO > 1e-4 && oIdx + 1 < path.size()) {
                    const PointD cur = path[oIdx];
                    const PointD nxt = path[oIdx + 1];
                    const double segL = std::hypot(nxt.x - cur.x, nxt.y - cur.y);
                    if (segL < 1e-6) { oIdx++; continue; }
                    if (remO >= segL) {
                        emitTabPoint(nxt, pass.z);
                        remO -= segL;
                        exitPt = nxt;
                        exitT = PointD((nxt.x - cur.x) / segL, (nxt.y - cur.y) / segL);
                        oIdx++;
                    } else {
                        const double frac = remO / segL;
                        exitPt = PointD(cur.x + frac * (nxt.x - cur.x), cur.y + frac * (nxt.y - cur.y));
                        exitT = PointD((nxt.x - cur.x) / segL, (nxt.y - cur.y) / segL);
                        emitTabPoint(exitPt, pass.z);
                        remO = 0.0;
                    }
                }
            }

            // Lead Out
            PointD retractPt = exitPt;
            if (params.addLeadInOut && !params.leadInOnly) {
                const PointD N1(exitT.y, -exitT.x);
                const PointD N2(-exitT.y, exitT.x);
                const PointD Q1(exitPt.x + 0.2 * N1.x, exitPt.y + 0.2 * N1.y);
                const PointD Q2(exitPt.x + 0.2 * N2.x, exitPt.y + 0.2 * N2.y);
                const PointD N_out = (minDistanceToPath(Q1, path, isClosed) >= minDistanceToPath(Q2, path, isClosed)) ? N1 : N2;

                if (params.leadType == LeadType::Linear) {
                    const double exitAngRad = params.leadExitAngle * (std::numbers::pi / 180.0);
                    const double dist = std::max(0.5, params.leadDistance);
                    const PointD endPt(
                        exitPt.x + dist * std::cos(exitAngRad) * exitT.x + dist * std::sin(exitAngRad) * N_out.x,
                        exitPt.y + dist * std::cos(exitAngRad) * exitT.y + dist * std::sin(exitAngRad) * N_out.y
                    );
                    postp::ToolpathPoint pLeadOut;
                    pLeadOut.motion = postp::MotionType::LinearFeed;
                    pLeadOut.x = endPt.x;
                    pLeadOut.y = endPt.y;
                    pLeadOut.z = pass.z;
                    pLeadOut.feedRate = pass.feed;
                    pts.push_back(pLeadOut);
                    retractPt = endPt;
                } else { // CircularArc Lead Out
                    const double rArc = std::max(0.5, params.leadRadius);
                    const PointD C(exitPt.x + rArc * N_out.x, exitPt.y + rArc * N_out.y);
                    const int arcSteps = 12;
                    for (int s = 1; s <= arcSteps; ++s) {
                        const double t = static_cast<double>(s) / arcSteps;
                        const double theta = t * (std::numbers::pi * 0.5);
                        const PointD pt(
                            C.x - rArc * std::cos(theta) * N_out.x + rArc * std::sin(theta) * exitT.x,
                            C.y - rArc * std::cos(theta) * N_out.y + rArc * std::sin(theta) * exitT.y
                        );
                        postp::ToolpathPoint pLeadOut;
                        pLeadOut.motion = postp::MotionType::LinearFeed;
                        pLeadOut.x = pt.x;
                        pLeadOut.y = pt.y;
                        pLeadOut.z = pass.z;
                        pLeadOut.feedRate = pass.feed;
                        pts.push_back(pLeadOut);
                        retractPt = pt;
                    }
                }
            }

            const bool willStayDownForNext = (isClosed && !pass.isLastPass && !params.addLeadInOut && (!useRamping || skipRamp));
            if (!willStayDownForNext) {
                // Retract to safe Z
                postp::ToolpathPoint pRetract;
                pRetract.motion = postp::MotionType::Rapid;
                pRetract.x = retractPt.x;
                pRetract.y = retractPt.y;
                pRetract.z = params.safeZ;
                pts.push_back(pRetract);
            }
        }
    };

    // Helper: cut all Z passes for a given contour
    auto cutContourAllPasses = [&](const VectorItem& item) {
        for (size_t pIdx = 0; pIdx < passPlan.size(); ++pIdx) {
            const auto& pass = passPlan[pIdx];
            PathsD calculated = offsetContour(item, pass.delta);
            for (auto& path : calculated) {
                if (path.size() < 2) continue;

                // Auto-placement: if enabled and closed, place start on the longest segment midpoint
                if (params.addLeadInOut && params.leadAutoPlacement && item.isClosed && path.size() >= 3) {
                    size_t longestIdx = 0;
                    double maxLenSq = 0.0;
                    for (size_t k = 0; k < path.size(); ++k) {
                        const size_t nextK = (k + 1) % path.size();
                        const double dx = path[nextK].x - path[k].x;
                        const double dy = path[nextK].y - path[k].y;
                        const double lsq = dx * dx + dy * dy;
                        if (lsq > maxLenSq) {
                            maxLenSq = lsq;
                            longestIdx = k;
                        }
                    }
                    if (maxLenSq > 1e-4) {
                        const size_t nextK = (longestIdx + 1) % path.size();
                        const PointD midPt((path[longestIdx].x + path[nextK].x) * 0.5,
                                           (path[longestIdx].y + path[nextK].y) * 0.5);
                        path.insert(path.begin() + nextK, midPt);
                        std::rotate(path.begin(), path.begin() + nextK, path.end());
                    }
                } else if (item.isClosed) {
                    preparePath(path, item.greenStart);
                } else {
                    bool wantReverse = false;
                    if (params.side == ProfileSide::Outside) {
                        wantReverse = !params.climbCutting;
                    } else if (params.side == ProfileSide::Inside) {
                        wantReverse = params.climbCutting;
                    }
                    if (wantReverse) {
                        std::reverse(path.begin(), path.end());
                    }
                }

                if (path.size() < 2) continue;
                const PointD p0 = path[0];

                size_t nextIdx = 1;
                while (nextIdx < path.size() && std::hypot(path[nextIdx].x - p0.x, path[nextIdx].y - p0.y) < 1e-4) {
                    nextIdx++;
                }
                if (nextIdx >= path.size()) nextIdx = 1;

                const double tdx = path[nextIdx].x - p0.x;
                const double tdy = path[nextIdx].y - p0.y;
                const double tlen = std::hypot(tdx, tdy);
                const PointD T = (tlen > 1e-6) ? PointD(tdx / tlen, tdy / tlen) : PointD(1.0, 0.0);

                const PointD N1(T.y, -T.x);
                const PointD N2(-T.y, T.x);
                const PointD Q1(p0.x + 0.2 * N1.x, p0.y + 0.2 * N1.y);
                const PointD Q2(p0.x + 0.2 * N2.x, p0.y + 0.2 * N2.y);
                const double d1 = minDistanceToPath(Q1, item.tessPath, item.isClosed);
                const double d2 = minDistanceToPath(Q2, item.tessPath, item.isClosed);
                const PointD N_waste = (d1 >= d2) ? N1 : N2;

                executeContourPass(path, item.isClosed, pass, pIdx, N_waste, T);
            }
        }
    };

    // Helper: cut all Z passes for a part's outer boundary (supports welded fusion of multiple root paths)
    auto cutOuterBoundaryAllPasses = [&](const Part& part) {
        PathsD compRootPaths;
        std::vector<core::Point2D> origStarts;
        bool allClosed = true;

        for (int rIdx : part.rootIndices) {
            if (rIdx >= 0 && rIdx < static_cast<int>(items.size())) {
                PathD p = items[rIdx].tessPath;
                if (items[rIdx].isClosed) {
                    if (!Clipper2Lib::IsPositive(p)) {
                        std::reverse(p.begin(), p.end());
                    }
                } else {
                    allClosed = false;
                }
                compRootPaths.push_back(p);
                origStarts.push_back(items[rIdx].greenStart);
            }
        }
        if (compRootPaths.empty()) return;

        for (size_t pIdx = 0; pIdx < passPlan.size(); ++pIdx) {
            const auto& pass = passPlan[pIdx];
            PathsD calculated;
            if (params.side == ProfileSide::Along || std::abs(pass.delta) < 1e-6) {
                calculated = compRootPaths;
            } else if (allClosed) {
                calculated = Clipper2Lib::InflatePaths(compRootPaths, pass.delta, joinType, EndType::Polygon);
            } else {
                for (int rIdx : part.rootIndices) {
                    if (rIdx >= 0 && rIdx < static_cast<int>(items.size())) {
                        PathsD offPaths = offsetContour(items[rIdx], pass.delta);
                        calculated.insert(calculated.end(), offPaths.begin(), offPaths.end());
                    }
                }
            }

            for (auto& path : calculated) {
                if (path.size() < 2) continue;
                if (allClosed && params.side != ProfileSide::Along && !Clipper2Lib::IsPositive(path)) {
                    continue;
                }

                // Auto-placement: if enabled and closed, place start on the longest segment midpoint
                if (params.addLeadInOut && params.leadAutoPlacement && allClosed && path.size() >= 3) {
                    size_t longestIdx = 0;
                    double maxLenSq = 0.0;
                    for (size_t k = 0; k < path.size(); ++k) {
                        const size_t nextK = (k + 1) % path.size();
                        const double dx = path[nextK].x - path[k].x;
                        const double dy = path[nextK].y - path[k].y;
                        const double lsq = dx * dx + dy * dy;
                        if (lsq > maxLenSq) {
                            maxLenSq = lsq;
                            longestIdx = k;
                        }
                    }
                    if (maxLenSq > 1e-4) {
                        const size_t nextK = (longestIdx + 1) % path.size();
                        const PointD midPt((path[longestIdx].x + path[nextK].x) * 0.5,
                                           (path[longestIdx].y + path[nextK].y) * 0.5);
                        path.insert(path.begin() + nextK, midPt);
                        std::rotate(path.begin(), path.begin() + nextK, path.end());
                    }
                } else if (allClosed) {
                    core::Point2D bestStart = origStarts.empty() ? core::Point2D(0.0, 0.0) : origStarts[0];
                    double minD2 = std::numeric_limits<double>::max();
                    for (const auto& gStart : origStarts) {
                        for (const auto& pt : path) {
                            const double d2 = std::hypot(pt.x - gStart.x, pt.y - gStart.y);
                            if (d2 < minD2) {
                                minD2 = d2;
                                bestStart = gStart;
                            }
                        }
                    }
                    preparePath(path, bestStart);
                } else {
                    bool wantReverse = false;
                    if (params.side == ProfileSide::Outside) {
                        wantReverse = !params.climbCutting;
                    } else if (params.side == ProfileSide::Inside) {
                        wantReverse = params.climbCutting;
                    }
                    if (wantReverse) {
                        std::reverse(path.begin(), path.end());
                    }
                }

                if (path.size() < 2) continue;
                const PointD p0 = path[0];

                size_t nextIdx = 1;
                while (nextIdx < path.size() && std::hypot(path[nextIdx].x - p0.x, path[nextIdx].y - p0.y) < 1e-4) {
                    nextIdx++;
                }
                if (nextIdx >= path.size()) nextIdx = 1;

                const double tdx = path[nextIdx].x - p0.x;
                const double tdy = path[nextIdx].y - p0.y;
                const double tlen = std::hypot(tdx, tdy);
                const PointD T = (tlen > 1e-6) ? PointD(tdx / tlen, tdy / tlen) : PointD(1.0, 0.0);

                const PointD N1(T.y, -T.x);
                const PointD N2(-T.y, T.x);
                const PointD Q1(p0.x + 0.2 * N1.x, p0.y + 0.2 * N1.y);
                const PointD Q2(p0.x + 0.2 * N2.x, p0.y + 0.2 * N2.y);

                double d1 = std::numeric_limits<double>::max();
                double d2 = std::numeric_limits<double>::max();
                for (const auto& rootP : compRootPaths) {
                    d1 = std::min(d1, minDistanceToPath(Q1, rootP, allClosed));
                    d2 = std::min(d2, minDistanceToPath(Q2, rootP, allClosed));
                }
                const PointD N_waste = (d1 >= d2) ? N1 : N2;

                executeContourPass(path, allClosed, pass, pIdx, N_waste, T);
            }
        }
    };

    // Sequenced execution: Part by Part!
    for (const auto& part : parts) {
        // 1. Cut all internal holes of this part first (down to full depth)
        for (int holeIdx : part.holes) {
            if (holeIdx >= 0 && holeIdx < static_cast<int>(items.size())) {
                cutContourAllPasses(items[holeIdx]);
            }
        }

        // 2. Cut outer boundary of this part (down to full depth with holding tabs)
        cutOuterBoundaryAllPasses(part);
    }

    // Final. Rapid retract to Home Position
    postp::ToolpathPoint pHomeEnd;
    pHomeEnd.motion = postp::MotionType::Rapid;
    pHomeEnd.x = params.homeX;
    pHomeEnd.y = params.homeY;
    pHomeEnd.z = params.homeZ;
    pts.push_back(pHomeEnd);

    return pts;
}

// ---------------------------------------------------------------------------
// 2. 2D Pocket Toolpath Generation (with island avoidance)
// ---------------------------------------------------------------------------

std::vector<postp::ToolpathPoint> CamEngine::generatePocketToolpath(
    const std::vector<core::Polyline>& boundaries,
    const db::ToolDefinition& tool,
    const PocketParams& params
) {
    return generatePocketToolpath(boundaries, {}, tool, params);
}

std::vector<postp::ToolpathPoint> CamEngine::generatePocketToolpath(
    const std::vector<core::Polyline>& boundaries,
    const std::vector<core::Polyline>& islands,
    const db::ToolDefinition& tool,
    const PocketParams& params
) {
    std::vector<postp::ToolpathPoint> pts;
    if (boundaries.empty() || tool.diameter <= 0.0) return pts;

    const double toolRadius = tool.diameter * 0.5;
    const double effectiveAllowance = std::max(0.0, params.allowance);
    const double stepover = (params.stepoverDistance > 0.0)
        ? params.stepoverDistance
        : std::max(0.1, tool.diameter * (params.stepoverPercent / 100.0));
    const double stepdown = (tool.stepdown > 0.0)
        ? tool.stepdown
        : ((params.stepdown > 0.0) ? params.stepdown : 3.0);
    const double targetDepth = params.targetDepth;
    const double totalDepth = std::abs(targetDepth - params.startDepth);
    if (totalDepth <= 1e-4) return pts;

    const int numPasses = std::max(1, static_cast<int>(std::ceil(totalDepth / stepdown)));

    // 1. Classify boundaries vs islands & compute pocket areas hierarchically
    PathsD pocketArea;

    if (islands.empty()) {
        // Topological nesting analysis:
        // Even nesting depth (0, 2...) = pocket cavities
        // Odd nesting depth (1, 3...)  = islands inside cavities
        std::vector<PathD> allTess;
        allTess.reserve(boundaries.size());
        for (const auto& poly : boundaries) {
            PathD p = polylineToPathD(poly);
            if (!p.empty()) {
                allTess.push_back(p);
            }
        }

        const size_t n = allTess.size();
        std::vector<int> nestingDepth(n, 0);
        int maxDepth = 0;
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) {
                if (i != j && isContainedIn(allTess[i], allTess[j])) {
                    nestingDepth[i]++;
                }
            }
            maxDepth = std::max(maxDepth, nestingDepth[i]);
        }

        std::map<int, PathsD> depthPaths;
        for (size_t i = 0; i < n; ++i) {
            depthPaths[nestingDepth[i]].push_back(allTess[i]);
        }

        for (int d = 0; d <= maxDepth; d += 2) {
            auto itBound = depthPaths.find(d);
            if (itBound == depthPaths.end()) continue;

            PathsD levelBoundaries = itBound->second;
            PathsD levelIslands;
            auto itIsland = depthPaths.find(d + 1);
            if (itIsland != depthPaths.end()) {
                levelIslands = itIsland->second;
            }

            for (auto& bp : levelBoundaries) {
                if (!IsPositive(bp)) std::reverse(bp.begin(), bp.end());
            }
            for (auto& ip : levelIslands) {
                if (!IsPositive(ip)) std::reverse(ip.begin(), ip.end());
            }

            PathsD levelPocket;
            if (levelIslands.empty()) {
                levelPocket = levelBoundaries;
            } else {
                levelPocket = Difference(levelBoundaries, levelIslands, FillRule::NonZero);
            }
            pocketArea.insert(pocketArea.end(), levelPocket.begin(), levelPocket.end());
        }
    } else {
        PathsD boundaryPaths;
        PathsD islandPaths;
        for (const auto& poly : boundaries) {
            PathD p = polylineToPathD(poly);
            if (!p.empty()) boundaryPaths.push_back(p);
        }
        for (const auto& poly : islands) {
            PathD p = polylineToPathD(poly);
            if (!p.empty()) islandPaths.push_back(p);
        }

        if (boundaryPaths.empty()) return pts;

        for (auto& bp : boundaryPaths) {
            if (!IsPositive(bp)) std::reverse(bp.begin(), bp.end());
        }
        for (auto& ip : islandPaths) {
            if (!IsPositive(ip)) std::reverse(ip.begin(), ip.end());
        }

        pocketArea = Difference(boundaryPaths, islandPaths, FillRule::NonZero);
    }

    if (pocketArea.empty()) return pts;

    // First radial offset: tool radius + allowance (+0.005mm safety margin for AdaptiveOffset)
    const bool isAdaptive = (params.strategy == PocketStrategy::AdaptiveOffset);
    const double firstInset = isAdaptive
        ? (toolRadius + effectiveAllowance + 0.005)
        : (toolRadius + effectiveAllowance);

    // Decompose pocketArea into independent disjoint cavities (pocket-by-pocket)
    struct PocketCavity {
        PathsD area;
    };
    std::vector<PocketCavity> cavities;
    for (const auto& path : pocketArea) {
        if (IsPositive(path)) {
            PocketCavity cav;
            cav.area.push_back(path);
            cavities.push_back(cav);
        }
    }
    for (const auto& path : pocketArea) {
        if (!IsPositive(path)) {
            bool assigned = false;
            for (auto& cav : cavities) {
                if (!cav.area.empty() && isContainedIn(path, cav.area[0])) {
                    cav.area.push_back(path);
                    assigned = true;
                    break;
                }
            }
            if (!assigned && !cavities.empty()) {
                cavities[0].area.push_back(path);
            }
        }
    }
    if (cavities.empty()) {
        cavities.push_back(PocketCavity{pocketArea});
    }

    for (const auto& cav : cavities) {
        const PathsD currentPocketArea = cav.area;
        PathsD pocketCutArea = isAdaptive
            ? Clipper2Lib::InflatePaths(currentPocketArea, -firstInset, JoinType::Round, EndType::Polygon, 2.0, 4, 0.002)
            : InflatePaths(currentPocketArea, -firstInset, JoinType::Round, EndType::Polygon);

        if (pocketCutArea.empty()) {
            continue;
        }

        size_t islandCount = 0;
        for (const auto& path : currentPocketArea) {
            if (!Clipper2Lib::IsPositive(path)) {
                islandCount++;
            }
        }
        const bool hasMultipleIslands = (islandCount >= 2);

        // Transition verification zone: permissive (0.08 mm) for boundary chord rounding
        const PathsD transitionAllowedArea = InflatePaths(pocketCutArea, 0.08, JoinType::Miter, EndType::Polygon);

        // Helper lambda to plunge tool to depth
        auto appendPlunge = [&](const PointD& pt, double currentZ) {
            postp::ToolpathPoint pStart;
            pStart.motion = postp::MotionType::Rapid;
            pStart.x = pt.x;
            pStart.y = pt.y;
            pStart.z = params.safeZ;
            pts.push_back(pStart);

            postp::ToolpathPoint pPlunge;
            pPlunge.motion = postp::MotionType::LinearFeed;
            pPlunge.x = pt.x;
            pPlunge.y = pt.y;
            pPlunge.z = currentZ;
            pPlunge.feedRate = params.plungeRate;
            pts.push_back(pPlunge);
        };

        auto appendRetract = [&](const PointD& pt) {
            PointD rPt = pt;
            if (!pts.empty()) {
                rPt.x = pts.back().x;
                rPt.y = pts.back().y;
            }
            postp::ToolpathPoint pRetract;
            pRetract.motion = postp::MotionType::Rapid;
            pRetract.x = rPt.x;
            pRetract.y = rPt.y;
            pRetract.z = params.safeZ;
            pts.push_back(pRetract);
        };

        auto appendSafeApproachToEntry = [&](const PointD& entryPt, double entryZ, double feed) {
            postp::ToolpathPoint pSafe;
            pSafe.motion = postp::MotionType::Rapid;
            pSafe.x = entryPt.x;
            pSafe.y = entryPt.y;
            pSafe.z = params.safeZ;
            pts.push_back(pSafe);

            const double approachZ = std::min(params.safeZ, entryZ + 0.5);
            if (approachZ >= 0.0) {
                postp::ToolpathPoint pApp = pSafe;
                pApp.z = approachZ;
                pts.push_back(pApp);
            } else {
                const double safeClearZ = std::min(params.safeZ, 0.5);
                if (params.safeZ > safeClearZ + 1e-4) {
                    postp::ToolpathPoint pClear = pSafe;
                    pClear.z = safeClearZ;
                    pts.push_back(pClear);
                }
                postp::ToolpathPoint pFeedApp;
                pFeedApp.motion = postp::MotionType::LinearFeed;
                pFeedApp.x = entryPt.x;
                pFeedApp.y = entryPt.y;
                pFeedApp.z = approachZ;
                pFeedApp.feedRate = (feed > 1.0) ? feed : params.plungeRate;
                pts.push_back(pFeedApp);
            }
        };

        auto isSafePlungeCenter = [&](const PointD& pt, double clearance) -> bool {
            if (currentPocketArea.empty()) return false;
            if (Clipper2Lib::PointInPolygon(pt, currentPocketArea[0]) != Clipper2Lib::PointInPolygonResult::IsInside) {
                return false;
            }
            // Clearance from outer boundary edges
            const auto& outer = currentPocketArea[0];
            for (size_t v = 0; v < outer.size(); ++v) {
                const auto& pA = outer[v];
                const auto& pB = outer[(v + 1) % outer.size()];
                const double vx = pB.x - pA.x;
                const double vy = pB.y - pA.y;
                const double lenSq = vx * vx + vy * vy;
                double dist = 0.0;
                if (lenSq < 1e-8) {
                    dist = std::hypot(pt.x - pA.x, pt.y - pA.y);
                } else {
                    const double t = std::max(0.0, std::min(1.0, ((pt.x - pA.x) * vx + (pt.y - pA.y) * vy) / lenSq));
                    dist = std::hypot(pt.x - (pA.x + t * vx), pt.y - (pA.y + t * vy));
                }
                if (dist < clearance) {
                    return false;
                }
            }
            // Clearance from all islands
            for (size_t i = 1; i < currentPocketArea.size(); ++i) {
                const auto& island = currentPocketArea[i];
                if (Clipper2Lib::PointInPolygon(pt, island) != Clipper2Lib::PointInPolygonResult::IsOutside) {
                    return false;
                }
                for (size_t v = 0; v < island.size(); ++v) {
                    const auto& pA = island[v];
                    const auto& pB = island[(v + 1) % island.size()];
                    const double vx = pB.x - pA.x;
                    const double vy = pB.y - pA.y;
                    const double lenSq = vx * vx + vy * vy;
                    double dist = 0.0;
                    if (lenSq < 1e-8) {
                        dist = std::hypot(pt.x - pA.x, pt.y - pA.y);
                    } else {
                        const double t = std::max(0.0, std::min(1.0, ((pt.x - pA.x) * vx + (pt.y - pA.y) * vy) / lenSq));
                        dist = std::hypot(pt.x - (pA.x + t * vx), pt.y - (pA.y + t * vy));
                    }
                    if (dist < clearance) {
                        return false;
                    }
                }
            }
            return true;
        };

        auto appendRampEntryAlongPath = [&](const PathD& rampPath, double zTop, double zTarget) -> PointD {
            if (rampPath.empty()) return PointD(0.0, 0.0);

            const double deltaZ = zTop - zTarget;
            if (deltaZ <= 0.001) {
                appendPlunge(rampPath[0], zTarget);
                for (size_t i = 1; i < rampPath.size(); ++i) {
                    postp::ToolpathPoint pCut;
                    pCut.motion = postp::MotionType::LinearFeed;
                    pCut.x = rampPath[i].x;
                    pCut.y = rampPath[i].y;
                    pCut.z = zTarget;
                    pCut.feedRate = params.feedRate;
                    pts.push_back(pCut);
                }
                postp::ToolpathPoint pClose;
                pClose.motion = postp::MotionType::LinearFeed;
                pClose.x = rampPath[0].x;
                pClose.y = rampPath[0].y;
                pClose.z = zTarget;
                pClose.feedRate = params.feedRate;
                pts.push_back(pClose);
                return rampPath[0];
            }

            const PathDistances pd = computePathDistances(rampPath, true);
            if (pd.totalLength < 1e-4 || (params.addRamping && params.ramp.useMinLength && pd.totalLength < params.ramp.minLength)) {
                appendPlunge(rampPath[0], zTarget);
                for (size_t i = 1; i < rampPath.size(); ++i) {
                    postp::ToolpathPoint pCut;
                    pCut.motion = postp::MotionType::LinearFeed;
                    pCut.x = rampPath[i].x;
                    pCut.y = rampPath[i].y;
                    pCut.z = zTarget;
                    pCut.feedRate = params.feedRate;
                    pts.push_back(pCut);
                }
                postp::ToolpathPoint pClose;
                pClose.motion = postp::MotionType::LinearFeed;
                pClose.x = rampPath[0].x;
                pClose.y = rampPath[0].y;
                pClose.z = zTarget;
                pClose.feedRate = params.feedRate;
                pts.push_back(pClose);
                return rampPath[0];
            }

            const PointD& p0 = rampPath[0];

            const RampType rType = params.ramp.type;
            const double zEntry = (rType != RampType::Spiral && params.ramp.useStartHeight && params.ramp.startHeight > 0.0)
                ? std::min(params.safeZ, zTop + params.ramp.startHeight)
                : zTop;
            const double totalDeltaZ = zEntry - zTarget;

            const double rampAngleDeg = (params.addRamping && params.ramp.useMaxAngle && params.ramp.maxAngle > 0.1)
                ? params.ramp.maxAngle
                : ((params.helicalRampAngle > 0.1) ? params.helicalRampAngle : 2.5);
            const double angRad = rampAngleDeg * std::numbers::pi / 180.0;
            const double rampFeed = (params.helicalPlungeFeedRate > 10.0) ? params.helicalPlungeFeedRate : params.plungeRate;

            appendSafeApproachToEntry(p0, zEntry, rampFeed);

            if (rType == RampType::Spiral) {
                // --- 1. CORE SPIRAL ---
                // Detect circular contour
                double minX = std::numeric_limits<double>::max(), maxX = -minX;
                double minY = std::numeric_limits<double>::max(), maxY = -minY;
                for (const auto& pt : rampPath) {
                    minX = std::min(minX, pt.x); maxX = std::max(maxX, pt.x);
                    minY = std::min(minY, pt.y); maxY = std::max(maxY, pt.y);
                }
                const double cx = (minX + maxX) * 0.5;
                const double cy = (minY + maxY) * 0.5;
                const double w = maxX - minX;
                const double h = maxY - minY;
                const double rNom = (w + h) * 0.25;
                bool pathIsCircle = false;
                if (w > 0.5 && std::abs(w - h) < 0.05) {
                    pathIsCircle = true;
                    for (size_t k = 0; k < std::min(rampPath.size(), size_t(16)); ++k) {
                        if (std::abs(std::hypot(rampPath[k].x - cx, rampPath[k].y - cy) - rNom) > 0.05) {
                            pathIsCircle = false;
                            break;
                        }
                    }
                }

                if (pathIsCircle) {
                    // Feed to zTop entry position
                    postp::ToolpathPoint pEntry;
                    pEntry.motion = postp::MotionType::LinearFeed;
                    pEntry.x = p0.x;
                    pEntry.y = p0.y;
                    pEntry.z = zTop;
                    pEntry.feedRate = rampFeed;
                    pts.push_back(pEntry);

                    const PointD pMid(2.0 * cx - p0.x, 2.0 * cy - p0.y);
                    const double cross = (rampPath.size() >= 2)
                        ? ((p0.x - cx) * (rampPath[1].y - p0.y) - (p0.y - cy) * (rampPath[1].x - p0.x))
                        : -1.0;
                    const bool isCW = (cross < 0.0);
                    const postp::MotionType arcMotion = isCW ? postp::MotionType::ArcCW : postp::MotionType::ArcCCW;

                    const double circ = 2.0 * std::numbers::pi * rNom;
                    const double pitchZ = std::max(0.1, circ * std::tan(angRad));
                    const int numTurns = std::max(1, static_cast<int>(std::ceil(totalDeltaZ / pitchZ)));
                    const double dzTurn = totalDeltaZ / static_cast<double>(numTurns);

                    for (int t = 0; t < numTurns; ++t) {
                        const double zStartTurn = zEntry - t * dzTurn;
                        const double zMidTurn = zStartTurn - 0.5 * dzTurn;
                        const double zEndTurn = zEntry - (t + 1) * dzTurn;

                        postp::ToolpathPoint arc1;
                        arc1.motion = arcMotion;
                        arc1.isArc = true;
                        arc1.x = pMid.x;
                        arc1.y = pMid.y;
                        arc1.z = zMidTurn;
                        arc1.feedRate = rampFeed;
                        arc1.i = cx - p0.x;
                        arc1.j = cy - p0.y;

                        postp::ToolpathPoint startArc1;
                        startArc1.x = p0.x;
                        startArc1.y = p0.y;
                        startArc1.z = zStartTurn;
                        postp::PostProcessor::splitArcAtCardinalAxes(startArc1, arc1, pts);

                        postp::ToolpathPoint arc2;
                        arc2.motion = arcMotion;
                        arc2.isArc = true;
                        arc2.x = p0.x;
                        arc2.y = p0.y;
                        arc2.z = zEndTurn;
                        arc2.feedRate = rampFeed;
                        arc2.i = cx - pMid.x;
                        arc2.j = cy - pMid.y;

                        postp::ToolpathPoint startArc2;
                        startArc2.x = pMid.x;
                        startArc2.y = pMid.y;
                        startArc2.z = zMidTurn;
                        postp::PostProcessor::splitArcAtCardinalAxes(startArc2, arc2, pts);
                    }

                    // Flat bottom cleanup pass (1 full 360° circle at zTarget)
                    postp::ToolpathPoint clean1;
                    clean1.motion = arcMotion;
                    clean1.isArc = true;
                    clean1.x = pMid.x;
                    clean1.y = pMid.y;
                    clean1.z = zTarget;
                    clean1.feedRate = params.feedRate;
                    clean1.i = cx - p0.x;
                    clean1.j = cy - p0.y;

                    postp::ToolpathPoint startClean1;
                    startClean1.x = p0.x;
                    startClean1.y = p0.y;
                    startClean1.z = zTarget;
                    postp::PostProcessor::splitArcAtCardinalAxes(startClean1, clean1, pts);

                    postp::ToolpathPoint clean2;
                    clean2.motion = arcMotion;
                    clean2.isArc = true;
                    clean2.x = p0.x;
                    clean2.y = p0.y;
                    clean2.z = zTarget;
                    clean2.feedRate = params.feedRate;
                    clean2.i = cx - pMid.x;
                    clean2.j = cy - pMid.y;

                    postp::ToolpathPoint startClean2;
                    startClean2.x = pMid.x;
                    startClean2.y = pMid.y;
                    startClean2.z = zTarget;
                    postp::PostProcessor::splitArcAtCardinalAxes(startClean2, clean2, pts);

                    return p0;
                } else {
                    // Continuous 3D helical descent along polygon path
                    postp::ToolpathPoint pEntry;
                    pEntry.motion = postp::MotionType::LinearFeed;
                    pEntry.x = p0.x;
                    pEntry.y = p0.y;
                    pEntry.z = zTop;
                    pEntry.feedRate = rampFeed;
                    pts.push_back(pEntry);

                    const double pitchZ = std::max(0.1, pd.totalLength * std::tan(angRad));
                    const int numTurns = std::max(1, static_cast<int>(std::ceil(totalDeltaZ / pitchZ)));
                    const double dzTurn = totalDeltaZ / static_cast<double>(numTurns);

                    for (int t = 0; t < numTurns; ++t) {
                        const double zStartTurn = zEntry - t * dzTurn;
                        const double zEndTurn = zEntry - (t + 1) * dzTurn;
                        for (size_t i = 1; i < rampPath.size(); ++i) {
                            const double frac = pd.cumDists[i] / pd.totalLength;
                            postp::ToolpathPoint pRamp;
                            pRamp.motion = postp::MotionType::LinearFeed;
                            pRamp.x = rampPath[i].x;
                            pRamp.y = rampPath[i].y;
                            pRamp.z = zStartTurn + frac * (zEndTurn - zStartTurn);
                            pRamp.feedRate = rampFeed;
                            pts.push_back(pRamp);
                        }
                        postp::ToolpathPoint pClose;
                        pClose.motion = postp::MotionType::LinearFeed;
                        pClose.x = p0.x;
                        pClose.y = p0.y;
                        pClose.z = zEndTurn;
                        pClose.feedRate = rampFeed;
                        pts.push_back(pClose);
                    }

                    // Flat bottom cleanup lap
                    for (size_t i = 1; i < rampPath.size(); ++i) {
                        postp::ToolpathPoint pCut;
                        pCut.motion = postp::MotionType::LinearFeed;
                        pCut.x = rampPath[i].x;
                        pCut.y = rampPath[i].y;
                        pCut.z = zTarget;
                        pCut.feedRate = params.feedRate;
                        pts.push_back(pCut);
                    }
                    postp::ToolpathPoint pClose;
                    pClose.motion = postp::MotionType::LinearFeed;
                    pClose.x = p0.x;
                    pClose.y = p0.y;
                    pClose.z = zTarget;
                    pClose.feedRate = params.feedRate;
                    pts.push_back(pClose);

                    return p0;
                }
            } else if (rType == RampType::ZigZag) {
                // --- 2. ZIG-ZAG RAMPING ---
                postp::ToolpathPoint pEntry;
                pEntry.motion = postp::MotionType::LinearFeed;
                pEntry.x = p0.x;
                pEntry.y = p0.y;
                pEntry.z = zEntry;
                pEntry.feedRate = rampFeed;
                pts.push_back(pEntry);

                double lStroke = pd.totalLength * 0.5;
                if (params.ramp.useMaxLength && params.ramp.maxLength > 1e-3) {
                    lStroke = std::min(params.ramp.maxLength, pd.totalLength);
                }
                lStroke = std::max(0.2, lStroke);

                const double hStroke = std::max(1e-4, lStroke * std::tan(angRad));
                const int numStrokes = std::max(1, static_cast<int>(std::ceil(totalDeltaZ / hStroke)));
                const double dz = totalDeltaZ / static_cast<double>(numStrokes);

                for (int k = 0; k < numStrokes; ++k) {
                    const double z0 = zEntry - k * dz;
                    const double z1 = zEntry - (k + 1) * dz;
                    const bool forward = (k % 2 == 0);
                    const auto sub = forward ? sampleSubpath(rampPath, pd, true, 0.0, lStroke)
                                             : sampleSubpath(rampPath, pd, true, lStroke, 0.0);
                    const double dStart = forward ? 0.0 : lStroke;
                    const double dEnd = forward ? lStroke : 0.0;
                    const double strokeLen = std::abs(dEnd - dStart);

                    for (size_t s = 1; s < sub.size(); ++s) {
                        const double frac = (strokeLen > 1e-6) ? (std::abs(sub[s].second - dStart) / strokeLen) : 1.0;
                        postp::ToolpathPoint pRamp;
                        pRamp.motion = postp::MotionType::LinearFeed;
                        pRamp.x = sub[s].first.x;
                        pRamp.y = sub[s].first.y;
                        pRamp.z = z0 + frac * (z1 - z0);
                        pRamp.feedRate = rampFeed;
                        pts.push_back(pRamp);
                    }
                }

                // Complete full flat cleanup lap at zTarget
                if (numStrokes % 2 == 0) {
                    for (size_t i = 1; i < rampPath.size(); ++i) {
                        postp::ToolpathPoint pCut;
                        pCut.motion = postp::MotionType::LinearFeed;
                        pCut.x = rampPath[i].x;
                        pCut.y = rampPath[i].y;
                        pCut.z = zTarget;
                        pCut.feedRate = params.feedRate;
                        pts.push_back(pCut);
                    }
                    postp::ToolpathPoint pClose;
                    pClose.motion = postp::MotionType::LinearFeed;
                    pClose.x = p0.x;
                    pClose.y = p0.y;
                    pClose.z = zTarget;
                    pClose.feedRate = params.feedRate;
                    pts.push_back(pClose);
                    return p0;
                } else {
                    const auto subRest = sampleSubpath(rampPath, pd, true, lStroke, pd.totalLength);
                    for (size_t s = 1; s < subRest.size(); ++s) {
                        postp::ToolpathPoint pCut;
                        pCut.motion = postp::MotionType::LinearFeed;
                        pCut.x = subRest[s].first.x;
                        pCut.y = subRest[s].first.y;
                        pCut.z = zTarget;
                        pCut.feedRate = params.feedRate;
                        pts.push_back(pCut);
                    }
                    const auto subLap = sampleSubpath(rampPath, pd, true, 0.0, lStroke);
                    for (size_t s = 1; s < subLap.size(); ++s) {
                        postp::ToolpathPoint pCut;
                        pCut.motion = postp::MotionType::LinearFeed;
                        pCut.x = subLap[s].first.x;
                        pCut.y = subLap[s].first.y;
                        pCut.z = zTarget;
                        pCut.feedRate = params.feedRate;
                        pts.push_back(pCut);
                    }
                    return subLap.back().first;
                }
            } else {
                // --- 3. SMOOTH RAMPING ---
                postp::ToolpathPoint pEntry;
                pEntry.motion = postp::MotionType::LinearFeed;
                pEntry.x = p0.x;
                pEntry.y = p0.y;
                pEntry.z = zEntry;
                pEntry.feedRate = rampFeed;
                pts.push_back(pEntry);

                double lRamp = totalDeltaZ / std::tan(angRad);
                if (params.ramp.useMaxLength && params.ramp.maxLength > 1e-3) {
                    lRamp = std::min(params.ramp.maxLength, lRamp);
                }
                lRamp = std::clamp(lRamp, 0.2, pd.totalLength);

                const auto subRamp = sampleSubpath(rampPath, pd, true, 0.0, lRamp);
                for (size_t s = 1; s < subRamp.size(); ++s) {
                    const double frac = (lRamp > 1e-6) ? (subRamp[s].second / lRamp) : 1.0;
                    postp::ToolpathPoint pRamp;
                    pRamp.motion = postp::MotionType::LinearFeed;
                    pRamp.x = subRamp[s].first.x;
                    pRamp.y = subRamp[s].first.y;
                    pRamp.z = zEntry - frac * totalDeltaZ;
                    pRamp.feedRate = rampFeed;
                    pts.push_back(pRamp);
                }

                // Cut the rest of the ring flat at zTarget
                const auto subRest = sampleSubpath(rampPath, pd, true, lRamp, pd.totalLength);
                for (size_t s = 1; s < subRest.size(); ++s) {
                    postp::ToolpathPoint pCut;
                    pCut.motion = postp::MotionType::LinearFeed;
                    pCut.x = subRest[s].first.x;
                    pCut.y = subRest[s].first.y;
                    pCut.z = zTarget;
                    pCut.feedRate = params.feedRate;
                    pts.push_back(pCut);
                }

                // Clean-up overlap over ramp portion at zTarget
                const auto subClean = sampleSubpath(rampPath, pd, true, 0.0, lRamp);
                for (size_t s = 1; s < subClean.size(); ++s) {
                    postp::ToolpathPoint pCut;
                    pCut.motion = postp::MotionType::LinearFeed;
                    pCut.x = subClean[s].first.x;
                    pCut.y = subClean[s].first.y;
                    pCut.z = zTarget;
                    pCut.feedRate = params.feedRate;
                    pts.push_back(pCut);
                }
                return subClean.back().first;
            }
        };

        auto appendRampAlongLinearSegment = [&](const PathD& seg, double zTop, double zTarget) {
            if (seg.size() < 2) return;
            const PointD& p0 = seg.front();
            const PointD& p1 = seg.back();
            const double segLen = std::hypot(p1.x - p0.x, p1.y - p0.y);
            const double deltaZ = zTop - zTarget;

            if (segLen < 1e-4 || deltaZ <= 0.001 ||
                (params.addRamping && params.ramp.useMinLength && segLen < params.ramp.minLength)) {
                appendPlunge(p0, zTarget);
                for (size_t i = 1; i < seg.size(); ++i) {
                    postp::ToolpathPoint pCut;
                    pCut.motion = postp::MotionType::LinearFeed;
                    pCut.x = seg[i].x;
                    pCut.y = seg[i].y;
                    pCut.z = zTarget;
                    pCut.feedRate = params.feedRate;
                    pts.push_back(pCut);
                }
                return;
            }

            const RampType rType = params.ramp.type;
            const double zEntry = (params.ramp.useStartHeight && params.ramp.startHeight > 0.0)
                ? std::min(params.safeZ, zTop + params.ramp.startHeight)
                : zTop;
            const double totalDeltaZ = zEntry - zTarget;

            const double rampAngleDeg = (params.addRamping && params.ramp.useMaxAngle && params.ramp.maxAngle > 0.1)
                ? params.ramp.maxAngle
                : 5.0;
            const double angRad = rampAngleDeg * std::numbers::pi / 180.0;
            const double rampFeed = (params.helicalPlungeFeedRate > 10.0) ? params.helicalPlungeFeedRate : params.plungeRate;

            appendSafeApproachToEntry(p0, zEntry, rampFeed);

            postp::ToolpathPoint pEntry;
            pEntry.motion = postp::MotionType::LinearFeed;
            pEntry.x = p0.x;
            pEntry.y = p0.y;
            pEntry.z = zEntry;
            pEntry.feedRate = rampFeed;
            pts.push_back(pEntry);

            if (rType == RampType::ZigZag) {
                double lStroke = segLen;
                if (params.ramp.useMaxLength && params.ramp.maxLength > 1e-3) {
                    lStroke = std::min(params.ramp.maxLength, segLen);
                }
                lStroke = std::max(0.1, lStroke);

                const double hStroke = std::max(1e-4, lStroke * std::tan(angRad));
                const int numStrokes = std::max(1, static_cast<int>(std::ceil(totalDeltaZ / hStroke)));
                const double dz = totalDeltaZ / static_cast<double>(numStrokes);

                const PointD pStroke(p0.x + (lStroke / segLen) * (p1.x - p0.x),
                                     p0.y + (lStroke / segLen) * (p1.y - p0.y));

                for (int k = 0; k < numStrokes; ++k) {
                    const double z1 = zEntry - (k + 1) * dz;
                    const bool forward = (k % 2 == 0);
                    const PointD& targetPt = forward ? pStroke : p0;

                    postp::ToolpathPoint pRamp;
                    pRamp.motion = postp::MotionType::LinearFeed;
                    pRamp.x = targetPt.x;
                    pRamp.y = targetPt.y;
                    pRamp.z = z1;
                    pRamp.feedRate = rampFeed;
                    pts.push_back(pRamp);
                }

                if (numStrokes % 2 == 0) {
                    postp::ToolpathPoint pFinal;
                    pFinal.motion = postp::MotionType::LinearFeed;
                    pFinal.x = p1.x;
                    pFinal.y = p1.y;
                    pFinal.z = zTarget;
                    pFinal.feedRate = params.feedRate;
                    pts.push_back(pFinal);
                } else {
                    if (lStroke < segLen - 1e-4) {
                        postp::ToolpathPoint pFinal;
                        pFinal.motion = postp::MotionType::LinearFeed;
                        pFinal.x = p1.x;
                        pFinal.y = p1.y;
                        pFinal.z = zTarget;
                        pFinal.feedRate = params.feedRate;
                        pts.push_back(pFinal);
                    }
                }
            } else {
                // Smooth ramp forward along segment
                double lRamp = totalDeltaZ / std::tan(angRad);
                if (params.ramp.useMaxLength && params.ramp.maxLength > 1e-3) {
                    lRamp = std::min(params.ramp.maxLength, lRamp);
                }
                lRamp = std::min(lRamp, segLen);

                if (lRamp < segLen - 1e-4) {
                    const PointD pRampEnd(p0.x + (lRamp / segLen) * (p1.x - p0.x),
                                          p0.y + (lRamp / segLen) * (p1.y - p0.y));
                    postp::ToolpathPoint pRamp;
                    pRamp.motion = postp::MotionType::LinearFeed;
                    pRamp.x = pRampEnd.x;
                    pRamp.y = pRampEnd.y;
                    pRamp.z = zTarget;
                    pRamp.feedRate = rampFeed;
                    pts.push_back(pRamp);

                    postp::ToolpathPoint pCut;
                    pCut.motion = postp::MotionType::LinearFeed;
                    pCut.x = p1.x;
                    pCut.y = p1.y;
                    pCut.z = zTarget;
                    pCut.feedRate = params.feedRate;
                    pts.push_back(pCut);
                } else {
                    postp::ToolpathPoint pRamp;
                    pRamp.motion = postp::MotionType::LinearFeed;
                    pRamp.x = p1.x;
                    pRamp.y = p1.y;
                    pRamp.z = zTarget;
                    pRamp.feedRate = rampFeed;
                    pts.push_back(pRamp);
                }
            }
        };

        const double fastFloorFeed = isAdaptive
            ? ((params.stayDownFastFeedRate > 100.0)
                ? params.stayDownFastFeedRate
                : ((params.nonCuttingFeedRate > 100.0) ? params.nonCuttingFeedRate : 3500.0))
            : 0.0;

        // Pure stay-down transition with strict island and boundary collision verification
        auto canTransition = [&](const PointD& fromPt, const PointD& toPt, double maxDist) -> bool {
            if (!params.stayDown) return false;
            const double dist = std::hypot(toPt.x - fromPt.x, toPt.y - fromPt.y);
            if (dist < 0.05) return true;
            if (dist > maxDist) return false;

            PathD testLink;
            testLink.push_back(fromPt);
            testLink.push_back(toPt);

            ClipperD linkChecker;
            linkChecker.AddOpenSubject({testLink});
            linkChecker.AddClip(transitionAllowedArea);
            PathsD clippedLinks, dummyClosed;
            linkChecker.Execute(ClipType::Intersection, FillRule::NonZero, dummyClosed, clippedLinks);

            // If clipped into multiple segments or absent, it crosses an island or boundary!
            if (clippedLinks.size() != 1 || clippedLinks[0].size() < 2) {
                return false;
            }

            const auto& cSeg = clippedLinks[0];
            double clippedLen = 0.0;
            for (size_t i = 1; i < cSeg.size(); ++i) {
                clippedLen += std::hypot(cSeg[i].x - cSeg[i - 1].x,
                                         cSeg[i].y - cSeg[i - 1].y);
            }
            return (std::abs(clippedLen - dist) <= 0.05);
        };

        auto appendTransition = [&](const PointD& fromPt, const PointD& toPt, double currentZ, double maxAllowedDist = -1.0, double feedOverride = 0.0) -> bool {
            if (!params.stayDown) return false;
            const double dist = std::hypot(toPt.x - fromPt.x, toPt.y - fromPt.y);
            if (dist < 0.05) return true;
            const double defaultLimit = (params.maxStayDownDistance > 0.0)
                ? params.maxStayDownDistance
                : (isAdaptive ? 1000.0 : 0.0);
            const double limitDist = (maxAllowedDist > 0.0) ? maxAllowedDist : defaultLimit;
            if (!canTransition(fromPt, toPt, limitDist)) return false;

            // Direct planar transition at cutting feed rate (or fast floor feedrate)
            postp::ToolpathPoint pDirect;
            pDirect.motion = postp::MotionType::LinearFeed;
            pDirect.x = toPt.x;
            pDirect.y = toPt.y;
            pDirect.z = currentZ;
            pDirect.feedRate = (feedOverride > 0.0) ? feedOverride : params.feedRate;
            pts.push_back(pDirect);
            return true;
        };

        // Helical ramp entry for adaptive pocket opening
        auto appendHelicalEntry = [&](const PointD& targetPt, double zTop, double zTarget, const PointD* preferredCenter = nullptr, const PathD* onPath = nullptr) {
            const double deltaZ = zTop - zTarget;
            if (deltaZ <= 0.01) {
                appendPlunge(targetPt, zTarget);
                return;
            }

            double helixRadius = (params.helicalRampRadius > 0.05)
                ? params.helicalRampRadius
                : std::max(0.3, toolRadius * 0.5);
            PathsD helixAllowed = InflatePaths(pocketCutArea, -helixRadius, JoinType::Round, EndType::Polygon);
            while (helixAllowed.empty() && helixRadius > 0.2) {
                helixRadius *= 0.7;
                helixAllowed = InflatePaths(pocketCutArea, -helixRadius, JoinType::Round, EndType::Polygon);
            }

            if (helixAllowed.empty()) {
                if (onPath && !onPath->empty()) {
                    appendRampEntryAlongPath(*onPath, zTop, zTarget);
                } else {
                    appendPlunge(targetPt, zTarget);
                }
                return;
            }

            // Determine safe center in helixAllowed that belongs to the same local branch as targetPt
            PointD safeCenter = targetPt;
            const PathD* bestHelixPath = nullptr;
            double bestPathDist2 = std::numeric_limits<double>::max();
            PointD bestPtInAllowed = targetPt;
            for (const auto& path : helixAllowed) {
                for (const auto& pt : path) {
                    const double d2 = std::hypot(pt.x - targetPt.x, pt.y - targetPt.y);
                    if (d2 < bestPathDist2) {
                        bestPathDist2 = d2;
                        bestHelixPath = &path;
                        bestPtInAllowed = pt;
                    }
                }
            }

            if (bestHelixPath && !bestHelixPath->empty()) {
                if (preferredCenter && isSafePlungeCenter(*preferredCenter, toolRadius + helixRadius)) {
                    safeCenter = *preferredCenter;
                } else if (isSafePlungeCenter(targetPt, toolRadius + helixRadius)) {
                    safeCenter = targetPt;
                } else {
                    safeCenter = bestPtInAllowed;
                }
            }

            const double circ = 2.0 * std::numbers::pi * helixRadius;
            const double rampAngleDeg = (params.helicalRampAngle > 0.1) ? params.helicalRampAngle : 2.5;
            const double rampPlungeFeed = (params.helicalPlungeFeedRate > 10.0) ? params.helicalPlungeFeedRate : params.plungeRate;
            // Pitch per turn: pitch = circ * tan(rampAngleDeg)
            const double pitchZ = std::max(0.2, circ * std::tan(rampAngleDeg * (std::numbers::pi / 180.0)));
            const int numTurns = std::max(1, static_cast<int>(std::ceil(deltaZ / pitchZ)));
            constexpr int kStepsPerTurn = 16;
            const int totalSteps = numTurns * kStepsPerTurn;

            // Rapid to Safe Z and safe approach height above helix start
            appendSafeApproachToEntry(PointD(safeCenter.x + helixRadius, safeCenter.y), zTop, rampPlungeFeed);

            // Helical descent
            for (int k = 1; k <= totalSteps; ++k) {
                const double theta = (2.0 * std::numbers::pi * k) / kStepsPerTurn;
                const double frac = static_cast<double>(k) / totalSteps;
                const double zCur = zTop - frac * deltaZ;

                postp::ToolpathPoint pH;
                pH.motion = postp::MotionType::LinearFeed;
                pH.x = safeCenter.x + helixRadius * std::cos(theta);
                pH.y = safeCenter.y + helixRadius * std::sin(theta);
                pH.z = zCur;
                pH.feedRate = rampPlungeFeed;
                pts.push_back(pH);
            }

            // Complete 1 horizontal circle at bottom to ensure flat pocket floor
            for (int k = 1; k <= kStepsPerTurn; ++k) {
                const double theta = (2.0 * std::numbers::pi * k) / kStepsPerTurn;
                postp::ToolpathPoint pBottom;
                pBottom.motion = postp::MotionType::LinearFeed;
                pBottom.x = safeCenter.x + helixRadius * std::cos(theta);
                pBottom.y = safeCenter.y + helixRadius * std::sin(theta);
                pBottom.z = zTarget;
                pBottom.feedRate = params.feedRate;
                pts.push_back(pBottom);
            }

            // Connect from safeCenter to targetPt at fast floor feed rate on the floor
            const PointD helixEnd(safeCenter.x + helixRadius, safeCenter.y);
            if (std::hypot(targetPt.x - helixEnd.x, targetPt.y - helixEnd.y) > 1e-4) {
                const double maxLink = std::max(params.maxStayDownDistance, toolRadius * 4.0);
                if (!appendTransition(helixEnd, targetPt, zTarget, maxLink, fastFloorFeed)) {
                    appendRetract(helixEnd);
                    if (onPath && !onPath->empty()) {
                        appendRampEntryAlongPath(*onPath, zTop, zTarget);
                    } else {
                        appendPlunge(targetPt, zTarget);
                    }
                }
            }
        };

        if (params.strategy == PocketStrategy::Offset || isAdaptive) {
            // -------------------------------------------------------------
            // STRATEGY: CONCENTRIC OFFSET / ADAPTIVE OFFSET
            // -------------------------------------------------------------
            const double effectiveStepover = isAdaptive
                ? ((params.trochoidStepoverDistance > 0.0)
                    ? params.trochoidStepoverDistance
                    : std::max(0.1, tool.diameter * (params.trochoidStepoverPercent / 100.0)))
                : stepover;

            std::vector<PathsD> ringPasses;
            ringPasses.push_back(pocketCutArea);

            double currentInset = firstInset + effectiveStepover;
            while (true) {
                PathsD inset = isAdaptive
                    ? Clipper2Lib::InflatePaths(currentPocketArea, -currentInset, JoinType::Round, EndType::Polygon, 2.0, 4, 0.002)
                    : InflatePaths(currentPocketArea, -currentInset, JoinType::Round, EndType::Polygon);
                if (inset.empty()) break;

                if (isAdaptive) {
                    const double cornerFillet = std::min(toolRadius * 0.35, effectiveStepover * 0.5);
                    if (cornerFillet > 0.05) {
                        PathsD processed;
                        processed.reserve(inset.size());
                        for (const auto& path : inset) {
                            if (IsPositive(path)) {
                                PathsD shrunk = Clipper2Lib::InflatePaths({path}, -cornerFillet, JoinType::Miter, EndType::Polygon);
                                if (!shrunk.empty()) {
                                    PathsD rounded = Clipper2Lib::InflatePaths(shrunk, cornerFillet, JoinType::Round, EndType::Polygon, 2.0, 4, 0.002);
                                    if (!rounded.empty() && rounded.size() == 1) {
                                        processed.push_back(rounded[0]);
                                        continue;
                                    }
                                }
                            }
                            processed.push_back(path);
                        }
                        inset = processed;
                    }
                }

                ringPasses.push_back(inset);
                currentInset += effectiveStepover;
            }

            // Ordering: Inside (center outwards) vs Outside (boundary inwards)
            // Adaptive Offset always machines inside-out from the central core
            if (isAdaptive || params.startPoint == PocketStartPoint::Inside) {
                std::reverse(ringPasses.begin(), ringPasses.end());
            }

            // Detect multi-lobe cavities (e.g. an island splitting the cut area into Left/Right pockets) BEFORE reversal
            size_t pocketCutPosCount = 0;
            for (const auto& p : pocketCutArea) {
                if (IsPositive(p)) pocketCutPosCount++;
            }
            size_t multiLobeLevels = 0;
            for (const auto& rg : ringPasses) {
                size_t posCount = 0;
                for (const auto& p : rg) {
                    if (IsPositive(p)) posCount++;
                }
                if (posCount >= 2) multiLobeLevels++;
            }

            // Direction adjustment: Climb vs Conventional
            // In Climb milling:
            //   - Outer cavity boundaries: Counter-Clockwise (CCW, IsPositive == true)
            //   - Islands / inner holes: Clockwise (CW, IsPositive == false)
            // In Conventional milling:
            //   - Outer cavity boundaries: Clockwise (CW, IsPositive == false)
            //   - Islands / inner holes: Counter-Clockwise (CCW, IsPositive == true)
            if (params.direction == PocketDirection::Conventional) {
                for (auto& ringGroup : ringPasses) {
                    for (auto& path : ringGroup) {
                        std::reverse(path.begin(), path.end());
                    }
                }
            }

            struct OffsetRing {
                PathD path;
                bool isBoundaryPass{false};
                size_t passLevel{0};
            };

            const size_t boundaryPassGroupIdx = (isAdaptive || params.startPoint == PocketStartPoint::Inside)
                ? (ringPasses.size() - 1)
                : 0;

            std::vector<OffsetRing> allRings;
            for (size_t gIdx = 0; gIdx < ringPasses.size(); ++gIdx) {
                const bool isBoundary = (gIdx == boundaryPassGroupIdx);
                for (const auto& path : ringPasses[gIdx]) {
                    if (path.size() >= 3) {
                        allRings.push_back(OffsetRing{path, isBoundary, gIdx});
                    }
                }
            }

            // Universal Concentric Loft: interpolate transitional expanding rings between
            // central helical plunge circle and innermost offset ring so tool stepover is never exceeded
            if (isAdaptive && !allRings.empty() && !hasMultipleIslands) {
                const auto& coreRing = allRings[0].path;
                if (IsPositive(coreRing) && coreRing.size() >= 3) {
                    PointD coreCenter(0.0, 0.0);
                    for (const auto& pt : coreRing) {
                        coreCenter.x += pt.x;
                        coreCenter.y += pt.y;
                    }
                    coreCenter.x /= static_cast<double>(coreRing.size());
                    coreCenter.y /= static_cast<double>(coreRing.size());

                    if (Clipper2Lib::PointInPolygon(coreCenter, coreRing) != Clipper2Lib::PointInPolygonResult::IsOutside) {
                        double maxDist = 0.0;
                        for (const auto& pt : coreRing) {
                            maxDist = std::max(maxDist, std::hypot(pt.x - coreCenter.x, pt.y - coreCenter.y));
                        }

                        const double helixRadius = (params.helicalRampRadius > 0.05)
                            ? params.helicalRampRadius
                            : std::max(0.3, toolRadius * 0.5);

                        if (maxDist > helixRadius + effectiveStepover * 1.15) {
                            const int numLoftSteps = std::max(1, static_cast<int>(std::ceil((maxDist - helixRadius) / effectiveStepover)));
                            if (numLoftSteps > 1) {
                                std::vector<OffsetRing> transitionalRings;
                                constexpr int kSamples = 32;

                                for (int s = 1; s < numLoftSteps; ++s) {
                                    const double t = static_cast<double>(s) / numLoftSteps;
                                    PathD transRing;
                                    transRing.reserve(kSamples);

                                    for (int k = 0; k < kSamples; ++k) {
                                        const double theta = (2.0 * std::numbers::pi * k) / kSamples;
                                        const double dx = std::cos(theta);
                                        const double dy = std::sin(theta);

                                        // Intersect ray (coreCenter, (dx, dy)) with coreRing
                                        double rCore = maxDist;
                                        double minR = std::numeric_limits<double>::max();
                                        for (size_t i = 0; i < coreRing.size(); ++i) {
                                            const PointD& pA = coreRing[i];
                                            const PointD& pB = coreRing[(i + 1) % coreRing.size()];
                                            const double vx = pB.x - pA.x;
                                            const double vy = pB.y - pA.y;
                                            const double wx = pA.x - coreCenter.x;
                                            const double wy = pA.y - coreCenter.y;
                                            const double denom = dx * vy - dy * vx;
                                            if (std::abs(denom) > 1e-9) {
                                                const double u = (dy * wx - dx * wy) / denom;
                                                const double r = (wx * vy - wy * vx) / denom;
                                                if (u >= -1e-4 && u <= 1.0001 && r > 0.01) {
                                                    if (r < minR) {
                                                        minR = r;
                                                    }
                                                }
                                            }
                                        }
                                        if (minR < std::numeric_limits<double>::max()) {
                                            rCore = minR;
                                        }

                                        const double rInterp = (1.0 - t) * helixRadius + t * rCore;
                                        transRing.push_back(PointD(coreCenter.x + rInterp * dx, coreCenter.y + rInterp * dy));
                                    }

                                    if (params.direction == PocketDirection::Conventional) {
                                        std::reverse(transRing.begin(), transRing.end());
                                    }
                                    transitionalRings.push_back(OffsetRing{transRing, false});
                                }

                                allRings.insert(allRings.begin(), transitionalRings.begin(), transitionalRings.end());
                            }
                        }
                    }
                }
            }

            const bool needsBranchOrdering = params.stayDown && allRings.size() > 1 &&
                (hasMultipleIslands || (!isAdaptive && (pocketCutPosCount >= 2 || multiLobeLevels >= 2)));
            const double maxOffsetStep = (needsBranchOrdering && !isAdaptive)
                ? std::max(effectiveStepover * 2.5, toolRadius * 2.0)
                : std::max(effectiveStepover * 2.0, toolRadius * 1.5);
            const bool useRamping = (params.addRamping || params.ramp.enabled);

            // Sort rings continuously branch-by-branch (exhausting each lobe/island region before jumping to another)
            if (needsBranchOrdering) {
                auto closestPointOnPolygon = [](const PathD& poly, const PointD& query, size_t& outEdgeIdx, double& outT, PointD& outPt) -> double {
                    double minDist = std::numeric_limits<double>::max();
                    outEdgeIdx = 0;
                    outT = 0.0;
                    outPt = poly[0];
                    const size_t n = poly.size();
                    for (size_t e = 0; e < n; ++e) {
                        const PointD& pA = poly[e];
                        const PointD& pB = poly[(e + 1) % n];
                        const double vx = pB.x - pA.x;
                        const double vy = pB.y - pA.y;
                        const double lenSq = vx * vx + vy * vy;
                        double t = 0.0;
                        if (lenSq > 1e-12) {
                            t = std::clamp(((query.x - pA.x) * vx + (query.y - pA.y) * vy) / lenSq, 0.0, 1.0);
                        }
                        const PointD proj(pA.x + t * vx, pA.y + t * vy);
                        const double d = std::hypot(proj.x - query.x, proj.y - query.y);
                        if (d < minDist) {
                            minDist = d;
                            outEdgeIdx = e;
                            outT = t;
                            outPt = proj;
                        }
                    }
                    return minDist;
                };

                auto rotatePathToEntry = [](PathD& poly, size_t edgeIdx, double t, const PointD& entryPt) {
                    const size_t n = poly.size();
                    if (n < 2) return;
                    if (t <= 0.02) {
                        if (edgeIdx > 0) std::rotate(poly.begin(), poly.begin() + edgeIdx, poly.end());
                    } else if (t >= 0.98) {
                        const size_t nextIdx = (edgeIdx + 1) % n;
                        if (nextIdx > 0) std::rotate(poly.begin(), poly.begin() + nextIdx, poly.end());
                    } else {
                        poly.insert(poly.begin() + static_cast<ptrdiff_t>(edgeIdx + 1), entryPt);
                        std::rotate(poly.begin(), poly.begin() + static_cast<ptrdiff_t>(edgeIdx + 1), poly.end());
                    }
                };

                std::vector<OffsetRing> orderedRings;
                orderedRings.reserve(allRings.size());
                std::vector<OffsetRing> remaining = std::move(allRings);

                orderedRings.push_back(std::move(remaining.front()));
                remaining.erase(remaining.begin());
                PointD curPt = orderedRings.back().path[0];
                size_t curLevel = orderedRings.back().passLevel;

                while (!remaining.empty()) {
                    int bestIdx = -1;
                    size_t bestEdge = 0;
                    double bestT = 0.0;
                    PointD bestEntryPt(0.0, 0.0);
                    double bestScore = std::numeric_limits<double>::max();

                    auto searchReachable = [&](bool preferAdjacentLevel) {
                        for (size_t i = 0; i < remaining.size(); ++i) {
                            const size_t levelDiff = (remaining[i].passLevel >= curLevel)
                                ? (remaining[i].passLevel - curLevel)
                                : (curLevel - remaining[i].passLevel);
                            if (preferAdjacentLevel && levelDiff > 1) continue;

                            size_t edgeIdx = 0;
                            double t = 0.0;
                            PointD proj(0.0, 0.0);
                            const double d = closestPointOnPolygon(remaining[i].path, curPt, edgeIdx, t, proj);
                            if (d <= maxOffsetStep && d < bestScore) {
                                if (canTransition(curPt, proj, maxOffsetStep)) {
                                    bestScore = d;
                                    bestIdx = static_cast<int>(i);
                                    bestEdge = edgeIdx;
                                    bestT = t;
                                    bestEntryPt = proj;
                                }
                            }
                        }
                    };

                    // 1. Prefer staying in the same adjacent radial level of the current branch
                    searchReachable(true);
                    // 2. Otherwise check any floor-reachable ring in the current connected region
                    if (bestIdx == -1) {
                        searchReachable(false);
                    }
                    // 3. Current lobe/region exhausted: jump to the start level (innermost/outermost) of the nearest remaining lobe
                    if (bestIdx == -1) {
                        size_t minRemLevel = std::numeric_limits<size_t>::max();
                        for (const auto& r : remaining) {
                            minRemLevel = std::min(minRemLevel, r.passLevel);
                        }
                        for (size_t i = 0; i < remaining.size(); ++i) {
                            if (remaining[i].passLevel != minRemLevel) continue;
                            size_t edgeIdx = 0;
                            double t = 0.0;
                            PointD proj(0.0, 0.0);
                            const double d = closestPointOnPolygon(remaining[i].path, curPt, edgeIdx, t, proj);
                            if (d < bestScore) {
                                bestScore = d;
                                bestIdx = static_cast<int>(i);
                                bestEdge = edgeIdx;
                                bestT = t;
                                bestEntryPt = proj;
                            }
                        }
                    }

                    if (bestIdx >= 0 && bestIdx < static_cast<int>(remaining.size())) {
                        OffsetRing chosen = std::move(remaining[bestIdx]);
                        remaining.erase(remaining.begin() + bestIdx);
                        rotatePathToEntry(chosen.path, bestEdge, bestT, bestEntryPt);
                        curPt = chosen.path[0];
                        curLevel = chosen.passLevel;
                        orderedRings.push_back(std::move(chosen));
                    } else {
                        break;
                    }
                }
                allRings = std::move(orderedRings);
            }

            for (int pass = 1; pass <= numPasses; ++pass) {
                const double prevZ = (pass == 1) ? params.startDepth : (params.startDepth - (pass - 1) * stepdown);
                const double currentZ = params.startDepth - std::min(totalDepth, pass * stepdown);

                PointD prevEnd(0.0, 0.0);

                for (size_t rIdx = 0; rIdx < allRings.size(); ++rIdx) {
                    auto& ring = allRings[rIdx];
                    auto& path = ring.path;
                    if (path.size() < 2) continue;

                    const double ringFeedRate = (ring.isBoundaryPass && params.profilePassCustomFeed && params.profilePassFeedRate > 0.0)
                        ? params.profilePassFeedRate
                        : params.feedRate;

                    if (rIdx == 0) {
                        if (useRamping) {
                            prevEnd = appendRampEntryAlongPath(path, prevZ, currentZ);
                        } else if (isAdaptive) {
                            PointD ringCenter(0.0, 0.0);
                            for (const auto& pt : path) {
                                ringCenter.x += pt.x;
                                ringCenter.y += pt.y;
                            }
                            if (!path.empty()) {
                                ringCenter.x /= static_cast<double>(path.size());
                                ringCenter.y /= static_cast<double>(path.size());
                            }
                            appendHelicalEntry(path[0], prevZ, currentZ, &ringCenter, &path);
                            for (size_t i = 1; i < path.size(); ++i) {
                                postp::ToolpathPoint pCut;
                                pCut.motion = postp::MotionType::LinearFeed;
                                pCut.x = path[i].x;
                                pCut.y = path[i].y;
                                pCut.z = currentZ;
                                pCut.feedRate = ringFeedRate;
                                pts.push_back(pCut);
                            }
                            postp::ToolpathPoint pClose;
                            pClose.motion = postp::MotionType::LinearFeed;
                            pClose.x = path[0].x;
                            pClose.y = path[0].y;
                            pClose.z = currentZ;
                            pClose.feedRate = ringFeedRate;
                            pts.push_back(pClose);
                            prevEnd = path[0];
                        } else {
                            appendPlunge(path[0], currentZ);
                            for (size_t i = 1; i < path.size(); ++i) {
                                postp::ToolpathPoint pCut;
                                pCut.motion = postp::MotionType::LinearFeed;
                                pCut.x = path[i].x;
                                pCut.y = path[i].y;
                                pCut.z = currentZ;
                                pCut.feedRate = ringFeedRate;
                                pts.push_back(pCut);
                            }
                            postp::ToolpathPoint pClose;
                            pClose.motion = postp::MotionType::LinearFeed;
                            pClose.x = path[0].x;
                            pClose.y = path[0].y;
                            pClose.z = currentZ;
                            pClose.feedRate = ringFeedRate;
                            pts.push_back(pClose);
                            prevEnd = path[0];
                        }
                    } else {
                        // Align next ring's start vertex to be closest to prevEnd
                        size_t bestIdx = 0;
                        double minD2 = std::numeric_limits<double>::max();
                        for (size_t i = 0; i < path.size(); ++i) {
                            const double d2 = std::hypot(path[i].x - prevEnd.x, path[i].y - prevEnd.y);
                            if (d2 < minD2) {
                                minD2 = d2;
                                bestIdx = i;
                            }
                        }
                        if (bestIdx > 0) {
                            std::rotate(path.begin(), path.begin() + bestIdx, path.end());
                        }

                        const PointD& nextStart = path[0];
                        if (appendTransition(prevEnd, nextStart, currentZ, maxOffsetStep, fastFloorFeed)) {
                            for (size_t i = 1; i < path.size(); ++i) {
                                postp::ToolpathPoint pCut;
                                pCut.motion = postp::MotionType::LinearFeed;
                                pCut.x = path[i].x;
                                pCut.y = path[i].y;
                                pCut.z = currentZ;
                                pCut.feedRate = ringFeedRate;
                                pts.push_back(pCut);
                            }
                            postp::ToolpathPoint pClose;
                            pClose.motion = postp::MotionType::LinearFeed;
                            pClose.x = path[0].x;
                            pClose.y = path[0].y;
                            pClose.z = currentZ;
                            pClose.feedRate = ringFeedRate;
                            pts.push_back(pClose);
                            prevEnd = path[0];
                        } else {
                            appendRetract(prevEnd);
                            if (useRamping) {
                                prevEnd = appendRampEntryAlongPath(path, prevZ, currentZ);
                            } else if (isAdaptive && hasMultipleIslands) {
                                PointD ringCenter(0.0, 0.0);
                                for (const auto& pt : path) {
                                    ringCenter.x += pt.x;
                                    ringCenter.y += pt.y;
                                }
                                if (!path.empty()) {
                                    ringCenter.x /= static_cast<double>(path.size());
                                    ringCenter.y /= static_cast<double>(path.size());
                                }
                                appendHelicalEntry(path[0], prevZ, currentZ, &ringCenter, &path);
                                for (size_t i = 1; i < path.size(); ++i) {
                                    postp::ToolpathPoint pCut;
                                    pCut.motion = postp::MotionType::LinearFeed;
                                    pCut.x = path[i].x;
                                    pCut.y = path[i].y;
                                    pCut.z = currentZ;
                                    pCut.feedRate = ringFeedRate;
                                    pts.push_back(pCut);
                                }
                                postp::ToolpathPoint pClose;
                                pClose.motion = postp::MotionType::LinearFeed;
                                pClose.x = path[0].x;
                                pClose.y = path[0].y;
                                pClose.z = currentZ;
                                pClose.feedRate = ringFeedRate;
                                pts.push_back(pClose);
                                prevEnd = path[0];
                            } else {
                                appendPlunge(nextStart, currentZ);
                                for (size_t i = 1; i < path.size(); ++i) {
                                    postp::ToolpathPoint pCut;
                                    pCut.motion = postp::MotionType::LinearFeed;
                                    pCut.x = path[i].x;
                                    pCut.y = path[i].y;
                                    pCut.z = currentZ;
                                    pCut.feedRate = ringFeedRate;
                                    pts.push_back(pCut);
                                }
                                postp::ToolpathPoint pClose;
                                pClose.motion = postp::MotionType::LinearFeed;
                                pClose.x = path[0].x;
                                pClose.y = path[0].y;
                                pClose.z = currentZ;
                                pClose.feedRate = ringFeedRate;
                                pts.push_back(pClose);
                                prevEnd = path[0];
                            }
                        }
                    }

                    if (rIdx + 1 == allRings.size()) {
                        appendRetract(path[0]);
                    }
                }

                // Profile cleanup pass along walls and islands if enabled
                    if (params.profilePass && (isAdaptive || params.startPoint == PocketStartPoint::Outside)) {
                        const double profileFeed = (params.profilePassCustomFeed && params.profilePassFeedRate > 0.0)
                            ? params.profilePassFeedRate
                            : params.feedRate;
                        for (auto path : pocketCutArea) {
                            if (path.size() < 3) continue;
                            if (params.direction == PocketDirection::Conventional) {
                                std::reverse(path.begin(), path.end());
                            }

                            if (useRamping || (isAdaptive && hasMultipleIslands)) {
                                appendRampEntryAlongPath(path, prevZ, currentZ);
                                appendRetract(path[0]);
                            } else {
                                appendPlunge(path[0], currentZ);

                                for (size_t i = 1; i < path.size(); ++i) {
                                    postp::ToolpathPoint pCut;
                                    pCut.motion = postp::MotionType::LinearFeed;
                                    pCut.x = path[i].x;
                                    pCut.y = path[i].y;
                                    pCut.z = currentZ;
                                    pCut.feedRate = profileFeed;
                                    pts.push_back(pCut);
                                }

                                postp::ToolpathPoint pClose;
                                pClose.motion = postp::MotionType::LinearFeed;
                                pClose.x = path[0].x;
                                pClose.y = path[0].y;
                                pClose.z = currentZ;
                                pClose.feedRate = profileFeed;
                                pts.push_back(pClose);

                                appendRetract(path[0]);
                            }
                        }
                    }
                }
            } else if (params.strategy == PocketStrategy::Raster) {
            // -------------------------------------------------------------
            // STRATEGY: RASTER (PARALLEL SCANLINES)
            // -------------------------------------------------------------
            const double radAngle = params.rasterAngle * (std::numbers::pi / 180.0);
            const double cosA = std::cos(radAngle);
            const double sinA = std::sin(radAngle);

            PathsD rotatedArea;
            rotatedArea.reserve(pocketCutArea.size());
            for (const auto& path : pocketCutArea) {
                PathD rPath;
                rPath.reserve(path.size());
                for (const auto& pt : path) {
                    rPath.push_back(PointD(pt.x * cosA + pt.y * sinA, -pt.x * sinA + pt.y * cosA));
                }
                rotatedArea.push_back(rPath);
            }

            const RectD bounds = Clipper2Lib::GetBounds(rotatedArea);
            const double yMin = bounds.top;
            const double yMax = bounds.bottom;
            const double xStart = bounds.left - 10.0;
            const double xEnd = bounds.right + 10.0;

            PathsD scanlines;
            for (double y = yMin + stepover * 0.5; y <= yMax; y += stepover) {
                PathD line;
                line.push_back(PointD(xStart, y));
                line.push_back(PointD(xEnd, y));
                scanlines.push_back(line);
            }

            ClipperD clipper;
            clipper.AddOpenSubject(scanlines);
            clipper.AddClip(rotatedArea);
            PathsD openSegments, closedDummy;
            clipper.Execute(ClipType::Intersection, FillRule::NonZero, closedDummy, openSegments);

            // Sort segments primarily by Y, then by X
            std::sort(openSegments.begin(), openSegments.end(), [](const PathD& a, const PathD& b) {
                if (a.empty() || b.empty()) return false;
                double ya = (a.front().y + a.back().y) * 0.5;
                double yb = (b.front().y + b.back().y) * 0.5;
                if (std::abs(ya - yb) > 1e-3) return ya < yb;
                return std::min(a.front().x, a.back().x) < std::min(b.front().x, b.back().x);
            });

            // Rotate segments back by +alpha
            std::vector<PathD> rawWorldSegments;
            rawWorldSegments.reserve(openSegments.size());
            for (const auto& seg : openSegments) {
                if (seg.size() < 2) continue;
                PathD wSeg;
                wSeg.reserve(seg.size());
                for (const auto& pt : seg) {
                    wSeg.push_back(PointD(pt.x * cosA - pt.y * sinA, pt.x * sinA + pt.y * cosA));
                }
                rawWorldSegments.push_back(wSeg);
            }

            // Greedy stay-down chaining: chain adjacent segments on the floor to clear entire continuous regions (sub-pockets around islands)
            std::vector<PathD> worldSegments;
            if (!rawWorldSegments.empty()) {
                std::vector<PathD> remaining = rawWorldSegments;
                worldSegments.push_back(remaining.front());
                PointD curEnd = remaining.front().back();
                remaining.erase(remaining.begin());

                const double maxLinkDist = stepover * 2.2;

                while (!remaining.empty()) {
                    int bestIdx = -1;
                    bool bestReverse = false;
                    double bestDist = std::numeric_limits<double>::max();

                    // 1. Try to find a neighbor that can be linked directly on the floor (Stay-Down)
                    if (params.stayDown) {
                        for (size_t i = 0; i < remaining.size(); ++i) {
                            const auto& candidate = remaining[i];
                            if (candidate.size() < 2) continue;

                            // Option A: candidate as-is (curEnd -> candidate.front())
                            const double dFront = std::hypot(candidate.front().x - curEnd.x, candidate.front().y - curEnd.y);
                            if (dFront <= maxLinkDist && dFront < bestDist) {
                                if (canTransition(curEnd, candidate.front(), maxLinkDist)) {
                                    bestDist = dFront;
                                    bestIdx = static_cast<int>(i);
                                    bestReverse = false;
                                }
                            }

                            // Option B: candidate reversed (curEnd -> candidate.back())
                            const double dBack = std::hypot(candidate.back().x - curEnd.x, candidate.back().y - curEnd.y);
                            if (dBack <= maxLinkDist && dBack < bestDist) {
                                if (canTransition(curEnd, candidate.back(), maxLinkDist)) {
                                    bestDist = dBack;
                                    bestIdx = static_cast<int>(i);
                                    bestReverse = true;
                                }
                            }
                        }
                    }

                    // 2. If no direct floor connection is possible (island boundary or band ended),
                    // pick the nearest remaining segment (will retract to Safe Z)
                    if (bestIdx == -1) {
                        for (size_t i = 0; i < remaining.size(); ++i) {
                            const auto& candidate = remaining[i];
                            if (candidate.size() < 2) continue;

                            const double dFront = std::hypot(candidate.front().x - curEnd.x, candidate.front().y - curEnd.y);
                            if (dFront < bestDist) {
                                bestDist = dFront;
                                bestIdx = static_cast<int>(i);
                                bestReverse = false;
                            }
                            const double dBack = std::hypot(candidate.back().x - curEnd.x, candidate.back().y - curEnd.y);
                            if (dBack < bestDist) {
                                bestDist = dBack;
                                bestIdx = static_cast<int>(i);
                                bestReverse = true;
                            }
                        }
                    }

                    if (bestIdx >= 0 && bestIdx < static_cast<int>(remaining.size())) {
                        PathD nextSeg = remaining[bestIdx];
                        if (bestReverse) {
                            std::reverse(nextSeg.begin(), nextSeg.end());
                        }
                        curEnd = nextSeg.back();
                        worldSegments.push_back(nextSeg);
                        remaining.erase(remaining.begin() + bestIdx);
                    } else {
                        break;
                    }
                }
            }

            for (int pass = 1; pass <= numPasses; ++pass) {
                const double prevZ = (pass == 1) ? params.startDepth : (params.startDepth - (pass - 1) * stepdown);
                const double currentZ = params.startDepth - std::min(totalDepth, pass * stepdown);
                const bool useRamping = (params.addRamping || params.ramp.enabled);

                for (size_t sIdx = 0; sIdx < worldSegments.size(); ++sIdx) {
                    const auto& seg = worldSegments[sIdx];
                    if (seg.size() < 2) continue;

                    bool didRamp = false;
                    if (sIdx == 0) {
                        if (useRamping) {
                            appendRampAlongLinearSegment(seg, prevZ, currentZ);
                            didRamp = true;
                        } else {
                            appendPlunge(seg.front(), currentZ);
                        }
                    } else {
                        const PointD& prevEnd = worldSegments[sIdx - 1].back();
                        const PointD& nextStart = seg.front();
                        const double maxRasterStep = stepover * 2.2;
                        if (!appendTransition(prevEnd, nextStart, currentZ, maxRasterStep)) {
                            appendRetract(prevEnd);
                            if (useRamping) {
                                appendRampAlongLinearSegment(seg, prevZ, currentZ);
                                didRamp = true;
                            } else {
                                appendPlunge(nextStart, currentZ);
                            }
                        }
                    }

                    if (!didRamp) {
                        for (size_t i = 1; i < seg.size(); ++i) {
                            postp::ToolpathPoint pCut;
                            pCut.motion = postp::MotionType::LinearFeed;
                            pCut.x = seg[i].x;
                            pCut.y = seg[i].y;
                            pCut.z = currentZ;
                            pCut.feedRate = params.feedRate;
                            pts.push_back(pCut);
                        }
                    }

                    if (sIdx + 1 == worldSegments.size()) {
                        appendRetract(seg.back());
                    }
                }

                // Profile cleanup pass along walls and islands
                if (params.profilePass) {
                    const double profileFeed = (params.profilePassCustomFeed && params.profilePassFeedRate > 0.0)
                        ? params.profilePassFeedRate
                        : params.feedRate;
                    // In Climb milling:
                    //   - Outer cavity boundaries: Counter-Clockwise (CCW, IsPositive == true)
                    //   - Islands / inner holes: Clockwise (CW, IsPositive == false)
                    // In Conventional milling: reverse all loops
                    for (auto path : pocketCutArea) {
                        if (path.size() < 3) continue;
                        if (params.direction == PocketDirection::Conventional) {
                            std::reverse(path.begin(), path.end());
                        }

                        if (useRamping) {
                            appendRampEntryAlongPath(path, prevZ, currentZ);
                            appendRetract(path.front());
                        } else {
                            // Build raw loop points
                            std::vector<postp::ToolpathPoint> loopPts;
                            loopPts.reserve(path.size() + 1);
                            for (size_t i = 0; i < path.size(); ++i) {
                                postp::ToolpathPoint pCut;
                                pCut.motion = postp::MotionType::LinearFeed;
                                pCut.x = path[i].x;
                                pCut.y = path[i].y;
                                pCut.z = currentZ;
                                pCut.feedRate = profileFeed;
                                loopPts.push_back(pCut);
                            }
                            // Close the loop
                            loopPts.push_back(loopPts.front());

                            // Fit arcs on profile pass: curves/circles -> G2/G3, straight walls (squares) -> G1
                            ToolpathArcFitter arcFitter;
                            auto fittedLoop = arcFitter.fitCuttingSequence(loopPts, 0.02);
                            if (fittedLoop.empty()) continue;

                            appendPlunge(PointD(fittedLoop[0].x, fittedLoop[0].y), currentZ);

                            for (size_t i = 1; i < fittedLoop.size(); ++i) {
                                pts.push_back(fittedLoop[i]);
                            }

                            appendRetract(PointD(fittedLoop.back().x, fittedLoop.back().y));
                        }
                    }
                }
            }
        }
    }


    // Strategy-specific arc fitting:
    // 1. Offset & Adaptive Offset strategies: filter cutting passes through universal Arc Fitter for smooth fillets, corners and circles
    if (params.strategy == PocketStrategy::Offset || params.strategy == PocketStrategy::AdaptiveOffset) {
        ToolpathArcFitter arcFitter;
        return arcFitter.fitToolpath(pts, 0.02);
    }

    // 2. Raster: retain exact linear scanlines
    return pts;
}

// ---------------------------------------------------------------------------
// 3. 3D V-Carve Toolpath (Canonical CAD/CAM Rolling-Ball Sharpening Loops)
// ---------------------------------------------------------------------------



std::vector<postp::ToolpathPoint> CamEngine::generateVCarveToolpath(
    const std::vector<core::Polyline>& vectors,
    const db::ToolDefinition& tool,
    const VCarveParams& params
) {
    std::vector<postp::ToolpathPoint> pts;
    if (vectors.empty()) return pts;

    const double toolAngle = (tool.vAngle > 0.0 && tool.vAngle < 180.0) ? tool.vAngle : 90.0;
    const double alphaRad = (toolAngle * 0.5) * (std::numbers::pi / 180.0);
    const double tanAlpha = std::tan(alphaRad);
    if (tanAlpha < 1e-4) return pts;

    // Precompute sharp CAD corners from original vector geometry (filtering out smooth C1 Bezier spline nodes)
    std::vector<PointD> sharpCadCorners;
    for (const auto& poly : vectors) {
        size_t ptCount = poly.pointCount();
        if (ptCount < 3) continue;
        if (ptCount >= 2 && poly.pointAt(0).distanceToSq(poly.pointAt(ptCount - 1)) < 1e-8) {
            ptCount--; // Deduplicate coincident closing node
        }
        if (ptCount < 3) continue;

        for (size_t n = 0; n < ptCount; ++n) {
            const auto& node = poly.nodeAt(n);
            const size_t prevIdx = (n + ptCount - 1) % ptCount;
            const size_t nextIdx = (n + 1) % ptCount;
            const auto& nPrev = poly.nodeAt(prevIdx);
            const auto& nNext = poly.nodeAt(nextIdx);

            double tinX = node.hasHandleIn ? (node.point.x - node.handleIn.x) : (node.point.x - nPrev.point.x);
            double tinY = node.hasHandleIn ? (node.point.y - node.handleIn.y) : (node.point.y - nPrev.point.y);
            double toutX = node.hasHandleOut ? (node.handleOut.x - node.point.x) : (nNext.point.x - node.point.x);
            double toutY = node.hasHandleOut ? (node.handleOut.y - node.point.y) : (nNext.point.y - node.point.y);

            const double lenIn = std::hypot(tinX, tinY);
            const double lenOut = std::hypot(toutX, toutY);
            if (lenIn < 1e-6 || lenOut < 1e-6) continue;

            tinX /= lenIn; tinY /= lenIn;
            toutX /= lenOut; toutY /= lenOut;

            if (node.hasHandleIn && node.hasHandleOut) {
                const double dotTangents = tinX * toutX + tinY * toutY;
                if (dotTangents > 0.985) {
                    continue; // Smooth C1 spline node - NOT a sharp CAD corner!
                }
            }

            sharpCadCorners.push_back(PointD(node.point.x, node.point.y));
        }
    }

    // Cluster and deduplicate sharp CAD corners within 0.15mm of each other
    // to prevent double-spikes / bifurcated ridges on tessellated micro-edges.
    std::vector<PointD> clusteredCorners;
    for (const auto& sc : sharpCadCorners) {
        bool merged = false;
        for (auto& cc : clusteredCorners) {
            if (std::hypot(sc.x - cc.x, sc.y - cc.y) < 0.15) {
                cc.x = 0.5 * (cc.x + sc.x);
                cc.y = 0.5 * (cc.y + sc.y);
                merged = true;
                break;
            }
        }
        if (!merged) {
            clusteredCorners.push_back(sc);
        }
    }
    sharpCadCorners = std::move(clusteredCorners);

    // 0. Build topological composite shapes (handling holes/islands such as inside letters A, D, O, B)
    auto shapes = buildVCarveShapes(vectors, toolAngle, params.tolerance > 0.0 ? params.tolerance : 0.01);
    if (shapes.empty()) return pts;

    // Sequence the composite shapes by their outer boundary polyline
    std::vector<core::Polyline> boundaries;
    boundaries.reserve(shapes.size());
    for (const auto& sh : shapes) {
        boundaries.push_back(sh.boundaryPoly);
    }
    const auto sequencedBoundaries = sequenceContours(boundaries, params.sequence);

    std::vector<VCarveShape> orderedShapes;
    orderedShapes.reserve(shapes.size());
    std::vector<bool> used(shapes.size(), false);
    for (const auto& sPoly : sequencedBoundaries) {
        for (size_t i = 0; i < shapes.size(); ++i) {
            if (!used[i] && shapes[i].boundaryPoly.boundingBox().center().distanceToSq(sPoly.boundingBox().center()) < 1e-4) {
                used[i] = true;
                orderedShapes.push_back(std::move(shapes[i]));
                break;
            }
        }
    }
    for (size_t i = 0; i < shapes.size(); ++i) {
        if (!used[i]) orderedShapes.push_back(std::move(shapes[i]));
    }

    const double toolDiameter = (tool.diameter > 0.0) ? tool.diameter : 12.7;
    const double toolStepover = (params.stepover > 0.0) ? params.stepover : ((tool.stepover > 0.0) ? tool.stepover : (toolDiameter * 0.4));
    const double toolStepdown = (params.stepdown > 0.0) ? params.stepdown : ((tool.stepdown > 0.0) ? tool.stepdown : 3.0);

    const double feedRate = (params.feedRate > 0.0) ? params.feedRate : 1800.0;
    const double plungeRate = (params.plungeRate > 0.0) ? params.plungeRate : 600.0;
    const double safeZ = params.safeZ;
    const double zStart = params.startDepth;
    const bool limitMaxDepth = params.limitMaxDepth;
    const double userMaxDepth = std::abs(params.maxDepth);

    auto appendRapid = [&](double x, double y, double z) {
        postp::ToolpathPoint p;
        p.motion = postp::MotionType::Rapid;
        p.x = x;
        p.y = y;
        p.z = z;
        pts.push_back(p);
    };

    auto appendCut = [&](double x, double y, double z, double feed) {
        postp::ToolpathPoint p;
        p.motion = postp::MotionType::LinearFeed;
        p.x = x;
        p.y = y;
        p.z = z;
        p.feedRate = feed;
        pts.push_back(p);
    };

    for (size_t sIdx = 0; sIdx < orderedShapes.size(); ++sIdx) {
        auto& shape = orderedShapes[sIdx];
        if (shape.paths.empty() || shape.maxWidth <= 1e-4 || shape.maxDepth <= 1e-4) continue;

        // Pre-sanitize shape.paths: collapse degenerate micro-segments (< 0.005 mm) to avoid zero-length divisions
        for (auto& p : shape.paths) {
            if (p.size() < 4) continue;
            PathD clean;
            for (const auto& pt : p) {
                if (clean.empty() || std::hypot(pt.x - clean.back().x, pt.y - clean.back().y) >= 0.005) {
                    clean.push_back(pt);
                }
            }
            if (clean.size() >= 3 && std::hypot(clean.front().x - clean.back().x, clean.front().y - clean.back().y) < 0.005) {
                clean.pop_back();
            }
            if (clean.size() >= 3) {
                p = std::move(clean);
            }
        }

        const double maxToolCutDepth = (toolDiameter * 0.5) / tanAlpha;
        const double targetCutDepth = limitMaxDepth ? std::min(shape.maxDepth, userMaxDepth) : std::min(shape.maxDepth, maxToolCutDepth);
        if (targetCutDepth <= 1e-4) continue;

        bool inShape = false;

        const double microLiftZ = zStart + 0.5;

        auto beginPass = [&](double targetX, double targetY, double targetZ) {
            if (!inShape) {
                appendRapid(targetX, targetY, safeZ);
                appendCut(targetX, targetY, targetZ, plungeRate);
                inShape = true;
            } else {
                if (!pts.empty() && std::hypot(targetX - pts.back().x, targetY - pts.back().y) < 0.02 && std::abs(targetZ - pts.back().z) < 0.02) {
                    // Seamless continuation from previous move
                    return;
                }
                if (!pts.empty() && pts.back().z < microLiftZ) {
                    appendRapid(pts.back().x, pts.back().y, microLiftZ);
                }
                appendRapid(targetX, targetY, microLiftZ);
                appendCut(targetX, targetY, targetZ, plungeRate);
            }
        };

        auto endPass = [&]() {
            if (!pts.empty() && pts.back().z < microLiftZ) {
                appendRapid(pts.back().x, pts.back().y, microLiftZ);
            }
        };

        auto computePocketFreeSpace = [&](const PathsD& shapePaths, double inset) -> PathsD {
            if (shapePaths.empty()) return {};
            PathD outer = shapePaths[0];
            if (!Clipper2Lib::IsPositive(outer)) std::reverse(outer.begin(), outer.end());
            PathsD outerDeflated = Clipper2Lib::InflatePaths(PathsD{outer}, -inset, JoinType::Miter, EndType::Polygon, 3.0, 4, 0.005);
            if (outerDeflated.empty()) return {};

            if (shapePaths.size() > 1) {
                PathsD holes;
                for (size_t h = 1; h < shapePaths.size(); ++h) {
                    PathD hole = shapePaths[h];
                    if (!Clipper2Lib::IsPositive(hole)) std::reverse(hole.begin(), hole.end());
                    holes.push_back(std::move(hole));
                }
                PathsD holesExpanded = Clipper2Lib::InflatePaths(holes, +inset, JoinType::Round, EndType::Polygon, 2.0, 4, 0.005);
                return Clipper2Lib::Difference(outerDeflated, holesExpanded, FillRule::NonZero, 4);
            }
            return outerDeflated;
        };

        // -------------------------------------------------------------
        // 1. Multi-pass Roughing (if targetCutDepth > toolStepdown)
        // -------------------------------------------------------------
        if (targetCutDepth > toolStepdown) {
            const int roughSteps = static_cast<int>(std::floor((targetCutDepth - 1e-4) / toolStepdown));
            for (int r = 1; r <= roughSteps; ++r) {
                const double rDepth = r * toolStepdown;
                const double rInset = rDepth * tanAlpha;
                double clearInset = rInset;
                while (true) {
                    PathsD clearPaths = computePocketFreeSpace(shape.paths, clearInset);
                    if (clearPaths.empty()) break;
                    for (const auto& cPath : clearPaths) {
                        if (cPath.size() < 3) continue;
                        beginPass(cPath[0].x, cPath[0].y, zStart - rDepth);
                        for (size_t i = 1; i < cPath.size(); ++i) {
                            appendCut(cPath[i].x, cPath[i].y, zStart - rDepth, feedRate);
                        }
                        appendCut(cPath[0].x, cPath[0].y, zStart - rDepth, feedRate);
                        endPass();
                    }
                    clearInset += toolStepover;
                }
            }
        }

        // -------------------------------------------------------------
        // 2. Flat Bottom Floor Pocketing (if flat bottom floor exists)
        // -------------------------------------------------------------
        PathsD flatFloor;
        const double flatFloorZ = zStart - targetCutDepth;
        if (targetCutDepth < shape.maxDepth - 1e-4) {
            const double flatFloorInset = targetCutDepth * tanAlpha;
            flatFloor = computePocketFreeSpace(shape.paths, flatFloorInset);

            if (!flatFloor.empty()) {
                // Group flat floor passes into independent topological cavities so that
                // each pocket is cleared completely from inside-out before moving to the next.
                PolyTreeD polyTree;
                ClipperD clipper;
                clipper.AddSubject(flatFloor);
                clipper.Execute(ClipType::Union, FillRule::NonZero, polyTree);

                for (const auto& cavityNode : polyTree) {
                    if (cavityNode->Polygon().size() < 3) continue;

                    PathsD cavityPaths;
                    cavityPaths.push_back(cavityNode->Polygon());
                    for (const auto& holeNode : *cavityNode) {
                        if (holeNode->Polygon().size() >= 3) {
                            cavityPaths.push_back(holeNode->Polygon());
                        }
                    }

                    // Generate concentric clearing rings for this specific cavity
                    std::vector<PathsD> cavityRings;
                    double ringInset = toolStepover;
                    while (true) {
                        PathD outer = cavityPaths[0];
                        if (!Clipper2Lib::IsPositive(outer)) std::reverse(outer.begin(), outer.end());
                        PathsD outerDeflated = Clipper2Lib::InflatePaths(PathsD{outer}, -ringInset, JoinType::Miter, EndType::Polygon, 3.0, 4, 0.005);
                        if (outerDeflated.empty()) break;

                        PathsD innerPaths;
                        if (cavityPaths.size() > 1) {
                            PathsD holes;
                            for (size_t h = 1; h < cavityPaths.size(); ++h) {
                                PathD hole = cavityPaths[h];
                                if (!Clipper2Lib::IsPositive(hole)) std::reverse(hole.begin(), hole.end());
                                holes.push_back(std::move(hole));
                            }
                            PathsD holesExpanded = Clipper2Lib::InflatePaths(holes, +ringInset, JoinType::Round, EndType::Polygon, 2.0, 4, 0.005);
                            innerPaths = Clipper2Lib::Difference(outerDeflated, holesExpanded, FillRule::NonZero, 4);
                        } else {
                            innerPaths = std::move(outerDeflated);
                        }

                        if (innerPaths.empty()) break;
                        cavityRings.push_back(std::move(innerPaths));
                        ringInset += toolStepover;
                    }

                    // Machine from innermost rings outwards to pocket boundary
                    for (auto it = cavityRings.rbegin(); it != cavityRings.rend(); ++it) {
                        for (const auto& cPath : *it) {
                            if (cPath.size() < 3) continue;
                            beginPass(cPath[0].x, cPath[0].y, flatFloorZ);
                            for (size_t i = 1; i < cPath.size(); ++i) {
                                appendCut(cPath[i].x, cPath[i].y, flatFloorZ, feedRate);
                            }
                            appendCut(cPath[0].x, cPath[0].y, flatFloorZ, feedRate);
                            endPass();
                        }
                    }

                    // Outermost flat floor boundary pass for this cavity
                    if (params.profilePass) {
                        beginPass(cavityPaths[0][0].x, cavityPaths[0][0].y, flatFloorZ);
                        for (size_t i = 1; i < cavityPaths[0].size(); ++i) {
                            appendCut(cavityPaths[0][i].x, cavityPaths[0][i].y, flatFloorZ, feedRate);
                        }
                        appendCut(cavityPaths[0][0].x, cavityPaths[0][0].y, flatFloorZ, feedRate);
                        endPass();

                        for (size_t h = 1; h < cavityPaths.size(); ++h) {
                            const auto& hPath = cavityPaths[h];
                            if (hPath.size() < 3) continue;
                            beginPass(hPath[0].x, hPath[0].y, flatFloorZ);
                            for (size_t i = 1; i < hPath.size(); ++i) {
                                appendCut(hPath[i].x, hPath[i].y, flatFloorZ, feedRate);
                            }
                            appendCut(hPath[0].x, hPath[0].y, flatFloorZ, feedRate);
                            endPass();
                        }
                    }
                }
            }
        }

        // -------------------------------------------------------------
        // 3. 3D Contour Sharpening Loops (Canonical CAD/CAM Sharpening)
        // Traces each contour's chamfer perimeter in continuous 3D loops,
        // eliminating cusps and sharpening all corner vertices up to Z=0.
        // -------------------------------------------------------------
        struct PrecomputedSegment {
            PointD p1;
            PointD p2;
            double dx;
            double dy;
            double lenSq;
            double minX;
            double maxX;
            double minY;
            double maxY;
            size_t pathIdx;
            size_t segIdx;
        };

        std::vector<PrecomputedSegment> allSegments;
        for (size_t p = 0; p < shape.paths.size(); ++p) {
            const auto& path = shape.paths[p];
            const size_t sz = path.size();
            if (sz < 3) continue;
            for (size_t i = 0; i < sz; ++i) {
                const auto& p1 = path[i];
                const auto& p2 = path[(i + 1) % sz];
                const double dx = p2.x - p1.x;
                const double dy = p2.y - p1.y;
                const double lenSq = dx * dx + dy * dy;
                allSegments.push_back({
                    p1, p2, dx, dy, lenSq,
                    std::min(p1.x, p2.x), std::max(p1.x, p2.x),
                    std::min(p1.y, p2.y), std::max(p1.y, p2.y),
                    p, i
                });
            }
        }

        auto fastDistanceToObstacles = [&](double px, double py, size_t curPath, size_t segA, size_t segB = size_t(-1)) -> double {
            double minD = 1e18;
            for (const auto& seg : allSegments) {
                if (seg.pathIdx == curPath) {
                    if (seg.segIdx == segA || (segB != size_t(-1) && seg.segIdx == segB)) {
                        continue;
                    }
                }
                if (px < seg.minX - minD || px > seg.maxX + minD ||
                    py < seg.minY - minD || py > seg.maxY + minD) {
                    continue;
                }
                double t = 0.0;
                if (seg.lenSq > 1e-12) {
                    t = std::clamp(((px - seg.p1.x) * seg.dx + (py - seg.p1.y) * seg.dy) / seg.lenSq, 0.0, 1.0);
                }
                const double projX = seg.p1.x + t * seg.dx;
                const double projY = seg.p1.y + t * seg.dy;
                const double d = std::hypot(px - projX, py - projY);
                if (d < minD) minD = d;
            }
            return minD;
        };

        auto exactDistanceToBoundary = [&](double px, double py) -> double {
            double minD = 1e18;
            for (const auto& seg : allSegments) {
                if (px < seg.minX - minD || px > seg.maxX + minD ||
                    py < seg.minY - minD || py > seg.maxY + minD) {
                    continue;
                }
                double t = 0.0;
                if (seg.lenSq > 1e-12) {
                    t = std::clamp(((px - seg.p1.x) * seg.dx + (py - seg.p1.y) * seg.dy) / seg.lenSq, 0.0, 1.0);
                }
                const double projX = seg.p1.x + t * seg.dx;
                const double projY = seg.p1.y + t * seg.dy;
                const double d = std::hypot(px - projX, py - projY);
                if (d < minD) minD = d;
            }
            return minD;
        };

        std::vector<RectD> pathBounds(shape.paths.size());
        for (size_t h = 0; h < shape.paths.size(); ++h) {
            pathBounds[h] = Clipper2Lib::GetBounds(PathsD{shape.paths[h]});
        }

        auto isInPocket = [&](const PointD& pt) -> bool {
            if (shape.paths.empty()) return false;
            const auto& ob = pathBounds[0];
            if (pt.x < ob.left - 1e-6 || pt.x > ob.right + 1e-6 ||
                pt.y < ob.top - 1e-6 || pt.y > ob.bottom + 1e-6) {
                return false;
            }
            if (Clipper2Lib::PointInPolygon(pt, shape.paths[0]) == PointInPolygonResult::IsOutside) {
                return false;
            }
            for (size_t h = 1; h < shape.paths.size(); ++h) {
                const auto& hb = pathBounds[h];
                if (pt.x < hb.left - 1e-6 || pt.x > hb.right + 1e-6 ||
                    pt.y < hb.top - 1e-6 || pt.y > hb.bottom + 1e-6) {
                    continue; // Fast AABB rejection: point cannot be inside this hole
                }
                if (Clipper2Lib::PointInPolygon(pt, shape.paths[h]) != PointInPolygonResult::IsOutside) {
                    return false;
                }
            }
            return true;
        };

        const double dNom = targetCutDepth * tanAlpha;

        for (size_t pIdx = 0; pIdx < shape.paths.size(); ++pIdx) {
            const auto& path = shape.paths[pIdx];
            const size_t sz = path.size();
            if (sz < 3) continue;

            struct NodeCornerInfo {
                bool isConcave{false};
                double distOutStart{0.0};
                double distInEnd{0.0};
                std::vector<postp::ToolpathPoint> cornerPts;
            };

            std::vector<NodeCornerInfo> nodeInfo(sz);

            for (size_t i = 0; i < sz; ++i) {
                const size_t prevIdx = (i + sz - 1) % sz;
                const size_t nextIdx = (i + 1) % sz;

                const PointD& vPrev = path[prevIdx];
                const PointD& vCur = path[i];
                const PointD& vNext = path[nextIdx];

                const double dInX = vCur.x - vPrev.x;
                const double dInY = vCur.y - vPrev.y;
                const double lenIn = std::hypot(dInX, dInY);

                const double dOutX = vNext.x - vCur.x;
                const double dOutY = vNext.y - vCur.y;
                const double lenOut = std::hypot(dOutX, dOutY);

                if (lenIn < 1e-6 || lenOut < 1e-6) continue;

                // Unit tangents
                const double uInX = dInX / lenIn, uInY = dInY / lenIn;
                const double uOutX = dOutX / lenOut, uOutY = dOutY / lenOut;

                // Inward normals (pointing to the left of the directed path)
                const double nInX = -uInY, nInY = uInX;
                const double nOutX = -uOutY, nOutY = uOutX;

                // Corner evaluation at vCur
                const double cross = uInX * uOutY - uInY * uOutX;
                const double dotNormals = nInX * nOutX + nInY * nOutY;

                bool isCadCorner = false;
                for (const auto& sc : sharpCadCorners) {
                    if (std::hypot(vCur.x - sc.x, vCur.y - sc.y) < 0.12) {
                        isCadCorner = true;
                        break;
                    }
                }
                if (!isCadCorner) {
                    // Fallback for raw polygonal inputs or tessellated nodes: turn angle >= 30 deg
                    if (std::abs(cross) > 0.40 && dotNormals < 0.866) {
                        isCadCorner = true;
                    }
                }

                double bx = nInX + nOutX;
                double by = nInY + nOutY;
                const double bLen = std::hypot(bx, by);
                if (bLen > 1e-6) {
                    bx /= bLen;
                    by /= bLen;
                }

                bool isConcavePocketCorner = isCadCorner && (cross > 0.05) && (dotNormals < 0.999);
                if (isConcavePocketCorner && bLen > 1e-6) {
                    // Crucial verification: the corner bisector MUST point into the pocket free space.
                    // If it points into an island or outside the stock, it is an island protrusion, NOT a pocket corner!
                    const PointD probePt(vCur.x + 0.02 * bx, vCur.y + 0.02 * by);
                    if (!isInPocket(probePt)) {
                        isConcavePocketCorner = false;
                    }
                }

                if (isConcavePocketCorner && bLen > 1e-6) {
                    const double sinHalfAngle = std::max(0.05, bLen * 0.5);
                    const double maxS = dNom / sinHalfAngle;

                    double sLow = 0.0, sHigh = maxS;
                    for (int iter = 0; iter < 10; ++iter) {
                        const double sMid = 0.5 * (sLow + sHigh);
                        const PointD q(vCur.x + sMid * bx, vCur.y + sMid * by);
                        if (isInPocket(q) && fastDistanceToObstacles(q.x, q.y, pIdx, prevIdx, i) >= sMid * sinHalfAngle - 0.005) {
                            sLow = sMid;
                        } else {
                            sHigh = sMid;
                        }
                    }
                    const double sCorner = sLow;
                    const double dCorner = sCorner * sinHalfAngle;
                    const double zCorner = zStart - dCorner / tanAlpha;
                    const PointD qCorner(vCur.x + sCorner * bx, vCur.y + sCorner * by);

                    nodeInfo[i].isConcave = true;
                    nodeInfo[i].distOutStart = (qCorner.x - vCur.x) * uOutX + (qCorner.y - vCur.y) * uOutY;
                    nodeInfo[i].distInEnd = lenIn + (qCorner.x - vCur.x) * uInX + (qCorner.y - vCur.y) * uInY;

                    // Approach corner offset point
                    postp::ToolpathPoint ptApproach;
                    ptApproach.motion = postp::MotionType::LinearFeed;
                    ptApproach.x = qCorner.x;
                    ptApproach.y = qCorner.y;
                    ptApproach.z = zCorner;
                    ptApproach.feedRate = feedRate;
                    nodeInfo[i].cornerPts.push_back(ptApproach);

                    // 3D Corner lift to vertex at Z = zStart (0.0000)
                    postp::ToolpathPoint ptVertex;
                    ptVertex.motion = postp::MotionType::LinearFeed;
                    ptVertex.x = vCur.x;
                    ptVertex.y = vCur.y;
                    ptVertex.z = zStart;
                    ptVertex.feedRate = feedRate;
                    nodeInfo[i].cornerPts.push_back(ptVertex);

                    // Return to corner offset point
                    postp::ToolpathPoint ptReturn;
                    ptReturn.motion = postp::MotionType::LinearFeed;
                    ptReturn.x = qCorner.x;
                    ptReturn.y = qCorner.y;
                    ptReturn.z = zCorner;
                    ptReturn.feedRate = feedRate;
                    nodeInfo[i].cornerPts.push_back(ptReturn);
                } else if ((isCadCorner || sharpCadCorners.empty()) && (cross < -0.05 || !isConcavePocketCorner) && dotNormals < 0.866) {
                    // Sharp convex corner turning right (around island / letter protrusion, turn angle >= 30 deg).
                    const double thetaIn = std::atan2(nInY, nInX);
                    const double thetaOut = std::atan2(nOutY, nOutX);
                    double deltaTheta = thetaOut - thetaIn;
                    while (deltaTheta > 1e-4) deltaTheta -= 2.0 * std::numbers::pi;
                    while (deltaTheta < -2.0 * std::numbers::pi - 1e-4) deltaTheta += 2.0 * std::numbers::pi;

                    const int numArcSteps = std::max(1, static_cast<int>(std::round(dNom * std::abs(deltaTheta) / 0.35)));
                    for (int k = 0; k <= numArcSteps; ++k) {
                        const double frac = static_cast<double>(k) / numArcSteps;
                        const double theta = thetaIn + frac * deltaTheta;
                        const double nx = std::cos(theta);
                        const double ny = std::sin(theta);

                        double tStar = 0.0;
                        const PointD qMax(vCur.x + dNom * nx, vCur.y + dNom * ny);
                        if (isInPocket(qMax) && fastDistanceToObstacles(qMax.x, qMax.y, pIdx, prevIdx, i) >= dNom - 0.005) {
                            tStar = dNom;
                        } else {
                            double tLow = 0.0, tHigh = dNom;
                            for (int iter = 0; iter < 10; ++iter) {
                                const double tMid = 0.5 * (tLow + tHigh);
                                const PointD q(vCur.x + tMid * nx, vCur.y + tMid * ny);
                                if (isInPocket(q) && fastDistanceToObstacles(q.x, q.y, pIdx, prevIdx, i) >= tMid - 0.005) {
                                    tLow = tMid;
                                } else {
                                    tHigh = tMid;
                                }
                            }
                            tStar = tLow;
                        }

                        const double zCut = zStart - tStar / tanAlpha;
                        const PointD qCut(vCur.x + tStar * nx, vCur.y + tStar * ny);

                        postp::ToolpathPoint ptArc;
                        ptArc.motion = postp::MotionType::LinearFeed;
                        ptArc.x = qCut.x;
                        ptArc.y = qCut.y;
                        ptArc.z = zCut;
                        ptArc.feedRate = feedRate;
                        nodeInfo[i].cornerPts.push_back(ptArc);
                    }
                } else {
                    // Smooth / straight segment transition: single offset point along nOut
                    double tStar = 0.0;
                    const PointD qMax(vCur.x + dNom * nOutX, vCur.y + dNom * nOutY);
                    if (isInPocket(qMax) && fastDistanceToObstacles(qMax.x, qMax.y, pIdx, i) >= dNom - 0.005) {
                        tStar = dNom;
                    } else {
                        double tLow = 0.0, tHigh = dNom;
                        for (int iter = 0; iter < 10; ++iter) {
                            const double tMid = 0.5 * (tLow + tHigh);
                            const PointD q(vCur.x + tMid * nOutX, vCur.y + tMid * nOutY);
                            if (isInPocket(q) && fastDistanceToObstacles(q.x, q.y, pIdx, i) >= tMid - 0.005) {
                                tLow = tMid;
                            } else {
                                tHigh = tMid;
                            }
                        }
                        tStar = tLow;
                    }

                    const double zCut = zStart - tStar / tanAlpha;
                    const PointD qCut(vCur.x + tStar * nOutX, vCur.y + tStar * nOutY);

                    postp::ToolpathPoint ptNode;
                    ptNode.motion = postp::MotionType::LinearFeed;
                    ptNode.x = qCut.x;
                    ptNode.y = qCut.y;
                    ptNode.z = zCut;
                    ptNode.feedRate = feedRate;
                    nodeInfo[i].cornerPts.push_back(ptNode);
                }
            }

            std::vector<postp::ToolpathPoint> loopPts;

            // Assemble continuous toolpath loop: corner points followed by forward segment samples
            for (size_t i = 0; i < sz; ++i) {
                for (const auto& cp : nodeInfo[i].cornerPts) {
                    loopPts.push_back(cp);
                }

                const size_t nextIdx = (i + 1) % sz;
                const PointD& vCur = path[i];
                const PointD& vNext = path[nextIdx];
                const double dOutX = vNext.x - vCur.x;
                const double dOutY = vNext.y - vCur.y;
                const double lenOut = std::hypot(dOutX, dOutY);
                if (lenOut < 1e-6) continue;

                const double uOutX = dOutX / lenOut, uOutY = dOutY / lenOut;
                const double nOutX = -uOutY, nOutY = uOutX;

                const double startDist = std::max(0.0, nodeInfo[i].distOutStart);
                const double endDist = nodeInfo[nextIdx].isConcave ? std::min(lenOut, nodeInfo[nextIdx].distInEnd) : lenOut;

                if (endDist > startDist + 0.2) {
                    const double spanLen = endDist - startDist;
                    const int numSteps = std::max(1, static_cast<int>(std::round(spanLen / 0.35)));
                    for (int s = 1; s < numSteps; ++s) {
                        const double distAlong = startDist + (static_cast<double>(s) / numSteps) * spanLen;
                        const PointD pSample(vCur.x + distAlong * uOutX, vCur.y + distAlong * uOutY);

                        double tStar = 0.0;
                        const PointD qMax(pSample.x + dNom * nOutX, pSample.y + dNom * nOutY);
                        if (isInPocket(qMax) && fastDistanceToObstacles(qMax.x, qMax.y, pIdx, i) >= dNom - 0.005) {
                            tStar = dNom;
                        } else {
                            double tLow = 0.0, tHigh = dNom;
                            for (int iter = 0; iter < 10; ++iter) {
                                const double tMid = 0.5 * (tLow + tHigh);
                                const PointD q(pSample.x + tMid * nOutX, pSample.y + tMid * nOutY);
                                if (isInPocket(q) && fastDistanceToObstacles(q.x, q.y, pIdx, i) >= tMid - 0.005) {
                                    tLow = tMid;
                                } else {
                                    tHigh = tMid;
                                }
                            }
                            tStar = tLow;
                        }

                        const double zCut = zStart - tStar / tanAlpha;
                        const PointD qCut(pSample.x + tStar * nOutX, pSample.y + tStar * nOutY);

                        postp::ToolpathPoint ptSpan;
                        ptSpan.motion = postp::MotionType::LinearFeed;
                        ptSpan.x = qCut.x;
                        ptSpan.y = qCut.y;
                        ptSpan.z = zCut;
                        ptSpan.feedRate = feedRate;
                        loopPts.push_back(ptSpan);
                    }
                }
            }

            if (loopPts.size() < 3) continue;

            // Universal conical anti-gouge clamp: ensure tool radius never exceeds distance to any boundary
            for (auto& lp : loopPts) {
                const double trueDist = exactDistanceToBoundary(lp.x, lp.y);
                const double maxAllowedZ = zStart - std::min(trueDist, targetCutDepth * tanAlpha) / tanAlpha;
                if (lp.z < maxAllowedZ) {
                    lp.z = maxAllowedZ;
                }
            }

            // Close the loop smoothly back to first point
            postp::ToolpathPoint ptClose = loopPts.front();
            loopPts.push_back(ptClose);

            // Execute the loop:
            beginPass(loopPts.front().x, loopPts.front().y, loopPts.front().z);
            for (size_t k = 1; k < loopPts.size(); ++k) {
                appendCut(loopPts[k].x, loopPts[k].y, loopPts[k].z, feedRate);
            }
            endPass();
        }

        // Retract to safeZ once at the end of this composite shape
        if (inShape && !pts.empty() && pts.back().z < safeZ) {
            appendRapid(pts.back().x, pts.back().y, safeZ);
        }
    }

    // Final rapid return to Home position
    postp::ToolpathPoint pHomeEnd;
    pHomeEnd.motion = postp::MotionType::Rapid;
    pHomeEnd.x = params.homeX;
    pHomeEnd.y = params.homeY;
    pHomeEnd.z = params.homeZ;
    pts.push_back(pHomeEnd);

    return pts;
}

// ---------------------------------------------------------------------------
// 4. 3D Relief Machining (Drop-Cutter Raster)
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// 4. 3D Relief Machining (Analytical Drop-Cutter Raster/Spiral)
// ---------------------------------------------------------------------------

namespace {

static void filterCollinearPoints3D(std::vector<postp::ToolpathPoint>& pts, double tolerance) {
    if (pts.size() <= 2) return;
    const double tol = std::max(1e-4, tolerance);
    const double tolSq = tol * tol;
    const size_t n = pts.size();
    std::vector<uint8_t> keep(n, 0);
    keep.front() = 1;
    keep.back() = 1;

    // Iterative Ramer-Douglas-Peucker 3D guarantees every discarded point lies within tolerance of the chord
    auto runRdpSpan = [&](size_t spanStart, size_t spanEnd) {
        if (spanEnd <= spanStart + 1) return;
        std::vector<std::pair<size_t, size_t>> stack;
        stack.reserve(64);
        stack.emplace_back(spanStart, spanEnd);

        while (!stack.empty()) {
            const auto [iStart, iEnd] = stack.back();
            stack.pop_back();
            if (iEnd <= iStart + 1) continue;

            const auto& p0 = pts[iStart];
            const auto& p2 = pts[iEnd];
            const double vx = p2.x - p0.x;
            const double vy = p2.y - p0.y;
            const double vz = p2.z - p0.z;
            const double vLenSq = vx * vx + vy * vy + vz * vz;

            double maxDistSq = 0.0;
            size_t maxIdx = iStart;

            for (size_t i = iStart + 1; i < iEnd; ++i) {
                const auto& p1 = pts[i];
                const double wx = p1.x - p0.x;
                const double wy = p1.y - p0.y;
                const double wz = p1.z - p0.z;

                double distSq = 0.0;
                if (vLenSq < 1e-12) {
                    distSq = wx * wx + wy * wy + wz * wz;
                } else {
                    const double t = std::clamp((wx * vx + wy * vy + wz * vz) / vLenSq, 0.0, 1.0);
                    const double dx = wx - t * vx;
                    const double dy = wy - t * vy;
                    const double dz = wz - t * vz;
                    distSq = dx * dx + dy * dy + dz * dz;
                }

                if (distSq > maxDistSq) {
                    maxDistSq = distSq;
                    maxIdx = i;
                }
            }

            if (maxDistSq > tolSq && maxIdx > iStart && maxIdx < iEnd) {
                keep[maxIdx] = 1;
                stack.emplace_back(iStart, maxIdx);
                stack.emplace_back(maxIdx, iEnd);
            }
        }
    };

    size_t spanStart = 0;
    for (size_t i = 1; i < n; ++i) {
        if (pts[i].motion != pts[spanStart].motion ||
            std::abs(pts[i].feedRate - pts[spanStart].feedRate) > 1e-3) {
            keep[i - 1] = 1;
            keep[i] = 1;
            runRdpSpan(spanStart, i - 1);
            spanStart = i;
        }
    }
    runRdpSpan(spanStart, n - 1);

    std::vector<postp::ToolpathPoint> filtered;
    filtered.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        if (keep[i]) {
            filtered.push_back(pts[i]);
        }
    }
    pts = std::move(filtered);
}

static PathsD extractReliefSilhouette(
    const relief::HeightfieldMatrix& relief,
    double originOffX,
    double originOffY,
    double floorThreshold,
    double simplifyTol
) {
    const int w = relief.width();
    const int h = relief.height();
    const double physW = relief.physicalWidth();
    const double physH = relief.physicalHeight();
    if (w <= 0 || h <= 0 || physW <= 0.0 || physH <= 0.0) return {};

    const int sampleNX = std::clamp(w, 64, 350);
    const int sampleNY = std::clamp(h, 64, 350);
    const double stepX = physW / static_cast<double>(sampleNX);
    const double stepY = physH / static_cast<double>(sampleNY);

    PathsD solidRects;
    for (int iy = 0; iy < sampleNY; ++iy) {
        const double py = (iy + 0.5) * stepY;
        int startX = -1;
        for (int ix = 0; ix < sampleNX; ++ix) {
            const double px = (ix + 0.5) * stepX;
            const bool isSolid = (static_cast<double>(relief.getPhysical(px, py)) > floorThreshold);
            if (isSolid) {
                if (startX < 0) startX = ix;
            } else if (startX >= 0) {
                const double x0 = originOffX + startX * stepX;
                const double x1 = originOffX + ix * stepX;
                const double y0 = originOffY + iy * stepY;
                const double y1 = originOffY + (iy + 1) * stepY;
                solidRects.push_back(PathD{
                    PointD(x0, y0), PointD(x1, y0),
                    PointD(x1, y1), PointD(x0, y1)
                });
                startX = -1;
            }
        }
        if (startX >= 0) {
            const double x0 = originOffX + startX * stepX;
            const double x1 = originOffX + sampleNX * stepX;
            const double y0 = originOffY + iy * stepY;
            const double y1 = originOffY + (iy + 1) * stepY;
            solidRects.push_back(PathD{
                PointD(x0, y0), PointD(x1, y0),
                PointD(x1, y1), PointD(x0, y1)
            });
        }
    }

    if (solidRects.empty()) return {};
    PathsD sil = Clipper2Lib::Union(solidRects, FillRule::NonZero);
    const double smooth = std::min(stepX, stepY) * 0.45;
    sil = Clipper2Lib::InflatePaths(sil, smooth, JoinType::Round, EndType::Polygon);
    sil = Clipper2Lib::InflatePaths(sil, -smooth, JoinType::Round, EndType::Polygon);
    sil = Clipper2Lib::SimplifyPaths(sil, std::max(0.05, simplifyTol));
    return sil;
}

class ReliefDropCutterEvaluator {
public:
    ReliefDropCutterEvaluator(
        const relief::HeightfieldMatrix& relief,
        const db::ToolDefinition& tool,
        core::Point2D originOffset,
        core::ZZeroPosition zZeroPosition,
        double modelTopOffset,
        double modelBottomOffset,
        double allowance
    )
        : m_relief(relief)
        , m_toolType(tool.type)
        , m_originOffX(originOffset.x)
        , m_originOffY(originOffset.y)
        , m_zZeroPosition(zZeroPosition)
        , m_modelTopOffset(modelTopOffset)
        , m_modelBottomOffset(modelBottomOffset)
        , m_allowance(allowance)
        , m_toolRadius(std::max(0.05, tool.diameter * 0.5))
        , m_radiusSq(m_toolRadius * m_toolRadius)
    {
        if (!m_relief.empty()) {
            m_relMinZ = static_cast<double>(m_relief.minZ());
            m_relMaxZ = static_cast<double>(m_relief.maxZ());
            m_dx = m_relief.deltaX() > 0.0 ? m_relief.deltaX() : 0.1;
            m_dy = m_relief.deltaY() > 0.0 ? m_relief.deltaY() : 0.1;
            m_hfW = m_relief.width();
            m_hfH = m_relief.height();
            m_hfData = m_relief.data();
        }

        if (tool.type == db::ToolType::VBit || tool.vAngle > 0.0) {
            const double vAngle = tool.vAngle > 0.0 ? tool.vAngle : 60.0;
            const double halfAngleRad = vAngle * 0.5 * std::numbers::pi / 180.0;
            m_vAngleHalfTan = std::tan(halfAngleRad);
        }
        m_hasVAngle = (tool.vAngle > 0.0);
        m_hasCornerRadius = (tool.cornerRadius > 0.0);
        m_bullNoseRc = std::clamp(tool.cornerRadius, 0.0, m_toolRadius);
        m_bullNoseRf = m_toolRadius - m_bullNoseRc;

        const bool isTBN = (tool.type == db::ToolType::TaperedBallNose);
        m_tbnTipR = isTBN
            ? ((tool.cornerRadius > 0.0) ? std::min(tool.cornerRadius, m_toolRadius) : std::min(0.5, m_toolRadius))
            : 0.0;
        const double tbnAngleDeg = (isTBN && tool.vAngle > 0.0) ? tool.vAngle : 5.0;
        const double tbnAlphaRad = tbnAngleDeg * (std::numbers::pi / 180.0);
        m_tbnTanAlpha = std::max(1e-4, std::tan(tbnAlphaRad));
        m_tbnRTan = m_tbnTipR * std::cos(tbnAlphaRad);
        m_tbnZTan = m_tbnTipR * (1.0 - std::sin(tbnAlphaRad));
        m_tbnTipRSq = m_tbnTipR * m_tbnTipR;

        if (!m_relief.empty()) {
            m_tilesX = (m_hfW + kTileSize - 1) >> kTileShift;
            m_tilesY = (m_hfH + kTileSize - 1) >> kTileShift;
            m_tileMaxZ.assign(static_cast<size_t>(m_tilesX) * m_tilesY, -std::numeric_limits<float>::max());

            #pragma omp parallel for schedule(static)
            for (int ty = 0; ty < m_tilesY; ++ty) {
                const int y0 = ty << kTileShift;
                const int y1 = std::min(m_hfH, y0 + kTileSize);
                for (int tx = 0; tx < m_tilesX; ++tx) {
                    const int x0 = tx << kTileShift;
                    const int x1 = std::min(m_hfW, x0 + kTileSize);
                    float tMax = -std::numeric_limits<float>::max();
                    for (int yy = y0; yy < y1; ++yy) {
                        const float* row = m_hfData + static_cast<size_t>(yy) * m_hfW;
                        for (int xx = x0; xx < x1; ++xx) {
                            if (row[xx] > tMax) tMax = row[xx];
                        }
                    }
                    m_tileMaxZ[static_cast<size_t>(ty) * m_tilesX + tx] = tMax;
                }
            }
        }
    }

    [[nodiscard]] double mapReliefZToWorld(double h) const noexcept {
        if (m_zZeroPosition == core::ZZeroPosition::Top) {
            return -m_modelTopOffset - (m_relMaxZ - h) + m_allowance;
        }
        if (m_zZeroPosition == core::ZZeroPosition::Bottom) {
            return m_modelBottomOffset + (h - m_relMinZ) + m_allowance;
        }
        return h + m_allowance;
    }

    [[nodiscard]] double evaluatePointZ(double wx, double wy) const noexcept {
        if (m_relief.empty()) {
            return mapReliefZToWorld(0.0);
        }
        const double px = wx - m_originOffX;
        const double py = wy - m_originOffY;
        return mapReliefZToWorld(static_cast<double>(m_relief.getPhysical(px, py)));
    }

    [[nodiscard]] double evaluateDropCutterZ(double wx, double wy) const noexcept {
        if (m_relief.empty()) {
            return mapReliefZToWorld(0.0);
        }
        const double px = wx - m_originOffX;
        const double py = wy - m_originOffY;

        double maxRequiredZ = static_cast<double>(m_relief.getPhysical(px, py));

        const int minX = std::max(0, static_cast<int>(std::floor((px - m_toolRadius) / m_dx)));
        const int maxX = std::min(m_hfW - 1, static_cast<int>(std::ceil((px + m_toolRadius) / m_dx)));
        const int minY = std::max(0, static_cast<int>(std::floor((py - m_toolRadius) / m_dy)));
        const int maxY = std::min(m_hfH - 1, static_cast<int>(std::ceil((py + m_toolRadius) / m_dy)));

        if (minX > maxX || minY > maxY) {
            return mapReliefZToWorld(maxRequiredZ);
        }

        const int minTx = minX >> kTileShift;
        const int maxTx = maxX >> kTileShift;
        const int minTy = minY >> kTileShift;
        const int maxTy = maxY >> kTileShift;

        for (int ty = minTy; ty <= maxTy; ++ty) {
            const int y0 = std::max(minY, ty << kTileShift);
            const int y1 = std::min(maxY, (ty << kTileShift) + kTileSize - 1);
            const size_t tileRowOff = static_cast<size_t>(ty) * m_tilesX;

            for (int tx = minTx; tx <= maxTx; ++tx) {
                if (static_cast<double>(m_tileMaxZ[tileRowOff + tx]) <= maxRequiredZ) {
                    continue;
                }

                const int x0 = std::max(minX, tx << kTileShift);
                const int x1 = std::min(maxX, (tx << kTileShift) + kTileSize - 1);

                for (int ny = y0; ny <= y1; ++ny) {
                    const double v = ny * m_dy - py;
                    const double remSq = m_radiusSq - v * v;
                    if (remSq < 0.0) continue;

                    const double maxU = std::sqrt(remSq);
                    const int spanMinX = std::max(x0, static_cast<int>(std::floor((px - maxU) / m_dx)));
                    const int spanMaxX = std::min(x1, static_cast<int>(std::ceil((px + maxU) / m_dx)));
                    const float* rowPtr = m_hfData + static_cast<size_t>(ny) * m_hfW;

                    for (int nx = spanMinX; nx <= spanMaxX; ++nx) {
                        const double hVal = static_cast<double>(rowPtr[nx]);
                        if (hVal <= maxRequiredZ) continue;

                        const double u = nx * m_dx - px;
                        const double dSq = u * u + v * v;
                        if (dSq > m_radiusSq) continue;

                        double deltaZ = 0.0;
                        if (m_toolType == db::ToolType::BallNose) {
                            deltaZ = m_toolRadius - std::sqrt(std::max(0.0, m_radiusSq - dSq));
                        } else if (m_toolType == db::ToolType::TaperedBallNose) {
                            const double d = std::sqrt(dSq);
                            if (d <= m_tbnRTan) {
                                deltaZ = m_tbnTipR - std::sqrt(std::max(0.0, m_tbnTipRSq - dSq));
                            } else {
                                deltaZ = m_tbnZTan + ((d - m_tbnRTan) / m_tbnTanAlpha);
                            }
                        } else if (m_toolType == db::ToolType::EndMill) {
                            deltaZ = 0.0;
                        } else if (m_toolType == db::ToolType::BullNose || m_hasCornerRadius) {
                            const double d = std::sqrt(dSq);
                            if (d > m_bullNoseRf) {
                                const double diff = d - m_bullNoseRf;
                                deltaZ = m_bullNoseRc - std::sqrt(std::max(0.0, m_bullNoseRc * m_bullNoseRc - diff * diff));
                            }
                        } else if (m_toolType == db::ToolType::VBit || m_hasVAngle) {
                            const double d = std::sqrt(dSq);
                            if (m_vAngleHalfTan > 1e-4) {
                                deltaZ = d / m_vAngleHalfTan;
                            }
                        }

                        const double tipZ = hVal - deltaZ;
                        if (tipZ > maxRequiredZ) {
                            maxRequiredZ = tipZ;
                        }
                    }
                }
            }
        }

        return mapReliefZToWorld(maxRequiredZ);
    }

private:
    static constexpr int kTileShift = 4;
    static constexpr int kTileSize = 16;

    const relief::HeightfieldMatrix& m_relief;
    db::ToolType m_toolType;
    double m_originOffX{0.0};
    double m_originOffY{0.0};
    core::ZZeroPosition m_zZeroPosition{core::ZZeroPosition::Direct};
    double m_modelTopOffset{0.0};
    double m_modelBottomOffset{0.0};
    double m_allowance{0.0};
    double m_toolRadius{0.5};
    double m_radiusSq{0.25};
    double m_relMinZ{0.0};
    double m_relMaxZ{0.0};
    double m_dx{0.1};
    double m_dy{0.1};
    int m_hfW{0};
    int m_hfH{0};
    const float* m_hfData{nullptr};
    double m_vAngleHalfTan{1.0};
    bool m_hasVAngle{false};
    bool m_hasCornerRadius{false};
    double m_bullNoseRc{0.0};
    double m_bullNoseRf{0.5};
    double m_tbnTipR{0.0};
    double m_tbnTanAlpha{0.1};
    double m_tbnRTan{0.0};
    double m_tbnZTan{0.0};
    double m_tbnTipRSq{0.0};
    int m_tilesX{0};
    int m_tilesY{0};
    std::vector<float> m_tileMaxZ;
};

} // namespace

std::vector<postp::ToolpathPoint> CamEngine::generateReliefToolpath(
    const relief::HeightfieldMatrix& relief,
    const db::ToolDefinition& tool,
    const Relief3DParams& params,
    const std::vector<core::Polyline>& boundaryVectors
) {
    std::vector<postp::ToolpathPoint> pts;
    if (relief.empty()) return pts;
    if (params.cancellationCheck && params.cancellationCheck()) return pts;

    const double toolRadius = std::max(0.05, tool.diameter * 0.5);
    const double stepover = std::max(0.02, params.stepover);
    const double physW = relief.physicalWidth();
    const double physH = relief.physicalHeight();
    const double dx = relief.deltaX() > 0.0 ? relief.deltaX() : 0.1;
    const double dy = relief.deltaY() > 0.0 ? relief.deltaY() : 0.1;

    // 1. Drop-Cutter Tool Geometry Setup
    const double originOffX = params.modelOriginOffset.x;
    const double originOffY = params.modelOriginOffset.y;
    const double worldMinX = originOffX;
    const double worldMinY = originOffY;
    const double worldMaxX = originOffX + physW;
    const double worldMaxY = originOffY + physH;

    const double relMinZ = static_cast<double>(relief.minZ());

    const ReliefDropCutterEvaluator evaluator(
        relief, tool, params.modelOriginOffset, params.zZeroPosition,
        params.modelTopOffset, params.modelBottomOffset, params.machiningAllowance);

    auto evaluateDropCutterZ = [&](double wx, double wy) -> double {
        return evaluator.evaluateDropCutterZ(wx, wy);
    };

    // 2. Determine Machining Area Boundaries (Clipper2 in World Coordinates)
    PathsD machiningArea;
    const PathD reliefBounds = {
        PointD(worldMinX, worldMinY),
        PointD(worldMaxX, worldMinY),
        PointD(worldMaxX, worldMaxY),
        PointD(worldMinX, worldMaxY)
    };

    double signedBoundaryOffset = 0.0;
    if (params.vectorBoundaryOffset > 1e-5) {
        signedBoundaryOffset = (params.boundaryOffsetDirection == ReliefBoundaryOffsetDirection::Inward)
            ? -params.vectorBoundaryOffset
            : params.vectorBoundaryOffset;
    } else if (params.boundaryMode == ReliefVectorBoundaryMode::ToolInsideBoundary) {
        signedBoundaryOffset = -toolRadius;
    }

    if (params.area == ReliefMachiningArea::SelectedVectors && !boundaryVectors.empty()) {
        PathsD vecPaths;
        for (const auto& poly : boundaryVectors) {
            if (poly.pointCount() >= 3) {
                PathD p = polylineToPathD(poly);
                if (!Clipper2Lib::IsPositive(p)) {
                    std::reverse(p.begin(), p.end());
                }
                vecPaths.push_back(p);
            }
        }

        if (!vecPaths.empty()) {
            // Preserve nested holes/islands via containment depth parity (even = outer, odd = hole)
            const size_t nVec = vecPaths.size();
            std::vector<int> nestingDepth(nVec, 0);
            int maxDepth = 0;
            for (size_t i = 0; i < nVec; ++i) {
                for (size_t j = 0; j < nVec; ++j) {
                    if (i != j && isContainedIn(vecPaths[i], vecPaths[j])) {
                        nestingDepth[i]++;
                    }
                }
                maxDepth = std::max(maxDepth, nestingDepth[i]);
            }

            PathsD unitedVecs;
            for (int d = 0; d <= maxDepth; d += 2) {
                PathsD levelOuters;
                PathsD levelHoles;
                for (size_t i = 0; i < nVec; ++i) {
                    if (nestingDepth[i] == d) levelOuters.push_back(vecPaths[i]);
                    else if (nestingDepth[i] == d + 1) levelHoles.push_back(vecPaths[i]);
                }
                if (levelOuters.empty()) continue;
                levelOuters = Clipper2Lib::Union(levelOuters, FillRule::NonZero);
                if (!levelHoles.empty()) {
                    levelHoles = Clipper2Lib::Union(levelHoles, FillRule::NonZero);
                    levelOuters = Clipper2Lib::Difference(levelOuters, levelHoles, FillRule::NonZero);
                }
                unitedVecs.insert(unitedVecs.end(), levelOuters.begin(), levelOuters.end());
            }

            if (std::abs(signedBoundaryOffset) > 1e-5) {
                unitedVecs = Clipper2Lib::InflatePaths(unitedVecs, signedBoundaryOffset, JoinType::Round, EndType::Polygon);
            }

            if (params.insideVector) {
                machiningArea = Clipper2Lib::Intersect(unitedVecs, PathsD{reliefBounds}, FillRule::NonZero);
            } else {
                machiningArea = Clipper2Lib::Difference(PathsD{reliefBounds}, unitedVecs, FillRule::NonZero);
            }
        } else {
            machiningArea = {reliefBounds};
        }
    } else if (params.area == ReliefMachiningArea::AutomaticBoundary) {
        PathsD sil = extractReliefSilhouette(
            relief, originOffX, originOffY, relMinZ + 1e-3, std::max(0.05, params.tolerance * 2.0));
        if (!sil.empty()) {
            if (std::abs(signedBoundaryOffset) > 1e-5) {
                sil = Clipper2Lib::InflatePaths(sil, signedBoundaryOffset, JoinType::Round, EndType::Polygon);
            }
            if (!sil.empty()) {
                machiningArea = Clipper2Lib::Intersect(sil, PathsD{reliefBounds}, FillRule::NonZero);
            }
        } else {
            machiningArea = {reliefBounds};
        }
    } else {
        machiningArea = {reliefBounds};
    }

    if (machiningArea.empty()) return pts;

    // Precompute topological Stay-Down allowance region (tiny boundary grazing tolerance only)
    const double sampleDist = std::clamp(std::min(dx, dy) * 0.5, 0.05, 0.5);
    const double grazingTol = std::max(0.05, params.tolerance * 2.0);
    const PathsD stayDownAllowedArea = Clipper2Lib::InflatePaths(
        machiningArea, grazingTol, JoinType::Round, EndType::Polygon);
    const double effectiveMaxStayDownDist = (params.maxStayDownDistance > 0.0)
        ? params.maxStayDownDistance
        : std::max(tool.diameter * 2.0, stepover * 4.0);

    auto isLinkInsideArea = [&](const PointD& fromPt, const PointD& toPt) -> bool {
        const double linkDist = std::hypot(toPt.x - fromPt.x, toPt.y - fromPt.y);
        if (linkDist <= 1e-4) return true;

        PathD testLink;
        testLink.push_back(fromPt);
        testLink.push_back(toPt);

        ClipperD linkChecker;
        linkChecker.AddOpenSubject({testLink});
        linkChecker.AddClip(stayDownAllowedArea);
        PathsD clippedLinks, dummyClosed;
        linkChecker.Execute(ClipType::Intersection, FillRule::NonZero, dummyClosed, clippedLinks);

        if (clippedLinks.size() != 1 || clippedLinks[0].size() < 2) {
            return false;
        }
        double clippedLen = 0.0;
        for (size_t k = 1; k < clippedLinks[0].size(); ++k) {
            clippedLen += std::hypot(clippedLinks[0][k].x - clippedLinks[0][k - 1].x,
                                     clippedLinks[0][k].y - clippedLinks[0][k - 1].y);
        }
        return (std::abs(clippedLen - linkDist) <= 0.05);
    };

    auto appendReliefTransition = [&](const postp::ToolpathPoint& prevEnd, const postp::ToolpathPoint& nextStart) {
        const double linkDist = std::hypot(nextStart.x - prevEnd.x, nextStart.y - prevEnd.y);
        bool canStayDown = params.useStayDown && (linkDist <= effectiveMaxStayDownDist);

        if (canStayDown && linkDist > 1e-4) {
            canStayDown = isLinkInsideArea(PointD(prevEnd.x, prevEnd.y), PointD(nextStart.x, nextStart.y));
        }

        if (canStayDown) {
            if (linkDist <= 1e-4) {
                if (std::abs(nextStart.z - prevEnd.z) > 1e-4) {
                    postp::ToolpathPoint pDesc = nextStart;
                    pDesc.feedRate = params.feedRate;
                    pts.push_back(pDesc);
                }
                return;
            }

            std::vector<postp::ToolpathPoint> linkPts;
            const int numLinkSamples = std::max(2, static_cast<int>(std::ceil(linkDist / sampleDist)));
            linkPts.reserve(static_cast<size_t>(numLinkSamples) + 1);

            double maxSampledZ = std::max(prevEnd.z, nextStart.z);
            for (int ls = 0; ls <= numLinkSamples; ++ls) {
                const double lt = static_cast<double>(ls) / numLinkSamples;
                const double lx = prevEnd.x + lt * (nextStart.x - prevEnd.x);
                const double ly = prevEnd.y + lt * (nextStart.y - prevEnd.y);
                const double lz = (ls == 0)
                    ? prevEnd.z
                    : ((ls == numLinkSamples) ? nextStart.z : (evaluateDropCutterZ(lx, ly) + params.stayDownLift));
                maxSampledZ = std::max(maxSampledZ, lz);

                postp::ToolpathPoint lp;
                lp.motion = postp::MotionType::LinearFeed;
                lp.x = lx;
                lp.y = ly;
                lp.z = lz;
                lp.feedRate = params.feedRate;
                linkPts.push_back(lp);
            }

            if (maxSampledZ < params.safeZ) {
                filterCollinearPoints3D(linkPts, params.tolerance);
                for (size_t i = 1; i < linkPts.size(); ++i) {
                    pts.push_back(linkPts[i]);
                }
                return;
            }
        }

        // Retract to Safe Z and plunge
        postp::ToolpathPoint pRetract = prevEnd;
        pRetract.motion = postp::MotionType::Rapid;
        pRetract.z = params.safeZ;
        pts.push_back(pRetract);

        postp::ToolpathPoint pRapid = nextStart;
        pRapid.motion = postp::MotionType::Rapid;
        pRapid.z = params.safeZ;
        pts.push_back(pRapid);

        postp::ToolpathPoint pPlunge = nextStart;
        pPlunge.feedRate = params.plungeRate;
        pts.push_back(pPlunge);
    };

    // 3. Strategy Generation
    if (params.strategy == ReliefStrategy::Raster) {
        const double angleRad = params.rasterAngle * std::numbers::pi / 180.0;
        const double cosA = std::cos(angleRad);
        const double sinA = std::sin(angleRad);

        PathsD rotatedArea;
        rotatedArea.reserve(machiningArea.size());
        for (const auto& path : machiningArea) {
            PathD rPath;
            rPath.reserve(path.size());
            for (const auto& pt : path) {
                rPath.push_back(PointD(pt.x * cosA + pt.y * sinA, -pt.x * sinA + pt.y * cosA));
            }
            rotatedArea.push_back(rPath);
        }

        const RectD bounds = Clipper2Lib::GetBounds(rotatedArea);
        const double yMin = bounds.top;
        const double yMax = bounds.bottom;
        const double xStart = bounds.left - 5.0;
        const double xEnd = bounds.right + 5.0;

        PathsD scanlines;
        for (double y = yMin + stepover * 0.5; y <= yMax; y += stepover) {
            PathD line;
            line.push_back(PointD(xStart, y));
            line.push_back(PointD(xEnd, y));
            scanlines.push_back(line);
        }

        ClipperD clipper;
        clipper.AddOpenSubject(scanlines);
        clipper.AddClip(rotatedArea);
        PathsD openSegments, dummyClosed;
        clipper.Execute(ClipType::Intersection, FillRule::NonZero, dummyClosed, openSegments);

        std::sort(openSegments.begin(), openSegments.end(), [](const PathD& a, const PathD& b) {
            if (a.empty() || b.empty()) return false;
            double ya = (a.front().y + a.back().y) * 0.5;
            double yb = (b.front().y + b.back().y) * 0.5;
            if (std::abs(ya - yb) > 1e-3) return ya < yb;
            return std::min(a.front().x, a.back().x) < std::min(b.front().x, b.back().x);
        });

        std::vector<PathD> rawWorldSegments;
        rawWorldSegments.reserve(openSegments.size());
        for (const auto& seg : openSegments) {
            if (seg.size() < 2) continue;
            PathD wSeg;
            wSeg.reserve(seg.size());
            for (const auto& pt : seg) {
                wSeg.push_back(PointD(pt.x * cosA - pt.y * sinA, pt.x * sinA + pt.y * cosA));
            }
            rawWorldSegments.push_back(std::move(wSeg));
        }

        if (rawWorldSegments.empty()) return pts;

        // Greedy lobe-by-lobe Stay-Down chaining: exhaust each connected region before retracting across gaps/islands
        std::vector<PathD> worldSegments;
        if (params.useStayDown && rawWorldSegments.size() > 1) {
            worldSegments.reserve(rawWorldSegments.size());
            std::vector<bool> used(rawWorldSegments.size(), false);
            worldSegments.push_back(rawWorldSegments.front());
            used[0] = true;
            PointD curEnd = worldSegments.back().back();
            const double maxChainDist = std::min(effectiveMaxStayDownDist, std::max(stepover * 2.5, tool.diameter * 2.0));

            for (size_t step = 1; step < rawWorldSegments.size(); ++step) {
                int bestIdx = -1;
                bool bestReverse = false;
                double bestDist = std::numeric_limits<double>::max();

                // 1. Prefer nearest segment reachable via Stay-Down inside machiningArea
                for (size_t i = 0; i < rawWorldSegments.size(); ++i) {
                    if (used[i]) continue;
                    const auto& cand = rawWorldSegments[i];
                    const double dFront = std::hypot(cand.front().x - curEnd.x, cand.front().y - curEnd.y);
                    if (dFront <= maxChainDist && dFront < bestDist && isLinkInsideArea(curEnd, cand.front())) {
                        bestDist = dFront;
                        bestIdx = static_cast<int>(i);
                        bestReverse = false;
                    }
                    const double dBack = std::hypot(cand.back().x - curEnd.x, cand.back().y - curEnd.y);
                    if (dBack <= maxChainDist && dBack < bestDist && isLinkInsideArea(curEnd, cand.back())) {
                        bestDist = dBack;
                        bestIdx = static_cast<int>(i);
                        bestReverse = true;
                    }
                }

                // 2. Current lobe exhausted: jump to nearest remaining unvisited segment (will retract to Safe Z)
                if (bestIdx == -1) {
                    for (size_t i = 0; i < rawWorldSegments.size(); ++i) {
                        if (used[i]) continue;
                        const auto& cand = rawWorldSegments[i];
                        const double dFront = std::hypot(cand.front().x - curEnd.x, cand.front().y - curEnd.y);
                        if (dFront < bestDist) {
                            bestDist = dFront;
                            bestIdx = static_cast<int>(i);
                            bestReverse = false;
                        }
                        const double dBack = std::hypot(cand.back().x - curEnd.x, cand.back().y - curEnd.y);
                        if (dBack < bestDist) {
                            bestDist = dBack;
                            bestIdx = static_cast<int>(i);
                            bestReverse = true;
                        }
                    }
                }

                if (bestIdx < 0) break;
                used[static_cast<size_t>(bestIdx)] = true;
                PathD nextSeg = rawWorldSegments[static_cast<size_t>(bestIdx)];
                if (bestReverse) {
                    std::reverse(nextSeg.begin(), nextSeg.end());
                }
                curEnd = nextSeg.back();
                worldSegments.push_back(std::move(nextSeg));
            }
        } else {
            worldSegments = std::move(rawWorldSegments);
            for (size_t i = 1; i < worldSegments.size(); i += 2) {
                std::reverse(worldSegments[i].begin(), worldSegments[i].end());
            }
        }

        std::vector<std::vector<postp::ToolpathPoint>> segmentToolpaths;
        segmentToolpaths.resize(worldSegments.size());
        const std::ptrdiff_t segCount = static_cast<std::ptrdiff_t>(worldSegments.size());

        #pragma omp parallel for schedule(dynamic)
        for (std::ptrdiff_t sIdx = 0; sIdx < segCount; ++sIdx) {
            const auto& seg = worldSegments[static_cast<size_t>(sIdx)];
            std::vector<postp::ToolpathPoint> linePts;

            for (size_t k = 0; k + 1 < seg.size(); ++k) {
                const auto& p0 = seg[k];
                const auto& p1 = seg[k + 1];
                const double segLen = std::hypot(p1.x - p0.x, p1.y - p0.y);
                const int numSamples = std::max(1, static_cast<int>(std::ceil(segLen / sampleDist)));

                for (int s = (k == 0 ? 0 : 1); s <= numSamples; ++s) {
                    const double t = static_cast<double>(s) / numSamples;
                    const double px = p0.x + t * (p1.x - p0.x);
                    const double py = p0.y + t * (p1.y - p0.y);
                    const double pz = evaluateDropCutterZ(px, py);

                    postp::ToolpathPoint tpPt;
                    tpPt.motion = postp::MotionType::LinearFeed;
                    tpPt.x = px;
                    tpPt.y = py;
                    tpPt.z = pz;
                    tpPt.feedRate = params.feedRate;
                    linePts.push_back(tpPt);
                }
            }

            filterCollinearPoints3D(linePts, params.tolerance);
            segmentToolpaths[static_cast<size_t>(sIdx)] = std::move(linePts);
        }

        if (params.cancellationCheck && params.cancellationCheck()) return {};

        bool firstPlunge = true;

        for (size_t sIdx = 0; sIdx < segmentToolpaths.size(); ++sIdx) {
            const auto& linePts = segmentToolpaths[sIdx];
            if (linePts.empty()) continue;

            if (firstPlunge) {
                postp::ToolpathPoint pRapidAbove;
                pRapidAbove.motion = postp::MotionType::Rapid;
                pRapidAbove.x = linePts.front().x;
                pRapidAbove.y = linePts.front().y;
                pRapidAbove.z = params.safeZ;
                pts.push_back(pRapidAbove);

                postp::ToolpathPoint pPlunge = linePts.front();
                pPlunge.feedRate = params.plungeRate;
                pts.push_back(pPlunge);

                for (size_t i = 1; i < linePts.size(); ++i) {
                    pts.push_back(linePts[i]);
                }

                firstPlunge = false;
            } else {
                appendReliefTransition(pts.back(), linePts.front());

                for (size_t i = 1; i < linePts.size(); ++i) {
                    pts.push_back(linePts[i]);
                }
            }
        }

        if (!pts.empty()) {
            postp::ToolpathPoint pFinalRetract = pts.back();
            pFinalRetract.motion = postp::MotionType::Rapid;
            pFinalRetract.z = params.safeZ;
            pts.push_back(pFinalRetract);
        }

    } else {
        // Offset strategy: incremental polygon shrinking + InsideOut/OutsideIn + Climb/Conventional + Stay-Down + OpenMP
        PathsD currentArea = Clipper2Lib::InflatePaths(machiningArea, -stepover * 0.5, JoinType::Round, EndType::Polygon, 2.0, 4, 0.005);
        std::vector<PathsD> ringLayers;

        double accumulatedInset = stepover * 0.5;
        const double maxDim = std::max(physW, physH);
        while (!currentArea.empty() && accumulatedInset < maxDim) {
            if (params.cancellationCheck && params.cancellationCheck()) return {};
            currentArea = Clipper2Lib::SimplifyPaths(currentArea, 0.005);
            if (currentArea.empty()) break;
            ringLayers.push_back(currentArea);
            currentArea = Clipper2Lib::InflatePaths(currentArea, -stepover, JoinType::Round, EndType::Polygon, 2.0, 4, 0.005);
            accumulatedInset += stepover;
        }

        if (ringLayers.empty()) {
            ringLayers.push_back(machiningArea);
        }

        if (params.offsetDirection == ReliefOffsetDirection::InsideOut) {
            std::reverse(ringLayers.begin(), ringLayers.end());
        }

        if (params.cutDirection == ReliefCutDirection::Conventional) {
            for (auto& ringGroup : ringLayers) {
                for (auto& ring : ringGroup) {
                    std::reverse(ring.begin(), ring.end());
                }
            }
        }

        struct ReliefOffsetRing {
            PathD path;
            size_t passLevel{0};
        };

        std::vector<ReliefOffsetRing> flatRings;
        for (size_t gIdx = 0; gIdx < ringLayers.size(); ++gIdx) {
            for (const auto& ring : ringLayers[gIdx]) {
                if (ring.size() >= 3) {
                    flatRings.push_back(ReliefOffsetRing{ring, gIdx});
                }
            }
        }

        // Order rings continuously branch-by-branch to minimize retracts across lobes
        if (flatRings.size() > 1) {
            const double maxRingStep = std::max(stepover * 2.5, toolRadius * 2.0);
            auto closestPointOnPoly = [](const PathD& poly, const PointD& query, size_t& outEdge, double& outT, PointD& outPt) -> double {
                double minDist = std::numeric_limits<double>::max();
                outEdge = 0;
                outT = 0.0;
                outPt = poly[0];
                const size_t n = poly.size();
                for (size_t e = 0; e < n; ++e) {
                    const PointD& pA = poly[e];
                    const PointD& pB = poly[(e + 1) % n];
                    const double vx = pB.x - pA.x;
                    const double vy = pB.y - pA.y;
                    const double lenSq = vx * vx + vy * vy;
                    double t = 0.0;
                    if (lenSq > 1e-12) {
                        t = std::clamp(((query.x - pA.x) * vx + (query.y - pA.y) * vy) / lenSq, 0.0, 1.0);
                    }
                    const PointD proj(pA.x + t * vx, pA.y + t * vy);
                    const double d = std::hypot(proj.x - query.x, proj.y - query.y);
                    if (d < minDist) {
                        minDist = d;
                        outEdge = e;
                        outT = t;
                        outPt = proj;
                    }
                }
                return minDist;
            };

            auto rotateRingToEntry = [](PathD& poly, size_t edgeIdx, double t, const PointD& entryPt) {
                const size_t n = poly.size();
                if (n < 2) return;
                if (t <= 0.02) {
                    if (edgeIdx > 0) std::rotate(poly.begin(), poly.begin() + edgeIdx, poly.end());
                } else if (t >= 0.98) {
                    const size_t nextIdx = (edgeIdx + 1) % n;
                    if (nextIdx > 0) std::rotate(poly.begin(), poly.begin() + nextIdx, poly.end());
                } else {
                    poly.insert(poly.begin() + static_cast<ptrdiff_t>(edgeIdx + 1), entryPt);
                    std::rotate(poly.begin(), poly.begin() + static_cast<ptrdiff_t>(edgeIdx + 1), poly.end());
                }
            };

            std::vector<ReliefOffsetRing> ordered;
            ordered.reserve(flatRings.size());
            std::vector<ReliefOffsetRing> remaining = std::move(flatRings);
            ordered.push_back(std::move(remaining.front()));
            remaining.erase(remaining.begin());
            PointD curPt = ordered.back().path[0];
            size_t curLevel = ordered.back().passLevel;

            while (!remaining.empty()) {
                int bestIdx = -1;
                size_t bestEdge = 0;
                double bestT = 0.0;
                PointD bestEntry(0.0, 0.0);
                double bestScore = std::numeric_limits<double>::max();

                auto searchAdjacent = [&](bool requireAdj) {
                    for (size_t i = 0; i < remaining.size(); ++i) {
                        const size_t lDiff = (remaining[i].passLevel >= curLevel)
                            ? (remaining[i].passLevel - curLevel)
                            : (curLevel - remaining[i].passLevel);
                        if (requireAdj && lDiff > 1) continue;
                        size_t eIdx = 0;
                        double t = 0.0;
                        PointD proj(0.0, 0.0);
                        const double d = closestPointOnPoly(remaining[i].path, curPt, eIdx, t, proj);
                        if (d <= maxRingStep && d < bestScore) {
                            bestScore = d;
                            bestIdx = static_cast<int>(i);
                            bestEdge = eIdx;
                            bestT = t;
                            bestEntry = proj;
                        }
                    }
                };

                searchAdjacent(true);
                if (bestIdx == -1) searchAdjacent(false);
                if (bestIdx == -1) {
                    size_t minLev = std::numeric_limits<size_t>::max();
                    for (const auto& r : remaining) minLev = std::min(minLev, r.passLevel);
                    for (size_t i = 0; i < remaining.size(); ++i) {
                        if (remaining[i].passLevel != minLev) continue;
                        size_t eIdx = 0;
                        double t = 0.0;
                        PointD proj(0.0, 0.0);
                        const double d = closestPointOnPoly(remaining[i].path, curPt, eIdx, t, proj);
                        if (d < bestScore) {
                            bestScore = d;
                            bestIdx = static_cast<int>(i);
                            bestEdge = eIdx;
                            bestT = t;
                            bestEntry = proj;
                        }
                    }
                }

                if (bestIdx >= 0 && bestIdx < static_cast<int>(remaining.size())) {
                    ReliefOffsetRing chosen = std::move(remaining[bestIdx]);
                    remaining.erase(remaining.begin() + bestIdx);
                    rotateRingToEntry(chosen.path, bestEdge, bestT, bestEntry);
                    curPt = chosen.path[0];
                    curLevel = chosen.passLevel;
                    ordered.push_back(std::move(chosen));
                } else {
                    break;
                }
            }
            flatRings = std::move(ordered);
        }

        std::vector<std::vector<postp::ToolpathPoint>> ringToolpaths(flatRings.size());
        const std::ptrdiff_t ringCount = static_cast<std::ptrdiff_t>(flatRings.size());

        #pragma omp parallel for schedule(dynamic)
        for (std::ptrdiff_t rIdx = 0; rIdx < ringCount; ++rIdx) {
            const auto& ring = flatRings[static_cast<size_t>(rIdx)].path;
            std::vector<postp::ToolpathPoint> ringPts;

            for (size_t k = 0; k < ring.size(); ++k) {
                const auto& p0 = ring[k];
                const auto& p1 = ring[(k + 1) % ring.size()];
                const double segLen = std::hypot(p1.x - p0.x, p1.y - p0.y);
                const int numSamples = std::max(1, static_cast<int>(std::ceil(segLen / sampleDist)));

                for (int s = (k == 0 ? 0 : 1); s <= numSamples; ++s) {
                    const double t = static_cast<double>(s) / numSamples;
                    const double px = p0.x + t * (p1.x - p0.x);
                    const double py = p0.y + t * (p1.y - p0.y);
                    const double pz = evaluateDropCutterZ(px, py);

                    postp::ToolpathPoint tpPt;
                    tpPt.motion = postp::MotionType::LinearFeed;
                    tpPt.x = px;
                    tpPt.y = py;
                    tpPt.z = pz;
                    tpPt.feedRate = params.feedRate;
                    ringPts.push_back(tpPt);
                }
            }

            // Append closure vertex before RDP so closed loop endpoints match cleanly
            if (!ringPts.empty()) {
                postp::ToolpathPoint pClose = ringPts.front();
                ringPts.push_back(pClose);
            }

            filterCollinearPoints3D(ringPts, params.tolerance);
            ringToolpaths[static_cast<size_t>(rIdx)] = std::move(ringPts);
        }

        if (params.cancellationCheck && params.cancellationCheck()) return {};

        bool firstRingPlunge = true;
        for (const auto& ringPts : ringToolpaths) {
            if (ringPts.size() < 2) continue;

            if (firstRingPlunge) {
                postp::ToolpathPoint pRapid;
                pRapid.motion = postp::MotionType::Rapid;
                pRapid.x = ringPts.front().x;
                pRapid.y = ringPts.front().y;
                pRapid.z = params.safeZ;
                pts.push_back(pRapid);

                postp::ToolpathPoint pPlunge = ringPts.front();
                pPlunge.feedRate = params.plungeRate;
                pts.push_back(pPlunge);
                firstRingPlunge = false;
            } else {
                appendReliefTransition(pts.back(), ringPts.front());
            }

            for (size_t i = 1; i < ringPts.size(); ++i) {
                pts.push_back(ringPts[i]);
            }
        }

        if (!pts.empty()) {
            postp::ToolpathPoint pFinalRetract = pts.back();
            pFinalRetract.motion = postp::MotionType::Rapid;
            pFinalRetract.z = params.safeZ;
            pts.push_back(pFinalRetract);
        }
    }

    return pts;
}

// ---------------------------------------------------------------------------
// 5. 4-Axis Rotary Wrapping (Cartesian to Cylindrical A-Axis)
// ---------------------------------------------------------------------------

std::vector<postp::ToolpathPoint> CamEngine::wrapToRotaryAxis(
    const std::vector<postp::ToolpathPoint>& toolpath,
    double cylinderRadius,
    bool wrapAlongX
) {
    std::vector<postp::ToolpathPoint> wrapped = toolpath;
    if (cylinderRadius <= 0.0) return wrapped;

    const double circumference = 2.0 * std::numbers::pi * cylinderRadius;

    for (auto& pt : wrapped) {
        if (wrapAlongX) {
            // Y is wrapped to A-axis in degrees
            const double angleDegrees = (pt.y / circumference) * 360.0;
            pt.y = angleDegrees; // Treated as A-axis coordinate
        } else {
            // X is wrapped to A-axis in degrees
            const double angleDegrees = (pt.x / circumference) * 360.0;
            pt.x = angleDegrees;
        }
    }

    return wrapped;
}

// ---------------------------------------------------------------------------
// 6. Volumetric Simulation on Heightfield
// ---------------------------------------------------------------------------

void CamEngine::simulateMaterialRemoval(
    relief::HeightfieldMatrix& stockMatrix,
    const std::vector<postp::ToolpathPoint>& toolpath,
    const db::ToolDefinition& tool
) {
    if (stockMatrix.empty() || toolpath.empty() || tool.diameter <= 0.0) return;

    const double toolRadius = tool.diameter * 0.5;
    const double radiusSq = toolRadius * toolRadius;

    for (const auto& pt : toolpath) {
        if (pt.motion == postp::MotionType::Rapid) continue;

        auto [gx, gy] = stockMatrix.physicalToGrid(pt.x, pt.y);
        const int gridRadiusX = static_cast<int>(std::ceil(toolRadius / stockMatrix.deltaX()));
        const int gridRadiusY = static_cast<int>(std::ceil(toolRadius / stockMatrix.deltaY()));

        const int minX = std::max(0, gx - gridRadiusX);
        const int maxX = std::min(stockMatrix.width() - 1, gx + gridRadiusX);
        const int minY = std::max(0, gy - gridRadiusY);
        const int maxY = std::min(stockMatrix.height() - 1, gy + gridRadiusY);

        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const auto phys = stockMatrix.gridToPhysical(x, y);
                const double dx = phys.x - pt.x;
                const double dy = phys.y - pt.y;
                const double distSq = dx * dx + dy * dy;

                if (distSq <= radiusSq) {
                    double cutZ = pt.z;
                    if (tool.type == db::ToolType::BallNose) {
                        const double rZ = std::sqrt(std::max(0.0, radiusSq - distSq));
                        cutZ = pt.z + (toolRadius - rZ);
                    }
                    const float currentVal = stockMatrix.get(x, y);
                    if (cutZ < currentVal) {
                        stockMatrix.set(x, y, static_cast<float>(cutZ));
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// 7. 2D Drilling Toolpath
// ---------------------------------------------------------------------------

bool CamEngine::isCircularPolyline(
    const core::Polyline& poly,
    double tolerance,
    core::Point2D& outCenter,
    double& outRadius
) {
    if (!poly.isClosed() || poly.pointCount() < 2) return false;
    const auto bbox = poly.boundingBox();
    if (!bbox.isValid) return false;

    const double w = bbox.width();
    const double h = bbox.height();
    const double tol = std::max(1e-4, tolerance);
    if (w < 1e-4 || std::abs(w - h) > tol) return false;

    const core::Point2D center = bbox.center();
    const double radius = (w + h) * 0.25;

    const size_t n = poly.pointCount();
    for (size_t i = 0; i < n; ++i) {
        const auto& node = poly.nodeAt(i);
        if (std::abs(node.point.distanceTo(center) - radius) > tol) {
            return false;
        }

        const size_t j = (i + 1) % n;
        const auto& nextNode = poly.nodeAt(j);

        core::Point2D midPoint;
        if (node.outgoingSpan == core::SegmentType::Arc || std::abs(node.bulge) > 1e-6) {
            core::Point2D arcCenter;
            double arcRadius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (core::Polyline::arcFromBulge(node.point, nextNode.point, node.bulge, arcCenter, arcRadius, startAngle, sweep)) {
                if (std::abs(arcRadius - radius) > tol || arcCenter.distanceTo(center) > tol) {
                    return false;
                }
                const double midAngle = startAngle + sweep * 0.5;
                midPoint = core::Point2D(arcCenter.x + arcRadius * std::cos(midAngle),
                                         arcCenter.y + arcRadius * std::sin(midAngle));
            } else {
                midPoint = (node.point + nextNode.point) * 0.5;
            }
        } else if (node.outgoingSpan == core::SegmentType::Bezier || node.hasHandleOut || nextNode.hasHandleIn) {
            const auto p0 = node.point;
            const auto p1 = node.hasHandleOut ? node.handleOut : node.point;
            const auto p2 = nextNode.hasHandleIn ? nextNode.handleIn : nextNode.point;
            const auto p3 = nextNode.point;
            midPoint = (p0 + p1 * 3.0 + p2 * 3.0 + p3) * 0.125;
        } else {
            midPoint = (node.point + nextNode.point) * 0.5;
        }

        if (std::abs(midPoint.distanceTo(center) - radius) > tol) {
            return false;
        }
    }

    outCenter = center;
    outRadius = radius;
    return true;
}

std::vector<HoleTarget> CamEngine::extractHoles(
    const std::vector<core::Polyline>& vectors,
    const DrillingParams& params,
    const std::vector<postp::ToolpathPoint>& referencePlungePoints
) {
    std::vector<HoleTarget> holes;
    const double startZ = -params.startDepth;
    const double finishZ = -params.finishDepth;

    switch (params.centreMode) {
        case DrillCentreMode::CircularVectors: {
            for (const auto& poly : vectors) {
                core::Point2D center;
                double radius = 0.0;
                if (isCircularPolyline(poly, params.circleTolerance, center, radius)) {
                    holes.push_back({center, startZ, finishZ});
                }
            }
            break;
        }
        case DrillCentreMode::AllVectors: {
            for (const auto& poly : vectors) {
                const auto bbox = poly.boundingBox();
                if (bbox.isValid) {
                    holes.push_back({bbox.center(), startZ, finishZ});
                }
            }
            break;
        }
        case DrillCentreMode::AllNodes: {
            for (const auto& poly : vectors) {
                for (size_t i = 0; i < poly.pointCount(); ++i) {
                    holes.push_back({poly.pointAt(i), startZ, finishZ});
                }
            }
            break;
        }
        case DrillCentreMode::ToolpathPlunges: {
            for (size_t idx = 0; idx < referencePlungePoints.size(); ++idx) {
                const auto& pt = referencePlungePoints[idx];
                if (pt.motion != postp::MotionType::LinearFeed) continue;

                // A plunge point is where cutting begins after a rapid move,
                // or where the tool descends in Z at a fixed XY position.
                bool isPlunge = false;
                if (idx == 0) {
                    isPlunge = true;
                } else {
                    const auto& prevPt = referencePlungePoints[idx - 1];
                    if (prevPt.motion == postp::MotionType::Rapid) {
                        isPlunge = true;
                    } else if (std::hypot(prevPt.x - pt.x, prevPt.y - pt.y) < 1e-4 && pt.z < prevPt.z - 1e-4) {
                        isPlunge = true;
                    }
                }

                if (isPlunge && pt.z < params.safeZ - 1e-3) {
                    bool exists = false;
                    for (const auto& h : holes) {
                        if (std::hypot(h.position.x - pt.x, h.position.y - pt.y) < 0.1) {
                            exists = true;
                            break;
                        }
                    }
                    if (!exists) {
                        const double zTarget = pt.z + params.toolpathOffsetZ;
                        holes.push_back({core::Point2D(pt.x, pt.y), startZ, zTarget});
                    }
                }
            }
            break;
        }
    }

    return holes;
}

void CamEngine::sequenceHoles(
    std::vector<HoleTarget>& holes,
    const CutSequenceParams& seqParams
) {
    if (holes.size() <= 1) return;

    switch (seqParams.mode) {
        case CutSequenceMode::TextOrder:
            break;
        case CutSequenceMode::LeftToRight:
            sortBoustrophedon(holes, [](const HoleTarget& h) { return h.position; }, true, true, true);
            break;
        case CutSequenceMode::RightToLeft:
            sortBoustrophedon(holes, [](const HoleTarget& h) { return h.position; }, true, false, true);
            break;
        case CutSequenceMode::BottomToTop:
            sortBoustrophedon(holes, [](const HoleTarget& h) { return h.position; }, false, true, true);
            break;
        case CutSequenceMode::TopToBottom:
            sortBoustrophedon(holes, [](const HoleTarget& h) { return h.position; }, false, false, true);
            break;
        case CutSequenceMode::SpiralOut:
            sortSpiral(holes, [](const HoleTarget& h) { return h.position; }, true);
            break;
        case CutSequenceMode::SpiralIn:
            sortSpiral(holes, [](const HoleTarget& h) { return h.position; }, false);
            break;
        case CutSequenceMode::Manual: {
            if (seqParams.guidePoints.size() >= 2) {
                auto computeParam = [&](const core::Point2D& pt) -> double {
                    double bestDistSq = 1e18;
                    double bestS = 0.0;
                    double accumS = 0.0;
                    for (size_t i = 0; i + 1 < seqParams.guidePoints.size(); ++i) {
                        const auto& pA = seqParams.guidePoints[i];
                        const auto& pB = seqParams.guidePoints[i + 1];
                        const double segLen = std::hypot(pB.x - pA.x, pB.y - pA.y);
                        if (segLen < 1e-6) continue;
                        const double t = std::clamp(((pt.x - pA.x) * (pB.x - pA.x) + (pt.y - pA.y) * (pB.y - pA.y)) / (segLen * segLen), 0.0, 1.0);
                        const double px = pA.x + t * (pB.x - pA.x);
                        const double py = pA.y + t * (pB.y - pA.y);
                        const double dSq = (pt.x - px) * (pt.x - px) + (pt.y - py) * (pt.y - py);
                        if (dSq < bestDistSq) {
                            bestDistSq = dSq;
                            bestS = accumS + t * segLen;
                        }
                        accumS += segLen;
                    }
                    return bestS;
                };

                std::sort(holes.begin(), holes.end(), [&](const HoleTarget& a, const HoleTarget& b) {
                    return computeParam(a.position) < computeParam(b.position);
                });
                break;
            }
            [[fallthrough]];
        }
        case CutSequenceMode::Optimise: {
            std::vector<HoleTarget> unvisited = holes;
            holes.clear();
            core::Point2D currentPos(0.0, 0.0);

            while (!unvisited.empty()) {
                size_t bestIdx = 0;
                double bestDistSq = 1e18;

                for (size_t i = 0; i < unvisited.size(); ++i) {
                    const double dSq = unvisited[i].position.distanceToSq(currentPos);
                    if (dSq < bestDistSq) {
                        bestDistSq = dSq;
                        bestIdx = i;
                    }
                }

                currentPos = unvisited[bestIdx].position;
                holes.push_back(unvisited[bestIdx]);
                unvisited.erase(unvisited.begin() + bestIdx);
            }
            break;
        }
    }
}

std::vector<postp::ToolpathPoint> CamEngine::generateDrillingToolpath(
    const std::vector<core::Polyline>& vectors,
    const db::ToolDefinition& tool,
    const DrillingParams& params,
    const std::vector<postp::ToolpathPoint>& referencePlungePoints
) {
    std::vector<postp::ToolpathPoint> toolpath;

    auto holes = extractHoles(vectors, params, referencePlungePoints);
    if (holes.empty()) return toolpath;

    // Sequence the holes
    sequenceHoles(holes, params.sequence);

    const double plungeClearance = std::max(0.0, params.plungeClearance);
    const double plungeFeed = (params.plungeRate > 0.0) ? params.plungeRate : tool.plungeRate;
    const double retractionZ = (params.retractionZ > 0.0) ? params.retractionZ : 2.0;

    for (const auto& hole : holes) {
        const double hX = hole.position.x;
        const double hY = hole.position.y;
        const double hStartZ = hole.startZ;
        const double hFinishZ = hole.finishZ;

        // 1. Rapid G0 above hole at Safe Z
        postp::ToolpathPoint pSafe;
        pSafe.motion = postp::MotionType::Rapid;
        pSafe.x = hX;
        pSafe.y = hY;
        pSafe.z = params.safeZ;
        toolpath.push_back(pSafe);

        // 2. Rapid G0 down to plunge clearance
        const double zClearance = hStartZ + plungeClearance;
        postp::ToolpathPoint pClear;
        pClear.motion = postp::MotionType::Rapid;
        pClear.x = hX;
        pClear.y = hY;
        pClear.z = zClearance;
        toolpath.push_back(pClear);

        if (!params.usePeckDrilling) {
            // Single plunge G1 to finish depth
            postp::ToolpathPoint pCut;
            pCut.motion = postp::MotionType::LinearFeed;
            pCut.x = hX;
            pCut.y = hY;
            pCut.z = hFinishZ;
            pCut.feedRate = plungeFeed;
            toolpath.push_back(pCut);

            // Rapid retract G0 to Safe Z
            postp::ToolpathPoint pRetract;
            pRetract.motion = postp::MotionType::Rapid;
            pRetract.x = hX;
            pRetract.y = hY;
            pRetract.z = params.safeZ;
            toolpath.push_back(pRetract);
        } else {
            // Peck Drilling
            const double totalDepth = hStartZ - hFinishZ; // positive distance
            double step = (params.stepdown > 0.0) ? params.stepdown : tool.stepdown;
            if (step <= 1e-4) step = totalDepth;

            double currentZ = hStartZ;
            while (currentZ > hFinishZ + 1e-4) {
                double nextZ = currentZ - step;
                if (nextZ < hFinishZ) nextZ = hFinishZ;

                // Cutting feed to next depth
                postp::ToolpathPoint pPeck;
                pPeck.motion = postp::MotionType::LinearFeed;
                pPeck.x = hX;
                pPeck.y = hY;
                pPeck.z = nextZ;
                pPeck.feedRate = plungeFeed;
                toolpath.push_back(pPeck);

                currentZ = nextZ;

                if (currentZ > hFinishZ + 1e-4) {
                    // Retract G0 to Retraction Z to clear chips
                    postp::ToolpathPoint pChipClear;
                    pChipClear.motion = postp::MotionType::Rapid;
                    pChipClear.x = hX;
                    pChipClear.y = hY;
                    pChipClear.z = retractionZ;
                    toolpath.push_back(pChipClear);

                    // Rapid G0 back into hole up to Plunge Clearance above previous cut
                    const double rapidBackZ = currentZ + plungeClearance;
                    postp::ToolpathPoint pBack;
                    pBack.motion = postp::MotionType::Rapid;
                    pBack.x = hX;
                    pBack.y = hY;
                    pBack.z = rapidBackZ;
                    toolpath.push_back(pBack);
                } else {
                    // Reached finish depth: final rapid retract G0 to Safe Z
                    postp::ToolpathPoint pFinalRetract;
                    pFinalRetract.motion = postp::MotionType::Rapid;
                    pFinalRetract.x = hX;
                    pFinalRetract.y = hY;
                    pFinalRetract.z = params.safeZ;
                    toolpath.push_back(pFinalRetract);
                }
            }
        }
    }

    // Final rapid back to Home Position
    postp::ToolpathPoint pHomeEnd;
    pHomeEnd.motion = postp::MotionType::Rapid;
    pHomeEnd.x = params.homeX;
    pHomeEnd.y = params.homeY;
    pHomeEnd.z = params.homeZ;
    toolpath.push_back(pHomeEnd);

    return toolpath;
}

// ---------------------------------------------------------------------------
// 8. 3D Z-Level Roughing (Horizontal Slices with Model Protection Allowance)
// ---------------------------------------------------------------------------

std::vector<postp::ToolpathPoint> CamEngine::generateZLevelRoughingToolpath(
    const relief::HeightfieldMatrix& relief,
    const db::ToolDefinition& tool,
    const ZLevelRoughingParams& params,
    const std::vector<core::Polyline>& boundaryVectors
) {
    std::vector<postp::ToolpathPoint> toolpath;
    if (relief.empty() || tool.diameter <= 0.0) return toolpath;
    if (params.cancellationCheck && params.cancellationCheck()) return toolpath;

    const double allowance = std::max(0.0, params.machiningAllowance);
    const double stepdown = (params.stepdown > 0.0)
        ? params.stepdown
        : ((tool.stepdown > 0.0) ? tool.stepdown : 3.0);
    const double stepover = (params.stepover > 0.0)
        ? params.stepover
        : ((tool.stepover > 0.0) ? tool.stepover : tool.diameter * 0.4);

    const double originOffX = params.modelOriginOffset.x;
    const double originOffY = params.modelOriginOffset.y;
    const double physW = relief.physicalWidth();
    const double physH = relief.physicalHeight();
    const double worldMinX = originOffX;
    const double worldMinY = originOffY;
    const double worldMaxX = originOffX + physW;
    const double worldMaxY = originOffY + physH;

    const double relMinZ = static_cast<double>(relief.minZ());
    const double relMaxZ = static_cast<double>(relief.maxZ());

    auto mapReliefZToWorld = [&](double h) -> double {
        if (params.zZeroPosition == core::ZZeroPosition::Top) {
            // Z=0 is Stock Top. Feature crest is at -modelTopOffset.
            return -params.modelTopOffset - (relMaxZ - h);
        } else if (params.zZeroPosition == core::ZZeroPosition::Bottom) {
            // Z=0 is Machine Bed/Stock Bottom. Feature bottom is at modelBottomOffset.
            return params.modelBottomOffset + (h - relMinZ);
        } else {
            return h;
        }
    };

    // 1. Determine Outer Machining Area (Clipper2 PathsD in World Coordinates)
    PathsD outerBounds;
    const PathD reliefRect = {
        PointD(worldMinX, worldMinY),
        PointD(worldMaxX, worldMinY),
        PointD(worldMaxX, worldMaxY),
        PointD(worldMinX, worldMaxY)
    };

    if (params.area == ReliefMachiningArea::SelectedVectors && !boundaryVectors.empty()) {
        for (const auto& poly : boundaryVectors) {
            PathD p = polylineToPathD(poly);
            if (!p.empty()) {
                if (!IsPositive(p)) std::reverse(p.begin(), p.end());
                outerBounds.push_back(p);
            }
        }
        if (outerBounds.empty()) {
            outerBounds.push_back(reliefRect);
        }
    } else if (params.area == ReliefMachiningArea::AutomaticBoundary) {
        PathsD sil = extractReliefSilhouette(
            relief, originOffX, originOffY, relMinZ + 1e-3, std::max(0.05, params.tolerance * 2.0));
        if (!sil.empty()) {
            sil = Clipper2Lib::InflatePaths(sil, tool.diameter * 0.5 + allowance, JoinType::Round, EndType::Polygon);
            outerBounds = Clipper2Lib::Intersect(sil, PathsD{reliefRect}, FillRule::NonZero);
        }
        if (outerBounds.empty()) {
            outerBounds.push_back(reliefRect);
        }
    } else {
        outerBounds.push_back(reliefRect);
    }

    // Apply area offset if configured
    if (std::abs(params.areaOffset) > 1e-4) {
        outerBounds = Clipper2Lib::InflatePaths(outerBounds, params.areaOffset, JoinType::Miter, EndType::Polygon);
    }

    if (outerBounds.empty()) return toolpath;

    // 2. Compute Horizontal Slice Depths Z_k
    double startZ = params.startZ;
    double lastZ = params.lastZ;

    if (params.useModelLimits) {
        if (params.zZeroPosition == core::ZZeroPosition::Top) {
            startZ = -params.modelTopOffset;
            lastZ = -params.modelTopOffset - (relMaxZ - relMinZ) + allowance;
        } else if (params.zZeroPosition == core::ZZeroPosition::Bottom) {
            startZ = params.modelBottomOffset + (relMaxZ - relMinZ);
            lastZ = params.modelBottomOffset + allowance;
        } else {
            startZ = relMaxZ;
            lastZ = relMinZ + allowance;
        }
    }

    if (startZ < lastZ) {
        std::swap(startZ, lastZ);
    }

    std::vector<double> sliceDepths;
    double curZ = startZ - stepdown;
    while (curZ > lastZ + 1e-4) {
        sliceDepths.push_back(curZ);
        curZ -= stepdown;
    }
    // Final bottom pass at lastZ
    if (sliceDepths.empty() || sliceDepths.back() > lastZ + 1e-4) {
        sliceDepths.push_back(lastZ);
    }

    // Convert outerBounds to core::Polyline list for pocketing engine
    std::vector<core::Polyline> outerBoundPolys;
    outerBoundPolys.reserve(outerBounds.size());
    for (const auto& p : outerBounds) {
        core::Polyline poly;
        for (const auto& pt : p) {
            poly.addPoint(core::Point2D(pt.x, pt.y));
        }
        poly.setClosed(true);
        outerBoundPolys.push_back(poly);
    }

    // 3. Grid metrics for thresholding
    const int W = relief.width();
    const int H = relief.height();
    const int sampleNX = std::clamp(W, 40, 300);
    const int sampleNY = std::clamp(H, 40, 300);
    const double stepX = physW / static_cast<double>(sampleNX);
    const double stepY = physH / static_cast<double>(sampleNY);

    // 4. Process Each Horizontal Slice Z_k
    for (size_t sIdx = 0; sIdx < sliceDepths.size(); ++sIdx) {
        if (params.cancellationCheck && params.cancellationCheck()) return {};

        const double sliceZ = sliceDepths[sIdx];
        const double thresholdZ = sliceZ - allowance;

        // Extract model regions projecting above thresholdZ
        PathsD solidRects;
        for (int iy = 0; iy < sampleNY; ++iy) {
            const double py = (iy + 0.5) * stepY;
            int startX = -1;

            for (int ix = 0; ix < sampleNX; ++ix) {
                const double px = (ix + 0.5) * stepX;
                const float localZ = relief.getPhysical(px, py);
                const double worldZ = mapReliefZToWorld(static_cast<double>(localZ));
                const bool isSolid = (worldZ > thresholdZ);

                if (isSolid) {
                    if (startX < 0) startX = ix;
                } else {
                    if (startX >= 0) {
                        const double x0 = worldMinX + startX * stepX;
                        const double x1 = worldMinX + ix * stepX;
                        const double y0 = worldMinY + iy * stepY;
                        const double y1 = worldMinY + (iy + 1) * stepY;
                        solidRects.push_back(PathD{
                            PointD(x0, y0), PointD(x1, y0),
                            PointD(x1, y1), PointD(x0, y1)
                        });
                        startX = -1;
                    }
                }
            }

            if (startX >= 0) {
                const double x0 = worldMinX + startX * stepX;
                const double x1 = worldMinX + sampleNX * stepX;
                const double y0 = worldMinY + iy * stepY;
                const double y1 = worldMinY + (iy + 1) * stepY;
                solidRects.push_back(PathD{
                    PointD(x0, y0), PointD(x1, y0),
                    PointD(x1, y1), PointD(x0, y1)
                });
            }
        }

        PathsD islands;
        if (!solidRects.empty()) {
            islands = Clipper2Lib::Union(solidRects, FillRule::NonZero);
            islands = Clipper2Lib::SimplifyPaths(islands, std::max(0.01, params.tolerance));

            if (allowance > 1e-4) {
                islands = Clipper2Lib::InflatePaths(islands, allowance, JoinType::Round, EndType::Polygon);
            }
        }

        // Convert islands to core::Polyline
        std::vector<core::Polyline> islandPolys;
        islandPolys.reserve(islands.size());
        for (const auto& ip : islands) {
            core::Polyline poly;
            for (const auto& pt : ip) {
                poly.addPoint(core::Point2D(pt.x, pt.y));
            }
            poly.setClosed(true);
            islandPolys.push_back(poly);
        }

        // Configure single-slice PocketParams
        PocketParams pocketParams;
        pocketParams.strategy = (params.strategy == RoughingStrategy::Offset)
            ? PocketStrategy::Offset
            : PocketStrategy::Raster;
        pocketParams.direction = params.cutDirection;
        pocketParams.startPoint = params.startPoint;
        pocketParams.rasterAngle = params.rasterAngle;

        // Force exactly 1 pass at sliceZ
        pocketParams.startDepth = sliceZ + stepdown;
        pocketParams.targetDepth = sliceZ;
        pocketParams.stepdown = stepdown;
        pocketParams.stepoverDistance = stepover;
        pocketParams.stepoverPercent = (tool.diameter > 0.0) ? (stepover / tool.diameter * 100.0) : 40.0;
        pocketParams.allowance = 0.0; // allowance already applied to islands

        pocketParams.safeZ = params.safeZ;
        pocketParams.homeX = params.homeX;
        pocketParams.homeY = params.homeY;
        pocketParams.homeZ = params.homeZ;
        pocketParams.feedRate = params.feedRate;
        pocketParams.plungeRate = params.plungeRate;
        pocketParams.spindleSpeed = params.spindleSpeed;
        pocketParams.toolNumber = params.toolNumber;
        pocketParams.tolerance = params.tolerance;

        // Ramping
        pocketParams.addRamping = params.addRamping;
        pocketParams.ramp.enabled = params.addRamping;
        pocketParams.ramp.maxAngle = params.rampAngle;

        // Profile pass configuration for Raster
        if (params.strategy == RoughingStrategy::Raster) {
            if (params.profilePass == RoughingProfilePass::None) {
                pocketParams.profilePass = false;
            } else if (params.profilePass == RoughingProfilePass::Last) {
                pocketParams.profilePass = true;
            } else if (params.profilePass == RoughingProfilePass::First) {
                pocketParams.profilePass = false; // handled below
            }
        } else {
            pocketParams.profilePass = false;
        }

        // If Profile Pass First requested: generate outer/island profile pass first
        if (params.strategy == RoughingStrategy::Raster && params.profilePass == RoughingProfilePass::First) {
            PocketParams profParams = pocketParams;
            profParams.strategy = PocketStrategy::Offset;
            profParams.profilePass = true;
            auto profPts = generatePocketToolpath(outerBoundPolys, islandPolys, tool, profParams);
            for (const auto& pt : profPts) {
                if (pt.motion != postp::MotionType::Rapid || pt.z > params.safeZ - 1e-4) {
                    toolpath.push_back(pt);
                }
            }
        }

        // Generate slice clearing toolpath
        auto slicePts = generatePocketToolpath(outerBoundPolys, islandPolys, tool, pocketParams);
        for (const auto& pt : slicePts) {
            toolpath.push_back(pt);
        }
    }

    // Return to home position at end of toolpath
    postp::ToolpathPoint pHomeEnd;
    pHomeEnd.motion = postp::MotionType::Rapid;
    pHomeEnd.x = params.homeX;
    pHomeEnd.y = params.homeY;
    pHomeEnd.z = params.homeZ;
    toolpath.push_back(pHomeEnd);

    return toolpath;
}

// ---------------------------------------------------------------------------
// 9. 3D Feature Machining (Positive / Negative / Centerline on 3D Relief)
// ---------------------------------------------------------------------------

namespace {

static std::vector<double> buildFeatureZLevels(const FeatureMachiningParams& params, double toolStepdown) {
    const double totalDepth = std::max(0.0, params.featureSize);
    if (totalDepth <= 1e-6) {
        return {0.0};
    }

    std::vector<double> levels;
    if (params.multipleZPasses) {
        for (double d : params.zPassDepths) {
            if (d > 1e-5 && d <= totalDepth + 1e-4) {
                levels.push_back(std::min(d, totalDepth));
            }
        }
        std::sort(levels.begin(), levels.end());
        levels.erase(std::unique(levels.begin(), levels.end(), [](double a, double b) {
            return std::abs(a - b) < 1e-4;
        }), levels.end());

        if (levels.empty()) {
            const double step = (toolStepdown > 1e-4) ? toolStepdown : totalDepth;
            const int n = std::max(1, static_cast<int>(std::ceil(totalDepth / step)));
            for (int i = 1; i <= n; ++i) {
                levels.push_back(totalDepth * static_cast<double>(i) / static_cast<double>(n));
            }
        }
    } else {
        levels.push_back(totalDepth);
    }
    return levels;
}

static void computeFeatureToolGeometry(
    const db::ToolDefinition& tool,
    double& outTipRadius,
    double& outTanHalfAngle
) {
    const double toolRadius = std::max(0.05, tool.diameter * 0.5);
    if (tool.type == db::ToolType::VBit || tool.type == db::ToolType::Engraving) {
        const double vAngleDeg = (tool.vAngle > 0.0) ? tool.vAngle : 60.0;
        const double alphaRad = std::clamp(vAngleDeg * 0.5, 0.1, 89.0) * (std::numbers::pi / 180.0);
        outTanHalfAngle = std::tan(alphaRad);
        outTipRadius = std::clamp(tool.effectiveTipDiameter() * 0.5, 0.0, toolRadius);
    } else if (tool.type == db::ToolType::TaperedBallNose) {
        const double taperDeg = (tool.vAngle > 0.0) ? tool.vAngle : 5.0;
        const double alphaRad = std::clamp(taperDeg, 0.1, 89.0) * (std::numbers::pi / 180.0);
        outTanHalfAngle = std::tan(alphaRad);
        outTipRadius = (tool.cornerRadius > 0.0) ? std::min(tool.cornerRadius, toolRadius) : std::min(0.5, toolRadius);
    } else {
        outTanHalfAngle = 0.0;
        outTipRadius = toolRadius;
    }
}

static void orientFeatureLoop(PathD& path, PocketDirection dir, bool isIslandOrBoss) {
    if (path.size() < 3) return;
    // Climb milling: outer cavity = CCW (IsPositive true), boss/island = CW (IsPositive false).
    const bool wantPositive = (dir == PocketDirection::Climb) ? !isIslandOrBoss : isIslandOrBoss;
    if (Clipper2Lib::IsPositive(path) != wantPositive) {
        std::reverse(path.begin(), path.end());
    }
}

static std::vector<PointD> extractSharpCadVertices(const std::vector<core::Polyline>& vectors) {
    std::vector<PointD> sharpPts;
    for (const auto& poly : vectors) {
        if (!poly.isClosed() || poly.pointCount() < 3) continue;
        const size_t n = poly.pointCount();
        for (size_t i = 0; i < n; ++i) {
            const auto& prev = poly.nodeAt((i + n - 1) % n);
            const auto& curr = poly.nodeAt(i);
            const auto& next = poly.nodeAt((i + 1) % n);

            // Smooth tangent handles (C1 Bézier) must never trigger corner sharpening
            if (curr.hasHandleIn && curr.hasHandleOut) {
                const double ix = curr.point.x - curr.handleIn.x;
                const double iy = curr.point.y - curr.handleIn.y;
                const double ox = curr.handleOut.x - curr.point.x;
                const double oy = curr.handleOut.y - curr.point.y;
                const double li = std::hypot(ix, iy);
                const double lo = std::hypot(ox, oy);
                if (li > 1e-6 && lo > 1e-6 && ((ix * ox + iy * oy) / (li * lo)) > 0.985) {
                    continue;
                }
            }

            const double dx1 = curr.point.x - prev.point.x;
            const double dy1 = curr.point.y - prev.point.y;
            const double dx2 = next.point.x - curr.point.x;
            const double dy2 = next.point.y - curr.point.y;
            const double l1 = std::hypot(dx1, dy1);
            const double l2 = std::hypot(dx2, dy2);
            if (l1 > 1e-6 && l2 > 1e-6) {
                const double cosTheta = (dx1 * dx2 + dy1 * dy2) / (l1 * l2);
                if (cosTheta < 0.985) {
                    sharpPts.emplace_back(curr.point.x, curr.point.y);
                }
            }
        }
    }
    return sharpPts;
}

static bool isPointInsideAnyPath(const PointD& pt, const PathsD& paths) {
    for (const auto& p : paths) {
        if (p.size() >= 3 && Clipper2Lib::PointInPolygon(pt, p) != Clipper2Lib::PointInPolygonResult::IsOutside) {
            return true;
        }
    }
    return false;
}

} // namespace

std::vector<postp::ToolpathPoint> CamEngine::generateFeatureMachiningToolpath(
    const relief::HeightfieldMatrix& relief,
    const std::vector<core::Polyline>& vectors,
    const db::ToolDefinition& tool,
    const FeatureMachiningParams& params
) {
    std::vector<postp::ToolpathPoint> toolpath;
    if (vectors.empty() || tool.diameter <= 0.0) return toolpath;
    if (params.cancellationCheck && params.cancellationCheck()) return toolpath;

    const double toolRadius = std::max(0.05, tool.diameter * 0.5);
    const double totalDepth = std::max(0.0, params.featureSize);
    const double tol = std::max(1e-4, params.tolerance);
    const double feedRate = (params.feedRate > 0.0) ? params.feedRate : ((tool.feedRate > 0.0) ? tool.feedRate : 1800.0);
    const double plungeRate = (params.plungeRate > 0.0) ? params.plungeRate : ((tool.plungeRate > 0.0) ? tool.plungeRate : 600.0);
    const double stepover = (params.stepover > 0.0)
        ? params.stepover
        : ((tool.stepover > 0.0) ? tool.stepover : std::max(0.2, tool.diameter * 0.4));

    const ReliefDropCutterEvaluator evaluator(
        relief, tool, params.modelOriginOffset, params.zZeroPosition,
        params.modelTopOffset, params.modelBottomOffset, 0.0);

    const bool useDropCutter = (params.projectionMode == FeatureReliefProjection::DropTool);
    auto evaluateSurfaceZ = [&](double wx, double wy) -> double {
        return useDropCutter ? evaluator.evaluateDropCutterZ(wx, wy) : evaluator.evaluatePointZ(wx, wy);
    };

    const double sampleStep = relief.empty()
        ? 1e9
        : std::clamp(std::max(tol * 8.0, std::min(relief.deltaX(), relief.deltaY())), 0.15, 0.75);

    double tipRadius = toolRadius;
    double tanHalfAngle = 0.0;
    computeFeatureToolGeometry(tool, tipRadius, tanHalfAngle);

    const std::vector<double> zLevels = buildFeatureZLevels(params, tool.stepdown);

    std::vector<core::Polyline> orderedVectors = sequenceContours(vectors, params.sequence);
    const double maxStayDist = std::max(tool.diameter * 2.0, stepover * 4.0);

    auto appendSafeRetract = [&]() {
        if (!toolpath.empty()) {
            const auto& back = toolpath.back();
            if (back.z < params.safeZ - 1e-4) {
                postp::ToolpathPoint pRet;
                pRet.motion = postp::MotionType::Rapid;
                pRet.x = back.x;
                pRet.y = back.y;
                pRet.z = params.safeZ;
                toolpath.push_back(pRet);
            }
        }
    };

    auto isLinkInsideAllowedRegion = [&](const PointD& fromPt, const PointD& toPt, const PathsD& allowedRegion) -> bool {
        const double linkDist = std::hypot(toPt.x - fromPt.x, toPt.y - fromPt.y);
        if (linkDist <= 1e-4) return true;
        if (linkDist > maxStayDist) return false;
        if (allowedRegion.empty()) return false;

        PathD testLink;
        testLink.push_back(fromPt);
        testLink.push_back(toPt);

        ClipperD linkChecker(6);
        linkChecker.AddOpenSubject({testLink});
        linkChecker.AddClip(allowedRegion);
        PathsD clippedOpen, clippedClosed;
        linkChecker.Execute(Clipper2Lib::ClipType::Intersection, FillRule::NonZero, clippedClosed, clippedOpen);

        double insideLen = 0.0;
        for (const auto& sp : clippedOpen) {
            for (size_t k = 1; k < sp.size(); ++k) {
                insideLen += std::hypot(sp[k].x - sp[k - 1].x, sp[k].y - sp[k - 1].y);
            }
        }
        return (insideLen >= linkDist * 0.99);
    };

    auto emitDrapedSequence = [&](
        const PathD& rawPath,
        bool isClosed,
        double zDepth,
        double overcutDist,
        bool enableCornerSharpen,
        bool isFinalDepth,
        const std::vector<PointD>& sharpCadPts,
        double maxSharpenDist,
        const PathsD& forbiddenZones,
        bool stayDownFromPrev = false
    ) {
        if (rawPath.size() < 2) return;
        if (params.cancellationCheck && params.cancellationCheck()) return;

        // Build closed or open vertex sequence with optional seam overcut
        PathD seq = rawPath;
        if (isClosed) {
            if (std::hypot(seq.front().x - seq.back().x, seq.front().y - seq.back().y) > 1e-5) {
                seq.push_back(seq.front());
            }
            if (overcutDist > 1e-4 && seq.size() >= 2) {
                double rem = overcutDist;
                for (size_t i = 0; i + 1 < rawPath.size() && rem > 1e-5; ++i) {
                    const PointD& a = rawPath[i];
                    const PointD& b = rawPath[(i + 1) % rawPath.size()];
                    const double segLen = std::hypot(b.x - a.x, b.y - a.y);
                    if (segLen <= 1e-6) continue;
                    if (segLen <= rem) {
                        seq.push_back(b);
                        rem -= segLen;
                    } else {
                        const double t = rem / segLen;
                        seq.emplace_back(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t);
                        rem = 0.0;
                    }
                }
            }
        }

        // Pre-match sharp CAD corners to closest vertex indices in rawPath when corner sharpening is active
        std::vector<std::pair<size_t, PointD>> sharpMatches;
        if (enableCornerSharpen && isClosed && tanHalfAngle > 1e-4 && !sharpCadPts.empty() && maxSharpenDist > 1e-4) {
            for (const auto& cadPt : sharpCadPts) {
                size_t bestIdx = rawPath.size();
                double bestDist = maxSharpenDist;
                for (size_t i = 0; i < rawPath.size(); ++i) {
                    const double d = std::hypot(rawPath[i].x - cadPt.x, rawPath[i].y - cadPt.y);
                    if (d < bestDist) {
                        bestDist = d;
                        bestIdx = i;
                    }
                }
                if (bestIdx < rawPath.size()) {
                    sharpMatches.emplace_back(bestIdx, cadPt);
                }
            }
        }

        auto appendSampledSegment = [&](std::vector<postp::ToolpathPoint>& segPts, const PointD& a, const PointD& b) {
            const double dist = std::hypot(b.x - a.x, b.y - a.y);
            const int nSub = (sampleStep < 1e8 && dist > sampleStep)
                ? std::max(1, static_cast<int>(std::ceil(dist / sampleStep)))
                : 1;
            for (int s = 1; s <= nSub; ++s) {
                const double t = static_cast<double>(s) / static_cast<double>(nSub);
                const double x = a.x + (b.x - a.x) * t;
                const double y = a.y + (b.y - a.y) * t;
                postp::ToolpathPoint pt;
                pt.motion = postp::MotionType::LinearFeed;
                pt.x = x;
                pt.y = y;
                pt.z = evaluateSurfaceZ(x, y) - zDepth;
                pt.feedRate = feedRate;
                segPts.push_back(pt);
            }
        };

        const PointD& p0 = seq.front();
        const double z0 = evaluateSurfaceZ(p0.x, p0.y) - zDepth;

        std::vector<postp::ToolpathPoint> cutPts;
        cutPts.reserve(seq.size() * 2 + 2);

        if (stayDownFromPrev && !toolpath.empty()) {
            const auto& prev = toolpath.back();
            const double linkDist = std::hypot(p0.x - prev.x, p0.y - prev.y);
            if (linkDist > 0.02) {
                std::vector<postp::ToolpathPoint> linkPts;
                linkPts.push_back(prev);
                appendSampledSegment(linkPts, PointD(prev.x, prev.y), p0);
                if (linkPts.size() > 2 && !relief.empty()) {
                    filterCollinearPoints3D(linkPts, tol);
                }
                for (size_t i = 1; i < linkPts.size(); ++i) {
                    toolpath.push_back(linkPts[i]);
                }
            } else if (std::abs(z0 - prev.z) > 1e-4) {
                postp::ToolpathPoint pPlunge;
                pPlunge.motion = postp::MotionType::LinearFeed;
                pPlunge.x = p0.x;
                pPlunge.y = p0.y;
                pPlunge.z = z0;
                pPlunge.feedRate = plungeRate;
                toolpath.push_back(pPlunge);
            }
            cutPts.push_back(toolpath.back());
        } else {
            appendSafeRetract();

            postp::ToolpathPoint pApproach;
            pApproach.motion = postp::MotionType::Rapid;
            pApproach.x = p0.x;
            pApproach.y = p0.y;
            pApproach.z = params.safeZ;
            toolpath.push_back(pApproach);

            postp::ToolpathPoint pPlunge;
            pPlunge.motion = postp::MotionType::LinearFeed;
            pPlunge.x = p0.x;
            pPlunge.y = p0.y;
            pPlunge.z = z0;
            pPlunge.feedRate = plungeRate;
            toolpath.push_back(pPlunge);
            cutPts.push_back(pPlunge);
        }

        auto tryEmitCornerSharpen = [&](size_t seqIdx) {
            if (sharpMatches.empty() || seqIdx >= rawPath.size()) return;
            for (const auto& [matchIdx, cadPt] : sharpMatches) {
                if (matchIdx != seqIdx) continue;
                const PointD& pCorner = rawPath[matchIdx];
                const double dCorner = std::hypot(cadPt.x - pCorner.x, cadPt.y - pCorner.y);
                if (dCorner < 1e-4) continue;

                const double ux = (cadPt.x - pCorner.x) / dCorner;
                const double uy = (cadPt.y - pCorner.y) / dCorner;

                if (params.sharpenTop && zDepth > 1e-4) {
                    const double pullBack = std::min(dCorner * 0.9, std::max(0.0, params.allowance));
                    const PointD target(cadPt.x - ux * pullBack, cadPt.y - uy * pullBack);
                    const PointD mid(0.5 * (pCorner.x + target.x), 0.5 * (pCorner.y + target.y));
                    if (!isPointInsideAnyPath(mid, forbiddenZones) && !isPointInsideAnyPath(target, forbiddenZones)) {
                        postp::ToolpathPoint pUp;
                        pUp.motion = postp::MotionType::LinearFeed;
                        pUp.x = target.x;
                        pUp.y = target.y;
                        pUp.z = evaluateSurfaceZ(target.x, target.y);
                        pUp.feedRate = feedRate;
                        cutPts.push_back(pUp);

                        postp::ToolpathPoint pBack;
                        pBack.motion = postp::MotionType::LinearFeed;
                        pBack.x = pCorner.x;
                        pBack.y = pCorner.y;
                        pBack.z = evaluateSurfaceZ(pCorner.x, pCorner.y) - zDepth;
                        pBack.feedRate = feedRate;
                        cutPts.push_back(pBack);
                    }
                }
                if (params.sharpenBase && isFinalDepth && tipRadius > 1e-4) {
                    const double ext = std::min(tipRadius, dCorner * 0.5);
                    const PointD target(pCorner.x + ux * ext, pCorner.y + uy * ext);
                    if (!isPointInsideAnyPath(target, forbiddenZones)) {
                        postp::ToolpathPoint pExt;
                        pExt.motion = postp::MotionType::LinearFeed;
                        pExt.x = target.x;
                        pExt.y = target.y;
                        pExt.z = evaluateSurfaceZ(target.x, target.y) - zDepth;
                        pExt.feedRate = feedRate;
                        cutPts.push_back(pExt);

                        postp::ToolpathPoint pBack;
                        pBack.motion = postp::MotionType::LinearFeed;
                        pBack.x = pCorner.x;
                        pBack.y = pCorner.y;
                        pBack.z = evaluateSurfaceZ(pCorner.x, pCorner.y) - zDepth;
                        pBack.feedRate = feedRate;
                        cutPts.push_back(pBack);
                    }
                }
            }
        };

        tryEmitCornerSharpen(0);
        for (size_t i = 0; i + 1 < seq.size(); ++i) {
            appendSampledSegment(cutPts, seq[i], seq[i + 1]);
            tryEmitCornerSharpen(i + 1);
        }

        if (cutPts.size() > 2 && !relief.empty()) {
            filterCollinearPoints3D(cutPts, tol);
        }
        // Keep starting point once; append rest of cutPts
        for (size_t i = 1; i < cutPts.size(); ++i) {
            toolpath.push_back(cutPts[i]);
        }
    };

    // -----------------------------------------------------------------------
    // Mode 1: Centerline Feature (open & closed vectors with Cut Sequence & Stay-Down Zig-Zag)
    // -----------------------------------------------------------------------
    if (params.featureType == FeatureType::Centerline) {
        std::optional<PointD> lastEndpoint;
        for (const auto& poly : orderedVectors) {
            if (params.cancellationCheck && params.cancellationCheck()) return {};
            PathD basePath = polylineToPathD(poly);
            if (basePath.size() < 2) continue;

            if (!poly.isClosed() && !params.sequence.lockStartPoints && lastEndpoint.has_value()) {
                const double dFront = std::hypot(basePath.front().x - lastEndpoint->x, basePath.front().y - lastEndpoint->y);
                const double dBack  = std::hypot(basePath.back().x - lastEndpoint->x, basePath.back().y - lastEndpoint->y);
                if (dBack < dFront) {
                    std::reverse(basePath.begin(), basePath.end());
                }
            } else if (params.cutDirection == PocketDirection::Conventional) {
                std::reverse(basePath.begin(), basePath.end());
            }

            for (size_t zIdx = 0; zIdx < zLevels.size(); ++zIdx) {
                const bool isFinal = (zIdx + 1 == zLevels.size());
                PathD passPath = basePath;
                if (!poly.isClosed() && params.stayDown && (zIdx % 2 == 1)) {
                    // Zig-Zag inside the same open slot (e.g. fretboard fret slots)
                    std::reverse(passPath.begin(), passPath.end());
                }

                bool stayHere = false;
                if (params.stayDown && !toolpath.empty()) {
                    if (zIdx > 0) {
                        stayHere = true;
                    } else if (lastEndpoint.has_value()) {
                        const double gap = std::hypot(passPath.front().x - lastEndpoint->x, passPath.front().y - lastEndpoint->y);
                        stayHere = (gap <= 0.02);
                    }
                }

                emitDrapedSequence(passPath, poly.isClosed(), zLevels[zIdx], 0.0, false, isFinal, {}, 0.0, {}, stayHere);
                if (!toolpath.empty()) {
                    lastEndpoint = PointD(toolpath.back().x, toolpath.back().y);
                }
            }
        }
        if (!toolpath.empty()) {
            appendSafeRetract();
            postp::ToolpathPoint pHomeEnd;
            pHomeEnd.motion = postp::MotionType::Rapid;
            pHomeEnd.x = params.homeX;
            pHomeEnd.y = params.homeY;
            pHomeEnd.z = params.homeZ;
            toolpath.push_back(pHomeEnd);
        }
        return toolpath;
    }

    // -----------------------------------------------------------------------
    // Closed Vector Hierarchy via Clipper2 PolyTreeD (Negative & Positive)
    // -----------------------------------------------------------------------
    PathsD closedInputs;
    for (const auto& poly : orderedVectors) {
        if (poly.pointCount() < 3) continue;
        PathD p = polylineToPathD(poly);
        if (p.size() < 3) continue;
        if (!Clipper2Lib::IsPositive(p)) std::reverse(p.begin(), p.end());
        closedInputs.push_back(p);
    }
    if (closedInputs.empty()) return toolpath;

    PolyTreeD tree;
    ClipperD clipper(6);
    clipper.AddSubject(closedInputs);
    clipper.Execute(Clipper2Lib::ClipType::Union, FillRule::EvenOdd, tree);

    auto collectDepth = [](const PolyTreeD& root, int targetDepth, auto& selfRef,
                           const PolyPathD* node, int curDepth, PathsD& out) -> void {
        if (!node) return;
        if (curDepth == targetDepth && node->Polygon().size() >= 3) {
            out.push_back(node->Polygon());
        }
        for (size_t i = 0; i < node->Count(); ++i) {
            selfRef(root, targetDepth, selfRef, node->Child(i), curDepth + 1, out);
        }
    };

    const std::vector<PointD> sharpCadPts = extractSharpCadVertices(orderedVectors);

    auto emitRoughingOffset = [&](const PathsD& freeRegion, double zDepth, const PathsD& allowedStayDownArea) {
        if (freeRegion.empty()) return;
        std::vector<PathsD> ringsByLevel;
        PathsD current = Clipper2Lib::InflatePaths(freeRegion, -stepover, JoinType::Round, EndType::Polygon);
        int guard = 0;
        while (!current.empty() && guard++ < 500) {
            if (params.cancellationCheck && params.cancellationCheck()) return;
            ringsByLevel.push_back(current);
            current = Clipper2Lib::InflatePaths(current, -stepover, JoinType::Round, EndType::Polygon);
        }
        // Emit concentric clearing passes from innermost core outward with topological Stay-Down
        for (auto it = ringsByLevel.rbegin(); it != ringsByLevel.rend(); ++it) {
            for (PathD loop : *it) {
                if (loop.size() < 2) continue;
                orientFeatureLoop(loop, params.cutDirection, false);
                bool stayHere = false;
                if (params.stayDown && !toolpath.empty() && toolpath.back().z < params.safeZ - 1e-4) {
                    const PointD prevPt(toolpath.back().x, toolpath.back().y);
                    // Rotate closed loop start to closest vertex to prevPt to minimize link length
                    size_t bestV = 0;
                    double bestD = std::numeric_limits<double>::max();
                    for (size_t v = 0; v < loop.size(); ++v) {
                        const double d = std::hypot(loop[v].x - prevPt.x, loop[v].y - prevPt.y);
                        if (d < bestD) { bestD = d; bestV = v; }
                    }
                    if (bestV > 0) {
                        std::rotate(loop.begin(), loop.begin() + static_cast<ptrdiff_t>(bestV), loop.end());
                    }
                    stayHere = isLinkInsideAllowedRegion(prevPt, loop.front(), allowedStayDownArea);
                }
                emitDrapedSequence(loop, true, zDepth, 0.0, false, false, {}, 0.0, {}, stayHere);
            }
        }
    };

    auto emitRoughingRaster = [&](const PathsD& freeRegion, double zDepth, const PathsD& allowedStayDownArea) {
        if (freeRegion.empty()) return;
        const double angRad = params.rasterAngle * std::numbers::pi / 180.0;
        const double cosA = std::cos(angRad);
        const double sinA = std::sin(angRad);

        auto rotatePath = [](const PathD& p, double c, double s) {
            PathD out;
            out.reserve(p.size());
            for (const auto& pt : p) {
                out.emplace_back(pt.x * c - pt.y * s, pt.x * s + pt.y * c);
            }
            return out;
        };

        PathsD rotRegion;
        rotRegion.reserve(freeRegion.size());
        for (const auto& p : freeRegion) {
            rotRegion.push_back(rotatePath(p, cosA, -sinA));
        }

        const RectD bounds = Clipper2Lib::GetBounds(rotRegion);
        if (bounds.Width() <= 1e-4 || bounds.Height() <= 1e-4) return;

        PathsD scanlines;
        const double yStart = bounds.top + stepover * 0.5;
        const double yEnd = bounds.bottom;
        const double xMin = bounds.left - 1.0;
        const double xMax = bounds.right + 1.0;

        int rowIdx = 0;
        for (double y = yStart; y <= yEnd; y += stepover, ++rowIdx) {
            if (params.cancellationCheck && params.cancellationCheck()) return;
            PathD line;
            if (rowIdx % 2 == 0) {
                line.emplace_back(xMin, y);
                line.emplace_back(xMax, y);
            } else {
                line.emplace_back(xMax, y);
                line.emplace_back(xMin, y);
            }
            scanlines.push_back(std::move(line));
        }
        if (scanlines.empty()) return;

        ClipperD clip(6);
        clip.AddOpenSubject(scanlines);
        clip.AddClip(rotRegion);
        PathsD clippedClosed, clippedOpen;
        clip.Execute(Clipper2Lib::ClipType::Intersection, FillRule::NonZero, clippedClosed, clippedOpen);
        if (clippedOpen.empty()) return;

        // Sort clipped segments by scanline row (Y), then X order alternating per row
        struct RasterSeg {
            PathD worldPath;
            double rotY;
            double rotX;
        };
        std::vector<RasterSeg> segs;
        segs.reserve(clippedOpen.size());
        for (const auto& rSeg : clippedOpen) {
            if (rSeg.size() < 2) continue;
            RasterSeg rs;
            rs.rotY = 0.5 * (rSeg.front().y + rSeg.back().y);
            rs.rotX = 0.5 * (rSeg.front().x + rSeg.back().x);
            rs.worldPath = rotatePath(rSeg, cosA, sinA);
            segs.push_back(std::move(rs));
        }
        if (segs.empty()) return;

        std::vector<uint8_t> used(segs.size(), 0);
        size_t remaining = segs.size();
        // Start from lowest Y segment
        size_t curIdx = static_cast<size_t>(std::min_element(segs.begin(), segs.end(),
            [](const RasterSeg& a, const RasterSeg& b) {
                return (std::abs(a.rotY - b.rotY) > 1e-3) ? (a.rotY < b.rotY) : (a.rotX < b.rotX);
            }) - segs.begin());

        bool firstSeg = true;
        while (remaining > 0) {
            if (params.cancellationCheck && params.cancellationCheck()) return;
            used[curIdx] = 1;
            --remaining;

            PathD segPath = segs[curIdx].worldPath;
            bool stayHere = false;
            if (!firstSeg && params.stayDown && !toolpath.empty() && toolpath.back().z < params.safeZ - 1e-4) {
                const PointD prevPt(toolpath.back().x, toolpath.back().y);
                const double dFront = std::hypot(segPath.front().x - prevPt.x, segPath.front().y - prevPt.y);
                const double dBack  = std::hypot(segPath.back().x - prevPt.x, segPath.back().y - prevPt.y);
                if (dBack < dFront) {
                    std::reverse(segPath.begin(), segPath.end());
                }
                stayHere = isLinkInsideAllowedRegion(prevPt, segPath.front(), allowedStayDownArea);
            }
            firstSeg = false;
            emitDrapedSequence(segPath, false, zDepth, 0.0, false, false, {}, 0.0, {}, stayHere);

            if (remaining == 0) break;
            const PointD curEnd = segPath.back();
            size_t bestNext = segs.size();
            double bestScore = std::numeric_limits<double>::max();
            for (size_t j = 0; j < segs.size(); ++j) {
                if (used[j]) continue;
                const double d = std::min(
                    std::hypot(segs[j].worldPath.front().x - curEnd.x, segs[j].worldPath.front().y - curEnd.y),
                    std::hypot(segs[j].worldPath.back().x - curEnd.x, segs[j].worldPath.back().y - curEnd.y));
                if (d < bestScore) {
                    bestScore = d;
                    bestNext = j;
                }
            }
            if (bestNext < segs.size()) {
                curIdx = bestNext;
            } else {
                break;
            }
        }
    };

    auto emitRoughingRegion = [&](const PathsD& freeRegion, double zDepth) {
        const PathsD stayArea = Clipper2Lib::InflatePaths(
            freeRegion, std::max(0.05, tol * 2.0), JoinType::Round, EndType::Polygon);
        if (params.roughingStrategy == RoughingStrategy::Raster) {
            emitRoughingRaster(freeRegion, zDepth, stayArea);
        } else {
            emitRoughingOffset(freeRegion, zDepth, stayArea);
        }
    };

    // -----------------------------------------------------------------------
    // Mode 2: Negative Feature (recessed cavities & internal islands)
    // -----------------------------------------------------------------------
    if (params.featureType == FeatureType::Negative) {
        struct CavitySpec {
            PathD outer;
            PathsD islands;
        };
        std::vector<CavitySpec> cavities;

        std::function<void(const PolyPathD*, int)> gatherCavities = [&](const PolyPathD* node, int depth) {
            if (!node) return;
            if (depth >= 0 && (depth % 2 == 0) && node->Polygon().size() >= 3) {
                CavitySpec spec;
                spec.outer = node->Polygon();
                if (!Clipper2Lib::IsPositive(spec.outer)) std::reverse(spec.outer.begin(), spec.outer.end());
                for (size_t c = 0; c < node->Count(); ++c) {
                    PathD isl = node->Child(c)->Polygon();
                    if (isl.size() >= 3) {
                        if (!Clipper2Lib::IsPositive(isl)) std::reverse(isl.begin(), isl.end());
                        spec.islands.push_back(isl);
                    }
                    for (size_t gc = 0; gc < node->Child(c)->Count(); ++gc) {
                        gatherCavities(node->Child(c)->Child(gc), depth + 2);
                    }
                }
                cavities.push_back(std::move(spec));
                return;
            }
            for (size_t c = 0; c < node->Count(); ++c) {
                gatherCavities(node->Child(c), depth + 1);
            }
        };
        gatherCavities(&tree, -1);

        // Machine cavity-by-cavity across all Z passes so ProfileOnly & single cavities stay down continuously
        for (const auto& cav : cavities) {
            for (size_t zIdx = 0; zIdx < zLevels.size(); ++zIdx) {
                if (params.cancellationCheck && params.cancellationCheck()) return {};
                const double zDepth = zLevels[zIdx];
                const bool isFinal = (zIdx + 1 == zLevels.size());
                const double wallInset = (params.edgeReference == FeatureEdgeReference::TopEdge)
                    ? (tipRadius + zDepth * tanHalfAngle + params.allowance)
                    : (tipRadius - std::max(0.0, totalDepth - zDepth) * tanHalfAngle + params.allowance);

                PathsD cavOuter = Clipper2Lib::InflatePaths({cav.outer}, -wallInset, JoinType::Miter, EndType::Polygon, 3.0);
                if (cavOuter.empty()) continue;

                PathsD cavIslands;
                if (!cav.islands.empty()) {
                    cavIslands = Clipper2Lib::InflatePaths(cav.islands, wallInset, JoinType::Miter, EndType::Polygon, 3.0);
                }

                PathsD freeRegion = cavIslands.empty()
                    ? cavOuter
                    : Clipper2Lib::Difference(cavOuter, cavIslands, FillRule::NonZero);
                if (freeRegion.empty()) continue;

                const PathsD stayArea = Clipper2Lib::InflatePaths(
                    freeRegion, std::max(0.05, tol * 2.0), JoinType::Round, EndType::Polygon);

                if (params.cutMode == FeatureCutMode::Roughing) {
                    emitRoughingRegion(freeRegion, zDepth);
                }

                const double sharpenMaxDist = std::abs(wallInset) * 1.8 + 0.25;
                for (PathD profLoop : freeRegion) {
                    const bool isHoleWall = !Clipper2Lib::IsPositive(profLoop);
                    orientFeatureLoop(profLoop, params.cutDirection, isHoleWall);
                    bool stayHere = false;
                    if (params.stayDown && !toolpath.empty() && toolpath.back().z < params.safeZ - 1e-4) {
                        const PointD prevPt(toolpath.back().x, toolpath.back().y);
                        if (params.cutMode == FeatureCutMode::Roughing) {
                            stayHere = isLinkInsideAllowedRegion(prevPt, profLoop.front(), stayArea);
                        } else if (zIdx > 0 && freeRegion.size() == 1) {
                            stayHere = isLinkInsideAllowedRegion(prevPt, profLoop.front(), stayArea);
                        }
                    }
                    emitDrapedSequence(
                        profLoop, true, zDepth, params.overcutDistance,
                        params.sharpenTop || params.sharpenBase, isFinal,
                        sharpCadPts, sharpenMaxDist, cav.islands, stayHere);
                }
            }
        }
    }
    // -----------------------------------------------------------------------
    // Mode 3: Positive Feature (raised bosses, lowered background & islands)
    // -----------------------------------------------------------------------
    else {
        PathsD outerLimits;
        PathsD bosses;
        PathsD internalIslands;

        bool hasContainerWithChildren = false;
        if (params.positiveBoundaryMode == FeaturePositiveBoundaryMode::OuterVectorLimit) {
            for (size_t i = 0; i < tree.Count(); ++i) {
                if (tree.Child(i)->Count() > 0) {
                    hasContainerWithChildren = true;
                    break;
                }
            }
        }

        if (params.positiveBoundaryMode == FeaturePositiveBoundaryMode::OuterVectorLimit && hasContainerWithChildren) {
            for (size_t i = 0; i < tree.Count(); ++i) {
                const PolyPathD* outerNode = tree.Child(i);
                if (outerNode->Polygon().size() < 3) continue;
                if (outerNode->Count() > 0) {
                    PathD lim = outerNode->Polygon();
                    if (!Clipper2Lib::IsPositive(lim)) std::reverse(lim.begin(), lim.end());
                    outerLimits.push_back(lim);
                    for (size_t j = 0; j < outerNode->Count(); ++j) {
                        const PolyPathD* bossNode = outerNode->Child(j);
                        PathD b = bossNode->Polygon();
                        if (b.size() >= 3) {
                            if (!Clipper2Lib::IsPositive(b)) std::reverse(b.begin(), b.end());
                            bosses.push_back(b);
                        }
                        if (params.clearInternalIslands) {
                            for (size_t k = 0; k < bossNode->Count(); ++k) {
                                PathD hole = bossNode->Child(k)->Polygon();
                                if (hole.size() >= 3) {
                                    if (!Clipper2Lib::IsPositive(hole)) std::reverse(hole.begin(), hole.end());
                                    internalIslands.push_back(hole);
                                }
                            }
                        }
                    }
                } else {
                    PathD b = outerNode->Polygon();
                    if (!Clipper2Lib::IsPositive(b)) std::reverse(b.begin(), b.end());
                    bosses.push_back(b);
                }
            }
        } else {
            collectDepth(tree, 0, collectDepth, &tree, -1, bosses);
            if (params.clearInternalIslands) {
                collectDepth(tree, 1, collectDepth, &tree, -1, internalIslands);
            }
        }

        for (size_t zIdx = 0; zIdx < zLevels.size(); ++zIdx) {
            if (params.cancellationCheck && params.cancellationCheck()) return {};
            const double zDepth = zLevels[zIdx];
            const bool isFinal = (zIdx + 1 == zLevels.size());
            const double wallOutset = (params.edgeReference == FeatureEdgeReference::TopEdge)
                ? (tipRadius + zDepth * tanHalfAngle + params.allowance)
                : (tipRadius - std::max(0.0, totalDepth - zDepth) * tanHalfAngle + params.allowance);

            PathsD inflatedBosses = Clipper2Lib::InflatePaths(bosses, wallOutset, JoinType::Miter, EndType::Polygon, 3.0);

            PathsD areaBounds;
            if (!outerLimits.empty()) {
                areaBounds = Clipper2Lib::InflatePaths(outerLimits, -toolRadius, JoinType::Miter, EndType::Polygon, 3.0);
            } else {
                const double band = std::max(tool.diameter, params.featureAllowance) + wallOutset;
                areaBounds = Clipper2Lib::InflatePaths(bosses, band, JoinType::Round, EndType::Polygon);
            }
            PathsD freeOuter = areaBounds.empty()
                ? PathsD{}
                : Clipper2Lib::Difference(areaBounds, inflatedBosses, FillRule::NonZero);

            if (params.cutMode == FeatureCutMode::Roughing) {
                PathsD freeInternal;
                if (params.clearInternalIslands && !internalIslands.empty()) {
                    freeInternal = Clipper2Lib::InflatePaths(internalIslands, -wallOutset, JoinType::Miter, EndType::Polygon, 3.0);
                }

                if (!freeOuter.empty()) {
                    emitRoughingRegion(freeOuter, zDepth);
                }
                if (!freeInternal.empty()) {
                    emitRoughingRegion(freeInternal, zDepth);
                }
            }

            // Profile pass around positive boss walls and inside internal islands
            const PathsD outerStayArea = Clipper2Lib::InflatePaths(
                freeOuter.empty() ? Clipper2Lib::InflatePaths(inflatedBosses, std::max(0.1, tol * 2.0), JoinType::Round, EndType::Polygon) : freeOuter,
                std::max(0.05, tol * 2.0), JoinType::Round, EndType::Polygon);

            const double sharpenMaxDist = std::abs(wallOutset) * 1.8 + 0.25;
            for (PathD bossLoop : inflatedBosses) {
                orientFeatureLoop(bossLoop, params.cutDirection, true);
                bool stayHere = false;
                if (params.stayDown && !toolpath.empty() && toolpath.back().z < params.safeZ - 1e-4) {
                    const PointD prevPt(toolpath.back().x, toolpath.back().y);
                    if (params.cutMode == FeatureCutMode::Roughing || (zIdx > 0 && inflatedBosses.size() == 1 && (!params.clearInternalIslands || internalIslands.empty()))) {
                        stayHere = isLinkInsideAllowedRegion(prevPt, bossLoop.front(), outerStayArea);
                    }
                }
                emitDrapedSequence(
                    bossLoop, true, zDepth, params.overcutDistance,
                    params.sharpenTop || params.sharpenBase, isFinal,
                    sharpCadPts, sharpenMaxDist, bosses, stayHere);
            }
            if (params.clearInternalIslands && !internalIslands.empty()) {
                PathsD islandCavs = Clipper2Lib::InflatePaths(internalIslands, -wallOutset, JoinType::Miter, EndType::Polygon, 3.0);
                const PathsD islStayArea = Clipper2Lib::InflatePaths(
                    islandCavs, std::max(0.05, tol * 2.0), JoinType::Round, EndType::Polygon);
                for (PathD islLoop : islandCavs) {
                    orientFeatureLoop(islLoop, params.cutDirection, false);
                    bool stayHere = false;
                    if (params.stayDown && params.cutMode == FeatureCutMode::Roughing && !toolpath.empty() && toolpath.back().z < params.safeZ - 1e-4) {
                        const PointD prevPt(toolpath.back().x, toolpath.back().y);
                        stayHere = isLinkInsideAllowedRegion(prevPt, islLoop.front(), islStayArea);
                    }
                    emitDrapedSequence(
                        islLoop, true, zDepth, params.overcutDistance,
                        params.sharpenTop || params.sharpenBase, isFinal,
                        sharpCadPts, sharpenMaxDist, {}, stayHere);
                }
            }
        }
    }

    if (!toolpath.empty()) {
        appendSafeRetract();
        postp::ToolpathPoint pHomeEnd;
        pHomeEnd.motion = postp::MotionType::Rapid;
        pHomeEnd.x = params.homeX;
        pHomeEnd.y = params.homeY;
        pHomeEnd.z = params.homeZ;
        toolpath.push_back(pHomeEnd);
    }

    const bool isRasterRoughing =
        (params.cutMode == FeatureCutMode::Roughing &&
         params.roughingStrategy == RoughingStrategy::Raster);
    if (!isRasterRoughing && toolpath.size() >= 3) {
        ToolpathArcFitter arcFitter;
        return arcFitter.fitToolpath(toolpath, std::max(0.005, params.tolerance));
    }

    return toolpath;
}

namespace {

CutSequenceParams parseSequenceJson(const nlohmann::json& sj) {
    CutSequenceParams seq;
    const std::string mStr = sj.value("mode", "optimise");
    if (mStr == "text_order") seq.mode = CutSequenceMode::TextOrder;
    else if (mStr == "left_to_right") seq.mode = CutSequenceMode::LeftToRight;
    else if (mStr == "right_to_left") seq.mode = CutSequenceMode::RightToLeft;
    else if (mStr == "bottom_to_top") seq.mode = CutSequenceMode::BottomToTop;
    else if (mStr == "top_to_bottom") seq.mode = CutSequenceMode::TopToBottom;
    else if (mStr == "spiral_out") seq.mode = CutSequenceMode::SpiralOut;
    else if (mStr == "spiral_in") seq.mode = CutSequenceMode::SpiralIn;
    else if (mStr == "manual") { seq.mode = CutSequenceMode::Manual; seq.manualMode = true; }
    else seq.mode = CutSequenceMode::Optimise;
    seq.lockStartPoints = sj.value("lock_start_points", true);
    return seq;
}

RampParams parseRampJson(const nlohmann::json& r) {
    RampParams rp;
    rp.enabled = r.value("enabled", false);
    const std::string tStr = r.value("type", "zigzag");
    if (tStr == "spiral") rp.type = RampType::Spiral;
    else if (tStr == "smooth") rp.type = RampType::Smooth;
    else rp.type = RampType::ZigZag;
    rp.useMaxAngle = r.value("use_max_angle", true);
    rp.maxAngle = r.value("max_angle", 10.0);
    rp.useMaxLength = r.value("use_max_length", true);
    rp.maxLength = r.value("max_length", 10.0);
    rp.useMinLength = r.value("use_min_length", true);
    rp.minLength = r.value("min_length", 0.0);
    rp.useStartHeight = r.value("use_start_height", true);
    rp.startHeight = r.value("start_height", 1.0);
    return rp;
}

} // namespace

bool CamEngine::recalculateToolpath(
    Toolpath& tp,
    const std::vector<core::VectorLayer>& layers,
    const relief::HeightfieldMatrix* reliefHf,
    const core::StockMaterial& stock,
    const std::vector<Toolpath>* allToolpaths,
    std::string* outError,
    const std::vector<core::BitmapLayer>* bitmapLayers,
    size_t activeBitmapIndex
) {
    auto setErr = [&](const std::string& msg) {
        if (outError) *outError = msg;
        return false;
    };

    std::vector<core::Polyline> sourceVectors;
    sourceVectors.reserve(tp.sourceVectorRefs.size());
    for (const auto& [layerIdx, polyIdx] : tp.sourceVectorRefs) {
        if (layerIdx < layers.size() && polyIdx < layers[layerIdx].polylines.size()) {
            sourceVectors.push_back(layers[layerIdx].polylines[polyIdx]);
        }
    }

    nlohmann::json extraJ = nlohmann::json::object();
    if (!tp.extraParamsJson.empty()) {
        try {
            auto parsed = nlohmann::json::parse(tp.extraParamsJson);
            if (parsed.is_object()) extraJ = std::move(parsed);
        } catch (...) {
            extraJ = nlohmann::json::object();
        }
    }

    db::ToolDefinition effTool = tp.tool;
    if (tp.stepdown > 0.0) effTool.stepdown = tp.stepdown;
    if (tp.stepover > 0.0) effTool.stepover = tp.stepover;
    if (tp.feedRate > 0.0) effTool.feedRate = tp.feedRate;
    if (tp.plungeRate > 0.0) effTool.plungeRate = tp.plungeRate;
    if (tp.spindleSpeed > 0.0) effTool.spindleSpeed = tp.spindleSpeed;
    if (effTool.toolNumber <= 0) effTool.toolNumber = 1;

    std::vector<postp::ToolpathPoint> newPoints;
    const auto stockBounds = stock.physicalBounds();
    const core::Point2D originOffset(stockBounds.minPoint.x, stockBounds.minPoint.y);

    switch (tp.strategy) {
        case ToolpathStrategy::Profile2D: {
            if (sourceVectors.empty()) {
                return setErr("2D Profile toolpath has no valid associated vectors.");
            }
            ProfileParams p;
            p.startDepth = tp.startDepth;
            p.targetDepth = tp.targetDepth;
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : 5.0;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : 10.0;
            p.feedRate = tp.feedRate > 0.0 ? tp.feedRate : effTool.feedRate;
            p.plungeRate = tp.plungeRate > 0.0 ? tp.plungeRate : effTool.plungeRate;
            p.spindleSpeed = tp.spindleSpeed > 0.0 ? tp.spindleSpeed : effTool.spindleSpeed;
            p.toolNumber = effTool.toolNumber;
            p.tolerance = tp.tolerance > 0.0 ? tp.tolerance : 0.01;
            p.hasFinalPass = tp.hasFinalPass;
            p.finalPassThickness = tp.finalPassThickness;
            p.finalPassAllowance = tp.finalPassAllowance;
            p.finalPassFeedRate = tp.finalPassFeedRate;

            if (extraJ.contains("profile") && extraJ["profile"].is_object()) {
                const auto& pr = extraJ["profile"];
                const std::string sideStr = pr.value("side", "outside");
                if (sideStr == "inside") p.side = ProfileSide::Inside;
                else if (sideStr == "along") p.side = ProfileSide::Along;
                else p.side = ProfileSide::Outside;
                p.allowance = pr.value("allowance", 0.0);
                p.sharpCorners = pr.value("sharp_corners", true);
                p.climbCutting = pr.value("climb_cutting", true);
            }
            if (extraJ.contains("lead_in_out") && extraJ["lead_in_out"].is_object()) {
                const auto& l = extraJ["lead_in_out"];
                p.addLeadInOut = l.value("enabled", false);
                p.leadInOnly = l.value("in_only", false);
                p.leadDistance = l.value("distance", 5.0);
                p.leadOvercut = l.value("overcut", 0.0);
                p.leadType = l.value("is_linear", true) ? LeadType::Linear : LeadType::CircularArc;
                p.leadEntryAngle = l.value("entry_angle", 45.0);
                p.leadExitAngle = l.value("exit_angle", 45.0);
                p.leadRamp = l.value("ramp", false);
                p.leadRadius = l.value("radius", 5.0);
                p.leadAutoPlacement = l.value("auto_placement", true);
            }
            if (extraJ.contains("ramping") && extraJ["ramping"].is_object()) {
                p.ramp = parseRampJson(extraJ["ramping"]);
                p.addRamping = p.ramp.enabled;
                p.rampAngle = p.ramp.maxAngle;
            }
            if (extraJ.contains("holding_tabs") && extraJ["holding_tabs"].is_object()) {
                const auto& h = extraJ["holding_tabs"];
                p.addHoldingTabs = h.value("enabled", false);
                p.tabWidth = h.value("width", 5.0);
                p.tabThickness = h.value("thickness", 1.5);
                p.tabCount = h.value("count", 4);
                p.tabIs3D = h.value("is_3d", true);
            }
            if (extraJ.contains("sequence") && extraJ["sequence"].is_object()) {
                p.sequence = parseSequenceJson(extraJ["sequence"]);
            }
            newPoints = generateProfileToolpath(sourceVectors, effTool, p);
            break;
        }

        case ToolpathStrategy::Pocket2D: {
            if (sourceVectors.empty()) {
                return setErr("2D Pocket toolpath has no valid associated vectors.");
            }
            PocketParams p;
            p.startDepth = tp.startDepth;
            p.targetDepth = tp.targetDepth;
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : 5.0;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : 10.0;
            p.stepdown = tp.stepdown > 0.0 ? tp.stepdown : effTool.stepdown;
            p.stepoverDistance = tp.stepover > 0.0 ? tp.stepover : effTool.stepover;
            if (effTool.diameter > 0.0) {
                p.stepoverPercent = (p.stepoverDistance / effTool.diameter) * 100.0;
            }
            p.feedRate = tp.feedRate > 0.0 ? tp.feedRate : effTool.feedRate;
            p.plungeRate = tp.plungeRate > 0.0 ? tp.plungeRate : effTool.plungeRate;
            p.spindleSpeed = tp.spindleSpeed > 0.0 ? tp.spindleSpeed : effTool.spindleSpeed;
            p.toolNumber = effTool.toolNumber;
            p.tolerance = tp.tolerance > 0.0 ? tp.tolerance : 0.01;

            if (extraJ.contains("pocket") && extraJ["pocket"].is_object()) {
                const auto& pk = extraJ["pocket"];
                const std::string st = pk.value("strategy", "offset");
                if (st == "raster") p.strategy = PocketStrategy::Raster;
                else if (st == "adaptive_offset") p.strategy = PocketStrategy::AdaptiveOffset;
                else if (st == "spiral") p.strategy = PocketStrategy::Spiral;
                else p.strategy = PocketStrategy::Offset;
                p.direction = (pk.value("direction", "climb") == "conventional")
                    ? PocketDirection::Conventional : PocketDirection::Climb;
                p.startPoint = (pk.value("start_point", "inside") == "outside")
                    ? PocketStartPoint::Outside : PocketStartPoint::Inside;
                p.rasterAngle = pk.value("raster_angle", 0.0);
                p.profilePass = pk.value("profile_pass", true);
                p.stayDown = pk.value("stay_down", true);
                p.maxStayDownDistance = pk.value("max_stay_down_distance", 30.0);
                p.helicalRampAngle = pk.value("helical_ramp_angle", 2.5);
                p.helicalRampRadius = pk.value("helical_ramp_radius", 0.0);
                p.helicalPlungeFeedRate = pk.value("helical_plunge_feed", 800.0);
                p.profilePassCustomFeed = pk.value("profile_pass_custom_feed", false);
                p.profilePassFeedRate = pk.value("profile_pass_feed_rate", 0.0);
                p.allowance = pk.value("allowance", 0.0);
                p.tolerance = pk.value("tolerance", p.tolerance);
            }
            if (extraJ.contains("ramping") && extraJ["ramping"].is_object()) {
                const auto& rk = extraJ["ramping"];
                p.ramp = parseRampJson(rk);
                p.addRamping = p.ramp.enabled;
                if (rk.contains("feed_rate")) {
                    p.helicalPlungeFeedRate = rk.value("feed_rate", p.helicalPlungeFeedRate);
                }
            }
            std::vector<core::Polyline> emptyIslands;
            newPoints = generatePocketToolpath(sourceVectors, emptyIslands, effTool, p);
            break;
        }

        case ToolpathStrategy::VCarve: {
            if (sourceVectors.empty()) {
                return setErr("V-Carve toolpath has no valid associated vectors.");
            }
            VCarveParams p;
            p.startDepth = tp.startDepth;
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : 5.0;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : 10.0;
            p.stepdown = tp.stepdown > 0.0 ? tp.stepdown : effTool.stepdown;
            p.stepover = tp.stepover;
            p.feedRate = tp.feedRate > 0.0 ? tp.feedRate : effTool.feedRate;
            p.plungeRate = tp.plungeRate > 0.0 ? tp.plungeRate : effTool.plungeRate;
            p.spindleSpeed = tp.spindleSpeed > 0.0 ? tp.spindleSpeed : effTool.spindleSpeed;
            p.toolNumber = effTool.toolNumber;
            p.tolerance = tp.tolerance > 0.0 ? tp.tolerance : 0.01;
            p.maxDepth = std::abs(tp.targetDepth - tp.startDepth);
            if (extraJ.contains("vcarve") && extraJ["vcarve"].is_object()) {
                const auto& vc = extraJ["vcarve"];
                p.limitMaxDepth = vc.value("limit_max_depth", false);
                p.maxDepth = vc.value("max_depth", p.maxDepth);
                p.profilePass = vc.value("profile_pass", true);
                if (vc.contains("sequence") && vc["sequence"].is_object()) {
                    p.sequence = parseSequenceJson(vc["sequence"]);
                }
            }
            if (extraJ.contains("sequence") && extraJ["sequence"].is_object()) {
                p.sequence = parseSequenceJson(extraJ["sequence"]);
            }
            newPoints = generateVCarveToolpath(sourceVectors, effTool, p);
            break;
        }

        case ToolpathStrategy::Drilling: {
            DrillingParams p;
            p.startDepth = tp.startDepth;
            p.finishDepth = std::max(0.01, std::abs(tp.targetDepth - tp.startDepth));
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : 5.0;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : 10.0;
            p.stepdown = tp.stepdown > 0.0 ? tp.stepdown : effTool.stepdown;
            p.feedRate = tp.feedRate > 0.0 ? tp.feedRate : effTool.feedRate;
            p.plungeRate = tp.plungeRate > 0.0 ? tp.plungeRate : effTool.plungeRate;
            p.spindleSpeed = tp.spindleSpeed > 0.0 ? tp.spindleSpeed : effTool.spindleSpeed;
            p.toolNumber = effTool.toolNumber;
            if (extraJ.contains("drilling") && extraJ["drilling"].is_object()) {
                const auto& d = extraJ["drilling"];
                p.plungeClearance = d.value("plunge_clearance", 2.0);
                const int cm = d.value("centre_mode", 0);
                if (cm >= 0 && cm <= 3) p.centreMode = static_cast<DrillCentreMode>(cm);
                p.circleTolerance = d.value("circle_tolerance", 0.05);
                p.toolpathOffsetZ = d.value("plunge_offset_z", 0.0);
                p.usePeckDrilling = d.value("use_peck", false);
                p.retractionZ = d.value("retraction_z", 2.0);
                if (d.contains("sequence") && d["sequence"].is_object()) {
                    p.sequence = parseSequenceJson(d["sequence"]);
                }
            }
            if (extraJ.contains("sequence") && extraJ["sequence"].is_object()) {
                p.sequence = parseSequenceJson(extraJ["sequence"]);
            }
            std::vector<postp::ToolpathPoint> refPlunges;
            if (p.centreMode == DrillCentreMode::ToolpathPlunges && allToolpaths) {
                for (const auto& other : *allToolpaths) {
                    if (other.id == tp.id) continue;
                    refPlunges.insert(refPlunges.end(), other.points.begin(), other.points.end());
                }
            } else if (sourceVectors.empty()) {
                return setErr("Drilling toolpath has no valid associated vectors.");
            }
            newPoints = generateDrillingToolpath(sourceVectors, effTool, p, refPlunges);
            break;
        }

        case ToolpathStrategy::Relief3D: {
            if (!reliefHf || reliefHf->empty()) {
                return setErr("3D Relief toolpath requires a non-empty 3D relief model.");
            }
            Relief3DParams p;
            p.stepover = tp.stepover > 0.0 ? tp.stepover : effTool.stepover;
            p.tolerance = tp.tolerance > 0.0 ? tp.tolerance : 0.01;
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : 5.0;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : 10.0;
            p.feedRate = tp.feedRate > 0.0 ? tp.feedRate : effTool.feedRate;
            p.plungeRate = tp.plungeRate > 0.0 ? tp.plungeRate : effTool.plungeRate;
            p.spindleSpeed = tp.spindleSpeed > 0.0 ? tp.spindleSpeed : effTool.spindleSpeed;
            p.toolNumber = effTool.toolNumber;
            p.modelOriginOffset = originOffset;
            p.zZeroPosition = stock.zZero;
            p.modelTopOffset = stock.topOffset;
            p.modelBottomOffset = stock.bottomOffset;

            if (extraJ.contains("relief_3d") && extraJ["relief_3d"].is_object()) {
                const auto& r = extraJ["relief_3d"];
                const std::string areaStr = r.value("machining_area", "whole_relief");
                if (areaStr == "selected_vectors") p.area = ReliefMachiningArea::SelectedVectors;
                else if (areaStr == "automatic_boundary") p.area = ReliefMachiningArea::AutomaticBoundary;
                else p.area = ReliefMachiningArea::WholeRelief;
                p.boundaryMode = (r.value("boundary_mode", "tool_inside") == "tool_center")
                    ? ReliefVectorBoundaryMode::ToolCenterOnBoundary : ReliefVectorBoundaryMode::ToolInsideBoundary;
                p.vectorBoundaryOffset = r.value("boundary_offset", 0.0);
                p.boundaryOffsetDirection = (r.value("boundary_offset_direction", "inward") == "outward")
                    ? ReliefBoundaryOffsetDirection::Outward : ReliefBoundaryOffsetDirection::Inward;
                p.insideVector = r.value("inside_vector", true);
                p.strategy = (r.value("strategy", "offset") == "raster")
                    ? ReliefStrategy::Raster : ReliefStrategy::Offset;
                p.rasterAngle = r.value("raster_angle", 0.0);
                p.cutDirection = (r.value("cut_direction", "climb") == "conventional")
                    ? ReliefCutDirection::Conventional : ReliefCutDirection::Climb;
                p.offsetDirection = (r.value("offset_direction", "inside_out") == "outside_in")
                    ? ReliefOffsetDirection::OutsideIn : ReliefOffsetDirection::InsideOut;
                p.useStayDown = r.value("stay_down", true);
                p.maxStayDownDistance = r.value("max_stay_down_distance", 0.0);
                p.machiningAllowance = r.value("allowance", 0.0);
                p.tolerance = r.value("tolerance", p.tolerance);
            }
            if (p.area == ReliefMachiningArea::SelectedVectors && sourceVectors.empty()) {
                return setErr("3D Relief (Selected Vectors) toolpath has no valid boundary vectors.");
            }
            newPoints = generateReliefToolpath(*reliefHf, effTool, p, sourceVectors);
            break;
        }

        case ToolpathStrategy::ZLevelRoughing: {
            if (!reliefHf || reliefHf->empty()) {
                return setErr("3D Z-Level Roughing toolpath requires a non-empty 3D relief model.");
            }
            ZLevelRoughingParams p;
            p.startZ = tp.startDepth;
            p.lastZ = tp.targetDepth;
            p.stepdown = tp.stepdown > 0.0 ? tp.stepdown : effTool.stepdown;
            p.stepover = tp.stepover > 0.0 ? tp.stepover : effTool.stepover;
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : 5.0;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : 10.0;
            p.tolerance = tp.tolerance > 0.0 ? tp.tolerance : 0.01;
            p.feedRate = tp.feedRate > 0.0 ? tp.feedRate : effTool.feedRate;
            p.plungeRate = tp.plungeRate > 0.0 ? tp.plungeRate : effTool.plungeRate;
            p.spindleSpeed = tp.spindleSpeed > 0.0 ? tp.spindleSpeed : effTool.spindleSpeed;
            p.toolNumber = effTool.toolNumber;
            p.modelOriginOffset = originOffset;
            p.zZeroPosition = stock.zZero;
            p.modelTopOffset = stock.topOffset;
            p.modelBottomOffset = stock.bottomOffset;

            if (extraJ.contains("roughing_3d") && extraJ["roughing_3d"].is_object()) {
                const auto& r = extraJ["roughing_3d"];
                const std::string areaStr = r.value("area", "whole_relief");
                if (areaStr == "selected_vectors") p.area = ReliefMachiningArea::SelectedVectors;
                else if (areaStr == "automatic_boundary") p.area = ReliefMachiningArea::AutomaticBoundary;
                else p.area = ReliefMachiningArea::WholeRelief;
                p.areaOffset = r.value("area_offset", 0.0);
                p.strategy = (r.value("strategy", "offset") == "raster")
                    ? RoughingStrategy::Raster : RoughingStrategy::Offset;
                p.rasterAngle = r.value("raster_angle", 0.0);
                p.cutDirection = (r.value("cut_direction", "climb") == "conventional")
                    ? PocketDirection::Conventional : PocketDirection::Climb;
                p.startPoint = (r.value("start_point", "inside") == "outside")
                    ? PocketStartPoint::Outside : PocketStartPoint::Inside;
                const std::string pp = r.value("profile_pass", "none");
                if (pp == "first") p.profilePass = RoughingProfilePass::First;
                else if (pp == "last") p.profilePass = RoughingProfilePass::Last;
                else p.profilePass = RoughingProfilePass::None;
                p.useModelLimits = r.value("use_model_limits", true);
                p.startZ = r.value("start_z", p.startZ);
                p.lastZ = r.value("last_z", p.lastZ);
                p.machiningAllowance = r.value("machining_allowance", 0.5);
            }
            if (p.area == ReliefMachiningArea::SelectedVectors && sourceVectors.empty()) {
                return setErr("3D Z-Level Roughing (Selected Vectors) toolpath has no valid boundary vectors.");
            }
            newPoints = generateZLevelRoughingToolpath(*reliefHf, effTool, p, sourceVectors);
            break;
        }

        case ToolpathStrategy::FeatureMachining: {
            if (sourceVectors.empty()) {
                return setErr("3D Feature Machining toolpath has no valid associated vectors.");
            }
            relief::HeightfieldMatrix emptyHf;
            const relief::HeightfieldMatrix& hfRef = reliefHf ? *reliefHf : emptyHf;
            FeatureMachiningParams p;
            p.stepover = tp.stepover;
            p.tolerance = tp.tolerance > 0.0 ? tp.tolerance : 0.01;
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : 5.0;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : 10.0;
            p.feedRate = tp.feedRate > 0.0 ? tp.feedRate : effTool.feedRate;
            p.plungeRate = tp.plungeRate > 0.0 ? tp.plungeRate : effTool.plungeRate;
            p.spindleSpeed = tp.spindleSpeed > 0.0 ? tp.spindleSpeed : effTool.spindleSpeed;
            p.toolNumber = effTool.toolNumber;
            p.modelOriginOffset = originOffset;
            p.zZeroPosition = stock.zZero;
            p.modelTopOffset = stock.topOffset;
            p.modelBottomOffset = stock.bottomOffset;

            if (extraJ.contains("feature_3d") && extraJ["feature_3d"].is_object()) {
                const auto& f = extraJ["feature_3d"];
                const std::string ft = f.value("feature_type", "positive");
                if (ft == "negative") p.featureType = FeatureType::Negative;
                else if (ft == "centerline") p.featureType = FeatureType::Centerline;
                else p.featureType = FeatureType::Positive;
                p.featureSize = f.value("feature_size", 2.0);
                p.edgeReference = (f.value("edge_reference", "top_edge") == "bottom_edge")
                    ? FeatureEdgeReference::BottomEdge : FeatureEdgeReference::TopEdge;
                p.sharpenTop = f.value("sharpen_top", false);
                p.sharpenBase = f.value("sharpen_base", false);
                p.featureAllowance = f.value("feature_allowance", 5.0);
                p.clearInternalIslands = f.value("clear_internal_islands", true);
                p.positiveBoundaryMode = (f.value("positive_boundary_mode", "constant_allowance") == "outer_vector_limit")
                    ? FeaturePositiveBoundaryMode::OuterVectorLimit : FeaturePositiveBoundaryMode::ConstantAllowance;
                p.cutMode = (f.value("cut_mode", "profile_only") == "roughing")
                    ? FeatureCutMode::Roughing : FeatureCutMode::ProfileOnly;
                p.roughingStrategy = (f.value("roughing_strategy", "offset") == "raster")
                    ? RoughingStrategy::Raster : RoughingStrategy::Offset;
                p.rasterAngle = f.value("raster_angle", 0.0);
                p.overcutDistance = f.value("overcut_distance", 0.0);
                p.allowance = f.value("allowance", 0.0);
                p.multipleZPasses = f.value("multiple_z_passes", false);
                if (f.contains("z_pass_depths") && f["z_pass_depths"].is_array()) {
                    for (const auto& dv : f["z_pass_depths"]) {
                        p.zPassDepths.push_back(dv.get<double>());
                    }
                }
                p.projectionMode = (f.value("projection_mode", "drop_tool") == "project_tool")
                    ? FeatureReliefProjection::ProjectTool : FeatureReliefProjection::DropTool;
                p.cutDirection = (f.value("cut_direction", "climb") == "conventional")
                    ? PocketDirection::Conventional : PocketDirection::Climb;
                p.stayDown = f.value("stay_down", true);
            }
            if (extraJ.contains("sequence") && extraJ["sequence"].is_object()) {
                p.sequence = parseSequenceJson(extraJ["sequence"]);
            }
            newPoints = generateFeatureMachiningToolpath(hfRef, sourceVectors, effTool, p);
            break;
        }

        case ToolpathStrategy::Roundover2D: {
            if (sourceVectors.empty()) {
                return setErr("2D Edge Roundover / Moulding toolpath has no valid associated vectors.");
            }
            RoundoverParams p;
            p.startDepth = tp.startDepth;
            p.targetDepth = tp.targetDepth;
            p.stepdown = tp.stepdown;
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : 5.0;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : 10.0;
            p.feedRate = tp.feedRate > 0.0 ? tp.feedRate : effTool.feedRate;
            p.plungeRate = tp.plungeRate > 0.0 ? tp.plungeRate : effTool.plungeRate;
            p.spindleSpeed = tp.spindleSpeed > 0.0 ? tp.spindleSpeed : effTool.spindleSpeed;
            p.toolNumber = effTool.toolNumber;
            p.tolerance = tp.tolerance > 0.0 ? tp.tolerance : 0.01;
            if (extraJ.contains("roundover") && extraJ["roundover"].is_object()) {
                const auto& r = extraJ["roundover"];
                p.side = (r.value("side", "outside") == "inside") ? ProfileSide::Inside : ProfileSide::Outside;
                p.topFillet = r.value("top_fillet", 0.0);
                p.radialAllowance = r.value("radial_allowance", 0.0);
                p.autoDepth = r.value("auto_depth", true);
                p.leadRadius = r.value("lead_radius", 0.0);
                p.leadOvercut = r.value("lead_overcut", 0.0);
                p.climbCutting = r.value("climb_cutting", true);
                p.sharpCorners = r.value("sharp_corners", false);
                if (r.contains("sequence") && r["sequence"].is_object()) {
                    p.sequence = parseSequenceJson(r["sequence"]);
                }
            }
            if (extraJ.contains("sequence") && extraJ["sequence"].is_object()) {
                p.sequence = parseSequenceJson(extraJ["sequence"]);
            }
            newPoints = generateRoundoverToolpath(sourceVectors, effTool, p);
            break;
        }

        case ToolpathStrategy::Halftone: {
            if (!bitmapLayers || bitmapLayers->empty()) {
                return setErr("CNC Halftone toolpath requires at least one non-empty bitmap layer.");
            }
            geometry::HalftoneParams p;
            if (extraJ.contains("halftone") && extraJ["halftone"].is_object()) {
                p = halftoneParamsFromJson(extraJ["halftone"]);
            }
            p.safeZ = tp.safeZ > 0.0 ? tp.safeZ : p.safeZ;
            p.homeX = tp.homeX;
            p.homeY = tp.homeY;
            p.homeZ = tp.homeZ > 0.0 ? tp.homeZ : p.homeZ;
            p.output = geometry::HalftoneOutput::VBitToolpath;

            core::BitmapLayer srcBitmap;
            if (!geometry::HalftoneEngine::resolveSourceBitmap(
                    *bitmapLayers,
                    activeBitmapIndex,
                    p.bitmapSourceMode,
                    p.bitmapLayerId,
                    true,
                    srcBitmap)) {
                return setErr("CNC Halftone source bitmap layer is missing or empty.");
            }
            double deepestZ = 0.0;
            newPoints = generateHalftoneToolpath(srcBitmap, sourceVectors, effTool, p, &deepestZ);
            break;
        }
    }

    if (newPoints.empty()) {
        return setErr("Recalculation produced an empty toolpath. Verify vector closure, boundaries, and tool parameters.");
    }

    tp.points = std::move(newPoints);
    tp.isCalculated = true;
    tp.isOutdated = false;
    if (tp.strategy == ToolpathStrategy::VCarve ||
        tp.strategy == ToolpathStrategy::Relief3D ||
        tp.strategy == ToolpathStrategy::Halftone) {
        double minZ = 0.0;
        for (const auto& pt : tp.points) {
            if (pt.z < minZ) minZ = pt.z;
        }
        tp.targetDepth = minZ;
    }
    return true;
}

std::vector<postp::ToolpathPoint> CamEngine::generateRoundoverToolpath(
    const std::vector<core::Polyline>& vectors,
    const db::ToolDefinition& tool,
    const RoundoverParams& params,
    std::vector<std::string>* warningsOut
) {
    if (vectors.empty()) return {};

    using namespace Clipper2Lib;
    const double tol = std::max(0.005, params.tolerance);
    const ProfileSide effSide = (params.side == ProfileSide::Inside) ? ProfileSide::Inside : ProfileSide::Outside;
    const double tipRadius = std::max(0.0, tool.tipDiameter * 0.5);
    const double outerDia = std::max(0.1, tool.effectiveOuterDiameter());
    const double outerRadius = outerDia * 0.5;
    const double offsetDist = tipRadius + params.radialAllowance;

    double finalZ = params.targetDepth;
    if (params.autoDepth) {
        double profileH = tool.effectiveAutoProfileDepth();
        if (profileH <= 0.0) {
            profileH = std::max(0.1, std::abs(params.targetDepth - params.startDepth));
        }
        finalZ = params.startDepth - (profileH + std::max(0.0, params.topFillet));
    }
    if (finalZ > params.startDepth - 1e-4) {
        finalZ = params.startDepth - 0.1;
    }

    const double totalDepth = params.startDepth - finalZ;
    std::vector<double> zPasses;
    if (params.stepdown > 1e-4 && params.stepdown < totalDepth - 1e-4) {
        const int nPasses = static_cast<int>(std::ceil(totalDepth / params.stepdown));
        const double dz = totalDepth / static_cast<double>(nPasses);
        for (int pIdx = 1; pIdx <= nPasses; ++pIdx) {
            zPasses.push_back((pIdx == nPasses) ? finalZ : (params.startDepth - pIdx * dz));
        }
    } else {
        zPasses.push_back(finalZ);
    }

    const double feedRate = params.feedRate > 0.0 ? params.feedRate : (tool.feedRate > 0.0 ? tool.feedRate : 2000.0);
    const double plungeRate = params.plungeRate > 0.0 ? params.plungeRate : (tool.plungeRate > 0.0 ? tool.plungeRate : 600.0);
    const double safeZ = (params.safeZ > params.startDepth) ? params.safeZ : (params.startDepth + 5.0);
    const double requestedLeadR = (params.leadRadius > 0.1)
        ? params.leadRadius
        : std::max(3.0, outerRadius + 1.5);

    auto sequencedVectors = sequenceContours(vectors, params.sequence);
    std::vector<postp::ToolpathPoint> pts;
    const JoinType joinType = params.sharpCorners ? JoinType::Miter : JoinType::Round;

    auto makeFeedPt = [](double x, double y, double z, double f) {
        postp::ToolpathPoint pt;
        pt.motion = postp::MotionType::LinearFeed;
        pt.x = x;
        pt.y = y;
        pt.z = z;
        pt.feedRate = f;
        return pt;
    };
    auto makeRapidPt = [](double x, double y, double z) {
        postp::ToolpathPoint pt;
        pt.motion = postp::MotionType::Rapid;
        pt.x = x;
        pt.y = y;
        pt.z = z;
        return pt;
    };

    for (size_t vi = 0; vi < sequencedVectors.size(); ++vi) {
        const auto& srcPoly = sequencedVectors[vi];
        if (srcPoly.pointCount() < 2) continue;

        PathD tessPath = polylineToPathD(srcPoly);
        if (tessPath.size() < 2) continue;

        if (srcPoly.isClosed() && tessPath.size() >= 3 && effSide == ProfileSide::Inside) {
            const auto bbox = srcPoly.boundingBox();
            const PathsD fullBodyCheck = InflatePaths({tessPath}, -outerRadius, joinType, EndType::Polygon);
            if (std::min(bbox.width(), bbox.height()) < outerDia - 1e-3 || fullBodyCheck.empty()) {
                if (warningsOut) {
                    warningsOut->push_back(
                        "Internal contour #" + std::to_string(vi + 1) +
                        " is smaller than tool outer diameter (" + std::to_string(outerDia) +
                        " mm); verify clearance to avoid gouging opposite walls.");
                }
            }
        }

        PathsD cutPaths;
        if (srcPoly.isClosed() && tessPath.size() >= 3) {
            if (std::abs(offsetDist) <= 1e-6) {
                cutPaths.push_back(tessPath);
            } else {
                const double delta = (effSide == ProfileSide::Outside) ? offsetDist : -offsetDist;
                cutPaths = InflatePaths({tessPath}, delta, joinType, EndType::Polygon);
                if (cutPaths.empty()) {
                    if (warningsOut) {
                        warningsOut->push_back(
                            "Contour #" + std::to_string(vi + 1) +
                            " collapsed under tip radius offset and was skipped.");
                    }
                    continue;
                }
            }
        } else {
            if (std::abs(offsetDist) <= 1e-6) {
                cutPaths.push_back(tessPath);
            } else {
                const double openDelta = (effSide == ProfileSide::Outside) ? offsetDist : -offsetDist;
                const geometry::JoinType openJoin = params.sharpCorners ? geometry::JoinType::Miter : geometry::JoinType::Round;
                const auto op = geometry::ClipperEngine::offsetOpenPolyline(srcPoly, openDelta, openJoin, 10.0, tol);
                PathD pD = polylineToPathD(op);
                if (pD.size() >= 2) cutPaths.push_back(std::move(pD));
            }
        }

        for (auto& path : cutPaths) {
            if (path.size() < 2) continue;

            if (srcPoly.isClosed() && path.size() >= 3) {
                const bool wantCCW = (effSide == ProfileSide::Inside) ? params.climbCutting : !params.climbCutting;
                if (Clipper2Lib::IsPositive(path) != wantCCW) {
                    std::reverse(path.begin(), path.end());
                }
                // Place seam on longest edge midpoint for clean tangent arc lead-in/out away from corners
                size_t longestIdx = 0;
                double maxLenSq = -1.0;
                for (size_t k = 0; k < path.size(); ++k) {
                    const size_t nxt = (k + 1) % path.size();
                    const double dx = path[nxt].x - path[k].x;
                    const double dy = path[nxt].y - path[k].y;
                    const double lsq = dx * dx + dy * dy;
                    if (lsq > maxLenSq) {
                        maxLenSq = lsq;
                        longestIdx = k;
                    }
                }
                if (maxLenSq > 1e-4) {
                    const size_t nxt = (longestIdx + 1) % path.size();
                    const PointD midPt((path[longestIdx].x + path[nxt].x) * 0.5,
                                       (path[longestIdx].y + path[nxt].y) * 0.5);
                    path.insert(path.begin() + nxt, midPt);
                    std::rotate(path.begin(), path.begin() + nxt, path.end());
                }
            } else {
                const bool wantReverse = (effSide == ProfileSide::Outside) ? !params.climbCutting : params.climbCutting;
                if (wantReverse) {
                    std::reverse(path.begin(), path.end());
                }
            }

            const PointD p0 = path[0];
            size_t nextIdx = 1;
            while (nextIdx < path.size() && std::hypot(path[nextIdx].x - p0.x, path[nextIdx].y - p0.y) < 1e-5) {
                ++nextIdx;
            }
            if (nextIdx >= path.size()) nextIdx = 1;
            const double tdx = path[nextIdx].x - p0.x;
            const double tdy = path[nextIdx].y - p0.y;
            const double tlen = std::hypot(tdx, tdy);
            const PointD T = (tlen > 1e-6) ? PointD(tdx / tlen, tdy / tlen) : PointD(1.0, 0.0);

            auto pickAwayNormal = [&](const PointD& anchor, const PointD& tangent) -> PointD {
                const PointD N1(tangent.y, -tangent.x);
                const PointD N2(-tangent.y, tangent.x);
                const PointD probe1(anchor.x + 0.15 * N1.x, anchor.y + 0.15 * N1.y);
                const PointD probe2(anchor.x + 0.15 * N2.x, anchor.y + 0.15 * N2.y);
                if (srcPoly.isClosed() && tessPath.size() >= 3) {
                    const bool p1In = (Clipper2Lib::PointInPolygon(probe1, tessPath) != PointInPolygonResult::IsOutside);
                    const bool p2In = (Clipper2Lib::PointInPolygon(probe2, tessPath) != PointInPolygonResult::IsOutside);
                    if (effSide == ProfileSide::Outside) {
                        if (!p1In && p2In) return N1;
                        if (!p2In && p1In) return N2;
                    } else {
                        if (p1In && !p2In) return N1;
                        if (p2In && !p1In) return N2;
                    }
                }
                // Open vectors: check relative to original polyline orientation
                if (std::abs(offsetDist) <= 1e-6 && tessPath.size() >= 2) {
                    const double odx = tessPath.back().x - tessPath.front().x;
                    const double ody = tessPath.back().y - tessPath.front().y;
                    const double det1 = odx * N1.y - ody * N1.x; // < 0 means N1 is right side of tessPath
                    if (effSide == ProfileSide::Outside) {
                        return (det1 <= 0.0) ? N1 : N2;
                    }
                    return (det1 >= 0.0) ? N1 : N2;
                }
                const double d1 = pointSegmentDistanceSq(probe1, tessPath.front(), tessPath.back());
                const double d2 = pointSegmentDistanceSq(probe2, tessPath.front(), tessPath.back());
                return (d1 >= d2) ? N1 : N2;
            };

            const PointD N_away = pickAwayNormal(p0, T);
            double safeLeadR = requestedLeadR;
            if (srcPoly.isClosed() && tessPath.size() >= 3 && effSide == ProfileSide::Inside) {
                // Clamp Inside lead radius so plunge stays cleanly inside the hollow opening
                double rTest = safeLeadR;
                while (rTest > 0.6) {
                    const PointD arcEntry(p0.x + rTest * N_away.x - rTest * T.x,
                                          p0.y + rTest * N_away.y - rTest * T.y);
                    const PointD arcPeak(p0.x + rTest * N_away.x, p0.y + rTest * N_away.y);
                    const bool okEntry = (Clipper2Lib::PointInPolygon(arcEntry, tessPath) != PointInPolygonResult::IsOutside);
                    const bool okPeak = (Clipper2Lib::PointInPolygon(arcPeak, tessPath) != PointInPolygonResult::IsOutside);
                    if (okEntry && okPeak) break;
                    rTest *= 0.65;
                }
                safeLeadR = std::max(0.5, rTest);
            }

            // Center C of 90-deg tangent lead-in arc entering p0 along tangent T
            const PointD leadInCenter(p0.x + safeLeadR * N_away.x, p0.y + safeLeadR * N_away.y);
            const PointD entryPt(leadInCenter.x - safeLeadR * T.x, leadInCenter.y - safeLeadR * T.y);

            for (double passZ : zPasses) {
                // 1. Rapid move in clear air at safeZ to entry point away from stock edge
                pts.push_back(makeRapidPt(entryPt.x, entryPt.y, safeZ));
                // 2. Vertical plunge in clear air down to pass Z
                pts.push_back(makeFeedPt(entryPt.x, entryPt.y, passZ, plungeRate));
                // 3. Smooth 90-degree tangent Arc Lead-In onto contour start p0
                constexpr int kArcSteps = 16;
                for (int s = 1; s <= kArcSteps; ++s) {
                    const double theta = (static_cast<double>(s) / kArcSteps) * (std::numbers::pi * 0.5);
                    const double px = leadInCenter.x - safeLeadR * std::cos(theta) * T.x - safeLeadR * std::sin(theta) * N_away.x;
                    const double py = leadInCenter.y - safeLeadR * std::cos(theta) * T.y - safeLeadR * std::sin(theta) * N_away.y;
                    pts.push_back(makeFeedPt(px, py, passZ, feedRate));
                }

                // 4. Cut contour
                for (size_t k = 1; k < path.size(); ++k) {
                    pts.push_back(makeFeedPt(path[k].x, path[k].y, passZ, feedRate));
                }
                PointD exitPt = path.back();
                PointD exitT = T;
                if (srcPoly.isClosed()) {
                    const PointD prevExit = exitPt;
                    pts.push_back(makeFeedPt(p0.x, p0.y, passZ, feedRate));
                    exitPt = p0;
                    const double edx = p0.x - prevExit.x;
                    const double edy = p0.y - prevExit.y;
                    const double elen = std::hypot(edx, edy);
                    if (elen > 1e-6) exitT = PointD(edx / elen, edy / elen);

                    // Optional overcut past start point
                    if (params.leadOvercut > 1e-4 && path.size() >= 2) {
                        double remO = params.leadOvercut;
                        size_t oIdx = 0;
                        while (remO > 1e-4 && oIdx + 1 < path.size()) {
                            const PointD cur = path[oIdx];
                            const PointD nxt = path[oIdx + 1];
                            const double segL = std::hypot(nxt.x - cur.x, nxt.y - cur.y);
                            if (segL < 1e-6) { ++oIdx; continue; }
                            if (remO >= segL) {
                                pts.push_back(makeFeedPt(nxt.x, nxt.y, passZ, feedRate));
                                remO -= segL;
                                exitPt = nxt;
                                exitT = PointD((nxt.x - cur.x) / segL, (nxt.y - cur.y) / segL);
                                ++oIdx;
                            } else {
                                const double frac = remO / segL;
                                exitPt = PointD(cur.x + frac * (nxt.x - cur.x), cur.y + frac * (nxt.y - cur.y));
                                exitT = PointD((nxt.x - cur.x) / segL, (nxt.y - cur.y) / segL);
                                pts.push_back(makeFeedPt(exitPt.x, exitPt.y, passZ, feedRate));
                                remO = 0.0;
                            }
                        }
                    }
                } else {
                    const PointD prevExit = path[path.size() - 2];
                    const double edx = exitPt.x - prevExit.x;
                    const double edy = exitPt.y - prevExit.y;
                    const double elen = std::hypot(edx, edy);
                    if (elen > 1e-6) exitT = PointD(edx / elen, edy / elen);
                }

                // 5. Smooth 90-degree tangent Arc Lead-Out off the stock edge before retract
                const PointD exitN = pickAwayNormal(exitPt, exitT);
                const PointD leadOutCenter(exitPt.x + safeLeadR * exitN.x, exitPt.y + safeLeadR * exitN.y);
                PointD retractPt = exitPt;
                for (int s = 1; s <= kArcSteps; ++s) {
                    const double theta = (static_cast<double>(s) / kArcSteps) * (std::numbers::pi * 0.5);
                    retractPt = PointD(
                        leadOutCenter.x - safeLeadR * std::cos(theta) * exitN.x + safeLeadR * std::sin(theta) * exitT.x,
                        leadOutCenter.y - safeLeadR * std::cos(theta) * exitN.y + safeLeadR * std::sin(theta) * exitT.y);
                    pts.push_back(makeFeedPt(retractPt.x, retractPt.y, passZ, feedRate));
                }
                pts.push_back(makeRapidPt(retractPt.x, retractPt.y, safeZ));
            }
        }
    }

    if (pts.empty()) return {};

    // Final retract to home position
    pts.push_back(makeRapidPt(pts.back().x, pts.back().y, params.homeZ));
    pts.push_back(makeRapidPt(params.homeX, params.homeY, params.homeZ));

    ToolpathArcFitter fitter;
    return fitter.fitToolpath(pts, tol);
}

bool CamEngine::extractRightHalfProfile(
    const core::Polyline& poly,
    double tipDiameter,
    std::vector<db::FormProfileNode>& outNodes,
    double& outCutHeight,
    double& outOuterDiameter,
    std::string* outError
) {
    outNodes.clear();
    outCutHeight = 0.0;
    outOuterDiameter = 0.0;

    auto setErr = [&](const std::string& msg) {
        if (outError) *outError = msg;
        return false;
    };

    if (poly.isClosed()) {
        return setErr("Selected vector must be an open right half-profile contour (closed vectors are not supported).");
    }
    const size_t nPts = poly.pointCount();
    if (nPts < 2) {
        return setErr("Selected half-profile must contain at least 2 nodes.");
    }

    struct RawNode {
        double x{0.0};
        double y{0.0};
        double bulge{0.0};
    };
    std::vector<RawNode> rawNodes;
    rawNodes.reserve(nPts);

    for (size_t i = 0; i < nPts; ++i) {
        const auto& nA = poly.nodeAt(i);
        if (i + 1 < nPts) {
            const auto& nB = poly.nodeAt(i + 1);
            if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
                rawNodes.push_back({nA.point.x, nA.point.y, nA.bulge});
                continue;
            }
            if (nA.outgoingSpan == core::SegmentType::Bezier || nA.hasHandleOut || nB.hasHandleIn) {
                const core::Point2D hA = nA.hasHandleOut ? nA.handleOut : nA.point;
                const core::Point2D hB = nB.hasHandleIn ? nB.handleIn : nB.point;
                geometry::CubicBezier bez(nA.point, hA, hB, nB.point);
                const auto bPts = bez.tessellate(0.02);
                for (size_t k = 0; k + 1 < bPts.size(); ++k) {
                    rawNodes.push_back({bPts[k].x, bPts[k].y, 0.0});
                }
                continue;
            }
        }
        rawNodes.push_back({nA.point.x, nA.point.y, 0.0});
    }

    if (rawNodes.size() < 2) {
        return setErr("Selected half-profile produced fewer than 2 valid geometry points.");
    }

    // Orient strictly bottom-to-top (Y- tip -> Y+ shank)
    if (rawNodes.back().y < rawNodes.front().y) {
        const size_t m = rawNodes.size();
        std::vector<RawNode> rev;
        rev.reserve(m);
        for (size_t k = 0; k < m; ++k) {
            const size_t srcIdx = m - 1 - k;
            const double revBulge = (srcIdx > 0) ? -rawNodes[srcIdx - 1].bulge : 0.0;
            rev.push_back({rawNodes[srcIdx].x, rawNodes[srcIdx].y, revBulge});
        }
        rawNodes = std::move(rev);
    }

    const double x0 = rawNodes.front().x;
    const double y0 = rawNodes.front().y;
    const double tipR = std::max(0.0, tipDiameter * 0.5);

    std::vector<db::FormProfileNode> candidate;
    candidate.reserve(rawNodes.size());
    for (const auto& rn : rawNodes) {
        candidate.push_back({(rn.x - x0) + tipR, rn.y - y0, rn.bulge});
    }

    // Reuse FormTool sampler so arcs and segments are validated identically to cutting evaluation
    db::ToolDefinition probeTool;
    probeTool.type = db::ToolType::FormTool;
    probeTool.tipDiameter = tipDiameter;
    probeTool.formProfile = candidate;
    const auto sampled = probeTool.sampleFormProfile(0.01);
    if (sampled.size() < 2) {
        return setErr("Unable to sample valid geometry from selected half-profile.");
    }

    double maxR = 0.0;
    double maxZ = 0.0;
    for (size_t i = 0; i < sampled.size(); ++i) {
        const double r = sampled[i].first - tipR;
        const double z = sampled[i].second;
        if (r > maxR) maxR = r;
        if (z > maxZ) maxZ = z;

        if (i + 1 < sampled.size()) {
            const double nextR = sampled[i + 1].first - tipR;
            const double nextZ = sampled[i + 1].second;
            if (nextZ < z - 1e-3) {
                return setErr(
                    "Invalid profile height (Y decreases along the curve). Draw ONLY the open right half-profile increasing upward (Y- tip to Y+ shank); full symmetric shapes (like a whole 'V') or downward loops are rejected.");
            }
            if (nextR < r - 1e-3) {
                if (rawNodes.back().x < rawNodes.front().x - 1e-3) {
                    return setErr(
                        "Left half-profile detected (X decreases). Draw strictly the RIGHT half-profile moving outward in +X from bottom tip to top.");
                }
                return setErr(
                    "Undercut or overhang detected (X decreases moving upward). Custom Form Tools require X to increase monotonically outward from the axis.");
            }
        }
    }

    if (maxR <= 1e-3) {
        return setErr("Half-profile must have a non-zero radial width (X+ span > 0 mm).");
    }
    if (maxZ <= 1e-3) {
        return setErr("Half-profile must have a non-zero cutting height (Y+ span > 0 mm).");
    }

    outNodes = std::move(candidate);
    outCutHeight = maxZ;
    outOuterDiameter = 2.0 * (maxR + tipR);
    return true;
}

std::vector<postp::ToolpathPoint> CamEngine::generateHalftoneToolpath(
    const core::BitmapLayer& bitmap,
    const std::vector<core::Polyline>& maskVectors,
    const db::ToolDefinition& tool,
    const geometry::HalftoneParams& params,
    double* outDeepestZ
) {
    return geometry::HalftoneEngine::generateToolpathPoints(bitmap, maskVectors, tool, params, outDeepestZ);
}

nlohmann::json CamEngine::halftoneParamsToJson(const geometry::HalftoneParams& p) {
    nlohmann::json j;
    j["pattern"] = static_cast<int>(p.pattern);
    j["output"] = static_cast<int>(p.output);
    j["angle_deg"] = p.patternAngleDeg;
    j["pitch_mm"] = p.pitchMm;
    j["sample_step_mm"] = p.sampleStepMm;
    j["wave_period_mm"] = p.wavePeriodMm;
    j["min_size_mm"] = p.minSizeMm;
    j["max_size_mm"] = p.maxSizeMm;
    j["skip_below_mm"] = p.skipBelowMm;
    j["gamma"] = p.gamma;
    j["invert_tone"] = p.invertTone;
    j["area_weighted"] = p.areaWeighted;
    j["pre_smooth"] = p.preSmooth;
    j["clip_to_vectors"] = p.clipToSelectedVectors;
    j["clip_margin_mm"] = p.clipMarginMm;
    j["max_cut_depth_mm"] = p.maxCutDepthMm;
    j["safe_z"] = p.safeZ;
    j["home_x"] = p.homeX;
    j["home_y"] = p.homeY;
    j["home_z"] = p.homeZ;
    j["bidirectional"] = p.bidirectional;
    j["lift_on_white"] = p.liftOnWhite;
    j["modulate_z_depth"] = p.modulateZDepth;
    j["respect_tool_stepdown"] = p.respectToolStepdown;
    j["bitmap_source_mode"] = p.bitmapSourceMode;
    j["bitmap_layer_id"] = p.bitmapLayerId;
    return j;
}

geometry::HalftoneParams CamEngine::halftoneParamsFromJson(const nlohmann::json& j) {
    geometry::HalftoneParams p;
    if (!j.is_object()) return p;
    const int patInt = j.value("pattern", static_cast<int>(p.pattern));
    if (patInt >= 0 && patInt <= 3) p.pattern = static_cast<geometry::HalftonePattern>(patInt);
    const int outInt = j.value("output", static_cast<int>(p.output));
    if (outInt >= 0 && outInt <= 1) p.output = static_cast<geometry::HalftoneOutput>(outInt);
    p.patternAngleDeg = j.value("angle_deg", p.patternAngleDeg);
    p.pitchMm = j.value("pitch_mm", p.pitchMm);
    p.sampleStepMm = j.value("sample_step_mm", p.sampleStepMm);
    p.wavePeriodMm = j.value("wave_period_mm", p.wavePeriodMm);
    p.minSizeMm = j.value("min_size_mm", p.minSizeMm);
    p.maxSizeMm = j.value("max_size_mm", p.maxSizeMm);
    p.skipBelowMm = j.value("skip_below_mm", p.skipBelowMm);
    p.gamma = j.value("gamma", p.gamma);
    p.invertTone = j.value("invert_tone", p.invertTone);
    p.areaWeighted = j.value("area_weighted", p.areaWeighted);
    p.preSmooth = j.value("pre_smooth", p.preSmooth);
    p.clipToSelectedVectors = j.value("clip_to_vectors", p.clipToSelectedVectors);
    p.clipMarginMm = j.value("clip_margin_mm", p.clipMarginMm);
    p.maxCutDepthMm = j.value("max_cut_depth_mm", p.maxCutDepthMm);
    p.safeZ = j.value("safe_z", p.safeZ);
    p.homeX = j.value("home_x", p.homeX);
    p.homeY = j.value("home_y", p.homeY);
    p.homeZ = j.value("home_z", p.homeZ);
    p.bidirectional = j.value("bidirectional", p.bidirectional);
    p.liftOnWhite = j.value("lift_on_white", p.liftOnWhite);
    p.modulateZDepth = j.value("modulate_z_depth", p.modulateZDepth);
    p.respectToolStepdown = j.value("respect_tool_stepdown", p.respectToolStepdown);
    p.bitmapSourceMode = j.value("bitmap_source_mode", p.bitmapSourceMode);
    p.bitmapLayerId = j.value("bitmap_layer_id", p.bitmapLayerId);
    return p;
}

} // namespace degmill::cam
