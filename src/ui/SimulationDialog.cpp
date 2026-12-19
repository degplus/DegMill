// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SimulationDialog.hpp"
#include "core/AppSettings.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QDialogButtonBox>
#include <QPushButton>

namespace degmill::ui {

SimulationDialog::SimulationDialog(
    QWidget* parent,
    const core::StockMaterial& stock,
    double minReliefZ,
    double maxReliefZ,
    int reliefPixelsX,
    int reliefPixelsY,
    bool hasSelectedVector
)
    : QDialog(parent),
      m_stock(stock),
      m_minReliefZ(minReliefZ),
      m_maxReliefZ(maxReliefZ),
      m_reliefPixelsX(std::max(1, reliefPixelsX)),
      m_reliefPixelsY(std::max(1, reliefPixelsY)),
      m_hasSelectedVector(hasSelectedVector) {
    setWindowTitle(tr("Toolpath Simulation - Block Definition"));
    setModal(true);
    resize(420, 480);
    setupUi();
}

void SimulationDialog::setupUi() {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(12, 12, 12, 12);

    // 1. Relief Dimensions Group
    auto* groupRelief = new QGroupBox(tr("Relief Dimensions"), this);
    auto* layoutRelief = new QVBoxLayout(groupRelief);
    layoutRelief->setSpacing(6);

    auto* lblZ = new QLabel(
        tr("Minimum height is %1 mm, maximum %2 mm")
            .arg(m_minReliefZ, 0, 'f', 3)
            .arg(m_maxReliefZ, 0, 'f', 3),
        groupRelief
    );
    lblZ->setStyleSheet(QStringLiteral("font-weight: bold; color: #2b5b84;"));

    const double physW = m_stock.width > 0.0 ? m_stock.width : 100.0;
    const double physH = m_stock.height > 0.0 ? m_stock.height : 100.0;
    auto* lblDims = new QLabel(
        tr("%1 mm width x %2 mm height (%3 x %4 pixels)")
            .arg(physW, 0, 'f', 3)
            .arg(physH, 0, 'f', 3)
            .arg(m_reliefPixelsX)
            .arg(m_reliefPixelsY),
        groupRelief
    );

    layoutRelief->addWidget(lblZ);
    layoutRelief->addWidget(lblDims);
    mainLayout->addWidget(groupRelief);

    // 2. Simulation Block Dimensions Group
    auto* groupBlock = new QGroupBox(tr("Simulation Block Dimensions"), this);
    auto* layoutBlock = new QGridLayout(groupBlock);
    layoutBlock->setSpacing(8);

    m_radioWholeModel = new QRadioButton(tr("Whole Model"), groupBlock);
    m_radioInsideVector = new QRadioButton(tr("Inside Selected Vector"), groupBlock);
    m_radioInsideVector->setEnabled(m_hasSelectedVector);
    m_radioWholeModel->setChecked(true);

    layoutBlock->addWidget(m_radioWholeModel, 0, 0);
    layoutBlock->addWidget(m_radioInsideVector, 0, 1);

    auto* lblZTop = new QLabel(tr("Top of block height:"), groupBlock);
    m_spinZTop = new QDoubleSpinBox(groupBlock);
    m_spinZTop->setRange(-500.0, 500.0);
    m_spinZTop->setDecimals(3);
    m_spinZTop->setSingleStep(0.5);
    const double defThickness = m_stock.thickness > 0.0 ? m_stock.thickness : 15.0;
    if (m_stock.zZero == core::ZZeroPosition::Top) {
        m_spinZTop->setValue(0.0);
    } else {
        m_spinZTop->setValue(defThickness);
    }
    m_spinZTop->setSuffix(QStringLiteral(" mm"));

    auto* lblZBottom = new QLabel(tr("Bottom of block height:"), groupBlock);
    m_spinZBottom = new QDoubleSpinBox(groupBlock);
    m_spinZBottom->setRange(-500.0, 500.0);
    m_spinZBottom->setDecimals(3);
    m_spinZBottom->setSingleStep(0.5);
    if (m_stock.zZero == core::ZZeroPosition::Top) {
        m_spinZBottom->setValue(-defThickness);
    } else {
        m_spinZBottom->setValue(0.0);
    }
    m_spinZBottom->setSuffix(QStringLiteral(" mm"));

    layoutBlock->addWidget(lblZTop, 1, 0);
    layoutBlock->addWidget(m_spinZTop, 1, 1);
    layoutBlock->addWidget(lblZBottom, 2, 0);
    layoutBlock->addWidget(m_spinZBottom, 2, 1);

    mainLayout->addWidget(groupBlock);

    // 3. Simulation Relief Resolution Group
    auto* groupRes = new QGroupBox(tr("Simulation Relief Resolution"), this);
    auto* layoutRes = new QGridLayout(groupRes);
    layoutRes->setSpacing(8);

    m_radioFast = new QRadioButton(tr("Fast"), groupRes);
    m_lblFastRes = new QLabel(tr("Resolution ~0.250 mm"), groupRes);

    m_radioStandard = new QRadioButton(tr("Standard"), groupRes);
    m_lblStandardRes = new QLabel(tr("Resolution ~0.124 mm"), groupRes);
    m_radioStandard->setChecked(true);

    m_radioHigh = new QRadioButton(tr("High Detail"), groupRes);
    m_lblHighRes = new QLabel(tr("Resolution ~0.062 mm"), groupRes);

    m_radioCustom = new QRadioButton(tr("Custom"), groupRes);
    m_lblCustomRes = new QLabel(tr("Resolution 1.000 mm"), groupRes);
    m_spinCustomPixelsPerMm = new QDoubleSpinBox(groupRes);
    m_spinCustomPixelsPerMm->setRange(0.05, 50.0);
    m_spinCustomPixelsPerMm->setDecimals(2);
    m_spinCustomPixelsPerMm->setValue(1.0);
    m_spinCustomPixelsPerMm->setSuffix(QStringLiteral(" pixels/mm"));
    m_spinCustomPixelsPerMm->setEnabled(false);

    layoutRes->addWidget(m_radioFast, 0, 0);
    layoutRes->addWidget(m_lblFastRes, 0, 1);
    layoutRes->addWidget(m_radioStandard, 1, 0);
    layoutRes->addWidget(m_lblStandardRes, 1, 1);
    layoutRes->addWidget(m_radioHigh, 2, 0);
    layoutRes->addWidget(m_lblHighRes, 2, 1);
    layoutRes->addWidget(m_radioCustom, 3, 0);
    layoutRes->addWidget(m_lblCustomRes, 3, 1);

    auto* customRow = new QHBoxLayout();
    customRow->addSpacing(24);
    customRow->addWidget(m_spinCustomPixelsPerMm);
    layoutRes->addLayout(customRow, 4, 0, 1, 2);

    mainLayout->addWidget(groupRes);

    // 4. Dialog Buttons
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setText(tr("Simulate"));
    btnBox->button(QDialogButtonBox::Ok)->setDefault(true);
    btnBox->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));

    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(m_radioFast, &QRadioButton::toggled, this, &SimulationDialog::onResolutionOptionChanged);
    connect(m_radioStandard, &QRadioButton::toggled, this, &SimulationDialog::onResolutionOptionChanged);
    connect(m_radioHigh, &QRadioButton::toggled, this, &SimulationDialog::onResolutionOptionChanged);
    connect(m_radioCustom, &QRadioButton::toggled, this, &SimulationDialog::onResolutionOptionChanged);
    connect(m_spinCustomPixelsPerMm, &QDoubleSpinBox::valueChanged, this, &SimulationDialog::onCustomPixelsPerMmChanged);

    const int simQual = core::AppSettings::instance().data().defaultSimQuality;
    if (simQual == 0) {
        m_radioFast->setChecked(true);
    } else if (simQual == 2) {
        m_radioHigh->setChecked(true);
    } else {
        m_radioStandard->setChecked(true);
    }
    onResolutionOptionChanged();

    mainLayout->addWidget(btnBox);
}

