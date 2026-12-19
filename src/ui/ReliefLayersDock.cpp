// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ReliefLayersDock.hpp"
#include "ResponsiveToolGrid.hpp"
#include "ThemeIcon.hpp"
#include "core/ProjectDocument.hpp"
#include <QVBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QMessageBox>
#include <QMenu>
#include <QMouseEvent>
#include <QIcon>

namespace degmill::ui {

ReliefLayersDock::ReliefLayersDock(QWidget* parent)
    : QDockWidget(tr("Relief Layers"), parent) {
    setAllowedAreas(Qt::AllDockWidgetAreas);
    setMinimumWidth(140);
    setupUi();
}

void ReliefLayersDock::setupUi() {
    auto* container = new QWidget(this);
    container->setObjectName(QStringLiteral("ReliefLayersContainer"));
    m_container = container;
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    // Responsive Toolbar on top
    auto* grid = new ResponsiveToolGrid(container, 36, 2, 6);
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefLayerAdd.svg"),
                    tr("Create a new relief layer on active side"),
                    [this] { onAddLayer(); });
    grid->addButton(QStringLiteral(":/icons/icons/file/edit-delete.svg"),
                    tr("Delete the active relief layer"),
                    [this] { onDeleteLayer(); });
    grid->addButton(QStringLiteral(":/icons/icons/relief/ReliefLayerDuplicate.svg"),
                    tr("Duplicate the active relief layer"),
                    [this] { onDuplicateLayer(); });
    grid->addButton(QStringLiteral(":/icons/icons/layers/VectorLayerUp.svg"),
                    tr("Move active layer up"),
                    [this] { onMoveLayerUp(); });
    grid->addButton(QStringLiteral(":/icons/icons/layers/VectorLayerDown.svg"),
                    tr("Move active layer down"),
                    [this] { onMoveLayerDown(); });

    layout->addWidget(grid);

    m_treeWidget = new QTreeWidget(container);
    m_treeWidget->setHeaderLabels({
        tr("Layer Name"),
        tr("Vis"),
        tr("Mode")
    });

    auto* header = m_treeWidget->header();
    header->setStretchLastSection(false);
    header->setSectionResizeMode(0, QHeaderView::Stretch);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    header->resizeSection(1, 38);
    header->setSectionResizeMode(2, QHeaderView::Fixed);
    header->resizeSection(2, 48);
    header->setSectionsClickable(true);
    header->setSortIndicatorShown(false);
    header->setCursor(Qt::PointingHandCursor);

    m_treeWidget->setRootIsDecorated(true);
    m_treeWidget->setIndentation(18);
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
    m_treeWidget->setAnimated(true);
    m_treeWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    m_treeWidget->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);

    connect(header, &QHeaderView::sectionClicked, this, [this](int logicalIndex) {
        if (logicalIndex == 1) {
            // Master toggle: All-or-none visibility for active side relief layers
            if (!m_document) return;
            const auto side = activeSide();
            bool anyVis = false;
            for (const auto& l : m_document->reliefStack().layers()) {
                if (l && l->side() == side && l->isVisible()) {
                    anyVis = true;
                    break;
                }
            }
            const bool newState = !anyVis;
            m_document->pushReliefUndo(tr("Toggle All Relief Layers Visibility"));
            for (auto& l : m_document->reliefStack().layers()) {
                if (l && l->side() == side) {
                    l->setVisible(newState);
                }
            }
            m_document->reliefStack().invalidateComposite();
            m_document->markDirty();
            rebuildTree();
            emit reliefModified();
        }
    });

    connect(m_treeWidget, &QTreeWidget::itemClicked, this, &ReliefLayersDock::onItemClicked);
    connect(m_treeWidget, &QTreeWidget::itemDoubleClicked, this, &ReliefLayersDock::onItemDoubleClicked);
    connect(m_treeWidget, &QTreeWidget::itemChanged, this, &ReliefLayersDock::onItemChanged);
    connect(m_treeWidget, &QTreeWidget::customContextMenuRequested, this, &ReliefLayersDock::showContextMenu);
    m_treeWidget->viewport()->installEventFilter(this);

    layout->addWidget(m_treeWidget);
    setWidget(container);
}

