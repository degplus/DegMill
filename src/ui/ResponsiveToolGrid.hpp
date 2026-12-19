// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QToolButton>
#include <QIcon>
#include <QString>
#include <vector>
#include <functional>

namespace degmill::ui {

class ToolGridSeparator;

class ResponsiveToolGrid : public QWidget {
    Q_OBJECT

public:
    explicit ResponsiveToolGrid(QWidget* parent = nullptr, int buttonSize = 36, int minCols = 2, int maxCols = 10);
    ~ResponsiveToolGrid() override = default;

    QToolButton* addButton(const QString& iconPath, const QString& tooltip, std::function<void()> onClick);
    QToolButton* addButton(const QIcon& icon, const QString& tooltip, std::function<void()> onClick);
    QWidget* addSeparator();
    void addCustomWidget(QWidget* widget);

    void setButtonSize(int size);
    [[nodiscard]] int buttonSize() const noexcept { return m_buttonSize; }

    void setColumnLimits(int minCols, int maxCols);
    [[nodiscard]] int currentColumns() const noexcept;

    void clear();
    [[nodiscard]] size_t count() const noexcept { return m_items.size(); }
    [[nodiscard]] const std::vector<QWidget*>& items() const noexcept { return m_items; }

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

    void reflowLayout(int targetWidth = -1);
    void updateTheme(bool isLight);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    struct ButtonRecord {
        QToolButton* btn{nullptr};
        QString iconPath;
    };

    std::vector<QWidget*>      m_items;
    std::vector<ButtonRecord>  m_buttonRecords;
    int                        m_buttonSize{36};
    int                        m_minCols{2};
    int                        m_maxCols{10};
    int                        m_currentCols{4};
    int                        m_totalHeight{36};
    bool                       m_isLight{false};
};

} // namespace degmill::ui
