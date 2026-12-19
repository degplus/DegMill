// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ReliefFilters.hpp"
#include "RasterMask.hpp"
#include "geometry/BezierCurve.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

namespace {

std::vector<float> buildGaussian1D(double sigma, int& outRadius) {
    if (sigma <= 0.1) {
        outRadius = 0;
        return {1.0f};
    }
    outRadius = std::clamp(static_cast<int>(std::ceil(sigma * 3.0)), 1, 80);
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

core::Polyline flattenClosedPolylineLocal(const core::Polyline& worldPoly, const core::Point2D& originMin) {
    core::Polyline local(true);
    const size_t n = worldPoly.pointCount();
    if (n < 2 || (n < 3 && !worldPoly.hasCurves())) return local;

    for (size_t i = 0; i < n; ++i) {
        const auto& nA = worldPoly.nodeAt(i);
        const auto& nB = worldPoly.nodeAt((i + 1) % n);

        if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
            const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
            for (const auto& bez : beziers) {
                geometry::CubicBezier cb(bez.p0, bez.p1, bez.p2, bez.p3);
                const auto pts = cb.tessellate(0.02);
                for (size_t k = 0; k + 1 < pts.size(); ++k) {
                    local.addPoint(pts[k] - originMin);
                }
            }
        } else if (nA.hasHandleOut || nB.hasHandleIn) {
            const core::Point2D p0 = nA.point;
            const core::Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const core::Point2D p2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            const core::Point2D p3 = nB.point;
            geometry::CubicBezier cb(p0, p1, p2, p3);
            const auto pts = cb.tessellate(0.02);
            for (size_t k = 0; k + 1 < pts.size(); ++k) {
                local.addPoint(pts[k] - originMin);
            }
        } else {
            local.addPoint(nA.point - originMin);
        }
    }
    return local;
}

std::vector<float> buildMaskAlpha(
    int w,
    int h,
    double dx,
    double dy,
    const std::vector<core::Polyline>& selectedVectors,
    const core::StockMaterial& stock,
    double featherMm
) {
    std::vector<core::Polyline> closedLocalPolys;
    const core::Point2D originMin = stock.physicalBounds().minPoint;
    for (const auto& poly : selectedVectors) {
        if (poly.isClosed() && (poly.pointCount() >= 3 || (poly.pointCount() >= 2 && poly.hasCurves()))) {
            core::Polyline local = flattenClosedPolylineLocal(poly, originMin);
            if (local.pointCount() >= 3) {
                closedLocalPolys.push_back(std::move(local));
            }
        }
    }
    if (closedLocalPolys.empty()) {
        return {};
    }

    RasterMask mask(w, h, 0);
    mask.rasterizePolygons(closedLocalPolys, dx, dy, 255);

    const size_t total = static_cast<size_t>(w) * static_cast<size_t>(h);
    std::vector<float> alpha(total, 0.0f);
    for (size_t i = 0; i < total; ++i) {
        alpha[i] = (mask.data()[i] > 0) ? 1.0f : 0.0f;
    }

    if (featherMm <= 1e-4) {
        return alpha;
    }

    const double sigmaX = std::max(0.5, (featherMm * 0.5) / std::max(1e-6, dx));
    const double sigmaY = std::max(0.5, (featherMm * 0.5) / std::max(1e-6, dy));
    int rx = 0, ry = 0;
    const std::vector<float> kx = buildGaussian1D(sigmaX, rx);
    const std::vector<float> ky = buildGaussian1D(sigmaY, ry);

    std::vector<float> tmp(total, 0.0f);
    std::vector<float> blurred(total, 0.0f);

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int k = -rx; k <= rx; ++k) {
                const int sx = std::clamp(x + k, 0, w - 1);
                acc += static_cast<double>(kx[static_cast<size_t>(k + rx)]) * alpha[row + sx];
            }
            tmp[row + x] = static_cast<float>(acc);
        }
    }

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int k = -ry; k <= ry; ++k) {
                const int sy = std::clamp(y + k, 0, h - 1);
                acc += static_cast<double>(ky[static_cast<size_t>(k + ry)]) * tmp[static_cast<size_t>(sy) * w + x];
            }
            blurred[row + x] = static_cast<float>(acc);
        }
    }

    // Strict inward feather: outside remains 0.0 (unchanged), inside edge ramps [0..1]
    const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
        const size_t idx = static_cast<size_t>(i);
        if (mask.data()[idx] == 0) {
            alpha[idx] = 0.0f;
        } else {
            alpha[idx] = std::clamp((blurred[idx] - 0.5f) * 2.0f, 0.0f, 1.0f);
        }
    }
    return alpha;
}

