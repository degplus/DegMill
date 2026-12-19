// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QImage>
#include <QHash>
#include <vector>
#include <optional>
#include "core/Types.hpp"
#include "core/AppSettings.hpp"
#include "core/ProjectDocument.hpp"
#include "core/Polyline.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "cam/Toolpath.hpp"
#include "geometry/VectorDoctor.hpp"
#include "geometry/NestingEngine.hpp"
#include "geometry/TransformEngine.hpp"
#include "geometry/BridgeEngine.hpp"
#include "geometry/ClipperEngine.hpp"
#include "geometry/HalftoneEngine.hpp"

namespace degmill::ui {

enum class CanvasTool {
    Select,
    Transform,
    NodeEdit,
    DrawSingleLine,
    DrawLine,
    DrawBezier,
    DrawRectangle,
    DrawCircle,
    DrawEllipse,
    DrawArc,
    DrawPolygon,
    DrawStar,
    Fillet,
    Measure,
    Trim,
    Slice,
    EditBridges,
    TransformBitmap
};

[[nodiscard]] constexpr bool isCreationTool(CanvasTool tool) noexcept {
    return tool == CanvasTool::DrawSingleLine ||
           tool == CanvasTool::DrawLine ||
           tool == CanvasTool::DrawBezier ||
           tool == CanvasTool::DrawRectangle ||
           tool == CanvasTool::DrawCircle ||
           tool == CanvasTool::DrawEllipse ||
           tool == CanvasTool::DrawArc ||
           tool == CanvasTool::DrawPolygon ||
           tool == CanvasTool::DrawStar;
}

enum class ArcDrawMode {
    ThreePoints,
    CenterRadiusAngles
};

enum class TransformHandle {
    None,
    TopLeft,
    Top,
    TopRight,
    Right,
    BottomRight,
    Bottom,
    BottomLeft,
    Left,
    Rotate,
    Pivot,
    Body
};

enum class NodeDragTarget {
    None,
    Vertex,
    HandleIn,
    HandleOut,
    ArcMidpoint
};

enum class AlignMode {
    Left,
    CenterH,
    Right,
    Top,
    CenterV,
    Bottom,
    Center,
    CenterToAnchor,
    CenterInModel
};

enum class MirrorMode {
    Top,
    CenterV,
    Bottom,
    Left,
    CenterH,
    Right,
    ModelCenterH,
    ModelCenterV
};

enum class SnapType {
    None,
    Endpoint,
    Midpoint,
    Center,
    Guideline
};

struct SnapResult {
    bool snapped{false};
    core::Point2D point{0.0, 0.0};
    SnapType type{SnapType::None};
};

class Viewport2D : public QWidget {
    Q_OBJECT

public:
    enum class DraftShapeType {
        None,
        Line,
        Rectangle,
        Circle,
        Ellipse,
        Polygon,
        Star,
        Arc
    };

    struct DraftShape {
        DraftShapeType type{DraftShapeType::None};
        bool active{false};
        // Line parameters
        double lineStartX{0.0};
        double lineStartY{0.0};
        double lineLength{50.0};
        double lineAngle{0.0};
        double lineEndX{50.0};
        double lineEndY{0.0};
        // Rectangle parameters
        double rectWidth{100.0};
        double rectHeight{60.0};
        double rectCornerRadius{0.0};
        double rectCenterX{0.0};
        double rectCenterY{0.0};
        // Circle parameters
        double circleRadius{25.0};
        double circleCenterX{0.0};
        double circleCenterY{0.0};
        // Ellipse parameters
        double ellipseRx{40.0};
        double ellipseRy{20.0};
        double ellipseCenterX{0.0};
        double ellipseCenterY{0.0};
        double ellipseAngle{0.0};
        // Polygon parameters
        size_t polygonSides{5};
        double polygonRadius{30.0};
        double polygonCenterX{0.0};
        double polygonCenterY{0.0};
        double polygonAngle{0.0};
        // Star parameters
        size_t starPoints{5};
        double starRadiusOuter{30.0};
        double starRadiusInner{15.0};
        double starCenterX{0.0};
        double starCenterY{0.0};
        double starAngle{0.0};
        // Arc parameters
        double arcRadius{25.0};
        double arcStartAngle{0.0};
        double arcEndAngle{180.0};
        double arcCenterX{0.0};
        double arcCenterY{0.0};
    };

    explicit Viewport2D(QWidget* parent = nullptr);
    ~Viewport2D() override = default;

    // Interactive Vector Creation Draft (Line, Rectangle, Circle, Ellipse, Polygon, Star, Arc)
    void setDraftLine(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY);
    void setDraftRectangle(double width, double height, double cornerRadius, double cx, double cy);
    void setDraftCircle(double radius, double cx, double cy);
    void setDraftEllipse(double rx, double ry, double cx, double cy, double angleDeg);
    void setDraftPolygon(size_t sides, double radius, double cx, double cy, double angleDeg);
    void setDraftStar(size_t points, double rOuter, double rInner, double cx, double cy, double angleDeg);
    void setDraftArc(double radius, double startAngleDeg, double endAngleDeg, double cx, double cy);
    void commitDraftShape();
    void discardDraftShape();
    [[nodiscard]] bool hasActiveDraftShape() const noexcept { return m_draftShape.active; }
    [[nodiscard]] const DraftShape& draftShape() const noexcept { return m_draftShape; }

    void setStockMaterial(const core::StockMaterial& stock);
    [[nodiscard]] const core::StockMaterial& stockMaterial() const noexcept { return m_stock; }

