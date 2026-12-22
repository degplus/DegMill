// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "FileProjectController.hpp"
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
#include "core/StartupFileHelper.hpp"
#include "geometry/CadFileIO.hpp"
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

bool FileProjectController::maybeSave() {
    if (!m_mw.m_isModelOpen || !m_mw.m_document.isDirty()) return true;

    const auto result = QMessageBox::question(&m_mw,
        MainWindow::tr("Unsaved Changes"),
        MainWindow::tr("'%1' has unsaved changes.\nSave before closing?")
            .arg(m_mw.m_document.displayName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);

    if (result == QMessageBox::Save) {
        m_mw.onSaveProject();
        return !m_mw.m_document.isDirty();
    }
    return result == QMessageBox::Discard;
}

void FileProjectController::onNewProject() {
    if (!m_mw.maybeSave()) return;

    ModelSetupDialog dlg(&m_mw, m_mw.m_document.stock());
    if (dlg.exec() != QDialog::Accepted) return;

    m_mw.onDeleteSimulation();
    m_mw.m_document.newDocument(dlg.getStockMaterial());
    m_mw.switchToWorkspace();
}

void FileProjectController::onOpenProject() {
    if (!m_mw.maybeSave()) return;

    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/OpenProject"), QDir::homePath()).toString();

    const QString path = QFileDialog::getOpenFileName(&m_mw,
        MainWindow::tr("Open Project"), lastDir,
        MainWindow::tr("All Supported (*.deg *.art *.dxf *.svg);;DegMill (*.deg);;Legacy Project (*.art);;DXF (*.dxf);;SVG (*.svg);;All Files (*)"));
    if (path.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/OpenProject"), QFileInfo(path).absolutePath());
    m_mw.onOpenRecentProject(path);
}

void FileProjectController::openFileFromShell(const QString& filePath, bool confirmUnsaved) {
    QString err;
    const QString resolved = core::resolveStartupProjectPath(filePath, &err);
    if (resolved.isEmpty()) {
        if (!err.isEmpty()) {
            QMessageBox::warning(&m_mw, MainWindow::tr("Open Project"), err);
        }
        return;
    }
    if (confirmUnsaved && m_mw.m_isModelOpen && !m_mw.maybeSave()) {
        return;
    }
    m_mw.onOpenRecentProject(resolved);
}

void FileProjectController::onOpenRecentProject(const QString& path) {
    m_mw.onDeleteSimulation();
    bool loaded = false;
    const auto detectedFmt = geometry::CadFileIO::detectVectorFileFormat(path.toStdString());
    if (detectedFmt == geometry::DetectedVectorFileFormat::LegacyArt) {
        io::LegacyArtModelInfo info;
        std::string err;
        if (!io::LegacyArtReader::inspectArtFile(path.toStdString(), info, &err)) {
            QMessageBox::critical(&m_mw, MainWindow::tr("Error"),
                MainWindow::tr("Failed to parse legacy .art project:\n") + QString::fromStdString(err));
            return;
        }

        bool importModelSetup = true;
        bool importVectors = true;
        bool importRelief = info.hasRelief;
        bool importToolpaths = info.hasToolpaths;

        if (LegacyArtImportDialog::isAssistantEnabled()) {
            LegacyArtImportDialog dlg(&m_mw, path, info, LegacyArtImportMode::FullProjectOpen);
            if (dlg.exec() != QDialog::Accepted) {
                return;
            }
            importModelSetup = dlg.importModelSetup();
            importVectors = dlg.importVectors();
            importRelief = dlg.importRelief();
            importToolpaths = dlg.importToolpaths();
        }
        std::vector<core::VectorLayer> layers;
        std::vector<io::LegacyArtReliefLayerInfo> artReliefs;
        std::vector<cam::Toolpath> artToolpaths;
        if (importVectors) {
            if (!io::LegacyArtReader::loadArtFileLayers(path.toStdString(), info, layers, nullptr, &err)) {
                QMessageBox::critical(&m_mw, MainWindow::tr("Error"),
                    MainWindow::tr("Failed to open legacy .art project:\n") + QString::fromStdString(err));
                return;
            }
        }
        if (importRelief) {
            io::LegacyArtReader::loadArtFileAllReliefLayers(path.toStdString(), info, artReliefs, &err);
        }

        if (importModelSetup || !m_mw.m_isModelOpen) {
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
        }

        if (importVectors) {
            m_mw.m_document.layers() = std::move(layers);
        }

        if (importToolpaths) {
            io::LegacyArtReader::loadArtFileToolpathReferences(
                path.toStdString(), info, m_mw.m_document.layers(), artToolpaths, &err);
        }

        if (importRelief && !artReliefs.empty()) {
            m_mw.pushReliefUndo(MainWindow::tr("Import Legacy Relief Layers"));
            if (info.widthPoints > 0 && info.heightPoints > 0) {
                m_mw.m_document.reliefStack().setDimensions(
                    info.widthPoints,
                    info.heightPoints,
                    info.physicalWidthMm,
                    info.physicalHeightMm
                );
            }
            for (auto& arl : artReliefs) {
                if (arl.matrix.empty()) continue;
                auto rLayer = std::make_shared<relief::ReliefLayer>(
                    arl.name.empty() ? "Imported Relief" : arl.name,
                    std::move(arl.matrix),
                    arl.blendMode,
                    1.0f,
                    arl.isVisible
                );
                rLayer->setSide(arl.isBackRelief ? relief::ReliefSide::Back : relief::ReliefSide::Front);
                m_mw.m_document.reliefStack().addLayer(rLayer);
            }
            m_mw.m_document.reliefStack().setActiveSide(relief::ReliefSide::Front);
            m_mw.syncReliefToViewport();
            if (m_mw.m_reliefLayersDock) m_mw.m_reliefLayersDock->refresh();
        }

        if (importToolpaths && !artToolpaths.empty()) {
            for (auto& tp : artToolpaths) {
                m_mw.m_document.addToolpath(std::move(tp));
            }
        }
        m_mw.m_document.setProjectName(QFileInfo(path).baseName());
        loaded = true;
    } else if (detectedFmt == geometry::DetectedVectorFileFormat::Dxf ||
               detectedFmt == geometry::DetectedVectorFileFormat::Svg) {
        VectorImportDialog dlg(
            path,
            m_mw.m_document.stock(),
            core::AppSettings::instance().data().defaultImportUnit,
            m_mw.m_isLightTheme,
            false,
            &m_mw
        );
        if (dlg.exec() != QDialog::Accepted) return;

        auto layers = dlg.importedLayers();
        core::BoundingBox2D bbox;
        for (const auto& l : layers) {
            for (const auto& p : l.polylines) {
                bbox.expandToInclude(p.boundingBox());
            }
        }
        core::StockMaterial stock;
        if (bbox.isValid) {
            stock.width = std::max(100.0, bbox.width() + 20.0);
            stock.height = std::max(100.0, bbox.height() + 20.0);
        } else {
            stock.width = 150.0;
            stock.height = 150.0;
        }
        stock.thickness = 15.0;

        if (bbox.isValid && dlg.placement() == VectorImportPlacement::AtOrigin) {
            stock.origin = core::OriginPosition::Center;
        }
        if (bbox.isValid && dlg.placement() != VectorImportPlacement::KeepOriginal) {
            const core::Point2D dstCenter = (dlg.placement() == VectorImportPlacement::AtOrigin)
                ? core::Point2D(0.0, 0.0)
                : stock.physicalBounds().center();
            const core::Point2D srcCenter = bbox.center();
            const double dx = dstCenter.x - srcCenter.x;
            const double dy = dstCenter.y - srcCenter.y;
            for (auto& l : layers) {
                for (auto& poly : l.polylines) {
                    for (auto& node : poly.nodes()) {
                        node.point.x += dx;
                        node.point.y += dy;
                        if (node.hasHandleIn) { node.handleIn.x += dx; node.handleIn.y += dy; }
                        if (node.hasHandleOut) { node.handleOut.x += dx; node.handleOut.y += dy; }
                    }
                }
            }
        }

        m_mw.m_document.newDocument(stock);
        m_mw.m_document.layers() = std::move(layers);
        m_mw.m_document.setProjectName(QFileInfo(path).baseName());
        loaded = true;
    } else {
        const auto progressCb = [this](int pct, const QString& stage) {
            m_mw.showProgress(stage, pct, false, true);
        };
        const bool ok = m_mw.m_document.loadFromFile(path, progressCb);
        m_mw.hideProgress(ok ? MainWindow::tr("Loaded project: %1").arg(QFileInfo(path).fileName()) : QString());
        if (!ok) {
            QMessageBox::critical(&m_mw, MainWindow::tr("Error"),
                MainWindow::tr("Failed to open project:\n") + m_mw.m_document.errorMessage());
            return;
        }
        loaded = true;
    }

    if (!loaded) return;

    m_mw.recordRecentProject(path);

    m_mw.switchToWorkspace();
}

void FileProjectController::recordRecentProject(const QString& path) {
    if (path.isEmpty()) return;
    core::ProjectDocument::addRecentFile(path);
    if (m_mw.m_startView) {
        m_mw.m_startView->refreshRecentProjects();
    }
}

void FileProjectController::updateRecentFilesMenu() {
    if (!m_mw.m_recentFilesMenu) return;
    m_mw.m_recentFilesMenu->clear();

    const QStringList files = core::ProjectDocument::recentFiles();

    if (files.isEmpty()) {
        auto* noRecentAct = m_mw.m_recentFilesMenu->addAction(MainWindow::tr("No Recent Files"));
        noRecentAct->setEnabled(false);
        return;
    }

    int count = 0;
    const int maxRecent = std::max(1, core::AppSettings::instance().data().maxRecentFiles);
    for (const QString& filePath : files) {
        if (filePath.isEmpty()) continue;
        QFileInfo fi(filePath);
        QString text = QStringLiteral("&%1 %2").arg(count + 1).arg(fi.fileName());
        auto* act = m_mw.m_recentFilesMenu->addAction(text, &m_mw, [this, filePath]() {
            if (!m_mw.maybeSave()) return;
            m_mw.onOpenRecentProject(filePath);
        });
        act->setToolTip(filePath);
        act->setStatusTip(filePath);
        count++;
        if (count >= maxRecent) break;
    }

    m_mw.m_recentFilesMenu->addSeparator();
    m_mw.m_recentFilesMenu->addAction(MainWindow::tr("Clear Recent Files"), &m_mw, &MainWindow::clearRecentFiles);
}

void FileProjectController::clearRecentFiles() {
    QSettings settings = core::AppSettings::createSettings();
    settings.remove(QStringLiteral("recentProjects"));
    if (m_mw.m_startView) {
        m_mw.m_startView->refreshRecentProjects();
    }
}

void FileProjectController::onImportVectors() {
    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/ImportVectors"), QDir::homePath()).toString();

    const QString path = QFileDialog::getOpenFileName(&m_mw,
        MainWindow::tr("Import Vectors"), lastDir,
        MainWindow::tr("All Supported (*.dxf *.svg *.art);;DXF (*.dxf);;SVG (*.svg);;Legacy Project (*.art);;All Files (*)"));
    if (path.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/ImportVectors"), QFileInfo(path).absolutePath());

    std::vector<core::VectorLayer> importedLayers;
    bool keepFileLayers = true;
    VectorImportPlacement chosenPlacement = VectorImportPlacement::KeepOriginal;
    if (geometry::CadFileIO::detectVectorFileFormat(path.toStdString()) == geometry::DetectedVectorFileFormat::LegacyArt) {
        io::LegacyArtModelInfo info;
        std::string err;
        if (!io::LegacyArtReader::inspectArtFile(path.toStdString(), info, &err)) {
            QMessageBox::critical(&m_mw, MainWindow::tr("Import Error"),
                MainWindow::tr("Failed to read legacy .art project info:\n") + QString::fromStdString(err));
            return;
        }

        bool importVectors = true;
        if (LegacyArtImportDialog::isAssistantEnabled()) {
            LegacyArtImportDialog dlg(&m_mw, path, info, LegacyArtImportMode::VectorImportOnly);
            if (dlg.exec() != QDialog::Accepted) {
                return;
            }
            importVectors = dlg.importVectors();
        }

        if (!importVectors) {
            return;
        }

        if (!io::LegacyArtReader::loadArtFileLayers(path.toStdString(), info, importedLayers, &err)) {
            QMessageBox::critical(&m_mw, MainWindow::tr("Import Error"),
                MainWindow::tr("Failed to import legacy .art vectors:\n") + QString::fromStdString(err));
            return;
        }
    } else {
        VectorImportDialog dlg(
            path,
            m_mw.m_document.stock(),
            core::AppSettings::instance().data().defaultImportUnit,
            m_mw.m_isLightTheme,
            m_mw.m_isModelOpen,
            &m_mw
        );
        if (dlg.exec() != QDialog::Accepted) {
            return;
        }
        importedLayers = dlg.importedLayers();
        keepFileLayers = dlg.keepFileLayers();
        chosenPlacement = dlg.placement();
    }

    if (importedLayers.empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Import Vectors"),
            MainWindow::tr("No vectors were found in the selected file."));
        return;
    }

    if (!m_mw.m_isModelOpen) {
        core::BoundingBox2D bbox;
        for (const auto& l : importedLayers) {
            for (const auto& p : l.polylines) {
                bbox.expandToInclude(p.boundingBox());
            }
        }
        core::StockMaterial stock;
        if (bbox.isValid) {
            stock.width = std::max(100.0, bbox.width() + 20.0);
            stock.height = std::max(100.0, bbox.height() + 20.0);
        } else {
            stock.width = 150.0;
            stock.height = 150.0;
        }
        stock.thickness = 15.0;

        if (bbox.isValid && chosenPlacement == VectorImportPlacement::AtOrigin) {
            stock.origin = core::OriginPosition::Center;
        }
        if (bbox.isValid && chosenPlacement != VectorImportPlacement::KeepOriginal) {
            const core::Point2D dstCenter = (chosenPlacement == VectorImportPlacement::AtOrigin)
                ? core::Point2D(0.0, 0.0)
                : stock.physicalBounds().center();
            const core::Point2D srcCenter = bbox.center();
            const double dx = dstCenter.x - srcCenter.x;
            const double dy = dstCenter.y - srcCenter.y;
            for (auto& l : importedLayers) {
                for (auto& poly : l.polylines) {
                    for (auto& node : poly.nodes()) {
                        node.point.x += dx;
                        node.point.y += dy;
                        if (node.hasHandleIn) { node.handleIn.x += dx; node.handleIn.y += dy; }
                        if (node.hasHandleOut) { node.handleOut.x += dx; node.handleOut.y += dy; }
                    }
                }
            }
        }

        m_mw.m_document.newDocument(stock);
        m_mw.m_document.layers() = std::move(importedLayers);
        m_mw.m_document.setProjectName(QFileInfo(path).baseName());
        m_mw.switchToWorkspace();
    } else {
        if (m_mw.m_viewport2D) {
            m_mw.m_document.layers() = m_mw.m_viewport2D->layers();
            m_mw.m_viewport2D->pushUndoState();
        }
        size_t totalVectors = 0;
        std::vector<Viewport2D::MultiLayerVectorRef> newRefs;
        if (!keepFileLayers && !m_mw.m_document.layers().empty()) {
            const size_t activeIdx = m_mw.m_viewport2D
                ? std::min(m_mw.m_viewport2D->activeLayerIndex(), m_mw.m_document.layers().size() - 1)
                : 0;
            auto& targetLayer = m_mw.m_document.layers()[activeIdx];
            for (const auto& layer : importedLayers) {
                for (const auto& p : layer.polylines) {
                    const size_t polyIdx = targetLayer.polylines.size();
                    targetLayer.polylines.push_back(p);
                    newRefs.push_back(Viewport2D::MultiLayerVectorRef{activeIdx, polyIdx});
                    totalVectors++;
                }
            }
        } else {
            for (const auto& layer : importedLayers) {
                const size_t layerIdx = m_mw.m_document.layers().size();
                for (size_t pi = 0; pi < layer.polylines.size(); ++pi) {
                    newRefs.push_back(Viewport2D::MultiLayerVectorRef{layerIdx, pi});
                }
                totalVectors += layer.polylines.size();
                m_mw.m_document.addLayer(layer);
            }
        }
        m_mw.syncDocumentToViewport(false);
        if (m_mw.m_viewport2D && !newRefs.empty()) {
            m_mw.m_viewport2D->setSelectedVectorRefs(newRefs);
        }
        m_mw.m_document.markDirty();
        m_mw.statusBar()->showMessage(MainWindow::tr("Imported %1 vector(s) from %2")
            .arg(totalVectors).arg(QFileInfo(path).fileName()), 5000);
    }
}

void FileProjectController::onVectorLibrary() {
    if (!m_mw.m_isModelOpen || !m_mw.m_viewport2D) return;
    const auto selectedPolys = m_mw.m_viewport2D->getSelectedPolylines();
    VectorLibraryDialog dlg(
        m_mw.m_document.stock(),
        core::AppSettings::instance().data().defaultImportUnit,
        selectedPolys,
        m_mw.m_isLightTheme,
        &m_mw
    );
    if (dlg.exec() != QDialog::Accepted) return;

    auto layers = dlg.layersToInsert();
    if (layers.empty()) return;

    m_mw.m_document.layers() = m_mw.m_viewport2D->layers();
    m_mw.m_viewport2D->pushUndoState();

    std::vector<Viewport2D::MultiLayerVectorRef> insertedRefs;
    size_t count = 0;

    if (dlg.insertIntoNewLayer() || m_mw.m_document.layers().empty()) {
        core::VectorLayer newLayer;
        newLayer.name = dlg.selectedItemName().toStdString();
        newLayer.color = "#000000";
        for (const auto& l : layers) {
            for (const auto& p : l.polylines) {
                newLayer.polylines.push_back(p);
            }
        }
        const size_t layerIdx = m_mw.m_document.layers().size();
        for (size_t pi = 0; pi < newLayer.polylines.size(); ++pi) {
            insertedRefs.push_back(Viewport2D::MultiLayerVectorRef{layerIdx, pi});
        }
        count = newLayer.polylines.size();
        m_mw.m_document.addLayer(std::move(newLayer));
    } else {
        const size_t activeIdx = std::min(m_mw.m_viewport2D->activeLayerIndex(), m_mw.m_document.layers().size() - 1);
        auto& targetLayer = m_mw.m_document.layers()[activeIdx];
        for (const auto& l : layers) {
            for (const auto& p : l.polylines) {
                const size_t pi = targetLayer.polylines.size();
                targetLayer.polylines.push_back(p);
                insertedRefs.push_back(Viewport2D::MultiLayerVectorRef{activeIdx, pi});
                count++;
            }
        }
    }

    m_mw.syncDocumentToViewport(false);
    if (!insertedRefs.empty()) {
        m_mw.m_viewport2D->setSelectedVectorRefs(insertedRefs);
    }
    m_mw.m_document.markDirty();
    m_mw.statusBar()->showMessage(
        MainWindow::tr("Inserted '%1' (%2 contour(s)) from Vector Library.")
            .arg(dlg.selectedItemName()).arg(count),
        4000
    );
}

void FileProjectController::onSaveSelectionToVectorLibrary() {
    if (!m_mw.m_isModelOpen || !m_mw.m_viewport2D) return;
    const auto selectedPolys = m_mw.m_viewport2D->getSelectedPolylines();
    if (selectedPolys.empty()) {
        QMessageBox::information(
            &m_mw,
            MainWindow::tr("Save Selection to Vector Library"),
            MainWindow::tr("Please select at least one vector on the 2D canvas first.")
        );
        return;
    }

    bool okName = false;
    const QString name = QInputDialog::getText(
        &m_mw,
        MainWindow::tr("Save Selection to Vector Library"),
        MainWindow::tr("Vector item name:"),
        QLineEdit::Normal,
        MainWindow::tr("Custom Vector"),
        &okName
    ).trimmed();
    if (!okName || name.isEmpty()) return;

    const QStringList cats = core::AssetLibrary::listVectorCategories();
    bool okCat = false;
    const int defaultIdx = std::max(0, static_cast<int>(cats.indexOf(QStringLiteral("User Library"))));
    const QString cat = QInputDialog::getItem(
        &m_mw,
        MainWindow::tr("Save Selection to Vector Library"),
        MainWindow::tr("Target category:"),
        cats,
        defaultIdx,
        true,
        &okCat
    ).trimmed();
    if (!okCat) return;

    const QString savedPath = core::AssetLibrary::saveSelectionToVectorLibrary(selectedPolys, cat, name);
    if (savedPath.isEmpty()) {
        QMessageBox::critical(
            &m_mw,
            MainWindow::tr("Save Selection to Vector Library"),
            MainWindow::tr("Failed to save the selected vectors to the library.")
        );
        return;
    }

    m_mw.statusBar()->showMessage(
        MainWindow::tr("Saved '%1' to Vector Library (%2).").arg(name, cat.isEmpty() ? MainWindow::tr("User Library") : cat),
        4000
    );
}

void FileProjectController::onExportVectors() {
    if (!m_mw.m_viewport2D) return;
    const auto& currentLayers = m_mw.m_viewport2D->layers();
    if (currentLayers.empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Export Vectors"),
            MainWindow::tr("No vector layers to export."));
        return;
    }

    const QString dxfFilter = MainWindow::tr("DXF (*.dxf)");
    const QString svgFilter = MainWindow::tr("SVG (*.svg)");
    QString selectedFilter;
    QSettings settings = core::AppSettings::createSettings();
    const QString lastExportDir = settings.value(QStringLiteral("Paths/ExportVectors"), QDir::homePath()).toString();

    QString defaultBase = m_mw.m_document.hasFilePath() ?
        QFileInfo(m_mw.m_document.filePath()).completeBaseName() :
        QStringLiteral("export");
    QString defaultPath = QDir(lastExportDir).filePath(defaultBase);

    QString path = QFileDialog::getSaveFileName(&m_mw,
        MainWindow::tr("Export Vectors"), defaultPath,
        dxfFilter + QStringLiteral(";;") + svgFilter,
        &selectedFilter);
    if (path.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/ExportVectors"), QFileInfo(path).absolutePath());

    bool isSvg = false;
    if (selectedFilter.contains(QStringLiteral("svg"), Qt::CaseInsensitive) ||
        path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
        isSvg = true;
        if (!path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
            if (path.endsWith(QStringLiteral(".dxf"), Qt::CaseInsensitive)) {
                path.chop(4);
            }
            path += QStringLiteral(".svg");
        }
    } else {
        if (!path.endsWith(QStringLiteral(".dxf"), Qt::CaseInsensitive)) {
            if (path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
                path.chop(4);
            }
            path += QStringLiteral(".dxf");
        }
    }

    bool success = false;
    if (isSvg) {
        geometry::CadExportOptions opt;
        success = geometry::CadFileIO::exportSVG(path.toStdString(), currentLayers, opt);
    } else {
        geometry::CadExportOptions opt;
        success = geometry::CadFileIO::exportDXF(path.toStdString(), currentLayers, opt);
    }

    if (!success) {
        QMessageBox::critical(&m_mw, MainWindow::tr("Export Error"),
            MainWindow::tr("Failed to export vectors to:\n") + path);
    } else {
        m_mw.statusBar()->showMessage(MainWindow::tr("Exported %1 layer(s) to %2")
            .arg(currentLayers.size()).arg(QFileInfo(path).fileName()), 5000);
    }
}

void FileProjectController::onSaveProject() {
    if (!m_mw.m_document.hasFilePath()) {
        m_mw.onSaveProjectAs();
        return;
    }
    m_mw.m_document.layers() = m_mw.m_viewport2D->layers();
    const auto progressCb = [this](int pct, const QString& stage) {
        m_mw.showProgress(stage, pct, false, true);
    };
    const bool ok = m_mw.m_document.saveToFile(m_mw.m_document.filePath(), progressCb);
    m_mw.hideProgress(ok ? MainWindow::tr("Saved project: %1").arg(QFileInfo(m_mw.m_document.filePath()).fileName()) : QString());
    if (!ok) {
        QMessageBox::critical(&m_mw, MainWindow::tr("Error"),
            MainWindow::tr("Failed to save project:\n") + m_mw.m_document.errorMessage());
        return;
    }
    m_mw.recordRecentProject(m_mw.m_document.filePath());
    m_mw.clearRecoveryDraft();
    m_mw.updateTitle();
}

void FileProjectController::onSaveProjectAs() {
    QSettings settings = core::AppSettings::createSettings();
    const QString lastSaveDir = settings.value(QStringLiteral("Paths/SaveProject"), QDir::homePath()).toString();
    const QString defaultPath = QDir(lastSaveDir).filePath(m_mw.m_document.displayName());

    const QString path = QFileDialog::getSaveFileName(&m_mw,
        MainWindow::tr("Save Project As"), defaultPath,
        MainWindow::tr("DegMill Projects (*.deg)"));
    if (path.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/SaveProject"), QFileInfo(path).absolutePath());

    m_mw.m_document.layers() = m_mw.m_viewport2D->layers();
    const auto progressCb = [this](int pct, const QString& stage) {
        m_mw.showProgress(stage, pct, false, true);
    };
    const bool ok = m_mw.m_document.saveToFile(path, progressCb);
    m_mw.hideProgress(ok ? MainWindow::tr("Saved project: %1").arg(QFileInfo(path).fileName()) : QString());
    if (!ok) {
        QMessageBox::critical(&m_mw, MainWindow::tr("Error"),
            MainWindow::tr("Failed to save project:\n") + m_mw.m_document.errorMessage());
        return;
    }
    m_mw.recordRecentProject(path);
    m_mw.clearRecoveryDraft();
    m_mw.updateTitle();
}

void FileProjectController::onSave3DViewImage() {
    if (!m_mw.m_viewport3D) return;
    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed && m_mw.viewCurrentIndex() != 1) {
        m_mw.setViewCurrentIndex(1);
        QApplication::processEvents();
    }

    m_mw.m_viewport3D->update();
    QApplication::processEvents();
    const QImage image = m_mw.m_viewport3D->grabFramebuffer();
    if (image.isNull()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("Save 3D View Image"),
                             MainWindow::tr("Unable to capture the 3D OpenGL framebuffer image."));
        return;
    }

    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/Save3DImage"), QDir::homePath()).toString();
    QString selectedFilter;
    QString filePath = QFileDialog::getSaveFileName(
        &m_mw,
        MainWindow::tr("Save 3D View Image"),
        lastDir + QStringLiteral("/degmill_3d_preview.png"),
        MainWindow::tr("PNG Image (*.png);;JPEG Image (*.jpg *.jpeg)"),
        &selectedFilter
    );
    if (filePath.isEmpty()) return;

    if (!filePath.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive) &&
        !filePath.endsWith(QStringLiteral(".jpg"), Qt::CaseInsensitive) &&
        !filePath.endsWith(QStringLiteral(".jpeg"), Qt::CaseInsensitive)) {
        filePath += selectedFilter.contains(QStringLiteral("JPEG"), Qt::CaseInsensitive)
            ? QStringLiteral(".jpg")
            : QStringLiteral(".png");
    }

    settings.setValue(QStringLiteral("Paths/Save3DImage"), QFileInfo(filePath).absolutePath());
    if (!image.save(filePath)) {
        QMessageBox::critical(&m_mw, MainWindow::tr("Save 3D View Image"),
                              MainWindow::tr("Failed to write image file:\n%1").arg(filePath));
        return;
    }
    m_mw.statusBar()->showMessage(MainWindow::tr("3D view image saved: %1").arg(QFileInfo(filePath).fileName()), 4000);
}

