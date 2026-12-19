// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "Viewport3D.hpp"
#include "ui/ViewCubeWidget.hpp"
#include "cam/SimulationBlock.hpp"
#include "core/AppSettings.hpp"
#include <QKeyEvent>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QWheelEvent>
#include <QVariantAnimation>
#include <QColor>
#include <numbers>
#include <algorithm>
#include <cmath>
#include <limits>

namespace degmill::ui {

namespace {

bool unprojectScreenRay(
    const QPoint& screenPos,
    int viewWidth,
    int viewHeight,
    const QMatrix4x4& projMatrix,
    const QMatrix4x4& viewMatrix,
    QVector3D& outOrigin,
    QVector3D& outDir
) {
    if (viewWidth <= 0 || viewHeight <= 0) return false;
    const float xNdc = (2.0f * static_cast<float>(screenPos.x()) / static_cast<float>(viewWidth)) - 1.0f;
    const float yNdc = 1.0f - (2.0f * static_cast<float>(screenPos.y()) / static_cast<float>(viewHeight));

    bool invertible = false;
    const QMatrix4x4 invMvp = (projMatrix * viewMatrix).inverted(&invertible);
    if (!invertible) return false;

    const QVector4D nearPoint4 = invMvp * QVector4D(xNdc, yNdc, -1.0f, 1.0f);
    const QVector4D farPoint4  = invMvp * QVector4D(xNdc, yNdc,  1.0f, 1.0f);
    if (std::abs(nearPoint4.w()) < 1e-7f || std::abs(farPoint4.w()) < 1e-7f) return false;

    outOrigin = nearPoint4.toVector3DAffine();
    const QVector3D pFar = farPoint4.toVector3DAffine();
    outDir = (pFar - outOrigin).normalized();
    return outDir.lengthSquared() >= 1e-12f;
}

VertexPN computeHeightfieldVertexPN(
    const float* hfData,
    int w,
    int h,
    int i,
    int j,
    int step,
    double x0,
    double y0,
    double dx,
    double dy,
    double invDenomX,
    double invDenomY,
    float baseZ,
    float& outRelZ
) noexcept {
    const int gx = std::min(w - 1, i * step);
    const int gy = std::min(h - 1, j * step);
    const float relZ = hfData[static_cast<size_t>(gy) * w + gx];
    outRelZ = relZ;
    const float zVal = baseZ + relZ;
    const float worldX = static_cast<float>(x0 + gx * dx);
    const float worldY = static_cast<float>(y0 + gy * dy);

    const int xL = std::max(0, gx - step);
    const int xR = std::min(w - 1, gx + step);
    const int yD = std::max(0, gy - step);
    const int yU = std::min(h - 1, gy + step);

    const float zL  = hfData[static_cast<size_t>(gy) * w + xL];
    const float zR  = hfData[static_cast<size_t>(gy) * w + xR];
    const float zD  = hfData[static_cast<size_t>(yD) * w + gx];
    const float zU  = hfData[static_cast<size_t>(yU) * w + gx];
    const float zTL = hfData[static_cast<size_t>(yU) * w + xL];
    const float zTR = hfData[static_cast<size_t>(yU) * w + xR];
    const float zBL = hfData[static_cast<size_t>(yD) * w + xL];
    const float zBR = hfData[static_cast<size_t>(yD) * w + xR];

    float nx = 0.0f;
    float ny = 0.0f;
    float nz = 1.0f;
    if (relZ != 0.0f || zL != 0.0f || zR != 0.0f || zD != 0.0f || zU != 0.0f ||
        zTL != 0.0f || zTR != 0.0f || zBL != 0.0f || zBR != 0.0f) {
        const float dzdx = static_cast<float>(((zTR + 2.0f * zR + zBR) - (zTL + 2.0f * zL + zBL)) / invDenomX);
        const float dzdy = static_cast<float>(((zTL + 2.0f * zU + zTR) - (zBL + 2.0f * zD + zBR)) / invDenomY);
        const float invLen = 1.0f / std::sqrt(dzdx * dzdx + dzdy * dzdy + 1.0f);
        nx = -dzdx * invLen;
        ny = -dzdy * invLen;
        nz = invLen;
    }

    return {worldX, worldY, zVal, nx, ny, nz};
}

void buildSingleSculptTileIndices(
    SculptMeshTile& tile,
    const relief::HeightfieldMatrix& hf,
    int step,
    int subW
) {
    tile.indices.clear();
    const int w = hf.width();
    const int h = hf.height();
    const float* hfData = hf.data();
    if (w <= 0 || h <= 0 || hfData == nullptr) {
        tile.active = false;
        return;
    }

    for (int j = tile.j0; j < tile.j1; ++j) {
        const int gy0 = std::min(h - 1, j * step);
        const int gy1 = std::min(h - 1, (j + 1) * step);
        const float* r0 = hfData + static_cast<size_t>(gy0) * w;
        const float* r1 = hfData + static_cast<size_t>(gy1) * w;
        const uint32_t row0 = static_cast<uint32_t>(j) * static_cast<uint32_t>(subW);
        const uint32_t row1 = row0 + static_cast<uint32_t>(subW);
        for (int i = tile.i0; i < tile.i1; ++i) {
            const int gx0 = std::min(w - 1, i * step);
            const int gx1 = std::min(w - 1, (i + 1) * step);
            const bool zero00 = (std::abs(r0[gx0]) < 1e-4f);
            const bool zero10 = (std::abs(r0[gx1]) < 1e-4f);
            const bool zero01 = (std::abs(r1[gx0]) < 1e-4f);
            const bool zero11 = (std::abs(r1[gx1]) < 1e-4f);
            if (zero00 && zero10 && zero01 && zero11) {
                continue;
            }
            const uint32_t v00 = row0 + static_cast<uint32_t>(i);
            const uint32_t v10 = v00 + 1;
            const uint32_t v01 = row1 + static_cast<uint32_t>(i);
            const uint32_t v11 = v01 + 1;
            if (!(zero00 && zero10 && zero11)) {
                tile.indices.push_back(v00);
                tile.indices.push_back(v10);
                tile.indices.push_back(v11);
            }
            if (!(zero00 && zero11 && zero01)) {
                tile.indices.push_back(v00);
                tile.indices.push_back(v11);
                tile.indices.push_back(v01);
            }
        }
    }
    tile.active = !tile.indices.empty();
}

void packActiveSculptTileIndices(
    const std::vector<SculptMeshTile>& tiles,
    std::vector<uint32_t>& outCombinedIndices
) {
    size_t total = 0;
    for (const auto& t : tiles) {
        if (t.active) total += t.indices.size();
    }
    outCombinedIndices.clear();
    outCombinedIndices.reserve(total);
    for (const auto& t : tiles) {
        if (t.active) {
            outCombinedIndices.insert(outCombinedIndices.end(), t.indices.begin(), t.indices.end());
        }
    }
}

float sampleReliefMeshZ(
    const relief::HeightfieldMatrix& hf,
    const core::StockMaterial& stock,
    float baseZ,
    double wx,
    double wy
) noexcept {
    if (hf.empty() || hf.isZero()) return baseZ;
    const int w = hf.width();
    const int h = hf.height();
    const auto bbox = stock.physicalBounds();
    const double dxMesh = stock.width / (w > 1 ? (w - 1) : 1);
    const double dyMesh = stock.height / (h > 1 ? (h - 1) : 1);
    if (dxMesh <= 1e-9 || dyMesh <= 1e-9) return baseZ;

    const double fx = std::clamp((wx - bbox.minPoint.x) / dxMesh, 0.0, static_cast<double>(w - 1));
    const double fy = std::clamp((wy - bbox.minPoint.y) / dyMesh, 0.0, static_cast<double>(h - 1));
    const int ix0 = static_cast<int>(std::floor(fx));
    const int iy0 = static_cast<int>(std::floor(fy));
    const int ix1 = std::min(w - 1, ix0 + 1);
    const int iy1 = std::min(h - 1, iy0 + 1);
    const double tx = fx - ix0;
    const double ty = fy - iy0;

    const float* hfData = hf.data();
    const float z00 = hfData[static_cast<size_t>(iy0) * w + ix0];
    const float z10 = hfData[static_cast<size_t>(iy0) * w + ix1];
    const float z01 = hfData[static_cast<size_t>(iy1) * w + ix0];
    const float z11 = hfData[static_cast<size_t>(iy1) * w + ix1];
    const double zTop = z00 * (1.0 - tx) + z10 * tx;
    const double zBot = z01 * (1.0 - tx) + z11 * tx;
    return baseZ + static_cast<float>(zTop * (1.0 - ty) + zBot * ty);
}

std::vector<QVector3D> generateAxisWithArrow(int axisIndex, float axisLen, float arrowLen, float arrowRad) {
    std::vector<QVector3D> verts;
    verts.reserve(18);

    QVector3D tip(0.0f, 0.0f, 0.0f);
    QVector3D base(0.0f, 0.0f, 0.0f);
    QVector3D u(0.0f, 0.0f, 0.0f);
    QVector3D v(0.0f, 0.0f, 0.0f);

    if (axisIndex == 0) { // X
        tip = QVector3D(axisLen, 0.0f, 0.0f);
        base = QVector3D(axisLen - arrowLen, 0.0f, 0.0f);
        u = QVector3D(0.0f, arrowRad, 0.0f);
        v = QVector3D(0.0f, 0.0f, arrowRad);
    } else if (axisIndex == 1) { // Y
        tip = QVector3D(0.0f, axisLen, 0.0f);
        base = QVector3D(0.0f, axisLen - arrowLen, 0.0f);
        u = QVector3D(arrowRad, 0.0f, 0.0f);
        v = QVector3D(0.0f, 0.0f, arrowRad);
    } else { // Z
        tip = QVector3D(0.0f, 0.0f, axisLen);
        base = QVector3D(0.0f, 0.0f, axisLen - arrowLen);
        u = QVector3D(arrowRad, 0.0f, 0.0f);
        v = QVector3D(0.0f, arrowRad, 0.0f);
    }

    // Stem line
    verts.push_back(QVector3D(0.0f, 0.0f, 0.0f));
    verts.push_back(tip);

    const QVector3D p0 = base + u;
    const QVector3D p1 = base - u;
    const QVector3D p2 = base + v;
    const QVector3D p3 = base - v;

    // Arrowhead fins
    verts.push_back(tip); verts.push_back(p0);
    verts.push_back(tip); verts.push_back(p1);
    verts.push_back(tip); verts.push_back(p2);
    verts.push_back(tip); verts.push_back(p3);

    // Arrowhead base ring
    verts.push_back(p0); verts.push_back(p2);
    verts.push_back(p2); verts.push_back(p1);
    verts.push_back(p1); verts.push_back(p3);
    verts.push_back(p3); verts.push_back(p0);

    return verts;
}

} // anonymous namespace

Viewport3D::Viewport3D(QWidget* parent)
    : QOpenGLWidget(parent),
      m_materialPreset(static_cast<MaterialPreset>(
          std::clamp(core::AppSettings::instance().data().default3DMaterial, 0, 4)))
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);

    m_viewCube = new ViewCubeWidget(this);
    m_viewCube->setCameraRotation(m_rotation);
    connect(m_viewCube, &ViewCubeWidget::viewRequested, this, [this](const QQuaternion& targetRot, const QString&) {
        animateCameraTo(targetRot);
    });

    viewIsometric();
}

Viewport3D::~Viewport3D() {
    makeCurrent();
    m_stockVbo.destroy();
    m_stockIbo.destroy();
    m_stockLineIbo.destroy();
    m_zeroPlaneVbo.destroy();
    m_zeroPlaneIbo.destroy();
    m_meshVbo.destroy();
    m_meshPreviewWeightVbo.destroy();
    m_meshIbo.destroy();
    m_previewMeshVbo.destroy();
    m_vectorVbo.destroy();
    m_toolpathVbo.destroy();
    m_simMeshVbo.destroy();
    m_simMeshIbo.destroy();
    m_sculptCursorVbo.destroy();
    doneCurrent();
}

void Viewport3D::setPreviewMesh(const relief::Mesh3D& mesh) {
    m_previewMesh = mesh;
    m_previewMeshDirty = true;
    update();
}

void Viewport3D::clearPreviewMesh() {
    m_previewMesh.clear();
    m_previewMeshDirty = true;
    update();
}

void Viewport3D::setStockMaterial(const core::StockMaterial& stock) {
    m_stock = stock;
    m_stockDirty = true;
    m_zeroPlaneDirty = true;
    m_meshDirty = true;
    m_previewMeshDirty = true;
    m_vectorsDirty = true;
    m_toolpathsDirty = true;
    fitToView();
}

void Viewport3D::setHeightfield(const relief::HeightfieldMatrix& hf) {
    m_heightfield = hf;
    m_hasPendingMeshBuffers = false;
    m_pendingMeshBuffers = {};
    m_hasPreviewBaseline = false;
    m_previewBaselineHeightfield = {};
    m_hasMeshPreviewWeights = false;
    m_hasHeightfield = !hf.empty() && (m_sculptMeshMode || !hf.isZero());
    if (m_hasHeightfield && !hf.isZero()) {
        m_sculptCoarseMax.rebuild(hf);
    } else {
        m_sculptCoarseMax = {};
    }
    if (!m_hasHeightfield) {
        m_meshIndexCount = 0;
    }
    m_meshDirty = true;
    m_vectorsDirty = true;
    update();
}

void Viewport3D::setHeightfieldPreview(const relief::HeightfieldMatrix& hf, const relief::HeightfieldMatrix& baselineHf) {
    m_heightfield = hf;
    m_previewBaselineHeightfield = baselineHf;
    m_hasPreviewBaseline = !baselineHf.empty() &&
        baselineHf.width() == hf.width() && baselineHf.height() == hf.height();
    m_hasPendingMeshBuffers = false;
    m_pendingMeshBuffers = {};
    m_hasHeightfield = !hf.empty() && (m_sculptMeshMode || !hf.isZero());
    if (!m_hasHeightfield) {
        m_meshIndexCount = 0;
        m_hasMeshPreviewWeights = false;
    }
    m_meshDirty = true;
    m_vectorsDirty = true;
    update();
}

void Viewport3D::commitPreviewHighlight() {
    m_hasPreviewBaseline = false;
    m_previewBaselineHeightfield = {};
    m_hasMeshPreviewWeights = false;
    update();
}

void Viewport3D::setHeightfieldWithBuffers(const relief::HeightfieldMatrix& hf, MeshGeometryBuffers buffers) {
    m_heightfield = hf;
    m_hasPreviewBaseline = false;
    m_previewBaselineHeightfield = {};
    m_hasHeightfield = !hf.empty() && (m_sculptMeshMode || !hf.isZero());
    if (!m_hasHeightfield) {
        m_pendingMeshBuffers = {};
        m_hasPendingMeshBuffers = false;
        m_meshIndexCount = 0;
        m_hasMeshPreviewWeights = false;
    } else if (buffers.valid()) {
        m_pendingMeshBuffers = std::move(buffers);
        m_hasPendingMeshBuffers = true;
    } else {
        m_pendingMeshBuffers = {};
        m_hasPendingMeshBuffers = false;
        m_hasMeshPreviewWeights = false;
    }
    m_meshDirty = true;
    m_vectorsDirty = true;
    update();
}

void Viewport3D::clearHeightfield() {
    m_hasPendingMeshBuffers = false;
    m_pendingMeshBuffers = {};
    m_hasPreviewBaseline = false;
    m_previewBaselineHeightfield = {};
    m_hasMeshPreviewWeights = false;
    m_hasHeightfield = false;
    m_sculptSubW = 0;
    m_sculptSubH = 0;
    m_sculptStep = 1;
    m_meshDirty = true;
    m_vectorsDirty = true;
    update();
}

void Viewport3D::setSculptMeshMode(bool active) {
    if (m_sculptMeshMode == active) return;
    m_sculptMeshMode = active;
    m_hasPendingMeshBuffers = false;
    m_pendingMeshBuffers = {};
    if (!active) {
        m_sculptTiles.clear();
        m_sculptTilesX = 0;
        m_sculptTilesY = 0;
        m_sculptSubW = 0;
        m_sculptSubH = 0;
        m_sculptStep = 1;
    }
    m_hasHeightfield = !m_heightfield.empty() && (m_sculptMeshMode || !m_heightfield.isZero());
    if (!m_hasHeightfield) {
        m_meshIndexCount = 0;
    }
    m_meshDirty = true;
    update();
}

void Viewport3D::setSculptVisualMaxDim(int maxDim) {
    const int clamped = (maxDim <= 0) ? 0 : std::clamp(maxDim, 256, 4096);
    if (m_sculptVisualMaxDim == clamped) return;
    m_sculptVisualMaxDim = clamped;
    if (m_sculptMeshMode && m_hasHeightfield) {
        m_meshDirty = true;
        update();
    }
}

float Viewport3D::reliefMinZ() const noexcept {
    if (!m_hasHeightfield || m_heightfield.empty()) return 0.0f;
    return m_heightfield.minZ();
}

float Viewport3D::reliefMaxZ() const noexcept {
    if (!m_hasHeightfield || m_heightfield.empty()) return 0.0f;
    return m_heightfield.maxZ();
}

void Viewport3D::setShowStockBlock(bool show) {
    if (m_showStockBlock != show) {
        m_showStockBlock = show;
        update();
        emit stockBlockVisibilityChanged(show);
    }
}

void Viewport3D::setShowZeroPlane(bool show) {
    if (m_showZeroPlane != show) {
        m_showZeroPlane = show;
        update();
        emit zeroPlaneVisibilityChanged(show);
    }
}

void Viewport3D::setShowOriginAxes(bool show) {
    if (m_showOriginAxes != show) {
        m_showOriginAxes = show;
        update();
        emit originAxesVisibilityChanged(show);
    }
}

void Viewport3D::setShowVectors(bool show) {
    if (m_showVectors != show) {
        m_showVectors = show;
        update();
        emit vectorsVisibilityChanged(show);
    }
}

void Viewport3D::setShowToolpaths(bool show) {
    if (m_showToolpaths != show) {
        m_showToolpaths = show;
        update();
        emit toolpathsVisibilityChanged(show);
    }
}

void Viewport3D::setShowRapidMoves(bool show) {
    if (m_showRapidMoves != show) {
        m_showRapidMoves = show;
        m_toolpathsDirty = true;
        update();
    }
}

void Viewport3D::setShowFeedMoves(bool show) {
    if (m_showFeedMoves != show) {
        m_showFeedMoves = show;
        m_toolpathsDirty = true;
        update();
    }
}

void Viewport3D::setToolpaths(const std::vector<cam::Toolpath>& toolpaths) {
    m_toolpaths = toolpaths;
    m_toolpathsDirty = true;
    update();
}

void Viewport3D::setSelectedToolpath(int id) {
    if (m_selectedToolpathId != id) {
        m_selectedToolpathId = id;
        m_toolpathsDirty = true;
        update();
    }
}

void Viewport3D::setVectorLayers(const std::vector<core::VectorLayer>& layers) {
    m_vectorLayers = layers;
    m_vectorsDirty = true;
    update();
}

void Viewport3D::clearVectorSelection() {
    if (m_selectedVectorIndices.empty()) return;
    m_selectedVectorIndices.clear();
    emit vectorSelectionCleared();
    update();
}

void Viewport3D::setSelectedVectorIndices(const std::vector<size_t>& indices) {
    m_selectedVectorIndices = indices;
    update();
}

