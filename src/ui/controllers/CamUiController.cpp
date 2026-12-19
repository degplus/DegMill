// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "CamUiController.hpp"
#include "ui/MainWindow.hpp"
#include "ui/UiTranslationHelpers.hpp"
#include "ui/DockTitleBarWidget.hpp"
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

namespace {

nlohmann::json serializeCutSequenceJson(const cam::CutSequenceParams& seq) {
    nlohmann::json sJ;
    std::string modeStr = "optimise";
    switch (seq.mode) {
        case cam::CutSequenceMode::TextOrder: modeStr = "text_order"; break;
        case cam::CutSequenceMode::LeftToRight: modeStr = "left_to_right"; break;
        case cam::CutSequenceMode::RightToLeft: modeStr = "right_to_left"; break;
        case cam::CutSequenceMode::BottomToTop: modeStr = "bottom_to_top"; break;
        case cam::CutSequenceMode::TopToBottom: modeStr = "top_to_bottom"; break;
        case cam::CutSequenceMode::SpiralOut: modeStr = "spiral_out"; break;
        case cam::CutSequenceMode::SpiralIn: modeStr = "spiral_in"; break;
        case cam::CutSequenceMode::Manual: modeStr = "manual"; break;
        default: modeStr = "optimise"; break;
    }
    sJ["mode"] = modeStr;
    sJ["lock_start_points"] = seq.lockStartPoints;
    return sJ;
}

std::string serializeFeatureParamsJson(const cam::FeatureMachiningParams& params) {
    nlohmann::json extraJ;
    nlohmann::json fJ;
    fJ["feature_type"] = (params.featureType == cam::FeatureType::Negative) ? "negative"
                       : (params.featureType == cam::FeatureType::Centerline) ? "centerline" : "positive";
    fJ["feature_size"] = params.featureSize;
    fJ["edge_reference"] = (params.edgeReference == cam::FeatureEdgeReference::BottomEdge) ? "bottom_edge" : "top_edge";
    fJ["sharpen_top"] = params.sharpenTop;
    fJ["sharpen_base"] = params.sharpenBase;
    fJ["feature_allowance"] = params.featureAllowance;
    fJ["clear_internal_islands"] = params.clearInternalIslands;
    fJ["positive_boundary_mode"] = (params.positiveBoundaryMode == cam::FeaturePositiveBoundaryMode::OuterVectorLimit)
                                 ? "outer_vector_limit" : "constant_allowance";
    fJ["cut_mode"] = (params.cutMode == cam::FeatureCutMode::Roughing) ? "roughing" : "profile_only";
    fJ["roughing_strategy"] = (params.roughingStrategy == cam::RoughingStrategy::Raster) ? "raster" : "offset";
    fJ["raster_angle"] = params.rasterAngle;
    fJ["overcut_distance"] = params.overcutDistance;
    fJ["allowance"] = params.allowance;
    fJ["multiple_z_passes"] = params.multipleZPasses;
    nlohmann::json zArr = nlohmann::json::array();
    for (double d : params.zPassDepths) {
        zArr.push_back(d);
    }
    fJ["z_pass_depths"] = zArr;
    fJ["projection_mode"] = (params.projectionMode == cam::FeatureReliefProjection::ProjectTool) ? "project_tool" : "drop_tool";
    fJ["cut_direction"] = (params.cutDirection == cam::PocketDirection::Conventional) ? "conventional" : "climb";
    fJ["stay_down"] = params.stayDown;
    extraJ["feature_3d"] = fJ;
    extraJ["sequence"] = serializeCutSequenceJson(params.sequence);
    return extraJ.dump();
}

void populateFeatureToolpathRecord(
    cam::Toolpath& tp,
    const std::string& tpName,
    const cam::FeatureMachiningParams& params,
    const db::ToolDefinition& tool,
    const std::string& extraParamsJsonStr,
    const std::vector<std::pair<size_t, size_t>>& srcRefs
) {
    tp.name = tpName;
    tp.strategy = cam::ToolpathStrategy::FeatureMachining;
    tp.tool = tool;
    tp.startDepth = 0.0;
    tp.targetDepth = -std::abs(params.featureSize);
    tp.safeZ = params.safeZ;
    tp.stepdown = tool.stepdown > 0.0 ? tool.stepdown : 3.0;
    tp.stepover = params.stepover > 0.0 ? params.stepover : tool.stepover;
    tp.feedRate = params.feedRate;
    tp.plungeRate = params.plungeRate;
    tp.spindleSpeed = params.spindleSpeed;
    tp.tolerance = params.tolerance;
    tp.tool.stepdown = tp.stepdown;
    tp.tool.stepover = tp.stepover;
    tp.tool.feedRate = tool.feedRate;
    tp.tool.plungeRate = tool.plungeRate;
    tp.tool.spindleSpeed = tool.spindleSpeed;
    tp.tool.toolNumber = tool.toolNumber;
    tp.homeX = params.homeX;
    tp.homeY = params.homeY;
    tp.homeZ = params.homeZ;
    tp.extraParamsJson = extraParamsJsonStr;
    tp.sourceVectorRefs = srcRefs;
    tp.visible = true;
    tp.visible2dCenter = false;
    tp.visible2dFootprint = false;
    tp.visible3d = true;
    tp.colorHex = "#D97724";
}

std::string serializeRoundoverParamsJson(const cam::RoundoverParams& params) {
    nlohmann::json extraJ;
    nlohmann::json rJ;
    rJ["side"] = (params.side == cam::ProfileSide::Inside) ? "inside" : "outside";
    rJ["top_fillet"] = params.topFillet;
    rJ["radial_allowance"] = params.radialAllowance;
    rJ["auto_depth"] = params.autoDepth;
    rJ["lead_radius"] = params.leadRadius;
    rJ["lead_overcut"] = params.leadOvercut;
    rJ["climb_cutting"] = params.climbCutting;
    rJ["sharp_corners"] = params.sharpCorners;
    extraJ["roundover"] = rJ;
    extraJ["sequence"] = serializeCutSequenceJson(params.sequence);
    return extraJ.dump();
}

void populateRoundoverToolpathRecord(
    cam::Toolpath& tp,
    const std::string& tpName,
    const cam::RoundoverParams& params,
    const db::ToolDefinition& tool,
    const std::string& extraParamsJsonStr,
    const std::vector<std::pair<size_t, size_t>>& srcRefs
) {
    tp.name = tpName;
    tp.strategy = cam::ToolpathStrategy::Roundover2D;
    tp.tool = tool;
    tp.startDepth = params.startDepth;
    if (params.autoDepth) {
        tp.targetDepth = params.startDepth - (tool.effectiveAutoProfileDepth() + std::max(0.0, params.topFillet));
    } else {
        tp.targetDepth = params.targetDepth;
    }
    tp.safeZ = params.safeZ;
    tp.stepdown = params.stepdown;
    tp.stepover = tool.stepover;
    tp.feedRate = params.feedRate;
    tp.plungeRate = params.plungeRate;
    tp.spindleSpeed = params.spindleSpeed;
    tp.tolerance = params.tolerance;
    tp.tool.stepdown = params.stepdown > 0.0 ? params.stepdown : tool.stepdown;
    tp.tool.feedRate = params.feedRate;
    tp.tool.plungeRate = params.plungeRate;
    tp.tool.spindleSpeed = params.spindleSpeed;
    tp.tool.toolNumber = params.toolNumber;
    tp.homeX = params.homeX;
    tp.homeY = params.homeY;
    tp.homeZ = params.homeZ;
    tp.extraParamsJson = extraParamsJsonStr;
    tp.sourceVectorRefs = srcRefs;
    tp.visible = true;
    tp.visible2dCenter = true;
    tp.visible2dFootprint = false;
    tp.visible3d = true;
    tp.colorHex = "#D97724";
}

} // namespace

void CamUiController::showProfileToolpathPanel(int editingToolpathId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("2D Profile Toolpath"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    if (!m_mw.m_toolpathSettingsDock) {
        return;
    }

    m_mw.m_toolpathSettingsDock->setStrategyMode(cam::ToolpathStrategy::Profile2D);
    m_mw.m_toolpathSettingsDock->setStockMaterial(m_mw.m_document.stock());

    if (editingToolpathId > 0) {
        bool found = false;
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingToolpathId) {
                m_mw.m_toolpathSettingsDock->loadFromToolpath(tp);
                found = true;
                if (m_mw.m_viewport2D && !tp.sourceVectorRefs.empty()) {
                    std::vector<Viewport2D::MultiLayerVectorRef> vRefs;
                    vRefs.reserve(tp.sourceVectorRefs.size());
                    for (const auto& ref : tp.sourceVectorRefs) {
                        vRefs.push_back({ref.first, ref.second});
                    }
                    m_mw.m_viewport2D->setSelectedVectorRefs(vRefs);
                }
                break;
            }
        }
        if (!found) {
            m_mw.m_toolpathSettingsDock->resetToDefaults();
        }
    } else {
        m_mw.m_toolpathSettingsDock->resetToDefaults();
    }

    int assistantW = m_mw.m_savedAssistantWidth > 120 ? m_mw.m_savedAssistantWidth : 260;
    int toolpathW = m_mw.m_savedToolpathWidth > 150 ? m_mw.m_savedToolpathWidth : 300;
    int totalLeftW = assistantW + toolpathW;

    int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
    int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;

    m_mw.m_toolpathSettingsDock->show();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int newCanvasW = std::max(100, curCanvasW - toolpathW);
        m_mw.m_workspaceSplitter->setSizes({totalLeftW, newCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, toolpathW});
    }

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(0); // Switch to 2D view for vector inspection
    }
    m_mw.statusBar()->showMessage(editingToolpathId > 0
        ? MainWindow::tr("Editing Profile Toolpath (ID %1)...").arg(editingToolpathId)
        : MainWindow::tr("2D Profile Toolpath panel active. Select vector(s) and configure cutting parameters."), 4000);
}

void CamUiController::showPocketToolpathPanel(int editingToolpathId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("2D Pocket Toolpath"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    if (!m_mw.m_toolpathSettingsDock) {
        return;
    }

    m_mw.m_toolpathSettingsDock->setStrategyMode(cam::ToolpathStrategy::Pocket2D);
    m_mw.m_toolpathSettingsDock->setStockMaterial(m_mw.m_document.stock());

    if (editingToolpathId > 0) {
        bool found = false;
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingToolpathId) {
                m_mw.m_toolpathSettingsDock->loadFromPocketToolpath(tp);
                found = true;
                if (m_mw.m_viewport2D && !tp.sourceVectorRefs.empty()) {
                    std::vector<Viewport2D::MultiLayerVectorRef> vRefs;
                    vRefs.reserve(tp.sourceVectorRefs.size());
                    for (const auto& ref : tp.sourceVectorRefs) {
                        vRefs.push_back({ref.first, ref.second});
                    }
                    m_mw.m_viewport2D->setSelectedVectorRefs(vRefs);
                }
                break;
            }
        }
        if (!found) {
            m_mw.m_toolpathSettingsDock->resetToDefaults();
        }
    } else {
        m_mw.m_toolpathSettingsDock->resetToDefaults();
    }

    int assistantW = m_mw.m_savedAssistantWidth > 120 ? m_mw.m_savedAssistantWidth : 260;
    int toolpathW = m_mw.m_savedToolpathWidth > 150 ? m_mw.m_savedToolpathWidth : 300;
    int totalLeftW = assistantW + toolpathW;

    int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
    int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;

    m_mw.m_toolpathSettingsDock->show();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int newCanvasW = std::max(100, curCanvasW - toolpathW);
        m_mw.m_workspaceSplitter->setSizes({totalLeftW, newCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, toolpathW});
    }

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(0); // Switch to 2D view for vector inspection
    }
    m_mw.statusBar()->showMessage(editingToolpathId > 0
        ? MainWindow::tr("Editing Pocket Toolpath (ID %1)...").arg(editingToolpathId)
        : MainWindow::tr("2D Pocket Toolpath panel active. Select boundary and island vectors."), 4000);
}

void CamUiController::showVCarveToolpathPanel(int editingToolpathId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("V-Bit Carving Toolpath"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    if (!m_mw.m_toolpathSettingsDock) {
        return;
    }

    m_mw.m_toolpathSettingsDock->setStrategyMode(cam::ToolpathStrategy::VCarve);
    m_mw.m_toolpathSettingsDock->setStockMaterial(m_mw.m_document.stock());

    if (editingToolpathId > 0) {
        bool found = false;
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingToolpathId) {
                m_mw.m_toolpathSettingsDock->loadFromVCarveToolpath(tp);
                found = true;
                if (m_mw.m_viewport2D && !tp.sourceVectorRefs.empty()) {
                    std::vector<Viewport2D::MultiLayerVectorRef> vRefs;
                    vRefs.reserve(tp.sourceVectorRefs.size());
                    for (const auto& ref : tp.sourceVectorRefs) {
                        vRefs.push_back({ref.first, ref.second});
                    }
                    m_mw.m_viewport2D->setSelectedVectorRefs(vRefs);
                }
                break;
            }
        }
        if (!found) {
            m_mw.m_toolpathSettingsDock->resetToDefaults();
        }
    } else {
        m_mw.m_toolpathSettingsDock->resetToDefaults();
    }

    m_mw.onRefreshVCarveWidthDepth();

    int assistantW = m_mw.m_savedAssistantWidth > 120 ? m_mw.m_savedAssistantWidth : 260;
    int toolpathW = m_mw.m_savedToolpathWidth > 150 ? m_mw.m_savedToolpathWidth : 300;
    int totalLeftW = assistantW + toolpathW;

    int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
    int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;

    m_mw.m_toolpathSettingsDock->show();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int newCanvasW = std::max(100, curCanvasW - toolpathW);
        m_mw.m_workspaceSplitter->setSizes({totalLeftW, newCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, toolpathW});
    }

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(0); // Switch to 2D view for vector inspection
    }
    m_mw.statusBar()->showMessage(editingToolpathId > 0
        ? MainWindow::tr("Editing V-Bit Carving Toolpath (ID %1)...").arg(editingToolpathId)
        : MainWindow::tr("V-Bit Carving Toolpath panel active. Select closed vector(s) and configure V-bit tool."), 4000);
}

void CamUiController::showDrillingToolpathPanel(int editingToolpathId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Drilling Toolpath"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    if (!m_mw.m_toolpathSettingsDock) {
        return;
    }

    m_mw.m_toolpathSettingsDock->setStrategyMode(cam::ToolpathStrategy::Drilling);
    m_mw.m_toolpathSettingsDock->setStockMaterial(m_mw.m_document.stock());
    m_mw.m_toolpathSettingsDock->setAvailableToolpathsForPlunges(m_mw.m_document.toolpaths());

    if (editingToolpathId > 0) {
        bool found = false;
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingToolpathId) {
                m_mw.m_toolpathSettingsDock->loadFromDrillingToolpath(tp);
                found = true;
                if (m_mw.m_viewport2D && !tp.sourceVectorRefs.empty()) {
                    std::vector<Viewport2D::MultiLayerVectorRef> vRefs;
                    vRefs.reserve(tp.sourceVectorRefs.size());
                    for (const auto& ref : tp.sourceVectorRefs) {
                        vRefs.push_back({ref.first, ref.second});
                    }
                    m_mw.m_viewport2D->setSelectedVectorRefs(vRefs);
                }
                break;
            }
        }
        if (!found) {
            m_mw.m_toolpathSettingsDock->resetToDefaults();
        }
    } else {
        m_mw.m_toolpathSettingsDock->resetToDefaults();
    }

    int assistantW = m_mw.m_savedAssistantWidth > 120 ? m_mw.m_savedAssistantWidth : 260;
    int toolpathW = m_mw.m_savedToolpathWidth > 150 ? m_mw.m_savedToolpathWidth : 300;
    int totalLeftW = assistantW + toolpathW;

    int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
    int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;

    m_mw.m_toolpathSettingsDock->show();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int newCanvasW = std::max(100, curCanvasW - toolpathW);
        m_mw.m_workspaceSplitter->setSizes({totalLeftW, newCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, toolpathW});
    }

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(0); // Switch to 2D view for vector inspection
    }
    m_mw.statusBar()->showMessage(editingToolpathId > 0
        ? MainWindow::tr("Editing Drilling Toolpath (ID %1)...").arg(editingToolpathId)
        : MainWindow::tr("Drilling Toolpath panel active. Select circular vectors or choose drill centre mode."), 4000);
}

void CamUiController::showReliefToolpathPanel(int editingToolpathId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("3D Relief Machining"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    if (!m_mw.m_toolpathSettingsDock) {
        return;
    }

    m_mw.m_toolpathSettingsDock->setStrategyMode(cam::ToolpathStrategy::Relief3D);
    m_mw.m_toolpathSettingsDock->setStockMaterial(m_mw.m_document.stock());

    if (editingToolpathId > 0) {
        bool found = false;
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingToolpathId) {
                m_mw.m_toolpathSettingsDock->loadFromReliefToolpath(tp);
                found = true;
                if (m_mw.m_viewport2D && !tp.sourceVectorRefs.empty()) {
                    std::vector<Viewport2D::MultiLayerVectorRef> vRefs;
                    vRefs.reserve(tp.sourceVectorRefs.size());
                    for (const auto& ref : tp.sourceVectorRefs) {
                        vRefs.push_back({ref.first, ref.second});
                    }
                    m_mw.m_viewport2D->setSelectedVectorRefs(vRefs);
                }
                break;
            }
        }
        if (!found) {
            m_mw.m_toolpathSettingsDock->resetToDefaults();
        }
    } else {
        m_mw.m_toolpathSettingsDock->resetToDefaults();
    }

    if (auto* tb = qobject_cast<DockTitleBarWidget*>(m_mw.m_toolpathSettingsDock->titleBarWidget())) {
        tb->setTitleText(MainWindow::tr("3D Relief Machining"));
    }

    int assistantW = m_mw.m_savedAssistantWidth > 120 ? m_mw.m_savedAssistantWidth : 260;
    int toolpathW = m_mw.m_savedToolpathWidth > 150 ? m_mw.m_savedToolpathWidth : 300;
    int totalLeftW = assistantW + toolpathW;

    int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
    int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;

    m_mw.m_toolpathSettingsDock->show();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int newCanvasW = std::max(100, curCanvasW - toolpathW);
        m_mw.m_workspaceSplitter->setSizes({totalLeftW, newCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, toolpathW});
    }

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(1); // Switch to 3D view for relief & 3D toolpath inspection
    }
    m_mw.statusBar()->showMessage(editingToolpathId > 0
        ? MainWindow::tr("Editing 3D Relief Toolpath (ID %1)...").arg(editingToolpathId)
        : MainWindow::tr("3D Relief Machining panel active. Select boundary vectors (if applicable) and configure finishing parameters."), 4000);
}

