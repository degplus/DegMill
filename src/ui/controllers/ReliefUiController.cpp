// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ReliefUiController.hpp"
#include "ui/MainWindow.hpp"
#include "ui/ThemeIcon.hpp"
#include "ui/ToolpathDock.hpp"
#include "ui/ToolpathSettingsDock.hpp"
#include "ui/ToolDatabaseDialog.hpp"
#include "ui/ToolEditorDialog.hpp"
#include "ui/SimulationDialog.hpp"
#include "ui/SimulationSelectDialog.hpp"
#include "ui/SimulationControlWidget.hpp"
#include "ui/SaveToolpathsDialog.hpp"
#include "ui/ToolpathSummaryDialog.hpp"
#include "ui/PrintOptionsDialog.hpp"
#include "ui/VectorImportDialog.hpp"
#include "ui/VectorLibraryDialog.hpp"
#include "ui/ReliefLibraryDialog.hpp"
#include "ui/LegacyArtImportDialog.hpp"
#include "ui/BitmapImportDialog.hpp"
#include "ui/Paste3DModelDialog.hpp"
#include "ui/ModelSetupDialog.hpp"
#include "core/AppSettings.hpp"
#include "core/AssetLibrary.hpp"
#include "cam/SimulationBlock.hpp"
#include "cam/SimulationPlayer.hpp"
#include "cam/CamEngine.hpp"
#include "cam/Toolpath.hpp"
#include "db/ToolDatabase.hpp"
#include "geometry/VectorDoctor.hpp"
#include "geometry/ClipperEngine.hpp"
#include "geometry/BitmapTracer.hpp"
#include "geometry/HalftoneEngine.hpp"
#include "geometry/CadFileIO.hpp"
#include "io/LegacyArtReader.hpp"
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
#include "relief/SpinTurnEngine.hpp"
#include "relief/WeaveEngine.hpp"
#include "relief/TextureGenerator.hpp"
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QImage>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPointer>
#include <QProgressDialog>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QUrl>
#include <cmath>
#include <thread>

namespace degmill::ui {

void ReliefUiController::onSmoothReliefRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;
    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer || activeLayer->matrix().empty() || activeLayer->matrix().isZero()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Smooth Relief"),
                                 MainWindow::tr("The active relief layer is flat. Create or import a relief first."));
        return;
    }

    m_mw.cancelActiveReliefPreview();
    m_mw.m_reliefPreviewSession.begin(rStack);

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    m_mw.m_toolSettingsDock->setSmoothReliefContext(closedVecs.size(), true);
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::SmoothRelief);
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed && m_mw.viewCurrentIndex() == 0) {
        m_mw.setViewCurrentIndex(1);
    }
    m_mw.updateSmoothReliefPreview(m_mw.m_toolSettingsDock->smoothReliefConfig());
}

void ReliefUiController::onShapeEditorRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;

    m_mw.cancelActiveReliefPreview();
    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    m_mw.m_reliefPreviewSession.begin(rStack);

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed && m_mw.viewCurrentIndex() == 0) {
        m_mw.setViewCurrentIndex(1);
    }

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    m_mw.m_toolSettingsDock->setShapeEditorContext(closedVecs.size(), m_mw.m_document.stock());
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::ShapeEditor);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
    m_mw.updateShapeEditorPreview(m_mw.m_toolSettingsDock->shapeEditorConfig());
}

void ReliefUiController::onExtrudeReliefRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;

    m_mw.cancelActiveReliefPreview();
    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    m_mw.m_reliefPreviewSession.begin(rStack);

    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setDirectionalToolsOverlay(true);
        const auto curCfg = m_mw.m_toolSettingsDock->extrudeReliefConfig();
        if (curCfg.params.driveCurves.empty()) {
            const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
            if (!closedVecs.empty()) {
                m_mw.m_toolSettingsDock->setExtrudeDriveCurves(closedVecs);
            }
        }
    }

    m_mw.m_toolSettingsDock->showPanel(ActivePanel::ExtrudeRelief);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }

    m_mw.enterSideBySideForModelingTool();
    const auto cfg = m_mw.m_toolSettingsDock->extrudeReliefConfig();
    m_mw.updateExtrudeReliefPreview(cfg);
}

void ReliefUiController::onTwoRailSweepRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;

    m_mw.cancelActiveReliefPreview();
    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    m_mw.m_reliefPreviewSession.begin(rStack);

    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setDirectionalToolsOverlay(true);
        const auto curCfg = m_mw.m_toolSettingsDock->twoRailSweepConfig();
        const auto sel = m_mw.m_viewport2D->getSelectedPolylines();
        if (curCfg.params.leftRail.pointCount() < 2 &&
            curCfg.params.rightRail.pointCount() < 2 &&
            sel.size() == 2 && sel[0].pointCount() >= 2 && sel[1].pointCount() >= 2) {
            m_mw.m_toolSettingsDock->setTwoRail1(sel[0]);
            m_mw.m_toolSettingsDock->setTwoRail2(sel[1]);
        } else if (curCfg.params.leftRail.pointCount() < 2 &&
                   curCfg.params.rightRail.pointCount() < 2 &&
                   curCfg.params.crossSections.empty() &&
                   sel.size() == 3 &&
                   sel[0].pointCount() >= 2 && sel[1].pointCount() >= 2 && sel[2].pointCount() >= 2) {
            // Auto-assign 2 rails + 1 open cross-section if 3 vectors were selected together
            int openSecIdx = -1;
            int closedCount = 0;
            for (int i = 0; i < 3; ++i) {
                if (sel[i].isClosed()) ++closedCount;
                else openSecIdx = i;
            }
            if (closedCount == 2 && openSecIdx >= 0) {
                std::vector<int> railIdx;
                for (int i = 0; i < 3; ++i) {
                    if (i != openSecIdx) railIdx.push_back(i);
                }
                m_mw.m_toolSettingsDock->setTwoRail1(sel[railIdx[0]]);
                m_mw.m_toolSettingsDock->setTwoRail2(sel[railIdx[1]]);
                m_mw.m_toolSettingsDock->addTwoRailCrossSection(sel[openSecIdx]);
            } else if (!sel[2].isClosed()) {
                m_mw.m_toolSettingsDock->setTwoRail1(sel[0]);
                m_mw.m_toolSettingsDock->setTwoRail2(sel[1]);
                m_mw.m_toolSettingsDock->addTwoRailCrossSection(sel[2]);
            }
        }
    }

    m_mw.m_toolSettingsDock->showPanel(ActivePanel::TwoRailSweep);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }

    m_mw.enterSideBySideForModelingTool();
    const auto cfg = m_mw.m_toolSettingsDock->twoRailSweepConfig();
    m_mw.updateTwoRailSweepPreview(cfg);
}

void ReliefUiController::onSpinTurnRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;

    m_mw.cancelActiveReliefPreview();
    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    m_mw.m_reliefPreviewSession.begin(rStack);

    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setDirectionalToolsOverlay(true);
        const auto curCfg = m_mw.m_toolSettingsDock->spinTurnConfig();
        if (curCfg.params.profileCurve.pointCount() < 2) {
            const auto sel = m_mw.m_viewport2D->getSelectedPolylines();
            if (sel.size() == 1 && !sel[0].isClosed() && sel[0].pointCount() >= 2) {
                m_mw.m_toolSettingsDock->setSpinTurnProfile(sel[0]);
            }
        }
    }

    m_mw.m_toolSettingsDock->showPanel(ActivePanel::SpinTurn);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }

    m_mw.enterSideBySideForModelingTool();
    m_mw.updateSpinTurnPreview(m_mw.m_toolSettingsDock->spinTurnConfig());
}

void ReliefUiController::onWeaveReliefRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;

    m_mw.cancelActiveReliefPreview();
    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    m_mw.m_reliefPreviewSession.begin(rStack);

    if (m_mw.m_viewport2D) {
        const auto curCfg = m_mw.m_toolSettingsDock->weaveReliefConfig();
        if (curCfg.params.ribbons.empty()) {
            const auto sel = m_mw.m_viewport2D->getSelectedPolylines();
            if (!sel.empty()) {
                m_mw.m_toolSettingsDock->setWeaveRibbons(sel);
            }
        }
    }

    m_mw.m_toolSettingsDock->showPanel(ActivePanel::WeaveRelief);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }

    m_mw.enterSideBySideForModelingTool();
    m_mw.updateWeaveReliefPreview(m_mw.m_toolSettingsDock->weaveReliefConfig());
}

void ReliefUiController::onTextureReliefRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;

    m_mw.cancelActiveReliefPreview();
    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    m_mw.m_reliefPreviewSession.begin(rStack);

    m_mw.m_toolSettingsDock->setTextureContext(m_mw.selectedClosedVectorsForRelief());
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::TextureRelief);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }

    m_mw.enterSideBySideForModelingTool();
    m_mw.updateTextureReliefPreview(m_mw.m_toolSettingsDock->textureReliefConfig());
}

void ReliefUiController::onOffsetReliefRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;
    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer || activeLayer->matrix().empty() || activeLayer->matrix().isZero()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Offset Relief"),
                                 MainWindow::tr("The active relief layer is flat. Create or import a relief first."));
        return;
    }

    m_mw.cancelActiveReliefPreview();
    m_mw.m_reliefPreviewSession.begin(rStack);

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    m_mw.m_toolSettingsDock->setOffsetReliefContext(closedVecs.size(), true, m_mw.m_document.stock().thickness);
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::OffsetRelief);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
    m_mw.enterSideBySideForModelingTool();
    m_mw.updateOffsetReliefPreview(m_mw.m_toolSettingsDock->offsetReliefConfig());
}

void ReliefUiController::onEmbossReliefRequested() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;
    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer || activeLayer->matrix().empty() || activeLayer->matrix().isZero()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Emboss Relief"),
                                 MainWindow::tr("The active relief layer is flat. Create or import a relief first."));
        return;
    }

    m_mw.cancelActiveReliefPreview();
    m_mw.m_reliefPreviewSession.begin(rStack);

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    m_mw.m_toolSettingsDock->setEmbossReliefContext(closedVecs.size(), true, m_mw.m_document.stock().thickness);
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::EmbossRelief);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
    m_mw.enterSideBySideForModelingTool();
    m_mw.updateEmbossReliefPreview(m_mw.m_toolSettingsDock->embossReliefConfig());
}

void ReliefUiController::onZeroReliefRequested(relief::ZeroVectorScope initialScope) {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;
    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    const bool hasRelief = activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
    if (!hasRelief) {
        QMessageBox::information(&m_mw, MainWindow::tr("Zero by Vector(s)"),
                                 MainWindow::tr("The active relief layer is already flat (all Z = 0.0)."));
        return;
    }

    m_mw.cancelActiveReliefPreview();
    m_mw.m_reliefPreviewSession.begin(rStack);

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    m_mw.m_toolSettingsDock->setZeroReliefScope(initialScope);
    m_mw.m_toolSettingsDock->setZeroReliefContext(closedVecs.size(), hasRelief);
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::ZeroRelief);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
    m_mw.enterSideBySideForModelingTool();
    m_mw.updateZeroReliefPreview(m_mw.m_toolSettingsDock->zeroReliefConfig());
}

void ReliefUiController::onSculptRequested(relief::BrushType initialBrush) {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;

    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, rStack.activeSide());
        activeLayer = rStack.activeLayer();
    }
    if (!activeLayer || activeLayer->matrix().empty()) return;

    m_mw.cancelActiveReliefPreview();
    m_mw.m_sculptSessionBaseline = {};
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setSculptMeshMode(true);
        m_mw.m_viewport3D->setSculptToolActive(true);
    }

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    const QString layerName = QString::fromStdString(activeLayer->name());
    const int matPreset = m_mw.m_viewport3D ? static_cast<int>(m_mw.m_viewport3D->materialPreset()) : 3;
    m_mw.m_toolSettingsDock->setSculptBrushType(initialBrush);
    m_mw.m_toolSettingsDock->setSculptContext(closedVecs.size(), layerName, matPreset);
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::Sculpting);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }

    const auto cfg = m_mw.m_toolSettingsDock->sculptConfig();
    if (m_mw.m_viewport3D) {
        const double innerRatio = (cfg.brush.falloff == relief::FalloffType::Flat)
            ? 0.90
            : std::clamp(0.25 + 0.55 * cfg.brush.strength, 0.25, 0.85);
        m_mw.m_viewport3D->setSculptBrushVisual(cfg.brush.radius, innerRatio);
        m_mw.m_viewport3D->setSculptVisualMaxDim(cfg.visualMaxDim);
    }

    m_mw.enterSideBySideForModelingTool();
    m_mw.syncReliefToViewport();
    m_mw.rebindActiveSculptSession(false);
    m_mw.statusBar()->showMessage(MainWindow::tr("3D Sculpting active on '%1'.").arg(layerName), 3000);
}

void ReliefUiController::rebindActiveSculptSession(bool preserveBaseline) {
    if (!m_mw.m_isModelOpen || !m_mw.m_document.hasRelief()) {
        m_mw.m_sculptSession.reset();
        return;
    }
    auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    if (!activeLayer || activeLayer->matrix().empty()) {
        m_mw.m_sculptSession.reset();
        return;
    }
    const auto& mat = activeLayer->matrix();
    const bool canKeepBaseline = preserveBaseline &&
        !m_mw.m_sculptSessionBaseline.empty() &&
        m_mw.m_sculptSessionBaseline.width() == mat.width() &&
        m_mw.m_sculptSessionBaseline.height() == mat.height();

    m_mw.m_sculptSession = std::make_unique<relief::SculptSession>(activeLayer->matrix());
    if (canKeepBaseline) {
        m_mw.m_sculptSession->setBaseline(m_mw.m_sculptSessionBaseline);
    } else {
        m_mw.m_sculptSessionBaseline = m_mw.m_sculptSession->baseline();
    }
    m_mw.m_sculptLiveComposite = m_mw.m_document.compositeRelief();
    m_mw.refreshSculptClipMask();

    if (m_mw.m_toolSettingsDock && m_mw.m_toolSettingsDock->currentPanel() == ActivePanel::Sculpting) {
        const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
        const int matPreset = m_mw.m_viewport3D ? static_cast<int>(m_mw.m_viewport3D->materialPreset()) : 3;
        m_mw.m_toolSettingsDock->setSculptContext(
            closedVecs.size(), QString::fromStdString(activeLayer->name()), matPreset);
    }
}

void ReliefUiController::endSculptSession() {
    if (m_mw.m_sculptStrokeInProgress) {
        m_mw.finishSculptStroke();
    }
    m_mw.m_sculptSession.reset();
    m_mw.m_sculptSessionBaseline = {};
    m_mw.m_sculptStrokePreMatrix = {};
    m_mw.m_sculptLiveComposite = {};
    m_mw.m_sculptCachedMask = {};
    m_mw.m_sculptStrokeDirty = {};
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setSculptToolActive(false);
        m_mw.m_viewport3D->setSculptMeshMode(false);
    }
}

void ReliefUiController::refreshSculptClipMask() {
    m_mw.m_sculptCachedMask = {};
    if (!m_mw.m_toolSettingsDock || !m_mw.m_sculptSession) return;
    const auto cfg = m_mw.m_toolSettingsDock->sculptConfig();
    if (!cfg.clipToSelectedVectors) return;
    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    if (closedVecs.empty()) return;
    const auto& target = m_mw.m_sculptSession->target();
    m_mw.m_sculptCachedMask = relief::SculptSession::buildClipMask(
        target.width(), target.height(),
        target.physicalWidth(), target.physicalHeight(),
        m_mw.m_document.stock(), closedVecs);
}

void ReliefUiController::startSculptStroke(double worldX, double worldY) {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock || !m_mw.m_sculptSession) return;
    auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    if (!activeLayer || activeLayer->matrix().empty()) return;

    m_mw.m_sculptStrokePreMatrix = activeLayer->matrix();
    m_mw.m_sculptStrokeDirty = {};
    m_mw.m_sculptStrokeModified = false;
    m_mw.m_sculptStrokeInProgress = true;
    m_mw.m_sculptLastWorldPt = core::Point2D(worldX, worldY);
    m_mw.refreshSculptClipMask();

    m_mw.moveSculptStroke(worldX, worldY);
}

