// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>
#include <utility>

namespace degmill::geometry {

class CubicBezier {
public:
    Point2D p0{0.0, 0.0};
    Point2D p1{0.0, 0.0};
    Point2D p2{0.0, 0.0};
    Point2D p3{0.0, 0.0};

    constexpr CubicBezier() = default;
    constexpr CubicBezier(
        const Point2D& start,
        const Point2D& ctrl1,
        const Point2D& ctrl2,
        const Point2D& end
    ) : p0(start), p1(ctrl1), p2(ctrl2), p3(end) {}

    [[nodiscard]] Point2D evaluate(double t) const noexcept;
    [[nodiscard]] Point2D derivative(double t) const noexcept;
    [[nodiscard]] Point2D secondDerivative(double t) const noexcept;
    [[nodiscard]] Point2D tangent(double t) const noexcept;
    [[nodiscard]] Point2D normal(double t) const noexcept;
    [[nodiscard]] double curvature(double t) const noexcept;

    [[nodiscard]] std::pair<CubicBezier, CubicBezier> subdivide(double t = 0.5) const;
    [[nodiscard]] std::vector<Point2D> tessellate(double maxChordalError = 0.01) const;
    [[nodiscard]] double approximateLength(int samples = 64) const noexcept;
    [[nodiscard]] BoundingBox2D exactBoundingBox() const noexcept;
    [[nodiscard]] double findClosestParameter(const Point2D& queryPt) const noexcept;

    // Handle manipulation constraints
    static void alignSmooth(const Point2D& nodePt, Point2D& handleIn, Point2D& handleOut, bool movingIn);
    static void alignSymmetric(const Point2D& nodePt, Point2D& handleIn, Point2D& handleOut, bool movingIn);
};

} // namespace degmill::geometry
