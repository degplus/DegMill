// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "BiarcConverter.hpp"
#include "ClipperEngine.hpp"
#include <vector>

namespace degmill::geometry {

// CAM-style offset engine that operates on line/arc segments analytically:
//   - Lines are offset by translating along the normal
//   - Arcs are offset by adjusting the radius (same center)
//   - Convex corners get fillet arcs of radius = |delta|
//   - Concave corners get miter/bevel/sharp joins
//   - Self-intersecting results are cleaned via Clipper2 fallback
class ArcOffsetEngine {
public:
    // Offset a chain of ArcSegments by delta mm.
    // Positive delta = outward (left of travel direction for CCW winding).
    // Negative delta = inward.
    static std::vector<ArcSegment> offsetSegments(
        const std::vector<ArcSegment>& segments,
        double delta,
        bool isClosed,
        JoinType joinType = JoinType::Miter,
        double miterLimit = 1.0);

    // Convert a chain of ArcSegments to a Polyline with exact cubic Bezier
    // kappa arcs (for display and storage). Lines become Corner nodes,
    // arcs become Smooth nodes with kappa handles.
    static Polyline toPolyline(
        const std::vector<ArcSegment>& segments,
        bool isClosed);

    // Full pipeline: Polyline → biarc → offset → clean → Polyline.
    // This is the main entry point for the CAM-style offset.
    static Polyline offsetPolyline(
        const Polyline& poly,
        double delta,
        JoinType joinType = JoinType::Miter,
        double miterLimit = 1.0,
        double biarcTolerance = 0.01);
};

} // namespace degmill::geometry
