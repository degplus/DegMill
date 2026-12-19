// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ui/LegacyToolpathInfoDialog.hpp"
#include "ui/UiTranslationHelpers.hpp"
#include "core/AppSettings.hpp"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QStringList>
#include <QVBoxLayout>
#include <nlohmann/json.hpp>

#include <cmath>

namespace degmill::ui {

namespace {

QString legacyDialogStyleSheet(bool isLight) {
    if (isLight) {
        return QStringLiteral(
            "QDialog#LegacyTpRoot { background-color: #FFFFFF; color: #18181B; }"
            "QWidget#LegacyTpTitleBar, QWidget#LegacyTpFooter { background-color: #F8FAFC; }"
            "QWidget#LegacyTpTitleBar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#LegacyTpFooter { border-top: 1px solid #E2E8F0; }"
            "QLabel#LegacyTpTitle { color: #18181B; font-size: 13px; font-weight: 700; }"
            "QLabel#LegacyTpBadge { background-color: rgba(217, 119, 36, 0.14); color: #D97724; "
            "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 2px 8px; "
            "  font-size: 10px; font-weight: 700; }"
            "QScrollArea#LegacyTpScroll, QWidget#LegacyTpScrollBody { background-color: #FFFFFF; border: none; }"
            "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #CBD5E1; border-radius: 6px; "
            "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
            "  background-color: #FAFAFA; color: #18181B; }"
            "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
            "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #18181B; padding-left: 6px; }"
            "QLabel { color: #18181B; font-size: 11px; }"
            "QLabel#LegacyTpKey { color: #64748B; font-weight: 600; font-size: 11px; }"
            "QLabel#LegacyTpVal { color: #18181B; font-weight: 600; font-size: 11px; }"
            "QLabel:disabled { color: #94A3B8; }"
            "QComboBox { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; "
            "  border-radius: 5px; padding: 4px 8px; font-size: 11px; font-weight: 600; }"
            "QComboBox:hover { border-color: #64748B; }"
            "QComboBox:focus { border: 1px solid #D97724; }"
            "QComboBox:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QComboBox QAbstractItemView { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; "
            "  selection-background-color: #EEEEEE; selection-color: #18181B; }"
            "QPushButton { background-color: #F1F2F4; color: #18181B; border: 1px solid #CBD5E1; "
            "  border-radius: 5px; padding: 6px 12px; font-size: 11px; font-weight: 600; }"
            "QPushButton:hover { background-color: #EEEEEE; border-color: #D97724; }"
            "QPushButton:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QPushButton#LegacyTpBtnPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
            "QPushButton#LegacyTpBtnPrimary:hover { background-color: #E58430; border-color: #E58430; }"
            "QPushButton#LegacyTpBtnPrimary:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
        );
    }

    return QStringLiteral(
        "QDialog#LegacyTpRoot { background-color: #18181B; color: #E4E4E7; }"
        "QWidget#LegacyTpTitleBar, QWidget#LegacyTpFooter { background-color: #141417; }"
        "QWidget#LegacyTpTitleBar { border-bottom: 1px solid #27272A; }"
        "QWidget#LegacyTpFooter { border-top: 1px solid #27272A; }"
        "QLabel#LegacyTpTitle { color: #E4E4E7; font-size: 13px; font-weight: 700; }"
        "QLabel#LegacyTpBadge { background-color: rgba(217, 119, 36, 0.16); color: #D97724; "
        "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 2px 8px; "
        "  font-size: 10px; font-weight: 700; }"
        "QScrollArea#LegacyTpScroll, QWidget#LegacyTpScrollBody { background-color: #18181B; border: none; }"
        "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #38383C; border-radius: 6px; "
        "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
        "  background-color: #18181B; color: #E4E4E7; }"
        "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
        "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #E4E4E7; padding-left: 6px; }"
        "QLabel { color: #E4E4E7; font-size: 11px; }"
        "QLabel#LegacyTpKey { color: #A1A1AA; font-weight: 600; font-size: 11px; }"
        "QLabel#LegacyTpVal { color: #E4E4E7; font-weight: 600; font-size: 11px; }"
        "QLabel:disabled { color: #52525B; }"
        "QComboBox { background-color: #101013; color: #E4E4E7; border: 1px solid #2E2E33; "
        "  border-radius: 5px; padding: 4px 8px; font-size: 11px; font-weight: 600; }"
        "QComboBox:hover { border-color: #A1A1AA; }"
        "QComboBox:focus { border: 1px solid #D97724; }"
        "QComboBox:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QComboBox QAbstractItemView { background-color: #18181B; color: #E4E4E7; border: 1px solid #38383C; "
        "  selection-background-color: #27272A; selection-color: #E4E4E7; }"
        "QPushButton { background-color: #222226; color: #E4E4E7; border: 1px solid #38383C; "
        "  border-radius: 5px; padding: 6px 12px; font-size: 11px; font-weight: 600; }"
        "QPushButton:hover { background-color: #2A2A2F; border-color: #D97724; }"
        "QPushButton:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QPushButton#LegacyTpBtnPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
        "QPushButton#LegacyTpBtnPrimary:hover { background-color: #E58430; border-color: #E58430; }"
        "QPushButton#LegacyTpBtnPrimary:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
    );
}

QString toolTypeDisplayName(db::ToolType type) {
    switch (type) {
        case db::ToolType::EndMill:         return LegacyToolpathInfoDialog::tr("End Mill");
        case db::ToolType::BallNose:        return LegacyToolpathInfoDialog::tr("Ball Nose");
        case db::ToolType::TaperedBallNose: return LegacyToolpathInfoDialog::tr("Tapered Ball Nose");
        case db::ToolType::VBit:            return LegacyToolpathInfoDialog::tr("V-Bit");
        case db::ToolType::Engraving:       return LegacyToolpathInfoDialog::tr("Engraving");
        case db::ToolType::BullNose:        return LegacyToolpathInfoDialog::tr("Bull Nose");
        case db::ToolType::Drill:           return LegacyToolpathInfoDialog::tr("Drill");
        case db::ToolType::Roundover:       return LegacyToolpathInfoDialog::tr("Roundover");
        case db::ToolType::FormTool:        return LegacyToolpathInfoDialog::tr("Form Tool");
    }
    return LegacyToolpathInfoDialog::tr("End Mill");
}

QLabel* makeKeyLabel(const QString& text, QWidget* parent) {
    auto* lbl = new QLabel(text, parent);
    lbl->setObjectName(QStringLiteral("LegacyTpKey"));
    return lbl;
}

QLabel* makeValLabel(QWidget* parent) {
    auto* lbl = new QLabel(QStringLiteral("—"), parent);
    lbl->setObjectName(QStringLiteral("LegacyTpVal"));
    lbl->setWordWrap(true);
    lbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return lbl;
}

} // namespace

LegacyToolpathInfoDialog::LegacyToolpathInfoDialog(QWidget* parent)
    : QDialog(parent, Qt::Window | Qt::WindowTitleHint | Qt::WindowCloseButtonHint) {
    setObjectName(QStringLiteral("LegacyTpRoot"));
    setWindowTitle(tr("Legacy Toolpath Reference"));
    setModal(false);
    resize(480, 680);
    setMinimumSize(430, 500);
    setupUi();
    updateTheme(false);

    connect(&core::AppSettings::instance(), &core::AppSettings::settingsChanged,
            this, &LegacyToolpathInfoDialog::onAppSettingsChanged);
}

void LegacyToolpathInfoDialog::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Header
    auto* titleBar = new QWidget(this);
    titleBar->setObjectName(QStringLiteral("LegacyTpTitleBar"));
    auto* tbLayout = new QHBoxLayout(titleBar);
    tbLayout->setContentsMargins(14, 10, 14, 10);
    m_lblTitle = new QLabel(tr("Legacy Toolpath Reference"), titleBar);
    m_lblTitle->setObjectName(QStringLiteral("LegacyTpTitle"));
    auto* badge = new QLabel(tr("READ-ONLY"), titleBar);
    badge->setObjectName(QStringLiteral("LegacyTpBadge"));
    tbLayout->addWidget(m_lblTitle);
    tbLayout->addStretch();
    tbLayout->addWidget(badge);
    root->addWidget(titleBar);