void ReliefUiController::moveSculptStroke(double worldX, double worldY) {
    if (!m_mw.m_sculptStrokeInProgress || !m_mw.m_sculptSession || !m_mw.m_toolSettingsDock) return;
    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer || activeLayer->matrix().empty()) return;

    const auto cfg = m_mw.m_toolSettingsDock->sculptConfig();
    const std::vector<core::Polyline> closedVecs =
        (cfg.clipToSelectedVectors && m_mw.m_sculptCachedMask.empty())
            ? m_mw.selectedClosedVectorsForRelief()
            : std::vector<core::Polyline>{};
    if (cfg.clipToSelectedVectors && m_mw.m_sculptCachedMask.empty() && closedVecs.empty()) {
        m_mw.m_sculptLastWorldPt = core::Point2D(worldX, worldY);
        return;
    }

    const core::Point2D currPt(worldX, worldY);
    relief::SculptDirtyRect stepDirty;
    const relief::RasterMask* maskPtr =
        (cfg.clipToSelectedVectors && !m_mw.m_sculptCachedMask.empty()) ? &m_mw.m_sculptCachedMask : nullptr;

    const bool changed = m_mw.m_sculptSession->applyStroke(
        m_mw.m_sculptLastWorldPt, currPt, m_mw.m_document.stock(), cfg.brush, closedVecs, &stepDirty, maskPtr);
    m_mw.m_sculptLastWorldPt = currPt;

    if (!changed || !stepDirty.valid()) return;

    m_mw.m_sculptStrokeModified = true;
    m_mw.m_sculptStrokeDirty.expandTo(stepDirty);

    if (m_mw.m_viewport3D) {
        const auto sideLayers = rStack.layersForSide(rStack.activeSide());
        int visibleCount = 0;
        for (const auto& l : sideLayers) {
            if (l && l->isVisible() && l->opacity() > 0.0f) ++visibleCount;
        }
        const bool directActiveLayer =
            (visibleCount == 1 && activeLayer->isVisible() && activeLayer->opacity() >= 0.999f &&
             !activeLayer->isInvertZ() && activeLayer->rasterMask() == nullptr);

        if (directActiveLayer) {
            m_mw.m_viewport3D->updateHeightfieldRegion(activeLayer->matrix(), stepDirty);
        } else {
            const int w = activeLayer->matrix().width();
            const int h = activeLayer->matrix().height();
            if (m_mw.m_sculptLiveComposite.width() != w || m_mw.m_sculptLiveComposite.height() != h) {
                m_mw.m_sculptLiveComposite = rStack.composite();
            }
            const auto padded = stepDirty.padded(1, w, h);
            for (int y = padded.yMin; y <= padded.yMax; ++y) {
                const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(padded.xMin);
                std::fill_n(m_mw.m_sculptLiveComposite.data() + rowOffset, padded.xMax - padded.xMin + 1, 0.0f);
            }
            relief::ReliefCompositor::compositeRegion(
                sideLayers, m_mw.m_sculptLiveComposite,
                padded.xMin, padded.yMin,
                padded.xMax - padded.xMin + 1, padded.yMax - padded.yMin + 1);
            m_mw.m_viewport3D->updateHeightfieldRegion(m_mw.m_sculptLiveComposite, padded);
        }
    }
}

void ReliefUiController::finishSculptStroke() {
    if (!m_mw.m_sculptStrokeInProgress) return;
    m_mw.m_sculptStrokeInProgress = false;

    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    if (m_mw.m_sculptStrokeModified && activeLayer && !m_mw.m_sculptStrokePreMatrix.empty()) {
        std::swap(activeLayer->matrix(), m_mw.m_sculptStrokePreMatrix);
        m_mw.pushReliefUndo(MainWindow::tr("Sculpt Stroke"));
        std::swap(activeLayer->matrix(), m_mw.m_sculptStrokePreMatrix);

        rStack.invalidateComposite();
        m_mw.m_document.markDirty();
        m_mw.updateTitle();

        const bool show2D = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 0);
        if (show2D && m_mw.m_viewport2D) {
            if (activeLayer->isVisible() && !activeLayer->matrix().isZero()) {
                m_mw.m_viewport2D->setReliefDepthMap(activeLayer->matrix());
            } else {
                m_mw.m_viewport2D->clearReliefDepthMap();
            }
        } else {
            m_mw.m_pending2DCommittedReliefSync = true;
        }
        if (m_mw.m_reliefLayersDock) {
            m_mw.m_reliefLayersDock->refresh();
        }
    }
    m_mw.m_sculptStrokePreMatrix = {};
    m_mw.m_sculptStrokeDirty = {};
    m_mw.m_sculptStrokeModified = false;
}

std::vector<core::Polyline> ReliefUiController::selectedClosedVectorsForRelief() const {
    std::vector<core::Polyline> out;
    if (!m_mw.m_viewport2D) return out;
    const auto refs = m_mw.m_viewport2D->selectedVectorRefs();
    const auto& layers = m_mw.m_viewport2D->layers();
    for (const auto& ref : refs) {
        if (ref.layerIndex < layers.size() && ref.polylineIndex < layers[ref.layerIndex].polylines.size()) {
            const auto& poly = layers[ref.layerIndex].polylines[ref.polylineIndex];
            if (poly.isClosed() && poly.pointCount() >= 3) {
                out.push_back(poly);
            }
        }
    }
    return out;
}

void ReliefUiController::refreshReliefFromImageContext(const ReliefFromImageConfig& cfg) {
    if (!m_mw.m_toolSettingsDock) return;
    const int srcMode = std::clamp(cfg.sourceMode, 0, 1);
    if (!m_mw.m_reliefImageCache.valid || m_mw.m_reliefImageCache.sourceMode != srcMode) {
        m_mw.m_reliefImageCache = MainWindow::ReliefImageSourceCache{};
        m_mw.m_reliefImageCache.sourceMode = srcMode;
        if (m_mw.buildBitmapSourceLayer(srcMode, false, m_mw.m_reliefImageCache.layer, m_mw.m_reliefImageCache.summary)) {
            m_mw.m_reliefImageCache.valid = true;
        }
    }
    if (!m_mw.m_reliefImageCache.valid || m_mw.m_reliefImageCache.layer.isEmpty()) {
        m_mw.m_toolSettingsDock->setReliefFromImageContext(
            MainWindow::tr("No visible bitmap layer pixels"), false);
        return;
    }
    m_mw.m_toolSettingsDock->setReliefFromImageContext(m_mw.m_reliefImageCache.summary, true);
}

void ReliefUiController::applyReliefPreviewToViewports(
    const relief::HeightfieldMatrix& candidateActiveMatrix,
    std::optional<relief::HeightfieldMatrix> precomputedComposite,
    std::optional<MeshGeometryBuffers> prebuiltBuffers
) {
    if (!m_mw.m_reliefPreviewSession.isActive()) {
        m_mw.m_reliefPreviewSession.begin(m_mw.m_document.reliefStack());
    }
    const relief::HeightfieldMatrix previewComposite = precomputedComposite.has_value()
        ? std::move(*precomputedComposite)
        : m_mw.m_reliefPreviewSession.buildCompositePreview(
              m_mw.m_document.reliefStack(), candidateActiveMatrix, 10.0f, false);

    m_mw.m_latestPreviewCandidate = candidateActiveMatrix;
    m_mw.m_latestPreviewComposite = previewComposite;

    const bool isSideBySide = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide);
    const int tabIdx = m_mw.viewCurrentIndex();
    const bool show3D = isSideBySide || (tabIdx == 1);
    const bool show2D = isSideBySide || (tabIdx == 0);

    if (show3D && m_mw.m_viewport3D) {
        if (prebuiltBuffers.has_value()) {
            m_mw.m_viewport3D->setHeightfieldWithBuffers(m_mw.m_latestPreviewComposite, std::move(*prebuiltBuffers));
        } else {
            m_mw.m_viewport3D->setHeightfieldPreview(
                m_mw.m_latestPreviewComposite, m_mw.m_document.reliefStack().cachedComposite());
        }
        m_mw.m_latestPreviewBuffers = {};
        m_mw.m_previewPending3DSync = false;
    } else {
        m_mw.m_latestPreviewBuffers = prebuiltBuffers.value_or(MeshGeometryBuffers{});
        m_mw.m_previewPending3DSync = true;
    }

    if (show2D && m_mw.m_viewport2D) {
        if (!m_mw.m_latestPreviewCandidate.empty() && !m_mw.m_latestPreviewCandidate.isZero()) {
            m_mw.m_viewport2D->setReliefDepthMap(m_mw.m_latestPreviewCandidate);
        } else {
            m_mw.m_viewport2D->clearReliefDepthMap();
        }
        m_mw.m_previewPending2DSync = false;
    } else {
        m_mw.m_previewPending2DSync = true;
    }
}

void ReliefUiController::syncPendingReliefPreviewToVisibleViewports() {
    if (!m_mw.m_reliefPreviewSession.isActive()) return;
    const bool isSideBySide = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide);
    const int tabIdx = m_mw.viewCurrentIndex();
    const bool show3D = isSideBySide || (tabIdx == 1);
    const bool show2D = isSideBySide || (tabIdx == 0);

    if (show3D && m_mw.m_previewPending3DSync && m_mw.m_viewport3D && !m_mw.m_latestPreviewComposite.empty()) {
        if (m_mw.m_latestPreviewBuffers.valid()) {
            m_mw.m_viewport3D->setHeightfieldWithBuffers(m_mw.m_latestPreviewComposite, std::move(m_mw.m_latestPreviewBuffers));
        } else {
            m_mw.m_viewport3D->setHeightfieldPreview(
                m_mw.m_latestPreviewComposite, m_mw.m_document.reliefStack().cachedComposite());
        }
        m_mw.m_latestPreviewBuffers = {};
        m_mw.m_previewPending3DSync = false;
    }

    if (show2D && m_mw.m_previewPending2DSync && m_mw.m_viewport2D) {
        if (!m_mw.m_latestPreviewCandidate.empty() && !m_mw.m_latestPreviewCandidate.isZero()) {
            m_mw.m_viewport2D->setReliefDepthMap(m_mw.m_latestPreviewCandidate);
        } else {
            m_mw.m_viewport2D->clearReliefDepthMap();
        }
        m_mw.m_previewPending2DSync = false;
    }
}

void ReliefUiController::cancelActiveReliefPreview() {
    if (m_mw.m_reliefPreviewGenToken) {
        m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed);
    }
    m_mw.m_shapePreviewReadyGen = 0;
    m_mw.m_shapeDistanceCacheKey = 0;
    m_mw.m_shapeDistanceCache.reset();
    m_mw.m_extrudePreviewReadyGen = 0;
    m_mw.m_twoRailPreviewReadyGen = 0;
    m_mw.m_spinPreviewReadyGen = 0;
    m_mw.m_weavePreviewReadyGen = 0;
    m_mw.m_texturePreviewReadyGen = 0;
    m_mw.m_offsetReliefPreviewReadyGen = 0;
    m_mw.m_embossPreviewReadyGen = 0;
    m_mw.m_scaleReliefPreviewReadyGen = 0;
    m_mw.m_zeroPreviewReadyGen = 0;
    m_mw.m_previewPending2DSync = false;
    m_mw.m_previewPending3DSync = false;
    m_mw.m_latestPreviewCandidate = {};
    m_mw.m_latestPreviewComposite = {};
    m_mw.m_latestPreviewBuffers = {};
    if (!m_mw.m_reliefPreviewSession.isActive()) return;
    m_mw.m_reliefPreviewSession.cancel();
    m_mw.syncReliefToViewport();
    m_mw.statusBar()->showMessage(MainWindow::tr("Relief preview cancelled."), 2000);
}

void ReliefUiController::updateReliefFromImagePreview(const ReliefFromImageConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    const uint64_t genId = m_mw.m_reliefPreviewGenToken
        ? (m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed) + 1)
        : 1;
    if (!cfg.livePreview) {
        m_mw.m_previewPending2DSync = false;
        m_mw.m_previewPending3DSync = false;
        m_mw.syncReliefToViewport();
        return;
    }
    m_mw.refreshReliefFromImageContext(cfg);
    if (!m_mw.m_reliefImageCache.valid || m_mw.m_reliefImageCache.layer.isEmpty()) {
        return;
    }

    auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    const int fullW = activeLayer ? activeLayer->matrix().width() : m_mw.m_document.reliefStack().width();
    const int fullH = activeLayer ? activeLayer->matrix().height() : m_mw.m_document.reliefStack().height();
    constexpr int kAsyncMinDim = 384;

    auto makeCandidate = [&]() {
        return activeLayer
            ? activeLayer->matrix()
            : relief::HeightfieldMatrix(fullW, fullH, m_mw.m_document.stock().width, m_mw.m_document.stock().height, 0.0f);
    };

    const bool cacheHit = m_mw.m_reliefImageCache.fullGrid.matches(fullW, fullH, cfg.params);

    if (std::max(fullW, fullH) <= kAsyncMinDim) {
        relief::HeightfieldMatrix candidate = makeCandidate();
        if (!cacheHit) {
            relief::NormalizedSampleGrid newGrid;
            if (!relief::ImageReliefConverter::generateNormalizedSampleGrid(
                    m_mw.m_reliefImageCache.layer, m_mw.m_document.stock(), fullW, fullH, cfg.params, newGrid)) {
                return;
            }
            m_mw.m_reliefImageCache.fullGrid.store(fullW, fullH, cfg.params, std::move(newGrid));
        }
        if (relief::ImageReliefConverter::applyNormalizedSampleGrid(m_mw.m_reliefImageCache.fullGrid.grid, cfg.params, candidate)) {
            m_mw.applyReliefPreviewToViewports(candidate);
            m_mw.statusBar()->showMessage(MainWindow::tr("Relief from Image live preview updated."), 2000);
        }
        return;
    }

    // Run full-resolution sampling (if uncached), composite and 3D Sobel/VBO buffer generation off the UI thread.
    if (!m_mw.m_reliefPreviewSession.isActive()) {
        m_mw.m_reliefPreviewSession.begin(m_mw.m_document.reliefStack());
    }
    relief::HeightfieldMatrix baseCandidate = makeCandidate();
    std::optional<relief::NormalizedSampleGrid> cachedGridOpt;
    core::BitmapLayer layerCopy;
    if (cacheHit) {
        cachedGridOpt = m_mw.m_reliefImageCache.fullGrid.grid;
    } else {
        layerCopy = m_mw.m_reliefImageCache.layer;
        layerCopy.image.detach();
    }
    const core::StockMaterial stockCopy = m_mw.m_document.stock();
    const relief::ImageReliefParams paramsCopy = cfg.params;
    const relief::ReliefStack stackSnapshot = m_mw.m_document.reliefStack();
    const relief::ReliefPreviewSession sessionSnapshot = m_mw.m_reliefPreviewSession;
    const bool build3DBuffers = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 1);
    const relief::HeightfieldMatrix baselineCopy = build3DBuffers
        ? m_mw.m_document.reliefStack().cachedComposite()
        : relief::HeightfieldMatrix{};
    const float basePlaneZ = m_mw.m_viewport3D ? m_mw.m_viewport3D->modelPlaneZ() : 0.0f;
    auto genToken = m_mw.m_reliefPreviewGenToken;
    QPointer<MainWindow> safeSelf(&m_mw);

    std::thread([safeSelf, genToken, genId, baseCandidate = std::move(baseCandidate),
                 cachedGridOpt = std::move(cachedGridOpt),
                 layerCopy = std::move(layerCopy), stockCopy, paramsCopy,
                 stackSnapshot, sessionSnapshot, fullW, fullH,
                 build3DBuffers, baselineCopy = std::move(baselineCopy),
                 basePlaneZ]() mutable {
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        relief::NormalizedSampleGrid generatedGrid;
        const bool hadCache = cachedGridOpt.has_value();
        if (!hadCache) {
            if (!relief::ImageReliefConverter::generateNormalizedSampleGrid(
                    layerCopy, stockCopy, fullW, fullH, paramsCopy, generatedGrid)) {
                return;
            }
            if (genId != genToken->load(std::memory_order_relaxed)) return;
        }

        const relief::NormalizedSampleGrid& activeGrid = hadCache ? *cachedGridOpt : generatedGrid;
        if (!relief::ImageReliefConverter::applyNormalizedSampleGrid(activeGrid, paramsCopy, baseCandidate)) {
            return;
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        relief::HeightfieldMatrix composite = sessionSnapshot.buildCompositePreview(
            stackSnapshot, baseCandidate, 10.0f, false);
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        std::optional<MeshGeometryBuffers> meshBuffers;
        if (build3DBuffers) {
            meshBuffers = Viewport3D::buildMeshBuffers(
                composite, stockCopy, false, basePlaneZ, &baselineCopy);
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        QMetaObject::invokeMethod(safeSelf, [safeSelf, genId, paramsCopy, fullW, fullH, hadCache,
                                             generatedGrid = std::move(generatedGrid),
                                             candidate = std::move(baseCandidate),
                                             composite = std::move(composite),
                                             meshBuffers = std::move(meshBuffers)]() mutable {
            if (!safeSelf || !safeSelf->m_reliefPreviewSession.isActive()) return;
            if (genId != safeSelf->m_reliefPreviewGenToken->load(std::memory_order_relaxed)) return;
            if (!hadCache && generatedGrid.valid()) {
                safeSelf->m_reliefImageCache.fullGrid.store(fullW, fullH, paramsCopy, std::move(generatedGrid));
            }
            safeSelf->applyReliefPreviewToViewports(candidate, std::move(composite), std::move(meshBuffers));
            safeSelf->statusBar()->showMessage(MainWindow::tr("Relief from Image live preview updated."), 2000);
        }, Qt::QueuedConnection);
    }).detach();
}

void ReliefUiController::applyReliefFromImage(const ReliefFromImageConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    if (m_mw.m_reliefPreviewGenToken) {
        m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed);
    }
    m_mw.m_previewPending2DSync = false;
    m_mw.m_previewPending3DSync = false;
    m_mw.refreshReliefFromImageContext(cfg);
    if (!m_mw.m_reliefImageCache.valid || m_mw.m_reliefImageCache.layer.isEmpty()) {
        return;
    }

    m_mw.m_reliefPreviewSession.cancel();
    m_mw.pushReliefUndo(MainWindow::tr("Relief from Image"));

    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer) activeLayer = rStack.layerAt(0);
    if (!activeLayer) return;

    relief::HeightfieldMatrix& targetMat = activeLayer->heightfield();
    if (targetMat.empty()) {
        targetMat.resize(rStack.width(), rStack.height(), 0.0f);
        targetMat.setPhysicalDimensions(m_mw.m_document.stock().width, m_mw.m_document.stock().height);
    }

    bool applied = false;
    if (m_mw.m_reliefImageCache.fullGrid.matches(targetMat.width(), targetMat.height(), cfg.params)) {
        applied = relief::ImageReliefConverter::applyNormalizedSampleGrid(
            m_mw.m_reliefImageCache.fullGrid.grid, cfg.params, targetMat);
    } else {
        applied = relief::ImageReliefConverter::applyToMatrix(
            m_mw.m_reliefImageCache.layer, m_mw.m_document.stock(), cfg.params, targetMat);
    }

    if (applied) {
        rStack.invalidateComposite();
        m_mw.m_document.markDirty();
        m_mw.syncReliefToViewport();
        if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
        m_mw.updateTitle();
        if (m_mw.m_toolSettingsDock && m_mw.m_toolSettingsDock->currentPanel() == ActivePanel::ReliefFromImage) {
            m_mw.m_toolSettingsDock->showPanel(ActivePanel::Empty);
        }
        m_mw.statusBar()->showMessage(MainWindow::tr("Relief created from bitmap image."), 4000);
    }
}

