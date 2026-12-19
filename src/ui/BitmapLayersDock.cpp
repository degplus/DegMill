// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "BitmapLayersDock.hpp"
#include "core/AppSettings.hpp"
#include "ResponsiveToolGrid.hpp"
#include "ThemeIcon.hpp"
#include "UnitSpinHelper.hpp"
#include "Viewport2D.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QButtonGroup>
#include <QSettings>
#include <QSignalBlocker>
#include <QScrollArea>
#include <cmath>
#include <algorithm>

namespace degmill::ui {

BitmapLayersDock::BitmapLayersDock(QWidget* parent)
    : QDockWidget(tr("Bitmap Layers"), parent)
    , m_displayUnit(core::AppSettings::instance().data().displayUnit) {
    setAllowedAreas(Qt::AllDockWidgetAreas);
    setMinimumWidth(160);
    {
        QSettings settings = core::AppSettings::createSettings();
        const QString refMode = settings.value(QStringLiteral("ui/bitmapPositionReference"), QStringLiteral("center")).toString();
        m_useCenterRef = (refMode != QStringLiteral("corner"));
    }
    setupUi();
    updateDisplayUnits();
    connect(&core::AppSettings::instance(), &core::AppSettings::settingsChanged,
            this, &BitmapLayersDock::updateDisplayUnits);
    updateTheme(false);
    updateDependentControlsEnabled();
}

QFrame* BitmapLayersDock::createCard(const QString& title, QWidget* parent) {
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("BitmapDockCard"));
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    auto* lblTitle = new QLabel(title, card);
    lblTitle->setObjectName(QStringLiteral("BitmapCardTitle"));
    layout->addWidget(lblTitle);
    return card;
}