void smoothPassGaussian(
    const float* src,
    float* tmp,
    float* dst,
    int w,
    int h,
    const std::vector<float>& kx,
    int rx,
    const std::vector<float>& ky,
    int ry
) {
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int k = -rx; k <= rx; ++k) {
                const int sx = std::clamp(x + k, 0, w - 1);
                acc += static_cast<double>(kx[static_cast<size_t>(k + rx)]) * src[row + sx];
            }
            tmp[row + x] = static_cast<float>(acc);
        }
    }

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            double acc = 0.0;
            for (int k = -ry; k <= ry; ++k) {
                const int sy = std::clamp(y + k, 0, h - 1);
                acc += static_cast<double>(ky[static_cast<size_t>(k + ry)]) * tmp[static_cast<size_t>(sy) * w + x];
            }
            dst[row + x] = static_cast<float>(acc);
        }
    }
}

void smoothPassBilateral(
    const float* src,
    float* tmp,
    float* dst,
    int w,
    int h,
    const std::vector<float>& kx,
    int rx,
    const std::vector<float>& ky,
    int ry,
    double sigmaZ
) {
    const double invTwoSigmaZSq = 1.0 / (2.0 * std::max(1e-4, sigmaZ * sigmaZ));

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            const float centerZ = src[row + x];
            double num = 0.0;
            double den = 0.0;
            for (int k = -rx; k <= rx; ++k) {
                const int sx = std::clamp(x + k, 0, w - 1);
                const float sampleZ = src[row + sx];
                const double dz = static_cast<double>(sampleZ - centerZ);
                const double wRange = std::exp(-(dz * dz) * invTwoSigmaZSq);
                const double weight = static_cast<double>(kx[static_cast<size_t>(k + rx)]) * wRange;
                num += weight * sampleZ;
                den += weight;
            }
            tmp[row + x] = (den > 1e-12) ? static_cast<float>(num / den) : centerZ;
        }
    }

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            const float centerZ = tmp[row + x];
            double num = 0.0;
            double den = 0.0;
            for (int k = -ry; k <= ry; ++k) {
                const int sy = std::clamp(y + k, 0, h - 1);
                const float sampleZ = tmp[static_cast<size_t>(sy) * w + x];
                const double dz = static_cast<double>(sampleZ - centerZ);
                const double wRange = std::exp(-(dz * dz) * invTwoSigmaZSq);
                const double weight = static_cast<double>(ky[static_cast<size_t>(k + ry)]) * wRange;
                num += weight * sampleZ;
                den += weight;
            }
            dst[row + x] = (den > 1e-12) ? static_cast<float>(num / den) : centerZ;
        }
    }
}

} // namespace

