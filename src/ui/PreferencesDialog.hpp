// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include "core/AppSettings.hpp"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QKeySequence;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QStackedWidget;
class QTableWidget;

namespace degmill::ui {

/**
 * @brief Modal preferences dialog matching the canonical Dark/Light card design system.
 *
 * Covers General & Units (with reserved Localization section), 2D Canvas & Snap,
 * Backup & Undo, 3D View & Sim, CAM & Post, and Keyboard Shortcuts.
 */
class PreferencesDialog : public QDialog {
    Q_OBJECT

public:
    explicit PreferencesDialog(bool isLightTheme = false, QWidget* parent = nullptr);
    ~PreferencesDialog() override = default;

    void updateTheme(bool isLight);
    [[nodiscard]] bool isLightTheme() const noexcept { return m_isLight; }

    void setCurrentTabIndex(int index);
    [[nodiscard]] int currentTabIndex() const;

    [[nodiscard]] core::AppSettingsData draftData() const;
    void setDraftData(const core::AppSettingsData& data);

    void applyChanges();
    void restoreDefaults();

    [[nodiscard]] QString findConflictingShortcutAction(const QString& actionId, const QKeySequence& seq) const;
    [[nodiscard]] QString findCrossContextOverlapAction(const QString& actionId, const QKeySequence& seq) const;
    [[nodiscard]] static bool isReservedShortcutSequence(const QKeySequence& seq, QString* outReason = nullptr);
    bool assignShortcutInDraft(const QString& actionId, const QKeySequence& seq, bool replaceConflicts);

signals:
    void settingsApplied();
    void restartRequested();

private slots:
    void onApplyClicked();
    void onOkClicked();
    void onRestoreDefaultsClicked();
    void onExportJsonClicked();
    void onImportJsonClicked();

private:
    void setupUi();
    QWidget* createGeneralTab();
    QWidget* createCanvas2DTab();
    QWidget* createBackupUndoTab();
    QWidget* createView3DSimTab();
    QWidget* createCamPostTab();
    QWidget* createShortcutsTab();
    void connectDirtySignals();
    void updateApplyButtonState();
    void refreshShortcutsTable();
    void updateShortcutEditorFromSelection();
    void commitSelectedShortcut(const QKeySequence& rawSeq);
    void updateNudgeUnitAndEnablement();
    void updateGCodeFolderModeEnablement();
    void updateGCodeMachineControlsEnablement();
    void updateStageBadge();
    void promptRestartIfLanguageChanged(const QString& previousLanguageCode, const QString& committedLanguageCode);

    bool m_isLight{false};
    bool m_updatingUi{false};
    core::Unit m_activeNudgeDisplayUnit{core::Unit::Millimeters};
    core::AppSettingsData m_savedDataSnapshot;
    QMap<QString, QString> m_draftCustomShortcuts;
    QString m_selectedShortcutId;

    QLabel* m_lblStageBadge{nullptr};
    QListWidget* m_sidebar{nullptr};
    QStackedWidget* m_stack{nullptr};

    // Tab 1: General & Units
    QComboBox* m_cmbDisplayUnit{nullptr};
    QComboBox* m_cmbImportUnit{nullptr};
    QSpinBox* m_spinMaxRecent{nullptr};
    QCheckBox* m_chkLegacyArtAssistant{nullptr};
    QCheckBox* m_chkDoubleClickShapeEditor{nullptr};
    QComboBox* m_cmbLanguage{nullptr};

