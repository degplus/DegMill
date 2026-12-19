// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ModelSetupDialog.hpp"
#include "core/AppSettings.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFrame>
#include <QSettings>
#include <cmath>

namespace degmill::ui {

ModelSetupDialog::ModelSetupDialog(QWidget* parent, const core::StockMaterial& initialStock)
    : QDialog(parent), m_stock(initialStock) {
    loadSettings();
    setupUi();
}

void ModelSetupDialog::loadSettings() {
    const auto& appPrefs = core::AppSettings::instance().data();
    m_stock.unit = appPrefs.displayUnit;
    m_decimals = core::AppSettings::decimalsForUnit(m_stock.unit);

    QSettings settings = core::AppSettings::createSettings();
    if (settings.contains(QStringLiteral("ModelSetup/Width"))) {
        double w = settings.value(QStringLiteral("ModelSetup/Width"), m_stock.width).toDouble();
        double h = settings.value(QStringLiteral("ModelSetup/Height"), m_stock.height).toDouble();
        int originVal = settings.value(QStringLiteral("ModelSetup/Origin"), static_cast<int>(m_stock.origin)).toInt();
        int resVal = settings.value(QStringLiteral("ModelSetup/Resolution"), m_stock.resolutionLevel).toInt();

        if (w > 0.0) m_stock.width = w;
        if (h > 0.0) m_stock.height = h;
        m_stock.origin = static_cast<core::OriginPosition>(originVal);
        if (resVal > 0) m_stock.resolutionLevel = resVal;
    }
    m_activeDisplayUnit = m_stock.unit;
}

void ModelSetupDialog::saveSettings() {
    const core::Unit chosenUnit = m_radioMm->isChecked() ? core::Unit::Millimeters : core::Unit::Inches;
    const double widthMm = core::AppSettings::unitToMm(m_spinWidth->value(), chosenUnit);
    const double heightMm = core::AppSettings::unitToMm(m_spinHeight->value(), chosenUnit);

    QSettings settings = core::AppSettings::createSettings();
    settings.setValue(QStringLiteral("ModelSetup/Width"), widthMm);
    settings.setValue(QStringLiteral("ModelSetup/Height"), heightMm);
    settings.setValue(QStringLiteral("ModelSetup/Unit"), static_cast<int>(chosenUnit));
    settings.setValue(QStringLiteral("ModelSetup/Origin"), m_originGroup ? m_originGroup->checkedId() : static_cast<int>(core::OriginPosition::BottomLeft));
    settings.setValue(QStringLiteral("ModelSetup/Resolution"), m_sliderResolution->value());
}

void ModelSetupDialog::accept() {
    saveSettings();
    QDialog::accept();
}

void ModelSetupDialog::setupUi() {
    setWindowTitle(tr("Set Model Size"));
    setFixedSize(500, 420);

    auto* mainLayout = new QVBoxLayout(this);

    // --- Dimensions ---
    auto* dimGroup  = new QGroupBox(tr("Model Dimensions"), this);
    auto* dimLayout = new QGridLayout(dimGroup);

    const QString unitSuffix = core::AppSettings::suffixForUnit(m_activeDisplayUnit);

    auto makeSpinBox = [&](double valMm) {
        auto* sb = new QDoubleSpinBox(this);
        sb->setRange(core::AppSettings::mmToUnit(1.0, m_activeDisplayUnit),
                     core::AppSettings::mmToUnit(10000.0, m_activeDisplayUnit));
        sb->setDecimals(m_decimals);
        sb->setValue(core::AppSettings::mmToUnit(valMm, m_activeDisplayUnit));
        sb->setSuffix(unitSuffix);
        return sb;
    };

    dimLayout->addWidget(new QLabel(tr("Width (X):"),  this), 0, 0);
    m_spinWidth     = makeSpinBox(m_stock.width);  dimLayout->addWidget(m_spinWidth,  0, 1);

    dimLayout->addWidget(new QLabel(tr("Height (Y):"), this), 1, 0);
    m_spinHeight    = makeSpinBox(m_stock.height); dimLayout->addWidget(m_spinHeight, 1, 1);

    // Units
    auto* unitRow = new QWidget(this);
    auto* unitLay = new QHBoxLayout(unitRow);
    unitLay->setContentsMargins(0, 0, 0, 0);
    m_radioMm     = new QRadioButton(tr("Millimeters (mm)"), this);
    m_radioInches = new QRadioButton(tr("Inches (in)"),      this);
    m_radioMm->setChecked(m_stock.unit == core::Unit::Millimeters);
    m_radioInches->setChecked(m_stock.unit == core::Unit::Inches);
    unitLay->addWidget(m_radioMm);
    unitLay->addWidget(m_radioInches);
    dimLayout->addWidget(new QLabel(tr("Units:"), this), 2, 0);
    dimLayout->addWidget(unitRow, 2, 1);

    mainLayout->addWidget(dimGroup);

    // --- 5-Point Origin ---
    auto* originGroup = new QGroupBox(
        tr("Machining Origin — Work Zero (X=0, Y=0)"), this);
    auto* originOuter = new QVBoxLayout(originGroup);

    auto* frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("OriginFrame"));
    auto* grid = new QGridLayout(frame);

