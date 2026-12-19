// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "BiarcConverter.hpp"
#include <cmath>
#include <numbers>
#include <algorithm>

namespace degmill::geometry {

// ---------------------------------------------------------------------------
// ArcSegment factory helpers
// ---------------------------------------------------------------------------

ArcSegment ArcSegment::makeLine(const Point2D& start, const Point2D& end) {
    ArcSegment seg;
    seg.kind = Line;
    seg.p0 = start;
    seg.p1 = end;
    return seg;
}

ArcSegment ArcSegment::makeArc(const Point2D& start, const Point2D& end,
                               const Point2D& center, double radius,
                               double startAngle, double sweep) {
    ArcSegment seg;
    seg.kind = Arc;
    seg.p0 = start;
    seg.p1 = end;
    seg.center = center;
    seg.radius = radius;
    seg.startAngle = startAngle;
    seg.sweep = sweep;
    return seg;
}

namespace {

// ---------------------------------------------------------------------------
// Inflection point detection for cubic Bezier
// ---------------------------------------------------------------------------

// Find parameter values where the curvature changes sign (inflection points).
// For a cubic Bezier, this is where B'(t) × B''(t) = 0, which yields a
// quadratic in t. Returns 0, 1, or 2 values in (0, 1).
std::vector<double> findInflectionPoints(const CubicBezier& bez) {
    // B'(t) = 3[(1-t)^2 (P1-P0) + 2(1-t)t (P2-P1) + t^2 (P3-P2)]
    // B''(t) = 6[(1-t)(P2 - 2P1 + P0) + t(P3 - 2P2 + P1)]
    // Cross product B'(t) × B''(t) = ax*by - ay*bx where a=B', b=B''
    // This simplifies to a quadratic At^2 + Bt + C = 0

    const Point2D d1 = bez.p1 - bez.p0;
    const Point2D d2 = bez.p2 - bez.p1;
    const Point2D d3 = bez.p3 - bez.p2;

    // Coefficients of B'(t) as quadratic in t:
    // B'(t) = 3 * [a*t^2 + b*t + c] where:
    const Point2D a(d3.x - 2.0 * d2.x + d1.x, d3.y - 2.0 * d2.y + d1.y);
    const Point2D b(2.0 * (d2.x - d1.x), 2.0 * (d2.y - d1.y));
    const Point2D c = d1;

    // B''(t) = 6 * [a*t + b/2]  (derivative of B'/3)
    // Cross B'×B'' = (a*t^2+b*t+c) × (2*a*t+b) [the factor 18 cancels]
    // Expanding: cross = (a×b)*t^2 + 2*(a×a)*t^3 + ... but simpler:
    // Let's compute directly: cross(t) = B'x*B''y - B'y*B''x
    // B'  = 3*(a*t^2 + b*t + c)
    // B'' = 6*(a*t + b/2)
    // cross = 18 * [(at^2+bt+c)×(at+b/2)]
    // = 18 * [a×a*t^3 + a×b/2*t^2 + b×a*t^2 + b×b/2*t + c×a*t + c×b/2]
    // Since a×a = 0:
    // = 18 * [(a×b/2 + b×a)*t^2 + (b×b/2 + c×a)*t + c×b/2]
    // Note a×b = -(b×a), so a×b/2 + b×a = a×b/2 - a×b = -a×b/2
    // Also b×b = 0
    // = 18 * [(-a×b/2)*t^2 + (c×a)*t + c×b/2]
    // Dividing out constants: quadratic in t with coefficients:

    auto cross2d = [](const Point2D& u, const Point2D& v) {
        return u.x * v.y - u.y * v.x;
    };

    const double cAB = cross2d(a, b);
    const double cCA = cross2d(c, a);
    const double cCB = cross2d(c, b);

    // Quadratic: cAB * t^2 - 2*cCA * t - cCB = 0
    std::vector<double> roots;

    if (std::abs(cAB) < 1e-12) {
        // Linear or constant
        if (std::abs(cCA) > 1e-12) {
            const double t = -cCB / (2.0 * cCA);
            if (t > 1e-6 && t < 1.0 - 1e-6) {
                roots.push_back(t);
            }
        }
        return roots;
    }

    const double disc = 4.0 * cCA * cCA + 4.0 * cAB * cCB;
    if (disc < 0.0) return roots;

    const double sqrtDisc = std::sqrt(disc);
    const double t1 = (2.0 * cCA + sqrtDisc) / (2.0 * cAB);
    const double t2 = (2.0 * cCA - sqrtDisc) / (2.0 * cAB);

    if (t1 > 1e-6 && t1 < 1.0 - 1e-6) roots.push_back(t1);
    if (t2 > 1e-6 && t2 < 1.0 - 1e-6 && std::abs(t2 - t1) > 1e-6) {
        roots.push_back(t2);
    }

    std::sort(roots.begin(), roots.end());
    return roots;
}

// ---------------------------------------------------------------------------
// Biarc fitting for a monotone-curvature Bezier piece
// ---------------------------------------------------------------------------

// Check if a Bezier is effectively straight (all control points within
// tolerance of the chord p0→p3).
bool isEffectivelyStraight(const CubicBezier& bez, double tolerance) {
    const Point2D chord = bez.p3 - bez.p0;
    const double chordLen = chord.length();
    if (chordLen < 1e-9) return true;

    // Distance of control points to the chord line
    const Point2D n(-chord.y / chordLen, chord.x / chordLen);
    const double d1 = std::abs((bez.p1 - bez.p0).x * n.x + (bez.p1 - bez.p0).y * n.y);
    const double d2 = std::abs((bez.p2 - bez.p0).x * n.x + (bez.p2 - bez.p0).y * n.y);
    return std::max(d1, d2) <= tolerance;
}

// Fit a single circular arc through the start, midpoint, and end of a Bezier.
// Returns false if the points are collinear or the arc is degenerate.
bool fitArcToPoints(const Point2D& pStart, const Point2D& pMid, const Point2D& pEnd,
                    Point2D& outCenter, double& outRadius) {
    const double d = 2.0 * (pStart.x * (pMid.y - pEnd.y) +
                            pMid.x * (pEnd.y - pStart.y) +
                            pEnd.x * (pStart.y - pMid.y));
    if (std::abs(d) < 1e-9) return false;

    const double s1 = pStart.x * pStart.x + pStart.y * pStart.y;
    const double s2 = pMid.x * pMid.x + pMid.y * pMid.y;
    const double s3 = pEnd.x * pEnd.x + pEnd.y * pEnd.y;

    const double cx = (s1 * (pMid.y - pEnd.y) + s2 * (pEnd.y - pStart.y) +
                       s3 * (pStart.y - pMid.y)) / d;
    const double cy = (s1 * (pEnd.x - pMid.x) + s2 * (pStart.x - pEnd.x) +
                       s3 * (pMid.x - pStart.x)) / d;

    outCenter = Point2D(cx, cy);
    outRadius = outCenter.distanceTo(pStart);
    return outRadius > 1e-9 && std::isfinite(outRadius);
}

// Compute the signed sweep angle from startAngle going through pMid to pEnd,
// both measured relative to center.
double computeSweep(const Point2D& center, const Point2D& pStart,
                    const Point2D& pMid, const Point2D& pEnd) {
    const double a0 = std::atan2(pStart.y - center.y, pStart.x - center.x);
    const double aMid = std::atan2(pMid.y - center.y, pMid.x - center.x);
    const double a1 = std::atan2(pEnd.y - center.y, pEnd.x - center.x);

    // Determine direction: does going CCW from a0 pass through aMid before a1?
    auto normAngle = [](double a, double ref) {
        double d = a - ref;
        while (d < 0.0) d += 2.0 * std::numbers::pi;
        while (d >= 2.0 * std::numbers::pi) d -= 2.0 * std::numbers::pi;
        return d;
    };

    const double midCCW = normAngle(aMid, a0);
    const double endCCW = normAngle(a1, a0);

    if (midCCW <= endCCW) {
        // CCW direction passes through mid: positive sweep
        return endCCW;
    }
    // CW direction: negative sweep
    return endCCW - 2.0 * std::numbers::pi;
}

// Measure the maximum deviation between a Bezier and a circular arc.
// Samples the Bezier at multiple points and measures radial distance to the
// arc's circle.
double maxBezierArcDeviation(const CubicBezier& bez, const Point2D& center,
                             double radius, int samples = 16) {
    double maxDev = 0.0;
    for (int i = 0; i <= samples; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(samples);
        const Point2D pt = bez.evaluate(t);
        const double dev = std::abs(pt.distanceTo(center) - radius);
        if (dev > maxDev) maxDev = dev;
    }
    return maxDev;
}

// Recursively convert a monotone-curvature Bezier piece into arc segments.
// The Bezier should NOT have inflection points within it.
void convertMonotoneBezier(const CubicBezier& bez, double tolerance,
                           std::vector<ArcSegment>& out, int depth) {
    constexpr int kMaxDepth = 14;

    // Base case: degenerate or too deep
    if (depth > kMaxDepth) {
        out.push_back(ArcSegment::makeLine(bez.p0, bez.p3));
        return;
    }

    // Check if straight or smaller than tolerance
    const double chordLen = bez.p0.distanceTo(bez.p3);
    if (chordLen <= tolerance || isEffectivelyStraight(bez, tolerance)) {
        out.push_back(ArcSegment::makeLine(bez.p0, bez.p3));
        return;
    }

    // Try to fit a single arc through start, mid, end
    const Point2D pMid = bez.evaluate(0.5);
    Point2D center;
    double radius;

    if (fitArcToPoints(bez.p0, pMid, bez.p3, center, radius)) {
        // Cusp / singularity check: micro-arcs (R < 0.05 mm or R < 0.1 mm with chord < 0.1 mm)
        // represent sharp turns/cusps (e.g. hairpin hooks from stub handles).
        // Fitting an arc here balloons into a massive distortion on outward offsets.
        // Emit a straight line instead.
        if (radius < 0.05 || (radius < 0.1 && chordLen < 0.1)) {
            out.push_back(ArcSegment::makeLine(bez.p0, bez.p3));
            return;
        }

        // Check if the arc fits the entire Bezier within tolerance
        const double dev = maxBezierArcDeviation(bez, center, radius, 16);
        if (dev <= tolerance) {
            const double a0 = std::atan2(bez.p0.y - center.y, bez.p0.x - center.x);
            const double sweep = computeSweep(center, bez.p0, pMid, bez.p3);
            out.push_back(ArcSegment::makeArc(bez.p0, bez.p3, center, radius,
                                              a0, sweep));
            return;
        }
    }

    // Arc doesn't fit: subdivide and recurse
    auto [left, right] = bez.subdivide(0.5);
    convertMonotoneBezier(left, tolerance, out, depth + 1);
    convertMonotoneBezier(right, tolerance, out, depth + 1);
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// BiarcConverter public API
// ---------------------------------------------------------------------------

std::vector<ArcSegment> BiarcConverter::convertSpan(
    const CubicBezier& bez, double tolerance
) {
    std::vector<ArcSegment> result;

    // Degenerate: zero-length span
    if (bez.p0.distanceTo(bez.p3) < 1e-9 &&
        bez.p0.distanceTo(bez.p1) < 1e-9 &&
        bez.p0.distanceTo(bez.p2) < 1e-9) {
        return result;
    }

    // Quick check: if the entire Bezier is straight, emit one line
    if (isEffectivelyStraight(bez, tolerance)) {
        result.push_back(ArcSegment::makeLine(bez.p0, bez.p3));
        return result;
    }

    // Find inflection points to split into monotone-curvature pieces
    const auto inflections = findInflectionPoints(bez);

    if (inflections.empty()) {
        // No inflection: the whole span is monotone-curvature
        convertMonotoneBezier(bez, tolerance, result, 0);
    } else {
        // Split at inflection points and process each piece
        std::vector<double> splits;
        splits.push_back(0.0);
        for (double t : inflections) splits.push_back(t);
        splits.push_back(1.0);

        // Subdivide the Bezier into pieces at the inflection parameters.
        // We chain subdivisions: split at t1, then the remainder at t2', etc.
        std::vector<CubicBezier> pieces;
        CubicBezier remaining = bez;
        double tConsumed = 0.0;

        for (size_t i = 1; i < splits.size(); ++i) {
            const double tGlobal = splits[i];
            if (i == splits.size() - 1) {
                // Last piece: take the remainder
                pieces.push_back(remaining);
            } else {
                // Remap global t to local t within the remaining piece
                const double tLocal = (tGlobal - tConsumed) / (1.0 - tConsumed);
                if (tLocal <= 1e-9 || tLocal >= 1.0 - 1e-9) continue;
                auto [left, right] = remaining.subdivide(tLocal);
                pieces.push_back(left);
                remaining = right;
                tConsumed = tGlobal;
            }
        }

        for (const auto& piece : pieces) {
            convertMonotoneBezier(piece, tolerance, result, 0);
        }
    }

    return result;
}

std::vector<ArcSegment> BiarcConverter::convertPolyline(
    const Polyline& poly, double tolerance
) {
    std::vector<ArcSegment> result;
    const size_t n = poly.pointCount();
    if (n < 2) return result;

    const size_t segmentCount = poly.isClosed() ? n : n - 1;

    for (size_t i = 0; i < segmentCount; ++i) {
        const auto& nA = poly.nodeAt(i);
        const auto& nB = poly.nodeAt((i + 1) % n);

        if (nA.outgoingSpan == SegmentType::Arc || std::abs(nA.bulge) > 1e-6) {
            Point2D center;
            double radius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (Polyline::arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
                result.push_back(ArcSegment::makeArc(nA.point, nB.point, center, radius, startAngle, sweep));
                continue;
            }
        }

        const bool validHandleOut = nA.hasHandleOut && nA.point.distanceTo(nA.handleOut) >= 0.05;
        const bool validHandleIn  = nB.hasHandleIn  && nB.point.distanceTo(nB.handleIn)  >= 0.05;

        if (validHandleOut || validHandleIn) {
            // Bezier span: convert to arcs
            const Point2D cp1 = validHandleOut ? nA.handleOut : nA.point;
            const Point2D cp2 = validHandleIn  ? nB.handleIn  : nB.point;
            CubicBezier bez(nA.point, cp1, cp2, nB.point);

            auto spanSegs = convertSpan(bez, tolerance);
            result.insert(result.end(), spanSegs.begin(), spanSegs.end());
        } else {
            // Straight span: emit a line
            if (nA.point.distanceTo(nB.point) > 1e-9) {
                result.push_back(ArcSegment::makeLine(nA.point, nB.point));
            }
        }
    }

    return result;
}

} // namespace degmill::geometry
