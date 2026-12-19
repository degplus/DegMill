// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "ReliefLayer.hpp"
#include <vector>
#include <span>
#include <memory>

namespace degmill::relief {

class ReliefCompositor {
public:
    // Core Multi-Core Parallel Compositing API
    static HeightfieldMatrix composite(
        std::span<const std::shared_ptr<ReliefLayer>> layers,
        int width,
        int height,
        double physicalW = 100.0,
        double physicalH = 100.0,
        float refZ = 10.0f,
        const HeightfieldMatrix* baseMatrix = nullptr,
        int numThreads = 0 // 0 = automatic OpenMP max threads
    );

    // Partial Tiled Region Compositing
    static void compositeRegion(
        std::span<const std::shared_ptr<ReliefLayer>> layers,
        HeightfieldMatrix& target,
        int startX,
        int startY,
        int regionW,
        int regionH,
        float refZ = 10.0f,
        int numThreads = 0
    );

    // Single Layer Blend Kernel
    static void blendLayer(
        float* baseData,
        const float* layerData,
        const uint8_t* maskData,
        int width,
        int height,
        BlendMode mode,
        float opacity,
        bool invertZ,
        float refZ,
        int numThreads = 0
    );
};

} // namespace degmill::relief