void BitmapLayersDock::setupUi() {
    auto* container = new QWidget(this);
    container->setObjectName(QStringLiteral("BitmapLayersContainer"));
    m_container = container;

    auto* outerLayout = new QVBoxLayout(container);
    outerLayout->setContentsMargins(4, 4, 4, 4);
    outerLayout->setSpacing(4);

    // 1. Top ResponsiveToolGrid (layer stack actions only)
    m_toolGrid = new ResponsiveToolGrid(container, 36, 2, 6);
    m_toolGrid->addButton(
        QStringLiteral(":/icons/icons/bitmap/bitmap-import.svg"),
        tr("Import Bitmap Image..."),
        [this] { emit importBitmapRequested(); });
    m_toolGrid->addButton(
        QStringLiteral(":/icons/icons/bitmap/bitmap-paste.svg"),
        tr("Paste Bitmap from Clipboard"),
        [this] { emit pasteBitmapRequested(); });
    m_btnDuplicate = m_toolGrid->addButton(
        QStringLiteral(":/icons/icons/layers/BitmapLayerDuplicate.svg"),
        tr("Duplicate active bitmap layer"),
        [this] { onDuplicateLayer(); });
    m_btnDelete = m_toolGrid->addButton(
        QStringLiteral(":/icons/icons/file/edit-delete.svg"),
        tr("Delete active bitmap layer"),
        [this] { onDeleteLayer(true); });
    m_btnMoveUp = m_toolGrid->addButton(
        QStringLiteral(":/icons/icons/layers/VectorLayerUp.svg"),
        tr("Move active bitmap layer up"),
        [this] { onMoveLayerUp(); });
    m_btnMoveDown = m_toolGrid->addButton(
        QStringLiteral(":/icons/icons/layers/VectorLayerDown.svg"),
        tr("Move active bitmap layer down"),
        [this] { onMoveLayerDown(); });

    outerLayout->addWidget(m_toolGrid);

    // 2. Layers Tree
    m_treeWidget = new QTreeWidget(container);
    m_treeWidget->setHeaderLabels({
        tr("Vis"),
        tr("Lock"),
        tr("Layer Name"),
        tr("Size")
    });
    auto* header = m_treeWidget->header();
    header->setStretchLastSection(false);
    header->setSectionResizeMode(0, QHeaderView::Fixed);
    header->resizeSection(0, 34);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    header->resizeSection(1, 36);
    header->setSectionResizeMode(2, QHeaderView::Stretch);
    header->setSectionResizeMode(3, QHeaderView::Fixed);
    header->resizeSection(3, 62);
    header->setSectionsClickable(true);
    header->setSortIndicatorShown(false);
    header->setCursor(Qt::PointingHandCursor);

    m_treeWidget->setRootIsDecorated(false);
    m_treeWidget->setIconSize(QSize(20, 20));
    m_treeWidget->setMinimumHeight(96);
    m_treeWidget->setMaximumHeight(165);
    m_treeWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    m_treeWidget->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);

    connect(header, &QHeaderView::sectionClicked, this, [this](int logicalIndex) {
        if (logicalIndex == 0 && !m_layers.empty()) {
            bool anyVisible = false;
            for (const auto& l : m_layers) {
                if (l.visible) {
                    anyVisible = true;
                    break;
                }
            }
            const bool target = !anyVisible;
            emit aboutToModifyLayers(tr("Toggle All Bitmap Visibility"));
            for (auto& l : m_layers) {
                l.visible = target;
            }
            rebuildTree();
            emit layersModified(m_layers, m_activeLayerIndex);
        } else if (logicalIndex == 1 && !m_layers.empty()) {
            bool anyUnlocked = false;
            for (const auto& l : m_layers) {
                if (!l.locked) {
                    anyUnlocked = true;
                    break;
                }
            }
            if (anyUnlocked) {
                for (auto& l : m_layers) {
                    l.locked = true;
                }
            } else if (m_activeLayerIndex < m_layers.size()) {
                m_layers[m_activeLayerIndex].locked = false;
            }
            rebuildTree();
            updateDependentControlsEnabled();
            emit layersModified(m_layers, m_activeLayerIndex);
        }
    });

    connect(m_treeWidget, &QTreeWidget::itemClicked, this, &BitmapLayersDock::onItemClicked);
    connect(m_treeWidget, &QTreeWidget::itemDoubleClicked, this, &BitmapLayersDock::onItemDoubleClicked);
    connect(m_treeWidget, &QTreeWidget::itemChanged, this, &BitmapLayersDock::onItemChanged);
    connect(m_treeWidget, &QTreeWidget::customContextMenuRequested, this, &BitmapLayersDock::showContextMenu);
    m_treeWidget->viewport()->installEventFilter(this);

    outerLayout->addWidget(m_treeWidget);

    // Scrollable lower cards so dock works cleanly on smaller screens
    auto* scroll = new QScrollArea(container);
    scroll->setObjectName(QStringLiteral("BitmapCardsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* cardsHost = new QWidget(scroll);
    cardsHost->setObjectName(QStringLiteral("BitmapCardsHost"));
    auto* cardsLayout = new QVBoxLayout(cardsHost);
    cardsLayout->setContentsMargins(0, 2, 0, 2);
    cardsLayout->setSpacing(6);

    // 3. Card: DISPLAY & ADJUSTMENT
    {
        auto* card = createCard(tr("DISPLAY & ADJUSTMENT"), cardsHost);
        auto* cardLay = static_cast<QVBoxLayout*>(card->layout());

        auto addSliderRow = [&](const QString& label, QSlider*& slider, QLabel*& valLbl) {
            auto* row = new QHBoxLayout();
            row->setSpacing(6);
            auto* lbl = new QLabel(label, card);
            lbl->setFixedWidth(54);
            slider = new QSlider(Qt::Horizontal, card);
            slider->setRange(0, 100);
            slider->setValue(100);
            valLbl = new QLabel(QStringLiteral("100%"), card);
            valLbl->setFixedWidth(36);
            valLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            row->addWidget(lbl);
            row->addWidget(slider, 1);
            row->addWidget(valLbl);
            cardLay->addLayout(row);
        };

        addSliderRow(tr("Contrast"), m_sliderContrast, m_lblContrastVal);
        addSliderRow(tr("Opacity"), m_sliderOpacity, m_lblOpacityVal);

        auto connectDisplaySlider = [&](QSlider* slider, QLabel* lbl, bool isContrast) {
            connect(slider, &QSlider::sliderPressed, this, [this] {
                if (!m_sliderUndoActive && m_activeLayerIndex < m_layers.size()) {
                    m_sliderUndoActive = true;
                    emit aboutToModifyLayers(tr("Adjust Bitmap Display"));
                }
            });
            connect(slider, &QSlider::valueChanged, this, [this, lbl, isContrast](int val) {
                lbl->setText(QStringLiteral("%1%").arg(val));
                if (m_isUpdatingUi || m_activeLayerIndex >= m_layers.size()) return;
                if (!m_sliderUndoActive) {
                    emit aboutToModifyLayers(tr("Adjust Bitmap Display"));
                }
                if (isContrast) {
                    m_layers[m_activeLayerIndex].contrast = static_cast<double>(val) / 100.0;
                } else {
                    m_layers[m_activeLayerIndex].opacity = static_cast<double>(val) / 100.0;
                }
                emit layersModified(m_layers, m_activeLayerIndex);
            });
            connect(slider, &QSlider::sliderReleased, this, [this] {
                m_sliderUndoActive = false;
            });
        };

        connectDisplaySlider(m_sliderContrast, m_lblContrastVal, true);
        connectDisplaySlider(m_sliderOpacity, m_lblOpacityVal, false);
        cardsLayout->addWidget(card);
    }

    // 4. Card: POSITION & SIZE
    {
        auto* card = createCard(tr("POSITION & SIZE"), cardsHost);
        auto* cardLay = static_cast<QVBoxLayout*>(card->layout());

        auto* refRow = new QHBoxLayout();
        refRow->setSpacing(4);
        refRow->addWidget(new QLabel(tr("X, Y Ref"), card));
        refRow->addStretch(1);
        m_btnRefCenter = new QToolButton(card);
        m_btnRefCenter->setText(tr("Center"));
        m_btnRefCenter->setCheckable(true);
        m_btnRefCenter->setChecked(m_useCenterRef);
        m_btnRefCenter->setToolTip(tr("Display and edit X, Y using the bitmap center"));

        m_btnRefCorner = new QToolButton(card);
        m_btnRefCorner->setText(tr("Corner"));
        m_btnRefCorner->setCheckable(true);
        m_btnRefCorner->setChecked(!m_useCenterRef);
        m_btnRefCorner->setToolTip(tr("Display and edit X, Y using the bottom-left corner"));

        auto* refGroup = new QButtonGroup(card);
        refGroup->setExclusive(true);
        refGroup->addButton(m_btnRefCenter);
        refGroup->addButton(m_btnRefCorner);
        refRow->addWidget(m_btnRefCenter);
        refRow->addWidget(m_btnRefCorner);
        cardLay->addLayout(refRow);

        auto makeSpin = [&](double minV, double maxV, double step, int decimals) {
            auto* sp = new QDoubleSpinBox(card);
            sp->setRange(minV, maxV);
            sp->setSingleStep(step);
            sp->setDecimals(decimals);
            sp->setKeyboardTracking(false);
            sp->setMinimumWidth(68);
            return sp;
        };

        auto* grid = new QGridLayout();
        grid->setHorizontalSpacing(6);
        grid->setVerticalSpacing(5);

        m_spinX = makeSpin(-10000.0, 10000.0, 1.0, 3);
        m_spinY = makeSpin(-10000.0, 10000.0, 1.0, 3);
        m_spinW = makeSpin(0.1, 10000.0, 1.0, 3);
        m_spinH = makeSpin(0.1, 10000.0, 1.0, 3);
        UnitSpinHelper::configure(m_spinX, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, m_displayUnit);
        UnitSpinHelper::configure(m_spinY, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, m_displayUnit);
        UnitSpinHelper::configure(m_spinW, SpinUnitKind::CoarseLength, 0.1, 10000.0, 1.0, m_displayUnit);
        UnitSpinHelper::configure(m_spinH, SpinUnitKind::CoarseLength, 0.1, 10000.0, 1.0, m_displayUnit);

        grid->addWidget(new QLabel(tr("X"), card), 0, 0);
        grid->addWidget(m_spinX, 0, 1);
        grid->addWidget(new QLabel(tr("Y"), card), 0, 2);
        grid->addWidget(m_spinY, 0, 3);
        grid->addWidget(new QLabel(tr("W"), card), 1, 0);
        grid->addWidget(m_spinW, 1, 1);
        grid->addWidget(new QLabel(tr("H"), card), 1, 2);

        auto* hRow = new QHBoxLayout();
        hRow->setContentsMargins(0, 0, 0, 0);
        hRow->setSpacing(4);
        hRow->addWidget(m_spinH, 1);
        m_btnLockAspect = new QToolButton(card);
        m_btnLockAspect->setCheckable(true);
        m_btnLockAspect->setChecked(true);
        m_btnLockAspect->setFixedSize(24, 24);
        m_btnLockAspect->setToolTip(tr("Lock aspect ratio when resizing width or height"));
        hRow->addWidget(m_btnLockAspect);
        grid->addLayout(hRow, 1, 3);
        grid->setColumnStretch(1, 1);
        grid->setColumnStretch(3, 1);
        cardLay->addLayout(grid);

        // Rotation rows: Rot (using configurable Step) + -90 / +90 quick buttons + Step / Reset Pivot
        auto* rotRow = new QHBoxLayout();
        rotRow->setSpacing(5);
        rotRow->addWidget(new QLabel(tr("Rot"), card));
        m_spinRot = makeSpin(-360.0, 360.0, 0.1, 2);
        m_spinRot->setSuffix(QStringLiteral("°"));
        m_spinRot->setToolTip(tr("Rotate active bitmap around its chosen pivot point"));
        rotRow->addWidget(m_spinRot, 1);
        m_btnRotCcw = new QToolButton(card);
        m_btnRotCcw->setFixedSize(26, 24);
        m_btnRotCcw->setToolTip(tr("Rotate active bitmap 90° Counter-Clockwise around pivot"));
        m_btnRotCw = new QToolButton(card);
        m_btnRotCw->setFixedSize(26, 24);
        m_btnRotCw->setToolTip(tr("Rotate active bitmap 90° Clockwise around pivot"));
        rotRow->addWidget(m_btnRotCcw);
        rotRow->addWidget(m_btnRotCw);
        cardLay->addLayout(rotRow);

        auto* stepRow = new QHBoxLayout();
        stepRow->setSpacing(5);
        stepRow->addWidget(new QLabel(tr("Step"), card));
        m_spinRotStep = makeSpin(0.01, 90.0, 0.1, 2);
        m_spinRotStep->setValue(0.10);
        m_spinRotStep->setSuffix(QStringLiteral("°"));
        m_spinRotStep->setToolTip(tr("Angle increment used by the Rot ▲/▼ arrows"));
        stepRow->addWidget(m_spinRotStep, 1);
        m_btnResetPivot = new QPushButton(tr("Reset Pivot"), card);
        m_btnResetPivot->setToolTip(tr("Return rotation pivot to the center of the active bitmap"));
        stepRow->addWidget(m_btnResetPivot);
        cardLay->addLayout(stepRow);

        m_lblSourceInfo = new QLabel(tr("No active bitmap layer selected"), card);
        m_lblSourceInfo->setObjectName(QStringLiteral("BitmapSourceInfo"));
        m_lblSourceInfo->setWordWrap(true);
        cardLay->addWidget(m_lblSourceInfo);

        auto* posBtnRow = new QHBoxLayout();
        posBtnRow->setSpacing(4);
        m_btnOriginalDpi = new QPushButton(tr("1:1 DPI"), card);
        m_btnOriginalDpi->setToolTip(tr("Restore physical 1:1 size from detected DPI"));
        m_btnSetDpi = new QPushButton(tr("Set DPI..."), card);
        m_btnSetDpi->setToolTip(tr("Recalculate physical size from custom DPI (e.g. 300 DPI)"));
        m_btnFitModel = new QPushButton(tr("Fit Model"), card);
        m_btnFitModel->setToolTip(tr("Fit active bitmap proportionally inside model bounds"));
        posBtnRow->addWidget(m_btnOriginalDpi);
        posBtnRow->addWidget(m_btnSetDpi);
        posBtnRow->addWidget(m_btnFitModel);
        cardLay->addLayout(posBtnRow);

        auto commitGeometrySpin = [this](auto mutator) {
            if (m_isUpdatingUi || m_activeLayerIndex >= m_layers.size()) return;
            emit aboutToModifyLayers(tr("Transform Bitmap Layer"));
            mutator(m_layers[m_activeLayerIndex]);
            rebuildTree();
            syncControlsFromActiveLayer();
            emit layersModified(m_layers, m_activeLayerIndex);
        };

        connect(m_btnRefCenter, &QToolButton::toggled, this, [this](bool checked) {
            if (checked) {
                setCenterReference(true);
            }
        });
        connect(m_btnRefCorner, &QToolButton::toggled, this, [this](bool checked) {
            if (checked) {
                setCenterReference(false);
            }
        });

        connect(m_spinX, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, commitGeometrySpin](double v) {
            const double valMm = core::AppSettings::unitToMm(v, m_displayUnit);
            commitGeometrySpin([this, valMm](core::BitmapLayer& l) {
                l.originX = m_useCenterRef ? (valMm - l.widthMm * 0.5) : valMm;
            });
        });
        connect(m_spinY, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, commitGeometrySpin](double v) {
            const double valMm = core::AppSettings::unitToMm(v, m_displayUnit);
            commitGeometrySpin([this, valMm](core::BitmapLayer& l) {
                l.originY = m_useCenterRef ? (valMm - l.heightMm * 0.5) : valMm;
            });
        });
        connect(m_spinW, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, commitGeometrySpin](double v) {
            const double valMm = core::AppSettings::unitToMm(v, m_displayUnit);
            commitGeometrySpin([this, valMm](core::BitmapLayer& l) {
                const auto oldCenter = l.centerPoint();
                const double oldW = std::max(1e-6, l.widthMm);
                l.widthMm = std::max(0.1, valMm);
                if (m_btnLockAspect && m_btnLockAspect->isChecked()) {
                    const double ratio = (l.image.height() > 0 && l.image.width() > 0)
                        ? static_cast<double>(l.image.height()) / static_cast<double>(l.image.width())
                        : (l.heightMm / oldW);
                    l.heightMm = std::max(0.1, l.widthMm * ratio);
                }
                if (m_useCenterRef) {
                    l.originX = oldCenter.x - l.widthMm * 0.5;
                    l.originY = oldCenter.y - l.heightMm * 0.5;
                }
            });
        });
        connect(m_spinH, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this, commitGeometrySpin](double v) {
            const double valMm = core::AppSettings::unitToMm(v, m_displayUnit);
            commitGeometrySpin([this, valMm](core::BitmapLayer& l) {
                const auto oldCenter = l.centerPoint();
                const double oldH = std::max(1e-6, l.heightMm);
                l.heightMm = std::max(0.1, valMm);
                if (m_btnLockAspect && m_btnLockAspect->isChecked()) {
                    const double ratio = (l.image.height() > 0 && l.image.width() > 0)
                        ? static_cast<double>(l.image.width()) / static_cast<double>(l.image.height())
                        : (l.widthMm / oldH);
                    l.widthMm = std::max(0.1, l.heightMm * ratio);
                }
                if (m_useCenterRef) {
                    l.originX = oldCenter.x - l.widthMm * 0.5;
                    l.originY = oldCenter.y - l.heightMm * 0.5;
                }
            });
        });
        connect(m_btnLockAspect, &QToolButton::toggled, this, [this](bool checked) {
            if (m_isUpdatingUi || m_activeLayerIndex >= m_layers.size()) return;
            m_layers[m_activeLayerIndex].keepAspectRatio = checked;
            updateThemeIcons();
            emit layersModified(m_layers, m_activeLayerIndex);
        });
        connect(m_spinRot, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [commitGeometrySpin](double v) {
            commitGeometrySpin([v](core::BitmapLayer& l) {
                const double deltaDeg = v - l.rotationDeg;
                l.rotateAround(deltaDeg, l.pivotPoint());
            });
        });
        connect(m_spinRotStep, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double step) {
            if (m_spinRot) {
                m_spinRot->setSingleStep(std::max(0.01, step));
            }
        });
        connect(m_btnRotCcw, &QToolButton::clicked, this, [this] { onRotateStep(90.0); });
        connect(m_btnRotCw, &QToolButton::clicked, this, [this] { onRotateStep(-90.0); });
        connect(m_btnResetPivot, &QPushButton::clicked, this, &BitmapLayersDock::onResetPivot);
        connect(m_btnOriginalDpi, &QPushButton::clicked, this, &BitmapLayersDock::onApplyOriginalDpi);
        connect(m_btnSetDpi, &QPushButton::clicked, this, &BitmapLayersDock::onSetCustomDpi);
        connect(m_btnFitModel, &QPushButton::clicked, this, [this] { emit fitToModelRequested(); });

        cardsLayout->addWidget(card);
    }

    // 5. Card: BITMAP WORKFLOW
    {
        auto* card = createCard(tr("BITMAP WORKFLOW"), cardsHost);
        auto* cardLay = static_cast<QVBoxLayout*>(card->layout());
        auto* row = new QHBoxLayout();
        row->setSpacing(6);

        m_btnVectorize = new QPushButton(tr("Vectorize..."), card);
        m_btnVectorize->setToolTip(tr("Convert active bitmap into CAD vectors (Stage 2)"));
        m_btnToRelief = new QPushButton(tr("To Relief..."), card);
        m_btnToRelief->setToolTip(tr("Convert active bitmap heightmap into 3D relief (Stage 3)"));

        row->addWidget(m_btnVectorize, 1);
        row->addWidget(m_btnToRelief, 1);
        cardLay->addLayout(row);

        m_btnHalftone = new QPushButton(tr("Halftone..."), card);
        m_btnHalftone->setToolTip(tr("Convert bitmap into CNC Halftone dots or linear V-Bit grooves (Stage 3.5)"));
        cardLay->addWidget(m_btnHalftone);

        connect(m_btnVectorize, &QPushButton::clicked, this, &BitmapLayersDock::vectorizeRequested);
        connect(m_btnToRelief, &QPushButton::clicked, this, &BitmapLayersDock::bitmapToReliefRequested);
        connect(m_btnHalftone, &QPushButton::clicked, this, &BitmapLayersDock::halftoneRequested);
        cardsLayout->addWidget(card);
    }

    cardsLayout->addStretch(1);
    scroll->setWidget(cardsHost);
    outerLayout->addWidget(scroll, 1);
    setWidget(container);
}