    // Scrollable body
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("LegacyTpScroll"));
    scroll->setWidgetResizable(true);
    auto* body = new QWidget(scroll);
    body->setObjectName(QStringLiteral("LegacyTpScrollBody"));
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(12, 10, 12, 12);
    bodyLayout->setSpacing(8);

    // Card 1: LEGACY OPERATION
    auto* grpOp = new QGroupBox(tr("LEGACY OPERATION"), body);
    auto* formOp = new QFormLayout(grpOp);
    formOp->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    formOp->setHorizontalSpacing(14);
    formOp->setVerticalSpacing(4);
    m_lblOpName = makeValLabel(grpOp);
    m_lblStrategy = makeValLabel(grpOp);
    m_lblStatus = makeValLabel(grpOp);
    formOp->addRow(makeKeyLabel(tr("Operation Name:"), grpOp), m_lblOpName);
    formOp->addRow(makeKeyLabel(tr("Strategy:"), grpOp), m_lblStrategy);
    formOp->addRow(makeKeyLabel(tr("Status:"), grpOp), m_lblStatus);
    bodyLayout->addWidget(grpOp);

    // Card 2: TOOL SPECIFICATION (individual row per parameter)
    auto* grpTool = new QGroupBox(tr("TOOL SPECIFICATION"), body);
    auto* formTool = new QFormLayout(grpTool);
    formTool->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    formTool->setHorizontalSpacing(14);
    formTool->setVerticalSpacing(4);
    m_lblToolName = makeValLabel(grpTool);
    m_lblToolNumber = makeValLabel(grpTool);
    m_lblToolType = makeValLabel(grpTool);
    m_lblToolDiam = makeValLabel(grpTool);
    m_lblToolAngle = makeValLabel(grpTool);
    m_lblToolRadius = makeValLabel(grpTool);
    m_lblStepdown = makeValLabel(grpTool);
    m_lblStepover = makeValLabel(grpTool);
    m_lblToolSpindle = makeValLabel(grpTool);
    m_lblFeedRate = makeValLabel(grpTool);
    m_lblPlungeRate = makeValLabel(grpTool);
    formTool->addRow(makeKeyLabel(tr("Tool Name:"), grpTool), m_lblToolName);
    formTool->addRow(makeKeyLabel(tr("Tool Number:"), grpTool), m_lblToolNumber);
    formTool->addRow(makeKeyLabel(tr("Type:"), grpTool), m_lblToolType);
    formTool->addRow(makeKeyLabel(tr("Diameter:"), grpTool), m_lblToolDiam);
    formTool->addRow(makeKeyLabel(tr("Angle:"), grpTool), m_lblToolAngle);
    formTool->addRow(makeKeyLabel(tr("Corner / Tip Radius:"), grpTool), m_lblToolRadius);
    formTool->addRow(makeKeyLabel(tr("Stepdown:"), grpTool), m_lblStepdown);
    formTool->addRow(makeKeyLabel(tr("Stepover:"), grpTool), m_lblStepover);
    formTool->addRow(makeKeyLabel(tr("Spindle Speed:"), grpTool), m_lblToolSpindle);
    formTool->addRow(makeKeyLabel(tr("Feed Rate:"), grpTool), m_lblFeedRate);
    formTool->addRow(makeKeyLabel(tr("Plunge Rate:"), grpTool), m_lblPlungeRate);
    bodyLayout->addWidget(grpTool);

    // Card 3: CUTTING PARAMETERS (individual row per parameter)
    auto* grpCut = new QGroupBox(tr("CUTTING PARAMETERS"), body);
    m_formCut = new QFormLayout(grpCut);
    m_formCut->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_formCut->setHorizontalSpacing(14);
    m_formCut->setVerticalSpacing(4);
    m_lblStartDepth = makeValLabel(grpCut);
    m_lblTargetDepth = makeValLabel(grpCut);
    m_lblSafeZ = makeValLabel(grpCut);
    m_lblHomeZ = makeValLabel(grpCut);
    m_lblAllowance = makeValLabel(grpCut);
    m_lblTolerance = makeValLabel(grpCut);
    m_lblProfileSide = makeValLabel(grpCut);
    m_lblCutDirection = makeValLabel(grpCut);
    m_lblRamping = makeValLabel(grpCut);
    m_lblBridges = makeValLabel(grpCut);
    m_lblPeckDrilling = makeValLabel(grpCut);
    m_lblLimitMaxDepth = makeValLabel(grpCut);
    m_lblRasterAngle = makeValLabel(grpCut);
    m_lblAreaMode = makeValLabel(grpCut);

    m_formCut->addRow(makeKeyLabel(tr("Start Depth:"), grpCut), m_lblStartDepth);
    m_formCut->addRow(makeKeyLabel(tr("Target Depth:"), grpCut), m_lblTargetDepth);
    m_formCut->addRow(makeKeyLabel(tr("Safe Z:"), grpCut), m_lblSafeZ);
    m_formCut->addRow(makeKeyLabel(tr("Home Z:"), grpCut), m_lblHomeZ);
    m_formCut->addRow(makeKeyLabel(tr("Allowance:"), grpCut), m_lblAllowance);
    m_formCut->addRow(makeKeyLabel(tr("Tolerance:"), grpCut), m_lblTolerance);
    m_formCut->addRow(makeKeyLabel(tr("Profile Side:"), grpCut), m_lblProfileSide);
    m_formCut->addRow(makeKeyLabel(tr("Cut Direction:"), grpCut), m_lblCutDirection);
    m_formCut->addRow(makeKeyLabel(tr("Ramping:"), grpCut), m_lblRamping);
    m_formCut->addRow(makeKeyLabel(tr("Bridges:"), grpCut), m_lblBridges);
    m_formCut->addRow(makeKeyLabel(tr("Peck Drilling:"), grpCut), m_lblPeckDrilling);
    m_formCut->addRow(makeKeyLabel(tr("Limit Max Depth:"), grpCut), m_lblLimitMaxDepth);
    m_formCut->addRow(makeKeyLabel(tr("Raster Angle:"), grpCut), m_lblRasterAngle);
    m_formCut->addRow(makeKeyLabel(tr("Area Mode:"), grpCut), m_lblAreaMode);
    bodyLayout->addWidget(grpCut);

    // Card 4: LINKED VECTORS
    auto* grpVec = new QGroupBox(tr("LINKED VECTORS"), body);
    auto* formVec = new QFormLayout(grpVec);
    formVec->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    formVec->setHorizontalSpacing(14);
    formVec->setVerticalSpacing(4);
    m_lblLinkedVectors = makeValLabel(grpVec);
    formVec->addRow(makeKeyLabel(tr("Source Vectors:"), grpVec), m_lblLinkedVectors);
    bodyLayout->addWidget(grpVec);

    bodyLayout->addStretch();
    scroll->setWidget(body);
    root->addWidget(scroll, 1);

    // Footer (Row 1: Auto-Fill Strategy selector, Row 2: Actions)
    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("LegacyTpFooter"));
    auto* fVBox = new QVBoxLayout(footer);
    fVBox->setContentsMargins(14, 10, 14, 10);
    fVBox->setSpacing(8);

    auto* rowAutoFill = new QHBoxLayout();
    rowAutoFill->setSpacing(8);
    rowAutoFill->addWidget(makeKeyLabel(tr("Create As:"), footer));
    m_comboTargetStrategy = new QComboBox(footer);
    m_comboTargetStrategy->addItem(tr("2D Profile"), static_cast<int>(cam::ToolpathStrategy::Profile2D));
    m_comboTargetStrategy->addItem(tr("2D Pocket"), static_cast<int>(cam::ToolpathStrategy::Pocket2D));
    m_comboTargetStrategy->addItem(tr("V-Bit Carving"), static_cast<int>(cam::ToolpathStrategy::VCarve));
    m_comboTargetStrategy->addItem(tr("2D Drilling"), static_cast<int>(cam::ToolpathStrategy::Drilling));
    m_comboTargetStrategy->addItem(tr("3D Machine Relief"), static_cast<int>(cam::ToolpathStrategy::Relief3D));
    m_comboTargetStrategy->addItem(tr("3D Z-Level Roughing"), static_cast<int>(cam::ToolpathStrategy::ZLevelRoughing));
    m_comboTargetStrategy->addItem(tr("3D Feature Machining"), static_cast<int>(cam::ToolpathStrategy::FeatureMachining));
    m_comboTargetStrategy->addItem(tr("2D Edge Roundover"), static_cast<int>(cam::ToolpathStrategy::Roundover2D));
    m_btnAutoFill = new QPushButton(tr("Auto-Fill Toolpath Panel"), footer);
    m_btnAutoFill->setObjectName(QStringLiteral("LegacyTpBtnPrimary"));
    rowAutoFill->addWidget(m_comboTargetStrategy, 1);
    rowAutoFill->addWidget(m_btnAutoFill);
    fVBox->addLayout(rowAutoFill);

    auto* rowButtons = new QHBoxLayout();
    rowButtons->setSpacing(8);
    m_btnSelectVectors = new QPushButton(tr("Select Linked Vectors"), footer);
    m_btnCopy = new QPushButton(tr("Copy Summary"), footer);
    m_btnClose = new QPushButton(tr("Close"), footer);
    rowButtons->addWidget(m_btnSelectVectors);
    rowButtons->addStretch();
    rowButtons->addWidget(m_btnCopy);
    rowButtons->addWidget(m_btnClose);
    fVBox->addLayout(rowButtons);

    root->addWidget(footer);

    connect(m_btnAutoFill, &QPushButton::clicked, this, &LegacyToolpathInfoDialog::onAutoFillClicked);
    connect(m_btnSelectVectors, &QPushButton::clicked, this, &LegacyToolpathInfoDialog::onSelectLinkedVectors);
    connect(m_btnCopy, &QPushButton::clicked, this, &LegacyToolpathInfoDialog::onCopySummary);
    connect(m_btnClose, &QPushButton::clicked, this, &QDialog::close);
}

