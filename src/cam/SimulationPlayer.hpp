// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QObject>
#include <QTimer>
#include <vector>
#include <memory>
#include "cam/SimulationBlock.hpp"
#include "cam/Toolpath.hpp"

namespace degmill::cam {

enum class SimulationState {
    Idle = 0,
    Playing = 1,
    Paused = 2,
    Finished = 3
};

/**
 * @brief Playback controller driving animated toolpath simulation over a SimulationBlock.
 */
class SimulationPlayer : public QObject {
    Q_OBJECT

public:
    explicit SimulationPlayer(QObject* parent = nullptr);
    ~SimulationPlayer() override = default;

    void setSimulationBlock(SimulationBlock* block);
    void loadToolpaths(const std::vector<Toolpath>& toolpaths);

    [[nodiscard]] SimulationState state() const noexcept { return m_state; }
    [[nodiscard]] int totalSegments() const noexcept { return static_cast<int>(m_segments.size()); }
    [[nodiscard]] int currentSegment() const noexcept { return static_cast<int>(m_currentIndex); }
    [[nodiscard]] bool hasMore() const noexcept { return m_currentIndex < m_segments.size(); }

    void setPlaybackSpeed(int speedFactor); // 1 (slow) to 100 (ultra fast)

public slots:
    void play();
    void pause();
    void singleStep();
    void stepForward();
    void fastForward();
    void skipToEnd();
    void seekToSegment(int targetSegment);
    void stop();

signals:
    void stateChanged(SimulationState newState);
    void progressChanged(int currentSegment, int totalSegments);
    void cutterPositionChanged(double x, double y, double z, const db::ToolDefinition& tool);
    void blockUpdated();
    void simulationFinished();

private slots:
    void onTimerTick();

private:
    void executeNextSegments(size_t count);

    SimulationBlock*              m_block{nullptr};
    std::vector<SimMotionSegment> m_segments;
    size_t                        m_currentIndex{0};
    SimulationState               m_state{SimulationState::Idle};

    QTimer                        m_timer;
    int                           m_segmentsPerTick{5};
    bool                          m_fastMode{false};
};

} // namespace degmill::cam
