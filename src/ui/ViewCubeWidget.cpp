// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ui/ViewCubeWidget.hpp"
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QLinearGradient>
#include <algorithm>

namespace degmill::ui {

ViewCubeWidget::ViewCubeWidget(QWidget* parent) : QWidget(parent) {
    setFixedSize(96, 96);
    setAttribute(Qt::WA_Hover, true);
    setMouseTracking(true);
    initCubeGeometry();
}

void ViewCubeWidget::initCubeGeometry() {
    const float s = 0.5f;

    m_faces.clear();
    // 1. TOP (+Z)
    m_faces.push_back({
        tr("TOP"),
        QVector3D(0.0f, 0.0f, 1.0f),
        QVector3D(1.0f, 0.0f, 0.0f),  // axisU: +X (Right)
        QVector3D(0.0f, 1.0f, 0.0f),  // axisV: +Y (Up)
        QQuaternion(),
        { QVector3D(-s, -s, s), QVector3D(s, -s, s), QVector3D(s, s, s), QVector3D(-s, s, s) }
    });

    // 2. BOTTOM (-Z)
    m_faces.push_back({
        tr("BOTTOM"),
        QVector3D(0.0f, 0.0f, -1.0f),
        QVector3D(-1.0f, 0.0f, 0.0f), // axisU: -X (Right when viewed from below)
        QVector3D(0.0f, 1.0f, 0.0f),  // axisV: +Y (Up when viewed from below)
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 1.0f, 0.0f), 180.0f),
        { QVector3D(-s, s, -s), QVector3D(s, s, -s), QVector3D(s, -s, -s), QVector3D(-s, -s, -s) }
    });

    // 3. FRONT (-Y)
    m_faces.push_back({
        tr("FRONT"),
        QVector3D(0.0f, -1.0f, 0.0f),
        QVector3D(1.0f, 0.0f, 0.0f),  // axisU: +X (Right)
        QVector3D(0.0f, 0.0f, 1.0f),  // axisV: +Z (Up)
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -90.0f),
        { QVector3D(-s, -s, -s), QVector3D(s, -s, -s), QVector3D(s, -s, s), QVector3D(-s, -s, s) }
    });

    // 4. BACK (+Y)
    m_faces.push_back({
        tr("BACK"),
        QVector3D(0.0f, 1.0f, 0.0f),
        QVector3D(-1.0f, 0.0f, 0.0f), // axisU: -X (Right when viewed from behind)
        QVector3D(0.0f, 0.0f, 1.0f),  // axisV: +Z (Up)
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -90.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 180.0f),
        { QVector3D(s, s, -s), QVector3D(-s, s, -s), QVector3D(-s, s, s), QVector3D(s, s, s) }
    });

    // 5. LEFT (-X)
    m_faces.push_back({
        tr("LEFT"),
        QVector3D(-1.0f, 0.0f, 0.0f),
        QVector3D(0.0f, -1.0f, 0.0f), // axisU: -Y (Right when viewed from left)
        QVector3D(0.0f, 0.0f, 1.0f),  // axisV: +Z (Up)
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -90.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 90.0f),
        { QVector3D(-s, s, -s), QVector3D(-s, -s, -s), QVector3D(-s, -s, s), QVector3D(-s, s, s) }
    });

    // 6. RIGHT (+X)
    m_faces.push_back({
        tr("RIGHT"),
        QVector3D(1.0f, 0.0f, 0.0f),
        QVector3D(0.0f, 1.0f, 0.0f),  // axisU: +Y (Right when viewed from right)
        QVector3D(0.0f, 0.0f, 1.0f),  // axisV: +Z (Up)
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -90.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -90.0f),
        { QVector3D(s, -s, -s), QVector3D(s, s, -s), QVector3D(s, s, s), QVector3D(s, -s, s) }
    });

    // Isometric Corners (All 8 CAD vertices: 4 Top + 4 Bottom)
    m_corners.clear();
    // 1. Front-Left-Top (SW Iso)
    m_corners.push_back({
        tr("SW Iso"),
        QVector3D(-s, -s, s),
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -55.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 45.0f)
    });
    // 2. Front-Right-Top (SE Iso)
    m_corners.push_back({
        tr("SE Iso"),
        QVector3D(s, -s, s),
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -55.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -45.0f)
    });
    // 3. Back-Left-Top (NW Iso)
    m_corners.push_back({
        tr("NW Iso"),
        QVector3D(-s, s, s),
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -55.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 135.0f)
    });
    // 4. Back-Right-Top (NE Iso)
    m_corners.push_back({
        tr("NE Iso"),
        QVector3D(s, s, s),
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -55.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -135.0f)
    });
    // 5. Front-Left-Bottom (Bottom SW Iso)
    m_corners.push_back({
        tr("Bottom SW Iso"),
        QVector3D(-s, -s, -s),
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -125.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 45.0f)
    });
    // 6. Front-Right-Bottom (Bottom SE Iso)
    m_corners.push_back({
        tr("Bottom SE Iso"),
        QVector3D(s, -s, -s),
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -125.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -45.0f)
    });
    // 7. Back-Left-Bottom (Bottom NW Iso)
    m_corners.push_back({
        tr("Bottom NW Iso"),
        QVector3D(-s, s, -s),
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -125.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), 135.0f)
    });
    // 8. Back-Right-Bottom (Bottom NE Iso)
    m_corners.push_back({
        tr("Bottom NE Iso"),
        QVector3D(s, s, -s),
        QQuaternion::fromAxisAndAngle(QVector3D(1.0f, 0.0f, 0.0f), -125.0f) *
        QQuaternion::fromAxisAndAngle(QVector3D(0.0f, 0.0f, 1.0f), -135.0f)
    });
}