void FileProjectController::openPrintExportDialog(bool exportPdfDefault) {
    QImage snapshot3D;
    if (m_mw.m_viewport3D) {
        const int prevTab = m_mw.viewCurrentIndex();
        const bool switched = (!m_mw.m_viewport3D->isValid() && m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed && prevTab != 1);
        if (switched) {
            m_mw.setViewCurrentIndex(1);
            QApplication::processEvents();
        }
        snapshot3D = m_mw.m_viewport3D->captureWhiteBackgroundSnapshot();
        if (switched) {
            m_mw.setViewCurrentIndex(prevTab);
        }
    }
    const auto action = exportPdfDefault ? PrintDefaultAction::ExportPdf : PrintDefaultAction::Print;
    PrintOptionsDialog dlg(m_mw.m_document, snapshot3D, m_mw.m_isLightTheme, action, &m_mw);
    dlg.exec();
}

namespace {
QString recoveryAutoSaveDir() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/autosave");
}
QString recoveryDegFilePath() {
    return recoveryAutoSaveDir() + QStringLiteral("/recovery.deg");
}
QString recoveryMetaFilePath() {
    return recoveryAutoSaveDir() + QStringLiteral("/recovery.meta.json");
}
} // namespace

void FileProjectController::saveRecoveryDraft() {
    if (!m_mw.m_isModelOpen || !m_mw.m_document.isDirty()) return;
    const QString dirPath = recoveryAutoSaveDir();
    QDir().mkpath(dirPath);

    if (m_mw.m_viewport2D) {
        m_mw.m_document.layers() = m_mw.m_viewport2D->layers();
    }
    if (!m_mw.m_document.saveRecoveryCopy(recoveryDegFilePath())) {
        return;
    }

    QJsonObject meta;
    meta[QStringLiteral("originalPath")] = m_mw.m_document.filePath();
    meta[QStringLiteral("projectName")] = m_mw.m_document.displayName();
    meta[QStringLiteral("savedAt")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    QSaveFile metaFile(recoveryMetaFilePath());
    if (metaFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        metaFile.write(QJsonDocument(meta).toJson(QJsonDocument::Compact));
        metaFile.commit();
    }
}

void FileProjectController::clearRecoveryDraft() {
    QFile::remove(recoveryDegFilePath());
    QFile::remove(recoveryMetaFilePath());
}

void FileProjectController::checkRecoveryDraft() {
    if (m_mw.m_suppressStartupRecovery || m_mw.m_isModelOpen) return;
    const QString degPath = recoveryDegFilePath();
    if (!QFileInfo::exists(degPath)) return;

    QString projName = MainWindow::tr("Untitled");
    QString origPath;
    QString savedAt;
    QFile metaFile(recoveryMetaFilePath());
    if (metaFile.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(metaFile.readAll());
        if (doc.isObject()) {
            const QJsonObject obj = doc.object();
            projName = obj.value(QStringLiteral("projectName")).toString(projName);
            origPath = obj.value(QStringLiteral("originalPath")).toString();
            savedAt = obj.value(QStringLiteral("savedAt")).toString();
        }
    }

    const QString details = savedAt.isEmpty() ? projName : MainWindow::tr("%1 (saved %2)").arg(projName, savedAt);
    const auto reply = QMessageBox::question(
        &m_mw,
        MainWindow::tr("Recover Unsaved Session"),
        MainWindow::tr("An auto-recovery draft was found for \"%1\".\n\nWould you like to restore this session?").arg(details),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes
    );
    if (reply == QMessageBox::Yes) {
        const auto progressCb = [this](int pct, const QString& stage) {
            m_mw.showProgress(stage, pct, false, true);
        };
        const bool ok = m_mw.m_document.loadFromFile(degPath, progressCb);
        m_mw.hideProgress();
        if (ok) {
            m_mw.m_document.setFilePath(origPath);
            m_mw.m_document.setProjectName(projName);
            m_mw.m_document.markDirty();
            m_mw.switchToWorkspace();
            m_mw.statusBar()->showMessage(MainWindow::tr("Recovered unsaved session: %1").arg(projName), 5000);
        } else {
            QMessageBox::warning(&m_mw, MainWindow::tr("Recovery Failed"),
                MainWindow::tr("Could not load recovery draft:\n") + m_mw.m_document.errorMessage());
        }
    }
    m_mw.clearRecoveryDraft();
}

} // namespace degmill::ui
