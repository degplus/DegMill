// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>
#include <optional>

#include <functional>

namespace degmill::geometry {

using NestProgressCallback = std::function<bool(int currentPart, int totalParts, const std::string& status)>;

enum class GuillotineDirection {
    AlongX, // Horizontal strips with through-cuts along X
    AlongY  // Vertical columns with through-cuts along Y
};

struct NestPart {
    int id{0};
    Polyline outline;
    std::vector<Polyline> holes;
    int quantity{1};
    std::vector<double> allowedRotations{};
    std::optional<bool> allowMirror{std::nullopt};
    int priority{1};
};

struct NestSheet {
    double width{1000.0};
    double height{500.0};
    double margin{10.0};
    std::optional<Polyline> containerVector{std::nullopt};
};

struct PlacedPart {
    int partId{0};
    int sheetIndex{0};
    Point2D position{0.0, 0.0};
    double rotationDeg{0.0};
    bool isMirrored{false};
    Polyline placedOutline;
    std::vector<Polyline> placedHoles;
    bool nestedInHole{false};
    int parentPartId{-1};
};

struct NestConfig {
    double partClearance{6.0};
    double sheetMargin{10.0};
    bool nestInHoles{false};
    double rotationStepDeg{90.0};
    std::vector<double> defaultRotations{0.0, 90.0, 180.0, 270.0};
    bool allowMirroring{false};
    bool guillotineMode{false};
    GuillotineDirection guillotineDirection{GuillotineDirection::AlongX};
};

struct NestResult {
    std::vector<PlacedPart> placedParts;
    std::vector<int> unplacedPartIds;
    int sheetsUsed{0};
    double materialUtilizationPercent{0.0};
    double totalPartArea{0.0};
    double totalSheetArea{0.0};
};

class NestingEngine {
public:
    static NestResult nest(
        const std::vector<NestPart>& parts,
        const NestSheet& sheet,
        const NestConfig& config = {},
        NestProgressCallback progressCallback = nullptr
    );
};

} // namespace degmill::geometry
