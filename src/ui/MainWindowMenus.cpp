// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "MainWindow.hpp"
#include "ThemeIcon.hpp"
#include "ToolpathDock.hpp"
#include "core/AppSettings.hpp"
#include "geometry/SplineEngine.hpp"
#include <QActionGroup>
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QToolBar>

namespace degmill::ui {

namespace {

QString tooltipWithShortcut(const QString& base, const QString& shortcutId) {
    const QString seqStr = core::AppSettings::instance().resolvedShortcut(shortcutId).toString(QKeySequence::NativeText);
    return seqStr.isEmpty() ? base : QStringLiteral("%1 (%2)").arg(base, seqStr);
}

} // namespace

void MainWindow::createMenus() {
    auto regShortcut = [this](const QString& id, QAction* act) {
        if (!act) return;
        m_shortcutActions.insert(id, act);
        act->setShortcut(core::AppSettings::instance().resolvedShortcut(id));
    };

    // =======================================================================
    // 1. File
    // =======================================================================
    auto* fileMenu = menuBar()->addMenu(tr("&File"));

    auto* actNewModel = fileMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/doc-new.svg")), tr("&New Model..."), this, &MainWindow::onNewProject);
    regShortcut(QStringLiteral("file.new"), actNewModel);

    auto* actOpen = fileMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/doc-open.svg")), tr("&Open..."), this, &MainWindow::onOpenProject);
    regShortcut(QStringLiteral("file.open"), actOpen);

    m_recentFilesMenu = fileMenu->addMenu(tr("Open &Recent"));
    connect(m_recentFilesMenu, &QMenu::aboutToShow, this, &MainWindow::updateRecentFilesMenu);

    auto* actClose = fileMenu->addAction(tr("&Close Model"), this, &MainWindow::onCloseModel);
    regShortcut(QStringLiteral("file.close"), actClose);
    m_modelOnlyActions.push_back(actClose);

    fileMenu->addSeparator();

    auto* actSave = fileMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/doc-save.svg")), tr("&Save"), this, &MainWindow::onSaveProject);
    regShortcut(QStringLiteral("file.save"), actSave);
    m_modelOnlyActions.push_back(actSave);

    auto* actSaveAs = fileMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/doc-save-as.svg")), tr("Save &As..."), this, &MainWindow::onSaveProjectAs);
    regShortcut(QStringLiteral("file.saveAs"), actSaveAs);
    m_modelOnlyActions.push_back(actSaveAs);

    fileMenu->addSeparator();

    m_actFilePrint = fileMenu->addAction(
        ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-print.svg"), m_isLightTheme),
        tr("&Print..."), this, &MainWindow::onFilePrint);
    regShortcut(QStringLiteral("file.print"), m_actFilePrint);
    m_modelOnlyActions.push_back(m_actFilePrint);

    m_actFileExportPdf = fileMenu->addAction(
        ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-export-pdf.svg"), m_isLightTheme),
        tr("Export &PDF..."), this, &MainWindow::onFileExportPdf);
    regShortcut(QStringLiteral("file.exportPdf"), m_actFileExportPdf);
    m_modelOnlyActions.push_back(m_actFileExportPdf);

    fileMenu->addSeparator();

    auto* actQuit = fileMenu->addAction(tr("&Quit"), qApp, &QApplication::quit);
    regShortcut(QStringLiteral("file.quit"), actQuit);

    // =======================================================================
    // 2. Edit
    // =======================================================================
    auto* editMenu = menuBar()->addMenu(tr("&Edit"));

    auto* actUndo = editMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/edit-undo.svg")), tr("&Undo"), this, &MainWindow::onUndo);
    regShortcut(QStringLiteral("edit.undo"), actUndo);
    m_modelOnlyActions.push_back(actUndo);
    auto* actRedo = editMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/edit-redo.svg")), tr("&Redo"), this, &MainWindow::onRedo);
    regShortcut(QStringLiteral("edit.redo"), actRedo);
    m_modelOnlyActions.push_back(actRedo);

    editMenu->addSeparator();

    auto* actCut = editMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/edit-cut.svg")), tr("Cu&t"), m_viewport2D, &Viewport2D::cutSelected);
    regShortcut(QStringLiteral("edit.cut"), actCut);
    m_modelOnlyActions.push_back(actCut);

    auto* actCopy = editMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/edit-copy.svg")), tr("&Copy"), m_viewport2D, &Viewport2D::copySelected);
    regShortcut(QStringLiteral("edit.copy"), actCopy);
    m_modelOnlyActions.push_back(actCopy);

    auto* actPaste = editMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/edit-paste.svg")), tr("&Paste"), m_viewport2D, &Viewport2D::paste);
    regShortcut(QStringLiteral("edit.paste"), actPaste);
    m_modelOnlyActions.push_back(actPaste);

    auto* actDel = editMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/edit-delete.svg")), tr("&Delete"), this, &MainWindow::onDelete);
    regShortcut(QStringLiteral("edit.delete"), actDel);
    m_modelOnlyActions.push_back(actDel);

    editMenu->addSeparator();

    auto* actSelAll = editMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/tool-select.svg")), tr("Select &All"), m_viewport2D, &Viewport2D::selectAll);
    regShortcut(QStringLiteral("edit.selectAll"), actSelAll);
    m_modelOnlyActions.push_back(actSelAll);

    auto* actGrp = editMenu->addAction(tr("&Group"), m_viewport2D, &Viewport2D::groupSelected);
    regShortcut(QStringLiteral("edit.group"), actGrp);
    m_modelOnlyActions.push_back(actGrp);
    auto* actUngrp = editMenu->addAction(tr("&Ungroup"), m_viewport2D, &Viewport2D::ungroupSelected);
    regShortcut(QStringLiteral("edit.ungroup"), actUngrp);
    m_modelOnlyActions.push_back(actUngrp);

    editMenu->addSeparator();
    auto* actPrefs = editMenu->addAction(tr("&Preferences..."), this, &MainWindow::onPreferences);
    regShortcut(QStringLiteral("edit.preferences"), actPrefs);

    // =======================================================================
    // 3. View
    // =======================================================================
    auto* viewMenu = menuBar()->addMenu(tr("&View"));

    auto* actView2D = viewMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/view-2d.svg")), tr("2D View"), this, [this]{
        setViewCurrentIndex(0);
    });
    regShortcut(QStringLiteral("view.2d"), actView2D);

    auto* actView3D = viewMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/view-3d.svg")), tr("3D View"), this, [this]{
        setViewCurrentIndex(1);
    });
    regShortcut(QStringLiteral("view.3d"), actView3D);

    m_actTileSideBySide = viewMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/tile-side-by-side.svg")), tr("Tile Views &Side-by-Side"), this, [this]{
        setViewLayout(m_viewLayout == ViewLayout::Tabbed ? ViewLayout::SideBySide : ViewLayout::Tabbed);
    });
    regShortcut(QStringLiteral("view.sideBySide"), m_actTileSideBySide);
    m_actTileSideBySide->setCheckable(true);
    m_actTileSideBySide->setToolTip(tooltipWithShortcut(tr("Tile 2D Vectors and 3D Relief Views Side-by-Side"), QStringLiteral("view.sideBySide")));

    viewMenu->addSeparator();
    auto* actSave3DImg = viewMenu->addAction(tr("&Save 3D View Image..."), this, &MainWindow::onSave3DViewImage);
    regShortcut(QStringLiteral("view.save3dImage"), actSave3DImg);

    auto* dir3dMenu = viewMenu->addMenu(tr("3D View &Direction"));
    auto* actTop = dir3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/View3DTop.svg")), tr("Top (Plan View)"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewTop();
    });
    regShortcut(QStringLiteral("view.top"), actTop);

    auto* actBottom = dir3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/View3DBottom.svg")), tr("Bottom View"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewBottom();
    });
    regShortcut(QStringLiteral("view.bottom"), actBottom);

    auto* actFront = dir3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/View3DFront.svg")), tr("Front View"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewFront();
    });
    regShortcut(QStringLiteral("view.front"), actFront);

    auto* actBack = dir3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/View3DBack.svg")), tr("Back View"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewBack();
    });
    regShortcut(QStringLiteral("view.back"), actBack);

    auto* actLeft = dir3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/View3DLeft.svg")), tr("Left View"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewLeft();
    });
    regShortcut(QStringLiteral("view.left"), actLeft);

    auto* actRight = dir3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/View3DRight.svg")), tr("Right View"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewRight();
    });
    regShortcut(QStringLiteral("view.right"), actRight);

    dir3dMenu->addSeparator();

    auto* actIsoFL = dir3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/View3DIsometric.svg")), tr("Isometric Front-Left (SW - Standard)"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewIsometricFrontLeft();
    });
    regShortcut(QStringLiteral("view.isoFL"), actIsoFL);

    auto* actIsoFR = dir3dMenu->addAction(tr("Isometric Front-Right (SE)"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewIsometricFrontRight();
    });
    regShortcut(QStringLiteral("view.isoFR"), actIsoFR);

    auto* actIsoBL = dir3dMenu->addAction(tr("Isometric Back-Left (NW)"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewIsometricBackLeft();
    });
    regShortcut(QStringLiteral("view.isoBL"), actIsoBL);

    auto* actIsoBR = dir3dMenu->addAction(tr("Isometric Back-Right (NE)"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->viewIsometricBackRight();
    });
    regShortcut(QStringLiteral("view.isoBR"), actIsoBR);

    auto* mat3dMenu = viewMenu->addMenu(tr("3D &Material"));
    mat3dMenu->addAction(tr("Light &Wood (Pine/MDF)"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->setMaterialPreset(MaterialPreset::LightWood);
    });
    mat3dMenu->addAction(tr("&Gold / Brass"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->setMaterialPreset(MaterialPreset::GoldBrass);
    });
    mat3dMenu->addAction(tr("Resin / &Wax (Sculpt)"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->setMaterialPreset(MaterialPreset::ResinWax);
    });
    mat3dMenu->addAction(tr("Height &Spectrum Analysis"), this, [this]{
        setViewCurrentIndex(1);
        if (m_viewport3D) m_viewport3D->setMaterialPreset(MaterialPreset::HeightSpectrum);
    });

    auto* zoomMenu = viewMenu->addMenu(tr("&Zoom"));
    auto* actFit = zoomMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/zoom-fit.svg")), tr("&Fit View to Stock"), m_viewport2D, &Viewport2D::zoomToFit);
    regShortcut(QStringLiteral("view.fit"), actFit);
    auto* actFitVec = zoomMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/zoom-fit.svg")), tr("Fit View to All &Vectors"), m_viewport2D, &Viewport2D::zoomToAllVectors);
    regShortcut(QStringLiteral("view.fitVectors"), actFitVec);
    auto* actZoomInMenu = zoomMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/zoom-in.svg")), tr("Zoom &In"), m_viewport2D, &Viewport2D::zoomIn);
    regShortcut(QStringLiteral("view.zoomIn"), actZoomInMenu);
    auto* actZoomOutMenu = zoomMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/zoom-out.svg")), tr("Zoom &Out"), m_viewport2D, &Viewport2D::zoomOut);
    regShortcut(QStringLiteral("view.zoomOut"), actZoomOutMenu);
    auto* actZoom1to1Menu = zoomMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/zoom-1to1.svg")), tr("Zoom 1:1 (Real Size)"), m_viewport2D, &Viewport2D::zoom1To1);
    regShortcut(QStringLiteral("view.zoom1to1"), actZoom1to1Menu);
    auto* actZoomSelMenu = zoomMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/zoom-selection.svg")), tr("Zoom to Selection"), m_viewport2D, &Viewport2D::zoomToSelection);
    regShortcut(QStringLiteral("view.zoomSelection"), actZoomSelMenu);

    viewMenu->addSeparator();

    auto* obj3dMenu = viewMenu->addMenu(tr("3D &Object Visibility"));
    m_actShowZeroPlaneMenu = obj3dMenu->addAction(tr("Show Zero Plane"));
    regShortcut(QStringLiteral("view.zeroPlane3d"), m_actShowZeroPlaneMenu);
    m_actShowZeroPlaneMenu->setCheckable(true);
    m_actShowZeroPlaneMenu->setChecked(m_viewport3D ? m_viewport3D->isZeroPlaneVisible() : true);
    connect(m_actShowZeroPlaneMenu, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowZeroPlane(checked);
        if (m_actZeroPlane3D && m_actZeroPlane3D->isChecked() != checked) {
            QSignalBlocker blocker(m_actZeroPlane3D);
            m_actZeroPlane3D->setChecked(checked);
        }
    });

    m_actShowStockBlockMenu = obj3dMenu->addAction(tr("Show Stock Block"));
    regShortcut(QStringLiteral("view.stockBlock3d"), m_actShowStockBlockMenu);
    m_actShowStockBlockMenu->setCheckable(true);
    m_actShowStockBlockMenu->setChecked(m_viewport3D ? m_viewport3D->isStockBlockVisible() : false);
    connect(m_actShowStockBlockMenu, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowStockBlock(checked);
        if (m_actStockBlock && m_actStockBlock->isChecked() != checked) {
            QSignalBlocker blocker(m_actStockBlock);
            m_actStockBlock->setChecked(checked);
        }
    });

    m_actShowVectors3DMenu = obj3dMenu->addAction(tr("Show Vectors 3D"));
    regShortcut(QStringLiteral("view.vectors3d"), m_actShowVectors3DMenu);
    m_actShowVectors3DMenu->setCheckable(true);
    m_actShowVectors3DMenu->setChecked(m_viewport3D ? m_viewport3D->isVectorsVisible() : true);
    connect(m_actShowVectors3DMenu, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowVectors(checked);
        if (m_actVectors3D && m_actVectors3D->isChecked() != checked) {
            QSignalBlocker blocker(m_actVectors3D);
            m_actVectors3D->setChecked(checked);
        }
    });

    m_actShowOrigin3DMenu = obj3dMenu->addAction(tr("Show 3D Origin"));
    regShortcut(QStringLiteral("view.origin3d"), m_actShowOrigin3DMenu);
    m_actShowOrigin3DMenu->setCheckable(true);
    m_actShowOrigin3DMenu->setChecked(m_viewport3D ? m_viewport3D->isOriginAxesVisible() : true);
    connect(m_actShowOrigin3DMenu, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowOriginAxes(checked);
        if (m_actOrigin3D && m_actOrigin3D->isChecked() != checked) {
            QSignalBlocker blocker(m_actOrigin3D);
            m_actOrigin3D->setChecked(checked);
        }
    });

    m_actShowToolpathsMenu = obj3dMenu->addAction(tr("Show Toolpaths"));
    regShortcut(QStringLiteral("view.toolpaths3d"), m_actShowToolpathsMenu);
    m_actShowToolpathsMenu->setCheckable(true);
    m_actShowToolpathsMenu->setChecked(m_viewport3D ? m_viewport3D->isToolpathsVisible() : true);
    connect(m_actShowToolpathsMenu, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowToolpaths(checked);
    });

    m_actReliefDepthMenu = viewMenu->addAction(tr("Show &Relief Depth Preview (2D)"));
    regShortcut(QStringLiteral("view.reliefDepth2d"), m_actReliefDepthMenu);
    m_actReliefDepthMenu->setCheckable(true);
    m_actReliefDepthMenu->setChecked(m_viewport2D ? m_viewport2D->isReliefDepthMapVisible() : false);
    connect(m_actReliefDepthMenu, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport2D) m_viewport2D->setShowReliefDepthMap(checked);
        if (m_actReliefDepth2D && m_actReliefDepth2D->isChecked() != checked) {
            QSignalBlocker blocker(m_actReliefDepth2D);
            m_actReliefDepth2D->setChecked(checked);
        }
        if (m_sliderReliefOpacity2D) {
            m_sliderReliefOpacity2D->setEnabled(checked);
        }
        if (checked) {
            syncReliefToViewport();
        }
    });

    m_actShowBridgesMenu = viewMenu->addAction(tr("Show &Bridges / Tabs"));
    m_actShowBridgesMenu->setCheckable(true);
    m_actShowBridgesMenu->setChecked(m_viewport2D ? m_viewport2D->isBridgesVisible() : true);
    regShortcut(QStringLiteral("view.bridges"), m_actShowBridgesMenu);
    connect(m_actShowBridgesMenu, &QAction::toggled, m_viewport2D, &Viewport2D::setShowBridges);

    m_actShowGridMenu = viewMenu->addAction(tr("Show &Grid"));
    regShortcut(QStringLiteral("view.grid"), m_actShowGridMenu);
    m_actShowGridMenu->setCheckable(true);
    m_actShowGridMenu->setChecked(m_viewport2D ? m_viewport2D->isGridVisible() : true);
    connect(m_actShowGridMenu, &QAction::toggled, m_viewport2D, &Viewport2D::setShowGrid);

    m_actShowGuidelinesMenu = viewMenu->addAction(tr("Show Guide&lines"));
    regShortcut(QStringLiteral("view.guidelines"), m_actShowGuidelinesMenu);
    m_actShowGuidelinesMenu->setCheckable(true);
    m_actShowGuidelinesMenu->setChecked(m_viewport2D ? m_viewport2D->isGuidelinesVisible() : true);
    connect(m_actShowGuidelinesMenu, &QAction::toggled, m_viewport2D, &Viewport2D::setShowGuidelines);

    m_actShowVectorDirectionMenu = viewMenu->addAction(tr("Show &Vector Direction"));
    regShortcut(QStringLiteral("view.vectorDirection"), m_actShowVectorDirectionMenu);
    m_actShowVectorDirectionMenu->setCheckable(true);
    m_actShowVectorDirectionMenu->setChecked(m_viewport2D ? m_viewport2D->isVectorDirectionVisible() : false);
    connect(m_actShowVectorDirectionMenu, &QAction::toggled, m_viewport2D, &Viewport2D::setShowVectorDirection);

    m_actShowOrigin2DMenu = viewMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/view-origin.svg")), tr("Show &Origin / Cartesian Axes"));
    regShortcut(QStringLiteral("view.origin2d"), m_actShowOrigin2DMenu);
    m_actShowOrigin2DMenu->setCheckable(true);
    m_actShowOrigin2DMenu->setChecked(m_viewport2D ? m_viewport2D->isOriginAxesVisible() : true);
    connect(m_actShowOrigin2DMenu, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport2D) m_viewport2D->setShowOriginAxes(checked);
        if (m_actAxes2D && m_actAxes2D->isChecked() != checked) {
            QSignalBlocker blocker(m_actAxes2D);
            m_actAxes2D->setChecked(checked);
        }
    });

    auto* actShowRulers = viewMenu->addAction(tr("Show &Rulers"));
    regShortcut(QStringLiteral("view.rulers"), actShowRulers);
    actShowRulers->setCheckable(true);
    actShowRulers->setChecked(true);
    connect(actShowRulers, &QAction::toggled, m_canvasContainer, &CanvasContainer::setRulersVisible);

    viewMenu->addSeparator();

    m_actSnapToggle = viewMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/view-snap.svg")), tr("Object &Snap (O-Snap)"));
    m_actSnapToggle->setCheckable(true);
    m_actSnapToggle->setChecked(true);
    regShortcut(QStringLiteral("view.snap"), m_actSnapToggle);
    connect(m_actSnapToggle, &QAction::toggled, m_viewport2D, &Viewport2D::setSnapEnabled);

    auto* actClearGuides = viewMenu->addAction(tr("Clear All &Guidelines"), m_viewport2D, &Viewport2D::clearGuidelines);
    regShortcut(QStringLiteral("view.clearGuidelines"), actClearGuides);

    // =======================================================================
    // 4. Model
    // =======================================================================
    auto* modelMenu = menuBar()->addMenu(tr("&Model"));

    regShortcut(QStringLiteral("model.setSize"),
                modelMenu->addAction(tr("&Set Size..."), this, &MainWindow::onModelSetSize));
    regShortcut(QStringLiteral("model.fitToVectors"),
                modelMenu->addAction(tr("&Fit Model to Vectors..."), this, &MainWindow::onModelFitToVectors));
    regShortcut(QStringLiteral("model.setPosition"),
                modelMenu->addAction(tr("Set &Position / Origin..."), this, &MainWindow::onModelSetPosition));
    regShortcut(QStringLiteral("model.adjustResolution"),
                modelMenu->addAction(tr("&Adjust Resolution..."), this, &MainWindow::onModelAdjustResolution));

    modelMenu->addSeparator();

    auto* modelMirror = modelMenu->addMenu(tr("&Mirror Model"));
    regShortcut(QStringLiteral("model.mirrorH"),
                modelMirror->addAction(tr("Mirror &Horizontal (Flip X)"), [this]() { onModelMirror(true, false); }));
    regShortcut(QStringLiteral("model.mirrorV"),
                modelMirror->addAction(tr("Mirror &Vertical (Flip Y)"), [this]() { onModelMirror(false, true); }));
    modelMirror->addAction(tr("Mirror &Both"), [this]() { onModelMirror(true, true); });

    auto* modelRot = modelMenu->addMenu(tr("&Rotate 90 Degrees"));
    regShortcut(QStringLiteral("model.rotateCW"),
                modelRot->addAction(tr("90° &Clockwise"), [this]() { onModelRotate(-90.0); }));
    regShortcut(QStringLiteral("model.rotateCCW"),
                modelRot->addAction(tr("90° &Counter-Clockwise"), [this]() { onModelRotate(90.0); }));
    modelRot->addAction(tr("18&0°"), [this]() { onModelRotate(180.0); });

    modelMenu->addSeparator();

    regShortcut(QStringLiteral("model.addBorder"),
                modelMenu->addAction(tr("Add &Border..."), this, &MainWindow::onModelAddBorder));
    regShortcut(QStringLiteral("model.crop"),
                modelMenu->addAction(tr("&Crop Model"), this, &MainWindow::onModelCrop));
    regShortcut(QStringLiteral("model.invertZ"),
                modelMenu->addAction(tr("&Invert Model Z"), this, &MainWindow::onModelInvertZ));

    // =======================================================================
    // 5. Vectors (Structured according to Phase 3 specification)
    // =======================================================================
    auto* vecMenu = menuBar()->addMenu(tr("&Vectors"));

    // --- Block 1: File & Data ---
    regShortcut(QStringLiteral("vec.import"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/doc-import.svg")),
                                   tr("&Import Vectors..."), this, &MainWindow::onImportVectors));
    regShortcut(QStringLiteral("vec.export"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/doc-export.svg")),
                                   tr("&Export Vectors..."), this, &MainWindow::onExportVectors));
    auto* actVecLib = vecMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/vectors/vector-library.svg")),
        tr("Vector &Library..."),
        this, &MainWindow::onVectorLibrary);
    regShortcut(QStringLiteral("vec.library"), actVecLib);
    auto* actSaveVecLib = vecMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/vectors/vector-save-library.svg")),
        tr("Save Selection to Vector &Library..."),
        this, &MainWindow::onSaveSelectionToVectorLibrary);
    regShortcut(QStringLiteral("vec.saveToLibrary"), actSaveVecLib);

    vecMenu->addSeparator();

    // --- Block 2: Create ---
    auto* createVecMenu = vecMenu->addMenu(tr("&Create"));
    regShortcut(QStringLiteral("vec.createSingleLine"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-line.svg")),
                                         tr("Create &Single Line..."),
                                         this, [this]{ onToolTriggered(CanvasTool::DrawSingleLine); }));
    regShortcut(QStringLiteral("vec.createPolyline"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-polyline.svg")),
                                         tr("&Polyline"),
                                         this, [this]{ onToolTriggered(CanvasTool::DrawLine); }));
    auto* bezAct = createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-bezier.svg")),
                                           tr("&Bézier Curve (Pen Tool)"),
                                           this, [this]{ onToolTriggered(CanvasTool::DrawBezier); });
    regShortcut(QStringLiteral("vec.createBezier"), bezAct);
    regShortcut(QStringLiteral("vec.createArc"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-arc.svg")),
                                         tr("&Arc..."),
                                         this, [this]{ m_toolSettingsDock->showPanel(ActivePanel::CreateArc); m_toolSettingsDock->raise(); }));
    regShortcut(QStringLiteral("vec.createRect"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-rect.svg")),
                                         tr("&Rectangle"),
                                         this, [this]{ onToolTriggered(CanvasTool::DrawRectangle); }));
    regShortcut(QStringLiteral("vec.createCircle"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-circle.svg")),
                                         tr("&Circle"),
                                         this, [this]{ onToolTriggered(CanvasTool::DrawCircle); }));
    regShortcut(QStringLiteral("vec.createEllipse"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-ellipse.svg")),
                                         tr("&Ellipse"),
                                         this, [this]{ onToolTriggered(CanvasTool::DrawEllipse); }));
    regShortcut(QStringLiteral("vec.createPolygon"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-polygon.svg")),
                                         tr("Poly&gon..."),
                                         this, [this]{ m_toolSettingsDock->showPanel(ActivePanel::CreatePolygon); m_toolSettingsDock->raise(); }));
    regShortcut(QStringLiteral("vec.createStar"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-star.svg")),
                                         tr("&Star..."),
                                         this, [this]{ m_toolSettingsDock->showPanel(ActivePanel::CreateStar); m_toolSettingsDock->raise(); }));
    regShortcut(QStringLiteral("vec.createText"),
                createVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/create-text.svg")),
                                         tr("&Text Vector..."),
                                         this, [this]{ m_toolSettingsDock->showPanel(ActivePanel::CreateText); m_toolSettingsDock->raise(); }));

    vecMenu->addSeparator();

    // --- Block 3: Modify & Shape ---
    auto* transAct = vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-transform.svg")),
                                        tr("&Transform Vectors"),
                                        this, [this]{ onToolTriggered(CanvasTool::Transform); });
    regShortcut(QStringLiteral("vec.transform"), transAct);
    auto* nodeAct = vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/view/tool-node-edit.svg")),
                                       tr("&Node Editing"),
                                       this, [this]{ onToolTriggered(CanvasTool::NodeEdit); });
    regShortcut(QStringLiteral("vec.nodeEdit"), nodeAct);

    regShortcut(QStringLiteral("vec.fillet"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-fillet.svg")),
                                   tr("&Fillet / Chamfer..."),
                                   this, [this]{ onToolTriggered(CanvasTool::Fillet); }));
    regShortcut(QStringLiteral("vec.offset"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-offset.svg")),
                                   tr("&Offset Vectors..."),
                                   this, [this]{ m_toolSettingsDock->showPanel(ActivePanel::OffsetVectors); m_toolSettingsDock->raise(); }));
    regShortcut(QStringLiteral("vec.spline"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-smooth.svg")),
                                   tr("&Spline Vectors (Smooth)..."),
                                   this, [this]{
        m_toolSettingsDock->showPanel(ActivePanel::SplineVectors);
        m_toolSettingsDock->raise();
        if (m_viewport2D && m_toolSettingsDock) {
            const auto selectedPolys = m_viewport2D->getSelectedPolylines();
            const auto info = geometry::SplineEngine::analyzeVectors(selectedPolys);
            m_toolSettingsDock->updateSplineVectorInfo(info.lines, info.beziers, info.arcs, info.totalSpans, info.points);
        }
    }));
    regShortcut(QStringLiteral("vec.fitArcs"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-fit-arcs.svg")),
                                   tr("Fit &Arcs to Vectors..."),
                                   this, [this]{
        m_toolSettingsDock->showPanel(ActivePanel::FitArcs);
        m_toolSettingsDock->raise();
        if (m_viewport2D && m_toolSettingsDock) {
            const auto selectedPolys = m_viewport2D->getSelectedPolylines();
            const auto info = geometry::SplineEngine::analyzeVectors(selectedPolys);
            m_toolSettingsDock->updateFitArcsVectorInfo(info.lines, info.beziers, info.arcs, info.totalSpans, info.points);
        }
    }));
    regShortcut(QStringLiteral("vec.bridges"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/editbridgestool-button.svg")),
                                   tr("Create / Edit &Bridges (Holding Tabs)..."),
                                   this, [this]{ onToolTriggered(CanvasTool::EditBridges); }));
    auto* actReverseVectors = vecMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/vectors/vector-reverse.svg")),
        tr("&Reverse Vector Direction"),
        this, [this]{ if (m_viewport2D) m_viewport2D->reverseSelectedVectors(); });
    regShortcut(QStringLiteral("vec.reverse"), actReverseVectors);

    vecMenu->addSeparator();

    // --- Block 4: Topology & Booleans ---
    auto* joinVecMenu = vecMenu->addMenu(tr("&Join Vectors"));
    auto* actJoinSmooth = joinVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/join-smooth.svg")),
                           tr("Join with Smooth Curve"),
                           m_viewport2D, &Viewport2D::joinSelectedWithSmoothCurve);
    regShortcut(QStringLiteral("vec.joinSmooth"), actJoinSmooth);
    auto* actJoinLine = joinVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/join-line.svg")),
                           tr("Join with Line"),
                           m_viewport2D, &Viewport2D::joinSelectedWithLine);
    regShortcut(QStringLiteral("vec.joinLine"), actJoinLine);
    auto* actJoinMove = joinVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/join-move-ends.svg")),
                           tr("Join by Moving End Points"),
                           m_viewport2D, &Viewport2D::joinSelectedByMovingEndPoints);
    regShortcut(QStringLiteral("vec.joinMoveEnds"), actJoinMove);
    auto* actJoinCoincident = joinVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/join-coincident.svg")),
                           tr("Join with Coincident Nodes"),
                           this, [this]{ m_viewport2D->joinSelectedCoincidentNodes(); });
    regShortcut(QStringLiteral("vec.joinCoincident"), actJoinCoincident);

    connect(actJoinSmooth, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveJoinPreview(true, 0); });
    connect(actJoinLine, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveJoinPreview(true, 1); });
    connect(actJoinMove, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveJoinPreview(true, 2); });
    connect(actJoinCoincident, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveJoinPreview(true, 3); });
    connect(joinVecMenu, &QMenu::aboutToHide, this, [this]{ m_viewport2D->clearInteractiveJoinPreview(); });

    auto* closeVecMenu = vecMenu->addMenu(tr("C&lose Vectors"));
    auto* actCloseSmooth = closeVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/close-smooth.svg")),
                            tr("Close with Smooth Curve"),
                            m_viewport2D, &Viewport2D::closeSelectedWithSmoothCurve);
    regShortcut(QStringLiteral("vec.closeSmooth"), actCloseSmooth);
    auto* actCloseLine = closeVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/close-line.svg")),
                            tr("Close with Line"),
                            m_viewport2D, &Viewport2D::closeSelectedWithLine);
    regShortcut(QStringLiteral("vec.closeLine"), actCloseLine);
    auto* actCloseMove = closeVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/close-move-end.svg")),
                            tr("Close by Moving End Point"),
                            m_viewport2D, &Viewport2D::closeSelectedByMovingEndPoint);
    regShortcut(QStringLiteral("vec.closeMoveEnd"), actCloseMove);

    connect(actCloseSmooth, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveClosePreview(true, 0); });
    connect(actCloseLine, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveClosePreview(true, 1); });
    connect(actCloseMove, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveClosePreview(true, 2); });
    connect(closeVecMenu, &QMenu::aboutToHide, this, [this]{ m_viewport2D->clearInteractiveClosePreview(); });

    auto* mergeVecMenu = vecMenu->addMenu(tr("Combine / &Booleans"));
    auto* actWeld = mergeVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/boolean-weld.svg")),
                            tr("Weld (Union)"),
                            m_viewport2D, &Viewport2D::weldSelected);
    regShortcut(QStringLiteral("vec.weld"), actWeld);
    auto* actSubtract = mergeVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/boolean-subtract.svg")),
                            tr("Subtract (Difference)"),
                            m_viewport2D, &Viewport2D::subtractSelected);
    regShortcut(QStringLiteral("vec.subtract"), actSubtract);
    auto* actIntersect = mergeVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/boolean-intersect.svg")),
                            tr("Intersect"),
                            m_viewport2D, &Viewport2D::intersectSelected);
    regShortcut(QStringLiteral("vec.intersect"), actIntersect);

    connect(actWeld, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveBooleanPreview(true, geometry::BooleanOp::Union); });
    connect(actSubtract, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveBooleanPreview(true, geometry::BooleanOp::Difference); });
    connect(actIntersect, &QAction::hovered, this, [this]{ m_viewport2D->setInteractiveBooleanPreview(true, geometry::BooleanOp::Intersection); });
    connect(mergeVecMenu, &QMenu::aboutToHide, this, [this]{ m_viewport2D->clearInteractiveBooleanPreview(); });
    regShortcut(QStringLiteral("vec.explode"),
                mergeVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-explode.svg")),
                                        tr("Explode"),
                                        m_viewport2D, &Viewport2D::explodeSelected));

    auto* actionSlice = new QAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-slice.svg")), tr("&Slice Vectors (Cut by Line)..."), this);
    regShortcut(QStringLiteral("vec.slice"), actionSlice);
    connect(actionSlice, &QAction::triggered, this, [this]{ onToolTriggered(CanvasTool::Slice); });

    auto* actionClip = new QAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-clip.svg")), tr("Clip Vectors to &Boundary..."), this);
    regShortcut(QStringLiteral("vec.clipBoundary"), actionClip);
    connect(actionClip, &QAction::triggered, this, [this]{
        m_toolSettingsDock->showPanel(ActivePanel::ClipBoundary);
        m_toolSettingsDock->show();
        m_toolSettingsDock->raise();
    });

    regShortcut(QStringLiteral("vec.trim"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-trim.svg")),
                                   tr("&Trim Vectors (Scissors)..."),
                                   this, [this]{ m_viewport2D->setCanvasTool(CanvasTool::Trim); }));
    vecMenu->addAction(actionSlice);
    vecMenu->addAction(actionClip);
    regShortcut(QStringLiteral("vec.boundaryFromRelief"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-clip.svg")),
                                   tr("Create &Boundary from Relief..."),
                                   this, &MainWindow::onCreateBoundaryFromRelief));

    vecMenu->addSeparator();

    // --- Block 5: Position & Layout ---
    auto* alignVecMenu = vecMenu->addMenu(tr("&Align Vectors"));
    regShortcut(QStringLiteral("vec.alignLeft"),
                alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-left.svg")),
                                        tr("Align Left"),
                                        this, [this]{ m_viewport2D->alignSelected(AlignMode::Left); }));
    regShortcut(QStringLiteral("vec.alignCenterH"),
                alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-center-h.svg")),
                                        tr("Align Horizontal Center"),
                                        this, [this]{ m_viewport2D->alignSelected(AlignMode::CenterH); }));
    regShortcut(QStringLiteral("vec.alignRight"),
                alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-right.svg")),
                                        tr("Align Right"),
                                        this, [this]{ m_viewport2D->alignSelected(AlignMode::Right); }));
    regShortcut(QStringLiteral("vec.alignTop"),
                alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-top.svg")),
                                        tr("Align Top"),
                                        this, [this]{ m_viewport2D->alignSelected(AlignMode::Top); }));
    regShortcut(QStringLiteral("vec.alignCenterV"),
                alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-center-v.svg")),
                                        tr("Align Vertical Center"),
                                        this, [this]{ m_viewport2D->alignSelected(AlignMode::CenterV); }));
    regShortcut(QStringLiteral("vec.alignBottom"),
                alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-bottom.svg")),
                                        tr("Align Bottom"),
                                        this, [this]{ m_viewport2D->alignSelected(AlignMode::Bottom); }));
    regShortcut(QStringLiteral("vec.alignCenterBoth"),
                alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-center-both.svg")),
                                        tr("Align Center (Mutual / Combined)"),
                                        this, [this]{ m_viewport2D->alignSelected(AlignMode::Center); }));
    regShortcut(QStringLiteral("vec.alignToAnchor"),
                alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-to-anchor.svg")),
                                        tr("Align to Center of Last Selected (Anchor)"),
                                        this, [this]{ m_viewport2D->alignSelected(AlignMode::CenterToAnchor); }));
    auto* actCenterModel = alignVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/align-center-stock.svg")),
                                                  tr("Center in Model"),
                                                  this, [this]{
                                                      if (!m_viewport2D) return;
                                                      if (m_viewport2D->currentTool() == CanvasTool::TransformBitmap) {
                                                          m_viewport2D->centerActiveBitmapInModel();
                                                      } else {
                                                          m_viewport2D->alignSelected(AlignMode::CenterInModel);
                                                      }
                                                  });
    regShortcut(QStringLiteral("vec.centerInModel"), actCenterModel);

    auto* mirrorVecMenu = vecMenu->addMenu(tr("&Mirror Vectors"));
    regShortcut(QStringLiteral("vec.mirrorPanel"),
                mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-center-h.svg")),
                                         tr("&Mirror Settings (Tool Panel)..."),
                                         this, [this]{
                                             m_toolSettingsDock->showPanel(ActivePanel::MirrorVectors);
                                             m_toolSettingsDock->raise();
                                         }));
    mirrorVecMenu->addSeparator();
    mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-top.svg")),
                             tr("Mirror Over Top"),
                             this, [this]{ m_viewport2D->mirrorSelected(MirrorMode::Top); });
    mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-center-v.svg")),
                             tr("Mirror Over Center (V)"),
                             this, [this]{ m_viewport2D->mirrorSelected(MirrorMode::CenterV); });
    mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-bottom.svg")),
                             tr("Mirror Over Bottom"),
                             this, [this]{ m_viewport2D->mirrorSelected(MirrorMode::Bottom); });
    mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-left.svg")),
                             tr("Mirror Over Left"),
                             this, [this]{ m_viewport2D->mirrorSelected(MirrorMode::Left); });
    mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-center-h.svg")),
                             tr("Mirror Over Center (H)"),
                             this, [this]{ m_viewport2D->mirrorSelected(MirrorMode::CenterH); });
    mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-right.svg")),
                             tr("Mirror Over Right"),
                             this, [this]{ m_viewport2D->mirrorSelected(MirrorMode::Right); });
    regShortcut(QStringLiteral("vec.mirrorModelH"),
                mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-model-h.svg")),
                                         tr("Mirror Across Model (H)"),
                                         this, [this]{ m_viewport2D->mirrorSelected(MirrorMode::ModelCenterH); }));
    regShortcut(QStringLiteral("vec.mirrorModelV"),
                mirrorVecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/mirror-model-v.svg")),
                                         tr("Mirror Across Model (V)"),
                                         this, [this]{ m_viewport2D->mirrorSelected(MirrorMode::ModelCenterV); }));

    regShortcut(QStringLiteral("vec.blockCopy"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/copy-block-array.svg")),
                                   tr("Block and Rotate &Copy..."),
                                   this, [this]{
        m_toolSettingsDock->showPanel(ActivePanel::BlockRotateCopy);
        m_toolSettingsDock->raise();
    }));
    regShortcut(QStringLiteral("vec.pasteAlongCurve"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/copy-along-curve.svg")),
                                   tr("Paste Along &Curve..."),
                                   this, [this]{
        m_toolSettingsDock->showPanel(ActivePanel::PasteAlongCurve);
        m_toolSettingsDock->raise();
    }));
    auto* actEnvelopeDistort = vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/distortion-envelope.svg")),
                       tr("&Envelope Distortion..."),
                       this, [this]{
        m_toolSettingsDock->showPanel(ActivePanel::EnvelopeDistortion);
        m_toolSettingsDock->raise();
    });
    regShortcut(QStringLiteral("vec.envelopeDistort"), actEnvelopeDistort);
    regShortcut(QStringLiteral("vec.nesting"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/nesting-vectors.svg")),
                                   tr("&Nest Vectors (Nesting)..."),
                                   this, [this]{
        m_toolSettingsDock->showPanel(ActivePanel::Nesting);
        m_toolSettingsDock->raise();
        if (m_viewport2D && m_toolSettingsDock) {
            m_toolSettingsDock->setModelDimensions(m_document.stock().width, m_document.stock().height);
        }
    }));

    vecMenu->addSeparator();

    // --- Block 6: Diagnostics ---
    regShortcut(QStringLiteral("vec.doctor"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/vector-doctor.svg")),
                                   tr("Vector &Doctor (Diagnostics)..."),
                                   this, [this]{ onRunVectorDoctor(); }));
    regShortcut(QStringLiteral("vec.measure"),
                vecMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/tool-measure.svg")),
                                   tr("&Measure Tool"),
                                   this, [this]{ onToolTriggered(CanvasTool::Measure); }));

    // =======================================================================
    // 6. Bitmap
    // =======================================================================
    auto* bmpMenu = menuBar()->addMenu(tr("&Bitmap"));

    regShortcut(QStringLiteral("bmp.import"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-import.svg")),
                                   tr("&Import Image..."), this, &MainWindow::onImportBitmapImage));
    regShortcut(QStringLiteral("bmp.paste"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-paste.svg")),
                                   tr("&Paste Image from Clipboard"), this, &MainWindow::onPasteBitmapFromClipboard));
    regShortcut(QStringLiteral("bmp.realign"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-realign.svg")),
                                   tr("&Realign / Transform Bitmap"), this, [this] {
                                       if (!m_viewport2D) return;
                                       auto layers = m_document.bitmapLayers();
                                       if (layers.empty()) return;
                                       bool anyUnlocked = false;
                                       for (const auto& l : layers) {
                                           if (!l.locked) {
                                               anyUnlocked = true;
                                               break;
                                           }
                                       }
                                       if (anyUnlocked || m_viewport2D->currentTool() == CanvasTool::TransformBitmap) {
                                           for (auto& l : layers) l.locked = true;
                                           m_document.setBitmapLayers(layers);
                                           syncBitmapLayersToViews();
                                           onToolTriggered(CanvasTool::Select);
                                       } else {
                                           const size_t idx = std::min(m_document.activeBitmapLayerIndex(), layers.size() - 1);
                                           layers[idx].locked = false;
                                           m_document.setBitmapLayers(layers);
                                           m_document.setActiveBitmapLayerIndex(idx);
                                           syncBitmapLayersToViews();
                                           onToolTriggered(CanvasTool::TransformBitmap);
                                       }
                                   }));
    regShortcut(QStringLiteral("bmp.fitModel"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-fit-model.svg")),
                                   tr("&Fit to Model"), this, [this] {
                                       if (m_viewport2D) m_viewport2D->fitActiveBitmapToModel(true);
                                   }));
    regShortcut(QStringLiteral("bmp.centerModel"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-center-model.svg")),
                                   tr("C&enter in Model"), this, [this] {
                                       if (m_viewport2D) m_viewport2D->centerActiveBitmapInModel();
                                   }));
    regShortcut(QStringLiteral("bmp.rotateCW"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-rotate-cw.svg")),
                                   tr("Rotate 90° &Clockwise"), this, [this] {
                                       if (m_bitmapLayersDock) m_bitmapLayersDock->onRotateStep(-90.0);
                                   }));
    regShortcut(QStringLiteral("bmp.rotateCCW"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-rotate-ccw.svg")),
                                   tr("Rotate 90° C&ounter-Clockwise"), this, [this] {
                                       if (m_bitmapLayersDock) m_bitmapLayersDock->onRotateStep(90.0);
                                   }));
    m_actBitmapInvert = bmpMenu->addAction(
        ThemeIcon::get(QStringLiteral(":/icons/icons/bitmap/bitmap-invert.svg"), m_isLightTheme),
        tr("&Invert Colors"), this, &MainWindow::onInvertBitmapColors);
    regShortcut(QStringLiteral("bmp.invertColors"), m_actBitmapInvert);
    bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/edit-delete.svg")),
                       tr("&Delete Active Bitmap Layer"), this, [this] {
                           if (m_bitmapLayersDock) m_bitmapLayersDock->onDeleteLayer(true);
                       });
    bmpMenu->addAction(tr("&Clear All Bitmaps"), this, &MainWindow::onClearAllBitmaps);

    bmpMenu->addSeparator();
    regShortcut(QStringLiteral("bmp.vectorize"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/bitmap-to-vector.svg")),
                                   tr("&Vectorize Bitmap Image..."), this, &MainWindow::onBitmapToVectorRequested));
    regShortcut(QStringLiteral("bmp.toRelief"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-to-relief.svg")),
                                   tr("Bitmap to &Relief..."), this, &MainWindow::onBitmapToReliefRequested));
    regShortcut(QStringLiteral("bmp.halftone"),
                bmpMenu->addAction(QIcon(QStringLiteral(":/icons/icons/bitmap/bitmap-halftone.svg")),
                                   tr("CNC &Halftone..."), this, [this]() { onHalftoneRequested(false); }));

    // =======================================================================
    // 7. Relief
    // =======================================================================
    auto* reliefMenu = menuBar()->addMenu(tr("&Relief"));

    auto* importRelMenu = reliefMenu->addMenu(tr("&Import"));
    auto* actPaste3D = importRelMenu->addAction(tr("3D Model..."));
    actPaste3D->setToolTip(tr("Import 3D Model or Relief (STL, OBJ, RLF, IGES, STEP)..."));
    regShortcut(QStringLiteral("relief.import3d"), actPaste3D);
    connect(actPaste3D, &QAction::triggered, this, &MainWindow::onPaste3DModel);

    auto* exportRelMenu = reliefMenu->addMenu(tr("&Export"));
    auto* actExportStl = exportRelMenu->addAction(tr("3D Mesh..."));
    regShortcut(QStringLiteral("relief.exportStl"), actExportStl);
    connect(actExportStl, &QAction::triggered, this, &MainWindow::onExport3DMesh);
    auto* actExportImg = exportRelMenu->addAction(tr("Export Heightfield Image..."));
    regShortcut(QStringLiteral("relief.exportImg"), actExportImg);
    connect(actExportImg, &QAction::triggered, this, &MainWindow::onExportHeightfieldImage);

    auto* actRelLib = reliefMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/relief-library.svg")),
        tr("&3D Library..."),
        this, &MainWindow::onReliefLibrary);
    regShortcut(QStringLiteral("relief.library3d"), actRelLib);
    auto* actSaveRelLib = reliefMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/relief-save-library.svg")),
        tr("Save Active Relief to 3D &Library..."),
        this, &MainWindow::onSaveActiveReliefToLibrary);
    regShortcut(QStringLiteral("relief.saveToLibrary"), actSaveRelLib);
    auto* actTransformRelief = reliefMenu->addAction(tr("&Transform Relief / 3D Model..."));
    regShortcut(QStringLiteral("relief.transform"), actTransformRelief);
    connect(actTransformRelief, &QAction::triggered, [this] {
        if (m_toolSettingsDock) {
            m_toolSettingsDock->showPanel(ActivePanel::TransformRelief);
            m_toolSettingsDock->show();
            m_toolSettingsDock->raise();
        }
    });

    reliefMenu->addSeparator();

    auto* createRelMenu = reliefMenu->addMenu(tr("&Create"));
    auto* actShapeEd = createRelMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ShapeDome.svg")),
                                                tr("&Shape Editor..."));
    regShortcut(QStringLiteral("relief.shapeEditor"), actShapeEd);
    connect(actShapeEd, &QAction::triggered, this, &MainWindow::onShapeEditorRequested);
    auto* actTwoRail = createRelMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/ReliefTwoRailSweep.svg")),
        tr("&Two-Rail Sweep..."));
    regShortcut(QStringLiteral("relief.twoRail"), actTwoRail);
    connect(actTwoRail, &QAction::triggered, this, &MainWindow::onTwoRailSweepRequested);
    auto* actSpinTurn = createRelMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/ReliefSpinTurn.svg")),
        tr("&Spin / Turn..."));
    regShortcut(QStringLiteral("relief.spinTurn"), actSpinTurn);
    connect(actSpinTurn, &QAction::triggered, this, &MainWindow::onSpinTurnRequested);
    auto* actWeave = createRelMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/ReliefWeave.svg")),
        tr("&Weave Relief..."));
    regShortcut(QStringLiteral("relief.weave"), actWeave);
    connect(actWeave, &QAction::triggered, this, &MainWindow::onWeaveReliefRequested);
    auto* actExtrudeRel = createRelMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/ReliefExtrude.svg")),
        tr("&Extrude Relief..."));
    regShortcut(QStringLiteral("relief.extrude"), actExtrudeRel);
    connect(actExtrudeRel, &QAction::triggered, this, &MainWindow::onExtrudeReliefRequested);
    auto* actTextureRel = createRelMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/ReliefTexture.svg")),
        tr("Te&xture Relief..."));
    regShortcut(QStringLiteral("relief.texture"), actTextureRel);
    connect(actTextureRel, &QAction::triggered, this, &MainWindow::onTextureReliefRequested);
    auto* actEmbossRel = createRelMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/ReliefEmboss.svg")),
        tr("Em&boss Relief..."));
    regShortcut(QStringLiteral("relief.emboss"), actEmbossRel);
    connect(actEmbossRel, &QAction::triggered, this, &MainWindow::onEmbossReliefRequested);
    auto* actTestDome = createRelMenu->addAction(tr("Create Test Dome Relief"));
    connect(actTestDome, &QAction::triggered, this, &MainWindow::onCreateTestDomeRelief);

    auto* editRelMenu = reliefMenu->addMenu(tr("&Edit"));
    auto* actScaleRel = editRelMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefScaleZ.svg")),
                                               tr("Scale Relief..."));
    regShortcut(QStringLiteral("relief.scale"), actScaleRel);
    connect(actScaleRel, &QAction::triggered, this, &MainWindow::onScaleRelief);
    auto* actInvertRel = editRelMenu->addAction(tr("Invert Relief"));
    regShortcut(QStringLiteral("relief.invert"), actInvertRel);
    connect(actInvertRel, &QAction::triggered, this, &MainWindow::onInvertRelief);
    auto* actSmoothRel = editRelMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefSmooth.svg")),
                                                tr("Smooth Relief..."));
    regShortcut(QStringLiteral("relief.smooth"), actSmoothRel);
    connect(actSmoothRel, &QAction::triggered, this, &MainWindow::onSmoothReliefRequested);
    auto* actOffsetRel = editRelMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefOffset.svg")),
                                                tr("Offset Relief..."));
    regShortcut(QStringLiteral("relief.offset"), actOffsetRel);
    connect(actOffsetRel, &QAction::triggered, this, &MainWindow::onOffsetReliefRequested);
    editRelMenu->addSeparator();
    auto* actZeroIn = editRelMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefZeroInside.svg")),
                                             tr("Zero Inside Vector(s)..."));
    regShortcut(QStringLiteral("relief.zeroInside"), actZeroIn);
    connect(actZeroIn, &QAction::triggered, this, [this]() {
        onZeroReliefRequested(relief::ZeroVectorScope::Inside);
    });
    auto* actZeroOut = editRelMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefZeroOutside.svg")),
                                              tr("Zero Outside Vector(s)..."));
    regShortcut(QStringLiteral("relief.zeroOutside"), actZeroOut);
    connect(actZeroOut, &QAction::triggered, this, [this]() {
        onZeroReliefRequested(relief::ZeroVectorScope::Outside);
    });

    auto* sculptMenu = reliefMenu->addMenu(tr("&Sculpt"));
    auto* actSculptSmooth = sculptMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/sculpt_smooth.svg")), tr("Smooth Brush"));
    regShortcut(QStringLiteral("sculpt.smooth"), actSculptSmooth);
    connect(actSculptSmooth, &QAction::triggered, this, [this]() {
        onSculptRequested(relief::BrushType::Smooth);
    });
    auto* actSculptDeposit = sculptMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/sculpt_deposit.svg")), tr("Deposit Brush"));
    regShortcut(QStringLiteral("sculpt.deposit"), actSculptDeposit);
    connect(actSculptDeposit, &QAction::triggered, this, [this]() {
        onSculptRequested(relief::BrushType::Deposit);
    });
    auto* actSculptCarve = sculptMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/sculpt_carve.svg")), tr("Carve Brush"));
    regShortcut(QStringLiteral("sculpt.carve"), actSculptCarve);
    connect(actSculptCarve, &QAction::triggered, this, [this]() {
        onSculptRequested(relief::BrushType::Carve);
    });
    auto* actSculptSmudge = sculptMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/sculpt_smudge.svg")), tr("Smudge Brush"));
    regShortcut(QStringLiteral("sculpt.smudge"), actSculptSmudge);
    connect(actSculptSmudge, &QAction::triggered, this, [this]() {
        onSculptRequested(relief::BrushType::Smudge);
    });
    auto* actSculptEraser = sculptMenu->addAction(
        QIcon(QStringLiteral(":/icons/icons/relief/sculpt_eraser.svg")), tr("Eraser Brush"));
    regShortcut(QStringLiteral("sculpt.eraser"), actSculptEraser);
    connect(actSculptEraser, &QAction::triggered, this, [this]() {
        onSculptRequested(relief::BrushType::Erase);
    });

    reliefMenu->addSeparator();

    auto* actResetRelief = reliefMenu->addAction(tr("&Reset Relief"));
    regShortcut(QStringLiteral("relief.reset"), actResetRelief);
    connect(actResetRelief, &QAction::triggered, this, &MainWindow::onResetRelief);

    // =======================================================================
    // 8. Toolpaths
    // =======================================================================
    auto* camMenu = menuBar()->addMenu(tr("&Toolpaths"));

    regShortcut(QStringLiteral("cam.materialSetup"),
                camMenu->addAction(tr("&Material Setup..."), this, &MainWindow::onMaterialSetupRequested));
    regShortcut(QStringLiteral("cam.toolDatabase"),
                camMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/ToolDatabase.svg")),
                                   tr("&Tool Database..."), this, &MainWindow::onToolDatabaseRequested));
    regShortcut(QStringLiteral("cam.createFormTool"),
                camMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/tool_form.svg")),
                                   tr("Create Custom &Form Tool..."), this, &MainWindow::onCreateCustomFormTool));

    camMenu->addSeparator();

    auto* tp2dMenu = camMenu->addMenu(tr("New &2D Toolpath"));
    regShortcut(QStringLiteral("cam.profile2d"),
                tp2dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/2dtp_profile.svg")),
                                    tr("2D &Profile Toolpath..."), this, [this]() { showProfileToolpathPanel(0); }));
    regShortcut(QStringLiteral("cam.pocket2d"),
                tp2dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/2dtp_pocket.svg")),
                                    tr("2D &Pocket (Clearing)..."), this, [this]() { showPocketToolpathPanel(0); }));
    regShortcut(QStringLiteral("cam.vcarve"),
                tp2dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/2dtp_vcarve.svg")),
                                    tr("V-Bit &Carving..."), this, [this]() { showVCarveToolpathPanel(0); }));
    regShortcut(QStringLiteral("cam.drilling2d"),
                tp2dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/2dtp_drill.svg")),
                                    tr("2D &Drilling Toolpath..."), this, [this]() { showDrillingToolpathPanel(0); }));
    regShortcut(QStringLiteral("cam.roundover2d"),
                tp2dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/2dtp_roundover.svg")),
                                    tr("2D Edge &Roundover / Moulding..."), this, [this]() { showRoundoverToolpathPanel(0); }));

    auto* tp3dMenu = camMenu->addMenu(tr("New &3D Toolpath"));
    regShortcut(QStringLiteral("cam.relief3d"),
                tp3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/3dtp_relief.svg")),
                                    tr("3D &Machine Relief..."), this, [this]() { showReliefToolpathPanel(0); }));
    regShortcut(QStringLiteral("cam.roughing3d"),
                tp3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/3dtp_roughing.svg")),
                                    tr("3D &Roughing (Z-Level)..."), this, [this]() { showZLevelRoughingToolpathPanel(0); }));
    regShortcut(QStringLiteral("cam.feature3d"),
                tp3dMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/3dtp_feature.svg")),
                                    tr("3D &Feature Machining..."), this, [this]() { showFeatureMachiningToolpathPanel(0); }));

    camMenu->addSeparator();

    regShortcut(QStringLiteral("cam.saveGcode"),
                camMenu->addAction(QIcon(QStringLiteral(":/icons/icons/vectors/ToolpathsSave.svg")),
                                   tr("&Save Toolpaths (G-Code)..."), this, &MainWindow::onSaveToolpathsRequested));
    camMenu->addAction(tr("&Load Toolpath Template..."), this, &MainWindow::onLoadToolpathTemplate);
    camMenu->addAction(tr("Save Toolpaths as &Template..."), this, &MainWindow::onSaveToolpathsTemplate);

    camMenu->addSeparator();

    regShortcut(QStringLiteral("cam.recalculate"),
                camMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/toolpath-recalculate.svg")),
                                   tr("&Recalculate Toolpath"), this, &MainWindow::onRecalculateSelectedToolpath));
    regShortcut(QStringLiteral("cam.batchCalculate"),
                camMenu->addAction(tr("&Batch Calculate Toolpaths..."), this, &MainWindow::onBatchCalculateToolpaths));
    regShortcut(QStringLiteral("cam.summary"),
                camMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/toolpath-summary.svg")),
                                   tr("&Toolpath Summary / Report..."), this, [this]() { onToolpathSummaryRequested(-1); }));

    camMenu->addSeparator();

    auto* simMenu = camMenu->addMenu(tr("&Simulation"));
    m_actSimAnimated = simMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/sim-selected.svg")),
                                          tr("Simulate Toolpath (&Animated)..."),
                                          this, [this]{ onSimulateToolpath(true); });
    regShortcut(QStringLiteral("cam.simAnimated"), m_actSimAnimated);
    m_actSimAnimated->setToolTip(tr("Simulate Toolpath with Animated 3D Playback"));

    m_actSimFast = simMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/SimulationFast.svg")),
                                      tr("Simulate Toolpath (&Fast)"),
                                      this, [this]{ onSimulateToolpath(false); });
    regShortcut(QStringLiteral("cam.simFast"), m_actSimFast);
    m_actSimFast->setToolTip(tr("Simulate Toolpath with Instant Fast Material Removal"));

    m_actSimAll = simMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/SimulationPlayAll.svg")),
                                     tr("Simulate &All Toolpaths"),
                                     this, &MainWindow::onSimulateAllToolpaths);
    regShortcut(QStringLiteral("cam.simAll"), m_actSimAll);
    m_actSimAll->setToolTip(tr("Simulate All Toolpaths in the Project"));

    m_actSimSelect = simMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/SimulationSelect.svg")),
                                        tr("Simulate &Selected Toolpaths..."),
                                        this, &MainWindow::onSimulateSelectToolpaths);
    m_actSimSelect->setToolTip(tr("Select a Custom Subset of Toolpaths to Simulate"));

    simMenu->addSeparator();

    m_actResetSimulation = simMenu->addAction(QIcon(QStringLiteral(":/icons/icons/cam/SimulationReset.svg")),
                                              tr("&Reset Simulation"),
                                              this, &MainWindow::onResetSimulation);
    regShortcut(QStringLiteral("cam.simReset"), m_actResetSimulation);
    m_actResetSimulation->setToolTip(tr("Reset Simulation Block to Virgin Stock"));

    m_actDeleteSimulation = simMenu->addAction(QIcon(QStringLiteral(":/icons/icons/file/edit-delete.svg")),
                                               tr("&Delete Simulation"),
                                               this, &MainWindow::onDeleteSimulation);
    regShortcut(QStringLiteral("cam.simDelete"), m_actDeleteSimulation);
    m_actDeleteSimulation->setToolTip(tr("Delete Simulation Block and Clear View"));

    simMenu->addSeparator();

    m_actDeleteWasteMaterial = simMenu->addAction(QIcon(QStringLiteral(":/icons/icons/sim/DeleteWaste.svg")),
                                                  tr("Delete &Waste Material"),
                                                  this, &MainWindow::onDeleteWasteMaterial);
    regShortcut(QStringLiteral("cam.deleteWaste"), m_actDeleteWasteMaterial);
    m_actDeleteWasteMaterial->setCheckable(true);
    m_actDeleteWasteMaterial->setToolTip(tr("Delete Waste Material by Clicking Disconnected Scrap in 3D View"));

    m_actCreateReliefFromSim = simMenu->addAction(QIcon(QStringLiteral(":/icons/icons/relief/ReliefLayerAdd.svg")),
                                                  tr("Create &Relief from Simulation"),
                                                  this, &MainWindow::onCreateReliefFromSimulation);
    regShortcut(QStringLiteral("cam.reliefFromSim"), m_actCreateReliefFromSim);
    m_actCreateReliefFromSim->setToolTip(tr("Convert Simulated Stock Surface into a New Relief Layer"));

    auto* drawTpMenu = camMenu->addMenu(tr("Toolpath &Drawing"));
    m_actShowRapidMenu = drawTpMenu->addAction(tr("Show Rapid Moves (G0)"));
    regShortcut(QStringLiteral("cam.showRapid"), m_actShowRapidMenu);
    m_actShowRapidMenu->setCheckable(true);
    m_actShowRapidMenu->setChecked(true);
    connect(m_actShowRapidMenu, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowRapidMoves(checked);
        if (m_actShowRapid3D && m_actShowRapid3D->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowRapid3D);
            m_actShowRapid3D->setChecked(checked);
        }
    });

    m_actShowFeedMenu = drawTpMenu->addAction(tr("Show Feed Moves (G1)"));
    regShortcut(QStringLiteral("cam.showFeed"), m_actShowFeedMenu);
    m_actShowFeedMenu->setCheckable(true);
    m_actShowFeedMenu->setChecked(true);
    connect(m_actShowFeedMenu, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowFeedMoves(checked);
        if (m_actShowFeed3D && m_actShowFeed3D->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowFeed3D);
            m_actShowFeed3D->setChecked(checked);
        }
    });

    m_actShowDirectionArrowsMenu = drawTpMenu->addAction(tr("Show Toolpath Direction Arrows"));
    regShortcut(QStringLiteral("cam.showArrows"), m_actShowDirectionArrowsMenu);
    m_actShowDirectionArrowsMenu->setCheckable(true);
    m_actShowDirectionArrowsMenu->setChecked(m_viewport2D ? m_viewport2D->isToolpathDirectionArrowsVisible() : true);
    connect(m_actShowDirectionArrowsMenu, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport2D) m_viewport2D->setShowToolpathDirectionArrows(checked);
    });

    // =======================================================================
    // 9. Window
    // =======================================================================
    auto* winMenu = menuBar()->addMenu(tr("&Window"));
    regShortcut(QStringLiteral("win.assistant"),
                winMenu->addAction(tr("&Assistant"), this, [this]{
        if (m_leftSplitter) m_leftSplitter->show();
        if (m_leftPrimaryTabs && m_assistantDock) {
            m_leftPrimaryTabs->show();
            m_assistantDock->show();
            m_leftPrimaryTabs->setCurrentWidget(m_assistantDock);
        }
    }));
    regShortcut(QStringLiteral("win.toolSettings"),
                winMenu->addAction(tr("&Tool Settings"), this, [this]{
        if (m_leftSplitter) m_leftSplitter->show();
        if (m_leftPrimaryTabs && m_toolSettingsDock) {
            m_leftPrimaryTabs->show();
            m_toolSettingsDock->show();
            m_leftPrimaryTabs->setCurrentWidget(m_toolSettingsDock);
        }
    }));
    regShortcut(QStringLiteral("win.toolpaths"),
                winMenu->addAction(tr("&Toolpaths"), this, [this]{
        if (m_leftSplitter) m_leftSplitter->show();
        if (m_leftPrimaryTabs && m_toolpathDock) {
            m_leftPrimaryTabs->show();
            m_toolpathDock->show();
            m_leftPrimaryTabs->setCurrentWidget(m_toolpathDock);
        }
    }));
    winMenu->addSeparator();
    regShortcut(QStringLiteral("win.vectorLayers"),
                winMenu->addAction(tr("&Vector Layers"), this, [this]{
        if (m_rightTabs && m_vectorLayersDock) {
            m_rightTabs->show();
            m_vectorLayersDock->show();
            m_rightTabs->setCurrentWidget(m_vectorLayersDock);
        }
    }));
    if (m_reliefLayersDock) {
        regShortcut(QStringLiteral("win.reliefLayers"),
                    winMenu->addAction(tr("&Relief Layers"), this, [this]{
            if (m_rightTabs) {
                m_rightTabs->show();
                m_reliefLayersDock->show();
                m_rightTabs->setCurrentWidget(m_reliefLayersDock);
            }
        }));
    }
    if (m_bitmapLayersDock) {
        regShortcut(QStringLiteral("win.bitmapLayers"),
                    winMenu->addAction(tr("&Bitmap Layers"), this, [this]{
            if (m_rightTabs) {
                m_rightTabs->show();
                m_bitmapLayersDock->show();
                m_rightTabs->setCurrentWidget(m_bitmapLayersDock);
            }
        }));
    }

    winMenu->addSeparator();
    regShortcut(QStringLiteral("win.saveLayout"),
                winMenu->addAction(tr("&Save Workspace Layout..."), this, &MainWindow::onSaveWorkspaceLayout));
    regShortcut(QStringLiteral("win.loadLayout"),
                winMenu->addAction(tr("&Load Workspace Layout..."), this, &MainWindow::onLoadWorkspaceLayout));
    regShortcut(QStringLiteral("win.resetLayout"),
                winMenu->addAction(tr("&Reset Workspace Layout"), this, &MainWindow::resetWorkspaceLayout));

    // Track workspace-only menus and their actions so they stay disabled on the Start Screen
    m_modelOnlyMenus = {viewMenu, modelMenu, vecMenu, bmpMenu, reliefMenu, camMenu, winMenu};
    std::function<void(QMenu*)> collectMenuActions = [&](QMenu* menu) {
        if (!menu) return;
        for (QAction* act : menu->actions()) {
            if (!act) continue;
            if (act->menu()) {
                collectMenuActions(act->menu());
            } else if (!act->isSeparator()) {
                m_modelOnlyActions.push_back(act);
            }
        }
    };
    for (QMenu* m : m_modelOnlyMenus) {
        collectMenuActions(m);
    }

    // =======================================================================
    // 10. Help
    // =======================================================================
    auto* helpMenu = menuBar()->addMenu(tr("&Help"));
    regShortcut(QStringLiteral("help.userManual"),
                helpMenu->addAction(tr("&User Manual"), this, &MainWindow::onUserManual));
    helpMenu->addAction(tr("&Getting Started & Tutorials"), this, &MainWindow::showWelcomeDialog);
    regShortcut(QStringLiteral("help.quickGuide"),
                helpMenu->addAction(tr("&Quick Guide & Docs..."), this, &MainWindow::onQuickGuide));
    helpMenu->addSeparator();
    regShortcut(QStringLiteral("help.website"),
                helpMenu->addAction(tr("DegMill &Website..."), this, &MainWindow::onWebsite));
    regShortcut(QStringLiteral("help.reportBug"),
                helpMenu->addAction(tr("&Report a Bug..."), this, &MainWindow::onReportBug));
    regShortcut(QStringLiteral("help.support"),
                helpMenu->addAction(tr("&Support / Donate..."), this, &MainWindow::onSupportDonate));
    helpMenu->addSeparator();
    helpMenu->addAction(tr("&About DegMill..."), this, &MainWindow::onAbout);
}

