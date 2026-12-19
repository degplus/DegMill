// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ModelSizeDialog.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFrame>
#include <cmath>

namespace degmill::ui {

ModelSizeDialog::ModelSizeDialog(QWidget* parent, const core::StockMaterial& currentStock)
    : QDialog(parent), m_currentStock(currentStock) {
    setupUi();
}

void ModelSizeDialog::setupUi() {
    setWindowTitle(tr("Set Model Size"));
    setFixedSize(480, 520);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);

    // --- Current vs New Dimensions ---
    auto* dimGroup  = new QGroupBox(tr("Model Dimensions"), this);
    auto* dimLayout = new QGridLayout(dimGroup);

    const QString unitSuffix = (m_currentStock.unit == core::Unit::Inches)
                               ? QStringLiteral(" in") : QStringLiteral(" mm");

    auto makeSpinBox = [&](double val) {
        auto* sb = new QDoubleSpinBox(this);
        sb->setRange(1.0, 50000.0);
        sb->setDecimals(1);
        sb->setValue(val);
        sb->setSuffix(unitSuffix);
        return sb;
    };

    dimLayout->addWidget(new QLabel(tr("Width (X):"),     this), 0, 0);
    m_spinWidth     = makeSpinBox(m_currentStock.width);     dimLayout->addWidget(m_spinWidth,     0, 1);

    dimLayout->addWidget(new QLabel(tr("Height (Y):"),    this), 1, 0);
    m_spinHeight    = makeSpinBox(m_currentStock.height);    dimLayout->addWidget(m_spinHeight,    1, 1);

    dimLayout->addWidget(new QLabel(tr("Thickness (Z):"), this), 2, 0);
    m_spinThickness = makeSpinBox(m_currentStock.thickness); dimLayout->addWidget(m_spinThickness, 2, 1);
    m_spinThickness->setRange(0.1, 5000.0);

    // Units
    auto* unitRow = new QWidget(this);
    auto* unitLay = new QHBoxLayout(unitRow);
    unitLay->setContentsMargins(0, 0, 0, 0);
    m_radioMm     = new QRadioButton(tr("Millimeters (mm)"), this);
    m_radioInches = new QRadioButton(tr("Inches (in)"),      this);
    m_radioMm->setChecked(m_currentStock.unit == core::Unit::Millimeters);
    m_radioInches->setChecked(m_currentStock.unit == core::Unit::Inches);
    unitLay->addWidget(m_radioMm);
    unitLay->addWidget(m_radioInches);
    dimLayout->addWidget(new QLabel(tr("Units:"), this), 3, 0);
    dimLayout->addWidget(unitRow, 3, 1);

    mainLayout->addWidget(dimGroup);

    // --- 9-Point Anchor Selector (3x3 anchor matrix) ---
    auto* anchorGroup = new QGroupBox(tr("Expansion / Shrink Anchor Point"), this);
    auto* anchorOuter = new QVBoxLayout(anchorGroup);

    auto* anchorFrame = new QFrame(this);
    anchorFrame->setObjectName(QStringLiteral("OriginFrame"));
    auto* grid = new QGridLayout(anchorFrame);
    grid->setSpacing(8);

    m_anchorGroup = new QButtonGroup(this);

    auto addAnchorBtn = [&](const QString& label, core::AnchorPosition pos, int row, int col) {
        auto* rb = new QRadioButton(label, anchorFrame);
        m_anchorGroup->addButton(rb, static_cast<int>(pos));
        grid->addWidget(rb, row, col, Qt::AlignCenter);
        return rb;
    };

    addAnchorBtn(tr("Top-L"),   core::AnchorPosition::TopLeft,      0, 0);
    addAnchorBtn(tr("Top-C"),   core::AnchorPosition::TopCenter,    0, 1);
    addAnchorBtn(tr("Top-R"),   core::AnchorPosition::TopRight,     0, 2);

