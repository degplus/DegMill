// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "PostProcessor.hpp"
#include "cam/Toolpath.hpp"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <regex>
#include <iostream>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <charconv>
#include <nlohmann/json.hpp>

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#elif defined(__APPLE__)
#  include <mach-o/dyld.h>
#  include <vector>
#elif defined(__linux__)
#  include <unistd.h>
#  include <limits.h>
#endif

namespace degmill::postp {

namespace {

std::filesystem::path executableDirectory() {
    std::error_code ec;
#if defined(_WIN32)
    wchar_t buf[MAX_PATH] = {};
    const DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        return std::filesystem::path(buf).parent_path();
    }
#elif defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    if (size > 0) {
        std::vector<char> buf(size);
        if (_NSGetExecutablePath(buf.data(), &size) == 0) {
            return std::filesystem::weakly_canonical(std::filesystem::path(buf.data()), ec).parent_path();
        }
    }
#elif defined(__linux__)
    char buf[PATH_MAX] = {};
    const ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        buf[len] = '\0';
        return std::filesystem::path(buf).parent_path();
    }
#endif
    return {};
}

enum class TokenType {
    Literal,
    N,
    X,
    Y,
    Z,
    I,
    J,
    F,
    S,
    T
};

struct TemplateSegment {
    TokenType type{TokenType::Literal};
    std::string text;
};

using CompiledTemplate = std::vector<TemplateSegment>;

CompiledTemplate compileTemplate(const std::string& tmpl) {
    CompiledTemplate result;
    size_t i = 0;
    const size_t len = tmpl.size();
    std::string curLiteral;

    while (i < len) {
        if (tmpl[i] == '[' && i + 2 < len) {
            size_t closePos = tmpl.find(']', i);
            if (closePos != std::string::npos) {
                std::string token = tmpl.substr(i, closePos - i + 1);
                TokenType tType = TokenType::Literal;
                if (token == "[N]") tType = TokenType::N;
                else if (token == "[X]") tType = TokenType::X;
                else if (token == "[Y]") tType = TokenType::Y;
                else if (token == "[Z]") tType = TokenType::Z;
                else if (token == "[I]") tType = TokenType::I;
                else if (token == "[J]") tType = TokenType::J;
                else if (token == "[F]") tType = TokenType::F;
                else if (token == "[S]") tType = TokenType::S;
                else if (token == "[T]") tType = TokenType::T;

                if (tType != TokenType::Literal) {
                    if (!curLiteral.empty()) {
                        result.push_back({TokenType::Literal, std::move(curLiteral)});
                        curLiteral.clear();
                    }
                    result.push_back({tType, ""});
                    i = closePos + 1;
                    continue;
                }
            }
        }
        curLiteral.push_back(tmpl[i]);
        ++i;
    }
    if (!curLiteral.empty()) {
        result.push_back({TokenType::Literal, std::move(curLiteral)});
    }
    return result;
}

inline void appendDouble(std::string& out, double val, int decimals) {
    if (std::abs(val) < 1e-9) val = 0.0;
    char buf[64];
    auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), val, std::chars_format::fixed, decimals);
    out.append(buf, ptr - buf);
}

inline void appendInt(std::string& out, int val) {
    char buf[32];
    auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), val);
    out.append(buf, ptr - buf);
}

void appendCompiledTemplate(
    std::string& out,
    const CompiledTemplate& comp,
    const ToolpathPoint& pt,
    int lineNum,
    double spindleRpm,
    int toolNum,
    int coordDecimals,
    int feedDecimals
) {
    for (const auto& seg : comp) {
        switch (seg.type) {
            case TokenType::Literal:
                out.append(seg.text);
                break;
            case TokenType::N:
                appendInt(out, lineNum);
                break;
            case TokenType::X:
                appendDouble(out, pt.x, coordDecimals);
                break;
            case TokenType::Y:
                appendDouble(out, pt.y, coordDecimals);
                break;
            case TokenType::Z:
                appendDouble(out, pt.z, coordDecimals);
                break;
            case TokenType::I:
                appendDouble(out, pt.i, coordDecimals);
                break;
            case TokenType::J:
                appendDouble(out, pt.j, coordDecimals);
                break;
            case TokenType::F:
                appendDouble(out, pt.feedRate, feedDecimals);
                break;
            case TokenType::S:
                appendDouble(out, spindleRpm, 0);
                break;
            case TokenType::T:
                appendInt(out, toolNum);
                break;
        }
    }
}

struct FastStringStream {
    std::string buffer;
    explicit FastStringStream(size_t reserveBytes = 4096) {
        buffer.reserve(reserveBytes);
    }
    FastStringStream& operator<<(const std::string& s) {
        buffer.append(s);
        return *this;
    }
    FastStringStream& operator<<(std::string_view s) {
        buffer.append(s);
        return *this;
    }
    FastStringStream& operator<<(const char* s) {
        buffer.append(s);
        return *this;
    }
    FastStringStream& operator<<(char c) {
        buffer.push_back(c);
        return *this;
    }
    FastStringStream& operator<<(int v) {
        appendInt(buffer, v);
        return *this;
    }
    FastStringStream& operator<<(double v) {
        appendDouble(buffer, v, 4);
        return *this;
    }
    std::string str() const { return buffer; }
};

} // namespace

PostProcessor::PostProcessor() : m_config(createMach3Preset()) {}

PostProcessor::PostProcessor(const PostConfig& config) : m_config(config) {}

std::vector<std::string> PostProcessor::createOfficialDegmillHeader(core::Unit unit) {
    const std::string gUnit = (unit == core::Unit::Inches) ? "G20" : "G21";
    return {
        "([PROGRAM_NAME])",
        "(Material Size) (X=[MATERIAL_X], Y=[MATERIAL_Y], Z=[MATERIAL_Z])",
        "(Tool Number:[T]) ([TOOL_NAME])",
        "G17 " + gUnit + " G49 G80 G90 G91.1",
        "G0 Z[HOME_Z]"
    };
}

std::vector<std::string> PostProcessor::createGrblHeader(core::Unit unit) {
    const std::string unitStr = (unit == core::Unit::Inches) ? "in" : "mm";
    const std::string gUnit = (unit == core::Unit::Inches) ? "G20" : "G21";
    return {
        "; (=====================================================)",
        "; ( PROGRAM: [PROGRAM_NAME] )",
        "; ( GENERATED BY: DegMill )",
        "; ( MATERIAL: X=[MATERIAL_X], Y=[MATERIAL_Y], Z=[MATERIAL_Z] " + unitStr + " )",
        "; ( TOOL: T[T] - [TOOL_NAME] | MAX DEPTH: Z [MAX_DEPTH] " + unitStr + " )",
        "; (=====================================================)",
        gUnit + " G90 G17",
        "M3 S[S]",
        "G0 Z[SAFE_Z]"
    };
}

