// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "core/Types.hpp"
#include <QImage>

namespace degmill::relief {

enum class ImageReliefChannel : uint8_t {
    Luminance = 0,
    Red = 1,
    Green = 2,
    Blue = 3,
    Alpha = 4
};

struct ImageReliefParams {
    double maxZ{5.0};
    double baseZ{0.0};
    double gamma{1.0};
    bool invert{false};
    bool zeroBackground{false};
    double backgroundThreshold{0.02};
    double preSmoothPx{0.0};
    double basReliefStrength{0.0};
    double detailBoost{0.35};
    ImageReliefChannel channel{ImageReliefChannel::Luminance};
    BlendMode blendMode{BlendMode::Add};
};

struct NormalizedSampleGrid {
    int width{0};
    int height{0};
    double physicalWidth{100.0};
    double physicalHeight{100.0};
    std::vector<float> normValues;
    std::vector<uint8_t> coverageMask;

    [[nodiscard]] bool valid() const noexcept {
        const size_t total = static_cast<size_t>(std::max(0, width)) * static_cast<size_t>(std::max(0, height));
        return width > 0 && height > 0 && normValues.size() == total && coverageMask.size() == total;
    }
};

class ImageReliefConverter {
public:
    /**
     * @brief Extracts normalized [0, 1] scalar values and [0, 1] coverage alpha
     *        from an 8-bit or 16-bit QImage without degrading 16-bit precision.
     */
    static bool extractNormalizedImage(
        const QImage& image,
        ImageReliefChannel channel,
        std::vector<float>& outValues,
        std::vector<float>& outCoverage,
        int& outWidth,
        int& outHeight
    );

    /**
     * @brief Applies optional pre-smoothing, invert, Bas-Relief dynamic compression,
     *        zero-background cutoff, and gamma in-place on normalized image buffers.
     */
    static void processNormalizedField(
        std::vector<float>& values,
        std::vector<float>& coverage,
        int width,
        int height,
        const ImageReliefParams& params
    );

    /**
     * @brief Generates the physical relief height matrix and coverage mask (0..255)
     *        mapped 1:1 from a BitmapLayer onto the target model grid (supporting rotation).
     */
    static bool generateContribution(
        const core::BitmapLayer& bitmapLayer,
        const core::StockMaterial& stock,
        int gridWidth,
        int gridHeight,
        const ImageReliefParams& params,
        HeightfieldMatrix& outContribution,
        std::vector<uint8_t>& outCoverageMask
    );

    /**
     * @brief Samples processed image values into a reusable normalized [0, 1] grid
     *        independent of maxZ, baseZ, and blendMode for rapid interactive updates.
     */
    static bool generateNormalizedSampleGrid(
        const core::BitmapLayer& bitmapLayer,
        const core::StockMaterial& stock,
        int gridWidth,
        int gridHeight,
        const ImageReliefParams& params,
        NormalizedSampleGrid& outGrid
    );

    /**
     * @brief Scales and blends a cached NormalizedSampleGrid onto inOutTarget.
     */
    static bool applyNormalizedSampleGrid(
        const NormalizedSampleGrid& sampleGrid,
        const ImageReliefParams& params,
        HeightfieldMatrix& inOutTarget,
        float refZ = 10.0f
    );

    /**
     * @brief Applies a BitmapLayer heightmap onto a target HeightfieldMatrix using
     *        params.blendMode. BlendMode::Replace only replaces inside the bitmap bounds.
     */
    static bool applyToMatrix(
        const core::BitmapLayer& bitmapLayer,
        const core::StockMaterial& stock,
        const ImageReliefParams& params,
        HeightfieldMatrix& inOutTarget,
        float refZ = 10.0f
    );

    /**
     * @brief Converts a HeightfieldMatrix into a lossless 16-bit grayscale QImage
     *        (Format_Grayscale16), mapping [minZ, maxZ] to [0, 65535] with Y-top orientation.
     *        Flat reliefs (spanZ < 1e-6) produce an all-zero (black) 16-bit image.
     */
    [[nodiscard]] static QImage toGrayscale16Image(
        const HeightfieldMatrix& matrix,
        float* outMinZ = nullptr,
        float* outMaxZ = nullptr
    );
};

} // namespace degmill::relief
