// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "RasterMask.hpp"
#include "core/Types.hpp"
#include "core/Polyline.hpp"
#include <algorithm>
#include <vector>
#include <memory>
#include <span>
#include <cmath>

namespace degmill::relief {

enum class SculptHeightMode : uint8_t {
    Normal = 0,
    RaiseOnly = 1,
    LowerOnly = 2
};

struct SculptDirtyRect {
    int xMin{0};
    int yMin{0};
    int xMax{-1};
    int yMax{-1};

    [[nodiscard]] bool valid() const noexcept {
        return xMax >= xMin && yMax >= yMin;
    }

    void expandTo(int x0, int y0, int x1, int y1) noexcept {
        if (x1 < x0 || y1 < y0) return;
        if (!valid()) {
            xMin = x0;
            yMin = y0;
            xMax = x1;
            yMax = y1;
        } else {
            xMin = std::min(xMin, x0);
            yMin = std::min(yMin, y0);
            xMax = std::max(xMax, x1);
            yMax = std::max(yMax, y1);
        }
    }

    void expandTo(const SculptDirtyRect& other) noexcept {
        if (other.valid()) {
            expandTo(other.xMin, other.yMin, other.xMax, other.yMax);
        }
    }

    [[nodiscard]] SculptDirtyRect padded(int pad, int width, int height) const noexcept {
        if (!valid() || width <= 0 || height <= 0) return {};
        return {
            std::max(0, xMin - pad),
            std::max(0, yMin - pad),
            std::min(width - 1, xMax + pad),
            std::min(height - 1, yMax + pad)
        };
    }
};

struct SculptBrush {
    BrushType type{BrushType::Deposit};
    FalloffType falloff{FalloffType::Hermite};
    SculptHeightMode heightMode{SculptHeightMode::Normal};
    bool allowNegativeZ{false};
    double radius{10.0};          // Physical radius in mm
    double strength{0.5};        // Rate factor [0.0, 1.0]
    double maxRate{2.0};         // Maximum height change per stamp (mm)
    double strokeSpacing{0.15};  // Stamp interval as fraction of radius
    double filterRadius{3.0};    // Stencil radius for smooth brush (mm)
};

class SculptSession {
public:
    explicit SculptSession(HeightfieldMatrix& targetMatrix);
    ~SculptSession() = default;

    // Reset baseline snapshot to current target state (or replace baseline explicitly)
    void resetBaseline();
    void setBaseline(const HeightfieldMatrix& baseline);

    // Build an origin-aligned even-odd clip mask for closed CAD vectors (supports arcs, Beziers, and islands)
    [[nodiscard]] static RasterMask buildClipMask(
        int width,
        int height,
        double physicalWidth,
        double physicalHeight,
        const core::StockMaterial& stock,
        std::span<const core::Polyline> clipVectors
    );

    // Origin-aligned, multi-vector island-safe stamp & stroke API (world coordinates in mm)
    bool applyStamp(
        const core::Point2D& worldPt,
        const core::StockMaterial& stock,
        const SculptBrush& brush,
        const core::Point2D& displacementVector = {0.0, 0.0},
        std::span<const core::Polyline> clipVectors = {},
        SculptDirtyRect* outDirty = nullptr,
        const RasterMask* precomputedMask = nullptr
    );

    bool applyStroke(
        const core::Point2D& startWorldPt,
        const core::Point2D& endWorldPt,
        const core::StockMaterial& stock,
        const SculptBrush& brush,
        std::span<const core::Polyline> clipVectors = {},
        SculptDirtyRect* outDirty = nullptr,
        const RasterMask* precomputedMask = nullptr
    );

    // Legacy local-coordinate stamp & stroke overloads ([0, physicalW] x [0, physicalH])
    void applyStamp(
        const core::Point2D& centerPt,
        const SculptBrush& brush,
        const core::Point2D& displacementVector = {0.0, 0.0},
        const core::Polyline* clipMask = nullptr
    );

    void applyStroke(
        const core::Point2D& startPt,
        const core::Point2D& endPt,
        const SculptBrush& brush,
        const core::Polyline* clipMask = nullptr
    );

    [[nodiscard]] const HeightfieldMatrix& target() const noexcept { return m_target; }
    [[nodiscard]] const HeightfieldMatrix& baseline() const noexcept { return m_baseline; }

    // Computes falloff factor for normalized distance u in [0, 1]
    [[nodiscard]] static double computeFalloff(FalloffType type, double u) noexcept;

private:
    bool applyStampLocal(
        const core::Point2D& localCenterPt,
        const SculptBrush& brush,
        const core::Point2D& displacementVector,
        const RasterMask* clipMask,
        const core::Polyline* legacySingleClip,
        SculptDirtyRect* outDirty
    );

    HeightfieldMatrix& m_target;
    HeightfieldMatrix m_baseline;
    HeightfieldMatrix m_scratch; // Local scratch buffer for stencil filters
};

} // namespace degmill::relief