bool Viewport3D::raycastPlaneZ(const QPoint& screenPos, float planeZ, QVector3D& outHitPoint) const {
    QVector3D pNear, dir;
    if (!unprojectScreenRay(screenPos, width(), height(), m_projMatrix, m_viewMatrix, pNear, dir)) {
        return false;
    }

    if (std::abs(dir.z()) < 1e-6f) return false;

    const float t = (planeZ - pNear.z()) / dir.z();
    if (t < 0.0f) return false;

    outHitPoint = pNear + dir * t;
    return true;
}

bool Viewport3D::raycastHeightfieldRay(
    const QVector3D& rayOrigin,
    const QVector3D& rayDir,
    const relief::HeightfieldMatrix& hf,
    const core::StockMaterial& stock,
    float baseZ,
    bool includeZeroPlane,
    QVector3D& outHitPoint,
    const SculptCoarseMaxGrid* coarseGrid
) {
    if (rayDir.lengthSquared() < 1e-12f) return false;
    const QVector3D dir = rayDir.normalized();

    const auto bbox = stock.physicalBounds();
    const double x0 = bbox.minPoint.x;
    const double x1 = bbox.maxPoint.x;
    const double y0 = bbox.minPoint.y;
    const double y1 = bbox.maxPoint.y;
    if (x1 <= x0 || y1 <= y0) return false;

    if (hf.empty() || hf.isZero()) {
        if (!includeZeroPlane || std::abs(dir.z()) < 1e-6f) return false;
        const float t = (baseZ - rayOrigin.z()) / dir.z();
        if (t < 0.0f) return false;
        const QVector3D hit = rayOrigin + dir * t;
        if (hit.x() < x0 - 1e-4 || hit.x() > x1 + 1e-4 ||
            hit.y() < y0 - 1e-4 || hit.y() > y1 + 1e-4) {
            return false;
        }
        outHitPoint = hit;
        return true;
    }

    const float hfMinZ = hf.minZ();
    const float hfMaxZ = hf.maxZ();
    const float minRelZ = includeZeroPlane ? std::min(0.0f, hfMinZ) : hfMinZ;
    const float maxRelZ = includeZeroPlane ? std::max(0.0f, hfMaxZ) : hfMaxZ;
    const double zBoxMin = static_cast<double>(baseZ + minRelZ) - 0.5;
    const double zBoxMax = static_cast<double>(baseZ + maxRelZ) + 0.5;

    double tEnter = 0.0;
    double tExit = std::numeric_limits<double>::max();
    auto clipAxis = [&](double orig, double d, double bMin, double bMax) -> bool {
        if (std::abs(d) < 1e-12) {
            return orig >= bMin - 1e-5 && orig <= bMax + 1e-5;
        }
        double invD = 1.0 / d;
        double t0 = (bMin - orig) * invD;
        double t1 = (bMax - orig) * invD;
        if (t0 > t1) std::swap(t0, t1);
        tEnter = std::max(tEnter, t0);
        tExit = std::min(tExit, t1);
        return tExit >= tEnter;
    };

    if (!clipAxis(rayOrigin.x(), dir.x(), x0, x1) ||
        !clipAxis(rayOrigin.y(), dir.y(), y0, y1) ||
        !clipAxis(rayOrigin.z(), dir.z(), zBoxMin, zBoxMax)) {
        return false;
    }

    const int w = hf.width();
    const int h = hf.height();
    const double dxMesh = stock.width / (w > 1 ? (w - 1) : 1);
    const double dyMesh = stock.height / (h > 1 ? (h - 1) : 1);

    auto sampleSurfaceZ = [&](double wx, double wy) -> float {
        return sampleReliefMeshZ(hf, stock, baseZ, wx, wy);
    };

    auto evalDiff = [&](double t) -> float {
        const double px = rayOrigin.x() + dir.x() * t;
        const double py = rayOrigin.y() + dir.y() * t;
        const double pz = rayOrigin.z() + dir.z() * t;
        return static_cast<float>(pz) - sampleSurfaceZ(px, py);
    };

    if (evalDiff(tEnter) <= 0.0f) {
        const QVector3D p = rayOrigin + dir * static_cast<float>(tEnter);
        outHitPoint = QVector3D(
            static_cast<float>(std::clamp(static_cast<double>(p.x()), x0, x1)),
            static_cast<float>(std::clamp(static_cast<double>(p.y()), y0, y1)),
            sampleSurfaceZ(p.x(), p.y()));
        return true;
    }

    const double stepT = std::max(0.05, 0.45 * std::min(dxMesh, dyMesh));
    auto marchFineInterval = [&](double segStart, double segEnd) -> bool {
        double tPrev = segStart;
        while (tPrev < segEnd) {
            const double tNext = std::min(segEnd, tPrev + stepT);
            if (evalDiff(tNext) <= 0.0f) {
                double lo = tPrev;
                double hi = tNext;
                for (int iter = 0; iter < 8; ++iter) {
                    const double mid = 0.5 * (lo + hi);
                    if (evalDiff(mid) > 0.0f) {
                        lo = mid;
                    } else {
                        hi = mid;
                    }
                }
                const double tHit = 0.5 * (lo + hi);
                const QVector3D hit = rayOrigin + dir * static_cast<float>(tHit);
                outHitPoint = QVector3D(
                    static_cast<float>(std::clamp(static_cast<double>(hit.x()), x0, x1)),
                    static_cast<float>(std::clamp(static_cast<double>(hit.y()), y0, y1)),
                    sampleSurfaceZ(hit.x(), hit.y()));
                return true;
            }
            tPrev = tNext;
        }
        return false;
    };

    if (coarseGrid && coarseGrid->validFor(hf) && w > SculptCoarseMaxGrid::kBlockSize && h > SculptCoarseMaxGrid::kBlockSize) {
        const double blockW = static_cast<double>(SculptCoarseMaxGrid::kBlockSize) * dxMesh;
        const double blockH = static_cast<double>(SculptCoarseMaxGrid::kBlockSize) * dyMesh;
        const double startX = rayOrigin.x() + dir.x() * tEnter;
        const double startY = rayOrigin.y() + dir.y() * tEnter;
        int bx = std::clamp(static_cast<int>(std::floor((startX - x0) / blockW)), 0, coarseGrid->blocksX - 1);
        int by = std::clamp(static_cast<int>(std::floor((startY - y0) / blockH)), 0, coarseGrid->blocksY - 1);

        const int stepBx = (dir.x() >= 0.0) ? 1 : -1;
        const int stepBy = (dir.y() >= 0.0) ? 1 : -1;
        const double tDeltaX = (std::abs(dir.x()) > 1e-12) ? (blockW / std::abs(dir.x())) : 1e30;
        const double tDeltaY = (std::abs(dir.y()) > 1e-12) ? (blockH / std::abs(dir.y())) : 1e30;

        double tMaxX = 1e30;
        if (std::abs(dir.x()) > 1e-12) {
            const double nextBoundaryX = x0 + static_cast<double>(bx + (stepBx > 0 ? 1 : 0)) * blockW;
            tMaxX = tEnter + (nextBoundaryX - startX) / dir.x();
            if (tMaxX < tEnter) tMaxX = tEnter;
        }
        double tMaxY = 1e30;
        if (std::abs(dir.y()) > 1e-12) {
            const double nextBoundaryY = y0 + static_cast<double>(by + (stepBy > 0 ? 1 : 0)) * blockH;
            tMaxY = tEnter + (nextBoundaryY - startY) / dir.y();
            if (tMaxY < tEnter) tMaxY = tEnter;
        }

        double tCur = tEnter;
        const int maxBlockSteps = coarseGrid->blocksX + coarseGrid->blocksY + 8;
        for (int iter = 0; iter < maxBlockSteps && tCur < tExit; ++iter) {
            const double tNextBlock = std::min(tExit, std::min(tMaxX, tMaxY));
            const float zCur = rayOrigin.z() + dir.z() * static_cast<float>(tCur);
            const float zNext = rayOrigin.z() + dir.z() * static_cast<float>(tNextBlock);
            const float zRayMin = std::min(zCur, zNext);
            const float blockTop = baseZ + coarseGrid->blockMax(bx, by) + 0.05f;
            if (zRayMin <= blockTop) {
                if (marchFineInterval(std::max(tEnter, tCur - stepT), std::min(tExit, tNextBlock + stepT))) {
                    return true;
                }
            }
            tCur = tNextBlock;
            if (tMaxX <= tMaxY) {
                bx += stepBx;
                tMaxX += tDeltaX;
            } else {
                by += stepBy;
                tMaxY += tDeltaY;
            }
            if (bx < 0 || bx >= coarseGrid->blocksX || by < 0 || by >= coarseGrid->blocksY) {
                break;
            }
        }
        return false;
    }

    return marchFineInterval(tEnter, tExit);
}

bool Viewport3D::raycastReliefSurface(const QPoint& screenPos, QVector3D& outHitPoint) const {
    QVector3D pNear, dir;
    if (!unprojectScreenRay(screenPos, width(), height(), m_projMatrix, m_viewMatrix, pNear, dir)) {
        return false;
    }

    const SculptCoarseMaxGrid* coarsePtr = m_sculptCoarseMax.validFor(m_heightfield) ? &m_sculptCoarseMax : nullptr;
    return raycastHeightfieldRay(
        pNear, dir, m_heightfield, m_stock, modelPlaneZ(),
        m_showZeroPlane || m_sculptMeshMode, outHitPoint, coarsePtr);
}

int Viewport3D::findClosestVectorAt(const QVector3D& hitPoint, float toleranceMm, size_t& outLayerIdx, size_t& outPolyIdx) const {
    const core::Point2D pt(hitPoint.x(), hitPoint.y());
    double bestDist = static_cast<double>(toleranceMm);
    int foundGlobalIdx = -1;
    size_t globalCounter = 0;

    for (size_t l = 0; l < m_vectorLayers.size(); ++l) {
        if (!m_vectorLayers[l].visible) {
            globalCounter += m_vectorLayers[l].polylines.size();
            continue;
        }
        for (size_t p = 0; p < m_vectorLayers[l].polylines.size(); ++p) {
            const double d = m_vectorLayers[l].polylines[p].distanceToPoint(pt);
            if (d < bestDist) {
                bestDist = d;
                foundGlobalIdx = static_cast<int>(globalCounter);
                outLayerIdx = l;
                outPolyIdx = p;
            }
            globalCounter++;
        }
    }
    return foundGlobalIdx;
}

void Viewport3D::setMaterialPreset(MaterialPreset preset) {
    if (m_materialPreset != preset) {
        m_materialPreset = preset;
        update();
        emit materialPresetChanged(preset);
    }
}

void Viewport3D::setTheme(bool isLight) {
    if (m_isLight != isLight) {
        m_isLight = isLight;
        if (m_viewCube) {
            m_viewCube->setTheme(isLight);
        }
        update();
    }
}

QImage Viewport3D::captureWhiteBackgroundSnapshot() {
    if (!isValid() || width() <= 0 || height() <= 0) {
        return QImage();
    }
    m_forceWhiteClear = true;
    const QImage snapshot = grabFramebuffer();
    m_forceWhiteClear = false;
    update();
    return snapshot;
}

void Viewport3D::setOrthographic(bool ortho) {
    if (m_isOrthographic != ortho) {
        m_isOrthographic = ortho;
        updateProjectionMatrix();
        update();
        emit projectionModeChanged(ortho);
    }
}

void Viewport3D::updateProjectionMatrix() {
    m_projMatrix.setToIdentity();
    const float aspect = static_cast<float>(width()) / static_cast<float>(height() > 0 ? height() : 1);
    if (m_isOrthographic) {
        const float halfH = m_distance * 0.28f;
        const float halfW = halfH * aspect;
        m_projMatrix.ortho(-halfW, halfW, -halfH, halfH, -50000.0f, 50000.0f);
    } else {
        m_projMatrix.perspective(45.0f, aspect, 0.5f, 50000.0f);
    }
}

void Viewport3D::getMaterialParameters(MaterialPreset preset, QVector3D& ambient, QVector3D& diffuse, QVector3D& specular, float& shininess) const {
    switch (preset) {
        case MaterialPreset::LightWood:
            ambient   = QVector3D(0.28f, 0.22f, 0.15f);
            diffuse   = QVector3D(0.85f, 0.72f, 0.54f);
            specular  = QVector3D(0.18f, 0.18f, 0.15f);
            shininess = 16.0f;
            break;
        case MaterialPreset::GoldBrass:
            ambient   = QVector3D(0.28f, 0.24f, 0.08f);
            diffuse   = QVector3D(0.92f, 0.78f, 0.25f);
            specular  = QVector3D(0.95f, 0.90f, 0.65f);
            shininess = 64.0f;
            break;
        case MaterialPreset::SilverCad:
            ambient   = QVector3D(0.24f, 0.25f, 0.28f);
            diffuse   = QVector3D(0.78f, 0.80f, 0.84f);
            specular  = QVector3D(0.65f, 0.65f, 0.70f);
            shininess = 48.0f;
            break;
        case MaterialPreset::ResinWax:
            ambient   = QVector3D(0.24f, 0.26f, 0.30f);
            diffuse   = QVector3D(0.55f, 0.60f, 0.70f);
            specular  = QVector3D(0.35f, 0.38f, 0.42f);
            shininess = 32.0f;
            break;
        case MaterialPreset::Wireframe:
        default:
            ambient   = QVector3D(0.22f, 0.22f, 0.22f);
            diffuse   = QVector3D(0.70f, 0.70f, 0.70f);
            specular  = QVector3D(0.30f, 0.30f, 0.30f);
            shininess = 32.0f;
            break;
    }
}

void Viewport3D::animateCameraTo(const QQuaternion& targetRotation) {
    if (!m_cameraAnimation) {
        m_cameraAnimation = new QVariantAnimation(this);
        m_cameraAnimation->setDuration(220);
        m_cameraAnimation->setEasingCurve(QEasingCurve::InOutCubic);
        connect(m_cameraAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& val) {
            const float t = val.toFloat();
            m_rotation = QQuaternion::slerp(m_animStartRotation, m_animTargetRotation, t);
            m_rotation.normalize();
            if (m_viewCube) {
                m_viewCube->setCameraRotation(m_rotation);
            }
            update();
            emit cameraChanged();
        });
        connect(m_cameraAnimation, &QVariantAnimation::finished, this, [this] {
            m_rotation = m_animTargetRotation;
            m_rotation.normalize();
            if (m_viewCube) {
                m_viewCube->setCameraRotation(m_rotation);
            }
            update();
            emit cameraChanged();
        });
    }

    if (m_cameraAnimation->state() == QAbstractAnimation::Running) {
        m_cameraAnimation->stop();
    }

    m_animStartRotation = m_rotation;
    m_animTargetRotation = targetRotation;
    m_animTargetRotation.normalize();

    if (QQuaternion::dotProduct(m_animStartRotation, m_animTargetRotation) < 0.0f) {
        m_animTargetRotation = -m_animTargetRotation;
    }

    m_cameraAnimation->setStartValue(0.0f);
    m_cameraAnimation->setEndValue(1.0f);
    m_cameraAnimation->start();
}

void Viewport3D::viewIsometric() {
    viewIsometricFrontLeft();
}

void Viewport3D::viewIsometricFrontRight() {
    // NumPad 3 / Ctrl+3: Southeast (Classic CAD/CAM isometric view, +X, -Y, +Z)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -55.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -45.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewIsometricFrontLeft() {
    // NumPad 1 / Ctrl+1: Southwest (-X, -Y, +Z)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -55.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 45.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewIsometricBackLeft() {
    // NumPad 7 / Ctrl+7: Northwest (-X, +Y, +Z)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -55.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 135.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewIsometricBackRight() {
    // NumPad 9 / Ctrl+9: Northeast (+X, +Y, +Z)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -55.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -135.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewIsometricBottomFrontLeft() {
    // Bottom SW: (-X, -Y, -Z)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -125.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 45.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewIsometricBottomFrontRight() {
    // Bottom SE: (+X, -Y, -Z)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -125.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -45.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewIsometricBottomBackLeft() {
    // Bottom NW: (-X, +Y, -Z)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -125.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 135.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewIsometricBottomBackRight() {
    // Bottom NE: (+X, +Y, -Z)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -125.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -135.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewTop() {
    // NumPad 8 / Ctrl+8: Top Plan View (looking down from +Z, X right, Y up)
    setOrthographic(true);
    animateCameraTo(QQuaternion());
    fitToView();
}

void Viewport3D::viewBottom() {
    // NumPad 2 / Ctrl+2: Bottom View (looking up from -Z, -X right, Y up)
    setOrthographic(true);
    animateCameraTo(QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 1.0f, 0.0f), 180.0f));
    fitToView();
}

void Viewport3D::viewLeft() {
    // NumPad 4 / Ctrl+4: Left View (looking from -X towards +X, Z up)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -90.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 90.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewRight() {
    // NumPad 6 / Ctrl+6: Right View (looking from +X towards -X, Z up)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -90.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -90.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewFront() {
    // NumPad 5 / Ctrl+5: Front View (looking from -Y towards +Y, Z up, X right)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -90.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::viewBack() {
    // NumPad 0 / Ctrl+0: Back View (looking from +Y towards -Y, Z up, -X right)
    const QQuaternion target = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -90.0f) *
                               QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 180.0f);
    setOrthographic(true);
    animateCameraTo(target);
    fitToView();
}

void Viewport3D::fitToView() {
    const auto bbox = m_stock.physicalBounds();
    const float cx = static_cast<float>(bbox.center().x);
    const float cy = static_cast<float>(bbox.center().y);
    const float cz = (m_stock.zZero == core::ZZeroPosition::Bottom)
                     ? (static_cast<float>(m_stock.thickness) * 0.5f)
                     : (-static_cast<float>(m_stock.thickness) * 0.5f);
    m_target = QVector3D(cx, cy, cz);

    const float maxDim = static_cast<float>(std::max({m_stock.width, m_stock.height, m_stock.thickness}));
    m_distance = (maxDim > 1.0f) ? (maxDim * 2.2f) : 150.0f;

    updateProjectionMatrix();
    update();
    emit cameraChanged();
}

void Viewport3D::resetCamera() {
    viewIsometric();
}

void Viewport3D::initializeGL() {
    initializeOpenGLFunctions();

    const auto glText = [](const GLubyte* ptr) -> QString {
        return ptr ? QString::fromUtf8(reinterpret_cast<const char*>(ptr)).trimmed() : QString();
    };
    const QString vendor = glText(glGetString(GL_VENDOR));
    const QString renderer = glText(glGetString(GL_RENDERER));
    const QString version = glText(glGetString(GL_VERSION));
    QStringList glParts;
    if (!renderer.isEmpty()) glParts << renderer;
    else if (!vendor.isEmpty()) glParts << vendor;
    if (!version.isEmpty()) glParts << version;
    m_glInfoSummary = glParts.join(QStringLiteral(" — "));

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glClearColor(0.12f, 0.12f, 0.13f, 1.0f);

    initShaders();

    m_stockVbo.create();
    m_stockIbo.create();
    m_stockLineIbo.create();
    m_zeroPlaneVbo.create();
    m_zeroPlaneIbo.create();
    m_meshVbo.create();
    m_meshPreviewWeightVbo.create();
    m_meshIbo.create();
    glVertexAttrib1f(2, 0.0f);
    m_vectorVbo.create();
    m_toolpathVbo.create();
    m_simMeshVbo.create();
    m_simMeshIbo.create();
    m_simBuffersInitialized = false;
    m_sculptCursorVbo.create();

    updateStockGeometry();
    updateZeroPlaneGeometry();
}

void Viewport3D::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
    updateProjectionMatrix();
    if (m_viewCube) {
        const int s = 96;
        m_viewCube->setGeometry(w - s - 16, 16, s, s);
        m_viewCube->raise();
    }
}

