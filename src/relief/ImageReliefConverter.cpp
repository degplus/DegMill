// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ImageReliefConverter.hpp"
#include "ReliefCompositor.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

namespace {

std::vector<float> buildGaussianKernel1D(double sigma, int& outRadius) {
    if (sigma <= 0.1) {
        outRadius = 0;
        return {1.0f};
    }
    outRadius = std::clamp(static_cast<int>(std::ceil(sigma * 3.0)), 1, 64);
    std::vector<float> kernel(static_cast<size_t>(2 * outRadius + 1), 0.0f);
    const double invTwoSigmaSq = 1.0 / (2.0 * sigma * sigma);
    double sum = 0.0;
    for (int i = -outRadius; i <= outRadius; ++i) {
        const double w = std::exp(-static_cast<double>(i * i) * invTwoSigmaSq);
        kernel[static_cast<size_t>(i + outRadius)] = static_cast<float>(w);
        sum += w;
    }
    const float invSum = (sum > 1e-12) ? static_cast<float>(1.0 / sum) : 1.0f;
    for (float& k : kernel) {
        k *= invSum;
    }
    return kernel;
}

void gaussianBlurWeighted(
    const std::vector<float>& srcVal,
    const std::vector<float>& srcCov,
    int width,
    int height,
    double sigma,
    std::vector<float>& dstVal,
    std::vector<float>& dstCov
) {
    const size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (width <= 0 || height <= 0 || srcVal.size() != total || srcCov.size() != total) {
        dstVal = srcVal;
        dstCov = srcCov;
        return;
    }

    int radius = 0;
    const std::vector<float> kernel = buildGaussianKernel1D(sigma, radius);
    if (radius <= 0) {
        dstVal = srcVal;
        dstCov = srcCov;
        return;
    }

    std::vector<float> tmpVal(total, 0.0f);
    std::vector<float> tmpCov(total, 0.0f);
    dstVal.assign(total, 0.0f);
    dstCov.assign(total, 0.0f);

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < height; ++y) {
        const size_t row = static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x) {
            double wValSum = 0.0;
            double wCovSum = 0.0;
            double wTotSum = 0.0;
            for (int k = -radius; k <= radius; ++k) {
                const int sx = std::clamp(x + k, 0, width - 1);
                const float kw = kernel[static_cast<size_t>(k + radius)];
                const float c = srcCov[row + sx];
                wValSum += static_cast<double>(kw) * srcVal[row + sx] * c;
                wCovSum += static_cast<double>(kw) * c;
                wTotSum += kw;
            }
            const float outC = (wTotSum > 1e-12) ? static_cast<float>(wCovSum / wTotSum) : 0.0f;
            tmpCov[row + x] = outC;
            tmpVal[row + x] = (wCovSum > 1e-6) ? static_cast<float>(wValSum / wCovSum) : srcVal[row + x];
        }
    }

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < height; ++y) {
        const size_t row = static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x) {
            double wValSum = 0.0;
            double wCovSum = 0.0;
            double wTotSum = 0.0;
            for (int k = -radius; k <= radius; ++k) {
                const int sy = std::clamp(y + k, 0, height - 1);
                const float kw = kernel[static_cast<size_t>(k + radius)];
                const size_t sidx = static_cast<size_t>(sy) * width + x;
                const float c = tmpCov[sidx];
                wValSum += static_cast<double>(kw) * tmpVal[sidx] * c;
                wCovSum += static_cast<double>(kw) * c;
                wTotSum += kw;
            }
            const float outC = (wTotSum > 1e-12) ? static_cast<float>(wCovSum / wTotSum) : 0.0f;
            dstCov[row + x] = outC;
            dstVal[row + x] = (wCovSum > 1e-6) ? static_cast<float>(wValSum / wCovSum) : tmpVal[row + x];
        }
    }
}

