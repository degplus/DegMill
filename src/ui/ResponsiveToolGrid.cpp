// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ResponsiveToolGrid.hpp"
#include "ThemeIcon.hpp"
#include <QResizeEvent>
#include <QPainter>
#include <algorithm>

namespace degmill::ui {

class ToolGridSeparator : public QWidget {
public:
    explicit ToolGridSeparator(QWidget* parent = nullptr, int width = 8, int height = 36)
        : QWidget(parent), m_sepWidth(width), m_sepHeight(height) {
        setFixedSize(m_sepWidth, m_sepHeight);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }

    [[nodiscard]] bool isSeparator() const noexcept { return true; }

    void setTheme(bool isLight) {
        if (m_isLight != isLight) {
            m_isLight = isLight;
            update();
        }
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override {
        QPainter p(this);
        const int midX = width() / 2;
        const int topY = 4;
        const int botY = height() - 4;
        // Clean subtle separator line
        p.setPen(m_isLight ? QColor(0xCB, 0xD5, 0xE1) : QColor(0x38, 0x38, 0x3C));
        p.drawLine(midX, topY, midX, botY);
    }

private:
    int  m_sepWidth{8};
    int  m_sepHeight{36};
    bool m_isLight{false};
};

ResponsiveToolGrid::ResponsiveToolGrid(QWidget* parent, int buttonSize, int minCols, int maxCols)
    : QWidget(parent),
      m_buttonSize(buttonSize > 16 ? buttonSize : 36),
      m_minCols(minCols > 1 ? minCols : 2),
      m_maxCols(maxCols >= minCols ? maxCols : 10),
      m_currentCols(4),
      m_totalHeight(buttonSize > 16 ? buttonSize : 36) {
    setObjectName(QStringLiteral("ResponsiveToolGrid"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    updateTheme(false);
}

QToolButton* ResponsiveToolGrid::addButton(const QString& iconPath, const QString& tooltip, std::function<void()> onClick) {
    auto* btn = addButton(ThemeIcon::get(iconPath, m_isLight), tooltip, std::move(onClick));
    m_buttonRecords.push_back({btn, iconPath});
    return btn;
}

QToolButton* ResponsiveToolGrid::addButton(const QIcon& icon, const QString& tooltip, std::function<void()> onClick) {
    auto* btn = new QToolButton(this);
    btn->setAutoRaise(true);
    btn->setIcon(icon);
    const int iconDim = std::max(16, m_buttonSize - 6);
    btn->setIconSize(QSize(iconDim, iconDim));
    btn->setToolTip(tooltip);
    btn->setFixedSize(m_buttonSize, m_buttonSize);

    if (onClick) {
        connect(btn, &QToolButton::clicked, this, [cb = std::move(onClick)] { cb(); });
    }

    addCustomWidget(btn);
    return btn;
}

QWidget* ResponsiveToolGrid::addSeparator() {
    auto* sep = new ToolGridSeparator(this, 8, m_buttonSize);
    sep->setTheme(m_isLight);
    addCustomWidget(sep);
    return sep;
}

void ResponsiveToolGrid::addCustomWidget(QWidget* widget) {
    if (!widget) return;
    m_items.push_back(widget);
    reflowLayout();
}

void ResponsiveToolGrid::setButtonSize(int size) {
    if (size > 16 && size != m_buttonSize) {
        m_buttonSize = size;
        for (auto* item : m_items) {
            if (auto* tb = qobject_cast<QToolButton*>(item)) {
                tb->setFixedSize(m_buttonSize, m_buttonSize);
                const int iconDim = std::max(16, m_buttonSize - 6);
                tb->setIconSize(QSize(iconDim, iconDim));
            } else if (dynamic_cast<ToolGridSeparator*>(item)) {
                item->setFixedSize(8, m_buttonSize);
            }
        }
        reflowLayout();
    }
}

void ResponsiveToolGrid::setColumnLimits(int minCols, int maxCols) {
    m_minCols = (minCols > 1) ? minCols : 2;
    m_maxCols = (maxCols >= m_minCols) ? maxCols : m_minCols;
    reflowLayout();
}

int ResponsiveToolGrid::currentColumns() const noexcept {
    return m_currentCols;
}

void ResponsiveToolGrid::clear() {
    for (auto* item : m_items) {
        delete item;
    }
    m_items.clear();
    m_buttonRecords.clear();
    m_totalHeight = m_buttonSize;
    updateGeometry();
}

QSize ResponsiveToolGrid::sizeHint() const {
    const int w = (m_currentCols > 0) ? (m_currentCols * m_buttonSize) : (4 * m_buttonSize);
    return QSize(w, m_totalHeight);
}

QSize ResponsiveToolGrid::minimumSizeHint() const {
    return QSize(m_minCols * m_buttonSize, m_totalHeight);
}

void ResponsiveToolGrid::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    const int availWidth = event->size().width();
    if (availWidth > 0) {
        reflowLayout(availWidth);
    }
}

void ResponsiveToolGrid::reflowLayout(int targetWidth) {
    const int availWidth = (targetWidth > 0) ? targetWidth : width();
    if (availWidth <= 0 || m_items.empty()) {
        m_totalHeight = m_buttonSize;
        return;
    }

    const int calculatedCols = std::clamp(availWidth / m_buttonSize, m_minCols, m_maxCols);
    m_currentCols = (calculatedCols > 0) ? calculatedCols : 4;

    int x = 0;
    int y = 0;
    const int rowHeight = m_buttonSize;

    for (size_t i = 0; i < m_items.size(); ++i) {
        auto* item = m_items[i];
        const bool isSep = (dynamic_cast<ToolGridSeparator*>(item) != nullptr);
        const int w = isSep ? 8 : m_buttonSize;

        // Check if item needs to wrap to next row
        if (x + w > availWidth && x > 0) {
            if (isSep) {
                // If separator falls past right edge, hide it rather than wrapping to start of line
                item->hide();
                x = 0;
                y += rowHeight;
                continue;
            }
            x = 0;
            y += rowHeight;
        }

        if (x == 0 && isSep) {
            // Do not start a row with a separator bar
            item->hide();
            continue;
        }

        item->setGeometry(x, y, w, rowHeight);
        item->show();
        x += w;
    }

    m_totalHeight = (x > 0) ? (y + rowHeight) : y;
    updateGeometry();
}

void ResponsiveToolGrid::updateTheme(bool isLight) {
    m_isLight = isLight;

    setStyleSheet(isLight
        ? QStringLiteral(
            "#ResponsiveToolGrid { background: transparent; border: none; }"
            "#ResponsiveToolGrid QToolButton { background-color: transparent; border: none; border-radius: 4px; margin: 1px; padding: 2px; color: #18181B; }"
            "#ResponsiveToolGrid QToolButton:hover { background-color: #EEEEEE; border: none; color: #18181B; }"
            "#ResponsiveToolGrid QToolButton:pressed { background-color: #E0E0E0; border: none; color: #18181B; }"
            "#ResponsiveToolGrid QToolButton:checked { background-color: #EEEEEE; border: none; color: #18181B; }"
            "#ResponsiveToolGrid QToolButton:checked:hover { background-color: #E0E0E0; border: none; color: #18181B; }"
            "#ResponsiveToolGrid QToolButton:disabled { background-color: transparent; opacity: 0.35; border: none; }")
        : QStringLiteral(
            "#ResponsiveToolGrid { background: transparent; border: none; }"
            "#ResponsiveToolGrid QToolButton { background-color: transparent; border: none; border-radius: 4px; margin: 1px; padding: 2px; color: #E4E4E7; }"
            "#ResponsiveToolGrid QToolButton:hover { background-color: rgba(255, 255, 255, 0.10); border: none; }"
            "#ResponsiveToolGrid QToolButton:pressed { background-color: #2F2F34; border: none; }"
            "#ResponsiveToolGrid QToolButton:checked { background-color: #38383E; border: none; }"
            "#ResponsiveToolGrid QToolButton:checked:hover { background-color: #424248; border: none; }"
            "#ResponsiveToolGrid QToolButton:disabled { background-color: transparent; opacity: 0.35; border: none; }"));

    for (const auto& rec : m_buttonRecords) {
        if (!rec.btn) continue;
        if (!rec.iconPath.isEmpty()) {
            rec.btn->setIcon(ThemeIcon::get(rec.iconPath, isLight));
        }
    }

    for (auto* item : m_items) {
        if (auto* sep = dynamic_cast<ToolGridSeparator*>(item)) {
            sep->setTheme(isLight);
        }
    }
}

} // namespace degmill::ui
