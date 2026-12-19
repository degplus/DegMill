// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "VectorLayersDock.hpp"
#include "ResponsiveToolGrid.hpp"
#include "ThemeIcon.hpp"
#include <QHBoxLayout>
#include <QHeaderView>
#include <QColorDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QMenu>
#include <algorithm>

namespace degmill::ui {

VectorLayersDock::VectorLayersDock(QWidget* parent)
    : QDockWidget(tr("Vector Layers"), parent) {
    setAllowedAreas(Qt::AllDockWidgetAreas);
    setMinimumWidth(140);
    setupUi();
}

void VectorLayersDock::setupUi() {
    auto* container = new QWidget(this);
    container->setObjectName(QStringLiteral("VectorLayersContainer"));
    m_container = container;
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    // Toolbar buttons (Positioned at TOP of dock with responsive wrapping)
    auto* grid = new ResponsiveToolGrid(container, 36, 2, 6);
    grid->addButton(QStringLiteral(":/icons/icons/layers/VectorLayerNew.svg"), tr("Create a new vector layer"), [this] { onAddLayer(); });
    grid->addButton(QStringLiteral(":/icons/icons/file/edit-delete.svg"), tr("Delete the active vector layer"), [this] { onDeleteLayer(); });
    grid->addButton(QStringLiteral(":/icons/icons/layers/VectorLayersMerge.svg"), tr("Merge all vector layers into one"), [this] { onMergeLayers(); });
    grid->addButton(QStringLiteral(":/icons/icons/layers/VectorLayerUp.svg"), tr("Move active layer up"), [this] { onMoveLayerUp(); });
    grid->addButton(QStringLiteral(":/icons/icons/layers/VectorLayerDown.svg"), tr("Move active layer down"), [this] { onMoveLayerDown(); });

    m_btnMultiLayerSelect = grid->addButton(
        QStringLiteral(":/icons/icons/view/tool-select.svg"),
        tr("Box-Select Mode (Toggle):\nChecked = Select across all visible unlocked layers\nUnchecked = Select only within active layer"),
        nullptr
    );
    m_btnMultiLayerSelect->setCheckable(true);
    m_btnMultiLayerSelect->setChecked(true);
    connect(m_btnMultiLayerSelect, &QToolButton::toggled, this, &VectorLayersDock::multiLayerSelectionToggled);

    layout->addWidget(grid);

    m_treeWidget = new QTreeWidget(container);
    m_treeWidget->setHeaderLabels({
        tr("Vis"),
        tr("Lock"),
        tr("Color"),
        tr("Layer Name"),
        tr("Vectors")
    });

    auto* header = m_treeWidget->header();
    header->setSectionsClickable(true);
    header->setSortIndicatorShown(false);
    header->setCursor(Qt::PointingHandCursor);
    header->resizeSection(0, 38);
    header->resizeSection(1, 40);
    header->resizeSection(2, 45);
    header->resizeSection(3, 100);
    header->resizeSection(4, 50);
    m_treeWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_treeWidget->setRootIsDecorated(false);
    m_treeWidget->setIconSize(QSize(20, 20));
    m_treeWidget->setStyleSheet(QStringLiteral(
        "QTreeWidget { background-color: #18181B; border: 1px solid #27272A; color: #E4E4E7; }"
        "QTreeWidget::item { height: 24px; color: #E4E4E7; }"
        "QTreeWidget::item:hover { background-color: #2A2A2E; color: #ffffff; }"
        "QTreeWidget::item:selected { background-color: #38383E; color: #ffffff; }"
        "QHeaderView::section { background-color: #202023; color: #A1A1AA; border: none; border-right: 1px solid #27272A; border-bottom: 1px solid #27272A; padding: 3px 6px; font-size: 11px; font-weight: 600; }"
        "QHeaderView::section:hover { background-color: #2A2A2E; color: #ffffff; }"
        "QHeaderView::section:pressed { background-color: #38383E; color: #ffffff; }"
    ));
    m_treeWidget->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);
    m_treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(header, &QHeaderView::sectionClicked, this, [this](int logicalIndex) {
        if (logicalIndex == 0) {
            // Master toggle: All-or-none visibility for all vector layers
            bool anyVis = false;
            for (const auto& l : m_layers) {
                if (l.visible) {
                    anyVis = true;
                    break;
                }
            }
            const bool newState = !anyVis;
            for (auto& l : m_layers) {
                l.visible = newState;
            }
            rebuildTree();
            emit layersModified(m_layers);
        } else if (logicalIndex == 3) {
            // Sort by Layer Name: toggle Ascending / Descending
            if (!m_hasSorted) {
                m_sortOrder = Qt::AscendingOrder;
                m_hasSorted = true;
            } else {
                m_sortOrder = (m_sortOrder == Qt::AscendingOrder) ? Qt::DescendingOrder : Qt::AscendingOrder;
            }
            m_treeWidget->header()->setSortIndicatorShown(true);
            m_treeWidget->header()->setSortIndicator(3, m_sortOrder);

            std::string activeName;
            if (m_activeLayerIndex < m_layers.size()) {
                activeName = m_layers[m_activeLayerIndex].name;
            }

            std::sort(m_layers.begin(), m_layers.end(), [this](const core::VectorLayer& a, const core::VectorLayer& b) {
                int cmp = QString::compare(QString::fromStdString(a.name), QString::fromStdString(b.name), Qt::CaseInsensitive);
                if (cmp == 0) {
                    cmp = (a.name < b.name) ? -1 : (a.name > b.name ? 1 : 0);
                }
                return (m_sortOrder == Qt::AscendingOrder) ? (cmp < 0) : (cmp > 0);
            });

            if (!activeName.empty()) {
                for (size_t i = 0; i < m_layers.size(); ++i) {
                    if (m_layers[i].name == activeName) {
                        m_activeLayerIndex = i;
                        break;
                    }
                }
            }

            rebuildTree();
            emit layersModified(m_layers);
            emit activeLayerChanged(m_activeLayerIndex);
        }
    });

