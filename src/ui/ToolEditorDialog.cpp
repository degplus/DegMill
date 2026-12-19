// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ToolEditorDialog.hpp"
#include "UnitSpinHelper.hpp"

#include <QApplication>
#include <QPalette>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QBrush>
#include <QColor>
#include <QFont>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace degmill::ui {

namespace {

constexpr double kDegToRad = std::numbers::pi / 180.0;
constexpr double kRadToDeg = 180.0 / std::numbers::pi;

double computeTaperedFluteLengthMm(double diameterMm, double tipRadiusMm, double halfAngleDeg) {
    if (diameterMm <= 0.0 || tipRadiusMm <= 0.0 || 2.0 * tipRadiusMm >= diameterMm) {
        return 0.0;
    }
    const double clampedAlpha = std::clamp(halfAngleDeg, 0.05, 88.9);
    const double maxAlphaDeg = std::acos(std::clamp((2.0 * tipRadiusMm) / diameterMm, -1.0, 1.0)) * kRadToDeg;
    if (clampedAlpha >= maxAlphaDeg) {
        return tipRadiusMm;
    }
    const double rad = clampedAlpha * kDegToRad;
    const double len = tipRadiusMm + ((diameterMm * 0.5) * std::cos(rad) - tipRadiusMm) / std::sin(rad);
    return std::max(tipRadiusMm, len);
}

double computeTaperedHalfAngleDeg(double diameterMm, double tipRadiusMm, double fluteLengthMm) {
    if (diameterMm <= 0.0 || tipRadiusMm <= 0.0 || 2.0 * tipRadiusMm >= diameterMm || fluteLengthMm <= tipRadiusMm) {
        return 0.0;
    }
    double lo = 0.05;
    double hi = std::min(88.9, std::acos(std::clamp((2.0 * tipRadiusMm) / diameterMm, -1.0, 1.0)) * kRadToDeg - 1e-4);
    if (hi <= lo) {
        return lo;
    }
    for (int iter = 0; iter < 50; ++iter) {
        const double mid = 0.5 * (lo + hi);
        const double lenMid = computeTaperedFluteLengthMm(diameterMm, tipRadiusMm, mid);
        if (lenMid > fluteLengthMm) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return 0.5 * (lo + hi);
}

double computeVBitConeHeightMm(double diameterMm, double tipDiameterMm, double vAngleDeg) {
    const double span = std::max(0.0, (diameterMm - std::clamp(tipDiameterMm, 0.0, diameterMm)) * 0.5);
    const double clampedAng = std::clamp(vAngleDeg, 1.0, 179.0);
    const double tanHalf = std::max(1e-6, std::tan(clampedAng * 0.5 * kDegToRad));
    return span / tanHalf;
}

double computeVBitAngleDeg(double diameterMm, double tipDiameterMm, double fluteLengthMm) {
    if (fluteLengthMm <= 1e-6) {
        return 0.0;
    }
    const double span = std::max(0.0, (diameterMm - std::clamp(tipDiameterMm, 0.0, diameterMm)) * 0.5);
    if (span <= 1e-6) {
        return 0.0;
    }
    const double halfRad = std::atan(span / fluteLengthMm);
    return std::clamp(2.0 * halfRad * kRadToDeg, 1.0, 179.0);
}

} // namespace

// ============================================================================
// ToolSchematicWidget Implementation
// ============================================================================

ToolSchematicWidget::ToolSchematicWidget(QWidget* parent)
    : QWidget(parent) {
    setMinimumSize(170, 240);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ToolSchematicWidget::setToolType(db::ToolType type) {
    m_type = type;
    update();
}

void ToolSchematicWidget::setDiameter(double diameter) {
    m_diameter = (diameter > 0.0) ? diameter : 6.0;
    update();
}

void ToolSchematicWidget::setVAngle(double angle) {
    m_vAngle = (angle > 0.0) ? angle : 60.0;
    update();
}

void ToolSchematicWidget::setCornerRadius(double radius) {
    m_cornerRadius = (radius >= 0.0) ? radius : 0.0;
    update();
}

void ToolSchematicWidget::setTipDiameter(double tipDiameter) {
    m_tipDiameter = (tipDiameter >= 0.0) ? tipDiameter : 0.0;
    update();
}

void ToolSchematicWidget::setCutHeight(double cutHeight) {
    m_cutHeight = (cutHeight >= 0.0) ? cutHeight : 0.0;
    update();
}

void ToolSchematicWidget::setFormProfile(const std::vector<db::FormProfileNode>& profile) {
    m_formProfile = profile;
    update();
}

void ToolSchematicWidget::setStepdown(double stepdown) {
    m_stepdown = stepdown;
    update();
}

void ToolSchematicWidget::setDisplayUnit(core::Unit unit) {
    m_unit = unit;
    update();
}

void ToolSchematicWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const int w = width();
    const int h = height();
    const bool isLight = QApplication::palette().color(QPalette::Window).lightness() > 128;

    // Background container
    p.fillRect(rect(), isLight ? QColor(248, 250, 252) : QColor(20, 20, 22));
    p.setPen(QPen(isLight ? QColor(203, 213, 225) : QColor(39, 39, 42), 1.0));
    p.drawRect(0, 0, w - 1, h - 1);

    const double cx = w * 0.5;
    const double shankW = 44.0;
    const double shankH = 55.0;
    const double shankY = 32.0;

    const double fluteW = 40.0;
    const double fluteH = 85.0;
    const double fluteY = shankY + shankH;

    // 1. Draw Shank (Top cylinder)
    QLinearGradient shankGrad(cx - shankW * 0.5, 0, cx + shankW * 0.5, 0);
    shankGrad.setColorAt(0.0, QColor(90, 95, 102));
    shankGrad.setColorAt(0.3, QColor(190, 195, 205));
    shankGrad.setColorAt(0.7, QColor(160, 165, 175));
    shankGrad.setColorAt(1.0, QColor(70, 75, 82));

    p.setPen(QPen(QColor(30, 32, 35), 1.5));
    p.setBrush(shankGrad);
    p.drawRoundedRect(QRectF(cx - shankW * 0.5, shankY, shankW, shankH), 3.0, 3.0);

    // 2. Draw Cutting Body / Flute
    QLinearGradient fluteGrad(cx - fluteW * 0.5, 0, cx + fluteW * 0.5, 0);
    fluteGrad.setColorAt(0.0, QColor(170, 125, 40));
    fluteGrad.setColorAt(0.25, QColor(245, 205, 110));
    fluteGrad.setColorAt(0.65, QColor(220, 175, 75));
    fluteGrad.setColorAt(1.0, QColor(135, 95, 25));

    p.setBrush(fluteGrad);

    QPainterPath path;
    const double topL = cx - fluteW * 0.5;
    const double topR = cx + fluteW * 0.5;
    const double botY = fluteY + fluteH;

    switch (m_type) {
        case db::ToolType::EndMill: {
            path.moveTo(topL, fluteY);
            path.lineTo(topR, fluteY);
            path.lineTo(topR, botY);
            path.lineTo(topL, botY);
            path.closeSubpath();
            break;
        }
        case db::ToolType::BallNose: {
            const double r = fluteW * 0.5;
            path.moveTo(topL, fluteY);
            path.lineTo(topR, fluteY);
            path.lineTo(topR, botY - r);
            path.arcTo(QRectF(cx - r, botY - 2.0 * r, fluteW, 2.0 * r), 0, -180);
            path.lineTo(topL, fluteY);
            path.closeSubpath();
            break;
        }
        case db::ToolType::VBit:
        case db::ToolType::Engraving: {
            const double tipFrac = (m_diameter > 1e-4 && m_tipDiameter > 1e-4)
                ? std::clamp(m_tipDiameter / m_diameter, 0.03, 0.70)
                : 0.0;
            const double tipW = fluteW * tipFrac;
            path.moveTo(topL, fluteY);
            path.lineTo(topR, fluteY);
            if (tipW > 0.5) {
                path.lineTo(cx + tipW * 0.5, botY);
                path.lineTo(cx - tipW * 0.5, botY);
            } else {
                path.lineTo(cx, botY);
            }
            path.closeSubpath();
            break;
        }
        case db::ToolType::TaperedBallNose: {
            const double tipR = 8.0;
            path.moveTo(topL, fluteY);
            path.lineTo(topR, fluteY);
            path.lineTo(cx + tipR, botY - tipR);
            path.arcTo(QRectF(cx - tipR, botY - 2.0 * tipR, 2.0 * tipR, 2.0 * tipR), 0, -180);
            path.lineTo(topL, fluteY);
            path.closeSubpath();
            break;
        }
        case db::ToolType::BullNose: {
            const double cr = 10.0;
            path.moveTo(topL, fluteY);
            path.lineTo(topR, fluteY);
            path.lineTo(topR, botY - cr);
            path.arcTo(QRectF(topR - 2.0 * cr, botY - 2.0 * cr, 2.0 * cr, 2.0 * cr), 0, -90);
            path.lineTo(topL + cr, botY);
            path.arcTo(QRectF(topL, botY - 2.0 * cr, 2.0 * cr, 2.0 * cr), 270, -90);
            path.closeSubpath();
            break;
        }
        case db::ToolType::Drill: {
            const double tipH = 12.0;
            path.moveTo(topL, fluteY);
            path.lineTo(topR, fluteY);
            path.lineTo(topR, botY - tipH);
            path.lineTo(cx, botY);
            path.lineTo(topL, botY - tipH);
            path.closeSubpath();
            break;
        }
        case db::ToolType::Roundover: {
            const double tipFrac = (m_diameter > 0.05) ? std::clamp(m_tipDiameter / m_diameter, 0.04, 0.55) : 0.16;
            const double tipHalfW = (fluteW * 0.5) * tipFrac;
            const double collarH = std::max(8.0, fluteH * 0.22);
            const double arcTopY = fluteY + collarH;
            const double arcH = std::max(12.0, botY - arcTopY);
            path.moveTo(topL, fluteY);
            path.lineTo(topR, fluteY);
            path.lineTo(topR, arcTopY);
            // Concave quarter-circle on right and left flanks down to pilot tip
            path.quadTo(cx + tipHalfW, arcTopY + arcH * 0.08, cx + tipHalfW, botY);
            path.lineTo(cx - tipHalfW, botY);
            path.quadTo(cx - tipHalfW, arcTopY + arcH * 0.08, topL, arcTopY);
            path.closeSubpath();
            break;
        }
        case db::ToolType::FormTool: {
            db::ToolDefinition tmp;
            tmp.type = db::ToolType::FormTool;
            tmp.tipDiameter = m_tipDiameter;
            tmp.formProfile = m_formProfile;
            const auto pts = tmp.sampleFormProfile(0.05);
            if (pts.size() >= 2) {
                double maxR = 0.0;
                double maxZ = 0.0;
                for (const auto& pt : pts) {
                    maxR = std::max(maxR, pt.first);
                    maxZ = std::max(maxZ, pt.second);
                }
                maxR = std::max(0.1, maxR);
                maxZ = std::max(0.1, maxZ);
                const double usableH = std::max(14.0, fluteH - 8.0);
                const auto mapXRight = [&](double r) { return cx + (fluteW * 0.5) * (r / maxR); };
                const auto mapXLeft = [&](double r) { return cx - (fluteW * 0.5) * (r / maxR); };
                const auto mapY = [&](double z) { return botY - usableH * (z / maxZ); };

                path.moveTo(topL, fluteY);
                path.lineTo(topR, fluteY);
                for (auto it = pts.rbegin(); it != pts.rend(); ++it) {
                    path.lineTo(mapXRight(it->first), mapY(it->second));
                }
                for (const auto& pt : pts) {
                    path.lineTo(mapXLeft(pt.first), mapY(pt.second));
                }
                path.closeSubpath();
            } else {
                path.moveTo(topL, fluteY);
                path.lineTo(topR, fluteY);
                path.lineTo(topR, botY);
                path.lineTo(topL, botY);
                path.closeSubpath();
            }
            break;
        }
    }

    p.drawPath(path);

    // Flute spiral lines for realistic DegMill appearance
    p.setPen(QPen(QColor(110, 75, 15, 160), 1.5, Qt::SolidLine));
    for (int i = 1; i <= 3; ++i) {
        double yStep = fluteY + i * 22.0;
        p.drawLine(QPointF(cx - fluteW * 0.45, yStep - 8.0),
                   QPointF(cx + fluteW * 0.45, yStep + 8.0));
    }

    // 3. Dimension Callout: Diameter D
    const QColor dimColor = isLight ? QColor(2, 132, 199) : QColor(0, 225, 255);
    p.setPen(QPen(dimColor, 1.2));
    const double dimY = 16.0;
    p.drawLine(QPointF(topL, dimY), QPointF(topR, dimY));
    p.drawLine(QPointF(topL, dimY - 4.0), QPointF(topL, dimY + 4.0));
    p.drawLine(QPointF(topR, dimY - 4.0), QPointF(topR, dimY + 4.0));

    // Dimension lines down to shank
    QColor dashColor = dimColor;
    dashColor.setAlpha(120);
    p.setPen(QPen(dashColor, 1.0, Qt::DashLine));
    p.drawLine(QPointF(topL, dimY), QPointF(topL, shankY));
    p.drawLine(QPointF(topR, dimY), QPointF(topR, shankY));

    // Text: D label
    const int dec = core::AppSettings::decimalsForUnit(m_unit);
    const QString uSfx = core::AppSettings::suffixForUnit(m_unit);
    QFont font = p.font();
    font.setPointSize(9);
    font.setBold(true);
    p.setFont(font);
    p.setPen(isLight ? QColor(24, 24, 27) : QColor(230, 240, 255));
    QString dText = QStringLiteral("D: %1%2")
        .arg(core::AppSettings::mmToUnit(m_diameter, m_unit), 0, 'f', dec)
        .arg(uSfx);
    p.drawText(QRectF(0, 1, w, 14), Qt::AlignCenter, dText);

    // 4. Type specific callouts (V-Angle or Corner Radius)
    font.setPointSize(8);
    font.setBold(false);
    p.setFont(font);

    const QColor angleColor = isLight ? QColor(180, 83, 9) : QColor(255, 205, 70);
    const QColor radiusColor = isLight ? QColor(21, 128, 61) : QColor(130, 255, 160);

    if (m_type == db::ToolType::VBit || m_type == db::ToolType::Engraving) {
        p.setPen(angleColor);
        db::ToolDefinition tmp;
        tmp.type = m_type;
        tmp.diameter = m_diameter;
        tmp.vAngle = m_vAngle;
        tmp.tipDiameter = m_tipDiameter;
        const double vH = tmp.effectiveVConeHeight();
        QString angText = (m_tipDiameter > 1e-4)
            ? tr("%1° | Tip: %2 | H: %3%4")
                .arg(m_vAngle, 0, 'f', 1)
                .arg(core::AppSettings::mmToUnit(m_tipDiameter, m_unit), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(vH, m_unit), 0, 'f', dec)
                .arg(uSfx)
            : tr("%1° | H: %2%3")
                .arg(m_vAngle, 0, 'f', 1)
                .arg(core::AppSettings::mmToUnit(vH, m_unit), 0, 'f', dec)
                .arg(uSfx);
        p.drawText(QRectF(0, botY + 4.0, w, 16), Qt::AlignCenter, angText);
    } else if (m_type == db::ToolType::TaperedBallNose) {
        p.setPen(angleColor);
        QString angText = QStringLiteral("α: %1° | R: %2%3")
            .arg(m_vAngle, 0, 'f', 1)
            .arg(core::AppSettings::mmToUnit(m_cornerRadius, m_unit), 0, 'f', dec)
            .arg(uSfx);
        p.drawText(QRectF(0, botY + 4.0, w, 16), Qt::AlignCenter, angText);
    } else if (m_type == db::ToolType::BullNose) {
        p.setPen(radiusColor);
        QString crText = QStringLiteral("R: %1%2")
            .arg(core::AppSettings::mmToUnit(m_cornerRadius, m_unit), 0, 'f', dec)
            .arg(uSfx);
        p.drawText(QRectF(0, botY + 4.0, w, 16), Qt::AlignCenter, crText);
    } else if (m_type == db::ToolType::BallNose) {
        p.setPen(radiusColor);
        QString rText = QStringLiteral("R: %1%2")
            .arg(core::AppSettings::mmToUnit(m_diameter * 0.5, m_unit), 0, 'f', dec)
            .arg(uSfx);
        p.drawText(QRectF(0, botY + 4.0, w, 16), Qt::AlignCenter, rText);
    } else if (m_type == db::ToolType::Roundover || m_type == db::ToolType::FormTool) {
        p.setPen(radiusColor);
        const double hVal = (m_cutHeight > 0.0) ? m_cutHeight : m_cornerRadius;
        QString roText = (m_type == db::ToolType::Roundover)
            ? tr("R: %1 | Tip: %2 | H: %3%4")
                .arg(core::AppSettings::mmToUnit(m_cornerRadius, m_unit), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(m_tipDiameter, m_unit), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(hVal, m_unit), 0, 'f', dec)
                .arg(uSfx)
            : tr("Form | Tip: %1 | H: %2%3")
                .arg(core::AppSettings::mmToUnit(m_tipDiameter, m_unit), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(hVal, m_unit), 0, 'f', dec)
                .arg(uSfx);
        p.drawText(QRectF(0, botY + 4.0, w, 16), Qt::AlignCenter, roText);
    }
}

// ============================================================================
// ToolEditorDialog Implementation
// ============================================================================

ToolEditorDialog::ToolEditorDialog(QWidget* parent,
                                   const std::vector<std::string>& existingGroups)
    : QDialog(parent)
    , m_unit(core::AppSettings::instance().data().displayUnit) {
    setWindowTitle(tr("Edit Tool"));
    setModal(true);
    resize(640, 420);
    setupUi(existingGroups);
}

void ToolEditorDialog::setupUi(const std::vector<std::string>& existingGroups) {
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(10);

    auto* columnsLayout = new QHBoxLayout();
    columnsLayout->setSpacing(14);

    // -----------------------------------------------------------------------
    // Column 1: General Info & Metadata
    // -----------------------------------------------------------------------
    auto* grpGeneral = new QGroupBox(tr("Tool Information"), this);
    auto* formGeneral = new QFormLayout(grpGeneral);
    formGeneral->setContentsMargins(8, 10, 8, 8);
    formGeneral->setSpacing(6);

    m_txtName = new QLineEdit(this);
    m_txtName->setText(tr("End Mill 6mm"));

    m_cmbType = new QComboBox(this);
    m_cmbType->addItem(tr("End Mill"), static_cast<int>(db::ToolType::EndMill));
    m_cmbType->addItem(tr("Ball Nose"), static_cast<int>(db::ToolType::BallNose));
    m_cmbType->addItem(tr("Tapered Ball Nose"), static_cast<int>(db::ToolType::TaperedBallNose));
    m_cmbType->addItem(tr("V-Bit (Conical)"), static_cast<int>(db::ToolType::VBit));
    m_cmbType->addItem(tr("Engraving"), static_cast<int>(db::ToolType::Engraving));
    m_cmbType->addItem(tr("Bull Nose (Toric)"), static_cast<int>(db::ToolType::BullNose));
    m_cmbType->addItem(tr("Drill"), static_cast<int>(db::ToolType::Drill));
    m_cmbType->addItem(tr("Roundover"), static_cast<int>(db::ToolType::Roundover));

    m_spnToolNumber = new QSpinBox(this);
    m_spnToolNumber->setRange(1, 9999);
    m_spnToolNumber->setValue(1);

    m_cmbGroup = new QComboBox(this);
    m_cmbGroup->setEditable(false);
    m_cmbGroup->addItem(tr("(None)"), QStringLiteral(""));
    for (const auto& grp : existingGroups) {
        if (!grp.empty()) {
            m_cmbGroup->addItem(QString::fromStdString(grp), QString::fromStdString(grp));
        }
    }

    m_cmbMaterial = new QComboBox(this);
    m_cmbMaterial->addItem(tr("Carbide"));
    m_cmbMaterial->addItem(tr("HSS (High-Speed Steel)"));
    m_cmbMaterial->addItem(tr("Diamond / PCD"));
    m_cmbMaterial->addItem(tr("Ceramic"));

    m_txtNotes = new QTextEdit(this);
    m_txtNotes->setMaximumHeight(70);
    m_txtNotes->setPlaceholderText(tr("Tool notes, vendor or flute details..."));

    formGeneral->addRow(tr("Description:"), m_txtName);
    formGeneral->addRow(tr("Tool Type:"), m_cmbType);
    formGeneral->addRow(tr("Tool No:"), m_spnToolNumber);
    formGeneral->addRow(tr("Group / Folder:"), m_cmbGroup);
    formGeneral->addRow(tr("Material:"), m_cmbMaterial);
    formGeneral->addRow(tr("Notes:"), m_txtNotes);

    columnsLayout->addWidget(grpGeneral, 3);

    // -----------------------------------------------------------------------
    // Column 2: Visual Schematic Widget
    // -----------------------------------------------------------------------
    auto* grpVisual = new QGroupBox(tr("Tool Diagram"), this);
    auto* layoutVisual = new QVBoxLayout(grpVisual);
    layoutVisual->setContentsMargins(6, 10, 6, 6);

    m_schematicWidget = new ToolSchematicWidget(this);
    m_schematicWidget->setDisplayUnit(m_unit);
    layoutVisual->addWidget(m_schematicWidget);

    columnsLayout->addWidget(grpVisual, 2);

    // -----------------------------------------------------------------------
    // Column 3: Geometry & Cutting Parameters
    // -----------------------------------------------------------------------
    auto* colRight = new QVBoxLayout();
    colRight->setSpacing(8);

    // Geometry box
    auto* grpGeometry = new QGroupBox(tr("Geometry"), this);
    auto* formGeom = new QFormLayout(grpGeometry);
    formGeom->setContentsMargins(8, 8, 8, 8);
    formGeom->setSpacing(5);

    m_spnDiameter = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnDiameter, SpinUnitKind::FineLength, 0.05, 500.0, 0.5, m_unit);
    UnitSpinHelper::writeMm(m_spnDiameter, 6.0, m_unit, true);

