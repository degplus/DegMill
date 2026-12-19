// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "FitModelDialog.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QDialogButtonBox>
#include <QPushButton>

namespace degmill::ui {

FitModelDialog::FitModelDialog(QWidget* parent, bool hasSelection, core::Unit unit)
    : QDialog(parent) {
    setupUi(hasSelection, unit);
}

void FitModelDialog::setupUi(bool hasSelection, core::Unit unit) {
    setWindowTitle(tr("Fit Model to Vectors"));
    setFixedSize(380, 240);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);

    // Margin input
    auto* marginGroup = new QGroupBox(tr("Border / Margin"), this);
    auto* marginLay = new QHBoxLayout(marginGroup);

    const QString unitSuffix = (unit == core::Unit::Inches)
                               ? QStringLiteral(" in") : QStringLiteral(" mm");

    marginLay->addWidget(new QLabel(tr("Margin:"), this));
    m_spinMargin = new QDoubleSpinBox(this);
    m_spinMargin->setRange(0.0, 1000.0);
    m_spinMargin->setDecimals(1);
    m_spinMargin->setValue(10.0);
    m_spinMargin->setSuffix(unitSuffix);
    marginLay->addWidget(m_spinMargin);

    mainLayout->addWidget(marginGroup);

    // Vector Scope
    auto* scopeGroup = new QGroupBox(tr("Vectors to Enclose"), this);
    auto* scopeLay = new QVBoxLayout(scopeGroup);

    m_radioAllVectors = new QRadioButton(tr("All Vectors in Model"), this);
    m_radioSelectedVectors = new QRadioButton(tr("Selected Vectors Only"), this);

    if (hasSelection) {
        m_radioSelectedVectors->setChecked(true);
    } else {
        m_radioAllVectors->setChecked(true);
        m_radioSelectedVectors->setEnabled(false);
    }

    scopeLay->addWidget(m_radioAllVectors);
    scopeLay->addWidget(m_radioSelectedVectors);

    mainLayout->addWidget(scopeGroup);

    // Dialog buttons
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setText(tr("Fit Model"));
    btnBox->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(btnBox);
}

double FitModelDialog::getMargin() const {
    return m_spinMargin->value();
}

bool FitModelDialog::isSelectedOnly() const {
    return m_radioSelectedVectors->isChecked();
}

} // namespace degmill::ui
