// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "BitmapUiController.hpp"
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

void BitmapUiController::pushBitmapUndo(const QString& desc) {
    MainWindow::GlobalActionRecord rec;
    rec.domain = MainWindow::ActionDomain::Bitmap;
    rec.description = desc;
    rec.savedBitmapLayers = m_mw.m_document.bitmapLayers();
    rec.savedActiveBitmapIndex = m_mw.m_document.activeBitmapLayerIndex();
    m_mw.m_globalUndoHistory.push_back(std::move(rec));
    m_mw.m_globalRedoHistory.clear();
}

void BitmapUiController::syncBitmapLayersToViews() {
    m_mw.m_vectorizeCache.valid = false;
    m_mw.m_reliefImageCache.valid = false;
    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->setBitmapLayers(m_mw.m_document.bitmapLayers(), m_mw.m_document.activeBitmapLayerIndex());
    }
    if (m_mw.m_bitmapLayersDock) {
        m_mw.m_bitmapLayersDock->setLayers(m_mw.m_document.bitmapLayers(), m_mw.m_document.activeBitmapLayerIndex());
    }
    if (m_mw.m_toolSettingsDock && m_mw.m_toolSettingsDock->currentPanel() == ActivePanel::Halftone) {
        m_mw.refreshHalftoneContext(m_mw.m_toolSettingsDock->halftoneConfig());
    }
    m_mw.updateTitle();
}

void BitmapUiController::importBitmapImageWithDialog(const QImage& img, const QString& labelPath, const QString& undoDesc) {
    if (!m_mw.m_isModelOpen || img.isNull()) return;

    BitmapImportDialog dlg(img, labelPath, m_mw.m_document.stock(), m_mw.m_isLightTheme, &m_mw);
    if (dlg.exec() != QDialog::Accepted) return;

    m_mw.pushBitmapUndo(undoDesc);
    const core::BitmapLayer layer = dlg.buildBitmapLayer();
    m_mw.m_document.addBitmapLayer(layer);
    m_mw.syncBitmapLayersToViews();

    if (m_mw.m_rightTabs && m_mw.m_bitmapLayersDock) {
        m_mw.m_rightTabs->show();
        m_mw.m_bitmapLayersDock->show();
        m_mw.m_rightTabs->setCurrentWidget(m_mw.m_bitmapLayersDock);
    }
    m_mw.statusBar()->showMessage(
        MainWindow::tr("Imported bitmap '%1' (%2 x %3 mm)")
            .arg(QString::fromStdString(layer.name))
            .arg(layer.widthMm, 0, 'f', 1)
            .arg(layer.heightMm, 0, 'f', 1),
        4000);
}

void BitmapUiController::onImportBitmapImage() {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Import Bitmap Image"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    QSettings settings = core::AppSettings::createSettings();
    const QString lastDir = settings.value(QStringLiteral("Paths/ImportBitmap"), QDir::homePath()).toString();
    const QString path = QFileDialog::getOpenFileName(
        &m_mw,
        MainWindow::tr("Import Bitmap Image"),
        lastDir,
        MainWindow::tr("Images (*.png *.jpg *.jpeg *.bmp *.tif *.tiff *.webp);;All Files (*)"));
    if (path.isEmpty()) return;

    settings.setValue(QStringLiteral("Paths/ImportBitmap"), QFileInfo(path).absolutePath());
    QImage img(path);
    if (img.isNull()) {
        QMessageBox::warning(&m_mw, MainWindow::tr("Import Bitmap Image"),
                             MainWindow::tr("Failed to load image file:\n%1").arg(path));
        return;
    }

    m_mw.importBitmapImageWithDialog(img, path, MainWindow::tr("Import Bitmap Image"));
}