void LegacyToolpathInfoDialog::updateTheme(bool isLight) {
    m_isLight = isLight;
    setStyleSheet(legacyDialogStyleSheet(isLight));
}

void LegacyToolpathInfoDialog::setToolpath(const cam::Toolpath& tp, const core::ProjectDocument& doc) {
    m_toolpath = tp;
    m_hasToolpath = true;
    m_layerNames.clear();
    m_layerNames.reserve(doc.layers().size());
    for (const auto& layer : doc.layers()) {
        m_layerNames.push_back(QString::fromStdString(layer.name));
    }
    if (m_comboTargetStrategy) {
        const QSignalBlocker blocker(m_comboTargetStrategy);
        const int idx = m_comboTargetStrategy->findData(static_cast<int>(tp.strategy));
        if (idx >= 0) {
            m_comboTargetStrategy->setCurrentIndex(idx);
        }
    }
    refreshDisplay();
}

void LegacyToolpathInfoDialog::clearToolpath() {
    m_hasToolpath = false;
    m_toolpath = cam::Toolpath{};
    m_layerNames.clear();
    refreshDisplay();
}

void LegacyToolpathInfoDialog::onAppSettingsChanged() {
    if (m_hasToolpath) {
        refreshDisplay();
    }
}

void LegacyToolpathInfoDialog::onSelectLinkedVectors() {
    if (m_hasToolpath && !m_toolpath.sourceVectorRefs.empty()) {
        emit selectVectorsRequested(m_toolpath.sourceVectorRefs);
    }
}

