// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDockWidget>
#include <QTreeWidget>
#include <QToolButton>
#include <memory>
#include <string>
#include "relief/ReliefTypes.hpp"
#include "relief/ReliefStack.hpp"

namespace degmill::core {
class ProjectDocument;
}

namespace degmill::ui {

class ResponsiveToolGrid;

class ReliefLayersDock : public QDockWidget {
    Q_OBJECT

public:
    explicit ReliefLayersDock(QWidget* parent = nullptr);
    ~ReliefLayersDock() override = default;

    void setDocument(core::ProjectDocument* doc);
    void refresh();

    [[nodiscard]] relief::ReliefSide activeSide() const noexcept;
    void setActiveSide(relief::ReliefSide side);
    void updateTheme(bool isLight);

signals:
    void reliefModified();
    void activeSideChanged(relief::ReliefSide side);
    void activeLayerChanged(size_t layerIndex);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

public slots:
    void onAddLayer();
    void onDeleteLayer();
    void onDuplicateLayer();
    void onMoveLayerUp();
    void onMoveLayerDown();
    void onToggleSide();
    bool invertLayerZ(size_t index);

private slots:
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onItemChanged(QTreeWidgetItem* item, int column);
    void showContextMenu(const QPoint& pos);

private:
    void setupUi();
    void rebuildTree();
    [[nodiscard]] int findStackIndex(QTreeWidgetItem* item) const;
    void showCombineModeMenu(QTreeWidgetItem* item, const QPoint& globalPos);

    core::ProjectDocument* m_document{nullptr};
    QTreeWidget*           m_treeWidget{nullptr};
    QTreeWidgetItem*       m_frontRootItem{nullptr};
    QTreeWidgetItem*       m_backRootItem{nullptr};
    bool                   m_isUpdatingTree{false};
    QWidget*               m_container{nullptr};
    bool                   m_isLight{false};
};

} // namespace degmill::ui