    connect(m_treeWidget, &QTreeWidget::itemClicked, this, &VectorLayersDock::onItemClicked);
    connect(m_treeWidget, &QTreeWidget::itemDoubleClicked, this, &VectorLayersDock::onItemDoubleClicked);
    connect(m_treeWidget, &QTreeWidget::itemChanged, this, &VectorLayersDock::onItemChanged);
    connect(m_treeWidget, &QTreeWidget::customContextMenuRequested, this, &VectorLayersDock::showContextMenu);
    m_treeWidget->viewport()->installEventFilter(this);

    layout->addWidget(m_treeWidget);
    setWidget(container);
}

bool VectorLayersDock::isMultiLayerSelectionEnabled() const noexcept {
    return m_btnMultiLayerSelect ? m_btnMultiLayerSelect->isChecked() : true;
}

void VectorLayersDock::setMultiLayerSelectionEnabled(bool enabled) {
    if (m_btnMultiLayerSelect && m_btnMultiLayerSelect->isChecked() != enabled) {
        m_btnMultiLayerSelect->setChecked(enabled);
    }
}

void VectorLayersDock::setLayers(const std::vector<core::VectorLayer>& layers) {
    m_layers = layers;
    if (m_layers.empty()) {
        core::VectorLayer defaultLayer;
        defaultLayer.name = "Layer 1";
        defaultLayer.color = "#000000";
        m_layers.push_back(defaultLayer);
    }
    if (m_activeLayerIndex >= m_layers.size()) {
        m_activeLayerIndex = 0;
    }
    rebuildTree();
}