    // 2D Active Relief Depth Map Preview (DegMill Gold 2.5D)
    void setReliefDepthMap(const relief::HeightfieldMatrix& hf);
    void clearReliefDepthMap();
    void setShowReliefDepthMap(bool show);
    [[nodiscard]] bool isReliefDepthMapVisible() const noexcept { return m_showReliefDepthMap; }
    void setReliefDepthOpacity(double opacity);
    [[nodiscard]] double reliefDepthOpacity() const noexcept { return m_reliefDepthOpacity; }
    [[nodiscard]] const QImage& reliefDepthImage() const noexcept { return m_reliefDepthImage; }

    void resizeModel(double newWidth, double newHeight, double newThickness, core::AnchorPosition anchor);
    bool fitModelToVectors(double marginMm, bool selectedOnly = false);
    void setModelOrigin(core::OriginPosition newOrigin);
    void setModelResolution(int newResolutionLevel);
    void addModelBorder(double left, double right, double top, double bottom);
    void rotateModel(double angleDeg, bool recordUndo = true);
    void mirrorModel(bool horizontal, bool vertical, bool recordUndo = true);
    void invertModelZ();

    void setMultiLayerSelectionEnabled(bool enabled) noexcept { m_multiLayerSelectionEnabled = enabled; }
    [[nodiscard]] bool isMultiLayerSelectionEnabled() const noexcept { return m_multiLayerSelectionEnabled; }

    void setCanvasTool(CanvasTool tool);
    [[nodiscard]] CanvasTool currentTool() const noexcept { return m_currentTool; }

    void setLayers(const std::vector<core::VectorLayer>& layers, bool clearUndo = false);
    void addPolyline(const core::Polyline& polyline);
    [[nodiscard]] const std::vector<core::VectorLayer>& layers() const noexcept { return m_layers; }
    [[nodiscard]] std::vector<core::VectorLayer>& layers() noexcept { return m_layers; }
    void setActiveLayerIndex(size_t index);
    [[nodiscard]] size_t activeLayerIndex() const noexcept { return m_activeLayerIndex; }

    // 2D Reference Bitmap Layers
    void setBitmapLayers(const std::vector<core::BitmapLayer>& layers, size_t activeIndex);
    [[nodiscard]] const std::vector<core::BitmapLayer>& bitmapLayers() const noexcept { return m_bitmapLayers; }
    [[nodiscard]] size_t activeBitmapLayerIndex() const noexcept { return m_activeBitmapLayerIndex; }
    void fitActiveBitmapToModel(bool preserveAspect = true);
    void centerActiveBitmapInModel();
    [[nodiscard]] TransformHandle bitmapTransformHandleAt(const QPointF& screenPos) const { return getBitmapTransformHandleAt(screenPos); }

    void setToolpaths(const std::vector<cam::Toolpath>& toolpaths);
    [[nodiscard]] const std::vector<cam::Toolpath>& toolpaths() const noexcept { return m_toolpaths; }
    void setSelectedToolpath(int id);
    [[nodiscard]] int selectedToolpathId() const noexcept { return m_selectedToolpathId; }

    void moveToLayer(size_t targetLayerIndex);
    void copyToLayer(size_t targetLayerIndex);
    void createLayerAndMoveSelected(const QString& name);
    void createLayerAndCopySelected(const QString& name);

    struct MultiLayerVectorRef {
        size_t layerIndex{0};
        size_t polylineIndex{0};
        constexpr bool operator==(const MultiLayerVectorRef& other) const noexcept {
            return layerIndex == other.layerIndex && polylineIndex == other.polylineIndex;
        }
    };

    struct NodeRef {
        size_t layerIndex{0};
        size_t polylineIndex{0};
        int    nodeIndex{-1};
        constexpr bool operator==(const NodeRef& other) const noexcept {
            return layerIndex == other.layerIndex &&
                   polylineIndex == other.polylineIndex &&
                   nodeIndex == other.nodeIndex;
        }
    };

    // Selected vector accessors
    [[nodiscard]] bool hasSelection() const noexcept {
        return !m_selectedPolylineIndices.empty() || !m_multiSelectedPolys.empty() || (m_selectedPolylineIndex >= 0);
    }
    [[nodiscard]] std::optional<core::Polyline> selectedPolyline() const;
    [[nodiscard]] int selectedPolylineIndex() const noexcept { return m_selectedPolylineIndex; }
    [[nodiscard]] const std::vector<int>& selectedPolylineIndices() const noexcept { return m_selectedPolylineIndices; }
    [[nodiscard]] const std::vector<MultiLayerVectorRef>& multiSelectedPolys() const noexcept { return m_multiSelectedPolys; }
    void setMultiSelectedPolys(const std::vector<MultiLayerVectorRef>& refs) { m_multiSelectedPolys = refs; }

    // Transformations on selected vector
    void mirrorSelectedHorizontal();
    void mirrorSelectedVertical();
    void mirrorSelected(MirrorMode mode, bool copyOriginal = true, bool joinMirrored = false);
    void mirrorSelectedAcrossLine(bool copyOriginal = true, bool joinMirrored = false);
    void rotateSelected90();
    void deleteSelected();
    void offsetSelected(double distanceMm, int directionMode = 0, int cornerType = 0, double maxSharpPercent = 100.0, double curveTolerance = 0.02, bool deleteOriginal = false, bool selectNew = true);
    void setInteractiveOffsetPreview(bool active, double distanceMm = 5.0, int directionMode = 0, int cornerType = 0, double maxSharpPercent = 100.0, double curveTolerance = 0.010);
    void clearInteractiveOffsetPreview();
    [[nodiscard]] bool isOffsetPreviewActive() const { return m_offsetPreviewActive; }
    [[nodiscard]] const std::vector<core::Polyline>& offsetPreviewPolylines() const { return m_offsetPreviewPolys; }
    void setInteractiveVectorizePreview(const std::vector<core::Polyline>& previewPolys, bool active);
    void clearInteractiveVectorizePreview();
    [[nodiscard]] bool isVectorizePreviewActive() const noexcept { return m_vectorizePreviewActive; }
    [[nodiscard]] const std::vector<core::Polyline>& vectorizePreviewPolylines() const noexcept { return m_vectorizePreviewPolys; }

