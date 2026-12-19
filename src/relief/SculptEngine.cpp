// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SculptEngine.hpp"
#include "ReliefCurveUtils.hpp"
#include "ShapeEditor.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

SculptSession::SculptSession(HeightfieldMatrix& targetMatrix)
    : m_target(targetMatrix),
      m_baseline(targetMatrix),
      m_scratch(targetMatrix) {}

void SculptSession::resetBaseline() {
    m_baseline = m_target;
}

void SculptSession::setBaseline(const HeightfieldMatrix& baseline) {
    m_baseline = baseline;
}

double SculptSession::computeFalloff(FalloffType type, double u) noexcept {
    double cu = std::clamp(u, 0.0, 1.0);
    switch (type) {
        case FalloffType::Linear:
            return 1.0 - cu;
        case FalloffType::CosineBell:
            return 0.5 * (1.0 + std::cos(cu * std::numbers::pi));
        case FalloffType::Spherical:
            return std::sqrt(std::max(0.0, 1.0 - cu * cu));
        case FalloffType::Flat:
            return 1.0;
        case FalloffType::Gaussian:
            return std::exp(-4.5 * cu * cu);
        case FalloffType::Hermite:
            return (1.0 - cu) * (1.0 - cu) * (1.0 + 2.0 * cu);
    }
    return 1.0 - cu;
}

RasterMask SculptSession::buildClipMask(
    int width,
    int height,
    double physicalWidth,
    double physicalHeight,
    const core::StockMaterial& stock,
    std::span<const core::Polyline> clipVectors
) {
    if (width <= 0 || height <= 0 || clipVectors.empty()) {
        return {};
    }

    const core::Point2D originMin = stock.physicalBounds().minPoint;
    std::vector<core::Polyline> localPolys;
    localPolys.reserve(clipVectors.size());

    for (const auto& poly : clipVectors) {
        if (!poly.isClosed() || poly.pointCount() < 3) continue;
        const auto pts = tessellatePolylinePoints(poly, 0.02);
        if (pts.size() < 3) continue;

        core::Polyline local(true);
        for (const auto& pt : pts) {
            local.addPoint(pt - originMin);
        }
        if (local.pointCount() >= 3) {
            localPolys.push_back(std::move(local));
        }
    }

    if (localPolys.empty()) {
        return {};
    }

    const double dx = physicalWidth / static_cast<double>(width);
    const double dy = physicalHeight / static_cast<double>(height);
    RasterMask mask(width, height, 0);
    mask.rasterizePolygons(localPolys, dx, dy, 255);
    return mask;
}