void BitmapUiController::onPasteBitmapFromClipboard() {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("Paste Bitmap Image"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }

    const QClipboard* cb = QGuiApplication::clipboard();
    QImage img = cb ? cb->image() : QImage();
    QString label = MainWindow::tr("Clipboard Image");
    if (img.isNull() && cb && cb->mimeData() && cb->mimeData()->hasUrls()) {
        for (const QUrl& url : cb->mimeData()->urls()) {
            if (url.isLocalFile()) {
                QImage candidate(url.toLocalFile());
                if (!candidate.isNull()) {
                    img = candidate;
                    label = url.toLocalFile();
                    break;
                }
            }
        }
    }

    if (img.isNull()) {
        m_mw.statusBar()->showMessage(MainWindow::tr("No image found in clipboard."), 3500);
        QMessageBox::information(&m_mw, MainWindow::tr("Paste Bitmap Image"),
                                 MainWindow::tr("No image found in the clipboard. Copy an image or screenshot first."));
        return;
    }

    m_mw.importBitmapImageWithDialog(img, label, MainWindow::tr("Paste Bitmap from Clipboard"));
}

void BitmapUiController::onInvertBitmapColors() {
    if (!m_mw.m_isModelOpen) return;

    auto layers = m_mw.m_document.bitmapLayers();
    if (layers.empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Invert Colors"),
                                 MainWindow::tr("Import or paste a bitmap image in the Bitmap Layers tab first."));
        return;
    }

    const size_t idx = std::min(m_mw.m_document.activeBitmapLayerIndex(), layers.size() - 1);
    if (layers[idx].image.isNull()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Invert Colors"),
                                 MainWindow::tr("The active bitmap layer does not contain a valid image."));
        return;
    }

    m_mw.pushBitmapUndo(MainWindow::tr("Invert Bitmap Colors"));
    if (!layers[idx].invertColors()) return;

    const QString layerName = QString::fromStdString(layers[idx].name);
    m_mw.m_document.setBitmapLayers(std::move(layers));
    m_mw.m_document.setActiveBitmapLayerIndex(idx);
    m_mw.syncBitmapLayersToViews();

    m_mw.statusBar()->showMessage(
        MainWindow::tr("Inverted colors on bitmap layer '%1'.").arg(layerName),
        3500);
}

void BitmapUiController::onClearAllBitmaps() {
    if (m_mw.m_document.bitmapLayers().empty()) return;
    m_mw.pushBitmapUndo(MainWindow::tr("Clear All Bitmaps"));
    m_mw.m_document.setBitmapLayers({});
    m_mw.m_document.setActiveBitmapLayerIndex(0);
    m_mw.syncBitmapLayersToViews();
    m_mw.statusBar()->showMessage(MainWindow::tr("Cleared all bitmap layers."), 3000);
}

bool BitmapUiController::buildBitmapSourceLayer(
    int sourceMode,
    bool darkenComposite,
    core::BitmapLayer& outLayer,
    QString& outSummary
) const {
    const auto& layers = m_mw.m_document.bitmapLayers();
    if (!geometry::HalftoneEngine::resolveSourceBitmap(
            layers,
            m_mw.m_document.activeBitmapLayerIndex(),
            sourceMode,
            0,
            darkenComposite,
            outLayer)) {
        return false;
    }

    const int mode = std::clamp(sourceMode, 0, 1);
    if (mode == 0) {
        const QString bitLabel = (outLayer.image.format() == QImage::Format_Grayscale16)
            ? MainWindow::tr("16-bit")
            : MainWindow::tr("8-bit");
        outSummary = MainWindow::tr("Active: %1 (%2x%3 px, %4, %5 x %6 mm)")
            .arg(QString::fromStdString(outLayer.name))
            .arg(outLayer.image.width())
            .arg(outLayer.image.height())
            .arg(bitLabel)
            .arg(outLayer.widthMm, 0, 'f', 1)
            .arg(outLayer.heightMm, 0, 'f', 1);
        return true;
    }

    int visCount = 0;
    for (const auto& l : layers) {
        if (l.visible && !l.isEmpty()) {
            ++visCount;
        }
    }
    outSummary = MainWindow::tr("All Visible (%1 layer(s), %2 x %3 mm)")
        .arg(visCount)
        .arg(outLayer.widthMm, 0, 'f', 1)
        .arg(outLayer.heightMm, 0, 'f', 1);
    return true;
}

