// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ToolDatabase.hpp"
#include <iostream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <nlohmann/json.hpp>

namespace degmill::db {

static int typeToInt(ToolType type) {
    return static_cast<int>(type);
}

static ToolType intToType(int val) {
    if (val >= 0 && val <= 8) return static_cast<ToolType>(val);
    return ToolType::EndMill;
}

std::string ToolDefinition::formProfileToJson() const {
    if (formProfile.empty()) return {};
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& n : formProfile) {
        nlohmann::json jn;
        jn["r"] = n.r;
        jn["z"] = n.z;
        if (std::abs(n.bulge) > 1e-9) {
            jn["b"] = n.bulge;
        }
        arr.push_back(std::move(jn));
    }
    return arr.dump();
}

bool ToolDefinition::setFormProfileFromJson(const std::string& jsonStr) {
    formProfile.clear();
    if (jsonStr.empty()) return true;
    try {
        auto parsed = nlohmann::json::parse(jsonStr);
        if (!parsed.is_array()) return false;
        formProfile.reserve(parsed.size());
        for (const auto& item : parsed) {
            if (!item.is_object()) continue;
            FormProfileNode n;
            n.r = item.value("r", 0.0);
            n.z = item.value("z", 0.0);
            n.bulge = item.value("b", 0.0);
            formProfile.push_back(n);
        }
        return !formProfile.empty();
    } catch (...) {
        formProfile.clear();
        return false;
    }
}

std::vector<std::pair<double, double>> ToolDefinition::sampleFormProfile(double maxChordErr) const {
    std::vector<std::pair<double, double>> pts;
    if (formProfile.empty()) return pts;

    const double errTol = std::max(0.002, maxChordErr);
    pts.emplace_back(formProfile.front().r, formProfile.front().z);

    for (size_t i = 0; i + 1 < formProfile.size(); ++i) {
        const auto& a = formProfile[i];
        const auto& b = formProfile[i + 1];
        const double dr = b.r - a.r;
        const double dz = b.z - a.z;
        const double chord = std::hypot(dr, dz);
        if (chord <= 1e-9) continue;

        if (std::abs(a.bulge) <= 1e-6) {
            pts.emplace_back(b.r, b.z);
            continue;
        }

        const double theta = 4.0 * std::atan(a.bulge);
        const double halfSin = std::sin(theta * 0.5);
        const double halfTan = std::tan(theta * 0.5);
        if (std::abs(halfSin) <= 1e-6 || std::abs(halfTan) <= 1e-6) {
            pts.emplace_back(b.r, b.z);
            continue;
        }

        const double radius = std::abs(chord / (2.0 * halfSin));
        const double midR = 0.5 * (a.r + b.r);
        const double midZ = 0.5 * (a.z + b.z);
        const double perpR = -dz / chord;
        const double perpZ = dr / chord;
        const double distCenter = (chord * 0.5) / halfTan;
        const double cR = midR + perpR * distCenter;
        const double cZ = midZ + perpZ * distCenter;

        const double cosArg = std::clamp(1.0 - errTol / std::max(radius, 0.1), -1.0, 1.0);
        const double maxStepAng = std::max(0.04, 2.0 * std::acos(cosArg));
        const int nSteps = std::clamp(static_cast<int>(std::ceil(std::abs(theta) / maxStepAng)), 4, 64);
        const double ang0 = std::atan2(a.z - cZ, a.r - cR);

        for (int s = 1; s < nSteps; ++s) {
            const double ang = ang0 + theta * (static_cast<double>(s) / nSteps);
            pts.emplace_back(cR + radius * std::cos(ang), cZ + radius * std::sin(ang));
        }
        pts.emplace_back(b.r, b.z);
    }
    return pts;
}

double ToolDefinition::evaluateFormProfileZ(double r) const {
    if (formProfile.size() < 2) return 1e9;
    const double tipR = std::max(0.0, tipDiameter * 0.5);
    const double outerR = effectiveOuterDiameter() * 0.5;
    if (r <= tipR + 1e-6) return 0.0;
    if (r > outerR + 1e-6) return 1e9;

    const auto pts = sampleFormProfile(0.015);
    if (pts.size() < 2) return 1e9;

    double bestZ = 1e9;
    bool hit = false;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const double r0 = pts[i].first;
        const double z0 = pts[i].second;
        const double r1 = pts[i + 1].first;
        const double z1 = pts[i + 1].second;
        const double lo = std::min(r0, r1) - 1e-6;
        const double hi = std::max(r0, r1) + 1e-6;
        if (r >= lo && r <= hi) {
            const double dr = r1 - r0;
            const double t = (std::abs(dr) > 1e-9) ? std::clamp((r - r0) / dr, 0.0, 1.0) : 0.0;
            bestZ = std::min(bestZ, z0 + t * (z1 - z0));
            hit = true;
        }
    }
    if (!hit) {
        return (r >= outerR - 0.02) ? pts.back().second : 1e9;
    }
    return std::max(0.0, bestZ);
}

