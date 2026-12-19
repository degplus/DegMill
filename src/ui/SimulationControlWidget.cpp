// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SimulationControlWidget.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QApplication>

namespace degmill::ui {

SimulationControlWidget::SimulationControlWidget(QWidget* parent)
    : QWidget(parent) {
    setupUi();
}

void SimulationControlWidget::setupUi() {
    setWindowFlags(Qt::SubWindow | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, false);
    setStyleSheet(QStringLiteral(
        "SimulationControlWidget {"
        "  background: #2b2b2b;"
        "  border: 1px solid #4a4a4a;"
        "  border-radius: 6px;"
        "}"
        "QToolButton {"
        "  color: #f0f0f0;"
        "  background: #3c3f41;"
        "  border: 1px solid #555555;"
        "  border-radius: 4px;"
        "  padding: 4px 8px;"
        "  font-weight: bold;"
        "}"
        "QToolButton:hover {"
        "  background: #4e5254;"
        "  border-color: #66afe9;"
        "}"
        "QToolButton:pressed {"
        "  background: #1e1e1e;"
        "}"
        "QToolButton:disabled {"
        "  color: #777777;"
        "  background: #2d2d2d;"
        "  border-color: #3d3d3d;"
        "}"
        "QLabel {"
        "  color: #e0e0e0;"
        "  font-size: 11px;"
        "}"
        "QProgressBar {"
        "  border: 1px solid #555555;"
        "  border-radius: 3px;"
        "  background: #1e1e1e;"
        "  height: 8px;"
        "  text-align: center;"
        "  color: transparent;"
        "}"
        "QProgressBar::chunk {"
        "  background: #2b78e4;"
        "  border-radius: 2px;"
        "}"
    ));

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(8, 6, 8, 6);
    mainLayout->setSpacing(4);

    // Title / Drag Header row
    auto* headerRow = new QHBoxLayout();
    headerRow->setContentsMargins(0, 0, 0, 0);

    auto* titleLabel = new QLabel(tr("Simulation Control"), this);
    titleLabel->setStyleSheet(QStringLiteral("font-weight: bold; color: #64b5f6; font-size: 11px;"));

    m_btnClose = new QToolButton(this);
    m_btnClose->setText(QStringLiteral("✕"));
    m_btnClose->setToolTip(tr("Close Simulation HUD"));
    m_btnClose->setFixedSize(20, 20);
    m_btnClose->setStyleSheet(QStringLiteral("padding: 0px; font-size: 10px; border-radius: 3px;"));

    headerRow->addWidget(titleLabel);
    headerRow->addStretch();
    headerRow->addWidget(m_btnClose);
    mainLayout->addLayout(headerRow);

    // Control buttons row
    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(4);

    m_btnPause = new QToolButton(this);
    m_btnPause->setText(QStringLiteral("||"));
    m_btnPause->setToolTip(tr("Pause Simulation"));

    m_btnStep = new QToolButton(this);
    m_btnStep->setText(QStringLiteral("⟲ 1"));
    m_btnStep->setToolTip(tr("Single Step (1 Move)"));

    m_btnPlay = new QToolButton(this);
    m_btnPlay->setText(QStringLiteral("▶"));
    m_btnPlay->setToolTip(tr("Play Continuous Simulation"));

    m_btnStepForward = new QToolButton(this);
    m_btnStepForward->setText(QStringLiteral("▶|"));
    m_btnStepForward->setToolTip(tr("Step Forward (Chunk)"));

    m_btnFastForward = new QToolButton(this);
    m_btnFastForward->setText(QStringLiteral("▶▶"));
    m_btnFastForward->setToolTip(tr("Fast Forward"));

    m_btnSkipToEnd = new QToolButton(this);
    m_btnSkipToEnd->setText(QStringLiteral("▶▶|"));
    m_btnSkipToEnd->setToolTip(tr("Skip to End (Direct Finish)"));

    btnRow->addWidget(m_btnPause);
    btnRow->addWidget(m_btnStep);
    btnRow->addWidget(m_btnPlay);
    btnRow->addWidget(m_btnStepForward);
    btnRow->addWidget(m_btnFastForward);
    btnRow->addWidget(m_btnSkipToEnd);
    mainLayout->addLayout(btnRow);

    // Timeline scrubber slider row
    auto* scrubberRow = new QHBoxLayout();
    scrubberRow->setSpacing(6);

    m_sliderProgress = new QSlider(Qt::Horizontal, this);
    m_sliderProgress->setRange(0, 0);
    m_sliderProgress->setValue(0);
    m_sliderProgress->setToolTip(tr("Simulation Timeline (Drag to Scrub Forward/Backward)"));
    m_sliderProgress->setStyleSheet(QStringLiteral(
        "QSlider::groove:horizontal { height: 6px; background: #2a2a2a; border-radius: 3px; }"
        "QSlider::sub-page:horizontal { background: #1976d2; border-radius: 3px; }"
        "QSlider::handle:horizontal { background: #90caf9; width: 14px; margin-top: -4px; margin-bottom: -4px; border-radius: 7px; }"
        "QSlider::handle:horizontal:hover { background: #ffffff; }"
    ));
    scrubberRow->addWidget(m_sliderProgress);
    mainLayout->addLayout(scrubberRow);

    // Progress and Speed slider row
    auto* footerRow = new QHBoxLayout();
    footerRow->setSpacing(6);

    m_lblProgress = new QLabel(QStringLiteral("0 / 0 (0%)"), this);
    m_lblProgress->setStyleSheet(QStringLiteral("color: #b0bec5; font-size: 10px; font-weight: bold;"));
    m_lblProgress->setMinimumWidth(85);

    auto* lblSpeed = new QLabel(tr("Speed:"), this);
    lblSpeed->setStyleSheet(QStringLiteral("color: #b0bec5; font-size: 10px;"));
    m_sliderSpeed = new QSlider(Qt::Horizontal, this);
    m_sliderSpeed->setRange(1, 100);
    m_sliderSpeed->setValue(20);
    m_sliderSpeed->setFixedWidth(80);
    m_sliderSpeed->setToolTip(tr("Adjust Playback Animation Speed"));

    footerRow->addWidget(m_lblProgress);
    footerRow->addStretch();
    footerRow->addWidget(lblSpeed);
    footerRow->addWidget(m_sliderSpeed);
    mainLayout->addLayout(footerRow);

    connect(m_btnClose, &QToolButton::clicked, this, [this]{
        if (m_player) m_player->stop();
        hide();
        emit closed();
    });

    connect(m_sliderProgress, &QSlider::sliderPressed, this, [this]{
        m_isScrubbing = true;
    });
    connect(m_sliderProgress, &QSlider::sliderMoved, this, [this](int val){
        if (m_isScrubbing && m_player) {
            m_player->seekToSegment(val);
        }
    });
    connect(m_sliderProgress, &QSlider::sliderReleased, this, [this]{
        if (m_isScrubbing && m_player) {
            m_player->seekToSegment(m_sliderProgress->value());
        }
        m_isScrubbing = false;
    });

    connect(m_btnPlay, &QToolButton::clicked, this, [this]{ if (m_player) m_player->play(); });
    connect(m_btnPause, &QToolButton::clicked, this, [this]{ if (m_player) m_player->pause(); });
    connect(m_btnStep, &QToolButton::clicked, this, [this]{ if (m_player) m_player->singleStep(); });
    connect(m_btnStepForward, &QToolButton::clicked, this, [this]{ if (m_player) m_player->stepForward(); });
    connect(m_btnFastForward, &QToolButton::clicked, this, [this]{ if (m_player) m_player->fastForward(); });
    connect(m_btnSkipToEnd, &QToolButton::clicked, this, [this]{ if (m_player) m_player->skipToEnd(); });

    connect(m_sliderSpeed, &QSlider::valueChanged, this, [this](int val){
        if (m_player) m_player->setPlaybackSpeed(val);
    });

    adjustSize();
}

void SimulationControlWidget::setPlayer(cam::SimulationPlayer* player) {
    if (m_player == player) return;
    m_player = player;
    if (!m_player) return;

    connect(m_player, &cam::SimulationPlayer::stateChanged,
            this, &SimulationControlWidget::onPlayerStateChanged);
    connect(m_player, &cam::SimulationPlayer::progressChanged,
            this, &SimulationControlWidget::onPlayerProgressChanged);

    onPlayerStateChanged(m_player->state());
}

void SimulationControlWidget::onPlayerStateChanged(cam::SimulationState state) {
    const bool isPlaying = (state == cam::SimulationState::Playing);
    const bool isFinished = (state == cam::SimulationState::Finished);

    m_btnPlay->setEnabled(!isPlaying && !isFinished);
    m_btnFastForward->setEnabled(!isFinished);
    m_btnPause->setEnabled(isPlaying);
    m_btnStep->setEnabled(!isPlaying && !isFinished);
    m_btnStepForward->setEnabled(!isPlaying && !isFinished);
    m_btnSkipToEnd->setEnabled(!isFinished);
}

void SimulationControlWidget::onPlayerProgressChanged(int current, int total) {
    if (!m_isScrubbing && m_sliderProgress) {
        if (m_sliderProgress->maximum() != total) {
            m_sliderProgress->setMaximum(total);
        }
        m_sliderProgress->setValue(current);
    }
    if (m_lblProgress) {
        const int pct = (total > 0) ? std::clamp(static_cast<int>((static_cast<double>(current) / total) * 100.0), 0, 100) : 0;
        m_lblProgress->setText(QStringLiteral("%1 / %2 (%3%)").arg(current).arg(total).arg(pct));
    }
}

void SimulationControlWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_isDragging = true;
        m_dragPosition = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
    }
}

void SimulationControlWidget::mouseMoveEvent(QMouseEvent* event) {
    if (m_isDragging && (event->buttons() & Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragPosition);
        event->accept();
    }
}

} // namespace degmill::ui
