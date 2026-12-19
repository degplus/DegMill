// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "core/Types.hpp"
#include <string>
#include <string_view>
#include <cmath>
#include <vector>
#include <cstdint>
#include <cstddef>

namespace degmill::relief {

using degmill::core::Point2D;
using degmill::core::Point3D;
using degmill::core::BoundingBox2D;

enum class ReliefSide : uint8_t {
    Front = 0,
    Back = 1
};

enum class BlendMode : uint8_t {
    Add = 0,
    Subtract = 1,
    MergeHigh = 2,
    MergeLow = 3,
    Multiply = 4,
    Replace = 5
};

enum class FalloffType : uint8_t {
    Linear = 0,
    CosineBell = 1,
    Spherical = 2,
    Flat = 3,
    Gaussian = 4,
    Hermite = 5
};

enum class BrushType : uint8_t {
    Smooth = 0,
    Deposit = 1,
    Carve = 2,
    Smudge = 3,
    Erase = 4
};

struct HeightfieldStats {
    float minZ{0.0f};
    float maxZ{0.0f};
    float avgZ{0.0f};
    float rmsZ{0.0f};
    size_t validPixels{0};
};

inline std::string blendModeToString(BlendMode mode) {
    switch (mode) {
        case BlendMode::Add: return "Add";
        case BlendMode::Subtract: return "Subtract";
        case BlendMode::MergeHigh: return "MergeHigh";
        case BlendMode::MergeLow: return "MergeLow";
        case BlendMode::Multiply: return "Multiply";
        case BlendMode::Replace: return "Replace";
    }
    return "Add";
}

inline BlendMode stringToBlendMode(std::string_view str) {
    if (str == "Subtract" || str == "subtract") return BlendMode::Subtract;
    if (str == "MergeHigh" || str == "mergehigh" || str == "merge_high" || str == "Merge_High") return BlendMode::MergeHigh;
    if (str == "MergeLow" || str == "mergelow" || str == "merge_low" || str == "Merge_Low") return BlendMode::MergeLow;
    if (str == "Multiply" || str == "multiply") return BlendMode::Multiply;
    if (str == "Replace" || str == "replace") return BlendMode::Replace;
    return BlendMode::Add;
}

inline std::string reliefSideToString(ReliefSide side) {
    return (side == ReliefSide::Back) ? "Back" : "Front";
}

inline ReliefSide stringToReliefSide(std::string_view str) {
    if (str == "Back" || str == "back") return ReliefSide::Back;
    return ReliefSide::Front;
}

inline std::string brushTypeToString(BrushType type) {
    switch (type) {
        case BrushType::Smooth: return "Smooth";
        case BrushType::Deposit: return "Deposit";
        case BrushType::Carve: return "Carve";
        case BrushType::Smudge: return "Smudge";
        case BrushType::Erase: return "Erase";
    }
    return "Deposit";
}

inline BrushType stringToBrushType(std::string_view str) {
    if (str == "Smooth" || str == "smooth") return BrushType::Smooth;
    if (str == "Deposit" || str == "deposit") return BrushType::Deposit;
    if (str == "Carve" || str == "carve") return BrushType::Carve;
    if (str == "Smudge" || str == "smudge") return BrushType::Smudge;
    if (str == "Erase" || str == "erase") return BrushType::Erase;
    return BrushType::Deposit;
}

inline std::string falloffTypeToString(FalloffType type) {
    switch (type) {
        case FalloffType::Linear: return "Linear";
        case FalloffType::CosineBell: return "CosineBell";
        case FalloffType::Spherical: return "Spherical";
        case FalloffType::Flat: return "Flat";
        case FalloffType::Gaussian: return "Gaussian";
        case FalloffType::Hermite: return "Hermite";
    }
    return "Hermite";
}

inline FalloffType stringToFalloffType(std::string_view str) {
    if (str == "Linear" || str == "linear") return FalloffType::Linear;
    if (str == "CosineBell" || str == "cosinebell" || str == "cosine_bell") return FalloffType::CosineBell;
    if (str == "Spherical" || str == "spherical") return FalloffType::Spherical;
    if (str == "Flat" || str == "flat") return FalloffType::Flat;
    if (str == "Gaussian" || str == "gaussian") return FalloffType::Gaussian;
    if (str == "Hermite" || str == "hermite") return FalloffType::Hermite;
    return FalloffType::Hermite;
}

} // namespace degmill::relief
