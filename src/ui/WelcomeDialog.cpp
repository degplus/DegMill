// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "WelcomeDialog.hpp"
#include "core/ProjectDocument.hpp"
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QFileInfo>

namespace degmill::ui {

WelcomeDialog::WelcomeDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Welcome to DegMill"));
    resize(640, 380);
    setupUi();
    loadRecentProjects();
}

void WelcomeDialog::setupUi() {
    setStyleSheet(QStringLiteral(
        "QDialog { background-color: #18181B; color: #E4E4E7; font-size: 12px; }"
        "QLabel { color: #E4E4E7; font-size: 12px; }"
        "QGroupBox { font-size: 12px; font-weight: bold; color: #E4E4E7; border: 1px solid #27272A; border-radius: 6px; margin-top: 8px; padding-top: 12px; background-color: #18181B; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; color: #D97724; }"
        "QListWidget { background-color: #141416; border: 1px solid #27272A; border-radius: 4px; color: #E4E4E7; font-size: 12px; }"
        "QListWidget::item { height: 38px; padding: 4px; border-bottom: 1px solid #1F1F23; }"
        "QListWidget::item:hover { background-color: #2A2A2E; color: #FFFFFF; }"
        "QListWidget::item:selected { background-color: #38383E; color: #FFFFFF; }"
        "QCheckBox { color: #E4E4E7; font-size: 12px; spacing: 6px; }"
        "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #52525B; border-radius: 3px; background-color: #141416; }"
        "QCheckBox::indicator:hover { border-color: #D97724; }"
        "QCheckBox::indicator:checked { background-color: #D97724; border-color: #D97724; image: url(:/icons/icons/common/check.svg); }"
        "QPushButton { background-color: #222226; border: 1px solid #38383C; border-radius: 4px; color: #E4E4E7; padding: 6px 14px; font-size: 12px; font-weight: 500; }"
        "QPushButton:hover { background-color: #2A2A2F; border-color: #52525B; color: #FFFFFF; }"
        "QPushButton:pressed { background-color: #1E1E22; }"
    ));

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(16, 16, 16, 16);
    mainLayout->setSpacing(12);

    // Header Title
    auto* header = new QLabel(tr("<h2>DegMill 2.5D/3D Artistic CAD/CAM</h2>"), this);
    header->setStyleSheet(QStringLiteral("color: #D97724;"));
    mainLayout->addWidget(header);

    auto* contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(16);

    // Left Panel: Actions
    auto* leftGrp = new QGroupBox(tr("Start New Work"), this);
    auto* leftLayout = new QVBoxLayout(leftGrp);
    leftLayout->setSpacing(10);

    auto* btnNew = new QPushButton(tr("＋ Create New Model..."), leftGrp);
    btnNew->setStyleSheet(QStringLiteral(
        "padding: 10px; font-weight: bold; font-size: 12px; background-color: #222226; border: 1px solid #D97724; color: #FFFFFF; border-radius: 4px;"
    ));

    auto* btnOpen = new QPushButton(tr("📂 Open Existing Model..."), leftGrp);
    btnOpen->setStyleSheet(QStringLiteral(
        "padding: 10px; font-size: 12px; background-color: #222226; border: 1px solid #38383C; color: #E4E4E7; border-radius: 4px;"
    ));

    connect(btnNew, &QPushButton::clicked, this, &WelcomeDialog::onNewClicked);
    connect(btnOpen, &QPushButton::clicked, this, &WelcomeDialog::onOpenClicked);

    leftLayout->addWidget(btnNew);
    leftLayout->addWidget(btnOpen);
    leftLayout->addStretch();

    auto* checkShowStartup = new QCheckBox(tr("Show on startup"), leftGrp);
    checkShowStartup->setChecked(true);
    leftLayout->addWidget(checkShowStartup);

    contentLayout->addWidget(leftGrp, 1);

    // Right Panel: Recent Files
    auto* rightGrp = new QGroupBox(tr("Recent Projects"), this);
    auto* rightLayout = new QVBoxLayout(rightGrp);

    m_recentList = new QListWidget(rightGrp);
    connect(m_recentList, &QListWidget::itemDoubleClicked, this, &WelcomeDialog::onRecentItemDoubleClicked);

    rightLayout->addWidget(m_recentList);
    contentLayout->addWidget(rightGrp, 2);

    mainLayout->addLayout(contentLayout);

    // Bottom close button
    auto* bottomLayout = new QHBoxLayout();
    bottomLayout->addStretch();
    auto* btnClose = new QPushButton(tr("Close"), this);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::reject);
    bottomLayout->addWidget(btnClose);

    mainLayout->addLayout(bottomLayout);
}

void WelcomeDialog::loadRecentProjects() {
    m_recentList->clear();
    const QStringList files = core::ProjectDocument::recentFiles();

    for (const QString& file : files) {
        if (file.isEmpty()) continue;
        QFileInfo fi(file);
        auto* item = new QListWidgetItem(QStringLiteral("%1\n%2").arg(fi.fileName(), fi.absoluteFilePath()), m_recentList);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
    }

    if (m_recentList->count() == 0) {
        auto* emptyItem = new QListWidgetItem(tr("No recent projects found."), m_recentList);
        emptyItem->setFlags(Qt::NoItemFlags);
        emptyItem->setForeground(QBrush(QColor(120, 120, 120)));
    }
}

void WelcomeDialog::onNewClicked() {
    m_action = WelcomeAction::NewModel;
    accept();
}

void WelcomeDialog::onOpenClicked() {
    m_action = WelcomeAction::OpenModel;
    accept();
}

void WelcomeDialog::onRecentItemDoubleClicked(QListWidgetItem* item) {
    if (!item) return;
    const QString path = item->data(Qt::UserRole).toString();
    if (!path.isEmpty()) {
        m_selectedRecentFile = path;
        m_action = WelcomeAction::OpenRecent;
        accept();
    }
}

} // namespace degmill::ui
