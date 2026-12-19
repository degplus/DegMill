// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ArcFitter.hpp"
#include "BiarcConverter.hpp"
#include "ArcOffsetEngine.hpp"
#include <cmath>
#include <numbers>
#include <algorithm>

namespace degmill::geometry {

namespace {

// Minimum angular span (radians) an accepted arc must cover (~2 degrees).
constexpr double kMinArcSweep = 2.0 * std::numbers::pi / 180.0;

double pointLineDistance(const Point2D& pt, const Point2D& a, const Point2D& b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-12) return pt.distanceTo(a);
    const double t = std::clamp(((pt.x - a.x) * dx + (pt.y - a.y) * dy) / lenSq, 0.0, 1.0);
    return pt.distanceTo(Point2D(a.x + t * dx, a.y + t * dy));
}

// Kasa algebraic circle fit (normalized moments) followed by a geometric
// Gauss-Newton refinement. Used only for full closed rings, where the Kasa
// bias vanishes.
bool fitCircleRing(const std::vector<Point2D>& pts, Point2D& outCenter, double& outRadius) {
    const size_t n = pts.size();
    if (n < 3) return false;

    double sx = 0.0, sy = 0.0, sx2 = 0.0, sy2 = 0.0, sxy = 0.0, sx3 = 0.0, sy3 = 0.0;
    for (const auto& p : pts) {
        sx += p.x;
        sy += p.y;
        sx2 += p.x * p.x;
        sy2 += p.y * p.y;
        sxy += p.x * p.y;
        const double r2 = p.x * p.x + p.y * p.y;
        sx3 += p.x * r2;
        sy3 += p.y * r2;
    }

    const double fn = static_cast<double>(n);
    const double sxn = sx / fn;
    const double syn = sy / fn;
    const double m11 = sx2 / fn - sxn * sxn;
    const double m22 = sy2 / fn - syn * syn;
    const double m12 = sxy / fn - sxn * syn;
    const double m33 = sx3 / fn;
    const double m3y = sy3 / fn;
    const double ez = m11 + m22 + sxn * sxn + syn * syn; // E[x^2 + y^2]
    const double mx = m33 - sxn * ez;
    const double my = m3y - syn * ez;
    const double det = m11 * m22 - m12 * m12;
    if (std::abs(det) < 1e-12) return false;

    double ccx = (m22 * mx - m12 * my) / (2.0 * det);
    double ccy = (m11 * my - m12 * mx) / (2.0 * det);
    double rr = std::sqrt(std::max(0.0, ez - 2.0 * (ccx * sxn + ccy * syn) + ccx * ccx + ccy * ccy));
    if (rr < 1e-6 || !std::isfinite(rr)) return false;

    for (int it = 0; it < 25; ++it) {
        double a00 = 0.0, a01 = 0.0, a02 = 0.0, a11 = 0.0, a12 = 0.0, a22 = 0.0;
        double b0 = 0.0, b1 = 0.0, b2 = 0.0;
        for (const auto& p : pts) {
            const double dx = p.x - ccx;
            const double dy = p.y - ccy;
            const double d = std::hypot(dx, dy);
            if (d < 1e-9) continue;
            const double res = d - rr;
            const double j0 = -dx / d;
            const double j1 = -dy / d;
            const double j2 = -1.0;
            a00 += j0 * j0; a01 += j0 * j1; a02 += j0 * j2;
            a11 += j1 * j1; a12 += j1 * j2; a22 += j2 * j2;
            b0 -= j0 * res; b1 -= j1 * res; b2 -= j2 * res;
        }
        const double detN = a00 * (a11 * a22 - a12 * a12) - a01 * (a01 * a22 - a12 * a02)
            + a02 * (a01 * a12 - a11 * a02);
        if (std::abs(detN) < 1e-18) break;
        const double d0 = b0 * (a11 * a22 - a12 * a12) - a01 * (b1 * a22 - a12 * b2)
            + a02 * (b1 * a12 - a11 * b2);
        const double d1 = a00 * (b1 * a22 - a12 * b2) - b0 * (a01 * a22 - a12 * a02)
            + a02 * (a01 * b2 - b1 * a02);
        const double d2 = a00 * (a11 * b2 - b1 * a12) - a01 * (a01 * b2 - b1 * a02)
            + b0 * (a01 * a12 - a11 * a02);
        const double dcx = d0 / detN;
        const double dcy = d1 / detN;
        const double dr = d2 / detN;
        ccx += dcx;
        ccy += dcy;
        rr += dr;
        if (std::abs(dcx) + std::abs(dcy) + std::abs(dr) < 1e-9) break;
    }
    if (rr < 1e-6 || !std::isfinite(rr)) return false;

    outCenter = Point2D(ccx, ccy);
    outRadius = rr;
    return true;
}

// Exact circle through 3 points; returns false when the points are collinear.
bool circleFrom3Points(const Point2D& p1, const Point2D& p2, const Point2D& p3,
                       Point2D& outCenter, double& outRadius) {
    const double d = 2.0 * (p1.x * (p2.y - p3.y) + p2.x * (p3.y - p1.y) + p3.x * (p1.y - p2.y));
    if (std::abs(d) < 1e-9) return false;
    const double p1s = p1.x * p1.x + p1.y * p1.y;
    const double p2s = p2.x * p2.x + p2.y * p2.y;
    const double p3s = p3.x * p3.x + p3.y * p3.y;
    const double cx = (p1s * (p2.y - p3.y) + p2s * (p3.y - p1.y) + p3s * (p1.y - p2.y)) / d;
    const double cy = (p1s * (p3.x - p2.x) + p2s * (p1.x - p3.x) + p3s * (p2.x - p1.x)) / d;
    const Point2D center(cx, cy);
    const double radius = center.distanceTo(p1);
    if (radius < 1e-6 || !std::isfinite(radius)) return false;
    outCenter = center;
    outRadius = radius;
    return true;
}

// Geometric Gauss-Newton refinement of an initial circle fit.
void refineCircleGN(const std::vector<Point2D>& pts, Point2D& center, double& radius) {
    double ccx = center.x;
    double ccy = center.y;
    double rr = radius;
    for (int it = 0; it < 25; ++it) {
        double a00 = 0.0, a01 = 0.0, a02 = 0.0, a11 = 0.0, a12 = 0.0, a22 = 0.0;
        double b0 = 0.0, b1 = 0.0, b2 = 0.0;
        for (const auto& p : pts) {
            const double dx = p.x - ccx;
            const double dy = p.y - ccy;
            const double d = std::hypot(dx, dy);
            if (d < 1e-9) continue;
            const double res = d - rr;
            const double j0 = -dx / d;
            const double j1 = -dy / d;
            const double j2 = -1.0;
            a00 += j0 * j0; a01 += j0 * j1; a02 += j0 * j2;
            a11 += j1 * j1; a12 += j1 * j2; a22 += j2 * j2;
            b0 -= j0 * res; b1 -= j1 * res; b2 -= j2 * res;
        }
        const double detN = a00 * (a11 * a22 - a12 * a12) - a01 * (a01 * a22 - a12 * a02)
            + a02 * (a01 * a12 - a11 * a02);
        if (std::abs(detN) < 1e-18) break;
        const double d0 = b0 * (a11 * a22 - a12 * a12) - a01 * (b1 * a22 - a12 * b2)
            + a02 * (b1 * a12 - a11 * b2);
        const double d1 = a00 * (b1 * a22 - a12 * b2) - b0 * (a01 * a22 - a12 * a02)
            + a02 * (a01 * b2 - b1 * a02);
        const double d2 = a00 * (a11 * b2 - b1 * a12) - a01 * (a01 * b2 - b1 * a02)
            + b0 * (a01 * a12 - a11 * a02);
        const double dcx = d0 / detN;
        const double dcy = d1 / detN;
        const double dr = d2 / detN;
        ccx += dcx;
        ccy += dcy;
        rr += dr;
        if (std::abs(dcx) + std::abs(dcy) + std::abs(dr) < 1e-9) break;
    }
    center = Point2D(ccx, ccy);
    radius = rr;
}

double maxCircleDeviation(const std::vector<Point2D>& pts, const Point2D& center, double radius) {
    double maxDev = 0.0;
    for (const auto& p : pts) {
        maxDev = std::max(maxDev, std::abs(p.distanceTo(center) - radius));
    }
    return maxDev;
}

// Deviation of the points to the *arc segment* (not the full circle): points
// whose angular projection falls outside the swept range are measured against
// the nearest arc endpoint. This rejects the huge circles that a pure radial
// test would accept for runs mixing a short arc with collinear points.
double maxArcSegmentDeviation(const std::vector<Point2D>& pts, const Point2D& center,
                              double radius, double a0, double sweep) {
    const double span = std::abs(sweep);
    const double mid = a0 + sweep * 0.5;
    double maxDev = 0.0;
    for (const auto& p : pts) {
        double ang = std::atan2(p.y - center.y, p.x - center.x);
        // Normalize around the middle of the swept range so that points near
        // the far end (beyond +-pi from the start) stay inside the segment.
        while (ang - mid > std::numbers::pi) ang -= 2.0 * std::numbers::pi;
        while (ang - mid < -std::numbers::pi) ang += 2.0 * std::numbers::pi;
        const double rel = sweep >= 0.0 ? (ang - a0) : (a0 - ang);
        if (rel >= -1e-9 && rel <= span + 1e-9) {
            maxDev = std::max(maxDev, std::abs(p.distanceTo(center) - radius));
        } else {
            const double nearest = rel < 0.0 ? a0 : (a0 + sweep);
            const Point2D endPt(center.x + radius * std::cos(nearest),
                                center.y + radius * std::sin(nearest));
            maxDev = std::max(maxDev, p.distanceTo(endPt));
        }
    }
    return maxDev;
}

double runSweep(const std::vector<Point2D>& window, const Point2D& center) {
    double total = 0.0;
    for (size_t k = 0; k + 1 < window.size(); ++k) {
        double da = std::atan2(window[k + 1].y - center.y, window[k + 1].x - center.x)
            - std::atan2(window[k].y - center.y, window[k].x - center.x);
        while (da > std::numbers::pi) da -= 2.0 * std::numbers::pi;
        while (da < -std::numbers::pi) da += 2.0 * std::numbers::pi;
        total += da;
    }
    return total;
}

// Samples the emitted arc and measures the distance back to the original
// polyline run (one-sided Hausdorff). This rejects huge circles that pass
// near each source point but whose arc shape drifts far away between them.
double maxArcBackDeviation(const std::vector<Point2D>& window, const Point2D& center,
                           double radius, double a0, double sweep) {
    const int samples = std::max(8, static_cast<int>(std::ceil(std::abs(sweep) / (5.0 * std::numbers::pi / 180.0))) + 1);
    double maxDev = 0.0;
    for (int s = 0; s <= samples; ++s) {
        const double a = a0 + sweep * (static_cast<double>(s) / samples);
        const Point2D pt(center.x + radius * std::cos(a), center.y + radius * std::sin(a));
        double d = 1e18;
        for (size_t k = 0; k + 1 < window.size(); ++k) {
            d = std::min(d, pointLineDistance(pt, window[k], window[k + 1]));
        }
        maxDev = std::max(maxDev, d);
    }
    return maxDev;
}

double ringSignedArea(const std::vector<Point2D>& pts) {
    const size_t m = pts.size();
    if (m < 3) return 0.0;
    double area = 0.0;
    for (size_t i = 0; i < m; ++i) {
        const size_t j = (i + 1) % m;
        area += pts[i].x * pts[j].y - pts[j].x * pts[i].y;
    }
    return area * 0.5;
}

enum class RunKind {
    Line,
    Arc
};

struct FitRun {
    size_t start{0};
    size_t end{0}; // inclusive; for closed rings end may be m (duplicated first point)
    RunKind kind{RunKind::Line};
    Point2D center{0.0, 0.0};
    double radius{0.0};
};

// Total signed sweep along the run's point sequence around the circle center.
void emitArcRun(Polyline& result, const FitRun& run,
                const std::vector<Point2D>& pts, size_t m, bool isClosed) {
    const Point2D& pStart = pts[run.start % m];
    const Point2D& pEnd = pts[run.end % m];
    const double a0 = std::atan2(pStart.y - run.center.y, pStart.x - run.center.x);
    std::vector<Point2D> window;
    window.reserve(run.end - run.start + 1);
    for (size_t k = run.start; k <= run.end; ++k) {
        window.push_back(pts[k % m]);
    }
    const double sweep = runSweep(window, run.center);

    const int arcSegments = std::max(1, static_cast<int>(std::ceil(std::abs(sweep) / (0.5 * std::numbers::pi))));
    const double segSweep = sweep / static_cast<double>(arcSegments);
    const double bulge = std::tan(segSweep * 0.25);

    // Start node: attach outgoing arc span
    if (!result.empty() && result.nodes().back().point.distanceTo(pStart) < 1e-9) {
        auto& lastNode = result.nodes().back();
        lastNode.outgoingSpan = SegmentType::Arc;
        lastNode.bulge = bulge;
    } else {
        Node2D startNode(pStart, NodeType::Corner, SegmentType::Arc, bulge);
        result.addNode(startNode);
    }

    for (int s = 1; s < arcSegments; ++s) {
        const double a = a0 + segSweep * static_cast<double>(s);
        const Point2D pt(run.center.x + run.radius * std::cos(a),
                         run.center.y + run.radius * std::sin(a));
        Node2D midNode(pt, NodeType::Corner, SegmentType::Arc, bulge);
        result.addNode(midNode);
    }

    if (isClosed && run.end % m == 0 && !result.empty()) {
        // Closed ring: the arc ends at first node; closure completes the span
    } else {
        Node2D endNode(pEnd, NodeType::Corner);
        result.addNode(endNode);
    }
}

void emitCircleRun(Polyline& result, const Point2D& center, double radius,
                   const std::vector<Point2D>& pts) {
    const double a0 = std::atan2(pts[0].y - center.y, pts[0].x - center.x);
    const bool ccw = ringSignedArea(pts) > 0.0;
    const double segSweep = (ccw ? 0.5 : -0.5) * std::numbers::pi;
    const double bulge = std::tan(segSweep * 0.25);

    if (!result.empty()) {
        auto& firstNode = result.nodes().front();
        firstNode.outgoingSpan = SegmentType::Arc;
        firstNode.bulge = bulge;
    }

    for (int s = 1; s < 4; ++s) {
        const double a = a0 + static_cast<double>(s) * segSweep;
        const Point2D pt(center.x + radius * std::cos(a), center.y + radius * std::sin(a));
        Node2D midNode(pt, NodeType::Corner, SegmentType::Arc, bulge);
        result.addNode(midNode);
    }
}

} // namespace

