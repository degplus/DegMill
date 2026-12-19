// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QListWidget>
#include <QPushButton>
#include <QCheckBox>

namespace degmill::ui {

enum class WelcomeAction {
    NewModel,
    OpenModel,
    OpenRecent,
    Cancel
};

class WelcomeDialog : public QDialog {
    Q_OBJECT

public:
    explicit WelcomeDialog(QWidget* parent = nullptr);
    ~WelcomeDialog() override = default;

    [[nodiscard]] WelcomeAction selectedAction() const noexcept { return m_action; }
    [[nodiscard]] QString selectedRecentFile() const { return m_selectedRecentFile; }

private slots:
    void onNewClicked();
    void onOpenClicked();
    void onRecentItemDoubleClicked(QListWidgetItem* item);

private:
    void setupUi();
    void loadRecentProjects();

    WelcomeAction m_action{WelcomeAction::Cancel};
    QString       m_selectedRecentFile;
    QListWidget*  m_recentList{nullptr};
};

} // namespace degmill::ui
