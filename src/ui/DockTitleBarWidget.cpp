// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "DockTitleBarWidget.hpp"
#include "ThemeIcon.hpp"
#include <QHBoxLayout>
#include <QMenu>
#include <QContextMenuEvent>
#include <QMouseEvent>

namespace degmill::ui {

DockTitleBarWidget::DockTitleBarWidget(const QString& title, QDockWidget* dock, QMainWindow* mainWindow, QWidget* parent)
    : QWidget(parent ? parent : dock), m_dock(dock), m_mainWindow(mainWindow)
{
    setupUi(title);
    if (m_dock) {
        connect(m_dock, &QDockWidget::topLevelChanged, this, &DockTitleBarWidget::onDockFloatingChanged);
        onDockFloatingChanged(m_dock->isFloating());
    }
}

void DockTitleBarWidget::setupUi(const QString& title) {
    setFixedHeight(26);
    setObjectName(QStringLiteral("DockTitleBar"));

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 2, 4, 2);
    layout->setSpacing(4);

    m_titleLabel = new QLabel(title, this);
    m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    layout->addWidget(m_titleLabel, 1);

    m_btnPin = new QToolButton(this);
    m_btnPin->setIconSize(QSize(16, 16));
    m_btnPin->setToolTip(tr("Pin / Dock to Workspace"));
    connect(m_btnPin, &QToolButton::clicked, this, &DockTitleBarWidget::onPinToggled);
    layout->addWidget(m_btnPin);

    m_btnClose = new QToolButton(this);
    m_btnClose->setText(QStringLiteral("✕"));
    m_btnClose->setToolTip(tr("Close Dock (Hide)"));
    connect(m_btnClose, &QToolButton::clicked, this, [this] {
        if (m_dock) {
            m_dock->close();
        }
    });
    layout->addWidget(m_btnClose);

    updateTheme(false);
}

void DockTitleBarWidget::updateTheme(bool isLight) {
    m_isLight = isLight;
    if (isLight) {
        setStyleSheet(QStringLiteral(
            "#DockTitleBar {"
            "  background-color: #E4E4E7;"
            "  border-bottom: 1px solid #CBD5E1;"
            "}"
            "QToolButton {"
            "  background: transparent;"
            "  color: #52525B;"
            "  border: none;"
            "  border-radius: 2px;"
            "  font-size: 11px;"
            "  font-weight: bold;"
            "  padding: 2px 4px;"
            "}"
            "QToolButton:hover {"
            "  background-color: #CBD5E1;"
            "  color: #18181B;"
            "}"
            "QToolButton:pressed {"
            "  background-color: #D97724;"
            "  color: #FFFFFF;"
            "}"
        ));
        if (m_titleLabel) {
            m_titleLabel->setStyleSheet(QStringLiteral(
                "font-weight: bold;"
                "font-size: 11px;"
                "color: #18181B;"
                "background: transparent;"
            ));
        }
    } else {
        setStyleSheet(QStringLiteral(
            "#DockTitleBar {"
            "  background-color: #212121;"
            "  border-bottom: 1px solid #383838;"
            "}"
            "QToolButton {"
            "  background: transparent;"
            "  color: #aaaaaa;"
            "  border: none;"
            "  border-radius: 2px;"
            "  font-size: 11px;"
            "  font-weight: bold;"
            "  padding: 2px 4px;"
            "}"
            "QToolButton:hover {"
            "  background-color: #383838;"
            "  color: #ffffff;"
            "}"
            "QToolButton:pressed {"
            "  background-color: #D97724;"
            "  color: #ffffff;"
            "}"
        ));
        if (m_titleLabel) {
            m_titleLabel->setStyleSheet(QStringLiteral(
                "font-weight: bold;"
                "font-size: 11px;"
                "color: #dddddd;"
                "background: transparent;"
            ));
        }
    }
    if (m_dock) {
        onDockFloatingChanged(m_dock->isFloating());
    }
}

void DockTitleBarWidget::setTitleText(const QString& title) {
    if (m_titleLabel) {
        m_titleLabel->setText(title);
    }
}

