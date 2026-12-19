// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QDialog>
#include <QImage>
#include <QString>
#include <QRadioButton>
#include <QSpinBox>
#include <QCheckBox>
#include <QLabel>
#include "core/Types.hpp"

namespace degmill::ui {

class BitmapImportDialog : public QDialog {
    Q_OBJECT

public:
    enum class SizingMode {
        PhysicalDpi = 0,
        FitToModel = 1,
        CustomDpi = 2
    };

    BitmapImportDialog(const QImage& image,
                       const QString& filePath,
                       const core::StockMaterial& stock,
                       bool isLight,
                       QWidget* parent = nullptr);
    ~BitmapImportDialog() override = default;

    [[nodiscard]] SizingMode sizingMode() const noexcept;
    [[nodiscard]] double customDpi() const noexcept;
    [[nodiscard]] bool centerInModel() const noexcept;
    [[nodiscard]] double detectedDpiX() const noexcept { return m_detectedDpiX; }
    [[nodiscard]] double detectedDpiY() const noexcept { return m_detectedDpiY; }
    [[nodiscard]] bool hasNativeDpi() const noexcept { return m_hasNativeDpi; }

    [[nodiscard]] core::BitmapLayer buildBitmapLayer() const;

private:
    void setupUi(bool isLight);
    void updateCalculatedLabels();

    QImage              m_image;
    QString             m_filePath;
    core::StockMaterial m_stock;
    double              m_detectedDpiX{96.0};
    double              m_detectedDpiY{96.0};
    bool                m_hasNativeDpi{false};

    QRadioButton*       m_rbPhysicalDpi{nullptr};
    QRadioButton*       m_rbFitModel{nullptr};
    QRadioButton*       m_rbCustomDpi{nullptr};
    QLabel*             m_lblPhysicalSize{nullptr};
    QLabel*             m_lblFitSize{nullptr};
    QLabel*             m_lblCustomSize{nullptr};
    QSpinBox*           m_spinCustomDpi{nullptr};
    QCheckBox*          m_chkCenterModel{nullptr};
};

} // namespace degmill::ui