PostConfig PostProcessor::createMach3Preset(bool withArcs, bool withATC, core::Unit unit) {
    PostConfig cfg;
    std::string unitSuffix = (unit == core::Unit::Inches) ? " (inch)" : " (mm)";
    std::string arcPrefix = withArcs ? "Arcs" : "No Arcs";
    if (withATC) {
        cfg.name = "Mach3 / Mach4 ATC - " + arcPrefix + unitSuffix + " (*.tap)";
    } else {
        cfg.name = "Mach3 / Mach4 - " + arcPrefix + unitSuffix + " (*.tap)";
    }
    cfg.fileExtension = ".tap";
    cfg.unit = unit;
    cfg.supportsArcs = withArcs;
    cfg.supportsToolChange = withATC;
    cfg.description = "Mach3/Mach4 CNC Router Post-Processor (" + cfg.name + ")";
    cfg.headerLines = createOfficialDegmillHeader(unit);
    if (withATC) {
        cfg.headerLines.push_back("T[T] M6");
        cfg.headerLines.push_back("G43 H[T]");
    }
    cfg.headerLines.push_back("M3 S[S]");

    cfg.enableMistCoolant = true;
    cfg.enableSpindleDwell = true;
    cfg.spindleDwellSeconds = 5.0;

    cfg.rapidFormat = "G0 X[X] Y[Y] Z[Z]";
    cfg.feedFormat = "G1 X[X] Y[Y] Z[Z] F[F]";
    cfg.arcCWFormat = withArcs ? "G2 X[X] Y[Y] I[I] J[J]" : "";
    cfg.arcCCWFormat = withArcs ? "G3 X[X] Y[Y] I[I] J[J]" : "";
    cfg.toolChangeLines = {
        "G0 Z[SAFE_Z]",
        "M5",
        "(Tool Number:[T]) ([TOOL_DESCRIPTION])",
        "T[T] M6",
        "G43 H[T]",
        "M3 S[S]"
    };
    cfg.footerLines = {
        "M5",
        "M30"
    };
    cfg.coordDecimals = 4;
    cfg.feedDecimals = 0;
    return cfg;
}

PostConfig PostProcessor::createLinuxCncPreset(bool withArcs, core::Unit unit) {
    PostConfig cfg;
    std::string unitSuffix = (unit == core::Unit::Inches) ? " (inch)" : " (mm)";
    std::string arcPrefix = withArcs ? "Arcs" : "No Arcs";
    cfg.name = "LinuxCNC - " + arcPrefix + unitSuffix + " (*.ngc)";
    cfg.fileExtension = ".ngc";
    cfg.unit = unit;
    cfg.supportsArcs = withArcs;
    cfg.supportsToolChange = true;
    cfg.description = "LinuxCNC standard ISO RS274/NGC G-Code (" + cfg.name + ")";
    cfg.headerLines = createOfficialDegmillHeader(unit);
    cfg.headerLines.push_back("M03 S[S]");
    cfg.rapidFormat = "G00 X[X] Y[Y] Z[Z]";
    cfg.feedFormat = "G01 X[X] Y[Y] Z[Z] F[F]";
    cfg.arcCWFormat = withArcs ? "G02 X[X] Y[Y] I[I] J[J] F[F]" : "";
    cfg.arcCCWFormat = withArcs ? "G03 X[X] Y[Y] I[I] J[J] F[F]" : "";
    cfg.toolChangeLines = {
        "G00 Z[SAFE_Z]",
        "M05",
        "T[T] M06",
        "G43 H[T]",
        "M03 S[S]",
        "G04 P1.0"
    };
    cfg.footerLines = {
        "M05",
        "M02"
    };
    cfg.coordDecimals = 3;
    cfg.feedDecimals = 0;
    return cfg;
}

PostConfig PostProcessor::createGrblPreset(bool withArcs, core::Unit unit) {
    PostConfig cfg;
    std::string unitSuffix = (unit == core::Unit::Inches) ? " (inch)" : " (mm)";
    std::string arcPrefix = withArcs ? "Arcs" : "No Arcs";
    cfg.name = "GRBL - " + arcPrefix + unitSuffix + " (*.gcode)";
    cfg.fileExtension = ".gcode";
    cfg.unit = unit;
    cfg.supportsArcs = withArcs;
    cfg.supportsToolChange = false;
    cfg.description = "GRBL standard controller output (" + cfg.name + ")";
    cfg.headerLines = createGrblHeader(unit);
    cfg.rapidFormat = "G0 X[X] Y[Y] Z[Z]";
    cfg.feedFormat = "G1 X[X] Y[Y] Z[Z] F[F]";
    cfg.arcCWFormat = withArcs ? "G2 X[X] Y[Y] I[I] J[J] F[F]" : "";
    cfg.arcCCWFormat = withArcs ? "G3 X[X] Y[Y] I[I] J[J] F[F]" : "";
    cfg.toolChangeLines = {
        "G0 Z[SAFE_Z]",
        "M5",
        "; Pause for Tool Change to T[T]",
        "M0",
        "M3 S[S]",
        "G4 P1"
    };
    cfg.footerLines = {
        "M5",
        "M2"
    };
    cfg.coordDecimals = 3;
    cfg.feedDecimals = 0;
    return cfg;
}

PostConfig PostProcessor::createGrblPreset(core::Unit unit) {
    return createGrblPreset(true, unit);
}

PostConfig PostProcessor::createSyntecPreset(bool withArcs, core::Unit unit) {
    PostConfig cfg;
    std::string unitSuffix = (unit == core::Unit::Inches) ? " (inch)" : " (mm)";
    std::string arcPrefix = withArcs ? "Arcs" : "No Arcs";
    cfg.name = "Syntec ATC - " + arcPrefix + unitSuffix + " (*.nc)";
    cfg.fileExtension = ".nc";
    cfg.unit = unit;
    cfg.supportsArcs = withArcs;
    cfg.supportsToolChange = true;
    cfg.description = "Syntec 6MB/6TB industrial controller format (" + cfg.name + ")";
    cfg.headerLines = createOfficialDegmillHeader(unit);
    cfg.headerLines.insert(cfg.headerLines.begin(), "%");
    cfg.headerLines.insert(cfg.headerLines.begin() + 1, "O[T]001");
    cfg.headerLines.push_back("T[T] M06");
    cfg.headerLines.push_back("G43 H[T]");
    cfg.headerLines.push_back("S[S] M03");
    cfg.headerLines.push_back("G00 Z[SAFE_Z]");
    cfg.rapidFormat = "G00 X[X] Y[Y] Z[Z]";
    cfg.feedFormat = "G01 X[X] Y[Y] Z[Z] F[F]";
    cfg.arcCWFormat = withArcs ? "G02 X[X] Y[Y] I[I] J[J] F[F]" : "";
    cfg.arcCCWFormat = withArcs ? "G03 X[X] Y[Y] I[I] J[J] F[F]" : "";
    cfg.toolChangeLines = {
        "G00 Z[SAFE_Z]",
        "M05",
        "T[T] M06",
        "G43 H[T]",
        "S[S] M03",
        "G04 P1.0"
    };
    cfg.footerLines = {
        "M05",
        "G00 Z[HOME_Z]",
        "M30",
        "%"
    };
    cfg.coordDecimals = 3;
    cfg.feedDecimals = 0;
    return cfg;
}

