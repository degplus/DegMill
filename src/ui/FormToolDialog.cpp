// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "FormToolDialog.hpp"

#include "cam/CamEngine.hpp"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QScrollArea>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace degmill::ui {

// ============================================================================
// FormToolPreviewWidget
// ============================================================================

FormToolPreviewWidget::FormToolPreviewWidget(QWidget* parent)
    : QWidget(parent) {
    setMinimumSize(230, 320);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void FormToolPreviewWidget::setProfileData(const std::vector<db::FormProfileNode>& profile,
                                           double tipDiameter,
                                           double cutHeight,
                                           double outerDiameter,
                                           bool valid,
                                           const QString& errorText,
                                           bool isLight) {
    m_profile = profile;
    m_tipDiameter = tipDiameter;
    m_cutHeight = cutHeight;
    m_outerDiameter = outerDiameter;
    m_valid = valid;
    m_errorText = errorText;
    m_isLight = isLight;
    update();
}

void FormToolPreviewWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int w = width();
    const int h = height();

    const QColor bgCol = m_isLight ? QColor(248, 250, 252) : QColor(20, 20, 22);
    const QColor borderCol = m_isLight ? QColor(203, 213, 225) : QColor(56, 56, 60);
    const QColor axisCol = m_isLight ? QColor(148, 163, 184, 160) : QColor(113, 113, 122, 160);
    const QColor dimCol = m_isLight ? QColor(2, 132, 199) : QColor(56, 189, 248);
    const QColor textCol = m_isLight ? QColor(24, 24, 27) : QColor(228, 228, 231);

    p.fillRect(rect(), bgCol);
    p.setPen(QPen(borderCol, 1.0));
    p.drawRect(0, 0, w - 1, h - 1);

    const double cx = w * 0.5;

    if (!m_valid || m_profile.size() < 2 || m_outerDiameter <= 0.0 || m_cutHeight <= 0.0) {
        p.setPen(m_isLight ? QColor(185, 28, 28) : QColor(248, 113, 113));
        QFont f = p.font();
        f.setPointSize(9);
        f.setBold(true);
        p.setFont(f);
        const QString msg = m_errorText.isEmpty()
            ? FormToolDialog::tr("Select an open right half-profile\n(Y+ up, Y- down, X+ outward)")
            : m_errorText;
        p.drawText(rect().adjusted(16, 16, -16, -16), Qt::AlignCenter | Qt::TextWordWrap, msg);
        return;
    }

    db::ToolDefinition tmp;
    tmp.type = db::ToolType::FormTool;
    tmp.tipDiameter = m_tipDiameter;
    tmp.cutHeight = m_cutHeight;
    tmp.formProfile = m_profile;
    const auto sampled = tmp.sampleFormProfile(0.02);
    if (sampled.size() < 2) return;

    const double topPad = 42.0;
    const double botPad = 56.0;
    const double shankH = 44.0;
    const double sidePad = 24.0;

    const double profileBotY = h - botPad;
    const double profileTopY = topPad + shankH;
    const double availH = std::max(40.0, profileBotY - profileTopY);
    const double availHalfW = std::max(30.0, cx - sidePad);

    const double outerR = std::max(0.1, m_outerDiameter * 0.5);
    const double scale = std::min(availHalfW / outerR, availH / m_cutHeight);

    const auto mapXRight = [&](double r) { return cx + r * scale; };
    const auto mapXLeft = [&](double r) { return cx - r * scale; };
    const auto mapY = [&](double z) { return profileBotY - z * scale; };

    const double maxZ = sampled.back().second;
    const double fluteTopScreenY = mapY(maxZ);
    const double shankRadiusPx = std::min(outerR, 6.35) * scale;
    const double shankTopY = std::max(28.0, fluteTopScreenY - shankH);

    // Subtle centerline axis (r = 0)
    p.setPen(QPen(axisCol, 1.0, Qt::DashDotLine));
    p.drawLine(QPointF(cx, 18.0), QPointF(cx, profileBotY + 18.0));

    // Shank
    QLinearGradient shankGrad(cx - shankRadiusPx, 0, cx + shankRadiusPx, 0);
    shankGrad.setColorAt(0.0, QColor(90, 95, 102));
    shankGrad.setColorAt(0.35, QColor(195, 200, 210));
    shankGrad.setColorAt(0.75, QColor(150, 155, 165));
    shankGrad.setColorAt(1.0, QColor(70, 75, 82));
    p.setPen(QPen(QColor(35, 38, 42), 1.3));
    p.setBrush(shankGrad);
    p.drawRoundedRect(QRectF(cx - shankRadiusPx, shankTopY, 2.0 * shankRadiusPx, fluteTopScreenY - shankTopY), 2.0, 2.0);

    // Revolved cutter body (mirrored left + primary right half-profile)
    const double fullHalfW = outerR * scale;
    QLinearGradient bodyGrad(cx - fullHalfW, 0, cx + fullHalfW, 0);
    bodyGrad.setColorAt(0.0, QColor(150, 105, 30));
    bodyGrad.setColorAt(0.28, QColor(242, 198, 102));
    bodyGrad.setColorAt(0.68, QColor(217, 119, 36));
    bodyGrad.setColorAt(1.0, QColor(135, 78, 22));

    QPainterPath cutterPath;
    cutterPath.moveTo(mapXLeft(sampled.back().first), mapY(sampled.back().second));
    cutterPath.lineTo(mapXRight(sampled.back().first), mapY(sampled.back().second));
    for (auto it = sampled.rbegin(); it != sampled.rend(); ++it) {
        cutterPath.lineTo(mapXRight(it->first), mapY(it->second));
    }
    for (const auto& pt : sampled) {
        cutterPath.lineTo(mapXLeft(pt.first), mapY(pt.second));
    }
    cutterPath.closeSubpath();

    p.setPen(QPen(QColor(45, 32, 15), 1.4));
    p.setBrush(bodyGrad);
    p.drawPath(cutterPath);

    // Highlight active right half-profile curve in crisp amber
    QPainterPath rightEdgePath;
    rightEdgePath.moveTo(mapXRight(sampled.front().first), mapY(sampled.front().second));
    for (size_t i = 1; i < sampled.size(); ++i) {
        rightEdgePath.lineTo(mapXRight(sampled[i].first), mapY(sampled[i].second));
    }
    p.setPen(QPen(QColor(217, 119, 36), 2.4));
    p.setBrush(Qt::NoBrush);
    p.drawPath(rightEdgePath);

    // Dimension Callouts
    QFont font = p.font();
    font.setPointSize(8);
    font.setBold(true);
    p.setFont(font);

    // Outer diameter callout at top
    const double outerLeftX = mapXLeft(outerR);
    const double outerRightX = mapXRight(outerR);
    const double topDimY = 20.0;
    p.setPen(QPen(dimCol, 1.2));
    p.drawLine(QPointF(outerLeftX, topDimY), QPointF(outerRightX, topDimY));
    p.drawLine(QPointF(outerLeftX, topDimY - 4.0), QPointF(outerLeftX, topDimY + 4.0));
    p.drawLine(QPointF(outerRightX, topDimY - 4.0), QPointF(outerRightX, topDimY + 4.0));

    QColor dashCol = dimCol;
    dashCol.setAlpha(110);
    p.setPen(QPen(dashCol, 1.0, Qt::DashLine));
    p.drawLine(QPointF(outerLeftX, topDimY), QPointF(outerLeftX, fluteTopScreenY));
    p.drawLine(QPointF(outerRightX, topDimY), QPointF(outerRightX, fluteTopScreenY));

    p.setPen(textCol);
    p.drawText(QRectF(0, 2, w, 15), Qt::AlignCenter,
               FormToolDialog::tr("D: %1 mm").arg(m_outerDiameter, 0, 'f', 2));

    // Tip & Height callout at bottom
    p.setPen(m_isLight ? QColor(21, 128, 61) : QColor(130, 255, 160));
    p.drawText(QRectF(8, h - 38, w - 16, 16), Qt::AlignCenter,
               FormToolDialog::tr("Tip d: %1 mm  |  Cut H: %2 mm")
                   .arg(m_tipDiameter, 0, 'f', 2)
                   .arg(m_cutHeight, 0, 'f', 2));

    font.setBold(false);
    p.setFont(font);
    p.setPen(axisCol);
    p.drawText(QRectF(8, h - 20, w - 16, 16), Qt::AlignCenter,
               FormToolDialog::tr("Right half-profile highlighted"));
}