Polyline ArcFitter::fitArcs(
    const std::vector<Point2D>& points,
    bool isClosed,
    double tolerance
) {
    Polyline result(isClosed);
    const size_t n = points.size();
    if (n == 0) return result;
    if (n < 3) {
        for (const auto& p : points) {
            result.addNode(Node2D(p, NodeType::Corner));
        }
        return result;
    }

    // Deduplicate consecutive points
    std::vector<Point2D> pts;
    pts.reserve(n);
    for (const auto& p : points) {
        if (pts.empty() || pts.back().distanceTo(p) > 1e-7) {
            pts.push_back(p);
        }
    }
    if (isClosed && pts.size() > 1 && pts.front().distanceTo(pts.back()) < 1e-7) {
        pts.pop_back(); // drop duplicate closure point
    }
    if (pts.size() < 3) {
        for (const auto& p : pts) {
            result.addNode(Node2D(p, NodeType::Corner));
        }
        return result;
    }

    // Fast path: if the closed ring is geometrically a circle within tolerance,
    // emit 4 exact cubic Bezier quadrants (standard Canonical circle model).
    if (isClosed && pts.size() >= 8) {
        Polyline tempPoly(pts, true);
        Point2D c;
        double r = 0.0;
        if (tempPoly.isCircle(c, r)) {
            return Polyline::createCircle(c, r);
        }
    }

    const size_t m = pts.size();
    // Closed rings scan the linear sequence [0..m] (first point duplicated at
    // index m); open paths scan [0..m-1].
    const size_t seqLen = isClosed ? m + 1 : m;
    const size_t lastIndex = seqLen - 1;

    auto at = [&](size_t k) -> const Point2D& {
        return pts[isClosed ? (k % m) : k];
    };

    // Grow runs with an anchored sliding window: a run [i..j] is accepted
    // while either a straight line or a circle fits all its points within the
    // tolerance. Runs always contain at least 2 points.
    std::vector<FitRun> runs;
    size_t i = 0;
    while (i < lastIndex) {
        FitRun run;
        run.start = i;
        run.end = i + 1;
        run.kind = RunKind::Line;

        for (size_t j = i + 2; j <= lastIndex; ++j) {
            const Point2D& p0 = at(i);
            const Point2D& p1 = at(j);

            // Line acceptance is looser than the point noise: dense arc
            // samples deviate from their chord by up to ~2x the noise, and a
            // straight run that passes with such a deviation is still visually
            // correct and preferred over a (possibly unstable) circle fit.
            const double lineTolerance = tolerance * 2.0;
            double lineDev = 0.0;
            for (size_t k = i + 1; k < j; ++k) {
                lineDev = std::max(lineDev, pointLineDistance(at(k), p0, p1));
                if (lineDev > lineTolerance) break;
            }
            const bool lineOk = lineDev <= lineTolerance;

            bool arcOk = false;
            Point2D center{0.0, 0.0};
            double radius = 0.0;
            // Circle acceptance is also looser than the line noise: the
            // 3-point circle through noisy samples (Clipper2 arc tolerance)
            // carries a natural radial deviation of about twice the noise.
            const double arcTolerance = tolerance * 2.0;
            if (j - i + 1 >= 3 || (isClosed && j == m && i == 0)) {
                const size_t midIdx = i + (j - i) / 2;
                const bool fullRing = isClosed && j == m && i == 0;
                if (fullRing) {
                    // Full ring: use the Kasa fit (bias vanishes on complete rings)
                    std::vector<Point2D> ring(pts.begin(), pts.end());
                    if (fitCircleRing(ring, center, radius)) {
                        const double fullRingTol = std::max(arcTolerance * 2.0, std::max(0.1, radius * 0.005));
                        if (maxCircleDeviation(ring, center, radius) <= fullRingTol) {
                            arcOk = true;
                        }
                    }
                } else if (circleFrom3Points(at(i), at(midIdx), at(j), center, radius)) {
                    // Reject circles whose radius is implausible for the run
                    // chord (points are almost collinear).
                    const double chord = p0.distanceTo(p1);
                    if (radius <= 100.0 * std::max(chord, 1e-6)) {
                        std::vector<Point2D> window;
                        window.reserve(j - i + 1);
                        for (size_t k = i; k <= j; ++k) {
                            window.push_back(at(k));
                        }
                        refineCircleGN(window, center, radius);
                        const double a0 = std::atan2(window.front().y - center.y,
                                                     window.front().x - center.x);
                        const double sweep = runSweep(window, center);
                        // A tiny sweep means the fit is indistinguishable from
                        // a straight line (huge unstable circles): require the
                        // arc to cover a meaningful angular span. The arc must
                        // also stay within tolerance of the source polyline
                        // (points-to-arc AND arc-to-points; the back deviation
                        // inherits the chord-vs-arc sagitta of the polyline).
                        if (maxArcSegmentDeviation(window, center, radius, a0, sweep) <= arcTolerance
                            && maxArcBackDeviation(window, center, radius, a0, sweep) <= arcTolerance) {
                            arcOk = true;
                        }
                    }
                }
            }

            if (!lineOk && !arcOk) break;
            run.end = j;
            const double chord = p0.distanceTo(p1);
            const bool hasCurvature = arcOk && (radius <= 200.0 * std::max(chord, 1e-6));
            if (hasCurvature) {
                run.kind = RunKind::Arc;
                run.center = center;
                run.radius = radius;
            } else if (lineOk) {
                run.kind = RunKind::Line;
            } else if (arcOk) {
                run.kind = RunKind::Arc;
                run.center = center;
                run.radius = radius;
            }
        }

        if (isClosed && run.end > m) {
            run.end = m; // truncate the final run at the duplicated point
        }

        if (run.kind == RunKind::Arc) {
            std::vector<Point2D> rWin;
            for (size_t k = run.start; k <= run.end; ++k) rWin.push_back(at(k));
            if (std::abs(runSweep(rWin, run.center)) < kMinArcSweep) {
                run.kind = RunKind::Line;
            }
        }

        runs.push_back(run);
        i = run.end;
        if (isClosed && i >= m) break;
        if (!isClosed && i >= m - 1) break;
    }

    // A closed ring covered by a single arc over the whole sequence is a full
    // circle.
    const bool fullCircle = isClosed && runs.size() == 1
        && runs.front().kind == RunKind::Arc
        && runs.front().start == 0 && runs.front().end == m;

    result.addNode(Node2D(at(0), NodeType::Corner));

    if (fullCircle) {
        emitCircleRun(result, runs.front().center, runs.front().radius, pts);
    } else {
        for (const auto& run : runs) {
            if (run.kind == RunKind::Arc) {
                emitArcRun(result, run, pts, m, isClosed);
            } else {
                // Line run: only the end node is new (the start node is shared
                // with the previous run or is the first node).
                if (isClosed && run.end == m) continue; // implicit closure
                result.addNode(Node2D(at(run.end), NodeType::Corner));
            }
        }
    }

    return result;
}