void CamUiController::showZLevelRoughingToolpathPanel(int editingToolpathId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("3D Z-Level Roughing"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    if (!m_mw.m_toolpathSettingsDock) {
        return;
    }

    m_mw.m_toolpathSettingsDock->setStrategyMode(cam::ToolpathStrategy::ZLevelRoughing);
    m_mw.m_toolpathSettingsDock->setStockMaterial(m_mw.m_document.stock());

    const auto& rStack = m_mw.m_document.reliefStack();
    if (!rStack.empty() && rStack.width() > 0 && rStack.height() > 0) {
        const auto compositeHf = rStack.composite();
        if (!compositeHf.empty()) {
            double zMax = static_cast<double>(compositeHf.maxZ());
            double zMin = static_cast<double>(compositeHf.minZ());
            double thickness = zMax - zMin;
            m_mw.m_toolpathSettingsDock->setReliefStats(thickness, zMax, zMin);
        }
    }

    if (editingToolpathId > 0) {
        bool found = false;
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingToolpathId) {
                m_mw.m_toolpathSettingsDock->loadFromRoughingToolpath(tp);
                found = true;
                if (m_mw.m_viewport2D && !tp.sourceVectorRefs.empty()) {
                    std::vector<Viewport2D::MultiLayerVectorRef> vRefs;
                    vRefs.reserve(tp.sourceVectorRefs.size());
                    for (const auto& ref : tp.sourceVectorRefs) {
                        vRefs.push_back({ref.first, ref.second});
                    }
                    m_mw.m_viewport2D->setSelectedVectorRefs(vRefs);
                }
                break;
            }
        }
        if (!found) {
            m_mw.m_toolpathSettingsDock->resetToDefaults();
        }
    } else {
        m_mw.m_toolpathSettingsDock->resetToDefaults();
    }

    if (auto* tb = qobject_cast<DockTitleBarWidget*>(m_mw.m_toolpathSettingsDock->titleBarWidget())) {
        tb->setTitleText(MainWindow::tr("3D Z-Level Roughing"));
    }

    int assistantW = m_mw.m_savedAssistantWidth > 120 ? m_mw.m_savedAssistantWidth : 260;
    int toolpathW = m_mw.m_savedToolpathWidth > 150 ? m_mw.m_savedToolpathWidth : 300;
    int totalLeftW = assistantW + toolpathW;

    int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
    int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;

    m_mw.m_toolpathSettingsDock->show();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int newCanvasW = std::max(100, curCanvasW - toolpathW);
        m_mw.m_workspaceSplitter->setSizes({totalLeftW, newCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, toolpathW});
    }

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(1); // Switch to 3D view for relief & 3D toolpath inspection
    }
    m_mw.statusBar()->showMessage(editingToolpathId > 0
        ? MainWindow::tr("Editing 3D Z-Level Roughing Toolpath (ID %1)...").arg(editingToolpathId)
        : MainWindow::tr("3D Z-Level Roughing panel active. Configure slices and roughing strategy."), 4000);
}

void CamUiController::showFeatureMachiningToolpathPanel(int editingToolpathId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("3D Feature Machining"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    if (!m_mw.m_toolpathSettingsDock) {
        return;
    }

    m_mw.m_toolpathSettingsDock->setStrategyMode(cam::ToolpathStrategy::FeatureMachining);
    m_mw.m_toolpathSettingsDock->setStockMaterial(m_mw.m_document.stock());

    if (editingToolpathId > 0) {
        bool found = false;
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingToolpathId) {
                m_mw.m_toolpathSettingsDock->loadFromFeatureToolpath(tp);
                found = true;
                if (m_mw.m_viewport2D && !tp.sourceVectorRefs.empty()) {
                    std::vector<Viewport2D::MultiLayerVectorRef> vRefs;
                    vRefs.reserve(tp.sourceVectorRefs.size());
                    for (const auto& ref : tp.sourceVectorRefs) {
                        vRefs.push_back({ref.first, ref.second});
                    }
                    m_mw.m_viewport2D->setSelectedVectorRefs(vRefs);
                }
                break;
            }
        }
        if (!found) {
            m_mw.m_toolpathSettingsDock->resetToDefaults();
        }
    } else {
        m_mw.m_toolpathSettingsDock->resetToDefaults();
    }

    if (auto* tb = qobject_cast<DockTitleBarWidget*>(m_mw.m_toolpathSettingsDock->titleBarWidget())) {
        tb->setTitleText(MainWindow::tr("3D Feature Machining"));
    }

    int assistantW = m_mw.m_savedAssistantWidth > 120 ? m_mw.m_savedAssistantWidth : 260;
    int toolpathW = m_mw.m_savedToolpathWidth > 150 ? m_mw.m_savedToolpathWidth : 300;
    int totalLeftW = assistantW + toolpathW;

    int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
    int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;

    m_mw.m_toolpathSettingsDock->show();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int newCanvasW = std::max(100, curCanvasW - toolpathW);
        m_mw.m_workspaceSplitter->setSizes({totalLeftW, newCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, toolpathW});
    }

    m_mw.statusBar()->showMessage(editingToolpathId > 0
        ? MainWindow::tr("Editing 3D Feature Machining Toolpath (ID %1)...").arg(editingToolpathId)
        : MainWindow::tr("3D Feature Machining panel active. Select feature vectors and configure options."), 4000);
}

void CamUiController::showRoundoverToolpathPanel(int editingToolpathId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("2D Edge Roundover / Moulding"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    if (!m_mw.m_toolpathSettingsDock) {
        return;
    }

    m_mw.m_toolpathSettingsDock->setStrategyMode(cam::ToolpathStrategy::Roundover2D);
    m_mw.m_toolpathSettingsDock->setStockMaterial(m_mw.m_document.stock());

    if (editingToolpathId > 0) {
        bool found = false;
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingToolpathId) {
                m_mw.m_toolpathSettingsDock->loadFromRoundoverToolpath(tp);
                found = true;
                if (m_mw.m_viewport2D && !tp.sourceVectorRefs.empty()) {
                    std::vector<Viewport2D::MultiLayerVectorRef> vRefs;
                    vRefs.reserve(tp.sourceVectorRefs.size());
                    for (const auto& ref : tp.sourceVectorRefs) {
                        vRefs.push_back({ref.first, ref.second});
                    }
                    m_mw.m_viewport2D->setSelectedVectorRefs(vRefs);
                }
                break;
            }
        }
        if (!found) {
            m_mw.m_toolpathSettingsDock->resetToDefaults();
        }
    } else {
        m_mw.m_toolpathSettingsDock->resetToDefaults();
    }

    if (auto* tb = qobject_cast<DockTitleBarWidget*>(m_mw.m_toolpathSettingsDock->titleBarWidget())) {
        tb->setTitleText(MainWindow::tr("2D Edge Roundover / Moulding"));
    }

    int assistantW = m_mw.m_savedAssistantWidth > 120 ? m_mw.m_savedAssistantWidth : 260;
    int toolpathW = m_mw.m_savedToolpathWidth > 150 ? m_mw.m_savedToolpathWidth : 300;
    int totalLeftW = assistantW + toolpathW;

    int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
    int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;

    m_mw.m_toolpathSettingsDock->show();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int newCanvasW = std::max(100, curCanvasW - toolpathW);
        m_mw.m_workspaceSplitter->setSizes({totalLeftW, newCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, toolpathW});
    }

    m_mw.statusBar()->showMessage(editingToolpathId > 0
        ? MainWindow::tr("Editing 2D Edge Roundover / Moulding Toolpath (ID %1)...").arg(editingToolpathId)
        : MainWindow::tr("2D Edge Roundover / Moulding active. Select edge vectors and a roundover/form tool."), 4000);
}

void CamUiController::onToolpathPanelClosed() {
    if (!m_mw.m_toolpathSettingsDock) return;

    if (m_mw.m_toolpathSettingsDock->isVisible()) {
        int tw = m_mw.m_toolpathSettingsDock->width();
        if (tw >= 150) m_mw.m_savedToolpathWidth = tw;
    }
    if (m_mw.m_leftPrimaryTabs) {
        int aw = m_mw.m_leftPrimaryTabs->width();
        if (aw >= 120) m_mw.m_savedAssistantWidth = aw;
    }

    m_mw.m_toolpathSettingsDock->hide();

    if (m_mw.m_workspaceSplitter && m_mw.m_leftSplitter) {
        int assistantW = m_mw.m_savedAssistantWidth;
        int curCanvasW = m_mw.m_centralViewContainer ? m_mw.m_centralViewContainer->width() : 600;
        int rightW = m_mw.m_rightTabs ? m_mw.m_rightTabs->width() : m_mw.m_savedRightWidth;
        int restoredCanvasW = curCanvasW + m_mw.m_savedToolpathWidth;

        m_mw.m_workspaceSplitter->setSizes({assistantW, restoredCanvasW, rightW});
        m_mw.m_leftSplitter->setSizes({assistantW, 0});
    }
}

void CamUiController::onEditToolpath(int id) {
    for (const auto& tp : m_mw.m_document.toolpaths()) {
        if (tp.id == id) {
            if (tp.isLegacyReference) {
                m_mw.showLegacyToolpathInfoDialog(tp);
                return;
            }
            if (tp.strategy == cam::ToolpathStrategy::Pocket2D) {
                m_mw.showPocketToolpathPanel(id);
                return;
            } else if (tp.strategy == cam::ToolpathStrategy::VCarve) {
                m_mw.showVCarveToolpathPanel(id);
                return;
            } else if (tp.strategy == cam::ToolpathStrategy::Drilling) {
                m_mw.showDrillingToolpathPanel(id);
                return;
            } else if (tp.strategy == cam::ToolpathStrategy::Relief3D) {
                m_mw.showReliefToolpathPanel(id);
                return;
            } else if (tp.strategy == cam::ToolpathStrategy::ZLevelRoughing) {
                m_mw.showZLevelRoughingToolpathPanel(id);
                return;
            } else if (tp.strategy == cam::ToolpathStrategy::FeatureMachining) {
                m_mw.showFeatureMachiningToolpathPanel(id);
                return;
            } else if (tp.strategy == cam::ToolpathStrategy::Roundover2D) {
                m_mw.showRoundoverToolpathPanel(id);
                return;
            } else if (tp.strategy == cam::ToolpathStrategy::Halftone) {
                m_mw.onHalftoneRequested(true);
                if (m_mw.m_toolSettingsDock) {
                    m_mw.m_toolSettingsDock->loadFromHalftoneToolpath(tp);
                    m_mw.refreshHalftoneContext(m_mw.m_toolSettingsDock->halftoneConfig());
                }
                return;
            }
            break;
        }
    }
    m_mw.showProfileToolpathPanel(id);
}

QString CamUiController::getUniqueToolpathName(const QString& baseName, int excludeId) const {
    QString trimmed = baseName.trimmed();
    if (trimmed.isEmpty()) {
        trimmed = MainWindow::tr("Toolpath 1");
    }

    auto nameExists = [this, excludeId](const QString& candidate) -> bool {
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id != excludeId && QString::fromStdString(tp.name).trimmed().compare(candidate.trimmed(), Qt::CaseInsensitive) == 0) {
                return true;
            }
        }
        return false;
    };

    if (!nameExists(trimmed)) {
        return trimmed;
    }

    static QRegularExpression re(QStringLiteral(R"(^(.*?)\s*\((\d+)\)$)"));
    QRegularExpressionMatch match = re.match(trimmed);
    QString rootName = trimmed;
    int counter = 1;
    if (match.hasMatch()) {
        rootName = match.captured(1).trimmed();
        counter = match.captured(2).toInt() + 1;
    }

    while (true) {
        QString candidate = QStringLiteral("%1 (%2)").arg(rootName).arg(counter);
        if (!nameExists(candidate)) {
            return candidate;
        }
        ++counter;
    }
}

void CamUiController::onCalculateProfileToolpath(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Profile Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<core::Polyline> vectors = m_mw.m_viewport2D ? m_mw.m_viewport2D->getSelectedPolylines() : std::vector<core::Polyline>{};
    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    if (vectors.empty() && m_mw.m_viewport2D) {
        // Fallback: use active layer polylines
        const auto& layers = m_mw.m_viewport2D->layers();
        int activeIdx = m_mw.m_viewport2D->activeLayerIndex();
        if (activeIdx >= 0 && activeIdx < static_cast<int>(layers.size())) {
            vectors = layers[static_cast<size_t>(activeIdx)].polylines;
            srcRefs.reserve(vectors.size());
            for (size_t i = 0; i < vectors.size(); ++i) {
                srcRefs.emplace_back(static_cast<size_t>(activeIdx), i);
            }
        }
    }

    if (vectors.empty()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("Profile Toolpath"),
                             MainWindow::tr("Please select at least one vector or create vectors on the active layer before calculating a profile toolpath."));
        return;
    }

    m_mw.showProgress(MainWindow::tr("Calculating 2D Profile Toolpath..."), 20);

    auto points = cam::CamEngine::generateProfileToolpath(vectors, tool, params);
    if (points.empty()) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("Profile Toolpath"),
                             MainWindow::tr("No cutting toolpath could be generated for the specified vectors. Please verify vector closures, tool diameter, and cutting depths."));
        return;
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Outside Profile") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("Outside Profile").toStdString() : name.trimmed().toStdString();
    }

    std::string extraParamsJsonStr;
    nlohmann::json extraJ;
    {
        nlohmann::json profJ;
        profJ["side"] = (params.side == cam::ProfileSide::Inside) ? "inside"
                      : (params.side == cam::ProfileSide::Along) ? "along" : "outside";
        profJ["allowance"] = params.allowance;
        profJ["sharp_corners"] = params.sharpCorners;
        profJ["climb_cutting"] = params.climbCutting;
        extraJ["profile"] = profJ;
    }
    if (params.addLeadInOut) {
        nlohmann::json leadJ;
        leadJ["enabled"] = true;
        leadJ["in_only"] = params.leadInOnly;
        leadJ["distance"] = params.leadDistance;
        leadJ["overcut"] = params.leadOvercut;
        leadJ["is_linear"] = (params.leadType == cam::LeadType::Linear);
        leadJ["entry_angle"] = params.leadEntryAngle;
        leadJ["exit_angle"] = params.leadExitAngle;
        leadJ["ramp"] = params.leadRamp;
        leadJ["radius"] = params.leadRadius;
        leadJ["auto_placement"] = params.leadAutoPlacement;
        extraJ["lead_in_out"] = leadJ;
    }
    if (params.addRamping || params.ramp.enabled) {
        nlohmann::json rampJ;
        rampJ["enabled"] = true;
        std::string typeStr = "zigzag";
        if (params.ramp.type == cam::RampType::Spiral) typeStr = "spiral";
        else if (params.ramp.type == cam::RampType::Smooth) typeStr = "smooth";
        rampJ["type"] = typeStr;
        rampJ["max_angle"] = params.ramp.maxAngle;
        rampJ["use_max_angle"] = params.ramp.useMaxAngle;
        rampJ["max_length"] = params.ramp.maxLength;
        rampJ["use_max_length"] = params.ramp.useMaxLength;
        rampJ["min_length"] = params.ramp.minLength;
        rampJ["use_min_length"] = params.ramp.useMinLength;
        rampJ["start_height"] = params.ramp.startHeight;
        rampJ["use_start_height"] = params.ramp.useStartHeight;
        extraJ["ramping"] = rampJ;
    }
    if (params.addHoldingTabs) {
        nlohmann::json tabJ;
        tabJ["enabled"] = true;
        tabJ["width"] = params.tabWidth;
        tabJ["thickness"] = params.tabThickness;
        tabJ["count"] = params.tabCount;
        tabJ["is_3d"] = params.tabIs3D;
        extraJ["holding_tabs"] = tabJ;
    }
    {
        nlohmann::json sJ;
        std::string modeStr = "optimise";
        switch (params.sequence.mode) {
            case cam::CutSequenceMode::TextOrder: modeStr = "text_order"; break;
            case cam::CutSequenceMode::LeftToRight: modeStr = "left_to_right"; break;
            case cam::CutSequenceMode::RightToLeft: modeStr = "right_to_left"; break;
            case cam::CutSequenceMode::BottomToTop: modeStr = "bottom_to_top"; break;
            case cam::CutSequenceMode::TopToBottom: modeStr = "top_to_bottom"; break;
            case cam::CutSequenceMode::SpiralOut: modeStr = "spiral_out"; break;
            case cam::CutSequenceMode::SpiralIn: modeStr = "spiral_in"; break;
            case cam::CutSequenceMode::Manual: modeStr = "manual"; break;
            default: modeStr = "optimise"; break;
        }
        sJ["mode"] = modeStr;
        sJ["lock_start_points"] = params.sequence.lockStartPoints;
        extraJ["sequence"] = sJ;
    }
    if (!extraJ.empty()) {
        extraParamsJsonStr = extraJ.dump();
    }

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.tool = tool;
                tp.startDepth = params.startDepth;
                tp.targetDepth = params.targetDepth;
                tp.safeZ = params.safeZ;
                tp.stepdown = tool.stepdown;
                tp.stepover = tool.stepover;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = tp.stepover;
                tp.tool.feedRate = tp.feedRate;
                tp.tool.plungeRate = tp.plungeRate;
                tp.tool.spindleSpeed = tp.spindleSpeed;
                tp.tool.toolNumber = params.toolNumber;
                tp.isCalculated = true;
                tp.isOutdated = false;
                tp.visible = true;
                tp.visible2dCenter = true;
                tp.visible3d = true;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.hasFinalPass = params.hasFinalPass;
                tp.finalPassThickness = params.finalPassThickness;
                tp.finalPassAllowance = params.finalPassAllowance;
                tp.finalPassFeedRate = params.finalPassFeedRate;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points = std::move(points);
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromToolpath(tp);
                }
                break;
            }
        }
        if (!found) {
            m_mw.hideProgress();
            return;
        }
    } else {
        cam::Toolpath tp;
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::Profile2D;
        tp.visible = true;
        tp.visible2dCenter = true;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#750000";
        tp.tool = tool;
        tp.startDepth = params.startDepth;
        tp.targetDepth = params.targetDepth;
        tp.safeZ = params.safeZ;
        tp.stepdown = tool.stepdown;
        tp.stepover = tool.stepover;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = tp.stepover;
        tp.tool.feedRate = tp.feedRate;
        tp.tool.plungeRate = tp.plungeRate;
        tp.tool.spindleSpeed = tp.spindleSpeed;
        tp.tool.toolNumber = params.toolNumber;
        tp.isCalculated = true;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.hasFinalPass = params.hasFinalPass;
        tp.finalPassThickness = params.finalPassThickness;
        tp.finalPassAllowance = params.finalPassAllowance;
        tp.finalPassFeedRate = params.finalPassFeedRate;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points = std::move(points);

        m_mw.m_document.addToolpath(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.hideProgress(MainWindow::tr("2D Profile Toolpath calculated successfully."));
    m_mw.statusBar()->showMessage(MainWindow::tr("Profile toolpath '%1' calculated successfully.")
        .arg(name), 5000);
}

void CamUiController::onCalculateLaterProfileToolpath(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Later"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        } else {
            const auto& layers = m_mw.m_viewport2D->layers();
            int activeIdx = m_mw.m_viewport2D->activeLayerIndex();
            if (activeIdx >= 0 && activeIdx < static_cast<int>(layers.size())) {
                const auto polyCount = layers[static_cast<size_t>(activeIdx)].polylines.size();
                srcRefs.reserve(polyCount);
                for (size_t i = 0; i < polyCount; ++i) {
                    srcRefs.emplace_back(static_cast<size_t>(activeIdx), i);
                }
            }
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Outside Profile") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("Outside Profile").toStdString() : name.trimmed().toStdString();
    }

    std::string extraParamsJsonStr;
    nlohmann::json extraJ;
    {
        nlohmann::json profJ;
        profJ["side"] = (params.side == cam::ProfileSide::Inside) ? "inside"
                      : (params.side == cam::ProfileSide::Along) ? "along" : "outside";
        profJ["allowance"] = params.allowance;
        profJ["sharp_corners"] = params.sharpCorners;
        profJ["climb_cutting"] = params.climbCutting;
        extraJ["profile"] = profJ;
    }
    if (params.addLeadInOut) {
        nlohmann::json leadJ;
        leadJ["enabled"] = true;
        leadJ["in_only"] = params.leadInOnly;
        leadJ["distance"] = params.leadDistance;
        leadJ["overcut"] = params.leadOvercut;
        leadJ["is_linear"] = (params.leadType == cam::LeadType::Linear);
        leadJ["entry_angle"] = params.leadEntryAngle;
        leadJ["exit_angle"] = params.leadExitAngle;
        leadJ["ramp"] = params.leadRamp;
        leadJ["radius"] = params.leadRadius;
        leadJ["auto_placement"] = params.leadAutoPlacement;
        extraJ["lead_in_out"] = leadJ;
    }
    if (params.addRamping || params.ramp.enabled) {
        nlohmann::json rampJ;
        rampJ["enabled"] = true;
        std::string typeStr = "zigzag";
        if (params.ramp.type == cam::RampType::Spiral) typeStr = "spiral";
        else if (params.ramp.type == cam::RampType::Smooth) typeStr = "smooth";
        rampJ["type"] = typeStr;
        rampJ["max_angle"] = params.ramp.maxAngle;
        rampJ["use_max_angle"] = params.ramp.useMaxAngle;
        rampJ["max_length"] = params.ramp.maxLength;
        rampJ["use_max_length"] = params.ramp.useMaxLength;
        rampJ["min_length"] = params.ramp.minLength;
        rampJ["use_min_length"] = params.ramp.useMinLength;
        rampJ["start_height"] = params.ramp.startHeight;
        rampJ["use_start_height"] = params.ramp.useStartHeight;
        extraJ["ramping"] = rampJ;
    }
    if (params.addHoldingTabs) {
        nlohmann::json tabJ;
        tabJ["enabled"] = true;
        tabJ["width"] = params.tabWidth;
        tabJ["thickness"] = params.tabThickness;
        tabJ["count"] = params.tabCount;
        tabJ["is_3d"] = params.tabIs3D;
        extraJ["holding_tabs"] = tabJ;
    }
    {
        nlohmann::json sJ;
        std::string modeStr = "optimise";
        switch (params.sequence.mode) {
            case cam::CutSequenceMode::TextOrder: modeStr = "text_order"; break;
            case cam::CutSequenceMode::LeftToRight: modeStr = "left_to_right"; break;
            case cam::CutSequenceMode::RightToLeft: modeStr = "right_to_left"; break;
            case cam::CutSequenceMode::BottomToTop: modeStr = "bottom_to_top"; break;
            case cam::CutSequenceMode::TopToBottom: modeStr = "top_to_bottom"; break;
            case cam::CutSequenceMode::SpiralOut: modeStr = "spiral_out"; break;
            case cam::CutSequenceMode::SpiralIn: modeStr = "spiral_in"; break;
            case cam::CutSequenceMode::Manual: modeStr = "manual"; break;
            default: modeStr = "optimise"; break;
        }
        sJ["mode"] = modeStr;
        sJ["lock_start_points"] = params.sequence.lockStartPoints;
        extraJ["sequence"] = sJ;
    }
    if (!extraJ.empty()) {
        extraParamsJsonStr = extraJ.dump();
    }

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.tool = tool;
                tp.startDepth = params.startDepth;
                tp.targetDepth = params.targetDepth;
                tp.safeZ = params.safeZ;
                tp.stepdown = tool.stepdown;
                tp.stepover = tool.stepover;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = tp.stepover;
                tp.tool.feedRate = tp.feedRate;
                tp.tool.plungeRate = tp.plungeRate;
                tp.tool.spindleSpeed = tp.spindleSpeed;
                tp.tool.toolNumber = params.toolNumber;
                tp.isCalculated = false;
                tp.isOutdated = false;
                tp.visible = true;
                tp.visible2dCenter = true;
                tp.visible3d = true;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.hasFinalPass = params.hasFinalPass;
                tp.finalPassThickness = params.finalPassThickness;
                tp.finalPassAllowance = params.finalPassAllowance;
                tp.finalPassFeedRate = params.finalPassFeedRate;
                tp.extraParamsJson = extraParamsJsonStr;
                if (!srcRefs.empty()) {
                    tp.sourceVectorRefs = srcRefs;
                }
                tp.points.clear();
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromToolpath(tp);
                }
                break;
            }
        }
        if (!found) return;
    } else {
        cam::Toolpath tp;
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::Profile2D;
        tp.visible = true;
        tp.visible2dCenter = true;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#750000";
        tp.tool = tool;
        tp.startDepth = params.startDepth;
        tp.targetDepth = params.targetDepth;
        tp.safeZ = params.safeZ;
        tp.stepdown = tool.stepdown;
        tp.stepover = tool.stepover;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = tp.stepover;
        tp.tool.feedRate = tp.feedRate;
        tp.tool.plungeRate = tp.plungeRate;
        tp.tool.spindleSpeed = tp.spindleSpeed;
        tp.tool.toolNumber = params.toolNumber;
        tp.isCalculated = false;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.hasFinalPass = params.hasFinalPass;
        tp.finalPassThickness = params.finalPassThickness;
        tp.finalPassAllowance = params.finalPassAllowance;
        tp.finalPassFeedRate = params.finalPassFeedRate;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points.clear();

        m_mw.m_document.addToolpath(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("Toolpath '%1' saved for later calculation.").arg(name), 4000);
}

