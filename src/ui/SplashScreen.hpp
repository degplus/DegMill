// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QLabel>
#include <QProgressBar>

namespace degmill::ui {

class SplashScreen : public QWidget {
    Q_OBJECT

public:
    explicit SplashScreen(QWidget* parent = nullptr);
    ~SplashScreen() override = default;

    void setProgress(int percent, const QString& statusMessage);
    void finish(QWidget* targetWidget);

    [[nodiscard]] int progress() const;
    [[nodiscard]] QString statusMessage() const;

private:
    void setupUi();

    QLabel*       m_lblLogo{nullptr};
    QLabel*       m_lblStatus{nullptr};
    QLabel*       m_lblPercent{nullptr};
    QProgressBar* m_progressBar{nullptr};
    QLabel*       m_lblFooter{nullptr};
};

} // namespace degmill::ui