void VectorLayersDock::rebuildTree() {
    m_treeWidget->blockSignals(true);
    m_treeWidget->clear();

    for (size_t i = 0; i < m_layers.size(); ++i) {
        const auto& layer = m_layers[i];
        auto* item = new QTreeWidgetItem(m_treeWidget);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
        item->setIcon(0, ThemeIcon::get(layer.visible ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
                                                       : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
        item->setText(0, QString());
        item->setIcon(1, ThemeIcon::get(layer.locked ? QStringLiteral(":/icons/icons/layers/VectorLayerLock.svg")
                                                       : QStringLiteral(":/icons/icons/layers/VectorLayerUnlock.svg"), m_isLight));
        item->setText(1, QString());
        // Draw crisp color swatch with subtle 0.5px hairline border
        QPixmap colorPix(16, 16);
        colorPix.fill(Qt::transparent);
        {
            QPainter p(&colorPix);
            p.setRenderHint(QPainter::Antialiasing, true);
            const QColor col(QString::fromStdString(layer.color));
            p.setBrush(col.isValid() ? col : QColor(0, 0, 0));
            QPen borderPen(QColor(180, 180, 180, 180));
            borderPen.setWidthF(0.75);
            p.setPen(borderPen);
            p.drawRoundedRect(QRectF(1.0, 1.0, 13.5, 13.5), 2.5, 2.5);
        }
        item->setIcon(2, QIcon(colorPix));
        item->setText(2, QString());
        item->setTextAlignment(2, Qt::AlignCenter);
        const QString layerName = QString::fromStdString(layer.name);
        item->setText(3, layerName);
        item->setToolTip(3, layerName);
        item->setText(4, QString::number(layer.polylines.size()));

        if (i == m_activeLayerIndex) {
            item->setBackground(3, m_isLight ? QBrush(QColor(0xEE, 0xEE, 0xEE)) : QBrush(QColor(56, 56, 62)));
            item->setForeground(3, m_isLight ? QBrush(QColor(0x18, 0x18, 0x1B)) : QBrush(QColor(255, 255, 255)));
        } else if (m_isLight) {
            item->setForeground(3, QBrush(QColor(0x18, 0x18, 0x1B)));
        }
    }
    m_treeWidget->blockSignals(false);
    if (m_hasSorted) {
        auto* header = m_treeWidget->header();
        header->setSortIndicatorShown(true);
        header->setSortIndicator(3, m_sortOrder);
    }
}

void VectorLayersDock::setActiveLayerColor(const QColor& color) {
    if (m_activeLayerIndex < m_layers.size()) {
        m_layers[m_activeLayerIndex].color = color.name().toStdString();
        rebuildTree();
        emit layersModified(m_layers);
    }
}

void VectorLayersDock::setActiveLayerIndex(size_t index) {
    if (index < m_layers.size() && index != m_activeLayerIndex) {
        m_activeLayerIndex = index;
        rebuildTree();
    }
}

void VectorLayersDock::onItemClicked(QTreeWidgetItem* item, int column) {
    const int row = m_treeWidget->indexOfTopLevelItem(item);
    if (row < 0 || static_cast<size_t>(row) >= m_layers.size()) return;

    const bool layerChanged = (m_activeLayerIndex != static_cast<size_t>(row));
    m_activeLayerIndex = static_cast<size_t>(row);

    if (column == 0) {
        // Toggle visibility
        m_layers[m_activeLayerIndex].visible = !m_layers[m_activeLayerIndex].visible;
        rebuildTree();
        emit layersModified(m_layers);
        if (layerChanged) emit activeLayerChanged(m_activeLayerIndex);
    } else if (column == 1) {
        // Toggle lock
        m_layers[m_activeLayerIndex].locked = !m_layers[m_activeLayerIndex].locked;
        rebuildTree();
        emit layersModified(m_layers);
        if (layerChanged) emit activeLayerChanged(m_activeLayerIndex);
    } else if (column == 2) {
        // Change color
        const QColor current(QString::fromStdString(m_layers[m_activeLayerIndex].color));
        const QColor newCol = QColorDialog::getColor(current, this, tr("Layer Color"));
        if (newCol.isValid()) {
            m_layers[m_activeLayerIndex].color = newCol.name().toStdString();
            rebuildTree();
            emit layersModified(m_layers);
        }
    } else {
        if (layerChanged) {
            for (int r = 0; r < m_treeWidget->topLevelItemCount(); ++r) {
                auto* it = m_treeWidget->topLevelItem(r);
                if (r == static_cast<int>(m_activeLayerIndex)) {
                    it->setBackground(3, QBrush(QColor(56, 56, 62)));
                } else {
                    it->setBackground(3, QBrush(Qt::NoBrush));
                }
            }
            emit activeLayerChanged(m_activeLayerIndex);
        }
    }
}

bool VectorLayersDock::eventFilter(QObject* watched, QEvent* event) {
    if (m_treeWidget && watched == m_treeWidget->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::RightButton) {
                const QPoint pos = me->pos();
                QTreeWidgetItem* item = m_treeWidget->itemAt(pos);
                const int col = m_treeWidget->columnAt(pos.x());
                if (item && col == 0) {
                    const int row = m_treeWidget->indexOfTopLevelItem(item);
                    if (row >= 0 && static_cast<size_t>(row) < m_layers.size()) {
                        onEyeRightClicked(static_cast<size_t>(row));
                        return true;
                    }
                }
            }
        } else if (event->type() == QEvent::ContextMenu) {
            auto* ce = static_cast<QContextMenuEvent*>(event);
            const int col = m_treeWidget->columnAt(ce->pos().x());
            if (col == 0) {
                return true;
            }
        }
    }
    return QDockWidget::eventFilter(watched, event);
}

