// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "LegacyArtImportDialog.hpp"
#include "core/AppSettings.hpp"
#include <QApplication>
#include <QPalette>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QPushButton>
#include <QFileInfo>
#include <QImage>
#include <QPixmap>
#include <QPainter>
#include <QSettings>

namespace degmill::ui {

LegacyArtImportDialog::LegacyArtImportDialog(
    QWidget* parent,
    const QString& filePath,
    const io::LegacyArtModelInfo& info,
    LegacyArtImportMode mode
) : QDialog(parent),
    m_filePath(filePath),
    m_info(info),
    m_mode(mode) {
    setupUi();
}

void LegacyArtImportDialog::setupUi() {
    setWindowTitle(tr("Legacy .art Import Assistant"));
    setMinimumWidth(560);
    const bool isLight = QApplication::palette().color(QPalette::Window).lightness() > 128;
    const QString textPrimary = isLight ? QStringLiteral("#18181B") : QStringLiteral("#E4E4E7");
    const QString textMuted = isLight ? QStringLiteral("#52525B") : QStringLiteral("#A1A1AA");
    const QString surfaceBg = isLight ? QStringLiteral("#F8FAFC") : QStringLiteral("#18181B");
    const QString borderCol = isLight ? QStringLiteral("#CBD5E1") : QStringLiteral("#3D3D3D");
    const QString accentCol = isLight ? QStringLiteral("#D97724") : QStringLiteral("#FF8C00");

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(14);
    mainLayout->setContentsMargins(16, 16, 16, 16);

    // --- Header Section: File Info & Thumbnail ---
    auto* headerWidget = new QWidget(this);
    auto* headerLayout = new QHBoxLayout(headerWidget);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(14);

    // Preview thumbnail or icon
    auto* previewLabel = new QLabel(headerWidget);
    previewLabel->setFixedSize(130, 130);
    previewLabel->setStyleSheet(QStringLiteral(
        "QLabel { background-color: %1; border: 1px solid %2; border-radius: 6px; }"
    ).arg(surfaceBg, borderCol));
    previewLabel->setAlignment(Qt::AlignCenter);

    if (m_info.hasPreview && m_info.previewBgraData.size() == 256 * 256 * 4) {
        previewLabel->setStyleSheet(QStringLiteral(
            "QLabel { background-color: #ffffff; border: 1px solid %1; border-radius: 6px; padding: 2px; }"
        ).arg(borderCol));
        QImage previewImg(
            m_info.previewBgraData.data(),
            256, 256,
            256 * 4,
            QImage::Format_RGB32
        );
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
        QImage uprightImg = previewImg.flipped(Qt::Vertical);
#else
        QImage uprightImg = previewImg.mirrored(false, true);
#endif
        previewLabel->setPixmap(QPixmap::fromImage(uprightImg).scaled(
            120, 120, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    } else {
        // Fallback CAD icon
        QPixmap iconPix(120, 120);
        iconPix.fill(Qt::transparent);
        QPainter p(&iconPix);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(isLight ? QColor(2, 132, 199, 180) : QColor(0, 255, 255, 160), 2, Qt::DashLine));
        p.drawRect(15, 15, 90, 90);
        p.setPen(QPen(isLight ? QColor(24, 24, 27, 210) : QColor(255, 255, 255, 200), 2));
        p.drawLine(15, 15, 105, 105);
        p.drawLine(15, 105, 105, 15);
        p.drawText(iconPix.rect(), Qt::AlignCenter, QStringLiteral(".ART"));
        previewLabel->setPixmap(iconPix);
    }
    headerLayout->addWidget(previewLabel);

    // File details metadata
    auto* metaWidget = new QWidget(headerWidget);
    auto* metaLayout = new QVBoxLayout(metaWidget);
    metaLayout->setContentsMargins(0, 0, 0, 0);
    metaLayout->setSpacing(4);

    const QString fileName = QFileInfo(m_filePath).fileName();
    auto* titleLabel = new QLabel(fileName, metaWidget);
    titleLabel->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: bold; color: %1;").arg(textPrimary));
    metaLayout->addWidget(titleLabel);

    QString verText = QString::fromStdString(m_info.version);
    if (verText.isEmpty()) verText = tr("Legacy .art Project");
    auto* verLabel = new QLabel(tr("Format: ") + verText, metaWidget);
    verLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(accentCol));
    metaLayout->addWidget(verLabel);

    auto* metaGrid = new QGridLayout();
    metaGrid->setContentsMargins(0, 6, 0, 0);
    metaGrid->setHorizontalSpacing(10);
    metaGrid->setVerticalSpacing(3);

    metaGrid->addWidget(new QLabel(tr("Sheet Dimensions:"), metaWidget), 0, 0);
    auto* dimVal = new QLabel(QString::asprintf("%.1f × %.1f mm", m_info.physicalWidthMm, m_info.physicalHeightMm), metaWidget);
    dimVal->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(textPrimary));
    metaGrid->addWidget(dimVal, 0, 1);

