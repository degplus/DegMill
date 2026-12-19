// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <string>
#include <vector>

namespace degmill::geometry {

enum class SingleLineMode {
    SmoothArcs,
    ClassicSegments,
    HersheySans = ClassicSegments,
    HersheySerif,
    HersheyScript
};

class SingleLineFont {
public:
    // Generates single-line vector strokes for the given text.
    // Each stroke is an open or closed Polyline.
    // In SmoothArcs mode, curved characters contain true circular arc nodes (bulge != 0).
    // heightMm sets the capital letter height in millimeters.
    // origin is the bottom-left baseline coordinate.
    // trackingMm is additional inter-character spacing in millimeters.
    static std::vector<Polyline> generateStrokes(
        const std::string& text,
        double heightMm,
        const Point2D& origin = {0.0, 0.0},
        double trackingMm = 0.0,
        SingleLineMode mode = SingleLineMode::SmoothArcs
    );

    // Calculates the bounding box of the single-line text.
    static BoundingBox2D measureText(
        const std::string& text,
        double heightMm,
        double trackingMm = 0.0,
        SingleLineMode mode = SingleLineMode::SmoothArcs
    );
};

} // namespace degmill::geometry