void MainWindow::createToolBars() {
    m_contextToolBar = addToolBar(tr("Tool Context Options"));
    m_contextToolBar->setIconSize(QSize(28, 28));
    m_contextToolBar->setMovable(false);
    updateToolBarTheme(m_isLightTheme);
    updateContextToolBar(CanvasTool::Select);

    updateSimulationStateUI();
}

void MainWindow::updateToolBarTheme(bool isLight) {
    if (!m_contextToolBar) return;
    if (isLight) {
        m_contextToolBar->setStyleSheet(QStringLiteral(
            "QToolBar { background-color: #FFFFFF; border-bottom: 1px solid #CBD5E1; padding: 2px 4px; spacing: 2px; }"
            "QToolButton { background-color: transparent; border: none; border-radius: 4px; padding: 2px; margin: 1px; color: #18181B; }"
            "QToolButton:hover { background-color: #EEEEEE; border: none; color: #18181B; }"
            "QToolButton:pressed { background-color: #E0E0E0; border: none; color: #18181B; }"
            "QToolButton:checked { background-color: #EEEEEE; border: none; color: #18181B; }"
            "QToolButton:checked:hover { background-color: #E0E0E0; border: none; color: #18181B; }"
            "QToolButton:disabled { background-color: transparent; opacity: 0.35; border: none; }"
            "QToolBar QSlider::groove:horizontal { height: 4px; background: #CBD5E1; border-radius: 2px; }"
            "QToolBar QSlider::sub-page:horizontal { background: #D97724; border-radius: 2px; }"
            "QToolBar QSlider::handle:horizontal { background: #FFFFFF; border: 1.5px solid #D97724; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }"
            "QToolBar QSlider::handle:horizontal:hover { background: #FFF7ED; border-color: #B45309; }"
            "QToolBar QSlider::groove:horizontal:disabled { background: #E2E8F0; }"
            "QToolBar QSlider::sub-page:horizontal:disabled { background: #CBD5E1; }"
            "QToolBar QSlider::handle:horizontal:disabled { background: #F1F5F9; border-color: #94A3B8; }"
        ));
    } else {
        m_contextToolBar->setStyleSheet(QStringLiteral(
            "QToolBar { background-color: #212124; border-bottom: 1px solid #2e2e32; padding: 2px 4px; spacing: 2px; }"
            "QToolButton { background-color: transparent; border: none; border-radius: 4px; padding: 2px; margin: 1px; color: #E4E4E7; }"
            "QToolButton:hover { background-color: rgba(255, 255, 255, 0.08); border: none; }"
            "QToolButton:pressed { background-color: #2F2F34; border: none; }"
            "QToolButton:checked { background-color: #38383E; border: none; }"
            "QToolButton:checked:hover { background-color: #424248; border: none; }"
            "QToolButton:disabled { background-color: transparent; opacity: 0.35; border: none; }"
            "QToolBar QSlider::groove:horizontal { height: 4px; background: #38383E; border-radius: 2px; }"
            "QToolBar QSlider::sub-page:horizontal { background: #D97724; border-radius: 2px; }"
            "QToolBar QSlider::handle:horizontal { background: #E4E4E7; border: 1px solid #D97724; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }"
            "QToolBar QSlider::handle:horizontal:hover { background: #FF8C00; border-color: #FF8C00; }"
            "QToolBar QSlider::groove:horizontal:disabled { background: #27272A; }"
            "QToolBar QSlider::sub-page:horizontal:disabled { background: #3F3F46; }"
            "QToolBar QSlider::handle:horizontal:disabled { background: #52525B; border-color: #3F3F46; }"
        ));
    }
}

