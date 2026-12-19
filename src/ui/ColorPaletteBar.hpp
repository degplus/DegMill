// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QColor>
#include <vector>
#include <QPushButton>

namespace degmill::ui {

class ColorPaletteBar : public QWidget {
    Q_OBJECT

public:
    explicit ColorPaletteBar(QWidget* parent = nullptr);
    ~ColorPaletteBar() override = default;

    [[nodiscard]] QColor activeColor() const noexcept { return m_activeColor; }
    void setActiveColor(const QColor& color);

signals:
    void colorSelected(const QColor& color);

private:
    void setupUi();

    QColor m_activeColor{QColor(0, 255, 255)}; // Default Cyan
    QWidget* m_swatchContainer{nullptr};
    QPushButton* m_activeColorButton{nullptr};
};

} // namespace degmill::ui
