// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "BitmapImportDialog.hpp"
#include "core/AppSettings.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QPushButton>
#include <QFileInfo>
#include <QPixmap>
#include <cmath>
#include <algorithm>

namespace degmill::ui {

namespace {

double cleanDpiValue(int dotsPerMeter) {
    if (dotsPerMeter <= 0) return 0.0;
    const double raw = static_cast<double>(dotsPerMeter) * 0.0254;
    const double rounded = std::round(raw);
    if (std::abs(raw - rounded) < 0.6 && rounded >= 10.0) {
        return rounded;
    }
    return raw;
}

bool isLikelyScannerDpi(double dpi) {
    if (dpi < 10.0) return false;
    // Common screen-default DPIs (72 / 96) usually come from web/screenshots rather than physical scans
    return std::abs(dpi - 72.0) > 1.5 && std::abs(dpi - 96.0) > 1.5;
}

} // namespace

BitmapImportDialog::BitmapImportDialog(const QImage& image,
                                       const QString& filePath,
                                       const core::StockMaterial& stock,
                                       bool isLight,
                                       QWidget* parent)
    : QDialog(parent)
    , m_image(image)
    , m_filePath(filePath)
    , m_stock(stock) {
    setWindowTitle(tr("Import Bitmap Image — Sizing & DPI"));
    setModal(true);
    setMinimumWidth(420);

    const double dx = cleanDpiValue(m_image.dotsPerMeterX());
    const double dy = cleanDpiValue(m_image.dotsPerMeterY());
    if (dx >= 10.0 && dy >= 10.0) {
        m_detectedDpiX = dx;
        m_detectedDpiY = dy;
        m_hasNativeDpi = isLikelyScannerDpi(dx) && isLikelyScannerDpi(dy);
    } else if (dx >= 10.0 || dy >= 10.0) {
        const double single = std::max(dx, dy);
        m_detectedDpiX = single;
        m_detectedDpiY = single;
        m_hasNativeDpi = isLikelyScannerDpi(single);
    } else {
        m_detectedDpiX = 96.0;
        m_detectedDpiY = 96.0;
        m_hasNativeDpi = false;
    }

    setupUi(isLight);
    updateCalculatedLabels();
}

void BitmapImportDialog::setupUi(bool isLight) {
    const QString bgWin    = isLight ? QStringLiteral("#F4F4F6") : QStringLiteral("#141416");
    const QString bgCard   = isLight ? QStringLiteral("#FFFFFF") : QStringLiteral("#18181B");
    const QString bgInput  = isLight ? QStringLiteral("#FFFFFF") : QStringLiteral("#101013");
    const QString bgHover  = isLight ? QStringLiteral("#EEEEEE") : QStringLiteral("#2A2A2E");
    const QString bgDis    = isLight ? QStringLiteral("#F1F5F9") : QStringLiteral("#141416");
    const QString border   = isLight ? QStringLiteral("#CBD5E1") : QStringLiteral("#38383C");
    const QString txtMain  = isLight ? QStringLiteral("#18181B") : QStringLiteral("#E4E4E7");
    const QString txtMuted = isLight ? QStringLiteral("#64748B") : QStringLiteral("#A1A1AA");
    const QString txtDis   = isLight ? QStringLiteral("#94A3B8") : QStringLiteral("#52525B");

    setStyleSheet(QStringLiteral(
        "QDialog { background-color: %1; color: %5; }"
        "QLabel { color: %5; font-size: 12px; }"
        "QFrame#PreviewCard { background-color: %2; border: 1px solid %4; border-radius: 6px; }"
        "QFrame#OptionCard { background-color: %2; border: 1px solid %4; border-radius: 6px; }"
        "QRadioButton { color: %5; font-size: 12px; font-weight: 600; spacing: 8px; }"
        "QCheckBox { color: %5; font-size: 12px; spacing: 8px; }"
        "QSpinBox { background-color: %3; color: %5; border: 1px solid %4; border-radius: 4px; padding: 3px 6px; font-size: 12px; }"
        "QSpinBox:focus { border-color: #D97724; }"
        "QSpinBox:disabled { background-color: %7; color: %8; border-color: %4; }"
        "QPushButton { background-color: %2; color: %5; border: 1px solid %4; border-radius: 4px; padding: 6px 14px; font-size: 12px; font-weight: 600; }"
        "QPushButton:hover { background-color: %6; border-color: #D97724; }"
        "QPushButton#BtnPrimary { background-color: #D97724; color: #FFFFFF; border-color: #D97724; }"
        "QPushButton#BtnPrimary:hover { background-color: #E58430; }"
    ).arg(bgWin, bgCard, bgInput, border, txtMain, bgHover, bgDis, txtDis));

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(14, 14, 14, 14);
    mainLayout->setSpacing(10);

    // Header preview card
    auto* previewCard = new QFrame(this);
    previewCard->setObjectName(QStringLiteral("PreviewCard"));
    auto* previewLay = new QHBoxLayout(previewCard);
    previewLay->setContentsMargins(10, 10, 10, 10);
    previewLay->setSpacing(12);

    auto* thumbLbl = new QLabel(previewCard);
    thumbLbl->setFixedSize(60, 72);
    thumbLbl->setAlignment(Qt::AlignCenter);
    thumbLbl->setStyleSheet(QStringLiteral("background-color: #FFFFFF; border: 1px solid %1; border-radius: 4px;").arg(border));
    if (!m_image.isNull()) {
        thumbLbl->setPixmap(QPixmap::fromImage(m_image.scaled(54, 66, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }
    previewLay->addWidget(thumbLbl);

    auto* infoLay = new QVBoxLayout();
    infoLay->setSpacing(3);
    const QString baseName = QFileInfo(m_filePath).fileName();
    auto* lblName = new QLabel(baseName.isEmpty() ? tr("Imported Image") : baseName, previewCard);
    lblName->setStyleSheet(QStringLiteral("font-weight: 700; font-size: 13px;"));
    infoLay->addWidget(lblName);

    auto* lblPixels = new QLabel(
        tr("Resolution: %1 x %2 px").arg(m_image.width()).arg(m_image.height()), previewCard);
    lblPixels->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(txtMuted));
    infoLay->addWidget(lblPixels);

    const QString dpiText = m_hasNativeDpi
        ? tr("Detected DPI: %1 x %2 DPI").arg(m_detectedDpiX, 0, 'f', 0).arg(m_detectedDpiY, 0, 'f', 0)
        : tr("No physical scanner DPI metadata (default %1 DPI)").arg(m_detectedDpiX, 0, 'f', 0);
    auto* lblDpi = new QLabel(dpiText, previewCard);
    lblDpi->setStyleSheet(m_hasNativeDpi && isLikelyScannerDpi(m_detectedDpiX)
        ? QStringLiteral("color: #D97724; font-weight: 700; font-size: 11px;")
        : QStringLiteral("color: %1; font-size: 11px;").arg(txtMuted));
    infoLay->addWidget(lblDpi);
    infoLay->addStretch(1);
    previewLay->addLayout(infoLay, 1);
    mainLayout->addWidget(previewCard);

    // Sizing options
    auto makeOptionCard = [&](QRadioButton* rb, QWidget* extraWidget) {
        auto* card = new QFrame(this);
        card->setObjectName(QStringLiteral("OptionCard"));
        auto* v = new QVBoxLayout(card);
        v->setContentsMargins(10, 8, 10, 8);
        v->setSpacing(4);
        v->addWidget(rb);
        if (extraWidget) {
            auto* indent = new QHBoxLayout();
            indent->setContentsMargins(22, 0, 0, 0);
            indent->addWidget(extraWidget);
            v->addLayout(indent);
        }
        return card;
    };

    m_rbPhysicalDpi = new QRadioButton(tr("Original Physical Size (1:1 Scanner)"), this);
    m_lblPhysicalSize = new QLabel(this);
    m_lblPhysicalSize->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(txtMuted));
    mainLayout->addWidget(makeOptionCard(m_rbPhysicalDpi, m_lblPhysicalSize));

    m_rbFitModel = new QRadioButton(tr("Fit to Model Bounds (Proportional)"), this);
    m_lblFitSize = new QLabel(this);
    m_lblFitSize->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(txtMuted));
    mainLayout->addWidget(makeOptionCard(m_rbFitModel, m_lblFitSize));

    m_rbCustomDpi = new QRadioButton(tr("Custom DPI Override"), this);
    auto* customRow = new QWidget(this);
    auto* customLay = new QHBoxLayout(customRow);
    customLay->setContentsMargins(0, 0, 0, 0);
    customLay->setSpacing(8);
    m_spinCustomDpi = new QSpinBox(customRow);
    m_spinCustomDpi->setRange(10, 4800);
    m_spinCustomDpi->setValue(m_hasNativeDpi ? static_cast<int>(std::round(m_detectedDpiX)) : 300);
    m_spinCustomDpi->setSuffix(QStringLiteral(" DPI"));
    m_spinCustomDpi->setFixedWidth(105);
    m_lblCustomSize = new QLabel(customRow);
    m_lblCustomSize->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(txtMuted));
    customLay->addWidget(m_spinCustomDpi);
    customLay->addWidget(m_lblCustomSize, 1);
    mainLayout->addWidget(makeOptionCard(m_rbCustomDpi, customRow));

