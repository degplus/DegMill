// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ToolpathSettingsDock.hpp"
#include "ToolDatabaseDialog.hpp"
#include "DockTitleBarWidget.hpp"
#include "ThemeIcon.hpp"
#include "core/AppSettings.hpp"
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>

namespace degmill::ui {

ToolpathSettingsDock::ToolpathSettingsDock(QWidget* parent)
    : QDockWidget(tr("2D Profile Toolpath"), parent)
    , m_displayUnit(core::AppSettings::instance().data().displayUnit) {
    setObjectName(QStringLiteral("ToolpathSettingsDock"));
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    setMinimumWidth(140);
    m_titleBarWidget = new DockTitleBarWidget(tr("2D Profile Toolpath"), this, qobject_cast<QMainWindow*>(parent), this);
    setTitleBarWidget(m_titleBarWidget);

    m_hasTool = false;

    setupUi();
    connect(&core::AppSettings::instance(), &core::AppSettings::settingsChanged,
            this, &ToolpathSettingsDock::updateDisplayUnits);
}

void ToolpathSettingsDock::registerUnitSpin(QDoubleSpinBox* spin,
                                            SpinUnitKind kind,
                                            double minMm,
                                            double maxMm,
                                            double stepMm,
                                            double initialMm) {
    if (!spin) return;
    UnitSpinHelper::configure(spin, kind, minMm, maxMm, stepMm, m_displayUnit);
    UnitSpinHelper::writeMm(spin, initialMm, m_displayUnit, true);
    m_unitSpins.push_back({spin, kind, minMm, maxMm, stepMm});
}

double ToolpathSettingsDock::readUnitMm(const QDoubleSpinBox* spin) const noexcept {
    return UnitSpinHelper::readMm(spin, m_displayUnit);
}

void ToolpathSettingsDock::writeUnitMm(QDoubleSpinBox* spin, double valMm, bool blockSignals) const {
    UnitSpinHelper::writeMm(spin, valMm, m_displayUnit, blockSignals);
}

void ToolpathSettingsDock::updateDisplayUnits() {
    const core::Unit nextUnit = core::AppSettings::instance().data().displayUnit;
    if (nextUnit == m_displayUnit) return;
    const core::Unit prevUnit = m_displayUnit;

    for (const auto& entry : m_unitSpins) {
        UnitSpinHelper::convertUnits(entry.spin, entry.kind, entry.minMm, entry.maxMm, entry.stepMm, prevUnit, nextUnit);
    }

    if (m_comboTabDistribution && m_spinTabDistValue && m_comboTabDistribution->currentIndex() != 0) {
        UnitSpinHelper::convertUnits(m_spinTabDistValue, SpinUnitKind::CoarseLength, 1.0, 5000.0, 5.0, prevUnit, nextUnit);
    }

    m_displayUnit = nextUnit;

    if (m_hasTool) {
        const double outerDia = m_selectedTool.effectiveOuterDiameter();
        const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
        const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
        if (m_lblToolName) {
            m_lblToolName->setText(QStringLiteral("<b>%1</b> (%2%3)")
                .arg(QString::fromStdString(m_selectedTool.name))
                .arg(core::AppSettings::mmToUnit(outerDia, m_displayUnit), 0, 'f', dec)
                .arg(sfx));
        }
    }
    setStockMaterial(m_stock);
    setVCarveWidthAndDepth(m_vcarveMaxWidthMm, m_vcarveMaxDepthMm);
    if (m_lblRoughReliefThickness) {
        const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
        const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
        m_lblRoughReliefThickness->setText(QStringLiteral("%1%2").arg(core::AppSettings::mmToUnit(m_roughThicknessMm, m_displayUnit), 0, 'f', dec).arg(sfx));
        if (m_lblRoughReliefZMax) m_lblRoughReliefZMax->setText(QStringLiteral("%1%2").arg(core::AppSettings::mmToUnit(m_roughZMaxMm, m_displayUnit), 0, 'f', dec).arg(sfx));
        if (m_lblRoughReliefZMin) m_lblRoughReliefZMin->setText(QStringLiteral("%1%2").arg(core::AppSettings::mmToUnit(m_roughZMinMm, m_displayUnit), 0, 'f', dec).arg(sfx));
    }
    calculateRoughingSlices();
    syncFeatureZListSorted(currentFeatureZList());
    updateReliefUIState();
    updateRoundoverUIState();
    updateToolCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
}

static QLabel* createSectionHeader(const QString& title, QWidget* parent) {
    auto* lbl = new QLabel(title, parent);
    lbl->setObjectName(QStringLiteral("SectionHeader"));
    return lbl;
}

static QPushButton* createCollapsibleHeader(QWidget* parent) {
    auto* btn = new QPushButton(parent);
    btn->setObjectName(QStringLiteral("CollapsibleHeader"));
    return btn;
}

void ToolpathSettingsDock::setupUi() {
    auto* scroll = new QScrollArea(this);
    m_scrollArea = scroll;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* contentWidget = new QWidget(scroll);
    contentWidget->setObjectName(QStringLiteral("ToolpathSettingsContent"));
    scroll->setStyleSheet(QStringLiteral(
        "QScrollArea { background-color: #141416; border: none; }"
        "QWidget#ToolpathSettingsContent { background-color: #141416; }"
        "QWidget#CardBody {"
        "  background-color: #18181b;"
        "  border: 1px solid #38383c;"
        "  border-radius: 4px;"
        "}"
        "QWidget#CardBody QLabel { background: transparent; border: none; color: #a1a1aa; font-size: 12px; }"
        "QDoubleSpinBox, QSpinBox {"
        "  background-color: #101013;"
        "  border: 1px solid #2e2e33;"
        "  border-radius: 4px;"
        "  color: #f4f4f5;"
        "  padding: 3px 6px;"
        "  padding-right: 20px;"
        "  font-size: 12px;"
        "}"
        "QLineEdit {"
        "  background-color: #101013;"
        "  border: 1px solid #2e2e33;"
        "  border-radius: 4px;"
        "  color: #f4f4f5;"
        "  padding: 3px 6px;"
        "  font-size: 12px;"
        "}"
        "QDoubleSpinBox:focus, QSpinBox:focus, QLineEdit:focus {"
        "  border: 1px solid #D97724;"
        "  background-color: #141418;"
        "}"
        "QDoubleSpinBox:disabled, QSpinBox:disabled, QLineEdit:disabled {"
        "  background-color: #0d0d0f;"
        "  border-color: #222226;"
        "  color: #52525b;"
        "}"
        "QDoubleSpinBox::up-button, QSpinBox::up-button {"
        "  subcontrol-origin: border;"
        "  subcontrol-position: top right;"
        "  width: 18px;"
        "  border-left: 1px solid #27272A;"
        "  border-bottom: 1px solid #222226;"
        "  background-color: #141418;"
        "  border-top-right-radius: 3px;"
        "}"
        "QDoubleSpinBox::up-button:hover, QSpinBox::up-button:hover {"
        "  background-color: #222226;"
        "}"
        "QDoubleSpinBox::down-button, QSpinBox::down-button {"
        "  subcontrol-origin: border;"
        "  subcontrol-position: bottom right;"
        "  width: 18px;"
        "  border-left: 1px solid #27272A;"
        "  background-color: #141418;"
        "  border-bottom-right-radius: 3px;"
        "}"
        "QDoubleSpinBox::down-button:hover, QSpinBox::down-button:hover {"
        "  background-color: #222226;"
        "}"
        "QDoubleSpinBox::up-arrow, QSpinBox::up-arrow {"
        "  image: url(:/icons/icons/common/spin-up.svg);"
        "  width: 8px;"
        "  height: 6px;"
        "}"
        "QDoubleSpinBox::up-arrow:hover, QSpinBox::up-arrow:hover {"
        "  image: url(:/icons/icons/common/spin-up-hover.svg);"
        "}"
        "QDoubleSpinBox::down-arrow, QSpinBox::down-arrow {"
        "  image: url(:/icons/icons/common/spin-down.svg);"
        "  width: 8px;"
        "  height: 6px;"
        "}"
        "QDoubleSpinBox::down-arrow:hover, QSpinBox::down-arrow:hover {"
        "  image: url(:/icons/icons/common/spin-down-hover.svg);"
        "}"
        "QDoubleSpinBox::up-arrow:disabled, QSpinBox::up-arrow:disabled,"
        "QDoubleSpinBox::down-arrow:disabled, QSpinBox::down-arrow:disabled {"
        "  opacity: 30%;"
        "}"
        "QComboBox {"
        "  background-color: #101013;"
        "  border: 1px solid #2e2e33;"
        "  border-radius: 4px;"
        "  color: #f4f4f5;"
        "  padding: 3px 6px;"
        "  font-size: 12px;"
        "}"
        "QComboBox:hover { border-color: #38383c; }"
        "QComboBox:disabled {"
        "  background-color: #101013;"
        "  border: 1px solid #27272a;"
        "  color: #52525b;"
        "}"
        "QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: top right; width: 16px; border: none; }"
        "QComboBox QAbstractItemView {"
        "  background-color: #18181b;"
        "  border: 1px solid #38383c;"
        "  color: #f4f4f5;"
        "  selection-background-color: #38383e;"
        "  selection-color: #ffffff;"
        "  font-size: 12px;"
        "}"
        "QCheckBox { color: #d4d4d8; font-size: 12px; spacing: 6px; background: transparent; }"
        "QCheckBox:disabled { color: #52525b; }"
        "QCheckBox::indicator {"
        "  width: 14px;"
        "  height: 14px;"
        "  background-color: #101013;"
        "  border: 1px solid #38383c;"
        "  border-radius: 3px;"
        "}"
        "QCheckBox::indicator:hover { border-color: #52525b; }"
        "QCheckBox::indicator:checked {"
        "  background-color: #D97724;"
        "  border-color: #D97724;"
        "  image: url(:/icons/icons/common/check.svg);"
        "}"
        "QCheckBox::indicator:disabled {"
        "  background-color: #141416;"
        "  border-color: #27272a;"
        "}"
        "QCheckBox::indicator:checked:disabled {"
        "  background-color: #38383c;"
        "  border-color: #38383c;"
        "  image: url(:/icons/icons/common/check.svg);"
        "}"
        "QRadioButton { color: #d4d4d8; font-size: 12px; spacing: 6px; background: transparent; }"
        "QRadioButton:disabled { color: #52525b; }"
        "QRadioButton::indicator {"
        "  width: 14px;"
        "  height: 14px;"
        "  background-color: #101013;"
        "  border: 1px solid #38383c;"
        "  border-radius: 7px;"
        "}"
        "QRadioButton::indicator:hover { border-color: #52525b; }"
        "QRadioButton::indicator:checked {"
        "  background-color: #18181b;"
        "  border-color: #D97724;"
        "  image: url(:/icons/icons/common/radio-dot.svg);"
        "}"
        "QRadioButton::indicator:disabled {"
        "  background-color: #141416;"
        "  border-color: #27272a;"
        "}"
        "QRadioButton::indicator:checked:disabled {"
        "  background-color: #141416;"
        "  border-color: #52525b;"
        "  image: url(:/icons/icons/common/radio-dot.svg);"
        "}"
        "QWidget#CardBody QLabel:disabled, QLabel:disabled { color: #52525b; }"
        "QPushButton#CardBtn:disabled {"
        "  background-color: #18181b;"
        "  border: 1px solid #27272a;"
        "  color: #52525b;"
        "}"
        "QListWidget {"
        "  background-color: #101013;"
        "  border: 1px solid #2e2e33;"
        "  border-radius: 4px;"
        "  color: #f4f4f5;"
        "  font-size: 12px;"
        "}"
        "QListWidget::item:selected {"
        "  background-color: #D97724;"
        "  color: #ffffff;"
        "}"
        "QListWidget:disabled {"
        "  background-color: #141416;"
        "  border: 1px solid #27272a;"
        "  color: #52525b;"
        "}"
        "QGroupBox {"
        "  background-color: #18181b;"
        "  border: 1px solid #38383c;"
        "  border-radius: 4px;"
        "  margin-top: 6px;"
        "  padding-top: 20px;"
        "  font-weight: 600;"
        "  font-size: 12px;"
        "  color: #e4e4e7;"
        "}"
        "QGroupBox::title {"
        "  subcontrol-origin: padding;"
        "  subcontrol-position: top left;"
        "  left: 6px;"
        "  top: 4px;"
        "  background: transparent;"
        "  border: none;"
        "  border-left: 3px solid #D97724;"
        "  color: #e4e4e7;"
        "  padding-left: 6px;"
        "}"
        "QPushButton#CardBtn {"
        "  background-color: #222226;"
        "  border: 1px solid #38383c;"
        "  color: #d4d4d8;"
        "  padding: 4px 10px;"
        "  border-radius: 4px;"
        "  font-size: 12px;"
        "  font-weight: 600;"
        "}"
        "QPushButton#CardBtn:hover { background-color: #2a2a2e; color: #ffffff; }"
        "QPushButton#CardBtn:pressed { background-color: #1e1e22; }"
        "QPushButton#BtnCalcNow {"
        "  background-color: #222226;"
        "  border: 1px solid #D97724;"
        "  color: #F4F4F5;"
        "  padding: 7px 14px;"
        "  font-weight: 700;"
        "  border-radius: 4px;"
        "  font-size: 12px;"
        "}"
        "QPushButton#BtnCalcNow:hover { background-color: #2A2A2F; border-color: #FF8C00; color: #FFFFFF; }"
        "QPushButton#BtnCalcNow:pressed { background-color: #1E1E22; }"
        "QPushButton#BtnSecondary {"
        "  background-color: #222226;"
        "  border: 1px solid #38383C;"
        "  color: #A1A1AA;"
        "  padding: 7px 12px;"
        "  font-weight: 600;"
        "  border-radius: 4px;"
        "  font-size: 12px;"
        "}"
        "QPushButton#BtnSecondary:hover { background-color: #2A2A2F; border-color: #52525B; color: #FFFFFF; }"
        "QPushButton#BtnSecondary:pressed { background-color: #1E1E22; }"
        "QLabel#SectionHeader {"
        "  background-color: #18181b;"
        "  color: #e4e4e7;"
        "  font-weight: 700;"
        "  font-size: 12px;"
        "  padding: 6px 10px;"
        "  border: 1px solid #38383c;"
        "  border-left: 3px solid #D97724;"
        "  border-radius: 4px;"
        "}"
        "QPushButton#CollapsibleHeader {"
        "  background-color: #18181b;"
        "  color: #e4e4e7;"
        "  font-weight: 700;"
        "  font-size: 12px;"
        "  text-align: left;"
        "  padding: 6px 10px;"
        "  border: 1px solid #38383c;"
        "  border-left: 3px solid #D97724;"
        "  border-radius: 4px;"
        "}"
        "QPushButton#CollapsibleHeader:hover {"
        "  background-color: #222226;"
        "  border-color: #4a4a50;"
        "  border-left: 3px solid #FF8C00;"
        "  color: #ffffff;"
        "}"
        "QPushButton#CollapsibleHeader:pressed {"
        "  background-color: #1e1e22;"
        "}"
    ));

    auto* layout = new QVBoxLayout(contentWidget);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    // 1. Section: Profile Type & Vector Association
    m_profileSectionHeader = createSectionHeader(tr("Profile Type & Vector Association"), contentWidget);
    layout->addWidget(m_profileSectionHeader);
    m_profileBodySide = new QWidget(contentWidget);
    m_profileBodySide->setObjectName(QStringLiteral("CardBody"));
    auto* formSide = new QFormLayout(m_profileBodySide);
    formSide->setContentsMargins(6, 6, 6, 6);
    formSide->setSpacing(7);

    m_comboSide = new QComboBox(m_profileBodySide);
    m_comboSide->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_comboSide->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_comboSide->setMaximumWidth(140);
    m_comboSide->addItem(tr("Outside / Right"), static_cast<int>(cam::ProfileSide::Outside));
    m_comboSide->addItem(tr("Inside / Left"), static_cast<int>(cam::ProfileSide::Inside));
    m_comboSide->addItem(tr("Along"), static_cast<int>(cam::ProfileSide::Along));
    m_comboSide->setToolTip(tr("Profile Cutting Side:\nOutside / Right: Tool cuts outside closed vectors, or to the right of open vectors (node 0 to end)\nInside / Left: Tool cuts inside closed vectors, or to the left of open vectors\nAlong: Tool centerline follows the vector directly"));
    formSide->addRow(tr("Profile:"), m_comboSide);

    auto* lblVectors = new QLabel(tr("Selected Vectors"), m_profileBodySide);
    lblVectors->setStyleSheet(QStringLiteral("color: #FF8C00; font-weight: bold;"));
    lblVectors->setToolTip(tr("Vector Association:\nPerforms profiling on the currently selected vectors (closed or open) in the 2D View"));
    formSide->addRow(tr("Vector Association:"), lblVectors);

    m_spinAllowance = new QDoubleSpinBox(m_profileBodySide);
    m_spinAllowance->setFixedWidth(120);
    registerUnitSpin(m_spinAllowance, SpinUnitKind::FineLength, -50.0, 50.0, 0.1, 0.0);
    m_spinAllowance->setToolTip(tr("Allowance:\nLeaves extra material on the sides for finishing passes (can be positive or negative)"));
    formSide->addRow(tr("Allowance:"), m_spinAllowance);

    m_chkSharpCorners = new QCheckBox(tr("Sharp Corners"), m_profileBodySide);
    m_chkSharpCorners->setChecked(true);
    m_chkSharpCorners->setToolTip(tr("Sharp External Corners:\nMaintains sharp 90-degree outer corners by extending cutting passes"));
    formSide->addRow(QString(), m_chkSharpCorners);

    // Final Pass Thickness
    auto* rowFinalThick = new QHBoxLayout();
    rowFinalThick->setSpacing(6);
    m_chkFinalPassThickness = new QCheckBox(tr("Final Pass Thickness:"), m_profileBodySide);
    m_chkFinalPassThickness->setToolTip(tr("Final Pass Thickness:\nRestricts the depth of the final finishing pass in Z"));
    m_spinFinalPassThickness = new QDoubleSpinBox(m_profileBodySide);
    m_spinFinalPassThickness->setFixedWidth(120);
    registerUnitSpin(m_spinFinalPassThickness, SpinUnitKind::FineLength, 0.05, 100.0, 0.25, 1.0);
    m_spinFinalPassThickness->setEnabled(false);
    m_spinFinalPassThickness->setToolTip(tr("Final Pass Thickness value"));
    rowFinalThick->addWidget(m_chkFinalPassThickness);
    rowFinalThick->addWidget(m_spinFinalPassThickness);
    rowFinalThick->addStretch();
    formSide->addRow(rowFinalThick);

    // Final Pass Allowance
    auto* rowFinalAllow = new QHBoxLayout();
    rowFinalAllow->setSpacing(6);
    m_chkFinalPassAllowance = new QCheckBox(tr("Final Pass Allowance:"), m_profileBodySide);
    m_chkFinalPassAllowance->setToolTip(tr("Final Pass Allowance:\nRadial allowance left to be cleared on the final finishing pass"));
    m_spinFinalPassAllowance = new QDoubleSpinBox(m_profileBodySide);
    m_spinFinalPassAllowance->setFixedWidth(120);
    registerUnitSpin(m_spinFinalPassAllowance, SpinUnitKind::FineLength, 0.01, 20.0, 0.1, 0.5);
    m_spinFinalPassAllowance->setEnabled(false);
    m_spinFinalPassAllowance->setToolTip(tr("Final Pass Allowance value"));
    rowFinalAllow->addWidget(m_chkFinalPassAllowance);
    rowFinalAllow->addWidget(m_spinFinalPassAllowance);
    rowFinalAllow->addStretch();
    formSide->addRow(rowFinalAllow);

    connect(m_comboSide, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ToolpathSettingsDock::updateProfileUIState);
    connect(m_chkFinalPassThickness, &QCheckBox::toggled, this, &ToolpathSettingsDock::updateProfileUIState);
    connect(m_chkFinalPassAllowance, &QCheckBox::toggled, this, &ToolpathSettingsDock::updateProfileUIState);
    updateProfileUIState();

    layout->addWidget(m_profileBodySide);

    // 1a-bis. Section: Edge Roundover / Moulding Strategy (Stage 0E/0F)
    m_roundoverSectionHeader = createSectionHeader(tr("Edge Roundover & Moulding"), contentWidget);
    layout->addWidget(m_roundoverSectionHeader);

    m_roundoverBody = new QWidget(contentWidget);
    m_roundoverBody->setObjectName(QStringLiteral("CardBody"));
    auto* formRoundover = new QFormLayout(m_roundoverBody);
    formRoundover->setContentsMargins(6, 4, 6, 4);
    formRoundover->setSpacing(6);

    m_comboRoundoverSide = new QComboBox(m_roundoverBody);
    m_comboRoundoverSide->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_comboRoundoverSide->addItem(tr("Outside"), static_cast<int>(cam::ProfileSide::Outside));
    m_comboRoundoverSide->addItem(tr("Inside"), static_cast<int>(cam::ProfileSide::Inside));
    m_comboRoundoverSide->setToolTip(tr("Edge Side:\nOutside mills outer panel borders; Inside mills internal cutouts with safe clear-plunge arc leads"));
    formRoundover->addRow(tr("Vector Side:"), m_comboRoundoverSide);

    m_chkRoundoverAutoDepth = new QCheckBox(tr("Auto Depth from Tool Geometry"), m_roundoverBody);
    m_chkRoundoverAutoDepth->setChecked(true);
    m_chkRoundoverAutoDepth->setToolTip(tr("Automatically computes cutting depth from tool radius/cut height plus top step/fillet"));
    formRoundover->addRow(QString(), m_chkRoundoverAutoDepth);

    m_spinRoundoverTopFillet = new QDoubleSpinBox(m_roundoverBody);
    m_spinRoundoverTopFillet->setFixedWidth(120);
    registerUnitSpin(m_spinRoundoverTopFillet, SpinUnitKind::FineLength, 0.0, 50.0, 0.25, 0.0);
    m_spinRoundoverTopFillet->setToolTip(tr("Top Fillet / Step Depth:\nExtra plunge depth below the profile radius or cut height to create a top shoulder step"));
    formRoundover->addRow(tr("Top Fillet / Step:"), m_spinRoundoverTopFillet);

    m_spinRoundoverAllowance = new QDoubleSpinBox(m_roundoverBody);
    m_spinRoundoverAllowance->setFixedWidth(120);
    registerUnitSpin(m_spinRoundoverAllowance, SpinUnitKind::FineLength, -10.0, 50.0, 0.1, 0.0);
    m_spinRoundoverAllowance->setToolTip(tr("Radial Allowance:\nAdditional XY clearance offset applied outside/inside relative to the tip radius"));
    formRoundover->addRow(tr("Radial Allowance:"), m_spinRoundoverAllowance);

    m_spinRoundoverLeadRadius = new QDoubleSpinBox(m_roundoverBody);
    m_spinRoundoverLeadRadius->setFixedWidth(120);
    registerUnitSpin(m_spinRoundoverLeadRadius, SpinUnitKind::FineLength, 0.0, 100.0, 0.5, 0.0);
    m_spinRoundoverLeadRadius->setSpecialValueText(tr("Auto"));
    m_spinRoundoverLeadRadius->setToolTip(tr("Safe Plunge Lead-In/Out Arc Radius:\nSet to Auto (0) to derive a clear plunge radius beyond the tool outer profile"));
    formRoundover->addRow(tr("Lead Arc Radius:"), m_spinRoundoverLeadRadius);

    m_spinRoundoverLeadOvercut = new QDoubleSpinBox(m_roundoverBody);
    m_spinRoundoverLeadOvercut->setFixedWidth(120);
    registerUnitSpin(m_spinRoundoverLeadOvercut, SpinUnitKind::FineLength, 0.0, 50.0, 0.25, 0.0);
    m_spinRoundoverLeadOvercut->setToolTip(tr("Overcut Overlap:\nOptional overlap past closed-contour entry before arc lead-out"));
    formRoundover->addRow(tr("Overcut Overlap:"), m_spinRoundoverLeadOvercut);

    m_chkRoundoverSharpCorners = new QCheckBox(tr("Sharp External Corners"), m_roundoverBody);
    m_chkRoundoverSharpCorners->setChecked(false);
    m_chkRoundoverSharpCorners->setToolTip(tr("Use mitered corners instead of rounded corner rolling on acute exterior edges"));
    formRoundover->addRow(QString(), m_chkRoundoverSharpCorners);

    m_lblRoundoverHint = new QLabel(tr("Plunges clear outside material on tangent arc leads."), m_roundoverBody);
    m_lblRoundoverHint->setObjectName(QStringLiteral("NoticeBanner"));
    m_lblRoundoverHint->setWordWrap(true);
    formRoundover->addRow(m_lblRoundoverHint);

    connect(m_comboRoundoverSide, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ToolpathSettingsDock::updateRoundoverUIState);
    connect(m_chkRoundoverAutoDepth, &QCheckBox::toggled, this, &ToolpathSettingsDock::updateRoundoverUIState);
    connect(m_spinRoundoverTopFillet, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ToolpathSettingsDock::updateRoundoverUIState);
    connect(m_spinRoundoverAllowance, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ToolpathSettingsDock::updateRoundoverUIState);

    m_roundoverSectionHeader->hide();
    m_roundoverBody->hide();
    layout->addWidget(m_roundoverBody);

    // 1b. Section: Pocket / Tool Clearance Strategy (Canonical CAD/CAM)
    m_pocketSectionHeader = createSectionHeader(tr("Tool Clearance Strategy"), contentWidget);
    layout->addWidget(m_pocketSectionHeader);

    m_pocketBodySide = new QWidget(contentWidget);
    m_pocketBodySide->setObjectName(QStringLiteral("CardBody"));
    auto* vPocket = new QVBoxLayout(m_pocketBodySide);
    vPocket->setContentsMargins(6, 4, 6, 4);
    vPocket->setSpacing(6);

    auto* formStrat = new QFormLayout();
    formStrat->setContentsMargins(0, 2, 0, 2);
    formStrat->setSpacing(4);

    m_comboPocketStrategy = new QComboBox(m_pocketBodySide);
    m_comboPocketStrategy->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_comboPocketStrategy->addItem(tr("Offset"), static_cast<int>(cam::PocketStrategy::Offset));
    m_comboPocketStrategy->addItem(tr("Raster"), static_cast<int>(cam::PocketStrategy::Raster));
    m_comboPocketStrategy->setToolTip(tr("Clearance Strategy:\nSelect between Concentric Offset or Linear Raster Pocket milling."));
    formStrat->addRow(tr("Strategy:"), m_comboPocketStrategy);
    vPocket->addLayout(formStrat);

    // Offset details container (Cutting Direction + Start Point)
    m_pocketOffsetDetails = new QWidget(m_pocketBodySide);
    auto* formOffset = new QFormLayout(m_pocketOffsetDetails);
    formOffset->setContentsMargins(0, 2, 0, 2);
    formOffset->setSpacing(4);

    m_comboPocketDirection = new QComboBox(m_pocketOffsetDetails);
    m_comboPocketDirection->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_comboPocketDirection->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_comboPocketDirection->setMaximumWidth(140);
    m_comboPocketDirection->addItem(tr("Climb (Concordante)"), static_cast<int>(cam::PocketDirection::Climb));
    m_comboPocketDirection->addItem(tr("Conventional (Discordante)"), static_cast<int>(cam::PocketDirection::Conventional));
    m_comboPocketDirection->setToolTip(tr("Cutting Direction for offset concentric passes"));
    formOffset->addRow(tr("Cutting Direction:"), m_comboPocketDirection);

    m_comboPocketStartPoint = new QComboBox(m_pocketOffsetDetails);
    m_comboPocketStartPoint->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_comboPocketStartPoint->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_comboPocketStartPoint->setMaximumWidth(140);
    m_comboPocketStartPoint->addItem(tr("Inside (Center Out)"), static_cast<int>(cam::PocketStartPoint::Inside));
    m_comboPocketStartPoint->addItem(tr("Outside (Boundary In)"), static_cast<int>(cam::PocketStartPoint::Outside));
    m_comboPocketStartPoint->setToolTip(tr("Start Point:\nInside: Clears from center pocket core outwards towards walls\nOutside: Clears from outer walls inwards towards center"));
    formOffset->addRow(tr("Start Point:"), m_comboPocketStartPoint);
    vPocket->addWidget(m_pocketOffsetDetails);

    // Raster details container (Angle)
    m_pocketRasterDetails = new QWidget(m_pocketBodySide);
    auto* formRaster = new QFormLayout(m_pocketRasterDetails);
    formRaster->setContentsMargins(0, 4, 0, 4);
    formRaster->setSpacing(7);

    m_spinPocketRasterAngle = new QDoubleSpinBox(m_pocketRasterDetails);
    m_spinPocketRasterAngle->setFixedWidth(120);
    m_spinPocketRasterAngle->setRange(0.0, 360.0);
    m_spinPocketRasterAngle->setDecimals(1);
    m_spinPocketRasterAngle->setValue(0.0);
    m_spinPocketRasterAngle->setSuffix(QStringLiteral(" °"));
    m_spinPocketRasterAngle->setToolTip(tr("Raster Angle:\nAngle in degrees for the linear parallel cutting passes (0° = horizontal, 90° = vertical)"));
    formRaster->addRow(tr("Raster Angle:"), m_spinPocketRasterAngle);
    m_pocketRasterDetails->setVisible(false);
    vPocket->addWidget(m_pocketRasterDetails);

    // Common pocket parameters form: Profile cleanup pass, Stay-down, Independent Depth, Allowance, Tolerance
    auto* formPocketCommon = new QFormLayout();
    formPocketCommon->setContentsMargins(0, 4, 0, 4);
    formPocketCommon->setSpacing(7);

    m_chkPocketProfilePass = new QCheckBox(tr("Profile Cleanup Pass"), m_pocketBodySide);
    m_chkPocketProfilePass->setChecked(true);
    m_chkPocketProfilePass->setToolTip(tr("Profile Cleanup Pass:\nPerforms a continuous contouring pass along outer walls and islands to eliminate scallops"));
    formPocketCommon->addRow(m_chkPocketProfilePass);

    auto* rowProfileFeed = new QHBoxLayout();
    rowProfileFeed->setContentsMargins(0, 0, 0, 0);
    rowProfileFeed->setSpacing(6);
    rowProfileFeed->addSpacing(18);
    m_chkPocketProfileFeed = new QCheckBox(tr("Feed Rate:"), m_pocketBodySide);
    m_chkPocketProfileFeed->setToolTip(tr("Feed Rate:\nDedicated feed rate for profile cleanup pass to prevent corner rounding at high speed"));
    m_spinPocketProfileFeed = new QDoubleSpinBox(m_pocketBodySide);
    m_spinPocketProfileFeed->setFixedWidth(120);
    registerUnitSpin(m_spinPocketProfileFeed, SpinUnitKind::FeedRate, 1.0, 50000.0, 100.0, 1000.0);
    m_spinPocketProfileFeed->setEnabled(false);
    rowProfileFeed->addWidget(m_chkPocketProfileFeed);
    rowProfileFeed->addWidget(m_spinPocketProfileFeed);
    rowProfileFeed->addStretch();
    formPocketCommon->addRow(rowProfileFeed);

    connect(m_chkPocketProfileFeed, &QCheckBox::toggled, m_spinPocketProfileFeed, &QDoubleSpinBox::setEnabled);
    connect(m_chkPocketProfilePass, &QCheckBox::toggled, this, [this](bool checked) {
        if (m_chkPocketProfileFeed) {
            m_chkPocketProfileFeed->setEnabled(checked);
            if (m_spinPocketProfileFeed) {
                m_spinPocketProfileFeed->setEnabled(checked && m_chkPocketProfileFeed->isChecked());
            }
        }
    });

    m_chkStayDown = new QCheckBox(tr("Keep Tool Down (Stay-Down)"), m_pocketBodySide);
    m_chkStayDown->setChecked(true);
    m_chkStayDown->setToolTip(tr("Keep Tool Down (Stay-Down):\nKeeps tool down between adjacent passes without retracting to Safe Z (moves at cutting feed rate).\nAutomatically retracts to Safe Z if an island or boundary is in between."));
    formPocketCommon->addRow(m_chkStayDown);

    m_spinPocketAllowance = new QDoubleSpinBox(m_pocketBodySide);
    m_spinPocketAllowance->setFixedWidth(120);
    registerUnitSpin(m_spinPocketAllowance, SpinUnitKind::FineLength, -50.0, 50.0, 0.1, 0.0);
    m_spinPocketAllowance->setToolTip(tr("Allowance:\nRadial stock allowance left on outer walls and around islands"));
    formPocketCommon->addRow(tr("Allowance:"), m_spinPocketAllowance);

    m_spinPocketTolerance = new QDoubleSpinBox(m_pocketBodySide);
    m_spinPocketTolerance->setFixedWidth(120);
    registerUnitSpin(m_spinPocketTolerance, SpinUnitKind::FineLength, 0.001, 1.0, 0.005, 0.010);
    m_spinPocketTolerance->setToolTip(tr("Tolerance:\nCurve discretization tolerance"));
    formPocketCommon->addRow(tr("Tolerance:"), m_spinPocketTolerance);

    vPocket->addLayout(formPocketCommon);
    m_pocketSectionHeader->setVisible(false);
    m_pocketBodySide->setVisible(false);
    layout->addWidget(m_pocketBodySide);

    connect(m_comboPocketStrategy, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ToolpathSettingsDock::updatePocketUIState);

    // 1c. Section: Relief 3D Machining Area
    m_reliefAreaSectionHeader = createSectionHeader(tr("Machining Area"), contentWidget);
    layout->addWidget(m_reliefAreaSectionHeader);

    m_reliefAreaBody = new QWidget(contentWidget);
    m_reliefAreaBody->setObjectName(QStringLiteral("CardBody"));
    auto* vReliefArea = new QVBoxLayout(m_reliefAreaBody);
    vReliefArea->setContentsMargins(6, 4, 6, 4);
    vReliefArea->setSpacing(6);

    auto* formReliefArea = new QFormLayout();
    formReliefArea->setContentsMargins(0, 2, 0, 2);
    formReliefArea->setSpacing(4);

    m_comboReliefArea = new QComboBox(m_reliefAreaBody);
    m_comboReliefArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_comboReliefArea->addItem(tr("Whole Relief"), static_cast<int>(cam::ReliefMachiningArea::WholeRelief));
    m_comboReliefArea->addItem(tr("Selected Vectors"), static_cast<int>(cam::ReliefMachiningArea::SelectedVectors));
    m_comboReliefArea->addItem(tr("Automatic Boundary"), static_cast<int>(cam::ReliefMachiningArea::AutomaticBoundary));
    m_comboReliefArea->setToolTip(tr("Select region of model to machine:\nWhole Relief: entire composite surface\nSelected Vectors: inside or outside boundary vectors\nAutomatic Boundary: non-zero relief silhouette"));
    formReliefArea->addRow(tr("Area:"), m_comboReliefArea);
    vReliefArea->addLayout(formReliefArea);

    m_reliefVectorOptionsContainer = new QWidget(m_reliefAreaBody);
    auto* vVecOpts = new QVBoxLayout(m_reliefVectorOptionsContainer);
    vVecOpts->setContentsMargins(0, 2, 0, 2);
    vVecOpts->setSpacing(6);

    auto* rowRadio = new QHBoxLayout();
    rowRadio->setSpacing(12);
    m_radioReliefInsideVector = new QRadioButton(tr("Inside Vector"), m_reliefVectorOptionsContainer);
    m_radioReliefInsideVector->setChecked(true);
    m_radioReliefOutsideVector = new QRadioButton(tr("Outside Vector"), m_reliefVectorOptionsContainer);

    m_groupReliefVectorSide = new QButtonGroup(this);
    m_groupReliefVectorSide->addButton(m_radioReliefInsideVector);
    m_groupReliefVectorSide->addButton(m_radioReliefOutsideVector);

    rowRadio->addWidget(m_radioReliefInsideVector);
    rowRadio->addWidget(m_radioReliefOutsideVector);
    rowRadio->addStretch();
    vVecOpts->addLayout(rowRadio);

    m_reliefVectorOptionsContainer->setVisible(false);
    vReliefArea->addWidget(m_reliefVectorOptionsContainer);

    m_reliefBoundaryOffsetContainer = new QWidget(m_reliefAreaBody);
    auto* vBndOff = new QVBoxLayout(m_reliefBoundaryOffsetContainer);
    vBndOff->setContentsMargins(0, 2, 0, 2);
    vBndOff->setSpacing(6);

    auto* formBndOff = new QFormLayout();
    formBndOff->setContentsMargins(0, 0, 0, 0);
    formBndOff->setSpacing(4);

    m_spinReliefBoundaryOffset = new QDoubleSpinBox(m_reliefBoundaryOffsetContainer);
    m_spinReliefBoundaryOffset->setFixedWidth(120);
    registerUnitSpin(m_spinReliefBoundaryOffset, SpinUnitKind::FineLength, 0.0, 200.0, 0.5, 0.0);
    m_spinReliefBoundaryOffset->setToolTip(tr("Distance from tool center to shrink (Inward) or expand (Outward) the boundary. Set 0 to stop tool center on the boundary."));
    formBndOff->addRow(tr("Boundary Offset:"), m_spinReliefBoundaryOffset);

    m_comboReliefBoundaryDirection = new QComboBox(m_reliefBoundaryOffsetContainer);
    m_comboReliefBoundaryDirection->addItem(tr("Inward (Shrink)"), static_cast<int>(cam::ReliefBoundaryOffsetDirection::Inward));
    m_comboReliefBoundaryDirection->addItem(tr("Outward (Expand)"), static_cast<int>(cam::ReliefBoundaryOffsetDirection::Outward));
    m_comboReliefBoundaryDirection->setToolTip(tr("Inward keeps the tool inside the silhouette/vector (prevents plunging off vertical relief edges).\nOutward expands past the boundary."));
    formBndOff->addRow(tr("Offset Direction:"), m_comboReliefBoundaryDirection);
    vBndOff->addLayout(formBndOff);

    m_lblReliefNotice = new QLabel(
        tr("Notice: Tool center stops directly on the boundary."),
        m_reliefBoundaryOffsetContainer);
    m_lblReliefNotice->setObjectName(QStringLiteral("NoticeBanner"));
    m_lblReliefNotice->setWordWrap(true);
    vBndOff->addWidget(m_lblReliefNotice);

    m_reliefBoundaryOffsetContainer->setVisible(false);
    vReliefArea->addWidget(m_reliefBoundaryOffsetContainer);

    m_reliefAreaSectionHeader->setVisible(false);
    m_reliefAreaBody->setVisible(false);
    layout->addWidget(m_reliefAreaBody);

    connect(m_comboReliefArea, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ToolpathSettingsDock::updateReliefUIState);
    connect(m_spinReliefBoundaryOffset, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &ToolpathSettingsDock::updateReliefUIState);
    connect(m_comboReliefBoundaryDirection, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ToolpathSettingsDock::updateReliefUIState);

    // 1d. Section: Relief 3D Finishing Options
    m_reliefFinishingSectionHeader = createSectionHeader(tr("Finishing Options"), contentWidget);
    layout->addWidget(m_reliefFinishingSectionHeader);

    m_reliefFinishingBody = new QWidget(contentWidget);
    m_reliefFinishingBody->setObjectName(QStringLiteral("CardBody"));
    auto* vReliefFinishing = new QVBoxLayout(m_reliefFinishingBody);
    vReliefFinishing->setContentsMargins(6, 4, 6, 4);
    vReliefFinishing->setSpacing(6);

    auto* formReliefStrat = new QFormLayout();
    formReliefStrat->setContentsMargins(0, 2, 0, 2);
    formReliefStrat->setSpacing(4);

    m_comboReliefStrategy = new QComboBox(m_reliefFinishingBody);
    m_comboReliefStrategy->addItem(tr("Raster"), static_cast<int>(cam::ReliefStrategy::Raster));
    m_comboReliefStrategy->addItem(tr("Offset"), static_cast<int>(cam::ReliefStrategy::Offset));
    m_comboReliefStrategy->setToolTip(tr("Finishing strategy:\nRaster: Parallel raster linear passes\nOffset: Concentric contour passes"));
    formReliefStrat->addRow(tr("Strategy:"), m_comboReliefStrategy);
    vReliefFinishing->addLayout(formReliefStrat);

    m_reliefRasterDetails = new QWidget(m_reliefFinishingBody);
    auto* formReliefRaster = new QFormLayout(m_reliefRasterDetails);
    formReliefRaster->setContentsMargins(0, 2, 0, 2);
    formReliefRaster->setSpacing(4);

    m_spinReliefRasterAngle = new QDoubleSpinBox(m_reliefRasterDetails);
    m_spinReliefRasterAngle->setFixedWidth(120);
    m_spinReliefRasterAngle->setRange(0.0, 360.0);
    m_spinReliefRasterAngle->setDecimals(1);
    m_spinReliefRasterAngle->setValue(0.0);
    m_spinReliefRasterAngle->setSuffix(QStringLiteral(" °"));
    m_spinReliefRasterAngle->setToolTip(tr("Raster pass cutting angle (0° = along X, 90° = along Y)"));
    formReliefRaster->addRow(tr("Angle:"), m_spinReliefRasterAngle);
    vReliefFinishing->addWidget(m_reliefRasterDetails);

    m_reliefOffsetDetails = new QWidget(m_reliefFinishingBody);
    auto* vReliefOffDetails = new QVBoxLayout(m_reliefOffsetDetails);
    vReliefOffDetails->setContentsMargins(0, 2, 0, 2);
    vReliefOffDetails->setSpacing(4);

    auto* lblRelCutDir = new QLabel(tr("Cutting Direction:"), m_reliefOffsetDetails);
    lblRelCutDir->setObjectName(QStringLiteral("SubSectionTitle"));
    vReliefOffDetails->addWidget(lblRelCutDir);
    auto* rowRelCutDir = new QHBoxLayout();
    m_radioReliefClimb = new QRadioButton(tr("Climb"), m_reliefOffsetDetails);
    m_radioReliefClimb->setChecked(true);
    m_radioReliefConventional = new QRadioButton(tr("Conventional"), m_reliefOffsetDetails);
    m_groupReliefCutDir = new QButtonGroup(this);
    m_groupReliefCutDir->addButton(m_radioReliefClimb);
    m_groupReliefCutDir->addButton(m_radioReliefConventional);
    rowRelCutDir->addWidget(m_radioReliefClimb);
    rowRelCutDir->addWidget(m_radioReliefConventional);
    rowRelCutDir->addStretch();
    vReliefOffDetails->addLayout(rowRelCutDir);

    auto* lblRelStartFrom = new QLabel(tr("Start From:"), m_reliefOffsetDetails);
    lblRelStartFrom->setObjectName(QStringLiteral("SubSectionTitle"));
    vReliefOffDetails->addWidget(lblRelStartFrom);
    auto* rowRelStartFrom = new QHBoxLayout();
    m_radioReliefStartIn = new QRadioButton(tr("Inside"), m_reliefOffsetDetails);
    m_radioReliefStartIn->setChecked(true);
    m_radioReliefStartOut = new QRadioButton(tr("Outside"), m_reliefOffsetDetails);
    m_groupReliefStartFrom = new QButtonGroup(this);
    m_groupReliefStartFrom->addButton(m_radioReliefStartIn);
    m_groupReliefStartFrom->addButton(m_radioReliefStartOut);
    rowRelStartFrom->addWidget(m_radioReliefStartIn);
    rowRelStartFrom->addWidget(m_radioReliefStartOut);
    rowRelStartFrom->addStretch();
    vReliefOffDetails->addLayout(rowRelStartFrom);

    m_reliefOffsetDetails->setVisible(false);
    vReliefFinishing->addWidget(m_reliefOffsetDetails);

    m_chkReliefStayDown = new QCheckBox(tr("Use smooth stay-down connections"), m_reliefFinishingBody);
    m_chkReliefStayDown->setChecked(true);
    m_chkReliefStayDown->setToolTip(tr("Maintain tool near the surface across adjacent passes, eliminating unnecessary Safe Z retracts"));
    vReliefFinishing->addWidget(m_chkReliefStayDown);

    auto* formReliefCommon = new QFormLayout();
    formReliefCommon->setContentsMargins(0, 2, 0, 2);
    formReliefCommon->setSpacing(4);
    m_spinReliefAllowance = new QDoubleSpinBox(m_reliefFinishingBody);
    m_spinReliefAllowance->setFixedWidth(120);
    registerUnitSpin(m_spinReliefAllowance, SpinUnitKind::FineLength, -10.0, 10.0, 0.1, 0.0);
    m_spinReliefAllowance->setToolTip(tr("Machining allowance left on surface (0 for pure finishing)"));
    formReliefCommon->addRow(tr("Allowance:"), m_spinReliefAllowance);
    vReliefFinishing->addLayout(formReliefCommon);

    m_reliefFinishingSectionHeader->setVisible(false);
    m_reliefFinishingBody->setVisible(false);
    layout->addWidget(m_reliefFinishingBody);

    connect(m_comboReliefStrategy, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ToolpathSettingsDock::updateReliefUIState);

    // 1e. Section: 3D Z-Level Roughing - Relief Information
    m_roughReliefSectionHeader = createSectionHeader(tr("Relief"), contentWidget);
    layout->addWidget(m_roughReliefSectionHeader);

    m_roughReliefBody = new QWidget(contentWidget);
    m_roughReliefBody->setObjectName(QStringLiteral("CardBody"));
    auto* vRoughRelief = new QVBoxLayout(m_roughReliefBody);
    vRoughRelief->setContentsMargins(6, 4, 6, 4);
    vRoughRelief->setSpacing(4);

    auto* formRoughRelief = new QFormLayout();
    formRoughRelief->setContentsMargins(0, 2, 0, 2);
    formRoughRelief->setSpacing(4);

    m_lblRoughReliefThickness = new QLabel(tr("0.00 mm"), m_roughReliefBody);
    m_lblRoughReliefThickness->setObjectName(QStringLiteral("lblRoughReliefThickness"));
    m_lblRoughReliefThickness->setStyleSheet(QStringLiteral("font-weight: bold; color: #f4f4f5; font-size: 11px;"));
    m_lblRoughReliefZMax = new QLabel(tr("0.00 mm"), m_roughReliefBody);
    m_lblRoughReliefZMax->setObjectName(QStringLiteral("lblRoughReliefZMax"));
    m_lblRoughReliefZMax->setStyleSheet(QStringLiteral("font-weight: bold; color: #f4f4f5; font-size: 11px;"));
    m_lblRoughReliefZMin = new QLabel(tr("0.00 mm"), m_roughReliefBody);
    m_lblRoughReliefZMin->setObjectName(QStringLiteral("lblRoughReliefZMin"));
    m_lblRoughReliefZMin->setStyleSheet(QStringLiteral("font-weight: bold; color: #f4f4f5; font-size: 11px;"));

    formRoughRelief->addRow(tr("Thickness:"), m_lblRoughReliefThickness);
    formRoughRelief->addRow(tr("ZMax:"), m_lblRoughReliefZMax);
    formRoughRelief->addRow(tr("ZMin:"), m_lblRoughReliefZMin);
    vRoughRelief->addLayout(formRoughRelief);

    m_roughReliefSectionHeader->setVisible(false);
    m_roughReliefBody->setVisible(false);
    layout->addWidget(m_roughReliefBody);

    // 1f. Section: 3D Z-Level Roughing - Machining Area
    m_roughAreaSectionHeader = createSectionHeader(tr("Machining Area"), contentWidget);
    layout->addWidget(m_roughAreaSectionHeader);

    m_roughAreaBody = new QWidget(contentWidget);
    m_roughAreaBody->setObjectName(QStringLiteral("CardBody"));
    auto* vRoughArea = new QVBoxLayout(m_roughAreaBody);
    vRoughArea->setContentsMargins(6, 4, 6, 4);
    vRoughArea->setSpacing(6);

    m_radioRoughAreaWhole = new QRadioButton(tr("Whole Relief"), m_roughAreaBody);
    m_radioRoughAreaWhole->setChecked(true);
    m_radioRoughAreaVector = new QRadioButton(tr("Selected Vector"), m_roughAreaBody);
    m_radioRoughAreaAuto = new QRadioButton(tr("Automatic Boundary"), m_roughAreaBody);

    m_groupRoughArea = new QButtonGroup(this);
    m_groupRoughArea->addButton(m_radioRoughAreaWhole);
    m_groupRoughArea->addButton(m_radioRoughAreaVector);
    m_groupRoughArea->addButton(m_radioRoughAreaAuto);

    vRoughArea->addWidget(m_radioRoughAreaWhole);
    vRoughArea->addWidget(m_radioRoughAreaVector);
    vRoughArea->addWidget(m_radioRoughAreaAuto);

    auto* formRoughAreaOff = new QFormLayout();
    formRoughAreaOff->setContentsMargins(0, 2, 0, 2);
    formRoughAreaOff->setSpacing(4);
    m_spinRoughAreaOffset = new QDoubleSpinBox(m_roughAreaBody);
    m_spinRoughAreaOffset->setFixedWidth(120);
    registerUnitSpin(m_spinRoughAreaOffset, SpinUnitKind::FineLength, -100.0, 100.0, 0.5, 0.0);
    m_spinRoughAreaOffset->setToolTip(tr("Offset boundary expansion/contraction"));
    formRoughAreaOff->addRow(tr("Offset:"), m_spinRoughAreaOffset);
    vRoughArea->addLayout(formRoughAreaOff);

    m_roughAreaSectionHeader->setVisible(false);
    m_roughAreaBody->setVisible(false);
    layout->addWidget(m_roughAreaBody);

    // 1g. Section: 3D Z-Level Roughing - Z Slices / Layers
    m_roughLayersSectionHeader = createSectionHeader(tr("Z Slices"), contentWidget);
    layout->addWidget(m_roughLayersSectionHeader);

    m_roughLayersBody = new QWidget(contentWidget);
    m_roughLayersBody->setObjectName(QStringLiteral("CardBody"));
    auto* vRoughLayers = new QVBoxLayout(m_roughLayersBody);
    vRoughLayers->setContentsMargins(6, 4, 6, 4);
    vRoughLayers->setSpacing(6);

    m_chkRoughUseModelLimits = new QCheckBox(tr("Use Model Limits"), m_roughLayersBody);
    m_chkRoughUseModelLimits->setChecked(true);
    vRoughLayers->addWidget(m_chkRoughUseModelLimits);

    auto* formRoughLayers = new QFormLayout();
    formRoughLayers->setContentsMargins(0, 2, 0, 2);
    formRoughLayers->setSpacing(4);

    m_spinRoughStartZ = new QDoubleSpinBox(m_roughLayersBody);
    m_spinRoughStartZ->setFixedWidth(120);
    registerUnitSpin(m_spinRoughStartZ, SpinUnitKind::CoarseLength, -1000.0, 1000.0, 0.5, 0.0);
    formRoughLayers->addRow(tr("Start Z / Surface:"), m_spinRoughStartZ);

    m_spinRoughAllowance = new QDoubleSpinBox(m_roughLayersBody);
    m_spinRoughAllowance->setFixedWidth(120);
    registerUnitSpin(m_spinRoughAllowance, SpinUnitKind::FineLength, 0.0, 50.0, 0.1, 0.5);
    m_spinRoughAllowance->setToolTip(tr("Protective stock allowance left over the 3D relief for finishing"));
    formRoughLayers->addRow(tr("Allowance:"), m_spinRoughAllowance);

    m_spinRoughLastZ = new QDoubleSpinBox(m_roughLayersBody);
    m_spinRoughLastZ->setFixedWidth(120);
    registerUnitSpin(m_spinRoughLastZ, SpinUnitKind::CoarseLength, -1000.0, 1000.0, 0.5, -4.45);
    formRoughLayers->addRow(tr("Last Z Layer:"), m_spinRoughLastZ);

    m_lblRoughNumSlices = new QLabel(tr("<undefined>"), m_roughLayersBody);
    m_lblRoughNumSlices->setObjectName(QStringLiteral("lblRoughNumSlices"));
    m_lblRoughNumSlices->setStyleSheet(QStringLiteral("color: #D97724; font-weight: bold;"));
    formRoughLayers->addRow(tr("Number of Slices:"), m_lblRoughNumSlices);

    m_lblRoughSliceThickness = new QLabel(tr("<undefined>"), m_roughLayersBody);
    m_lblRoughSliceThickness->setObjectName(QStringLiteral("lblRoughSliceThickness"));
    m_lblRoughSliceThickness->setStyleSheet(QStringLiteral("color: #D97724; font-weight: bold;"));
    formRoughLayers->addRow(tr("Slice Thickness:"), m_lblRoughSliceThickness);

    vRoughLayers->addLayout(formRoughLayers);

    m_btnRoughApplyLayers = new QPushButton(tr("Apply"), m_roughLayersBody);
    m_btnRoughApplyLayers->setFixedWidth(90);
    m_btnRoughApplyLayers->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: #27272a; border: 1px solid #3f3f46; border-radius: 4px; padding: 4px 8px; font-weight: bold; color: #f4f4f5; }"
        "QPushButton:hover { background-color: #3f3f46; }"
        "QPushButton:pressed { background-color: #D97724; color: #ffffff; }"
    ));
    auto* rowApply = new QHBoxLayout();
    rowApply->addStretch();
    rowApply->addWidget(m_btnRoughApplyLayers);
    vRoughLayers->addLayout(rowApply);

    m_roughLayersSectionHeader->setVisible(false);
    m_roughLayersBody->setVisible(false);
    layout->addWidget(m_roughLayersBody);

    // 1h. Section: 3D Z-Level Roughing - Strategy
    m_roughStrategySectionHeader = createSectionHeader(tr("Strategy"), contentWidget);
    layout->addWidget(m_roughStrategySectionHeader);

    m_roughStrategyBody = new QWidget(contentWidget);
    m_roughStrategyBody->setObjectName(QStringLiteral("CardBody"));
    auto* vRoughStrat = new QVBoxLayout(m_roughStrategyBody);
    vRoughStrat->setContentsMargins(6, 4, 6, 4);
    vRoughStrat->setSpacing(6);

    auto* rowStratRadios = new QHBoxLayout();
    m_radioRoughStrategyOffset = new QRadioButton(tr("Offset"), m_roughStrategyBody);
    m_radioRoughStrategyOffset->setChecked(true);
    m_radioRoughStrategyRaster = new QRadioButton(tr("Raster"), m_roughStrategyBody);

    m_groupRoughStrategy = new QButtonGroup(this);
    m_groupRoughStrategy->addButton(m_radioRoughStrategyOffset);
    m_groupRoughStrategy->addButton(m_radioRoughStrategyRaster);

    rowStratRadios->addWidget(m_radioRoughStrategyOffset);
    rowStratRadios->addWidget(m_radioRoughStrategyRaster);
    rowStratRadios->addStretch();
    vRoughStrat->addLayout(rowStratRadios);

    // Offset Details
    m_roughOffsetDetails = new QWidget(m_roughStrategyBody);
    auto* vOffDetails = new QVBoxLayout(m_roughOffsetDetails);
    vOffDetails->setContentsMargins(0, 2, 0, 2);
    vOffDetails->setSpacing(4);

    auto* lblCutDir = new QLabel(tr("Cutting Direction:"), m_roughOffsetDetails);
    lblCutDir->setStyleSheet(QStringLiteral("font-weight: bold; color: #d4d4d8; font-size: 11px;"));
    vOffDetails->addWidget(lblCutDir);
    auto* rowCutDir = new QHBoxLayout();
    m_radioRoughClimb = new QRadioButton(tr("Climb"), m_roughOffsetDetails);
    m_radioRoughClimb->setChecked(true);
    m_radioRoughConventional = new QRadioButton(tr("Conventional"), m_roughOffsetDetails);

    m_groupRoughCutDir = new QButtonGroup(this);
    m_groupRoughCutDir->addButton(m_radioRoughClimb);
    m_groupRoughCutDir->addButton(m_radioRoughConventional);

    rowCutDir->addWidget(m_radioRoughClimb);
    rowCutDir->addWidget(m_radioRoughConventional);
    rowCutDir->addStretch();
    vOffDetails->addLayout(rowCutDir);

    auto* lblStartFrom = new QLabel(tr("Start From:"), m_roughOffsetDetails);
    lblStartFrom->setStyleSheet(QStringLiteral("font-weight: bold; color: #d4d4d8; font-size: 11px;"));
    vOffDetails->addWidget(lblStartFrom);
    auto* rowStartFrom = new QHBoxLayout();
    m_radioRoughStartOut = new QRadioButton(tr("Outside"), m_roughOffsetDetails);
    m_radioRoughStartIn = new QRadioButton(tr("Inside"), m_roughOffsetDetails);
    m_radioRoughStartIn->setChecked(true);

    m_groupRoughStartFrom = new QButtonGroup(this);
    m_groupRoughStartFrom->addButton(m_radioRoughStartOut);
    m_groupRoughStartFrom->addButton(m_radioRoughStartIn);

    rowStartFrom->addWidget(m_radioRoughStartOut);
    rowStartFrom->addWidget(m_radioRoughStartIn);
    rowStartFrom->addStretch();
    vOffDetails->addLayout(rowStartFrom);
    vRoughStrat->addWidget(m_roughOffsetDetails);

    // Raster Details
    m_roughRasterDetails = new QWidget(m_roughStrategyBody);
    auto* vRastDetails = new QVBoxLayout(m_roughRasterDetails);
    vRastDetails->setContentsMargins(0, 2, 0, 2);
    vRastDetails->setSpacing(4);

    auto* formRasterAngle = new QFormLayout();
    formRasterAngle->setContentsMargins(0, 0, 0, 0);
    formRasterAngle->setSpacing(4);
    m_spinRoughRasterAngle = new QDoubleSpinBox(m_roughRasterDetails);
    m_spinRoughRasterAngle->setFixedWidth(120);
    m_spinRoughRasterAngle->setRange(0.0, 360.0);
    m_spinRoughRasterAngle->setValue(0.0);
    m_spinRoughRasterAngle->setSuffix(QStringLiteral(" °"));
    formRasterAngle->addRow(tr("Angle:"), m_spinRoughRasterAngle);
    vRastDetails->addLayout(formRasterAngle);

    auto* lblProfPass = new QLabel(tr("Profile Pass:"), m_roughRasterDetails);
    lblProfPass->setStyleSheet(QStringLiteral("font-weight: bold; color: #d4d4d8; font-size: 11px;"));
    vRastDetails->addWidget(lblProfPass);

    auto* rowProfPass = new QHBoxLayout();
    m_radioRoughProfileNone = new QRadioButton(tr("None"), m_roughRasterDetails);
    m_radioRoughProfileNone->setChecked(true);
    m_radioRoughProfileFirst = new QRadioButton(tr("First"), m_roughRasterDetails);
    m_radioRoughProfileLast = new QRadioButton(tr("Last"), m_roughRasterDetails);

    m_groupRoughProfilePass = new QButtonGroup(this);
    m_groupRoughProfilePass->addButton(m_radioRoughProfileNone);
    m_groupRoughProfilePass->addButton(m_radioRoughProfileFirst);
    m_groupRoughProfilePass->addButton(m_radioRoughProfileLast);

    rowProfPass->addWidget(m_radioRoughProfileNone);
    rowProfPass->addWidget(m_radioRoughProfileFirst);
    rowProfPass->addWidget(m_radioRoughProfileLast);
    rowProfPass->addStretch();
    vRastDetails->addLayout(rowProfPass);
    m_roughRasterDetails->setVisible(false);
    vRoughStrat->addWidget(m_roughRasterDetails);

    m_roughStrategySectionHeader->setVisible(false);
    m_roughStrategyBody->setVisible(false);
    layout->addWidget(m_roughStrategyBody);

    connect(m_radioRoughStrategyOffset, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateRoughingUIState);
    connect(m_radioRoughStrategyRaster, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateRoughingUIState);
    connect(m_chkRoughUseModelLimits, &QCheckBox::toggled, this, &ToolpathSettingsDock::updateRoughingUIState);
    connect(m_btnRoughApplyLayers, &QPushButton::clicked, this, &ToolpathSettingsDock::calculateRoughingSlices);

    // 1i. Section: 3D Feature Machining - Feature Type & Dimensions
    m_featTypeSectionHeader = createSectionHeader(tr("Feature Type"), contentWidget);
    layout->addWidget(m_featTypeSectionHeader);

    m_featTypeBody = new QWidget(contentWidget);
    m_featTypeBody->setObjectName(QStringLiteral("CardBody"));
    auto* vFeatType = new QVBoxLayout(m_featTypeBody);
    vFeatType->setContentsMargins(6, 6, 6, 6);
    vFeatType->setSpacing(6);

    m_radioFeatPositive = new QRadioButton(tr("Positive Feature"), m_featTypeBody);
    m_radioFeatPositive->setChecked(true);
    m_radioFeatNegative = new QRadioButton(tr("Negative Feature"), m_featTypeBody);
    m_radioFeatCenterline = new QRadioButton(tr("Centerline Feature"), m_featTypeBody);

    m_groupFeatureType = new QButtonGroup(this);
    m_groupFeatureType->addButton(m_radioFeatPositive);
    m_groupFeatureType->addButton(m_radioFeatNegative);
    m_groupFeatureType->addButton(m_radioFeatCenterline);

    vFeatType->addWidget(m_radioFeatPositive);
    vFeatType->addWidget(m_radioFeatNegative);
    vFeatType->addWidget(m_radioFeatCenterline);

    auto* rowFeatSize = new QHBoxLayout();
    rowFeatSize->setSpacing(6);
    m_lblFeatSize = new QLabel(tr("Feature Height:"), m_featTypeBody);
    m_spinFeatSize = new QDoubleSpinBox(m_featTypeBody);
    m_spinFeatSize->setFixedWidth(120);
    registerUnitSpin(m_spinFeatSize, SpinUnitKind::CoarseLength, 0.0, 1000.0, 0.5, 2.0);
    m_spinFeatSize->setToolTip(tr("Feature Height (Positive) or Depth (Negative / Centerline)"));
    rowFeatSize->addWidget(m_lblFeatSize);
    rowFeatSize->addStretch();
    rowFeatSize->addWidget(m_spinFeatSize);
    vFeatType->addLayout(rowFeatSize);

    m_featEdgeSection = new QWidget(m_featTypeBody);
    auto* vFeatEdge = new QVBoxLayout(m_featEdgeSection);
    vFeatEdge->setContentsMargins(0, 4, 0, 0);
    vFeatEdge->setSpacing(4);

    m_radioFeatTopEdge = new QRadioButton(tr("Vector on Top Edge"), m_featEdgeSection);
    m_radioFeatTopEdge->setChecked(true);
    m_radioFeatBottomEdge = new QRadioButton(tr("Vector on Bottom Edge"), m_featEdgeSection);
    m_groupFeatEdgeRef = new QButtonGroup(this);
    m_groupFeatEdgeRef->addButton(m_radioFeatTopEdge);
    m_groupFeatEdgeRef->addButton(m_radioFeatBottomEdge);
    vFeatEdge->addWidget(m_radioFeatTopEdge);
    vFeatEdge->addWidget(m_radioFeatBottomEdge);

    m_chkFeatSharpenTop = new QCheckBox(tr("Sharpen Top"), m_featEdgeSection);
    m_chkFeatSharpenTop->setToolTip(tr("Sharpen acute corners at the top surface using 3D tapered corner lifts"));
    m_chkFeatSharpenBase = new QCheckBox(tr("Sharpen Base"), m_featEdgeSection);
    m_chkFeatSharpenBase->setToolTip(tr("Sharpen acute corners at the base of the feature"));
    vFeatEdge->addWidget(m_chkFeatSharpenTop);
    vFeatEdge->addWidget(m_chkFeatSharpenBase);
    vFeatType->addWidget(m_featEdgeSection);

    m_featTypeSectionHeader->setVisible(false);
    m_featTypeBody->setVisible(false);
    layout->addWidget(m_featTypeBody);

    // 1j. Section: 3D Feature Machining - Positive Boundary & Islands
    m_featPositiveSectionHeader = createSectionHeader(tr("Positive Boundary"), contentWidget);
    layout->addWidget(m_featPositiveSectionHeader);

    m_featPositiveBody = new QWidget(contentWidget);
    m_featPositiveBody->setObjectName(QStringLiteral("CardBody"));
    auto* vFeatPos = new QVBoxLayout(m_featPositiveBody);
    vFeatPos->setContentsMargins(6, 6, 6, 6);
    vFeatPos->setSpacing(6);

    auto* formFeatPos = new QFormLayout();
    formFeatPos->setContentsMargins(0, 0, 0, 0);
    formFeatPos->setSpacing(4);
    m_spinFeatAllowance = new QDoubleSpinBox(m_featPositiveBody);
    m_spinFeatAllowance->setFixedWidth(120);
    registerUnitSpin(m_spinFeatAllowance, SpinUnitKind::FineLength, 0.0, 500.0, 0.5, 5.0);
    m_spinFeatAllowance->setToolTip(tr("Constant clearing band width around positive feature vectors"));
    formFeatPos->addRow(tr("Feature Allowance:"), m_spinFeatAllowance);
    vFeatPos->addLayout(formFeatPos);

    m_chkFeatClearIslands = new QCheckBox(tr("Clear internal islands"), m_featPositiveBody);
    m_chkFeatClearIslands->setChecked(true);
    m_chkFeatClearIslands->setToolTip(tr("Machine inside closed internal holes (e.g., letter centers)"));
    vFeatPos->addWidget(m_chkFeatClearIslands);

    m_radioFeatConstAllowance = new QRadioButton(tr("Use constant allowance around vector"), m_featPositiveBody);
    m_radioFeatConstAllowance->setChecked(true);
    m_radioFeatOuterLimit = new QRadioButton(tr("Outer vector defines machining boundary"), m_featPositiveBody);
    m_groupFeatPosBoundary = new QButtonGroup(this);
    m_groupFeatPosBoundary->addButton(m_radioFeatConstAllowance);
    m_groupFeatPosBoundary->addButton(m_radioFeatOuterLimit);
    vFeatPos->addWidget(m_radioFeatConstAllowance);
    vFeatPos->addWidget(m_radioFeatOuterLimit);

    m_featPositiveSectionHeader->setVisible(false);
    m_featPositiveBody->setVisible(false);
    layout->addWidget(m_featPositiveBody);

    // 1k. Section: 3D Feature Machining - Cut Strategy (Profile Only / Roughing)
    m_featCutSectionHeader = createSectionHeader(tr("Machining Mode"), contentWidget);
    layout->addWidget(m_featCutSectionHeader);

    m_featCutBody = new QWidget(contentWidget);
    m_featCutBody->setObjectName(QStringLiteral("CardBody"));
    auto* vFeatCut = new QVBoxLayout(m_featCutBody);
    vFeatCut->setContentsMargins(6, 6, 6, 6);
    vFeatCut->setSpacing(6);

    m_radioFeatProfileOnly = new QRadioButton(tr("Profile Only"), m_featCutBody);
    m_radioFeatProfileOnly->setChecked(true);
    m_radioFeatRoughing = new QRadioButton(tr("Roughing"), m_featCutBody);
    m_groupFeatCutMode = new QButtonGroup(this);
    m_groupFeatCutMode->addButton(m_radioFeatProfileOnly);
    m_groupFeatCutMode->addButton(m_radioFeatRoughing);
    vFeatCut->addWidget(m_radioFeatProfileOnly);
    vFeatCut->addWidget(m_radioFeatRoughing);

    m_featRoughStrategyContainer = new QWidget(m_featCutBody);
    auto* vFeatRough = new QVBoxLayout(m_featRoughStrategyContainer);
    vFeatRough->setContentsMargins(18, 2, 0, 2);
    vFeatRough->setSpacing(4);

    auto* rowFeatRoughStrat = new QHBoxLayout();
    rowFeatRoughStrat->setSpacing(10);
    m_radioFeatRoughOffset = new QRadioButton(tr("Offset"), m_featRoughStrategyContainer);
    m_radioFeatRoughOffset->setChecked(true);
    m_radioFeatRoughRaster = new QRadioButton(tr("Raster"), m_featRoughStrategyContainer);
    m_groupFeatRoughStrategy = new QButtonGroup(this);
    m_groupFeatRoughStrategy->addButton(m_radioFeatRoughOffset);
    m_groupFeatRoughStrategy->addButton(m_radioFeatRoughRaster);
    rowFeatRoughStrat->addWidget(m_radioFeatRoughOffset);
    rowFeatRoughStrat->addWidget(m_radioFeatRoughRaster);
    rowFeatRoughStrat->addStretch();
    vFeatRough->addLayout(rowFeatRoughStrat);

    auto* formFeatRaster = new QFormLayout();
    formFeatRaster->setContentsMargins(0, 0, 0, 0);
    formFeatRaster->setSpacing(4);
    m_spinFeatRasterAngle = new QDoubleSpinBox(m_featRoughStrategyContainer);
    m_spinFeatRasterAngle->setFixedWidth(120);
    m_spinFeatRasterAngle->setRange(0.0, 360.0);
    m_spinFeatRasterAngle->setDecimals(1);
    m_spinFeatRasterAngle->setValue(0.0);
    m_spinFeatRasterAngle->setSuffix(QStringLiteral(" °"));
    m_spinFeatRasterAngle->setToolTip(tr("Raster scanline angle in degrees (0° to 360°)"));
    formFeatRaster->addRow(tr("Raster Angle:"), m_spinFeatRasterAngle);
    vFeatRough->addLayout(formFeatRaster);
    m_featRoughStrategyContainer->setVisible(false);
    vFeatCut->addWidget(m_featRoughStrategyContainer);

    auto* formFeatCut = new QFormLayout();
    formFeatCut->setContentsMargins(0, 2, 0, 0);
    formFeatCut->setSpacing(4);
    m_spinFeatOvercut = new QDoubleSpinBox(m_featCutBody);
    m_spinFeatOvercut->setFixedWidth(120);
    registerUnitSpin(m_spinFeatOvercut, SpinUnitKind::FineLength, 0.0, 100.0, 0.25, 0.0);
    m_spinFeatOvercut->setToolTip(tr("Seam overlap distance to eliminate entry/exit witness marks"));
    formFeatCut->addRow(tr("Overcut Distance:"), m_spinFeatOvercut);

    m_spinFeatWallAllowance = new QDoubleSpinBox(m_featCutBody);
    m_spinFeatWallAllowance->setFixedWidth(120);
    registerUnitSpin(m_spinFeatWallAllowance, SpinUnitKind::FineLength, 0.0, 50.0, 0.1, 0.0);
    m_spinFeatWallAllowance->setToolTip(tr("Radial stock allowance left on feature walls"));
    formFeatCut->addRow(tr("Allowance:"), m_spinFeatWallAllowance);
    vFeatCut->addLayout(formFeatCut);

    m_featCutSectionHeader->setVisible(false);
    m_featCutBody->setVisible(false);
    layout->addWidget(m_featCutBody);

    // 1l. Section: 3D Feature Machining - Multiple Z Passes
    m_featZPassesSectionHeader = createSectionHeader(tr("Multiple Z Passes"), contentWidget);
    layout->addWidget(m_featZPassesSectionHeader);

    m_featZPassesBody = new QWidget(contentWidget);
    m_featZPassesBody->setObjectName(QStringLiteral("CardBody"));
    auto* vFeatZ = new QVBoxLayout(m_featZPassesBody);
    vFeatZ->setContentsMargins(6, 6, 6, 6);
    vFeatZ->setSpacing(6);

    m_chkFeatMultiZ = new QCheckBox(tr("Multiple Z Passes"), m_featZPassesBody);
    vFeatZ->addWidget(m_chkFeatMultiZ);

    m_featMultiZContainer = new QWidget(m_featZPassesBody);
    auto* hMultiZ = new QHBoxLayout(m_featMultiZContainer);
    hMultiZ->setContentsMargins(0, 2, 0, 0);
    hMultiZ->setSpacing(8);

    // Left column: pass list + edit/update row
    auto* vZLeft = new QVBoxLayout();
    vZLeft->setSpacing(4);
    m_listFeatZPasses = new QListWidget(m_featMultiZContainer);
    m_listFeatZPasses->setFixedHeight(104);
    m_listFeatZPasses->setMinimumWidth(95);
    vZLeft->addWidget(m_listFeatZPasses);

    m_spinFeatZEdit = new QDoubleSpinBox(m_featMultiZContainer);
    m_spinFeatZEdit->setFixedWidth(120);
    registerUnitSpin(m_spinFeatZEdit, SpinUnitKind::CoarseLength, 0.01, 1000.0, 0.5, 1.0);
    vZLeft->addWidget(m_spinFeatZEdit);

    m_btnFeatZUpdate = new QPushButton(tr("Update"), m_featMultiZContainer);
    m_btnFeatZUpdate->setObjectName(QStringLiteral("CardBtn"));
    vZLeft->addWidget(m_btnFeatZUpdate);
    hMultiZ->addLayout(vZLeft, 1);

    // Right column: Number of layers + Linear Spacing / Add / Delete / Clear All
    auto* vZRight = new QVBoxLayout();
    vZRight->setSpacing(4);
    auto* rowLayers = new QHBoxLayout();
    rowLayers->setSpacing(4);
    rowLayers->addWidget(new QLabel(tr("Layers:"), m_featMultiZContainer));
    m_spinFeatZLayers = new QSpinBox(m_featMultiZContainer);
    m_spinFeatZLayers->setFixedWidth(120);
    m_spinFeatZLayers->setRange(1, 100);
    m_spinFeatZLayers->setValue(2);
    rowLayers->addWidget(m_spinFeatZLayers);
    vZRight->addLayout(rowLayers);

    m_btnFeatZLinear = new QPushButton(tr("Linear Spacing"), m_featMultiZContainer);
    m_btnFeatZLinear->setObjectName(QStringLiteral("CardBtn"));
    m_btnFeatZAdd = new QPushButton(tr("Add"), m_featMultiZContainer);
    m_btnFeatZAdd->setObjectName(QStringLiteral("CardBtn"));
    m_btnFeatZDelete = new QPushButton(tr("Delete"), m_featMultiZContainer);
    m_btnFeatZDelete->setObjectName(QStringLiteral("CardBtn"));
    m_btnFeatZClear = new QPushButton(tr("Clear All"), m_featMultiZContainer);
    m_btnFeatZClear->setObjectName(QStringLiteral("CardBtn"));

    vZRight->addWidget(m_btnFeatZLinear);
    vZRight->addWidget(m_btnFeatZAdd);
    vZRight->addWidget(m_btnFeatZDelete);
    vZRight->addWidget(m_btnFeatZClear);
    vZRight->addStretch();
    hMultiZ->addLayout(vZRight, 1);

    m_featMultiZContainer->setVisible(false);
    vFeatZ->addWidget(m_featMultiZContainer);

    m_featZPassesSectionHeader->setVisible(false);
    m_featZPassesBody->setVisible(false);
    layout->addWidget(m_featZPassesBody);

    // 1m. Section: 3D Feature Machining - Relief Projection & Cutting Options
    m_featOptionsSectionHeader = createSectionHeader(tr("Relief & Cutting Options"), contentWidget);
    layout->addWidget(m_featOptionsSectionHeader);

    m_featOptionsBody = new QWidget(contentWidget);
    m_featOptionsBody->setObjectName(QStringLiteral("CardBody"));
    auto* vFeatOpt = new QVBoxLayout(m_featOptionsBody);
    vFeatOpt->setContentsMargins(6, 6, 6, 6);
    vFeatOpt->setSpacing(6);

    m_radioFeatDropTool = new QRadioButton(tr("Drop Tool"), m_featOptionsBody);
    m_radioFeatDropTool->setChecked(true);
    m_radioFeatDropTool->setToolTip(tr("Drop physical tool geometry onto 3D relief to prevent side-flank gouging"));
    m_radioFeatProjectTool = new QRadioButton(tr("Project Tool"), m_featOptionsBody);
    m_radioFeatProjectTool->setToolTip(tr("Project tool tip centerline directly onto 3D relief surface"));
    m_groupFeatProjection = new QButtonGroup(this);
    m_groupFeatProjection->addButton(m_radioFeatDropTool);
    m_groupFeatProjection->addButton(m_radioFeatProjectTool);
    vFeatOpt->addWidget(m_radioFeatDropTool);
    vFeatOpt->addWidget(m_radioFeatProjectTool);

    auto* formFeatOpt = new QFormLayout();
    formFeatOpt->setContentsMargins(0, 2, 0, 0);
    formFeatOpt->setSpacing(4);
    m_comboFeatCutDir = new QComboBox(m_featOptionsBody);
    m_comboFeatCutDir->setFixedWidth(120);
    m_comboFeatCutDir->addItem(tr("Climb"), static_cast<int>(cam::PocketDirection::Climb));
    m_comboFeatCutDir->addItem(tr("Conventional"), static_cast<int>(cam::PocketDirection::Conventional));
    formFeatOpt->addRow(tr("Cutting Direction:"), m_comboFeatCutDir);

    m_spinFeatTolerance = new QDoubleSpinBox(m_featOptionsBody);
    m_spinFeatTolerance->setFixedWidth(120);
    registerUnitSpin(m_spinFeatTolerance, SpinUnitKind::FineLength, 0.001, 1.0, 0.005, 0.010);
    formFeatOpt->addRow(tr("Tolerance:"), m_spinFeatTolerance);
    vFeatOpt->addLayout(formFeatOpt);

    m_chkFeatStayDown = new QCheckBox(tr("Stay-Down (Continuous Z / Zig-Zag)"), m_featOptionsBody);
    m_chkFeatStayDown->setChecked(true);
    m_chkFeatStayDown->setToolTip(tr("Keep tool down between Z passes (Zig-Zag on open lines) and safe adjacent roughing moves"));
    vFeatOpt->addWidget(m_chkFeatStayDown);

    m_featOptionsSectionHeader->setVisible(false);
    m_featOptionsBody->setVisible(false);
    layout->addWidget(m_featOptionsBody);

    connect(m_radioFeatPositive, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_radioFeatNegative, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_radioFeatCenterline, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_radioFeatConstAllowance, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_radioFeatOuterLimit, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_radioFeatProfileOnly, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_radioFeatRoughing, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_radioFeatRoughOffset, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_radioFeatRoughRaster, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_chkFeatMultiZ, &QCheckBox::toggled, this, &ToolpathSettingsDock::updateFeatureUIState);
    connect(m_btnFeatZLinear, &QPushButton::clicked, this, &ToolpathSettingsDock::populateFeatureZListLinear);
    connect(m_btnFeatZAdd, &QPushButton::clicked, this, [this]() {
        if (!m_spinFeatZEdit) return;
        auto depths = currentFeatureZList();
        depths.push_back(readUnitMm(m_spinFeatZEdit));
        syncFeatureZListSorted(depths);
    });
    connect(m_btnFeatZDelete, &QPushButton::clicked, this, [this]() {
        if (!m_listFeatZPasses) return;
        const int row = m_listFeatZPasses->currentRow();
        if (row >= 0) {
            delete m_listFeatZPasses->takeItem(row);
        }
    });
    connect(m_btnFeatZClear, &QPushButton::clicked, this, [this]() {
        if (m_listFeatZPasses) m_listFeatZPasses->clear();
    });
    connect(m_btnFeatZUpdate, &QPushButton::clicked, this, [this]() {
        if (!m_listFeatZPasses || !m_spinFeatZEdit) return;
        const int row = m_listFeatZPasses->currentRow();
        if (row < 0) return;
        auto depths = currentFeatureZList();
        if (row < static_cast<int>(depths.size())) {
            depths[static_cast<size_t>(row)] = readUnitMm(m_spinFeatZEdit);
            syncFeatureZListSorted(depths);
        }
    });
    connect(m_listFeatZPasses, &QListWidget::currentRowChanged, this, [this](int row) {
        if (!m_listFeatZPasses || !m_spinFeatZEdit || row < 0) return;
        const auto* it = m_listFeatZPasses->item(row);
        if (it) {
            writeUnitMm(m_spinFeatZEdit, it->data(Qt::UserRole).toDouble());
        }
    });

    // 2. Section: Cutting Depths
    m_cuttingDepthsSectionHeader = createSectionHeader(tr("Cutting Depths"), contentWidget);
    layout->addWidget(m_cuttingDepthsSectionHeader);
    auto* bodyDepths = new QWidget(contentWidget);
    bodyDepths->setObjectName(QStringLiteral("CardBody"));
    m_cuttingDepthsBody = bodyDepths;
    auto* formDepths = new QFormLayout(bodyDepths);
    formDepths->setContentsMargins(6, 6, 6, 6);
    formDepths->setSpacing(7);

    m_spinStartDepth = new QDoubleSpinBox(bodyDepths);
    m_spinStartDepth->setFixedWidth(120);
    registerUnitSpin(m_spinStartDepth, SpinUnitKind::CoarseLength, -1000.0, 1000.0, 0.5, 0.0);
    m_spinStartDepth->setToolTip(tr("Start Depth:\nMaterial surface reference level (usually 0)"));
    formDepths->addRow(tr("Start Depth:"), m_spinStartDepth);

    m_spinFinishDepth = new QDoubleSpinBox(bodyDepths);
    m_spinFinishDepth->setFixedWidth(120);
    registerUnitSpin(m_spinFinishDepth, SpinUnitKind::CoarseLength, 0.0, 1000.0, 0.5, 0.0);
    m_spinFinishDepth->setToolTip(tr("Finish Depth (Cutting Depth):\nTotal cutting depth from the surface into the stock"));
    formDepths->addRow(tr("Finish Depth:"), m_spinFinishDepth);

    m_spinPlungeClearance = new QDoubleSpinBox(bodyDepths);
    m_spinPlungeClearance->setFixedWidth(120);
    registerUnitSpin(m_spinPlungeClearance, SpinUnitKind::CoarseLength, 0.0, 100.0, 0.5, 2.0);
    m_spinPlungeClearance->setToolTip(tr("Plunge Clearance:\nRapid plunge height above material surface before switching to plunge feed rate"));
    formDepths->addRow(tr("Plunge Clearance:"), m_spinPlungeClearance);
    m_spinPlungeClearance->setVisible(false);
    if (auto* lbl = formDepths->labelForField(m_spinPlungeClearance)) {
        lbl->setVisible(false);
    }

    m_vcarveDepthContainer = new QWidget(bodyDepths);
    auto* vVCarveDepths = new QVBoxLayout(m_vcarveDepthContainer);
    vVCarveDepths->setContentsMargins(0, 0, 0, 0);
    vVCarveDepths->setSpacing(4);

    m_chkLimitMaxDepth = new QCheckBox(tr("Limit maximum cutting depth"), m_vcarveDepthContainer);
    m_chkLimitMaxDepth->setToolTip(tr("Limit maximum cutting depth:\nClamps the carve depth to a flat bottom when the vector is too wide"));
    vVCarveDepths->addWidget(m_chkLimitMaxDepth);

    auto* rowMaxD = new QHBoxLayout();
    rowMaxD->setSpacing(6);
    m_lblVCarveMaxDepth = new QLabel(tr("Maximum cutting depth:"), m_vcarveDepthContainer);
    m_lblVCarveMaxDepth->setEnabled(false);
    m_spinVCarveMaxDepth = new QDoubleSpinBox(m_vcarveDepthContainer);
    m_spinVCarveMaxDepth->setFixedWidth(120);
    registerUnitSpin(m_spinVCarveMaxDepth, SpinUnitKind::CoarseLength, 0.1, 1000.0, 0.5, 3.0);
    m_spinVCarveMaxDepth->setEnabled(false);
    m_spinVCarveMaxDepth->setToolTip(tr("Maximum depth to carve (flat bottom)"));
    rowMaxD->addWidget(m_lblVCarveMaxDepth);
    rowMaxD->addWidget(m_spinVCarveMaxDepth);
    rowMaxD->addStretch();
    vVCarveDepths->addLayout(rowMaxD);

    connect(m_chkLimitMaxDepth, &QCheckBox::toggled, this, &ToolpathSettingsDock::updateLimitDepthDisplay);
    m_vcarveDepthContainer->setVisible(false);
    formDepths->addRow(m_vcarveDepthContainer);

    m_spinTolerance = new QDoubleSpinBox(bodyDepths);
    m_spinTolerance->setFixedWidth(120);
    registerUnitSpin(m_spinTolerance, SpinUnitKind::FineLength, 0.001, 1.0, 0.005, 0.010);
    m_spinTolerance->setToolTip(tr("Curve Tolerance:\nTolerance for curve linearization and vector offset approximation"));
    formDepths->addRow(tr("Tolerance:"), m_spinTolerance);

    layout->addWidget(bodyDepths);

    // 3. Section: Profiling Tool (Collapsible)
    m_btnToolCollapsible = createCollapsibleHeader(contentWidget);
    layout->addWidget(m_btnToolCollapsible);

    m_toolBodyContainer = new QWidget(contentWidget);
    m_toolBodyContainer->setObjectName(QStringLiteral("CardBody"));
    auto* formTool = new QFormLayout(m_toolBodyContainer);
    formTool->setContentsMargins(6, 6, 6, 6);
    formTool->setSpacing(7);

    auto* colToolPicker = new QVBoxLayout();
    colToolPicker->setSpacing(3);
    colToolPicker->setContentsMargins(0, 0, 0, 0);

    m_btnSelectTool = new QPushButton(tr("Select Tool..."), m_toolBodyContainer);
    m_btnSelectTool->setObjectName(QStringLiteral("CardBtn"));
    m_btnSelectTool->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_btnSelectTool->setToolTip(tr("Select Tool:\nOpens Tool Database to choose end mills, ball nose, or engraving tools"));

    m_lblToolName = new QLabel(tr("<i>No tool selected</i>"), m_toolBodyContainer);
    m_lblToolName->setStyleSheet(QStringLiteral("color: #4fc3f7; font-weight: bold;"));
    m_lblToolName->setWordWrap(true);

    colToolPicker->addWidget(m_btnSelectTool);
    colToolPicker->addWidget(m_lblToolName);
    formTool->addRow(tr("Tool:"), colToolPicker);

    connect(m_btnSelectTool, &QPushButton::clicked, this, [this] {
        ToolDatabaseDialog dlg(this);
        dlg.setPickerMode(true);
        if (m_hasTool && !m_selectedTool.name.empty()) {
            dlg.selectToolByName(m_selectedTool.name);
        }
        if (dlg.exec() == QDialog::Accepted) {
            auto opt = dlg.selectedTool();
            if (opt.has_value()) {
                updateToolUi(*opt);
            }
        }
    });

    m_spinStepover = new QDoubleSpinBox(m_toolBodyContainer);
    m_spinStepover->setFixedWidth(120);
    registerUnitSpin(m_spinStepover, SpinUnitKind::FineLength, 0.0, 100.0, 0.25, 0.0);
    m_spinStepover->setToolTip(tr("Stepover:\nRadial tool overlap between passes"));
    formTool->addRow(tr("Stepover:"), m_spinStepover);

    m_spinStepdown = new QDoubleSpinBox(m_toolBodyContainer);
    m_spinStepdown->setFixedWidth(120);
    registerUnitSpin(m_spinStepdown, SpinUnitKind::FineLength, 0.0, 100.0, 0.25, 0.0);
    m_spinStepdown->setToolTip(tr("Stepdown:\nMaximum axial depth per cutting pass"));
    formTool->addRow(tr("Stepdown:"), m_spinStepdown);

    m_spinFeedRate = new QDoubleSpinBox(m_toolBodyContainer);
    m_spinFeedRate->setFixedWidth(120);
    registerUnitSpin(m_spinFeedRate, SpinUnitKind::FeedRate, 1.0, 50000.0, 100.0, 2000.0);
    m_spinFeedRate->setToolTip(tr("Feed Rate:\nTool movement speed along cutting path"));
    formTool->addRow(tr("Feed Rate:"), m_spinFeedRate);

    m_spinPlungeRate = new QDoubleSpinBox(m_toolBodyContainer);
    m_spinPlungeRate->setFixedWidth(120);
    registerUnitSpin(m_spinPlungeRate, SpinUnitKind::FeedRate, 1.0, 20000.0, 50.0, 800.0);
    m_spinPlungeRate->setToolTip(tr("Plunge Rate:\nVertical downward entry speed of the tool"));
    formTool->addRow(tr("Plunge Rate:"), m_spinPlungeRate);

    m_spinSpindleRpm = new QDoubleSpinBox(m_toolBodyContainer);
    m_spinSpindleRpm->setFixedWidth(120);
    m_spinSpindleRpm->setRange(100.0, 100000.0);
    m_spinSpindleRpm->setDecimals(0);
    m_spinSpindleRpm->setSuffix(QStringLiteral(" RPM"));
    m_spinSpindleRpm->setValue(18000.0);
    m_spinSpindleRpm->setToolTip(tr("Spindle Speed:\nTool rotational speed in RPM"));
    formTool->addRow(tr("Spindle Speed:"), m_spinSpindleRpm);

    m_spinToolNumber = new QSpinBox(m_toolBodyContainer);
    m_spinToolNumber->setFixedWidth(120);
    m_spinToolNumber->setRange(1, 999);
    m_spinToolNumber->setValue(1);
    m_spinToolNumber->setToolTip(tr("Tool Number:\nTool index for CNC controller tool changer (T1, T2...)"));
    formTool->addRow(tr("Tool Number:"), m_spinToolNumber);

    m_toolDirectionContainer = new QWidget(m_toolBodyContainer);
    m_toolDirectionContainer->setObjectName(QStringLiteral("toolDirectionContainer"));
    auto* layDir = new QHBoxLayout(m_toolDirectionContainer);
    layDir->setContentsMargins(0, 0, 0, 0);
    layDir->setSpacing(6);
    auto* lblDir = new QLabel(tr("Cutting Direction:"), m_toolDirectionContainer);
    layDir->addWidget(lblDir);

    m_comboDirection = new QComboBox(m_toolDirectionContainer);
    m_comboDirection->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_comboDirection->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_comboDirection->setMaximumWidth(140);
    m_comboDirection->addItem(tr("Climb"));
    m_comboDirection->addItem(tr("Conventional"));
    m_comboDirection->setToolTip(tr("Cutting Direction:\nClimb: Tool rotates in feed direction (cleaner finish)\nConventional: Tool rotates against feed direction"));
    layDir->addWidget(m_comboDirection);
    layDir->addStretch();
    formTool->addRow(m_toolDirectionContainer);

    // Final Pass Feed Rate (2D Profile only)
    m_finalPassFeedContainer = new QWidget(m_toolBodyContainer);
    auto* rowFinalFeed = new QHBoxLayout(m_finalPassFeedContainer);
    rowFinalFeed->setContentsMargins(0, 0, 0, 0);
    rowFinalFeed->setSpacing(6);
    m_chkFinalPassFeed = new QCheckBox(tr("Final Pass Feed Rate:"), m_finalPassFeedContainer);
    m_chkFinalPassFeed->setEnabled(false);
    m_chkFinalPassFeed->setToolTip(tr("Final Pass Feed Rate:\nDedicated slower feed rate for the finishing pass (mm/min)"));
    m_spinFinalPassFeed = new QDoubleSpinBox(m_finalPassFeedContainer);
    m_spinFinalPassFeed->setFixedWidth(120);
    registerUnitSpin(m_spinFinalPassFeed, SpinUnitKind::FeedRate, 10.0, 50000.0, 100.0, 1000.0);
    m_spinFinalPassFeed->setEnabled(false);
    m_spinFinalPassFeed->setToolTip(tr("Finishing pass feed rate value"));
    rowFinalFeed->addWidget(m_chkFinalPassFeed);
    rowFinalFeed->addWidget(m_spinFinalPassFeed);
    rowFinalFeed->addStretch();
    formTool->addRow(m_finalPassFeedContainer);

    connect(m_chkFinalPassFeed, &QCheckBox::toggled, m_spinFinalPassFeed, &QDoubleSpinBox::setEnabled);

    layout->addWidget(m_toolBodyContainer);

    connect(m_btnToolCollapsible, &QPushButton::clicked, this, [this] {
        m_toolBodyContainer->setVisible(!m_toolBodyContainer->isVisible());
        updateToolCollapsibleText();
    });

    // 3b. Section: Width and Depth of Cut Information (V-Bit Carving)
    m_vcarveInfoSectionHeader = createSectionHeader(tr("Width and Depth of Cut Information"), contentWidget);
    layout->addWidget(m_vcarveInfoSectionHeader);

    m_vcarveInfoContainer = new QWidget(contentWidget);
    m_vcarveInfoContainer->setObjectName(QStringLiteral("CardBody"));
    auto* formVInfo = new QFormLayout(m_vcarveInfoContainer);
    formVInfo->setContentsMargins(6, 4, 6, 4);
    formVInfo->setSpacing(6);

    m_lblMaxWidthValue = new QLabel(tr("0.00 mm"), m_vcarveInfoContainer);
    m_lblMaxWidthValue->setStyleSheet(QStringLiteral("color: #FF8C00; font-weight: bold;"));
    formVInfo->addRow(tr("Maximum vector width:"), m_lblMaxWidthValue);

    m_lblMaxDepthValue = new QLabel(tr("0.00 mm"), m_vcarveInfoContainer);
    m_lblMaxDepthValue->setStyleSheet(QStringLiteral("color: #ffd600; font-weight: bold;"));
    formVInfo->addRow(tr("Maximum cut depth:"), m_lblMaxDepthValue);

    m_btnRefreshWidthDepth = new QPushButton(tr("Refresh / Calculate"), m_vcarveInfoContainer);
    m_btnRefreshWidthDepth->setObjectName(QStringLiteral("CardBtn"));
    m_btnRefreshWidthDepth->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_btnRefreshWidthDepth->setToolTip(tr("Measure the maximum inscribed width of selected vectors and calculate theoretical maximum V-Bit cut depth"));
    connect(m_btnRefreshWidthDepth, &QPushButton::clicked, this, &ToolpathSettingsDock::refreshVCarveWidthDepthRequested);
    formVInfo->addRow(QString(), m_btnRefreshWidthDepth);

    m_vcarveInfoSectionHeader->setVisible(false);
    m_vcarveInfoContainer->setVisible(false);
    layout->addWidget(m_vcarveInfoContainer);

    // 3c. Section: Drill Holes Strategy (Canonical CAD/CAM: Drill Centre of & Peck Drilling)
    m_drillingSectionHeader = createSectionHeader(tr("Drill Holes"), contentWidget);
    layout->addWidget(m_drillingSectionHeader);

    m_drillingBody = new QWidget(contentWidget);
    m_drillingBody->setObjectName(QStringLiteral("CardBody"));
    auto* vDrill = new QVBoxLayout(m_drillingBody);
    vDrill->setContentsMargins(6, 6, 6, 6);
    vDrill->setSpacing(7);

    auto* grpDrillCentre = new QGroupBox(tr("Drill Centre of:"), m_drillingBody);
    auto* vDrillCentre = new QVBoxLayout(grpDrillCentre);
    vDrillCentre->setContentsMargins(6, 6, 6, 6);
    vDrillCentre->setSpacing(6);

    m_radioDrillCircVectors = new QRadioButton(tr("Selected circular vectors"), grpDrillCentre);
    m_radioDrillCircVectors->setChecked(true);
    vDrillCentre->addWidget(m_radioDrillCircVectors);

    m_drillCircToleranceContainer = new QWidget(grpDrillCentre);
    auto* hCircTol = new QHBoxLayout(m_drillCircToleranceContainer);
    hCircTol->setContentsMargins(20, 0, 0, 0);
    hCircTol->setSpacing(6);
    auto* lblTol = new QLabel(tr("Tolerance:"), m_drillCircToleranceContainer);
    m_spinDrillCircTolerance = new QDoubleSpinBox(m_drillCircToleranceContainer);
    m_spinDrillCircTolerance->setFixedWidth(120);
    registerUnitSpin(m_spinDrillCircTolerance, SpinUnitKind::FineLength, 0.001, 10.0, 0.01, 0.05);
    m_spinDrillCircTolerance->setToolTip(tr("Circle Recognition Tolerance:\nAllowed radial variation when fitting arcs/nodes to a circle"));
    hCircTol->addWidget(lblTol);
    hCircTol->addWidget(m_spinDrillCircTolerance);
    hCircTol->addStretch();
    vDrillCentre->addWidget(m_drillCircToleranceContainer);

    m_radioDrillAllVectors = new QRadioButton(tr("All selected vectors"), grpDrillCentre);
    m_radioDrillAllVectors->setToolTip(tr("Drills at the center of the bounding box of each selected vector"));
    vDrillCentre->addWidget(m_radioDrillAllVectors);

    m_radioDrillAllNodes = new QRadioButton(tr("All selected nodes"), grpDrillCentre);
    m_radioDrillAllNodes->setToolTip(tr("Drills at every node/vertex of each selected vector"));
    vDrillCentre->addWidget(m_radioDrillAllNodes);

    m_radioDrillToolpathPlunges = new QRadioButton(tr("Toolpath plunges"), grpDrillCentre);
    m_radioDrillToolpathPlunges->setToolTip(tr("Drills at each plunge position from an existing toolpath"));
    vDrillCentre->addWidget(m_radioDrillToolpathPlunges);

    m_drillPlungesContainer = new QWidget(grpDrillCentre);
    auto* vPlunges = new QVBoxLayout(m_drillPlungesContainer);
    vPlunges->setContentsMargins(20, 0, 0, 0);
    vPlunges->setSpacing(6);

    m_comboDrillSourceToolpath = new QComboBox(m_drillPlungesContainer);
    m_comboDrillSourceToolpath->setToolTip(tr("Reference Toolpath to extract plunge positions from"));
    vPlunges->addWidget(m_comboDrillSourceToolpath);

    auto* hOffsetZ = new QHBoxLayout();
    hOffsetZ->setSpacing(6);
    auto* lblOffZ = new QLabel(tr("Offset Z:"), m_drillPlungesContainer);
    m_spinDrillPlungeOffsetZ = new QDoubleSpinBox(m_drillPlungesContainer);
    m_spinDrillPlungeOffsetZ->setFixedWidth(120);
    registerUnitSpin(m_spinDrillPlungeOffsetZ, SpinUnitKind::CoarseLength, -100.0, 100.0, 0.5, 0.0);
    m_spinDrillPlungeOffsetZ->setToolTip(tr("Z offset applied relative to the plunge depth of the reference toolpath"));
    hOffsetZ->addWidget(lblOffZ);
    hOffsetZ->addWidget(m_spinDrillPlungeOffsetZ);
    hOffsetZ->addStretch();
    vPlunges->addLayout(hOffsetZ);
    vDrillCentre->addWidget(m_drillPlungesContainer);

    vDrill->addWidget(grpDrillCentre);

    // Peck Drilling Container
    m_chkUsePeckDrilling = new QCheckBox(tr("Use Peck Drilling"), m_drillingBody);
    m_chkUsePeckDrilling->setToolTip(tr("Peck Drilling:\nDrills in incremental depths, retracting between pecks to clear chips"));
    vDrill->addWidget(m_chkUsePeckDrilling);

    m_peckDrillingContainer = new QWidget(m_drillingBody);
    auto* vPeck = new QVBoxLayout(m_peckDrillingContainer);
    vPeck->setContentsMargins(20, 0, 0, 0);
    vPeck->setSpacing(6);

    auto* rowRetract = new QHBoxLayout();
    rowRetract->setSpacing(6);
    auto* lblRetract = new QLabel(tr("Retraction Z:"), m_peckDrillingContainer);
    m_spinRetractionZ = new QDoubleSpinBox(m_peckDrillingContainer);
    m_spinRetractionZ->setFixedWidth(120);
    registerUnitSpin(m_spinRetractionZ, SpinUnitKind::CoarseLength, 0.0, 100.0, 0.5, 2.0);
    m_spinRetractionZ->setToolTip(tr("Height above material surface to retract between pecks to evacuate chips"));
    rowRetract->addWidget(lblRetract);
    rowRetract->addWidget(m_spinRetractionZ);
    rowRetract->addStretch();
    vPeck->addLayout(rowRetract);

    auto* lblPeckHint = new QLabel(tr("Peck depth per pass is defined by the tool's Stepdown.\nRetraction Z applies between pecks when hole depth > tool stepdown."), m_peckDrillingContainer);
    lblPeckHint->setStyleSheet(QStringLiteral("color: #888; font-size: 11px; font-style: italic;"));
    lblPeckHint->setWordWrap(true);
    vPeck->addWidget(lblPeckHint);

    vDrill->addWidget(m_peckDrillingContainer);

    connect(m_radioDrillCircVectors, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateDrillingUIState);
    connect(m_radioDrillAllVectors, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateDrillingUIState);
    connect(m_radioDrillAllNodes, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateDrillingUIState);
    connect(m_radioDrillToolpathPlunges, &QRadioButton::toggled, this, &ToolpathSettingsDock::updateDrillingUIState);
    connect(m_chkUsePeckDrilling, &QCheckBox::toggled, this, &ToolpathSettingsDock::updateDrillingUIState);

    m_drillingSectionHeader->setVisible(false);
    m_drillingBody->setVisible(false);
    layout->addWidget(m_drillingBody);
    updateDrillingUIState();

    // 4. Special moves & Holding tabs (Collapsible Blue Section)
    m_btnSpecialCollapsible = createCollapsibleHeader(contentWidget);
    layout->addWidget(m_btnSpecialCollapsible);

    m_specialBodyContainer = new QWidget(contentWidget);
    m_specialBodyContainer->setObjectName(QStringLiteral("CardBody"));
    auto* vSpecial = new QVBoxLayout(m_specialBodyContainer);
    vSpecial->setContentsMargins(6, 6, 6, 6);
    vSpecial->setSpacing(7);

    m_chkLeadInOut = new QCheckBox(tr("Add Lead In / Out Moves"), m_specialBodyContainer);
    m_chkLeadInOut->setToolTip(tr("Add Lead In / Out Moves:\nTangent or radial ramp-in/out moves to avoid plunge marks on edges"));
    vSpecial->addWidget(m_chkLeadInOut);

    m_leadInOutContainer = new QWidget(m_specialBodyContainer);
    auto* vLead = new QVBoxLayout(m_leadInOutContainer);
    vLead->setContentsMargins(12, 2, 0, 4);
    vLead->setSpacing(6);

    m_chkLeadInOnly = new QCheckBox(tr("No Lead Out"), m_leadInOutContainer);
    m_chkLeadInOnly->setToolTip(tr("No Lead Out:\nApply lead-in move only; retract directly at cut end without lead-out"));
    vLead->addWidget(m_chkLeadInOnly);

    auto* formLeadGeneral = new QFormLayout();
    formLeadGeneral->setContentsMargins(0, 0, 0, 0);
    formLeadGeneral->setSpacing(7);

    m_spinLeadDistance = new QDoubleSpinBox(m_leadInOutContainer);
    m_spinLeadDistance->setFixedWidth(120);
    registerUnitSpin(m_spinLeadDistance, SpinUnitKind::CoarseLength, 0.0, 100.0, 0.5, 5.0);
    m_spinLeadDistance->setToolTip(tr("Distance (D):\nLength of linear lead in / out move"));
    formLeadGeneral->addRow(tr("Distance (D):"), m_spinLeadDistance);

    m_spinLeadOvercut = new QDoubleSpinBox(m_leadInOutContainer);
    m_spinLeadOvercut->setFixedWidth(120);
    registerUnitSpin(m_spinLeadOvercut, SpinUnitKind::FineLength, 0.0, 50.0, 0.25, 0.0);
    m_spinLeadOvercut->setToolTip(tr("Overcut (O):\nOverlap distance past the start point before lead out, preventing witness marks"));
    formLeadGeneral->addRow(tr("Overcut (O):"), m_spinLeadOvercut);
    vLead->addLayout(formLeadGeneral);

    // Radio: Linear vs Circular Arc
    m_radioLeadLinear = new QRadioButton(tr("Linear"), m_leadInOutContainer);
    m_radioLeadLinear->setChecked(true);
    vLead->addWidget(m_radioLeadLinear);

    m_leadLinearContainer = new QWidget(m_leadInOutContainer);
    auto* formLinear = new QFormLayout(m_leadLinearContainer);
    formLinear->setContentsMargins(16, 2, 0, 2);
    formLinear->setSpacing(7);

    m_spinLeadEntryAngle = new QDoubleSpinBox(m_leadLinearContainer);
    m_spinLeadEntryAngle->setFixedWidth(120);
    m_spinLeadEntryAngle->setRange(5.0, 89.0);
    m_spinLeadEntryAngle->setValue(45.0);
    m_spinLeadEntryAngle->setSuffix(QStringLiteral(" °"));
    m_spinLeadEntryAngle->setToolTip(tr("Entry Angle:\nAngle of approach relative to the vector tangent"));
    formLinear->addRow(tr("Entry Angle:"), m_spinLeadEntryAngle);

    m_spinLeadExitAngle = new QDoubleSpinBox(m_leadLinearContainer);
    m_spinLeadExitAngle->setFixedWidth(120);
    m_spinLeadExitAngle->setRange(5.0, 89.0);
    m_spinLeadExitAngle->setValue(45.0);
    m_spinLeadExitAngle->setSuffix(QStringLiteral(" °"));
    m_spinLeadExitAngle->setToolTip(tr("Exit Angle:\nAngle of departure relative to the vector tangent"));
    formLinear->addRow(tr("Exit Angle:"), m_spinLeadExitAngle);

    m_chkLeadRamp = new QCheckBox(tr("Ramp from Surface"), m_leadLinearContainer);
    m_chkLeadRamp->setToolTip(tr("Ramp from Surface:\nSmoothly ramp Z depth down from surface to target cut depth along the lead-in length"));
    formLinear->addRow(m_chkLeadRamp);
    vLead->addWidget(m_leadLinearContainer);

    m_radioLeadCircular = new QRadioButton(tr("Circular Arc"), m_leadInOutContainer);
    vLead->addWidget(m_radioLeadCircular);

    m_leadCircularContainer = new QWidget(m_leadInOutContainer);
    auto* formCircular = new QFormLayout(m_leadCircularContainer);
    formCircular->setContentsMargins(16, 2, 0, 2);
    formCircular->setSpacing(7);

    m_spinLeadRadius = new QDoubleSpinBox(m_leadCircularContainer);
    m_spinLeadRadius->setFixedWidth(120);
    registerUnitSpin(m_spinLeadRadius, SpinUnitKind::CoarseLength, 0.5, 100.0, 0.5, 5.0);
    m_spinLeadRadius->setToolTip(tr("Radius (R):\nRadius of tangent circular arc lead in / out move"));
    formCircular->addRow(tr("Radius (R):"), m_spinLeadRadius);
    vLead->addWidget(m_leadCircularContainer);
    m_leadCircularContainer->setVisible(false);

    connect(m_radioLeadLinear, &QRadioButton::toggled, this, [this](bool checked) {
        m_leadLinearContainer->setVisible(checked);
        m_leadCircularContainer->setVisible(!checked);
    });
    connect(m_chkLeadInOnly, &QCheckBox::toggled, this, [this](bool noLeadOut) {
        if (m_spinLeadExitAngle) m_spinLeadExitAngle->setEnabled(!noLeadOut);
    });

    m_chkLeadAutoPlacement = new QCheckBox(tr("Automatic Placement"), m_leadInOutContainer);
    m_chkLeadAutoPlacement->setChecked(true);
    m_chkLeadAutoPlacement->setToolTip(tr("Automatic Placement:\nAutomatically positions lead in / out along the smoothest straight segment"));
    vLead->addWidget(m_chkLeadAutoPlacement);

    m_leadInOutContainer->setVisible(false);
    connect(m_chkLeadInOut, &QCheckBox::toggled, m_leadInOutContainer, &QWidget::setVisible);
    vSpecial->addWidget(m_leadInOutContainer);

    m_chkRamping = new QCheckBox(tr("Add Ramping Moves"), m_specialBodyContainer);
    m_chkRamping->setToolTip(tr("Add Ramping Moves:\nSmooth helical or zigzag downward ramps instead of direct vertical plunge"));
    vSpecial->addWidget(m_chkRamping);

    m_rampingContainer = new QWidget(m_specialBodyContainer);
    auto* vRamp = new QVBoxLayout(m_rampingContainer);
    vRamp->setContentsMargins(12, 4, 0, 4);
    vRamp->setSpacing(6);

    m_radioRampSpiral = new QRadioButton(tr("Spiral"), m_rampingContainer);
    m_radioRampSpiral->setToolTip(tr("Spiral Ramping:\nTool slowly descends in Z continuously along the entire perimeter. For circular profiles, forms a smooth helix."));
    m_radioRampZigZag = new QRadioButton(tr("Zig-Zag"), m_rampingContainer);
    m_radioRampZigZag->setToolTip(tr("Zig-Zag Ramping:\nMoves back and forth along the contour curve, descending at the specified angle."));
    m_radioRampSmooth = new QRadioButton(tr("Smooth"), m_rampingContainer);
    m_radioRampSmooth->setToolTip(tr("Smooth Ramping:\nAdds a unidirectional ramp down to the pass Z-level, followed by a cleanup overlap lap."));
    m_radioRampZigZag->setChecked(true);

    vRamp->addWidget(m_radioRampSpiral);
    vRamp->addWidget(m_radioRampZigZag);
    vRamp->addWidget(m_radioRampSmooth);

    m_rampingFieldsContainer = new QWidget(m_rampingContainer);
    auto* formRamp = new QFormLayout(m_rampingFieldsContainer);
    formRamp->setContentsMargins(6, 2, 0, 2);
    formRamp->setSpacing(7);

    // 1. Max Ramp Angle (A)
    auto* rowAngle = new QHBoxLayout();
    m_chkRampAngle = new QCheckBox(m_rampingFieldsContainer);
    m_chkRampAngle->setChecked(true);
    m_chkRampAngle->setToolTip(tr("Enable/Disable Max Ramp Angle constraint"));
    m_spinRampAngle = new QDoubleSpinBox(m_rampingFieldsContainer);
    m_spinRampAngle->setFixedWidth(120);
    m_spinRampAngle->setRange(0.1, 89.0);
    m_spinRampAngle->setValue(10.0);
    m_spinRampAngle->setSuffix(QStringLiteral("°"));
    m_spinRampAngle->setToolTip(tr("Max Ramp Angle (A):\nMaximum descent angle in degrees relative to horizontal"));
    rowAngle->addWidget(m_chkRampAngle);
    rowAngle->addWidget(m_spinRampAngle);
    rowAngle->addStretch();
    formRamp->addRow(tr("Max Ramp Angle (A):"), rowAngle);

    // 2. Max Ramp Length (L)
    auto* rowMaxL = new QHBoxLayout();
    m_chkRampMaxLength = new QCheckBox(m_rampingFieldsContainer);
    m_chkRampMaxLength->setChecked(true);
    m_chkRampMaxLength->setToolTip(tr("Enable/Disable Max Ramp Length limit"));
    m_spinRampMaxLength = new QDoubleSpinBox(m_rampingFieldsContainer);
    m_spinRampMaxLength->setFixedWidth(120);
    registerUnitSpin(m_spinRampMaxLength, SpinUnitKind::CoarseLength, 0.1, 500.0, 1.0, 10.0);
    m_spinRampMaxLength->setToolTip(tr("Max Ramp Length (L):\nMaximum distance along the vector per ramp descent"));
    rowMaxL->addWidget(m_chkRampMaxLength);
    rowMaxL->addWidget(m_spinRampMaxLength);
    rowMaxL->addStretch();
    formRamp->addRow(tr("Max Ramp Length (L):"), rowMaxL);

    // 3. Min Ramp Length (Lmin)
    auto* rowMinL = new QHBoxLayout();
    m_chkRampMinLength = new QCheckBox(m_rampingFieldsContainer);
    m_chkRampMinLength->setChecked(true);
    m_chkRampMinLength->setToolTip(tr("Enable/Disable Min Ramp Length requirement"));
    m_spinRampMinLength = new QDoubleSpinBox(m_rampingFieldsContainer);
    m_spinRampMinLength->setFixedWidth(120);
    registerUnitSpin(m_spinRampMinLength, SpinUnitKind::CoarseLength, 0.0, 100.0, 0.5, 0.0);
    m_spinRampMinLength->setToolTip(tr("Min Ramp Length (Lmin):\nMinimum path distance required to apply ramping moves"));
    rowMinL->addWidget(m_chkRampMinLength);
    rowMinL->addWidget(m_spinRampMinLength);
    rowMinL->addStretch();
    formRamp->addRow(tr("Min Ramp Length (Lmin):"), rowMinL);

    // 4. Zig Start Height (S)
    m_rampStartHeightRow = new QWidget(m_rampingFieldsContainer);
    auto* rowStartH = new QHBoxLayout(m_rampStartHeightRow);
    rowStartH->setContentsMargins(0, 0, 0, 0);
    rowStartH->setSpacing(4);
    m_chkRampStartHeight = new QCheckBox(m_rampStartHeightRow);
    m_chkRampStartHeight->setChecked(true);
    m_chkRampStartHeight->setToolTip(tr("Enable/Disable Zig Start Height"));
    m_spinRampStartHeight = new QDoubleSpinBox(m_rampStartHeightRow);
    m_spinRampStartHeight->setFixedWidth(120);
    registerUnitSpin(m_spinRampStartHeight, SpinUnitKind::CoarseLength, 0.0, 50.0, 0.5, 1.0);
    m_spinRampStartHeight->setToolTip(tr("Zig Start Height (S):\nDistance above the cut level where the zig-zag ramp begins in the air"));
    rowStartH->addWidget(m_chkRampStartHeight);
    rowStartH->addWidget(m_spinRampStartHeight);
    rowStartH->addStretch();
    formRamp->addRow(tr("Zig Start Height (S):"), m_rampStartHeightRow);

    // 5. Ramp Feed Rate
    m_rampFeedRow = new QWidget(m_rampingFieldsContainer);
    auto* rowFeed = new QHBoxLayout(m_rampFeedRow);
    rowFeed->setContentsMargins(0, 0, 0, 0);
    rowFeed->setSpacing(4);
    m_spinRampFeedRate = new QDoubleSpinBox(m_rampFeedRow);
    m_spinRampFeedRate->setFixedWidth(120);
    registerUnitSpin(m_spinRampFeedRate, SpinUnitKind::FeedRate, 10.0, 50000.0, 100.0, 800.0);
    m_spinRampFeedRate->setToolTip(tr("Ramp Feed Rate:\nDescent feed rate during ramping moves into stock"));
    rowFeed->addWidget(m_spinRampFeedRate);
    rowFeed->addStretch();
    formRamp->addRow(tr("Ramp Feed Rate:"), m_rampFeedRow);

    vRamp->addWidget(m_rampingFieldsContainer);

    m_rampingContainer->setVisible(false);
    connect(m_chkRamping, &QCheckBox::toggled, m_rampingContainer, &QWidget::setVisible);
    vSpecial->addWidget(m_rampingContainer);

    auto updateRampState = [this] { updateRampingUIState(); };
    connect(m_radioRampSpiral, &QRadioButton::toggled, this, updateRampState);
    connect(m_radioRampZigZag, &QRadioButton::toggled, this, updateRampState);
    connect(m_radioRampSmooth, &QRadioButton::toggled, this, updateRampState);
    connect(m_chkRampAngle, &QCheckBox::toggled, this, updateRampState);
    connect(m_chkRampMaxLength, &QCheckBox::toggled, this, updateRampState);
    connect(m_chkRampMinLength, &QCheckBox::toggled, this, updateRampState);
    connect(m_chkRampStartHeight, &QCheckBox::toggled, this, updateRampState);
    updateRampingUIState();

    m_chkHoldingTabs = new QCheckBox(tr("Add Holding Tabs"), m_specialBodyContainer);
    m_chkHoldingTabs->setToolTip(tr("Add Holding Tabs (Bridges):\nLeaves small material tabs to secure cut parts safely to the stock"));
    vSpecial->addWidget(m_chkHoldingTabs);

    m_holdingTabsContainer = new QWidget(m_specialBodyContainer);
    auto* vTabs = new QVBoxLayout(m_holdingTabsContainer);
    vTabs->setContentsMargins(12, 4, 0, 4);
    vTabs->setSpacing(7);

    // 1. Radio buttons: Auto Add Bridges vs Update Bridges
    auto* rowRadioTabs = new QHBoxLayout();
    rowRadioTabs->setSpacing(12);
    m_radioTabAutoAdd = new QRadioButton(tr("Auto Add Bridges"), m_holdingTabsContainer);
    m_radioTabUpdate = new QRadioButton(tr("Update Bridges"), m_holdingTabsContainer);
    m_radioTabAutoAdd->setChecked(true);
    rowRadioTabs->addWidget(m_radioTabAutoAdd);
    rowRadioTabs->addWidget(m_radioTabUpdate);
    rowRadioTabs->addStretch();
    vTabs->addLayout(rowRadioTabs);

    auto* sepTabs = new QFrame(m_holdingTabsContainer);
    sepTabs->setFrameShape(QFrame::HLine);
    sepTabs->setFrameShadow(QFrame::Sunken);
    vTabs->addWidget(sepTabs);

    auto* formTabs = new QFormLayout();
    formTabs->setContentsMargins(0, 0, 0, 0);
    formTabs->setSpacing(7);

    // Distribution method: Constant number / Adaptive spacing / Constant spacing
    auto* rowDist = new QHBoxLayout();
    rowDist->setSpacing(6);
    m_comboTabDistribution = new QComboBox(m_holdingTabsContainer);
    m_comboTabDistribution->addItem(tr("Constant number"));
    m_comboTabDistribution->addItem(tr("Adaptive spacing"));
    m_comboTabDistribution->addItem(tr("Constant spacing"));
    m_comboTabDistribution->setToolTip(tr("Bridge Distribution:\nConstant number: Evenly spaces N bridges around profile\nAdaptive spacing: Spaces bridges avoiding sharp corners\nConstant spacing: Fixed distance between bridge centers"));
    m_spinTabDistValue = new QDoubleSpinBox(m_holdingTabsContainer);
    m_spinTabDistValue->setFixedWidth(120);
    m_spinTabDistValue->setDecimals(0);
    m_spinTabDistValue->setRange(1.0, 5000.0);
    m_spinTabDistValue->setValue(4.0);
    m_lblTabDistUnits = new QLabel(QStringLiteral(""), m_holdingTabsContainer);
    rowDist->addWidget(m_comboTabDistribution);
    rowDist->addWidget(m_spinTabDistValue);
    rowDist->addWidget(m_lblTabDistUnits);
    rowDist->addStretch();
    formTabs->addRow(rowDist);

    // Length row
    auto* rowLen = new QHBoxLayout();
    rowLen->setSpacing(6);
    m_lblTabLenIcon = new QLabel(m_holdingTabsContainer);
    m_spinTabWidth = new QDoubleSpinBox(m_holdingTabsContainer);
    m_spinTabWidth->setFixedWidth(120);
    registerUnitSpin(m_spinTabWidth, SpinUnitKind::CoarseLength, 0.5, 500.0, 1.0, 10.0);
    m_spinTabWidth->setToolTip(tr("Length:\nRemaining length of the bridge along the cut path after machining"));
    rowLen->addWidget(m_lblTabLenIcon);
    rowLen->addWidget(new QLabel(tr("Length:"), m_holdingTabsContainer));
    rowLen->addWidget(m_spinTabWidth);
    rowLen->addStretch();
    formTabs->addRow(rowLen);

    // Thickness row
    auto* rowThick = new QHBoxLayout();
    rowThick->setSpacing(6);
    m_lblTabThickIcon = new QLabel(m_holdingTabsContainer);
    m_spinTabThickness = new QDoubleSpinBox(m_holdingTabsContainer);
    m_spinTabThickness->setFixedWidth(120);
    registerUnitSpin(m_spinTabThickness, SpinUnitKind::FineLength, 0.1, 100.0, 0.25, 1.5);
    m_spinTabThickness->setToolTip(tr("Thickness:\nHeight of each holding bridge from bottom of cut"));
    rowThick->addWidget(m_lblTabThickIcon);
    rowThick->addWidget(new QLabel(tr("Thickness:"), m_holdingTabsContainer));
    rowThick->addWidget(m_spinTabThickness);
    rowThick->addStretch();
    formTabs->addRow(rowThick);

    // Type row (3D bridges vs 2D bridges)
    auto* rowType = new QHBoxLayout();
    rowType->setSpacing(6);
    m_lblTabTypeIcon = new QLabel(m_holdingTabsContainer);
    m_comboTabType = new QComboBox(m_holdingTabsContainer);
    m_comboTabType->addItem(tr("3D bridges"));
    m_comboTabType->addItem(tr("2D bridges"));
    m_comboTabType->setToolTip(tr("Bridge Type:\n3D bridges: Triangular cross-section with continuous ramp\n2D bridges: Flat cross-section with vertical lift"));
    rowType->addWidget(m_lblTabTypeIcon);
    rowType->addWidget(new QLabel(tr("Type:"), m_holdingTabsContainer));
    rowType->addWidget(m_comboTabType);
    rowType->addStretch();
    formTabs->addRow(rowType);

    // Start point row
    auto* rowStart = new QHBoxLayout();
    rowStart->setSpacing(6);
    m_lblTabStartIcon = new QLabel(m_holdingTabsContainer);
    m_chkTabStopAtStart = new QCheckBox(tr("Add bridge on start points"), m_holdingTabsContainer);
    m_chkTabStopAtStart->setChecked(false);
    m_chkTabStopAtStart->setToolTip(tr("Add bridge on start points:\nPlaces a bridge location directly at the start point of each vector"));
    rowStart->addWidget(m_lblTabStartIcon);
    rowStart->addWidget(m_chkTabStopAtStart);
    rowStart->addStretch();
    formTabs->addRow(rowStart);

    vTabs->addLayout(formTabs);

    // Action buttons row (Add, Update all, Remove all)
    auto* rowActions = new QHBoxLayout();
    rowActions->setSpacing(6);
    m_btnTabAdd = new QPushButton(tr("Add"), m_holdingTabsContainer);
    m_btnTabAdd->setObjectName(QStringLiteral("CardBtn"));
    m_btnTabAdd->setToolTip(tr("Calculate and add bridges to selected vectors"));
    m_btnTabUpdateAll = new QPushButton(tr("Update all"), m_holdingTabsContainer);
    m_btnTabUpdateAll->setObjectName(QStringLiteral("CardBtn"));
    m_btnTabUpdateAll->setToolTip(tr("Update dimensions and type of all bridges on selected vectors"));
    m_btnTabUpdateAll->setVisible(false);
    m_btnTabRemoveAll = new QPushButton(tr("Remove all"), m_holdingTabsContainer);
    m_btnTabRemoveAll->setObjectName(QStringLiteral("CardBtn"));
    m_btnTabRemoveAll->setToolTip(tr("Remove all bridges from selected vectors"));
    rowActions->addWidget(m_btnTabAdd);
    rowActions->addWidget(m_btnTabUpdateAll);
    rowActions->addWidget(m_btnTabRemoveAll);
    rowActions->addStretch();
    vTabs->addLayout(rowActions);

    // Manual Bridges section
    auto* sepManual = new QFrame(m_holdingTabsContainer);
    sepManual->setFrameShape(QFrame::HLine);
    sepManual->setFrameShadow(QFrame::Sunken);
    vTabs->addWidget(sepManual);

    auto* lblManual = new QLabel(tr("Manual Bridges"), m_holdingTabsContainer);
    lblManual->setStyleSheet(QStringLiteral("font-weight: bold; color: #88c0d0;"));
    vTabs->addWidget(lblManual);

    m_btnTabEditManual = new QPushButton(tr("Edit Bridges"), m_holdingTabsContainer);
    m_btnTabEditManual->setObjectName(QStringLiteral("CardBtn"));
    m_btnTabEditManual->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_btnTabEditManual->setToolTip(tr("Edit Bridges:\nInteractively add, move, or delete bridges directly on vectors in the 2D view"));
    vTabs->addWidget(m_btnTabEditManual);
    updateBridgeIcons();

    m_holdingTabsContainer->setVisible(false);
    connect(m_chkHoldingTabs, &QCheckBox::toggled, m_holdingTabsContainer, &QWidget::setVisible);

    auto updateSpecialText = [this] { updateSpecialCollapsibleText(); };
    connect(m_chkLeadInOut, &QCheckBox::toggled, this, updateSpecialText);
    connect(m_chkRamping, &QCheckBox::toggled, this, updateSpecialText);
    connect(m_chkHoldingTabs, &QCheckBox::toggled, this, updateSpecialText);

    auto updateTabState = [this] { updateHoldingTabsUIState(); };
    connect(m_radioTabAutoAdd, &QRadioButton::toggled, this, updateTabState);
    connect(m_radioTabUpdate, &QRadioButton::toggled, this, updateTabState);
    connect(m_comboTabDistribution, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateTabState);
    connect(m_comboTabType, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateTabState);

    connect(m_btnTabAdd, &QPushButton::clicked, this, [this] {
        const double distVal = (m_comboTabDistribution && m_comboTabDistribution->currentIndex() != 0)
            ? readUnitMm(m_spinTabDistValue)
            : m_spinTabDistValue->value();
        emit autoAddBridgesRequested(
            m_comboTabDistribution->currentIndex(),
            distVal,
            readUnitMm(m_spinTabWidth),
            readUnitMm(m_spinTabThickness),
            m_comboTabType->currentIndex() == 0,
            m_chkTabStopAtStart->isChecked()
        );
    });
    connect(m_btnTabUpdateAll, &QPushButton::clicked, this, [this] {
        emit updateBridgesRequested(
            readUnitMm(m_spinTabWidth),
            readUnitMm(m_spinTabThickness),
            m_comboTabType->currentIndex() == 0
        );
    });
    connect(m_btnTabRemoveAll, &QPushButton::clicked, this, [this] {
        emit removeAllBridgesRequested();
    });
    connect(m_btnTabEditManual, &QPushButton::clicked, this, &ToolpathSettingsDock::editBridgesRequested);

    updateHoldingTabsUIState();

    vSpecial->addWidget(m_holdingTabsContainer);
    m_specialBodyContainer->setVisible(false); // Collapsed by default
    layout->addWidget(m_specialBodyContainer);

    connect(m_btnSpecialCollapsible, &QPushButton::clicked, this, [this] {
        m_specialBodyContainer->setVisible(!m_specialBodyContainer->isVisible());
        updateSpecialCollapsibleText();
    });

    // 4b. Section: Cut Sequence (Canonical CAD/CAM, Collapsible)
    m_cutSequenceSectionHeader = nullptr;
    m_btnCutSequenceCollapsible = createCollapsibleHeader(contentWidget);
    layout->addWidget(m_btnCutSequenceCollapsible);

    m_cutSequenceContainer = new QWidget(contentWidget);
    m_cutSequenceContainer->setObjectName(QStringLiteral("CardBody"));
    auto* vCutSeq = new QVBoxLayout(m_cutSequenceContainer);
    vCutSeq->setContentsMargins(6, 4, 6, 4);
    vCutSeq->setSpacing(6);

    m_radioSeqAuto = new QRadioButton(tr("Automatic"), m_cutSequenceContainer);
    m_radioSeqAuto->setChecked(true);
    vCutSeq->addWidget(m_radioSeqAuto);

    auto* rowAuto = new QHBoxLayout();
    rowAuto->setContentsMargins(18, 0, 0, 0);
    rowAuto->setSpacing(6);
    auto* lblOrder = new QLabel(tr("Order:"), m_cutSequenceContainer);
    m_comboSeqAutoMode = new QComboBox(m_cutSequenceContainer);
    m_comboSeqAutoMode->addItem(tr("Optimise"), static_cast<int>(cam::CutSequenceMode::Optimise));
    m_comboSeqAutoMode->addItem(tr("Text order"), static_cast<int>(cam::CutSequenceMode::TextOrder));
    m_comboSeqAutoMode->addItem(tr("Left to Right"), static_cast<int>(cam::CutSequenceMode::LeftToRight));
    m_comboSeqAutoMode->addItem(tr("Right to Left"), static_cast<int>(cam::CutSequenceMode::RightToLeft));
    m_comboSeqAutoMode->addItem(tr("Bottom to Top"), static_cast<int>(cam::CutSequenceMode::BottomToTop));
    m_comboSeqAutoMode->addItem(tr("Top to Bottom"), static_cast<int>(cam::CutSequenceMode::TopToBottom));
    m_comboSeqAutoMode->addItem(tr("Spiral Out"), static_cast<int>(cam::CutSequenceMode::SpiralOut));
    m_comboSeqAutoMode->addItem(tr("Spiral In"), static_cast<int>(cam::CutSequenceMode::SpiralIn));
    m_comboSeqAutoMode->setToolTip(tr("Automatic cutting sequence order of contours"));
    rowAuto->addWidget(lblOrder);
    rowAuto->addWidget(m_comboSeqAutoMode, 1);
    vCutSeq->addLayout(rowAuto);

    m_radioSeqManual = new QRadioButton(tr("Manual"), m_cutSequenceContainer);
    vCutSeq->addWidget(m_radioSeqManual);

    auto* rowManual = new QHBoxLayout();
    rowManual->setContentsMargins(18, 0, 0, 0);
    rowManual->setSpacing(6);
    m_btnSeqSelectVector = new QPushButton(tr("Select Contours..."), m_cutSequenceContainer);
    m_btnSeqSelectVector->setObjectName(QStringLiteral("CardBtn"));
    m_btnSeqSelectVector->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_lblSeqManualStatus = new QLabel(tr("Uses current selection order"), m_cutSequenceContainer);
    m_lblSeqManualStatus->setStyleSheet(QStringLiteral("color: #aaaaaa; font-size: 10px;"));
    rowManual->addWidget(m_btnSeqSelectVector);
    rowManual->addWidget(m_lblSeqManualStatus);
    rowManual->addStretch();
    vCutSeq->addLayout(rowManual);

    m_chkSeqLockStartPoints = new QCheckBox(tr("Do not change start points of contours"), m_cutSequenceContainer);
    m_chkSeqLockStartPoints->setChecked(true);
    m_chkSeqLockStartPoints->setToolTip(tr("If checked, preserves the defined start node of each vector.\nIf unchecked, automatically finds the closest point along the contour to reduce rapid moves."));
    vCutSeq->addWidget(m_chkSeqLockStartPoints);

    m_cutSequenceContainer->setVisible(false); // Collapsed by default
    layout->addWidget(m_cutSequenceContainer);

    connect(m_btnCutSequenceCollapsible, &QPushButton::clicked, this, [this] {
        m_cutSequenceContainer->setVisible(!m_cutSequenceContainer->isVisible());
        updateCutSequenceCollapsibleText();
    });

    auto updateSeqState = [this] {
        updateCutSequenceUIState();
        updateCutSequenceCollapsibleText();
    };
    connect(m_radioSeqAuto, &QRadioButton::toggled, this, updateSeqState);
    connect(m_radioSeqManual, &QRadioButton::toggled, this, updateSeqState);
    connect(m_comboSeqAutoMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, updateSeqState);
    connect(m_chkSeqLockStartPoints, &QCheckBox::toggled, this, updateSeqState);

    connect(m_btnSeqSelectVector, &QPushButton::clicked, this, [this] {
        m_isAwaitingGuideVector = true;
        if (m_btnSeqSelectVector) {
            m_btnSeqSelectVector->setText(tr("Click Vector..."));
            m_btnSeqSelectVector->setStyleSheet(QStringLiteral("padding: 2px 8px; font-weight: bold; background-color: #D97724; color: white; border-radius: 3px;"));
        }
        if (m_lblSeqManualStatus) {
            m_lblSeqManualStatus->setText(tr("Click a guide vector in 2D View"));
            m_lblSeqManualStatus->setStyleSheet(QStringLiteral("color: #FF8C00; font-size: 10px; font-weight: bold;"));
        }
        emit requestSelectGuideVector();
    });

    updateCutSequenceUIState();
    updateCutSequenceCollapsibleText();

    // 5. Section: Safe Z and Material (Collapsible)
    m_btnSafeZCollapsible = createCollapsibleHeader(contentWidget);
    layout->addWidget(m_btnSafeZCollapsible);

    m_safeZBodyContainer = new QWidget(contentWidget);
    m_safeZBodyContainer->setObjectName(QStringLiteral("CardBody"));
    auto* formSafeZ = new QFormLayout(m_safeZBodyContainer);
    formSafeZ->setContentsMargins(6, 6, 6, 6);
    formSafeZ->setSpacing(7);

    const auto& appPrefs = core::AppSettings::instance().data();

    m_spinSafeZ = new QDoubleSpinBox(m_safeZBodyContainer);
    m_spinSafeZ->setFixedWidth(120);
    registerUnitSpin(m_spinSafeZ, SpinUnitKind::CoarseLength, 0.5, 500.0, 1.0, appPrefs.defaultSafeZMm);
    m_spinSafeZ->setToolTip(tr("Safe Z (Clearance Height):\nRapid traverse clearance height above the stock surface (Z rapid)"));
    formSafeZ->addRow(tr("Safe Z:"), m_spinSafeZ);

    m_spinHomeX = new QDoubleSpinBox(m_safeZBodyContainer);
    m_spinHomeX->setFixedWidth(120);
    registerUnitSpin(m_spinHomeX, SpinUnitKind::CoarseLength, -5000.0, 5000.0, 1.0, 0.0);
    m_spinHomeX->setToolTip(tr("Home X:\nStart and return position X coordinate for the CNC spindle"));
    formSafeZ->addRow(tr("Home X:"), m_spinHomeX);

    m_spinHomeY = new QDoubleSpinBox(m_safeZBodyContainer);
    m_spinHomeY->setFixedWidth(120);
    registerUnitSpin(m_spinHomeY, SpinUnitKind::CoarseLength, -5000.0, 5000.0, 1.0, 0.0);
    m_spinHomeY->setToolTip(tr("Home Y:\nStart and return position Y coordinate for the CNC spindle"));
    formSafeZ->addRow(tr("Home Y:"), m_spinHomeY);

    m_spinHomeZ = new QDoubleSpinBox(m_safeZBodyContainer);
    m_spinHomeZ->setFixedWidth(120);
    registerUnitSpin(m_spinHomeZ, SpinUnitKind::CoarseLength, -500.0, 5000.0, 1.0, appPrefs.defaultHomeZMm);
    m_spinHomeZ->setToolTip(tr("Home Z:\nSafe start and return height Z coordinate for the CNC spindle"));
    formSafeZ->addRow(tr("Home Z:"), m_spinHomeZ);

    auto updateSafeZText = [this] { updateSafeZCollapsibleText(); };
    connect(m_spinSafeZ, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, updateSafeZText);
    connect(m_spinHomeX, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, updateSafeZText);
    connect(m_spinHomeY, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, updateSafeZText);
    connect(m_spinHomeZ, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, updateSafeZText);

    m_safeZBodyContainer->setVisible(false); // Collapsed by default
    layout->addWidget(m_safeZBodyContainer);

    connect(m_btnSafeZCollapsible, &QPushButton::clicked, this, [this] {
        m_safeZBodyContainer->setVisible(!m_safeZBodyContainer->isVisible());
        updateSafeZCollapsibleText();
    });

    m_btnMaterialCollapsible = createCollapsibleHeader(contentWidget);
    layout->addWidget(m_btnMaterialCollapsible);

    m_materialBodyContainer = new QWidget(contentWidget);
    m_materialBodyContainer->setObjectName(QStringLiteral("CardBody"));
    auto* formMat = new QFormLayout(m_materialBodyContainer);
    formMat->setContentsMargins(6, 4, 6, 4);
    formMat->setSpacing(4);

    auto* rowMat = new QHBoxLayout();
    m_lblStockThickness = new QLabel(tr("5.00 mm"), m_materialBodyContainer);
    m_lblStockThickness->setStyleSheet(QStringLiteral("color: #ffd600; font-weight: bold;"));
    m_btnSetupMaterial = new QPushButton(tr("Setup..."), m_materialBodyContainer);
    m_btnSetupMaterial->setObjectName(QStringLiteral("CardBtn"));
    m_btnSetupMaterial->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_btnSetupMaterial->setToolTip(tr("Material Setup:\nDefine stock dimensions, thickness, and Z zero datum position"));
    connect(m_btnSetupMaterial, &QPushButton::clicked, this, &ToolpathSettingsDock::materialSetupRequested);
    rowMat->addWidget(m_lblStockThickness);
    rowMat->addWidget(m_btnSetupMaterial);
    rowMat->addStretch();
    formMat->addRow(tr("Thickness:"), rowMat);

    m_materialBodyContainer->setVisible(false); // Collapsed by default
    layout->addWidget(m_materialBodyContainer);

    connect(m_btnMaterialCollapsible, &QPushButton::clicked, this, [this] {
        m_materialBodyContainer->setVisible(!m_materialBodyContainer->isVisible());
        updateMaterialCollapsibleText();
    });

    // 6. Section: Toolpath
    layout->addWidget(createSectionHeader(tr("Toolpath"), contentWidget));
    auto* bodyFooter = new QWidget(contentWidget);
    bodyFooter->setObjectName(QStringLiteral("CardBody"));
    auto* vFooter = new QVBoxLayout(bodyFooter);
    vFooter->setContentsMargins(6, 4, 6, 6);
    vFooter->setSpacing(8);

    auto* rowName = new QHBoxLayout();
    rowName->addWidget(new QLabel(tr("Name:"), bodyFooter));
    m_txtName = new QLineEdit(tr("Outside Profile"), bodyFooter);
    m_txtName->setObjectName(QStringLiteral("txtToolpathName"));
    m_txtName->setToolTip(tr("Toolpath Name:\nIdentifier for this toolpath operation in project tree and G-code"));
    rowName->addWidget(m_txtName, 1);
    vFooter->addLayout(rowName);

    connect(m_txtName, &QLineEdit::textChanged, this, [this](const QString& text) {
        if (m_editingId > 0 && text.trimmed() == m_originalName.trimmed()) {
            m_btnCalculateNow->setText(tr("Update Now"));
        } else {
            m_btnCalculateNow->setText(tr("Calculate Now"));
        }
    });

    auto* rowBtns = new QHBoxLayout();
    m_btnCalculateNow = new QPushButton(tr("Calculate Now"), bodyFooter);
    m_btnCalculateNow->setObjectName(QStringLiteral("BtnCalcNow"));
    m_btnCalculateNow->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_btnCalculateNow->setToolTip(tr("Calculate Now:\nCompute 2D offsets, depth passes, and generate toolpath moves immediately"));

    m_btnCalculateLater = new QPushButton(tr("Calculate Later"), bodyFooter);
    m_btnCalculateLater->setObjectName(QStringLiteral("BtnSecondary"));
    m_btnCalculateLater->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_btnCalculateLater->setToolTip(tr("Calculate Later:\nSave toolpath operation and parameters to project tree without generating toolpaths immediately"));

    auto* btnClose = new QPushButton(tr("Close"), bodyFooter);
    btnClose->setObjectName(QStringLiteral("BtnSecondary"));
    btnClose->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    btnClose->setToolTip(tr("Close Toolpath Settings Panel"));
    connect(btnClose, &QPushButton::clicked, this, &QWidget::close);

    auto ensureToolSelected = [this]() -> bool {
        if (m_hasTool && m_selectedTool.effectiveOuterDiameter() > 0.0) {
            return true;
        }
        QString toolpathType = tr("2D Profile Toolpath");
        if (m_strategy == cam::ToolpathStrategy::Pocket2D) {
            toolpathType = tr("2D Pocket Toolpath");
        } else if (m_strategy == cam::ToolpathStrategy::VCarve) {
            toolpathType = tr("V-Bit Carving Toolpath");
        } else if (m_strategy == cam::ToolpathStrategy::Drilling) {
            toolpathType = tr("Drilling Toolpath");
        } else if (m_strategy == cam::ToolpathStrategy::Relief3D) {
            toolpathType = tr("3D Relief Machining");
        } else if (m_strategy == cam::ToolpathStrategy::ZLevelRoughing) {
            toolpathType = tr("3D Z-Level Roughing");
        } else if (m_strategy == cam::ToolpathStrategy::FeatureMachining) {
            toolpathType = tr("3D Feature Machining");
        } else if (m_strategy == cam::ToolpathStrategy::Roundover2D) {
            toolpathType = tr("2D Edge Roundover / Moulding");
        }
        QMessageBox::warning(this, toolpathType,
                             tr("Please select a cutting tool before calculating the toolpath."));
        return false;
    };

    connect(m_btnCalculateLater, &QPushButton::clicked, this, [this, ensureToolSelected] {
        if (!ensureToolSelected()) return;
        const auto tool = currentTool();
        QString name = m_txtName->text().trimmed();
        if (m_strategy == cam::ToolpathStrategy::Pocket2D) {
            if (name.isEmpty()) name = tr("2D Pocket 1");
            const auto pParams = collectPocketParams();
            emit calculateLaterPocketRequested(pParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::VCarve) {
            if (name.isEmpty()) name = tr("V-Bit Carve 1");
            const auto vParams = collectVCarveParams();
            emit calculateLaterVCarveRequested(vParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::Drilling) {
            if (name.isEmpty()) name = tr("Drilling 1");
            const auto dParams = collectDrillingParams();
            emit calculateLaterDrillingRequested(dParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::Relief3D) {
            if (name.isEmpty()) name = tr("Relief 1");
            const auto rParams = collectRelief3DParams();
            emit calculateLaterReliefRequested(rParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::ZLevelRoughing) {
            if (name.isEmpty()) name = tr("Roughing 1");
            const auto rParams = collectRoughingParams();
            emit calculateLaterRoughingRequested(rParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::FeatureMachining) {
            if (name.isEmpty()) name = tr("Feature 1");
            const auto fParams = collectFeatureParams();
            emit calculateLaterFeatureRequested(fParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::Roundover2D) {
            if (name.isEmpty()) name = tr("Edge Roundover 1");
            const auto rParams = collectRoundoverParams();
            emit calculateLaterRoundoverRequested(rParams, tool, name, m_editingId);
        } else {
            if (name.isEmpty()) name = tr("Outside Profile");
            const auto params = collectParams();
            emit calculateLaterRequested(params, tool, name, m_editingId);
        }
    });

    connect(m_btnCalculateNow, &QPushButton::clicked, this, [this, ensureToolSelected] {
        if (!ensureToolSelected()) return;
        const auto tool = currentTool();
        QString name = m_txtName->text().trimmed();
        if (m_strategy == cam::ToolpathStrategy::Pocket2D) {
            if (name.isEmpty()) name = tr("2D Pocket 1");
            const auto pParams = collectPocketParams();
            emit calculatePocketRequested(pParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::VCarve) {
            if (name.isEmpty()) name = tr("V-Bit Carve 1");
            const auto vParams = collectVCarveParams();
            emit calculateVCarveRequested(vParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::Drilling) {
            if (name.isEmpty()) name = tr("Drilling 1");
            const auto dParams = collectDrillingParams();
            emit calculateDrillingRequested(dParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::Relief3D) {
            if (name.isEmpty()) name = tr("Relief 1");
            const auto rParams = collectRelief3DParams();
            emit calculateReliefRequested(rParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::ZLevelRoughing) {
            if (name.isEmpty()) name = tr("Roughing 1");
            const auto rParams = collectRoughingParams();
            emit calculateRoughingRequested(rParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::FeatureMachining) {
            if (name.isEmpty()) name = tr("Feature 1");
            const auto fParams = collectFeatureParams();
            emit calculateFeatureRequested(fParams, tool, name, m_editingId);
        } else if (m_strategy == cam::ToolpathStrategy::Roundover2D) {
            if (name.isEmpty()) name = tr("Edge Roundover 1");
            const auto rParams = collectRoundoverParams();
            emit calculateRoundoverRequested(rParams, tool, name, m_editingId);
        } else {
            if (name.isEmpty()) name = tr("Outside Profile");
            const auto params = collectParams();
            emit calculateProfileRequested(params, tool, name, m_editingId);
        }
    });

    rowBtns->addWidget(m_btnCalculateNow);
    rowBtns->addWidget(m_btnCalculateLater);
    rowBtns->addWidget(btnClose);
    rowBtns->addStretch();
    vFooter->addLayout(rowBtns);

    layout->addWidget(bodyFooter);
    layout->addStretch();

    updateToolCollapsibleText();
    updateSpecialCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();

    scroll->setWidget(contentWidget);
    setWidget(scroll);
}

void ToolpathSettingsDock::applyDefaultClearanceFromSettings(bool forceReset) {
    if (!forceReset && m_editingId > 0) {
        return;
    }
    const auto& prefs = core::AppSettings::instance().data();
    writeUnitMm(m_spinSafeZ, prefs.defaultSafeZMm);
    writeUnitMm(m_spinHomeZ, prefs.defaultHomeZMm);
    updateSafeZCollapsibleText();
}

void ToolpathSettingsDock::setStockMaterial(const core::StockMaterial& stock) {
    m_stock = stock;
    if (m_lblStockThickness) {
        const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
        m_lblStockThickness->setText(QStringLiteral("%1%2")
            .arg(core::AppSettings::mmToUnit(stock.thickness, m_displayUnit), 0, 'f', dec)
            .arg(core::AppSettings::suffixForUnit(m_displayUnit)));
    }
    updateMaterialCollapsibleText();
}

void ToolpathSettingsDock::resetToDefaults() {
    m_editingId = 0;
    m_originalName.clear();
    const bool isPocket = (m_strategy == cam::ToolpathStrategy::Pocket2D);
    const bool isVCarve = (m_strategy == cam::ToolpathStrategy::VCarve);
    const bool isDrilling = (m_strategy == cam::ToolpathStrategy::Drilling);
    const bool isRelief = (m_strategy == cam::ToolpathStrategy::Relief3D);
    const bool isRoughing = (m_strategy == cam::ToolpathStrategy::ZLevelRoughing);
    const bool isFeature = (m_strategy == cam::ToolpathStrategy::FeatureMachining);
    const bool isRoundover = (m_strategy == cam::ToolpathStrategy::Roundover2D);
    QString title = tr("2D Profile Toolpath");
    if (isPocket) title = tr("2D Pocket Toolpath");
    else if (isVCarve) title = tr("V-Bit Carving Toolpath");
    else if (isDrilling) title = tr("Drilling Toolpath");
    else if (isRelief) title = tr("3D Relief Machining");
    else if (isRoughing) title = tr("3D Z-Level Roughing");
    else if (isFeature) title = tr("3D Feature Machining");
    else if (isRoundover) title = tr("2D Edge Roundover / Moulding");
    setWindowTitle(title);
    auto* titleBar = qobject_cast<DockTitleBarWidget*>(titleBarWidget());
    if (titleBar) titleBar->setTitleText(title);

    m_btnCalculateNow->setText(tr("Calculate Now"));
    if (isPocket) {
        m_txtName->setText(tr("2D Pocket 1"));
    } else if (isVCarve) {
        m_txtName->setText(tr("V-Bit Carve 1"));
    } else if (isDrilling) {
        m_txtName->setText(tr("Drilling 1"));
    } else if (isRelief) {
        m_txtName->setText(tr("Relief 1"));
    } else if (isRoughing) {
        m_txtName->setText(tr("Roughing 1"));
    } else if (isFeature) {
        m_txtName->setText(tr("Feature 1"));
    } else if (isRoundover) {
        m_txtName->setText(tr("Edge Roundover 1"));
    } else {
        m_txtName->setText(tr("Outside Profile"));
    }

    // Roundover defaults
    if (m_comboRoundoverSide) m_comboRoundoverSide->setCurrentIndex(0);
    if (m_chkRoundoverAutoDepth) m_chkRoundoverAutoDepth->setChecked(true);
    writeUnitMm(m_spinRoundoverTopFillet, 0.0);
    writeUnitMm(m_spinRoundoverAllowance, 0.0);
    writeUnitMm(m_spinRoundoverLeadRadius, 0.0);
    writeUnitMm(m_spinRoundoverLeadOvercut, 0.0);
    if (m_chkRoundoverSharpCorners) m_chkRoundoverSharpCorners->setChecked(false);
    if (isRoundover) updateRoundoverUIState();

    // Feature Machining defaults
    if (m_radioFeatPositive) m_radioFeatPositive->setChecked(true);
    writeUnitMm(m_spinFeatSize, 2.0);
    if (m_radioFeatTopEdge) m_radioFeatTopEdge->setChecked(true);
    if (m_chkFeatSharpenTop) m_chkFeatSharpenTop->setChecked(false);
    if (m_chkFeatSharpenBase) m_chkFeatSharpenBase->setChecked(false);
    writeUnitMm(m_spinFeatAllowance, 5.0);
    if (m_chkFeatClearIslands) m_chkFeatClearIslands->setChecked(true);
    if (m_radioFeatConstAllowance) m_radioFeatConstAllowance->setChecked(true);
    if (m_radioFeatProfileOnly) m_radioFeatProfileOnly->setChecked(true);
    if (m_radioFeatRoughOffset) m_radioFeatRoughOffset->setChecked(true);
    if (m_spinFeatRasterAngle) m_spinFeatRasterAngle->setValue(0.0);
    writeUnitMm(m_spinFeatOvercut, 0.0);
    writeUnitMm(m_spinFeatWallAllowance, 0.0);
    if (m_chkFeatMultiZ) m_chkFeatMultiZ->setChecked(false);
    if (m_listFeatZPasses) m_listFeatZPasses->clear();
    if (m_spinFeatZLayers) m_spinFeatZLayers->setValue(2);
    writeUnitMm(m_spinFeatZEdit, 1.0);
    if (m_radioFeatDropTool) m_radioFeatDropTool->setChecked(true);
    if (m_comboFeatCutDir) m_comboFeatCutDir->setCurrentIndex(0);
    if (m_chkFeatStayDown) m_chkFeatStayDown->setChecked(true);
    writeUnitMm(m_spinFeatTolerance, 0.010);
    if (isFeature) updateFeatureUIState();
    m_comboSide->setCurrentIndex(0); // Outside
    writeUnitMm(m_spinAllowance, 0.0);
    m_chkSharpCorners->setChecked(true);
    m_chkFinalPassThickness->setChecked(false);
    writeUnitMm(m_spinFinalPassThickness, 1.0);
    m_chkFinalPassAllowance->setChecked(false);
    writeUnitMm(m_spinFinalPassAllowance, 0.5);
    m_chkFinalPassFeed->setChecked(false);
    writeUnitMm(m_spinFinalPassFeed, 1000.0);

    // V-Carve defaults
    if (m_chkLimitMaxDepth) m_chkLimitMaxDepth->setChecked(false);
    if (m_spinVCarveMaxDepth) {
        writeUnitMm(m_spinVCarveMaxDepth, 3.0);
        m_spinVCarveMaxDepth->setEnabled(false);
    }
    setVCarveWidthAndDepth(0.0, 0.0);

    // Cut Sequence defaults
    cam::CutSequenceParams defaultSeq;
    setCutSequenceParams(defaultSeq);

    // Pocket defaults
    if (m_comboPocketStrategy) m_comboPocketStrategy->setCurrentIndex(0); // Offset
    if (m_comboPocketDirection) m_comboPocketDirection->setCurrentIndex(0); // Climb
    if (m_comboPocketStartPoint) m_comboPocketStartPoint->setCurrentIndex(0); // Inside
    if (m_spinPocketRasterAngle) m_spinPocketRasterAngle->setValue(0.0);
    if (m_chkPocketProfilePass) m_chkPocketProfilePass->setChecked(true);
    if (m_chkPocketProfileFeed) m_chkPocketProfileFeed->setChecked(false);
    writeUnitMm(m_spinPocketProfileFeed, 1000.0);
    writeUnitMm(m_spinPocketAllowance, 0.0);
    if (m_chkStayDown) m_chkStayDown->setChecked(true);
    m_loadedTrochoidStepoverPercent = 20.0;
    m_loadedNonCuttingFeed = 0.0;
    m_loadedHelicalRampRadius = 0.0;
    updatePocketUIState();

    writeUnitMm(m_spinStartDepth, 0.0);
    writeUnitMm(m_spinFinishDepth, 0.0);
    if (isRoundover) updateRoundoverUIState();
    writeUnitMm(m_spinTolerance, 0.010);

    // Holding Tabs defaults
    m_chkHoldingTabs->setChecked(false);
    m_radioTabAutoAdd->setChecked(true);
    m_comboTabDistribution->setCurrentIndex(0);
    m_spinTabDistValue->setValue(4.0);
    writeUnitMm(m_spinTabWidth, 10.0);
    writeUnitMm(m_spinTabThickness, 1.5);
    m_comboTabType->setCurrentIndex(0); // 3D
    m_chkTabStopAtStart->setChecked(false);
    updateHoldingTabsUIState();

    // Lead In / Out defaults
    m_chkLeadInOut->setChecked(false);
    m_chkLeadInOnly->setChecked(false);
    writeUnitMm(m_spinLeadDistance, 5.0);
    writeUnitMm(m_spinLeadOvercut, 0.0);
    m_radioLeadLinear->setChecked(true);
    m_spinLeadEntryAngle->setValue(45.0);
    m_spinLeadExitAngle->setValue(45.0);
    m_chkLeadRamp->setChecked(false);
    writeUnitMm(m_spinLeadRadius, 5.0);
    m_chkLeadAutoPlacement->setChecked(true);

    // Ramping defaults
    m_chkRamping->setChecked(false);
    m_radioRampZigZag->setChecked(true);
    m_chkRampAngle->setChecked(true);
    m_spinRampAngle->setValue(10.0);
    m_chkRampMaxLength->setChecked(true);
    writeUnitMm(m_spinRampMaxLength, 10.0);
    m_chkRampMinLength->setChecked(true);
    writeUnitMm(m_spinRampMinLength, 0.0);
    m_chkRampStartHeight->setChecked(true);
    writeUnitMm(m_spinRampStartHeight, 1.0);
    writeUnitMm(m_spinRampFeedRate, 800.0);
    updateRampingUIState();

    // No tool selected by default
    m_hasTool = false;
    m_selectedTool = db::ToolDefinition{};
    if (m_lblToolName) {
        m_lblToolName->setText(tr("<i>No tool selected</i>"));
        m_lblToolName->setStyleSheet(QStringLiteral("color: #aaaaaa;"));
    }
    writeUnitMm(m_spinStepover, 0.0);
    writeUnitMm(m_spinStepdown, 0.0);
    writeUnitMm(m_spinFeedRate, 2000.0);
    writeUnitMm(m_spinPlungeRate, 800.0);
    if (m_spinSpindleRpm) m_spinSpindleRpm->setValue(18000.0);
    if (m_spinToolNumber) m_spinToolNumber->setValue(1);

    // Safe Z and Home values come from application preferences when creating a new toolpath
    applyDefaultClearanceFromSettings(true);

    // Relief 3D defaults
    if (m_comboReliefArea) m_comboReliefArea->setCurrentIndex(0);
    if (m_radioReliefInsideVector) m_radioReliefInsideVector->setChecked(true);
    writeUnitMm(m_spinReliefBoundaryOffset, 0.0);
    if (m_comboReliefBoundaryDirection) m_comboReliefBoundaryDirection->setCurrentIndex(0);
    if (m_comboReliefStrategy) m_comboReliefStrategy->setCurrentIndex(0);
    if (m_spinReliefRasterAngle) m_spinReliefRasterAngle->setValue(0.0);
    if (m_radioReliefClimb) m_radioReliefClimb->setChecked(true);
    if (m_radioReliefStartIn) m_radioReliefStartIn->setChecked(true);
    if (m_chkReliefStayDown) m_chkReliefStayDown->setChecked(true);
    writeUnitMm(m_spinReliefAllowance, 0.0);
    updateReliefUIState();

    // Roughing defaults
    if (m_radioRoughAreaWhole) m_radioRoughAreaWhole->setChecked(true);
    writeUnitMm(m_spinRoughAreaOffset, 0.0);
    if (m_chkRoughUseModelLimits) m_chkRoughUseModelLimits->setChecked(true);
    writeUnitMm(m_spinRoughStartZ, 0.0);
    writeUnitMm(m_spinRoughAllowance, 0.5);
    writeUnitMm(m_spinRoughLastZ, -4.45);
    if (m_radioRoughStrategyOffset) m_radioRoughStrategyOffset->setChecked(true);
    if (m_radioRoughClimb) m_radioRoughClimb->setChecked(true);
    if (m_radioRoughStartIn) m_radioRoughStartIn->setChecked(true);
    if (m_spinRoughRasterAngle) m_spinRoughRasterAngle->setValue(0.0);
    if (m_radioRoughProfileNone) m_radioRoughProfileNone->setChecked(true);
    updateRoughingUIState();
    calculateRoughingSlices();

    updateToolCollapsibleText();
    updateSpecialCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    updateCutSequenceUIState();
    updateCutSequenceCollapsibleText();
}

void ToolpathSettingsDock::loadFromToolpath(const cam::Toolpath& tp) {
    m_editingId = tp.id;
    m_originalName = QString::fromStdString(tp.name);
    m_hasTool = true;

    const QString title = tr("Edit Toolpath: %1").arg(m_originalName);
    setWindowTitle(title);
    auto* titleBar = qobject_cast<DockTitleBarWidget*>(titleBarWidget());
    if (titleBar) titleBar->setTitleText(title);

    m_btnCalculateNow->setText(tr("Update Now"));
    m_txtName->setText(m_originalName);

    updateToolUi(tp.tool);

    writeUnitMm(m_spinStartDepth, tp.startDepth);
    writeUnitMm(m_spinFinishDepth, std::abs(tp.targetDepth - tp.startDepth));
    writeUnitMm(m_spinSafeZ, tp.safeZ > 0.0 ? tp.safeZ : 5.0);
    writeUnitMm(m_spinTolerance, tp.tolerance > 0.0 ? tp.tolerance : 0.010);

    writeUnitMm(m_spinHomeX, tp.homeX);
    writeUnitMm(m_spinHomeY, tp.homeY);
    writeUnitMm(m_spinHomeZ, tp.homeZ > 0.0 ? tp.homeZ : 10.0);

    m_chkFinalPassThickness->setChecked(tp.hasFinalPass && tp.finalPassThickness > 0.0);
    if (tp.finalPassThickness > 0.0) writeUnitMm(m_spinFinalPassThickness, tp.finalPassThickness);

    m_chkFinalPassAllowance->setChecked(tp.hasFinalPass && tp.finalPassAllowance > 0.0);
    if (tp.finalPassAllowance > 0.0) writeUnitMm(m_spinFinalPassAllowance, tp.finalPassAllowance);

    m_chkFinalPassFeed->setChecked(tp.hasFinalPass && tp.finalPassFeedRate > 0.0);
    if (tp.finalPassFeedRate > 0.0) writeUnitMm(m_spinFinalPassFeed, tp.finalPassFeedRate);

    // Profile, Lead In / Out & Ramping settings from extraParamsJson
    if (!tp.extraParamsJson.empty()) {
        try {
            auto j = nlohmann::json::parse(tp.extraParamsJson);
            if (j.contains("profile") && j["profile"].is_object()) {
                const auto& pr = j["profile"];
                const std::string sideStr = pr.value("side", "outside");
                cam::ProfileSide s = cam::ProfileSide::Outside;
                if (sideStr == "inside") s = cam::ProfileSide::Inside;
                else if (sideStr == "along") s = cam::ProfileSide::Along;
                const int sIdx = m_comboSide ? m_comboSide->findData(static_cast<int>(s)) : -1;
                if (m_comboSide && sIdx >= 0) m_comboSide->setCurrentIndex(sIdx);
                writeUnitMm(m_spinAllowance, pr.value("allowance", 0.0));
                if (m_chkSharpCorners) m_chkSharpCorners->setChecked(pr.value("sharp_corners", true));
                if (m_comboDirection) m_comboDirection->setCurrentIndex(pr.value("climb_cutting", true) ? 0 : 1);
                updateProfileUIState();
            }
            if (j.contains("lead_in_out") && j["lead_in_out"].is_object()) {
                const auto& l = j["lead_in_out"];
                m_chkLeadInOut->setChecked(l.value("enabled", false));
                m_chkLeadInOnly->setChecked(l.value("in_only", false));
                writeUnitMm(m_spinLeadDistance, l.value("distance", 5.0));
                writeUnitMm(m_spinLeadOvercut, l.value("overcut", 0.0));
                const bool isLinear = l.value("is_linear", true);
                if (isLinear) m_radioLeadLinear->setChecked(true);
                else m_radioLeadCircular->setChecked(true);
                m_spinLeadEntryAngle->setValue(l.value("entry_angle", 45.0));
                m_spinLeadExitAngle->setValue(l.value("exit_angle", 45.0));
                m_chkLeadRamp->setChecked(l.value("ramp", false));
                writeUnitMm(m_spinLeadRadius, l.value("radius", 5.0));
                m_chkLeadAutoPlacement->setChecked(l.value("auto_placement", true));
            } else {
                m_chkLeadInOut->setChecked(false);
            }

            if (j.contains("ramping") && j["ramping"].is_object()) {
                const auto& r = j["ramping"];
                m_chkRamping->setChecked(r.value("enabled", false));
                std::string typeStr = r.value("type", "zigzag");
                if (typeStr == "spiral") m_radioRampSpiral->setChecked(true);
                else if (typeStr == "smooth") m_radioRampSmooth->setChecked(true);
                else m_radioRampZigZag->setChecked(true);

                m_chkRampAngle->setChecked(r.value("use_max_angle", true));
                m_spinRampAngle->setValue(r.value("max_angle", 10.0));
                m_chkRampMaxLength->setChecked(r.value("use_max_length", true));
                writeUnitMm(m_spinRampMaxLength, r.value("max_length", 10.0));
                m_chkRampMinLength->setChecked(r.value("use_min_length", true));
                writeUnitMm(m_spinRampMinLength, r.value("min_length", 0.0));
                m_chkRampStartHeight->setChecked(r.value("use_start_height", true));
                writeUnitMm(m_spinRampStartHeight, r.value("start_height", 1.0));
                writeUnitMm(m_spinRampFeedRate, r.value("feed_rate", 800.0));
            } else {
                m_chkRamping->setChecked(false);
                writeUnitMm(m_spinRampFeedRate, 800.0);
            }

            if (j.contains("holding_tabs") && j["holding_tabs"].is_object()) {
                const auto& h = j["holding_tabs"];
                m_chkHoldingTabs->setChecked(h.value("enabled", false));
                writeUnitMm(m_spinTabWidth, h.value("width", 10.0));
                writeUnitMm(m_spinTabThickness, h.value("thickness", 1.5));
                m_comboTabType->setCurrentIndex(h.value("is_3d", true) ? 0 : 1);
                m_comboTabDistribution->setCurrentIndex(h.value("distribution", 0));
                updateHoldingTabsUIState();
                const double distVal = h.value("dist_value", 4.0);
                if (m_comboTabDistribution->currentIndex() != 0) writeUnitMm(m_spinTabDistValue, distVal);
                else m_spinTabDistValue->setValue(distVal);
                m_chkTabStopAtStart->setChecked(h.value("on_start_point", false));
            } else {
                m_chkHoldingTabs->setChecked(false);
            }

            if (j.contains("sequence") && j["sequence"].is_object()) {
                const auto& sj = j["sequence"];
                cam::CutSequenceParams seq;
                std::string mStr = sj.value("mode", "optimise");
                if (mStr == "text_order") seq.mode = cam::CutSequenceMode::TextOrder;
                else if (mStr == "left_to_right") seq.mode = cam::CutSequenceMode::LeftToRight;
                else if (mStr == "right_to_left") seq.mode = cam::CutSequenceMode::RightToLeft;
                else if (mStr == "bottom_to_top") seq.mode = cam::CutSequenceMode::BottomToTop;
                else if (mStr == "top_to_bottom") seq.mode = cam::CutSequenceMode::TopToBottom;
                else if (mStr == "spiral_out") seq.mode = cam::CutSequenceMode::SpiralOut;
                else if (mStr == "spiral_in") seq.mode = cam::CutSequenceMode::SpiralIn;
                else if (mStr == "manual") { seq.mode = cam::CutSequenceMode::Manual; seq.manualMode = true; }
                else seq.mode = cam::CutSequenceMode::Optimise;
                seq.lockStartPoints = sj.value("lock_start_points", true);
                setCutSequenceParams(seq);
            } else {
                setCutSequenceParams(cam::CutSequenceParams{});
            }
        } catch (...) {
            m_chkLeadInOut->setChecked(false);
            m_chkRamping->setChecked(false);
            m_chkHoldingTabs->setChecked(false);
            setCutSequenceParams(cam::CutSequenceParams{});
        }
    } else {
        m_chkLeadInOut->setChecked(false);
        m_chkRamping->setChecked(false);
        m_chkHoldingTabs->setChecked(false);
        setCutSequenceParams(cam::CutSequenceParams{});
    }
    updateRampingUIState();
    updateHoldingTabsUIState();

    updateToolCollapsibleText();
    updateSpecialCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    updateCutSequenceUIState();
    updateCutSequenceCollapsibleText();
}

void ToolpathSettingsDock::updatePocketUIState() {
    if (!m_comboPocketStrategy) return;
    const auto strat = static_cast<cam::PocketStrategy>(m_comboPocketStrategy->currentData().toInt());
    const bool isOffset = (strat == cam::PocketStrategy::Offset);
    const bool isRaster = (strat == cam::PocketStrategy::Raster);

    if (m_pocketOffsetDetails) m_pocketOffsetDetails->setVisible(isOffset);
    if (m_pocketRasterDetails) m_pocketRasterDetails->setVisible(isRaster);

    if (m_radioRampSpiral) {
        m_radioRampSpiral->setVisible(!isRaster);
        if (isRaster && m_radioRampSpiral->isChecked()) {
            if (m_radioRampZigZag) m_radioRampZigZag->setChecked(true);
        }
    }

    const bool profileOn = m_chkPocketProfilePass && m_chkPocketProfilePass->isChecked();
    if (m_chkPocketProfileFeed) m_chkPocketProfileFeed->setEnabled(profileOn);
    if (m_spinPocketProfileFeed) m_spinPocketProfileFeed->setEnabled(profileOn && m_chkPocketProfileFeed && m_chkPocketProfileFeed->isChecked());

    updateRampingUIState();
}

void ToolpathSettingsDock::setStrategyMode(cam::ToolpathStrategy strategy) {
    m_strategy = strategy;
    const bool isDrilling = (strategy == cam::ToolpathStrategy::Drilling);
    const bool isPocket = (strategy == cam::ToolpathStrategy::Pocket2D);
    const bool isVCarve = (strategy == cam::ToolpathStrategy::VCarve);
    const bool isProfile = (strategy == cam::ToolpathStrategy::Profile2D);
    const bool isRelief = (strategy == cam::ToolpathStrategy::Relief3D);
    const bool isRoughing = (strategy == cam::ToolpathStrategy::ZLevelRoughing);
    const bool isFeature = (strategy == cam::ToolpathStrategy::FeatureMachining);
    const bool isRoundover = (strategy == cam::ToolpathStrategy::Roundover2D);

    QString title = tr("2D Profile Toolpath");
    if (isPocket) title = tr("2D Pocket Toolpath");
    else if (isVCarve) title = tr("V-Bit Carving Toolpath");
    else if (isDrilling) title = tr("Drilling Toolpath");
    else if (isRelief) title = tr("3D Relief Machining");
    else if (isRoughing) title = tr("3D Z-Level Roughing");
    else if (isFeature) title = tr("3D Feature Machining");
    else if (isRoundover) title = tr("2D Edge Roundover / Moulding");
    setWindowTitle(title);
    auto* titleBar = qobject_cast<DockTitleBarWidget*>(titleBarWidget());
    if (titleBar) titleBar->setTitleText(title);

    if (m_profileSectionHeader) m_profileSectionHeader->setVisible(isProfile);
    if (m_profileBodySide) m_profileBodySide->setVisible(isProfile);
    if (m_roundoverSectionHeader) m_roundoverSectionHeader->setVisible(isRoundover);
    if (m_roundoverBody) m_roundoverBody->setVisible(isRoundover);
    if (m_pocketSectionHeader) m_pocketSectionHeader->setVisible(isPocket);
    if (m_pocketBodySide) m_pocketBodySide->setVisible(isPocket);
    if (m_drillingSectionHeader) m_drillingSectionHeader->setVisible(isDrilling);
    if (m_drillingBody) m_drillingBody->setVisible(isDrilling);
    if (m_reliefAreaSectionHeader) m_reliefAreaSectionHeader->setVisible(isRelief);
    if (m_reliefAreaBody) m_reliefAreaBody->setVisible(isRelief);
    if (m_reliefFinishingSectionHeader) m_reliefFinishingSectionHeader->setVisible(isRelief);
    if (m_reliefFinishingBody) m_reliefFinishingBody->setVisible(isRelief);

    if (m_roughReliefSectionHeader) m_roughReliefSectionHeader->setVisible(isRoughing);
    if (m_roughReliefBody) m_roughReliefBody->setVisible(isRoughing);
    if (m_roughAreaSectionHeader) m_roughAreaSectionHeader->setVisible(isRoughing);
    if (m_roughAreaBody) m_roughAreaBody->setVisible(isRoughing);
    if (m_roughLayersSectionHeader) m_roughLayersSectionHeader->setVisible(isRoughing);
    if (m_roughLayersBody) m_roughLayersBody->setVisible(isRoughing);
    if (m_roughStrategySectionHeader) m_roughStrategySectionHeader->setVisible(isRoughing);
    if (m_roughStrategyBody) m_roughStrategyBody->setVisible(isRoughing);

    if (m_featTypeSectionHeader) m_featTypeSectionHeader->setVisible(isFeature);
    if (m_featTypeBody) m_featTypeBody->setVisible(isFeature);
    if (m_featZPassesSectionHeader) m_featZPassesSectionHeader->setVisible(isFeature);
    if (m_featZPassesBody) m_featZPassesBody->setVisible(isFeature);
    if (m_featOptionsSectionHeader) m_featOptionsSectionHeader->setVisible(isFeature);
    if (m_featOptionsBody) m_featOptionsBody->setVisible(isFeature);
    if (!isFeature) {
        if (m_featPositiveSectionHeader) m_featPositiveSectionHeader->setVisible(false);
        if (m_featPositiveBody) m_featPositiveBody->setVisible(false);
        if (m_featCutSectionHeader) m_featCutSectionHeader->setVisible(false);
        if (m_featCutBody) m_featCutBody->setVisible(false);
    }

    const bool showCuttingDepths = (!isRelief && !isRoughing && !isFeature);
    if (m_cuttingDepthsSectionHeader) m_cuttingDepthsSectionHeader->setVisible(showCuttingDepths);
    if (m_cuttingDepthsBody) m_cuttingDepthsBody->setVisible(showCuttingDepths);

    // Cutting Depths: Finish Depth is for Profile, Pocket, Drilling, and Roundover; V-Carve uses Max Depth limit
    if (m_spinFinishDepth) {
        m_spinFinishDepth->setVisible(!isVCarve && !isRelief && !isRoughing && !isFeature);
        m_spinFinishDepth->setEnabled(!(isRoundover && m_chkRoundoverAutoDepth && m_chkRoundoverAutoDepth->isChecked()));
        if (m_spinFinishDepth->parentWidget() && m_spinFinishDepth->parentWidget()->layout()) {
            if (auto* form = qobject_cast<QFormLayout*>(m_spinFinishDepth->parentWidget()->layout())) {
                if (auto* lbl = form->labelForField(m_spinFinishDepth)) {
                    lbl->setVisible(!isVCarve && !isRelief && !isRoughing && !isFeature);
                }
            }
        }
    }
    if (m_spinPlungeClearance) {
        m_spinPlungeClearance->setVisible(isDrilling);
        if (m_spinPlungeClearance->parentWidget() && m_spinPlungeClearance->parentWidget()->layout()) {
            if (auto* form = qobject_cast<QFormLayout*>(m_spinPlungeClearance->parentWidget()->layout())) {
                if (auto* lbl = form->labelForField(m_spinPlungeClearance)) {
                    lbl->setVisible(isDrilling);
                }
            }
        }
    }
    if (m_vcarveDepthContainer) m_vcarveDepthContainer->setVisible(isVCarve);

    // V-Carve Info section
    if (m_vcarveInfoSectionHeader) m_vcarveInfoSectionHeader->setVisible(isVCarve);
    if (m_vcarveInfoContainer) m_vcarveInfoContainer->setVisible(isVCarve);

    // Cut Sequence section: visible for Profile, V-Carve, Drilling, 3D Feature Machining, and Edge Roundover
    const bool showCutSequence = (isProfile || isVCarve || isDrilling || isFeature || isRoundover);
    if (m_cutSequenceSectionHeader) m_cutSequenceSectionHeader->setVisible(showCutSequence);
    if (m_btnCutSequenceCollapsible) m_btnCutSequenceCollapsible->setVisible(showCutSequence);
    if (m_cutSequenceContainer) m_cutSequenceContainer->setVisible(showCutSequence && m_cutSequenceContainer->isVisible());

    // In Pocket, VCarve, Drilling, Relief, and Roughing modes, tool direction row is hidden (handled by strategy)
    if (m_toolDirectionContainer) m_toolDirectionContainer->setVisible(isProfile || isRoundover);

    // Final Pass Feed Rate is only applicable to 2D Profile
    if (m_finalPassFeedContainer) m_finalPassFeedContainer->setVisible(isProfile);

    // Special moves (Lead In/Out, Ramping, Tabs) only for Profile (Ramping also in Pocket, Relief, and Roughing)
    if (m_chkLeadInOut) m_chkLeadInOut->setVisible(isProfile);
    if (m_leadInOutContainer) m_leadInOutContainer->setVisible(isProfile && m_chkLeadInOut->isChecked());
    if (m_chkHoldingTabs) m_chkHoldingTabs->setVisible(isProfile);
    if (m_holdingTabsContainer) m_holdingTabsContainer->setVisible(isProfile && m_chkHoldingTabs->isChecked());

    // Collapsible Special Moves header and body: hidden in VCarve, Drilling, and Roundover (uses clear arc leads)
    const bool showSpecialMoves = (isProfile || isPocket || isRelief || isRoughing);
    if (m_btnSpecialCollapsible) m_btnSpecialCollapsible->setVisible(showSpecialMoves);
    if (m_specialBodyContainer) m_specialBodyContainer->setVisible(showSpecialMoves && m_specialBodyContainer->isVisible());

    if (m_editingId == 0) {
        if (isPocket) {
            m_txtName->setText(tr("2D Pocket 1"));
        } else if (isVCarve) {
            m_txtName->setText(tr("V-Bit Carve 1"));
        } else if (isDrilling) {
            m_txtName->setText(tr("Drilling 1"));
        } else if (isRelief) {
            m_txtName->setText(tr("Relief 1"));
        } else if (isRoughing) {
            m_txtName->setText(tr("Roughing 1"));
        } else if (isFeature) {
            m_txtName->setText(tr("Feature 1"));
        } else if (isRoundover) {
            m_txtName->setText(tr("Edge Roundover 1"));
        } else {
            m_txtName->setText(tr("Outside Profile"));
        }
    }

    if (isProfile) {
        updateProfileUIState();
    } else if (isRoundover) {
        updateRoundoverUIState();
    } else if (isPocket) {
        updatePocketUIState();
    } else if (isDrilling) {
        updateDrillingUIState();
    } else if (isVCarve) {
        updateLimitDepthDisplay();
    } else if (isRelief) {
        updateReliefUIState();
    } else if (isRoughing) {
        updateRoughingUIState();
        calculateRoughingSlices();
    } else if (isFeature) {
        updateFeatureUIState();
    }
    updateToolCollapsibleText();
    updateRampingUIState();
}

cam::PocketParams ToolpathSettingsDock::collectPocketParams() const {
    cam::PocketParams p;
    if (m_comboPocketStrategy) {
        p.strategy = static_cast<cam::PocketStrategy>(m_comboPocketStrategy->currentData().toInt());
    } else {
        p.strategy = cam::PocketStrategy::Offset;
    }

    if (m_comboPocketDirection) {
        p.direction = static_cast<cam::PocketDirection>(m_comboPocketDirection->currentData().toInt());
    }
    if (m_comboPocketStartPoint) {
        p.startPoint = static_cast<cam::PocketStartPoint>(m_comboPocketStartPoint->currentData().toInt());
    }
    if (m_spinPocketRasterAngle) {
        p.rasterAngle = m_spinPocketRasterAngle->value();
    }
    if (m_chkPocketProfilePass) {
        p.profilePass = m_chkPocketProfilePass->isChecked();
    }
    if (m_chkStayDown) {
        p.stayDown = m_chkStayDown->isChecked();
    }
    if (p.strategy == cam::PocketStrategy::AdaptiveOffset) {
        p.stepoverDistance = (m_selectedTool.stepover > 0.0) ? m_selectedTool.stepover : (m_selectedTool.diameter * 0.4);
        p.trochoidStepoverDistance = p.stepoverDistance;
        p.stayDownFastFeedRate = m_selectedTool.feedRate;
        p.nonCuttingFeedRate = m_selectedTool.feedRate;
    }
    if (m_chkPocketProfileFeed) {
        p.profilePassCustomFeed = m_chkPocketProfileFeed->isChecked();
    }
    if (m_spinPocketProfileFeed) {
        p.profilePassFeedRate = readUnitMm(m_spinPocketProfileFeed);
    }
    if (m_spinPocketAllowance) {
        p.allowance = readUnitMm(m_spinPocketAllowance);
    }
    if (m_spinPocketTolerance) {
        p.tolerance = readUnitMm(m_spinPocketTolerance);
    }
    p.trochoidStepoverPercent = m_loadedTrochoidStepoverPercent;
    if (m_loadedNonCuttingFeed > 0.0) {
        p.nonCuttingFeedRate = m_loadedNonCuttingFeed;
    }

    if (m_spinStartDepth) p.startDepth = readUnitMm(m_spinStartDepth);
    if (m_spinFinishDepth) p.targetDepth = -std::abs(readUnitMm(m_spinFinishDepth));
    if (m_spinSafeZ) p.safeZ = readUnitMm(m_spinSafeZ);
    if (m_spinHomeX) p.homeX = readUnitMm(m_spinHomeX);
    if (m_spinHomeY) p.homeY = readUnitMm(m_spinHomeY);
    if (m_spinHomeZ) p.homeZ = readUnitMm(m_spinHomeZ);

    if (m_spinStepdown) p.stepdown = readUnitMm(m_spinStepdown);
    if (m_spinStepover) {
        p.stepoverDistance = readUnitMm(m_spinStepover);
        if (m_selectedTool.diameter > 0.0) {
            p.stepoverPercent = (p.stepoverDistance / m_selectedTool.diameter) * 100.0;
        }
    }
    if (m_spinFeedRate) p.feedRate = readUnitMm(m_spinFeedRate);
    if (m_spinPlungeRate) p.plungeRate = readUnitMm(m_spinPlungeRate);
    if (m_spinSpindleRpm) p.spindleSpeed = m_spinSpindleRpm->value();
    if (m_spinToolNumber) p.toolNumber = m_spinToolNumber->value();

    p.helicalRampRadius = m_loadedHelicalRampRadius;
    if (m_spinRampAngle) {
        p.helicalRampAngle = m_spinRampAngle->value();
    }
    if (m_spinRampFeedRate) {
        p.helicalPlungeFeedRate = readUnitMm(m_spinRampFeedRate);
    }

    if (m_chkRamping) {
        p.addRamping = m_chkRamping->isChecked();
        p.ramp.enabled = p.addRamping;
        if (m_radioRampSpiral && m_radioRampSpiral->isChecked()) p.ramp.type = cam::RampType::Spiral;
        else if (m_radioRampSmooth && m_radioRampSmooth->isChecked()) p.ramp.type = cam::RampType::Smooth;
        else p.ramp.type = cam::RampType::ZigZag;

        p.ramp.useMaxAngle = m_chkRampAngle ? m_chkRampAngle->isChecked() : true;
        if (m_spinRampAngle) {
            p.ramp.maxAngle = m_spinRampAngle->value();
            p.helicalRampAngle = m_spinRampAngle->value();
        }
        p.ramp.useMaxLength = m_chkRampMaxLength ? m_chkRampMaxLength->isChecked() : true;
        if (m_spinRampMaxLength) p.ramp.maxLength = readUnitMm(m_spinRampMaxLength);
        p.ramp.useMinLength = m_chkRampMinLength ? m_chkRampMinLength->isChecked() : true;
        if (m_spinRampMinLength) p.ramp.minLength = readUnitMm(m_spinRampMinLength);
        p.ramp.useStartHeight = m_chkRampStartHeight ? m_chkRampStartHeight->isChecked() : true;
        if (m_spinRampStartHeight) p.ramp.startHeight = readUnitMm(m_spinRampStartHeight);
        if (m_spinRampFeedRate) {
            p.helicalPlungeFeedRate = readUnitMm(m_spinRampFeedRate);
        }
    }

    return p;
}

void ToolpathSettingsDock::loadFromPocketToolpath(const cam::Toolpath& tp) {
    setStrategyMode(cam::ToolpathStrategy::Pocket2D);
    m_editingId = tp.id;
    m_originalName = QString::fromStdString(tp.name);
    m_txtName->setText(m_originalName);

    m_selectedTool = tp.tool;
    m_hasTool = (tp.tool.diameter > 0.0);
    updateToolUi(m_selectedTool);

    writeUnitMm(m_spinStartDepth, tp.startDepth);
    writeUnitMm(m_spinFinishDepth, std::abs(tp.targetDepth - tp.startDepth));
    writeUnitMm(m_spinSafeZ, tp.safeZ > 0.0 ? tp.safeZ : 5.0);
    writeUnitMm(m_spinTolerance, tp.tolerance > 0.0 ? tp.tolerance : 0.010);

    writeUnitMm(m_spinHomeX, tp.homeX);
    writeUnitMm(m_spinHomeY, tp.homeY);
    writeUnitMm(m_spinHomeZ, tp.homeZ > 0.0 ? tp.homeZ : 10.0);

    if (tp.stepdown > 0.0) writeUnitMm(m_spinStepdown, tp.stepdown);
    if (tp.stepover > 0.0) writeUnitMm(m_spinStepover, tp.stepover);
    if (tp.feedRate > 0.0) writeUnitMm(m_spinFeedRate, tp.feedRate);
    if (tp.plungeRate > 0.0) writeUnitMm(m_spinPlungeRate, tp.plungeRate);
    if (tp.spindleSpeed > 0.0) m_spinSpindleRpm->setValue(tp.spindleSpeed);
    m_spinToolNumber->setValue(tp.tool.toolNumber);

    if (!tp.extraParamsJson.empty()) {
        try {
            auto j = nlohmann::json::parse(tp.extraParamsJson);
            if (j.contains("pocket") && j["pocket"].is_object()) {
                const auto& pj = j["pocket"];
                std::string strat = pj.value("strategy", "offset");
                int stratIdx = 0;
                if (strat == "raster") {
                    stratIdx = m_comboPocketStrategy->findData(static_cast<int>(cam::PocketStrategy::Raster));
                } else {
                    stratIdx = m_comboPocketStrategy->findData(static_cast<int>(cam::PocketStrategy::Offset));
                }
                if (stratIdx >= 0 && m_comboPocketStrategy) {
                    m_comboPocketStrategy->setCurrentIndex(stratIdx);
                }

                std::string dir = pj.value("direction", "climb");
                int dirIdx = (dir == "conventional") ? 1 : 0;
                m_comboPocketDirection->setCurrentIndex(dirIdx);

                std::string sp = pj.value("start_point", "inside");
                int spIdx = (sp == "outside") ? 1 : 0;
                m_comboPocketStartPoint->setCurrentIndex(spIdx);

                m_spinPocketRasterAngle->setValue(pj.value("raster_angle", 0.0));
                m_chkPocketProfilePass->setChecked(pj.value("profile_pass", true));
                m_chkStayDown->setChecked(pj.value("stay_down", true));

                m_chkPocketProfileFeed->setChecked(pj.value("profile_pass_custom_feed", false));
                writeUnitMm(m_spinPocketProfileFeed, pj.value("profile_pass_feed_rate", 1000.0));
                writeUnitMm(m_spinPocketAllowance, pj.value("allowance", 0.0));
                writeUnitMm(m_spinPocketTolerance, pj.value("tolerance", 0.010));
                m_loadedTrochoidStepoverPercent = pj.value("trochoid_stepover_percent", pj.value("adaptive_stepover_percent", 20.0));
                m_loadedNonCuttingFeed = pj.value("non_cutting_feed", pj.value("stay_down_feed", 0.0));
                m_loadedHelicalRampRadius = pj.value("helical_ramp_radius", 0.0);
                if (pj.contains("helical_ramp_angle") && m_spinRampAngle) {
                    m_spinRampAngle->setValue(pj.value("helical_ramp_angle", 2.5));
                }
                if (pj.contains("helical_plunge_feed") && m_spinRampFeedRate) {
                    writeUnitMm(m_spinRampFeedRate, pj.value("helical_plunge_feed", 800.0));
                }
            }

            if (j.contains("ramping") && j["ramping"].is_object()) {
                const auto& r = j["ramping"];
                m_chkRamping->setChecked(r.value("enabled", false));
                std::string typeStr = r.value("type", "zigzag");
                if (typeStr == "spiral") m_radioRampSpiral->setChecked(true);
                else if (typeStr == "smooth") m_radioRampSmooth->setChecked(true);
                else m_radioRampZigZag->setChecked(true);

                m_chkRampAngle->setChecked(r.value("use_max_angle", true));
                m_spinRampAngle->setValue(r.value("max_angle", 10.0));
                m_chkRampMaxLength->setChecked(r.value("use_max_length", true));
                writeUnitMm(m_spinRampMaxLength, r.value("max_length", 10.0));
                m_chkRampMinLength->setChecked(r.value("use_min_length", true));
                writeUnitMm(m_spinRampMinLength, r.value("min_length", 0.0));
                m_chkRampStartHeight->setChecked(r.value("use_start_height", true));
                writeUnitMm(m_spinRampStartHeight, r.value("start_height", 1.0));
                if (m_spinRampFeedRate) {
                    const double defaultRampFeed = (j.contains("pocket") && j["pocket"].is_object())
                        ? j["pocket"].value("helical_plunge_feed", 800.0) : 800.0;
                    writeUnitMm(m_spinRampFeedRate, r.value("feed_rate", defaultRampFeed));
                }
            } else {
                m_chkRamping->setChecked(false);
                if (m_spinRampFeedRate) {
                    const double defaultRampFeed = (j.contains("pocket") && j["pocket"].is_object())
                        ? j["pocket"].value("helical_plunge_feed", 800.0) : 800.0;
                    writeUnitMm(m_spinRampFeedRate, defaultRampFeed);
                }
            }
        } catch (...) {
            // ignore JSON error
        }
    } else {
        if (m_comboPocketStrategy) m_comboPocketStrategy->setCurrentIndex(0);
        m_comboPocketDirection->setCurrentIndex(0);
        m_comboPocketStartPoint->setCurrentIndex(0);
        m_spinPocketRasterAngle->setValue(0.0);
        m_chkPocketProfilePass->setChecked(true);
        m_chkStayDown->setChecked(true);
        m_chkPocketProfileFeed->setChecked(false);
        writeUnitMm(m_spinPocketProfileFeed, 1000.0);
        writeUnitMm(m_spinPocketAllowance, 0.0);
        writeUnitMm(m_spinPocketTolerance, 0.010);
        m_loadedTrochoidStepoverPercent = 20.0;
        m_loadedNonCuttingFeed = 0.0;
        m_chkRamping->setChecked(false);
        writeUnitMm(m_spinRampFeedRate, 800.0);
    }
    updateRampingUIState();
    updatePocketUIState();

    updateToolCollapsibleText();
    updateSpecialCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    m_btnCalculateNow->setText(tr("Update Now"));
}

void ToolpathSettingsDock::updateToolUi(const db::ToolDefinition& tool) {
    m_hasTool = true;
    m_selectedTool = tool;
    const double outerDia = tool.effectiveOuterDiameter();
    if (m_lblToolName) {
        const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
        m_lblToolName->setText(QStringLiteral("<b>%1</b> (%2%3)")
            .arg(QString::fromStdString(tool.name))
            .arg(core::AppSettings::mmToUnit(outerDia, m_displayUnit), 0, 'f', dec)
            .arg(core::AppSettings::suffixForUnit(m_displayUnit)));
    }
    writeUnitMm(m_spinStepover, tool.stepover > 0 ? tool.stepover : (outerDia * 0.4));
    writeUnitMm(m_spinStepdown, tool.stepdown > 0 ? tool.stepdown : 3.0);
    writeUnitMm(m_spinFeedRate, tool.feedRate > 0 ? tool.feedRate : 2000.0);
    writeUnitMm(m_spinPlungeRate, tool.plungeRate > 0 ? tool.plungeRate : 800.0);
    if (m_spinSpindleRpm) m_spinSpindleRpm->setValue(tool.spindleSpeed > 0 ? tool.spindleSpeed : 19200.0);
    if (m_spinToolNumber) m_spinToolNumber->setValue(tool.toolNumber > 0 ? tool.toolNumber : 1);

    if (m_strategy == cam::ToolpathStrategy::Roundover2D) {
        updateRoundoverUIState();
    }
    updateToolCollapsibleText();
}

void ToolpathSettingsDock::updateToolCollapsibleText() {
    if (!m_btnToolCollapsible || !m_toolBodyContainer) return;
    const bool open = m_toolBodyContainer->isVisible();
    QString toolName = m_hasTool ? QString::fromStdString(m_selectedTool.name) : tr("No tool selected");
    QString prefix = tr("Profiling Tool");
    if (m_strategy == cam::ToolpathStrategy::Pocket2D) prefix = tr("Pocket Tool");
    else if (m_strategy == cam::ToolpathStrategy::VCarve) prefix = tr("V-Bit Tool");
    else if (m_strategy == cam::ToolpathStrategy::Drilling) prefix = tr("Drill Tool");
    else if (m_strategy == cam::ToolpathStrategy::Relief3D) prefix = tr("Finishing Tool");
    else if (m_strategy == cam::ToolpathStrategy::ZLevelRoughing) prefix = tr("Roughing Tool");
    else if (m_strategy == cam::ToolpathStrategy::FeatureMachining) prefix = tr("Feature Tool");
    else if (m_strategy == cam::ToolpathStrategy::Roundover2D) prefix = tr("Moulding Tool");

    if (open) {
        m_btnToolCollapsible->setText(tr("%1: %2  ▲").arg(prefix, toolName));
    } else {
        if (m_hasTool) {
            const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
            m_btnToolCollapsible->setText(tr("%1: %2 (D %3%4)  ▼")
                .arg(prefix, toolName)
                .arg(core::AppSettings::mmToUnit(m_selectedTool.effectiveOuterDiameter(), m_displayUnit), 0, 'f', dec)
                .arg(core::AppSettings::suffixForUnit(m_displayUnit)));
        } else {
            m_btnToolCollapsible->setText(tr("%1: No tool selected  ▼").arg(prefix));
        }
    }
}

void ToolpathSettingsDock::updateSpecialCollapsibleText() {
    if (!m_btnSpecialCollapsible || !m_specialBodyContainer) return;
    const bool open = m_specialBodyContainer->isVisible();
    if (open) {
        m_btnSpecialCollapsible->setText(tr("Special Moves & Holding Tabs  ▲"));
    } else {
        QString summary;
        if (m_chkLeadInOut && m_chkLeadInOut->isChecked()) summary += tr("Lead ");
        if (m_chkRamping && m_chkRamping->isChecked()) summary += tr("Ramp ");
        if (m_chkHoldingTabs && m_chkHoldingTabs->isChecked()) summary += tr("Tabs ");
        if (summary.isEmpty()) summary = tr("Off");
        m_btnSpecialCollapsible->setText(tr("Special Moves: %1  ▼").arg(summary.trimmed()));
    }
}

void ToolpathSettingsDock::updateProfileUIState() {
    if (!m_comboSide) return;
    const auto side = static_cast<cam::ProfileSide>(m_comboSide->currentData().toInt());
    const bool isAlong = (side == cam::ProfileSide::Along);

    if (m_spinAllowance) m_spinAllowance->setEnabled(!isAlong);
    if (m_chkSharpCorners) m_chkSharpCorners->setEnabled(!isAlong);

    if (isAlong) {
        if (m_chkFinalPassThickness) m_chkFinalPassThickness->setEnabled(false);
        if (m_spinFinalPassThickness) m_spinFinalPassThickness->setEnabled(false);
        if (m_chkFinalPassAllowance) m_chkFinalPassAllowance->setEnabled(false);
        if (m_spinFinalPassAllowance) m_spinFinalPassAllowance->setEnabled(false);
        if (m_chkFinalPassFeed) m_chkFinalPassFeed->setEnabled(false);
        if (m_spinFinalPassFeed) m_spinFinalPassFeed->setEnabled(false);
    } else {
        if (m_chkFinalPassThickness) m_chkFinalPassThickness->setEnabled(true);
        if (m_spinFinalPassThickness) m_spinFinalPassThickness->setEnabled(m_chkFinalPassThickness && m_chkFinalPassThickness->isChecked());
        if (m_chkFinalPassAllowance) m_chkFinalPassAllowance->setEnabled(true);
        if (m_spinFinalPassAllowance) m_spinFinalPassAllowance->setEnabled(m_chkFinalPassAllowance && m_chkFinalPassAllowance->isChecked());

        const bool hasFinal = (m_chkFinalPassThickness && m_chkFinalPassThickness->isChecked()) ||
                              (m_chkFinalPassAllowance && m_chkFinalPassAllowance->isChecked());
        if (m_chkFinalPassFeed) m_chkFinalPassFeed->setEnabled(hasFinal);
        if (m_spinFinalPassFeed) m_spinFinalPassFeed->setEnabled(hasFinal && m_chkFinalPassFeed && m_chkFinalPassFeed->isChecked());
    }
}

void ToolpathSettingsDock::updateRampingUIState() {
    if (!m_radioRampSpiral || !m_radioRampZigZag || !m_radioRampSmooth) return;

    const bool isPocket = (m_strategy == cam::ToolpathStrategy::Pocket2D);

    if (isPocket) {
        // Pocket Clearance Ramping:
        // Pocket helical / zigzag descent is governed strictly by Ramp Angle and Ramp Feed Rate.
        // Max Length, Min Length, and Start Height are not applicable to area clearance plunges.
        if (m_rampingFieldsContainer) m_rampingFieldsContainer->setEnabled(true);
        if (m_chkRampAngle) { m_chkRampAngle->setEnabled(true); }
        if (m_spinRampAngle) m_spinRampAngle->setEnabled(m_chkRampAngle && m_chkRampAngle->isChecked());

        if (m_chkRampMaxLength) m_chkRampMaxLength->setEnabled(false);
        if (m_spinRampMaxLength) m_spinRampMaxLength->setEnabled(false);
        if (m_chkRampMinLength) m_chkRampMinLength->setEnabled(false);
        if (m_spinRampMinLength) m_spinRampMinLength->setEnabled(false);
        if (m_rampStartHeightRow) m_rampStartHeightRow->setEnabled(false);
        if (m_chkRampStartHeight) m_chkRampStartHeight->setEnabled(false);
        if (m_spinRampStartHeight) m_spinRampStartHeight->setEnabled(false);

        if (m_rampFeedRow) m_rampFeedRow->setEnabled(true);
        if (m_spinRampFeedRate) m_spinRampFeedRate->setEnabled(true);
        return;
    }

    if (m_radioRampSpiral->isChecked()) {
        if (m_rampingFieldsContainer) m_rampingFieldsContainer->setEnabled(true);
        if (m_chkRampAngle) { m_chkRampAngle->setEnabled(true); m_chkRampAngle->setChecked(true); }
        if (m_spinRampAngle) m_spinRampAngle->setEnabled(true);
        if (m_chkRampMaxLength) m_chkRampMaxLength->setEnabled(false);
        if (m_spinRampMaxLength) m_spinRampMaxLength->setEnabled(false);
        if (m_chkRampMinLength) m_chkRampMinLength->setEnabled(false);
        if (m_spinRampMinLength) m_spinRampMinLength->setEnabled(false);
        if (m_rampStartHeightRow) m_rampStartHeightRow->setEnabled(false);
        if (m_chkRampStartHeight) m_chkRampStartHeight->setEnabled(false);
        if (m_spinRampStartHeight) m_spinRampStartHeight->setEnabled(false);
        if (m_rampFeedRow) m_rampFeedRow->setEnabled(true);
        if (m_spinRampFeedRate) m_spinRampFeedRate->setEnabled(true);
    } else if (m_radioRampZigZag->isChecked()) {
        if (m_rampingFieldsContainer) m_rampingFieldsContainer->setEnabled(true);
        if (m_chkRampAngle) m_chkRampAngle->setEnabled(true);
        if (m_spinRampAngle) m_spinRampAngle->setEnabled(m_chkRampAngle && m_chkRampAngle->isChecked());
        if (m_chkRampMaxLength) m_chkRampMaxLength->setEnabled(true);
        if (m_spinRampMaxLength) m_spinRampMaxLength->setEnabled(m_chkRampMaxLength && m_chkRampMaxLength->isChecked());
        if (m_chkRampMinLength) m_chkRampMinLength->setEnabled(true);
        if (m_spinRampMinLength) m_spinRampMinLength->setEnabled(m_chkRampMinLength && m_chkRampMinLength->isChecked());
        if (m_rampStartHeightRow) m_rampStartHeightRow->setEnabled(true);
        if (m_chkRampStartHeight) m_chkRampStartHeight->setEnabled(true);
        if (m_spinRampStartHeight) m_spinRampStartHeight->setEnabled(m_chkRampStartHeight && m_chkRampStartHeight->isChecked());
        if (m_rampFeedRow) m_rampFeedRow->setEnabled(true);
        if (m_spinRampFeedRate) m_spinRampFeedRate->setEnabled(true);
    } else if (m_radioRampSmooth->isChecked()) {
        if (m_rampingFieldsContainer) m_rampingFieldsContainer->setEnabled(true);
        if (m_chkRampAngle) m_chkRampAngle->setEnabled(true);
        if (m_spinRampAngle) m_spinRampAngle->setEnabled(m_chkRampAngle && m_chkRampAngle->isChecked());
        if (m_chkRampMaxLength) m_chkRampMaxLength->setEnabled(true);
        if (m_spinRampMaxLength) m_spinRampMaxLength->setEnabled(m_chkRampMaxLength && m_chkRampMaxLength->isChecked());
        if (m_chkRampMinLength) m_chkRampMinLength->setEnabled(true);
        if (m_spinRampMinLength) m_spinRampMinLength->setEnabled(m_chkRampMinLength && m_chkRampMinLength->isChecked());
        // Start Height is disabled in Smooth mode (canonical CAD/CAM behavior)
        if (m_rampStartHeightRow) m_rampStartHeightRow->setEnabled(false);
        if (m_chkRampStartHeight) m_chkRampStartHeight->setEnabled(false);
        if (m_spinRampStartHeight) m_spinRampStartHeight->setEnabled(false);
        if (m_rampFeedRow) m_rampFeedRow->setEnabled(true);
        if (m_spinRampFeedRate) m_spinRampFeedRate->setEnabled(true);
    }
}

void ToolpathSettingsDock::updateHoldingTabsUIState() {
    if (!m_radioTabAutoAdd || !m_radioTabUpdate) return;
    const bool isAuto = m_radioTabAutoAdd->isChecked();
    if (m_comboTabDistribution) m_comboTabDistribution->setEnabled(isAuto);
    if (m_spinTabDistValue) m_spinTabDistValue->setEnabled(isAuto);
    if (m_chkTabStopAtStart) m_chkTabStopAtStart->setEnabled(isAuto);
    if (m_btnTabAdd) m_btnTabAdd->setVisible(isAuto);
    if (m_btnTabUpdateAll) m_btnTabUpdateAll->setVisible(!isAuto);

    if (m_comboTabDistribution && m_spinTabDistValue && m_lblTabDistUnits) {
        if (m_comboTabDistribution->currentIndex() == 0) { // Constant number
            const QSignalBlocker b(m_spinTabDistValue);
            m_spinTabDistValue->setDecimals(0);
            m_spinTabDistValue->setRange(1.0, 100.0);
            m_spinTabDistValue->setSingleStep(1.0);
            m_spinTabDistValue->setSuffix(QStringLiteral(""));
            m_lblTabDistUnits->setText(QStringLiteral(""));
        } else { // Spacing
            const double valMm = (m_spinTabDistValue->suffix().isEmpty())
                ? std::max(1.0, m_spinTabDistValue->value())
                : readUnitMm(m_spinTabDistValue);
            UnitSpinHelper::configure(m_spinTabDistValue, SpinUnitKind::CoarseLength, 1.0, 5000.0, 5.0, m_displayUnit);
            UnitSpinHelper::writeMm(m_spinTabDistValue, valMm, m_displayUnit, true);
            m_lblTabDistUnits->setText(QStringLiteral(""));
        }
    }

    updateBridgeIcons();
}

void ToolpathSettingsDock::updateBridgeIcons() {
    if (m_lblTabLenIcon) {
        m_lblTabLenIcon->setPixmap(ThemeIcon::get(QStringLiteral(":/icons/icons/cam/bridge_length.svg"), m_isLight).pixmap(24, 24));
    }
    if (m_lblTabThickIcon) {
        m_lblTabThickIcon->setPixmap(ThemeIcon::get(QStringLiteral(":/icons/icons/cam/bridge_thickness.svg"), m_isLight).pixmap(24, 24));
    }
    if (m_lblTabTypeIcon) {
        const QString path = (m_comboTabType && m_comboTabType->currentIndex() != 0)
            ? QStringLiteral(":/icons/icons/cam/bridge_2d.svg")
            : QStringLiteral(":/icons/icons/cam/bridge_3d.svg");
        m_lblTabTypeIcon->setPixmap(ThemeIcon::get(path, m_isLight).pixmap(24, 24));
    }
    if (m_lblTabStartIcon) {
        m_lblTabStartIcon->setPixmap(ThemeIcon::get(QStringLiteral(":/icons/icons/cam/bridge_start_point.svg"), m_isLight).pixmap(24, 24));
    }
    if (m_btnTabEditManual) {
        m_btnTabEditManual->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/vectors/editbridgestool-button.svg"), m_isLight));
    }
}

void ToolpathSettingsDock::updateSafeZCollapsibleText() {
    if (!m_btnSafeZCollapsible || !m_safeZBodyContainer || !m_spinSafeZ) return;
    const bool open = m_safeZBodyContainer->isVisible();
    if (open) {
        m_btnSafeZCollapsible->setText(tr("Safe Z & Home Position  ▲"));
    } else {
        const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
        m_btnSafeZCollapsible->setText(tr("Safe Z: %1%5 | Home: X:%2 Y:%3 Z:%4  ▼")
            .arg(m_spinSafeZ->value(), 0, 'f', dec)
            .arg(m_spinHomeX->value(), 0, 'f', dec)
            .arg(m_spinHomeY->value(), 0, 'f', dec)
            .arg(m_spinHomeZ->value(), 0, 'f', dec)
            .arg(core::AppSettings::suffixForUnit(m_displayUnit)));
    }
}

void ToolpathSettingsDock::updateMaterialCollapsibleText() {
    if (!m_btnMaterialCollapsible || !m_materialBodyContainer) return;
    const bool open = m_materialBodyContainer->isVisible();
    if (open) {
        m_btnMaterialCollapsible->setText(tr("Material Thickness  ▲"));
    } else {
        const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
        m_btnMaterialCollapsible->setText(tr("Material Thickness: %1%2  ▼")
            .arg(core::AppSettings::mmToUnit(m_stock.thickness, m_displayUnit), 0, 'f', dec)
            .arg(core::AppSettings::suffixForUnit(m_displayUnit)));
    }
}

db::ToolDefinition ToolpathSettingsDock::currentTool() const {
    db::ToolDefinition tool = m_selectedTool;
    if (m_spinStepover) tool.stepover = readUnitMm(m_spinStepover);
    if (m_spinStepdown) tool.stepdown = readUnitMm(m_spinStepdown);
    if (m_spinFeedRate) tool.feedRate = readUnitMm(m_spinFeedRate);
    if (m_spinPlungeRate) tool.plungeRate = readUnitMm(m_spinPlungeRate);
    if (m_spinSpindleRpm) tool.spindleSpeed = m_spinSpindleRpm->value();
    if (m_spinToolNumber) tool.toolNumber = m_spinToolNumber->value();
    return tool;
}

cam::ProfileParams ToolpathSettingsDock::collectParams() const {
    cam::ProfileParams params;
    params.side = static_cast<cam::ProfileSide>(m_comboSide->currentData().toInt());
    params.startDepth = readUnitMm(m_spinStartDepth);
    params.targetDepth = params.startDepth - std::abs(readUnitMm(m_spinFinishDepth));
    params.safeZ = readUnitMm(m_spinSafeZ);
    params.homeX = readUnitMm(m_spinHomeX);
    params.homeY = readUnitMm(m_spinHomeY);
    params.homeZ = readUnitMm(m_spinHomeZ);
    params.tolerance = readUnitMm(m_spinTolerance);

    params.feedRate = readUnitMm(m_spinFeedRate);
    params.plungeRate = readUnitMm(m_spinPlungeRate);
    params.spindleSpeed = m_spinSpindleRpm->value();
    params.toolNumber = m_spinToolNumber->value();
    params.allowance = readUnitMm(m_spinAllowance);
    params.sharpCorners = m_chkSharpCorners->isChecked();
    params.climbCutting = (m_comboDirection->currentIndex() == 0);

    // Final Pass
    const bool hasThick = m_chkFinalPassThickness->isChecked();
    const bool hasAllow = m_chkFinalPassAllowance->isChecked();
    params.hasFinalPass = (hasThick || hasAllow);
    params.finalPassThickness = hasThick ? readUnitMm(m_spinFinalPassThickness) : 0.0;
    params.finalPassAllowance = hasAllow ? readUnitMm(m_spinFinalPassAllowance) : 0.0;
    params.finalPassFeedRate = (params.hasFinalPass && m_chkFinalPassFeed->isChecked()) ? readUnitMm(m_spinFinalPassFeed) : 0.0;

    // Special moves & Holding tabs
    params.addLeadInOut = m_chkLeadInOut->isChecked();
    if (params.addLeadInOut) {
        params.leadInOnly = m_chkLeadInOnly->isChecked();
        params.leadDistance = readUnitMm(m_spinLeadDistance);
        params.leadOvercut = readUnitMm(m_spinLeadOvercut);
        params.leadType = m_radioLeadLinear->isChecked() ? cam::LeadType::Linear : cam::LeadType::CircularArc;
        params.leadEntryAngle = m_spinLeadEntryAngle->value();
        params.leadExitAngle = m_spinLeadExitAngle->value();
        params.leadRamp = m_chkLeadRamp->isChecked();
        params.leadRadius = readUnitMm(m_spinLeadRadius);
        params.leadAutoPlacement = m_chkLeadAutoPlacement->isChecked();
    }

    params.addRamping = m_chkRamping->isChecked();
    params.ramp.enabled = params.addRamping;
    if (m_radioRampSpiral->isChecked()) {
        params.ramp.type = cam::RampType::Spiral;
    } else if (m_radioRampSmooth->isChecked()) {
        params.ramp.type = cam::RampType::Smooth;
    } else {
        params.ramp.type = cam::RampType::ZigZag;
    }
    params.ramp.useMaxAngle = m_chkRampAngle->isChecked();
    params.ramp.maxAngle = m_spinRampAngle->value();
    params.ramp.useMaxLength = m_chkRampMaxLength->isChecked();
    params.ramp.maxLength = readUnitMm(m_spinRampMaxLength);
    params.ramp.useMinLength = m_chkRampMinLength->isChecked();
    params.ramp.minLength = readUnitMm(m_spinRampMinLength);
    params.ramp.useStartHeight = m_chkRampStartHeight->isChecked();
    params.ramp.startHeight = readUnitMm(m_spinRampStartHeight);
    params.rampAngle = params.ramp.maxAngle;

    params.addHoldingTabs = m_chkHoldingTabs->isChecked();
    if (params.addHoldingTabs) {
        params.tabWidth = readUnitMm(m_spinTabWidth);
        params.tabThickness = readUnitMm(m_spinTabThickness);
        params.tabCount = static_cast<int>(std::max(1.0, m_spinTabDistValue->value()));
        params.tabIs3D = (m_comboTabType->currentIndex() == 0);
    }

    params.sequence = collectCutSequenceParams();

    return params;
}

void ToolpathSettingsDock::updateLimitDepthDisplay() {
    const bool limit = (m_chkLimitMaxDepth && m_chkLimitMaxDepth->isChecked());
    if (m_spinVCarveMaxDepth) {
        m_spinVCarveMaxDepth->setEnabled(limit);
    }
    if (m_lblVCarveMaxDepth) {
        m_lblVCarveMaxDepth->setEnabled(limit);
    }
}

void ToolpathSettingsDock::updateCutSequenceCollapsibleText() {
    if (!m_btnCutSequenceCollapsible || !m_cutSequenceContainer) return;
    const bool open = m_cutSequenceContainer->isVisible();
    if (open) {
        m_btnCutSequenceCollapsible->setText(tr("Cutting Sequence  ▲"));
    } else {
        if (m_radioSeqManual && m_radioSeqManual->isChecked()) {
            m_btnCutSequenceCollapsible->setText(tr("Cutting Sequence: Manual  ▼"));
        } else {
            const QString modeStr = m_comboSeqAutoMode ? m_comboSeqAutoMode->currentText() : tr("Optimise");
            m_btnCutSequenceCollapsible->setText(tr("Cutting Sequence: %1  ▼").arg(modeStr));
        }
    }
}

void ToolpathSettingsDock::updateCutSequenceUIState() {
    if (!m_radioSeqAuto || !m_radioSeqManual) return;
    const bool isAuto = m_radioSeqAuto->isChecked();
    if (m_comboSeqAutoMode) m_comboSeqAutoMode->setEnabled(isAuto);
    if (m_btnSeqSelectVector) m_btnSeqSelectVector->setEnabled(!isAuto);
    if (m_lblSeqManualStatus) m_lblSeqManualStatus->setEnabled(!isAuto);
}

void ToolpathSettingsDock::onGuideVectorSelected(const core::Polyline& poly) {
    m_manualGuidePoly = poly;
    m_isAwaitingGuideVector = false;
    if (m_btnSeqSelectVector) {
        m_btnSeqSelectVector->setText(tr("Select Contours..."));
        m_btnSeqSelectVector->setStyleSheet(QStringLiteral("padding: 2px 8px; font-weight: bold;"));
    }
    if (m_lblSeqManualStatus) {
        m_lblSeqManualStatus->setText(tr("Guide vector: %1 nodes").arg(poly.pointCount()));
        m_lblSeqManualStatus->setStyleSheet(QStringLiteral("color: #4caf50; font-size: 10px; font-weight: bold;"));
    }
}

cam::CutSequenceParams ToolpathSettingsDock::collectCutSequenceParams() const {
    cam::CutSequenceParams seq;
    if (m_radioSeqManual && m_radioSeqManual->isChecked()) {
        seq.manualMode = true;
        seq.mode = cam::CutSequenceMode::Manual;
        if (m_manualGuidePoly.pointCount() >= 2) {
            seq.guidePoints = m_manualGuidePoly.points();
        }
    } else {
        seq.manualMode = false;
        if (m_comboSeqAutoMode) {
            seq.mode = static_cast<cam::CutSequenceMode>(m_comboSeqAutoMode->currentData().toInt());
        } else {
            seq.mode = cam::CutSequenceMode::Optimise;
        }
    }
    if (m_chkSeqLockStartPoints) {
        seq.lockStartPoints = m_chkSeqLockStartPoints->isChecked();
    }
    return seq;
}

void ToolpathSettingsDock::setCutSequenceParams(const cam::CutSequenceParams& seq) {
    if (seq.manualMode || seq.mode == cam::CutSequenceMode::Manual) {
        if (m_radioSeqManual) m_radioSeqManual->setChecked(true);
    } else {
        if (m_radioSeqAuto) m_radioSeqAuto->setChecked(true);
        if (m_comboSeqAutoMode) {
            int idx = m_comboSeqAutoMode->findData(static_cast<int>(seq.mode));
            if (idx >= 0) m_comboSeqAutoMode->setCurrentIndex(idx);
        }
    }
    if (m_chkSeqLockStartPoints) {
        m_chkSeqLockStartPoints->setChecked(seq.lockStartPoints);
    }
    updateCutSequenceUIState();
    updateCutSequenceCollapsibleText();
}

cam::VCarveParams ToolpathSettingsDock::collectVCarveParams() const {
    cam::VCarveParams params;
    if (m_spinStartDepth) params.startDepth = readUnitMm(m_spinStartDepth);
    if (m_chkLimitMaxDepth) params.limitMaxDepth = m_chkLimitMaxDepth->isChecked();
    if (m_spinVCarveMaxDepth) params.maxDepth = readUnitMm(m_spinVCarveMaxDepth);
    if (m_spinTolerance) params.tolerance = readUnitMm(m_spinTolerance);
    if (m_spinSafeZ) params.safeZ = readUnitMm(m_spinSafeZ);
    if (m_spinHomeX) params.homeX = readUnitMm(m_spinHomeX);
    if (m_spinHomeY) params.homeY = readUnitMm(m_spinHomeY);
    if (m_spinHomeZ) params.homeZ = readUnitMm(m_spinHomeZ);
    if (m_spinFeedRate) params.feedRate = readUnitMm(m_spinFeedRate);
    if (m_spinPlungeRate) params.plungeRate = readUnitMm(m_spinPlungeRate);
    if (m_spinSpindleRpm) params.spindleSpeed = m_spinSpindleRpm->value();
    if (m_spinToolNumber) params.toolNumber = m_spinToolNumber->value();
    if (m_spinStepdown) params.stepdown = readUnitMm(m_spinStepdown);
    if (m_spinStepover) params.stepover = readUnitMm(m_spinStepover);
    params.profilePass = true; // Hardcoded canonical profile cleanup pass in V-Carve
    params.sequence = collectCutSequenceParams();
    return params;
}

void ToolpathSettingsDock::loadFromVCarveToolpath(const cam::Toolpath& tp) {
    setStrategyMode(cam::ToolpathStrategy::VCarve);
    m_editingId = tp.id;
    m_originalName = QString::fromStdString(tp.name);
    m_txtName->setText(m_originalName);

    m_selectedTool = tp.tool;
    m_hasTool = (tp.tool.diameter > 0.0);
    updateToolUi(m_selectedTool);

    writeUnitMm(m_spinStartDepth, tp.startDepth);
    writeUnitMm(m_spinSafeZ, tp.safeZ > 0.0 ? tp.safeZ : 5.0);
    writeUnitMm(m_spinTolerance, tp.tolerance > 0.0 ? tp.tolerance : 0.010);

    writeUnitMm(m_spinHomeX, tp.homeX);
    writeUnitMm(m_spinHomeY, tp.homeY);
    writeUnitMm(m_spinHomeZ, tp.homeZ > 0.0 ? tp.homeZ : 10.0);

    if (tp.stepdown > 0.0) writeUnitMm(m_spinStepdown, tp.stepdown);
    if (tp.stepover > 0.0) writeUnitMm(m_spinStepover, tp.stepover);
    if (tp.feedRate > 0.0) writeUnitMm(m_spinFeedRate, tp.feedRate);
    if (tp.plungeRate > 0.0) writeUnitMm(m_spinPlungeRate, tp.plungeRate);
    if (tp.spindleSpeed > 0.0) m_spinSpindleRpm->setValue(tp.spindleSpeed);
    m_spinToolNumber->setValue(tp.tool.toolNumber);

    if (!tp.extraParamsJson.empty()) {
        try {
            auto j = nlohmann::json::parse(tp.extraParamsJson);
            if (j.contains("vcarve") && j["vcarve"].is_object()) {
                const auto& vj = j["vcarve"];
                const bool limit = vj.value("limit_max_depth", false);
                if (m_chkLimitMaxDepth) m_chkLimitMaxDepth->setChecked(limit);
                if (m_spinVCarveMaxDepth) {
                    writeUnitMm(m_spinVCarveMaxDepth, vj.value("max_depth", 3.0));
                    m_spinVCarveMaxDepth->setEnabled(limit);
                }

                if (vj.contains("sequence") && vj["sequence"].is_object()) {
                    const auto& sj = vj["sequence"];
                    cam::CutSequenceParams seq;
                    std::string mStr = sj.value("mode", "optimise");
                    if (mStr == "text_order") seq.mode = cam::CutSequenceMode::TextOrder;
                    else if (mStr == "left_to_right") seq.mode = cam::CutSequenceMode::LeftToRight;
                    else if (mStr == "right_to_left") seq.mode = cam::CutSequenceMode::RightToLeft;
                    else if (mStr == "bottom_to_top") seq.mode = cam::CutSequenceMode::BottomToTop;
                    else if (mStr == "top_to_bottom") seq.mode = cam::CutSequenceMode::TopToBottom;
                    else if (mStr == "spiral_out") seq.mode = cam::CutSequenceMode::SpiralOut;
                    else if (mStr == "spiral_in") seq.mode = cam::CutSequenceMode::SpiralIn;
                    else if (mStr == "manual") { seq.mode = cam::CutSequenceMode::Manual; seq.manualMode = true; }
                    else seq.mode = cam::CutSequenceMode::Optimise;
                    seq.lockStartPoints = sj.value("lock_start_points", true);
                    setCutSequenceParams(seq);
                }
            }
        } catch (...) {
            // ignore JSON error
        }
    }

    updateToolCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    updateCutSequenceUIState();
    updateCutSequenceCollapsibleText();
    m_btnCalculateNow->setText(tr("Update Now"));
}

void ToolpathSettingsDock::setVCarveWidthAndDepth(double maxWidth, double maxDepth) {
    m_vcarveMaxWidthMm = maxWidth;
    m_vcarveMaxDepthMm = maxDepth;
    const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
    const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
    if (m_lblMaxWidthValue) {
        m_lblMaxWidthValue->setText(QStringLiteral("%1%2")
            .arg(core::AppSettings::mmToUnit(maxWidth, m_displayUnit), 0, 'f', dec)
            .arg(sfx));
    }
    if (m_lblMaxDepthValue) {
        m_lblMaxDepthValue->setText(QStringLiteral("%1%2")
            .arg(core::AppSettings::mmToUnit(maxDepth, m_displayUnit), 0, 'f', dec)
            .arg(sfx));
    }
}

void ToolpathSettingsDock::updateDrillingUIState() {
    const bool isCirc = m_radioDrillCircVectors && m_radioDrillCircVectors->isChecked();
    if (m_drillCircToleranceContainer) m_drillCircToleranceContainer->setVisible(isCirc);

    const bool isPlunges = m_radioDrillToolpathPlunges && m_radioDrillToolpathPlunges->isChecked();
    if (m_drillPlungesContainer) m_drillPlungesContainer->setVisible(isPlunges);

    const bool usePeck = m_chkUsePeckDrilling && m_chkUsePeckDrilling->isChecked();
    if (m_peckDrillingContainer) m_peckDrillingContainer->setVisible(usePeck);
}

cam::DrillingParams ToolpathSettingsDock::collectDrillingParams() const {
    cam::DrillingParams p;
    p.startDepth = m_spinStartDepth ? readUnitMm(m_spinStartDepth) : 0.0;
    p.finishDepth = m_spinFinishDepth ? readUnitMm(m_spinFinishDepth) : 5.0;
    p.plungeClearance = m_spinPlungeClearance ? readUnitMm(m_spinPlungeClearance) : 2.0;

    if (m_radioDrillAllVectors && m_radioDrillAllVectors->isChecked()) {
        p.centreMode = cam::DrillCentreMode::AllVectors;
    } else if (m_radioDrillAllNodes && m_radioDrillAllNodes->isChecked()) {
        p.centreMode = cam::DrillCentreMode::AllNodes;
    } else if (m_radioDrillToolpathPlunges && m_radioDrillToolpathPlunges->isChecked()) {
        p.centreMode = cam::DrillCentreMode::ToolpathPlunges;
    } else {
        p.centreMode = cam::DrillCentreMode::CircularVectors;
    }

    p.circleTolerance = m_spinDrillCircTolerance ? readUnitMm(m_spinDrillCircTolerance) : 0.05;
    p.toolpathOffsetZ = m_spinDrillPlungeOffsetZ ? readUnitMm(m_spinDrillPlungeOffsetZ) : 0.0;

    p.usePeckDrilling = m_chkUsePeckDrilling ? m_chkUsePeckDrilling->isChecked() : false;
    p.retractionZ = m_spinRetractionZ ? readUnitMm(m_spinRetractionZ) : 2.0;

    p.safeZ = m_spinSafeZ ? readUnitMm(m_spinSafeZ) : 5.0;
    p.homeX = m_spinHomeX ? readUnitMm(m_spinHomeX) : 0.0;
    p.homeY = m_spinHomeY ? readUnitMm(m_spinHomeY) : 0.0;
    p.homeZ = m_spinHomeZ ? readUnitMm(m_spinHomeZ) : 10.0;

    p.feedRate = m_spinFeedRate ? readUnitMm(m_spinFeedRate) : 1800.0;
    p.plungeRate = m_spinPlungeRate ? readUnitMm(m_spinPlungeRate) : 600.0;
    p.spindleSpeed = m_spinSpindleRpm ? m_spinSpindleRpm->value() : 18000.0;
    p.toolNumber = m_spinToolNumber ? m_spinToolNumber->value() : 1;
    p.stepdown = m_spinStepdown ? readUnitMm(m_spinStepdown) : 3.0;

    p.sequence = collectCutSequenceParams();

    return p;
}

void ToolpathSettingsDock::loadFromDrillingToolpath(const cam::Toolpath& tp) {
    m_editingId = tp.id;
    m_originalName = QString::fromStdString(tp.name);
    m_txtName->setText(m_originalName);

    setStrategyMode(cam::ToolpathStrategy::Drilling);
    updateToolUi(tp.tool);

    writeUnitMm(m_spinStartDepth, tp.startDepth);
    writeUnitMm(m_spinFinishDepth, std::abs(tp.targetDepth));
    writeUnitMm(m_spinSafeZ, tp.safeZ);
    writeUnitMm(m_spinHomeX, tp.homeX);
    writeUnitMm(m_spinHomeY, tp.homeY);
    writeUnitMm(m_spinHomeZ, tp.homeZ > 0.0 ? tp.homeZ : 10.0);

    if (tp.stepdown > 0.0) writeUnitMm(m_spinStepdown, tp.stepdown);
    if (tp.feedRate > 0.0) writeUnitMm(m_spinFeedRate, tp.feedRate);
    if (tp.plungeRate > 0.0) writeUnitMm(m_spinPlungeRate, tp.plungeRate);
    if (tp.spindleSpeed > 0.0) m_spinSpindleRpm->setValue(tp.spindleSpeed);
    m_spinToolNumber->setValue(tp.tool.toolNumber);

    if (!tp.extraParamsJson.empty()) {
        try {
            auto j = nlohmann::json::parse(tp.extraParamsJson);
            if (j.contains("drilling") && j["drilling"].is_object()) {
                const auto& dj = j["drilling"];
                writeUnitMm(m_spinPlungeClearance, dj.value("plunge_clearance", 2.0));

                int cMode = dj.value("centre_mode", 0);
                if (cMode == 1 && m_radioDrillAllVectors) m_radioDrillAllVectors->setChecked(true);
                else if (cMode == 2 && m_radioDrillAllNodes) m_radioDrillAllNodes->setChecked(true);
                else if (cMode == 3 && m_radioDrillToolpathPlunges) m_radioDrillToolpathPlunges->setChecked(true);
                else if (m_radioDrillCircVectors) m_radioDrillCircVectors->setChecked(true);

                writeUnitMm(m_spinDrillCircTolerance, dj.value("circle_tolerance", 0.05));
                writeUnitMm(m_spinDrillPlungeOffsetZ, dj.value("plunge_offset_z", 0.0));

                const bool usePeck = dj.value("use_peck", false);
                if (m_chkUsePeckDrilling) m_chkUsePeckDrilling->setChecked(usePeck);
                writeUnitMm(m_spinRetractionZ, dj.value("retraction_z", 2.0));

                if (dj.contains("sequence") && dj["sequence"].is_object()) {
                    const auto& sj = dj["sequence"];
                    cam::CutSequenceParams seq;
                    std::string mStr = sj.value("mode", "optimise");
                    if (mStr == "text_order") seq.mode = cam::CutSequenceMode::TextOrder;
                    else if (mStr == "left_to_right") seq.mode = cam::CutSequenceMode::LeftToRight;
                    else if (mStr == "right_to_left") seq.mode = cam::CutSequenceMode::RightToLeft;
                    else if (mStr == "bottom_to_top") seq.mode = cam::CutSequenceMode::BottomToTop;
                    else if (mStr == "top_to_bottom") seq.mode = cam::CutSequenceMode::TopToBottom;
                    else if (mStr == "spiral_out") seq.mode = cam::CutSequenceMode::SpiralOut;
                    else if (mStr == "spiral_in") seq.mode = cam::CutSequenceMode::SpiralIn;
                    else if (mStr == "manual") { seq.mode = cam::CutSequenceMode::Manual; seq.manualMode = true; }
                    else seq.mode = cam::CutSequenceMode::Optimise;
                    seq.lockStartPoints = sj.value("lock_start_points", true);
                    setCutSequenceParams(seq);
                }
            }
        } catch (...) {
            // ignore JSON error
        }
    }

    updateDrillingUIState();
    updateToolCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    updateCutSequenceUIState();
    updateCutSequenceCollapsibleText();
    m_btnCalculateNow->setText(tr("Update Now"));
}

void ToolpathSettingsDock::setAvailableToolpathsForPlunges(const std::vector<cam::Toolpath>& toolpaths) {
    if (!m_comboDrillSourceToolpath) return;
    const QString prev = m_comboDrillSourceToolpath->currentText();
    m_comboDrillSourceToolpath->clear();
    for (const auto& tp : toolpaths) {
        if (tp.isCalculated && !tp.points.empty()) {
            m_comboDrillSourceToolpath->addItem(QString::fromStdString(tp.name), tp.id);
        }
    }
    int idx = m_comboDrillSourceToolpath->findText(prev);
    if (idx >= 0) m_comboDrillSourceToolpath->setCurrentIndex(idx);
}

void ToolpathSettingsDock::updateReliefUIState() {
    if (!m_comboReliefArea || !m_reliefVectorOptionsContainer) return;
    const auto areaVal = static_cast<cam::ReliefMachiningArea>(m_comboReliefArea->currentData().toInt());
    const bool isVectors = (areaVal == cam::ReliefMachiningArea::SelectedVectors);
    const bool isAuto = (areaVal == cam::ReliefMachiningArea::AutomaticBoundary);
    m_reliefVectorOptionsContainer->setVisible(isVectors);
    if (m_reliefBoundaryOffsetContainer) {
        m_reliefBoundaryOffsetContainer->setVisible(isVectors || isAuto);
    }

    const double bndOffMm = m_spinReliefBoundaryOffset ? readUnitMm(m_spinReliefBoundaryOffset) : 0.0;
    const bool hasOff = (bndOffMm > 1e-4);
    if (m_comboReliefBoundaryDirection) {
        m_comboReliefBoundaryDirection->setEnabled(hasOff);
    }
    if (m_lblReliefNotice) {
        if (!hasOff) {
            m_lblReliefNotice->setText(
                tr("Notice: Tool center stops directly on the boundary."));
        } else {
            const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
            const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
            const double bndDisp = core::AppSettings::mmToUnit(bndOffMm, m_displayUnit);
            const auto dir = m_comboReliefBoundaryDirection
                ? static_cast<cam::ReliefBoundaryOffsetDirection>(m_comboReliefBoundaryDirection->currentData().toInt())
                : cam::ReliefBoundaryOffsetDirection::Inward;
            if (dir == cam::ReliefBoundaryOffsetDirection::Inward) {
                m_lblReliefNotice->setText(
                    tr("Notice: Boundary shrunk inward by %1%2 (tool center stays %1%2 inside).").arg(bndDisp, 0, 'f', dec).arg(sfx));
            } else {
                m_lblReliefNotice->setText(
                    tr("Notice: Boundary expanded outward by %1%2 (tool center reaches %1%2 outside).").arg(bndDisp, 0, 'f', dec).arg(sfx));
            }
        }
    }

    if (m_comboReliefStrategy && m_reliefRasterDetails) {
        const auto stratVal = static_cast<cam::ReliefStrategy>(m_comboReliefStrategy->currentData().toInt());
        const bool isRaster = (stratVal == cam::ReliefStrategy::Raster);
        m_reliefRasterDetails->setVisible(isRaster);
        if (m_reliefOffsetDetails) {
            m_reliefOffsetDetails->setVisible(!isRaster);
        }
        if (m_chkReliefStayDown) {
            m_chkReliefStayDown->setVisible(true);
        }
    }
}

cam::Relief3DParams ToolpathSettingsDock::collectRelief3DParams() const {
    cam::Relief3DParams p;
    if (m_comboReliefArea) {
        p.area = static_cast<cam::ReliefMachiningArea>(m_comboReliefArea->currentData().toInt());
    }
    if (m_radioReliefInsideVector) {
        p.insideVector = m_radioReliefInsideVector->isChecked();
    }
    p.boundaryMode = cam::ReliefVectorBoundaryMode::ToolCenterOnBoundary;
    if (m_spinReliefBoundaryOffset) {
        p.vectorBoundaryOffset = std::max(0.0, readUnitMm(m_spinReliefBoundaryOffset));
    }
    if (m_comboReliefBoundaryDirection) {
        p.boundaryOffsetDirection = static_cast<cam::ReliefBoundaryOffsetDirection>(
            m_comboReliefBoundaryDirection->currentData().toInt());
    }
    if (m_comboReliefStrategy) {
        p.strategy = static_cast<cam::ReliefStrategy>(m_comboReliefStrategy->currentData().toInt());
    }
    if (m_spinReliefRasterAngle) {
        p.rasterAngle = m_spinReliefRasterAngle->value();
    }
    if (m_radioReliefConventional) {
        p.cutDirection = m_radioReliefConventional->isChecked()
            ? cam::ReliefCutDirection::Conventional
            : cam::ReliefCutDirection::Climb;
    }
    if (m_radioReliefStartOut) {
        p.offsetDirection = m_radioReliefStartOut->isChecked()
            ? cam::ReliefOffsetDirection::OutsideIn
            : cam::ReliefOffsetDirection::InsideOut;
    }
    if (m_chkReliefStayDown) {
        p.useStayDown = m_chkReliefStayDown->isChecked();
    }
    if (m_spinReliefAllowance) {
        p.machiningAllowance = readUnitMm(m_spinReliefAllowance);
    }

    if (m_spinStepover) p.stepover = readUnitMm(m_spinStepover);
    if (m_spinTolerance) p.tolerance = readUnitMm(m_spinTolerance);
    if (m_spinSafeZ) p.safeZ = readUnitMm(m_spinSafeZ);
    if (m_spinHomeX) p.homeX = readUnitMm(m_spinHomeX);
    if (m_spinHomeY) p.homeY = readUnitMm(m_spinHomeY);
    if (m_spinHomeZ) p.homeZ = readUnitMm(m_spinHomeZ);
    if (m_spinFeedRate) p.feedRate = readUnitMm(m_spinFeedRate);
    if (m_spinPlungeRate) p.plungeRate = readUnitMm(m_spinPlungeRate);
    if (m_spinSpindleRpm) p.spindleSpeed = m_spinSpindleRpm->value();
    if (m_spinToolNumber) p.toolNumber = m_spinToolNumber->value();

    if (m_chkRamping) {
        p.useRamping = m_chkRamping->isChecked();
        if (m_spinRampAngle) p.rampAngle = m_spinRampAngle->value();
    }

    p.zZeroPosition = m_stock.zZero;
    p.modelTopOffset = m_stock.topOffset;
    p.modelBottomOffset = m_stock.bottomOffset;

    return p;
}

void ToolpathSettingsDock::loadFromReliefToolpath(const cam::Toolpath& tp) {
    setStrategyMode(cam::ToolpathStrategy::Relief3D);
    m_editingId = tp.id;
    m_originalName = QString::fromStdString(tp.name);
    m_txtName->setText(m_originalName);

    m_selectedTool = tp.tool;
    m_hasTool = (tp.tool.diameter > 0.0);
    updateToolUi(m_selectedTool);

    writeUnitMm(m_spinSafeZ, tp.safeZ > 0.0 ? tp.safeZ : 5.0);
    writeUnitMm(m_spinTolerance, tp.tolerance > 0.0 ? tp.tolerance : 0.010);

    writeUnitMm(m_spinHomeX, tp.homeX);
    writeUnitMm(m_spinHomeY, tp.homeY);
    writeUnitMm(m_spinHomeZ, tp.homeZ > 0.0 ? tp.homeZ : 10.0);

    if (tp.stepover > 0.0) writeUnitMm(m_spinStepover, tp.stepover);
    if (tp.feedRate > 0.0) writeUnitMm(m_spinFeedRate, tp.feedRate);
    if (tp.plungeRate > 0.0) writeUnitMm(m_spinPlungeRate, tp.plungeRate);
    if (tp.spindleSpeed > 0.0) m_spinSpindleRpm->setValue(tp.spindleSpeed);
    m_spinToolNumber->setValue(tp.tool.toolNumber);

    if (!tp.extraParamsJson.empty()) {
        try {
            auto j = nlohmann::json::parse(tp.extraParamsJson);
            if (j.contains("relief_3d") && j["relief_3d"].is_object()) {
                const auto& rj = j["relief_3d"];
                if (rj.contains("machining_area")) {
                    std::string aStr = rj.value("machining_area", "whole_relief");
                    int aIdx = (aStr == "selected_vectors") ? 1 : (aStr == "automatic_boundary") ? 2 : 0;
                    if (m_comboReliefArea) m_comboReliefArea->setCurrentIndex(aIdx);
                } else if (rj.contains("area") && m_comboReliefArea) {
                    m_comboReliefArea->setCurrentIndex(rj.value("area", 0));
                }

                if (rj.contains("inside_vector")) {
                    bool inside = rj.value("inside_vector", true);
                    if (inside && m_radioReliefInsideVector) m_radioReliefInsideVector->setChecked(true);
                    else if (!inside && m_radioReliefOutsideVector) m_radioReliefOutsideVector->setChecked(true);
                }

                if (rj.contains("boundary_offset")) {
                    const double bOff = std::max(0.0, rj.value("boundary_offset", 0.0));
                    writeUnitMm(m_spinReliefBoundaryOffset, bOff);
                    std::string dStr = rj.value("boundary_offset_direction", "inward");
                    if (m_comboReliefBoundaryDirection) {
                        m_comboReliefBoundaryDirection->setCurrentIndex(dStr == "outward" ? 1 : 0);
                    }
                } else if (rj.contains("boundary_mode")) {
                    // Seamless migration from legacy Tool Inside Boundary -> Inward offset of tool radius
                    bool isToolInside = false;
                    if (rj["boundary_mode"].is_string()) {
                        isToolInside = (rj.value("boundary_mode", "tool_center") == "tool_inside");
                    } else {
                        isToolInside = (rj.value("boundary_mode", 0) == 1);
                    }
                    if (isToolInside) {
                        if (m_comboReliefBoundaryDirection) m_comboReliefBoundaryDirection->setCurrentIndex(0);
                        writeUnitMm(m_spinReliefBoundaryOffset, std::max(0.0, tp.tool.diameter * 0.5));
                    } else {
                        writeUnitMm(m_spinReliefBoundaryOffset, 0.0);
                    }
                }

                if (rj.contains("strategy")) {
                    if (rj["strategy"].is_string()) {
                        std::string sStr = rj.value("strategy", "raster");
                        int sIdx = (sStr == "offset") ? 1 : 0;
                        if (m_comboReliefStrategy) m_comboReliefStrategy->setCurrentIndex(sIdx);
                    } else if (m_comboReliefStrategy) {
                        m_comboReliefStrategy->setCurrentIndex(rj.value("strategy", 0));
                    }
                }

                if (rj.contains("cut_direction")) {
                    std::string cdStr = rj.value("cut_direction", "climb");
                    if (cdStr == "conventional" && m_radioReliefConventional) m_radioReliefConventional->setChecked(true);
                    else if (m_radioReliefClimb) m_radioReliefClimb->setChecked(true);
                }
                if (rj.contains("offset_direction")) {
                    std::string odStr = rj.value("offset_direction", "inside_out");
                    if (odStr == "outside_in" && m_radioReliefStartOut) m_radioReliefStartOut->setChecked(true);
                    else if (m_radioReliefStartIn) m_radioReliefStartIn->setChecked(true);
                }

                if (m_spinReliefRasterAngle && rj.contains("raster_angle")) {
                    m_spinReliefRasterAngle->setValue(rj.value("raster_angle", 0.0));
                }
                if (m_chkReliefStayDown) {
                    bool sd = rj.value("stay_down", rj.value("use_stay_down", true));
                    m_chkReliefStayDown->setChecked(sd);
                }
                if (m_spinReliefAllowance) {
                    double allow = rj.value("allowance", rj.value("machining_allowance", 0.0));
                    writeUnitMm(m_spinReliefAllowance, allow);
                }
            }
        } catch (...) {}
    }

    updateReliefUIState();
    updateToolCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    m_btnCalculateNow->setText(tr("Update Now"));
}

void ToolpathSettingsDock::setReliefStats(double thickness, double zMax, double zMin) {
    m_roughThicknessMm = thickness;
    m_roughZMaxMm = zMax;
    m_roughZMinMm = zMin;
    const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
    const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
    if (m_lblRoughReliefThickness) {
        m_lblRoughReliefThickness->setText(QStringLiteral("%1%2")
            .arg(core::AppSettings::mmToUnit(thickness, m_displayUnit), 0, 'f', dec).arg(sfx));
    }
    if (m_lblRoughReliefZMax) {
        m_lblRoughReliefZMax->setText(QStringLiteral("%1%2")
            .arg(core::AppSettings::mmToUnit(zMax, m_displayUnit), 0, 'f', dec).arg(sfx));
    }
    if (m_lblRoughReliefZMin) {
        m_lblRoughReliefZMin->setText(QStringLiteral("%1%2")
            .arg(core::AppSettings::mmToUnit(zMin, m_displayUnit), 0, 'f', dec).arg(sfx));
    }

    if (m_chkRoughUseModelLimits && m_chkRoughUseModelLimits->isChecked()) {
        const double allow = m_spinRoughAllowance ? readUnitMm(m_spinRoughAllowance) : 0.5;
        if (m_stock.zZero == core::ZZeroPosition::Top) {
            writeUnitMm(m_spinRoughStartZ, -m_stock.topOffset);
            writeUnitMm(m_spinRoughLastZ, -m_stock.topOffset - (zMax - zMin) + allow);
        } else {
            writeUnitMm(m_spinRoughStartZ, m_stock.bottomOffset + (zMax - zMin));
            writeUnitMm(m_spinRoughLastZ, m_stock.bottomOffset + allow);
        }
    }
    calculateRoughingSlices();
}

void ToolpathSettingsDock::calculateRoughingSlices() {
    if (!m_lblRoughNumSlices || !m_lblRoughSliceThickness) return;

    double startZ = m_spinRoughStartZ ? readUnitMm(m_spinRoughStartZ) : 0.0;
    double lastZ = m_spinRoughLastZ ? readUnitMm(m_spinRoughLastZ) : -4.45;
    double deltaZ = (m_spinStepdown && readUnitMm(m_spinStepdown) > 0.0) ? readUnitMm(m_spinStepdown) : 3.0;

    double totalDepth = std::abs(lastZ - startZ);
    int numSlices = (deltaZ > 1e-4) ? std::max(1, static_cast<int>(std::ceil(totalDepth / deltaZ))) : 1;

    const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
    m_lblRoughNumSlices->setText(QString::number(numSlices));
    m_lblRoughSliceThickness->setText(QStringLiteral("%1%2")
        .arg(core::AppSettings::mmToUnit(deltaZ, m_displayUnit), 0, 'f', dec)
        .arg(core::AppSettings::suffixForUnit(m_displayUnit)));
}

void ToolpathSettingsDock::updateRoughingUIState() {
    if (!m_radioRoughStrategyOffset || !m_radioRoughStrategyRaster) return;

    const bool isOffset = m_radioRoughStrategyOffset->isChecked();
    if (m_roughOffsetDetails) m_roughOffsetDetails->setVisible(isOffset);
    if (m_roughRasterDetails) m_roughRasterDetails->setVisible(!isOffset);

    if (m_chkRoughUseModelLimits) {
        const bool useLimits = m_chkRoughUseModelLimits->isChecked();
        if (m_spinRoughStartZ) m_spinRoughStartZ->setEnabled(!useLimits);
        if (m_spinRoughLastZ) m_spinRoughLastZ->setEnabled(!useLimits);
    }
}

cam::ZLevelRoughingParams ToolpathSettingsDock::collectRoughingParams() const {
    cam::ZLevelRoughingParams p;

    if (m_radioRoughAreaVector && m_radioRoughAreaVector->isChecked()) {
        p.area = cam::ReliefMachiningArea::SelectedVectors;
    } else if (m_radioRoughAreaAuto && m_radioRoughAreaAuto->isChecked()) {
        p.area = cam::ReliefMachiningArea::AutomaticBoundary;
    } else {
        p.area = cam::ReliefMachiningArea::WholeRelief;
    }

    if (m_spinRoughAreaOffset) p.areaOffset = readUnitMm(m_spinRoughAreaOffset);

    if (m_radioRoughStrategyRaster && m_radioRoughStrategyRaster->isChecked()) {
        p.strategy = cam::RoughingStrategy::Raster;
        if (m_spinRoughRasterAngle) p.rasterAngle = m_spinRoughRasterAngle->value();
        if (m_radioRoughProfileFirst && m_radioRoughProfileFirst->isChecked()) {
            p.profilePass = cam::RoughingProfilePass::First;
        } else if (m_radioRoughProfileLast && m_radioRoughProfileLast->isChecked()) {
            p.profilePass = cam::RoughingProfilePass::Last;
        } else {
            p.profilePass = cam::RoughingProfilePass::None;
        }
    } else {
        p.strategy = cam::RoughingStrategy::Offset;
        p.cutDirection = (m_radioRoughConventional && m_radioRoughConventional->isChecked())
            ? cam::PocketDirection::Conventional
            : cam::PocketDirection::Climb;
        p.startPoint = (m_radioRoughStartOut && m_radioRoughStartOut->isChecked())
            ? cam::PocketStartPoint::Outside
            : cam::PocketStartPoint::Inside;
    }

    if (m_chkRoughUseModelLimits) p.useModelLimits = m_chkRoughUseModelLimits->isChecked();
    if (m_spinRoughStartZ) p.startZ = readUnitMm(m_spinRoughStartZ);
    if (m_spinRoughLastZ) p.lastZ = readUnitMm(m_spinRoughLastZ);
    if (m_spinRoughAllowance) p.machiningAllowance = readUnitMm(m_spinRoughAllowance);

    if (m_spinStepdown) p.stepdown = readUnitMm(m_spinStepdown);
    if (m_spinStepover) p.stepover = readUnitMm(m_spinStepover);
    if (m_spinTolerance) p.tolerance = readUnitMm(m_spinTolerance);
    if (m_spinSafeZ) p.safeZ = readUnitMm(m_spinSafeZ);
    if (m_spinHomeX) p.homeX = readUnitMm(m_spinHomeX);
    if (m_spinHomeY) p.homeY = readUnitMm(m_spinHomeY);
    if (m_spinHomeZ) p.homeZ = readUnitMm(m_spinHomeZ);
    if (m_spinFeedRate) p.feedRate = readUnitMm(m_spinFeedRate);
    if (m_spinPlungeRate) p.plungeRate = readUnitMm(m_spinPlungeRate);
    if (m_spinSpindleRpm) p.spindleSpeed = m_spinSpindleRpm->value();
    if (m_spinToolNumber) p.toolNumber = m_spinToolNumber->value();

    if (m_chkRamping) {
        p.addRamping = m_chkRamping->isChecked();
        if (m_spinRampAngle) p.rampAngle = m_spinRampAngle->value();
    }

    p.zZeroPosition = m_stock.zZero;
    p.modelTopOffset = m_stock.topOffset;
    p.modelBottomOffset = m_stock.bottomOffset;

    return p;
}

void ToolpathSettingsDock::loadFromRoughingToolpath(const cam::Toolpath& tp) {
    setStrategyMode(cam::ToolpathStrategy::ZLevelRoughing);
    m_editingId = tp.id;
    m_originalName = QString::fromStdString(tp.name);
    m_txtName->setText(m_originalName);

    m_selectedTool = tp.tool;
    m_hasTool = (tp.tool.diameter > 0.0);
    updateToolUi(m_selectedTool);

    writeUnitMm(m_spinSafeZ, tp.safeZ > 0.0 ? tp.safeZ : 5.0);
    writeUnitMm(m_spinTolerance, tp.tolerance > 0.0 ? tp.tolerance : 0.010);
    writeUnitMm(m_spinHomeX, tp.homeX);
    writeUnitMm(m_spinHomeY, tp.homeY);
    writeUnitMm(m_spinHomeZ, tp.homeZ > 0.0 ? tp.homeZ : 10.0);

    if (tp.stepdown > 0.0) writeUnitMm(m_spinStepdown, tp.stepdown);
    if (tp.stepover > 0.0) writeUnitMm(m_spinStepover, tp.stepover);
    if (tp.feedRate > 0.0) writeUnitMm(m_spinFeedRate, tp.feedRate);
    if (tp.plungeRate > 0.0) writeUnitMm(m_spinPlungeRate, tp.plungeRate);
    if (tp.spindleSpeed > 0.0) m_spinSpindleRpm->setValue(tp.spindleSpeed);
    m_spinToolNumber->setValue(tp.tool.toolNumber);

    if (!tp.extraParamsJson.empty()) {
        try {
            auto j = nlohmann::json::parse(tp.extraParamsJson);
            if (j.contains("roughing_3d") && j["roughing_3d"].is_object()) {
                const auto& rj = j["roughing_3d"];
                if (rj.contains("area")) {
                    std::string aStr = rj.value("area", "whole_relief");
                    if (aStr == "selected_vectors" && m_radioRoughAreaVector) m_radioRoughAreaVector->setChecked(true);
                    else if (aStr == "automatic_boundary" && m_radioRoughAreaAuto) m_radioRoughAreaAuto->setChecked(true);
                    else if (m_radioRoughAreaWhole) m_radioRoughAreaWhole->setChecked(true);
                }
                if (m_spinRoughAreaOffset && rj.contains("area_offset")) {
                    writeUnitMm(m_spinRoughAreaOffset, rj.value("area_offset", 0.0));
                }
                if (rj.contains("strategy")) {
                    std::string sStr = rj.value("strategy", "offset");
                    if (sStr == "raster" && m_radioRoughStrategyRaster) {
                        m_radioRoughStrategyRaster->setChecked(true);
                    } else if (m_radioRoughStrategyOffset) {
                        m_radioRoughStrategyOffset->setChecked(true);
                    }
                }
                if (m_spinRoughRasterAngle && rj.contains("raster_angle")) {
                    m_spinRoughRasterAngle->setValue(rj.value("raster_angle", 0.0));
                }
                if (rj.contains("cut_direction")) {
                    std::string dStr = rj.value("cut_direction", "climb");
                    if (dStr == "conventional" && m_radioRoughConventional) m_radioRoughConventional->setChecked(true);
                    else if (m_radioRoughClimb) m_radioRoughClimb->setChecked(true);
                }
                if (rj.contains("start_point")) {
                    std::string spStr = rj.value("start_point", "inside");
                    if (spStr == "outside" && m_radioRoughStartOut) m_radioRoughStartOut->setChecked(true);
                    else if (m_radioRoughStartIn) m_radioRoughStartIn->setChecked(true);
                }
                if (rj.contains("profile_pass")) {
                    std::string ppStr = rj.value("profile_pass", "none");
                    if (ppStr == "first" && m_radioRoughProfileFirst) m_radioRoughProfileFirst->setChecked(true);
                    else if (ppStr == "last" && m_radioRoughProfileLast) m_radioRoughProfileLast->setChecked(true);
                    else if (m_radioRoughProfileNone) m_radioRoughProfileNone->setChecked(true);
                }
                if (m_chkRoughUseModelLimits && rj.contains("use_model_limits")) {
                    m_chkRoughUseModelLimits->setChecked(rj.value("use_model_limits", true));
                }
                if (m_spinRoughStartZ && rj.contains("start_z")) {
                    writeUnitMm(m_spinRoughStartZ, rj.value("start_z", 0.0));
                }
                if (m_spinRoughLastZ && rj.contains("last_z")) {
                    writeUnitMm(m_spinRoughLastZ, rj.value("last_z", -4.45));
                }
                if (m_spinRoughAllowance && rj.contains("machining_allowance")) {
                    writeUnitMm(m_spinRoughAllowance, rj.value("machining_allowance", 0.5));
                }
            }
        } catch (...) {}
    }

    updateRoughingUIState();
    calculateRoughingSlices();
    updateToolCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    m_btnCalculateNow->setText(tr("Update Now"));
}

void ToolpathSettingsDock::updateFeatureUIState() {
    if (m_strategy != cam::ToolpathStrategy::FeatureMachining) return;

    const bool isPositive = m_radioFeatPositive && m_radioFeatPositive->isChecked();
    const bool isCenterline = m_radioFeatCenterline && m_radioFeatCenterline->isChecked();

    if (m_lblFeatSize) {
        m_lblFeatSize->setText(isPositive ? tr("Feature Height:") : tr("Feature Depth:"));
    }
    if (m_featEdgeSection) {
        m_featEdgeSection->setVisible(!isCenterline);
    }
    if (m_featPositiveSectionHeader) m_featPositiveSectionHeader->setVisible(isPositive);
    if (m_featPositiveBody) m_featPositiveBody->setVisible(isPositive);

    if (m_featCutSectionHeader) m_featCutSectionHeader->setVisible(!isCenterline);
    if (m_featCutBody) m_featCutBody->setVisible(!isCenterline);

    const bool useConstAllowance = m_radioFeatConstAllowance && m_radioFeatConstAllowance->isChecked();
    if (m_spinFeatAllowance) {
        m_spinFeatAllowance->setEnabled(isPositive && useConstAllowance);
    }

    const bool isRoughingMode = m_radioFeatRoughing && m_radioFeatRoughing->isChecked();
    if (m_featRoughStrategyContainer) {
        m_featRoughStrategyContainer->setVisible(!isCenterline && isRoughingMode);
    }
    const bool isRasterRough = m_radioFeatRoughRaster && m_radioFeatRoughRaster->isChecked();
    if (m_spinFeatRasterAngle) {
        m_spinFeatRasterAngle->setEnabled(!isCenterline && isRoughingMode && isRasterRough);
    }

    const bool multiZ = m_chkFeatMultiZ && m_chkFeatMultiZ->isChecked();
    if (m_featMultiZContainer) {
        m_featMultiZContainer->setVisible(multiZ);
    }
}

void ToolpathSettingsDock::populateFeatureZListLinear() {
    const double total = m_spinFeatSize ? std::max(0.0, readUnitMm(m_spinFeatSize)) : 0.0;
    const int n = m_spinFeatZLayers ? std::max(1, m_spinFeatZLayers->value()) : 1;
    std::vector<double> depths;
    if (total > 1e-5) {
        depths.reserve(static_cast<size_t>(n));
        for (int i = 1; i <= n; ++i) {
            depths.push_back(total * static_cast<double>(i) / static_cast<double>(n));
        }
    }
    syncFeatureZListSorted(depths);
}

void ToolpathSettingsDock::syncFeatureZListSorted(const std::vector<double>& depths) {
    if (!m_listFeatZPasses) return;
    std::vector<double> cleaned;
    cleaned.reserve(depths.size());
    for (double d : depths) {
        if (d > 1e-5) cleaned.push_back(d);
    }
    std::sort(cleaned.begin(), cleaned.end());
    cleaned.erase(std::unique(cleaned.begin(), cleaned.end(), [](double a, double b) {
        return std::abs(a - b) < 1e-4;
    }), cleaned.end());

    const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
    const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
    m_listFeatZPasses->clear();
    for (double d : cleaned) {
        auto* item = new QListWidgetItem(QStringLiteral("%1%2")
            .arg(core::AppSettings::mmToUnit(d, m_displayUnit), 0, 'f', dec)
            .arg(sfx));
        item->setData(Qt::UserRole, d);
        m_listFeatZPasses->addItem(item);
    }
    if (m_listFeatZPasses->count() > 0) {
        m_listFeatZPasses->setCurrentRow(0);
    }
}

std::vector<double> ToolpathSettingsDock::currentFeatureZList() const {
    std::vector<double> out;
    if (!m_listFeatZPasses) return out;
    out.reserve(static_cast<size_t>(m_listFeatZPasses->count()));
    for (int i = 0; i < m_listFeatZPasses->count(); ++i) {
        const auto* item = m_listFeatZPasses->item(i);
        if (item) {
            out.push_back(item->data(Qt::UserRole).toDouble());
        }
    }
    return out;
}

cam::FeatureMachiningParams ToolpathSettingsDock::collectFeatureParams() const {
    cam::FeatureMachiningParams p;
    if (m_radioFeatNegative && m_radioFeatNegative->isChecked()) {
        p.featureType = cam::FeatureType::Negative;
    } else if (m_radioFeatCenterline && m_radioFeatCenterline->isChecked()) {
        p.featureType = cam::FeatureType::Centerline;
    } else {
        p.featureType = cam::FeatureType::Positive;
    }

    if (m_spinFeatSize) p.featureSize = readUnitMm(m_spinFeatSize);

    p.edgeReference = (m_radioFeatBottomEdge && m_radioFeatBottomEdge->isChecked())
        ? cam::FeatureEdgeReference::BottomEdge
        : cam::FeatureEdgeReference::TopEdge;
    if (m_chkFeatSharpenTop) p.sharpenTop = m_chkFeatSharpenTop->isChecked();
    if (m_chkFeatSharpenBase) p.sharpenBase = m_chkFeatSharpenBase->isChecked();

    if (m_spinFeatAllowance) p.featureAllowance = readUnitMm(m_spinFeatAllowance);
    if (m_chkFeatClearIslands) p.clearInternalIslands = m_chkFeatClearIslands->isChecked();
    p.positiveBoundaryMode = (m_radioFeatOuterLimit && m_radioFeatOuterLimit->isChecked())
        ? cam::FeaturePositiveBoundaryMode::OuterVectorLimit
        : cam::FeaturePositiveBoundaryMode::ConstantAllowance;

    p.cutMode = (m_radioFeatRoughing && m_radioFeatRoughing->isChecked())
        ? cam::FeatureCutMode::Roughing
        : cam::FeatureCutMode::ProfileOnly;
    p.roughingStrategy = (m_radioFeatRoughRaster && m_radioFeatRoughRaster->isChecked())
        ? cam::RoughingStrategy::Raster
        : cam::RoughingStrategy::Offset;
    if (m_spinFeatRasterAngle) p.rasterAngle = m_spinFeatRasterAngle->value();
    if (m_spinFeatOvercut) p.overcutDistance = readUnitMm(m_spinFeatOvercut);
    if (m_spinFeatWallAllowance) p.allowance = readUnitMm(m_spinFeatWallAllowance);

    if (m_chkFeatMultiZ) p.multipleZPasses = m_chkFeatMultiZ->isChecked();
    p.zPassDepths = currentFeatureZList();

    p.projectionMode = (m_radioFeatProjectTool && m_radioFeatProjectTool->isChecked())
        ? cam::FeatureReliefProjection::ProjectTool
        : cam::FeatureReliefProjection::DropTool;
    if (m_comboFeatCutDir) {
        p.cutDirection = static_cast<cam::PocketDirection>(m_comboFeatCutDir->currentData().toInt());
    }
    if (m_chkFeatStayDown) p.stayDown = m_chkFeatStayDown->isChecked();
    if (m_spinFeatTolerance) p.tolerance = readUnitMm(m_spinFeatTolerance);
    p.sequence = collectCutSequenceParams();

    if (m_spinSafeZ) p.safeZ = readUnitMm(m_spinSafeZ);
    if (m_spinHomeX) p.homeX = readUnitMm(m_spinHomeX);
    if (m_spinHomeY) p.homeY = readUnitMm(m_spinHomeY);
    if (m_spinHomeZ) p.homeZ = readUnitMm(m_spinHomeZ);
    if (m_spinStepover) p.stepover = readUnitMm(m_spinStepover);
    if (m_spinFeedRate) p.feedRate = readUnitMm(m_spinFeedRate);
    if (m_spinPlungeRate) p.plungeRate = readUnitMm(m_spinPlungeRate);
    if (m_spinSpindleRpm) p.spindleSpeed = m_spinSpindleRpm->value();
    if (m_spinToolNumber) p.toolNumber = m_spinToolNumber->value();

    p.zZeroPosition = m_stock.zZero;
    p.modelTopOffset = m_stock.topOffset;
    p.modelBottomOffset = m_stock.bottomOffset;

    return p;
}

void ToolpathSettingsDock::loadFromFeatureToolpath(const cam::Toolpath& tp) {
    setStrategyMode(cam::ToolpathStrategy::FeatureMachining);
    m_editingId = tp.id;
    m_originalName = QString::fromStdString(tp.name);
    m_txtName->setText(m_originalName);

    m_selectedTool = tp.tool;
    m_hasTool = (tp.tool.diameter > 0.0);
    updateToolUi(m_selectedTool);

    writeUnitMm(m_spinSafeZ, tp.safeZ > 0.0 ? tp.safeZ : 5.0);
    if (m_spinFeatTolerance) writeUnitMm(m_spinFeatTolerance, tp.tolerance > 0.0 ? tp.tolerance : 0.010);
    writeUnitMm(m_spinHomeX, tp.homeX);
    writeUnitMm(m_spinHomeY, tp.homeY);
    writeUnitMm(m_spinHomeZ, tp.homeZ > 0.0 ? tp.homeZ : 10.0);

    if (tp.stepdown > 0.0) writeUnitMm(m_spinStepdown, tp.stepdown);
    if (tp.stepover > 0.0) writeUnitMm(m_spinStepover, tp.stepover);
    if (tp.feedRate > 0.0) writeUnitMm(m_spinFeedRate, tp.feedRate);
    if (tp.plungeRate > 0.0) writeUnitMm(m_spinPlungeRate, tp.plungeRate);
    if (tp.spindleSpeed > 0.0) m_spinSpindleRpm->setValue(tp.spindleSpeed);
    m_spinToolNumber->setValue(tp.tool.toolNumber);

    if (!tp.extraParamsJson.empty()) {
        try {
            auto j = nlohmann::json::parse(tp.extraParamsJson);
            if (j.contains("feature_3d") && j["feature_3d"].is_object()) {
                const auto& fj = j["feature_3d"];
                const std::string ftStr = fj.value("feature_type", "positive");
                if (ftStr == "negative" && m_radioFeatNegative) m_radioFeatNegative->setChecked(true);
                else if (ftStr == "centerline" && m_radioFeatCenterline) m_radioFeatCenterline->setChecked(true);
                else if (m_radioFeatPositive) m_radioFeatPositive->setChecked(true);

                writeUnitMm(m_spinFeatSize, fj.value("feature_size", 2.0));

                const std::string erStr = fj.value("edge_reference", "top_edge");
                if (erStr == "bottom_edge" && m_radioFeatBottomEdge) m_radioFeatBottomEdge->setChecked(true);
                else if (m_radioFeatTopEdge) m_radioFeatTopEdge->setChecked(true);

                if (m_chkFeatSharpenTop) m_chkFeatSharpenTop->setChecked(fj.value("sharpen_top", false));
                if (m_chkFeatSharpenBase) m_chkFeatSharpenBase->setChecked(fj.value("sharpen_base", false));
                writeUnitMm(m_spinFeatAllowance, fj.value("feature_allowance", 5.0));
                if (m_chkFeatClearIslands) m_chkFeatClearIslands->setChecked(fj.value("clear_internal_islands", true));

                const std::string pbStr = fj.value("positive_boundary_mode", "constant_allowance");
                if (pbStr == "outer_vector_limit" && m_radioFeatOuterLimit) m_radioFeatOuterLimit->setChecked(true);
                else if (m_radioFeatConstAllowance) m_radioFeatConstAllowance->setChecked(true);

                const std::string cmStr = fj.value("cut_mode", "profile_only");
                if (cmStr == "roughing" && m_radioFeatRoughing) m_radioFeatRoughing->setChecked(true);
                else if (m_radioFeatProfileOnly) m_radioFeatProfileOnly->setChecked(true);

                const std::string rsStr = fj.value("roughing_strategy", "offset");
                if (rsStr == "raster" && m_radioFeatRoughRaster) m_radioFeatRoughRaster->setChecked(true);
                else if (m_radioFeatRoughOffset) m_radioFeatRoughOffset->setChecked(true);
                if (m_spinFeatRasterAngle) m_spinFeatRasterAngle->setValue(fj.value("raster_angle", 0.0));

                writeUnitMm(m_spinFeatOvercut, fj.value("overcut_distance", 0.0));
                writeUnitMm(m_spinFeatWallAllowance, fj.value("allowance", 0.0));
                if (m_chkFeatMultiZ) m_chkFeatMultiZ->setChecked(fj.value("multiple_z_passes", false));

                if (fj.contains("z_pass_depths") && fj["z_pass_depths"].is_array()) {
                    std::vector<double> depths;
                    for (const auto& v : fj["z_pass_depths"]) {
                        depths.push_back(v.get<double>());
                    }
                    syncFeatureZListSorted(depths);
                    if (m_spinFeatZLayers && !depths.empty()) {
                        m_spinFeatZLayers->setValue(static_cast<int>(depths.size()));
                    }
                } else if (m_listFeatZPasses) {
                    m_listFeatZPasses->clear();
                }

                const std::string pmStr = fj.value("projection_mode", "drop_tool");
                if (pmStr == "project_tool" && m_radioFeatProjectTool) m_radioFeatProjectTool->setChecked(true);
                else if (m_radioFeatDropTool) m_radioFeatDropTool->setChecked(true);

                if (m_comboFeatCutDir) {
                    const std::string cdStr = fj.value("cut_direction", "climb");
                    m_comboFeatCutDir->setCurrentIndex(cdStr == "conventional" ? 1 : 0);
                }
                if (m_chkFeatStayDown) m_chkFeatStayDown->setChecked(fj.value("stay_down", true));
            }
            if (j.contains("sequence") && j["sequence"].is_object()) {
                const auto& sj = j["sequence"];
                cam::CutSequenceParams seq;
                const std::string mStr = sj.value("mode", "optimise");
                if (mStr == "text_order") seq.mode = cam::CutSequenceMode::TextOrder;
                else if (mStr == "left_to_right") seq.mode = cam::CutSequenceMode::LeftToRight;
                else if (mStr == "right_to_left") seq.mode = cam::CutSequenceMode::RightToLeft;
                else if (mStr == "bottom_to_top") seq.mode = cam::CutSequenceMode::BottomToTop;
                else if (mStr == "top_to_bottom") seq.mode = cam::CutSequenceMode::TopToBottom;
                else if (mStr == "spiral_out") seq.mode = cam::CutSequenceMode::SpiralOut;
                else if (mStr == "spiral_in") seq.mode = cam::CutSequenceMode::SpiralIn;
                else if (mStr == "manual") { seq.mode = cam::CutSequenceMode::Manual; seq.manualMode = true; }
                else seq.mode = cam::CutSequenceMode::Optimise;
                seq.lockStartPoints = sj.value("lock_start_points", true);
                setCutSequenceParams(seq);
            } else {
                setCutSequenceParams(cam::CutSequenceParams{});
            }
        } catch (...) {}
    } else {
        setCutSequenceParams(cam::CutSequenceParams{});
    }

    updateFeatureUIState();
    updateToolCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    m_btnCalculateNow->setText(tr("Update Now"));
}

void ToolpathSettingsDock::closeEvent(QCloseEvent* event) {
    emit closed();
    QDockWidget::closeEvent(event);
}

void ToolpathSettingsDock::updateTheme(bool isLight) {
    m_isLight = isLight;
    updateBridgeIcons();
    if (!m_scrollArea) return;
    if (isLight) {
        m_scrollArea->setStyleSheet(QStringLiteral(
            "QScrollArea { background-color: #FFFFFF; border: none; }"
            "QWidget#ToolpathSettingsContent { background-color: #FFFFFF; }"
            "QWidget#CardBody {"
            "  background-color: #FAFAFA;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "}"
            "QWidget#CardBody QLabel { background: transparent; border: none; color: #18181B; font-size: 12px; }"
            "QWidget#CardBody QLabel#SubSectionTitle { color: #334155; font-weight: bold; font-size: 11px; }"
            "QWidget#CardBody QLabel#NoticeBanner { background-color: #F1F5F9; border: 1px solid #CBD5E1; border-radius: 4px; padding: 6px; color: #334155; font-size: 11px; }"
            "QWidget#CardBody QLabel:disabled, QLabel:disabled { color: #94A3B8; }"
            "QDoubleSpinBox, QSpinBox, QLineEdit {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "  color: #18181B;"
            "  padding: 3px 6px;"
            "  font-size: 12px;"
            "}"
            "QDoubleSpinBox:focus, QSpinBox:focus, QLineEdit:focus {"
            "  border: 1px solid #D97724;"
            "}"
            "QDoubleSpinBox:disabled, QSpinBox:disabled, QLineEdit:disabled {"
            "  background-color: #F1F5F9;"
            "  border: 1px solid #E2E8F0;"
            "  color: #94A3B8;"
            "}"
            "QComboBox {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "  color: #18181B;"
            "  padding: 3px 6px;"
            "  font-size: 12px;"
            "}"
            "QComboBox:hover { border-color: #D97724; }"
            "QComboBox:disabled {"
            "  background-color: #F1F5F9;"
            "  border: 1px solid #E2E8F0;"
            "  color: #94A3B8;"
            "}"
            "QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: top right; width: 16px; border: none; }"
            "QComboBox QAbstractItemView {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  color: #18181B;"
            "  selection-background-color: #EEEEEE;"
            "  selection-color: #18181B;"
            "  font-size: 12px;"
            "}"
            "QCheckBox { color: #18181B; font-size: 12px; spacing: 6px; background: transparent; }"
            "QCheckBox:disabled { color: #94A3B8; }"
            "QCheckBox::indicator {"
            "  width: 14px;"
            "  height: 14px;"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 3px;"
            "}"
            "QCheckBox::indicator:hover { border-color: #D97724; }"
            "QCheckBox::indicator:checked {"
            "  background-color: #D97724;"
            "  border-color: #D97724;"
            "  image: url(:/icons/icons/common/check.svg);"
            "}"
            "QCheckBox::indicator:disabled {"
            "  background-color: #F1F5F9;"
            "  border: 1px solid #E2E8F0;"
            "}"
            "QCheckBox::indicator:checked:disabled {"
            "  background-color: #CBD5E1;"
            "  border-color: #CBD5E1;"
            "  image: url(:/icons/icons/common/check.svg);"
            "}"
            "QRadioButton { color: #18181B; font-size: 12px; spacing: 6px; background: transparent; }"
            "QRadioButton:disabled { color: #94A3B8; }"
            "QRadioButton::indicator {"
            "  width: 14px;"
            "  height: 14px;"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 7px;"
            "}"
            "QRadioButton::indicator:hover { border-color: #D97724; }"
            "QRadioButton::indicator:checked {"
            "  background-color: #FFFFFF;"
            "  border-color: #D97724;"
            "  image: url(:/icons/icons/common/radio-dot.svg);"
            "}"
            "QRadioButton::indicator:disabled {"
            "  background-color: #F1F5F9;"
            "  border: 1px solid #E2E8F0;"
            "}"
            "QRadioButton::indicator:checked:disabled {"
            "  background-color: #F1F5F9;"
            "  border-color: #94A3B8;"
            "  image: url(:/icons/icons/common/radio-dot.svg);"
            "}"
            "QPushButton#CardBtn {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "  color: #18181B;"
            "  padding: 4px 8px;"
            "  font-size: 12px;"
            "}"
            "QPushButton#CardBtn:hover { background-color: #F1F5F9; border-color: #D97724; }"
            "QPushButton#CardBtn:disabled {"
            "  background-color: #F1F5F9;"
            "  border: 1px solid #E2E8F0;"
            "  color: #94A3B8;"
            "}"
            "QListWidget {"
            "  background-color: #FFFFFF;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "  color: #18181B;"
            "  font-size: 12px;"
            "}"
            "QListWidget::item:selected {"
            "  background-color: #D97724;"
            "  color: #FFFFFF;"
            "}"
            "QListWidget:disabled {"
            "  background-color: #F1F5F9;"
            "  border: 1px solid #E2E8F0;"
            "  color: #94A3B8;"
            "}"
            "QGroupBox {"
            "  background-color: #FAFAFA;"
            "  border: 1px solid #CBD5E1;"
            "  border-radius: 4px;"
            "  margin-top: 6px;"
            "  padding-top: 20px;"
            "  font-weight: 600;"
            "  font-size: 12px;"
            "  color: #18181B;"
            "}"
            "QGroupBox::title {"
            "  subcontrol-origin: padding;"
            "  subcontrol-position: top left;"
            "  left: 6px;"
            "  top: 4px;"
            "  background: transparent;"
            "  border: none;"
            "  border-left: 3px solid #D97724;"
            "  color: #18181B;"
            "  padding-left: 6px;"
            "}"
            "QLabel#SectionHeader {"
            "  background-color: #FFFFFF;"
            "  color: #18181B;"
            "  font-weight: 700;"
            "  font-size: 12px;"
            "  padding: 6px 10px;"
            "  border: 1px solid #CBD5E1;"
            "  border-left: 3px solid #D97724;"
            "  border-radius: 4px;"
            "}"
            "QPushButton#CollapsibleHeader {"
            "  background-color: #FFFFFF;"
            "  color: #18181B;"
            "  font-weight: 700;"
            "  font-size: 12px;"
            "  text-align: left;"
            "  padding: 6px 10px;"
            "  border: 1px solid #CBD5E1;"
            "  border-left: 3px solid #D97724;"
            "  border-radius: 4px;"
            "}"
            "QPushButton#CollapsibleHeader:hover {"
            "  background-color: #EEEEEE;"
            "  border-color: #CBD5E1;"
            "  border-left: 3px solid #FF8C00;"
            "  color: #18181B;"
            "}"
            "QPushButton#CollapsibleHeader:pressed {"
            "  background-color: #E2E8F0;"
            "}"
        ));
    } else {
        m_scrollArea->setStyleSheet(QStringLiteral(
            "QScrollArea { background-color: #141416; border: none; }"
            "QWidget#ToolpathSettingsContent { background-color: #141416; }"
            "QWidget#CardBody {"
            "  background-color: #18181b;"
            "  border: 1px solid #38383c;"
            "  border-radius: 4px;"
            "}"
            "QWidget#CardBody QLabel { background: transparent; border: none; color: #a1a1aa; font-size: 12px; }"
            "QWidget#CardBody QLabel#SubSectionTitle { color: #d4d4d8; font-weight: bold; font-size: 11px; }"
            "QWidget#CardBody QLabel#NoticeBanner { background-color: #1f1f23; border: 1px solid #38383c; border-radius: 4px; padding: 6px; color: #a1a1aa; font-size: 11px; }"
            "QWidget#CardBody QLabel:disabled, QLabel:disabled { color: #52525b; }"
            "QDoubleSpinBox, QSpinBox, QLineEdit {"
            "  background-color: #101013;"
            "  border: 1px solid #2e2e33;"
            "  border-radius: 4px;"
            "  color: #f4f4f5;"
            "  padding: 3px 6px;"
            "  font-size: 12px;"
            "}"
            "QDoubleSpinBox:focus, QSpinBox:focus, QLineEdit:focus {"
            "  border: 1px solid #D97724;"
            "}"
            "QDoubleSpinBox:disabled, QSpinBox:disabled, QLineEdit:disabled {"
            "  background-color: #101013;"
            "  border: 1px solid #27272a;"
            "  color: #52525b;"
            "}"
            "QComboBox {"
            "  background-color: #101013;"
            "  border: 1px solid #2e2e33;"
            "  border-radius: 4px;"
            "  color: #f4f4f5;"
            "  padding: 3px 6px;"
            "  font-size: 12px;"
            "}"
            "QComboBox:hover { border-color: #38383c; }"
            "QComboBox:disabled {"
            "  background-color: #101013;"
            "  border: 1px solid #27272a;"
            "  color: #52525b;"
            "}"
            "QComboBox::drop-down { subcontrol-origin: padding; subcontrol-position: top right; width: 16px; border: none; }"
            "QComboBox QAbstractItemView {"
            "  background-color: #18181b;"
            "  border: 1px solid #38383c;"
            "  color: #f4f4f5;"
            "  selection-background-color: #38383e;"
            "  selection-color: #ffffff;"
            "  font-size: 12px;"
            "}"
            "QCheckBox { color: #d4d4d8; font-size: 12px; spacing: 6px; background: transparent; }"
            "QCheckBox:disabled { color: #52525b; }"
            "QCheckBox::indicator {"
            "  width: 14px;"
            "  height: 14px;"
            "  background-color: #101013;"
            "  border: 1px solid #38383c;"
            "  border-radius: 3px;"
            "}"
            "QCheckBox::indicator:hover { border-color: #52525b; }"
            "QCheckBox::indicator:checked {"
            "  background-color: #D97724;"
            "  border-color: #D97724;"
            "  image: url(:/icons/icons/common/check.svg);"
            "}"
            "QCheckBox::indicator:disabled {"
            "  background-color: #141416;"
            "  border-color: #27272a;"
            "}"
            "QCheckBox::indicator:checked:disabled {"
            "  background-color: #38383c;"
            "  border-color: #38383c;"
            "  image: url(:/icons/icons/common/check.svg);"
            "}"
            "QRadioButton { color: #d4d4d8; font-size: 12px; spacing: 6px; background: transparent; }"
            "QRadioButton:disabled { color: #52525b; }"
            "QRadioButton::indicator {"
            "  width: 14px;"
            "  height: 14px;"
            "  background-color: #101013;"
            "  border: 1px solid #38383c;"
            "  border-radius: 7px;"
            "}"
            "QRadioButton::indicator:hover { border-color: #52525b; }"
            "QRadioButton::indicator:checked {"
            "  background-color: #18181b;"
            "  border-color: #D97724;"
            "  image: url(:/icons/icons/common/radio-dot.svg);"
            "}"
            "QRadioButton::indicator:disabled {"
            "  background-color: #141416;"
            "  border-color: #27272a;"
            "}"
            "QRadioButton::indicator:checked:disabled {"
            "  background-color: #141416;"
            "  border-color: #52525b;"
            "  image: url(:/icons/icons/common/radio-dot.svg);"
            "}"
            "QPushButton#CardBtn {"
            "  background-color: #222226;"
            "  border: 1px solid #38383c;"
            "  border-radius: 4px;"
            "  color: #f4f4f5;"
            "  padding: 4px 8px;"
            "  font-size: 12px;"
            "}"
            "QPushButton#CardBtn:hover { background-color: #2c2c32; border-color: #D97724; }"
            "QPushButton#CardBtn:disabled {"
            "  background-color: #18181b;"
            "  border: 1px solid #27272a;"
            "  color: #52525b;"
            "}"
            "QListWidget {"
            "  background-color: #101013;"
            "  border: 1px solid #2e2e33;"
            "  border-radius: 4px;"
            "  color: #f4f4f5;"
            "  font-size: 12px;"
            "}"
            "QListWidget::item:selected {"
            "  background-color: #D97724;"
            "  color: #ffffff;"
            "}"
            "QListWidget:disabled {"
            "  background-color: #141416;"
            "  border: 1px solid #27272a;"
            "  color: #52525b;"
            "}"
            "QGroupBox {"
            "  background-color: #18181b;"
            "  border: 1px solid #38383c;"
            "  border-radius: 4px;"
            "  margin-top: 6px;"
            "  padding-top: 20px;"
            "  font-weight: 600;"
            "  font-size: 12px;"
            "  color: #e4e4e7;"
            "}"
            "QGroupBox::title {"
            "  subcontrol-origin: padding;"
            "  subcontrol-position: top left;"
            "  left: 6px;"
            "  top: 4px;"
            "  background: transparent;"
            "  border: none;"
            "  border-left: 3px solid #D97724;"
            "  color: #e4e4e7;"
            "  padding-left: 6px;"
            "}"
            "QLabel#SectionHeader {"
            "  background-color: #18181b;"
            "  color: #e4e4e7;"
            "  font-weight: 700;"
            "  font-size: 12px;"
            "  padding: 6px 10px;"
            "  border: 1px solid #38383c;"
            "  border-left: 3px solid #D97724;"
            "  border-radius: 4px;"
            "}"
            "QPushButton#CollapsibleHeader {"
            "  background-color: #18181b;"
            "  color: #e4e4e7;"
            "  font-weight: 700;"
            "  font-size: 12px;"
            "  text-align: left;"
            "  padding: 6px 10px;"
            "  border: 1px solid #38383c;"
            "  border-left: 3px solid #D97724;"
            "  border-radius: 4px;"
            "}"
            "QPushButton#CollapsibleHeader:hover {"
            "  background-color: #222226;"
            "  border-color: #4a4a50;"
            "  border-left: 3px solid #FF8C00;"
            "  color: #ffffff;"
            "}"
            "QPushButton#CollapsibleHeader:pressed {"
            "  background-color: #1e1e22;"
            "}"
        ));
    }
}

void ToolpathSettingsDock::updateRoundoverUIState() {
    if (m_strategy != cam::ToolpathStrategy::Roundover2D) return;

    const bool autoDepth = !m_chkRoundoverAutoDepth || m_chkRoundoverAutoDepth->isChecked();
    if (m_spinFinishDepth) {
        m_spinFinishDepth->setEnabled(!autoDepth);
    }

    const double topFillet = m_spinRoundoverTopFillet ? readUnitMm(m_spinRoundoverTopFillet) : 0.0;
    const double radialAllow = m_spinRoundoverAllowance ? readUnitMm(m_spinRoundoverAllowance) : 0.0;

    if (m_hasTool) {
        const double tipR = (m_selectedTool.tipDiameter > 0.0) ? (m_selectedTool.tipDiameter * 0.5) : 0.0;
        const double effProfileH = m_selectedTool.effectiveAutoProfileDepth();
        const double autoDepthVal = effProfileH + topFillet;
        if (autoDepth && m_spinFinishDepth) {
            writeUnitMm(m_spinFinishDepth, autoDepthVal, true);
        }
        const double offsetDist = tipR + radialAllow;
        const QString sideLabel = (m_comboRoundoverSide && m_comboRoundoverSide->currentData().toInt() == static_cast<int>(cam::ProfileSide::Inside))
            ? tr("Inside (Pocket/Hole)")
            : tr("Outside (Outer Edge)");
        if (m_lblRoundoverHint) {
            const int dec = core::AppSettings::decimalsForUnit(m_displayUnit);
            const QString sfx = core::AppSettings::suffixForUnit(m_displayUnit);
            m_lblRoundoverHint->setText(tr(
                "%1 | XY center offset: %2%5 (tip R %3 + allow %4) | Plunges clear outside stock via tangent Arc Lead-In.")
                .arg(sideLabel)
                .arg(core::AppSettings::mmToUnit(offsetDist, m_displayUnit), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(tipR, m_displayUnit), 0, 'f', dec)
                .arg(core::AppSettings::mmToUnit(radialAllow, m_displayUnit), 0, 'f', dec)
                .arg(sfx));
        }
    } else if (m_lblRoundoverHint) {
        m_lblRoundoverHint->setText(tr("Select a Roundover / Moulding tool. Always enters clear with safe tangent Arc Lead-In/Out."));
    }
}

cam::RoundoverParams ToolpathSettingsDock::collectRoundoverParams() const {
    cam::RoundoverParams p;
    p.side = m_comboRoundoverSide
        ? static_cast<cam::ProfileSide>(m_comboRoundoverSide->currentData().toInt())
        : cam::ProfileSide::Outside;
    if (p.side != cam::ProfileSide::Inside) {
        p.side = cam::ProfileSide::Outside;
    }
    p.autoDepth = m_chkRoundoverAutoDepth ? m_chkRoundoverAutoDepth->isChecked() : true;
    p.topFillet = m_spinRoundoverTopFillet ? readUnitMm(m_spinRoundoverTopFillet) : 0.0;
    p.radialAllowance = m_spinRoundoverAllowance ? readUnitMm(m_spinRoundoverAllowance) : 0.0;
    p.leadRadius = m_spinRoundoverLeadRadius ? readUnitMm(m_spinRoundoverLeadRadius) : 0.0;
    p.leadOvercut = m_spinRoundoverLeadOvercut ? readUnitMm(m_spinRoundoverLeadOvercut) : 0.0;
    p.sharpCorners = m_chkRoundoverSharpCorners ? m_chkRoundoverSharpCorners->isChecked() : false;

    p.startDepth = m_spinStartDepth ? readUnitMm(m_spinStartDepth) : 0.0;
    const double finishMag = m_spinFinishDepth ? std::abs(readUnitMm(m_spinFinishDepth)) : 6.35;
    p.targetDepth = p.startDepth - finishMag;
    p.stepdown = m_spinStepdown ? readUnitMm(m_spinStepdown) : 0.0;

    p.safeZ = m_spinSafeZ ? readUnitMm(m_spinSafeZ) : 5.0;
    p.homeX = m_spinHomeX ? readUnitMm(m_spinHomeX) : 0.0;
    p.homeY = m_spinHomeY ? readUnitMm(m_spinHomeY) : 0.0;
    p.homeZ = m_spinHomeZ ? readUnitMm(m_spinHomeZ) : 10.0;
    p.feedRate = m_spinFeedRate ? readUnitMm(m_spinFeedRate) : 2000.0;
    p.plungeRate = m_spinPlungeRate ? readUnitMm(m_spinPlungeRate) : 600.0;
    p.spindleSpeed = m_spinSpindleRpm ? m_spinSpindleRpm->value() : 18000.0;
    p.toolNumber = m_spinToolNumber ? m_spinToolNumber->value() : 1;
    p.climbCutting = (m_comboDirection && m_comboDirection->currentIndex() == 0);
    p.tolerance = m_spinTolerance ? readUnitMm(m_spinTolerance) : 0.01;
    p.sequence = collectCutSequenceParams();
    return p;
}

void ToolpathSettingsDock::loadFromRoundoverToolpath(const cam::Toolpath& tp) {
    setStrategyMode(cam::ToolpathStrategy::Roundover2D);
    m_editingId = tp.id;
    m_originalName = QString::fromStdString(tp.name);
    m_txtName->setText(m_originalName);

    m_selectedTool = tp.tool;
    m_hasTool = (tp.tool.effectiveOuterDiameter() > 0.0);
    updateToolUi(m_selectedTool);

    writeUnitMm(m_spinStartDepth, tp.startDepth);
    writeUnitMm(m_spinFinishDepth, std::abs(tp.targetDepth - tp.startDepth));
    writeUnitMm(m_spinStepdown, tp.stepdown);
    writeUnitMm(m_spinSafeZ, tp.safeZ > 0.0 ? tp.safeZ : 5.0);
    writeUnitMm(m_spinTolerance, tp.tolerance > 0.0 ? tp.tolerance : 0.010);
    writeUnitMm(m_spinHomeX, tp.homeX);
    writeUnitMm(m_spinHomeY, tp.homeY);
    writeUnitMm(m_spinHomeZ, tp.homeZ > 0.0 ? tp.homeZ : 10.0);

    if (tp.feedRate > 0.0) writeUnitMm(m_spinFeedRate, tp.feedRate);
    if (tp.plungeRate > 0.0) writeUnitMm(m_spinPlungeRate, tp.plungeRate);
    if (tp.spindleSpeed > 0.0) m_spinSpindleRpm->setValue(tp.spindleSpeed);
    m_spinToolNumber->setValue(tp.tool.toolNumber > 0 ? tp.tool.toolNumber : 1);

    if (!tp.extraParamsJson.empty()) {
        try {
            auto j = nlohmann::json::parse(tp.extraParamsJson);
            const auto parseSeqObj = [](const nlohmann::json& sj) {
                cam::CutSequenceParams seq;
                const std::string mStr = sj.value("mode", "optimise");
                if (mStr == "text_order") seq.mode = cam::CutSequenceMode::TextOrder;
                else if (mStr == "left_to_right") seq.mode = cam::CutSequenceMode::LeftToRight;
                else if (mStr == "right_to_left") seq.mode = cam::CutSequenceMode::RightToLeft;
                else if (mStr == "bottom_to_top") seq.mode = cam::CutSequenceMode::BottomToTop;
                else if (mStr == "top_to_bottom") seq.mode = cam::CutSequenceMode::TopToBottom;
                else if (mStr == "spiral_out") seq.mode = cam::CutSequenceMode::SpiralOut;
                else if (mStr == "spiral_in") seq.mode = cam::CutSequenceMode::SpiralIn;
                else if (mStr == "manual") { seq.mode = cam::CutSequenceMode::Manual; seq.manualMode = true; }
                seq.lockStartPoints = sj.value("lock_start_points", true);
                return seq;
            };
            if (j.contains("roundover") && j["roundover"].is_object()) {
                const auto& r = j["roundover"];
                const std::string sideStr = r.value("side", "outside");
                if (m_comboRoundoverSide) {
                    const int idx = m_comboRoundoverSide->findData(static_cast<int>(
                        sideStr == "inside" ? cam::ProfileSide::Inside : cam::ProfileSide::Outside));
                    m_comboRoundoverSide->setCurrentIndex(idx >= 0 ? idx : 0);
                }
                writeUnitMm(m_spinRoundoverTopFillet, r.value("top_fillet", 0.0));
                writeUnitMm(m_spinRoundoverAllowance, r.value("radial_allowance", 0.0));
                if (m_chkRoundoverAutoDepth) m_chkRoundoverAutoDepth->setChecked(r.value("auto_depth", true));
                writeUnitMm(m_spinRoundoverLeadRadius, r.value("lead_radius", 0.0));
                writeUnitMm(m_spinRoundoverLeadOvercut, r.value("lead_overcut", 0.0));
                if (m_chkRoundoverSharpCorners) m_chkRoundoverSharpCorners->setChecked(r.value("sharp_corners", false));
                if (m_comboDirection) {
                    m_comboDirection->setCurrentIndex(r.value("climb_cutting", true) ? 0 : 1);
                }
                if (r.contains("sequence") && r["sequence"].is_object()) {
                    setCutSequenceParams(parseSeqObj(r["sequence"]));
                }
            }
            if (j.contains("sequence") && j["sequence"].is_object()) {
                setCutSequenceParams(parseSeqObj(j["sequence"]));
            } else if (!j.contains("roundover")) {
                setCutSequenceParams(cam::CutSequenceParams{});
            }
        } catch (...) {}
    } else {
        setCutSequenceParams(cam::CutSequenceParams{});
    }

    updateRoundoverUIState();
    updateToolCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    m_btnCalculateNow->setText(tr("Update Now"));
}

bool ToolpathSettingsDock::applyLegacyAutoFill(cam::ToolpathStrategy targetStrategy,
                                               const cam::Toolpath& legacyTp,
                                               const QString& suggestedUniqueName,
                                               const std::vector<db::ToolDefinition>* dbToolsOverride,
                                               db::ToolDefinition* outMatchedDbTool) {
    setStrategyMode(targetStrategy);
    resetToDefaults();
    m_editingId = 0;

    if (m_txtName && !suggestedUniqueName.trimmed().isEmpty()) {
        m_txtName->setText(suggestedUniqueName.trimmed());
    }

    std::vector<db::ToolDefinition> loadedTools;
    const std::vector<db::ToolDefinition>* toolsPtr = dbToolsOverride;
    if (!toolsPtr) {
        const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(appData);
        db::ToolDatabase tdb;
        if (tdb.open((appData + QStringLiteral("/tools.db")).toStdString())) {
            tdb.populateDefaultTools();
            loadedTools = tdb.getAllTools();
        }
        toolsPtr = &loadedTools;
    }

    auto toLowerAscii = [](const std::string& s) {
        std::string out = s;
        std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return out;
    };

    const db::ToolDefinition* bestMatch = nullptr;
    if (legacyTp.tool.diameter > 1e-6 && toolsPtr && !toolsPtr->empty()) {
        double bestScore = std::numeric_limits<double>::max();
        const std::string legacyNameLower = toLowerAscii(legacyTp.tool.name);
        for (const auto& candidate : *toolsPtr) {
            if (candidate.type != legacyTp.tool.type) continue;
            const double diaDiff = std::abs(candidate.diameter - legacyTp.tool.diameter);
            if (diaDiff > 0.05) continue;

            double angleDiff = 0.0;
            if ((candidate.type == db::ToolType::VBit ||
                 candidate.type == db::ToolType::Engraving ||
                 candidate.type == db::ToolType::TaperedBallNose) &&
                legacyTp.tool.vAngle > 0.0 && candidate.vAngle > 0.0) {
                angleDiff = std::abs(candidate.vAngle - legacyTp.tool.vAngle);
                if (angleDiff > 1.0) continue;
            }

            double cornerDiff = 0.0;
            if ((candidate.type == db::ToolType::BullNose ||
                 candidate.type == db::ToolType::Roundover ||
                 candidate.type == db::ToolType::TaperedBallNose) &&
                legacyTp.tool.cornerRadius > 0.0 && candidate.cornerRadius > 0.0) {
                cornerDiff = std::abs(candidate.cornerRadius - legacyTp.tool.cornerRadius);
                if (cornerDiff > 0.05) continue;
            }

            double score = diaDiff * 100.0 + angleDiff + cornerDiff * 50.0;
            if (!legacyNameLower.empty() && toLowerAscii(candidate.name) == legacyNameLower) {
                score -= 10.0;
            }
            if (score < bestScore) {
                bestScore = score;
                bestMatch = &candidate;
            }
        }
    }

    bool matchedDbTool = false;
    if (bestMatch) {
        updateToolUi(*bestMatch);
        matchedDbTool = true;
        if (outMatchedDbTool) *outMatchedDbTool = *bestMatch;
    } else {
        m_hasTool = false;
        m_selectedTool = db::ToolDefinition{};
        if (m_lblToolName) {
            m_lblToolName->setText(tr("<i>No matching tool in DB — click Select...</i>"));
        }
    }

    // Apply numeric cutting parameters from the legacy reference (operator can still pick/swap tool)
    if (legacyTp.stepover > 0.0 && m_spinStepover) writeUnitMm(m_spinStepover, legacyTp.stepover);
    if (legacyTp.stepdown > 0.0 && m_spinStepdown) writeUnitMm(m_spinStepdown, legacyTp.stepdown);
    if (legacyTp.feedRate > 0.0 && m_spinFeedRate) writeUnitMm(m_spinFeedRate, legacyTp.feedRate);
    if (legacyTp.plungeRate > 0.0 && m_spinPlungeRate) writeUnitMm(m_spinPlungeRate, legacyTp.plungeRate);
    if (legacyTp.spindleSpeed > 0.0 && m_spinSpindleRpm) m_spinSpindleRpm->setValue(legacyTp.spindleSpeed);
    if (legacyTp.tool.toolNumber > 0 && m_spinToolNumber) m_spinToolNumber->setValue(legacyTp.tool.toolNumber);

    writeUnitMm(m_spinStartDepth, legacyTp.startDepth);
    const double cutDepth = std::abs(legacyTp.targetDepth - legacyTp.startDepth);
    if (cutDepth > 1e-6) {
        writeUnitMm(m_spinFinishDepth, cutDepth);
    }
    if (legacyTp.safeZ > 0.0) writeUnitMm(m_spinSafeZ, legacyTp.safeZ);
    if (legacyTp.homeZ > 0.0) writeUnitMm(m_spinHomeZ, legacyTp.homeZ);
    if (legacyTp.tolerance > 0.0) writeUnitMm(m_spinTolerance, legacyTp.tolerance);

    nlohmann::json meta;
    if (!legacyTp.legacyMetadataJson.empty()) {
        try {
            meta = nlohmann::json::parse(legacyTp.legacyMetadataJson);
        } catch (...) {
            meta = nlohmann::json{};
        }
    }

    const double allowanceMm = meta.value("allowance_mm", 0.0);
    const std::string sideLower = toLowerAscii(meta.value("profile_side", std::string("")));
    const std::string dirLower = toLowerAscii(meta.value("cut_direction", std::string("")));
    const bool hasRamping = meta.contains("do_ramping");
    const bool doRamping = meta.value("do_ramping", false);
    const bool hasBridges = meta.contains("add_bridges");
    const bool addBridges = meta.value("add_bridges", false);
    const bool hasPeck = meta.contains("peck_drilling");
    const bool peckDrilling = meta.value("peck_drilling", false);
    const bool hasLimitMax = meta.contains("limit_max_depth");
    const bool limitMaxDepth = meta.value("limit_max_depth", false);
    const bool hasRasterAngle = meta.contains("raster_angle");
    const double rasterAngle = meta.value("raster_angle", 0.0);
    const std::string areaLower = toLowerAscii(meta.value("area_title", std::string("")));

    switch (targetStrategy) {
        case cam::ToolpathStrategy::Profile2D:
            if (m_comboSide && !sideLower.empty()) {
                cam::ProfileSide s = cam::ProfileSide::Outside;
                if (sideLower.find("inside") != std::string::npos) s = cam::ProfileSide::Inside;
                else if (sideLower.find("along") != std::string::npos || sideLower.find("on") != std::string::npos) s = cam::ProfileSide::Along;
                const int idx = m_comboSide->findData(static_cast<int>(s));
                if (idx >= 0) m_comboSide->setCurrentIndex(idx);
            }
            if (m_spinAllowance && meta.contains("allowance_mm")) writeUnitMm(m_spinAllowance, allowanceMm);
            if (m_comboDirection && !dirLower.empty()) {
                m_comboDirection->setCurrentIndex(dirLower.find("conventional") != std::string::npos ? 1 : 0);
            }
            if (m_chkRamping && hasRamping) m_chkRamping->setChecked(doRamping);
            if (m_chkHoldingTabs && hasBridges) m_chkHoldingTabs->setChecked(addBridges);
            updateProfileUIState();
            updateHoldingTabsUIState();
            break;

        case cam::ToolpathStrategy::Pocket2D:
            if (m_spinPocketAllowance && meta.contains("allowance_mm")) writeUnitMm(m_spinPocketAllowance, allowanceMm);
            if (m_spinPocketTolerance && legacyTp.tolerance > 0.0) writeUnitMm(m_spinPocketTolerance, legacyTp.tolerance);
            if (m_comboPocketDirection && !dirLower.empty()) {
                m_comboPocketDirection->setCurrentIndex(dirLower.find("conventional") != std::string::npos ? 1 : 0);
            }
            if (m_spinPocketRasterAngle && hasRasterAngle) m_spinPocketRasterAngle->setValue(rasterAngle);
            if (m_chkRamping && hasRamping) m_chkRamping->setChecked(doRamping);
            updatePocketUIState();
            break;

        case cam::ToolpathStrategy::VCarve:
            if (m_chkLimitMaxDepth && hasLimitMax) m_chkLimitMaxDepth->setChecked(limitMaxDepth);
            if (m_spinVCarveMaxDepth && cutDepth > 1e-6) {
                writeUnitMm(m_spinVCarveMaxDepth, cutDepth);
                if (m_chkLimitMaxDepth) m_spinVCarveMaxDepth->setEnabled(m_chkLimitMaxDepth->isChecked());
            }
            updateLimitDepthDisplay();
            break;

        case cam::ToolpathStrategy::Drilling:
            if (m_chkUsePeckDrilling && hasPeck) m_chkUsePeckDrilling->setChecked(peckDrilling);
            updateDrillingUIState();
            break;

        case cam::ToolpathStrategy::Relief3D:
            if (m_comboReliefArea && !areaLower.empty()) {
                int areaIdx = 0;
                if (areaLower.find("selected") != std::string::npos || areaLower.find("vector") != std::string::npos) {
                    areaIdx = 1;
                } else if (areaLower.find("auto") != std::string::npos) {
                    areaIdx = 2;
                }
                m_comboReliefArea->setCurrentIndex(areaIdx);
            }
            if (m_spinReliefRasterAngle && hasRasterAngle) m_spinReliefRasterAngle->setValue(rasterAngle);
            if (dirLower.find("conventional") != std::string::npos) {
                if (m_radioReliefConventional) m_radioReliefConventional->setChecked(true);
            } else if (!dirLower.empty()) {
                if (m_radioReliefClimb) m_radioReliefClimb->setChecked(true);
            }
            updateReliefUIState();
            break;

        case cam::ToolpathStrategy::ZLevelRoughing:
            if (!areaLower.empty()) {
                if ((areaLower.find("selected") != std::string::npos || areaLower.find("vector") != std::string::npos) && m_radioRoughAreaVector) {
                    m_radioRoughAreaVector->setChecked(true);
                } else if (areaLower.find("auto") != std::string::npos && m_radioRoughAreaAuto) {
                    m_radioRoughAreaAuto->setChecked(true);
                } else if (m_radioRoughAreaWhole) {
                    m_radioRoughAreaWhole->setChecked(true);
                }
            }
            if (m_spinRoughStartZ) writeUnitMm(m_spinRoughStartZ, legacyTp.startDepth);
            if (m_spinRoughLastZ && legacyTp.targetDepth != 0.0) {
                writeUnitMm(m_spinRoughLastZ, legacyTp.targetDepth);
            }
            if (m_spinRoughAllowance && meta.contains("allowance_mm")) writeUnitMm(m_spinRoughAllowance, allowanceMm);
            if (m_spinRoughRasterAngle && hasRasterAngle) m_spinRoughRasterAngle->setValue(rasterAngle);
            if (dirLower.find("conventional") != std::string::npos) {
                if (m_radioRoughConventional) m_radioRoughConventional->setChecked(true);
            } else if (!dirLower.empty()) {
                if (m_radioRoughClimb) m_radioRoughClimb->setChecked(true);
            }
            if (m_chkRamping && hasRamping) m_chkRamping->setChecked(doRamping);
            updateRoughingUIState();
            calculateRoughingSlices();
            break;

        case cam::ToolpathStrategy::FeatureMachining:
            if (m_spinFeatWallAllowance && meta.contains("allowance_mm")) writeUnitMm(m_spinFeatWallAllowance, allowanceMm);
            if (m_spinFeatTolerance && legacyTp.tolerance > 0.0) writeUnitMm(m_spinFeatTolerance, legacyTp.tolerance);
            if (m_spinFeatRasterAngle && hasRasterAngle) m_spinFeatRasterAngle->setValue(rasterAngle);
            if (m_comboFeatCutDir && !dirLower.empty()) {
                m_comboFeatCutDir->setCurrentIndex(dirLower.find("conventional") != std::string::npos ? 1 : 0);
            }
            updateFeatureUIState();
            break;

        case cam::ToolpathStrategy::Roundover2D:
            if (m_comboRoundoverSide && !sideLower.empty()) {
                const cam::ProfileSide s = (sideLower.find("inside") != std::string::npos)
                    ? cam::ProfileSide::Inside : cam::ProfileSide::Outside;
                const int idx = m_comboRoundoverSide->findData(static_cast<int>(s));
                if (idx >= 0) m_comboRoundoverSide->setCurrentIndex(idx);
            }
            if (m_spinRoundoverAllowance && meta.contains("allowance_mm")) writeUnitMm(m_spinRoundoverAllowance, allowanceMm);
            if (m_comboDirection && !dirLower.empty()) {
                m_comboDirection->setCurrentIndex(dirLower.find("conventional") != std::string::npos ? 1 : 0);
            }
            updateRoundoverUIState();
            break;

        case cam::ToolpathStrategy::Halftone:
            break;
    }

    updateRampingUIState();
    updateToolCollapsibleText();
    updateSpecialCollapsibleText();
    updateSafeZCollapsibleText();
    updateMaterialCollapsibleText();
    m_btnCalculateNow->setText(tr("Calculate Now"));
    return matchedDbTool;
}

} // namespace degmill::ui