void ReliefUiController::updateSmoothReliefPreview(const SmoothReliefConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    const uint64_t genId = m_mw.m_reliefPreviewGenToken
        ? (m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed) + 1)
        : 1;
    if (!cfg.livePreview) {
        m_mw.m_previewPending2DSync = false;
        m_mw.m_previewPending3DSync = false;
        m_mw.syncReliefToViewport();
        return;
    }
    auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    if (!activeLayer || activeLayer->matrix().empty()) return;

    const auto closedVecs = cfg.params.clipToVectors
        ? m_mw.selectedClosedVectorsForRelief()
        : std::vector<core::Polyline>{};

    const int fullW = activeLayer->matrix().width();
    const int fullH = activeLayer->matrix().height();
    constexpr int kAsyncMinDim = 384;

    if (std::max(fullW, fullH) <= kAsyncMinDim) {
        const auto smoothed = relief::ReliefFilters::smooth(
            activeLayer->matrix(), cfg.params, closedVecs, m_mw.m_document.stock());
        m_mw.applyReliefPreviewToViewports(smoothed);
        m_mw.statusBar()->showMessage(MainWindow::tr("Smooth Relief live preview updated."), 2000);
        return;
    }

    if (!m_mw.m_reliefPreviewSession.isActive()) {
        m_mw.m_reliefPreviewSession.begin(m_mw.m_document.reliefStack());
    }
    relief::HeightfieldMatrix sourceCopy = activeLayer->matrix();
    const core::StockMaterial stockCopy = m_mw.m_document.stock();
    const relief::SmoothReliefParams paramsCopy = cfg.params;
    const relief::ReliefStack stackSnapshot = m_mw.m_document.reliefStack();
    const relief::ReliefPreviewSession sessionSnapshot = m_mw.m_reliefPreviewSession;
    const bool build3DBuffers = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 1);
    const relief::HeightfieldMatrix baselineCopy = build3DBuffers
        ? m_mw.m_document.reliefStack().cachedComposite()
        : relief::HeightfieldMatrix{};
    const float basePlaneZ = m_mw.m_viewport3D ? m_mw.m_viewport3D->modelPlaneZ() : 0.0f;
    auto genToken = m_mw.m_reliefPreviewGenToken;
    QPointer<MainWindow> safeSelf(&m_mw);

    std::thread([safeSelf, genToken, genId, sourceCopy = std::move(sourceCopy),
                 paramsCopy, closedVecs, stockCopy, stackSnapshot, sessionSnapshot,
                 build3DBuffers, baselineCopy = std::move(baselineCopy),
                 basePlaneZ]() mutable {
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        relief::HeightfieldMatrix smoothed = relief::ReliefFilters::smooth(
            sourceCopy, paramsCopy, closedVecs, stockCopy);
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        relief::HeightfieldMatrix composite = sessionSnapshot.buildCompositePreview(
            stackSnapshot, smoothed, 10.0f, false);
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        std::optional<MeshGeometryBuffers> meshBuffers;
        if (build3DBuffers) {
            meshBuffers = Viewport3D::buildMeshBuffers(
                composite, stockCopy, false, basePlaneZ, &baselineCopy);
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        QMetaObject::invokeMethod(safeSelf, [safeSelf, genId,
                                             smoothed = std::move(smoothed),
                                             composite = std::move(composite),
                                             meshBuffers = std::move(meshBuffers)]() mutable {
            if (!safeSelf || !safeSelf->m_reliefPreviewSession.isActive()) return;
            if (genId != safeSelf->m_reliefPreviewGenToken->load(std::memory_order_relaxed)) return;
            safeSelf->applyReliefPreviewToViewports(smoothed, std::move(composite), std::move(meshBuffers));
            safeSelf->statusBar()->showMessage(MainWindow::tr("Smooth Relief live preview updated."), 2000);
        }, Qt::QueuedConnection);
    }).detach();
}

void ReliefUiController::applySmoothRelief(const SmoothReliefConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    if (m_mw.m_reliefPreviewGenToken) {
        m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed);
    }
    m_mw.m_previewPending2DSync = false;
    m_mw.m_previewPending3DSync = false;
    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer || activeLayer->matrix().empty()) return;

    m_mw.m_reliefPreviewSession.cancel();
    m_mw.pushReliefUndo(MainWindow::tr("Smooth Relief"));

    const auto closedVecs = cfg.params.clipToVectors
        ? m_mw.selectedClosedVectorsForRelief()
        : std::vector<core::Polyline>{};
    auto smoothed = relief::ReliefFilters::smooth(
        activeLayer->matrix(), cfg.params, closedVecs, m_mw.m_document.stock());

    activeLayer->setMatrix(std::move(smoothed));
    rStack.invalidateComposite();
    m_mw.m_document.markDirty();
    m_mw.syncReliefToViewport();
    if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
    m_mw.updateTitle();
    if (m_mw.m_toolSettingsDock && m_mw.m_toolSettingsDock->currentPanel() == ActivePanel::SmoothRelief) {
        m_mw.m_toolSettingsDock->showPanel(ActivePanel::Empty);
    }
    m_mw.statusBar()->showMessage(MainWindow::tr("Smooth Relief applied to active layer."), 4000);
}

namespace {

uint64_t fnv1aHashBytes(uint64_t h, const void* data, size_t size) noexcept {
    const auto* bytes = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < size; ++i) {
        h ^= static_cast<uint64_t>(bytes[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

template <typename T>
uint64_t fnv1aHashVal(uint64_t h, const T& v) noexcept {
    return fnv1aHashBytes(h, &v, sizeof(T));
}

uint64_t computeShapeDistanceCacheKey(
    const std::vector<core::Polyline>& closedVecs,
    const core::StockMaterial& stock,
    int fullW,
    int fullH
) noexcept {
    uint64_t h = 14695981039346656037ULL;
    h = fnv1aHashVal(h, fullW);
    h = fnv1aHashVal(h, fullH);
    h = fnv1aHashVal(h, stock.width);
    h = fnv1aHashVal(h, stock.height);
    const int originInt = static_cast<int>(stock.origin);
    h = fnv1aHashVal(h, originInt);
    const size_t polyCount = closedVecs.size();
    h = fnv1aHashVal(h, polyCount);
    for (const auto& poly : closedVecs) {
        const uint8_t closedFlag = poly.isClosed() ? 1 : 0;
        h = fnv1aHashVal(h, closedFlag);
        const size_t nodeCount = poly.pointCount();
        h = fnv1aHashVal(h, nodeCount);
        for (const auto& nd : poly.nodes()) {
            h = fnv1aHashVal(h, nd.point.x);
            h = fnv1aHashVal(h, nd.point.y);
            const uint8_t hasIn = nd.hasHandleIn ? 1 : 0;
            const uint8_t hasOut = nd.hasHandleOut ? 1 : 0;
            const int spanType = static_cast<int>(nd.outgoingSpan);
            h = fnv1aHashVal(h, hasIn);
            h = fnv1aHashVal(h, hasOut);
            h = fnv1aHashVal(h, spanType);
            h = fnv1aHashVal(h, nd.bulge);
            if (nd.hasHandleIn) {
                h = fnv1aHashVal(h, nd.handleIn.x);
                h = fnv1aHashVal(h, nd.handleIn.y);
            }
            if (nd.hasHandleOut) {
                h = fnv1aHashVal(h, nd.handleOut.x);
                h = fnv1aHashVal(h, nd.handleOut.y);
            }
        }
    }
    return (h == 0) ? 1 : h;
}

} // namespace

void ReliefUiController::updateShapeEditorPreview(const ShapeEditorConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    const uint64_t genId = m_mw.m_reliefPreviewGenToken
        ? (m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed) + 1)
        : 1;
    if (!cfg.livePreview) {
        m_mw.m_previewPending2DSync = false;
        m_mw.m_previewPending3DSync = false;
        m_mw.syncReliefToViewport();
        return;
    }

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    if (closedVecs.empty()) {
        m_mw.m_previewPending2DSync = false;
        m_mw.m_previewPending3DSync = false;
        m_mw.syncReliefToViewport();
        return;
    }

    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    const int fullW = (activeLayer && !activeLayer->matrix().empty())
        ? activeLayer->matrix().width()
        : std::max(1, rStack.width());
    const int fullH = (activeLayer && !activeLayer->matrix().empty())
        ? activeLayer->matrix().height()
        : std::max(1, rStack.height());
    constexpr int kAsyncMinDim = 384;

    const core::StockMaterial stockCopy = m_mw.m_document.stock();
    const uint64_t distKey = computeShapeDistanceCacheKey(closedVecs, stockCopy, fullW, fullH);
    std::shared_ptr<const relief::ShapeDistanceField> cachedDist;
    if (m_mw.m_shapeDistanceCache &&
        m_mw.m_shapeDistanceCacheKey == distKey &&
        m_mw.m_shapeDistanceCache->valid) {
        cachedDist = m_mw.m_shapeDistanceCache;
    }

    auto makeCandidate = [&]() {
        if (activeLayer && !activeLayer->matrix().empty()) {
            return activeLayer->matrix();
        }
        return relief::HeightfieldMatrix(
            fullW, fullH, stockCopy.width, stockCopy.height, 0.0f);
    };

    if (std::max(fullW, fullH) <= kAsyncMinDim) {
        relief::HeightfieldMatrix candidate = makeCandidate();
        if (!cachedDist) {
            auto computed = std::make_shared<relief::ShapeDistanceField>(
                relief::ShapeEditor::precomputeDistanceField(closedVecs, stockCopy, fullW, fullH));
            if (computed->valid) {
                m_mw.m_shapeDistanceCache = computed;
                m_mw.m_shapeDistanceCacheKey = distKey;
                cachedDist = std::move(computed);
            }
        }
        if (cachedDist && relief::ShapeEditor::applyDistanceFieldToMatrix(
                candidate, *cachedDist, cfg.params, cfg.blendMode)) {
            m_mw.applyReliefPreviewToViewports(candidate);
            m_mw.m_shapePreviewReadyGen = genId;
            m_mw.m_completedShapePreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Shape Editor live preview updated."), 2000);
        }
        return;
    }

    if (!m_mw.m_reliefPreviewSession.isActive()) {
        m_mw.m_reliefPreviewSession.begin(rStack);
    }
    relief::HeightfieldMatrix baseCandidate = makeCandidate();
    const relief::ShapeParameters paramsCopy = cfg.params;
    const relief::BlendMode blendCopy = cfg.blendMode;
    const relief::ReliefStack stackSnapshot = rStack;
    const relief::ReliefPreviewSession sessionSnapshot = m_mw.m_reliefPreviewSession;
    const bool build3DBuffers = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 1);
    const relief::HeightfieldMatrix baselineCopy = build3DBuffers
        ? rStack.cachedComposite()
        : relief::HeightfieldMatrix{};
    const float basePlaneZ = m_mw.m_viewport3D ? m_mw.m_viewport3D->modelPlaneZ() : 0.0f;
    auto genToken = m_mw.m_reliefPreviewGenToken;
    QPointer<MainWindow> safeSelf(&m_mw);

    std::thread([safeSelf, genToken, genId, baseCandidate = std::move(baseCandidate),
                 closedVecs, stockCopy, paramsCopy, blendCopy, cfgCopy = cfg,
                 distKey, cachedDist = std::move(cachedDist),
                 stackSnapshot, sessionSnapshot,
                 build3DBuffers, baselineCopy = std::move(baselineCopy),
                 basePlaneZ]() mutable {
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        std::shared_ptr<const relief::ShapeDistanceField> newComputedDist;
        if (!cachedDist) {
            auto computed = std::make_shared<relief::ShapeDistanceField>(
                relief::ShapeEditor::precomputeDistanceField(
                    closedVecs, stockCopy, baseCandidate.width(), baseCandidate.height()));
            if (!computed->valid) {
                return;
            }
            newComputedDist = computed;
            cachedDist = std::move(computed);
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        if (!relief::ShapeEditor::applyDistanceFieldToMatrix(
                baseCandidate, *cachedDist, paramsCopy, blendCopy)) {
            return;
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        relief::HeightfieldMatrix composite = sessionSnapshot.buildCompositePreview(
            stackSnapshot, baseCandidate, 10.0f, false);
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        std::optional<MeshGeometryBuffers> meshBuffers;
        if (build3DBuffers) {
            meshBuffers = Viewport3D::buildMeshBuffers(
                composite, stockCopy, false, basePlaneZ, &baselineCopy);
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        QMetaObject::invokeMethod(safeSelf, [safeSelf, genId, cfgCopy, distKey,
                                             newComputedDist = std::move(newComputedDist),
                                             candidate = std::move(baseCandidate),
                                             composite = std::move(composite),
                                             meshBuffers = std::move(meshBuffers)]() mutable {
            if (!safeSelf || !safeSelf->m_reliefPreviewSession.isActive()) return;
            if (genId != safeSelf->m_reliefPreviewGenToken->load(std::memory_order_relaxed)) return;
            if (newComputedDist && newComputedDist->valid) {
                safeSelf->m_shapeDistanceCache = std::move(newComputedDist);
                safeSelf->m_shapeDistanceCacheKey = distKey;
            }
            safeSelf->applyReliefPreviewToViewports(candidate, std::move(composite), std::move(meshBuffers));
            safeSelf->m_shapePreviewReadyGen = genId;
            safeSelf->m_completedShapePreviewCfg = cfgCopy;
            safeSelf->statusBar()->showMessage(MainWindow::tr("Shape Editor live preview updated."), 2000);
        }, Qt::QueuedConnection);
    }).detach();
}

namespace {

bool shapeEditorConfigsEqual(const ShapeEditorConfig& a, const ShapeEditorConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return a.blendMode == b.blendMode &&
           a.params.profileType == b.params.profileType &&
           a.params.limitMode == b.params.limitMode &&
           a.params.autoConeCenter == b.params.autoConeCenter &&
           eq(a.params.angleDeg, b.params.angleDeg) &&
           eq(a.params.startHeight, b.params.startHeight) &&
           eq(a.params.limitHeight, b.params.limitHeight) &&
           eq(a.params.draftAngleDeg, b.params.draftAngleDeg) &&
           eq(a.params.coneMaxHeight, b.params.coneMaxHeight) &&
           eq(a.params.customRadius, b.params.customRadius) &&
           (a.params.autoConeCenter ||
            (eq(a.params.coneCenter.x, b.params.coneCenter.x) &&
             eq(a.params.coneCenter.y, b.params.coneCenter.y)));
}

} // namespace

void ReliefUiController::applyShapeEditor(const ShapeEditorConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    const uint64_t currentGen = m_mw.m_reliefPreviewGenToken
        ? m_mw.m_reliefPreviewGenToken->load(std::memory_order_relaxed)
        : 0;
    const bool canReusePreview =
        m_mw.m_reliefPreviewSession.isActive() &&
        m_mw.m_shapePreviewReadyGen != 0 &&
        m_mw.m_shapePreviewReadyGen == currentGen &&
        !m_mw.m_previewPending3DSync &&
        shapeEditorConfigsEqual(m_mw.m_completedShapePreviewCfg, cfg) &&
        !m_mw.m_latestPreviewCandidate.empty() &&
        m_mw.m_viewport3D && m_mw.m_viewport3D->hasHeightfield();

    if (m_mw.m_reliefPreviewGenToken) {
        m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed);
    }
    m_mw.m_shapePreviewReadyGen = 0;
    m_mw.m_shapeDistanceCacheKey = 0;
    m_mw.m_shapeDistanceCache.reset();
    m_mw.m_extrudePreviewReadyGen = 0;
    m_mw.m_twoRailPreviewReadyGen = 0;
    m_mw.m_spinPreviewReadyGen = 0;
    m_mw.m_weavePreviewReadyGen = 0;
    m_mw.m_texturePreviewReadyGen = 0;
    m_mw.m_offsetReliefPreviewReadyGen = 0;
    m_mw.m_embossPreviewReadyGen = 0;
    m_mw.m_scaleReliefPreviewReadyGen = 0;
    m_mw.m_zeroPreviewReadyGen = 0;
    m_mw.m_previewPending2DSync = false;
    m_mw.m_previewPending3DSync = false;

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    if (closedVecs.empty()) {
        m_mw.statusBar()->showMessage(MainWindow::tr("Select at least one closed vector to apply Shape Editor."), 3000);
        return;
    }

    m_mw.m_reliefPreviewSession.cancel();
    m_mw.pushReliefUndo(MainWindow::tr("Shape Editor"));

    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer) activeLayer = rStack.layerAt(0);
    if (!activeLayer) return;

    relief::HeightfieldMatrix& targetMat = activeLayer->heightfield();
    if (targetMat.empty()) {
        targetMat.resize(rStack.width(), rStack.height(), 0.0f);
        targetMat.setPhysicalDimensions(m_mw.m_document.stock().width, m_mw.m_document.stock().height);
    }

    bool applied = false;
    if (canReusePreview &&
        m_mw.m_latestPreviewCandidate.width() == targetMat.width() &&
        m_mw.m_latestPreviewCandidate.height() == targetMat.height()) {
        targetMat = m_mw.m_latestPreviewCandidate;
        applied = true;
    } else {
        const uint64_t distKey = computeShapeDistanceCacheKey(
            closedVecs, m_mw.m_document.stock(), targetMat.width(), targetMat.height());
        if (m_mw.m_shapeDistanceCache &&
            m_mw.m_shapeDistanceCacheKey == distKey &&
            m_mw.m_shapeDistanceCache->valid) {
            applied = relief::ShapeEditor::applyDistanceFieldToMatrix(
                targetMat, *m_mw.m_shapeDistanceCache, cfg.params, cfg.blendMode);
        } else {
            applied = relief::ShapeEditor::applyToMatrix(
                targetMat, closedVecs, m_mw.m_document.stock(), cfg.params, cfg.blendMode);
        }
    }

    if (applied) {
        rStack.invalidateComposite();
        m_mw.m_document.markDirty();
        if (canReusePreview && m_mw.m_viewport3D) {
            m_mw.m_viewport3D->commitPreviewHighlight();
            const bool show2D = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 0);
            if (show2D && m_mw.m_viewport2D) {
                if (activeLayer->isVisible() && !targetMat.empty() && !targetMat.isZero()) {
                    m_mw.m_viewport2D->setReliefDepthMap(targetMat);
                } else {
                    m_mw.m_viewport2D->clearReliefDepthMap();
                }
                m_mw.m_pending2DCommittedReliefSync = false;
            } else {
                m_mw.m_pending2DCommittedReliefSync = true;
            }
        } else {
            m_mw.syncReliefToViewport();
        }
        if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
        m_mw.updateTitle();
        m_mw.m_reliefPreviewSession.begin(rStack);
        m_mw.statusBar()->showMessage(MainWindow::tr("Shape applied to active relief layer."), 4000);
    }
}

void ReliefUiController::updateExtrudeReliefPreview(const ExtrudeReliefConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    const uint64_t genId = m_mw.m_reliefPreviewGenToken
        ? (m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed) + 1)
        : 1;
    if (!cfg.livePreview || !relief::ExtrudeEngine::isValidConfig(cfg.params)) {
        m_mw.m_extrudePreviewReadyGen = 0;
        m_mw.m_previewPending2DSync = false;
        m_mw.m_previewPending3DSync = false;
        m_mw.syncReliefToViewport();
        return;
    }

    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    const int fullW = (activeLayer && !activeLayer->matrix().empty())
        ? activeLayer->matrix().width()
        : std::max(1, rStack.width());
    const int fullH = (activeLayer && !activeLayer->matrix().empty())
        ? activeLayer->matrix().height()
        : std::max(1, rStack.height());
    constexpr int kAsyncMinDim = 384;