    m_spnStepdown = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnStepdown, SpinUnitKind::FineLength, 0.01, 200.0, 0.5, m_unit);
    UnitSpinHelper::writeMm(m_spnStepdown, 3.0, m_unit, true);

    m_spnVAngle = new QDoubleSpinBox(this);
    m_spnVAngle->setRange(1.0, 180.0);
    m_spnVAngle->setValue(60.0);
    m_spnVAngle->setDecimals(2);
    m_spnVAngle->setSuffix(QStringLiteral(" °"));

    m_spnCornerRadius = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnCornerRadius, SpinUnitKind::FineLength, 0.0, 100.0, 0.1, m_unit);
    UnitSpinHelper::writeMm(m_spnCornerRadius, 0.0, m_unit, true);

    m_spnTipDiameter = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnTipDiameter, SpinUnitKind::FineLength, 0.0, 200.0, 0.1, m_unit);
    UnitSpinHelper::writeMm(m_spnTipDiameter, 0.0, m_unit, true);

    m_spnCutHeight = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnCutHeight, SpinUnitKind::FineLength, 0.0, 200.0, 0.5, m_unit);
    UnitSpinHelper::writeMm(m_spnCutHeight, 0.0, m_unit, true);

    m_lblVAngle = new QLabel(tr("V-Angle (Total):"), this);
    m_lblCornerRadius = new QLabel(tr("Corner Radius:"), this);
    m_lblTipDiameter = new QLabel(tr("Tip Diameter (d_tip):"), this);
    m_lblCutHeight = new QLabel(tr("Cut Height (H):"), this);

    formGeom->addRow(tr("Diameter (D):"), m_spnDiameter);
    formGeom->addRow(tr("Stepdown:"), m_spnStepdown);
    formGeom->addRow(m_lblVAngle, m_spnVAngle);
    formGeom->addRow(m_lblCornerRadius, m_spnCornerRadius);
    formGeom->addRow(m_lblTipDiameter, m_spnTipDiameter);
    formGeom->addRow(m_lblCutHeight, m_spnCutHeight);

    colRight->addWidget(grpGeometry);

    // Cutting parameters box
    auto* grpCutting = new QGroupBox(tr("Cutting Parameters"), this);
    auto* formCut = new QFormLayout(grpCutting);
    formCut->setContentsMargins(8, 8, 8, 8);
    formCut->setSpacing(5);

    auto* stepoverLayout = new QHBoxLayout();
    m_spnStepoverMm = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnStepoverMm, SpinUnitKind::FineLength, 0.01, 500.0, 0.5, m_unit);
    UnitSpinHelper::writeMm(m_spnStepoverMm, 2.4, m_unit, true);

    m_spnStepoverPct = new QDoubleSpinBox(this);
    m_spnStepoverPct->setRange(1.0, 100.0);
    m_spnStepoverPct->setValue(40.0);
    m_spnStepoverPct->setDecimals(1);
    m_spnStepoverPct->setSuffix(QStringLiteral(" %"));

    stepoverLayout->addWidget(m_spnStepoverMm, 2);
    stepoverLayout->addWidget(m_spnStepoverPct, 1);

    m_spnSpindleSpeed = new QSpinBox(this);
    m_spnSpindleSpeed->setRange(100, 100000);
    m_spnSpindleSpeed->setValue(18000);
    m_spnSpindleSpeed->setSingleStep(1000);
    m_spnSpindleSpeed->setSuffix(QStringLiteral(" RPM"));

    m_spnFeedRate = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnFeedRate, SpinUnitKind::FeedRate, 1.0, 50000.0, 100.0, m_unit);
    UnitSpinHelper::writeMm(m_spnFeedRate, 2400.0, m_unit, true);

    m_spnPlungeRate = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnPlungeRate, SpinUnitKind::FeedRate, 1.0, 20000.0, 50.0, m_unit);
    UnitSpinHelper::writeMm(m_spnPlungeRate, 600.0, m_unit, true);

    formCut->addRow(tr("Stepover:"), stepoverLayout);
    formCut->addRow(tr("Spindle Speed:"), m_spnSpindleSpeed);
    formCut->addRow(tr("Feed Rate:"), m_spnFeedRate);
    formCut->addRow(tr("Plunge Rate:"), m_spnPlungeRate);

    colRight->addWidget(grpCutting);

    // Assembly & Holder parameters box (Optional)
    auto* grpAssembly = new QGroupBox(tr("Tool Assembly & Holder (Optional)"), this);
    auto* formAssembly = new QFormLayout(grpAssembly);
    formAssembly->setContentsMargins(8, 8, 8, 8);
    formAssembly->setSpacing(5);

    auto fmtHolderLabel = [this](const QString& prefix, double mmVal, const QString& extra = QString()) {
        if (m_unit == core::Unit::Inches) {
            return QStringLiteral("%1 (%2 in / %3 mm)%4")
                .arg(prefix)
                .arg(core::AppSettings::mmToUnit(mmVal, m_unit), 0, 'f', 4)
                .arg(mmVal, 0, 'f', 0)
                .arg(extra);
        }
        return tr("%1 (Dia %2 mm)%3").arg(prefix).arg(mmVal, 0, 'f', 0).arg(extra);
    };

    m_cmbHolderType = new QComboBox(this);
    m_cmbHolderType->addItem(fmtHolderLabel(QStringLiteral("ER 11"), 19.0), 19.0);
    m_cmbHolderType->addItem(fmtHolderLabel(QStringLiteral("ER 16"), 28.0), 28.0);
    m_cmbHolderType->addItem(fmtHolderLabel(QStringLiteral("ER 20"), 34.0, tr(" - Default")), 34.0);
    m_cmbHolderType->addItem(fmtHolderLabel(QStringLiteral("ER 25"), 42.0), 42.0);
    m_cmbHolderType->addItem(fmtHolderLabel(QStringLiteral("ER 32"), 50.0), 50.0);
    m_cmbHolderType->addItem(fmtHolderLabel(QStringLiteral("ER 40"), 63.0), 63.0);
    m_cmbHolderType->addItem(fmtHolderLabel(tr("Trim Router Collet"), 28.0), 28.0);
    m_cmbHolderType->addItem(tr("Custom Diameter..."), 0.0);
    m_cmbHolderType->setToolTip(tr("Select common industrial spindle collet / chuck standard."));

    m_spnHolderDia = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnHolderDia, SpinUnitKind::CoarseLength, 0.0, 200.0, 1.0, m_unit);
    UnitSpinHelper::writeMm(m_spnHolderDia, 34.0, m_unit, true);
    m_spnHolderDia->setToolTip(tr("Spindle collet nut outer diameter. Automatically filled from selected standard or custom value."));
    m_spnHolderDia->setEnabled(false);

    connect(m_cmbHolderType, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx){
        const double diaMm = m_cmbHolderType->itemData(idx).toDouble();
        if (diaMm > 0.0) {
            UnitSpinHelper::writeMm(m_spnHolderDia, diaMm, m_unit, true);
            m_spnHolderDia->setEnabled(false);
        } else {
            m_spnHolderDia->setEnabled(true);
        }
    });

    m_spnFluteLength = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnFluteLength, SpinUnitKind::FineLength, 0.0, 500.0, 0.5, m_unit);
    UnitSpinHelper::writeMm(m_spnFluteLength, 0.0, m_unit, true);
    m_spnFluteLength->setToolTip(tr("Cutting edge / flute length. Leave 0.0 for automatic proportional calculation (linked to Angle for V-Bit / Tapered Ball Nose)."));

    m_spnStickout = new QDoubleSpinBox(this);
    UnitSpinHelper::configure(m_spnStickout, SpinUnitKind::CoarseLength, 0.0, 500.0, 1.0, m_unit);
    UnitSpinHelper::writeMm(m_spnStickout, 0.0, m_unit, true);
    m_spnStickout->setToolTip(tr("Free stickout length protruding from the collet. Leave 0.0 for automatic calculation."));

    formAssembly->addRow(tr("Holder Standard:"), m_cmbHolderType);
    formAssembly->addRow(tr("Collet Outer Dia:"), m_spnHolderDia);
    formAssembly->addRow(tr("Flute Length (0=Auto):"), m_spnFluteLength);
    formAssembly->addRow(tr("Stickout (0=Auto):"), m_spnStickout);

    colRight->addWidget(grpAssembly);

    columnsLayout->addLayout(colRight, 3);
    mainLayout->addLayout(columnsLayout);

    // -----------------------------------------------------------------------
    // Bottom Buttons
    // -----------------------------------------------------------------------
    auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(btnBox, &QDialogButtonBox::accepted, this, &ToolEditorDialog::onValidateAndAccept);
    connect(btnBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(btnBox);

    // Connections for live preview and bidirectional synchronization
    connect(m_cmbType, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ToolEditorDialog::onToolTypeChanged);
    connect(m_spnDiameter, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onDiameterChanged);
    connect(m_spnStepdown, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onStepdownChanged);
    connect(m_spnVAngle, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onVAngleChanged);
    connect(m_spnCornerRadius, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onCornerRadiusChanged);
    connect(m_spnTipDiameter, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onTipDiameterChanged);
    connect(m_spnCutHeight, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onCutHeightChanged);
    connect(m_spnStepoverMm, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onStepoverMmChanged);
    connect(m_spnStepoverPct, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onStepoverPctChanged);
    connect(m_spnFluteLength, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &ToolEditorDialog::onFluteLengthChanged);

    updateTypeSpecificFields();
}

