// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QGridLayout>
#include <QLabel>
#include <vector>
#include "RulerWidget.hpp"
#include "Viewport2D.hpp"

namespace degmill::ui {

class CanvasContainer : public QWidget {
    Q_OBJECT

public:
    explicit CanvasContainer(QWidget* parent = nullptr);
    ~CanvasContainer() override = default;

    [[nodiscard]] Viewport2D* viewport() noexcept { return m_viewport; }
    [[nodiscard]] const Viewport2D* viewport() const noexcept { return m_viewport; }

    void setRulersVisible(bool visible);
    [[nodiscard]] bool rulersVisible() const noexcept { return m_rulersVisible; }

    void setTheme(bool isLight);
    [[nodiscard]] bool isLightTheme() const noexcept { return m_isLight; }
    void setDisplayUnit(core::Unit unit, int decimals = 3);

public slots:
    void updateRulerTransforms();
    void onCoordinatesChanged(double worldX, double worldY);
    void onRulerGuidelineDragStarted(Qt::Orientation orientation);
    void onRulerGuidelineDragMoved(const QPointF& posInRuler, Qt::Orientation orientation);
    void onRulerGuidelineDragReleased(const QPointF& posInRuler, Qt::Orientation orientation);
    void onRulerGuidelineModified(size_t index, double newWorldCoord, Qt::Orientation orientation);
    void onRulerGuidelineLockToggled(size_t index, Qt::Orientation orientation, bool locked);
    void onRulerGuidelineDeleted(size_t index, Qt::Orientation orientation);
    void onViewportGuidelinesChanged(const std::vector<double>& hGuides, const std::vector<double>& vGuides, const std::vector<bool>& hLocked = {}, const std::vector<bool>& vLocked = {});

private:
    void setupUi();

    Viewport2D*         m_viewport{nullptr};
    RulerWidget*        m_hRuler{nullptr};
    RulerWidget*        m_vRuler{nullptr};
    QLabel*             m_cornerLabel{nullptr};

    std::vector<double> m_hGuidelines;
    std::vector<double> m_vGuidelines;
    std::vector<bool>   m_hGuidelinesLocked;
    std::vector<bool>   m_vGuidelinesLocked;
    bool                m_rulersVisible{true};
    bool                m_isLight{false};
};

} // namespace degmill::ui
