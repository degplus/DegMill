// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDockWidget>
#include <QTreeWidget>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <vector>
#include "core/Polyline.hpp"

namespace degmill::ui {

class VectorLayersDock : public QDockWidget {
    Q_OBJECT

public:
    explicit VectorLayersDock(QWidget* parent = nullptr);
    ~VectorLayersDock() override = default;

    void setLayers(const std::vector<core::VectorLayer>& layers);
    [[nodiscard]] const std::vector<core::VectorLayer>& layers() const noexcept { return m_layers; }
    [[nodiscard]] size_t activeLayerIndex() const noexcept { return m_activeLayerIndex; }

    void setActiveLayerColor(const QColor& color);
    void setActiveLayerIndex(size_t index);

    [[nodiscard]] bool isMultiLayerSelectionEnabled() const noexcept;
    void setMultiLayerSelectionEnabled(bool enabled);

    void onEyeRightClicked(size_t rowIndex);
    void updateTheme(bool isLight);

signals:
    void layersModified(const std::vector<core::VectorLayer>& layers);
    void activeLayerChanged(size_t layerIndex);
    void multiLayerSelectionToggled(bool enabled);
    void requestSelectAllOnLayer(size_t layerIndex);
    void requestMoveSelectedToLayer(size_t layerIndex);
    void requestCopySelectedToLayer(size_t layerIndex);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

public slots:
    void onAddLayer();
    void onDeleteLayer();
    void onMergeLayers();
    void onMoveLayerUp();
    void onMoveLayerDown();
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onItemChanged(QTreeWidgetItem* item, int column);

    // Context menu and protected management actions
    void onDuplicateLayer(size_t layerIndex);
    void onRenameLayer(size_t layerIndex);
    void onChangeLayerColor(size_t layerIndex);
    void onDeleteLayerProtected(size_t layerIndex);

private slots:
    void showContextMenu(const QPoint& pos);

private:
    void setupUi();
    void rebuildTree();

    std::vector<core::VectorLayer> m_layers;
    size_t                         m_activeLayerIndex{0};
    QTreeWidget*                   m_treeWidget{nullptr};
    QToolButton*                   m_btnMultiLayerSelect{nullptr};
    QWidget*                       m_container{nullptr};
    bool                           m_isLight{false};
    Qt::SortOrder                  m_sortOrder{Qt::AscendingOrder};
    bool                           m_hasSorted{false};
};

} // namespace degmill::ui
