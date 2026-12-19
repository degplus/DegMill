// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <string>
#include <vector>
#include <optional>
#include <memory>
#include <utility>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <sqlite3.h>

namespace degmill::db {

enum class ToolType {
    EndMill,
    BallNose,
    VBit,
    Engraving,
    BullNose,
    Drill,
    TaperedBallNose,
    Roundover,
    FormTool
};

struct FormProfileNode {
    double r{0.0};     // Radial distance from tool axis (mm, >= 0)
    double z{0.0};     // Height above tool bottom tip (mm, >= 0)
    double bulge{0.0}; // Outgoing arc bulge in (r, z) plane: tan(sweep / 4)
};

struct ToolDefinition {
    int id{0};
    std::string name{"End Mill 6mm"};
    ToolType type{ToolType::EndMill};
    double diameter{6.0};       // mm
    double stepdown{3.0};       // mm per pass (depth of cut)
    double stepover{2.4};       // mm lateral stepover (40% default)
    double feedRate{2400.0};    // mm/min
    double plungeRate{600.0};   // mm/min
    double spindleSpeed{18000}; // RPM
    double vAngle{60.0};        // degrees (for V-Bit / Engraver)
    double cornerRadius{0.0};   // mm (for Bull Nose / Toric)
    int toolNumber{1};          // CNC tool index
    std::string material{"Carbide"};
    std::string notes{""};
    std::string groupName{""};

    // Physical assembly dimensions (Optional, 0.0 = automatic calculation)
    double fluteLength{0.0};    // mm (cutting edge length; 0.0 = auto)
    double stickoutLength{0.0}; // mm (free overhang length from collet; 0.0 = auto)
    double holderDiameter{0.0}; // mm (spindle collet nut outer diameter; 0.0 = ER20 34mm)

    // Specialized geometry for Roundover / Edge Moulding & Custom Form tools
    double tipDiameter{0.0};    // mm (flat bottom pilot/tip diameter d_tip)
    double cutHeight{0.0};      // mm (useful vertical profile cutting height H)
    std::vector<FormProfileNode> formProfile; // Right half-profile (r, z) nodes bottom-to-top

    [[nodiscard]] double effectiveTipDiameter() const noexcept {
        if (type == ToolType::VBit || type == ToolType::Engraving) {
            if (tipDiameter > 0.0) {
                return std::clamp(tipDiameter, 0.0, std::max(0.0, diameter));
            }
            // Legacy Engraving entries store tip radius in cornerRadius (e.g. 0.1 -> 0.2mm tip)
            if (type == ToolType::Engraving && cornerRadius > 0.0) {
                return std::clamp(2.0 * cornerRadius, 0.0, std::max(0.0, diameter));
            }
            return 0.0;
        }
        return std::max(0.0, tipDiameter);
    }

    [[nodiscard]] double effectiveVConeHeight() const noexcept {
        if (type != ToolType::VBit && type != ToolType::Engraving) {
            return effectiveFluteLength();
        }
        const double ang = std::clamp((vAngle > 0.0) ? vAngle : 60.0, 1.0, 179.0);
        const double tanHalf = std::max(1e-4, std::tan((ang * 0.5) * (std::numbers::pi / 180.0)));
        const double radialSpan = std::max(0.0, (diameter - effectiveTipDiameter()) * 0.5);
        return radialSpan / tanHalf;
    }

    [[nodiscard]] double effectiveOuterDiameter() const noexcept {
        if (type == ToolType::FormTool && !formProfile.empty()) {
            double maxR = 0.0;
            for (const auto& n : formProfile) {
                if (n.r > maxR) maxR = n.r;
            }
            if (maxR > 0.0) return 2.0 * maxR;
        }
        if (type == ToolType::Roundover && cornerRadius > 0.0) {
            return std::max(0.0, tipDiameter) + 2.0 * cornerRadius;
        }
        return diameter;
    }

    [[nodiscard]] double effectiveAutoProfileDepth() const noexcept {
        if (type == ToolType::Roundover && cornerRadius > 0.0) {
            return cornerRadius;
        }
        if (cutHeight > 0.0) {
            return cutHeight;
        }
        if (type == ToolType::FormTool && !formProfile.empty()) {
            double maxZ = 0.0;
            for (const auto& n : formProfile) {
                if (n.z > maxZ) maxZ = n.z;
            }
            if (maxZ > 0.0) return maxZ;
        }
        if (cornerRadius > 0.0) {
            return cornerRadius;
        }
        return effectiveOuterDiameter() * 0.5;
    }

    [[nodiscard]] std::string formProfileToJson() const;
    bool setFormProfileFromJson(const std::string& jsonStr);
    [[nodiscard]] std::vector<std::pair<double, double>> sampleFormProfile(double maxChordErr = 0.02) const;
    [[nodiscard]] double evaluateFormProfileZ(double r) const;

    [[nodiscard]] double effectiveFluteLength() const noexcept {
        if (fluteLength > 0.0) return fluteLength;
        return std::max(12.0, std::max(stepdown * 2.5, diameter * 2.5));
    }

    [[nodiscard]] double effectiveStickoutLength() const noexcept {
        if (stickoutLength > 0.0) return stickoutLength;
        return std::max(35.0, effectiveFluteLength() + 15.0);
    }

    [[nodiscard]] double effectiveHolderDiameter() const noexcept {
        if (holderDiameter > 0.0) return holderDiameter;
        // Canonical industrial standard for ER20 collet nut is 34.0 mm
        return std::max(34.0, diameter * 3.5);
    }

    [[nodiscard]] double stepoverPercent() const noexcept {
        return diameter > 0.0 ? (stepover / diameter) * 100.0 : 0.0;
    }

    void setStepoverFromPercent(double pct) noexcept {
        stepover = (diameter * pct) / 100.0;
    }
};

class ToolDatabase {
public:
    ToolDatabase();
    explicit ToolDatabase(const std::string& dbPath);
    ~ToolDatabase();

    bool open(const std::string& dbPath);
    void close();
    [[nodiscard]] bool isOpen() const noexcept { return m_db != nullptr; }

    bool initializeSchema();
    bool populateDefaultTools();

    // CRUD Operations
    int addTool(const ToolDefinition& tool);
    bool updateTool(const ToolDefinition& tool);
    bool deleteTool(int toolId);
    [[nodiscard]] std::optional<ToolDefinition> getToolById(int toolId) const;
    [[nodiscard]] std::vector<ToolDefinition> getAllTools() const;
    [[nodiscard]] std::vector<ToolDefinition> getToolsByType(ToolType type) const;
    [[nodiscard]] std::vector<std::string> getCustomGroups() const;
    [[nodiscard]] std::vector<ToolDefinition> getToolsByGroup(const std::string& group) const;
    bool addGroup(const std::string& groupName);
    bool deleteGroup(const std::string& groupName, bool deleteTools = true);

    // Serialization
    [[nodiscard]] std::string exportToJson() const;
    bool importFromJson(const std::string& jsonStr);

    [[nodiscard]] std::string errorMessage() const noexcept { return m_lastError; }

private:
    sqlite3* m_db{nullptr};
    std::string m_dbPath;
    mutable std::string m_lastError;
};

} // namespace degmill::db