// ============================================================================
// FormToolDialog
// ============================================================================

FormToolDialog::FormToolDialog(const core::Polyline& sourcePolyline,
                               bool isLightTheme,
                               QWidget* parent,
                               const std::vector<std::string>& existingGroups)
    : QDialog(parent)
    , m_sourcePoly(sourcePolyline)
    , m_isLight(isLightTheme) {
    setWindowTitle(tr("Create Custom Form Tool"));
    setModal(true);
    resize(720, 520);

    setupUi(existingGroups);
    applyTheme(m_isLight);
    rebuildProfileFromVector();
}

void FormToolDialog::setupUi(const std::vector<std::string>& existingGroups) {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    auto* bodyRow = new QHBoxLayout();
    bodyRow->setSpacing(12);

    // Left column: Profile Preview card
    auto* leftCol = new QVBoxLayout();
    leftCol->setSpacing(6);
    auto* lblPreviewHdr = new QLabel(tr("REVOLVED PROFILE PREVIEW"), this);
    lblPreviewHdr->setObjectName(QStringLiteral("SectionHeader"));
    leftCol->addWidget(lblPreviewHdr);

    m_previewWidget = new FormToolPreviewWidget(this);
    leftCol->addWidget(m_previewWidget, 1);

    m_lblStatusBanner = new QLabel(this);
    m_lblStatusBanner->setObjectName(QStringLiteral("StatusBanner"));
    m_lblStatusBanner->setWordWrap(true);
    leftCol->addWidget(m_lblStatusBanner);

    bodyRow->addLayout(leftCol, 1);

    // Right column: Tool Geometry & Cutting Parameters
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* rightContainer = new QWidget(scroll);
    rightContainer->setObjectName(QStringLiteral("RightContainer"));
    auto* rightLayout = new QVBoxLayout(rightContainer);
    rightLayout->setContentsMargins(0, 0, 4, 0);
    rightLayout->setSpacing(8);

    auto makeCardHeader = [&](const QString& title) {
        auto* lbl = new QLabel(title, rightContainer);
        lbl->setObjectName(QStringLiteral("SectionHeader"));
        return lbl;
    };

    // Card 1: Tool Identity & Tip Geometry
    rightLayout->addWidget(makeCardHeader(tr("FORM TOOL GEOMETRY")));
    auto* cardGeom = new QWidget(rightContainer);
    cardGeom->setObjectName(QStringLiteral("CardBody"));
    auto* formGeom = new QFormLayout(cardGeom);
    formGeom->setContentsMargins(10, 8, 10, 8);
    formGeom->setSpacing(6);

    m_txtName = new QLineEdit(tr("Custom Form Tool 1"), cardGeom);
    formGeom->addRow(tr("Tool Name:"), m_txtName);

    m_cmbGroup = new QComboBox(cardGeom);
    m_cmbGroup->addItem(tr("(Default: Form Tools)"), QStringLiteral(""));
    for (const auto& g : existingGroups) {
        if (!g.empty()) {
            m_cmbGroup->addItem(QString::fromStdString(g), QString::fromStdString(g));
        }
    }
    formGeom->addRow(tr("Database Group:"), m_cmbGroup);

    m_spnTipDiameter = new QDoubleSpinBox(cardGeom);
    m_spnTipDiameter->setRange(0.0, 100.0);
    m_spnTipDiameter->setDecimals(2);
    m_spnTipDiameter->setSuffix(QStringLiteral(" mm"));
    m_spnTipDiameter->setValue(0.0);
    m_spnTipDiameter->setToolTip(tr(
        "Flat pilot diameter (d_tip) at bottom tip Y-.\n"
        "Set > 0.00 mm if the selected half-profile starts away from centerline X=0."));
    formGeom->addRow(tr("Tip Diameter (d_tip):"), m_spnTipDiameter);

    m_lblDimsSummary = new QLabel(cardGeom);
    m_lblDimsSummary->setWordWrap(true);
    formGeom->addRow(tr("Computed Bounds:"), m_lblDimsSummary);

    rightLayout->addWidget(cardGeom);

    // Card 2: Cutting & Spindle Defaults
    rightLayout->addWidget(makeCardHeader(tr("CUTTING PARAMETERS")));
    auto* cardCut = new QWidget(rightContainer);
    cardCut->setObjectName(QStringLiteral("CardBody"));
    auto* formCut = new QFormLayout(cardCut);
    formCut->setContentsMargins(10, 8, 10, 8);
    formCut->setSpacing(6);

    m_spnToolNumber = new QSpinBox(cardCut);
    m_spnToolNumber->setRange(1, 9999);
    m_spnToolNumber->setValue(10);
    formCut->addRow(tr("Tool Number:"), m_spnToolNumber);

    m_cmbMaterial = new QComboBox(cardCut);
    m_cmbMaterial->addItem(tr("Carbide"), QStringLiteral("Carbide"));
    m_cmbMaterial->addItem(tr("HSS (High-Speed Steel)"), QStringLiteral("HSS (High-Speed Steel)"));
    m_cmbMaterial->addItem(tr("Carbide Brazed Tip"), QStringLiteral("Carbide Brazed Tip"));
    m_cmbMaterial->addItem(tr("Diamond / PCD"), QStringLiteral("Diamond / PCD"));
    formCut->addRow(tr("Material:"), m_cmbMaterial);

    m_spnStepdown = new QDoubleSpinBox(cardCut);
    m_spnStepdown->setRange(0.05, 100.0);
    m_spnStepdown->setDecimals(2);
    m_spnStepdown->setSuffix(QStringLiteral(" mm"));
    m_spnStepdown->setValue(3.0);
    formCut->addRow(tr("Stepdown (Z):"), m_spnStepdown);

    m_spnStepover = new QDoubleSpinBox(cardCut);
    m_spnStepover->setRange(0.05, 100.0);
    m_spnStepover->setDecimals(2);
    m_spnStepover->setSuffix(QStringLiteral(" mm"));
    m_spnStepover->setValue(2.0);
    formCut->addRow(tr("Stepover:"), m_spnStepover);

    m_spnFeedRate = new QDoubleSpinBox(cardCut);
    m_spnFeedRate->setRange(10.0, 30000.0);
    m_spnFeedRate->setDecimals(0);
    m_spnFeedRate->setSuffix(QStringLiteral(" mm/min"));
    m_spnFeedRate->setValue(1800.0);
    formCut->addRow(tr("Feed Rate:"), m_spnFeedRate);

    m_spnPlungeRate = new QDoubleSpinBox(cardCut);
    m_spnPlungeRate->setRange(10.0, 15000.0);
    m_spnPlungeRate->setDecimals(0);
    m_spnPlungeRate->setSuffix(QStringLiteral(" mm/min"));
    m_spnPlungeRate->setValue(600.0);
    formCut->addRow(tr("Plunge Rate:"), m_spnPlungeRate);

    m_spnSpindleSpeed = new QSpinBox(cardCut);
    m_spnSpindleSpeed->setRange(1000, 60000);
    m_spnSpindleSpeed->setSingleStep(500);
    m_spnSpindleSpeed->setSuffix(QStringLiteral(" RPM"));
    m_spnSpindleSpeed->setValue(16000);
    formCut->addRow(tr("Spindle Speed:"), m_spnSpindleSpeed);

    m_txtNotes = new QTextEdit(cardCut);
    m_txtNotes->setPlaceholderText(tr("Optional moulding profile description..."));
    m_txtNotes->setMaximumHeight(54);
    formCut->addRow(tr("Notes:"), m_txtNotes);

    rightLayout->addWidget(cardCut);
    rightLayout->addStretch();

    scroll->setWidget(rightContainer);
    bodyRow->addWidget(scroll, 1);
    mainLayout->addLayout(bodyRow, 1);

    // Dialog footer buttons
    auto* footer = new QHBoxLayout();
    footer->addStretch();
    auto* btnCancel = new QPushButton(tr("Cancel"), this);
    btnCancel->setObjectName(QStringLiteral("BtnSecondary"));
    m_btnSave = new QPushButton(tr("Save Form Tool"), this);
    m_btnSave->setObjectName(QStringLiteral("BtnPrimary"));
    footer->addWidget(btnCancel);
    footer->addWidget(m_btnSave);
    mainLayout->addLayout(footer);

    connect(m_spnTipDiameter, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &FormToolDialog::onTipDiameterChanged);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_btnSave, &QPushButton::clicked, this, &FormToolDialog::onValidateAndAccept);
}

