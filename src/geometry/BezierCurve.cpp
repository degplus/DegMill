// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "BezierCurve.hpp"
#include <cmath>
#include <algorithm>
#include <numbers>

namespace degmill::geometry {

Point2D CubicBezier::evaluate(double t) const noexcept {
    const double u = 1.0 - t;
    const double tt = t * t;
    const double uu = u * u;
    const double uuu = uu * u;
    const double ttt = tt * t;

    return Point2D(
        uuu * p0.x + 3.0 * uu * t * p1.x + 3.0 * u * tt * p2.x + ttt * p3.x,
        uuu * p0.y + 3.0 * uu * t * p1.y + 3.0 * u * tt * p2.y + ttt * p3.y
    );
}

Point2D CubicBezier::derivative(double t) const noexcept {
    const double u = 1.0 - t;
    const double uu = u * u;
    const double tt = t * t;
    const double ut = u * t;

    return Point2D(
        3.0 * uu * (p1.x - p0.x) + 6.0 * ut * (p2.x - p1.x) + 3.0 * tt * (p3.x - p2.x),
        3.0 * uu * (p1.y - p0.y) + 6.0 * ut * (p2.y - p1.y) + 3.0 * tt * (p3.y - p2.y)
    );
}

Point2D CubicBezier::secondDerivative(double t) const noexcept {
    const double u = 1.0 - t;
    return Point2D(
        6.0 * u * (p2.x - 2.0 * p1.x + p0.x) + 6.0 * t * (p3.x - 2.0 * p2.x + p1.x),
        6.0 * u * (p2.y - 2.0 * p1.y + p0.y) + 6.0 * t * (p3.y - 2.0 * p2.y + p1.y)
    );
}

Point2D CubicBezier::tangent(double t) const noexcept {
    Point2D d = derivative(t);
    double len = d.length();
    if (len > 1e-12) {
        return d / len;
    }
    // Cusp fallback
    if (t < 0.5) {
        Point2D d1 = p1 - p0;
        if (d1.length() > 1e-12) return d1 / d1.length();
        Point2D d2 = p2 - p0;
        if (d2.length() > 1e-12) return d2 / d2.length();
        Point2D d3 = p3 - p0;
        if (d3.length() > 1e-12) return d3 / d3.length();
    } else {
        Point2D d2 = p3 - p2;
        if (d2.length() > 1e-12) return d2 / d2.length();
        Point2D d1 = p3 - p1;
        if (d1.length() > 1e-12) return d1 / d1.length();
        Point2D d0 = p3 - p0;
        if (d0.length() > 1e-12) return d0 / d0.length();
    }
    return Point2D(1.0, 0.0);
}

Point2D CubicBezier::normal(double t) const noexcept {
    Point2D tan = tangent(t);
    return Point2D(-tan.y, tan.x);
}

double CubicBezier::curvature(double t) const noexcept {
    Point2D d1 = derivative(t);
    Point2D d2 = secondDerivative(t);
    double cross = d1.x * d2.y - d1.y * d2.x;
    double denom = std::pow(d1.x * d1.x + d1.y * d1.y, 1.5);
    if (denom < 1e-12) return 0.0;
    return cross / denom;
}

std::pair<CubicBezier, CubicBezier> CubicBezier::subdivide(double t) const {
    const Point2D q0 = p0 + (p1 - p0) * t;
    const Point2D q1 = p1 + (p2 - p1) * t;
    const Point2D q2 = p2 + (p3 - p2) * t;

    const Point2D r0 = q0 + (q1 - q0) * t;
    const Point2D r1 = q1 + (q2 - q1) * t;

    const Point2D s0 = r0 + (r1 - r0) * t;

    return {
        CubicBezier(p0, q0, r0, s0),
        CubicBezier(s0, r1, q2, p3)
    };
}

namespace {
double distToSegment(const Point2D& p, const Point2D& a, const Point2D& b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-12) {
        return p.distanceTo(a);
    }
    double t = ((p.x - a.x) * dx + (p.y - a.y) * dy) / lenSq;
    t = std::clamp(t, 0.0, 1.0);
    Point2D proj(a.x + t * dx, a.y + t * dy);
    return p.distanceTo(proj);
}

void adaptiveTessellate(
    const CubicBezier& bez,
    double maxError,
    int depth,
    std::vector<Point2D>& outPts
) {
    if (depth > 14) {
        outPts.push_back(bez.p3);
        return;
    }

    double d1 = distToSegment(bez.p1, bez.p0, bez.p3);
    double d2 = distToSegment(bez.p2, bez.p0, bez.p3);

    if (std::max(d1, d2) <= maxError) {
        outPts.push_back(bez.p3);
        return;
    }

    auto [left, right] = bez.subdivide(0.5);
    adaptiveTessellate(left, maxError, depth + 1, outPts);
    adaptiveTessellate(right, maxError, depth + 1, outPts);
}
} // namespace