void BitmapLayersDock::setLayers(const std::vector<core::BitmapLayer>& layers, size_t activeIndex) {
    m_layers = layers;
    if (m_layers.empty()) {
        m_activeLayerIndex = 0;
    } else {
        m_activeLayerIndex = std::min(activeIndex, m_layers.size() - 1);
    }
    rebuildTree();
    syncControlsFromActiveLayer();
    updateDependentControlsEnabled();
}

void BitmapLayersDock::syncActiveLayerGeometry(const core::BitmapLayer& layer) {
    if (m_activeLayerIndex < m_layers.size()) {
        m_layers[m_activeLayerIndex] = layer;
    }
    syncControlsFromActiveLayer();
    updateDependentControlsEnabled();
    if (m_treeWidget && m_activeLayerIndex < static_cast<size_t>(m_treeWidget->topLevelItemCount())) {
        if (auto* item = m_treeWidget->topLevelItem(static_cast<int>(m_activeLayerIndex))) {
            const int treeDec = (m_displayUnit == core::Unit::Inches) ? 2 : 0;
            item->setText(3, QStringLiteral("%1×%2")
                .arg(core::AppSettings::mmToUnit(layer.widthMm, m_displayUnit), 0, 'f', treeDec)
                .arg(core::AppSettings::mmToUnit(layer.heightMm, m_displayUnit), 0, 'f', treeDec));
        }
    }
}