PostConfig PostProcessor::createSyntecPreset(core::Unit unit) {
    return createSyntecPreset(true, unit);
}

PostConfig PostProcessor::createGenericGCodePreset(bool withArcs, core::Unit unit) {
    PostConfig cfg;
    std::string unitSuffix = (unit == core::Unit::Inches) ? " (inch)" : " (mm)";
    std::string arcPrefix = withArcs ? "Arcs" : "No Arcs";
    cfg.name = "G-Code - " + arcPrefix + unitSuffix + " (*.tap)";
    cfg.fileExtension = ".tap";
    cfg.unit = unit;
    cfg.supportsArcs = withArcs;
    cfg.supportsToolChange = false;
    cfg.description = "Generic ISO RS274 G-Code (" + cfg.name + ")";
    cfg.headerLines = createOfficialDegmillHeader(unit);
    cfg.headerLines.push_back("M3 S[S]");
    cfg.rapidFormat = "G0 X[X] Y[Y] Z[Z]";
    cfg.feedFormat = "G1 X[X] Y[Y] Z[Z] F[F]";
    cfg.arcCWFormat = withArcs ? "G2 X[X] Y[Y] I[I] J[J]" : "";
    cfg.arcCCWFormat = withArcs ? "G3 X[X] Y[Y] I[I] J[J]" : "";
    cfg.toolChangeLines = {
        "G0 Z[SAFE_Z]",
        "M5",
        "T[T] M6",
        "M3 S[S]"
    };
    cfg.footerLines = {
        "M5",
        "M30"
    };
    cfg.coordDecimals = (unit == core::Unit::Inches) ? 4 : 3;
    cfg.feedDecimals = 0;
    return cfg;
}

std::vector<PostConfig> PostProcessor::getAvailablePresets() {
    std::vector<PostConfig> presets;

    // 1. Scan for native .degpost files in postp/ directory (working dir + executable-relative)
    std::vector<std::filesystem::path> searchDirs = {"postp", "../postp"};
    const auto exeDir = executableDirectory();
    if (!exeDir.empty()) {
        searchDirs.push_back(exeDir / "postp");
        searchDirs.push_back(exeDir / ".." / "postp");
        searchDirs.push_back(exeDir / ".." / "Resources" / "postp");
    }
    for (const auto& dirPath : searchDirs) {
        std::error_code ec;
        if (std::filesystem::exists(dirPath, ec) && std::filesystem::is_directory(dirPath, ec)) {
            for (const auto& entry : std::filesystem::directory_iterator(dirPath, ec)) {
                if (entry.is_regular_file() && entry.path().extension() == ".degpost") {
                    PostProcessor p;
                    if (p.loadFromDegPost(entry.path().string())) {
                        presets.push_back(p.config());
                    }
                }
            }
            if (!presets.empty()) break;
        }
    }

    if (!presets.empty()) {
        std::sort(presets.begin(), presets.end(), [](const PostConfig& a, const PostConfig& b) {
            bool aIsMach3 = (a.name.find("Mach3") != std::string::npos);
            bool bIsMach3 = (b.name.find("Mach3") != std::string::npos);
            if (aIsMach3 != bIsMach3) return aIsMach3;
            if (aIsMach3 && bIsMach3) {
                bool aIsAtc = (a.name.find("ATC") != std::string::npos);
                bool bIsAtc = (b.name.find("ATC") != std::string::npos);
                if (aIsAtc != bIsAtc) return !aIsAtc; // manual first
                bool aHasArcs = a.supportsArcs;
                bool bHasArcs = b.supportsArcs;
                if (aHasArcs != bHasArcs) return aHasArcs; // Arcs first
                return a.name < b.name;
            }
            return a.name < b.name;
        });
        return presets;
    }

    // 2. In-memory fallback if postp directory is missing or unreadable
    return {
        createMach3Preset(true, false, core::Unit::Millimeters),
        createMach3Preset(false, false, core::Unit::Millimeters),
        createMach3Preset(true, true, core::Unit::Millimeters),
        createMach3Preset(false, true, core::Unit::Millimeters),
        createGenericGCodePreset(true, core::Unit::Millimeters),
        createGenericGCodePreset(false, core::Unit::Millimeters),
        createGrblPreset(true, core::Unit::Millimeters),
        createGrblPreset(false, core::Unit::Millimeters),
        createLinuxCncPreset(true, core::Unit::Millimeters),
        createLinuxCncPreset(false, core::Unit::Millimeters),
        createSyntecPreset(true, core::Unit::Millimeters),
        createSyntecPreset(false, core::Unit::Millimeters)
    };
}

std::string PostProcessor::serializeDegPostJson() const {
    nlohmann::json j;
    j["degpost_version"] = 1;
    j["name"] = m_config.name;
    j["fileExtension"] = m_config.fileExtension;
    j["description"] = m_config.description;

    nlohmann::json hArr = nlohmann::json::array();
    for (const auto& line : m_config.headerLines) hArr.push_back(line);
    j["headerLines"] = hArr;

    j["rapidFormat"] = m_config.rapidFormat;
    j["feedFormat"] = m_config.feedFormat;
    j["arcCWFormat"] = m_config.arcCWFormat;
    j["arcCCWFormat"] = m_config.arcCCWFormat;

    nlohmann::json tcArr = nlohmann::json::array();
    for (const auto& line : m_config.toolChangeLines) tcArr.push_back(line);
    j["toolChangeLines"] = tcArr;

    nlohmann::json fArr = nlohmann::json::array();
    for (const auto& line : m_config.footerLines) fArr.push_back(line);
    j["footerLines"] = fArr;

    j["useLineNumbers"] = m_config.useLineNumbers;
    j["lineNumberStart"] = m_config.lineNumberStart;
    j["lineNumberIncrement"] = m_config.lineNumberIncrement;
    j["coordDecimals"] = m_config.coordDecimals;
    j["feedDecimals"] = m_config.feedDecimals;

    j["unit"] = (m_config.unit == core::Unit::Inches) ? "inch" : "mm";
    j["supportsArcs"] = m_config.supportsArcs;
    j["supportsToolChange"] = m_config.supportsToolChange;

    j["enableMistCoolant"] = m_config.enableMistCoolant;
    j["enableFloodCoolant"] = m_config.enableFloodCoolant;
    j["enableSpindleDwell"] = m_config.enableSpindleDwell;
    j["spindleDwellSeconds"] = m_config.spindleDwellSeconds;
    j["enableToolChangePause"] = m_config.enableToolChangePause;
    j["enableConstantVelocity"] = m_config.enableConstantVelocity;
    return j.dump(4);
}

