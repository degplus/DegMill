// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SpinTurnEngine.hpp"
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

double evaluateLegacyProfileCurve(const core::Polyline& curve, double dist) {
    if (curve.pointCount() == 0) return 0.0;
    if (curve.pointCount() == 1) return curve.pointAt(0).y;

    const auto pts = tessellatePolylinePoints(curve, 0.03);
    if (pts.empty()) return 0.0;
    if (pts.size() == 1) return pts[0].y;

    const size_t count = pts.size();
    if (dist <= pts.front().x) return pts.front().y;
    if (dist >= pts.back().x) return pts.back().y;

    for (size_t i = 1; i < count; ++i) {
        const auto& p0 = pts[i - 1];
        const auto& p1 = pts[i];
        if (dist >= p0.x && dist <= p1.x) {
            const double span = p1.x - p0.x;
            const double t = (span > 1e-9) ? (dist - p0.x) / span : 0.0;
            return p0.y + t * (p1.y - p0.y);
        }
    }
    return pts.back().y;
}

double wrapDeg360(double deg) noexcept {
    double r = std::fmod(deg, 360.0);
    if (r < 0.0) r += 360.0;
    return r;
}

} // anonymous namespace

bool SpinTurnEngine::isValidConfig(const SpinTurnConfig& config, std::string* outReason) {
    if (config.profileCurve.pointCount() < 2) {
        if (outReason) *outReason = "Select an open profile vector (2+ nodes).";
        return false;
    }
    if (config.profileCurve.isClosed()) {
        if (outReason) *outReason = "Profile vector must be an OPEN vector.";
        return false;
    }
    SampledReliefProfile prof;
    prof.build(config.profileCurve);
    if (!prof.valid) {
        if (outReason) *outReason = "Profile vector has near-zero horizontal span.";
        return false;
    }
    if (config.mode == SpinMode::Spin && std::abs(config.sweepAngleDeg) < 1e-3) {
        if (outReason) *outReason = "Spin sweep angle must be non-zero.";
        return false;
    }
    return true;
}

