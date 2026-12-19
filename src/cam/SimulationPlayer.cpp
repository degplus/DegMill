// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SimulationPlayer.hpp"

#include <algorithm>

namespace degmill::cam {

SimulationPlayer::SimulationPlayer(QObject* parent)
    : QObject(parent) {
    connect(&m_timer, &QTimer::timeout, this, &SimulationPlayer::onTimerTick);
}

void SimulationPlayer::setSimulationBlock(SimulationBlock* block) {
    m_block = block;
}

void SimulationPlayer::loadToolpaths(const std::vector<Toolpath>& toolpaths) {
    m_timer.stop();
    m_segments.clear();
    m_currentIndex = 0;
    m_state = SimulationState::Idle;

    for (const auto& tp : toolpaths) {
        SimulationBlock::appendToolpathSegments(tp, m_segments);
    }

    emit stateChanged(m_state);
    emit progressChanged(0, totalSegments());
}

void SimulationPlayer::setPlaybackSpeed(int speedFactor) {
    m_segmentsPerTick = std::clamp(speedFactor, 1, 200);
}

void SimulationPlayer::play() {
    if (m_segments.empty()) return;
    if (m_currentIndex >= m_segments.size()) {
        m_currentIndex = 0;
    }
    m_fastMode = false;
    m_state = SimulationState::Playing;
    m_timer.start(20);
    emit stateChanged(m_state);
}

void SimulationPlayer::pause() {
    m_timer.stop();
    m_state = SimulationState::Paused;
    emit stateChanged(m_state);
}

void SimulationPlayer::singleStep() {
    if (m_segments.empty()) return;
    m_timer.stop();
    m_state = SimulationState::Paused;
    executeNextSegments(1);
    emit stateChanged(m_state);
}

void SimulationPlayer::stepForward() {
    if (m_segments.empty()) return;
    m_timer.stop();
    m_state = SimulationState::Paused;
    executeNextSegments(50);
    emit stateChanged(m_state);
}

void SimulationPlayer::fastForward() {
    if (m_segments.empty()) return;
    if (m_currentIndex >= m_segments.size()) {
        m_currentIndex = 0;
    }
    m_fastMode = true;
    m_state = SimulationState::Playing;
    m_timer.start(16);
    emit stateChanged(m_state);
}

void SimulationPlayer::skipToEnd() {
    m_timer.stop();
    if (m_block && m_currentIndex < m_segments.size()) {
        const size_t remaining = m_segments.size() - m_currentIndex;
        m_block->applySegmentsBatch(m_segments.data() + m_currentIndex, remaining);
        m_currentIndex = m_segments.size();
        emit blockUpdated();
        if (!m_segments.empty()) {
            const auto& last = m_segments.back();
            emit cutterPositionChanged(last.p1.x, last.p1.y, last.p1.z, last.tool);
        }
    }
    m_state = SimulationState::Finished;
    emit stateChanged(m_state);
    emit progressChanged(totalSegments(), totalSegments());
    emit simulationFinished();
}

void SimulationPlayer::seekToSegment(int targetSegment) {
    if (m_segments.empty() || !m_block) return;
    const size_t target = static_cast<size_t>(std::clamp(targetSegment, 0, totalSegments()));

    if (target == m_currentIndex) {
        return;
    }

    m_timer.stop();
    if (m_state == SimulationState::Playing) {
        m_state = SimulationState::Paused;
        emit stateChanged(m_state);
    }

    if (target < m_currentIndex) {
        // Rewind: reset block to virgin stock and catch up to target
        m_block->reset();
        m_currentIndex = 0;
    }

    if (target > m_currentIndex) {
        m_block->applySegmentsBatch(m_segments.data() + m_currentIndex, target - m_currentIndex);
        m_currentIndex = target;
    }

    if (m_currentIndex > 0) {
        const auto& currentSeg = m_segments[m_currentIndex - 1];
        emit cutterPositionChanged(currentSeg.p1.x, currentSeg.p1.y, currentSeg.p1.z, currentSeg.tool);
    } else {
        const auto& firstSeg = m_segments.front();
        emit cutterPositionChanged(firstSeg.p0.x, firstSeg.p0.y, firstSeg.p0.z, firstSeg.tool);
    }

    emit blockUpdated();
    emit progressChanged(static_cast<int>(m_currentIndex), totalSegments());

    if (m_currentIndex >= m_segments.size()) {
        m_state = SimulationState::Finished;
        emit stateChanged(m_state);
        emit simulationFinished();
    }
}

void SimulationPlayer::stop() {
    m_timer.stop();
    m_state = SimulationState::Idle;
    emit stateChanged(m_state);
}

void SimulationPlayer::onTimerTick() {
    const size_t count = m_fastMode
        ? static_cast<size_t>(m_segmentsPerTick * 6)
        : static_cast<size_t>(m_segmentsPerTick);

    executeNextSegments(count);

    if (m_currentIndex >= m_segments.size()) {
        m_timer.stop();
        m_state = SimulationState::Finished;
        emit stateChanged(m_state);
        emit simulationFinished();
    }
}

void SimulationPlayer::executeNextSegments(size_t count) {
    if (!m_block || m_segments.empty() || m_currentIndex >= m_segments.size()) return;

    const size_t executed = std::min(count, m_segments.size() - m_currentIndex);
    if (executed >= 64) {
        m_block->applySegmentsBatch(m_segments.data() + m_currentIndex, executed);
    } else {
        for (size_t i = 0; i < executed; ++i) {
            const auto& seg = m_segments[m_currentIndex + i];
            m_block->applyCutSegment(seg.p0, seg.p1, seg.tool, seg.toolId);
        }
    }
    m_currentIndex += executed;

    const auto& lastSeg = m_segments[m_currentIndex - 1];
    emit cutterPositionChanged(lastSeg.p1.x, lastSeg.p1.y, lastSeg.p1.z, lastSeg.tool);
    if (m_block->dirtyRect().valid) {
        emit blockUpdated();
    }
    emit progressChanged(static_cast<int>(m_currentIndex), totalSegments());
}

} // namespace degmill::cam
