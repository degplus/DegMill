// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "core/Polyline.hpp"
#include "core/Types.hpp"
#include <cstdint>
#include <span>
#include <vector>

namespace degmill::relief {

enum class ShapeProfileType {
    Dome,       // Spherical curvature
    Pyramid,    // Linear incline / bevel
    Cone,       // Conical radial taper
    Flat        // Constant / plane extrusion
};

enum class HeightLimitMode {
    NoLimit,        // Unconstrained apex
    LimitToHeight,  // Flat plateau clipping (min(Z, limit))
    ScaleToHeight   // Proportional vertical scaling
};

struct ShapeParameters {
    ShapeProfileType profileType{ShapeProfileType::Dome};
    double angleDeg{45.0};              // Profile angle (0 to 90 for Dome, 0 to 89 for Pyramid)
    double startHeight{0.0};            // Base pedestal elevation (mm)
    HeightLimitMode limitMode{HeightLimitMode::NoLimit};
    double limitHeight{10.0};           // Z limit in mm (used if LimitToHeight or ScaleToHeight)
    double draftAngleDeg{0.0};          // Sidewall draft taper (0 to 45 deg)
    double coneMaxHeight{10.0};         // Max apex height for cone mode
    core::Point2D coneCenter{0.0, 0.0}; // Optional custom cone apex
    bool autoConeCenter{true};          // Compute apex as polygon centroid
    double customRadius{0.0};           // Optional explicit radius override
};

struct ShapeDistanceField {
    int gridWidth{0};
    int gridHeight{0};
    double dx{0.0};
    double dy{0.0};
    core::Point2D originMin{0.0, 0.0};
    int minGx{0};
    int maxGx{-1};
    int minGy{0};
    int maxGy{-1};
    std::vector<float> bboxDist; // Size (maxGx-minGx+1)*(maxGy-minGy+1); negative sentinel = outside
    double scannedMaxDist{0.0};
    core::Point2D centroid{0.0, 0.0};
    size_t insideCount{0};
    bool valid{false};
};

class ShapeEditor {
public:
    ShapeEditor() = default;

    // Precomputes exact sub-pixel inside mask and distance-to-boundary field for selected contours
    [[nodiscard]] static ShapeDistanceField precomputeDistanceField(
        std::span<const core::Polyline> boundaries,
        const core::StockMaterial& stock,
        int gridWidth,
        int gridHeight
    );

    // Evaluates parametric relief profile from a precomputed ShapeDistanceField
    [[nodiscard]] static bool evaluateFromDistanceField(
        const ShapeDistanceField& field,
        const ShapeParameters& params,
        HeightfieldMatrix& outContribution,
        std::vector<uint8_t>& outCoverageMask
    );

    // Blends a ShapeDistanceField evaluation directly into target matrix
    static bool applyDistanceFieldToMatrix(
        HeightfieldMatrix& target,
        const ShapeDistanceField& field,
        const ShapeParameters& params,
        BlendMode blendMode = BlendMode::Add,
        float refZ = 10.0f
    );

    // Generates a 3D relief heightfield from a closed 2D polygon (local coordinates wrapper)
    [[nodiscard]] static HeightfieldMatrix generateShape(
        const core::Polyline& boundary,
        const ShapeParameters& params,
        int gridWidth,
        int gridHeight,
        double physicalWidth = 100.0,
        double physicalHeight = 100.0
    );

    // Generates a masked 3D relief contribution from closed world-space vectors aligned to stock
    [[nodiscard]] static bool generateShapeContribution(
        std::span<const core::Polyline> boundaries,
        const core::StockMaterial& stock,
        const ShapeParameters& params,
        int gridWidth,
        int gridHeight,
        HeightfieldMatrix& outContribution,
        std::vector<uint8_t>& outCoverageMask
    );

    // Rasterizes multi-vector world-aligned shape into target matrix with masked combine mode
    static bool applyToMatrix(
        HeightfieldMatrix& target,
        std::span<const core::Polyline> boundaries,
        const core::StockMaterial& stock,
        const ShapeParameters& params,
        BlendMode blendMode = BlendMode::Add,
        float refZ = 10.0f
    );

    // Rasterizes distance field into existing matrix buffer with specified combine mode
    static void applyToMatrix(
        HeightfieldMatrix& target,
        const core::Polyline& boundary,
        const ShapeParameters& params,
        BlendMode blendMode = BlendMode::Add
    );

    // Point to polygon exact distance and inside test
    static double pointToPolygonDistance(const core::Point2D& pt, const core::Polyline& poly, bool& isInside);

    // Multi-polygon even-odd inside test and minimum edge distance
    static double pointToPolygonsDistance(
        const core::Point2D& pt,
        std::span<const core::Polyline> polys,
        bool& isInside
    );
};

} // namespace degmill::relief
