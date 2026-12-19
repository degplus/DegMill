// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDockWidget>
#include <QStackedWidget>
#include <QWidget>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QLineEdit>
#include <QFontComboBox>
#include <QPushButton>
#include <QRadioButton>
#include <QCheckBox>
#include <QComboBox>
#include <QSlider>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QScrollArea>
#include "core/Types.hpp"
#include "core/AppSettings.hpp"
#include "core/Polyline.hpp"
#include "ui/UnitSpinHelper.hpp"
#include "geometry/NestingEngine.hpp"
#include "geometry/TransformEngine.hpp"
#include "geometry/BitmapTracer.hpp"
#include "geometry/HalftoneEngine.hpp"
#include "cam/Toolpath.hpp"
#include "relief/ImageReliefConverter.hpp"
#include "relief/ReliefFilters.hpp"
#include "relief/ShapeEditor.hpp"
#include "relief/ExtrudeEngine.hpp"
#include "relief/TwoRailSweep.hpp"
#include "relief/SpinTurnEngine.hpp"
#include "relief/WeaveEngine.hpp"
#include "relief/TextureGenerator.hpp"
#include "relief/SculptEngine.hpp"
#include <optional>
#include <QListWidget>
#include <QTimer>

namespace degmill::ui {

enum class MirrorMode;

enum class ActivePanel {
    Empty,
    SelectInfo,
    NodeEdit,
    CreateSingleLine,
    CreateRectangle,
    CreateCircle,
    CreateEllipse,
    CreateArc,
    CreatePolygon,
    CreateStar,
    CreatePolyline,
    CreateText,
    OffsetVectors,
    FilletVectors,
    VectorDoctor,
    Measure,
    SplineVectors,
    MirrorVectors,
    ClipBoundary,
    FitArcs,
    Nesting,
    BlockRotateCopy,
    PasteAlongCurve,
    EnvelopeDistortion,
    TransformRelief,
    CreateBridges,
    VectorizeBitmap,
    ReliefFromImage,
    SmoothRelief,
    Halftone,
    ShapeEditor,
    ExtrudeRelief,
    TwoRailSweep,
    SpinTurn,
    WeaveRelief,
    TextureRelief,
    OffsetRelief,
    EmbossRelief,
    ScaleRelief,
    ZeroRelief,
    Sculpting
};

struct HalftoneConfig {
    geometry::HalftoneParams params;
    int toolId{0};
    QString toolpathName{QStringLiteral("CNC Halftone 1")};
    double stepdown{1.5};
    double feedRate{1800.0};
    double plungeRate{500.0};
    int    spindleSpeed{18000};
};

struct ReliefFromImageConfig {
    int sourceMode{0}; // 0 = Active Bitmap Layer, 1 = All Visible Layers (Merged)
    relief::ImageReliefParams params;
    bool livePreview{true};
};

struct SmoothReliefConfig {
    relief::SmoothReliefParams params;
    bool livePreview{true};
};

struct ShapeEditorConfig {
    relief::ShapeParameters params;
    relief::BlendMode blendMode{relief::BlendMode::Add};
    bool livePreview{true};
};

struct ExtrudeReliefConfig {
    relief::ExtrudeConfig params;
    bool livePreview{true};
};

struct TwoRailSweepUiConfig {
    relief::TwoRailSweepConfig params;
    bool livePreview{true};
};

struct SpinTurnUiConfig {
    relief::SpinTurnConfig params;
    bool livePreview{true};
};

struct WeaveReliefUiConfig {
    relief::WeaveParameters params;
    bool livePreview{true};
};

struct TextureReliefUiConfig {
    relief::TextureParameters params;
    bool livePreview{true};
};

struct OffsetReliefUiConfig {
    relief::OffsetReliefParams params;
    bool livePreview{true};
};

struct EmbossReliefUiConfig {
    relief::EmbossReliefParams params;
    bool livePreview{true};
};

struct ScaleReliefUiConfig {
    relief::ScaleReliefParams params;
    bool livePreview{true};
};

struct ZeroReliefUiConfig {
    relief::ZeroVectorScope scope{relief::ZeroVectorScope::Inside};
    double featherMm{0.0};
    bool livePreview{true};
};

struct SculptUiConfig {
    relief::SculptBrush brush;
    bool clipToSelectedVectors{false};
    int materialPreset{3}; // 0=LightWood, 1=GoldBrass, 2=SilverCad, 3=ResinWax, 4=HeightSpectrum
    int visualMaxDim{0};   // 0=Native 1:1, 1024=Balanced, 512=Fast
};

struct VectorizeBitmapConfig {
    int sourceMode{0};               // 0 = Active Bitmap Layer, 1 = All Visible Layers (Merged)
    bool reduceColors{false};        // false = Black & White, true = Reduce Colors
    bool autoOtsu{true};
    int threshold{128};              // 0..255 manual cutoff when autoOtsu == false
    int colorCount{4};               // 2..16 quantized colors
    std::vector<bool> selectedSwatches;
    int specklePx{4};                // 0..100 despeckle minimum pixel area (turdSize)
    double smoothTolerance{0.25};    // 0.00..1.00 curve smoothing tolerance (optTolerance)
    double cornerThreshold{1.00};    // 0.00..1.334 corner sharpness threshold
};

enum class DoctorScope {
    AllVisibleLayers = 0,
    ActiveLayer = 1,
    Selected = 2
};

class ToolSettingsDock : public QDockWidget {
    Q_OBJECT

public:
    explicit ToolSettingsDock(QWidget* parent = nullptr);
    ~ToolSettingsDock() override = default;

    void showPanel(ActivePanel panel);
    [[nodiscard]] ActivePanel currentPanel() const noexcept { return m_currentPanel; }
    void updateSelectionInfo(const core::BoundingBox2D& bbox, size_t nodeCount, double totalLength, bool isClosed);
    void updateNodeInfo(size_t nodeIndex, const core::Point2D& pt, core::NodeType type);
    void setNodeEditDirectionArrowsVisible(bool show);
    [[nodiscard]] bool isNodeEditDirectionArrowsVisible() const noexcept;
    void updateMeasurement(const core::Point2D& p1, const core::Point2D& p2);
    void updatePivot(const core::Point2D& pt);
    void updateSplineVectorInfo(size_t lines, size_t beziers, size_t arcs, size_t totalSpans, size_t points);
    void updateFitArcsVectorInfo(size_t lines, size_t beziers, size_t arcs, size_t totalSpans, size_t points);
    void setFitArcsSummary(const QString& summary);
    void setDoctorReportStatus(size_t contours, size_t openContours, size_t duplicateNodes, size_t selfIntersections, size_t duplicateVectors = 0);
    void updateNestingResults(const geometry::NestResult& result);
    void loadTextEntity(int groupId, const QString& text, const QString& fontFamily, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm);
    void setTextOrigin(double cx, double cy);
    void cancelTextEdit();
    void emitTextPreview();
    void emitOffsetPreview();
    void emitTransformPreview();
    void emitMirrorPreview();
    void focusTextInput();
    void setModelDimensions(double width, double height);
    void updateDisplayUnits();
    void applyDefaultPreferences();
    void updateRotateCenter(const core::Point2D& center);
    void setPickedContainerVector(const core::Polyline& poly);
    void clearPickedContainerVector();

    // Live Draft Synchronization Slots
    void updateSingleLineDraft(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY);
    void updateRectangleDraft(double width, double height, double cornerRadius, double cx, double cy);
    void updateCircleDraft(double radius, double cx, double cy);
    void updateEllipseDraft(double rx, double ry, double cx, double cy, double angleDeg);
    void updatePolygonDraft(size_t sides, double radius, double cx, double cy, double angleDeg);
    void updateStarDraft(size_t points, double rOuter, double rInner, double cx, double cy, double angleDeg);
    void updateArcDraft(double radius, double startAngleDeg, double endAngleDeg, double cx, double cy);
    void setVectorizeContext(const QString& sourceSummary,
                             bool hasValidSource,
                             const std::vector<geometry::RgbColor>& palette,
                             const std::vector<bool>& selectedMask,
                             int detectedOtsu);
    void setVectorizePreviewActive(bool active);
    [[nodiscard]] VectorizeBitmapConfig vectorizeConfig() const;

    void setReliefFromImageContext(const QString& sourceSummary, bool hasValidSource);
    [[nodiscard]] ReliefFromImageConfig reliefFromImageConfig() const;

    void setSmoothReliefContext(size_t selectedClosedVectorsCount, bool hasRelief);
    [[nodiscard]] SmoothReliefConfig smoothReliefConfig() const;

