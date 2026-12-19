// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QMatrix4x4>
#include <QQuaternion>
#include <QVector3D>
#include <QVector4D>
#include <QPoint>
#include <QElapsedTimer>
#include <vector>
#include "core/Types.hpp"
#include "core/Polyline.hpp"
#include "cam/Toolpath.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "relief/MeshProjector.hpp"
#include "relief/SculptEngine.hpp"

namespace degmill::cam {
class SimulationBlock;
}

class QVariantAnimation;

namespace degmill::ui {

class ViewCubeWidget;

enum class MaterialPreset {
    LightWood = 0,   // Natural pinewood/MDF tone with soft diffuse finish
    GoldBrass = 1,   // Polished brass / gold with high specular shine
    SilverCad = 2,   // Technical Silver CAD (polished aluminum styling)
    ResinWax  = 3,   // Sculpting wax / clay neutral tone with distinct cavity definition
    HeightSpectrum = 4, // Spectral rainbow height analysis (Height contrast mode)
    Wireframe = HeightSpectrum // Compatibility alias
};

struct VertexPN {
    float x, y, z;
    float nx, ny, nz;
};

struct MeshGeometryBuffers {
    std::vector<VertexPN> vertices;
    std::vector<uint32_t> indices;
    std::vector<float> previewWeights;
    bool zeroPlaneIncluded{true};

    [[nodiscard]] bool valid() const noexcept {
        return !vertices.empty() && !indices.empty();
    }
};

struct SculptCoarseMaxGrid {
    static constexpr int kBlockSize = 16;
    int blocksX{0};
    int blocksY{0};
    int hfWidth{0};
    int hfHeight{0};
    std::vector<float> maxZ;

    [[nodiscard]] bool validFor(const relief::HeightfieldMatrix& hf) const noexcept {
        return !maxZ.empty() && hfWidth == hf.width() && hfHeight == hf.height();
    }
    void rebuild(const relief::HeightfieldMatrix& hf);
    void updateDirty(const relief::HeightfieldMatrix& hf, const relief::SculptDirtyRect& dirty);
    [[nodiscard]] float blockMax(int bx, int by) const noexcept;
};

struct SculptMeshTile {
    static constexpr int kTileQuads = 64;
    int tx{0};
    int ty{0};
    int i0{0};
    int i1{0};
    int j0{0};
    int j1{0};
    std::vector<uint32_t> indices;
    bool active{false};
};

class Viewport3D : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT

public:
    explicit Viewport3D(QWidget* parent = nullptr);
    ~Viewport3D() override;

    // Stock material configuration
    void setStockMaterial(const core::StockMaterial& stock);
    [[nodiscard]] const core::StockMaterial& stockMaterial() const noexcept { return m_stock; }
    [[nodiscard]] QString openGlSummary() const { return m_glInfoSummary; }

    // Heightfield relief surface
    void setHeightfield(const relief::HeightfieldMatrix& hf);
    void setHeightfieldPreview(const relief::HeightfieldMatrix& hf, const relief::HeightfieldMatrix& baselineHf);
    void commitPreviewHighlight();
    void setHeightfieldWithBuffers(const relief::HeightfieldMatrix& hf, MeshGeometryBuffers buffers);
    [[nodiscard]] static MeshGeometryBuffers buildMeshBuffers(
        const relief::HeightfieldMatrix& hf,
        const core::StockMaterial& stock,
        bool showZeroPlane,
        float baseZ,
        const relief::HeightfieldMatrix* baselineHf = nullptr
    );
    void clearHeightfield();
    void setSculptMeshMode(bool active);
    [[nodiscard]] bool isSculptMeshMode() const noexcept { return m_sculptMeshMode; }
    void setSculptVisualMaxDim(int maxDim);
    [[nodiscard]] int sculptVisualMaxDim() const noexcept { return m_sculptVisualMaxDim; }
    void updateHeightfieldRegion(const relief::HeightfieldMatrix& hf, const relief::SculptDirtyRect& dirty);
    static void buildSculptTiles(
        const relief::HeightfieldMatrix& hf,
        int step,
        int subW,
        int subH,
        std::vector<SculptMeshTile>& outTiles,
        int& outTilesX,
        int& outTilesY,
        std::vector<uint32_t>& outCombinedIndices
    );
    static bool updateSculptTilesRegion(
        const relief::HeightfieldMatrix& hf,
        int step,
        int subW,
        int iMin,
        int iMax,
        int jMin,
        int jMax,
        std::vector<SculptMeshTile>& tiles,
        int tilesX,
        int tilesY,
        std::vector<uint32_t>& outCombinedIndices
    );
    [[nodiscard]] static bool buildPartialVertexRows(
        const relief::HeightfieldMatrix& hf,
        const core::StockMaterial& stock,
        float baseZ,
        const relief::SculptDirtyRect& dirty,
        int step,
        int subW,
        int subH,
        int& outIMin,
        int& outJMin,
        int& outRowWidth,
        int& outRowCount,
        std::vector<VertexPN>& outVertices
    );
    [[nodiscard]] bool hasHeightfield() const noexcept { return m_hasHeightfield; }
    [[nodiscard]] bool hasMeshPreviewHighlight() const noexcept { return m_hasMeshPreviewWeights || m_hasPreviewBaseline; }
    [[nodiscard]] const relief::HeightfieldMatrix& heightfield() const noexcept { return m_heightfield; }
    [[nodiscard]] float reliefMinZ() const noexcept;
    [[nodiscard]] float reliefMaxZ() const noexcept;