    void setInteractiveHalftonePreview(const geometry::HalftonePreview& preview, bool active);
    void clearInteractiveHalftonePreview();
    [[nodiscard]] bool isHalftonePreviewActive() const noexcept { return m_halftonePreviewActive; }
    [[nodiscard]] std::vector<core::Polyline> calculateOffsetPolylines(const std::vector<MultiLayerVectorRef>& refs, double distanceMm, int directionMode, int cornerType, double maxSharpPercent, double curveTolerance) const;
    void splineSelected(double tolerance = 0.010, bool preserveStraight = true, double minLineLength = 5.0);
    void fitArcsSelected(double tolerance = 0.010, bool preserveSharpCorners = true, double cornerAngleDeg = 30.0);
    [[nodiscard]] std::vector<core::Polyline> getSelectedPolylines() const;

    // Vector Adjustment Tools (CAD/CAM standard - Close, Join, Align, Combine)
    // 1. Close Vectors
    void closeSelectedWithSmoothCurve();
    void closeSelectedWithLine();
    void closeSelectedByMovingEndPoint();

    // 2. Join Vectors
    void joinSelectedWithSmoothCurve();
    void joinSelectedWithLine();
    void joinSelectedByMovingEndPoints();
    void joinSelectedCoincidentNodes(double toleranceMm = 0.05);

    // 3. Align Vectors
    void alignSelected(AlignMode mode);

    // 4. Combine / Merge Vectors
    void weldSelected();
    void intersectSelected();
    void subtractSelected();
    void explodeSelected();
    void reverseSelectedVectors();

    // Subphase 3C: Visual Previews for Booleans, Join, and Close
    void setInteractiveBooleanPreview(bool active, geometry::BooleanOp op = geometry::BooleanOp::Union);
    void clearInteractiveBooleanPreview();
    [[nodiscard]] bool isBooleanPreviewActive() const { return m_booleanPreviewActive; }
    [[nodiscard]] const std::vector<core::Polyline>& booleanPreviewPolylines() const { return m_booleanPreviewPolys; }

    void setInteractiveJoinPreview(bool active, int joinMode = 0, double toleranceMm = 50.0);
    void clearInteractiveJoinPreview();
    [[nodiscard]] bool isJoinPreviewActive() const { return m_joinPreviewActive; }

    void setInteractiveClosePreview(bool active, int closeMode = 1);
    void clearInteractiveClosePreview();
    [[nodiscard]] bool isClosePreviewActive() const { return m_closePreviewActive; }

    // Theme support
    void setTheme(bool isLight);
    [[nodiscard]] bool isLightTheme() const noexcept { return m_isLight; }

    // Transform and Mirror Interactive Previews
    void setInteractiveTransformPreview(bool active, int anchorIdx, double posX, double posY, double w, double h, double angleDeg);
    void clearInteractiveTransformPreview();
    [[nodiscard]] bool isTransformPreviewActive() const noexcept { return m_transformPreviewActive; }
    [[nodiscard]] const core::BoundingBox2D& transformPreviewBoundingBox() const noexcept { return m_transformPreviewBbox; }
    [[nodiscard]] const std::vector<core::Polyline>& transformPreviewPolylines() const noexcept { return m_transformPreviewPolys; }

    void setInteractiveMirrorPreview(bool active, MirrorMode mode, bool copyOriginal = true);
    void clearInteractiveMirrorPreview();
    [[nodiscard]] bool isMirrorPreviewActive() const noexcept { return m_mirrorPreviewActive; }
    [[nodiscard]] std::vector<core::Polyline> calculateMirrorPolylines(MirrorMode mode, double& outAxisPos, bool& outIsAxisVertical) const;

    [[nodiscard]] std::vector<core::Polyline> calculateBooleanPolylines(geometry::BooleanOp op) const;
    void trimAt(const core::Point2D& clickWorldPos);
    void sliceAtLine(const core::Point2D& p1, const core::Point2D& p2);
    void clipSelectedToBoundary(bool keepInside, bool deleteBoundary);
    geometry::NestResult nestSelected(
        const geometry::NestSheet& sheet,
        const geometry::NestConfig& config,
        bool useSelectedVectorAsContainer = false,
        geometry::NestProgressCallback progressCallback = nullptr
    );

    // Dynamic interactive text preview
    void setInteractiveTextPreview(const std::vector<core::Polyline>& previewPolys, const core::Point2D& origin, bool active);
    void clearInteractiveTextPreview();
    [[nodiscard]] bool isTextPreviewActive() const noexcept { return m_showTextPreview; }
    void addPolylines(const std::vector<core::Polyline>& polylines);
    void replacePolylinesByGroupId(int groupId, const std::vector<core::Polyline>& newPolys);

    // 5. Duplication & Distortion (Phase 9)
    void blockCopySelected(const geometry::BlockCopyConfig& config);
    void rotateCopySelected(const geometry::RotateCopyConfig& config);
    void pasteAlongCurveSelected(const geometry::PasteAlongCurveConfig& config);
    void applyEnvelopeDistortionSelected(geometry::EnvelopePreset preset, double intensity);
    core::Point2D selectedCenter() const;

    // Clipboard (Copy / Cut / Paste)
    void copySelected();
    void cutSelected();
    void paste();
    void selectAll();
    void selectAllOnLayer(size_t layerIndex);
    void clearSelection();
    void setSelectedPolylineIndex(int idx);
    void setSelectedPolylineIndices(const std::vector<int>& indices);
    void handleEscape();
    [[nodiscard]] std::vector<MultiLayerVectorRef> selectedVectorRefs() const;
    void setSelectedVectorRefs(const std::vector<MultiLayerVectorRef>& refs);
    [[nodiscard]] bool isVectorSelected(size_t layerIdx, size_t polylineIdx) const;
    [[nodiscard]] core::Polyline* activeSelectedPolyline();
    [[nodiscard]] const core::Polyline* activeSelectedPolyline() const;

