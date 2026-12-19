// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include "ClipperEngine.hpp"
#include <vector>

namespace degmill::geometry {

/// Analytical span-based offset engine for Bézier polylines.
/// Operates directly on the original spans (no polygon discretization),
/// producing smooth offset curves with minimal node count.
class BezierOffsetEngine {
public:
    /// Offset a single open Bézier polyline along its normals.
    /// Returns a smooth Bézier polyline with minimal nodes.
    static Polyline offsetOpen(
        const Polyline& poly,
        double delta,
        JoinType joinType,
        double miterLimit,
        double tolerance = 0.02
    );

    /// Offset a single closed Bézier polyline.
    /// May return multiple polylines if the shape pinches into islands.
    static std::vector<Polyline> offsetClosed(
        const Polyline& poly,
        double delta,
        JoinType joinType,
        double miterLimit,
        double tolerance = 0.02
    );
};

} // namespace degmill::geometry