void CamUiController::onCalculatePocketToolpath(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Pocket Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<core::Polyline> vectors = m_mw.m_viewport2D ? m_mw.m_viewport2D->getSelectedPolylines() : std::vector<core::Polyline>{};
    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    if (vectors.empty() && m_mw.m_viewport2D) {
        const auto& layers = m_mw.m_viewport2D->layers();
        int activeIdx = m_mw.m_viewport2D->activeLayerIndex();
        if (activeIdx >= 0 && activeIdx < static_cast<int>(layers.size())) {
            vectors = layers[static_cast<size_t>(activeIdx)].polylines;
            srcRefs.reserve(vectors.size());
            for (size_t i = 0; i < vectors.size(); ++i) {
                srcRefs.emplace_back(static_cast<size_t>(activeIdx), i);
            }
        }
    }

    if (vectors.empty()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("Pocket Toolpath"),
                             MainWindow::tr("Please select at least one closed vector or create vectors on the active layer before calculating a pocket toolpath."));
        return;
    }

    m_mw.showProgress(MainWindow::tr("Calculating 2D Pocket Toolpath..."), 20);

    std::vector<core::Polyline> emptyIslands;
    auto points = cam::CamEngine::generatePocketToolpath(vectors, emptyIslands, tool, params);
    if (points.empty()) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("Pocket Toolpath"),
                             MainWindow::tr("No pocket clearing toolpath could be generated. Please verify vector closures, tool diameter, and cutting depths."));
        return;
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("2D Pocket 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("2D Pocket 1").toStdString() : name.trimmed().toStdString();
    }

    std::string extraParamsJsonStr;
    nlohmann::json extraJ;
    nlohmann::json pJ;
    std::string stratStr = "offset";
    if (params.strategy == cam::PocketStrategy::Raster) stratStr = "raster";
    else if (params.strategy == cam::PocketStrategy::AdaptiveOffset) stratStr = "adaptive_offset";
    else if (params.strategy == cam::PocketStrategy::Spiral) stratStr = "spiral";
    pJ["strategy"] = stratStr;
    pJ["direction"] = (params.direction == cam::PocketDirection::Conventional) ? "conventional" : "climb";
    pJ["start_point"] = (params.startPoint == cam::PocketStartPoint::Outside) ? "outside" : "inside";
    pJ["raster_angle"] = params.rasterAngle;
    pJ["profile_pass"] = params.profilePass;
    pJ["stay_down"] = params.stayDown;
    pJ["max_stay_down_distance"] = params.maxStayDownDistance;
    pJ["helical_ramp_angle"] = params.helicalRampAngle;
    pJ["helical_ramp_radius"] = params.helicalRampRadius;
    pJ["helical_plunge_feed"] = params.helicalPlungeFeedRate;
    pJ["profile_pass_custom_feed"] = params.profilePassCustomFeed;
    pJ["profile_pass_feed_rate"] = params.profilePassFeedRate;
    pJ["allowance"] = params.allowance;
    pJ["tolerance"] = params.tolerance;
    extraJ["pocket"] = pJ;

    if (params.addRamping || params.ramp.enabled) {
        nlohmann::json rampJ;
        rampJ["enabled"] = true;
        std::string typeStr = "zigzag";
        if (params.ramp.type == cam::RampType::Spiral) typeStr = "spiral";
        else if (params.ramp.type == cam::RampType::Smooth) typeStr = "smooth";
        rampJ["type"] = typeStr;
        rampJ["max_angle"] = params.ramp.maxAngle;
        rampJ["use_max_angle"] = params.ramp.useMaxAngle;
        rampJ["max_length"] = params.ramp.maxLength;
        rampJ["use_max_length"] = params.ramp.useMaxLength;
        rampJ["min_length"] = params.ramp.minLength;
        rampJ["use_min_length"] = params.ramp.useMinLength;
        rampJ["start_height"] = params.ramp.startHeight;
        rampJ["use_start_height"] = params.ramp.useStartHeight;
        rampJ["feed_rate"] = params.helicalPlungeFeedRate;
        extraJ["ramping"] = rampJ;
    }
    extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::Pocket2D;
                tp.tool = tool;
                tp.startDepth = params.startDepth;
                tp.targetDepth = params.targetDepth;
                tp.safeZ = params.safeZ;
                tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
                tp.stepover = params.stepoverDistance > 0 ? params.stepoverDistance : tool.stepover;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = tp.stepover;
                tp.tool.feedRate = tp.feedRate;
                tp.tool.plungeRate = tp.plungeRate;
                tp.tool.spindleSpeed = tp.spindleSpeed;
                tp.tool.toolNumber = params.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points = points;
                tp.isCalculated = true;
                tp.isOutdated = false;
                tp.visible = true;
                tp.visible2dCenter = true;
                tp.visible3d = true;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromPocketToolpath(tp);
                }
                break;
            }
        }
        if (!found) {
            cam::Toolpath tp;
            tp.id = m_mw.m_document.nextToolpathId();
            tp.name = tpName;
            tp.strategy = cam::ToolpathStrategy::Pocket2D;
            tp.tool = tool;
            tp.startDepth = params.startDepth;
            tp.targetDepth = params.targetDepth;
            tp.safeZ = params.safeZ;
            tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
            tp.stepover = params.stepoverDistance > 0 ? params.stepoverDistance : tool.stepover;
            tp.feedRate = params.feedRate;
            tp.plungeRate = params.plungeRate;
            tp.spindleSpeed = params.spindleSpeed;
            tp.tolerance = params.tolerance;
            tp.tool.stepdown = tp.stepdown;
            tp.tool.stepover = tp.stepover;
            tp.tool.feedRate = tp.feedRate;
            tp.tool.plungeRate = tp.plungeRate;
            tp.tool.spindleSpeed = tp.spindleSpeed;
            tp.tool.toolNumber = params.toolNumber;
            tp.homeX = params.homeX;
            tp.homeY = params.homeY;
            tp.homeZ = params.homeZ;
            tp.extraParamsJson = extraParamsJsonStr;
            tp.sourceVectorRefs = srcRefs;
            tp.points = points;
            tp.isCalculated = true;
            tp.visible = true;
            tp.visible2dCenter = true;
            tp.visible3d = true;
            m_mw.m_document.toolpaths().push_back(tp);
            if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
                m_mw.m_toolpathSettingsDock->loadFromPocketToolpath(m_mw.m_document.toolpaths().back());
            }
        }
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::Pocket2D;
        tp.tool = tool;
        tp.startDepth = params.startDepth;
        tp.targetDepth = params.targetDepth;
        tp.safeZ = params.safeZ;
        tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
        tp.stepover = params.stepoverDistance > 0 ? params.stepoverDistance : tool.stepover;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = tp.stepover;
        tp.tool.feedRate = tp.feedRate;
        tp.tool.plungeRate = tp.plungeRate;
        tp.tool.spindleSpeed = tp.spindleSpeed;
        tp.tool.toolNumber = params.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points = points;
        tp.isCalculated = true;
        tp.visible = true;
        tp.visible2dCenter = true;
        tp.visible3d = true;
        m_mw.m_document.toolpaths().push_back(tp);
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromPocketToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    m_mw.hideProgress();

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("Pocket toolpath '%1' calculated successfully (%2 moves generated).")
        .arg(QString::fromStdString(tpName))
        .arg(points.size()), 5000);
}

void CamUiController::onCalculateLaterPocketToolpath(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Later Pocket Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("2D Pocket 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("2D Pocket 1").toStdString() : name.trimmed().toStdString();
    }

    std::string extraParamsJsonStr;
    nlohmann::json extraJ;
    nlohmann::json pJ;
    std::string stratStr = "offset";
    if (params.strategy == cam::PocketStrategy::Raster) stratStr = "raster";
    else if (params.strategy == cam::PocketStrategy::AdaptiveOffset) stratStr = "adaptive_offset";
    else if (params.strategy == cam::PocketStrategy::Spiral) stratStr = "spiral";
    pJ["strategy"] = stratStr;
    pJ["direction"] = (params.direction == cam::PocketDirection::Conventional) ? "conventional" : "climb";
    pJ["start_point"] = (params.startPoint == cam::PocketStartPoint::Outside) ? "outside" : "inside";
    pJ["raster_angle"] = params.rasterAngle;
    pJ["profile_pass"] = params.profilePass;
    pJ["stay_down"] = params.stayDown;
    pJ["max_stay_down_distance"] = params.maxStayDownDistance;
    pJ["helical_ramp_angle"] = params.helicalRampAngle;
    pJ["helical_ramp_radius"] = params.helicalRampRadius;
    pJ["helical_plunge_feed"] = params.helicalPlungeFeedRate;
    pJ["profile_pass_custom_feed"] = params.profilePassCustomFeed;
    pJ["profile_pass_feed_rate"] = params.profilePassFeedRate;
    pJ["allowance"] = params.allowance;
    pJ["tolerance"] = params.tolerance;
    extraJ["pocket"] = pJ;

    if (params.addRamping || params.ramp.enabled) {
        nlohmann::json rampJ;
        rampJ["enabled"] = true;
        std::string typeStr = "zigzag";
        if (params.ramp.type == cam::RampType::Spiral) typeStr = "spiral";
        else if (params.ramp.type == cam::RampType::Smooth) typeStr = "smooth";
        rampJ["type"] = typeStr;
        rampJ["max_angle"] = params.ramp.maxAngle;
        rampJ["use_max_angle"] = params.ramp.useMaxAngle;
        rampJ["max_length"] = params.ramp.maxLength;
        rampJ["use_max_length"] = params.ramp.useMaxLength;
        rampJ["min_length"] = params.ramp.minLength;
        rampJ["use_min_length"] = params.ramp.useMinLength;
        rampJ["start_height"] = params.ramp.startHeight;
        rampJ["use_start_height"] = params.ramp.useStartHeight;
        extraJ["ramping"] = rampJ;
    }
    extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::Pocket2D;
                tp.tool = tool;
                tp.startDepth = params.startDepth;
                tp.targetDepth = params.targetDepth;
                tp.safeZ = params.safeZ;
                tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
                tp.stepover = params.stepoverDistance > 0 ? params.stepoverDistance : tool.stepover;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = tp.stepover;
                tp.tool.feedRate = tp.feedRate;
                tp.tool.plungeRate = tp.plungeRate;
                tp.tool.spindleSpeed = tp.spindleSpeed;
                tp.tool.toolNumber = params.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points.clear();
                tp.isCalculated = false;
                tp.isOutdated = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromPocketToolpath(tp);
                }
                break;
            }
        }
        if (!found) {
            cam::Toolpath tp;
            tp.id = m_mw.m_document.nextToolpathId();
            tp.name = tpName;
            tp.strategy = cam::ToolpathStrategy::Pocket2D;
            tp.tool = tool;
            tp.startDepth = params.startDepth;
            tp.targetDepth = params.targetDepth;
            tp.safeZ = params.safeZ;
            tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
            tp.stepover = params.stepoverDistance > 0 ? params.stepoverDistance : tool.stepover;
            tp.feedRate = params.feedRate;
            tp.plungeRate = params.plungeRate;
            tp.spindleSpeed = params.spindleSpeed;
            tp.tolerance = params.tolerance;
            tp.tool.stepdown = tp.stepdown;
            tp.tool.stepover = tp.stepover;
            tp.tool.feedRate = tp.feedRate;
            tp.tool.plungeRate = tp.plungeRate;
            tp.tool.spindleSpeed = tp.spindleSpeed;
            tp.tool.toolNumber = params.toolNumber;
            tp.homeX = params.homeX;
            tp.homeY = params.homeY;
            tp.homeZ = params.homeZ;
            tp.extraParamsJson = extraParamsJsonStr;
            tp.sourceVectorRefs = srcRefs;
            tp.points.clear();
            tp.isCalculated = false;
            m_mw.m_document.toolpaths().push_back(tp);
            if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
                m_mw.m_toolpathSettingsDock->loadFromPocketToolpath(m_mw.m_document.toolpaths().back());
            }
        }
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::Pocket2D;
        tp.tool = tool;
        tp.startDepth = params.startDepth;
        tp.targetDepth = params.targetDepth;
        tp.safeZ = params.safeZ;
        tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
        tp.stepover = params.stepoverDistance > 0 ? params.stepoverDistance : tool.stepover;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = tp.stepover;
        tp.tool.feedRate = tp.feedRate;
        tp.tool.plungeRate = tp.plungeRate;
        tp.tool.spindleSpeed = tp.spindleSpeed;
        tp.tool.toolNumber = params.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points.clear();
        tp.isCalculated = false;
        m_mw.m_document.toolpaths().push_back(tp);
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromPocketToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("Pocket toolpath '%1' saved for later calculation.").arg(name), 4000);
}

void CamUiController::onRefreshVCarveWidthDepth() {
    if (!m_mw.m_toolpathSettingsDock || !m_mw.m_viewport2D) return;
    std::vector<core::Polyline> vectors = m_mw.m_viewport2D->getSelectedPolylines();
    if (vectors.empty()) {
        const auto& layers = m_mw.m_viewport2D->layers();
        int activeIdx = m_mw.m_viewport2D->activeLayerIndex();
        if (activeIdx >= 0 && activeIdx < static_cast<int>(layers.size())) {
            vectors = layers[static_cast<size_t>(activeIdx)].polylines;
        }
    }
    if (vectors.empty()) {
        m_mw.m_toolpathSettingsDock->setVCarveWidthAndDepth(0.0, 0.0);
        return;
    }

    const auto tool = m_mw.m_toolpathSettingsDock->currentTool();
    double maxWidth = cam::CamEngine::calculateMaxInscribedWidth(vectors);
    double maxDepth = 0.0;
    if (tool.vAngle > 0.0) {
        maxDepth = cam::CamEngine::calculateVCarveMaxDepth(maxWidth, tool.vAngle);
    }
    m_mw.m_toolpathSettingsDock->setVCarveWidthAndDepth(maxWidth, maxDepth);
}

