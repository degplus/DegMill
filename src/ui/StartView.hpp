// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace degmill::ui {

class ThemePillSwitch : public QWidget {
    Q_OBJECT

public:
    explicit ThemePillSwitch(QWidget* parent = nullptr);
    ~ThemePillSwitch() override = default;

    [[nodiscard]] bool isLight() const noexcept { return m_isLight; }
    void setIsLight(bool light);

signals:
    void toggled(bool isLight);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    [[nodiscard]] QSize sizeHint() const override { return QSize(60, 28); }

private:
    bool m_isLight{false};
};

class StartView : public QWidget {
    Q_OBJECT

public:
    explicit StartView(QWidget* parent = nullptr);
    ~StartView() override = default;

    void refreshRecentProjects();
    void updateTheme(bool isLight);

signals:
    void newModelRequested();
    void openModelRequested();
    void openRecentProjectRequested(const QString& filePath);
    void userManualRequested();
    void reportBugRequested();
    void supportDonateRequested();

private slots:
    void onRecentItemDoubleClicked(QListWidgetItem* item);

private:
    void setupUi();
    QWidget* createHeaderBar();
    QWidget* createQuickActionsPanel();
    QWidget* createRecentModelsPanel();

    QWidget*         m_headerWidget{nullptr};
    QLabel*          m_logoLabel{nullptr};
    QLabel*          m_taglineLabel{nullptr};
    QWidget*         m_contentArea{nullptr};
    QLabel*          m_quickActionsTitle{nullptr};
    QPushButton*     m_cardNewModel{nullptr};
    QLabel*          m_lblNewHeader{nullptr};
    QLabel*          m_lblNewDesc{nullptr};
    QPushButton*     m_cardOpenModel{nullptr};
    QLabel*          m_lblOpenHeader{nullptr};
    QLabel*          m_lblOpenDesc{nullptr};
    QLabel*          m_resourcesTitle{nullptr};
    QPushButton*     m_btnUserManual{nullptr};
    QPushButton*     m_btnReportBug{nullptr};
    QPushButton*     m_btnSupportDonate{nullptr};
    QLabel*          m_recentModelsTitle{nullptr};
    QLabel*          m_recentSubHint{nullptr};
    QWidget*         m_recentContainer{nullptr};
    QListWidget*     m_recentListWidget{nullptr};
};

} // namespace degmill::ui