HeightfieldMatrix ReliefFilters::smooth(
    const HeightfieldMatrix& input,
    const SmoothReliefParams& params,
    const std::vector<core::Polyline>& selectedVectors,
    const core::StockMaterial& stock
) {
    if (input.empty() || params.radiusMm <= 1e-6 || params.passes <= 0) {
        return input;
    }

    const int w = input.width();
    const int h = input.height();
    const size_t total = input.pixelCount();
    const double dx = std::max(1e-6, input.deltaX());
    const double dy = std::max(1e-6, input.deltaY());

    const double sigmaX = std::max(0.35, params.radiusMm / dx);
    const double sigmaY = std::max(0.35, params.radiusMm / dy);
    int rx = 0, ry = 0;
    const std::vector<float> kx = buildGaussian1D(sigmaX, rx);
    const std::vector<float> ky = buildGaussian1D(sigmaY, ry);
    if (rx <= 0 && ry <= 0) {
        return input;
    }

    std::vector<float> maskAlpha;
    if (params.clipToVectors && !selectedVectors.empty()) {
        maskAlpha = buildMaskAlpha(w, h, dx, dy, selectedVectors, stock, params.featherMm);
        if (maskAlpha.empty()) {
            return input;
        }
    }

    HeightfieldMatrix result(input);
    std::vector<float> scratchA(input.data(), input.data() + total);
    std::vector<float> scratchB(total, 0.0f);

    const int numPasses = std::clamp(params.passes, 1, 20);
    double sigmaZ = 1.0;
    if (params.mode == SmoothMode::PreserveDetails) {
        const float zSpan = std::max(0.5f, input.maxZ() - input.minZ());
        const double pres = std::clamp(params.detailPreservation, 0.0, 1.0);
        sigmaZ = static_cast<double>(zSpan) * (0.04 + 0.30 * (1.0 - pres));
    }

    for (int p = 0; p < numPasses; ++p) {
        if (params.mode == SmoothMode::PreserveDetails) {
            smoothPassBilateral(scratchA.data(), scratchB.data(), result.data(), w, h, kx, rx, ky, ry, sigmaZ);
        } else {
            smoothPassGaussian(scratchA.data(), scratchB.data(), result.data(), w, h, kx, rx, ky, ry);
        }
        if (p + 1 < numPasses) {
            std::copy(result.data(), result.data() + total, scratchA.data());
        }
    }

    if (!maskAlpha.empty()) {
        const float* origPtr = input.data();
        float* outPtr = result.data();
        const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
            const size_t idx = static_cast<size_t>(i);
            const float a = maskAlpha[idx];
            if (a <= 0.0f) {
                outPtr[idx] = origPtr[idx];
            } else if (a < 1.0f) {
                outPtr[idx] = origPtr[idx] * (1.0f - a) + outPtr[idx] * a;
            }
        }
    }

    return result;
}

namespace {

void blendWithMaskAlpha(
    const HeightfieldMatrix& input,
    HeightfieldMatrix& result,
    const std::vector<float>& maskAlpha
) {
    if (maskAlpha.empty()) return;
    const std::ptrdiff_t total = static_cast<std::ptrdiff_t>(input.pixelCount());
    const float* origPtr = input.data();
    float* outPtr = result.data();
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < total; ++i) {
        const size_t idx = static_cast<size_t>(i);
        const float a = maskAlpha[idx];
        if (a <= 0.0f) {
            outPtr[idx] = origPtr[idx];
        } else if (a < 1.0f) {
            outPtr[idx] = origPtr[idx] * (1.0f - a) + outPtr[idx] * a;
        }
    }
}

} // namespace