    // Undo / Redo
    void pushUndoState();
    void undo();
    void redo();
    [[nodiscard]] bool canUndo() const noexcept { return !m_undoHistory.empty(); }
    [[nodiscard]] bool canRedo() const noexcept { return !m_redoHistory.empty(); }

    // Node edit actions
    void smoothSelectedNode();
    void cuspSelectedNode();
    void lineSelectedNode();
    void symmetricSelectedNode();
    void insertNodeAtCursor();
    void setStartPointAtCursor();
    void setCurrentWorldPos(const core::Point2D& pt) noexcept { m_currentWorldPos = pt; }
    [[nodiscard]] core::Point2D currentWorldPos() const noexcept { return m_currentWorldPos; }
    void deleteSelectedNode();
    void deleteSelectedNodes();
    void clearNodeSelection();
    [[nodiscard]] const std::vector<int>& selectedNodeIndices() const noexcept { return m_selectedNodeIndices; }
    [[nodiscard]] const std::vector<NodeRef>& selectedNodeRefs() const noexcept { return m_selectedNodeRefs; }
    void setSelectedNodeIndices(const std::vector<int>& indices);
    [[nodiscard]] bool isNodeSelected(int nodeIdx) const;
    [[nodiscard]] bool isNodeRefSelected(size_t layerIdx, size_t polylineIdx, int nodeIdx) const;
    void nudgeSelected(double dx, double dy);
    void toggleCloseSelected();
    void cutVectorAtCursor();
    void removeSpanAtCursor();
    void handleDeleteAction();
    void convertSelectedSpanToLine();
    void convertSelectedSpanToArc();
    void convertSelectedSpanToBezier();

    // Polyline actions
    void addPolylinePoint(double x, double y);
    void undoLastPolylinePoint();
    void finishCurrentPolyline(bool close);

    // Guide Vector Picking for Cut Sequencing
    void setPickingSequenceGuide(bool active) noexcept { m_isPickingSequenceGuide = active; }
    [[nodiscard]] bool isPickingSequenceGuide() const noexcept { return m_isPickingSequenceGuide; }

    // Polygon & Star parameters
    void setPolygonSides(size_t sides) noexcept { m_polygonSides = (sides < 3) ? 3 : sides; }
    [[nodiscard]] size_t polygonSides() const noexcept { return m_polygonSides; }
    void setStarParameters(size_t points, double innerRadiusRatio) noexcept {
        m_starPoints = (points < 3) ? 3 : points;
        m_starInnerRadiusRatio = (innerRadiusRatio <= 0.0) ? 0.5 : innerRadiusRatio;
    }
    [[nodiscard]] size_t starPoints() const noexcept { return m_starPoints; }
    [[nodiscard]] double starInnerRadiusRatio() const noexcept { return m_starInnerRadiusRatio; }

    // Arc parameters
    void setArcDrawMode(ArcDrawMode mode) noexcept { m_arcDrawMode = mode; }
    [[nodiscard]] ArcDrawMode arcDrawMode() const noexcept { return m_arcDrawMode; }

    // Grouping
    void groupSelected();
    void ungroupSelected();

    // Snap toggle
    void setSnapEnabled(bool enabled);
    [[nodiscard]] bool isSnapEnabled() const noexcept { return m_snapEnabled; }

    // Guidelines
    void addHorizontalGuideline(double y);
    void addVerticalGuideline(double x);
    void clearGuidelines();
    void removeHorizontalGuideline(size_t index);
    void removeVerticalGuideline(size_t index);
    void setGuidelineLocked(Qt::Orientation orientation, size_t index, bool locked);
    [[nodiscard]] bool isGuidelineLocked(Qt::Orientation orientation, size_t index) const;
    void setGuidelines(const std::vector<double>& hGuides, const std::vector<double>& vGuides,
                       const std::vector<bool>& hLocked = {}, const std::vector<bool>& vLocked = {});
    [[nodiscard]] const std::vector<double>& horizontalGuidelines() const noexcept { return m_hGuidelines; }
    [[nodiscard]] const std::vector<double>& verticalGuidelines() const noexcept { return m_vGuidelines; }
    [[nodiscard]] const std::vector<bool>& horizontalGuidelinesLocked() const noexcept { return m_hGuidelinesLocked; }
    [[nodiscard]] const std::vector<bool>& verticalGuidelinesLocked() const noexcept { return m_vGuidelinesLocked; }
    [[nodiscard]] bool hasSelectedGuideline() const noexcept { return m_selectedGuidelineType != SelectedGuidelineType::None; }
    [[nodiscard]] bool isSelectedGuidelineHorizontal() const noexcept { return m_selectedGuidelineType == SelectedGuidelineType::Horizontal; }
    [[nodiscard]] bool isSelectedGuidelineVertical() const noexcept { return m_selectedGuidelineType == SelectedGuidelineType::Vertical; }
    [[nodiscard]] size_t selectedGuidelineIndex() const noexcept { return m_selectedGuidelineIdx; }
    void setGuidelineDragPreview(bool active, Qt::Orientation orientation = Qt::Horizontal, double worldCoord = 0.0);

    void zoomToFit();
    void zoomToAllVectors();
    void zoomIn();
    void zoomOut();
    void zoomToSelection();
    void zoom1To1();
    void resetView();

