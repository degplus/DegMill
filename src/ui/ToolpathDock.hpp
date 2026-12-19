// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDockWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QToolButton>
#include <QPushButton>
#include <QSplitter>
#include <vector>
#include <optional>
#include "cam/Toolpath.hpp"

namespace degmill::ui {

/**
 * @brief Dock panel displaying the active CNC toolpaths tree and operations.
 * Toolpath Operations & Toolpath tree dock.
 */
class ToolpathDock : public QDockWidget {
    Q_OBJECT

public:
    explicit ToolpathDock(QWidget* parent = nullptr);
    ~ToolpathDock() override = default;

    void setToolpaths(const std::vector<cam::Toolpath>& toolpaths, int selectId = -1);
    [[nodiscard]] const std::vector<cam::Toolpath>& toolpaths() const noexcept { return m_toolpaths; }

    [[nodiscard]] int selectedToolpathId() const;
    void setSelectedToolpathId(int id);
    void updateTheme(bool isLight);

    [[nodiscard]] QSize sizeHint() const override { return QSize(310, 600); }
    [[nodiscard]] QSize minimumSizeHint() const override { return QSize(260, 400); }

signals:
    void toolpathVisibilityChanged(int id, bool visible);
    void toolpathsUpdated(const std::vector<cam::Toolpath>& toolpaths);
    void toolpathSelectionChanged(int id);
    void toolpathDoubleClicked(int id);
    void selectLegacyVectorsRequested(int id);
    void toolpathDeleted(int id);
    void toolpathsReordered(const std::vector<int>& ids);
    void saveToolpathsRequested();
    void toolpathSummaryRequested(int id);
    void createToolpathRequested();
    void recalculateToolpathRequested();
    void simulateToolpathRequested(int id, bool animated);
    void toolDatabaseRequested();
    void saveTemplateRequested();
    void loadTemplateRequested();

    // Shortcuts from Toolpath Cards
    void createProfileRequested();
    void createPocketRequested();
    void createDrillRequested();
    void createVCarveRequested();
    void createRoundoverRequested();
    void createRoughingRequested();
    void createRaster3DRequested();
    void createFeatureMachiningRequested();
    void simulateSelectedRequested();
    void simulateSelectionRequested();
    void simulateFastRequested();
    void simulateAllRequested();
    void resetSimulationRequested();
    void deleteSimulationRequested();
    void materialSetupRequested();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

public slots:
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onMoveUp();
    void onMoveDown();
    void onDeleteSelected();
    void onRenameSelected();

private slots:
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onItemSelectionChanged();
    void onCustomContextMenuRequested(const QPoint& pos);

private:
    void setupUi();
    void rebuildTree(int selectId = -1);
    void onLampRightClicked(int id, int col);
    [[nodiscard]] QIcon iconForToolType(db::ToolType type) const;

    QWidget* createToolpathOperationsCard();
    QWidget* create2DToolpathsCard();
    QWidget* create3DToolpathsCard();
    QWidget* createSimulationCard();

    std::vector<cam::Toolpath> m_toolpaths;
    int                        m_selectedId{0};

    // UI elements
    QSplitter*   m_splitter{nullptr};
    QTreeWidget* m_treeWidget{nullptr};
    QToolButton*     m_btnAdd{nullptr};
    QToolButton*     m_btnDelete{nullptr};
    QToolButton*     m_btnUp{nullptr};
    QToolButton*     m_btnDown{nullptr};
    QToolButton*     m_btnSave{nullptr};
    QWidget*         m_lowerContainer{nullptr};
    bool             m_isLight{false};
    Qt::SortOrder    m_sortOrder{Qt::DescendingOrder};
};

} // namespace degmill::ui