    // Tab 2: 2D Canvas & Snap
    QSlider* m_sliderSnapTol{nullptr};
    QSpinBox* m_spinSnapTol{nullptr};
    QCheckBox* m_chkSnapEndpoints{nullptr};
    QCheckBox* m_chkSnapMidpoints{nullptr};
    QCheckBox* m_chkSnapCenters{nullptr};
    QCheckBox* m_chkSnapGuidelines{nullptr};
    QComboBox* m_cmbNudgeMode{nullptr};
    QLabel* m_lblNudgeNormal{nullptr};
    QLabel* m_lblNudgeFine{nullptr};
    QLabel* m_lblNudgeCoarse{nullptr};
    QDoubleSpinBox* m_spinNudgeStep{nullptr};
    QDoubleSpinBox* m_spinNudgeFine{nullptr};
    QDoubleSpinBox* m_spinNudgeCoarse{nullptr};
    QComboBox* m_cmbGridSpacing{nullptr};

    // Tab 3: Backup & Undo
    QComboBox* m_cmbAutoSave{nullptr};
    QSpinBox* m_spinVectorUndo{nullptr};
    QSpinBox* m_spinReliefUndo{nullptr};

    // Tab 4: 3D View & Sim
    QComboBox* m_cmbDefault3DMaterial{nullptr};
    QComboBox* m_cmbDefaultSimQuality{nullptr};
    QComboBox* m_cmbDefaultSculptDisplay{nullptr};
    QComboBox* m_cmbCpuThreads{nullptr};

    // Tab 5: CAM & Post
    QDoubleSpinBox* m_spinDefaultSafeZ{nullptr};
    QDoubleSpinBox* m_spinDefaultHomeZ{nullptr};
    QDoubleSpinBox* m_spinDefaultRapidRate{nullptr};
    QCheckBox* m_chkUseMachineAccelLimits{nullptr};
    QLabel* m_lblAccelX{nullptr};
    QLabel* m_lblAccelY{nullptr};
    QLabel* m_lblAccelZ{nullptr};
    QDoubleSpinBox* m_spinAccelX{nullptr};
    QDoubleSpinBox* m_spinAccelY{nullptr};
    QDoubleSpinBox* m_spinAccelZ{nullptr};
    QComboBox* m_cmbDefaultPostProcessor{nullptr};
    QComboBox* m_cmbGCodeFolderMode{nullptr};
    QLabel* m_lblDefaultGCodeDir{nullptr};
    QLineEdit* m_txtDefaultGCodeDir{nullptr};
    QPushButton* m_btnBrowseGCodeDir{nullptr};
    QComboBox* m_cmbGCodeSafetyMode{nullptr};
    QCheckBox* m_chkGCodeSeparateFiles{nullptr};
    QCheckBox* m_chkGCodeAppendDetails{nullptr};
    QCheckBox* m_chkGCodeAddHomeMove{nullptr};
    QCheckBox* m_chkGCodeMistCoolant{nullptr};
    QCheckBox* m_chkGCodeFloodCoolant{nullptr};
    QCheckBox* m_chkGCodeSpindleDwell{nullptr};
    QDoubleSpinBox* m_spinGCodeDwellSeconds{nullptr};
    QCheckBox* m_chkGCodeToolChangePause{nullptr};
    QCheckBox* m_chkGCodeConstantVelocity{nullptr};

    // Tab 6: Keyboard Shortcuts
    QComboBox* m_shortcutCategoryCombo{nullptr};
    QLineEdit* m_shortcutFilterEdit{nullptr};
    QCheckBox* m_chkShortcutsModifiedOnly{nullptr};
    QTableWidget* m_shortcutTable{nullptr};
    QLabel* m_lblSelectedShortcutCmd{nullptr};
    QKeySequenceEdit* m_shortcutKeyEdit{nullptr};
    QPushButton* m_btnAssignShortcut{nullptr};
    QPushButton* m_btnClearShortcut{nullptr};
    QPushButton* m_btnResetShortcut{nullptr};
    QPushButton* m_btnResetAllShortcuts{nullptr};

    // Footer actions
    QPushButton* m_btnRestoreDefaults{nullptr};
    QPushButton* m_btnCancel{nullptr};
    QPushButton* m_btnApply{nullptr};
    QPushButton* m_btnOk{nullptr};
};

} // namespace degmill::ui