void CamUiController::onCalculateVCarveToolpath(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate V-Bit Carve Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    // Material thickness check (CAD/CAM safety check)
    if (m_mw.m_document.stock().thickness <= 0.0) {
        auto ans = QMessageBox::question(
            &m_mw,
            MainWindow::tr("Material Setup Required"),
            MainWindow::tr("Material thickness has not been defined.\nYou must set up the material block before calculating V-Bit toolpaths.\n\nWould you like to open Material Setup now?"),
            QMessageBox::Yes | QMessageBox::No
        );
        if (ans == QMessageBox::Yes) {
            m_mw.onMaterialSetupRequested();
        }
        if (m_mw.m_document.stock().thickness <= 0.0) {
            return;
        }
    }

    std::vector<core::Polyline> vectors = m_mw.m_viewport2D ? m_mw.m_viewport2D->getSelectedPolylines() : std::vector<core::Polyline>{};
    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    if (vectors.empty() && m_mw.m_viewport2D) {
        const auto& layers = m_mw.m_viewport2D->layers();
        int activeIdx = m_mw.m_viewport2D->activeLayerIndex();
        if (activeIdx >= 0 && activeIdx < static_cast<int>(layers.size())) {
            vectors = layers[static_cast<size_t>(activeIdx)].polylines;
            srcRefs.reserve(vectors.size());
            for (size_t i = 0; i < vectors.size(); ++i) {
                srcRefs.emplace_back(static_cast<size_t>(activeIdx), i);
            }
        }
    }

    if (vectors.empty()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("V-Bit Carving Toolpath"),
                             MainWindow::tr("Please select at least one closed vector or create vectors on the active layer before calculating a V-Bit Carving toolpath."));
        return;
    }

    m_mw.showProgress(MainWindow::tr("Calculating 3D V-Bit Carve Toolpath..."), 20);

    auto points = cam::CamEngine::generateVCarveToolpath(vectors, tool, params);
    if (points.empty()) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("V-Bit Carving Toolpath"),
                             MainWindow::tr("No V-Carve toolpath could be generated for the specified vectors. Please verify vector closures, tool diameter, and cutting depths."));
        return;
    }

    // Check material penetration warning
    double deepestZ = 0.0;
    for (const auto& pt : points) {
        if (pt.z < deepestZ) deepestZ = pt.z;
    }
    if (std::abs(deepestZ) > m_mw.m_document.stock().thickness + 1e-3) {
        auto ans = QMessageBox::warning(
            &m_mw,
            MainWindow::tr("Material Penetration Warning"),
            MainWindow::tr("The maximum cut depth (%1 mm) penetrates completely through the material thickness (%2 mm)!\n\nDo you want to continue?")
                .arg(std::abs(deepestZ), 0, 'f', 2)
                .arg(m_mw.m_document.stock().thickness, 0, 'f', 2),
            QMessageBox::Yes | QMessageBox::No
        );
        if (ans != QMessageBox::Yes) {
            m_mw.hideProgress();
            return;
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("V-Bit Carve 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("V-Bit Carve 1").toStdString() : name.trimmed().toStdString();
    }

    nlohmann::json extraJ;
    nlohmann::json vJ;
    vJ["limit_max_depth"] = params.limitMaxDepth;
    vJ["max_depth"] = params.maxDepth;
    vJ["profile_pass"] = params.profilePass;

    nlohmann::json sJ;
    std::string modeStr = "optimise";
    switch (params.sequence.mode) {
        case cam::CutSequenceMode::TextOrder: modeStr = "text_order"; break;
        case cam::CutSequenceMode::LeftToRight: modeStr = "left_to_right"; break;
        case cam::CutSequenceMode::RightToLeft: modeStr = "right_to_left"; break;
        case cam::CutSequenceMode::BottomToTop: modeStr = "bottom_to_top"; break;
        case cam::CutSequenceMode::TopToBottom: modeStr = "top_to_bottom"; break;
        case cam::CutSequenceMode::SpiralOut: modeStr = "spiral_out"; break;
        case cam::CutSequenceMode::SpiralIn: modeStr = "spiral_in"; break;
        case cam::CutSequenceMode::Manual: modeStr = "manual"; break;
        default: modeStr = "optimise"; break;
    }
    sJ["mode"] = modeStr;
    sJ["lock_start_points"] = params.sequence.lockStartPoints;
    vJ["sequence"] = sJ;
    extraJ["vcarve"] = vJ;
    extraJ["sequence"] = sJ;
    std::string extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::VCarve;
                tp.tool = tool;
                tp.startDepth = params.startDepth;
                tp.targetDepth = deepestZ;
                tp.safeZ = params.safeZ;
                tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
                tp.stepover = params.stepover > 0 ? params.stepover : tool.stepover;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = tp.stepover;
                tp.tool.feedRate = tp.feedRate;
                tp.tool.plungeRate = tp.plungeRate;
                tp.tool.spindleSpeed = tp.spindleSpeed;
                tp.tool.toolNumber = params.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points = points;
                tp.isCalculated = true;
                tp.isOutdated = false;
                tp.visible = true;
                tp.visible2dCenter = true;
                tp.visible3d = true;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromVCarveToolpath(tp);
                }
                break;
            }
        }
        if (!found) {
            m_mw.hideProgress();
            return;
        }
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::VCarve;
        tp.tool = tool;
        tp.startDepth = params.startDepth;
        tp.targetDepth = deepestZ;
        tp.safeZ = params.safeZ;
        tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
        tp.stepover = params.stepover > 0 ? params.stepover : tool.stepover;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = tp.stepover;
        tp.tool.feedRate = tp.feedRate;
        tp.tool.plungeRate = tp.plungeRate;
        tp.tool.spindleSpeed = tp.spindleSpeed;
        tp.tool.toolNumber = params.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points = points;
        tp.isCalculated = true;
        tp.visible = true;
        tp.visible2dCenter = true;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#9c27b0";

        m_mw.m_document.toolpaths().push_back(tp);
        if (m_mw.m_toolpathSettingsDock) {
            m_mw.m_toolpathSettingsDock->loadFromVCarveToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    m_mw.hideProgress();

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.onRefreshVCarveWidthDepth();

    m_mw.statusBar()->showMessage(MainWindow::tr("V-Bit Carving toolpath '%1' calculated successfully (%2 moves generated, deepest Z: %3 mm).")
        .arg(QString::fromStdString(tpName))
        .arg(points.size())
        .arg(deepestZ, 0, 'f', 2), 5000);
}

void CamUiController::onCalculateLaterVCarveToolpath(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Later V-Bit Carve Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("V-Bit Carve 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("V-Bit Carve 1").toStdString() : name.trimmed().toStdString();
    }

    nlohmann::json extraJ;
    nlohmann::json vJ;
    vJ["limit_max_depth"] = params.limitMaxDepth;
    vJ["max_depth"] = params.maxDepth;

    nlohmann::json sJ;
    std::string modeStr = "optimise";
    switch (params.sequence.mode) {
        case cam::CutSequenceMode::TextOrder: modeStr = "text_order"; break;
        case cam::CutSequenceMode::LeftToRight: modeStr = "left_to_right"; break;
        case cam::CutSequenceMode::RightToLeft: modeStr = "right_to_left"; break;
        case cam::CutSequenceMode::BottomToTop: modeStr = "bottom_to_top"; break;
        case cam::CutSequenceMode::TopToBottom: modeStr = "top_to_bottom"; break;
        case cam::CutSequenceMode::SpiralOut: modeStr = "spiral_out"; break;
        case cam::CutSequenceMode::SpiralIn: modeStr = "spiral_in"; break;
        case cam::CutSequenceMode::Manual: modeStr = "manual"; break;
        default: modeStr = "optimise"; break;
    }
    sJ["mode"] = modeStr;
    sJ["lock_start_points"] = params.sequence.lockStartPoints;
    vJ["sequence"] = sJ;
    extraJ["vcarve"] = vJ;
    extraJ["sequence"] = sJ;
    std::string extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::VCarve;
                tp.tool = tool;
                tp.startDepth = params.startDepth;
                tp.targetDepth = -params.maxDepth;
                tp.safeZ = params.safeZ;
                tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
                tp.stepover = params.stepover > 0 ? params.stepover : tool.stepover;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = tp.stepover;
                tp.tool.feedRate = tp.feedRate;
                tp.tool.plungeRate = tp.plungeRate;
                tp.tool.spindleSpeed = tp.spindleSpeed;
                tp.tool.toolNumber = params.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points.clear();
                tp.isCalculated = false;
                tp.isOutdated = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromVCarveToolpath(tp);
                }
                break;
            }
        }
        if (!found) return;
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::VCarve;
        tp.tool = tool;
        tp.startDepth = params.startDepth;
        tp.targetDepth = -params.maxDepth;
        tp.safeZ = params.safeZ;
        tp.stepdown = params.stepdown > 0 ? params.stepdown : tool.stepdown;
        tp.stepover = params.stepover > 0 ? params.stepover : tool.stepover;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = tp.stepover;
        tp.tool.feedRate = tp.feedRate;
        tp.tool.plungeRate = tp.plungeRate;
        tp.tool.spindleSpeed = tp.spindleSpeed;
        tp.tool.toolNumber = params.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points.clear();
        tp.isCalculated = false;
        tp.visible = true;
        tp.visible2dCenter = true;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#9c27b0";
        m_mw.m_document.toolpaths().push_back(tp);
        if (m_mw.m_toolpathSettingsDock) {
            m_mw.m_toolpathSettingsDock->loadFromVCarveToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("V-Bit Carve toolpath '%1' saved for later calculation.").arg(name), 4000);
}

void CamUiController::onCalculateDrillingToolpath(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Drilling Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    // Material thickness check (CAD/CAM safety check)
    if (m_mw.m_document.stock().thickness <= 0.0) {
        auto ans = QMessageBox::question(
            &m_mw,
            MainWindow::tr("Material Setup Required"),
            MainWindow::tr("Material thickness has not been defined.\nYou must set up the material block before calculating toolpaths.\n\nWould you like to open Material Setup now?"),
            QMessageBox::Yes | QMessageBox::No
        );
        if (ans == QMessageBox::Yes) {
            m_mw.onMaterialSetupRequested();
        }
        if (m_mw.m_document.stock().thickness <= 0.0) {
            return;
        }
    }

    std::vector<core::Polyline> vectors = m_mw.m_viewport2D ? m_mw.m_viewport2D->getSelectedPolylines() : std::vector<core::Polyline>{};
    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    if (vectors.empty() && m_mw.m_viewport2D && params.centreMode != cam::DrillCentreMode::ToolpathPlunges) {
        const auto& layers = m_mw.m_viewport2D->layers();
        int activeIdx = m_mw.m_viewport2D->activeLayerIndex();
        if (activeIdx >= 0 && activeIdx < static_cast<int>(layers.size())) {
            vectors = layers[static_cast<size_t>(activeIdx)].polylines;
            srcRefs.reserve(vectors.size());
            for (size_t i = 0; i < vectors.size(); ++i) {
                srcRefs.emplace_back(static_cast<size_t>(activeIdx), i);
            }
        }
    }

    std::vector<postp::ToolpathPoint> refPlungePoints;
    if (params.centreMode == cam::DrillCentreMode::ToolpathPlunges) {
        for (const auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.isCalculated && !tp.points.empty()) {
                refPlungePoints.insert(refPlungePoints.end(), tp.points.begin(), tp.points.end());
            }
        }
        if (refPlungePoints.empty()) {
            QMessageBox::warning(&m_mw, MainWindow::tr("Drilling Toolpath"),
                                 MainWindow::tr("No reference toolpaths with plunge points found in the project. Please calculate a toolpath first or choose another Drill Centre mode."));
            return;
        }
    } else {
        if (vectors.empty()) {
            QMessageBox::warning(&m_mw, MainWindow::tr("Drilling Toolpath"),
                                 MainWindow::tr("Please select vector(s) or create vectors on the active layer before calculating a drilling toolpath."));
            return;
        }
    }

    m_mw.showProgress(MainWindow::tr("Calculating 2D Drilling Toolpath..."), 25);

    auto points = cam::CamEngine::generateDrillingToolpath(vectors, tool, params, refPlungePoints);
    if (points.empty()) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("Drilling Toolpath"),
                             MainWindow::tr("No drilling targets could be matched with the selected mode and parameters. Please check your vector selection, tolerance, or mode."));
        return;
    }

    // Check material penetration warning
    double deepestZ = 0.0;
    for (const auto& pt : points) {
        if (pt.z < deepestZ) deepestZ = pt.z;
    }
    if (std::abs(deepestZ) > m_mw.m_document.stock().thickness + 1e-3) {
        auto ans = QMessageBox::warning(
            &m_mw,
            MainWindow::tr("Material Penetration Warning"),
            MainWindow::tr("The drilling depth (%1 mm) penetrates completely through the material thickness (%2 mm)!\n\nDo you want to continue?")
                .arg(std::abs(deepestZ), 0, 'f', 2)
                .arg(m_mw.m_document.stock().thickness, 0, 'f', 2),
            QMessageBox::Yes | QMessageBox::No
        );
        if (ans != QMessageBox::Yes) {
            m_mw.hideProgress();
            return;
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Drilling 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("Drilling 1").toStdString() : name.trimmed().toStdString();
    }

    nlohmann::json extraJ;
    nlohmann::json dJ;
    dJ["plunge_clearance"] = params.plungeClearance;
    dJ["centre_mode"] = static_cast<int>(params.centreMode);
    dJ["circle_tolerance"] = params.circleTolerance;
    dJ["plunge_offset_z"] = params.toolpathOffsetZ;
    dJ["use_peck"] = params.usePeckDrilling;
    dJ["retraction_z"] = params.retractionZ;

    nlohmann::json sJ;
    std::string modeStr = "optimise";
    switch (params.sequence.mode) {
        case cam::CutSequenceMode::TextOrder: modeStr = "text_order"; break;
        case cam::CutSequenceMode::LeftToRight: modeStr = "left_to_right"; break;
        case cam::CutSequenceMode::RightToLeft: modeStr = "right_to_left"; break;
        case cam::CutSequenceMode::BottomToTop: modeStr = "bottom_to_top"; break;
        case cam::CutSequenceMode::TopToBottom: modeStr = "top_to_bottom"; break;
        case cam::CutSequenceMode::SpiralOut: modeStr = "spiral_out"; break;
        case cam::CutSequenceMode::SpiralIn: modeStr = "spiral_in"; break;
        case cam::CutSequenceMode::Manual: modeStr = "manual"; break;
        default: modeStr = "optimise"; break;
    }
    sJ["mode"] = modeStr;
    sJ["lock_start_points"] = params.sequence.lockStartPoints;
    dJ["sequence"] = sJ;
    extraJ["drilling"] = dJ;
    extraJ["sequence"] = sJ;
    std::string extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::Drilling;
                tp.tool = tool;
                tp.startDepth = params.startDepth;
                tp.targetDepth = deepestZ;
                tp.safeZ = params.safeZ;
                tp.stepdown = params.stepdown;
                tp.stepover = 0.0;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.circleTolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = 0.0;
                tp.tool.feedRate = tp.feedRate;
                tp.tool.plungeRate = tp.plungeRate;
                tp.tool.spindleSpeed = tp.spindleSpeed;
                tp.tool.toolNumber = params.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points = points;
                tp.isCalculated = true;
                tp.isOutdated = false;
                tp.visible = true;
                tp.visible2dCenter = true;
                tp.visible3d = true;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromDrillingToolpath(tp);
                }
                break;
            }
        }
        if (!found) {
            m_mw.hideProgress();
            return;
        }
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::Drilling;
        tp.tool = tool;
        tp.startDepth = params.startDepth;
        tp.targetDepth = deepestZ;
        tp.safeZ = params.safeZ;
        tp.stepdown = params.stepdown;
        tp.stepover = 0.0;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.circleTolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = 0.0;
        tp.tool.feedRate = tp.feedRate;
        tp.tool.plungeRate = tp.plungeRate;
        tp.tool.spindleSpeed = tp.spindleSpeed;
        tp.tool.toolNumber = params.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points = points;
        tp.isCalculated = true;
        tp.visible = true;
        tp.visible2dCenter = true;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#00bcd4";

        m_mw.m_document.toolpaths().push_back(tp);
        if (m_mw.m_toolpathSettingsDock) {
            m_mw.m_toolpathSettingsDock->loadFromDrillingToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    m_mw.hideProgress();

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("Drilling toolpath '%1' calculated successfully (%2 moves generated, deepest Z: %3 mm).")
        .arg(QString::fromStdString(tpName))
        .arg(points.size())
        .arg(deepestZ, 0, 'f', 2), 5000);
}

void CamUiController::onCalculateLaterDrillingToolpath(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Later Drilling Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Drilling 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("Drilling 1").toStdString() : name.trimmed().toStdString();
    }

    nlohmann::json extraJ;
    nlohmann::json dJ;
    dJ["plunge_clearance"] = params.plungeClearance;
    dJ["centre_mode"] = static_cast<int>(params.centreMode);
    dJ["circle_tolerance"] = params.circleTolerance;
    dJ["plunge_offset_z"] = params.toolpathOffsetZ;
    dJ["use_peck"] = params.usePeckDrilling;
    dJ["retraction_z"] = params.retractionZ;

    nlohmann::json sJ;
    std::string modeStr = "optimise";
    switch (params.sequence.mode) {
        case cam::CutSequenceMode::TextOrder: modeStr = "text_order"; break;
        case cam::CutSequenceMode::LeftToRight: modeStr = "left_to_right"; break;
        case cam::CutSequenceMode::RightToLeft: modeStr = "right_to_left"; break;
        case cam::CutSequenceMode::BottomToTop: modeStr = "bottom_to_top"; break;
        case cam::CutSequenceMode::TopToBottom: modeStr = "top_to_bottom"; break;
        case cam::CutSequenceMode::SpiralOut: modeStr = "spiral_out"; break;
        case cam::CutSequenceMode::SpiralIn: modeStr = "spiral_in"; break;
        case cam::CutSequenceMode::Manual: modeStr = "manual"; break;
        default: modeStr = "optimise"; break;
    }
    sJ["mode"] = modeStr;
    sJ["lock_start_points"] = params.sequence.lockStartPoints;
    dJ["sequence"] = sJ;
    extraJ["drilling"] = dJ;
    extraJ["sequence"] = sJ;
    std::string extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::Drilling;
                tp.tool = tool;
                tp.startDepth = params.startDepth;
                tp.targetDepth = -params.finishDepth;
                tp.safeZ = params.safeZ;
                tp.stepdown = params.stepdown;
                tp.stepover = 0.0;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.circleTolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = 0.0;
                tp.tool.feedRate = tp.feedRate;
                tp.tool.plungeRate = tp.plungeRate;
                tp.tool.spindleSpeed = tp.spindleSpeed;
                tp.tool.toolNumber = params.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points.clear();
                tp.isCalculated = false;
                tp.isOutdated = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromDrillingToolpath(tp);
                }
                break;
            }
        }
        if (!found) return;
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::Drilling;
        tp.tool = tool;
        tp.startDepth = params.startDepth;
        tp.targetDepth = -params.finishDepth;
        tp.safeZ = params.safeZ;
        tp.stepdown = params.stepdown;
        tp.stepover = 0.0;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.circleTolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = 0.0;
        tp.tool.feedRate = tp.feedRate;
        tp.tool.plungeRate = tp.plungeRate;
        tp.tool.spindleSpeed = tp.spindleSpeed;
        tp.tool.toolNumber = params.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points.clear();
        tp.isCalculated = false;
        tp.visible = true;
        tp.visible2dCenter = true;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#00bcd4";
        m_mw.m_document.toolpaths().push_back(tp);
        if (m_mw.m_toolpathSettingsDock) {
            m_mw.m_toolpathSettingsDock->loadFromDrillingToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("Drilling toolpath '%1' saved (Pending calculation).")
        .arg(QString::fromStdString(tpName)), 4000);
}

