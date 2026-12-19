// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>
#include <utility>

namespace degmill::geometry {

enum class BooleanOp {
    Union,
    Difference,
    Intersection,
    Xor
};

enum class JoinType {
    Miter,
    Round,
    Square
};

enum class FillRule {
    EvenOdd,
    NonZero,
    Positive,
    Negative
};

class ClipperEngine {
public:
    static std::vector<Polyline> booleanOperation(
        const std::vector<Polyline>& subjects,
        const std::vector<Polyline>& clips,
        BooleanOp op,
        FillRule rule = FillRule::NonZero
    );

    static std::vector<Polyline> offset(
        const std::vector<Polyline>& polylines,
        double delta,
        JoinType joinType = JoinType::Miter,
        double miterLimit = 10.0,
        double arcTolerance = 0.01
    );

    static std::vector<Polyline> offsetBothSides(
        const std::vector<Polyline>& polylines,
        double delta,
        JoinType joinType = JoinType::Miter,
        double miterLimit = 10.0,
        double arcTolerance = 0.01
    );

    static Polyline offsetOpenPolyline(
        const Polyline& poly,
        double delta,
        JoinType joinType = JoinType::Miter,
        double miterLimit = 10.0,
        double arcTolerance = 0.01
    );

    static std::pair<std::vector<Polyline>, std::vector<Polyline>> slice(
        const Polyline& subject,
        const Polyline& cutLine
    );

    static std::pair<std::vector<Polyline>, std::vector<Polyline>> slice(
        const Polyline& subject,
        const Point2D& p1,
        const Point2D& p2
    );

    static std::vector<Polyline> clipToBoundary(
        const std::vector<Polyline>& subjects,
        const Polyline& boundary,
        bool keepInside
    );

    static bool hasIntersection(
        const std::vector<Polyline>& subjects,
        const std::vector<Polyline>& clips
    );

    static bool isContainedIn(
        const Polyline& inner,
        const std::vector<Polyline>& boundary
    );

    static bool checkCollision(
        const Polyline& cand,
        const std::vector<Polyline>& obstacles,
        double clearance
    );
};

} // namespace degmill::geometry