bool SpinTurnEngine::generateContribution(
    const SpinTurnConfig& config,
    const core::StockMaterial& stock,
    int gridWidth,
    int gridHeight,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    if (!isValidConfig(config)) {
        return false;
    }

    SampledReliefProfile prof;
    prof.build(config.profileCurve);
    if (!prof.valid) {
        return false;
    }

    const int w = std::max(1, gridWidth);
    const int h = std::max(1, gridHeight);
    outContribution = HeightfieldMatrix(w, h, stock.width, stock.height, 0.0f);
    outCoverageMask.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

    const auto stockBounds = stock.physicalBounds();
    const double x0 = stockBounds.minPoint.x;
    const double y0 = stockBounds.minPoint.y;
    const double dx = stock.width / (w > 1 ? (w - 1) : 1);
    const double dy = stock.height / (h > 1 ? (h - 1) : 1);

    if (config.mode == SpinMode::Spin) {
        const core::Point2D center = config.useCustomOrigin
            ? config.axisOrigin
            : (config.reverseAxis ? prof.pts.back() : prof.pts.front());
        const double radius = prof.width;
        if (radius <= 1e-6) return false;

        const double sweepAbs = std::clamp(std::abs(config.sweepAngleDeg), 0.0, 360.0);
        const bool fullCircle = (sweepAbs >= 359.999);
        const double startDeg = (config.sweepAngleDeg >= 0.0)
            ? wrapDeg360(config.startAngleDeg)
            : wrapDeg360(config.startAngleDeg + config.sweepAngleDeg);

        const int gx0 = std::clamp(static_cast<int>(std::floor((center.x - radius - x0) / dx)), 0, w - 1);
        const int gx1 = std::clamp(static_cast<int>(std::ceil((center.x + radius - x0) / dx)), 0, w - 1);
        const int gy0 = std::clamp(static_cast<int>(std::floor((center.y - radius - y0) / dy)), 0, h - 1);
        const int gy1 = std::clamp(static_cast<int>(std::ceil((center.y + radius - y0) / dy)), 0, h - 1);

#if defined(_OPENMP)
#pragma omp parallel for schedule(dynamic, 4)
#endif
        for (int gy = gy0; gy <= gy1; ++gy) {
            const double py = y0 + static_cast<double>(gy) * dy;
            const double dyC = py - center.y;
            const size_t rowOffset = static_cast<size_t>(gy) * static_cast<size_t>(w);
            for (int gx = gx0; gx <= gx1; ++gx) {
                const double px = x0 + static_cast<double>(gx) * dx;
                const double dxC = px - center.x;
                const double r = std::hypot(dxC, dyC);
                if (r > radius + 1e-6) {
                    continue;
                }
                if (!fullCircle) {
                    const double angDeg = wrapDeg360(std::atan2(dyC, dxC) * 180.0 / std::numbers::pi);
                    const double rel = wrapDeg360(angDeg - startDeg);
                    if (rel > sweepAbs + 1e-6) {
                        continue;
                    }
                }
                const double v = std::clamp(r / radius, 0.0, 1.0);
                const double z = prof.evalZ(v, config.flipProfile, config.mirrorProfile) * config.zScale + config.zOffset;
                const size_t idx = rowOffset + static_cast<size_t>(gx);
                outContribution.data()[idx] = static_cast<float>(std::isfinite(z) ? z : 0.0);
                outCoverageMask[idx] = 255;
            }
        }
        return true;
    }

    // Turn mode: symmetric lathe revolution along horizontal baseline [minX, maxX] at y = prof.minY
    double minX = prof.pts.front().x;
    double maxX = prof.pts.front().x;
    for (const auto& pt : prof.pts) {
        minX = std::min(minX, pt.x);
        maxX = std::max(maxX, pt.x);
    }
    const double spanX = maxX - minX;
    if (spanX <= 1e-6) return false;

    const double maxRadius = std::max(0.0, (prof.maxY - prof.minY) * std::abs(config.zScale));
    const double yAxis = config.useCustomOrigin ? config.axisOrigin.y : prof.minY;

    const int gx0 = std::clamp(static_cast<int>(std::floor((minX - x0) / dx)), 0, w - 1);
    const int gx1 = std::clamp(static_cast<int>(std::ceil((maxX - x0) / dx)), 0, w - 1);
    const int gy0 = std::clamp(static_cast<int>(std::floor((yAxis - maxRadius - y0) / dy)), 0, h - 1);
    const int gy1 = std::clamp(static_cast<int>(std::ceil((yAxis + maxRadius - y0) / dy)), 0, h - 1);

#if defined(_OPENMP)
#pragma omp parallel for schedule(dynamic, 4)
#endif
    for (int gy = gy0; gy <= gy1; ++gy) {
        const double py = y0 + static_cast<double>(gy) * dy;
        const double dPerp = std::abs(py - yAxis);
        const size_t rowOffset = static_cast<size_t>(gy) * static_cast<size_t>(w);
        for (int gx = gx0; gx <= gx1; ++gx) {
            const double px = x0 + static_cast<double>(gx) * dx;
            if (px < minX - 1e-6 || px > maxX + 1e-6) {
                continue;
            }
            double u = std::clamp((px - minX) / spanX, 0.0, 1.0);
            if (config.reverseAxis) {
                u = 1.0 - u;
            }
            const double r = std::max(0.0, prof.evalZ(u, config.flipProfile, config.mirrorProfile) * config.zScale);
            if (dPerp <= r + 1e-6) {
                const double z = std::sqrt(std::max(0.0, r * r - dPerp * dPerp)) + config.zOffset;
                const size_t idx = rowOffset + static_cast<size_t>(gx);
                outContribution.data()[idx] = static_cast<float>(std::isfinite(z) ? z : 0.0);
                outCoverageMask[idx] = 255;
            }
        }
    }

    return true;
}

bool SpinTurnEngine::applyToMatrix(
    HeightfieldMatrix& target,
    const SpinTurnConfig& config,
    const core::StockMaterial& stock,
    float refZ
) {
    if (target.empty()) return false;
    HeightfieldMatrix contribution;
    std::vector<uint8_t> coverageMask;
    if (!generateContribution(config, stock, target.width(), target.height(), contribution, coverageMask)) {
        return false;
    }

    ReliefCompositor::blendLayer(
        target.data(),
        contribution.data(),
        coverageMask.data(),
        target.width(),
        target.height(),
        config.blendMode,
        1.0f,
        false,
        refZ,
        0);
    return true;
}

