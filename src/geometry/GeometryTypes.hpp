// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "core/Types.hpp"
#include "core/Vector2D.hpp"
#include "core/Polyline.hpp"
#include <vector>
#include <cmath>
#include <numbers>
#include <algorithm>

namespace degmill::geometry {

using degmill::core::Point2D;
using degmill::core::BoundingBox2D;
using degmill::core::Node2D;
using degmill::core::NodeType;
using degmill::core::Polyline;
using degmill::core::VectorLayer;
using degmill::core::ArcData;
using degmill::core::SegmentType;

enum class CornerType {
    Square,    // Standard sharp 90-deg corner
    Fillet,    // Circular rounded corner with radius R
    DogBone    // CNC internal corner clearance undercut for square mating
};

enum class PolygonOrientation {
    CounterClockwise = 0, // Outer boundary loop (positive area)
    Clockwise = 1         // Internal hole loop (negative area)
};

// Vector CAD Primitives Factory
inline Polyline createLine(const Point2D& p1, const Point2D& p2) {
    Polyline poly(false);
    poly.addPoint(p1);
    poly.addPoint(p2);
    return poly;
}

inline Polyline createRectangle(
    const Point2D& origin,
    double width,
    double height,
    double cornerRadius = 0.0,
    CornerType cornerType = CornerType::Square
) {
    if (cornerType == CornerType::Square || cornerRadius <= 1e-6) {
        Polyline poly(true);
        poly.addPoint(origin.x, origin.y);
        poly.addPoint(origin.x + width, origin.y);
        poly.addPoint(origin.x + width, origin.y + height);
        poly.addPoint(origin.x, origin.y + height);
        return poly;
    }

    const double maxR = std::min(std::abs(width), std::abs(height)) * 0.5;
    const double r = std::min(std::abs(cornerRadius), maxR);

    if (cornerType == CornerType::Fillet) {
        Polyline poly(true);
        const double x0 = origin.x;
        const double y0 = origin.y;
        const double x1 = origin.x + width;
        const double y1 = origin.y + height;
        constexpr double kBulge = 0.41421356237309503; // tan((pi/2)/4) = sqrt(2) - 1

        // Bottom edge: from (x0 + r, y0) to (x1 - r, y0)
        poly.addNode(Node2D(Point2D(x0 + r, y0)));

        // Bottom-Right fillet: from (x1 - r, y0) to (x1, y0 + r)
        Node2D br(Point2D(x1 - r, y0));
        br.outgoingSpan = SegmentType::Arc;
        br.bulge = kBulge;
        poly.addNode(br);

        // Right edge: from (x1, y0 + r) to (x1, y1 - r)
        poly.addNode(Node2D(Point2D(x1, y0 + r)));

        // Top-Right fillet: from (x1, y1 - r) to (x1 - r, y1)
        Node2D tr(Point2D(x1, y1 - r));
        tr.outgoingSpan = SegmentType::Arc;
        tr.bulge = kBulge;
        poly.addNode(tr);

        // Top edge: from (x1 - r, y1) to (x0 + r, y1)
        poly.addNode(Node2D(Point2D(x1 - r, y1)));

        // Top-Left fillet: from (x0 + r, y1) to (x0, y1 - r)
        Node2D tl(Point2D(x0 + r, y1));
        tl.outgoingSpan = SegmentType::Arc;
        tl.bulge = kBulge;
        poly.addNode(tl);

        // Left edge: from (x0, y1 - r) to (x0, y0 + r)
        poly.addNode(Node2D(Point2D(x0, y1 - r)));

        // Bottom-Left fillet: from (x0, y0 + r) to (x0 + r, y0)
        Node2D bl(Point2D(x0, y0 + r));
        bl.outgoingSpan = SegmentType::Arc;
        bl.bulge = kBulge;
        poly.addNode(bl);

        return poly;
    }

    if (cornerType == CornerType::DogBone) {
        // CNC Dog-bone undercut corner using native analytical arcs with exact vertex tangency
        Polyline poly = Polyline::createRectangle(origin, width, height);
        poly.filletCorner(3, r, core::FilletType::DogBone);
        poly.filletCorner(2, r, core::FilletType::DogBone);
        poly.filletCorner(1, r, core::FilletType::DogBone);
        poly.filletCorner(0, r, core::FilletType::DogBone);
        return poly;
    }

    return Polyline::createRectangle(origin, width, height);
}

inline Polyline createCircle(const Point2D& center, double radius, size_t segments = 64) {
    return Polyline::createCircle(center, radius, segments);
}

inline Polyline createEllipse(
    const Point2D& center,
    double rx,
    double ry,
    double rotDeg = 0.0,
    size_t segments = 64
) {
    if (segments < 4) segments = 4;
    Polyline poly(true);
    const double rad = rotDeg * (std::numbers::pi / 180.0);
    const double cosR = std::cos(rad);
    const double sinR = std::sin(rad);
    const double step = (2.0 * std::numbers::pi) / static_cast<double>(segments);
    for (size_t i = 0; i < segments; ++i) {
        const double a = static_cast<double>(i) * step;
        const double lx = rx * std::cos(a);
        const double ly = ry * std::sin(a);
        const double gx = center.x + cosR * lx - sinR * ly;
        const double gy = center.y + sinR * lx + cosR * ly;
        poly.addPoint(gx, gy);
    }
    return poly;
}

inline Polyline createArcCenter(
    const Point2D& center,
    double radius,
    double startAngleRad,
    double endAngleRad,
    bool clockwise = false,
    size_t /*segments*/ = 32
) {
    return Polyline::createArc(center, radius, startAngleRad, endAngleRad, clockwise);
}

inline Polyline createArc3Points(
    const Point2D& p1,
    const Point2D& p2,
    const Point2D& p3,
    size_t /*segments*/ = 32
) {
    return Polyline::createArc3Points(p1, p2, p3);
}

inline Polyline createRegularPolygon(const Point2D& center, double radius, int sides) {
    if (sides < 3) sides = 3;
    Polyline poly(true);
    const double step = (2.0 * std::numbers::pi) / static_cast<double>(sides);
    for (int i = 0; i < sides; ++i) {
        const double angle = static_cast<double>(i) * step;
        const double x = center.x + radius * std::cos(angle);
        const double y = center.y + radius * std::sin(angle);
        poly.addPoint(x, y);
    }
    return poly;
}

inline Polyline createStar(const Point2D& center, double outerRadius, double innerRadius, int points) {
    if (points < 3) points = 3;
    Polyline poly(true);
    const int totalVertices = points * 2;
    const double step = (2.0 * std::numbers::pi) / static_cast<double>(totalVertices);
    // Start at top (pi/2)
    const double startAngle = std::numbers::pi * 0.5;
    for (int i = 0; i < totalVertices; ++i) {
        const double angle = startAngle + static_cast<double>(i) * step;
        const double r = (i % 2 == 0) ? outerRadius : innerRadius;
        const double x = center.x + r * std::cos(angle);
        const double y = center.y + r * std::sin(angle);
        poly.addPoint(x, y);
    }
    return poly;
}

inline Polyline createCubicBezier(
    const Point2D& p0,
    const Point2D& p1,
    const Point2D& p2,
    const Point2D& p3,
    size_t segments = 32
) {
    if (segments == 0) segments = 1;
    Polyline poly(false);
    for (size_t i = 0; i <= segments; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(segments);
        const double u = 1.0 - t;
        const double tt = t * t;
        const double uu = u * u;
        const double uuu = uu * u;
        const double ttt = tt * t;

        const double x = uuu * p0.x + 3.0 * uu * t * p1.x + 3.0 * u * tt * p2.x + ttt * p3.x;
        const double y = uuu * p0.y + 3.0 * uu * t * p1.y + 3.0 * u * tt * p2.y + ttt * p3.y;
        poly.addPoint(x, y);
    }
    return poly;
}

} // namespace degmill::geometry
