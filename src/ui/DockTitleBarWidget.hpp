// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QLabel>
#include <QToolButton>
#include <QDockWidget>
#include <QMainWindow>
#include <QPoint>

namespace degmill::ui {

class DockTitleBarWidget : public QWidget {
    Q_OBJECT

public:
    explicit DockTitleBarWidget(const QString& title, QDockWidget* dock, QMainWindow* mainWindow = nullptr, QWidget* parent = nullptr);
    ~DockTitleBarWidget() override = default;

    void setTitleText(const QString& title);
    void setCloseButtonVisible(bool visible);
    void setPinButtonVisible(bool visible);
    void updateTheme(bool isLight);

protected:
    void contextMenuEvent(QContextMenuEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private slots:
    void onPinToggled();
    void onDockFloatingChanged(bool floating);

private:
    void setupUi(const QString& title);

    QDockWidget*  m_dock{nullptr};
    QMainWindow*  m_mainWindow{nullptr};
    QLabel*       m_titleLabel{nullptr};
    QToolButton*  m_btnPin{nullptr};
    QToolButton*  m_btnClose{nullptr};
    bool          m_isLight{false};
};

} // namespace degmill::ui