HeightfieldMatrix SpinTurnEngine::spin(
    const SpinTurnConfig& config,
    int gridWidth,
    int gridHeight,
    double physicalWidth,
    double physicalHeight
) {
    int w = std::max(1, gridWidth);
    int h = std::max(1, gridHeight);
    HeightfieldMatrix result(w, h, physicalWidth, physicalHeight, 0.0f);

    double dx = result.deltaX();
    double dy = result.deltaY();

    core::Point2D p0 = config.axisOrigin;
    core::Point2D u = config.axisDirection;
    double uLen = std::hypot(u.x, u.y);
    if (uLen > 1e-12) {
        u.x /= uLen;
        u.y /= uLen;
    } else {
        u = core::Point2D(1.0, 0.0);
    }

#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        double py = (static_cast<double>(y) + 0.5) * dy;
        size_t rowOffset = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            double px = (static_cast<double>(x) + 0.5) * dx;
            double zVal = 0.0;

            if (config.axisOrientation == SpinAxisOrientation::VerticalZ) {
                double dist = std::hypot(px - p0.x, py - p0.y);
                zVal = evaluateLegacyProfileCurve(config.profileCurve, dist);
            } else if (config.axisOrientation == SpinAxisOrientation::HorizontalX) {
                double dPerp = std::abs(py - p0.y);
                double r = evaluateLegacyProfileCurve(config.profileCurve, px - p0.x);
                r = std::max(0.0, r);
                if (dPerp <= r) {
                    zVal = std::sqrt(std::max(0.0, r * r - dPerp * dPerp));
                }
            } else if (config.axisOrientation == SpinAxisOrientation::VerticalY) {
                double dPerp = std::abs(px - p0.x);
                double r = evaluateLegacyProfileCurve(config.profileCurve, py - p0.y);
                r = std::max(0.0, r);
                if (dPerp <= r) {
                    zVal = std::sqrt(std::max(0.0, r * r - dPerp * dPerp));
                }
            } else {
                double vx = px - p0.x;
                double vy = py - p0.y;
                double t = vx * u.x + vy * u.y;
                double projX = p0.x + t * u.x;
                double projY = p0.y + t * u.y;
                double dPerp = std::hypot(px - projX, py - projY);
                double r = evaluateLegacyProfileCurve(config.profileCurve, t);
                r = std::max(0.0, r);
                if (dPerp <= r) {
                    zVal = std::sqrt(std::max(0.0, r * r - dPerp * dPerp));
                }
            }

            result.data()[rowOffset + x] = static_cast<float>(std::isfinite(zVal) ? zVal : 0.0);
        }
    }

    return result;
}

HeightfieldMatrix SpinTurnEngine::turnSpindle(
    const std::vector<double>& profileRadii,
    int gridWidth,
    int gridHeight,
    double physicalWidth,
    double physicalHeight
) {
    int w = std::max(1, gridWidth);
    int h = std::max(1, gridHeight);
    HeightfieldMatrix result(w, h, physicalWidth, physicalHeight, 0.0f);

    if (profileRadii.empty()) return result;

    double cy = static_cast<double>(h) / 2.0;
    size_t nProf = profileRadii.size();

#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < h; ++y) {
        double dyPx = std::abs(static_cast<double>(y) - cy);
        size_t rowOffset = static_cast<size_t>(y) * w;
        for (int x = 0; x < w; ++x) {
            size_t profIdx = std::min(nProf - 1, static_cast<size_t>((static_cast<double>(x) / w) * nProf));
            double r = std::max(0.0, profileRadii[profIdx]);

            double zVal = 0.0;
            if (dyPx <= r) {
                zVal = std::sqrt(std::max(0.0, r * r - dyPx * dyPx));
            }
            result.data()[rowOffset + x] = static_cast<float>(zVal);
        }
    }

    return result;
}

void SpinTurnEngine::applyToMatrix(HeightfieldMatrix& target, const SpinTurnConfig& config) {
    core::StockMaterial stock;
    stock.width = target.physicalWidth();
    stock.height = target.physicalHeight();
    stock.origin = core::OriginPosition::BottomLeft;
    applyToMatrix(target, config, stock, 10.0f);
}

} // namespace degmill::relief