ToolDatabase::ToolDatabase() = default;

ToolDatabase::ToolDatabase(const std::string& dbPath) {
    open(dbPath);
}

ToolDatabase::~ToolDatabase() {
    close();
}

bool ToolDatabase::open(const std::string& dbPath) {
    close();
    m_dbPath = dbPath;
    int rc = sqlite3_open(dbPath.c_str(), &m_db);
    if (rc != SQLITE_OK) {
        m_lastError = sqlite3_errmsg(m_db);
        close();
        return false;
    }
    return initializeSchema();
}

void ToolDatabase::close() {
    if (m_db) {
        sqlite3_close(m_db);
        m_db = nullptr;
    }
}

bool ToolDatabase::initializeSchema() {
    if (!m_db) return false;

    const char* schema =
        "CREATE TABLE IF NOT EXISTS tools ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "name TEXT NOT NULL,"
        "type INTEGER NOT NULL,"
        "diameter REAL NOT NULL,"
        "stepdown REAL NOT NULL,"
        "stepover REAL NOT NULL,"
        "feed_rate REAL NOT NULL,"
        "plunge_rate REAL NOT NULL,"
        "spindle_speed REAL NOT NULL,"
        "v_angle REAL DEFAULT 0.0,"
        "corner_radius REAL DEFAULT 0.0,"
        "tool_number INTEGER DEFAULT 1,"
        "material TEXT DEFAULT 'Carbide',"
        "notes TEXT DEFAULT '',"
        "group_name TEXT DEFAULT '',"
        "flute_length REAL DEFAULT 0.0,"
        "stickout_length REAL DEFAULT 0.0,"
        "holder_diameter REAL DEFAULT 0.0,"
        "tip_diameter REAL DEFAULT 0.0,"
        "cut_height REAL DEFAULT 0.0,"
        "form_profile TEXT DEFAULT ''"
        ");"
        "CREATE TABLE IF NOT EXISTS tool_groups ("
        "name TEXT PRIMARY KEY"
        ");";

    char* errMsg = nullptr;
    int rc = sqlite3_exec(m_db, schema, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        m_lastError = errMsg ? errMsg : "Schema initialization failed";
        sqlite3_free(errMsg);
        return false;
    }

    // Auto-migrate existing database to ensure all columns and tool_groups table exist
    sqlite3_exec(m_db, "ALTER TABLE tools ADD COLUMN group_name TEXT DEFAULT '';", nullptr, nullptr, nullptr);
    sqlite3_exec(m_db, "ALTER TABLE tools ADD COLUMN flute_length REAL DEFAULT 0.0;", nullptr, nullptr, nullptr);
    sqlite3_exec(m_db, "ALTER TABLE tools ADD COLUMN stickout_length REAL DEFAULT 0.0;", nullptr, nullptr, nullptr);
    sqlite3_exec(m_db, "ALTER TABLE tools ADD COLUMN holder_diameter REAL DEFAULT 0.0;", nullptr, nullptr, nullptr);
    sqlite3_exec(m_db, "ALTER TABLE tools ADD COLUMN tip_diameter REAL DEFAULT 0.0;", nullptr, nullptr, nullptr);
    sqlite3_exec(m_db, "ALTER TABLE tools ADD COLUMN cut_height REAL DEFAULT 0.0;", nullptr, nullptr, nullptr);
    sqlite3_exec(m_db, "ALTER TABLE tools ADD COLUMN form_profile TEXT DEFAULT '';", nullptr, nullptr, nullptr);
    sqlite3_exec(m_db, "CREATE TABLE IF NOT EXISTS tool_groups (name TEXT PRIMARY KEY);", nullptr, nullptr, nullptr);
    sqlite3_exec(m_db, "INSERT OR IGNORE INTO tool_groups (name) SELECT DISTINCT group_name FROM tools WHERE group_name != '' AND group_name IS NOT NULL;", nullptr, nullptr, nullptr);

    return true;
}