void VectorLayersDock::onEyeRightClicked(size_t rowIndex) {
    if (rowIndex >= m_layers.size()) return;

    // Check if rowIndex is currently the ONLY visible layer
    bool isOnlyVisible = m_layers[rowIndex].visible;
    if (isOnlyVisible) {
        for (size_t i = 0; i < m_layers.size(); ++i) {
            if (i != rowIndex && m_layers[i].visible) {
                isOnlyVisible = false;
                break;
            }
        }
    }

    if (isOnlyVisible) {
        // Invert: turn OFF the clicked layer and turn ON all other layers
        m_layers[rowIndex].visible = false;
        for (size_t i = 0; i < m_layers.size(); ++i) {
            if (i != rowIndex) {
                m_layers[i].visible = true;
            }
        }
    } else {
        // Isolate: turn ON the clicked layer and turn OFF all other layers
        for (size_t i = 0; i < m_layers.size(); ++i) {
            m_layers[i].visible = (i == rowIndex);
        }
    }

    const bool layerChanged = (m_activeLayerIndex != rowIndex);
    m_activeLayerIndex = rowIndex;

    rebuildTree();
    emit layersModified(m_layers);
    if (layerChanged) {
        emit activeLayerChanged(m_activeLayerIndex);
    }
}

void VectorLayersDock::onItemDoubleClicked(QTreeWidgetItem* item, int column) {
    if (column == 3 && item) {
        m_treeWidget->editItem(item, 3);
    }
}

void VectorLayersDock::onItemChanged(QTreeWidgetItem* item, int column) {
    if (column != 3 || !item) return;
    const int row = m_treeWidget->indexOfTopLevelItem(item);
    if (row < 0 || static_cast<size_t>(row) >= m_layers.size()) return;

    const QString newName = item->text(3).trimmed();
    if (!newName.isEmpty() && newName.toStdString() != m_layers[row].name) {
        m_layers[row].name = newName.toStdString();
        emit layersModified(m_layers);
    } else {
        item->setText(3, QString::fromStdString(m_layers[row].name));
    }
}

void VectorLayersDock::onAddLayer() {
    core::VectorLayer newLayer;
    newLayer.name = "Layer " + std::to_string(m_layers.size() + 1);

    newLayer.color = "#000000";

    m_layers.push_back(newLayer);
    m_activeLayerIndex = m_layers.size() - 1;
    rebuildTree();
    emit layersModified(m_layers);
    emit activeLayerChanged(m_activeLayerIndex);
}

void VectorLayersDock::onDeleteLayer() {
    onDeleteLayerProtected(m_activeLayerIndex);
}

void VectorLayersDock::onDeleteLayerProtected(size_t layerIndex) {
    if (m_layers.size() <= 1) {
        QMessageBox::information(this, tr("Layer Management"),
            tr("Cannot delete the only remaining layer."));
        return;
    }

    if (layerIndex >= m_layers.size()) return;
    auto& layerToDelete = m_layers[layerIndex];

    if (!layerToDelete.polylines.empty()) {
        QMessageBox msgBox(this);
        msgBox.setWindowTitle(tr("Confirm Delete Layer"));
        msgBox.setText(tr("Layer '%1' contains %2 vector(s).\nDo you want to delete the vectors or move them to the active layer?")
                       .arg(QString::fromStdString(layerToDelete.name))
                       .arg(layerToDelete.polylines.size()));
        msgBox.setIcon(QMessageBox::Question);

        msgBox.addButton(tr("Delete Vectors"), QMessageBox::DestructiveRole);
        auto* btnMove = msgBox.addButton(tr("Move to Active Layer"), QMessageBox::ActionRole);
        auto* btnCancel = msgBox.addButton(tr("Cancel"), QMessageBox::RejectRole);

        msgBox.setDefaultButton(btnCancel);
        msgBox.exec();

        if (msgBox.clickedButton() == btnCancel) {
            return;
        }

        if (msgBox.clickedButton() == btnMove) {
            size_t targetIdx = m_activeLayerIndex;
            if (targetIdx == layerIndex) {
                targetIdx = (layerIndex == 0) ? 1 : (layerIndex - 1);
            }
            if (targetIdx < m_layers.size() && targetIdx != layerIndex) {
                for (auto& poly : layerToDelete.polylines) {
                    m_layers[targetIdx].polylines.push_back(std::move(poly));
                }
            }
        }
    }

    m_layers.erase(m_layers.begin() + layerIndex);
    if (m_activeLayerIndex >= m_layers.size()) {
        m_activeLayerIndex = m_layers.size() - 1;
    }
    rebuildTree();
    emit layersModified(m_layers);
    emit activeLayerChanged(m_activeLayerIndex);
}

