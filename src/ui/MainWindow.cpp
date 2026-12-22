// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "MainWindow.hpp"
#include "AboutDialog.hpp"
#include "UiTranslationHelpers.hpp"
#include "controllers/FileProjectController.hpp"
#include "controllers/CamUiController.hpp"
#include "controllers/ReliefUiController.hpp"
#include "controllers/BitmapUiController.hpp"
#include "PreferencesDialog.hpp"
#include "core/AppSettings.hpp"
#include "core/BrandInfo.hpp"
#include "core/SupportLinks.hpp"
#include <QDesktopServices>
#ifdef _OPENMP
#include <omp.h>
#endif
#include "ThemeIcon.hpp"
#include "WorkspaceLayout.hpp"
#include "ModelSetupDialog.hpp"
#include "MaterialSetupDialog.hpp"
#include "ModelSizeDialog.hpp"
#include "ModelPositionDialog.hpp"
#include "FitModelDialog.hpp"
#include "ModelAddBorderDialog.hpp"
#include "DockTitleBarWidget.hpp"
#include "ToolDatabaseDialog.hpp"
#include "FormToolDialog.hpp"
#include "db/ToolDatabase.hpp"
#include "ToolpathDock.hpp"
#include "ToolpathSettingsDock.hpp"
#include "SimulationDialog.hpp"
#include "SimulationSelectDialog.hpp"
#include "SimulationControlWidget.hpp"
#include "SaveToolpathsDialog.hpp"
#include "ToolpathSummaryDialog.hpp"
#include "PrintOptionsDialog.hpp"
#include "VectorImportDialog.hpp"
#include "VectorLibraryDialog.hpp"
#include "ReliefLibraryDialog.hpp"
#include "core/AssetLibrary.hpp"
#include "cam/SimulationBlock.hpp"
#include "cam/SimulationPlayer.hpp"
#include "geometry/VectorDoctor.hpp"
#include "geometry/ClipperEngine.hpp"
#include "geometry/SingleLineFont.hpp"
#include "geometry/SplineEngine.hpp"
#include "geometry/BridgeEngine.hpp"
#include "geometry/CadFileIO.hpp"
#include "geometry/BitmapTracer.hpp"
#include "geometry/HalftoneEngine.hpp"
#include "io/LegacyArtReader.hpp"
#include "LegacyArtImportDialog.hpp"
#include "BitmapImportDialog.hpp"
#include "Paste3DModelDialog.hpp"
#include "relief/StlFileIO.hpp"
#include "relief/IgesReader.hpp"
#include "relief/OcctCadReader.hpp"
#include "relief/MeshProjector.hpp"
#include "relief/ImageReliefConverter.hpp"
#include "relief/ReliefCompositor.hpp"
#include "relief/ReliefFilters.hpp"
#include "relief/ShapeEditor.hpp"
#include "relief/ExtrudeEngine.hpp"
#include "relief/TwoRailSweep.hpp"
#include "cam/CamEngine.hpp"
#include "cam/Toolpath.hpp"
#include <QFileInfo>
#include <QDir>
#include <QMenuBar>
#include <QMenu>
#include <QToolBar>
#include <QStatusBar>
#include <QProgressBar>
#include <QClipboard>
#include <QMimeData>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QGuiApplication>
#include <QUrl>
#include <unordered_map>
#include <QToolButton>
#include <QRegularExpression>
#include <QMessageBox>
#include <QInputDialog>
#include <QListWidget>
#include <QDialogButtonBox>
#include <QCheckBox>
#include <QFile>
#include <QProcess>
#include <QCoreApplication>
#include <cmath>
#include <thread>

namespace {

void applyTabWidgetOrder(QTabWidget* tabWidget, const QStringList& order) {
    if (!tabWidget || order.isEmpty()) return;
    auto canonicalTabKey = [](const QString& label) -> QString {
        static const QStringList keys = {
            QStringLiteral("Assistant"),
            QStringLiteral("Tool Settings"),
            QStringLiteral("Toolpaths"),
            QStringLiteral("Vector Layers"),
            QStringLiteral("Relief Layers"),
            QStringLiteral("Bitmap Layers")
        };
        for (const QString& k : keys) {
            if (label == k || label == degmill::ui::MainWindow::tr(k.toUtf8().constData())) {
                return k;
            }
        }
        return label;
    };

    QMap<QString, QWidget*> tabs;
    for (int i = 0; i < tabWidget->count(); ++i) {
        tabs[canonicalTabKey(tabWidget->tabText(i))] = tabWidget->widget(i);
    }
    for (int targetIdx = 0; targetIdx < order.size(); ++targetIdx) {
        const QString key = canonicalTabKey(order[targetIdx]);
        if (tabs.contains(key)) {
            QWidget* w = tabs[key];
            const int curIdx = tabWidget->indexOf(w);
            if (curIdx != -1 && curIdx != targetIdx && targetIdx < tabWidget->count()) {
                const QString currentLabel = tabWidget->tabText(curIdx);
                tabWidget->removeTab(curIdx);
                tabWidget->insertTab(targetIdx, w, currentLabel);
            }
        }
    }
}

} // namespace
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QAbstractSpinBox>
#include <QKeySequenceEdit>
#include <QComboBox>
#include <QKeyEvent>
#include <QFileDialog>
#include <QImage>
#include <QActionGroup>
#include <QTreeWidgetItem>
#include <QIcon>
#include <QApplication>
#include <QElapsedTimer>
#include <QTimer>
#include <QPainterPath>
#include <QFont>
#include <QSettings>
#include <QProgressDialog>
#include <QDialog>

namespace degmill::ui {



MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
    , m_fileController(std::make_unique<FileProjectController>(*this))
    , m_camController(std::make_unique<CamUiController>(*this))
    , m_reliefController(std::make_unique<ReliefUiController>(*this))
    , m_bitmapController(std::make_unique<BitmapUiController>(*this)) {
    setupUi();
    switchToStartView();
    updateTitle();
}

MainWindow::~MainWindow() {
    if (qApp) {
        qApp->removeEventFilter(this);
    }
    if (m_reliefPreviewGenToken) {
        m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed);
    }
}

