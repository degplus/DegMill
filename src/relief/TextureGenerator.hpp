// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "core/Polyline.hpp"
#include "core/Types.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace degmill::relief {

enum class TexturePatternType {
    SphericalStipple,   // Dimpled / hammered metal surface
    PyramidFaceted,     // Diamond faceted pyramids
    WaveRipple,         // Sinusoidal water ripples
    WoodgrainNoise      // Organic growth ring noise
};

struct TextureParameters {
    TexturePatternType patternType{TexturePatternType::SphericalStipple};
    double pitchX{5.0};                     // Feature spacing along X (mm)
    double pitchY{5.0};                     // Feature spacing along Y (mm)
    double amplitude{1.0};                  // Surface relief depth / height (mm)
    double angleDeg{0.0};                   // Pattern rotation angle (deg)
    double radius{2.0};                     // Radius for dimples / stipples (mm)
    bool concave{true};                     // True for recessed craters, false for raised beads
    double noiseFrequency{0.05};            // Frequency for woodgrain
    int randomSeed{1337};                   // Deterministic random seed
    std::optional<core::Polyline> mask;     // Legacy single-vector boundary constraint
    std::vector<core::Polyline> maskVectors;// Multi-vector even-odd boundary mask
    bool clipToVectors{true};               // If true and mask vectors exist, clips strictly inside
    double zOffset{0.0};
    BlendMode blendMode{BlendMode::Add};
};

class TextureGenerator {
public:
    TextureGenerator() = default;

    [[nodiscard]] static bool isValidConfig(const TextureParameters& params, std::string* outReason = nullptr);

    // Generates masked procedural texture contribution aligned to StockMaterial world coordinates
    [[nodiscard]] static bool generateContribution(
        const TextureParameters& params,
        const core::StockMaterial& stock,
        int gridWidth,
        int gridHeight,
        HeightfieldMatrix& outContribution,
        std::vector<uint8_t>& outCoverageMask
    );

    // Applies procedural texture to target matrix strictly inside coverage
    static bool applyToMatrix(
        HeightfieldMatrix& target,
        const TextureParameters& params,
        const core::StockMaterial& stock,
        float refZ = 10.0f
    );

    [[nodiscard]] static HeightfieldMatrix generateTexture(
        const TextureParameters& params,
        int gridWidth,
        int gridHeight,
        double physicalWidth = 100.0,
        double physicalHeight = 100.0
    );

    static void applyTexture(
        HeightfieldMatrix& target,
        const TextureParameters& params,
        BlendMode blendMode = BlendMode::Add
    );

private:
    static float evaluateStipple(double x, double y, const TextureParameters& p);
    static float evaluatePyramid(double x, double y, const TextureParameters& p);
    static float evaluateWave(double x, double y, const TextureParameters& p);
    static float evaluateWoodgrain(double x, double y, const TextureParameters& p);
};

} // namespace degmill::relief