Polyline ArcFitter::fitArcs(
    const Polyline& poly,
    double tolerance,
    bool preserveSharpCorners,
    double cornerAngleDeg
) {
    if (poly.pointCount() < 3) return poly;

    // Check if polyline has Bezier handles. If so, convert Beziers to arcs via BiarcConverter.
    bool hasBeziers = false;
    for (size_t i = 0; i < poly.pointCount(); ++i) {
        const auto& node = poly.nodeAt(i);
        if (node.hasHandleIn || node.hasHandleOut) {
            hasBeziers = true;
            break;
        }
    }
    if (hasBeziers) {
        auto segs = BiarcConverter::convertPolyline(poly, tolerance);
        return ArcOffsetEngine::toPolyline(segs, poly.isClosed());
    }

    std::vector<Point2D> pts;
    pts.reserve(poly.pointCount());
    for (size_t i = 0; i < poly.pointCount(); ++i) {
        const auto& p = poly.nodeAt(i).point;
        if (pts.empty() || pts.back().distanceTo(p) > 1e-7) {
            pts.push_back(p);
        }
    }
    if (poly.isClosed() && pts.size() > 1 && pts.front().distanceTo(pts.back()) < 1e-7) {
        pts.pop_back();
    }

    if (!preserveSharpCorners) {
        return fitArcs(pts, poly.isClosed(), tolerance);
    }

    const size_t n = pts.size();
    if (n < 3) return poly;

    // Fast path: if closed and geometrically a circle, fit full circle
    if (poly.isClosed() && n >= 8) {
        Point2D c;
        double r = 0.0;
        if (poly.isCircle(c, r)) {
            return Polyline::createCircle(c, r);
        }
    }

    // Detect sharp corner indices
    std::vector<size_t> sharpCorners;
    const double radThresh = cornerAngleDeg * std::numbers::pi / 180.0;
    const double cosThresh = std::cos(radThresh);

    const size_t checkCount = poly.isClosed() ? n : (n > 2 ? n - 2 : 0);
    const size_t startIdx = poly.isClosed() ? 0 : 1;

    for (size_t k = 0; k < checkCount; ++k) {
        const size_t idx = startIdx + k;
        const size_t prevIdx = (idx + n - 1) % n;
        const size_t nextIdx = (idx + 1) % n;

        const Point2D v1(pts[idx].x - pts[prevIdx].x, pts[idx].y - pts[prevIdx].y);
        const Point2D v2(pts[nextIdx].x - pts[idx].x, pts[nextIdx].y - pts[idx].y);
        const double l1 = std::hypot(v1.x, v1.y);
        const double l2 = std::hypot(v2.x, v2.y);
        if (l1 < 1e-7 || l2 < 1e-7) continue;

        // Turning angle between incoming direction and outgoing direction:
        // dot = cos(turning_angle)
        // If turning_angle >= cornerAngleDeg, then dot <= cosThresh
        const double dot = (v1.x * v2.x + v1.y * v2.y) / (l1 * l2);
        if (dot <= cosThresh) {
            sharpCorners.push_back(idx);
        }
    }

    if (sharpCorners.empty()) {
        return fitArcs(pts, poly.isClosed(), tolerance);
    }

    if (poly.isClosed()) {
        if (sharpCorners.size() == 1) {
            const size_t c = sharpCorners[0];
            std::vector<Point2D> rotPts;
            rotPts.reserve(n + 1);
            for (size_t i = 0; i <= n; ++i) {
                rotPts.push_back(pts[(c + i) % n]);
            }
            auto fitted = fitArcs(rotPts, false, tolerance);
            if (fitted.pointCount() > 2 && fitted.nodes().back().point.distanceTo(fitted.nodes().front().point) < 1e-6) {
                const auto lastSpan = fitted.nodes()[fitted.pointCount() - 2].outgoingSpan;
                const double lastBulge = fitted.nodes()[fitted.pointCount() - 2].bulge;
                fitted.nodes().pop_back();
                fitted.nodes().back().outgoingSpan = lastSpan;
                fitted.nodes().back().bulge = lastBulge;
            }
            fitted.setClosed(true);
            return fitted;
        }

        // Multiple sharp corners in closed polyline
        Polyline result(true);
        for (size_t c = 0; c < sharpCorners.size(); ++c) {
            const size_t cStart = sharpCorners[c];
            const size_t cEnd = sharpCorners[(c + 1) % sharpCorners.size()];

            std::vector<Point2D> chainPts;
            size_t curr = cStart;
            while (true) {
                chainPts.push_back(pts[curr]);
                if (curr == cEnd) break;
                curr = (curr + 1) % n;
            }

            Polyline sub(false);
            if (chainPts.size() >= 3) {
                sub = fitArcs(chainPts, false, tolerance);
            } else {
                for (const auto& p : chainPts) sub.addPoint(p);
            }

            if (sub.pointCount() < 2) continue;

            if (result.empty()) {
                // Add all nodes except the last one (cEnd)
                for (size_t i = 0; i + 1 < sub.pointCount(); ++i) {
                    result.addNode(sub.nodeAt(i));
                }
            } else {
                // Update last node's outgoing span from sub's first node
                auto& lastNode = result.nodes().back();
                lastNode.outgoingSpan = sub.nodeAt(0).outgoingSpan;
                lastNode.bulge = sub.nodeAt(0).bulge;
                // Add nodes from 1 to pointCount - 2
                for (size_t i = 1; i + 1 < sub.pointCount(); ++i) {
                    result.addNode(sub.nodeAt(i));
                }
            }

            if (c + 1 == sharpCorners.size()) {
                // The very last subchain ends at c0. Transfer span from sub[N-2] to lastNode.
                auto& lastNode = result.nodes().back();
                const auto& subBeforeEnd = sub.nodeAt(sub.pointCount() - 2);
                lastNode.outgoingSpan = subBeforeEnd.outgoingSpan;
                lastNode.bulge = subBeforeEnd.bulge;
            } else {
                // Add the corner node cEnd
                const auto& subBeforeEnd = sub.nodeAt(sub.pointCount() - 2);
                if (result.pointCount() > 0) {
                    result.nodes().back().outgoingSpan = subBeforeEnd.outgoingSpan;
                    result.nodes().back().bulge = subBeforeEnd.bulge;
                }
                result.addNode(Node2D(pts[cEnd], NodeType::Corner));
            }
        }
        return result;
    } else {
        // Open polyline
        std::vector<size_t> breaks;
        breaks.push_back(0);
        for (size_t sc : sharpCorners) {
            if (sc != 0 && sc != n - 1) {
                breaks.push_back(sc);
            }
        }
        breaks.push_back(n - 1);

        Polyline result(false);
        for (size_t b = 0; b + 1 < breaks.size(); ++b) {
            const size_t bStart = breaks[b];
            const size_t bEnd = breaks[b + 1];

            std::vector<Point2D> chainPts;
            for (size_t i = bStart; i <= bEnd; ++i) {
                chainPts.push_back(pts[i]);
            }

            Polyline sub(false);
            if (chainPts.size() >= 3) {
                sub = fitArcs(chainPts, false, tolerance);
            } else {
                for (const auto& p : chainPts) sub.addPoint(p);
            }

            if (sub.pointCount() < 2) continue;

            if (result.empty()) {
                for (size_t i = 0; i < sub.pointCount(); ++i) {
                    result.addNode(sub.nodeAt(i));
                }
            } else {
                auto& lastNode = result.nodes().back();
                lastNode.outgoingSpan = sub.nodeAt(0).outgoingSpan;
                lastNode.bulge = sub.nodeAt(0).bulge;
                for (size_t i = 1; i < sub.pointCount(); ++i) {
                    result.addNode(sub.nodeAt(i));
                }
            }
        }
        return result;
    }
}

} // namespace degmill::geometry