    auto makeCandidate = [&]() {
        if (activeLayer && !activeLayer->matrix().empty()) {
            return activeLayer->matrix();
        }
        return relief::HeightfieldMatrix(
            fullW, fullH, m_mw.m_document.stock().width, m_mw.m_document.stock().height, 0.0f);
    };

    if (std::max(fullW, fullH) <= kAsyncMinDim) {
        relief::HeightfieldMatrix candidate = makeCandidate();
        if (relief::ExtrudeEngine::applyToMatrix(candidate, cfg.params, m_mw.m_document.stock())) {
            m_mw.applyReliefPreviewToViewports(candidate);
            m_mw.m_extrudePreviewReadyGen = genId;
            m_mw.m_completedExtrudePreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Extrude Relief live preview updated."), 2000);
        }
        return;
    }

    if (!m_mw.m_reliefPreviewSession.isActive()) {
        m_mw.m_reliefPreviewSession.begin(rStack);
    }
    relief::HeightfieldMatrix baseCandidate = makeCandidate();
    const core::StockMaterial stockCopy = m_mw.m_document.stock();
    const relief::ExtrudeConfig paramsCopy = cfg.params;
    const relief::ReliefStack stackSnapshot = rStack;
    const relief::ReliefPreviewSession sessionSnapshot = m_mw.m_reliefPreviewSession;
    const bool build3DBuffers = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 1);
    const relief::HeightfieldMatrix baselineCopy = build3DBuffers
        ? rStack.cachedComposite()
        : relief::HeightfieldMatrix{};
    const float basePlaneZ = m_mw.m_viewport3D ? m_mw.m_viewport3D->modelPlaneZ() : 0.0f;
    auto genToken = m_mw.m_reliefPreviewGenToken;
    QPointer<MainWindow> safeSelf(&m_mw);

    std::thread([safeSelf, genToken, genId, baseCandidate = std::move(baseCandidate),
                 stockCopy, paramsCopy, cfgCopy = cfg, stackSnapshot, sessionSnapshot,
                 build3DBuffers, baselineCopy = std::move(baselineCopy),
                 basePlaneZ]() mutable {
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        if (!relief::ExtrudeEngine::applyToMatrix(baseCandidate, paramsCopy, stockCopy)) {
            return;
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        relief::HeightfieldMatrix composite = sessionSnapshot.buildCompositePreview(
            stackSnapshot, baseCandidate, 10.0f, false);
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        std::optional<MeshGeometryBuffers> meshBuffers;
        if (build3DBuffers) {
            meshBuffers = Viewport3D::buildMeshBuffers(
                composite, stockCopy, false, basePlaneZ, &baselineCopy);
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        QMetaObject::invokeMethod(safeSelf, [safeSelf, genId, cfgCopy,
                                             candidate = std::move(baseCandidate),
                                             composite = std::move(composite),
                                             meshBuffers = std::move(meshBuffers)]() mutable {
            if (!safeSelf || !safeSelf->m_reliefPreviewSession.isActive()) return;
            if (genId != safeSelf->m_reliefPreviewGenToken->load(std::memory_order_relaxed)) return;
            safeSelf->applyReliefPreviewToViewports(candidate, std::move(composite), std::move(meshBuffers));
            safeSelf->m_extrudePreviewReadyGen = genId;
            safeSelf->m_completedExtrudePreviewCfg = cfgCopy;
            safeSelf->statusBar()->showMessage(MainWindow::tr("Extrude Relief live preview updated."), 2000);
        }, Qt::QueuedConnection);
    }).detach();
}

namespace {

bool extrudeConfigsEqual(const ExtrudeReliefConfig& a, const ExtrudeReliefConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return a.params.sideAlignment == b.params.sideAlignment &&
           a.params.cornerMode == b.params.cornerMode &&
           a.params.reverseDrive == b.params.reverseDrive &&
           a.params.flipStartProfile == b.params.flipStartProfile &&
           a.params.flipEndProfile == b.params.flipEndProfile &&
           a.params.mirrorHalfProfile == b.params.mirrorHalfProfile &&
           a.params.blendMode == b.params.blendMode &&
           eq(a.params.heightScale, b.params.heightScale) &&
           eq(a.params.zOffset, b.params.zOffset) &&
           a.params.driveCurves.size() == b.params.driveCurves.size() &&
           a.params.startProfile.pointCount() == b.params.startProfile.pointCount() &&
           a.params.endProfile.has_value() == b.params.endProfile.has_value() &&
           a.params.zModulationCurve.has_value() == b.params.zModulationCurve.has_value();
}

} // namespace

void ReliefUiController::applyExtrudeRelief(const ExtrudeReliefConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    std::string reason;
    if (!relief::ExtrudeEngine::isValidConfig(cfg.params, &reason)) {
        m_mw.statusBar()->showMessage(QString::fromStdString(reason), 3500);
        return;
    }

    const uint64_t currentGen = m_mw.m_reliefPreviewGenToken
        ? m_mw.m_reliefPreviewGenToken->load(std::memory_order_relaxed)
        : 0;
    const bool canReusePreview =
        m_mw.m_reliefPreviewSession.isActive() &&
        m_mw.m_extrudePreviewReadyGen != 0 &&
        m_mw.m_extrudePreviewReadyGen == currentGen &&
        !m_mw.m_previewPending3DSync &&
        extrudeConfigsEqual(m_mw.m_completedExtrudePreviewCfg, cfg) &&
        !m_mw.m_latestPreviewCandidate.empty() &&
        m_mw.m_viewport3D && m_mw.m_viewport3D->hasHeightfield();

    if (m_mw.m_reliefPreviewGenToken) {
        m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed);
    }
    m_mw.m_extrudePreviewReadyGen = 0;
    m_mw.m_previewPending2DSync = false;
    m_mw.m_previewPending3DSync = false;

    m_mw.m_reliefPreviewSession.cancel();
    m_mw.pushReliefUndo(MainWindow::tr("Extrude Relief"));

    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer) activeLayer = rStack.layerAt(0);
    if (!activeLayer) return;

    relief::HeightfieldMatrix& targetMat = activeLayer->heightfield();
    if (targetMat.empty()) {
        targetMat.resize(rStack.width(), rStack.height(), 0.0f);
        targetMat.setPhysicalDimensions(m_mw.m_document.stock().width, m_mw.m_document.stock().height);
    }

    bool applied = false;
    if (canReusePreview &&
        m_mw.m_latestPreviewCandidate.width() == targetMat.width() &&
        m_mw.m_latestPreviewCandidate.height() == targetMat.height()) {
        targetMat = m_mw.m_latestPreviewCandidate;
        applied = true;
    } else {
        applied = relief::ExtrudeEngine::applyToMatrix(targetMat, cfg.params, m_mw.m_document.stock());
    }

    if (applied) {
        rStack.invalidateComposite();
        m_mw.m_document.markDirty();
        if (canReusePreview && m_mw.m_viewport3D) {
            m_mw.m_viewport3D->commitPreviewHighlight();
            const bool show2D = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 0);
            if (show2D && m_mw.m_viewport2D) {
                if (activeLayer->isVisible() && !targetMat.empty() && !targetMat.isZero()) {
                    m_mw.m_viewport2D->setReliefDepthMap(targetMat);
                } else {
                    m_mw.m_viewport2D->clearReliefDepthMap();
                }
                m_mw.m_pending2DCommittedReliefSync = false;
            } else {
                m_mw.m_pending2DCommittedReliefSync = true;
            }
        } else {
            m_mw.syncReliefToViewport();
        }
        if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
        m_mw.updateTitle();
        m_mw.m_reliefPreviewSession.begin(rStack);
        m_mw.statusBar()->showMessage(MainWindow::tr("Extrude Relief applied to active layer."), 4000);
    }
}

