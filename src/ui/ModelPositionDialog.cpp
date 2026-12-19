// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ModelPositionDialog.hpp"
#include <QVBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QFrame>

namespace degmill::ui {

ModelPositionDialog::ModelPositionDialog(QWidget* parent, core::OriginPosition currentOrigin)
    : QDialog(parent), m_currentOrigin(currentOrigin) {
    setupUi();
}

void ModelPositionDialog::setupUi() {
    setWindowTitle(tr("Set Model Position / Origin"));
    setFixedSize(420, 300);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(12);

    auto* originGroup = new QGroupBox(
        tr("Machining Origin — Work Zero (X=0, Y=0)"), this);
    auto* originOuter = new QVBoxLayout(originGroup);

    auto* frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("OriginFrame"));
    auto* grid = new QGridLayout(frame);
    grid->setSpacing(10);

    m_originGroup = new QButtonGroup(this);

    auto* rbTopLeft    = new QRadioButton(tr("Top-Left"),     frame);
    auto* rbTopRight   = new QRadioButton(tr("Top-Right"),    frame);
    auto* rbCenter     = new QRadioButton(tr("Center"),       frame);
    auto* rbBottomLeft = new QRadioButton(tr("Bottom-Left"),  frame);
    auto* rbBottomRight= new QRadioButton(tr("Bottom-Right"), frame);

    m_originGroup->addButton(rbTopLeft,     static_cast<int>(core::OriginPosition::TopLeft));
    m_originGroup->addButton(rbTopRight,    static_cast<int>(core::OriginPosition::TopRight));
    m_originGroup->addButton(rbCenter,      static_cast<int>(core::OriginPosition::Center));
    m_originGroup->addButton(rbBottomLeft,  static_cast<int>(core::OriginPosition::BottomLeft));
    m_originGroup->addButton(rbBottomRight, static_cast<int>(core::OriginPosition::BottomRight));

    switch (m_currentOrigin) {
        case core::OriginPosition::TopLeft:     rbTopLeft->setChecked(true);     break;
        case core::OriginPosition::TopRight:    rbTopRight->setChecked(true);    break;
        case core::OriginPosition::Center:      rbCenter->setChecked(true);      break;
        case core::OriginPosition::BottomRight: rbBottomRight->setChecked(true); break;
        default:                                rbBottomLeft->setChecked(true);  break;
    }

    grid->addWidget(rbTopLeft,     0, 0, Qt::AlignLeft);
    grid->addWidget(rbTopRight,    0, 2, Qt::AlignRight);
    grid->addWidget(rbCenter,      1, 1, Qt::AlignCenter);
    grid->addWidget(rbBottomLeft,  2, 0, Qt::AlignLeft);
    grid->addWidget(rbBottomRight, 2, 2, Qt::AlignRight);

    originOuter->addWidget(frame);
    mainLayout->addWidget(originGroup);

    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btnBox->button(QDialogButtonBox::Ok)->setText(tr("Set Origin"));
    btnBox->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    connect(btnBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(btnBox);
}

core::OriginPosition ModelPositionDialog::getOrigin() const {
    return static_cast<core::OriginPosition>(m_originGroup->checkedId());
}

} // namespace degmill::ui
