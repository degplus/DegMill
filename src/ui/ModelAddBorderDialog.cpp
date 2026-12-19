// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ModelAddBorderDialog.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QButtonGroup>

namespace degmill::ui {

ModelAddBorderDialog::ModelAddBorderDialog(QWidget* parent, const core::StockMaterial& currentStock)
    : QDialog(parent), m_currentStock(currentStock) {
    setWindowTitle(tr("Add Border"));
    setupUi();
    updatePreview();
}

void ModelAddBorderDialog::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);

    // Current Size Information
    auto* groupCurrent = new QGroupBox(tr("Current Model Size"), this);
    auto* currentLayout = new QVBoxLayout(groupCurrent);
    m_labelCurrentSize = new QLabel(
        tr("Width: %1 mm   |   Height: %2 mm")
            .arg(m_currentStock.width, 0, 'f', 2)
            .arg(m_currentStock.height, 0, 'f', 2),
        groupCurrent);
    currentLayout->addWidget(m_labelCurrentSize);
    mainLayout->addWidget(groupCurrent);

    // Border Settings Group
    auto* groupSettings = new QGroupBox(tr("Border Dimensions"), this);
    auto* settingsLayout = new QVBoxLayout(groupSettings);

    auto* modeGroup = new QButtonGroup(this);
    m_radioSymmetrical = new QRadioButton(tr("Symmetrical Border (All 4 Sides)"), groupSettings);
    m_radioIndividual = new QRadioButton(tr("Individual Borders"), groupSettings);
    m_radioSymmetrical->setChecked(true);
    modeGroup->addButton(m_radioSymmetrical);
    modeGroup->addButton(m_radioIndividual);

    settingsLayout->addWidget(m_radioSymmetrical);

    auto* symLayout = new QHBoxLayout();
    symLayout->setContentsMargins(20, 0, 0, 0);
    symLayout->addWidget(new QLabel(tr("Border Width:"), groupSettings));
    m_spinSymmetric = new QDoubleSpinBox(groupSettings);
    m_spinSymmetric->setRange(0.0, 10000.0);
    m_spinSymmetric->setValue(10.0);
    m_spinSymmetric->setDecimals(2);
    m_spinSymmetric->setSuffix(QStringLiteral(" mm"));
    symLayout->addWidget(m_spinSymmetric);
    settingsLayout->addLayout(symLayout);

    settingsLayout->addSpacing(8);
    settingsLayout->addWidget(m_radioIndividual);

    auto* indLayout = new QGridLayout();
    indLayout->setContentsMargins(20, 0, 0, 0);

    m_spinLeft = new QDoubleSpinBox(groupSettings);
    m_spinRight = new QDoubleSpinBox(groupSettings);
    m_spinTop = new QDoubleSpinBox(groupSettings);
    m_spinBottom = new QDoubleSpinBox(groupSettings);

    for (auto* spin : {m_spinLeft, m_spinRight, m_spinTop, m_spinBottom}) {
        spin->setRange(0.0, 10000.0);
        spin->setValue(10.0);
        spin->setDecimals(2);
        spin->setSuffix(QStringLiteral(" mm"));
        spin->setEnabled(false);
    }

    indLayout->addWidget(new QLabel(tr("Left:"), groupSettings), 0, 0);
    indLayout->addWidget(m_spinLeft, 0, 1);
    indLayout->addWidget(new QLabel(tr("Right:"), groupSettings), 0, 2);
    indLayout->addWidget(m_spinRight, 0, 3);

    indLayout->addWidget(new QLabel(tr("Bottom:"), groupSettings), 1, 0);
    indLayout->addWidget(m_spinBottom, 1, 1);
    indLayout->addWidget(new QLabel(tr("Top:"), groupSettings), 1, 2);
    indLayout->addWidget(m_spinTop, 1, 3);

    settingsLayout->addLayout(indLayout);
    mainLayout->addWidget(groupSettings);

    // Preview Resulting Size
    auto* groupPreview = new QGroupBox(tr("Resulting Model Size"), this);
    auto* previewLayout = new QVBoxLayout(groupPreview);
    m_labelNewSize = new QLabel(groupPreview);
    m_labelNewSize->setStyleSheet(QStringLiteral("font-weight: bold; color: #FF8C00;"));
    previewLayout->addWidget(m_labelNewSize);
    mainLayout->addWidget(groupPreview);

    // Dialog Buttons
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    mainLayout->addWidget(btnBox);

    connect(m_radioSymmetrical, &QRadioButton::toggled, this, &ModelAddBorderDialog::onModeChanged);
    connect(m_spinSymmetric, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ModelAddBorderDialog::onBorderValuesChanged);
    connect(m_spinLeft, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ModelAddBorderDialog::onBorderValuesChanged);
    connect(m_spinRight, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ModelAddBorderDialog::onBorderValuesChanged);
    connect(m_spinTop, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ModelAddBorderDialog::onBorderValuesChanged);
    connect(m_spinBottom, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ModelAddBorderDialog::onBorderValuesChanged);

    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void ModelAddBorderDialog::onModeChanged() {
    const bool isSym = m_radioSymmetrical->isChecked();
    m_spinSymmetric->setEnabled(isSym);
    m_spinLeft->setEnabled(!isSym);
    m_spinRight->setEnabled(!isSym);
    m_spinTop->setEnabled(!isSym);
    m_spinBottom->setEnabled(!isSym);

    if (isSym) {
        m_spinLeft->setValue(m_spinSymmetric->value());
        m_spinRight->setValue(m_spinSymmetric->value());
        m_spinTop->setValue(m_spinSymmetric->value());
        m_spinBottom->setValue(m_spinSymmetric->value());
    }

    updatePreview();
}

void ModelAddBorderDialog::onBorderValuesChanged() {
    if (m_radioSymmetrical->isChecked()) {
        const double val = m_spinSymmetric->value();
        m_spinLeft->blockSignals(true);
        m_spinRight->blockSignals(true);
        m_spinTop->blockSignals(true);
        m_spinBottom->blockSignals(true);

        m_spinLeft->setValue(val);
        m_spinRight->setValue(val);
        m_spinTop->setValue(val);
        m_spinBottom->setValue(val);

        m_spinLeft->blockSignals(false);
        m_spinRight->blockSignals(false);
        m_spinTop->blockSignals(false);
        m_spinBottom->blockSignals(false);
    }
    updatePreview();
}

void ModelAddBorderDialog::updatePreview() {
    const double newW = m_currentStock.width + leftBorder() + rightBorder();
    const double newH = m_currentStock.height + topBorder() + bottomBorder();
    m_labelNewSize->setText(
        tr("New Width: %1 mm   |   New Height: %2 mm")
            .arg(newW, 0, 'f', 2)
            .arg(newH, 0, 'f', 2));
}

double ModelAddBorderDialog::leftBorder() const {
    return m_radioSymmetrical->isChecked() ? m_spinSymmetric->value() : m_spinLeft->value();
}

double ModelAddBorderDialog::rightBorder() const {
    return m_radioSymmetrical->isChecked() ? m_spinSymmetric->value() : m_spinRight->value();
}

double ModelAddBorderDialog::topBorder() const {
    return m_radioSymmetrical->isChecked() ? m_spinSymmetric->value() : m_spinTop->value();
}

double ModelAddBorderDialog::bottomBorder() const {
    return m_radioSymmetrical->isChecked() ? m_spinSymmetric->value() : m_spinBottom->value();
}

} // namespace degmill::ui