void Viewport3D::resizeEvent(QResizeEvent* event) {
    QOpenGLWidget::resizeEvent(event);
    if (m_viewCube) {
        const int s = 96;
        m_viewCube->setGeometry(width() - s - 16, 16, s, s);
        m_viewCube->raise();
    }
}

void Viewport3D::initShaders() {
    // 1. Blinn-Phong lighting shader (Universal GLSL 120) with CAD/CAM Headlight + Height Spectrum analysis
    const char* vPhong = R"(
        #version 120
        attribute vec3 a_position;
        attribute vec3 a_normal;
        attribute float a_previewWeight;
        uniform mat4 u_mvpMatrix;
        uniform mat4 u_modelViewMatrix;
        uniform mat3 u_normalMatrix;
        varying vec3 v_normal;
        varying vec3 v_position;
        varying float v_worldZ;
        varying float v_previewWeight;
        void main() {
            v_normal = normalize(u_normalMatrix * a_normal);
            vec4 pos = u_modelViewMatrix * vec4(a_position, 1.0);
            v_position = pos.xyz;
            v_worldZ = a_position.z;
            v_previewWeight = a_previewWeight;
            gl_Position = u_mvpMatrix * vec4(a_position, 1.0);
        }
    )";

    const char* fPhong = R"(
        #version 120
        varying vec3 v_normal;
        varying vec3 v_position;
        varying float v_worldZ;
        varying float v_previewWeight;
        uniform vec3 u_lightDir;
        uniform vec3 u_ambientColor;
        uniform vec3 u_diffuseColor;
        uniform vec3 u_specularColor;
        uniform float u_shininess;
        uniform float u_opacity;
        uniform int u_useHeightSpectrum;
        uniform int u_hasPreviewWeights;
        uniform float u_minZ;
        uniform float u_maxZ;

        vec3 getSpectralRainbow(float t) {
            t = clamp(t, 0.0, 1.0);
            float r = clamp(1.5 - abs(t * 4.0 - 3.0), 0.0, 1.0);
            float g = clamp(1.5 - abs(t * 4.0 - 2.0), 0.0, 1.0);
            float b = clamp(1.5 - abs(t * 4.0 - 1.0), 0.0, 1.0);
            return vec3(r, g, b);
        }

        void main() {
            vec3 n = normalize(v_normal);
            vec3 l = normalize(u_lightDir);
            vec3 v = normalize(-v_position);
            vec3 h = normalize(l + v);

            // Two-sided diffuse lighting (Front headlight + Soft backfill for undercuts and steep relief walls)
            float nDotL = dot(n, l);
            float diffFront = max(nDotL, 0.0);
            float diffBack = max(-nDotL, 0.0) * 0.42;
            float diff = diffFront + diffBack;

            vec3 baseColor = u_diffuseColor;
            if (u_useHeightSpectrum != 0) {
                float span = max(u_maxZ - u_minZ, 0.001);
                float normZ = (v_worldZ - u_minZ) / span;
                baseColor = getSpectralRainbow(normZ);
            }

            // Blend unapplied live-preview regions with Paste-3D metallic silver-blue shading
            float pw = (u_hasPreviewWeights != 0) ? clamp(v_previewWeight, 0.0, 1.0) : 0.0;
            vec3 effAmbient = u_ambientColor;
            vec3 effDiffuse = baseColor;
            vec3 effSpecular = u_specularColor;
            float effShininess = u_shininess;
            float effOpacity = u_opacity;
            if (pw > 0.001) {
                effAmbient = mix(u_ambientColor, vec3(0.25, 0.30, 0.35), pw);
                effDiffuse = mix(baseColor, vec3(0.70, 0.85, 0.98), pw);
                effSpecular = mix(u_specularColor, vec3(0.85, 0.90, 1.00), pw);
                effShininess = mix(u_shininess, 48.0, pw);
                effOpacity = mix(u_opacity, 0.90, pw);
            }

            // Specular highlight only on front-facing facets
            float spec = pow(max(dot(n, h), 0.0), effShininess) * (diffFront > 0.0 ? 1.0 : 0.0);

            // Minimum luminous ambient base ensures undercuts and lateral angles remain clearly visible
            vec3 ambient = (effAmbient * 0.75) + (effDiffuse * 0.22);
            vec3 color = ambient + (effDiffuse * diff * 0.80) + (effSpecular * spec);
            gl_FragColor = vec4(color, effOpacity);
        }
    )";

    m_phongShader.addShaderFromSourceCode(QOpenGLShader::Vertex, vPhong);
    m_phongShader.addShaderFromSourceCode(QOpenGLShader::Fragment, fPhong);
    m_phongShader.bindAttributeLocation("a_position", 0);
    m_phongShader.bindAttributeLocation("a_normal", 1);
    m_phongShader.bindAttributeLocation("a_previewWeight", 2);
    m_phongShader.link();

    // 2. Flat color / lines shader
    const char* vFlat = R"(
        #version 120
        attribute vec3 a_position;
        uniform mat4 u_mvpMatrix;
        void main() {
            gl_Position = u_mvpMatrix * vec4(a_position, 1.0);
        }
    )";

    const char* fFlat = R"(
        #version 120
        uniform vec4 u_color;
        void main() {
            gl_FragColor = u_color;
        }
    )";

    m_flatShader.addShaderFromSourceCode(QOpenGLShader::Vertex, vFlat);
    m_flatShader.addShaderFromSourceCode(QOpenGLShader::Fragment, fFlat);
    m_flatShader.bindAttributeLocation("a_position", 0);
    m_flatShader.link();
}

void Viewport3D::updateStockGeometry() {
    if (!m_stockVbo.isCreated()) return;

    float x0 = 0.0f;
    float x1 = 0.0f;
    float y0 = 0.0f;
    float y1 = 0.0f;
    float z0 = 0.0f;
    float z1 = 0.0f;

    if (m_simulationBlock && m_simulationBlock->isValid()) {
        x0 = static_cast<float>(m_simulationBlock->originX());
        x1 = static_cast<float>(m_simulationBlock->originX() + m_simulationBlock->physicalWidth());
        y0 = static_cast<float>(m_simulationBlock->originY());
        y1 = static_cast<float>(m_simulationBlock->originY() + m_simulationBlock->physicalHeight());
        z0 = static_cast<float>(std::min(m_simulationBlock->zBottom(), m_simulationBlock->zTop()));
        z1 = static_cast<float>(std::max(m_simulationBlock->zBottom(), m_simulationBlock->zTop()));
    } else {
        const auto bbox = m_stock.physicalBounds();
        x0 = static_cast<float>(bbox.minPoint.x);
        x1 = static_cast<float>(bbox.maxPoint.x);
        y0 = static_cast<float>(bbox.minPoint.y);
        y1 = static_cast<float>(bbox.maxPoint.y);
        if (m_stock.zZero == core::ZZeroPosition::Bottom) {
            z0 = 0.0f;
            z1 = static_cast<float>(std::max(0.1, m_stock.thickness));
        } else {
            z0 = -static_cast<float>(std::max(0.1, m_stock.thickness));
            z1 = 0.0f;
        }
    }

    // 24 vertices (4 per face with explicit normal for crisp shaded block)
    std::vector<VertexPN> vertices = {
        // Top Face (+Z)
        {x0, y0, z1,  0, 0, 1}, {x1, y0, z1,  0, 0, 1}, {x1, y1, z1,  0, 0, 1}, {x0, y1, z1,  0, 0, 1},
        // Bottom Face (-Z)
        {x0, y1, z0,  0, 0, -1}, {x1, y1, z0,  0, 0, -1}, {x1, y0, z0,  0, 0, -1}, {x0, y0, z0,  0, 0, -1},
        // Front Face (-Y)
        {x0, y0, z0,  0, -1, 0}, {x1, y0, z0,  0, -1, 0}, {x1, y0, z1,  0, -1, 0}, {x0, y0, z1,  0, -1, 0},
        // Back Face (+Y)
        {x1, y1, z0,  0, 1, 0}, {x0, y1, z0,  0, 1, 0}, {x0, y1, z1,  0, 1, 0}, {x1, y1, z1,  0, 1, 0},
        // Left Face (-X)
        {x0, y1, z0, -1, 0, 0}, {x0, y0, z0, -1, 0, 0}, {x0, y0, z1, -1, 0, 0}, {x0, y1, z1, -1, 0, 0},
        // Right Face (+X)
        {x1, y0, z0,  1, 0, 0}, {x1, y1, z0,  1, 0, 0}, {x1, y1, z1,  1, 0, 0}, {x1, y0, z1,  1, 0, 0}
    };

    // Solid triangle indices (6 faces * 2 triangles = 36 indices)
    std::vector<uint32_t> indices;
    indices.reserve(36);
    for (uint32_t i = 0; i < 6; ++i) {
        const uint32_t base = i * 4;
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
    }

    // Line indices for wireframe borders (12 edges = 24 indices)
    // 8 unique corners
    std::vector<uint32_t> lineIndices = {
        0, 1,  1, 2,  2, 3,  3, 0,  // Top ring
        7, 6,  6, 5,  5, 4,  4, 7,  // Bottom ring
        0, 7,  1, 6,  2, 5,  3, 4   // Vertical pillars
    };

    m_stockVbo.bind();
    m_stockVbo.allocate(vertices.data(), static_cast<int>(vertices.size() * sizeof(VertexPN)));
    m_stockVbo.release();

    m_stockIbo.bind();
    m_stockIbo.allocate(indices.data(), static_cast<int>(indices.size() * sizeof(uint32_t)));
    m_stockIbo.release();
    m_stockIndexCount = static_cast<int>(indices.size());

    m_stockLineIbo.bind();
    m_stockLineIbo.allocate(lineIndices.data(), static_cast<int>(lineIndices.size() * sizeof(uint32_t)));
    m_stockLineIbo.release();
    m_stockLineIndexCount = static_cast<int>(lineIndices.size());

    m_stockDirty = false;
}

float Viewport3D::modelPlaneZ() const noexcept {
    if (m_stock.zZero == core::ZZeroPosition::Bottom) {
        return static_cast<float>(m_stock.bottomOffset);
    } else {
        return -static_cast<float>(m_stock.topOffset + m_stock.modelThickness);
    }
}

void Viewport3D::updateZeroPlaneGeometry() {
    if (!m_zeroPlaneVbo.isCreated()) return;

    const auto bbox = m_stock.physicalBounds();
    const float x0 = static_cast<float>(bbox.minPoint.x);
    const float x1 = static_cast<float>(bbox.maxPoint.x);
    const float y0 = static_cast<float>(bbox.minPoint.y);
    const float y1 = static_cast<float>(bbox.maxPoint.y);
    const float z = modelPlaneZ();

    std::vector<VertexPN> vertices = {
        {x0, y0, z, 0.0f, 0.0f, 1.0f},
        {x1, y0, z, 0.0f, 0.0f, 1.0f},
        {x1, y1, z, 0.0f, 0.0f, 1.0f},
        {x0, y1, z, 0.0f, 0.0f, 1.0f}
    };

    std::vector<uint32_t> indices = {
        0, 1, 2,
        0, 2, 3
    };

    m_zeroPlaneVbo.bind();
    m_zeroPlaneVbo.allocate(vertices.data(), static_cast<int>(vertices.size() * sizeof(VertexPN)));
    m_zeroPlaneVbo.release();

    m_zeroPlaneIbo.bind();
    m_zeroPlaneIbo.allocate(indices.data(), static_cast<int>(indices.size() * sizeof(uint32_t)));
    m_zeroPlaneIbo.release();
    m_zeroPlaneIndexCount = static_cast<int>(indices.size());

    m_zeroPlaneDirty = false;
}

MeshGeometryBuffers Viewport3D::buildMeshBuffers(
    const relief::HeightfieldMatrix& hf,
    const core::StockMaterial& stock,
    bool showZeroPlane,
    float baseZ,
    const relief::HeightfieldMatrix* baselineHf
) {
    MeshGeometryBuffers out;
    out.zeroPlaneIncluded = showZeroPlane;
    if (hf.empty() || (!showZeroPlane && hf.isZero())) {
        return out;
    }

    const int w = hf.width();
    const int h = hf.height();
    const bool hasBaseline = (baselineHf != nullptr && !baselineHf->empty() &&
                              baselineHf->width() == w && baselineHf->height() == h);
    const auto bbox = stock.physicalBounds();
    const double x0 = bbox.minPoint.x;
    const double y0 = bbox.minPoint.y;
    const double dx = stock.width / (w > 1 ? (w - 1) : 1);
    const double dy = stock.height / (h > 1 ? (h - 1) : 1);

    // Dynamic stride for large heightfields (full 1:1 fidelity for models up to 2000 resolution)
    const int maxDim = std::max(w, h);
    const int step = std::max(1, maxDim / 2000);

    const int subW = (w - 1) / step + 1;
    const int subH = (h - 1) / step + 1;
    const size_t totalGrid = static_cast<size_t>(subW) * static_cast<size_t>(subH);
    const double invDenomX = static_cast<double>(8.0 * dx * step);
    const double invDenomY = static_cast<double>(8.0 * dy * step);
    const float* hfData = hf.data();
    const float* baseData = hasBaseline ? baselineHf->data() : nullptr;

    auto emitVertex = [&](int i, int j, size_t vOutIdx) {
        float relZ = 0.0f;
        out.vertices[vOutIdx] = computeHeightfieldVertexPN(
            hfData, w, h, i, j, step, x0, y0, dx, dy, invDenomX, invDenomY, baseZ, relZ);
        if (hasBaseline) {
            const int gx = std::min(w - 1, i * step);
            const int gy = std::min(h - 1, j * step);
            const float baseRel = baseData[static_cast<size_t>(gy) * w + gx];
            out.previewWeights[vOutIdx] = (std::abs(relZ - baseRel) > 1e-4f) ? 1.0f : 0.0f;
        }
    };

    if (showZeroPlane) {
        out.vertices.resize(totalGrid);
        if (hasBaseline) {
            out.previewWeights.resize(totalGrid, 0.0f);
        }

#if defined(_OPENMP)
#if defined(_MSC_VER)
#pragma omp parallel for schedule(static)
#else
#pragma omp parallel for collapse(2) schedule(static)
#endif
#endif
        for (int j = 0; j < subH; ++j) {
            for (int i = 0; i < subW; ++i) {
                emitVertex(i, j, static_cast<size_t>(j) * subW + i);
            }
        }

        out.indices.reserve(static_cast<size_t>(subW - 1) * static_cast<size_t>(subH - 1) * 6);
        for (int j = 0; j < subH - 1; ++j) {
            const uint32_t row0 = static_cast<uint32_t>(j) * static_cast<uint32_t>(subW);
            const uint32_t row1 = row0 + static_cast<uint32_t>(subW);
            for (int i = 0; i < subW - 1; ++i) {
                const uint32_t v00 = row0 + static_cast<uint32_t>(i);
                const uint32_t v10 = v00 + 1;
                const uint32_t v01 = row1 + static_cast<uint32_t>(i);
                const uint32_t v11 = v01 + 1;
                out.indices.push_back(v00);
                out.indices.push_back(v10);
                out.indices.push_back(v11);
                out.indices.push_back(v00);
                out.indices.push_back(v11);
                out.indices.push_back(v01);
            }
        }
        return out;
    }

    // Compact build: omit flat Z==0 triangles and unreferenced Z==0 vertices (1:1 native fidelity on all relief geometry)
    std::vector<int32_t> remap(totalGrid, -1);

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int j = 0; j < subH; ++j) {
        const int jMin = std::max(0, j - 1);
        const int jMax = std::min(subH - 1, j + 1);
        const size_t rowBase = static_cast<size_t>(j) * subW;
        for (int i = 0; i < subW; ++i) {
            const int iMin = std::max(0, i - 1);
            const int iMax = std::min(subW - 1, i + 1);
            bool active = false;
            for (int nj = jMin; nj <= jMax && !active; ++nj) {
                const int gyN = std::min(h - 1, nj * step);
                const float* rowPtr = hfData + static_cast<size_t>(gyN) * w;
                for (int ni = iMin; ni <= iMax; ++ni) {
                    const int gxN = std::min(w - 1, ni * step);
                    if (std::abs(rowPtr[gxN]) >= 1e-4f) {
                        active = true;
                        break;
                    }
                }
            }
            if (active) {
                remap[rowBase + static_cast<size_t>(i)] = 1;
            }
        }
    }

    uint32_t compactCount = 0;
    for (size_t k = 0; k < totalGrid; ++k) {
        if (remap[k] > 0) {
            remap[k] = static_cast<int32_t>(compactCount++);
        }
    }
    if (compactCount == 0) {
        return out;
    }

    out.vertices.resize(compactCount);
    if (hasBaseline) {
        out.previewWeights.resize(compactCount, 0.0f);
    }

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int j = 0; j < subH; ++j) {
        const size_t rowBase = static_cast<size_t>(j) * subW;
        for (int i = 0; i < subW; ++i) {
            const int32_t dstIdx = remap[rowBase + static_cast<size_t>(i)];
            if (dstIdx >= 0) {
                emitVertex(i, j, static_cast<size_t>(dstIdx));
            }
        }
    }

    out.indices.reserve(static_cast<size_t>(compactCount) * 6);
    for (int j = 0; j < subH - 1; ++j) {
        const int gy0 = std::min(h - 1, j * step);
        const int gy1 = std::min(h - 1, (j + 1) * step);
        const float* r0 = hfData + static_cast<size_t>(gy0) * w;
        const float* r1 = hfData + static_cast<size_t>(gy1) * w;
        const size_t idxRow0 = static_cast<size_t>(j) * subW;
        const size_t idxRow1 = idxRow0 + subW;
        for (int i = 0; i < subW - 1; ++i) {
            const int32_t m00 = remap[idxRow0 + static_cast<size_t>(i)];
            const int32_t m10 = remap[idxRow0 + static_cast<size_t>(i + 1)];
            const int32_t m01 = remap[idxRow1 + static_cast<size_t>(i)];
            const int32_t m11 = remap[idxRow1 + static_cast<size_t>(i + 1)];
            if (m00 < 0 || m10 < 0 || m01 < 0 || m11 < 0) {
                continue;
            }
            const int gx0 = std::min(w - 1, i * step);
            const int gx1 = std::min(w - 1, (i + 1) * step);
            const bool zero00 = (std::abs(r0[gx0]) < 1e-4f);
            const bool zero10 = (std::abs(r0[gx1]) < 1e-4f);
            const bool zero01 = (std::abs(r1[gx0]) < 1e-4f);
            const bool zero11 = (std::abs(r1[gx1]) < 1e-4f);
            if (zero00 && zero10 && zero01 && zero11) {
                continue;
            }

            const uint32_t v00 = static_cast<uint32_t>(m00);
            const uint32_t v10 = static_cast<uint32_t>(m10);
            const uint32_t v01 = static_cast<uint32_t>(m01);
            const uint32_t v11 = static_cast<uint32_t>(m11);

            if (!(zero00 && zero10 && zero11)) {
                out.indices.push_back(v00);
                out.indices.push_back(v10);
                out.indices.push_back(v11);
            }
            if (!(zero00 && zero11 && zero01)) {
                out.indices.push_back(v00);
                out.indices.push_back(v11);
                out.indices.push_back(v01);
            }
        }
    }

    return out;
}