void SimulationDialog::onResolutionOptionChanged() {
    if (m_radioFast->isChecked()) {
        m_chosenResolutionMm = 0.25;
        m_spinCustomPixelsPerMm->setEnabled(false);
    } else if (m_radioStandard->isChecked()) {
        m_chosenResolutionMm = 0.124;
        m_spinCustomPixelsPerMm->setEnabled(false);
    } else if (m_radioHigh->isChecked()) {
        m_chosenResolutionMm = 0.062;
        m_spinCustomPixelsPerMm->setEnabled(false);
    } else if (m_radioCustom->isChecked()) {
        m_spinCustomPixelsPerMm->setEnabled(true);
        const double pxPerMm = m_spinCustomPixelsPerMm->value();
        m_chosenResolutionMm = pxPerMm > 0.0 ? (1.0 / pxPerMm) : 1.0;
        m_lblCustomRes->setText(tr("Resolution %1 mm").arg(m_chosenResolutionMm, 0, 'f', 3));
    }
}

void SimulationDialog::onCustomPixelsPerMmChanged(double pixelsPerMm) {
    if (pixelsPerMm > 0.0) {
        m_chosenResolutionMm = 1.0 / pixelsPerMm;
        m_lblCustomRes->setText(tr("Resolution %1 mm").arg(m_chosenResolutionMm, 0, 'f', 3));
    }
}

SimulationParams SimulationDialog::getParams() const {
    SimulationParams p;
    p.useWholeModel = m_radioWholeModel->isChecked();
    p.zTop = m_spinZTop->value();
    p.zBottom = m_spinZBottom->value();
    p.resolutionMm = m_chosenResolutionMm;
    return p;
}

} // namespace degmill::ui