void ToolEditorDialog::setTool(const db::ToolDefinition& tool) {
    m_toolId = tool.id;
    m_formProfile = tool.formProfile;
    m_schematicWidget->setFormProfile(m_formProfile);
    m_txtName->setText(QString::fromStdString(tool.name));
    int typeIdx = m_cmbType->findData(static_cast<int>(tool.type));
    if (tool.type == db::ToolType::FormTool && typeIdx < 0) {
        m_cmbType->addItem(tr("Form Tool"), static_cast<int>(db::ToolType::FormTool));
        typeIdx = m_cmbType->count() - 1;
    }
    if (typeIdx >= 0) {
        const QSignalBlocker b(m_cmbType);
        m_cmbType->setCurrentIndex(typeIdx);
    }
    m_cmbType->setEnabled(tool.type != db::ToolType::FormTool);
    m_spnToolNumber->setValue(tool.toolNumber);

    int grpIdx = m_cmbGroup->findData(QString::fromStdString(tool.groupName));
    if (grpIdx >= 0) {
        m_cmbGroup->setCurrentIndex(grpIdx);
    } else if (!tool.groupName.empty()) {
        m_cmbGroup->addItem(QString::fromStdString(tool.groupName), QString::fromStdString(tool.groupName));
        m_cmbGroup->setCurrentIndex(m_cmbGroup->count() - 1);
    } else {
        m_cmbGroup->setCurrentIndex(0);
    }

    m_cmbMaterial->setCurrentText(QString::fromStdString(tool.material));
    m_txtNotes->setPlainText(QString::fromStdString(tool.notes));

    m_syncingConeGeometry = true;
    UnitSpinHelper::writeMm(m_spnDiameter, tool.diameter, m_unit, true);
    UnitSpinHelper::writeMm(m_spnStepdown, tool.stepdown, m_unit, true);
    {
        const QSignalBlocker b(m_spnVAngle);
        m_spnVAngle->setValue(tool.vAngle);
    }
    UnitSpinHelper::writeMm(m_spnCornerRadius, tool.cornerRadius, m_unit, true);
    const double effTip = (tool.type == db::ToolType::VBit || tool.type == db::ToolType::Engraving)
        ? tool.effectiveTipDiameter()
        : tool.tipDiameter;
    UnitSpinHelper::writeMm(m_spnTipDiameter, effTip, m_unit, true);
    UnitSpinHelper::writeMm(m_spnCutHeight, tool.cutHeight, m_unit, true);

    m_spnSpindleSpeed->setValue(static_cast<int>(tool.spindleSpeed));
    UnitSpinHelper::writeMm(m_spnFeedRate, tool.feedRate, m_unit, true);
    UnitSpinHelper::writeMm(m_spnPlungeRate, tool.plungeRate, m_unit, true);

    UnitSpinHelper::writeMm(m_spnFluteLength, tool.fluteLength, m_unit, true);
    UnitSpinHelper::writeMm(m_spnStickout, tool.stickoutLength, m_unit, true);
    m_syncingConeGeometry = false;

    double targetDia = tool.holderDiameter;
    if (targetDia <= 0.0) {
        targetDia = 34.0; // Canonical ER20 Default
    }

    int matchIdx = -1;
    for (int i = 0; i < m_cmbHolderType->count(); ++i) {
        const double d = m_cmbHolderType->itemData(i).toDouble();
        if (d > 0.0 && std::abs(d - targetDia) < 0.01) {
            matchIdx = i;
            break;
        }
    }

    if (matchIdx >= 0) {
        m_cmbHolderType->setCurrentIndex(matchIdx);
        UnitSpinHelper::writeMm(m_spnHolderDia, targetDia, m_unit, true);
        m_spnHolderDia->setEnabled(false);
    } else {
        m_cmbHolderType->setCurrentIndex(m_cmbHolderType->count() - 1);
        UnitSpinHelper::writeMm(m_spnHolderDia, targetDia, m_unit, true);
        m_spnHolderDia->setEnabled(true);
    }

    m_syncingStepover = true;
    UnitSpinHelper::writeMm(m_spnStepoverMm, tool.stepover, m_unit, true);
    m_spnStepoverPct->setValue(tool.stepoverPercent());
    m_syncingStepover = false;

    m_schematicWidget->setDiameter(tool.diameter);
    m_schematicWidget->setStepdown(tool.stepdown);
    m_schematicWidget->setVAngle(tool.vAngle);
    m_schematicWidget->setCornerRadius(tool.cornerRadius);
    m_schematicWidget->setTipDiameter(effTip);
    m_schematicWidget->setCutHeight(tool.cutHeight);

    updateTypeSpecificFields();
}