void BitmapUiController::refreshVectorizeContext(const VectorizeBitmapConfig& cfg) {
    if (!m_mw.m_toolSettingsDock) return;

    const auto& layers = m_mw.m_document.bitmapLayers();
    if (layers.empty()) {
        m_mw.m_toolSettingsDock->setVectorizeContext(
            MainWindow::tr("No bitmap layer loaded"), false, {}, {}, 128);
        return;
    }

    const int srcMode = std::clamp(cfg.sourceMode, 0, 1);
    const int kColors = std::clamp(cfg.colorCount, 2, 16);

    if (!m_mw.m_vectorizeCache.valid || m_mw.m_vectorizeCache.sourceMode != srcMode) {
        m_mw.m_vectorizeCache = MainWindow::VectorizeCache{};
        m_mw.m_vectorizeCache.sourceMode = srcMode;

        core::BitmapLayer srcLayer;
        QString summary;
        if (m_mw.buildBitmapSourceLayer(srcMode, !cfg.reduceColors, srcLayer, summary)) {
            QImage rgba = srcLayer.image.convertToFormat(QImage::Format_RGBA8888);
            if (srcMode == 0 && std::max(rgba.width(), rgba.height()) > 2048) {
                rgba = rgba.scaled(2048, 2048, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
            m_mw.m_vectorizeCache.originX = srcLayer.originX;
            m_mw.m_vectorizeCache.originY = srcLayer.originY;
            m_mw.m_vectorizeCache.widthMm = srcLayer.widthMm;
            m_mw.m_vectorizeCache.heightMm = srcLayer.heightMm;
            m_mw.m_vectorizeCache.rotationDeg = srcLayer.rotationDeg;
            m_mw.m_vectorizeCache.sourceRgba = rgba;
            m_mw.m_vectorizeCache.summary = summary;
        }

        if (!m_mw.m_vectorizeCache.sourceRgba.isNull()) {
            const QImage& s = m_mw.m_vectorizeCache.sourceRgba;
            const uint8_t* ptr = s.constBits();
            const int total = s.width() * s.height();
            std::vector<uint8_t> gray(total);
            for (int i = 0; i < total; ++i) {
                const uint8_t a = ptr[i * 4 + 3];
                gray[i] = (a < 128) ? 255 : static_cast<uint8_t>(0.299 * ptr[i * 4 + 0] + 0.587 * ptr[i * 4 + 1] + 0.114 * ptr[i * 4 + 2]);
            }
            m_mw.m_vectorizeCache.detectedOtsu = geometry::BitmapTracer::calculateOtsuThreshold(gray.data(), s.width(), s.height());
            m_mw.m_vectorizeCache.valid = true;
            m_mw.m_vectorizeCache.colorCount = 0; // force palette recompute
        }
    }

    if (!m_mw.m_vectorizeCache.valid || m_mw.m_vectorizeCache.sourceRgba.isNull()) {
        m_mw.m_toolSettingsDock->setVectorizeContext(
            MainWindow::tr("No visible bitmap pixels to vectorize"), false, {}, {}, 128);
        return;
    }

    if (m_mw.m_vectorizeCache.colorCount != kColors || m_mw.m_vectorizeCache.quantized.palette.empty()) {
        const QImage& s = m_mw.m_vectorizeCache.sourceRgba;
        m_mw.m_vectorizeCache.quantized = geometry::BitmapTracer::quantizePaletteRGBA(
            s.constBits(), s.width(), s.height(), kColors);
        m_mw.m_vectorizeCache.colorCount = kColors;

        const auto& pal = m_mw.m_vectorizeCache.quantized.palette;
        m_mw.m_vectorizeCache.defaultMask.assign(pal.size(), false);
        if (!pal.empty()) {
            // Select dark/ink colors automatically, leaving the brightest paper color unchecked when >= 2 swatches exist
            for (size_t i = 0; i < pal.size(); ++i) {
                const double luma = 0.299 * pal[i].r + 0.587 * pal[i].g + 0.114 * pal[i].b;
                if (i + 1 < pal.size() && luma < 210.0) {
                    m_mw.m_vectorizeCache.defaultMask[i] = true;
                }
            }
            if (std::none_of(m_mw.m_vectorizeCache.defaultMask.begin(), m_mw.m_vectorizeCache.defaultMask.end(),
                             [](bool b) { return b; })) {
                m_mw.m_vectorizeCache.defaultMask[0] = true;
            }
        }
    }

    std::vector<bool> maskToShow = cfg.selectedSwatches;
    if (maskToShow.size() != m_mw.m_vectorizeCache.quantized.palette.size()) {
        maskToShow = m_mw.m_vectorizeCache.defaultMask;
    }

    m_mw.m_toolSettingsDock->setVectorizeContext(
        m_mw.m_vectorizeCache.summary,
        true,
        m_mw.m_vectorizeCache.quantized.palette,
        maskToShow,
        m_mw.m_vectorizeCache.detectedOtsu);
}

std::vector<core::Polyline> BitmapUiController::runVectorizeTrace(const VectorizeBitmapConfig& cfg, bool /*isPreview*/) {
    m_mw.refreshVectorizeContext(cfg);
    if (!m_mw.m_vectorizeCache.valid || m_mw.m_vectorizeCache.sourceRgba.isNull()) return {};

    geometry::TraceOptions opts;
    opts.threshold = cfg.autoOtsu ? -1 : std::clamp(cfg.threshold, 0, 255);
    opts.turdSize = std::max(0, cfg.specklePx);
    opts.optTolerance = std::clamp(cfg.smoothTolerance, 0.0, 1.5);
    opts.cornerThreshold = std::clamp(cfg.cornerThreshold, 0.0, 1.334);
    opts.preserveCurves = true;
    opts.sanitizeTopology = false; // sanitize & orient happens once mapped into world mm

    std::vector<core::Polyline> pxPolys;
    if (cfg.reduceColors) {
        std::vector<bool> mask = cfg.selectedSwatches;
        if (mask.size() != m_mw.m_vectorizeCache.quantized.palette.size()) {
            mask = m_mw.m_vectorizeCache.defaultMask;
        }
        pxPolys = geometry::BitmapTracer::traceSelectedPaletteColors(m_mw.m_vectorizeCache.quantized, mask, opts);
    } else {
        const QImage& s = m_mw.m_vectorizeCache.sourceRgba;
        pxPolys = geometry::BitmapTracer::traceRGBA(s.constBits(), s.width(), s.height(), opts);
    }

    return geometry::BitmapTracer::mapPixelPolylinesToWorld(
        pxPolys,
        m_mw.m_vectorizeCache.sourceRgba.width(),
        m_mw.m_vectorizeCache.sourceRgba.height(),
        m_mw.m_vectorizeCache.originX,
        m_mw.m_vectorizeCache.originY,
        m_mw.m_vectorizeCache.widthMm,
        m_mw.m_vectorizeCache.heightMm,
        m_mw.m_vectorizeCache.rotationDeg,
        true);
}

void BitmapUiController::onBitmapToVectorRequested() {
    if (m_mw.m_document.bitmapLayers().empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Vectorize Bitmap Image"),
                                 MainWindow::tr("Import or paste a bitmap image in the Bitmap Layers tab first."));
        return;
    }
    if (!m_mw.m_toolSettingsDock) return;

    m_mw.m_vectorizeCache.valid = false;
    m_mw.refreshVectorizeContext(m_mw.m_toolSettingsDock->vectorizeConfig());
    m_mw.m_toolSettingsDock->showPanel(ActivePanel::VectorizeBitmap);
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
}

void BitmapUiController::onBitmapToReliefRequested() {
    if (!m_mw.m_isModelOpen) return;
    if (m_mw.m_document.bitmapLayers().empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("Bitmap to Relief"),
                                 MainWindow::tr("Import or paste a bitmap image in the Bitmap Layers tab first."));
        return;
    }
    if (!m_mw.m_toolSettingsDock) return;

    m_mw.cancelActiveReliefPreview();
    auto& rStack = m_mw.m_document.reliefStack();
    if (rStack.empty()) {
        rStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    }

    m_mw.m_reliefPreviewSession.begin(rStack);
    m_mw.m_reliefImageCache.valid = false;
    const auto cfg = m_mw.m_toolSettingsDock->reliefFromImageConfig();
    m_mw.refreshReliefFromImageContext(cfg);

    m_mw.m_toolSettingsDock->showPanel(ActivePanel::ReliefFromImage);
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed && m_mw.viewCurrentIndex() == 0) {
        m_mw.setViewCurrentIndex(1);
    }
    m_mw.updateReliefFromImagePreview(m_mw.m_toolSettingsDock->reliefFromImageConfig());
}