    void setShapeEditorContext(size_t selectedClosedVectorsCount, const core::StockMaterial& stock);
    [[nodiscard]] ShapeEditorConfig shapeEditorConfig() const;
    void setShapeEditorConfig(const ShapeEditorConfig& config);
    void resetShapeEditorConfig();

    void setExtrudeDriveCurves(const std::vector<core::Polyline>& curves);
    void setExtrudeStartProfile(const std::optional<core::Polyline>& profile);
    void setExtrudeEndProfile(const std::optional<core::Polyline>& profile);
    void setExtrudeZModulation(const std::optional<core::Polyline>& curve);
    [[nodiscard]] ExtrudeReliefConfig extrudeReliefConfig() const;
    void resetExtrudeReliefConfig();

    void setTwoRail1(const std::optional<core::Polyline>& rail);
    void setTwoRail2(const std::optional<core::Polyline>& rail);
    void swapTwoRailRails();
    bool addTwoRailCrossSection(const core::Polyline& profile);
    void clearTwoRailCrossSections();
    [[nodiscard]] TwoRailSweepUiConfig twoRailSweepConfig() const;
    void resetTwoRailSweepConfig();

    void setSpinTurnProfile(const std::optional<core::Polyline>& profile);
    [[nodiscard]] SpinTurnUiConfig spinTurnConfig() const;
    void resetSpinTurnConfig();

    void setWeaveRibbons(const std::vector<core::Polyline>& ribbons);
    [[nodiscard]] WeaveReliefUiConfig weaveReliefConfig() const;
    void resetWeaveReliefConfig();

    void setTextureContext(const std::vector<core::Polyline>& closedMaskVectors);
    [[nodiscard]] TextureReliefUiConfig textureReliefConfig() const;
    void resetTextureReliefConfig();

    void setOffsetReliefContext(size_t closedVectorCount, bool hasRelief, double stockThicknessMm = 25.0);
    [[nodiscard]] OffsetReliefUiConfig offsetReliefConfig() const;
    void resetOffsetReliefConfig();

    void setEmbossReliefContext(size_t closedVectorCount, bool hasRelief, double stockThicknessMm = 25.0);
    [[nodiscard]] EmbossReliefUiConfig embossReliefConfig() const;
    void resetEmbossReliefConfig();

    void setScaleReliefContext(size_t closedVectorCount, bool hasRelief, double minZMm, double maxZMm, double stockThicknessMm = 25.0);
    [[nodiscard]] ScaleReliefUiConfig scaleReliefConfig() const;
    void resetScaleReliefConfig();

    void setZeroReliefContext(size_t closedVectorCount, bool hasRelief);
    void setZeroReliefScope(relief::ZeroVectorScope scope);
    [[nodiscard]] ZeroReliefUiConfig zeroReliefConfig() const;
    void resetZeroReliefConfig();

    void setSculptContext(size_t closedVectorCount, const QString& layerName, int currentMaterialPreset);
    void setSculptBrushType(relief::BrushType type);
    void adjustSculptBrushRadius(int steps);
    [[nodiscard]] SculptUiConfig sculptConfig() const;
    void resetSculptConfig();

    void setHalftoneContext(const QString& sourceSummary, bool hasValidSource, size_t closedMaskVectorCount);
    void setHalftoneTools(const std::vector<db::ToolDefinition>& tools, int selectToolId = -1);
    void setHalftoneOutputMode(geometry::HalftoneOutput output);
    void setHalftonePreviewActive(bool active);
    void setHalftoneEstimate(const geometry::HalftoneEstimate& estimate);
    void loadFromHalftoneToolpath(const cam::Toolpath& tp);
    [[nodiscard]] HalftoneConfig halftoneConfig() const;
    [[nodiscard]] db::ToolDefinition selectedHalftoneTool() const;

    void updateTheme(bool isLight);

signals:
    void panelActivated();

    // Creation signals
    void createSingleLineRequested(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY);
    void singleLineParametersChanged(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY);
    void createRectangleRequested(double width, double height, double cornerRadius, double centerX, double centerY);
    void createCircleRequested(double radius, double centerX, double centerY);
    void rectangleParametersChanged(double width, double height, double cornerRadius, double cx, double cy);
    void circleParametersChanged(double radius, double cx, double cy);
    void ellipseParametersChanged(double rx, double ry, double cx, double cy, double angleDeg);
    void polygonParametersChanged(size_t sides, double radius, double cx, double cy, double angleDeg);
    void starParametersChanged(size_t points, double rOuter, double rInner, double cx, double cy, double angleDeg);
    void arcParametersChanged(double radius, double startAngleDeg, double endAngleDeg, double cx, double cy);
    void createEllipseRequested(double radiusX, double radiusY, double centerX, double centerY, double rotationDeg);
    void createArcRequested(double radius, double startAngleDeg, double endAngleDeg, double centerX, double centerY);
    void createPolygonRequested(size_t sides, double radius, double centerX, double centerY, double startAngleDeg);
    void createStarRequested(size_t points, double outerRadius, double innerRadius, double centerX, double centerY, double startAngleDeg);
    void createTextRequested(const QString& text, const QString& fontFamily, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm, int editingGroupId = 0);
    void textPreviewChanged(const QString& text, const QString& fontFamily, double heightMm, bool bold, bool italic, double cx, double cy, int fontType, double trackingMm, bool active);
    void addPolylinePointRequested(double x, double y);
    void undoPolylinePointRequested();
    void finishPolylineRequested(bool close);
    void polygonSidesChanged(size_t sides);
    void starRatioChanged(size_t points, double innerRadiusRatio);
    void arcModeChanged(int modeIndex);

    // Node edit actions
    void nodeSmoothRequested();
    void nodeCuspRequested();
    void nodeLineRequested();
    void nodeSymmetricRequested();
    void nodeInsertRequested();
    void nodeDeleteRequested();
    void nodeToggleCloseRequested();
    void nodeCutRequested();
    void spanRemoveRequested();
    void spanLineRequested();
    void spanArcRequested();
    void spanBezierRequested();
    void nodeEditDirectionArrowsToggled(bool show);

    // Transform actions
    void mirrorHorizontalRequested();
    void mirrorVerticalRequested();
    void rotate90Requested();
    void deleteSelectedRequested();
    void applyTransformRequested(int anchorIndex, double posX, double posY, double width, double height, double angleDeg, bool applyPos, bool applySize, bool applyRot);
    void transformPreviewRequested(int anchorIndex, double posX, double posY, double width, double height, double angleDeg);
    void clearTransformPreviewRequested();
    void pivotChanged(const core::Point2D& pt);

    // Vector operations
    void applyOffsetRequested(double distance, int directionMode, int cornerType, double maxSharpPercent, double curveTolerance, bool deleteOriginal, bool selectNew);
    void offsetParametersChanged(double distance, int directionMode, int cornerType, double maxSharpPercent, double curveTolerance);
    void clearOffsetPreviewRequested();
    void applyFilletRequested(double radiusMm, core::FilletType type);
    void filletSettingsChanged(double radiusMm, core::FilletType type);
    void cancelFilletRequested();
    void applySplineVectorsRequested(double tolerance, bool preserveStraight, double minLineLength);
    void runVectorDoctorRequested(DoctorScope scope, double tolerance);
    void fixOpenVectorsRequested(DoctorScope scope, double tolerance);
    void cleanDuplicateNodesRequested(DoctorScope scope, double tolerance);
    void deleteDuplicateVectorsRequested(DoctorScope scope, double tolerance);
    void clearDoctorMarkersRequested();

    // Mirror actions
    void mirrorRequested(MirrorMode mode, bool copyOriginal, bool joinMirrored);
    void mirrorAcrossLineRequested(bool copyOriginal, bool joinMirrored);
    void mirrorPreviewRequested(bool active, MirrorMode mode, bool copyOriginal);

    // Clip to boundary actions
    void clipBoundaryRequested(bool keepInside, bool deleteBoundary);

    // Fit Arcs actions
    void applyFitArcsRequested(double tolerance, bool preserveSharpCorners, double cornerAngleDeg);

    // Nesting actions
    void runNestingRequested(const geometry::NestSheet& sheet, const geometry::NestConfig& config, bool useSelectedVectorAsContainer);
    void requestModelDimensionsForNesting();
    void pickContainerVectorRequested();