void ReliefUiController::updateTwoRailSweepPreview(const TwoRailSweepUiConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    const uint64_t genId = m_mw.m_reliefPreviewGenToken
        ? (m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed) + 1)
        : 1;
    if (!cfg.livePreview ||
        !relief::TwoRailSweep::isValidConfig(cfg.params) ||
        cfg.params.crossSections.empty()) {
        m_mw.m_twoRailPreviewReadyGen = 0;
        m_mw.m_previewPending2DSync = false;
        m_mw.m_previewPending3DSync = false;
        m_mw.syncReliefToViewport();
        return;
    }

    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    const int fullW = (activeLayer && !activeLayer->matrix().empty())
        ? activeLayer->matrix().width()
        : std::max(1, rStack.width());
    const int fullH = (activeLayer && !activeLayer->matrix().empty())
        ? activeLayer->matrix().height()
        : std::max(1, rStack.height());
    constexpr int kAsyncMinDim = 384;

    auto makeCandidate = [&]() {
        if (activeLayer && !activeLayer->matrix().empty()) {
            return activeLayer->matrix();
        }
        return relief::HeightfieldMatrix(
            fullW, fullH, m_mw.m_document.stock().width, m_mw.m_document.stock().height, 0.0f);
    };

    if (std::max(fullW, fullH) <= kAsyncMinDim) {
        relief::HeightfieldMatrix candidate = makeCandidate();
        if (relief::TwoRailSweep::applyToMatrix(candidate, cfg.params, m_mw.m_document.stock())) {
            m_mw.applyReliefPreviewToViewports(candidate);
            m_mw.m_twoRailPreviewReadyGen = genId;
            m_mw.m_completedTwoRailPreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Two-Rail Sweep live preview updated."), 2000);
        }
        return;
    }

    if (!m_mw.m_reliefPreviewSession.isActive()) {
        m_mw.m_reliefPreviewSession.begin(rStack);
    }
    relief::HeightfieldMatrix baseCandidate = makeCandidate();
    const core::StockMaterial stockCopy = m_mw.m_document.stock();
    const relief::TwoRailSweepConfig paramsCopy = cfg.params;
    const relief::ReliefStack stackSnapshot = rStack;
    const relief::ReliefPreviewSession sessionSnapshot = m_mw.m_reliefPreviewSession;
    const bool build3DBuffers = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 1);
    const relief::HeightfieldMatrix baselineCopy = build3DBuffers
        ? rStack.cachedComposite()
        : relief::HeightfieldMatrix{};
    const float basePlaneZ = m_mw.m_viewport3D ? m_mw.m_viewport3D->modelPlaneZ() : 0.0f;
    auto genToken = m_mw.m_reliefPreviewGenToken;
    QPointer<MainWindow> safeSelf(&m_mw);

    std::thread([safeSelf, genToken, genId, baseCandidate = std::move(baseCandidate),
                 stockCopy, paramsCopy, cfgCopy = cfg, stackSnapshot, sessionSnapshot,
                 build3DBuffers, baselineCopy = std::move(baselineCopy),
                 basePlaneZ]() mutable {
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        if (!relief::TwoRailSweep::applyToMatrix(baseCandidate, paramsCopy, stockCopy)) {
            return;
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        relief::HeightfieldMatrix composite = sessionSnapshot.buildCompositePreview(
            stackSnapshot, baseCandidate, 10.0f, false);
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        std::optional<MeshGeometryBuffers> meshBuffers;
        if (build3DBuffers) {
            meshBuffers = Viewport3D::buildMeshBuffers(
                composite, stockCopy, false, basePlaneZ, &baselineCopy);
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        QMetaObject::invokeMethod(safeSelf, [safeSelf, genId, cfgCopy,
                                             candidate = std::move(baseCandidate),
                                             composite = std::move(composite),
                                             meshBuffers = std::move(meshBuffers)]() mutable {
            if (!safeSelf || !safeSelf->m_reliefPreviewSession.isActive()) return;
            if (genId != safeSelf->m_reliefPreviewGenToken->load(std::memory_order_relaxed)) return;
            safeSelf->applyReliefPreviewToViewports(candidate, std::move(composite), std::move(meshBuffers));
            safeSelf->m_twoRailPreviewReadyGen = genId;
            safeSelf->m_completedTwoRailPreviewCfg = cfgCopy;
            safeSelf->statusBar()->showMessage(MainWindow::tr("Two-Rail Sweep live preview updated."), 2000);
        }, Qt::QueuedConnection);
    }).detach();
}

namespace {

bool twoRailConfigsEqual(const TwoRailSweepUiConfig& a, const TwoRailSweepUiConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    if (a.params.reverseRail1 != b.params.reverseRail1 ||
        a.params.reverseRail2 != b.params.reverseRail2 ||
        a.params.alignClosedSeam != b.params.alignClosedSeam ||
        a.params.sweepBetweenSpans != b.params.sweepBetweenSpans ||
        a.params.smoothSectionBlend != b.params.smoothSectionBlend ||
        a.params.scalingMode != b.params.scalingMode ||
        a.params.blendMode != b.params.blendMode ||
        !eq(a.params.closedSeamShift, b.params.closedSeamShift) ||
        !eq(a.params.heightScale, b.params.heightScale) ||
        a.params.leftRail.pointCount() != b.params.leftRail.pointCount() ||
        a.params.rightRail.pointCount() != b.params.rightRail.pointCount() ||
        a.params.crossSections.size() != b.params.crossSections.size()) {
        return false;
    }
    for (size_t i = 0; i < a.params.crossSections.size(); ++i) {
        if (a.params.crossSections[i].flipProfile != b.params.crossSections[i].flipProfile ||
            !eq(a.params.crossSections[i].railPosition, b.params.crossSections[i].railPosition)) {
            return false;
        }
    }
    return true;
}

} // namespace

void ReliefUiController::applyTwoRailSweep(const TwoRailSweepUiConfig& cfg) {
    if (!m_mw.m_isModelOpen) return;
    std::string reason;
    if (!relief::TwoRailSweep::isValidConfig(cfg.params, &reason) || cfg.params.crossSections.empty()) {
        m_mw.statusBar()->showMessage(
            reason.empty() ? MainWindow::tr("Add at least one open Cross-Section.") : QString::fromStdString(reason),
            3500);
        return;
    }

    const uint64_t currentGen = m_mw.m_reliefPreviewGenToken
        ? m_mw.m_reliefPreviewGenToken->load(std::memory_order_relaxed)
        : 0;
    const bool canReusePreview =
        m_mw.m_reliefPreviewSession.isActive() &&
        m_mw.m_twoRailPreviewReadyGen != 0 &&
        m_mw.m_twoRailPreviewReadyGen == currentGen &&
        !m_mw.m_previewPending3DSync &&
        twoRailConfigsEqual(m_mw.m_completedTwoRailPreviewCfg, cfg) &&
        !m_mw.m_latestPreviewCandidate.empty() &&
        m_mw.m_viewport3D && m_mw.m_viewport3D->hasHeightfield();

    if (m_mw.m_reliefPreviewGenToken) {
        m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed);
    }
    m_mw.m_twoRailPreviewReadyGen = 0;
    m_mw.m_previewPending2DSync = false;
    m_mw.m_previewPending3DSync = false;

    m_mw.m_reliefPreviewSession.cancel();
    m_mw.pushReliefUndo(MainWindow::tr("Two-Rail Sweep"));

    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer) activeLayer = rStack.layerAt(0);
    if (!activeLayer) return;

    relief::HeightfieldMatrix& targetMat = activeLayer->heightfield();
    if (targetMat.empty()) {
        targetMat.resize(rStack.width(), rStack.height(), 0.0f);
        targetMat.setPhysicalDimensions(m_mw.m_document.stock().width, m_mw.m_document.stock().height);
    }

    bool applied = false;
    if (canReusePreview &&
        m_mw.m_latestPreviewCandidate.width() == targetMat.width() &&
        m_mw.m_latestPreviewCandidate.height() == targetMat.height()) {
        targetMat = m_mw.m_latestPreviewCandidate;
        applied = true;
    } else {
        applied = relief::TwoRailSweep::applyToMatrix(targetMat, cfg.params, m_mw.m_document.stock());
    }

    if (applied) {
        rStack.invalidateComposite();
        m_mw.m_document.markDirty();
        if (canReusePreview && m_mw.m_viewport3D) {
            m_mw.m_viewport3D->commitPreviewHighlight();
            const bool show2D = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 0);
            if (show2D && m_mw.m_viewport2D) {
                if (activeLayer->isVisible() && !targetMat.empty() && !targetMat.isZero()) {
                    m_mw.m_viewport2D->setReliefDepthMap(targetMat);
                } else {
                    m_mw.m_viewport2D->clearReliefDepthMap();
                }
                m_mw.m_pending2DCommittedReliefSync = false;
            } else {
                m_mw.m_pending2DCommittedReliefSync = true;
            }
        } else {
            m_mw.syncReliefToViewport();
        }
        if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
        m_mw.updateTitle();
        m_mw.m_reliefPreviewSession.begin(rStack);
        m_mw.statusBar()->showMessage(MainWindow::tr("Two-Rail Sweep applied to active layer."), 4000);
    }
}

void ReliefUiController::runReliefToolPreview(
    bool livePreview,
    bool validConfig,
    uint64_t& readyGenOut,
    std::function<bool(relief::HeightfieldMatrix&, const core::StockMaterial&)> computeFn,
    std::function<void(uint64_t)> onReadyUi
) {
    if (!m_mw.m_isModelOpen) return;
    const uint64_t genId = m_mw.m_reliefPreviewGenToken
        ? (m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed) + 1)
        : 1;
    if (!livePreview || !validConfig) {
        readyGenOut = 0;
        m_mw.m_previewPending2DSync = false;
        m_mw.m_previewPending3DSync = false;
        m_mw.syncReliefToViewport();
        return;
    }

    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    const int fullW = (activeLayer && !activeLayer->matrix().empty())
        ? activeLayer->matrix().width()
        : std::max(1, rStack.width());
    const int fullH = (activeLayer && !activeLayer->matrix().empty())
        ? activeLayer->matrix().height()
        : std::max(1, rStack.height());
    constexpr int kAsyncMinDim = 384;

    auto makeCandidate = [&]() {
        if (activeLayer && !activeLayer->matrix().empty()) {
            return activeLayer->matrix();
        }
        return relief::HeightfieldMatrix(
            fullW, fullH, m_mw.m_document.stock().width, m_mw.m_document.stock().height, 0.0f);
    };

    if (std::max(fullW, fullH) <= kAsyncMinDim) {
        relief::HeightfieldMatrix candidate = makeCandidate();
        if (computeFn(candidate, m_mw.m_document.stock())) {
            m_mw.applyReliefPreviewToViewports(candidate);
            readyGenOut = genId;
            if (onReadyUi) onReadyUi(genId);
        }
        return;
    }

    if (!m_mw.m_reliefPreviewSession.isActive()) {
        m_mw.m_reliefPreviewSession.begin(rStack);
    }
    relief::HeightfieldMatrix baseCandidate = makeCandidate();
    const core::StockMaterial stockCopy = m_mw.m_document.stock();
    const relief::ReliefStack stackSnapshot = rStack;
    const relief::ReliefPreviewSession sessionSnapshot = m_mw.m_reliefPreviewSession;
    const bool build3DBuffers = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 1);
    const relief::HeightfieldMatrix baselineCopy = build3DBuffers
        ? rStack.cachedComposite()
        : relief::HeightfieldMatrix{};
    const float basePlaneZ = m_mw.m_viewport3D ? m_mw.m_viewport3D->modelPlaneZ() : 0.0f;
    auto genToken = m_mw.m_reliefPreviewGenToken;
    QPointer<MainWindow> safeSelf(&m_mw);

    std::thread([safeSelf, genToken, genId, baseCandidate = std::move(baseCandidate),
                 stockCopy, stackSnapshot, sessionSnapshot,
                 build3DBuffers, baselineCopy = std::move(baselineCopy),
                 basePlaneZ, computeFn = std::move(computeFn),
                 onReadyUi = std::move(onReadyUi)]() mutable {
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        if (!computeFn(baseCandidate, stockCopy)) {
            return;
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        relief::HeightfieldMatrix composite = sessionSnapshot.buildCompositePreview(
            stackSnapshot, baseCandidate, 10.0f, false);
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        std::optional<MeshGeometryBuffers> meshBuffers;
        if (build3DBuffers) {
            meshBuffers = Viewport3D::buildMeshBuffers(
                composite, stockCopy, false, basePlaneZ, &baselineCopy);
        }
        if (genId != genToken->load(std::memory_order_relaxed)) return;

        QMetaObject::invokeMethod(safeSelf, [safeSelf, genId,
                                             candidate = std::move(baseCandidate),
                                             composite = std::move(composite),
                                             meshBuffers = std::move(meshBuffers),
                                             onReadyUi = std::move(onReadyUi)]() mutable {
            if (!safeSelf || !safeSelf->m_reliefPreviewSession.isActive()) return;
            if (genId != safeSelf->m_reliefPreviewGenToken->load(std::memory_order_relaxed)) return;
            safeSelf->applyReliefPreviewToViewports(candidate, std::move(composite), std::move(meshBuffers));
            if (onReadyUi) onReadyUi(genId);
        }, Qt::QueuedConnection);
    }).detach();
}

bool ReliefUiController::commitReliefToolApply(
    const QString& undoTitle,
    uint64_t& readyGen,
    bool previewMatches,
    std::function<bool(relief::HeightfieldMatrix&, const core::StockMaterial&)> computeFn,
    const QString& statusMsg
) {
    if (!m_mw.m_isModelOpen) return false;
    const uint64_t currentGen = m_mw.m_reliefPreviewGenToken
        ? m_mw.m_reliefPreviewGenToken->load(std::memory_order_relaxed)
        : 0;
    const bool canReusePreview =
        m_mw.m_reliefPreviewSession.isActive() &&
        readyGen != 0 &&
        readyGen == currentGen &&
        !m_mw.m_previewPending3DSync &&
        previewMatches &&
        !m_mw.m_latestPreviewCandidate.empty() &&
        m_mw.m_viewport3D && m_mw.m_viewport3D->hasHeightfield();

    if (m_mw.m_reliefPreviewGenToken) {
        m_mw.m_reliefPreviewGenToken->fetch_add(1, std::memory_order_relaxed);
    }
    readyGen = 0;
    m_mw.m_previewPending2DSync = false;
    m_mw.m_previewPending3DSync = false;

    m_mw.m_reliefPreviewSession.cancel();
    m_mw.pushReliefUndo(undoTitle);

    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer) activeLayer = rStack.layerAt(0);
    if (!activeLayer) return false;

    relief::HeightfieldMatrix& targetMat = activeLayer->heightfield();
    if (targetMat.empty()) {
        targetMat.resize(rStack.width(), rStack.height(), 0.0f);
        targetMat.setPhysicalDimensions(m_mw.m_document.stock().width, m_mw.m_document.stock().height);
    }

    bool applied = false;
    if (canReusePreview &&
        m_mw.m_latestPreviewCandidate.width() == targetMat.width() &&
        m_mw.m_latestPreviewCandidate.height() == targetMat.height()) {
        targetMat = m_mw.m_latestPreviewCandidate;
        applied = true;
    } else {
        applied = computeFn(targetMat, m_mw.m_document.stock());
    }

    if (applied) {
        rStack.invalidateComposite();
        m_mw.m_document.markDirty();
        if (canReusePreview && m_mw.m_viewport3D) {
            m_mw.m_viewport3D->commitPreviewHighlight();
            const bool show2D = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 0);
            if (show2D && m_mw.m_viewport2D) {
                if (activeLayer->isVisible() && !targetMat.empty() && !targetMat.isZero()) {
                    m_mw.m_viewport2D->setReliefDepthMap(targetMat);
                } else {
                    m_mw.m_viewport2D->clearReliefDepthMap();
                }
                m_mw.m_pending2DCommittedReliefSync = false;
            } else {
                m_mw.m_pending2DCommittedReliefSync = true;
            }
        } else {
            m_mw.syncReliefToViewport();
        }
        if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
        m_mw.updateTitle();
        m_mw.m_reliefPreviewSession.begin(rStack);
        m_mw.statusBar()->showMessage(statusMsg, 4000);
    }
    return applied;
}

namespace {

bool spinTurnConfigsEqual(const SpinTurnUiConfig& a, const SpinTurnUiConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return a.params.mode == b.params.mode &&
           a.params.flipProfile == b.params.flipProfile &&
           a.params.reverseAxis == b.params.reverseAxis &&
           a.params.mirrorProfile == b.params.mirrorProfile &&
           a.params.blendMode == b.params.blendMode &&
           eq(a.params.startAngleDeg, b.params.startAngleDeg) &&
           eq(a.params.sweepAngleDeg, b.params.sweepAngleDeg) &&
           eq(a.params.zScale, b.params.zScale) &&
           eq(a.params.zOffset, b.params.zOffset) &&
           a.params.profileCurve.pointCount() == b.params.profileCurve.pointCount();
}

bool weaveConfigsEqual(const WeaveReliefUiConfig& a, const WeaveReliefUiConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return a.params.profileShape == b.params.profileShape &&
           a.params.cornerMode == b.params.cornerMode &&
           a.params.invertCrossings == b.params.invertCrossings &&
           a.params.blendMode == b.params.blendMode &&
           eq(a.params.ribbonWidth, b.params.ribbonWidth) &&
           eq(a.params.ribbonHeight, b.params.ribbonHeight) &&
           eq(a.params.underOverAltitudeGap, b.params.underOverAltitudeGap) &&
           eq(a.params.zOffset, b.params.zOffset) &&
           a.params.ribbons.size() == b.params.ribbons.size();
}

} // namespace