bool ToolDatabase::populateDefaultTools() {
    if (!m_db) return false;

    auto existing = getAllTools();
    if (!existing.empty()) return true; // Already populated

    auto makeDefaultTool = [](std::string name, ToolType type, double dia, double stepdown, double stepover,
                              double feed, double plunge, double rpm, double vAng, double cr, int num,
                              std::string notes) {
        ToolDefinition t;
        t.name = std::move(name);
        t.type = type;
        t.diameter = dia;
        t.stepdown = stepdown;
        t.stepover = stepover;
        t.feedRate = feed;
        t.plungeRate = plunge;
        t.spindleSpeed = rpm;
        t.vAngle = vAng;
        t.cornerRadius = cr;
        t.toolNumber = num;
        t.notes = std::move(notes);
        return t;
    };

    const std::vector<ToolDefinition> defaults = {
        makeDefaultTool("End Mill 6mm (Roughing/Cutout)", ToolType::EndMill, 6.0, 3.0, 2.4, 2400.0, 600.0, 18000.0, 0.0, 0.0, 1, "General wood and plastics"),
        makeDefaultTool("End Mill 3.175mm (1/8 in)", ToolType::EndMill, 3.175, 1.5, 1.2, 1800.0, 450.0, 20000.0, 0.0, 0.0, 2, "Detailed 2D pockets and profiles"),
        makeDefaultTool("Ball Nose 6mm (3D Roughing)", ToolType::BallNose, 6.0, 3.0, 1.8, 2500.0, 800.0, 18000.0, 0.0, 0.0, 3, "Fast 3D relief clearing"),
        makeDefaultTool("Ball Nose 3mm (3D Finishing)", ToolType::BallNose, 3.0, 1.5, 0.3, 2200.0, 600.0, 20000.0, 0.0, 0.0, 4, "Fine 3D relief surface finish"),
        makeDefaultTool("Tapered Ball Nose R0.5mm (3D Reliefs)", ToolType::TaperedBallNose, 6.0, 1.5, 0.15, 2000.0, 600.0, 20000.0, 5.4, 0.5, 5, "Ultra-detailed 3D wood & instrument carving"),
        makeDefaultTool("V-Bit 60 deg 12.7mm (V-Carve)", ToolType::VBit, 12.7, 4.0, 2.0, 1800.0, 500.0, 18000.0, 60.0, 0.0, 6, "Classic signmaking and decorative lettering"),
        makeDefaultTool("V-Bit 90 deg 12.7mm (Chamfer)", ToolType::VBit, 12.7, 4.0, 2.0, 1800.0, 500.0, 18000.0, 90.0, 0.0, 7, "Beveling and wide decorative grooving"),
        makeDefaultTool("Engraving 30 deg 0.2mm Tip", ToolType::Engraving, 3.175, 0.5, 0.1, 1200.0, 300.0, 24000.0, 30.0, 0.1, 8, "Ultra-fine jewelry and PCB isolation")
    };

    for (const auto& t : defaults) {
        addTool(t);
    }
    return true;
}

int ToolDatabase::addTool(const ToolDefinition& tool) {
    if (!m_db) return -1;

    const char* sql = "INSERT INTO tools (name, type, diameter, stepdown, stepover, feed_rate, plunge_rate, spindle_speed, v_angle, corner_radius, tool_number, material, notes, group_name, flute_length, stickout_length, holder_diameter, tip_diameter, cut_height, form_profile) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        m_lastError = sqlite3_errmsg(m_db);
        return -1;
    }

    const double effDia = tool.effectiveOuterDiameter();
    const std::string formJson = tool.formProfileToJson();
    sqlite3_bind_text(stmt, 1, tool.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, typeToInt(tool.type));
    sqlite3_bind_double(stmt, 3, effDia);
    sqlite3_bind_double(stmt, 4, tool.stepdown);
    sqlite3_bind_double(stmt, 5, tool.stepover);
    sqlite3_bind_double(stmt, 6, tool.feedRate);
    sqlite3_bind_double(stmt, 7, tool.plungeRate);
    sqlite3_bind_double(stmt, 8, tool.spindleSpeed);
    sqlite3_bind_double(stmt, 9, tool.vAngle);
    sqlite3_bind_double(stmt, 10, tool.cornerRadius);
    sqlite3_bind_int(stmt, 11, tool.toolNumber);
    sqlite3_bind_text(stmt, 12, tool.material.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 13, tool.notes.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 14, tool.groupName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 15, tool.fluteLength);
    sqlite3_bind_double(stmt, 16, tool.stickoutLength);
    sqlite3_bind_double(stmt, 17, tool.holderDiameter);
    sqlite3_bind_double(stmt, 18, tool.tipDiameter);
    sqlite3_bind_double(stmt, 19, tool.cutHeight);
    sqlite3_bind_text(stmt, 20, formJson.c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        m_lastError = sqlite3_errmsg(m_db);
        return -1;
    }

    int toolId = static_cast<int>(sqlite3_last_insert_rowid(m_db));

    if (!tool.groupName.empty()) {
        addGroup(tool.groupName);
    }

    return toolId;
}