db::ToolDefinition ToolEditorDialog::getTool() const {
    db::ToolDefinition tool;
    tool.id = m_toolId;
    tool.name = m_txtName->text().trimmed().toStdString();
    tool.type = static_cast<db::ToolType>(m_cmbType->currentData().toInt());
    tool.toolNumber = m_spnToolNumber->value();
    tool.groupName = m_cmbGroup->currentData().toString().trimmed().toStdString();
    tool.material = m_cmbMaterial->currentText().toStdString();
    tool.notes = m_txtNotes->toPlainText().toStdString();

    tool.diameter = UnitSpinHelper::readMm(m_spnDiameter, m_unit);
    tool.stepdown = UnitSpinHelper::readMm(m_spnStepdown, m_unit);
    tool.vAngle = m_spnVAngle->value();
    tool.cornerRadius = UnitSpinHelper::readMm(m_spnCornerRadius, m_unit);
    tool.tipDiameter = UnitSpinHelper::readMm(m_spnTipDiameter, m_unit);
    tool.cutHeight = UnitSpinHelper::readMm(m_spnCutHeight, m_unit);
    if (tool.type == db::ToolType::FormTool) {
        tool.formProfile = m_formProfile;
        tool.diameter = tool.effectiveOuterDiameter();
    } else if (tool.type == db::ToolType::Roundover) {
        tool.diameter = tool.tipDiameter + 2.0 * tool.cornerRadius;
    } else if (tool.type == db::ToolType::VBit || tool.type == db::ToolType::Engraving) {
        tool.tipDiameter = std::clamp(tool.tipDiameter, 0.0, std::max(0.0, tool.diameter));
        tool.cornerRadius = 0.0;
    }

    tool.stepover = UnitSpinHelper::readMm(m_spnStepoverMm, m_unit);
    tool.spindleSpeed = static_cast<double>(m_spnSpindleSpeed->value());
    tool.feedRate = UnitSpinHelper::readMm(m_spnFeedRate, m_unit);
    tool.plungeRate = UnitSpinHelper::readMm(m_spnPlungeRate, m_unit);

    tool.fluteLength = UnitSpinHelper::readMm(m_spnFluteLength, m_unit);
    tool.stickoutLength = UnitSpinHelper::readMm(m_spnStickout, m_unit);
    tool.holderDiameter = UnitSpinHelper::readMm(m_spnHolderDia, m_unit);

    return tool;
}

