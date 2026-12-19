// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ReliefCompositor.hpp"
#include <algorithm>
#include <cmath>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

HeightfieldMatrix ReliefCompositor::composite(
    std::span<const std::shared_ptr<ReliefLayer>> layers,
    int width,
    int height,
    double physicalW,
    double physicalH,
    float refZ,
    const HeightfieldMatrix* baseMatrix,
    int numThreads
) {
    if (layers.empty() && baseMatrix == nullptr) {
        return HeightfieldMatrix(width, height, physicalW, physicalH, 0.0f);
    }

    HeightfieldMatrix result;
    if (baseMatrix != nullptr) {
        result = *baseMatrix;
    } else if (width > 0 && height > 0) {
        result = HeightfieldMatrix(width, height, physicalW, physicalH, 0.0f);
    } else if (!layers.empty() && layers[0] != nullptr) {
        const auto& firstMat = layers[0]->matrix();
        result = HeightfieldMatrix(firstMat.width(), firstMat.height(), firstMat.physicalWidth(), firstMat.physicalHeight(), 0.0f);
    } else {
        result = HeightfieldMatrix(width, height, physicalW, physicalH, 0.0f);
    }

    int w = result.width();
    int h = result.height();

    for (const auto& layer : layers) {
        if (!layer || !layer->isVisible() || layer->opacity() <= 0.0f) {
            continue;
        }

        const auto& srcMat = layer->matrix();
        // If layer size matches result size, direct fast path
        if (srcMat.width() == w && srcMat.height() == h) {
            const auto* mask = layer->rasterMask();
            const uint8_t* maskData = mask ? mask->data() : nullptr;

            blendLayer(
                result.data(),
                srcMat.data(),
                maskData,
                w,
                h,
                layer->blendMode(),
                layer->opacity(),
                layer->isInvertZ(),
                refZ,
                numThreads
            );
        } else {
            // Resample layer to target size
            HeightfieldMatrix resampled = srcMat.resample(w, h);
            const auto* mask = layer->rasterMask();
            RasterMask resampledMask;
            const uint8_t* maskData = nullptr;
            if (mask) {
                resampledMask.resize(w, h, 0);
                resampledMask.rasterizePolygons(layer->clippingMasks(), result.deltaX(), result.deltaY(), 255);
                maskData = resampledMask.data();
            }

            blendLayer(
                result.data(),
                resampled.data(),
                maskData,
                w,
                h,
                layer->blendMode(),
                layer->opacity(),
                layer->isInvertZ(),
                refZ,
                numThreads
            );
        }
    }

    return result;
}

