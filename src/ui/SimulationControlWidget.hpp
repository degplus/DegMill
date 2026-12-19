// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QWidget>
#include <QToolButton>
#include <QSlider>
#include <QProgressBar>
#include <QLabel>
#include "cam/SimulationPlayer.hpp"

namespace degmill::ui {

/**
 * @brief Floating HUD controller widget for Simulation Playback Control
 * (IDR_SIMULATION_CONTROL_TOOLBAR).
 */
class SimulationControlWidget : public QWidget {
    Q_OBJECT

public:
    explicit SimulationControlWidget(QWidget* parent = nullptr);
    ~SimulationControlWidget() override = default;

    void setPlayer(cam::SimulationPlayer* player);

signals:
    void closed();

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private slots:
    void onPlayerStateChanged(cam::SimulationState state);
    void onPlayerProgressChanged(int current, int total);

private:
    void setupUi();

    cam::SimulationPlayer* m_player{nullptr};

    QPoint        m_dragPosition;
    bool          m_isDragging{false};
    bool          m_isScrubbing{false};

    QToolButton*  m_btnPause{nullptr};
    QToolButton*  m_btnStep{nullptr};
    QToolButton*  m_btnPlay{nullptr};
    QToolButton*  m_btnStepForward{nullptr};
    QToolButton*  m_btnFastForward{nullptr};
    QToolButton*  m_btnSkipToEnd{nullptr};
    QToolButton*  m_btnClose{nullptr};

    QSlider*      m_sliderProgress{nullptr};
    QLabel*       m_lblProgress{nullptr};
    QSlider*      m_sliderSpeed{nullptr};
    QProgressBar* m_progressBar{nullptr};
    QLabel*       m_lblStatus{nullptr};
};

} // namespace degmill::ui