void gaussianBlurScalar(
    const std::vector<float>& src,
    int width,
    int height,
    double sigma,
    std::vector<float>& dst
) {
    const size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (width <= 0 || height <= 0 || src.size() != total) {
        dst = src;
        return;
    }

    int radius = 0;
    const std::vector<float> kernel = buildGaussianKernel1D(sigma, radius);
    if (radius <= 0) {
        dst = src;
        return;
    }

    std::vector<float> tmp(total, 0.0f);
    dst.assign(total, 0.0f);

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < height; ++y) {
        const size_t row = static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x) {
            double acc = 0.0;
            for (int k = -radius; k <= radius; ++k) {
                const int sx = std::clamp(x + k, 0, width - 1);
                acc += static_cast<double>(kernel[static_cast<size_t>(k + radius)]) * src[row + sx];
            }
            tmp[row + x] = static_cast<float>(acc);
        }
    }

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < height; ++y) {
        const size_t row = static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x) {
            double acc = 0.0;
            for (int k = -radius; k <= radius; ++k) {
                const int sy = std::clamp(y + k, 0, height - 1);
                acc += static_cast<double>(kernel[static_cast<size_t>(k + radius)])
                     * tmp[static_cast<size_t>(sy) * width + x];
            }
            dst[row + x] = static_cast<float>(acc);
        }
    }
}

} // namespace

bool ImageReliefConverter::extractNormalizedImage(
    const QImage& image,
    ImageReliefChannel channel,
    std::vector<float>& outValues,
    std::vector<float>& outCoverage,
    int& outWidth,
    int& outHeight
) {
    if (image.isNull() || image.width() <= 0 || image.height() <= 0) {
        return false;
    }

    outWidth = image.width();
    outHeight = image.height();
    const size_t total = static_cast<size_t>(outWidth) * static_cast<size_t>(outHeight);
    outValues.assign(total, 0.0f);
    outCoverage.assign(total, 1.0f);

    if (image.format() == QImage::Format_Grayscale16) {
        constexpr double kInv16 = 1.0 / 65535.0;
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (int y = 0; y < outHeight; ++y) {
            const auto* scan = reinterpret_cast<const uint16_t*>(image.constScanLine(y));
            const size_t row = static_cast<size_t>(y) * outWidth;
            for (int x = 0; x < outWidth; ++x) {
                outValues[row + x] = (channel == ImageReliefChannel::Alpha)
                    ? 1.0f
                    : static_cast<float>(static_cast<double>(scan[x]) * kInv16);
                outCoverage[row + x] = 1.0f;
            }
        }
        return true;
    }

    if (image.format() == QImage::Format_Grayscale8) {
        constexpr float kInv8 = 1.0f / 255.0f;
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (int y = 0; y < outHeight; ++y) {
            const uint8_t* scan = image.constScanLine(y);
            const size_t row = static_cast<size_t>(y) * outWidth;
            for (int x = 0; x < outWidth; ++x) {
                outValues[row + x] = (channel == ImageReliefChannel::Alpha)
                    ? 1.0f
                    : static_cast<float>(scan[x]) * kInv8;
                outCoverage[row + x] = 1.0f;
            }
        }
        return true;
    }

    const QImage rgba = (image.format() == QImage::Format_RGBA8888)
        ? image
        : image.convertToFormat(QImage::Format_RGBA8888);
    if (rgba.isNull()) {
        return false;
    }

    constexpr float kInv8 = 1.0f / 255.0f;
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < outHeight; ++y) {
        const uint8_t* scan = rgba.constScanLine(y);
        const size_t row = static_cast<size_t>(y) * outWidth;
        for (int x = 0; x < outWidth; ++x) {
            const uint8_t r = scan[x * 4 + 0];
            const uint8_t g = scan[x * 4 + 1];
            const uint8_t b = scan[x * 4 + 2];
            const uint8_t a = scan[x * 4 + 3];

            float val = 0.0f;
            switch (channel) {
                case ImageReliefChannel::Luminance:
                    val = (0.2126f * r + 0.7152f * g + 0.0722f * b) * kInv8;
                    break;
                case ImageReliefChannel::Red:
                    val = static_cast<float>(r) * kInv8;
                    break;
                case ImageReliefChannel::Green:
                    val = static_cast<float>(g) * kInv8;
                    break;
                case ImageReliefChannel::Blue:
                    val = static_cast<float>(b) * kInv8;
                    break;
                case ImageReliefChannel::Alpha:
                    val = static_cast<float>(a) * kInv8;
                    break;
            }
            outValues[row + x] = std::clamp(val, 0.0f, 1.0f);
            outCoverage[row + x] = (channel == ImageReliefChannel::Alpha)
                ? 1.0f
                : static_cast<float>(a) * kInv8;
        }
    }

    return true;
}