bool Viewport3D::buildPartialVertexRows(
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
) {
    if (hf.empty() || !dirty.valid() || step < 1 || subW <= 0 || subH <= 0) {
        return false;
    }

    const int w = hf.width();
    const int h = hf.height();
    const int iMin = std::max(0, (dirty.xMin / step) - 1);
    const int iMax = std::min(subW - 1, ((dirty.xMax + step - 1) / step) + 1);
    const int jMin = std::max(0, (dirty.yMin / step) - 1);
    const int jMax = std::min(subH - 1, ((dirty.yMax + step - 1) / step) + 1);
    if (iMax < iMin || jMax < jMin) {
        return false;
    }

    outIMin = iMin;
    outJMin = jMin;
    outRowWidth = iMax - iMin + 1;
    outRowCount = jMax - jMin + 1;
    outVertices.resize(static_cast<size_t>(outRowWidth) * static_cast<size_t>(outRowCount));

    const auto bbox = stock.physicalBounds();
    const double x0 = bbox.minPoint.x;
    const double y0 = bbox.minPoint.y;
    const double dx = stock.width / (w > 1 ? (w - 1) : 1);
    const double dy = stock.height / (h > 1 ? (h - 1) : 1);
    const double invDenomX = static_cast<double>(8.0 * dx * step);
    const double invDenomY = static_cast<double>(8.0 * dy * step);
    const float* hfData = hf.data();

#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int r = 0; r < outRowCount; ++r) {
        const int j = jMin + r;
        const size_t dstRow = static_cast<size_t>(r) * static_cast<size_t>(outRowWidth);
        for (int c = 0; c < outRowWidth; ++c) {
            float dummyRelZ = 0.0f;
            outVertices[dstRow + static_cast<size_t>(c)] = computeHeightfieldVertexPN(
                hfData, w, h, iMin + c, j, step, x0, y0, dx, dy, invDenomX, invDenomY, baseZ, dummyRelZ);
        }
    }
    return true;
}

void SculptCoarseMaxGrid::rebuild(const relief::HeightfieldMatrix& hf) {
    if (hf.empty()) {
        blocksX = 0;
        blocksY = 0;
        hfWidth = 0;
        hfHeight = 0;
        maxZ.clear();
        return;
    }
    hfWidth = hf.width();
    hfHeight = hf.height();
    blocksX = (hfWidth + kBlockSize - 1) / kBlockSize;
    blocksY = (hfHeight + kBlockSize - 1) / kBlockSize;
    maxZ.assign(static_cast<size_t>(blocksX) * static_cast<size_t>(blocksY), 0.0f);

    const float* data = hf.data();
#if defined(_OPENMP)
#if defined(_MSC_VER)
#pragma omp parallel for schedule(static)
#else
#pragma omp parallel for collapse(2) schedule(static)
#endif
#endif
    for (int by = 0; by < blocksY; ++by) {
        for (int bx = 0; bx < blocksX; ++bx) {
            const int yStart = by * kBlockSize;
            const int yEnd = std::min(hfHeight, yStart + kBlockSize);
            const int xStart = bx * kBlockSize;
            const int xEnd = std::min(hfWidth, xStart + kBlockSize);
            float localMax = -std::numeric_limits<float>::infinity();
            for (int y = yStart; y < yEnd; ++y) {
                const float* row = data + static_cast<size_t>(y) * hfWidth;
                for (int x = xStart; x < xEnd; ++x) {
                    localMax = std::max(localMax, row[x]);
                }
            }
            maxZ[static_cast<size_t>(by) * blocksX + bx] = std::isfinite(localMax) ? localMax : 0.0f;
        }
    }
}

void SculptCoarseMaxGrid::updateDirty(const relief::HeightfieldMatrix& hf, const relief::SculptDirtyRect& dirty) {
    if (!dirty.valid()) return;
    if (!validFor(hf)) {
        rebuild(hf);
        return;
    }
    const int bx0 = std::clamp(dirty.xMin / kBlockSize, 0, blocksX - 1);
    const int bx1 = std::clamp(dirty.xMax / kBlockSize, 0, blocksX - 1);
    const int by0 = std::clamp(dirty.yMin / kBlockSize, 0, blocksY - 1);
    const int by1 = std::clamp(dirty.yMax / kBlockSize, 0, blocksY - 1);
    const float* data = hf.data();
    for (int by = by0; by <= by1; ++by) {
        const int yStart = by * kBlockSize;
        const int yEnd = std::min(hfHeight, yStart + kBlockSize);
        for (int bx = bx0; bx <= bx1; ++bx) {
            const int xStart = bx * kBlockSize;
            const int xEnd = std::min(hfWidth, xStart + kBlockSize);
            float localMax = -std::numeric_limits<float>::infinity();
            for (int y = yStart; y < yEnd; ++y) {
                const float* row = data + static_cast<size_t>(y) * hfWidth;
                for (int x = xStart; x < xEnd; ++x) {
                    localMax = std::max(localMax, row[x]);
                }
            }
            maxZ[static_cast<size_t>(by) * blocksX + bx] = std::isfinite(localMax) ? localMax : 0.0f;
        }
    }
}

float SculptCoarseMaxGrid::blockMax(int bx, int by) const noexcept {
    if (maxZ.empty() || blocksX <= 0 || blocksY <= 0) return 0.0f;
    const int cx = std::clamp(bx, 0, blocksX - 1);
    const int cy = std::clamp(by, 0, blocksY - 1);
    return maxZ[static_cast<size_t>(cy) * blocksX + cx];
}

void Viewport3D::buildSculptTiles(
    const relief::HeightfieldMatrix& hf,
    int step,
    int subW,
    int subH,
    std::vector<SculptMeshTile>& outTiles,
    int& outTilesX,
    int& outTilesY,
    std::vector<uint32_t>& outCombinedIndices
) {
    outTiles.clear();
    outCombinedIndices.clear();
    if (hf.empty() || subW < 2 || subH < 2 || step < 1) {
        outTilesX = 0;
        outTilesY = 0;
        return;
    }

    constexpr int kQ = SculptMeshTile::kTileQuads;
    outTilesX = (subW - 2) / kQ + 1;
    outTilesY = (subH - 2) / kQ + 1;
    outTiles.resize(static_cast<size_t>(outTilesX) * static_cast<size_t>(outTilesY));

#if defined(_OPENMP)
#if defined(_MSC_VER)
#pragma omp parallel for schedule(static)
#else
#pragma omp parallel for collapse(2) schedule(static)
#endif
#endif
    for (int ty = 0; ty < outTilesY; ++ty) {
        for (int tx = 0; tx < outTilesX; ++tx) {
            auto& tile = outTiles[static_cast<size_t>(ty) * outTilesX + tx];
            tile.tx = tx;
            tile.ty = ty;
            tile.i0 = tx * kQ;
            tile.i1 = std::min(subW - 1, (tx + 1) * kQ);
            tile.j0 = ty * kQ;
            tile.j1 = std::min(subH - 1, (ty + 1) * kQ);
            buildSingleSculptTileIndices(tile, hf, step, subW);
        }
    }

    packActiveSculptTileIndices(outTiles, outCombinedIndices);
}

bool Viewport3D::updateSculptTilesRegion(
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
) {
    if (tiles.empty() || tilesX <= 0 || tilesY <= 0) return false;
    constexpr int kQ = SculptMeshTile::kTileQuads;
    const int txMin = std::clamp((iMin - 1) / kQ, 0, tilesX - 1);
    const int txMax = std::clamp(iMax / kQ, 0, tilesX - 1);
    const int tyMin = std::clamp((jMin - 1) / kQ, 0, tilesY - 1);
    const int tyMax = std::clamp(jMax / kQ, 0, tilesY - 1);

    bool topologyChanged = false;
    std::vector<uint32_t> prevIndices;
    for (int ty = tyMin; ty <= tyMax; ++ty) {
        for (int tx = txMin; tx <= txMax; ++tx) {
            auto& tile = tiles[static_cast<size_t>(ty) * tilesX + tx];
            const bool prevActive = tile.active;
            prevIndices = tile.indices;
            buildSingleSculptTileIndices(tile, hf, step, subW);
            if (prevActive != tile.active || prevIndices != tile.indices) {
                topologyChanged = true;
            }
        }
    }

    if (topologyChanged) {
        packActiveSculptTileIndices(tiles, outCombinedIndices);
    }
    return topologyChanged;
}

void Viewport3D::updateHeightfieldRegion(const relief::HeightfieldMatrix& hf, const relief::SculptDirtyRect& dirty) {
    if (!dirty.valid()) return;

    if (!m_sculptMeshMode || !m_hasHeightfield || m_meshDirty ||
        m_heightfield.empty() || m_heightfield.width() != hf.width() || m_heightfield.height() != hf.height() ||
        m_sculptSubW <= 0 || m_sculptSubH <= 0 || !m_meshVbo.isCreated() || !isValid()) {
        setHeightfield(hf);
        return;
    }

    const int w = hf.width();
    const int h = hf.height();
    const int x0 = std::clamp(dirty.xMin, 0, w - 1);
    const int x1 = std::clamp(dirty.xMax, 0, w - 1);
    const int y0 = std::clamp(dirty.yMin, 0, h - 1);
    const int y1 = std::clamp(dirty.yMax, 0, h - 1);
    if (x1 < x0 || y1 < y0) return;

    for (int y = y0; y <= y1; ++y) {
        const size_t rowOffset = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x0);
        std::copy_n(hf.data() + rowOffset, x1 - x0 + 1, m_heightfield.data() + rowOffset);
    }
    m_sculptCoarseMax.updateDirty(m_heightfield, {x0, y0, x1, y1});

    int iMin = 0;
    int jMin = 0;
    int rowWidth = 0;
    int rowCount = 0;
    std::vector<VertexPN> rowVertices;
    if (!buildPartialVertexRows(
            m_heightfield, m_stock, modelPlaneZ(), {x0, y0, x1, y1},
            m_sculptStep, m_sculptSubW, m_sculptSubH,
            iMin, jMin, rowWidth, rowCount, rowVertices)) {
        return;
    }

    const size_t expectedBytes = static_cast<size_t>(m_sculptSubW) * static_cast<size_t>(m_sculptSubH) * sizeof(VertexPN);
    makeCurrent();
    m_meshVbo.bind();
    if (static_cast<size_t>(m_meshVbo.size()) < expectedBytes) {
        m_meshVbo.release();
        doneCurrent();
        m_meshDirty = true;
        update();
        return;
    }

    const int rowBytes = rowWidth * static_cast<int>(sizeof(VertexPN));
    for (int r = 0; r < rowCount; ++r) {
        const size_t firstVertex = static_cast<size_t>(jMin + r) * static_cast<size_t>(m_sculptSubW) + static_cast<size_t>(iMin);
        const int offsetBytes = static_cast<int>(firstVertex * sizeof(VertexPN));
        m_meshVbo.write(offsetBytes, rowVertices.data() + static_cast<size_t>(r) * static_cast<size_t>(rowWidth), rowBytes);
    }
    m_meshVbo.release();

    std::vector<uint32_t> combinedIndices;
    if (updateSculptTilesRegion(
            m_heightfield, m_sculptStep, m_sculptSubW,
            iMin, iMin + rowWidth - 1, jMin, jMin + rowCount - 1,
            m_sculptTiles, m_sculptTilesX, m_sculptTilesY, combinedIndices)) {
        m_meshIbo.bind();
        m_meshIbo.allocate(combinedIndices.data(), static_cast<int>(combinedIndices.size() * sizeof(uint32_t)));
        m_meshIbo.release();
        m_meshIndexCount = static_cast<int>(combinedIndices.size());
    }

    doneCurrent();
    update();
}

void Viewport3D::updateMeshGeometry() {
    if (!m_hasHeightfield || m_heightfield.empty() || !m_meshVbo.isCreated()) {
        m_meshIndexCount = 0;
        m_sculptSubW = 0;
        m_sculptSubH = 0;
        m_sculptStep = 1;
        m_sculptTiles.clear();
        m_sculptTilesX = 0;
        m_sculptTilesY = 0;
        m_hasPendingMeshBuffers = false;
        m_pendingMeshBuffers = {};
        m_meshDirty = false;
        return;
    }

    if (m_sculptMeshMode) {
        const int w = m_heightfield.width();
        const int h = m_heightfield.height();
        const int maxDim = std::max(w, h);
        m_sculptStep = (m_sculptVisualMaxDim > 0)
            ? std::max(1, (maxDim + m_sculptVisualMaxDim - 1) / m_sculptVisualMaxDim)
            : std::max(1, maxDim / 2000);
        m_sculptSubW = (w - 1) / m_sculptStep + 1;
        m_sculptSubH = (h - 1) / m_sculptStep + 1;

        const auto bbox = m_stock.physicalBounds();
        const double x0 = bbox.minPoint.x;
        const double y0 = bbox.minPoint.y;
        const double dx = m_stock.width / (w > 1 ? (w - 1) : 1);
        const double dy = m_stock.height / (h > 1 ? (h - 1) : 1);
        const double invDenomX = static_cast<double>(8.0 * dx * m_sculptStep);
        const double invDenomY = static_cast<double>(8.0 * dy * m_sculptStep);
        const float baseZ = modelPlaneZ();
        const float* hfData = m_heightfield.data();

        std::vector<VertexPN> vertices(static_cast<size_t>(m_sculptSubW) * static_cast<size_t>(m_sculptSubH));
#if defined(_OPENMP)
#if defined(_MSC_VER)
#pragma omp parallel for schedule(static)
#else
#pragma omp parallel for collapse(2) schedule(static)
#endif
#endif
        for (int j = 0; j < m_sculptSubH; ++j) {
            for (int i = 0; i < m_sculptSubW; ++i) {
                float dummyRelZ = 0.0f;
                vertices[static_cast<size_t>(j) * m_sculptSubW + i] = computeHeightfieldVertexPN(
                    hfData, w, h, i, j, m_sculptStep, x0, y0, dx, dy, invDenomX, invDenomY, baseZ, dummyRelZ);
            }
        }

        std::vector<uint32_t> combinedIndices;
        buildSculptTiles(
            m_heightfield, m_sculptStep, m_sculptSubW, m_sculptSubH,
            m_sculptTiles, m_sculptTilesX, m_sculptTilesY, combinedIndices);

        m_sculptCoarseMax.rebuild(m_heightfield);

        m_meshVbo.bind();
        m_meshVbo.allocate(vertices.data(), static_cast<int>(vertices.size() * sizeof(VertexPN)));
        m_meshVbo.release();
        m_hasMeshPreviewWeights = false;

        m_meshIbo.bind();
        m_meshIbo.allocate(combinedIndices.data(), static_cast<int>(combinedIndices.size() * sizeof(uint32_t)));
        m_meshIbo.release();
        m_meshIndexCount = static_cast<int>(combinedIndices.size());

        m_hasPendingMeshBuffers = false;
        m_pendingMeshBuffers = {};
        m_meshDirty = false;
        return;
    }

    m_sculptSubW = 0;
    m_sculptSubH = 0;
    m_sculptStep = 1;
    m_sculptTiles.clear();
    m_sculptTilesX = 0;
    m_sculptTilesY = 0;

    MeshGeometryBuffers buffers;
    if (m_hasPendingMeshBuffers && m_pendingMeshBuffers.valid()) {
        buffers = std::move(m_pendingMeshBuffers);
    } else {
        buffers = buildMeshBuffers(
            m_heightfield,
            m_stock,
            false,
            modelPlaneZ(),
            m_hasPreviewBaseline ? &m_previewBaselineHeightfield : nullptr);
    }
    m_hasPendingMeshBuffers = false;
    m_pendingMeshBuffers = {};

    m_meshVbo.bind();
    m_meshVbo.allocate(buffers.vertices.data(), static_cast<int>(buffers.vertices.size() * sizeof(VertexPN)));
    m_meshVbo.release();

    if (buffers.previewWeights.size() == buffers.vertices.size() && m_meshPreviewWeightVbo.isCreated()) {
        m_meshPreviewWeightVbo.bind();
        m_meshPreviewWeightVbo.allocate(
            buffers.previewWeights.data(), static_cast<int>(buffers.previewWeights.size() * sizeof(float)));
        m_meshPreviewWeightVbo.release();
        m_hasMeshPreviewWeights = true;
    } else {
        m_hasMeshPreviewWeights = false;
    }

    m_meshIbo.bind();
    m_meshIbo.allocate(buffers.indices.data(), static_cast<int>(buffers.indices.size() * sizeof(uint32_t)));
    m_meshIbo.release();
    m_meshIndexCount = static_cast<int>(buffers.indices.size());

    m_meshDirty = false;
}

void Viewport3D::updatePreviewMeshGeometry() {
    if (!m_previewMeshDirty) return;
    m_previewMeshDirty = false;

    if (m_previewMesh.empty()) {
        m_previewMeshVertexCount = 0;
        return;
    }

    std::vector<VertexPN> vertices;
    vertices.reserve(m_previewMesh.triangles.size() * 3);

    const float baseZ = modelPlaneZ();
    for (const auto& tri : m_previewMesh.triangles) {
        float nx = static_cast<float>(tri.normal.x);
        float ny = static_cast<float>(tri.normal.y);
        float nz = static_cast<float>(tri.normal.z);

        vertices.push_back({static_cast<float>(tri.v0.x), static_cast<float>(tri.v0.y), static_cast<float>(tri.v0.z + baseZ), nx, ny, nz});
        vertices.push_back({static_cast<float>(tri.v1.x), static_cast<float>(tri.v1.y), static_cast<float>(tri.v1.z + baseZ), nx, ny, nz});
        vertices.push_back({static_cast<float>(tri.v2.x), static_cast<float>(tri.v2.y), static_cast<float>(tri.v2.z + baseZ), nx, ny, nz});
    }

    m_previewMeshVertexCount = static_cast<int>(vertices.size());

    if (!m_previewMeshVbo.isCreated()) {
        m_previewMeshVbo.create();
    }
    m_previewMeshVbo.bind();
    m_previewMeshVbo.allocate(vertices.data(), static_cast<int>(vertices.size() * sizeof(VertexPN)));
    m_previewMeshVbo.release();
}