void ReliefUiController::updateSpinTurnPreview(const SpinTurnUiConfig& cfg) {
    const relief::SpinTurnConfig paramsCopy = cfg.params;
    const bool valid = relief::SpinTurnEngine::isValidConfig(paramsCopy);
    m_mw.runReliefToolPreview(
        cfg.livePreview,
        valid,
        m_mw.m_spinPreviewReadyGen,
        [paramsCopy](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            return relief::SpinTurnEngine::applyToMatrix(mat, paramsCopy, stock);
        },
        [this, cfg](uint64_t genId) {
            m_mw.m_spinPreviewReadyGen = genId;
            m_mw.m_completedSpinPreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Spin / Turn live preview updated."), 2000);
        });
}

void ReliefUiController::applySpinTurn(const SpinTurnUiConfig& cfg) {
    std::string reason;
    if (!relief::SpinTurnEngine::isValidConfig(cfg.params, &reason)) {
        m_mw.statusBar()->showMessage(QString::fromStdString(reason), 3500);
        return;
    }
    const relief::SpinTurnConfig paramsCopy = cfg.params;
    m_mw.commitReliefToolApply(
        MainWindow::tr("Spin / Turn"),
        m_mw.m_spinPreviewReadyGen,
        spinTurnConfigsEqual(m_mw.m_completedSpinPreviewCfg, cfg),
        [paramsCopy](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            return relief::SpinTurnEngine::applyToMatrix(mat, paramsCopy, stock);
        },
        MainWindow::tr("Spin / Turn applied to active layer."));
}

void ReliefUiController::updateWeaveReliefPreview(const WeaveReliefUiConfig& cfg) {
    const relief::WeaveParameters paramsCopy = cfg.params;
    const bool valid = relief::WeaveEngine::isValidConfig(paramsCopy);
    m_mw.runReliefToolPreview(
        cfg.livePreview,
        valid,
        m_mw.m_weavePreviewReadyGen,
        [paramsCopy](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            return relief::WeaveEngine::applyToMatrix(mat, paramsCopy, stock);
        },
        [this, cfg](uint64_t genId) {
            m_mw.m_weavePreviewReadyGen = genId;
            m_mw.m_completedWeavePreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Weave Relief live preview updated."), 2000);
        });
}

void ReliefUiController::applyWeaveRelief(const WeaveReliefUiConfig& cfg) {
    std::string reason;
    if (!relief::WeaveEngine::isValidConfig(cfg.params, &reason)) {
        m_mw.statusBar()->showMessage(QString::fromStdString(reason), 3500);
        return;
    }
    const relief::WeaveParameters paramsCopy = cfg.params;
    m_mw.commitReliefToolApply(
        MainWindow::tr("Weave Relief"),
        m_mw.m_weavePreviewReadyGen,
        weaveConfigsEqual(m_mw.m_completedWeavePreviewCfg, cfg),
        [paramsCopy](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            return relief::WeaveEngine::applyToMatrix(mat, paramsCopy, stock);
        },
        MainWindow::tr("Weave Relief applied to active layer."));
}

namespace {

bool textureConfigsEqual(const TextureReliefUiConfig& a, const TextureReliefUiConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return a.params.patternType == b.params.patternType &&
           a.params.concave == b.params.concave &&
           a.params.clipToVectors == b.params.clipToVectors &&
           a.params.blendMode == b.params.blendMode &&
           eq(a.params.pitchX, b.params.pitchX) &&
           eq(a.params.pitchY, b.params.pitchY) &&
           eq(a.params.amplitude, b.params.amplitude) &&
           eq(a.params.angleDeg, b.params.angleDeg) &&
           eq(a.params.zOffset, b.params.zOffset) &&
           a.params.maskVectors.size() == b.params.maskVectors.size();
}

bool offsetReliefConfigsEqual(const OffsetReliefUiConfig& a, const OffsetReliefUiConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return a.params.verticalShiftOnly == b.params.verticalShiftOnly &&
           a.params.clipToVectors == b.params.clipToVectors &&
           eq(a.params.offsetMm, b.params.offsetMm) &&
           eq(a.params.featherMm, b.params.featherMm);
}

bool embossConfigsEqual(const EmbossReliefUiConfig& a, const EmbossReliefUiConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return a.params.clipToVectors == b.params.clipToVectors &&
           eq(a.params.targetMaxHeightMm, b.params.targetMaxHeightMm) &&
           eq(a.params.detailPreservation, b.params.detailPreservation) &&
           eq(a.params.featherMm, b.params.featherMm);
}

bool scaleReliefConfigsEqual(const ScaleReliefUiConfig& a, const ScaleReliefUiConfig& b) noexcept {
    auto eq = [](double x, double y) { return std::abs(x - y) < 1e-6; };
    return a.params.mode == b.params.mode &&
           a.params.clipToVectors == b.params.clipToVectors &&
           eq(a.params.scaleFactor, b.params.scaleFactor) &&
           eq(a.params.targetHeightMm, b.params.targetHeightMm) &&
           eq(a.params.featherMm, b.params.featherMm);
}

bool zeroReliefConfigsEqual(const ZeroReliefUiConfig& a, const ZeroReliefUiConfig& b) noexcept {
    return a.scope == b.scope && std::abs(a.featherMm - b.featherMm) < 1e-6;
}

} // namespace

void ReliefUiController::updateTextureReliefPreview(const TextureReliefUiConfig& cfg) {
    const relief::TextureParameters paramsCopy = cfg.params;
    const bool valid = relief::TextureGenerator::isValidConfig(paramsCopy);
    m_mw.runReliefToolPreview(
        cfg.livePreview,
        valid,
        m_mw.m_texturePreviewReadyGen,
        [paramsCopy](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            return relief::TextureGenerator::applyToMatrix(mat, paramsCopy, stock);
        },
        [this, cfg](uint64_t genId) {
            m_mw.m_texturePreviewReadyGen = genId;
            m_mw.m_completedTexturePreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Texture Relief live preview updated."), 2000);
        });
}

void ReliefUiController::applyTextureRelief(const TextureReliefUiConfig& cfg) {
    std::string reason;
    if (!relief::TextureGenerator::isValidConfig(cfg.params, &reason)) {
        m_mw.statusBar()->showMessage(QString::fromStdString(reason), 3500);
        return;
    }
    const relief::TextureParameters paramsCopy = cfg.params;
    m_mw.commitReliefToolApply(
        MainWindow::tr("Texture Relief"),
        m_mw.m_texturePreviewReadyGen,
        textureConfigsEqual(m_mw.m_completedTexturePreviewCfg, cfg),
        [paramsCopy](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            return relief::TextureGenerator::applyToMatrix(mat, paramsCopy, stock);
        },
        MainWindow::tr("Texture Relief applied to active layer."));
}

void ReliefUiController::updateOffsetReliefPreview(const OffsetReliefUiConfig& cfg) {
    auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    const bool hasRelief = activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
    const relief::OffsetReliefParams paramsCopy = cfg.params;
    const auto closedVecs = (cfg.params.clipToVectors) ? m_mw.selectedClosedVectorsForRelief() : std::vector<core::Polyline>{};
    m_mw.runReliefToolPreview(
        cfg.livePreview,
        hasRelief,
        m_mw.m_offsetReliefPreviewReadyGen,
        [paramsCopy, closedVecs](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            mat = relief::ReliefFilters::offset(mat, paramsCopy, closedVecs, stock);
            return !mat.empty();
        },
        [this, cfg](uint64_t genId) {
            m_mw.m_offsetReliefPreviewReadyGen = genId;
            m_mw.m_completedOffsetReliefPreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Offset Relief live preview updated."), 2000);
        });
}

void ReliefUiController::applyOffsetRelief(const OffsetReliefUiConfig& cfg) {
    const relief::OffsetReliefParams paramsCopy = cfg.params;
    const auto closedVecs = (cfg.params.clipToVectors) ? m_mw.selectedClosedVectorsForRelief() : std::vector<core::Polyline>{};
    m_mw.commitReliefToolApply(
        MainWindow::tr("Offset Relief"),
        m_mw.m_offsetReliefPreviewReadyGen,
        offsetReliefConfigsEqual(m_mw.m_completedOffsetReliefPreviewCfg, cfg),
        [paramsCopy, closedVecs](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            mat = relief::ReliefFilters::offset(mat, paramsCopy, closedVecs, stock);
            return !mat.empty();
        },
        MainWindow::tr("Offset Relief applied to active layer."));
}

void ReliefUiController::updateEmbossReliefPreview(const EmbossReliefUiConfig& cfg) {
    auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    const bool hasRelief = activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
    const relief::EmbossReliefParams paramsCopy = cfg.params;
    const auto closedVecs = (cfg.params.clipToVectors) ? m_mw.selectedClosedVectorsForRelief() : std::vector<core::Polyline>{};
    m_mw.runReliefToolPreview(
        cfg.livePreview,
        hasRelief,
        m_mw.m_embossPreviewReadyGen,
        [paramsCopy, closedVecs](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            mat = relief::ReliefFilters::emboss(mat, paramsCopy, closedVecs, stock);
            return !mat.empty();
        },
        [this, cfg](uint64_t genId) {
            m_mw.m_embossPreviewReadyGen = genId;
            m_mw.m_completedEmbossPreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Emboss Relief live preview updated."), 2000);
        });
}

void ReliefUiController::applyEmbossRelief(const EmbossReliefUiConfig& cfg) {
    const relief::EmbossReliefParams paramsCopy = cfg.params;
    const auto closedVecs = (cfg.params.clipToVectors) ? m_mw.selectedClosedVectorsForRelief() : std::vector<core::Polyline>{};
    m_mw.commitReliefToolApply(
        MainWindow::tr("Emboss Relief"),
        m_mw.m_embossPreviewReadyGen,
        embossConfigsEqual(m_mw.m_completedEmbossPreviewCfg, cfg),
        [paramsCopy, closedVecs](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            mat = relief::ReliefFilters::emboss(mat, paramsCopy, closedVecs, stock);
            return !mat.empty();
        },
        MainWindow::tr("Emboss Relief applied to active layer."));
}

void ReliefUiController::updateScaleReliefPreview(const ScaleReliefUiConfig& cfg) {
    auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    const bool hasRelief = activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
    const relief::ScaleReliefParams paramsCopy = cfg.params;
    const auto closedVecs = (cfg.params.clipToVectors) ? m_mw.selectedClosedVectorsForRelief() : std::vector<core::Polyline>{};
    m_mw.runReliefToolPreview(
        cfg.livePreview,
        hasRelief,
        m_mw.m_scaleReliefPreviewReadyGen,
        [paramsCopy, closedVecs](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            mat = relief::ReliefFilters::scale(mat, paramsCopy, closedVecs, stock);
            return !mat.empty();
        },
        [this, cfg](uint64_t genId) {
            m_mw.m_scaleReliefPreviewReadyGen = genId;
            m_mw.m_completedScaleReliefPreviewCfg = cfg;
            m_mw.statusBar()->showMessage(MainWindow::tr("Scale Relief live preview updated."), 2000);
        });
}

void ReliefUiController::applyScaleRelief(const ScaleReliefUiConfig& cfg) {
    const relief::ScaleReliefParams paramsCopy = cfg.params;
    const auto closedVecs = (cfg.params.clipToVectors) ? m_mw.selectedClosedVectorsForRelief() : std::vector<core::Polyline>{};
    const bool applied = m_mw.commitReliefToolApply(
        MainWindow::tr("Scale Relief"),
        m_mw.m_scaleReliefPreviewReadyGen,
        scaleReliefConfigsEqual(m_mw.m_completedScaleReliefPreviewCfg, cfg),
        [paramsCopy, closedVecs](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            mat = relief::ReliefFilters::scale(mat, paramsCopy, closedVecs, stock);
            return !mat.empty();
        },
        MainWindow::tr("Scale Relief applied to active layer."));
    if (applied && m_mw.m_toolSettingsDock && m_mw.m_toolSettingsDock->currentPanel() == ActivePanel::ScaleRelief) {
        auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
        const bool hasRel = activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
        const double minZ = hasRel ? static_cast<double>(activeLayer->matrix().minZ()) : 0.0;
        const double maxZ = hasRel ? static_cast<double>(activeLayer->matrix().maxZ()) : 0.0;
        m_mw.m_reliefPreviewSession.begin(m_mw.m_document.reliefStack());
        m_mw.m_toolSettingsDock->setScaleReliefContext(
            m_mw.selectedClosedVectorsForRelief().size(),
            hasRel,
            minZ,
            maxZ,
            m_mw.m_document.stock().thickness);
        m_mw.m_toolSettingsDock->resetScaleReliefConfig();
    }
}

void ReliefUiController::updateZeroReliefPreview(const ZeroReliefUiConfig& cfg) {
    auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    const bool hasRelief = activeLayer && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero();
    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    const bool valid = hasRelief && !closedVecs.empty();
    const relief::ZeroVectorScope scope = cfg.scope;
    const double featherMm = cfg.featherMm;
    m_mw.runReliefToolPreview(
        cfg.livePreview,
        valid,
        m_mw.m_zeroPreviewReadyGen,
        [scope, closedVecs, featherMm](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            return relief::ReliefFilters::zeroByVectors(mat, scope, closedVecs, stock, featherMm);
        },
        [this, cfg](uint64_t genId) {
            m_mw.m_zeroPreviewReadyGen = genId;
            m_mw.m_completedZeroPreviewCfg = cfg;
            const QString scopeText = (cfg.scope == relief::ZeroVectorScope::Inside)
                ? MainWindow::tr("Zero Inside")
                : MainWindow::tr("Zero Outside");
            m_mw.statusBar()->showMessage(scopeText + MainWindow::tr(" live preview updated."), 2000);
        });
}

void ReliefUiController::applyZeroRelief(const ZeroReliefUiConfig& cfg) {
    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    if (closedVecs.empty()) {
        QMessageBox::information(
            &m_mw,
            MainWindow::tr("Zero by Vector(s)"),
            MainWindow::tr("Select at least one closed vector on the 2D canvas."));
        return;
    }

    const relief::ZeroVectorScope scope = cfg.scope;
    const double featherMm = cfg.featherMm;
    const QString undoTitle = (scope == relief::ZeroVectorScope::Inside)
        ? MainWindow::tr("Zero Inside Vector(s)")
        : MainWindow::tr("Zero Outside Vector(s)");
    m_mw.commitReliefToolApply(
        undoTitle,
        m_mw.m_zeroPreviewReadyGen,
        zeroReliefConfigsEqual(m_mw.m_completedZeroPreviewCfg, cfg),
        [scope, closedVecs, featherMm](relief::HeightfieldMatrix& mat, const core::StockMaterial& stock) {
            return relief::ReliefFilters::zeroByVectors(mat, scope, closedVecs, stock, featherMm);
        },
        undoTitle + MainWindow::tr(" applied to active layer."));
}

void ReliefUiController::syncReliefToViewport() {
    if (m_mw.m_viewport3D) {
        if (m_mw.m_document.hasRelief()) {
            m_mw.m_viewport3D->setHeightfield(m_mw.m_document.compositeRelief());
        } else {
            m_mw.m_viewport3D->clearHeightfield();
        }
    }
    const bool show2D = (m_mw.m_viewLayout == MainWindow::ViewLayout::SideBySide) || (m_mw.viewCurrentIndex() == 0);
    if (!show2D) {
        m_mw.m_pending2DCommittedReliefSync = true;
        return;
    }
    m_mw.m_pending2DCommittedReliefSync = false;
    if (m_mw.m_viewport2D) {
        const auto activeLayer = m_mw.m_document.hasRelief() ? m_mw.m_document.reliefStack().activeLayer() : nullptr;
        if (activeLayer && activeLayer->isVisible() && !activeLayer->matrix().empty() && !activeLayer->matrix().isZero()) {
            m_mw.m_viewport2D->setReliefDepthMap(activeLayer->matrix());
        } else {
            m_mw.m_viewport2D->clearReliefDepthMap();
        }
    }
    if (m_mw.m_toolSettingsDock && m_mw.m_toolSettingsDock->currentPanel() == ActivePanel::Sculpting) {
        m_mw.rebindActiveSculptSession(true);
    }
}