    // Origin / Cartesian Axes & View Overlays
    void setShowOriginAxes(bool show) { m_showOriginAxes = show; update(); }
    [[nodiscard]] bool isOriginAxesVisible() const noexcept { return m_showOriginAxes; }
    void setShowGrid(bool show) { m_showGrid = show; update(); }
    [[nodiscard]] bool isGridVisible() const noexcept { return m_showGrid; }
    void setShowGuidelines(bool show) { m_showGuidelines = show; update(); }
    [[nodiscard]] bool isGuidelinesVisible() const noexcept { return m_showGuidelines; }
    void setShowBridges(bool show) { m_showBridges = show; update(); }
    [[nodiscard]] bool isBridgesVisible() const noexcept { return m_showBridges; }
    void setShowToolpathDirectionArrows(bool show) { m_showToolpathDirectionArrows = show; update(); }
    [[nodiscard]] bool isToolpathDirectionArrowsVisible() const noexcept { return m_showToolpathDirectionArrows; }
    void setShowVectorDirection(bool show) { m_showVectorDirection = show; update(); }
    [[nodiscard]] bool isVectorDirectionVisible() const noexcept { return m_showVectorDirection; }
    void setShowNodeEditDirectionArrows(bool show) { m_showNodeEditDirectionArrows = show; update(); }
    [[nodiscard]] bool isNodeEditDirectionArrowsVisible() const noexcept { return m_showNodeEditDirectionArrows; }
    void setDirectionalToolsOverlay(bool active) { m_directionalToolsOverlay = active; update(); }
    [[nodiscard]] bool isDirectionalToolsOverlayActive() const noexcept { return m_directionalToolsOverlay; }
    void applyPreferences();

    // Numeric Transform for DegMill panel
    void applyNumericTransform(int anchorIndex, double posX, double posY, double width, double height, double angleDeg, bool applyPos, bool applySize, bool applyRot);
    void setPivotPoint(const core::Point2D& pt);

    // Fillet parameters & action
    void setFilletRadius(double radiusMm) noexcept { m_filletRadius = (radiusMm > 0.0) ? radiusMm : 1.0; }
    [[nodiscard]] double filletRadius() const noexcept { return m_filletRadius; }
    void setFilletType(core::FilletType type) noexcept { m_filletType = type; }
    [[nodiscard]] core::FilletType filletType() const noexcept { return m_filletType; }
    void applyFilletToAllSelected(double radiusMm, core::FilletType type);

    // Interactive Measure Tool
    void clearMeasurement();

    // Vector Doctor Visual Markers
    void setVectorDoctorReport(const geometry::DiagnosticReport& report);
    void clearVectorDoctorReport();
    [[nodiscard]] bool hasVectorDoctorReport() const noexcept { return m_showVectorDoctorMarkers; }

    // Bridge / Holding Tabs parameters & actions
    void setBridgeDefaults(double lengthMm, double thicknessMm, bool is3D) noexcept {
        m_bridgeDefaultLength = (lengthMm > 0.0) ? lengthMm : 10.0;
        m_bridgeDefaultThickness = (thicknessMm > 0.0) ? thicknessMm : 1.5;
        m_bridgeDefaultIs3D = is3D;
    }
    [[nodiscard]] double bridgeDefaultLength() const noexcept { return m_bridgeDefaultLength; }
    [[nodiscard]] double bridgeDefaultThickness() const noexcept { return m_bridgeDefaultThickness; }
    [[nodiscard]] bool bridgeDefaultIs3D() const noexcept { return m_bridgeDefaultIs3D; }
    void autoAddBridgesToSelected(const geometry::BridgeParams& params);
    void updateBridgesOnSelected(double lengthMm, double thicknessMm, bool is3D);
    void removeAllBridgesOnSelected();
    void insertBridgeAtCursor();
    void deleteHoveredBridge();

    [[nodiscard]] double zoomScale() const noexcept { return m_zoomScale; }
    [[nodiscard]] const QPointF& panOffset() const noexcept { return m_panOffset; }
    [[nodiscard]] QPointF worldToScreen(const core::Point2D& pt) const;
    [[nodiscard]] core::Point2D screenToWorld(const QPointF& pt) const;
    [[nodiscard]] TransformHandle transformHandleAt(const QPointF& screenPos) const { return getTransformHandleAt(screenPos); }
    [[nodiscard]] SnapResult findSnapPoint(const core::Point2D& mouseWorld, double tolerancePixels = -1.0) const;
    [[nodiscard]] SnapResult evaluateTranslationWithSnap(const core::Point2D& startWorldPos, const core::Point2D& rawWorldPos, const core::BoundingBox2D& initialBbox, bool orthoShift, double& outDx, double& outDy) const;
    [[nodiscard]] static bool polylineIntersectsSelectionBox(const core::Polyline& poly, double minX, double maxX, double minY, double maxY);
    [[nodiscard]] static QString contextMenuStyleSheet(bool isLight);

signals:
    void mouseCoordinatesChanged(double worldX, double worldY);
    void viewTransformChanged(double zoomScale, const QPointF& panOffset);
    void vectorsModified();
    void undoStatePushed();
    void selectionChanged(const core::BoundingBox2D& bbox, size_t nodeCount, double totalLength, bool isClosed);
    void nodeSelected(size_t nodeIndex, const core::Point2D& pt, core::NodeType type);
    void snapToggled(bool enabled);
    void toolChanged(CanvasTool tool);
    void pivotChanged(const core::Point2D& pt);
    void filletMessage(const QString& message, bool isError);
    void alignmentNoticeRequested(const QString& message);
    void measurementChanged(const core::Point2D& p1, const core::Point2D& p2);
    void activeLayerChanged(size_t layerIndex);
    void vectorDoctorRequested();
    void stockMaterialChanged(const core::StockMaterial& stock);
    void guidelinesChanged(const std::vector<double>& hGuides, const std::vector<double>& vGuides, const std::vector<bool>& hLocked = {}, const std::vector<bool>& vLocked = {});
    void bitmapLayersChanged(const std::vector<core::BitmapLayer>& layers, size_t activeIndex);
    void activeBitmapLayerSelected(size_t activeIndex);
    void bitmapLayerTransformed(const core::BitmapLayer& preDragSnapshot, const QString& undoDescription);
    void activeBitmapGeometryChanged(const core::BitmapLayer& layer);
    void sequenceGuideVectorPicked(const core::Polyline& poly);
    void textOriginPicked(double worldX, double worldY);
    void textEntitySelected(int groupId);
    void textEntityDoubleClicked(int groupId);
    void closedVectorDoubleClicked(int groupId);
    void groupsDissolved(const std::vector<int>& groupIds);
    void escapePressed();