void DockTitleBarWidget::setCloseButtonVisible(bool visible) {
    if (m_btnClose) {
        m_btnClose->setVisible(visible);
    }
}

void DockTitleBarWidget::setPinButtonVisible(bool visible) {
    if (m_btnPin) {
        m_btnPin->setVisible(visible);
    }
}

void DockTitleBarWidget::onPinToggled() {
    if (!m_dock) return;
    if (m_dock->isFloating()) {
        m_dock->setFloating(false);
    } else {
        m_dock->setFloating(true);
    }
}

void DockTitleBarWidget::onDockFloatingChanged(bool floating) {
    if (m_btnPin) {
        if (floating) {
            m_btnPin->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/dock-pin.svg"), m_isLight));
            m_btnPin->setText(QString());
            m_btnPin->setToolTip(tr("Dock to Workspace"));
            m_btnPin->setStyleSheet(QStringLiteral(
                "QToolButton { background-color: #2e7d32; border-radius: 2px; padding: 2px; }"
                "QToolButton:hover { background-color: #388e3c; }"
            ));
        } else {
            m_btnPin->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/ui/dock-lock.svg"), m_isLight));
            m_btnPin->setText(QString());
            m_btnPin->setToolTip(tr("Float Window"));
            m_btnPin->setStyleSheet(m_isLight
                ? QStringLiteral(
                    "QToolButton { background: transparent; border-radius: 2px; padding: 2px; }"
                    "QToolButton:hover { background-color: #CBD5E1; }")
                : QStringLiteral(
                    "QToolButton { background: transparent; border-radius: 2px; padding: 2px; }"
                    "QToolButton:hover { background-color: #383838; }"));
        }
    }
}

void DockTitleBarWidget::contextMenuEvent(QContextMenuEvent* event) {
    if (!m_dock) {
        QWidget::contextMenuEvent(event);
        return;
    }

    QMenu menu(this);
    menu.setStyleSheet(m_isLight
        ? QStringLiteral(
            "QMenu { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; padding: 4px; }"
            "QMenu::item { padding: 4px 20px 4px 24px; border-radius: 2px; }"
            "QMenu::item:selected { background-color: #E2E8F0; color: #18181B; }"
            "QMenu::separator { height: 1px; background-color: #CBD5E1; margin: 4px 6px; }"
        )
        : QStringLiteral(
            "QMenu { background-color: #202024; color: #E4E4E7; border: 1px solid #38383C; padding: 4px; }"
            "QMenu::item { padding: 4px 20px 4px 24px; border-radius: 2px; }"
            "QMenu::item:selected { background-color: #2A2A2E; color: #FFFFFF; }"
            "QMenu::separator { height: 1px; background-color: #38383C; margin: 4px 6px; }"
        ));

    auto* actDockLeft = menu.addAction(tr("Dock to &Left"));
    auto* actDockRight = menu.addAction(tr("Dock to &Right"));
    auto* actFloat = menu.addAction(m_dock->isFloating() ? tr("&Dock to Workspace") : tr("&Float Window"));
    menu.addSeparator();
    auto* actClose = menu.addAction(tr("&Close Dock"));

    connect(actDockLeft, &QAction::triggered, this, [this] {
        if (m_mainWindow && m_dock) {
            m_mainWindow->addDockWidget(Qt::LeftDockWidgetArea, m_dock);
            m_dock->setFloating(false);
            m_dock->show();
            m_dock->raise();
        }
    });

    connect(actDockRight, &QAction::triggered, this, [this] {
        if (m_mainWindow && m_dock) {
            m_mainWindow->addDockWidget(Qt::RightDockWidgetArea, m_dock);
            m_dock->setFloating(false);
            m_dock->show();
            m_dock->raise();
        }
    });

    connect(actFloat, &QAction::triggered, this, [this] {
        if (m_dock) {
            m_dock->setFloating(!m_dock->isFloating());
        }
    });

    connect(actClose, &QAction::triggered, this, [this] {
        if (m_dock) {
            m_dock->close();
        }
    });

    menu.exec(event->globalPos());
    event->accept();
}

void DockTitleBarWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_dock) {
        m_dock->setFloating(!m_dock->isFloating());
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

} // namespace degmill::ui