void ImageReliefConverter::processNormalizedField(
    std::vector<float>& values,
    std::vector<float>& coverage,
    int width,
    int height,
    const ImageReliefParams& params
) {
    const size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
    if (width <= 0 || height <= 0 || values.size() != total || coverage.size() != total) {
        return;
    }

    if (params.preSmoothPx > 0.1) {
        std::vector<float> smoothedVal;
        std::vector<float> smoothedCov;
        gaussianBlurWeighted(values, coverage, width, height, params.preSmoothPx, smoothedVal, smoothedCov);
        values = std::move(smoothedVal);
        // Preserve sharp alpha cutoff where source was originally transparent
        for (size_t i = 0; i < total; ++i) {
            if (coverage[i] <= 1e-4f) {
                smoothedCov[i] = 0.0f;
            }
        }
        coverage = std::move(smoothedCov);
    }

    // Apply invert first so Bas-Relief and zeroBackground operate in physical relief direction
    const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
    if (params.invert) {
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
            const size_t idx = static_cast<size_t>(i);
            values[idx] = std::clamp(1.0f - values[idx], 0.0f, 1.0f);
        }
    }

    std::vector<uint8_t> backgroundMask(total, 0);
    if (params.zeroBackground) {
        const float bgThresh = static_cast<float>(std::clamp(params.backgroundThreshold, 0.0, 0.99));
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
            const size_t idx = static_cast<size_t>(i);
            if (values[idx] <= bgThresh || coverage[idx] <= 1e-4f) {
                backgroundMask[idx] = 1;
            }
        }
    }

    const double basStrength = std::clamp(params.basReliefStrength, 0.0, 1.0);
    if (basStrength > 1e-4) {
        const double baseSigma = std::clamp(static_cast<double>(std::min(width, height)) * 0.04, 3.0, 40.0);
        std::vector<float> baseField;
        gaussianBlurScalar(values, width, height, baseSigma, baseField);

        const double k = 1.0 + 14.0 * basStrength;
        const double invLog = 1.0 / std::log1p(k);
        const double detailGain = 1.0 + std::clamp(params.detailBoost, 0.0, 1.5) * basStrength;

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
            const size_t idx = static_cast<size_t>(i);
            const double v = std::clamp(static_cast<double>(values[idx]), 0.0, 1.0);
            const double b = std::clamp(static_cast<double>(baseField[idx]), 0.0, 1.0);
            const double detail = v - b;
            const double bComp = std::log1p(k * b) * invLog;
            const double bOut = b * (1.0 - basStrength) + bComp * basStrength;
            const double out = bOut + detail * detailGain;
            values[idx] = static_cast<float>(std::clamp(out, 0.0, 1.0));
        }
    }

    const double gamma = std::clamp(params.gamma, 0.05, 5.0);
    const bool applyGamma = std::abs(gamma - 1.0) > 1e-5;

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
        const size_t idx = static_cast<size_t>(i);
        if (backgroundMask[idx] != 0) {
            values[idx] = 0.0f;
            coverage[idx] = 0.0f;
            continue;
        }
        float v = std::clamp(values[idx], 0.0f, 1.0f);
        if (applyGamma) {
            v = static_cast<float>(std::pow(static_cast<double>(v), gamma));
        }
        values[idx] = std::clamp(v, 0.0f, 1.0f);
    }
}