    // Dynamic Interactive Vector Creation Draft Signals
    void lineDraftChanged(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY);
    void rectangleDraftChanged(double width, double height, double cornerRadius, double cx, double cy);
    void circleDraftChanged(double radius, double cx, double cy);
    void ellipseDraftChanged(double rx, double ry, double cx, double cy, double angleDeg);
    void polygonDraftChanged(size_t sides, double radius, double cx, double cy, double angleDeg);
    void starDraftChanged(size_t points, double rOuter, double rInner, double cx, double cy, double angleDeg);
    void arcDraftChanged(double radius, double startAngleDeg, double endAngleDeg, double cx, double cy);
    void liveTransformChanged(const core::BoundingBox2D& bbox, double w, double h, double sx, double sy, double angleDeg);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    [[nodiscard]] core::VectorLayer& currentLayer();
    [[nodiscard]] const core::VectorLayer& currentLayer() const;

    void drawGrid(QPainter& painter);
    void drawOriginAxes(QPainter& painter);
    void drawGuidelines(QPainter& painter);
    void drawStock(QPainter& painter);
    void drawBitmapLayers(QPainter& painter);
    void drawReliefDepthMap(QPainter& painter, const QRectF& stockRect);
    void drawBitmapTransformOverlay(QPainter& painter);
    void drawOriginMarker(QPainter& painter);
    void drawVectors(QPainter& painter);
    void drawToolpaths2D(QPainter& painter);
    void drawActiveDrawing(QPainter& painter);
    void drawOffsetPreview(QPainter& painter);
    void drawVectorizePreview(QPainter& painter);
    void drawHalftonePreview(QPainter& painter);
    void drawBooleanPreview(QPainter& painter);
    void drawJoinPreview(QPainter& painter);
    void drawClosePreview(QPainter& painter);
    void drawTransformPreview(QPainter& painter);
    void drawMirrorPreview(QPainter& painter);
    void drawSelection(QPainter& painter);
    void drawVectorDirectionOverlay(QPainter& painter);
    void drawNodeEditing(QPainter& painter);
    void drawSnapIndicator(QPainter& painter);
    void drawFilletHover(QPainter& painter);
    void drawMeasureOverlay(QPainter& painter);
    void drawVectorDoctorMarkers(QPainter& painter);
    void drawBridges(QPainter& painter);

    enum class BridgeDragMode {
        None,
        MoveCenter,
        ResizeStart,
        ResizeEnd
    };

    int findPolylineNear(const core::Point2D& pt, double tolerancePixels = -1.0, int* outLayerIdx = nullptr) const;
    int findNodeNear(const core::Polyline& poly, const core::Point2D& pt, double tolerancePixels = -1.0) const;
    int findSpanNear(const core::Polyline& poly, const core::Point2D& pt, double tolerancePixels = -1.0) const;
    [[nodiscard]] TransformHandle getTransformHandleAt(const QPointF& screenPos) const;
    [[nodiscard]] TransformHandle getBitmapTransformHandleAt(const QPointF& screenPos) const;
    [[nodiscard]] int findUnlockedBitmapAt(const QPointF& screenPos) const;
    [[nodiscard]] QImage buildContrastDisplayImage(const core::BitmapLayer& layer) const;
    void selectGeneratedIndicesOnActiveLayer(const std::vector<int>& newIndices, bool returnFromTransformToSelect);
    void syncLegacyNodeIndicesFromRefs();
    void captureNodeDragSnapshots();
    bool applyFilletAtCorner(int polyIdx, int nodeIdx, const core::Point2D& clickPos = core::Point2D(), int layerIdx = -1);
    bool extendOpenLinesToIntersection(int poly1Idx, int node1Idx, int poly2Idx, int node2Idx, int layer1Idx = -1, int layer2Idx = -1);
    bool hitTestBridge(const core::Point2D& mouseWorld, int& outLayer, int& outPoly, int& outBridge, BridgeDragMode& outMode, double tolPx = -1.0) const;

    core::StockMaterial m_stock;
    std::vector<core::VectorLayer> m_layers;
    size_t m_activeLayerIndex{0};
    std::vector<double> m_hGuidelines;
    std::vector<double> m_vGuidelines;
    std::vector<bool>   m_hGuidelinesLocked;
    std::vector<bool>   m_vGuidelinesLocked;

    enum class SelectedGuidelineType { None, Horizontal, Vertical };
    SelectedGuidelineType m_selectedGuidelineType{SelectedGuidelineType::None};
    size_t                m_selectedGuidelineIdx{0};

    [[nodiscard]] int hitHGuideline(const QPointF& screenPt, double tolPx = 6.0) const;
    [[nodiscard]] int hitVGuideline(const QPointF& screenPt, double tolPx = 6.0) const;

    enum class GuidelineDragState { None, DraggingH, DraggingV };
    GuidelineDragState m_guidelineDragState{GuidelineDragState::None};
    size_t             m_activeGuidelineIdx{0};

