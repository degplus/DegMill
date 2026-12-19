// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <string>
#include <vector>
#include "cam/Toolpath.hpp"
#include "core/ProjectDocument.hpp"

namespace degmill::cam {

/**
 * @brief Detailed geometric distance and time metrics for a toolpath or collection of toolpaths.
 * Toolpath Summary Information metrics.
 */
struct ToolpathMetrics {
    double feedCutLength{0.0};      ///< Distance in cutting feed motion (G01 cut + G02/G03 arcs) in mm
    double plungeLength{0.0};       ///< Distance in pure vertical descending plunge in mm
    double rapidLength{0.0};        ///< Distance in rapid clearance motion (G00) in mm
    double totalCutLength{0.0};     ///< feedCutLength + plungeLength in mm
    double totalLength{0.0};        ///< totalCutLength + rapidLength in mm

    double feedTimeSeconds{0.0};    ///< Time spent in cutting feed in seconds
    double plungeTimeSeconds{0.0};  ///< Time spent in plunging in seconds
    double rapidTimeSeconds{0.0};   ///< Time spent in rapid traverse in seconds
    double totalTimeSeconds{0.0};   ///< Total machining time for 1 unit in seconds
    double batchTimeSeconds{0.0};   ///< Total machining time multiplied by batch/scale factor in seconds

    std::string formattedUnitTime{"00:00:00"};  ///< Time string HH:MM:SS for 1 unit
    std::string formattedBatchTime{"00:00:00"}; ///< Time string HH:MM:SS for batch
};

struct KinematicTimeOptions {
    bool   enabled{false};
    double accelXMmS2{500.0};
    double accelYMmS2{500.0};
    double accelZMmS2{250.0};
};

class ToolpathMetricsCalculator {
public:
    /**
     * @brief Calculate geometric travel distances and time metrics for a single toolpath.
     * @param toolpath Toolpath to analyze.
     * @param rapidRateMmMin Machine rapid traverse rate (mm/min). Default 10000.0.
     * @param timeMultiplier Batch / piece quantity multiplier. Default 1.0.
     * @param kinematics Optional per-axis acceleration & look-ahead time estimation parameters.
     */
    [[nodiscard]] static ToolpathMetrics calculateToolpathMetrics(
        const Toolpath& toolpath,
        double rapidRateMmMin = 10000.0,
        double timeMultiplier = 1.0,
        const KinematicTimeOptions& kinematics = {}
    );

    /**
     * @brief Calculate combined geometric travel distances and time metrics for multiple toolpaths.
     */
    [[nodiscard]] static ToolpathMetrics calculateCombinedMetrics(
        const std::vector<const Toolpath*>& toolpaths,
        double rapidRateMmMin = 10000.0,
        double timeMultiplier = 1.0,
        const KinematicTimeOptions& kinematics = {}
    );

    /**
     * @brief Format duration in seconds to standard canonical HH:MM:SS string.
     */
    [[nodiscard]] static std::string formatTimeHHMMSS(double totalSeconds);

    /**
     * @brief Generate canonical monospaced report text for Toolpath Summary.
     * @param doc Project document providing model bounds and material information.
     * @param toolpaths List of toolpaths included in the report.
     * @param rapidRateMmMin Rapid traverse rate in mm/min.
     * @param timeMultiplier Batch / time scale factor.
     * @param displayUnit Unit used for formatting lengths, speeds, and accelerations in the report.
     * @param kinematics Optional per-axis acceleration & look-ahead time estimation parameters.
     */
    [[nodiscard]] static std::string generateReportText(
        const core::ProjectDocument& doc,
        const std::vector<const Toolpath*>& toolpaths,
        double rapidRateMmMin = 10000.0,
        double timeMultiplier = 1.0,
        core::Unit displayUnit = core::Unit::Millimeters,
        const KinematicTimeOptions& kinematics = {}
    );
};

} // namespace degmill::cam