void FormToolDialog::applyTheme(bool isLight) {
    m_isLight = isLight;
    if (isLight) {
        setStyleSheet(QStringLiteral(
            "QDialog, QScrollArea, QWidget#RightContainer { background-color: #FFFFFF; color: #18181B; }"
            "QLabel#SectionHeader {"
            "  background-color: #FFFFFF;"
            "  color: #18181B;"
            "  font-weight: 700;"
            "  font-size: 11px;"
            "  padding: 6px 10px;"
            "  border: 1px solid #CBD5E1;"
            "  border-left: 3px solid #D97724;"
            "  border-radius: 6px;"
            "}"
            "QWidget#CardBody {"
            "  background-color: #FAFAFA;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 6px;"
            "}"
            "QWidget#CardBody QLabel { color: #18181B; background: transparent; border: none; font-size: 12px; }"
            "QWidget#CardBody QLabel:disabled { color: #94A3B8; }"
            "QLabel#StatusBanner {"
            "  background-color: #F1F5F9;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 6px;"
            "  padding: 6px 8px;"
            "  color: #334155;"
            "  font-size: 11px;"
            "}"
            "QLineEdit, QComboBox, QDoubleSpinBox, QSpinBox, QTextEdit {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "  color: #18181B;"
            "  padding: 3px 6px;"
            "}"
            "QLineEdit:focus, QComboBox:focus, QDoubleSpinBox:focus, QSpinBox:focus, QTextEdit:focus {"
            "  border: 1px solid #D97724;"
            "}"
            "QLineEdit:disabled, QComboBox:disabled, QDoubleSpinBox:disabled, QSpinBox:disabled, QTextEdit:disabled {"
            "  background-color: #F1F5F9;"
            "  border: 1px solid #E2E8F0;"
            "  color: #94A3B8;"
            "}"
            "QComboBox QAbstractItemView { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; selection-background-color: #EEEEEE; }"
            "QPushButton#BtnSecondary { background-color: #F8FAFC; border: 1px solid #CBD5E1; color: #18181B; padding: 6px 14px; border-radius: 4px; font-weight: 600; }"
            "QPushButton#BtnSecondary:hover { background-color: #E2E8F0; }"
            "QPushButton#BtnPrimary { background-color: #FFFFFF; border: 1px solid #D97724; color: #18181B; padding: 6px 14px; border-radius: 4px; font-weight: 700; }"
            "QPushButton#BtnPrimary:hover { background-color: #FFF7ED; border-color: #B45309; }"
            "QPushButton#BtnPrimary:disabled { background-color: #F1F5F9; border-color: #E2E8F0; color: #94A3B8; }"
        ));
    } else {
        setStyleSheet(QStringLiteral(
            "QDialog, QScrollArea, QWidget#RightContainer { background-color: #141416; color: #E4E4E7; }"
            "QLabel#SectionHeader {"
            "  background-color: #18181B;"
            "  color: #E4E4E7;"
            "  font-weight: 700;"
            "  font-size: 11px;"
            "  padding: 6px 10px;"
            "  border: 1px solid #38383C;"
            "  border-left: 3px solid #D97724;"
            "  border-radius: 6px;"
            "}"
            "QWidget#CardBody {"
            "  background-color: #18181B;"
            "  border: 1px solid #38383C;"
            "  border-radius: 6px;"
            "}"
            "QWidget#CardBody QLabel { color: #A1A1AA; background: transparent; border: none; font-size: 12px; }"
            "QWidget#CardBody QLabel:disabled { color: #52525B; }"
            "QLabel#StatusBanner {"
            "  background-color: #1F1F23;"
            "  border: 1px solid #38383C;"
            "  border-radius: 6px;"
            "  padding: 6px 8px;"
            "  color: #D4D4D8;"
            "  font-size: 11px;"
            "}"
            "QLineEdit, QComboBox, QDoubleSpinBox, QSpinBox, QTextEdit {"
            "  background-color: #101013;"
            "  border: 1px solid #2E2E33;"
            "  border-radius: 4px;"
            "  color: #F4F4F5;"
            "  padding: 3px 6px;"
            "}"
            "QLineEdit:focus, QComboBox:focus, QDoubleSpinBox:focus, QSpinBox:focus, QTextEdit:focus {"
            "  border: 1px solid #D97724;"
            "}"
            "QLineEdit:disabled, QComboBox:disabled, QDoubleSpinBox:disabled, QSpinBox:disabled, QTextEdit:disabled {"
            "  background-color: #141416;"
            "  border: 1px solid #27272A;"
            "  color: #52525B;"
            "}"
            "QComboBox QAbstractItemView { background-color: #18181B; color: #F4F4F5; border: 1px solid #38383C; selection-background-color: #D97724; }"
            "QPushButton#BtnSecondary { background-color: #222226; border: 1px solid #38383C; color: #E4E4E7; padding: 6px 14px; border-radius: 4px; font-weight: 600; }"
            "QPushButton#BtnSecondary:hover { background-color: #2A2A2E; color: #FFFFFF; }"
            "QPushButton#BtnPrimary { background-color: #222226; border: 1px solid #D97724; color: #F4F4F5; padding: 6px 14px; border-radius: 4px; font-weight: 700; }"
            "QPushButton#BtnPrimary:hover { background-color: #2A2A2F; border-color: #FF8C00; color: #FFFFFF; }"
            "QPushButton#BtnPrimary:disabled { background-color: #18181B; border-color: #27272A; color: #52525B; }"
        ));
    }

    if (m_previewWidget) {
        m_previewWidget->setProfileData(m_extractedNodes,
                                        m_spnTipDiameter ? m_spnTipDiameter->value() : 0.0,
                                        m_cutHeight, m_outerDiameter,
                                        m_profileValid, m_validationError, m_isLight);
    }
}