bool PostProcessor::deserializeDegPostJson(const std::string& jsonStr) {
    try {
        auto j = nlohmann::json::parse(jsonStr);
        PostConfig cfg;
        if (j.contains("name")) cfg.name = j["name"].get<std::string>();
        if (j.contains("fileExtension")) cfg.fileExtension = j["fileExtension"].get<std::string>();
        if (j.contains("description")) cfg.description = j["description"].get<std::string>();

        if (j.contains("headerLines") && j["headerLines"].is_array()) {
            for (const auto& line : j["headerLines"]) {
                cfg.headerLines.push_back(line.get<std::string>());
            }
        }
        if (j.contains("rapidFormat")) cfg.rapidFormat = j["rapidFormat"].get<std::string>();
        if (j.contains("feedFormat")) cfg.feedFormat = j["feedFormat"].get<std::string>();
        if (j.contains("arcCWFormat")) cfg.arcCWFormat = j["arcCWFormat"].get<std::string>();
        if (j.contains("arcCCWFormat")) cfg.arcCCWFormat = j["arcCCWFormat"].get<std::string>();

        if (j.contains("toolChangeLines") && j["toolChangeLines"].is_array()) {
            for (const auto& line : j["toolChangeLines"]) {
                cfg.toolChangeLines.push_back(line.get<std::string>());
            }
        }
        if (j.contains("footerLines") && j["footerLines"].is_array()) {
            for (const auto& line : j["footerLines"]) {
                cfg.footerLines.push_back(line.get<std::string>());
            }
        }
        if (j.contains("useLineNumbers")) cfg.useLineNumbers = j["useLineNumbers"].get<bool>();
        if (j.contains("lineNumberStart")) cfg.lineNumberStart = j["lineNumberStart"].get<int>();
        if (j.contains("lineNumberIncrement")) cfg.lineNumberIncrement = j["lineNumberIncrement"].get<int>();
        if (j.contains("coordDecimals")) cfg.coordDecimals = j["coordDecimals"].get<int>();
        if (j.contains("feedDecimals")) cfg.feedDecimals = j["feedDecimals"].get<int>();

        if (j.contains("unit")) {
            std::string u = j["unit"].get<std::string>();
            cfg.unit = (u == "inch" || u == "inches") ? core::Unit::Inches : core::Unit::Millimeters;
        }
        if (j.contains("supportsArcs")) cfg.supportsArcs = j["supportsArcs"].get<bool>();
        if (j.contains("supportsToolChange")) cfg.supportsToolChange = j["supportsToolChange"].get<bool>();

        if (j.contains("enableMistCoolant")) cfg.enableMistCoolant = j["enableMistCoolant"].get<bool>();
        if (j.contains("enableFloodCoolant")) cfg.enableFloodCoolant = j["enableFloodCoolant"].get<bool>();
        if (j.contains("enableSpindleDwell")) cfg.enableSpindleDwell = j["enableSpindleDwell"].get<bool>();
        if (j.contains("spindleDwellSeconds")) cfg.spindleDwellSeconds = j["spindleDwellSeconds"].get<double>();
        if (j.contains("enableToolChangePause")) cfg.enableToolChangePause = j["enableToolChangePause"].get<bool>();
        if (j.contains("enableConstantVelocity")) cfg.enableConstantVelocity = j["enableConstantVelocity"].get<bool>();

        m_config = cfg;
        return true;
    } catch (...) {
        return false;
    }
}

bool PostProcessor::saveToDegPost(const std::string& filePath) const {
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << serializeDegPostJson();
    return true;
}

bool PostProcessor::loadFromDegPost(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) return false;
    std::stringstream buffer;
    buffer << file.rdbuf();
    return deserializeDegPostJson(buffer.str());
}

bool PostProcessor::loadFromConFile(const std::string& conFilePath) {
    std::ifstream file(conFilePath);
    if (!file.is_open()) return false;

    std::stringstream buffer;
    buffer << file.rdbuf();
    return parseConText(buffer.str());
}

bool PostProcessor::parseConText(const std::string& conText) {
    std::istringstream stream(conText);
    std::string line;
    PostConfig cfg;
    cfg.headerLines.clear();
    cfg.footerLines.clear();
    cfg.toolChangeLines.clear();

    enum class Section { None, Header, Footer, Rapid, Feed, ArcCW, ArcCCW, Toolchange };
    Section currentSection = Section::None;

    auto stripQuotes = [](std::string s) -> std::string {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(0, 1);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
        if (s.size() >= 2 && s.front() == '\"' && s.back() == '\"') {
            s = s.substr(1, s.size() - 2);
        } else {
            s.erase(std::remove(s.begin(), s.end(), '\"'), s.end());
        }
        return s;
    };

    auto extractVal = [&](const std::string& l) -> std::string {
        auto p = l.find('=');
        if (p != std::string::npos) {
            return stripQuotes(l.substr(p + 1));
        }
        return "";
    };

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.erase(0, 1);
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.pop_back();
        if (line.empty() || line[0] == ';') continue;

        if (line.find("DESCRIPTION") != std::string::npos && line.find('=') != std::string::npos) {
            cfg.description = extractVal(line);
            cfg.name = cfg.description;
        } else if (line.find("FILE_EXTENSION") != std::string::npos && line.find('=') != std::string::npos) {
            cfg.fileExtension = extractVal(line);
            if (!cfg.fileExtension.empty() && cfg.fileExtension[0] != '.') cfg.fileExtension.insert(0, ".");
        } else if (line.find("LINE_NUM_START") != std::string::npos && line.find('=') != std::string::npos) {
            try { cfg.lineNumberStart = std::stoi(extractVal(line)); } catch (...) {}
        } else if (line.find("LINE_NUM_INCREMENT") != std::string::npos && line.find('=') != std::string::npos) {
            try { cfg.lineNumberIncrement = std::stoi(extractVal(line)); } catch (...) {}
        } else if (line.rfind("START", 0) == 0 || line.find("START =") != std::string::npos || line.find("BEGIN HEADER") != std::string::npos) {
            currentSection = Section::Header;
            std::string val = extractVal(line);
            if (!val.empty()) {
                cfg.headerLines.push_back(val);
            }
        } else if (line.rfind("END", 0) == 0 || line.find("END =") != std::string::npos || line.rfind("SHUTDOWN", 0) == 0 || line.find("BEGIN FOOTER") != std::string::npos) {
            currentSection = Section::Footer;
            std::string val = extractVal(line);
            if (!val.empty()) {
                cfg.footerLines.push_back(val);
            }
        } else if (line.rfind("TOOLCHANGE", 0) == 0) {
            currentSection = Section::Toolchange;
            std::string val = extractVal(line);
            if (!val.empty()) {
                cfg.toolChangeLines.push_back(val);
            }
        } else if (line.find("RAPID_RATE_MOVE") != std::string::npos) {
            std::string val = extractVal(line);
            if (!val.empty()) {
                cfg.rapidFormat = val;
                currentSection = Section::None;
            } else {
                currentSection = Section::Rapid;
            }
        } else if (line.find("FEED_RATE_MOVE") != std::string::npos) {
            std::string val = extractVal(line);
            if (!val.empty()) {
                cfg.feedFormat = val;
                currentSection = Section::None;
            } else {
                currentSection = Section::Feed;
            }
        } else if (line.find("CW_ARC_MOVE") != std::string::npos) {
            std::string val = extractVal(line);
            if (!val.empty()) {
                cfg.arcCWFormat = val;
                currentSection = Section::None;
            } else {
                currentSection = Section::ArcCW;
            }
        } else if (line.find("CCW_ARC_MOVE") != std::string::npos) {
            std::string val = extractVal(line);
            if (!val.empty()) {
                cfg.arcCCWFormat = val;
                currentSection = Section::None;
            } else {
                currentSection = Section::ArcCCW;
            }
        } else {
            std::string val = stripQuotes(line);
            if (!val.empty() || currentSection == Section::Header || currentSection == Section::Footer || currentSection == Section::Toolchange) {
                switch (currentSection) {
                    case Section::Header: cfg.headerLines.push_back(val); break;
                    case Section::Footer: cfg.footerLines.push_back(val); break;
                    case Section::Toolchange: cfg.toolChangeLines.push_back(val); break;
                    case Section::Rapid: cfg.rapidFormat = val; currentSection = Section::None; break;
                    case Section::Feed: cfg.feedFormat = val; currentSection = Section::None; break;
                    case Section::ArcCW: cfg.arcCWFormat = val; currentSection = Section::None; break;
                    case Section::ArcCCW: cfg.arcCCWFormat = val; currentSection = Section::None; break;
                    default: break;
                }
            }
        }
    }

    if (!cfg.name.empty()) {
        m_config = cfg;
        return true;
    }
    return false;
}

