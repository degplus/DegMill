// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QRadioButton>
#include <QButtonGroup>
#include <QCheckBox>
#include "core/Types.hpp"

namespace degmill::ui {

class ModelPositionDialog : public QDialog {
    Q_OBJECT

public:
    explicit ModelPositionDialog(QWidget* parent = nullptr,
                                 core::OriginPosition currentOrigin = core::OriginPosition::BottomLeft);
    ~ModelPositionDialog() override = default;

    [[nodiscard]] core::OriginPosition getOrigin() const;

private:
    void setupUi();

    core::OriginPosition m_currentOrigin;
    QButtonGroup* m_originGroup{nullptr};
};

} // namespace degmill::ui