void ToolEditorDialog::onToolTypeChanged(int /*index*/) {
    updateTypeSpecificFields();
}

void ToolEditorDialog::syncFluteLengthFromGeometry() {
    if (m_syncingConeGeometry) return;
    const auto type = static_cast<db::ToolType>(m_cmbType->currentData().toInt());
    const double diaMm = UnitSpinHelper::readMm(m_spnDiameter, m_unit);
    double calcLenMm = 0.0;

    if (type == db::ToolType::TaperedBallNose) {
        const double tipRMm = UnitSpinHelper::readMm(m_spnCornerRadius, m_unit);
        calcLenMm = computeTaperedFluteLengthMm(diaMm, tipRMm, m_spnVAngle->value());
    } else if (type == db::ToolType::VBit || type == db::ToolType::Engraving) {
        const double tipDiaMm = UnitSpinHelper::readMm(m_spnTipDiameter, m_unit);
        calcLenMm = computeVBitConeHeightMm(diaMm, tipDiaMm, m_spnVAngle->value());
    } else {
        return;
    }

    if (calcLenMm > 0.0) {
        m_syncingConeGeometry = true;
        UnitSpinHelper::writeMm(m_spnFluteLength, calcLenMm, m_unit, true);
        m_syncingConeGeometry = false;
    }
}

