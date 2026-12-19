// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <memory>
#include "core/Types.hpp"

namespace degmill::cam {
struct Toolpath;
}

namespace degmill::postp {

enum class MotionType {
    Rapid,          // G00
    LinearFeed,     // G01
    ArcCW,          // G02
    ArcCCW,         // G03
    Probe           // G38
};

struct ToolpathPoint {
    MotionType motion{MotionType::LinearFeed};
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double i{0.0};  // Arc center offset X (relative or absolute)
    double j{0.0};  // Arc center offset Y
    double feedRate{1500.0};
    int lineNumber{0};
    bool isArc{false};
};

struct PostConfig {
    std::string name{"LinuxCNC (G-Code mm)"};
    std::string fileExtension{".ngc"};
    std::string description{"Standard ISO G-Code with G02/G03 arc support"};

    // Section templates
    std::vector<std::string> headerLines;
    std::string rapidFormat{"G00 X[X] Y[Y] Z[Z]"};
    std::string feedFormat{"G01 X[X] Y[Y] Z[Z] F[F]"};
    std::string arcCWFormat{"G02 X[X] Y[Y] I[I] J[J] F[F]"};
    std::string arcCCWFormat{"G03 X[X] Y[Y] I[I] J[J] F[F]"};
    std::vector<std::string> toolChangeLines;
    std::vector<std::string> footerLines;

    bool useLineNumbers{false};
    int lineNumberStart{10};
    int lineNumberIncrement{10};
    int coordDecimals{3};
    int feedDecimals{0};

    core::Unit unit{core::Unit::Millimeters};
    bool supportsArcs{true};
    bool supportsToolChange{false};

    // Machine Controls
    bool enableMistCoolant{false};
    bool enableFloodCoolant{false};
    bool enableSpindleDwell{false};
    double spindleDwellSeconds{5.0};
    bool enableToolChangePause{false};
    bool enableConstantVelocity{false};

    [[nodiscard]] bool supportsConstantVelocity() const noexcept {
        return name.find("GRBL") == std::string::npos &&
               name.find("grbl") == std::string::npos &&
               fileExtension != ".gcode";
    }
};

class PostProcessor {
public:
    PostProcessor();
    explicit PostProcessor(const PostConfig& config);

    void setConfig(const PostConfig& config) { m_config = config; }
    [[nodiscard]] const PostConfig& config() const noexcept { return m_config; }

    // Official DegMill headers
    static std::vector<std::string> createOfficialDegmillHeader(core::Unit unit = core::Unit::Millimeters);
    static std::vector<std::string> createGrblHeader(core::Unit unit = core::Unit::Millimeters);

    // Factory presets
    static PostConfig createMach3Preset(bool withArcs = true, bool withATC = false, core::Unit unit = core::Unit::Millimeters);
    static PostConfig createLinuxCncPreset(bool withArcs = true, core::Unit unit = core::Unit::Millimeters);
    static PostConfig createGrblPreset(bool withArcs, core::Unit unit = core::Unit::Millimeters);
    static PostConfig createGrblPreset(core::Unit unit = core::Unit::Millimeters);
    static PostConfig createSyntecPreset(bool withArcs, core::Unit unit = core::Unit::Millimeters);
    static PostConfig createSyntecPreset(core::Unit unit = core::Unit::Millimeters);
    static PostConfig createGenericGCodePreset(bool withArcs = true, core::Unit unit = core::Unit::Millimeters);
    static std::vector<PostConfig> getAvailablePresets();

    // Split any CW/CCW arc (planar or helical) at exact cardinal axis crossings (0, 90, 180, 270 deg)
    static void splitArcAtCardinalAxes(
        const ToolpathPoint& startPt,
        const ToolpathPoint& arcPt,
        std::vector<ToolpathPoint>& outSegments
    );

    // Parse legacy .con post-processor file
    bool loadFromConFile(const std::string& conFilePath);
    bool parseConText(const std::string& conText);

    // Native .degpost template persistence
    bool saveToDegPost(const std::string& filePath) const;
    bool loadFromDegPost(const std::string& filePath);
    [[nodiscard]] std::string serializeDegPostJson() const;
    bool deserializeDegPostJson(const std::string& jsonStr);

    // G-Code Emission (Single toolpath)
    [[nodiscard]] std::string generateGCode(
        const std::vector<ToolpathPoint>& toolpath,
        const std::string& programName = "DEGMILL_JOB",
        double safeZ = 5.0,
        double homeX = 0.0,
        double homeY = 0.0,
        double homeZ = 20.0,
        int toolNumber = 1,
        double spindleRpm = 18000.0,
        const core::StockMaterial* stock = nullptr,
        const std::string& toolDescription = ""
    ) const;

    // G-Code Emission (Multi-toolpath)
    [[nodiscard]] std::string generateMultiToolpathGCode(
        const std::vector<cam::Toolpath>& toolpaths,
        const std::string& programName = "DEGMILL_JOB",
        const core::StockMaterial* stock = nullptr,
        bool addHomeMove = true
    ) const;

    bool exportToFile(
        const std::string& filePath,
        const std::vector<ToolpathPoint>& toolpath,
        const std::string& programName = "DEGMILL_JOB",
        const core::StockMaterial* stock = nullptr
    ) const;

    bool exportMultiToolpathToFile(
        const std::string& filePath,
        const std::vector<cam::Toolpath>& toolpaths,
        const std::string& programName = "DEGMILL_JOB",
        const core::StockMaterial* stock = nullptr,
        bool addHomeMove = true
    ) const;

    bool exportMultipleFiles(
        const std::string& directoryPath,
        const std::vector<cam::Toolpath>& toolpaths,
        const std::string& baseFileName,
        const core::StockMaterial* stock = nullptr,
        bool appendDetails = false,
        bool addHomeMove = true,
        std::vector<std::string>* writtenFilePaths = nullptr
    ) const;

private:
    std::string formatNumber(double val, int decimals) const;
    std::string replaceTokens(
        const std::string& tmpl,
        const ToolpathPoint& pt,
        int lineNum,
        double spindleRpm,
        int toolNum
    ) const;

    PostConfig m_config;
};

} // namespace degmill::postp

