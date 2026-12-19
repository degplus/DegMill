// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SplashScreen.hpp"
#include "core/BrandInfo.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGuiApplication>
#include <QScreen>
#include <QPixmap>
#include <QCoreApplication>

namespace degmill::ui {

SplashScreen::SplashScreen(QWidget* parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::SplashScreen | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(520, 270);
    setupUi();

    if (auto* screen = QGuiApplication::primaryScreen()) {
        const QRect geo = screen->geometry();
        move(geo.x() + (geo.width() - width()) / 2,
             geo.y() + (geo.height() - height()) / 2);
    }
}

void SplashScreen::setupUi() {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto* card = new QWidget(this);
    card->setObjectName(QStringLiteral("SplashCard"));
    card->setStyleSheet(QStringLiteral(
        "#SplashCard {"
        "  background-color: #141416;"
        "  border: 1px solid #27272A;"
        "  border-radius: 12px;"
        "}"
    ));

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(32, 28, 32, 24);
    layout->setSpacing(12);

    m_lblLogo = new QLabel(card);
    QPixmap logoPix(QStringLiteral(":/branding/degmill_logo_dark_transp.png"));
    if (logoPix.isNull()) {
        logoPix.load(QStringLiteral("src/logo/degmill_logo_dark_transp.png"));
    }
    if (!logoPix.isNull()) {
        m_lblLogo->setPixmap(logoPix.scaledToWidth(380, Qt::SmoothTransformation));
    }
    m_lblLogo->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_lblLogo);

    layout->addStretch();

    auto* hStatus = new QHBoxLayout();
    hStatus->setContentsMargins(0, 0, 0, 0);

    m_lblStatus = new QLabel(tr("Starting DegMill..."), card);
    m_lblStatus->setStyleSheet(QStringLiteral("color: #A1A1AA; font-size: 11px; font-weight: 500;"));
    hStatus->addWidget(m_lblStatus);

    m_lblPercent = new QLabel(QStringLiteral("0%"), card);
    m_lblPercent->setStyleSheet(QStringLiteral("color: #D97724; font-size: 11px; font-weight: bold;"));
    m_lblPercent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    hStatus->addWidget(m_lblPercent);

    layout->addLayout(hStatus);

    m_progressBar = new QProgressBar(card);
    m_progressBar->setFixedHeight(6);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(false);
    m_progressBar->setStyleSheet(QStringLiteral(
        "QProgressBar {"
        "  background-color: #202023;"
        "  border: 1px solid #27272A;"
        "  border-radius: 3px;"
        "  max-height: 6px;"
        "  min-height: 6px;"
        "}"
        "QProgressBar::chunk {"
        "  background-color: #D97724;"
        "  border-radius: 2px;"
        "}"
    ));
    layout->addWidget(m_progressBar);

    m_lblFooter = new QLabel(
        tr("Version %1 • Built with Qt 6 & C++20")
            .arg(QString::fromLatin1(core::BrandInfo::kVersion)),
        card);
    m_lblFooter->setStyleSheet(QStringLiteral("color: #52525B; font-size: 10px;"));
    m_lblFooter->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_lblFooter);

    rootLayout->addWidget(card);
}

void SplashScreen::setProgress(int percent, const QString& statusMessage) {
    if (m_progressBar) {
        m_progressBar->setValue(percent);
    }
    if (m_lblStatus) {
        m_lblStatus->setText(statusMessage);
    }
    if (m_lblPercent) {
        m_lblPercent->setText(QString::number(percent) + QStringLiteral("%"));
    }
    QCoreApplication::processEvents();
}

int SplashScreen::progress() const {
    return m_progressBar ? m_progressBar->value() : 0;
}

QString SplashScreen::statusMessage() const {
    return m_lblStatus ? m_lblStatus->text() : QString();
}

void SplashScreen::finish(QWidget* targetWidget) {
    if (targetWidget) {
        targetWidget->activateWindow();
        targetWidget->raise();
    }
    close();
}

} // namespace degmill::ui