void Viewport3D::updateVectorGeometry() {
    if (!m_vectorVbo.isCreated()) return;

    m_vectorBatches.clear();
    std::vector<QVector3D> allLineVertices;

    const float vectorZ = modelPlaneZ();
    auto addSegment = [&](const core::Point2D& pA, const core::Point2D& pB) {
        allLineVertices.emplace_back(static_cast<float>(pA.x), static_cast<float>(pA.y), vectorZ);
        allLineVertices.emplace_back(static_cast<float>(pB.x), static_cast<float>(pB.y), vectorZ);
    };

    auto addSpan = [&](const core::Node2D& nA, const core::Node2D& nB) {
        if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-9) {
            const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
            const double sweepAngleRad = std::abs(4.0 * std::atan(nA.bulge));
            const double sweepAngleDeg = sweepAngleRad * (180.0 / std::numbers::pi);
            const int numSteps = std::clamp(static_cast<int>(std::ceil(sweepAngleDeg / 3.0)), 16, 64);
            for (const auto& bz : beziers) {
                core::Point2D prev = bz.p0;
                for (int s = 1; s <= numSteps; ++s) {
                    const double t = static_cast<double>(s) / static_cast<double>(numSteps);
                    const double u = 1.0 - t;
                    const core::Point2D curr(
                        u*u*u*bz.p0.x + 3.0*u*u*t*bz.p1.x + 3.0*u*t*t*bz.p2.x + t*t*t*bz.p3.x,
                        u*u*u*bz.p0.y + 3.0*u*u*t*bz.p1.y + 3.0*u*t*t*bz.p2.y + t*t*t*bz.p3.y
                    );
                    addSegment(prev, curr);
                    prev = curr;
                }
            }
        } else if (nA.hasHandleOut || nB.hasHandleIn) {
            const core::Point2D p0 = nA.point;
            const core::Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const core::Point2D p2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            const core::Point2D p3 = nB.point;
            const double chord = std::hypot(p1.x - p0.x, p1.y - p0.y) +
                                 std::hypot(p2.x - p1.x, p2.y - p1.y) +
                                 std::hypot(p3.x - p2.x, p3.y - p2.y);
            const int numSteps = std::clamp(static_cast<int>(std::ceil(chord / 1.0)), 20, 64);
            core::Point2D prev = p0;
            for (int s = 1; s <= numSteps; ++s) {
                const double t = static_cast<double>(s) / static_cast<double>(numSteps);
                const double u = 1.0 - t;
                const core::Point2D curr(
                    u*u*u*p0.x + 3.0*u*u*t*p1.x + 3.0*u*t*t*p2.x + t*t*t*p3.x,
                    u*u*u*p0.y + 3.0*u*u*t*p1.y + 3.0*u*t*t*p2.y + t*t*t*p3.y
                );
                addSegment(prev, curr);
                prev = curr;
            }
        } else {
            addSegment(nA.point, nB.point);
        }
    };

    size_t globalCounter = 0;
    for (const auto& layer : m_vectorLayers) {
        if (!layer.visible) {
            globalCounter += layer.polylines.size();
            continue;
        }

        QColor col(QString::fromStdString(layer.color));
        if (!col.isValid()) {
            col = QColor(250, 255, 217);
        }
        if (col.value() < 60) {
            col = QColor(190, 190, 190);
        }

        const QVector4D batchCol(col.redF(), col.greenF(), col.blueF(), 0.95f);

        for (const auto& poly : layer.polylines) {
            const auto& nodes = poly.nodes();
            if (nodes.size() < 2) {
                globalCounter++;
                continue;
            }

            const int batchStart = static_cast<int>(allLineVertices.size());
            for (size_t i = 1; i < nodes.size(); ++i) {
                addSpan(nodes[i - 1], nodes[i]);
            }
            if (poly.isClosed()) {
                addSpan(nodes.back(), nodes.front());
            }

            const int batchCount = static_cast<int>(allLineVertices.size()) - batchStart;
            if (batchCount > 0) {
                m_vectorBatches.push_back({batchCol, batchStart, batchCount, globalCounter});
            }
            globalCounter++;
        }
    }

    m_vectorVbo.bind();
    m_vectorVbo.allocate(allLineVertices.data(), static_cast<int>(allLineVertices.size() * sizeof(QVector3D)));
    m_vectorVbo.release();
    m_vectorVertexCount = static_cast<int>(allLineVertices.size());

    m_vectorsDirty = false;
}

void Viewport3D::updateToolpathGeometry() {
    if (!m_toolpathVbo.isCreated()) return;

    m_toolpathBatches.clear();
    std::vector<QVector3D> allLineVertices;

    const QVector4D rapidColor(0.0f, 0.20f, 0.85f, 1.0f);         // Royal Blue / Azul Bic (#0033d9)
    const QVector4D plungeColor(1.0f, 0.84f, 0.0f, 1.0f);         // Vibrant Yellow (#ffd600) - vertical plunges
    const QVector4D rampColor(0.0f, 0.85f, 0.45f, 1.0f);          // Emerald Green (#00d973) - inclined/helical ramps
    const QVector4D defaultFeedColor(0.459f, 0.0f, 0.0f, 1.0f);   // Burnt Red (#750000)
    const QVector4D selectedFeedColor(0.780f, 0.0f, 0.0f, 1.0f);  // Selected Highlight Red (#c70000)

    std::vector<QVector3D> rapidLines;
    std::vector<QVector3D> plungeLines;
    std::vector<QVector3D> rampLines;

    struct FeedBucket {
        QVector4D color;
        float lineWidth{2.0f};
        std::vector<QVector3D> lines;
    };
    std::vector<FeedBucket> feedBuckets;

    auto getFeedColorBucket = [&](const QVector4D& color, float lineWidth) -> std::vector<QVector3D>& {
        for (auto& b : feedBuckets) {
            if ((b.color - color).lengthSquared() < 1e-4f && std::abs(b.lineWidth - lineWidth) < 1e-3f) {
                return b.lines;
            }
        }
        feedBuckets.push_back({color, lineWidth, {}});
        return feedBuckets.back().lines;
    };

    for (const auto& tp : m_toolpaths) {
        if (tp.isLegacyReference || !tp.visible3d || tp.points.empty()) continue;

        const bool isSelected = (tp.id == m_selectedToolpathId);
        QVector4D feedColor = isSelected ? selectedFeedColor : defaultFeedColor;
        const float feedLineWidth = 1.0f; // Strictly 1.0 px matching CAD vector standard

        if (!isSelected && !tp.colorHex.empty() && tp.colorHex[0] == '#' && tp.colorHex != "#00e1ff") {
            const QColor qc(QString::fromStdString(tp.colorHex));
            if (qc.isValid()) {
                feedColor = QVector4D(static_cast<float>(qc.redF()),
                                      static_cast<float>(qc.greenF()),
                                      static_cast<float>(qc.blueF()),
                                      1.0f);
            }
        }

        for (size_t i = 1; i < tp.points.size(); ++i) {
            const auto& p0 = tp.points[i - 1];
            const auto& p1 = tp.points[i];

            const QVector3D ptA(static_cast<float>(p0.x), static_cast<float>(p0.y), static_cast<float>(p0.z));
            const QVector3D ptB(static_cast<float>(p1.x), static_cast<float>(p1.y), static_cast<float>(p1.z));

            if (p1.motion == postp::MotionType::Rapid) {
                if (!m_showRapidMoves) continue;
                const float dist = ptA.distanceToPoint(ptB);
                constexpr float dashOn = 2.0f;
                constexpr float dashOff = 1.2f;
                if (dist <= 3.0f) {
                    rapidLines.push_back(ptA);
                    rapidLines.push_back(ptB);
                } else {
                    float curD = 0.0f;
                    while (curD < dist) {
                        const float endD = std::min(dist, curD + dashOn);
                        const QVector3D startDash = ptA + (ptB - ptA) * (curD / dist);
                        const QVector3D endDash = ptA + (ptB - ptA) * (endD / dist);
                        rapidLines.push_back(startDash);
                        rapidLines.push_back(endDash);
                        curD += dashOn + dashOff;
                    }
                }
            } else {
                if (!m_showFeedMoves) continue;

                const float dz = ptB.z() - ptA.z();
                const float dxy = std::hypot(ptB.x() - ptA.x(), ptB.y() - ptA.y());
                const bool isVerticalPlunge = (dz < -0.01f && (dxy < 0.05f || std::abs(dz) > 2.5f * dxy));
                const bool allowRampHighlight =
                    (tp.strategy != cam::ToolpathStrategy::Relief3D &&
                     tp.strategy != cam::ToolpathStrategy::VCarve);
                const bool hasEntryContext =
                    (tp.plungeRate > 1e-3 && p1.feedRate <= tp.plungeRate + 1e-3) ||
                    p0.motion == postp::MotionType::Rapid || p0.z > 0.0;
                const bool isRampMove = !isVerticalPlunge && allowRampHighlight &&
                    (dz < -0.002f && dxy >= 0.05f && std::abs(dz) <= 2.5f * dxy && hasEntryContext);

                auto pushMotionSegment = [&](const QVector3D& a, const QVector3D& b) {
                    if (isVerticalPlunge) {
                        plungeLines.push_back(a);
                        plungeLines.push_back(b);
                    } else if (isRampMove) {
                        rampLines.push_back(a);
                        rampLines.push_back(b);
                    } else {
                        getFeedColorBucket(feedColor, feedLineWidth).push_back(a);
                        getFeedColorBucket(feedColor, feedLineWidth).push_back(b);
                    }
                };

                if (p1.isArc || p1.motion == postp::MotionType::ArcCW || p1.motion == postp::MotionType::ArcCCW) {
                    const double cx = p0.x + p1.i;
                    const double cy = p0.y + p1.j;
                    const double rad = std::hypot(p1.i, p1.j);
                    if (rad < 1e-4) {
                        pushMotionSegment(ptA, ptB);
                    } else {
                        const double startAng = std::atan2(p0.y - cy, p0.x - cx);
                        double endAng = std::atan2(p1.y - cy, p1.x - cx);
                        const bool isCW = (p1.motion == postp::MotionType::ArcCW);
                        if (isCW) {
                            if (endAng >= startAng) endAng -= 2.0 * std::numbers::pi;
                        } else {
                            if (endAng <= startAng) endAng += 2.0 * std::numbers::pi;
                        }
                        const double sweep = std::abs(endAng - startAng);
                        const int steps = std::clamp(static_cast<int>(std::ceil(sweep / (5.0 * (std::numbers::pi / 180.0)))), 8, 36);

                        QVector3D prevPt = ptA;
                        for (int s = 1; s <= steps; ++s) {
                            const double t = static_cast<double>(s) / static_cast<double>(steps);
                            const double ang = startAng + (endAng - startAng) * t;
                            const float x = static_cast<float>(cx + rad * std::cos(ang));
                            const float y = static_cast<float>(cy + rad * std::sin(ang));
                            const float z = ptA.z() + static_cast<float>((p1.z - p0.z) * t);
                            const QVector3D currPt(x, y, z);
                            pushMotionSegment(prevPt, currPt);
                            prevPt = currPt;
                        }
                    }
                } else {
                    pushMotionSegment(ptA, ptB);
                }
            }
        }
    }

    if (!rapidLines.empty()) {
        const int first = static_cast<int>(allLineVertices.size());
        allLineVertices.insert(allLineVertices.end(), rapidLines.begin(), rapidLines.end());
        m_toolpathBatches.push_back({rapidColor, first, static_cast<int>(rapidLines.size()), 1.0f});
    }

    if (!plungeLines.empty()) {
        const int first = static_cast<int>(allLineVertices.size());
        allLineVertices.insert(allLineVertices.end(), plungeLines.begin(), plungeLines.end());
        m_toolpathBatches.push_back({plungeColor, first, static_cast<int>(plungeLines.size()), 1.0f});
    }

    if (!rampLines.empty()) {
        const int first = static_cast<int>(allLineVertices.size());
        allLineVertices.insert(allLineVertices.end(), rampLines.begin(), rampLines.end());
        m_toolpathBatches.push_back({rampColor, first, static_cast<int>(rampLines.size()), 1.25f});
    }

    for (const auto& b : feedBuckets) {
        if (b.lines.empty()) continue;
        const int first = static_cast<int>(allLineVertices.size());
        allLineVertices.insert(allLineVertices.end(), b.lines.begin(), b.lines.end());
        m_toolpathBatches.push_back({b.color, first, static_cast<int>(b.lines.size()), b.lineWidth});
    }

    m_toolpathVertexCount = static_cast<int>(allLineVertices.size());
    m_toolpathVbo.bind();
    m_toolpathVbo.allocate(allLineVertices.data(), static_cast<int>(allLineVertices.size() * sizeof(QVector3D)));
    m_toolpathVbo.release();

    m_toolpathsDirty = false;
}

void Viewport3D::paintGL() {
    if (m_forceWhiteClear) {
        glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
    } else if (m_isLight) {
        glClearColor(0.945f, 0.961f, 0.976f, 1.0f); // #F1F5F9 Studio Light CAD
    } else {
        glClearColor(0.12f, 0.12f, 0.13f, 1.0f); // #1F1F21 Studio Dark CAD
    }
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (m_stockDirty)       updateStockGeometry();
    if (m_zeroPlaneDirty)   updateZeroPlaneGeometry();
    if (m_meshDirty)        updateMeshGeometry();
    if (m_previewMeshDirty) updatePreviewMeshGeometry();
    if (m_simulationDirty)  updateSimulationGeometry();
    if (m_vectorsDirty)     updateVectorGeometry();
    if (m_toolpathsDirty)   updateToolpathGeometry();

    // Compute camera view matrix using quaternion rotation and target offset
    m_viewMatrix.setToIdentity();
    m_viewMatrix.translate(0.0f, 0.0f, -m_distance);
    m_viewMatrix.rotate(m_rotation);
    m_viewMatrix.translate(-m_target);

    const bool isSimActive = (m_showSimulation && m_simulationBlock && m_simMeshIndexCount > 0);

    if (m_showZeroPlane && !isSimActive) {
        renderZeroPlane();
    }

    if (isSimActive) {
        renderSimulationMesh();
        if (m_showActiveCutter) {
            renderActiveCutter();
        }
    } else if (m_hasHeightfield && m_meshIndexCount > 0) {
        renderReliefMesh();
    }

    if (m_previewMeshVertexCount > 0 && !isSimActive) {
        renderPreviewMesh();
    }

    if (m_showStockBlock) {
        renderStockBlock();
    }

    if (m_showToolpaths) {
        renderToolpaths();
    }

    if (m_showVectors) {
        renderVectors();
    }

    if (m_showOriginAxes) {
        renderSceneOrigin();
    }

    if (m_sculptToolActive && m_sculptHoverValid && !isSimActive) {
        renderSculptBrushCursor();
    }
}

void Viewport3D::renderZeroPlane() {
    if (m_zeroPlaneIndexCount <= 0) return;

    const QMatrix4x4 mvp = m_projMatrix * m_viewMatrix;

    QVector3D ambient, diffuse, specular;
    float shininess = 16.0f;
    getMaterialParameters(m_materialPreset, ambient, diffuse, specular, shininess);

    // 1. Shaded Zero Plane plate matching active material styling
    m_phongShader.bind();
    m_phongShader.setUniformValue("u_mvpMatrix", mvp);
    m_phongShader.setUniformValue("u_modelViewMatrix", m_viewMatrix);
    m_phongShader.setUniformValue("u_normalMatrix", m_viewMatrix.normalMatrix());
    m_phongShader.setUniformValue("u_lightDir", QVector3D(0.20f, 0.35f, 0.90f).normalized());
    const bool isSpectrum = (m_materialPreset == MaterialPreset::HeightSpectrum) && m_hasHeightfield;
    m_phongShader.setUniformValue("u_useHeightSpectrum", isSpectrum ? 1 : 0);
    m_phongShader.setUniformValue("u_hasPreviewWeights", 0);
    if (isSpectrum) {
        const float baseZ = modelPlaneZ();
        m_phongShader.setUniformValue("u_minZ", baseZ + m_heightfield.minZ());
        m_phongShader.setUniformValue("u_maxZ", baseZ + m_heightfield.maxZ());
    }
    m_phongShader.setUniformValue("u_ambientColor", ambient);
    m_phongShader.setUniformValue("u_diffuseColor", diffuse);
    m_phongShader.setUniformValue("u_specularColor", specular * 0.70f);
    m_phongShader.setUniformValue("u_shininess", shininess);
    m_phongShader.setUniformValue("u_opacity", 0.98f);

    m_zeroPlaneVbo.bind();
    m_phongShader.enableAttributeArray(0);
    m_phongShader.setAttributeBuffer(0, GL_FLOAT, offsetof(VertexPN, x), 3, sizeof(VertexPN));
    m_phongShader.enableAttributeArray(1);
    m_phongShader.setAttributeBuffer(1, GL_FLOAT, offsetof(VertexPN, nx), 3, sizeof(VertexPN));

    m_zeroPlaneIbo.bind();
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 1.0f);
    glDrawElements(GL_TRIANGLES, m_zeroPlaneIndexCount, GL_UNSIGNED_INT, nullptr);
    glDisable(GL_POLYGON_OFFSET_FILL);
    m_zeroPlaneIbo.release();

    m_phongShader.disableAttributeArray(0);
    m_phongShader.disableAttributeArray(1);
    m_zeroPlaneVbo.release();
    m_phongShader.release();
}

void Viewport3D::renderStockBlock() {
    const QMatrix4x4 mvp = m_projMatrix * m_viewMatrix;

    // 1. Render semi-transparent solid block (subtle ghost box ~15% alpha)
    glDepthMask(GL_FALSE);
    m_phongShader.bind();
    m_phongShader.setUniformValue("u_mvpMatrix", mvp);
    m_phongShader.setUniformValue("u_modelViewMatrix", m_viewMatrix);
    m_phongShader.setUniformValue("u_normalMatrix", m_viewMatrix.normalMatrix());
    m_phongShader.setUniformValue("u_lightDir", QVector3D(0.20f, 0.35f, 0.90f).normalized());
    m_phongShader.setUniformValue("u_useHeightSpectrum", 0);
    m_phongShader.setUniformValue("u_hasPreviewWeights", 0);
    m_phongShader.setUniformValue("u_ambientColor", QVector3D(0.18f, 0.16f, 0.14f));
    m_phongShader.setUniformValue("u_diffuseColor", QVector3D(0.42f, 0.38f, 0.32f));
    m_phongShader.setUniformValue("u_specularColor", QVector3D(0.1f, 0.1f, 0.1f));
    m_phongShader.setUniformValue("u_shininess", 16.0f);
    m_phongShader.setUniformValue("u_opacity", 0.15f);

    m_stockVbo.bind();
    m_phongShader.enableAttributeArray(0);
    m_phongShader.setAttributeBuffer(0, GL_FLOAT, offsetof(VertexPN, x), 3, sizeof(VertexPN));
    m_phongShader.enableAttributeArray(1);
    m_phongShader.setAttributeBuffer(1, GL_FLOAT, offsetof(VertexPN, nx), 3, sizeof(VertexPN));

    m_stockIbo.bind();
    glDrawElements(GL_TRIANGLES, m_stockIndexCount, GL_UNSIGNED_INT, nullptr);
    m_stockIbo.release();

    m_phongShader.disableAttributeArray(0);
    m_phongShader.disableAttributeArray(1);
    m_stockVbo.release();
    m_phongShader.release();
    glDepthMask(GL_TRUE);

    // 2. Render wireframe edges (subtle amber gold edge lines)
    m_flatShader.bind();
    m_flatShader.setUniformValue("u_mvpMatrix", mvp);
    m_flatShader.setUniformValue("u_color", QVector4D(0.85f, 0.72f, 0.35f, 0.85f));

    m_stockVbo.bind();
    m_flatShader.enableAttributeArray(0);
    m_flatShader.setAttributeBuffer(0, GL_FLOAT, offsetof(VertexPN, x), 3, sizeof(VertexPN));

    m_stockLineIbo.bind();
    glLineWidth(1.5f);
    glDrawElements(GL_LINES, m_stockLineIndexCount, GL_UNSIGNED_INT, nullptr);
    glLineWidth(1.0f);
    m_stockLineIbo.release();

    m_flatShader.disableAttributeArray(0);
    m_stockVbo.release();
    m_flatShader.release();
}

