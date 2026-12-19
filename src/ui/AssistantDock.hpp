// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDockWidget>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QToolButton>
#include <QGroupBox>
#include <QLabel>
#include "core/Types.hpp"
#include "geometry/ClipperEngine.hpp"

namespace degmill::ui {

enum class MirrorMode;

enum class AssistantAction {
    // Model / File
    NewModel,
    OpenModel,
    SaveModel,
    ImportVectors,

    // Vector Creation
    SelectTool,
    NodeEditingTool,
    CreateSingleLine,
    CreatePolyline,
    CreateBezier,
    CreateArc,
    CreateRectangle,
    CreateCircle,
    CreateEllipse,
    CreatePolygon,
    CreateStar,
    CreateText,
    CreateBoundaryFromRelief,

    // Vector Editing
    OffsetVectors,
    FilletVectors,
    SplineVectors,
    FitArcsVectors,
    Nesting,
    TrimVectors,
    MirrorVectors,
    BlockCopy,
    RotateCopy,
    PasteAlongCurve,
    EnvelopeDistortion,
    VectorDoctor,
    MeasureTool,
    CreateBridges,

    // Vector Adjustments & Combinations (CAD/CAM standard)
    CloseWithSmooth,
    CloseWithLine,
    CloseMoveEndpoint,

    JoinWithSmooth,
    JoinWithLine,
    JoinMoveEndpoints,
    JoinCoincident,

    AlignLeft,
    AlignCenterH,
    AlignRight,
    AlignTop,
    AlignCenterV,
    AlignBottom,
    AlignCenter,
    AlignCenterToLast,
    AlignCenterModel,

    // Mirror
    MirrorTop,
    MirrorCenterV,
    MirrorBottom,
    MirrorLeft,
    MirrorCenterH,
    MirrorRight,
    MirrorModelH,
    MirrorModelV,

    WeldVectors,
    IntersectVectors,
    SubtractVectors,
    ExplodeVectors,
    SliceVectors,
    ClipBoundary,

    // Relief
    SmoothRelief,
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
    SculptingBrush,
    ImportMesh,

    // CAM
    Profile2D,
    Pocket2D,
    Drilling2D,
    VCarve3D,
    Roughing3D,
    Finishing3D,
    ToolDatabase,
    SimulateToolpaths,
    ExportGCode,
    ToolpathSummary
};

class ResponsiveToolGrid;

class AssistantDock : public QDockWidget {
    Q_OBJECT

public:
    explicit AssistantDock(QWidget* parent = nullptr);
    ~AssistantDock() override = default;

    void updateModelInfo(const core::StockMaterial& stock);
    void updateTheme(bool isLight);

signals:
    void actionTriggered(AssistantAction action);
    void booleanPreviewRequested(bool active, geometry::BooleanOp op);
    void joinPreviewRequested(bool active, int joinMode);
    void closePreviewRequested(bool active, int closeMode);
    void mirrorPreviewRequested(bool active, MirrorMode mode, bool copyOriginal);

private:
    void setupUi();

    QWidget* createFileSection();
    QWidget* createVectorCreationSection();
    QWidget* createVectorEditingSection();
    QWidget* createVectorAlignSection();
    QWidget* createVectorMirrorSection();
    QWidget* createVectorCombineSection();
    QWidget* createVectorCloseJoinSection();
    QWidget* createReliefSection();

    QWidget* m_container{nullptr};
};

} // namespace degmill::ui