std::string PostProcessor::formatNumber(double val, int decimals) const {
    if (std::abs(val) < 1e-9) {
        val = 0.0;
    }
    char buf[64];
    auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), val, std::chars_format::fixed, decimals);
    return std::string(buf, ptr - buf);
}

std::string PostProcessor::replaceTokens(
    const std::string& tmpl,
    const ToolpathPoint& pt,
    int lineNum,
    double spindleRpm,
    int toolNum
) const {
    const auto comp = compileTemplate(tmpl);
    std::string s;
    s.reserve(tmpl.size() + 32);
    appendCompiledTemplate(s, comp, pt, lineNum, spindleRpm, toolNum, m_config.coordDecimals, m_config.feedDecimals);
    return s;
}

std::string PostProcessor::generateGCode(
    const std::vector<ToolpathPoint>& toolpath,
    const std::string& programName,
    double safeZ,
    double homeX,
    double homeY,
    double homeZ,
    int toolNumber,
    double spindleRpm,
    const core::StockMaterial* stock,
    const std::string& toolDescription
) const {
    cam::Toolpath tp;
    tp.id = 1;
    tp.name = programName;
    tp.safeZ = safeZ;
    tp.homeX = homeX;
    tp.homeY = homeY;
    tp.homeZ = homeZ;
    tp.tool.toolNumber = toolNumber;
    tp.tool.name = toolDescription;
    tp.spindleSpeed = spindleRpm;
    tp.points = toolpath;
    return generateMultiToolpathGCode({tp}, programName, stock, true);
}

void PostProcessor::splitArcAtCardinalAxes(
    const ToolpathPoint& startPt,
    const ToolpathPoint& arcPt,
    std::vector<ToolpathPoint>& outSegments
) {
    if (arcPt.motion != MotionType::ArcCW && arcPt.motion != MotionType::ArcCCW) {
        outSegments.push_back(arcPt);
        return;
    }

    const double cx = startPt.x + arcPt.i;
    const double cy = startPt.y + arcPt.j;
    const double r = std::hypot(arcPt.i, arcPt.j);
    if (r < 1e-6) {
        outSegments.push_back(arcPt);
        return;
    }

    constexpr double kHalfPi = 0.5 * std::numbers::pi;
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    constexpr double kAngleEps = 1e-4;

    const bool isCW = (arcPt.motion == MotionType::ArcCW);
    const double th0 = std::atan2(startPt.y - cy, startPt.x - cx);
    double th1 = std::atan2(arcPt.y - cy, arcPt.x - cx);
    const double endDist = std::hypot(arcPt.x - startPt.x, arcPt.y - startPt.y);

    if (endDist < 1e-5) {
        th1 = isCW ? (th0 - kTwoPi) : (th0 + kTwoPi);
    } else if (isCW) {
        if (th1 >= th0) th1 -= kTwoPi;
    } else {
        if (th1 <= th0) th1 += kTwoPi;
    }

    const double totalSpan = th1 - th0;
    if (std::abs(totalSpan) < 1e-7) {
        outSegments.push_back(arcPt);
        return;
    }

    ToolpathPoint curStart = startPt;
    auto emitCardinal = [&](int k) {
        const double th = static_cast<double>(k) * kHalfPi;
        const int mod = ((k % 4) + 4) % 4;
        const double ux = (mod == 0) ? 1.0 : (mod == 2 ? -1.0 : 0.0);
        const double uy = (mod == 1) ? 1.0 : (mod == 3 ? -1.0 : 0.0);
        const double sx = cx + r * ux;
        const double sy = cy + r * uy;
        if (std::hypot(sx - curStart.x, sy - curStart.y) < 1e-4) {
            return;
        }
        const double t = std::clamp((th - th0) / totalSpan, 0.0, 1.0);
        ToolpathPoint seg = arcPt;
        seg.isArc = true;
        seg.x = sx;
        seg.y = sy;
        seg.z = startPt.z + t * (arcPt.z - startPt.z);
        seg.i = cx - curStart.x;
        seg.j = cy - curStart.y;
        outSegments.push_back(seg);
        curStart = seg;
    };

    if (isCW) {
        const int kStart = static_cast<int>(std::floor((th0 - kAngleEps) / kHalfPi));
        const int kEnd = static_cast<int>(std::ceil((th1 + kAngleEps) / kHalfPi));
        for (int k = kStart; k >= kEnd; --k) {
            emitCardinal(k);
        }
    } else {
        const int kStart = static_cast<int>(std::ceil((th0 + kAngleEps) / kHalfPi));
        const int kEnd = static_cast<int>(std::floor((th1 - kAngleEps) / kHalfPi));
        for (int k = kStart; k <= kEnd; ++k) {
            emitCardinal(k);
        }
    }

    if (outSegments.empty() || std::hypot(arcPt.x - curStart.x, arcPt.y - curStart.y) >= 1e-5) {
        ToolpathPoint finalSeg = arcPt;
        finalSeg.isArc = true;
        finalSeg.i = cx - curStart.x;
        finalSeg.j = cy - curStart.y;
        outSegments.push_back(finalSeg);
    }
}