    // Phase 9: Advanced Duplication & Distortion
    void blockCopyRequested(const geometry::BlockCopyConfig& config);
    void rotateCopyRequested(const geometry::RotateCopyConfig& config);
    void pasteAlongCurveRequested(const geometry::PasteAlongCurveConfig& config);
    void envelopeDistortionRequested(geometry::EnvelopePreset preset, double intensity);
    void requestSelectionCenterForRotate();

    // Phase 20: Transform Relief / 3D Model
    void pasteReliefRequested(bool toNewLayer, int combineMode);
    void reliefTransformParamChanged();

    // Bridge / Holding Tabs
    void createBridgesRequested(int distribution, double value, double length, double thickness, bool is3D, bool onStartPoint);
    void deleteAllBridgesRequested();

    // Vectorize Bitmap (Stage 2)
    void vectorizeSourceOrColorsChanged(const VectorizeBitmapConfig& config);
    void vectorizePreviewRequested(const VectorizeBitmapConfig& config, bool previewEnabled);
    void vectorizeCreateRequested(const VectorizeBitmapConfig& config);

    // Relief from Image & Smooth Relief (Stage 3)
    void reliefFromImageSourceChanged(const ReliefFromImageConfig& config);
    void reliefFromImagePreviewRequested(const ReliefFromImageConfig& config);
    void reliefFromImageApplyRequested(const ReliefFromImageConfig& config);
    void reliefFromImageCancelRequested();

    void smoothReliefPreviewRequested(const SmoothReliefConfig& config);
    void smoothReliefApplyRequested(const SmoothReliefConfig& config);
    void smoothReliefCancelRequested();

    void shapeEditorPreviewRequested(const ShapeEditorConfig& config);
    void shapeEditorApplyRequested(const ShapeEditorConfig& config);
    void shapeEditorCancelRequested();

    // Extrude Relief (Stage 5B)
    void extrudeSelectRoleRequested(int role); // 0=Drive, 1=Start, 2=End, 3=ZMod
    void extrudePreviewRequested(const ExtrudeReliefConfig& config);
    void extrudeApplyRequested(const ExtrudeReliefConfig& config);
    void extrudeCancelRequested();

    // Two-Rail Sweep (Stage 5C)
    void twoRailSelectRoleRequested(int role); // 0=Rail1, 1=Rail2, 2=AddSection
    void twoRailPreviewRequested(const TwoRailSweepUiConfig& config);
    void twoRailApplyRequested(const TwoRailSweepUiConfig& config);
    void twoRailCancelRequested();

    // Spin / Turn (Stage 6A)
    void spinTurnSelectProfileRequested();
    void spinTurnPreviewRequested(const SpinTurnUiConfig& config);
    void spinTurnApplyRequested(const SpinTurnUiConfig& config);
    void spinTurnCancelRequested();

    // Weave Relief (Stage 6A)
    void weaveSelectRibbonsRequested();
    void weavePreviewRequested(const WeaveReliefUiConfig& config);
    void weaveApplyRequested(const WeaveReliefUiConfig& config);
    void weaveCancelRequested();

    // Texture / Offset / Emboss Relief (Stage 6B)
    void texturePreviewRequested(const TextureReliefUiConfig& config);
    void textureApplyRequested(const TextureReliefUiConfig& config);
    void textureCancelRequested();

    void offsetReliefPreviewRequested(const OffsetReliefUiConfig& config);
    void offsetReliefApplyRequested(const OffsetReliefUiConfig& config);
    void offsetReliefCancelRequested();

    void embossReliefPreviewRequested(const EmbossReliefUiConfig& config);
    void embossReliefApplyRequested(const EmbossReliefUiConfig& config);
    void embossReliefCancelRequested();

    void scaleReliefPreviewRequested(const ScaleReliefUiConfig& config);
    void scaleReliefApplyRequested(const ScaleReliefUiConfig& config);
    void scaleReliefCancelRequested();

    void zeroReliefPreviewRequested(const ZeroReliefUiConfig& config);
    void zeroReliefApplyRequested(const ZeroReliefUiConfig& config);
    void zeroReliefCancelRequested();

    // Interactive 3D Sculpting (Stage 7B)
    void sculptConfigChanged(const SculptUiConfig& config);
    void sculptResetBaselineRequested();
    void sculptMaterialChanged(int materialPreset);
    void sculptCloseRequested();

    // CNC Halftone (Stage 3.5B)
    void halftoneSourceOrParamsChanged(const HalftoneConfig& config);
    void halftonePreviewRequested(const HalftoneConfig& config, bool previewEnabled);
    void halftoneExecuteRequested(const HalftoneConfig& config);
    void halftoneCancelRequested();

    // Generic panel dismissal via Escape key inside ToolSettingsDock
    void panelEscapeDismissRequested();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    void setupUi();

    QWidget* createEmptyPanel();
    QWidget* createSelectPanel();
    QWidget* createNodeEditPanel();
    QWidget* createSingleLinePanel();
    QWidget* createRectanglePanel();
    QWidget* createCirclePanel();
    QWidget* createEllipsePanel();
    QWidget* createArcPanel();
    QWidget* createPolygonPanel();
    QWidget* createStarPanel();
    QWidget* createPolylinePanel();
    QWidget* createTextPanel();
    QWidget* createOffsetPanel();
    QWidget* createFilletPanel();
    QWidget* createVectorDoctorPanel();
    QWidget* createMeasurePanel();
    QWidget* createSplineVectorsPanel();
    QWidget* createMirrorVectorsPanel();
    QWidget* createClipBoundaryPanel();
    QWidget* createFitArcsVectorsPanel();
    QWidget* createNestingPanel();
    QWidget* createBlockRotateCopyPanel();
    QWidget* createPasteAlongCurvePanel();
    QWidget* createEnvelopeDistortionPanel();
    QWidget* createTransformReliefPanel();
    QWidget* createBridgesPanel();
    QWidget* createVectorizeBitmapPanel();
    QWidget* createReliefFromImagePanel();
    QWidget* createSmoothReliefPanel();
    QWidget* createHalftonePanel();
    QWidget* createShapeEditorPanel();
    QWidget* createExtrudeReliefPanel();
    QWidget* createTwoRailSweepPanel();
    QWidget* createSpinTurnPanel();
    QWidget* createWeaveReliefPanel();
    QWidget* createTextureReliefPanel();
    QWidget* createOffsetReliefPanel();
    QWidget* createEmbossReliefPanel();
    QWidget* createScaleReliefPanel();
    QWidget* createZeroReliefPanel();
    QWidget* createSculptingPanel();
    void updateVecSwatchStyles();
    void updateHalftoneEnablement();
    void updateShapeEditorEnablement();
    void updateExtrudeEnablement();
    void updateTwoRailEnablement();
    void updateSpinTurnEnablement();
    void updateWeaveEnablement();
    void updateTextureEnablement();
    void updateOffsetReliefEnablement();
    void updateEmbossReliefEnablement();
    void updateScaleReliefEnablement();
    void updateScaleReliefRangeLabel();
    void updateZeroReliefEnablement();
    void updateSculptEnablement();
    void syncHalftoneToolFeedsFromSelection();
    void updateBlockDirIcons();
    void applyModernPanelTheme(QWidget* panelRoot, bool isLight);
    void scheduleReliefFromImagePreview(bool immediate = false);
    void scheduleSmoothReliefPreview(bool immediate = false);
    void scheduleShapeEditorPreview(bool immediate = false);
    void scheduleExtrudePreview(bool immediate = false);
    void scheduleTwoRailPreview(bool immediate = false);
    void scheduleSpinTurnPreview(bool immediate = false);
    void scheduleWeavePreview(bool immediate = false);
    void scheduleTexturePreview(bool immediate = false);
    void scheduleOffsetReliefPreview(bool immediate = false);
    void scheduleEmbossReliefPreview(bool immediate = false);
    void scheduleScaleReliefPreview(bool immediate = false);
    void scheduleZeroReliefPreview(bool immediate = false);

    struct DistanceSpinEntry {
        QDoubleSpinBox* spin{nullptr};
        SpinUnitKind    kind{SpinUnitKind::CoarseLength};
        double          minMm{0.0};
        double          maxMm{0.0};
        double          stepMm{1.0};
        QSlider*        slider{nullptr};
        double          sliderScale{10.0};
    };
    void registerDistanceSpin(
        QDoubleSpinBox* spin,
        double minMm,
        double maxMm,
        double stepMm,
        double initialMm,
        SpinUnitKind kind = SpinUnitKind::CoarseLength,
        QSlider* slider = nullptr,
        double sliderScale = 10.0
    );
    [[nodiscard]] double readDistanceMm(const QDoubleSpinBox* spin) const noexcept;
    void writeDistanceMm(QDoubleSpinBox* spin, double valMm) const;
    void writeDistanceSliderMm(QSlider* slider, double scale, QDoubleSpinBox* spin, double valMm) const;