HeightfieldMatrix ReliefFilters::offset(
    const HeightfieldMatrix& input,
    const OffsetReliefParams& params,
    const std::vector<core::Polyline>& selectedVectors,
    const core::StockMaterial& stock
) {
    if (input.empty() || std::abs(params.offsetMm) <= 1e-6) {
        return input;
    }

    const int w = input.width();
    const int h = input.height();
    const size_t total = input.pixelCount();
    const double dx = std::max(1e-6, input.deltaX());
    const double dy = std::max(1e-6, input.deltaY());

    std::vector<float> maskAlpha;
    if (params.clipToVectors && !selectedVectors.empty()) {
        maskAlpha = buildMaskAlpha(w, h, dx, dy, selectedVectors, stock, params.featherMm);
        if (maskAlpha.empty()) {
            return input;
        }
    }

    HeightfieldMatrix result(input);
    const float* src = input.data();
    float* dst = result.data();

    if (params.verticalShiftOnly) {
        const float dz = static_cast<float>(params.offsetMm);
        const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
            const size_t idx = static_cast<size_t>(i);
            dst[idx] = src[idx] + dz;
        }
        blendWithMaskAlpha(input, result, maskAlpha);
        return result;
    }

    const double R = std::abs(params.offsetMm);
    const bool dilate = (params.offsetMm > 0.0);
    const bool nonNegativeInput = (input.minZ() >= -1e-4f);

    const int rawRx = static_cast<int>(std::ceil(R / dx));
    const int rawRy = static_cast<int>(std::ceil(R / dy));
    const int kStep = std::max(1, static_cast<int>(std::ceil(static_cast<double>(std::max(rawRx, rawRy)) / 24.0)));

    struct DiskTap {
        int kx;
        int ky;
        float dz;
    };
    std::vector<DiskTap> taps;
    const double rSq = R * R;
    for (int ky = -rawRy; ky <= rawRy; ky += kStep) {
        const double yMm = static_cast<double>(ky) * dy;
        for (int kx = -rawRx; kx <= rawRx; kx += kStep) {
            const double xMm = static_cast<double>(kx) * dx;
            const double dSq = xMm * xMm + yMm * yMm;
            if (dSq <= rSq + 1e-6) {
                const float dz = static_cast<float>(std::sqrt(std::max(0.0, rSq - dSq)));
                taps.push_back({kx, ky, dz});
            }
        }
    }
    if (taps.empty()) {
        taps.push_back({0, 0, static_cast<float>(R)});
    }

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        const size_t row = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            const size_t idx = row + static_cast<size_t>(x);
            if (!maskAlpha.empty() && maskAlpha[idx] <= 0.0f) {
                continue;
            }
            const float centerZ = src[idx];
            if (!dilate) {
                if (nonNegativeInput && centerZ <= 1e-4f) {
                    dst[idx] = 0.0f;
                    continue;
                }
                float best = centerZ - static_cast<float>(R);
                for (const auto& t : taps) {
                    const int sx = std::clamp(x + t.kx, 0, w - 1);
                    const int sy = std::clamp(y + t.ky, 0, h - 1);
                    const float sv = src[static_cast<size_t>(sy) * w + static_cast<size_t>(sx)];
                    best = std::min(best, sv - t.dz);
                }
                dst[idx] = nonNegativeInput ? std::max(0.0f, best) : best;
            } else {
                bool foundActive = false;
                float best = centerZ;
                for (const auto& t : taps) {
                    const int sx = std::clamp(x + t.kx, 0, w - 1);
                    const int sy = std::clamp(y + t.ky, 0, h - 1);
                    const float sv = src[static_cast<size_t>(sy) * w + static_cast<size_t>(sx)];
                    if (nonNegativeInput && sv <= 1e-4f) {
                        continue;
                    }
                    const float cand = sv + t.dz;
                    if (!foundActive || cand > best) {
                        foundActive = true;
                        best = cand;
                    }
                }
                dst[idx] = foundActive ? best : (nonNegativeInput ? 0.0f : (centerZ + static_cast<float>(R)));
            }
        }
    }

    blendWithMaskAlpha(input, result, maskAlpha);
    return result;
}

