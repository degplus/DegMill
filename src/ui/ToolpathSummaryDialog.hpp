// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <vector>
#include <memory>
#include "cam/Toolpath.hpp"
#include "core/ProjectDocument.hpp"
#include "core/Types.hpp"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QTextEdit;
class QStandardItemModel;
class QStandardItem;

namespace degmill::ui {

/**
 * @brief Dialog displaying comprehensive machining metrics and time estimations.
 * Toolpath Summary Information dialog.
 */
class ToolpathSummaryDialog : public QDialog {
    Q_OBJECT

public:
    explicit ToolpathSummaryDialog(
        const core::ProjectDocument& doc,
        const std::vector<cam::Toolpath>& toolpaths,
        int preSelectedToolpathId = -1,
        QWidget* parent = nullptr
    );
    ~ToolpathSummaryDialog() override = default;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void onCalculate();
    void onSaveReport();
    void onPrintReport();
    void onScopeItemChanged(QStandardItem* item);
    void onSelectAllClicked();
    void onClearAllClicked();

private:
    void setupUi();
    void populateScopeCombo();
    void updateScopeDisplayText();
    void updateKinematicsEnablement();
    void updateDisplayUnits();
    void loadSettings();
    void saveSettings();
    [[nodiscard]] std::vector<const cam::Toolpath*> selectedToolpaths() const;

    const core::ProjectDocument& m_document;
    std::vector<cam::Toolpath>   m_toolpaths;
    int                          m_preSelectedId{-1};
    bool                         m_updatingScope{false};
    core::Unit                   m_displayUnit{core::Unit::Millimeters};

    // UI widgets
    QComboBox*          m_comboScope{nullptr};
    QStandardItemModel* m_scopeModel{nullptr};
    QPushButton*        m_btnSelectAll{nullptr};
    QPushButton*        m_btnClearAll{nullptr};
    QDoubleSpinBox*     m_spinRapidRate{nullptr};
    QDoubleSpinBox*     m_spinMultiplier{nullptr};
    QCheckBox*          m_chkUseAccelLimits{nullptr};
    QLabel*             m_lblAccelX{nullptr};
    QLabel*             m_lblAccelY{nullptr};
    QLabel*             m_lblAccelZ{nullptr};
    QDoubleSpinBox*     m_spinAccelX{nullptr};
    QDoubleSpinBox*     m_spinAccelY{nullptr};
    QDoubleSpinBox*     m_spinAccelZ{nullptr};
    QPushButton*        m_btnCalculate{nullptr};
    QPushButton*        m_btnSave{nullptr};
    QPushButton*        m_btnPrint{nullptr};
    QTextEdit*          m_txtReport{nullptr};
    QPushButton*        m_btnClose{nullptr};
};

} // namespace degmill::ui
