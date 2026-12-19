// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "Types.hpp"
#include <vector>
#include <cmath>
#include <cstdint>

namespace degmill::core {

enum class NodeType {
    Corner,     // Sharp corner with independent tangents
    Smooth,     // Collinear tangents with independent lengths
    Symmetric   // Collinear tangents with equal lengths
};

enum class SegmentType : uint8_t {
    Line = 0,
    Arc = 1,
    Bezier = 2
};

struct Node2D {
    Point2D point{0.0, 0.0};
    Point2D handleIn{0.0, 0.0};   // Incoming tangent handle
    Point2D handleOut{0.0, 0.0};  // Outgoing tangent handle
    NodeType type{NodeType::Corner};
    bool hasHandleIn{false};
    bool hasHandleOut{false};
    SegmentType outgoingSpan{SegmentType::Line};
    double bulge{0.0};            // Bulge factor for outgoing arc span: tan(sweep / 4)

    constexpr Node2D() = default;
    constexpr explicit Node2D(const Point2D& pt) : point(pt) {}
    constexpr Node2D(double x, double y) : point(x, y) {}
    constexpr Node2D(const Point2D& pt, NodeType t) : point(pt), type(t) {}
    constexpr Node2D(const Point2D& pt, double b)
        : point(pt), outgoingSpan(SegmentType::Arc), bulge(b) {}
    constexpr Node2D(const Point2D& pt, NodeType t, SegmentType span, double b)
        : point(pt), type(t), outgoingSpan(span), bulge(b) {}
};

struct ArcData {
    Point2D center{0.0, 0.0};
    double radius{0.0};
    double startAngle{0.0}; // in radians
    double endAngle{0.0};   // in radians
    bool clockwise{false};
};

} // namespace degmill::core
