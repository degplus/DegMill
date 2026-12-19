// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>

namespace degmill::geometry {

// Rebuilds dense polygonal runs as exact circular arc spans (represented as
// cubic Beziers with the kappa constant) or as straight lines, matching
// Canonical line/arc span model. Runs that fit neither a circle nor a line
// within the tolerance are kept as polylines.
class ArcFitter {
public:
    static Polyline fitArcs(
        const Polyline& poly,
        double tolerance = 0.010,
        bool preserveSharpCorners = true,
        double cornerAngleDeg = 30.0
    );

    static Polyline fitArcs(
        const std::vector<Point2D>& points,
        bool isClosed,
        double tolerance = 0.010
    );
};

} // namespace degmill::geometry