    if (m_hasNativeDpi && isLikelyScannerDpi(m_detectedDpiX)) {
        m_rbPhysicalDpi->setChecked(true);
    } else {
        m_rbFitModel->setChecked(true);
    }

    m_chkCenterModel = new QCheckBox(tr("Center imported bitmap in model"), this);
    m_chkCenterModel->setChecked(true);
    mainLayout->addWidget(m_chkCenterModel);

    // Buttons
    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch(1);
    auto* btnCancel = new QPushButton(tr("Cancel"), this);
    auto* btnImport = new QPushButton(tr("Import Image"), this);
    btnImport->setObjectName(QStringLiteral("BtnPrimary"));
    btnImport->setDefault(true);
    btnRow->addWidget(btnCancel);
    btnRow->addWidget(btnImport);
    mainLayout->addLayout(btnRow);

    connect(m_rbPhysicalDpi, &QRadioButton::toggled, this, &BitmapImportDialog::updateCalculatedLabels);
    connect(m_rbFitModel, &QRadioButton::toggled, this, &BitmapImportDialog::updateCalculatedLabels);
    connect(m_rbCustomDpi, &QRadioButton::toggled, this, &BitmapImportDialog::updateCalculatedLabels);
    connect(m_spinCustomDpi, qOverload<int>(&QSpinBox::valueChanged), this, &BitmapImportDialog::updateCalculatedLabels);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnImport, &QPushButton::clicked, this, &QDialog::accept);
}