    m_originGroup    = new QButtonGroup(this);
    m_radioTopLeft   = new QRadioButton(tr("Top-Left"),    frame);
    m_radioTopRight  = new QRadioButton(tr("Top-Right"),   frame);
    m_radioCenter    = new QRadioButton(tr("Center"),      frame);
    m_radioBottomLeft  = new QRadioButton(tr("Bottom-Left (default)"), frame);
    m_radioBottomRight = new QRadioButton(tr("Bottom-Right"),          frame);

    m_originGroup->addButton(m_radioTopLeft,    static_cast<int>(core::OriginPosition::TopLeft));
    m_originGroup->addButton(m_radioTopRight,   static_cast<int>(core::OriginPosition::TopRight));
    m_originGroup->addButton(m_radioCenter,     static_cast<int>(core::OriginPosition::Center));
    m_originGroup->addButton(m_radioBottomLeft, static_cast<int>(core::OriginPosition::BottomLeft));
    m_originGroup->addButton(m_radioBottomRight,static_cast<int>(core::OriginPosition::BottomRight));

    switch (m_stock.origin) {
        case core::OriginPosition::TopLeft:    m_radioTopLeft->setChecked(true);    break;
        case core::OriginPosition::TopRight:   m_radioTopRight->setChecked(true);   break;
        case core::OriginPosition::Center:     m_radioCenter->setChecked(true);     break;
        case core::OriginPosition::BottomRight:m_radioBottomRight->setChecked(true);break;
        default:                               m_radioBottomLeft->setChecked(true); break;
    }

    grid->addWidget(m_radioTopLeft,    0, 0, Qt::AlignLeft);
    grid->addWidget(m_radioTopRight,   0, 2, Qt::AlignRight);
    grid->addWidget(m_radioCenter,     1, 1, Qt::AlignCenter);
    grid->addWidget(m_radioBottomLeft, 2, 0, Qt::AlignLeft);
    grid->addWidget(m_radioBottomRight,2, 2, Qt::AlignRight);

    originOuter->addWidget(frame);
    mainLayout->addWidget(originGroup);

    // --- Relief Resolution ---
    auto* resGroup = new QGroupBox(tr("3D Relief Matrix Resolution"), this);
    auto* resLay   = new QVBoxLayout(resGroup);
    auto* sliderRow = new QHBoxLayout();

    m_sliderResolution = new QSlider(Qt::Horizontal, this);
    m_sliderResolution->setRange(500, 4000);
    m_sliderResolution->setSingleStep(500);
    m_sliderResolution->setValue(m_stock.resolutionLevel > 0 ? m_stock.resolutionLevel : 2000);

    m_labelResolutionValue = new QLabel(this);
    sliderRow->addWidget(m_sliderResolution);
    sliderRow->addWidget(m_labelResolutionValue);
    resLay->addLayout(sliderRow);
    mainLayout->addWidget(resGroup);