void BitmapLayersDock::updateDisplayUnits() {
    const core::Unit nextUnit = core::AppSettings::instance().data().displayUnit;
    m_displayUnit = nextUnit;
    UnitSpinHelper::configure(m_spinX, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, nextUnit);
    UnitSpinHelper::configure(m_spinY, SpinUnitKind::CoarseLength, -10000.0, 10000.0, 1.0, nextUnit);
    UnitSpinHelper::configure(m_spinW, SpinUnitKind::CoarseLength, 0.1, 10000.0, 1.0, nextUnit);
    UnitSpinHelper::configure(m_spinH, SpinUnitKind::CoarseLength, 0.1, 10000.0, 1.0, nextUnit);
    rebuildTree();
    syncControlsFromActiveLayer();
}

void BitmapLayersDock::rebuildTree() {
    if (!m_treeWidget) return;
    QSignalBlocker blocker(m_treeWidget);
    m_treeWidget->clear();

    for (size_t i = 0; i < m_layers.size(); ++i) {
        const auto& layer = m_layers[i];
        auto* item = new QTreeWidgetItem(m_treeWidget);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
        item->setIcon(0, ThemeIcon::get(layer.visible
            ? QStringLiteral(":/icons/icons/layers/VectorLayerVisible.svg")
            : QStringLiteral(":/icons/icons/layers/VectorLayerInvisible.svg"), m_isLight));
        item->setText(0, QString());

        item->setIcon(1, ThemeIcon::get(layer.locked
            ? QStringLiteral(":/icons/icons/layers/VectorLayerLock.svg")
            : QStringLiteral(":/icons/icons/layers/VectorLayerUnlock.svg"), m_isLight));
        item->setText(1, QString());
        item->setToolTip(1, layer.locked
            ? tr("Locked in background — click padlock to unlock for Realign")
            : tr("Unlocked for Realign — click padlock to lock in background"));

        const QString layerName = QString::fromStdString(layer.name);
        item->setText(2, layerName);
        item->setToolTip(2, layerName);
        const int treeDec = (m_displayUnit == core::Unit::Inches) ? 2 : 0;
        item->setText(3, QStringLiteral("%1×%2")
            .arg(core::AppSettings::mmToUnit(layer.widthMm, m_displayUnit), 0, 'f', treeDec)
            .arg(core::AppSettings::mmToUnit(layer.heightMm, m_displayUnit), 0, 'f', treeDec));
        item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);

        if (i == m_activeLayerIndex) {
            item->setSelected(true);
            item->setBackground(2, m_isLight ? QBrush(QColor(0xEE, 0xEE, 0xEE)) : QBrush(QColor(56, 56, 62)));
            item->setForeground(2, m_isLight ? QBrush(QColor(0x18, 0x18, 0x1B)) : QBrush(QColor(255, 255, 255)));
        } else if (m_isLight) {
            item->setForeground(2, QBrush(QColor(0x18, 0x18, 0x1B)));
        }
    }
}