void MainWindow::updateContextToolBar(CanvasTool /*tool*/) {
    if (!m_contextToolBar) return;
    if (m_viewLayout == ViewLayout::Tabbed && viewCurrentIndex() == 1) {
        update3DToolBar();
        return;
    }
    m_actAxes2D = nullptr;
    m_actSnap2D = nullptr;
    m_actShowRapid3D = nullptr;
    m_actShowFeed3D = nullptr;
    m_actZeroPlane3D = nullptr;
    m_actOrigin3D = nullptr;
    m_actVectors3D = nullptr;
    m_actStockBlock = nullptr;
    m_actHeightSpectrum = nullptr;
    m_actReliefDepth2D = nullptr;
    m_sliderReliefOpacity2D = nullptr;
    m_contextToolBar->clear();
    m_contextToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);

    // Fixed Group: View, Zoom & Snapping
    auto* actFit = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/zoom-fit.svg"), m_isLightTheme), tr("Fit"));
    actFit->setToolTip(tooltipWithShortcut(tr("Fit Entire Model to Viewport"), QStringLiteral("view.fit")));
    connect(actFit, &QAction::triggered, m_viewport2D, &Viewport2D::zoomToFit);

    auto* actZoom1To1 = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/zoom-1to1.svg"), m_isLightTheme), QStringLiteral("1:1"));
    actZoom1To1->setToolTip(tr("Zoom 1:1 (Real Scale 100%)"));
    connect(actZoom1To1, &QAction::triggered, m_viewport2D, &Viewport2D::zoom1To1);

    auto* actZoomIn = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/zoom-in.svg"), m_isLightTheme), tr("Zoom In"));
    actZoomIn->setToolTip(tr("Zoom In (+)"));
    connect(actZoomIn, &QAction::triggered, m_viewport2D, &Viewport2D::zoomIn);

    auto* actZoomOut = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/zoom-out.svg"), m_isLightTheme), tr("Zoom Out"));
    actZoomOut->setToolTip(tr("Zoom Out (-)"));
    connect(actZoomOut, &QAction::triggered, m_viewport2D, &Viewport2D::zoomOut);

    auto* actZoomSel = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/zoom-selection.svg"), m_isLightTheme), tr("Zoom Selection"));
    actZoomSel->setToolTip(tr("Zoom to Selected Vectors"));
    connect(actZoomSel, &QAction::triggered, m_viewport2D, &Viewport2D::zoomToSelection);

    m_contextToolBar->addSeparator();

    m_actAxes2D = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/ViewAxes.svg"), m_isLightTheme), tr("Axes"));
    m_actAxes2D->setToolTip(tooltipWithShortcut(tr("Show/Hide Cartesian Origin and Axes"), QStringLiteral("view.origin2d")));
    m_actAxes2D->setCheckable(true);
    m_actAxes2D->setChecked(m_viewport2D->isOriginAxesVisible());
    connect(m_actAxes2D, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport2D) m_viewport2D->setShowOriginAxes(checked);
        if (m_actShowOrigin2DMenu && m_actShowOrigin2DMenu->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowOrigin2DMenu);
            m_actShowOrigin2DMenu->setChecked(checked);
        }
    });

    m_actSnap2D = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/SnapToggle.svg"), m_isLightTheme), tr("Snap"));
    m_actSnap2D->setToolTip(tooltipWithShortcut(tr("Toggle Object Snap"), QStringLiteral("view.snap")));
    m_actSnap2D->setCheckable(true);
    m_actSnap2D->setChecked(m_viewport2D->isSnapEnabled());
    connect(m_actSnap2D, &QAction::toggled, m_viewport2D, &Viewport2D::setSnapEnabled);

    m_contextToolBar->addSeparator();

    // 2D Active Relief Depth Preview + Opacity Slider
    m_actReliefDepth2D = m_contextToolBar->addAction(
        ThemeIcon::get(QStringLiteral(":/icons/icons/view/View2DReliefPreview.svg"), m_isLightTheme),
        tr("Relief Preview")
    );
    m_actReliefDepth2D->setToolTip(tr("Show/Hide Active 3D Relief Depth Map in 2D View"));
    m_actReliefDepth2D->setCheckable(true);
    m_actReliefDepth2D->setChecked(m_viewport2D->isReliefDepthMapVisible());

    const int initialOpacityPct = qRound(m_viewport2D->reliefDepthOpacity() * 100.0);
    m_sliderReliefOpacity2D = new QSlider(Qt::Horizontal, m_contextToolBar);
    m_sliderReliefOpacity2D->setRange(0, 100);
    m_sliderReliefOpacity2D->setValue(initialOpacityPct);
    m_sliderReliefOpacity2D->setFixedWidth(92);
    m_sliderReliefOpacity2D->setFixedHeight(24);
    m_sliderReliefOpacity2D->setEnabled(m_viewport2D->isReliefDepthMapVisible());
    m_sliderReliefOpacity2D->setToolTip(tr("Relief Depth Preview Opacity: %1%").arg(initialOpacityPct));
    m_contextToolBar->addWidget(m_sliderReliefOpacity2D);

    connect(m_actReliefDepth2D, &QAction::toggled, this, [this](bool checked) {
        if (m_viewport2D) {
            m_viewport2D->setShowReliefDepthMap(checked);
        }
        if (m_actReliefDepthMenu && m_actReliefDepthMenu->isChecked() != checked) {
            QSignalBlocker blocker(m_actReliefDepthMenu);
            m_actReliefDepthMenu->setChecked(checked);
        }
        if (m_sliderReliefOpacity2D) {
            m_sliderReliefOpacity2D->setEnabled(checked);
        }
        if (checked) {
            syncReliefToViewport();
        }
    });
    connect(m_sliderReliefOpacity2D, &QSlider::valueChanged, this, [this](int val) {
        if (m_viewport2D) {
            m_viewport2D->setReliefDepthOpacity(static_cast<double>(val) / 100.0);
        }
        if (m_sliderReliefOpacity2D) {
            m_sliderReliefOpacity2D->setToolTip(tr("Relief Depth Preview Opacity: %1%").arg(val));
        }
    });

    appendThemeSwitchToToolBar();
}

