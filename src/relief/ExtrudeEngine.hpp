// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "core/Polyline.hpp"
#include "core/Types.hpp"
#include <cstdint>
#include <optional>
#include <vector>

namespace degmill::relief {

enum class ExtrudeSideAlignment {
    Center = 0,       // Profile centered across the drive curve
    InsideLeft = 1,   // Extrude to the left / inside side of the drive curve
    OutsideRight = 2  // Extrude to the right / outside side of the drive curve
};

enum class ExtrudeCornerMode {
    SquareMiter = 0,  // Crisp mitered joints at corners (moulding frames)
    Round = 1         // Smooth rounded outer corners
};

struct ExtrudeConfig {
    std::vector<core::Polyline> driveCurves;
    core::Polyline startProfile;
    std::optional<core::Polyline> endProfile;
    std::optional<core::Polyline> zModulationCurve;

    ExtrudeSideAlignment sideAlignment{ExtrudeSideAlignment::Center};
    ExtrudeCornerMode cornerMode{ExtrudeCornerMode::SquareMiter};

    // Non-destructive orientation & symmetry controls (never mutate input vectors)
    bool reverseDrive{false};
    bool flipStartProfile{false};
    bool flipEndProfile{false};
    bool mirrorHalfProfile{false};

    double heightScale{1.0};
    double zOffset{0.0};
    BlendMode blendMode{BlendMode::Add};
};

class ExtrudeEngine {
public:
    ExtrudeEngine() = default;

    // Validates that at least one drive curve and an open start profile (>= 2 nodes) exist
    [[nodiscard]] static bool isValidConfig(const ExtrudeConfig& config, std::string* outReason = nullptr);

    // Evaluates physical profile width (mm) after mirrorHalfProfile if active
    [[nodiscard]] static double effectiveProfileWidth(const ExtrudeConfig& config);

    // Generates a masked 3D relief contribution aligned to StockMaterial world coordinates
    [[nodiscard]] static bool generateContribution(
        const ExtrudeConfig& config,
        const core::StockMaterial& stock,
        int gridWidth,
        int gridHeight,
        HeightfieldMatrix& outContribution,
        std::vector<uint8_t>& outCoverageMask
    );

    // Applies the extruded profile to target matrix using config.blendMode strictly inside coverage
    static bool applyToMatrix(
        HeightfieldMatrix& target,
        const ExtrudeConfig& config,
        const core::StockMaterial& stock,
        float refZ = 10.0f
    );
};

} // namespace degmill::relief