    template <typename PreviewFn, typename CommitFn>
    void addDistanceSliderSpinRow(
        QWidget* parentGrp,
        QVBoxLayout* parentLay,
        const QString& labelText,
        int labelWidth,
        QSlider*& slider,
        QDoubleSpinBox*& spin,
        SpinUnitKind kind,
        double minMm,
        double maxMm,
        double stepMm,
        double scale,
        double initMm,
        int spinWidth,
        const bool* isUpdatingFlag,
        PreviewFn&& onPreviewChange,
        CommitFn&& onCommitChange,
        QLabel** outLabel = nullptr,
        double sliderMinMm = std::numeric_limits<double>::quiet_NaN(),
        double sliderMaxMm = std::numeric_limits<double>::quiet_NaN()
    );

    std::vector<DistanceSpinEntry> m_distanceSpins;
    core::Unit m_displayUnit{core::Unit::Millimeters};
    int        m_displayDecimals{3};
    size_t     m_lastSelNodeCount{0};
    double     m_lastSelTotalLengthMm{0.0};
    bool       m_lastSelClosed{false};

    QStackedWidget* m_stackedWidget{nullptr};
    int             m_emptyPanelIndex{-1};

    // Transform Controls
    QRadioButton*   m_radAnchors[9]{nullptr};
    QDoubleSpinBox* m_spinTransPosX{nullptr};
    QDoubleSpinBox* m_spinTransPosY{nullptr};
    QDoubleSpinBox* m_spinTransWidth{nullptr};
    QDoubleSpinBox* m_spinTransHeight{nullptr};
    QDoubleSpinBox* m_spinTransScaleX{nullptr};
    QDoubleSpinBox* m_spinTransScaleY{nullptr};
    QCheckBox*      m_chkTransMaintainAspect{nullptr};
    QDoubleSpinBox* m_spinTransAngle{nullptr};
    QDoubleSpinBox* m_spinTransPivotX{nullptr};
    QDoubleSpinBox* m_spinTransPivotY{nullptr};

    core::BoundingBox2D m_currentSelBbox;
    bool                m_isUpdatingTransformUI{false};

    // Selection info labels
    QLabel* m_lblSelWidth{nullptr};
    QLabel* m_lblSelHeight{nullptr};
    QLabel* m_lblSelCenter{nullptr};
    QLabel* m_lblSelNodes{nullptr};
    QLabel* m_lblSelLength{nullptr};
    QLabel* m_lblSelClosed{nullptr};

    // Node edit controls
    QLabel*         m_lblNodeIndex{nullptr};
    QDoubleSpinBox* m_spinNodeX{nullptr};
    QDoubleSpinBox* m_spinNodeY{nullptr};
    QComboBox*      m_comboNodeType{nullptr};
    QCheckBox*      m_chkNodeEditDirectionArrows{nullptr};

    // Single Line inputs
    QDoubleSpinBox* m_spinLineStartX{nullptr};
    QDoubleSpinBox* m_spinLineStartY{nullptr};
    QDoubleSpinBox* m_spinLineLength{nullptr};
    QDoubleSpinBox* m_spinLineAngle{nullptr};
    QDoubleSpinBox* m_spinLineEndX{nullptr};
    QDoubleSpinBox* m_spinLineEndY{nullptr};

    // Rectangle inputs
    QDoubleSpinBox* m_spinRectW{nullptr};
    QDoubleSpinBox* m_spinRectH{nullptr};
    QDoubleSpinBox* m_spinRectRadius{nullptr};
    QDoubleSpinBox* m_spinRectX{nullptr};
    QDoubleSpinBox* m_spinRectY{nullptr};

    // Circle inputs
    QDoubleSpinBox* m_spinCircleR{nullptr};
    QDoubleSpinBox* m_spinCircleD{nullptr};
    QDoubleSpinBox* m_spinCircleX{nullptr};
    QDoubleSpinBox* m_spinCircleY{nullptr};

    // Ellipse inputs
    QDoubleSpinBox* m_spinEllipseRx{nullptr};
    QDoubleSpinBox* m_spinEllipseRy{nullptr};
    QDoubleSpinBox* m_spinEllipseX{nullptr};
    QDoubleSpinBox* m_spinEllipseY{nullptr};
    QDoubleSpinBox* m_spinEllipseAngle{nullptr};

    // Arc inputs
    QRadioButton*   m_radArc3Points{nullptr};
    QRadioButton*   m_radArcCenterRadius{nullptr};
    QDoubleSpinBox* m_spinArcRadius{nullptr};
    QDoubleSpinBox* m_spinArcStartAngle{nullptr};
    QDoubleSpinBox* m_spinArcEndAngle{nullptr};
    QDoubleSpinBox* m_spinArcCx{nullptr};
    QDoubleSpinBox* m_spinArcCy{nullptr};

    // Polygon inputs
    QSpinBox*       m_spinPolygonSides{nullptr};
    QDoubleSpinBox* m_spinPolygonRadius{nullptr};
    QDoubleSpinBox* m_spinPolygonCx{nullptr};
    QDoubleSpinBox* m_spinPolygonCy{nullptr};
    QDoubleSpinBox* m_spinPolygonAngle{nullptr};

    // Star inputs
    QSpinBox*       m_spinStarPoints{nullptr};
    QDoubleSpinBox* m_spinStarOuterR{nullptr};
    QDoubleSpinBox* m_spinStarInnerR{nullptr};
    QDoubleSpinBox* m_spinStarCx{nullptr};
    QDoubleSpinBox* m_spinStarCy{nullptr};
    QDoubleSpinBox* m_spinStarAngle{nullptr};

    // Polyline inputs
    QDoubleSpinBox* m_spinPolylineX{nullptr};
    QDoubleSpinBox* m_spinPolylineY{nullptr};
    QDoubleSpinBox* m_spinPolylineDx{nullptr};
    QDoubleSpinBox* m_spinPolylineDy{nullptr};
    QDoubleSpinBox* m_spinPolylineLength{nullptr};
    QDoubleSpinBox* m_spinPolylineAngle{nullptr};

    // Text inputs
    QLineEdit*      m_editTextInput{nullptr};
    QComboBox*      m_comboFontType{nullptr};
    QFontComboBox*  m_comboFontFamily{nullptr};
    QDoubleSpinBox* m_spinTextHeight{nullptr};
    QDoubleSpinBox* m_spinTextTracking{nullptr};
    QCheckBox*      m_checkTextBold{nullptr};
    QCheckBox*      m_checkTextItalic{nullptr};
    QDoubleSpinBox* m_spinTextX{nullptr};
    QDoubleSpinBox* m_spinTextY{nullptr};
    QPushButton*    m_btnCreateText{nullptr};
    QPushButton*    m_btnNewText{nullptr};
    int             m_editingTextGroupId{0};

    // Offset inputs
    QDoubleSpinBox* m_spinOffsetDist{nullptr};
    QRadioButton*   m_radioOffsetOut{nullptr};
    QRadioButton*   m_radioOffsetIn{nullptr};
    QRadioButton*   m_radioOffsetBoth{nullptr};
    QRadioButton*   m_radioCornerRound{nullptr};
    QRadioButton*   m_radioCornerSharp{nullptr};
    QRadioButton*   m_radioCornerBevel{nullptr};
    QDoubleSpinBox* m_spinOffsetSharpPercent{nullptr};
    QDoubleSpinBox* m_spinOffsetCurveTolerance{nullptr};
    QCheckBox*      m_checkOffsetDeleteOrig{nullptr};
    QCheckBox*      m_checkOffsetSelectNew{nullptr};

    // Fillet inputs
    QDoubleSpinBox* m_spinFilletRadius{nullptr};
    QRadioButton*   m_radioFilletRound{nullptr};
    QRadioButton*   m_radioFilletDogBone{nullptr};
    QRadioButton*   m_radioFilletTBone{nullptr};
    QRadioButton*   m_radioFilletExternal{nullptr};
    QRadioButton*   m_radioFilletExtend{nullptr};

    // Vector Doctor controls
    QLabel*         m_lblDoctorStatus{nullptr};
    QRadioButton*   m_radioDoctorAll{nullptr};
    QRadioButton*   m_radioDoctorLayer{nullptr};
    QRadioButton*   m_radioDoctorSelected{nullptr};
    QDoubleSpinBox* m_spinDoctorTolerance{nullptr};