std::string PostProcessor::generateMultiToolpathGCode(
    const std::vector<cam::Toolpath>& toolpaths,
    const std::string& programName,
    const core::StockMaterial* stock,
    bool addHomeMove
) const {
    if (toolpaths.empty()) return "";

    size_t totalPoints = 0;
    for (const auto& tp : toolpaths) totalPoints += tp.points.size();
    FastStringStream out(std::max(size_t{4096}, totalPoints * 45));
    int lineCounter = m_config.lineNumberIncrement;

    const auto rapidComp = compileTemplate(m_config.rapidFormat);
    const auto feedComp = compileTemplate(m_config.feedFormat);
    const auto arcCWComp = compileTemplate(m_config.arcCWFormat);
    const auto arcCCWComp = compileTemplate(m_config.arcCCWFormat);

    auto makeHelicalTemplate = [](const std::string& fmt) -> std::string {
        if (fmt.empty() || fmt.find("[Z]") != std::string::npos) return fmt;
        const size_t posY = fmt.find("Y[Y]");
        if (posY != std::string::npos) {
            std::string res = fmt;
            res.insert(posY + 4, " Z[Z]");
            return res;
        }
        const size_t posI = fmt.find("I[I]");
        if (posI != std::string::npos) {
            std::string res = fmt;
            res.insert(posI, "Z[Z] ");
            return res;
        }
        return fmt + " Z[Z]";
    };

    const auto helicalArcCWComp = compileTemplate(makeHelicalTemplate(m_config.arcCWFormat));
    const auto helicalArcCCWComp = compileTemplate(makeHelicalTemplate(m_config.arcCCWFormat));

    const auto& firstTp = toolpaths.front();
    const double matX = stock ? stock->width : 0.0;
    const double matY = stock ? stock->height : 0.0;
    const double matZ = stock ? stock->thickness : 0.0;
    const double globalSafeZ = firstTp.safeZ;
    const double homeX = firstTp.homeX;
    const double homeY = firstTp.homeY;
    const double homeZ = firstTp.homeZ;

    // Unit conversion scaling
    double scale = 1.0;
    if (stock) {
        if (stock->unit == core::Unit::Millimeters && m_config.unit == core::Unit::Inches) {
            scale = 1.0 / 25.4;
        } else if (stock->unit == core::Unit::Inches && m_config.unit == core::Unit::Millimeters) {
            scale = 25.4;
        }
    }

    // Determine max cutting depth across all toolpaths
    double minZ = 0.0;
    bool hasPoints = false;
    for (const auto& tp : toolpaths) {
        for (const auto& pt : tp.points) {
            if (!hasPoints || pt.z < minZ) {
                minZ = pt.z;
                hasPoints = true;
            }
        }
    }

    const std::string zZeroStr = (stock && stock->zZero == core::ZZeroPosition::Bottom) ? "Bottom Bed" : "Top Surface";

    auto formatLineTokens = [&](const std::string& line, int toolNum, double rpm, const std::string& desc, double safeZ, double x, double y, double z) {
        std::string s = line;
        auto rep = [&](const std::string& k, const std::string& v) {
            size_t p = 0;
            while ((p = s.find(k, p)) != std::string::npos) {
                s.replace(p, k.length(), v);
                p += v.length();
            }
        };
        const std::string prog = programName.empty() ? "DEGMILL_JOB" : programName;
        rep("[PROGRAM_NAME]", prog);
        rep("[FILENAME]", prog);

        const std::string mX = formatNumber(matX * scale, (m_config.unit == core::Unit::Inches ? 4 : 3));
        rep("[MATERIAL_X]", mX);
        rep("[XSIZE]", mX);

        const std::string mY = formatNumber(matY * scale, (m_config.unit == core::Unit::Inches ? 4 : 3));
        rep("[MATERIAL_Y]", mY);
        rep("[YSIZE]", mY);

        const std::string mZ = formatNumber(matZ * scale, (m_config.unit == core::Unit::Inches ? 4 : 3));
        rep("[MATERIAL_Z]", mZ);
        rep("[ZMATERIAL]", mZ);

        rep("[Z_ZERO_REF]", zZeroStr);
        rep("[MAX_DEPTH]", formatNumber(minZ * scale, m_config.coordDecimals));
        rep("[TOOL_DESCRIPTION]", desc);
        rep("[TOOL_NAME]", desc);
        rep("[TOOLDESC]", desc);
        rep("[SAFE_Z]", formatNumber(safeZ * scale, m_config.coordDecimals));

        const std::string hX = formatNumber(homeX * scale, m_config.coordDecimals);
        rep("[HOME_X]", hX);
        rep("[XH]", hX);

        const std::string hY = formatNumber(homeY * scale, m_config.coordDecimals);
        rep("[HOME_Y]", hY);
        rep("[YH]", hY);

        const std::string hZ = formatNumber(homeZ * scale, m_config.coordDecimals);
        rep("[HOME_Z]", hZ);
        rep("[ZH]", hZ);

        rep("[S]", formatNumber(rpm, 0));
        rep("[T]", std::to_string(toolNum));
        rep("[X]", formatNumber(x * scale, m_config.coordDecimals));
        rep("[Y]", formatNumber(y * scale, m_config.coordDecimals));
        rep("[Z]", formatNumber(z * scale, m_config.coordDecimals));
        return s;
    };

    double initialX = 0.0;
    double initialY = 0.0;
    double initialZ = firstTp.safeZ;
    if (!firstTp.points.empty()) {
        initialX = firstTp.points.front().x;
        initialY = firstTp.points.front().y;
        initialZ = firstTp.points.front().z;
    }

    const std::string firstToolDesc = firstTp.tool.name;

    // 1. Program Header
    bool headerHadSpindle = false;
    bool headerHadMotionMode = false;
    for (const auto& h : m_config.headerLines) {
        if (h.find("G64") != std::string::npos || h.find("G61") != std::string::npos) {
            headerHadMotionMode = true;
        }
    }

    const bool emitConstantVelocity =
        m_config.enableConstantVelocity &&
        m_config.supportsConstantVelocity() &&
        !headerHadMotionMode;
    bool cvEmitted = !emitConstantVelocity;

    for (const auto& h : m_config.headerLines) {
        std::string formatted = formatLineTokens(h, firstTp.tool.toolNumber, firstTp.spindleSpeed, firstToolDesc, firstTp.safeZ, initialX, initialY, initialZ);
        if (formatted.find("M3") != std::string::npos || formatted.find("M03") != std::string::npos) {
            headerHadSpindle = true;
            if (m_config.enableMistCoolant && formatted.find("M7") == std::string::npos) {
                out << "M7\n";
            }
            if (m_config.enableFloodCoolant && formatted.find("M8") == std::string::npos) {
                out << "M8\n";
            }
        }
        out << formatted << "\n";
        if (!cvEmitted && (formatted.find("G17") != std::string::npos || formatted.find("G90") != std::string::npos)) {
            out << "G64\n";
            cvEmitted = true;
        }
        if (formatted.find("M3") != std::string::npos || formatted.find("M03") != std::string::npos) {
            if (m_config.enableSpindleDwell && formatted.find("G4") == std::string::npos && formatted.find("G04") == std::string::npos) {
                if (std::abs(m_config.spindleDwellSeconds - 5.0) < 1e-4 && m_config.name.find("Mach3") != std::string::npos) {
                    out << "G4P5\n";
                } else {
                    out << "G4 P" << formatNumber(m_config.spindleDwellSeconds, 1) << "\n";
                }
            }
        }
    }
    if (!cvEmitted) {
        out << "G64\n";
    }
    if (!headerHadSpindle) {
        if (m_config.enableMistCoolant) out << "M7\n";
        if (m_config.enableFloodCoolant) out << "M8\n";
        if (m_config.enableSpindleDwell) {
            if (std::abs(m_config.spindleDwellSeconds - 5.0) < 1e-4 && m_config.name.find("Mach3") != std::string::npos) {
                out << "G4P5\n";
            } else {
                out << "G4 P" << formatNumber(m_config.spindleDwellSeconds, 1) << "\n";
            }
        }
    }

    int currentToolNum = firstTp.tool.toolNumber;
    double currentRpm = firstTp.spindleSpeed;
    ToolpathPoint lastPt;
    lastPt.x = initialX * scale;
    lastPt.y = initialY * scale;
    lastPt.z = initialZ * scale;

    // 2. Process each toolpath sequentially
    for (size_t tpIdx = 0; tpIdx < toolpaths.size(); ++tpIdx) {
        const auto& tp = toolpaths[tpIdx];
        if (tp.points.empty()) continue;

        const std::string curToolDesc = tp.tool.name;

        // Tool change handling between distinct operations
        if (tpIdx > 0) {
            if (tp.tool.toolNumber != currentToolNum) {
                if (m_config.enableMistCoolant || m_config.enableFloodCoolant) {
                    out << "M9\n";
                }
                if (m_config.enableToolChangePause) {
                    bool tcHasM0 = false;
                    for (const auto& l : m_config.toolChangeLines) {
                        if (l.find("M0") != std::string::npos || l.find("M00") != std::string::npos) {
                            tcHasM0 = true;
                            break;
                        }
                    }
                    if (!tcHasM0) {
                        out << "M0\n";
                    }
                }
                // Different tool: execute tool change sequence
                if (!m_config.toolChangeLines.empty()) {
                    for (const auto& tc : m_config.toolChangeLines) {
                        std::string formattedTc = formatLineTokens(tc, tp.tool.toolNumber, tp.spindleSpeed, curToolDesc, tp.safeZ, tp.points.front().x, tp.points.front().y, tp.points.front().z);
                        if (formattedTc.find("M3") != std::string::npos || formattedTc.find("M03") != std::string::npos) {
                            if (m_config.enableMistCoolant && formattedTc.find("M7") == std::string::npos) {
                                out << "M7\n";
                            }
                            if (m_config.enableFloodCoolant && formattedTc.find("M8") == std::string::npos) {
                                out << "M8\n";
                            }
                        }
                        out << formattedTc << "\n";
                        if (formattedTc.find("M3") != std::string::npos || formattedTc.find("M03") != std::string::npos) {
                            if (m_config.enableSpindleDwell && formattedTc.find("G4") == std::string::npos && formattedTc.find("G04") == std::string::npos) {
                                if (std::abs(m_config.spindleDwellSeconds - 5.0) < 1e-4 && m_config.name.find("Mach3") != std::string::npos) {
                                    out << "G4P5\n";
                                } else {
                                    out << "G4 P" << formatNumber(m_config.spindleDwellSeconds, 1) << "\n";
                                }
                            }
                        }
                    }
                } else {
                    out << "G0 Z" << formatNumber(tp.safeZ * scale, m_config.coordDecimals) << "\n";
                    out << "M5\n";
                    out << "T" << tp.tool.toolNumber << " M6\n";
                    out << "G43 H" << tp.tool.toolNumber << "\n";
                    if (m_config.enableMistCoolant) out << "M7\n";
                    if (m_config.enableFloodCoolant) out << "M8\n";
                    out << "M3 S" << formatNumber(tp.spindleSpeed, 0) << "\n";
                    if (m_config.enableSpindleDwell) {
                        if (std::abs(m_config.spindleDwellSeconds - 5.0) < 1e-4 && m_config.name.find("Mach3") != std::string::npos) {
                            out << "G4P5\n";
                        } else {
                            out << "G4 P" << formatNumber(m_config.spindleDwellSeconds, 1) << "\n";
                        }
                    }
                }
                currentToolNum = tp.tool.toolNumber;
                currentRpm = tp.spindleSpeed;
            } else {
                // Same tool: verify spindle speed update if changed
                if (std::abs(tp.spindleSpeed - currentRpm) > 1.0) {
                    out << "S" << formatNumber(tp.spindleSpeed, 0) << "\n";
                    currentRpm = tp.spindleSpeed;
                }
                // Transition retract to Safe Z
                out << "G0 Z" << formatNumber(tp.safeZ * scale, m_config.coordDecimals) << "\n";
            }
        }

        // Motion blocks of current toolpath
        std::vector<ToolpathPoint> expandedPts;
        for (const auto& rawPt : tp.points) {
            ToolpathPoint basePt = rawPt;
            if (std::abs(scale - 1.0) > 1e-9) {
                basePt.x *= scale;
                basePt.y *= scale;
                basePt.z *= scale;
                basePt.i *= scale;
                basePt.j *= scale;
                basePt.feedRate *= scale;
            }

            expandedPts.clear();
            if (basePt.motion == MotionType::ArcCW || basePt.motion == MotionType::ArcCCW) {
                splitArcAtCardinalAxes(lastPt, basePt, expandedPts);
            } else {
                expandedPts.push_back(basePt);
            }

            for (const auto& pt : expandedPts) {
                if ((pt.motion == MotionType::ArcCW || pt.motion == MotionType::ArcCCW) &&
                    (!m_config.supportsArcs || m_config.arcCWFormat.empty())) {
                    const double cx = lastPt.x + pt.i;
                    const double cy = lastPt.y + pt.j;
                    const double r = std::hypot(pt.i, pt.j);
                    double th0 = std::atan2(lastPt.y - cy, lastPt.x - cx);
                    double th1 = std::atan2(pt.y - cy, pt.x - cx);
                    const bool isCW = (pt.motion == MotionType::ArcCW);
                    if (isCW) {
                        while (th1 > th0) th1 -= 2.0 * std::numbers::pi;
                    } else {
                        while (th1 < th0) th1 += 2.0 * std::numbers::pi;
                    }
                    const double arcLen = r * std::abs(th1 - th0);
                    const double stepLen = (m_config.unit == core::Unit::Inches) ? 0.02 : 0.5;
                    const int steps = std::max(4, static_cast<int>(std::ceil(arcLen / stepLen)));
                    for (int s = 1; s <= steps; ++s) {
                        const double frac = static_cast<double>(s) / steps;
                        const double th = th0 + frac * (th1 - th0);
                        ToolpathPoint chordPt = pt;
                        chordPt.motion = MotionType::LinearFeed;
                        chordPt.x = cx + r * std::cos(th);
                        chordPt.y = cy + r * std::sin(th);
                        chordPt.z = lastPt.z + frac * (pt.z - lastPt.z);
                        appendCompiledTemplate(out.buffer, feedComp, chordPt, lineCounter, currentRpm, currentToolNum, m_config.coordDecimals, m_config.feedDecimals);
                        out.buffer.push_back('\n');
                        lineCounter += m_config.lineNumberIncrement;
                        lastPt = chordPt;
                    }
                } else {
                    switch (pt.motion) {
                        case MotionType::Rapid:
                            appendCompiledTemplate(out.buffer, rapidComp, pt, lineCounter, currentRpm, currentToolNum, m_config.coordDecimals, m_config.feedDecimals);
                            break;
                        case MotionType::LinearFeed:
                            appendCompiledTemplate(out.buffer, feedComp, pt, lineCounter, currentRpm, currentToolNum, m_config.coordDecimals, m_config.feedDecimals);
                            break;
                        case MotionType::ArcCW: {
                            const bool isHelical = std::abs(pt.z - lastPt.z) > 1e-4;
                            appendCompiledTemplate(out.buffer, isHelical ? helicalArcCWComp : arcCWComp, pt, lineCounter, currentRpm, currentToolNum, m_config.coordDecimals, m_config.feedDecimals);
                            break;
                        }
                        case MotionType::ArcCCW: {
                            const bool isHelical = std::abs(pt.z - lastPt.z) > 1e-4;
                            appendCompiledTemplate(out.buffer, isHelical ? helicalArcCCWComp : arcCCWComp, pt, lineCounter, currentRpm, currentToolNum, m_config.coordDecimals, m_config.feedDecimals);
                            break;
                        }
                        default:
                            appendCompiledTemplate(out.buffer, feedComp, pt, lineCounter, currentRpm, currentToolNum, m_config.coordDecimals, m_config.feedDecimals);
                            break;
                    }
                    out.buffer.push_back('\n');
                    lineCounter += m_config.lineNumberIncrement;
                    lastPt = pt;
                }
            }
        }
    }

    // 3. Optional final Home Move
    const auto& lastTp = toolpaths.back();
    const std::string lastToolDesc = lastTp.tool.name;

    if (addHomeMove) {
        if (std::abs(lastPt.z - homeZ * scale) > 1e-4) {
            out << "G0 Z" << formatNumber(homeZ * scale, m_config.coordDecimals) << "\n";
        }
        if (std::abs(lastPt.x - homeX * scale) > 1e-4 || std::abs(lastPt.y - homeY * scale) > 1e-4) {
            out << "G0 X" << formatNumber(homeX * scale, m_config.coordDecimals) << " Y" << formatNumber(homeY * scale, m_config.coordDecimals) << "\n";
        }
    }

    // 4. Program Footer
    bool footerHadM9 = false;
    for (const auto& f : m_config.footerLines) {
        std::string formattedF = formatLineTokens(f, currentToolNum, currentRpm, lastToolDesc, globalSafeZ, homeX, homeY, homeZ);
        if ((m_config.enableMistCoolant || m_config.enableFloodCoolant) &&
            (formattedF.find("M30") != std::string::npos || formattedF.find("M2") != std::string::npos || formattedF.find("M02") != std::string::npos)) {
            if (!footerHadM9) {
                out << "M9\n";
                footerHadM9 = true;
            }
        }
        out << formattedF << "\n";
        if (formattedF.find("M9") != std::string::npos || formattedF.find("M09") != std::string::npos) {
            footerHadM9 = true;
        }
    }
    if ((m_config.enableMistCoolant || m_config.enableFloodCoolant) && !footerHadM9) {
        out << "M9\n";
    }

    return out.str();
}

