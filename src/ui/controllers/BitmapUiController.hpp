// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ui/ToolSettingsDock.hpp"
#include "core/Types.hpp"
#include "db/ToolDatabase.hpp"
#include <QImage>
#include <QString>
#include <vector>

namespace degmill::ui {

class MainWindow;

class BitmapUiController {
public:
    explicit BitmapUiController(MainWindow& mw) : m_mw(mw) {}

    void pushBitmapUndo(const QString& desc);
    void syncBitmapLayersToViews();
    void importBitmapImageWithDialog(const QImage& img, const QString& labelPath, const QString& undoDesc);
    void onImportBitmapImage();
    void onPasteBitmapFromClipboard();
    void onInvertBitmapColors();
    void onClearAllBitmaps();
    bool buildBitmapSourceLayer(int sourceMode, bool darkenComposite, core::BitmapLayer& outLayer, QString& outSummary) const;
    void refreshVectorizeContext(const VectorizeBitmapConfig& cfg);
    std::vector<core::Polyline> runVectorizeTrace(const VectorizeBitmapConfig& cfg, bool isPreview);
    void onBitmapToVectorRequested();
    void onBitmapToReliefRequested();
    [[nodiscard]] std::vector<db::ToolDefinition> loadHalftoneToolsFromDb() const;
    void refreshHalftoneContext(const HalftoneConfig& cfg);
    void updateHalftonePreviewAndEstimate(const HalftoneConfig& cfg, bool updatePreview);
    void onHalftoneRequested(bool preferToolpathMode = false);
    void executeHalftone(const HalftoneConfig& cfg);

private:
    MainWindow& m_mw;
};

} // namespace degmill::ui
