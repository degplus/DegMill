// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include "BezierCurve.hpp"
#include <vector>

namespace degmill::geometry {

// A geometric primitive: either a straight line segment or a circular arc.
// Arcs are stored analytically (center, radius, angles) and can be converted
// to exact cubic Bezier kappa representations for display.
struct ArcSegment {
    enum Kind { Line, Arc };

    Kind kind{Line};
    Point2D p0{0.0, 0.0};    // Start point
    Point2D p1{0.0, 0.0};    // End point

    // Arc-only fields (ignored for Line segments)
    Point2D center{0.0, 0.0};
    double radius{0.0};
    double startAngle{0.0};   // Radians, atan2-based
    double sweep{0.0};        // Signed sweep: positive = CCW, negative = CW

    // Factory helpers
    static ArcSegment makeLine(const Point2D& start, const Point2D& end);
    static ArcSegment makeArc(const Point2D& start, const Point2D& end,
                              const Point2D& center, double radius,
                              double startAngle, double sweep);
};

// Converts cubic Bezier curves into chains of line segments and circular arcs
// (biarc approximation). This is the input preprocessor for the CAM-style
// offset engine: lines stay lines, curves become sequences of tangent arcs.
//
// Algorithm:
//   1. Split the Bezier at inflection points (where curvature changes sign)
//   2. On each monotone-curvature piece, fit a biarc (two tangent arcs)
//   3. If the fit exceeds tolerance, subdivide (De Casteljau) and recurse
//   4. Nearly-straight pieces (curvature ≈ 0) become Line segments
class BiarcConverter {
public:
    // Convert a single cubic Bezier span into line/arc segments.
    static std::vector<ArcSegment> convertSpan(
        const CubicBezier& bez,
        double tolerance = 0.01);

    // Convert an entire Polyline (all spans) into a chain of line/arc
    // segments. Straight spans pass through as Line segments; Bezier spans
    // are decomposed via convertSpan.
    static std::vector<ArcSegment> convertPolyline(
        const Polyline& poly,
        double tolerance = 0.01);
};

} // namespace degmill::geometry
