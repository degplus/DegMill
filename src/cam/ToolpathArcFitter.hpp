// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <vector>
#include <cmath>
#include <numbers>
#include <algorithm>
#include "postp/PostProcessor.hpp"

namespace degmill::cam {

class ToolpathArcFitter {
public:
    struct Config {
        double tolerance{0.01};          // Maximum chordal deviation / sagitta tolerance (mm)
        double minArcRadius{0.1};        // Minimum arc radius (mm)
        double maxArcRadius{2000.0};     // Maximum arc radius (mm) - clamp to realistic 2.5D machining radius
        double minArcSagitta{0.005};     // Slight arc threshold: sagitta < minArcSagitta remains G1
        double minSweepRadians{0.05};    // Minimum arc sweep angle (~2.86 deg) to prevent flat straight wall conversion
        double maxSweepRadians{std::numbers::pi + 0.05}; // Max arc angle (<= 180 deg)
        double maxCornerAngleDeg{30.0};  // Turning angle threshold for sharp corners (deg)
        double maxChordToRadiusRatio{1.0}; // Max chord length to radius ratio (L / R <= 1.0)
        double maxSegLengthRatio{3.0};   // Max ratio between longest and shortest segment in an arc
    };

    ToolpathArcFitter() = default;
    explicit ToolpathArcFitter(const Config& config) : m_config(config) {}

    // Fits circular arcs on constant-Z cutting passes across a full toolpath point stream
    [[nodiscard]] std::vector<postp::ToolpathPoint> fitToolpath(
        const std::vector<postp::ToolpathPoint>& points,
        double toleranceOverride = -1.0
    ) const;

    // Fits circular arcs on a single sequence of cutting points at constant Z
    [[nodiscard]] std::vector<postp::ToolpathPoint> fitCuttingSequence(
        const std::vector<postp::ToolpathPoint>& seq,
        double tol
    ) const;

    [[nodiscard]] const Config& config() const noexcept { return m_config; }
    void setConfig(const Config& config) noexcept { m_config = config; }

private:
    Config m_config;
};

} // namespace degmill::cam
