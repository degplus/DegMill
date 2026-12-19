// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "core/Types.hpp"
#include "core/Polyline.hpp"
#include <vector>

namespace degmill::relief {

struct ReliefSlice {
    size_t index{0};
    double zBottom{0.0};
    double zTop{0.0};
    double thickness{0.0};
    HeightfieldMatrix sliceMatrix;
    std::vector<core::Polyline> boundaryContours;
};

class ReliefSlicer {
public:
    static std::vector<ReliefSlice> sliceByThickness(
        const HeightfieldMatrix& matrix,
        double sliceThickness,
        bool extractContours = true
    );

    static std::vector<ReliefSlice> sliceByCount(
        const HeightfieldMatrix& matrix,
        size_t sliceCount,
        bool extractContours = true
    );

    // Isoline contour extraction at specific Z elevation (Marching Squares)
    static std::vector<core::Polyline> extractIsolineContours(
        const HeightfieldMatrix& matrix,
        double zElevation
    );
};

} // namespace degmill::relief