void FormToolDialog::rebuildProfileFromVector() {
    const double tipDia = m_spnTipDiameter ? m_spnTipDiameter->value() : 0.0;
    std::string errMsg;
    m_profileValid = cam::CamEngine::extractRightHalfProfile(
        m_sourcePoly, tipDia, m_extractedNodes, m_cutHeight, m_outerDiameter, &errMsg);
    m_validationError = m_profileValid ? QString() : QString::fromStdString(errMsg);

    if (m_lblDimsSummary) {
        if (m_profileValid) {
            m_lblDimsSummary->setText(tr("Outer D: %1 mm | Height H: %2 mm | %3 nodes")
                .arg(m_outerDiameter, 0, 'f', 2)
                .arg(m_cutHeight, 0, 'f', 2)
                .arg(static_cast<int>(m_extractedNodes.size())));
        } else {
            m_lblDimsSummary->setText(tr("Invalid profile geometry"));
        }
    }

    if (m_lblStatusBanner) {
        if (m_profileValid) {
            m_lblStatusBanner->setText(tr(
                "Valid open right half-profile (Y+ up, Y- tip, X+ outward). Revolved 3D & solid simulation ready."));
        } else {
            m_lblStatusBanner->setText(m_validationError);
        }
    }

    if (m_btnSave) {
        m_btnSave->setEnabled(m_profileValid);
    }

    if (m_previewWidget) {
        m_previewWidget->setProfileData(m_extractedNodes, tipDia, m_cutHeight, m_outerDiameter,
                                        m_profileValid, m_validationError, m_isLight);
    }
}

