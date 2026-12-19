// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <string>
#include <vector>
#include <cmath>
#include <nlohmann/json.hpp>
#include "core/Types.hpp"
#include "db/ToolDatabase.hpp"
#include "postp/PostProcessor.hpp"

namespace degmill::cam {

enum class ToolpathStrategy {
    Profile2D,
    Pocket2D,
    VCarve,
    Drilling,
    Relief3D,
    FeatureMachining,
    ZLevelRoughing,
    Roundover2D,
    Halftone
};

inline const char* strategyToString(ToolpathStrategy s) noexcept {
    switch (s) {
        case ToolpathStrategy::Profile2D:        return "Profile2D";
        case ToolpathStrategy::Pocket2D:         return "Pocket2D";
        case ToolpathStrategy::VCarve:           return "VCarve";
        case ToolpathStrategy::Drilling:         return "Drilling";
        case ToolpathStrategy::Relief3D:         return "Relief3D";
        case ToolpathStrategy::FeatureMachining: return "FeatureMachining";
        case ToolpathStrategy::ZLevelRoughing:   return "ZLevelRoughing";
        case ToolpathStrategy::Roundover2D:      return "Roundover2D";
        case ToolpathStrategy::Halftone:         return "Halftone";
    }
    return "Profile2D";
}

inline ToolpathStrategy stringToStrategy(const std::string& str) noexcept {
    if (str == "Pocket2D")         return ToolpathStrategy::Pocket2D;
    if (str == "VCarve")           return ToolpathStrategy::VCarve;
    if (str == "Drilling")         return ToolpathStrategy::Drilling;
    if (str == "Relief3D")         return ToolpathStrategy::Relief3D;
    if (str == "FeatureMachining") return ToolpathStrategy::FeatureMachining;
    if (str == "ZLevelRoughing")   return ToolpathStrategy::ZLevelRoughing;
    if (str == "Roundover2D")      return ToolpathStrategy::Roundover2D;
    if (str == "Halftone")         return ToolpathStrategy::Halftone;
    return ToolpathStrategy::Profile2D;
}

inline const char* strategyDisplayName(ToolpathStrategy s) noexcept {
    switch (s) {
        case ToolpathStrategy::Profile2D:        return "2D Profile";
        case ToolpathStrategy::Pocket2D:         return "2D Pocket";
        case ToolpathStrategy::VCarve:           return "V-Carve (3D)";
        case ToolpathStrategy::Drilling:         return "Drilling";
        case ToolpathStrategy::Relief3D:         return "3D Relief Machining";
        case ToolpathStrategy::FeatureMachining: return "3D Feature Machining";
        case ToolpathStrategy::ZLevelRoughing:   return "Z-Level Roughing";
        case ToolpathStrategy::Roundover2D:      return "2D Edge Roundover / Moulding";
        case ToolpathStrategy::Halftone:         return "CNC Halftone";
    }
    return "Profile";
}

[[nodiscard]] constexpr bool is3DStrategy(ToolpathStrategy s) noexcept {
    return s == ToolpathStrategy::Relief3D ||
           s == ToolpathStrategy::ZLevelRoughing ||
           s == ToolpathStrategy::FeatureMachining;
}

struct Toolpath {
    int id{0};
    std::string name{"Profile 1"};
    ToolpathStrategy strategy{ToolpathStrategy::Profile2D};
    bool visible{true};
    bool visible2dCenter{true};
    bool visible2dFootprint{false};
    bool visible3d{true};
    std::string colorHex{"#750000"};

    // Self-contained snapshot of cutting tool
    db::ToolDefinition tool;

    // Cutting parameters
    double startDepth{0.0};
    double targetDepth{-5.0};
    double safeZ{5.0};
    double stepdown{3.0};
    double stepover{2.4};
    double feedRate{2400.0};
    double plungeRate{600.0};
    double spindleSpeed{18000.0};
    double tolerance{0.01};

    // Calculation status
    bool isCalculated{true}; // true: points ready; false: pending calculate later
    bool isOutdated{false};  // true: source vectors or relief changed after last calculation
    bool isLegacyReference{false}; // true: read-only legacy .art reference (never plotted/exported)
    std::string legacyMetadataJson{""}; // Extracted legacy parameters and vector-link status JSON

    // Home / Safe Z
    double homeX{0.0};
    double homeY{0.0};
    double homeZ{10.0};

