// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QTreeWidget>
#include <QPushButton>
#include <vector>
#include "cam/Toolpath.hpp"

namespace degmill::ui {

enum class SimulationRunMode {
    Animated = 0,
    Fast = 1
};

/**
 * @brief Modal dialog to select a custom subset of toolpaths to simulate together.
 * Faithful to user's feature request, improving upon legacy CAD/CAM workflow.
 */
class SimulationSelectDialog : public QDialog {
    Q_OBJECT

public:
    explicit SimulationSelectDialog(
        QWidget* parent = nullptr,
        const std::vector<cam::Toolpath>& toolpaths = {},
        const std::vector<int>& preselectedIds = {}
    );
    ~SimulationSelectDialog() override = default;

    [[nodiscard]] std::vector<int> getSelectedToolpathIds() const;
    [[nodiscard]] SimulationRunMode getRunMode() const noexcept { return m_runMode; }

private slots:
    void onSelectAll();
    void onDeselectAll();
    void onSimulateAnimated();
    void onSimulateFast();

private:
    void setupUi();
    void populateTree(const std::vector<int>& preselectedIds);

    std::vector<cam::Toolpath> m_toolpaths;
    SimulationRunMode          m_runMode{SimulationRunMode::Animated};

    QTreeWidget*               m_treeWidget{nullptr};
    QPushButton*               m_btnSelectAll{nullptr};
    QPushButton*               m_btnDeselectAll{nullptr};
    QPushButton*               m_btnSimAnimated{nullptr};
    QPushButton*               m_btnSimFast{nullptr};
    QPushButton*               m_btnCancel{nullptr};
};

} // namespace degmill::ui
