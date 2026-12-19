// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <string>
#include <vector>

namespace degmill::geometry {

enum class DetectedVectorFileFormat {
    Unknown = 0,
    Svg = 1,
    Dxf = 2,
    DegProject = 3,
    LegacyArt = 4
};

enum class VectorImportUnitMode {
    Auto = 0,
    Millimeters = 1,
    Inches = 2,
    Centimeters = 3,
    Pixels96Dpi = 4,
    Pixels72Dpi = 5
};

struct VectorImportMetadata {
    bool valid{false};
    bool isSvg{false};
    bool hasExplicitUnit{false};
    bool preserveAspectRatio{true};
    VectorImportUnitMode detectedUnit{VectorImportUnitMode::Millimeters};
    std::string detectedUnitLabel{"Unknown"};
    double detectedScaleToMm{1.0};
    double detectedScaleXToMm{1.0};
    double detectedScaleYToMm{1.0};
    double rawWidthMm{0.0};   // Bounding box width when scale = 1.0 (user units)
    double rawHeightMm{0.0};  // Bounding box height when scale = 1.0 (user units)
    int layerCount{0};
    int contourCount{0};
    int ignoredImageCount{0};
};

struct CadImportOptions {
    double scaleFactor{1.0};               // Scale multiplier (e.g. 25.4 for inch to mm)
    core::Unit defaultUnit{core::Unit::Millimeters}; // Fallback unit when file omits unit metadata
    VectorImportUnitMode unitMode{VectorImportUnitMode::Auto}; // Explicit override or Auto
    bool joinLinesIntoPolylines{true};    // Automatically joins connected line segments
    double joinTolerance{0.01};            // Endpoint distance tolerance for auto-join
};

struct CadExportOptions {
    double scaleFactor{1.0};
    std::string dxfVersion{"R2018"};
    bool writeBeziersAsSplines{true};
};

class CadFileIO {
public:
    [[nodiscard]] static DetectedVectorFileFormat detectVectorFileFormat(const std::string& filePath);

    [[nodiscard]] static VectorImportMetadata inspectVectorFile(
        const std::string& filePath,
        core::Unit fallbackUnit = core::Unit::Millimeters
    );

    [[nodiscard]] static double unitModeToMmScale(
        VectorImportUnitMode mode,
        const VectorImportMetadata& meta,
        core::Unit fallbackUnit = core::Unit::Millimeters
    ) noexcept;

    static bool importDXF(
        const std::string& filePath,
        std::vector<VectorLayer>& outLayers,
        const CadImportOptions& options = {}
    );

    static bool exportDXF(
        const std::string& filePath,
        const std::vector<VectorLayer>& layers,
        const CadExportOptions& options = {}
    );

    static bool importSVG(
        const std::string& filePath,
        std::vector<VectorLayer>& outLayers,
        const CadImportOptions& options = {}
    );

    static bool exportSVG(
        const std::string& filePath,
        const std::vector<VectorLayer>& layers,
        const CadExportOptions& options = {}
    );

    static std::vector<Polyline> parseSvgPath(const std::string& pathData);
    static std::string exportSvgPath(const Polyline& poly);
};

} // namespace degmill::geometry
