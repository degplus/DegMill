// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "TextureGenerator.hpp"
#include "RasterMask.hpp"
#include "ReliefCompositor.hpp"
#include "ReliefCurveUtils.hpp"
#include "ReliefLayer.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

namespace {

std::vector<core::Polyline> collectLocalMaskPolygons(
    const TextureParameters& params,
    const core::Point2D& originMin
) {
    std::vector<core::Polyline> localPolys;
    auto appendPoly = [&](const core::Polyline& worldPoly) {
        if (!worldPoly.isClosed() || worldPoly.pointCount() < 3) return;
        const auto pts = tessellatePolylinePoints(worldPoly, 0.02);
        if (pts.size() < 3) return;
        core::Polyline local(true);
        for (const auto& pt : pts) {
            local.addPoint(pt - originMin);
        }
        if (local.pointCount() >= 3) {
            localPolys.push_back(std::move(local));
        }
    };

    for (const auto& poly : params.maskVectors) {
        appendPoly(poly);
    }
    if (localPolys.empty() && params.mask.has_value()) {
        appendPoly(*params.mask);
    }
    return localPolys;
}

} // anonymous namespace

float TextureGenerator::evaluateStipple(double x, double y, const TextureParameters& p) {
    const double pX = (p.pitchX > 1e-4) ? p.pitchX : 5.0;
    const double pY = (p.pitchY > 1e-4) ? p.pitchY : 5.0;
    const double r = (p.radius > 1e-4) ? p.radius : (std::min(pX, pY) * 0.4);

    double cellX = std::fmod(x, pX);
    if (cellX < 0.0) cellX += pX;
    double cellY = std::fmod(y, pY);
    if (cellY < 0.0) cellY += pY;

    const double dx = cellX - pX * 0.5;
    const double dy = cellY - pY * 0.5;
    const double dist = std::hypot(dx, dy);

    if (dist <= r) {
        const double factor = std::sqrt(std::max(0.0, 1.0 - (dist / r) * (dist / r)));
        if (p.concave) {
            return static_cast<float>(p.amplitude * (factor - 1.0));
        }
        return static_cast<float>(p.amplitude * factor);
    }
    return 0.0f;
}

float TextureGenerator::evaluatePyramid(double x, double y, const TextureParameters& p) {
    const double pX = (p.pitchX > 1e-4) ? p.pitchX : 5.0;
    const double pY = (p.pitchY > 1e-4) ? p.pitchY : 5.0;

    double cellX = std::fmod(x, pX);
    if (cellX < 0.0) cellX += pX;
    double cellY = std::fmod(y, pY);
    if (cellY < 0.0) cellY += pY;

    const double u = std::abs(cellX - pX * 0.5);
    const double v = std::abs(cellY - pY * 0.5);
    const double factor = std::max(0.0, std::min(1.0 - (2.0 * u / pX), 1.0 - (2.0 * v / pY)));
    return static_cast<float>(p.amplitude * factor);
}

float TextureGenerator::evaluateWave(double x, double y, const TextureParameters& p) {
    const double angleRad = p.angleDeg * std::numbers::pi / 180.0;
    const double u = x * std::cos(angleRad) + y * std::sin(angleRad);
    const double lambda = (p.pitchX > 1e-4) ? p.pitchX : 10.0;
    const double val = std::sin((u / lambda) * 2.0 * std::numbers::pi);
    return static_cast<float>(p.amplitude * val);
}

float TextureGenerator::evaluateWoodgrain(double x, double y, const TextureParameters& p) {
    const double ringSpacing = (p.pitchX > 1e-4) ? p.pitchX : 5.0;
    const double freq = (p.noiseFrequency > 1e-6) ? p.noiseFrequency : 0.05;
    const double seedOffset = static_cast<double>(p.randomSeed % 997) * 0.13;

    const double r = std::hypot(x, y * 1.5);
    const double perturbation = std::sin(x * freq + seedOffset) * std::cos(y * freq - seedOffset) * (ringSpacing * 0.25);
    const double effectiveR = r + perturbation;

    const double ringPhase = (effectiveR / ringSpacing) * 2.0 * std::numbers::pi;
    double factor = (1.0 + std::sin(ringPhase)) * 0.5;
    factor = factor * factor;
    return static_cast<float>(p.amplitude * factor);
}

bool TextureGenerator::isValidConfig(const TextureParameters& params, std::string* outReason) {
    if (params.pitchX <= 1e-4 || params.pitchY <= 1e-4) {
        if (outReason) *outReason = "Pitch X and Y must be greater than zero.";
        return false;
    }
    return true;
}

