// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QKeySequence>
#include <QMap>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QJsonObject>
#include <vector>
#include "Types.hpp"

namespace degmill::core {

enum class NudgeMode {
    FixedMm = 0,
    ZoomRelative = 1
};

enum class GridSpacingMode {
    Auto = 0,
    Fixed1Mm = 1,
    Fixed5Mm = 2,
    Fixed10Mm = 3
};

enum class GCodeSafetyMode {
    Off = 0,
    SmartWarning = 1,
    StrictBlock = 2
};

enum class GCodeFolderMode {
    RememberLastUsed = 0,
    AlwaysUseDefault = 1
};

enum class ShortcutContext {
    Global = 0,
    NodeEdit2D = 1,
    Sculpt3D = 2
};

struct ShortcutDefinition {
    QString id;
    QString category;
    QString label;
    QString defaultSequence;
    ShortcutContext context{ShortcutContext::Global};
};

struct AppSettingsData {
    // Stage 8A — General & Units
    Unit displayUnit{Unit::Millimeters};
    int decimalPrecision{3};
    Unit defaultImportUnit{Unit::Millimeters};
    int maxRecentFiles{10};
    bool enableLegacyArtAssistant{true};
    bool doubleClickOpensShapeEditor{true};
    QString languageCode{QStringLiteral("en_US")};

    // Stage 8A — 2D Canvas & Snap
    int snapTolerancePx{10};
    bool snapEndpoints{true};
    bool snapMidpoints{true};
    bool snapCenters{true};
    bool snapGuidelines{true};
    NudgeMode nudgeMode{NudgeMode::FixedMm};
    double nudgeStepMm{1.0};
    double nudgeFineStepMm{0.1};
    double nudgeCoarseStepMm{10.0};
    GridSpacingMode gridSpacingMode{GridSpacingMode::Auto};

    // Stage 8A — Backup & Undo
    int autoSaveIntervalMinutes{5};
    int maxVectorUndoSteps{50};
    int maxReliefUndoSteps{20};

    // Stage 8B — 3D View & Simulation
    int default3DMaterial{3};        // MaterialPreset::ResinWax
    int defaultSimQuality{1};        // 0=Fast, 1=Standard, 2=High
    int defaultSculptDisplay{0};     // 0=Native, 1024=Balanced, 512=Fast
    int cpuThreads{0};               // 0=Auto (All Cores)

    // Stage 8B — CAM & Post-Processor
    double defaultSafeZMm{5.0};
    double defaultHomeZMm{10.0};
    QString defaultPostProcessor;
    GCodeFolderMode gcodeFolderMode{GCodeFolderMode::RememberLastUsed};
    QString defaultGCodeDir;
    double defaultRapidRateMmMin{10000.0};
    GCodeSafetyMode gcodeSafetyMode{GCodeSafetyMode::SmartWarning};
    bool useMachineAccelerationLimits{false};
    double accelXMmS2{500.0};
    double accelYMmS2{500.0};
    double accelZMmS2{250.0};

    // Subfase 9K.3 — G-Code Save Options & Machine Controls defaults
    bool gcodeSeparateFiles{false};
    bool gcodeAppendDetails{false};
    bool gcodeAddHomeMove{true};
    bool gcodeMistCoolant{false};
    bool gcodeFloodCoolant{false};
    bool gcodeSpindleDwell{false};
    double gcodeSpindleDwellSeconds{5.0};
    bool gcodeToolChangePause{false};
    bool gcodeConstantVelocity{false};

    // Custom Keyboard Shortcuts (stores only overrides differing from factory defaults)
    QMap<QString, QString> customShortcuts;

    bool operator==(const AppSettingsData& other) const;
};

/**
 * @brief Centralized application settings manager backed by QSettings and JSON export/import.
 *
 * Canonical geometry, relief, and CAM data remain strictly in millimeters (mm);
 * display unit conversion helpers translate UI values cleanly at presentation boundaries.
 */
class AppSettings : public QObject {
    Q_OBJECT

public:
    static AppSettings& instance();
    [[nodiscard]] static QSettings createSettings();

    [[nodiscard]] const AppSettingsData& data() const noexcept { return m_data; }
    void setData(const AppSettingsData& data, bool persist = true);
    void resetToDefaults(bool persist = true);

    void load();
    void save() const;
    void loadFrom(QSettings& settings);
    void saveTo(QSettings& settings) const;

    [[nodiscard]] QJsonObject toJson() const;
    bool fromJson(const QJsonObject& obj, AppSettingsData* outData = nullptr) const;
    bool applyJson(const QJsonObject& obj, bool persist = true);

    bool exportToJsonFile(const QString& filePath) const;
    bool importFromJsonFile(const QString& filePath, bool persist = true);
    [[nodiscard]] static QJsonObject dataToJson(const AppSettingsData& data);
    static bool jsonToData(const QJsonObject& obj, const AppSettingsData& base, AppSettingsData& outData);
    static bool exportDataToJsonFile(const AppSettingsData& data, const QString& filePath);
    static bool importDataFromJsonFile(const QString& filePath, const AppSettingsData& base, AppSettingsData& outData);

    // --- Unit conversion & formatting helpers (canonical mm <-> display unit) ---
    static constexpr double kMmPerInch = 25.4;

    [[nodiscard]] static constexpr int decimalsForUnit(Unit unit) noexcept {
        return (unit == Unit::Inches) ? 4 : 3;
    }
    [[nodiscard]] static double mmToUnit(double mm, Unit unit) noexcept;
    [[nodiscard]] static double unitToMm(double val, Unit unit) noexcept;
    [[nodiscard]] static QString suffixForUnit(Unit unit);
    [[nodiscard]] static QString rateSuffixForUnit(Unit unit);
    [[nodiscard]] static QString accelSuffixForUnit(Unit unit);

    [[nodiscard]] double toDisplay(double mm) const noexcept;
    [[nodiscard]] double fromDisplay(double displayVal) const noexcept;
    [[nodiscard]] QString unitSuffix() const;
    [[nodiscard]] int decimals() const noexcept { return decimalsForUnit(m_data.displayUnit); }
    [[nodiscard]] QString formatDistance(double mm, int extraDecimals = 0) const;

    [[nodiscard]] static AppSettingsData sanitized(const AppSettingsData& raw);

    // --- Keyboard Shortcuts Registry & Resolution ---
    static const std::vector<ShortcutDefinition>& shortcutDefinitions();
    static const ShortcutDefinition* findShortcutDefinition(const QString& id);
    [[nodiscard]] static QString contextLabel(ShortcutContext ctx);
    [[nodiscard]] static QKeySequence resolvedShortcut(const AppSettingsData& data, const QString& id);
    [[nodiscard]] QKeySequence resolvedShortcut(const QString& id) const;
    [[nodiscard]] static bool matchesKeyEvent(const QKeySequence& seq, int key, Qt::KeyboardModifiers mods);
    [[nodiscard]] bool matchesShortcutId(const QString& id, int key, Qt::KeyboardModifiers mods) const;

signals:
    void settingsChanged();

private:
    explicit AppSettings(QObject* parent = nullptr);
    AppSettingsData m_data;
};

} // namespace degmill::core
