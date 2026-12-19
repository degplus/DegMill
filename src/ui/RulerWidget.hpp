// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <vector>
#include "core/Types.hpp"

namespace degmill::ui {

class RulerWidget : public QWidget {
    Q_OBJECT

public:
    explicit RulerWidget(Qt::Orientation orientation, QWidget* parent = nullptr);
    ~RulerWidget() override = default;

    [[nodiscard]] Qt::Orientation orientation() const noexcept { return m_orientation; }

    void setViewTransform(double zoomScale, double panOffset, double originWorldCoord);
    void setCursorWorldCoord(double coord);
    void setGuidelines(const std::vector<double>& guidelines);
    void setGuidelines(const std::vector<double>& guidelines, const std::vector<bool>& locked);
    void setTheme(bool isLight);
    [[nodiscard]] bool isLightTheme() const noexcept { return m_isLight; }
    void setDisplayUnit(core::Unit unit, int decimals = 3);
    [[nodiscard]] core::Unit displayUnit() const noexcept { return m_displayUnit; }

signals:
    void guidelineDragStarted(Qt::Orientation orientation);
    void guidelineDragMoved(const QPointF& posInRuler, Qt::Orientation orientation);
    void guidelineDragReleased(const QPointF& posInRuler, Qt::Orientation orientation);
    void guidelineModified(size_t index, double newWorldCoord, Qt::Orientation orientation);
    void guidelineLockToggled(size_t index, Qt::Orientation orientation, bool locked);
    void guidelineDeleted(size_t index, Qt::Orientation orientation);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    [[nodiscard]] double screenToWorld(double screenPos) const;
    [[nodiscard]] double worldToScreen(double worldPos) const;

    Qt::Orientation     m_orientation;
    double              m_zoomScale{3.0};
    double              m_panOffset{300.0};
    double              m_originWorldCoord{0.0};
    double              m_cursorWorldCoord{0.0};
    std::vector<double> m_guidelines;
    std::vector<bool>   m_guidelinesLocked;

    bool m_isDraggingGuide{false};
    bool m_isLight{false};
    core::Unit m_displayUnit{core::Unit::Millimeters};
    int m_decimals{3};
};

} // namespace degmill::ui