HeightfieldMatrix ReliefFilters::emboss(
    const HeightfieldMatrix& input,
    const EmbossReliefParams& params,
    const std::vector<core::Polyline>& selectedVectors,
    const core::StockMaterial& stock
) {
    if (input.empty() || input.isZero()) {
        return input;
    }

    const int w = input.width();
    const int h = input.height();
    const size_t total = input.pixelCount();
    const double dx = std::max(1e-6, input.deltaX());
    const double dy = std::max(1e-6, input.deltaY());

    std::vector<float> maskAlpha;
    if (params.clipToVectors && !selectedVectors.empty()) {
        maskAlpha = buildMaskAlpha(w, h, dx, dy, selectedVectors, stock, params.featherMm);
        if (maskAlpha.empty()) {
            return input;
        }
    }

    double minVal = 0.0;
    double maxVal = 0.0;
    bool hasActive = false;
    const float* src = input.data();
    const bool nonNegativeInput = (input.minZ() >= -1e-4f);

    for (size_t i = 0; i < total; ++i) {
        if (!maskAlpha.empty() && maskAlpha[i] <= 0.0f) continue;
        const double v = static_cast<double>(src[i]);
        if (nonNegativeInput && v <= 1e-4) continue;
        if (!hasActive) {
            minVal = v;
            maxVal = v;
            hasActive = true;
        } else {
            minVal = std::min(minVal, v);
            maxVal = std::max(maxVal, v);
        }
    }
    if (!hasActive) {
        return input;
    }

    const double baseMin = nonNegativeInput ? 0.0 : minVal;
    const double span = std::max(1e-4, maxVal - baseMin);
    const double targetH = std::max(0.05, params.targetMaxHeightMm);
    const double pres = std::clamp(params.detailPreservation, 0.0, 1.0);

    const double physMin = std::min(input.physicalWidth(), input.physicalHeight());
    const double macroRadiusMm = std::clamp(physMin * 0.055, 2.5, 9.0);
    const double midRadiusMm = std::clamp(physMin * 0.014, 0.8, 2.4);
    int rxMacro = 0, ryMacro = 0;
    const std::vector<float> kxMacro = buildGaussian1D(std::max(0.5, macroRadiusMm / dx), rxMacro);
    const std::vector<float> kyMacro = buildGaussian1D(std::max(0.5, macroRadiusMm / dy), ryMacro);

    int rxMid = 0, ryMid = 0;
    const std::vector<float> kxMid = buildGaussian1D(std::max(0.4, midRadiusMm / dx), rxMid);
    const std::vector<float> kyMid = buildGaussian1D(std::max(0.4, midRadiusMm / dy), ryMid);

    std::vector<float> scratchTmp(total, 0.0f);
    std::vector<float> macroBase(total, 0.0f);
    std::vector<float> midBase(total, 0.0f);
    smoothPassGaussian(src, scratchTmp.data(), macroBase.data(), w, h, kxMacro, rxMacro, kyMacro, ryMacro);
    smoothPassGaussian(src, scratchTmp.data(), midBase.data(), w, h, kxMid, rxMid, kyMid, ryMid);

    HeightfieldMatrix result(input);
    float* dst = result.data();
    const double macroCeiling = targetH * (0.72 - 0.22 * pres);
    const double midScale = (targetH / span) * (0.75 + 1.45 * pres);
    const double fineScale = (targetH / span) * (1.25 + 3.25 * pres);
    const double logDenom = std::log1p(4.0);

    const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
        const size_t idx = static_cast<size_t>(i);
        if (!maskAlpha.empty() && maskAlpha[idx] <= 0.0f) {
            continue;
        }
        const double orig = static_cast<double>(src[idx]);
        if (nonNegativeInput && std::abs(orig) <= 1e-4) {
            dst[idx] = 0.0f;
            continue;
        }
        const double bMacro = static_cast<double>(macroBase[idx]);
        const double bMid = static_cast<double>(midBase[idx]);
        const double normBase = std::clamp((bMacro - baseMin) / span, 0.0, 1.0);
        const double compBase = macroCeiling * (std::log1p(4.0 * normBase) / logDenom);
        const double midDetail = bMid - bMacro;
        const double fineDetail = orig - bMid;
        const double val = std::clamp(
            compBase + midDetail * midScale + fineDetail * fineScale,
            0.0,
            targetH);
        dst[idx] = static_cast<float>(val);
    }

    blendWithMaskAlpha(input, result, maskAlpha);
    return result;
}

