// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "Viewport2D.hpp"
#include "UiTranslationHelpers.hpp"
#include "geometry/ClipperEngine.hpp"
#include "geometry/SplineEngine.hpp"
#include "geometry/ArcFitter.hpp"
#include "geometry/VectorDoctor.hpp"
#include "geometry/TrimEngine.hpp"
#include "geometry/TransformEngine.hpp"
#include "geometry/GeometryTypes.hpp"
#include <numeric>
#include <QApplication>
#include <QPainterPath>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QMenu>
#include <QInputDialog>
#include <cmath>
#include <numbers>
#include <algorithm>
#include <unordered_set>
#include <set>
#include <tuple>
#include <unordered_map>

namespace degmill::ui {

Viewport2D::Viewport2D(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);

    m_selectCursor = Qt::ArrowCursor;

    // Procedural swallowtail node-edit cursor (Kubuntu Breeze style: black arrow with white border, V-cut base, tip at 0,0)
    QPixmap nodePix(24, 24);
    nodePix.fill(Qt::transparent);
    {
        QPainter p(&nodePix);
        p.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath path;
        path.moveTo(0.5, 0.5);    // Tip at (0, 0)
        path.lineTo(0.5, 17.5);   // Left wing
        path.lineTo(6.0, 12.0);   // Swallowtail V-notch
        path.lineTo(13.5, 13.5);  // Right barb
        path.closeSubpath();

        // Crisp white border with solid Kubuntu Breeze black fill
        p.setPen(QPen(Qt::white, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(QColor(16, 16, 16));
        p.drawPath(path);
    }
    m_nodeEditCursor = QCursor(nodePix, 0, 0);

    const QPixmap trimPix = QIcon(QStringLiteral(":/icons/icons/vectors/trim-pointer.svg")).pixmap(24, 24);
    if (!trimPix.isNull()) {
        m_trimCursor = QCursor(trimPix, 2, 2);
    } else {
        m_trimCursor = Qt::CrossCursor;
    }

    const QPixmap scissorsPix = QIcon(QStringLiteral(":/icons/icons/vectors/vector-trim.svg")).pixmap(24, 24);
    if (!scissorsPix.isNull()) {
        m_trimScissorsCursor = QCursor(scissorsPix, 2, 2);
    } else {
        m_trimScissorsCursor = m_trimCursor;
    }

    core::VectorLayer defaultLayer;
    defaultLayer.name = "Layer 1";
    defaultLayer.color = "#000000"; // Default black wireframe stroke
    m_layers.push_back(defaultLayer);

    applyPreferences();
    connect(&core::AppSettings::instance(), &core::AppSettings::settingsChanged,
            this, &Viewport2D::applyPreferences);
}

void Viewport2D::setStockMaterial(const core::StockMaterial& stock) {
    m_stock = stock;
    zoomToFit();
    update();
}

void Viewport2D::setReliefDepthMap(const relief::HeightfieldMatrix& hf) {
    if (hf.empty() || hf.isZero()) {
        clearReliefDepthMap();
        return;
    }

    const int w = hf.width();
    const int h = hf.height();
    const auto stats = hf.computeStats();
    const float minZ = stats.minZ;
    const float maxZ = stats.maxZ;
    const float spanZ = maxZ - minZ;

    // Classic 2.5D relief ramp: warm brown (#6E4218) -> classic gold (#C88A24) -> light gold (#F2D27A)
    auto sampleGoldRamp = [](float t, float& outR, float& outG, float& outB) {
        const float u = std::clamp(t, 0.0f, 1.0f);
        if (u <= 0.5f) {
            const float k = u * 2.0f;
            outR = 110.0f + (200.0f - 110.0f) * k;
            outG = 66.0f  + (138.0f - 66.0f)  * k;
            outB = 24.0f  + (36.0f  - 24.0f)  * k;
        } else {
            const float k = (u - 0.5f) * 2.0f;
            outR = 200.0f + (242.0f - 200.0f) * k;
            outG = 138.0f + (210.0f - 138.0f) * k;
            outB = 36.0f  + (122.0f - 36.0f)  * k;
        }
    };

    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    constexpr float kZeroTol = 1e-5f;

    if (spanZ < 1e-6f) {
        // Uniform non-zero slab renders in classic mid-gold without division by zero
        img.fill(qRgba(200, 138, 36, 255));
    } else {
        // Normalized top-left directional light for subtle 2.5D surface shading
        const float lLen = std::sqrt(0.55f * 0.55f + 0.65f * 0.65f + 0.52f * 0.52f);
        const float lx = -0.55f / lLen;
        const float ly =  0.65f / lLen;
        const float lz =  0.52f / lLen;

        uchar* base = img.bits();
        const qsizetype bpl = img.bytesPerLine();
        const float invSpan = 1.0f / spanZ;
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
        for (int y = 0; y < h; ++y) {
            auto* scan = reinterpret_cast<QRgb*>(base + static_cast<qsizetype>(y) * bpl);
            // Flip Y: QImage row 0 is world maxPoint.y (grid row h - 1)
            const int srcY = h - 1 - y;
            for (int x = 0; x < w; ++x) {
                const float z = hf.get(x, srcY);
                if (std::abs(z) <= kZeroTol) {
                    // Keep Z=0 transparent so the white 2D stock sheet and black vectors remain crisp
                    scan[x] = 0;
                    continue;
                }

                const float t = (z - minZ) * invSpan;
                float baseR = 0.0f;
                float baseG = 0.0f;
                float baseB = 0.0f;
                sampleGoldRamp(t, baseR, baseG, baseB);

                const auto n = hf.computeNormal(x, srcY);
                const float ndotl = std::clamp(
                    static_cast<float>(n.x * lx + n.y * ly + n.z * lz),
                    0.0f, 1.0f);
                const float shade = 0.76f + 0.38f * ndotl;

                const int r = std::clamp(static_cast<int>(std::lround(baseR * shade)), 0, 255);
                const int g = std::clamp(static_cast<int>(std::lround(baseG * shade)), 0, 255);
                const int b = std::clamp(static_cast<int>(std::lround(baseB * shade)), 0, 255);
                scan[x] = qRgba(r, g, b, 255);
            }
        }
    }

    m_reliefDepthImage = std::move(img);
    update();
}

void Viewport2D::clearReliefDepthMap() {
    if (!m_reliefDepthImage.isNull()) {
        m_reliefDepthImage = QImage();
        update();
    }
}

void Viewport2D::setShowReliefDepthMap(bool show) {
    if (m_showReliefDepthMap != show) {
        m_showReliefDepthMap = show;
        update();
    }
}

void Viewport2D::setReliefDepthOpacity(double opacity) {
    const double clamped = std::clamp(opacity, 0.0, 1.0);
    if (std::abs(m_reliefDepthOpacity - clamped) > 1e-6) {
        m_reliefDepthOpacity = clamped;
        if (m_showReliefDepthMap) {
            update();
        }
    }
}

void Viewport2D::setBitmapLayers(const std::vector<core::BitmapLayer>& layers, size_t activeIndex) {
    m_bitmapLayers = layers;
    if (m_bitmapLayers.empty()) {
        m_activeBitmapLayerIndex = 0;
        m_bitmapDisplayCache.clear();
        if (m_currentTool == CanvasTool::TransformBitmap) {
            setCanvasTool(CanvasTool::Select);
        }
    } else {
        m_activeBitmapLayerIndex = std::min(activeIndex, m_bitmapLayers.size() - 1);
    }
    update();
}

void Viewport2D::fitActiveBitmapToModel(bool preserveAspect) {
    if (m_activeBitmapLayerIndex >= m_bitmapLayers.size()) return;
    const core::BitmapLayer snapshot = m_bitmapLayers[m_activeBitmapLayerIndex];
    auto& layer = m_bitmapLayers[m_activeBitmapLayerIndex];
    layer.fitToBounds(m_stock.physicalBounds(), preserveAspect);
    emit bitmapLayerTransformed(snapshot, tr("Fit Bitmap to Model"));
    emit activeBitmapGeometryChanged(layer);
    update();
}

void Viewport2D::centerActiveBitmapInModel() {
    if (m_activeBitmapLayerIndex >= m_bitmapLayers.size()) return;
    const core::BitmapLayer snapshot = m_bitmapLayers[m_activeBitmapLayerIndex];
    auto& layer = m_bitmapLayers[m_activeBitmapLayerIndex];
    layer.centerInBounds(m_stock.physicalBounds());
    emit bitmapLayerTransformed(snapshot, tr("Center Bitmap in Model"));
    emit activeBitmapGeometryChanged(layer);
    update();
}

QImage Viewport2D::buildContrastDisplayImage(const core::BitmapLayer& layer) const {
    if (layer.image.isNull()) return QImage();
    const int contrastPct = std::clamp(static_cast<int>(std::lround(layer.contrast * 100.0)), 0, 100);
    const qint64 imgKey = layer.image.cacheKey();

    if (layer.id > 0) {
        const auto it = m_bitmapDisplayCache.constFind(layer.id);
        if (it != m_bitmapDisplayCache.constEnd() &&
            it->imageCacheKey == imgKey &&
            it->contrastPct == contrastPct &&
            !it->displayImage.isNull()) {
            return it->displayImage;
        }
    }

    QImage img = layer.image.convertToFormat(QImage::Format_ARGB32);
    if (contrastPct < 100) {
        const double c = static_cast<double>(contrastPct) / 100.0;
        const double whiteMix = 255.0 * (1.0 - c);
        const int h = img.height();
        const int w = img.width();
        for (int y = 0; y < h; ++y) {
            auto* scan = reinterpret_cast<QRgb*>(img.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const QRgb px = scan[x];
                const int a = qAlpha(px);
                if (a == 0) continue;
                const int r = std::clamp(static_cast<int>(std::lround(qRed(px)   * c + whiteMix)), 0, 255);
                const int g = std::clamp(static_cast<int>(std::lround(qGreen(px) * c + whiteMix)), 0, 255);
                const int b = std::clamp(static_cast<int>(std::lround(qBlue(px)  * c + whiteMix)), 0, 255);
                scan[x] = qRgba(r, g, b, a);
            }
        }
    }

    if (layer.id > 0) {
        if (m_bitmapDisplayCache.size() > 32) {
            m_bitmapDisplayCache.clear();
        }
        m_bitmapDisplayCache.insert(layer.id, {imgKey, contrastPct, img});
    }
    return img;
}

void Viewport2D::drawBitmapLayers(QPainter& painter) {
    if (m_bitmapLayers.empty()) return;
    for (const auto& layer : m_bitmapLayers) {
        if (!layer.visible || layer.isEmpty() || layer.opacity <= 1e-4) continue;
        const QImage displayImg = buildContrastDisplayImage(layer);
        if (displayImg.isNull()) continue;

        const QPointF scCenter = worldToScreen(layer.centerPoint());
        const double wPx = layer.widthMm * m_zoomScale;
        const double hPx = layer.heightMm * m_zoomScale;
        if (wPx < 0.5 || hPx < 0.5) continue;

        painter.save();
        painter.setOpacity(std::clamp(layer.opacity, 0.0, 1.0));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.translate(scCenter);
        painter.rotate(-layer.rotationDeg);
        painter.drawImage(QRectF(-wPx * 0.5, -hPx * 0.5, wPx, hPx), displayImg);
        painter.restore();
    }
}

void Viewport2D::drawBitmapTransformOverlay(QPainter& painter) {
    if (m_currentTool != CanvasTool::TransformBitmap) return;
    if (m_activeBitmapLayerIndex >= m_bitmapLayers.size()) return;
    const auto& layer = m_bitmapLayers[m_activeBitmapLayerIndex];
    if (layer.isEmpty() || layer.locked) return;

    const QPointF scCenter = worldToScreen(layer.centerPoint());
    const QPointF scPivot  = worldToScreen(layer.pivotPoint());
    const double hw = layer.widthMm * m_zoomScale * 0.5;
    const double hh = layer.heightMm * m_zoomScale * 0.5;

    painter.save();
    painter.translate(scCenter);
    painter.rotate(-layer.rotationDeg);

    QPen borderPen(QColor(217, 119, 36), 1.5, Qt::DashLine);
    painter.setPen(borderPen);
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(-hw, -hh, hw * 2.0, hh * 2.0));

    // Geometric center mark when pivot is offset
    if (layer.hasCustomPivot()) {
        painter.setPen(QPen(QColor(217, 119, 36, 170), 1.0, Qt::SolidLine));
        painter.drawLine(QPointF(-4.0, 0.0), QPointF(4.0, 0.0));
        painter.drawLine(QPointF(0.0, -4.0), QPointF(0.0, 4.0));
    }

    auto drawHandle = [&](const QPointF& pt, TransformHandle handleKind) {
        const bool active = (m_activeBitmapHandle == handleKind);
        painter.setPen(QPen(QColor(24, 24, 27), 1.0));
        painter.setBrush(active ? QColor(217, 119, 36) : QColor(255, 255, 255));
        painter.drawRect(QRectF(pt.x() - 3.5, pt.y() - 3.5, 7.0, 7.0));
    };

    drawHandle(QPointF(-hw, -hh), TransformHandle::TopLeft);
    drawHandle(QPointF( hw, -hh), TransformHandle::TopRight);
    drawHandle(QPointF(-hw,  hh), TransformHandle::BottomLeft);
    drawHandle(QPointF( hw,  hh), TransformHandle::BottomRight);
    drawHandle(QPointF(0.0, -hh), TransformHandle::Top);
    drawHandle(QPointF(0.0,  hh), TransformHandle::Bottom);
    drawHandle(QPointF(-hw, 0.0), TransformHandle::Left);
    drawHandle(QPointF( hw, 0.0), TransformHandle::Right);

    painter.restore();

    // Subtle tether line between box center and custom rotation pivot
    if (layer.hasCustomPivot()) {
        painter.save();
        painter.setPen(QPen(QColor(0, 229, 255, 130), 1.0, Qt::DotLine));
        painter.drawLine(scCenter, scPivot);
        painter.restore();
    }

    // Rotation Pivot crosshair (cyan, matching Transform vector pivot style)
    painter.save();
    const bool pivotActive = (m_activeBitmapHandle == TransformHandle::Pivot);
    const QColor pivotColor = pivotActive ? QColor(217, 119, 36) : QColor(0, 229, 255, 235);
    painter.setPen(QPen(pivotColor, 1.4, Qt::SolidLine));
    painter.drawLine(QPointF(scPivot.x() - 9.0, scPivot.y()), QPointF(scPivot.x() + 9.0, scPivot.y()));
    painter.drawLine(QPointF(scPivot.x(), scPivot.y() - 9.0), QPointF(scPivot.x(), scPivot.y() + 9.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(scPivot, 6.0, 6.0);
    painter.setBrush(pivotColor);
    painter.drawEllipse(scPivot, 2.2, 2.2);
    painter.restore();
}

TransformHandle Viewport2D::getBitmapTransformHandleAt(const QPointF& screenPos) const {
    if (m_currentTool != CanvasTool::TransformBitmap) return TransformHandle::None;
    if (m_activeBitmapLayerIndex >= m_bitmapLayers.size()) return TransformHandle::None;
    const auto& layer = m_bitmapLayers[m_activeBitmapLayerIndex];
    if (layer.isEmpty() || layer.locked) return TransformHandle::None;

    auto dist = [](const QPointF& a, const QPointF& b) {
        return std::hypot(a.x() - b.x(), a.y() - b.y());
    };

    // 1. Custom/center rotation pivot takes priority (matching Transform vector tool)
    const QPointF scPivot = worldToScreen(layer.pivotPoint());
    if (dist(screenPos, scPivot) <= 8.0) {
        return TransformHandle::Pivot;
    }

    const QPointF scCenter = worldToScreen(layer.centerPoint());
    const double hw = layer.widthMm * m_zoomScale * 0.5;
    const double hh = layer.heightMm * m_zoomScale * 0.5;

    // Transform screenPos into unrotated local screen frame relative to scCenter
    const double dx = screenPos.x() - scCenter.x();
    const double dy = screenPos.y() - scCenter.y();
    const double rad = layer.rotationDeg * (std::numbers::pi / 180.0);
    const double cosA = std::cos(rad);
    const double sinA = std::sin(rad);
    const QPointF local(dx * cosA - dy * sinA, dx * sinA + dy * cosA);

    const QPointF tl(-hw, -hh);
    const QPointF tr( hw, -hh);
    const QPointF bl(-hw,  hh);
    const QPointF br( hw,  hh);
    const QPointF t (0.0, -hh);
    const QPointF b (0.0,  hh);
    const QPointF l (-hw, 0.0);
    const QPointF r ( hw, 0.0);

    if (dist(local, tl) <= 7.0) return TransformHandle::TopLeft;
    if (dist(local, tr) <= 7.0) return TransformHandle::TopRight;
    if (dist(local, bl) <= 7.0) return TransformHandle::BottomLeft;
    if (dist(local, br) <= 7.0) return TransformHandle::BottomRight;
    if (dist(local, t)  <= 7.0) return TransformHandle::Top;
    if (dist(local, b)  <= 7.0) return TransformHandle::Bottom;
    if (dist(local, l)  <= 7.0) return TransformHandle::Left;
    if (dist(local, r)  <= 7.0) return TransformHandle::Right;

    const QRectF localBox(-hw, -hh, hw * 2.0, hh * 2.0);
    if (!localBox.contains(local) &&
        ((dist(local, tl) > 7.0 && dist(local, tl) <= 24.0) ||
         (dist(local, tr) > 7.0 && dist(local, tr) <= 24.0) ||
         (dist(local, bl) > 7.0 && dist(local, bl) <= 24.0) ||
         (dist(local, br) > 7.0 && dist(local, br) <= 24.0))) {
        return TransformHandle::Rotate;
    }

    if (localBox.contains(local)) {
        return TransformHandle::Body;
    }
    return TransformHandle::None;
}

int Viewport2D::findUnlockedBitmapAt(const QPointF& screenPos) const {
    for (size_t idx = m_bitmapLayers.size(); idx-- > 0;) {
        const auto& layer = m_bitmapLayers[idx];
        if (!layer.visible || layer.locked || layer.isEmpty()) continue;

        const QPointF scCenter = worldToScreen(layer.centerPoint());
        const double hw = layer.widthMm * m_zoomScale * 0.5;
        const double hh = layer.heightMm * m_zoomScale * 0.5;
        const double dx = screenPos.x() - scCenter.x();
        const double dy = screenPos.y() - scCenter.y();
        const double rad = layer.rotationDeg * (std::numbers::pi / 180.0);
        const double cosA = std::cos(rad);
        const double sinA = std::sin(rad);
        const QPointF local(dx * cosA - dy * sinA, dx * sinA + dy * cosA);
        if (QRectF(-hw, -hh, hw * 2.0, hh * 2.0).contains(local)) {
            return static_cast<int>(idx);
        }
    }
    return -1;
}

void Viewport2D::resizeModel(double newWidth, double newHeight, double newThickness, core::AnchorPosition anchor) {
    if (newWidth <= 0.0 || newHeight <= 0.0) return;

    auto [u, v] = core::getAnchorFactors(anchor);
    const auto oldBounds = m_stock.physicalBounds();

    core::StockMaterial tempNewStock = m_stock;
    tempNewStock.width = newWidth;
    tempNewStock.height = newHeight;
    tempNewStock.thickness = newThickness;
    const auto newBounds = tempNewStock.physicalBounds();

    const double oldAnchorX = oldBounds.minPoint.x + u * m_stock.width;
    const double oldAnchorY = oldBounds.minPoint.y + v * m_stock.height;

    const double newAnchorX = newBounds.minPoint.x + u * newWidth;
    const double newAnchorY = newBounds.minPoint.y + v * newHeight;

    const double dx = newAnchorX - oldAnchorX;
    const double dy = newAnchorY - oldAnchorY;

    pushUndoState();

    if (std::abs(dx) > 1e-9 || std::abs(dy) > 1e-9) {
        for (auto& layer : m_layers) {
            for (auto& poly : layer.polylines) {
                poly.translate(dx, dy);
            }
        }
        for (auto& bmp : m_bitmapLayers) {
            bmp.translate(dx, dy);
        }
        if (!m_bitmapLayers.empty()) {
            emit bitmapLayersChanged(m_bitmapLayers, m_activeBitmapLayerIndex);
        }
    }

    m_stock = tempNewStock;

    emit stockMaterialChanged(m_stock);
    emit vectorsModified();
    update();
}

bool Viewport2D::fitModelToVectors(double marginMm, bool selectedOnly) {
    core::BoundingBox2D bbox;
    bool hasVectors = false;

    if (selectedOnly && !m_selectedPolylineIndices.empty()) {
        const auto& layer = currentLayer();
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < layer.polylines.size()) {
                const auto& poly = layer.polylines[static_cast<size_t>(idx)];
                const auto polyBbox = poly.boundingBox();
                if (polyBbox.isValid) {
                    bbox.expandToInclude(polyBbox);
                    hasVectors = true;
                }
            }
        }
    } else {
        for (const auto& layer : m_layers) {
            for (const auto& poly : layer.polylines) {
                const auto polyBbox = poly.boundingBox();
                if (polyBbox.isValid) {
                    bbox.expandToInclude(polyBbox);
                    hasVectors = true;
                }
            }
        }
    }

    if (!hasVectors || !bbox.isValid) {
        return false;
    }

    const double margin = std::max(0.0, marginMm);
    const double newW = std::max(1.0, bbox.width() + 2.0 * margin);
    const double newH = std::max(1.0, bbox.height() + 2.0 * margin);

    core::StockMaterial tempNewStock = m_stock;
    tempNewStock.width = newW;
    tempNewStock.height = newH;
    const auto newBounds = tempNewStock.physicalBounds();

    const core::Point2D vecCenter((bbox.minPoint.x + bbox.maxPoint.x) * 0.5,
                                  (bbox.minPoint.y + bbox.maxPoint.y) * 0.5);
    const core::Point2D stockCenter((newBounds.minPoint.x + newBounds.maxPoint.x) * 0.5,
                                    (newBounds.minPoint.y + newBounds.maxPoint.y) * 0.5);

    const double dx = stockCenter.x - vecCenter.x;
    const double dy = stockCenter.y - vecCenter.y;

    pushUndoState();

    if (std::abs(dx) > 1e-9 || std::abs(dy) > 1e-9) {
        for (auto& layer : m_layers) {
            for (auto& poly : layer.polylines) {
                poly.translate(dx, dy);
            }
        }
        for (auto& bmp : m_bitmapLayers) {
            bmp.translate(dx, dy);
        }
        if (!m_bitmapLayers.empty()) {
            emit bitmapLayersChanged(m_bitmapLayers, m_activeBitmapLayerIndex);
        }
    }

    m_stock = tempNewStock;

    emit stockMaterialChanged(m_stock);
    emit vectorsModified();
    update();
    return true;
}

void Viewport2D::setModelOrigin(core::OriginPosition newOrigin) {
    if (m_stock.origin == newOrigin) return;

    const auto oldBounds = m_stock.physicalBounds();
    core::StockMaterial tempNewStock = m_stock;
    tempNewStock.origin = newOrigin;
    const auto newBounds = tempNewStock.physicalBounds();

    const double dx = newBounds.minPoint.x - oldBounds.minPoint.x;
    const double dy = newBounds.minPoint.y - oldBounds.minPoint.y;

    pushUndoState();

    if (std::abs(dx) > 1e-9 || std::abs(dy) > 1e-9) {
        for (auto& layer : m_layers) {
            for (auto& poly : layer.polylines) {
                poly.translate(dx, dy);
            }
        }
        for (auto& bmp : m_bitmapLayers) {
            bmp.translate(dx, dy);
        }
        for (double& gy : m_hGuidelines) {
            gy += dy;
        }
        for (double& gx : m_vGuidelines) {
            gx += dx;
        }
        if (!m_hGuidelines.empty() || !m_vGuidelines.empty()) {
            emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
        }
        if (!m_bitmapLayers.empty()) {
            emit bitmapLayersChanged(m_bitmapLayers, m_activeBitmapLayerIndex);
        }
    }

    m_stock = tempNewStock;

    emit stockMaterialChanged(m_stock);
    emit vectorsModified();
    update();
}

void Viewport2D::setModelResolution(int newResolutionLevel) {
    if (newResolutionLevel <= 0 || m_stock.resolutionLevel == newResolutionLevel) return;

    pushUndoState();
    m_stock.resolutionLevel = newResolutionLevel;
    emit stockMaterialChanged(m_stock);
    update();
}

void Viewport2D::addModelBorder(double left, double right, double top, double bottom) {
    if (left < 0.0 || right < 0.0 || top < 0.0 || bottom < 0.0) return;
    if (left == 0.0 && right == 0.0 && top == 0.0 && bottom == 0.0) return;

    const auto oldBounds = m_stock.physicalBounds();
    core::StockMaterial tempNewStock = m_stock;
    tempNewStock.width += (left + right);
    tempNewStock.height += (top + bottom);
    const auto newBounds = tempNewStock.physicalBounds();

    const double dx = (newBounds.minPoint.x - oldBounds.minPoint.x) + left;
    const double dy = (newBounds.minPoint.y - oldBounds.minPoint.y) + bottom;

    pushUndoState();

    if (std::abs(dx) > 1e-9 || std::abs(dy) > 1e-9) {
        for (auto& layer : m_layers) {
            for (auto& poly : layer.polylines) {
                poly.translate(dx, dy);
            }
        }
        for (auto& bmp : m_bitmapLayers) {
            bmp.translate(dx, dy);
        }
        if (!m_bitmapLayers.empty()) {
            emit bitmapLayersChanged(m_bitmapLayers, m_activeBitmapLayerIndex);
        }
    }

    m_stock = tempNewStock;

    emit stockMaterialChanged(m_stock);
    emit vectorsModified();
    update();
}

void Viewport2D::rotateModel(double angleDeg, bool recordUndo) {
    if (std::abs(angleDeg) < 1e-6) return;

    const auto oldBounds = m_stock.physicalBounds();
    const core::Point2D oldCenter = oldBounds.center();

    core::StockMaterial tempNewStock = m_stock;
    const double normAngle = std::fmod(std::fmod(angleDeg, 360.0) + 360.0, 360.0);
    const bool swapDimensions = (std::abs(normAngle - 90.0) < 1e-4 || std::abs(normAngle - 270.0) < 1e-4);
    if (swapDimensions) {
        std::swap(tempNewStock.width, tempNewStock.height);
    }

    const auto newBounds = tempNewStock.physicalBounds();
    const core::Point2D newCenter = newBounds.center();
    const double shiftX = newCenter.x - oldCenter.x;
    const double shiftY = newCenter.y - oldCenter.y;

    if (recordUndo) {
        pushUndoState();
    }

    for (auto& layer : m_layers) {
        for (auto& poly : layer.polylines) {
            for (auto& node : poly.nodes()) {
                node.point = node.point.rotate(angleDeg, oldCenter).translate(shiftX, shiftY);
                if (node.hasHandleIn) {
                    node.handleIn = node.handleIn.rotate(angleDeg, oldCenter).translate(shiftX, shiftY);
                }
                if (node.hasHandleOut) {
                    node.handleOut = node.handleOut.rotate(angleDeg, oldCenter).translate(shiftX, shiftY);
                }
            }
        }
    }

    m_stock = tempNewStock;

    emit stockMaterialChanged(m_stock);
    emit vectorsModified();
    update();
}

void Viewport2D::mirrorModel(bool horizontal, bool vertical, bool recordUndo) {
    if (!horizontal && !vertical) return;

    const auto bounds = m_stock.physicalBounds();
    const core::Point2D center = bounds.center();
    const double cx = center.x;
    const double cy = center.y;

    if (recordUndo) {
        pushUndoState();
    }

    for (auto& layer : m_layers) {
        for (auto& poly : layer.polylines) {
            for (auto& node : poly.nodes()) {
                if (horizontal) {
                    node.point.x = 2.0 * cx - node.point.x;
                    if (node.hasHandleIn)  node.handleIn.x  = 2.0 * cx - node.handleIn.x;
                    if (node.hasHandleOut) node.handleOut.x = 2.0 * cx - node.handleOut.x;
                }
                if (vertical) {
                    node.point.y = 2.0 * cy - node.point.y;
                    if (node.hasHandleIn)  node.handleIn.y  = 2.0 * cy - node.handleIn.y;
                    if (node.hasHandleOut) node.handleOut.y = 2.0 * cy - node.handleOut.y;
                }
                if (horizontal != vertical && node.outgoingSpan == core::SegmentType::Arc) {
                    node.bulge = -node.bulge;
                }
            }
        }
    }

    emit stockMaterialChanged(m_stock);
    emit vectorsModified();
    update();
}

void Viewport2D::invertModelZ() {
    pushUndoState();
    emit stockMaterialChanged(m_stock);
    emit vectorsModified();
    update();
}

void Viewport2D::updateToolCursor() {
    if (m_currentTool == CanvasTool::NodeEdit) {
        setCursor(m_nodeEditCursor);
    } else if (m_currentTool == CanvasTool::Select || m_currentTool == CanvasTool::Transform) {
        setCursor(m_selectCursor);
    } else if (m_currentTool == CanvasTool::TransformBitmap) {
        setCursor(Qt::ArrowCursor);
    } else if (m_currentTool == CanvasTool::Trim) {
        setCursor(m_trimCursor);
    } else {
        setCursor(Qt::CrossCursor);
    }
}

void Viewport2D::setCanvasTool(CanvasTool tool) {
    const bool changed = (m_currentTool != tool);
    const bool leavingBitmapTransform = (m_currentTool == CanvasTool::TransformBitmap && tool != CanvasTool::TransformBitmap);
    m_currentTool = tool;
    m_isDrawing = false;
    m_arcStep = 0;
    m_singleLineStep = 0;
    m_currentLinePoly.clear();
    m_selectedNodeIndex = -1;
    m_selectedNodeIndices.clear();
    m_selectedNodeRefs.clear();
    m_nodeDragSnapshots.clear();
    m_isDraggingNode = false;
    m_isDraggingVector = false;
    m_hoverFilletLayerIdx = -1;
    m_hoverFilletPolyIdx = -1;
    if (tool != CanvasTool::Transform) {
        m_activeTransformHandle = TransformHandle::None;
    }
    if (tool != CanvasTool::TransformBitmap) {
        m_activeBitmapHandle = TransformHandle::None;
        if (leavingBitmapTransform) {
            bool anyUnlocked = false;
            for (auto& bmp : m_bitmapLayers) {
                if (!bmp.locked) {
                    bmp.locked = true;
                    anyUnlocked = true;
                }
            }
            if (anyUnlocked) {
                emit bitmapLayersChanged(m_bitmapLayers, m_activeBitmapLayerIndex);
            }
        }
    }
    if (!isCreationTool(tool)) {
        discardDraftShape();
    }
    clearInteractiveTransformPreview();
    clearInteractiveMirrorPreview();
    if (tool == CanvasTool::Select) {
        clearInteractiveTextPreview();
    }
    if (tool != CanvasTool::Measure) {
        m_isMeasuring = false;
        m_hasMeasurement = false;
    }
    if (tool != CanvasTool::Trim) {
        m_hasTrimPreview = false;
        m_trimPreviewPiece.clear();
    }
    if (tool != CanvasTool::Slice) {
        m_isSlicing = false;
    }
    if (tool != CanvasTool::Fillet) {
        m_extendFirstLayerIdx = -1;
        m_extendFirstPolyIdx = -1;
        m_extendFirstNodeIdx = -1;
    }
    if (tool != CanvasTool::EditBridges) {
        m_hoverBridgeLayer = -1;
        m_hoverBridgePoly = -1;
        m_hoverBridgeIdx = -1;
        m_hoverBridgeDragMode = BridgeDragMode::None;
        m_activeBridgeLayer = -1;
        m_activeBridgePoly = -1;
        m_activeBridgeIdx = -1;
        m_activeBridgeDragMode = BridgeDragMode::None;
    }

    updateToolCursor();

    update();
    if (changed) {
        emit toolChanged(tool);
    }
}

void Viewport2D::clearMeasurement() {
    m_isMeasuring = false;
    m_hasMeasurement = false;
    update();
}

void Viewport2D::setVectorDoctorReport(const geometry::DiagnosticReport& report) {
    m_vectorDoctorReport = report;
    m_showVectorDoctorMarkers = true;
    update();
}

void Viewport2D::clearVectorDoctorReport() {
    m_showVectorDoctorMarkers = false;
    update();
}

core::VectorLayer& Viewport2D::currentLayer() {
    if (m_layers.empty()) {
        core::VectorLayer defaultLayer;
        defaultLayer.name = "Layer 1";
        defaultLayer.color = "#000000";
        m_layers.push_back(defaultLayer);
    }
    const size_t targetLayer = (m_activeLayerIndex < m_layers.size()) ? m_activeLayerIndex : 0;
    return m_layers[targetLayer];
}

const core::VectorLayer& Viewport2D::currentLayer() const {
    if (m_layers.empty()) {
        static const core::VectorLayer s_emptyLayer{};
        return s_emptyLayer;
    }
    const size_t targetLayer = (m_activeLayerIndex < m_layers.size()) ? m_activeLayerIndex : 0;
    return m_layers[targetLayer];
}

void Viewport2D::setActiveLayerIndex(size_t index) {
    if (m_layers.empty()) return;
    const size_t clamped = (index < m_layers.size()) ? index : (m_layers.size() - 1);
    if (m_activeLayerIndex != clamped) {
        m_activeLayerIndex = clamped;
        m_selectedLayerIndex = static_cast<int>(clamped);
        m_selectedPolylineIndices.clear();
        m_selectedPolylineIndex = -1;
        emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
        update();
    }
}

void Viewport2D::moveToLayer(size_t targetLayerIndex) {
    if (m_layers.empty() || targetLayerIndex >= m_layers.size()) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty()) return;

    pushUndoState();

    auto& dstPolys = m_layers[targetLayerIndex].polylines;
    std::map<size_t, std::vector<size_t>> layerPolyMap;
    for (const auto& ref : refs) {
        if (ref.layerIndex != targetLayerIndex) {
            layerPolyMap[ref.layerIndex].push_back(ref.polylineIndex);
        }
    }
    if (layerPolyMap.empty()) return;

    std::vector<core::Polyline> movedPolys;
    for (auto& [srcLayerIdx, polyIndices] : layerPolyMap) {
        std::sort(polyIndices.rbegin(), polyIndices.rend());
        for (size_t pIdx : polyIndices) {
            if (pIdx < m_layers[srcLayerIdx].polylines.size()) {
                movedPolys.push_back(std::move(m_layers[srcLayerIdx].polylines[pIdx]));
                m_layers[srcLayerIdx].polylines.erase(m_layers[srcLayerIdx].polylines.begin() + pIdx);
            }
        }
    }
    std::reverse(movedPolys.begin(), movedPolys.end());

    const size_t startIndex = dstPolys.size();
    std::vector<int> newIndices;
    newIndices.reserve(movedPolys.size());
    for (size_t i = 0; i < movedPolys.size(); ++i) {
        dstPolys.push_back(std::move(movedPolys[i]));
        newIndices.push_back(static_cast<int>(startIndex + i));
    }

    m_activeLayerIndex = targetLayerIndex;
    m_selectedLayerIndex = static_cast<int>(targetLayerIndex);
    m_selectedPolylineIndices = newIndices;
    m_multiSelectedPolys.clear();
    m_selectedPolylineIndex = newIndices.empty() ? -1 : newIndices.front();

    emit activeLayerChanged(m_activeLayerIndex);
    emit vectorsModified();

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : m_selectedPolylineIndices) {
        const auto& poly = dstPolys[idx];
        totalBbox.expandToInclude(poly.boundingBox());
        totalNodes += poly.pointCount();
        totalLen += poly.totalLength();
    }
    emit selectionChanged(totalBbox, totalNodes, totalLen, m_selectedPolylineIndices.size() == 1 ? dstPolys[m_selectedPolylineIndex].isClosed() : false);
    update();
}

void Viewport2D::copyToLayer(size_t targetLayerIndex) {
    if (m_layers.empty() || targetLayerIndex >= m_layers.size()) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty()) return;

    pushUndoState();

    auto& dstPolys = m_layers[targetLayerIndex].polylines;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            dstPolys.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }

    emit vectorsModified();
    update();
}

void Viewport2D::createLayerAndMoveSelected(const QString& name) {
    core::VectorLayer newLayer;
    newLayer.name = name.toStdString();
    newLayer.color = "#000000";
    m_layers.push_back(newLayer);
    moveToLayer(m_layers.size() - 1);
}

void Viewport2D::createLayerAndCopySelected(const QString& name) {
    core::VectorLayer newLayer;
    newLayer.name = name.toStdString();
    newLayer.color = "#000000";
    m_layers.push_back(newLayer);
    copyToLayer(m_layers.size() - 1);
}

void Viewport2D::setLayers(const std::vector<core::VectorLayer>& layers, bool clearUndo) {
    m_layers = layers;
    if (m_activeLayerIndex >= m_layers.size() && !m_layers.empty()) {
        m_activeLayerIndex = m_layers.size() - 1;
    }
    m_selectedLayerIndex = static_cast<int>(m_activeLayerIndex);
    m_selectedPolylineIndex = -1;
    m_selectedNodeIndex = -1;
    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys.clear();
    if (clearUndo) {
        m_undoHistory.clear();
        m_redoHistory.clear();
    }
    update();
}

void Viewport2D::setToolpaths(const std::vector<cam::Toolpath>& toolpaths) {
    m_toolpaths = toolpaths;
    update();
}

void Viewport2D::setSelectedToolpath(int id) {
    if (m_selectedToolpathId != id) {
        m_selectedToolpathId = id;
        update();
    }
}

void Viewport2D::applyPreferences() {
    const auto& d = core::AppSettings::instance().data();
    m_snapTolerancePx = d.snapTolerancePx;
    m_snapEndpoints = d.snapEndpoints;
    m_snapMidpoints = d.snapMidpoints;
    m_snapCenters = d.snapCenters;
    m_snapGuidelines = d.snapGuidelines;
    m_nudgeMode = d.nudgeMode;
    m_nudgeStepMm = d.nudgeStepMm;
    m_nudgeFineStepMm = d.nudgeFineStepMm;
    m_nudgeCoarseStepMm = d.nudgeCoarseStepMm;
    m_gridSpacingMode = d.gridSpacingMode;
    m_displayUnit = d.displayUnit;
    m_maxUndoSteps = static_cast<size_t>(std::max(1, d.maxVectorUndoSteps));
    update();
}

void Viewport2D::pushUndoState() {
    m_undoHistory.push_back({m_layers, m_stock, m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked});
    while (m_undoHistory.size() > m_maxUndoSteps) {
        m_undoHistory.erase(m_undoHistory.begin());
    }
    m_redoHistory.clear();
    emit undoStatePushed();
}

void Viewport2D::undo() {
    if (m_undoHistory.empty()) return;
    m_redoHistory.push_back({m_layers, m_stock, m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked});
    const auto state = m_undoHistory.back();
    m_undoHistory.pop_back();

    m_layers = state.layers;
    const bool stockChanged = (m_stock != state.stock);
    m_stock = state.stock;

    m_hGuidelines = state.hGuidelines;
    m_vGuidelines = state.vGuidelines;
    m_hGuidelinesLocked = state.hGuidelinesLocked;
    m_vGuidelinesLocked = state.vGuidelinesLocked;
    emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);

    if (m_activeLayerIndex >= m_layers.size() && !m_layers.empty()) {
        m_activeLayerIndex = m_layers.size() - 1;
    }
    m_selectedPolylineIndex = -1;
    m_selectedNodeIndex = -1;
    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys.clear();
    m_selectedGuidelineType = SelectedGuidelineType::None;
    emit activeLayerChanged(m_activeLayerIndex);
    emit vectorsModified();
    emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
    if (stockChanged) {
        emit stockMaterialChanged(m_stock);
    }
    update();
}

void Viewport2D::redo() {
    if (m_redoHistory.empty()) return;
    m_undoHistory.push_back({m_layers, m_stock, m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked});
    const auto state = m_redoHistory.back();
    m_redoHistory.pop_back();

    m_layers = state.layers;
    const bool stockChanged = (m_stock != state.stock);
    m_stock = state.stock;

    m_hGuidelines = state.hGuidelines;
    m_vGuidelines = state.vGuidelines;
    m_hGuidelinesLocked = state.hGuidelinesLocked;
    m_vGuidelinesLocked = state.vGuidelinesLocked;
    emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);

    if (m_activeLayerIndex >= m_layers.size() && !m_layers.empty()) {
        m_activeLayerIndex = m_layers.size() - 1;
    }
    m_selectedPolylineIndex = -1;
    m_selectedNodeIndex = -1;
    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys.clear();
    m_selectedGuidelineType = SelectedGuidelineType::None;
    emit activeLayerChanged(m_activeLayerIndex);
    emit vectorsModified();
    emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
    if (stockChanged) {
        emit stockMaterialChanged(m_stock);
    }
    update();
}

void Viewport2D::copySelected() {
    m_clipboardPolylines.clear();
    if (m_layers.empty()) return;
    const auto refs = selectedVectorRefs();
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            m_clipboardPolylines.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }
}

void Viewport2D::cutSelected() {
    copySelected();
    deleteSelected();
}

void Viewport2D::paste() {
    if (m_clipboardPolylines.empty() || m_layers.empty()) return;
    pushUndoState();

    auto& polys = currentLayer().polylines;
    const size_t startIndex = polys.size();
    std::vector<int> newIndices;

    for (size_t i = 0; i < m_clipboardPolylines.size(); ++i) {
        polys.push_back(m_clipboardPolylines[i]);
        newIndices.push_back(static_cast<int>(startIndex + i));
    }

    selectGeneratedIndicesOnActiveLayer(newIndices, false);

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : m_selectedPolylineIndices) {
        if (idx >= 0 && static_cast<size_t>(idx) < polys.size()) {
            totalBbox.expandToInclude(polys[idx].boundingBox());
            totalNodes += polys[idx].pointCount();
            totalLen += polys[idx].totalLength();
        }
    }

    emit vectorsModified();
    emit selectionChanged(totalBbox, totalNodes, totalLen, !m_selectedPolylineIndices.empty());
    update();
}

void Viewport2D::selectAll() {
    if (m_layers.empty()) return;
    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys.clear();
    m_selectedNodeIndex = -1;

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;

    if (m_multiLayerSelectionEnabled) {
        for (size_t l = 0; l < m_layers.size(); ++l) {
            if (!m_layers[l].visible || m_layers[l].locked) continue;
            for (size_t i = 0; i < m_layers[l].polylines.size(); ++i) {
                m_multiSelectedPolys.push_back({l, i});
                const auto& poly = m_layers[l].polylines[i];
                totalBbox.expandToInclude(poly.boundingBox());
                totalNodes += poly.pointCount();
                totalLen += poly.totalLength();
            }
        }
        if (!m_multiSelectedPolys.empty()) {
            m_selectedLayerIndex = static_cast<int>(m_multiSelectedPolys.front().layerIndex);
            m_selectedPolylineIndex = static_cast<int>(m_multiSelectedPolys.front().polylineIndex);
        } else {
            m_selectedLayerIndex = -1;
            m_selectedPolylineIndex = -1;
        }
    } else {
        auto& polys = currentLayer().polylines;
        for (size_t i = 0; i < polys.size(); ++i) {
            m_selectedPolylineIndices.push_back(static_cast<int>(i));
            const auto& poly = polys[i];
            totalBbox.expandToInclude(poly.boundingBox());
            totalNodes += poly.pointCount();
            totalLen += poly.totalLength();
        }
        m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();
        m_selectedLayerIndex = static_cast<int>(m_activeLayerIndex);
    }

    const size_t totalSelectedCount = m_selectedPolylineIndices.size() + m_multiSelectedPolys.size();
    const bool isClosed = (totalSelectedCount == 1 && activeSelectedPolyline()) ? activeSelectedPolyline()->isClosed() : false;
    emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
    update();
}

void Viewport2D::selectAllOnLayer(size_t layerIndex) {
    if (layerIndex >= m_layers.size() || m_layers[layerIndex].polylines.empty()) {
        clearSelection();
        return;
    }

    clearSelection();
    std::vector<MultiLayerVectorRef> refs;
    refs.reserve(m_layers[layerIndex].polylines.size());
    for (size_t i = 0; i < m_layers[layerIndex].polylines.size(); ++i) {
        refs.push_back({layerIndex, i});
    }

    m_activeLayerIndex = layerIndex;
    setSelectedVectorRefs(refs);
    emit activeLayerChanged(layerIndex);
    update();
}

void Viewport2D::setInteractiveTextPreview(const std::vector<core::Polyline>& previewPolys, const core::Point2D& origin, bool active) {
    m_showTextPreview = active;
    m_textPreviewPolys = previewPolys;
    m_textPreviewOrigin = origin;
    update();
}

void Viewport2D::clearInteractiveTextPreview() {
    m_showTextPreview = false;
    m_textPreviewPolys.clear();
    update();
}

void Viewport2D::setDraftRectangle(double width, double height, double cornerRadius, double cx, double cy) {
    if (m_currentTool != CanvasTool::DrawRectangle) return;
    m_draftShape.type = DraftShapeType::Rectangle;
    m_draftShape.rectWidth = std::max(0.0, width);
    m_draftShape.rectHeight = std::max(0.0, height);
    m_draftShape.rectCornerRadius = std::max(0.0, cornerRadius);
    m_draftShape.rectCenterX = cx;
    m_draftShape.rectCenterY = cy;
    m_draftShape.active = (m_draftShape.rectWidth > 0.01 && m_draftShape.rectHeight > 0.01);
    update();
}

void Viewport2D::setDraftCircle(double radius, double cx, double cy) {
    if (m_currentTool != CanvasTool::DrawCircle) return;
    m_draftShape.type = DraftShapeType::Circle;
    m_draftShape.circleRadius = std::max(0.0, radius);
    m_draftShape.circleCenterX = cx;
    m_draftShape.circleCenterY = cy;
    m_draftShape.active = (m_draftShape.circleRadius > 0.01);
    update();
}

void Viewport2D::setDraftEllipse(double rx, double ry, double cx, double cy, double angleDeg) {
    if (m_currentTool != CanvasTool::DrawEllipse) return;
    m_draftShape.type = DraftShapeType::Ellipse;
    m_draftShape.ellipseRx = std::max(0.0, rx);
    m_draftShape.ellipseRy = std::max(0.0, ry);
    m_draftShape.ellipseCenterX = cx;
    m_draftShape.ellipseCenterY = cy;
    m_draftShape.ellipseAngle = angleDeg;
    m_draftShape.active = (m_draftShape.ellipseRx > 0.01 && m_draftShape.ellipseRy > 0.01);
    update();
}

void Viewport2D::setDraftPolygon(size_t sides, double radius, double cx, double cy, double angleDeg) {
    if (m_currentTool != CanvasTool::DrawPolygon) return;
    m_draftShape.type = DraftShapeType::Polygon;
    m_draftShape.polygonSides = std::clamp(sides, static_cast<size_t>(3), static_cast<size_t>(64));
    m_draftShape.polygonRadius = std::max(0.0, radius);
    m_draftShape.polygonCenterX = cx;
    m_draftShape.polygonCenterY = cy;
    m_draftShape.polygonAngle = angleDeg;
    m_draftShape.active = (m_draftShape.polygonRadius > 0.01);
    update();
}

void Viewport2D::setDraftStar(size_t points, double rOuter, double rInner, double cx, double cy, double angleDeg) {
    if (m_currentTool != CanvasTool::DrawStar) return;
    m_draftShape.type = DraftShapeType::Star;
    m_draftShape.starPoints = std::clamp(points, static_cast<size_t>(3), static_cast<size_t>(64));
    m_draftShape.starRadiusOuter = std::max(0.0, rOuter);
    m_draftShape.starRadiusInner = std::max(0.0, rInner);
    m_draftShape.starCenterX = cx;
    m_draftShape.starCenterY = cy;
    m_draftShape.starAngle = angleDeg;
    m_draftShape.active = (m_draftShape.starRadiusOuter > 0.01);
    update();
}

void Viewport2D::setDraftArc(double radius, double startAngleDeg, double endAngleDeg, double cx, double cy) {
    if (m_currentTool != CanvasTool::DrawArc) return;
    m_isDrawing = false;
    m_arcStep = 0;
    m_draftShape.type = DraftShapeType::Arc;
    m_draftShape.arcRadius = std::max(0.0, radius);
    m_draftShape.arcStartAngle = startAngleDeg;
    m_draftShape.arcEndAngle = endAngleDeg;
    m_draftShape.arcCenterX = cx;
    m_draftShape.arcCenterY = cy;
    m_draftShape.active = (m_draftShape.arcRadius > 0.01);
    update();
}

void Viewport2D::setDraftLine(double startX, double startY, double lengthMm, double angleDeg, double endX, double endY) {
    m_isDrawing = false;
    m_singleLineStep = 0;
    m_draftShape.type = DraftShapeType::Line;
    m_draftShape.lineStartX = startX;
    m_draftShape.lineStartY = startY;
    m_draftShape.lineLength = lengthMm;
    m_draftShape.lineAngle = angleDeg;
    m_draftShape.lineEndX = endX;
    m_draftShape.lineEndY = endY;
    m_draftShape.active = (lengthMm > 0.01);
    update();
}

void Viewport2D::commitDraftShape() {
    if (!m_draftShape.active) return;
    if (m_draftShape.type == DraftShapeType::Line) {
        if (m_draftShape.lineLength > 0.01) {
            core::Polyline poly;
            poly.addPoint(core::Point2D(m_draftShape.lineStartX, m_draftShape.lineStartY));
            poly.addPoint(core::Point2D(m_draftShape.lineEndX, m_draftShape.lineEndY));
            poly.setClosed(false);
            addPolyline(poly);
        }
    } else if (m_draftShape.type == DraftShapeType::Rectangle) {
        if (m_draftShape.rectWidth > 0.01 && m_draftShape.rectHeight > 0.01) {
            const core::Point2D origin(
                m_draftShape.rectCenterX - m_draftShape.rectWidth * 0.5,
                m_draftShape.rectCenterY - m_draftShape.rectHeight * 0.5
            );
            core::Polyline poly = geometry::createRectangle(
                origin,
                m_draftShape.rectWidth,
                m_draftShape.rectHeight,
                m_draftShape.rectCornerRadius,
                geometry::CornerType::Fillet
            );
            addPolyline(poly);
        }
    } else if (m_draftShape.type == DraftShapeType::Circle) {
        if (m_draftShape.circleRadius > 0.01) {
            const core::Point2D center(m_draftShape.circleCenterX, m_draftShape.circleCenterY);
            addPolyline(core::Polyline::createCircle(center, m_draftShape.circleRadius));
        }
    } else if (m_draftShape.type == DraftShapeType::Ellipse) {
        if (m_draftShape.ellipseRx > 0.01 && m_draftShape.ellipseRy > 0.01) {
            const core::Point2D center(m_draftShape.ellipseCenterX, m_draftShape.ellipseCenterY);
            addPolyline(core::Polyline::createEllipse(center, m_draftShape.ellipseRx, m_draftShape.ellipseRy, m_draftShape.ellipseAngle));
        }
    } else if (m_draftShape.type == DraftShapeType::Polygon) {
        if (m_draftShape.polygonRadius > 0.01) {
            const core::Point2D center(m_draftShape.polygonCenterX, m_draftShape.polygonCenterY);
            addPolyline(core::Polyline::createPolygon(center, m_draftShape.polygonSides, m_draftShape.polygonRadius, m_draftShape.polygonAngle));
        }
    } else if (m_draftShape.type == DraftShapeType::Star) {
        if (m_draftShape.starRadiusOuter > 0.01) {
            const core::Point2D center(m_draftShape.starCenterX, m_draftShape.starCenterY);
            addPolyline(core::Polyline::createStar(center, m_draftShape.starPoints, m_draftShape.starRadiusOuter, m_draftShape.starRadiusInner, m_draftShape.starAngle));
        }
    } else if (m_draftShape.type == DraftShapeType::Arc) {
        if (m_draftShape.arcRadius > 0.01) {
            const core::Point2D center(m_draftShape.arcCenterX, m_draftShape.arcCenterY);
            const double a1Rad = m_draftShape.arcStartAngle * (std::numbers::pi / 180.0);
            const double a2Rad = m_draftShape.arcEndAngle * (std::numbers::pi / 180.0);
            addPolyline(core::Polyline::createArc(center, m_draftShape.arcRadius, a1Rad, a2Rad));
        }
    }
    m_draftShape.active = false;
    m_isDrawing = false;
    update();
}

void Viewport2D::discardDraftShape() {
    m_draftShape.active = false;
    m_isDrawing = false;
    update();
}

void Viewport2D::selectGeneratedIndicesOnActiveLayer(const std::vector<int>& newIndices, bool returnFromTransformToSelect) {
    m_multiSelectedPolys.clear();
    m_selectedPolylineIndices = newIndices;
    m_selectedLayerIndex = static_cast<int>(m_activeLayerIndex);
    m_selectedPolylineIndex = newIndices.empty() ? -1 : newIndices.front();
    m_hasCustomPivot = false;
    if (returnFromTransformToSelect && m_currentTool == CanvasTool::Transform) {
        setCanvasTool(CanvasTool::Select);
    }
}

void Viewport2D::addPolyline(const core::Polyline& polyline) {
    pushUndoState();
    auto& layer = currentLayer();
    layer.polylines.push_back(polyline);
    const int idx = static_cast<int>(layer.polylines.size()) - 1;
    selectGeneratedIndicesOnActiveLayer({idx}, false);
    emit vectorsModified();

    const auto& poly = layer.polylines.back();
    emit selectionChanged(poly.boundingBox(), poly.pointCount(), poly.totalLength(), poly.isClosed());
    update();
}

void Viewport2D::addPolylines(const std::vector<core::Polyline>& polylines) {
    if (polylines.empty()) return;
    pushUndoState();
    auto& layer = currentLayer();
    std::vector<int> newIndices;
    newIndices.reserve(polylines.size());
    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& poly : polylines) {
        layer.polylines.push_back(poly);
        const int idx = static_cast<int>(layer.polylines.size()) - 1;
        newIndices.push_back(idx);
        totalBbox.expandToInclude(poly.boundingBox());
        totalNodes += poly.pointCount();
        totalLen += poly.totalLength();
    }
    selectGeneratedIndicesOnActiveLayer(newIndices, true);
    emit vectorsModified();
    emit selectionChanged(totalBbox, totalNodes, totalLen, polylines.size() == 1 ? polylines.front().isClosed() : false);
    update();
}

void Viewport2D::replacePolylinesByGroupId(int groupId, const std::vector<core::Polyline>& newPolys) {
    if (groupId <= 0) return;
    pushUndoState();
    auto& layer = currentLayer();
    std::vector<core::Polyline> kept;
    kept.reserve(layer.polylines.size());
    for (const auto& p : layer.polylines) {
        if (p.groupId() != groupId) {
            kept.push_back(p);
        }
    }
    std::vector<int> newIndices;
    newIndices.reserve(newPolys.size());
    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& poly : newPolys) {
        kept.push_back(poly);
        const int idx = static_cast<int>(kept.size()) - 1;
        newIndices.push_back(idx);
        totalBbox.expandToInclude(poly.boundingBox());
        totalNodes += poly.pointCount();
        totalLen += poly.totalLength();
    }
    layer.polylines = std::move(kept);
    selectGeneratedIndicesOnActiveLayer(newIndices, true);
    emit vectorsModified();
    emit selectionChanged(totalBbox, totalNodes, totalLen, newPolys.size() == 1 ? newPolys.front().isClosed() : false);
    update();
}

void Viewport2D::clearSelection() {
    const bool hadSelection = !m_selectedPolylineIndices.empty() ||
                              (m_selectedPolylineIndex >= 0) ||
                              !m_multiSelectedPolys.empty() ||
                              (m_selectedNodeIndex >= 0);
    m_selectedPolylineIndices.clear();
    m_selectedPolylineIndex = -1;
    m_multiSelectedPolys.clear();
    m_selectedNodeIndex = -1;
    m_selectedNodeIndices.clear();
    m_selectedNodeRefs.clear();
    m_nodeDragSnapshots.clear();
    m_isBoxSelectingNodes = false;
    m_isDraggingNode = false;
    m_isDraggingVector = false;
    m_hasCustomPivot = false;
    m_dragInitialPolys.clear();
    m_multiDragInitialPolys.clear();
    if (m_offsetPreviewActive) {
        m_offsetPreviewPolys.clear();
    }
    if (m_booleanPreviewActive) {
        m_booleanPreviewPolys.clear();
    }
    clearInteractiveJoinPreview();
    clearInteractiveClosePreview();
    if (hadSelection) {
        emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
    }
    update();
}

void Viewport2D::setSelectedPolylineIndex(int idx) {
    if (idx < 0) {
        clearSelection();
        return;
    }
    setSelectedPolylineIndices({idx});
}

void Viewport2D::setSelectedPolylineIndices(const std::vector<int>& indices) {
    m_selectedPolylineIndices = indices;
    m_selectedPolylineIndex = indices.empty() ? -1 : indices.front();
    m_selectedNodeIndex = -1;
    m_selectedNodeIndices.clear();
    m_selectedNodeRefs.clear();
    m_nodeDragSnapshots.clear();
    m_multiSelectedPolys.clear();

    if (m_layers.empty() || m_activeLayerIndex >= m_layers.size() || indices.empty()) {
        emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
    } else {
        const auto& layer = m_layers[m_activeLayerIndex];
        core::BoundingBox2D totalBbox;
        size_t totalNodes = 0;
        double totalLen = 0.0;
        for (int idx : indices) {
            if (idx >= 0 && static_cast<size_t>(idx) < layer.polylines.size()) {
                const auto& poly = layer.polylines[idx];
                totalBbox.expandToInclude(poly.boundingBox());
                totalNodes += poly.nodes().size();
                totalLen += poly.totalLength();
            }
        }
        emit selectionChanged(totalBbox, totalNodes, totalLen, indices.size() == 1 ? layer.polylines[indices.front()].isClosed() : false);
        if (m_selectedPolylineIndex >= 0 && static_cast<size_t>(m_selectedPolylineIndex) < layer.polylines.size()) {
            const int gid = layer.polylines[m_selectedPolylineIndex].groupId();
            if (gid > 0) {
                emit textEntitySelected(gid);
            }
        }
    }

    if (m_offsetPreviewActive) {
        const auto refs = selectedVectorRefs();
        if (refs.empty() || m_offsetPreviewDistance <= 1e-6) {
            m_offsetPreviewPolys.clear();
        } else {
            m_offsetPreviewPolys = calculateOffsetPolylines(refs, m_offsetPreviewDistance, m_offsetPreviewDir, m_offsetPreviewCorner, m_offsetPreviewSharp, m_offsetPreviewTolerance);
        }
    }
    if (m_booleanPreviewActive) {
        m_booleanPreviewPolys = calculateBooleanPolylines(m_booleanPreviewOp);
    }

    update();
}

void Viewport2D::handleEscape() {
    clearInteractiveTextPreview();
    clearInteractiveOffsetPreview();
    clearInteractiveVectorizePreview();
    clearInteractiveHalftonePreview();
    clearInteractiveBooleanPreview();
    clearInteractiveJoinPreview();
    clearInteractiveClosePreview();
    discardDraftShape();
    if (m_isDrawing) {
        m_isDrawing = false;
        m_currentLinePoly.clear();
        m_arcStep = 0;
    }
    if (m_isSlicing) {
        m_isSlicing = false;
    }
    if (m_isMeasuring) {
        m_isMeasuring = false;
        m_hasMeasurement = false;
    }
    if (m_isPickingSequenceGuide) {
        m_isPickingSequenceGuide = false;
    }
    if (m_showVectorDoctorMarkers) {
        clearVectorDoctorReport();
    }
    clearNodeSelection();
    clearSelection();
    if (m_currentTool != CanvasTool::Select) {
        setCanvasTool(CanvasTool::Select);
    } else {
        emit toolChanged(CanvasTool::Select);
    }
    emit escapePressed();
}

std::vector<Viewport2D::MultiLayerVectorRef> Viewport2D::selectedVectorRefs() const {
    if (!m_multiSelectedPolys.empty()) {
        std::vector<MultiLayerVectorRef> validRefs;
        validRefs.reserve(m_multiSelectedPolys.size());
        for (const auto& ref : m_multiSelectedPolys) {
            if (ref.layerIndex < m_layers.size() && !m_layers[ref.layerIndex].locked &&
                ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                validRefs.push_back(ref);
            }
        }
        return validRefs;
    }
    std::vector<MultiLayerVectorRef> refs;
    if (m_selectedPolylineIndices.empty() && m_selectedPolylineIndex >= 0) {
        const size_t lIdx = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                            ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;
        if (lIdx < m_layers.size() && !m_layers[lIdx].locked &&
            static_cast<size_t>(m_selectedPolylineIndex) < m_layers[lIdx].polylines.size()) {
            refs.push_back({lIdx, static_cast<size_t>(m_selectedPolylineIndex)});
        }
    } else {
        const size_t lIdx = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                            ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;
        if (lIdx < m_layers.size() && !m_layers[lIdx].locked) {
            for (int idx : m_selectedPolylineIndices) {
                if (idx >= 0 && static_cast<size_t>(idx) < m_layers[lIdx].polylines.size()) {
                    refs.push_back({lIdx, static_cast<size_t>(idx)});
                }
            }
        }
    }
    return refs;
}

bool Viewport2D::isVectorSelected(size_t layerIdx, size_t polylineIdx) const {
    if (!m_multiSelectedPolys.empty()) {
        return std::any_of(m_multiSelectedPolys.begin(), m_multiSelectedPolys.end(),
                           [layerIdx, polylineIdx](const auto& ref) {
                               return ref.layerIndex == layerIdx && ref.polylineIndex == polylineIdx;
                           });
    }
    const size_t targetLayer = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                               ? static_cast<size_t>(m_selectedLayerIndex)
                               : m_activeLayerIndex;
    if (layerIdx != targetLayer) {
        return false;
    }
    if (!m_selectedPolylineIndices.empty()) {
        return std::find(m_selectedPolylineIndices.begin(), m_selectedPolylineIndices.end(),
                         static_cast<int>(polylineIdx)) != m_selectedPolylineIndices.end();
    }
    return m_selectedPolylineIndex >= 0 && static_cast<size_t>(m_selectedPolylineIndex) == polylineIdx;
}

void Viewport2D::setSelectedVectorRefs(const std::vector<MultiLayerVectorRef>& refs) {
    clearSelection();
    if (refs.empty() || m_layers.empty()) {
        update();
        return;
    }

    std::vector<MultiLayerVectorRef> validRefs;
    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    bool allClosed = true;

    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            validRefs.push_back(ref);
            const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            totalBbox.expandToInclude(poly.boundingBox());
            totalNodes += poly.pointCount();
            totalLen += poly.totalLength();
            if (!poly.isClosed()) allClosed = false;
        }
    }

    if (validRefs.empty()) {
        update();
        return;
    }

    if (validRefs.size() == 1) {
        m_selectedLayerIndex = static_cast<int>(validRefs.front().layerIndex);
        m_selectedPolylineIndex = static_cast<int>(validRefs.front().polylineIndex);
        m_selectedPolylineIndices = { m_selectedPolylineIndex };
        m_multiSelectedPolys.clear();
    } else {
        m_multiSelectedPolys = validRefs;
        m_selectedLayerIndex = static_cast<int>(validRefs.front().layerIndex);
        m_selectedPolylineIndex = static_cast<int>(validRefs.front().polylineIndex);
        m_selectedPolylineIndices.clear();
        for (const auto& r : validRefs) {
            if (r.layerIndex == static_cast<size_t>(m_selectedLayerIndex)) {
                m_selectedPolylineIndices.push_back(static_cast<int>(r.polylineIndex));
            }
        }
    }

    emit selectionChanged(totalBbox, totalNodes, totalLen, allClosed);
    update();
}

core::Polyline* Viewport2D::activeSelectedPolyline() {
    if (m_layers.empty()) return nullptr;
    if (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size()) {
        auto& layer = m_layers[static_cast<size_t>(m_selectedLayerIndex)];
        if (!layer.locked && m_selectedPolylineIndex >= 0 &&
            static_cast<size_t>(m_selectedPolylineIndex) < layer.polylines.size()) {
            return &layer.polylines[static_cast<size_t>(m_selectedPolylineIndex)];
        }
    }
    if (!m_multiSelectedPolys.empty()) {
        const auto& ref = m_multiSelectedPolys.back();
        if (ref.layerIndex < m_layers.size() && !m_layers[ref.layerIndex].locked &&
            ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            return &m_layers[ref.layerIndex].polylines[ref.polylineIndex];
        }
    }
    if (m_activeLayerIndex < m_layers.size()) {
        auto& actLayer = m_layers[m_activeLayerIndex];
        if (!actLayer.locked && m_selectedPolylineIndex >= 0 &&
            static_cast<size_t>(m_selectedPolylineIndex) < actLayer.polylines.size()) {
            return &actLayer.polylines[static_cast<size_t>(m_selectedPolylineIndex)];
        }
    }
    return nullptr;
}

const core::Polyline* Viewport2D::activeSelectedPolyline() const {
    if (m_layers.empty()) return nullptr;
    if (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size()) {
        const auto& layer = m_layers[static_cast<size_t>(m_selectedLayerIndex)];
        if (!layer.locked && m_selectedPolylineIndex >= 0 &&
            static_cast<size_t>(m_selectedPolylineIndex) < layer.polylines.size()) {
            return &layer.polylines[static_cast<size_t>(m_selectedPolylineIndex)];
        }
    }
    if (!m_multiSelectedPolys.empty()) {
        const auto& ref = m_multiSelectedPolys.back();
        if (ref.layerIndex < m_layers.size() && !m_layers[ref.layerIndex].locked &&
            ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            return &m_layers[ref.layerIndex].polylines[ref.polylineIndex];
        }
    }
    if (m_activeLayerIndex < m_layers.size()) {
        const auto& actLayer = m_layers[m_activeLayerIndex];
        if (!actLayer.locked && m_selectedPolylineIndex >= 0 &&
            static_cast<size_t>(m_selectedPolylineIndex) < actLayer.polylines.size()) {
            return &actLayer.polylines[static_cast<size_t>(m_selectedPolylineIndex)];
        }
    }
    return nullptr;
}

std::optional<core::Polyline> Viewport2D::selectedPolyline() const {
    const auto* poly = activeSelectedPolyline();
    if (poly) {
        return *poly;
    }
    return std::nullopt;
}

void Viewport2D::mirrorSelectedHorizontal() {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    pushUndoState();
    core::BoundingBox2D totalBbox;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            totalBbox.expandToInclude(m_layers[ref.layerIndex].polylines[ref.polylineIndex].boundingBox());
        }
    }
    if (!totalBbox.isValid) return;
    const double midX = (totalBbox.minPoint.x + totalBbox.maxPoint.x) * 0.5;

    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            for (auto& node : poly.nodes()) {
                node.point.x = midX - (node.point.x - midX);
                if (node.hasHandleIn)  node.handleIn.x  = midX - (node.handleIn.x - midX);
                if (node.hasHandleOut) node.handleOut.x = midX - (node.handleOut.x - midX);
            }
        }
    }
    emit vectorsModified();
    update();
}

void Viewport2D::mirrorSelectedVertical() {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    pushUndoState();
    core::BoundingBox2D totalBbox;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            totalBbox.expandToInclude(m_layers[ref.layerIndex].polylines[ref.polylineIndex].boundingBox());
        }
    }
    if (!totalBbox.isValid) return;
    const double midY = (totalBbox.minPoint.y + totalBbox.maxPoint.y) * 0.5;

    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            for (auto& node : poly.nodes()) {
                node.point.y = midY - (node.point.y - midY);
                if (node.hasHandleIn)  node.handleIn.y  = midY - (node.handleIn.y - midY);
                if (node.hasHandleOut) node.handleOut.y = midY - (node.handleOut.y - midY);
            }
        }
    }
    emit vectorsModified();
    update();
}

void Viewport2D::mirrorSelected(MirrorMode mode, bool copyOriginal, bool joinMirrored) {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    double axisPos = 0.0;
    bool isHorizontal = false;
    auto mirroredPolys = calculateMirrorPolylines(mode, axisPos, isHorizontal);
    if (mirroredPolys.empty()) return;

    pushUndoState();
    clearInteractiveMirrorPreview();

    if (!copyOriginal) {
        for (size_t i = 0; i < refs.size() && i < mirroredPolys.size(); ++i) {
            const auto& ref = refs[i];
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                m_layers[ref.layerIndex].polylines[ref.polylineIndex] = mirroredPolys[i];
            }
        }
    } else {
        auto& dstPolys = currentLayer().polylines;
        const size_t startIndex = dstPolys.size();
        std::vector<int> newIndices;
        std::vector<MultiLayerVectorRef> newRefs;
        for (size_t i = 0; i < mirroredPolys.size(); ++i) {
            dstPolys.push_back(mirroredPolys[i]);
            newIndices.push_back(static_cast<int>(startIndex + i));
            newRefs.push_back({m_activeLayerIndex, startIndex + i});
        }

        if (joinMirrored) {
            std::vector<core::Polyline> toJoin;
            for (const auto& ref : refs) {
                if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                    toJoin.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
                }
            }
            toJoin.insert(toJoin.end(), mirroredPolys.begin(), mirroredPolys.end());
            auto joined = geometry::VectorDoctor::autoJoin(toJoin, 0.05);

            if (joined.size() < toJoin.size()) {
                std::map<size_t, std::vector<size_t>> eraseMap;
                for (const auto& ref : refs) {
                    eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
                }
                for (const auto& ref : newRefs) {
                    eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
                }
                for (auto& [l, pIndices] : eraseMap) {
                    std::sort(pIndices.rbegin(), pIndices.rend());
                    pIndices.erase(std::unique(pIndices.begin(), pIndices.end()), pIndices.end());
                    for (size_t p : pIndices) {
                        if (p < m_layers[l].polylines.size()) {
                            m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
                        }
                    }
                }
                const size_t jStart = dstPolys.size();
                newIndices.clear();
                newRefs.clear();
                for (size_t j = 0; j < joined.size(); ++j) {
                    dstPolys.push_back(joined[j]);
                    newIndices.push_back(static_cast<int>(jStart + j));
                    newRefs.push_back({m_activeLayerIndex, jStart + j});
                }
            }
        }

        selectGeneratedIndicesOnActiveLayer(newIndices, true);
    }

    emit vectorsModified();
    update();
}

void Viewport2D::mirrorSelectedAcrossLine(bool copyOriginal, bool joinMirrored) {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    int lineRefIdx = -1;
    for (int i = static_cast<int>(refs.size()) - 1; i >= 0; --i) {
        const auto& ref = refs[static_cast<size_t>(i)];
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const auto& p = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            if (p.pointCount() == 2 && !p.isClosed()) {
                lineRefIdx = i;
                break;
            }
        }
    }
    if (lineRefIdx < 0) return;

    const auto& axisLine = m_layers[refs[lineRefIdx].layerIndex].polylines[refs[lineRefIdx].polylineIndex];
    const auto& p1 = axisLine.nodes()[0].point;
    const auto& p2 = axisLine.nodes()[1].point;
    const double dx = p2.x - p1.x;
    const double dy = p2.y - p1.y;
    const double lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-9) return;

    std::vector<MultiLayerVectorRef> targetRefs;
    for (size_t i = 0; i < refs.size(); ++i) {
        if (static_cast<int>(i) != lineRefIdx) {
            targetRefs.push_back(refs[i]);
        }
    }
    if (targetRefs.empty()) return;

    pushUndoState();

    auto reflectPoint = [&](const core::Point2D& pt) -> core::Point2D {
        const double vx = pt.x - p1.x;
        const double vy = pt.y - p1.y;
        const double t = (vx * dx + vy * dy) / lenSq;
        const double qx = p1.x + t * dx;
        const double qy = p1.y + t * dy;
        return core::Point2D(2.0 * qx - pt.x, 2.0 * qy - pt.y);
    };

    std::vector<core::Polyline> mirroredPolys;
    mirroredPolys.reserve(targetRefs.size());

    for (const auto& ref : targetRefs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            core::Polyline mirrored = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            for (auto& node : mirrored.nodes()) {
                node.point = reflectPoint(node.point);
                if (node.hasHandleIn)  node.handleIn  = reflectPoint(node.handleIn);
                if (node.hasHandleOut) node.handleOut = reflectPoint(node.handleOut);
                if (node.outgoingSpan == core::SegmentType::Arc) {
                    node.bulge = -node.bulge;
                }
            }
            mirroredPolys.push_back(std::move(mirrored));
        }
    }

    if (!copyOriginal) {
        for (size_t i = 0; i < targetRefs.size() && i < mirroredPolys.size(); ++i) {
            const auto& ref = targetRefs[i];
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                m_layers[ref.layerIndex].polylines[ref.polylineIndex] = mirroredPolys[i];
            }
        }
    } else {
        auto& dstPolys = currentLayer().polylines;
        const size_t startIndex = dstPolys.size();
        std::vector<int> newIndices;
        std::vector<MultiLayerVectorRef> newRefs;
        for (size_t i = 0; i < mirroredPolys.size(); ++i) {
            dstPolys.push_back(mirroredPolys[i]);
            newIndices.push_back(static_cast<int>(startIndex + i));
            newRefs.push_back({m_activeLayerIndex, startIndex + i});
        }

        if (joinMirrored) {
            std::vector<core::Polyline> toJoin;
            for (const auto& ref : targetRefs) {
                if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                    toJoin.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
                }
            }
            toJoin.insert(toJoin.end(), mirroredPolys.begin(), mirroredPolys.end());
            auto joined = geometry::VectorDoctor::autoJoin(toJoin, 0.05);

            if (joined.size() < toJoin.size()) {
                std::map<size_t, std::vector<size_t>> eraseMap;
                for (const auto& ref : targetRefs) {
                    eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
                }
                for (const auto& ref : newRefs) {
                    eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
                }
                for (auto& [l, pIndices] : eraseMap) {
                    std::sort(pIndices.rbegin(), pIndices.rend());
                    pIndices.erase(std::unique(pIndices.begin(), pIndices.end()), pIndices.end());
                    for (size_t p : pIndices) {
                        if (p < m_layers[l].polylines.size()) {
                            m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
                        }
                    }
                }
                const size_t jStart = dstPolys.size();
                newIndices.clear();
                newRefs.clear();
                for (size_t j = 0; j < joined.size(); ++j) {
                    dstPolys.push_back(joined[j]);
                    newIndices.push_back(static_cast<int>(jStart + j));
                    newRefs.push_back({m_activeLayerIndex, jStart + j});
                }
            }
        }

        selectGeneratedIndicesOnActiveLayer(newIndices, true);
    }

    emit vectorsModified();
    update();
}

void Viewport2D::rotateSelected90() {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    core::BoundingBox2D totalBbox;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            totalBbox.expandToInclude(m_layers[ref.layerIndex].polylines[ref.polylineIndex].boundingBox());
        }
    }
    if (!totalBbox.isValid) return;

    pushUndoState();
    const double cx = (totalBbox.minPoint.x + totalBbox.maxPoint.x) * 0.5;
    const double cy = (totalBbox.minPoint.y + totalBbox.maxPoint.y) * 0.5;

    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            for (auto& node : poly.nodes()) {
                const double dx = node.point.x - cx;
                const double dy = node.point.y - cy;
                node.point.x = cx - dy;
                node.point.y = cy + dx;
            }
        }
    }
    emit vectorsModified();
    update();
}

void Viewport2D::deleteSelected() {
    if (m_selectedGuidelineType == SelectedGuidelineType::Horizontal &&
        m_selectedGuidelineIdx < m_hGuidelines.size()) {
        if (m_selectedGuidelineIdx < m_hGuidelinesLocked.size() && m_hGuidelinesLocked[m_selectedGuidelineIdx]) {
            return;
        }
        removeHorizontalGuideline(m_selectedGuidelineIdx);
        return;
    }
    if (m_selectedGuidelineType == SelectedGuidelineType::Vertical &&
        m_selectedGuidelineIdx < m_vGuidelines.size()) {
        if (m_selectedGuidelineIdx < m_vGuidelinesLocked.size() && m_vGuidelinesLocked[m_selectedGuidelineIdx]) {
            return;
        }
        removeVerticalGuideline(m_selectedGuidelineIdx);
        return;
    }

    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    pushUndoState();
    std::map<size_t, std::vector<size_t>> layerPolyMap;
    for (const auto& ref : refs) {
        layerPolyMap[ref.layerIndex].push_back(ref.polylineIndex);
    }
    for (auto& [layerIdx, polyIndices] : layerPolyMap) {
        if (layerIdx < m_layers.size()) {
            std::sort(polyIndices.rbegin(), polyIndices.rend());
            for (size_t pIdx : polyIndices) {
                if (pIdx < m_layers[layerIdx].polylines.size()) {
                    m_layers[layerIdx].polylines.erase(m_layers[layerIdx].polylines.begin() + pIdx);
                }
            }
        }
    }
    clearSelection();
    emit vectorsModified();
    update();
}

void Viewport2D::groupSelected() {
    if (m_layers.empty()) return;

    // Multilayer grouping: vectors across different layers
    if (m_multiSelectedPolys.size() >= 2) {
        pushUndoState();
        const int newGid = m_nextGroupId++;

        // Sort refs in descending order of polylineIndex per layer so erasing is safe
        auto sortedRefs = m_multiSelectedPolys;
        std::sort(sortedRefs.begin(), sortedRefs.end(), [](const MultiLayerVectorRef& a, const MultiLayerVectorRef& b) {
            if (a.layerIndex != b.layerIndex) return a.layerIndex < b.layerIndex;
            return a.polylineIndex > b.polylineIndex;
        });

        std::vector<core::Polyline> groupedPolys;
        for (const auto& ref : sortedRefs) {
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                auto poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                m_layers[ref.layerIndex].polylines.erase(m_layers[ref.layerIndex].polylines.begin() + ref.polylineIndex);

                // Remember original layer name
                poly.setOriginalLayerName(m_layers[ref.layerIndex].name);
                poly.setGroupId(newGid);
                groupedPolys.push_back(poly);
            }
        }

        // Add all grouped vectors to active layer
        const size_t startIdx = currentLayer().polylines.size();
        m_selectedPolylineIndices.clear();
        for (size_t k = 0; k < groupedPolys.size(); ++k) {
            currentLayer().polylines.push_back(std::move(groupedPolys[k]));
            m_selectedPolylineIndices.push_back(static_cast<int>(startIdx + k));
        }
        m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();
        m_multiSelectedPolys.clear();

        core::BoundingBox2D totalBbox;
        size_t totalNodes = 0;
        double totalLen = 0.0;
        for (int idx : m_selectedPolylineIndices) {
            const auto& p = currentLayer().polylines[idx];
            totalBbox.expandToInclude(p.boundingBox());
            totalNodes += p.pointCount();
            totalLen += p.totalLength();
        }
        emit selectionChanged(totalBbox, totalNodes, totalLen, false);
        emit vectorsModified();
        update();
        return;
    }

    // Single layer grouping
    if (m_selectedPolylineIndices.size() >= 2) {
        pushUndoState();
        const int newGid = m_nextGroupId++;
        auto& polys = currentLayer().polylines;
        core::BoundingBox2D totalBbox;
        size_t totalNodes = 0;
        double totalLen = 0.0;
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < polys.size()) {
                polys[idx].setGroupId(newGid);
                totalBbox.expandToInclude(polys[idx].boundingBox());
                totalNodes += polys[idx].pointCount();
                totalLen += polys[idx].totalLength();
            }
        }
        emit selectionChanged(totalBbox, totalNodes, totalLen, false);
        emit vectorsModified();
        update();
    }
}

void Viewport2D::ungroupSelected() {
    if (m_layers.empty()) return;

    // Collect all group IDs from both single layer and multi-layer selections
    std::vector<int> groupIdsToUngroup;
    for (int idx : m_selectedPolylineIndices) {
        if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
            const int gid = currentLayer().polylines[idx].groupId();
            if (gid != 0 && std::find(groupIdsToUngroup.begin(), groupIdsToUngroup.end(), gid) == groupIdsToUngroup.end()) {
                groupIdsToUngroup.push_back(gid);
            }
        }
    }
    for (const auto& ref : m_multiSelectedPolys) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const int gid = m_layers[ref.layerIndex].polylines[ref.polylineIndex].groupId();
            if (gid != 0 && std::find(groupIdsToUngroup.begin(), groupIdsToUngroup.end(), gid) == groupIdsToUngroup.end()) {
                groupIdsToUngroup.push_back(gid);
            }
        }
    }

    if (groupIdsToUngroup.empty()) {
        bool changed = false;
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                if (currentLayer().polylines[idx].groupId() != 0) {
                    if (!changed) { pushUndoState(); changed = true; }
                    currentLayer().polylines[idx].setGroupId(0);
                }
            }
        }
        for (const auto& ref : m_multiSelectedPolys) {
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                if (m_layers[ref.layerIndex].polylines[ref.polylineIndex].groupId() != 0) {
                    if (!changed) { pushUndoState(); changed = true; }
                    m_layers[ref.layerIndex].polylines[ref.polylineIndex].setGroupId(0);
                }
            }
        }
        if (changed) {
            clearInteractiveTextPreview();
            m_currentTool = CanvasTool::Select;
            emit vectorsModified();
            update();
        }
        return;
    }

    pushUndoState();

    // Iterate through all layers to ungroup and restore originalLayerName
    for (size_t l = 0; l < m_layers.size(); ++l) {
        auto& polys = m_layers[l].polylines;
        std::vector<core::Polyline> remaining;
        remaining.reserve(polys.size());

        for (size_t i = 0; i < polys.size(); ++i) {
            auto poly = polys[i];
            if (std::find(groupIdsToUngroup.begin(), groupIdsToUngroup.end(), poly.groupId()) != groupIdsToUngroup.end()) {
                poly.setGroupId(0);
                const std::string origLayer = poly.originalLayerName();
                poly.setOriginalLayerName("");

                if (!origLayer.empty() && origLayer != m_layers[l].name) {
                    auto it = std::find_if(m_layers.begin(), m_layers.end(), [&](const core::VectorLayer& lay) {
                        return lay.name == origLayer;
                    });
                    if (it != m_layers.end()) {
                        it->polylines.push_back(std::move(poly));
                        continue;
                    }
                }
            }
            remaining.push_back(std::move(poly));
        }
        polys = std::move(remaining);
    }

    clearInteractiveTextPreview();
    m_currentTool = CanvasTool::Select;

    m_selectedPolylineIndices.clear();
    m_selectedPolylineIndex = -1;
    m_multiSelectedPolys.clear();

    emit groupsDissolved(groupIdsToUngroup);
    emit vectorsModified();
    update();
}

std::vector<core::Polyline> Viewport2D::calculateOffsetPolylines(const std::vector<MultiLayerVectorRef>& refs, double distanceMm, int directionMode, int cornerType, double maxSharpPercent, double curveTolerance) const {
    if (m_layers.empty() || distanceMm <= 1e-6 || refs.empty()) return {};

    geometry::JoinType joinType = geometry::JoinType::Round;
    if (cornerType == 1) joinType = geometry::JoinType::Miter;
    else if (cornerType == 2) joinType = geometry::JoinType::Square;

    std::vector<core::Polyline> resultPolys;
    std::vector<core::Polyline> genericPolys;

    for (const auto& ref : refs) {
        if (ref.layerIndex >= m_layers.size() || ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) continue;
        const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
        core::Point2D circleCenter;
        double circleRadius = 0.0;
        if (poly.isCircle(circleCenter, circleRadius)) {
            if (directionMode == 0) {
                // Outward
                resultPolys.push_back(core::Polyline::createCircle(circleCenter, circleRadius + distanceMm));
            } else if (directionMode == 1) {
                // Inward
                if (circleRadius > distanceMm + 1e-3) {
                    resultPolys.push_back(core::Polyline::createCircle(circleCenter, circleRadius - distanceMm));
                }
            } else {
                // Both Sides
                resultPolys.push_back(core::Polyline::createCircle(circleCenter, circleRadius + distanceMm));
                if (circleRadius > distanceMm + 1e-3) {
                    resultPolys.push_back(core::Polyline::createCircle(circleCenter, circleRadius - distanceMm));
                }
            }
        } else {
            genericPolys.push_back(poly);
        }
    }

    if (!genericPolys.empty()) {
        std::vector<core::Polyline> genericResults;
        const double miterLimit = std::max(0.0, maxSharpPercent) / 10.0;
        if (directionMode == 0) {
            genericResults = geometry::ClipperEngine::offset(genericPolys, distanceMm, joinType, miterLimit, curveTolerance);
        } else if (directionMode == 1) {
            genericResults = geometry::ClipperEngine::offset(genericPolys, -distanceMm, joinType, miterLimit, curveTolerance);
        } else {
            genericResults = geometry::ClipperEngine::offsetBothSides(genericPolys, distanceMm, joinType, miterLimit, curveTolerance);
        }
        resultPolys.insert(resultPolys.end(), genericResults.begin(), genericResults.end());
    }

    return resultPolys;
}

void Viewport2D::setInteractiveOffsetPreview(bool active, double distanceMm, int directionMode, int cornerType, double maxSharpPercent, double curveTolerance) {
    m_offsetPreviewActive = active;
    m_offsetPreviewDistance = distanceMm;
    m_offsetPreviewDir = directionMode;
    m_offsetPreviewCorner = cornerType;
    m_offsetPreviewSharp = maxSharpPercent;
    m_offsetPreviewTolerance = curveTolerance;

    if (!active) {
        m_offsetPreviewPolys.clear();
        update();
        return;
    }

    const auto refs = selectedVectorRefs();
    if (refs.empty() || distanceMm <= 1e-6) {
        m_offsetPreviewPolys.clear();
    } else {
        m_offsetPreviewPolys = calculateOffsetPolylines(refs, distanceMm, directionMode, cornerType, maxSharpPercent, curveTolerance);
    }
    update();
}

void Viewport2D::clearInteractiveOffsetPreview() {
    if (m_offsetPreviewActive || !m_offsetPreviewPolys.empty()) {
        m_offsetPreviewActive = false;
        m_offsetPreviewPolys.clear();
        update();
    }
}

std::vector<core::Polyline> Viewport2D::calculateBooleanPolylines(geometry::BooleanOp op) const {
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return {};

    std::vector<core::Polyline> subjects;
    std::vector<core::Polyline> clips;

    if (op == geometry::BooleanOp::Union) {
        for (const auto& ref : refs) {
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                subjects.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
            }
        }
    } else {
        if (refs[0].layerIndex < m_layers.size() && refs[0].polylineIndex < m_layers[refs[0].layerIndex].polylines.size()) {
            subjects.push_back(m_layers[refs[0].layerIndex].polylines[refs[0].polylineIndex]);
        }
        for (size_t i = 1; i < refs.size(); ++i) {
            if (refs[i].layerIndex < m_layers.size() && refs[i].polylineIndex < m_layers[refs[i].layerIndex].polylines.size()) {
                clips.push_back(m_layers[refs[i].layerIndex].polylines[refs[i].polylineIndex]);
            }
        }
    }
    return geometry::ClipperEngine::booleanOperation(subjects, clips, op);
}

void Viewport2D::setInteractiveBooleanPreview(bool active, geometry::BooleanOp op) {
    m_booleanPreviewActive = active;
    m_booleanPreviewOp = op;
    if (!active) {
        m_booleanPreviewPolys.clear();
        update();
        return;
    }
    m_booleanPreviewPolys = calculateBooleanPolylines(op);
    update();
}

void Viewport2D::clearInteractiveBooleanPreview() {
    if (m_booleanPreviewActive || !m_booleanPreviewPolys.empty()) {
        m_booleanPreviewActive = false;
        m_booleanPreviewPolys.clear();
        update();
    }
}

void Viewport2D::setInteractiveJoinPreview(bool active, int joinMode, double toleranceMm) {
    m_joinPreviewActive = active;
    m_joinPreviewMode = joinMode;
    m_joinPreviewTolerance = toleranceMm;
    update();
}

void Viewport2D::clearInteractiveJoinPreview() {
    if (m_joinPreviewActive) {
        m_joinPreviewActive = false;
        update();
    }
}

void Viewport2D::setInteractiveClosePreview(bool active, int closeMode) {
    m_closePreviewActive = active;
    m_closePreviewMode = closeMode;
    update();
}

void Viewport2D::clearInteractiveClosePreview() {
    if (m_closePreviewActive) {
        m_closePreviewActive = false;
        update();
    }
}

void Viewport2D::offsetSelected(double distanceMm, int directionMode, int cornerType, double maxSharpPercent, double curveTolerance, bool deleteOriginal, bool selectNew) {
    if (m_layers.empty() || distanceMm <= 1e-6) return;

    const auto refs = selectedVectorRefs();
    if (refs.empty()) return;

    const auto resultPolys = calculateOffsetPolylines(refs, distanceMm, directionMode, cornerType, maxSharpPercent, curveTolerance);
    if (resultPolys.empty()) {
        update();
        return;
    }

    pushUndoState();

    // If deleteOriginal: delete previous selection per layer
    if (deleteOriginal) {
        std::map<size_t, std::vector<size_t>> layerPolyMap;
        for (const auto& ref : refs) {
            layerPolyMap[ref.layerIndex].push_back(ref.polylineIndex);
        }
        for (auto& [layerIdx, polyIndices] : layerPolyMap) {
            if (layerIdx < m_layers.size()) {
                std::sort(polyIndices.rbegin(), polyIndices.rend());
                for (size_t pIdx : polyIndices) {
                    if (pIdx < m_layers[layerIdx].polylines.size()) {
                        m_layers[layerIdx].polylines.erase(m_layers[layerIdx].polylines.begin() + pIdx);
                    }
                }
            }
        }
        m_selectedPolylineIndices.clear();
        m_multiSelectedPolys.clear();
        m_selectedPolylineIndex = -1;
    }

    // Add generated polylines to active layer
    auto& polys = currentLayer().polylines;
    const size_t startIndex = polys.size();
    std::vector<int> newIndices;
    for (size_t i = 0; i < resultPolys.size(); ++i) {
        polys.push_back(resultPolys[i]);
        newIndices.push_back(static_cast<int>(startIndex + i));
    }

    if (selectNew) {
        selectGeneratedIndicesOnActiveLayer(newIndices, true);
    } else if (m_currentTool == CanvasTool::Transform) {
        setCanvasTool(CanvasTool::Select);
    }

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : m_selectedPolylineIndices) {
        if (idx >= 0 && static_cast<size_t>(idx) < polys.size()) {
            totalBbox.expandToInclude(polys[idx].boundingBox());
            totalNodes += polys[idx].pointCount();
            totalLen += polys[idx].totalLength();
        }
    }

    clearInteractiveOffsetPreview();
    emit vectorsModified();
    emit selectionChanged(totalBbox, totalNodes, totalLen, !m_selectedPolylineIndices.empty());
    update();
}

std::vector<core::Polyline> Viewport2D::getSelectedPolylines() const {
    std::vector<core::Polyline> result;
    if (m_layers.empty()) return result;
    const auto refs = selectedVectorRefs();
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            result.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }
    return result;
}

void Viewport2D::splineSelected(double tolerance, bool preserveStraight, double minLineLength) {
    if (m_layers.empty()) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty()) return;

    pushUndoState();
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            poly = geometry::SplineEngine::splinePolyline(poly, tolerance, preserveStraight, minLineLength);
        }
    }

    emit vectorsModified();
    update();
}

void Viewport2D::fitArcsSelected(double tolerance, bool preserveSharpCorners, double cornerAngleDeg) {
    if (m_layers.empty()) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty()) return;

    pushUndoState();
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            poly = geometry::ArcFitter::fitArcs(poly, tolerance, preserveSharpCorners, cornerAngleDeg);
        }
    }

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            totalBbox.expandToInclude(poly.boundingBox());
            totalNodes += poly.pointCount();
            totalLen += poly.totalLength();
        }
    }

    const bool isClosed = (refs.size() == 1) ? m_layers[refs.front().layerIndex].polylines[refs.front().polylineIndex].isClosed() : false;
    emit vectorsModified();
    emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
    update();
}

// ---------------------------------------------------------------------------
// Vector Adjustment Tools (CAD/CAM standard - Close, Join, Align, Combine)
// ---------------------------------------------------------------------------

// 1. Close Vectors
void Viewport2D::closeSelectedWithSmoothCurve() {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    pushUndoState();
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            if (!poly.isClosed() && poly.pointCount() >= 2) {
                poly.closeWithSmoothCurve();
            }
        }
    }

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            totalBbox.expandToInclude(poly.boundingBox());
            totalNodes += poly.pointCount();
            totalLen += poly.totalLength();
        }
    }
    const bool isClosed = (refs.size() == 1) ? m_layers[refs.front().layerIndex].polylines[refs.front().polylineIndex].isClosed() : false;
    clearInteractiveClosePreview();
    emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
    emit vectorsModified();
    update();
}

void Viewport2D::closeSelectedWithLine() {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    pushUndoState();
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            if (!poly.isClosed() && poly.pointCount() >= 2) {
                poly.setClosed(true);
            }
        }
    }

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            totalBbox.expandToInclude(poly.boundingBox());
            totalNodes += poly.pointCount();
            totalLen += poly.totalLength();
        }
    }
    const bool isClosed = (refs.size() == 1) ? m_layers[refs.front().layerIndex].polylines[refs.front().polylineIndex].isClosed() : false;
    clearInteractiveClosePreview();
    emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
    emit vectorsModified();
    update();
}

void Viewport2D::closeSelectedByMovingEndPoint() {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    pushUndoState();
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            if (!poly.isClosed() && poly.pointCount() >= 2) {
                poly.nodeAt(poly.pointCount() - 1).point = poly.nodeAt(0).point;
                poly.setClosed(true);
            }
        }
    }

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            totalBbox.expandToInclude(poly.boundingBox());
            totalNodes += poly.pointCount();
            totalLen += poly.totalLength();
        }
    }
    const bool isClosed = (refs.size() == 1) ? m_layers[refs.front().layerIndex].polylines[refs.front().polylineIndex].isClosed() : false;
    clearInteractiveClosePreview();
    emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
    emit vectorsModified();
    update();
}

// 2. Join Vectors
void Viewport2D::joinSelectedWithSmoothCurve() {
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return;
    const auto& refA = refs[0];
    const auto& refB = refs[1];
    if (refA.layerIndex >= m_layers.size() || refB.layerIndex >= m_layers.size() ||
        refA.polylineIndex >= m_layers[refA.layerIndex].polylines.size() ||
        refB.polylineIndex >= m_layers[refB.layerIndex].polylines.size()) return;

    auto polyA = m_layers[refA.layerIndex].polylines[refA.polylineIndex];
    auto polyB = m_layers[refB.layerIndex].polylines[refB.polylineIndex];
    if (polyA.isClosed() || polyB.isClosed()) return;

    pushUndoState();

    polyA = core::Polyline::joinWithSmoothCurve(std::move(polyA), std::move(polyB));

    std::map<size_t, std::vector<size_t>> eraseMap;
    eraseMap[refA.layerIndex].push_back(refA.polylineIndex);
    eraseMap[refB.layerIndex].push_back(refB.polylineIndex);
    for (auto& [l, indices] : eraseMap) {
        std::sort(indices.rbegin(), indices.rend());
        indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
        for (size_t p : indices) {
            if (p < m_layers[l].polylines.size()) {
                m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
            }
        }
    }

    m_layers[refA.layerIndex].polylines.push_back(polyA);
    const size_t newPolyIdx = m_layers[refA.layerIndex].polylines.size() - 1;
    m_selectedLayerIndex = static_cast<int>(refA.layerIndex);
    m_selectedPolylineIndex = static_cast<int>(newPolyIdx);
    m_multiSelectedPolys = {{refA.layerIndex, newPolyIdx}};
    if (refA.layerIndex == m_activeLayerIndex) {
        m_selectedPolylineIndices = {static_cast<int>(newPolyIdx)};
    } else {
        m_selectedPolylineIndices.clear();
    }

    const auto bbox = polyA.boundingBox();
    clearInteractiveJoinPreview();
    emit selectionChanged(bbox, polyA.pointCount(), polyA.totalLength(), polyA.isClosed());
    emit vectorsModified();
    update();
}

void Viewport2D::joinSelectedWithLine() {
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return;
    const auto& refA = refs[0];
    const auto& refB = refs[1];
    if (refA.layerIndex >= m_layers.size() || refB.layerIndex >= m_layers.size() ||
        refA.polylineIndex >= m_layers[refA.layerIndex].polylines.size() ||
        refB.polylineIndex >= m_layers[refB.layerIndex].polylines.size()) return;

    auto polyA = m_layers[refA.layerIndex].polylines[refA.polylineIndex];
    auto polyB = m_layers[refB.layerIndex].polylines[refB.polylineIndex];
    if (polyA.isClosed() || polyB.isClosed()) return;

    pushUndoState();

    const auto pA_start = polyA.pointAt(0);
    const auto pA_end   = polyA.pointAt(polyA.pointCount() - 1);
    const auto pB_start = polyB.pointAt(0);
    const auto pB_end   = polyB.pointAt(polyB.pointCount() - 1);

    const double d_end_start = pA_end.distanceTo(pB_start);
    const double d_end_end   = pA_end.distanceTo(pB_end);
    const double d_start_start = pA_start.distanceTo(pB_start);
    const double d_start_end   = pA_start.distanceTo(pB_end);

    const double minDist = std::min({d_end_start, d_end_end, d_start_start, d_start_end});

    if (minDist == d_end_end) {
        polyB.reverse();
    } else if (minDist == d_start_start) {
        polyA.reverse();
    } else if (minDist == d_start_end) {
        std::swap(polyA, polyB);
    }

    for (size_t i = 0; i < polyB.pointCount(); ++i) {
        polyA.addNode(polyB.nodeAt(i));
    }

    std::map<size_t, std::vector<size_t>> eraseMap;
    eraseMap[refA.layerIndex].push_back(refA.polylineIndex);
    eraseMap[refB.layerIndex].push_back(refB.polylineIndex);
    for (auto& [l, indices] : eraseMap) {
        std::sort(indices.rbegin(), indices.rend());
        indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
        for (size_t p : indices) {
            if (p < m_layers[l].polylines.size()) {
                m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
            }
        }
    }

    m_layers[refA.layerIndex].polylines.push_back(polyA);
    const size_t newPolyIdx = m_layers[refA.layerIndex].polylines.size() - 1;
    m_selectedLayerIndex = static_cast<int>(refA.layerIndex);
    m_selectedPolylineIndex = static_cast<int>(newPolyIdx);
    m_multiSelectedPolys = {{refA.layerIndex, newPolyIdx}};
    if (refA.layerIndex == m_activeLayerIndex) {
        m_selectedPolylineIndices = {static_cast<int>(newPolyIdx)};
    } else {
        m_selectedPolylineIndices.clear();
    }

    const auto bbox = polyA.boundingBox();
    clearInteractiveJoinPreview();
    emit selectionChanged(bbox, polyA.pointCount(), polyA.totalLength(), polyA.isClosed());
    emit vectorsModified();
    update();
}

void Viewport2D::joinSelectedByMovingEndPoints() {
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return;
    const auto& refA = refs[0];
    const auto& refB = refs[1];
    if (refA.layerIndex >= m_layers.size() || refB.layerIndex >= m_layers.size() ||
        refA.polylineIndex >= m_layers[refA.layerIndex].polylines.size() ||
        refB.polylineIndex >= m_layers[refB.layerIndex].polylines.size()) return;

    auto polyA = m_layers[refA.layerIndex].polylines[refA.polylineIndex];
    auto polyB = m_layers[refB.layerIndex].polylines[refB.polylineIndex];
    if (polyA.isClosed() || polyB.isClosed()) return;

    pushUndoState();

    const auto pA_start = polyA.pointAt(0);
    const auto pA_end   = polyA.pointAt(polyA.pointCount() - 1);
    const auto pB_start = polyB.pointAt(0);
    const auto pB_end   = polyB.pointAt(polyB.pointCount() - 1);

    const double d_end_start = pA_end.distanceTo(pB_start);
    const double d_end_end   = pA_end.distanceTo(pB_end);
    const double d_start_start = pA_start.distanceTo(pB_start);
    const double d_start_end   = pA_start.distanceTo(pB_end);

    const double minDist = std::min({d_end_start, d_end_end, d_start_start, d_start_end});

    if (minDist == d_end_end) {
        polyB.reverse();
    } else if (minDist == d_start_start) {
        polyA.reverse();
    } else if (minDist == d_start_end) {
        std::swap(polyA, polyB);
    }

    const core::Point2D midPt(
        (polyA.pointAt(polyA.pointCount() - 1).x + polyB.pointAt(0).x) * 0.5,
        (polyA.pointAt(polyA.pointCount() - 1).y + polyB.pointAt(0).y) * 0.5
    );

    polyA.nodeAt(polyA.pointCount() - 1).point = midPt;

    for (size_t i = 1; i < polyB.pointCount(); ++i) {
        polyA.addNode(polyB.nodeAt(i));
    }

    std::map<size_t, std::vector<size_t>> eraseMap;
    eraseMap[refA.layerIndex].push_back(refA.polylineIndex);
    eraseMap[refB.layerIndex].push_back(refB.polylineIndex);
    for (auto& [l, indices] : eraseMap) {
        std::sort(indices.rbegin(), indices.rend());
        indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
        for (size_t p : indices) {
            if (p < m_layers[l].polylines.size()) {
                m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
            }
        }
    }

    m_layers[refA.layerIndex].polylines.push_back(polyA);
    const size_t newPolyIdx = m_layers[refA.layerIndex].polylines.size() - 1;
    m_selectedLayerIndex = static_cast<int>(refA.layerIndex);
    m_selectedPolylineIndex = static_cast<int>(newPolyIdx);
    m_multiSelectedPolys = {{refA.layerIndex, newPolyIdx}};
    if (refA.layerIndex == m_activeLayerIndex) {
        m_selectedPolylineIndices = {static_cast<int>(newPolyIdx)};
    } else {
        m_selectedPolylineIndices.clear();
    }

    const auto bbox = polyA.boundingBox();
    clearInteractiveJoinPreview();
    emit selectionChanged(bbox, polyA.pointCount(), polyA.totalLength(), polyA.isClosed());
    emit vectorsModified();
    update();
}

void Viewport2D::joinSelectedCoincidentNodes(double toleranceMm) {
    if (m_layers.empty()) return;

    const auto refs = selectedVectorRefs();
    if (!refs.empty()) {
        std::vector<core::Polyline> toJoin;
        std::map<size_t, std::vector<size_t>> eraseMap;
        for (const auto& ref : refs) {
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                toJoin.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
                eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
            }
        }

        const size_t beforeCount = toJoin.size();
        auto joined = geometry::VectorDoctor::autoJoin(toJoin, toleranceMm);

        const bool changed = (joined.size() < beforeCount) ||
                             (beforeCount == 1 && !toJoin[0].isClosed() && joined[0].isClosed());

        if (changed) {
            pushUndoState();
            for (auto& [l, indices] : eraseMap) {
                std::sort(indices.rbegin(), indices.rend());
                indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
                for (size_t p : indices) {
                    if (p < m_layers[l].polylines.size()) {
                        m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
                    }
                }
            }

            const size_t targetLayer = refs[0].layerIndex < m_layers.size() ? refs[0].layerIndex : m_activeLayerIndex;
            m_selectedPolylineIndices.clear();
            m_multiSelectedPolys.clear();
            const size_t startIdx = m_layers[targetLayer].polylines.size();

            for (size_t i = 0; i < joined.size(); ++i) {
                m_layers[targetLayer].polylines.push_back(joined[i]);
                const size_t newIdx = startIdx + i;
                m_multiSelectedPolys.push_back({targetLayer, newIdx});
                if (targetLayer == m_activeLayerIndex) {
                    m_selectedPolylineIndices.push_back(static_cast<int>(newIdx));
                }
            }

            m_selectedLayerIndex = static_cast<int>(targetLayer);
            m_selectedPolylineIndex = m_multiSelectedPolys.empty() ? -1 : static_cast<int>(startIdx);

            core::BoundingBox2D totalBbox;
            size_t totalNodes = 0;
            double totalLen = 0.0;
            for (const auto& poly : joined) {
                totalBbox.expandToInclude(poly.boundingBox());
                totalNodes += poly.pointCount();
                totalLen += poly.totalLength();
            }
            emit selectionChanged(totalBbox, totalNodes, totalLen, joined.size() == 1 ? joined.front().isClosed() : false);
            emit vectorsModified();
            update();
            return;
        }
    }

    // Fallback: apply to entire active layer
    auto& polys = currentLayer().polylines;
    const size_t beforeCount = polys.size();
    auto joined = geometry::VectorDoctor::autoJoin(polys, toleranceMm);
    if (joined.size() != beforeCount) {
        pushUndoState();
        polys = std::move(joined);
        m_selectedPolylineIndices.clear();
        m_multiSelectedPolys.clear();
        m_selectedPolylineIndex = -1;
        emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
        emit vectorsModified();
        update();
    }
}

// 3. Align Vectors
void Viewport2D::alignSelected(AlignMode mode) {
    if (m_layers.empty()) return;

    struct ItemRef {
        size_t layerIdx{0};
        size_t polyIdx{0};
        bool operator==(const ItemRef& other) const noexcept {
            return layerIdx == other.layerIdx && polyIdx == other.polyIdx;
        }
    };

    std::vector<ItemRef> selectedItems;
    if (!m_multiSelectedPolys.empty()) {
        for (const auto& ref : m_multiSelectedPolys) {
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                selectedItems.push_back({ref.layerIndex, ref.polylineIndex});
            }
        }
    } else {
        if (m_selectedPolylineIndices.empty() && m_selectedPolylineIndex >= 0) {
            m_selectedPolylineIndices.push_back(m_selectedPolylineIndex);
        }
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                selectedItems.push_back({m_activeLayerIndex, static_cast<size_t>(idx)});
            }
        }
    }

    if (selectedItems.empty()) return;

    // Anchor entity is based on the last selected item (CAD/CAM standard)
    const ItemRef anchorItem = selectedItems.back();
    std::unordered_set<int> selectedGroupIds;
    for (const auto& it : selectedItems) {
        const int gid = m_layers[it.layerIdx].polylines[it.polyIdx].groupId();
        if (gid > 0) selectedGroupIds.insert(gid);
    }
    if (!selectedGroupIds.empty()) {
        for (size_t l = 0; l < m_layers.size(); ++l) {
            for (size_t p = 0; p < m_layers[l].polylines.size(); ++p) {
                if (selectedGroupIds.count(m_layers[l].polylines[p].groupId())) {
                    ItemRef ref{l, p};
                    if (std::find(selectedItems.begin(), selectedItems.end(), ref) == selectedItems.end()) {
                        selectedItems.push_back(ref);
                    }
                }
            }
        }
    }

    struct AlignEntity {
        int groupId{0};
        std::vector<ItemRef> items;
        core::BoundingBox2D bbox;
    };

    std::vector<AlignEntity> entities;
    std::unordered_map<int, size_t> groupEntityMap;

    for (const auto& it : selectedItems) {
        const auto& poly = m_layers[it.layerIdx].polylines[it.polyIdx];
        const auto b = poly.boundingBox();
        if (!b.isValid) continue;

        const int gid = poly.groupId();
        if (gid > 0) {
            auto mapIt = groupEntityMap.find(gid);
            if (mapIt == groupEntityMap.end()) {
                groupEntityMap[gid] = entities.size();
                entities.push_back({gid, {it}, b});
            } else {
                auto& ent = entities[mapIt->second];
                ent.items.push_back(it);
                ent.bbox.expandToInclude(b);
            }
        } else {
            entities.push_back({0, {it}, b});
        }
    }

    if (entities.empty()) return;

    if (mode == AlignMode::Center && entities.size() <= 2) {
        emit alignmentNoticeRequested(tr(
            "Align Center (Mutual / Combined) requires 3 or more selected vectors or groups.\n"
            "Use Align to Anchor (Shift+F9) for 2 vectors, or Center in Model (F9)."));
        return;
    }

    core::BoundingBox2D totalBbox;
    for (const auto& ent : entities) {
        totalBbox.expandToInclude(ent.bbox);
    }
    if (!totalBbox.isValid) return;

    pushUndoState();

    if (mode == AlignMode::CenterInModel) {
        core::Point2D modelCenter(0.0, 0.0);
        switch (m_stock.origin) {
            case core::OriginPosition::Center:
                modelCenter = core::Point2D(0.0, 0.0);
                break;
            case core::OriginPosition::BottomLeft:
                modelCenter = core::Point2D(m_stock.width * 0.5, m_stock.height * 0.5);
                break;
            case core::OriginPosition::TopLeft:
                modelCenter = core::Point2D(m_stock.width * 0.5, -m_stock.height * 0.5);
                break;
            case core::OriginPosition::TopRight:
                modelCenter = core::Point2D(-m_stock.width * 0.5, -m_stock.height * 0.5);
                break;
            case core::OriginPosition::BottomRight:
                modelCenter = core::Point2D(-m_stock.width * 0.5, m_stock.height * 0.5);
                break;
        }

        const core::Point2D selCenter = totalBbox.center();
        const double dx = modelCenter.x - selCenter.x;
        const double dy = modelCenter.y - selCenter.y;

        for (const auto& ent : entities) {
            for (const auto& it : ent.items) {
                auto& poly = m_layers[it.layerIdx].polylines[it.polyIdx];
                poly.translate(dx, dy);
            }
        }
    } else {
        size_t anchorEntityIdx = entities.size() - 1;
        for (size_t i = 0; i < entities.size(); ++i) {
            const auto& entItems = entities[i].items;
            if (std::find(entItems.begin(), entItems.end(), anchorItem) != entItems.end()) {
                anchorEntityIdx = i;
                break;
            }
        }

        core::BoundingBox2D targetBbox;
        if (entities.size() >= 2) {
            targetBbox = entities[anchorEntityIdx].bbox;
        } else {
            if (mode == AlignMode::CenterToAnchor) return;
            core::BoundingBox2D stockBbox;
            switch (m_stock.origin) {
                case core::OriginPosition::Center:
                    stockBbox = core::BoundingBox2D(-m_stock.width * 0.5, -m_stock.height * 0.5,
                                                    m_stock.width * 0.5,  m_stock.height * 0.5);
                    break;
                case core::OriginPosition::BottomLeft:
                    stockBbox = core::BoundingBox2D(0.0, 0.0, m_stock.width, m_stock.height);
                    break;
                case core::OriginPosition::TopLeft:
                    stockBbox = core::BoundingBox2D(0.0, -m_stock.height, m_stock.width, 0.0);
                    break;
                case core::OriginPosition::TopRight:
                    stockBbox = core::BoundingBox2D(-m_stock.width, -m_stock.height, 0.0, 0.0);
                    break;
                case core::OriginPosition::BottomRight:
                    stockBbox = core::BoundingBox2D(-m_stock.width, 0.0, 0.0, m_stock.height);
                    break;
            }
            targetBbox = stockBbox;
        }

        if (!targetBbox.isValid) return;

        if (mode == AlignMode::Center) {
            core::BoundingBox2D othersBbox;
            for (size_t i = 0; i < entities.size(); ++i) {
                if (i == anchorEntityIdx) continue;
                othersBbox.expandToInclude(entities[i].bbox);
            }
            if (othersBbox.isValid) {
                const double dx = targetBbox.center().x - othersBbox.center().x;
                const double dy = targetBbox.center().y - othersBbox.center().y;
                if (dx != 0.0 || dy != 0.0) {
                    for (size_t i = 0; i < entities.size(); ++i) {
                        if (i == anchorEntityIdx) continue;
                        for (const auto& it : entities[i].items) {
                            auto& poly = m_layers[it.layerIdx].polylines[it.polyIdx];
                            poly.translate(dx, dy);
                        }
                    }
                }
            }
        } else {
            for (size_t i = 0; i < entities.size(); ++i) {
                if (entities.size() >= 2 && i == anchorEntityIdx) {
                    continue; // Anchor entity remains stationary
                }

                const auto& ent = entities[i];
                double dx = 0.0;
                double dy = 0.0;

                switch (mode) {
                    case AlignMode::Left:
                        dx = targetBbox.minPoint.x - ent.bbox.minPoint.x;
                        break;
                    case AlignMode::CenterH:
                        dx = targetBbox.center().x - ent.bbox.center().x;
                        break;
                    case AlignMode::Right:
                        dx = targetBbox.maxPoint.x - ent.bbox.maxPoint.x;
                        break;
                    case AlignMode::Top:
                        dy = targetBbox.maxPoint.y - ent.bbox.maxPoint.y;
                        break;
                    case AlignMode::CenterV:
                        dy = targetBbox.center().y - ent.bbox.center().y;
                        break;
                    case AlignMode::Bottom:
                        dy = targetBbox.minPoint.y - ent.bbox.minPoint.y;
                        break;
                    case AlignMode::CenterToAnchor:
                        dx = targetBbox.center().x - ent.bbox.center().x;
                        dy = targetBbox.center().y - ent.bbox.center().y;
                        break;
                    default: break;
                }

                if (dx != 0.0 || dy != 0.0) {
                    for (const auto& it : ent.items) {
                        auto& poly = m_layers[it.layerIdx].polylines[it.polyIdx];
                        poly.translate(dx, dy);
                    }
                }
            }
        }
    }

    core::BoundingBox2D updatedBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& it : selectedItems) {
        if (it.layerIdx < m_layers.size() && it.polyIdx < m_layers[it.layerIdx].polylines.size()) {
            const auto& poly = m_layers[it.layerIdx].polylines[it.polyIdx];
            updatedBbox.expandToInclude(poly.boundingBox());
            totalNodes += poly.pointCount();
            totalLen += poly.totalLength();
        }
    }
    bool isClosed = (selectedItems.size() == 1) ? m_layers[selectedItems[0].layerIdx].polylines[selectedItems[0].polyIdx].isClosed() : false;
    emit selectionChanged(updatedBbox, totalNodes, totalLen, isClosed);
    emit vectorsModified();
    update();
}

// 4. Combine / Merge Vectors
void Viewport2D::weldSelected() {
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return;
    pushUndoState();

    std::vector<core::Polyline> subjects;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            subjects.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }

    auto result = geometry::ClipperEngine::booleanOperation(subjects, {}, geometry::BooleanOp::Union);
    if (result.empty()) return;

    std::map<size_t, std::vector<size_t>> layerPolyMap;
    for (const auto& ref : refs) {
        layerPolyMap[ref.layerIndex].push_back(ref.polylineIndex);
    }
    for (auto& [layerIdx, polyIndices] : layerPolyMap) {
        if (layerIdx < m_layers.size()) {
            std::sort(polyIndices.rbegin(), polyIndices.rend());
            for (size_t pIdx : polyIndices) {
                if (pIdx < m_layers[layerIdx].polylines.size()) {
                    m_layers[layerIdx].polylines.erase(m_layers[layerIdx].polylines.begin() + pIdx);
                }
            }
        }
    }

    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys.clear();
    const size_t startIndex = currentLayer().polylines.size();
    for (size_t i = 0; i < result.size(); ++i) {
        currentLayer().polylines.push_back(result[i]);
        m_selectedPolylineIndices.push_back(static_cast<int>(startIndex + i));
        m_multiSelectedPolys.push_back({m_activeLayerIndex, startIndex + i});
    }
    m_selectedLayerIndex = static_cast<int>(m_activeLayerIndex);
    m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : m_selectedPolylineIndices) {
        const auto& poly = currentLayer().polylines[idx];
        totalBbox.expandToInclude(poly.boundingBox());
        totalNodes += poly.pointCount();
        totalLen += poly.totalLength();
    }
    clearInteractiveBooleanPreview();
    emit selectionChanged(totalBbox, totalNodes, totalLen, m_selectedPolylineIndices.size() == 1 ? currentLayer().polylines[m_selectedPolylineIndex].isClosed() : false);
    emit vectorsModified();
    update();
}

void Viewport2D::intersectSelected() {
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return;
    pushUndoState();

    std::vector<core::Polyline> subjects;
    if (refs[0].layerIndex < m_layers.size() && refs[0].polylineIndex < m_layers[refs[0].layerIndex].polylines.size()) {
        subjects.push_back(m_layers[refs[0].layerIndex].polylines[refs[0].polylineIndex]);
    }
    std::vector<core::Polyline> clips;
    for (size_t i = 1; i < refs.size(); ++i) {
        if (refs[i].layerIndex < m_layers.size() && refs[i].polylineIndex < m_layers[refs[i].layerIndex].polylines.size()) {
            clips.push_back(m_layers[refs[i].layerIndex].polylines[refs[i].polylineIndex]);
        }
    }

    auto result = geometry::ClipperEngine::booleanOperation(subjects, clips, geometry::BooleanOp::Intersection);
    if (result.empty()) return;

    std::map<size_t, std::vector<size_t>> layerPolyMap;
    for (const auto& ref : refs) {
        layerPolyMap[ref.layerIndex].push_back(ref.polylineIndex);
    }
    for (auto& [layerIdx, polyIndices] : layerPolyMap) {
        if (layerIdx < m_layers.size()) {
            std::sort(polyIndices.rbegin(), polyIndices.rend());
            for (size_t pIdx : polyIndices) {
                if (pIdx < m_layers[layerIdx].polylines.size()) {
                    m_layers[layerIdx].polylines.erase(m_layers[layerIdx].polylines.begin() + pIdx);
                }
            }
        }
    }

    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys.clear();
    const size_t startIndex = currentLayer().polylines.size();
    for (size_t i = 0; i < result.size(); ++i) {
        currentLayer().polylines.push_back(result[i]);
        m_selectedPolylineIndices.push_back(static_cast<int>(startIndex + i));
        m_multiSelectedPolys.push_back({m_activeLayerIndex, startIndex + i});
    }
    m_selectedLayerIndex = static_cast<int>(m_activeLayerIndex);
    m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : m_selectedPolylineIndices) {
        const auto& poly = currentLayer().polylines[idx];
        totalBbox.expandToInclude(poly.boundingBox());
        totalNodes += poly.pointCount();
        totalLen += poly.totalLength();
    }
    clearInteractiveBooleanPreview();
    emit selectionChanged(totalBbox, totalNodes, totalLen, m_selectedPolylineIndices.size() == 1 ? currentLayer().polylines[m_selectedPolylineIndex].isClosed() : false);
    emit vectorsModified();
    update();
}

void Viewport2D::subtractSelected() {
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return;
    pushUndoState();

    std::vector<core::Polyline> subjects;
    if (refs[0].layerIndex < m_layers.size() && refs[0].polylineIndex < m_layers[refs[0].layerIndex].polylines.size()) {
        subjects.push_back(m_layers[refs[0].layerIndex].polylines[refs[0].polylineIndex]);
    }
    std::vector<core::Polyline> clips;
    for (size_t i = 1; i < refs.size(); ++i) {
        if (refs[i].layerIndex < m_layers.size() && refs[i].polylineIndex < m_layers[refs[i].layerIndex].polylines.size()) {
            clips.push_back(m_layers[refs[i].layerIndex].polylines[refs[i].polylineIndex]);
        }
    }

    auto result = geometry::ClipperEngine::booleanOperation(subjects, clips, geometry::BooleanOp::Difference);
    if (result.empty()) return;

    std::map<size_t, std::vector<size_t>> layerPolyMap;
    for (const auto& ref : refs) {
        layerPolyMap[ref.layerIndex].push_back(ref.polylineIndex);
    }
    for (auto& [layerIdx, polyIndices] : layerPolyMap) {
        if (layerIdx < m_layers.size()) {
            std::sort(polyIndices.rbegin(), polyIndices.rend());
            for (size_t pIdx : polyIndices) {
                if (pIdx < m_layers[layerIdx].polylines.size()) {
                    m_layers[layerIdx].polylines.erase(m_layers[layerIdx].polylines.begin() + pIdx);
                }
            }
        }
    }

    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys.clear();
    const size_t startIndex = currentLayer().polylines.size();
    for (size_t i = 0; i < result.size(); ++i) {
        currentLayer().polylines.push_back(result[i]);
        m_selectedPolylineIndices.push_back(static_cast<int>(startIndex + i));
        m_multiSelectedPolys.push_back({m_activeLayerIndex, startIndex + i});
    }
    m_selectedLayerIndex = static_cast<int>(m_activeLayerIndex);
    m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : m_selectedPolylineIndices) {
        const auto& poly = currentLayer().polylines[idx];
        totalBbox.expandToInclude(poly.boundingBox());
        totalNodes += poly.pointCount();
        totalLen += poly.totalLength();
    }
    clearInteractiveBooleanPreview();
    emit selectionChanged(totalBbox, totalNodes, totalLen, m_selectedPolylineIndices.size() == 1 ? currentLayer().polylines[m_selectedPolylineIndex].isClosed() : false);
    emit vectorsModified();
    update();
}

void Viewport2D::explodeSelected() {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;
    pushUndoState();

    std::map<size_t, std::vector<size_t>> layerPolyMap;
    for (const auto& ref : refs) {
        layerPolyMap[ref.layerIndex].push_back(ref.polylineIndex);
    }

    std::vector<MultiLayerVectorRef> newRefs;
    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;

    for (auto& [layerIdx, polyIndices] : layerPolyMap) {
        if (layerIdx >= m_layers.size()) continue;
        auto& layerPolys = m_layers[layerIdx].polylines;
        std::sort(polyIndices.rbegin(), polyIndices.rend());

        for (size_t idx : polyIndices) {
            if (idx < layerPolys.size()) {
                const auto poly = layerPolys[idx];
                layerPolys.erase(layerPolys.begin() + idx);

                const size_t count = poly.pointCount();
                if (count >= 2) {
                    for (size_t i = 0; i < count - 1; ++i) {
                        core::Polyline segment(false);
                        segment.addNode(poly.nodeAt(i));
                        segment.addNode(poly.nodeAt(i + 1));
                        totalBbox.expandToInclude(segment.boundingBox());
                        totalNodes += segment.pointCount();
                        totalLen += segment.totalLength();
                        layerPolys.insert(layerPolys.begin() + idx + i, segment);
                        newRefs.push_back({layerIdx, idx + i});
                    }
                    if (poly.isClosed()) {
                        core::Polyline closingSegment(false);
                        closingSegment.addNode(poly.nodeAt(count - 1));
                        closingSegment.addNode(poly.nodeAt(0));
                        totalBbox.expandToInclude(closingSegment.boundingBox());
                        totalNodes += closingSegment.pointCount();
                        totalLen += closingSegment.totalLength();
                        layerPolys.insert(layerPolys.begin() + idx + count - 1, closingSegment);
                        newRefs.push_back({layerIdx, idx + count - 1});
                    }
                }
            }
        }
    }

    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys = newRefs;
    if (!newRefs.empty()) {
        m_selectedLayerIndex = static_cast<int>(newRefs.front().layerIndex);
        m_selectedPolylineIndex = static_cast<int>(newRefs.front().polylineIndex);
        bool allInActive = true;
        for (const auto& r : newRefs) {
            if (r.layerIndex != m_activeLayerIndex) { allInActive = false; break; }
        }
        if (allInActive) {
            for (const auto& r : newRefs) m_selectedPolylineIndices.push_back(static_cast<int>(r.polylineIndex));
            m_multiSelectedPolys.clear();
        }
    } else {
        m_selectedLayerIndex = -1;
        m_selectedPolylineIndex = -1;
    }

    emit selectionChanged(totalBbox, totalNodes, totalLen, false);
    emit vectorsModified();
    update();
}

void Viewport2D::reverseSelectedVectors() {
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    pushUndoState();
    bool anyReversed = false;
    for (const auto& ref : refs) {
        if (ref.layerIndex >= m_layers.size() || m_layers[ref.layerIndex].locked) continue;
        auto& layerPolys = m_layers[ref.layerIndex].polylines;
        if (ref.polylineIndex >= layerPolys.size()) continue;
        auto& poly = layerPolys[ref.polylineIndex];
        const size_t n = poly.pointCount();
        if (n < 2) continue;

        poly.reverse();
        anyReversed = true;

        // Remap selected node indices to stay attached to the same physical vertices
        for (auto& nref : m_selectedNodeRefs) {
            if (nref.layerIndex == ref.layerIndex &&
                nref.polylineIndex == ref.polylineIndex &&
                nref.nodeIndex >= 0 &&
                static_cast<size_t>(nref.nodeIndex) < n) {
                nref.nodeIndex = static_cast<int>(n - 1 - static_cast<size_t>(nref.nodeIndex));
            }
        }
    }

    if (!anyReversed) return;
    syncLegacyNodeIndicesFromRefs();
    emit vectorsModified();
    update();
}

Viewport2D::TrimCandidate Viewport2D::evaluateTrimAt(const core::Point2D& mouseWorldPos) const {
    TrimCandidate cand;
    cand.valid = false;

    try {
        if (m_layers.empty()) return cand;

        // 1. Collect all polylines within cursor hit tolerance across visible unlocked layers
        struct CandidateEntry {
            double dist;
            size_t layerIdx;
            size_t polyIdx;
        };
        const double tolWorld = 12.0 / std::max(0.01, m_zoomScale);
        std::vector<CandidateEntry> hitCandidates;
        for (size_t l = 0; l < m_layers.size(); ++l) {
            if (!m_layers[l].visible || m_layers[l].locked) continue;
            for (size_t i = 0; i < m_layers[l].polylines.size(); ++i) {
                if (m_layers[l].polylines[i].pointCount() < 2) continue;
                const double d = m_layers[l].polylines[i].distanceToPoint(mouseWorldPos);
                if (d <= tolWorld) {
                    hitCandidates.push_back({d, l, i});
                }
            }
        }
        if (hitCandidates.empty()) {
            return cand;
        }

        std::stable_sort(hitCandidates.begin(), hitCandidates.end(),
                         [](const CandidateEntry& a, const CandidateEntry& b) {
                             return a.dist < b.dist;
                         });

        // 2. Bounded snap tolerance prevents bogus intersections when zoomed far out
        const double snapTol = std::clamp(3.0 / std::max(0.01, m_zoomScale), 0.05, 0.35);

        // 3. Evaluate trim against all other visible unlocked polylines, trying closest candidates first
        for (const auto& entry : hitCandidates) {
            const auto& targetPoly = m_layers[entry.layerIdx].polylines[entry.polyIdx];
            std::vector<core::Polyline> otherPolys;
            for (size_t l = 0; l < m_layers.size(); ++l) {
                if (!m_layers[l].visible || m_layers[l].locked) continue;
                for (size_t i = 0; i < m_layers[l].polylines.size(); ++i) {
                    if (l == entry.layerIdx && i == entry.polyIdx) continue;
                    if (m_layers[l].polylines[i].pointCount() >= 2) {
                        otherPolys.push_back(m_layers[l].polylines[i]);
                    }
                }
            }

            auto trimRes = geometry::TrimEngine::evaluateTrim(targetPoly, otherPolys, mouseWorldPos, snapTol);
            if (!trimRes.valid || trimRes.deletedPiece.pointCount() < 2) {
                continue;
            }

            cand.deletedPiece = std::move(trimRes.deletedPiece);
            cand.targetLayer = entry.layerIdx;
            cand.targetIdx = entry.polyIdx;

            for (auto& rp : trimRes.remainingPieces) {
                if (rp.pointCount() >= 2) {
                    if (targetPoly.groupId() > 0) rp.setGroupId(targetPoly.groupId());
                    cand.remainingPieces.push_back(std::move(rp));
                }
            }

            cand.valid = true;
            return cand;
        }
    } catch (...) {
        cand.valid = false;
        return cand;
    }
    return cand;
}

void Viewport2D::trimAt(const core::Point2D& clickWorldPos) {
    try {
        if (m_layers.empty()) return;

        TrimCandidate cand = evaluateTrimAt(clickWorldPos);
        if (!cand.valid) {
            return; // Safe no-op: do NOT delete isolated uncut vectors!
        }

        pushUndoState();

        const size_t targetLayer = cand.targetLayer;
        const size_t targetIdx = cand.targetIdx;
        if (targetLayer >= m_layers.size() || targetIdx >= m_layers[targetLayer].polylines.size()) return;
        auto& polys = m_layers[targetLayer].polylines;

        polys.erase(polys.begin() + targetIdx);
        for (size_t k = 0; k < cand.remainingPieces.size(); ++k) {
            polys.insert(polys.begin() + targetIdx + k, cand.remainingPieces[k]);
        }

        clearSelection();
        m_hasTrimPreview = false;
        m_trimPreviewPiece.clear();
        setCursor(m_trimCursor);
        emit vectorsModified();
        update();
    } catch (...) {
        m_hasTrimPreview = false;
        m_trimPreviewPiece.clear();
        setCursor(m_trimCursor);
        update();
    }
}

void Viewport2D::sliceAtLine(const core::Point2D& p1, const core::Point2D& p2) {
    if (m_layers.empty()) return;
    if (p1.distanceTo(p2) < 1e-4) return;

    auto refs = selectedVectorRefs();
    if (refs.empty()) {
        for (size_t l = 0; l < m_layers.size(); ++l) {
            if (!m_layers[l].visible || m_layers[l].locked) continue;
            for (size_t i = 0; i < m_layers[l].polylines.size(); ++i) {
                refs.push_back({l, i});
            }
        }
    }
    if (refs.empty()) return;

    std::map<size_t, std::vector<std::pair<size_t, std::vector<core::Polyline>>>> layerReplacements;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            auto [left, right] = geometry::ClipperEngine::slice(poly, p1, p2);
            if (!left.empty() && !right.empty()) {
                std::vector<core::Polyline> pieces;
                pieces.reserve(left.size() + right.size());
                for (auto& item : left) pieces.push_back(std::move(item));
                for (auto& item : right) pieces.push_back(std::move(item));
                layerReplacements[ref.layerIndex].emplace_back(ref.polylineIndex, std::move(pieces));
            }
        }
    }

    if (layerReplacements.empty()) return;

    pushUndoState();

    std::vector<MultiLayerVectorRef> newRefs;
    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;

    for (auto& [layerIdx, replacements] : layerReplacements) {
        if (layerIdx >= m_layers.size()) continue;
        auto& layerPolys = m_layers[layerIdx].polylines;
        std::sort(replacements.begin(), replacements.end(), [](const auto& a, const auto& b) {
            return a.first > b.first;
        });

        for (auto& [pIdx, pieces] : replacements) {
            if (pIdx < layerPolys.size()) {
                layerPolys.erase(layerPolys.begin() + pIdx);
                for (size_t k = 0; k < pieces.size(); ++k) {
                    totalBbox.expandToInclude(pieces[k].boundingBox());
                    totalNodes += pieces[k].pointCount();
                    totalLen += pieces[k].totalLength();
                    layerPolys.insert(layerPolys.begin() + pIdx + k, std::move(pieces[k]));
                    newRefs.push_back({layerIdx, pIdx + k});
                }
            }
        }
    }

    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys = newRefs;
    if (!newRefs.empty()) {
        m_selectedLayerIndex = static_cast<int>(newRefs.front().layerIndex);
        m_selectedPolylineIndex = static_cast<int>(newRefs.front().polylineIndex);
        bool allInActive = true;
        for (const auto& r : newRefs) {
            if (r.layerIndex != m_activeLayerIndex) { allInActive = false; break; }
        }
        if (allInActive) {
            for (const auto& r : newRefs) m_selectedPolylineIndices.push_back(static_cast<int>(r.polylineIndex));
            m_multiSelectedPolys.clear();
        }
    } else {
        m_selectedLayerIndex = -1;
        m_selectedPolylineIndex = -1;
    }

    emit selectionChanged(totalBbox, totalNodes, totalLen, false);
    emit vectorsModified();
    update();
}

void Viewport2D::clipSelectedToBoundary(bool keepInside, bool deleteBoundary) {
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return;

    int boundaryRefIdx = -1;
    for (int i = static_cast<int>(refs.size()) - 1; i >= 0; --i) {
        const auto& ref = refs[static_cast<size_t>(i)];
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            if (m_layers[ref.layerIndex].polylines[ref.polylineIndex].isClosed()) {
                boundaryRefIdx = i;
                break;
            }
        }
    }
    if (boundaryRefIdx < 0) return;

    const auto& boundaryPoly = m_layers[refs[boundaryRefIdx].layerIndex].polylines[refs[boundaryRefIdx].polylineIndex];

    std::vector<core::Polyline> subjects;
    std::vector<MultiLayerVectorRef> subjectRefs;
    for (size_t i = 0; i < refs.size(); ++i) {
        if (static_cast<int>(i) == boundaryRefIdx) continue;
        const auto& ref = refs[i];
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            subjects.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
            subjectRefs.push_back(ref);
        }
    }
    if (subjects.empty()) return;

    auto result = geometry::ClipperEngine::clipToBoundary(subjects, boundaryPoly, keepInside);

    pushUndoState();

    std::map<size_t, std::vector<size_t>> eraseMap;
    for (const auto& ref : subjectRefs) {
        eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
    }
    if (deleteBoundary) {
        eraseMap[refs[boundaryRefIdx].layerIndex].push_back(refs[boundaryRefIdx].polylineIndex);
    }
    for (auto& [l, pIndices] : eraseMap) {
        std::sort(pIndices.rbegin(), pIndices.rend());
        pIndices.erase(std::unique(pIndices.begin(), pIndices.end()), pIndices.end());
        for (size_t p : pIndices) {
            if (p < m_layers[l].polylines.size()) {
                m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
            }
        }
    }

    auto& dstPolys = currentLayer().polylines;
    const size_t startIndex = dstPolys.size();
    std::vector<int> newIndices;
    std::vector<MultiLayerVectorRef> newRefs;
    for (size_t i = 0; i < result.size(); ++i) {
        dstPolys.push_back(std::move(result[i]));
        newIndices.push_back(static_cast<int>(startIndex + i));
        newRefs.push_back({m_activeLayerIndex, startIndex + i});
    }

    m_selectedPolylineIndices = newIndices;
    m_multiSelectedPolys = newRefs;
    m_selectedLayerIndex = static_cast<int>(m_activeLayerIndex);
    m_selectedPolylineIndex = newIndices.empty() ? -1 : newIndices.front();

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : newIndices) {
        const auto& poly = dstPolys[idx];
        totalBbox.expandToInclude(poly.boundingBox());
        totalNodes += poly.pointCount();
        totalLen += poly.totalLength();
    }
    emit selectionChanged(totalBbox, totalNodes, totalLen, newIndices.size() == 1 ? dstPolys[m_selectedPolylineIndex].isClosed() : false);
    emit vectorsModified();
    update();
}

geometry::NestResult Viewport2D::nestSelected(
    const geometry::NestSheet& sheet,
    const geometry::NestConfig& config,
    bool useSelectedVectorAsContainer,
    geometry::NestProgressCallback progressCallback
) {
    geometry::NestResult emptyResult;
    if (m_layers.empty()) {
        return emptyResult;
    }

    // 1. Gather all selected vector references across layers
    auto allRefs = selectedVectorRefs();
    if (allRefs.empty()) {
        return emptyResult;
    }
    std::sort(allRefs.begin(), allRefs.end(), [](const auto& a, const auto& b) {
        if (a.layerIndex != b.layerIndex) return a.layerIndex < b.layerIndex;
        return a.polylineIndex < b.polylineIndex;
    });
    allRefs.erase(std::unique(allRefs.begin(), allRefs.end(), [](const auto& a, const auto& b) {
        return a.layerIndex == b.layerIndex && a.polylineIndex == b.polylineIndex;
    }), allRefs.end());

    // 2. Identify container boundary if requested
    std::optional<core::Polyline> activeContainer;
    std::optional<MultiLayerVectorRef> containerRef;
    if (sheet.containerVector.has_value()) {
        activeContainer = sheet.containerVector.value();
        for (const auto& ref : allRefs) {
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                if (poly.boundingBox().approxEquals(activeContainer->boundingBox(), 1e-3)) {
                    containerRef = ref;
                    break;
                }
            }
        }
    } else if (useSelectedVectorAsContainer) {
        double maxArea = -1.0;
        for (const auto& ref : allRefs) {
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                if (poly.isClosed() && poly.pointCount() >= 3) {
                    double a = std::abs(poly.area());
                    if (a > maxArea) {
                        maxArea = a;
                        containerRef = ref;
                        activeContainer = poly;
                    }
                }
            }
        }
        if (!activeContainer.has_value()) {
            return emptyResult;
        }
    }

    // 3. Collect subjects excluding container vector
    std::vector<MultiLayerVectorRef> subjectRefs;
    for (const auto& ref : allRefs) {
        if (containerRef.has_value() && ref.layerIndex == containerRef->layerIndex && ref.polylineIndex == containerRef->polylineIndex) {
            continue;
        }
        subjectRefs.push_back(ref);
    }
    if (subjectRefs.empty()) {
        return emptyResult;
    }

    // 4. Structure parts by groupId and geometric containment
    struct SubjectItem {
        MultiLayerVectorRef origRef;
        core::Polyline poly;
    };

    std::map<int, std::vector<SubjectItem>> groupedMap;
    std::vector<SubjectItem> ungroupedItems;

    for (const auto& ref : subjectRefs) {
        const auto& p = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
        if (p.groupId() > 0) {
            groupedMap[p.groupId()].push_back({ref, p});
        } else {
            ungroupedItems.push_back({ref, p});
        }
    }

    struct AssembledPart {
        SubjectItem outlineItem;
        std::vector<SubjectItem> childItems; // holes / interior child polylines
    };
    std::vector<AssembledPart> assembledParts;

    // A. Assemble grouped entities
    for (auto& [gid, items] : groupedMap) {
        if (items.empty()) continue;
        size_t bestIdx = 0;
        double bestMetric = -1.0;
        for (size_t i = 0; i < items.size(); ++i) {
            double metric = 0.0;
            if (items[i].poly.isClosed() && items[i].poly.pointCount() >= 3) {
                metric = 1e9 + std::abs(items[i].poly.area());
            } else {
                const auto b = items[i].poly.boundingBox();
                metric = b.width() * b.height();
            }
            if (metric > bestMetric) {
                bestMetric = metric;
                bestIdx = i;
            }
        }

        AssembledPart part;
        part.outlineItem = items[bestIdx];
        for (size_t i = 0; i < items.size(); ++i) {
            if (i != bestIdx) {
                part.childItems.push_back(items[i]);
            }
        }
        assembledParts.push_back(std::move(part));
    }

    // B. Assemble ungrouped entities (hierarchical hole detection)
    if (!ungroupedItems.empty()) {
        std::vector<bool> isHole(ungroupedItems.size(), false);
        std::vector<size_t> sortedIndices(ungroupedItems.size());
        std::iota(sortedIndices.begin(), sortedIndices.end(), 0);
        std::stable_sort(sortedIndices.begin(), sortedIndices.end(), [&](size_t a, size_t b) {
            double areaA = ungroupedItems[a].poly.isClosed() ? std::abs(ungroupedItems[a].poly.area()) : -1.0;
            double areaB = ungroupedItems[b].poly.isClosed() ? std::abs(ungroupedItems[b].poly.area()) : -1.0;
            return areaA > areaB;
        });

        for (size_t i = 0; i < sortedIndices.size(); ++i) {
            size_t curr = sortedIndices[i];
            if (isHole[curr]) continue;

            const auto& outerPoly = ungroupedItems[curr].poly;
            AssembledPart part;
            part.outlineItem = ungroupedItems[curr];

            if (outerPoly.isClosed() && outerPoly.pointCount() >= 3) {
                for (size_t j = i + 1; j < sortedIndices.size(); ++j) {
                    size_t cand = sortedIndices[j];
                    if (isHole[cand]) continue;

                    const auto& innerPoly = ungroupedItems[cand].poly;
                    if (innerPoly.isClosed() &&
                        ungroupedItems[curr].origRef.layerIndex == ungroupedItems[cand].origRef.layerIndex &&
                        outerPoly.boundingBox().contains(innerPoly.boundingBox().minPoint) &&
                        outerPoly.boundingBox().contains(innerPoly.boundingBox().maxPoint)) {
                        bool allInside = true;
                        for (const auto& pt : innerPoly.points()) {
                            if (!outerPoly.containsPoint(pt)) {
                                allInside = false;
                                break;
                            }
                        }
                        if (allInside) {
                            isHole[cand] = true;
                            part.childItems.push_back(ungroupedItems[cand]);
                        }
                    }
                }
            }
            assembledParts.push_back(std::move(part));
        }
    }

    // 5. Convert AssembledParts into geometry::NestPart
    std::vector<geometry::NestPart> nestParts;
    nestParts.reserve(assembledParts.size());
    for (size_t i = 0; i < assembledParts.size(); ++i) {
        geometry::NestPart np;
        np.id = static_cast<int>(i);
        np.outline = assembledParts[i].outlineItem.poly;
        for (const auto& ch : assembledParts[i].childItems) {
            np.holes.push_back(ch.poly);
        }
        np.quantity = 1;
        nestParts.push_back(std::move(np));
    }

    geometry::NestSheet actualSheet = sheet;
    if (activeContainer.has_value()) {
        actualSheet.containerVector = activeContainer.value();
    }

    // 6. Run NestingEngine
    auto result = geometry::NestingEngine::nest(nestParts, actualSheet, config, std::move(progressCallback));
    if (result.placedParts.empty() && result.unplacedPartIds.empty()) {
        return result;
    }

    // 7. Apply Placements & Canvas Spatial Multi-Sheet
    pushUndoState();

    // Erase old subject polylines from their respective layers in descending index order
    std::map<size_t, std::vector<size_t>> eraseMap;
    for (const auto& item : assembledParts) {
        eraseMap[item.outlineItem.origRef.layerIndex].push_back(item.outlineItem.origRef.polylineIndex);
        for (const auto& ch : item.childItems) {
            eraseMap[ch.origRef.layerIndex].push_back(ch.origRef.polylineIndex);
        }
    }
    for (auto& [lIdx, pIndices] : eraseMap) {
        if (lIdx >= m_layers.size()) continue;
        std::sort(pIndices.rbegin(), pIndices.rend());
        pIndices.erase(std::unique(pIndices.begin(), pIndices.end()), pIndices.end());
        for (size_t idx : pIndices) {
            if (idx < m_layers[lIdx].polylines.size()) {
                m_layers[lIdx].polylines.erase(m_layers[lIdx].polylines.begin() + idx);
            }
        }
    }

    m_selectedPolylineIndices.clear();
    m_multiSelectedPolys.clear();

    const bool isContainerNesting = activeContainer.has_value();
    const double stockOriginX = (!isContainerNesting) ? m_stock.physicalBounds().minPoint.x : 0.0;
    const double stockOriginY = (!isContainerNesting) ? m_stock.physicalBounds().minPoint.y : 0.0;
    const double sheetW = actualSheet.width;
    const double sheetH = actualSheet.height;
    const double sheetGap = config.sheetMargin * 2.0;

    std::set<int> createdSheetBorders;

    // Track placed parts
    for (auto& pl : result.placedParts) {
        if (pl.partId < 0 || static_cast<size_t>(pl.partId) >= assembledParts.size()) continue;
        const auto& partDef = assembledParts[pl.partId];

        double sheetOffsetX = stockOriginX;
        double sheetOffsetY = stockOriginY;

        if (!isContainerNesting && pl.sheetIndex > 0) {
            sheetOffsetX += pl.sheetIndex * (sheetW + sheetGap);

            // Create container sheet boundary rectangle vector if not already created
            if (createdSheetBorders.find(pl.sheetIndex) == createdSheetBorders.end()) {
                createdSheetBorders.insert(pl.sheetIndex);
                core::Polyline sheetRect;
                sheetRect.setClosed(true);
                sheetRect.addNode(core::Node2D{core::Point2D(sheetOffsetX, sheetOffsetY)});
                sheetRect.addNode(core::Node2D{core::Point2D(sheetOffsetX + sheetW, sheetOffsetY)});
                sheetRect.addNode(core::Node2D{core::Point2D(sheetOffsetX + sheetW, sheetOffsetY + sheetH)});
                sheetRect.addNode(core::Node2D{core::Point2D(sheetOffsetX, sheetOffsetY + sheetH)});

                // Place the sheet boundary on the active layer
                currentLayer().polylines.push_back(sheetRect);
            }
        }

        // Translate outline and holes to sheet position
        if (std::abs(sheetOffsetX) > 1e-6 || std::abs(sheetOffsetY) > 1e-6) {
            geometry::TransformEngine::translate(pl.placedOutline, sheetOffsetX, sheetOffsetY);
            for (auto& h : pl.placedHoles) {
                geometry::TransformEngine::translate(h, sheetOffsetX, sheetOffsetY);
            }
        }

        // Put outline back into its original layer
        size_t outLayer = (partDef.outlineItem.origRef.layerIndex < m_layers.size())
            ? partDef.outlineItem.origRef.layerIndex : m_activeLayerIndex;
        m_layers[outLayer].polylines.push_back(pl.placedOutline);
        m_multiSelectedPolys.push_back({outLayer, m_layers[outLayer].polylines.size() - 1});

        // Put child holes back into their respective original layers
        for (size_t c = 0; c < pl.placedHoles.size() && c < partDef.childItems.size(); ++c) {
            size_t chLayer = (partDef.childItems[c].origRef.layerIndex < m_layers.size())
                ? partDef.childItems[c].origRef.layerIndex : m_activeLayerIndex;
            m_layers[chLayer].polylines.push_back(pl.placedHoles[c]);
            m_multiSelectedPolys.push_back({chLayer, m_layers[chLayer].polylines.size() - 1});
        }
    }

    // Handle unplaced parts:
    // If container nesting, align unplaced parts in a neat column to the right of the container
    if (isContainerNesting && !result.unplacedPartIds.empty() && activeContainer.has_value()) {
        const auto cBox = activeContainer->boundingBox();
        double startX = cBox.maxPoint.x + config.partClearance * 2.0;
        double currentY = cBox.minPoint.y;

        for (int unId : result.unplacedPartIds) {
            if (unId < 0 || static_cast<size_t>(unId) >= assembledParts.size()) continue;
            const auto& partDef = assembledParts[unId];
            auto outPoly = partDef.outlineItem.poly;
            auto outBox = outPoly.boundingBox();

            double dx = startX - outBox.minPoint.x;
            double dy = currentY - outBox.minPoint.y;

            geometry::TransformEngine::translate(outPoly, dx, dy);
            size_t outLayer = (partDef.outlineItem.origRef.layerIndex < m_layers.size())
                ? partDef.outlineItem.origRef.layerIndex : m_activeLayerIndex;
            m_layers[outLayer].polylines.push_back(outPoly);
            m_multiSelectedPolys.push_back({outLayer, m_layers[outLayer].polylines.size() - 1});

            for (const auto& ch : partDef.childItems) {
                auto chPoly = ch.poly;
                geometry::TransformEngine::translate(chPoly, dx, dy);
                size_t chLayer = (ch.origRef.layerIndex < m_layers.size())
                    ? ch.origRef.layerIndex : m_activeLayerIndex;
                m_layers[chLayer].polylines.push_back(chPoly);
                m_multiSelectedPolys.push_back({chLayer, m_layers[chLayer].polylines.size() - 1});
            }

            currentY += outBox.height() + config.partClearance;
        }
    }

    // Sync selection
    if (!m_multiSelectedPolys.empty()) {
        bool allActive = true;
        for (const auto& ref : m_multiSelectedPolys) {
            if (ref.layerIndex != m_activeLayerIndex) {
                allActive = false;
                break;
            }
        }
        if (allActive) {
            for (const auto& ref : m_multiSelectedPolys) {
                m_selectedPolylineIndices.push_back(static_cast<int>(ref.polylineIndex));
            }
            m_multiSelectedPolys.clear();
        }
    }
    m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();

    // Recompute total bounding box and metrics for selectionChanged
    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& ref : selectedVectorRefs()) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const auto& p = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            totalBbox.expandToInclude(p.boundingBox());
            totalNodes += p.pointCount();
            totalLen += p.totalLength();
        }
    }
    emit selectionChanged(totalBbox, totalNodes, totalLen, false);
    emit vectorsModified();
    update();

    return result;
}

void Viewport2D::blockCopySelected(const geometry::BlockCopyConfig& config) {
    if (m_layers.empty()) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty()) return;

    std::vector<core::Polyline> subjects;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            subjects.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }
    if (subjects.empty()) return;

    auto copies = geometry::TransformEngine::blockCopy(subjects, config);
    if (copies.empty()) return;

    pushUndoState();

    std::map<size_t, std::vector<size_t>> eraseMap;
    for (const auto& ref : refs) {
        eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
    }
    for (auto& [l, pIndices] : eraseMap) {
        std::sort(pIndices.rbegin(), pIndices.rend());
        pIndices.erase(std::unique(pIndices.begin(), pIndices.end()), pIndices.end());
        for (size_t p : pIndices) {
            if (p < m_layers[l].polylines.size()) {
                m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
            }
        }
    }

    auto& dstPolys = currentLayer().polylines;
    const size_t startIndex = dstPolys.size();
    std::vector<int> newIndices;
    for (size_t i = 0; i < copies.size(); ++i) {
        dstPolys.push_back(std::move(copies[i]));
        newIndices.push_back(static_cast<int>(startIndex + i));
    }

    selectGeneratedIndicesOnActiveLayer(newIndices, true);

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : newIndices) {
        const auto& p = dstPolys[idx];
        totalBbox.expandToInclude(p.boundingBox());
        totalNodes += p.pointCount();
        totalLen += p.totalLength();
    }
    emit selectionChanged(totalBbox, totalNodes, totalLen, newIndices.size() == 1 ? dstPolys[m_selectedPolylineIndex].isClosed() : false);
    emit vectorsModified();
    update();
}

void Viewport2D::rotateCopySelected(const geometry::RotateCopyConfig& config) {
    if (m_layers.empty()) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty()) return;

    std::vector<core::Polyline> subjects;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            subjects.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }
    if (subjects.empty()) return;

    auto copies = geometry::TransformEngine::rotateCopy(subjects, config);
    if (copies.empty()) return;

    pushUndoState();

    std::map<size_t, std::vector<size_t>> eraseMap;
    for (const auto& ref : refs) {
        eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
    }
    for (auto& [l, pIndices] : eraseMap) {
        std::sort(pIndices.rbegin(), pIndices.rend());
        pIndices.erase(std::unique(pIndices.begin(), pIndices.end()), pIndices.end());
        for (size_t p : pIndices) {
            if (p < m_layers[l].polylines.size()) {
                m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
            }
        }
    }

    auto& dstPolys = currentLayer().polylines;
    const size_t startIndex = dstPolys.size();
    std::vector<int> newIndices;
    for (size_t i = 0; i < copies.size(); ++i) {
        dstPolys.push_back(std::move(copies[i]));
        newIndices.push_back(static_cast<int>(startIndex + i));
    }

    selectGeneratedIndicesOnActiveLayer(newIndices, true);

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : newIndices) {
        const auto& p = dstPolys[idx];
        totalBbox.expandToInclude(p.boundingBox());
        totalNodes += p.pointCount();
        totalLen += p.totalLength();
    }
    emit selectionChanged(totalBbox, totalNodes, totalLen, newIndices.size() == 1 ? dstPolys[m_selectedPolylineIndex].isClosed() : false);
    emit vectorsModified();
    update();
}

void Viewport2D::pasteAlongCurveSelected(const geometry::PasteAlongCurveConfig& config) {
    if (m_layers.empty()) return;
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2) return;

    const auto& guideRef = refs.back();
    if (guideRef.layerIndex >= m_layers.size() || guideRef.polylineIndex >= m_layers[guideRef.layerIndex].polylines.size()) return;
    const core::Polyline guideCurve = m_layers[guideRef.layerIndex].polylines[guideRef.polylineIndex];

    std::vector<core::Polyline> subjects;
    std::vector<MultiLayerVectorRef> subjectRefs;
    for (size_t i = 0; i + 1 < refs.size(); ++i) {
        const auto& ref = refs[i];
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            subjects.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
            subjectRefs.push_back(ref);
        }
    }
    if (subjects.empty()) return;

    auto copies = geometry::TransformEngine::pasteAlongCurve(subjects, guideCurve, config);
    if (copies.empty()) return;

    pushUndoState();

    std::map<size_t, std::vector<size_t>> eraseMap;
    for (const auto& ref : subjectRefs) {
        eraseMap[ref.layerIndex].push_back(ref.polylineIndex);
    }
    for (auto& [l, pIndices] : eraseMap) {
        std::sort(pIndices.rbegin(), pIndices.rend());
        pIndices.erase(std::unique(pIndices.begin(), pIndices.end()), pIndices.end());
        for (size_t p : pIndices) {
            if (p < m_layers[l].polylines.size()) {
                m_layers[l].polylines.erase(m_layers[l].polylines.begin() + p);
            }
        }
    }

    auto& dstPolys = currentLayer().polylines;
    const size_t startIndex = dstPolys.size();
    std::vector<int> newIndices;
    for (size_t i = 0; i < copies.size(); ++i) {
        dstPolys.push_back(std::move(copies[i]));
        newIndices.push_back(static_cast<int>(startIndex + i));
    }

    selectGeneratedIndicesOnActiveLayer(newIndices, true);

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : newIndices) {
        const auto& p = dstPolys[idx];
        totalBbox.expandToInclude(p.boundingBox());
        totalNodes += p.pointCount();
        totalLen += p.totalLength();
    }
    emit selectionChanged(totalBbox, totalNodes, totalLen, newIndices.size() == 1 ? dstPolys[m_selectedPolylineIndex].isClosed() : false);
    emit vectorsModified();
    update();
}

void Viewport2D::applyEnvelopeDistortionSelected(geometry::EnvelopePreset preset, double intensity) {
    if (m_layers.empty()) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty()) return;

    std::vector<core::Polyline> subjects;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            subjects.push_back(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }
    if (subjects.empty()) return;

    auto warped = geometry::TransformEngine::applyEnvelopeDistortion(subjects, preset, intensity);
    if (warped.size() != subjects.size()) return;

    pushUndoState();

    for (size_t i = 0; i < refs.size(); ++i) {
        m_layers[refs[i].layerIndex].polylines[refs[i].polylineIndex] = std::move(warped[i]);
    }

    core::BoundingBox2D totalBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            const auto& p = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
            totalBbox.expandToInclude(p.boundingBox());
            totalNodes += p.pointCount();
            totalLen += p.totalLength();
        }
    }
    const bool isClosed = (refs.size() == 1) ? m_layers[refs.front().layerIndex].polylines[refs.front().polylineIndex].isClosed() : false;
    emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
    emit vectorsModified();
    update();
}

core::Point2D Viewport2D::selectedCenter() const {
    if (m_layers.empty()) {
        return {0.0, 0.0};
    }
    const auto refs = selectedVectorRefs();
    if (refs.empty()) {
        return {0.0, 0.0};
    }
    core::BoundingBox2D totalBbox;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            totalBbox.expandToInclude(m_layers[ref.layerIndex].polylines[ref.polylineIndex].boundingBox());
        }
    }
    return totalBbox.isValid ? totalBbox.center() : core::Point2D{0.0, 0.0};
}

void Viewport2D::smoothSelectedNode() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (m_selectedNodeIndex < 0 || static_cast<size_t>(m_selectedNodeIndex) >= poly.pointCount()) return;

    pushUndoState();
    auto& node = poly.nodeAt(m_selectedNodeIndex);
    node.type = core::NodeType::Smooth;

    if (node.hasHandleIn && node.hasHandleOut) {
        // Align handles collinearly (180 deg) preserving individual lengths
        const core::Point2D vOut = node.handleOut - node.point;
        const double lOut = vOut.length();
        const double lIn = (node.handleIn - node.point).length();
        if (lOut > 1e-6) {
            const core::Point2D dir = vOut / lOut;
            node.handleIn = node.point - dir * lIn;
        }
    } else if (node.hasHandleOut && !node.hasHandleIn) {
        node.handleIn = node.point - (node.handleOut - node.point);
        node.hasHandleIn = true;
    } else if (node.hasHandleIn && !node.hasHandleOut) {
        node.handleOut = node.point - (node.handleIn - node.point);
        node.hasHandleOut = true;
    } else {
        // Calculate tangent vector based on adjacent nodes
        const size_t n = poly.pointCount();
        const size_t selIdx = static_cast<size_t>(m_selectedNodeIndex);
        const size_t prevIdx = (selIdx == 0) ? (poly.isClosed() ? n - 1 : 0) : selIdx - 1;
        const size_t nextIdx = (selIdx == n - 1) ? (poly.isClosed() ? 0 : n - 1) : selIdx + 1;

        const auto pPrev = poly.pointAt(prevIdx);
        const auto pNext = poly.pointAt(nextIdx);

        const double dx = (pNext.x - pPrev.x) * 0.25;
        const double dy = (pNext.y - pPrev.y) * 0.25;

        node.handleIn  = core::Point2D(node.point.x - dx, node.point.y - dy);
        node.handleOut = core::Point2D(node.point.x + dx, node.point.y + dy);
        node.hasHandleIn  = true;
        node.hasHandleOut = true;
    }

    emit vectorsModified();
    emit nodeSelected(m_selectedNodeIndex, node.point, node.type);
    update();
}

void Viewport2D::symmetricSelectedNode() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (m_selectedNodeIndex < 0 || static_cast<size_t>(m_selectedNodeIndex) >= poly.pointCount()) return;

    pushUndoState();
    auto& node = poly.nodeAt(m_selectedNodeIndex);
    node.type = core::NodeType::Symmetric;

    if (node.hasHandleIn && node.hasHandleOut) {
        // Align handles collinearly (180 deg) AND make lengths strictly equal
        const core::Point2D vOut = node.handleOut - node.point;
        const double lOut = vOut.length();
        const double lIn = (node.handleIn - node.point).length();
        const double avgLen = (lOut + lIn) * 0.5;
        if (lOut > 1e-6) {
            const core::Point2D dir = vOut / lOut;
            node.handleOut = node.point + dir * avgLen;
            node.handleIn  = node.point - dir * avgLen;
        }
    } else if (node.hasHandleOut && !node.hasHandleIn) {
        node.handleIn = node.point - (node.handleOut - node.point);
        node.hasHandleIn = true;
    } else if (node.hasHandleIn && !node.hasHandleOut) {
        node.handleOut = node.point - (node.handleIn - node.point);
        node.hasHandleOut = true;
    } else {
        const size_t n = poly.pointCount();
        const size_t selIdx = static_cast<size_t>(m_selectedNodeIndex);
        const size_t prevIdx = (selIdx == 0) ? (poly.isClosed() ? n - 1 : 0) : selIdx - 1;
        const size_t nextIdx = (selIdx == n - 1) ? (poly.isClosed() ? 0 : n - 1) : selIdx + 1;

        const auto pPrev = poly.pointAt(prevIdx);
        const auto pNext = poly.pointAt(nextIdx);

        const double dx = (pNext.x - pPrev.x) * 0.25;
        const double dy = (pNext.y - pPrev.y) * 0.25;

        node.handleIn  = core::Point2D(node.point.x - dx, node.point.y - dy);
        node.handleOut = core::Point2D(node.point.x + dx, node.point.y + dy);
        node.hasHandleIn  = true;
        node.hasHandleOut = true;
    }

    emit vectorsModified();
    emit nodeSelected(m_selectedNodeIndex, node.point, node.type);
    update();
}

void Viewport2D::addPolylinePoint(double x, double y) {
    const core::Point2D pt(x, y);
    if (!m_isDrawing) {
        m_isDrawing = true;
        m_drawStartPoint = pt;
        m_currentLinePoly.clear();
        m_currentLinePoly.addPoint(pt);
    } else {
        m_currentLinePoly.addPoint(pt);
    }
    update();
}

void Viewport2D::undoLastPolylinePoint() {
    if (m_isDrawing && !m_currentLinePoly.empty()) {
        auto& nodes = m_currentLinePoly.nodes();
        nodes.pop_back();
        if (nodes.empty()) {
            m_isDrawing = false;
        }
        update();
    }
}

void Viewport2D::finishCurrentPolyline(bool close) {
    if (m_isDrawing && m_currentLinePoly.pointCount() >= 2) {
        m_currentLinePoly.setClosed(close);
        addPolyline(m_currentLinePoly);
    }
    m_currentLinePoly.clear();
    m_isDrawing = false;
    m_isDraggingBezierHandle = false;
    update();
}

void Viewport2D::cuspSelectedNode() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (m_selectedNodeIndex < 0 || static_cast<size_t>(m_selectedNodeIndex) >= poly.pointCount()) return;

    pushUndoState();
    auto& node = poly.nodeAt(m_selectedNodeIndex);
    node.type = core::NodeType::Corner;

    const size_t n = poly.pointCount();
    const size_t selIdx = static_cast<size_t>(m_selectedNodeIndex);
    const bool isClosed = poly.isClosed();
    const bool hasPrev = isClosed || (selIdx > 0);
    const bool hasNext = isClosed || (selIdx + 1 < n);
    const size_t prevIdx = (selIdx == 0) ? (isClosed ? n - 1 : 0) : selIdx - 1;
    const size_t nextIdx = (selIdx + 1 == n) ? (isClosed ? 0 : n - 1) : selIdx + 1;

    // 1. Ensure incoming handle exists if incoming segment exists
    if (hasPrev && !node.hasHandleIn) {
        auto& prevNode = poly.nodeAt(prevIdx);
        const core::Point2D vIn = prevNode.point - node.point;
        node.handleIn = node.point + vIn * (1.0 / 3.0);
        node.hasHandleIn = true;
        prevNode.outgoingSpan = core::SegmentType::Bezier;
        prevNode.bulge = 0.0;
        if (!prevNode.hasHandleOut) {
            prevNode.handleOut = prevNode.point + (node.point - prevNode.point) * (1.0 / 3.0);
            prevNode.hasHandleOut = true;
        }
    }

    // 2. Ensure outgoing handle exists if outgoing segment exists
    if (hasNext && !node.hasHandleOut) {
        auto& nextNode = poly.nodeAt(nextIdx);
        const core::Point2D vOut = nextNode.point - node.point;
        node.handleOut = node.point + vOut * (1.0 / 3.0);
        node.hasHandleOut = true;
        node.outgoingSpan = core::SegmentType::Bezier;
        node.bulge = 0.0;
        if (!nextNode.hasHandleIn) {
            nextNode.handleIn = nextNode.point + (node.point - nextNode.point) * (1.0 / 3.0);
            nextNode.hasHandleIn = true;
        }
    }

    emit vectorsModified();
    emit nodeSelected(m_selectedNodeIndex, node.point, node.type);
    update();
}

void Viewport2D::lineSelectedNode() {
    convertSelectedSpanToLine();
}

void Viewport2D::convertSelectedSpanToLine() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (poly.pointCount() < 2) return;

    int segIdx = findSpanNear(poly, m_currentWorldPos, 12.0);
    if (segIdx < 0 && m_selectedNodeIndex >= 0) {
        segIdx = m_selectedNodeIndex;
    }
    const size_t maxSeg = poly.isClosed() ? poly.pointCount() : (poly.pointCount() - 1);
    if (segIdx < 0 || static_cast<size_t>(segIdx) >= maxSeg) return;

    pushUndoState();
    auto& nA = poly.nodeAt(segIdx);
    auto& nB = poly.nodeAt((segIdx + 1) % poly.pointCount());
    nA.outgoingSpan = core::SegmentType::Line;
    nA.bulge = 0.0;
    nA.hasHandleOut = false;
    nB.hasHandleIn = false;

    emit vectorsModified();
    if (m_selectedNodeIndex >= 0 && static_cast<size_t>(m_selectedNodeIndex) < poly.pointCount()) {
        const auto& selNode = poly.nodeAt(m_selectedNodeIndex);
        emit nodeSelected(m_selectedNodeIndex, selNode.point, selNode.type);
    }
    update();
}

void Viewport2D::convertSelectedSpanToArc() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (poly.pointCount() < 2) return;

    int segIdx = findSpanNear(poly, m_currentWorldPos, 12.0);
    if (segIdx < 0 && m_selectedNodeIndex >= 0) {
        segIdx = m_selectedNodeIndex;
    }
    const size_t maxSeg = poly.isClosed() ? poly.pointCount() : (poly.pointCount() - 1);
    if (segIdx < 0 || static_cast<size_t>(segIdx) >= maxSeg) return;

    pushUndoState();
    auto& nA = poly.nodeAt(segIdx);
    auto& nB = poly.nodeAt((segIdx + 1) % poly.pointCount());

    nA.outgoingSpan = core::SegmentType::Arc;
    if (std::abs(nA.bulge) < 1e-6) {
        nA.bulge = 0.41421356237309503;
    }
    nA.hasHandleOut = false;
    nB.hasHandleIn = false;

    emit vectorsModified();
    update();
}

void Viewport2D::convertSelectedSpanToBezier() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (poly.pointCount() < 2) return;

    int segIdx = findSpanNear(poly, m_currentWorldPos, 12.0);
    if (segIdx < 0 && m_selectedNodeIndex >= 0) {
        segIdx = m_selectedNodeIndex;
    }
    const size_t maxSeg = poly.isClosed() ? poly.pointCount() : (poly.pointCount() - 1);
    if (segIdx < 0 || static_cast<size_t>(segIdx) >= maxSeg) return;

    pushUndoState();
    auto& nA = poly.nodeAt(segIdx);
    auto& nB = poly.nodeAt((segIdx + 1) % poly.pointCount());

    nA.outgoingSpan = core::SegmentType::Bezier;
    nA.bulge = 0.0;
    nA.handleOut = nA.point + (nB.point - nA.point) * (1.0 / 3.0);
    nA.hasHandleOut = true;
    nB.handleIn = nA.point + (nB.point - nA.point) * (2.0 / 3.0);
    nB.hasHandleIn = true;

    emit vectorsModified();
    update();
}

void Viewport2D::insertNodeAtCursor() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (poly.pointCount() < 2) return;

    pushUndoState();
    // Find closest segment to cursor
    double minDist = 1e9;
    size_t insertIdx = 1;

    for (size_t i = 0; i < poly.pointCount() - 1; ++i) {
        const auto p1 = poly.pointAt(i);
        const auto p2 = poly.pointAt(i + 1);
        const double d = (m_currentWorldPos.distanceTo(p1) + m_currentWorldPos.distanceTo(p2)) - p1.distanceTo(p2);
        if (d < minDist) {
            minDist = d;
            insertIdx = i + 1;
        }
    }

    poly.nodes().insert(poly.nodes().begin() + insertIdx, core::Node2D(m_currentWorldPos, core::NodeType::Corner));
    m_selectedNodeIndex = static_cast<int>(insertIdx);

    emit vectorsModified();
    emit nodeSelected(m_selectedNodeIndex, m_currentWorldPos, core::NodeType::Corner);
    update();
}

void Viewport2D::setStartPointAtCursor() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (poly.pointCount() < 2) return;

    // 1. Check if hovering near an existing node
    const int nodeIdx = findNodeNear(poly, m_currentWorldPos, 8.0);
    if (nodeIdx >= 0) {
        pushUndoState();
        poly.setStartNode(static_cast<size_t>(nodeIdx));
        m_selectedNodeIndex = 0;
        emit vectorsModified();
        emit nodeSelected(m_selectedNodeIndex, poly.pointAt(0), poly.nodeAt(0).type);
        update();
        return;
    }

    // 2. If hovering over a segment/span: insert node at projection and set as start node
    double minDist = 1e9;
    size_t insertIdx = 1;
    core::Point2D bestProjPt = m_currentWorldPos;

    const size_t segmentCount = poly.isClosed() ? poly.pointCount() : (poly.pointCount() - 1);
    for (size_t i = 0; i < segmentCount; ++i) {
        const auto p1 = poly.pointAt(i);
        const auto p2 = poly.pointAt((i + 1) % poly.pointCount());

        const double dx = p2.x - p1.x;
        const double dy = p2.y - p1.y;
        const double lenSq = dx * dx + dy * dy;
        core::Point2D projPt = p1;
        if (lenSq > 1e-12) {
            const double t = std::clamp(((m_currentWorldPos.x - p1.x) * dx + (m_currentWorldPos.y - p1.y) * dy) / lenSq, 0.0, 1.0);
            projPt = core::Point2D(p1.x + t * dx, p1.y + t * dy);
        }
        const double d = m_currentWorldPos.distanceTo(projPt);
        if (d < minDist) {
            minDist = d;
            insertIdx = i + 1;
            bestProjPt = projPt;
        }
    }

    if (minDist <= (12.0 / m_zoomScale)) {
        pushUndoState();
        poly.nodes().insert(poly.nodes().begin() + insertIdx, core::Node2D(bestProjPt, core::NodeType::Corner));
        poly.setStartNode(insertIdx);
        m_selectedNodeIndex = 0;
        emit vectorsModified();
        emit nodeSelected(m_selectedNodeIndex, poly.pointAt(0), poly.nodeAt(0).type);
        update();
    }
}

void Viewport2D::clearNodeSelection() {
    m_selectedNodeIndices.clear();
    m_selectedNodeRefs.clear();
    m_nodeDragSnapshots.clear();
    m_selectedNodeIndex = -1;
    m_isDraggingNode = false;
    m_isBoxSelectingNodes = false;
    update();
}

void Viewport2D::syncLegacyNodeIndicesFromRefs() {
    m_selectedNodeIndices.clear();
    const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                           ? static_cast<size_t>(m_selectedLayerIndex)
                           : m_activeLayerIndex;
    for (const auto& ref : m_selectedNodeRefs) {
        if (ref.layerIndex == activeL && static_cast<int>(ref.polylineIndex) == m_selectedPolylineIndex && ref.nodeIndex >= 0) {
            if (std::find(m_selectedNodeIndices.begin(), m_selectedNodeIndices.end(), ref.nodeIndex) == m_selectedNodeIndices.end()) {
                m_selectedNodeIndices.push_back(ref.nodeIndex);
            }
        }
    }
    if (!m_selectedNodeRefs.empty()) {
        if (m_selectedNodeIndex < 0 || !isNodeRefSelected(activeL, static_cast<size_t>(std::max(0, m_selectedPolylineIndex)), m_selectedNodeIndex)) {
            const auto& firstRef = m_selectedNodeRefs.front();
            m_selectedLayerIndex = static_cast<int>(firstRef.layerIndex);
            m_selectedPolylineIndex = static_cast<int>(firstRef.polylineIndex);
            m_selectedNodeIndex = firstRef.nodeIndex;
            m_selectedNodeIndices.clear();
            for (const auto& ref : m_selectedNodeRefs) {
                if (ref.layerIndex == firstRef.layerIndex && ref.polylineIndex == firstRef.polylineIndex && ref.nodeIndex >= 0) {
                    m_selectedNodeIndices.push_back(ref.nodeIndex);
                }
            }
        }
    }
}

void Viewport2D::captureNodeDragSnapshots() {
    m_nodeDragSnapshots.clear();
    for (const auto& ref : m_selectedNodeRefs) {
        if (ref.layerIndex >= m_layers.size() || ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) {
            continue;
        }
        const bool exists = std::any_of(m_nodeDragSnapshots.begin(), m_nodeDragSnapshots.end(),
            [&](const MultiNodeDragSnapshot& s) {
                return s.layerIndex == ref.layerIndex && s.polylineIndex == ref.polylineIndex;
            });
        if (!exists) {
            m_nodeDragSnapshots.push_back({ref.layerIndex, ref.polylineIndex, m_layers[ref.layerIndex].polylines[ref.polylineIndex]});
        }
    }
}

void Viewport2D::setSelectedNodeIndices(const std::vector<int>& indices) {
    m_selectedNodeIndices = indices;
    m_selectedNodeIndex = m_selectedNodeIndices.empty() ? -1 : m_selectedNodeIndices.front();
    m_selectedNodeRefs.clear();
    if (!m_layers.empty() && m_selectedPolylineIndex >= 0) {
        const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                               ? static_cast<size_t>(m_selectedLayerIndex)
                               : m_activeLayerIndex;
        const size_t activeP = static_cast<size_t>(m_selectedPolylineIndex);
        if (activeL < m_layers.size() && activeP < m_layers[activeL].polylines.size()) {
            for (int idx : indices) {
                if (idx >= 0) {
                    m_selectedNodeRefs.push_back({activeL, activeP, idx});
                }
            }
        }
    }
    update();
}

bool Viewport2D::isNodeSelected(int nodeIdx) const {
    if (nodeIdx < 0) return false;
    if (nodeIdx == m_selectedNodeIndex) return true;
    return std::find(m_selectedNodeIndices.begin(), m_selectedNodeIndices.end(), nodeIdx) != m_selectedNodeIndices.end();
}

bool Viewport2D::isNodeRefSelected(size_t layerIdx, size_t polylineIdx, int nodeIdx) const {
    if (nodeIdx < 0) return false;
    for (const auto& ref : m_selectedNodeRefs) {
        if (ref.layerIndex == layerIdx && ref.polylineIndex == polylineIdx && ref.nodeIndex == nodeIdx) {
            return true;
        }
    }
    if (m_selectedNodeRefs.empty() &&
        static_cast<int>(polylineIdx) == m_selectedPolylineIndex) {
        const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                               ? static_cast<size_t>(m_selectedLayerIndex)
                               : m_activeLayerIndex;
        if (layerIdx == activeL) {
            return isNodeSelected(nodeIdx);
        }
    }
    return false;
}

void Viewport2D::deleteSelectedNodes() {
    if (m_layers.empty()) return;

    std::vector<NodeRef> refsToDelete = m_selectedNodeRefs;
    if (refsToDelete.empty()) {
        if (activeSelectedPolyline() && m_selectedPolylineIndex >= 0) {
            const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                                   ? static_cast<size_t>(m_selectedLayerIndex)
                                   : m_activeLayerIndex;
            const size_t activeP = static_cast<size_t>(m_selectedPolylineIndex);
            if (!m_selectedNodeIndices.empty()) {
                for (int idx : m_selectedNodeIndices) {
                    if (idx >= 0) refsToDelete.push_back({activeL, activeP, idx});
                }
            } else if (m_selectedNodeIndex >= 0) {
                refsToDelete.push_back({activeL, activeP, m_selectedNodeIndex});
            }
        }
    }
    if (refsToDelete.empty()) return;

    std::map<std::pair<size_t, size_t>, std::vector<int>> nodesByPoly;
    for (const auto& ref : refsToDelete) {
        if (ref.layerIndex < m_layers.size() &&
            !m_layers[ref.layerIndex].locked &&
            ref.polylineIndex < m_layers[ref.layerIndex].polylines.size() &&
            ref.nodeIndex >= 0) {
            nodesByPoly[{ref.layerIndex, ref.polylineIndex}].push_back(ref.nodeIndex);
        }
    }
    if (nodesByPoly.empty()) return;

    pushUndoState();
    std::vector<MultiLayerVectorRef> polysToErase;
    for (auto& [lp, indices] : nodesByPoly) {
        auto& poly = m_layers[lp.first].polylines[lp.second];
        std::sort(indices.begin(), indices.end(), std::greater<int>());
        indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
        if (poly.pointCount() <= indices.size() ||
            (poly.pointCount() - indices.size()) < (poly.isClosed() ? 3 : 2)) {
            polysToErase.push_back({lp.first, lp.second});
        } else {
            for (int idx : indices) {
                if (idx >= 0 && static_cast<size_t>(idx) < poly.pointCount()) {
                    poly.nodes().erase(poly.nodes().begin() + idx);
                }
            }
        }
    }

    if (!polysToErase.empty()) {
        std::sort(polysToErase.begin(), polysToErase.end(), [](const auto& a, const auto& b) {
            if (a.layerIndex != b.layerIndex) return a.layerIndex > b.layerIndex;
            return a.polylineIndex > b.polylineIndex;
        });
        for (const auto& er : polysToErase) {
            m_layers[er.layerIndex].polylines.erase(m_layers[er.layerIndex].polylines.begin() + er.polylineIndex);
        }
        m_selectedPolylineIndices.clear();
        m_multiSelectedPolys.clear();
        m_selectedPolylineIndex = -1;
    }

    clearNodeSelection();
    emit vectorsModified();
    update();
}

void Viewport2D::deleteSelectedNode() {
    deleteSelectedNodes();
}

void Viewport2D::nudgeSelected(double dx, double dy) {
    if (dx == 0.0 && dy == 0.0) return;

    if (m_currentTool == CanvasTool::NodeEdit) {
        std::vector<NodeRef> targetRefs = m_selectedNodeRefs;
        if (targetRefs.empty() && activeSelectedPolyline() && m_selectedPolylineIndex >= 0) {
            const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                                   ? static_cast<size_t>(m_selectedLayerIndex)
                                   : m_activeLayerIndex;
            const size_t activeP = static_cast<size_t>(m_selectedPolylineIndex);
            if (!m_selectedNodeIndices.empty()) {
                for (int idx : m_selectedNodeIndices) {
                    if (idx >= 0) targetRefs.push_back({activeL, activeP, idx});
                }
            } else if (m_selectedNodeIndex >= 0) {
                targetRefs.push_back({activeL, activeP, m_selectedNodeIndex});
            }
        }

        if (!targetRefs.empty()) {
            pushUndoState();
            for (const auto& ref : targetRefs) {
                if (ref.layerIndex < m_layers.size() &&
                    !m_layers[ref.layerIndex].locked &&
                    ref.polylineIndex < m_layers[ref.layerIndex].polylines.size() &&
                    ref.nodeIndex >= 0) {
                    auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                    if (static_cast<size_t>(ref.nodeIndex) < poly.pointCount()) {
                        auto& node = poly.nodeAt(static_cast<size_t>(ref.nodeIndex));
                        node.point.x += dx;
                        node.point.y += dy;
                        if (node.hasHandleIn)  { node.handleIn.x += dx;  node.handleIn.y += dy; }
                        if (node.hasHandleOut) { node.handleOut.x += dx; node.handleOut.y += dy; }
                    }
                }
            }
            emit vectorsModified();
            if (auto* polyPtr = activeSelectedPolyline()) {
                if (m_selectedNodeIndex >= 0 && static_cast<size_t>(m_selectedNodeIndex) < polyPtr->pointCount()) {
                    emit nodeSelected(m_selectedNodeIndex, polyPtr->pointAt(m_selectedNodeIndex), polyPtr->nodeAt(m_selectedNodeIndex).type);
                }
            }
            update();
        }
        return; // In NodeEdit mode, strictly NEVER touch any other polyline!
    }

    // In Select / Transform mode, nudge all selected polylines (single-layer or multi-layer)
    const auto refs = selectedVectorRefs();
    if (!refs.empty() && !m_layers.empty()) {
        pushUndoState();
        for (const auto& ref : refs) {
            if (ref.layerIndex < m_layers.size() &&
                !m_layers[ref.layerIndex].locked &&
                ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                m_layers[ref.layerIndex].polylines[ref.polylineIndex].translate(dx, dy);
            }
        }
        emit vectorsModified();
        update();
    }
}

void Viewport2D::toggleCloseSelected() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    pushUndoState();
    auto& poly = *polyPtr;
    poly.setClosed(!poly.isClosed());
    emit vectorsModified();
    emit selectionChanged(poly.boundingBox(), poly.pointCount(), poly.totalLength(), poly.isClosed());
    update();
}

void Viewport2D::cutVectorAtCursor() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    if (poly.pointCount() < 2) return;

    // 1. Check if hovering near an existing node
    int nodeIdx = findNodeNear(poly, m_currentWorldPos, 10.0);
    if (nodeIdx < 0 && m_selectedNodeIndex >= 0 && static_cast<size_t>(m_selectedNodeIndex) < poly.pointCount()) {
        nodeIdx = m_selectedNodeIndex;
    }

    if (nodeIdx >= 0) {
        if (poly.isClosed()) {
            pushUndoState();
            // Open the closed contour at nodeIdx
            poly.setStartNode(static_cast<size_t>(nodeIdx));
            poly.nodes().push_back(poly.nodeAt(0));
            poly.setClosed(false);
            m_selectedNodeIndex = 0;
            emit vectorsModified();
            emit selectionChanged(poly.boundingBox(), poly.pointCount(), poly.totalLength(), false);
            update();
            return;
        } else {
            // Open contour: cutting at an interior node splits into two open polylines
            if (nodeIdx == 0 || nodeIdx == static_cast<int>(poly.pointCount() - 1)) {
                return;
            }
            pushUndoState();
            core::Polyline poly1;
            core::Polyline poly2;
            poly1.setClosed(false);
            poly2.setClosed(false);
            poly1.setGroupId(poly.groupId());
            poly2.setGroupId(poly.groupId());

            for (int i = 0; i <= nodeIdx; ++i) {
                poly1.addNode(poly.nodeAt(static_cast<size_t>(i)));
            }
            for (size_t i = static_cast<size_t>(nodeIdx); i < poly.pointCount(); ++i) {
                poly2.addNode(poly.nodeAt(i));
            }

            *polyPtr = poly1;
            auto& layer = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                          ? m_layers[static_cast<size_t>(m_selectedLayerIndex)] : currentLayer();
            layer.polylines.push_back(poly2);
            m_selectedNodeIndex = nodeIdx;
            emit vectorsModified();
            emit selectionChanged(poly1.boundingBox(), poly1.pointCount(), poly1.totalLength(), false);
            update();
            return;
        }
    }

    // 2. Check if hovering near a span/segment
    const int spanIdx = findSpanNear(poly, m_currentWorldPos, 12.0);
    if (spanIdx >= 0) {
        pushUndoState();
        const auto& nA = poly.nodeAt(static_cast<size_t>(spanIdx));
        const auto& nB = poly.nodeAt((static_cast<size_t>(spanIdx) + 1) % poly.pointCount());

        core::Point2D projPt = m_currentWorldPos;
        if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-9) {
            core::Point2D center;
            double radius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (core::Polyline::arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
                const double angle = std::atan2(m_currentWorldPos.y - center.y, m_currentWorldPos.x - center.x);
                projPt = core::Point2D(center.x + radius * std::cos(angle), center.y + radius * std::sin(angle));
            }
        } else {
            const double dx = nB.point.x - nA.point.x;
            const double dy = nB.point.y - nA.point.y;
            const double l2 = dx * dx + dy * dy;
            if (l2 > 1e-12) {
                const double t = std::clamp(((m_currentWorldPos.x - nA.point.x) * dx + (m_currentWorldPos.y - nA.point.y) * dy) / l2, 0.01, 0.99);
                projPt = core::Point2D(nA.point.x + t * dx, nA.point.y + t * dy);
            }
        }

        const size_t newIdx = static_cast<size_t>(spanIdx) + 1;
        poly.nodes().insert(poly.nodes().begin() + newIdx, core::Node2D(projPt, core::NodeType::Corner));

        if (poly.isClosed()) {
            poly.setStartNode(newIdx);
            poly.nodes().push_back(poly.nodeAt(0));
            poly.setClosed(false);
            m_selectedNodeIndex = 0;
            emit vectorsModified();
            emit selectionChanged(poly.boundingBox(), poly.pointCount(), poly.totalLength(), false);
            update();
            return;
        } else {
            core::Polyline poly1;
            core::Polyline poly2;
            poly1.setClosed(false);
            poly2.setClosed(false);
            poly1.setGroupId(poly.groupId());
            poly2.setGroupId(poly.groupId());

            for (size_t i = 0; i <= newIdx; ++i) {
                poly1.addNode(poly.nodeAt(i));
            }
            for (size_t i = newIdx; i < poly.pointCount(); ++i) {
                poly2.addNode(poly.nodeAt(i));
            }

            *polyPtr = poly1;
            auto& layer = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                          ? m_layers[static_cast<size_t>(m_selectedLayerIndex)] : currentLayer();
            layer.polylines.push_back(poly2);
            m_selectedNodeIndex = static_cast<int>(newIdx);
            emit vectorsModified();
            emit selectionChanged(poly1.boundingBox(), poly1.pointCount(), poly1.totalLength(), false);
            update();
            return;
        }
    }
}

void Viewport2D::removeSpanAtCursor() {
    core::Polyline* polyPtr = activeSelectedPolyline();
    if (!polyPtr || m_layers.empty()) return;
    auto& poly = *polyPtr;
    const size_t n = poly.pointCount();
    if (n < 2) return;

    const int spanIdx = findSpanNear(poly, m_currentWorldPos, 12.0);
    if (spanIdx < 0) return;

    pushUndoState();
    if (poly.isClosed()) {
        const size_t newStart = (static_cast<size_t>(spanIdx) + 1) % n;
        std::rotate(poly.nodes().begin(), poly.nodes().begin() + newStart, poly.nodes().end());
        poly.setClosed(false);

        if (!poly.nodes().empty()) {
            poly.nodes().front().hasHandleIn = false;
            poly.nodes().back().hasHandleOut = false;
            poly.nodes().back().bulge = 0.0;
            poly.nodes().back().outgoingSpan = core::SegmentType::Line;
        }
        m_selectedNodeIndex = 0;
        emit vectorsModified();
        emit selectionChanged(poly.boundingBox(), poly.pointCount(), poly.totalLength(), false);
        update();
        return;
    } else {
        const size_t segCount = n - 1;
        if (spanIdx == 0) {
            poly.nodes().erase(poly.nodes().begin());
            if (poly.nodes().size() < 2) {
                deleteSelected();
                return;
            }
            poly.nodes().front().hasHandleIn = false;
            m_selectedNodeIndex = 0;
        } else if (spanIdx == static_cast<int>(segCount - 1)) {
            poly.nodes().pop_back();
            if (poly.nodes().size() < 2) {
                deleteSelected();
                return;
            }
            poly.nodes().back().hasHandleOut = false;
            poly.nodes().back().bulge = 0.0;
            poly.nodes().back().outgoingSpan = core::SegmentType::Line;
            m_selectedNodeIndex = static_cast<int>(poly.pointCount() - 1);
        } else {
            core::Polyline poly1;
            core::Polyline poly2;
            poly1.setClosed(false);
            poly2.setClosed(false);
            poly1.setGroupId(poly.groupId());
            poly2.setGroupId(poly.groupId());

            for (int i = 0; i <= spanIdx; ++i) {
                poly1.addNode(poly.nodeAt(static_cast<size_t>(i)));
            }
            if (!poly1.nodes().empty()) {
                poly1.nodes().back().hasHandleOut = false;
                poly1.nodes().back().bulge = 0.0;
                poly1.nodes().back().outgoingSpan = core::SegmentType::Line;
            }

            for (size_t i = static_cast<size_t>(spanIdx + 1); i < n; ++i) {
                poly2.addNode(poly.nodeAt(i));
            }
            if (!poly2.nodes().empty()) {
                poly2.nodes().front().hasHandleIn = false;
            }

            *polyPtr = poly1;
            auto& layer = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                          ? m_layers[static_cast<size_t>(m_selectedLayerIndex)] : currentLayer();
            layer.polylines.push_back(poly2);
            m_selectedNodeIndex = static_cast<int>(poly1.pointCount() - 1);

            emit vectorsModified();
            emit selectionChanged(poly1.boundingBox(), poly1.pointCount(), poly1.totalLength(), false);
            update();
            return;
        }

        emit vectorsModified();
        emit selectionChanged(poly.boundingBox(), poly.pointCount(), poly.totalLength(), false);
        update();
    }
}

void Viewport2D::setSnapEnabled(bool enabled) {
    if (m_snapEnabled == enabled) return;
    m_snapEnabled = enabled;
    emit snapToggled(m_snapEnabled);
    update();
}

void Viewport2D::addHorizontalGuideline(double y) {
    pushUndoState();
    m_hGuidelines.push_back(y);
    m_hGuidelinesLocked.push_back(false);
    emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
    update();
}

void Viewport2D::addVerticalGuideline(double x) {
    pushUndoState();
    m_vGuidelines.push_back(x);
    m_vGuidelinesLocked.push_back(false);
    emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
    update();
}

void Viewport2D::clearGuidelines() {
    pushUndoState();
    m_hGuidelines.clear();
    m_vGuidelines.clear();
    m_hGuidelinesLocked.clear();
    m_vGuidelinesLocked.clear();
    m_selectedGuidelineType = SelectedGuidelineType::None;
    emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
    update();
}

void Viewport2D::removeHorizontalGuideline(size_t index) {
    if (index >= m_hGuidelines.size()) return;
    if (index < m_hGuidelinesLocked.size() && m_hGuidelinesLocked[index]) return; // Locked: protected
    pushUndoState();
    m_hGuidelines.erase(m_hGuidelines.begin() + index);
    if (index < m_hGuidelinesLocked.size()) {
        m_hGuidelinesLocked.erase(m_hGuidelinesLocked.begin() + index);
    }
    m_selectedGuidelineType = SelectedGuidelineType::None;
    emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
    update();
}

void Viewport2D::removeVerticalGuideline(size_t index) {
    if (index >= m_vGuidelines.size()) return;
    if (index < m_vGuidelinesLocked.size() && m_vGuidelinesLocked[index]) return; // Locked: protected
    pushUndoState();
    m_vGuidelines.erase(m_vGuidelines.begin() + index);
    if (index < m_vGuidelinesLocked.size()) {
        m_vGuidelinesLocked.erase(m_vGuidelinesLocked.begin() + index);
    }
    m_selectedGuidelineType = SelectedGuidelineType::None;
    emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
    update();
}

void Viewport2D::setGuidelineLocked(Qt::Orientation orientation, size_t index, bool locked) {
    if (orientation == Qt::Horizontal) {
        if (index < m_hGuidelines.size()) {
            if (m_hGuidelinesLocked.size() != m_hGuidelines.size()) {
                m_hGuidelinesLocked.resize(m_hGuidelines.size(), false);
            }
            pushUndoState();
            m_hGuidelinesLocked[index] = locked;
            emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
            update();
        }
    } else {
        if (index < m_vGuidelines.size()) {
            if (m_vGuidelinesLocked.size() != m_vGuidelines.size()) {
                m_vGuidelinesLocked.resize(m_vGuidelines.size(), false);
            }
            pushUndoState();
            m_vGuidelinesLocked[index] = locked;
            emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
            update();
        }
    }
}

bool Viewport2D::isGuidelineLocked(Qt::Orientation orientation, size_t index) const {
    if (orientation == Qt::Horizontal) {
        return (index < m_hGuidelinesLocked.size()) ? m_hGuidelinesLocked[index] : false;
    } else {
        return (index < m_vGuidelinesLocked.size()) ? m_vGuidelinesLocked[index] : false;
    }
}

void Viewport2D::setGuidelines(const std::vector<double>& hGuides, const std::vector<double>& vGuides,
                               const std::vector<bool>& hLocked, const std::vector<bool>& vLocked) {
    m_hGuidelines = hGuides;
    m_vGuidelines = vGuides;
    m_hGuidelinesLocked = hLocked;
    m_vGuidelinesLocked = vLocked;
    if (m_hGuidelinesLocked.size() != m_hGuidelines.size()) {
        m_hGuidelinesLocked.resize(m_hGuidelines.size(), false);
    }
    if (m_vGuidelinesLocked.size() != m_vGuidelines.size()) {
        m_vGuidelinesLocked.resize(m_vGuidelines.size(), false);
    }
    emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
    update();
}

void Viewport2D::setGuidelineDragPreview(bool active, Qt::Orientation orientation, double worldCoord) {
    m_guidelinePreviewActive = active;
    m_guidelinePreviewOrientation = orientation;
    m_guidelinePreviewCoord = worldCoord;
    update();
}

int Viewport2D::hitHGuideline(const QPointF& screenPt, double tolPx) const {
    if (!m_showGuidelines) return -1;
    for (size_t i = 0; i < m_hGuidelines.size(); ++i) {
        const double screenY = m_panOffset.y() - (m_hGuidelines[i] * m_zoomScale);
        if (std::abs(screenPt.y() - screenY) <= tolPx) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int Viewport2D::hitVGuideline(const QPointF& screenPt, double tolPx) const {
    if (!m_showGuidelines) return -1;
    for (size_t i = 0; i < m_vGuidelines.size(); ++i) {
        const double screenX = m_panOffset.x() + (m_vGuidelines[i] * m_zoomScale);
        if (std::abs(screenPt.x() - screenX) <= tolPx) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void Viewport2D::zoomToFit() {
    if (width() <= 0 || height() <= 0) return;

    const double padding = 60.0;
    const double availWidth = width() - (2.0 * padding);
    const double availHeight = height() - (2.0 * padding);

    if (m_stock.width > 0.0 && m_stock.height > 0.0) {
        const double scaleX = availWidth / m_stock.width;
        const double scaleY = availHeight / m_stock.height;
        m_zoomScale = std::min(scaleX, scaleY);
        if (m_zoomScale < 0.1) m_zoomScale = 0.1;
        if (m_zoomScale > 100.0) m_zoomScale = 100.0;

        const auto bounds = m_stock.physicalBounds();
        const double centerX = (bounds.minPoint.x + bounds.maxPoint.x) * 0.5;
        const double centerY = (bounds.minPoint.y + bounds.maxPoint.y) * 0.5;

        m_panOffset.setX((width() * 0.5) - (centerX * m_zoomScale));
        m_panOffset.setY((height() * 0.5) + (centerY * m_zoomScale));
    }
    emit viewTransformChanged(m_zoomScale, m_panOffset);
    update();
}

void Viewport2D::resetView() {
    m_zoomScale = 3.0;
    m_panOffset = QPointF(width() * 0.5, height() * 0.5);
    emit viewTransformChanged(m_zoomScale, m_panOffset);
    update();
}

void Viewport2D::zoomIn() {
    m_zoomScale = std::min(50000.0, m_zoomScale * 1.25);
    emit viewTransformChanged(m_zoomScale, m_panOffset);
    update();
}

void Viewport2D::zoomOut() {
    m_zoomScale = std::max(0.0001, m_zoomScale * 0.8);
    emit viewTransformChanged(m_zoomScale, m_panOffset);
    update();
}

void Viewport2D::zoom1To1() {
    m_zoomScale = 3.7795; // ~96 DPI screen scale (3.78 px/mm)
    emit viewTransformChanged(m_zoomScale, m_panOffset);
    update();
}

void Viewport2D::zoomToSelection() {
    if (m_selectedPolylineIndices.empty() || m_layers.empty() || width() <= 0 || height() <= 0) {
        zoomToFit();
        return;
    }
    core::BoundingBox2D selBbox;
    for (int idx : m_selectedPolylineIndices) {
        if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
            selBbox.expandToInclude(currentLayer().polylines[idx].boundingBox());
        }
    }
    if (!selBbox.isValid || selBbox.width() < 1e-4 || selBbox.height() < 1e-4) {
        zoomToFit();
        return;
    }

    const double padding = 60.0;
    const double availWidth = width() - (2.0 * padding);
    const double availHeight = height() - (2.0 * padding);

    const double scaleX = availWidth / selBbox.width();
    const double scaleY = availHeight / selBbox.height();
    m_zoomScale = std::min(scaleX, scaleY);
    if (m_zoomScale < 0.0001) m_zoomScale = 0.0001;
    if (m_zoomScale > 50000.0) m_zoomScale = 50000.0;

    const auto center = selBbox.center();
    m_panOffset.setX((width() * 0.5) - (center.x * m_zoomScale));
    m_panOffset.setY((height() * 0.5) + (center.y * m_zoomScale));
    emit viewTransformChanged(m_zoomScale, m_panOffset);
    update();
}

void Viewport2D::zoomToAllVectors() {
    if (m_layers.empty() || width() <= 0 || height() <= 0) {
        zoomToFit();
        return;
    }
    core::BoundingBox2D vecBbox;
    for (const auto& layer : m_layers) {
        if (!layer.visible) continue;
        for (const auto& poly : layer.polylines) {
            vecBbox.expandToInclude(poly.boundingBox());
        }
    }
    if (!vecBbox.isValid) {
        zoomToFit();
        return;
    }

    const double padding = 60.0;
    const double availWidth = std::max(10.0, width() - (2.0 * padding));
    const double availHeight = std::max(10.0, height() - (2.0 * padding));
    const double w = std::max(1e-3, vecBbox.width());
    const double h = std::max(1e-3, vecBbox.height());

    m_zoomScale = std::min(availWidth / w, availHeight / h);
    m_zoomScale = std::clamp(m_zoomScale, 0.0001, 50000.0);

    const auto center = vecBbox.center();
    m_panOffset.setX((width() * 0.5) - (center.x * m_zoomScale));
    m_panOffset.setY((height() * 0.5) + (center.y * m_zoomScale));
    emit viewTransformChanged(m_zoomScale, m_panOffset);
    update();
}

void Viewport2D::applyNumericTransform(int anchorIndex, double posX, double posY, double width, double height, double angleDeg, bool applyPos, bool applySize, bool applyRot) {
    if (m_selectedPolylineIndices.empty() || m_layers.empty()) return;

    core::BoundingBox2D bbox;
    for (int idx : m_selectedPolylineIndices) {
        if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
            bbox.expandToInclude(currentLayer().polylines[idx].boundingBox());
        }
    }
    if (!bbox.isValid) return;

    pushUndoState();

    const double minX = bbox.minPoint.x;
    const double maxX = bbox.maxPoint.x;
    const double minY = bbox.minPoint.y;
    const double maxY = bbox.maxPoint.y;
    const double curW = (maxX - minX > 1e-4) ? (maxX - minX) : 1.0;
    const double curH = (maxY - minY > 1e-4) ? (maxY - minY) : 1.0;

    // Calculate Anchor coordinate (X_a, Y_a)
    double ax = minX, ay = minY;
    switch (anchorIndex) {
        case 0: ax = minX; ay = maxY; break; // Top-Left
        case 1: ax = (minX + maxX) * 0.5; ay = maxY; break; // Top-Center
        case 2: ax = maxX; ay = maxY; break; // Top-Right
        case 3: ax = minX; ay = (minY + maxY) * 0.5; break; // Mid-Left
        case 4: ax = (minX + maxX) * 0.5; ay = (minY + maxY) * 0.5; break; // Center
        case 5: ax = maxX; ay = (minY + maxY) * 0.5; break; // Mid-Right
        case 6: ax = minX; ay = minY; break; // Bot-Left
        case 7: ax = (minX + maxX) * 0.5; ay = minY; break; // Bot-Center
        case 8: ax = maxX; ay = minY; break; // Bot-Right
        default: ax = (minX + maxX) * 0.5; ay = (minY + maxY) * 0.5; break;
    }

    // 1. Scale
    if (applySize && width > 1e-4 && height > 1e-4) {
        const double sx = width / curW;
        const double sy = height / curH;
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                auto& poly = currentLayer().polylines[idx];
                for (auto& node : poly.nodes()) {
                    node.point.x = ax + (node.point.x - ax) * sx;
                    node.point.y = ay + (node.point.y - ay) * sy;
                    if (node.hasHandleIn) {
                        node.handleIn.x = ax + (node.handleIn.x - ax) * sx;
                        node.handleIn.y = ay + (node.handleIn.y - ay) * sy;
                    }
                    if (node.hasHandleOut) {
                        node.handleOut.x = ax + (node.handleOut.x - ax) * sx;
                        node.handleOut.y = ay + (node.handleOut.y - ay) * sy;
                    }
                }
                for (auto& bridge : poly.bridges()) {
                    bridge.position.x = ax + (bridge.position.x - ax) * sx;
                    bridge.position.y = ay + (bridge.position.y - ay) * sy;
                }
            }
        }
    }

    // 2. Position Translation
    if (applyPos) {
        const double dx = posX - ax;
        const double dy = posY - ay;
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                auto& poly = currentLayer().polylines[idx];
                poly.translate(dx, dy);
            }
        }
        ax = posX;
        ay = posY;
    }

    // 3. Rotation
    if (applyRot && std::abs(angleDeg) > 1e-4) {
        const double rad = angleDeg * (std::numbers::pi / 180.0);
        const double cosA = std::cos(rad);
        const double sinA = std::sin(rad);
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                auto& poly = currentLayer().polylines[idx];
                for (auto& node : poly.nodes()) {
                    const double ox = node.point.x - ax;
                    const double oy = node.point.y - ay;
                    node.point.x = ax + (ox * cosA - oy * sinA);
                    node.point.y = ay + (ox * sinA + oy * cosA);
                    if (node.hasHandleIn) {
                        const double hx = node.handleIn.x - ax;
                        const double hy = node.handleIn.y - ay;
                        node.handleIn.x = ax + (hx * cosA - hy * sinA);
                        node.handleIn.y = ay + (hx * sinA + hy * cosA);
                    }
                    if (node.hasHandleOut) {
                        const double hx = node.handleOut.x - ax;
                        const double hy = node.handleOut.y - ay;
                        node.handleOut.x = ax + (hx * cosA - hy * sinA);
                        node.handleOut.y = ay + (hx * sinA + hy * cosA);
                    }
                }
                for (auto& bridge : poly.bridges()) {
                    const double ox = bridge.position.x - ax;
                    const double oy = bridge.position.y - ay;
                    bridge.position.x = ax + (ox * cosA - oy * sinA);
                    bridge.position.y = ay + (ox * sinA + oy * cosA);
                }
            }
        }
    }

    // Recompute total selection bounding box and emit
    core::BoundingBox2D newBbox;
    size_t totalNodes = 0;
    double totalLen = 0.0;
    for (int idx : m_selectedPolylineIndices) {
        if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
            const auto& poly = currentLayer().polylines[idx];
            newBbox.expandToInclude(poly.boundingBox());
            totalNodes += poly.pointCount();
            totalLen += poly.totalLength();
        }
    }
    emit selectionChanged(newBbox, totalNodes, totalLen, m_selectedPolylineIndices.size() == 1 ? currentLayer().polylines[m_selectedPolylineIndex].isClosed() : false);
    emit vectorsModified();
    update();
}

void Viewport2D::setPivotPoint(const core::Point2D& pt) {
    m_pivotPoint = pt;
    m_hasCustomPivot = true;
    update();
}

QPointF Viewport2D::worldToScreen(const core::Point2D& pt) const {
    return QPointF(
        m_panOffset.x() + (pt.x * m_zoomScale),
        m_panOffset.y() - (pt.y * m_zoomScale)
    );
}

core::Point2D Viewport2D::screenToWorld(const QPointF& pt) const {
    return core::Point2D(
        (pt.x() - m_panOffset.x()) / m_zoomScale,
        (m_panOffset.y() - pt.y()) / m_zoomScale
    );
}

void Viewport2D::setTheme(bool isLight) {
    if (m_isLight != isLight) {
        m_isLight = isLight;
        update();
    }
}

void Viewport2D::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // Canvas background (Drafting Prancheta - Modern Studio Dark #2D2F33 vs Light #E8E8EB)
    painter.fillRect(rect(), m_isLight ? QColor(232, 232, 235) : QColor(45, 47, 51));

    if (m_showGrid) {
        drawGrid(painter);
    }
    drawOriginAxes(painter);
    drawStock(painter);
    drawOriginMarker(painter);
    if (m_showGuidelines) {
        drawGuidelines(painter);
    }
    drawVectors(painter);
    drawToolpaths2D(painter);
    drawActiveDrawing(painter);
    if (m_offsetPreviewActive) {
        drawOffsetPreview(painter);
    }
    if (m_vectorizePreviewActive) {
        drawVectorizePreview(painter);
    }
    if (m_halftonePreviewActive) {
        drawHalftonePreview(painter);
    }
    if (m_booleanPreviewActive) {
        drawBooleanPreview(painter);
    }
    if (m_joinPreviewActive) {
        drawJoinPreview(painter);
    }
    if (m_closePreviewActive) {
        drawClosePreview(painter);
    }
    if (m_transformPreviewActive) {
        drawTransformPreview(painter);
    }
    if (m_mirrorPreviewActive) {
        drawMirrorPreview(painter);
    }
    drawSelection(painter);
    if (m_showVectorDirection ||
        (m_currentTool == CanvasTool::NodeEdit && m_showNodeEditDirectionArrows) ||
        m_directionalToolsOverlay) {
        drawVectorDirectionOverlay(painter);
    }
    if (m_currentTool == CanvasTool::NodeEdit) {
        drawNodeEditing(painter);
    }
    if (m_currentTool == CanvasTool::Fillet) {
        drawFilletHover(painter);
    }
    if (m_hasMeasurement || m_currentTool == CanvasTool::Measure) {
        drawMeasureOverlay(painter);
    }
    if (m_showVectorDoctorMarkers) {
        drawVectorDoctorMarkers(painter);
    }
    if (m_showBridges || m_currentTool == CanvasTool::EditBridges) {
        drawBridges(painter);
    }
    if (m_currentTool == CanvasTool::TransformBitmap) {
        drawBitmapTransformOverlay(painter);
    }

    const bool isCreationTool = (m_currentTool == CanvasTool::DrawSingleLine ||
                                 m_currentTool == CanvasTool::DrawLine ||
                                 m_currentTool == CanvasTool::DrawBezier ||
                                 m_currentTool == CanvasTool::DrawRectangle ||
                                 m_currentTool == CanvasTool::DrawCircle ||
                                 m_currentTool == CanvasTool::DrawEllipse ||
                                 m_currentTool == CanvasTool::DrawPolygon ||
                                 m_currentTool == CanvasTool::DrawStar ||
                                 m_currentTool == CanvasTool::DrawArc);
    const bool isEditingActive = (m_currentTool == CanvasTool::NodeEdit || m_isDraggingVector || m_isDraggingNode ||
                                  (m_currentTool == CanvasTool::TransformBitmap && m_activeBitmapHandle == TransformHandle::Body));
    const bool isMeasureActive = (m_currentTool == CanvasTool::Measure);
    const bool isSelectHover = (m_currentTool == CanvasTool::Select || m_currentTool == CanvasTool::Transform);

    if (m_snapEnabled && (isCreationTool || isEditingActive || isMeasureActive || (isSelectHover && m_currentSnap.snapped))) {
        drawSnapIndicator(painter);
    }
}

void Viewport2D::drawOriginAxes(QPainter& painter) {
    if (!m_showOriginAxes) return;

    // 1. Infinite X-Axis line (Y = 0) behind stock
    const double screenY0 = m_panOffset.y();
    painter.setPen(QPen(QColor(239, 83, 80, 140), 1.0, Qt::SolidLine));
    painter.drawLine(QPointF(0.0, screenY0), QPointF(static_cast<double>(width()), screenY0));

    // 2. Infinite Y-Axis line (X = 0) behind stock
    const double screenX0 = m_panOffset.x();
    painter.setPen(QPen(QColor(102, 187, 106, 140), 1.0, Qt::SolidLine));
    painter.drawLine(QPointF(screenX0, 0.0), QPointF(screenX0, static_cast<double>(height())));

    // Axis Labels "+X" and "+Y"
    painter.setFont(QFont(QStringLiteral("sans-serif"), 9, QFont::Bold));
    painter.setPen(QColor(239, 83, 80, 220));
    painter.drawText(QPointF(width() - 30.0, screenY0 - 5.0), QStringLiteral("+X"));
    painter.setPen(QColor(102, 187, 106, 220));
    painter.drawText(QPointF(screenX0 + 6.0, 20.0), QStringLiteral("+Y"));
}

void Viewport2D::drawOriginMarker(QPainter& painter) {
    if (!m_showOriginAxes) return;

    const double screenX0 = m_panOffset.x();
    const double screenY0 = m_panOffset.y();
    const QPointF originScreen(screenX0, screenY0);

    // X-Axis direction arrow (Red) in front of stock
    painter.setPen(QPen(QColor(235, 60, 60), 1.0));
    painter.drawLine(originScreen, originScreen + QPointF(35.0, 0.0));

    // Y-Axis direction arrow (Green) in front of stock
    painter.setPen(QPen(QColor(60, 200, 60), 1.0));
    painter.drawLine(originScreen, originScreen + QPointF(0.0, -35.0));

    // Origin Bullseye Marker
    painter.setBrush(QColor(220, 50, 50));
    painter.setPen(QPen(Qt::white, 1.0));
    painter.drawEllipse(originScreen, 4.5, 4.5);
}

SnapResult Viewport2D::findSnapPoint(const core::Point2D& mouseWorld, double tolerancePixels) const {
    SnapResult result;
    const double tolPx = (tolerancePixels > 0.0) ? tolerancePixels : static_cast<double>(m_snapTolerancePx);
    const double tolWorld = tolPx / m_zoomScale;
    double bestDist = tolWorld;

    // 0. Active drawing first-point snap (Closing shape for Line and Bezier)
    if (m_snapEndpoints && m_isDrawing && (m_currentTool == CanvasTool::DrawLine || m_currentTool == CanvasTool::DrawBezier) && m_currentLinePoly.pointCount() >= 2) {
        const auto pt0 = m_currentLinePoly.pointAt(0);
        const double d = mouseWorld.distanceTo(pt0);
        if (d < bestDist) {
            bestDist = d;
            result.snapped = true;
            result.point = pt0;
            result.type = SnapType::Endpoint;
        }
    }

    for (size_t l = 0; l < m_layers.size(); ++l) {
        const auto& layer = m_layers[l];
        if (!layer.visible) continue;
        for (size_t p = 0; p < layer.polylines.size(); ++p) {
            // When translating or transforming vectors, skip polylines currently selected and moving
            if ((m_isDraggingVector || m_activeTransformHandle != TransformHandle::None) && isVectorSelected(l, p)) {
                continue;
            }

            const auto& poly = layer.polylines[p];
            const size_t n = poly.pointCount();
            if (n == 0) continue;

            // 1. Center Snap (circles, ellipses, or bounding box centers)
            if (m_snapCenters) {
                const auto bbox = poly.boundingBox();
                if (bbox.isValid) {
                    const core::Point2D center = bbox.center();
                    const double dCenter = mouseWorld.distanceTo(center);
                    if (dCenter < bestDist) {
                        bestDist = dCenter;
                        result.snapped = true;
                        result.point = center;
                        result.type = SnapType::Center;
                    }
                }
            }

            // 2. Endpoint / Node Snap
            if (m_snapEndpoints) {
                for (size_t i = 0; i < n; ++i) {
                    // When dragging a node vertex, ignore currently dragged nodes
                    if (m_isDraggingNode && isNodeRefSelected(l, p, static_cast<int>(i))) {
                        continue;
                    }
                    const auto pt = poly.pointAt(i);
                    const double d = mouseWorld.distanceTo(pt);
                    if (d < bestDist) {
                        bestDist = d;
                        result.snapped = true;
                        result.point = pt;
                        result.type = SnapType::Endpoint;
                    }
                }
            }

            // 3. Midpoint Snap (between adjacent nodes)
            if (m_snapMidpoints) {
                for (size_t i = 0; i + 1 < n; ++i) {
                    const auto p1 = poly.pointAt(i);
                    const auto p2 = poly.pointAt(i + 1);
                    const core::Point2D mid((p1.x + p2.x) * 0.5, (p1.y + p2.y) * 0.5);
                    const double d = mouseWorld.distanceTo(mid);
                    if (d < bestDist) {
                        bestDist = d;
                        result.snapped = true;
                        result.point = mid;
                        result.type = SnapType::Midpoint;
                    }
                }
                if (poly.isClosed() && n > 2) {
                    const auto p1 = poly.pointAt(n - 1);
                    const auto p2 = poly.pointAt(0);
                    const core::Point2D mid((p1.x + p2.x) * 0.5, (p1.y + p2.y) * 0.5);
                    const double d = mouseWorld.distanceTo(mid);
                    if (d < bestDist) {
                        bestDist = d;
                        result.snapped = true;
                        result.point = mid;
                        result.type = SnapType::Midpoint;
                    }
                }
            }
        }
    }

    // 4. Origin & Cartesian Axes Snap (Active only when Origin/Axes are visible)
    if (m_showOriginAxes) {
        // Origin Snap (0, 0): Priority 1 - Exact central point intersection
        const core::Point2D origin(0.0, 0.0);
        const double dOrigin = mouseWorld.distanceTo(origin);
        if (m_snapCenters && dOrigin < tolWorld && dOrigin < bestDist) {
            bestDist = dOrigin;
            result.snapped = true;
            result.point = origin;
            result.type = SnapType::Center;
        } else if (m_snapGuidelines && (!result.snapped || result.type != SnapType::Center)) {
            // Priority 2 - Cartesian Axis Lines (evaluated when away from Origin bullseye)
            // X-Axis Snap (Horizontal line Y = 0): snaps Y to 0.0, keeps mouseWorld.x
            const double distToXAxis = std::abs(mouseWorld.y);
            if (distToXAxis < tolWorld && distToXAxis < bestDist) {
                bestDist = distToXAxis;
                result.snapped = true;
                result.point = core::Point2D(mouseWorld.x, 0.0);
                result.type = SnapType::Guideline;
            }

            // Y-Axis Snap (Vertical line X = 0): snaps X to 0.0, keeps mouseWorld.y
            const double distToYAxis = std::abs(mouseWorld.x);
            if (distToYAxis < tolWorld && distToYAxis < bestDist) {
                bestDist = distToYAxis;
                result.snapped = true;
                result.point = core::Point2D(0.0, mouseWorld.y);
                result.type = SnapType::Guideline;
            }
        }
    }

    // 5. Guideline Snap
    if (m_showGuidelines && m_snapGuidelines) {
        for (double y : m_hGuidelines) {
            const double distToGuideY = std::abs(mouseWorld.y - y);
            if (distToGuideY < tolWorld && distToGuideY < bestDist) {
                bestDist = distToGuideY;
                result.snapped = true;
                result.point = core::Point2D(mouseWorld.x, y);
                result.type = SnapType::Guideline;
            }
        }
        for (double x : m_vGuidelines) {
            const double distToGuideX = std::abs(mouseWorld.x - x);
            if (distToGuideX < tolWorld && distToGuideX < bestDist) {
                bestDist = distToGuideX;
                result.snapped = true;
                result.point = core::Point2D(x, mouseWorld.y);
                result.type = SnapType::Guideline;
            }
        }
    }

    return result;
}

SnapResult Viewport2D::evaluateTranslationWithSnap(
    const core::Point2D& startWorldPos,
    const core::Point2D& rawWorldPos,
    const core::BoundingBox2D& initialBbox,
    bool orthoShift,
    double& outDx,
    double& outDy
) const {
    double rawDx = rawWorldPos.x - startWorldPos.x;
    double rawDy = rawWorldPos.y - startWorldPos.y;
    const bool lockY = orthoShift && (std::abs(rawDx) >= std::abs(rawDy));
    const bool lockX = orthoShift && !lockY;
    if (lockY) rawDy = 0.0;
    else if (lockX) rawDx = 0.0;

    outDx = rawDx;
    outDy = rawDy;
    if (!m_snapEnabled) {
        return SnapResult{};
    }

    const SnapResult cursorSnap = findSnapPoint(rawWorldPos);
    double cursorDx = rawDx;
    double cursorDy = rawDy;
    double cursorDist = std::numeric_limits<double>::max();
    if (cursorSnap.snapped) {
        cursorDx = lockX ? 0.0 : (cursorSnap.point.x - startWorldPos.x);
        cursorDy = lockY ? 0.0 : (cursorSnap.point.y - startWorldPos.y);
        cursorDist = rawWorldPos.distanceTo(cursorSnap.point);
    }

    // Magnetic snap of the selection BoundingBox center against guidelines and origin/axes
    SnapResult centerSnap;
    double centerDist = std::numeric_limits<double>::max();
    if (initialBbox.isValid && (m_snapCenters || m_snapGuidelines)) {
        const core::Point2D initialCenter = initialBbox.center();
        const core::Point2D candCenter(initialCenter.x + rawDx, initialCenter.y + rawDy);
        const double tolWorld = static_cast<double>(m_snapTolerancePx) / m_zoomScale;

        bool snappedX = false;
        bool snappedY = false;
        double targetX = candCenter.x;
        double targetY = candCenter.y;
        double bestXDist = tolWorld;
        double bestYDist = tolWorld;

        if (m_showOriginAxes && m_snapCenters && !orthoShift) {
            const double dOrigin = candCenter.distanceTo(core::Point2D(0.0, 0.0));
            if (dOrigin < tolWorld) {
                snappedX = true;
                snappedY = true;
                targetX = 0.0;
                targetY = 0.0;
                centerDist = dOrigin;
            }
        }

        if (!(snappedX && snappedY) && m_snapGuidelines) {
            if (!lockX) {
                if (m_showOriginAxes) {
                    const double dx0 = std::abs(candCenter.x);
                    if (dx0 < bestXDist) {
                        bestXDist = dx0;
                        targetX = 0.0;
                        snappedX = true;
                    }
                }
                if (m_showGuidelines) {
                    for (double gx : m_vGuidelines) {
                        const double dx = std::abs(candCenter.x - gx);
                        if (dx < bestXDist) {
                            bestXDist = dx;
                            targetX = gx;
                            snappedX = true;
                        }
                    }
                }
            }
            if (!lockY) {
                if (m_showOriginAxes) {
                    const double dy0 = std::abs(candCenter.y);
                    if (dy0 < bestYDist) {
                        bestYDist = dy0;
                        targetY = 0.0;
                        snappedY = true;
                    }
                }
                if (m_showGuidelines) {
                    for (double gy : m_hGuidelines) {
                        const double dy = std::abs(candCenter.y - gy);
                        if (dy < bestYDist) {
                            bestYDist = dy;
                            targetY = gy;
                            snappedY = true;
                        }
                    }
                }
            }
            if (snappedX || snappedY) {
                if (snappedX && snappedY) {
                    centerDist = std::hypot(bestXDist, bestYDist);
                } else {
                    centerDist = snappedX ? bestXDist : bestYDist;
                }
            }
        }

        if (snappedX || snappedY) {
            const double cDx = snappedX ? (targetX - initialCenter.x) : rawDx;
            const double cDy = snappedY ? (targetY - initialCenter.y) : rawDy;
            centerSnap.snapped = true;
            centerSnap.type = SnapType::Center;
            centerSnap.point = core::Point2D(initialCenter.x + cDx, initialCenter.y + cDy);
            if (!cursorSnap.snapped || centerDist <= cursorDist) {
                outDx = cDx;
                outDy = cDy;
                return centerSnap;
            }
        }
    }

    if (cursorSnap.snapped) {
        outDx = cursorDx;
        outDy = cursorDy;
        return cursorSnap;
    }

    return SnapResult{};
}

void Viewport2D::drawSnapIndicator(QPainter& painter) {
    if (!m_currentSnap.snapped) return;

    const QPointF screenPt = worldToScreen(m_currentSnap.point);

    switch (m_currentSnap.type) {
        case SnapType::Endpoint:
            // High-contrast Magenta square with black border ■
            painter.setPen(QPen(Qt::black, 1.5));
            painter.setBrush(QColor(255, 0, 255));
            painter.drawRect(QRectF(screenPt.x() - 5.0, screenPt.y() - 5.0, 10.0, 10.0));
            break;
        case SnapType::Midpoint: {
            // High-contrast Cobalt Blue triangle with black border ▲
            painter.setPen(QPen(Qt::black, 1.5));
            painter.setBrush(QColor(0, 68, 204));
            QPolygonF tri;
            tri << QPointF(screenPt.x(), screenPt.y() - 6.0)
                << QPointF(screenPt.x() - 6.0, screenPt.y() + 5.0)
                << QPointF(screenPt.x() + 6.0, screenPt.y() + 5.0);
            painter.drawPolygon(tri);
            break;
        }
        case SnapType::Center:
            // Amber Orange 5px filled dot with 9px concentric ring
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor(0xD9, 0x77, 0x24), 1.0));
            painter.drawEllipse(screenPt, 4.5, 4.5);
            painter.setPen(QPen(QColor(0x18, 0x18, 0x1B), 1.0));
            painter.setBrush(QColor(0xD9, 0x77, 0x24));
            painter.drawEllipse(screenPt, 2.5, 2.5);
            break;
        case SnapType::Guideline:
            // Subtle Amber Orange 5px filled dot with dark outline
            painter.setPen(QPen(QColor(0x18, 0x18, 0x1B), 1.0));
            painter.setBrush(QColor(0xD9, 0x77, 0x24));
            painter.drawEllipse(screenPt, 2.5, 2.5);
            break;
        default: break;
    }
}

void Viewport2D::drawGuidelines(QPainter& painter) {
    if (m_hGuidelines.empty() && m_vGuidelines.empty() && !m_guidelinePreviewActive) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, false);

    // Existing horizontal guidelines
    for (size_t i = 0; i < m_hGuidelines.size(); ++i) {
        const double y = m_hGuidelines[i];
        if (std::isnan(y) || std::isinf(y)) continue;
        const double screenY = m_panOffset.y() - (y * m_zoomScale);
        if (std::isnan(screenY) || std::isinf(screenY)) continue;
        const bool isSelected = (m_selectedGuidelineType == SelectedGuidelineType::Horizontal && m_selectedGuidelineIdx == i);
        const bool isDragging = (m_guidelineDragState == GuidelineDragState::DraggingH && m_activeGuidelineIdx == i);
        const bool isLocked = (i < m_hGuidelinesLocked.size() && m_hGuidelinesLocked[i]);

        if (isDragging || isSelected) {
            painter.setPen(QPen(QColor(255, 235, 59, 230), 1.0, Qt::DashLine));
        } else if (isLocked) {
            painter.setPen(QPen(QColor(0x71, 0x71, 0x7a), 1.0, Qt::DotLine));
        } else {
            painter.setPen(QPen(QColor(0x8a, 0x8a, 0x8a), 1.0, Qt::DashLine));
        }
        painter.drawLine(QPointF(0.0, screenY), QPointF(static_cast<double>(width()), screenY));
    }

    // Existing vertical guidelines
    for (size_t i = 0; i < m_vGuidelines.size(); ++i) {
        const double x = m_vGuidelines[i];
        if (std::isnan(x) || std::isinf(x)) continue;
        const double screenX = m_panOffset.x() + (x * m_zoomScale);
        if (std::isnan(screenX) || std::isinf(screenX)) continue;
        const bool isSelected = (m_selectedGuidelineType == SelectedGuidelineType::Vertical && m_selectedGuidelineIdx == i);
        const bool isDragging = (m_guidelineDragState == GuidelineDragState::DraggingV && m_activeGuidelineIdx == i);
        const bool isLocked = (i < m_vGuidelinesLocked.size() && m_vGuidelinesLocked[i]);

        if (isDragging || isSelected) {
            painter.setPen(QPen(QColor(255, 235, 59, 230), 1.0, Qt::DashLine));
        } else if (isLocked) {
            painter.setPen(QPen(QColor(0x71, 0x71, 0x7a), 1.0, Qt::DotLine));
        } else {
            painter.setPen(QPen(QColor(0x8a, 0x8a, 0x8a), 1.0, Qt::DashLine));
        }
        painter.drawLine(QPointF(screenX, 0.0), QPointF(screenX, static_cast<double>(height())));
    }

    // Real-time drag preview from ruler
    if (m_guidelinePreviewActive && !std::isnan(m_guidelinePreviewCoord) && !std::isinf(m_guidelinePreviewCoord)) {
        painter.setPen(QPen(QColor(0x8a, 0x8a, 0x8a), 1.0, Qt::DashLine));
        QFont font("Monospace", 8, QFont::Bold);
        painter.setFont(font);

        if (m_guidelinePreviewOrientation == Qt::Horizontal) {
            const double screenY = m_panOffset.y() - (m_guidelinePreviewCoord * m_zoomScale);
            if (!std::isnan(screenY) && !std::isinf(screenY)) {
                painter.drawLine(QPointF(0.0, screenY), QPointF(static_cast<double>(width()), screenY));
                const QString label = tr("Y: %1 mm").arg(m_guidelinePreviewCoord, 0, 'f', 2);
                painter.fillRect(QRectF(18.0, screenY - 18.0, 95.0, 16.0), QColor(20, 20, 20, 220));
                painter.setPen(QColor(0, 255, 255));
                painter.drawText(QPointF(22.0, screenY - 5.0), label);
            }
        } else {
            const double screenX = m_panOffset.x() + (m_guidelinePreviewCoord * m_zoomScale);
            if (!std::isnan(screenX) && !std::isinf(screenX)) {
                painter.drawLine(QPointF(screenX, 0.0), QPointF(screenX, static_cast<double>(height())));
                const QString label = tr("X: %1 mm").arg(m_guidelinePreviewCoord, 0, 'f', 2);
                painter.fillRect(QRectF(screenX + 5.0, 12.0, 95.0, 16.0), QColor(20, 20, 20, 220));
                painter.setPen(QColor(0, 255, 255));
                painter.drawText(QPointF(screenX + 9.0, 25.0), label);
            }
        }
    }

    painter.restore();
}

void Viewport2D::drawGrid(QPainter& painter) {
    const core::Point2D worldMin = screenToWorld(QPointF(0.0, height()));
    const core::Point2D worldMax = screenToWorld(QPointF(width(), 0.0));

    double gridSpacing = 10.0;
    if (m_gridSpacingMode == core::GridSpacingMode::Fixed1Mm) {
        gridSpacing = 1.0;
    } else if (m_gridSpacingMode == core::GridSpacingMode::Fixed5Mm) {
        gridSpacing = 5.0;
    } else if (m_gridSpacingMode == core::GridSpacingMode::Fixed10Mm) {
        gridSpacing = 10.0;
    } else if (m_displayUnit == core::Unit::Inches) {
        const double pxPerIn = m_zoomScale * core::AppSettings::kMmPerInch;
        double stepIn = 1.0;
        if (pxPerIn > 250.0) stepIn = 0.05;
        else if (pxPerIn > 110.0) stepIn = 0.1;
        else if (pxPerIn > 45.0) stepIn = 0.25;
        else if (pxPerIn > 18.0) stepIn = 0.5;
        else if (pxPerIn < 6.0) stepIn = 5.0;
        else if (pxPerIn < 10.0) stepIn = 2.0;
        gridSpacing = stepIn * core::AppSettings::kMmPerInch;
    } else {
        if (m_zoomScale > 1000.0) gridSpacing = 0.01;
        else if (m_zoomScale > 100.0) gridSpacing = 0.1;
        else if (m_zoomScale > 10.0) gridSpacing = 1.0;
        else if (m_zoomScale > 4.0) gridSpacing = 5.0;
        else if (m_zoomScale < 0.05) gridSpacing = 500.0;
        else if (m_zoomScale < 0.3) gridSpacing = 100.0;
        else if (m_zoomScale < 1.0) gridSpacing = 50.0;
    }

    const double startX = std::floor(worldMin.x / gridSpacing) * gridSpacing;
    const double endX = std::ceil(worldMax.x / gridSpacing) * gridSpacing;
    const double startY = std::floor(worldMin.y / gridSpacing) * gridSpacing;
    const double endY = std::ceil(worldMax.y / gridSpacing) * gridSpacing;

    // Safety check against dense grid overdraw
    if ((endX - startX) / gridSpacing > 400 || (endY - startY) / gridSpacing > 400) {
        return;
    }

    if (m_isLight) {
        painter.setPen(QPen(QColor(0, 0, 0, 18), 1.0, Qt::SolidLine));
    } else {
        painter.setPen(QPen(QColor(255, 255, 255, 13), 1.0, Qt::SolidLine));
    }

    for (double x = startX; x <= endX; x += gridSpacing) {
        painter.drawLine(worldToScreen(core::Point2D(x, worldMin.y)),
                         worldToScreen(core::Point2D(x, worldMax.y)));
    }

    for (double y = startY; y <= endY; y += gridSpacing) {
        painter.drawLine(worldToScreen(core::Point2D(worldMin.x, y)),
                         worldToScreen(core::Point2D(worldMax.x, y)));
    }
}

void Viewport2D::drawStock(QPainter& painter) {
    const auto bounds = m_stock.physicalBounds();
    const QPointF pMin = worldToScreen(bounds.minPoint);
    const QPointF pMax = worldToScreen(bounds.maxPoint);

    const QRectF stockRect(pMin.x(), pMax.y(), pMax.x() - pMin.x(), pMin.y() - pMax.y());

    // Soft drop shadow for drafting sheet depth
    const QRectF shadowRect = stockRect.translated(3.0, 3.0);
    if (m_isLight) {
        painter.fillRect(shadowRect, QColor(148, 163, 184, 110));
    } else {
        painter.fillRect(shadowRect, QColor(60, 64, 70, 90));
    }

    // Material plate fill (Classic pure white canvas)
    painter.fillRect(stockRect, QColor(255, 255, 255));

    // Reference 2D bitmap layers (drawn beneath relief depth preview, border, and vectors)
    drawBitmapLayers(painter);

    // Active 3D relief 2.5D gold depth map (drawn beneath border, vectors, guides, and axes)
    drawReliefDepthMap(painter, stockRect);

    // Stock boundary border
    painter.setPen(QPen(m_isLight ? QColor(203, 213, 225) : QColor(160, 160, 160), 1.5, Qt::SolidLine));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(stockRect);

    // Stock dimensions label
    painter.setPen(m_isLight ? QColor(100, 116, 139) : QColor(160, 160, 160));
    painter.setFont(QFont("Arial", 9));
    painter.drawText(
        stockRect.adjusted(8, 8, -8, -8),
        Qt::AlignBottom | Qt::AlignRight,
        QStringLiteral("%1 x %2 x %3 mm")
            .arg(m_stock.width, 0, 'f', 1)
            .arg(m_stock.height, 0, 'f', 1)
            .arg(m_stock.thickness, 0, 'f', 1)
    );
}

void Viewport2D::drawReliefDepthMap(QPainter& painter, const QRectF& stockRect) {
    if (!m_showReliefDepthMap || m_reliefDepthImage.isNull() || m_reliefDepthOpacity <= 0.0) {
        return;
    }
    painter.save();
    painter.setOpacity(m_reliefDepthOpacity);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(stockRect, m_reliefDepthImage);
    painter.restore();
}

static void addSpanToPainterPath(
    QPainterPath& path,
    const core::Node2D& nA,
    const core::Node2D& nB,
    const std::function<QPointF(const core::Point2D&)>& toScreen
) {
    if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-9) {
        const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
        for (const auto& bz : beziers) {
            path.cubicTo(toScreen(bz.p1), toScreen(bz.p2), toScreen(bz.p3));
        }
    } else if (nA.hasHandleOut || nB.hasHandleIn) {
        const auto cp1 = toScreen(nA.hasHandleOut ? nA.handleOut : nA.point);
        const auto cp2 = toScreen(nB.hasHandleIn ? nB.handleIn : nB.point);
        path.cubicTo(cp1, cp2, toScreen(nB.point));
    } else {
        path.lineTo(toScreen(nB.point));
    }
}

// ---------------------------------------------------------------------------
// Pure Wireframe Vector Rendering (NO SOLID FILL - Wireframe CAD Style)
// ---------------------------------------------------------------------------
void Viewport2D::drawVectors(QPainter& painter) {
    painter.setBrush(Qt::NoBrush); // STRICTLY NO FILL
    painter.setRenderHint(QPainter::Antialiasing, true);

    // Two-pass rendering: draw all unselected vectors first, then draw selected
    // vectors on top across all layers so overlapping upper layers cannot occlude selection.
    for (int pass = 0; pass < 2; ++pass) {
        const bool drawSelectedPass = (pass == 1);
        for (size_t l = 0; l < m_layers.size(); ++l) {
            const auto& layer = m_layers[l];
            if (!layer.visible) continue;

            QColor layerColor(QString::fromStdString(layer.color));
            if (!layerColor.isValid() || layer.color == "#faffd9" || layerColor.lightness() > 230) {
                layerColor = QColor(0, 0, 0); // Default black vector
            }

            for (size_t p = 0; p < layer.polylines.size(); ++p) {
                const auto& poly = layer.polylines[p];
                if (poly.pointCount() < 2) continue;

                const bool isSelected = isVectorSelected(l, p);
                if (isSelected != drawSelectedPass) continue;

                if (isSelected) {
                    // Highlight grouped vectors in vibrant blue (#0000ff); ungrouped in vibrant magenta (#ff00ff)
                    if (poly.groupId() > 0) {
                        painter.setPen(QPen(QColor(0, 0, 255), 1.5, Qt::SolidLine));
                    } else {
                        painter.setPen(QPen(QColor(255, 0, 255), 1.5, Qt::SolidLine));
                    }
                } else {
                    // Unselected vector in crisp technical hairline (1.0px)
                    painter.setPen(QPen(layerColor, 1.0, Qt::SolidLine));
                }

                QPainterPath path;
                const auto& nodes = poly.nodes();
                path.moveTo(worldToScreen(nodes[0].point));

                for (size_t i = 1; i < nodes.size(); ++i) {
                    addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                        return worldToScreen(pt);
                    });
                }

                if (poly.isClosed() && nodes.size() >= 2) {
                    addSpanToPainterPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                        return worldToScreen(pt);
                    });
                    path.closeSubpath();
                }

                painter.drawPath(path);
            }
        }
    }

    // Draw trim scissors preview highlight (vibrant red dashed stroke)
    if (m_currentTool == CanvasTool::Trim && m_hasTrimPreview && m_trimPreviewPiece.pointCount() >= 2) {
        painter.save();
        QPen previewPen(QColor(0xff, 0x17, 0x44), 3.5, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(previewPen);
        QPainterPath path;
        const auto& nodes = m_trimPreviewPiece.nodes();
        path.moveTo(worldToScreen(nodes[0].point));
        for (size_t i = 1; i < nodes.size(); ++i) {
            addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
        }
        if (m_trimPreviewPiece.isClosed() && nodes.size() >= 2) {
            addSpanToPainterPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
            path.closeSubpath();
        }
        painter.drawPath(path);
        painter.restore();
    }

    // Draw slice rubberband cutting line (vibrant orange with extended guide)
    if (m_currentTool == CanvasTool::Slice && m_isSlicing) {
        painter.save();
        const QPointF s1 = worldToScreen(m_sliceStartPoint);
        const QPointF s2 = worldToScreen(m_sliceCurrentPoint);

        const double dx = s2.x() - s1.x();
        const double dy = s2.y() - s1.y();
        const double len = std::hypot(dx, dy);

        if (len > 2.0) {
            const double dirX = dx / len;
            const double dirY = dy / len;
            const double extLen = 5000.0;
            const QPointF far1(s1.x() - dirX * extLen, s1.y() - dirY * extLen);
            const QPointF far2(s2.x() + dirX * extLen, s2.y() + dirY * extLen);

            // Extended guide in thin dashed amber
            QPen guidePen(QColor(0xff, 0x91, 0x00, 140), 1.0, Qt::DashLine);
            painter.setPen(guidePen);
            painter.drawLine(far1, far2);
        }

        // Active segment in thick vibrant orange with round endpoints
        QPen cutPen(QColor(0xff, 0x6d, 0x00), 2.5, Qt::SolidLine, Qt::RoundCap);
        painter.setPen(cutPen);
        painter.drawLine(s1, s2);

        // Circular end markers
        painter.setBrush(QColor(0xff, 0x91, 0x00));
        painter.setPen(QPen(Qt::white, 1.5));
        painter.drawEllipse(s1, 4.0, 4.0);
        painter.drawEllipse(s2, 4.0, 4.0);

        painter.restore();
    }
}

void Viewport2D::drawToolpaths2D(QPainter& painter) {
    if (m_toolpaths.empty()) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    // Pass 1: Lamp 2 (Tool Diameter Sweep / Footprint)
    // Rendered first so that nominal centerline & plunge markers draw clearly on top
    for (const auto& tp : m_toolpaths) {
        if (tp.isLegacyReference || cam::is3DStrategy(tp.strategy)) {
            continue;
        }
        if (!tp.visible2dFootprint || tp.points.size() < 2) continue;

        const double toolDiam = (tp.tool.diameter > 0.0) ? tp.tool.diameter : 3.0;
        const double widthPx = std::max(1.0, toolDiam * m_zoomScale);

        const bool isSelected = (tp.id == m_selectedToolpathId);
        // Tool sweep footprint: Antique Gold transparent (#c5a059, 30% alpha)
        const QColor footprintColor = isSelected ? QColor(218, 185, 95, 105) : QColor(197, 160, 89, 75);

        QPainterPath cutPath;
        bool inCut = false;

        for (size_t i = 1; i < tp.points.size(); ++i) {
            const auto& p0 = tp.points[i - 1];
            const auto& p1 = tp.points[i];

            if (p1.motion == postp::MotionType::Rapid) {
                inCut = false;
                continue;
            }

            const QPointF pt0 = worldToScreen(core::Point2D(p0.x, p0.y));
            const QPointF pt1 = worldToScreen(core::Point2D(p1.x, p1.y));

            if (!inCut) {
                cutPath.moveTo(pt0);
                inCut = true;
            }

            if (p1.isArc || p1.motion == postp::MotionType::ArcCW || p1.motion == postp::MotionType::ArcCCW) {
                const double cx = p0.x + p1.i;
                const double cy = p0.y + p1.j;
                const double rad = std::hypot(p1.i, p1.j);
                if (rad < 1e-4) {
                    cutPath.lineTo(pt1);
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
                    for (int s = 1; s <= steps; ++s) {
                        const double t = static_cast<double>(s) / static_cast<double>(steps);
                        const double ang = startAng + (endAng - startAng) * t;
                        const double x = cx + rad * std::cos(ang);
                        const double y = cy + rad * std::sin(ang);
                        cutPath.lineTo(worldToScreen(core::Point2D(x, y)));
                    }
                }
            } else {
                cutPath.lineTo(pt1);
            }
        }

        if (!cutPath.isEmpty()) {
            QPainterPathStroker stroker;
            stroker.setWidth(widthPx);
            stroker.setCapStyle(Qt::RoundCap);
            stroker.setJoinStyle(Qt::RoundJoin);
            const QPainterPath stroke = stroker.createStroke(cutPath);
            painter.fillPath(stroke, footprintColor);
        }

        // Draw tool circles for drilling or pure vertical plunges
        if (tp.strategy == cam::ToolpathStrategy::Halftone) {
            const double halfAngRad = std::clamp((tp.tool.vAngle > 0.0 ? tp.tool.vAngle : 60.0) * 0.5, 0.5, 89.0) * (std::numbers::pi / 180.0);
            const double tanHalf = std::tan(halfAngRad);
            const double tipR = tp.tool.effectiveTipDiameter() * 0.5;
            const double maxR = (tp.tool.diameter > 0.0) ? (tp.tool.diameter * 0.5) : 10.0;
            painter.setPen(Qt::NoPen);
            painter.setBrush(footprintColor);
            for (size_t i = 1; i < tp.points.size(); ++i) {
                const auto& prev = tp.points[i - 1];
                const auto& pt = tp.points[i];
                if (pt.motion != postp::MotionType::Rapid &&
                    pt.z < -0.005 &&
                    std::abs(prev.x - pt.x) < 1e-4 &&
                    std::abs(prev.y - pt.y) < 1e-4) {
                    const double cutR = std::clamp(tipR + std::abs(pt.z) * tanHalf, 0.05, maxR);
                    const double rPx = std::max(0.8, cutR * m_zoomScale);
                    painter.drawEllipse(worldToScreen(core::Point2D(pt.x, pt.y)), rPx, rPx);
                }
            }
        } else {
            for (size_t i = 0; i < tp.points.size(); ++i) {
                const auto& pt = tp.points[i];
                if (tp.strategy == cam::ToolpathStrategy::Drilling ||
                    (i > 0 && tp.points[i].motion != postp::MotionType::Rapid &&
                     std::abs(tp.points[i - 1].x - pt.x) < 1e-4 && std::abs(tp.points[i - 1].y - pt.y) < 1e-4)) {
                    const QPointF sc = worldToScreen(core::Point2D(pt.x, pt.y));
                    const double r = widthPx / 2.0;
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(footprintColor);
                    painter.drawEllipse(sc, r, r);
                }
            }
        }
    }

    // Pass 2: Lamp 1 (Nominal Centerline)
    for (const auto& tp : m_toolpaths) {
        if (tp.isLegacyReference || cam::is3DStrategy(tp.strategy)) {
            continue;
        }
        if (!tp.visible2dCenter || tp.points.size() < 2) continue;

        const bool isSelected = (tp.id == m_selectedToolpathId);
        QColor feedColor = isSelected ? QColor(199, 0, 0) : QColor(117, 0, 0);
        if (!isSelected && !tp.colorHex.empty() && tp.colorHex[0] == '#') {
            const QColor qc(QString::fromStdString(tp.colorHex));
            if (qc.isValid()) {
                feedColor = qc;
            }
        }

        const double feedWidth = 1.0; // Strictly 1.0 px matching CAD vector standard
        QPen feedPen(feedColor, feedWidth, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
        feedPen.setCosmetic(true);
        const QColor plungeColor(255, 214, 0); // #ffd600 yellow plunge
        QPen plungePen(plungeColor, feedWidth, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
        plungePen.setCosmetic(true);

        // Deduplicate overlapping 2D segments across multi-depth Z passes while preserving
        // distinct complementary arcs (e.g. two 180-deg semicircles sharing identical endpoints)
        std::set<std::tuple<int64_t, int64_t, int64_t>> drawnSegments2D;
        auto packCoord = [](double x, double y) -> int64_t {
            const int32_t ix = static_cast<int32_t>(std::round(x * 100.0));
            const int32_t iy = static_cast<int32_t>(std::round(y * 100.0));
            return (static_cast<int64_t>(ix) << 32) | (static_cast<int64_t>(iy) & 0xFFFFFFFFLL);
        };
        auto makeSegmentKey = [&](double x0, double y0, double x1, double y1, double midX, double midY) {
            const int64_t c0 = packCoord(x0, y0);
            const int64_t c1 = packCoord(x1, y1);
            const int64_t cMid = packCoord(midX, midY);
            return (c0 < c1) ? std::make_tuple(c0, c1, cMid) : std::make_tuple(c1, c0, cMid);
        };

        double accumulatedArrowDist = 50.0;
        const double arrowIntervalPx = (tp.strategy == cam::ToolpathStrategy::Halftone) ? 220.0 : 110.0;

        auto appendArrowToPath = [&](QPainterPath& target, const QPointF& from, const QPointF& to) {
            if (!m_showToolpathDirectionArrows) return;
            const double dx = to.x() - from.x();
            const double dy = to.y() - from.y();
            const double len = std::hypot(dx, dy);
            if (len < 6.0) return;
            const QPointF mid = (from + to) * 0.5;
            const double ux = dx / len;
            const double uy = dy / len;
            const double nx = -uy;
            const double ny = ux;
            const double arrowLen = 5.0;
            const double arrowHalfWidth = 2.5;
            const QPointF tip = mid + QPointF(ux * (arrowLen * 0.5), uy * (arrowLen * 0.5));
            const QPointF base = tip - QPointF(ux * arrowLen, uy * arrowLen);
            target.moveTo(tip);
            target.lineTo(base + QPointF(nx * arrowHalfWidth, ny * arrowHalfWidth));
            target.lineTo(base - QPointF(nx * arrowHalfWidth, ny * arrowHalfWidth));
            target.closeSubpath();
        };

        auto drawArrowAt = [&](const QPointF& from, const QPointF& to) {
            if (!m_showToolpathDirectionArrows) return;
            QPainterPath arrowPath;
            appendArrowToPath(arrowPath, from, to);
            if (!arrowPath.isEmpty()) {
                painter.setBrush(feedColor);
                painter.setPen(Qt::NoPen);
                painter.drawPath(arrowPath);
            }
        };

        if (tp.strategy == cam::ToolpathStrategy::Halftone) {
            QPainterPath feedPath;
            QPainterPath arrowsPath;
            std::vector<QPointF> plungePts;
            plungePts.reserve(tp.points.size() / 3);
            bool pathActive = false;

            for (size_t i = 1; i < tp.points.size(); ++i) {
                const auto& p0 = tp.points[i - 1];
                const auto& p1 = tp.points[i];
                if (p1.motion == postp::MotionType::Rapid) {
                    accumulatedArrowDist = 50.0;
                    pathActive = false;
                    continue;
                }
                const double dz = p1.z - p0.z;
                const double dxy = std::hypot(p1.x - p0.x, p1.y - p0.y);
                const bool isPlunge = (dz < -0.01 && (dxy < 0.05 || std::abs(dz) > 1.8 * dxy));
                const QPointF pt1 = worldToScreen(core::Point2D(p1.x, p1.y));
                if (isPlunge) {
                    plungePts.push_back(pt1);
                    pathActive = false;
                    continue;
                }
                const QPointF pt0 = worldToScreen(core::Point2D(p0.x, p0.y));
                if (!pathActive) {
                    feedPath.moveTo(pt0);
                    pathActive = true;
                }
                feedPath.lineTo(pt1);
                accumulatedArrowDist += std::hypot(pt1.x() - pt0.x(), pt1.y() - pt0.y());
                if (accumulatedArrowDist >= arrowIntervalPx) {
                    appendArrowToPath(arrowsPath, pt0, pt1);
                    accumulatedArrowDist = 0.0;
                }
            }

            if (!feedPath.isEmpty()) {
                painter.setPen(feedPen);
                painter.setBrush(Qt::NoBrush);
                painter.drawPath(feedPath);
            }
            if (!arrowsPath.isEmpty()) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(feedColor);
                painter.drawPath(arrowsPath);
            }
            if (!plungePts.empty()) {
                painter.setBrush(Qt::NoBrush);
                QPen outlinePen(QColor(0, 0, 0, 160), 4.6, Qt::SolidLine, Qt::RoundCap);
                outlinePen.setCosmetic(true);
                painter.setPen(outlinePen);
                painter.drawPoints(plungePts.data(), static_cast<int>(plungePts.size()));

                QPen dotPen(plungeColor, 3.4, Qt::SolidLine, Qt::RoundCap);
                dotPen.setCosmetic(true);
                painter.setPen(dotPen);
                painter.drawPoints(plungePts.data(), static_cast<int>(plungePts.size()));
            }
            continue;
        }

        for (size_t i = 1; i < tp.points.size(); ++i) {
            const auto& p0 = tp.points[i - 1];
            const auto& p1 = tp.points[i];
            const QPointF pt0 = worldToScreen(core::Point2D(p0.x, p0.y));
            const QPointF pt1 = worldToScreen(core::Point2D(p1.x, p1.y));

            if (p1.motion == postp::MotionType::Rapid) {
                // In 2D view, do not draw rapid G00 moves; keep rapid moves strictly in 3D View
                accumulatedArrowDist = 50.0;
            } else {
                const double dz = p1.z - p0.z;
                const double dxy = std::hypot(p1.x - p0.x, p1.y - p0.y);
                const bool isPlunge = (dz < -0.01 && (dxy < 0.1 || std::abs(dz) > 1.8 * dxy));

                if (p1.isArc || p1.motion == postp::MotionType::ArcCW || p1.motion == postp::MotionType::ArcCCW) {
                    const double cx = p0.x + p1.i;
                    const double cy = p0.y + p1.j;
                    const double rad = std::hypot(p1.i, p1.j);
                    if (rad < 1e-4) {
                        const auto segKey = makeSegmentKey(
                            p0.x, p0.y, p1.x, p1.y, (p0.x + p1.x) * 0.5, (p0.y + p1.y) * 0.5);
                        if (isPlunge || drawnSegments2D.insert(segKey).second) {
                            painter.setPen(isPlunge ? plungePen : feedPen);
                            painter.drawLine(pt0, pt1);
                            if (isPlunge) {
                                painter.setPen(QPen(QColor(0, 0, 0, 180), 0.75));
                                painter.setBrush(plungeColor);
                                painter.drawEllipse(pt1, 2.5, 2.5);
                            } else {
                                accumulatedArrowDist += std::hypot(pt1.x() - pt0.x(), pt1.y() - pt0.y());
                                if (accumulatedArrowDist >= arrowIntervalPx) {
                                    drawArrowAt(pt0, pt1);
                                    accumulatedArrowDist = 0.0;
                                }
                            }
                        }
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
                        const double midAng = 0.5 * (startAng + endAng);
                        const auto arcKey = makeSegmentKey(
                            p0.x, p0.y, p1.x, p1.y, cx + rad * std::cos(midAng), cy + rad * std::sin(midAng));
                        if (isPlunge || drawnSegments2D.insert(arcKey).second) {
                            painter.setPen(isPlunge ? plungePen : feedPen);
                            QPointF prevPt = pt0;
                            for (int s = 1; s <= steps; ++s) {
                                const double t = static_cast<double>(s) / static_cast<double>(steps);
                                const double ang = startAng + (endAng - startAng) * t;
                                const double x = cx + rad * std::cos(ang);
                                const double y = cy + rad * std::sin(ang);
                                const QPointF currPt = worldToScreen(core::Point2D(x, y));
                                painter.drawLine(prevPt, currPt);
                                if (!isPlunge) {
                                    accumulatedArrowDist += std::hypot(currPt.x() - prevPt.x(), currPt.y() - prevPt.y());
                                    if (accumulatedArrowDist >= arrowIntervalPx) {
                                        drawArrowAt(prevPt, currPt);
                                        accumulatedArrowDist = 0.0;
                                    }
                                }
                                prevPt = currPt;
                            }
                        }
                        if (isPlunge) {
                            painter.setPen(QPen(QColor(0, 0, 0, 180), 0.75));
                            painter.setBrush(plungeColor);
                            painter.drawEllipse(pt1, 2.5, 2.5);
                        }
                    }
                } else {
                    if (isPlunge) {
                        painter.setPen(plungePen);
                        painter.drawLine(pt0, pt1);
                        painter.setPen(QPen(QColor(0, 0, 0, 180), 0.75));
                        painter.setBrush(plungeColor);
                        painter.drawEllipse(pt1, 2.5, 2.5);
                    } else {
                        const auto segKey = makeSegmentKey(
                            p0.x, p0.y, p1.x, p1.y, (p0.x + p1.x) * 0.5, (p0.y + p1.y) * 0.5);
                        if (drawnSegments2D.insert(segKey).second) {
                            painter.setPen(feedPen);
                            painter.drawLine(pt0, pt1);
                            accumulatedArrowDist += std::hypot(pt1.x() - pt0.x(), pt1.y() - pt0.y());
                            if (accumulatedArrowDist >= arrowIntervalPx) {
                                drawArrowAt(pt0, pt1);
                                accumulatedArrowDist = 0.0;
                            }
                        }
                    }
                }
            }
        }
    }

    painter.restore();
}

static bool calculateArc3Points(const core::Point2D& p0, const core::Point2D& p1, const core::Point2D& p2,
                                core::Point2D& outCenter, double& outRadius, double& outStartAngleRad, double& outEndAngleRad) {
    const double d = 2.0 * (p0.x * (p1.y - p2.y) + p1.x * (p2.y - p0.y) + p2.x * (p0.y - p1.y));
    if (std::abs(d) < 1e-7) return false;

    const double p0Sq = p0.x * p0.x + p0.y * p0.y;
    const double p1Sq = p1.x * p1.x + p1.y * p1.y;
    const double p2Sq = p2.x * p2.x + p2.y * p2.y;

    outCenter.x = (p0Sq * (p1.y - p2.y) + p1Sq * (p2.y - p0.y) + p2Sq * (p0.y - p1.y)) / d;
    outCenter.y = (p0Sq * (p2.x - p1.x) + p1Sq * (p0.x - p2.x) + p2Sq * (p1.x - p0.x)) / d;
    outRadius = outCenter.distanceTo(p0);

    const double a0 = std::atan2(p0.y - outCenter.y, p0.x - outCenter.x);
    const double a1 = std::atan2(p1.y - outCenter.y, p1.x - outCenter.x);

    const double cross = (p1.x - p0.x) * (p2.y - p0.y) - (p1.y - p0.y) * (p2.x - p0.x);
    if (cross > 0) {
        outStartAngleRad = a0;
        outEndAngleRad = (a1 < a0) ? (a1 + 2.0 * std::numbers::pi) : a1;
    } else {
        outStartAngleRad = a1;
        outEndAngleRad = (a0 < a1) ? (a0 + 2.0 * std::numbers::pi) : a0;
    }
    return true;
}

void Viewport2D::drawActiveDrawing(QPainter& painter) {
    if (m_showTextPreview && !m_textPreviewPolys.empty()) {
        painter.save();
        const QPen textPen(QColor(0, 130, 255), 1.5, Qt::DashLine);
        painter.setPen(textPen);
        painter.setBrush(Qt::NoBrush);

        for (const auto& poly : m_textPreviewPolys) {
            const auto& nodes = poly.nodes();
            if (nodes.size() < 2) continue;
            QPainterPath path;
            path.moveTo(worldToScreen(nodes[0].point));
            for (size_t i = 1; i < nodes.size(); ++i) {
                addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                    return worldToScreen(pt);
                });
            }
            if (poly.isClosed() && nodes.size() >= 2) {
                addSpanToPainterPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                    return worldToScreen(pt);
                });
                path.closeSubpath();
            }
            painter.drawPath(path);
        }

        // Draw crosshair at text insertion origin
        const QPointF scOrigin = worldToScreen(m_textPreviewOrigin);
        painter.setPen(QPen(QColor(255, 60, 60), 1.5, Qt::SolidLine));
        painter.drawLine(QPointF(scOrigin.x() - 8, scOrigin.y()), QPointF(scOrigin.x() + 8, scOrigin.y()));
        painter.drawLine(QPointF(scOrigin.x(), scOrigin.y() - 8), QPointF(scOrigin.x(), scOrigin.y() + 8));
        painter.drawEllipse(scOrigin, 3.0, 3.0);
        painter.restore();
    }

    auto drawDimBadge = [&](const QPointF& pos, const QString& text) {
        QFont font(QStringLiteral("sans-serif"), 9);
        painter.setFont(font);
        QFontMetrics fm(font);
        const int tw = fm.horizontalAdvance(text);
        const int th = fm.height();
        const QRectF badge(pos.x() + 8.0, pos.y() - th - 4.0, tw + 8.0, th + 4.0);
        painter.setPen(QPen(QColor(180, 180, 180, 200), 1.0));
        painter.setBrush(QColor(250, 250, 250, 230));
        painter.drawRoundedRect(badge, 2.0, 2.0);
        painter.setPen(QColor(40, 40, 40));
        painter.drawText(badge, Qt::AlignCenter, text);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 102, 204), 1.5, Qt::DashLine));
    };

    if (m_draftShape.active) {
        painter.setBrush(Qt::NoBrush);
        const QColor rubberbandColor(0, 102, 204);
        painter.setPen(QPen(rubberbandColor, 1.5, Qt::DashLine));

        if (m_draftShape.type == DraftShapeType::Rectangle &&
            m_draftShape.rectWidth > 0.01 && m_draftShape.rectHeight > 0.01) {

            const double w = m_draftShape.rectWidth;
            const double h = m_draftShape.rectHeight;
            const double cx = m_draftShape.rectCenterX;
            const double cy = m_draftShape.rectCenterY;
            const core::Point2D origin(cx - w * 0.5, cy - h * 0.5);

            if (m_draftShape.rectCornerRadius > 1e-4) {
                auto poly = geometry::createRectangle(origin, w, h, m_draftShape.rectCornerRadius, geometry::CornerType::Fillet);
                const auto& nodes = poly.nodes();
                if (nodes.size() >= 2) {
                    QPainterPath path;
                    path.moveTo(worldToScreen(nodes[0].point));
                    for (size_t i = 1; i < nodes.size(); ++i) {
                        addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                            return worldToScreen(pt);
                        });
                    }
                    addSpanToPainterPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                        return worldToScreen(pt);
                    });
                    path.closeSubpath();
                    painter.drawPath(path);
                }
            } else {
                const QPointF sp0 = worldToScreen(origin);
                const QPointF sp1 = worldToScreen(core::Point2D(origin.x + w, origin.y + h));
                const QRectF r(
                    std::min(sp0.x(), sp1.x()),
                    std::min(sp0.y(), sp1.y()),
                    std::abs(sp1.x() - sp0.x()),
                    std::abs(sp1.y() - sp0.y())
                );
                painter.drawRect(r);
            }

            const QPointF badgePos = worldToScreen(core::Point2D(cx + w * 0.5, cy - h * 0.5));
            drawDimBadge(badgePos, tr("W: %1 mm, H: %2 mm")
                .arg(w, 0, 'f', 1).arg(h, 0, 'f', 1));
        } else if (m_draftShape.type == DraftShapeType::Circle && m_draftShape.circleRadius > 0.01) {
            const double r = m_draftShape.circleRadius;
            const QPointF center = worldToScreen(core::Point2D(m_draftShape.circleCenterX, m_draftShape.circleCenterY));
            const double screenR = r * m_zoomScale;
            painter.drawEllipse(center, screenR, screenR);

            const QPointF badgePos = worldToScreen(core::Point2D(m_draftShape.circleCenterX + r, m_draftShape.circleCenterY));
            drawDimBadge(badgePos, tr("R: %1 mm, D: %2 mm")
                .arg(r, 0, 'f', 1).arg(r * 2.0, 0, 'f', 1));
        } else if (m_draftShape.type == DraftShapeType::Ellipse && m_draftShape.ellipseRx > 0.01 && m_draftShape.ellipseRy > 0.01) {
            const double rx = m_draftShape.ellipseRx;
            const double ry = m_draftShape.ellipseRy;
            const QPointF center = worldToScreen(core::Point2D(m_draftShape.ellipseCenterX, m_draftShape.ellipseCenterY));
            painter.save();
            painter.translate(center);
            if (std::abs(m_draftShape.ellipseAngle) > 1e-4) {
                painter.rotate(-m_draftShape.ellipseAngle);
            }
            painter.drawEllipse(QPointF(0, 0), rx * m_zoomScale, ry * m_zoomScale);
            painter.restore();

            const QPointF badgePos = worldToScreen(core::Point2D(m_draftShape.ellipseCenterX + rx, m_draftShape.ellipseCenterY));
            drawDimBadge(badgePos, tr("Rx: %1 mm, Ry: %2 mm")
                .arg(rx, 0, 'f', 1).arg(ry, 0, 'f', 1));
        } else if (m_draftShape.type == DraftShapeType::Polygon && m_draftShape.polygonRadius > 0.01) {
            auto poly = core::Polyline::createPolygon(
                core::Point2D(m_draftShape.polygonCenterX, m_draftShape.polygonCenterY),
                m_draftShape.polygonSides,
                m_draftShape.polygonRadius,
                m_draftShape.polygonAngle
            );
            QPolygonF scrPoly;
            for (const auto& node : poly.nodes()) {
                scrPoly << worldToScreen(node.point);
            }
            if (!scrPoly.isEmpty()) {
                scrPoly << scrPoly.first();
                painter.drawPolyline(scrPoly);
            }
            const QPointF badgePos = worldToScreen(core::Point2D(m_draftShape.polygonCenterX + m_draftShape.polygonRadius, m_draftShape.polygonCenterY));
            drawDimBadge(badgePos, tr("Sides: %1, R: %2 mm")
                .arg(m_draftShape.polygonSides).arg(m_draftShape.polygonRadius, 0, 'f', 1));
        } else if (m_draftShape.type == DraftShapeType::Star && m_draftShape.starRadiusOuter > 0.01) {
            auto poly = core::Polyline::createStar(
                core::Point2D(m_draftShape.starCenterX, m_draftShape.starCenterY),
                m_draftShape.starPoints,
                m_draftShape.starRadiusOuter,
                m_draftShape.starRadiusInner,
                m_draftShape.starAngle
            );
            QPolygonF scrPoly;
            for (const auto& node : poly.nodes()) {
                scrPoly << worldToScreen(node.point);
            }
            if (!scrPoly.isEmpty()) {
                scrPoly << scrPoly.first();
                painter.drawPolyline(scrPoly);
            }
            const QPointF badgePos = worldToScreen(core::Point2D(m_draftShape.starCenterX + m_draftShape.starRadiusOuter, m_draftShape.starCenterY));
            drawDimBadge(badgePos, tr("Points: %1, R: %2 mm")
                .arg(m_draftShape.starPoints).arg(m_draftShape.starRadiusOuter, 0, 'f', 1));
        } else if (m_draftShape.type == DraftShapeType::Line && m_draftShape.lineLength > 0.01) {
            const QPointF sp0 = worldToScreen(core::Point2D(m_draftShape.lineStartX, m_draftShape.lineStartY));
            const QPointF sp1 = worldToScreen(core::Point2D(m_draftShape.lineEndX, m_draftShape.lineEndY));
            painter.drawLine(sp0, sp1);
            painter.drawEllipse(sp0, 3.5, 3.5);
            painter.drawEllipse(sp1, 3.5, 3.5);
            const QPointF badgePos = (sp0 + sp1) * 0.5;
            drawDimBadge(badgePos, tr("Length: %1 mm, Angle: %2°")
                .arg(m_draftShape.lineLength, 0, 'f', 2)
                .arg(m_draftShape.lineAngle, 0, 'f', 1));
        } else if (m_draftShape.type == DraftShapeType::Arc && m_draftShape.arcRadius > 0.01) {
            const double a1Rad = m_draftShape.arcStartAngle * (std::numbers::pi / 180.0);
            const double a2Rad = m_draftShape.arcEndAngle * (std::numbers::pi / 180.0);
            const core::Point2D center(m_draftShape.arcCenterX, m_draftShape.arcCenterY);
            const auto poly = core::Polyline::createArc(center, m_draftShape.arcRadius, a1Rad, a2Rad);
            const auto& nodes = poly.nodes();
            if (!nodes.empty()) {
                QPainterPath path;
                path.moveTo(worldToScreen(nodes[0].point));
                for (size_t i = 1; i < nodes.size(); ++i) {
                    addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                        return worldToScreen(pt);
                    });
                }
                painter.drawPath(path);
            }
            const QPointF scCenter = worldToScreen(center);
            painter.save();
            painter.setPen(QPen(QColor(0, 102, 204, 150), 1.0, Qt::DotLine));
            if (!nodes.empty()) {
                painter.drawLine(scCenter, worldToScreen(nodes.front().point));
                painter.drawLine(scCenter, worldToScreen(nodes.back().point));
            }
            painter.drawEllipse(scCenter, 3.0, 3.0);
            painter.restore();

            double sweepDeg = m_draftShape.arcEndAngle - m_draftShape.arcStartAngle;
            while (sweepDeg < 0.0) sweepDeg += 360.0;
            while (sweepDeg >= 360.0) sweepDeg -= 360.0;
            if (std::abs(m_draftShape.arcEndAngle - m_draftShape.arcStartAngle) >= 360.0) sweepDeg = 360.0;
            const QPointF badgePos = scCenter + QPointF(10, -10);
            drawDimBadge(badgePos, tr("R: %1 mm, Sweep: %2°")
                .arg(m_draftShape.arcRadius, 0, 'f', 1)
                .arg(sweepDeg, 0, 'f', 1));
        }
    }

    if (!m_isDrawing) return;

    painter.setBrush(Qt::NoBrush); // STRICTLY NO FILL
    const QColor rubberbandColor(0, 102, 204); // Vibrant blue dashed line for high contrast
    painter.setPen(QPen(rubberbandColor, 1.5, Qt::DashLine));

    switch (m_currentTool) {
        case CanvasTool::DrawRectangle:
        case CanvasTool::DrawCircle:
        case CanvasTool::DrawEllipse:
        case CanvasTool::DrawPolygon:
        case CanvasTool::DrawStar:
            break;
        case CanvasTool::DrawLine: {
            if (!m_currentLinePoly.empty()) {
                QPainterPath path;
                const auto& nodes = m_currentLinePoly.nodes();
                path.moveTo(worldToScreen(nodes[0].point));
                for (size_t i = 1; i < nodes.size(); ++i) {
                    path.lineTo(worldToScreen(nodes[i].point));
                }
                path.lineTo(worldToScreen(m_currentWorldPos));
                painter.drawPath(path);

                const auto lastPt = nodes.back().point;
                const double len = lastPt.distanceTo(m_currentWorldPos);
                const double angle = std::atan2(m_currentWorldPos.y - lastPt.y, m_currentWorldPos.x - lastPt.x) * (180.0 / std::numbers::pi);
                drawDimBadge(worldToScreen(m_currentWorldPos),
                    tr("L: %1 mm, Ang: %2°")
                        .arg(len, 0, 'f', 1)
                        .arg(angle, 0, 'f', 1));
            }
            break;
        }
        case CanvasTool::DrawBezier: {
            if (!m_currentLinePoly.empty()) {
                QPainterPath path;
                const auto& nodes = m_currentLinePoly.nodes();
                path.moveTo(worldToScreen(nodes[0].point));
                for (size_t i = 1; i < nodes.size(); ++i) {
                    addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                        return worldToScreen(pt);
                    });
                }

                // Rubberband span to active mouse position
                if (!m_isDraggingBezierHandle) {
                    const auto& lastNode = nodes.back();
                    if (lastNode.hasHandleOut) {
                        const QPointF p1 = worldToScreen(lastNode.handleOut);
                        const QPointF p3 = worldToScreen(m_currentWorldPos);
                        path.cubicTo(p1, p3, p3);
                    } else {
                        path.lineTo(worldToScreen(m_currentWorldPos));
                    }
                }
                painter.drawPath(path);

                // Draw handles of current node if actively being dragged
                if (m_isDraggingBezierHandle) {
                    const auto& lastNode = nodes.back();
                    if (lastNode.hasHandleOut) {
                        painter.setPen(QPen(QColor(255, 100, 100), 1.0, Qt::DashLine));
                        painter.drawLine(worldToScreen(lastNode.point), worldToScreen(lastNode.handleOut));
                        painter.setPen(QPen(Qt::black, 1.0));
                        painter.setBrush(QColor(255, 100, 100));
                        painter.drawEllipse(worldToScreen(lastNode.handleOut), 4.0, 4.0);
                    }
                    if (lastNode.hasHandleIn) {
                        painter.setPen(QPen(QColor(100, 180, 255), 1.0, Qt::DashLine));
                        painter.drawLine(worldToScreen(lastNode.point), worldToScreen(lastNode.handleIn));
                        painter.setPen(QPen(Qt::black, 1.0));
                        painter.setBrush(QColor(100, 180, 255));
                        painter.drawEllipse(worldToScreen(lastNode.handleIn), 4.0, 4.0);
                    }
                }

                const auto lastPt = nodes.back().point;
                const double len = lastPt.distanceTo(m_currentWorldPos);
                drawDimBadge(worldToScreen(m_currentWorldPos),
                    tr("Bézier L: %1 mm").arg(len, 0, 'f', 1));
            }
            break;
        }
        case CanvasTool::DrawArc: {
            if (m_arcDrawMode == ArcDrawMode::ThreePoints) {
                if (m_arcStep == 1) {
                    painter.drawLine(worldToScreen(m_arcP0), worldToScreen(m_currentWorldPos));
                    const double len = m_arcP0.distanceTo(m_currentWorldPos);
                    drawDimBadge(worldToScreen(m_currentWorldPos),
                                 tr("Chord: %1 mm (Click End)").arg(len, 0, 'f', 1));
                } else if (m_arcStep == 2) {
                    core::Point2D center;
                    double radius = 0.0, a0 = 0.0, a1 = 0.0;
                    if (calculateArc3Points(m_arcP0, m_arcP1, m_currentWorldPos, center, radius, a0, a1)) {
                        const auto poly = core::Polyline::createArc(center, radius, a0, a1);
                        QPainterPath path;
                        const auto& nodes = poly.nodes();
                        if (!nodes.empty()) {
                            path.moveTo(worldToScreen(nodes[0].point));
                            for (size_t i = 1; i < nodes.size(); ++i) {
                                addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                                    return worldToScreen(pt);
                                });
                            }
                        }
                        painter.drawPath(path);

                        drawDimBadge(worldToScreen(m_currentWorldPos),
                                     tr("Arc R: %1 mm (Click to finish)").arg(radius, 0, 'f', 1));
                    } else {
                        painter.drawLine(worldToScreen(m_arcP0), worldToScreen(m_arcP1));
                    }
                }
            } else { // CenterRadiusAngles
                if (m_arcStep == 1) {
                    const double radius = m_arcP0.distanceTo(m_currentWorldPos);
                    const QPointF center = worldToScreen(m_arcP0);
                    const double screenR = radius * m_zoomScale;
                    painter.drawEllipse(center, screenR, screenR);
                    painter.drawLine(center, worldToScreen(m_currentWorldPos));
                    drawDimBadge(worldToScreen(m_currentWorldPos),
                                 tr("Radius: %1 mm (Click Start Angle)").arg(radius, 0, 'f', 1));
                } else if (m_arcStep == 2) {
                    const double radius = m_arcP0.distanceTo(m_arcP1);
                    double a0 = std::atan2(m_arcP1.y - m_arcP0.y, m_arcP1.x - m_arcP0.x);
                    double a1 = std::atan2(m_currentWorldPos.y - m_arcP0.y, m_currentWorldPos.x - m_arcP0.x);
                    if (a1 < a0) a1 += 2.0 * std::numbers::pi;
                    const auto poly = core::Polyline::createArc(m_arcP0, radius, a0, a1);
                    QPainterPath path;
                    const auto& nodes = poly.nodes();
                    if (!nodes.empty()) {
                        path.moveTo(worldToScreen(nodes[0].point));
                        for (size_t i = 1; i < nodes.size(); ++i) {
                            addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                                return worldToScreen(pt);
                            });
                        }
                    }
                    painter.drawPath(path);
                    painter.drawLine(worldToScreen(m_arcP0), worldToScreen(m_currentWorldPos));

                    drawDimBadge(worldToScreen(m_currentWorldPos),
                                 tr("Sweep: %1° (Click to finish)")
                                     .arg((a1 - a0) * (180.0 / std::numbers::pi), 0, 'f', 1));
                }
            }
            break;
        }
        default: break;
    }
}

namespace {
void drawDashedPolylineOverlay(QPainter& painter,
                               const std::vector<core::Polyline>& polys,
                               const QColor& color,
                               double penWidth,
                               const std::function<QPointF(const core::Point2D&)>& toScreen) {
    if (polys.empty()) return;
    painter.save();
    painter.setBrush(Qt::NoBrush);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(color, penWidth, Qt::DashLine));

    for (const auto& poly : polys) {
        const auto& nodes = poly.nodes();
        if (nodes.empty()) continue;

        QPainterPath path;
        path.moveTo(toScreen(nodes[0].point));
        for (size_t i = 1; i < nodes.size(); ++i) {
            addSpanToPainterPath(path, nodes[i - 1], nodes[i], toScreen);
        }
        if (poly.isClosed() && nodes.size() >= 2) {
            addSpanToPainterPath(path, nodes.back(), nodes.front(), toScreen);
            path.closeSubpath();
        }
        painter.drawPath(path);
    }
    painter.restore();
}
} // namespace

void Viewport2D::setInteractiveVectorizePreview(const std::vector<core::Polyline>& previewPolys, bool active) {
    m_vectorizePreviewPolys = previewPolys;
    m_vectorizePreviewActive = active && !m_vectorizePreviewPolys.empty();
    update();
}

void Viewport2D::clearInteractiveVectorizePreview() {
    if (m_vectorizePreviewActive || !m_vectorizePreviewPolys.empty()) {
        m_vectorizePreviewActive = false;
        m_vectorizePreviewPolys.clear();
        update();
    }
}

void Viewport2D::setInteractiveHalftonePreview(const geometry::HalftonePreview& preview, bool active) {
    m_halftonePreview = preview;
    m_halftonePreviewActive = active && (!m_halftonePreview.dots.empty() || !m_halftonePreview.lines.empty());
    update();
}

void Viewport2D::clearInteractiveHalftonePreview() {
    if (m_halftonePreviewActive || !m_halftonePreview.dots.empty() || !m_halftonePreview.lines.empty()) {
        m_halftonePreviewActive = false;
        m_halftonePreview = geometry::HalftonePreview{};
        update();
    }
}

void Viewport2D::drawOffsetPreview(QPainter& painter) {
    if (!m_offsetPreviewActive || m_offsetPreviewPolys.empty()) return;
    drawDashedPolylineOverlay(painter, m_offsetPreviewPolys, QColor(0, 229, 255), 1.5,
                              [this](const core::Point2D& pt) { return worldToScreen(pt); });
}

void Viewport2D::drawVectorizePreview(QPainter& painter) {
    if (!m_vectorizePreviewActive || m_vectorizePreviewPolys.empty()) return;
    drawDashedPolylineOverlay(painter, m_vectorizePreviewPolys, QColor(217, 119, 36), 1.8,
                              [this](const core::Point2D& pt) { return worldToScreen(pt); });
}

void Viewport2D::drawHalftonePreview(QPainter& painter) {
    if (!m_halftonePreviewActive) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor accent(217, 119, 36);
    if (m_halftonePreview.isDotPattern) {
        QPen dotPen(accent, 1.1);
        dotPen.setCosmetic(true);
        const QColor fillCol(217, 119, 36, 48);

        QPainterPath filledCircles;
        QPainterPath ringCircles;
        std::vector<QPointF> tinyDots;
        for (const auto& d : m_halftonePreview.dots) {
            const double rPx = (d.diameter * 0.5) * m_zoomScale;
            if (rPx < 0.35) continue;
            const QPointF sc = worldToScreen(core::Point2D(d.x, d.y));
            if (rPx >= 1.6) {
                filledCircles.addEllipse(sc, rPx, rPx);
            } else if (rPx >= 1.1) {
                ringCircles.addEllipse(sc, rPx, rPx);
            } else {
                tinyDots.push_back(sc);
            }
        }
        if (!filledCircles.isEmpty()) {
            painter.setPen(dotPen);
            painter.setBrush(fillCol);
            painter.drawPath(filledCircles);
        }
        if (!ringCircles.isEmpty()) {
            painter.setPen(dotPen);
            painter.setBrush(Qt::NoBrush);
            painter.drawPath(ringCircles);
        }
        if (!tinyDots.empty()) {
            QPen tinyPen(accent, 1.8, Qt::SolidLine, Qt::RoundCap);
            tinyPen.setCosmetic(true);
            painter.setPen(tinyPen);
            painter.setBrush(Qt::NoBrush);
            painter.drawPoints(tinyDots.data(), static_cast<int>(tinyDots.size()));
        }
    } else if (!m_halftonePreview.lines.empty()) {
        QPen linePen(accent, 1.3, m_halftonePreview.lines.size() < 160 ? Qt::DashLine : Qt::SolidLine);
        linePen.setCosmetic(true);
        painter.setPen(linePen);
        painter.setBrush(Qt::NoBrush);

        QPainterPath path;
        for (const auto& sp : m_halftonePreview.lines) {
            if (sp.points.size() < 2) continue;
            path.moveTo(worldToScreen(sp.points[0]));
            for (size_t i = 1; i < sp.points.size(); ++i) {
                path.lineTo(worldToScreen(sp.points[i]));
            }
        }
        painter.drawPath(path);
    }

    painter.restore();
}

void Viewport2D::drawBooleanPreview(QPainter& painter) {
    if (!m_booleanPreviewActive || m_booleanPreviewPolys.empty()) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    // Translucent ghost fill #0096ff with alpha 60, and vibrant dashed border #00b4ff
    const QColor fillColor(0, 150, 255, 60);
    const QColor borderColor(0, 180, 255);
    QPen pen(borderColor, 1.5, Qt::DashLine);
    painter.setPen(pen);
    painter.setBrush(fillColor);

    QPainterPath totalPath;
    for (const auto& poly : m_booleanPreviewPolys) {
        const auto& nodes = poly.nodes();
        if (nodes.empty()) continue;

        QPainterPath path;
        path.moveTo(worldToScreen(nodes[0].point));
        for (size_t i = 1; i < nodes.size(); ++i) {
            addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
        }
        if (poly.isClosed() && nodes.size() >= 2) {
            addSpanToPainterPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
            path.closeSubpath();
        }
        totalPath.addPath(path);
    }
    painter.drawPath(totalPath);
    painter.restore();
}

void Viewport2D::drawJoinPreview(QPainter& painter) {
    if (!m_joinPreviewActive) return;
    const auto refs = selectedVectorRefs();
    if (refs.size() < 2 || m_layers.empty()) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QColor joinGreen(76, 175, 80); // #4caf50

    const auto& refA = refs[0];
    const auto& refB = refs[1];
    if (refA.layerIndex >= m_layers.size() || refB.layerIndex >= m_layers.size() ||
        refA.polylineIndex >= m_layers[refA.layerIndex].polylines.size() ||
        refB.polylineIndex >= m_layers[refB.layerIndex].polylines.size()) {
        painter.restore();
        return;
    }

    const auto& polyA = m_layers[refA.layerIndex].polylines[refA.polylineIndex];
    const auto& polyB = m_layers[refB.layerIndex].polylines[refB.polylineIndex];
    if (polyA.isClosed() || polyB.isClosed() || polyA.empty() || polyB.empty()) {
        painter.restore();
        return;
    }

    const auto pA_start = polyA.pointAt(0);
    const auto pA_end   = polyA.pointAt(polyA.pointCount() - 1);
    const auto pB_start = polyB.pointAt(0);
    const auto pB_end   = polyB.pointAt(polyB.pointCount() - 1);

    const double d_end_start = pA_end.distanceTo(pB_start);
    const double d_end_end   = pA_end.distanceTo(pB_end);
    const double d_start_start = pA_start.distanceTo(pB_start);
    const double d_start_end   = pA_start.distanceTo(pB_end);

    const double minDist = std::min({d_end_start, d_end_end, d_start_start, d_start_end});
    core::Point2D ptA, ptB;
    core::Point2D dirA, dirB;
    if (minDist == d_end_start) {
        ptA = pA_end;   dirA = polyA.endTangent();
        ptB = pB_start; dirB = polyB.startTangent();
    } else if (minDist == d_end_end) {
        ptA = pA_end;   dirA = polyA.endTangent();
        ptB = pB_end;   dirB = core::Point2D(-polyB.endTangent().x, -polyB.endTangent().y);
    } else if (minDist == d_start_start) {
        ptA = pA_start; dirA = core::Point2D(-polyA.startTangent().x, -polyA.startTangent().y);
        ptB = pB_start; dirB = polyB.startTangent();
    } else {
        ptA = pB_end;   dirA = polyB.endTangent();
        ptB = pA_start; dirB = polyA.startTangent();
    }

    const QPointF scA = worldToScreen(ptA);
    const QPointF scB = worldToScreen(ptB);

    // 1. Draw dashed bridge line/curve between connecting endpoints
    painter.setPen(QPen(joinGreen, 1.8, Qt::DashLine));
    painter.setBrush(Qt::NoBrush);

    if (m_joinPreviewMode == 0) { // Smooth Curve
        QPainterPath bridgePath;
        bridgePath.moveTo(scA);
        const core::Point2D cp1World(ptA.x + dirA.x * (minDist / 3.0), ptA.y + dirA.y * (minDist / 3.0));
        const core::Point2D cp2World(ptB.x - dirB.x * (minDist / 3.0), ptB.y - dirB.y * (minDist / 3.0));
        const QPointF ctrl1 = worldToScreen(cp1World);
        const QPointF ctrl2 = worldToScreen(cp2World);
        bridgePath.cubicTo(ctrl1, ctrl2, scB);
        painter.drawPath(bridgePath);
    } else {
        painter.drawLine(scA, scB);
    }

    auto drawDimBadge = [&](const QPointF& pos, const QString& text) {
        QFont font(QStringLiteral("sans-serif"), 9);
        painter.setFont(font);
        QFontMetrics fm(font);
        const int tw = fm.horizontalAdvance(text);
        const int th = fm.height();
        const QRectF badge(pos.x() + 8.0, pos.y() - th - 4.0, tw + 8.0, th + 4.0);
        painter.setPen(QPen(QColor(180, 180, 180, 200), 1.0));
        painter.setBrush(QColor(250, 250, 250, 230));
        painter.drawRoundedRect(badge, 2.0, 2.0);
        painter.setPen(QColor(40, 40, 40));
        painter.drawText(badge, Qt::AlignCenter, text);
    };

    // 2. Draw circular endpoint badges
    painter.setPen(QPen(Qt::white, 1.5));
    painter.setBrush(joinGreen);
    painter.drawEllipse(scA, 5.0, 5.0);
    painter.drawEllipse(scB, 5.0, 5.0);

    // 3. Draw distance badge at midpoint
    const QPointF midPt = (scA + scB) * 0.5;
    drawDimBadge(midPt, tr("Join Gap: %1 mm").arg(minDist, 0, 'f', 2));

    painter.restore();
}

void Viewport2D::drawClosePreview(QPainter& painter) {
    if (!m_closePreviewActive) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QColor closeOrange(255, 152, 0); // Amber #ff9800

    auto drawDimBadge = [&](const QPointF& pos, const QString& text) {
        QFont font(QStringLiteral("sans-serif"), 9);
        painter.setFont(font);
        QFontMetrics fm(font);
        const int tw = fm.horizontalAdvance(text);
        const int th = fm.height();
        const QRectF badge(pos.x() + 8.0, pos.y() - th - 4.0, tw + 8.0, th + 4.0);
        painter.setPen(QPen(QColor(180, 180, 180, 200), 1.0));
        painter.setBrush(QColor(250, 250, 250, 230));
        painter.drawRoundedRect(badge, 2.0, 2.0);
        painter.setPen(QColor(40, 40, 40));
        painter.drawText(badge, Qt::AlignCenter, text);
    };

    for (const auto& ref : refs) {
        if (ref.layerIndex >= m_layers.size() || ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) continue;
        const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
        if (poly.isClosed() || poly.pointCount() < 2) continue;

        const auto p0 = poly.pointAt(0);
        const auto p1 = poly.pointAt(poly.pointCount() - 1);
        const double gap = p0.distanceTo(p1);

        const QPointF sc0 = worldToScreen(p0);
        const QPointF sc1 = worldToScreen(p1);

        painter.setPen(QPen(closeOrange, 1.8, Qt::DashLine));
        painter.setBrush(Qt::NoBrush);

        if (m_closePreviewMode == 0) { // Smooth Curve
            const core::Point2D dirLast = poly.endTangent();
            const core::Point2D dirFirst = poly.startTangent();
            const core::Point2D cp1World(p1.x + dirLast.x * (gap / 3.0), p1.y + dirLast.y * (gap / 3.0));
            const core::Point2D cp2World(p0.x - dirFirst.x * (gap / 3.0), p0.y - dirFirst.y * (gap / 3.0));
            QPainterPath path;
            path.moveTo(sc1);
            path.cubicTo(worldToScreen(cp1World), worldToScreen(cp2World), sc0);
            painter.drawPath(path);
        } else { // Line or Move End Point
            painter.drawLine(sc1, sc0);
        }

        // Endpoint markers
        painter.setPen(QPen(Qt::white, 1.5));
        painter.setBrush(closeOrange);
        painter.drawEllipse(sc0, 4.5, 4.5);
        painter.drawEllipse(sc1, 4.5, 4.5);

        const QPointF midPt = (sc0 + sc1) * 0.5;
        drawDimBadge(midPt, tr("Close Gap: %1 mm").arg(gap, 0, 'f', 2));
    }

    painter.restore();
}

void Viewport2D::setInteractiveTransformPreview(bool active, int anchorIdx, double posX, double posY, double w, double h, double angleDeg) {
    m_transformPreviewActive = active;
    m_transformPreviewAnchorIdx = anchorIdx;
    m_transformPreviewPosX = posX;
    m_transformPreviewPosY = posY;
    m_transformPreviewW = w;
    m_transformPreviewH = h;
    m_transformPreviewAngle = angleDeg;
    m_transformPreviewPolys.clear();
    m_transformPreviewBbox = core::BoundingBox2D{};

    if (!active) {
        update();
        return;
    }

    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) {
        update();
        return;
    }

    core::BoundingBox2D origBbox;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            origBbox.expandToInclude(m_layers[ref.layerIndex].polylines[ref.polylineIndex].boundingBox());
        }
    }
    if (!origBbox.isValid) {
        update();
        return;
    }

    const double minX = origBbox.minPoint.x;
    const double maxX = origBbox.maxPoint.x;
    const double minY = origBbox.minPoint.y;
    const double maxY = origBbox.maxPoint.y;
    double ax = (minX + maxX) * 0.5, ay = (minY + maxY) * 0.5;
    switch (anchorIdx) {
        case 0: ax = minX; ay = maxY; break;
        case 1: ax = (minX + maxX) * 0.5; ay = maxY; break;
        case 2: ax = maxX; ay = maxY; break;
        case 3: ax = minX; ay = (minY + maxY) * 0.5; break;
        case 4: ax = (minX + maxX) * 0.5; ay = (minY + maxY) * 0.5; break;
        case 5: ax = maxX; ay = (minY + maxY) * 0.5; break;
        case 6: ax = minX; ay = minY; break;
        case 7: ax = (minX + maxX) * 0.5; ay = minY; break;
        case 8: ax = maxX; ay = minY; break;
        default: ax = (minX + maxX) * 0.5; ay = (minY + maxY) * 0.5; break;
    }

    const double baseW = origBbox.width();
    const double baseH = origBbox.height();
    const double sx = (baseW > 1e-4) ? (w / baseW) : 1.0;
    const double sy = (baseH > 1e-4) ? (h / baseH) : 1.0;
    const double rad = angleDeg * (std::numbers::pi / 180.0);
    const double cosA = std::cos(rad);
    const double sinA = std::sin(rad);
    const double dx = posX - ax;
    const double dy = posY - ay;

    for (const auto& ref : refs) {
        if (ref.layerIndex >= m_layers.size() || ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) continue;
        auto poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];

        auto transformPoint = [&](const core::Point2D& pt) -> core::Point2D {
            // 1. Scale around original anchor
            double px = ax + (pt.x - ax) * sx;
            double py = ay + (pt.y - ay) * sy;
            // 2. Translate by position offset
            px += dx;
            py += dy;
            // 3. Rotate around target anchor (posX, posY)
            if (std::abs(angleDeg) > 1e-4) {
                const double rx = px - posX;
                const double ry = py - posY;
                px = posX + rx * cosA - ry * sinA;
                py = posY + rx * sinA + ry * cosA;
            }
            return core::Point2D(px, py);
        };

        for (auto& node : poly.nodes()) {
            node.point = transformPoint(node.point);
            if (node.hasHandleIn) node.handleIn = transformPoint(node.handleIn);
            if (node.hasHandleOut) node.handleOut = transformPoint(node.handleOut);
        }
        for (auto& bridge : poly.bridges()) {
            bridge.position = transformPoint(bridge.position);
        }
        m_transformPreviewBbox.expandToInclude(poly.boundingBox());
        m_transformPreviewPolys.push_back(std::move(poly));
    }

    update();
}

void Viewport2D::clearInteractiveTransformPreview() {
    if (m_transformPreviewActive) {
        m_transformPreviewActive = false;
        m_transformPreviewPolys.clear();
        m_transformPreviewBbox = core::BoundingBox2D{};
        update();
    }
}

void Viewport2D::drawTransformPreview(QPainter& painter) {
    if (!m_transformPreviewActive || m_transformPreviewPolys.empty()) return;

    painter.save();
    painter.setBrush(Qt::NoBrush);
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (m_transformPreviewBbox.isValid) {
        const QPointF bMin = worldToScreen(m_transformPreviewBbox.minPoint);
        const QPointF bMax = worldToScreen(m_transformPreviewBbox.maxPoint);
        const QRectF bboxRect(std::min(bMin.x(), bMax.x()), std::min(bMin.y(), bMax.y()),
                              std::abs(bMax.x() - bMin.x()), std::abs(bMax.y() - bMin.y()));
        painter.setPen(QPen(QColor(230, 0, 230, 180), 1.0, Qt::DashLine));
        painter.drawRect(bboxRect);
    }

    const QColor previewColor(0, 229, 255); // #00e5ff
    QPen pen(previewColor, 1.5, Qt::DashLine);
    painter.setPen(pen);

    for (const auto& poly : m_transformPreviewPolys) {
        const auto& nodes = poly.nodes();
        if (nodes.empty()) continue;

        QPainterPath path;
        path.moveTo(worldToScreen(nodes[0].point));
        for (size_t i = 1; i < nodes.size(); ++i) {
            addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
        }
        if (poly.isClosed() && nodes.size() >= 2) {
            addSpanToPainterPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
            path.closeSubpath();
        }
        painter.drawPath(path);
    }
    painter.restore();
}

std::vector<core::Polyline> Viewport2D::calculateMirrorPolylines(MirrorMode mode, double& outAxisPos, bool& outIsAxisVertical) const {
    std::vector<core::Polyline> result;
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return result;

    core::BoundingBox2D totalBbox;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            totalBbox.expandToInclude(m_layers[ref.layerIndex].polylines[ref.polylineIndex].boundingBox());
        }
    }
    if (!totalBbox.isValid) return result;

    outIsAxisVertical = (mode == MirrorMode::Left || mode == MirrorMode::CenterH ||
                         mode == MirrorMode::Right || mode == MirrorMode::ModelCenterV);

    outAxisPos = 0.0;
    switch (mode) {
        case MirrorMode::Left:        outAxisPos = totalBbox.minPoint.x; break;
        case MirrorMode::CenterH:     outAxisPos = totalBbox.center().x; break;
        case MirrorMode::Right:       outAxisPos = totalBbox.maxPoint.x; break;
        case MirrorMode::Top:         outAxisPos = totalBbox.maxPoint.y; break;
        case MirrorMode::CenterV:     outAxisPos = totalBbox.center().y; break;
        case MirrorMode::Bottom:      outAxisPos = totalBbox.minPoint.y; break;
        case MirrorMode::ModelCenterH: {
            double modelCenterY = 0.0;
            if (m_stock.origin == core::OriginPosition::BottomLeft || m_stock.origin == core::OriginPosition::BottomRight) {
                modelCenterY = m_stock.height * 0.5;
            } else if (m_stock.origin == core::OriginPosition::TopLeft || m_stock.origin == core::OriginPosition::TopRight) {
                modelCenterY = -m_stock.height * 0.5;
            }
            outAxisPos = modelCenterY;
            break;
        }
        case MirrorMode::ModelCenterV: {
            double modelCenterX = 0.0;
            if (m_stock.origin == core::OriginPosition::BottomLeft || m_stock.origin == core::OriginPosition::TopLeft) {
                modelCenterX = m_stock.width * 0.5;
            } else if (m_stock.origin == core::OriginPosition::BottomRight || m_stock.origin == core::OriginPosition::TopRight) {
                modelCenterX = -m_stock.width * 0.5;
            }
            outAxisPos = modelCenterX;
            break;
        }
    }

    for (const auto& ref : refs) {
        if (ref.layerIndex >= m_layers.size() || ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) continue;
        auto poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
        for (auto& node : poly.nodes()) {
            if (outIsAxisVertical) {
                node.point.x = 2.0 * outAxisPos - node.point.x;
                if (node.hasHandleIn)  node.handleIn.x  = 2.0 * outAxisPos - node.handleIn.x;
                if (node.hasHandleOut) node.handleOut.x = 2.0 * outAxisPos - node.handleOut.x;
            } else {
                node.point.y = 2.0 * outAxisPos - node.point.y;
                if (node.hasHandleIn)  node.handleIn.y  = 2.0 * outAxisPos - node.handleIn.y;
                if (node.hasHandleOut) node.handleOut.y = 2.0 * outAxisPos - node.handleOut.y;
            }
            if (node.outgoingSpan == core::SegmentType::Arc) {
                node.bulge = -node.bulge;
            }
        }
        result.push_back(std::move(poly));
    }
    return result;
}

void Viewport2D::setInteractiveMirrorPreview(bool active, MirrorMode mode, bool copyOriginal) {
    m_mirrorPreviewActive = active;
    m_mirrorPreviewMode = mode;
    m_mirrorPreviewCopyOriginal = copyOriginal;
    m_mirrorPreviewPolys.clear();

    if (active) {
        m_mirrorPreviewPolys = calculateMirrorPolylines(mode, m_mirrorPreviewAxisPos, m_mirrorPreviewIsAxisVertical);
    }
    update();
}

void Viewport2D::clearInteractiveMirrorPreview() {
    if (m_mirrorPreviewActive) {
        m_mirrorPreviewActive = false;
        m_mirrorPreviewPolys.clear();
        update();
    }
}

void Viewport2D::drawMirrorPreview(QPainter& painter) {
    if (!m_mirrorPreviewActive || m_mirrorPreviewPolys.empty()) return;

    painter.save();
    painter.setBrush(Qt::NoBrush);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // 1. Draw Mirror Reflection Axis Line
    painter.setPen(QPen(QColor(255, 170, 0, 220), 1.5, Qt::DashDotLine)); // Amber #ffaa00
    if (m_mirrorPreviewIsAxisVertical) {
        const double screenX = worldToScreen(core::Point2D(m_mirrorPreviewAxisPos, 0.0)).x();
        painter.drawLine(QPointF(screenX, 0.0), QPointF(screenX, static_cast<double>(height())));
    } else {
        const double screenY = worldToScreen(core::Point2D(0.0, m_mirrorPreviewAxisPos)).y();
        painter.drawLine(QPointF(0.0, screenY), QPointF(static_cast<double>(width()), screenY));
    }

    // 2. Draw Mirrored Contours in Dashed Cyan
    const QColor previewColor(0, 229, 255); // #00e5ff
    painter.setPen(QPen(previewColor, 1.5, Qt::DashLine));

    for (const auto& poly : m_mirrorPreviewPolys) {
        const auto& nodes = poly.nodes();
        if (nodes.empty()) continue;

        QPainterPath path;
        path.moveTo(worldToScreen(nodes[0].point));
        for (size_t i = 1; i < nodes.size(); ++i) {
            addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
        }
        if (poly.isClosed() && nodes.size() >= 2) {
            addSpanToPainterPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
            path.closeSubpath();
        }
        painter.drawPath(path);
    }

    painter.restore();
}

void Viewport2D::drawSelection(QPainter& painter) {
    if (m_isBoxSelecting) {
        const QPointF p0 = worldToScreen(m_boxSelectStart);
        const QPointF p1 = worldToScreen(m_currentWorldPos);
        const QRectF r(std::min(p0.x(), p1.x()), std::min(p0.y(), p1.y()),
                       std::abs(p1.x() - p0.x()), std::abs(p1.y() - p0.y()));

        const bool isWindowSelection = (m_currentWorldPos.x >= m_boxSelectStart.x);
        if (isWindowSelection) {
            // Left to Right: Window Selection (Blue translucent with solid border)
            painter.setPen(QPen(QColor(0, 120, 215, 220), 1.5, Qt::SolidLine));
            painter.setBrush(QColor(0, 120, 215, 35));
        } else {
            // Right to Left: Crossing Selection (Green translucent with dashed border)
            painter.setPen(QPen(QColor(0, 200, 80, 220), 1.5, Qt::DashLine));
            painter.setBrush(QColor(0, 200, 80, 35));
        }
        painter.drawRect(r);
        return;
    }

    const auto selRefs = selectedVectorRefs();
    const bool hasSelection = !selRefs.empty() &&
                              (m_currentTool == CanvasTool::Select || m_currentTool == CanvasTool::Transform) &&
                              !m_layers.empty();
    if (hasSelection) {
        core::BoundingBox2D totalBbox;
        bool hasGroup = false;
        for (const auto& ref : selRefs) {
            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                totalBbox.expandToInclude(poly.boundingBox());
                if (poly.groupId() > 0) hasGroup = true;
            }
        }
        if (!totalBbox.isValid) return;

        if (!m_hasCustomPivot) {
            m_pivotPoint = totalBbox.center();
        }

        const QPointF pMin = worldToScreen(totalBbox.minPoint);
        const QPointF pMax = worldToScreen(totalBbox.maxPoint);
        const QRectF boxRect(pMin.x(), pMax.y(), pMax.x() - pMin.x(), pMin.y() - pMax.y());

        const QColor selColor = hasGroup ? QColor(0, 0, 255) : QColor(255, 0, 255);

        // Draw bounding box dashed border
        painter.setPen(QPen(QColor(selColor.red(), selColor.green(), selColor.blue(), 140), 1.0, Qt::DashLine));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(boxRect);

        // Draw center anchor in Select mode (DegMill style)
        if (m_currentTool == CanvasTool::Select) {
            const core::Point2D centerWorld = m_hasCustomPivot ? m_pivotPoint : totalBbox.center();
            const QPointF pCenter = worldToScreen(centerWorld);
            painter.setPen(QPen(QColor(selColor.red(), selColor.green(), selColor.blue(), 200), 1.2, Qt::SolidLine));
            painter.drawLine(QPointF(pCenter.x() - 6.0, pCenter.y()), QPointF(pCenter.x() + 6.0, pCenter.y()));
            painter.drawLine(QPointF(pCenter.x(), pCenter.y() - 6.0), QPointF(pCenter.x(), pCenter.y() + 6.0));
            painter.setBrush(QColor(selColor.red(), selColor.green(), selColor.blue(), 180));
            painter.drawEllipse(pCenter, 2.0, 2.0);
        }

        // ONLY draw transform handles and pivot when explicitly in Transform (T) mode!
        if (m_currentTool == CanvasTool::Transform) {
            auto drawHandle = [&](const QPointF& pt) {
                painter.setPen(QPen(Qt::black, 1.0));
                painter.setBrush(Qt::white);
                painter.drawRect(QRectF(pt.x() - 3.5, pt.y() - 3.5, 7.0, 7.0));
            };

            drawHandle(boxRect.topLeft());
            drawHandle(boxRect.topRight());
            drawHandle(boxRect.bottomLeft());
            drawHandle(boxRect.bottomRight());
            drawHandle(QPointF(boxRect.center().x(), boxRect.top()));
            drawHandle(QPointF(boxRect.center().x(), boxRect.bottom()));
            drawHandle(QPointF(boxRect.left(), boxRect.center().y()));
            drawHandle(QPointF(boxRect.right(), boxRect.center().y()));

            // Draw Pivot Point (Crosshair with center circle)
            const QPointF pPivot = worldToScreen(m_pivotPoint);
            painter.setPen(QPen(QColor(0, 229, 255, 220), 1.2, Qt::SolidLine));
            painter.drawLine(QPointF(pPivot.x() - 8.0, pPivot.y()), QPointF(pPivot.x() + 8.0, pPivot.y()));
            painter.drawLine(QPointF(pPivot.x(), pPivot.y() - 8.0), QPointF(pPivot.x(), pPivot.y() + 8.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(pPivot, 5.0, 5.0);
            painter.setBrush(QColor(0, 229, 255));
            painter.drawEllipse(pPivot, 2.0, 2.0);
        }
    }
}

TransformHandle Viewport2D::getTransformHandleAt(const QPointF& screenPos) const {
    if (m_currentTool != CanvasTool::Transform) return TransformHandle::None;
    const auto refs = selectedVectorRefs();
    if (refs.empty() || m_layers.empty()) return TransformHandle::None;

    core::BoundingBox2D totalBbox;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            totalBbox.expandToInclude(m_layers[ref.layerIndex].polylines[ref.polylineIndex].boundingBox());
        }
    }
    if (!totalBbox.isValid) return TransformHandle::None;

    // 1. Pivot Point
    const QPointF pPivot = worldToScreen(m_pivotPoint);
    if (std::hypot(screenPos.x() - pPivot.x(), screenPos.y() - pPivot.y()) <= 8.0) {
        return TransformHandle::Pivot;
    }

    const QPointF pMin = worldToScreen(totalBbox.minPoint);
    const QPointF pMax = worldToScreen(totalBbox.maxPoint);
    const QRectF boxRect(pMin.x(), pMax.y(), pMax.x() - pMin.x(), pMin.y() - pMax.y());

    const QPointF tl = boxRect.topLeft();
    const QPointF tr = boxRect.topRight();
    const QPointF bl = boxRect.bottomLeft();
    const QPointF br = boxRect.bottomRight();
    const QPointF t  = QPointF(boxRect.center().x(), boxRect.top());
    const QPointF b  = QPointF(boxRect.center().x(), boxRect.bottom());
    const QPointF l  = QPointF(boxRect.left(), boxRect.center().y());
    const QPointF r  = QPointF(boxRect.right(), boxRect.center().y());

    auto dist = [](const QPointF& p1, const QPointF& p2) {
        return std::hypot(p1.x() - p2.x(), p1.y() - p2.y());
    };

    // 2. Corner and Edge handles (within 6px)
    if (dist(screenPos, tl) <= 6.0) return TransformHandle::TopLeft;
    if (dist(screenPos, tr) <= 6.0) return TransformHandle::TopRight;
    if (dist(screenPos, bl) <= 6.0) return TransformHandle::BottomLeft;
    if (dist(screenPos, br) <= 6.0) return TransformHandle::BottomRight;
    if (dist(screenPos, t)  <= 6.0) return TransformHandle::Top;
    if (dist(screenPos, b)  <= 6.0) return TransformHandle::Bottom;
    if (dist(screenPos, l)  <= 6.0) return TransformHandle::Left;
    if (dist(screenPos, r)  <= 6.0) return TransformHandle::Right;

    // 3. Exterior Corner Rotation Zones (outside boxRect, between 7px and 22px from any corner)
    if (!boxRect.contains(screenPos) &&
        ((dist(screenPos, tl) > 6.0 && dist(screenPos, tl) <= 22.0) ||
         (dist(screenPos, tr) > 6.0 && dist(screenPos, tr) <= 22.0) ||
         (dist(screenPos, bl) > 6.0 && dist(screenPos, bl) <= 22.0) ||
         (dist(screenPos, br) > 6.0 && dist(screenPos, br) <= 22.0))) {
        return TransformHandle::Rotate;
    }

    // 4. Body / Movement: exclusively when hitting a line/node of a selected vector
    const core::Point2D worldPos = screenToWorld(screenPos);
    int hitLayer = -1;
    const int hitPoly = findPolylineNear(worldPos, 10.0, &hitLayer);
    if (hitPoly >= 0 && hitLayer >= 0 &&
        isVectorSelected(static_cast<size_t>(hitLayer), static_cast<size_t>(hitPoly))) {
        return TransformHandle::Body;
    }

    return TransformHandle::None;
}

// ---------------------------------------------------------------------------
// Interactive Node Editing Overlay (CAD 'N' Mode)
// ---------------------------------------------------------------------------
void Viewport2D::drawVectorDirectionOverlay(QPainter& painter) {
    if (m_layers.empty()) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    auto drawPolyDirection = [&](const core::Polyline& poly, bool drawStartDot) {
        const auto& nodes = poly.nodes();
        if (nodes.size() < 2) return;

        QPainterPath path;
        path.moveTo(worldToScreen(nodes[0].point));
        for (size_t i = 1; i < nodes.size(); ++i) {
            addSpanToPainterPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
        }
        if (poly.isClosed()) {
            addSpanToPainterPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                return worldToScreen(pt);
            });
            path.closeSubpath();
        }

        const double totalPx = path.length();
        if (totalPx >= 12.0) {
            const int arrowCount = (totalPx < 95.0)
                ? 1
                : std::min(24, std::max(1, static_cast<int>(std::floor(totalPx / 90.0))));
            const double step = totalPx / static_cast<double>(arrowCount);

            constexpr double kArrowLen = 8.0;
            constexpr double kArrowHalfW = 3.8;
            painter.setPen(QPen(QColor(24, 24, 27), 1.0));
            painter.setBrush(QColor(217, 119, 36)); // Signature DegMill amber #D97724

            for (int k = 0; k < arrowCount; ++k) {
                const double dist = (static_cast<double>(k) + 0.5) * step;
                const double t = std::clamp(path.percentAtLength(dist), 0.0, 1.0);
                const QPointF mid = path.pointAtPercent(t);
                const QPointF pBack = path.pointAtPercent(std::max(0.0, t - 0.004));
                const QPointF pFwd = path.pointAtPercent(std::min(1.0, t + 0.004));
                const double dx = pFwd.x() - pBack.x();
                const double dy = pFwd.y() - pBack.y();
                const double len = std::hypot(dx, dy);
                if (len < 1e-4) continue;

                const double ux = dx / len;
                const double uy = dy / len;
                const double nx = -uy;
                const double ny = ux;
                const QPointF tip = mid + QPointF(ux * (kArrowLen * 0.5), uy * (kArrowLen * 0.5));
                const QPointF base = tip - QPointF(ux * kArrowLen, uy * kArrowLen);

                QPolygonF tri;
                tri << tip
                    << (base + QPointF(nx * kArrowHalfW, ny * kArrowHalfW))
                    << (base - QPointF(nx * kArrowHalfW, ny * kArrowHalfW));
                painter.drawPolygon(tri);
            }
        }

        if (drawStartDot && totalPx >= 4.0) {
            const QPointF startPt = worldToScreen(nodes[0].point);
            painter.setPen(QPen(QColor(24, 24, 27), 1.0));
            painter.setBrush(QColor(0, 230, 118)); // Green start node #00E676
            painter.drawEllipse(startPt, 3.8, 3.8);
        }
    };

    if (m_showVectorDirection) {
        for (size_t l = 0; l < m_layers.size(); ++l) {
            const auto& layer = m_layers[l];
            if (!layer.visible) continue;
            for (size_t p = 0; p < layer.polylines.size(); ++p) {
                const bool nodeEditHandlesStart =
                    (m_currentTool == CanvasTool::NodeEdit && isVectorSelected(l, p));
                drawPolyDirection(layer.polylines[p], !nodeEditHandlesStart);
            }
        }
    } else {
        const auto refs = selectedVectorRefs();
        const bool drawStartDot = (m_currentTool != CanvasTool::NodeEdit);
        for (const auto& ref : refs) {
            if (ref.layerIndex >= m_layers.size() || !m_layers[ref.layerIndex].visible) continue;
            const auto& polys = m_layers[ref.layerIndex].polylines;
            if (ref.polylineIndex >= polys.size()) continue;
            drawPolyDirection(polys[ref.polylineIndex], drawStartDot);
        }
    }

    painter.restore();
}

void Viewport2D::drawNodeEditing(QPainter& painter) {
    if (m_layers.empty()) return;
    auto refs = selectedVectorRefs();
    if (refs.empty()) {
        if (const auto* polyPtr = activeSelectedPolyline()) {
            const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                                   ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;
            if (m_selectedPolylineIndex >= 0) {
                refs.push_back({activeL, static_cast<size_t>(m_selectedPolylineIndex)});
            } else {
                Q_UNUSED(polyPtr);
            }
        }
    }
    if (refs.empty()) return;

    const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                           ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;

    for (const auto& ref : refs) {
        if (ref.layerIndex >= m_layers.size() || ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) {
            continue;
        }
        const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
        const auto& nodes = poly.nodes();
        const bool isActivePoly = (ref.layerIndex == activeL && static_cast<int>(ref.polylineIndex) == m_selectedPolylineIndex);

        for (size_t i = 0; i < nodes.size(); ++i) {
            const auto& node = nodes[i];
            const QPointF screenPt = worldToScreen(node.point);
            const bool isSelected = isNodeRefSelected(ref.layerIndex, ref.polylineIndex, static_cast<int>(i));

            // 1. Draw Bézier tangent handles if smooth
            if (node.hasHandleIn) {
                const QPointF hIn = worldToScreen(node.handleIn);
                painter.setPen(QPen(QColor(64, 64, 64), 1.0, Qt::DashLine));
                painter.drawLine(screenPt, hIn);
                painter.setPen(QPen(Qt::black, 1.0));
                const bool isDraggingIn = (isActivePoly && static_cast<int>(i) == m_selectedNodeIndex && m_nodeDragTarget == NodeDragTarget::HandleIn);
                painter.setBrush(isDraggingIn ? QColor(230, 81, 0) : QColor(64, 64, 64));
                painter.drawEllipse(hIn, 4.5, 4.5);
            }

            if (node.hasHandleOut) {
                const QPointF hOut = worldToScreen(node.handleOut);
                painter.setPen(QPen(QColor(64, 64, 64), 1.0, Qt::DashLine));
                painter.drawLine(screenPt, hOut);
                painter.setPen(QPen(Qt::black, 1.0));
                const bool isDraggingOut = (isActivePoly && static_cast<int>(i) == m_selectedNodeIndex && m_nodeDragTarget == NodeDragTarget::HandleOut);
                painter.setBrush(isDraggingOut ? QColor(230, 81, 0) : QColor(64, 64, 64));
                painter.drawEllipse(hOut, 4.5, 4.5);
            }

            // 2. Draw Node Square Box
            if (isSelected) {
                painter.setPen(QPen(Qt::black, 1.5));
                painter.setBrush(QColor(255, 235, 59)); // Yellow for selected nodes
                painter.drawRect(QRectF(screenPt.x() - 4.0, screenPt.y() - 4.0, 8.0, 8.0));
            } else if (i == 0) {
                painter.setPen(QPen(Qt::black, 1.0));
                painter.setBrush(QColor(0, 230, 118)); // Green for start node
                painter.drawRect(QRectF(screenPt.x() - 3.5, screenPt.y() - 3.5, 7.0, 7.0));
            } else {
                painter.setPen(QPen(Qt::black, 1.0));
                painter.setBrush(QColor(0, 68, 204)); // Deep cobalt blue #0044cc for regular nodes
                painter.drawRect(QRectF(screenPt.x() - 3.0, screenPt.y() - 3.0, 6.0, 6.0));
            }
        }

        // 3. Draw Arc midpoint handles
        const size_t segCount = poly.isClosed() ? nodes.size() : (nodes.size() > 1 ? nodes.size() - 1 : 0);
        for (size_t i = 0; i < segCount; ++i) {
            const auto& nA = nodes[i];
            const auto& nB = nodes[(i + 1) % nodes.size()];
            if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-9) {
                const auto midWorld = core::Polyline::pointOnArcAt(nA.point, nB.point, nA.bulge, 0.5);
                const QPointF screenMid = worldToScreen(midWorld);
                const bool isDraggingThisMid = (isActivePoly && m_nodeDragTarget == NodeDragTarget::ArcMidpoint && m_selectedNodeIndex == static_cast<int>(i));

                painter.setPen(QPen(Qt::black, 1.2));
                painter.setBrush(isDraggingThisMid ? QColor(255, 255, 0) : QColor(0, 230, 230));
                painter.drawEllipse(screenMid, 4.0, 4.0);
            }
        }
    }
}

int Viewport2D::findPolylineNear(const core::Point2D& pt, double tolerancePixels, int* outLayerIdx) const {
    if (m_layers.empty()) {
        if (outLayerIdx) *outLayerIdx = -1;
        return -1;
    }
    const double tolPx = (tolerancePixels > 0.0) ? tolerancePixels : static_cast<double>(m_snapTolerancePx);
    const double tolWorld = tolPx / m_zoomScale;

    int bestIdx = -1;
    int bestLayer = -1;
    double bestDist = tolWorld;

    if (m_multiLayerSelectionEnabled) {
        // Uniform scan across all visible and unlocked layers to pick closest vector
        for (size_t l = 0; l < m_layers.size(); ++l) {
            if (!m_layers[l].visible || m_layers[l].locked) continue;
            const auto& polys = m_layers[l].polylines;
            for (size_t i = 0; i < polys.size(); ++i) {
                const double d = polys[i].distanceToPoint(pt);
                if (d < bestDist) {
                    bestDist = d;
                    bestIdx = static_cast<int>(i);
                    bestLayer = static_cast<int>(l);
                }
            }
        }
    } else {
        // 1. First check the active layer (if visible and not locked)
        const size_t actIdx = (m_activeLayerIndex < m_layers.size()) ? m_activeLayerIndex : 0;
        if (m_layers[actIdx].visible && !m_layers[actIdx].locked) {
            const auto& polys = m_layers[actIdx].polylines;
            for (size_t i = 0; i < polys.size(); ++i) {
                const double d = polys[i].distanceToPoint(pt);
                if (d <= bestDist) {
                    bestDist = d;
                    bestIdx = static_cast<int>(i);
                    bestLayer = static_cast<int>(actIdx);
                }
            }
        }

        // 2. If no hit on active layer, check other visible and unlocked layers
        if (bestIdx == -1) {
            for (size_t l = 0; l < m_layers.size(); ++l) {
                if (l == actIdx || !m_layers[l].visible || m_layers[l].locked) continue;
                const auto& polys = m_layers[l].polylines;
                for (size_t i = 0; i < polys.size(); ++i) {
                    const double d = polys[i].distanceToPoint(pt);
                    if (d <= bestDist) {
                        bestDist = d;
                        bestIdx = static_cast<int>(i);
                        bestLayer = static_cast<int>(l);
                    }
                }
            }
        }
    }

    if (outLayerIdx) {
        *outLayerIdx = bestLayer;
    }
    return bestIdx;
}

int Viewport2D::findNodeNear(const core::Polyline& poly, const core::Point2D& pt, double tolerancePixels) const {
    const double tolPx = (tolerancePixels > 0.0) ? tolerancePixels : static_cast<double>(m_snapTolerancePx);
    const double tolWorld = tolPx / m_zoomScale;
    for (size_t i = 0; i < poly.pointCount(); ++i) {
        if (poly.pointAt(i).distanceTo(pt) <= tolWorld) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int Viewport2D::findSpanNear(const core::Polyline& poly, const core::Point2D& pt, double tolerancePixels) const {
    const size_t n = poly.pointCount();
    if (n < 2) return -1;
    const size_t segCount = poly.isClosed() ? n : (n - 1);
    const double tolPx = (tolerancePixels > 0.0) ? tolerancePixels : static_cast<double>(m_snapTolerancePx);
    const double tolWorld = tolPx / m_zoomScale;

    int bestIdx = -1;
    double bestDist = tolWorld;

    for (size_t i = 0; i < segCount; ++i) {
        const auto& nA = poly.nodeAt(i);
        const auto& nB = poly.nodeAt((i + 1) % n);
        double dist = 1e9;

        if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-9) {
            core::Point2D center;
            double radius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (core::Polyline::arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
                const double dToCenter = pt.distanceTo(center);
                const double angle = std::atan2(pt.y - center.y, pt.x - center.x);
                if (core::Polyline::isAngleInSweep(angle, startAngle, sweep)) {
                    dist = std::abs(dToCenter - radius);
                } else {
                    dist = std::min(pt.distanceTo(nA.point), pt.distanceTo(nB.point));
                }
            }
        } else {
            const auto& p1 = nA.point;
            const auto& p2 = nB.point;
            const double l2 = (p2.x - p1.x) * (p2.x - p1.x) + (p2.y - p1.y) * (p2.y - p1.y);
            if (l2 < 1e-12) {
                dist = pt.distanceTo(p1);
            } else {
                const double t = std::clamp(((pt.x - p1.x) * (p2.x - p1.x) + (pt.y - p1.y) * (p2.y - p1.y)) / l2, 0.0, 1.0);
                const core::Point2D proj(p1.x + t * (p2.x - p1.x), p1.y + t * (p2.y - p1.y));
                dist = pt.distanceTo(proj);
            }
        }

        if (dist <= bestDist) {
            bestDist = dist;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

void Viewport2D::mousePressEvent(QMouseEvent* event) {
    setFocus();
    m_lastMousePos = event->pos();
    const core::Point2D rawWorldPos = screenToWorld(event->position());
    const auto snap = m_snapEnabled ? findSnapPoint(rawWorldPos) : SnapResult{};
    core::Point2D worldPos = snap.snapped ? snap.point : rawWorldPos;

    if (event->button() == Qt::MiddleButton || (event->modifiers() & Qt::AltModifier && event->button() == Qt::LeftButton)) {
        m_isPanning = true;
        setCursor(Qt::ClosedHandCursor);
        return;
    }

    if (event->button() == Qt::LeftButton && !(event->modifiers() & Qt::AltModifier)) {
        const int hIdx = hitHGuideline(event->position());
        if (hIdx >= 0 && static_cast<size_t>(hIdx) < m_hGuidelines.size()) {
            m_selectedGuidelineType = SelectedGuidelineType::Horizontal;
            m_selectedGuidelineIdx = static_cast<size_t>(hIdx);
            m_selectedPolylineIndices.clear();
            m_selectedPolylineIndex = -1;
            m_multiSelectedPolys.clear();

            const bool isLocked = (m_selectedGuidelineIdx < m_hGuidelinesLocked.size()) && m_hGuidelinesLocked[m_selectedGuidelineIdx];
            if (!isLocked) {
                m_guidelineDragState = GuidelineDragState::DraggingH;
                m_activeGuidelineIdx = static_cast<size_t>(hIdx);
                m_dragUndoPushed = false;
                setCursor(Qt::SplitVCursor);
            }
            update();
            return;
        }
        const int vIdx = hitVGuideline(event->position());
        if (vIdx >= 0 && static_cast<size_t>(vIdx) < m_vGuidelines.size()) {
            m_selectedGuidelineType = SelectedGuidelineType::Vertical;
            m_selectedGuidelineIdx = static_cast<size_t>(vIdx);
            m_selectedPolylineIndices.clear();
            m_selectedPolylineIndex = -1;
            m_multiSelectedPolys.clear();

            const bool isLocked = (m_selectedGuidelineIdx < m_vGuidelinesLocked.size()) && m_vGuidelinesLocked[m_selectedGuidelineIdx];
            if (!isLocked) {
                m_guidelineDragState = GuidelineDragState::DraggingV;
                m_activeGuidelineIdx = static_cast<size_t>(vIdx);
                m_dragUndoPushed = false;
                setCursor(Qt::SplitHCursor);
            }
            update();
            return;
        }
        m_selectedGuidelineType = SelectedGuidelineType::None;
    }

    if (event->button() == Qt::LeftButton) {
        if (m_showTextPreview) {
            emit textOriginPicked(rawWorldPos.x, rawWorldPos.y);
        }

        if (m_isPickingSequenceGuide) {
            int hitLayer = -1;
            const int hitIdx = findPolylineNear(rawWorldPos, -1.0, &hitLayer);
            if (hitIdx >= 0 && hitLayer >= 0 && static_cast<size_t>(hitLayer) < m_layers.size()) {
                const auto& poly = m_layers[hitLayer].polylines[hitIdx];
                m_isPickingSequenceGuide = false;
                emit sequenceGuideVectorPicked(poly);
                update();
                return;
            }
        }

        switch (m_currentTool) {
            case CanvasTool::Select: {
                int hitLayer = -1;
                const int hitIdx = findPolylineNear(rawWorldPos, -1.0, &hitLayer);
                bool hitExistingSelection = false;
                if (hitIdx >= 0 && hitLayer >= 0) {
                    hitExistingSelection = isVectorSelected(static_cast<size_t>(hitLayer), static_cast<size_t>(hitIdx));
                }

                if (hitExistingSelection && !(event->modifiers() & Qt::ShiftModifier)) {
                    // Check if clicked on a transform handle while in Select mode
                    const auto handle = getTransformHandleAt(event->position());
                    if (handle != TransformHandle::None && handle != TransformHandle::Body) {
                        m_currentTool = CanvasTool::Transform;
                        m_activeTransformHandle = handle;
                        m_transformStartWorldPos = rawWorldPos;
                        m_transformInitialBbox = core::BoundingBox2D{};
                        m_transformInitialPolys.clear();
                        m_transformItems.clear();
                        const auto refs = selectedVectorRefs();
                        for (const auto& ref : refs) {
                            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                                const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                                m_transformInitialBbox.expandToInclude(poly.boundingBox());
                                m_transformInitialPolys.push_back(poly);
                                m_transformItems.push_back(ref);
                            }
                        }
                        if (!m_hasCustomPivot) m_pivotPoint = m_transformInitialBbox.center();
                        m_transformStartAngle = std::atan2(rawWorldPos.y - m_pivotPoint.y, rawWorldPos.x - m_pivotPoint.x);
                        pushUndoState();
                        break;
                    }
                    // Otherwise drag all selected
                    m_isDraggingVector = true;
                    m_dragUndoPushed = false;
                    m_dragStartPos = rawWorldPos;
                    m_dragStartWorldPos = worldPos;
                    m_dragInitialBbox = core::BoundingBox2D{};
                    m_dragInitialPolys.clear();
                    m_multiDragInitialPolys.clear();
                    if (!m_multiSelectedPolys.empty()) {
                        for (const auto& ref : m_multiSelectedPolys) {
                            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                                const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                                m_dragInitialBbox.expandToInclude(poly.boundingBox());
                                m_multiDragInitialPolys.push_back({ref.layerIndex, ref.polylineIndex, poly});
                            }
                        }
                    } else {
                        const size_t lIdx = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                                            ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;
                        for (int idx : m_selectedPolylineIndices) {
                            if (idx >= 0 && static_cast<size_t>(idx) < m_layers[lIdx].polylines.size()) {
                                const auto& poly = m_layers[lIdx].polylines[idx];
                                m_dragInitialBbox.expandToInclude(poly.boundingBox());
                                m_dragInitialPolys.push_back(poly);
                            }
                        }
                    }
                } else if (hitIdx >= 0 && hitLayer >= 0) {
                    const size_t hLayer = static_cast<size_t>(hitLayer);
                    std::vector<MultiLayerVectorRef> hitRefs;
                    if (hLayer < m_layers.size() && static_cast<size_t>(hitIdx) < m_layers[hLayer].polylines.size()) {
                        const auto& hitPoly = m_layers[hLayer].polylines[hitIdx];
                        if (hitPoly.groupId() > 0) {
                            for (size_t i = 0; i < m_layers[hLayer].polylines.size(); ++i) {
                                if (m_layers[hLayer].polylines[i].groupId() == hitPoly.groupId()) {
                                    hitRefs.push_back({hLayer, i});
                                }
                            }
                        } else {
                            hitRefs.push_back({hLayer, static_cast<size_t>(hitIdx)});
                        }
                    }

                    if (event->modifiers() & Qt::ShiftModifier) {
                        // If multiSelectedPolys was empty, seed with single layer selection
                        if (m_multiSelectedPolys.empty() && !m_selectedPolylineIndices.empty()) {
                            for (int sIdx : m_selectedPolylineIndices) {
                                if (sIdx >= 0 && static_cast<size_t>(sIdx) < currentLayer().polylines.size()) {
                                    m_multiSelectedPolys.push_back({m_activeLayerIndex, static_cast<size_t>(sIdx)});
                                }
                            }
                            m_selectedPolylineIndices.clear();
                        }

                        // Toggle hitRefs in m_multiSelectedPolys
                        for (const auto& ref : hitRefs) {
                            auto it = std::find(m_multiSelectedPolys.begin(), m_multiSelectedPolys.end(), ref);
                            if (it != m_multiSelectedPolys.end()) {
                                m_multiSelectedPolys.erase(it);
                            } else {
                                m_multiSelectedPolys.push_back(ref);
                            }
                        }

                        // Set last selected item as activeSelectedPolyline target
                        if (!m_multiSelectedPolys.empty()) {
                            m_selectedLayerIndex = static_cast<int>(m_multiSelectedPolys.back().layerIndex);
                            m_selectedPolylineIndex = static_cast<int>(m_multiSelectedPolys.back().polylineIndex);
                        } else {
                            m_selectedLayerIndex = -1;
                            m_selectedPolylineIndex = -1;
                        }

                        // If all remaining selected polylines belong strictly to m_activeLayerIndex,
                        // simplify to m_selectedPolylineIndices without changing active layer
                        bool allInActive = true;
                        if (m_multiSelectedPolys.empty()) {
                            allInActive = false;
                        } else {
                            for (const auto& r : m_multiSelectedPolys) {
                                if (r.layerIndex != m_activeLayerIndex) {
                                    allInActive = false;
                                    break;
                                }
                            }
                        }

                        if (allInActive) {
                            m_selectedPolylineIndices.clear();
                            for (const auto& r : m_multiSelectedPolys) {
                                m_selectedPolylineIndices.push_back(static_cast<int>(r.polylineIndex));
                            }
                            m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();
                            m_selectedLayerIndex = static_cast<int>(m_activeLayerIndex);
                            m_multiSelectedPolys.clear();
                        } else {
                            m_selectedPolylineIndices.clear();
                        }
                    } else {
                        // Single click without Shift: select only hit vector / group on hitLayer
                        m_multiSelectedPolys.clear();
                        m_multiDragInitialPolys.clear();
                        m_selectedPolylineIndices.clear();

                        m_selectedLayerIndex = static_cast<int>(hLayer);
                        if (hLayer == m_activeLayerIndex) {
                            for (const auto& r : hitRefs) {
                                m_selectedPolylineIndices.push_back(static_cast<int>(r.polylineIndex));
                            }
                            m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();
                        } else {
                            m_selectedPolylineIndex = hitRefs.empty() ? -1 : static_cast<int>(hitRefs.front().polylineIndex);
                            m_multiSelectedPolys = hitRefs;
                        }
                    }

                    m_hasCustomPivot = false;
                    m_isDraggingVector = true;
                    m_dragUndoPushed = false;
                    m_dragStartPos = rawWorldPos;
                    m_dragStartWorldPos = worldPos;
                    m_dragInitialBbox = core::BoundingBox2D{};
                    m_dragInitialPolys.clear();
                    m_multiDragInitialPolys.clear();

                    if (!m_multiSelectedPolys.empty()) {
                        for (const auto& ref : m_multiSelectedPolys) {
                            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                                const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                                m_dragInitialBbox.expandToInclude(poly.boundingBox());
                                m_multiDragInitialPolys.push_back({ref.layerIndex, ref.polylineIndex, poly});
                            }
                        }
                    } else {
                        for (int idx : m_selectedPolylineIndices) {
                            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                                const auto& poly = currentLayer().polylines[idx];
                                m_dragInitialBbox.expandToInclude(poly.boundingBox());
                                m_dragInitialPolys.push_back(poly);
                            }
                        }
                    }

                    core::BoundingBox2D totalBbox;
                    size_t totalNodes = 0;
                    double totalLen = 0.0;
                    bool isClosed = false;

                    if (!m_multiSelectedPolys.empty()) {
                        for (const auto& ref : m_multiSelectedPolys) {
                            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                                const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                                totalBbox.expandToInclude(poly.boundingBox());
                                totalNodes += poly.pointCount();
                                totalLen += poly.totalLength();
                            }
                        }
                        isClosed = (m_multiSelectedPolys.size() == 1) ? m_layers[m_multiSelectedPolys.front().layerIndex].polylines[m_multiSelectedPolys.front().polylineIndex].isClosed() : false;
                    } else {
                        for (int idx : m_selectedPolylineIndices) {
                            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                                const auto& poly = currentLayer().polylines[idx];
                                totalBbox.expandToInclude(poly.boundingBox());
                                totalNodes += poly.pointCount();
                                totalLen += poly.totalLength();
                            }
                        }
                        isClosed = (m_selectedPolylineIndices.size() == 1 && m_selectedPolylineIndex >= 0) ? currentLayer().polylines[m_selectedPolylineIndex].isClosed() : false;
                    }
                    emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
                } else {
                    if (!(event->modifiers() & Qt::ShiftModifier)) {
                        clearSelection();
                        emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
                    }
                    m_isBoxSelecting = true;
                    m_boxSelectStart = rawWorldPos;
                }
                break;
            }

            case CanvasTool::Transform: {
                const auto refs = selectedVectorRefs();
                if (!refs.empty() && !m_layers.empty()) {
                    const auto handle = getTransformHandleAt(event->position());
                    if (handle != TransformHandle::None) {
                        m_activeTransformHandle = handle;
                        m_transformStartWorldPos = worldPos;
                        m_transformInitialBbox = core::BoundingBox2D{};
                        m_transformInitialPolys.clear();
                        m_transformItems.clear();
                        for (const auto& ref : refs) {
                            if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                                const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                                m_transformInitialBbox.expandToInclude(poly.boundingBox());
                                m_transformInitialPolys.push_back(poly);
                                m_transformItems.push_back(ref);
                            }
                        }
                        if (!m_hasCustomPivot) m_pivotPoint = m_transformInitialBbox.center();
                        m_transformStartAngle = std::atan2(rawWorldPos.y - m_pivotPoint.y, rawWorldPos.x - m_pivotPoint.x);
                        pushUndoState();
                        break;
                    }
                }

                // If not clicking on any handle, check if selecting another vector
                int hitLayer = -1;
                const int hitIdx = findPolylineNear(rawWorldPos, -1.0, &hitLayer);
                if (hitIdx >= 0 && hitLayer >= 0) {
                    const size_t hLayer = static_cast<size_t>(hitLayer);
                    m_multiSelectedPolys.clear();
                    m_selectedPolylineIndices.clear();
                    m_selectedLayerIndex = static_cast<int>(hLayer);
                    m_selectedPolylineIndex = hitIdx;
                    if (hLayer == m_activeLayerIndex) {
                        m_selectedPolylineIndices = {hitIdx};
                    } else {
                        m_multiSelectedPolys.push_back({hLayer, static_cast<size_t>(hitIdx)});
                    }
                    m_hasCustomPivot = false;
                    m_activeTransformHandle = TransformHandle::None;
                    const auto& poly = m_layers[hLayer].polylines[hitIdx];
                    emit selectionChanged(poly.boundingBox(), poly.pointCount(), poly.totalLength(), poly.isClosed());
                } else {
                    setCanvasTool(CanvasTool::Select);
                    clearSelection();
                }
                break;
            }

            case CanvasTool::TransformBitmap: {
                auto handle = getBitmapTransformHandleAt(event->position());
                if (handle == TransformHandle::None) {
                    const int hitUnlocked = findUnlockedBitmapAt(event->position());
                    if (hitUnlocked >= 0 && static_cast<size_t>(hitUnlocked) != m_activeBitmapLayerIndex) {
                        m_activeBitmapLayerIndex = static_cast<size_t>(hitUnlocked);
                        emit activeBitmapLayerSelected(m_activeBitmapLayerIndex);
                        handle = getBitmapTransformHandleAt(event->position());
                    }
                }
                if (handle != TransformHandle::None && m_activeBitmapLayerIndex < m_bitmapLayers.size()) {
                    m_activeBitmapHandle = handle;
                    m_bitmapTransformSnapshot = m_bitmapLayers[m_activeBitmapLayerIndex];
                    m_bitmapTransformStartWorld = rawWorldPos;
                    const core::Point2D pivot = m_bitmapTransformSnapshot.pivotPoint();
                    m_bitmapTransformStartAngle = std::atan2(rawWorldPos.y - pivot.y, rawWorldPos.x - pivot.x);
                }
                update();
                break;
            }

            case CanvasTool::NodeEdit: {
                auto refs = selectedVectorRefs();
                if (refs.empty() && activeSelectedPolyline() && m_selectedPolylineIndex >= 0) {
                    const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                                           ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;
                    refs.push_back({activeL, static_cast<size_t>(m_selectedPolylineIndex)});
                }

                const double tolWorld = 10.0 / m_zoomScale;
                bool clickedHandleOrNode = false;

                if (!refs.empty() && !m_layers.empty()) {
                    // 1. Check Bézier handles across all active edited vectors
                    for (const auto& ref : refs) {
                        if (ref.layerIndex >= m_layers.size() || m_layers[ref.layerIndex].locked ||
                            ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) {
                            continue;
                        }
                        const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                        for (size_t i = 0; i < poly.pointCount(); ++i) {
                            const auto& node = poly.nodeAt(i);
                            if (node.hasHandleIn && rawWorldPos.distanceTo(node.handleIn) <= tolWorld) {
                                m_selectedLayerIndex = static_cast<int>(ref.layerIndex);
                                m_selectedPolylineIndex = static_cast<int>(ref.polylineIndex);
                                m_selectedNodeIndex = static_cast<int>(i);
                                m_nodeDragTarget = NodeDragTarget::HandleIn;
                                m_isDraggingNode = true;
                                m_dragUndoPushed = true;
                                pushUndoState();
                                emit nodeSelected(m_selectedNodeIndex, node.point, node.type);
                                clickedHandleOrNode = true;
                                break;
                            }
                            if (node.hasHandleOut && rawWorldPos.distanceTo(node.handleOut) <= tolWorld) {
                                m_selectedLayerIndex = static_cast<int>(ref.layerIndex);
                                m_selectedPolylineIndex = static_cast<int>(ref.polylineIndex);
                                m_selectedNodeIndex = static_cast<int>(i);
                                m_nodeDragTarget = NodeDragTarget::HandleOut;
                                m_isDraggingNode = true;
                                m_dragUndoPushed = true;
                                pushUndoState();
                                emit nodeSelected(m_selectedNodeIndex, node.point, node.type);
                                clickedHandleOrNode = true;
                                break;
                            }
                        }
                        if (clickedHandleOrNode) break;
                    }

                    // 2. Check arc midpoint handles across all active edited vectors
                    if (!clickedHandleOrNode) {
                        for (const auto& ref : refs) {
                            if (ref.layerIndex >= m_layers.size() || m_layers[ref.layerIndex].locked ||
                                ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) {
                                continue;
                            }
                            const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                            const size_t segCount = poly.isClosed() ? poly.pointCount() : (poly.pointCount() > 1 ? poly.pointCount() - 1 : 0);
                            for (size_t i = 0; i < segCount; ++i) {
                                const auto& nA = poly.nodeAt(i);
                                const auto& nB = poly.nodeAt((i + 1) % poly.pointCount());
                                if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-9) {
                                    const auto midWorld = core::Polyline::pointOnArcAt(nA.point, nB.point, nA.bulge, 0.5);
                                    if (rawWorldPos.distanceTo(midWorld) <= tolWorld) {
                                        m_selectedLayerIndex = static_cast<int>(ref.layerIndex);
                                        m_selectedPolylineIndex = static_cast<int>(ref.polylineIndex);
                                        m_selectedNodeIndex = static_cast<int>(i);
                                        m_nodeDragTarget = NodeDragTarget::ArcMidpoint;
                                        m_isDraggingNode = true;
                                        m_dragUndoPushed = true;
                                        pushUndoState();
                                        clickedHandleOrNode = true;
                                        break;
                                    }
                                }
                            }
                            if (clickedHandleOrNode) break;
                        }
                    }

                    // 3. Check node vertices across all active edited vectors
                    if (!clickedHandleOrNode) {
                        for (const auto& ref : refs) {
                            if (ref.layerIndex >= m_layers.size() || m_layers[ref.layerIndex].locked ||
                                ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) {
                                continue;
                            }
                            const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                            const int nodeIdx = findNodeNear(poly, rawWorldPos);
                            if (nodeIdx >= 0) {
                                const NodeRef hitRef{ref.layerIndex, ref.polylineIndex, nodeIdx};
                                if (event->modifiers() & Qt::ShiftModifier) {
                                    auto it = std::find(m_selectedNodeRefs.begin(), m_selectedNodeRefs.end(), hitRef);
                                    if (it != m_selectedNodeRefs.end()) {
                                        m_selectedNodeRefs.erase(it);
                                    } else {
                                        m_selectedNodeRefs.push_back(hitRef);
                                        m_selectedLayerIndex = static_cast<int>(ref.layerIndex);
                                        m_selectedPolylineIndex = static_cast<int>(ref.polylineIndex);
                                        m_selectedNodeIndex = nodeIdx;
                                    }
                                } else {
                                    if (!isNodeRefSelected(ref.layerIndex, ref.polylineIndex, nodeIdx)) {
                                        m_selectedNodeRefs = {hitRef};
                                    }
                                    m_selectedLayerIndex = static_cast<int>(ref.layerIndex);
                                    m_selectedPolylineIndex = static_cast<int>(ref.polylineIndex);
                                    m_selectedNodeIndex = nodeIdx;
                                }

                                syncLegacyNodeIndicesFromRefs();
                                captureNodeDragSnapshots();
                                m_nodeDragTarget = NodeDragTarget::Vertex;
                                m_isDraggingNode = !m_selectedNodeRefs.empty();
                                m_dragUndoPushed = false;
                                m_dragStartWorldPos = poly.pointAt(static_cast<size_t>(nodeIdx));
                                emit nodeSelected(nodeIdx, poly.pointAt(nodeIdx), poly.nodeAt(nodeIdx).type);
                                clickedHandleOrNode = true;
                                update();
                                break;
                            }
                        }
                    }
                }

                // 4. Not on a node/handle: check polyline click (Shift toggles/adds, plain click isolates) or rubberband/empty click
                if (!clickedHandleOrNode) {
                    int hitLayer = -1;
                    const int hitIdx = findPolylineNear(rawWorldPos, -1.0, &hitLayer);
                    if (hitIdx >= 0 && hitLayer >= 0) {
                        const size_t hLayer = static_cast<size_t>(hitLayer);
                        const size_t hPoly = static_cast<size_t>(hitIdx);
                        if ((event->modifiers() & Qt::ShiftModifier) && !refs.empty()) {
                            if (m_multiSelectedPolys.empty() && !m_selectedPolylineIndices.empty()) {
                                const size_t curL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                                                    ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;
                                for (int idx : m_selectedPolylineIndices) {
                                    if (idx >= 0) {
                                        m_multiSelectedPolys.push_back({curL, static_cast<size_t>(idx)});
                                    }
                                }
                            }
                            const MultiLayerVectorRef clickedVec{hLayer, hPoly};
                            auto itVec = std::find(m_multiSelectedPolys.begin(), m_multiSelectedPolys.end(), clickedVec);
                            if (itVec != m_multiSelectedPolys.end()) {
                                m_multiSelectedPolys.erase(itVec);
                                m_selectedNodeRefs.erase(
                                    std::remove_if(m_selectedNodeRefs.begin(), m_selectedNodeRefs.end(),
                                        [&](const NodeRef& nr) { return nr.layerIndex == hLayer && nr.polylineIndex == hPoly; }),
                                    m_selectedNodeRefs.end());
                                if (!m_multiSelectedPolys.empty()) {
                                    m_selectedLayerIndex = static_cast<int>(m_multiSelectedPolys.back().layerIndex);
                                    m_selectedPolylineIndex = static_cast<int>(m_multiSelectedPolys.back().polylineIndex);
                                } else {
                                    m_selectedPolylineIndex = -1;
                                }
                            } else {
                                m_multiSelectedPolys.push_back(clickedVec);
                                m_selectedLayerIndex = hitLayer;
                                m_selectedPolylineIndex = hitIdx;
                            }
                            syncLegacyNodeIndicesFromRefs();
                            m_nodeDragTarget = NodeDragTarget::None;

                            const auto updatedRefs = selectedVectorRefs();
                            core::BoundingBox2D totalBbox;
                            size_t totalNodes = 0;
                            double totalLen = 0.0;
                            for (const auto& r : updatedRefs) {
                                const auto& p = m_layers[r.layerIndex].polylines[r.polylineIndex];
                                totalBbox.expandToInclude(p.boundingBox());
                                totalNodes += p.pointCount();
                                totalLen += p.totalLength();
                            }
                            const bool isClosed = (updatedRefs.size() == 1)
                                ? m_layers[updatedRefs.front().layerIndex].polylines[updatedRefs.front().polylineIndex].isClosed()
                                : false;
                            emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
                            update();
                        } else {
                            // Plain click on line without Shift: strictly isolate ONLY this vector
                            m_selectedLayerIndex = hitLayer;
                            m_selectedPolylineIndex = hitIdx;
                            m_selectedPolylineIndices.clear();
                            m_multiSelectedPolys.clear();
                            if (hLayer == m_activeLayerIndex) {
                                m_selectedPolylineIndices = {hitIdx};
                            } else {
                                m_multiSelectedPolys.push_back({hLayer, hPoly});
                            }
                            clearNodeSelection();
                            m_nodeDragTarget = NodeDragTarget::None;
                            const auto& poly = m_layers[hLayer].polylines[hPoly];
                            emit selectionChanged(poly.boundingBox(), poly.pointCount(), poly.totalLength(), poly.isClosed());
                            update();
                        }
                    } else {
                        // Empty space: start node marquee selection (or simple click clears on release)
                        m_isBoxSelecting = true;
                        m_isBoxSelectingNodes = true;
                        m_boxSelectStart = rawWorldPos;
                        if (!(event->modifiers() & Qt::ShiftModifier)) {
                            m_selectedNodeRefs.clear();
                            m_selectedNodeIndices.clear();
                            m_selectedNodeIndex = -1;
                        }
                        update();
                    }
                }
                break;
            }

            case CanvasTool::DrawRectangle:
                m_isDrawing = true;
                m_drawStartPoint = worldPos;
                m_currentWorldPos = worldPos;
                m_draftShape.type = DraftShapeType::Rectangle;
                m_draftShape.rectWidth = 0.0;
                m_draftShape.rectHeight = 0.0;
                m_draftShape.rectCenterX = worldPos.x;
                m_draftShape.rectCenterY = worldPos.y;
                m_draftShape.active = true;
                emit rectangleDraftChanged(0.0, 0.0, m_draftShape.rectCornerRadius, worldPos.x, worldPos.y);
                break;

            case CanvasTool::DrawCircle:
                m_isDrawing = true;
                m_drawStartPoint = worldPos;
                m_currentWorldPos = worldPos;
                m_draftShape.type = DraftShapeType::Circle;
                m_draftShape.circleRadius = 0.0;
                m_draftShape.circleCenterX = worldPos.x;
                m_draftShape.circleCenterY = worldPos.y;
                m_draftShape.active = true;
                emit circleDraftChanged(0.0, worldPos.x, worldPos.y);
                break;

            case CanvasTool::DrawEllipse:
                m_isDrawing = true;
                m_drawStartPoint = worldPos;
                m_currentWorldPos = worldPos;
                m_draftShape.type = DraftShapeType::Ellipse;
                m_draftShape.ellipseRx = 0.0;
                m_draftShape.ellipseRy = 0.0;
                m_draftShape.ellipseCenterX = worldPos.x;
                m_draftShape.ellipseCenterY = worldPos.y;
                m_draftShape.active = true;
                emit ellipseDraftChanged(0.0, 0.0, worldPos.x, worldPos.y, m_draftShape.ellipseAngle);
                break;

            case CanvasTool::DrawPolygon:
                m_isDrawing = true;
                m_drawStartPoint = worldPos;
                m_currentWorldPos = worldPos;
                m_draftShape.type = DraftShapeType::Polygon;
                m_draftShape.polygonRadius = 0.0;
                m_draftShape.polygonCenterX = worldPos.x;
                m_draftShape.polygonCenterY = worldPos.y;
                m_draftShape.active = true;
                emit polygonDraftChanged(m_draftShape.polygonSides, 0.0, worldPos.x, worldPos.y, m_draftShape.polygonAngle);
                break;

            case CanvasTool::DrawStar:
                m_isDrawing = true;
                m_drawStartPoint = worldPos;
                m_currentWorldPos = worldPos;
                m_draftShape.type = DraftShapeType::Star;
                m_draftShape.starRadiusOuter = 0.0;
                m_draftShape.starRadiusInner = 0.0;
                m_draftShape.starCenterX = worldPos.x;
                m_draftShape.starCenterY = worldPos.y;
                m_draftShape.active = true;
                emit starDraftChanged(m_draftShape.starPoints, 0.0, 0.0, worldPos.x, worldPos.y, m_draftShape.starAngle);
                break;

            case CanvasTool::Fillet: {
                int hitLayer = -1;
                int hitPoly = -1;
                int hitNode = -1;
                // First check active selected polyline
                if (auto* poly = activeSelectedPolyline()) {
                    hitNode = findNodeNear(*poly, rawWorldPos, 12.0);
                    if (hitNode >= 0) {
                        hitLayer = m_selectedLayerIndex;
                        hitPoly = m_selectedPolylineIndex;
                    }
                }
                if (hitPoly < 0) {
                    for (size_t l = 0; l < m_layers.size(); ++l) {
                        if (m_layers[l].locked || !m_layers[l].visible) continue;
                        for (size_t p = 0; p < m_layers[l].polylines.size(); ++p) {
                            const int nIdx = findNodeNear(m_layers[l].polylines[p], rawWorldPos, 12.0);
                            if (nIdx >= 0) {
                                hitLayer = static_cast<int>(l);
                                hitPoly = static_cast<int>(p);
                                hitNode = nIdx;
                                break;
                            }
                        }
                        if (hitPoly >= 0) break;
                    }
                }
                if (hitPoly >= 0 && hitNode >= 0 && hitLayer >= 0 && static_cast<size_t>(hitLayer) < m_layers.size()) {
                    if (m_filletType == core::FilletType::ExtendCorner) {
                        const auto& poly = m_layers[hitLayer].polylines[hitPoly];
                        const bool isEndpoint = (!poly.isClosed() && (hitNode == 0 || static_cast<size_t>(hitNode) == poly.pointCount() - 1));
                        if (isEndpoint) {
                            if (m_extendFirstPolyIdx < 0) {
                                m_extendFirstLayerIdx = hitLayer;
                                m_extendFirstPolyIdx = hitPoly;
                                m_extendFirstNodeIdx = hitNode;
                                emit filletMessage(tr("First line endpoint selected. Click the second line endpoint to extend and meet at intersection."), false);
                                update();
                                break;
                            } else {
                                extendOpenLinesToIntersection(m_extendFirstPolyIdx, m_extendFirstNodeIdx, hitPoly, hitNode, m_extendFirstLayerIdx, hitLayer);
                                m_extendFirstLayerIdx = -1;
                                m_extendFirstPolyIdx = -1;
                                m_extendFirstNodeIdx = -1;
                                break;
                            }
                        }
                    }
                    m_extendFirstLayerIdx = -1;
                    m_extendFirstPolyIdx = -1;
                    m_extendFirstNodeIdx = -1;
                    applyFilletAtCorner(hitPoly, hitNode, rawWorldPos, hitLayer);
                }
                break;
            }

            case CanvasTool::Measure: {
                if (event->button() == Qt::LeftButton) {
                    if (!m_isMeasuring) {
                        m_isMeasuring = true;
                        m_measureStart = worldPos;
                        m_measureCurrent = worldPos;
                        m_hasMeasurement = true;
                    } else {
                        m_measureCurrent = worldPos;
                        m_isMeasuring = false;
                        m_hasMeasurement = true;
                    }
                    emit measurementChanged(m_measureStart, m_measureCurrent);
                    update();
                } else if (event->button() == Qt::RightButton) {
                    m_isMeasuring = false;
                    m_hasMeasurement = false;
                    update();
                }
                break;
            }

            case CanvasTool::DrawSingleLine: {
                if (m_singleLineStep == 0) {
                    m_isDrawing = true;
                    m_singleLineStep = 1;
                    m_drawStartPoint = worldPos;
                    m_draftShape.type = DraftShapeType::Line;
                    m_draftShape.lineStartX = worldPos.x;
                    m_draftShape.lineStartY = worldPos.y;
                    m_draftShape.lineEndX = worldPos.x;
                    m_draftShape.lineEndY = worldPos.y;
                    m_draftShape.lineLength = 0.0;
                    m_draftShape.lineAngle = 0.0;
                    m_draftShape.active = true;
                    emit lineDraftChanged(worldPos.x, worldPos.y, 0.0, 0.0, worldPos.x, worldPos.y);
                } else {
                    const double dx = worldPos.x - m_drawStartPoint.x;
                    const double dy = worldPos.y - m_drawStartPoint.y;
                    const double len = std::hypot(dx, dy);
                    double angleDeg = std::atan2(dy, dx) * (180.0 / std::numbers::pi);
                    if (angleDeg < 0.0) angleDeg += 360.0;
                    if (event->modifiers() & Qt::ShiftModifier) {
                        angleDeg = std::round(angleDeg / 15.0) * 15.0;
                    }
                    const double angRad = angleDeg * (std::numbers::pi / 180.0);
                    m_draftShape.lineEndX = m_drawStartPoint.x + len * std::cos(angRad);
                    m_draftShape.lineEndY = m_drawStartPoint.y + len * std::sin(angRad);
                    m_draftShape.lineLength = len;
                    m_draftShape.lineAngle = angleDeg;
                    m_draftShape.active = (len > 0.01);
                    m_singleLineStep = 0;
                    m_isDrawing = false;
                    emit lineDraftChanged(m_draftShape.lineStartX, m_draftShape.lineStartY,
                                          len, angleDeg, m_draftShape.lineEndX, m_draftShape.lineEndY);
                }
                update();
                break;
            }

            case CanvasTool::DrawLine: {
                core::Point2D ptToAdd = worldPos;
                if (!m_isDrawing) {
                    m_isDrawing = true;
                    m_currentLinePoly.clear();
                    m_currentLinePoly.addPoint(ptToAdd);
                } else {
                    if (event->modifiers() & Qt::ShiftModifier && !m_currentLinePoly.empty()) {
                        const auto prev = m_currentLinePoly.pointAt(m_currentLinePoly.pointCount() - 1);
                        const double dx = ptToAdd.x - prev.x;
                        const double dy = ptToAdd.y - prev.y;
                        const double len = std::hypot(dx, dy);
                        if (len > 1e-6) {
                            const double angle = std::atan2(dy, dx);
                            constexpr double kStep = std::numbers::pi / 4.0;
                            const double snappedAngle = std::round(angle / kStep) * kStep;
                            ptToAdd.x = prev.x + len * std::cos(snappedAngle);
                            ptToAdd.y = prev.y + len * std::sin(snappedAngle);
                        }
                    }

                    const bool closeToStart = (m_currentLinePoly.pointCount() >= 2 &&
                        (ptToAdd.distanceTo(m_currentLinePoly.pointAt(0)) < (12.0 / m_zoomScale) ||
                         (snap.snapped && snap.point.distanceTo(m_currentLinePoly.pointAt(0)) < 1e-4)));

                    if (closeToStart) {
                        m_currentLinePoly.setClosed(true);
                        addPolyline(m_currentLinePoly);
                        m_currentLinePoly.clear();
                        m_isDrawing = false;
                    } else {
                        m_currentLinePoly.addPoint(ptToAdd);
                    }
                }
                break;
            }

            case CanvasTool::DrawBezier: {
                core::Point2D ptToAdd = worldPos;
                if (!m_isDrawing) {
                    m_isDrawing = true;
                    m_currentLinePoly.clear();
                    core::Node2D firstNode(ptToAdd, core::NodeType::Corner);
                    m_currentLinePoly.addNode(firstNode);
                    m_isDraggingBezierHandle = true;
                    m_bezierPressWorldPos = ptToAdd;
                } else {
                    const bool closeToStart = (m_currentLinePoly.pointCount() >= 2 &&
                        (ptToAdd.distanceTo(m_currentLinePoly.pointAt(0)) < (12.0 / m_zoomScale) ||
                         (snap.snapped && snap.point.distanceTo(m_currentLinePoly.pointAt(0)) < 1e-4)));

                    if (closeToStart) {
                        m_currentLinePoly.setClosed(true);
                        addPolyline(m_currentLinePoly);
                        m_currentLinePoly.clear();
                        m_isDrawing = false;
                        m_isDraggingBezierHandle = false;
                    } else {
                        core::Node2D nextNode(ptToAdd, core::NodeType::Corner);
                        m_currentLinePoly.addNode(nextNode);
                        m_isDraggingBezierHandle = true;
                        m_bezierPressWorldPos = ptToAdd;
                    }
                }
                break;
            }

            case CanvasTool::DrawArc: {
                if (m_arcStep == 0) {
                    m_isDrawing = true;
                    m_arcP0 = worldPos;
                    m_arcStep = 1;
                    m_draftShape.type = DraftShapeType::Arc;
                    m_draftShape.arcCenterX = worldPos.x;
                    m_draftShape.arcCenterY = worldPos.y;
                    m_draftShape.arcRadius = 0.0;
                    m_draftShape.arcStartAngle = 0.0;
                    m_draftShape.arcEndAngle = 0.0;
                    m_draftShape.active = false;
                } else if (m_arcStep == 1) {
                    m_arcP1 = worldPos;
                    m_arcStep = 2;
                    if (m_arcDrawMode == ArcDrawMode::CenterRadiusAngles) {
                        const double radius = m_arcP0.distanceTo(m_arcP1);
                        double a0Deg = std::atan2(m_arcP1.y - m_arcP0.y, m_arcP1.x - m_arcP0.x) * (180.0 / std::numbers::pi);
                        if (a0Deg < 0.0) a0Deg += 360.0;
                        m_draftShape.type = DraftShapeType::Arc;
                        m_draftShape.arcCenterX = m_arcP0.x;
                        m_draftShape.arcCenterY = m_arcP0.y;
                        m_draftShape.arcRadius = radius;
                        m_draftShape.arcStartAngle = a0Deg;
                        m_draftShape.arcEndAngle = a0Deg;
                        m_draftShape.active = true;
                        emit arcDraftChanged(radius, a0Deg, a0Deg, m_arcP0.x, m_arcP0.y);
                    }
                } else if (m_arcStep == 2) {
                    m_arcP2 = worldPos;
                    if (m_arcDrawMode == ArcDrawMode::ThreePoints) {
                        core::Point2D center;
                        double radius = 0.0, a0 = 0.0, a1 = 0.0;
                        if (calculateArc3Points(m_arcP0, m_arcP1, m_arcP2, center, radius, a0, a1) && radius > 0.05) {
                            double a0Deg = a0 * (180.0 / std::numbers::pi);
                            double a1Deg = a1 * (180.0 / std::numbers::pi);
                            if (a0Deg < 0.0) a0Deg += 360.0;
                            if (a1Deg < 0.0) a1Deg += 360.0;
                            m_draftShape.type = DraftShapeType::Arc;
                            m_draftShape.arcCenterX = center.x;
                            m_draftShape.arcCenterY = center.y;
                            m_draftShape.arcRadius = radius;
                            m_draftShape.arcStartAngle = a0Deg;
                            m_draftShape.arcEndAngle = a1Deg;
                            m_draftShape.active = true;
                            emit arcDraftChanged(radius, a0Deg, a1Deg, center.x, center.y);
                        }
                    } else { // CenterRadiusAngles
                        const double radius = m_arcP0.distanceTo(m_arcP1);
                        if (radius > 0.05) {
                            double a0 = std::atan2(m_arcP1.y - m_arcP0.y, m_arcP1.x - m_arcP0.x);
                            double a1 = std::atan2(m_arcP2.y - m_arcP0.y, m_arcP2.x - m_arcP0.x);
                            if (a1 < a0) a1 += 2.0 * std::numbers::pi;
                            double a0Deg = a0 * (180.0 / std::numbers::pi);
                            double a1Deg = a1 * (180.0 / std::numbers::pi);
                            if (a0Deg < 0.0) a0Deg += 360.0;
                            if (a1Deg < 0.0) a1Deg += 360.0;
                            m_draftShape.type = DraftShapeType::Arc;
                            m_draftShape.arcCenterX = m_arcP0.x;
                            m_draftShape.arcCenterY = m_arcP0.y;
                            m_draftShape.arcRadius = radius;
                            m_draftShape.arcStartAngle = a0Deg;
                            m_draftShape.arcEndAngle = a1Deg;
                            m_draftShape.active = true;
                            emit arcDraftChanged(radius, a0Deg, a1Deg, m_arcP0.x, m_arcP0.y);
                        }
                    }
                    m_isDrawing = false;
                    m_arcStep = 0;
                    update();
                }
                break;
            }

            case CanvasTool::Trim: {
                trimAt(rawWorldPos);
                break;
            }

            case CanvasTool::Slice: {
                m_isSlicing = true;
                m_sliceStartPoint = worldPos;
                m_sliceCurrentPoint = worldPos;
                break;
            }

            case CanvasTool::EditBridges: {
                int hitL = -1;
                int hitP = -1;
                int hitB = -1;
                BridgeDragMode mode = BridgeDragMode::None;
                if (hitTestBridge(rawWorldPos, hitL, hitP, hitB, mode, -1.0)) {
                    m_activeBridgeLayer = hitL;
                    m_activeBridgePoly = hitP;
                    m_activeBridgeIdx = hitB;
                    m_activeBridgeDragMode = mode;
                    m_bridgeDragStartMouse = rawWorldPos;
                    if (hitL >= 0 && hitP >= 0 && hitB >= 0 &&
                        static_cast<size_t>(hitL) < m_layers.size() &&
                        static_cast<size_t>(hitP) < m_layers[hitL].polylines.size() &&
                        static_cast<size_t>(hitB) < m_layers[hitL].polylines[hitP].bridges().size()) {
                        m_bridgeDragInitialLength = m_layers[hitL].polylines[hitP].bridges()[hitB].length;
                    }
                    m_dragUndoPushed = false;
                } else {
                    int hitLayer = -1;
                    int hitPoly = findPolylineNear(rawWorldPos, 12.0, &hitLayer);
                    if (hitPoly >= 0 && hitLayer >= 0 && static_cast<size_t>(hitLayer) < m_layers.size()) {
                        pushUndoState();
                        auto& poly = m_layers[hitLayer].polylines[hitPoly];
                        geometry::BridgeEngine::insertBridgeAtPoint(poly, rawWorldPos, m_bridgeDefaultLength, m_bridgeDefaultThickness, m_bridgeDefaultIs3D);
                        emit vectorsModified();
                    }
                }
                break;
            }

            default: break;
        }
        update();
    } else if (event->button() == Qt::RightButton) {
        if (hasActiveDraftShape()) {
            commitDraftShape();
            return;
        }
        if (m_currentTool == CanvasTool::DrawSingleLine) {
            if (hasActiveDraftShape()) {
                commitDraftShape();
            }
            m_isDrawing = false;
            update();
            return;
        }
        if (m_currentTool == CanvasTool::EditBridges) {
            int hitL = -1;
            int hitP = -1;
            int hitB = -1;
            BridgeDragMode mode = BridgeDragMode::None;
            if (hitTestBridge(rawWorldPos, hitL, hitP, hitB, mode, -1.0)) {
                pushUndoState();
                m_layers[hitL].polylines[hitP].removeBridge(hitB);
                emit vectorsModified();
                m_hoverBridgeIdx = -1;
                update();
            } else {
                setCanvasTool(CanvasTool::Select);
            }
            return;
        }
        if (m_currentTool == CanvasTool::Slice) {
            if (m_isSlicing) {
                m_isSlicing = false;
                update();
            } else {
                setCanvasTool(CanvasTool::Select);
            }
            return;
        }
        if (m_currentTool == CanvasTool::Trim) {
            setCanvasTool(CanvasTool::Select);
            return;
        }
        if (m_currentTool == CanvasTool::TransformBitmap) {
            setCanvasTool(CanvasTool::Select);
            return;
        }
        if (m_currentTool == CanvasTool::DrawArc && m_isDrawing) {
            m_isDrawing = false;
            m_arcStep = 0;
            update();
            return;
        }
        if ((m_currentTool == CanvasTool::DrawLine || m_currentTool == CanvasTool::DrawBezier) && m_isDrawing) {
            if (m_currentLinePoly.pointCount() >= 2) {
                m_currentLinePoly.setClosed(false);
                addPolyline(m_currentLinePoly);
            }
            m_currentLinePoly.clear();
            m_isDrawing = false;
            m_isDraggingBezierHandle = false;
            update();
            return;
        }
    }
}

void Viewport2D::mouseMoveEvent(QMouseEvent* event) {
    if (m_isPanning) {
        const QPoint delta = event->pos() - m_lastMousePos;
        m_panOffset += delta;
        m_lastMousePos = event->pos();
        emit viewTransformChanged(m_zoomScale, m_panOffset);
        update();
        return;
    }

    const core::Point2D rawWorldPos = screenToWorld(event->position());
    if (m_guidelineDragState == GuidelineDragState::DraggingH) {
        if (m_activeGuidelineIdx < m_hGuidelines.size()) {
            if (!m_dragUndoPushed) {
                pushUndoState();
                m_dragUndoPushed = true;
            }
            m_hGuidelines[m_activeGuidelineIdx] = rawWorldPos.y;
            emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
            update();
        }
        return;
    }
    if (m_guidelineDragState == GuidelineDragState::DraggingV) {
        if (m_activeGuidelineIdx < m_vGuidelines.size()) {
            if (!m_dragUndoPushed) {
                pushUndoState();
                m_dragUndoPushed = true;
            }
            m_vGuidelines[m_activeGuidelineIdx] = rawWorldPos.x;
            emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
            update();
        }
        return;
    }

    if (event->buttons() == Qt::NoButton) {
        const int hIdx = hitHGuideline(event->position());
        const int vIdx = hitVGuideline(event->position());
        if (hIdx >= 0) {
            setCursor(Qt::SplitVCursor);
        } else if (vIdx >= 0) {
            setCursor(Qt::SplitHCursor);
        } else if (cursor().shape() == Qt::SplitVCursor || cursor().shape() == Qt::SplitHCursor) {
            updateToolCursor();
        }
    }

    if (m_snapEnabled) {
        m_currentSnap = findSnapPoint(rawWorldPos);
        m_currentWorldPos = m_currentSnap.snapped ? m_currentSnap.point : rawWorldPos;
    } else {
        m_currentSnap = SnapResult{};
        m_currentWorldPos = rawWorldPos;
    }
    emit mouseCoordinatesChanged(m_currentWorldPos.x, m_currentWorldPos.y);

    if (m_currentTool == CanvasTool::Trim) {
        try {
            TrimCandidate cand = evaluateTrimAt(rawWorldPos);
            if (cand.valid) {
                m_hasTrimPreview = true;
                m_trimPreviewPiece = std::move(cand.deletedPiece);
                setCursor(m_trimScissorsCursor);
            } else {
                m_hasTrimPreview = false;
                m_trimPreviewPiece.clear();
                setCursor(m_trimCursor);
            }
        } catch (...) {
            m_hasTrimPreview = false;
            m_trimPreviewPiece.clear();
            setCursor(m_trimCursor);
        }
        update();
        return;
    }

    if (m_currentTool == CanvasTool::EditBridges) {
        if (m_activeBridgeDragMode != BridgeDragMode::None &&
            m_activeBridgeLayer >= 0 && m_activeBridgePoly >= 0 && m_activeBridgeIdx >= 0 &&
            static_cast<size_t>(m_activeBridgeLayer) < m_layers.size() &&
            static_cast<size_t>(m_activeBridgePoly) < m_layers[m_activeBridgeLayer].polylines.size()) {
            if (!m_dragUndoPushed) {
                pushUndoState();
                m_dragUndoPushed = true;
            }
            auto& poly = m_layers[m_activeBridgeLayer].polylines[m_activeBridgePoly];
            if (m_activeBridgeIdx < static_cast<int>(poly.bridges().size())) {
                if (m_activeBridgeDragMode == BridgeDragMode::MoveCenter) {
                    geometry::BridgeEngine::moveBridge(poly, static_cast<size_t>(m_activeBridgeIdx), rawWorldPos);
                } else if (m_activeBridgeDragMode == BridgeDragMode::ResizeStart || m_activeBridgeDragMode == BridgeDragMode::ResizeEnd) {
                    const auto& b = poly.bridges()[static_cast<size_t>(m_activeBridgeIdx)];
                    double dist = std::hypot(rawWorldPos.x - b.position.x, rawWorldPos.y - b.position.y);
                    double newLen = std::max(1.0, dist * 2.0);
                    geometry::BridgeEngine::resizeBridge(poly, static_cast<size_t>(m_activeBridgeIdx), newLen);
                }
                emit vectorsModified();
                update();
            }
        } else {
            int hitL = -1;
            int hitP = -1;
            int hitB = -1;
            BridgeDragMode mode = BridgeDragMode::None;
            hitTestBridge(rawWorldPos, hitL, hitP, hitB, mode, -1.0);
            if (hitL != m_hoverBridgeLayer || hitP != m_hoverBridgePoly || hitB != m_hoverBridgeIdx || mode != m_hoverBridgeDragMode) {
                m_hoverBridgeLayer = hitL;
                m_hoverBridgePoly = hitP;
                m_hoverBridgeIdx = hitB;
                m_hoverBridgeDragMode = mode;
                update();
            } else {
                update();
            }
        }
        return;
    }

    if (m_currentTool == CanvasTool::Slice && m_isSlicing) {
        if (event->modifiers() & Qt::ShiftModifier) {
            const double dx = m_currentWorldPos.x - m_sliceStartPoint.x;
            const double dy = m_currentWorldPos.y - m_sliceStartPoint.y;
            const double len = std::hypot(dx, dy);
            if (len > 1e-6) {
                const double angle = std::atan2(dy, dx);
                constexpr double kStep = 15.0 * (std::numbers::pi / 180.0);
                const double snappedAngle = std::round(angle / kStep) * kStep;
                m_sliceCurrentPoint.x = m_sliceStartPoint.x + len * std::cos(snappedAngle);
                m_sliceCurrentPoint.y = m_sliceStartPoint.y + len * std::sin(snappedAngle);
            } else {
                m_sliceCurrentPoint = m_currentWorldPos;
            }
        } else {
            m_sliceCurrentPoint = m_currentWorldPos;
        }
        emit mouseCoordinatesChanged(m_currentWorldPos.x, m_currentWorldPos.y);
        update();
        return;
    }

    // Cursor shape updates on hover when in Select, Transform, or TransformBitmap mode and not dragging
    if (!m_isDraggingVector && !m_isDraggingNode && !m_isDrawing &&
        m_activeTransformHandle == TransformHandle::None && m_activeBitmapHandle == TransformHandle::None) {
        const auto hoverRefs = selectedVectorRefs();
        if (m_currentTool == CanvasTool::TransformBitmap && m_activeBitmapLayerIndex < m_bitmapLayers.size()) {
            const auto hoveredHandle = getBitmapTransformHandleAt(event->position());
            switch (hoveredHandle) {
                case TransformHandle::TopLeft:
                case TransformHandle::BottomRight:
                    setCursor(Qt::SizeFDiagCursor);
                    break;
                case TransformHandle::TopRight:
                case TransformHandle::BottomLeft:
                    setCursor(Qt::SizeBDiagCursor);
                    break;
                case TransformHandle::Top:
                case TransformHandle::Bottom:
                    setCursor(Qt::SizeVerCursor);
                    break;
                case TransformHandle::Left:
                case TransformHandle::Right:
                    setCursor(Qt::SizeHorCursor);
                    break;
                case TransformHandle::Rotate:
                    setCursor(Qt::CrossCursor);
                    break;
                case TransformHandle::Pivot:
                    setCursor(Qt::PointingHandCursor);
                    break;
                case TransformHandle::Body:
                    setCursor(Qt::SizeAllCursor);
                    break;
                default:
                    setCursor(Qt::ArrowCursor);
                    break;
            }
        } else if (!hoverRefs.empty() && m_currentTool == CanvasTool::Transform) {
            const auto hoveredHandle = getTransformHandleAt(event->position());
            switch (hoveredHandle) {
                case TransformHandle::TopLeft:
                case TransformHandle::BottomRight:
                    setCursor(Qt::SizeFDiagCursor);
                    break;
                case TransformHandle::TopRight:
                case TransformHandle::BottomLeft:
                    setCursor(Qt::SizeBDiagCursor);
                    break;
                case TransformHandle::Top:
                case TransformHandle::Bottom:
                    setCursor(Qt::SizeVerCursor);
                    break;
                case TransformHandle::Left:
                case TransformHandle::Right:
                    setCursor(Qt::SizeHorCursor);
                    break;
                case TransformHandle::Rotate:
                    setCursor(Qt::CrossCursor);
                    break;
                case TransformHandle::Pivot:
                    setCursor(Qt::PointingHandCursor);
                    break;
                case TransformHandle::Body:
                    setCursor(Qt::SizeAllCursor);
                    break;
                default:
                    setCursor(Qt::ArrowCursor);
                    break;
            }
        } else if (!hoverRefs.empty() && m_currentTool == CanvasTool::Select && !m_layers.empty()) {
            if (findPolylineNear(rawWorldPos) >= 0) {
                setCursor(Qt::SizeAllCursor);
            } else {
                setCursor(Qt::ArrowCursor);
            }
        }
    }

    if (m_currentTool == CanvasTool::DrawLine && m_isDrawing && !m_currentLinePoly.empty()) {
        if (event->modifiers() & Qt::ShiftModifier) {
            const auto prev = m_currentLinePoly.nodes().back().point;
            const double dx = m_currentWorldPos.x - prev.x;
            const double dy = m_currentWorldPos.y - prev.y;
            const double len = std::hypot(dx, dy);
            if (len > 1e-6) {
                const double angle = std::atan2(dy, dx);
                constexpr double kStep = std::numbers::pi / 4.0; // 45 degrees
                const double snappedAngle = std::round(angle / kStep) * kStep;
                m_currentWorldPos.x = prev.x + len * std::cos(snappedAngle);
                m_currentWorldPos.y = prev.y + len * std::sin(snappedAngle);
            }
        }
    }

    if (m_currentTool == CanvasTool::DrawBezier && m_isDrawing && !m_currentLinePoly.empty()) {
        if (m_isDraggingBezierHandle) {
            auto& lastNode = m_currentLinePoly.nodes().back();
            core::Point2D dragWorld = m_currentWorldPos;
            if (event->modifiers() & Qt::ShiftModifier) {
                const double dx = dragWorld.x - m_bezierPressWorldPos.x;
                const double dy = dragWorld.y - m_bezierPressWorldPos.y;
                const double len = std::hypot(dx, dy);
                if (len > 1e-6) {
                    const double angle = std::atan2(dy, dx);
                    constexpr double kStep = std::numbers::pi / 4.0; // 45 degrees
                    const double snappedAngle = std::round(angle / kStep) * kStep;
                    dragWorld.x = m_bezierPressWorldPos.x + len * std::cos(snappedAngle);
                    dragWorld.y = m_bezierPressWorldPos.y + len * std::sin(snappedAngle);
                }
            }
            const core::Point2D dragVec(dragWorld.x - m_bezierPressWorldPos.x, dragWorld.y - m_bezierPressWorldPos.y);
            const double len = dragVec.length();
            if (len > 0.05) {
                lastNode.type = core::NodeType::Smooth;
                lastNode.handleOut = core::Point2D(lastNode.point.x + dragVec.x, lastNode.point.y + dragVec.y);
                lastNode.hasHandleOut = true;
                lastNode.handleIn  = core::Point2D(lastNode.point.x - dragVec.x, lastNode.point.y - dragVec.y);
                lastNode.hasHandleIn  = true;
            }
        } else if (event->modifiers() & Qt::ShiftModifier) {
            const auto prev = m_currentLinePoly.nodes().back().point;
            const double dx = m_currentWorldPos.x - prev.x;
            const double dy = m_currentWorldPos.y - prev.y;
            const double len = std::hypot(dx, dy);
            if (len > 1e-6) {
                const double angle = std::atan2(dy, dx);
                constexpr double kStep = std::numbers::pi / 4.0; // 45 degrees
                const double snappedAngle = std::round(angle / kStep) * kStep;
                m_currentWorldPos.x = prev.x + len * std::cos(snappedAngle);
                m_currentWorldPos.y = prev.y + len * std::sin(snappedAngle);
            }
        }
    }

    if (m_currentTool == CanvasTool::DrawArc && m_isDrawing) {
        if (event->modifiers() & Qt::ShiftModifier) {
            if (m_arcDrawMode == ArcDrawMode::ThreePoints && m_arcStep == 1) {
                const double dx = m_currentWorldPos.x - m_arcP0.x;
                const double dy = m_currentWorldPos.y - m_arcP0.y;
                const double len = std::hypot(dx, dy);
                if (len > 1e-6) {
                    const double angle = std::atan2(dy, dx);
                    constexpr double kStep = std::numbers::pi / 4.0;
                    const double snappedAngle = std::round(angle / kStep) * kStep;
                    m_currentWorldPos.x = m_arcP0.x + len * std::cos(snappedAngle);
                    m_currentWorldPos.y = m_arcP0.y + len * std::sin(snappedAngle);
                }
            } else if (m_arcDrawMode == ArcDrawMode::CenterRadiusAngles && (m_arcStep == 1 || m_arcStep == 2)) {
                const double dx = m_currentWorldPos.x - m_arcP0.x;
                const double dy = m_currentWorldPos.y - m_arcP0.y;
                const double len = std::hypot(dx, dy);
                if (len > 1e-6) {
                    const double angle = std::atan2(dy, dx);
                    constexpr double kStep = std::numbers::pi / 4.0;
                    const double snappedAngle = std::round(angle / kStep) * kStep;
                    m_currentWorldPos.x = m_arcP0.x + len * std::cos(snappedAngle);
                    m_currentWorldPos.y = m_arcP0.y + len * std::sin(snappedAngle);
                }
            }
        }
    }

    emit mouseCoordinatesChanged(m_currentWorldPos.x, m_currentWorldPos.y);

    if (m_isDrawing) {
        if (m_currentTool == CanvasTool::DrawRectangle) {
            double w = std::abs(m_currentWorldPos.x - m_drawStartPoint.x);
            double h = std::abs(m_currentWorldPos.y - m_drawStartPoint.y);
            const bool shift = (event->modifiers() & Qt::ShiftModifier);
            const bool ctrl  = (event->modifiers() & Qt::ControlModifier);
            if (shift) {
                w = std::max(w, h);
                h = w;
            }
            const double sgnX = (m_currentWorldPos.x >= m_drawStartPoint.x) ? 1.0 : -1.0;
            const double sgnY = (m_currentWorldPos.y >= m_drawStartPoint.y) ? 1.0 : -1.0;

            core::Point2D p0, p1;
            if (ctrl) {
                p0 = core::Point2D(m_drawStartPoint.x - w, m_drawStartPoint.y - h);
                p1 = core::Point2D(m_drawStartPoint.x + w, m_drawStartPoint.y + h);
            } else {
                p0 = m_drawStartPoint;
                p1 = core::Point2D(m_drawStartPoint.x + sgnX * w, m_drawStartPoint.y + sgnY * h);
            }
            const double totalW = std::abs(p1.x - p0.x);
            const double totalH = std::abs(p1.y - p0.y);
            const double cx = (p0.x + p1.x) * 0.5;
            const double cy = (p0.y + p1.y) * 0.5;

            m_draftShape.type = DraftShapeType::Rectangle;
            m_draftShape.rectWidth = totalW;
            m_draftShape.rectHeight = totalH;
            m_draftShape.rectCenterX = cx;
            m_draftShape.rectCenterY = cy;
            m_draftShape.active = true;

            emit rectangleDraftChanged(totalW, totalH, m_draftShape.rectCornerRadius, cx, cy);
        } else if (m_currentTool == CanvasTool::DrawCircle) {
            const double radius = m_drawStartPoint.distanceTo(m_currentWorldPos);
            const double cx = m_drawStartPoint.x;
            const double cy = m_drawStartPoint.y;

            m_draftShape.type = DraftShapeType::Circle;
            m_draftShape.circleRadius = radius;
            m_draftShape.circleCenterX = cx;
            m_draftShape.circleCenterY = cy;
            m_draftShape.active = true;

            emit circleDraftChanged(radius, cx, cy);
        } else if (m_currentTool == CanvasTool::DrawEllipse) {
            const double rx = std::abs(m_currentWorldPos.x - m_drawStartPoint.x);
            const double ry = std::abs(m_currentWorldPos.y - m_drawStartPoint.y);

            m_draftShape.type = DraftShapeType::Ellipse;
            m_draftShape.ellipseRx = rx;
            m_draftShape.ellipseRy = ry;
            m_draftShape.ellipseCenterX = m_drawStartPoint.x;
            m_draftShape.ellipseCenterY = m_drawStartPoint.y;
            m_draftShape.active = true;

            emit ellipseDraftChanged(rx, ry, m_drawStartPoint.x, m_drawStartPoint.y, m_draftShape.ellipseAngle);
        } else if (m_currentTool == CanvasTool::DrawPolygon) {
            const double radius = m_drawStartPoint.distanceTo(m_currentWorldPos);
            const bool shift = (event->modifiers() & Qt::ShiftModifier);
            double angleDeg = std::atan2(m_currentWorldPos.y - m_drawStartPoint.y, m_currentWorldPos.x - m_drawStartPoint.x) * (180.0 / std::numbers::pi);
            if (shift) angleDeg = std::round(angleDeg / 15.0) * 15.0;

            m_draftShape.type = DraftShapeType::Polygon;
            m_draftShape.polygonRadius = radius;
            m_draftShape.polygonCenterX = m_drawStartPoint.x;
            m_draftShape.polygonCenterY = m_drawStartPoint.y;
            m_draftShape.polygonAngle = angleDeg;
            m_draftShape.active = true;

            emit polygonDraftChanged(m_draftShape.polygonSides, radius, m_drawStartPoint.x, m_drawStartPoint.y, angleDeg);
        } else if (m_currentTool == CanvasTool::DrawStar) {
            const double outerRadius = m_drawStartPoint.distanceTo(m_currentWorldPos);
            const double innerRadius = outerRadius * m_starInnerRadiusRatio;
            const bool shift = (event->modifiers() & Qt::ShiftModifier);
            double angleDeg = std::atan2(m_currentWorldPos.y - m_drawStartPoint.y, m_currentWorldPos.x - m_drawStartPoint.x) * (180.0 / std::numbers::pi);
            if (shift) angleDeg = std::round(angleDeg / 15.0) * 15.0;

            m_draftShape.type = DraftShapeType::Star;
            m_draftShape.starRadiusOuter = outerRadius;
            m_draftShape.starRadiusInner = innerRadius;
            m_draftShape.starCenterX = m_drawStartPoint.x;
            m_draftShape.starCenterY = m_drawStartPoint.y;
            m_draftShape.starAngle = angleDeg;
            m_draftShape.active = true;

            emit starDraftChanged(m_draftShape.starPoints, outerRadius, innerRadius, m_drawStartPoint.x, m_drawStartPoint.y, angleDeg);
        } else if (m_currentTool == CanvasTool::DrawSingleLine) {
            const double dx = m_currentWorldPos.x - m_drawStartPoint.x;
            const double dy = m_currentWorldPos.y - m_drawStartPoint.y;
            const double len = std::hypot(dx, dy);
            double angleDeg = std::atan2(dy, dx) * (180.0 / std::numbers::pi);
            if (angleDeg < 0.0) angleDeg += 360.0;
            if (event->modifiers() & Qt::ShiftModifier) {
                angleDeg = std::round(angleDeg / 15.0) * 15.0;
            }

            m_draftShape.type = DraftShapeType::Line;
            m_draftShape.lineStartX = m_drawStartPoint.x;
            m_draftShape.lineStartY = m_drawStartPoint.y;
            m_draftShape.lineLength = len;
            m_draftShape.lineAngle = angleDeg;
            const double angRad = angleDeg * (std::numbers::pi / 180.0);
            m_draftShape.lineEndX = m_drawStartPoint.x + len * std::cos(angRad);
            m_draftShape.lineEndY = m_drawStartPoint.y + len * std::sin(angRad);
            m_draftShape.active = true;

            emit lineDraftChanged(m_draftShape.lineStartX, m_draftShape.lineStartY,
                                  len, angleDeg, m_draftShape.lineEndX, m_draftShape.lineEndY);
        } else if (m_currentTool == CanvasTool::DrawArc) {
            if (m_arcDrawMode == ArcDrawMode::CenterRadiusAngles) {
                if (m_arcStep == 1) {
                    const double r = m_arcP0.distanceTo(m_currentWorldPos);
                    double a0Deg = std::atan2(m_currentWorldPos.y - m_arcP0.y, m_currentWorldPos.x - m_arcP0.x) * (180.0 / std::numbers::pi);
                    if (a0Deg < 0.0) a0Deg += 360.0;
                    m_draftShape.type = DraftShapeType::Arc;
                    m_draftShape.arcCenterX = m_arcP0.x;
                    m_draftShape.arcCenterY = m_arcP0.y;
                    m_draftShape.arcRadius = r;
                    m_draftShape.arcStartAngle = a0Deg;
                    m_draftShape.arcEndAngle = a0Deg;
                    m_draftShape.active = (r > 0.01);
                    emit arcDraftChanged(r, a0Deg, a0Deg, m_arcP0.x, m_arcP0.y);
                } else if (m_arcStep == 2) {
                    const double r = m_arcP0.distanceTo(m_arcP1);
                    double a0Deg = std::atan2(m_arcP1.y - m_arcP0.y, m_arcP1.x - m_arcP0.x) * (180.0 / std::numbers::pi);
                    if (a0Deg < 0.0) a0Deg += 360.0;
                    double a1Deg = std::atan2(m_currentWorldPos.y - m_arcP0.y, m_currentWorldPos.x - m_arcP0.x) * (180.0 / std::numbers::pi);
                    if (a1Deg < 0.0) a1Deg += 360.0;
                    m_draftShape.type = DraftShapeType::Arc;
                    m_draftShape.arcCenterX = m_arcP0.x;
                    m_draftShape.arcCenterY = m_arcP0.y;
                    m_draftShape.arcRadius = r;
                    m_draftShape.arcStartAngle = a0Deg;
                    m_draftShape.arcEndAngle = a1Deg;
                    m_draftShape.active = (r > 0.01);
                    emit arcDraftChanged(r, a0Deg, a1Deg, m_arcP0.x, m_arcP0.y);
                }
            } else if (m_arcDrawMode == ArcDrawMode::ThreePoints && m_arcStep == 2) {
                core::Point2D center;
                double radius = 0.0, a0 = 0.0, a1 = 0.0;
                if (calculateArc3Points(m_arcP0, m_arcP1, m_currentWorldPos, center, radius, a0, a1) && radius > 0.05) {
                    double a0Deg = a0 * (180.0 / std::numbers::pi);
                    double a1Deg = a1 * (180.0 / std::numbers::pi);
                    if (a0Deg < 0.0) a0Deg += 360.0;
                    if (a1Deg < 0.0) a1Deg += 360.0;
                    m_draftShape.type = DraftShapeType::Arc;
                    m_draftShape.arcCenterX = center.x;
                    m_draftShape.arcCenterY = center.y;
                    m_draftShape.arcRadius = radius;
                    m_draftShape.arcStartAngle = a0Deg;
                    m_draftShape.arcEndAngle = a1Deg;
                    m_draftShape.active = true;
                    emit arcDraftChanged(radius, a0Deg, a1Deg, center.x, center.y);
                }
            }
        }
    }

    // 0. Active Bitmap Realign Dragging (TransformBitmap tool)
    if (m_currentTool == CanvasTool::TransformBitmap &&
        m_activeBitmapHandle != TransformHandle::None &&
        m_activeBitmapLayerIndex < m_bitmapLayers.size()) {
        auto& layer = m_bitmapLayers[m_activeBitmapLayerIndex];
        const auto& snap = m_bitmapTransformSnapshot;

        if (m_activeBitmapHandle == TransformHandle::Pivot) {
            layer.setPivotPoint(rawWorldPos);
        } else if (m_activeBitmapHandle == TransformHandle::Body) {
            double dx = 0.0;
            double dy = 0.0;
            m_currentSnap = evaluateTranslationWithSnap(
                m_bitmapTransformStartWorld, rawWorldPos, snap.boundingBox(),
                (event->modifiers() & Qt::ShiftModifier) != 0, dx, dy
            );
            layer.originX = snap.originX + dx;
            layer.originY = snap.originY + dy;
        } else if (m_activeBitmapHandle == TransformHandle::Rotate) {
            const core::Point2D pivot = snap.pivotPoint();
            const double curAngle = std::atan2(rawWorldPos.y - pivot.y, rawWorldPos.x - pivot.x);
            double deltaDeg = (curAngle - m_bitmapTransformStartAngle) * (180.0 / std::numbers::pi);
            if (event->modifiers() & Qt::ShiftModifier) {
                deltaDeg = std::round(deltaDeg / 15.0) * 15.0;
            }
            layer = snap;
            layer.rotateAround(deltaDeg, pivot);
        } else {
            // Scale along bitmap's rotated local axes keeping opposite edge/corner fixed
            const core::Point2D snapCenter = snap.centerPoint();
            const double rad = snap.rotationDeg * (std::numbers::pi / 180.0);
            const double cosA = std::cos(rad);
            const double sinA = std::sin(rad);
            const core::Point2D ux(cosA, sinA);
            const core::Point2D uy(-sinA, cosA);
            const core::Point2D dWorld = rawWorldPos - snapCenter;
            const double px = dWorld.dot(ux);
            const double py = dWorld.dot(uy);

            const double hw0 = std::max(0.25, snap.widthMm * 0.5);
            const double hh0 = std::max(0.25, snap.heightMm * 0.5);
            double minX = -hw0;
            double maxX =  hw0;
            double minY = -hh0;
            double maxY =  hh0;

            const bool affectsLeft   = (m_activeBitmapHandle == TransformHandle::Left ||
                                        m_activeBitmapHandle == TransformHandle::TopLeft ||
                                        m_activeBitmapHandle == TransformHandle::BottomLeft);
            const bool affectsRight  = (m_activeBitmapHandle == TransformHandle::Right ||
                                        m_activeBitmapHandle == TransformHandle::TopRight ||
                                        m_activeBitmapHandle == TransformHandle::BottomRight);
            const bool affectsTop    = (m_activeBitmapHandle == TransformHandle::Top ||
                                        m_activeBitmapHandle == TransformHandle::TopLeft ||
                                        m_activeBitmapHandle == TransformHandle::TopRight);
            const bool affectsBottom = (m_activeBitmapHandle == TransformHandle::Bottom ||
                                        m_activeBitmapHandle == TransformHandle::BottomLeft ||
                                        m_activeBitmapHandle == TransformHandle::BottomRight);

            if (affectsLeft)   minX = std::min(maxX - 0.5, px);
            if (affectsRight)  maxX = std::max(minX + 0.5, px);
            if (affectsBottom) minY = std::min(maxY - 0.5, py);
            if (affectsTop)    maxY = std::max(minY + 0.5, py);

            const bool isCorner = (affectsLeft || affectsRight) && (affectsTop || affectsBottom);
            const bool keepAspect = isCorner && (snap.keepAspectRatio || (event->modifiers() & Qt::ShiftModifier));
            if (keepAspect) {
                const double wNew = maxX - minX;
                const double hNew = maxY - minY;
                const double scale = std::max(wNew / (2.0 * hw0), hNew / (2.0 * hh0));
                const double targetW = std::max(0.5, 2.0 * hw0 * scale);
                const double targetH = std::max(0.5, 2.0 * hh0 * scale);
                if (affectsLeft)   minX = maxX - targetW; else maxX = minX + targetW;
                if (affectsBottom) minY = maxY - targetH; else maxY = minY + targetH;
            }

            const double lcx = 0.5 * (minX + maxX);
            const double lcy = 0.5 * (minY + maxY);
            const core::Point2D newCenter(
                snapCenter.x + ux.x * lcx + uy.x * lcy,
                snapCenter.y + ux.y * lcx + uy.y * lcy
            );
            layer.widthMm = maxX - minX;
            layer.heightMm = maxY - minY;
            layer.originX = newCenter.x - layer.widthMm * 0.5;
            layer.originY = newCenter.y - layer.heightMm * 0.5;
        }

        emit activeBitmapGeometryChanged(layer);
        update();
        return;
    }

    // 1. Transform Handle Dragging (T tool)
    if (m_activeTransformHandle != TransformHandle::None && !m_transformItems.empty() && !m_layers.empty() && m_transformInitialBbox.isValid) {
        if (m_activeTransformHandle == TransformHandle::Pivot) {
            m_pivotPoint = (m_snapEnabled && m_currentSnap.snapped) ? m_currentSnap.point : rawWorldPos;
            m_hasCustomPivot = true;
            emit pivotChanged(m_pivotPoint);
            update();
            return;
        }

        if (m_activeTransformHandle == TransformHandle::Rotate) {
            const double currentAngle = std::atan2(rawWorldPos.y - m_pivotPoint.y, rawWorldPos.x - m_pivotPoint.x);
            double deltaAngle = currentAngle - m_transformStartAngle;
            if (event->modifiers() & Qt::ShiftModifier) {
                constexpr double k15Deg = 15.0 * (std::numbers::pi / 180.0);
                deltaAngle = std::round(deltaAngle / k15Deg) * k15Deg;
            }

            const double cosA = std::cos(deltaAngle);
            const double sinA = std::sin(deltaAngle);

            for (size_t i = 0; i < m_transformItems.size() && i < m_transformInitialPolys.size(); ++i) {
                const auto& item = m_transformItems[i];
                if (item.layerIndex < m_layers.size() && item.polylineIndex < m_layers[item.layerIndex].polylines.size()) {
                    auto poly = m_transformInitialPolys[i];
                    for (auto& node : poly.nodes()) {
                        const double ox = node.point.x - m_pivotPoint.x;
                        const double oy = node.point.y - m_pivotPoint.y;
                        node.point.x = m_pivotPoint.x + (ox * cosA - oy * sinA);
                        node.point.y = m_pivotPoint.y + (ox * sinA + oy * cosA);

                        if (node.hasHandleIn) {
                            const double hx = node.handleIn.x - m_pivotPoint.x;
                            const double hy = node.handleIn.y - m_pivotPoint.y;
                            node.handleIn.x = m_pivotPoint.x + (hx * cosA - hy * sinA);
                            node.handleIn.y = m_pivotPoint.y + (hx * sinA + hy * cosA);
                        }
                        if (node.hasHandleOut) {
                            const double hx = node.handleOut.x - m_pivotPoint.x;
                            const double hy = node.handleOut.y - m_pivotPoint.y;
                            node.handleOut.x = m_pivotPoint.x + (hx * cosA - hy * sinA);
                            node.handleOut.y = m_pivotPoint.y + (hx * sinA + hy * cosA);
                        }
                    }
                    m_layers[item.layerIndex].polylines[item.polylineIndex] = poly;
                }
            }

            core::BoundingBox2D totalBbox;
            size_t totalNodes = 0;
            double totalLen = 0.0;
            for (const auto& item : m_transformItems) {
                if (item.layerIndex < m_layers.size() && item.polylineIndex < m_layers[item.layerIndex].polylines.size()) {
                    const auto& poly = m_layers[item.layerIndex].polylines[item.polylineIndex];
                    totalBbox.expandToInclude(poly.boundingBox());
                    totalNodes += poly.pointCount();
                    totalLen += poly.totalLength();
                }
            }
            emit selectionChanged(totalBbox, totalNodes, totalLen, m_transformItems.size() == 1 ? m_layers[m_transformItems.front().layerIndex].polylines[m_transformItems.front().polylineIndex].isClosed() : false);
            emit vectorsModified();
            update();
            return;
        }

        if (m_activeTransformHandle == TransformHandle::Body) {
            double dx = 0.0;
            double dy = 0.0;
            m_currentSnap = evaluateTranslationWithSnap(
                m_transformStartWorldPos, rawWorldPos, m_transformInitialBbox,
                (event->modifiers() & Qt::ShiftModifier) != 0, dx, dy
            );

            for (size_t i = 0; i < m_transformItems.size() && i < m_transformInitialPolys.size(); ++i) {
                const auto& item = m_transformItems[i];
                if (item.layerIndex < m_layers.size() && item.polylineIndex < m_layers[item.layerIndex].polylines.size()) {
                    auto poly = m_transformInitialPolys[i];
                    poly.translate(dx, dy);
                    m_layers[item.layerIndex].polylines[item.polylineIndex] = poly;
                }
            }

            core::BoundingBox2D totalBbox;
            size_t totalNodes = 0;
            double totalLen = 0.0;
            for (const auto& item : m_transformItems) {
                if (item.layerIndex < m_layers.size() && item.polylineIndex < m_layers[item.layerIndex].polylines.size()) {
                    const auto& poly = m_layers[item.layerIndex].polylines[item.polylineIndex];
                    totalBbox.expandToInclude(poly.boundingBox());
                    totalNodes += poly.pointCount();
                    totalLen += poly.totalLength();
                }
            }
            emit selectionChanged(totalBbox, totalNodes, totalLen, m_transformItems.size() == 1 ? m_layers[m_transformItems.front().layerIndex].polylines[m_transformItems.front().polylineIndex].isClosed() : false);
            emit vectorsModified();
            update();
            return;
        }

        // Scale / Stretch handles
        const double xMin = m_transformInitialBbox.minPoint.x;
        const double xMax = m_transformInitialBbox.maxPoint.x;
        const double yMin = m_transformInitialBbox.minPoint.y;
        const double yMax = m_transformInitialBbox.maxPoint.y;
        const double W0 = (xMax - xMin > 1e-4) ? (xMax - xMin) : 1.0;
        const double H0 = (yMax - yMin > 1e-4) ? (yMax - yMin) : 1.0;

        core::Point2D anchor = m_transformInitialBbox.center();
        double sx = 1.0, sy = 1.0;

        switch (m_activeTransformHandle) {
            case TransformHandle::Right:
                anchor = core::Point2D(xMin, m_transformInitialBbox.center().y);
                sx = (rawWorldPos.x - xMin) / W0;
                sy = 1.0;
                break;
            case TransformHandle::Left:
                anchor = core::Point2D(xMax, m_transformInitialBbox.center().y);
                sx = (xMax - rawWorldPos.x) / W0;
                sy = 1.0;
                break;
            case TransformHandle::Top:
                anchor = core::Point2D(m_transformInitialBbox.center().x, yMin);
                sx = 1.0;
                sy = (rawWorldPos.y - yMin) / H0;
                break;
            case TransformHandle::Bottom:
                anchor = core::Point2D(m_transformInitialBbox.center().x, yMax);
                sx = 1.0;
                sy = (yMax - rawWorldPos.y) / H0;
                break;
            case TransformHandle::TopRight:
                anchor = core::Point2D(xMin, yMin);
                sx = (rawWorldPos.x - xMin) / W0;
                sy = (rawWorldPos.y - yMin) / H0;
                break;
            case TransformHandle::TopLeft:
                anchor = core::Point2D(xMax, yMin);
                sx = (xMax - rawWorldPos.x) / W0;
                sy = (rawWorldPos.y - yMin) / H0;
                break;
            case TransformHandle::BottomRight:
                anchor = core::Point2D(xMin, yMax);
                sx = (rawWorldPos.x - xMin) / W0;
                sy = (yMax - rawWorldPos.y) / H0;
                break;
            case TransformHandle::BottomLeft:
                anchor = core::Point2D(xMax, yMax);
                sx = (xMax - rawWorldPos.x) / W0;
                sy = (yMax - rawWorldPos.y) / H0;
                break;
            default: break;
        }

        if (event->modifiers() & Qt::ControlModifier) {
            anchor = m_transformInitialBbox.center();
        }

        if (event->modifiers() & Qt::ShiftModifier) {
            if (sx != 1.0 && sy != 1.0) {
                const double s = std::max(std::abs(sx), std::abs(sy));
                sx = (sx >= 0.0 ? s : -s);
                sy = (sy >= 0.0 ? s : -s);
            }
        }

        for (size_t i = 0; i < m_transformItems.size() && i < m_transformInitialPolys.size(); ++i) {
            const auto& item = m_transformItems[i];
            if (item.layerIndex < m_layers.size() && item.polylineIndex < m_layers[item.layerIndex].polylines.size()) {
                auto poly = m_transformInitialPolys[i];
                for (auto& node : poly.nodes()) {
                    node.point.x = anchor.x + (node.point.x - anchor.x) * sx;
                    node.point.y = anchor.y + (node.point.y - anchor.y) * sy;
                    if (node.hasHandleIn) {
                        node.handleIn.x = anchor.x + (node.handleIn.x - anchor.x) * sx;
                        node.handleIn.y = anchor.y + (node.handleIn.y - anchor.y) * sy;
                    }
                    if (node.hasHandleOut) {
                        node.handleOut.x = anchor.x + (node.handleOut.x - anchor.x) * sx;
                        node.handleOut.y = anchor.y + (node.handleOut.y - anchor.y) * sy;
                    }
                }
                m_layers[item.layerIndex].polylines[item.polylineIndex] = poly;
            }
        }

        core::BoundingBox2D totalBbox;
        size_t totalNodes = 0;
        double totalLen = 0.0;
        for (const auto& item : m_transformItems) {
            if (item.layerIndex < m_layers.size() && item.polylineIndex < m_layers[item.layerIndex].polylines.size()) {
                const auto& poly = m_layers[item.layerIndex].polylines[item.polylineIndex];
                totalBbox.expandToInclude(poly.boundingBox());
                totalNodes += poly.pointCount();
                totalLen += poly.totalLength();
            }
        }
        emit selectionChanged(totalBbox, totalNodes, totalLen, m_transformItems.size() == 1 ? m_layers[m_transformItems.front().layerIndex].polylines[m_transformItems.front().polylineIndex].isClosed() : false);
        emit vectorsModified();
        update();
        return;
    }

    // 2. Node Dragging
    core::Polyline* dragPolyPtr = activeSelectedPolyline();
    if (m_isDraggingNode && dragPolyPtr && m_selectedNodeIndex >= 0 && !m_layers.empty()) {
        auto& poly = *dragPolyPtr;
        if (static_cast<size_t>(m_selectedNodeIndex) < poly.pointCount()) {
            auto& node = poly.nodeAt(m_selectedNodeIndex);
            if (m_nodeDragTarget == NodeDragTarget::Vertex) {
                const double dx = m_currentWorldPos.x - m_dragStartWorldPos.x;
                const double dy = m_currentWorldPos.y - m_dragStartWorldPos.y;

                if (std::abs(dx) > 1e-9 || std::abs(dy) > 1e-9) {
                    if (!m_dragUndoPushed) {
                        pushUndoState();
                        m_dragUndoPushed = true;
                    }
                }

                if (!m_nodeDragSnapshots.empty() && !m_selectedNodeRefs.empty()) {
                    for (const auto& snap : m_nodeDragSnapshots) {
                        if (snap.layerIndex >= m_layers.size() ||
                            snap.polylineIndex >= m_layers[snap.layerIndex].polylines.size()) {
                            continue;
                        }
                        auto& targetPoly = m_layers[snap.layerIndex].polylines[snap.polylineIndex];
                        if (targetPoly.pointCount() != snap.initialPoly.pointCount()) continue;
                        for (const auto& nRef : m_selectedNodeRefs) {
                            if (nRef.layerIndex == snap.layerIndex && nRef.polylineIndex == snap.polylineIndex &&
                                nRef.nodeIndex >= 0 && static_cast<size_t>(nRef.nodeIndex) < targetPoly.pointCount()) {
                                auto& n = targetPoly.nodeAt(static_cast<size_t>(nRef.nodeIndex));
                                const auto& initN = snap.initialPoly.nodeAt(static_cast<size_t>(nRef.nodeIndex));
                                n.point.x = initN.point.x + dx;
                                n.point.y = initN.point.y + dy;
                                if (initN.hasHandleIn) {
                                    n.handleIn.x = initN.handleIn.x + dx;
                                    n.handleIn.y = initN.handleIn.y + dy;
                                }
                                if (initN.hasHandleOut) {
                                    n.handleOut.x = initN.handleOut.x + dx;
                                    n.handleOut.y = initN.handleOut.y + dy;
                                }
                            }
                        }
                    }
                } else {
                    const double singleDx = m_currentWorldPos.x - node.point.x;
                    const double singleDy = m_currentWorldPos.y - node.point.y;
                    node.point = m_currentWorldPos;
                    if (node.hasHandleIn)  { node.handleIn.x += singleDx;  node.handleIn.y += singleDy; }
                    if (node.hasHandleOut) { node.handleOut.x += singleDx; node.handleOut.y += singleDy; }
                }
            } else if (m_nodeDragTarget == NodeDragTarget::HandleIn) {
                core::Point2D targetPos = m_currentWorldPos;
                if (event->modifiers() & Qt::ShiftModifier) {
                    const double dx = targetPos.x - node.point.x;
                    const double dy = targetPos.y - node.point.y;
                    const double len = std::hypot(dx, dy);
                    if (len > 1e-6) {
                        const double angle = std::atan2(dy, dx);
                        constexpr double kStep = std::numbers::pi / 4.0;
                        const double snappedAngle = std::round(angle / kStep) * kStep;
                        targetPos.x = node.point.x + len * std::cos(snappedAngle);
                        targetPos.y = node.point.y + len * std::sin(snappedAngle);
                    }
                }
                node.handleIn = targetPos;
                node.hasHandleIn = true;
                if (node.type == core::NodeType::Symmetric) {
                    node.handleOut = node.point - (targetPos - node.point);
                    node.hasHandleOut = true;
                } else if (node.type == core::NodeType::Smooth && node.hasHandleOut) {
                    const core::Point2D dir(node.point.x - targetPos.x, node.point.y - targetPos.y);
                    const double lenIn = dir.length();
                    const double lenOut = node.handleOut.distanceTo(node.point);
                    if (lenIn > 1e-6) {
                        node.handleOut = core::Point2D(node.point.x + dir.x * (lenOut / lenIn), node.point.y + dir.y * (lenOut / lenIn));
                    }
                }
            } else if (m_nodeDragTarget == NodeDragTarget::HandleOut) {
                core::Point2D targetPos = m_currentWorldPos;
                if (event->modifiers() & Qt::ShiftModifier) {
                    const double dx = targetPos.x - node.point.x;
                    const double dy = targetPos.y - node.point.y;
                    const double len = std::hypot(dx, dy);
                    if (len > 1e-6) {
                        const double angle = std::atan2(dy, dx);
                        constexpr double kStep = std::numbers::pi / 4.0;
                        const double snappedAngle = std::round(angle / kStep) * kStep;
                        targetPos.x = node.point.x + len * std::cos(snappedAngle);
                        targetPos.y = node.point.y + len * std::sin(snappedAngle);
                    }
                }
                node.handleOut = targetPos;
                node.hasHandleOut = true;
                if (node.type == core::NodeType::Symmetric) {
                    node.handleIn = node.point - (targetPos - node.point);
                    node.hasHandleIn = true;
                } else if (node.type == core::NodeType::Smooth && node.hasHandleIn) {
                    const core::Point2D dir(node.point.x - targetPos.x, node.point.y - targetPos.y);
                    const double lenOut = dir.length();
                    const double lenIn = node.handleIn.distanceTo(node.point);
                    if (lenOut > 1e-6) {
                        node.handleIn = core::Point2D(node.point.x + dir.x * (lenIn / lenOut), node.point.y + dir.y * (lenIn / lenOut));
                    }
                }
            } else if (m_nodeDragTarget == NodeDragTarget::ArcMidpoint) {
                const size_t n = poly.pointCount();
                const size_t nextIdx = (m_selectedNodeIndex + 1) % n;
                const auto& p1 = node.point;
                const auto& p2 = poly.nodeAt(nextIdx).point;
                node.bulge = core::Polyline::bulgeFrom3Points(p1, m_currentWorldPos, p2);
            }
            emit vectorsModified();
            emit nodeSelected(m_selectedNodeIndex, node.point, node.type);
        }
        update();
        return;
    }

    // 3. Selection Vector Translation
    if (m_isDraggingVector) {
        double dx = 0.0;
        double dy = 0.0;
        m_currentSnap = evaluateTranslationWithSnap(
            m_dragStartWorldPos, rawWorldPos, m_dragInitialBbox,
            (event->modifiers() & Qt::ShiftModifier) != 0, dx, dy
        );

        if (std::abs(dx) > 1e-4 || std::abs(dy) > 1e-4) {
            if (!m_dragUndoPushed) {
                pushUndoState();
                m_dragUndoPushed = true;
            }
        }

        if (!m_multiDragInitialPolys.empty()) {
            for (const auto& dragRef : m_multiDragInitialPolys) {
                if (dragRef.layerIndex < m_layers.size() && dragRef.polylineIndex < m_layers[dragRef.layerIndex].polylines.size()) {
                    auto poly = dragRef.initialPoly;
                    poly.translate(dx, dy);
                    m_layers[dragRef.layerIndex].polylines[dragRef.polylineIndex] = poly;
                }
            }
            emit vectorsModified();
            update();
            return;
        } else if (!m_selectedPolylineIndices.empty() && m_dragInitialPolys.size() == m_selectedPolylineIndices.size()) {
            const size_t lIdx = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                                ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;
            for (size_t i = 0; i < m_selectedPolylineIndices.size(); ++i) {
                int idx = m_selectedPolylineIndices[i];
                if (idx >= 0 && static_cast<size_t>(idx) < m_layers[lIdx].polylines.size()) {
                    auto poly = m_dragInitialPolys[i];
                    poly.translate(dx, dy);
                    m_layers[lIdx].polylines[idx] = poly;
                }
            }
            emit vectorsModified();
            update();
            return;
        }
    }

    if (m_currentTool == CanvasTool::Fillet && !m_layers.empty()) {
        int hitLayer = -1;
        int hitPoly = -1;
        int hitNode = -1;
        if (auto* poly = activeSelectedPolyline()) {
            hitNode = findNodeNear(*poly, rawWorldPos, 12.0);
            if (hitNode >= 0) {
                hitLayer = m_selectedLayerIndex;
                hitPoly = m_selectedPolylineIndex;
            }
        }
        if (hitPoly < 0) {
            for (size_t l = 0; l < m_layers.size(); ++l) {
                if (m_layers[l].locked || !m_layers[l].visible) continue;
                for (size_t p = 0; p < m_layers[l].polylines.size(); ++p) {
                    const int nIdx = findNodeNear(m_layers[l].polylines[p], rawWorldPos, 12.0);
                    if (nIdx >= 0) {
                        hitLayer = static_cast<int>(l);
                        hitPoly = static_cast<int>(p);
                        hitNode = nIdx;
                        break;
                    }
                }
                if (hitPoly >= 0) break;
            }
        }
        if (hitLayer != m_hoverFilletLayerIdx || hitPoly != m_hoverFilletPolyIdx || hitNode != m_hoverFilletNodeIdx) {
            m_hoverFilletLayerIdx = hitLayer;
            m_hoverFilletPolyIdx = hitPoly;
            m_hoverFilletNodeIdx = hitNode;
            update();
        }
    }

    if (m_currentTool == CanvasTool::Measure && m_isMeasuring) {
        m_measureCurrent = m_currentWorldPos;
        emit measurementChanged(m_measureStart, m_measureCurrent);
        update();
    }

    update();
}

namespace {
static bool segmentsIntersect(const core::Point2D& p1, const core::Point2D& p2,
                              const core::Point2D& p3, const core::Point2D& p4) {
    auto ccw = [](const core::Point2D& a, const core::Point2D& b, const core::Point2D& c) {
        return (c.y - a.y) * (b.x - a.x) > (b.y - a.y) * (c.x - a.x);
    };
    return (ccw(p1, p3, p4) != ccw(p2, p3, p4)) && (ccw(p1, p2, p3) != ccw(p1, p2, p4));
}

static bool polylineIntersectsBox(const core::Polyline& poly, double minX, double maxX, double minY, double maxY) {
    const auto bbox = poly.boundingBox();
    if (!bbox.isValid) return false;
    if (bbox.maxPoint.x < minX || bbox.minPoint.x > maxX ||
        bbox.maxPoint.y < minY || bbox.minPoint.y > maxY) {
        return false;
    }

    // 1. Any node inside box?
    for (const auto& node : poly.nodes()) {
        if (node.point.x >= minX && node.point.x <= maxX &&
            node.point.y >= minY && node.point.y <= maxY) {
            return true;
        }
    }

    // 2. Any segment intersects any of the 4 box edges?
    const core::Point2D b0(minX, minY);
    const core::Point2D b1(maxX, minY);
    const core::Point2D b2(maxX, maxY);
    const core::Point2D b3(minX, maxY);

    auto testSegment = [&](const core::Point2D& pA, const core::Point2D& pB) {
        return segmentsIntersect(pA, pB, b0, b1) ||
               segmentsIntersect(pA, pB, b1, b2) ||
               segmentsIntersect(pA, pB, b2, b3) ||
               segmentsIntersect(pA, pB, b3, b0);
    };

    const double boxMinDim = std::max(0.25, std::min(maxX - minX, maxY - minY));
    auto pointInBox = [&](const core::Point2D& pt) {
        return pt.x >= minX && pt.x <= maxX && pt.y >= minY && pt.y <= maxY;
    };

    const size_t n = poly.nodes().size();
    const size_t segCount = poly.isClosed() ? n : (n > 1 ? n - 1 : 0);
    for (size_t i = 0; i < segCount; ++i) {
        const auto& nA = poly.nodes()[i];
        const auto& nB = poly.nodes()[(i + 1) % n];

        if (nA.outgoingSpan == core::SegmentType::Arc || std::abs(nA.bulge) > 1e-6) {
            core::Point2D center;
            double radius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (core::Polyline::arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
                const double arcLen = std::abs(sweep) * radius;
                const int arcSteps = std::clamp(
                    static_cast<int>(std::ceil(arcLen / (boxMinDim * 0.25))),
                    32, 256
                );
                core::Point2D prevPt = nA.point;
                for (int s = 1; s <= arcSteps; ++s) {
                    const double t = static_cast<double>(s) / static_cast<double>(arcSteps);
                    const double a = startAngle + t * sweep;
                    const core::Point2D currPt(center.x + radius * std::cos(a), center.y + radius * std::sin(a));
                    if (pointInBox(currPt) || testSegment(prevPt, currPt)) return true;
                    prevPt = currPt;
                }
            } else {
                if (testSegment(nA.point, nB.point)) return true;
            }
        } else if (nA.hasHandleOut || nB.hasHandleIn) {
            const core::Point2D p0 = nA.point;
            const core::Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const core::Point2D p2 = nB.hasHandleIn  ? nB.handleIn  : nB.point;
            const core::Point2D p3 = nB.point;
            const double ctrlLen = p0.distanceTo(p1) + p1.distanceTo(p2) + p2.distanceTo(p3);
            const int bezierSteps = std::clamp(
                static_cast<int>(std::ceil(ctrlLen / (boxMinDim * 0.25))),
                32, 256
            );
            core::Point2D prevPt = p0;
            for (int s = 1; s <= bezierSteps; ++s) {
                const double t = static_cast<double>(s) / static_cast<double>(bezierSteps);
                const double u = 1.0 - t;
                const core::Point2D currPt(
                    u*u*u*p0.x + 3.0*u*u*t*p1.x + 3.0*u*t*t*p2.x + t*t*t*p3.x,
                    u*u*u*p0.y + 3.0*u*u*t*p1.y + 3.0*u*t*t*p2.y + t*t*t*p3.y
                );
                if (pointInBox(currPt) || testSegment(prevPt, currPt)) return true;
                prevPt = currPt;
            }
        } else {
            if (testSegment(nA.point, nB.point)) return true;
        }
    }

    return false;
}
} // namespace

bool Viewport2D::polylineIntersectsSelectionBox(const core::Polyline& poly, double minX, double maxX, double minY, double maxY) {
    return polylineIntersectsBox(poly, minX, maxX, minY, maxY);
}

QString Viewport2D::contextMenuStyleSheet(bool isLight) {
    if (isLight) {
        return QStringLiteral(
            "QMenu { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; padding: 4px 0px; font-size: 11px; }"
            "QMenu::item { padding: 5px 24px 5px 24px; color: #18181B; }"
            "QMenu::item:selected { background-color: #EEEEEE; color: #18181B; }"
            "QMenu::item:disabled { color: #94A3B8; }"
            "QMenu::separator { height: 1px; background-color: #E2E8F0; margin: 4px 6px; }"
        );
    }
    return QStringLiteral(
        "QMenu { background-color: #18181B; color: #E4E4E7; border: 1px solid #3F3F46; padding: 4px 0px; font-size: 11px; }"
        "QMenu::item { padding: 5px 24px 5px 24px; color: #E4E4E7; }"
        "QMenu::item:selected { background-color: #2A2A2E; color: #FFFFFF; }"
        "QMenu::item:disabled { color: #52525B; }"
        "QMenu::separator { height: 1px; background-color: #3F3F46; margin: 4px 6px; }"
    );
}

void Viewport2D::mouseReleaseEvent(QMouseEvent* event) {
    if (m_guidelineDragState != GuidelineDragState::None) {
        if (event->button() == Qt::LeftButton) {
            const QPointF p = event->position();
            const bool outOfBounds = (p.x() < 0 || p.x() > width() || p.y() < 0 || p.y() > height());
            if (outOfBounds) {
                if (!m_dragUndoPushed) {
                    pushUndoState();
                }
                if (m_guidelineDragState == GuidelineDragState::DraggingH && m_activeGuidelineIdx < m_hGuidelines.size()) {
                    m_hGuidelines.erase(m_hGuidelines.begin() + m_activeGuidelineIdx);
                    if (m_activeGuidelineIdx < m_hGuidelinesLocked.size()) {
                        m_hGuidelinesLocked.erase(m_hGuidelinesLocked.begin() + m_activeGuidelineIdx);
                    }
                } else if (m_guidelineDragState == GuidelineDragState::DraggingV && m_activeGuidelineIdx < m_vGuidelines.size()) {
                    m_vGuidelines.erase(m_vGuidelines.begin() + m_activeGuidelineIdx);
                    if (m_activeGuidelineIdx < m_vGuidelinesLocked.size()) {
                        m_vGuidelinesLocked.erase(m_vGuidelinesLocked.begin() + m_activeGuidelineIdx);
                    }
                }
                m_selectedGuidelineType = SelectedGuidelineType::None;
            } else {
                if (m_guidelineDragState == GuidelineDragState::DraggingH) {
                    m_selectedGuidelineType = SelectedGuidelineType::Horizontal;
                    m_selectedGuidelineIdx = m_activeGuidelineIdx;
                } else if (m_guidelineDragState == GuidelineDragState::DraggingV) {
                    m_selectedGuidelineType = SelectedGuidelineType::Vertical;
                    m_selectedGuidelineIdx = m_activeGuidelineIdx;
                }
            }
            m_guidelineDragState = GuidelineDragState::None;
            m_dragUndoPushed = false;
            emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
            updateToolCursor();
            update();
            return;
        }
    }

    if (m_isPanning) {
        if (event->button() == Qt::MiddleButton || event->button() == Qt::LeftButton) {
            m_isPanning = false;
            setCursor(Qt::ArrowCursor);
            return;
        }
    }

    if (event->button() == Qt::LeftButton) {
        if (m_currentTool == CanvasTool::EditBridges) {
            if (m_activeBridgeDragMode != BridgeDragMode::None) {
                m_activeBridgeDragMode = BridgeDragMode::None;
                m_activeBridgeLayer = -1;
                m_activeBridgePoly = -1;
                m_activeBridgeIdx = -1;
                m_dragUndoPushed = false;
                update();
            }
            return;
        }

        const core::Point2D rawWorldPos = screenToWorld(event->position());
        const core::Point2D worldPos = (m_snapEnabled && m_currentSnap.snapped) ? m_currentSnap.point : rawWorldPos;

        if (m_currentTool == CanvasTool::Measure && m_isMeasuring) {
            if (m_measureStart.distanceTo(worldPos) > (5.0 / m_zoomScale)) {
                m_measureCurrent = worldPos;
                m_isMeasuring = false;
                m_hasMeasurement = true;
                emit measurementChanged(m_measureStart, m_measureCurrent);
                update();
            }
        }

        if (m_currentTool == CanvasTool::Slice && m_isSlicing) {
            m_isSlicing = false;
            core::Point2D endPt = worldPos;
            if (event->modifiers() & Qt::ShiftModifier) {
                const double dx = endPt.x - m_sliceStartPoint.x;
                const double dy = endPt.y - m_sliceStartPoint.y;
                const double len = std::hypot(dx, dy);
                if (len > 1e-6) {
                    const double angle = std::atan2(dy, dx);
                    constexpr double kStep = 15.0 * (std::numbers::pi / 180.0);
                    const double snappedAngle = std::round(angle / kStep) * kStep;
                    endPt.x = m_sliceStartPoint.x + len * std::cos(snappedAngle);
                    endPt.y = m_sliceStartPoint.y + len * std::sin(snappedAngle);
                }
            }
            if (m_sliceStartPoint.distanceTo(endPt) > (3.0 / m_zoomScale)) {
                sliceAtLine(m_sliceStartPoint, endPt);
            }
            update();
            return;
        }

        if (m_activeBitmapHandle != TransformHandle::None) {
            const TransformHandle finishedHandle = m_activeBitmapHandle;
            m_activeBitmapHandle = TransformHandle::None;
            if (m_activeBitmapLayerIndex < m_bitmapLayers.size()) {
                const auto& cur = m_bitmapLayers[m_activeBitmapLayerIndex];
                const bool changed =
                    std::abs(cur.originX - m_bitmapTransformSnapshot.originX) > 1e-6 ||
                    std::abs(cur.originY - m_bitmapTransformSnapshot.originY) > 1e-6 ||
                    std::abs(cur.widthMm - m_bitmapTransformSnapshot.widthMm) > 1e-6 ||
                    std::abs(cur.heightMm - m_bitmapTransformSnapshot.heightMm) > 1e-6 ||
                    std::abs(cur.rotationDeg - m_bitmapTransformSnapshot.rotationDeg) > 1e-6 ||
                    std::abs(cur.pivotOffsetX - m_bitmapTransformSnapshot.pivotOffsetX) > 1e-6 ||
                    std::abs(cur.pivotOffsetY - m_bitmapTransformSnapshot.pivotOffsetY) > 1e-6;
                if (changed) {
                    const QString desc = (finishedHandle == TransformHandle::Pivot)
                        ? tr("Move Bitmap Pivot")
                        : tr("Realign Bitmap");
                    emit bitmapLayerTransformed(m_bitmapTransformSnapshot, desc);
                }
            }
            update();
            return;
        }

        if (m_activeTransformHandle != TransformHandle::None) {
            m_activeTransformHandle = TransformHandle::None;
            m_transformInitialPolys.clear();
        }

        if (m_isDraggingNode) {
            m_isDraggingNode = false;
            m_nodeDragTarget = NodeDragTarget::None;
        }
        if (m_isDraggingVector) {
            m_isDraggingVector = false;
            m_dragInitialPolys.clear();
            m_multiDragInitialPolys.clear();
        }
        if (m_isDraggingBezierHandle) m_isDraggingBezierHandle = false;

        if (m_isDrawing) {
            switch (m_currentTool) {
                case CanvasTool::DrawRectangle: {
                    m_isDrawing = false;
                    if (m_draftShape.rectWidth > 0.1 && m_draftShape.rectHeight > 0.1) {
                        m_draftShape.active = true;
                        emit rectangleDraftChanged(m_draftShape.rectWidth, m_draftShape.rectHeight,
                                                   m_draftShape.rectCornerRadius,
                                                   m_draftShape.rectCenterX, m_draftShape.rectCenterY);
                    } else {
                        m_draftShape.active = false;
                    }
                    update();
                    break;
                }
                case CanvasTool::DrawCircle: {
                    m_isDrawing = false;
                    if (m_draftShape.circleRadius > 0.1) {
                        m_draftShape.active = true;
                        emit circleDraftChanged(m_draftShape.circleRadius,
                                                m_draftShape.circleCenterX, m_draftShape.circleCenterY);
                    } else {
                        m_draftShape.active = false;
                    }
                    update();
                    break;
                }
                case CanvasTool::DrawEllipse: {
                    m_isDrawing = false;
                    if (m_draftShape.ellipseRx > 0.1 && m_draftShape.ellipseRy > 0.1) {
                        m_draftShape.active = true;
                        emit ellipseDraftChanged(m_draftShape.ellipseRx, m_draftShape.ellipseRy,
                                                 m_draftShape.ellipseCenterX, m_draftShape.ellipseCenterY,
                                                 m_draftShape.ellipseAngle);
                    } else {
                        m_draftShape.active = false;
                    }
                    update();
                    break;
                }
                case CanvasTool::DrawPolygon: {
                    m_isDrawing = false;
                    if (m_draftShape.polygonRadius > 0.1) {
                        m_draftShape.active = true;
                        emit polygonDraftChanged(m_draftShape.polygonSides, m_draftShape.polygonRadius,
                                                 m_draftShape.polygonCenterX, m_draftShape.polygonCenterY,
                                                 m_draftShape.polygonAngle);
                    } else {
                        m_draftShape.active = false;
                    }
                    update();
                    break;
                }
                case CanvasTool::DrawStar: {
                    m_isDrawing = false;
                    if (m_draftShape.starRadiusOuter > 0.1) {
                        m_draftShape.active = true;
                        emit starDraftChanged(m_draftShape.starPoints, m_draftShape.starRadiusOuter,
                                              m_draftShape.starRadiusInner, m_draftShape.starCenterX,
                                              m_draftShape.starCenterY, m_draftShape.starAngle);
                    } else {
                        m_draftShape.active = false;
                    }
                    update();
                    break;
                }
                case CanvasTool::DrawSingleLine: {
                    if (m_singleLineStep == 1) {
                        const double dist = m_drawStartPoint.distanceTo(m_currentWorldPos);
                        if (dist > 1.0) {
                            // User dragged and released: lock into draft state
                            m_singleLineStep = 0;
                            m_isDrawing = false;
                            m_draftShape.active = true;
                            emit lineDraftChanged(m_draftShape.lineStartX, m_draftShape.lineStartY,
                                                  m_draftShape.lineLength, m_draftShape.lineAngle,
                                                  m_draftShape.lineEndX, m_draftShape.lineEndY);
                        }
                        // Otherwise user clicked once: keep m_singleLineStep = 1 and m_isDrawing = true
                        // so rubberband follows free mouse movement until second click!
                    }
                    update();
                    break;
                }
                default: break;
            }
        }

        if (m_isBoxSelectingNodes) {
            m_isBoxSelectingNodes = false;
            m_isBoxSelecting = false;
            const QPointF s0 = worldToScreen(m_boxSelectStart);
            const QPointF s1 = worldToScreen(rawWorldPos);
            const bool isClickWithoutDrag = (std::abs(s1.x() - s0.x()) <= 3.0 && std::abs(s1.y() - s0.y()) <= 3.0);

            if (isClickWithoutDrag) {
                if (!(event->modifiers() & Qt::ShiftModifier)) {
                    clearSelection();
                    emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
                }
                update();
                return;
            }

            auto refs = selectedVectorRefs();
            if (refs.empty() && activeSelectedPolyline() && m_selectedPolylineIndex >= 0) {
                const size_t activeL = (m_selectedLayerIndex >= 0 && static_cast<size_t>(m_selectedLayerIndex) < m_layers.size())
                                       ? static_cast<size_t>(m_selectedLayerIndex) : m_activeLayerIndex;
                refs.push_back({activeL, static_cast<size_t>(m_selectedPolylineIndex)});
            }

            if (!refs.empty() && !m_layers.empty()) {
                const double boxMinX = std::min(m_boxSelectStart.x, rawWorldPos.x);
                const double boxMaxX = std::max(m_boxSelectStart.x, rawWorldPos.x);
                const double boxMinY = std::min(m_boxSelectStart.y, rawWorldPos.y);
                const double boxMaxY = std::max(m_boxSelectStart.y, rawWorldPos.y);

                core::BoundingBox2D box(core::Point2D(boxMinX, boxMinY), core::Point2D(boxMaxX, boxMaxY));
                if (!(event->modifiers() & Qt::ShiftModifier)) {
                    m_selectedNodeRefs.clear();
                    m_selectedNodeIndices.clear();
                    m_selectedNodeIndex = -1;
                }

                for (const auto& ref : refs) {
                    if (ref.layerIndex >= m_layers.size() || m_layers[ref.layerIndex].locked ||
                        ref.polylineIndex >= m_layers[ref.layerIndex].polylines.size()) {
                        continue;
                    }
                    const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                    for (size_t i = 0; i < poly.pointCount(); ++i) {
                        if (box.contains(poly.pointAt(i))) {
                            const NodeRef nr{ref.layerIndex, ref.polylineIndex, static_cast<int>(i)};
                            if (std::find(m_selectedNodeRefs.begin(), m_selectedNodeRefs.end(), nr) == m_selectedNodeRefs.end()) {
                                m_selectedNodeRefs.push_back(nr);
                            }
                        }
                    }
                }
                syncLegacyNodeIndicesFromRefs();
                if (!m_selectedNodeRefs.empty()) {
                    const auto& firstRef = m_selectedNodeRefs.front();
                    const auto& poly = m_layers[firstRef.layerIndex].polylines[firstRef.polylineIndex];
                    emit nodeSelected(firstRef.nodeIndex, poly.pointAt(firstRef.nodeIndex), poly.nodeAt(firstRef.nodeIndex).type);
                }
            }
            update();
            return;
        }

        if (m_isDraggingNode) {
            m_isDraggingNode = false;
            m_nodeDragTarget = NodeDragTarget::None;
            m_nodeDragSnapshots.clear();
            m_dragUndoPushed = false;
        }

        if (m_isBoxSelecting) {
            m_isBoxSelecting = false;
            const double boxMinX = std::min(m_boxSelectStart.x, rawWorldPos.x);
            const double boxMaxX = std::max(m_boxSelectStart.x, rawWorldPos.x);
            const double boxMinY = std::min(m_boxSelectStart.y, rawWorldPos.y);
            const double boxMaxY = std::max(m_boxSelectStart.y, rawWorldPos.y);

            const bool isWindowSelection = (rawWorldPos.x >= m_boxSelectStart.x);
            if (!(event->modifiers() & Qt::ShiftModifier)) {
                m_selectedPolylineIndices.clear();
                m_multiSelectedPolys.clear();
            } else {
                if (m_multiSelectedPolys.empty() && !m_selectedPolylineIndices.empty()) {
                    for (int sIdx : m_selectedPolylineIndices) {
                        if (sIdx >= 0 && static_cast<size_t>(sIdx) < currentLayer().polylines.size()) {
                            m_multiSelectedPolys.push_back({m_activeLayerIndex, static_cast<size_t>(sIdx)});
                        }
                    }
                }
            }

            std::vector<MultiLayerVectorRef> newMatches;

            std::vector<size_t> layersToScan;
            if (m_multiLayerSelectionEnabled) {
                for (size_t l = 0; l < m_layers.size(); ++l) {
                    if (m_layers[l].visible && !m_layers[l].locked) {
                        layersToScan.push_back(l);
                    }
                }
            } else {
                if (m_activeLayerIndex < m_layers.size() &&
                    m_layers[m_activeLayerIndex].visible &&
                    !m_layers[m_activeLayerIndex].locked) {
                    layersToScan.push_back(m_activeLayerIndex);
                }
            }

            for (size_t l : layersToScan) {
                const auto& polys = m_layers[l].polylines;
                for (size_t i = 0; i < polys.size(); ++i) {
                    const auto bbox = polys[i].boundingBox();
                    if (!bbox.isValid) continue;

                    bool hit = false;
                    if (isWindowSelection) {
                        // Left-to-Right: Window Selection (Must be completely enclosed)
                        if (bbox.minPoint.x >= boxMinX && bbox.maxPoint.x <= boxMaxX &&
                            bbox.minPoint.y >= boxMinY && bbox.maxPoint.y <= boxMaxY) {
                            hit = true;
                        }
                    } else {
                        // Right-to-Left: Crossing Selection (Enclosed or touching)
                        if (polylineIntersectsBox(polys[i], boxMinX, boxMaxX, boxMinY, boxMaxY)) {
                            hit = true;
                        }
                    }

                    if (hit) {
                        const int gid = polys[i].groupId();
                        if (gid > 0) {
                            for (size_t k = 0; k < polys.size(); ++k) {
                                if (polys[k].groupId() == gid) {
                                    MultiLayerVectorRef gRef{l, k};
                                    if (std::find(m_multiSelectedPolys.begin(), m_multiSelectedPolys.end(), gRef) == m_multiSelectedPolys.end() &&
                                        std::find(newMatches.begin(), newMatches.end(), gRef) == newMatches.end()) {
                                        newMatches.push_back(gRef);
                                    }
                                }
                            }
                        } else {
                            MultiLayerVectorRef ref{l, i};
                            if (std::find(m_multiSelectedPolys.begin(), m_multiSelectedPolys.end(), ref) == m_multiSelectedPolys.end() &&
                                std::find(newMatches.begin(), newMatches.end(), ref) == newMatches.end()) {
                                newMatches.push_back(ref);
                            }
                        }
                    }
                }
            }

            if (event->modifiers() & Qt::ShiftModifier) {
                for (const auto& nm : newMatches) {
                    if (std::find(m_multiSelectedPolys.begin(), m_multiSelectedPolys.end(), nm) == m_multiSelectedPolys.end()) {
                        m_multiSelectedPolys.push_back(nm);
                    }
                }
            } else {
                m_multiSelectedPolys = std::move(newMatches);
            }

            bool allInActive = true;
            if (m_multiSelectedPolys.empty()) {
                allInActive = false;
            } else {
                for (const auto& ref : m_multiSelectedPolys) {
                    if (ref.layerIndex != m_activeLayerIndex) {
                        allInActive = false;
                        break;
                    }
                }
            }

            if (allInActive) {
                m_selectedPolylineIndices.clear();
                for (const auto& ref : m_multiSelectedPolys) {
                    m_selectedPolylineIndices.push_back(static_cast<int>(ref.polylineIndex));
                }
                m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();
                m_multiSelectedPolys.clear();
            } else {
                m_selectedPolylineIndices.clear();
                m_selectedPolylineIndex = -1;
            }

            core::BoundingBox2D totalBbox;
            size_t totalNodes = 0;
            double totalLen = 0.0;
            bool isClosed = false;

            if (!m_selectedPolylineIndices.empty()) {
                const auto& polys = currentLayer().polylines;
                for (int idx : m_selectedPolylineIndices) {
                    if (idx >= 0 && static_cast<size_t>(idx) < polys.size()) {
                        const auto& poly = polys[idx];
                        totalBbox.expandToInclude(poly.boundingBox());
                        totalNodes += poly.pointCount();
                        totalLen += poly.totalLength();
                    }
                }
                isClosed = (m_selectedPolylineIndices.size() == 1) ? polys[m_selectedPolylineIndex].isClosed() : false;
                emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
            } else if (!m_multiSelectedPolys.empty()) {
                for (const auto& ref : m_multiSelectedPolys) {
                    if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
                        const auto& poly = m_layers[ref.layerIndex].polylines[ref.polylineIndex];
                        totalBbox.expandToInclude(poly.boundingBox());
                        totalNodes += poly.pointCount();
                        totalLen += poly.totalLength();
                    }
                }
                isClosed = (m_multiSelectedPolys.size() == 1) ? m_layers[m_multiSelectedPolys.front().layerIndex].polylines[m_multiSelectedPolys.front().polylineIndex].isClosed() : false;
                emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
            } else {
                m_selectedPolylineIndex = -1;
                emit selectionChanged(core::BoundingBox2D{}, 0, 0.0, false);
            }
        }

        update();
    }
}

void Viewport2D::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        if (m_currentTool == CanvasTool::TransformBitmap &&
            getBitmapTransformHandleAt(event->position()) == TransformHandle::Pivot &&
            m_activeBitmapLayerIndex < m_bitmapLayers.size()) {
            auto& layer = m_bitmapLayers[m_activeBitmapLayerIndex];
            if (layer.hasCustomPivot()) {
                const core::BitmapLayer snapshot = layer;
                layer.resetPivot();
                emit bitmapLayerTransformed(snapshot, tr("Reset Bitmap Pivot"));
                emit activeBitmapGeometryChanged(layer);
                update();
            }
            return;
        }

        const int hIdx = hitHGuideline(event->position());
        if (hIdx >= 0 && static_cast<size_t>(hIdx) < m_hGuidelines.size()) {
            bool ok = false;
            const double currentY = m_hGuidelines[hIdx];
            const double newY = QInputDialog::getDouble(
                this, tr("Guideline Position"),
                tr("Horizontal Guideline Y (mm):"),
                currentY, -100000.0, 100000.0, 3, &ok
            );
            if (ok) {
                m_hGuidelines[hIdx] = newY;
                emit guidelinesChanged(m_hGuidelines, m_vGuidelines);
                update();
            }
            return;
        }

        const int vIdx = hitVGuideline(event->position());
        if (vIdx >= 0 && static_cast<size_t>(vIdx) < m_vGuidelines.size()) {
            bool ok = false;
            const double currentX = m_vGuidelines[vIdx];
            const double newX = QInputDialog::getDouble(
                this, tr("Guideline Position"),
                tr("Vertical Guideline X (mm):"),
                currentX, -100000.0, 100000.0, 3, &ok
            );
            if (ok) {
                m_vGuidelines[vIdx] = newX;
                emit guidelinesChanged(m_hGuidelines, m_vGuidelines);
                update();
            }
            return;
        }

        const core::Point2D rawWorldPos = screenToWorld(event->position());
        int hitLayer = -1;
        const int hitIdx = findPolylineNear(rawWorldPos, -1.0, &hitLayer);
        if (hitIdx >= 0 && hitLayer >= 0 && static_cast<size_t>(hitLayer) < m_layers.size()) {
            const auto& poly = m_layers[hitLayer].polylines[hitIdx];
            const int gid = poly.groupId();
            if (gid > 0) {
                emit textEntityDoubleClicked(gid);
            }
            if (m_currentTool == CanvasTool::Select && poly.isClosed() && poly.pointCount() >= 3) {
                emit closedVectorDoubleClicked(gid);
            }
            return;
        }
    }
}

void Viewport2D::wheelEvent(QWheelEvent* event) {
    const double zoomFactor = (event->angleDelta().y() > 0) ? 1.15 : (1.0 / 1.15);
    const QPointF mouseScreen = event->position();
    const core::Point2D mouseWorldBefore = screenToWorld(mouseScreen);

    m_zoomScale *= zoomFactor;
    if (m_zoomScale < 0.0001) m_zoomScale = 0.0001;
    if (m_zoomScale > 50000.0) m_zoomScale = 50000.0;

    m_panOffset.setX(mouseScreen.x() - (mouseWorldBefore.x * m_zoomScale));
    m_panOffset.setY(mouseScreen.y() + (mouseWorldBefore.y * m_zoomScale));

    emit viewTransformChanged(m_zoomScale, m_panOffset);
    update();
}

namespace {

bool isNodeEditShortcutKey(int key, Qt::KeyboardModifiers mods) {
    static const QStringList kNodeShortcutIds = {
        QStringLiteral("node.smooth"),
        QStringLiteral("node.cusp"),
        QStringLiteral("node.symmetric"),
        QStringLiteral("node.line"),
        QStringLiteral("node.arc"),
        QStringLiteral("node.bezier"),
        QStringLiteral("node.insert"),
        QStringLiteral("node.startPoint"),
        QStringLiteral("node.cut"),
        QStringLiteral("node.removeSpan"),
        QStringLiteral("node.delete")
    };
    const auto& settings = core::AppSettings::instance();
    for (const QString& id : kNodeShortcutIds) {
        if (settings.matchesShortcutId(id, key, mods)) {
            return true;
        }
    }
    return false;
}

} // namespace

bool Viewport2D::event(QEvent* event) {
    if (event && event->type() == QEvent::ShortcutOverride) {
        auto* ke = static_cast<QKeyEvent*>(event);
        const int key = ke->key();
        const Qt::KeyboardModifiers mods = ke->modifiers();
        const bool hasCmdMod = (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != Qt::NoModifier;

        if (m_currentTool == CanvasTool::NodeEdit && isNodeEditShortcutKey(key, mods)) {
            ke->accept();
            return true;
        }
        if ((m_currentTool == CanvasTool::DrawLine || m_currentTool == CanvasTool::DrawBezier) &&
            m_isDrawing && !hasCmdMod && key == Qt::Key_C) {
            ke->accept();
            return true;
        }
        if (m_currentTool == CanvasTool::EditBridges && !hasCmdMod &&
            (key == Qt::Key_I || key == Qt::Key_D)) {
            ke->accept();
            return true;
        }
    }
    return QWidget::event(event);
}

void Viewport2D::handleDeleteAction() {
    if (m_selectedGuidelineType == SelectedGuidelineType::Horizontal &&
        m_selectedGuidelineIdx < m_hGuidelines.size()) {
        if (m_selectedGuidelineIdx < m_hGuidelinesLocked.size() && m_hGuidelinesLocked[m_selectedGuidelineIdx]) {
            return;
        }
        removeHorizontalGuideline(m_selectedGuidelineIdx);
        return;
    }
    if (m_selectedGuidelineType == SelectedGuidelineType::Vertical &&
        m_selectedGuidelineIdx < m_vGuidelines.size()) {
        if (m_selectedGuidelineIdx < m_vGuidelinesLocked.size() && m_vGuidelinesLocked[m_selectedGuidelineIdx]) {
            return;
        }
        removeVerticalGuideline(m_selectedGuidelineIdx);
        return;
    }
    if (m_currentTool == CanvasTool::NodeEdit) {
        deleteSelectedNode();
    } else if (m_currentTool == CanvasTool::EditBridges) {
        deleteHoveredBridge();
    } else {
        deleteSelected();
    }
}

void Viewport2D::keyPressEvent(QKeyEvent* event) {
    const int key = event->key();
    const Qt::KeyboardModifiers mods = event->modifiers();
    const bool ctrl = (mods & Qt::ControlModifier);
    const bool hasCmdMod = (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != Qt::NoModifier;
    const auto& settings = core::AppSettings::instance();

    if (ctrl && (mods & Qt::ShiftModifier) && key == Qt::Key_Z) {
        redo();
        event->accept();
        return;
    }
    if (key == Qt::Key_Escape) {
        handleEscape();
        event->accept();
        return;
    }
    if (key == Qt::Key_Delete && !hasCmdMod) {
        handleDeleteAction();
        event->accept();
        return;
    }

    if (m_currentTool == CanvasTool::NodeEdit) {
        if (settings.matchesShortcutId(QStringLiteral("node.smooth"), key, mods)) {
            smoothSelectedNode();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.cusp"), key, mods)) {
            cuspSelectedNode();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.symmetric"), key, mods)) {
            symmetricSelectedNode();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.line"), key, mods)) {
            convertSelectedSpanToLine();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.arc"), key, mods)) {
            convertSelectedSpanToArc();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.bezier"), key, mods)) {
            convertSelectedSpanToBezier();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.insert"), key, mods)) {
            insertNodeAtCursor();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.startPoint"), key, mods)) {
            setStartPointAtCursor();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.cut"), key, mods)) {
            cutVectorAtCursor();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.removeSpan"), key, mods)) {
            removeSpanAtCursor();
            event->accept();
            return;
        }
        if (settings.matchesShortcutId(QStringLiteral("node.delete"), key, mods)) {
            handleDeleteAction();
            event->accept();
            return;
        }
    } else if (m_currentTool == CanvasTool::EditBridges && !hasCmdMod) {
        if (key == Qt::Key_I) {
            insertBridgeAtCursor();
            event->accept();
            return;
        }
        if (key == Qt::Key_D) {
            handleDeleteAction();
            event->accept();
            return;
        }
    } else if (!hasCmdMod) {
        if (key == Qt::Key_C &&
            (m_currentTool == CanvasTool::DrawLine || m_currentTool == CanvasTool::DrawBezier) &&
            m_isDrawing) {
            finishCurrentPolyline(true);
            event->accept();
            return;
        }
        if (key == Qt::Key_D) {
            handleDeleteAction();
            event->accept();
            return;
        }
    }

    if ((key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) && !ctrl) {
        if (hasActiveDraftShape()) {
            commitDraftShape();
            event->accept();
            return;
        }
        if ((m_currentTool == CanvasTool::DrawLine || m_currentTool == CanvasTool::DrawBezier) && m_isDrawing) {
            finishCurrentPolyline(false);
        }
    } else if (key == Qt::Key_Backspace) {
        if ((m_currentTool == CanvasTool::DrawLine || m_currentTool == CanvasTool::DrawBezier) && m_isDrawing) {
            undoLastPolylinePoint();
        }
    }

    double nudgeStep = 1.0;
    if (m_nudgeMode == core::NudgeMode::FixedMm) {
        nudgeStep = m_nudgeStepMm;
        if (event->modifiers() & Qt::ShiftModifier) nudgeStep = m_nudgeCoarseStepMm;
        else if (event->modifiers() & (Qt::AltModifier | Qt::ControlModifier)) nudgeStep = m_nudgeFineStepMm;
    } else {
        nudgeStep = 1.0 / m_zoomScale;
        if (event->modifiers() & Qt::ShiftModifier) nudgeStep *= 10.0;
        else if (event->modifiers() & (Qt::AltModifier | Qt::ControlModifier)) nudgeStep *= 0.1;
    }

    double nudgeDx = 0.0, nudgeDy = 0.0;
    if (event->key() == Qt::Key_Left)       nudgeDx = -nudgeStep;
    else if (event->key() == Qt::Key_Right) nudgeDx = nudgeStep;
    else if (event->key() == Qt::Key_Up)    nudgeDy = nudgeStep;
    else if (event->key() == Qt::Key_Down)  nudgeDy = -nudgeStep;

    if (nudgeDx != 0.0 || nudgeDy != 0.0) {
        nudgeSelected(nudgeDx, nudgeDy);
        event->accept();
        return;
    }
}

void Viewport2D::contextMenuEvent(QContextMenuEvent* event) {
    const int hGuideHit = hitHGuideline(event->pos());
    const int vGuideHit = hitVGuideline(event->pos());
    if (hGuideHit >= 0 || vGuideHit >= 0) {
        const bool isH = (hGuideHit >= 0);
        const size_t gIdx = static_cast<size_t>(isH ? hGuideHit : vGuideHit);
        const bool isLocked = isH ? (gIdx < m_hGuidelinesLocked.size() && m_hGuidelinesLocked[gIdx])
                                  : (gIdx < m_vGuidelinesLocked.size() && m_vGuidelinesLocked[gIdx]);
        const double curCoord = isH ? m_hGuidelines[gIdx] : m_vGuidelines[gIdx];

        QMenu guideMenu(this);
        guideMenu.setStyleSheet(contextMenuStyleSheet(m_isLight));

        auto* actLock = guideMenu.addAction(isLocked ? tr("Unlock Guideline") : tr("Lock Guideline"));
        auto* actPos = guideMenu.addAction(tr("Set Position..."));
        guideMenu.addSeparator();
        auto* actDel = guideMenu.addAction(tr("Delete Guideline"));
        actDel->setEnabled(!isLocked);

        connect(actLock, &QAction::triggered, this, [this, isH, gIdx, isLocked] {
            setGuidelineLocked(isH ? Qt::Horizontal : Qt::Vertical, gIdx, !isLocked);
        });

        connect(actPos, &QAction::triggered, this, [this, isH, gIdx, curCoord] {
            bool ok = false;
            const QString label = isH ? tr("Horizontal Guideline Y (mm):") : tr("Vertical Guideline X (mm):");
            const double newCoord = QInputDialog::getDouble(
                this, tr("Guideline Position"), label, curCoord, -100000.0, 100000.0, 3, &ok
            );
            if (ok) {
                pushUndoState();
                if (isH) {
                    if (gIdx < m_hGuidelines.size()) m_hGuidelines[gIdx] = newCoord;
                } else {
                    if (gIdx < m_vGuidelines.size()) m_vGuidelines[gIdx] = newCoord;
                }
                emit guidelinesChanged(m_hGuidelines, m_vGuidelines, m_hGuidelinesLocked, m_vGuidelinesLocked);
                update();
            }
        });

        connect(actDel, &QAction::triggered, this, [this, isH, gIdx] {
            if (isH) removeHorizontalGuideline(gIdx);
            else removeVerticalGuideline(gIdx);
        });

        guideMenu.exec(event->globalPos());
        event->accept();
        return;
    }

    if (m_currentTool == CanvasTool::NodeEdit) {
        const bool hasSelection = !selectedVectorRefs().empty();
        QMenu menu(this);
        menu.setStyleSheet(contextMenuStyleSheet(m_isLight));
        if (hasSelection) {
            menu.addAction(
                QIcon(QStringLiteral(":/icons/icons/vectors/vector-reverse.svg")),
                tr("Reverse Vector Direction"),
                core::AppSettings::instance().resolvedShortcut(QStringLiteral("vec.reverse")),
                this,
                &Viewport2D::reverseSelectedVectors);
            menu.addSeparator();
        }
        menu.addAction(tr("Exit Node Editing (Esc)"), this, [this]() {
            setCanvasTool(CanvasTool::Select);
        });
        menu.exec(event->globalPos());
        event->accept();
        return;
    }

    if (m_currentTool != CanvasTool::Select) {
        if (hasActiveDraftShape()) {
            commitDraftShape();
        }
        event->accept();
        return;
    }

    const core::Point2D rawWorldPos = screenToWorld(event->pos());
    int hitLayer = -1;
    const int hitPolyIdx = findPolylineNear(rawWorldPos, -1.0, &hitLayer);

    // If clicked on an unselected vector, select it (or its entire group if groupId > 0)
    if (hitPolyIdx >= 0 && hitLayer >= 0) {
        const size_t hLayer = static_cast<size_t>(hitLayer);
        if (!isVectorSelected(hLayer, static_cast<size_t>(hitPolyIdx))) {
            m_multiSelectedPolys.clear();
            m_selectedPolylineIndices.clear();
            if (hLayer != m_activeLayerIndex) {
                m_activeLayerIndex = hLayer;
                emit activeLayerChanged(m_activeLayerIndex);
            }
            m_selectedLayerIndex = hitLayer;
            const auto& hitPoly = m_layers[hLayer].polylines[hitPolyIdx];
            if (hitPoly.groupId() > 0) {
                for (size_t i = 0; i < m_layers[hLayer].polylines.size(); ++i) {
                    if (m_layers[hLayer].polylines[i].groupId() == hitPoly.groupId()) {
                        m_selectedPolylineIndices.push_back(static_cast<int>(i));
                    }
                }
            } else {
                m_selectedPolylineIndices = {hitPolyIdx};
            }
            m_selectedPolylineIndex = m_selectedPolylineIndices.empty() ? -1 : m_selectedPolylineIndices.front();

            core::BoundingBox2D totalBbox;
            size_t totalNodes = 0;
            double totalLen = 0.0;
            for (int idx : m_selectedPolylineIndices) {
                const auto& poly = m_layers[hLayer].polylines[idx];
                totalBbox.expandToInclude(poly.boundingBox());
                totalNodes += poly.pointCount();
                totalLen += poly.totalLength();
            }
            const bool isClosed = (m_selectedPolylineIndices.size() == 1) ? hitPoly.isClosed() : false;
            emit selectionChanged(totalBbox, totalNodes, totalLen, isClosed);
            update();
        }
    }

    QMenu menu(this);
    menu.setStyleSheet(contextMenuStyleSheet(m_isLight));

    const bool hasSelection = !selectedVectorRefs().empty();

    if (hasSelection) {
        // Submenu: Move to Layer ▶
        auto* moveMenu = menu.addMenu(tr("Move to Layer"));
        for (size_t i = 0; i < m_layers.size(); ++i) {
            auto* act = moveMenu->addAction(QString::fromStdString(m_layers[i].name), this, [this, i]() {
                moveToLayer(i);
            });
            if (i == m_activeLayerIndex) {
                act->setCheckable(true);
                act->setChecked(true);
            }
        }
        moveMenu->addSeparator();
        moveMenu->addAction(tr("+ New Layer..."), this, [this]() {
            bool ok = false;
            const QString name = QInputDialog::getText(this, tr("New Layer"),
                tr("Layer Name:"), QLineEdit::Normal,
                tr("Layer %1").arg(m_layers.size() + 1), &ok);
            if (ok && !name.trimmed().isEmpty()) {
                createLayerAndMoveSelected(name.trimmed());
            }
        });

        // Submenu: Copy to Layer ▶
        auto* copyMenu = menu.addMenu(tr("Copy to Layer"));
        for (size_t i = 0; i < m_layers.size(); ++i) {
            auto* act = copyMenu->addAction(QString::fromStdString(m_layers[i].name), this, [this, i]() {
                copyToLayer(i);
            });
            if (i == m_activeLayerIndex) {
                act->setCheckable(true);
                act->setChecked(true);
            }
        }
        copyMenu->addSeparator();
        copyMenu->addAction(tr("+ New Layer..."), this, [this]() {
            bool ok = false;
            const QString name = QInputDialog::getText(this, tr("New Layer"),
                tr("Layer Name:"), QLineEdit::Normal,
                tr("Layer %1").arg(m_layers.size() + 1), &ok);
            if (ok && !name.trimmed().isEmpty()) {
                createLayerAndCopySelected(name.trimmed());
            }
        });

        menu.addSeparator();

        const auto& scSettings = core::AppSettings::instance();
        menu.addAction(tr("Cut"), scSettings.resolvedShortcut(QStringLiteral("edit.cut")), this, &Viewport2D::cutSelected);
        menu.addAction(tr("Copy"), scSettings.resolvedShortcut(QStringLiteral("edit.copy")), this, &Viewport2D::copySelected);
    }

    auto* actPaste = menu.addAction(tr("Paste"), core::AppSettings::instance().resolvedShortcut(QStringLiteral("edit.paste")), this, &Viewport2D::paste);
    actPaste->setEnabled(!m_clipboardPolylines.empty());

    if (hasSelection) {
        const auto& scSettings = core::AppSettings::instance();
        menu.addAction(tr("Delete Selected"), scSettings.resolvedShortcut(QStringLiteral("edit.delete")), this, &Viewport2D::deleteSelected);

        menu.addSeparator();

        menu.addAction(tr("Group Vectors"), scSettings.resolvedShortcut(QStringLiteral("edit.group")), this, &Viewport2D::groupSelected);
        menu.addAction(tr("Ungroup Vectors"), scSettings.resolvedShortcut(QStringLiteral("edit.ungroup")), this, &Viewport2D::ungroupSelected);

        menu.addSeparator();

        menu.addAction(tr("Transform Vectors"), scSettings.resolvedShortcut(QStringLiteral("vec.transform")), this, [this]() {
            setCanvasTool(CanvasTool::Transform);
        });
        menu.addAction(tr("Node Editing"), scSettings.resolvedShortcut(QStringLiteral("vec.nodeEdit")), this, [this]() {
            setCanvasTool(CanvasTool::NodeEdit);
        });
        menu.addAction(
            QIcon(QStringLiteral(":/icons/icons/vectors/vector-reverse.svg")),
            tr("Reverse Vector Direction"),
            scSettings.resolvedShortcut(QStringLiteral("vec.reverse")),
            this,
            &Viewport2D::reverseSelectedVectors);
    }

    menu.addSeparator();
    menu.addAction(tr("Vector Doctor (Diagnostics)..."), this, [this]() {
        emit vectorDoctorRequested();
    });

    menu.exec(event->globalPos());
}

void Viewport2D::leaveEvent(QEvent* event) {
    if (m_hasTrimPreview) {
        m_hasTrimPreview = false;
        m_trimPreviewPiece.clear();
        update();
    }
    QWidget::leaveEvent(event);
}

void Viewport2D::drawFilletHover(QPainter& painter) {
    if (m_extendFirstPolyIdx >= 0 && !m_layers.empty()) {
        const size_t eLayer = (m_extendFirstLayerIdx >= 0 && static_cast<size_t>(m_extendFirstLayerIdx) < m_layers.size())
                                ? static_cast<size_t>(m_extendFirstLayerIdx) : m_activeLayerIndex;
        if (eLayer < m_layers.size()) {
            const auto& polys = m_layers[eLayer].polylines;
            if (static_cast<size_t>(m_extendFirstPolyIdx) < polys.size()) {
                const auto& p1 = polys[m_extendFirstPolyIdx];
                if (m_extendFirstNodeIdx >= 0 && static_cast<size_t>(m_extendFirstNodeIdx) < p1.pointCount()) {
                    const QPointF firstPt = worldToScreen(p1.pointAt(m_extendFirstNodeIdx));
                    painter.setPen(QPen(QColor(0, 255, 128), 2.5));
                    painter.setBrush(QColor(0, 255, 128, 120));
                    painter.drawEllipse(firstPt, 10.0, 10.0);
                }
            }
        }
    }

    if (m_hoverFilletPolyIdx < 0 || m_layers.empty()) return;
    const size_t hLayer = (m_hoverFilletLayerIdx >= 0 && static_cast<size_t>(m_hoverFilletLayerIdx) < m_layers.size())
                            ? static_cast<size_t>(m_hoverFilletLayerIdx) : m_activeLayerIndex;
    if (hLayer >= m_layers.size()) return;
    const auto& polys = m_layers[hLayer].polylines;
    if (static_cast<size_t>(m_hoverFilletPolyIdx) >= polys.size()) return;
    const auto& poly = polys[m_hoverFilletPolyIdx];
    if (m_hoverFilletNodeIdx < 0 || static_cast<size_t>(m_hoverFilletNodeIdx) >= poly.pointCount()) return;

    const QPointF screenPt = worldToScreen(poly.pointAt(m_hoverFilletNodeIdx));
    painter.setPen(QPen(QColor(255, 170, 0), 2.5));
    painter.setBrush(QColor(255, 170, 0, 90));

    const size_t n = poly.pointCount();
    const size_t prevIdx = (m_hoverFilletNodeIdx + n - 1) % n;
    const size_t nextIdx = (m_hoverFilletNodeIdx + 1) % n;
    const core::Point2D pPrev = poly.pointAt(prevIdx);
    const core::Point2D M     = poly.pointAt(m_hoverFilletNodeIdx);
    const core::Point2D pNext = poly.pointAt(nextIdx);
    const core::Point2D vIn   = M - pPrev;
    const core::Point2D vOut  = pNext - M;
    const double lIn = vIn.length();
    const double lOut = vOut.length();

    if (m_filletType == core::FilletType::ExtendCorner) {
        // Mode 5: Extend/Trim to sharp corner
        QPolygonF diamond;
        diamond << screenPt + QPointF(0, -9)
                << screenPt + QPointF(9, 0)
                << screenPt + QPointF(0, 9)
                << screenPt + QPointF(-9, 0);
        painter.drawPolygon(diamond);

        if (lIn > 1e-4 && lOut > 1e-4) {
            const core::Point2D dIn = vIn / lIn;
            const core::Point2D dOut = vOut / lOut;
            const double cross = dIn.x * dOut.y - dIn.y * dOut.x;
            if (std::abs(cross) > 1e-4) {
                const double t1 = ((pNext.x - pPrev.x) * dOut.y - (pNext.y - pPrev.y) * dOut.x) / cross;
                const core::Point2D pSharp = pPrev + dIn * t1;
                const QPointF sSharp = worldToScreen(pSharp);

                painter.save();
                painter.setPen(QPen(QColor(255, 170, 0, 220), 1.5, Qt::DashLine));
                painter.drawLine(worldToScreen(pPrev), sSharp);
                painter.drawLine(worldToScreen(pNext), sSharp);
                painter.setBrush(QColor(255, 200, 0, 180));
                painter.drawEllipse(sSharp, 5.0, 5.0);
                painter.restore();
            }
        }
    } else {
        painter.drawEllipse(screenPt, 8.0, 8.0);

        // Indicator cross
        painter.setPen(QPen(QColor(255, 255, 255, 200), 1.2));
        painter.drawLine(screenPt + QPointF(-4, 0), screenPt + QPointF(4, 0));
        painter.drawLine(screenPt + QPointF(0, -4), screenPt + QPointF(0, 4));

        if (m_filletRadius > 1e-4 && lIn > 1e-4 && lOut > 1e-4) {
            const core::Point2D dIn = vIn / lIn;
            const core::Point2D dOut = vOut / lOut;
            const double cross = dIn.x * dOut.y - dIn.y * dOut.x;
            const double dot = std::clamp(dIn.x * dOut.x + dIn.y * dOut.y, -1.0, 1.0);

            if (std::abs(cross) > 1e-4 && std::abs(dot) < 0.9999) {
                const double theta = std::acos(dot);

                if (m_filletType == core::FilletType::Round) {
                    // Mode 1: Standard Tangent Fillet Arc Preview
                    const double T = m_filletRadius * std::tan(theta * 0.5);
                    if (T < lIn && T < lOut) {
                        const core::Point2D pStart = M - dIn * T;
                        const core::Point2D pEnd   = M + dOut * T;
                        const double b = (cross > 0.0 ? 1.0 : -1.0) * std::tan(theta * 0.25);
                        core::Point2D center;
                        double radius = 0.0, startAngle = 0.0, sweep = 0.0;
                        if (core::Polyline::arcFromBulge(pStart, pEnd, b, center, radius, startAngle, sweep)) {
                            painter.save();
                            painter.setPen(QPen(QColor(255, 170, 0, 220), 2.0, Qt::DashLine));
                            constexpr int nSteps = 24;
                            QPointF prevScreen = worldToScreen(pStart);
                            for (int s = 1; s <= nSteps; ++s) {
                                const double t = static_cast<double>(s) / static_cast<double>(nSteps);
                                const double ang = startAngle + t * sweep;
                                const QPointF curScreen = worldToScreen(core::Point2D(center.x + radius * std::cos(ang), center.y + radius * std::sin(ang)));
                                painter.drawLine(prevScreen, curScreen);
                                prevScreen = curScreen;
                            }
                            painter.restore();
                        }
                    }
                } else if (m_filletType == core::FilletType::DogBone) {
                    // Mode 2: Dog Bone CNC Relief Preview
                    const core::Point2D u = dIn - dOut;
                    const double uLen = u.length();
                    if (uLen > 1e-4) {
                        const core::Point2D uBisect = u / uLen;
                        const core::Point2D center = M - uBisect * m_filletRadius;
                        const QPointF centerScreen = worldToScreen(center);
                        const double rScreen = m_filletRadius * m_zoomScale;
                        if (rScreen > 1.0) {
                            painter.save();
                            painter.setPen(QPen(QColor(255, 170, 0, 200), 1.5, Qt::DashLine));
                            painter.setBrush(QColor(255, 170, 0, 35));
                            painter.drawEllipse(centerScreen, rScreen, rScreen);
                            painter.restore();
                        }
                    }
                } else if (m_filletType == core::FilletType::TBone) {
                    // Mode 3: T-Bone CNC Relief Preview
                    auto distToSeg = [](const core::Point2D& p, const core::Point2D& a, const core::Point2D& b) -> double {
                        core::Point2D ab(b.x - a.x, b.y - a.y);
                        double lenSq = ab.dot(ab);
                        if (lenSq < 1e-9) return p.distanceTo(a);
                        double t = std::clamp(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / lenSq, 0.0, 1.0);
                        core::Point2D proj(a.x + ab.x * t, a.y + ab.y * t);
                        return p.distanceTo(proj);
                    };

                    const double dDistIn = distToSeg(m_currentWorldPos, pPrev, M);
                    const double dDistOut = distToSeg(m_currentWorldPos, M, pNext);
                    const bool onOutgoing = (dDistOut <= dDistIn);

                    core::Point2D center;
                    if (onOutgoing) {
                        const core::Point2D centerBase = M + dOut * m_filletRadius;
                        const core::Point2D nOut = (cross > 0.0) ? core::Point2D(dOut.y, -dOut.x) : core::Point2D(-dOut.y, dOut.x);
                        center = centerBase + nOut * m_filletRadius;
                    } else {
                        const core::Point2D centerBase = M - dIn * m_filletRadius;
                        const core::Point2D nIn = (cross > 0.0) ? core::Point2D(-dIn.y, dIn.x) : core::Point2D(dIn.y, -dIn.x);
                        center = centerBase + nIn * m_filletRadius;
                    }

                    const QPointF centerScreen = worldToScreen(center);
                    const double rScreen = m_filletRadius * m_zoomScale;
                    if (rScreen > 1.0) {
                        painter.save();
                        painter.setPen(QPen(QColor(255, 170, 0, 200), 1.5, Qt::DashLine));
                        painter.setBrush(QColor(255, 170, 0, 35));
                        painter.drawEllipse(centerScreen, rScreen, rScreen);
                        painter.restore();
                    }
                } else if (m_filletType == core::FilletType::External) {
                    // Mode 4: External Arc Convex Fillet Preview
                    const double T = m_filletRadius * std::tan(theta * 0.5);
                    if (T < lIn && T < lOut) {
                        const core::Point2D pStart = M - dIn * T;
                        const core::Point2D pEnd   = M + dOut * T;
                        const double b = (cross > 0.0 ? -1.0 : 1.0) * std::tan(theta * 0.25);
                        core::Point2D center;
                        double radius = 0.0, startAngle = 0.0, sweep = 0.0;
                        if (core::Polyline::arcFromBulge(pStart, pEnd, b, center, radius, startAngle, sweep)) {
                            painter.save();
                            painter.setPen(QPen(QColor(255, 170, 0, 220), 2.0, Qt::DashLine));
                            constexpr int nSteps = 24;
                            QPointF prevScreen = worldToScreen(pStart);
                            for (int s = 1; s <= nSteps; ++s) {
                                const double t = static_cast<double>(s) / static_cast<double>(nSteps);
                                const double ang = startAngle + t * sweep;
                                const QPointF curScreen = worldToScreen(core::Point2D(center.x + radius * std::cos(ang), center.y + radius * std::sin(ang)));
                                painter.drawLine(prevScreen, curScreen);
                                prevScreen = curScreen;
                            }
                            painter.restore();
                        }
                    }
                }
            }
        }
    }
}

bool Viewport2D::applyFilletAtCorner(int polyIdx, int nodeIdx, const core::Point2D& clickPos, int layerIdx) {
    if (polyIdx < 0 || m_layers.empty()) return false;
    const size_t lIdx = (layerIdx >= 0 && static_cast<size_t>(layerIdx) < m_layers.size())
                            ? static_cast<size_t>(layerIdx) : m_activeLayerIndex;
    if (lIdx >= m_layers.size()) return false;
    auto& polys = m_layers[lIdx].polylines;
    if (static_cast<size_t>(polyIdx) >= polys.size()) return false;
    auto& poly = polys[polyIdx];
    if (nodeIdx < 0 || static_cast<size_t>(nodeIdx) >= poly.pointCount()) return false;

    bool tBoneOnOutgoing = true;
    if (m_filletType == core::FilletType::TBone && poly.pointCount() >= 2) {
        const size_t n = poly.pointCount();
        const size_t prevIdx = (nodeIdx + n - 1) % n;
        const size_t nextIdx = (nodeIdx + 1) % n;
        const core::Point2D ptPrev = poly.pointAt(prevIdx);
        const core::Point2D M      = poly.pointAt(nodeIdx);
        const core::Point2D ptNext = poly.pointAt(nextIdx);

        auto distToSeg = [](const core::Point2D& p, const core::Point2D& a, const core::Point2D& b) -> double {
            core::Point2D ab(b.x - a.x, b.y - a.y);
            double lenSq = ab.dot(ab);
            if (lenSq < 1e-9) return p.distanceTo(a);
            double t = std::clamp(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / lenSq, 0.0, 1.0);
            core::Point2D proj(a.x + ab.x * t, a.y + ab.y * t);
            return p.distanceTo(proj);
        };

        const double dIn = distToSeg(clickPos, ptPrev, M);
        const double dOut = distToSeg(clickPos, M, ptNext);
        tBoneOnOutgoing = (dOut <= dIn);
    }

    std::string errorMsg;
    pushUndoState();
    const bool ok = poly.filletCorner(static_cast<size_t>(nodeIdx), m_filletRadius, m_filletType, &errorMsg, tBoneOnOutgoing);
    if (ok) {
        emit vectorsModified();
        QString typeDesc;
        switch (m_filletType) {
            case core::FilletType::Round: typeDesc = tr("Round fillet"); break;
            case core::FilletType::DogBone: typeDesc = tr("Dog-bone relief"); break;
            case core::FilletType::TBone: typeDesc = tr("T-bone relief"); break;
            case core::FilletType::External: typeDesc = tr("External arc"); break;
            case core::FilletType::ExtendCorner: typeDesc = tr("Extended to sharp corner"); break;
        }
        if (m_filletType == core::FilletType::ExtendCorner) {
            emit filletMessage(tr("%1 successfully.").arg(typeDesc), false);
        } else {
            emit filletMessage(tr("%1 applied successfully (R = %2 mm).").arg(typeDesc).arg(m_filletRadius, 0, 'f', 2), false);
        }
        m_hoverFilletLayerIdx = -1;
        m_hoverFilletPolyIdx = -1;
        m_hoverFilletNodeIdx = -1;
        update();
        return true;
    } else {
        if (!m_undoHistory.empty()) {
            m_undoHistory.pop_back();
        }
        emit filletMessage(translatedCoreMessage(errorMsg), true);
        return false;
    }
}

bool Viewport2D::extendOpenLinesToIntersection(int poly1Idx, int node1Idx, int poly2Idx, int node2Idx, int layer1Idx, int layer2Idx) {
    if (m_layers.empty()) return false;
    const size_t l1 = (layer1Idx >= 0 && static_cast<size_t>(layer1Idx) < m_layers.size())
                        ? static_cast<size_t>(layer1Idx) : m_activeLayerIndex;
    const size_t l2 = (layer2Idx >= 0 && static_cast<size_t>(layer2Idx) < m_layers.size())
                        ? static_cast<size_t>(layer2Idx) : m_activeLayerIndex;
    if (l1 >= m_layers.size() || l2 >= m_layers.size()) return false;

    if (poly1Idx < 0 || static_cast<size_t>(poly1Idx) >= m_layers[l1].polylines.size()) return false;
    if (poly2Idx < 0 || static_cast<size_t>(poly2Idx) >= m_layers[l2].polylines.size()) return false;

    auto& p1 = m_layers[l1].polylines[poly1Idx];
    auto& p2 = m_layers[l2].polylines[poly2Idx];
    if (p1.pointCount() < 2 || p2.pointCount() < 2) return false;

    // Ray 1 at node1Idx
    const core::Point2D ptEnd1 = p1.pointAt(node1Idx);
    const core::Point2D ptPrev1 = (node1Idx == 0) ? p1.pointAt(1) : p1.pointAt(p1.pointCount() - 2);
    core::Point2D dir1(ptEnd1.x - ptPrev1.x, ptEnd1.y - ptPrev1.y);
    const double len1 = dir1.length();
    if (len1 < 1e-6) return false;
    dir1 = core::Point2D(dir1.x / len1, dir1.y / len1);

    // Ray 2 at node2Idx
    const core::Point2D ptEnd2 = p2.pointAt(node2Idx);
    const core::Point2D ptPrev2 = (node2Idx == 0) ? p2.pointAt(1) : p2.pointAt(p2.pointCount() - 2);
    core::Point2D dir2(ptEnd2.x - ptPrev2.x, ptEnd2.y - ptPrev2.y);
    const double len2 = dir2.length();
    if (len2 < 1e-6) return false;
    dir2 = core::Point2D(dir2.x / len2, dir2.y / len2);

    const double cross = dir1.x * dir2.y - dir1.y * dir2.x;
    if (std::abs(cross) < 1e-4) {
        emit filletMessage(tr("Lines are parallel or collinear; cannot find intersection."), true);
        return false;
    }

    const double t1 = ((ptEnd2.x - ptEnd1.x) * dir2.y - (ptEnd2.y - ptEnd1.y) * dir2.x) / cross;
    const core::Point2D pInter = ptEnd1 + dir1 * t1;

    pushUndoState();

    if (l1 == l2 && poly1Idx == poly2Idx) {
        // Both endpoints of the same open polyline!
        p1.nodeAt(0).point = pInter;
        p1.nodeAt(p1.pointCount() - 1).point = pInter;
        p1.setClosed(true);
        emit vectorsModified();
        emit filletMessage(tr("Closed polyline at intersection point (%1, %2).").arg(pInter.x, 0, 'f', 2).arg(pInter.y, 0, 'f', 2), false);
        update();
        return true;
    } else {
        // Two separate polylines!
        if (node1Idx == 0) {
            p1.reverse();
        }
        p1.nodeAt(p1.pointCount() - 1).point = pInter;

        if (node2Idx != 0) {
            p2.reverse();
        }
        for (size_t i = 1; i < p2.pointCount(); ++i) {
            p1.addNode(p2.nodeAt(i));
        }

        m_layers[l2].polylines.erase(m_layers[l2].polylines.begin() + poly2Idx);
        clearSelection();

        emit vectorsModified();
        emit filletMessage(tr("Extended and joined lines at intersection point (%1, %2).").arg(pInter.x, 0, 'f', 2).arg(pInter.y, 0, 'f', 2), false);
        update();
        return true;
    }
}

void Viewport2D::applyFilletToAllSelected(double radiusMm, core::FilletType type) {
    if (m_layers.empty()) return;
    const auto refs = selectedVectorRefs();
    if (refs.empty()) {
        emit filletMessage(tr("Please select at least one vector."), true);
        return;
    }

    pushUndoState();
    size_t totalCount = 0;
    for (const auto& ref : refs) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            totalCount += m_layers[ref.layerIndex].polylines[ref.polylineIndex].filletAllCorners(radiusMm, type);
        }
    }
    if (totalCount > 0) {
        emit vectorsModified();
        emit filletMessage(tr("Applied %1 corner modification(s) to selected vector(s).").arg(totalCount), false);
        update();
    } else {
        if (!m_undoHistory.empty()) m_undoHistory.pop_back();
        emit filletMessage(tr("No corners were eligible for the specified corner modification."), true);
    }
}

void Viewport2D::drawMeasureOverlay(QPainter& painter) {
    if (!m_hasMeasurement) return;

    const QPointF pA = worldToScreen(m_measureStart);
    const QPointF pB = worldToScreen(m_measureCurrent);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    const double dx = m_measureCurrent.x - m_measureStart.x;
    const double dy = m_measureCurrent.y - m_measureStart.y;
    const double dist = std::hypot(dx, dy);
    const double angleDeg = std::atan2(dy, dx) * 180.0 / std::numbers::pi;

    // 1. Draw projection lines (delta X and delta Y) if distance is noticeable
    if (std::abs(pA.x() - pB.x()) > 4.0 || std::abs(pA.y() - pB.y()) > 4.0) {
        const QPointF corner(pB.x(), pA.y());
        painter.setPen(QPen(QColor(160, 160, 160, 150), 1.0, Qt::DashLine));
        painter.drawLine(pA, corner);
        painter.drawLine(corner, pB);
    }

    // 2. Draw direct measurement line (subtle dashed medium-gray)
    painter.setPen(QPen(QColor(160, 160, 160), 1.0, Qt::DashLine));
    painter.drawLine(pA, pB);

    // 3. Draw anchor marker at pA
    painter.setPen(QPen(QColor(220, 220, 220), 1.0));
    painter.setBrush(QColor(170, 170, 170));
    painter.drawEllipse(pA, 3.5, 3.5);
    painter.drawLine(pA + QPointF(-5.0, 0.0), pA + QPointF(5.0, 0.0));
    painter.drawLine(pA + QPointF(0.0, -5.0), pA + QPointF(0.0, 5.0));

    // 4. Draw marker at pB
    painter.setBrush(QColor(160, 160, 160));
    painter.drawEllipse(pB, 3.5, 3.5);
    painter.drawLine(pB + QPointF(-5.0, 0.0), pB + QPointF(5.0, 0.0));
    painter.drawLine(pB + QPointF(0.0, -5.0), pB + QPointF(0.0, 5.0));

    // 5. Floating measurement badge
    const QPointF mid = (pA + pB) * 0.5;
    const QString text = tr("L: %1 mm  |  %2°").arg(dist, 0, 'f', 2).arg(angleDeg, 0, 'f', 1);

    QFont font(QStringLiteral("sans-serif"), 9, QFont::Bold);
    painter.setFont(font);
    QFontMetrics fm(font);
    const int textW = fm.horizontalAdvance(text);
    const int textH = fm.height();
    const QRectF badgeRect(mid.x() - (textW / 2.0) - 8.0, mid.y() - textH - 10.0, textW + 16.0, textH + 6.0);

    painter.setPen(QPen(QColor(150, 150, 150), 1.0));
    painter.setBrush(QColor(30, 30, 30, 230));
    painter.drawRoundedRect(badgeRect, 3.0, 3.0);

    painter.setPen(QColor(240, 240, 240));
    painter.drawText(badgeRect, Qt::AlignCenter, text);

    painter.restore();
}

void Viewport2D::drawVectorDoctorMarkers(QPainter& painter) {
    if (!m_showVectorDoctorMarkers) return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);

    // 1. Open endpoints (Thin wireframe rings with dashed gap)
    painter.setPen(QPen(QColor(255, 61, 0), 1.5));
    for (const auto& open : m_vectorDoctorReport.openEndpoints) {
        const QPointF ptStart = worldToScreen(open.startPoint);
        const QPointF ptEnd = worldToScreen(open.endPoint);

        painter.drawEllipse(ptStart, 5.0, 5.0);
        painter.drawEllipse(ptEnd, 5.0, 5.0);

        if (open.gapDistance > 0.001) {
            painter.save();
            painter.setPen(QPen(QColor(255, 61, 0, 180), 1.2, Qt::DashLine));
            painter.drawLine(ptStart, ptEnd);
            painter.restore();
        }
    }

    // 2. Duplicate nodes (Thin wireframe square)
    painter.setPen(QPen(QColor(255, 179, 0), 1.5));
    for (const auto& dup : m_vectorDoctorReport.duplicateNodes) {
        const QPointF pt = worldToScreen(dup.location);
        painter.drawRect(QRectF(pt.x() - 4.5, pt.y() - 4.5, 9.0, 9.0));
    }

    // 3. Self-intersections (CAD/CAM standard: thin vibrant circular wireframe line in lime #00ff00, no fill)
    painter.setPen(QPen(QColor(0, 255, 0), 1.5));
    for (const auto& inter : m_vectorDoctorReport.selfIntersections) {
        const QPointF pt = worldToScreen(inter.location);
        painter.drawEllipse(pt, 8.0, 8.0);
    }

    // 4. Duplicate coincident vectors (Thin vibrant cyan concentric wireframe circles)
    painter.setPen(QPen(QColor(0, 229, 255), 1.5));
    for (const auto& dupVec : m_vectorDoctorReport.duplicateVectors) {
        const QPointF pt = worldToScreen(dupVec.representativePoint);
        painter.drawEllipse(pt, 9.0, 9.0);
        painter.drawEllipse(pt, 4.5, 4.5);
    }

    painter.restore();
}

void Viewport2D::drawBridges(QPainter& painter) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    const bool isEditBridgesMode = (m_currentTool == CanvasTool::EditBridges);

    // 1. Draw all bridges on visible layers
    for (size_t l = 0; l < m_layers.size(); ++l) {
        const auto& layer = m_layers[l];
        if (!layer.visible) continue;

        for (size_t p = 0; p < layer.polylines.size(); ++p) {
            const auto& poly = layer.polylines[p];
            const auto& bridges = poly.bridges();
            if (bridges.empty()) continue;

            for (size_t b = 0; b < bridges.size(); ++b) {
                const auto& br = bridges[b];
                const bool isHovered = (m_hoverBridgeLayer == static_cast<int>(l) &&
                                        m_hoverBridgePoly == static_cast<int>(p) &&
                                        m_hoverBridgeIdx == static_cast<int>(b));

                auto tangent = geometry::BridgeEngine::tangentAtPoint(poly, br.position);
                const double halfL = br.length * 0.5;
                const core::Point2D ptStart = br.position - tangent * halfL;
                const core::Point2D ptEnd = br.position + tangent * halfL;

                const QPointF scCenter = worldToScreen(br.position);
                const QPointF scStart = worldToScreen(ptStart);
                const QPointF scEnd = worldToScreen(ptEnd);

                // Draw span bar
                QPen spanPen(isHovered ? QColor(255, 61, 0) : (br.is3D ? QColor(0, 229, 255) : QColor(255, 170, 0)),
                             isHovered ? 5.0 : 3.5, Qt::SolidLine, Qt::RoundCap);
                painter.setPen(spanPen);
                painter.drawLine(scStart, scEnd);

                // Draw flange ticks at ends (perpendicular to tangent)
                QPointF dir = scEnd - scStart;
                double len = std::hypot(dir.x(), dir.y());
                if (len > 1e-4) {
                    QPointF norm(-dir.y() / len * 5.0, dir.x() / len * 5.0);
                    painter.drawLine(scStart - norm, scStart + norm);
                    painter.drawLine(scEnd - norm, scEnd + norm);
                }

                // Draw center grip point
                const double centerRadius = isHovered ? 6.0 : 4.5;
                painter.setPen(QPen(QColor(33, 33, 33), 1.5));
                painter.setBrush(isHovered ? QColor(255, 235, 59) : (br.is3D ? QColor(0, 229, 255) : QColor(255, 170, 0)));
                painter.drawEllipse(scCenter, centerRadius, centerRadius);

                // Draw handles and badge if in EditBridges mode or hovered
                if (isEditBridgesMode || isHovered) {
                    const double handleRadius = 3.5;
                    const bool hoverStart = isHovered && (m_hoverBridgeDragMode == BridgeDragMode::ResizeStart);
                    const bool hoverEnd = isHovered && (m_hoverBridgeDragMode == BridgeDragMode::ResizeEnd);

                    painter.setPen(QPen(hoverStart ? QColor(255, 23, 68) : QColor(33, 33, 33), 1.0));
                    painter.setBrush(hoverStart ? QColor(255, 23, 68) : QColor(255, 255, 255));
                    painter.drawEllipse(scStart, hoverStart ? 5.0 : handleRadius, hoverStart ? 5.0 : handleRadius);

                    painter.setPen(QPen(hoverEnd ? QColor(255, 23, 68) : QColor(33, 33, 33), 1.0));
                    painter.setBrush(hoverEnd ? QColor(255, 23, 68) : QColor(255, 255, 255));
                    painter.drawEllipse(scEnd, hoverEnd ? 5.0 : handleRadius, hoverEnd ? 5.0 : handleRadius);

                    QString badge = QStringLiteral("%1 %2mm").arg(br.is3D ? QStringLiteral("3D") : QStringLiteral("2D"))
                                                            .arg(br.length, 0, 'f', 1);
                    painter.setFont(QFont(QStringLiteral("Segoe UI"), 8, QFont::Bold));
                    painter.setPen(QColor(255, 255, 255));
                    painter.drawText(scCenter + QPointF(8, -8), badge);
                }
            }
        }
    }

    // 2. Ghost preview in EditBridges mode
    if (isEditBridgesMode && m_hoverBridgeIdx < 0 && !m_layers.empty()) {
        int hitLayer = -1;
        int hitPoly = findPolylineNear(m_currentWorldPos, 12.0, &hitLayer);
        if (hitPoly >= 0 && hitLayer >= 0 && static_cast<size_t>(hitLayer) < m_layers.size()) {
            const auto& poly = m_layers[hitLayer].polylines[hitPoly];
            if (poly.pointCount() >= 2) {
                core::Point2D proj = geometry::BridgeEngine::projectOntoPolyline(poly, m_currentWorldPos);
                auto tangent = geometry::BridgeEngine::tangentAtPoint(poly, proj);
                const double halfL = m_bridgeDefaultLength * 0.5;
                const core::Point2D ptStart = proj - tangent * halfL;
                const core::Point2D ptEnd = proj + tangent * halfL;

                const QPointF scCenter = worldToScreen(proj);
                const QPointF scStart = worldToScreen(ptStart);
                const QPointF scEnd = worldToScreen(ptEnd);

                QPen ghostPen(QColor(0, 229, 255, 180), 3.0, Qt::DashLine, Qt::RoundCap);
                painter.setPen(ghostPen);
                painter.drawLine(scStart, scEnd);

                painter.setPen(QPen(QColor(255, 255, 255, 220), 1.0));
                painter.setBrush(QColor(0, 229, 255, 150));
                painter.drawEllipse(scCenter, 4.0, 4.0);

                painter.setFont(QFont(QStringLiteral("Segoe UI"), 8));
                painter.setPen(QColor(255, 255, 255, 200));
                painter.drawText(scCenter + QPointF(8, -8), tr("Click to add bridge (%1mm)").arg(m_bridgeDefaultLength, 0, 'f', 1));
            }
        }
    }

    painter.restore();
}

bool Viewport2D::hitTestBridge(const core::Point2D& mouseWorld, int& outLayer, int& outPoly, int& outBridge, BridgeDragMode& outMode, double tolPx) const {
    if (!m_showBridges && m_currentTool != CanvasTool::EditBridges) return false;
    const double effTolPx = (tolPx > 0.0) ? tolPx : static_cast<double>(m_snapTolerancePx);
    const double tolWorld = effTolPx / std::max(m_zoomScale, 1e-4);
    const double tolWorldSq = tolWorld * tolWorld;

    auto checkPoly = [&](size_t l, size_t p, const core::Polyline& poly) -> bool {
        const auto& bridges = poly.bridges();
        for (size_t i = 0; i < bridges.size(); ++i) {
            const auto& b = bridges[i];
            if (mouseWorld.distanceToSq(b.position) <= tolWorldSq) {
                outLayer = static_cast<int>(l);
                outPoly = static_cast<int>(p);
                outBridge = static_cast<int>(i);
                outMode = BridgeDragMode::MoveCenter;
                return true;
            }
            auto T = geometry::BridgeEngine::tangentAtPoint(poly, b.position);
            double halfL = b.length * 0.5;
            core::Point2D pStart = b.position - T * halfL;
            core::Point2D pEnd = b.position + T * halfL;

            if (mouseWorld.distanceToSq(pStart) <= tolWorldSq) {
                outLayer = static_cast<int>(l);
                outPoly = static_cast<int>(p);
                outBridge = static_cast<int>(i);
                outMode = BridgeDragMode::ResizeStart;
                return true;
            }
            if (mouseWorld.distanceToSq(pEnd) <= tolWorldSq) {
                outLayer = static_cast<int>(l);
                outPoly = static_cast<int>(p);
                outBridge = static_cast<int>(i);
                outMode = BridgeDragMode::ResizeEnd;
                return true;
            }
            double segLenSq = pStart.distanceToSq(pEnd);
            if (segLenSq > 1e-8) {
                double t = ((mouseWorld.x - pStart.x) * (pEnd.x - pStart.x) + (mouseWorld.y - pStart.y) * (pEnd.y - pStart.y)) / segLenSq;
                if (t >= 0.0 && t <= 1.0) {
                    core::Point2D proj(pStart.x + t * (pEnd.x - pStart.x), pStart.y + t * (pEnd.y - pStart.y));
                    if (mouseWorld.distanceToSq(proj) <= tolWorldSq) {
                        outLayer = static_cast<int>(l);
                        outPoly = static_cast<int>(p);
                        outBridge = static_cast<int>(i);
                        outMode = BridgeDragMode::MoveCenter;
                        return true;
                    }
                }
            }
        }
        return false;
    };

    if (m_activeLayerIndex < m_layers.size()) {
        const auto& activeLayer = m_layers[m_activeLayerIndex];
        if (activeLayer.visible && !activeLayer.locked) {
            for (int idx : m_selectedPolylineIndices) {
                if (idx >= 0 && static_cast<size_t>(idx) < activeLayer.polylines.size()) {
                    if (checkPoly(m_activeLayerIndex, static_cast<size_t>(idx), activeLayer.polylines[idx])) {
                        return true;
                    }
                }
            }
        }
    }

    for (size_t l = 0; l < m_layers.size(); ++l) {
        const auto& layer = m_layers[l];
        if (!layer.visible || layer.locked) continue;
        for (size_t p = 0; p < layer.polylines.size(); ++p) {
            if (checkPoly(l, p, layer.polylines[p])) {
                return true;
            }
        }
    }
    return false;
}

void Viewport2D::autoAddBridgesToSelected(const geometry::BridgeParams& params) {
    if (m_layers.empty()) return;
    pushUndoState();
    bool modified = false;

    auto applyToPoly = [&](core::Polyline& poly) {
        geometry::BridgeEngine::autoAddBridges(poly, params);
        modified = true;
    };

    if (!m_selectedPolylineIndices.empty()) {
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                applyToPoly(currentLayer().polylines[idx]);
            }
        }
    }
    for (const auto& ref : m_multiSelectedPolys) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            applyToPoly(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }
    if (!modified) {
        for (auto& poly : currentLayer().polylines) {
            applyToPoly(poly);
        }
    }

    if (modified) {
        emit vectorsModified();
        update();
    }
}

void Viewport2D::updateBridgesOnSelected(double lengthMm, double thicknessMm, bool is3D) {
    if (m_layers.empty()) return;
    pushUndoState();
    bool modified = false;

    auto updatePoly = [&](core::Polyline& poly) {
        geometry::BridgeEngine::updateAllBridges(poly, lengthMm, thicknessMm, is3D);
        modified = true;
    };

    if (!m_selectedPolylineIndices.empty()) {
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                updatePoly(currentLayer().polylines[idx]);
            }
        }
    }
    for (const auto& ref : m_multiSelectedPolys) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            updatePoly(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }
    if (!modified) {
        for (auto& poly : currentLayer().polylines) {
            updatePoly(poly);
        }
    }

    if (modified) {
        emit vectorsModified();
        update();
    }
}

void Viewport2D::removeAllBridgesOnSelected() {
    if (m_layers.empty()) return;
    pushUndoState();
    bool modified = false;

    auto clearPoly = [&](core::Polyline& poly) {
        geometry::BridgeEngine::removeAllBridges(poly);
        modified = true;
    };

    if (!m_selectedPolylineIndices.empty()) {
        for (int idx : m_selectedPolylineIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < currentLayer().polylines.size()) {
                clearPoly(currentLayer().polylines[idx]);
            }
        }
    }
    for (const auto& ref : m_multiSelectedPolys) {
        if (ref.layerIndex < m_layers.size() && ref.polylineIndex < m_layers[ref.layerIndex].polylines.size()) {
            clearPoly(m_layers[ref.layerIndex].polylines[ref.polylineIndex]);
        }
    }
    if (!modified) {
        for (auto& poly : currentLayer().polylines) {
            clearPoly(poly);
        }
    }

    if (modified) {
        m_hoverBridgeIdx = -1;
        emit vectorsModified();
        update();
    }
}

void Viewport2D::insertBridgeAtCursor() {
    if (m_layers.empty()) return;
    int hitLayer = -1;
    int hitPoly = findPolylineNear(m_currentWorldPos, 12.0, &hitLayer);
    if (hitPoly >= 0 && hitLayer >= 0 && static_cast<size_t>(hitLayer) < m_layers.size()) {
        pushUndoState();
        auto& poly = m_layers[hitLayer].polylines[hitPoly];
        geometry::BridgeEngine::insertBridgeAtPoint(poly, m_currentWorldPos, m_bridgeDefaultLength, m_bridgeDefaultThickness, m_bridgeDefaultIs3D);
        emit vectorsModified();
        update();
    }
}

void Viewport2D::deleteHoveredBridge() {
    if (m_hoverBridgeLayer >= 0 && m_hoverBridgePoly >= 0 && m_hoverBridgeIdx >= 0 &&
        static_cast<size_t>(m_hoverBridgeLayer) < m_layers.size() &&
        static_cast<size_t>(m_hoverBridgePoly) < m_layers[m_hoverBridgeLayer].polylines.size()) {
        auto& poly = m_layers[m_hoverBridgeLayer].polylines[m_hoverBridgePoly];
        if (m_hoverBridgeIdx < static_cast<int>(poly.bridges().size())) {
            pushUndoState();
            poly.removeBridge(static_cast<size_t>(m_hoverBridgeIdx));
            emit vectorsModified();
            m_hoverBridgeIdx = -1;
            m_hoverBridgePoly = -1;
            m_hoverBridgeLayer = -1;
            update();
        }
    }
}

} // namespace degmill::ui
