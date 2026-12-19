// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ColorPaletteBar.hpp"
#include <QHBoxLayout>
#include <QColorDialog>
#include <QLabel>

namespace degmill::ui {

ColorPaletteBar::ColorPaletteBar(QWidget* parent) : QWidget(parent) {
    setFixedHeight(30);
    setupUi();
}

void ColorPaletteBar::setupUi() {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 2, 6, 2);
    layout->setSpacing(4);

    auto* lbl = new QLabel(tr("Color:"), this);
    lbl->setStyleSheet(QStringLiteral("color: #a0a0a0; font-size: 11px; font-weight: bold;"));
    layout->addWidget(lbl);

    m_activeColorButton = new QPushButton(this);
    m_activeColorButton->setFixedSize(22, 22);
    m_activeColorButton->setToolTip(tr("Current Active Color (Click to choose custom)"));
    layout->addWidget(m_activeColorButton);

    connect(m_activeColorButton, &QPushButton::clicked, this, [this] {
        const QColor col = QColorDialog::getColor(m_activeColor, this, tr("Select Custom Color"));
        if (col.isValid()) {
            setActiveColor(col);
            emit colorSelected(col);
        }
    });

    // 16 Standard Classic Palette Swatches
    const std::vector<QColor> paletteColors = {
        QColor(0, 0, 0),       // Black
        QColor(255, 255, 255), // White
        QColor(255, 0, 0),     // Red
        QColor(0, 255, 0),     // Green
        QColor(0, 0, 255),     // Blue
        QColor(0, 255, 255),   // Cyan
        QColor(255, 0, 255),   // Magenta
        QColor(255, 255, 0),   // Yellow
        QColor(255, 128, 0),   // Orange
        QColor(128, 0, 128),   // Purple
        QColor(255, 105, 180), // Pink
        QColor(139, 69, 19),   // Brown
        QColor(50, 205, 50),   // Lime
        QColor(0, 128, 128),   // Teal
        QColor(0, 0, 128),     // Navy
        QColor(128, 128, 128)  // Gray
    };

    for (const auto& col : paletteColors) {
        auto* btn = new QPushButton(this);
        btn->setFixedSize(18, 18);
        btn->setStyleSheet(QStringLiteral(
            "background-color: %1; border: 1px solid #1a1a1a; border-radius: 2px;"
        ).arg(col.name()));
        btn->setToolTip(col.name());

        connect(btn, &QPushButton::clicked, this, [this, col] {
            setActiveColor(col);
            emit colorSelected(col);
        });

        layout->addWidget(btn);
    }

    layout->addStretch();
    setActiveColor(m_activeColor);
}

void ColorPaletteBar::setActiveColor(const QColor& color) {
    m_activeColor = color;
    m_activeColorButton->setStyleSheet(QStringLiteral(
        "background-color: %1; border: 2px solid #ffffff; border-radius: 3px;"
    ).arg(color.name()));
}

} // namespace degmill::ui