void LegacyToolpathInfoDialog::onAutoFillClicked() {
    if (!m_hasToolpath || !m_comboTargetStrategy) return;
    const auto target = static_cast<cam::ToolpathStrategy>(m_comboTargetStrategy->currentData().toInt());
    emit autoFillRequested(target, m_toolpath);
}

void LegacyToolpathInfoDialog::onCopySummary() {
    if (!m_hasToolpath) return;
    if (auto* cb = QApplication::clipboard()) {
        cb->setText(plainTextSummary());
    }
}

void LegacyToolpathInfoDialog::refreshDisplay() {
    auto setOptionalRow = [&](QLabel* lbl, bool visible, const QString& val = QString()) {
        if (m_formCut) m_formCut->setRowVisible(lbl, visible);
        if (visible) lbl->setText(val);
    };

    if (!m_hasToolpath) {
        m_lblTitle->setText(tr("Legacy Toolpath Reference"));
        m_lblOpName->setText(tr("No legacy reference selected"));
        m_lblStrategy->setText(QStringLiteral("—"));
        m_lblStatus->setText(QStringLiteral("—"));
        m_lblToolName->setText(QStringLiteral("—"));
        m_lblToolNumber->setText(QStringLiteral("—"));
        m_lblToolType->setText(QStringLiteral("—"));
        m_lblToolDiam->setText(QStringLiteral("—"));
        m_lblToolAngle->setText(QStringLiteral("—"));
        m_lblToolRadius->setText(QStringLiteral("—"));
        m_lblStepdown->setText(QStringLiteral("—"));
        m_lblStepover->setText(QStringLiteral("—"));
        m_lblToolSpindle->setText(QStringLiteral("—"));
        m_lblFeedRate->setText(QStringLiteral("—"));
        m_lblPlungeRate->setText(QStringLiteral("—"));
        m_lblStartDepth->setText(QStringLiteral("—"));
        m_lblTargetDepth->setText(QStringLiteral("—"));
        m_lblSafeZ->setText(QStringLiteral("—"));
        m_lblHomeZ->setText(QStringLiteral("—"));
        m_lblAllowance->setText(QStringLiteral("—"));
        m_lblTolerance->setText(QStringLiteral("—"));
        setOptionalRow(m_lblProfileSide, false);
        setOptionalRow(m_lblCutDirection, false);
        setOptionalRow(m_lblRamping, false);
        setOptionalRow(m_lblBridges, false);
        setOptionalRow(m_lblPeckDrilling, false);
        setOptionalRow(m_lblLimitMaxDepth, false);
        setOptionalRow(m_lblRasterAngle, false);
        setOptionalRow(m_lblAreaMode, false);
        m_lblLinkedVectors->setText(tr("None"));
        m_comboTargetStrategy->setEnabled(false);
        m_btnAutoFill->setEnabled(false);
        m_btnSelectVectors->setEnabled(false);
        m_btnCopy->setEnabled(false);
        return;
    }

    const auto& prefs = core::AppSettings::instance();
    const core::Unit u = prefs.data().displayUnit;
    const int dec = core::AppSettings::decimalsForUnit(u);
    const int rateDec = (u == core::Unit::Inches) ? 2 : 0;
    const QString uSfx = core::AppSettings::suffixForUnit(u);
    const QString rSfx = core::AppSettings::rateSuffixForUnit(u);
    auto fmtLen = [&](double mm) -> QString {
        return QStringLiteral("%1%2").arg(core::AppSettings::mmToUnit(mm, u), 0, 'f', dec).arg(uSfx);
    };
    auto fmtRate = [&](double mmMin) -> QString {
        return QStringLiteral("%1%2").arg(core::AppSettings::mmToUnit(mmMin, u), 0, 'f', rateDec).arg(rSfx);
    };

    m_lblTitle->setText(tr("Legacy Toolpath Reference — %1")
                            .arg(QString::fromStdString(m_toolpath.name)));
    m_lblOpName->setText(QString::fromStdString(m_toolpath.name));
    m_lblStrategy->setText(translatedStrategyName(m_toolpath.strategy));
    m_lblStatus->setText(tr("Read-Only Legacy Reference (Not Plotted / Not Exported)"));

    m_lblToolName->setText(QString::fromStdString(m_toolpath.tool.name));
    m_lblToolNumber->setText(QStringLiteral("#%1").arg(m_toolpath.tool.toolNumber));
    m_lblToolType->setText(toolTypeDisplayName(m_toolpath.tool.type));
    m_lblToolDiam->setText(fmtLen(m_toolpath.tool.diameter));

    QString angleStr = tr("N/A");
    QString radiusStr = tr("N/A");
    if (m_toolpath.tool.type == db::ToolType::VBit || m_toolpath.tool.type == db::ToolType::Engraving) {
        angleStr = QStringLiteral("%1°").arg(m_toolpath.tool.vAngle, 0, 'f', 1);
        if (m_toolpath.tool.tipDiameter > 1e-4) {
            radiusStr = tr("Tip Flat: %1").arg(fmtLen(m_toolpath.tool.tipDiameter));
        }
    } else if (m_toolpath.tool.type == db::ToolType::TaperedBallNose) {
        angleStr = tr("%1° (Half-Angle)").arg(m_toolpath.tool.vAngle, 0, 'f', 2);
        radiusStr = fmtLen(m_toolpath.tool.cornerRadius);
    } else if (m_toolpath.tool.type == db::ToolType::BallNose || m_toolpath.tool.type == db::ToolType::BullNose) {
        radiusStr = fmtLen(m_toolpath.tool.cornerRadius);
    }
    m_lblToolAngle->setText(angleStr);
    m_lblToolRadius->setText(radiusStr);
    m_lblStepdown->setText(fmtLen(m_toolpath.stepdown));
    m_lblStepover->setText(fmtLen(m_toolpath.stepover));
    m_lblToolSpindle->setText(tr("%1 RPM").arg(static_cast<int>(std::lround(m_toolpath.spindleSpeed))));
    m_lblFeedRate->setText(fmtRate(m_toolpath.feedRate));
    m_lblPlungeRate->setText(fmtRate(m_toolpath.plungeRate));

    m_lblStartDepth->setText(fmtLen(m_toolpath.startDepth));
    m_lblTargetDepth->setText(fmtLen(m_toolpath.targetDepth));
    m_lblSafeZ->setText(fmtLen(m_toolpath.safeZ));
    m_lblHomeZ->setText(fmtLen(m_toolpath.homeZ));

    nlohmann::json meta;
    if (!m_toolpath.legacyMetadataJson.empty()) {
        try {
            meta = nlohmann::json::parse(m_toolpath.legacyMetadataJson);
        } catch (...) {
            meta = nlohmann::json{};
        }
    }

    m_lblAllowance->setText(meta.contains("allowance_mm")
        ? fmtLen(meta.value("allowance_mm", 0.0))
        : tr("N/A"));
    m_lblTolerance->setText(fmtLen(m_toolpath.tolerance));

    setOptionalRow(m_lblProfileSide, meta.contains("profile_side"),
                   QString::fromStdString(meta.value("profile_side", "")));
    setOptionalRow(m_lblCutDirection, meta.contains("cut_direction"),
                   QString::fromStdString(meta.value("cut_direction", "")));
    setOptionalRow(m_lblRamping, meta.contains("do_ramping"),
                   meta.value("do_ramping", false) ? tr("Yes") : tr("No"));
    setOptionalRow(m_lblBridges, meta.contains("add_bridges"),
                   meta.value("add_bridges", false) ? tr("Yes") : tr("No"));
    setOptionalRow(m_lblPeckDrilling, meta.contains("peck_drilling"),
                   meta.value("peck_drilling", false) ? tr("Yes") : tr("No"));
    setOptionalRow(m_lblLimitMaxDepth, meta.contains("limit_max_depth"),
                   meta.value("limit_max_depth", false) ? tr("Yes") : tr("No"));
    setOptionalRow(m_lblRasterAngle, meta.contains("raster_angle"),
                   QStringLiteral("%1°").arg(meta.value("raster_angle", 0.0), 0, 'f', 1));
    setOptionalRow(m_lblAreaMode, meta.contains("area_title"),
                   QString::fromStdString(meta.value("area_title", "")));

    if (m_toolpath.sourceVectorRefs.empty()) {
        const std::string status = meta.value("vector_link_status", std::string("none_deleted_or_unmatched"));
        if (status == "none_full_3d_relief") {
            m_lblLinkedVectors->setText(tr("None (full 3D relief — no boundary vector)"));
        } else {
            m_lblLinkedVectors->setText(tr("None (vector deleted or unmatched)"));
        }
        m_btnSelectVectors->setEnabled(false);
    } else {
        QSet<QString> layerSet;
        for (const auto& ref : m_toolpath.sourceVectorRefs) {
            if (ref.first < m_layerNames.size() && !m_layerNames[ref.first].isEmpty()) {
                layerSet.insert(m_layerNames[ref.first]);
            } else {
                layerSet.insert(tr("Layer %1").arg(ref.first + 1));
            }
        }
        const QStringList layerList(layerSet.begin(), layerSet.end());
        m_lblLinkedVectors->setText(
            tr("%1 — %2 vector(s) linked")
                .arg(layerList.join(QStringLiteral(", ")))
                .arg(m_toolpath.sourceVectorRefs.size()));
        m_btnSelectVectors->setEnabled(true);
    }

    m_comboTargetStrategy->setEnabled(true);
    m_btnAutoFill->setEnabled(true);
    m_btnCopy->setEnabled(true);
}