void MainWindow::update3DToolBar() {
    if (!m_contextToolBar || !m_viewport3D) return;
    m_actAxes2D = nullptr;
    m_actSnap2D = nullptr;
    m_actShowRapid3D = nullptr;
    m_actShowFeed3D = nullptr;
    m_actZeroPlane3D = nullptr;
    m_actOrigin3D = nullptr;
    m_actVectors3D = nullptr;
    m_actStockBlock = nullptr;
    m_actHeightSpectrum = nullptr;
    m_actReliefDepth2D = nullptr;
    m_sliderReliefOpacity2D = nullptr;
    m_contextToolBar->clear();
    m_contextToolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);

    // 1. Navigation & Standard Views
    auto* actFit = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/zoom-fit.svg"), m_isLightTheme), tr("Fit"));
    actFit->setToolTip(tooltipWithShortcut(tr("Fit 3D View to Model"), QStringLiteral("view.fit")));
    connect(actFit, &QAction::triggered, m_viewport3D, &Viewport3D::fitToView);

    m_contextToolBar->addSeparator();

    // 2. DegMill Viewport 3D Scene Toggles
    m_actZeroPlane3D = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/View3DZeroPlane.svg"), m_isLightTheme), tr("Zero Plane"));
    m_actZeroPlane3D->setToolTip(tr("Toggle Zero Plane (Z=0) Visibility"));
    m_actZeroPlane3D->setCheckable(true);
    m_actZeroPlane3D->setChecked(m_viewport3D->isZeroPlaneVisible());
    connect(m_actZeroPlane3D, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowZeroPlane(checked);
        if (m_actShowZeroPlaneMenu && m_actShowZeroPlaneMenu->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowZeroPlaneMenu);
            m_actShowZeroPlaneMenu->setChecked(checked);
        }
    });

    m_actOrigin3D = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/View3DOrigin.svg"), m_isLightTheme), tr("Origin"));
    m_actOrigin3D->setToolTip(tooltipWithShortcut(tr("Toggle Workpiece Origin (0,0,0) Tripod Visibility"), QStringLiteral("view.origin3d")));
    m_actOrigin3D->setCheckable(true);
    m_actOrigin3D->setChecked(m_viewport3D->isOriginAxesVisible());
    connect(m_actOrigin3D, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowOriginAxes(checked);
        if (m_actShowOrigin3DMenu && m_actShowOrigin3DMenu->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowOrigin3DMenu);
            m_actShowOrigin3DMenu->setChecked(checked);
        }
    });

    m_actStockBlock = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/View3DStockBlock.svg"), m_isLightTheme), tr("Stock Block"));
    m_actStockBlock->setToolTip(tr("Toggle Material Stock Block Visibility"));
    m_actStockBlock->setCheckable(true);
    m_actStockBlock->setChecked(m_viewport3D->isStockBlockVisible());
    connect(m_actStockBlock, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowStockBlock(checked);
        if (m_actShowStockBlockMenu && m_actShowStockBlockMenu->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowStockBlockMenu);
            m_actShowStockBlockMenu->setChecked(checked);
        }
    });

    m_actVectors3D = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/view/View3DVectors.svg"), m_isLightTheme), tr("Vectors 3D"));
    m_actVectors3D->setToolTip(tr("Toggle 3D Vector Curve Visibility"));
    m_actVectors3D->setCheckable(true);
    m_actVectors3D->setChecked(m_viewport3D->isVectorsVisible());
    connect(m_actVectors3D, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowVectors(checked);
        if (m_actShowVectors3DMenu && m_actShowVectors3DMenu->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowVectors3DMenu);
            m_actShowVectors3DMenu->setChecked(checked);
        }
    });

    m_contextToolBar->addSeparator();

    // 3. DegMill Toolpath Display Toggles
    m_actShowRapid3D = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/cam/toolpath-rapids.svg"), m_isLightTheme), tr("Rapids G0"));
    m_actShowRapid3D->setToolTip(tr("Toggle Rapid Moves (G0 - Red Lines) Visibility in 3D View"));
    m_actShowRapid3D->setCheckable(true);
    m_actShowRapid3D->setChecked(m_viewport3D->isRapidMovesVisible());
    connect(m_actShowRapid3D, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowRapidMoves(checked);
        if (m_actShowRapidMenu && m_actShowRapidMenu->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowRapidMenu);
            m_actShowRapidMenu->setChecked(checked);
        }
    });

    m_actShowFeed3D = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/cam/toolpath-feeds.svg"), m_isLightTheme), tr("Feed Cuts G1"));
    m_actShowFeed3D->setToolTip(tr("Toggle Feed Cutting Moves (G1 - Cyan/Blue Lines) Visibility in 3D View"));
    m_actShowFeed3D->setCheckable(true);
    m_actShowFeed3D->setChecked(m_viewport3D->isFeedMovesVisible());
    connect(m_actShowFeed3D, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) m_viewport3D->setShowFeedMoves(checked);
        if (m_actShowFeedMenu && m_actShowFeedMenu->isChecked() != checked) {
            QSignalBlocker blocker(m_actShowFeedMenu);
            m_actShowFeedMenu->setChecked(checked);
        }
    });

    m_contextToolBar->addSeparator();

    // 4. Material Setup & 3D Model Import
    auto* actMatSetup = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/MaterialSetup.svg"), m_isLightTheme), tr("Material Setup"));
    actMatSetup->setToolTip(tr("Configure Stock Material (Thickness, Z Zero, Model Offsets)"));
    connect(actMatSetup, &QAction::triggered, this, &MainWindow::onMaterialSetupRequested);

    auto* actPaste3DTool = m_contextToolBar->addAction(ThemeIcon::get(QStringLiteral(":/icons/icons/relief/ReliefPaste3D.svg"), m_isLightTheme), tr("Paste 3D Model"));
    actPaste3DTool->setToolTip(tr("Paste 3D Model / Relief (STL, IGES, OBJ, STEP, RLF) into Relief..."));
    connect(actPaste3DTool, &QAction::triggered, this, &MainWindow::onPaste3DModel);

    m_contextToolBar->addSeparator();

    // 5. 3D Relief Shading: Height Spectrum Analysis Toggle
    m_actHeightSpectrum = m_contextToolBar->addAction(
        ThemeIcon::get(QStringLiteral(":/icons/icons/view/View3DHeightSpectrum.svg"), m_isLightTheme),
        tr("Height Spectrum"));
    m_actHeightSpectrum->setToolTip(tr("Toggle Height Spectrum Analysis / Resin Wax (Altimetry Color Map)"));
    m_actHeightSpectrum->setCheckable(true);
    m_actHeightSpectrum->setChecked(m_viewport3D->materialPreset() == MaterialPreset::HeightSpectrum);
    connect(m_actHeightSpectrum, &QAction::toggled, [this](bool checked) {
        if (m_viewport3D) {
            m_viewport3D->setMaterialPreset(checked ? MaterialPreset::HeightSpectrum : MaterialPreset::ResinWax);
        }
    });

    appendThemeSwitchToToolBar();
}