    metaGrid->addWidget(new QLabel(tr("Stock Thickness:"), metaWidget), 1, 0);
    auto* thickVal = new QLabel(QString::asprintf("%.1f mm", m_info.thicknessMm), metaWidget);
    thickVal->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(textPrimary));
    metaGrid->addWidget(thickVal, 1, 1);

    metaGrid->addWidget(new QLabel(tr("Machining Origin:"), metaWidget), 2, 0);
    QString originStr = (m_info.originPosition == core::OriginPosition::Center)
        ? tr("Center (X=0, Y=0)")
        : tr("Bottom-Left (X=0, Y=0)");
    auto* originVal = new QLabel(originStr, metaWidget);
    originVal->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(textPrimary));
    metaGrid->addWidget(originVal, 2, 1);

    metaGrid->addWidget(new QLabel(tr("Grid Resolution:"), metaWidget), 3, 0);
    auto* resVal = new QLabel(QString::asprintf("%d × %d pts", m_info.widthPoints, m_info.heightPoints), metaWidget);
    metaGrid->addWidget(resVal, 3, 1);

    metaLayout->addLayout(metaGrid);
    metaLayout->addStretch();
    headerLayout->addWidget(metaWidget, 1);
    mainLayout->addWidget(headerWidget);

    // --- Layers Summary Tag Bar ---
    if (!m_info.layerNames.empty()) {
        auto* layerBox = new QGroupBox(tr("Vector Layers Detected in File"), this);
        auto* layerLay = new QVBoxLayout(layerBox);
        QString layersText;
        for (size_t i = 0; i < m_info.layerNames.size(); ++i) {
            if (i > 0) layersText += QStringLiteral("  •  ");
            layersText += QString::fromStdString(m_info.layerNames[i]);
        }
        auto* layerLabel = new QLabel(layersText, layerBox);
        layerLabel->setWordWrap(true);
        layerLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(textMuted));
        layerLay->addWidget(layerLabel);
        mainLayout->addWidget(layerBox);
    }

    // --- Component Selection Group ---
    auto* compGroup = new QGroupBox(tr("Select Components to Import"), this);
    auto* compLayout = new QVBoxLayout(compGroup);
    compLayout->setSpacing(10);

    m_chkModelSetup = new QCheckBox(
        tr("Sheet Dimensions && Origin (Sets up active material workspace)"),
        compGroup
    );
    if (m_mode == LegacyArtImportMode::VectorImportOnly) {
        m_chkModelSetup->setChecked(false);
        m_chkModelSetup->setEnabled(false);
        m_chkModelSetup->setText(tr(
            "Sheet Dimensions && Origin (Disabled: Preserves active project material)"
        ));
    } else {
        m_chkModelSetup->setChecked(true);
    }
    compLayout->addWidget(m_chkModelSetup);

    m_chkVectors = new QCheckBox(
        tr("2D Vector Geometry (Contours, Polylines, Bulge Arcs && Layers)"),
        compGroup
    );
    m_chkVectors->setChecked(true);
    compLayout->addWidget(m_chkVectors);

    m_chkRelief = new QCheckBox(
        tr("3D Relief Matrix (Front && Back Relief Layers)"),
        compGroup
    );
    m_chkRelief->setChecked(m_info.hasRelief && m_mode == LegacyArtImportMode::FullProjectOpen);
    if (!m_info.hasRelief) {
        m_chkRelief->setText(tr("3D Relief Matrix (No 3D relief data detected in project)"));
        m_chkRelief->setEnabled(false);
    }
    compLayout->addWidget(m_chkRelief);

    m_chkToolpaths = new QCheckBox(
        tr("CNC Toolpaths && Strategies (Milling and drilling parameters)"),
        compGroup
    );
    m_chkToolpaths->setChecked(m_info.hasToolpaths && m_mode == LegacyArtImportMode::FullProjectOpen);
    if (!m_info.hasToolpaths) {
        m_chkToolpaths->setText(tr("CNC Toolpaths (No toolpath data detected in project)"));
        m_chkToolpaths->setEnabled(false);
    }
    compLayout->addWidget(m_chkToolpaths);

    mainLayout->addWidget(compGroup);

    // Preference checkbox
    m_chkAlwaysShow = new QCheckBox(
        tr("Always show Import Assistant when opening legacy .art files"),
        this
    );
    m_chkAlwaysShow->setChecked(isAssistantEnabled());
    m_chkAlwaysShow->setStyleSheet(QStringLiteral("color: %1; font-size: 11px; margin-top: 4px;").arg(textMuted));
    mainLayout->addWidget(m_chkAlwaysShow);

    // --- Action Buttons ---
    auto* btnRow = new QHBoxLayout();
    btnRow->setSpacing(10);

    auto* btnOpenAll = new QPushButton(
        (m_mode == LegacyArtImportMode::VectorImportOnly) ? tr("Import All") : tr("Open All"),
        this
    );
    btnOpenAll->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: #FF8C00; color: #ffffff; border: 1px solid #FFA726; border-radius: 4px; }"
        "QPushButton:hover { background-color: #E07B00; }"
    ));
    connect(btnOpenAll, &QPushButton::clicked, this, &LegacyArtImportDialog::onOpenAllClicked);
    btnRow->addWidget(btnOpenAll);

    auto* btnOpenSelected = new QPushButton(
        (m_mode == LegacyArtImportMode::VectorImportOnly) ? tr("Import Selected") : tr("Open Selected"),
        this
    );
    connect(btnOpenSelected, &QPushButton::clicked, this, &LegacyArtImportDialog::onOpenSelectedClicked);
    btnRow->addWidget(btnOpenSelected);

    auto* btnCancel = new QPushButton(tr("Cancel"), this);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    btnRow->addWidget(btnCancel);

    mainLayout->addLayout(btnRow);
}

