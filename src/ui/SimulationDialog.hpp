// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QRadioButton>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QLabel>
#include <QGroupBox>
#include "core/Types.hpp"

namespace degmill::ui {

/**
 * @brief Output parameters configured in SimulationDialog.
 */
struct SimulationParams {
    bool   useWholeModel{true};   // true = entire workpiece, false = inside selected vector bounds
    double zTop{0.0};             // Top of block in mm
    double zBottom{-15.0};        // Bottom of block in mm
    double resolutionMm{0.124};   // Grid cell step size in mm
};

/**
 * @brief Block definition modal dialog for Toolpath Simulation Block Definition
 * (IDD_TPM_SIMULATION).
 */
class SimulationDialog : public QDialog {
    Q_OBJECT

public:
    explicit SimulationDialog(
        QWidget* parent = nullptr,
        const core::StockMaterial& stock = {},
        double minReliefZ = 0.0,
        double maxReliefZ = 0.0,
        int reliefPixelsX = 1000,
        int reliefPixelsY = 1000,
        bool hasSelectedVector = false
    );
    ~SimulationDialog() override = default;

    [[nodiscard]] SimulationParams getParams() const;

private slots:
    void onResolutionOptionChanged();
    void onCustomPixelsPerMmChanged(double pixelsPerMm);

private:
    void setupUi();

    core::StockMaterial m_stock;
    double              m_minReliefZ{0.0};
    double              m_maxReliefZ{0.0};
    int                 m_reliefPixelsX{1000};
    int                 m_reliefPixelsY{1000};
    bool                m_hasSelectedVector{false};

    // UI Controls
    QRadioButton*       m_radioWholeModel{nullptr};
    QRadioButton*       m_radioInsideVector{nullptr};

    QDoubleSpinBox*     m_spinZTop{nullptr};
    QDoubleSpinBox*     m_spinZBottom{nullptr};

    QRadioButton*       m_radioFast{nullptr};
    QRadioButton*       m_radioStandard{nullptr};
    QRadioButton*       m_radioHigh{nullptr};
    QRadioButton*       m_radioCustom{nullptr};

    QLabel*             m_lblFastRes{nullptr};
    QLabel*             m_lblStandardRes{nullptr};
    QLabel*             m_lblHighRes{nullptr};
    QLabel*             m_lblCustomRes{nullptr};
    QDoubleSpinBox*     m_spinCustomPixelsPerMm{nullptr};

    double              m_chosenResolutionMm{0.124};
};

} // namespace degmill::ui
