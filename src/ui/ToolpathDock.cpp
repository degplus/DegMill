// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ToolpathDock.hpp"
#include "ResponsiveToolGrid.hpp"
#include "ThemeIcon.hpp"
#include "core/AppSettings.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QScrollArea>
#include <QGroupBox>
#include <QHeaderView>
#include <QMenu>
#include <QMessageBox>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QApplication>
#include <QStyle>

namespace degmill::ui {

ToolpathDock::ToolpathDock(QWidget* parent)
    : QDockWidget(tr("Toolpaths"), parent) {
    setAllowedAreas(Qt::AllDockWidgetAreas);
    setMinimumWidth(260);
    setupUi();
}

void ToolpathDock::setupUi() {
    auto* container = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    m_splitter = new QSplitter(Qt::Vertical, container);
    m_splitter->setHandleWidth(4);
    m_splitter->setStyleSheet(QStringLiteral(
        "QSplitter::handle { background-color: #27272A; }"
        "QSplitter::handle:hover { background-color: #52525B; }"
    ));

    // -----------------------------------------------------------------------
    // 1. Upper Pane: Tree Widget & Machining Order Operations
    // -----------------------------------------------------------------------
    auto* upperPane = new QWidget(m_splitter);
    auto* upperLayout = new QVBoxLayout(upperPane);
    upperLayout->setContentsMargins(4, 4, 4, 4);
    upperLayout->setSpacing(4);

    auto* grid = new ResponsiveToolGrid(upperPane, 36, 2, 6);
    m_btnDelete = grid->addButton(QStringLiteral(":/icons/icons/file/edit-delete.svg"),
                                  tr("Delete Selected Toolpath (Del)"),
                                  [this] { onDeleteSelected(); });
    m_btnDelete->setEnabled(false);

    m_btnUp = grid->addButton(QStringLiteral(":/icons/icons/layers/VectorLayerUp.svg"),
                              tr("Move Toolpath Up in Machining Order"),
                              [this] { onMoveUp(); });
    m_btnUp->setEnabled(false);

    m_btnDown = grid->addButton(QStringLiteral(":/icons/icons/layers/VectorLayerDown.svg"),
                                tr("Move Toolpath Down in Machining Order"),
                                [this] { onMoveDown(); });
    m_btnDown->setEnabled(false);

    upperLayout->addWidget(grid);

    // Tree widget
    m_treeWidget = new QTreeWidget(upperPane);
    m_treeWidget->setColumnCount(4);
    m_treeWidget->setHeaderLabels({
        tr("Toolpath"),
        tr("2D"),
        tr("Cut"),
        tr("3D")
    });
    m_treeWidget->setRootIsDecorated(true);
    m_treeWidget->setAlternatingRowColors(false);
    m_treeWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    m_treeWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    m_treeWidget->setSortingEnabled(false);
    m_treeWidget->setExpandsOnDoubleClick(false);
    m_treeWidget->setIconSize(QSize(20, 20));
    m_treeWidget->setStyleSheet(QStringLiteral(
        "QTreeWidget { background-color: #18181B; border: 1px solid #27272A; color: #E4E4E7; }"
        "QTreeWidget::item { height: 24px; }"
        "QTreeWidget::item:hover { background-color: #2A2A2E; color: #ffffff; }"
        "QTreeWidget::item:selected { background-color: #38383E; color: #ffffff; }"
        "QHeaderView::section { background-color: #202023; color: #A1A1AA; border: none; border-right: 1px solid #27272A; border-bottom: 1px solid #27272A; padding: 3px 6px; font-size: 11px; font-weight: 600; }"
        "QHeaderView::section:hover { background-color: #2A2A2E; color: #ffffff; }"
        "QHeaderView::section:pressed { background-color: #38383E; color: #ffffff; }"
    ));

    auto* header = m_treeWidget->header();
    header->setSectionsClickable(true);
    header->setSortIndicatorShown(true);
    header->setSortIndicator(0, m_sortOrder);
    header->setCursor(Qt::PointingHandCursor);
    header->setStretchLastSection(false);
    header->setSectionResizeMode(0, QHeaderView::Stretch);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    header->resizeSection(1, 36);
    header->setSectionResizeMode(2, QHeaderView::Fixed);
    header->resizeSection(2, 36);
    header->setSectionResizeMode(3, QHeaderView::Fixed);
    header->resizeSection(3, 36);

    connect(header, &QHeaderView::sectionClicked, this, [this](int logicalIndex) {
        if (logicalIndex == 0) {
            m_sortOrder = (m_sortOrder == Qt::AscendingOrder) ? Qt::DescendingOrder : Qt::AscendingOrder;
            m_treeWidget->header()->setSortIndicator(0, m_sortOrder);
            m_treeWidget->sortItems(0, m_sortOrder);

            std::vector<cam::Toolpath> sorted;
            sorted.reserve(m_toolpaths.size());
            std::vector<int> ids;
            ids.reserve(m_toolpaths.size());
            for (int i = 0; i < m_treeWidget->topLevelItemCount(); ++i) {
                int id = m_treeWidget->topLevelItem(i)->data(0, Qt::UserRole).toInt();
                for (const auto& tp : m_toolpaths) {
                    if (tp.id == id) {
                        sorted.push_back(tp);
                        ids.push_back(id);
                        break;
                    }
                }
            }
            m_toolpaths = std::move(sorted);
            emit toolpathsReordered(ids);
            emit toolpathsUpdated(m_toolpaths);
        } else if (logicalIndex >= 1 && logicalIndex <= 3) {
            bool anyOn = false;
            for (const auto& tp : m_toolpaths) {
                if (tp.isLegacyReference) continue;
                if (logicalIndex == 1 && !cam::is3DStrategy(tp.strategy) && tp.visible2dCenter) { anyOn = true; break; }
                if (logicalIndex == 2 && !cam::is3DStrategy(tp.strategy) && tp.visible2dFootprint) { anyOn = true; break; }
                if (logicalIndex == 3 && tp.visible3d) { anyOn = true; break; }
            }
            const bool newState = !anyOn;
            for (auto& tp : m_toolpaths) {
                if (tp.isLegacyReference) continue;
                if (logicalIndex == 1) {
                    tp.visible2dCenter = cam::is3DStrategy(tp.strategy) ? false : newState;
                } else if (logicalIndex == 2) {
                    tp.visible2dFootprint = cam::is3DStrategy(tp.strategy) ? false : newState;
                } else if (logicalIndex == 3) {
                    tp.visible3d = newState;
                    tp.visible = newState;
                }
            }
            rebuildTree();
            emit toolpathsUpdated(m_toolpaths);
        }
    });

    m_treeWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_treeWidget->viewport()->installEventFilter(this);
    m_treeWidget->installEventFilter(this);

    upperLayout->addWidget(m_treeWidget);
    m_splitter->addWidget(upperPane);

    // -----------------------------------------------------------------------
    // 2. Lower Pane: Operation Cards Scroll Area
    // -----------------------------------------------------------------------
    auto* lowerScroll = new QScrollArea(m_splitter);
    lowerScroll->setWidgetResizable(true);
    lowerScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lowerScroll->setFrameShape(QFrame::NoFrame);

    auto* lowerContainer = new QWidget(lowerScroll);
    lowerContainer->setObjectName(QStringLiteral("ToolpathLowerContainer"));
    m_lowerContainer = lowerContainer;
    lowerContainer->setStyleSheet(QStringLiteral(
        "QGroupBox {"
        "  font-weight: bold;"
        "  font-size: 12px;"
        "  border: 1px solid #38383c;"
        "  border-radius: 6px;"
        "  margin-top: 6px;"
        "  padding-top: 26px;"
        "  padding-left: 6px;"
        "  padding-right: 6px;"
        "  padding-bottom: 8px;"
        "  background-color: #18181b;"
        "}"
        "QGroupBox::title {"
        "  subcontrol-origin: padding;"
        "  subcontrol-position: top left;"
        "  left: 8px;"
        "  top: 8px;"
        "  background-color: transparent;"
        "  border: none;"
        "  border-left: 3px solid #D97724;"
        "  color: #e4e4e7;"
        "  padding-left: 6px;"
        "}"
    ));

    auto* lowerLayout = new QVBoxLayout(lowerContainer);
    lowerLayout->setContentsMargins(4, 4, 4, 4);
    lowerLayout->setSpacing(6);

    lowerLayout->addWidget(createToolpathOperationsCard());
    lowerLayout->addWidget(create2DToolpathsCard());
    lowerLayout->addWidget(create3DToolpathsCard());
    lowerLayout->addWidget(createSimulationCard());
    lowerLayout->addStretch();

    lowerScroll->setWidget(lowerContainer);
    m_splitter->addWidget(lowerScroll);

    // Initial 50/50 balance
    m_splitter->setSizes({280, 280});
    mainLayout->addWidget(m_splitter);
    setWidget(container);

    // Signal connections
    connect(m_treeWidget, &QTreeWidget::itemClicked, this, &ToolpathDock::onItemClicked);
    connect(m_treeWidget, &QTreeWidget::itemDoubleClicked, this, &ToolpathDock::onItemDoubleClicked);
    connect(m_treeWidget, &QTreeWidget::itemSelectionChanged, this, &ToolpathDock::onItemSelectionChanged);
    connect(m_treeWidget, &QTreeWidget::customContextMenuRequested, this, &ToolpathDock::onCustomContextMenuRequested);
}

QWidget* ToolpathDock::createToolpathOperationsCard() {
    auto* grp = new QGroupBox(tr("Toolpath Operations"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    grid->addButton(QStringLiteral(":/icons/icons/cam/ToolDatabase.svg"),         tr("Tool Database"),                  [this]{ emit toolDatabaseRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/toolpath-recalculate.svg"), tr("Recalculate Toolpath"),           [this]{ emit recalculateToolpathRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/toolpath-summary.svg"),     tr("Toolpath Summary / Report"),      [this]{ emit toolpathSummaryRequested(-1); });
    grid->addButton(QStringLiteral(":/icons/icons/vectors/ToolpathsSave.svg"), tr("Save Toolpaths (G-Code)"),       [this]{ emit saveToolpathsRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/file/doc-save.svg"),         tr("Save Toolpaths as Template..."),  [this]{ emit saveTemplateRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/file/doc-open.svg"),         tr("Load Toolpath Template..."),      [this]{ emit loadTemplateRequested(); });

    layout->addWidget(grid);
    return grp;
}

QWidget* ToolpathDock::create2DToolpathsCard() {
    auto* grp = new QGroupBox(tr("2D Toolpaths"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    grid->addButton(QStringLiteral(":/icons/icons/cam/2dtp_profile.svg"), tr("2D Profile Toolpath"), [this]{ emit createProfileRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/2dtp_pocket.svg"),  tr("2D Pocket Toolpath"),  [this]{ emit createPocketRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/2dtp_drill.svg"),   tr("2D Drilling Toolpath"),[this]{ emit createDrillRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/2dtp_vcarve.svg"),  tr("V-Carve / Engraving"), [this]{ emit createVCarveRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/2dtp_roundover.svg"), tr("2D Edge Roundover / Moulding"), [this]{ emit createRoundoverRequested(); });

    layout->addWidget(grid);
    return grp;
}

QWidget* ToolpathDock::create3DToolpathsCard() {
    auto* grp = new QGroupBox(tr("3D Toolpaths"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    grid->addButton(QStringLiteral(":/icons/icons/cam/3dtp_relief.svg"),   tr("3D Machine Relief"),   [this]{ emit createRaster3DRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/3dtp_roughing.svg"), tr("3D Z-Level Roughing"), [this]{ emit createRoughingRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/3dtp_feature.svg"),  tr("3D Feature Machining"),[this]{ emit createFeatureMachiningRequested(); });

    layout->addWidget(grid);
    return grp;
}

QWidget* ToolpathDock::createSimulationCard() {
    auto* grp = new QGroupBox(tr("Simulation"), this);
    auto* layout = new QVBoxLayout(grp);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(0);

    auto* grid = new ResponsiveToolGrid(grp, 36, 2, 10);
    grid->addButton(QStringLiteral(":/icons/icons/cam/sim-selected.svg"),      tr("Simulate Selected Toolpath"), [this]{ emit simulateSelectedRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/SimulationSelect.svg"),  tr("Simulate Selection"),         [this]{ emit simulateSelectionRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/SimulationFast.svg"),    tr("Simulate Toolpath (Fast)"),   [this]{ emit simulateFastRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/SimulationPlayAll.svg"), tr("Simulate All Toolpaths"),    [this]{ emit simulateAllRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/cam/SimulationReset.svg"),   tr("Reset Stock Simulation"),     [this]{ emit resetSimulationRequested(); });
    grid->addButton(QStringLiteral(":/icons/icons/file/edit-delete.svg"),      tr("Delete Simulation"),           [this]{ emit deleteSimulationRequested(); });

    layout->addWidget(grid);
    return grp;
}

QIcon ToolpathDock::iconForToolType(db::ToolType type) const {
    switch (type) {
        case db::ToolType::EndMill:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_end_mill.svg"), m_isLight);
        case db::ToolType::BallNose:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_ball_nose.svg"), m_isLight);
        case db::ToolType::TaperedBallNose:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_tapered_ball_nose.svg"), m_isLight);
        case db::ToolType::VBit:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_vbit.svg"), m_isLight);
        case db::ToolType::Engraving:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_engraving.svg"), m_isLight);
        case db::ToolType::BullNose:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_bull_nose.svg"), m_isLight);
        case db::ToolType::Drill:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_drill.svg"), m_isLight);
        case db::ToolType::Roundover:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_roundover.svg"), m_isLight);
        case db::ToolType::FormTool:
            return ThemeIcon::get(QStringLiteral(":/icons/icons/cam/tool_form.svg"), m_isLight);
    }
    return QIcon();
}

void ToolpathDock::setToolpaths(const std::vector<cam::Toolpath>& toolpaths, int selectId) {
    m_toolpaths = toolpaths;
    for (auto& tp : m_toolpaths) {
        if (cam::is3DStrategy(tp.strategy)) {
            tp.visible2dCenter = false;
            tp.visible2dFootprint = false;
        }
    }
    rebuildTree(selectId);
}

static QTreeWidgetItem* getTopLevelToolpathItem(QTreeWidgetItem* item) {
    if (!item) return nullptr;
    return item->parent() ? item->parent() : item;
}

void ToolpathDock::rebuildTree(int selectId) {
    m_treeWidget->blockSignals(true);
    m_treeWidget->clear();

    const int idToFind = (selectId > 0) ? selectId : m_selectedId;
    QTreeWidgetItem* targetToSelect = nullptr;

    for (const auto& tp : m_toolpaths) {
        auto* item = new QTreeWidgetItem(m_treeWidget);
        item->setData(0, Qt::UserRole, tp.id);

        // Column 0: Toolpath Name
        QString displayName = QString::fromStdString(tp.name);
        if (tp.isLegacyReference) {
            displayName += tr(" [Legacy .art]");
            item->setForeground(0, QBrush(m_isLight ? QColor(0x92, 0x40, 0x0E) : QColor(0xFB, 0xBF, 0x24)));
            item->setToolTip(0, tr("%1\nRead-only reference from legacy .art project. Double-click to inspect parameters and linked vectors.").arg(displayName));
        } else if (!tp.isCalculated) {
            displayName += tr(" [Pending]");
            item->setForeground(0, QBrush(QColor(255, 179, 0))); // Amber yellow for pending
            item->setToolTip(0, tr("%1\nThis toolpath has not been calculated yet.").arg(displayName));
        } else if (tp.isOutdated) {
            displayName += tr(" [Outdated]");
            item->setForeground(0, QBrush(m_isLight ? QColor(194, 65, 12) : QColor(245, 158, 11)));
            item->setToolTip(0, tr("%1\nSource vectors or 3D relief changed since last calculation. Recalculate before export.").arg(displayName));
        } else {
            item->setToolTip(0, displayName);
        }
        item->setText(0, displayName);
        QIcon tpIcon;
        if (tp.strategy == cam::ToolpathStrategy::Pocket2D) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/cam/2dtp_pocket.svg"), m_isLight);
        } else if (tp.strategy == cam::ToolpathStrategy::Profile2D) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/cam/2dtp_profile.svg"), m_isLight);
        } else if (tp.strategy == cam::ToolpathStrategy::VCarve) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/cam/2dtp_vcarve.svg"), m_isLight);
        } else if (tp.strategy == cam::ToolpathStrategy::Drilling) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/cam/2dtp_drill.svg"), m_isLight);
        } else if (tp.strategy == cam::ToolpathStrategy::Roundover2D) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/cam/2dtp_roundover.svg"), m_isLight);
        } else if (tp.strategy == cam::ToolpathStrategy::Halftone) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/bitmap/bitmap-halftone.svg"), m_isLight);
        } else if (tp.strategy == cam::ToolpathStrategy::Relief3D) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/cam/3dtp_relief.svg"), m_isLight);
        } else if (tp.strategy == cam::ToolpathStrategy::ZLevelRoughing) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/cam/3dtp_roughing.svg"), m_isLight);
        } else if (tp.strategy == cam::ToolpathStrategy::FeatureMachining) {
            tpIcon = ThemeIcon::get(QStringLiteral(":/icons/icons/cam/3dtp_feature.svg"), m_isLight);
        } else {
            tpIcon = iconForToolType(tp.tool.type);
        }
        item->setIcon(0, tpIcon);