void ReliefUiController::onImportReliefFile() {
    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/ImportRelief"), QDir::homePath()).toString();

    const QString filePath = QFileDialog::getOpenFileName(
        &m_mw,
        MainWindow::tr("Import Relief"),
        lastDir,
        MainWindow::tr("Legacy Relief (*.rlf *.art);;RLF (*.rlf);;Legacy Project (*.art);;All Files (*)")
    );
    if (filePath.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/ImportRelief"), QFileInfo(filePath).absolutePath());

    relief::HeightfieldMatrix loadedRelief;
    std::string err;
    QString layerName = QFileInfo(filePath).baseName();
    const bool hadModelOpen = m_mw.m_isModelOpen;

    if (filePath.endsWith(QStringLiteral(".art"), Qt::CaseInsensitive)) {
        io::LegacyArtModelInfo info;
        std::vector<io::LegacyArtReliefLayerInfo> artReliefs;
        if (!io::LegacyArtReader::loadArtFileAllReliefLayers(filePath.toStdString(), info, artReliefs, &err) || artReliefs.empty()) {
            QMessageBox::critical(&m_mw, MainWindow::tr("Import Relief Error"),
                MainWindow::tr("Failed to load relief from legacy .art project:\n") + QString::fromStdString(err));
            return;
        }

        if (!m_mw.m_isModelOpen) {
            core::StockMaterial stock;
            stock.width = info.physicalWidthMm;
            stock.height = info.physicalHeightMm;
            stock.thickness = info.thicknessMm;
            stock.origin = info.originPosition;
            stock.resolutionLevel = std::max({2000, info.widthPoints, info.heightPoints});
            stock.zZero = info.zZeroPosition;
            stock.topOffset = info.topOffsetMm;
            stock.bottomOffset = info.bottomOffsetMm;
            m_mw.m_document.newDocument(stock);
            m_mw.switchToWorkspace();
        }

        m_mw.pushReliefUndo(MainWindow::tr("Import Relief: ") + layerName);
        for (auto& arl : artReliefs) {
            if (arl.matrix.empty()) continue;
            auto rLayer = std::make_shared<relief::ReliefLayer>(
                arl.name.empty() ? layerName.toStdString() : arl.name,
                std::move(arl.matrix),
                arl.blendMode,
                1.0f,
                arl.isVisible
            );
            rLayer->setSide(arl.isBackRelief ? relief::ReliefSide::Back : relief::ReliefSide::Front);
            m_mw.m_document.reliefStack().addLayer(rLayer);
        }
        m_mw.m_document.reliefStack().setActiveSide(relief::ReliefSide::Front);
        m_mw.m_document.markDirty();

        m_mw.syncReliefToViewport();
        if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
        m_mw.updateTitle();

        m_mw.setViewCurrentIndex(1); // Switch to 3D View

        m_mw.statusBar()->showMessage(MainWindow::tr("Legacy relief layers imported successfully."), 4000);
        return;
    } else {
        if (!io::LegacyArtReader::loadRlfFile(filePath.toStdString(), loadedRelief, &err)) {
            QMessageBox::critical(&m_mw, MainWindow::tr("Import Relief Error"),
                MainWindow::tr("Failed to load RLF file:\n") + QString::fromStdString(err));
            return;
        }

        if (!m_mw.m_isModelOpen) {
            core::StockMaterial stock;
            stock.width = loadedRelief.physicalWidth();
            stock.height = loadedRelief.physicalHeight();
            stock.thickness = std::max(15.0, static_cast<double>(loadedRelief.maxZ()) + 5.0);
            stock.origin = core::OriginPosition::BottomLeft;
            stock.resolutionLevel = std::max({2000, loadedRelief.width(), loadedRelief.height()});
            m_mw.m_document.newDocument(stock);
            m_mw.switchToWorkspace();
        }
    }

    if (loadedRelief.empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Import Relief"),
            MainWindow::tr("No 3D relief data found in the selected file."));
        return;
    }

    if (hadModelOpen) {
        // Model is already open: convert RLF to 3D mesh and open the interactive 3D paste dialog!
        auto tris = loadedRelief.exportStlTriangles(true);
        relief::Mesh3D mesh;
        mesh.triangles.reserve(tris.size());
        for (const auto& t : tris) {
            mesh.triangles.emplace_back(t[0], t[1], t[2]);
        }
        m_mw.showPaste3DModelDialog(mesh, layerName);
        m_mw.statusBar()->showMessage(MainWindow::tr("3D relief '%1' loaded. Use dialog to position, preview and paste.").arg(layerName), 5000);
        return;
    }

    m_mw.pushReliefUndo(MainWindow::tr("Import Relief: ") + layerName);
    auto rLayer = std::make_shared<relief::ReliefLayer>(layerName.toStdString(), std::move(loadedRelief), relief::BlendMode::Add);
    m_mw.m_document.reliefStack().addLayer(rLayer);
    m_mw.m_document.markDirty();

    m_mw.syncReliefToViewport();
    if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
    m_mw.updateTitle();

    m_mw.setViewCurrentIndex(1); // Switch to 3D View

    m_mw.statusBar()->showMessage(MainWindow::tr("Relief '%1' imported successfully.").arg(layerName), 4000);
}

void ReliefUiController::onPaste3DModel() {
    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/ImportRelief"), QDir::homePath()).toString();

    const QString filePath = QFileDialog::getOpenFileName(
        &m_mw,
        MainWindow::tr("Select 3D Model or Relief to Paste"),
        lastDir,
        MainWindow::tr("All Supported (*.stl *.obj *.rlf *.igs *.iges *.step *.stp);;STL (*.stl);;IGES (*.igs *.iges);;STEP (*.step *.stp);;RLF (*.rlf);;OBJ (*.obj);;All Files (*)")
    );
    if (filePath.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/ImportRelief"), QFileInfo(filePath).absolutePath());

    m_mw.showProgress(MainWindow::tr("Reading 3D CAD file..."), 20);

    relief::Mesh3D mesh;
    std::string err;
    bool ok = false;
    const QString ext = QFileInfo(filePath).suffix().toLower();
    if (ext == QStringLiteral("rlf")) {
        relief::HeightfieldMatrix loadedRelief;
        ok = io::LegacyArtReader::loadRlfFile(filePath.toStdString(), loadedRelief, &err);
        if (ok && !loadedRelief.empty()) {
            auto tris = loadedRelief.exportStlTriangles(true);
            mesh.triangles.reserve(tris.size());
            for (const auto& t : tris) {
                mesh.triangles.emplace_back(t[0], t[1], t[2]);
            }
        }
    } else if (ext == QStringLiteral("igs") || ext == QStringLiteral("iges") || ext == QStringLiteral("step") || ext == QStringLiteral("stp")) {
        m_mw.showProgress(MainWindow::tr("Triangulating CAD surfaces..."), 50);
        if (relief::OcctCadReader::isAvailable()) {
            ok = relief::OcctCadReader::importCadFile(filePath.toStdString(), mesh, 0.01, 0.05, &err);
        } else {
            ok = relief::IgesReader::importIges(filePath.toStdString(), mesh, &err);
        }
    } else if (ext == QStringLiteral("stl")) {
        ok = relief::StlFileIO::importStl(filePath.toStdString(), mesh, &err);
    } else if (ext == QStringLiteral("obj")) {
        ok = relief::StlFileIO::importObj(filePath.toStdString(), mesh, &err);
    } else {
        if (relief::OcctCadReader::isAvailable() && relief::OcctCadReader::isSupportedFormat(filePath.toStdString())) {
            m_mw.showProgress(MainWindow::tr("Triangulating CAD surfaces..."), 50);
            ok = relief::OcctCadReader::importCadFile(filePath.toStdString(), mesh, 0.01, 0.05, &err);
        }
        if (!ok) ok = relief::StlFileIO::importStl(filePath.toStdString(), mesh, &err);
        if (!ok) ok = relief::StlFileIO::importObj(filePath.toStdString(), mesh, &err);
        if (!ok) ok = relief::IgesReader::importIges(filePath.toStdString(), mesh, &err);
    }

    m_mw.showProgress(MainWindow::tr("Validating 3D geometry..."), 85);
    // Validate mesh geometry and eliminate degenerate/zero-area facets
    mesh.removeDegenerateTriangles();

    m_mw.hideProgress();

    if (!ok || mesh.empty() || mesh.surfaceArea() < 1e-6) {
        QMessageBox::critical(&m_mw, MainWindow::tr("Import 3D Model Error"),
            MainWindow::tr("Failed to read 3D mesh:\n") + QString::fromStdString(err.empty() ? "Model contains no valid 3D surface geometry or all faces are collapsed." : err));
        return;
    }

    m_mw.statusBar()->showMessage(MainWindow::tr("Imported 3D CAD model: %1 triangles").arg(mesh.triangleCount()), 4000);

    const QString baseName = QFileInfo(filePath).baseName();

    if (!m_mw.m_isModelOpen) {
        auto bbox = mesh.boundingBox();
        auto sz = bbox.size();
        double w = sz.x;
        double h = sz.y;
        double d = sz.z;
        if (w > 0.0 && w < 20.0 && h < 20.0 && d < 20.0) {
            w *= 1000.0;
            h *= 1000.0;
            d *= 1000.0;
        }
        core::StockMaterial stock;
        stock.width = std::max(50.0, std::ceil(w * 1.2));
        stock.height = std::max(50.0, std::ceil(h * 1.2));
        stock.thickness = std::max(15.0, std::ceil(d + 5.0));
        stock.origin = core::OriginPosition::Center;
        stock.resolutionLevel = 2000;
        m_mw.m_document.newDocument(stock);
        m_mw.switchToWorkspace();
    }

    m_mw.showPaste3DModelDialog(mesh, baseName);
}

void ReliefUiController::showPaste3DModelDialog(const relief::Mesh3D& mesh, const QString& baseName) {
    if (mesh.empty()) return;

    if (m_mw.m_activePaste3DDialog) {
        m_mw.m_activePaste3DDialog->close();
        m_mw.m_activePaste3DDialog->deleteLater();
        m_mw.m_activePaste3DDialog = nullptr;
    }

    auto* dlg = new Paste3DModelDialog(&m_mw, m_mw.m_document.stock(), mesh, baseName.toStdString());
    m_mw.m_activePaste3DDialog = dlg;

    m_mw.setViewCurrentIndex(1); // Switch to 3D View so preview is immediately visible

    QObject::connect(dlg, &Paste3DModelDialog::previewMeshUpdated, &m_mw, [this](const relief::Mesh3D& previewMesh) {
        m_mw.m_viewport3D->setPreviewMesh(previewMesh);
    });

    // Immediately trigger calculation and preview rendering upon opening
    dlg->onApplyClicked();

    QObject::connect(dlg, &Paste3DModelDialog::pasteRequested, &m_mw,
        [this, baseName](const relief::Mesh3D& m, relief::ProjectionCombineMode combineMode) {
            if (m.empty()) return;

            m_mw.showProgress(MainWindow::tr("Projecting 3D mesh into relief..."), 35);

            relief::Mesh3D transformed = m;
            // Convert world coordinates to matrix local coordinates [0, W] x [0, H]
            const auto bounds = m_mw.m_document.stock().physicalBounds();
            transformed.translate(-bounds.minPoint.x, -bounds.minPoint.y, 0.0);

            m_mw.pushReliefUndo(MainWindow::tr("Paste 3D Model: ") + baseName);

            auto& rStack = m_mw.m_document.reliefStack();
            if (rStack.empty()) {
                rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
                rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Back);
                rStack.setActiveSide(relief::ReliefSide::Front);
                rStack.setActiveLayerIndex(0);
            }

            auto layer = rStack.activeLayer();
            if (!layer || layer->side() != rStack.activeSide()) {
                auto sideLayers = rStack.layersForSide(rStack.activeSide());
                if (!sideLayers.empty()) {
                    layer = sideLayers.front();
                } else {
                    size_t idx = rStack.addLayer("Relief Layer", relief::BlendMode::Add, rStack.activeSide());
                    layer = rStack.layerAt(idx);
                }
            }
            if (layer) {
                relief::MeshProjector::projectMesh(
                    transformed,
                    layer->matrix(),
                    relief::ProjectionDirection::TopView,
                    combineMode,
                    0.0
                );
            }

            rStack.invalidateComposite();

            m_mw.showProgress(MainWindow::tr("Updating 3D viewport..."), 80);

            m_mw.m_document.markDirty();
            m_mw.syncReliefToViewport();
            if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
            if (m_mw.m_viewport3D) m_mw.m_viewport3D->update();
            m_mw.updateTitle();

            m_mw.hideProgress(MainWindow::tr("Pasted 3D model '%1' successfully into relief.").arg(baseName));
        }
    );

    QObject::connect(dlg, &Paste3DModelDialog::dialogClosed, &m_mw, [this, dlg]() {
        m_mw.m_viewport3D->clearPreviewMesh();
        if (m_mw.m_activePaste3DDialog == dlg) {
            m_mw.m_activePaste3DDialog = nullptr;
        }
        dlg->deleteLater();
    });

    // Send initial preview and display dialog
    m_mw.m_viewport3D->setPreviewMesh(dlg->transformedMesh());
    dlg->show();
}

void ReliefUiController::onReliefLibrary() {
    const relief::HeightfieldMatrix* activeHf = nullptr;
    if (m_mw.m_isModelOpen) {
        const auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
        if (activeLayer) {
            activeHf = &activeLayer->matrix();
        }
    }

    ReliefLibraryDialog dlg(activeHf, m_mw.m_isLightTheme, &m_mw);
    if (dlg.exec() != QDialog::Accepted) return;

    const relief::Mesh3D& mesh = dlg.selectedMesh();
    if (mesh.empty()) return;

    if (!m_mw.m_isModelOpen) {
        const auto bbox = mesh.boundingBox();
        const auto sz = bbox.size();
        core::StockMaterial stock;
        stock.width = std::max(50.0, std::ceil(sz.x * 1.2));
        stock.height = std::max(50.0, std::ceil(sz.y * 1.2));
        stock.thickness = std::max(15.0, std::ceil(sz.z + 5.0));
        stock.origin = core::OriginPosition::Center;
        stock.resolutionLevel = 2000;
        m_mw.m_document.newDocument(stock);
        m_mw.switchToWorkspace();
    }

    m_mw.showPaste3DModelDialog(mesh, dlg.selectedItemName());
}

void ReliefUiController::onSaveActiveReliefToLibrary() {
    if (!m_mw.m_isModelOpen) return;
    const auto activeLayer = m_mw.m_document.reliefStack().activeLayer();
    if (!activeLayer || activeLayer->matrix().empty() || activeLayer->matrix().isZero()) {
        QMessageBox::information(
            &m_mw,
            MainWindow::tr("Save Active Relief to 3D Library"),
            MainWindow::tr("The active relief layer is flat (Z = 0). Please sculpt or create a relief before saving.")
        );
        return;
    }

    bool okName = false;
    const QString name = QInputDialog::getText(
        &m_mw,
        MainWindow::tr("Save Active Relief to 3D Library"),
        MainWindow::tr("3D model name:"),
        QLineEdit::Normal,
        QString::fromStdString(activeLayer->name()),
        &okName
    ).trimmed();
    if (!okName || name.isEmpty()) return;

    const QStringList cats = core::AssetLibrary::listReliefCategories();
    bool okCat = false;
    const int defaultIdx = std::max(0, static_cast<int>(cats.indexOf(QStringLiteral("User 3D Library"))));
    const QString cat = QInputDialog::getItem(
        &m_mw,
        MainWindow::tr("Save Active Relief to 3D Library"),
        MainWindow::tr("Target category:"),
        cats,
        defaultIdx,
        true,
        &okCat
    ).trimmed();
    if (!okCat) return;

    const QString savedPath = core::AssetLibrary::saveActiveReliefToLibrary(activeLayer->matrix(), cat, name);
    if (savedPath.isEmpty()) {
        QMessageBox::critical(
            &m_mw,
            MainWindow::tr("Save Active Relief to 3D Library"),
            MainWindow::tr("Failed to export the active relief as .OBJ.")
        );
        return;
    }

    m_mw.statusBar()->showMessage(
        MainWindow::tr("Saved '%1' as .OBJ to 3D Library (%2).")
            .arg(name, cat.isEmpty() ? MainWindow::tr("User 3D Library") : cat),
        4000
    );
}