    // Floating 3D mesh preview (Paste 3D Model in real-time)
    void setPreviewMesh(const relief::Mesh3D& mesh);
    void clearPreviewMesh();
    [[nodiscard]] bool hasPreviewMesh() const noexcept { return !m_previewMesh.empty(); }
    [[nodiscard]] const relief::Mesh3D& previewMesh() const noexcept { return m_previewMesh; }

    // Visibility toggles (Canonical 3D CAD/CAM ergonomics)
    void setShowStockBlock(bool show);
    [[nodiscard]] bool isStockBlockVisible() const noexcept { return m_showStockBlock; }

    void setShowZeroPlane(bool show);
    [[nodiscard]] bool isZeroPlaneVisible() const noexcept { return m_showZeroPlane; }

    void setShowOriginAxes(bool show);
    [[nodiscard]] bool isOriginAxesVisible() const noexcept { return m_showOriginAxes; }

    void setShowVectors(bool show);
    [[nodiscard]] bool isVectorsVisible() const noexcept { return m_showVectors; }

    // 3D CNC Toolpaths visualization & toggles
    void setShowToolpaths(bool show);
    [[nodiscard]] bool isToolpathsVisible() const noexcept { return m_showToolpaths; }

    void setShowRapidMoves(bool show);
    [[nodiscard]] bool isRapidMovesVisible() const noexcept { return m_showRapidMoves; }

    void setShowFeedMoves(bool show);
    [[nodiscard]] bool isFeedMovesVisible() const noexcept { return m_showFeedMoves; }

    void setToolpaths(const std::vector<cam::Toolpath>& toolpaths);
    [[nodiscard]] const std::vector<cam::Toolpath>& toolpaths() const noexcept { return m_toolpaths; }

    void setSelectedToolpath(int id);
    [[nodiscard]] int selectedToolpathId() const noexcept { return m_selectedToolpathId; }

    // 2D Vector projection & selection in 3D scene
    void setVectorLayers(const std::vector<core::VectorLayer>& layers);
    [[nodiscard]] const std::vector<core::VectorLayer>& vectorLayers() const noexcept { return m_vectorLayers; }

    void clearVectorSelection();
    void setSelectedVectorIndices(const std::vector<size_t>& indices);
    [[nodiscard]] const std::vector<size_t>& selectedVectorIndices() const noexcept { return m_selectedVectorIndices; }

    [[nodiscard]] float modelPlaneZ() const noexcept;
    bool raycastPlaneZ(const QPoint& screenPos, float planeZ, QVector3D& outHitPoint) const;
    [[nodiscard]] static bool raycastHeightfieldRay(
        const QVector3D& rayOrigin,
        const QVector3D& rayDir,
        const relief::HeightfieldMatrix& hf,
        const core::StockMaterial& stock,
        float baseZ,
        bool includeZeroPlane,
        QVector3D& outHitPoint,
        const SculptCoarseMaxGrid* coarseGrid = nullptr
    );
    bool raycastReliefSurface(const QPoint& screenPos, QVector3D& outHitPoint) const;
    int findClosestVectorAt(const QVector3D& hitPoint, float toleranceMm, size_t& outLayerIdx, size_t& outPolyIdx) const;