        const bool isLegacyRef = tp.isLegacyReference;
        const bool is3DOnly = cam::is3DStrategy(tp.strategy);

        if (isLegacyRef) {
            const QBrush mutedBrush(m_isLight ? QColor(0x94, 0xA3, 0xB8) : QColor(90, 90, 95));
            const QString legacyVisTip = tr("Read-only legacy reference (not plotted in 2D/3D)");
            for (int c = 1; c <= 3; ++c) {
                item->setIcon(c, QIcon());
                item->setText(c, QStringLiteral("—"));
                item->setTextAlignment(c, Qt::AlignCenter);
                item->setForeground(c, mutedBrush);
                item->setToolTip(c, legacyVisTip);
            }
        } else {
            // Column 1: 2D Nominal Centerline (always off/locked for 3D toolpaths)
            const bool show2dCenter = !is3DOnly && tp.visible2dCenter;
            item->setIcon(1, ThemeIcon::get(show2dCenter ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
                                                         : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
            item->setText(1, QString());
            item->setTextAlignment(1, Qt::AlignCenter);
            item->setToolTip(1, is3DOnly
                ? tr("2D preview disabled for 3D toolpaths")
                : tr("Toggle 2D Nominal Centerline (Right-Click for Solo/Invert)"));

            // Column 2: 2D Tool Width Sweep (Cut) (always off/locked for 3D toolpaths)
            const bool show2dFootprint = !is3DOnly && tp.visible2dFootprint;
            item->setIcon(2, QIcon());
            item->setText(2, show2dFootprint ? QStringLiteral("⬤") : QStringLiteral("—"));
            item->setTextAlignment(2, Qt::AlignCenter);
            item->setForeground(2, show2dFootprint ? (m_isLight ? QBrush(QColor(0x18, 0x18, 0x1B)) : QBrush(QColor(228, 228, 231)))
                                                   : (m_isLight ? QBrush(QColor(0x94, 0xA3, 0xB8)) : QBrush(QColor(90, 90, 95))));
            item->setToolTip(2, is3DOnly
                ? tr("2D preview disabled for 3D toolpaths")
                : tr("Toggle 2D Tool Width Sweep (Right-Click for Solo/Invert)"));

            // Column 3: 3D Relief View
            item->setIcon(3, ThemeIcon::get(tp.visible3d ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
                                                         : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
            item->setText(3, QString());
            item->setTextAlignment(3, Qt::AlignCenter);
            item->setToolTip(3, tr("Toggle 3D View Toolpath (Right-Click for Solo/Invert)"));
        }

        // Child Node: Tool info indented under the toolpath
        auto* childTool = new QTreeWidgetItem(item);
        childTool->setData(0, Qt::UserRole, tp.id);
        childTool->setIcon(0, iconForToolType(tp.tool.type));
        const auto& prefs = core::AppSettings::instance();
        const core::Unit u = prefs.data().displayUnit;
        const int lenDec = core::AppSettings::decimalsForUnit(u);
        const int rateDec = (u == core::Unit::Inches) ? 2 : 0;
        QString toolStr = QString::fromStdString(tp.tool.name);
        if (toolStr.isEmpty()) {
            toolStr = QStringLiteral("D %1%2")
                .arg(core::AppSettings::mmToUnit(tp.tool.diameter, u), 0, 'f', lenDec)
                .arg(core::AppSettings::suffixForUnit(u));
        }
        if (tp.tool.spindleSpeed > 0 || tp.tool.feedRate > 0) {
            toolStr += QStringLiteral(" (%1 RPM, F%2%3)")
                .arg(static_cast<int>(tp.tool.spindleSpeed))
                .arg(core::AppSettings::mmToUnit(tp.tool.feedRate, u), 0, 'f', rateDec)
                .arg(core::AppSettings::rateSuffixForUnit(u));
        }
        childTool->setText(0, toolStr);
        childTool->setToolTip(0, toolStr);
        childTool->setForeground(0, m_isLight ? QBrush(QColor(0x71, 0x71, 0x7A)) : QBrush(QColor(175, 175, 175)));
        QFont font = childTool->font(0);
        font.setPointSize(font.pointSize() > 1 ? font.pointSize() - 1 : font.pointSize());
        childTool->setFont(0, font);

        item->setExpanded(false);

        if (tp.id == idToFind) {
            targetToSelect = item;
        }
    }

    if (targetToSelect) {
        m_treeWidget->setCurrentItem(targetToSelect);
    } else if (m_treeWidget->topLevelItemCount() > 0) {
        m_treeWidget->setCurrentItem(m_treeWidget->topLevelItem(m_treeWidget->topLevelItemCount() - 1));
    }

    m_treeWidget->blockSignals(false);
    auto* header = m_treeWidget->header();
    header->setSectionsClickable(true);
    header->setSortIndicatorShown(true);
    header->setSortIndicator(0, m_sortOrder);

    onItemSelectionChanged();
}

int ToolpathDock::selectedToolpathId() const {
    auto* item = getTopLevelToolpathItem(m_treeWidget->currentItem());
    if (item) {
        int id = item->data(0, Qt::UserRole).toInt();
        if (id > 0) return id;
    }
    if (m_selectedId > 0) {
        for (const auto& tp : m_toolpaths) {
            if (tp.id == m_selectedId) return m_selectedId;
        }
    }
    return 0;
}

void ToolpathDock::setSelectedToolpathId(int id) {
    m_selectedId = id;
    for (int i = 0; i < m_treeWidget->topLevelItemCount(); ++i) {
        auto* item = m_treeWidget->topLevelItem(i);
        if (item->data(0, Qt::UserRole).toInt() == id) {
            m_treeWidget->setCurrentItem(item);
            return;
        }
    }
}

void ToolpathDock::onItemClicked(QTreeWidgetItem* item, int column) {
    if (!item) return;
    auto* topItem = getTopLevelToolpathItem(item);
    if (!topItem) return;
    int id = topItem->data(0, Qt::UserRole).toInt();

    if (column >= 1 && column <= 3) {
        for (auto& tp : m_toolpaths) {
            if (tp.id == id) {
                if (tp.isLegacyReference) {
                    break;
                }
                if ((column == 1 || column == 2) && cam::is3DStrategy(tp.strategy)) {
                    break;
                }
                if (column == 1) {
                    tp.visible2dCenter = !tp.visible2dCenter;
                    topItem->setText(1, QString());
                    topItem->setIcon(1, ThemeIcon::get(tp.visible2dCenter ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
                                                                          : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
                } else if (column == 2) {
                    tp.visible2dFootprint = !tp.visible2dFootprint;
                    topItem->setIcon(2, QIcon());
                    topItem->setText(2, tp.visible2dFootprint ? QStringLiteral("⬤") : QStringLiteral("—"));
                    topItem->setForeground(2, tp.visible2dFootprint ? (m_isLight ? QBrush(QColor(0x18, 0x18, 0x1B)) : QBrush(QColor(228, 228, 231)))
                                                                 : (m_isLight ? QBrush(QColor(0x94, 0xA3, 0xB8)) : QBrush(QColor(90, 90, 95))));
                } else if (column == 3) {
                    tp.visible3d = !tp.visible3d;
                    tp.visible = tp.visible3d;
                    topItem->setText(3, QString());
                    topItem->setIcon(3, ThemeIcon::get(tp.visible3d ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
                                                                   : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
                    emit toolpathVisibilityChanged(id, tp.visible3d);
                }
                emit toolpathsUpdated(m_toolpaths);
                break;
            }
        }
    }
}

void ToolpathDock::onItemDoubleClicked(QTreeWidgetItem* item, int /*column*/) {
    if (!item) return;
    auto* topItem = getTopLevelToolpathItem(item);
    if (!topItem) return;
    int id = topItem->data(0, Qt::UserRole).toInt();
    if (id > 0) {
        emit toolpathDoubleClicked(id);
    }
}

void ToolpathDock::onItemSelectionChanged() {
    auto* item = m_treeWidget->currentItem();
    if (!item) {
        m_selectedId = 0;
        m_btnDelete->setEnabled(false);
        m_btnUp->setEnabled(false);
        m_btnDown->setEnabled(false);
        return;
    }

    auto* topItem = getTopLevelToolpathItem(item);
    int id = topItem->data(0, Qt::UserRole).toInt();
    m_selectedId = id;
    m_btnDelete->setEnabled(true);

    int idx = m_treeWidget->indexOfTopLevelItem(topItem);
    m_btnUp->setEnabled(idx > 0);
    m_btnDown->setEnabled(idx >= 0 && idx < m_treeWidget->topLevelItemCount() - 1);

    emit toolpathSelectionChanged(id);
}

void ToolpathDock::onCustomContextMenuRequested(const QPoint& pos) {
    auto* item = m_treeWidget->itemAt(pos);
    if (!item) return;
    const int col = m_treeWidget->columnAt(pos.x());
    if (col >= 1) return;

    auto* topItem = getTopLevelToolpathItem(item);
    int id = topItem->data(0, Qt::UserRole).toInt();
    auto optTp = [&]() -> std::optional<cam::Toolpath> {
        for (const auto& t : m_toolpaths) {
            if (t.id == id) return t;
        }
        return std::nullopt;
    }();

    if (!optTp) return;

    if (optTp->isLegacyReference) {
        QMenu menu(this);
        auto* actInspect = menu.addAction(tr("View Parameters && Vectors..."));
        auto* actSelVecs = menu.addAction(tr("Select Linked Vectors"));
        actSelVecs->setEnabled(!optTp->sourceVectorRefs.empty());
        menu.addSeparator();
        auto* actRename = menu.addAction(tr("Rename..."));
        auto* actDelete = menu.addAction(tr("Delete Toolpath"));

        QAction* selected = menu.exec(m_treeWidget->viewport()->mapToGlobal(pos));
        if (selected == actInspect) {
            emit toolpathDoubleClicked(id);
        } else if (selected == actSelVecs) {
            emit selectLegacyVectorsRequested(id);
        } else if (selected == actRename) {
            onRenameSelected();
        } else if (selected == actDelete) {
            onDeleteSelected();
        }
        return;
    }

    QMenu menu(this);
    auto* actEdit = menu.addAction(tr("Edit Toolpath..."));
    auto* actRecalculate = menu.addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/cam/toolpath-recalculate.svg"), m_isLight),
                                          tr("Recalculate Toolpath"));
    menu.addSeparator();
    auto* actSimAnimated = menu.addAction(QIcon(QStringLiteral(":/icons/icons/SimulationPlay.svg")), tr("Simulate Toolpath (Animated)..."));
    auto* actSimFast = menu.addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/cam/cam-simulate.svg"), m_isLight), tr("Simulate Toolpath (Fast)"));
    menu.addSeparator();
    auto* actVis = menu.addAction(optTp->visible ? tr("Hide Toolpath") : tr("Show Toolpath"));
    menu.addSeparator();
    auto* actRename = menu.addAction(tr("Rename..."));
    auto* actUp = menu.addAction(tr("Move Up"));
    auto* actDown = menu.addAction(tr("Move Down"));
    menu.addSeparator();
    auto* actSave = menu.addAction(tr("Save Toolpath (G-Code)..."));
    auto* actSummary = menu.addAction(tr("Toolpath Summary..."));
    menu.addSeparator();
    auto* actDelete = menu.addAction(tr("Delete Toolpath"));

    int idx = m_treeWidget->indexOfTopLevelItem(topItem);
    actUp->setEnabled(idx > 0);
    actDown->setEnabled(idx < m_treeWidget->topLevelItemCount() - 1);

    QAction* selected = menu.exec(m_treeWidget->viewport()->mapToGlobal(pos));
    if (selected == actEdit) {
        emit toolpathDoubleClicked(id);
    } else if (selected == actRecalculate) {
        setSelectedToolpathId(id);
        emit recalculateToolpathRequested();
    } else if (selected == actSimAnimated) {
        emit simulateToolpathRequested(id, true);
    } else if (selected == actSimFast) {
        emit simulateToolpathRequested(id, false);
    } else if (selected == actVis) {
        onItemClicked(topItem, 0);
    } else if (selected == actRename) {
        onRenameSelected();
    } else if (selected == actUp) {
        onMoveUp();
    } else if (selected == actDown) {
        onMoveDown();
    } else if (selected == actSave) {
        emit saveToolpathsRequested();
    } else if (selected == actSummary) {
        emit toolpathSummaryRequested(id);
    } else if (selected == actDelete) {
        onDeleteSelected();
    }
}

void ToolpathDock::onMoveUp() {
    auto* topItem = getTopLevelToolpathItem(m_treeWidget->currentItem());
    if (!topItem) return;
    int idx = m_treeWidget->indexOfTopLevelItem(topItem);
    if (idx <= 0) return;

    std::swap(m_toolpaths[idx], m_toolpaths[idx - 1]);
    rebuildTree();

    std::vector<int> ids;
    ids.reserve(m_toolpaths.size());
    for (const auto& t : m_toolpaths) ids.push_back(t.id);
    emit toolpathsReordered(ids);
}

void ToolpathDock::onMoveDown() {
    auto* topItem = getTopLevelToolpathItem(m_treeWidget->currentItem());
    if (!topItem) return;
    int idx = m_treeWidget->indexOfTopLevelItem(topItem);
    if (idx < 0 || idx >= static_cast<int>(m_toolpaths.size()) - 1) return;

    std::swap(m_toolpaths[idx], m_toolpaths[idx + 1]);
    rebuildTree();

    std::vector<int> ids;
    ids.reserve(m_toolpaths.size());
    for (const auto& t : m_toolpaths) ids.push_back(t.id);
    emit toolpathsReordered(ids);
}

void ToolpathDock::onDeleteSelected() {
    auto* topItem = getTopLevelToolpathItem(m_treeWidget->currentItem());
    if (!topItem) return;
    int id = topItem->data(0, Qt::UserRole).toInt();

    QString name;
    for (const auto& tp : m_toolpaths) {
        if (tp.id == id) {
            name = QString::fromStdString(tp.name);
            break;
        }
    }

    auto reply = QMessageBox::question(
        this,
        tr("Confirm Toolpath Deletion"),
        tr("Are you sure you want to delete toolpath '%1'?").arg(name),
        QMessageBox::Yes | QMessageBox::No
    );

    if (reply == QMessageBox::Yes) {
        emit toolpathDeleted(id);
    }
}

void ToolpathDock::onRenameSelected() {
    auto* topItem = getTopLevelToolpathItem(m_treeWidget->currentItem());
    if (!topItem) return;
    int id = topItem->data(0, Qt::UserRole).toInt();

    QString currentName;
    for (const auto& tp : m_toolpaths) {
        if (tp.id == id) {
            currentName = QString::fromStdString(tp.name);
            break;
        }
    }

    bool ok = false;
    QString newName = QInputDialog::getText(
        this,
        tr("Rename Toolpath"),
        tr("Enter new name for toolpath:"),
        QLineEdit::Normal,
        currentName,
        &ok
    );

    if (ok && !newName.trimmed().isEmpty()) {
        for (auto& tp : m_toolpaths) {
            if (tp.id == id) {
                tp.name = newName.trimmed().toStdString();
                break;
            }
        }
        rebuildTree();
    }
}

void ToolpathDock::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Delete) {
        onDeleteSelected();
        event->accept();
        return;
    }
    QDockWidget::keyPressEvent(event);
}

bool ToolpathDock::eventFilter(QObject* watched, QEvent* event) {
    if (m_treeWidget && (watched == m_treeWidget || watched == m_treeWidget->viewport())) {
        if (event->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if (ke->key() == Qt::Key_Delete || ke->key() == Qt::Key_Backspace) {
                onDeleteSelected();
                return true;
            }
        }
        if (watched == m_treeWidget->viewport()) {
            if (event->type() == QEvent::MouseButtonPress) {
                auto* me = static_cast<QMouseEvent*>(event);
                if (me->button() == Qt::RightButton) {
                    const QPoint pos = me->pos();
                    QTreeWidgetItem* item = m_treeWidget->itemAt(pos);
                    const int col = m_treeWidget->columnAt(pos.x());
                    if (item && col >= 1 && col <= 3) {
                        auto* topItem = getTopLevelToolpathItem(item);
                        int id = topItem->data(0, Qt::UserRole).toInt();
                        onLampRightClicked(id, col);
                        return true;
                    }
                }
            } else if (event->type() == QEvent::ContextMenu) {
                auto* ce = static_cast<QContextMenuEvent*>(event);
                const int col = m_treeWidget->columnAt(ce->pos().x());
                if (col >= 1 && col <= 3) {
                    return true; // suppress context menu on lamp right-click
                }
            }
        }
    }
    return QDockWidget::eventFilter(watched, event);
}

void ToolpathDock::onLampRightClicked(int id, int col) {
    size_t targetIdx = m_toolpaths.size();
    for (size_t i = 0; i < m_toolpaths.size(); ++i) {
        if (m_toolpaths[i].id == id) {
            targetIdx = i;
            break;
        }
    }
    if (targetIdx >= m_toolpaths.size()) return;
    if (m_toolpaths[targetIdx].isLegacyReference) return;

    if ((col == 1 || col == 2) && cam::is3DStrategy(m_toolpaths[targetIdx].strategy)) {
        return;
    }

    auto toggleSolo2D = [&](bool cam::Toolpath::*member) {
        bool isOnly = m_toolpaths[targetIdx].*member;
        if (isOnly) {
            for (size_t i = 0; i < m_toolpaths.size(); ++i) {
                if (i != targetIdx && !cam::is3DStrategy(m_toolpaths[i].strategy) && (m_toolpaths[i].*member)) {
                    isOnly = false;
                    break;
                }
            }
        }
        if (isOnly) {
            m_toolpaths[targetIdx].*member = false;
            for (size_t i = 0; i < m_toolpaths.size(); ++i) {
                if (i != targetIdx && !cam::is3DStrategy(m_toolpaths[i].strategy)) {
                    m_toolpaths[i].*member = true;
                }
            }
        } else {
            for (size_t i = 0; i < m_toolpaths.size(); ++i) {
                m_toolpaths[i].*member = (i == targetIdx && !cam::is3DStrategy(m_toolpaths[i].strategy));
            }
        }
    };

    if (col == 1) { // 2D Nominal Centerline
        toggleSolo2D(&cam::Toolpath::visible2dCenter);
    } else if (col == 2) { // 2D Tool Width Footprint
        toggleSolo2D(&cam::Toolpath::visible2dFootprint);
    } else if (col == 3) { // 3D View
        bool isOnly = m_toolpaths[targetIdx].visible3d;
        if (isOnly) {
            for (size_t i = 0; i < m_toolpaths.size(); ++i) {
                if (i != targetIdx && m_toolpaths[i].visible3d) {
                    isOnly = false;
                    break;
                }
            }
        }
        if (isOnly) {
            m_toolpaths[targetIdx].visible3d = false;
            m_toolpaths[targetIdx].visible = false;
            for (size_t i = 0; i < m_toolpaths.size(); ++i) {
                if (i != targetIdx) {
                    m_toolpaths[i].visible3d = true;
                    m_toolpaths[i].visible = true;
                }
            }
        } else {
            for (size_t i = 0; i < m_toolpaths.size(); ++i) {
                m_toolpaths[i].visible3d = (i == targetIdx);
                m_toolpaths[i].visible = (i == targetIdx);
            }
        }
        emit toolpathVisibilityChanged(id, m_toolpaths[targetIdx].visible3d);
    }

    rebuildTree();
    emit toolpathsUpdated(m_toolpaths);
}

void ToolpathDock::updateTheme(bool isLight) {
    m_isLight = isLight;
    if (isLight) {
        if (m_treeWidget) {
            m_treeWidget->setStyleSheet(QStringLiteral(
                "QTreeWidget { background-color: #FAFAFA; border: 1px solid #CBD5E1; color: #18181B; }"
                "QTreeWidget::item { height: 26px; color: #18181B; }"
                "QTreeWidget::item:hover { background-color: #EEEEEE; color: #18181B; }"
                "QTreeWidget::item:selected { background-color: #EEEEEE; color: #18181B; }"
                "QHeaderView::section { background-color: #F4F4F6; color: #71717A; border: none; border-right: 1px solid #CBD5E1; border-bottom: 1px solid #CBD5E1; padding: 3px 6px; font-size: 11px; font-weight: 600; }"
                "QHeaderView::section:hover { background-color: #E2E8F0; color: #18181B; }"
                "QHeaderView::section:pressed { background-color: #CBD5E1; color: #18181B; }"
            ));
            auto* header = m_treeWidget->header();
            header->setSectionsClickable(true);
            header->setSortIndicatorShown(true);
            header->setSortIndicator(0, m_sortOrder);
            header->setCursor(Qt::PointingHandCursor);
        }
        if (m_splitter) {
            m_splitter->setStyleSheet(QStringLiteral(
                "QSplitter::handle { background-color: #CBD5E1; }"
                "QSplitter::handle:hover { background-color: #D97724; }"
            ));
        }
        if (m_lowerContainer) {
            m_lowerContainer->setStyleSheet(QStringLiteral(
                "#ToolpathLowerContainer { background-color: #FFFFFF; }"
                "QGroupBox {"
                "  font-weight: bold;"
                "  font-size: 12px;"
                "  border: 1px solid #CBD5E1;"
                "  border-radius: 6px;"
                "  margin-top: 6px;"
                "  padding-top: 26px;"
                "  padding-left: 6px;"
                "  padding-right: 6px;"
                "  padding-bottom: 8px;"
                "  background-color: #FAFAFA;"
                "}"
                "QGroupBox::title {"
                "  subcontrol-origin: padding;"
                "  subcontrol-position: top left;"
                "  left: 8px;"
                "  top: 8px;"
                "  background-color: transparent;"
                "  border: none;"
                "  border-left: 3px solid #D97724;"
                "  color: #18181B;"
                "  padding-left: 6px;"
                "}"
            ));
        }
    } else {
        if (m_treeWidget) {
            m_treeWidget->setStyleSheet(QStringLiteral(
                "QTreeWidget { background-color: #18181B; border: 1px solid #27272A; color: #E4E4E7; }"
                "QTreeWidget::item { height: 24px; color: #E4E4E7; }"
                "QTreeWidget::item:hover { background-color: #2A2A2E; color: #ffffff; }"
                "QTreeWidget::item:selected { background-color: #38383E; color: #ffffff; }"
                "QHeaderView::section { background-color: #202023; color: #A1A1AA; border: none; border-right: 1px solid #27272A; border-bottom: 1px solid #27272A; padding: 3px 6px; font-size: 11px; font-weight: 600; }"
                "QHeaderView::section:hover { background-color: #2A2A2E; color: #ffffff; }"
                "QHeaderView::section:pressed { background-color: #38383E; color: #ffffff; }"
            ));
            auto* header = m_treeWidget->header();
            header->setSectionsClickable(true);
            header->setSortIndicatorShown(true);
            header->setSortIndicator(0, m_sortOrder);
            header->setCursor(Qt::PointingHandCursor);
        }
        if (m_splitter) {
            m_splitter->setStyleSheet(QStringLiteral(
                "QSplitter::handle { background-color: #27272A; }"
                "QSplitter::handle:hover { background-color: #52525B; }"
            ));
        }
        if (m_lowerContainer) {
            m_lowerContainer->setStyleSheet(QStringLiteral(
                "#ToolpathLowerContainer { background-color: #18181B; }"
                "QGroupBox {"
                "  font-weight: bold;"
                "  font-size: 12px;"
                "  border: 1px solid #38383c;"
                "  border-radius: 6px;"
                "  margin-top: 6px;"
                "  padding-top: 26px;"
                "  padding-left: 6px;"
                "  padding-right: 6px;"
                "  padding-bottom: 8px;"
                "  background-color: #18181b;"
                "}"
                "QGroupBox::title {"
                "  subcontrol-origin: padding;"
                "  subcontrol-position: top left;"
                "  left: 8px;"
                "  top: 8px;"
                "  background-color: transparent;"
                "  border: none;"
                "  border-left: 3px solid #D97724;"
                "  color: #e4e4e7;"
                "  padding-left: 6px;"
                "}"
            ));
        }
    }

    const auto grids = findChildren<ResponsiveToolGrid*>();
    for (auto* g : grids) {
        g->updateTheme(isLight);
    }
    rebuildTree();
}

} // namespace degmill::ui