void FormToolDialog::onTipDiameterChanged(double /*val*/) {
    rebuildProfileFromVector();
}

void FormToolDialog::onValidateAndAccept() {
    if (!m_profileValid) {
        QMessageBox::warning(this, tr("Invalid Form Tool Profile"), m_validationError);
        return;
    }
    if (m_txtName->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("Validation Error"),
                             tr("Please enter a tool name before saving."));
        m_txtName->setFocus();
        return;
    }
    accept();
}

db::ToolDefinition FormToolDialog::toolDefinition() const {
    db::ToolDefinition tool;
    tool.name = m_txtName ? m_txtName->text().trimmed().toStdString() : std::string("Custom Form Tool 1");
    tool.type = db::ToolType::FormTool;
    tool.groupName = m_cmbGroup ? m_cmbGroup->currentData().toString().toStdString() : std::string();
    tool.tipDiameter = m_spnTipDiameter ? m_spnTipDiameter->value() : 0.0;
    tool.cutHeight = m_cutHeight;
    tool.formProfile = m_extractedNodes;
    tool.diameter = tool.effectiveOuterDiameter();

    tool.toolNumber = m_spnToolNumber ? m_spnToolNumber->value() : 10;
    const QString matData = m_cmbMaterial ? m_cmbMaterial->currentData().toString() : QString();
    tool.material = !matData.isEmpty() ? matData.toStdString() : std::string("Carbide");
    tool.stepdown = m_spnStepdown ? m_spnStepdown->value() : 3.0;
    tool.stepover = m_spnStepover ? m_spnStepover->value() : 2.0;
    tool.feedRate = m_spnFeedRate ? m_spnFeedRate->value() : 1800.0;
    tool.plungeRate = m_spnPlungeRate ? m_spnPlungeRate->value() : 600.0;
    tool.spindleSpeed = m_spnSpindleSpeed ? static_cast<double>(m_spnSpindleSpeed->value()) : 16000.0;
    tool.notes = m_txtNotes ? m_txtNotes->toPlainText().toStdString() : std::string();
    return tool;
}

} // namespace degmill::ui