    // Material styling
    void setMaterialPreset(MaterialPreset preset);
    [[nodiscard]] MaterialPreset materialPreset() const noexcept { return m_materialPreset; }

    // Theme support
    void setTheme(bool isLight);
    [[nodiscard]] bool isLightTheme() const noexcept { return m_isLight; }
    [[nodiscard]] QImage captureWhiteBackgroundSnapshot();

    // Camera view presets (NumPad 0..9 / Ctrl+0..9)
    void viewIsometric();           // Defaults to viewIsometricFrontLeft (NumPad 1 / SW)
    void viewIsometricFrontLeft();  // NumPad 1 / Ctrl+1 (SW - Standard CNC Isometric)
    void viewIsometricFrontRight(); // NumPad 3 / Ctrl+3 (SE - Classic SE Isometric)
    void viewIsometricBackLeft();   // NumPad 7 / Ctrl+7 (NW)
    void viewIsometricBackRight();  // NumPad 9 / Ctrl+9 (NE)
    void viewIsometricBottomFrontLeft();  // Bottom SW Iso
    void viewIsometricBottomFrontRight(); // Bottom SE Iso
    void viewIsometricBottomBackLeft();   // Bottom NW Iso
    void viewIsometricBottomBackRight();  // Bottom NE Iso
    void viewTop();                 // NumPad 8 / Ctrl+8 (Top View)
    void viewBottom();              // NumPad 2 / Ctrl+2 (Bottom View)
    void viewLeft();                // NumPad 4 / Ctrl+4 (Left View)
    void viewRight();               // NumPad 6 / Ctrl+6 (Right View)
    void viewFront();               // NumPad 5 / Ctrl+5 (Front View)
    void viewBack();                // NumPad 0 / Ctrl+0 (Back View)
    void fitToView();
    void resetCamera();
    void setOrthographic(bool ortho);
    [[nodiscard]] bool isOrthographic() const noexcept { return m_isOrthographic; }
    [[nodiscard]] QQuaternion cameraRotation() const noexcept { return m_rotation; }
    void animateCameraTo(const QQuaternion& targetRotation);

    // 3D Machining Simulation
    void setSimulationBlock(const cam::SimulationBlock* block);
    void setShowSimulation(bool show);
    [[nodiscard]] bool isSimulationVisible() const noexcept { return m_showSimulation; }
    void updateSimulationGeometry();
    void setActiveCutter(bool show, double x = 0.0, double y = 0.0, double z = 0.0, const db::ToolDefinition& tool = {});
    [[nodiscard]] bool hasCutterCollision() const noexcept { return m_cutterCollision; }
    void setDeleteWasteToolActive(bool active);
    [[nodiscard]] bool isDeleteWasteToolActive() const noexcept { return m_deleteWasteToolActive; }

    // Interactive 3D Sculpting tool state & brush cursor visualization
    void setSculptToolActive(bool active);
    [[nodiscard]] bool isSculptToolActive() const noexcept { return m_sculptToolActive; }
    void setSculptBrushVisual(double radiusMm, double innerFalloffRatio = 0.55);

signals:
    void cameraChanged();
    void projectionModeChanged(bool isOrthographic);
    void materialPresetChanged(MaterialPreset preset);
    void stockBlockVisibilityChanged(bool visible);
    void zeroPlaneVisibilityChanged(bool visible);
    void originAxesVisibilityChanged(bool visible);
    void vectorsVisibilityChanged(bool visible);
    void toolpathsVisibilityChanged(bool visible);
    void vectorSelected(size_t layerIndex, size_t polylineIndex);
    void vectorSelectionCleared();
    void vectorMoved(size_t layerIndex, size_t polylineIndex, double dx, double dy);
    void vectorDragFinished();
    void wasteMaterialClicked(double worldX, double worldY);
    void sculptStrokeStarted(double worldX, double worldY);
    void sculptStrokeMoved(double worldX, double worldY);
    void sculptStrokeEnded();
    void sculptBrushRadiusDeltaRequested(int steps);
    void escapePressed();

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void resizeEvent(QResizeEvent* event) override;
    void paintGL() override;

    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void initShaders();
    void updateStockGeometry();
    void updateZeroPlaneGeometry();
    void updateMeshGeometry();
    void updatePreviewMeshGeometry();
    void updateVectorGeometry();
    void updateToolpathGeometry();