bool SculptSession::applyStampLocal(
    const core::Point2D& localCenterPt,
    const SculptBrush& brush,
    const core::Point2D& displacementVector,
    const RasterMask* clipMask,
    const core::Polyline* legacySingleClip,
    SculptDirtyRect* outDirty
) {
    if (m_target.empty() || brush.radius <= 1e-6 || brush.strength <= 1e-6) {
        return false;
    }

    const int w = m_target.width();
    const int h = m_target.height();
    const double dx = m_target.deltaX();
    const double dy = m_target.deltaY();
    const double r = brush.radius;

    const int xMin = std::clamp(static_cast<int>(std::floor((localCenterPt.x - r) / dx)), 0, w - 1);
    const int xMax = std::clamp(static_cast<int>(std::ceil((localCenterPt.x + r) / dx)), 0, w - 1);
    const int yMin = std::clamp(static_cast<int>(std::floor((localCenterPt.y - r) / dy)), 0, h - 1);
    const int yMax = std::clamp(static_cast<int>(std::ceil((localCenterPt.y + r) / dy)), 0, h - 1);

    if (xMin > xMax || yMin > yMax) return false;

    const int kX = (brush.type == BrushType::Smooth)
        ? std::max(1, static_cast<int>(std::round(brush.filterRadius / dx)))
        : 0;
    const int kY = (brush.type == BrushType::Smooth)
        ? std::max(1, static_cast<int>(std::round(brush.filterRadius / dy)))
        : 0;
    const int stepX = (brush.type == BrushType::Smooth) ? std::max(1, kX / 5) : 1;
    const int stepY = (brush.type == BrushType::Smooth) ? std::max(1, kY / 5) : 1;

    int padX = kX;
    int padY = kY;
    if (brush.type == BrushType::Smudge) {
        padX = static_cast<int>(std::ceil(std::abs(displacementVector.x) / std::max(1e-6, dx))) + 2;
        padY = static_cast<int>(std::ceil(std::abs(displacementVector.y) / std::max(1e-6, dy))) + 2;
    }

    const int copyXMin = std::clamp(xMin - padX, 0, w - 1);
    const int copyXMax = std::clamp(xMax + padX, 0, w - 1);
    const int copyYMin = std::clamp(yMin - padY, 0, h - 1);
    const int copyYMax = std::clamp(yMax + padY, 0, h - 1);

    if (m_scratch.width() != w || m_scratch.height() != h) {
        m_scratch.resize(w, h, 0.0f);
    }

    for (int y = copyYMin; y <= copyYMax; ++y) {
        const size_t rowOffset = static_cast<size_t>(y) * w;
        std::copy_n(m_target.data() + rowOffset + copyXMin, copyXMax - copyXMin + 1,
                    m_scratch.data() + rowOffset + copyXMin);
    }

    const double maxRate = (brush.maxRate > 1e-6) ? brush.maxRate : 2.0;
    const bool hasRasterClip = (clipMask != nullptr && clipMask->width() == w && clipMask->height() == h);
    const bool hasLegacyClip = (!hasRasterClip && legacySingleClip != nullptr && legacySingleClip->pointCount() >= 3);
    const bool hasBaseline = (m_baseline.width() == w && m_baseline.height() == h);

    int dMinX = w;
    int dMinY = h;
    int dMaxX = -1;
    int dMaxY = -1;

#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        int localMinX = w;
        int localMinY = h;
        int localMaxX = -1;
        int localMaxY = -1;
#if defined(_OPENMP)
        #pragma omp for schedule(static) nowait
#endif
        for (int y = yMin; y <= yMax; ++y) {
            const double py = (static_cast<double>(y) + 0.5) * dy;
            const size_t rowOffset = static_cast<size_t>(y) * w;
            for (int x = xMin; x <= xMax; ++x) {
                const double px = (static_cast<double>(x) + 0.5) * dx;
                const double dist = std::hypot(px - localCenterPt.x, py - localCenterPt.y);
                if (dist > r) continue;

                if (hasRasterClip && !clipMask->isInside(x, y)) {
                    continue;
                }
                if (hasLegacyClip) {
                    bool inside = false;
                    ShapeEditor::pointToPolygonDistance(core::Point2D(px, py), *legacySingleClip, inside);
                    if (!inside) continue;
                }

                const double u = dist / r;
                const double factor = computeFalloff(brush.falloff, u);
                const double weight = std::clamp(factor * brush.strength, 0.0, 1.0);
                if (weight <= 1e-6) continue;

                const size_t idx = rowOffset + x;
                const float currZ = m_scratch.data()[idx];
                float newZ = currZ;

                switch (brush.type) {
                    case BrushType::Deposit:
                        newZ = currZ + static_cast<float>(weight * maxRate);
                        break;
                    case BrushType::Carve:
                        newZ = currZ - static_cast<float>(weight * maxRate);
                        if (!brush.allowNegativeZ) {
                            newZ = std::max(0.0f, newZ);
                        }
                        break;
                    case BrushType::Smooth: {
                        double sumZ = 0.0;
                        double totalWeight = 0.0;
                        const double sigmaSq = std::max(1.0, (kX * 0.5) * (kX * 0.5));
                        const double invTwoSigmaSq = 1.0 / (2.0 * sigmaSq);

                        for (int ky = -kY; ky <= kY; ky += stepY) {
                            const int ny = std::clamp(y + ky, 0, h - 1);
                            const size_t nRowOffset = static_cast<size_t>(ny) * w;
                            for (int kx = -kX; kx <= kX; kx += stepX) {
                                const int nx = std::clamp(x + kx, 0, w - 1);
                                const double gWeight = std::exp(-static_cast<double>(kx * kx + ky * ky) * invTwoSigmaSq);
                                sumZ += static_cast<double>(m_scratch.data()[nRowOffset + nx]) * gWeight;
                                totalWeight += gWeight;
                            }
                        }

                        const float avgZ = (totalWeight > 1e-9) ? static_cast<float>(sumZ / totalWeight) : currZ;
                        newZ = currZ * static_cast<float>(1.0 - weight) + avgZ * static_cast<float>(weight);
                        break;
                    }
                    case BrushType::Smudge: {
                        const double srcX = px - displacementVector.x * weight;
                        const double srcY = py - displacementVector.y * weight;
                        const float sampleZ = m_scratch.getPhysical(srcX, srcY);
                        newZ = currZ * static_cast<float>(1.0 - weight) + sampleZ * static_cast<float>(weight);
                        break;
                    }
                    case BrushType::Erase: {
                        const float baseZ = hasBaseline ? m_baseline.data()[idx] : currZ;
                        newZ = currZ * static_cast<float>(1.0 - weight) + baseZ * static_cast<float>(weight);
                        break;
                    }
                }

                if (brush.heightMode == SculptHeightMode::RaiseOnly) {
                    newZ = std::max(currZ, newZ);
                } else if (brush.heightMode == SculptHeightMode::LowerOnly) {
                    newZ = std::min(currZ, newZ);
                    if (!brush.allowNegativeZ) {
                        newZ = std::max(0.0f, newZ);
                    }
                }

                if (std::isfinite(newZ) && std::abs(newZ - currZ) > 1e-6f) {
                    m_target.data()[idx] = newZ;
                    localMinX = std::min(localMinX, x);
                    localMinY = std::min(localMinY, y);
                    localMaxX = std::max(localMaxX, x);
                    localMaxY = std::max(localMaxY, y);
                }
            }
        }
#if defined(_OPENMP)
        #pragma omp critical
#endif
        {
            dMinX = std::min(dMinX, localMinX);
            dMinY = std::min(dMinY, localMinY);
            dMaxX = std::max(dMaxX, localMaxX);
            dMaxY = std::max(dMaxY, localMaxY);
        }
#if defined(_OPENMP)
    }
