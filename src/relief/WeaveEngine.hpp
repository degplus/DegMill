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

enum class RibbonProfileShape {
    Domed,      // Rounded circular/elliptical cross section
    Bevelled,   // Triangular roof cross section
    Flat        // Flat top cross section
};

enum class WeaveCornerMode {
    Round = 0,
    Square = 1
};

struct WeaveParameters {
    std::vector<core::Polyline> ribbons;    // Ribbon centerline paths
    double ribbonWidth{5.0};                // Ribbon width (mm)
    double ribbonHeight{2.0};               // Base ribbon profile height (mm)
    double underOverAltitudeGap{1.5};       // Vertical elevation separation at crossings (mm)
    RibbonProfileShape profileShape{RibbonProfileShape::Domed};
    WeaveCornerMode cornerMode{WeaveCornerMode::Round};
    bool invertCrossings{false};            // Flips Over/Under parity at intersections
    double zOffset{0.0};
    BlendMode blendMode{BlendMode::Add};
};

struct CelticGridParameters {
    double pitchX{20.0};        // Period in X (mm)
    double pitchY{20.0};        // Period in Y (mm)
    double amplitude{2.0};      // Height amplitude (mm)
    double baseElevation{0.0};  // Base Z (mm)
};

class WeaveEngine {
public:
    WeaveEngine() = default;

    [[nodiscard]] static bool isValidConfig(const WeaveParameters& params, std::string* outReason = nullptr);

    // Generates masked 3D weave contribution with real crossing detection aligned to StockMaterial
    [[nodiscard]] static bool generateContribution(
        const WeaveParameters& params,
        const core::StockMaterial& stock,
        int gridWidth,
        int gridHeight,
        HeightfieldMatrix& outContribution,
        std::vector<uint8_t>& outCoverageMask
    );

    // Applies weave relief strictly inside ribbon footprint
    static bool applyToMatrix(
        HeightfieldMatrix& target,
        const WeaveParameters& params,
        const core::StockMaterial& stock,
        float refZ = 10.0f
    );

    // Legacy vector-based Celtic weave (BottomLeft wrapper)
    [[nodiscard]] static HeightfieldMatrix generateWeave(
        const WeaveParameters& params,
        int gridWidth,
        int gridHeight,
        double physicalWidth = 100.0,
        double physicalHeight = 100.0
    );

    // Fast periodic Celtic weave generator
    [[nodiscard]] static HeightfieldMatrix generateCelticGrid(
        const CelticGridParameters& params,
        int gridWidth,
        int gridHeight,
        double physicalWidth = 100.0,
        double physicalHeight = 100.0
    );
};

} // namespace degmill::relief
