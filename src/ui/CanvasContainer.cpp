// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "CanvasContainer.hpp"
#include <QGridLayout>

namespace degmill::ui {

CanvasContainer::CanvasContainer(QWidget* parent) : QWidget(parent) {
    setupUi();
}

void CanvasContainer::setupUi() {
    auto* layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Corner widget
    m_cornerLabel = new QLabel(QStringLiteral("mm"), this);
    m_cornerLabel->setFixedSize(24, 24);
    m_cornerLabel->setAlignment(Qt::AlignCenter);
    m_cornerLabel->setStyleSheet(QStringLiteral(
        "background-color: #242424; color: #a0a0a0; font-size: 9px; font-weight: bold; border-right: 1px solid #3c3c3c; border-bottom: 1px solid #3c3c3c;"
    ));

    // Rulers
    m_hRuler = new RulerWidget(Qt::Horizontal, this);
    m_vRuler = new RulerWidget(Qt::Vertical, this);

    // Viewport
    m_viewport = new Viewport2D(this);

    layout->addWidget(m_cornerLabel, 0, 0);
    layout->addWidget(m_hRuler, 0, 1);
    layout->addWidget(m_vRuler, 1, 0);
    layout->addWidget(m_viewport, 1, 1);

    // Connections
    connect(m_viewport, &Viewport2D::mouseCoordinatesChanged,
            this, &CanvasContainer::onCoordinatesChanged);

    connect(m_viewport, &Viewport2D::viewTransformChanged,
            this, &CanvasContainer::updateRulerTransforms);

    connect(m_viewport, &Viewport2D::guidelinesChanged,
            this, &CanvasContainer::onViewportGuidelinesChanged);

    connect(m_hRuler, &RulerWidget::guidelineDragStarted,
            this, &CanvasContainer::onRulerGuidelineDragStarted);
    connect(m_hRuler, &RulerWidget::guidelineDragMoved,
            this, &CanvasContainer::onRulerGuidelineDragMoved);
    connect(m_hRuler, &RulerWidget::guidelineDragReleased,
            this, &CanvasContainer::onRulerGuidelineDragReleased);
    connect(m_hRuler, &RulerWidget::guidelineModified,
            this, &CanvasContainer::onRulerGuidelineModified);
    connect(m_hRuler, &RulerWidget::guidelineLockToggled,
            this, &CanvasContainer::onRulerGuidelineLockToggled);
    connect(m_hRuler, &RulerWidget::guidelineDeleted,
            this, &CanvasContainer::onRulerGuidelineDeleted);

    connect(m_vRuler, &RulerWidget::guidelineDragStarted,
            this, &CanvasContainer::onRulerGuidelineDragStarted);
    connect(m_vRuler, &RulerWidget::guidelineDragMoved,
            this, &CanvasContainer::onRulerGuidelineDragMoved);
    connect(m_vRuler, &RulerWidget::guidelineDragReleased,
            this, &CanvasContainer::onRulerGuidelineDragReleased);
    connect(m_vRuler, &RulerWidget::guidelineModified,
            this, &CanvasContainer::onRulerGuidelineModified);
    connect(m_vRuler, &RulerWidget::guidelineLockToggled,
            this, &CanvasContainer::onRulerGuidelineLockToggled);
    connect(m_vRuler, &RulerWidget::guidelineDeleted,
            this, &CanvasContainer::onRulerGuidelineDeleted);

    updateRulerTransforms();
}

void CanvasContainer::setRulersVisible(bool visible) {
    m_rulersVisible = visible;
    m_cornerLabel->setVisible(visible);
    m_hRuler->setVisible(visible);
    m_vRuler->setVisible(visible);
}

void CanvasContainer::setTheme(bool isLight) {
    m_isLight = isLight;
    if (m_cornerLabel) {
        if (isLight) {
            m_cornerLabel->setStyleSheet(QStringLiteral(
                "background-color: #EEEEEE; color: #18181B; font-size: 9px; font-weight: bold; border-right: 1px solid #CBD5E1; border-bottom: 1px solid #CBD5E1;"
            ));
        } else {
            m_cornerLabel->setStyleSheet(QStringLiteral(
                "background-color: #242424; color: #a0a0a0; font-size: 9px; font-weight: bold; border-right: 1px solid #3c3c3c; border-bottom: 1px solid #3c3c3c;"
            ));
        }
    }
    if (m_hRuler) m_hRuler->setTheme(isLight);
    if (m_vRuler) m_vRuler->setTheme(isLight);
    if (m_viewport) m_viewport->setTheme(isLight);
}

void CanvasContainer::setDisplayUnit(core::Unit unit, int decimals) {
    if (m_cornerLabel) {
        m_cornerLabel->setText(unit == core::Unit::Inches ? QStringLiteral("in") : QStringLiteral("mm"));
    }
    if (m_hRuler) m_hRuler->setDisplayUnit(unit, decimals);
    if (m_vRuler) m_vRuler->setDisplayUnit(unit, decimals);
}

void CanvasContainer::updateRulerTransforms() {
    if (!m_viewport) return;

    const double zoom = m_viewport->zoomScale();
    const QPointF pan = m_viewport->panOffset();

    m_hRuler->setViewTransform(zoom, pan.x(), 0.0);
    m_vRuler->setViewTransform(zoom, pan.y(), 0.0);
}

void CanvasContainer::onCoordinatesChanged(double worldX, double worldY) {
    m_hRuler->setCursorWorldCoord(worldX);
    m_vRuler->setCursorWorldCoord(worldY);
}

void CanvasContainer::onRulerGuidelineDragStarted(Qt::Orientation /*orientation*/) {
}

void CanvasContainer::onRulerGuidelineDragMoved(const QPointF& posInRuler, Qt::Orientation orientation) {
    if (!m_viewport) return;
    auto* ruler = (orientation == Qt::Horizontal) ? m_hRuler : m_vRuler;
    if (!ruler) return;
    const QPoint globalPos = ruler->mapToGlobal(posInRuler.toPoint());
    const QPointF ptInViewport = m_viewport->mapFromGlobal(globalPos);
    const core::Point2D world = m_viewport->screenToWorld(ptInViewport);

    if (orientation == Qt::Horizontal) {
        if (std::isnan(world.y) || std::isinf(world.y)) return;
        const bool inside = (ptInViewport.y() >= 0 && ptInViewport.y() <= m_viewport->height());
        m_viewport->setGuidelineDragPreview(inside, Qt::Horizontal, world.y);
    } else {
        if (std::isnan(world.x) || std::isinf(world.x)) return;
        const bool inside = (ptInViewport.x() >= 0 && ptInViewport.x() <= m_viewport->width());
        m_viewport->setGuidelineDragPreview(inside, Qt::Vertical, world.x);
    }
}

void CanvasContainer::onRulerGuidelineDragReleased(const QPointF& posInRuler, Qt::Orientation orientation) {
    if (!m_viewport) return;
    m_viewport->setGuidelineDragPreview(false);

    auto* ruler = (orientation == Qt::Horizontal) ? m_hRuler : m_vRuler;
    if (!ruler) return;
    const QPoint globalPos = ruler->mapToGlobal(posInRuler.toPoint());
    const QPointF ptInViewport = m_viewport->mapFromGlobal(globalPos);
    const core::Point2D world = m_viewport->screenToWorld(ptInViewport);

    if (orientation == Qt::Horizontal) {
        if (std::isnan(world.y) || std::isinf(world.y)) return;
        if (ptInViewport.y() >= 0 && ptInViewport.y() <= m_viewport->height()) {
            m_viewport->addHorizontalGuideline(world.y);
        }
    } else {
        if (std::isnan(world.x) || std::isinf(world.x)) return;
        if (ptInViewport.x() >= 0 && ptInViewport.x() <= m_viewport->width()) {
            m_viewport->addVerticalGuideline(world.x);
        }
    }
}

void CanvasContainer::onRulerGuidelineModified(size_t index, double newWorldCoord, Qt::Orientation orientation) {
    if (orientation == Qt::Horizontal) {
        if (index < m_vGuidelines.size()) {
            m_vGuidelines[index] = newWorldCoord;
            m_hRuler->setGuidelines(m_vGuidelines);
            m_viewport->setGuidelines(m_hGuidelines, m_vGuidelines);
        }
    } else {
        if (index < m_hGuidelines.size()) {
            m_hGuidelines[index] = newWorldCoord;
            m_vRuler->setGuidelines(m_hGuidelines);
            m_viewport->setGuidelines(m_hGuidelines, m_vGuidelines);
        }
    }
}

void CanvasContainer::onRulerGuidelineLockToggled(size_t index, Qt::Orientation orientation, bool locked) {
    if (!m_viewport) return;
    if (orientation == Qt::Horizontal) {
        // Horizontal ruler controls vertical guidelines (X axis)
        m_viewport->setGuidelineLocked(Qt::Vertical, index, locked);
    } else {
        // Vertical ruler controls horizontal guidelines (Y axis)
        m_viewport->setGuidelineLocked(Qt::Horizontal, index, locked);
    }
}

void CanvasContainer::onRulerGuidelineDeleted(size_t index, Qt::Orientation orientation) {
    if (!m_viewport) return;
    if (orientation == Qt::Horizontal) {
        m_viewport->removeVerticalGuideline(index);
    } else {
        m_viewport->removeHorizontalGuideline(index);
    }
}

void CanvasContainer::onViewportGuidelinesChanged(
    const std::vector<double>& hGuides,
    const std::vector<double>& vGuides,
    const std::vector<bool>& hLocked,
    const std::vector<bool>& vLocked
) {
    m_hGuidelines = hGuides;
    m_vGuidelines = vGuides;
    m_hGuidelinesLocked = hLocked;
    m_vGuidelinesLocked = vLocked;
    if (m_hRuler) m_hRuler->setGuidelines(m_vGuidelines, m_vGuidelinesLocked);
    if (m_vRuler) m_vRuler->setGuidelines(m_hGuidelines, m_hGuidelinesLocked);
}

} // namespace degmill::ui