#endif

    if (dMaxX >= dMinX && dMaxY >= dMinY) {
        if (outDirty != nullptr) {
            outDirty->expandTo(dMinX, dMinY, dMaxX, dMaxY);
        }
        return true;
    }
    return false;
}

bool SculptSession::applyStamp(
    const core::Point2D& worldPt,
    const core::StockMaterial& stock,
    const SculptBrush& brush,
    const core::Point2D& displacementVector,
    std::span<const core::Polyline> clipVectors,
    SculptDirtyRect* outDirty,
    const RasterMask* precomputedMask
) {
    const core::Point2D localPt = stock.worldToModel(worldPt);
    if (precomputedMask != nullptr && !precomputedMask->empty()) {
        return applyStampLocal(localPt, brush, displacementVector, precomputedMask, nullptr, outDirty);
    }
    if (!clipVectors.empty()) {
        const RasterMask mask = buildClipMask(
            m_target.width(), m_target.height(),
            m_target.physicalWidth(), m_target.physicalHeight(),
            stock, clipVectors);
        if (mask.empty()) {
            return false;
        }
        return applyStampLocal(localPt, brush, displacementVector, &mask, nullptr, outDirty);
    }
    return applyStampLocal(localPt, brush, displacementVector, nullptr, nullptr, outDirty);
}

bool SculptSession::applyStroke(
    const core::Point2D& startWorldPt,
    const core::Point2D& endWorldPt,
    const core::StockMaterial& stock,
    const SculptBrush& brush,
    std::span<const core::Polyline> clipVectors,
    SculptDirtyRect* outDirty,
    const RasterMask* precomputedMask
) {
    if (m_target.empty() || brush.radius <= 1e-6 || brush.strength <= 1e-6) {
        return false;
    }

    RasterMask ownedMask;
    const RasterMask* activeMask = precomputedMask;
    if ((activeMask == nullptr || activeMask->empty()) && !clipVectors.empty()) {
        ownedMask = buildClipMask(
            m_target.width(), m_target.height(),
            m_target.physicalWidth(), m_target.physicalHeight(),
            stock, clipVectors);
        if (ownedMask.empty()) {
            return false;
        }
        activeMask = &ownedMask;
    }

    const core::Point2D startLocal = stock.worldToModel(startWorldPt);
    const core::Point2D endLocal = stock.worldToModel(endWorldPt);
    const double len = std::hypot(endLocal.x - startLocal.x, endLocal.y - startLocal.y);
    const double stepSize = std::max(m_target.deltaX() * 0.5, brush.radius * brush.strokeSpacing);
    const int steps = std::max(1, static_cast<int>(std::ceil(len / stepSize)));

    const core::Point2D disp(
        (endLocal.x - startLocal.x) / static_cast<double>(steps),
        (endLocal.y - startLocal.y) / static_cast<double>(steps)
    );

    bool anyModified = false;
    for (int i = 0; i <= steps; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(steps);
        const core::Point2D pt(
            startLocal.x + t * (endLocal.x - startLocal.x),
            startLocal.y + t * (endLocal.y - startLocal.y)
        );
        if (applyStampLocal(pt, brush, disp, activeMask, nullptr, outDirty)) {
            anyModified = true;
        }
    }
    return anyModified;
}

void SculptSession::applyStamp(
    const core::Point2D& centerPt,
    const SculptBrush& brush,
    const core::Point2D& displacementVector,
    const core::Polyline* clipMask
) {
    applyStampLocal(centerPt, brush, displacementVector, nullptr, clipMask, nullptr);
}

void SculptSession::applyStroke(
    const core::Point2D& startPt,
    const core::Point2D& endPt,
    const SculptBrush& brush,
    const core::Polyline* clipMask
) {
    const double len = std::hypot(endPt.x - startPt.x, endPt.y - startPt.y);
    const double stepSize = std::max(m_target.deltaX() * 0.5, brush.radius * brush.strokeSpacing);
    const int steps = std::max(1, static_cast<int>(std::ceil(len / stepSize)));

    const core::Point2D disp(
        (endPt.x - startPt.x) / static_cast<double>(steps),
        (endPt.y - startPt.y) / static_cast<double>(steps)
    );

    for (int i = 0; i <= steps; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(steps);
        const core::Point2D pt(startPt.x + t * (endPt.x - startPt.x), startPt.y + t * (endPt.y - startPt.y));
        applyStampLocal(pt, brush, disp, nullptr, clipMask, nullptr);
    }
}

} // namespace degmill::relief