void ViewCubeWidget::setCameraRotation(const QQuaternion& rotation) {
    m_rotation = rotation;
    update();
}

void ViewCubeWidget::setTheme(bool isLight) {
    if (m_isLight != isLight) {
        m_isLight = isLight;
        update();
    }
}

QPointF ViewCubeWidget::projectToScreen(const QVector3D& v, float cx, float cy, float scale) const {
    const QVector3D eye = m_rotation.rotatedVector(v);
    return QPointF(cx + eye.x() * scale, cy - eye.y() * scale);
}

void ViewCubeWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const float cx = width() * 0.5f;
    const float cy = height() * 0.5f;
    const float scale = 44.0f;
    const float s = 0.5f;

    struct RenderFace {
        int        faceIndex;
        float      depthZ;
        QPolygonF  poly;
        QPointF    centroid;
    };

    std::vector<RenderFace> visibleFaces;

    for (size_t i = 0; i < m_faces.size(); ++i) {
        const auto& face = m_faces[i];
        const QVector3D normalEye = m_rotation.rotatedVector(face.normal);
        if (normalEye.z() <= 0.005f) continue; // back-face culled

        QPolygonF poly;
        poly.reserve(face.vertices.size());
        float avgZ = 0.0f;
        QPointF sumPt(0.0, 0.0);

        for (const auto& v : face.vertices) {
            const QVector3D eye = m_rotation.rotatedVector(v);
            avgZ += eye.z();
            const QPointF pt = projectToScreen(v, cx, cy, scale);
            poly << pt;
            sumPt += pt;
        }

        const float count = static_cast<float>(face.vertices.size());
        avgZ /= count;
        const QPointF centroid = sumPt / count;

        visibleFaces.push_back({ static_cast<int>(i), avgZ, poly, centroid });
    }

    // Sort visible faces by depth ascending (Painter's algorithm: draw farthest first)
    std::sort(visibleFaces.begin(), visibleFaces.end(), [](const RenderFace& a, const RenderFace& b) {
        return a.depthZ < b.depthZ;
    });

    // Draw compass disc / pedestal at base
    if (m_isLight) {
        painter.setPen(QPen(QColor(0xCB, 0xD5, 0xE1, 200), 1.5, Qt::SolidLine));
        painter.setBrush(QColor(0xF1, 0xF5, 0xF9, 180));
    } else {
        painter.setPen(QPen(QColor(0x35, 0x3a, 0x42, 140), 1.5, Qt::SolidLine));
        painter.setBrush(QColor(0x1a, 0x1d, 0x22, 120));
    }
    painter.drawEllipse(QPointF(cx, cy), scale * 0.98f, scale * 0.98f);

    QFont font(QStringLiteral("sans-serif"), 8, QFont::Bold);
    painter.setFont(font);

    // Draw faces
    for (const auto& rf : visibleFaces) {
        const bool isHovered = (rf.faceIndex == m_hoveredFaceIdx);
        const auto& face = m_faces[rf.faceIndex];

        // Gradient lighting based on eye-space orientation
        QLinearGradient grad(rf.poly.boundingRect().topLeft(), rf.poly.boundingRect().bottomRight());
        if (isHovered) {
            grad.setColorAt(0.0, QColor(0x02, 0x88, 0xd1)); // DegMill primary accent
            grad.setColorAt(1.0, QColor(0x01, 0x57, 0x9b));
            painter.setPen(QPen(QColor(0x81, 0xd4, 0xfa), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        } else if (m_isLight) {
            grad.setColorAt(0.0, QColor(0xff, 0xff, 0xff));
            grad.setColorAt(1.0, QColor(0xe2, 0xe8, 0xf0));
            painter.setPen(QPen(QColor(0x94, 0xa3, 0xb8), 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        } else {
            // Subtle directional shading
            grad.setColorAt(0.0, QColor(0x3e, 0x43, 0x4b));
            grad.setColorAt(1.0, QColor(0x28, 0x2b, 0x30));
            painter.setPen(QPen(QColor(0x5a, 0x62, 0x6e), 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        }

        painter.setBrush(grad);
        painter.drawPolygon(rf.poly);

        // Face text label projected in 3D perspective onto the face plane
        const QVector3D faceCenter = face.normal * s;
        const float hw = s * 0.68f;
        const float hh = s * 0.34f;

        const QVector3D pTL = faceCenter - face.axisU * hw + face.axisV * hh;
        const QVector3D pTR = faceCenter + face.axisU * hw + face.axisV * hh;
        const QVector3D pBR = faceCenter + face.axisU * hw - face.axisV * hh;
        const QVector3D pBL = faceCenter - face.axisU * hw - face.axisV * hh;

        const QPointF sTL = projectToScreen(pTL, cx, cy, scale);
        const QPointF sTR = projectToScreen(pTR, cx, cy, scale);
        const QPointF sBR = projectToScreen(pBR, cx, cy, scale);
        const QPointF sBL = projectToScreen(pBL, cx, cy, scale);

        const qreal tw = 36.0;
        const qreal th = 18.0;
        const QRectF localRect(-tw * 0.5, -th * 0.5, tw, th);

        QPolygonF srcQuad;
        srcQuad << QPointF(-tw * 0.5, -th * 0.5)
                << QPointF( tw * 0.5, -th * 0.5)
                << QPointF( tw * 0.5,  th * 0.5)
                << QPointF(-tw * 0.5,  th * 0.5);

        QPolygonF dstQuad;
        dstQuad << sTL << sTR << sBR << sBL;

        const QColor textColor = isHovered ? QColor(0xff, 0xff, 0xff)
                                           : (m_isLight ? QColor(0x18, 0x18, 0x1b) : QColor(0xe0, 0xe4, 0xea));

        QTransform transform;
        if (QTransform::quadToQuad(srcQuad, dstQuad, transform)) {
            painter.save();
            painter.setTransform(transform);
            painter.setPen(textColor);
            painter.drawText(localRect, Qt::AlignCenter, face.name);
            painter.restore();
        } else {
            painter.setPen(textColor);
            painter.drawText(QRectF(rf.centroid.x() - 18, rf.centroid.y() - 9, 36, 18), Qt::AlignCenter, face.name);
        }
    }

    // Draw corner hotspots (All 8 corners, rendered if front-facing relative to eye)
    for (size_t i = 0; i < m_corners.size(); ++i) {
        const QVector3D eye = m_rotation.rotatedVector(m_corners[i].pos);
        if (eye.z() > -0.05f) {
            const QPointF pt = projectToScreen(m_corners[i].pos, cx, cy, scale);
            const bool isHovered = (static_cast<int>(i) == m_hoveredCornerIdx);

            if (isHovered) {
                painter.setBrush(QColor(0x00, 0xe5, 0xff));
                painter.setPen(QPen(QColor(0xff, 0xff, 0xff), 1.5));
                painter.drawEllipse(pt, 4.5, 4.5);
            } else {
                painter.setBrush(QColor(0x78, 0x82, 0x90));
                painter.setPen(Qt::NoPen);
                painter.drawEllipse(pt, 2.5, 2.5);
            }
        }
    }
}

void ViewCubeWidget::mouseMoveEvent(QMouseEvent* event) {
    const QPointF pos = event->position();
    const float cx = width() * 0.5f;
    const float cy = height() * 0.5f;
    const float scale = 44.0f;

    const int oldHoverFace = m_hoveredFaceIdx;
    const int oldHoverCorner = m_hoveredCornerIdx;
    m_hoveredFaceIdx = -1;
    m_hoveredCornerIdx = -1;

    // Check corners first (radius <= 7.0px) across all 8 corners
    for (size_t i = 0; i < m_corners.size(); ++i) {
        const QVector3D eye = m_rotation.rotatedVector(m_corners[i].pos);
        if (eye.z() > -0.05f) {
            const QPointF pt = projectToScreen(m_corners[i].pos, cx, cy, scale);
            const float dx = static_cast<float>(pos.x() - pt.x());
            const float dy = static_cast<float>(pos.y() - pt.y());
            if (dx * dx + dy * dy <= 49.0f) {
                m_hoveredCornerIdx = static_cast<int>(i);
                break;
            }
        }
    }

    // If no corner hovered, check visible faces in reverse depth order (front to back)
    if (m_hoveredCornerIdx < 0) {
        struct FaceHit {
            int       idx;
            float     depthZ;
            QPolygonF poly;
        };
        std::vector<FaceHit> hits;

        for (size_t i = 0; i < m_faces.size(); ++i) {
            const auto& face = m_faces[i];
            const QVector3D normalEye = m_rotation.rotatedVector(face.normal);
            if (normalEye.z() <= 0.005f) continue;

            QPolygonF poly;
            float avgZ = 0.0f;
            for (const auto& v : face.vertices) {
                avgZ += m_rotation.rotatedVector(v).z();
                poly << projectToScreen(v, cx, cy, scale);
            }
            avgZ /= static_cast<float>(face.vertices.size());
            hits.push_back({ static_cast<int>(i), avgZ, poly });
        }

        std::sort(hits.begin(), hits.end(), [](const FaceHit& a, const FaceHit& b) {
            return a.depthZ > b.depthZ; // descending: front-most first
        });

        for (const auto& h : hits) {
            if (h.poly.containsPoint(pos, Qt::OddEvenFill)) {
                m_hoveredFaceIdx = h.idx;
                break;
            }
        }
    }

    if (m_hoveredFaceIdx != oldHoverFace || m_hoveredCornerIdx != oldHoverCorner) {
        if (m_hoveredFaceIdx >= 0 || m_hoveredCornerIdx >= 0) {
            setCursor(Qt::PointingHandCursor);
        } else {
            unsetCursor();
        }
        update();
    }
}

void ViewCubeWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        if (m_hoveredCornerIdx >= 0 && m_hoveredCornerIdx < static_cast<int>(m_corners.size())) {
            emit viewRequested(m_corners[m_hoveredCornerIdx].targetRotation, m_corners[m_hoveredCornerIdx].name);
            event->accept();
            return;
        }
        if (m_hoveredFaceIdx >= 0 && m_hoveredFaceIdx < static_cast<int>(m_faces.size())) {
            emit viewRequested(m_faces[m_hoveredFaceIdx].targetRotation, m_faces[m_hoveredFaceIdx].name);
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void ViewCubeWidget::leaveEvent(QEvent* event) {
    if (m_hoveredFaceIdx != -1 || m_hoveredCornerIdx != -1) {
        m_hoveredFaceIdx = -1;
        m_hoveredCornerIdx = -1;
        unsetCursor();
        update();
    }
    QWidget::leaveEvent(event);
}

} // namespace degmill::ui