void CamUiController::onCalculateReliefToolpath(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate 3D Relief Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    const auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty() || rStack.width() <= 0 || rStack.height() <= 0) {
        QMessageBox::warning(&m_mw, MainWindow::tr("3D Relief Machining"),
                             MainWindow::tr("No 3D relief data available to machine.\nPlease create or import a 3D relief first."));
        return;
    }

    const auto compositeHf = rStack.composite();
    if (compositeHf.empty()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("3D Relief Machining"),
                             MainWindow::tr("Relief composite is empty. Please verify relief layers."));
        return;
    }

    std::vector<core::Polyline> boundaryVectors;
    std::vector<std::pair<size_t, size_t>> srcRefs;

    if (params.area == cam::ReliefMachiningArea::SelectedVectors) {
        if (m_mw.m_viewport2D) {
            const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
            if (!vRefs.empty()) {
                boundaryVectors = m_mw.m_viewport2D->getSelectedPolylines();
                srcRefs.reserve(vRefs.size());
                for (const auto& r : vRefs) {
                    srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
                }
            }
        }
        if (boundaryVectors.empty()) {
            QMessageBox::warning(&m_mw, MainWindow::tr("3D Relief Machining"),
                                 MainWindow::tr("Selected Vectors mode requires at least one selected boundary vector.\nPlease select a vector or change Machining Area to 'Whole Relief'."));
            return;
        }
    }

    m_mw.showProgress(MainWindow::tr("Calculating 3D Drop-Cutter Relief Toolpath..."), 30);

    cam::Relief3DParams effParams = params;
    const auto stockBounds = m_mw.m_document.stock().physicalBounds();
    effParams.modelOriginOffset = core::Point2D(stockBounds.minPoint.x, stockBounds.minPoint.y);
    m_mw.m_cancelCalculationRequested = false;
    effParams.cancellationCheck = [this]() -> bool {
        QApplication::processEvents();
        return m_mw.m_cancelCalculationRequested.load();
    };

    auto points = cam::CamEngine::generateReliefToolpath(compositeHf, tool, effParams, boundaryVectors);
    if (m_mw.m_cancelCalculationRequested) {
        m_mw.hideProgress();
        m_mw.statusBar()->showMessage(MainWindow::tr("3D Relief calculation cancelled by user."), 4000);
        return;
    }
    if (points.empty()) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("3D Relief Machining"),
                             MainWindow::tr("No toolpath moves could be generated. Please verify boundary containment and tool parameters."));
        return;
    }

    double deepestZ = 0.0;
    for (const auto& pt : points) {
        if (pt.z < deepestZ) deepestZ = pt.z;
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Relief 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("Relief 1").toStdString() : name.trimmed().toStdString();
    }

    nlohmann::json extraJ;
    nlohmann::json rJ;
    rJ["machining_area"] = (params.area == cam::ReliefMachiningArea::WholeRelief) ? "whole_relief"
                         : (params.area == cam::ReliefMachiningArea::SelectedVectors) ? "selected_vectors"
                         : "automatic_boundary";
    rJ["boundary_mode"] = (params.boundaryMode == cam::ReliefVectorBoundaryMode::ToolCenterOnBoundary) ? "tool_center"
                        : "tool_inside";
    rJ["boundary_offset"] = params.vectorBoundaryOffset;
    rJ["boundary_offset_direction"] = (params.boundaryOffsetDirection == cam::ReliefBoundaryOffsetDirection::Inward)
                                    ? "inward" : "outward";
    rJ["inside_vector"] = params.insideVector;
    rJ["strategy"] = (params.strategy == cam::ReliefStrategy::Raster) ? "raster" : "offset";
    rJ["raster_angle"] = params.rasterAngle;
    rJ["cut_direction"] = (params.cutDirection == cam::ReliefCutDirection::Climb) ? "climb" : "conventional";
    rJ["offset_direction"] = (params.offsetDirection == cam::ReliefOffsetDirection::InsideOut) ? "inside_out" : "outside_in";
    rJ["stay_down"] = params.useStayDown;
    rJ["max_stay_down_distance"] = params.maxStayDownDistance;
    rJ["allowance"] = params.machiningAllowance;
    rJ["tolerance"] = params.tolerance;
    extraJ["relief_3d"] = rJ;
    std::string extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::Relief3D;
                tp.tool = tool;
                tp.startDepth = 0.0;
                tp.targetDepth = deepestZ;
                tp.safeZ = params.safeZ;
                tp.stepdown = tool.stepdown;
                tp.stepover = tool.stepover;
                tp.feedRate = tool.feedRate;
                tp.plungeRate = tool.plungeRate;
                tp.spindleSpeed = tool.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tool.stepdown;
                tp.tool.stepover = tool.stepover;
                tp.tool.feedRate = tool.feedRate;
                tp.tool.plungeRate = tool.plungeRate;
                tp.tool.spindleSpeed = tool.spindleSpeed;
                tp.tool.toolNumber = tool.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points = std::move(points);
                tp.isCalculated = true;
                tp.isOutdated = false;
                tp.visible = true;
                tp.visible2dCenter = false;
                tp.visible3d = true;
                tp.colorHex = "#2e7d32";
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromReliefToolpath(tp);
                }
                break;
            }
        }
        if (!found) {
            m_mw.hideProgress();
            return;
        }
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::Relief3D;
        tp.tool = tool;
        tp.startDepth = 0.0;
        tp.targetDepth = deepestZ;
        tp.safeZ = params.safeZ;
        tp.stepdown = tool.stepdown;
        tp.stepover = tool.stepover;
        tp.feedRate = tool.feedRate;
        tp.plungeRate = tool.plungeRate;
        tp.spindleSpeed = tool.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tool.stepdown;
        tp.tool.stepover = tool.stepover;
        tp.tool.feedRate = tool.feedRate;
        tp.tool.plungeRate = tool.plungeRate;
        tp.tool.spindleSpeed = tool.spindleSpeed;
        tp.tool.toolNumber = tool.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points = std::move(points);
        tp.isCalculated = true;
        tp.visible = true;
        tp.visible2dCenter = false;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#2e7d32";

        m_mw.m_document.toolpaths().push_back(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromReliefToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    m_mw.hideProgress();

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(1); // Switch to 3D View to view toolpath over relief
    }

    m_mw.statusBar()->showMessage(MainWindow::tr("3D Relief toolpath '%1' calculated successfully (%2 moves generated).")
        .arg(QString::fromStdString(tpName))
        .arg(m_mw.m_document.toolpaths().empty() ? 0 : m_mw.m_document.toolpaths().back().points.size()), 5000);
}

void CamUiController::onCalculateLaterReliefToolpath(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Later 3D Relief Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D && params.area == cam::ReliefMachiningArea::SelectedVectors) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Relief 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("Relief 1").toStdString() : name.trimmed().toStdString();
    }

    nlohmann::json extraJ;
    nlohmann::json rJ;
    rJ["machining_area"] = (params.area == cam::ReliefMachiningArea::WholeRelief) ? "whole_relief"
                         : (params.area == cam::ReliefMachiningArea::SelectedVectors) ? "selected_vectors"
                         : "automatic_boundary";
    rJ["boundary_mode"] = (params.boundaryMode == cam::ReliefVectorBoundaryMode::ToolCenterOnBoundary) ? "tool_center"
                        : "tool_inside";
    rJ["boundary_offset"] = params.vectorBoundaryOffset;
    rJ["boundary_offset_direction"] = (params.boundaryOffsetDirection == cam::ReliefBoundaryOffsetDirection::Inward)
                                    ? "inward" : "outward";
    rJ["inside_vector"] = params.insideVector;
    rJ["strategy"] = (params.strategy == cam::ReliefStrategy::Raster) ? "raster" : "offset";
    rJ["raster_angle"] = params.rasterAngle;
    rJ["cut_direction"] = (params.cutDirection == cam::ReliefCutDirection::Climb) ? "climb" : "conventional";
    rJ["offset_direction"] = (params.offsetDirection == cam::ReliefOffsetDirection::InsideOut) ? "inside_out" : "outside_in";
    rJ["stay_down"] = params.useStayDown;
    rJ["max_stay_down_distance"] = params.maxStayDownDistance;
    rJ["allowance"] = params.machiningAllowance;
    rJ["tolerance"] = params.tolerance;
    extraJ["relief_3d"] = rJ;
    std::string extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::Relief3D;
                tp.tool = tool;
                tp.startDepth = 0.0;
                tp.targetDepth = 0.0;
                tp.safeZ = params.safeZ;
                tp.stepdown = tool.stepdown;
                tp.stepover = tool.stepover;
                tp.feedRate = tool.feedRate;
                tp.plungeRate = tool.plungeRate;
                tp.spindleSpeed = tool.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tool.stepdown;
                tp.tool.stepover = tool.stepover;
                tp.tool.feedRate = tool.feedRate;
                tp.tool.plungeRate = tool.plungeRate;
                tp.tool.spindleSpeed = tool.spindleSpeed;
                tp.tool.toolNumber = tool.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points.clear();
                tp.isCalculated = false;
                tp.isOutdated = false;
                tp.visible2dCenter = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromReliefToolpath(tp);
                }
                break;
            }
        }
        if (!found) return;
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::Relief3D;
        tp.tool = tool;
        tp.startDepth = 0.0;
        tp.targetDepth = 0.0;
        tp.safeZ = params.safeZ;
        tp.stepdown = tool.stepdown;
        tp.stepover = tool.stepover;
        tp.feedRate = tool.feedRate;
        tp.plungeRate = tool.plungeRate;
        tp.spindleSpeed = tool.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tool.stepdown;
        tp.tool.stepover = tool.stepover;
        tp.tool.feedRate = tool.feedRate;
        tp.tool.plungeRate = tool.plungeRate;
        tp.tool.spindleSpeed = tool.spindleSpeed;
        tp.tool.toolNumber = tool.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points.clear();
        tp.isCalculated = false;
        tp.visible = true;
        tp.visible2dCenter = false;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#2e7d32";

        m_mw.m_document.toolpaths().push_back(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromReliefToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("3D Relief toolpath '%1' saved (Pending calculation).")
        .arg(QString::fromStdString(tpName)), 4000);
}

void CamUiController::onCalculateRoughingToolpath(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate 3D Z-Level Roughing Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    const auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty() || rStack.width() <= 0 || rStack.height() <= 0) {
        QMessageBox::warning(&m_mw, MainWindow::tr("3D Z-Level Roughing"),
                             MainWindow::tr("No 3D relief data available to machine.\nPlease create or import a 3D relief first."));
        return;
    }

    const auto compositeHf = rStack.composite();
    if (compositeHf.empty()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("3D Z-Level Roughing"),
                             MainWindow::tr("Relief composite is empty. Please verify relief layers."));
        return;
    }

    std::vector<core::Polyline> boundaryVectors;
    std::vector<std::pair<size_t, size_t>> srcRefs;

    if (params.area == cam::ReliefMachiningArea::SelectedVectors) {
        if (m_mw.m_viewport2D) {
            const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
            if (!vRefs.empty()) {
                boundaryVectors = m_mw.m_viewport2D->getSelectedPolylines();
                srcRefs.reserve(vRefs.size());
                for (const auto& r : vRefs) {
                    srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
                }
            }
        }
        if (boundaryVectors.empty()) {
            QMessageBox::warning(&m_mw, MainWindow::tr("3D Z-Level Roughing"),
                                 MainWindow::tr("Selected Vectors mode requires at least one selected boundary vector.\nPlease select a vector or change Machining Area to 'Whole Relief'."));
            return;
        }
    }

    m_mw.showProgress(MainWindow::tr("Calculating 3D Z-Level Roughing Toolpath..."), 30);

    cam::ZLevelRoughingParams effParams = params;
    const auto stockBounds = m_mw.m_document.stock().physicalBounds();
    effParams.modelOriginOffset = core::Point2D(stockBounds.minPoint.x, stockBounds.minPoint.y);
    m_mw.m_cancelCalculationRequested = false;
    effParams.cancellationCheck = [this]() -> bool {
        QApplication::processEvents();
        return m_mw.m_cancelCalculationRequested.load();
    };

    auto points = cam::CamEngine::generateZLevelRoughingToolpath(compositeHf, tool, effParams, boundaryVectors);
    if (m_mw.m_cancelCalculationRequested) {
        m_mw.hideProgress();
        m_mw.statusBar()->showMessage(MainWindow::tr("3D Z-Level Roughing calculation cancelled by user."), 4000);
        return;
    }
    if (points.empty()) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("3D Z-Level Roughing"),
                             MainWindow::tr("No toolpath moves could be generated. Please verify boundary containment and tool parameters."));
        return;
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Roughing 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("Roughing 1").toStdString() : name.trimmed().toStdString();
    }

    nlohmann::json extraJ;
    nlohmann::json rJ;
    rJ["area"] = (params.area == cam::ReliefMachiningArea::WholeRelief) ? "whole_relief"
               : (params.area == cam::ReliefMachiningArea::SelectedVectors) ? "selected_vectors"
               : "automatic_boundary";
    rJ["area_offset"] = params.areaOffset;
    rJ["strategy"] = (params.strategy == cam::RoughingStrategy::Raster) ? "raster" : "offset";
    rJ["raster_angle"] = params.rasterAngle;
    rJ["cut_direction"] = (params.cutDirection == cam::PocketDirection::Climb) ? "climb" : "conventional";
    rJ["start_point"] = (params.startPoint == cam::PocketStartPoint::Outside) ? "outside" : "inside";
    rJ["profile_pass"] = (params.profilePass == cam::RoughingProfilePass::First) ? "first"
                        : (params.profilePass == cam::RoughingProfilePass::Last) ? "last" : "none";
    rJ["use_model_limits"] = params.useModelLimits;
    rJ["start_z"] = params.startZ;
    rJ["last_z"] = params.lastZ;
    rJ["machining_allowance"] = params.machiningAllowance;
    extraJ["roughing_3d"] = rJ;
    std::string extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::ZLevelRoughing;
                tp.tool = tool;
                tp.startDepth = params.startZ;
                tp.targetDepth = params.lastZ;
                tp.safeZ = params.safeZ;
                tp.stepdown = params.stepdown > 0.0 ? params.stepdown : tool.stepdown;
                tp.stepover = params.stepover > 0.0 ? params.stepover : tool.stepover;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = tp.stepover;
                tp.tool.feedRate = tool.feedRate;
                tp.tool.plungeRate = tool.plungeRate;
                tp.tool.spindleSpeed = tool.spindleSpeed;
                tp.tool.toolNumber = tool.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points = std::move(points);
                tp.isCalculated = true;
                tp.isOutdated = false;
                tp.visible = true;
                tp.visible2dCenter = false;
                tp.visible2dFootprint = false;
                tp.visible3d = true;
                tp.colorHex = "#D97724";
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromRoughingToolpath(tp);
                }
                break;
            }
        }
        if (!found) return;
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::ZLevelRoughing;
        tp.tool = tool;
        tp.startDepth = params.startZ;
        tp.targetDepth = params.lastZ;
        tp.safeZ = params.safeZ;
        tp.stepdown = params.stepdown > 0.0 ? params.stepdown : tool.stepdown;
        tp.stepover = params.stepover > 0.0 ? params.stepover : tool.stepover;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = tp.stepover;
        tp.tool.feedRate = tool.feedRate;
        tp.tool.plungeRate = tool.plungeRate;
        tp.tool.spindleSpeed = tool.spindleSpeed;
        tp.tool.toolNumber = tool.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points = std::move(points);
        tp.isCalculated = true;
        tp.visible = true;
        tp.visible2dCenter = false;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#D97724";

        m_mw.m_document.toolpaths().push_back(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromRoughingToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    m_mw.hideProgress();

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(1); // Switch to 3D View to view toolpath over relief
    }

    m_mw.statusBar()->showMessage(MainWindow::tr("3D Z-Level Roughing toolpath '%1' calculated successfully (%2 moves generated).")
        .arg(QString::fromStdString(tpName))
        .arg(m_mw.m_document.toolpaths().empty() ? 0 : m_mw.m_document.toolpaths().back().points.size()), 5000);
}

void CamUiController::onCalculateLaterRoughingToolpath(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Later 3D Z-Level Roughing"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D && params.area == cam::ReliefMachiningArea::SelectedVectors) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    std::string tpName;
    if (isCloneOrNew) {
        tpName = m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Roughing 1") : name.trimmed()).toStdString();
    } else {
        tpName = name.trimmed().isEmpty() ? MainWindow::tr("Roughing 1").toStdString() : name.trimmed().toStdString();
    }

    nlohmann::json extraJ;
    nlohmann::json rJ;
    rJ["area"] = (params.area == cam::ReliefMachiningArea::WholeRelief) ? "whole_relief"
               : (params.area == cam::ReliefMachiningArea::SelectedVectors) ? "selected_vectors"
               : "automatic_boundary";
    rJ["area_offset"] = params.areaOffset;
    rJ["strategy"] = (params.strategy == cam::RoughingStrategy::Raster) ? "raster" : "offset";
    rJ["raster_angle"] = params.rasterAngle;
    rJ["cut_direction"] = (params.cutDirection == cam::PocketDirection::Climb) ? "climb" : "conventional";
    rJ["start_point"] = (params.startPoint == cam::PocketStartPoint::Outside) ? "outside" : "inside";
    rJ["profile_pass"] = (params.profilePass == cam::RoughingProfilePass::First) ? "first"
                        : (params.profilePass == cam::RoughingProfilePass::Last) ? "last" : "none";
    rJ["use_model_limits"] = params.useModelLimits;
    rJ["start_z"] = params.startZ;
    rJ["last_z"] = params.lastZ;
    rJ["machining_allowance"] = params.machiningAllowance;
    extraJ["roughing_3d"] = rJ;
    std::string extraParamsJsonStr = extraJ.dump();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                tp.name = tpName;
                tp.strategy = cam::ToolpathStrategy::ZLevelRoughing;
                tp.tool = tool;
                tp.startDepth = params.startZ;
                tp.targetDepth = params.lastZ;
                tp.safeZ = params.safeZ;
                tp.stepdown = params.stepdown > 0.0 ? params.stepdown : tool.stepdown;
                tp.stepover = params.stepover > 0.0 ? params.stepover : tool.stepover;
                tp.feedRate = params.feedRate;
                tp.plungeRate = params.plungeRate;
                tp.spindleSpeed = params.spindleSpeed;
                tp.tolerance = params.tolerance;
                tp.tool.stepdown = tp.stepdown;
                tp.tool.stepover = tp.stepover;
                tp.tool.feedRate = tool.feedRate;
                tp.tool.plungeRate = tool.plungeRate;
                tp.tool.spindleSpeed = tool.spindleSpeed;
                tp.tool.toolNumber = tool.toolNumber;
                tp.homeX = params.homeX;
                tp.homeY = params.homeY;
                tp.homeZ = params.homeZ;
                tp.extraParamsJson = extraParamsJsonStr;
                tp.sourceVectorRefs = srcRefs;
                tp.points.clear();
                tp.isCalculated = false;
                tp.isOutdated = false;
                tp.visible2dCenter = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromRoughingToolpath(tp);
                }
                break;
            }
        }
        if (!found) return;
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        tp.name = tpName;
        tp.strategy = cam::ToolpathStrategy::ZLevelRoughing;
        tp.tool = tool;
        tp.startDepth = params.startZ;
        tp.targetDepth = params.lastZ;
        tp.safeZ = params.safeZ;
        tp.stepdown = params.stepdown > 0.0 ? params.stepdown : tool.stepdown;
        tp.stepover = params.stepover > 0.0 ? params.stepover : tool.stepover;
        tp.feedRate = params.feedRate;
        tp.plungeRate = params.plungeRate;
        tp.spindleSpeed = params.spindleSpeed;
        tp.tolerance = params.tolerance;
        tp.tool.stepdown = tp.stepdown;
        tp.tool.stepover = tp.stepover;
        tp.tool.feedRate = tool.feedRate;
        tp.tool.plungeRate = tool.plungeRate;
        tp.tool.spindleSpeed = tool.spindleSpeed;
        tp.tool.toolNumber = tool.toolNumber;
        tp.homeX = params.homeX;
        tp.homeY = params.homeY;
        tp.homeZ = params.homeZ;
        tp.extraParamsJson = extraParamsJsonStr;
        tp.sourceVectorRefs = srcRefs;
        tp.points.clear();
        tp.isCalculated = false;
        tp.visible = true;
        tp.visible2dCenter = false;
        tp.visible2dFootprint = false;
        tp.visible3d = true;
        tp.colorHex = "#D97724";

        m_mw.m_document.toolpaths().push_back(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromRoughingToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("3D Z-Level Roughing toolpath '%1' saved (Pending calculation).")
        .arg(QString::fromStdString(tpName)), 4000);
}