std::vector<db::ToolDefinition> BitmapUiController::loadHalftoneToolsFromDb() const {
    std::vector<db::ToolDefinition> out;
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(appData);
    const std::string dbPath = (appData + QStringLiteral("/tools.db")).toStdString();

    db::ToolDatabase tdb;
    if (!tdb.open(dbPath)) {
        return out;
    }
    tdb.populateDefaultTools();

    auto vbits = tdb.getToolsByType(db::ToolType::VBit);
    auto engravers = tdb.getToolsByType(db::ToolType::Engraving);
    out.reserve(vbits.size() + engravers.size());
    out.insert(out.end(), vbits.begin(), vbits.end());
    out.insert(out.end(), engravers.begin(), engravers.end());
    return out;
}

void BitmapUiController::refreshHalftoneContext(const HalftoneConfig& cfg) {
    if (!m_mw.m_toolSettingsDock) return;
    core::BitmapLayer srcLayer;
    QString summary;
    const bool hasValid = m_mw.buildBitmapSourceLayer(cfg.params.bitmapSourceMode, true, srcLayer, summary);
    const auto closedVecs = m_mw.selectedClosedVectorsForRelief();
    m_mw.m_toolSettingsDock->setHalftoneContext(
        hasValid ? summary : MainWindow::tr("No visible bitmap layer pixels"),
        hasValid,
        closedVecs.size());

    const bool previewOn = m_mw.m_viewport2D && m_mw.m_viewport2D->isHalftonePreviewActive();
    m_mw.updateHalftonePreviewAndEstimate(m_mw.m_toolSettingsDock->halftoneConfig(), previewOn);
}