bool PostProcessor::exportToFile(
    const std::string& filePath,
    const std::vector<ToolpathPoint>& toolpath,
    const std::string& programName,
    const core::StockMaterial* stock
) const {
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << generateGCode(toolpath, programName, 5.0, 0.0, 0.0, 20.0, 1, 18000.0, stock);
    return true;
}

bool PostProcessor::exportMultiToolpathToFile(
    const std::string& filePath,
    const std::vector<cam::Toolpath>& toolpaths,
    const std::string& programName,
    const core::StockMaterial* stock,
    bool addHomeMove
) const {
    std::ofstream file(filePath);
    if (!file.is_open()) return false;
    file << generateMultiToolpathGCode(toolpaths, programName, stock, addHomeMove);
    return true;
}

bool PostProcessor::exportMultipleFiles(
    const std::string& directoryPath,
    const std::vector<cam::Toolpath>& toolpaths,
    const std::string& baseFileName,
    const core::StockMaterial* stock,
    bool appendDetails,
    bool addHomeMove,
    std::vector<std::string>* writtenFilePaths
) const {
    if (toolpaths.empty()) return false;

    std::filesystem::path dir(directoryPath);
    std::error_code ec;
    if (!std::filesystem::exists(dir, ec)) {
        std::filesystem::create_directories(dir, ec);
    }

    auto sanitize = [](std::string s) {
        for (char& c : s) {
            if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '\"' || c == '<' || c == '>' || c == '|') {
                c = '_';
            }
        }
        return s;
    };

    const std::string cleanBase = sanitize(baseFileName.empty() ? "DEGMILL_JOB" : baseFileName);

    for (size_t i = 0; i < toolpaths.size(); ++i) {
        const auto& tp = toolpaths[i];
        std::string fname = cleanBase;
        if (toolpaths.size() > 1) {
            fname += "_" + std::to_string(i + 1);
        }
        fname += "_" + sanitize(tp.name);
        if (appendDetails) {
            const std::string tdesc = tp.tool.name;
            if (!tdesc.empty()) {
                fname += "_" + sanitize(tdesc);
            }
        }
        fname += m_config.fileExtension;

        std::filesystem::path fullPath = dir / fname;
        std::vector<cam::Toolpath> singleTpList = {tp};
        std::string gcode = generateMultiToolpathGCode(singleTpList, fname, stock, addHomeMove);

        std::ofstream file(fullPath.string());
        if (!file.is_open()) return false;
        file << gcode;
        file.close();

        if (writtenFilePaths) {
            writtenFilePaths->push_back(fullPath.string());
        }
    }

    return true;
}

} // namespace degmill::postp