    // Final Pass (CAD/CAM standard)
    bool hasFinalPass{false};
    double finalPassThickness{0.0};
    double finalPassAllowance{0.0};
    double finalPassFeedRate{0.0};

    // Extra strategy parameters (e.g. tabs, direction, offsets) serialized as JSON
    std::string extraParamsJson{""};

    // Associated source vectors: list of (layerIndex, polylineIndex)
    std::vector<std::pair<size_t, size_t>> sourceVectorRefs;

    // 3D trajectory sequence
    std::vector<postp::ToolpathPoint> points;

    [[nodiscard]] double totalCutLength() const noexcept {
        double len = 0.0;
        if (points.size() < 2) return len;
        for (size_t i = 1; i < points.size(); ++i) {
            if (points[i].motion != postp::MotionType::Rapid) {
                double dx = points[i].x - points[i - 1].x;
                double dy = points[i].y - points[i - 1].y;
                double dz = points[i].z - points[i - 1].z;
                len += std::sqrt(dx * dx + dy * dy + dz * dz);
            }
        }
        return len;
    }

    [[nodiscard]] double totalRapidLength() const noexcept {
        double len = 0.0;
        if (points.size() < 2) return len;
        for (size_t i = 1; i < points.size(); ++i) {
            if (points[i].motion == postp::MotionType::Rapid) {
                double dx = points[i].x - points[i - 1].x;
                double dy = points[i].y - points[i - 1].y;
                double dz = points[i].z - points[i - 1].z;
                len += std::sqrt(dx * dx + dy * dy + dz * dz);
            }
        }
        return len;
    }

    [[nodiscard]] double estimatedTimeMinutes() const noexcept {
        double minutes = 0.0;
        if (points.size() < 2) return minutes;
        const double rapidRate = 5000.0; // mm/min default rapid speed

        for (size_t i = 1; i < points.size(); ++i) {
            double dx = points[i].x - points[i - 1].x;
            double dy = points[i].y - points[i - 1].y;
            double dz = points[i].z - points[i - 1].z;
            double dist = std::sqrt(dx * dx + dy * dy + dz * dz);

            if (points[i].motion == postp::MotionType::Rapid) {
                minutes += dist / rapidRate;
            } else {
                double rate = (points[i].feedRate > 0.0) ? points[i].feedRate : feedRate;
                if (rate > 0.0) {
                    minutes += dist / rate;
                }
            }
        }
        return minutes;
    }

    [[nodiscard]] nlohmann::json toJson() const {
        nlohmann::json j;
        j["id"] = id;
        j["name"] = name;
        j["strategy"] = strategyToString(strategy);
        j["visible"] = visible;
        j["visible_2d_center"] = visible2dCenter;
        j["visible_2d_footprint"] = visible2dFootprint;
        j["visible_3d"] = visible3d;
        j["color"] = colorHex;

        // Tool snapshot
        nlohmann::json t;
        t["id"] = tool.id;
        t["name"] = tool.name;
        t["type"] = static_cast<int>(tool.type);
        t["diameter"] = tool.diameter;
        t["stepdown"] = tool.stepdown;
        t["stepover"] = tool.stepover;
        t["feed_rate"] = tool.feedRate;
        t["plunge_rate"] = tool.plungeRate;
        t["spindle_speed"] = tool.spindleSpeed;
        t["v_angle"] = tool.vAngle;
        t["corner_radius"] = tool.cornerRadius;
        t["tool_number"] = tool.toolNumber;
        t["material"] = tool.material;
        t["notes"] = tool.notes;
        t["group_name"] = tool.groupName;
        t["flute_length"] = tool.fluteLength;
        t["stickout_length"] = tool.stickoutLength;
        t["holder_diameter"] = tool.holderDiameter;
        t["tip_diameter"] = tool.tipDiameter;
        t["cut_height"] = tool.cutHeight;
        if (!tool.formProfile.empty()) {
            t["form_profile"] = tool.formProfileToJson();
        }
        j["tool"] = t;

        // Cut parameters
        j["start_depth"] = startDepth;
        j["target_depth"] = targetDepth;
        j["safe_z"] = safeZ;
        j["stepdown"] = stepdown;
        j["stepover"] = stepover;
        j["feed_rate"] = feedRate;
        j["plunge_rate"] = plungeRate;
        j["spindle_speed"] = spindleSpeed;
        j["tolerance"] = tolerance;
        j["is_calculated"] = isCalculated;
        j["is_outdated"] = isOutdated;
        if (isLegacyReference) {
            j["is_legacy_reference"] = true;
        }
        if (!legacyMetadataJson.empty()) {
            j["legacy_metadata"] = legacyMetadataJson;
        }
        j["home_x"] = homeX;
        j["home_y"] = homeY;
        j["home_z"] = homeZ;
        j["has_final_pass"] = hasFinalPass;
        j["final_pass_thickness"] = finalPassThickness;
        j["final_pass_allowance"] = finalPassAllowance;
        j["final_pass_feed_rate"] = finalPassFeedRate;
        j["extra_params"] = extraParamsJson;

        // Source Vector References
        nlohmann::json vecArray = nlohmann::json::array();
        for (const auto& ref : sourceVectorRefs) {
            vecArray.push_back({ref.first, ref.second});
        }
        j["source_vector_refs"] = vecArray;

        // Points
        nlohmann::json ptArray = nlohmann::json::array();
        for (const auto& pt : points) {
            nlohmann::json pj;
            pj["m"] = static_cast<int>(pt.motion);
            pj["x"] = pt.x;
            pj["y"] = pt.y;
            pj["z"] = pt.z;
            if (pt.isArc) {
                pj["arc"] = true;
                pj["i"] = pt.i;
                pj["j"] = pt.j;
            }
            if (pt.feedRate > 0.0) {
                pj["f"] = pt.feedRate;
            }
            ptArray.push_back(pj);
        }
        j["points"] = ptArray;

        return j;
    }

