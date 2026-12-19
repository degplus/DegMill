// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QPushButton>
#include <QLabel>
#include <QTextBrowser>
#include <memory>
#include <optional>
#include <string>

#include "db/ToolDatabase.hpp"

namespace degmill::ui {

/**
 * @brief Main tool catalog and database management dialog.
 * CNC Tool Database manager dialog.
 */
class ToolDatabaseDialog : public QDialog {
    Q_OBJECT

public:
    explicit ToolDatabaseDialog(QWidget* parent = nullptr,
                                const std::string& dbPath = "");
    ~ToolDatabaseDialog() override;

    void setPickerMode(bool picker);
    void selectToolByName(const std::string& toolName);
    void selectToolById(int toolId);
    [[nodiscard]] std::optional<db::ToolDefinition> selectedTool() const;

protected:
    void keyPressEvent(QKeyEvent* event) override;

private slots:
    void onTreeSelectionChanged();
    void onTreeItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onAddToolClicked();
    void onAddGroupClicked();
    void onEditToolClicked();
    void onDeleteClicked();
    void onCopyToolClicked();
    void onImportClicked();
    void onExportClicked();
    void onSelectClicked();

private:
    void setupUi();
    void rebuildTree();
    void updateDetailsPanel(QTreeWidgetItem* item);
    [[nodiscard]] QTreeWidgetItem* findOrCreateGroupItem(const QString& groupName);
    [[nodiscard]] QIcon iconForToolType(db::ToolType type) const;

    std::unique_ptr<db::ToolDatabase> m_db;
    std::string                       m_dbPath;
    bool                              m_pickerMode{false};
    bool                              m_isLight{false};
    std::optional<db::ToolDefinition> m_selectedTool;

    // UI elements
    QTreeWidget*  m_treeTools{nullptr};
    QTextBrowser* m_txtDetails{nullptr};

    QPushButton*  m_btnEdit{nullptr};
    QPushButton*  m_btnDelete{nullptr};
    QPushButton*  m_btnCopy{nullptr};
    QPushButton*  m_btnAddTool{nullptr};
    QPushButton*  m_btnAddGroup{nullptr};

    QPushButton*  m_btnImport{nullptr};
    QPushButton*  m_btnExport{nullptr};
    QPushButton*  m_btnSelect{nullptr};
    QPushButton*  m_btnCancel{nullptr};
};

} // namespace degmill::ui
