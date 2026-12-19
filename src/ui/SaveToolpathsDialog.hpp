// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QStringList>
#include <functional>
#include <vector>
#include <memory>
#include "cam/Toolpath.hpp"
#include "core/Types.hpp"
#include "postp/PostProcessor.hpp"

class QTreeWidget;
class QTreeWidgetItem;
class QPushButton;
class QCheckBox;
class QLineEdit;
class QComboBox;
class QDoubleSpinBox;

namespace degmill::ui {

class SaveToolpathsDialog : public QDialog {
    Q_OBJECT

public:
    explicit SaveToolpathsDialog(
        const std::vector<cam::Toolpath>& availableToolpaths,
        const core::StockMaterial& stock,
        int preSelectedToolpathId = -1,
        const QString& defaultProgramName = QStringLiteral("DEGMILL_JOB"),
        QWidget* parent = nullptr
    );
    ~SaveToolpathsDialog() override = default;

    void updateToolpaths(
        const std::vector<cam::Toolpath>& availableToolpaths,
        const core::StockMaterial& stock,
        int preSelectedToolpathId = -1
    );
    void updateTheme(bool isLight);
    void applyPreferencesDefaults();

    using RecalculateCallback = std::function<bool(
        const std::vector<int>& toolpathIds,
        std::vector<cam::Toolpath>& outUpdatedToolpaths,
        QString* outError)>;
    void setRecalculateCallback(RecalculateCallback cb) { m_recalcCallback = std::move(cb); }

    struct ExportSafetyAudit {
        std::vector<int> outdatedOrPendingIds;
        QStringList outdatedOrPendingNames;
        QStringList hazardSummaries;

        [[nodiscard]] bool hasIssues() const noexcept {
            return !outdatedOrPendingIds.empty() || !hazardSummaries.isEmpty();
        }
    };
    [[nodiscard]] ExportSafetyAudit auditExportQueue(const std::vector<cam::Toolpath>& queue) const;

    [[nodiscard]] std::vector<cam::Toolpath> toolpathsToSave() const;
    [[nodiscard]] postp::PostConfig selectedPostConfig() const;
    [[nodiscard]] QString outputDirectory() const;
    [[nodiscard]] QString outputFileName() const;
    [[nodiscard]] bool saveSeparateFiles() const;
    [[nodiscard]] bool appendDetails() const;
    [[nodiscard]] bool addHomeMove() const;

private slots:
    void onMoveRight();
    void onMoveLeft();
    void onMoveAllLeft();
    void onMoveUp();
    void onMoveDown();
    void onBrowseSaveFile();
    void onChangeSpoolDir();
    void onFormatChanged(int index);
    void onSaveClicked();

private:
    void setupUI();
    void populateAvailableList();
    void updateFormatExtensions();
    void updateMachineControlAvailability();
    void applyGCodeDefaultsFromPreferences();
    void saveSettings();
    void loadSettings();
    QTreeWidgetItem* createToolpathItem(const cam::Toolpath& tp);
    const cam::Toolpath* findToolpathById(int id) const;

    std::vector<cam::Toolpath> m_allToolpaths;
    core::StockMaterial m_stock;
    int m_preSelectedId{-1};
    QString m_programName;
    bool m_isLight{false};
    RecalculateCallback m_recalcCallback;

    std::vector<postp::PostConfig> m_postConfigs;
    postp::PostProcessor m_postProcessor;

    QTreeWidget* m_treeAvailable{nullptr};
    QTreeWidget* m_treeToSave{nullptr};

    QPushButton* m_btnMoveRight{nullptr};
    QPushButton* m_btnMoveLeft{nullptr};
    QPushButton* m_btnMoveAllLeft{nullptr};
    QPushButton* m_btnMoveUp{nullptr};
    QPushButton* m_btnMoveDown{nullptr};

    QCheckBox* m_chkSeparateFiles{nullptr};
    QCheckBox* m_chkAppendDetails{nullptr};
    QCheckBox* m_chkAddHomeMove{nullptr};
    QPushButton* m_btnSpoolDir{nullptr};

    QLineEdit* m_txtSaveDir{nullptr};
    QComboBox* m_cmbFileName{nullptr};
    QPushButton* m_btnBrowse{nullptr};
    QComboBox* m_cmbFormat{nullptr};

    // Machine Controls
    QCheckBox* m_chkMistCoolant{nullptr};
    QCheckBox* m_chkFloodCoolant{nullptr};
    QCheckBox* m_chkSpindleDwell{nullptr};
    QDoubleSpinBox* m_spnDwellSeconds{nullptr};
    QCheckBox* m_chkToolChangePause{nullptr};
    QCheckBox* m_chkConstantVelocity{nullptr};

    QPushButton* m_btnSave{nullptr};
    QPushButton* m_btnClose{nullptr};
};

} // namespace degmill::ui
