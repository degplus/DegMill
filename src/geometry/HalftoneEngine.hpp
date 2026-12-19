// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include "core/Types.hpp"
#include "db/ToolDatabase.hpp"
#include "postp/PostProcessor.hpp"

#include <cstddef>
#include <vector>

namespace degmill::geometry {

enum class HalftonePattern {
    GridDots = 0,
    StaggeredDots = 1,
    LineScan = 2,
    SineWave = 3
};

enum class HalftoneOutput {
    Vectors = 0,
    VBitToolpath = 1
};

struct HalftoneParams {
    HalftonePattern pattern{HalftonePattern::StaggeredDots};
    HalftoneOutput  output{HalftoneOutput::VBitToolpath};

    double patternAngleDeg{45.0};
    double pitchMm{3.0};
    double sampleStepMm{0.30};
    double wavePeriodMm{6.0};

    double minSizeMm{0.30};
    double maxSizeMm{2.80};
    double skipBelowMm{0.20};

    double gamma{1.0};
    bool   invertTone{false};
    bool   areaWeighted{true};
    bool   preSmooth{false};

    bool   clipToSelectedVectors{false};
    double clipMarginMm{0.0};

    double maxCutDepthMm{3.0};
    double safeZ{5.0};
    double homeX{0.0};
    double homeY{0.0};
    double homeZ{10.0};

    bool   bidirectional{true};
    bool   liftOnWhite{true};
    bool   modulateZDepth{true};
    bool   respectToolStepdown{true};

    // Source metadata persisted in toolpath extraParamsJson for Recalculate Toolpath
    int    bitmapSourceMode{0}; // 0 = Active Layer, 1 = All Visible Layers
    int    bitmapLayerId{0};
};

struct HalftoneDot {
    double x{0.0};
    double y{0.0};
    double diameter{0.0};
    double cutZ{0.0};
    size_t row{0};
    size_t col{0};
};

struct HalftoneLineSpan {
    std::vector<core::Point2D> points;
    std::vector<double> widthsMm;
    std::vector<double> cutZs;
    size_t lineIndex{0};
};

struct HalftoneEstimate {
    size_t elementCount{0};
    double deepestCutZ{0.0};
    double maxWidthMm{0.0};
    bool   exceedsToolDiameter{false};
    bool   valid{false};
};

struct HalftonePreview {
    std::vector<HalftoneDot> dots;
    std::vector<HalftoneLineSpan> lines;
    std::vector<core::Polyline> previewVectors;
    HalftoneEstimate estimate;
    bool isDotPattern{true};
    bool truncated{false};
};

class HalftoneEngine {
public:
    /**
     * @brief Analytical V-Bit / Engraving cut Z depth for a target groove width/diameter D.
     * Z = -(D - d_tip) / (2 * tan(alpha / 2)), clamped to -|maxCutDepthMm|.
     */
    [[nodiscard]] static double computeVBitCutZ(
        double widthMm,
        const db::ToolDefinition& tool,
        double maxCutDepthMm
    ) noexcept;

    /**
     * @brief Fast parameter estimation for live UI badge updates.
     */
    [[nodiscard]] static HalftoneEstimate estimate(
        const core::BitmapLayer& bitmap,
        const std::vector<core::Polyline>& maskVectors,
        const db::ToolDefinition& tool,
        const HalftoneParams& params
    );

    /**
     * @brief Generates lightweight preview geometry (capped for 60 FPS canvas responsiveness).
     */
    [[nodiscard]] static HalftonePreview buildPreview(
        const core::BitmapLayer& bitmap,
        const std::vector<core::Polyline>& maskVectors,
        const db::ToolDefinition& tool,
        const HalftoneParams& params,
        size_t maxPreviewDots = 50000,
        size_t maxPreviewLines = 1500
    );

    /**
     * @brief Generates clean CAD vectors (CCW circles, CCW variable-width ribbons, or open sine waves).
     */
    [[nodiscard]] static std::vector<core::Polyline> generateVectors(
        const core::BitmapLayer& bitmap,
        const std::vector<core::Polyline>& maskVectors,
        const HalftoneParams& params
    );

    /**
     * @brief Generates analytical V-Bit/Engraving toolpath points ready for CAM & 3D solid simulation.
     */
    [[nodiscard]] static std::vector<postp::ToolpathPoint> generateToolpathPoints(
        const core::BitmapLayer& bitmap,
        const std::vector<core::Polyline>& maskVectors,
        const db::ToolDefinition& tool,
        const HalftoneParams& params,
        double* outDeepestZ = nullptr
    );

    /**
     * @brief Resolves source bitmap layer (single active/ID-matched layer or merged visible layers).
     */
    static bool resolveSourceBitmap(
        const std::vector<core::BitmapLayer>& layers,
        size_t activeLayerIndex,
        int sourceMode,
        int preferredLayerId,
        bool darkenComposite,
        core::BitmapLayer& outLayer
    );
};

} // namespace degmill::geometry