std::vector<Point2D> CubicBezier::tessellate(double maxChordalError) const {
    std::vector<Point2D> pts;
    pts.push_back(p0);
    adaptiveTessellate(*this, maxChordalError, 0, pts);
    return pts;
}

double CubicBezier::approximateLength(int samples) const noexcept {
    if (samples < 1) samples = 1;
    double len = 0.0;
    Point2D prev = p0;
    for (int i = 1; i <= samples; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(samples);
        Point2D curr = evaluate(t);
        len += prev.distanceTo(curr);
        prev = curr;
    }
    return len;
}

BoundingBox2D CubicBezier::exactBoundingBox() const noexcept {
    BoundingBox2D bbox(p0, p3);
    bbox.expandToInclude(p0);
    bbox.expandToInclude(p3);

    auto solveExtrema = [&](double c0, double c1, double c2, double c3, auto&& addRoot) {
        // Derivative: A*t^2 + B*t + C = 0
        const double A = 3.0 * (c3 - 3.0 * c2 + 3.0 * c1 - c0);
        const double B = 6.0 * (c2 - 2.0 * c1 + c0);
        const double C = 3.0 * (c1 - c0);

        if (std::abs(A) < 1e-12) {
            if (std::abs(B) > 1e-12) {
                double t = -C / B;
                if (t > 0.0 && t < 1.0) addRoot(t);
            }
            return;
        }

        double disc = B * B - 4.0 * A * C;
        if (disc >= 0.0) {
            double sqrtDisc = std::sqrt(disc);
            double t1 = (-B + sqrtDisc) / (2.0 * A);
            double t2 = (-B - sqrtDisc) / (2.0 * A);
            if (t1 > 0.0 && t1 < 1.0) addRoot(t1);
            if (t2 > 0.0 && t2 < 1.0) addRoot(t2);
        }
    };

    solveExtrema(p0.x, p1.x, p2.x, p3.x, [&](double t) {
        bbox.expandToInclude(evaluate(t));
    });

    solveExtrema(p0.y, p1.y, p2.y, p3.y, [&](double t) {
        bbox.expandToInclude(evaluate(t));
    });

    return bbox;
}

double CubicBezier::findClosestParameter(const Point2D& queryPt) const noexcept {
    const int N = 32;
    double bestT = 0.0;
    double bestDistSq = queryPt.distanceTo(p0) * queryPt.distanceTo(p0);

    for (int i = 1; i <= N; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(N);
        Point2D pt = evaluate(t);
        double distSq = (pt.x - queryPt.x) * (pt.x - queryPt.x) + (pt.y - queryPt.y) * (pt.y - queryPt.y);
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            bestT = t;
        }
    }

    // Golden section refinement around bestT
    double tMin = std::max(0.0, bestT - 1.0 / N);
    double tMax = std::min(1.0, bestT + 1.0 / N);
    const double phi = (std::sqrt(5.0) - 1.0) * 0.5;

    double a = tMin;
    double b = tMax;
    double c = b - phi * (b - a);
    double d = a + phi * (b - a);

    auto evalDistSq = [&](double t) {
        Point2D p = evaluate(t);
        return (p.x - queryPt.x) * (p.x - queryPt.x) + (p.y - queryPt.y) * (p.y - queryPt.y);
    };

    double fc = evalDistSq(c);
    double fd = evalDistSq(d);

    for (int iter = 0; iter < 30; ++iter) {
        if (fc < fd) {
            b = d;
            d = c;
            fd = fc;
            c = b - phi * (b - a);
            fc = evalDistSq(c);
        } else {
            a = c;
            c = d;
            fc = fd;
            d = a + phi * (b - a);
            fd = evalDistSq(d);
        }
    }

    return (a + b) * 0.5;
}

void CubicBezier::alignSmooth(
    const Point2D& nodePt,
    Point2D& handleIn,
    Point2D& handleOut,
    bool movingIn
) {
    if (movingIn) {
        Point2D vin = handleIn - nodePt;
        double lin = vin.length();
        if (lin > 1e-12) {
            Point2D dir = vin / lin;
            double lout = (handleOut - nodePt).length();
            if (lout < 1e-6) lout = lin;
            handleOut = nodePt - dir * lout;
        }
    } else {
        Point2D vout = handleOut - nodePt;
        double lout = vout.length();
        if (lout > 1e-12) {
            Point2D dir = vout / lout;
            double lin = (handleIn - nodePt).length();
            if (lin < 1e-6) lin = lout;
            handleIn = nodePt - dir * lin;
        }
    }
}

void CubicBezier::alignSymmetric(
    const Point2D& nodePt,
    Point2D& handleIn,
    Point2D& handleOut,
    bool movingIn
) {
    if (movingIn) {
        Point2D vin = handleIn - nodePt;
        handleOut = nodePt - vin;
    } else {
        Point2D vout = handleOut - nodePt;
        handleIn = nodePt - vout;
    }
}

} // namespace degmill::geometry