void ToolEditorDialog::syncAngleFromFluteLength() {
    if (m_syncingConeGeometry) return;
    const auto type = static_cast<db::ToolType>(m_cmbType->currentData().toInt());
    const double diaMm = UnitSpinHelper::readMm(m_spnDiameter, m_unit);
    const double fluteLenMm = UnitSpinHelper::readMm(m_spnFluteLength, m_unit);
    double calcAngleDeg = 0.0;

    if (type == db::ToolType::TaperedBallNose) {
        const double tipRMm = UnitSpinHelper::readMm(m_spnCornerRadius, m_unit);
        calcAngleDeg = computeTaperedHalfAngleDeg(diaMm, tipRMm, fluteLenMm);
    } else if (type == db::ToolType::VBit || type == db::ToolType::Engraving) {
        const double tipDiaMm = UnitSpinHelper::readMm(m_spnTipDiameter, m_unit);
        calcAngleDeg = computeVBitAngleDeg(diaMm, tipDiaMm, fluteLenMm);
    } else {
        return;
    }

    if (calcAngleDeg > 0.0) {
        m_syncingConeGeometry = true;
        {
            const QSignalBlocker b(m_spnVAngle);
            m_spnVAngle->setValue(calcAngleDeg);
        }
        m_schematicWidget->setVAngle(calcAngleDeg);
        m_syncingConeGeometry = false;
    }
}