void VectorLayersDock::onDuplicateLayer(size_t layerIndex) {
    if (layerIndex >= m_layers.size()) return;

    core::VectorLayer dup = m_layers[layerIndex];
    dup.name += " (Copy)";

    m_layers.insert(m_layers.begin() + layerIndex + 1, dup);
    m_activeLayerIndex = layerIndex + 1;
    rebuildTree();
    emit layersModified(m_layers);
    emit activeLayerChanged(m_activeLayerIndex);
}

void VectorLayersDock::onRenameLayer(size_t layerIndex) {
    if (layerIndex >= m_layers.size()) return;

    bool ok = false;
    const QString currentName = QString::fromStdString(m_layers[layerIndex].name);
    const QString newName = QInputDialog::getText(
        this, tr("Rename Layer"),
        tr("New layer name:"),
        QLineEdit::Normal, currentName, &ok
    );

    if (ok && !newName.trimmed().isEmpty() && newName != currentName) {
        m_layers[layerIndex].name = newName.trimmed().toStdString();
        rebuildTree();
        emit layersModified(m_layers);
    }
}

void VectorLayersDock::onChangeLayerColor(size_t layerIndex) {
    if (layerIndex >= m_layers.size()) return;

    const QColor current(QString::fromStdString(m_layers[layerIndex].color));
    const QColor newCol = QColorDialog::getColor(current, this, tr("Select Layer Color"));
    if (newCol.isValid()) {
        m_layers[layerIndex].color = newCol.name().toStdString();
        rebuildTree();
        emit layersModified(m_layers);
    }
}

void VectorLayersDock::showContextMenu(const QPoint& pos) {
    QTreeWidgetItem* item = m_treeWidget->itemAt(pos);
    if (!item) return;

    const int col = m_treeWidget->columnAt(pos.x());
    if (col == 0) return; // Column 0 handles eye right-click isolate/invert

    const int row = m_treeWidget->indexOfTopLevelItem(item);
    if (row < 0 || static_cast<size_t>(row) >= m_layers.size()) return;

    const size_t layerIdx = static_cast<size_t>(row);

    QMenu menu(this);
    auto* actSelectAll = menu.addAction(QIcon(QStringLiteral(":/icons/icons/view/tool-select.svg")),
                                        tr("Select All Vectors on this Layer"));
    connect(actSelectAll, &QAction::triggered, this, [this, layerIdx] {
        emit requestSelectAllOnLayer(layerIdx);
    });

    menu.addSeparator();

    auto* actMoveSel = menu.addAction(tr("Move Selected Vectors to this Layer"));
    connect(actMoveSel, &QAction::triggered, this, [this, layerIdx] {
        emit requestMoveSelectedToLayer(layerIdx);
    });

    auto* actCopySel = menu.addAction(tr("Copy Selected Vectors to this Layer"));
    connect(actCopySel, &QAction::triggered, this, [this, layerIdx] {
        emit requestCopySelectedToLayer(layerIdx);
    });

    menu.addSeparator();

    auto* actDuplicate = menu.addAction(QIcon(QStringLiteral(":/icons/icons/layers/VectorLayerNew.svg")),
                                        tr("Duplicate Layer"));
    connect(actDuplicate, &QAction::triggered, this, [this, layerIdx] {
        onDuplicateLayer(layerIdx);
    });

    auto* actRename = menu.addAction(tr("Rename Layer"));
    connect(actRename, &QAction::triggered, this, [this, layerIdx] {
        onRenameLayer(layerIdx);
    });

    auto* actColor = menu.addAction(tr("Change Layer Color..."));
    connect(actColor, &QAction::triggered, this, [this, layerIdx] {
        onChangeLayerColor(layerIdx);
    });

    menu.addSeparator();

    auto* actDelete = menu.addAction(QIcon(QStringLiteral(":/icons/icons/file/edit-delete.svg")),
                                     tr("Delete Layer..."));
    connect(actDelete, &QAction::triggered, this, [this, layerIdx] {
        onDeleteLayerProtected(layerIdx);
    });

    menu.exec(m_treeWidget->viewport()->mapToGlobal(pos));
}