    void renderStockBlock();
    void renderZeroPlane();
    void renderReliefMesh();
    void renderPreviewMesh();
    void renderSceneOrigin();
    void renderVectors();
    void renderToolpaths();
    void renderSimulationMesh();
    void renderActiveCutter();
    void renderSculptBrushCursor();
    void updateProjectionMatrix();
    void getMaterialParameters(MaterialPreset preset, QVector3D& ambient, QVector3D& diffuse, QVector3D& specular, float& shininess) const;

    // Workpiece & Relief data
    core::StockMaterial            m_stock;
    relief::HeightfieldMatrix      m_heightfield;
    relief::HeightfieldMatrix      m_previewBaselineHeightfield;
    MeshGeometryBuffers            m_pendingMeshBuffers;
    bool                           m_hasPendingMeshBuffers{false};
    bool                           m_hasPreviewBaseline{false};
    bool                           m_hasHeightfield{false};
    bool                           m_meshDirty{false};
    bool                           m_stockDirty{true};
    bool                           m_zeroPlaneDirty{true};
    bool                           m_vectorsDirty{false};
    MaterialPreset                 m_materialPreset{MaterialPreset::ResinWax};

    // Visibility options (CAD/CAM defaults)
    bool                           m_showStockBlock{false};
    bool                           m_showZeroPlane{true};
    bool                           m_showOriginAxes{true};
    bool                           m_showVectors{true};

    // Vector layers for 3D overlay
    std::vector<core::VectorLayer> m_vectorLayers;

    // Camera state
    QVector3D                      m_target{0.0f, 0.0f, 0.0f};
    float                          m_distance{300.0f};
    QQuaternion                    m_rotation;
    bool                           m_isOrthographic{true}; // CAD/CAM ergonomic standard: parallel projection without vanishing points
    QMatrix4x4                     m_projMatrix;
    QMatrix4x4                     m_viewMatrix;

    // Mouse interaction tracking
    enum class MouseAction { None, Orbit, Pan, TranslateVector, Sculpt };
    MouseAction                    m_mouseAction{MouseAction::None};
    QPoint                         m_lastMousePos;
    QVector3D                      m_dragLastPlanePt;
    size_t                         m_dragLayerIdx{0};
    size_t                         m_dragPolyIdx{0};
    bool                           m_isDraggingVector{false};

    // Shaders
    QOpenGLShaderProgram           m_phongShader;
    QOpenGLShaderProgram           m_flatShader;

    // GPU Buffers for Stock Block
    QOpenGLBuffer                  m_stockVbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer                  m_stockIbo{QOpenGLBuffer::IndexBuffer};
    QOpenGLBuffer                  m_stockLineIbo{QOpenGLBuffer::IndexBuffer};
    int                            m_stockIndexCount{0};
    int                            m_stockLineIndexCount{0};

    // GPU Buffers for Zero Plane
    QOpenGLBuffer                  m_zeroPlaneVbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer                  m_zeroPlaneIbo{QOpenGLBuffer::IndexBuffer};
    int                            m_zeroPlaneIndexCount{0};

    // GPU Buffers for Relief Mesh
    QOpenGLBuffer                  m_meshVbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer                  m_meshPreviewWeightVbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer                  m_meshIbo{QOpenGLBuffer::IndexBuffer};
    int                            m_meshIndexCount{0};
    bool                           m_hasMeshPreviewWeights{false};
    bool                           m_sculptMeshMode{false};
    int                            m_sculptVisualMaxDim{0}; // 0=Native 1:1, 1024=Balanced, 512=Fast
    int                            m_sculptSubW{0};
    int                            m_sculptSubH{0};
    int                            m_sculptStep{1};
    int                            m_sculptTilesX{0};
    int                            m_sculptTilesY{0};
    std::vector<SculptMeshTile>    m_sculptTiles;
    SculptCoarseMaxGrid            m_sculptCoarseMax;