void CamUiController::onCalculateFeatureToolpath(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate 3D Feature Machining Toolpath"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<core::Polyline> selectedVectors;
    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            selectedVectors = m_mw.m_viewport2D->getSelectedPolylines();
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }
    if (selectedVectors.empty()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("3D Feature Machining"),
                             MainWindow::tr("Please select at least one vector on the 2D canvas before calculating."));
        return;
    }

    const auto& rStack = m_mw.m_document.reliefStack();
    relief::HeightfieldMatrix compositeHf;
    if (!rStack.empty() && rStack.width() > 0 && rStack.height() > 0) {
        compositeHf = rStack.composite();
    }

    m_mw.showProgress(MainWindow::tr("Calculating 3D Feature Machining Toolpath..."), 30);

    cam::FeatureMachiningParams effParams = params;
    const auto stockBounds = m_mw.m_document.stock().physicalBounds();
    effParams.modelOriginOffset = core::Point2D(stockBounds.minPoint.x, stockBounds.minPoint.y);
    m_mw.m_cancelCalculationRequested = false;
    effParams.cancellationCheck = [this]() -> bool {
        QApplication::processEvents();
        return m_mw.m_cancelCalculationRequested.load();
    };

    auto points = cam::CamEngine::generateFeatureMachiningToolpath(compositeHf, selectedVectors, tool, effParams);
    if (m_mw.m_cancelCalculationRequested) {
        m_mw.hideProgress();
        m_mw.statusBar()->showMessage(MainWindow::tr("3D Feature Machining calculation cancelled by user."), 4000);
        return;
    }
    if (points.empty()) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("3D Feature Machining"),
                             MainWindow::tr("No toolpath moves could be generated. Please verify selected vectors and tool parameters."));
        return;
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    const std::string tpName = isCloneOrNew
        ? m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Feature 1") : name.trimmed()).toStdString()
        : (name.trimmed().isEmpty() ? MainWindow::tr("Feature 1").toStdString() : name.trimmed().toStdString());

    m_mw.pushToolpathUndo(isCloneOrNew
        ? MainWindow::tr("Create %1").arg(QString::fromStdString(tpName))
        : MainWindow::tr("Update %1").arg(QString::fromStdString(tpName)));

    const std::string extraParamsJsonStr = serializeFeatureParamsJson(params);
    const size_t moveCount = points.size();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                populateFeatureToolpathRecord(tp, tpName, params, tool, extraParamsJsonStr, srcRefs);
                tp.points = std::move(points);
                tp.isCalculated = true;
                tp.isOutdated = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromFeatureToolpath(tp);
                }
                break;
            }
        }
        if (!found) {
            m_mw.hideProgress();
            return;
        }
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        populateFeatureToolpathRecord(tp, tpName, params, tool, extraParamsJsonStr, srcRefs);
        tp.points = std::move(points);
        tp.isCalculated = true;

        m_mw.m_document.toolpaths().push_back(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromFeatureToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    m_mw.hideProgress();

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed) {
        m_mw.setViewCurrentIndex(1);
    }

    m_mw.statusBar()->showMessage(MainWindow::tr("3D Feature Machining toolpath '%1' calculated successfully (%2 moves generated).")
        .arg(QString::fromStdString(tpName))
        .arg(moveCount), 5000);
}

void CamUiController::onCalculateLaterFeatureToolpath(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Later 3D Feature Machining"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        srcRefs.reserve(vRefs.size());
        for (const auto& r : vRefs) {
            srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    const std::string tpName = isCloneOrNew
        ? m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Feature 1") : name.trimmed()).toStdString()
        : (name.trimmed().isEmpty() ? MainWindow::tr("Feature 1").toStdString() : name.trimmed().toStdString());

    m_mw.pushToolpathUndo(isCloneOrNew
        ? MainWindow::tr("Create %1 (Pending)").arg(QString::fromStdString(tpName))
        : MainWindow::tr("Update %1 (Pending)").arg(QString::fromStdString(tpName)));

    const std::string extraParamsJsonStr = serializeFeatureParamsJson(params);

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                populateFeatureToolpathRecord(tp, tpName, params, tool, extraParamsJsonStr, srcRefs);
                tp.points.clear();
                tp.isCalculated = false;
                tp.isOutdated = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromFeatureToolpath(tp);
                }
                break;
            }
        }
        if (!found) return;
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        populateFeatureToolpathRecord(tp, tpName, params, tool, extraParamsJsonStr, srcRefs);
        tp.points.clear();
        tp.isCalculated = false;

        m_mw.m_document.toolpaths().push_back(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromFeatureToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("3D Feature Machining toolpath '%1' saved (Pending calculation).")
        .arg(QString::fromStdString(tpName)), 4000);
}

void CamUiController::onCalculateRoundoverToolpath(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate 2D Edge Roundover / Moulding"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<core::Polyline> selectedVectors;
    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        if (!vRefs.empty()) {
            selectedVectors = m_mw.m_viewport2D->getSelectedPolylines();
            srcRefs.reserve(vRefs.size());
            for (const auto& r : vRefs) {
                srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
            }
        }
    }
    if (selectedVectors.empty()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("2D Edge Roundover / Moulding"),
                             MainWindow::tr("Please select at least one vector on the 2D canvas before calculating."));
        return;
    }

    m_mw.showProgress(MainWindow::tr("Calculating 2D Edge Roundover / Moulding Toolpath..."), 30);

    std::vector<std::string> warnings;
    auto points = cam::CamEngine::generateRoundoverToolpath(selectedVectors, tool, params, &warnings);
    QStringList translatedWarnings;
    for (const auto& w : warnings) {
        translatedWarnings << translatedCoreMessage(w);
    }
    const QString warningText = translatedWarnings.join(QLatin1Char('\n'));
    if (points.empty()) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("2D Edge Roundover / Moulding"),
                             MainWindow::tr("No toolpath moves could be generated. Please verify selected vectors and tool parameters."));
        return;
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    const std::string tpName = isCloneOrNew
        ? m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Edge Roundover 1") : name.trimmed()).toStdString()
        : (name.trimmed().isEmpty() ? MainWindow::tr("Edge Roundover 1").toStdString() : name.trimmed().toStdString());

    m_mw.pushToolpathUndo(isCloneOrNew
        ? MainWindow::tr("Create %1").arg(QString::fromStdString(tpName))
        : MainWindow::tr("Update %1").arg(QString::fromStdString(tpName)));

    const std::string extraParamsJsonStr = serializeRoundoverParamsJson(params);
    const size_t moveCount = points.size();

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                populateRoundoverToolpathRecord(tp, tpName, params, tool, extraParamsJsonStr, srcRefs);
                tp.points = std::move(points);
                tp.isCalculated = true;
                tp.isOutdated = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromRoundoverToolpath(tp);
                }
                break;
            }
        }
        if (!found) {
            m_mw.hideProgress();
            return;
        }
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        populateRoundoverToolpathRecord(tp, tpName, params, tool, extraParamsJsonStr, srcRefs);
        tp.points = std::move(points);
        tp.isCalculated = true;

        m_mw.m_document.toolpaths().push_back(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromRoundoverToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    m_mw.hideProgress();

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    if (!warningText.isEmpty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("2D Edge Roundover / Moulding"),
                                 warningText);
    }

    m_mw.statusBar()->showMessage(MainWindow::tr("2D Edge Roundover / Moulding '%1' calculated (%2 moves).")
        .arg(QString::fromStdString(tpName))
        .arg(moveCount), 5000);
}

void CamUiController::onCalculateLaterRoundoverToolpath(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Calculate Later 2D Edge Roundover / Moulding"),
                                 MainWindow::tr("No active model open."));
        return;
    }

    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        srcRefs.reserve(vRefs.size());
        for (const auto& r : vRefs) {
            srcRefs.emplace_back(r.layerIndex, r.polylineIndex);
        }
    }

    const bool isCloneOrNew = (editingId == 0) || (m_mw.m_toolpathSettingsDock && name.trimmed() != m_mw.m_toolpathSettingsDock->originalName().trimmed());
    const std::string tpName = isCloneOrNew
        ? m_mw.getUniqueToolpathName(name.trimmed().isEmpty() ? MainWindow::tr("Edge Roundover 1") : name.trimmed()).toStdString()
        : (name.trimmed().isEmpty() ? MainWindow::tr("Edge Roundover 1").toStdString() : name.trimmed().toStdString());

    m_mw.pushToolpathUndo(isCloneOrNew
        ? MainWindow::tr("Create %1 (Pending)").arg(QString::fromStdString(tpName))
        : MainWindow::tr("Update %1 (Pending)").arg(QString::fromStdString(tpName)));

    const std::string extraParamsJsonStr = serializeRoundoverParamsJson(params);

    if (!isCloneOrNew) {
        bool found = false;
        for (auto& tp : m_mw.m_document.toolpaths()) {
            if (tp.id == editingId) {
                populateRoundoverToolpathRecord(tp, tpName, params, tool, extraParamsJsonStr, srcRefs);
                tp.points.clear();
                tp.isCalculated = false;
                tp.isOutdated = false;
                found = true;
                if (m_mw.m_toolpathSettingsDock) {
                    m_mw.m_toolpathSettingsDock->loadFromRoundoverToolpath(tp);
                }
                break;
            }
        }
        if (!found) return;
    } else {
        cam::Toolpath tp;
        tp.id = m_mw.m_document.nextToolpathId();
        populateRoundoverToolpathRecord(tp, tpName, params, tool, extraParamsJsonStr, srcRefs);
        tp.points.clear();
        tp.isCalculated = false;

        m_mw.m_document.toolpaths().push_back(std::move(tp));
        if (m_mw.m_toolpathSettingsDock && !m_mw.m_document.toolpaths().empty()) {
            m_mw.m_toolpathSettingsDock->loadFromRoundoverToolpath(m_mw.m_document.toolpaths().back());
        }
    }

    const int targetTpId = isCloneOrNew ? (m_mw.m_document.toolpaths().empty() ? -1 : m_mw.m_document.toolpaths().back().id) : editingId;
    m_mw.finalizeToolpathUpdate(targetTpId);

    m_mw.statusBar()->showMessage(MainWindow::tr("2D Edge Roundover / Moulding '%1' saved (Pending calculation).")
        .arg(QString::fromStdString(tpName)), 4000);
}

void CamUiController::onToolpathVisibilityChanged(int id, bool visible) {
    m_mw.m_document.setToolpathVisible(id, visible);
    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setToolpaths(m_mw.m_document.toolpaths());
    }
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setToolpaths(m_mw.m_document.toolpaths());
    }
}

void CamUiController::onToolpathDeleted(int id) {
    bool exists = false;
    for (const auto& tp : m_mw.m_document.toolpaths()) {
        if (tp.id == id) { exists = true; break; }
    }
    if (!exists) return;
    m_mw.pushToolpathUndo(MainWindow::tr("Delete toolpath"));
    if (m_mw.m_document.removeToolpath(id)) {
        if (m_mw.m_toolpathDock) {
            m_mw.m_toolpathDock->setToolpaths(m_mw.m_document.toolpaths());
        }
        if (m_mw.m_viewport2D) {
            m_mw.m_viewport2D->setToolpaths(m_mw.m_document.toolpaths());
        }
        if (m_mw.m_viewport3D) {
            m_mw.m_viewport3D->setToolpaths(m_mw.m_document.toolpaths());
        }
        m_mw.syncSaveToolpathsDialog();
        if (m_mw.m_legacyInfoDialog && m_mw.m_legacyInfoDialog->isVisible() && m_mw.m_legacyInfoDialog->currentToolpathId() == id) {
            m_mw.m_legacyInfoDialog->clearToolpath();
        }
        m_mw.statusBar()->showMessage(MainWindow::tr("Toolpath deleted."), 3000);
    }
}

void CamUiController::onToolpathsReordered(const std::vector<int>& ids) {
    m_mw.pushToolpathUndo(MainWindow::tr("Reorder toolpaths"));
    m_mw.m_document.reorderToolpaths(ids);
    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setToolpaths(m_mw.m_document.toolpaths());
    }
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setToolpaths(m_mw.m_document.toolpaths());
    }
    m_mw.syncSaveToolpathsDialog();
    m_mw.statusBar()->showMessage(MainWindow::tr("Toolpaths reordered."), 3000);
}

void CamUiController::markToolpathsOutdated(bool vectorsChanged, bool reliefChanged) {
    if (!vectorsChanged && !reliefChanged) return;
    bool anyChanged = false;
    for (auto& tp : m_mw.m_document.toolpaths()) {
        if (tp.isLegacyReference || !tp.isCalculated || tp.isOutdated) continue;
        const bool vecDep = vectorsChanged && !tp.sourceVectorRefs.empty();
        const bool relDep = reliefChanged && cam::is3DStrategy(tp.strategy);
        if (vecDep || relDep) {
            tp.isOutdated = true;
            anyChanged = true;
        }
    }
    if (anyChanged) {
        if (m_mw.m_toolpathDock) {
            m_mw.m_toolpathDock->setToolpaths(m_mw.m_document.toolpaths(), m_mw.m_toolpathDock->selectedToolpathId());
        }
        m_mw.syncSaveToolpathsDialog();
    }
}

bool CamUiController::recalculateToolpathsByIds(
    const std::vector<int>& ids,
    std::vector<cam::Toolpath>& outUpdated,
    QString* outError
) {
    if (ids.empty()) {
        outUpdated = m_mw.m_document.toolpaths();
        return true;
    }

    auto toolpaths = m_mw.m_document.toolpaths();
    const relief::HeightfieldMatrix compositeHf =
        m_mw.m_document.hasRelief() ? m_mw.m_document.compositeRelief() : relief::HeightfieldMatrix{};
    const relief::HeightfieldMatrix* hfPtr = compositeHf.empty() ? nullptr : &compositeHf;
    const auto& curLayers = m_mw.m_viewport2D ? m_mw.m_viewport2D->layers() : m_mw.m_document.layers();

    m_mw.pushToolpathUndo(MainWindow::tr("Recalculate Outdated Toolpaths"));

    for (size_t i = 0; i < ids.size(); ++i) {
        const int tpId = ids[i];
        auto it = std::find_if(toolpaths.begin(), toolpaths.end(),
                               [tpId](const cam::Toolpath& tp) { return tp.id == tpId; });
        if (it == toolpaths.end() || it->isLegacyReference) continue;

        m_mw.showProgress(MainWindow::tr("Recalculating '%1' (%2/%3)...")
                         .arg(QString::fromStdString(it->name))
                         .arg(i + 1)
                         .arg(ids.size()),
                     static_cast<int>(((i + 1) * 100) / ids.size()));

        std::string errMsg;
        if (!cam::CamEngine::recalculateToolpath(
                *it, curLayers, hfPtr, m_mw.m_document.stock(), &toolpaths, &errMsg,
                &m_mw.m_document.bitmapLayers(), m_mw.m_document.activeBitmapLayerIndex())) {
            m_mw.hideProgress();
            if (outError) {
                *outError = QStringLiteral("%1: %2")
                    .arg(QString::fromStdString(it->name), translatedCoreMessage(errMsg));
            }
            return false;
        }
    }

    m_mw.m_document.setToolpaths(toolpaths);
    if (m_mw.m_toolpathDock) {
        m_mw.m_toolpathDock->setToolpaths(m_mw.m_document.toolpaths(), m_mw.m_toolpathDock->selectedToolpathId());
    }
    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setToolpaths(m_mw.m_document.toolpaths());
        m_mw.m_viewport2D->update();
    }
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setToolpaths(m_mw.m_document.toolpaths());
        m_mw.m_viewport3D->update();
    }
    m_mw.updateTitle();
    m_mw.hideProgress(MainWindow::tr("Outdated toolpaths recalculated."));
    outUpdated = m_mw.m_document.toolpaths();
    return true;
}

void CamUiController::finalizeToolpathUpdate(int targetTpId) {
    m_mw.m_document.markDirty();
    if (m_mw.m_toolpathDock) {
        m_mw.m_toolpathDock->setToolpaths(m_mw.m_document.toolpaths(), targetTpId);
    }
    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setToolpaths(m_mw.m_document.toolpaths());
        m_mw.m_viewport2D->update();
    }
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setToolpaths(m_mw.m_document.toolpaths());
        m_mw.m_viewport3D->update();
    }
    m_mw.syncSaveToolpathsDialog();
    m_mw.updateTitle();
}

void CamUiController::syncSaveToolpathsDialog() {
    if (m_mw.m_saveToolpathsDialog && m_mw.m_saveToolpathsDialog->isVisible()) {
        int activeTpId = m_mw.m_toolpathDock ? m_mw.m_toolpathDock->selectedToolpathId() : -1;
        if (activeTpId <= 0 && m_mw.m_viewport2D) {
            activeTpId = m_mw.m_viewport2D->selectedToolpathId();
        }
        m_mw.m_saveToolpathsDialog->updateToolpaths(m_mw.m_document.toolpaths(), m_mw.m_document.stock(), activeTpId);
    }
}

void CamUiController::showLegacyToolpathInfoDialog(const cam::Toolpath& tp) {
    if (!m_mw.m_legacyInfoDialog) {
        m_mw.m_legacyInfoDialog = new LegacyToolpathInfoDialog(&m_mw);
        m_mw.m_legacyInfoDialog->setAttribute(Qt::WA_DeleteOnClose, false);
        QObject::connect(m_mw.m_legacyInfoDialog, &LegacyToolpathInfoDialog::selectVectorsRequested,
                &m_mw, &MainWindow::selectVectorRefsInViewport);
        QObject::connect(m_mw.m_legacyInfoDialog, &LegacyToolpathInfoDialog::autoFillRequested,
                &m_mw, &MainWindow::onAutoFillFromLegacyReference);
    }
    m_mw.m_legacyInfoDialog->updateTheme(m_mw.m_isLightTheme);
    m_mw.m_legacyInfoDialog->setToolpath(tp, m_mw.m_document);
    m_mw.m_legacyInfoDialog->show();
    m_mw.m_legacyInfoDialog->raise();
    m_mw.m_legacyInfoDialog->activateWindow();
}

