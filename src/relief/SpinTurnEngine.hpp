// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "core/Polyline.hpp"
#include "core/Types.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace degmill::relief {

enum class SpinMode {
    Spin = 0, // Radial revolution around profile start point
    Turn = 1  // Symmetric lathe turning along profile baseline
};

enum class SpinAxisOrientation {
    VerticalZ,      // 360-degree rotation around vertical Z axis (polar symmetry)
    HorizontalX,    // Rotation around horizontal X axis (cylindrical turning)
    VerticalY,      // Rotation around vertical Y axis
    ArbitraryLine   // Rotation around 2D line P0 + t * u
};

struct SpinTurnConfig {
    core::Polyline profileCurve;            // Open cross-section profile (X -> span/radius, Y -> Z/radius)
    SpinMode mode{SpinMode::Spin};
    SpinAxisOrientation axisOrientation{SpinAxisOrientation::VerticalZ};
    core::Point2D axisOrigin{0.0, 0.0};     // Axis anchor point (used when useCustomOrigin == true or legacy spin())
    core::Point2D axisDirection{1.0, 0.0};  // Unit direction vector (legacy spin())
    bool useCustomOrigin{false};            // If false in Spin mode, centers at profile start/end node
    double startAngleDeg{0.0};              // Start revolution angle (Spin mode)
    double sweepAngleDeg{360.0};            // Sweep angle (Spin mode, 0..360)
    bool symmetricTurn{true};               // Semi-circular spindle projection
    bool flipProfile{false};                // Non-destructive profile reversal (v -> 1 - v)
    bool reverseAxis{false};                // Non-destructive axis reversal
    bool mirrorProfile{false};              // Mirror half-profile across center
    double zScale{1.0};
    double zOffset{0.0};
    BlendMode blendMode{BlendMode::Add};
};

class SpinTurnEngine {
public:
    SpinTurnEngine() = default;

    [[nodiscard]] static bool isValidConfig(const SpinTurnConfig& config, std::string* outReason = nullptr);

    // Generates a masked 3D relief contribution aligned to StockMaterial world coordinates
    [[nodiscard]] static bool generateContribution(
        const SpinTurnConfig& config,
        const core::StockMaterial& stock,
        int gridWidth,
        int gridHeight,
        HeightfieldMatrix& outContribution,
        std::vector<uint8_t>& outCoverageMask
    );

    // Applies Spin/Turn contribution to target matrix strictly inside coverage
    static bool applyToMatrix(
        HeightfieldMatrix& target,
        const SpinTurnConfig& config,
        const core::StockMaterial& stock,
        float refZ = 10.0f
    );

    // Legacy 360-degree rotational spin revolution (BottomLeft local wrapper)
    [[nodiscard]] static HeightfieldMatrix spin(
        const SpinTurnConfig& config,
        int gridWidth,
        int gridHeight,
        double physicalWidth = 100.0,
        double physicalHeight = 100.0
    );

    // Legacy turned spindle along horizontal centerline
    [[nodiscard]] static HeightfieldMatrix turnSpindle(
        const std::vector<double>& profileRadii,
        int gridWidth,
        int gridHeight,
        double physicalWidth = 100.0,
        double physicalHeight = 100.0
    );

    static void applyToMatrix(
        HeightfieldMatrix& target,
        const SpinTurnConfig& config
    );
};

} // namespace degmill::relief
