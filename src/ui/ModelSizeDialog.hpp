// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QDoubleSpinBox>
#include <QRadioButton>
#include <QButtonGroup>
#include <QSlider>
#include <QLabel>
#include "core/Types.hpp"

namespace degmill::ui {

class ModelSizeDialog : public QDialog {
    Q_OBJECT

public:
    explicit ModelSizeDialog(QWidget* parent = nullptr,
                             const core::StockMaterial& currentStock = {});
    ~ModelSizeDialog() override = default;

    [[nodiscard]] double getNewWidth() const;
    [[nodiscard]] double getNewHeight() const;
    [[nodiscard]] double getNewThickness() const;
    [[nodiscard]] core::AnchorPosition getAnchor() const;
    [[nodiscard]] int getResolution() const;

private slots:
    void onDimensionsChanged();
    void onResolutionChanged(int value);
    void onUnitToggled();

private:
    void setupUi();

    core::StockMaterial m_currentStock;

    QDoubleSpinBox* m_spinWidth{nullptr};
    QDoubleSpinBox* m_spinHeight{nullptr};
    QDoubleSpinBox* m_spinThickness{nullptr};

    QRadioButton* m_radioMm{nullptr};
    QRadioButton* m_radioInches{nullptr};

    QButtonGroup* m_anchorGroup{nullptr};

    QSlider* m_sliderResolution{nullptr};
    QLabel*  m_labelResolutionValue{nullptr};
};

} // namespace degmill::ui