void BitmapLayersDock::setCenterReference(bool center) {
    m_useCenterRef = center;
    {
        QSettings settings = core::AppSettings::createSettings();
        settings.setValue(QStringLiteral("ui/bitmapPositionReference"),
                          center ? QStringLiteral("center") : QStringLiteral("corner"));
    }
    if (m_btnRefCenter && m_btnRefCorner) {
        QSignalBlocker b1(m_btnRefCenter);
        QSignalBlocker b2(m_btnRefCorner);
        m_btnRefCenter->setChecked(center);
        m_btnRefCorner->setChecked(!center);
    }
    syncControlsFromActiveLayer();
}

void BitmapLayersDock::syncControlsFromActiveLayer() {
    m_isUpdatingUi = true;
    if (m_spinX) {
        m_spinX->setToolTip(m_useCenterRef
            ? tr("Bitmap center X coordinate relative to model origin")
            : tr("Bitmap bottom-left corner X coordinate relative to model origin"));
    }
    if (m_spinY) {
        m_spinY->setToolTip(m_useCenterRef
            ? tr("Bitmap center Y coordinate relative to model origin")
            : tr("Bitmap bottom-left corner Y coordinate relative to model origin"));
    }
    if (m_activeLayerIndex < m_layers.size()) {
        const auto& l = m_layers[m_activeLayerIndex];
        const int contrastPct = std::clamp(static_cast<int>(std::lround(l.contrast * 100.0)), 0, 100);
        const int opacityPct  = std::clamp(static_cast<int>(std::lround(l.opacity * 100.0)), 0, 100);

        m_sliderContrast->setValue(contrastPct);
        m_lblContrastVal->setText(QStringLiteral("%1%").arg(contrastPct));
        m_sliderOpacity->setValue(opacityPct);
        m_lblOpacityVal->setText(QStringLiteral("%1%").arg(opacityPct));

        const core::Point2D refPt = m_useCenterRef ? l.centerPoint() : core::Point2D(l.originX, l.originY);
        UnitSpinHelper::writeMm(m_spinX, refPt.x, m_displayUnit, true);
        UnitSpinHelper::writeMm(m_spinY, refPt.y, m_displayUnit, true);
        UnitSpinHelper::writeMm(m_spinW, std::max(0.1, l.widthMm), m_displayUnit, true);
        UnitSpinHelper::writeMm(m_spinH, std::max(0.1, l.heightMm), m_displayUnit, true);
        m_spinRot->setValue(l.rotationDeg);
        m_btnLockAspect->setChecked(l.keepAspectRatio);

        if (!l.image.isNull()) {
            const QString dpiInfo = l.hasNativeDpi
                ? QStringLiteral("%1 × %2 DPI").arg(l.sourceDpiX, 0, 'f', 0).arg(l.sourceDpiY, 0, 'f', 0)
                : tr("%1 DPI (custom/default)").arg(l.sourceDpiX, 0, 'f', 0);
            m_lblSourceInfo->setText(
                tr("Source: %1 × %2 px · %3")
                    .arg(l.image.width())
                    .arg(l.image.height())
                    .arg(dpiInfo));
        } else {
            m_lblSourceInfo->setText(tr("Empty bitmap image"));
        }
    } else {
        m_sliderContrast->setValue(100);
        m_lblContrastVal->setText(QStringLiteral("100%"));
        m_sliderOpacity->setValue(100);
        m_lblOpacityVal->setText(QStringLiteral("100%"));
        UnitSpinHelper::writeMm(m_spinX, 0.0, m_displayUnit, true);
        UnitSpinHelper::writeMm(m_spinY, 0.0, m_displayUnit, true);
        UnitSpinHelper::writeMm(m_spinW, 100.0, m_displayUnit, true);
        UnitSpinHelper::writeMm(m_spinH, 100.0, m_displayUnit, true);
        m_spinRot->setValue(0.0);
        m_lblSourceInfo->setText(tr("No active bitmap layer selected"));
    }
    m_isUpdatingUi = false;
}