void ReliefLayersDock::setDocument(core::ProjectDocument* doc) {
    m_document = doc;
    refresh();
}

void ReliefLayersDock::refresh() {
    rebuildTree();
}

relief::ReliefSide ReliefLayersDock::activeSide() const noexcept {
    if (m_document) {
        return m_document->reliefStack().activeSide();
    }
    return relief::ReliefSide::Front;
}

void ReliefLayersDock::setActiveSide(relief::ReliefSide side) {
    if (m_document) {
        const bool changed = (m_document->reliefStack().activeSide() != side);
        if (changed) {
            m_document->reliefStack().setActiveSide(side);
        }
        const auto& layers = m_document->reliefStack().layers();
        const size_t currentActive = m_document->reliefStack().activeLayerIndex();
        if (currentActive >= layers.size() || (layers[currentActive] && layers[currentActive]->side() != side)) {
            for (size_t i = 0; i < layers.size(); ++i) {
                if (layers[i] && layers[i]->side() == side) {
                    m_document->reliefStack().setActiveLayerIndex(i);
                    emit activeLayerChanged(i);
                    break;
                }
            }
        }
        rebuildTree();
        emit activeSideChanged(side);
        emit reliefModified();
    }
}

int ReliefLayersDock::findStackIndex(QTreeWidgetItem* item) const {
    if (!item || item == m_frontRootItem || item == m_backRootItem) return -1;
    QVariant val = item->data(0, Qt::UserRole);
    if (val.isValid()) {
        return val.toInt();
    }
    return -1;
}