bool ToolDatabase::updateTool(const ToolDefinition& tool) {
    if (!m_db || tool.id <= 0) return false;

    const char* sql = "UPDATE tools SET name=?, type=?, diameter=?, stepdown=?, stepover=?, feed_rate=?, plunge_rate=?, spindle_speed=?, v_angle=?, corner_radius=?, tool_number=?, material=?, notes=?, group_name=?, flute_length=?, stickout_length=?, holder_diameter=?, tip_diameter=?, cut_height=?, form_profile=? WHERE id=?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        m_lastError = sqlite3_errmsg(m_db);
        return false;
    }

    const double effDia = tool.effectiveOuterDiameter();
    const std::string formJson = tool.formProfileToJson();
    sqlite3_bind_text(stmt, 1, tool.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, typeToInt(tool.type));
    sqlite3_bind_double(stmt, 3, effDia);
    sqlite3_bind_double(stmt, 4, tool.stepdown);
    sqlite3_bind_double(stmt, 5, tool.stepover);
    sqlite3_bind_double(stmt, 6, tool.feedRate);
    sqlite3_bind_double(stmt, 7, tool.plungeRate);
    sqlite3_bind_double(stmt, 8, tool.spindleSpeed);
    sqlite3_bind_double(stmt, 9, tool.vAngle);
    sqlite3_bind_double(stmt, 10, tool.cornerRadius);
    sqlite3_bind_int(stmt, 11, tool.toolNumber);
    sqlite3_bind_text(stmt, 12, tool.material.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 13, tool.notes.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 14, tool.groupName.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 15, tool.fluteLength);
    sqlite3_bind_double(stmt, 16, tool.stickoutLength);
    sqlite3_bind_double(stmt, 17, tool.holderDiameter);
    sqlite3_bind_double(stmt, 18, tool.tipDiameter);
    sqlite3_bind_double(stmt, 19, tool.cutHeight);
    sqlite3_bind_text(stmt, 20, formJson.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 21, tool.id);

    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_DONE && !tool.groupName.empty()) {
        addGroup(tool.groupName);
    }

    return rc == SQLITE_DONE;
}

bool ToolDatabase::deleteTool(int toolId) {
    if (!m_db) return false;
    const char* sql = "DELETE FROM tools WHERE id=?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_int(stmt, 1, toolId);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}

static ToolDefinition rowToTool(sqlite3_stmt* stmt) {
    ToolDefinition t;
    t.id = sqlite3_column_int(stmt, 0);
    t.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    t.type = intToType(sqlite3_column_int(stmt, 2));
    t.diameter = sqlite3_column_double(stmt, 3);
    t.stepdown = sqlite3_column_double(stmt, 4);
    t.stepover = sqlite3_column_double(stmt, 5);
    t.feedRate = sqlite3_column_double(stmt, 6);
    t.plungeRate = sqlite3_column_double(stmt, 7);
    t.spindleSpeed = sqlite3_column_double(stmt, 8);
    t.vAngle = sqlite3_column_double(stmt, 9);
    t.cornerRadius = sqlite3_column_double(stmt, 10);
    t.toolNumber = sqlite3_column_int(stmt, 11);
    t.material = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 12));
    const char* notes = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 13));
    t.notes = notes ? notes : "";
    if (sqlite3_column_count(stmt) > 14) {
        const char* grp = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 14));
        t.groupName = grp ? grp : "";
    }
    if (sqlite3_column_count(stmt) > 15) {
        t.fluteLength = sqlite3_column_double(stmt, 15);
    }
    if (sqlite3_column_count(stmt) > 16) {
        t.stickoutLength = sqlite3_column_double(stmt, 16);
    }
    if (sqlite3_column_count(stmt) > 17) {
        t.holderDiameter = sqlite3_column_double(stmt, 17);
    }
    if (sqlite3_column_count(stmt) > 18) {
        t.tipDiameter = sqlite3_column_double(stmt, 18);
    }
    if (sqlite3_column_count(stmt) > 19) {
        t.cutHeight = sqlite3_column_double(stmt, 19);
    }
    if (sqlite3_column_count(stmt) > 20) {
        const char* fp = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 20));
        if (fp && fp[0] != '\0') {
            t.setFormProfileFromJson(fp);
        }
    }
    return t;
}