void BitmapLayersDock::updateDependentControlsEnabled() {
    const bool hasLayer = (m_activeLayerIndex < m_layers.size());
    const bool canMoveUp = hasLayer && m_activeLayerIndex > 0;
    const bool canMoveDown = hasLayer && (m_activeLayerIndex + 1 < m_layers.size());
    const bool hasCustomPivot = hasLayer && m_layers[m_activeLayerIndex].hasCustomPivot();

    if (m_btnDuplicate) m_btnDuplicate->setEnabled(hasLayer);
    if (m_btnDelete) m_btnDelete->setEnabled(hasLayer);
    if (m_btnMoveUp) m_btnMoveUp->setEnabled(canMoveUp);
    if (m_btnMoveDown) m_btnMoveDown->setEnabled(canMoveDown);

    for (QWidget* w : {
            static_cast<QWidget*>(m_sliderContrast),
            static_cast<QWidget*>(m_sliderOpacity),
            static_cast<QWidget*>(m_spinX),
            static_cast<QWidget*>(m_spinY),
            static_cast<QWidget*>(m_spinW),
            static_cast<QWidget*>(m_spinH),
            static_cast<QWidget*>(m_btnLockAspect),
            static_cast<QWidget*>(m_spinRot),
            static_cast<QWidget*>(m_spinRotStep),
            static_cast<QWidget*>(m_btnRotCcw),
            static_cast<QWidget*>(m_btnRotCw),
            static_cast<QWidget*>(m_btnOriginalDpi),
            static_cast<QWidget*>(m_btnSetDpi),
            static_cast<QWidget*>(m_btnFitModel),
            static_cast<QWidget*>(m_btnVectorize),
            static_cast<QWidget*>(m_btnToRelief),
            static_cast<QWidget*>(m_btnHalftone)
        }) {
        if (w) w->setEnabled(hasLayer);
    }
    if (m_btnResetPivot) {
        m_btnResetPivot->setEnabled(hasCustomPivot);
    }
}

void BitmapLayersDock::onDuplicateLayer() {
    if (m_activeLayerIndex >= m_layers.size()) return;
    emit aboutToModifyLayers(tr("Duplicate Bitmap Layer"));
    core::BitmapLayer copy = m_layers[m_activeLayerIndex];
    copy.id = 0;
    copy.locked = true;
    copy.name += " (Copy)";
    int maxId = 0;
    for (const auto& l : m_layers) {
        if (l.id > maxId) maxId = l.id;
    }
    copy.id = maxId + 1;
    m_layers.insert(m_layers.begin() + static_cast<ptrdiff_t>(m_activeLayerIndex + 1), std::move(copy));
    m_activeLayerIndex++;
    rebuildTree();
    syncControlsFromActiveLayer();
    updateDependentControlsEnabled();
    emit layersModified(m_layers, m_activeLayerIndex);
    emit activeLayerChanged(m_activeLayerIndex);
}