    // Measure labels
    QLabel*         m_lblMeasureDist{nullptr};
    QLabel*         m_lblMeasureAngle{nullptr};
    QLabel*         m_lblMeasureDx{nullptr};
    QLabel*         m_lblMeasureDy{nullptr};

    // Spline Vectors panel controls
    QDoubleSpinBox* m_spinSplineTolerance{nullptr};
    QRadioButton*   m_radioSplineIgnoreStraight{nullptr};
    QRadioButton*   m_radioSplinePreserveStraight{nullptr};
    QDoubleSpinBox* m_spinSplineKeepLength{nullptr};
    QLabel*         m_lblSplineLines{nullptr};
    QLabel*         m_lblSplineBeziers{nullptr};
    QLabel*         m_lblSplineArcs{nullptr};
    QLabel*         m_lblSplineTotalSpans{nullptr};
    QLabel*         m_lblSplinePoints{nullptr};

    // Mirror Vectors controls
    QCheckBox*      m_chkMirrorCopy{nullptr};
    QCheckBox*      m_chkMirrorJoin{nullptr};
    QLabel*         m_lblVertHeader{nullptr};
    QLabel*         m_lblHorizHeader{nullptr};

    // Clip to Boundary controls
    QRadioButton*   m_rbClipInside{nullptr};
    QRadioButton*   m_rbClipOutside{nullptr};
    QCheckBox*      m_chkClipDeleteBoundary{nullptr};

    // Fit Arcs controls
    QDoubleSpinBox* m_spinFitArcsTolerance{nullptr};
    QCheckBox*      m_chkFitArcsPreserveCorners{nullptr};
    QDoubleSpinBox* m_spinFitArcsCornerAngle{nullptr};
    QLabel*         m_lblFitArcsLines{nullptr};
    QLabel*         m_lblFitArcsBeziers{nullptr};
    QLabel*         m_lblFitArcsArcs{nullptr};
    QLabel*         m_lblFitArcsTotalSpans{nullptr};
    QLabel*         m_lblFitArcsPoints{nullptr};
    QLabel*         m_lblFitArcsSummary{nullptr};

    // Nesting controls
    QRadioButton*   m_radNestSheetModel{nullptr};
    QRadioButton*   m_radNestSelectedVector{nullptr};
    QPushButton*    m_btnPickContainer{nullptr};
    QLabel*         m_lblContainerDetails{nullptr};
    QPushButton*    m_btnClearContainer{nullptr};
    std::optional<core::Polyline> m_pickedContainerVector{std::nullopt};
    QWidget*        m_widgetNestDimensions{nullptr};
    QDoubleSpinBox* m_spinNestSheetW{nullptr};
    QDoubleSpinBox* m_spinNestSheetH{nullptr};
    QPushButton*    m_btnNestUseModelDims{nullptr};
    QDoubleSpinBox* m_spinNestClearance{nullptr};
    QDoubleSpinBox* m_spinNestMargin{nullptr};
    QCheckBox*      m_checkAllowRotation{nullptr};
    QDoubleSpinBox* m_spinNestRotationStep{nullptr};
    QLabel*         m_lblNestRotationWarning{nullptr};
    QCheckBox*      m_chkAllowMirroring{nullptr};
    QCheckBox*      m_chkNestInHoles{nullptr};
    QCheckBox*      m_chkNestGuillotine{nullptr};
    QWidget*        m_widgetNestGuillotineDir{nullptr};
    QComboBox*      m_comboNestGuillotineDir{nullptr};
    QLabel*         m_lblNestSheetsUsed{nullptr};
    QLabel*         m_lblNestPlacedCount{nullptr};
    QLabel*         m_lblNestUnplacedCount{nullptr};
    QLabel*         m_lblNestUtilization{nullptr};

    // Block & Rotate Copy controls
    QSpinBox*       m_spinBlockRows{nullptr};
    QSpinBox*       m_spinBlockCols{nullptr};
    QToolButton*    m_btnBlockDirX{nullptr};
    QToolButton*    m_btnBlockDirY{nullptr};
    bool            m_blockDirRight{true};
    bool            m_blockDirUp{true};
    QRadioButton*   m_radBlockGap{nullptr};
    QRadioButton*   m_radBlockOffset{nullptr};
    QDoubleSpinBox* m_spinBlockSpacingX{nullptr};
    QDoubleSpinBox* m_spinBlockSpacingY{nullptr};
    QDoubleSpinBox* m_spinBlockRowShift{nullptr};
    QDoubleSpinBox* m_spinBlockColShift{nullptr};

    QDoubleSpinBox* m_spinRotateCenterX{nullptr};
    QDoubleSpinBox* m_spinRotateCenterY{nullptr};
    QSpinBox*       m_spinRotateCount{nullptr};
    QDoubleSpinBox* m_spinRotateTotalAngle{nullptr};
    QCheckBox*      m_chkRotateObjects{nullptr};

    // Paste Along Curve controls
    QRadioButton*   m_radPasteCount{nullptr};
    QRadioButton*   m_radPasteDistance{nullptr};
    QSpinBox*       m_spinPasteCount{nullptr};
    QDoubleSpinBox* m_spinPasteDistance{nullptr};
    QCheckBox*      m_chkPasteAlignToCurve{nullptr};

    // Envelope Distortion controls
    QComboBox*      m_comboEnvelopePreset{nullptr};
    QDoubleSpinBox* m_spinEnvelopeIntensity{nullptr};

    // Transform Relief controls (ImpRelevo01.png / ImpRelevo02.png)
    QDoubleSpinBox* m_spinReliefW{nullptr};
    QDoubleSpinBox* m_spinReliefH{nullptr};
    QDoubleSpinBox* m_spinReliefZRange{nullptr};
    QCheckBox*      m_chkReliefMaintainAspect{nullptr};
    QRadioButton*   m_radReliefScaleMm{nullptr};
    QRadioButton*   m_radReliefScalePercent{nullptr};
    QRadioButton*   m_radReliefAnchors[9]{nullptr};
    QDoubleSpinBox* m_spinReliefOriginX{nullptr};
    QDoubleSpinBox* m_spinReliefOriginY{nullptr};
    QDoubleSpinBox* m_spinReliefMoveDx{nullptr};
    QDoubleSpinBox* m_spinReliefMoveDy{nullptr};
    QDoubleSpinBox* m_spinReliefRotateAngle{nullptr};
    QComboBox*      m_comboReliefCombineMode{nullptr};
    QPushButton*    m_btnReliefPaste{nullptr};
    QPushButton*    m_btnReliefPasteNewLayer{nullptr};

    // Bridge / Holding Tabs controls
    QComboBox*      m_comboBridgeDist{nullptr};
    QSpinBox*       m_spinBridgeCount{nullptr};
    QDoubleSpinBox* m_spinBridgeSpacing{nullptr};
    QWidget*        m_bridgeCountContainer{nullptr};
    QWidget*        m_bridgeSpacingContainer{nullptr};
    QDoubleSpinBox* m_spinBridgeLength{nullptr};
    QDoubleSpinBox* m_spinBridgeThickness{nullptr};
    QRadioButton*   m_radBridge3D{nullptr};
    QRadioButton*   m_radBridge2D{nullptr};
    QCheckBox*      m_chkBridgeStartPoint{nullptr};

    // Vectorize Bitmap controls (Stage 2)
    QWidget*        m_vecPanelRoot{nullptr};
    QComboBox*      m_comboVecSource{nullptr};
    QLabel*         m_lblVecSourceInfo{nullptr};
    QPushButton*    m_btnVecBlackWhite{nullptr};
    QPushButton*    m_btnVecReduceColors{nullptr};
    QCheckBox*      m_chkVecAutoOtsu{nullptr};
    QSlider*        m_sliderVecThreshold{nullptr};
    QSpinBox*       m_spinVecThreshold{nullptr};
    QGroupBox*      m_grpVecPalette{nullptr};
    QSlider*        m_sliderVecColors{nullptr};
    QSpinBox*       m_spinVecColors{nullptr};
    QWidget*        m_vecSwatchesHost{nullptr};
    QGridLayout*    m_vecSwatchesGrid{nullptr};
    std::vector<QToolButton*>         m_vecSwatchButtons;
    std::vector<geometry::RgbColor>   m_vecPalette;
    std::vector<bool>                 m_vecSelectedMask;
    QSlider*        m_sliderVecSpeckle{nullptr};
    QSpinBox*       m_spinVecSpeckle{nullptr};
    QSlider*        m_sliderVecSmooth{nullptr};
    QDoubleSpinBox* m_spinVecSmooth{nullptr};
    QSlider*        m_sliderVecCorners{nullptr};
    QDoubleSpinBox* m_spinVecCorners{nullptr};
    QPushButton*    m_btnVecPreview{nullptr};
    QPushButton*    m_btnVecCreate{nullptr};
    bool            m_vecHasValidSource{false};
    bool            m_isUpdatingVecUi{false};