void BitmapUiController::updateHalftonePreviewAndEstimate(const HalftoneConfig& cfg, bool updatePreview) {
    if (!m_mw.m_toolSettingsDock) return;
    core::BitmapLayer srcLayer;
    QString summary;
    const bool hasValid = m_mw.buildBitmapSourceLayer(cfg.params.bitmapSourceMode, true, srcLayer, summary);
    if (!hasValid || srcLayer.isEmpty()) {
        m_mw.m_toolSettingsDock->setHalftoneEstimate(geometry::HalftoneEstimate{});
        if (updatePreview && m_mw.m_viewport2D) {
            m_mw.m_viewport2D->clearInteractiveHalftonePreview();
        }
        return;
    }

    const auto maskVecs = cfg.params.clipToSelectedVectors
        ? m_mw.selectedClosedVectorsForRelief()
        : std::vector<core::Polyline>{};
    geometry::HalftoneParams params = cfg.params;
    if (maskVecs.empty()) {
        params.clipToSelectedVectors = false;
    }

    db::ToolDefinition tool = m_mw.m_toolSettingsDock->selectedHalftoneTool();
    if (tool.vAngle <= 1.0) {
        tool.type = db::ToolType::VBit;
        tool.vAngle = 60.0;
        tool.diameter = 6.0;
        tool.tipDiameter = 0.2;
    }

    const auto est = geometry::HalftoneEngine::estimate(srcLayer, maskVecs, tool, params);
    m_mw.m_toolSettingsDock->setHalftoneEstimate(est);

    if (updatePreview && m_mw.m_viewport2D) {
        const auto preview = geometry::HalftoneEngine::buildPreview(srcLayer, maskVecs, tool, params);
        m_mw.m_viewport2D->setInteractiveHalftonePreview(preview, true);
    }
}