void ToolEditorDialog::updateTypeSpecificFields() {
    auto type = static_cast<db::ToolType>(m_cmbType->currentData().toInt());
    m_schematicWidget->setToolType(type);

    const bool isV = (type == db::ToolType::VBit || type == db::ToolType::Engraving);
    const bool isTapered = (type == db::ToolType::TaperedBallNose);
    const bool isBull = (type == db::ToolType::BullNose);
    const bool isRoundover = (type == db::ToolType::Roundover);
    const bool isFormTool = (type == db::ToolType::FormTool);

    if (m_lblVAngle) {
        m_lblVAngle->setText(isTapered ? tr("Taper Half-Angle (α):")
                                       : tr("V-Angle (Total):"));
    }
    if (m_lblCornerRadius) {
        if (isTapered) m_lblCornerRadius->setText(tr("Tip Radius (R):"));
        else if (isRoundover) m_lblCornerRadius->setText(tr("Corner Radius (R):"));
        else m_lblCornerRadius->setText(tr("Corner Radius:"));
    }

    m_spnVAngle->setEnabled(isV || isTapered);
    {
        const QSignalBlocker b(m_spnVAngle);
        if (isTapered) {
            m_spnVAngle->setRange(0.05, 88.9);
            if (m_spnVAngle->value() >= 89.0) {
                m_spnVAngle->setValue(5.0);
            }
        } else {
            m_spnVAngle->setRange(1.0, 179.0);
        }
    }
    m_spnCornerRadius->setEnabled(isBull || isTapered || isRoundover);
    m_lblTipDiameter->setVisible(isV || isRoundover || isFormTool);
    m_spnTipDiameter->setVisible(isV || isRoundover || isFormTool);
    m_spnTipDiameter->setEnabled(isV || isRoundover);
    {
        const double diaUnit = m_spnDiameter->value();
        m_spnTipDiameter->setMaximum(isV ? std::max(0.0, diaUnit)
                                         : core::AppSettings::mmToUnit(100.0, m_unit));
    }
    m_lblCutHeight->setVisible(isRoundover || isFormTool);
    m_spnCutHeight->setVisible(isRoundover || isFormTool);
    m_spnCutHeight->setEnabled(isRoundover);
    m_spnDiameter->setEnabled(!isRoundover && !isFormTool);

    if (isTapered && UnitSpinHelper::readMm(m_spnCornerRadius, m_unit) <= 0.0) {
        UnitSpinHelper::writeMm(m_spnCornerRadius, 0.5, m_unit, true);
    }
    if (isRoundover) {
        if (UnitSpinHelper::readMm(m_spnCornerRadius, m_unit) <= 0.0) {
            UnitSpinHelper::writeMm(m_spnCornerRadius, 6.35, m_unit, true);
        }
        if (UnitSpinHelper::readMm(m_spnCutHeight, m_unit) < UnitSpinHelper::readMm(m_spnCornerRadius, m_unit)) {
            UnitSpinHelper::writeMm(m_spnCutHeight, UnitSpinHelper::readMm(m_spnCornerRadius, m_unit), m_unit, true);
        }
        const double diaMm = UnitSpinHelper::readMm(m_spnTipDiameter, m_unit) + 2.0 * UnitSpinHelper::readMm(m_spnCornerRadius, m_unit);
        UnitSpinHelper::writeMm(m_spnDiameter, diaMm, m_unit, true);
    }

    if ((isTapered || isV) && UnitSpinHelper::readMm(m_spnFluteLength, m_unit) <= 0.0) {
        syncFluteLengthFromGeometry();
    }

    m_schematicWidget->setDiameter(UnitSpinHelper::readMm(m_spnDiameter, m_unit));
    m_schematicWidget->setVAngle(m_spnVAngle->value());
    m_schematicWidget->setCornerRadius(UnitSpinHelper::readMm(m_spnCornerRadius, m_unit));
    m_schematicWidget->setTipDiameter(UnitSpinHelper::readMm(m_spnTipDiameter, m_unit));
    m_schematicWidget->setCutHeight(UnitSpinHelper::readMm(m_spnCutHeight, m_unit));
}

void ToolEditorDialog::onDiameterChanged(double val) {
    const double diaMm = core::AppSettings::unitToMm(val, m_unit);
    m_schematicWidget->setDiameter(diaMm);
    const auto type = static_cast<db::ToolType>(m_cmbType->currentData().toInt());
    if (type == db::ToolType::VBit || type == db::ToolType::Engraving) {
        m_spnTipDiameter->setMaximum(std::max(0.0, val));
    }
    if (!m_syncingStepover && val > 0.0) {
        m_syncingStepover = true;
        const double pct = m_spnStepoverPct->value();
        UnitSpinHelper::writeMm(m_spnStepoverMm, diaMm * (pct / 100.0), m_unit, true);
        m_syncingStepover = false;
    }
    if (type == db::ToolType::TaperedBallNose || type == db::ToolType::VBit || type == db::ToolType::Engraving) {
        syncFluteLengthFromGeometry();
    }
}

void ToolEditorDialog::onStepoverMmChanged(double val) {
    if (m_syncingStepover) return;
    const double d = m_spnDiameter->value();
    if (d > 0.0) {
        m_syncingStepover = true;
        m_spnStepoverPct->setValue((val / d) * 100.0);
        m_syncingStepover = false;
    }
}