void BitmapLayersDock::onDeleteLayer(bool requireConfirmation) {
    if (m_activeLayerIndex >= m_layers.size()) return;
    if (requireConfirmation) {
        const QString name = QString::fromStdString(m_layers[m_activeLayerIndex].name);
        const auto reply = QMessageBox::question(
            this,
            tr("Delete Bitmap Layer"),
            tr("Are you sure you want to delete bitmap layer '%1'?").arg(name),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (reply != QMessageBox::Yes) return;
    }
    emit aboutToModifyLayers(tr("Delete Bitmap Layer"));
    m_layers.erase(m_layers.begin() + static_cast<ptrdiff_t>(m_activeLayerIndex));
    if (m_layers.empty()) {
        m_activeLayerIndex = 0;
    } else if (m_activeLayerIndex >= m_layers.size()) {
        m_activeLayerIndex = m_layers.size() - 1;
    }
    rebuildTree();
    syncControlsFromActiveLayer();
    updateDependentControlsEnabled();
    emit layersModified(m_layers, m_activeLayerIndex);
    emit activeLayerChanged(m_activeLayerIndex);
}

void BitmapLayersDock::onMoveLayerUp() {
    if (m_activeLayerIndex == 0 || m_activeLayerIndex >= m_layers.size()) return;
    emit aboutToModifyLayers(tr("Move Bitmap Layer Up"));
    std::swap(m_layers[m_activeLayerIndex], m_layers[m_activeLayerIndex - 1]);
    m_activeLayerIndex--;
    rebuildTree();
    updateDependentControlsEnabled();
    emit layersModified(m_layers, m_activeLayerIndex);
    emit activeLayerChanged(m_activeLayerIndex);
}

void BitmapLayersDock::onMoveLayerDown() {
    if (m_activeLayerIndex + 1 >= m_layers.size()) return;
    emit aboutToModifyLayers(tr("Move Bitmap Layer Down"));
    std::swap(m_layers[m_activeLayerIndex], m_layers[m_activeLayerIndex + 1]);
    m_activeLayerIndex++;
    rebuildTree();
    updateDependentControlsEnabled();
    emit layersModified(m_layers, m_activeLayerIndex);
    emit activeLayerChanged(m_activeLayerIndex);
}

void BitmapLayersDock::onApplyOriginalDpi() {
    if (m_activeLayerIndex >= m_layers.size()) return;
    auto& layer = m_layers[m_activeLayerIndex];
    if (layer.image.isNull()) return;
    emit aboutToModifyLayers(tr("Apply 1:1 DPI Size"));
    const double dpmX = layer.image.dotsPerMeterX();
    const double dpmY = layer.image.dotsPerMeterY();
    double dpiX = layer.sourceDpiX;
    double dpiY = layer.sourceDpiY;
    if (dpmX > 0 && dpmY > 0) {
        dpiX = dpmX * 0.0254;
        dpiY = dpmY * 0.0254;
        layer.hasNativeDpi = true;
    }
    layer.applyDpiScale(dpiX, dpiY);
    rebuildTree();
    syncControlsFromActiveLayer();
    emit layersModified(m_layers, m_activeLayerIndex);
}

void BitmapLayersDock::onSetCustomDpi() {
    if (m_activeLayerIndex >= m_layers.size()) return;
    auto& layer = m_layers[m_activeLayerIndex];
    if (layer.image.isNull()) return;
    bool ok = false;
    const int currentDpi = std::clamp(static_cast<int>(std::round(layer.sourceDpiX)), 10, 4800);
    const int dpi = QInputDialog::getInt(
        this,
        tr("Set Bitmap Physical DPI"),
        tr("Scanner / Source DPI (e.g. 300 for 1:1 A4 scan):"),
        currentDpi, 10, 4800, 10, &ok);
    if (!ok || dpi <= 0) return;

    emit aboutToModifyLayers(tr("Set Bitmap DPI"));
    layer.applyDpiScale(static_cast<double>(dpi), static_cast<double>(dpi));
    rebuildTree();
    syncControlsFromActiveLayer();
    emit layersModified(m_layers, m_activeLayerIndex);
}

void BitmapLayersDock::onRotateStep(double deltaDeg) {
    if (m_activeLayerIndex >= m_layers.size()) return;
    emit aboutToModifyLayers(tr("Rotate Bitmap Layer"));
    auto& l = m_layers[m_activeLayerIndex];
    l.rotateAround(deltaDeg, l.pivotPoint());
    rebuildTree();
    syncControlsFromActiveLayer();
    updateDependentControlsEnabled();
    emit layersModified(m_layers, m_activeLayerIndex);
}

void BitmapLayersDock::onResetPivot() {
    if (m_activeLayerIndex >= m_layers.size()) return;
    auto& l = m_layers[m_activeLayerIndex];
    if (!l.hasCustomPivot()) return;
    emit aboutToModifyLayers(tr("Reset Bitmap Pivot"));
    l.resetPivot();
    syncControlsFromActiveLayer();
    updateDependentControlsEnabled();
    emit layersModified(m_layers, m_activeLayerIndex);
}

void BitmapLayersDock::onItemClicked(QTreeWidgetItem* item, int column) {
    const int row = m_treeWidget->indexOfTopLevelItem(item);
    if (row < 0 || static_cast<size_t>(row) >= m_layers.size()) return;

    const bool changed = (m_activeLayerIndex != static_cast<size_t>(row));
    m_activeLayerIndex = static_cast<size_t>(row);

    if (column == 0) {
        emit aboutToModifyLayers(tr("Toggle Bitmap Visibility"));
        m_layers[m_activeLayerIndex].visible = !m_layers[m_activeLayerIndex].visible;
        rebuildTree();
        syncControlsFromActiveLayer();
        updateDependentControlsEnabled();
        emit layersModified(m_layers, m_activeLayerIndex);
        if (changed) emit activeLayerChanged(m_activeLayerIndex);
    } else if (column == 1) {
        m_layers[m_activeLayerIndex].locked = !m_layers[m_activeLayerIndex].locked;
        if (m_layers[m_activeLayerIndex].locked) {
            // If another layer remains unlocked, shift active handle focus to it
            for (size_t i = 0; i < m_layers.size(); ++i) {
                if (!m_layers[i].locked) {
                    m_activeLayerIndex = i;
                    break;
                }
            }
        }
        rebuildTree();
        syncControlsFromActiveLayer();
        updateDependentControlsEnabled();
        emit layersModified(m_layers, m_activeLayerIndex);
        emit activeLayerChanged(m_activeLayerIndex);
    } else if (changed) {
        rebuildTree();
        syncControlsFromActiveLayer();
        updateDependentControlsEnabled();
        emit activeLayerChanged(m_activeLayerIndex);
    }
}

void BitmapLayersDock::onItemDoubleClicked(QTreeWidgetItem* item, int column) {
    if (!item || column != 2) return;
    m_treeWidget->editItem(item, 2);
}

void BitmapLayersDock::onItemChanged(QTreeWidgetItem* item, int column) {
    if (!item || column != 2) return;
    const int row = m_treeWidget->indexOfTopLevelItem(item);
    if (row < 0 || static_cast<size_t>(row) >= m_layers.size()) return;

    const QString trimmed = item->text(2).trimmed();
    if (trimmed.isEmpty()) {
        rebuildTree();
        return;
    }
    if (trimmed.toStdString() != m_layers[static_cast<size_t>(row)].name) {
        emit aboutToModifyLayers(tr("Rename Bitmap Layer"));
        m_layers[static_cast<size_t>(row)].name = trimmed.toStdString();
        emit layersModified(m_layers, m_activeLayerIndex);
    }
}

void BitmapLayersDock::showContextMenu(const QPoint& pos) {
    QTreeWidgetItem* item = m_treeWidget->itemAt(pos);
    if (!item) return;
    const int row = m_treeWidget->indexOfTopLevelItem(item);
    if (row < 0 || static_cast<size_t>(row) >= m_layers.size()) return;

    if (m_activeLayerIndex != static_cast<size_t>(row)) {
        m_activeLayerIndex = static_cast<size_t>(row);
        rebuildTree();
        syncControlsFromActiveLayer();
        updateDependentControlsEnabled();
        emit activeLayerChanged(m_activeLayerIndex);
    }

    const bool currentlyLocked = m_layers[m_activeLayerIndex].locked;
    QMenu menu(this);
    menu.setStyleSheet(Viewport2D::contextMenuStyleSheet(m_isLight));
    QAction* actLock   = menu.addAction(currentlyLocked
        ? tr("Unlock for Realign")
        : tr("Lock Layer"));
    QAction* actResetPivot = menu.addAction(tr("Reset Pivot to Center"));
    actResetPivot->setEnabled(m_layers[m_activeLayerIndex].hasCustomPivot());
    menu.addSeparator();
    QAction* actRename = menu.addAction(tr("Rename Layer"));
    QAction* actDup    = menu.addAction(tr("Duplicate Layer"));
    menu.addSeparator();
    QAction* actDpi    = menu.addAction(tr("Reset 1:1 DPI Size"));
    QAction* actFit    = menu.addAction(tr("Fit to Model"));
    QAction* actCenter = menu.addAction(tr("Center in Model (F9)"));
    menu.addSeparator();
    QAction* actDel    = menu.addAction(tr("Delete Layer"));

    QAction* chosen = menu.exec(m_treeWidget->viewport()->mapToGlobal(pos));
    if (!chosen) return;

    if (chosen == actLock) {
        onItemClicked(item, 1);
    } else if (chosen == actResetPivot) {
        onResetPivot();
    } else if (chosen == actRename) {
        m_treeWidget->editItem(item, 2);
    } else if (chosen == actDup) {
        onDuplicateLayer();
    } else if (chosen == actDpi) {
        onApplyOriginalDpi();
    } else if (chosen == actFit) {
        emit fitToModelRequested();
    } else if (chosen == actCenter) {
        emit centerInModelRequested();
    } else if (chosen == actDel) {
        onDeleteLayer(true);
    }
}

bool BitmapLayersDock::eventFilter(QObject* watched, QEvent* event) {
    if (m_treeWidget && watched == m_treeWidget->viewport()) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton) {
                const QPoint pos = me->pos();
                QTreeWidgetItem* item = m_treeWidget->itemAt(pos);
                const int col = m_treeWidget->columnAt(pos.x());
                if (item && (col == 0 || col == 1)) {
                    onItemClicked(item, col);
                    return true;
                }
            }
        }
    }
    return QDockWidget::eventFilter(watched, event);
}

