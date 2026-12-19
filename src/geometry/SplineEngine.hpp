// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>

namespace degmill::geometry {

struct VectorInfo {
    size_t lines{0};
    size_t beziers{0};
    size_t arcs{0};
    size_t totalSpans{0};
    size_t points{0};
};

class SplineEngine {
public:
    static VectorInfo analyzeVectors(const std::vector<Polyline>& polylines);

    static std::vector<Polyline> splineVectors(
        const std::vector<Polyline>& polylines,
        double tolerance = 0.010,
        bool preserveStraight = false,
        double minLineLength = 5.0
    );

    static Polyline splinePolyline(
        const Polyline& poly,
        double tolerance = 0.010,
        bool preserveStraight = false,
        double minLineLength = 5.0
    );
};

} // namespace degmill::geometry