void Viewport3D::renderReliefMesh() {
    const QMatrix4x4 mvp = m_projMatrix * m_viewMatrix;

    QVector3D ambient, diffuse, specular;
    float shininess = 32.0f;
    getMaterialParameters(m_materialPreset, ambient, diffuse, specular, shininess);

    m_phongShader.bind();
    m_phongShader.setUniformValue("u_mvpMatrix", mvp);
    m_phongShader.setUniformValue("u_modelViewMatrix", m_viewMatrix);
    m_phongShader.setUniformValue("u_normalMatrix", m_viewMatrix.normalMatrix());
    m_phongShader.setUniformValue("u_lightDir", QVector3D(0.20f, 0.35f, 0.90f).normalized());
    m_phongShader.setUniformValue("u_opacity", 1.0f);
    m_phongShader.setUniformValue("u_ambientColor", ambient);
    m_phongShader.setUniformValue("u_diffuseColor", diffuse);
    m_phongShader.setUniformValue("u_specularColor", specular);
    m_phongShader.setUniformValue("u_shininess", shininess);

    const bool isSpectrum = (m_materialPreset == MaterialPreset::HeightSpectrum);
    const float baseZ = modelPlaneZ();
    m_phongShader.setUniformValue("u_useHeightSpectrum", isSpectrum ? 1 : 0);
    m_phongShader.setUniformValue("u_hasPreviewWeights", (m_hasMeshPreviewWeights && m_meshPreviewWeightVbo.isCreated()) ? 1 : 0);
    m_phongShader.setUniformValue("u_minZ", baseZ + m_heightfield.minZ());
    m_phongShader.setUniformValue("u_maxZ", baseZ + m_heightfield.maxZ());

    m_meshVbo.bind();
    m_phongShader.enableAttributeArray(0);
    m_phongShader.setAttributeBuffer(0, GL_FLOAT, offsetof(VertexPN, x), 3, sizeof(VertexPN));
    m_phongShader.enableAttributeArray(1);
    m_phongShader.setAttributeBuffer(1, GL_FLOAT, offsetof(VertexPN, nx), 3, sizeof(VertexPN));
    m_meshVbo.release();

    if (m_hasMeshPreviewWeights && m_meshPreviewWeightVbo.isCreated()) {
        m_meshPreviewWeightVbo.bind();
        m_phongShader.enableAttributeArray(2);
        m_phongShader.setAttributeBuffer(2, GL_FLOAT, 0, 1, sizeof(float));
        m_meshPreviewWeightVbo.release();
    } else {
        m_phongShader.disableAttributeArray(2);
        glVertexAttrib1f(2, 0.0f);
    }

    m_meshIbo.bind();
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glDrawElements(GL_TRIANGLES, m_meshIndexCount, GL_UNSIGNED_INT, nullptr);
    glDisable(GL_CULL_FACE);
    m_meshIbo.release();

    m_phongShader.disableAttributeArray(0);
    m_phongShader.disableAttributeArray(1);
    m_phongShader.disableAttributeArray(2);
    glVertexAttrib1f(2, 0.0f);
    m_phongShader.release();
}

void Viewport3D::renderPreviewMesh() {
    if (m_previewMeshVertexCount <= 0 || !m_phongShader.isLinked()) return;

    const QMatrix4x4 mvp = m_projMatrix * m_viewMatrix;

    // Subtle highlighted metallic shading for floating 3D preview model
    const QVector3D ambient(0.25f, 0.30f, 0.35f);
    const QVector3D diffuse(0.70f, 0.85f, 0.98f);
    const QVector3D specular(0.85f, 0.90f, 1.00f);
    const float shininess = 48.0f;

    m_phongShader.bind();
    m_phongShader.setUniformValue("u_mvpMatrix", mvp);
    m_phongShader.setUniformValue("u_modelViewMatrix", m_viewMatrix);
    m_phongShader.setUniformValue("u_normalMatrix", m_viewMatrix.normalMatrix());
    m_phongShader.setUniformValue("u_lightDir", QVector3D(0.20f, 0.35f, 0.90f).normalized());
    m_phongShader.setUniformValue("u_useHeightSpectrum", 0);
    m_phongShader.setUniformValue("u_hasPreviewWeights", 0);
    m_phongShader.setUniformValue("u_minZ", 0.0f);
    m_phongShader.setUniformValue("u_maxZ", 1.0f);
    m_phongShader.setUniformValue("u_opacity", 0.90f);
    m_phongShader.setUniformValue("u_ambientColor", ambient);
    m_phongShader.setUniformValue("u_diffuseColor", diffuse);
    m_phongShader.setUniformValue("u_specularColor", specular);
    m_phongShader.setUniformValue("u_shininess", shininess);

    m_previewMeshVbo.bind();
    m_phongShader.enableAttributeArray(0);
    m_phongShader.setAttributeBuffer(0, GL_FLOAT, offsetof(VertexPN, x), 3, sizeof(VertexPN));
    m_phongShader.enableAttributeArray(1);
    m_phongShader.setAttributeBuffer(1, GL_FLOAT, offsetof(VertexPN, nx), 3, sizeof(VertexPN));

    glDrawArrays(GL_TRIANGLES, 0, m_previewMeshVertexCount);

    m_phongShader.disableAttributeArray(0);
    m_phongShader.disableAttributeArray(1);
    m_previewMeshVbo.release();
    m_phongShader.release();
}

void Viewport3D::renderSceneOrigin() {
    // Disable depth test so Origin Tripod (0,0,0) is Always on Top
    glDisable(GL_DEPTH_TEST);

    const QMatrix4x4 mvp = m_projMatrix * m_viewMatrix;
    m_flatShader.bind();
    m_flatShader.setUniformValue("u_mvpMatrix", mvp);

    // Screen-space constant length for origin tripod (Canonical 3D CAD/CAM style)
    const float axisLen = std::max(1.0f, m_distance * 0.018f);
    const float arrowLen = axisLen * 0.28f;
    const float arrowRad = axisLen * 0.08f;

    glLineWidth(2.5f);

    // X Axis (Red)
    const auto xVerts = generateAxisWithArrow(0, axisLen, arrowLen, arrowRad);
    m_flatShader.setUniformValue("u_color", QVector4D(0.95f, 0.2f, 0.2f, 1.0f));
    m_flatShader.setAttributeArray(0, xVerts.data());
    m_flatShader.enableAttributeArray(0);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(xVerts.size()));

    // Y Axis (Green)
    const auto yVerts = generateAxisWithArrow(1, axisLen, arrowLen, arrowRad);
    m_flatShader.setUniformValue("u_color", QVector4D(0.2f, 0.9f, 0.2f, 1.0f));
    m_flatShader.setAttributeArray(0, yVerts.data());
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(yVerts.size()));

    // Z Axis (Blue)
    const auto zVerts = generateAxisWithArrow(2, axisLen, arrowLen, arrowRad);
    m_flatShader.setUniformValue("u_color", QVector4D(0.25f, 0.55f, 0.95f, 1.0f));
    m_flatShader.setAttributeArray(0, zVerts.data());
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(zVerts.size()));

    glLineWidth(1.0f);
    m_flatShader.disableAttributeArray(0);
    m_flatShader.release();

    glEnable(GL_DEPTH_TEST);
}

void Viewport3D::renderVectors() {
    if (m_vectorVertexCount <= 0 || m_vectorBatches.empty()) return;

    // Render vectors on the Zero Plane in foreground (always on top), for clean 2D/3D CAD readability
    glDisable(GL_DEPTH_TEST);

    m_flatShader.bind();
    m_flatShader.setUniformValue("u_mvpMatrix", m_projMatrix * m_viewMatrix);

    m_vectorVbo.bind();
    m_flatShader.enableAttributeArray(0);
    m_flatShader.setAttributeBuffer(0, GL_FLOAT, 0, 3, sizeof(QVector3D));

    // Pass 1: Normal unselected vectors (width 2.0)
    glLineWidth(2.0f);
    for (const auto& batch : m_vectorBatches) {
        const bool isSel = std::find(m_selectedVectorIndices.begin(), m_selectedVectorIndices.end(), batch.globalPolyIndex) != m_selectedVectorIndices.end();
        if (!isSel) {
            m_flatShader.setUniformValue("u_color", batch.color);
            glDrawArrays(GL_LINES, batch.first, batch.count);
        }
    }

    // Pass 2: Selected vectors in vibrant magenta (width 3.5)
    glLineWidth(3.5f);
    const QVector4D selColor(1.0f, 0.15f, 0.85f, 1.0f); // Selection magenta
    for (const auto& batch : m_vectorBatches) {
        const bool isSel = std::find(m_selectedVectorIndices.begin(), m_selectedVectorIndices.end(), batch.globalPolyIndex) != m_selectedVectorIndices.end();
        if (isSel) {
            m_flatShader.setUniformValue("u_color", selColor);
            glDrawArrays(GL_LINES, batch.first, batch.count);
        }
    }
    glLineWidth(1.0f);

    m_flatShader.disableAttributeArray(0);
    m_vectorVbo.release();
    m_flatShader.release();

    glEnable(GL_DEPTH_TEST);
}

void Viewport3D::renderToolpaths() {
    if (m_toolpathVertexCount <= 0 || m_toolpathBatches.empty()) return;

    // Render toolpaths in foreground (overlay on top of 3D relief, for clean CAD/CAM clarity)
    glDisable(GL_DEPTH_TEST);

    m_flatShader.bind();
    m_flatShader.setUniformValue("u_mvpMatrix", m_projMatrix * m_viewMatrix);

    m_toolpathVbo.bind();
    m_flatShader.enableAttributeArray(0);
    m_flatShader.setAttributeBuffer(0, GL_FLOAT, 0, 3, sizeof(QVector3D));

    for (const auto& batch : m_toolpathBatches) {
        if (batch.count <= 0) continue;
        glLineWidth(batch.lineWidth);
        m_flatShader.setUniformValue("u_color", batch.color);
        glDrawArrays(GL_LINES, batch.first, batch.count);
    }

    glLineWidth(1.0f);
    m_flatShader.disableAttributeArray(0);
    m_toolpathVbo.release();
    m_flatShader.release();

    glEnable(GL_DEPTH_TEST);
}

void Viewport3D::setSculptToolActive(bool active) {
    if (m_sculptToolActive == active) return;
    m_sculptToolActive = active;
    m_sculptHoverValid = false;
    if (!active && m_mouseAction == MouseAction::Sculpt) {
        m_mouseAction = MouseAction::None;
        emit sculptStrokeEnded();
    }
    setCursor(active ? Qt::CrossCursor : Qt::ArrowCursor);
    update();
}

void Viewport3D::setSculptBrushVisual(double radiusMm, double innerFalloffRatio) {
    m_sculptBrushRadius = std::max(0.2, radiusMm);
    m_sculptFalloffRatio = std::clamp(innerFalloffRatio, 0.05, 0.98);
    if (m_sculptToolActive) {
        update();
    }
}

void Viewport3D::renderSculptBrushCursor() {
    if (!m_sculptToolActive || !m_sculptHoverValid || !m_sculptCursorVbo.isCreated() || !m_flatShader.isLinked()) {
        return;
    }

    const auto bbox = m_stock.physicalBounds();
    const double x0 = bbox.minPoint.x;
    const double x1 = bbox.maxPoint.x;
    const double y0 = bbox.minPoint.y;
    const double y1 = bbox.maxPoint.y;
    const float baseZ = modelPlaneZ();
    const float zBias = 0.25f;

    auto samplePoint = [&](double wx, double wy) -> QVector3D {
        const double cx = std::clamp(wx, x0, x1);
        const double cy = std::clamp(wy, y0, y1);
        const float z = sampleReliefMeshZ(m_heightfield, m_stock, baseZ, cx, cy) + zBias;
        return QVector3D(static_cast<float>(cx), static_cast<float>(cy), z);
    };

    const double cx = static_cast<double>(m_sculptHoverWorldPt.x());
    const double cy = static_cast<double>(m_sculptHoverWorldPt.y());
    const double rOuter = std::max(0.2, m_sculptBrushRadius);
    const double rInner = std::max(0.1, rOuter * m_sculptFalloffRatio);

    std::vector<QVector3D> verts;
    constexpr int kOuterSegs = 64;
    constexpr int kInnerSegs = 48;
    verts.reserve(kOuterSegs * 2 + kInnerSegs + 4);

    auto appendRing = [&](double r, int segs, bool dashed) {
        for (int i = 0; i < segs; ++i) {
            if (dashed && (i % 2 != 0)) continue;
            const double a0 = (2.0 * std::numbers::pi * i) / segs;
            const double a1 = (2.0 * std::numbers::pi * (i + 1)) / segs;
            const double p0x = cx + r * std::cos(a0);
            const double p0y = cy + r * std::sin(a0);
            const double p1x = cx + r * std::cos(a1);
            const double p1y = cy + r * std::sin(a1);
            if ((p0x < x0 && p1x < x0) || (p0x > x1 && p1x > x1) ||
                (p0y < y0 && p1y < y0) || (p0y > y1 && p1y > y1)) {
                continue;
            }
            verts.push_back(samplePoint(p0x, p0y));
            verts.push_back(samplePoint(p1x, p1y));
        }
    };

    appendRing(rOuter, kOuterSegs, false);
    const int outerCount = static_cast<int>(verts.size());

    appendRing(rInner, kInnerSegs, true);
    const int innerCount = static_cast<int>(verts.size()) - outerCount;

    const double crossR = std::min(1.5, rOuter * 0.2);
    verts.push_back(samplePoint(cx - crossR, cy));
    verts.push_back(samplePoint(cx + crossR, cy));
    verts.push_back(samplePoint(cx, cy - crossR));
    verts.push_back(samplePoint(cx, cy + crossR));
    const int crossCount = static_cast<int>(verts.size()) - outerCount - innerCount;

    if (verts.empty()) return;

    m_sculptCursorVbo.bind();
    m_sculptCursorVbo.allocate(verts.data(), static_cast<int>(verts.size() * sizeof(QVector3D)));

    m_flatShader.bind();
    m_flatShader.setUniformValue("u_mvpMatrix", m_projMatrix * m_viewMatrix);
    m_flatShader.enableAttributeArray(0);
    m_flatShader.setAttributeBuffer(0, GL_FLOAT, 0, 3, sizeof(QVector3D));

    if (outerCount > 0) {
        glLineWidth(2.0f);
        m_flatShader.setUniformValue("u_color", QVector4D(0.851f, 0.467f, 0.141f, 0.96f)); // #D97724
        glDrawArrays(GL_LINES, 0, outerCount);
    }
    if (innerCount > 0) {
        glLineWidth(1.4f);
        m_flatShader.setUniformValue("u_color", QVector4D(0.220f, 0.741f, 0.973f, 0.90f)); // #38BDF8
        glDrawArrays(GL_LINES, outerCount, innerCount);
    }
    if (crossCount > 0) {
        glLineWidth(1.5f);
        m_flatShader.setUniformValue("u_color", QVector4D(0.851f, 0.467f, 0.141f, 0.96f));
        glDrawArrays(GL_LINES, outerCount + innerCount, crossCount);
    }

    glLineWidth(1.0f);
    m_flatShader.disableAttributeArray(0);
    m_sculptCursorVbo.release();
    m_flatShader.release();
}

void Viewport3D::mousePressEvent(QMouseEvent* event) {
    m_lastMousePos = event->pos();

    // 0. Delete Waste Material Tool (Orange Bucket)
    if (m_deleteWasteToolActive && event->button() == Qt::LeftButton) {
        QVector3D hitPt;
        const float planeZ = (m_simulationBlock && m_simulationBlock->isValid())
            ? static_cast<float>(m_simulationBlock->zTop())
            : 0.0f;
        if (raycastPlaneZ(event->pos(), planeZ, hitPt)) {
            emit wasteMaterialClicked(static_cast<double>(hitPt.x()), static_cast<double>(hitPt.y()));
            event->accept();
            return;
        }
    }

    // 1. Interactive 3D Sculpting Mode (LMB = Sculpt, MMB or Alt+LMB = Orbit, RMB = Pan)
    if (m_sculptToolActive) {
        if (event->button() == Qt::MiddleButton ||
            (event->button() == Qt::LeftButton && (event->modifiers() & Qt::AltModifier))) {
            m_mouseAction = MouseAction::Orbit;
            return;
        }
        if (event->button() == Qt::RightButton) {
            m_mouseAction = MouseAction::Pan;
            return;
        }
        if (event->button() == Qt::LeftButton) {
            m_mouseAction = MouseAction::Sculpt;
            m_sculptMovedSincePress = false;
            m_sculptStrokeTimer.restart();
            QVector3D hitPt;
            if (raycastReliefSurface(event->pos(), hitPt)) {
                m_sculptHoverValid = true;
                m_sculptHoverWorldPt = hitPt;
                emit sculptStrokeStarted(static_cast<double>(hitPt.x()), static_cast<double>(hitPt.y()));
            } else {
                m_sculptHoverValid = false;
            }
            update();
            event->accept();
            return;
        }
        m_mouseAction = MouseAction::None;
        return;
    }

    // 2. Camera Navigation (Orbit / Pan)
    if (event->button() == Qt::MiddleButton ||
        (event->button() == Qt::LeftButton && !(event->modifiers() & Qt::ShiftModifier))) {
        m_mouseAction = MouseAction::Orbit;
    } else if (event->button() == Qt::RightButton ||
               (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ShiftModifier))) {
        m_mouseAction = MouseAction::Pan;
    } else {
        m_mouseAction = MouseAction::None;
    }
}

void Viewport3D::mouseMoveEvent(QMouseEvent* event) {
    const int dx = event->pos().x() - m_lastMousePos.x();
    const int dy = event->pos().y() - m_lastMousePos.y();
    m_lastMousePos = event->pos();

    if (m_sculptToolActive && m_mouseAction == MouseAction::Sculpt) {
        m_sculptMovedSincePress = true;
        if (m_sculptStrokeTimer.isValid() && m_sculptStrokeTimer.elapsed() < 16) {
            return;
        }
        m_sculptStrokeTimer.restart();
        QVector3D hitPt;
        if (raycastReliefSurface(event->pos(), hitPt)) {
            m_sculptHoverValid = true;
            m_sculptHoverWorldPt = hitPt;
            emit sculptStrokeMoved(static_cast<double>(hitPt.x()), static_cast<double>(hitPt.y()));
        } else {
            m_sculptHoverValid = false;
        }
        update();
        return;
    }

    if (m_mouseAction == MouseAction::Orbit) {
        const float sensitivity = 0.45f;
        const QQuaternion rotY = QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 1.0f, 0.0f), static_cast<float>(dx) * sensitivity);
        const QQuaternion rotX = QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), static_cast<float>(dy) * sensitivity);
        m_rotation = rotX * rotY * m_rotation;
        m_rotation.normalize();

        if (m_viewCube) {
            m_viewCube->setCameraRotation(m_rotation);
        }

        update();
        emit cameraChanged();
    } else if (m_mouseAction == MouseAction::Pan) {
        const QVector3D right = m_rotation.inverted().rotatedVector(QVector3D(1.0f, 0.0f, 0.0f));
        const QVector3D up = m_rotation.inverted().rotatedVector(QVector3D(0.0f, 1.0f, 0.0f));

        const float panSpeed = (m_distance * 0.56f) / static_cast<float>(height() > 0 ? height() : 1);
        m_target += (-right * static_cast<float>(dx) + up * static_cast<float>(dy)) * panSpeed;

        update();
        emit cameraChanged();
    } else if (m_sculptToolActive && m_mouseAction == MouseAction::None) {
        if (m_sculptHoverTimer.isValid() && m_sculptHoverTimer.elapsed() < 16) {
            return;
        }
        m_sculptHoverTimer.restart();
        QVector3D hitPt;
        m_sculptHoverValid = raycastReliefSurface(event->pos(), hitPt);
        if (m_sculptHoverValid) {
            m_sculptHoverWorldPt = hitPt;
        }
        update();
    }
}

void Viewport3D::mouseReleaseEvent(QMouseEvent* event) {
    if (m_mouseAction == MouseAction::Sculpt) {
        m_mouseAction = MouseAction::None;
        if (m_sculptMovedSincePress && event) {
            QVector3D hitPt;
            if (raycastReliefSurface(event->pos(), hitPt)) {
                m_sculptHoverValid = true;
                m_sculptHoverWorldPt = hitPt;
                emit sculptStrokeMoved(static_cast<double>(hitPt.x()), static_cast<double>(hitPt.y()));
            }
        }
        m_sculptMovedSincePress = false;
        emit sculptStrokeEnded();
        update();
        return;
    }
    m_mouseAction = MouseAction::None;
}

void Viewport3D::leaveEvent(QEvent* event) {
    if (m_sculptHoverValid) {
        m_sculptHoverValid = false;
        update();
    }
    QOpenGLWidget::leaveEvent(event);
}

