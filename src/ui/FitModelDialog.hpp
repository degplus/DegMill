// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QDoubleSpinBox>
#include <QRadioButton>
#include "core/Types.hpp"

namespace degmill::ui {

class FitModelDialog : public QDialog {
    Q_OBJECT

public:
    explicit FitModelDialog(QWidget* parent = nullptr,
                            bool hasSelection = false,
                            core::Unit unit = core::Unit::Millimeters);
    ~FitModelDialog() override = default;

    [[nodiscard]] double getMargin() const;
    [[nodiscard]] bool isSelectedOnly() const;

private:
    void setupUi(bool hasSelection, core::Unit unit);

    QDoubleSpinBox* m_spinMargin{nullptr};
    QRadioButton*   m_radioAllVectors{nullptr};
    QRadioButton*   m_radioSelectedVectors{nullptr};
};

} // namespace degmill::ui