    bool               m_guidelinePreviewActive{false};
    Qt::Orientation    m_guidelinePreviewOrientation{Qt::Horizontal};
    double             m_guidelinePreviewCoord{0.0};

    CanvasTool m_currentTool{CanvasTool::Select};
    bool m_multiLayerSelectionEnabled{true};

    std::vector<MultiLayerVectorRef> m_multiSelectedPolys;

    struct MultiDragPolyRef {
        size_t layerIndex{0};
        size_t polylineIndex{0};
        core::Polyline initialPoly;
    };
    std::vector<MultiDragPolyRef> m_multiDragInitialPolys;

    // View transform
    double  m_zoomScale{3.0};
    QPointF m_panOffset{300.0, 400.0};
    bool    m_isPanning{false};
    QPoint  m_lastMousePos;

    // Active drawing state
    bool            m_isDrawing{false};
    core::Point2D   m_drawStartPoint{0.0, 0.0};
    core::Point2D   m_currentWorldPos{0.0, 0.0};
    core::Polyline  m_currentLinePoly;
    size_t          m_polygonSides{5};
    size_t          m_starPoints{5};
    double          m_starInnerRadiusRatio{0.5};
    ArcDrawMode     m_arcDrawMode{ArcDrawMode::ThreePoints};
    int             m_arcStep{0};
    core::Point2D   m_arcP0{0.0, 0.0};
    core::Point2D   m_arcP1{0.0, 0.0};
    core::Point2D   m_arcP2{0.0, 0.0};

    // Custom mouse cursors
    void updateToolCursor();
    QCursor         m_selectCursor;
    QCursor         m_nodeEditCursor;
    QCursor         m_trimCursor;
    QCursor         m_trimScissorsCursor;

    // Interactive Scissors Trimming Preview
    struct TrimCandidate {
        bool valid{false};
        size_t targetLayer{0};
        size_t targetIdx{0};
        core::Polyline deletedPiece;
        std::vector<core::Polyline> remainingPieces;
    };
    [[nodiscard]] TrimCandidate evaluateTrimAt(const core::Point2D& mouseWorldPos) const;
    bool            m_hasTrimPreview{false};
    core::Polyline  m_trimPreviewPiece;

    // Interactive Slice Tool state
    bool            m_isSlicing{false};
    core::Point2D   m_sliceStartPoint{0.0, 0.0};
    core::Point2D   m_sliceCurrentPoint{0.0, 0.0};

    // Snapping & View Visibility state
    bool            m_snapEnabled{true};
    int             m_snapTolerancePx{10};
    bool            m_snapEndpoints{true};
    bool            m_snapMidpoints{true};
    bool            m_snapCenters{true};
    bool            m_snapGuidelines{true};
    core::NudgeMode m_nudgeMode{core::NudgeMode::FixedMm};
    double          m_nudgeStepMm{1.0};
    double          m_nudgeFineStepMm{0.1};
    double          m_nudgeCoarseStepMm{10.0};
    core::GridSpacingMode m_gridSpacingMode{core::GridSpacingMode::Auto};
    core::Unit      m_displayUnit{core::Unit::Millimeters};
    size_t          m_maxUndoSteps{50};
    bool            m_showOriginAxes{true};
    bool            m_showGrid{true};
    bool            m_showGuidelines{true};
    bool            m_showBridges{true};
    bool            m_showToolpathDirectionArrows{true};
    bool            m_showVectorDirection{false};
    bool            m_showNodeEditDirectionArrows{true};
    bool            m_directionalToolsOverlay{false};
    SnapResult      m_currentSnap;

    // Selection & Node Editing state
    int                 m_selectedLayerIndex{0};
    int                 m_selectedPolylineIndex{-1};
    std::vector<int>    m_selectedPolylineIndices;
    int                 m_nextGroupId{1};
    struct MultiNodeDragSnapshot {
        size_t layerIndex{0};
        size_t polylineIndex{0};
        core::Polyline initialPoly;
    };

    int                 m_selectedNodeIndex{-1};
    std::vector<int>    m_selectedNodeIndices;
    std::vector<NodeRef> m_selectedNodeRefs;
    std::vector<MultiNodeDragSnapshot> m_nodeDragSnapshots;
    bool                m_isBoxSelectingNodes{false};
    bool                m_isDraggingNode{false};
    NodeDragTarget      m_nodeDragTarget{NodeDragTarget::None};
    bool                m_isDraggingBezierHandle{false};
    core::Point2D       m_bezierPressWorldPos{0.0, 0.0};
    bool                m_isDraggingVector{false};
    core::Point2D       m_dragStartPos{0.0, 0.0};
    core::Point2D       m_dragStartWorldPos{0.0, 0.0};
    core::BoundingBox2D m_dragInitialBbox;
    std::vector<core::Polyline> m_dragInitialPolys;

    // Interactive Transform (T) state
    TransformHandle             m_activeTransformHandle{TransformHandle::None};
    core::Point2D               m_pivotPoint{0.0, 0.0};
    bool                        m_hasCustomPivot{false};
    core::BoundingBox2D         m_transformInitialBbox;
    std::vector<core::Polyline> m_transformInitialPolys;
    std::vector<MultiLayerVectorRef> m_transformItems;
    core::Point2D               m_transformStartWorldPos{0.0, 0.0};
    double                      m_transformStartAngle{0.0};

    bool          m_isBoxSelecting{false};
    core::Point2D m_boxSelectStart{0.0, 0.0};

    // Fillet interactive state
    double           m_filletRadius{5.0};
    core::FilletType m_filletType{core::FilletType::Round};
    int              m_hoverFilletLayerIdx{-1};
    int              m_hoverFilletPolyIdx{-1};
    int              m_hoverFilletNodeIdx{-1};
    int              m_extendFirstLayerIdx{-1};
    int              m_extendFirstPolyIdx{-1};
    int              m_extendFirstNodeIdx{-1};