bool ImageReliefConverter::generateNormalizedSampleGrid(
    const core::BitmapLayer& bitmapLayer,
    const core::StockMaterial& stock,
    int gridWidth,
    int gridHeight,
    const ImageReliefParams& params,
    NormalizedSampleGrid& outGrid
) {
    if (bitmapLayer.isEmpty() || gridWidth <= 0 || gridHeight <= 0) {
        return false;
    }

    std::vector<float> imgValues;
    std::vector<float> imgCoverage;
    int imgW = 0;
    int imgH = 0;
    if (!extractNormalizedImage(bitmapLayer.image, params.channel, imgValues, imgCoverage, imgW, imgH)) {
        return false;
    }

    processNormalizedField(imgValues, imgCoverage, imgW, imgH, params);

    const double physW = (stock.width > 0.0) ? stock.width : 100.0;
    const double physH = (stock.height > 0.0) ? stock.height : 100.0;
    outGrid.width = gridWidth;
    outGrid.height = gridHeight;
    outGrid.physicalWidth = physW;
    outGrid.physicalHeight = physH;
    const size_t total = static_cast<size_t>(gridWidth) * static_cast<size_t>(gridHeight);
    outGrid.normValues.assign(total, 0.0f);
    outGrid.coverageMask.assign(total, 0);

    const core::BoundingBox2D stockBounds = stock.physicalBounds();
    const double dx = (gridWidth > 1) ? physW / static_cast<double>(gridWidth - 1) : physW;
    const double dy = (gridHeight > 1) ? physH / static_cast<double>(gridHeight - 1) : physH;

    const core::Point2D bmpCenter = bitmapLayer.centerPoint();
    const double halfW = bitmapLayer.widthMm * 0.5;
    const double halfH = bitmapLayer.heightMm * 0.5;
    const double invW = 1.0 / bitmapLayer.widthMm;
    const double invH = 1.0 / bitmapLayer.heightMm;

    const double rad = bitmapLayer.rotationDeg * (std::numbers::pi / 180.0);
    const double cosA = std::cos(rad);
    const double sinA = std::sin(rad);

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int gy = 0; gy < gridHeight; ++gy) {
        const double wy = stockBounds.minPoint.y + (static_cast<double>(gy) + 0.5) * dy;
        const double ry = wy - bmpCenter.y;
        const size_t rowOffset = static_cast<size_t>(gy) * static_cast<size_t>(gridWidth);

        for (int gx = 0; gx < gridWidth; ++gx) {
            const double wx = stockBounds.minPoint.x + (static_cast<double>(gx) + 0.5) * dx;
            const double rx = wx - bmpCenter.x;

            // Inverse rotation (-rotationDeg) into local unrotated bitmap space
            const double lx =  rx * cosA + ry * sinA;
            const double ly = -rx * sinA + ry * cosA;

            if (std::abs(lx) > halfW || std::abs(ly) > halfH) {
                continue;
            }

            // QImage row 0 corresponds to top (+halfH), row imgH-1 to bottom (-halfH)
            const double nx = lx * invW + 0.5;
            const double ny = 0.5 - ly * invH;
            const double px = std::clamp(nx * static_cast<double>(imgW) - 0.5, 0.0, static_cast<double>(imgW - 1));
            const double py = std::clamp(ny * static_cast<double>(imgH) - 0.5, 0.0, static_cast<double>(imgH - 1));

            const int x0 = static_cast<int>(std::floor(px));
            const int y0 = static_cast<int>(std::floor(py));
            const int x1 = std::min(imgW - 1, x0 + 1);
            const int y1 = std::min(imgH - 1, y0 + 1);
            const float fx = static_cast<float>(px - x0);
            const float fy = static_cast<float>(py - y0);

            const size_t i00 = static_cast<size_t>(y0) * imgW + x0;
            const size_t i10 = static_cast<size_t>(y0) * imgW + x1;
            const size_t i01 = static_cast<size_t>(y1) * imgW + x0;
            const size_t i11 = static_cast<size_t>(y1) * imgW + x1;

            const float c0 = imgCoverage[i00] * (1.0f - fx) + imgCoverage[i10] * fx;
            const float c1 = imgCoverage[i01] * (1.0f - fx) + imgCoverage[i11] * fx;
            const float cov = std::clamp(c0 * (1.0f - fy) + c1 * fy, 0.0f, 1.0f);

            const uint8_t maskByte = static_cast<uint8_t>(std::lround(cov * 255.0f));
            if (maskByte == 0) {
                continue;
            }

            // Coverage-weighted bilinear sample prevents background bleed on alpha edges
            const float w00 = imgCoverage[i00] * (1.0f - fx) * (1.0f - fy);
            const float w10 = imgCoverage[i10] * fx * (1.0f - fy);
            const float w01 = imgCoverage[i01] * (1.0f - fx) * fy;
            const float w11 = imgCoverage[i11] * fx * fy;
            const float wSum = w00 + w10 + w01 + w11;

            float normVal = 0.0f;
            if (wSum > 1e-6f) {
                normVal = (imgValues[i00] * w00 + imgValues[i10] * w10 +
                           imgValues[i01] * w01 + imgValues[i11] * w11) / wSum;
            } else {
                const float v0 = imgValues[i00] * (1.0f - fx) + imgValues[i10] * fx;
                const float v1 = imgValues[i01] * (1.0f - fx) + imgValues[i11] * fx;
                normVal = v0 * (1.0f - fy) + v1 * fy;
            }

            const size_t idx = rowOffset + static_cast<size_t>(gx);
            outGrid.normValues[idx] = normVal;
            outGrid.coverageMask[idx] = maskByte;
        }
    }

    return true;
}