std::optional<ToolDefinition> ToolDatabase::getToolById(int toolId) const {
    if (!m_db) return std::nullopt;
    const char* sql = "SELECT id, name, type, diameter, stepdown, stepover, feed_rate, plunge_rate, spindle_speed, v_angle, corner_radius, tool_number, material, notes, group_name, flute_length, stickout_length, holder_diameter, tip_diameter, cut_height, form_profile FROM tools WHERE id=?;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) return std::nullopt;
    sqlite3_bind_int(stmt, 1, toolId);

    std::optional<ToolDefinition> result = std::nullopt;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        result = rowToTool(stmt);
    }
    sqlite3_finalize(stmt);
    return result;
}

std::vector<ToolDefinition> ToolDatabase::getAllTools() const {
    std::vector<ToolDefinition> tools;
    if (!m_db) return tools;

    const char* sql = "SELECT id, name, type, diameter, stepdown, stepover, feed_rate, plunge_rate, spindle_speed, v_angle, corner_radius, tool_number, material, notes, group_name, flute_length, stickout_length, holder_diameter, tip_diameter, cut_height, form_profile FROM tools ORDER BY name ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) return tools;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        tools.push_back(rowToTool(stmt));
    }
    sqlite3_finalize(stmt);
    return tools;
}

std::vector<ToolDefinition> ToolDatabase::getToolsByType(ToolType type) const {
    std::vector<ToolDefinition> tools;
    if (!m_db) return tools;

    const char* sql = "SELECT id, name, type, diameter, stepdown, stepover, feed_rate, plunge_rate, spindle_speed, v_angle, corner_radius, tool_number, material, notes, group_name, flute_length, stickout_length, holder_diameter, tip_diameter, cut_height, form_profile FROM tools WHERE type=? ORDER BY diameter ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) return tools;
    sqlite3_bind_int(stmt, 1, typeToInt(type));

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        tools.push_back(rowToTool(stmt));
    }
    sqlite3_finalize(stmt);
    return tools;
}

std::vector<std::string> ToolDatabase::getCustomGroups() const {
    std::vector<std::string> groups;
    if (!m_db) return groups;

    const char* sql = "SELECT name FROM tool_groups WHERE name != '' ORDER BY name ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) return groups;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* grp = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        if (grp && grp[0] != '\0') {
            groups.emplace_back(grp);
        }
    }
    sqlite3_finalize(stmt);
    return groups;
}

