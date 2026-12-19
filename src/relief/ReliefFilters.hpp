// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "HeightfieldMatrix.hpp"
#include "core/Polyline.hpp"
#include "core/Types.hpp"
#include <vector>

namespace degmill::relief {

enum class SmoothMode : uint8_t {
    Uniform = 0,
    PreserveDetails = 1
};

struct SmoothReliefParams {
    SmoothMode mode{SmoothMode::Uniform};
    double radiusMm{1.0};
    int passes{1};
    double detailPreservation{0.5}; // 0.0..1.0 for PreserveDetails mode
    bool clipToVectors{false};
    double featherMm{0.0};          // Inward edge feathering when clipToVectors is active
};

struct OffsetReliefParams {
    double offsetMm{1.0};           // Positive expands outward/upward, negative contracts
    bool verticalShiftOnly{false};  // True = constant Z shift; False = 3D spherical shell offset
    bool clipToVectors{false};
    double featherMm{0.0};
};

struct EmbossReliefParams {
    double targetMaxHeightMm{3.0};  // Target compressed relief height (mm)
    double detailPreservation{0.65};// Local high-frequency detail boost (0.0..1.0)
    bool clipToVectors{false};
    double featherMm{0.0};
};

enum class ScaleReliefMode : uint8_t {
    Factor = 0,
    TargetHeight = 1
};

struct ScaleReliefParams {
    ScaleReliefMode mode{ScaleReliefMode::Factor};
    double scaleFactor{1.0};        // Z multiplier in Factor mode
    double targetHeightMm{5.0};     // Desired peak Z magnitude in TargetHeight mode
    bool clipToVectors{false};
    double featherMm{0.0};
};

enum class ZeroVectorScope : uint8_t {
    Inside = 0,
    Outside = 1
};

class ReliefFilters {
public:
    /**
     * @brief Smooths a HeightfieldMatrix using either separable Gaussian smoothing
     *        (Uniform) or separable edge-aware bilateral smoothing (PreserveDetails).
     *        Optionally restricts smoothing to closed selected vectors with feathering.
     */
    static HeightfieldMatrix smooth(
        const HeightfieldMatrix& input,
        const SmoothReliefParams& params,
        const std::vector<core::Polyline>& selectedVectors = {},
        const core::StockMaterial& stock = {}
    );

    /**
     * @brief Offsets relief surface in 3D (spherical rolling-ball shell dilation/erosion)
     *        or vertically along Z, optionally masked to closed vectors with feathering.
     */
    static HeightfieldMatrix offset(
        const HeightfieldMatrix& input,
        const OffsetReliefParams& params,
        const std::vector<core::Polyline>& selectedVectors = {},
        const core::StockMaterial& stock = {}
    );

    /**
     * @brief Compresses relief depth to targetMaxHeightMm while preserving and enhancing
     *        local surface details (coin/medallion low-relief embossing).
     */
    static HeightfieldMatrix emboss(
        const HeightfieldMatrix& input,
        const EmbossReliefParams& params,
        const std::vector<core::Polyline>& selectedVectors = {},
        const core::StockMaterial& stock = {}
    );

    /**
     * @brief Scales relief Z heights by an explicit factor or to a target peak height,
     *        optionally masked to closed vectors with inward feathering.
     */
    static HeightfieldMatrix scale(
        const HeightfieldMatrix& input,
        const ScaleReliefParams& params,
        const std::vector<core::Polyline>& selectedVectors = {},
        const core::StockMaterial& stock = {}
    );

    /**
     * @brief Flattens (zeros) target heightfield strictly Inside or Outside closed
     *        selected vectors using even-odd parity aligned to StockMaterial bounds.
     */
    static bool zeroByVectors(
        HeightfieldMatrix& target,
        ZeroVectorScope scope,
        const std::vector<core::Polyline>& selectedVectors,
        const core::StockMaterial& stock,
        double featherMm = 0.0
    );
};

} // namespace degmill::relief