QString LegacyToolpathInfoDialog::plainTextSummary() const {
    if (!m_hasToolpath) return QString();
    QStringList lines;
    lines << tr("Operation Name: %1").arg(m_lblOpName->text());
    lines << tr("Strategy: %1").arg(m_lblStrategy->text());
    lines << tr("Tool Name: %1").arg(m_lblToolName->text());
    lines << tr("Tool Number: %1").arg(m_lblToolNumber->text());
    lines << tr("Type: %1").arg(m_lblToolType->text());
    lines << tr("Diameter: %1").arg(m_lblToolDiam->text());
    lines << tr("Angle: %1").arg(m_lblToolAngle->text());
    lines << tr("Corner / Tip Radius: %1").arg(m_lblToolRadius->text());
    lines << tr("Stepdown: %1").arg(m_lblStepdown->text());
    lines << tr("Stepover: %1").arg(m_lblStepover->text());
    lines << tr("Spindle Speed: %1").arg(m_lblToolSpindle->text());
    lines << tr("Feed Rate: %1").arg(m_lblFeedRate->text());
    lines << tr("Plunge Rate: %1").arg(m_lblPlungeRate->text());
    lines << tr("Start Depth: %1").arg(m_lblStartDepth->text());
    lines << tr("Target Depth: %1").arg(m_lblTargetDepth->text());
    lines << tr("Safe Z: %1").arg(m_lblSafeZ->text());
    lines << tr("Home Z: %1").arg(m_lblHomeZ->text());
    lines << tr("Allowance: %1").arg(m_lblAllowance->text());
    lines << tr("Tolerance: %1").arg(m_lblTolerance->text());
    if (m_lblProfileSide->isVisible())  lines << tr("Profile Side: %1").arg(m_lblProfileSide->text());
    if (m_lblCutDirection->isVisible()) lines << tr("Cut Direction: %1").arg(m_lblCutDirection->text());
    if (m_lblRamping->isVisible())      lines << tr("Ramping: %1").arg(m_lblRamping->text());
    if (m_lblBridges->isVisible())      lines << tr("Bridges: %1").arg(m_lblBridges->text());
    if (m_lblPeckDrilling->isVisible()) lines << tr("Peck Drilling: %1").arg(m_lblPeckDrilling->text());
    if (m_lblLimitMaxDepth->isVisible()) lines << tr("Limit Max Depth: %1").arg(m_lblLimitMaxDepth->text());
    if (m_lblRasterAngle->isVisible())  lines << tr("Raster Angle: %1").arg(m_lblRasterAngle->text());
    if (m_lblAreaMode->isVisible())     lines << tr("Area Mode: %1").arg(m_lblAreaMode->text());
    lines << tr("Linked Vectors: %1").arg(m_lblLinkedVectors->text());
    return lines.join(QLatin1Char('\n'));
}

} // namespace degmill::ui