void ReliefLayersDock::rebuildTree() {
    if (!m_document) {
        m_treeWidget->clear();
        return;
    }

    m_isUpdatingTree = true;
    m_treeWidget->blockSignals(true);
    m_treeWidget->clear();

    const auto activeSideVal = m_document->reliefStack().activeSide();
    const auto& layers = m_document->reliefStack().layers();
    const size_t activeIdx = m_document->reliefStack().activeLayerIndex();

    size_t frontCount = 0;
    size_t backCount = 0;
    bool anyFrontVisible = false;
    bool anyBackVisible = false;

    for (const auto& l : layers) {
        if (!l) continue;
        if (l->side() == relief::ReliefSide::Back) {
            backCount++;
            if (l->isVisible()) anyBackVisible = true;
        } else {
            frontCount++;
            if (l->isVisible()) anyFrontVisible = true;
        }
    }

    // Root folder: Front Relief
    // Root folder: Front Relief
    m_frontRootItem = new QTreeWidgetItem(m_treeWidget);
    m_frontRootItem->setText(0, tr("Front Relief (%1)").arg(frontCount));
    m_frontRootItem->setToolTip(0, m_frontRootItem->text(0));
    m_frontRootItem->setIcon(1, ThemeIcon::get(anyFrontVisible ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
                                                               : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
    m_frontRootItem->setText(1, QString());
    m_frontRootItem->setToolTip(1, tr("Toggle all Front Relief layers"));
    m_frontRootItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    QFont fRoot = m_frontRootItem->font(0);
    fRoot.setBold(true);
    m_frontRootItem->setFont(0, fRoot);
    if (activeSideVal == relief::ReliefSide::Front) {
        m_frontRootItem->setForeground(0, QBrush(QColor(217, 119, 36)));
    } else if (m_isLight) {
        m_frontRootItem->setForeground(0, QBrush(QColor(0x18, 0x18, 0x1B)));
    }

    // Root folder: Back Relief
    m_backRootItem = new QTreeWidgetItem(m_treeWidget);
    m_backRootItem->setText(0, tr("Back Relief (%1)").arg(backCount));
    m_backRootItem->setToolTip(0, m_backRootItem->text(0));
    m_backRootItem->setIcon(1, ThemeIcon::get(anyBackVisible ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
                                                             : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
    m_backRootItem->setText(1, QString());
    m_backRootItem->setToolTip(1, tr("Toggle all Back Relief layers"));
    m_backRootItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    m_backRootItem->setFont(0, fRoot);
    if (activeSideVal == relief::ReliefSide::Back) {
        m_backRootItem->setForeground(0, QBrush(QColor(217, 119, 36)));
    } else if (m_isLight) {
        m_backRootItem->setForeground(0, QBrush(QColor(0x18, 0x18, 0x1B)));
    }

    // Layer items grouped under their respective side folders
    for (size_t i = 0; i < layers.size(); ++i) {
        const auto& layer = layers[i];
        if (!layer) continue;

        QTreeWidgetItem* parentRoot = (layer->side() == relief::ReliefSide::Back) ? m_backRootItem : m_frontRootItem;
        auto* item = new QTreeWidgetItem(parentRoot);
        item->setData(0, Qt::UserRole, static_cast<int>(i));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);

        // Column 0: Layer Name (indented along tree branch)
        const QString layerName = QString::fromStdString(layer->name());
        item->setText(0, layerName);
        item->setToolTip(0, layerName);

        // Column 1: Visibility (crisp 16x16 vector icon)
        item->setIcon(1, ThemeIcon::get(layer->isVisible() ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
                                                           : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
        item->setText(1, QString());
        item->setToolTip(1, layer->isVisible() ? tr("Visible (click to hide)") : tr("Hidden (click to show)"));

        // Column 2: Combine Mode
        QString modeBadge;
        QString iconPath;
        switch (layer->blendMode()) {
            case relief::BlendMode::Add:
                modeBadge = QStringLiteral("+");
                iconPath = QStringLiteral(":/icons/icons/relief/ReliefLayerAdd.svg");
                break;
            case relief::BlendMode::Subtract:
                modeBadge = QStringLiteral("-");
                iconPath = QStringLiteral(":/icons/icons/relief/ReliefLayerSubtract.svg");
                break;
            case relief::BlendMode::MergeHigh:
                modeBadge = QStringLiteral("++");
                iconPath = QStringLiteral(":/icons/icons/relief/ReliefLayerMergeHigh.svg");
                break;
            case relief::BlendMode::MergeLow:
                modeBadge = QStringLiteral("v");
                iconPath = QStringLiteral(":/icons/icons/relief/ReliefLayerMergeLow.svg");
                break;
            case relief::BlendMode::Multiply:
                modeBadge = QStringLiteral("*");
                iconPath = QStringLiteral(":/icons/icons/relief/ReliefLayerMultiply.svg");
                break;
            case relief::BlendMode::Replace:
                modeBadge = QStringLiteral("R");
                iconPath = QStringLiteral(":/icons/icons/relief/ReliefLayerReplace.svg");
                break;
        }
        item->setIcon(2, ThemeIcon::get(iconPath, m_isLight));
        item->setText(2, modeBadge);
        item->setTextAlignment(2, Qt::AlignCenter);
        item->setToolTip(2, tr("Combine Mode: %1 (click to change)").arg(modeBadge));

        // Highlight active layer
        if (i == activeIdx) {
            item->setBackground(0, m_isLight ? QBrush(QColor(0xEE, 0xEE, 0xEE)) : QBrush(QColor(56, 56, 62)));
            item->setForeground(0, m_isLight ? QBrush(QColor(0x18, 0x18, 0x1B)) : QBrush(QColor(255, 255, 255)));
            m_treeWidget->setCurrentItem(item);
        } else if (m_isLight) {
            item->setForeground(0, QBrush(QColor(0x18, 0x18, 0x1B)));
        }
    }

    m_treeWidget->expandAll();
    m_treeWidget->blockSignals(false);
    m_isUpdatingTree = false;
}

void ReliefLayersDock::onAddLayer() {
    if (!m_document) return;

    const auto side = activeSide();
    bool ok = false;
    const QString layerName = QInputDialog::getText(
        this,
        tr("New Relief Layer"),
        tr("Layer Name:"),
        QLineEdit::Normal,
        tr("Relief Layer %1").arg(m_document->reliefStack().layerCount() + 1),
        &ok
    );
    if (!ok || layerName.trimmed().isEmpty()) return;

    m_document->pushReliefUndo(tr("Add Relief Layer: ") + layerName);
    size_t newIdx = m_document->reliefStack().addLayer(
        layerName.trimmed().toStdString(),
        relief::BlendMode::Add,
        side
    );
    m_document->reliefStack().setActiveLayerIndex(newIdx);
    m_document->reliefStack().invalidateComposite();
    m_document->markDirty();

    rebuildTree();
    emit reliefModified();
    emit activeLayerChanged(newIdx);
}

void ReliefLayersDock::onDeleteLayer() {
    if (!m_document || m_document->reliefStack().empty()) return;

    auto* current = m_treeWidget->currentItem();
    if (!current || current == m_frontRootItem || current == m_backRootItem) return;

    int idx = findStackIndex(current);
    if (idx < 0 || static_cast<size_t>(idx) >= m_document->reliefStack().layerCount()) return;

    auto layer = m_document->reliefStack().layerAt(static_cast<size_t>(idx));
    if (!layer) return;
    const QString name = QString::fromStdString(layer->name());

    auto reply = QMessageBox::question(
        this,
        tr("Delete Relief Layer"),
        tr("Are you sure you want to delete '%1'?").arg(name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );
    if (reply != QMessageBox::Yes) return;

    m_document->pushReliefUndo(tr("Delete Relief Layer: ") + name);
    m_document->reliefStack().removeLayer(static_cast<size_t>(idx));

    // If active side has no more layers after deletion, auto-switch to opposite side if it has layers
    const auto activeSideNow = m_document->reliefStack().activeSide();
    auto remainingActive = m_document->reliefStack().layersForSide(activeSideNow);
    if (remainingActive.empty()) {
        const auto otherSide = (activeSideNow == relief::ReliefSide::Front) ? relief::ReliefSide::Back : relief::ReliefSide::Front;
        auto otherLayers = m_document->reliefStack().layersForSide(otherSide);
        if (!otherLayers.empty()) {
            m_document->reliefStack().setActiveSide(otherSide);
            emit activeSideChanged(otherSide);
        }
    }

    m_document->reliefStack().invalidateComposite();
    m_document->markDirty();

    rebuildTree();
    emit reliefModified();
    if (!m_document->reliefStack().empty()) {
        emit activeLayerChanged(m_document->reliefStack().activeLayerIndex());
    }
}

void ReliefLayersDock::onDuplicateLayer() {
    if (!m_document || m_document->reliefStack().empty()) return;

    auto* current = m_treeWidget->currentItem();
    if (!current || current == m_frontRootItem || current == m_backRootItem) return;

    int idx = findStackIndex(current);
    if (idx < 0 || static_cast<size_t>(idx) >= m_document->reliefStack().layerCount()) return;

    auto layer = m_document->reliefStack().layerAt(static_cast<size_t>(idx));
    const QString name = layer ? QString::fromStdString(layer->name()) : tr("Layer");

    m_document->pushReliefUndo(tr("Duplicate Relief Layer: ") + name);
    auto clone = m_document->reliefStack().duplicateLayer(static_cast<size_t>(idx));
    if (clone) {
        m_document->reliefStack().invalidateComposite();
        m_document->markDirty();
        rebuildTree();
        emit reliefModified();
        emit activeLayerChanged(m_document->reliefStack().activeLayerIndex());
    }
}

void ReliefLayersDock::onMoveLayerUp() {
    if (!m_document || m_document->reliefStack().layerCount() <= 1) return;

    auto* current = m_treeWidget->currentItem();
    if (!current || current == m_frontRootItem || current == m_backRootItem) return;

    int idx = findStackIndex(current);
    if (idx <= 0 || static_cast<size_t>(idx) >= m_document->reliefStack().layerCount()) return;

    m_document->pushReliefUndo(tr("Move Relief Layer Up"));
    m_document->reliefStack().moveLayer(static_cast<size_t>(idx), static_cast<size_t>(idx - 1));
    m_document->reliefStack().invalidateComposite();
    m_document->markDirty();

    rebuildTree();
    emit reliefModified();
    emit activeLayerChanged(m_document->reliefStack().activeLayerIndex());
}

void ReliefLayersDock::onMoveLayerDown() {
    if (!m_document || m_document->reliefStack().layerCount() <= 1) return;

    auto* current = m_treeWidget->currentItem();
    if (!current || current == m_frontRootItem || current == m_backRootItem) return;

    int idx = findStackIndex(current);
    if (idx < 0 || static_cast<size_t>(idx) + 1 >= m_document->reliefStack().layerCount()) return;

    m_document->pushReliefUndo(tr("Move Relief Layer Down"));
    m_document->reliefStack().moveLayer(static_cast<size_t>(idx), static_cast<size_t>(idx + 1));
    m_document->reliefStack().invalidateComposite();
    m_document->markDirty();

    rebuildTree();
    emit reliefModified();
    emit activeLayerChanged(m_document->reliefStack().activeLayerIndex());
}

void ReliefLayersDock::onToggleSide() {
    if (!m_document) return;
    auto newSide = (activeSide() == relief::ReliefSide::Front) ? relief::ReliefSide::Back : relief::ReliefSide::Front;
    setActiveSide(newSide);
}

bool ReliefLayersDock::invertLayerZ(size_t index) {
    if (!m_document || index >= m_document->reliefStack().layerCount()) return false;
    auto layer = m_document->reliefStack().layerAt(index);
    if (!layer) return false;

    if (layer->isInvertZ()) {
        m_document->pushReliefUndo(tr("Normal Relief Z"));
        layer->setInvertZ(false);
    } else {
        if (layer->matrix().isZero()) return false;
        m_document->pushReliefUndo(tr("Invert Relief Z"));
        layer->invertZEnvelope();
    }

    m_document->reliefStack().invalidateComposite();
    m_document->markDirty();
    rebuildTree();
    emit reliefModified();
    return true;
}

void ReliefLayersDock::onItemClicked(QTreeWidgetItem* item, int column) {
    if (!m_document || m_isUpdatingTree || !item) return;

    if (item == m_frontRootItem) {
        if (column == 1) {
            // Master toggle for Front Relief layers
            bool anyVis = false;
            for (const auto& l : m_document->reliefStack().layers()) {
                if (l && l->side() == relief::ReliefSide::Front && l->isVisible()) {
                    anyVis = true;
                    break;
                }
            }
            m_document->pushReliefUndo(tr("Toggle Front Relief Layers"));
            for (auto& l : m_document->reliefStack().layers()) {
                if (l && l->side() == relief::ReliefSide::Front) {
                    l->setVisible(!anyVis);
                }
            }
            m_document->reliefStack().invalidateComposite();
            m_document->markDirty();
            rebuildTree();
            emit reliefModified();
        } else {
            setActiveSide(relief::ReliefSide::Front);
        }
        return;
    }

    if (item == m_backRootItem) {
        if (column == 1) {
            // Master toggle for Back Relief layers
            bool anyVis = false;
            for (const auto& l : m_document->reliefStack().layers()) {
                if (l && l->side() == relief::ReliefSide::Back && l->isVisible()) {
                    anyVis = true;
                    break;
                }
            }
            m_document->pushReliefUndo(tr("Toggle Back Relief Layers"));
            for (auto& l : m_document->reliefStack().layers()) {
                if (l && l->side() == relief::ReliefSide::Back) {
                    l->setVisible(!anyVis);
                }
            }
            m_document->reliefStack().invalidateComposite();
            m_document->markDirty();
            rebuildTree();
            emit reliefModified();
        } else {
            setActiveSide(relief::ReliefSide::Back);
        }
        return;
    }

    int idx = findStackIndex(item);
    if (idx < 0 || static_cast<size_t>(idx) >= m_document->reliefStack().layerCount()) return;

    auto layer = m_document->reliefStack().layerAt(static_cast<size_t>(idx));
    if (!layer) return;

    // Check if layer belongs to opposite side -> auto switch active side
    if (layer->side() != m_document->reliefStack().activeSide()) {
        m_document->reliefStack().setActiveSide(layer->side());
        emit activeSideChanged(layer->side());
    }

    m_document->reliefStack().setActiveLayerIndex(static_cast<size_t>(idx));

    if (column == 1) {
        // Toggle visibility
        m_document->pushReliefUndo(tr("Toggle Relief Layer Visibility: ") + QString::fromStdString(layer->name()));
        layer->setVisible(!layer->isVisible());
        m_document->reliefStack().invalidateComposite();
        m_document->markDirty();

        rebuildTree();
        emit reliefModified();
        emit activeLayerChanged(static_cast<size_t>(idx));
    } else if (column == 2) {
        // Show combine mode popup
        showCombineModeMenu(item, QCursor::pos());
    } else {
        rebuildTree();
        emit activeLayerChanged(static_cast<size_t>(idx));
        emit reliefModified();
    }
}

void ReliefLayersDock::onItemDoubleClicked(QTreeWidgetItem* item, int column) {
    if (!m_document || !item || column != 0) return;
    int idx = findStackIndex(item);
    if (idx >= 0) {
        m_treeWidget->editItem(item, 0);
    }
}

void ReliefLayersDock::onItemChanged(QTreeWidgetItem* item, int column) {
    if (!m_document || m_isUpdatingTree || !item || column != 0) return;

    int idx = findStackIndex(item);
    if (idx < 0 || static_cast<size_t>(idx) >= m_document->reliefStack().layerCount()) return;

    auto layer = m_document->reliefStack().layerAt(static_cast<size_t>(idx));
    if (!layer) return;

    const QString newName = item->text(0).trimmed();
    if (!newName.isEmpty() && newName.toStdString() != layer->name()) {
        m_document->pushReliefUndo(tr("Rename Relief Layer: ") + QString::fromStdString(layer->name()));
        layer->setName(newName.toStdString());
        m_document->markDirty();
        emit reliefModified();
    }
}

void ReliefLayersDock::showCombineModeMenu(QTreeWidgetItem* item, const QPoint& globalPos) {
    if (!m_document || !item) return;
    int idx = findStackIndex(item);
    if (idx < 0 || static_cast<size_t>(idx) >= m_document->reliefStack().layerCount()) return;

    auto layer = m_document->reliefStack().layerAt(static_cast<size_t>(idx));
    if (!layer) return;

    QMenu menu(this);
    auto* actAdd = menu.addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerAdd.svg")), tr("Add (+)"));
    auto* actMergeHigh = menu.addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerMergeHigh.svg")), tr("Merge High (++)"));
    auto* actSubtract = menu.addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerSubtract.svg")), tr("Subtract (-)"));
    auto* actMergeLow = menu.addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerMergeLow.svg")), tr("Merge Low (v)"));
    auto* actMultiply = menu.addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerMultiply.svg")), tr("Multiply (*)"));
    auto* actReplace = menu.addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerReplace.svg")), tr("Replace (R)"));

    actAdd->setCheckable(true);
    actMergeHigh->setCheckable(true);
    actSubtract->setCheckable(true);
    actMergeLow->setCheckable(true);
    actMultiply->setCheckable(true);
    actReplace->setCheckable(true);

    switch (layer->blendMode()) {
        case relief::BlendMode::Add: actAdd->setChecked(true); break;
        case relief::BlendMode::MergeHigh: actMergeHigh->setChecked(true); break;
        case relief::BlendMode::Subtract: actSubtract->setChecked(true); break;
        case relief::BlendMode::MergeLow: actMergeLow->setChecked(true); break;
        case relief::BlendMode::Multiply: actMultiply->setChecked(true); break;
        case relief::BlendMode::Replace: actReplace->setChecked(true); break;
    }

    QAction* chosen = menu.exec(globalPos);
    if (!chosen) return;

    relief::BlendMode newMode = layer->blendMode();
    if (chosen == actAdd) newMode = relief::BlendMode::Add;
    else if (chosen == actMergeHigh) newMode = relief::BlendMode::MergeHigh;
    else if (chosen == actSubtract) newMode = relief::BlendMode::Subtract;
    else if (chosen == actMergeLow) newMode = relief::BlendMode::MergeLow;
    else if (chosen == actMultiply) newMode = relief::BlendMode::Multiply;
    else if (chosen == actReplace) newMode = relief::BlendMode::Replace;

    if (newMode != layer->blendMode()) {
        m_document->pushReliefUndo(tr("Change Relief Blend Mode: ") + QString::fromStdString(layer->name()));
        layer->setBlendMode(newMode);
        m_document->reliefStack().invalidateComposite();
        m_document->markDirty();

        rebuildTree();
        emit reliefModified();
    }
}

void ReliefLayersDock::showContextMenu(const QPoint& pos) {
    if (!m_document) return;

    QTreeWidgetItem* item = m_treeWidget->itemAt(pos);
    if (!item || item == m_frontRootItem || item == m_backRootItem) return;

    int idx = findStackIndex(item);
    if (idx < 0 || static_cast<size_t>(idx) >= m_document->reliefStack().layerCount()) return;

    m_treeWidget->setCurrentItem(item);
    m_document->reliefStack().setActiveLayerIndex(static_cast<size_t>(idx));

    auto layer = m_document->reliefStack().layerAt(static_cast<size_t>(idx));
    if (!layer) return;

    QMenu menu(this);
    auto* actVis = menu.addAction(layer->isVisible() ? tr("Hide Layer") : tr("Show Layer"));
    auto* actInvert = menu.addAction(layer->isInvertZ() ? tr("Normal Z") : tr("Invert Z"));
    menu.addSeparator();

    auto* modeMenu = menu.addMenu(tr("Combine Mode"));
    modeMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerAdd.svg")), tr("Add (+)"), [this, layer] {
        m_document->pushReliefUndo(tr("Change Combine Mode: Add"));
        layer->setBlendMode(relief::BlendMode::Add);
        m_document->reliefStack().invalidateComposite();
        rebuildTree();
        emit reliefModified();
    });
    modeMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerMergeHigh.svg")), tr("Merge High (++)"), [this, layer] {
        m_document->pushReliefUndo(tr("Change Combine Mode: Merge High"));
        layer->setBlendMode(relief::BlendMode::MergeHigh);
        m_document->reliefStack().invalidateComposite();
        rebuildTree();
        emit reliefModified();
    });
    modeMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerSubtract.svg")), tr("Subtract (-)"), [this, layer] {
        m_document->pushReliefUndo(tr("Change Combine Mode: Subtract"));
        layer->setBlendMode(relief::BlendMode::Subtract);
        m_document->reliefStack().invalidateComposite();
        rebuildTree();
        emit reliefModified();
    });
    modeMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerMergeLow.svg")), tr("Merge Low (v)"), [this, layer] {
        m_document->pushReliefUndo(tr("Change Combine Mode: Merge Low"));
        layer->setBlendMode(relief::BlendMode::MergeLow);
        m_document->reliefStack().invalidateComposite();
        rebuildTree();
        emit reliefModified();
    });
    modeMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerMultiply.svg")), tr("Multiply (*)"), [this, layer] {
        m_document->pushReliefUndo(tr("Change Combine Mode: Multiply"));
        layer->setBlendMode(relief::BlendMode::Multiply);
        m_document->reliefStack().invalidateComposite();
        rebuildTree();
        emit reliefModified();
    });
    modeMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerReplace.svg")), tr("Replace (R)"), [this, layer] {
        m_document->pushReliefUndo(tr("Change Combine Mode: Replace"));
        layer->setBlendMode(relief::BlendMode::Replace);
        m_document->reliefStack().invalidateComposite();
        rebuildTree();
        emit reliefModified();
    });

    menu.addSeparator();

    auto* actMoveSide = menu.addAction(
        (layer->side() == relief::ReliefSide::Front) ? tr("Move to Back Relief") : tr("Move to Front Relief")
    );

    menu.addSeparator();
    auto* actRename = menu.addAction(tr("Rename Layer..."));
    auto* actDup = menu.addAction(tr("Duplicate Layer"));
    auto* actDel = menu.addAction(tr("Delete Layer"));

    QAction* chosen = menu.exec(m_treeWidget->viewport()->mapToGlobal(pos));
    if (!chosen) return;

    if (chosen == actVis) {
        m_document->pushReliefUndo(tr("Toggle Relief Visibility"));
        layer->setVisible(!layer->isVisible());
        m_document->reliefStack().invalidateComposite();
        rebuildTree();
        emit reliefModified();
    } else if (chosen == actInvert) {
        if (!invertLayerZ(static_cast<size_t>(idx)) && layer->matrix().isZero()) {
            QMessageBox::information(this, tr("Invert Z"),
                tr("The selected relief layer is flat (all Z = 0.0)."));
        }
    } else if (chosen == actMoveSide) {
        auto targetSide = (layer->side() == relief::ReliefSide::Front) ? relief::ReliefSide::Back : relief::ReliefSide::Front;
        m_document->pushReliefUndo(targetSide == relief::ReliefSide::Front
            ? tr("Move Layer to Front")
            : tr("Move Layer to Back"));
        layer->setSide(targetSide);
        m_document->reliefStack().invalidateComposite();
        rebuildTree();
        emit reliefModified();
    } else if (chosen == actRename) {
        m_treeWidget->editItem(item, 0);
    } else if (chosen == actDup) {
        onDuplicateLayer();
    } else if (chosen == actDel) {
        onDeleteLayer();
    }
}

bool ReliefLayersDock::eventFilter(QObject* watched, QEvent* event) {
    if (m_treeWidget && watched == m_treeWidget->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                const QPoint pos = me->pos();
                QTreeWidgetItem* item = m_treeWidget->itemAt(pos);
                const int col = m_treeWidget->columnAt(pos.x());
                if (item && (col == 1 || col == 2)) {
                    onItemClicked(item, col);
                    return true;
                }
            }
        }
    }
    return QDockWidget::eventFilter(watched, event);
}

void ReliefLayersDock::updateTheme(bool isLight) {
    m_isLight = isLight;
    if (m_container) {
        m_container->setStyleSheet(isLight
            ? QStringLiteral("#ReliefLayersContainer { background-color: #FFFFFF; }")
            : QStringLiteral("#ReliefLayersContainer { background-color: #18181B; }"));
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
    }
    const auto grids = findChildren<ResponsiveToolGrid*>();
    for (auto* g : grids) {
        g->updateTheme(isLight);
    }
    rebuildTree();
}

} // namespace degmill::ui
