// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "MaterialSetupDialog.hpp"
#include "UnitSpinHelper.hpp"
#include "core/AppSettings.hpp"
#include <QApplication>
#include <QPalette>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFrame>
#include <algorithm>
#include <cmath>

namespace degmill::ui {

MaterialSetupDialog::MaterialSetupDialog(QWidget* parent,
                                         const core::StockMaterial& currentStock,
                                         double modelThickness)
    : QDialog(parent),
      m_stock(currentStock),
      m_modelThickness(std::max(0.0, modelThickness))
{
    m_displayUnit = core::AppSettings::instance().data().displayUnit;
    setupUi();
}

void MaterialSetupDialog::setupUi() {
    setWindowTitle(tr("Material Setup"));
    setFixedSize(440, 480);

    const bool isLight = QApplication::palette().color(QPalette::Window).lightness() > 128;

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(12);

    const QString unitSuffix = core::AppSettings::suffixForUnit(m_displayUnit);
    const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);

    // 1. Material Thickness Group
    auto* matGroup = new QGroupBox(tr("Material Thickness"), this);
    auto* matLayout = new QGridLayout(matGroup);

    matLayout->addWidget(new QLabel(tr("Material Thickness (d):"), this), 0, 0);
    m_spinMaterialThickness = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spinMaterialThickness, SpinUnitKind::CoarseLength,
                              std::max(0.1, m_modelThickness), 10000.0, 1.0, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinMaterialThickness,
                            m_stock.thickness > 0.0 ? m_stock.thickness : (m_modelThickness > 0.0 ? m_modelThickness : 25.0),
                            m_displayUnit, true);
    matLayout->addWidget(m_spinMaterialThickness, 0, 1);
    mainLayout->addWidget(matGroup);

    // 2. Material Z Zero Group
    auto* zZeroGroup = new QGroupBox(tr("Material Z Zero"), this);
    auto* zZeroLayout = new QVBoxLayout(zZeroGroup);

    m_radioZZeroTop = new QRadioButton(tr("Top of Material (Z = 0 at Stock Surface)"), this);
    m_radioZZeroBottom = new QRadioButton(tr("Bottom of Material (Z = 0 at Machine Bed)"), this);

    if (m_stock.zZero == core::ZZeroPosition::Bottom) {
        m_radioZZeroBottom->setChecked(true);
    } else {
        m_radioZZeroTop->setChecked(true);
    }

    zZeroLayout->addWidget(m_radioZZeroTop);
    zZeroLayout->addWidget(m_radioZZeroBottom);
    mainLayout->addWidget(zZeroGroup);

    // 3. Model Position in Material Group
    auto* posGroup = new QGroupBox(tr("Model Position in Material"), this);
    auto* posMainLayout = new QHBoxLayout(posGroup);

    auto* posLeftLayout = new QGridLayout();

    posLeftLayout->addWidget(new QLabel(tr("Model Thickness:"), this), 0, 0);
    m_lblModelThickness = new QLabel(
        QStringLiteral("%1%2").arg(core::AppSettings::mmToUnit(m_modelThickness, m_displayUnit), 0, 'f', dec).arg(unitSuffix),
        this);
    m_lblModelThickness->setStyleSheet(QStringLiteral("font-weight: bold; color: %1;")
        .arg(isLight ? QStringLiteral("#0284C7") : QStringLiteral("#4AA3DF")));
    posLeftLayout->addWidget(m_lblModelThickness, 0, 1);

    posLeftLayout->addWidget(new QLabel(tr("Top Offset:"), this), 1, 0);
    m_spinTopOffset = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spinTopOffset, SpinUnitKind::CoarseLength, 0.0, 10000.0, 0.5, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinTopOffset, m_stock.topOffset, m_displayUnit, true);
    posLeftLayout->addWidget(m_spinTopOffset, 1, 1);

    posLeftLayout->addWidget(new QLabel(tr("Bottom Offset:"), this), 2, 0);
    m_spinBottomOffset = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spinBottomOffset, SpinUnitKind::CoarseLength, 0.0, 10000.0, 0.5, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinBottomOffset, m_stock.bottomOffset, m_displayUnit, true);
    posLeftLayout->addWidget(m_spinBottomOffset, 2, 1);

    posMainLayout->addLayout(posLeftLayout, 1);

    // Vertical slider for model position inside block
    auto* sliderContainer = new QVBoxLayout();
    sliderContainer->setAlignment(Qt::AlignCenter);

    auto* lblTop = new QLabel(tr("Top"), this);
    lblTop->setAlignment(Qt::AlignCenter);
    lblTop->setStyleSheet(QStringLiteral("font-size: 10px; color: %1;")
        .arg(isLight ? QStringLiteral("#64748B") : QStringLiteral("#A1A1AA")));
    sliderContainer->addWidget(lblTop);

    m_sliderModelPosition = new QSlider(Qt::Vertical, this);
    m_sliderModelPosition->setRange(0, 1000);
    m_sliderModelPosition->setTickPosition(QSlider::TicksBothSides);
    m_sliderModelPosition->setTickInterval(250);
    sliderContainer->addWidget(m_sliderModelPosition, 1, Qt::AlignHCenter);

    auto* lblBottom = new QLabel(tr("Bottom"), this);
    lblBottom->setAlignment(Qt::AlignCenter);
    lblBottom->setStyleSheet(QStringLiteral("font-size: 10px; color: %1;")
        .arg(isLight ? QStringLiteral("#64748B") : QStringLiteral("#A1A1AA")));
    sliderContainer->addWidget(lblBottom);

    posMainLayout->addLayout(sliderContainer);
    mainLayout->addWidget(posGroup);

    // 4. Buttons
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setText(tr("OK"));
    btnBox->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(btnBox);

    // Signals
    connect(m_spinMaterialThickness, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &MaterialSetupDialog::onMaterialThicknessChanged);
    connect(m_spinTopOffset, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &MaterialSetupDialog::onTopOffsetChanged);
    connect(m_spinBottomOffset, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &MaterialSetupDialog::onBottomOffsetChanged);
    connect(m_sliderModelPosition, &QSlider::valueChanged,
            this, &MaterialSetupDialog::onSliderPositionChanged);
    connect(m_radioZZeroTop, &QRadioButton::toggled,
            this, &MaterialSetupDialog::onZZeroToggled);

    updateOffsetLimits();
    syncSliderFromOffsets();
}