    static Toolpath fromJson(const nlohmann::json& j) {
        Toolpath tp;
        tp.id = j.value("id", 0);
        tp.name = j.value("name", "Toolpath");
        tp.strategy = stringToStrategy(j.value("strategy", "Profile2D"));
        tp.visible = j.value("visible", true);
        tp.visible3d = j.value("visible_3d", tp.visible);
        tp.visible = tp.visible3d;
        const bool default2d = !is3DStrategy(tp.strategy);
        tp.visible2dCenter = j.value("visible_2d_center", default2d);
        tp.visible2dFootprint = j.value("visible_2d_footprint", false);
        if (!default2d) {
            tp.visible2dCenter = false;
            tp.visible2dFootprint = false;
        }
        tp.colorHex = j.value("color", "#750000");

        if (j.contains("tool") && j["tool"].is_object()) {
            const auto& t = j["tool"];
            tp.tool.id = t.value("id", 0);
            tp.tool.name = t.value("name", "Tool");
            int typeInt = t.value("type", 0);
            if (typeInt >= 0 && typeInt <= 8) {
                tp.tool.type = static_cast<db::ToolType>(typeInt);
            }
            tp.tool.diameter = t.value("diameter", 6.0);
            tp.tool.stepdown = t.value("stepdown", 3.0);
            tp.tool.stepover = t.value("stepover", 2.4);
            tp.tool.feedRate = t.value("feed_rate", 2400.0);
            tp.tool.plungeRate = t.value("plunge_rate", 600.0);
            tp.tool.spindleSpeed = t.value("spindle_speed", 18000.0);
            tp.tool.vAngle = t.value("v_angle", 60.0);
            tp.tool.cornerRadius = t.value("corner_radius", 0.0);
            tp.tool.toolNumber = t.value("tool_number", 1);
            tp.tool.material = t.value("material", "Carbide");
            tp.tool.notes = t.value("notes", "");
            tp.tool.groupName = t.value("group_name", "");
            tp.tool.fluteLength = t.value("flute_length", 0.0);
            tp.tool.stickoutLength = t.value("stickout_length", 0.0);
            tp.tool.holderDiameter = t.value("holder_diameter", 0.0);
            tp.tool.tipDiameter = t.value("tip_diameter", 0.0);
            tp.tool.cutHeight = t.value("cut_height", 0.0);
            if (t.contains("form_profile") && t["form_profile"].is_string()) {
                tp.tool.setFormProfileFromJson(t["form_profile"].get<std::string>());
            }
        }

        tp.startDepth = j.value("start_depth", 0.0);
        tp.targetDepth = j.value("target_depth", -5.0);
        tp.safeZ = j.value("safe_z", 5.0);
        tp.stepdown = j.value("stepdown", 3.0);
        tp.stepover = j.value("stepover", 2.4);
        tp.feedRate = j.value("feed_rate", 2400.0);
        tp.plungeRate = j.value("plunge_rate", 600.0);
        tp.spindleSpeed = j.value("spindle_speed", 18000.0);
        tp.tolerance = j.value("tolerance", 0.01);
        tp.isCalculated = j.value("is_calculated", true);
        tp.isOutdated = j.value("is_outdated", false);
        tp.isLegacyReference = j.value("is_legacy_reference", false);
        tp.legacyMetadataJson = j.value("legacy_metadata", "");
        tp.homeX = j.value("home_x", 0.0);
        tp.homeY = j.value("home_y", 0.0);
        tp.homeZ = j.value("home_z", 10.0);
        tp.hasFinalPass = j.value("has_final_pass", false);
        tp.finalPassThickness = j.value("final_pass_thickness", 0.0);
        tp.finalPassAllowance = j.value("final_pass_allowance", 0.0);
        tp.finalPassFeedRate = j.value("final_pass_feed_rate", 0.0);
        tp.extraParamsJson = j.value("extra_params", "");

        if (j.contains("source_vector_refs") && j["source_vector_refs"].is_array()) {
            for (const auto& v : j["source_vector_refs"]) {
                if (v.is_array() && v.size() >= 2) {
                    tp.sourceVectorRefs.emplace_back(v[0].get<size_t>(), v[1].get<size_t>());
                }
            }
        }

        if (j.contains("points") && j["points"].is_array()) {
            for (const auto& pj : j["points"]) {
                postp::ToolpathPoint pt;
                pt.motion = static_cast<postp::MotionType>(pj.value("m", 1));
                pt.x = pj.value("x", 0.0);
                pt.y = pj.value("y", 0.0);
                pt.z = pj.value("z", 0.0);
                if (pj.value("arc", false)) {
                    pt.isArc = true;
                    pt.i = pj.value("i", 0.0);
                    pt.j = pj.value("j", 0.0);
                }
                pt.feedRate = pj.value("f", tp.feedRate);
                tp.points.push_back(pt);
            }
        }

        return tp;
    }
};

struct ToolpathSafetyReport {
    int rapidGougeCount{0};
    int depthViolationCount{0};
    std::string summary;