void BitmapLayersDock::updateThemeIcons() {
    if (m_btnLockAspect) {
        m_btnLockAspect->setIcon(ThemeIcon::get(
            m_btnLockAspect->isChecked()
                ? QStringLiteral(":/icons/icons/layers/VectorLayerLock.svg")
                : QStringLiteral(":/icons/icons/layers/VectorLayerUnlock.svg"),
            m_isLight));
    }
    if (m_btnRotCcw) {
        m_btnRotCcw->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/bitmap/bitmap-rotate-ccw.svg"), m_isLight));
    }
    if (m_btnRotCw) {
        m_btnRotCw->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/bitmap/bitmap-rotate-cw.svg"), m_isLight));
    }
    if (m_btnVectorize) {
        m_btnVectorize->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/bitmap-to-vector.svg"), m_isLight));
    }
    if (m_btnToRelief) {
        m_btnToRelief->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/bitmap/bitmap-to-relief.svg"), m_isLight));
    }
    if (m_btnHalftone) {
        m_btnHalftone->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/bitmap/bitmap-halftone.svg"), m_isLight));
    }
}

void BitmapLayersDock::updateTheme(bool isLight) {
    m_isLight = isLight;

    const QString bgContainer = isLight ? QStringLiteral("#FFFFFF") : QStringLiteral("#18181B");
    const QString bgCard      = isLight ? QStringLiteral("#FAFAFA") : QStringLiteral("#18181B");
    const QString bgInput     = isLight ? QStringLiteral("#FFFFFF") : QStringLiteral("#101013");
    const QString bgBtn       = isLight ? QStringLiteral("#F1F2F4") : QStringLiteral("#222226");
    const QString bgHover     = isLight ? QStringLiteral("#EEEEEE") : QStringLiteral("#2A2A2E");
    const QString bgDisabled  = isLight ? QStringLiteral("#F1F5F9") : QStringLiteral("#141416");
    const QString borderCard  = isLight ? QStringLiteral("#CBD5E1") : QStringLiteral("#38383C");
    const QString borderSub   = isLight ? QStringLiteral("#E2E8F0") : QStringLiteral("#27272A");
    const QString txtMain     = isLight ? QStringLiteral("#18181B") : QStringLiteral("#E4E4E7");
    const QString txtMuted    = isLight ? QStringLiteral("#64748B") : QStringLiteral("#A1A1AA");
    const QString txtDis      = isLight ? QStringLiteral("#94A3B8") : QStringLiteral("#52525B");

    if (m_container) {
        m_container->setStyleSheet(QStringLiteral(
            "#BitmapLayersContainer, #BitmapCardsScroll, #BitmapCardsHost { background-color: %1; }"
            "QFrame#BitmapDockCard { background-color: %2; border: 1px solid %6; border-radius: 6px; }"
            "QLabel#BitmapCardTitle { color: %8; font-size: 11px; font-weight: 700; border-left: 3px solid #D97724; padding-left: 6px; background: transparent; }"
            "QLabel { color: %8; font-size: 11px; background: transparent; }"
            "QLabel:disabled { color: %10; }"
            "QLabel#BitmapSourceInfo { background-color: %3; border: 1px solid %7; border-radius: 4px; padding: 3px 6px; color: %9; font-size: 10px; }"
            "QDoubleSpinBox { background-color: %3; color: %8; border: 1px solid %6; border-radius: 4px; padding: 2px 4px; font-size: 11px; }"
            "QDoubleSpinBox:focus { border-color: #D97724; }"
            "QDoubleSpinBox:disabled { background-color: %5; color: %10; border-color: %7; }"
            "QPushButton, QFrame#BitmapDockCard QToolButton { background-color: %4; color: %8; border: 1px solid %6; border-radius: 4px; padding: 4px 6px; font-size: 11px; font-weight: 600; }"
            "QPushButton:hover:enabled, QFrame#BitmapDockCard QToolButton:hover:enabled { background-color: %11; border-color: #D97724; }"
            "QFrame#BitmapDockCard QToolButton:checked { background-color: rgba(217, 119, 36, 0.16); border-color: #D97724; }"
            "QPushButton:disabled, QFrame#BitmapDockCard QToolButton:disabled { background-color: %5; color: %10; border-color: %7; }"
            "QSlider::groove:horizontal { height: 4px; background: %7; border-radius: 2px; }"
            "QSlider::sub-page:horizontal { background: #D97724; border-radius: 2px; }"
            "QSlider::sub-page:horizontal:disabled { background: %10; }"
            "QSlider::handle:horizontal { background: #D97724; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }"
            "QSlider::handle:horizontal:disabled { background: %10; }"
        ).arg(bgContainer, bgCard, bgInput, bgBtn, bgDisabled, borderCard, borderSub, txtMain, txtMuted, txtDis, bgHover));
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
                "QTreeWidget::item { height: 26px; color: #E4E4E7; }"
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
    updateThemeIcons();
    rebuildTree();
}

} // namespace degmill::ui