    addAnchorBtn(tr("Mid-L"),   core::AnchorPosition::MidLeft,      1, 0);
    auto* rbCenter = addAnchorBtn(tr("Center"),  core::AnchorPosition::Center,       1, 1);
    addAnchorBtn(tr("Mid-R"),   core::AnchorPosition::MidRight,     1, 2);

    auto* rbBotL = addAnchorBtn(tr("Bot-L"),   core::AnchorPosition::BottomLeft,   2, 0);
    addAnchorBtn(tr("Bot-C"),   core::AnchorPosition::BottomCenter, 2, 1);
    addAnchorBtn(tr("Bot-R"),   core::AnchorPosition::BottomRight,  2, 2);

    if (m_currentStock.origin == core::OriginPosition::BottomLeft) {
        rbBotL->setChecked(true);
    } else {
        rbCenter->setChecked(true);
    }

    anchorOuter->addWidget(anchorFrame);
    mainLayout->addWidget(anchorGroup);

    // --- Relief Resolution ---
    auto* resGroup = new QGroupBox(tr("3D Relief Matrix Resolution"), this);
    auto* resLay   = new QVBoxLayout(resGroup);
    auto* sliderRow = new QHBoxLayout();

    m_sliderResolution = new QSlider(Qt::Horizontal, this);
    m_sliderResolution->setRange(500, 4000);
    m_sliderResolution->setSingleStep(500);
    m_sliderResolution->setValue(m_currentStock.resolutionLevel > 0 ? m_currentStock.resolutionLevel : 2000);

    m_labelResolutionValue = new QLabel(this);
    sliderRow->addWidget(m_sliderResolution);
    sliderRow->addWidget(m_labelResolutionValue);
    resLay->addLayout(sliderRow);
    mainLayout->addWidget(resGroup);

    // --- Buttons ---
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setText(tr("Apply / Resize"));
    btnBox->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(btnBox);

    // --- Connections ---
    connect(m_spinWidth,  QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ModelSizeDialog::onDimensionsChanged);
    connect(m_spinHeight, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ModelSizeDialog::onDimensionsChanged);
    connect(m_sliderResolution, &QSlider::valueChanged,
            this, &ModelSizeDialog::onResolutionChanged);
    connect(m_radioMm,    &QRadioButton::toggled, this, &ModelSizeDialog::onUnitToggled);

    onResolutionChanged(m_sliderResolution->value());
}

void ModelSizeDialog::onDimensionsChanged() {
    onResolutionChanged(m_sliderResolution->value());
}

void ModelSizeDialog::onResolutionChanged(int value) {
    const double w = m_spinWidth->value();
    const double h = m_spinHeight->value();
    int gw = value, gh = value;
    if (w > 0.0 && h > 0.0) {
        if (w >= h) gh = static_cast<int>(std::round(value * (h / w)));
        else        gw = static_cast<int>(std::round(value * (w / h)));
    }
    const double mp = (static_cast<double>(gw) * gh) / 1'000'000.0;
    m_labelResolutionValue->setText(
        tr("%1 x %2 (%3 Mpts)").arg(gw).arg(gh).arg(mp, 0, 'f', 1));
}

void ModelSizeDialog::onUnitToggled() {
    const QString sfx = m_radioMm->isChecked() ? QStringLiteral(" mm") : QStringLiteral(" in");
    m_spinWidth->setSuffix(sfx);
    m_spinHeight->setSuffix(sfx);
    m_spinThickness->setSuffix(sfx);
}

double ModelSizeDialog::getNewWidth() const {
    return m_spinWidth->value();
}

double ModelSizeDialog::getNewHeight() const {
    return m_spinHeight->value();
}

double ModelSizeDialog::getNewThickness() const {
    return m_spinThickness->value();
}

core::AnchorPosition ModelSizeDialog::getAnchor() const {
    return static_cast<core::AnchorPosition>(m_anchorGroup->checkedId());
}

int ModelSizeDialog::getResolution() const {
    return m_sliderResolution->value();
}

} // namespace degmill::ui