void MaterialSetupDialog::updateOffsetLimits() {
    const double matThickMm = UnitSpinHelper::readMm(m_spinMaterialThickness, m_displayUnit);
    const double slackMm = std::max(0.0, matThickMm - m_modelThickness);
    const double slackDisp = core::AppSettings::mmToUnit(slackMm, m_displayUnit);

    m_spinTopOffset->setMaximum(slackDisp);
    m_spinBottomOffset->setMaximum(slackDisp);

    double topMm = UnitSpinHelper::readMm(m_spinTopOffset, m_displayUnit);
    if (topMm > slackMm) {
        topMm = slackMm;
        UnitSpinHelper::writeMm(m_spinTopOffset, topMm, m_displayUnit);
    }
    UnitSpinHelper::writeMm(m_spinBottomOffset, std::max(0.0, slackMm - topMm), m_displayUnit);
}

void MaterialSetupDialog::syncSliderFromOffsets() {
    const double matThickMm = UnitSpinHelper::readMm(m_spinMaterialThickness, m_displayUnit);
    const double slackMm = std::max(0.0, matThickMm - m_modelThickness);
    if (slackMm <= 1e-6) {
        m_sliderModelPosition->setValue(1000);
        return;
    }

    const double bottomMm = UnitSpinHelper::readMm(m_spinBottomOffset, m_displayUnit);
    const double ratio = std::clamp(bottomMm / slackMm, 0.0, 1.0);
    m_sliderModelPosition->setValue(static_cast<int>(std::round(ratio * 1000.0)));
}

void MaterialSetupDialog::onMaterialThicknessChanged(double /*val*/) {
    if (m_updating) return;
    m_updating = true;
    updateOffsetLimits();
    syncSliderFromOffsets();
    m_updating = false;
}

void MaterialSetupDialog::onTopOffsetChanged(double val) {
    if (m_updating) return;
    m_updating = true;
    const double matThickMm = UnitSpinHelper::readMm(m_spinMaterialThickness, m_displayUnit);
    const double slackMm = std::max(0.0, matThickMm - m_modelThickness);
    const double clampedTopMm = std::clamp(core::AppSettings::unitToMm(val, m_displayUnit), 0.0, slackMm);
    const double bottomMm = std::max(0.0, slackMm - clampedTopMm);
    UnitSpinHelper::writeMm(m_spinBottomOffset, bottomMm, m_displayUnit);
    syncSliderFromOffsets();
    m_updating = false;
}

void MaterialSetupDialog::onBottomOffsetChanged(double val) {
    if (m_updating) return;
    m_updating = true;
    const double matThickMm = UnitSpinHelper::readMm(m_spinMaterialThickness, m_displayUnit);
    const double slackMm = std::max(0.0, matThickMm - m_modelThickness);
    const double clampedBottomMm = std::clamp(core::AppSettings::unitToMm(val, m_displayUnit), 0.0, slackMm);
    const double topMm = std::max(0.0, slackMm - clampedBottomMm);
    UnitSpinHelper::writeMm(m_spinTopOffset, topMm, m_displayUnit);
    syncSliderFromOffsets();
    m_updating = false;
}

void MaterialSetupDialog::onSliderPositionChanged(int sliderVal) {
    if (m_updating) return;
    m_updating = true;
    const double matThickMm = UnitSpinHelper::readMm(m_spinMaterialThickness, m_displayUnit);
    const double slackMm = std::max(0.0, matThickMm - m_modelThickness);
    const double ratio = static_cast<double>(sliderVal) / 1000.0;
    const double bottomMm = slackMm * ratio;
    const double topMm = slackMm * (1.0 - ratio);
    UnitSpinHelper::writeMm(m_spinBottomOffset, bottomMm, m_displayUnit);
    UnitSpinHelper::writeMm(m_spinTopOffset, topMm, m_displayUnit);
    m_updating = false;
}

void MaterialSetupDialog::onZZeroToggled() {
    m_stock.zZero = m_radioZZeroBottom->isChecked()
                    ? core::ZZeroPosition::Bottom
                    : core::ZZeroPosition::Top;
}

core::StockMaterial MaterialSetupDialog::getStockMaterial() const {
    core::StockMaterial s = m_stock;
    s.thickness      = UnitSpinHelper::readMm(m_spinMaterialThickness, m_displayUnit);
    s.zZero          = m_radioZZeroBottom->isChecked()
                       ? core::ZZeroPosition::Bottom
                       : core::ZZeroPosition::Top;
    s.modelThickness = m_modelThickness;
    s.topOffset      = UnitSpinHelper::readMm(m_spinTopOffset, m_displayUnit);
    s.bottomOffset   = UnitSpinHelper::readMm(m_spinBottomOffset, m_displayUnit);
    return s;
}

} // namespace degmill::ui
