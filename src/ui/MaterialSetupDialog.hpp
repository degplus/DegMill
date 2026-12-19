// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QDoubleSpinBox>
#include <QRadioButton>
#include <QSlider>
#include <QLabel>
#include <QGroupBox>
#include "core/Types.hpp"

namespace degmill::ui {

class MaterialSetupDialog : public QDialog {
    Q_OBJECT

public:
    explicit MaterialSetupDialog(QWidget* parent = nullptr,
                                const core::StockMaterial& currentStock = {},
                                double modelThickness = 0.0);
    ~MaterialSetupDialog() override = default;

    [[nodiscard]] core::StockMaterial getStockMaterial() const;

private slots:
    void onMaterialThicknessChanged(double val);
    void onTopOffsetChanged(double val);
    void onBottomOffsetChanged(double val);
    void onSliderPositionChanged(int sliderVal);
    void onZZeroToggled();

private:
    void setupUi();
    void updateOffsetLimits();
    void syncSliderFromOffsets();

    core::StockMaterial m_stock;
    double              m_modelThickness{0.0};
    core::Unit          m_displayUnit{core::Unit::Millimeters};
    bool                m_updating{false};

    QLabel*             m_lblModelThickness{nullptr};
    QDoubleSpinBox*     m_spinMaterialThickness{nullptr};

    QRadioButton*       m_radioZZeroTop{nullptr};
    QRadioButton*       m_radioZZeroBottom{nullptr};

    QDoubleSpinBox*     m_spinTopOffset{nullptr};
    QDoubleSpinBox*     m_spinBottomOffset{nullptr};
    QSlider*            m_sliderModelPosition{nullptr};
};

} // namespace degmill::ui
