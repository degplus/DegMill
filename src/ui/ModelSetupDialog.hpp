// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QDoubleSpinBox>
#include <QRadioButton>
#include <QSlider>
#include <QLabel>
#include <QButtonGroup>
#include "core/Types.hpp"

namespace degmill::ui {

class ModelSetupDialog : public QDialog {
    Q_OBJECT

public:
    explicit ModelSetupDialog(QWidget* parent = nullptr,
                              const core::StockMaterial& initialStock = {});
    ~ModelSetupDialog() override = default;

    [[nodiscard]] core::StockMaterial getStockMaterial() const;

public slots:
    void accept() override;

private slots:
    void onDimensionsChanged();
    void onResolutionChanged(int value);
    void onUnitToggled();
    void onOriginButtonClicked(int id);

private:
    void setupUi();
    void loadSettings();
    void saveSettings();

    QDoubleSpinBox* m_spinWidth{nullptr};
    QDoubleSpinBox* m_spinHeight{nullptr};

    QRadioButton*   m_radioMm{nullptr};
    QRadioButton*   m_radioInches{nullptr};

    QSlider*        m_sliderResolution{nullptr};
    QLabel*         m_labelResolutionValue{nullptr};

    // 5-Point Origin selector
    QButtonGroup*   m_originGroup{nullptr};
    QRadioButton*   m_radioBottomLeft{nullptr};
    QRadioButton*   m_radioBottomRight{nullptr};
    QRadioButton*   m_radioCenter{nullptr};
    QRadioButton*   m_radioTopLeft{nullptr};
    QRadioButton*   m_radioTopRight{nullptr};

    core::StockMaterial m_stock;
    core::Unit m_activeDisplayUnit{core::Unit::Millimeters};
    int m_decimals{3};
};

} // namespace degmill::ui