void Viewport3D::wheelEvent(QWheelEvent* event) {
    if (m_sculptToolActive && (event->modifiers() & Qt::ShiftModifier)) {
        const int delta = event->angleDelta().y();
        if (delta != 0) {
            emit sculptBrushRadiusDeltaRequested(delta > 0 ? 1 : -1);
            event->accept();
            return;
        }
    }

    const float numDegrees = static_cast<float>(event->angleDelta().y()) / 8.0f;
    const float zoomFactor = (numDegrees > 0.0f) ? 0.88f : 1.136f;

    m_distance = std::clamp(m_distance * zoomFactor, 2.0f, 40000.0f);
    if (m_isOrthographic) {
        updateProjectionMatrix();
    }

    update();
    emit cameraChanged();
}

bool Viewport3D::event(QEvent* event) {
    if (event && event->type() == QEvent::ShortcutOverride) {
        auto* ke = static_cast<QKeyEvent*>(event);
        const auto& settings = core::AppSettings::instance();
        const int key = ke->key();
        const Qt::KeyboardModifiers mods = ke->modifiers();
        const bool hasCmdMod = (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != Qt::NoModifier;

        if (m_sculptToolActive &&
            (settings.matchesShortcutId(QStringLiteral("sculpt.radiusDown"), key, mods) ||
             settings.matchesShortcutId(QStringLiteral("sculpt.radiusUp"), key, mods))) {
            ke->accept();
            return true;
        }
        if (settings.matchesShortcutId(QStringLiteral("view.fit"), key, mods)) {
            ke->accept();
            return true;
        }
        if (!hasCmdMod && key >= Qt::Key_0 && key <= Qt::Key_9) {
            ke->accept();
            return true;
        }
    }
    return QOpenGLWidget::event(event);
}

void Viewport3D::keyPressEvent(QKeyEvent* event) {
    const auto& settings = core::AppSettings::instance();
    if (m_sculptToolActive) {
        if (settings.matchesShortcutId(QStringLiteral("sculpt.radiusDown"), event->key(), event->modifiers())) {
            emit sculptBrushRadiusDeltaRequested(-1);
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("sculpt.radiusUp"), event->key(), event->modifiers())) {
            emit sculptBrushRadiusDeltaRequested(1);
            event->accept();
            return;
        }
    }
    if (event->key() == Qt::Key_Escape) {
        if (!m_selectedVectorIndices.empty()) {
            clearVectorSelection();
        }
        emit escapePressed();
        event->accept();
        return;
    }
    if (settings.matchesShortcutId(QStringLiteral("view.fit"), event->key(), event->modifiers())) {
        fitToView();
        event->accept();
        return;
    }

    const int key = event->key();
    const bool isKeypad = (event->modifiers() & Qt::KeypadModifier);

    // Physical Keypad when NumLock is off
    if (isKeypad) {
        switch (key) {
            case Qt::Key_Home: // NumPad 7
                viewIsometricBackLeft();
                event->accept();
                return;
            case Qt::Key_Up: // NumPad 8
                viewTop();
                event->accept();
                return;
            case Qt::Key_PageUp: // NumPad 9
                viewIsometricBackRight();
                event->accept();
                return;
            case Qt::Key_Left: // NumPad 4
                viewLeft();
                event->accept();
                return;
            case Qt::Key_Clear: // NumPad 5
                viewFront();
                event->accept();
                return;
            case Qt::Key_Right: // NumPad 6
                viewRight();
                event->accept();
                return;
            case Qt::Key_End: // NumPad 1
                viewIsometricFrontLeft();
                event->accept();
                return;
            case Qt::Key_Down: // NumPad 2
                viewBottom();
                event->accept();
                return;
            case Qt::Key_PageDown: // NumPad 3
                viewIsometricFrontRight();
                event->accept();
                return;
            case Qt::Key_Insert: // NumPad 0
                viewBack();
                event->accept();
                return;
            default:
                break;
        }
    }

    // Number keys 0..9 (NumPad with NumLock on or top-row / Ctrl+number)
    switch (key) {
        case Qt::Key_8:
            viewTop();
            event->accept();
            return;
        case Qt::Key_2:
            viewBottom();
            event->accept();
            return;
        case Qt::Key_4:
            viewLeft();
            event->accept();
            return;
        case Qt::Key_6:
            viewRight();
            event->accept();
            return;
        case Qt::Key_5:
            viewFront();
            event->accept();
            return;
        case Qt::Key_0:
            viewBack();
            event->accept();
            return;
        case Qt::Key_1:
            viewIsometricFrontLeft();
            event->accept();
            return;
        case Qt::Key_3:
            viewIsometricFrontRight();
            event->accept();
            return;
        case Qt::Key_7:
            viewIsometricBackLeft();
            event->accept();
            return;
        case Qt::Key_9:
            viewIsometricBackRight();
            event->accept();
            return;
        default:
            break;
    }

    QOpenGLWidget::keyPressEvent(event);
}

void Viewport3D::setSimulationBlock(const cam::SimulationBlock* block) {
    m_simulationBlock = block;
    m_stockDirty = true;
    m_simulationDirty = true;
    m_simBuffersInitialized = false;
    m_simLastW = 0;
    m_simLastH = 0;
    m_simSubW = 0;
    m_simSubH = 0;
    m_simTiles.clear();
    m_simSubZ.clear();
    update();
}

void Viewport3D::setShowSimulation(bool show) {
    if (m_showSimulation != show) {
        m_showSimulation = show;
        m_simulationDirty = true;
        update();
    }
}

namespace {

VertexPN computeSimulationVertexPN(
    const relief::HeightfieldMatrix& matrix,
    int w,
    int h,
    int i,
    int j,
    int step,
    double x0,
    double y0,
    double dx,
    double dy,
    float& outZ
) noexcept {
    const int gx = std::min(w - 1, i * step);
    const int gy = std::min(h - 1, j * step);

    float zVal = matrix.get(gx, gy);
    if (step > 1) {
        for (int py = 0; py < step && (gy + py) < h; ++py) {
            for (int px = 0; px < step && (gx + px) < w; ++px) {
                zVal = std::min(zVal, matrix.get(gx + px, gy + py));
            }
        }
    }
    outZ = zVal;

    const float worldX = static_cast<float>(x0 + (gx + 0.5) * dx);
    const float worldY = static_cast<float>(y0 + (gy + 0.5) * dy);

    const int xL = std::max(0, gx - step);
    const int xR = std::min(w - 1, gx + step);
    const int yD = std::max(0, gy - step);
    const int yU = std::min(h - 1, gy + step);

    const float zL  = matrix.get(xL, gy);
    const float zR  = matrix.get(xR, gy);
    const float zD  = matrix.get(gx, yD);
    const float zU  = matrix.get(gx, yU);
    const float zTL = matrix.get(xL, yU);
    const float zTR = matrix.get(xR, yU);
    const float zBL = matrix.get(xL, yD);
    const float zBR = matrix.get(xR, yD);

    const float dzdx = ((zTR + 2.0f * zR + zBR) - (zTL + 2.0f * zL + zBL)) / static_cast<float>(8.0 * dx * step);
    const float dzdy = ((zTL + 2.0f * zU + zTR) - (zBL + 2.0f * zD + zBR)) / static_cast<float>(8.0 * dy * step);

    QVector3D norm(-dzdx, -dzdy, 1.0f);
    norm.normalize();

    return {worldX, worldY, zVal, norm.x(), norm.y(), norm.z()};
}

void buildSingleSimTileIndices(
    SculptMeshTile& tile,
    const std::vector<float>& subZ,
    int subW,
    float zBottomThresh
) {
    tile.indices.clear();
    if (subZ.empty() || subW <= 0) {
        tile.active = false;
        return;
    }

    for (int j = tile.j0; j < tile.j1; ++j) {
        const size_t row0 = static_cast<size_t>(j) * static_cast<size_t>(subW);
        const size_t row1 = row0 + static_cast<size_t>(subW);
        for (int i = tile.i0; i < tile.i1; ++i) {
            const uint32_t v00 = static_cast<uint32_t>(row0 + static_cast<size_t>(i));
            const uint32_t v10 = v00 + 1;
            const uint32_t v01 = static_cast<uint32_t>(row1 + static_cast<size_t>(i));
            const uint32_t v11 = v01 + 1;

            const bool thru00 = (subZ[v00] <= zBottomThresh);
            const bool thru10 = (subZ[v10] <= zBottomThresh);
            const bool thru01 = (subZ[v01] <= zBottomThresh);
            const bool thru11 = (subZ[v11] <= zBottomThresh);

            if (!(thru00 && thru10 && thru11)) {
                tile.indices.push_back(v00);
                tile.indices.push_back(v10);
                tile.indices.push_back(v11);
            }
            if (!(thru00 && thru11 && thru01)) {
                tile.indices.push_back(v00);
                tile.indices.push_back(v11);
                tile.indices.push_back(v01);
            }
        }
    }

    tile.active = !tile.indices.empty();
}

bool sameCutterVisualTool(const db::ToolDefinition& a, const db::ToolDefinition& b) noexcept {
    if (a.type != b.type ||
        a.diameter != b.diameter ||
        a.vAngle != b.vAngle ||
        a.cornerRadius != b.cornerRadius ||
        a.tipDiameter != b.tipDiameter ||
        a.cutHeight != b.cutHeight ||
        a.fluteLength != b.fluteLength ||
        a.stickoutLength != b.stickoutLength ||
        a.holderDiameter != b.holderDiameter ||
        a.formProfile.size() != b.formProfile.size()) {
        return false;
    }
    for (size_t i = 0; i < a.formProfile.size(); ++i) {
        if (a.formProfile[i].r != b.formProfile[i].r ||
            a.formProfile[i].z != b.formProfile[i].z ||
            a.formProfile[i].bulge != b.formProfile[i].bulge) {
            return false;
        }
    }
    return true;
}

} // namespace

void Viewport3D::updateSimulationGeometry() {
    if (!m_simulationBlock || !m_simulationBlock->isValid()) {
        m_simMeshIndexCount = 0;
        m_simBuffersInitialized = false;
        m_simTiles.clear();
        m_simSubZ.clear();
        m_simulationDirty = false;
        return;
    }
    if (!m_simMeshVbo.isCreated() || !m_simMeshIbo.isCreated() || !isValid()) {
        m_simBuffersInitialized = false;
        m_simulationDirty = true;
        return;
    }

    const auto& matrix = m_simulationBlock->matrix();
    const int w = matrix.width();
    const int h = matrix.height();
    if (w < 2 || h < 2) return;

    const double x0 = m_simulationBlock->originX();
    const double y0 = m_simulationBlock->originY();
    const double dx = matrix.deltaX();
    const double dy = matrix.deltaY();

    const int maxDim = std::max(w, h);
    // Use 1:1 fidelity for grids up to 2048x2048. Subsample only for exceptionally large grids.
    const int step = std::max(1, maxDim / 2048);

    const int subW = (w - 1) / step + 1;
    const int subH = (h - 1) / step + 1;
    const float zBottomThresh = static_cast<float>(m_simulationBlock->zBottom()) + 0.05f;

    const auto dirty = m_simulationBlock->consumeDirtyRect();
    const bool sameGrid = m_simBuffersInitialized &&
                          m_simLastW == w && m_simLastH == h &&
                          m_simStep == step && m_simSubW == subW && m_simSubH == subH &&
                          static_cast<int>(m_simSubZ.size()) == subW * subH &&
                          !m_simTiles.empty();

    if (sameGrid && !dirty.valid) {
        m_simulationDirty = false;
        return;
    }

    const bool needMakeCurrent = (QOpenGLContext::currentContext() != context());

    if (sameGrid && dirty.valid) {
        const int x0c = std::clamp(dirty.xMin, 0, w - 1);
        const int x1c = std::clamp(dirty.xMax, 0, w - 1);
        const int y0c = std::clamp(dirty.yMin, 0, h - 1);
        const int y1c = std::clamp(dirty.yMax, 0, h - 1);
        const double dirtyArea = static_cast<double>(x1c - x0c + 1) * static_cast<double>(y1c - y0c + 1);
        const double totalArea = static_cast<double>(w) * static_cast<double>(h);

        if (dirtyArea <= 0.55 * totalArea) {
            const int iMin = std::max(0, (x0c / step) - 1);
            const int iMax = std::min(subW - 1, (x1c / step) + 2);
            const int jMin = std::max(0, (y0c / step) - 1);
            const int jMax = std::min(subH - 1, (y1c / step) + 2);
            const int rowWidth = iMax - iMin + 1;
            const int rowCount = jMax - jMin + 1;

            if (rowWidth > 0 && rowCount > 0) {
                std::vector<VertexPN> rowVertices(static_cast<size_t>(rowWidth) * static_cast<size_t>(rowCount));

#if defined(_OPENMP)
#pragma omp parallel for schedule(static) if(rowCount >= 16)
#endif
                for (int r = 0; r < rowCount; ++r) {
                    const int j = jMin + r;
                    const size_t dstRow = static_cast<size_t>(r) * static_cast<size_t>(rowWidth);
                    const size_t subRow = static_cast<size_t>(j) * static_cast<size_t>(subW);
                    for (int c = 0; c < rowWidth; ++c) {
                        const int i = iMin + c;
                        float zVal = 0.0f;
                        rowVertices[dstRow + static_cast<size_t>(c)] = computeSimulationVertexPN(
                            matrix, w, h, i, j, step, x0, y0, dx, dy, zVal);
                        m_simSubZ[subRow + static_cast<size_t>(i)] = zVal;
                    }
                }

                const size_t expectedBytes = static_cast<size_t>(subW) * static_cast<size_t>(subH) * sizeof(VertexPN);
                if (needMakeCurrent) makeCurrent();
                m_simMeshVbo.bind();
                if (static_cast<size_t>(m_simMeshVbo.size()) >= expectedBytes) {
                    const int rowBytes = rowWidth * static_cast<int>(sizeof(VertexPN));
                    for (int r = 0; r < rowCount; ++r) {
                        const size_t firstVertex = static_cast<size_t>(jMin + r) * static_cast<size_t>(subW) + static_cast<size_t>(iMin);
                        const int offsetBytes = static_cast<int>(firstVertex * sizeof(VertexPN));
                        m_simMeshVbo.write(offsetBytes, rowVertices.data() + static_cast<size_t>(r) * static_cast<size_t>(rowWidth), rowBytes);
                    }
                    m_simMeshVbo.release();

                    constexpr int kQ = SculptMeshTile::kTileQuads;
                    const int txMin = std::clamp((iMin - 1) / kQ, 0, m_simTilesX - 1);
                    const int txMax = std::clamp(iMax / kQ, 0, m_simTilesX - 1);
                    const int tyMin = std::clamp((jMin - 1) / kQ, 0, m_simTilesY - 1);
                    const int tyMax = std::clamp(jMax / kQ, 0, m_simTilesY - 1);

                    bool topologyChanged = false;
                    std::vector<uint32_t> prevIndices;
                    for (int ty = tyMin; ty <= tyMax; ++ty) {
                        for (int tx = txMin; tx <= txMax; ++tx) {
                            auto& tile = m_simTiles[static_cast<size_t>(ty) * m_simTilesX + tx];
                            const bool prevActive = tile.active;
                            prevIndices = tile.indices;
                            buildSingleSimTileIndices(tile, m_simSubZ, subW, zBottomThresh);
                            if (prevActive != tile.active || prevIndices != tile.indices) {
                                topologyChanged = true;
                            }
                        }
                    }

                    if (topologyChanged) {
                        std::vector<uint32_t> combinedIndices;
                        packActiveSculptTileIndices(m_simTiles, combinedIndices);
                        m_simMeshIbo.bind();
                        m_simMeshIbo.allocate(combinedIndices.data(), static_cast<int>(combinedIndices.size() * sizeof(uint32_t)));
                        m_simMeshIbo.release();
                        m_simMeshIndexCount = static_cast<int>(combinedIndices.size());
                    }

                    if (needMakeCurrent) doneCurrent();
                    m_simulationDirty = false;
                    update();
                    return;
                }
                m_simMeshVbo.release();
                if (needMakeCurrent) doneCurrent();
            }
        }
    }

    // Full parallel rebuild
    std::vector<VertexPN> vertices(static_cast<size_t>(subW) * static_cast<size_t>(subH));
    m_simSubZ.resize(static_cast<size_t>(subW) * static_cast<size_t>(subH));

#if defined(_OPENMP)
#if defined(_MSC_VER)
#pragma omp parallel for schedule(static)
#else
#pragma omp parallel for collapse(2) schedule(static)
#endif
#endif
    for (int j = 0; j < subH; ++j) {
        for (int i = 0; i < subW; ++i) {
            const size_t idx = static_cast<size_t>(j) * static_cast<size_t>(subW) + static_cast<size_t>(i);
            float zVal = 0.0f;
            vertices[idx] = computeSimulationVertexPN(matrix, w, h, i, j, step, x0, y0, dx, dy, zVal);
            m_simSubZ[idx] = zVal;
        }
    }

    constexpr int kQ = SculptMeshTile::kTileQuads;
    m_simTilesX = (subW - 2) / kQ + 1;
    m_simTilesY = (subH - 2) / kQ + 1;
    m_simTiles.resize(static_cast<size_t>(m_simTilesX) * static_cast<size_t>(m_simTilesY));

#if defined(_OPENMP)
#if defined(_MSC_VER)
#pragma omp parallel for schedule(static)
#else
#pragma omp parallel for collapse(2) schedule(static)
#endif
#endif
    for (int ty = 0; ty < m_simTilesY; ++ty) {
        for (int tx = 0; tx < m_simTilesX; ++tx) {
            auto& tile = m_simTiles[static_cast<size_t>(ty) * m_simTilesX + tx];
            tile.tx = tx;
            tile.ty = ty;
            tile.i0 = tx * kQ;
            tile.i1 = std::min(subW - 1, (tx + 1) * kQ);
            tile.j0 = ty * kQ;
            tile.j1 = std::min(subH - 1, (ty + 1) * kQ);
            buildSingleSimTileIndices(tile, m_simSubZ, subW, zBottomThresh);
        }
    }

    std::vector<uint32_t> indices;
    packActiveSculptTileIndices(m_simTiles, indices);

    if (needMakeCurrent) makeCurrent();
    m_simMeshVbo.bind();
    m_simMeshVbo.allocate(vertices.data(), static_cast<int>(vertices.size() * sizeof(VertexPN)));
    m_simMeshVbo.release();

    m_simMeshIbo.bind();
    m_simMeshIbo.allocate(indices.data(), static_cast<int>(indices.size() * sizeof(uint32_t)));
    m_simMeshIbo.release();
    if (needMakeCurrent) doneCurrent();

    m_simMeshIndexCount = static_cast<int>(indices.size());
    m_simLastW = w;
    m_simLastH = h;
    m_simSubW = subW;
    m_simSubH = subH;
    m_simStep = step;
    m_simBuffersInitialized = true;

    m_simulationDirty = false;
    update();
}