void VectorLayersDock::onMergeLayers() {
    if (m_layers.size() <= 1) return;

    const auto res = QMessageBox::question(
        this, tr("Merge Layers"),
        tr("Merge all vector layers into '%1'?")
            .arg(QString::fromStdString(m_layers.front().name)),
        QMessageBox::Yes | QMessageBox::No
    );
    if (res != QMessageBox::Yes) return;

    for (size_t i = 1; i < m_layers.size(); ++i) {
        for (auto& poly : m_layers[i].polylines) {
            m_layers.front().polylines.push_back(std::move(poly));
        }
    }
    m_layers.resize(1);
    m_activeLayerIndex = 0;
    rebuildTree();
    emit layersModified(m_layers);
    emit activeLayerChanged(0);
}

void VectorLayersDock::onMoveLayerUp() {
    if (m_activeLayerIndex > 0 && m_activeLayerIndex < m_layers.size()) {
        m_hasSorted = false;
        m_treeWidget->header()->setSortIndicatorShown(false);
        std::swap(m_layers[m_activeLayerIndex], m_layers[m_activeLayerIndex - 1]);
        m_activeLayerIndex--;
        rebuildTree();
        emit layersModified(m_layers);
        emit activeLayerChanged(m_activeLayerIndex);
    }
}

void VectorLayersDock::onMoveLayerDown() {
    if (m_activeLayerIndex + 1 < m_layers.size()) {
        m_hasSorted = false;
        m_treeWidget->header()->setSortIndicatorShown(false);
        std::swap(m_layers[m_activeLayerIndex], m_layers[m_activeLayerIndex + 1]);
        m_activeLayerIndex++;
        rebuildTree();
        emit layersModified(m_layers);
        emit activeLayerChanged(m_activeLayerIndex);
    }
}

void VectorLayersDock::updateTheme(bool isLight) {
    m_isLight = isLight;
    if (m_container) {
        m_container->setStyleSheet(isLight
            ? QStringLiteral("#VectorLayersContainer { background-color: #FFFFFF; }")
            : QStringLiteral("#VectorLayersContainer { background-color: #18181B; }"));
    }
    if (m_treeWidget) {
        if (isLight) {
            m_treeWidget->setStyleSheet(QStringLiteral(
                "QTreeWidget { background-color: #FAFAFA; border: 1px solid #CBD5E1; color: #18181B; }"
                "QTreeWidget::item { height: 26px; color: #18181B; }"
                "QTreeWidget::item:hover { background-color: #EEEEEE; color: #18181B; }"
                "QTreeWidget::item:selected { background-color: #EEEEEE; color: #18181B; }"
                "QHeaderView::section { background-color: #F4F4F6; color: #71717A; border: none; border-right: 1px solid #CBD5E1; border-bottom: 1px solid #CBD5E1; padding: 3px 6px; font-size: 11px; font-weight: 600; }"
                "QHeaderView::section:hover { background-color: #E2E8F0; color: #18181B; }"
                "QHeaderView::section:pressed { background-color: #CBD5E1; color: #18181B; }"
            ));
        } else {
            m_treeWidget->setStyleSheet(QStringLiteral(
                "QTreeWidget { background-color: #18181B; border: 1px solid #27272A; color: #E4E4E7; }"
                "QTreeWidget::item { height: 24px; color: #E4E4E7; }"
                "QTreeWidget::item:hover { background-color: #2A2A2E; color: #ffffff; }"
                "QTreeWidget::item:selected { background-color: #38383E; color: #ffffff; }"
                "QHeaderView::section { background-color: #202023; color: #A1A1AA; border: none; border-right: 1px solid #27272A; border-bottom: 1px solid #27272A; padding: 3px 6px; font-size: 11px; font-weight: 600; }"
                "QHeaderView::section:hover { background-color: #2A2A2E; color: #ffffff; }"
                "QHeaderView::section:pressed { background-color: #38383E; color: #ffffff; }"
            ));
        }
        auto* header = m_treeWidget->header();
        header->setSectionsClickable(true);
        header->setCursor(Qt::PointingHandCursor);
        if (m_hasSorted) {
            header->setSortIndicatorShown(true);
            header->setSortIndicator(3, m_sortOrder);
        }
    }
    const auto grids = findChildren<ResponsiveToolGrid*>();
    for (auto* g : grids) {
        g->updateTheme(isLight);
    }
    rebuildTree();
}

} // namespace degmill::ui