void BitmapUiController::onHalftoneRequested(bool preferToolpathMode) {
    if (!m_mw.m_isModelOpen) {
        QMessageBox::information(&m_mw, MainWindow::tr("CNC Halftone"),
                                 MainWindow::tr("Please create or open a model first."));
        return;
    }
    if (m_mw.m_document.bitmapLayers().empty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("CNC Halftone"),
                                 MainWindow::tr("Import or paste a bitmap image in the Bitmap Layers tab first."));
        return;
    }
    if (!m_mw.m_toolSettingsDock) return;

    m_mw.m_toolSettingsDock->setHalftoneTools(m_mw.loadHalftoneToolsFromDb());
    if (preferToolpathMode) {
        m_mw.m_toolSettingsDock->setHalftoneOutputMode(geometry::HalftoneOutput::VBitToolpath);
    }
    m_mw.refreshHalftoneContext(m_mw.m_toolSettingsDock->halftoneConfig());

    m_mw.m_toolSettingsDock->showPanel(ActivePanel::Halftone);
    m_mw.m_toolSettingsDock->raise();
    if (m_mw.m_leftPrimaryTabs) {
        m_mw.m_leftPrimaryTabs->setCurrentWidget(m_mw.m_toolSettingsDock);
    }
    if (m_mw.m_viewLayout == MainWindow::ViewLayout::Tabbed && m_mw.viewCurrentIndex() == 1) {
        m_mw.setViewCurrentIndex(0);
    }
}