    // Bridge / Holding Tabs interactive state
    double           m_bridgeDefaultLength{10.0};
    double           m_bridgeDefaultThickness{1.5};
    bool             m_bridgeDefaultIs3D{true};
    int              m_hoverBridgeLayer{-1};
    int              m_hoverBridgePoly{-1};
    int              m_hoverBridgeIdx{-1};
    BridgeDragMode   m_hoverBridgeDragMode{BridgeDragMode::None};
    int              m_activeBridgeLayer{-1};
    int              m_activeBridgePoly{-1};
    int              m_activeBridgeIdx{-1};
    BridgeDragMode   m_activeBridgeDragMode{BridgeDragMode::None};
    core::Point2D    m_bridgeDragStartMouse{0.0, 0.0};
    double           m_bridgeDragInitialLength{10.0};

    // Interactive Measure Tool state
    bool          m_isMeasuring{false};
    core::Point2D m_measureStart{0.0, 0.0};
    core::Point2D m_measureCurrent{0.0, 0.0};
    bool          m_hasMeasurement{false};
    bool          m_isPickingSequenceGuide{false};

    // Vector Doctor Visual Markers
    geometry::DiagnosticReport m_vectorDoctorReport;
    bool                       m_showVectorDoctorMarkers{false};

    // Toolpaths 2D Visualization
    std::vector<cam::Toolpath>     m_toolpaths;
    int                            m_selectedToolpathId{-1};

    // Undo / Redo & Clipboard
    struct ViewportUndoState {
        std::vector<core::VectorLayer> layers;
        core::StockMaterial stock;
        std::vector<double> hGuidelines;
        std::vector<double> vGuidelines;
        std::vector<bool>   hGuidelinesLocked;
        std::vector<bool>   vGuidelinesLocked;
    };
    std::vector<ViewportUndoState> m_undoHistory;
    std::vector<ViewportUndoState> m_redoHistory;
    bool                           m_dragUndoPushed{false};
    std::vector<core::Polyline>    m_clipboardPolylines;

    // Dynamic Interactive Text Preview
    bool                        m_showTextPreview{false};
    std::vector<core::Polyline> m_textPreviewPolys;
    core::Point2D               m_textPreviewOrigin{0.0, 0.0};

    // Dynamic Interactive Vector Creation Draft (Rectangle, Circle, etc.)
    DraftShape                  m_draftShape;

    // Dynamic Interactive Offset Preview
    bool                        m_offsetPreviewActive{false};
    double                      m_offsetPreviewDistance{5.0};
    int                         m_offsetPreviewDir{0};
    int                         m_offsetPreviewCorner{0};
    double                      m_offsetPreviewSharp{100.0};
    double                      m_offsetPreviewTolerance{0.010};
    std::vector<core::Polyline> m_offsetPreviewPolys;

    // Dynamic Interactive Vectorize Bitmap Preview
    bool                        m_vectorizePreviewActive{false};
    std::vector<core::Polyline> m_vectorizePreviewPolys;

    // Dynamic Interactive Halftone Preview
    bool                        m_halftonePreviewActive{false};
    geometry::HalftonePreview   m_halftonePreview;

    // Dynamic Interactive Boolean Preview
    bool                        m_booleanPreviewActive{false};
    geometry::BooleanOp         m_booleanPreviewOp{geometry::BooleanOp::Union};
    std::vector<core::Polyline> m_booleanPreviewPolys;

    // Dynamic Interactive Join Preview
    bool                        m_joinPreviewActive{false};
    int                         m_joinPreviewMode{0};
    double                      m_joinPreviewTolerance{50.0};

    // Dynamic Interactive Close Preview
    bool                        m_closePreviewActive{false};
    int                         m_closePreviewMode{1};

    // Single Line Tool Step
    int                         m_singleLineStep{0};

    // Dynamic Interactive Transform Preview
    bool                        m_transformPreviewActive{false};
    int                         m_transformPreviewAnchorIdx{4};
    double                      m_transformPreviewPosX{0.0};
    double                      m_transformPreviewPosY{0.0};
    double                      m_transformPreviewW{0.0};
    double                      m_transformPreviewH{0.0};
    double                      m_transformPreviewAngle{0.0};
    std::vector<core::Polyline> m_transformPreviewPolys;
    core::BoundingBox2D         m_transformPreviewBbox;

    // Dynamic Interactive Mirror Preview
    bool                        m_mirrorPreviewActive{false};
    MirrorMode                  m_mirrorPreviewMode{MirrorMode::Left};
    bool                        m_mirrorPreviewCopyOriginal{true};
    double                      m_mirrorPreviewAxisPos{0.0};
    bool                        m_mirrorPreviewIsAxisVertical{false};
    std::vector<core::Polyline> m_mirrorPreviewPolys;
    bool                        m_isLight{false};

    // 2D Relief Depth Preview
    bool                        m_showReliefDepthMap{false};
    double                      m_reliefDepthOpacity{0.60};
    QImage                      m_reliefDepthImage;

    // 2D Reference Bitmap Layers & Realign State
    struct BitmapCacheEntry {
        qint64 imageCacheKey{0};
        int    contrastPct{100};
        QImage displayImage;
    };
    std::vector<core::BitmapLayer>    m_bitmapLayers;
    size_t                            m_activeBitmapLayerIndex{0};
    mutable QHash<int, BitmapCacheEntry> m_bitmapDisplayCache;
    TransformHandle                   m_activeBitmapHandle{TransformHandle::None};
    core::BitmapLayer                 m_bitmapTransformSnapshot;
    core::Point2D                     m_bitmapTransformStartWorld{0.0, 0.0};
    double                            m_bitmapTransformStartAngle{0.0};
};

} // namespace degmill::ui