bool TextureGenerator::generateContribution(
    const TextureParameters& params,
    const core::StockMaterial& stock,
    int gridWidth,
    int gridHeight,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    if (!isValidConfig(params)) {
        return false;
    }

    const int w = std::max(1, gridWidth);
    const int h = std::max(1, gridHeight);
    outContribution = HeightfieldMatrix(w, h, stock.width, stock.height, 0.0f);

    const auto stockBounds = stock.physicalBounds();
    const double x0 = stockBounds.minPoint.x;
    const double y0 = stockBounds.minPoint.y;
    const double dx = stock.width / (w > 1 ? (w - 1) : 1);
    const double dy = stock.height / (h > 1 ? (h - 1) : 1);

    std::vector<core::Polyline> localMaskPolys;
    if (params.clipToVectors) {
        localMaskPolys = collectLocalMaskPolygons(params, stockBounds.minPoint);
    }

    const bool useMask = params.clipToVectors && !localMaskPolys.empty();
    if (useMask) {
        RasterMask rMask(w, h, 0);
        rMask.rasterizePolygons(localMaskPolys, dx, dy, 255);
        outCoverageMask = rMask.buffer();
    } else {
        outCoverageMask.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 255);
    }

    const double angleRad = params.angleDeg * std::numbers::pi / 180.0;
    const double cosA = std::cos(angleRad);
    const double sinA = std::sin(angleRad);
    const bool rotatePattern = (params.patternType != TexturePatternType::WaveRipple) &&
                               (std::abs(params.angleDeg) > 1e-4);

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int gy = 0; gy < h; ++gy) {
        const double py = y0 + static_cast<double>(gy) * dy;
        const size_t rowOffset = static_cast<size_t>(gy) * static_cast<size_t>(w);
        for (int gx = 0; gx < w; ++gx) {
            const size_t idx = rowOffset + static_cast<size_t>(gx);
            if (outCoverageMask[idx] == 0) {
                continue;
            }
            const double px = x0 + static_cast<double>(gx) * dx;
            const double sx = rotatePattern ? (px * cosA + py * sinA) : px;
            const double sy = rotatePattern ? (-px * sinA + py * cosA) : py;

            float val = 0.0f;
            switch (params.patternType) {
                case TexturePatternType::SphericalStipple:
                    val = evaluateStipple(sx, sy, params);
                    break;
                case TexturePatternType::PyramidFaceted:
                    val = evaluatePyramid(sx, sy, params);
                    break;
                case TexturePatternType::WaveRipple:
                    val = evaluateWave(px, py, params);
                    break;
                case TexturePatternType::WoodgrainNoise:
                    val = evaluateWoodgrain(sx, sy, params);
                    break;
            }
            outContribution.data()[idx] = val + static_cast<float>(params.zOffset);
        }
    }

    return true;
}

bool TextureGenerator::applyToMatrix(
    HeightfieldMatrix& target,
    const TextureParameters& params,
    const core::StockMaterial& stock,
    float refZ
) {
    if (target.empty()) return false;
    HeightfieldMatrix contribution;
    std::vector<uint8_t> coverageMask;
    if (!generateContribution(params, stock, target.width(), target.height(), contribution, coverageMask)) {
        return false;
    }

    ReliefCompositor::blendLayer(
        target.data(),
        contribution.data(),
        coverageMask.data(),
        target.width(),
        target.height(),
        params.blendMode,
        1.0f,
        false,
        refZ,
        0);
    return true;
}

HeightfieldMatrix TextureGenerator::generateTexture(
    const TextureParameters& params,
    int gridWidth,
    int gridHeight,
    double physicalWidth,
    double physicalHeight
) {
    core::StockMaterial stock;
    stock.width = physicalWidth;
    stock.height = physicalHeight;
    stock.origin = core::OriginPosition::BottomLeft;
    HeightfieldMatrix out;
    std::vector<uint8_t> mask;
    if (!generateContribution(params, stock, gridWidth, gridHeight, out, mask)) {
        return HeightfieldMatrix(std::max(1, gridWidth), std::max(1, gridHeight), physicalWidth, physicalHeight, 0.0f);
    }
    return out;
}

void TextureGenerator::applyTexture(
    HeightfieldMatrix& target,
    const TextureParameters& params,
    BlendMode blendMode
) {
    TextureParameters p = params;
    p.blendMode = blendMode;
    core::StockMaterial stock;
    stock.width = target.physicalWidth();
    stock.height = target.physicalHeight();
    stock.origin = core::OriginPosition::BottomLeft;
    applyToMatrix(target, p, stock, 10.0f);
}

} // namespace degmill::relief