bool ImageReliefConverter::applyNormalizedSampleGrid(
    const NormalizedSampleGrid& sampleGrid,
    const ImageReliefParams& params,
    HeightfieldMatrix& inOutTarget,
    float refZ
) {
    if (!sampleGrid.valid() || inOutTarget.empty() ||
        inOutTarget.width() != sampleGrid.width || inOutTarget.height() != sampleGrid.height) {
        return false;
    }

    const size_t total = static_cast<size_t>(sampleGrid.width) * static_cast<size_t>(sampleGrid.height);
    std::vector<float> contribution(total, 0.0f);
    const double maxZ = params.maxZ;
    const double baseZ = params.baseZ;

    const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
        const size_t idx = static_cast<size_t>(i);
        if (sampleGrid.coverageMask[idx] != 0) {
            contribution[idx] = static_cast<float>(baseZ + static_cast<double>(sampleGrid.normValues[idx]) * maxZ);
        }
    }

    ReliefCompositor::blendLayer(
        inOutTarget.data(),
        contribution.data(),
        sampleGrid.coverageMask.data(),
        inOutTarget.width(),
        inOutTarget.height(),
        params.blendMode,
        1.0f,
        false,
        refZ
    );
    return true;
}

bool ImageReliefConverter::generateContribution(
    const core::BitmapLayer& bitmapLayer,
    const core::StockMaterial& stock,
    int gridWidth,
    int gridHeight,
    const ImageReliefParams& params,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    NormalizedSampleGrid sampleGrid;
    if (!generateNormalizedSampleGrid(bitmapLayer, stock, gridWidth, gridHeight, params, sampleGrid)) {
        return false;
    }

    outContribution = HeightfieldMatrix(
        sampleGrid.width, sampleGrid.height, sampleGrid.physicalWidth, sampleGrid.physicalHeight, 0.0f);
    outCoverageMask = std::move(sampleGrid.coverageMask);
    const size_t total = static_cast<size_t>(sampleGrid.width) * static_cast<size_t>(sampleGrid.height);
    float* outPtr = outContribution.data();
    const double maxZ = params.maxZ;
    const double baseZ = params.baseZ;

    const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
        const size_t idx = static_cast<size_t>(i);
        if (outCoverageMask[idx] != 0) {
            outPtr[idx] = static_cast<float>(baseZ + static_cast<double>(sampleGrid.normValues[idx]) * maxZ);
        }
    }

    return true;
}

bool ImageReliefConverter::applyToMatrix(
    const core::BitmapLayer& bitmapLayer,
    const core::StockMaterial& stock,
    const ImageReliefParams& params,
    HeightfieldMatrix& inOutTarget,
    float refZ
) {
    if (inOutTarget.empty()) {
        return false;
    }

    NormalizedSampleGrid sampleGrid;
    if (!generateNormalizedSampleGrid(
            bitmapLayer,
            stock,
            inOutTarget.width(),
            inOutTarget.height(),
            params,
            sampleGrid)) {
        return false;
    }

    return applyNormalizedSampleGrid(sampleGrid, params, inOutTarget, refZ);
}

QImage ImageReliefConverter::toGrayscale16Image(
    const HeightfieldMatrix& matrix,
    float* outMinZ,
    float* outMaxZ
) {
    const int w = matrix.width();
    const int h = matrix.height();
    if (w <= 0 || h <= 0 || matrix.empty()) {
        if (outMinZ) *outMinZ = 0.0f;
        if (outMaxZ) *outMaxZ = 0.0f;
        return {};
    }

    const float minZ = matrix.minZ();
    const float maxZ = matrix.maxZ();
    if (outMinZ) *outMinZ = minZ;
    if (outMaxZ) *outMaxZ = maxZ;

    const float spanZ = maxZ - minZ;
    QImage img(w, h, QImage::Format_Grayscale16);
    if (img.isNull()) return {};

    if (spanZ < 1e-6f) {
        img.fill(Qt::black);
        return img;
    }

    const double invSpan = 1.0 / static_cast<double>(spanZ);
    for (int y = 0; y < h; ++y) {
        auto* scan = reinterpret_cast<quint16*>(img.scanLine(y));
        const int srcY = h - 1 - y;
        for (int x = 0; x < w; ++x) {
            const double norm = std::clamp(
                static_cast<double>(matrix.get(x, srcY) - minZ) * invSpan,
                0.0, 1.0);
            scan[x] = static_cast<quint16>(std::lround(norm * 65535.0));
        }
    }
    return img;
}

} // namespace degmill::relief