void BitmapImportDialog::updateCalculatedLabels() {
    const core::Unit u = core::AppSettings::instance().data().displayUnit;
    const int dec = core::AppSettings::decimalsForUnit(u);
    const QString sfx = core::AppSettings::suffixForUnit(u);

    const double physW = (m_image.width() * 25.4) / std::max(1.0, m_detectedDpiX);
    const double physH = (m_image.height() * 25.4) / std::max(1.0, m_detectedDpiY);
    if (m_lblPhysicalSize) {
        m_lblPhysicalSize->setText(
            tr("Dimensions: %1 x %2%3 (%4 DPI)")
                .arg(core::AppSettings::mmToUnit(physW, u), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(physH, u), 0, 'f', dec)
                .arg(sfx)
                .arg(m_detectedDpiX, 0, 'f', 0));
    }

    core::BitmapLayer fitTemp;
    fitTemp.image = m_image;
    fitTemp.fitToBounds(m_stock.physicalBounds(), true);
    if (m_lblFitSize) {
        m_lblFitSize->setText(
            tr("Fitted inside %1 x %2%5 stock -> %3 x %4%5")
                .arg(core::AppSettings::mmToUnit(m_stock.width, u), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(m_stock.height, u), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(fitTemp.widthMm, u), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(fitTemp.heightMm, u), 0, 'f', dec)
                .arg(sfx));
    }

    const int custom = m_spinCustomDpi ? m_spinCustomDpi->value() : 300;
    const double custW = (m_image.width() * 25.4) / std::max(1, custom);
    const double custH = (m_image.height() * 25.4) / std::max(1, custom);
    if (m_lblCustomSize) {
        m_lblCustomSize->setText(
            tr("-> %1 x %2%3")
                .arg(core::AppSettings::mmToUnit(custW, u), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(custH, u), 0, 'f', dec)
                .arg(sfx));
    }
    if (m_spinCustomDpi) {
        m_spinCustomDpi->setEnabled(m_rbCustomDpi && m_rbCustomDpi->isChecked());
    }
}

BitmapImportDialog::SizingMode BitmapImportDialog::sizingMode() const noexcept {
    if (m_rbCustomDpi && m_rbCustomDpi->isChecked()) return SizingMode::CustomDpi;
    if (m_rbFitModel && m_rbFitModel->isChecked()) return SizingMode::FitToModel;
    return SizingMode::PhysicalDpi;
}

double BitmapImportDialog::customDpi() const noexcept {
    return m_spinCustomDpi ? static_cast<double>(m_spinCustomDpi->value()) : 300.0;
}

bool BitmapImportDialog::centerInModel() const noexcept {
    return !m_chkCenterModel || m_chkCenterModel->isChecked();
}

core::BitmapLayer BitmapImportDialog::buildBitmapLayer() const {
    core::BitmapLayer layer;
    const QString baseName = QFileInfo(m_filePath).completeBaseName();
    layer.name = baseName.isEmpty() ? std::string("Bitmap Layer") : baseName.toStdString();
    layer.visible = true;
    layer.opacity = 1.0;
    layer.contrast = 1.0;
    layer.image = m_image;
    layer.rotationDeg = 0.0;
    layer.keepAspectRatio = true;
    layer.hasNativeDpi = m_hasNativeDpi;

    const auto bounds = m_stock.physicalBounds();
    switch (sizingMode()) {
        case SizingMode::PhysicalDpi:
            layer.applyDpiScale(m_detectedDpiX, m_detectedDpiY);
            break;
        case SizingMode::CustomDpi:
            layer.sourceDpiX = customDpi();
            layer.sourceDpiY = customDpi();
            layer.applyDpiScale(layer.sourceDpiX, layer.sourceDpiY);
            break;
        case SizingMode::FitToModel:
            layer.sourceDpiX = m_detectedDpiX;
            layer.sourceDpiY = m_detectedDpiY;
            layer.fitToBounds(bounds, true);
            break;
    }

    if (centerInModel()) {
        layer.centerInBounds(bounds);
    } else if (bounds.isValid) {
        layer.originX = bounds.minPoint.x;
        layer.originY = bounds.minPoint.y;
    }
    return layer;
}

} // namespace degmill::ui
