// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "core/Polyline.hpp"
#include <vector>

namespace degmill::geometry {

enum class BridgeDistribution {
    ConstantNumber = 0,
    AdaptiveSpacing = 1,
    ConstantSpacing = 2
};

struct BridgeParams {
    BridgeDistribution distribution{BridgeDistribution::ConstantNumber};
    double value{4.0};       // Count (if ConstantNumber) or spacing distance in mm
    double length{10.0};     // mm (bridge length remaining)
    double thickness{1.5};   // mm (bridge height from bottom)
    bool   is3D{true};       // 3D triangular ramp vs 2D rectangular tab
    bool   onStartPoint{false}; // Add bridge on start point (green node)
};

class BridgeEngine {
public:
    /// Calculate and populate automatic holding bridges on a polyline
    static void autoAddBridges(core::Polyline& poly, const BridgeParams& params);

    /// Update length, thickness and 3D type of all existing bridges on a polyline
    static void updateAllBridges(core::Polyline& poly, double length, double thickness, bool is3D);

    /// Clear all bridges from a polyline
    static void removeAllBridges(core::Polyline& poly) noexcept;

    /// Insert or add a bridge near a target 2D point (projects onto nearest point of polyline)
    static bool insertBridgeAtPoint(core::Polyline& poly, const core::Point2D& targetPt,
                                   double length, double thickness, bool is3D);

    /// Find index of nearest bridge center within maxDist threshold, or -1 if none
    static int findNearestBridge(const core::Polyline& poly, const core::Point2D& pt, double maxDist = 5.0);

    /// Move an existing bridge along the polyline closest to targetPt
    static bool moveBridge(core::Polyline& poly, size_t bridgeIndex, const core::Point2D& targetPt);

    /// Resize an existing bridge length
    static bool resizeBridge(core::Polyline& poly, size_t bridgeIndex, double newLength);

    /// Tessellate a polyline into discrete 2D points along its geometry
    static std::vector<core::Point2D> tessellate(const core::Polyline& poly, double tol = 0.02);

    /// Project a point onto the closest point on the polyline contour
    static core::Point2D projectOntoPolyline(const core::Polyline& poly, const core::Point2D& pt);

    /// Calculate the tangent direction (normalized vector) at a point along the polyline
    static core::Point2D tangentAtPoint(const core::Polyline& poly, const core::Point2D& pt);
};

} // namespace degmill::geometry