void MainWindow::appendThemeSwitchToToolBar() {
    if (!m_contextToolBar) return;
    auto* spacer = new QWidget(m_contextToolBar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_contextToolBar->addWidget(spacer);

    m_toolBarThemeSwitch = new ThemePillSwitch(m_contextToolBar);
    m_toolBarThemeSwitch->setIsLight(m_isLightTheme);
    connect(m_toolBarThemeSwitch, &ThemePillSwitch::toggled, this, [this](bool isLight) {
        onThemeToggleRequested(isLight);
    });
    m_contextToolBar->addWidget(m_toolBarThemeSwitch);
}


void MainWindow::updateWorkspaceAvailability(bool modelOpen) {
    if (m_contextToolBar) {
        m_contextToolBar->setVisible(modelOpen);
    }
    for (QMenu* m : m_modelOnlyMenus) {
        if (m) {
            m->setEnabled(modelOpen);
            if (m->menuAction()) {
                m->menuAction()->setEnabled(modelOpen);
            }
        }
    }
    for (QAction* act : m_modelOnlyActions) {
        if (act) {
            act->setEnabled(modelOpen);
        }
    }
}

void MainWindow::applyShortcutsFromSettings() {
    const auto& app = core::AppSettings::instance();
    for (auto it = m_shortcutActions.constBegin(); it != m_shortcutActions.constEnd(); ++it) {
        if (QAction* act = it.value()) {
            act->setShortcut(app.resolvedShortcut(it.key()));
        }
    }
    updateSideBySideButtonState();
    updateSnapUI(m_viewport2D ? m_viewport2D->isSnapEnabled() : true);
    if (m_actAxes2D) {
        m_actAxes2D->setToolTip(tooltipWithShortcut(tr("Show/Hide Cartesian Origin and Axes"), QStringLiteral("view.origin2d")));
    }
    if (m_actSnap2D) {
        m_actSnap2D->setToolTip(tooltipWithShortcut(tr("Toggle Object Snap"), QStringLiteral("view.snap")));
    }
    if (m_actOrigin3D) {
        m_actOrigin3D->setToolTip(tooltipWithShortcut(tr("Toggle Workpiece Origin (0,0,0) Tripod Visibility"), QStringLiteral("view.origin3d")));
    }
}


} // namespace degmill::ui