    // GPU Buffers for Floating 3D Preview Mesh
    QOpenGLBuffer                  m_previewMeshVbo{QOpenGLBuffer::VertexBuffer};
    int                            m_previewMeshVertexCount{0};
    relief::Mesh3D                 m_previewMesh;
    bool                           m_previewMeshDirty{false};

    // GPU Buffers for 3D Vectors
    struct VectorBatch {
        QVector4D color;
        int first{0};
        int count{0};
        size_t globalPolyIndex{0};
    };
    QOpenGLBuffer                  m_vectorVbo{QOpenGLBuffer::VertexBuffer};
    std::vector<VectorBatch>       m_vectorBatches;
    int                            m_vectorVertexCount{0};
    std::vector<size_t>            m_selectedVectorIndices;

    // Toolpaths (CAM Trajectories)
    std::vector<cam::Toolpath>     m_toolpaths;
    int                            m_selectedToolpathId{-1};
    bool                           m_showToolpaths{true};
    bool                           m_showRapidMoves{true};
    bool                           m_showFeedMoves{true};
    bool                           m_toolpathsDirty{false};

    // GPU Buffers for 3D Toolpaths
    struct ToolpathBatch {
        QVector4D color;
        int first{0};
        int count{0};
        float lineWidth{2.0f};
    };
    QOpenGLBuffer                  m_toolpathVbo{QOpenGLBuffer::VertexBuffer};
    std::vector<ToolpathBatch>     m_toolpathBatches;
    int                            m_toolpathVertexCount{0};

    // 3D Machining Simulation
    const cam::SimulationBlock*    m_simulationBlock{nullptr};
    bool                           m_showSimulation{false};
    bool                           m_simulationDirty{false};
    bool                           m_showActiveCutter{false};
    bool                           m_cutterCollision{false};
    QVector3D                      m_activeCutterPos;
    db::ToolDefinition             m_activeCutterTool;
    bool                           m_deleteWasteToolActive{false};

    QOpenGLBuffer                  m_simMeshVbo{QOpenGLBuffer::VertexBuffer};
    QOpenGLBuffer                  m_simMeshIbo{QOpenGLBuffer::IndexBuffer};
    int                            m_simMeshIndexCount{0};
    int                            m_simLastW{0};
    int                            m_simLastH{0};
    int                            m_simSubW{0};
    int                            m_simSubH{0};
    int                            m_simStep{1};
    int                            m_simTilesX{0};
    int                            m_simTilesY{0};
    bool                           m_simBuffersInitialized{false};
    std::vector<SculptMeshTile>    m_simTiles;
    std::vector<float>             m_simSubZ;

    bool                           m_cachedCutterValid{false};
    db::ToolDefinition             m_cachedCutterTool;
    std::vector<VertexPN>          m_cachedCutterFluteVerts;
    std::vector<VertexPN>          m_cachedCutterShankVerts;
    std::vector<VertexPN>          m_cachedCutterHolderVerts;

    // Interactive 3D Sculpting Cursor
    bool                           m_sculptToolActive{false};
    bool                           m_sculptHoverValid{false};
    bool                           m_sculptMovedSincePress{false};
    QVector3D                      m_sculptHoverWorldPt;
    double                         m_sculptBrushRadius{10.0};
    double                         m_sculptFalloffRatio{0.55};
    QOpenGLBuffer                  m_sculptCursorVbo{QOpenGLBuffer::VertexBuffer};
    QElapsedTimer                  m_sculptHoverTimer;
    QElapsedTimer                  m_sculptStrokeTimer;

    // Interactive ViewCube & Smooth Camera Interpolation
    ViewCubeWidget*                m_viewCube{nullptr};
    QVariantAnimation*             m_cameraAnimation{nullptr};
    QQuaternion                    m_animStartRotation;
    QQuaternion                    m_animTargetRotation;
    bool                           m_isLight{false};
    bool                           m_forceWhiteClear{false};
    QString                        m_glInfoSummary;
};

} // namespace degmill::ui