void ToolEditorDialog::onStepoverPctChanged(double val) {
    if (m_syncingStepover) return;
    const double d = m_spnDiameter->value();
    if (d > 0.0) {
        m_syncingStepover = true;
        m_spnStepoverMm->setValue(d * (val / 100.0));
        m_syncingStepover = false;
    }
}

void ToolEditorDialog::onVAngleChanged(double val) {
    m_schematicWidget->setVAngle(val);
    syncFluteLengthFromGeometry();
}

void ToolEditorDialog::onCornerRadiusChanged(double val) {
    const double rMm = core::AppSettings::unitToMm(val, m_unit);
    m_schematicWidget->setCornerRadius(rMm);
    const auto type = static_cast<db::ToolType>(m_cmbType->currentData().toInt());
    if (type == db::ToolType::Roundover) {
        if (UnitSpinHelper::readMm(m_spnCutHeight, m_unit) < rMm) {
            UnitSpinHelper::writeMm(m_spnCutHeight, rMm, m_unit, true);
        }
        const double diaMm = UnitSpinHelper::readMm(m_spnTipDiameter, m_unit) + 2.0 * rMm;
        UnitSpinHelper::writeMm(m_spnDiameter, diaMm, m_unit, true);
    } else if (type == db::ToolType::TaperedBallNose) {
        syncFluteLengthFromGeometry();
    }
}

void ToolEditorDialog::onTipDiameterChanged(double val) {
    const double tipMm = core::AppSettings::unitToMm(val, m_unit);
    m_schematicWidget->setTipDiameter(tipMm);
    const auto type = static_cast<db::ToolType>(m_cmbType->currentData().toInt());
    if (type == db::ToolType::Roundover) {
        const double diaMm = tipMm + 2.0 * UnitSpinHelper::readMm(m_spnCornerRadius, m_unit);
        UnitSpinHelper::writeMm(m_spnDiameter, diaMm, m_unit, true);
    } else if (type == db::ToolType::VBit || type == db::ToolType::Engraving) {
        syncFluteLengthFromGeometry();
    }
}

void ToolEditorDialog::onCutHeightChanged(double val) {
    m_schematicWidget->setCutHeight(core::AppSettings::unitToMm(val, m_unit));
}

void ToolEditorDialog::onStepdownChanged(double val) {
    m_schematicWidget->setStepdown(core::AppSettings::unitToMm(val, m_unit));
}

void ToolEditorDialog::onFluteLengthChanged(double /*val*/) {
    syncAngleFromFluteLength();
}

void ToolEditorDialog::onValidateAndAccept() {
    if (m_txtName->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, tr("Validation Error"),
                             tr("Please enter a valid tool description / name."));
        m_txtName->setFocus();
        return;
    }

    const QString uSfx = core::AppSettings::suffixForUnit(m_unit);
    const double diaMm = UnitSpinHelper::readMm(m_spnDiameter, m_unit);
    if (diaMm <= 0.0) {
        QMessageBox::warning(this, tr("Validation Error"),
                             tr("Tool diameter must be strictly greater than 0%1.").arg(uSfx));
        m_spnDiameter->setFocus();
        return;
    }

    auto type = static_cast<db::ToolType>(m_cmbType->currentData().toInt());
    if (type == db::ToolType::TaperedBallNose) {
        const double tipRMm = UnitSpinHelper::readMm(m_spnCornerRadius, m_unit);
        const double fluteMm = UnitSpinHelper::readMm(m_spnFluteLength, m_unit);
        const double halfAng = m_spnVAngle->value();
        if (tipRMm <= 0.0) {
            QMessageBox::warning(this, tr("Validation Warning"),
                                 tr("For a Tapered Ball Nose tool, please enter a Tip Radius (R) greater than 0%1.").arg(uSfx));
            m_spnCornerRadius->setFocus();
            m_spnCornerRadius->selectAll();
            return;
        }
        if (2.0 * tipRMm >= diaMm) {
            QMessageBox::warning(this, tr("Validation Error"),
                                 tr("For a Tapered Ball Nose tool, 2 * Tip Radius (R) must be strictly smaller than Diameter (D)."));
            m_spnCornerRadius->setFocus();
            m_spnCornerRadius->selectAll();
            return;
        }
        if (halfAng <= 0.0 || halfAng >= 89.0) {
            QMessageBox::warning(this, tr("Validation Error"),
                                 tr("Taper Half-Angle (α) must be strictly between 0° and 89°."));
            m_spnVAngle->setFocus();
            m_spnVAngle->selectAll();
            return;
        }
        if (fluteMm > 0.0 && fluteMm <= tipRMm) {
            QMessageBox::warning(this, tr("Validation Error"),
                                 tr("Flute Length (L) must be strictly greater than Tip Radius (R)."));
            m_spnFluteLength->setFocus();
            m_spnFluteLength->selectAll();
            return;
        }
    } else if (type == db::ToolType::Roundover) {
        const double crMm = UnitSpinHelper::readMm(m_spnCornerRadius, m_unit);
        const double chMm = UnitSpinHelper::readMm(m_spnCutHeight, m_unit);
        if (crMm <= 0.0) {
            QMessageBox::warning(this, tr("Validation Error"),
                                 tr("Roundover Corner Radius (R) must be strictly greater than 0%1.").arg(uSfx));
            m_spnCornerRadius->setFocus();
            m_spnCornerRadius->selectAll();
            return;
        }
        if (chMm < crMm - 1e-4) {
            QMessageBox::warning(this, tr("Validation Error"),
                                 tr("Roundover Cut Height (H) must be at least equal to Corner Radius (R)."));
            m_spnCutHeight->setFocus();
            m_spnCutHeight->selectAll();
            return;
        }
    } else if (type == db::ToolType::VBit || type == db::ToolType::Engraving) {
        const double ang = m_spnVAngle->value();
        const double tipMm = UnitSpinHelper::readMm(m_spnTipDiameter, m_unit);
        if (ang <= 0.0 || ang >= 179.0) {
            QMessageBox::warning(this, tr("Validation Error"),
                                 tr("V-Angle must be strictly between 0° and 179°."));
            m_spnVAngle->setFocus();
            m_spnVAngle->selectAll();
            return;
        }
        if (tipMm >= diaMm) {
            QMessageBox::warning(this, tr("Validation Error"),
                                 tr("Tip Diameter must be strictly smaller than Tool Diameter."));
            m_spnTipDiameter->setFocus();
            m_spnTipDiameter->selectAll();
            return;
        }
    } else if (type == db::ToolType::FormTool && m_formProfile.size() < 2) {
        QMessageBox::warning(this, tr("Validation Error"),
                             tr("Custom Form Tool geometry is empty. Create custom form tools using Toolpaths -> Create Custom Form Tool..."));
        return;
    }

    accept();
}

} // namespace degmill::ui