void MainWindow::setupUi() {
    if (qApp) {
        qApp->installEventFilter(this);
    }
    resize(1400, 880);

    setDockNestingEnabled(true);
    setDockOptions(QMainWindow::AnimatedDocks | QMainWindow::AllowNestedDocks |
                   QMainWindow::AllowTabbedDocks);

    // Master DegMill application & window icon (exclusively transparent D logo)
    QIcon winIcon = QApplication::windowIcon();
    if (winIcon.isNull() || winIcon.availableSizes().isEmpty()) {
        QPixmap masterPix(QStringLiteral(":/branding/degmill_symbol_transp.png"));
        if (masterPix.isNull()) {
            masterPix.load(QStringLiteral("src/logo/degmill_symbol_transp.png"));
        }
        if (!masterPix.isNull()) {
            for (int s : {16, 24, 32, 48, 64, 128, 256}) {
                winIcon.addPixmap(masterPix.scaled(s, s, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            }
        }
    }
    setWindowIcon(winIcon);

    // Initialize global stylesheet (Dark by default, restored from settings below)
    setStyleSheet(darkStyleSheet());

    m_centralStack = new QStackedWidget(this);

    // 1. Start / Welcome Screen (Modern DegMill Dashboard)
    m_startView = new StartView(m_centralStack);
    connect(m_startView, &StartView::newModelRequested,
            this, &MainWindow::onNewProject);
    connect(m_startView, &StartView::openModelRequested,
            this, &MainWindow::onOpenProject);
    connect(m_startView, &StartView::openRecentProjectRequested,
            this, &MainWindow::onOpenRecentProject);
    connect(m_startView, &StartView::userManualRequested,
            this, &MainWindow::onUserManual);
    connect(m_startView, &StartView::reportBugRequested,
            this, &MainWindow::onReportBug);
    connect(m_startView, &StartView::supportDonateRequested,
            this, &MainWindow::onSupportDonate);

    m_centralStack->addWidget(m_startView); // Index 0

    // 2. CAD/CAM Workspace Container (Canvas + 3D View + Palette)
    m_workspaceContainer = new QWidget(m_centralStack);
    auto* wsLayout = new QVBoxLayout(m_workspaceContainer);
    wsLayout->setContentsMargins(0, 0, 0, 0);
    wsLayout->setSpacing(0);

    m_centralViewContainer = new QWidget(m_workspaceContainer);
    auto* cvLayout = new QVBoxLayout(m_centralViewContainer);
    cvLayout->setContentsMargins(0, 0, 0, 0);
    cvLayout->setSpacing(0);

    m_viewSplitter = new QSplitter(Qt::Horizontal, m_centralViewContainer);
    m_viewSplitter->setObjectName(QStringLiteral("viewSplitter"));
    m_viewSplitter->setHandleWidth(4);

    m_canvasContainer = new CanvasContainer(this);
    m_viewport2D = m_canvasContainer->viewport();
    m_viewport2D->setStockMaterial(m_document.stock());

    connect(m_viewport2D, &Viewport2D::mouseCoordinatesChanged,
            this, &MainWindow::updateCoordinates);
    connect(m_viewport2D, &Viewport2D::vectorsModified,
            this, &MainWindow::onVectorsModified);
    connect(m_viewport2D, &Viewport2D::undoStatePushed,
            this, &MainWindow::onVectorUndoPushed);
    connect(m_viewport2D, &Viewport2D::alignmentNoticeRequested,
            this, [this](const QString& msg) {
                statusBar()->showMessage(msg, 5000);
                QMessageBox::information(this, tr("Align Vectors"), msg);
            });
    m_document.setReliefUndoCallback([this](const QString& desc) {
        GlobalActionRecord rec;
        rec.domain = ActionDomain::Relief;
        rec.description = desc;
        m_globalUndoHistory.push_back(std::move(rec));
        m_globalRedoHistory.clear();
    });

    // 3D Viewport
    m_viewport3D = new Viewport3D(this);
    m_viewport3D->setStockMaterial(m_document.stock());

    // Permanently add to splitter (index 0: 2D, index 1: 3D) - NEVER reparented!
    m_viewSplitter->addWidget(m_canvasContainer);
    m_viewSplitter->addWidget(m_viewport3D);

    // Initial state: 2D visible, 3D hidden (full tabbed 2D view)
    m_canvasContainer->show();
    m_viewport3D->hide();

    cvLayout->addWidget(m_viewSplitter, 1);

    // Bottom tab bar container (South-docked workspace tabs)
    auto* bottomBar = new QWidget(m_centralViewContainer);
    bottomBar->setObjectName(QStringLiteral("bottomBar"));
    m_bottomBar = bottomBar;
    auto* bottomLayout = new QHBoxLayout(bottomBar);
    bottomLayout->setContentsMargins(4, 2, 4, 2);
    bottomLayout->setSpacing(8);

    m_viewTabBar = new QTabBar(bottomBar);
    m_viewTabBar->setObjectName(QStringLiteral("viewTabBar"));
    m_viewTabBar->setDrawBase(false);
    m_viewTabBar->addTab(tr("2D Vectors View"));
    m_viewTabBar->addTab(tr("3D Relief / Simulation"));
    m_viewTabBar->setCurrentIndex(0);
    connect(m_viewTabBar, &QTabBar::currentChanged, this, [this](int index) {
        setViewCurrentIndex(index);
    });

    bottomLayout->addWidget(m_viewTabBar);
    bottomLayout->addStretch(1);

    m_btnTileSideBySide = new QPushButton(bottomBar);
    m_btnTileSideBySide->setObjectName(QStringLiteral("btnTileSideBySide"));
    m_btnTileSideBySide->setIcon(QIcon(QStringLiteral(":/icons/icons/vectors/tile-side-by-side.svg")));
    m_btnTileSideBySide->setText(tr(" Side-by-Side (F4)"));
    m_btnTileSideBySide->setToolTip(tr("Tile 2D & 3D Views Side-by-Side (F4)"));
    m_btnTileSideBySide->setFlat(true);
    m_btnTileSideBySide->setCursor(Qt::PointingHandCursor);
    connect(m_btnTileSideBySide, &QPushButton::clicked, this, [this] {
        setViewLayout(m_viewLayout == ViewLayout::Tabbed ? ViewLayout::SideBySide : ViewLayout::Tabbed);
    });
    bottomLayout->addWidget(m_btnTileSideBySide);

    cvLayout->addWidget(bottomBar, 0);

    if (m_viewport2D) {
        m_viewport2D->installEventFilter(this);
    }
    if (m_viewport3D) {
        m_viewport3D->installEventFilter(this);
    }

    if (m_viewport3D) {
        connect(m_viewport3D, &Viewport3D::vectorSelected, this, [this](size_t layerIdx, size_t polyIdx) {
            if (m_viewport2D && layerIdx < m_document.layers().size()) {
                m_viewport2D->setActiveLayerIndex(static_cast<int>(layerIdx));
                m_viewport2D->setSelectedPolylineIndex(static_cast<int>(polyIdx));
            }
        });
        connect(m_viewport3D, &Viewport3D::vectorSelectionCleared, this, [this] {
            if (m_viewport2D) {
                m_viewport2D->clearSelection();
            }
        });
        connect(m_viewport3D, &Viewport3D::vectorMoved, this, [this](size_t layerIdx, size_t polyIdx, double dx, double dy) {
            if (layerIdx >= m_document.layers().size()) return;
            auto& layer = m_document.layers()[layerIdx];
            if (polyIdx >= layer.polylines.size()) return;
            layer.polylines[polyIdx].translate(dx, dy);
            m_document.markDirty();
            if (m_viewport2D) {
                m_viewport2D->setLayers(m_document.layers(), false);
                m_viewport2D->setSelectedPolylineIndex(static_cast<int>(polyIdx));
            }
            if (m_viewport3D) {
                m_viewport3D->setVectorLayers(m_document.layers());
            }
            m_vectorLayersDock->setLayers(m_document.layers());
            updateTitle();
        });
        connect(m_viewport3D, &Viewport3D::vectorDragFinished, this, [this] {
            if (m_viewport2D) {
                m_viewport2D->pushUndoState();
            }
        });
    }

    // m_centralViewContainer will be embedded inside m_workspaceSplitter in createDockWidgets()
    m_centralStack->addWidget(m_workspaceContainer); // Index 1

    // Ensure central widget hierarchy is elastic so dock resizing absorbs into canvas without compressing opposite docks
    m_centralStack->setMinimumSize(50, 50);
    m_centralStack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_workspaceContainer->setMinimumSize(50, 50);
    m_workspaceContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_centralViewContainer->setMinimumSize(50, 50);
    m_centralViewContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_viewSplitter->setMinimumSize(50, 50);
    m_viewSplitter->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_canvasContainer->setMinimumSize(50, 50);
    m_canvasContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    if (m_viewport2D) {
        m_viewport2D->setMinimumSize(50, 50);
        m_viewport2D->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    if (m_viewport3D) {
        m_viewport3D->setMinimumSize(50, 50);
        m_viewport3D->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    setCentralWidget(m_centralStack);

    // 3. Create Docks, Menus, Toolbars, and Status Bar in correct order
    createDockWidgets();
    createMenus();
    createToolBars();
    createStatusBar();
    setupSimulationUI();

    // Restore persistent window geometry
    QSettings settings = core::AppSettings::createSettings();
    if (settings.contains(QStringLiteral("mainWindowGeometry"))) {
        restoreGeometry(settings.value(QStringLiteral("mainWindowGeometry")).toByteArray());
    }
    if (settings.contains(QStringLiteral("viewLayout"))) {
        auto layout = static_cast<ViewLayout>(settings.value(QStringLiteral("viewLayout")).toInt());
        if (layout == ViewLayout::SideBySide) {
            setViewLayout(ViewLayout::SideBySide);
        }
    }

    // Restore persistent theme preference (Dark by default)
    m_isLightTheme = settings.value(QStringLiteral("theme/is_light"), false).toBool();
    applyTheme(m_isLightTheme);

    if (m_viewport3D) {
        connect(m_viewport3D, &Viewport3D::materialPresetChanged, this, [this](MaterialPreset preset) {
            if (m_actHeightSpectrum) {
                QSignalBlocker blocker(m_actHeightSpectrum);
                m_actHeightSpectrum->setChecked(preset == MaterialPreset::HeightSpectrum);
            }
        });
    }

    connect(m_viewport2D, &Viewport2D::selectionChanged,
            m_toolSettingsDock, &ToolSettingsDock::updateSelectionInfo);
    connect(m_viewport2D, &Viewport2D::selectionChanged,
            this, &MainWindow::updateSelectionStatus);
    connect(m_viewport2D, &Viewport2D::selectionChanged, this, [this] {
        if (!m_viewport3D) return;
        const auto& indices = m_viewport2D->selectedPolylineIndices();
        const int activeLayer = m_viewport2D->activeLayerIndex();
        if (indices.empty() || activeLayer < 0) {
            m_viewport3D->clearVectorSelection();
            return;
        }
        size_t globalIdx = 0;
        bool found = false;
        const auto& layers = m_document.layers();
        for (int l = 0; l < static_cast<int>(layers.size()); ++l) {
            if (!layers[l].visible) continue;
            if (l == activeLayer) {
                if (indices.front() >= 0 && static_cast<size_t>(indices.front()) < layers[l].polylines.size()) {
                    globalIdx += static_cast<size_t>(indices.front());
                    found = true;
                }
                break;
            }
            globalIdx += layers[l].polylines.size();
        }
        if (found) {
            m_viewport3D->setSelectedVectorIndices({globalIdx});
        }
    });
    connect(m_viewport2D, &Viewport2D::nodeSelected,
            m_toolSettingsDock, &ToolSettingsDock::updateNodeInfo);
    connect(m_viewport2D, &Viewport2D::toolChanged,
            this, &MainWindow::onToolTriggered);
    connect(m_viewport2D, &Viewport2D::pivotChanged,
            m_toolSettingsDock, &ToolSettingsDock::updatePivot);
    connect(m_toolSettingsDock, &ToolSettingsDock::pivotChanged,
            m_viewport2D, &Viewport2D::setPivotPoint);
    connect(m_viewport2D, &Viewport2D::stockMaterialChanged, this, [this](const core::StockMaterial& stock) {
        applyStockMaterialSync(stock, true);
    });
    connect(m_viewport2D, &Viewport2D::bitmapLayersChanged, this, [this](const std::vector<core::BitmapLayer>& layers, size_t activeIndex) {
        m_vectorizeCache.valid = false;
        m_reliefImageCache.valid = false;
        m_document.setBitmapLayers(layers);
        m_document.setActiveBitmapLayerIndex(activeIndex);
        if (m_bitmapLayersDock) {
            m_bitmapLayersDock->setLayers(m_document.bitmapLayers(), m_document.activeBitmapLayerIndex());
        }
        updateTitle();
    });
    connect(m_viewport2D, &Viewport2D::bitmapLayerTransformed, this, [this](const core::BitmapLayer& preDragSnapshot, const QString& desc) {
        const size_t idx = m_viewport2D->activeBitmapLayerIndex();
        if (idx < m_document.bitmapLayers().size() && idx < m_viewport2D->bitmapLayers().size()) {
            GlobalActionRecord rec;
            rec.domain = ActionDomain::Bitmap;
            rec.description = desc;
            rec.savedBitmapLayers = m_document.bitmapLayers();
            rec.savedBitmapLayers[idx] = preDragSnapshot;
            rec.savedActiveBitmapIndex = idx;
            m_globalUndoHistory.push_back(std::move(rec));
            m_globalRedoHistory.clear();

            m_vectorizeCache.valid = false;
            m_reliefImageCache.valid = false;
            m_document.setBitmapLayers(m_viewport2D->bitmapLayers());
            m_document.setActiveBitmapLayerIndex(idx);
            if (m_bitmapLayersDock) {
                m_bitmapLayersDock->setLayers(m_document.bitmapLayers(), idx);
            }
            updateTitle();
        }
    });
    connect(m_viewport2D, &Viewport2D::activeBitmapGeometryChanged, this, [this](const core::BitmapLayer& layer) {
        if (m_bitmapLayersDock) {
            m_bitmapLayersDock->syncActiveLayerGeometry(layer);
        }
    });
    connect(m_viewport2D, &Viewport2D::activeBitmapLayerSelected, this, [this](size_t idx) {
        m_document.setActiveBitmapLayerIndex(idx);
        if (m_bitmapLayersDock) {
            m_bitmapLayersDock->setLayers(m_document.bitmapLayers(), m_document.activeBitmapLayerIndex());
        }
        if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::Halftone) {
            refreshHalftoneContext(m_toolSettingsDock->halftoneConfig());
        }
    });

    m_vectorLayersDock->setLayers(m_viewport2D->layers());
    m_assistantDock->updateModelInfo(m_document.stock());

    m_autoSaveTimer = new QTimer(this);
    connect(m_autoSaveTimer, &QTimer::timeout, this, &MainWindow::saveRecoveryDraft);
    connect(&core::AppSettings::instance(), &core::AppSettings::settingsChanged,
            this, &MainWindow::applyAppSettings);
    applyAppSettings();
    QTimer::singleShot(250, this, &MainWindow::checkRecoveryDraft);
}

void MainWindow::switchToStartView() {
    m_isModelOpen = false;
    m_centralStack->setCurrentWidget(m_startView);
    m_startView->refreshRecentProjects();
    updateWorkspaceAvailability(false);
    updateTitle();
}

void MainWindow::switchToWorkspace() {
    m_isModelOpen = true;
    m_centralStack->setCurrentWidget(m_workspaceContainer);
    updateWorkspaceAvailability(true);

    if (m_reliefLayersDock) {
        m_reliefLayersDock->refresh();
    }

    // Restore user-customized splitter sizes if saved
    QSettings settings = core::AppSettings::createSettings();
    if (settings.contains(QStringLiteral("savedAssistantWidth"))) {
        m_savedAssistantWidth = settings.value(QStringLiteral("savedAssistantWidth")).toInt();
    }
    if (settings.contains(QStringLiteral("savedToolpathWidth"))) {
        m_savedToolpathWidth = settings.value(QStringLiteral("savedToolpathWidth")).toInt();
    }
    if (settings.contains(QStringLiteral("savedRightWidth"))) {
        m_savedRightWidth = settings.value(QStringLiteral("savedRightWidth")).toInt();
    }
    if (settings.contains(QStringLiteral("workspaceSplitterState")) && m_workspaceSplitter) {
        m_workspaceSplitter->restoreState(settings.value(QStringLiteral("workspaceSplitterState")).toByteArray());
    }
    if (settings.contains(QStringLiteral("leftSplitterState")) && m_leftSplitter) {
        m_leftSplitter->restoreState(settings.value(QStringLiteral("leftSplitterState")).toByteArray());
    }

    // Ensure Toolpath Settings Dock always launches closed on workspace entry
    // to preserve maximum screen workspace for 2D/3D viewports.
    if (m_toolpathSettingsDock) {
        m_toolpathSettingsDock->hide();
    }
    if (m_leftPrimaryTabs && m_assistantDock) {
        m_leftPrimaryTabs->setCurrentWidget(m_assistantDock);
    }

    // Ensure proper layout with toolpath settings dock closed
    if (m_workspaceSplitter && m_leftSplitter) {
        int totalW = m_workspaceSplitter->width() > 400 ? m_workspaceSplitter->width() : 1200;
        int canvasW = std::max(200, totalW - m_savedAssistantWidth - m_savedRightWidth);
        m_workspaceSplitter->setSizes({m_savedAssistantWidth, canvasW, m_savedRightWidth});
        m_leftSplitter->setSizes({m_savedAssistantWidth, 0});
    }

    m_globalUndoHistory.clear();
    m_globalRedoHistory.clear();

    syncDocumentToViewport();
}

void MainWindow::showWelcomeDialog() {
    switchToStartView();
}

int MainWindow::viewCurrentIndex() const {
    if (m_viewLayout == ViewLayout::SideBySide) return 2;
    return (m_viewport3D && m_viewport3D->isVisible()) ? 1 : 0;
}

void MainWindow::setViewCurrentIndex(int index) {
    if (index == 0) {
        m_viewLayout = ViewLayout::Tabbed;
        if (m_canvasContainer) m_canvasContainer->show();
        if (m_viewport3D) m_viewport3D->hide();
        if (m_viewTabBar) {
            const QSignalBlocker blocker(m_viewTabBar);
            m_viewTabBar->setCurrentIndex(0);
        }
        updateContextToolBar(m_viewport2D ? m_viewport2D->currentTool() : CanvasTool::Select);
        updateSideBySideButtonState();
        syncPendingReliefPreviewToVisibleViewports();
        if (m_pending2DCommittedReliefSync && !m_reliefPreviewSession.isActive()) {
            syncReliefToViewport();
        }
    } else if (index == 1) {
        m_viewLayout = ViewLayout::Tabbed;
        if (m_canvasContainer) m_canvasContainer->hide();
        if (m_viewport3D) {
            m_viewport3D->show();
            m_viewport3D->setVectorLayers(m_document.layers());
            m_viewport3D->setToolpaths(m_document.toolpaths());
            m_viewport3D->update();
        }
        if (m_viewTabBar) {
            const QSignalBlocker blocker(m_viewTabBar);
            m_viewTabBar->setCurrentIndex(1);
        }
        update3DToolBar();
        updateSideBySideButtonState();
        syncPendingReliefPreviewToVisibleViewports();
    }
}

void MainWindow::setViewLayout(ViewLayout layout) {
    if (m_viewLayout == layout) return;
    m_viewLayout = layout;

    if (layout == ViewLayout::SideBySide) {
        if (m_canvasContainer) m_canvasContainer->show();
        if (m_viewport3D) {
            m_viewport3D->show();
            m_viewport3D->setVectorLayers(m_document.layers());
            m_viewport3D->setToolpaths(m_document.toolpaths());
            m_viewport3D->update();
        }

        int totalW = m_viewSplitter ? m_viewSplitter->width() : 800;
        if (totalW < 200) totalW = 800;
        m_viewSplitter->setSizes({totalW / 2, totalW / 2});

        updateSideBySideButtonState();
        syncPendingReliefPreviewToVisibleViewports();
        if (m_pending2DCommittedReliefSync && !m_reliefPreviewSession.isActive()) {
            syncReliefToViewport();
        }
    } else {
        int idx = m_viewTabBar ? m_viewTabBar->currentIndex() : 0;
        if (idx < 0 || idx > 1) idx = 0;
        setViewCurrentIndex(idx);
    }
}

void MainWindow::updateSideBySideButtonState() {
    const bool isSideBySide = (m_viewLayout == ViewLayout::SideBySide);
    const QString seqStr = core::AppSettings::instance().resolvedShortcut(QStringLiteral("view.sideBySide")).toString(QKeySequence::NativeText);
    const QString suffix = seqStr.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(seqStr);
    if (m_actTileSideBySide) {
        m_actTileSideBySide->setChecked(isSideBySide);
        m_actTileSideBySide->setText(isSideBySide ? tr("Return to &Tabbed View") : tr("Tile Views &Side-by-Side"));
        m_actTileSideBySide->setToolTip(isSideBySide
            ? tr("Switch back to Tabbed View%1").arg(suffix)
            : tr("View 2D and 3D Side-by-Side%1").arg(suffix));
    }
    if (m_btnTileSideBySide) {
        m_btnTileSideBySide->setText(isSideBySide
            ? tr(" Tabbed View%1").arg(suffix)
            : tr(" Side-by-Side%1").arg(suffix));
        m_btnTileSideBySide->setToolTip(isSideBySide
            ? tr("Return to Tabbed View%1").arg(suffix)
            : tr("Tile 2D & 3D Views Side-by-Side%1").arg(suffix));
    }
}

namespace {

bool isTextOrNumericInputWidget(QWidget* w) {
    for (QWidget* cur = w; cur != nullptr; cur = cur->parentWidget()) {
        if (qobject_cast<QLineEdit*>(cur) ||
            qobject_cast<QPlainTextEdit*>(cur) ||
            qobject_cast<QTextEdit*>(cur) ||
            qobject_cast<QAbstractSpinBox*>(cur) ||
            qobject_cast<QKeySequenceEdit*>(cur)) {
            return true;
        }
        if (auto* cmb = qobject_cast<QComboBox*>(cur)) {
            if (cmb->isEditable()) return true;
        }
    }
    return false;
}

} // namespace

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::ShortcutOverride) {
        QWidget* fw = QApplication::focusWidget();
        if (fw && fw->window() == this && isTextOrNumericInputWidget(fw)) {
            auto* ke = static_cast<QKeyEvent*>(event);
            const int key = ke->key();
            const Qt::KeyboardModifiers mods = ke->modifiers();
            const bool hasCmdMod = (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != Qt::NoModifier;
            const bool isFunctionKey = (key >= Qt::Key_F1 && key <= Qt::Key_F12);
            if (!hasCmdMod && !isFunctionKey) {
                ke->accept();
                return true;
            }
        }
    }
    if (m_viewLayout == ViewLayout::SideBySide) {
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::FocusIn) {
            if (watched == m_viewport3D) {
                update3DToolBar();
                if (m_viewTabBar) {
                    const QSignalBlocker blocker(m_viewTabBar);
                    m_viewTabBar->setCurrentIndex(1);
                }
            } else if (watched == m_viewport2D || watched == m_canvasContainer) {
                updateContextToolBar(m_viewport2D ? m_viewport2D->currentTool() : CanvasTool::Select);
                if (m_viewTabBar) {
                    const QSignalBlocker blocker(m_viewTabBar);
                    m_viewTabBar->setCurrentIndex(0);
                }
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

// ---------------------------------------------------------------------------
// Menus & Submenus setup matching the 8 aba *.jpg prints
// ---------------------------------------------------------------------------
void MainWindow::createDockWidgets() {
    // Left Dock 1: Assistant Accordion
    m_assistantDock = new AssistantDock(this);
    auto* titleAssistant = new DockTitleBarWidget(tr("Assistant"), m_assistantDock, this);
    titleAssistant->setCloseButtonVisible(false);
    titleAssistant->setPinButtonVisible(false);
    m_assistantDock->setTitleBarWidget(titleAssistant);
    connect(m_assistantDock, &AssistantDock::actionTriggered,
            this, &MainWindow::onAssistantAction);
    connect(m_assistantDock, &AssistantDock::booleanPreviewRequested,
            this, [this](bool active, geometry::BooleanOp op) {
                if (m_viewport2D) {
                    m_viewport2D->setInteractiveBooleanPreview(active, op);
                }
            });
    connect(m_assistantDock, &AssistantDock::joinPreviewRequested,
            this, [this](bool active, int mode) {
                if (m_viewport2D) {
                    m_viewport2D->setInteractiveJoinPreview(active, mode);
                }
            });
    connect(m_assistantDock, &AssistantDock::closePreviewRequested,
            this, [this](bool active, int mode) {
                if (m_viewport2D) {
                    m_viewport2D->setInteractiveClosePreview(active, mode);
                }
            });
    connect(m_assistantDock, &AssistantDock::mirrorPreviewRequested,
            this, [this](bool active, MirrorMode mode, bool copyOriginal) {
                if (m_viewport2D) {
                    m_viewport2D->setInteractiveMirrorPreview(active, mode, copyOriginal);
                }
            });

    // Left Dock 2: Tool Settings Sidebar
    m_toolSettingsDock = new ToolSettingsDock(this);
    auto* titleToolSettings = new DockTitleBarWidget(tr("Tool Settings"), m_toolSettingsDock, this);
    titleToolSettings->setCloseButtonVisible(false);
    titleToolSettings->setPinButtonVisible(false);
    m_toolSettingsDock->setTitleBarWidget(titleToolSettings);

    // Left Dock 3: 2D Profile Toolpath Settings (Opened side-by-side with sidebar)
    m_toolpathSettingsDock = new ToolpathSettingsDock(this);
    auto* titleToolpath = new DockTitleBarWidget(tr("2D Profile Toolpath"), m_toolpathSettingsDock, this);
    titleToolpath->setPinButtonVisible(false);
    m_toolpathSettingsDock->setTitleBarWidget(titleToolpath);
    m_toolpathSettingsDock->hide();

    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::closed,
            this, &MainWindow::onToolpathPanelClosed);

    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateProfileRequested,
            this, &MainWindow::onCalculateProfileToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateLaterRequested,
            this, &MainWindow::onCalculateLaterProfileToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculatePocketRequested,
            this, &MainWindow::onCalculatePocketToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateLaterPocketRequested,
            this, &MainWindow::onCalculateLaterPocketToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateVCarveRequested,
            this, &MainWindow::onCalculateVCarveToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateLaterVCarveRequested,
            this, &MainWindow::onCalculateLaterVCarveToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateDrillingRequested,
            this, &MainWindow::onCalculateDrillingToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateLaterDrillingRequested,
            this, &MainWindow::onCalculateLaterDrillingToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateReliefRequested,
            this, &MainWindow::onCalculateReliefToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateLaterReliefRequested,
            this, &MainWindow::onCalculateLaterReliefToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateRoughingRequested,
            this, &MainWindow::onCalculateRoughingToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateLaterRoughingRequested,
            this, &MainWindow::onCalculateLaterRoughingToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateFeatureRequested,
            this, &MainWindow::onCalculateFeatureToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateLaterFeatureRequested,
            this, &MainWindow::onCalculateLaterFeatureToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateRoundoverRequested,
            this, &MainWindow::onCalculateRoundoverToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::calculateLaterRoundoverRequested,
            this, &MainWindow::onCalculateLaterRoundoverToolpath);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::refreshVCarveWidthDepthRequested,
            this, &MainWindow::onRefreshVCarveWidthDepth);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::materialSetupRequested,
            this, &MainWindow::onMaterialSetupRequested);
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::editBridgesRequested,
            this, [this]() {
                if (m_viewport2D) {
                    onToolTriggered(CanvasTool::EditBridges);
                }
            });
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::autoAddBridgesRequested,
            this, [this](int distribution, double value, double length, double thickness, bool is3D, bool onStartPoint) {
                if (m_viewport2D) {
                    geometry::BridgeParams p;
                    p.distribution = static_cast<geometry::BridgeDistribution>(distribution);
                    p.value = value;
                    p.length = length;
                    p.thickness = thickness;
                    p.is3D = is3D;
                    p.onStartPoint = onStartPoint;
                    m_viewport2D->autoAddBridgesToSelected(p);
                }
            });
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::updateBridgesRequested,
            this, [this](double length, double thickness, bool is3D) {
                if (m_viewport2D) {
                    m_viewport2D->updateBridgesOnSelected(length, thickness, is3D);
                }
            });
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::removeAllBridgesRequested,
            this, [this]() {
                if (m_viewport2D) {
                    m_viewport2D->removeAllBridgesOnSelected();
                }
            });
    connect(m_toolpathSettingsDock, &ToolpathSettingsDock::requestSelectGuideVector,
            this, [this]() {
                if (m_viewport2D) {
                    m_viewport2D->setPickingSequenceGuide(true);
                    statusBar()->showMessage(tr("Click a guide vector in the 2D Viewport for Cut Sequencing..."), 6000);
                }
            });
    if (m_viewport2D) {
        connect(m_viewport2D, &Viewport2D::sequenceGuideVectorPicked,
                this, [this](const core::Polyline& poly) {
                    if (m_toolpathSettingsDock) {
                        m_toolpathSettingsDock->onGuideVectorSelected(poly);
                    }
                    statusBar()->showMessage(tr("Cut Sequence guide vector selected (%1 nodes)").arg(poly.pointCount()), 4000);
                });
    }

    connect(m_toolSettingsDock, &ToolSettingsDock::createRectangleRequested,
            this, &MainWindow::onCreateRectangle);
    connect(m_toolSettingsDock, &ToolSettingsDock::createCircleRequested,
            this, &MainWindow::onCreateCircle);
    connect(m_viewport2D, &Viewport2D::rectangleDraftChanged,
            m_toolSettingsDock, &ToolSettingsDock::updateRectangleDraft);
    connect(m_viewport2D, &Viewport2D::circleDraftChanged,
            m_toolSettingsDock, &ToolSettingsDock::updateCircleDraft);
    connect(m_toolSettingsDock, &ToolSettingsDock::rectangleParametersChanged,
            m_viewport2D, &Viewport2D::setDraftRectangle);
    connect(m_toolSettingsDock, &ToolSettingsDock::circleParametersChanged,
            m_viewport2D, &Viewport2D::setDraftCircle);
    connect(m_viewport2D, &Viewport2D::ellipseDraftChanged,
            m_toolSettingsDock, &ToolSettingsDock::updateEllipseDraft);
    connect(m_toolSettingsDock, &ToolSettingsDock::ellipseParametersChanged,
            m_viewport2D, &Viewport2D::setDraftEllipse);
    connect(m_viewport2D, &Viewport2D::polygonDraftChanged,
            m_toolSettingsDock, &ToolSettingsDock::updatePolygonDraft);
    connect(m_toolSettingsDock, &ToolSettingsDock::polygonParametersChanged,
            m_viewport2D, &Viewport2D::setDraftPolygon);
    connect(m_viewport2D, &Viewport2D::starDraftChanged,
            m_toolSettingsDock, &ToolSettingsDock::updateStarDraft);
    connect(m_toolSettingsDock, &ToolSettingsDock::starParametersChanged,
            m_viewport2D, &Viewport2D::setDraftStar);
    connect(m_viewport2D, &Viewport2D::lineDraftChanged,
            m_toolSettingsDock, &ToolSettingsDock::updateSingleLineDraft);
    connect(m_toolSettingsDock, &ToolSettingsDock::singleLineParametersChanged,
            m_viewport2D, &Viewport2D::setDraftLine);
    connect(m_toolSettingsDock, &ToolSettingsDock::createSingleLineRequested,
            this, &MainWindow::onCreateSingleLine);
    connect(m_viewport2D, &Viewport2D::arcDraftChanged,
            m_toolSettingsDock, &ToolSettingsDock::updateArcDraft);
    connect(m_toolSettingsDock, &ToolSettingsDock::arcParametersChanged,
            m_viewport2D, &Viewport2D::setDraftArc);
    connect(m_toolSettingsDock, &ToolSettingsDock::createEllipseRequested,
            this, &MainWindow::onCreateEllipse);
    connect(m_toolSettingsDock, &ToolSettingsDock::createArcRequested,
            this, &MainWindow::onCreateArc);
    connect(m_toolSettingsDock, &ToolSettingsDock::createPolygonRequested,
            this, &MainWindow::onCreatePolygon);
    connect(m_toolSettingsDock, &ToolSettingsDock::createStarRequested,
            this, &MainWindow::onCreateStar);
    connect(m_toolSettingsDock, &ToolSettingsDock::createTextRequested,
            this, &MainWindow::onCreateText);
    connect(m_toolSettingsDock, &ToolSettingsDock::textPreviewChanged,
            this, &MainWindow::onTextPreviewChanged);
    connect(m_viewport2D, &Viewport2D::textOriginPicked,
            m_toolSettingsDock, &ToolSettingsDock::setTextOrigin);
    connect(m_viewport2D, &Viewport2D::textEntitySelected,
            this, &MainWindow::onTextEntitySelected);
    connect(m_viewport2D, &Viewport2D::textEntityDoubleClicked, this, [this](int groupId) {
        if (groupId <= 0) return;
        const auto optEnt = m_document.textEntity(groupId);
        if (!optEnt.has_value()) return;
        if (m_leftPrimaryTabs && m_toolSettingsDock) {
            m_leftPrimaryTabs->setCurrentWidget(m_toolSettingsDock);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
        }
        onTextEntitySelected(groupId);
        if (m_toolSettingsDock) {
            m_toolSettingsDock->focusTextInput();
        }
    });
    connect(m_viewport2D, &Viewport2D::closedVectorDoubleClicked, this, [this](int groupId) {
        if (groupId > 0 && m_document.textEntity(groupId).has_value()) {
            return;
        }
        const QSettings settings = core::AppSettings::createSettings();
        if (settings.value(QStringLiteral("ui/doubleClickOpensShapeEditor"), true).toBool()) {
            onShapeEditorRequested();
        }
    });
    connect(m_viewport2D, &Viewport2D::groupsDissolved, this, [this](const std::vector<int>& gids) {
        for (int gid : gids) {
            m_document.removeTextEntity(gid);
        }
        if (m_toolSettingsDock) {
            m_toolSettingsDock->cancelTextEdit();
        }
        if (m_viewport2D) {
            m_viewport2D->clearInteractiveTextPreview();
        }
    });

    connect(m_toolSettingsDock, &ToolSettingsDock::addPolylinePointRequested,
            m_viewport2D, &Viewport2D::addPolylinePoint);
    connect(m_toolSettingsDock, &ToolSettingsDock::undoPolylinePointRequested,
            m_viewport2D, &Viewport2D::undoLastPolylinePoint);
    connect(m_toolSettingsDock, &ToolSettingsDock::finishPolylineRequested,
            m_viewport2D, &Viewport2D::finishCurrentPolyline);

    connect(m_toolSettingsDock, &ToolSettingsDock::polygonSidesChanged,
            m_viewport2D, &Viewport2D::setPolygonSides);
    connect(m_toolSettingsDock, &ToolSettingsDock::starParametersChanged,
            m_viewport2D, &Viewport2D::setStarParameters);
    connect(m_toolSettingsDock, &ToolSettingsDock::arcModeChanged, this, [this](int mode) {
        m_viewport2D->setArcDrawMode(mode == 0 ? ArcDrawMode::ThreePoints : ArcDrawMode::CenterRadiusAngles);
        updateContextToolBar(m_viewport2D->currentTool());
    });

    connect(m_toolSettingsDock, &ToolSettingsDock::applyOffsetRequested,
            this, &MainWindow::onApplyOffset);
    connect(m_toolSettingsDock, &ToolSettingsDock::offsetParametersChanged,
            this, [this](double dist, int dir, int corner, double sharp, double tol) {
                m_viewport2D->setInteractiveOffsetPreview(true, dist, dir, corner, sharp, tol);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::clearOffsetPreviewRequested,
            this, [this] {
                m_viewport2D->clearInteractiveOffsetPreview();
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::applyFilletRequested,
            this, &MainWindow::onApplyFillet);
    connect(m_toolSettingsDock, &ToolSettingsDock::filletSettingsChanged,
            this, [this](double r, core::FilletType type) {
                m_viewport2D->setFilletRadius(r);
                m_viewport2D->setFilletType(type);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::cancelFilletRequested,
            this, [this] {
                onToolTriggered(CanvasTool::Select);
            });
    connect(m_viewport2D, &Viewport2D::filletMessage,
            this, [this](const QString& message, bool isError) {
                if (isError) {
                    statusBar()->showMessage(tr("Fillet Error: ") + message, 6000);
                    QMessageBox::warning(this, tr("Fillet Tool"), message);
                } else {
                    statusBar()->showMessage(message, 4000);
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::applySplineVectorsRequested,
            this, &MainWindow::onApplySplineVectors);
    connect(m_toolSettingsDock, &ToolSettingsDock::applyFitArcsRequested,
            this, &MainWindow::onApplyFitArcs);
    connect(m_toolSettingsDock, &ToolSettingsDock::runNestingRequested,
            this, &MainWindow::onApplyNesting);
    connect(m_toolSettingsDock, &ToolSettingsDock::requestModelDimensionsForNesting,
            this, [this]() {
                if (m_toolSettingsDock) {
                    m_toolSettingsDock->setModelDimensions(m_document.stock().width, m_document.stock().height);
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::pickContainerVectorRequested, this, [this]() {
        if (!m_viewport2D || !m_toolSettingsDock) return;
        const auto refs = m_viewport2D->selectedVectorRefs();
        for (const auto& ref : refs) {
            if (ref.layerIndex < m_viewport2D->layers().size() &&
                ref.polylineIndex < m_viewport2D->layers()[ref.layerIndex].polylines.size()) {
                const auto& poly = m_viewport2D->layers()[ref.layerIndex].polylines[ref.polylineIndex];
                if (poly.isClosed() && poly.pointCount() >= 3) {
                    m_toolSettingsDock->setPickedContainerVector(poly);
                    statusBar()->showMessage(tr("Selected vector set as nesting container."), 4000);
                    return;
                }
            }
        }
        statusBar()->showMessage(tr("Please select a valid closed vector to use as container."), 4000);
    });
    connect(m_toolSettingsDock, &ToolSettingsDock::runVectorDoctorRequested,
            this, [this](DoctorScope scope, double tolerance) {
                onRunVectorDoctor(scope, tolerance);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::fixOpenVectorsRequested,
            this, [this](DoctorScope scope, double tolerance) {
                onFixOpenVectors(scope, tolerance);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::cleanDuplicateNodesRequested,
            this, [this](DoctorScope scope, double tolerance) {
                onCleanDuplicateNodes(scope, tolerance);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::deleteDuplicateVectorsRequested,
            this, [this](DoctorScope scope, double tolerance) {
                onDeleteDuplicateVectors(scope, tolerance);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::clearDoctorMarkersRequested,
            m_viewport2D, &Viewport2D::clearVectorDoctorReport);
    connect(m_viewport2D, &Viewport2D::measurementChanged,
            m_toolSettingsDock, &ToolSettingsDock::updateMeasurement);
    connect(m_toolSettingsDock, &ToolSettingsDock::mirrorRequested,
            this, [this](MirrorMode mode, bool copyOriginal, bool joinMirrored) {
                if (m_viewport2D) {
                    m_viewport2D->mirrorSelected(mode, copyOriginal, joinMirrored);
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::mirrorAcrossLineRequested,
            this, [this](bool copyOriginal, bool joinMirrored) {
                if (m_viewport2D) {
                    m_viewport2D->mirrorSelectedAcrossLine(copyOriginal, joinMirrored);
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::mirrorPreviewRequested,
            this, [this](bool active, MirrorMode mode, bool copyOriginal) {
                if (m_viewport2D) {
                    m_viewport2D->setInteractiveMirrorPreview(active, mode, copyOriginal);
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::clipBoundaryRequested,
            m_viewport2D, &Viewport2D::clipSelectedToBoundary);

    // Phase 9: Duplication & Distortion
    connect(m_toolSettingsDock, &ToolSettingsDock::blockCopyRequested,
            m_viewport2D, &Viewport2D::blockCopySelected);
    connect(m_toolSettingsDock, &ToolSettingsDock::rotateCopyRequested,
            m_viewport2D, &Viewport2D::rotateCopySelected);
    connect(m_toolSettingsDock, &ToolSettingsDock::pasteAlongCurveRequested,
            m_viewport2D, &Viewport2D::pasteAlongCurveSelected);
    connect(m_toolSettingsDock, &ToolSettingsDock::envelopeDistortionRequested,
            m_viewport2D, &Viewport2D::applyEnvelopeDistortionSelected);
    connect(m_toolSettingsDock, &ToolSettingsDock::requestSelectionCenterForRotate,
            this, [this]() {
                if (m_viewport2D && m_toolSettingsDock) {
                    m_toolSettingsDock->updateRotateCenter(m_viewport2D->selectedCenter());
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::pasteReliefRequested,
            this, [this](bool toNewLayer, int combineMode) {
                if (!m_isModelOpen) return;
                pushReliefUndo(tr("Paste 3D Relief"));
                auto& rStack = m_document.reliefStack();
                if (rStack.empty()) {
                    rStack.addLayer("Relief Layer", relief::BlendMode::Add, relief::ReliefSide::Front);
                }
                if (toNewLayer) {
                    relief::BlendMode bMode = relief::BlendMode::MergeHigh;
                    if (combineMode == 0) bMode = relief::BlendMode::Add;
                    else if (combineMode == 2) bMode = relief::BlendMode::Subtract;
                    else if (combineMode == 3) bMode = relief::BlendMode::MergeLow;
                    else if (combineMode == 4) bMode = relief::BlendMode::Replace;

                    rStack.addLayer("3D Relief", bMode, rStack.activeSide());
                }
                m_document.markDirty();
                syncReliefToViewport();
                if (m_reliefLayersDock) m_reliefLayersDock->refresh();
                updateTitle();
                setViewCurrentIndex(1);
                statusBar()->showMessage(tr("3D relief pasted."), 3000);
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::createBridgesRequested,
            this, [this](int distribution, double value, double length, double thickness, bool is3D, bool onStartPoint) {
                if (m_viewport2D) {
                    geometry::BridgeParams p;
                    p.distribution = static_cast<geometry::BridgeDistribution>(distribution);
                    p.value = value;
                    p.length = length;
                    p.thickness = thickness;
                    p.is3D = is3D;
                    p.onStartPoint = onStartPoint;
                    m_viewport2D->autoAddBridgesToSelected(p);
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::deleteAllBridgesRequested,
            this, [this]() {
                if (m_viewport2D) {
                    m_viewport2D->removeAllBridgesOnSelected();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::vectorizeSourceOrColorsChanged,
            this, [this](const VectorizeBitmapConfig& cfg) {
                m_vectorizeCache.valid = false;
                refreshVectorizeContext(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::vectorizePreviewRequested,
            this, [this](const VectorizeBitmapConfig& cfg, bool previewEnabled) {
                if (!m_viewport2D) return;
                if (!previewEnabled) {
                    m_viewport2D->clearInteractiveVectorizePreview();
                    return;
                }
                const auto polys = runVectorizeTrace(cfg, true);
                m_viewport2D->setInteractiveVectorizePreview(polys, true);
                statusBar()->showMessage(
                    tr("Vectorize preview: %1 contour(s).").arg(polys.size()), 2500);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::vectorizeCreateRequested,
            this, [this](const VectorizeBitmapConfig& cfg) {
                if (!m_viewport2D || !m_isModelOpen) return;
                const auto polys = runVectorizeTrace(cfg, false);
                m_viewport2D->clearInteractiveVectorizePreview();
                if (m_toolSettingsDock) {
                    m_toolSettingsDock->setVectorizePreviewActive(false);
                }
                if (polys.empty()) {
                    statusBar()->showMessage(
                        tr("No contours detected with current threshold / color selection."), 4000);
                    return;
                }

                m_viewport2D->pushUndoState();
                auto& allLayers = m_viewport2D->layers();
                const size_t activeIdx = m_viewport2D->activeLayerIndex();
                std::vector<Viewport2D::MultiLayerVectorRef> createdRefs;
                if (activeIdx < allLayers.size()) {
                    createdRefs.reserve(polys.size());
                    for (const auto& poly : polys) {
                        const size_t polyIdx = allLayers[activeIdx].polylines.size();
                        allLayers[activeIdx].polylines.push_back(poly);
                        createdRefs.push_back({activeIdx, polyIdx});
                    }
                }
                if (!createdRefs.empty()) {
                    m_viewport2D->setMultiSelectedPolys(createdRefs);
                }
                emit m_viewport2D->vectorsModified();
                m_viewport2D->update();
                m_document.layers() = m_viewport2D->layers();
                m_document.markDirty();
                updateTitle();
                statusBar()->showMessage(
                    tr("Created %1 vector contour(s) on active layer.")
                        .arg(polys.size()),
                    4500);
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::reliefFromImageSourceChanged,
            this, [this](const ReliefFromImageConfig& cfg) {
                m_reliefImageCache.valid = false;
                refreshReliefFromImageContext(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::reliefFromImagePreviewRequested,
            this, [this](const ReliefFromImageConfig& cfg) {
                updateReliefFromImagePreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::reliefFromImageApplyRequested,
            this, [this](const ReliefFromImageConfig& cfg) {
                applyReliefFromImage(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::reliefFromImageCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::ReliefFromImage) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::smoothReliefPreviewRequested,
            this, [this](const SmoothReliefConfig& cfg) {
                updateSmoothReliefPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::smoothReliefApplyRequested,
            this, [this](const SmoothReliefConfig& cfg) {
                applySmoothRelief(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::smoothReliefCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::SmoothRelief) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::shapeEditorPreviewRequested,
            this, [this](const ShapeEditorConfig& cfg) {
                updateShapeEditorPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::shapeEditorApplyRequested,
            this, [this](const ShapeEditorConfig& cfg) {
                applyShapeEditor(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::shapeEditorCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::ShapeEditor) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::extrudeSelectRoleRequested,
            this, [this](int role) {
                if (!m_viewport2D || !m_toolSettingsDock) return;
                const auto sel = m_viewport2D->getSelectedPolylines();
                if (sel.empty()) {
                    statusBar()->showMessage(tr("Select vector(s) on the 2D canvas first."), 3000);
                    return;
                }
                if (role == 0) {
                    m_toolSettingsDock->setExtrudeDriveCurves(sel);
                } else {
                    if (sel.size() != 1 || sel[0].isClosed() || sel[0].pointCount() < 2) {
                        statusBar()->showMessage(tr("Select a single OPEN vector for profile/modulation."), 3500);
                        return;
                    }
                    if (role == 1) m_toolSettingsDock->setExtrudeStartProfile(sel[0]);
                    else if (role == 2) m_toolSettingsDock->setExtrudeEndProfile(sel[0]);
                    else if (role == 3) m_toolSettingsDock->setExtrudeZModulation(sel[0]);
                }
                updateExtrudeReliefPreview(m_toolSettingsDock->extrudeReliefConfig());
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::extrudePreviewRequested,
            this, [this](const ExtrudeReliefConfig& cfg) {
                updateExtrudeReliefPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::extrudeApplyRequested,
            this, [this](const ExtrudeReliefConfig& cfg) {
                applyExtrudeRelief(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::extrudeCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::ExtrudeRelief) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    if (m_viewport2D) m_viewport2D->setDirectionalToolsOverlay(false);
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::twoRailSelectRoleRequested,
            this, [this](int role) {
                if (!m_viewport2D || !m_toolSettingsDock) return;
                const auto sel = m_viewport2D->getSelectedPolylines();
                if (sel.empty()) {
                    statusBar()->showMessage(tr("Select vector(s) on the 2D canvas first."), 3000);
                    return;
                }
                if (role == 0 || role == 1) {
                    if (sel.size() != 1 || sel[0].pointCount() < 2) {
                        statusBar()->showMessage(tr("Select a single vector for each Drive Rail."), 3500);
                        return;
                    }
                    if (role == 0) m_toolSettingsDock->setTwoRail1(sel[0]);
                    else m_toolSettingsDock->setTwoRail2(sel[0]);
                } else if (role == 2) {
                    int added = 0;
                    for (const auto& p : sel) {
                        if (m_toolSettingsDock->addTwoRailCrossSection(p)) ++added;
                    }
                    if (added == 0) {
                        statusBar()->showMessage(tr("Cross-sections must be OPEN vectors (2+ nodes)."), 3500);
                        return;
                    }
                }
                updateTwoRailSweepPreview(m_toolSettingsDock->twoRailSweepConfig());
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::twoRailPreviewRequested,
            this, [this](const TwoRailSweepUiConfig& cfg) {
                updateTwoRailSweepPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::twoRailApplyRequested,
            this, [this](const TwoRailSweepUiConfig& cfg) {
                applyTwoRailSweep(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::twoRailCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::TwoRailSweep) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    if (m_viewport2D) m_viewport2D->setDirectionalToolsOverlay(false);
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::spinTurnSelectProfileRequested,
            this, [this]() {
                if (!m_viewport2D || !m_toolSettingsDock) return;
                const auto sel = m_viewport2D->getSelectedPolylines();
                if (sel.size() != 1 || sel[0].isClosed() || sel[0].pointCount() < 2) {
                    statusBar()->showMessage(tr("Select a single OPEN profile vector on the 2D canvas."), 3500);
                    return;
                }
                m_toolSettingsDock->setSpinTurnProfile(sel[0]);
                updateSpinTurnPreview(m_toolSettingsDock->spinTurnConfig());
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::spinTurnPreviewRequested,
            this, [this](const SpinTurnUiConfig& cfg) {
                updateSpinTurnPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::spinTurnApplyRequested,
            this, [this](const SpinTurnUiConfig& cfg) {
                applySpinTurn(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::spinTurnCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::SpinTurn) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    if (m_viewport2D) m_viewport2D->setDirectionalToolsOverlay(false);
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::weaveSelectRibbonsRequested,
            this, [this]() {
                if (!m_viewport2D || !m_toolSettingsDock) return;
                const auto sel = m_viewport2D->getSelectedPolylines();
                if (sel.empty()) {
                    statusBar()->showMessage(tr("Select ribbon vector(s) on the 2D canvas first."), 3000);
                    return;
                }
                m_toolSettingsDock->setWeaveRibbons(sel);
                updateWeaveReliefPreview(m_toolSettingsDock->weaveReliefConfig());
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::weavePreviewRequested,
            this, [this](const WeaveReliefUiConfig& cfg) {
                updateWeaveReliefPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::weaveApplyRequested,
            this, [this](const WeaveReliefUiConfig& cfg) {
                applyWeaveRelief(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::weaveCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::WeaveRelief) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    if (m_viewport2D) m_viewport2D->setDirectionalToolsOverlay(false);
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::texturePreviewRequested,
            this, [this](const TextureReliefUiConfig& cfg) {
                updateTextureReliefPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::textureApplyRequested,
            this, [this](const TextureReliefUiConfig& cfg) {
                applyTextureRelief(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::textureCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::TextureRelief) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::offsetReliefPreviewRequested,
            this, [this](const OffsetReliefUiConfig& cfg) {
                updateOffsetReliefPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::offsetReliefApplyRequested,
            this, [this](const OffsetReliefUiConfig& cfg) {
                applyOffsetRelief(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::offsetReliefCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::OffsetRelief) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::embossReliefPreviewRequested,
            this, [this](const EmbossReliefUiConfig& cfg) {
                updateEmbossReliefPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::embossReliefApplyRequested,
            this, [this](const EmbossReliefUiConfig& cfg) {
                applyEmbossRelief(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::embossReliefCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::EmbossRelief) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::scaleReliefPreviewRequested,
            this, [this](const ScaleReliefUiConfig& cfg) {
                updateScaleReliefPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::scaleReliefApplyRequested,
            this, [this](const ScaleReliefUiConfig& cfg) {
                applyScaleRelief(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::scaleReliefCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::ScaleRelief) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::zeroReliefPreviewRequested,
            this, [this](const ZeroReliefUiConfig& cfg) {
                updateZeroReliefPreview(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::zeroReliefApplyRequested,
            this, [this](const ZeroReliefUiConfig& cfg) {
                applyZeroRelief(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::zeroReliefCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::ZeroRelief) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    cancelActiveReliefPreview();
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::sculptConfigChanged,
            this, [this](const SculptUiConfig& cfg) {
                if (m_viewport3D) {
                    const double innerRatio = (cfg.brush.falloff == relief::FalloffType::Flat)
                        ? 0.90
                        : std::clamp(0.25 + 0.55 * cfg.brush.strength, 0.25, 0.85);
                    m_viewport3D->setSculptBrushVisual(cfg.brush.radius, innerRatio);
                    m_viewport3D->setSculptVisualMaxDim(cfg.visualMaxDim);
                }
                refreshSculptClipMask();
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::sculptResetBaselineRequested,
            this, [this]() {
                if (m_sculptSession) {
                    m_sculptSession->resetBaseline();
                    m_sculptSessionBaseline = m_sculptSession->baseline();
                    statusBar()->showMessage(tr("Sculpting baseline updated for Eraser brush."), 2500);
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::sculptMaterialChanged,
            this, [this](int materialPreset) {
                if (m_viewport3D) {
                    m_viewport3D->setMaterialPreset(
                        static_cast<MaterialPreset>(std::clamp(materialPreset, 0, 4)));
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::sculptCloseRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::Sculpting) {
                    dismissActiveToolPanelToAssistant(true);
                } else {
                    endSculptSession();
                }
            });

    connect(m_viewport3D, &Viewport3D::sculptStrokeStarted,
            this, &MainWindow::startSculptStroke);
    connect(m_viewport3D, &Viewport3D::sculptStrokeMoved,
            this, &MainWindow::moveSculptStroke);
    connect(m_viewport3D, &Viewport3D::sculptStrokeEnded,
            this, &MainWindow::finishSculptStroke);
    connect(m_viewport3D, &Viewport3D::sculptBrushRadiusDeltaRequested,
            this, [this](int steps) {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::Sculpting) {
                    m_toolSettingsDock->adjustSculptBrushRadius(steps);
                }
            });

    connect(m_toolSettingsDock, &ToolSettingsDock::halftoneSourceOrParamsChanged,
            this, [this](const HalftoneConfig& cfg) {
                const bool previewOn = m_viewport2D && m_viewport2D->isHalftonePreviewActive();
                updateHalftonePreviewAndEstimate(cfg, previewOn);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::halftonePreviewRequested,
            this, [this](const HalftoneConfig& cfg, bool previewEnabled) {
                if (!m_viewport2D) return;
                if (!previewEnabled) {
                    m_viewport2D->clearInteractiveHalftonePreview();
                    return;
                }
                updateHalftonePreviewAndEstimate(cfg, true);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::halftoneExecuteRequested,
            this, [this](const HalftoneConfig& cfg) {
                executeHalftone(cfg);
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::halftoneCancelRequested,
            this, [this]() {
                if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::Halftone) {
                    dismissActiveToolPanelToAssistant(true);
                } else if (m_viewport2D) {
                    m_viewport2D->clearInteractiveHalftonePreview();
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::panelEscapeDismissRequested,
            this, [this]() {
                dismissActiveToolPanelToAssistant(true);
            });

    connect(m_viewport2D, &Viewport2D::escapePressed, this, [this]() {
        dismissActiveToolPanelToAssistant(true);
    });
    connect(m_viewport3D, &Viewport3D::escapePressed, this, [this]() {
        dismissActiveToolPanelToAssistant(true);
    });
    connect(m_viewport2D, &Viewport2D::selectionChanged, this, [this]() {
        if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::SmoothRelief) {
            const auto closedVecs = selectedClosedVectorsForRelief();
            const bool hasRel = m_isModelOpen && m_document.hasRelief() &&
                                m_document.reliefStack().activeLayer() != nullptr;
            m_toolSettingsDock->setSmoothReliefContext(closedVecs.size(), hasRel);
            updateSmoothReliefPreview(m_toolSettingsDock->smoothReliefConfig());
        } else if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::ShapeEditor) {
            const auto closedVecs = selectedClosedVectorsForRelief();
            m_toolSettingsDock->setShapeEditorContext(closedVecs.size(), m_document.stock());
            updateShapeEditorPreview(m_toolSettingsDock->shapeEditorConfig());
        } else if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::Halftone) {
            refreshHalftoneContext(m_toolSettingsDock->halftoneConfig());
        } else if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::TextureRelief) {
            m_toolSettingsDock->setTextureContext(selectedClosedVectorsForRelief());
            updateTextureReliefPreview(m_toolSettingsDock->textureReliefConfig());
        } else if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::OffsetRelief) {
            const auto closedVecs = selectedClosedVectorsForRelief();
            auto activeLayer = m_document.reliefStack().activeLayer();
            const bool hasRel = m_isModelOpen && activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
            m_toolSettingsDock->setOffsetReliefContext(closedVecs.size(), hasRel, m_document.stock().thickness);
            if (hasRel) updateOffsetReliefPreview(m_toolSettingsDock->offsetReliefConfig());
        } else if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::EmbossRelief) {
            const auto closedVecs = selectedClosedVectorsForRelief();
            auto activeLayer = m_document.reliefStack().activeLayer();
            const bool hasRel = m_isModelOpen && activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
            m_toolSettingsDock->setEmbossReliefContext(closedVecs.size(), hasRel, m_document.stock().thickness);
            if (hasRel) updateEmbossReliefPreview(m_toolSettingsDock->embossReliefConfig());
        } else if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::ScaleRelief) {
            const auto closedVecs = selectedClosedVectorsForRelief();
            auto activeLayer = m_document.reliefStack().activeLayer();
            const bool hasRel = m_isModelOpen && activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
            const double minZ = hasRel ? static_cast<double>(activeLayer->matrix().minZ()) : 0.0;
            const double maxZ = hasRel ? static_cast<double>(activeLayer->matrix().maxZ()) : 0.0;
            m_toolSettingsDock->setScaleReliefContext(closedVecs.size(), hasRel, minZ, maxZ, m_document.stock().thickness);
            if (hasRel) updateScaleReliefPreview(m_toolSettingsDock->scaleReliefConfig());
        } else if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::ZeroRelief) {
            const auto closedVecs = selectedClosedVectorsForRelief();
            auto activeLayer = m_document.reliefStack().activeLayer();
            const bool hasRel = m_isModelOpen && activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
            m_toolSettingsDock->setZeroReliefContext(closedVecs.size(), hasRel);
            updateZeroReliefPreview(m_toolSettingsDock->zeroReliefConfig());
        } else if (m_toolSettingsDock && m_toolSettingsDock->currentPanel() == ActivePanel::Sculpting) {
            const auto closedVecs = selectedClosedVectorsForRelief();
            auto activeLayer = m_document.reliefStack().activeLayer();
            const QString layerName = activeLayer ? QString::fromStdString(activeLayer->name()) : QString();
            const int matPreset = m_viewport3D ? static_cast<int>(m_viewport3D->materialPreset()) : 3;
            m_toolSettingsDock->setSculptContext(closedVecs.size(), layerName, matPreset);
            refreshSculptClipMask();
        }
    });

    // Connect node edit actions from dock to Viewport2D
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeSmoothRequested,
            m_viewport2D, &Viewport2D::smoothSelectedNode);
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeCuspRequested,
            m_viewport2D, &Viewport2D::cuspSelectedNode);
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeLineRequested,
            m_viewport2D, &Viewport2D::lineSelectedNode);
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeSymmetricRequested,
            m_viewport2D, &Viewport2D::symmetricSelectedNode);
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeInsertRequested,
            m_viewport2D, &Viewport2D::insertNodeAtCursor);
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeDeleteRequested,
            m_viewport2D, &Viewport2D::deleteSelectedNode);
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeToggleCloseRequested,
            m_viewport2D, &Viewport2D::toggleCloseSelected);
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeCutRequested,
            m_viewport2D, &Viewport2D::cutVectorAtCursor);
    connect(m_toolSettingsDock, &ToolSettingsDock::spanRemoveRequested,
            m_viewport2D, &Viewport2D::removeSpanAtCursor);
    connect(m_toolSettingsDock, &ToolSettingsDock::spanLineRequested,
            m_viewport2D, &Viewport2D::convertSelectedSpanToLine);
    connect(m_toolSettingsDock, &ToolSettingsDock::spanArcRequested,
            m_viewport2D, &Viewport2D::convertSelectedSpanToArc);
    connect(m_toolSettingsDock, &ToolSettingsDock::spanBezierRequested,
            m_viewport2D, &Viewport2D::convertSelectedSpanToBezier);
    connect(m_toolSettingsDock, &ToolSettingsDock::nodeEditDirectionArrowsToggled,
            m_viewport2D, &Viewport2D::setShowNodeEditDirectionArrows);

    connect(m_toolSettingsDock, &ToolSettingsDock::mirrorHorizontalRequested,
            m_viewport2D, &Viewport2D::mirrorSelectedHorizontal);
    connect(m_toolSettingsDock, &ToolSettingsDock::mirrorVerticalRequested,
            m_viewport2D, &Viewport2D::mirrorSelectedVertical);
    connect(m_toolSettingsDock, &ToolSettingsDock::rotate90Requested,
            m_viewport2D, &Viewport2D::rotateSelected90);
    connect(m_toolSettingsDock, &ToolSettingsDock::deleteSelectedRequested,
            m_viewport2D, &Viewport2D::deleteSelected);
    connect(m_toolSettingsDock, &ToolSettingsDock::applyTransformRequested,
            m_viewport2D, &Viewport2D::applyNumericTransform);
    connect(m_toolSettingsDock, &ToolSettingsDock::transformPreviewRequested,
            this, [this](int anchor, double x, double y, double w, double h, double ang) {
                if (m_viewport2D) {
                    m_viewport2D->setInteractiveTransformPreview(true, anchor, x, y, w, h, ang);
                }
            });
    connect(m_toolSettingsDock, &ToolSettingsDock::clearTransformPreviewRequested,
            this, [this]() {
                if (m_viewport2D) {
                    m_viewport2D->clearInteractiveTransformPreview();
                }
            });

    // Right Dock 1: Vector Layers Dock
    m_vectorLayersDock = new VectorLayersDock(this);
    auto* titleVector = new DockTitleBarWidget(tr("Vector Layers"), m_vectorLayersDock, this);
    titleVector->setCloseButtonVisible(false);
    titleVector->setPinButtonVisible(false);
    m_vectorLayersDock->setTitleBarWidget(titleVector);
    connect(m_vectorLayersDock, &VectorLayersDock::layersModified,
            this, &MainWindow::onLayersModified);
    connect(m_vectorLayersDock, &VectorLayersDock::activeLayerChanged,
            m_viewport2D, &Viewport2D::setActiveLayerIndex);
    connect(m_viewport2D, &Viewport2D::activeLayerChanged,
            m_vectorLayersDock, &VectorLayersDock::setActiveLayerIndex);
    connect(m_vectorLayersDock, &VectorLayersDock::multiLayerSelectionToggled,
            m_viewport2D, &Viewport2D::setMultiLayerSelectionEnabled);
    m_viewport2D->setMultiLayerSelectionEnabled(m_vectorLayersDock->isMultiLayerSelectionEnabled());

    connect(m_vectorLayersDock, &VectorLayersDock::requestSelectAllOnLayer,
            this, [this](size_t layerIndex) {
                if (m_viewport2D) m_viewport2D->selectAllOnLayer(layerIndex);
            });
    connect(m_vectorLayersDock, &VectorLayersDock::requestMoveSelectedToLayer,
            this, [this](size_t layerIndex) {
                if (m_viewport2D) {
                    m_viewport2D->moveToLayer(layerIndex);
                    if (m_vectorLayersDock) m_vectorLayersDock->setLayers(m_viewport2D->layers());
                }
            });
    connect(m_vectorLayersDock, &VectorLayersDock::requestCopySelectedToLayer,
            this, [this](size_t layerIndex) {
                if (m_viewport2D) {
                    m_viewport2D->copyToLayer(layerIndex);
                    if (m_vectorLayersDock) m_vectorLayersDock->setLayers(m_viewport2D->layers());
                }
            });

    connect(m_viewport2D, &Viewport2D::vectorDoctorRequested,
            this, [this]{ onRunVectorDoctor(); });

    // Right Dock 2: Relief Layers Tree Dock (Canonical CAD/CAM 3D Relief Structure)
    m_reliefLayersDock = new ReliefLayersDock(this);
    auto* titleRelief = new DockTitleBarWidget(tr("Relief Layers"), m_reliefLayersDock, this);
    titleRelief->setCloseButtonVisible(false);
    titleRelief->setPinButtonVisible(false);
    m_reliefLayersDock->setTitleBarWidget(titleRelief);
    m_reliefLayersDock->setDocument(&m_document);

    connect(m_reliefLayersDock, &ReliefLayersDock::reliefModified, this, [this] {
        syncReliefToViewport();
        updateTitle();
    });
    connect(m_reliefLayersDock, &ReliefLayersDock::activeSideChanged, this, [this](relief::ReliefSide side) {
        m_document.reliefStack().setActiveSide(side);
        syncReliefToViewport();
    });
    connect(m_reliefLayersDock, &ReliefLayersDock::activeLayerChanged, this, [this](size_t) {
        syncReliefToViewport();
    });

    // Right Dock 2b: Bitmap Layers Dock (3rd right tab)
    m_bitmapLayersDock = new BitmapLayersDock(this);
    auto* titleBitmap = new DockTitleBarWidget(tr("Bitmap Layers"), m_bitmapLayersDock, this);
    titleBitmap->setCloseButtonVisible(false);
    titleBitmap->setPinButtonVisible(false);
    m_bitmapLayersDock->setTitleBarWidget(titleBitmap);

    connect(m_bitmapLayersDock, &BitmapLayersDock::importBitmapRequested,
            this, &MainWindow::onImportBitmapImage);
    connect(m_bitmapLayersDock, &BitmapLayersDock::pasteBitmapRequested,
            this, &MainWindow::onPasteBitmapFromClipboard);
    connect(m_bitmapLayersDock, &BitmapLayersDock::aboutToModifyLayers,
            this, [this](const QString& desc) { pushBitmapUndo(desc); });
    connect(m_bitmapLayersDock, &BitmapLayersDock::layersModified,
            this, [this](const std::vector<core::BitmapLayer>& layers, size_t activeIdx) {
                m_vectorizeCache.valid = false;
                m_reliefImageCache.valid = false;
                m_document.setBitmapLayers(layers);
                m_document.setActiveBitmapLayerIndex(activeIdx);
                if (m_viewport2D) {
                    m_viewport2D->setBitmapLayers(m_document.bitmapLayers(), m_document.activeBitmapLayerIndex());
                    bool anyUnlocked = false;
                    for (const auto& l : layers) {
                        if (!l.locked) {
                            anyUnlocked = true;
                            break;
                        }
                    }
                    if (anyUnlocked && m_viewport2D->currentTool() != CanvasTool::TransformBitmap) {
                        onToolTriggered(CanvasTool::TransformBitmap);
                    } else if (!anyUnlocked && m_viewport2D->currentTool() == CanvasTool::TransformBitmap) {
                        onToolTriggered(CanvasTool::Select);
                    }
                }
                updateTitle();
            });
    connect(m_bitmapLayersDock, &BitmapLayersDock::activeLayerChanged,
            this, [this](size_t activeIdx) {
                m_vectorizeCache.valid = false;
                m_reliefImageCache.valid = false;
                m_document.setActiveBitmapLayerIndex(activeIdx);
                if (m_viewport2D) {
                    m_viewport2D->setBitmapLayers(m_document.bitmapLayers(), m_document.activeBitmapLayerIndex());
                }
            });
    connect(m_bitmapLayersDock, &BitmapLayersDock::fitToModelRequested,
            this, [this]() {
                if (m_viewport2D) m_viewport2D->fitActiveBitmapToModel(true);
            });
    connect(m_bitmapLayersDock, &BitmapLayersDock::centerInModelRequested,
            this, [this]() {
                if (m_viewport2D) m_viewport2D->centerActiveBitmapInModel();
            });
    connect(m_bitmapLayersDock, &BitmapLayersDock::vectorizeRequested,
            this, &MainWindow::onBitmapToVectorRequested);
    connect(m_bitmapLayersDock, &BitmapLayersDock::bitmapToReliefRequested,
            this, &MainWindow::onBitmapToReliefRequested);
    connect(m_bitmapLayersDock, &BitmapLayersDock::halftoneRequested,
            this, [this]() { onHalftoneRequested(false); });

    // Right Dock 3: Toolpaths Tree
    m_toolpathDock = new ToolpathDock(this);
    auto* titleToolpaths = new DockTitleBarWidget(tr("Toolpaths"), m_toolpathDock, this);
    titleToolpaths->setCloseButtonVisible(false);
    titleToolpaths->setPinButtonVisible(false);
    m_toolpathDock->setTitleBarWidget(titleToolpaths);

    connect(m_toolpathDock, &ToolpathDock::toolpathVisibilityChanged,
            this, &MainWindow::onToolpathVisibilityChanged);
    connect(m_toolpathDock, &ToolpathDock::toolpathsUpdated,
            this, [this](const auto& tps) {
                m_document.setToolpaths(tps);
                if (m_viewport2D) m_viewport2D->setToolpaths(tps);
                if (m_viewport3D) m_viewport3D->setToolpaths(tps);
                syncSaveToolpathsDialog();
            });
    connect(m_toolpathDock, &ToolpathDock::toolpathDeleted,
            this, &MainWindow::onToolpathDeleted);
    connect(m_toolpathDock, &ToolpathDock::toolpathsReordered,
            this, &MainWindow::onToolpathsReordered);
    connect(m_toolpathDock, &ToolpathDock::toolpathSelectionChanged,
            this, [this](int id) {
                if (m_viewport2D) {
                    m_viewport2D->setSelectedToolpath(id);
                }
                if (m_viewport3D) {
                    m_viewport3D->setSelectedToolpath(id);
                }
                if (auto opt = m_document.getToolpathById(id); opt && opt->isLegacyReference) {
                    if (!opt->sourceVectorRefs.empty()) {
                        applyLinkedVectorSelection(opt->sourceVectorRefs, false);
                    } else if (m_viewport2D) {
                        m_viewport2D->clearSelection();
                        m_viewport2D->update();
                    }
                    if (m_legacyInfoDialog && m_legacyInfoDialog->isVisible()) {
                        m_legacyInfoDialog->setToolpath(*opt, m_document);
                    }
                }
            });
    connect(m_toolpathDock, &ToolpathDock::selectLegacyVectorsRequested,
            this, [this](int id) {
                if (auto opt = m_document.getToolpathById(id); opt && opt->isLegacyReference) {
                    selectVectorRefsInViewport(opt->sourceVectorRefs);
                }
            });
    connect(m_toolpathDock, &ToolpathDock::saveToolpathsRequested,
            this, &MainWindow::onSaveToolpathsRequested);
    connect(m_toolpathDock, &ToolpathDock::toolpathSummaryRequested,
            this, &MainWindow::onToolpathSummaryRequested);
    connect(m_toolpathDock, &ToolpathDock::createToolpathRequested,
            this, [this]() { showProfileToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::recalculateToolpathRequested,
            this, &MainWindow::onRecalculateSelectedToolpath);
    connect(m_toolpathDock, &ToolpathDock::toolpathDoubleClicked,
            this, &MainWindow::onEditToolpath);
    connect(m_toolpathDock, &ToolpathDock::simulateToolpathRequested,
            this, [this](int id, bool animated) {
                if (m_toolpathDock) m_toolpathDock->setSelectedToolpathId(id);
                onSimulateToolpath(animated);
            });
    connect(m_toolpathDock, &ToolpathDock::createProfileRequested,
            this, [this]() { showProfileToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::createPocketRequested,
            this, [this]() { showPocketToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::createDrillRequested,
            this, [this]() { showDrillingToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::createVCarveRequested,
            this, [this]() { showVCarveToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::toolDatabaseRequested,
            this, &MainWindow::onToolDatabaseRequested);
    connect(m_toolpathDock, &ToolpathDock::saveTemplateRequested,
            this, &MainWindow::onSaveToolpathsTemplate);
    connect(m_toolpathDock, &ToolpathDock::loadTemplateRequested,
            this, &MainWindow::onLoadToolpathTemplate);
    connect(m_toolpathDock, &ToolpathDock::createRoughingRequested,
            this, [this]() { showZLevelRoughingToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::createRaster3DRequested,
            this, [this]() { showReliefToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::createFeatureMachiningRequested,
            this, [this]() { showFeatureMachiningToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::createRoundoverRequested,
            this, [this]() { showRoundoverToolpathPanel(0); });
    connect(m_toolpathDock, &ToolpathDock::simulateSelectedRequested,
            this, [this]() { onSimulateToolpath(true); });
    connect(m_toolpathDock, &ToolpathDock::simulateSelectionRequested,
            this, &MainWindow::onSimulateSelectToolpaths);
    connect(m_toolpathDock, &ToolpathDock::simulateFastRequested,
            this, [this]() { onSimulateToolpath(false); });
    connect(m_toolpathDock, &ToolpathDock::simulateAllRequested,
            this, &MainWindow::onSimulateAllToolpaths);
    connect(m_toolpathDock, &ToolpathDock::resetSimulationRequested,
            this, &MainWindow::onResetSimulation);
    connect(m_toolpathDock, &ToolpathDock::deleteSimulationRequested,
            this, &MainWindow::onDeleteSimulation);
    connect(m_toolpathDock, &ToolpathDock::materialSetupRequested,
            this, &MainWindow::onMaterialSetupRequested);

    if (m_viewport3D) {
        auto syncToggleAction = [](QAction* act, bool visible) {
            if (act && act->isChecked() != visible) {
                QSignalBlocker blocker(act);
                act->setChecked(visible);
            }
        };
        connect(m_viewport3D, &Viewport3D::zeroPlaneVisibilityChanged, this, [this, syncToggleAction](bool visible) {
            syncToggleAction(m_actShowZeroPlaneMenu, visible);
            syncToggleAction(m_actZeroPlane3D, visible);
        });
        connect(m_viewport3D, &Viewport3D::stockBlockVisibilityChanged, this, [this, syncToggleAction](bool visible) {
            syncToggleAction(m_actShowStockBlockMenu, visible);
            syncToggleAction(m_actStockBlock, visible);
        });
        connect(m_viewport3D, &Viewport3D::vectorsVisibilityChanged, this, [this, syncToggleAction](bool visible) {
            syncToggleAction(m_actShowVectors3DMenu, visible);
            syncToggleAction(m_actVectors3D, visible);
        });
        connect(m_viewport3D, &Viewport3D::originAxesVisibilityChanged, this, [this, syncToggleAction](bool visible) {
            syncToggleAction(m_actShowOrigin3DMenu, visible);
            syncToggleAction(m_actOrigin3D, visible);
        });
        connect(m_viewport3D, &Viewport3D::toolpathsVisibilityChanged, this, [this, syncToggleAction](bool visible) {
            syncToggleAction(m_actShowToolpathsMenu, visible);
        });
    }

    // =======================================================================
    // Native QSplitter Architecture (100% Qt Widgets - Push Physics & Dock Independence)
    // =======================================================================

    // 1. Left Primary Tabs (Assistant / Tool Settings / Toolpaths)
    m_leftPrimaryTabs = new QTabWidget(this);
    m_leftPrimaryTabs->setObjectName(QStringLiteral("leftPrimaryTabs"));
    m_leftPrimaryTabs->setTabPosition(QTabWidget::South);
    m_leftPrimaryTabs->setMovable(true);
    m_leftPrimaryTabs->addTab(m_assistantDock, tr("Assistant"));
    m_leftPrimaryTabs->addTab(m_toolSettingsDock, tr("Tool Settings"));
    m_leftPrimaryTabs->addTab(m_toolpathDock, tr("Toolpaths"));

    connect(m_toolSettingsDock, &ToolSettingsDock::panelActivated, this, [this] {
        if (m_leftPrimaryTabs) {
            m_leftPrimaryTabs->setCurrentWidget(m_toolSettingsDock);
        }
    });

    // 2. Left Splitter (Primary Tabs + 2D Profile Toolpath Settings Dock)
    m_leftSplitter = new QSplitter(Qt::Horizontal, this);
    m_leftSplitter->setObjectName(QStringLiteral("leftSplitter"));
    m_leftSplitter->setHandleWidth(4);
    m_leftSplitter->addWidget(m_leftPrimaryTabs);
    m_leftSplitter->addWidget(m_toolpathSettingsDock);
    m_leftSplitter->setCollapsible(0, false);
    m_leftSplitter->setCollapsible(1, false);

    // 3. Right Tabs (Vector Layers, Relief Layers, Bitmap Layers)
    m_rightTabs = new QTabWidget(this);
    m_rightTabs->setObjectName(QStringLiteral("rightTabs"));
    m_rightTabs->setTabPosition(QTabWidget::South);
    m_rightTabs->setMovable(true);
    m_rightTabs->addTab(m_vectorLayersDock, tr("Vector Layers"));
    if (m_reliefLayersDock) {
        m_rightTabs->addTab(m_reliefLayersDock, tr("Relief Layers"));
    }
    if (m_bitmapLayersDock) {
        m_rightTabs->addTab(m_bitmapLayersDock, tr("Bitmap Layers"));
    }

    // Restore persistent tab ordering for left and right tab widgets
    {
        QSettings tabSettings = core::AppSettings::createSettings();
        if (tabSettings.contains(QStringLiteral("leftTabsOrder"))) {
            applyTabWidgetOrder(m_leftPrimaryTabs, tabSettings.value(QStringLiteral("leftTabsOrder")).toStringList());
        }
        if (tabSettings.contains(QStringLiteral("rightTabsOrder"))) {
            applyTabWidgetOrder(m_rightTabs, tabSettings.value(QStringLiteral("rightTabsOrder")).toStringList());
        }
    }

    // 4. Main Workspace Splitter [ Left Splitter | Center View Stack | Right Tabs ]
    m_workspaceSplitter = new QSplitter(Qt::Horizontal, m_workspaceContainer);
    m_workspaceSplitter->setObjectName(QStringLiteral("workspaceSplitter"));
    m_workspaceSplitter->setHandleWidth(4);
    m_workspaceSplitter->addWidget(m_leftSplitter);
    m_workspaceSplitter->addWidget(m_centralViewContainer);
    m_workspaceSplitter->addWidget(m_rightTabs);

    m_workspaceSplitter->setCollapsible(0, false);
    m_workspaceSplitter->setCollapsible(1, false);
    m_workspaceSplitter->setCollapsible(2, false);

    m_workspaceSplitter->setStretchFactor(0, 0);
    m_workspaceSplitter->setStretchFactor(1, 1);
    m_workspaceSplitter->setStretchFactor(2, 0);

    auto* wsLayout = static_cast<QVBoxLayout*>(m_workspaceContainer->layout());
    if (wsLayout) {
        wsLayout->addWidget(m_workspaceSplitter, 1);
    }

    // Default sizes:
    m_leftSplitter->setSizes({m_savedAssistantWidth, 0});
    m_workspaceSplitter->setSizes({m_savedAssistantWidth, 800, m_savedRightWidth});

    // Pushing physics: dragging separator between Assistant and Usinagem pushes Usinagem into Canvas
    connect(m_leftSplitter, &QSplitter::splitterMoved, this, [this](int pos, int index) {
        if (index == 1 && m_toolpathSettingsDock && m_toolpathSettingsDock->isVisible()) {
            int newAssistantW = std::max(120, pos);
            m_savedAssistantWidth = newAssistantW;
            int toolpathW = m_savedToolpathWidth > 150 ? m_savedToolpathWidth : 300;
            int newTotalLeft = newAssistantW + toolpathW;

            int currentCanvasW = m_centralViewContainer ? m_centralViewContainer->width() : 600;
            int delta = newTotalLeft - m_leftSplitter->width();
            int currentRightW = m_rightTabs ? m_rightTabs->width() : m_savedRightWidth;
            if (currentCanvasW - delta >= 100) {
                m_workspaceSplitter->setSizes({newTotalLeft, currentCanvasW - delta, currentRightW});
                m_leftSplitter->setSizes({newAssistantW, toolpathW});
            }
        }
    });

    // Workspace splitter movement: resize Usinagem against canvas or adjust Assistant width
    connect(m_workspaceSplitter, &QSplitter::splitterMoved, this, [this](int pos, int index) {
        if (index == 1) {
            if (m_toolpathSettingsDock && m_toolpathSettingsDock->isVisible()) {
                int newToolpathW = pos - m_savedAssistantWidth;
                if (newToolpathW >= 150) {
                    m_savedToolpathWidth = newToolpathW;
                    m_leftSplitter->setSizes({m_savedAssistantWidth, newToolpathW});
                }
            } else {
                if (pos >= 120) {
                    m_savedAssistantWidth = pos;
                }
            }
        } else if (index == 2) {
            if (m_rightTabs && m_rightTabs->width() >= 100) {
                m_savedRightWidth = m_rightTabs->width();
            }
        }
    });
}

void MainWindow::createStatusBar() {
    m_statusModeLabel = new QLabel(this);
    m_statusModeLabel->setObjectName(QStringLiteral("statusModeLabel"));
    m_statusModeLabel->setText(tr("<span style='color: #71717A; font-weight: 500;'>MODE:</span> <span style='color: #D97724; font-weight: bold;'>SELECT (Esc)</span>"));

    m_statusCoordLabel = new QLabel(tr("X: 0.000 mm   Y: 0.000 mm"), this);
    m_statusCoordLabel->setObjectName(QStringLiteral("statusCoordLabel"));
    m_statusSelectionLabel = new QLabel(tr("W: 0.00 mm   H: 0.00 mm | X: 0.00 mm   Y: 0.00 mm"), this);
    m_statusSelectionLabel->setObjectName(QStringLiteral("statusSelectionLabel"));

    m_btnSnap = new QPushButton(this);
    m_btnSnap->setObjectName(QStringLiteral("btnSnap"));
    m_btnSnap->setCheckable(true);
    m_btnSnap->setChecked(true);
    updateSnapUI(true);
    connect(m_btnSnap, &QPushButton::toggled, m_viewport2D, &Viewport2D::setSnapEnabled);
    connect(m_viewport2D, &Viewport2D::snapToggled, this, &MainWindow::updateSnapUI);

    statusBar()->addWidget(m_statusModeLabel);
    statusBar()->addWidget(m_statusCoordLabel);

    m_statusProgressContainer = new QWidget(this);
    auto* progLayout = new QHBoxLayout(m_statusProgressContainer);
    progLayout->setContentsMargins(4, 0, 4, 0);
    progLayout->setSpacing(6);

    m_statusProgressLabel = new QLabel(this);
    m_statusProgressLabel->setStyleSheet(QStringLiteral("color: #FF8C00; font-weight: bold; font-size: 11px;"));

    m_statusProgressBar = new QProgressBar(this);
    m_statusProgressBar->setRange(0, 100);
    m_statusProgressBar->setTextVisible(true);
    m_statusProgressBar->setFixedHeight(16);
    m_statusProgressBar->setFixedWidth(130);
    m_statusProgressBar->setStyleSheet(QStringLiteral(
        "QProgressBar { border: 1px solid #444; border-radius: 2px; text-align: center; color: #fff; background-color: #2b2b2b; font-size: 10px; font-weight: bold; }"
        "QProgressBar::chunk { background-color: #FF8C00; border-radius: 2px; }"
    ));

    progLayout->addWidget(m_statusProgressLabel);
    progLayout->addWidget(m_statusProgressBar);

    m_btnCancelProgress = new QToolButton(this);
    m_btnCancelProgress->setText(QStringLiteral("✕"));
    m_btnCancelProgress->setToolTip(tr("Cancel calculation"));
    m_btnCancelProgress->setFixedSize(16, 16);
    m_btnCancelProgress->setCursor(Qt::PointingHandCursor);
    m_btnCancelProgress->setStyleSheet(QStringLiteral(
        "QToolButton { background-color: #3b1818; color: #ff6666; border: 1px solid #662222; border-radius: 2px; font-weight: bold; font-size: 10px; padding: 0px; margin: 0px; }"
        "QToolButton:hover { background-color: #662222; color: #ffffff; border-color: #ff4444; }"
        "QToolButton:pressed { background-color: #882222; }"
    ));
    connect(m_btnCancelProgress, &QToolButton::clicked, this, [this]() {
        m_cancelCalculationRequested = true;
    });
    progLayout->addWidget(m_btnCancelProgress);

    m_statusProgressContainer->hide();
    statusBar()->addPermanentWidget(m_statusProgressContainer);

    statusBar()->addPermanentWidget(m_btnSnap);
    statusBar()->addPermanentWidget(m_statusSelectionLabel);
    updateCoordinates(0.0, 0.0);
}

void MainWindow::showProgress(const QString& msg, int percent, bool allowCancel, bool excludeUserInput) {
    if (m_statusProgressContainer) {
        if (!m_statusProgressContainer->isVisible()) {
            m_statusProgressContainer->show();
        }
        if (m_btnCancelProgress) {
            m_btnCancelProgress->setVisible(allowCancel);
        }
        if (m_statusProgressLabel) {
            m_statusProgressLabel->setText(msg);
        }
        if (m_statusProgressBar) {
            if (percent >= 0) {
                m_statusProgressBar->setRange(0, 100);
                m_statusProgressBar->setValue(std::clamp(percent, 0, 100));
                m_statusProgressBar->setFormat(QStringLiteral("%p%"));
            } else {
                m_statusProgressBar->setRange(0, 0);
                m_statusProgressBar->setFormat(QStringLiteral("Working..."));
            }
        }
    }
    QApplication::processEvents(excludeUserInput ? QEventLoop::ExcludeUserInputEvents : QEventLoop::AllEvents);
}

void MainWindow::hideProgress(const QString& msg) {
    m_cancelCalculationRequested = false;
    if (m_btnCancelProgress) {
        m_btnCancelProgress->setVisible(true);
    }
    if (m_statusProgressContainer) {
        m_statusProgressContainer->hide();
    }
    if (!msg.isEmpty()) {
        statusBar()->showMessage(msg, 4000);
    } else {
        statusBar()->clearMessage();
    }
    QApplication::processEvents();
}

void MainWindow::updateSnapUI(bool enabled) {
    const QString snapKey = core::AppSettings::instance().resolvedShortcut(QStringLiteral("view.snap")).toString(QKeySequence::NativeText);
    const QString keyTag = snapKey.isEmpty() ? QString() : QStringLiteral(" [%1]").arg(snapKey);
    if (m_btnSnap) {
        const QSignalBlocker blocker(m_btnSnap);
        m_btnSnap->setChecked(enabled);
        m_btnSnap->setText(enabled
            ? tr("SNAP ● ON%1").arg(keyTag)
            : tr("SNAP ○ OFF%1").arg(keyTag));
    }
    if (m_actSnapToggle) {
        const QSignalBlocker blocker(m_actSnapToggle);
        m_actSnapToggle->setChecked(enabled);
    }
    if (m_actSnap2D) {
        const QSignalBlocker blocker(m_actSnap2D);
        m_actSnap2D->setChecked(enabled);
    }
}

void MainWindow::updateTitle() {
    if (!m_isModelOpen) {
        setWindowTitle(tr("DegMill — Start Screen"));
        return;
    }

    QString title = m_document.displayName();
    if (m_document.isDirty()) title.prepend(QStringLiteral("* "));
    title += QStringLiteral(" — DegMill");
    setWindowTitle(title);
}

bool MainWindow::maybeSave() {
    return m_fileController->maybeSave();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (maybeSave()) {
        QSettings settings = core::AppSettings::createSettings();
        settings.setValue(QStringLiteral("mainWindowGeometry"), saveGeometry());
        if (m_isModelOpen) {
            settings.setValue(QStringLiteral("savedAssistantWidth"), m_savedAssistantWidth);
            settings.setValue(QStringLiteral("savedToolpathWidth"), m_savedToolpathWidth);
            settings.setValue(QStringLiteral("savedRightWidth"), m_savedRightWidth);
            if (m_workspaceSplitter) {
                settings.setValue(QStringLiteral("workspaceSplitterState"), m_workspaceSplitter->saveState());
            }
            if (m_leftSplitter) {
                settings.setValue(QStringLiteral("leftSplitterState"), m_leftSplitter->saveState());
            }
        }
        if (m_leftPrimaryTabs) {
            QStringList leftOrder;
            for (int i = 0; i < m_leftPrimaryTabs->count(); ++i) {
                leftOrder << m_leftPrimaryTabs->tabText(i);
            }
            settings.setValue(QStringLiteral("leftTabsOrder"), leftOrder);
        }
        if (m_rightTabs) {
            QStringList rightOrder;
            for (int i = 0; i < m_rightTabs->count(); ++i) {
                rightOrder << m_rightTabs->tabText(i);
            }
            settings.setValue(QStringLiteral("rightTabsOrder"), rightOrder);
        }
        settings.setValue(QStringLiteral("viewLayout"), static_cast<int>(m_viewLayout));
        clearRecoveryDraft();
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::onCloseModel() {
    if (!maybeSave()) return;
    endSculptSession();
    onDeleteSimulation();
    clearRecoveryDraft();
    switchToStartView();
}

void MainWindow::applyStockMaterialSync(const core::StockMaterial& stock, bool markDocDirty) {
    if (markDocDirty) {
        m_document.setStock(stock);
    } else {
        m_document.stock() = stock;
    }
    if (m_assistantDock) {
        m_assistantDock->updateModelInfo(stock);
    }
    if (m_toolSettingsDock) {
        m_toolSettingsDock->setModelDimensions(stock.width, stock.height);
    }
    if (m_toolpathSettingsDock) {
        m_toolpathSettingsDock->setStockMaterial(stock);
    }
    if (m_canvasContainer) {
        m_canvasContainer->updateRulerTransforms();
    }
    if (m_viewport3D) {
        m_viewport3D->setStockMaterial(stock);
    }
    if (m_viewport2D) {
        m_viewport2D->update();
    }
    if (m_activePaste3DDialog) {
        m_activePaste3DDialog->setStockMaterial(stock);
    }
    updateTitle();
}

void MainWindow::syncDocumentToViewport(bool clearUndo) {
    m_viewport2D->setStockMaterial(m_document.stock());
    if (m_viewport2D) {
        m_viewport2D->setToolpaths(m_document.toolpaths());
    }
    if (m_viewport3D) {
        m_viewport3D->setStockMaterial(m_document.stock());
        m_viewport3D->setVectorLayers(m_document.layers());
        m_viewport3D->setToolpaths(m_document.toolpaths());
        syncReliefToViewport();
    }
    m_viewport2D->setLayers(m_document.layers(), clearUndo);
    m_viewport2D->setBitmapLayers(m_document.bitmapLayers(), m_document.activeBitmapLayerIndex());
    m_canvasContainer->updateRulerTransforms();
    m_assistantDock->updateModelInfo(m_document.stock());
    m_vectorLayersDock->setLayers(m_viewport2D->layers());
    if (m_reliefLayersDock) {
        m_reliefLayersDock->refresh();
    }
    if (m_bitmapLayersDock) {
        m_bitmapLayersDock->setLayers(m_document.bitmapLayers(), m_document.activeBitmapLayerIndex());
    }
    if (m_toolpathDock) {
        m_toolpathDock->setToolpaths(m_document.toolpaths());
    }
    if (m_toolpathSettingsDock) {
        m_toolpathSettingsDock->setStockMaterial(m_document.stock());
    }
    if (m_toolSettingsDock) {
        m_toolSettingsDock->setModelDimensions(m_document.stock().width, m_document.stock().height);
    }
    if (m_activePaste3DDialog) {
        m_activePaste3DDialog->setStockMaterial(m_document.stock());
    }
    m_viewport2D->zoomToFit();
    updateCoordinates(0.0, 0.0);
    updateTitle();
}

void MainWindow::onToolTriggered(CanvasTool tool) {
    if (m_viewport2D && m_viewport2D->currentTool() != tool) {
        m_viewport2D->setCanvasTool(tool);
    }
    updateContextToolBar(tool);

    if (m_statusModeLabel) {
        QString modeText;
        switch (tool) {
            case CanvasTool::NodeEdit:          modeText = tr("NODE EDITING (N)"); break;
            case CanvasTool::Transform:         modeText = tr("TRANSFORM (T)"); break;
            case CanvasTool::TransformBitmap:   modeText = tr("REALIGN BITMAP (Esc)"); break;
            case CanvasTool::Select:            modeText = tr("SELECT (Esc)"); break;
            case CanvasTool::DrawSingleLine:    modeText = tr("SINGLE LINE"); break;
            case CanvasTool::DrawLine:          modeText = tr("POLYLINE"); break;
            case CanvasTool::DrawBezier:        modeText = tr("BEZIER PEN (B)"); break;
            case CanvasTool::DrawRectangle:     modeText = tr("RECTANGLE"); break;
            case CanvasTool::DrawCircle:        modeText = tr("CIRCLE"); break;
            case CanvasTool::DrawEllipse:       modeText = tr("ELLIPSE"); break;
            case CanvasTool::Fillet:            modeText = tr("FILLET / CHAMFER"); break;
            case CanvasTool::DrawArc:           modeText = tr("ARC"); break;
            case CanvasTool::DrawPolygon:       modeText = tr("POLYGON"); break;
            case CanvasTool::DrawStar:          modeText = tr("STAR"); break;
            case CanvasTool::Measure:           modeText = tr("MEASURE"); break;
            case CanvasTool::Slice:             modeText = tr("SLICE VECTORS"); break;
            case CanvasTool::EditBridges:       modeText = tr("BRIDGES / TABS"); break;
            default:                            modeText = tr("READY"); break;
        }
        m_statusModeLabel->setText(tr("<span style='color: #71717A; font-weight: 500;'>MODE:</span> <span style='color: #D97724; font-weight: bold;'>%1</span>").arg(modeText));
    }

    if (m_leftPrimaryTabs) {
        if (tool == CanvasTool::Select) {
            if (m_assistantDock) m_leftPrimaryTabs->setCurrentWidget(m_assistantDock);
        } else if (tool != CanvasTool::TransformBitmap) {
            if (m_toolSettingsDock) m_leftPrimaryTabs->setCurrentWidget(m_toolSettingsDock);
        }
    }

    switch (tool) {
        case CanvasTool::EditBridges:
            m_toolSettingsDock->showPanel(ActivePanel::CreateBridges);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::Select:
            if (m_toolSettingsDock) {
                if (m_viewport2D && m_viewport2D->hasSelection()) {
                    m_toolSettingsDock->showPanel(ActivePanel::SelectInfo);
                } else {
                    m_toolSettingsDock->showPanel(ActivePanel::Empty);
                }
            }
            if (m_assistantDock) {
                m_assistantDock->show();
                m_assistantDock->raise();
            }
            break;
        case CanvasTool::Transform:
            m_toolSettingsDock->showPanel(ActivePanel::SelectInfo);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::NodeEdit:
            m_toolSettingsDock->setNodeEditDirectionArrowsVisible(m_viewport2D->isNodeEditDirectionArrowsVisible());
            m_toolSettingsDock->showPanel(ActivePanel::NodeEdit);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::DrawRectangle:
            m_toolSettingsDock->showPanel(ActivePanel::CreateRectangle);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::DrawCircle:
            m_toolSettingsDock->showPanel(ActivePanel::CreateCircle);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::DrawEllipse:
            m_toolSettingsDock->showPanel(ActivePanel::CreateEllipse);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::Fillet:
            m_toolSettingsDock->showPanel(ActivePanel::FilletVectors);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::DrawArc:
            m_toolSettingsDock->showPanel(ActivePanel::CreateArc);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::DrawPolygon:
            m_toolSettingsDock->showPanel(ActivePanel::CreatePolygon);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::DrawStar:
            m_toolSettingsDock->showPanel(ActivePanel::CreateStar);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::DrawSingleLine:
            m_toolSettingsDock->showPanel(ActivePanel::CreateSingleLine);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::DrawLine:
        case CanvasTool::DrawBezier:
            m_toolSettingsDock->showPanel(ActivePanel::CreatePolyline);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case CanvasTool::Measure:
            m_toolSettingsDock->showPanel(ActivePanel::Measure);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        default:
            m_assistantDock->show();
            m_assistantDock->raise();
            break;
    }
}

void MainWindow::onAssistantAction(AssistantAction action) {
    switch (action) {
        case AssistantAction::NewModel:
            onNewProject();
            break;
        case AssistantAction::OpenModel:
            onOpenProject();
            break;
        case AssistantAction::SaveModel:
            onSaveProject();
            break;
        case AssistantAction::SelectTool:
            onToolTriggered(CanvasTool::Select);
            break;
        case AssistantAction::NodeEditingTool:
            onToolTriggered(CanvasTool::NodeEdit);
            break;
        case AssistantAction::CreateSingleLine:
            onToolTriggered(CanvasTool::DrawSingleLine);
            break;
        case AssistantAction::CreatePolyline:
            onToolTriggered(CanvasTool::DrawLine);
            break;
        case AssistantAction::CreateBezier:
            onToolTriggered(CanvasTool::DrawBezier);
            break;
        case AssistantAction::CreateArc:
            onToolTriggered(CanvasTool::DrawArc);
            break;
        case AssistantAction::CreateRectangle:
            onToolTriggered(CanvasTool::DrawRectangle);
            break;
        case AssistantAction::CreateCircle:
            onToolTriggered(CanvasTool::DrawCircle);
            break;
        case AssistantAction::CreateEllipse:
            onToolTriggered(CanvasTool::DrawEllipse);
            break;
        case AssistantAction::CreatePolygon:
            onToolTriggered(CanvasTool::DrawPolygon);
            break;
        case AssistantAction::CreateStar:
            onToolTriggered(CanvasTool::DrawStar);
            break;
        case AssistantAction::CreateText:
            m_toolSettingsDock->showPanel(ActivePanel::CreateText);
            m_toolSettingsDock->raise();
            break;
        case AssistantAction::CreateBoundaryFromRelief:
            onCreateBoundaryFromRelief();
            break;
        case AssistantAction::OffsetVectors:
            m_toolSettingsDock->showPanel(ActivePanel::OffsetVectors);
            m_toolSettingsDock->raise();
            break;
        case AssistantAction::FilletVectors:
            onToolTriggered(CanvasTool::Fillet);
            break;
        case AssistantAction::SplineVectors:
            m_toolSettingsDock->showPanel(ActivePanel::SplineVectors);
            m_toolSettingsDock->raise();
            if (m_viewport2D && m_toolSettingsDock) {
                const auto selectedPolys = m_viewport2D->getSelectedPolylines();
                const auto info = geometry::SplineEngine::analyzeVectors(selectedPolys);
                m_toolSettingsDock->updateSplineVectorInfo(info.lines, info.beziers, info.arcs, info.totalSpans, info.points);
            }
            break;
        case AssistantAction::FitArcsVectors:
            m_toolSettingsDock->showPanel(ActivePanel::FitArcs);
            m_toolSettingsDock->raise();
            if (m_viewport2D && m_toolSettingsDock) {
                const auto selectedPolys = m_viewport2D->getSelectedPolylines();
                const auto info = geometry::SplineEngine::analyzeVectors(selectedPolys);
                m_toolSettingsDock->updateFitArcsVectorInfo(info.lines, info.beziers, info.arcs, info.totalSpans, info.points);
            }
            break;
        case AssistantAction::Nesting:
            m_toolSettingsDock->showPanel(ActivePanel::Nesting);
            m_toolSettingsDock->raise();
            if (m_viewport2D && m_toolSettingsDock) {
                m_toolSettingsDock->setModelDimensions(m_document.stock().width, m_document.stock().height);
            }
            break;
        case AssistantAction::TrimVectors:
            m_viewport2D->setCanvasTool(CanvasTool::Trim);
            break;
        case AssistantAction::MirrorVectors:
            m_toolSettingsDock->showPanel(ActivePanel::MirrorVectors);
            m_toolSettingsDock->raise();
            break;
        case AssistantAction::BlockCopy:
        case AssistantAction::RotateCopy:
            m_toolSettingsDock->showPanel(ActivePanel::BlockRotateCopy);
            m_toolSettingsDock->raise();
            break;
        case AssistantAction::PasteAlongCurve:
            m_toolSettingsDock->showPanel(ActivePanel::PasteAlongCurve);
            m_toolSettingsDock->raise();
            break;
        case AssistantAction::EnvelopeDistortion:
            m_toolSettingsDock->showPanel(ActivePanel::EnvelopeDistortion);
            m_toolSettingsDock->raise();
            break;
        case AssistantAction::MirrorTop:
            m_viewport2D->mirrorSelected(MirrorMode::Top);
            break;
        case AssistantAction::MirrorCenterV:
            m_viewport2D->mirrorSelected(MirrorMode::CenterV);
            break;
        case AssistantAction::MirrorBottom:
            m_viewport2D->mirrorSelected(MirrorMode::Bottom);
            break;
        case AssistantAction::MirrorLeft:
            m_viewport2D->mirrorSelected(MirrorMode::Left);
            break;
        case AssistantAction::MirrorCenterH:
            m_viewport2D->mirrorSelected(MirrorMode::CenterH);
            break;
        case AssistantAction::MirrorRight:
            m_viewport2D->mirrorSelected(MirrorMode::Right);
            break;
        case AssistantAction::MirrorModelH:
            m_viewport2D->mirrorSelected(MirrorMode::ModelCenterH);
            break;
        case AssistantAction::MirrorModelV:
            m_viewport2D->mirrorSelected(MirrorMode::ModelCenterV);
            break;
        case AssistantAction::VectorDoctor:
            onRunVectorDoctor();
            break;
        case AssistantAction::MeasureTool:
            onToolTriggered(CanvasTool::Measure);
            break;
        case AssistantAction::CreateBridges:
            onToolTriggered(CanvasTool::EditBridges);
            break;
        case AssistantAction::CloseWithSmooth:
            m_viewport2D->closeSelectedWithSmoothCurve();
            break;
        case AssistantAction::CloseWithLine:
            m_viewport2D->closeSelectedWithLine();
            break;
        case AssistantAction::CloseMoveEndpoint:
            m_viewport2D->closeSelectedByMovingEndPoint();
            break;
        case AssistantAction::JoinWithSmooth:
            m_viewport2D->joinSelectedWithSmoothCurve();
            break;
        case AssistantAction::JoinWithLine:
            m_viewport2D->joinSelectedWithLine();
            break;
        case AssistantAction::JoinMoveEndpoints:
            m_viewport2D->joinSelectedByMovingEndPoints();
            break;
        case AssistantAction::JoinCoincident:
            m_viewport2D->joinSelectedCoincidentNodes();
            break;
        case AssistantAction::AlignLeft:
            m_viewport2D->alignSelected(AlignMode::Left);
            break;
        case AssistantAction::AlignCenterH:
            m_viewport2D->alignSelected(AlignMode::CenterH);
            break;
        case AssistantAction::AlignRight:
            m_viewport2D->alignSelected(AlignMode::Right);
            break;
        case AssistantAction::AlignTop:
            m_viewport2D->alignSelected(AlignMode::Top);
            break;
        case AssistantAction::AlignCenterV:
            m_viewport2D->alignSelected(AlignMode::CenterV);
            break;
        case AssistantAction::AlignBottom:
            m_viewport2D->alignSelected(AlignMode::Bottom);
            break;
        case AssistantAction::AlignCenter:
            m_viewport2D->alignSelected(AlignMode::Center);
            break;
        case AssistantAction::AlignCenterToLast:
            m_viewport2D->alignSelected(AlignMode::CenterToAnchor);
            break;
        case AssistantAction::AlignCenterModel:
            m_viewport2D->alignSelected(AlignMode::CenterInModel);
            break;
        case AssistantAction::WeldVectors:
            m_viewport2D->weldSelected();
            break;
        case AssistantAction::IntersectVectors:
            m_viewport2D->intersectSelected();
            break;
        case AssistantAction::SubtractVectors:
            m_viewport2D->subtractSelected();
            break;
        case AssistantAction::ExplodeVectors:
            m_viewport2D->explodeSelected();
            break;
        case AssistantAction::SliceVectors:
            onToolTriggered(CanvasTool::Slice);
            break;
        case AssistantAction::ClipBoundary:
            m_toolSettingsDock->showPanel(ActivePanel::ClipBoundary);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
            break;
        case AssistantAction::ToolDatabase:
            onToolDatabaseRequested();
            break;
        case AssistantAction::Profile2D:
            showProfileToolpathPanel();
            break;
        case AssistantAction::Pocket2D:
            showPocketToolpathPanel();
            break;
        case AssistantAction::Drilling2D:
            showDrillingToolpathPanel();
            break;
        case AssistantAction::VCarve3D:
            showVCarveToolpathPanel();
            break;
        case AssistantAction::ToolpathSummary:
            onToolpathSummaryRequested(-1);
            break;
        case AssistantAction::SmoothRelief:
            onSmoothReliefRequested();
            break;
        case AssistantAction::ShapeEditor:
            onShapeEditorRequested();
            break;
        case AssistantAction::ExtrudeRelief:
            onExtrudeReliefRequested();
            break;
        case AssistantAction::TwoRailSweep:
            onTwoRailSweepRequested();
            break;
        case AssistantAction::SpinTurn:
            onSpinTurnRequested();
            break;
        case AssistantAction::WeaveRelief:
            onWeaveReliefRequested();
            break;
        case AssistantAction::TextureRelief:
            onTextureReliefRequested();
            break;
        case AssistantAction::OffsetRelief:
            onOffsetReliefRequested();
            break;
        case AssistantAction::EmbossRelief:
            onEmbossReliefRequested();
            break;
        case AssistantAction::ScaleRelief:
            onScaleRelief();
            break;
        case AssistantAction::ZeroRelief:
            onZeroReliefRequested();
            break;
        case AssistantAction::SculptingBrush:
            onSculptRequested(relief::BrushType::Deposit);
            break;
        default:
            break;
    }
}

void MainWindow::onVectorsModified() {
    m_document.markDirty();
    m_document.layers() = m_viewport2D->layers();
    if (m_viewport3D) {
        m_viewport3D->setVectorLayers(m_document.layers());
    }
    m_vectorLayersDock->setLayers(m_viewport2D->layers());
    markToolpathsOutdated(true, false);
    updateTitle();
}

void MainWindow::onLayersModified(const std::vector<core::VectorLayer>& layers) {
    m_viewport2D->pushUndoState();
    m_viewport2D->setLayers(layers);
    m_document.layers() = layers;
    if (m_viewport3D) {
        m_viewport3D->setVectorLayers(layers);
    }
    markToolpathsOutdated(true, false);
    m_document.markDirty();
    updateTitle();
}

void MainWindow::updateCoordinates(double x, double y) {
    const auto& prefs = core::AppSettings::instance();
    const int dec = prefs.decimals();
    const QString sfx = prefs.unitSuffix();
    m_statusCoordLabel->setText(
        tr("X: %1%3   Y: %2%3")
            .arg(prefs.toDisplay(x), 8, 'f', dec)
            .arg(prefs.toDisplay(y), 8, 'f', dec)
            .arg(sfx));
}

void MainWindow::updateSelectionStatus(const core::BoundingBox2D& bbox, size_t /*nodeCount*/, double /*totalLength*/, bool /*isClosed*/) {
    if (!m_statusSelectionLabel) return;
    const auto& prefs = core::AppSettings::instance();
    const int dec = prefs.decimals();
    const QString sfx = prefs.unitSuffix();
    if (bbox.isValid) {
        const core::Point2D c = bbox.center();
        m_statusSelectionLabel->setText(
            tr("W: %1%5   H: %2%5 | X: %3%5   Y: %4%5")
                .arg(prefs.toDisplay(bbox.width()), 0, 'f', dec)
                .arg(prefs.toDisplay(bbox.height()), 0, 'f', dec)
                .arg(prefs.toDisplay(c.x), 0, 'f', dec)
                .arg(prefs.toDisplay(c.y), 0, 'f', dec)
                .arg(sfx));
    } else {
        const QString z = QString::number(0.0, 'f', dec);
        m_statusSelectionLabel->setText(
            tr("W: %1%2   H: %1%2 | X: %1%2   Y: %1%2").arg(z, sfx));
    }

    if (m_viewport2D && m_toolSettingsDock) {
        const auto selectedPolys = m_viewport2D->getSelectedPolylines();
        const auto info = geometry::SplineEngine::analyzeVectors(selectedPolys);
        m_toolSettingsDock->updateSplineVectorInfo(info.lines, info.beziers, info.arcs, info.totalSpans, info.points);
        m_toolSettingsDock->updateFitArcsVectorInfo(info.lines, info.beziers, info.arcs, info.totalSpans, info.points);
    }
}

void MainWindow::onCreateSingleLine(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY) {
    if (m_viewport2D) {
        m_viewport2D->setDraftLine(startX, startY, lengthMm, angleDeg, endX, endY);
        m_viewport2D->commitDraftShape();
    }
}

void MainWindow::onCreateRectangle(double width, double height, double cornerRadius, double cx, double cy) {
    if (m_viewport2D) {
        m_viewport2D->setDraftRectangle(width, height, cornerRadius, cx, cy);
        m_viewport2D->commitDraftShape();
    }
}

void MainWindow::onCreateCircle(double radius, double cx, double cy) {
    if (m_viewport2D) {
        m_viewport2D->setDraftCircle(radius, cx, cy);
        m_viewport2D->commitDraftShape();
    }
}

void MainWindow::onCreateEllipse(double rx, double ry, double cx, double cy, double rotDeg) {
    if (m_viewport2D) {
        m_viewport2D->setDraftEllipse(rx, ry, cx, cy, rotDeg);
        m_viewport2D->commitDraftShape();
    }
}

void MainWindow::onCreateArc(double radius, double startAngleDeg, double endAngleDeg, double cx, double cy) {
    if (m_viewport2D) {
        m_viewport2D->setDraftArc(radius, startAngleDeg, endAngleDeg, cx, cy);
        m_viewport2D->commitDraftShape();
    }
}

void MainWindow::onCreatePolygon(size_t sides, double radius, double cx, double cy, double startAngleDeg) {
    if (m_viewport2D) {
        m_viewport2D->setDraftPolygon(sides, radius, cx, cy, startAngleDeg);
        m_viewport2D->commitDraftShape();
    }
}

void MainWindow::onCreateStar(size_t points, double outerR, double innerR, double cx, double cy, double startAngleDeg) {
    if (m_viewport2D) {
        m_viewport2D->setDraftStar(points, outerR, innerR, cx, cy, startAngleDeg);
        m_viewport2D->commitDraftShape();
    }
}

std::vector<core::Polyline> MainWindow::generateTextPolylines(const QString& text, const QString& fontName, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm) {
    if (text.isEmpty()) return {};

    if (fontType >= 1 && fontType <= 4) {
        geometry::SingleLineMode mode = geometry::SingleLineMode::HersheySans;
        if (fontType == 1) mode = geometry::SingleLineMode::HersheySans;
        else if (fontType == 2) mode = geometry::SingleLineMode::HersheySerif;
        else if (fontType == 3) mode = geometry::SingleLineMode::HersheyScript;
        else if (fontType == 4) mode = geometry::SingleLineMode::SmoothArcs;
        return geometry::SingleLineFont::generateStrokes(text.toStdString(), heightMm, core::Point2D(cx, cy), trackingMm, mode);
    }

    QFont font(fontName);
    font.setBold(bold);
    font.setItalic(italic);
    font.setPointSizeF(heightMm * 2.83465); // Standard pt to mm typographic ratio
    if (std::abs(trackingMm) > 1e-4) {
        font.setLetterSpacing(QFont::AbsoluteSpacing, trackingMm * 2.83465);
    }

    QPainterPath textPath;
    textPath.addText(0.0, 0.0, font, text);

    const QRectF bbox = textPath.boundingRect();
    if (bbox.isEmpty()) return {};

    // Transform from Qt inverted typographic coordinates to CAD world coordinates (+Y up)
    auto transformPt = [&](double qx, double qy) -> core::Point2D {
        return core::Point2D(
            cx + (qx - bbox.left()),
            cy + (bbox.bottom() - qy)
        );
    };

    std::vector<core::Polyline> result;
    core::Polyline currentPoly(true);
    for (int i = 0; i < textPath.elementCount(); ++i) {
        const auto elem = textPath.elementAt(i);
        if (elem.isMoveTo()) {
            if (currentPoly.pointCount() >= 2) {
                result.push_back(currentPoly);
            }
            currentPoly = core::Polyline(true);
            currentPoly.addPoint(transformPt(elem.x, elem.y));
        } else if (elem.isLineTo()) {
            currentPoly.addPoint(transformPt(elem.x, elem.y));
        } else if (elem.isCurveTo()) {
            if (i + 2 < textPath.elementCount()) {
                const auto cp1 = elem;
                const auto cp2 = textPath.elementAt(i + 1);
                const auto ep  = textPath.elementAt(i + 2);

                const auto cadCp1 = transformPt(cp1.x, cp1.y);
                const auto cadCp2 = transformPt(cp2.x, cp2.y);
                const auto cadEp  = transformPt(ep.x, ep.y);

                if (!currentPoly.empty()) {
                    auto& lastNode = currentPoly.nodes().back();
                    lastNode.handleOut = cadCp1;
                    lastNode.hasHandleOut = true;
                }

                core::Node2D newNode(cadEp, core::NodeType::Smooth);
                newNode.handleIn = cadCp2;
                newNode.hasHandleIn = true;
                currentPoly.addNode(newNode);

                i += 2;
            }
        }
    }
    if (currentPoly.pointCount() >= 2) {
        result.push_back(currentPoly);
    }
    return result;
}

void MainWindow::onTextPreviewChanged(const QString& text, const QString& fontFamily, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm, bool active) {
    if (!m_viewport2D) return;
    if (!active || text.isEmpty()) {
        m_viewport2D->clearInteractiveTextPreview();
        return;
    }
    const auto previewPolys = generateTextPolylines(text, fontFamily, heightMm, bold, italic, cx, cy, fontType, trackingMm);
    m_viewport2D->setInteractiveTextPreview(previewPolys, core::Point2D(cx, cy), true);
}

void MainWindow::onTextEntitySelected(int groupId) {
    if (groupId <= 0 || !m_toolSettingsDock) return;
    const auto optEnt = m_document.textEntity(groupId);
    if (!optEnt.has_value()) return;
    const auto& ent = optEnt.value();
    if (m_leftPrimaryTabs && m_toolSettingsDock) {
        m_leftPrimaryTabs->setCurrentWidget(m_toolSettingsDock);
        m_toolSettingsDock->show();
        m_toolSettingsDock->raise();
    }
    m_toolSettingsDock->showPanel(ActivePanel::CreateText);
    m_toolSettingsDock->loadTextEntity(
        ent.groupId,
        ent.text,
        ent.fontName,
        ent.heightMm,
        ent.bold,
        ent.italic,
        ent.cx,
        ent.cy,
        ent.fontType,
        ent.trackingMm
    );
}

void MainWindow::onCreateText(const QString& text, const QString& fontName, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm, int editingGroupId) {
    if (text.isEmpty() || !m_viewport2D) return;

    auto polylines = generateTextPolylines(text, fontName, heightMm, bold, italic, cx, cy, fontType, trackingMm);
    if (polylines.empty()) return;

    int groupId = editingGroupId;
    if (groupId <= 0) {
        groupId = m_document.nextGroupId();
    }
    for (auto& poly : polylines) {
        poly.setGroupId(groupId);
    }

    core::ProjectDocument::TextEntity ent;
    ent.groupId = groupId;
    ent.text = text;
    ent.fontName = fontName;
    ent.heightMm = heightMm;
    ent.bold = bold;
    ent.italic = italic;
    ent.cx = cx;
    ent.cy = cy;
    ent.fontType = fontType;
    ent.trackingMm = trackingMm;
    m_document.setTextEntity(groupId, ent);

    if (editingGroupId > 0) {
        m_viewport2D->replacePolylinesByGroupId(groupId, polylines);
    } else {
        m_viewport2D->addPolylines(polylines);
    }
    m_viewport2D->clearInteractiveTextPreview();
    if (m_toolSettingsDock) {
        m_toolSettingsDock->cancelTextEdit();
    }
}

void MainWindow::onApplyOffset(double distance, int directionMode, int cornerType, double maxSharpPercent, double curveTolerance, bool deleteOriginal, bool selectNew) {
    m_viewport2D->offsetSelected(distance, directionMode, cornerType, maxSharpPercent, curveTolerance, deleteOriginal, selectNew);
}

void MainWindow::onApplySplineVectors(double tolerance, bool preserveStraight, double minLineLength) {
    if (m_viewport2D) {
        m_viewport2D->splineSelected(tolerance, preserveStraight, minLineLength);
        const auto selectedPolys = m_viewport2D->getSelectedPolylines();
        const auto info = geometry::SplineEngine::analyzeVectors(selectedPolys);
        m_toolSettingsDock->updateSplineVectorInfo(info.lines, info.beziers, info.arcs, info.totalSpans, info.points);
    }
}

void MainWindow::onApplyFitArcs(double tolerance, bool preserveSharpCorners, double cornerAngleDeg) {
    if (m_viewport2D && m_toolSettingsDock) {
        const auto beforePolys = m_viewport2D->getSelectedPolylines();
        const auto beforeInfo = geometry::SplineEngine::analyzeVectors(beforePolys);

        m_viewport2D->fitArcsSelected(tolerance, preserveSharpCorners, cornerAngleDeg);

        const auto afterPolys = m_viewport2D->getSelectedPolylines();
        const auto afterInfo = geometry::SplineEngine::analyzeVectors(afterPolys);
        m_toolSettingsDock->updateFitArcsVectorInfo(afterInfo.lines, afterInfo.beziers, afterInfo.arcs, afterInfo.totalSpans, afterInfo.points);

        QString summary;
        if (beforeInfo.totalSpans > 0) {
            const double reductionSpans = (1.0 - static_cast<double>(afterInfo.totalSpans) / static_cast<double>(beforeInfo.totalSpans)) * 100.0;
            const double reductionNodes = beforeInfo.points > 0
                ? (1.0 - static_cast<double>(afterInfo.points) / static_cast<double>(beforeInfo.points)) * 100.0
                : 0.0;
            summary = tr("Fit Arcs: %1 spans -> %2 spans (%3% reduction) | Nodes: %4 -> %5 (%6%)")
                .arg(beforeInfo.totalSpans).arg(afterInfo.totalSpans).arg(reductionSpans, 0, 'f', 1)
                .arg(beforeInfo.points).arg(afterInfo.points).arg(reductionNodes, 0, 'f', 1);
        } else {
            summary = tr("Fit Arcs applied successfully.");
        }
        m_toolSettingsDock->setFitArcsSummary(summary);
        statusBar()->showMessage(summary, 5000);
    }
}

void MainWindow::onApplyNesting(const geometry::NestSheet& sheet, const geometry::NestConfig& config, bool useSelectedVectorAsContainer) {
    if (m_viewport2D && m_toolSettingsDock) {
        QProgressDialog progress(tr("Calculating True-Shape Nesting..."), tr("Cancel"), 0, 100, this);
        progress.setWindowModality(Qt::WindowModal);
        progress.setMinimumDuration(150);

        auto progressCallback = [&](int current, int total, const std::string& status) -> bool {
            progress.setMaximum(total);
            progress.setValue(current);
            if (!status.empty()) {
                progress.setLabelText(QString::fromStdString(status));
            }
            QCoreApplication::processEvents();
            return !progress.wasCanceled();
        };

        auto res = m_viewport2D->nestSelected(sheet, config, useSelectedVectorAsContainer, progressCallback);
        m_toolSettingsDock->updateNestingResults(res);
        m_document.layers() = m_viewport2D->layers();
        if (m_vectorLayersDock) {
            m_vectorLayersDock->setLayers(m_viewport2D->layers());
        }
        if (!res.placedParts.empty()) {
            QString msg = tr("Nesting completed: %1 parts placed, %2 sheets used, %3% utilization.")
                .arg(res.placedParts.size())
                .arg(res.sheetsUsed)
                .arg(res.materialUtilizationPercent, 0, 'f', 1);
            statusBar()->showMessage(msg, 5000);
        } else {
            statusBar()->showMessage(tr("Nesting warning: No parts could be placed. Check dimensions, margins, or container boundary."), 5000);
        }
    }
}

void MainWindow::onApplyFillet(double radiusMm, core::FilletType type) {
    if (m_viewport2D) {
        m_viewport2D->applyFilletToAllSelected(radiusMm, type);
    }
}

void MainWindow::onRunVectorDoctor() {
    onRunVectorDoctor(DoctorScope::AllVisibleLayers, 0.02);
}

void MainWindow::onRunVectorDoctor(DoctorScope scope, double tolerance) {
    m_toolSettingsDock->showPanel(ActivePanel::VectorDoctor);
    m_toolSettingsDock->raise();
    const auto& layers = m_viewport2D->layers();
    if (layers.empty()) return;

    const size_t actIdx = (m_viewport2D->activeLayerIndex() < layers.size()) ? m_viewport2D->activeLayerIndex() : 0;
    std::vector<core::Polyline> targetPolys;

    if (scope == DoctorScope::Selected) {
        const auto& multiRefs = m_viewport2D->multiSelectedPolys();
        if (!multiRefs.empty()) {
            for (const auto& ref : multiRefs) {
                if (ref.layerIndex < layers.size() && ref.polylineIndex < layers[ref.layerIndex].polylines.size()) {
                    targetPolys.push_back(layers[ref.layerIndex].polylines[ref.polylineIndex]);
                }
            }
        } else {
            const auto& selIndices = m_viewport2D->selectedPolylineIndices();
            const auto& activePolys = layers[actIdx].polylines;
            for (int idx : selIndices) {
                if (idx >= 0 && static_cast<size_t>(idx) < activePolys.size()) {
                    targetPolys.push_back(activePolys[idx]);
                }
            }
        }
    } else if (scope == DoctorScope::ActiveLayer) {
        if (layers[actIdx].visible && !layers[actIdx].locked) {
            targetPolys = layers[actIdx].polylines;
        }
    } else { // DoctorScope::AllVisibleLayers
        for (const auto& layer : layers) {
            if (layer.visible && !layer.locked) {
                targetPolys.insert(targetPolys.end(), layer.polylines.begin(), layer.polylines.end());
            }
        }
    }

    const auto report = geometry::VectorDoctor::diagnoseLayer(targetPolys, tolerance);
    m_viewport2D->setVectorDoctorReport(report);
    m_toolSettingsDock->setDoctorReportStatus(
        targetPolys.size(),
        report.openEndpoints.size(),
        report.duplicateNodes.size(),
        report.selfIntersections.size(),
        report.duplicateVectors.size()
    );
    statusBar()->showMessage(
        tr("Vector Doctor: %1 open, %2 coincident nodes, %3 self-intersections, %4 duplicate vectors highlighted.")
            .arg(report.openEndpoints.size())
            .arg(report.duplicateNodes.size())
            .arg(report.selfIntersections.size())
            .arg(report.duplicateVectors.size()),
        5000
    );
}

void MainWindow::onFixOpenVectors(DoctorScope scope, double tolerance) {
    auto layers = m_viewport2D->layers();
    if (layers.empty()) return;

    m_viewport2D->pushUndoState();
    int fixedCount = 0;

    auto fixLayer = [&](core::VectorLayer& layer, const std::vector<int>& allowedIndices) {
        for (size_t i = 0; i < layer.polylines.size(); ++i) {
            if (!allowedIndices.empty()) {
                if (std::find(allowedIndices.begin(), allowedIndices.end(), static_cast<int>(i)) == allowedIndices.end()) {
                    continue;
                }
            }
            auto& poly = layer.polylines[i];
            if (!poly.isClosed() && poly.pointCount() >= 2) {
                poly.setClosed(true);
                fixedCount++;
            }
        }
    };

    if (scope == DoctorScope::Selected) {
        const auto& multiRefs = m_viewport2D->multiSelectedPolys();
        if (!multiRefs.empty()) {
            std::map<size_t, std::vector<int>> layerMap;
            for (const auto& ref : multiRefs) {
                layerMap[ref.layerIndex].push_back(static_cast<int>(ref.polylineIndex));
            }
            for (auto& [lIdx, indices] : layerMap) {
                if (lIdx < layers.size()) {
                    fixLayer(layers[lIdx], indices);
                }
            }
        } else {
            const size_t actIdx = (m_viewport2D->activeLayerIndex() < layers.size()) ? m_viewport2D->activeLayerIndex() : 0;
            fixLayer(layers[actIdx], m_viewport2D->selectedPolylineIndices());
        }
    } else if (scope == DoctorScope::ActiveLayer) {
        const size_t actIdx = (m_viewport2D->activeLayerIndex() < layers.size()) ? m_viewport2D->activeLayerIndex() : 0;
        fixLayer(layers[actIdx], {});
    } else { // DoctorScope::AllVisibleLayers
        for (auto& layer : layers) {
            if (layer.visible && !layer.locked) {
                fixLayer(layer, {});
            }
        }
    }

    m_viewport2D->setLayers(layers);
    onVectorsModified();
    onRunVectorDoctor(scope, tolerance);
    statusBar()->showMessage(tr("Vector Doctor: Successfully closed %1 open contours.").arg(fixedCount), 4000);
}

void MainWindow::onCleanDuplicateNodes(DoctorScope scope, double tolerance) {
    auto layers = m_viewport2D->layers();
    if (layers.empty()) return;

    m_viewport2D->pushUndoState();

    auto cleanLayer = [&](core::VectorLayer& layer, const std::vector<int>& allowedIndices) {
        for (size_t p = 0; p < layer.polylines.size(); ++p) {
            if (!allowedIndices.empty()) {
                if (std::find(allowedIndices.begin(), allowedIndices.end(), static_cast<int>(p)) == allowedIndices.end()) {
                    continue;
                }
            }
            layer.polylines[p] = geometry::VectorDoctor::removeDuplicates(layer.polylines[p], tolerance);
        }
    };

    if (scope == DoctorScope::Selected) {
        const auto& multiRefs = m_viewport2D->multiSelectedPolys();
        if (!multiRefs.empty()) {
            std::map<size_t, std::vector<int>> layerMap;
            for (const auto& ref : multiRefs) {
                layerMap[ref.layerIndex].push_back(static_cast<int>(ref.polylineIndex));
            }
            for (auto& [lIdx, indices] : layerMap) {
                if (lIdx < layers.size()) {
                    cleanLayer(layers[lIdx], indices);
                }
            }
        } else {
            const size_t actIdx = (m_viewport2D->activeLayerIndex() < layers.size()) ? m_viewport2D->activeLayerIndex() : 0;
            cleanLayer(layers[actIdx], m_viewport2D->selectedPolylineIndices());
        }
    } else if (scope == DoctorScope::ActiveLayer) {
        const size_t actIdx = (m_viewport2D->activeLayerIndex() < layers.size()) ? m_viewport2D->activeLayerIndex() : 0;
        cleanLayer(layers[actIdx], {});
    } else { // DoctorScope::AllVisibleLayers
        for (auto& layer : layers) {
            if (layer.visible && !layer.locked) {
                cleanLayer(layer, {});
            }
        }
    }

    m_viewport2D->setLayers(layers);
    onVectorsModified();
    onRunVectorDoctor(scope, tolerance);
    statusBar()->showMessage(tr("Vector Doctor: Duplicate nodes cleaned with tolerance %1 mm.").arg(tolerance, 0, 'f', 3), 4000);
}

void MainWindow::onDeleteDuplicateVectors(DoctorScope scope, double tolerance) {
    auto layers = m_viewport2D->layers();
    if (layers.empty()) return;

    m_viewport2D->pushUndoState();
    size_t delCount = 0;

    if (scope == DoctorScope::Selected) {
        const auto& multiRefs = m_viewport2D->multiSelectedPolys();
        if (!multiRefs.empty()) {
            std::vector<bool> isDup(multiRefs.size(), false);
            for (size_t i = 0; i < multiRefs.size(); ++i) {
                if (isDup[i]) continue;
                const auto& refA = multiRefs[i];
                if (refA.layerIndex >= layers.size() || refA.polylineIndex >= layers[refA.layerIndex].polylines.size()) continue;
                const auto& polyA = layers[refA.layerIndex].polylines[refA.polylineIndex];

                for (size_t j = i + 1; j < multiRefs.size(); ++j) {
                    if (isDup[j]) continue;
                    const auto& refB = multiRefs[j];
                    if (refB.layerIndex >= layers.size() || refB.polylineIndex >= layers[refB.layerIndex].polylines.size()) continue;
                    const auto& polyB = layers[refB.layerIndex].polylines[refB.polylineIndex];

                    if (geometry::VectorDoctor::arePolylinesDuplicate(polyA, polyB, tolerance)) {
                        isDup[j] = true;
                        delCount++;
                    }
                }
            }

            for (size_t l = 0; l < layers.size(); ++l) {
                std::vector<size_t> toDelete;
                for (size_t k = 0; k < multiRefs.size(); ++k) {
                    if (isDup[k] && multiRefs[k].layerIndex == l) {
                        toDelete.push_back(multiRefs[k].polylineIndex);
                    }
                }
                std::sort(toDelete.rbegin(), toDelete.rend());
                for (size_t pIdx : toDelete) {
                    if (pIdx < layers[l].polylines.size()) {
                        layers[l].polylines.erase(layers[l].polylines.begin() + pIdx);
                    }
                }
            }
        } else {
            const size_t actIdx = (m_viewport2D->activeLayerIndex() < layers.size()) ? m_viewport2D->activeLayerIndex() : 0;
            const auto& selIndices = m_viewport2D->selectedPolylineIndices();
            std::vector<core::Polyline> selPolys;
            std::vector<core::Polyline> unselPolys;
            for (size_t i = 0; i < layers[actIdx].polylines.size(); ++i) {
                if (std::find(selIndices.begin(), selIndices.end(), static_cast<int>(i)) != selIndices.end()) {
                    selPolys.push_back(layers[actIdx].polylines[i]);
                } else {
                    unselPolys.push_back(layers[actIdx].polylines[i]);
                }
            }
            auto cleanedSel = geometry::VectorDoctor::deleteDuplicateVectors(selPolys, tolerance, &delCount);
            layers[actIdx].polylines = std::move(unselPolys);
            layers[actIdx].polylines.insert(layers[actIdx].polylines.end(), cleanedSel.begin(), cleanedSel.end());
        }
    } else if (scope == DoctorScope::ActiveLayer) {
        const size_t actIdx = (m_viewport2D->activeLayerIndex() < layers.size()) ? m_viewport2D->activeLayerIndex() : 0;
        layers[actIdx].polylines = geometry::VectorDoctor::deleteDuplicateVectors(layers[actIdx].polylines, tolerance, &delCount);
    } else { // DoctorScope::AllVisibleLayers
        struct PolyRef {
            size_t layerIdx;
            size_t polyIdx;
        };
        std::vector<PolyRef> allPolys;
        for (size_t l = 0; l < layers.size(); ++l) {
            if (!layers[l].visible || layers[l].locked) continue;
            for (size_t p = 0; p < layers[l].polylines.size(); ++p) {
                allPolys.push_back({l, p});
            }
        }

        std::vector<bool> isDup(allPolys.size(), false);
        for (size_t i = 0; i < allPolys.size(); ++i) {
            if (isDup[i]) continue;
            const auto& polyA = layers[allPolys[i].layerIdx].polylines[allPolys[i].polyIdx];
            for (size_t j = i + 1; j < allPolys.size(); ++j) {
                if (isDup[j]) continue;
                const auto& polyB = layers[allPolys[j].layerIdx].polylines[allPolys[j].polyIdx];
                if (geometry::VectorDoctor::arePolylinesDuplicate(polyA, polyB, tolerance)) {
                    isDup[j] = true;
                    delCount++;
                }
            }
        }

        for (size_t l = 0; l < layers.size(); ++l) {
            std::vector<size_t> toDelete;
            for (size_t k = 0; k < allPolys.size(); ++k) {
                if (isDup[k] && allPolys[k].layerIdx == l) {
                    toDelete.push_back(allPolys[k].polyIdx);
                }
            }
            std::sort(toDelete.rbegin(), toDelete.rend());
            for (size_t pIdx : toDelete) {
                if (pIdx < layers[l].polylines.size()) {
                    layers[l].polylines.erase(layers[l].polylines.begin() + pIdx);
                }
            }
        }
    }

    m_viewport2D->setLayers(layers);
    onVectorsModified();
    onRunVectorDoctor(scope, tolerance);
    statusBar()->showMessage(tr("Vector Doctor: Deleted %1 duplicate coincident vectors.").arg(delCount), 4000);
}

void MainWindow::pushBitmapUndo(const QString& desc) {
    m_bitmapController->pushBitmapUndo(desc);
}

void MainWindow::syncBitmapLayersToViews() {
    m_bitmapController->syncBitmapLayersToViews();
}

void MainWindow::importBitmapImageWithDialog(const QImage& img, const QString& labelPath, const QString& undoDesc) {
    m_bitmapController->importBitmapImageWithDialog(img, labelPath, undoDesc);
}

void MainWindow::onImportBitmapImage() {
    m_bitmapController->onImportBitmapImage();
}

void MainWindow::onPasteBitmapFromClipboard() {
    m_bitmapController->onPasteBitmapFromClipboard();
}

void MainWindow::onInvertBitmapColors() {
    m_bitmapController->onInvertBitmapColors();
}

void MainWindow::onClearAllBitmaps() {
    m_bitmapController->onClearAllBitmaps();
}

bool MainWindow::buildBitmapSourceLayer(
    int sourceMode,
    bool darkenComposite,
    core::BitmapLayer& outLayer,
    QString& outSummary
) const {
    return m_bitmapController->buildBitmapSourceLayer(sourceMode, darkenComposite, outLayer, outSummary);
}

void MainWindow::refreshVectorizeContext(const VectorizeBitmapConfig& cfg) {
    m_bitmapController->refreshVectorizeContext(cfg);
}

std::vector<core::Polyline> MainWindow::runVectorizeTrace(const VectorizeBitmapConfig& cfg, bool isPreview) {
    return m_bitmapController->runVectorizeTrace(cfg, isPreview);
}

void MainWindow::onBitmapToVectorRequested() {
    m_bitmapController->onBitmapToVectorRequested();
}

void MainWindow::onBitmapToReliefRequested() {
    m_bitmapController->onBitmapToReliefRequested();
}

std::vector<db::ToolDefinition> MainWindow::loadHalftoneToolsFromDb() const {
    return m_bitmapController->loadHalftoneToolsFromDb();
}

void MainWindow::refreshHalftoneContext(const HalftoneConfig& cfg) {
    m_bitmapController->refreshHalftoneContext(cfg);
}

void MainWindow::updateHalftonePreviewAndEstimate(const HalftoneConfig& cfg, bool updatePreview) {
    m_bitmapController->updateHalftonePreviewAndEstimate(cfg, updatePreview);
}

void MainWindow::onHalftoneRequested(bool preferToolpathMode) {
    m_bitmapController->onHalftoneRequested(preferToolpathMode);
}

void MainWindow::executeHalftone(const HalftoneConfig& cfg) {
    m_bitmapController->executeHalftone(cfg);
}

void MainWindow::onSmoothReliefRequested() {
    m_reliefController->onSmoothReliefRequested();
}

void MainWindow::onShapeEditorRequested() {
    m_reliefController->onShapeEditorRequested();
}

void MainWindow::onExtrudeReliefRequested() {
    m_reliefController->onExtrudeReliefRequested();
}

void MainWindow::onTwoRailSweepRequested() {
    m_reliefController->onTwoRailSweepRequested();
}

void MainWindow::onSpinTurnRequested() {
    m_reliefController->onSpinTurnRequested();
}

void MainWindow::onWeaveReliefRequested() {
    m_reliefController->onWeaveReliefRequested();
}

void MainWindow::onTextureReliefRequested() {
    m_reliefController->onTextureReliefRequested();
}

void MainWindow::onOffsetReliefRequested() {
    m_reliefController->onOffsetReliefRequested();
}

void MainWindow::onEmbossReliefRequested() {
    m_reliefController->onEmbossReliefRequested();
}

void MainWindow::onZeroReliefRequested(relief::ZeroVectorScope initialScope) {
    m_reliefController->onZeroReliefRequested(initialScope);
}

void MainWindow::onSculptRequested(relief::BrushType initialBrush) {
    m_reliefController->onSculptRequested(initialBrush);
}

void MainWindow::rebindActiveSculptSession(bool preserveBaseline) {
    m_reliefController->rebindActiveSculptSession(preserveBaseline);
}

void MainWindow::endSculptSession() {
    m_reliefController->endSculptSession();
}

void MainWindow::refreshSculptClipMask() {
    m_reliefController->refreshSculptClipMask();
}

void MainWindow::startSculptStroke(double worldX, double worldY) {
    m_reliefController->startSculptStroke(worldX, worldY);
}

void MainWindow::moveSculptStroke(double worldX, double worldY) {
    m_reliefController->moveSculptStroke(worldX, worldY);
}

void MainWindow::finishSculptStroke() {
    m_reliefController->finishSculptStroke();
}

std::vector<core::Polyline> MainWindow::selectedClosedVectorsForRelief() const {
    return m_reliefController->selectedClosedVectorsForRelief();
}

void MainWindow::refreshReliefFromImageContext(const ReliefFromImageConfig& cfg) {
    m_reliefController->refreshReliefFromImageContext(cfg);
}

void MainWindow::applyReliefPreviewToViewports(
    const relief::HeightfieldMatrix& candidateActiveMatrix,
    std::optional<relief::HeightfieldMatrix> precomputedComposite,
    std::optional<MeshGeometryBuffers> prebuiltBuffers
) {
    m_reliefController->applyReliefPreviewToViewports(candidateActiveMatrix, std::move(precomputedComposite), std::move(prebuiltBuffers));
}

void MainWindow::syncPendingReliefPreviewToVisibleViewports() {
    m_reliefController->syncPendingReliefPreviewToVisibleViewports();
}

void MainWindow::cancelActiveReliefPreview() {
    m_reliefController->cancelActiveReliefPreview();
}

void MainWindow::enterSideBySideForModelingTool() {
    if (m_viewLayout == ViewLayout::Tabbed) {
        m_restoreTabbed2DOnToolDismiss = true;
        setViewLayout(ViewLayout::SideBySide);
    }
}

void MainWindow::dismissActiveToolPanelToAssistant(bool clearTransientSlots) {
    endSculptSession();
    if (m_viewport2D) {
        m_viewport2D->setDirectionalToolsOverlay(false);
        m_viewport2D->clearInteractiveHalftonePreview();
    }
    cancelActiveReliefPreview();
    if (m_toolSettingsDock) {
        if (clearTransientSlots) {
            m_toolSettingsDock->setHalftonePreviewActive(false);
            m_toolSettingsDock->setVectorizePreviewActive(false);
            m_toolSettingsDock->resetExtrudeReliefConfig();
            m_toolSettingsDock->resetTwoRailSweepConfig();
            m_toolSettingsDock->resetSpinTurnConfig();
            m_toolSettingsDock->resetWeaveReliefConfig();
            m_toolSettingsDock->resetTextureReliefConfig();
            m_toolSettingsDock->resetOffsetReliefConfig();
            m_toolSettingsDock->resetEmbossReliefConfig();
            m_toolSettingsDock->resetZeroReliefConfig();
        }
        if (m_toolSettingsDock->currentPanel() != ActivePanel::Empty) {
            m_toolSettingsDock->showPanel(ActivePanel::Empty);
        }
    }
    if (m_restoreTabbed2DOnToolDismiss) {
        m_restoreTabbed2DOnToolDismiss = false;
        setViewLayout(ViewLayout::Tabbed);
        setViewCurrentIndex(0);
    }
    if (m_leftPrimaryTabs && m_assistantDock) {
        m_leftPrimaryTabs->setCurrentWidget(m_assistantDock);
        m_assistantDock->show();
        m_assistantDock->raise();
    }
}

void MainWindow::updateReliefFromImagePreview(const ReliefFromImageConfig& cfg) {
    m_reliefController->updateReliefFromImagePreview(cfg);
}

void MainWindow::applyReliefFromImage(const ReliefFromImageConfig& cfg) {
    m_reliefController->applyReliefFromImage(cfg);
}

void MainWindow::updateSmoothReliefPreview(const SmoothReliefConfig& cfg) {
    m_reliefController->updateSmoothReliefPreview(cfg);
}

void MainWindow::applySmoothRelief(const SmoothReliefConfig& cfg) {
    m_reliefController->applySmoothRelief(cfg);
}

void MainWindow::updateShapeEditorPreview(const ShapeEditorConfig& cfg) {
    m_reliefController->updateShapeEditorPreview(cfg);
}


void MainWindow::applyShapeEditor(const ShapeEditorConfig& cfg) {
    m_reliefController->applyShapeEditor(cfg);
}

void MainWindow::updateExtrudeReliefPreview(const ExtrudeReliefConfig& cfg) {
    m_reliefController->updateExtrudeReliefPreview(cfg);
}


void MainWindow::applyExtrudeRelief(const ExtrudeReliefConfig& cfg) {
    m_reliefController->applyExtrudeRelief(cfg);
}

void MainWindow::updateTwoRailSweepPreview(const TwoRailSweepUiConfig& cfg) {
    m_reliefController->updateTwoRailSweepPreview(cfg);
}


void MainWindow::applyTwoRailSweep(const TwoRailSweepUiConfig& cfg) {
    m_reliefController->applyTwoRailSweep(cfg);
}

void MainWindow::runReliefToolPreview(
    bool livePreview,
    bool validConfig,
    uint64_t& readyGenOut,
    std::function<bool(relief::HeightfieldMatrix&, const core::StockMaterial&)> computeFn,
    std::function<void(uint64_t)> onReadyUi
) {
    m_reliefController->runReliefToolPreview(livePreview, validConfig, readyGenOut, std::move(computeFn), std::move(onReadyUi));
}

bool MainWindow::commitReliefToolApply(
    const QString& undoTitle,
    uint64_t& readyGen,
    bool previewMatches,
    std::function<bool(relief::HeightfieldMatrix&, const core::StockMaterial&)> computeFn,
    const QString& statusMsg
) {
    return m_reliefController->commitReliefToolApply(undoTitle, readyGen, previewMatches, std::move(computeFn), statusMsg);
}


void MainWindow::updateSpinTurnPreview(const SpinTurnUiConfig& cfg) {
    m_reliefController->updateSpinTurnPreview(cfg);
}

void MainWindow::applySpinTurn(const SpinTurnUiConfig& cfg) {
    m_reliefController->applySpinTurn(cfg);
}

void MainWindow::updateWeaveReliefPreview(const WeaveReliefUiConfig& cfg) {
    m_reliefController->updateWeaveReliefPreview(cfg);
}

void MainWindow::applyWeaveRelief(const WeaveReliefUiConfig& cfg) {
    m_reliefController->applyWeaveRelief(cfg);
}


void MainWindow::updateTextureReliefPreview(const TextureReliefUiConfig& cfg) {
    m_reliefController->updateTextureReliefPreview(cfg);
}

void MainWindow::applyTextureRelief(const TextureReliefUiConfig& cfg) {
    m_reliefController->applyTextureRelief(cfg);
}

void MainWindow::updateOffsetReliefPreview(const OffsetReliefUiConfig& cfg) {
    m_reliefController->updateOffsetReliefPreview(cfg);
}

void MainWindow::applyOffsetRelief(const OffsetReliefUiConfig& cfg) {
    m_reliefController->applyOffsetRelief(cfg);
}

void MainWindow::updateEmbossReliefPreview(const EmbossReliefUiConfig& cfg) {
    m_reliefController->updateEmbossReliefPreview(cfg);
}

void MainWindow::applyEmbossRelief(const EmbossReliefUiConfig& cfg) {
    m_reliefController->applyEmbossRelief(cfg);
}

void MainWindow::updateScaleReliefPreview(const ScaleReliefUiConfig& cfg) {
    m_reliefController->updateScaleReliefPreview(cfg);
}

void MainWindow::applyScaleRelief(const ScaleReliefUiConfig& cfg) {
    m_reliefController->applyScaleRelief(cfg);
}

void MainWindow::updateZeroReliefPreview(const ZeroReliefUiConfig& cfg) {
    m_reliefController->updateZeroReliefPreview(cfg);
}

void MainWindow::applyZeroRelief(const ZeroReliefUiConfig& cfg) {
    m_reliefController->applyZeroRelief(cfg);
}

void MainWindow::pushReliefUndo(const QString& desc) {
    m_document.pushReliefUndo(desc);
    markToolpathsOutdated(false, true);
}

void MainWindow::pushToolpathUndo(const QString& desc) {
    GlobalActionRecord rec;
    rec.domain = ActionDomain::Toolpath;
    rec.description = desc;
    rec.savedToolpaths = m_document.toolpaths();
    m_globalUndoHistory.push_back(std::move(rec));
    m_globalRedoHistory.clear();
}

void MainWindow::onVectorUndoPushed() {
    GlobalActionRecord rec;
    rec.domain = ActionDomain::Vector;
    rec.description = tr("Vector edit");
    m_globalUndoHistory.push_back(std::move(rec));
    m_globalRedoHistory.clear();
}

MainWindow::GlobalActionRecord MainWindow::captureWholeModelRecord(const QString& desc) const {
    GlobalActionRecord rec;
    rec.domain = ActionDomain::WholeModel;
    rec.description = desc;
    rec.savedLayers = m_viewport2D ? m_viewport2D->layers() : m_document.layers();
    rec.savedBitmapLayers = m_document.bitmapLayers();
    rec.savedActiveBitmapIndex = m_document.activeBitmapLayerIndex();
    rec.savedStock = m_viewport2D ? m_viewport2D->stockMaterial() : m_document.stock();
    rec.savedReliefStack = m_document.reliefStack();
    rec.savedToolpaths = m_document.toolpaths();
    rec.hasToolpathsSnapshot = true;
    rec.savedTextEntities = m_document.textEntities();
    rec.hasTextEntitiesSnapshot = true;
    if (m_viewport2D) {
        rec.savedHGuidelines = m_viewport2D->horizontalGuidelines();
        rec.savedVGuidelines = m_viewport2D->verticalGuidelines();
        rec.savedHGuidelinesLocked = m_viewport2D->horizontalGuidelinesLocked();
        rec.savedVGuidelinesLocked = m_viewport2D->verticalGuidelinesLocked();
        rec.hasGuidelinesSnapshot = true;
    }
    return rec;
}

void MainWindow::restoreWholeModelRecord(const GlobalActionRecord& rec) {
    if (m_viewport2D) {
        m_viewport2D->setLayers(rec.savedLayers, false);
        if (rec.hasGuidelinesSnapshot) {
            m_viewport2D->setGuidelines(rec.savedHGuidelines, rec.savedVGuidelines,
                                        rec.savedHGuidelinesLocked, rec.savedVGuidelinesLocked);
        }
        m_viewport2D->setStockMaterial(rec.savedStock);
    }
    m_document.layers() = rec.savedLayers;
    if (rec.hasTextEntitiesSnapshot) {
        m_document.setTextEntities(rec.savedTextEntities);
    }
    m_document.setBitmapLayers(rec.savedBitmapLayers);
    m_document.setActiveBitmapLayerIndex(rec.savedActiveBitmapIndex);
    applyStockMaterialSync(rec.savedStock, false);
    m_document.reliefStack() = rec.savedReliefStack;

    if (rec.hasToolpathsSnapshot) {
        m_document.setToolpaths(rec.savedToolpaths);
        if (m_toolpathDock) {
            m_toolpathDock->setToolpaths(m_document.toolpaths(), m_toolpathDock->selectedToolpathId());
        }
        if (m_viewport2D) {
            m_viewport2D->setToolpaths(m_document.toolpaths());
        }
        if (m_viewport3D) {
            m_viewport3D->setToolpaths(m_document.toolpaths());
        }
        syncSaveToolpathsDialog();
    }
    if (m_viewport3D) {
        m_viewport3D->setVectorLayers(m_document.layers());
    }

    syncReliefToViewport();
    syncBitmapLayersToViews();
    if (m_reliefLayersDock) m_reliefLayersDock->refresh();
    if (m_vectorLayersDock && m_viewport2D) m_vectorLayersDock->setLayers(m_viewport2D->layers());
    updateTitle();
}

namespace {

void restoreBitmapLayersPreservingLocks(core::ProjectDocument& doc,
                                        std::vector<core::BitmapLayer> layers,
                                        size_t activeIndex) {
    std::unordered_map<int, bool> curLocks;
    for (const auto& cur : doc.bitmapLayers()) {
        curLocks[cur.id] = cur.locked;
    }
    for (auto& l : layers) {
        auto it = curLocks.find(l.id);
        l.locked = (it != curLocks.end()) ? it->second : true;
    }
    doc.setBitmapLayers(std::move(layers));
    doc.setActiveBitmapLayerIndex(activeIndex);
}

} // namespace

void MainWindow::onUndo() {
    if (!m_isModelOpen) return;

    if (!m_globalUndoHistory.empty()) {
        GlobalActionRecord top = std::move(m_globalUndoHistory.back());
        m_globalUndoHistory.pop_back();

        if (top.domain == ActionDomain::Relief) {
            const QString desc = m_document.lastReliefUndoDescription();
            if (m_document.undoRelief()) {
                GlobalActionRecord redoRec;
                redoRec.domain = ActionDomain::Relief;
                redoRec.description = desc;
                m_globalRedoHistory.push_back(std::move(redoRec));

                syncReliefToViewport();
                if (m_reliefLayersDock) m_reliefLayersDock->refresh();
                updateTitle();
                statusBar()->showMessage(tr("Undo 3D Relief: %1").arg(desc.isEmpty() ? tr("Operation") : desc), 3000);
                return;
            }
        } else if (top.domain == ActionDomain::Bitmap) {
            GlobalActionRecord redoRec;
            redoRec.domain = ActionDomain::Bitmap;
            redoRec.description = top.description;
            redoRec.savedBitmapLayers = m_document.bitmapLayers();
            redoRec.savedActiveBitmapIndex = m_document.activeBitmapLayerIndex();
            m_globalRedoHistory.push_back(std::move(redoRec));

            restoreBitmapLayersPreservingLocks(m_document, std::move(top.savedBitmapLayers), top.savedActiveBitmapIndex);
            syncBitmapLayersToViews();
            statusBar()->showMessage(tr("Undo bitmap: %1").arg(top.description), 3000);
            return;
        } else if (top.domain == ActionDomain::Vector) {
            if (m_viewport2D && m_viewport2D->canUndo()) {
                m_viewport2D->undo();
                GlobalActionRecord redoRec;
                redoRec.domain = ActionDomain::Vector;
                redoRec.description = top.description;
                m_globalRedoHistory.push_back(std::move(redoRec));

                m_document.layers() = m_viewport2D->layers();
                m_document.stock() = m_viewport2D->stockMaterial();
                if (m_vectorLayersDock) m_vectorLayersDock->setLayers(m_viewport2D->layers());
                updateTitle();
                statusBar()->showMessage(tr("Undo vector edit."), 3000);
                return;
            }
        } else if (top.domain == ActionDomain::Toolpath) {
            GlobalActionRecord redoRec;
            redoRec.domain = ActionDomain::Toolpath;
            redoRec.description = top.description;
            redoRec.savedToolpaths = m_document.toolpaths();
            m_globalRedoHistory.push_back(std::move(redoRec));

            m_document.setToolpaths(top.savedToolpaths);
            if (m_toolpathDock) m_toolpathDock->setToolpaths(m_document.toolpaths());
            if (m_viewport2D) {
                m_viewport2D->setToolpaths(m_document.toolpaths());
                m_viewport2D->update();
            }
            if (m_viewport3D) {
                m_viewport3D->setToolpaths(m_document.toolpaths());
                m_viewport3D->update();
            }
            syncSaveToolpathsDialog();
            updateTitle();
            statusBar()->showMessage(tr("Undo toolpath: %1").arg(top.description), 3000);
            return;
        } else if (top.domain == ActionDomain::WholeModel) {
            GlobalActionRecord redoRec = captureWholeModelRecord(top.description);
            m_globalRedoHistory.push_back(std::move(redoRec));
            restoreWholeModelRecord(top);
            statusBar()->showMessage(tr("Undo: %1").arg(top.description), 3000);
            return;
        }
    }

    // Fallback if global history was empty or desynchronized:
    if (m_document.canUndoRelief()) {
        const QString desc = m_document.lastReliefUndoDescription();
        if (m_document.undoRelief()) {
            syncReliefToViewport();
            if (m_reliefLayersDock) m_reliefLayersDock->refresh();
            updateTitle();
            statusBar()->showMessage(tr("Undo 3D Relief: %1").arg(desc.isEmpty() ? tr("Operation") : desc), 3000);
            return;
        }
    }
    if (m_viewport2D && m_viewport2D->canUndo()) {
        m_viewport2D->undo();
        m_document.layers() = m_viewport2D->layers();
        m_document.stock() = m_viewport2D->stockMaterial();
        if (m_vectorLayersDock) m_vectorLayersDock->setLayers(m_viewport2D->layers());
        updateTitle();
        statusBar()->showMessage(tr("Undo vector edit."), 3000);
        return;
    }
}

void MainWindow::onRedo() {
    if (!m_isModelOpen) return;

    if (!m_globalRedoHistory.empty()) {
        GlobalActionRecord top = std::move(m_globalRedoHistory.back());
        m_globalRedoHistory.pop_back();

        if (top.domain == ActionDomain::Relief) {
            const QString desc = m_document.lastReliefRedoDescription();
            if (m_document.redoRelief()) {
                GlobalActionRecord undoRec;
                undoRec.domain = ActionDomain::Relief;
                undoRec.description = desc;
                m_globalUndoHistory.push_back(std::move(undoRec));

                syncReliefToViewport();
                if (m_reliefLayersDock) m_reliefLayersDock->refresh();
                updateTitle();
                statusBar()->showMessage(tr("Redo 3D Relief: %1").arg(desc.isEmpty() ? tr("Operation") : desc), 3000);
                return;
            }
        } else if (top.domain == ActionDomain::Bitmap) {
            GlobalActionRecord undoRec;
            undoRec.domain = ActionDomain::Bitmap;
            undoRec.description = top.description;
            undoRec.savedBitmapLayers = m_document.bitmapLayers();
            undoRec.savedActiveBitmapIndex = m_document.activeBitmapLayerIndex();
            m_globalUndoHistory.push_back(std::move(undoRec));

            restoreBitmapLayersPreservingLocks(m_document, std::move(top.savedBitmapLayers), top.savedActiveBitmapIndex);
            syncBitmapLayersToViews();
            statusBar()->showMessage(tr("Redo bitmap: %1").arg(top.description), 3000);
            return;
        } else if (top.domain == ActionDomain::Vector) {
            if (m_viewport2D && m_viewport2D->canRedo()) {
                m_viewport2D->redo();
                GlobalActionRecord undoRec;
                undoRec.domain = ActionDomain::Vector;
                undoRec.description = top.description;
                m_globalUndoHistory.push_back(std::move(undoRec));

                m_document.layers() = m_viewport2D->layers();
                m_document.stock() = m_viewport2D->stockMaterial();
                if (m_vectorLayersDock) m_vectorLayersDock->setLayers(m_viewport2D->layers());
                updateTitle();
                statusBar()->showMessage(tr("Redo vector edit."), 3000);
                return;
            }
        } else if (top.domain == ActionDomain::Toolpath) {
            GlobalActionRecord undoRec;
            undoRec.domain = ActionDomain::Toolpath;
            undoRec.description = top.description;
            undoRec.savedToolpaths = m_document.toolpaths();
            m_globalUndoHistory.push_back(std::move(undoRec));

            m_document.setToolpaths(top.savedToolpaths);
            if (m_toolpathDock) m_toolpathDock->setToolpaths(m_document.toolpaths());
            if (m_viewport2D) {
                m_viewport2D->setToolpaths(m_document.toolpaths());
                m_viewport2D->update();
            }
            if (m_viewport3D) {
                m_viewport3D->setToolpaths(m_document.toolpaths());
                m_viewport3D->update();
            }
            syncSaveToolpathsDialog();
            updateTitle();
            statusBar()->showMessage(tr("Redo toolpath: %1").arg(top.description), 3000);
            return;
        } else if (top.domain == ActionDomain::WholeModel) {
            GlobalActionRecord undoRec = captureWholeModelRecord(top.description);
            m_globalUndoHistory.push_back(std::move(undoRec));
            restoreWholeModelRecord(top);
            statusBar()->showMessage(tr("Redo: %1").arg(top.description), 3000);
            return;
        }
    }

    // Fallback if global redo history was empty:
    if (m_document.canRedoRelief()) {
        const QString desc = m_document.lastReliefRedoDescription();
        if (m_document.redoRelief()) {
            syncReliefToViewport();
            if (m_reliefLayersDock) m_reliefLayersDock->refresh();
            updateTitle();
            statusBar()->showMessage(tr("Redo 3D Relief: %1").arg(desc.isEmpty() ? tr("Operation") : desc), 3000);
            return;
        }
    }
    if (m_viewport2D && m_viewport2D->canRedo()) {
        m_viewport2D->redo();
        m_document.layers() = m_viewport2D->layers();
        m_document.stock() = m_viewport2D->stockMaterial();
        if (m_vectorLayersDock) m_vectorLayersDock->setLayers(m_viewport2D->layers());
        updateTitle();
        statusBar()->showMessage(tr("Redo vector edit."), 3000);
        return;
    }
}

void MainWindow::onDelete() {
    if (!m_isModelOpen) return;
    QWidget* fw = QApplication::focusWidget();
    if (fw) {
        if (m_toolpathDock && (fw == m_toolpathDock || m_toolpathDock->isAncestorOf(fw))) {
            m_toolpathDock->onDeleteSelected();
            return;
        }
        if (m_vectorLayersDock && (fw == m_vectorLayersDock || m_vectorLayersDock->isAncestorOf(fw))) {
            m_vectorLayersDock->onDeleteLayer();
            return;
        }
        if (m_reliefLayersDock && (fw == m_reliefLayersDock || m_reliefLayersDock->isAncestorOf(fw))) {
            m_reliefLayersDock->onDeleteLayer();
            return;
        }
        if (m_bitmapLayersDock && (fw == m_bitmapLayersDock || m_bitmapLayersDock->isAncestorOf(fw))) {
            m_bitmapLayersDock->onDeleteLayer(true);
            return;
        }
    }
    if (m_viewport2D) {
        m_viewport2D->handleDeleteAction();
    }
}

void MainWindow::onNewProject() {
    m_fileController->onNewProject();
}

void MainWindow::onOpenProject() {
    m_fileController->onOpenProject();
}

void MainWindow::onOpenRecentProject(const QString& path) {
    m_fileController->onOpenRecentProject(path);
}

void MainWindow::openFileFromShell(const QString& filePath, bool confirmUnsaved) {
    m_fileController->openFileFromShell(filePath, confirmUnsaved);
}

void MainWindow::recordRecentProject(const QString& path) {
    m_fileController->recordRecentProject(path);
}

void MainWindow::updateRecentFilesMenu() {
    m_fileController->updateRecentFilesMenu();
}

void MainWindow::clearRecentFiles() {
    m_fileController->clearRecentFiles();
}

void MainWindow::onImportVectors() {
    m_fileController->onImportVectors();
}

void MainWindow::onVectorLibrary() {
    m_fileController->onVectorLibrary();
}

void MainWindow::onSaveSelectionToVectorLibrary() {
    m_fileController->onSaveSelectionToVectorLibrary();
}

void MainWindow::onExportVectors() {
    m_fileController->onExportVectors();
}

void MainWindow::onSaveProject() {
    m_fileController->onSaveProject();
}

void MainWindow::onSaveProjectAs() {
    m_fileController->onSaveProjectAs();
}

void MainWindow::onModelSetSize() {
    if (!m_viewport2D) return;
    ModelSizeDialog dlg(this, m_document.stock());
    if (dlg.exec() != QDialog::Accepted) return;

    m_viewport2D->resizeModel(dlg.getNewWidth(), dlg.getNewHeight(), dlg.getNewThickness(), dlg.getAnchor());
    if (dlg.getResolution() != m_document.stock().resolutionLevel) {
        m_viewport2D->setModelResolution(dlg.getResolution());
    }
}

void MainWindow::onModelFitToVectors() {
    if (!m_viewport2D) return;
    const bool hasSelection = !m_viewport2D->selectedPolylineIndices().empty();
    FitModelDialog dlg(this, hasSelection, m_document.stock().unit);
    if (dlg.exec() != QDialog::Accepted) return;

    const bool success = m_viewport2D->fitModelToVectors(dlg.getMargin(), dlg.isSelectedOnly());
    if (!success) {
        QMessageBox::information(this, tr("Fit Model to Vectors"),
            tr("No vectors found to calculate bounding box."));
    }
}

void MainWindow::onModelSetPosition() {
    if (!m_viewport2D) return;
    ModelPositionDialog dlg(this, m_document.stock().origin);
    if (dlg.exec() != QDialog::Accepted) return;

    if (m_viewport2D->stockMaterial() != m_document.stock()) {
        m_viewport2D->setStockMaterial(m_document.stock());
    }
    const auto oldBounds = m_viewport2D->stockMaterial().physicalBounds();
    m_viewport2D->setModelOrigin(dlg.getOrigin());
    const auto newBounds = m_viewport2D->stockMaterial().physicalBounds();
    const double dx = newBounds.minPoint.x - oldBounds.minPoint.x;
    const double dy = newBounds.minPoint.y - oldBounds.minPoint.y;
    if (std::abs(dx) > 1e-9 || std::abs(dy) > 1e-9) {
        m_document.layers() = m_viewport2D->layers();
        m_document.translateTextEntities(dx, dy);
        markToolpathsOutdated(true, true);
    }
}

void MainWindow::onModelAdjustResolution() {
    if (!m_viewport2D) return;
    bool ok = false;
    const int currentRes = m_document.stock().resolutionLevel;
    const int newRes = QInputDialog::getInt(this,
        tr("Adjust Resolution"),
        tr("3D Relief Resolution Level (points along longer edge):"),
        currentRes > 0 ? currentRes : 2000, 500, 10000, 100, &ok);
    if (ok && newRes > 0) {
        m_viewport2D->setModelResolution(newRes);
    }
}

void MainWindow::onModelAddBorder() {
    if (!m_viewport2D) return;
    ModelAddBorderDialog dlg(this, m_viewport2D->stockMaterial());
    if (dlg.exec() != QDialog::Accepted) return;

    m_viewport2D->addModelBorder(dlg.leftBorder(), dlg.rightBorder(), dlg.topBorder(), dlg.bottomBorder());
}

void MainWindow::onModelCrop() {
    if (!m_isModelOpen || !m_viewport2D) return;

    const auto selected = m_viewport2D->getSelectedPolylines();
    std::vector<core::Polyline> closedVecs;
    for (const auto& poly : selected) {
        if (poly.isClosed() && (poly.pointCount() >= 3 || (poly.pointCount() >= 2 && poly.hasCurves()))) {
            closedVecs.push_back(poly);
        }
    }
    if (closedVecs.empty()) {
        QMessageBox::information(this, tr("Crop Model"),
                                 tr("Please select at least one closed vector to crop the model."));
        return;
    }

    GlobalActionRecord rec = captureWholeModelRecord(tr("Crop Model"));

    m_document.layers() = m_viewport2D->layers();
    m_document.stock() = m_viewport2D->stockMaterial();
    std::vector<double> hGuides = m_viewport2D->horizontalGuidelines();
    std::vector<double> vGuides = m_viewport2D->verticalGuidelines();

    const auto res = m_document.cropModel(closedVecs, &hGuides, &vGuides);
    if (!res.success) {
        QMessageBox::information(this, tr("Crop Model"), res.errorMessage);
        return;
    }

    m_globalUndoHistory.push_back(std::move(rec));
    m_globalRedoHistory.clear();

    m_vectorizeCache.valid = false;
    m_reliefImageCache.valid = false;

    m_viewport2D->setLayers(m_document.layers(), false);
    m_viewport2D->setGuidelines(hGuides, vGuides,
                                m_viewport2D->horizontalGuidelinesLocked(),
                                m_viewport2D->verticalGuidelinesLocked());
    m_viewport2D->setStockMaterial(m_document.stock());
    applyStockMaterialSync(m_document.stock(), false);
    m_viewport2D->setToolpaths(m_document.toolpaths());
    if (m_viewport3D) {
        m_viewport3D->setVectorLayers(m_document.layers());
        m_viewport3D->setToolpaths(m_document.toolpaths());
    }

    syncReliefToViewport();
    syncBitmapLayersToViews();
    if (m_reliefLayersDock) m_reliefLayersDock->refresh();
    if (m_vectorLayersDock) m_vectorLayersDock->setLayers(m_viewport2D->layers());
    if (m_toolpathDock) {
        m_toolpathDock->setToolpaths(m_document.toolpaths(), m_toolpathDock->selectedToolpathId());
    }
    syncSaveToolpathsDialog();
    m_viewport2D->zoomToFit();
    updateTitle();

    statusBar()->showMessage(
        tr("Model cropped to %1 × %2 mm.")
            .arg(m_document.stock().width, 0, 'f', 2)
            .arg(m_document.stock().height, 0, 'f', 2),
        4000);
}

void MainWindow::onModelRotate(double angleDeg) {
    if (std::abs(angleDeg) < 1e-6) return;
    if (!m_viewport2D) return;

    QString desc = tr("Rotate Model %1°").arg(angleDeg, 0, 'f', 0);

    // 1. Record global undo state
    GlobalActionRecord rec;
    rec.domain = ActionDomain::WholeModel;
    rec.description = desc;
    rec.savedLayers = m_viewport2D->layers();
    rec.savedBitmapLayers = m_document.bitmapLayers();
    rec.savedActiveBitmapIndex = m_document.activeBitmapLayerIndex();
    rec.savedStock = m_viewport2D->stockMaterial();
    rec.savedReliefStack = m_document.reliefStack();
    m_globalUndoHistory.push_back(std::move(rec));
    m_globalRedoHistory.clear();

    const core::Point2D oldCenter = m_viewport2D->stockMaterial().physicalBounds().center();

    // 2. Rotate 2D vectors and stock
    m_viewport2D->rotateModel(angleDeg, false);
    m_document.layers() = m_viewport2D->layers();
    m_document.stock() = m_viewport2D->stockMaterial();

    // 2b. Rotate bitmap layers in lockstep with model
    if (!m_document.bitmapLayers().empty()) {
        const core::Point2D newCenter = m_document.stock().physicalBounds().center();
        const double shiftX = newCenter.x - oldCenter.x;
        const double shiftY = newCenter.y - oldCenter.y;
        for (auto& bmp : m_document.bitmapLayers()) {
            bmp.rotateAround(angleDeg, oldCenter);
            bmp.translate(shiftX, shiftY);
        }
        syncBitmapLayersToViews();
    }

    // 3. Rotate 3D relief stack (both front and back layers)
    if (m_document.hasRelief()) {
        int turns = 0;
        double normAngle = std::fmod(std::fmod(angleDeg, 360.0) + 360.0, 360.0);
        if (std::abs(normAngle - 270.0) < 1e-3) {
            turns = 1; // 270 deg CCW == -90 deg == 90 deg CW
        } else if (std::abs(normAngle - 90.0) < 1e-3) {
            turns = 3; // 90 deg CCW
        } else if (std::abs(normAngle - 180.0) < 1e-3) {
            turns = 2; // 180 deg
        }
        if (turns != 0) {
            m_document.reliefStack().rotate90(turns);
            syncReliefToViewport();
            if (m_reliefLayersDock) m_reliefLayersDock->refresh();
        }
    }

    m_document.markDirty();
    updateTitle();
    statusBar()->showMessage(desc, 3000);
}

void MainWindow::onModelMirror(bool horizontal, bool vertical) {
    if (!horizontal && !vertical) return;
    if (!m_viewport2D) return;

    QString desc = tr("Mirror Model %1%2")
        .arg(horizontal ? tr("Horizontal ") : QString())
        .arg(vertical ? tr("Vertical") : QString());

    // 1. Record global undo state
    GlobalActionRecord rec;
    rec.domain = ActionDomain::WholeModel;
    rec.description = desc;
    rec.savedLayers = m_viewport2D->layers();
    rec.savedBitmapLayers = m_document.bitmapLayers();
    rec.savedActiveBitmapIndex = m_document.activeBitmapLayerIndex();
    rec.savedStock = m_viewport2D->stockMaterial();
    rec.savedReliefStack = m_document.reliefStack();
    m_globalUndoHistory.push_back(std::move(rec));
    m_globalRedoHistory.clear();

    const core::Point2D modelCenter = m_viewport2D->stockMaterial().physicalBounds().center();

    // 2. Mirror 2D vectors and stock
    m_viewport2D->mirrorModel(horizontal, vertical, false);
    m_document.layers() = m_viewport2D->layers();
    m_document.stock() = m_viewport2D->stockMaterial();

    // 2b. Mirror bitmap layers in lockstep with model
    if (!m_document.bitmapLayers().empty()) {
        for (auto& bmp : m_document.bitmapLayers()) {
            bmp.mirrorAround(horizontal, vertical, modelCenter);
        }
        syncBitmapLayersToViews();
    }

    // 3. Mirror 3D relief stack (both front and back layers)
    if (m_document.hasRelief()) {
        m_document.reliefStack().mirror(horizontal, vertical);
        syncReliefToViewport();
        if (m_reliefLayersDock) m_reliefLayersDock->refresh();
    }

    m_document.markDirty();
    updateTitle();
    statusBar()->showMessage(desc, 3000);
}

void MainWindow::onModelInvertZ() {
    if (!m_isModelOpen || !m_viewport2D) return;

    GlobalActionRecord rec;
    rec.domain = ActionDomain::WholeModel;
    rec.description = tr("Invert Model Z");
    rec.savedLayers = m_viewport2D->layers();
    rec.savedBitmapLayers = m_document.bitmapLayers();
    rec.savedActiveBitmapIndex = m_document.activeBitmapLayerIndex();
    rec.savedStock = m_viewport2D->stockMaterial();
    rec.savedReliefStack = m_document.reliefStack();
    m_globalUndoHistory.push_back(std::move(rec));
    m_globalRedoHistory.clear();

    m_document.reliefStack().invertZ();
    markToolpathsOutdated(false, true);
    syncReliefToViewport();
    if (m_reliefLayersDock) m_reliefLayersDock->refresh();
    if (m_viewport3D) m_viewport3D->update();

    m_document.markDirty();
    updateTitle();
    statusBar()->showMessage(tr("Model Z inverted across all Front and Back relief layers."), 3000);
}

void MainWindow::onMaterialSetupRequested() {
    double reliefHeight = 0.0;
    if (m_viewport3D && m_viewport3D->hasHeightfield()) {
        const float maxZ = m_viewport3D->heightfield().maxZ();
        if (maxZ > 0.0f) {
            reliefHeight = static_cast<double>(maxZ);
        }
    }
    if (reliefHeight <= 1e-4 && m_document.stock().modelThickness > 0.0) {
        reliefHeight = m_document.stock().modelThickness;
    }

    core::StockMaterial stockToEdit = m_document.stock();
    if (reliefHeight > 0.0) {
        stockToEdit.modelThickness = reliefHeight;
        // Strictly calibrate thickness to match model height resting on zero plane:
        if (stockToEdit.thickness <= 1e-4 || stockToEdit.thickness < reliefHeight ||
            std::abs(stockToEdit.thickness - 25.0) < 1e-4) {
            stockToEdit.thickness = reliefHeight;
            stockToEdit.bottomOffset = 0.0;
            stockToEdit.topOffset = 0.0;
            stockToEdit.zZero = core::ZZeroPosition::Top;
        }
    }

    MaterialSetupDialog dlg(this, stockToEdit, reliefHeight);
    if (dlg.exec() != QDialog::Accepted) return;

    core::StockMaterial newStock = dlg.getStockMaterial();
    m_document.stock() = newStock;
    syncDocumentToViewport(false);
    if (newStock.thickness > 1e-4 && m_viewport3D) {
        m_viewport3D->setShowStockBlock(true);
    }
    statusBar()->showMessage(tr("Material setup updated (Thickness: %1 mm, Z Zero: %2).")
        .arg(newStock.thickness, 0, 'f', 2)
        .arg(newStock.zZero == core::ZZeroPosition::Top ? tr("Top") : tr("Bottom")), 4000);
}

void MainWindow::onToolDatabaseRequested() {
    ToolDatabaseDialog dlg(this);
    dlg.exec();
}

void MainWindow::onCreateCustomFormTool() {
    if (!m_isModelOpen || !m_viewport2D) {
        QMessageBox::information(this, tr("Create Custom Form Tool"),
                                 tr("Please create or open a model first."));
        return;
    }

    const auto selected = m_viewport2D->getSelectedPolylines();
    if (selected.empty()) {
        QMessageBox::warning(this, tr("Create Custom Form Tool"),
                             tr("Please select one open right half-profile vector on the 2D canvas first."));
        return;
    }
    if (selected.size() > 1) {
        QMessageBox::warning(this, tr("Create Custom Form Tool"),
                             tr("Please select only ONE open right half-profile vector (multiple vectors selected)."));
        return;
    }

    std::vector<db::FormProfileNode> probeNodes;
    double probeH = 0.0;
    double probeD = 0.0;
    std::string errMsg;
    if (!cam::CamEngine::extractRightHalfProfile(selected.front(), 0.0, probeNodes, probeH, probeD, &errMsg)) {
        QMessageBox::warning(this, tr("Invalid Form Tool Profile"),
                             translatedCoreMessage(errMsg));
        return;
    }

    QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(appData);
    const std::string dbPath = (appData + QStringLiteral("/tools.db")).toStdString();

    db::ToolDatabase tdb;
    if (!tdb.open(dbPath)) {
        QMessageBox::warning(this, tr("Create Custom Form Tool"),
                             tr("Failed to open Tool Database: %1")
                                 .arg(translatedCoreMessage(tdb.errorMessage())));
        return;
    }
    tdb.populateDefaultTools();

    FormToolDialog dlg(selected.front(), m_isLightTheme, this, tdb.getCustomGroups());
    if (dlg.exec() == QDialog::Accepted) {
        const db::ToolDefinition newTool = dlg.toolDefinition();
        const int newId = tdb.addTool(newTool);
        if (newId <= 0) {
            QMessageBox::warning(this, tr("Create Custom Form Tool"),
                                 tr("Failed to save Form Tool: %1")
                                     .arg(translatedCoreMessage(tdb.errorMessage())));
            return;
        }
        statusBar()->showMessage(tr("Saved Custom Form Tool '%1' (D = %2 mm, H = %3 mm) to Tool Database.")
            .arg(QString::fromStdString(newTool.name))
            .arg(newTool.effectiveOuterDiameter(), 0, 'f', 2)
            .arg(newTool.effectiveAutoProfileDepth(), 0, 'f', 2), 5000);
    }
}

void MainWindow::showProfileToolpathPanel(int editingToolpathId) {
    m_camController->showProfileToolpathPanel(editingToolpathId);
}

void MainWindow::showPocketToolpathPanel(int editingToolpathId) {
    m_camController->showPocketToolpathPanel(editingToolpathId);
}

void MainWindow::showVCarveToolpathPanel(int editingToolpathId) {
    m_camController->showVCarveToolpathPanel(editingToolpathId);
}

void MainWindow::showDrillingToolpathPanel(int editingToolpathId) {
    m_camController->showDrillingToolpathPanel(editingToolpathId);
}

void MainWindow::showReliefToolpathPanel(int editingToolpathId) {
    m_camController->showReliefToolpathPanel(editingToolpathId);
}

void MainWindow::showZLevelRoughingToolpathPanel(int editingToolpathId) {
    m_camController->showZLevelRoughingToolpathPanel(editingToolpathId);
}

void MainWindow::showFeatureMachiningToolpathPanel(int editingToolpathId) {
    m_camController->showFeatureMachiningToolpathPanel(editingToolpathId);
}

void MainWindow::showRoundoverToolpathPanel(int editingToolpathId) {
    m_camController->showRoundoverToolpathPanel(editingToolpathId);
}

void MainWindow::onToolpathPanelClosed() {
    m_camController->onToolpathPanelClosed();
}

void MainWindow::onEditToolpath(int id) {
    m_camController->onEditToolpath(id);
}

QString MainWindow::getUniqueToolpathName(const QString& baseName, int excludeId) const {
    return m_camController->getUniqueToolpathName(baseName, excludeId);
}

void MainWindow::onCalculateProfileToolpath(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateProfileToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateLaterProfileToolpath(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateLaterProfileToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculatePocketToolpath(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculatePocketToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateLaterPocketToolpath(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateLaterPocketToolpath(params, tool, name, editingId);
}

void MainWindow::onRefreshVCarveWidthDepth() {
    m_camController->onRefreshVCarveWidthDepth();
}

void MainWindow::onCalculateVCarveToolpath(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateVCarveToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateLaterVCarveToolpath(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateLaterVCarveToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateDrillingToolpath(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateDrillingToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateLaterDrillingToolpath(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateLaterDrillingToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateReliefToolpath(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateReliefToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateLaterReliefToolpath(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateLaterReliefToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateRoughingToolpath(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateRoughingToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateLaterRoughingToolpath(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateLaterRoughingToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateFeatureToolpath(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateFeatureToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateLaterFeatureToolpath(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateLaterFeatureToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateRoundoverToolpath(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateRoundoverToolpath(params, tool, name, editingId);
}

void MainWindow::onCalculateLaterRoundoverToolpath(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    m_camController->onCalculateLaterRoundoverToolpath(params, tool, name, editingId);
}

void MainWindow::onToolpathVisibilityChanged(int id, bool visible) {
    m_camController->onToolpathVisibilityChanged(id, visible);
}

void MainWindow::onToolpathDeleted(int id) {
    m_camController->onToolpathDeleted(id);
}

void MainWindow::onToolpathsReordered(const std::vector<int>& ids) {
    m_camController->onToolpathsReordered(ids);
}

void MainWindow::markToolpathsOutdated(bool vectorsChanged, bool reliefChanged) {
    m_camController->markToolpathsOutdated(vectorsChanged, reliefChanged);
}

bool MainWindow::recalculateToolpathsByIds(
    const std::vector<int>& ids,
    std::vector<cam::Toolpath>& outUpdated,
    QString* outError
) {
    return m_camController->recalculateToolpathsByIds(ids, outUpdated, outError);
}

void MainWindow::finalizeToolpathUpdate(int targetTpId) {
    m_camController->finalizeToolpathUpdate(targetTpId);
}

void MainWindow::syncSaveToolpathsDialog() {
    m_camController->syncSaveToolpathsDialog();
}

void MainWindow::showLegacyToolpathInfoDialog(const cam::Toolpath& tp) {
    m_camController->showLegacyToolpathInfoDialog(tp);
}

void MainWindow::onAutoFillFromLegacyReference(cam::ToolpathStrategy targetStrategy,
                                               const cam::Toolpath& legacyTp) {
    m_camController->onAutoFillFromLegacyReference(targetStrategy, legacyTp);
}

void MainWindow::applyLinkedVectorSelection(const std::vector<std::pair<size_t, size_t>>& refs,
                                            bool switchTo2DTab) {
    m_camController->applyLinkedVectorSelection(refs, switchTo2DTab);
}

void MainWindow::selectVectorRefsInViewport(const std::vector<std::pair<size_t, size_t>>& refs) {
    m_camController->selectVectorRefsInViewport(refs);
}

void MainWindow::onSaveToolpathsRequested() {
    m_camController->onSaveToolpathsRequested();
}

void MainWindow::onToolpathSummaryRequested(int toolpathId) {
    m_camController->onToolpathSummaryRequested(toolpathId);
}

void MainWindow::onSaveToolpathsTemplate() {
    m_camController->onSaveToolpathsTemplate();
}

void MainWindow::onLoadToolpathTemplate() {
    m_camController->onLoadToolpathTemplate();
}

void MainWindow::onRecalculateSelectedToolpath() {
    m_camController->onRecalculateSelectedToolpath();
}

void MainWindow::onBatchCalculateToolpaths() {
    m_camController->onBatchCalculateToolpaths();
}

void MainWindow::onSave3DViewImage() {
    m_fileController->onSave3DViewImage();
}

void MainWindow::openPrintExportDialog(bool exportPdfDefault) {
    m_fileController->openPrintExportDialog(exportPdfDefault);
}

void MainWindow::onFilePrint() {
    openPrintExportDialog(false);
}

void MainWindow::onFileExportPdf() {
    openPrintExportDialog(true);
}

nlohmann::json MainWindow::exportWorkspaceLayoutJson() const {
    WorkspaceLayoutData data;
    data.mainWindowGeometryBase64 = QString::fromLatin1(saveGeometry().toBase64());
    if (m_workspaceSplitter) {
        data.workspaceSplitterStateBase64 = QString::fromLatin1(m_workspaceSplitter->saveState().toBase64());
    }
    if (m_leftSplitter) {
        data.leftSplitterStateBase64 = QString::fromLatin1(m_leftSplitter->saveState().toBase64());
    }
    data.savedAssistantWidth = m_savedAssistantWidth;
    data.savedToolpathWidth = m_savedToolpathWidth;
    data.savedRightWidth = m_savedRightWidth;

    if (m_leftPrimaryTabs) {
        data.leftTabsOrder.clear();
        for (int i = 0; i < m_leftPrimaryTabs->count(); ++i) {
            data.leftTabsOrder << m_leftPrimaryTabs->tabText(i);
        }
    }
    if (m_rightTabs) {
        data.rightTabsOrder.clear();
        for (int i = 0; i < m_rightTabs->count(); ++i) {
            data.rightTabsOrder << m_rightTabs->tabText(i);
        }
    }
    data.viewLayout = static_cast<int>(m_viewLayout);
    data.isLightTheme = m_isLightTheme;
    return data.toJson();
}

bool MainWindow::applyWorkspaceLayoutJson(const nlohmann::json& j, bool persistToSettings) {
    WorkspaceLayoutData data;
    if (!WorkspaceLayoutData::fromJson(j, data)) {
        return false;
    }

    if (!data.mainWindowGeometryBase64.isEmpty()) {
        const QByteArray geomBytes = QByteArray::fromBase64(data.mainWindowGeometryBase64.toLatin1());
        if (!geomBytes.isEmpty()) restoreGeometry(geomBytes);
    }

    m_savedAssistantWidth = data.savedAssistantWidth;
    m_savedToolpathWidth = data.savedToolpathWidth;
    m_savedRightWidth = data.savedRightWidth;

    applyTabWidgetOrder(m_leftPrimaryTabs, data.leftTabsOrder);
    applyTabWidgetOrder(m_rightTabs, data.rightTabsOrder);

    if (m_leftSplitter && !data.leftSplitterStateBase64.isEmpty()) {
        const QByteArray lsBytes = QByteArray::fromBase64(data.leftSplitterStateBase64.toLatin1());
        if (!lsBytes.isEmpty()) m_leftSplitter->restoreState(lsBytes);
    }
    if (m_workspaceSplitter && !data.workspaceSplitterStateBase64.isEmpty()) {
        const QByteArray wsBytes = QByteArray::fromBase64(data.workspaceSplitterStateBase64.toLatin1());
        if (!wsBytes.isEmpty()) m_workspaceSplitter->restoreState(wsBytes);
    }

    setViewLayout(data.viewLayout == 1 ? ViewLayout::SideBySide : ViewLayout::Tabbed);
    if (data.isLightTheme != m_isLightTheme) {
        applyTheme(data.isLightTheme);
    }

    if (persistToSettings) {
        QSettings settings = core::AppSettings::createSettings();
        if (!data.mainWindowGeometryBase64.isEmpty()) {
            settings.setValue(QStringLiteral("mainWindowGeometry"), QByteArray::fromBase64(data.mainWindowGeometryBase64.toLatin1()));
        }
        settings.setValue(QStringLiteral("savedAssistantWidth"), m_savedAssistantWidth);
        settings.setValue(QStringLiteral("savedToolpathWidth"), m_savedToolpathWidth);
        settings.setValue(QStringLiteral("savedRightWidth"), m_savedRightWidth);
        if (!data.workspaceSplitterStateBase64.isEmpty()) {
            settings.setValue(QStringLiteral("workspaceSplitterState"), QByteArray::fromBase64(data.workspaceSplitterStateBase64.toLatin1()));
        }
        if (!data.leftSplitterStateBase64.isEmpty()) {
            settings.setValue(QStringLiteral("leftSplitterState"), QByteArray::fromBase64(data.leftSplitterStateBase64.toLatin1()));
        }
        settings.setValue(QStringLiteral("leftTabsOrder"), data.leftTabsOrder);
        settings.setValue(QStringLiteral("rightTabsOrder"), data.rightTabsOrder);
        settings.setValue(QStringLiteral("viewLayout"), data.viewLayout);
        settings.setValue(QStringLiteral("theme/is_light"), data.isLightTheme);
    }
    return true;
}

void MainWindow::resetWorkspaceLayout() {
    m_savedAssistantWidth = 260;
    m_savedToolpathWidth = 300;
    m_savedRightWidth = 280;

    if (m_leftSplitter) m_leftSplitter->show();
    if (m_leftPrimaryTabs) {
        m_leftPrimaryTabs->show();
        applyTabWidgetOrder(m_leftPrimaryTabs,
                            {tr("Assistant"), tr("Tool Settings"), tr("Toolpaths")});
        if (m_assistantDock) {
            m_assistantDock->show();
            m_leftPrimaryTabs->setCurrentWidget(m_assistantDock);
        }
        if (m_toolSettingsDock) m_toolSettingsDock->show();
        if (m_toolpathDock) m_toolpathDock->show();
    }
    if (m_rightTabs) {
        m_rightTabs->show();
        applyTabWidgetOrder(m_rightTabs,
                            {tr("Vector Layers"), tr("Relief Layers"), tr("Bitmap Layers")});
        if (m_vectorLayersDock) {
            m_vectorLayersDock->show();
            m_rightTabs->setCurrentWidget(m_vectorLayersDock);
        }
        if (m_reliefLayersDock) m_reliefLayersDock->show();
        if (m_bitmapLayersDock) m_bitmapLayersDock->show();
    }
    if (m_toolpathSettingsDock) {
        m_toolpathSettingsDock->hide();
    }

    const int totalW = m_workspaceSplitter ? m_workspaceSplitter->width() : 1200;
    const int canvasW = std::max(200, totalW - 260 - 280);
    if (m_workspaceSplitter) {
        m_workspaceSplitter->setSizes({260, canvasW, 280});
    }
    if (m_leftSplitter) {
        m_leftSplitter->setSizes({260, 0});
    }
    setViewLayout(ViewLayout::Tabbed);
    setViewCurrentIndex(0);
    statusBar()->showMessage(tr("Workspace layout reset to factory defaults."), 3000);
}

void MainWindow::onSaveWorkspaceLayout() {
    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/WorkspaceLayout"), QDir::homePath()).toString();
    QString filePath = QFileDialog::getSaveFileName(
        this,
        tr("Save Workspace Layout"),
        lastDir + QStringLiteral("/degmill_layout.json"),
        tr("DegMill Workspace Layout (*.json);;All Files (*)")
    );
    if (filePath.isEmpty()) return;
    if (!filePath.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
        filePath += QStringLiteral(".json");
    }
    settings.setValue(QStringLiteral("Paths/WorkspaceLayout"), QFileInfo(filePath).absolutePath());

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, tr("Save Workspace Layout"),
                              tr("Failed to write layout file: %1").arg(file.errorString()));
        return;
    }
    const nlohmann::json layoutJson = exportWorkspaceLayoutJson();
    file.write(QByteArray::fromStdString(layoutJson.dump(2)));
    file.close();
    statusBar()->showMessage(tr("Workspace layout saved: %1").arg(QFileInfo(filePath).fileName()), 4000);
}

void MainWindow::onLoadWorkspaceLayout() {
    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/WorkspaceLayout"), QDir::homePath()).toString();
    const QString filePath = QFileDialog::getOpenFileName(
        this,
        tr("Load Workspace Layout"),
        lastDir,
        tr("DegMill Workspace Layout (*.json);;All Files (*)")
    );
    if (filePath.isEmpty()) return;
    settings.setValue(QStringLiteral("Paths/WorkspaceLayout"), QFileInfo(filePath).absolutePath());

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::critical(this, tr("Load Workspace Layout"),
                              tr("Failed to open layout file: %1").arg(file.errorString()));
        return;
    }
    const QByteArray bytes = file.readAll();
    file.close();

    try {
        const auto j = nlohmann::json::parse(bytes.constData());
        if (!applyWorkspaceLayoutJson(j, true)) {
            QMessageBox::warning(this, tr("Invalid Layout File"),
                                 tr("The selected JSON file is not a valid DegMill workspace layout."));
            return;
        }
        statusBar()->showMessage(tr("Workspace layout loaded: %1").arg(QFileInfo(filePath).fileName()), 4000);
    } catch (const std::exception& e) {
        QMessageBox::critical(this, tr("Load Workspace Layout"),
                              tr("Failed to parse layout file: %1").arg(QString::fromUtf8(e.what())));
    }
}

void MainWindow::syncReliefToViewport() {
    m_reliefController->syncReliefToViewport();
}

void MainWindow::onImportReliefFile() {
    m_reliefController->onImportReliefFile();
}

void MainWindow::onPaste3DModel() {
    m_reliefController->onPaste3DModel();
}

void MainWindow::showPaste3DModelDialog(const relief::Mesh3D& mesh, const QString& baseName) {
    m_reliefController->showPaste3DModelDialog(mesh, baseName);
}

void MainWindow::onReliefLibrary() {
    m_reliefController->onReliefLibrary();
}

void MainWindow::onSaveActiveReliefToLibrary() {
    m_reliefController->onSaveActiveReliefToLibrary();
}

void MainWindow::onCreateBoundaryFromRelief() {
    m_reliefController->onCreateBoundaryFromRelief();
}

void MainWindow::onResetRelief() {
    m_reliefController->onResetRelief();
}

void MainWindow::onInvertRelief() {
    m_reliefController->onInvertRelief();
}

void MainWindow::onScaleRelief() {
    m_reliefController->onScaleRelief();
}

void MainWindow::onExport3DMesh() {
    m_reliefController->onExport3DMesh();
}

void MainWindow::onExportHeightfieldImage() {
    m_reliefController->onExportHeightfieldImage();
}

void MainWindow::onCreateTestDomeRelief() {
    m_reliefController->onCreateTestDomeRelief();
}

// =======================================================================
// 3D Machining Simulation Implementation
// =======================================================================

void MainWindow::setupSimulationUI() {
    m_camController->setupSimulationUI();
}

void MainWindow::updateSimulationStateUI() {
    m_camController->updateSimulationStateUI();
}

bool MainWindow::ensureSimulationBlock() {
    return m_camController->ensureSimulationBlock();
}

void MainWindow::onSimulateToolpath(bool animated) {
    m_camController->onSimulateToolpath(animated);
}

void MainWindow::onSimulateAllToolpaths() {
    m_camController->onSimulateAllToolpaths();
}

void MainWindow::onSimulateSelectToolpaths() {
    m_camController->onSimulateSelectToolpaths();
}

void MainWindow::onResetSimulation() {
    m_camController->onResetSimulation();
}

void MainWindow::onDeleteSimulation() {
    m_camController->onDeleteSimulation();
}

void MainWindow::onCreateReliefFromSimulation() {
    m_camController->onCreateReliefFromSimulation();
}

void MainWindow::onDeleteWasteMaterial() {
    m_camController->onDeleteWasteMaterial();
}

void MainWindow::onWasteMaterialClicked(double worldX, double worldY) {
    m_camController->onWasteMaterialClicked(worldX, worldY);
}

void MainWindow::onQuickGuide() {
    QMessageBox msgBox(this);
    msgBox.setWindowTitle(tr("DegMill - Quick Guide & Documentation"));
    msgBox.setTextFormat(Qt::RichText);
    msgBox.setText(tr(
        "<h3>Welcome to DegMill</h3>"
        "<p>Artistic 2.5D/3D CAD/CAM software for CNC woodworking and carving.</p>"
        "<hr>"
        "<h4>Workflow Overview:</h4>"
        "<ol style='line-height: 1.6;'>"
        "<li><b>New Model:</b> Set dimensions, resolution, and origin position (Bottom-Left or Center).</li>"
        "<li><b>Drawing Vectors:</b> Use the left Assistant panel to draw Polylines, Rectangles, Circles, Arcs, or Text.</li>"
        "<li><b>Node Editing (N):</b> Select nodes and press <b>S</b> (Smooth), <b>K</b> (Cusp), <b>C</b> (Cut), <b>L</b> (Line), <b>D</b> (Delete).</li>"
        "<li><b>Toolpaths:</b> Select vectors, click on the Toolpaths tab to create 2D Profile, Raster, or V-Carve operations.</li>"
        "<li><b>Simulation:</b> Press <b>F3</b> to inspect the 3D relief and launch solid material simulation.</li>"
        "</ol>"
    ));
    msgBox.setStyleSheet(m_isLightTheme
        ? QStringLiteral(
            "QMessageBox { background-color: #FFFFFF; color: #18181B; }"
            "QLabel { color: #18181B; font-size: 13px; }"
            "QPushButton { background-color: #D97724; color: #FFFFFF; font-weight: bold; border-radius: 4px; padding: 6px 18px; }"
            "QPushButton:hover { background-color: #B45309; }")
        : QStringLiteral(
            "QMessageBox { background-color: #212124; color: #E4E4E7; }"
            "QLabel { color: #E4E4E7; font-size: 13px; }"
            "QPushButton { background-color: #FF8C00; color: #FFFFFF; font-weight: bold; border-radius: 4px; padding: 6px 18px; }"
            "QPushButton:hover { background-color: #E07B00; }"));
    msgBox.exec();
}

void MainWindow::onUserManual() {
    const QString langCode = core::AppSettings::instance().data().languageCode;
    QDesktopServices::openUrl(core::manualUrlForLanguage(langCode));
}

void MainWindow::onWebsite() {
    QDesktopServices::openUrl(QUrl(QString::fromLatin1(core::BrandInfo::kWebsiteUrl)));
}

void MainWindow::onReportBug() {
    const QString glSummary = m_viewport3D ? m_viewport3D->openGlSummary() : QString();
    QDesktopServices::openUrl(core::bugReportUrl(glSummary));
}

void MainWindow::onSupportDonate() {
    QDesktopServices::openUrl(QUrl(QString::fromLatin1(core::BrandInfo::kSupportUrl)));
}

void MainWindow::onAbout() {
    const QString glSummary = m_viewport3D ? m_viewport3D->openGlSummary() : QString();
    AboutDialog dlg(m_isLightTheme, this, glSummary);
    dlg.exec();
}

void MainWindow::onThemeToggleRequested(bool isLight) {
    applyTheme(isLight);
    QSettings settings = core::AppSettings::createSettings();
    settings.setValue(QStringLiteral("theme/is_light"), isLight);
}

void MainWindow::onPreferences() {
    PreferencesDialog dlg(m_isLightTheme, this);
    connect(&dlg, &PreferencesDialog::settingsApplied, this, &MainWindow::applyAppSettings);
    bool shouldRestart = false;
    connect(&dlg, &PreferencesDialog::restartRequested, this, [&shouldRestart]() {
        shouldRestart = true;
    });
    dlg.exec();
    if (shouldRestart && maybeSave()) {
        const QString exePath = QCoreApplication::applicationFilePath();
        const QStringList args = QCoreApplication::arguments().mid(1);
        if (QProcess::startDetached(exePath, args)) {
            QCoreApplication::quit();
        }
    }
}

void MainWindow::applyAppSettings() {
    const auto& d = core::AppSettings::instance().data();
    if (m_canvasContainer) {
        m_canvasContainer->setDisplayUnit(d.displayUnit, core::AppSettings::decimalsForUnit(d.displayUnit));
    }
    if (m_viewport2D) {
        m_viewport2D->applyPreferences();
        core::BoundingBox2D selBbox;
        size_t nodeCount = 0;
        double totalLen = 0.0;
        const auto selectedPolys = m_viewport2D->getSelectedPolylines();
        for (const auto& poly : selectedPolys) {
            selBbox.expandToInclude(poly.boundingBox());
            nodeCount += poly.pointCount();
            totalLen += poly.totalLength();
        }
        updateSelectionStatus(selBbox, nodeCount, totalLen,
                              selectedPolys.size() == 1 ? selectedPolys.front().isClosed() : false);
    } else {
        updateSelectionStatus({}, 0, 0.0, false);
    }
    updateCoordinates(0.0, 0.0);
    if (m_toolSettingsDock) {
        m_toolSettingsDock->updateDisplayUnits();
        m_toolSettingsDock->applyDefaultPreferences();
    }
    if (m_toolpathSettingsDock) {
        m_toolpathSettingsDock->applyDefaultClearanceFromSettings(false);
    }
    if (m_saveToolpathsDialog) {
        m_saveToolpathsDialog->applyPreferencesDefaults();
    }
    if (m_lastAppliedDefault3DMaterial != d.default3DMaterial) {
        m_lastAppliedDefault3DMaterial = d.default3DMaterial;
        if (m_viewport3D) {
            m_viewport3D->setMaterialPreset(
                static_cast<MaterialPreset>(std::clamp(d.default3DMaterial, 0, 4)));
        }
    }
#ifdef _OPENMP
    static const int kInitialOmpMaxThreads = std::max(1, omp_get_max_threads());
    omp_set_num_threads(d.cpuThreads > 0 ? d.cpuThreads : kInitialOmpMaxThreads);
#endif
    applyShortcutsFromSettings();
    if (m_autoSaveTimer) {
        if (d.autoSaveIntervalMinutes > 0) {
            m_autoSaveTimer->start(d.autoSaveIntervalMinutes * 60 * 1000);
        } else {
            m_autoSaveTimer->stop();
        }
    }
}


void MainWindow::saveRecoveryDraft() {
    m_fileController->saveRecoveryDraft();
}

void MainWindow::clearRecoveryDraft() {
    m_fileController->clearRecoveryDraft();
}

void MainWindow::checkRecoveryDraft() {
    m_fileController->checkRecoveryDraft();
}

void MainWindow::applyTheme(bool isLight) {
    // Optional per-step profiling (enable with DEGMILL_THEME_PROFILE=1). No behavior change.
    const bool profile = qEnvironmentVariableIntValue("DEGMILL_THEME_PROFILE") != 0;
    QElapsedTimer profileTimer;
    profileTimer.start();
    qint64 lastMs = 0;
    const auto lap = [&](const char* step) {
        if (!profile) return;
        const qint64 now = profileTimer.elapsed();
        qInfo("[theme] %-22s %4lld ms", step, static_cast<long long>(now - lastMs));
        lastMs = now;
    };

    m_isLightTheme = isLight;
    ThemeIcon::clearCache();

    QPalette pal;
    if (isLight) {
        pal.setColor(QPalette::Window, QColor(0xF4, 0xF4, 0xF6));
        pal.setColor(QPalette::WindowText, QColor(0x18, 0x18, 0x1B));
        pal.setColor(QPalette::Base, QColor(0xFF, 0xFF, 0xFF));
        pal.setColor(QPalette::AlternateBase, QColor(0xF8, 0xFA, 0xFC));
        pal.setColor(QPalette::ToolTipBase, QColor(0xFF, 0xFF, 0xFF));
        pal.setColor(QPalette::ToolTipText, QColor(0x18, 0x18, 0x1B));
        pal.setColor(QPalette::Text, QColor(0x18, 0x18, 0x1B));
        pal.setColor(QPalette::Button, QColor(0xF1, 0xF2, 0xF4));
        pal.setColor(QPalette::ButtonText, QColor(0x18, 0x18, 0x1B));
        pal.setColor(QPalette::BrightText, Qt::red);
        pal.setColor(QPalette::Link, QColor(0xD9, 0x77, 0x24));
        pal.setColor(QPalette::Highlight, QColor(0xEE, 0xEE, 0xEE));
        pal.setColor(QPalette::HighlightedText, QColor(0x18, 0x18, 0x1B));
    } else {
        pal.setColor(QPalette::Window, QColor(45, 45, 45));
        pal.setColor(QPalette::WindowText, QColor(220, 220, 220));
        pal.setColor(QPalette::Base, QColor(30, 30, 30));
        pal.setColor(QPalette::AlternateBase, QColor(45, 45, 45));
        pal.setColor(QPalette::ToolTipBase, QColor(220, 220, 220));
        pal.setColor(QPalette::ToolTipText, QColor(220, 220, 220));
        pal.setColor(QPalette::Text, QColor(220, 220, 220));
        pal.setColor(QPalette::Button, QColor(50, 50, 50));
        pal.setColor(QPalette::ButtonText, QColor(220, 220, 220));
        pal.setColor(QPalette::BrightText, Qt::red);
        pal.setColor(QPalette::Link, QColor(42, 130, 218));
        pal.setColor(QPalette::Highlight, QColor(42, 130, 218));
        pal.setColor(QPalette::HighlightedText, Qt::white);
    }
    QApplication::setPalette(pal);
    lap("palette");

    if (m_startView) {
        m_startView->updateTheme(isLight);
        lap("startView");
    }
    if (m_toolBarThemeSwitch) {
        m_toolBarThemeSwitch->setIsLight(isLight);
    }
    if (m_canvasContainer) {
        m_canvasContainer->setTheme(isLight);
    } else if (m_viewport2D) {
        m_viewport2D->setTheme(isLight);
    }
    if (m_viewport3D) {
        m_viewport3D->setTheme(isLight);
    }
    lap("viewports");
    if (m_assistantDock) {
        m_assistantDock->updateTheme(isLight);
        lap("assistantDock");
    }
    if (m_toolpathDock) {
        m_toolpathDock->updateTheme(isLight);
        lap("toolpathDock");
    }
    if (m_toolpathSettingsDock) {
        m_toolpathSettingsDock->updateTheme(isLight);
        lap("toolpathSettingsDock");
    }
    if (m_toolSettingsDock) {
        m_toolSettingsDock->updateTheme(isLight);
        lap("toolSettingsDock");
    }
    if (m_vectorLayersDock) {
        m_vectorLayersDock->updateTheme(isLight);
        lap("vectorLayersDock");
    }
    if (m_reliefLayersDock) {
        m_reliefLayersDock->updateTheme(isLight);
        lap("reliefLayersDock");
    }
    if (m_bitmapLayersDock) {
        m_bitmapLayersDock->updateTheme(isLight);
        lap("bitmapLayersDock");
    }
    if (m_saveToolpathsDialog) {
        m_saveToolpathsDialog->updateTheme(isLight);
        lap("saveToolpathsDialog");
    }
    if (m_legacyInfoDialog) {
        m_legacyInfoDialog->updateTheme(isLight);
    }
    updateToolBarTheme(isLight);
    lap("toolbar");

    // Update view toggle and status mode indicators (dynamic content/icons)
    if (m_actBitmapInvert) {
        m_actBitmapInvert->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/bitmap/bitmap-invert.svg"), isLight));
    }
    if (m_actFilePrint) {
        m_actFilePrint->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-print.svg"), isLight));
    }
    if (m_actFileExportPdf) {
        m_actFileExportPdf->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-export-pdf.svg"), isLight));
    }
    if (m_btnTileSideBySide) {
        m_btnTileSideBySide->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/tile-side-by-side.svg"), isLight));
    }
    if (m_statusModeLabel) {
        if (isLight) {
            m_statusModeLabel->setText(tr("<span style='color: #64748B; font-weight: 500;'>MODE:</span> <span style='color: #D97724; font-weight: bold;'>SELECT (Esc)</span>"));
        } else {
            m_statusModeLabel->setText(tr("<span style='color: #71717A; font-weight: 500;'>MODE:</span> <span style='color: #D97724; font-weight: bold;'>SELECT (Esc)</span>"));
        }
    }

    // Update all dock title bars
    for (auto* bar : findChildren<DockTitleBarWidget*>()) {
        bar->updateTheme(isLight);
    }
    lap("dockTitleBars");

    if (m_viewLayout == ViewLayout::Tabbed && viewCurrentIndex() == 1) {
        update3DToolBar();
    } else {
        updateContextToolBar(m_viewport2D ? m_viewport2D->currentTool() : CanvasTool::Select);
    }
    lap("updateToolBar");

    const QString sheet = isLight ? lightStyleSheet() : darkStyleSheet();
    lap("build qss");
    if (profile) {
        qInfo("[theme] QSS size %lld chars, %lld widgets under window",
              static_cast<long long>(sheet.size()),
              static_cast<long long>(findChildren<QWidget*>().size()));
    }
    setStyleSheet(sheet);
    lap("window setStyleSheet");
    if (profile) {
        qInfo("[theme] TOTAL (sync)          %4lld ms", static_cast<long long>(profileTimer.elapsed()));
        // Time until the event loop processes the deferred polish/repaint work.
        QTimer::singleShot(0, this, [profileTimer]() {
            qInfo("[theme] until event loop idle %4lld ms", static_cast<long long>(profileTimer.elapsed()));
        });
    }
}

QString MainWindow::darkStyleSheet() const {
    return QStringLiteral(
        "QMainWindow, QStackedWidget {"
        "   background-color: #1e1e1e;"
        "}"
        "QMenuBar {"
        "   background-color: #1e1e1e;"
        "   color: #e0e0e0;"
        "   border-bottom: 1px solid #333333;"
        "}"
        "QMenuBar::item {"
        "   background-color: transparent;"
        "   padding: 4px 8px;"
        "   border-radius: 2px;"
        "}"
        "QMenuBar::item:selected {"
        "   background-color: #2A2A2E;"
        "   color: #ffffff;"
        "}"
        "QMenuBar::item:pressed {"
        "   background-color: #38383E;"
        "   color: #ffffff;"
        "}"
        "QMenuBar::item:disabled {"
        "   color: #52525B;"
        "   background-color: transparent;"
        "}"
        "QToolTip {"
        "   background-color: #2b2b2b;"
        "   color: #ffffff;"
        "   border: 1px solid #555555;"
        "   padding: 4px 8px;"
        "   font-size: 11px;"
        "   border-radius: 3px;"
        "}"
        "QMenu {"
        "   background-color: #18181B;"
        "   color: #e0e0e0;"
        "   border: 1px solid #3F3F46;"
        "   padding: 4px;"
        "}"
        "QMenu::item {"
        "   padding: 5px 24px 5px 24px;"
        "   border-radius: 2px;"
        "}"
        "QMenu::item:selected {"
        "   background-color: #2A2A2E;"
        "   color: #ffffff;"
        "}"
        "QMenu::item:disabled {"
        "   color: #666666;"
        "}"
        "QMenu::separator {"
        "   height: 1px;"
        "   background-color: #3F3F46;"
        "   margin-left: 6px;"
        "   margin-right: 6px;"
        "   margin-top: 4px;"
        "   margin-bottom: 4px;"
        "}"
        "QToolBar {"
        "   background-color: #1e1e1e;"
        "   border: none;"
        "   spacing: 3px;"
        "   padding: 2px;"
        "}"
        "QToolBar::separator {"
        "   background-color: #333333;"
        "   width: 1px;"
        "   margin: 4px;"
        "}"
        "QToolButton {"
        "   background-color: transparent;"
        "   border: none;"
        "   border-radius: 4px;"
        "   padding: 4px;"
        "}"
        "QToolButton:hover { background-color: rgba(255, 255, 255, 0.08); }"
        "QToolButton:pressed { background-color: #2F2F34; }"
        "QToolButton:checked { background-color: #38383E; }"
        "QToolButton:checked:hover { background-color: #424248; }"
        "QDockWidget {"
        "   border: 1px solid #333333;"
        "   color: #e0e0e0;"
        "}"
        "QDockWidget::title {"
        "   background-color: #252526;"
        "   color: #e0e0e0;"
        "   border-bottom: 1px solid #333333;"
        "   padding: 4px 8px;"
        "   font-weight: bold;"
        "   font-size: 11px;"
        "}"
        "QTabWidget::pane {"
        "   border: 1px solid #333333;"
        "   background-color: #1e1e1e;"
        "}"
        "QTabBar::tab {"
        "   background-color: #252526;"
        "   color: #a0a0a0;"
        "   border: 1px solid #333333;"
        "   border-bottom: none;"
        "   padding: 6px 14px;"
        "   margin-right: 2px;"
        "   border-top-left-radius: 4px;"
        "   border-top-right-radius: 4px;"
        "   font-size: 11px;"
        "   font-weight: 600;"
        "}"
        "QTabBar::tab:selected {"
        "   background-color: #1e1e1e;"
        "   color: #ffffff;"
        "   border-bottom: 2px solid #d97724;"
        "   font-weight: bold;"
        "}"
        "QTabBar::tab:hover:!selected {"
        "   background-color: #2A2A2E;"
        "   color: #ffffff;"
        "}"
        "QTreeWidget, QListView, QTableView {"
        "   background-color: #1e1e1e;"
        "   color: #e0e0e0;"
        "   border: 1px solid #333333;"
        "   outline: none;"
        "}"
        "QTreeWidget::item:hover, QListView::item:hover, QTableView::item:hover {"
        "   background-color: #2A2A2E;"
        "   color: #ffffff;"
        "}"
        "QTreeWidget::item:selected, QListView::item:selected, QTableView::item:selected {"
        "   background-color: #38383E;"
        "   color: #ffffff;"
        "}"
        "QHeaderView::section {"
        "   background-color: #252526;"
        "   color: #a0a0a0;"
        "   padding: 4px 6px;"
        "   border: none;"
        "   border-right: 1px solid #333333;"
        "   border-bottom: 1px solid #333333;"
        "   font-weight: bold;"
        "   font-size: 11px;"
        "}"
        "QMainWindow::separator {"
        "   background-color: #27272A;"
        "   width: 1px;"
        "   height: 1px;"
        "   border: none;"
        "}"
        "QMainWindow::separator:hover {"
        "   background-color: #3F3F46;"
        "}"
        "QSplitter::handle {"
        "   background-color: #27272A;"
        "}"
        "QSplitter::handle:hover {"
        "   background-color: #52525B;"
        "}"
        "QStatusBar {"
        "   background-color: #1e1e1e;"
        "   color: #e0e0e0;"
        "   border-top: 1px solid #333333;"
        "}"
        "QStatusBar QLabel {"
        "   color: #e0e0e0;"
        "}"
        "QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTextEdit, QTextBrowser, QPlainTextEdit {"
        "   background-color: #27272A;"
        "   color: #E4E4E7;"
        "   border: 1px solid #3F3F46;"
        "   border-radius: 4px;"
        "   padding: 3px 6px;"
        "   selection-background-color: #3F3F46;"
        "   selection-color: #FFFFFF;"
        "}"
        "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QTextEdit:focus, QTextBrowser:focus, QPlainTextEdit:focus {"
        "   border: 1px solid #D97724;"
        "}"
        "QComboBox QAbstractItemView {"
        "   background-color: #18181B;"
        "   color: #E4E4E7;"
        "   border: 1px solid #3F3F46;"
        "   selection-background-color: #38383E;"
        "   selection-color: #FFFFFF;"
        "}"
        "QSpinBox, QDoubleSpinBox {"
        "   padding-right: 18px;"
        "}"
        "QSpinBox::up-button, QDoubleSpinBox::up-button {"
        "   subcontrol-origin: border;"
        "   subcontrol-position: top right;"
        "   width: 16px;"
        "   border-left: 1px solid #3F3F46;"
        "   border-bottom: 1px solid #3F3F46;"
        "   background-color: #202023;"
        "   border-top-right-radius: 3px;"
        "}"
        "QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover {"
        "   background-color: #323238;"
        "}"
        "QSpinBox::up-arrow, QDoubleSpinBox::up-arrow {"
        "   image: url(:/icons/icons/common/spin-up.svg);"
        "   width: 8px;"
        "   height: 5px;"
        "}"
        "QSpinBox::up-arrow:hover, QDoubleSpinBox::up-arrow:hover {"
        "   image: url(:/icons/icons/common/spin-up-hover.svg);"
        "}"
        "QSpinBox::down-button, QDoubleSpinBox::down-button {"
        "   subcontrol-origin: border;"
        "   subcontrol-position: bottom right;"
        "   width: 16px;"
        "   border-left: 1px solid #3F3F46;"
        "   background-color: #202023;"
        "   border-bottom-right-radius: 3px;"
        "}"
        "QSpinBox::down-button:hover, QDoubleSpinBox::down-button:hover {"
        "   background-color: #323238;"
        "}"
        "QSpinBox::down-arrow, QDoubleSpinBox::down-arrow {"
        "   image: url(:/icons/icons/common/spin-down.svg);"
        "   width: 8px;"
        "   height: 5px;"
        "}"
        "QSpinBox::down-arrow:hover, QDoubleSpinBox::down-arrow:hover {"
        "   image: url(:/icons/icons/common/spin-down-hover.svg);"
        "}"
        "QPushButton {"
        "   background-color: #27272A;"
        "   color: #E4E4E7;"
        "   border: 1px solid #3F3F46;"
        "   border-radius: 4px;"
        "   padding: 5px 12px;"
        "   font-weight: 600;"
        "   font-size: 11px;"
        "}"
        "QPushButton:hover {"
        "   background-color: #323238;"
        "   border-color: #D97724;"
        "}"
        "QPushButton:pressed {"
        "   background-color: #1F1F23;"
        "}"
        "QPushButton:disabled {"
        "   background-color: #1E1E20;"
        "   color: #52525B;"
        "   border-color: #27272A;"
        "}"
        "QScrollBar:vertical {"
        "   background-color: #18181B;"
        "   width: 10px;"
        "   margin: 0;"
        "}"
        "QScrollBar::handle:vertical {"
        "   background-color: #3F3F46;"
        "   min-height: 20px;"
        "   border-radius: 5px;"
        "   margin: 1px;"
        "}"
        "QScrollBar::handle:vertical:hover {"
        "   background-color: #52525B;"
        "}"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {"
        "   height: 0;"
        "   background: none;"
        "}"
        "QScrollBar:horizontal {"
        "   background-color: #18181B;"
        "   height: 10px;"
        "   margin: 0;"
        "}"
        "QScrollBar::handle:horizontal {"
        "   background-color: #3F3F46;"
        "   min-width: 20px;"
        "   border-radius: 5px;"
        "   margin: 1px;"
        "}"
        "QScrollBar::handle:horizontal:hover {"
        "   background-color: #52525B;"
        "}"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {"
        "   width: 0;"
        "   background: none;"
        "}"
        "QGroupBox {"
        "   font-weight: bold;"
        "   font-size: 11px;"
        "   border: 1px solid #38383c;"
        "   border-radius: 6px;"
        "   margin-top: 6px;"
        "   padding-top: 26px;"
        "   padding-left: 6px;"
        "   padding-right: 6px;"
        "   padding-bottom: 8px;"
        "   background-color: #18181b;"
        "   color: #e4e4e7;"
        "}"
        "QGroupBox::title {"
        "   subcontrol-origin: padding;"
        "   subcontrol-position: top left;"
        "   left: 8px;"
        "   top: 8px;"
        "   background-color: transparent;"
        "   border: none;"
        "   border-left: 3px solid #D97724;"
        "   color: #e4e4e7;"
        "   padding-left: 6px;"
        "}"
        "QDialog {"
        "   background-color: #18181b;"
        "   color: #e4e4e7;"
        "}"
        "QLabel {"
        "   color: #e4e4e7;"
        "}"
        "QRadioButton, QCheckBox {"
        "   color: #e4e4e7;"
        "}"
        "QRadioButton::indicator {"
        "   width: 14px; height: 14px; border: 1px solid #52525b; border-radius: 7px; background-color: #141416;"
        "}"
        "QRadioButton::indicator:hover {"
        "   border-color: #d97724;"
        "}"
        "QRadioButton::indicator:checked {"
        "   background-color: #141416; border-color: #d97724; image: url(:/icons/icons/common/radio-dot.svg);"
        "}"
        "QCheckBox::indicator {"
        "   width: 14px; height: 14px; border: 1px solid #52525b; border-radius: 3px; background-color: #141416;"
        "}"
        "QCheckBox::indicator:hover {"
        "   border-color: #d97724;"
        "}"
        "QCheckBox::indicator:checked {"
        "   background-color: #d97724; border-color: #d97724; image: url(:/icons/icons/common/check.svg);"
        "}"
        "QFrame#OriginFrame {"
        "   background: #141416; border: 1px solid #27272a; border-radius: 6px; padding: 8px;"
        "}"
        "QPushButton#PrimaryAction {"
        "   background-color: #222226; border: 1px solid #d97724; color: #ffffff; font-weight: bold; padding: 6px 18px; border-radius: 4px;"
        "}"
        "QPushButton#PrimaryAction:hover {"
        "   background-color: #d97724; border-color: #ff8c00; color: #ffffff;"
        "}"
        "QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled {"
        "   background-color: #141416; color: #52525b; border-color: #27272a;"
        "}"
        "QRadioButton:disabled, QCheckBox:disabled, QLabel:disabled {"
        "   color: #52525b;"
        "}"
        "QSlider::groove:horizontal { height: 4px; background: #38383E; border-radius: 2px; }"
        "QSlider::sub-page:horizontal { background: #D97724; border-radius: 2px; }"
        "QSlider::handle:horizontal { background: #E4E4E7; border: 1px solid #D97724; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }"
        "QSlider::handle:horizontal:hover { background: #FF8C00; border-color: #FF8C00; }"
        "QSlider::groove:horizontal:disabled { background: #27272A; }"
        "QSlider::sub-page:horizontal:disabled { background: #3F3F46; }"
        "QSlider::handle:horizontal:disabled { background: #52525B; border-color: #3F3F46; }"
        "QSlider::groove:vertical { width: 6px; background: #27272A; border-radius: 3px; }"
        "QSlider::handle:vertical { background: #D97724; height: 16px; margin: 0 -5px; border-radius: 4px; }"
        "QSlider::handle:vertical:hover { background: #FF8C00; }"
        "QSlider::groove:vertical:disabled { background: #1F1F23; }"
        "QSlider::handle:vertical:disabled { background: #52525B; }"
        "#ResponsiveToolGrid QToolButton {"
        "   background-color: transparent;"
        "   border: none;"
        "   border-radius: 4px;"
        "   margin: 1px;"
        "   padding: 2px;"
        "   color: #E4E4E7;"
        "}"
        "#ResponsiveToolGrid QToolButton:hover {"
        "   background-color: rgba(255, 255, 255, 0.10);"
        "   border: none;"
        "}"
        "#ResponsiveToolGrid QToolButton:pressed {"
        "   background-color: #2F2F34;"
        "   border: none;"
        "}"
        "#ResponsiveToolGrid QToolButton:checked {"
        "   background-color: #38383E;"
        "   border: none;"
        "}"
        "#ResponsiveToolGrid QToolButton:checked:hover {"
        "   background-color: #424248;"
        "   border: none;"
        "}"
        "#ResponsiveToolGrid QToolButton:disabled {"
        "   background-color: transparent;"
        "   opacity: 0.35;"
        "}"
        "QTabWidget#leftPrimaryTabs::pane, QTabWidget#rightTabs::pane {"
        "   border: 1px solid #27272A;"
        "   background-color: #18181B;"
        "}"
        "QTabWidget#leftPrimaryTabs QTabBar::tab, QTabWidget#rightTabs QTabBar::tab {"
        "   background-color: #18181B;"
        "   color: #71717A;"
        "   padding: 5px 14px;"
        "   border: 1px solid #27272A;"
        "   border-top: none;"
        "   border-bottom-left-radius: 4px;"
        "   border-bottom-right-radius: 4px;"
        "   font-size: 12px;"
        "   font-weight: 500;"
        "}"
        "QTabWidget#leftPrimaryTabs QTabBar::tab:selected, QTabWidget#rightTabs QTabBar::tab:selected {"
        "   background-color: #27272A;"
        "   color: #FFFFFF;"
        "   font-weight: 600;"
        "   border: 1px solid #3F3F46;"
        "   border-top: none;"
        "}"
        "QTabWidget#leftPrimaryTabs QTabBar::tab:hover:!selected, QTabWidget#rightTabs QTabBar::tab:hover:!selected {"
        "   background-color: #202023;"
        "   color: #A1A1AA;"
        "}"
        "QWidget#bottomBar {"
        "   background-color: #1e1e1e;"
        "   border-top: 1px solid #333333;"
        "}"
        "QTabBar#viewTabBar::tab {"
        "   background: #18181B;"
        "   color: #71717A;"
        "   padding: 5px 14px;"
        "   margin-right: 2px;"
        "   border: 1px solid #27272A;"
        "   border-bottom: none;"
        "   border-top-left-radius: 4px;"
        "   border-top-right-radius: 4px;"
        "   font-size: 12px;"
        "   font-weight: 500;"
        "}"
        "QTabBar#viewTabBar::tab:selected {"
        "   background: #27272A;"
        "   color: #FFFFFF;"
        "   font-weight: 600;"
        "   border: 1px solid #3F3F46;"
        "   border-bottom: none;"
        "}"
        "QTabBar#viewTabBar::tab:hover:!selected {"
        "   background: #202023;"
        "   color: #A1A1AA;"
        "}"
        "QPushButton#btnTileSideBySide {"
        "   border: 1px solid #444444;"
        "   border-radius: 3px;"
        "   padding: 2px 6px;"
        "   background-color: #2b2b2b;"
        "   color: #dddddd;"
        "   font-size: 11px;"
        "}"
        "QPushButton#btnTileSideBySide:hover {"
        "   background-color: #383838;"
        "   border-color: #FF8C00;"
        "   color: #ffffff;"
        "}"
        "QLabel#statusModeLabel {"
        "   background-color: #27272A;"
        "   border: 1px solid #3F3F46;"
        "   border-radius: 3px;"
        "   padding: 2px 10px;"
        "   font-size: 11px;"
        "}"
        "QLabel#statusSelectionLabel {"
        "   color: #cccccc;"
        "   padding: 2px 8px;"
        "   font-size: 11px;"
        "}"
        "QLabel#statusCoordLabel {"
        "   color: #e0e0e0;"
        "   padding: 2px 8px;"
        "   font-size: 11px;"
        "}"
        "QPushButton#btnSnap {"
        "   background-color: #27272A;"
        "   border: 1px solid #3F3F46;"
        "   border-radius: 3px;"
        "   padding: 2px 10px;"
        "   font-size: 11px;"
        "   font-weight: 600;"
        "   color: #22C55E;"
        "}"
        "QPushButton#btnSnap:hover {"
        "   background-color: #323238;"
        "   border-color: #52525B;"
        "}"
        "QPushButton#btnSnap:pressed {"
        "   background-color: #1F1F23;"
        "}"
        "QPushButton#btnSnap:!checked {"
        "   color: #71717A;"
        "   border-color: #333338;"
        "}"
    );
}

QString MainWindow::lightStyleSheet() const {
    return QStringLiteral(
        "QMainWindow, QStackedWidget {"
        "   background-color: #f4f4f6;"
        "}"
        "QMenuBar {"
        "   background-color: #ffffff;"
        "   color: #18181b;"
        "   border-bottom: 1px solid #e2e8f0;"
        "}"
        "QMenuBar::item {"
        "   background-color: transparent;"
        "   padding: 4px 8px;"
        "   border-radius: 3px;"
        "   color: #18181b;"
        "}"
        "QMenuBar::item:selected {"
        "   background-color: #eeeeee;"
        "   color: #18181b;"
        "}"
        "QMenuBar::item:pressed {"
        "   background-color: #e0e0e0;"
        "   color: #18181b;"
        "}"
        "QMenuBar::item:disabled {"
        "   color: #94A3B8;"
        "   background-color: transparent;"
        "}"
        "QToolTip {"
        "   background-color: #ffffff;"
        "   color: #18181b;"
        "   border: 1px solid #cbd5e1;"
        "   padding: 4px 8px;"
        "   font-size: 11px;"
        "   border-radius: 3px;"
        "}"
        "QMenu {"
        "   background-color: #ffffff;"
        "   color: #18181b;"
        "   border: 1px solid #cbd5e1;"
        "   padding: 4px;"
        "}"
        "QMenu::item {"
        "   padding: 5px 24px 5px 24px;"
        "   border-radius: 3px;"
        "   color: #18181b;"
        "}"
        "QMenu::item:selected {"
        "   background-color: #eeeeee;"
        "   color: #18181b;"
        "}"
        "QMenu::item:disabled {"
        "   color: #a1a1aa;"
        "}"
        "QMenu::separator {"
        "   height: 1px;"
        "   background-color: #e2e8f0;"
        "   margin-left: 6px;"
        "   margin-right: 6px;"
        "   margin-top: 4px;"
        "   margin-bottom: 4px;"
        "}"
        "QToolBar {"
        "   background-color: #ffffff;"
        "   border: none;"
        "   spacing: 3px;"
        "   padding: 2px;"
        "}"
        "QToolBar::separator {"
        "   background-color: #e2e8f0;"
        "   width: 1px;"
        "   margin: 4px;"
        "}"
        "QToolButton {"
        "   background-color: transparent;"
        "   border: none;"
        "   border-radius: 4px;"
        "   padding: 4px;"
        "   color: #18181b;"
        "}"
        "QToolButton:hover { background-color: #eeeeee; border: none; color: #18181b; }"
        "QToolButton:pressed { background-color: #e0e0e0; border: none; color: #18181b; }"
        "QToolButton:checked { background-color: #eeeeee; border: none; color: #18181b; }"
        "QToolButton:checked:hover { background-color: #e0e0e0; border: none; color: #18181b; }"
        "QDockWidget {"
        "   border: 1px solid #e2e8f0;"
        "   color: #18181b;"
        "}"
        "QDockWidget::title {"
        "   background-color: #f4f4f6;"
        "   color: #18181b;"
        "   border-bottom: 1px solid #e2e8f0;"
        "   padding: 4px 8px;"
        "   font-weight: bold;"
        "   font-size: 11px;"
        "}"
        "QTabWidget::pane {"
        "   border: 1px solid #e2e8f0;"
        "   background-color: #ffffff;"
        "}"
        "QTabBar::tab {"
        "   background-color: #f1f2f4;"
        "   color: #71717a;"
        "   border: 1px solid #e2e8f0;"
        "   border-bottom: none;"
        "   padding: 6px 14px;"
        "   margin-right: 2px;"
        "   border-top-left-radius: 4px;"
        "   border-top-right-radius: 4px;"
        "   font-size: 11px;"
        "   font-weight: 600;"
        "}"
        "QTabBar::tab:selected {"
        "   background-color: #ffffff;"
        "   color: #18181b;"
        "   border-bottom: 2px solid #d97724;"
        "   font-weight: bold;"
        "}"
        "QTabBar::tab:hover:!selected {"
        "   background-color: #eeeeee;"
        "   color: #18181b;"
        "}"
        "QTreeWidget, QListView, QTableView {"
        "   background-color: #ffffff;"
        "   color: #18181b;"
        "   border: 1px solid #cbd5e1;"
        "   alternate-background-color: #fafafa;"
        "   outline: none;"
        "}"
        "QTreeWidget::item:hover, QListView::item:hover, QTableView::item:hover {"
        "   background-color: #eeeeee;"
        "   color: #18181b;"
        "}"
        "QTreeWidget::item:selected, QListView::item:selected, QTableView::item:selected {"
        "   background-color: #eeeeee;"
        "   color: #18181b;"
        "}"
        "QHeaderView::section {"
        "   background-color: #f4f4f6;"
        "   color: #71717a;"
        "   padding: 4px 6px;"
        "   border: none;"
        "   border-right: 1px solid #e2e8f0;"
        "   border-bottom: 1px solid #e2e8f0;"
        "   font-weight: bold;"
        "   font-size: 11px;"
        "}"
        "QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTextEdit, QTextBrowser, QPlainTextEdit {"
        "   background-color: #ffffff;"
        "   color: #18181b;"
        "   border: 1px solid #cbd5e1;"
        "   border-radius: 4px;"
        "   padding: 3px 6px;"
        "   selection-background-color: #eeeeee;"
        "   selection-color: #18181b;"
        "}"
        "QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QTextEdit:focus, QTextBrowser:focus, QPlainTextEdit:focus {"
        "   border: 1px solid #d97724;"
        "}"
        "QComboBox QAbstractItemView {"
        "   background-color: #ffffff;"
        "   color: #18181b;"
        "   border: 1px solid #cbd5e1;"
        "   selection-background-color: #eeeeee;"
        "   selection-color: #18181b;"
        "}"
        "QSpinBox, QDoubleSpinBox {"
        "   padding-right: 18px;"
        "}"
        "QSpinBox::up-button, QDoubleSpinBox::up-button {"
        "   subcontrol-origin: border;"
        "   subcontrol-position: top right;"
        "   width: 16px;"
        "   border-left: 1px solid #cbd5e1;"
        "   border-bottom: 1px solid #cbd5e1;"
        "   background-color: #f1f2f4;"
        "   border-top-right-radius: 3px;"
        "}"
        "QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover {"
        "   background-color: #e2e8f0;"
        "}"
        "QSpinBox::up-arrow, QDoubleSpinBox::up-arrow {"
        "   image: url(:/icons/icons/common/spin-up-dark.svg);"
        "   width: 8px;"
        "   height: 5px;"
        "}"
        "QSpinBox::up-arrow:hover, QDoubleSpinBox::up-arrow:hover {"
        "   image: url(:/icons/icons/common/spin-up-amber.svg);"
        "}"
        "QSpinBox::down-button, QDoubleSpinBox::down-button {"
        "   subcontrol-origin: border;"
        "   subcontrol-position: bottom right;"
        "   width: 16px;"
        "   border-left: 1px solid #cbd5e1;"
        "   background-color: #f1f2f4;"
        "   border-bottom-right-radius: 3px;"
        "}"
        "QSpinBox::down-button:hover, QDoubleSpinBox::down-button:hover {"
        "   background-color: #e2e8f0;"
        "}"
        "QSpinBox::down-arrow, QDoubleSpinBox::down-arrow {"
        "   image: url(:/icons/icons/common/spin-down-dark.svg);"
        "   width: 8px;"
        "   height: 5px;"
        "}"
        "QSpinBox::down-arrow:hover, QDoubleSpinBox::down-arrow:hover {"
        "   image: url(:/icons/icons/common/spin-down-amber.svg);"
        "}"
        "QPushButton {"
        "   background-color: #f1f2f4;"
        "   color: #18181b;"
        "   border: 1px solid #cbd5e1;"
        "   border-radius: 4px;"
        "   padding: 5px 12px;"
        "   font-weight: 600;"
        "   font-size: 11px;"
        "}"
        "QPushButton:hover {"
        "   background-color: #eeeeee;"
        "   border-color: #d97724;"
        "}"
        "QPushButton:pressed {"
        "   background-color: #e0e0e0;"
        "}"
        "QPushButton:disabled {"
        "   background-color: #f8fafc;"
        "   color: #a1a1aa;"
        "   border-color: #e2e8f0;"
        "}"
        "QScrollBar:vertical {"
        "   background-color: #f4f4f6;"
        "   width: 10px;"
        "   margin: 0;"
        "}"
        "QScrollBar::handle:vertical {"
        "   background-color: #cbd5e1;"
        "   min-height: 20px;"
        "   border-radius: 5px;"
        "   margin: 1px;"
        "}"
        "QScrollBar::handle:vertical:hover {"
        "   background-color: #94a3b8;"
        "}"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {"
        "   height: 0;"
        "   background: none;"
        "}"
        "QScrollBar:horizontal {"
        "   background-color: #f4f4f6;"
        "   height: 10px;"
        "   margin: 0;"
        "}"
        "QScrollBar::handle:horizontal {"
        "   background-color: #cbd5e1;"
        "   min-width: 20px;"
        "   border-radius: 5px;"
        "   margin: 1px;"
        "}"
        "QScrollBar::handle:horizontal:hover {"
        "   background-color: #94a3b8;"
        "}"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {"
        "   width: 0;"
        "   background: none;"
        "}"
        "QMainWindow::separator {"
        "   background-color: #E2E8F0;"
        "   width: 1px;"
        "   height: 1px;"
        "   border: none;"
        "}"
        "QMainWindow::separator:hover {"
        "   background-color: #CBD5E1;"
        "}"
        "QSplitter::handle {"
        "   background-color: #E2E8F0;"
        "}"
        "QSplitter::handle:hover {"
        "   background-color: #CBD5E1;"
        "}"
        "QStatusBar {"
        "   background-color: #f4f4f6;"
        "   color: #18181b;"
        "   border-top: 1px solid #e2e8f0;"
        "}"
        "QStatusBar QLabel {"
        "   color: #18181b;"
        "}"
        "QGroupBox {"
        "   font-weight: bold;"
        "   font-size: 11px;"
        "   border: 1px solid #cbd5e1;"
        "   border-radius: 6px;"
        "   margin-top: 6px;"
        "   padding-top: 26px;"
        "   padding-left: 6px;"
        "   padding-right: 6px;"
        "   padding-bottom: 8px;"
        "   background-color: #ffffff;"
        "   color: #18181b;"
        "}"
        "QGroupBox::title {"
        "   subcontrol-origin: padding;"
        "   subcontrol-position: top left;"
        "   left: 8px;"
        "   top: 8px;"
        "   background-color: transparent;"
        "   border: none;"
        "   border-left: 3px solid #D97724;"
        "   color: #18181b;"
        "   padding-left: 6px;"
        "}"
        "QDialog {"
        "   background-color: #f4f4f6;"
        "   color: #18181b;"
        "}"
        "QLabel {"
        "   color: #18181b;"
        "}"
        "QRadioButton, QCheckBox {"
        "   color: #18181b;"
        "}"
        "QRadioButton::indicator {"
        "   width: 14px; height: 14px; border: 1px solid #cbd5e1; border-radius: 7px; background-color: #ffffff;"
        "}"
        "QRadioButton::indicator:hover {"
        "   border-color: #d97724;"
        "}"
        "QRadioButton::indicator:checked {"
        "   background-color: #ffffff; border-color: #d97724; image: url(:/icons/icons/common/radio-dot.svg);"
        "}"
        "QCheckBox::indicator {"
        "   width: 14px; height: 14px; border: 1px solid #cbd5e1; border-radius: 3px; background-color: #ffffff;"
        "}"
        "QCheckBox::indicator:hover {"
        "   border-color: #d97724;"
        "}"
        "QCheckBox::indicator:checked {"
        "   background-color: #d97724; border-color: #d97724; image: url(:/icons/icons/common/check.svg);"
        "}"
        "QFrame#OriginFrame {"
        "   background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px; padding: 8px;"
        "}"
        "QPushButton#PrimaryAction {"
        "   background-color: #d97724; border: 1px solid #b45309; color: #ffffff; font-weight: bold; padding: 6px 18px; border-radius: 4px;"
        "}"
        "QPushButton#PrimaryAction:hover {"
        "   background-color: #ff8c00; border-color: #d97724; color: #ffffff;"
        "}"
        "QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled {"
        "   background-color: #f1f5f9; color: #94a3b8; border-color: #e2e8f0;"
        "}"
        "QRadioButton:disabled, QCheckBox:disabled, QLabel:disabled {"
        "   color: #94a3b8;"
        "}"
        "QSlider::groove:horizontal { height: 4px; background: #CBD5E1; border-radius: 2px; }"
        "QSlider::sub-page:horizontal { background: #D97724; border-radius: 2px; }"
        "QSlider::handle:horizontal { background: #FFFFFF; border: 1.5px solid #D97724; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }"
        "QSlider::handle:horizontal:hover { background: #FFF7ED; border-color: #B45309; }"
        "QSlider::groove:horizontal:disabled { background: #E2E8F0; }"
        "QSlider::sub-page:horizontal:disabled { background: #CBD5E1; }"
        "QSlider::handle:horizontal:disabled { background: #F1F5F9; border-color: #94A3B8; }"
        "QSlider::groove:vertical { width: 6px; background: #CBD5E1; border-radius: 3px; }"
        "QSlider::handle:vertical { background: #D97724; height: 16px; margin: 0 -5px; border-radius: 4px; }"
        "QSlider::handle:vertical:hover { background: #B45309; }"
        "QSlider::groove:vertical:disabled { background: #E2E8F0; }"
        "QSlider::handle:vertical:disabled { background: #94A3B8; }"
        "#ResponsiveToolGrid QToolButton {"
        "   background-color: transparent;"
        "   border: none;"
        "   border-radius: 4px;"
        "   margin: 1px;"
        "   padding: 2px;"
        "   color: #18181B;"
        "}"
        "#ResponsiveToolGrid QToolButton:hover {"
        "   background-color: #EEEEEE;"
        "   border: none;"
        "   color: #18181B;"
        "}"
        "#ResponsiveToolGrid QToolButton:pressed {"
        "   background-color: #E0E0E0;"
        "   border: none;"
        "   color: #18181B;"
        "}"
        "#ResponsiveToolGrid QToolButton:checked {"
        "   background-color: #EEEEEE;"
        "   border: none;"
        "   color: #18181B;"
        "}"
        "#ResponsiveToolGrid QToolButton:checked:hover {"
        "   background-color: #E0E0E0;"
        "   border: none;"
        "   color: #18181B;"
        "}"
        "#ResponsiveToolGrid QToolButton:disabled {"
        "   background-color: transparent;"
        "   opacity: 0.35;"
        "}"
        "QTabWidget#leftPrimaryTabs::pane, QTabWidget#rightTabs::pane {"
        "   border: 1px solid #CBD5E1;"
        "   background-color: #FFFFFF;"
        "}"
        "QTabWidget#leftPrimaryTabs QTabBar::tab, QTabWidget#rightTabs QTabBar::tab {"
        "   background-color: #F1F2F4;"
        "   color: #71717A;"
        "   padding: 6px 16px;"
        "   border: 1px solid #CBD5E1;"
        "   border-top: none;"
        "   border-bottom-left-radius: 4px;"
        "   border-bottom-right-radius: 4px;"
        "   font-size: 11px;"
        "   font-weight: 600;"
        "}"
        "QTabWidget#leftPrimaryTabs QTabBar::tab:selected, QTabWidget#rightTabs QTabBar::tab:selected {"
        "   background-color: #FFFFFF;"
        "   color: #18181B;"
        "   font-weight: bold;"
        "   border: 1px solid #CBD5E1;"
        "   border-top: 2px solid #D97724;"
        "}"
        "QTabWidget#leftPrimaryTabs QTabBar::tab:hover:!selected, QTabWidget#rightTabs QTabBar::tab:hover:!selected {"
        "   background-color: #EEEEEE;"
        "   color: #18181B;"
        "}"
        "QWidget#bottomBar {"
        "   background-color: #F4F4F6;"
        "   border-top: 1px solid #CBD5E1;"
        "}"
        "QTabBar#viewTabBar::tab {"
        "   background: #E2E8F0;"
        "   color: #71717A;"
        "   padding: 5px 14px;"
        "   margin-right: 2px;"
        "   border: 1px solid #CBD5E1;"
        "   border-bottom: none;"
        "   border-top-left-radius: 4px;"
        "   border-top-right-radius: 4px;"
        "   font-size: 11px;"
        "   font-weight: 600;"
        "}"
        "QTabBar#viewTabBar::tab:selected {"
        "   background: #FFFFFF;"
        "   color: #18181B;"
        "   font-weight: bold;"
        "   border: 1px solid #CBD5E1;"
        "   border-top: 2px solid #D97724;"
        "   border-bottom: none;"
        "}"
        "QTabBar#viewTabBar::tab:hover:!selected {"
        "   background: #EEEEEE;"
        "   color: #18181B;"
        "}"
        "QPushButton#btnTileSideBySide {"
        "   border: 1px solid #CBD5E1;"
        "   border-radius: 3px;"
        "   padding: 2px 6px;"
        "   background-color: #FFFFFF;"
        "   color: #18181B;"
        "   font-size: 11px;"
        "   font-weight: 600;"
        "}"
        "QPushButton#btnTileSideBySide:hover {"
        "   background-color: #EEEEEE;"
        "   border-color: #D97724;"
        "   color: #18181B;"
        "}"
        "QLabel#statusModeLabel {"
        "   background-color: #E2E8F0;"
        "   border: 1px solid #CBD5E1;"
        "   border-radius: 3px;"
        "   padding: 2px 10px;"
        "   font-size: 11px;"
        "}"
        "QLabel#statusSelectionLabel {"
        "   color: #475569;"
        "   padding: 2px 8px;"
        "   font-size: 11px;"
        "}"
        "QLabel#statusCoordLabel {"
        "   color: #18181B;"
        "   padding: 2px 8px;"
        "   font-size: 11px;"
        "}"
        "QPushButton#btnSnap {"
        "   background-color: #E2E8F0;"
        "   border: 1px solid #CBD5E1;"
        "   border-radius: 3px;"
        "   padding: 2px 10px;"
        "   font-size: 11px;"
        "   font-weight: 600;"
        "   color: #16A34A;"
        "}"
        "QPushButton#btnSnap:hover {"
        "   background-color: #CBD5E1;"
        "   border-color: #94A3B8;"
        "}"
        "QPushButton#btnSnap:pressed {"
        "   background-color: #94A3B8;"
        "}"
        "QPushButton#btnSnap:!checked {"
        "   color: #94A3B8;"
        "   border-color: #CBD5E1;"
        "}"
    );
}

} // namespace degmill::ui
