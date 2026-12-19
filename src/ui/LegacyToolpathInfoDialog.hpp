// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <utility>
#include <vector>
#include "cam/Toolpath.hpp"
#include "core/ProjectDocument.hpp"

class QComboBox;
class QFormLayout;
class QLabel;
class QPushButton;
class QWidget;

namespace degmill::ui {

/**
 * @brief Non-modal read-only inspector dialog displaying extracted parameters
 *        and linked vector references for imported legacy .art toolpaths.
 */
class LegacyToolpathInfoDialog : public QDialog {
    Q_OBJECT

public:
    explicit LegacyToolpathInfoDialog(QWidget* parent = nullptr);
    ~LegacyToolpathInfoDialog() override = default;

    void setToolpath(const cam::Toolpath& tp, const core::ProjectDocument& doc);
    void clearToolpath();
    void updateTheme(bool isLight);

    [[nodiscard]] int currentToolpathId() const noexcept { return m_toolpath.id; }
    [[nodiscard]] QString plainTextSummary() const;

signals:
    void selectVectorsRequested(const std::vector<std::pair<size_t, size_t>>& vectorRefs);
    void autoFillRequested(cam::ToolpathStrategy targetStrategy, const cam::Toolpath& legacySnapshot);

private slots:
    void onSelectLinkedVectors();
    void onAutoFillClicked();
    void onCopySummary();
    void onAppSettingsChanged();

private:
    void setupUi();
    void refreshDisplay();

    cam::Toolpath m_toolpath;
    std::vector<QString> m_layerNames;
    bool m_hasToolpath{false};
    bool m_isLight{false};

    QLabel* m_lblTitle{nullptr};
    QLabel* m_lblOpName{nullptr};
    QLabel* m_lblStrategy{nullptr};
    QLabel* m_lblStatus{nullptr};

    QLabel* m_lblToolName{nullptr};
    QLabel* m_lblToolNumber{nullptr};
    QLabel* m_lblToolType{nullptr};
    QLabel* m_lblToolDiam{nullptr};
    QLabel* m_lblToolAngle{nullptr};
    QLabel* m_lblToolRadius{nullptr};
    QLabel* m_lblStepdown{nullptr};
    QLabel* m_lblStepover{nullptr};
    QLabel* m_lblToolSpindle{nullptr};
    QLabel* m_lblFeedRate{nullptr};
    QLabel* m_lblPlungeRate{nullptr};

    QFormLayout* m_formCut{nullptr};
    QLabel* m_lblStartDepth{nullptr};
    QLabel* m_lblTargetDepth{nullptr};
    QLabel* m_lblSafeZ{nullptr};
    QLabel* m_lblHomeZ{nullptr};
    QLabel* m_lblAllowance{nullptr};
    QLabel* m_lblTolerance{nullptr};
    QLabel* m_lblProfileSide{nullptr};
    QLabel* m_lblCutDirection{nullptr};
    QLabel* m_lblRamping{nullptr};
    QLabel* m_lblBridges{nullptr};
    QLabel* m_lblPeckDrilling{nullptr};
    QLabel* m_lblLimitMaxDepth{nullptr};
    QLabel* m_lblRasterAngle{nullptr};
    QLabel* m_lblAreaMode{nullptr};

    QLabel* m_lblLinkedVectors{nullptr};

    QComboBox*   m_comboTargetStrategy{nullptr};
    QPushButton* m_btnAutoFill{nullptr};
    QPushButton* m_btnSelectVectors{nullptr};
    QPushButton* m_btnCopy{nullptr};
    QPushButton* m_btnClose{nullptr};
};

} // namespace degmill::ui
