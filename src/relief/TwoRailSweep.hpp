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

enum class SweepScalingMode {
    Proportional,   // Scale cross-section height proportionally with rail width
    ConstantHeight  // Maintain constant absolute cross-section height
};

struct SweepCrossSection {
    core::Polyline profile;     // Open 2D cross section curve (X -> v in [0, 1], Y -> Z)
    double railPosition{0.0};   // Normalized station u in [0, 1] along drive rails
    bool flipProfile{false};    // Non-destructive left-to-right flip (v -> 1 - v)
};

struct TwoRailSweepConfig {
    core::Polyline leftRail;
    core::Polyline rightRail;
    std::vector<SweepCrossSection> crossSections;
    SweepScalingMode scalingMode{SweepScalingMode::Proportional};
    bool maintainProfileWidth{false};
    BlendMode blendMode{BlendMode::Replace};

    // Non-destructive orientation, closed-loop seam, and multi-section controls
    bool reverseRail1{false};
    bool reverseRail2{false};
    bool alignClosedSeam{true};
    double closedSeamShift{0.0};    // Normalized [-0.5, +0.5] seam offset for closed Rail 2
    bool sweepBetweenSpans{false};  // Align station u by span index when rails share span counts
    bool smoothSectionBlend{true};  // Cosine blend between adjacent cross-sections
    double heightScale{1.0};
    double zOffset{0.0};
};

class TwoRailSweep {
public:
    TwoRailSweep() = default;

    [[nodiscard]] static bool isValidConfig(const TwoRailSweepConfig& config, std::string* outReason = nullptr);

    // Executes two-rail sweep rasterization into a fresh HeightfieldMatrix (BottomLeft local wrapper)
    [[nodiscard]] static HeightfieldMatrix sweep(
        const TwoRailSweepConfig& config,
        int gridWidth,
        int gridHeight,
        double physicalWidth = 100.0,
        double physicalHeight = 100.0
    );

    // Generates masked contribution aligned to StockMaterial world coordinates
    [[nodiscard]] static bool generateContribution(
        const TwoRailSweepConfig& config,
        const core::StockMaterial& stock,
        int gridWidth,
        int gridHeight,
        HeightfieldMatrix& outContribution,
        std::vector<uint8_t>& outCoverageMask
    );

    // Applies two-rail sweep into target matrix strictly inside covered triangles
    static bool applyToMatrix(
        HeightfieldMatrix& target,
        const TwoRailSweepConfig& config,
        const core::StockMaterial& stock,
        float refZ = 10.0f
    );

    static void applySweep(
        HeightfieldMatrix& target,
        const TwoRailSweepConfig& config
    );

    // Arc-length and span-index parameterization helper (tessellates lines, arcs, and Beziers)
    struct ParametricRail {
        std::vector<core::Point2D> samples;
        std::vector<double> cumulativeLengths;
        std::vector<size_t> spanStartSampleIdx;
        std::vector<double> spanLengths;
        double totalLength{0.0};
        bool isClosed{false};

        void build(const core::Polyline& poly, bool reverse = false, size_t numSubdivisions = 500);
        [[nodiscard]] core::Point2D sampleAt(double u) const;
        [[nodiscard]] core::Point2D sampleBySpan(double u) const;
        [[nodiscard]] size_t spanCount() const noexcept { return spanLengths.size(); }
    };
};

} // namespace degmill::relief
