// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QDoubleSpinBox>
#include <QRadioButton>
#include <QLabel>
#include "core/Types.hpp"

namespace degmill::ui {

class ModelAddBorderDialog : public QDialog {
    Q_OBJECT

public:
    explicit ModelAddBorderDialog(QWidget* parent = nullptr,
                                  const core::StockMaterial& currentStock = {});
    ~ModelAddBorderDialog() override = default;

    [[nodiscard]] double leftBorder() const;
    [[nodiscard]] double rightBorder() const;
    [[nodiscard]] double topBorder() const;
    [[nodiscard]] double bottomBorder() const;

private slots:
    void onModeChanged();
    void onBorderValuesChanged();

private:
    void setupUi();
    void updatePreview();

    core::StockMaterial m_currentStock;

    QRadioButton*   m_radioSymmetrical{nullptr};
    QRadioButton*   m_radioIndividual{nullptr};

    QDoubleSpinBox* m_spinSymmetric{nullptr};
    QDoubleSpinBox* m_spinLeft{nullptr};
    QDoubleSpinBox* m_spinRight{nullptr};
    QDoubleSpinBox* m_spinTop{nullptr};
    QDoubleSpinBox* m_spinBottom{nullptr};

    QLabel*         m_labelCurrentSize{nullptr};
    QLabel*         m_labelNewSize{nullptr};
};

} // namespace degmill::ui