void ReliefUiController::onCreateBoundaryFromRelief() {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("No Model Open"),
            MainWindow::tr("Please create or open a model before creating a boundary from relief."));
        return;
    }

    const auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        m_mw.statusBar()->showMessage(MainWindow::tr("No 3D relief data available to create boundary."), 3000);
        return;
    }

    m_mw.showProgress(MainWindow::tr("Tracing boundary contour from relief..."), -1);

    // Prefer active layer if it has non-zero features, else composite
    const auto activeLayer = rStack.activeLayer();
    const relief::HeightfieldMatrix* targetHf = nullptr;
    relief::HeightfieldMatrix compositeHf;

    if (activeLayer && !activeLayer->matrix().empty()) {
        const auto& m = activeLayer->matrix();
        for (size_t i = 0; i < m.pixelCount(); ++i) {
            if (std::abs(m.data()[i]) > 1e-4f) {
                targetHf = &m;
                break;
            }
        }
    }

    if (!targetHf) {
        compositeHf = rStack.composite();
        targetHf = &compositeHf;
    }

    const int w = targetHf->width();
    const int h = targetHf->height();
    if (w <= 0 || h <= 0) {
        m_mw.hideProgress(MainWindow::tr("Relief is empty."));
        return;
    }

    const int maxTraceDim = 1024;
    const int scaleFactor = std::max(1, std::max(w, h) / maxTraceDim);
    const int traceW = (w - 1) / scaleFactor + 1;
    const int traceH = (h - 1) / scaleFactor + 1;
    std::vector<uint8_t> grid(traceW * traceH, 255);

    bool foundRelief = false;
    for (int ty = 0; ty < traceH; ++ty) {
        const int gy = std::min(h - 1, ty * scaleFactor);
        const int by = traceH - 1 - ty; // Invert Y row for image coordinate space
        for (int tx = 0; tx < traceW; ++tx) {
            const int gx = std::min(w - 1, tx * scaleFactor);
            if (std::abs(targetHf->get(gx, gy)) > 1e-4f) {
                grid[by * traceW + tx] = 0; // Foreground
                foundRelief = true;
            }
        }
    }

    if (!foundRelief) {
        m_mw.hideProgress(MainWindow::tr("No non-zero relief features found to trace boundary."));
        return;
    }

    geometry::TraceOptions opt;
    opt.threshold = 128;
    opt.turdSize = 4;
    opt.optTolerance = 0.2;
    opt.cornerThreshold = 1.0;
    opt.preserveCurves = true;
    opt.sanitizeTopology = false;

    auto traces = geometry::BitmapTracer::traceGrayscale(grid.data(), traceW, traceH, opt);
    if (traces.empty()) {
        m_mw.hideProgress(MainWindow::tr("Could not generate boundary vectors from relief."));
        return;
    }

    const auto bbox = m_mw.m_document.stock().physicalBounds();
    const double stockW = m_mw.m_document.stock().width;
    const double stockH = m_mw.m_document.stock().height;

    std::vector<core::Polyline> resultPolylines = geometry::BitmapTracer::mapPixelPolylinesToWorld(
        traces,
        traceW,
        traceH,
        bbox.minPoint.x,
        bbox.minPoint.y,
        stockW,
        stockH,
        0.0,
        true
    );
    if (resultPolylines.empty()) {
        m_mw.hideProgress(MainWindow::tr("Could not generate boundary vectors from relief."));
        return;
    }

    if (m_mw.m_viewport2D && !resultPolylines.empty()) {
        m_mw.m_viewport2D->pushUndoState();
        auto& allLayers = m_mw.m_viewport2D->layers();
        size_t idx = m_mw.m_viewport2D->activeLayerIndex();
        if (idx < allLayers.size()) {
            for (const auto& poly : resultPolylines) {
                allLayers[idx].polylines.push_back(poly);
            }
        }
        emit m_mw.m_viewport2D->vectorsModified();
        m_mw.m_viewport2D->update();
    }

    m_mw.m_document.markDirty();
    m_mw.updateTitle();
    m_mw.hideProgress(MainWindow::tr("Created %1 boundary vector(s) from relief.").arg(resultPolylines.size()));
}

void ReliefUiController::onResetRelief() {
    if (!m_mw.m_isModelOpen) return;

    auto& rStack = m_mw.m_document.reliefStack();
    const auto activeLayer = rStack.activeLayer();
    const QString layerName = activeLayer
        ? QString::fromStdString(activeLayer->name())
        : MainWindow::tr("Relief Layer 1");

    const QString prompt = rStack.empty()
        ? MainWindow::tr("The relief stack is empty. Reinitialize default Front/Back relief layers?\nYou can undo this action with Ctrl+Z.")
        : MainWindow::tr("Are you sure you want to reset (flatten to zero) the active 3D relief layer '%1'?\nOther layers will be preserved, and you can undo this action with Ctrl+Z.")
              .arg(layerName);

    auto ans = QMessageBox::question(&m_mw, MainWindow::tr("Reset Active Relief Layer"),
        prompt, QMessageBox::Yes | QMessageBox::No);
    if (ans != QMessageBox::Yes) return;

    m_mw.pushReliefUndo(MainWindow::tr("Reset Relief Layer: ") + layerName);
    rStack.resetActiveLayer();
    m_mw.m_document.markDirty();
    m_mw.syncReliefToViewport();
    if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
    m_mw.updateTitle();
    m_mw.statusBar()->showMessage(MainWindow::tr("Active 3D relief layer '%1' reset to zero.").arg(layerName), 3000);
}

void ReliefUiController::onInvertRelief() {
    if (!m_mw.m_isModelOpen) return;
    if (m_mw.m_document.reliefStack().empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Invert Relief"),
            MainWindow::tr("There is no active relief to invert."));
        return;
    }
    auto activeL = m_mw.m_document.reliefStack().activeLayer();
    if (!activeL) {
        activeL = m_mw.m_document.reliefStack().layerAt(0);
    }
    if (activeL) {
        if (activeL->heightfield().isZero()) {
            QMessageBox::information(&m_mw, MainWindow::tr("Invert Relief"),
                MainWindow::tr("The active relief layer is flat (all Z = 0.0)."));
            return;
        }
        m_mw.pushReliefUndo(MainWindow::tr("Invert Relief"));
        activeL->invertZEnvelope();
        m_mw.m_document.reliefStack().invalidateComposite();
        m_mw.m_document.markDirty();
        m_mw.syncReliefToViewport();
        if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
        if (m_mw.m_viewport3D) m_mw.m_viewport3D->update();
        m_mw.updateTitle();
        m_mw.statusBar()->showMessage(MainWindow::tr("Active relief layer inverted in Z envelope."), 3000);
    }
}

void ReliefUiController::onScaleRelief() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;
    auto& rStack = m_mw.m_document.reliefStack();
    auto activeLayer = rStack.activeLayer();
    if (!activeLayer || activeLayer->matrix().empty() || activeLayer->matrix().isZero()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Scale Relief"),
                                 MainWindow::tr("The active relief layer is flat. Create or import a relief first."));
        return;
    }

    m_mw.cancelActiveReliefPreview();
    m_mw.m_reliefPreviewSession.begin(rStack);

    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    const double minZ = static_cast<double>(activeLayer->matrix().minZ());
    const double maxZ = static_cast<double>(activeLayer->matrix().maxZ());
    m_mw.m_toolSettingsDock->setScaleReliefContext(
        closedVecs.size(), true, minZ, maxZ, m_mw.m_document.stock().thickness);
    m_mw.m_toolSettingsDock->resetScaleReliefConfig();
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::ScaleRelief);
    m_mw.m_toolSettingsDock->show();
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
    m_mw.enterSideBySideForModelingTool();
    m_mw.updateScaleReliefPreview(m_mw.m_toolSettingsDock->scaleReliefConfig());
}

void ReliefUiController::onExport3DMesh() {
    if (!m_mw.m_isModelOpen || m_mw.m_document.reliefStack().empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Export 3D Mesh"),
            MainWindow::tr("No 3D relief data available to export."));
        return;
    }

    const auto& comp = m_mw.m_document.compositeRelief();
    if (comp.width() < 2 || comp.height() < 2) return;

    const float minZ = comp.minZ();
    const float maxZ = comp.maxZ();
    if (comp.isZero() || (maxZ - minZ) < 1e-6f) {
        const auto ans = QMessageBox::question(
            &m_mw,
            MainWindow::tr("Export 3D Mesh"),
            MainWindow::tr("The active relief is flat (no height variation: %1 mm). Do you want to continue exporting anyway?")
                .arg(static_cast<double>(minZ), 0, 'f', 2),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (ans != QMessageBox::Yes) return;
    }

    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/ExportRelief"), QDir::homePath()).toString();
    const QString defaultName = m_mw.m_document.projectName() + QStringLiteral(".obj");
    const QString defaultPath = QDir(lastDir).filePath(defaultName);

    const QString filterObj = MainWindow::tr("OBJ (*.obj)");
    const QString filterBinStl = MainWindow::tr("STL Binary (*.stl)");
    const QString filterAsciiStl = MainWindow::tr("STL ASCII (*.stl)");
    QString selectedFilter = filterObj;

    const QString rawPath = QFileDialog::getSaveFileName(
        &m_mw,
        MainWindow::tr("Export 3D Mesh"),
        defaultPath,
        QStringLiteral("%1;;%2;;%3").arg(filterObj, filterBinStl, filterAsciiStl),
        &selectedFilter);
    if (rawPath.isEmpty()) return;

    relief::MeshExportFormat fmt = relief::MeshExportFormat::BinaryStl;
    QString formatLabel = MainWindow::tr("Binary STL");
    if (selectedFilter == filterObj || selectedFilter.contains(QStringLiteral("*.obj"), Qt::CaseInsensitive)) {
        fmt = relief::MeshExportFormat::WavefrontObj;
        formatLabel = MainWindow::tr("Wavefront OBJ");
    } else if (selectedFilter == filterAsciiStl || selectedFilter.contains(QStringLiteral("ASCII"), Qt::CaseInsensitive)) {
        fmt = relief::MeshExportFormat::AsciiStl;
        formatLabel = MainWindow::tr("ASCII STL");
    }

    const std::string finalStdPath = relief::StlFileIO::normalizeMeshExportPath(rawPath.toStdString(), fmt);
    const QString finalPath = QString::fromStdString(finalStdPath);
    settings.setValue(QStringLiteral("Paths/ExportRelief"), QFileInfo(finalPath).absolutePath());

    // Cap exported 3D mesh grid to 2000 px max dimension to prevent multi-million-triangle bloat
    const relief::HeightfieldMatrix exportHf = comp.cappedForMeshExport(2000);

    bool ok = false;
    if (fmt == relief::MeshExportFormat::WavefrontObj) {
        const std::string objName = m_mw.m_document.projectName().trimmed().isEmpty()
            ? std::string("degmill_relief")
            : m_mw.m_document.projectName().toStdString();
        ok = exportHf.exportObj(finalStdPath, objName, true);
    } else if (fmt == relief::MeshExportFormat::AsciiStl) {
        ok = exportHf.exportStlAscii(finalStdPath, "degmill_relief", true);
    } else {
        ok = exportHf.exportStlBinary(finalStdPath, "DEGMILL 3D RELIEF STL", true);
    }

    if (ok) {
        m_mw.statusBar()->showMessage(
            MainWindow::tr("%1 mesh exported successfully to %2").arg(formatLabel, QFileInfo(finalPath).fileName()),
            5000);
    } else {
        QMessageBox::critical(&m_mw, MainWindow::tr("Export Error"),
            MainWindow::tr("Failed to write %1 file: %2").arg(formatLabel, finalPath));
    }
}

void ReliefUiController::onExportHeightfieldImage() {
    if (!m_mw.m_isModelOpen || m_mw.m_document.reliefStack().empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Export Heightfield"),
            MainWindow::tr("No 3D relief data available to export."));
        return;
    }

    const auto& comp = m_mw.m_document.compositeRelief();
    const int w = comp.width();
    const int h = comp.height();
    if (w <= 0 || h <= 0) return;

    float minZ = 0.0f;
    float maxZ = 0.0f;
    const QImage img = relief::ImageReliefConverter::toGrayscale16Image(comp, &minZ, &maxZ);
    if (img.isNull()) return;

    if ((maxZ - minZ) < 1e-6f) {
        const auto ans = QMessageBox::question(
            &m_mw,
            MainWindow::tr("Export Heightfield Image"),
            MainWindow::tr("The active relief is flat (no height variation: %1 mm). Do you want to continue exporting anyway?")
                .arg(static_cast<double>(minZ), 0, 'f', 2),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No);
        if (ans != QMessageBox::Yes) return;
    }

    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/ExportRelief"), QDir::homePath()).toString();
    const QString defaultName = m_mw.m_document.projectName() + QStringLiteral("_heightfield.png");
    const QString defaultPath = QDir(lastDir).filePath(defaultName);

    QString path = QFileDialog::getSaveFileName(
        &m_mw,
        MainWindow::tr("Export Heightfield Image (16-bit PNG)"),
        defaultPath,
        MainWindow::tr("PNG Image 16-bit (*.png)"));
    if (path.isEmpty()) return;

    if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".png");
    }
    settings.setValue(QStringLiteral("Paths/ExportRelief"), QFileInfo(path).absolutePath());

    if (img.save(path, "PNG")) {
        m_mw.statusBar()->showMessage(
            MainWindow::tr("Exported 16-bit PNG (%1 x %2 px, Z: %3 to %4 mm) to %5")
                .arg(w)
                .arg(h)
                .arg(static_cast<double>(minZ), 0, 'f', 2)
                .arg(static_cast<double>(maxZ), 0, 'f', 2)
                .arg(QFileInfo(path).fileName()),
            6000);
    } else {
        QMessageBox::critical(&m_mw, MainWindow::tr("Export Error"),
            MainWindow::tr("Failed to save 16-bit PNG image: ") + path);
    }
}

void ReliefUiController::onCreateTestDomeRelief() {
    if (!m_mw.m_isModelOpen) return;

    m_mw.pushReliefUndo(MainWindow::tr("Create Dome Relief"));

    if (m_mw.m_document.reliefStack().empty()) {
        m_mw.m_document.reliefStack().addLayer("Dome Relief", relief::BlendMode::Add);
    }
    auto activeL = m_mw.m_document.reliefStack().activeLayer();
    if (!activeL) {
        activeL = m_mw.m_document.reliefStack().layerAt(0);
    }
    if (!activeL) return;

    const int w = m_mw.m_document.reliefStack().width();
    const int h = m_mw.m_document.reliefStack().height();
    const double pw = m_mw.m_document.stock().width;
    const double ph = m_mw.m_document.stock().height;
    activeL->heightfield().resize(w, h, 0.0f);
    activeL->heightfield().setPhysicalDimensions(pw, ph);

    const double cx = w * 0.5;
    const double cy = h * 0.5;
    const double r = std::min(w, h) * 0.38;
    const float domeHeight = static_cast<float>(std::max(5.0, std::min(25.0, m_mw.m_document.stock().thickness * 0.75)));

#if defined(_OPENMP)
#if defined(_MSC_VER)
#pragma omp parallel for schedule(static)
#else
#pragma omp parallel for collapse(2) schedule(static)
#endif
#endif
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const double dx = x - cx;
            const double dy = y - cy;
            const double dist = std::sqrt(dx * dx + dy * dy);
            if (dist < r) {
                const double normDist = dist / r;
                double baseZ = std::sqrt(std::max(0.0, 1.0 - normDist * normDist));
                // Anti-aliased smooth Hermite edge falloff over the outermost rim (fadeStart to 1.0)
                // eliminates circular stepping / aliasing artifacts at grid boundaries
                const double fadeStart = 0.965;
                if (normDist > fadeStart) {
                    const double t = (1.0 - normDist) / (1.0 - fadeStart);
                    const double smoothFactor = t * t * (3.0 - 2.0 * t);
                    baseZ *= smoothFactor;
                }
                const float z = domeHeight * static_cast<float>(baseZ);
                activeL->heightfield().set(x, y, z);
            } else {
                activeL->heightfield().set(x, y, 0.0f);
            }
        }
    }

    m_mw.m_document.reliefStack().invalidateComposite();
    m_mw.m_document.markDirty();
    m_mw.syncReliefToViewport();
    m_mw.updateTitle();
    m_mw.setViewCurrentIndex(1);
    m_mw.statusBar()->showMessage(MainWindow::tr("Generated test dome relief (height: %1 mm).").arg(domeHeight, 0, 'f', 1), 4000);
}

} // namespace degmill::ui