void BitmapUiController::executeHalftone(const HalftoneConfig& cfg) {
    if (!m_mw.m_isModelOpen || !m_mw.m_toolSettingsDock) return;

    core::BitmapLayer srcLayer;
    QString summary;
    if (!m_mw.buildBitmapSourceLayer(cfg.params.bitmapSourceMode, true, srcLayer, summary) || srcLayer.isEmpty()) {
        QMessageBox::information(&m_mw, MainWindow::tr("CNC Halftone"),
                                 MainWindow::tr("No valid visible bitmap layer found to process."));
        return;
    }

    std::vector<core::Polyline> maskVecs;
    std::vector<std::pair<size_t, size_t>> srcRefs;
    if (cfg.params.clipToSelectedVectors && m_mw.m_viewport2D) {
        const auto vRefs = m_mw.m_viewport2D->selectedVectorRefs();
        const auto& layers = m_mw.m_viewport2D->layers();
        for (const auto& ref : vRefs) {
            if (ref.layerIndex < layers.size() && ref.polylineIndex < layers[ref.layerIndex].polylines.size()) {
                const auto& poly = layers[ref.layerIndex].polylines[ref.polylineIndex];
                if (poly.isClosed() && poly.pointCount() >= 3) {
                    maskVecs.push_back(poly);
                    srcRefs.emplace_back(ref.layerIndex, ref.polylineIndex);
                }
            }
        }
    }

    geometry::HalftoneParams params = cfg.params;
    params.bitmapLayerId = (params.bitmapSourceMode == 0) ? srcLayer.id : 0;
    if (maskVecs.empty()) {
        params.clipToSelectedVectors = false;
    }

    if (params.output == geometry::HalftoneOutput::Vectors) {
        m_mw.showProgress(MainWindow::tr("Generating halftone vectors..."), 35);
        const auto polys = geometry::HalftoneEngine::generateVectors(srcLayer, maskVecs, params);
        m_mw.hideProgress();

        if (m_mw.m_viewport2D) {
            m_mw.m_viewport2D->clearInteractiveHalftonePreview();
        }
        m_mw.m_toolSettingsDock->setHalftonePreviewActive(false);

        if (polys.empty()) {
            m_mw.statusBar()->showMessage(
                MainWindow::tr("No halftone contours generated with current sizing / thresholds."), 4500);
            return;
        }
        if (!m_mw.m_viewport2D) return;

        m_mw.m_viewport2D->pushUndoState();
        auto& allLayers = m_mw.m_viewport2D->layers();
        const size_t activeIdx = m_mw.m_viewport2D->activeLayerIndex();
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
            m_mw.m_viewport2D->setMultiSelectedPolys(createdRefs);
        }
        emit m_mw.m_viewport2D->vectorsModified();
        m_mw.m_viewport2D->update();
        m_mw.m_document.layers() = m_mw.m_viewport2D->layers();
        m_mw.m_document.markDirty();
        m_mw.updateTitle();
        m_mw.statusBar()->showMessage(
            MainWindow::tr("Created %1 halftone vector contour(s) on active layer.").arg(polys.size()), 4500);
        return;
    }

    db::ToolDefinition tool = m_mw.m_toolSettingsDock->selectedHalftoneTool();
    if (tool.vAngle <= 1.0) {
        tool.type = db::ToolType::VBit;
        tool.vAngle = 60.0;
        tool.diameter = 6.0;
        tool.tipDiameter = 0.2;
        tool.stepdown = 2.0;
        tool.feedRate = 1200.0;
        tool.plungeRate = 400.0;
        tool.spindleSpeed = 18000;
        if (tool.name.empty()) {
            tool.name = "V-Bit 60 deg (0.2 tip)";
        }
    }

    m_mw.showProgress(MainWindow::tr("Generating CNC Halftone toolpath..."), 35);
    double deepestZ = 0.0;
    auto points = cam::CamEngine::generateHalftoneToolpath(srcLayer, maskVecs, tool, params, &deepestZ);
    m_mw.hideProgress();

    if (m_mw.m_viewport2D) {
        m_mw.m_viewport2D->clearInteractiveHalftonePreview();
    }
    m_mw.m_toolSettingsDock->setHalftonePreviewActive(false);

    if (points.empty()) {
        m_mw.statusBar()->showMessage(
            MainWindow::tr("No halftone toolpath moves generated (check Min/Skip sizes or source mask)."), 4500);
        return;
    }

    if (std::abs(deepestZ) > m_mw.m_document.stock().thickness + 1e-3) {
        const auto ans = QMessageBox::warning(
            &m_mw,
            MainWindow::tr("Material Penetration Warning"),
            MainWindow::tr("The maximum halftone cut depth (%1 mm) penetrates completely through the material thickness (%2 mm)!\n\nDo you want to continue?")
                .arg(std::abs(deepestZ), 0, 'f', 2)
                .arg(m_mw.m_document.stock().thickness, 0, 'f', 2),
            QMessageBox::Yes | QMessageBox::No);
        if (ans != QMessageBox::Yes) {
            return;
        }
    }

    m_mw.pushToolpathUndo(MainWindow::tr("Create CNC Halftone Toolpath"));

    const QString baseName = cfg.toolpathName.trimmed().isEmpty()
        ? MainWindow::tr("CNC Halftone 1")
        : cfg.toolpathName.trimmed();
    const std::string tpName = m_mw.getUniqueToolpathName(baseName).toStdString();

    nlohmann::json extraJ;
    extraJ["halftone"] = cam::CamEngine::halftoneParamsToJson(params);

    cam::Toolpath tp;
    tp.id = m_mw.m_document.nextToolpathId();
    tp.name = tpName;
    tp.strategy = cam::ToolpathStrategy::Halftone;
    tp.tool = tool;
    tp.startDepth = 0.0;
    tp.targetDepth = deepestZ;
    tp.safeZ = params.safeZ;
    tp.stepdown = tool.stepdown > 0.0 ? tool.stepdown : 1.0;
    tp.stepover = tool.stepover > 0.0 ? tool.stepover : 1.0;
    tp.feedRate = tool.feedRate;
    tp.plungeRate = tool.plungeRate;
    tp.spindleSpeed = tool.spindleSpeed;
    tp.homeX = params.homeX;
    tp.homeY = params.homeY;
    tp.homeZ = params.homeZ;
    tp.extraParamsJson = extraJ.dump();
    tp.sourceVectorRefs = std::move(srcRefs);
    tp.points = std::move(points);
    tp.isCalculated = true;
    tp.isOutdated = false;
    tp.visible = true;
    tp.visible2dCenter = true;
    tp.visible2dFootprint = false;
    tp.visible3d = true;
    tp.colorHex = "#D97724";

    const size_t moveCount = tp.points.size();
    const int targetTpId = tp.id;
    m_mw.m_document.toolpaths().push_back(std::move(tp));
    m_mw.finalizeToolpathUpdate(targetTpId);
    m_mw.syncSaveToolpathsDialog();
    m_mw.updateTitle();

    m_mw.statusBar()->showMessage(
        MainWindow::tr("CNC Halftone toolpath '%1' generated (%2 moves, deepest Z: %3 mm).")
            .arg(QString::fromStdString(tpName))
            .arg(moveCount)
            .arg(deepestZ, 0, 'f', 2),
        5000);
}

} // namespace degmill::ui