void CamUiController::onAutoFillFromLegacyReference(cam::ToolpathStrategy targetStrategy,
                                               const cam::Toolpath& legacyTp) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Legacy Toolpath Reference"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }
    if (!m_mw.m_toolpathSettingsDock) return;

    if (m_mw.m_viewport2D && m_mw.m_viewport2D->selectedVectorRefs().empty() && !legacyTp.sourceVectorRefs.empty()) {
        m_mw.selectVectorRefsInViewport(legacyTp.sourceVectorRefs);
    }

    switch (targetStrategy) {
        case cam::ToolpathStrategy::Profile2D:        m_mw.showProfileToolpathPanel(0); break;
        case cam::ToolpathStrategy::Pocket2D:         m_mw.showPocketToolpathPanel(0); break;
        case cam::ToolpathStrategy::VCarve:           m_mw.showVCarveToolpathPanel(0); break;
        case cam::ToolpathStrategy::Drilling:         m_mw.showDrillingToolpathPanel(0); break;
        case cam::ToolpathStrategy::Relief3D:         m_mw.showReliefToolpathPanel(0); break;
        case cam::ToolpathStrategy::ZLevelRoughing:   m_mw.showZLevelRoughingToolpathPanel(0); break;
        case cam::ToolpathStrategy::FeatureMachining: m_mw.showFeatureMachiningToolpathPanel(0); break;
        case cam::ToolpathStrategy::Roundover2D:      m_mw.showRoundoverToolpathPanel(0); break;
        case cam::ToolpathStrategy::Halftone:         return;
    }

    const QString baseName = QString::fromStdString(legacyTp.name).trimmed().isEmpty()
        ? MainWindow::tr("New Toolpath")
        : QString::fromStdString(legacyTp.name).trimmed();
    const QString uniqueName = m_mw.getUniqueToolpathName(baseName);

    db::ToolDefinition matchedTool;
    const bool matched = m_mw.m_toolpathSettingsDock->applyLegacyAutoFill(
        targetStrategy, legacyTp, uniqueName, nullptr, &matchedTool);

    if (matched) {
        m_mw.statusBar()->showMessage(
            MainWindow::tr("Auto-filled \"%1\" with Tool DB match \"%2\". Verify parameters and click Calculate Now.")
                .arg(uniqueName, QString::fromStdString(matchedTool.name)),
            6000);
    } else {
        m_mw.statusBar()->showMessage(
            MainWindow::tr("Auto-filled \"%1\" parameters. No exact match in Tool Database — click Select... to choose a tool.")
                .arg(uniqueName),
            7000);
    }
}

void CamUiController::applyLinkedVectorSelection(const std::vector<std::pair<size_t, size_t>>& refs,
                                            bool switchTo2DTab) {
    if (!m_mw.m_viewport2D || refs.empty()) return;

    auto updatedLayers = m_mw.m_viewport2D->layers();
    std::vector<Viewport2D::MultiLayerVectorRef> validRefs;
    validRefs.reserve(refs.size());
    bool anyUnhidden = false;

    for (const auto& r : refs) {
        if (r.first < updatedLayers.size() && r.second < updatedLayers[r.first].polylines.size()) {
            validRefs.push_back({r.first, r.second});
            if (!updatedLayers[r.first].visible) {
                updatedLayers[r.first].visible = true;
                anyUnhidden = true;
            }
            if (r.first < m_mw.m_document.layers().size() && !m_mw.m_document.layers()[r.first].visible) {
                m_mw.m_document.layers()[r.first].visible = true;
                anyUnhidden = true;
            }
        }
    }

    if (validRefs.empty()) {
        if (switchTo2DTab) {
            QMessageBox::information(&m_mw, MainWindow::tr("Linked Vectors"),
                MainWindow::tr("The linked vectors are no longer present in the active layers."));
        }
        return;
    }

    if (anyUnhidden) {
        m_mw.m_viewport2D->setLayers(updatedLayers, false);
        if (m_mw.m_vectorLayersDock) {
            m_mw.m_vectorLayersDock->setLayers(updatedLayers);
        }
        if (m_mw.m_viewport3D) {
            m_mw.m_viewport3D->setVectorLayers(updatedLayers);
        }
    }

    m_mw.m_viewport2D->setSelectedVectorRefs(validRefs);
    m_mw.m_viewport2D->update();
    if (switchTo2DTab && m_mw.m_viewTabBar && m_mw.m_viewTabBar->currentIndex() == 1) {
        m_mw.setViewCurrentIndex(0);
    }
    m_mw.statusBar()->showMessage(
        MainWindow::tr("Selected %1 linked vector(s) in 2D View.").arg(validRefs.size()), 4000);
}

void CamUiController::selectVectorRefsInViewport(const std::vector<std::pair<size_t, size_t>>& refs) {
    if (!m_mw.m_viewport2D) return;
    if (refs.empty()) {
        m_mw.statusBar()->showMessage(MainWindow::tr("No linked vectors recorded for this legacy reference."), 4000);
        return;
    }
    m_mw.applyLinkedVectorSelection(refs, true);
}

void CamUiController::onSaveToolpathsRequested() {
    bool hasNative = false;
    for (const auto& tp : m_mw.m_document.toolpaths()) {
        if (!tp.isLegacyReference) { hasNative = true; break; }
    }
    if (!hasNative) {
        QMessageBox::information(&m_mw, MainWindow::tr("Save Toolpaths"),
                                 m_mw.m_document.toolpaths().empty()
                                     ? MainWindow::tr("No toolpaths calculated yet. Calculate a 2D or 3D toolpath first.")
                                     : MainWindow::tr("Only read-only legacy .art references exist. Create a native DegMill toolpath before exporting G-Code."));
        return;
    }

    int activeTpId = -1;
    if (m_mw.m_toolpathDock) {
        activeTpId = m_mw.m_toolpathDock->selectedToolpathId();
    }
    if (activeTpId <= 0 && m_mw.m_viewport2D) {
        activeTpId = m_mw.m_viewport2D->selectedToolpathId();
    }

    QString progName = m_mw.m_document.projectName();
    if (progName.isEmpty() || progName == QStringLiteral("Untitled")) {
        progName = QStringLiteral("DEGMILL_JOB");
    }

    if (!m_mw.m_saveToolpathsDialog) {
        m_mw.m_saveToolpathsDialog = new SaveToolpathsDialog(m_mw.m_document.toolpaths(), m_mw.m_document.stock(), activeTpId, progName, &m_mw);
        m_mw.m_saveToolpathsDialog->setAttribute(Qt::WA_DeleteOnClose, false);
        m_mw.m_saveToolpathsDialog->setRecalculateCallback(
            [this](const std::vector<int>& ids, std::vector<cam::Toolpath>& outUpdated, QString* outError) {
                return m_mw.recalculateToolpathsByIds(ids, outUpdated, outError);
            });
        m_mw.m_saveToolpathsDialog->updateTheme(m_mw.m_isLightTheme);
    } else {
        m_mw.m_saveToolpathsDialog->updateTheme(m_mw.m_isLightTheme);
        m_mw.m_saveToolpathsDialog->applyPreferencesDefaults();
        m_mw.m_saveToolpathsDialog->updateToolpaths(m_mw.m_document.toolpaths(), m_mw.m_document.stock(), activeTpId);
    }

    m_mw.m_saveToolpathsDialog->show();
    m_mw.m_saveToolpathsDialog->raise();
    m_mw.m_saveToolpathsDialog->activateWindow();
}

void CamUiController::onToolpathSummaryRequested(int toolpathId) {
    bool hasNative = false;
    for (const auto& tp : m_mw.m_document.toolpaths()) {
        if (!tp.isLegacyReference) { hasNative = true; break; }
    }
    if (!hasNative) {
        if (toolpathId > 0) {
            if (auto opt = m_mw.m_document.getToolpathById(toolpathId); opt && opt->isLegacyReference) {
                m_mw.showLegacyToolpathInfoDialog(*opt);
                return;
            }
        }
        QMessageBox::information(&m_mw, MainWindow::tr("Toolpath Summary"),
                                 MainWindow::tr("No native DegMill toolpaths calculated yet. Double-click a legacy .art reference to inspect its parameters."));
        return;
    }

    int activeTpId = toolpathId;
    if (activeTpId <= 0 && m_mw.m_toolpathDock) {
        activeTpId = m_mw.m_toolpathDock->selectedToolpathId();
    }

    auto* dlg = new ToolpathSummaryDialog(m_mw.m_document, m_mw.m_document.toolpaths(), activeTpId, &m_mw);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}

void CamUiController::onSaveToolpathsTemplate() {
    const auto& tps = m_mw.m_document.toolpaths();
    if (tps.empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Save Toolpath Template"),
                                 MainWindow::tr("There are no toolpaths in the project to save as template."));
        return;
    }

    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/ToolpathTemplates"), QDir::homePath()).toString();

    const QString filePath = QFileDialog::getSaveFileName(
        &m_mw,
        MainWindow::tr("Save Toolpaths as Template"),
        lastDir + QStringLiteral("/toolpaths_template.degtpl"),
        MainWindow::tr("DegMill Toolpath Template (*.degtpl);;JSON Files (*.json);;All Files (*)")
    );
    if (filePath.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/ToolpathTemplates"), QFileInfo(filePath).absolutePath());

    nlohmann::json root;
    root["format"] = "degmill_toolpath_template";
    root["version"] = 1;
    nlohmann::json tpArray = nlohmann::json::array();

    for (const auto& tp : tps) {
        cam::Toolpath templ = tp;
        templ.points.clear();
        templ.sourceVectorRefs.clear();
        templ.isCalculated = false;
        tpArray.push_back(templ.toJson());
    }
    root["toolpaths"] = tpArray;

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(&m_mw, MainWindow::tr("Error"),
                              MainWindow::tr("Failed to open file for writing: %1").arg(file.errorString()));
        return;
    }

    QTextStream out(&file);
    out << QString::fromStdString(root.dump(2));
    file.close();

    m_mw.statusBar()->showMessage(MainWindow::tr("Template saved successfully: %1 toolpath operation(s).").arg(tps.size()), 4000);
}

void CamUiController::onLoadToolpathTemplate() {
    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/ToolpathTemplates"), QDir::homePath()).toString();

    const QString filePath = QFileDialog::getOpenFileName(
        &m_mw,
        MainWindow::tr("Load Toolpath Template"),
        lastDir,
        MainWindow::tr("DegMill Toolpath Template (*.degtpl *.json);;All Files (*)")
    );
    if (filePath.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/ToolpathTemplates"), QFileInfo(filePath).absolutePath());

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::critical(&m_mw, MainWindow::tr("Error"),
                              MainWindow::tr("Failed to open template file: %1").arg(file.errorString()));
        return;
    }

    const QByteArray data = file.readAll();
    file.close();

    try {
        const auto root = nlohmann::json::parse(data.constData());
        if (!root.contains("toolpaths") || !root["toolpaths"].is_array()) {
            QMessageBox::warning(&m_mw, MainWindow::tr("Invalid Template"),
                                 MainWindow::tr("The selected file is not a valid DegMill toolpath template."));
            return;
        }

        auto currentTps = m_mw.m_document.toolpaths();
        int loadedCount = 0;
        int nextId = 1;
        for (const auto& tp : currentTps) {
            if (tp.id >= nextId) nextId = tp.id + 1;
        }

        for (const auto& j : root["toolpaths"]) {
            auto tp = cam::Toolpath::fromJson(j);
            tp.id = nextId++;
            tp.points.clear();
            tp.sourceVectorRefs.clear();
            tp.isCalculated = false;
            currentTps.push_back(std::move(tp));
            loadedCount++;
        }

        m_mw.m_document.setToolpaths(currentTps);
        if (m_mw.m_toolpathDock) {
            m_mw.m_toolpathDock->setToolpaths(currentTps);
        }
        if (m_mw.m_viewport2D) m_mw.m_viewport2D->setToolpaths(currentTps);
        if (m_mw.m_viewport3D) m_mw.m_viewport3D->setToolpaths(currentTps);
        m_mw.syncSaveToolpathsDialog();

        m_mw.statusBar()->showMessage(MainWindow::tr("Loaded %1 toolpath operation(s) from template.").arg(loadedCount), 4000);
    } catch (const std::exception& e) {
        QMessageBox::critical(&m_mw, MainWindow::tr("Template Error"),
                              MainWindow::tr("Failed to parse template: %1").arg(QString::fromUtf8(e.what())));
    }
}

void CamUiController::onRecalculateSelectedToolpath() {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolpathDock) return;
    const int selectedId = m_mw.m_toolpathDock->selectedToolpathId();
    if (selectedId <= 0) {
        QMessageBox::information(&m_mw, MainWindow::tr("Recalculate Toolpath"),
                                 MainWindow::tr("Please select a toolpath in the Toolpaths tree first."));
        return;
    }

    auto toolpaths = m_mw.m_document.toolpaths();
    auto it = std::find_if(toolpaths.begin(), toolpaths.end(),
                           [selectedId](const cam::Toolpath& tp) { return tp.id == selectedId; });
    if (it == toolpaths.end()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("Recalculate Toolpath"),
                             MainWindow::tr("Selected toolpath was not found in the active project."));
        return;
    }
    if (it->isLegacyReference) {
        QMessageBox::information(&m_mw, MainWindow::tr("Recalculate Toolpath"),
                                 MainWindow::tr("Legacy .art references are read-only and cannot be recalculated. Double-click to inspect parameters and create a native toolpath."));
        return;
    }

    const relief::HeightfieldMatrix compositeHf = m_mw.m_document.hasRelief() ? m_mw.m_document.compositeRelief() : relief::HeightfieldMatrix{};
    const relief::HeightfieldMatrix* hfPtr = compositeHf.empty() ? nullptr : &compositeHf;

    cam::Toolpath recalculated = *it;
    std::string errMsg;
    m_mw.showProgress(MainWindow::tr("Recalculating toolpath '%1'...").arg(QString::fromStdString(recalculated.name)), 30);
    if (!cam::CamEngine::recalculateToolpath(
            recalculated,
            m_mw.m_viewport2D ? m_mw.m_viewport2D->layers() : m_mw.m_document.layers(),
            hfPtr,
            m_mw.m_document.stock(),
            &toolpaths,
            &errMsg,
            &m_mw.m_document.bitmapLayers(),
            m_mw.m_document.activeBitmapLayerIndex())) {
        m_mw.hideProgress();
        QMessageBox::warning(&m_mw, MainWindow::tr("Recalculate Toolpath"),
                             QString::fromStdString(errMsg));
        return;
    }

    m_mw.pushToolpathUndo(MainWindow::tr("Recalculate %1").arg(QString::fromStdString(recalculated.name)));
    *it = std::move(recalculated);
    m_mw.m_document.setToolpaths(toolpaths);

    if (m_mw.m_toolpathDock) m_mw.m_toolpathDock->setToolpaths(m_mw.m_document.toolpaths(), selectedId);
    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setToolpaths(m_mw.m_document.toolpaths());
        m_mw.m_viewport2D->update();
    }
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setToolpaths(m_mw.m_document.toolpaths());
        m_mw.m_viewport3D->update();
    }
    m_mw.syncSaveToolpathsDialog();
    m_mw.updateTitle();
    m_mw.hideProgress(MainWindow::tr("Toolpath recalculated successfully."));
}

void CamUiController::onBatchCalculateToolpaths() {
    if (!m_mw.m_isModelOpen) return;
    auto toolpaths = m_mw.m_document.toolpaths();
    if (toolpaths.empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Batch Calculate Toolpaths"),
                                 MainWindow::tr("No toolpaths exist in the current model."));
        return;
    }

    QDialog dlg(&m_mw);
    dlg.setWindowTitle(MainWindow::tr("Batch Calculate Toolpaths"));
    dlg.setMinimumWidth(420);
    dlg.setMinimumHeight(340);

    auto* layout = new QVBoxLayout(&dlg);
    auto* lblHint = new QLabel(MainWindow::tr("Select the toolpaths to calculate / recalculate using current geometry:"), &dlg);
    lblHint->setWordWrap(true);
    layout->addWidget(lblHint);

    auto* listWidget = new QListWidget(&dlg);
    bool hasPending = false;
    int nativeCount = 0;
    for (const auto& tp : toolpaths) {
        if (tp.isLegacyReference) continue;
        ++nativeCount;
        if (!tp.isCalculated) {
            hasPending = true;
        }
    }
    if (nativeCount == 0) {
        QMessageBox::information(&m_mw, MainWindow::tr("Batch Calculate Toolpaths"),
                                 MainWindow::tr("No native DegMill toolpaths exist in the current model."));
        return;
    }
    for (const auto& tp : toolpaths) {
        if (tp.isLegacyReference) continue;
        const QString statusTag = tp.isCalculated ? MainWindow::tr("Calculated") : MainWindow::tr("Pending");
        const QString label = QStringLiteral("%1  [%2 - %3]")
            .arg(QString::fromStdString(tp.name))
            .arg(translatedStrategyName(tp.strategy))
            .arg(statusTag);
        auto* item = new QListWidgetItem(label, listWidget);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setData(Qt::UserRole, tp.id);
        const bool preCheck = hasPending ? !tp.isCalculated : true;
        item->setCheckState(preCheck ? Qt::Checked : Qt::Unchecked);
    }
    layout->addWidget(listWidget, 1);

    auto* rowSelect = new QHBoxLayout();
    auto* btnSelectAll = new QPushButton(MainWindow::tr("Select All"), &dlg);
    auto* btnSelectNone = new QPushButton(MainWindow::tr("Select None"), &dlg);
    rowSelect->addWidget(btnSelectAll);
    rowSelect->addWidget(btnSelectNone);
    rowSelect->addStretch();
    layout->addLayout(rowSelect);

    QObject::connect(btnSelectAll, &QPushButton::clicked, &dlg, [listWidget]() {
        for (int i = 0; i < listWidget->count(); ++i) {
            listWidget->item(i)->setCheckState(Qt::Checked);
        }
    });
    QObject::connect(btnSelectNone, &QPushButton::clicked, &dlg, [listWidget]() {
        for (int i = 0; i < listWidget->count(); ++i) {
            listWidget->item(i)->setCheckState(Qt::Unchecked);
        }
    });

    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    btnBox->button(QDialogButtonBox::Ok)->setText(MainWindow::tr("Calculate"));
    QObject::connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(btnBox);

    if (dlg.exec() != QDialog::Accepted) return;

    std::vector<int> targetIds;
    for (int i = 0; i < listWidget->count(); ++i) {
        auto* item = listWidget->item(i);
        if (item->checkState() == Qt::Checked) {
            targetIds.push_back(item->data(Qt::UserRole).toInt());
        }
    }
    if (targetIds.empty()) return;

    const relief::HeightfieldMatrix compositeHf = m_mw.m_document.hasRelief() ? m_mw.m_document.compositeRelief() : relief::HeightfieldMatrix{};
    const relief::HeightfieldMatrix* hfPtr = compositeHf.empty() ? nullptr : &compositeHf;
    const auto& curLayers = m_mw.m_viewport2D ? m_mw.m_viewport2D->layers() : m_mw.m_document.layers();

    int successCount = 0;
    QStringList failures;
    m_mw.pushToolpathUndo(MainWindow::tr("Batch Calculate Toolpaths (%1)").arg(targetIds.size()));

    for (size_t i = 0; i < targetIds.size(); ++i) {
        const int tpId = targetIds[i];
        m_mw.showProgress(MainWindow::tr("Calculating toolpath %1 of %2...").arg(i + 1).arg(targetIds.size()),
                     static_cast<int>(((i + 1) * 100) / targetIds.size()));
        auto it = std::find_if(toolpaths.begin(), toolpaths.end(),
                               [tpId](const cam::Toolpath& tp) { return tp.id == tpId; });
        if (it == toolpaths.end() || it->isLegacyReference) continue;

        std::string errMsg;
        if (cam::CamEngine::recalculateToolpath(
                *it,
                curLayers,
                hfPtr,
                m_mw.m_document.stock(),
                &toolpaths,
                &errMsg,
                &m_mw.m_document.bitmapLayers(),
                m_mw.m_document.activeBitmapLayerIndex())) {
            ++successCount;
        } else {
            failures << QStringLiteral("- %1: %2")
                .arg(QString::fromStdString(it->name))
                .arg(QString::fromStdString(errMsg));
        }
    }

    if (successCount == 0 && !m_mw.m_globalUndoHistory.empty()) {
        m_mw.m_globalUndoHistory.pop_back();
    } else if (successCount > 0) {
        m_mw.m_document.setToolpaths(toolpaths);
        const int keepSel = m_mw.m_toolpathDock ? m_mw.m_toolpathDock->selectedToolpathId() : -1;
        if (m_mw.m_toolpathDock) m_mw.m_toolpathDock->setToolpaths(m_mw.m_document.toolpaths(), keepSel);
        if (m_mw.m_viewport2D) {
            m_mw.m_viewport2D->setToolpaths(m_mw.m_document.toolpaths());
            m_mw.m_viewport2D->update();
        }
        if (m_mw.m_viewport3D) {
            m_mw.m_viewport3D->setToolpaths(m_mw.m_document.toolpaths());
            m_mw.m_viewport3D->update();
        }
        m_mw.syncSaveToolpathsDialog();
        m_mw.updateTitle();
    }

    m_mw.hideProgress(MainWindow::tr("Batch calculation finished: %1/%2 succeeded.").arg(successCount).arg(targetIds.size()));
    if (!failures.isEmpty()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("Batch Calculate Warnings"),
                             MainWindow::tr("Some toolpaths could not be calculated:\n\n%1").arg(failures.join('\n')));
    }
}

