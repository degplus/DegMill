// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QMainWindow>
#include <QStackedWidget>
#include <QTabWidget>
#include <QSplitter>
#include <QLabel>
#include <QDockWidget>
#include <QTreeWidget>
#include <QActionGroup>
#include <QToolBar>
#include <QPushButton>
#include <QCloseEvent>
#include <QMenu>
#include <QPointer>
#include <QSlider>
#include "core/ProjectDocument.hpp"
#include "ui/Viewport2D.hpp"
#include "ui/Viewport3D.hpp"
#include "ui/CanvasContainer.hpp"
#include "ui/AssistantDock.hpp"
#include "ui/ToolSettingsDock.hpp"
#include "ui/VectorLayersDock.hpp"
#include "ui/ReliefLayersDock.hpp"
#include "ui/BitmapLayersDock.hpp"
#include "ui/WelcomeDialog.hpp"
#include "ui/SaveToolpathsDialog.hpp"
#include "ui/LegacyToolpathInfoDialog.hpp"
#include "ui/StartView.hpp"
#include "cam/CamEngine.hpp"
#include "db/ToolDatabase.hpp"
#include "relief/ImageReliefConverter.hpp"
#include "relief/ReliefPreviewSession.hpp"
#include "relief/SculptEngine.hpp"
#include "relief/ShapeEditor.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

class QProgressBar;
class QToolButton;

namespace degmill::cam {
class SimulationBlock;
class SimulationPlayer;
}

namespace degmill::ui {

class Paste3DModelDialog;
class ToolpathDock;
class ToolpathSettingsDock;
class SimulationControlWidget;
class FileProjectController;
class CamUiController;
class ReliefUiController;
class BitmapUiController;

class MainWindow : public QMainWindow {
    Q_OBJECT
    friend class FileProjectController;
    friend class CamUiController;
    friend class ReliefUiController;
    friend class BitmapUiController;

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void showWelcomeDialog();
    void switchToStartView();
    void switchToWorkspace();
    void showProfileToolpathPanel(int editingToolpathId = 0);
    void showPocketToolpathPanel(int editingToolpathId = 0);
    void showVCarveToolpathPanel(int editingToolpathId = 0);
    void showDrillingToolpathPanel(int editingToolpathId = 0);
    void showReliefToolpathPanel(int editingToolpathId = 0);
    void showZLevelRoughingToolpathPanel(int editingToolpathId = 0);
    void showFeatureMachiningToolpathPanel(int editingToolpathId = 0);
    void showRoundoverToolpathPanel(int editingToolpathId = 0);

    enum class ViewLayout { Tabbed, SideBySide };
    void setViewLayout(ViewLayout layout);
    [[nodiscard]] ViewLayout viewLayout() const noexcept { return m_viewLayout; }
    void setViewCurrentIndex(int index);
    [[nodiscard]] int viewCurrentIndex() const;
    void updateSideBySideButtonState();

    void applyTheme(bool isLight);
    [[nodiscard]] bool isLightTheme() const noexcept { return m_isLightTheme; }

    void openFileFromShell(const QString& filePath, bool confirmUnsaved = true);
    void setSuppressStartupRecovery(bool suppress) noexcept { m_suppressStartupRecovery = suppress; }