    // Relief from Image controls (Stage 3B)
    QWidget*        m_relImgPanelRoot{nullptr};
    QComboBox*      m_comboRelImgSource{nullptr};
    QLabel*         m_lblRelImgSourceInfo{nullptr};
    QComboBox*      m_comboRelImgChannel{nullptr};
    QDoubleSpinBox* m_spinRelImgMaxZ{nullptr};
    QDoubleSpinBox* m_spinRelImgBaseZ{nullptr};
    QSlider*        m_sliderRelImgGamma{nullptr};
    QDoubleSpinBox* m_spinRelImgGamma{nullptr};
    QSlider*        m_sliderRelImgPreSmooth{nullptr};
    QDoubleSpinBox* m_spinRelImgPreSmooth{nullptr};
    QSlider*        m_sliderRelImgBasRelief{nullptr};
    QSpinBox*       m_spinRelImgBasRelief{nullptr};
    QCheckBox*      m_chkRelImgInvert{nullptr};
    QCheckBox*      m_chkRelImgZeroBg{nullptr};
    QSlider*        m_sliderRelImgBgThresh{nullptr};
    QSpinBox*       m_spinRelImgBgThresh{nullptr};
    QPushButton*    m_btnRelImgBlend[6]{nullptr};
    int             m_relImgBlendModeIndex{0};
    QPushButton*    m_btnRelImgPreview{nullptr};
    QPushButton*    m_btnRelImgCancel{nullptr};
    QPushButton*    m_btnRelImgApply{nullptr};
    QTimer*         m_relImgPreviewTimer{nullptr};
    bool            m_relImgHasValidSource{false};
    bool            m_isUpdatingRelImgUi{false};

    // Smooth Relief controls (Stage 3B)
    QWidget*        m_smoothPanelRoot{nullptr};
    QPushButton*    m_btnSmoothUniform{nullptr};
    QPushButton*    m_btnSmoothPreserve{nullptr};
    QSlider*        m_sliderSmoothRadius{nullptr};
    QDoubleSpinBox* m_spinSmoothRadius{nullptr};
    QSlider*        m_sliderSmoothPasses{nullptr};
    QSpinBox*       m_spinSmoothPasses{nullptr};
    QSlider*        m_sliderSmoothEdgeGuard{nullptr};
    QSpinBox*       m_spinSmoothEdgeGuard{nullptr};
    QPushButton*    m_btnSmoothScopeWhole{nullptr};
    QPushButton*    m_btnSmoothScopeVectors{nullptr};
    QLabel*         m_lblSmoothScopeInfo{nullptr};
    QSlider*        m_sliderSmoothFeather{nullptr};
    QDoubleSpinBox* m_spinSmoothFeather{nullptr};
    QPushButton*    m_btnSmoothPreview{nullptr};
    QPushButton*    m_btnSmoothCancel{nullptr};
    QPushButton*    m_btnSmoothApply{nullptr};
    QTimer*         m_smoothPreviewTimer{nullptr};
    size_t          m_smoothClosedVectorCount{0};
    bool            m_smoothHasRelief{false};
    bool            m_isUpdatingSmoothUi{false};

    // CNC Halftone controls (Stage 3.5B)
    QWidget*        m_halftonePanelRoot{nullptr};
    QComboBox*      m_comboHalftoneSource{nullptr};
    QLabel*         m_lblHalftoneSourceInfo{nullptr};
    QCheckBox*      m_chkHalftoneClipMask{nullptr};
    QDoubleSpinBox* m_spinHalftoneClipMargin{nullptr};
    QPushButton*    m_btnHalftonePattern[4]{nullptr};
    int             m_halftonePatternIndex{1}; // default: StaggeredDots
    QDoubleSpinBox* m_spinHalftoneAngle{nullptr};
    QDoubleSpinBox* m_spinHalftonePitch{nullptr};
    QDoubleSpinBox* m_spinHalftoneSampleStep{nullptr};
    QDoubleSpinBox* m_spinHalftoneWavePeriod{nullptr};
    QDoubleSpinBox* m_spinHalftoneMinSize{nullptr};
    QDoubleSpinBox* m_spinHalftoneMaxSize{nullptr};
    QDoubleSpinBox* m_spinHalftoneSkipBelow{nullptr};
    QSlider*        m_sliderHalftoneGamma{nullptr};
    QDoubleSpinBox* m_spinHalftoneGamma{nullptr};
    QCheckBox*      m_chkHalftoneInvert{nullptr};
    QCheckBox*      m_chkHalftoneAreaWeighted{nullptr};
    QCheckBox*      m_chkHalftonePreSmooth{nullptr};
    QPushButton*    m_btnHalftoneOutVectors{nullptr};
    QPushButton*    m_btnHalftoneOutToolpath{nullptr};
    QLineEdit*      m_editHalftoneName{nullptr};
    QComboBox*      m_comboHalftoneTool{nullptr};
    QDoubleSpinBox* m_spinHalftoneMaxDepth{nullptr};
    QDoubleSpinBox* m_spinHalftoneSafeZ{nullptr};
    QCheckBox*      m_chkHalftoneBidirectional{nullptr};
    QCheckBox*      m_chkHalftoneLiftOnWhite{nullptr};
    QCheckBox*      m_chkHalftoneModulateZ{nullptr};
    QCheckBox*      m_chkHalftoneStepdown{nullptr};
    QDoubleSpinBox* m_spinHalftoneStepdown{nullptr};
    QDoubleSpinBox* m_spinHalftoneFeedRate{nullptr};
    QDoubleSpinBox* m_spinHalftonePlungeRate{nullptr};
    QSpinBox*       m_spinHalftoneSpindleRpm{nullptr};
    QLabel*         m_lblHalftoneEstimate{nullptr};
    QPushButton*    m_btnHalftonePreview{nullptr};
    QPushButton*    m_btnHalftoneExecute{nullptr};
    std::vector<db::ToolDefinition> m_halftoneTools;
    geometry::HalftoneEstimate m_lastHalftoneEstimate;
    bool            m_halftoneHasValidSource{false};
    size_t          m_halftoneMaskCount{0};
    bool            m_isUpdatingHalftoneUi{false};

    // Shape Editor controls (Stage 4B)
    QWidget*        m_shapePanelRoot{nullptr};
    QLabel*         m_lblShapeTargetInfo{nullptr};
    QPushButton*    m_btnShapeProfile[4]{nullptr};
    int             m_shapeProfileIndex{0};
    QLabel*         m_lblShapeAngle{nullptr};
    QSlider*        m_sliderShapeAngle{nullptr};
    QDoubleSpinBox* m_spinShapeAngle{nullptr};
    QLabel*         m_lblShapeConeH{nullptr};
    QSlider*        m_sliderShapeConeH{nullptr};
    QDoubleSpinBox* m_spinShapeConeH{nullptr};
    QSlider*        m_sliderShapeStartH{nullptr};
    QDoubleSpinBox* m_spinShapeStartH{nullptr};
    QSlider*        m_sliderShapeDraft{nullptr};
    QDoubleSpinBox* m_spinShapeDraft{nullptr};
    QCheckBox*      m_chkShapeAutoRadius{nullptr};
    QDoubleSpinBox* m_spinShapeRadius{nullptr};
    QCheckBox*      m_chkShapeAutoApex{nullptr};
    QDoubleSpinBox* m_spinShapeApexX{nullptr};
    QDoubleSpinBox* m_spinShapeApexY{nullptr};
    QPushButton*    m_btnShapeLimit[3]{nullptr};
    int             m_shapeLimitIndex{0};
    QLabel*         m_lblShapeLimitH{nullptr};
    QSlider*        m_sliderShapeLimitH{nullptr};
    QDoubleSpinBox* m_spinShapeLimitH{nullptr};
    QPushButton*    m_btnShapeBlend[6]{nullptr};
    int             m_shapeBlendModeIndex{0};
    QPushButton*    m_btnShapePreview{nullptr};
    QPushButton*    m_btnShapeApply{nullptr};
    QPushButton*    m_btnShapeReset{nullptr};
    QPushButton*    m_btnShapeClose{nullptr};
    QTimer*         m_shapePreviewTimer{nullptr};
    size_t          m_shapeClosedVectorCount{0};
    bool            m_isUpdatingShapeUi{false};

