// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ui/ToolSettingsDock.hpp"
#include "ui/Viewport3D.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "relief/ReliefTypes.hpp"
#include "relief/SculptEngine.hpp"
#include "core/Types.hpp"
#include <QString>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace degmill::relief {
class Mesh3D;
}

namespace degmill::ui {

class MainWindow;

class ReliefUiController {
public:
    explicit ReliefUiController(MainWindow& mw) : m_mw(mw) {}

    void syncReliefToViewport();
    void onImportReliefFile();
    void onPaste3DModel();
    void showPaste3DModelDialog(const relief::Mesh3D& mesh, const QString& baseName);
    void onReliefLibrary();
    void onSaveActiveReliefToLibrary();
    void onCreateBoundaryFromRelief();
    void onResetRelief();
    void onInvertRelief();
    void onScaleRelief();
    void onExport3DMesh();
    void onExportHeightfieldImage();
    void onCreateTestDomeRelief();

    void onSmoothReliefRequested();
    void onShapeEditorRequested();
    void onExtrudeReliefRequested();
    void onTwoRailSweepRequested();
    void onSpinTurnRequested();
    void onWeaveReliefRequested();
    void onTextureReliefRequested();
    void onOffsetReliefRequested();
    void onEmbossReliefRequested();
    void onZeroReliefRequested(relief::ZeroVectorScope initialScope = relief::ZeroVectorScope::Inside);
    void onSculptRequested(relief::BrushType initialBrush = relief::BrushType::Deposit);

    void rebindActiveSculptSession(bool preserveBaseline);
    void endSculptSession();
    void refreshSculptClipMask();
    void startSculptStroke(double worldX, double worldY);
    void moveSculptStroke(double worldX, double worldY);
    void finishSculptStroke();
    [[nodiscard]] std::vector<core::Polyline> selectedClosedVectorsForRelief() const;

    void refreshReliefFromImageContext(const ReliefFromImageConfig& cfg);
    void applyReliefPreviewToViewports(
        const relief::HeightfieldMatrix& candidateActiveMatrix,
        std::optional<relief::HeightfieldMatrix> precomputedComposite = std::nullopt,
        std::optional<MeshGeometryBuffers> prebuiltBuffers = std::nullopt
    );
    void syncPendingReliefPreviewToVisibleViewports();
    void cancelActiveReliefPreview();

    void updateReliefFromImagePreview(const ReliefFromImageConfig& cfg);
    void applyReliefFromImage(const ReliefFromImageConfig& cfg);
    void updateSmoothReliefPreview(const SmoothReliefConfig& cfg);
    void applySmoothRelief(const SmoothReliefConfig& cfg);
    void updateShapeEditorPreview(const ShapeEditorConfig& cfg);
    void applyShapeEditor(const ShapeEditorConfig& cfg);
    void updateExtrudeReliefPreview(const ExtrudeReliefConfig& cfg);
    void applyExtrudeRelief(const ExtrudeReliefConfig& cfg);
    void updateTwoRailSweepPreview(const TwoRailSweepUiConfig& cfg);
    void applyTwoRailSweep(const TwoRailSweepUiConfig& cfg);
    void runReliefToolPreview(
        bool livePreview,
        bool validConfig,
        uint64_t& readyGenOut,
        std::function<bool(relief::HeightfieldMatrix&, const core::StockMaterial&)> computeFn,
        std::function<void(uint64_t)> onReadyUi
    );
    bool commitReliefToolApply(
        const QString& undoTitle,
        uint64_t& readyGen,
        bool previewMatches,
        std::function<bool(relief::HeightfieldMatrix&, const core::StockMaterial&)> computeFn,
        const QString& statusMsg
    );
    void updateSpinTurnPreview(const SpinTurnUiConfig& cfg);
    void applySpinTurn(const SpinTurnUiConfig& cfg);
    void updateWeaveReliefPreview(const WeaveReliefUiConfig& cfg);
    void applyWeaveRelief(const WeaveReliefUiConfig& cfg);
    void updateTextureReliefPreview(const TextureReliefUiConfig& cfg);
    void applyTextureRelief(const TextureReliefUiConfig& cfg);
    void updateOffsetReliefPreview(const OffsetReliefUiConfig& cfg);
    void applyOffsetRelief(const OffsetReliefUiConfig& cfg);
    void updateEmbossReliefPreview(const EmbossReliefUiConfig& cfg);
    void applyEmbossRelief(const EmbossReliefUiConfig& cfg);
    void updateScaleReliefPreview(const ScaleReliefUiConfig& cfg);
    void applyScaleRelief(const ScaleReliefUiConfig& cfg);
    void updateZeroReliefPreview(const ZeroReliefUiConfig& cfg);
    void applyZeroRelief(const ZeroReliefUiConfig& cfg);

private:
    MainWindow& m_mw;
};

} // namespace degmill::ui