    [[nodiscard]] nlohmann::json exportWorkspaceLayoutJson() const;
    bool applyWorkspaceLayoutJson(const nlohmann::json& j, bool persistToSettings = true);
    void resetWorkspaceLayout();

protected:
    void closeEvent(QCloseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void onUndo();
    void onRedo();
    void onNewProject();
    void onOpenProject();
    void onOpenRecentProject(const QString& filePath);
    void onCloseModel();
    void onSaveProject();
    void onSaveProjectAs();
    void onQuickGuide();
    void onUserManual();
    void onWebsite();
    void onReportBug();
    void onSupportDonate();
    void onAbout();
    void onModelSetSize();
    void onModelFitToVectors();
    void onModelSetPosition();
    void onModelAdjustResolution();
    void onModelAddBorder();
    void onModelCrop();
    void onModelRotate(double angleDeg);
    void onModelMirror(bool horizontal, bool vertical);
    void onModelInvertZ();
    void onToolTriggered(CanvasTool tool);
    void onAssistantAction(AssistantAction action);
    void updateCoordinates(double x, double y);
    void onVectorsModified();
    void onLayersModified(const std::vector<core::VectorLayer>& layers);

    // Primitive creation slots
    void onCreateSingleLine(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY);
    void onCreateRectangle(double width, double height, double cornerRadius, double cx, double cy);
    void onCreateCircle(double radius, double cx, double cy);
    void onCreateEllipse(double rx, double ry, double cx, double cy, double rotDeg);
    void onCreateArc(double radius, double startAngleDeg, double endAngleDeg, double cx, double cy);
    void onCreatePolygon(size_t sides, double radius, double cx, double cy, double startAngleDeg);
    void onCreateStar(size_t points, double outerR, double innerR, double cx, double cy, double startAngleDeg);
    void onCreateText(const QString& text, const QString& fontName, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm = 0.0, int editingGroupId = 0);
    void onTextPreviewChanged(const QString& text, const QString& fontFamily, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm, bool active);
    void onTextEntitySelected(int groupId);
    [[nodiscard]] std::vector<core::Polyline> generateTextPolylines(const QString& text, const QString& fontName, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm);

    // Vector adjustments & diagnostics
    void onApplyOffset(double distance, int directionMode, int cornerType, double maxSharpPercent, double curveTolerance, bool deleteOriginal, bool selectNew);
    void onApplyFillet(double radiusMm, core::FilletType type);
    void onApplySplineVectors(double tolerance, bool preserveStraight, double minLineLength);
    void onApplyFitArcs(double tolerance, bool preserveSharpCorners, double cornerAngleDeg);
    void onApplyNesting(const geometry::NestSheet& sheet, const geometry::NestConfig& config, bool useSelectedVectorAsContainer);
    void onRunVectorDoctor();
    void onRunVectorDoctor(DoctorScope scope, double tolerance);
    void onFixOpenVectors(DoctorScope scope = DoctorScope::AllVisibleLayers, double tolerance = 0.02);
    void onCleanDuplicateNodes(DoctorScope scope = DoctorScope::AllVisibleLayers, double tolerance = 0.02);
    void onDeleteDuplicateVectors(DoctorScope scope = DoctorScope::AllVisibleLayers, double tolerance = 0.02);

    // Vector CAD interoperability
    void onImportVectors();
    void onExportVectors();
    void onVectorLibrary();
    void onSaveSelectionToVectorLibrary();

    // 2D Bitmap Layers
    void onImportBitmapImage();
    void onPasteBitmapFromClipboard();
    void onInvertBitmapColors();
    void onClearAllBitmaps();
    void onBitmapToVectorRequested();
    void onBitmapToReliefRequested();
    void onHalftoneRequested(bool preferToolpathMode = false);

    // Material setup & CAM Tool Database
    void onMaterialSetupRequested();
    void onToolDatabaseRequested();
    void onCreateCustomFormTool();
    void onThemeToggleRequested(bool isLight);
    void onPreferences();
    void onDelete();
    void applyAppSettings();
    void saveRecoveryDraft();
    void clearRecoveryDraft();
    void checkRecoveryDraft();

    // CAM Toolpaths
    void onCalculateProfileToolpath(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterProfileToolpath(const cam::ProfileParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculatePocketToolpath(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterPocketToolpath(const cam::PocketParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateVCarveToolpath(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterVCarveToolpath(const cam::VCarveParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateDrillingToolpath(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterDrillingToolpath(const cam::DrillingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateReliefToolpath(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterReliefToolpath(const cam::Relief3DParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateRoughingToolpath(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterRoughingToolpath(const cam::ZLevelRoughingParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateFeatureToolpath(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterFeatureToolpath(const cam::FeatureMachiningParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateRoundoverToolpath(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onCalculateLaterRoundoverToolpath(const cam::RoundoverParams& params, const db::ToolDefinition& tool, const QString& name, int editingId);
    void onRefreshVCarveWidthDepth();
    void onEditToolpath(int id);
    void onToolpathVisibilityChanged(int id, bool visible);
    void onToolpathDeleted(int id);
    void onToolpathsReordered(const std::vector<int>& ids);
    void onSaveToolpathsRequested();
    void onToolpathSummaryRequested(int toolpathId = -1);
    void onSaveToolpathsTemplate();
    void onLoadToolpathTemplate();
    void onRecalculateSelectedToolpath();
    void onBatchCalculateToolpaths();
    void onSave3DViewImage();
    void onFilePrint();
    void onFileExportPdf();
    void openPrintExportDialog(bool exportPdfDefault);
    void onSaveWorkspaceLayout();
    void onLoadWorkspaceLayout();
    [[nodiscard]] QString getUniqueToolpathName(const QString& baseName, int excludeId = 0) const;

    // 3D Relief operations
    void syncReliefToViewport();
    void onImportReliefFile();
    void onPaste3DModel();
    void onReliefLibrary();
    void onSaveActiveReliefToLibrary();
    void onResetRelief();
    void onInvertRelief();
    void onScaleRelief();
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
    void onExport3DMesh();
    void onExportHeightfieldImage();
    void onCreateTestDomeRelief();
    void onCreateBoundaryFromRelief();

    // 3D Machining Simulation
    void onSimulateToolpath(bool animated);
    void onSimulateAllToolpaths();
    void onSimulateSelectToolpaths();
    void onResetSimulation();
    void onDeleteSimulation();
    void onCreateReliefFromSimulation();
    void onDeleteWasteMaterial();
    void onWasteMaterialClicked(double worldX, double worldY);

    // Status bar progress indicators
    void showProgress(const QString& msg = QString(), int percent = -1, bool allowCancel = true, bool excludeUserInput = false);
    void hideProgress(const QString& msg = QString());

private:
    void setupUi();
    void createMenus();
    void createToolBars();
    void createDockWidgets();
    void createStatusBar();
    void updateContextToolBar(CanvasTool tool);
    void update3DToolBar();
    void updateSnapUI(bool enabled);
    bool maybeSave();
    void updateTitle();
    void syncDocumentToViewport(bool clearUndo = true);
    void applyStockMaterialSync(const core::StockMaterial& stock, bool markDocDirty = true);

    void updateSelectionStatus(const core::BoundingBox2D& bbox, size_t nodeCount, double totalLength, bool isClosed);
    void recordRecentProject(const QString& path);
    void updateRecentFilesMenu();
    void clearRecentFiles();
    void showPaste3DModelDialog(const relief::Mesh3D& mesh, const QString& baseName);

    // Unified Global Undo / Redo
    enum class ActionDomain {
        Vector,
        Bitmap,
        Relief,
        Toolpath,
        WholeModel
    };

    struct GlobalActionRecord {
        ActionDomain domain{ActionDomain::Vector};
        QString description;
        std::vector<core::VectorLayer> savedLayers;
        std::vector<core::BitmapLayer> savedBitmapLayers;
        size_t savedActiveBitmapIndex{0};
        core::StockMaterial savedStock;
        relief::ReliefStack savedReliefStack;
        std::vector<cam::Toolpath> savedToolpaths;
        bool hasToolpathsSnapshot{false};
        std::map<int, core::ProjectDocument::TextEntity> savedTextEntities;
        bool hasTextEntitiesSnapshot{false};
        std::vector<double> savedHGuidelines;
        std::vector<double> savedVGuidelines;
        std::vector<bool> savedHGuidelinesLocked;
        std::vector<bool> savedVGuidelinesLocked;
        bool hasGuidelinesSnapshot{false};
    };

    GlobalActionRecord captureWholeModelRecord(const QString& desc) const;
    void restoreWholeModelRecord(const GlobalActionRecord& rec);

    void pushBitmapUndo(const QString& desc);
    void pushReliefUndo(const QString& desc);
    void pushToolpathUndo(const QString& desc);
    void onVectorUndoPushed();
    void syncBitmapLayersToViews();
    void importBitmapImageWithDialog(const QImage& img, const QString& labelPath, const QString& undoDesc);
    bool buildBitmapSourceLayer(int sourceMode, bool darkenComposite, core::BitmapLayer& outLayer, QString& outSummary) const;
    void refreshVectorizeContext(const VectorizeBitmapConfig& cfg);
    std::vector<core::Polyline> runVectorizeTrace(const VectorizeBitmapConfig& cfg, bool isPreview);
    void refreshHalftoneContext(const HalftoneConfig& cfg);
    void updateHalftonePreviewAndEstimate(const HalftoneConfig& cfg, bool updatePreview);
    void executeHalftone(const HalftoneConfig& cfg);
    [[nodiscard]] std::vector<db::ToolDefinition> loadHalftoneToolsFromDb() const;
    void refreshReliefFromImageContext(const ReliefFromImageConfig& cfg);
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
    void applyReliefPreviewToViewports(
        const relief::HeightfieldMatrix& candidateActiveMatrix,
        std::optional<relief::HeightfieldMatrix> precomputedComposite = std::nullopt,
        std::optional<MeshGeometryBuffers> prebuiltBuffers = std::nullopt
    );
    void syncPendingReliefPreviewToVisibleViewports();
    void cancelActiveReliefPreview();
    void enterSideBySideForModelingTool();
    void dismissActiveToolPanelToAssistant(bool clearTransientSlots = true);
    void rebindActiveSculptSession(bool preserveBaseline);
    void endSculptSession();
    void startSculptStroke(double worldX, double worldY);
    void moveSculptStroke(double worldX, double worldY);
    void finishSculptStroke();
    void refreshSculptClipMask();
    std::vector<core::Polyline> selectedClosedVectorsForRelief() const;

    struct VectorizeCache {
        bool valid{false};
        int sourceMode{-1};
        int colorCount{0};
        geometry::QuantizedImage quantized;
        std::vector<bool> defaultMask;
        int detectedOtsu{128};
        double originX{0.0};
        double originY{0.0};
        double widthMm{0.0};
        double heightMm{0.0};
        double rotationDeg{0.0};
        QImage sourceRgba;
        QString summary;
    };
    VectorizeCache m_vectorizeCache;

    struct ReliefImageSourceCache {
        struct GridCache {
            bool valid{false};
            int gridW{0};
            int gridH{0};
            int channel{-1};
            double gamma{1.0};
            bool invert{false};
            bool zeroBg{false};
            double bgThresh{0.02};
            double preSmoothPx{0.0};
            double basReliefStrength{0.0};
            double detailBoost{0.35};
            relief::NormalizedSampleGrid grid;

            [[nodiscard]] bool matches(int w, int h, const relief::ImageReliefParams& params) const {
                if (!valid || !grid.valid() || gridW != w || gridH != h) return false;
                if (channel != static_cast<int>(params.channel)) return false;
                if (invert != params.invert || zeroBg != params.zeroBackground) return false;
                auto eq = [](double a, double b) { return std::abs(a - b) < 1e-6; };
                return eq(gamma, params.gamma) &&
                       eq(bgThresh, params.backgroundThreshold) &&
                       eq(preSmoothPx, params.preSmoothPx) &&
                       eq(basReliefStrength, params.basReliefStrength) &&
                       eq(detailBoost, params.detailBoost);
            }

            void store(int w, int h, const relief::ImageReliefParams& params, relief::NormalizedSampleGrid g) {
                valid = g.valid();
                gridW = w;
                gridH = h;
                channel = static_cast<int>(params.channel);
                gamma = params.gamma;
                invert = params.invert;
                zeroBg = params.zeroBackground;
                bgThresh = params.backgroundThreshold;
                preSmoothPx = params.preSmoothPx;
                basReliefStrength = params.basReliefStrength;
                detailBoost = params.detailBoost;
                grid = std::move(g);
            }
        };

        bool valid{false};
        int sourceMode{-1};
        core::BitmapLayer layer;
        QString summary;
        GridCache fullGrid;
    };
    ReliefImageSourceCache m_reliefImageCache;
    relief::ReliefPreviewSession m_reliefPreviewSession;
    std::shared_ptr<std::atomic<uint64_t>> m_reliefPreviewGenToken{
        std::make_shared<std::atomic<uint64_t>>(0)};
    bool m_previewPending2DSync{false};
    bool m_previewPending3DSync{false};
    bool m_pending2DCommittedReliefSync{false};
    bool m_restoreTabbed2DOnToolDismiss{false};
    uint64_t m_shapePreviewReadyGen{0};
    ShapeEditorConfig m_completedShapePreviewCfg;
    uint64_t m_shapeDistanceCacheKey{0};
    std::shared_ptr<const relief::ShapeDistanceField> m_shapeDistanceCache;
    uint64_t m_extrudePreviewReadyGen{0};
    ExtrudeReliefConfig m_completedExtrudePreviewCfg;
    uint64_t m_twoRailPreviewReadyGen{0};
    TwoRailSweepUiConfig m_completedTwoRailPreviewCfg;
    uint64_t m_spinPreviewReadyGen{0};
    SpinTurnUiConfig m_completedSpinPreviewCfg;
    uint64_t m_weavePreviewReadyGen{0};
    WeaveReliefUiConfig m_completedWeavePreviewCfg;
    uint64_t m_texturePreviewReadyGen{0};
    TextureReliefUiConfig m_completedTexturePreviewCfg;
    uint64_t m_offsetReliefPreviewReadyGen{0};
    OffsetReliefUiConfig m_completedOffsetReliefPreviewCfg;
    uint64_t m_embossPreviewReadyGen{0};
    EmbossReliefUiConfig m_completedEmbossPreviewCfg;
    uint64_t m_scaleReliefPreviewReadyGen{0};
    ScaleReliefUiConfig m_completedScaleReliefPreviewCfg;
    uint64_t m_zeroPreviewReadyGen{0};
    ZeroReliefUiConfig m_completedZeroPreviewCfg;
    relief::HeightfieldMatrix m_latestPreviewCandidate;
    relief::HeightfieldMatrix m_latestPreviewComposite;
    MeshGeometryBuffers m_latestPreviewBuffers;

    // Interactive 3D Sculpting Session (Stage 7B)
    std::unique_ptr<relief::SculptSession> m_sculptSession;
    relief::HeightfieldMatrix m_sculptSessionBaseline;
    relief::HeightfieldMatrix m_sculptStrokePreMatrix;
    relief::HeightfieldMatrix m_sculptLiveComposite;
    relief::RasterMask m_sculptCachedMask;
    relief::SculptDirtyRect m_sculptStrokeDirty;
    core::Point2D m_sculptLastWorldPt{0.0, 0.0};
    bool m_sculptStrokeInProgress{false};
    bool m_sculptStrokeModified{false};

    std::vector<GlobalActionRecord> m_globalUndoHistory;
    std::vector<GlobalActionRecord> m_globalRedoHistory;

    core::ProjectDocument m_document;

    // View Switching: Start Screen vs CAD/CAM Workspace
    QStackedWidget*       m_centralStack{nullptr};
    StartView*            m_startView{nullptr};
    QWidget*              m_workspaceContainer{nullptr};

    QWidget*              m_centralViewContainer{nullptr};
    QSplitter*            m_viewSplitter{nullptr};
    QTabBar*              m_viewTabBar{nullptr};
    ViewLayout            m_viewLayout{ViewLayout::Tabbed};
    QAction*              m_actTileSideBySide{nullptr};
    QPushButton*          m_btnTileSideBySide{nullptr};
    CanvasContainer*      m_canvasContainer{nullptr};
    Viewport2D*           m_viewport2D{nullptr};
    Viewport3D*           m_viewport3D{nullptr};

    AssistantDock*        m_assistantDock{nullptr};
    ToolSettingsDock*     m_toolSettingsDock{nullptr};
    ToolpathSettingsDock* m_toolpathSettingsDock{nullptr};
    VectorLayersDock*     m_vectorLayersDock{nullptr};
    ReliefLayersDock*     m_reliefLayersDock{nullptr};
    BitmapLayersDock*     m_bitmapLayersDock{nullptr};
    ToolpathDock*         m_toolpathDock{nullptr};

    QMenu*                m_recentFilesMenu{nullptr};
    std::vector<QMenu*>   m_modelOnlyMenus;
    std::vector<QAction*> m_modelOnlyActions;
    QMap<QString, QAction*> m_shortcutActions;

    void                  updateWorkspaceAvailability(bool modelOpen);
    void                  applyShortcutsFromSettings();

    QToolBar*             m_contextToolBar{nullptr};
    QPushButton*          m_btnSnap{nullptr};
    QAction*              m_actSnapToggle{nullptr};
    QAction*              m_actShowRapidMenu{nullptr};
    QAction*              m_actShowFeedMenu{nullptr};
    QAction*              m_actShowDirectionArrowsMenu{nullptr};
    QAction*              m_actShowZeroPlaneMenu{nullptr};
    QAction*              m_actShowStockBlockMenu{nullptr};
    QAction*              m_actShowVectors3DMenu{nullptr};
    QAction*              m_actShowOrigin3DMenu{nullptr};
    QAction*              m_actShowToolpathsMenu{nullptr};
    QAction*              m_actReliefDepthMenu{nullptr};
    QAction*              m_actShowBridgesMenu{nullptr};
    QAction*              m_actShowGridMenu{nullptr};
    QAction*              m_actShowGuidelinesMenu{nullptr};
    QAction*              m_actShowVectorDirectionMenu{nullptr};
    QAction*              m_actShowOrigin2DMenu{nullptr};
    QPointer<QAction>     m_actAxes2D;
    QPointer<QAction>     m_actSnap2D;
    QPointer<QAction>     m_actShowRapid3D;
    QPointer<QAction>     m_actShowFeed3D;
    QPointer<QAction>     m_actZeroPlane3D;
    QPointer<QAction>     m_actOrigin3D;
    QPointer<QAction>     m_actVectors3D;
    QPointer<QAction>     m_actStockBlock;
    QPointer<QAction>     m_actHeightSpectrum;
    QPointer<QAction>     m_actReliefDepth2D;
    QPointer<QSlider>     m_sliderReliefOpacity2D;
    bool                  m_isLightTheme{false};
    ThemePillSwitch*      m_toolBarThemeSwitch{nullptr};

    [[nodiscard]] QString darkStyleSheet() const;
    [[nodiscard]] QString lightStyleSheet() const;
    void                  updateToolBarTheme(bool isLight);
    void                  appendThemeSwitchToToolBar();

    QLabel*               m_statusModeLabel{nullptr};
    QLabel*               m_statusCoordLabel{nullptr};
    QLabel*               m_statusSelectionLabel{nullptr};
    QWidget*              m_statusProgressContainer{nullptr};
    QLabel*               m_statusProgressLabel{nullptr};
    QProgressBar*         m_statusProgressBar{nullptr};
    QToolButton*          m_btnCancelProgress{nullptr};
    std::atomic<bool>     m_cancelCalculationRequested{false};

    bool                  m_isModelOpen{false};
    Paste3DModelDialog*   m_activePaste3DDialog{nullptr};

    QSplitter*            m_workspaceSplitter{nullptr};
    QSplitter*            m_leftSplitter{nullptr};
    QTabWidget*           m_leftPrimaryTabs{nullptr};
    QTabWidget*           m_rightTabs{nullptr};
    QWidget*              m_bottomBar{nullptr};
    int                   m_savedAssistantWidth{260};
    int                   m_savedToolpathWidth{300};
    int                   m_savedRightWidth{280};

    void                  onToolpathPanelClosed();
    void                  finalizeToolpathUpdate(int targetTpId);
    void                  syncSaveToolpathsDialog();
    void                  markToolpathsOutdated(bool vectorsChanged, bool reliefChanged);
    bool                  recalculateToolpathsByIds(const std::vector<int>& ids,
                                                    std::vector<cam::Toolpath>& outUpdated,
                                                    QString* outError = nullptr);
    void                  showLegacyToolpathInfoDialog(const cam::Toolpath& tp);
    void                  selectVectorRefsInViewport(const std::vector<std::pair<size_t, size_t>>& refs);
    void                  applyLinkedVectorSelection(const std::vector<std::pair<size_t, size_t>>& refs,
                                                     bool switchTo2DTab);
    void                  onAutoFillFromLegacyReference(cam::ToolpathStrategy targetStrategy, const cam::Toolpath& legacyTp);
    QPointer<SaveToolpathsDialog>      m_saveToolpathsDialog{nullptr};
    QPointer<LegacyToolpathInfoDialog> m_legacyInfoDialog{nullptr};
    int                   m_lastAppliedDefault3DMaterial{-1};

    // 3D Machining Simulation State & Actions
    void                  setupSimulationUI();
    void                  updateSimulationStateUI();
    bool                  ensureSimulationBlock();

    std::unique_ptr<cam::SimulationBlock>  m_simulationBlock;
    std::unique_ptr<cam::SimulationPlayer> m_simulationPlayer;
    SimulationControlWidget*               m_simControlWidget{nullptr};

    QToolBar*                              m_simulationToolBar{nullptr};
    QAction*                               m_actSimAnimated{nullptr};
    QAction*                               m_actSimFast{nullptr};
    QAction*                               m_actSimAll{nullptr};
    QAction*                               m_actSimSelect{nullptr};
    QAction*                               m_actCreateReliefFromSim{nullptr};
    QAction*                               m_actResetSimulation{nullptr};
    QAction*                               m_actDeleteSimulation{nullptr};
    QAction*                               m_actDeleteWasteMaterial{nullptr};
    QPointer<QAction>                      m_actBitmapInvert{nullptr};
    QPointer<QAction>                      m_actFilePrint{nullptr};
    QPointer<QAction>                      m_actFileExportPdf{nullptr};
    QTimer*                                m_autoSaveTimer{nullptr};
    bool                                   m_suppressStartupRecovery{false};

    std::unique_ptr<FileProjectController> m_fileController;
    std::unique_ptr<CamUiController>       m_camController;
    std::unique_ptr<ReliefUiController>    m_reliefController;
    std::unique_ptr<BitmapUiController>    m_bitmapController;
};

} // namespace degmill::ui
