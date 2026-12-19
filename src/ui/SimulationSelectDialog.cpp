// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SimulationSelectDialog.hpp"
#include "UiTranslationHelpers.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>

namespace degmill::ui {

SimulationSelectDialog::SimulationSelectDialog(
    QWidget* parent,
    const std::vector<cam::Toolpath>& toolpaths,
    const std::vector<int>& preselectedIds
)
    : QDialog(parent),
      m_toolpaths(toolpaths) {
    setWindowTitle(tr("Select Toolpaths to Simulate"));
    setModal(true);
    resize(560, 380);
    setupUi();
    populateTree(preselectedIds);
}

void SimulationSelectDialog::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    m_treeWidget = new QTreeWidget(this);
    m_treeWidget->setColumnCount(4);
    m_treeWidget->setHeaderLabels({
        tr("Toolpath"),
        tr("Strategy"),
        tr("Tool"),
        tr("Depth (Z)")
    });
    m_treeWidget->setRootIsDecorated(false);
    m_treeWidget->setAlternatingRowColors(true);

    auto* header = m_treeWidget->header();
    header->setSectionResizeMode(0, QHeaderView::Stretch);
    header->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(3, QHeaderView::ResizeToContents);

    mainLayout->addWidget(m_treeWidget);

    // Quick selection buttons
    auto* selectRow = new QHBoxLayout();
    m_btnSelectAll = new QPushButton(tr("Select All"), this);
    m_btnDeselectAll = new QPushButton(tr("Deselect All"), this);
    selectRow->addWidget(m_btnSelectAll);
    selectRow->addWidget(m_btnDeselectAll);
    selectRow->addStretch();
    mainLayout->addLayout(selectRow);

    // Bottom action buttons
    auto* actionRow = new QHBoxLayout();
    m_btnCancel = new QPushButton(tr("Cancel"), this);
    actionRow->addWidget(m_btnCancel);
    actionRow->addStretch();

    m_btnSimAnimated = new QPushButton(tr("Simulate (Animated)"), this);
    m_btnSimAnimated->setStyleSheet(QStringLiteral("font-weight: bold;"));

    m_btnSimFast = new QPushButton(tr("Simulate (Fast)"), this);

    actionRow->addWidget(m_btnSimFast);
    actionRow->addWidget(m_btnSimAnimated);
    mainLayout->addLayout(actionRow);

    connect(m_btnSelectAll, &QPushButton::clicked, this, &SimulationSelectDialog::onSelectAll);
    connect(m_btnDeselectAll, &QPushButton::clicked, this, &SimulationSelectDialog::onDeselectAll);
    connect(m_btnSimAnimated, &QPushButton::clicked, this, &SimulationSelectDialog::onSimulateAnimated);
    connect(m_btnSimFast, &QPushButton::clicked, this, &SimulationSelectDialog::onSimulateFast);
    connect(m_btnCancel, &QPushButton::clicked, this, &QDialog::reject);
}

void SimulationSelectDialog::populateTree(const std::vector<int>& preselectedIds) {
    m_treeWidget->clear();

    for (const auto& tp : m_toolpaths) {
        if (tp.isLegacyReference) continue;
        auto* item = new QTreeWidgetItem(m_treeWidget);
        item->setText(0, QString::fromStdString(tp.name));
        item->setText(1, translatedStrategyName(tp.strategy));
        item->setText(2, QString::fromStdString(tp.tool.name));
        item->setText(3, tr("%1 to %2 mm").arg(tp.startDepth, 0, 'f', 1).arg(tp.targetDepth, 0, 'f', 1));

        item->setData(0, Qt::UserRole, tp.id);

        const bool isPreselected = preselectedIds.empty() ||
            (std::find(preselectedIds.begin(), preselectedIds.end(), tp.id) != preselectedIds.end());
        item->setCheckState(0, isPreselected ? Qt::Checked : Qt::Unchecked);
    }
}

void SimulationSelectDialog::onSelectAll() {
    for (int i = 0; i < m_treeWidget->topLevelItemCount(); ++i) {
        m_treeWidget->topLevelItem(i)->setCheckState(0, Qt::Checked);
    }
}

void SimulationSelectDialog::onDeselectAll() {
    for (int i = 0; i < m_treeWidget->topLevelItemCount(); ++i) {
        m_treeWidget->topLevelItem(i)->setCheckState(0, Qt::Unchecked);
    }
}

std::vector<int> SimulationSelectDialog::getSelectedToolpathIds() const {
    std::vector<int> selected;
    for (int i = 0; i < m_treeWidget->topLevelItemCount(); ++i) {
        auto* item = m_treeWidget->topLevelItem(i);
        if (item->checkState(0) == Qt::Checked) {
            selected.push_back(item->data(0, Qt::UserRole).toInt());
        }
    }
    return selected;
}

void SimulationSelectDialog::onSimulateAnimated() {
    if (getSelectedToolpathIds().empty()) {
        QMessageBox::warning(this, tr("No Toolpaths Selected"),
                             tr("Please select at least one toolpath to simulate."));
        return;
    }
    m_runMode = SimulationRunMode::Animated;
    accept();
}

void SimulationSelectDialog::onSimulateFast() {
    if (getSelectedToolpathIds().empty()) {
        QMessageBox::warning(this, tr("No Toolpaths Selected"),
                             tr("Please select at least one toolpath to simulate."));
        return;
    }
    m_runMode = SimulationRunMode::Fast;
    accept();
}

} // namespace degmill::ui
