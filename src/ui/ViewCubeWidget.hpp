// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QQuaternion>
#include <QVector3D>
#include <QPolygonF>
#include <QString>
#include <vector>

namespace degmill::ui {

class ViewCubeWidget : public QWidget {
    Q_OBJECT

public:
    explicit ViewCubeWidget(QWidget* parent = nullptr);
    ~ViewCubeWidget() override = default;

    void setCameraRotation(const QQuaternion& rotation);
    [[nodiscard]] const QQuaternion& cameraRotation() const noexcept { return m_rotation; }

    [[nodiscard]] size_t faceCount() const noexcept { return m_faces.size(); }
    [[nodiscard]] size_t cornerCount() const noexcept { return m_corners.size(); }
    [[nodiscard]] const QString& cornerName(size_t idx) const { return m_corners.at(idx).name; }
    [[nodiscard]] const QQuaternion& cornerRotation(size_t idx) const { return m_corners.at(idx).targetRotation; }

    void setTheme(bool isLight);
    [[nodiscard]] bool isLightTheme() const noexcept { return m_isLight; }

signals:
    void viewRequested(const QQuaternion& targetRotation, const QString& viewName);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    struct CubeFace {
        QString     name;
        QVector3D   normal;
        QVector3D   axisU; // horizontal direction on face (Left to Right)
        QVector3D   axisV; // vertical direction on face (Bottom to Top)
        QQuaternion targetRotation;
        std::vector<QVector3D> vertices;
    };

    struct CornerHotspot {
        QString     name;
        QVector3D   pos;
        QQuaternion targetRotation;
    };

    void initCubeGeometry();
    QPointF projectToScreen(const QVector3D& v, float cx, float cy, float scale) const;

    QQuaternion m_rotation;
    std::vector<CubeFace> m_faces;
    std::vector<CornerHotspot> m_corners;

    int m_hoveredFaceIdx{-1};
    int m_hoveredCornerIdx{-1};
    bool m_isLight{false};
};

} // namespace degmill::ui