HeightfieldMatrix ReliefFilters::scale(
    const HeightfieldMatrix& input,
    const ScaleReliefParams& params,
    const std::vector<core::Polyline>& selectedVectors,
    const core::StockMaterial& stock
) {
    if (input.empty() || input.isZero()) {
        return input;
    }

    const int w = input.width();
    const int h = input.height();
    const size_t total = input.pixelCount();
    const double dx = std::max(1e-6, input.deltaX());
    const double dy = std::max(1e-6, input.deltaY());

    std::vector<float> maskAlpha;
    if (params.clipToVectors && !selectedVectors.empty()) {
        maskAlpha = buildMaskAlpha(w, h, dx, dy, selectedVectors, stock, params.featherMm);
        if (maskAlpha.empty()) {
            return input;
        }
    }

    const float* src = input.data();
    double effectiveFactor = 1.0;
    if (params.mode == ScaleReliefMode::TargetHeight) {
        double peakAbs = 0.0;
        for (size_t i = 0; i < total; ++i) {
            if (!maskAlpha.empty() && maskAlpha[i] <= 0.0f) continue;
            peakAbs = std::max(peakAbs, std::abs(static_cast<double>(src[i])));
        }
        if (peakAbs <= 1e-6) {
            return input;
        }
        const double desired = std::max(0.001, params.targetHeightMm);
        effectiveFactor = std::clamp(desired / peakAbs, 0.001, 100.0);
    } else {
        effectiveFactor = std::clamp(params.scaleFactor, 0.001, 100.0);
    }

    if (std::abs(effectiveFactor - 1.0) <= 1e-6) {
        return input;
    }

    HeightfieldMatrix result(input);
    float* dst = result.data();
    const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
        const size_t idx = static_cast<size_t>(i);
        if (!maskAlpha.empty() && maskAlpha[idx] <= 0.0f) {
            continue;
        }
        dst[idx] = static_cast<float>(static_cast<double>(src[idx]) * effectiveFactor);
    }

    blendWithMaskAlpha(input, result, maskAlpha);
    return result;
}

bool ReliefFilters::zeroByVectors(
    HeightfieldMatrix& target,
    ZeroVectorScope scope,
    const std::vector<core::Polyline>& selectedVectors,
    const core::StockMaterial& stock,
    double featherMm
) {
    if (target.empty()) return false;

    const int w = target.width();
    const int h = target.height();
    const double dx = std::max(1e-6, target.deltaX());
    const double dy = std::max(1e-6, target.deltaY());
    const size_t total = target.pixelCount();
    float* data = target.data();

    if (featherMm > 1e-4) {
        const std::vector<float> alpha = buildMaskAlpha(w, h, dx, dy, selectedVectors, stock, featherMm);
        if (alpha.empty()) {
            return false;
        }
        const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
            const size_t idx = static_cast<size_t>(i);
            const float keepFactor = (scope == ZeroVectorScope::Inside)
                ? (1.0f - alpha[idx])
                : alpha[idx];
            data[idx] *= keepFactor;
        }
        return true;
    }

    const core::Point2D originMin = stock.physicalBounds().minPoint;
    std::vector<core::Polyline> closedLocalPolys;
    for (const auto& poly : selectedVectors) {
        if (poly.isClosed() && (poly.pointCount() >= 3 || (poly.pointCount() >= 2 && poly.hasCurves()))) {
            core::Polyline local = flattenClosedPolylineLocal(poly, originMin);
            if (local.pointCount() >= 3) {
                closedLocalPolys.push_back(std::move(local));
            }
        }
    }
    if (closedLocalPolys.empty()) {
        return false;
    }

    RasterMask mask(w, h, 0);
    mask.rasterizePolygons(closedLocalPolys, dx, dy, 255);
    const uint8_t* maskData = mask.data();

    const std::ptrdiff_t totalCount = static_cast<std::ptrdiff_t>(total);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < totalCount; ++i) {
        const size_t idx = static_cast<size_t>(i);
        const bool inside = (maskData[idx] > 0);
        if ((scope == ZeroVectorScope::Inside && inside) ||
            (scope == ZeroVectorScope::Outside && !inside)) {
            data[idx] = 0.0f;
        }
    }
    return true;
}

} // namespace degmill::relief