void CamUiController::setupSimulationUI() {
    m_mw.m_simulationPlayer = std::make_unique<cam::SimulationPlayer>(&m_mw);
    if (m_mw.m_viewport3D) {
        m_mw.m_simControlWidget = new SimulationControlWidget(m_mw.m_viewport3D);
        m_mw.m_simControlWidget->setPlayer(m_mw.m_simulationPlayer.get());
        m_mw.m_simControlWidget->hide();

        QObject::connect(m_mw.m_simControlWidget, &SimulationControlWidget::closed, &m_mw, [this] {
            if (m_mw.m_simulationPlayer) m_mw.m_simulationPlayer->stop();
            if (m_mw.m_viewport3D) m_mw.m_viewport3D->setActiveCutter(false);
            if (m_mw.m_simControlWidget) m_mw.m_simControlWidget->hide();
        });

        QObject::connect(m_mw.m_viewport3D, &Viewport3D::wasteMaterialClicked,
                &m_mw, &MainWindow::onWasteMaterialClicked);
    }

    QObject::connect(m_mw.m_simulationPlayer.get(), &cam::SimulationPlayer::cutterPositionChanged,
            &m_mw, [this](double x, double y, double z, const db::ToolDefinition& tool) {
                if (m_mw.m_viewport3D) {
                    m_mw.m_viewport3D->setActiveCutter(true, x, y, z, tool);
                }
            });

    QObject::connect(m_mw.m_simulationPlayer.get(), &cam::SimulationPlayer::blockUpdated,
            &m_mw, [this] {
                if (m_mw.m_viewport3D) {
                    m_mw.m_viewport3D->updateSimulationGeometry();
                }
            });

    QObject::connect(m_mw.m_simulationPlayer.get(), &cam::SimulationPlayer::simulationFinished,
            &m_mw, [this] {
                if (m_mw.m_viewport3D) {
                    m_mw.m_viewport3D->setActiveCutter(false);
                }
                m_mw.updateSimulationStateUI();
                m_mw.statusBar()->showMessage(MainWindow::tr("Toolpath simulation finished."), 4000);
            });

    QObject::connect(m_mw.m_simulationPlayer.get(), &cam::SimulationPlayer::stateChanged,
            &m_mw, [this](cam::SimulationState state) {
                if (state == cam::SimulationState::Idle || state == cam::SimulationState::Finished) {
                    if (m_mw.m_viewport3D) m_mw.m_viewport3D->setActiveCutter(false);
                }
            });
}

void CamUiController::updateSimulationStateUI() {
    const bool hasBlock = (m_mw.m_simulationBlock != nullptr);

    // Initial 3 buttons (plus custom Select) are always enabled per DegMill spec
    if (m_mw.m_actSimAnimated) m_mw.m_actSimAnimated->setEnabled(true);
    if (m_mw.m_actSimFast) m_mw.m_actSimFast->setEnabled(true);
    if (m_mw.m_actSimAll) m_mw.m_actSimAll->setEnabled(true);
    if (m_mw.m_actSimSelect) m_mw.m_actSimSelect->setEnabled(true);

    // Post-simulation tools only enabled once a simulation block has been created
    if (m_mw.m_actResetSimulation) m_mw.m_actResetSimulation->setEnabled(hasBlock);
    if (m_mw.m_actDeleteSimulation) m_mw.m_actDeleteSimulation->setEnabled(hasBlock);
    if (m_mw.m_actDeleteWasteMaterial) {
        m_mw.m_actDeleteWasteMaterial->setEnabled(hasBlock);
        if (!hasBlock) {
            m_mw.m_actDeleteWasteMaterial->setChecked(false);
            if (m_mw.m_viewport3D) m_mw.m_viewport3D->setDeleteWasteToolActive(false);
        }
    }
    if (m_mw.m_actCreateReliefFromSim) m_mw.m_actCreateReliefFromSim->setEnabled(hasBlock);
}

bool CamUiController::ensureSimulationBlock() {
    if (m_mw.m_simulationBlock) {
        return true;
    }

    const auto& stock = m_mw.m_document.stock();
    double minZ = 0.0;
    double maxZ = 0.0;
    int pxX = 1000;
    int pxY = 1000;

    const auto& stack = m_mw.m_document.reliefStack();
    if (!stack.empty()) {
        const auto& comp = stack.cachedComposite();
        if (!comp.empty()) {
            minZ = comp.minZ();
            maxZ = comp.maxZ();
            pxX = stack.width();
            pxY = stack.height();
        }
    } else {
        minZ = -stock.thickness;
        maxZ = 0.0;
    }

    bool hasSelectedVector = false;
    if (m_mw.m_viewport2D && !m_mw.m_viewport2D->selectedPolylineIndices().empty()) {
        hasSelectedVector = true;
    }

    SimulationDialog dlg(&m_mw, stock, minZ, maxZ, pxX, pxY, hasSelectedVector);
    if (dlg.exec() != QDialog::Accepted) {
        return false;
    }

    SimulationParams params = dlg.getParams();
    m_mw.m_simulationBlock = std::make_unique<cam::SimulationBlock>(stock, params.zTop, params.zBottom, params.resolutionMm);
    if (m_mw.m_simulationPlayer) {
        m_mw.m_simulationPlayer->setSimulationBlock(m_mw.m_simulationBlock.get());
    }
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setSimulationBlock(m_mw.m_simulationBlock.get());
        m_mw.m_viewport3D->setShowSimulation(true);
        m_mw.m_viewport3D->setShowStockBlock(true);
        if (m_mw.m_actStockBlock) {
            m_mw.m_actStockBlock->setChecked(true);
        }
        m_mw.m_viewport3D->updateSimulationGeometry();
    }
    m_mw.setViewCurrentIndex(1); // Switch to 3D tab
    m_mw.updateSimulationStateUI();
    return true;
}

bool CamUiController::runFastSimulationBatch(
    const QString& progressTitle,
    const std::vector<const cam::Toolpath*>& toolpaths
) {
    m_mw.showProgress(progressTitle, 0);
    m_mw.m_cancelCalculationRequested = false;

    QElapsedTimer uiTimer;
    uiTimer.start();

    size_t totalPoints = 0;
    for (const auto* tp : toolpaths) {
        if (tp && !tp->isLegacyReference) {
            totalPoints += tp->points.size();
        }
    }
    totalPoints = std::max<size_t>(1, totalPoints);
    size_t completedPoints = 0;

    for (const auto* tp : toolpaths) {
        if (!tp || tp->isLegacyReference) continue;
        if (m_mw.m_cancelCalculationRequested.load()) break;

        auto progressCb = [&](int current, int /*total*/) {
            if (uiTimer.elapsed() >= 40) {
                uiTimer.restart();
                const size_t done = completedPoints + static_cast<size_t>(std::max(0, current));
                const int pct = std::clamp(static_cast<int>((done * 100) / totalPoints), 0, 99);
                m_mw.showProgress(progressTitle, pct);
            }
        };

        auto cancelCheck = [&]() -> bool {
            if (m_mw.m_cancelCalculationRequested.load()) {
                return true;
            }
            if (uiTimer.elapsed() >= 40) {
                uiTimer.restart();
                QApplication::processEvents();
            }
            return m_mw.m_cancelCalculationRequested.load();
        };

        m_mw.m_simulationBlock->applyToolpath(*tp, progressCb, cancelCheck);
        completedPoints += tp->points.size();
    }

    if (m_mw.m_cancelCalculationRequested.load()) {
        m_mw.hideProgress();
        m_mw.statusBar()->showMessage(MainWindow::tr("Simulation cancelled by user."), 4000);
        return false;
    }

    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setShowSimulation(true);
        m_mw.m_viewport3D->updateSimulationGeometry();
        m_mw.m_viewport3D->update();
    }
    m_mw.hideProgress();
    m_mw.updateSimulationStateUI();
    QCoreApplication::processEvents();
    return true;
}

void CamUiController::onSimulateToolpath(bool animated) {
    const auto& toolpaths = m_mw.m_document.toolpaths();
    if (toolpaths.empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Simulation"),
                                 MainWindow::tr("No toolpaths available in the project to simulate."));
        return;
    }

    int selectedId = m_mw.m_toolpathDock ? m_mw.m_toolpathDock->selectedToolpathId() : 0;
    if (selectedId <= 0 && m_mw.m_viewport2D) {
        selectedId = m_mw.m_viewport2D->selectedToolpathId();
    }
    const cam::Toolpath* targetTp = nullptr;

    if (selectedId > 0) {
        for (const auto& tp : toolpaths) {
            if (tp.id == selectedId) {
                targetTp = &tp;
                break;
            }
        }
    }

    if (!targetTp) {
        for (const auto& tp : toolpaths) {
            if (!tp.isLegacyReference) {
                targetTp = &tp;
                break;
            }
        }
    }
    if (!targetTp || targetTp->isLegacyReference) {
        QMessageBox::information(&m_mw, MainWindow::tr("Simulation"),
                                 MainWindow::tr("Legacy .art references are read-only and cannot be simulated. Create a native DegMill toolpath first."));
        return;
    }

    if (!m_mw.ensureSimulationBlock()) {
        return;
    }

    m_mw.setViewCurrentIndex(1);

    if (animated) {
        if (m_mw.m_simulationPlayer) {
            m_mw.m_simulationPlayer->loadToolpaths({*targetTp});
            if (m_mw.m_simControlWidget) {
                m_mw.m_simControlWidget->adjustSize();
                m_mw.m_simControlWidget->move(std::max(20, (m_mw.m_viewport3D->width() - m_mw.m_simControlWidget->width()) / 2), 20);
                m_mw.m_simControlWidget->show();
                m_mw.m_simControlWidget->raise();
            }
            m_mw.statusBar()->showMessage(MainWindow::tr("Simulation ready for '%1'. Press Play to start.")
                                     .arg(QString::fromStdString(targetTp->name)), 4000);
        }
    } else {
        if (!runFastSimulationBatch(
                MainWindow::tr("Calculating fast toolpath simulation..."),
                {targetTp})) {
            return;
        }
        m_mw.statusBar()->showMessage(MainWindow::tr("Fast simulation completed for '%1'.")
                                 .arg(QString::fromStdString(targetTp->name)), 4000);
    }
}

void CamUiController::onSimulateAllToolpaths() {
    const auto& toolpaths = m_mw.m_document.toolpaths();
    std::vector<const cam::Toolpath*> nativeTps;
    nativeTps.reserve(toolpaths.size());
    for (const auto& tp : toolpaths) {
        if (!tp.isLegacyReference) {
            nativeTps.push_back(&tp);
        }
    }
    if (nativeTps.empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Simulation"),
                                 MainWindow::tr("No native DegMill toolpaths available in the project to simulate."));
        return;
    }

    if (!m_mw.ensureSimulationBlock()) {
        return;
    }

    m_mw.setViewCurrentIndex(1);

    if (!runFastSimulationBatch(MainWindow::tr("Simulating all toolpaths..."), nativeTps)) {
        return;
    }
    m_mw.statusBar()->showMessage(MainWindow::tr("Simulated all %1 toolpaths.")
                             .arg(nativeTps.size()), 4000);
}

void CamUiController::onSimulateSelectToolpaths() {
    const auto& toolpaths = m_mw.m_document.toolpaths();
    bool hasNative = false;
    for (const auto& tp : toolpaths) {
        if (!tp.isLegacyReference) { hasNative = true; break; }
    }
    if (!hasNative) {
        QMessageBox::information(&m_mw, MainWindow::tr("Simulation"),
                                 MainWindow::tr("No native DegMill toolpaths available in the project to simulate."));
        return;
    }

    std::vector<int> preselected;
    int curSel = m_mw.m_toolpathDock ? m_mw.m_toolpathDock->selectedToolpathId() : 0;
    if (curSel <= 0 && m_mw.m_viewport2D) {
        curSel = m_mw.m_viewport2D->selectedToolpathId();
    }
    if (curSel > 0) preselected.push_back(curSel);

    SimulationSelectDialog dlg(&m_mw, toolpaths, preselected);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    auto selectedIds = dlg.getSelectedToolpathIds();
    if (selectedIds.empty()) {
        return;
    }

    std::vector<cam::Toolpath> targetTps;
    targetTps.reserve(selectedIds.size());
    for (int id : selectedIds) {
        for (const auto& tp : toolpaths) {
            if (tp.id == id) {
                targetTps.push_back(tp);
                break;
            }
        }
    }

    if (targetTps.empty()) return;

    if (!m_mw.ensureSimulationBlock()) {
        return;
    }

    m_mw.setViewCurrentIndex(1);

    if (dlg.getRunMode() == SimulationRunMode::Animated) {
        if (m_mw.m_simulationPlayer) {
            m_mw.m_simulationPlayer->loadToolpaths(targetTps);
            if (m_mw.m_simControlWidget) {
                m_mw.m_simControlWidget->adjustSize();
                m_mw.m_simControlWidget->move(std::max(20, (m_mw.m_viewport3D->width() - m_mw.m_simControlWidget->width()) / 2), 20);
                m_mw.m_simControlWidget->show();
                m_mw.m_simControlWidget->raise();
            }
            m_mw.statusBar()->showMessage(MainWindow::tr("Simulation ready for %1 toolpaths. Press Play to start.")
                                     .arg(targetTps.size()), 4000);
        }
    } else {
        std::vector<const cam::Toolpath*> targetPtrs;
        targetPtrs.reserve(targetTps.size());
        for (const auto& tp : targetTps) {
            targetPtrs.push_back(&tp);
        }
        if (!runFastSimulationBatch(MainWindow::tr("Simulating selected toolpaths..."), targetPtrs)) {
            return;
        }
        m_mw.statusBar()->showMessage(MainWindow::tr("Simulated %1 selected toolpaths.")
                                 .arg(targetTps.size()), 4000);
    }
}

void CamUiController::onResetSimulation() {
    if (!m_mw.m_simulationBlock) return;

    if (m_mw.m_simulationPlayer) {
        m_mw.m_simulationPlayer->stop();
    }
    if (m_mw.m_simControlWidget) {
        m_mw.m_simControlWidget->hide();
    }
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setActiveCutter(false);
        m_mw.m_viewport3D->setDeleteWasteToolActive(false);
    }
    if (m_mw.m_actDeleteWasteMaterial) {
        m_mw.m_actDeleteWasteMaterial->setChecked(false);
    }

    m_mw.m_simulationBlock->reset();
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setShowSimulation(true);
        m_mw.m_viewport3D->updateSimulationGeometry();
    }
    m_mw.updateSimulationStateUI();
    m_mw.statusBar()->showMessage(MainWindow::tr("Simulation block reset to virgin stock."), 4000);
}

void CamUiController::onDeleteSimulation() {
    if (m_mw.m_simulationPlayer) {
        m_mw.m_simulationPlayer->stop();
    }
    if (m_mw.m_simControlWidget) {
        m_mw.m_simControlWidget->hide();
    }
    if (m_mw.m_viewport3D) {
        m_mw.m_viewport3D->setActiveCutter(false);
        m_mw.m_viewport3D->setDeleteWasteToolActive(false);
        m_mw.m_viewport3D->setShowSimulation(false);
        m_mw.m_viewport3D->setSimulationBlock(nullptr);
    }
    if (m_mw.m_actDeleteWasteMaterial) {
        m_mw.m_actDeleteWasteMaterial->setChecked(false);
    }

    m_mw.m_simulationBlock.reset();
    m_mw.updateSimulationStateUI();
    m_mw.statusBar()->showMessage(MainWindow::tr("Simulation block deleted."), 4000);
}

void CamUiController::onCreateReliefFromSimulation() {
    if (!m_mw.m_simulationBlock) return;

    m_mw.pushReliefUndo(MainWindow::tr("Create Relief from Simulation"));

    auto reliefLayer = m_mw.m_simulationBlock->toReliefLayer("Simulation Relief");
    m_mw.m_document.reliefStack().addLayer(std::make_shared<relief::ReliefLayer>(std::move(reliefLayer)));
    m_mw.m_document.reliefStack().invalidateComposite();
    m_mw.m_document.markDirty();

    m_mw.syncReliefToViewport();
    if (m_mw.m_reliefLayersDock) {
        m_mw.m_reliefLayersDock->refresh();
    }
    m_mw.updateTitle();
    m_mw.statusBar()->showMessage(MainWindow::tr("Created new relief layer from simulation."), 4000);
}

void CamUiController::onDeleteWasteMaterial() {
    if (!m_mw.m_simulationBlock || !m_mw.m_viewport3D) return;

    bool active = m_mw.m_actDeleteWasteMaterial ? m_mw.m_actDeleteWasteMaterial->isChecked() : false;
    m_mw.m_viewport3D->setDeleteWasteToolActive(active);

    if (active) {
        m_mw.setViewCurrentIndex(1);
        m_mw.statusBar()->showMessage(MainWindow::tr("Waste Material Removal active: Click on scrap / cutoff material in 3D View to delete."), 6000);
    } else {
        m_mw.statusBar()->showMessage(MainWindow::tr("Waste Material Removal deactivated."), 3000);
    }
}

void CamUiController::onWasteMaterialClicked(double worldX, double worldY) {
    if (!m_mw.m_simulationBlock || !m_mw.m_viewport3D) return;

    bool changed = m_mw.m_simulationBlock->deleteWasteMaterial(worldX, worldY, false);
    if (changed) {
        m_mw.m_viewport3D->updateSimulationGeometry();
        m_mw.statusBar()->showMessage(MainWindow::tr("Waste material removed at (%1, %2).")
                                 .arg(worldX, 0, 'f', 1)
                                 .arg(worldY, 0, 'f', 1), 4000);
    } else {
        m_mw.statusBar()->showMessage(MainWindow::tr("No disconnected waste material found at click location."), 3000);
    }
}

} // namespace degmill::ui