void LegacyArtImportDialog::onOpenAllClicked() {
    m_selectedModelSetup = (m_mode != LegacyArtImportMode::VectorImportOnly);
    m_selectedVectors = true;
    m_selectedRelief = m_info.hasRelief;
    m_selectedToolpaths = m_info.hasToolpaths;

    setAssistantEnabled(m_chkAlwaysShow->isChecked());
    accept();
}

void LegacyArtImportDialog::onOpenSelectedClicked() {
    m_selectedModelSetup = m_chkModelSetup->isChecked();
    m_selectedVectors = m_chkVectors->isChecked();
    m_selectedRelief = m_chkRelief->isChecked();
    m_selectedToolpaths = m_chkToolpaths->isChecked();

    setAssistantEnabled(m_chkAlwaysShow->isChecked());
    accept();
}

bool LegacyArtImportDialog::importModelSetup() const {
    return m_selectedModelSetup;
}

bool LegacyArtImportDialog::importVectors() const {
    return m_selectedVectors;
}

bool LegacyArtImportDialog::importRelief() const {
    return m_selectedRelief;
}

bool LegacyArtImportDialog::importToolpaths() const {
    return m_selectedToolpaths;
}

bool LegacyArtImportDialog::isAssistantEnabled() {
    QSettings settings = core::AppSettings::createSettings();
    return settings.value(QStringLiteral("legacyArt/showImportAssistant"), true).toBool();
}

void LegacyArtImportDialog::setAssistantEnabled(bool enabled) {
    QSettings settings = core::AppSettings::createSettings();
    settings.setValue(QStringLiteral("legacyArt/showImportAssistant"), enabled);
}

} // namespace degmill::ui