    [[nodiscard]] bool passed() const noexcept {
        return rapidGougeCount == 0 && depthViolationCount == 0;
    }
};

[[nodiscard]] inline ToolpathSafetyReport auditToolpathSafety(
    const Toolpath& tp,
    const core::StockMaterial& stock,
    double tolerance = 0.05
) {
    ToolpathSafetyReport report;
    if (!tp.isCalculated || tp.points.empty()) {
        return report;
    }

    const double thickness = (stock.thickness > 0.0) ? stock.thickness : 15.0;
    const double zTop = (stock.zZero == core::ZZeroPosition::Bottom) ? thickness : 0.0;
    const double zBottom = (stock.zZero == core::ZZeroPosition::Bottom) ? 0.0 : -thickness;

    for (size_t i = 0; i < tp.points.size(); ++i) {
        const auto& pt = tp.points[i];
        if (pt.z < zBottom - tolerance) {
            report.depthViolationCount++;
            if (report.summary.empty()) {
                report.summary = "Point cuts below stock bottom Z (" +
                                 std::to_string(pt.z) + " < " + std::to_string(zBottom) + " mm).";
            }
        }
        if (i > 0 && pt.motion == postp::MotionType::Rapid) {
            const auto& prev = tp.points[i - 1];
            const double dxy2 = (pt.x - prev.x) * (pt.x - prev.x) + (pt.y - prev.y) * (pt.y - prev.y);
            const bool isLateral = dxy2 > 0.01;
            const bool isPlungingDown = pt.z < prev.z - tolerance;
            if ((isPlungingDown && pt.z < zTop - tolerance) ||
                (isLateral && (pt.z < zTop - tolerance || prev.z < zTop - tolerance))) {
                report.rapidGougeCount++;
                if (report.summary.empty()) {
                    report.summary = "Rapid move drops below material surface Z (" +
                                     std::to_string(zTop) + " mm).";
                }
            }
        }
    }
    return report;
}

} // namespace degmill::cam