    // Extrude Relief controls (Stage 5B)
    QWidget*        m_extrudePanelRoot{nullptr};
    std::vector<core::Polyline> m_extrudeDriveCurves;
    core::Polyline  m_extrudeStartProfile;
    std::optional<core::Polyline> m_extrudeEndProfile;
    std::optional<core::Polyline> m_extrudeZModulation;
    QLabel*         m_lblExtrudeDriveStatus{nullptr};
    QLabel*         m_lblExtrudeStartStatus{nullptr};
    QLabel*         m_lblExtrudeEndStatus{nullptr};
    QLabel*         m_lblExtrudeZModStatus{nullptr};
    QPushButton*    m_btnExtrudeRevDrive{nullptr};
    QPushButton*    m_btnExtrudeClearDrive{nullptr};
    QPushButton*    m_btnExtrudeFlipStart{nullptr};
    QPushButton*    m_btnExtrudeClearStart{nullptr};
    QPushButton*    m_btnExtrudeFlipEnd{nullptr};
    QPushButton*    m_btnExtrudeClearEnd{nullptr};
    QPushButton*    m_btnExtrudeClearZMod{nullptr};
    QPushButton*    m_btnExtrudeAlign[3]{nullptr};
    int             m_extrudeAlignIndex{0};
    QPushButton*    m_btnExtrudeCorner[2]{nullptr};
    int             m_extrudeCornerIndex{0};
    QCheckBox*      m_chkExtrudeMirrorHalf{nullptr};
    QSlider*        m_sliderExtrudeScale{nullptr};
    QDoubleSpinBox* m_spinExtrudeScale{nullptr};
    QSlider*        m_sliderExtrudeZOffset{nullptr};
    QDoubleSpinBox* m_spinExtrudeZOffset{nullptr};
    QPushButton*    m_btnExtrudeBlend[6]{nullptr};
    int             m_extrudeBlendModeIndex{0};
    QPushButton*    m_btnExtrudePreview{nullptr};
    QPushButton*    m_btnExtrudeApply{nullptr};
    QPushButton*    m_btnExtrudeReset{nullptr};
    QPushButton*    m_btnExtrudeClose{nullptr};
    QTimer*         m_extrudePreviewTimer{nullptr};
    bool            m_isUpdatingExtrudeUi{false};

    // Two-Rail Sweep controls (Stage 5C)
    QWidget*        m_twoRailPanelRoot{nullptr};
    core::Polyline  m_twoRail1;
    core::Polyline  m_twoRail2;
    std::vector<relief::SweepCrossSection> m_twoRailSections;
    QLabel*         m_lblTwoRail1Status{nullptr};
    QLabel*         m_lblTwoRail2Status{nullptr};
    QPushButton*    m_btnTwoRail1Rev{nullptr};
    QPushButton*    m_btnTwoRail2Rev{nullptr};
    QPushButton*    m_btnTwoRailSwap{nullptr};
    QCheckBox*      m_chkTwoRailAutoSeam{nullptr};
    QLabel*         m_lblTwoRailSeamShift{nullptr};
    QSlider*        m_sliderTwoRailSeamShift{nullptr};
    QDoubleSpinBox* m_spinTwoRailSeamShift{nullptr};
    QListWidget*    m_listTwoRailSections{nullptr};
    QLabel*         m_lblTwoRailSecHint{nullptr};
    QPushButton*    m_btnTwoRailSecRemove{nullptr};
    QPushButton*    m_btnTwoRailSecUp{nullptr};
    QPushButton*    m_btnTwoRailSecDown{nullptr};
    QPushButton*    m_btnTwoRailSecFlip{nullptr};
    QDoubleSpinBox* m_spinTwoRailSecPos{nullptr};
    QPushButton*    m_btnTwoRailScale[2]{nullptr};
    int             m_twoRailScaleMode{0};
    QCheckBox*      m_chkTwoRailSpanAlign{nullptr};
    QCheckBox*      m_chkTwoRailSmoothBlend{nullptr};
    QSlider*        m_sliderTwoRailHeightScale{nullptr};
    QDoubleSpinBox* m_spinTwoRailHeightScale{nullptr};
    QPushButton*    m_btnTwoRailBlend[6]{nullptr};
    int             m_twoRailBlendModeIndex{0};
    QPushButton*    m_btnTwoRailPreview{nullptr};
    QPushButton*    m_btnTwoRailApply{nullptr};
    QPushButton*    m_btnTwoRailReset{nullptr};
    QPushButton*    m_btnTwoRailClose{nullptr};
    QTimer*         m_twoRailPreviewTimer{nullptr};
    bool            m_isUpdatingTwoRailUi{false};

    // Spin / Turn controls (Stage 6A)
    QWidget*        m_spinTurnPanelRoot{nullptr};
    core::Polyline  m_spinProfileCurve;
    QPushButton*    m_btnSpinMode[2]{nullptr};
    int             m_spinModeIndex{0}; // 0=Spin, 1=Turn
    QLabel*         m_lblSpinProfileStatus{nullptr};
    QPushButton*    m_btnSpinFlipProfile{nullptr};
    QPushButton*    m_btnSpinReverseAxis{nullptr};
    QPushButton*    m_btnSpinClearProfile{nullptr};
    QCheckBox*      m_chkSpinMirrorHalf{nullptr};
    QLabel*         m_lblSpinStartAngle{nullptr};
    QSlider*        m_sliderSpinStartAngle{nullptr};
    QDoubleSpinBox* m_spinSpinStartAngle{nullptr};
    QLabel*         m_lblSpinSweepAngle{nullptr};
    QSlider*        m_sliderSpinSweepAngle{nullptr};
    QDoubleSpinBox* m_spinSpinSweepAngle{nullptr};
    QSlider*        m_sliderSpinZScale{nullptr};
    QDoubleSpinBox* m_spinSpinZScale{nullptr};
    QSlider*        m_sliderSpinZOffset{nullptr};
    QDoubleSpinBox* m_spinSpinZOffset{nullptr};
    QPushButton*    m_btnSpinBlend[6]{nullptr};
    int             m_spinBlendModeIndex{0};
    QPushButton*    m_btnSpinPreview{nullptr};
    QPushButton*    m_btnSpinApply{nullptr};
    QPushButton*    m_btnSpinReset{nullptr};
    QPushButton*    m_btnSpinClose{nullptr};
    QTimer*         m_spinPreviewTimer{nullptr};
    bool            m_isUpdatingSpinUi{false};

    // Weave Relief controls (Stage 6A)
    QWidget*        m_weavePanelRoot{nullptr};
    std::vector<core::Polyline> m_weaveRibbons;
    QLabel*         m_lblWeavePathStatus{nullptr};
    QPushButton*    m_btnWeaveInvertCrossings{nullptr};
    QPushButton*    m_btnWeaveClearRibbons{nullptr};
    QPushButton*    m_btnWeaveShape[3]{nullptr};
    int             m_weaveShapeIndex{0}; // 0=Domed, 1=Bevelled, 2=Flat
    QPushButton*    m_btnWeaveCorner[2]{nullptr};
    int             m_weaveCornerIndex{0}; // 0=Round, 1=Square
    QSlider*        m_sliderWeaveWidth{nullptr};
    QDoubleSpinBox* m_spinWeaveWidth{nullptr};
    QSlider*        m_sliderWeaveHeight{nullptr};
    QDoubleSpinBox* m_spinWeaveHeight{nullptr};
    QSlider*        m_sliderWeaveGap{nullptr};
    QDoubleSpinBox* m_spinWeaveGap{nullptr};
    QSlider*        m_sliderWeaveZOffset{nullptr};
    QDoubleSpinBox* m_spinWeaveZOffset{nullptr};
    QPushButton*    m_btnWeaveBlend[6]{nullptr};
    int             m_weaveBlendModeIndex{0};
    QPushButton*    m_btnWeavePreview{nullptr};
    QPushButton*    m_btnWeaveApply{nullptr};
    QPushButton*    m_btnWeaveReset{nullptr};
    QPushButton*    m_btnWeaveClose{nullptr};
    QTimer*         m_weavePreviewTimer{nullptr};
    bool            m_isUpdatingWeaveUi{false};