    // --- Buttons ---
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setText(tr("Create Model"));
    btnBox->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(btnBox);

    // --- Connections ---
    connect(m_spinWidth,  QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ModelSetupDialog::onDimensionsChanged);
    connect(m_spinHeight, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ModelSetupDialog::onDimensionsChanged);
    connect(m_sliderResolution, &QSlider::valueChanged,
            this, &ModelSetupDialog::onResolutionChanged);
    connect(m_radioMm,    &QRadioButton::toggled, this, &ModelSetupDialog::onUnitToggled);
    connect(m_originGroup,&QButtonGroup::idClicked,this, &ModelSetupDialog::onOriginButtonClicked);

    onResolutionChanged(m_sliderResolution->value());
}

void ModelSetupDialog::onDimensionsChanged() {
    onResolutionChanged(m_sliderResolution->value());
}

void ModelSetupDialog::onResolutionChanged(int value) {
    const double w = m_spinWidth->value();
    const double h = m_spinHeight->value();
    int gw = value, gh = value;
    if (w > 0.0 && h > 0.0) {
        if (w >= h) gh = static_cast<int>(std::round(value * (h / w)));
        else        gw = static_cast<int>(std::round(value * (w / h)));
    }
    const double mp = (static_cast<double>(gw) * gh) / 1'000'000.0;
    m_labelResolutionValue->setText(
        tr("%1 x %2  (%3 Mpts)").arg(gw).arg(gh).arg(mp, 0, 'f', 1));
}

void ModelSetupDialog::onUnitToggled() {
    const core::Unit nextUnit = m_radioMm->isChecked() ? core::Unit::Millimeters : core::Unit::Inches;
    if (nextUnit == m_activeDisplayUnit) return;

    const double wMm = core::AppSettings::unitToMm(m_spinWidth->value(), m_activeDisplayUnit);
    const double hMm = core::AppSettings::unitToMm(m_spinHeight->value(), m_activeDisplayUnit);
    m_activeDisplayUnit = nextUnit;
    m_decimals = core::AppSettings::decimalsForUnit(nextUnit);

    const QString sfx = core::AppSettings::suffixForUnit(nextUnit);
    const double minV = core::AppSettings::mmToUnit(1.0, nextUnit);
    const double maxV = core::AppSettings::mmToUnit(10000.0, nextUnit);
    const double stepV = (nextUnit == core::Unit::Inches) ? 0.1 : 1.0;

    {
        QSignalBlocker bW(m_spinWidth);
        QSignalBlocker bH(m_spinHeight);
        m_spinWidth->setRange(minV, maxV);
        m_spinHeight->setRange(minV, maxV);
        m_spinWidth->setDecimals(m_decimals);
        m_spinHeight->setDecimals(m_decimals);
        m_spinWidth->setSingleStep(stepV);
        m_spinHeight->setSingleStep(stepV);
        m_spinWidth->setSuffix(sfx);
        m_spinHeight->setSuffix(sfx);
        m_spinWidth->setValue(core::AppSettings::mmToUnit(wMm, nextUnit));
        m_spinHeight->setValue(core::AppSettings::mmToUnit(hMm, nextUnit));
    }
    onResolutionChanged(m_sliderResolution->value());
}

void ModelSetupDialog::onOriginButtonClicked(int id) {
    m_stock.origin = static_cast<core::OriginPosition>(id);
}

core::StockMaterial ModelSetupDialog::getStockMaterial() const {
    core::StockMaterial s;
    const core::Unit chosenUnit = m_radioMm->isChecked() ? core::Unit::Millimeters : core::Unit::Inches;
    s.width          = core::AppSettings::unitToMm(m_spinWidth->value(), chosenUnit);
    s.height         = core::AppSettings::unitToMm(m_spinHeight->value(), chosenUnit);
    s.thickness      = 0.0; // New model starts planar at Z=0; configured via Material Setup
    s.unit           = chosenUnit;
    s.resolutionLevel= m_sliderResolution->value();
    s.origin         = static_cast<core::OriginPosition>(m_originGroup->checkedId());
    return s;
}

} // namespace degmill::ui