bool ToolDatabase::addGroup(const std::string& groupName) {
    if (!m_db || groupName.empty()) return false;
    const char* sql = "INSERT OR IGNORE INTO tool_groups (name) VALUES (?);";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(stmt, 1, groupName.c_str(), -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE;
}

bool ToolDatabase::deleteGroup(const std::string& groupName, bool deleteTools) {
    if (!m_db || groupName.empty()) return false;

    if (deleteTools) {
        const char* sqlTools = "DELETE FROM tools WHERE group_name=?;";
        sqlite3_stmt* stmtTools = nullptr;
        if (sqlite3_prepare_v2(m_db, sqlTools, -1, &stmtTools, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmtTools, 1, groupName.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(stmtTools);
            sqlite3_finalize(stmtTools);
        }
    } else {
        const char* sqlTools = "UPDATE tools SET group_name='' WHERE group_name=?;";
        sqlite3_stmt* stmtTools = nullptr;
        if (sqlite3_prepare_v2(m_db, sqlTools, -1, &stmtTools, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(stmtTools, 1, groupName.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(stmtTools);
            sqlite3_finalize(stmtTools);
        }
    }

    const char* sqlGroup = "DELETE FROM tool_groups WHERE name=?;";
    sqlite3_stmt* stmtGroup = nullptr;
    if (sqlite3_prepare_v2(m_db, sqlGroup, -1, &stmtGroup, nullptr) != SQLITE_OK) return false;
    sqlite3_bind_text(stmtGroup, 1, groupName.c_str(), -1, SQLITE_TRANSIENT);
    int rc = sqlite3_step(stmtGroup);
    sqlite3_finalize(stmtGroup);
    return rc == SQLITE_DONE;
}

std::vector<ToolDefinition> ToolDatabase::getToolsByGroup(const std::string& group) const {
    std::vector<ToolDefinition> tools;
    if (!m_db) return tools;

    const char* sql = "SELECT id, name, type, diameter, stepdown, stepover, feed_rate, plunge_rate, spindle_speed, v_angle, corner_radius, tool_number, material, notes, group_name, flute_length, stickout_length, holder_diameter, tip_diameter, cut_height, form_profile FROM tools WHERE group_name=? ORDER BY name ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_db, sql, -1, &stmt, nullptr) != SQLITE_OK) return tools;
    sqlite3_bind_text(stmt, 1, group.c_str(), -1, SQLITE_TRANSIENT);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        tools.push_back(rowToTool(stmt));
    }
    sqlite3_finalize(stmt);
    return tools;
}

std::string ToolDatabase::exportToJson() const {
    auto tools = getAllTools();
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& t : tools) {
        nlohmann::json obj;
        obj["name"] = t.name;
        obj["type"] = static_cast<int>(t.type);
        obj["diameter"] = t.diameter;
        obj["stepdown"] = t.stepdown;
        obj["stepover"] = t.stepover;
        obj["feed_rate"] = t.feedRate;
        obj["plunge_rate"] = t.plungeRate;
        obj["spindle_speed"] = t.spindleSpeed;
        obj["v_angle"] = t.vAngle;
        obj["corner_radius"] = t.cornerRadius;
        obj["tool_number"] = t.toolNumber;
        obj["material"] = t.material;
        obj["notes"] = t.notes;
        obj["group_name"] = t.groupName;
        obj["flute_length"] = t.fluteLength;
        obj["stickout_length"] = t.stickoutLength;
        obj["holder_diameter"] = t.holderDiameter;
        obj["tip_diameter"] = t.tipDiameter;
        obj["cut_height"] = t.cutHeight;
        if (!t.formProfile.empty()) {
            obj["form_profile"] = t.formProfileToJson();
        }
        arr.push_back(obj);
    }
    return arr.dump(2);
}

bool ToolDatabase::importFromJson(const std::string& jsonStr) {
    if (!m_db || jsonStr.empty()) return false;
    try {
        auto parsed = nlohmann::json::parse(jsonStr);
        if (!parsed.is_array()) return false;
        for (const auto& obj : parsed) {
            ToolDefinition t;
            t.name = obj.value("name", "Tool");
            t.type = intToType(obj.value("type", 0));
            t.diameter = obj.value("diameter", 6.0);
            t.stepdown = obj.value("stepdown", 3.0);
            t.stepover = obj.value("stepover", 2.4);
            t.feedRate = obj.value("feed_rate", 2400.0);
            t.plungeRate = obj.value("plunge_rate", 600.0);
            t.spindleSpeed = obj.value("spindle_speed", 18000.0);
            t.vAngle = obj.value("v_angle", 0.0);
            t.cornerRadius = obj.value("corner_radius", 0.0);
            t.toolNumber = obj.value("tool_number", 1);
            t.material = obj.value("material", "Carbide");
            t.notes = obj.value("notes", "");
            t.groupName = obj.value("group_name", "");
            t.fluteLength = obj.value("flute_length", 0.0);
            t.stickoutLength = obj.value("stickout_length", 0.0);
            t.holderDiameter = obj.value("holder_diameter", 0.0);
            t.tipDiameter = obj.value("tip_diameter", 0.0);
            t.cutHeight = obj.value("cut_height", 0.0);
            if (obj.contains("form_profile") && obj["form_profile"].is_string()) {
                t.setFormProfileFromJson(obj["form_profile"].get<std::string>());
            }
            addTool(t);
        }
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace degmill::db