void ReliefCompositor::compositeRegion(
    std::span<const std::shared_ptr<ReliefLayer>> layers,
    HeightfieldMatrix& target,
    int startX,
    int startY,
    int regionW,
    int regionH,
    float refZ,
    int /*numThreads*/
) {
    int tW = target.width();
    int tH = target.height();
    int endX = std::min(tW, startX + regionW);
    int endY = std::min(tH, startY + regionH);

    for (const auto& layer : layers) {
        if (!layer || !layer->isVisible() || layer->opacity() <= 0.0f) {
            continue;
        }

        const auto& srcMat = layer->matrix();
        bool needsResample = (srcMat.width() != tW || srcMat.height() != tH);
        float invFactor = layer->isInvertZ() ? -1.0f : 1.0f;
        float opacity = layer->opacity();
        BlendMode mode = layer->blendMode();
        const auto* mask = layer->rasterMask();
        float denom = (std::abs(refZ) > 1e-6f) ? refZ : 1.0f;

        // Use the same resample as composite() to guarantee pixel-identical results.
        // The pre-resampled matrix is computed for the full target dimensions,
        // matching exactly what blendLayer() sees during a full composite().
        const HeightfieldMatrix* srcPtr = &srcMat;
        HeightfieldMatrix resampled;
        if (needsResample) {
            resampled = srcMat.resample(tW, tH);
            srcPtr = &resampled;
        }

        RasterMask resampledMask;
        const uint8_t* maskData = nullptr;
        if (mask) {
            resampledMask.resize(tW, tH, 0);
            resampledMask.rasterizePolygons(layer->clippingMasks(), target.deltaX(), target.deltaY(), 255);
            maskData = resampledMask.data();
        }

        for (int y = std::max(0, startY); y < endY; ++y) {
            size_t rowOffset = static_cast<size_t>(y) * tW;
            for (int x = std::max(0, startX); x < endX; ++x) {
                size_t idx = rowOffset + x;
                float maskAlpha = (maskData != nullptr) ? (static_cast<float>(maskData[idx]) / 255.0f) : 1.0f;
                float alpha = opacity * maskAlpha;
                if (alpha <= 0.0f) continue;

                float baseVal = target.data()[idx];
                float layerVal = srcPtr->data()[idx] * invFactor * alpha;
                float newVal = baseVal;

                switch (mode) {
                    case BlendMode::Add:
                        newVal = baseVal + layerVal;
                        break;
                    case BlendMode::Subtract:
                        newVal = baseVal - layerVal;
                        break;
                    case BlendMode::MergeHigh:
                        newVal = std::max(baseVal, layerVal);
                        break;
                    case BlendMode::MergeLow:
                        newVal = std::min(baseVal, layerVal);
                        break;
                    case BlendMode::Multiply:
                        newVal = (baseVal * layerVal) / denom;
                        break;
                    case BlendMode::Replace:
                        newVal = (alpha >= 0.99999f) ? layerVal : (baseVal * (1.0f - alpha) + layerVal);
                        break;
                }
                target.data()[idx] = std::isfinite(newVal) ? newVal : 0.0f;
            }
        }
    }
}

void ReliefCompositor::blendLayer(
    float* baseData,
    const float* layerData,
    const uint8_t* maskData,
    int width,
    int height,
    BlendMode mode,
    float opacity,
    bool invertZ,
    float refZ,
    int numThreads
) {
    if (baseData == nullptr || layerData == nullptr || width <= 0 || height <= 0 || opacity <= 0.0f) {
        return;
    }

    const float invFactor = invertZ ? -1.0f : 1.0f;
    const float denom = (std::abs(refZ) > 1e-6f) ? refZ : 1.0f;

#if defined(_OPENMP)
    int maxThreads = omp_get_max_threads();
    int threadsToUse = (numThreads > 0) ? std::min(numThreads, maxThreads) : maxThreads;
    #pragma omp parallel for num_threads(threadsToUse) schedule(static, 32)
#else
    (void)numThreads;
#endif
    for (int y = 0; y < height; ++y) {
        size_t rowOffset = static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x) {
            size_t idx = rowOffset + x;
            float maskAlpha = (maskData != nullptr) ? (static_cast<float>(maskData[idx]) / 255.0f) : 1.0f;
            float alpha = opacity * maskAlpha;
            if (alpha <= 0.0f) continue;

            float baseVal = baseData[idx];
            float layerVal = layerData[idx] * invFactor * alpha;
            float newVal = baseVal;

            switch (mode) {
                case BlendMode::Add:
                    newVal = baseVal + layerVal;
                    break;
                case BlendMode::Subtract:
                    newVal = baseVal - layerVal;
                    break;
                case BlendMode::MergeHigh:
                    newVal = std::max(baseVal, layerVal);
                    break;
                case BlendMode::MergeLow:
                    newVal = std::min(baseVal, layerVal);
                    break;
                case BlendMode::Multiply:
                    newVal = (baseVal * layerVal) / denom;
                    break;
                case BlendMode::Replace:
                    newVal = (alpha >= 0.99999f) ? layerVal : (baseVal * (1.0f - alpha) + layerVal);
                    break;
            }
            baseData[idx] = std::isfinite(newVal) ? newVal : 0.0f;
        }
    }
}

} // namespace degmill::relief