    // Texture Relief controls (Stage 6B)
    QWidget*        m_texturePanelRoot{nullptr};
    std::vector<core::Polyline> m_textureMaskVectors;
    QPushButton*    m_btnTexturePattern[4]{nullptr};
    int             m_texturePatternIndex{0};
    QLabel*         m_lblTextureMaskInfo{nullptr};
    QCheckBox*      m_chkTextureClipMask{nullptr};
    QCheckBox*      m_chkTextureConcave{nullptr};
    QSlider*        m_sliderTexturePitchX{nullptr};
    QDoubleSpinBox* m_spinTexturePitchX{nullptr};
    QSlider*        m_sliderTexturePitchY{nullptr};
    QDoubleSpinBox* m_spinTexturePitchY{nullptr};
    QSlider*        m_sliderTextureAmplitude{nullptr};
    QDoubleSpinBox* m_spinTextureAmplitude{nullptr};
    QSlider*        m_sliderTextureAngle{nullptr};
    QDoubleSpinBox* m_spinTextureAngle{nullptr};
    QSlider*        m_sliderTextureZOffset{nullptr};
    QDoubleSpinBox* m_spinTextureZOffset{nullptr};
    QPushButton*    m_btnTextureBlend[6]{nullptr};
    int             m_textureBlendModeIndex{0};
    QPushButton*    m_btnTexturePreview{nullptr};
    QPushButton*    m_btnTextureApply{nullptr};
    QPushButton*    m_btnTextureReset{nullptr};
    QPushButton*    m_btnTextureClose{nullptr};
    QTimer*         m_texturePreviewTimer{nullptr};
    bool            m_isUpdatingTextureUi{false};

    // Offset Relief controls (Stage 6B)
    QWidget*        m_offsetReliefPanelRoot{nullptr};
    QLabel*         m_lblOffsetReliefInfo{nullptr};
    QSlider*        m_sliderOffsetReliefDist{nullptr};
    QDoubleSpinBox* m_spinOffsetReliefDist{nullptr};
    QCheckBox*      m_chkOffsetReliefVertical{nullptr};
    QCheckBox*      m_chkOffsetReliefClipMask{nullptr};
    QLabel*         m_lblOffsetReliefFeather{nullptr};
    QSlider*        m_sliderOffsetReliefFeather{nullptr};
    QDoubleSpinBox* m_spinOffsetReliefFeather{nullptr};
    QPushButton*    m_btnOffsetReliefPreview{nullptr};
    QPushButton*    m_btnOffsetReliefApply{nullptr};
    QPushButton*    m_btnOffsetReliefReset{nullptr};
    QPushButton*    m_btnOffsetReliefClose{nullptr};
    QTimer*         m_offsetReliefPreviewTimer{nullptr};
    size_t          m_offsetReliefClosedVectorCount{0};
    bool            m_offsetReliefHasRelief{false};
    bool            m_isUpdatingOffsetReliefUi{false};

    // Emboss Relief controls (Stage 6B)
    QWidget*        m_embossPanelRoot{nullptr};
    QLabel*         m_lblEmbossInfo{nullptr};
    QSlider*        m_sliderEmbossTargetH{nullptr};
    QDoubleSpinBox* m_spinEmbossTargetH{nullptr};
    QSlider*        m_sliderEmbossDetail{nullptr};
    QDoubleSpinBox* m_spinEmbossDetail{nullptr};
    QCheckBox*      m_chkEmbossClipMask{nullptr};
    QLabel*         m_lblEmbossFeather{nullptr};
    QSlider*        m_sliderEmbossFeather{nullptr};
    QDoubleSpinBox* m_spinEmbossFeather{nullptr};
    QPushButton*    m_btnEmbossPreview{nullptr};
    QPushButton*    m_btnEmbossApply{nullptr};
    QPushButton*    m_btnEmbossReset{nullptr};
    QPushButton*    m_btnEmbossClose{nullptr};
    QTimer*         m_embossPreviewTimer{nullptr};
    size_t          m_embossClosedVectorCount{0};
    bool            m_embossHasRelief{false};
    bool            m_isUpdatingEmbossUi{false};

    // Scale Relief controls (Subfase 9J.3)
    QWidget*        m_scaleReliefPanelRoot{nullptr};
    QLabel*         m_lblScaleReliefInfo{nullptr};
    QLabel*         m_lblScaleReliefRange{nullptr};
    QPushButton*    m_btnScaleMode[2]{nullptr};
    int             m_scaleModeIndex{0}; // 0=Factor, 1=TargetHeight
    QLabel*         m_lblScaleFactor{nullptr};
    QSlider*        m_sliderScaleFactor{nullptr};
    QDoubleSpinBox* m_spinScaleFactor{nullptr};
    QLabel*         m_lblScaleTargetH{nullptr};
    QSlider*        m_sliderScaleTargetH{nullptr};
    QDoubleSpinBox* m_spinScaleTargetH{nullptr};
    QCheckBox*      m_chkScaleClipMask{nullptr};
    QLabel*         m_lblScaleFeather{nullptr};
    QSlider*        m_sliderScaleFeather{nullptr};
    QDoubleSpinBox* m_spinScaleFeather{nullptr};
    QPushButton*    m_btnScalePreview{nullptr};
    QPushButton*    m_btnScaleApply{nullptr};
    QPushButton*    m_btnScaleReset{nullptr};
    QPushButton*    m_btnScaleClose{nullptr};
    QTimer*         m_scalePreviewTimer{nullptr};
    size_t          m_scaleClosedVectorCount{0};
    bool            m_scaleHasRelief{false};
    double          m_scaleBaseMinZMm{0.0};
    double          m_scaleBaseMaxZMm{0.0};
    double          m_scalePeakAbsMm{0.0};
    bool            m_isUpdatingScaleReliefUi{false};

    // Zero by Vector(s) controls (Stage 6B refinement)
    QWidget*        m_zeroReliefPanelRoot{nullptr};
    QPushButton*    m_btnZeroScope[2]{nullptr};
    int             m_zeroScopeIndex{0}; // 0=Inside, 1=Outside
    QLabel*         m_lblZeroReliefInfo{nullptr};
    QSlider*        m_sliderZeroFeather{nullptr};
    QDoubleSpinBox* m_spinZeroFeather{nullptr};
    QPushButton*    m_btnZeroPreview{nullptr};
    QPushButton*    m_btnZeroApply{nullptr};
    QPushButton*    m_btnZeroReset{nullptr};
    QPushButton*    m_btnZeroClose{nullptr};
    QTimer*         m_zeroPreviewTimer{nullptr};
    size_t          m_zeroClosedVectorCount{0};
    bool            m_zeroHasRelief{false};
    bool            m_isUpdatingZeroUi{false};

    // Interactive 3D Sculpting controls (Stage 7B)
    QWidget*        m_sculptPanelRoot{nullptr};
    QPushButton*    m_btnSculptBrush[5]{nullptr};
    int             m_sculptBrushIndex{1}; // Default: Deposit
    QComboBox*      m_comboSculptFalloff{nullptr};
    QSlider*        m_sliderSculptRadius{nullptr};
    QDoubleSpinBox* m_spinSculptRadius{nullptr};
    QSlider*        m_sliderSculptStrength{nullptr};
    QDoubleSpinBox* m_spinSculptStrength{nullptr};
    QSlider*        m_sliderSculptMaxRate{nullptr};
    QDoubleSpinBox* m_spinSculptMaxRate{nullptr};
    QLabel*         m_lblSculptFilterRadius{nullptr};
    QSlider*        m_sliderSculptFilterRadius{nullptr};
    QDoubleSpinBox* m_spinSculptFilterRadius{nullptr};
    QSlider*        m_sliderSculptSpacing{nullptr};
    QDoubleSpinBox* m_spinSculptSpacing{nullptr};
    QPushButton*    m_btnSculptHeightMode[3]{nullptr};
    int             m_sculptHeightModeIndex{0};
    QCheckBox*      m_chkSculptNegativeZ{nullptr};
    QCheckBox*      m_chkSculptClipMask{nullptr};
    QComboBox*      m_comboSculptMaterial{nullptr};
    QComboBox*      m_comboSculptDetail{nullptr};
    QLabel*         m_lblSculptInfo{nullptr};
    QPushButton*    m_btnSculptResetBaseline{nullptr};
    QPushButton*    m_btnSculptClose{nullptr};
    size_t          m_sculptClosedVectorCount{0};
    QString         m_sculptLayerName;
    bool            m_isUpdatingSculptUi{false};

    ActivePanel     m_currentPanel{ActivePanel::Empty};
    QScrollArea*    m_scrollArea{nullptr};
    bool            m_isLight{false};
};

} // namespace degmill::ui
