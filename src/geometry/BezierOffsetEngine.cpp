// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "BezierOffsetEngine.hpp"
#include "ArcFitter.hpp"
#include "BezierCurve.hpp"
#include "clipper2/clipper.h"
#include <algorithm>
#include <cmath>

namespace degmill::geometry {

namespace {

// Maximum recursive subdivision depth (2^6 = 64 sub-spans per original span
// worst case). The geometric error criterion typically stops after 2-4 levels;
// deep recursion is what makes CAM-grade accuracy reachable on spans with
// variable curvature (e.g. ellipse parallels are not exact Beziers).
constexpr int kMaxSubdivDepth = 6;

// Minimum span chord length below which further subdivision is skipped.
constexpr double kMinChordLength = 1e-4;

// ---------------------------------------------------------------------------
// Right normal consistent with ClipperEngine convention (tangent.y, -tangent.x).
// ---------------------------------------------------------------------------
inline Point2D curveNormal(const CubicBezier& bez, double t) {
    const Point2D tan = bez.tangent(t);
    return Point2D(tan.y, -tan.x);
}

// ---------------------------------------------------------------------------
// Offset a single cubic Bézier span using multi-point least-squares fitted
// Tiller–Hanson. The single scale factor s is fitted so the offset curve
// matches the exact normal offsets at t = 0.25, 0.5 and 0.75 (the midpoint
// only left the quarter points with large residual error on tight spans).
// ---------------------------------------------------------------------------
CubicBezier offsetSpanTillerHanson(const CubicBezier& bez, double delta) {
    const Point2D n0 = curveNormal(bez, 0.0);
    const Point2D n1 = curveNormal(bez, 1.0);

    const Point2D q0 = Point2D(bez.p0.x + n0.x * delta, bez.p0.y + n0.y * delta);
    const Point2D q3 = Point2D(bez.p3.x + n1.x * delta, bez.p3.y + n1.y * delta);

    // Tangent vectors at endpoints
    const Point2D t0 = bez.p1 - bez.p0;
    const Point2D t1 = bez.p3 - bez.p2;

    double num = 0.0;
    double den = 0.0;
    constexpr double kFitT[3] = {0.25, 0.5, 0.75};
    for (const double t : kFitT) {
        const double u = 1.0 - t;
        const Point2D pExact = bez.evaluate(t);
        const Point2D nExact = curveNormal(bez, t);
        const Point2D qExact(pExact.x + nExact.x * delta, pExact.y + nExact.y * delta);

        const double a = u * u * (1.0 + 2.0 * t);
        const double c = t * t * (3.0 - 2.0 * t);
        const Point2D base(a * q0.x + c * q3.x, a * q0.y + c * q3.y);
        const Point2D d(3.0 * u * t * (u * t0.x - t * t1.x),
                        3.0 * u * t * (u * t0.y - t * t1.y));
        const double dSq = d.x * d.x + d.y * d.y;
        if (dSq < 1e-12) continue;
        num += d.x * (qExact.x - base.x) + d.y * (qExact.y - base.y);
        den += dSq;
    }

    double s = 1.0;
    if (den > 1e-8) {
        s = num / den;
    }
    
    // Allow 's' to be small or slightly negative for deep inward offsets (fish-tails).
    // If it goes wild, fallback to the ratio of the new chord to the old chord.
    if (s < -1.0 || s > 4.0 || std::isnan(s)) {
        double origChord = bez.p0.distanceTo(bez.p3);
        if (origChord > 1e-6) {
            s = q0.distanceTo(q3) / origChord;
        } else {
            s = 1.0;
        }
    }

    Point2D q1 = Point2D(q0.x + t0.x * s, q0.y + t0.y * s);
    Point2D q2 = Point2D(q3.x - t1.x * s, q3.y - t1.y * s);

    return CubicBezier(q0, q1, q2, q3);
}

// ---------------------------------------------------------------------------
// Measure the true geometric distance from the offset curve to true normal offsets.
// ---------------------------------------------------------------------------
double measureOffsetError(const CubicBezier& original, const CubicBezier& offsetApprox, double delta) {
    double maxErr = 0.0;
    constexpr int kSamples = 5;
    for (int i = 1; i < kSamples; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(kSamples);
        const Point2D pOrig = original.evaluate(t);
        const Point2D nOrig = curveNormal(original, t);
        const double nLen = std::hypot(nOrig.x, nOrig.y);
        if (nLen < 1e-9) continue;
        const Point2D pExact(
            pOrig.x + nOrig.x / nLen * delta,
            pOrig.y + nOrig.y / nLen * delta
        );

        const double u = offsetApprox.findClosestParameter(pExact);
        const Point2D pOnCurve = offsetApprox.evaluate(u);
        const double err = pExact.distanceTo(pOnCurve);
        if (err > maxErr) maxErr = err;
    }
    return maxErr;
}

// ---------------------------------------------------------------------------
// Recursively subdivide and offset a single Bézier span.
// ---------------------------------------------------------------------------
void subdivideAndOffset(
    const CubicBezier& bez,
    double delta,
    double tolerance,
    int depth,
    std::vector<CubicBezier>& outSpans
) {
    const double chordLen = bez.p0.distanceTo(bez.p3);
    if (chordLen < kMinChordLength) {
        return;
    }

    CubicBezier approx = offsetSpanTillerHanson(bez, delta);
    const double err = measureOffsetError(bez, approx, delta);

    if (err <= tolerance || depth >= kMaxSubdivDepth) {
        outSpans.push_back(approx);
        return;
    }

    auto [left, right] = bez.subdivide(0.5);
    subdivideAndOffset(left, delta, tolerance, depth + 1, outSpans);
    subdivideAndOffset(right, delta, tolerance, depth + 1, outSpans);
}

// ---------------------------------------------------------------------------
// Cross product check for segment intersection.
// ---------------------------------------------------------------------------
bool segmentsCross(const Point2D& a, const Point2D& b, const Point2D& c, const Point2D& d, Point2D& outInter) {
    const double ax = b.x - a.x, ay = b.y - a.y;
    const double bx = d.x - c.x, by = d.y - c.y;
    const double denom = ax * by - ay * bx;
    if (std::abs(denom) < 1e-12) return false;
    const double cx2 = c.x - a.x, cy2 = c.y - a.y;
    const double t = (cx2 * by - cy2 * bx) / denom;
    const double u = (cx2 * ay - cy2 * ax) / denom;
    constexpr double kEps = 1e-7;
    if (t > kEps && t < 1.0 - kEps && u > kEps && u < 1.0 - kEps) {
        outInter = Point2D(a.x + t * ax, a.y + t * ay);
        return true;
    }
    return false;
}

std::vector<Point2D> removeSelfIntersectionLoop(std::vector<Point2D> pts, std::vector<Point2D>& outCutPoints) {
    for (size_t pass = 0; pass < 16; ++pass) {
        if (pts.size() < 6) break;
        bool removed = false;
        for (size_t i = 0; i + 2 < pts.size(); ++i) {
            for (size_t j = i + 2; j + 1 < pts.size(); ++j) {
                Point2D inter;
                if (segmentsCross(pts[i], pts[i + 1], pts[j], pts[j + 1], inter)) {
                    std::vector<Point2D> out;
                    out.reserve(pts.size() - (j - i));
                    out.insert(out.end(), pts.begin(), pts.begin() + static_cast<long>(i + 1));
                    out.push_back(inter);
                    outCutPoints.push_back(inter);
                    out.insert(out.end(), pts.begin() + static_cast<long>(j + 1), pts.end());
                    pts = std::move(out);
                    removed = true;
                    break;
                }
            }
            if (removed) break;
        }
        if (!removed) break;
    }
    return pts;
}

// ---------------------------------------------------------------------------
// Sample a Polyline into dense points for loop detection.
// ---------------------------------------------------------------------------
std::vector<Point2D> samplePolyline(const Polyline& poly, int stepsPerSpan) {
    std::vector<Point2D> pts;
    const size_t n = poly.pointCount();
    const size_t segCount = poly.isClosed() ? n : (n > 0 ? n - 1 : 0);

    for (size_t i = 0; i < segCount; ++i) {
        const auto& nA = poly.nodeAt(i);
        const auto& nB = poly.nodeAt((i + 1) % n);
        const bool isCurve = nA.hasHandleOut || nB.hasHandleIn;

        if (!isCurve) {
            if (pts.empty() || pts.back().distanceTo(nA.point) > 1e-6) {
                pts.push_back(nA.point);
            }
            pts.push_back(nB.point);
        } else {
            Point2D cp1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            Point2D cp2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            CubicBezier bez(nA.point, cp1, cp2, nB.point);
            for (int s = (pts.empty() ? 0 : 1); s <= stepsPerSpan; ++s) {
                const double t = static_cast<double>(s) / static_cast<double>(stepsPerSpan);
                pts.push_back(bez.evaluate(t));
            }
        }
    }
    return pts;
}

// ---------------------------------------------------------------------------
// Build a straight-line offset segment between two nodes.
// ---------------------------------------------------------------------------
CubicBezier straightSpanOffset(const Point2D& p0, const Point2D& p3, double delta) {
    const Point2D dir = p3 - p0;
    const double len = dir.length();
    Point2D n(0.0, 1.0);
    if (len > 1e-9) {
        n = Point2D(dir.y / len, -dir.x / len);
    }
    const Point2D q0(p0.x + n.x * delta, p0.y + n.y * delta);
    const Point2D q3(p3.x + n.x * delta, p3.y + n.y * delta);
    const Point2D q1(q0.x + (q3.x - q0.x) / 3.0, q0.y + (q3.y - q0.y) / 3.0);
    const Point2D q2(q0.x + (q3.x - q0.x) * 2.0 / 3.0, q0.y + (q3.y - q0.y) * 2.0 / 3.0);
    return CubicBezier(q0, q1, q2, q3);
}

// ---------------------------------------------------------------------------
// Average geometric error of an offset polyline against exact normal offsets.
// Used as a guard to detect spurious loop trims on the convex side.
// ---------------------------------------------------------------------------
double measurePolylineOffsetError(const Polyline& orig, const Polyline& off, double delta) {
    std::vector<Point2D> offPts;
    const size_t n = off.pointCount();
    offPts.reserve(n * 24);
    for (size_t i = 0; i + 1 < n; ++i) {
        const auto& nA = off.nodeAt(i);
        const auto& nB = off.nodeAt(i + 1);
        if (nA.hasHandleOut || nB.hasHandleIn) {
            const Point2D cp1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const Point2D cp2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            const CubicBezier b(nA.point, cp1, cp2, nB.point);
            for (int s = 1; s <= 24; ++s) {
                offPts.push_back(b.evaluate(static_cast<double>(s) / 24.0));
            }
        } else {
            offPts.push_back(nA.point);
            offPts.push_back(nB.point);
        }
    }
    if (offPts.empty()) return 0.0;

    double sum = 0.0;
    size_t count = 0;
    const size_t m = orig.pointCount();
    for (size_t i = 0; i + 1 < m; ++i) {
        const auto& nA = orig.nodeAt(i);
        const auto& nB = orig.nodeAt(i + 1);
        if (!nA.hasHandleOut && !nB.hasHandleIn) continue;
        const Point2D cp1 = nA.hasHandleOut ? nA.handleOut : nA.point;
        const Point2D cp2 = nB.hasHandleIn ? nB.handleIn : nB.point;
        const CubicBezier b(nA.point, cp1, cp2, nB.point);
        for (int s = 1; s <= 24; ++s) {
            const double t = static_cast<double>(s) / 24.0;
            const Point2D p = b.evaluate(t);
            const Point2D nrm = curveNormal(b, t);
            const double nLen = std::hypot(nrm.x, nrm.y);
            if (nLen < 1e-9) continue;
            const Point2D exact(p.x + nrm.x / nLen * delta, p.y + nrm.y / nLen * delta);
            double best = 1e18;
            for (const auto& q : offPts) {
                const double d = exact.distanceTo(q);
                if (d < best) best = d;
            }
            if (best < 1e17) {
                sum += best;
                ++count;
            }
        }
    }
    return count > 0 ? sum / count : 0.0;
}

} // anonymous namespace

// ===========================================================================
// PUBLIC API
// ===========================================================================

Polyline BezierOffsetEngine::offsetOpen(
    const Polyline& poly,
    double delta,
    JoinType joinType,
    double miterLimit,
    double tolerance
) {
    if (poly.pointCount() < 2 || std::abs(delta) < 1e-9) {
        return poly;
    }

    const size_t count = poly.pointCount();

    // 1. Offset each span independently
    struct SpanResult {
        std::vector<CubicBezier> subSpans;
        bool wasStraight = false;
        bool endIsSmooth = true;
    };
    std::vector<SpanResult> allSpans;
    allSpans.reserve(count - 1);

    for (size_t i = 0; i + 1 < count; ++i) {
        const auto& nA = poly.nodeAt(i);
        const auto& nB = poly.nodeAt(i + 1);
        const bool isCurve = nA.hasHandleOut || nB.hasHandleIn;

        SpanResult sr;
        sr.endIsSmooth = (nB.type != NodeType::Corner) || nB.hasHandleIn || (i + 2 < count && poly.nodeAt(i + 2).hasHandleIn);
        if (!isCurve) {
            sr.wasStraight = true;
            sr.subSpans.push_back(straightSpanOffset(nA.point, nB.point, delta));
        } else {
            Point2D cp1 = nA.hasHandleOut ? nA.handleOut : (nA.point + (nB.point - nA.point) * (1.0 / 3.0));
            Point2D cp2 = nB.hasHandleIn ? nB.handleIn : (nA.point + (nB.point - nA.point) * (2.0 / 3.0));
            CubicBezier origSpan(nA.point, cp1, cp2, nB.point);
            subdivideAndOffset(origSpan, delta, tolerance, 0, sr.subSpans);
        }
        allSpans.push_back(std::move(sr));
    }

    // 2. Flatten sub-spans with metadata
    struct SubSpanInfo {
        CubicBezier span;
        bool isLastOfOriginal = false;
        bool originalEndWasSmooth = true;
    };
    std::vector<SubSpanInfo> flatSpans;
    for (size_t si = 0; si < allSpans.size(); ++si) {
        const auto& sr = allSpans[si];
        for (size_t j = 0; j < sr.subSpans.size(); ++j) {
            SubSpanInfo info;
            info.span = sr.subSpans[j];
            info.isLastOfOriginal = (j == sr.subSpans.size() - 1);
            info.originalEndWasSmooth = sr.endIsSmooth;
            flatSpans.push_back(info);
        }
    }

    if (flatSpans.empty()) return poly;

    // 3. Assemble polyline with smooth node linking and corner joins
    Polyline result(false);

    // Start node
    Node2D startNode(flatSpans.front().span.p0, NodeType::Smooth);
    startNode.hasHandleOut = true;
    startNode.handleOut = flatSpans.front().span.p1;
    result.addNode(startNode);

    // Interior junctions
    for (size_t k = 0; k + 1 < flatSpans.size(); ++k) {
        const auto& spA = flatSpans[k].span;
        const auto& spB = flatSpans[k + 1].span;
        const bool isSmoothJunction = !flatSpans[k].isLastOfOriginal || flatSpans[k].originalEndWasSmooth || (spA.p3.distanceTo(spB.p0) < 1e-3);

        if (isSmoothJunction) {
            Node2D midNode((spA.p3 + spB.p0) * 0.5, NodeType::Smooth);
            midNode.hasHandleIn = true;
            midNode.handleIn = spA.p2;
            midNode.hasHandleOut = true;
            midNode.handleOut = spB.p1;
            result.addNode(midNode);
        } else {
            // Corner join between spA and spB
            Point2D prevTan = spA.p3 - spA.p2;
            Point2D nextTan = spB.p1 - spB.p0;
            double pLen = prevTan.length();
            double nLen = nextTan.length();
            if (pLen > 1e-9) prevTan = prevTan / pLen;
            if (nLen > 1e-9) nextTan = nextTan / nLen;

            const double dot = std::clamp(prevTan.x * nextTan.x + prevTan.y * nextTan.y, -1.0, 1.0);
            const double theta = std::acos(dot);
            const double cross = prevTan.x * nextTan.y - prevTan.y * nextTan.x;
            const bool isOutside = (cross * delta) < 0.0;

            if (isOutside && theta > 0.02) {
                if (joinType == JoinType::Round) {
                    const double R = std::abs(delta);
                    const double kappa = (4.0 / 3.0) * std::tan(theta * 0.25);
                    const double hLen = R * kappa;

                    Node2D nStart(spA.p3, NodeType::Smooth);
                    nStart.hasHandleIn = true;
                    nStart.handleIn = spA.p2;
                    nStart.hasHandleOut = true;
                    nStart.handleOut = Point2D(spA.p3.x + prevTan.x * hLen, spA.p3.y + prevTan.y * hLen);
                    result.addNode(nStart);

                    Node2D nEnd(spB.p0, NodeType::Smooth);
                    nEnd.hasHandleIn = true;
                    nEnd.handleIn = Point2D(spB.p0.x - nextTan.x * hLen, spB.p0.y - nextTan.y * hLen);
                    nEnd.hasHandleOut = true;
                    nEnd.handleOut = spB.p1;
                    result.addNode(nEnd);
                } else if (joinType == JoinType::Miter) {
                    const double sinHalf = std::sin(theta * 0.5);
                    bool miterOk = false;
                    if (sinHalf > 1e-9 && (1.0 / sinHalf) <= (1.0 + miterLimit)) {
                        const double denom = prevTan.x * (-nextTan.y) - prevTan.y * (-nextTan.x);
                        if (std::abs(denom) > 1e-12) {
                            const double cx = spB.p0.x - spA.p3.x;
                            const double cy = spB.p0.y - spA.p3.y;
                            const double t1 = (cx * (-nextTan.y) - cy * (-nextTan.x)) / denom;
                            const Point2D miterPt(spA.p3.x + prevTan.x * t1, spA.p3.y + prevTan.y * t1);
                            Node2D mNode(miterPt, NodeType::Corner);
                            mNode.hasHandleIn = true;
                            mNode.handleIn = spA.p2;
                            mNode.hasHandleOut = true;
                            mNode.handleOut = spB.p1;
                            result.addNode(mNode);
                            miterOk = true;
                        }
                    }
                    if (!miterOk) {
                        Node2D nStart(spA.p3, NodeType::Corner);
                        nStart.hasHandleIn = true;
                        nStart.handleIn = spA.p2;
                        result.addNode(nStart);

                        Node2D nEnd(spB.p0, NodeType::Corner);
                        nEnd.hasHandleOut = true;
                        nEnd.handleOut = spB.p1;
                        result.addNode(nEnd);
                    }
                } else {
                    Node2D nStart(spA.p3, NodeType::Corner);
                    nStart.hasHandleIn = true;
                    nStart.handleIn = spA.p2;
                    result.addNode(nStart);

                    Node2D nEnd(spB.p0, NodeType::Corner);
                    nEnd.hasHandleOut = true;
                    nEnd.handleOut = spB.p1;
                    result.addNode(nEnd);
                }
            } else {
                Node2D jNode((spA.p3 + spB.p0) * 0.5, NodeType::Corner);
                jNode.hasHandleIn = true;
                jNode.handleIn = spA.p2;
                jNode.hasHandleOut = true;
                jNode.handleOut = spB.p1;
                result.addNode(jNode);
            }
        }
    }

    // End node
    Node2D endNode(flatSpans.back().span.p3, NodeType::Smooth);
    endNode.hasHandleIn = true;
    endNode.handleIn = flatSpans.back().span.p2;
    result.addNode(endNode);

    if (result.pointCount() < 2) return poly;

    // 4. Detect and remove self-intersection loops (fish-tail trim)
    const double preTrimErr = delta > 0.0 ? measurePolylineOffsetError(poly, result, delta) : 0.0;
    std::vector<Point2D> sampledPts = samplePolyline(result, 30);
    std::vector<Point2D> cutPoints;
    sampledPts = removeSelfIntersectionLoop(std::move(sampledPts), cutPoints);

    if (!cutPoints.empty() && sampledPts.size() >= 2) {
        Polyline fitted = Polyline::smoothFitToBeziers(sampledPts, false);
        if (fitted.pointCount() < 2) {
            fitted = ArcFitter::fitArcs(sampledPts, false, tolerance);
        }
        if (fitted.pointCount() < 2) return result;

        // Tag cut points as Corner (Sharp), preserving handles for smoothness
        for (const auto& cutPt : cutPoints) {
            for (size_t k = 1; k + 1 < fitted.pointCount(); ++k) {
                if (fitted.nodeAt(k).point.distanceTo(cutPt) < 1.0) {
                    fitted.nodeAt(k).type = NodeType::Corner;
                }
            }
        }

        // Anchor endpoints to exact offset positions
        const auto& origStart = poly.nodeAt(0);
        const auto& origEnd = poly.nodeAt(count - 1);
        Point2D startNormal(0.0, 1.0);
        {
            Point2D tangDir = (origStart.hasHandleOut ? origStart.handleOut : poly.nodeAt(1).point) - origStart.point;
            double tLen = tangDir.length();
            if (tLen > 1e-9) {
                tangDir = tangDir / tLen;
                startNormal = Point2D(tangDir.y, -tangDir.x);
            }
        }
        fitted.nodeAt(0).point = Point2D(
            origStart.point.x + startNormal.x * delta,
            origStart.point.y + startNormal.y * delta
        );

        Point2D endNormal(0.0, 1.0);
        {
            Point2D tangDir = origEnd.point - (origEnd.hasHandleIn ? origEnd.handleIn : poly.nodeAt(count - 2).point);
            double tLen = tangDir.length();
            if (tLen > 1e-9) {
                tangDir = tangDir / tLen;
                endNormal = Point2D(tangDir.y, -tangDir.x);
            }
        }
        const size_t lastFit = fitted.pointCount() - 1;
        fitted.nodeAt(lastFit).point = Point2D(
            origEnd.point.x + endNormal.x * delta,
            origEnd.point.y + endNormal.y * delta
        );

        // Guard (convex side only): discard the trim if it degrades the geometry.
        // On the concave side (delta < 0) loop removal is intentional.
        if (delta > 0.0) {
            const double postTrimErr = measurePolylineOffsetError(poly, fitted, delta);
            const double preSize = std::max(result.boundingBox().width(), result.boundingBox().height());
            const double postSize = std::max(fitted.boundingBox().width(), fitted.boundingBox().height());
            const bool bboxShrunk = preSize > 1e-6 && postSize < preSize * 0.7;
            if (postTrimErr > preTrimErr * 1.5 || bboxShrunk) {
                return result;
            }
        }

        return fitted;
    }

    // 5. Anchor start and end tangents to match original curve direction
    {
        const auto& origStart = poly.nodeAt(0);
        Point2D origT0 = (origStart.hasHandleOut ? origStart.handleOut : poly.nodeAt(1).point) - origStart.point;
        const double lenT0 = origT0.length();
        if (lenT0 > 1e-6) {
            origT0 = origT0 / lenT0;
            auto& firstNode = result.nodeAt(0);
            if (firstNode.hasHandleOut) {
                double hLen = (firstNode.handleOut - firstNode.point).length();
                if (hLen < 1e-3) hLen = 1.0;
                firstNode.handleOut = Point2D(firstNode.point.x + origT0.x * hLen, firstNode.point.y + origT0.y * hLen);
            }
        }
    }
    {
        const size_t lastOrig = poly.pointCount() - 1;
        const auto& origEnd = poly.nodeAt(lastOrig);
        Point2D origT1 = origEnd.point - (origEnd.hasHandleIn ? origEnd.handleIn : poly.nodeAt(lastOrig - 1).point);
        const double lenT1 = origT1.length();
        if (lenT1 > 1e-6) {
            origT1 = origT1 / lenT1;
            const size_t lastFit = result.pointCount() - 1;
            auto& lastNode = result.nodeAt(lastFit);
            if (lastNode.hasHandleIn) {
                double hLen = (lastNode.point - lastNode.handleIn).length();
                if (hLen < 1e-3) hLen = 1.0;
                lastNode.handleIn = Point2D(lastNode.point.x - origT1.x * hLen, lastNode.point.y - origT1.y * hLen);
            }
        }
    }

    return result;
}

std::vector<Polyline> BezierOffsetEngine::offsetClosed(
    const Polyline& poly,
    double delta,
    JoinType joinType,
    double miterLimit,
    double tolerance
) {
    if (poly.pointCount() < 3 || std::abs(delta) < 1e-9) {
        return {poly};
    }

    const size_t count = poly.pointCount();
    const bool wasClockwise = poly.isClockwise();
    const double effectiveDelta = wasClockwise ? -delta : delta;

    // 1. Offset each span independently (closed: n spans for n nodes)
    struct SpanResult {
        std::vector<CubicBezier> subSpans;
        bool wasStraight = false;
    };
    std::vector<SpanResult> allSpans;
    allSpans.reserve(count);

    for (size_t i = 0; i < count; ++i) {
        const auto& nA = poly.nodeAt(i);
        const auto& nB = poly.nodeAt((i + 1) % count);
        const bool isCurve = nA.hasHandleOut || nB.hasHandleIn;

        SpanResult sr;
        if (!isCurve) {
            sr.wasStraight = true;
            sr.subSpans.push_back(straightSpanOffset(nA.point, nB.point, effectiveDelta));
        } else {
            Point2D cp1 = nA.hasHandleOut ? nA.handleOut : (nA.point + (nB.point - nA.point) * (1.0 / 3.0));
            Point2D cp2 = nB.hasHandleIn ? nB.handleIn : (nA.point + (nB.point - nA.point) * (2.0 / 3.0));
            CubicBezier origSpan(nA.point, cp1, cp2, nB.point);
            subdivideAndOffset(origSpan, effectiveDelta, tolerance, 0, sr.subSpans);
        }
        allSpans.push_back(std::move(sr));
    }

    // 2. Build direct analytical closed Bézier polyline
    struct SubSpanInfo {
        CubicBezier span;
        bool isLastOfOriginal = false;
        bool originalEndWasSmooth = true;
    };
    std::vector<SubSpanInfo> flatSpans;
    for (size_t si = 0; si < allSpans.size(); ++si) {
        const auto& sr = allSpans[si];
        for (size_t j = 0; j < sr.subSpans.size(); ++j) {
            SubSpanInfo info;
            info.span = sr.subSpans[j];
            info.isLastOfOriginal = (j == sr.subSpans.size() - 1);
            const auto& nNext = poly.nodeAt((si + 1) % count);
            info.originalEndWasSmooth = (nNext.type != NodeType::Corner) || nNext.hasHandleIn || nNext.hasHandleOut;
            flatSpans.push_back(info);
        }
    }

    Polyline directClosed(true);
    for (size_t k = 0; k < flatSpans.size(); ++k) {
        const size_t nextK = (k + 1) % flatSpans.size();
        const auto& spA = flatSpans[k].span;
        const auto& spB = flatSpans[nextK].span;
        const bool isSmooth = !flatSpans[k].isLastOfOriginal || flatSpans[k].originalEndWasSmooth || (spA.p3.distanceTo(spB.p0) < 1e-3);

        if (isSmooth) {
            Node2D midNode((spA.p3 + spB.p0) * 0.5, NodeType::Smooth);
            midNode.hasHandleIn = true;
            midNode.handleIn = spA.p2;
            midNode.hasHandleOut = true;
            midNode.handleOut = spB.p1;
            directClosed.addNode(midNode);
        } else {
            // Corner join
            Point2D prevTan = spA.p3 - spA.p2;
            Point2D nextTan = spB.p1 - spB.p0;
            double pLen = prevTan.length();
            double nLen = nextTan.length();
            if (pLen > 1e-9) prevTan = prevTan / pLen;
            if (nLen > 1e-9) nextTan = nextTan / nLen;

            const double dot = std::clamp(prevTan.x * nextTan.x + prevTan.y * nextTan.y, -1.0, 1.0);
            const double theta = std::acos(dot);
            const double cross = prevTan.x * nextTan.y - prevTan.y * nextTan.x;
            const bool isOutside = (cross * effectiveDelta) < 0.0;

            if (isOutside && theta > 0.02) {
                if (joinType == JoinType::Round) {
                    const double R = std::abs(delta);
                    const double kappa = (4.0 / 3.0) * std::tan(theta * 0.25);
                    const double hLen = R * kappa;

                    Node2D nStart(spA.p3, NodeType::Smooth);
                    nStart.hasHandleIn = true;
                    nStart.handleIn = spA.p2;
                    nStart.hasHandleOut = true;
                    nStart.handleOut = Point2D(spA.p3.x + prevTan.x * hLen, spA.p3.y + prevTan.y * hLen);
                    directClosed.addNode(nStart);

                    Node2D nEnd(spB.p0, NodeType::Smooth);
                    nEnd.hasHandleIn = true;
                    nEnd.handleIn = Point2D(spB.p0.x - nextTan.x * hLen, spB.p0.y - nextTan.y * hLen);
                    nEnd.hasHandleOut = true;
                    nEnd.handleOut = spB.p1;
                    directClosed.addNode(nEnd);
                } else if (joinType == JoinType::Miter) {
                    const double sinHalf = std::sin(theta * 0.5);
                    bool miterOk = false;
                    if (sinHalf > 1e-9 && (1.0 / sinHalf) <= (1.0 + miterLimit)) {
                        const double denom = prevTan.x * (-nextTan.y) - prevTan.y * (-nextTan.x);
                        if (std::abs(denom) > 1e-12) {
                            const double cx = spB.p0.x - spA.p3.x;
                            const double cy = spB.p0.y - spA.p3.y;
                            const double t1 = (cx * (-nextTan.y) - cy * (-nextTan.x)) / denom;
                            const Point2D miterPt(spA.p3.x + prevTan.x * t1, spA.p3.y + prevTan.y * t1);
                            Node2D mNode(miterPt, NodeType::Corner);
                            mNode.hasHandleIn = true;
                            mNode.handleIn = spA.p2;
                            mNode.hasHandleOut = true;
                            mNode.handleOut = spB.p1;
                            directClosed.addNode(mNode);
                            miterOk = true;
                        }
                    }
                    if (!miterOk) {
                        Node2D nStart(spA.p3, NodeType::Corner);
                        nStart.hasHandleIn = true;
                        nStart.handleIn = spA.p2;
                        directClosed.addNode(nStart);

                        Node2D nEnd(spB.p0, NodeType::Corner);
                        nEnd.hasHandleOut = true;
                        nEnd.handleOut = spB.p1;
                        directClosed.addNode(nEnd);
                    }
                } else {
                    Node2D nStart(spA.p3, NodeType::Corner);
                    nStart.hasHandleIn = true;
                    nStart.handleIn = spA.p2;
                    directClosed.addNode(nStart);

                    Node2D nEnd(spB.p0, NodeType::Corner);
                    nEnd.hasHandleOut = true;
                    nEnd.handleOut = spB.p1;
                    directClosed.addNode(nEnd);
                }
            } else {
                Node2D jNode((spA.p3 + spB.p0) * 0.5, NodeType::Corner);
                jNode.hasHandleIn = true;
                jNode.handleIn = spA.p2;
                jNode.hasHandleOut = true;
                jNode.handleOut = spB.p1;
                directClosed.addNode(jNode);
            }
        }
    }

    const double origArea = std::abs(poly.area());

    // Check for inward collapse (penetration across opposing walls)
    if (delta < 0.0) {
        if (directClosed.isClockwise() != wasClockwise || std::abs(directClosed.area()) >= origArea) {
            return {};
        }
        const double requiredDist = std::abs(delta) * 0.6;
        size_t invalidCount = 0;
        for (size_t i = 0; i < directClosed.pointCount(); ++i) {
            if (poly.distanceToPoint(directClosed.nodeAt(i).point) < requiredDist) {
                invalidCount++;
            }
        }
        if (invalidCount > directClosed.pointCount() / 2) {
            return {};
        }
    }

    // 3. Convert to dense points for Clipper2 validation
    std::vector<Point2D> densePts = samplePolyline(directClosed, 20);
    if (densePts.empty()) return {};

    Clipper2Lib::PathD clipperPath;
    clipperPath.reserve(densePts.size());
    for (const auto& pt : densePts) {
        clipperPath.push_back(Clipper2Lib::PointD(pt.x, pt.y));
    }

    const bool clipperClockwise = (Clipper2Lib::Area(clipperPath) < 0.0);
    if (clipperClockwise) {
        std::reverse(clipperPath.begin(), clipperPath.end());
    }

    Clipper2Lib::PathsD paths = {clipperPath};
    Clipper2Lib::ClipperD clipper;
    clipper.AddSubject(paths);
    Clipper2Lib::PathsD solution;
    clipper.Execute(Clipper2Lib::ClipType::Union, Clipper2Lib::FillRule::NonZero, solution);

    if (solution.empty()) {
        return {};
    }

    // 4. If Clipper2 resolved to a single clean island without pinch, return the direct Bézier polyline!
    if (solution.size() == 1) {
        const double solArea = std::abs(Clipper2Lib::Area(solution[0]));
        const double dirArea = std::abs(directClosed.area());
        if (delta < 0.0 && solArea < origArea * 0.005) {
            return {}; // Inward collapse
        }
        // If areas match within 15%, the direct Bézier polyline is topologically clean!
        if (dirArea > 1e-4 && std::abs(solArea - dirArea) / solArea < 0.15) {
            if (wasClockwise != directClosed.isClockwise()) {
                directClosed.reverse();
            }
            return {directClosed};
        }
    }

    // 5. If multiple islands or severe pinch/crossing, reconstruct each island via ArcFitter
    std::vector<Polyline> result;
    for (const auto& solPath : solution) {
        if (solPath.size() < 3) continue;

        std::vector<Point2D> pts;
        pts.reserve(solPath.size());
        for (const auto& pt : solPath) {
            pts.emplace_back(pt.x, pt.y);
        }

        Polyline fitted = ArcFitter::fitArcs(pts, true, tolerance);

        if (delta < 0.0 && std::abs(fitted.area()) < origArea * 0.005) {
            continue;
        }

        if (wasClockwise != fitted.isClockwise()) {
            fitted.reverse();
        }

        result.push_back(std::move(fitted));
    }

    return result;
}

} // namespace degmill::geometry