void Viewport3D::setActiveCutter(bool show, double x, double y, double z, const db::ToolDefinition& tool) {
    m_showActiveCutter = show;
    m_activeCutterPos = QVector3D(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
    m_activeCutterTool = tool;
    update();
}

void Viewport3D::setDeleteWasteToolActive(bool active) {
    m_deleteWasteToolActive = active;
    setCursor(active ? Qt::CrossCursor : Qt::ArrowCursor);
}

void Viewport3D::renderSimulationMesh() {
    if (m_simMeshIndexCount <= 0 || !m_simMeshVbo.isCreated() || !m_simMeshIbo.isCreated()) return;

    m_phongShader.bind();
    m_phongShader.setUniformValue("u_mvpMatrix", m_projMatrix * m_viewMatrix);
    m_phongShader.setUniformValue("u_modelViewMatrix", m_viewMatrix);
    m_phongShader.setUniformValue("u_normalMatrix", m_viewMatrix.normalMatrix());
    m_phongShader.setUniformValue("u_lightDir", QVector3D(0.35f, 0.45f, 0.82f).normalized());

    QVector3D ambient, diffuse, specular;
    float shininess = 16.0f;
    // Always render simulation block with MDF / Light Wood material preset
    getMaterialParameters(MaterialPreset::LightWood, ambient, diffuse, specular, shininess);

    m_phongShader.setUniformValue("u_ambientColor", ambient);
    m_phongShader.setUniformValue("u_diffuseColor", diffuse);
    m_phongShader.setUniformValue("u_specularColor", specular);
    m_phongShader.setUniformValue("u_shininess", shininess);
    m_phongShader.setUniformValue("u_useHeightSpectrum", 0);
    m_phongShader.setUniformValue("u_hasPreviewWeights", 0);
    m_phongShader.setUniformValue("u_opacity", 1.0f);

    if (m_simulationBlock) {
        m_phongShader.setUniformValue("u_minZ", static_cast<float>(m_simulationBlock->zBottom()));
        m_phongShader.setUniformValue("u_maxZ", static_cast<float>(m_simulationBlock->zTop()));
    } else {
        m_phongShader.setUniformValue("u_minZ", 0.0f);
        m_phongShader.setUniformValue("u_maxZ", 0.0f);
    }

    m_simMeshVbo.bind();
    m_simMeshIbo.bind();

    m_phongShader.enableAttributeArray(0);
    m_phongShader.setAttributeBuffer(0, GL_FLOAT, offsetof(VertexPN, x), 3, sizeof(VertexPN));

    m_phongShader.enableAttributeArray(1);
    m_phongShader.setAttributeBuffer(1, GL_FLOAT, offsetof(VertexPN, nx), 3, sizeof(VertexPN));

    glDrawElements(GL_TRIANGLES, m_simMeshIndexCount, GL_UNSIGNED_INT, nullptr);

    m_phongShader.disableAttributeArray(0);
    m_phongShader.disableAttributeArray(1);

    m_simMeshIbo.release();
    m_simMeshVbo.release();
    m_phongShader.release();
}

void Viewport3D::renderActiveCutter() {
    if (!m_showActiveCutter) return;

    const float stickout = static_cast<float>(m_activeCutterTool.effectiveStickoutLength());
    const float holderBottomZ = m_activeCutterPos.z() + stickout;

    // Detect spindle collet collision with workpiece raw stock
    const double stockTop = m_simulationBlock ? m_simulationBlock->zTop() : 0.0;
    m_cutterCollision = (holderBottomZ <= static_cast<float>(stockTop));

    if (!m_cachedCutterValid || !sameCutterVisualTool(m_cachedCutterTool, m_activeCutterTool)) {
        m_cachedCutterFluteVerts.clear();
        m_cachedCutterShankVerts.clear();
        m_cachedCutterHolderVerts.clear();

        const float toolRadius = static_cast<float>(std::max(0.5, m_activeCutterTool.effectiveOuterDiameter() * 0.5));
        float shankRadius = toolRadius;
        float fluteTopZ = static_cast<float>(m_activeCutterTool.effectiveFluteLength());
        const float holderDia = static_cast<float>(m_activeCutterTool.effectiveHolderDiameter());
        const float holderRadius = holderDia * 0.5f;
        const float holderHeight = 35.0f; // Canonical ER collet nut assembly height
        const float holderTopZ = stickout + holderHeight;

        static constexpr int SIDES = 24;

        auto addFrustum = [&](std::vector<VertexPN>& out, float z0, float r0, float z1, float r1) {
            const float dz = z1 - z0;
            const float dr = r1 - r0;
            const float L = std::hypot(dz, dr);
            const float nr = (L > 1e-5f) ? (dz / L) : 1.0f;
            const float nz = (L > 1e-5f) ? (-dr / L) : 0.0f;

            for (int i = 0; i < SIDES; ++i) {
                float a0 = (i * 2.0f * std::numbers::pi_v<float>) / SIDES;
                float a1 = ((i + 1) * 2.0f * std::numbers::pi_v<float>) / SIDES;

                float cosA0 = std::cos(a0);
                float sinA0 = std::sin(a0);
                float cosA1 = std::cos(a1);
                float sinA1 = std::sin(a1);

                VertexPN v0 = {r0 * cosA0, r0 * sinA0, z0, nr * cosA0, nr * sinA0, nz};
                VertexPN v1 = {r0 * cosA1, r0 * sinA1, z0, nr * cosA1, nr * sinA1, nz};
                VertexPN v2 = {r1 * cosA1, r1 * sinA1, z1, nr * cosA1, nr * sinA1, nz};
                VertexPN v3 = {r1 * cosA0, r1 * sinA0, z1, nr * cosA0, nr * sinA0, nz};

                out.push_back(v0);
                out.push_back(v1);
                out.push_back(v2);

                out.push_back(v0);
                out.push_back(v2);
                out.push_back(v3);
            }
        };

        auto addCylinder = [&](std::vector<VertexPN>& out, float z0, float z1, float r) {
            addFrustum(out, z0, r, z1, r);
        };

        auto addDisk = [&](std::vector<VertexPN>& out, float z, float r, bool facingDown) {
            const float nz = facingDown ? -1.0f : 1.0f;
            for (int i = 0; i < SIDES; ++i) {
                float a0 = (i * 2.0f * std::numbers::pi_v<float>) / SIDES;
                float a1 = ((i + 1) * 2.0f * std::numbers::pi_v<float>) / SIDES;

                VertexPN center = {0.0f, 0.0f, z, 0.0f, 0.0f, nz};
                VertexPN p0 = {r * std::cos(a0), r * std::sin(a0), z, 0.0f, 0.0f, nz};
                VertexPN p1 = {r * std::cos(a1), r * std::sin(a1), z, 0.0f, 0.0f, nz};

                if (facingDown) {
                    out.push_back(center);
                    out.push_back(p1);
                    out.push_back(p0);
                } else {
                    out.push_back(center);
                    out.push_back(p0);
                    out.push_back(p1);
                }
            }
        };

        auto addCone = [&](std::vector<VertexPN>& out, float zApex, float zBase, float rBase) {
            addFrustum(out, zApex, 0.001f, zBase, rBase);
        };

        auto addHemisphere = [&](std::vector<VertexPN>& out, float centerZ, float r) {
            constexpr int RINGS = 8;
            for (int ring = 0; ring < RINGS; ++ring) {
                float phi0 = (ring * 0.5f * std::numbers::pi_v<float>) / RINGS;
                float phi1 = ((ring + 1) * 0.5f * std::numbers::pi_v<float>) / RINGS;

                float r0 = r * std::sin(phi0);
                float r1 = r * std::sin(phi1);
                float z0 = centerZ - r * std::cos(phi0);
                float z1 = centerZ - r * std::cos(phi1);

                for (int i = 0; i < SIDES; ++i) {
                    float a0 = (i * 2.0f * std::numbers::pi_v<float>) / SIDES;
                    float a1 = ((i + 1) * 2.0f * std::numbers::pi_v<float>) / SIDES;

                    float cosA0 = std::cos(a0);
                    float sinA0 = std::sin(a0);
                    float cosA1 = std::cos(a1);
                    float sinA1 = std::sin(a1);

                    VertexPN v0 = {r0 * cosA0, r0 * sinA0, z0,
                                   std::sin(phi0) * cosA0, std::sin(phi0) * sinA0, -std::cos(phi0)};
                    VertexPN v1 = {r0 * cosA1, r0 * sinA1, z0,
                                   std::sin(phi0) * cosA1, std::sin(phi0) * sinA1, -std::cos(phi0)};
                    VertexPN v2 = {r1 * cosA1, r1 * sinA1, z1,
                                   std::sin(phi1) * cosA1, std::sin(phi1) * sinA1, -std::cos(phi1)};
                    VertexPN v3 = {r1 * cosA0, r1 * sinA0, z1,
                                   std::sin(phi1) * cosA0, std::sin(phi1) * sinA0, -std::cos(phi1)};

                    out.push_back(v0);
                    out.push_back(v1);
                    out.push_back(v2);

                    out.push_back(v0);
                    out.push_back(v2);
                    out.push_back(v3);
                }
            }
        };

        // 1. Tool Flute / Cutting Edge Geometry (local origin at tool tip)
        switch (m_activeCutterTool.type) {
            case db::ToolType::VBit:
            case db::ToolType::Engraving: {
                const float halfAngleRad = static_cast<float>(std::max(5.0, m_activeCutterTool.vAngle * 0.5) * (std::numbers::pi / 180.0));
                const float tanHalfAngle = std::tan(halfAngleRad);
                const float rTip = static_cast<float>(std::clamp(
                    m_activeCutterTool.effectiveTipDiameter() * 0.5,
                    0.0,
                    static_cast<double>(toolRadius)));
                const float coneHeight = std::max(0.05f, (toolRadius - rTip) / std::max(0.01f, tanHalfAngle));
                const float coneTopZ = coneHeight;

                if (rTip > 1e-4f) {
                    addDisk(m_cachedCutterFluteVerts, 0.0f, rTip, true);
                    addFrustum(m_cachedCutterFluteVerts, 0.0f, rTip, coneTopZ, toolRadius);
                } else {
                    addCone(m_cachedCutterFluteVerts, 0.0f, coneTopZ, toolRadius);
                }
                if (fluteTopZ > coneTopZ) {
                    addCylinder(m_cachedCutterFluteVerts, coneTopZ, fluteTopZ, toolRadius);
                }
                break;
            }

            case db::ToolType::BallNose: {
                addHemisphere(m_cachedCutterFluteVerts, toolRadius, toolRadius);
                if (fluteTopZ > toolRadius) {
                    addCylinder(m_cachedCutterFluteVerts, toolRadius, fluteTopZ, toolRadius);
                }
                break;
            }

            case db::ToolType::TaperedBallNose: {
                const float tipR = static_cast<float>((m_activeCutterTool.cornerRadius > 0.0)
                    ? m_activeCutterTool.cornerRadius : (toolRadius * 0.5));
                const float taperAngleDeg = static_cast<float>((m_activeCutterTool.vAngle > 0.0)
                    ? m_activeCutterTool.vAngle : 5.0);
                const float alphaRad = taperAngleDeg * (std::numbers::pi_v<float> / 180.0f);
                const float tanAlpha = std::tan(alphaRad);
                const float rTan = tipR * std::cos(alphaRad);
                const float zTan = tipR * (1.0f - std::sin(alphaRad));
                const float taperHeight = (toolRadius > rTan) ? ((toolRadius - rTan) / std::max(0.01f, tanAlpha)) : 10.0f;
                const float taperTopZ = zTan + taperHeight;

                addFrustum(m_cachedCutterFluteVerts, 0.0f, 0.001f, zTan, rTan);
                addFrustum(m_cachedCutterFluteVerts, zTan, rTan, taperTopZ, toolRadius);
                if (fluteTopZ > taperTopZ) {
                    addCylinder(m_cachedCutterFluteVerts, taperTopZ, fluteTopZ, toolRadius);
                }
                break;
            }

            case db::ToolType::Drill: {
                const float halfAngle = 59.0f * (std::numbers::pi_v<float> / 180.0f);
                const float tipHeight = toolRadius / std::tan(halfAngle);
                const float coneTopZ = tipHeight;

                addCone(m_cachedCutterFluteVerts, 0.0f, coneTopZ, toolRadius);
                if (fluteTopZ > coneTopZ) {
                    addCylinder(m_cachedCutterFluteVerts, coneTopZ, fluteTopZ, toolRadius);
                }
                break;
            }

            case db::ToolType::Roundover: {
                const float rTip = static_cast<float>(std::max(0.0, m_activeCutterTool.tipDiameter * 0.5));
                const float rArc = static_cast<float>(std::max(0.5, m_activeCutterTool.cornerRadius));
                const float outerR = rTip + rArc;
                const float cutH = static_cast<float>(std::max<double>(rArc, m_activeCutterTool.cutHeight));
                fluteTopZ = cutH;
                shankRadius = std::min(outerR, 6.35f);

                if (rTip > 0.05f) {
                    addDisk(m_cachedCutterFluteVerts, 0.0f, rTip, true);
                }
                constexpr int ARC_BANDS = 12;
                for (int band = 0; band < ARC_BANDS; ++band) {
                    const float phi0 = (band * 0.5f * std::numbers::pi_v<float>) / ARC_BANDS;
                    const float phi1 = ((band + 1) * 0.5f * std::numbers::pi_v<float>) / ARC_BANDS;
                    const float r0 = std::max(0.001f, rTip + rArc * (1.0f - std::cos(phi0)));
                    const float r1 = std::max(0.001f, rTip + rArc * (1.0f - std::cos(phi1)));
                    const float z0 = rArc * std::sin(phi0);
                    const float z1 = rArc * std::sin(phi1);
                    addFrustum(m_cachedCutterFluteVerts, z0, r0, z1, r1);
                }
                if (cutH > rArc + 0.05f) {
                    addCylinder(m_cachedCutterFluteVerts, rArc, fluteTopZ, outerR);
                }
                addDisk(m_cachedCutterFluteVerts, fluteTopZ, outerR, false);
                break;
            }

            case db::ToolType::FormTool: {
                const float rTip = static_cast<float>(std::max(0.0, m_activeCutterTool.tipDiameter * 0.5));
                const auto sampled = m_activeCutterTool.sampleFormProfile(0.05);
                const float outerR = static_cast<float>(std::max(0.1, m_activeCutterTool.effectiveOuterDiameter() * 0.5));
                const float cutH = static_cast<float>(std::max(0.2, m_activeCutterTool.effectiveAutoProfileDepth()));
                fluteTopZ = cutH;
                shankRadius = std::min(outerR, 6.35f);

                if (rTip > 0.05f) {
                    addDisk(m_cachedCutterFluteVerts, 0.0f, rTip, true);
                }
                if (sampled.size() >= 2) {
                    for (size_t i = 0; i + 1 < sampled.size(); ++i) {
                        const float r0 = std::max(0.001f, static_cast<float>(sampled[i].first));
                        const float z0 = static_cast<float>(sampled[i].second);
                        const float r1 = std::max(0.001f, static_cast<float>(sampled[i + 1].first));
                        const float z1 = static_cast<float>(sampled[i + 1].second);
                        if (std::hypot(r1 - r0, z1 - z0) > 1e-4f) {
                            addFrustum(m_cachedCutterFluteVerts, z0, r0, z1, r1);
                        }
                    }
                    const float profTopZ = static_cast<float>(sampled.back().second);
                    if (fluteTopZ > profTopZ + 0.05f) {
                        addCylinder(m_cachedCutterFluteVerts, profTopZ, fluteTopZ, outerR);
                    }
                    addDisk(m_cachedCutterFluteVerts, std::max(fluteTopZ, profTopZ), outerR, false);
                } else {
                    addDisk(m_cachedCutterFluteVerts, 0.0f, outerR, true);
                    addCylinder(m_cachedCutterFluteVerts, 0.0f, fluteTopZ, outerR);
                    addDisk(m_cachedCutterFluteVerts, fluteTopZ, outerR, false);
                }
                break;
            }

            case db::ToolType::EndMill:
            case db::ToolType::BullNose:
            default: {
                addDisk(m_cachedCutterFluteVerts, 0.0f, toolRadius, true);
                addCylinder(m_cachedCutterFluteVerts, 0.0f, fluteTopZ, toolRadius);
                break;
            }
        }

        // 2. Tool Shank Geometry
        if (stickout > fluteTopZ) {
            addCylinder(m_cachedCutterShankVerts, fluteTopZ, stickout, shankRadius);
        }

        // 3. Spindle Tool Holder / Collet Nut Assembly (Canonical ER Standard)
        const float colletNoseRadius = std::min(holderRadius * 0.60f, shankRadius + 2.5f);
        const float colletChamferZ = stickout + 6.0f;
        const float nutTopZ = stickout + 25.0f;
        const float spindleNoseR = holderRadius * 1.15f;

        addDisk(m_cachedCutterHolderVerts, stickout, colletNoseRadius, true);
        addFrustum(m_cachedCutterHolderVerts, stickout, colletNoseRadius, colletChamferZ, holderRadius);
        addCylinder(m_cachedCutterHolderVerts, colletChamferZ, nutTopZ, holderRadius);
        addFrustum(m_cachedCutterHolderVerts, nutTopZ, holderRadius, holderTopZ, spindleNoseR);
        addDisk(m_cachedCutterHolderVerts, holderTopZ, spindleNoseR, false);

        m_cachedCutterTool = m_activeCutterTool;
        m_cachedCutterValid = true;
    }

    // Unbind any active VBO so glVertexAttribPointer reads from client memory pointers
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    QMatrix4x4 modelMat;
    modelMat.translate(m_activeCutterPos);
    const QMatrix4x4 mv = m_viewMatrix * modelMat;

    m_phongShader.bind();
    m_phongShader.setUniformValue("u_mvpMatrix", m_projMatrix * mv);
    m_phongShader.setUniformValue("u_modelViewMatrix", mv);
    m_phongShader.setUniformValue("u_normalMatrix", mv.normalMatrix());
    m_phongShader.setUniformValue("u_lightDir", QVector3D(0.35f, 0.45f, 0.82f).normalized());
    m_phongShader.setUniformValue("u_opacity", 1.0f);
    m_phongShader.setUniformValue("u_useHeightSpectrum", 0);
    m_phongShader.setUniformValue("u_hasPreviewWeights", 0);

    auto renderSolidBatch = [&](const std::vector<VertexPN>& verts,
                                const QVector3D& ambient,
                                const QVector3D& diffuse,
                                const QVector3D& specular,
                                float shininess) {
        if (verts.empty()) return;
        m_phongShader.setUniformValue("u_ambientColor", ambient);
        m_phongShader.setUniformValue("u_diffuseColor", diffuse);
        m_phongShader.setUniformValue("u_specularColor", specular);
        m_phongShader.setUniformValue("u_shininess", shininess);

        m_phongShader.enableAttributeArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(VertexPN), &verts[0].x);
        m_phongShader.enableAttributeArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(VertexPN), &verts[0].nx);

        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(verts.size()));

        m_phongShader.disableAttributeArray(0);
        m_phongShader.disableAttributeArray(1);
    };

    // Render Flute: Carbide dark gray
    renderSolidBatch(m_cachedCutterFluteVerts,
                     QVector3D(0.12f, 0.12f, 0.14f),
                     QVector3D(0.25f, 0.27f, 0.30f),
                     QVector3D(0.40f, 0.40f, 0.45f),
                     32.0f);

    // Render Shank: Polished steel
    renderSolidBatch(m_cachedCutterShankVerts,
                     QVector3D(0.20f, 0.22f, 0.25f),
                     QVector3D(0.68f, 0.70f, 0.74f),
                     QVector3D(0.85f, 0.85f, 0.90f),
                     64.0f);

    // Render Holder Nut: Black oxide (or Bright Red on collision)
    if (m_cutterCollision) {
        renderSolidBatch(m_cachedCutterHolderVerts,
                         QVector3D(0.60f, 0.02f, 0.02f),
                         QVector3D(1.0f, 0.05f, 0.05f),
                         QVector3D(0.80f, 0.30f, 0.30f),
                         32.0f);
    } else {
        renderSolidBatch(m_cachedCutterHolderVerts,
                         QVector3D(0.06f, 0.06f, 0.07f),
                         QVector3D(0.12f, 0.12f, 0.13f),
                         QVector3D(0.30f, 0.30f, 0.30f),
                         24.0f);
    }

    m_phongShader.release();
}

} // namespace degmill::ui
