// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDockWidget>
#include <QTreeWidget>
#include <QToolButton>
#include <QPushButton>
#include <QSlider>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QFrame>
#include <vector>
#include "core/Types.hpp"
#include "core/AppSettings.hpp"

namespace degmill::ui {

class ResponsiveToolGrid;

class BitmapLayersDock : public QDockWidget {
    Q_OBJECT

public:
    explicit BitmapLayersDock(QWidget* parent = nullptr);
    ~BitmapLayersDock() override = default;

    void setLayers(const std::vector<core::BitmapLayer>& layers, size_t activeIndex);
    [[nodiscard]] const std::vector<core::BitmapLayer>& layers() const noexcept { return m_layers; }
    [[nodiscard]] size_t activeLayerIndex() const noexcept { return m_activeLayerIndex; }

    void syncActiveLayerGeometry(const core::BitmapLayer& layer);
    void updateTheme(bool isLight);
    void updateDisplayUnits();
    [[nodiscard]] bool isCenterReference() const noexcept { return m_useCenterRef; }
    void setCenterReference(bool center);

signals:
    void importBitmapRequested();
    void pasteBitmapRequested();
    void aboutToModifyLayers(const QString& description);
    void layersModified(const std::vector<core::BitmapLayer>& layers, size_t activeIndex);
    void activeLayerChanged(size_t activeIndex);
    void fitToModelRequested();
    void centerInModelRequested();
    void vectorizeRequested();
    void bitmapToReliefRequested();
    void halftoneRequested();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

public slots:
    void onDuplicateLayer();
    void onDeleteLayer(bool requireConfirmation = false);
    void onMoveLayerUp();
    void onMoveLayerDown();
    void onApplyOriginalDpi();
    void onSetCustomDpi();
    void onRotateStep(double deltaDeg);
    void onResetPivot();

private slots:
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onItemDoubleClicked(QTreeWidgetItem* item, int column);
    void onItemChanged(QTreeWidgetItem* item, int column);
    void showContextMenu(const QPoint& pos);

private:
    void setupUi();
    void rebuildTree();
    void syncControlsFromActiveLayer();
    void updateDependentControlsEnabled();
    void updateThemeIcons();
    QFrame* createCard(const QString& title, QWidget* parent);

    std::vector<core::BitmapLayer> m_layers;
    size_t                         m_activeLayerIndex{0};
    core::Unit                     m_displayUnit{core::Unit::Millimeters};
    bool                           m_isLight{false};
    bool                           m_isUpdatingUi{false};
    bool                           m_sliderUndoActive{false};
    bool                           m_useCenterRef{true};

    QWidget*                       m_container{nullptr};
    ResponsiveToolGrid*            m_toolGrid{nullptr};
    QToolButton*                   m_btnDuplicate{nullptr};
    QToolButton*                   m_btnDelete{nullptr};
    QToolButton*                   m_btnMoveUp{nullptr};
    QToolButton*                   m_btnMoveDown{nullptr};

    QTreeWidget*                   m_treeWidget{nullptr};

    QSlider*                       m_sliderContrast{nullptr};
    QLabel*                        m_lblContrastVal{nullptr};
    QSlider*                       m_sliderOpacity{nullptr};
    QLabel*                        m_lblOpacityVal{nullptr};

    QToolButton*                   m_btnRefCenter{nullptr};
    QToolButton*                   m_btnRefCorner{nullptr};
    QDoubleSpinBox*                m_spinX{nullptr};
    QDoubleSpinBox*                m_spinY{nullptr};
    QDoubleSpinBox*                m_spinW{nullptr};
    QDoubleSpinBox*                m_spinH{nullptr};
    QToolButton*                   m_btnLockAspect{nullptr};
    QDoubleSpinBox*                m_spinRot{nullptr};
    QDoubleSpinBox*                m_spinRotStep{nullptr};
    QToolButton*                   m_btnRotCcw{nullptr};
    QToolButton*                   m_btnRotCw{nullptr};
    QPushButton*                   m_btnResetPivot{nullptr};
    QLabel*                        m_lblSourceInfo{nullptr};
    QPushButton*                   m_btnOriginalDpi{nullptr};
    QPushButton*                   m_btnSetDpi{nullptr};
    QPushButton*                   m_btnFitModel{nullptr};

    QPushButton*                   m_btnVectorize{nullptr};
    QPushButton*                   m_btnToRelief{nullptr};
    QPushButton*                   m_btnHalftone{nullptr};
};

} // namespace degmill::ui
