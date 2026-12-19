// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "PreferencesDialog.hpp"
#include "UnitSpinHelper.hpp"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QDir>
#include "postp/PostProcessor.hpp"

namespace degmill::ui {

namespace {

QString preferencesStyleSheet(bool isLight) {
    if (isLight) {
        return QStringLiteral(
            "QDialog#PreferencesDialogRoot { background-color: #FFFFFF; color: #18181B; }"
            "QWidget#PrefTitleBar, QWidget#PrefFooter { background-color: #F8FAFC; }"
            "QWidget#PrefTitleBar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#PrefFooter { border-top: 1px solid #E2E8F0; }"
            "QLabel#PrefTitle { color: #18181B; font-size: 13px; font-weight: 700; }"
            "QLabel#PrefStageBadge { background-color: rgba(217, 119, 36, 0.14); color: #D97724; "
            "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; "
            "  font-size: 10px; font-weight: 700; }"
            "QListWidget#PrefSidebar { background-color: #F8FAFC; border: none; border-right: 1px solid #E2E8F0; "
            "  padding: 10px 8px; outline: none; }"
            "QListWidget#PrefSidebar::item { color: #64748B; padding: 9px 10px; margin-bottom: 4px; "
            "  border-radius: 5px; border: 1px solid transparent; border-left: 3px solid transparent; font-weight: 600; font-size: 12px; }"
            "QListWidget#PrefSidebar::item:hover { background-color: #EEEEEE; color: #18181B; }"
            "QListWidget#PrefSidebar::item:selected { background-color: rgba(217, 119, 36, 0.14); "
            "  border: 1px solid #CBD5E1; border-left: 3px solid #D97724; color: #18181B; }"
            "QScrollArea#PrefScroll, QWidget#PrefScrollContent { background-color: #FFFFFF; border: none; }"
            "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #CBD5E1; border-radius: 6px; "
            "  margin-top: 6px; padding-top: 28px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
            "  background-color: #FAFAFA; color: #18181B; }"
            "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
            "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #18181B; padding-left: 6px; }"
            "QLabel { color: #18181B; font-size: 12px; }"
            "QLabel:disabled { color: #94A3B8; }"
            "QLabel#PrefNoteBox { background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 4px; "
            "  padding: 8px 10px; color: #64748B; font-size: 11px; }"
            "QComboBox, QSpinBox, QDoubleSpinBox, QLineEdit { background-color: #FFFFFF; color: #18181B; "
            "  border: 1px solid #CBD5E1; border-radius: 4px; padding: 4px 8px; min-height: 22px; font-size: 12px; }"
            "QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QLineEdit:focus { border: 1px solid #D97724; }"
            "QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QLineEdit:disabled { "
            "  background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QComboBox QAbstractItemView { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; "
            "  selection-background-color: #EEEEEE; selection-color: #18181B; }"
            "QCheckBox { color: #18181B; font-size: 12px; spacing: 8px; }"
            "QCheckBox:disabled { color: #94A3B8; }"
            "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #94A3B8; border-radius: 3px; background-color: #FFFFFF; }"
            "QCheckBox::indicator:hover { border-color: #D97724; }"
            "QCheckBox::indicator:checked { background-color: #D97724; border-color: #D97724; image: url(:/icons/icons/common/check.svg); }"
            "QCheckBox::indicator:disabled { background-color: #F1F5F9; border-color: #CBD5E1; }"
            "QSlider::groove:horizontal { height: 4px; background: #CBD5E1; border-radius: 2px; }"
            "QSlider::sub-page:horizontal { background: #D97724; border-radius: 2px; }"
            "QSlider::handle:horizontal { background: #FFFFFF; border: 1px solid #D97724; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }"
            "QSlider::handle:horizontal:hover { background: #D97724; }"
            "QPushButton { background-color: #F1F2F4; color: #18181B; border: 1px solid #CBD5E1; "
            "  border-radius: 4px; padding: 6px 12px; font-size: 11px; font-weight: 600; }"
            "QPushButton:hover { background-color: #EEEEEE; border-color: #D97724; }"
            "QPushButton:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QPushButton#PrefBtnPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
            "QPushButton#PrefBtnPrimary:hover { background-color: #E58430; border-color: #E58430; }"
            "QTableWidget#PrefShortcutTable { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; "
            "  border-radius: 4px; gridline-color: #E2E8F0; selection-background-color: rgba(217, 119, 36, 0.16); selection-color: #18181B; }"
            "QTableWidget#PrefShortcutTable::item { padding: 4px 8px; }"
            "QHeaderView::section { background-color: #F1F5F9; color: #475569; border: none; "
            "  border-bottom: 1px solid #CBD5E1; border-right: 1px solid #E2E8F0; padding: 5px 8px; font-size: 11px; font-weight: 700; }"
        );
    }
    return QStringLiteral(
        "QDialog#PreferencesDialogRoot { background-color: #18181B; color: #E4E4E7; }"
        "QWidget#PrefTitleBar, QWidget#PrefFooter { background-color: #141417; }"
        "QWidget#PrefTitleBar { border-bottom: 1px solid #27272A; }"
        "QWidget#PrefFooter { border-top: 1px solid #27272A; }"
        "QLabel#PrefTitle { color: #E4E4E7; font-size: 13px; font-weight: 700; }"
        "QLabel#PrefStageBadge { background-color: rgba(217, 119, 36, 0.16); color: #D97724; "
        "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; "
        "  font-size: 10px; font-weight: 700; }"
        "QListWidget#PrefSidebar { background-color: #141417; border: none; border-right: 1px solid #27272A; "
        "  padding: 10px 8px; outline: none; }"
        "QListWidget#PrefSidebar::item { color: #A1A1AA; padding: 9px 10px; margin-bottom: 4px; "
        "  border-radius: 5px; border: 1px solid transparent; border-left: 3px solid transparent; font-weight: 600; font-size: 12px; }"
        "QListWidget#PrefSidebar::item:hover { background-color: #2A2A2E; color: #E4E4E7; }"
        "QListWidget#PrefSidebar::item:selected { background-color: rgba(217, 119, 36, 0.16); "
        "  border: 1px solid #38383C; border-left: 3px solid #D97724; color: #E4E4E7; }"
        "QScrollArea#PrefScroll, QWidget#PrefScrollContent { background-color: #18181B; border: none; }"
        "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #38383C; border-radius: 6px; "
        "  margin-top: 6px; padding-top: 28px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
        "  background-color: #18181B; color: #E4E4E7; }"
        "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
        "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #E4E4E7; padding-left: 6px; }"
        "QLabel { color: #E4E4E7; font-size: 12px; }"
        "QLabel:disabled { color: #52525B; }"
        "QLabel#PrefNoteBox { background-color: #101013; border: 1px solid #27272A; border-radius: 4px; "
        "  padding: 8px 10px; color: #A1A1AA; font-size: 11px; }"
        "QComboBox, QSpinBox, QDoubleSpinBox, QLineEdit { background-color: #101013; color: #E4E4E7; "
        "  border: 1px solid #2E2E33; border-radius: 4px; padding: 4px 8px; min-height: 22px; font-size: 12px; }"
        "QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus, QLineEdit:focus { border: 1px solid #D97724; }"
        "QComboBox:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QLineEdit:disabled { "
        "  background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QComboBox QAbstractItemView { background-color: #18181B; color: #E4E4E7; border: 1px solid #38383C; "
        "  selection-background-color: #2A2A2E; selection-color: #FFFFFF; }"
        "QCheckBox { color: #E4E4E7; font-size: 12px; spacing: 8px; }"
        "QCheckBox:disabled { color: #52525B; }"
        "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #52525B; border-radius: 3px; background-color: #141416; }"
        "QCheckBox::indicator:hover { border-color: #D97724; }"
        "QCheckBox::indicator:checked { background-color: #D97724; border-color: #D97724; image: url(:/icons/icons/common/check.svg); }"
        "QCheckBox::indicator:disabled { background-color: #141416; border-color: #27272A; }"
        "QSlider::groove:horizontal { height: 4px; background: #38383E; border-radius: 2px; }"
        "QSlider::sub-page:horizontal { background: #D97724; border-radius: 2px; }"
        "QSlider::handle:horizontal { background: #E4E4E7; border: 1px solid #D97724; width: 12px; height: 12px; margin: -4px 0; border-radius: 6px; }"
        "QSlider::handle:horizontal:hover { background: #E58430; border-color: #E58430; }"
        "QPushButton { background-color: #222226; color: #E4E4E7; border: 1px solid #38383C; "
        "  border-radius: 4px; padding: 6px 12px; font-size: 11px; font-weight: 600; }"
        "QPushButton:hover { background-color: #2A2A2E; border-color: #D97724; }"
        "QPushButton:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QPushButton#PrefBtnPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
        "QPushButton#PrefBtnPrimary:hover { background-color: #E58430; border-color: #E58430; }"
        "QTableWidget#PrefShortcutTable { background-color: #101013; color: #E4E4E7; border: 1px solid #2E2E33; "
        "  border-radius: 4px; gridline-color: #27272A; selection-background-color: rgba(217, 119, 36, 0.22); selection-color: #FFFFFF; }"
        "QTableWidget#PrefShortcutTable::item { padding: 4px 8px; }"
        "QHeaderView::section { background-color: #1F1F24; color: #A1A1AA; border: none; "
        "  border-bottom: 1px solid #38383C; border-right: 1px solid #27272A; padding: 5px 8px; font-size: 11px; font-weight: 700; }"
    );
}

QWidget* wrapTabInScroll(QWidget* tabPage, QWidget* parent) {
    auto* scroll = new QScrollArea(parent);
    scroll->setObjectName(QStringLiteral("PrefScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    tabPage->setObjectName(QStringLiteral("PrefScrollContent"));
    scroll->setWidget(tabPage);
    return scroll;
}

} // namespace

PreferencesDialog::PreferencesDialog(bool isLightTheme, QWidget* parent)
    : QDialog(parent), m_isLight(isLightTheme) {
    setObjectName(QStringLiteral("PreferencesDialogRoot"));
    setWindowTitle(tr("Preferences"));
    setModal(true);
    resize(820, 560);
    setMinimumSize(720, 480);

    setupUi();
    updateTheme(m_isLight);
    setDraftData(core::AppSettings::instance().data());
    m_savedDataSnapshot = draftData();
    updateApplyButtonState();
}

void PreferencesDialog::setupUi() {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Header bar
    auto* titleBar = new QWidget(this);
    titleBar->setObjectName(QStringLiteral("PrefTitleBar"));
    auto* titleLay = new QHBoxLayout(titleBar);
    titleLay->setContentsMargins(16, 10, 16, 10);
    auto* lblTitle = new QLabel(tr("Preferences"), titleBar);
    lblTitle->setObjectName(QStringLiteral("PrefTitle"));
    m_lblStageBadge = new QLabel(tr("Core & 2D"), titleBar);
    m_lblStageBadge->setObjectName(QStringLiteral("PrefStageBadge"));
    titleLay->addWidget(lblTitle);
    titleLay->addStretch();
    titleLay->addWidget(m_lblStageBadge);
    rootLayout->addWidget(titleBar);

    // Body: Sidebar + Stacked Pages
    auto* bodyLayout = new QHBoxLayout();
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    m_sidebar = new QListWidget(this);
    m_sidebar->setObjectName(QStringLiteral("PrefSidebar"));
    m_sidebar->setFixedWidth(210);
    m_sidebar->addItem(tr("General & Units"));
    m_sidebar->addItem(tr("2D Canvas & Snap"));
    m_sidebar->addItem(tr("Backup & Undo"));
    m_sidebar->addItem(tr("3D View & Sim"));
    m_sidebar->addItem(tr("CAM & Post"));
    m_sidebar->addItem(tr("Keyboard Shortcuts"));

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(wrapTabInScroll(createGeneralTab(), m_stack));
    m_stack->addWidget(wrapTabInScroll(createCanvas2DTab(), m_stack));
    m_stack->addWidget(wrapTabInScroll(createBackupUndoTab(), m_stack));
    m_stack->addWidget(wrapTabInScroll(createView3DSimTab(), m_stack));
    m_stack->addWidget(wrapTabInScroll(createCamPostTab(), m_stack));
    m_stack->addWidget(wrapTabInScroll(createShortcutsTab(), m_stack));

    connect(m_sidebar, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && row < m_stack->count()) {
            m_stack->setCurrentIndex(row);
            updateStageBadge();
        }
    });
    m_sidebar->setCurrentRow(0);

    bodyLayout->addWidget(m_sidebar);
    bodyLayout->addWidget(m_stack, 1);
    rootLayout->addLayout(bodyLayout, 1);

    // Footer bar
    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("PrefFooter"));
    auto* footerLay = new QHBoxLayout(footer);
    footerLay->setContentsMargins(14, 10, 14, 10);
    footerLay->setSpacing(8);

    m_btnRestoreDefaults = new QPushButton(tr("Restore Defaults"), footer);
    m_btnCancel = new QPushButton(tr("Cancel"), footer);
    m_btnApply = new QPushButton(tr("Apply"), footer);
    m_btnApply->setEnabled(false);
    m_btnOk = new QPushButton(tr("OK"), footer);
    m_btnOk->setObjectName(QStringLiteral("PrefBtnPrimary"));
    m_btnOk->setDefault(true);

    footerLay->addWidget(m_btnRestoreDefaults);
    footerLay->addStretch();
    footerLay->addWidget(m_btnCancel);
    footerLay->addWidget(m_btnApply);
    footerLay->addWidget(m_btnOk);
    rootLayout->addWidget(footer);

    connect(m_btnRestoreDefaults, &QPushButton::clicked, this, &PreferencesDialog::onRestoreDefaultsClicked);
    connect(m_btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_btnApply, &QPushButton::clicked, this, &PreferencesDialog::onApplyClicked);
    connect(m_btnOk, &QPushButton::clicked, this, &PreferencesDialog::onOkClicked);

    connectDirtySignals();
}

QWidget* PreferencesDialog::createGeneralTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    // Card 1: DISPLAY UNITS & PRECISION
    auto* grpUnits = new QGroupBox(tr("DISPLAY UNITS & PRECISION"), page);
    auto* layUnits = new QVBoxLayout(grpUnits);
    layUnits->setSpacing(8);
    auto* formUnits = new QFormLayout();
    formUnits->setSpacing(8);

    m_cmbDisplayUnit = new QComboBox(grpUnits);
    m_cmbDisplayUnit->addItem(tr("Millimeters (mm)"), static_cast<int>(core::Unit::Millimeters));
    m_cmbDisplayUnit->addItem(tr("Inches (in)"), static_cast<int>(core::Unit::Inches));
    m_cmbDisplayUnit->setMinimumWidth(220);

    formUnits->addRow(tr("Display Units (2D, CAM, Tools & Relief):"), m_cmbDisplayUnit);
    layUnits->addLayout(formUnits);

    auto* lblCanonicalNote = new QLabel(
        tr("Display precision is fixed at <b>3 decimals for mm</b> and <b>4 decimals for in</b>. Internal geometry, 3D relief, and toolpaths always compute canonically in <b>mm</b>."),
        grpUnits);
    lblCanonicalNote->setObjectName(QStringLiteral("PrefNoteBox"));
    lblCanonicalNote->setWordWrap(true);
    layUnits->addWidget(lblCanonicalNote);
    layout->addWidget(grpUnits);

    // Card 2: IMPORT & WORKFLOW BEHAVIOR
    auto* grpImport = new QGroupBox(tr("IMPORT & WORKFLOW BEHAVIOR"), page);
    auto* layImport = new QVBoxLayout(grpImport);
    layImport->setSpacing(8);
    auto* formImport = new QFormLayout();
    formImport->setSpacing(8);

    m_cmbImportUnit = new QComboBox(grpImport);
    m_cmbImportUnit->addItem(tr("Millimeters (mm)"), static_cast<int>(core::Unit::Millimeters));
    m_cmbImportUnit->addItem(tr("Inches (in)"), static_cast<int>(core::Unit::Inches));
    m_cmbImportUnit->setMinimumWidth(220);

    m_spinMaxRecent = new QSpinBox(grpImport);
    m_spinMaxRecent->setRange(5, 15);
    m_spinMaxRecent->setFixedWidth(90);

    formImport->addRow(tr("Default DXF / SVG Unit (when unspecified):"), m_cmbImportUnit);
    formImport->addRow(tr("Recent Projects Limit:"), m_spinMaxRecent);
    layImport->addLayout(formImport);

    m_chkLegacyArtAssistant = new QCheckBox(tr("Enable Legacy .art Import Assistant"), grpImport);
    m_chkDoubleClickShapeEditor = new QCheckBox(tr("Double-click closed vector opens Shape Editor (F12)"), grpImport);
    layImport->addWidget(m_chkLegacyArtAssistant);
    layImport->addWidget(m_chkDoubleClickShapeEditor);
    layout->addWidget(grpImport);

    // Card 3: INTERFACE LANGUAGE
    auto* grpLang = new QGroupBox(tr("INTERFACE LANGUAGE"), page);
    auto* layLang = new QVBoxLayout(grpLang);
    layLang->setSpacing(8);
    auto* formLang = new QFormLayout();

    auto* lblLang = new QLabel(tr("Interface Language:"), grpLang);
    m_cmbLanguage = new QComboBox(grpLang);
    m_cmbLanguage->addItem(tr("English (en_US)"), QStringLiteral("en_US"));
    m_cmbLanguage->addItem(tr("Português (pt_BR)"), QStringLiteral("pt_BR"));
    m_cmbLanguage->addItem(tr("Español (es_ES)"), QStringLiteral("es_ES"));
    m_cmbLanguage->setMinimumWidth(220);
    formLang->addRow(lblLang, m_cmbLanguage);
    layLang->addLayout(formLang);

    auto* lblLangNote = new QLabel(
        tr("Changing the interface language takes effect after restarting DegMill. Numeric exports (G-Code, DXF, SVG, STL, OBJ) always use dot (.) decimal formatting."),
        grpLang);
    lblLangNote->setObjectName(QStringLiteral("PrefNoteBox"));
    lblLangNote->setWordWrap(true);
    layLang->addWidget(lblLangNote);
    layout->addWidget(grpLang);

    layout->addStretch();

    connect(m_cmbDisplayUnit, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_updatingUi) updateNudgeUnitAndEnablement();
    });

    return page;
}

QWidget* PreferencesDialog::createCanvas2DTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    // Card 1: OBJECT SNAP & HIT-TEST
    auto* grpSnap = new QGroupBox(tr("OBJECT SNAP & HIT-TEST"), page);
    auto* laySnap = new QVBoxLayout(grpSnap);
    laySnap->setSpacing(10);

    auto* tolRow = new QHBoxLayout();
    tolRow->addWidget(new QLabel(tr("Snap & Hit-Test Tolerance (px):"), grpSnap));
    tolRow->addStretch();
    m_sliderSnapTol = new QSlider(Qt::Horizontal, grpSnap);
    m_sliderSnapTol->setRange(6, 16);
    m_sliderSnapTol->setFixedWidth(140);
    m_spinSnapTol = new QSpinBox(grpSnap);
    m_spinSnapTol->setRange(6, 16);
    m_spinSnapTol->setSuffix(QStringLiteral(" px"));
    m_spinSnapTol->setFixedWidth(74);
    tolRow->addWidget(m_sliderSnapTol);
    tolRow->addWidget(m_spinSnapTol);
    laySnap->addLayout(tolRow);

    connect(m_sliderSnapTol, &QSlider::valueChanged, this, [this](int v) {
        if (m_updatingUi) return;
        QSignalBlocker b(m_spinSnapTol);
        m_spinSnapTol->setValue(v);
    });
    connect(m_spinSnapTol, qOverload<int>(&QSpinBox::valueChanged), this, [this](int v) {
        if (m_updatingUi) return;
        QSignalBlocker b(m_sliderSnapTol);
        m_sliderSnapTol->setValue(v);
    });

    auto* snapGrid = new QGridLayout();
    snapGrid->setHorizontalSpacing(16);
    snapGrid->setVerticalSpacing(8);
    m_chkSnapEndpoints = new QCheckBox(tr("Endpoints (Nodes)"), grpSnap);
    m_chkSnapMidpoints = new QCheckBox(tr("Midpoints"), grpSnap);
    m_chkSnapCenters = new QCheckBox(tr("Centers & Origin"), grpSnap);
    m_chkSnapGuidelines = new QCheckBox(tr("Guidelines & Axes"), grpSnap);
    snapGrid->addWidget(m_chkSnapEndpoints, 0, 0);
    snapGrid->addWidget(m_chkSnapMidpoints, 0, 1);
    snapGrid->addWidget(m_chkSnapCenters, 1, 0);
    snapGrid->addWidget(m_chkSnapGuidelines, 1, 1);
    laySnap->addLayout(snapGrid);
    layout->addWidget(grpSnap);

    // Card 2: ARROW KEY NUDGE & 2D GRID
    auto* grpNudge = new QGroupBox(tr("ARROW KEY NUDGE & 2D GRID"), page);
    auto* formNudge = new QFormLayout(grpNudge);
    formNudge->setSpacing(8);

    m_cmbNudgeMode = new QComboBox(grpNudge);
    m_cmbNudgeMode->addItem(tr("Fixed Physical Step"), static_cast<int>(core::NudgeMode::FixedMm));
    m_cmbNudgeMode->addItem(tr("Zoom-Relative (Screen px)"), static_cast<int>(core::NudgeMode::ZoomRelative));
    m_cmbNudgeMode->setMinimumWidth(220);

    m_lblNudgeNormal = new QLabel(tr("Normal Step:"), grpNudge);
    m_lblNudgeFine = new QLabel(tr("Fine Step (Ctrl/Alt+Arrow):"), grpNudge);
    m_lblNudgeCoarse = new QLabel(tr("Coarse Step (Shift+Arrow):"), grpNudge);

    auto makeNudgeSpin = [&](double maxVal) {
        auto* sb = new QDoubleSpinBox(grpNudge);
        sb->setRange(0.001, maxVal);
        sb->setDecimals(3);
        sb->setFixedWidth(120);
        return sb;
    };
    m_spinNudgeStep = makeNudgeSpin(1000.0);
    m_spinNudgeFine = makeNudgeSpin(1000.0);
    m_spinNudgeCoarse = makeNudgeSpin(5000.0);

    m_cmbGridSpacing = new QComboBox(grpNudge);
    m_cmbGridSpacing->addItem(tr("Auto (Zoom Adaptive)"), static_cast<int>(core::GridSpacingMode::Auto));
    m_cmbGridSpacing->addItem(tr("Fixed 1 mm"), static_cast<int>(core::GridSpacingMode::Fixed1Mm));
    m_cmbGridSpacing->addItem(tr("Fixed 5 mm"), static_cast<int>(core::GridSpacingMode::Fixed5Mm));
    m_cmbGridSpacing->addItem(tr("Fixed 10 mm"), static_cast<int>(core::GridSpacingMode::Fixed10Mm));
    m_cmbGridSpacing->setMinimumWidth(220);

    formNudge->addRow(tr("Arrow Key Nudge Mode:"), m_cmbNudgeMode);
    formNudge->addRow(m_lblNudgeNormal, m_spinNudgeStep);
    formNudge->addRow(m_lblNudgeFine, m_spinNudgeFine);
    formNudge->addRow(m_lblNudgeCoarse, m_spinNudgeCoarse);
    formNudge->addRow(tr("2D Grid Spacing:"), m_cmbGridSpacing);
    layout->addWidget(grpNudge);

    layout->addStretch();

    connect(m_cmbNudgeMode, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_updatingUi) updateNudgeUnitAndEnablement();
    });

    return page;
}

QWidget* PreferencesDialog::createBackupUndoTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    // Card 1: AUTO-SAVE & CRASH RECOVERY
    auto* grpAutoSave = new QGroupBox(tr("AUTO-SAVE & CRASH RECOVERY"), page);
    auto* layAuto = new QVBoxLayout(grpAutoSave);
    layAuto->setSpacing(8);
    auto* formAuto = new QFormLayout();
    m_cmbAutoSave = new QComboBox(grpAutoSave);
    m_cmbAutoSave->addItem(tr("Off"), 0);
    m_cmbAutoSave->addItem(tr("Every 2 minutes"), 2);
    m_cmbAutoSave->addItem(tr("Every 5 minutes"), 5);
    m_cmbAutoSave->addItem(tr("Every 10 minutes"), 10);
    m_cmbAutoSave->setMinimumWidth(220);
    formAuto->addRow(tr("Auto-Save Recovery Interval:"), m_cmbAutoSave);
    layAuto->addLayout(formAuto);

    auto* lblAutoNote = new QLabel(
        tr("Saves recovery drafts to AppDataLocation/autosave and removes them automatically on clean exit."),
        grpAutoSave);
    lblAutoNote->setObjectName(QStringLiteral("PrefNoteBox"));
    lblAutoNote->setWordWrap(true);
    layAuto->addWidget(lblAutoNote);
    layout->addWidget(grpAutoSave);

    // Card 2: UNDO / REDO HISTORY LIMITS
    auto* grpUndo = new QGroupBox(tr("UNDO / REDO HISTORY LIMITS"), page);
    auto* formUndo = new QFormLayout(grpUndo);
    formUndo->setSpacing(8);

    m_spinVectorUndo = new QSpinBox(grpUndo);
    m_spinVectorUndo->setRange(20, 100);
    m_spinVectorUndo->setFixedWidth(96);

    m_spinReliefUndo = new QSpinBox(grpUndo);
    m_spinReliefUndo->setRange(10, 100);
    m_spinReliefUndo->setFixedWidth(96);

    formUndo->addRow(tr("Max 2D Vector Undo Steps:"), m_spinVectorUndo);
    formUndo->addRow(tr("Max 3D Relief Undo Steps:"), m_spinReliefUndo);
    layout->addWidget(grpUndo);

    // Card 3: SETTINGS PORTABILITY
    auto* grpPort = new QGroupBox(tr("SETTINGS PORTABILITY"), page);
    auto* layPort = new QHBoxLayout(grpPort);
    layPort->setSpacing(8);
    auto* btnExportTab = new QPushButton(tr("Export Settings (JSON)..."), grpPort);
    auto* btnImportTab = new QPushButton(tr("Import Settings (JSON)..."), grpPort);
    connect(btnExportTab, &QPushButton::clicked, this, &PreferencesDialog::onExportJsonClicked);
    connect(btnImportTab, &QPushButton::clicked, this, &PreferencesDialog::onImportJsonClicked);
    layPort->addWidget(btnExportTab);
    layPort->addWidget(btnImportTab);
    layPort->addStretch();
    layout->addWidget(grpPort);

    layout->addStretch();
    return page;
}

QWidget* PreferencesDialog::createView3DSimTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    // Card 1: 3D RENDERING & VIEWPORT
    auto* grpMat = new QGroupBox(tr("3D RENDERING & VIEWPORT"), page);
    auto* formMat = new QFormLayout(grpMat);
    formMat->setSpacing(8);

    m_cmbDefault3DMaterial = new QComboBox(grpMat);
    m_cmbDefault3DMaterial->addItem(tr("Light Wood (Pine / MDF)"), 0);
    m_cmbDefault3DMaterial->addItem(tr("Gold / Brass"), 1);
    m_cmbDefault3DMaterial->addItem(tr("Silver CAD"), 2);
    m_cmbDefault3DMaterial->addItem(tr("Resin / Wax (Sculpt)"), 3);
    m_cmbDefault3DMaterial->addItem(tr("Height Spectrum"), 4);
    m_cmbDefault3DMaterial->setMinimumWidth(240);
    formMat->addRow(tr("Default 3D Material Preset:"), m_cmbDefault3DMaterial);
    layout->addWidget(grpMat);

    // Card 2: SIMULATION & SCULPT RESOLUTION
    auto* grpSim = new QGroupBox(tr("SIMULATION & SCULPT RESOLUTION"), page);
    auto* laySim = new QVBoxLayout(grpSim);
    laySim->setSpacing(8);
    auto* formSim = new QFormLayout();
    formSim->setSpacing(8);

    m_cmbDefaultSimQuality = new QComboBox(grpSim);
    m_cmbDefaultSimQuality->addItem(tr("Fast (~0.250 mm voxel)"), 0);
    m_cmbDefaultSimQuality->addItem(tr("Standard (~0.124 mm voxel)"), 1);
    m_cmbDefaultSimQuality->addItem(tr("High Detail (~0.062 mm voxel)"), 2);
    m_cmbDefaultSimQuality->setMinimumWidth(240);

    m_cmbDefaultSculptDisplay = new QComboBox(grpSim);
    m_cmbDefaultSculptDisplay->addItem(tr("Native (1:1 Full Mesh)"), 0);
    m_cmbDefaultSculptDisplay->addItem(tr("Balanced (1024px Visual Mesh)"), 1024);
    m_cmbDefaultSculptDisplay->addItem(tr("Fast (512px Visual Mesh)"), 512);
    m_cmbDefaultSculptDisplay->setMinimumWidth(240);

    formSim->addRow(tr("Default Simulation Quality:"), m_cmbDefaultSimQuality);
    formSim->addRow(tr("Default Sculpt Display:"), m_cmbDefaultSculptDisplay);
    laySim->addLayout(formSim);

    auto* lblSimNote = new QLabel(
        tr("Sculpting, 3D toolpath calculations, and Live Previews always run on the internal 1:1 relief."),
        grpSim);
    lblSimNote->setObjectName(QStringLiteral("PrefNoteBox"));
    lblSimNote->setWordWrap(true);
    laySim->addWidget(lblSimNote);
    layout->addWidget(grpSim);

    // Card 3: PERFORMANCE & THREADING
    auto* grpPerf = new QGroupBox(tr("PERFORMANCE & THREADING"), page);
    auto* formPerf = new QFormLayout(grpPerf);
    formPerf->setSpacing(8);

    m_cmbCpuThreads = new QComboBox(grpPerf);
    m_cmbCpuThreads->addItem(tr("Auto (All Available CPU Cores)"), 0);
    for (int t : {2, 4, 8, 12, 16}) {
        m_cmbCpuThreads->addItem(tr("%1 threads").arg(t), t);
    }
    m_cmbCpuThreads->setMinimumWidth(240);
    formPerf->addRow(tr("OpenMP CPU Threads:"), m_cmbCpuThreads);
    layout->addWidget(grpPerf);

    layout->addStretch();
    return page;
}

QWidget* PreferencesDialog::createCamPostTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    // Card 1: DEFAULT CLEARANCE & RAPIDS
    auto* grpClear = new QGroupBox(tr("DEFAULT CLEARANCE & RAPIDS"), page);
    auto* formClear = new QFormLayout(grpClear);
    formClear->setSpacing(8);

    m_spinDefaultSafeZ = new QDoubleSpinBox(grpClear);
    m_spinDefaultSafeZ->setRange(0.5, 500.0);
    m_spinDefaultSafeZ->setDecimals(2);
    m_spinDefaultSafeZ->setSingleStep(1.0);
    m_spinDefaultSafeZ->setSuffix(QStringLiteral(" mm"));
    m_spinDefaultSafeZ->setFixedWidth(130);

    m_spinDefaultHomeZ = new QDoubleSpinBox(grpClear);
    m_spinDefaultHomeZ->setRange(0.5, 500.0);
    m_spinDefaultHomeZ->setDecimals(2);
    m_spinDefaultHomeZ->setSingleStep(1.0);
    m_spinDefaultHomeZ->setSuffix(QStringLiteral(" mm"));
    m_spinDefaultHomeZ->setFixedWidth(130);

    m_spinDefaultRapidRate = new QDoubleSpinBox(grpClear);
    m_spinDefaultRapidRate->setRange(100.0, 100000.0);
    m_spinDefaultRapidRate->setDecimals(1);
    m_spinDefaultRapidRate->setSingleStep(500.0);
    m_spinDefaultRapidRate->setSuffix(QStringLiteral(" mm/min"));
    m_spinDefaultRapidRate->setFixedWidth(150);

    formClear->addRow(tr("Default Safe Z:"), m_spinDefaultSafeZ);
    formClear->addRow(tr("Default Home Z:"), m_spinDefaultHomeZ);
    formClear->addRow(tr("Rapid Rate (Summary):"), m_spinDefaultRapidRate);
    layout->addWidget(grpClear);

    // Card 2: KINEMATIC TIME ESTIMATION
    auto* grpKin = new QGroupBox(tr("KINEMATIC TIME ESTIMATION"), page);
    auto* layKin = new QVBoxLayout(grpKin);
    layKin->setSpacing(8);

    m_chkUseMachineAccelLimits = new QCheckBox(
        tr("Use Machine Acceleration Limits (Junction Look-Ahead)"), grpKin);
    layKin->addWidget(m_chkUseMachineAccelLimits);

    auto* formKin = new QFormLayout();
    formKin->setSpacing(8);
    auto makeAccelSpin = [&](QDoubleSpinBox*& spin, double initMmS2) {
        spin = new QDoubleSpinBox(grpKin);
        UnitSpinHelper::configure(spin, SpinUnitKind::Acceleration, 1.0, 50000.0, 50.0, core::Unit::Millimeters);
        spin->setValue(initMmS2);
        spin->setFixedWidth(150);
    };
    makeAccelSpin(m_spinAccelX, 500.0);
    makeAccelSpin(m_spinAccelY, 500.0);
    makeAccelSpin(m_spinAccelZ, 250.0);

    m_lblAccelX = new QLabel(tr("X Acceleration:"), grpKin);
    m_lblAccelY = new QLabel(tr("Y Acceleration:"), grpKin);
    m_lblAccelZ = new QLabel(tr("Z Acceleration:"), grpKin);
    formKin->addRow(m_lblAccelX, m_spinAccelX);
    formKin->addRow(m_lblAccelY, m_spinAccelY);
    formKin->addRow(m_lblAccelZ, m_spinAccelZ);
    layKin->addLayout(formKin);

    auto* lblKinNote = new QLabel(
        tr("Applies per-axis X / Y / Z acceleration limits and cornering look-ahead to Toolpath Summary and Print/PDF estimates. "
                       "When disabled, time uses constant nominal feed and rapid rates."),
        grpKin);
    lblKinNote->setObjectName(QStringLiteral("PrefNoteBox"));
    lblKinNote->setWordWrap(true);
    layKin->addWidget(lblKinNote);
    layout->addWidget(grpKin);

    connect(m_chkUseMachineAccelLimits, &QCheckBox::toggled, this, [this](bool) {
        if (!m_updatingUi) updateNudgeUnitAndEnablement();
    });

    // Card 3: POST-PROCESSOR & OUTPUT FOLDER
    auto* grpPost = new QGroupBox(tr("POST-PROCESSOR & OUTPUT FOLDER"), page);
    auto* formPost = new QFormLayout(grpPost);
    formPost->setSpacing(8);

    m_cmbDefaultPostProcessor = new QComboBox(grpPost);
    m_cmbDefaultPostProcessor->addItem(tr("Remember Last Used"), QString());
    const auto presets = postp::PostProcessor::getAvailablePresets();
    for (const auto& cfg : presets) {
        const QString name = QString::fromStdString(cfg.name);
        const QString ext = QString::fromStdString(cfg.fileExtension);
        m_cmbDefaultPostProcessor->addItem(QStringLiteral("%1 (%2)").arg(name, ext), name);
    }
    m_cmbDefaultPostProcessor->setMinimumWidth(260);

    m_cmbGCodeFolderMode = new QComboBox(grpPost);
    m_cmbGCodeFolderMode->addItem(tr("Remember last folder used"),
                                   static_cast<int>(core::GCodeFolderMode::RememberLastUsed));
    m_cmbGCodeFolderMode->addItem(tr("Always use fixed default folder"),
                                   static_cast<int>(core::GCodeFolderMode::AlwaysUseDefault));
    m_cmbGCodeFolderMode->setMinimumWidth(260);

    m_lblDefaultGCodeDir = new QLabel(tr("Fixed Default Folder:"), grpPost);
    auto* dirRow = new QHBoxLayout();
    dirRow->setSpacing(6);
    m_txtDefaultGCodeDir = new QLineEdit(grpPost);
    m_txtDefaultGCodeDir->setPlaceholderText(QDir::homePath());
    m_btnBrowseGCodeDir = new QPushButton(tr("Browse..."), grpPost);
    dirRow->addWidget(m_txtDefaultGCodeDir, 1);
    dirRow->addWidget(m_btnBrowseGCodeDir);

    formPost->addRow(tr("Default Post-Processor:"), m_cmbDefaultPostProcessor);
    formPost->addRow(tr("G-Code Folder Policy:"), m_cmbGCodeFolderMode);
    formPost->addRow(m_lblDefaultGCodeDir, dirRow);
    layout->addWidget(grpPost);

    connect(m_cmbGCodeFolderMode, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_updatingUi) updateGCodeFolderModeEnablement();
    });
    connect(m_btnBrowseGCodeDir, &QPushButton::clicked, this, [this]() {
        const QString startDir = m_txtDefaultGCodeDir && !m_txtDefaultGCodeDir->text().trimmed().isEmpty()
            ? m_txtDefaultGCodeDir->text().trimmed()
            : QDir::homePath();
        const QString picked = QFileDialog::getExistingDirectory(
            this, tr("Select Default G-Code Output Folder"), startDir);
        if (!picked.isEmpty() && m_txtDefaultGCodeDir) {
            m_txtDefaultGCodeDir->setText(picked);
        }
    });

    // Card 3: PRE-EXPORT G-CODE SAFETY CHECK
    auto* grpSafe = new QGroupBox(tr("PRE-EXPORT G-CODE SAFETY CHECK"), page);
    auto* laySafe = new QVBoxLayout(grpSafe);
    laySafe->setSpacing(8);
    auto* formSafe = new QFormLayout();
    m_cmbGCodeSafetyMode = new QComboBox(grpSafe);
    m_cmbGCodeSafetyMode->addItem(tr("Smart Warning (Offer Recalculate / Save Anyway / Cancel)"),
                                   static_cast<int>(core::GCodeSafetyMode::SmartWarning));
    m_cmbGCodeSafetyMode->addItem(tr("Strict Block (Require Valid / Recalculated Toolpaths)"),
                                   static_cast<int>(core::GCodeSafetyMode::StrictBlock));
    m_cmbGCodeSafetyMode->addItem(tr("Off (Skip Pre-Export Safety Audit)"),
                                   static_cast<int>(core::GCodeSafetyMode::Off));
    formSafe->addRow(tr("Pre-Export Safety Check:"), m_cmbGCodeSafetyMode);
    laySafe->addLayout(formSafe);

    auto* lblSafeNote = new QLabel(
        tr("Audits outdated toolpaths (edited vectors or relief) and rapid/bottom safety bounds before G-code export."),
        grpSafe);
    lblSafeNote->setObjectName(QStringLiteral("PrefNoteBox"));
    lblSafeNote->setWordWrap(true);
    laySafe->addWidget(lblSafeNote);
    layout->addWidget(grpSafe);

    // Card 4: DEFAULT G-CODE SAVE OPTIONS
    auto* grpSaveOpt = new QGroupBox(tr("DEFAULT G-CODE SAVE OPTIONS"), page);
    auto* laySaveOpt = new QVBoxLayout(grpSaveOpt);
    laySaveOpt->setSpacing(6);
    m_chkGCodeSeparateFiles = new QCheckBox(tr("Save toolpaths to separate files"), grpSaveOpt);
    m_chkGCodeAppendDetails = new QCheckBox(tr("Append toolpath details to file name"), grpSaveOpt);
    m_chkGCodeAddHomeMove = new QCheckBox(tr("Add home move at end of file"), grpSaveOpt);
    laySaveOpt->addWidget(m_chkGCodeSeparateFiles);
    laySaveOpt->addWidget(m_chkGCodeAppendDetails);
    laySaveOpt->addWidget(m_chkGCodeAddHomeMove);
    layout->addWidget(grpSaveOpt);

    // Card 5: DEFAULT MACHINE CONTROLS
    auto* grpMachCtrl = new QGroupBox(tr("DEFAULT MACHINE CONTROLS"), page);
    auto* layMachCtrl = new QVBoxLayout(grpMachCtrl);
    layMachCtrl->setSpacing(6);
    m_chkGCodeMistCoolant = new QCheckBox(tr("Enable Air / Mist (M7)"), grpMachCtrl);
    m_chkGCodeFloodCoolant = new QCheckBox(tr("Enable Flood Coolant (M8)"), grpMachCtrl);

    auto* dwellRow = new QHBoxLayout();
    dwellRow->setSpacing(8);
    m_chkGCodeSpindleDwell = new QCheckBox(tr("Spindle Start Dwell (G4):"), grpMachCtrl);
    m_spinGCodeDwellSeconds = new QDoubleSpinBox(grpMachCtrl);
    m_spinGCodeDwellSeconds->setRange(0.1, 60.0);
    m_spinGCodeDwellSeconds->setSingleStep(0.5);
    m_spinGCodeDwellSeconds->setDecimals(1);
    m_spinGCodeDwellSeconds->setSuffix(QStringLiteral(" s"));
    m_spinGCodeDwellSeconds->setFixedWidth(96);
    dwellRow->addWidget(m_chkGCodeSpindleDwell);
    dwellRow->addWidget(m_spinGCodeDwellSeconds);
    dwellRow->addStretch();

    m_chkGCodeToolChangePause = new QCheckBox(tr("Pause on Tool Change (M0)"), grpMachCtrl);
    m_chkGCodeConstantVelocity = new QCheckBox(tr("Constant Velocity (G64)"), grpMachCtrl);
    m_chkGCodeConstantVelocity->setToolTip(tr(
        "Emit G64 Constant Velocity path-blending mode in program header for smooth feeds.\n"
        "Automatically disabled for GRBL controllers that do not support G64."));

    layMachCtrl->addWidget(m_chkGCodeMistCoolant);
    layMachCtrl->addWidget(m_chkGCodeFloodCoolant);
    layMachCtrl->addLayout(dwellRow);
    layMachCtrl->addWidget(m_chkGCodeToolChangePause);
    layMachCtrl->addWidget(m_chkGCodeConstantVelocity);

    auto* lblMachNote = new QLabel(
        tr("These defaults initialize Save Toolpaths every time the export dialog opens. "
           "Temporary changes during export do not overwrite Preferences."),
        grpMachCtrl);
    lblMachNote->setObjectName(QStringLiteral("PrefNoteBox"));
    lblMachNote->setWordWrap(true);
    layMachCtrl->addWidget(lblMachNote);
    layout->addWidget(grpMachCtrl);

    connect(m_chkGCodeSpindleDwell, &QCheckBox::toggled, this, [this](bool) {
        if (!m_updatingUi) updateGCodeMachineControlsEnablement();
    });

    layout->addStretch();
    return page;
}

QWidget* PreferencesDialog::createShortcutsTab() {
    auto* page = new QWidget();
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    // Card 1: KEYBOARD SHORTCUT BINDINGS
    auto* grpList = new QGroupBox(tr("KEYBOARD SHORTCUT BINDINGS"), page);
    auto* layList = new QVBoxLayout(grpList);
    layList->setSpacing(8);

    auto* topRow = new QHBoxLayout();
    topRow->setSpacing(8);
    m_shortcutCategoryCombo = new QComboBox(grpList);
    m_shortcutCategoryCombo->addItem(tr("All Categories"), QString());
    QStringList seenCategories;
    for (const auto& def : core::AppSettings::shortcutDefinitions()) {
        if (!seenCategories.contains(def.category)) {
            seenCategories.push_back(def.category);
            m_shortcutCategoryCombo->addItem(
                QCoreApplication::translate("AppSettings", def.category.toUtf8().constData()),
                def.category);
        }
    }
    m_shortcutFilterEdit = new QLineEdit(grpList);
    m_shortcutFilterEdit->setPlaceholderText(tr("Search command, category, context, or key..."));
    m_shortcutFilterEdit->setClearButtonEnabled(true);
    m_chkShortcutsModifiedOnly = new QCheckBox(tr("Modified Only"), grpList);
    m_btnResetAllShortcuts = new QPushButton(tr("Reset All Defaults"), grpList);
    topRow->addWidget(m_shortcutCategoryCombo);
    topRow->addWidget(m_shortcutFilterEdit, 1);
    topRow->addWidget(m_chkShortcutsModifiedOnly);
    topRow->addWidget(m_btnResetAllShortcuts);
    layList->addLayout(topRow);

    m_shortcutTable = new QTableWidget(grpList);
    m_shortcutTable->setObjectName(QStringLiteral("PrefShortcutTable"));
    m_shortcutTable->setColumnCount(5);
    m_shortcutTable->setHorizontalHeaderLabels({
        tr("Category"),
        tr("Context"),
        tr("Command"),
        tr("Current Shortcut"),
        tr("Default")
    });
    m_shortcutTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_shortcutTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_shortcutTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_shortcutTable->verticalHeader()->setVisible(false);
    m_shortcutTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_shortcutTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_shortcutTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_shortcutTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_shortcutTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_shortcutTable->setMinimumHeight(250);
    layList->addWidget(m_shortcutTable, 1);
    layout->addWidget(grpList, 1);

    // Card 2: EDIT SELECTED SHORTCUT
    auto* grpEdit = new QGroupBox(tr("EDIT SELECTED SHORTCUT"), page);
    auto* layEdit = new QVBoxLayout(grpEdit);
    layEdit->setSpacing(8);

    m_lblSelectedShortcutCmd = new QLabel(tr("Select a command above to customize its keyboard shortcut."), grpEdit);
    layEdit->addWidget(m_lblSelectedShortcutCmd);

    auto* editRow = new QHBoxLayout();
    editRow->setSpacing(8);
    m_shortcutKeyEdit = new QKeySequenceEdit(grpEdit);
    m_shortcutKeyEdit->setClearButtonEnabled(true);
    m_shortcutKeyEdit->setEnabled(false);
    m_btnAssignShortcut = new QPushButton(tr("Assign"), grpEdit);
    m_btnClearShortcut = new QPushButton(tr("Clear"), grpEdit);
    m_btnResetShortcut = new QPushButton(tr("Reset Default"), grpEdit);
    m_btnAssignShortcut->setEnabled(false);
    m_btnClearShortcut->setEnabled(false);
    m_btnResetShortcut->setEnabled(false);

    editRow->addWidget(m_shortcutKeyEdit, 1);
    editRow->addWidget(m_btnAssignShortcut);
    editRow->addWidget(m_btnClearShortcut);
    editRow->addWidget(m_btnResetShortcut);
    layEdit->addLayout(editRow);
    layout->addWidget(grpEdit);

    connect(m_shortcutCategoryCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        refreshShortcutsTable();
    });
    connect(m_shortcutFilterEdit, &QLineEdit::textChanged, this, [this](const QString&) {
        refreshShortcutsTable();
    });
    connect(m_chkShortcutsModifiedOnly, &QCheckBox::toggled, this, [this](bool) {
        refreshShortcutsTable();
    });
    connect(m_shortcutTable, &QTableWidget::currentCellChanged, this, [this](int row, int, int, int) {
        if (row >= 0 && m_shortcutTable) {
            if (auto* item = m_shortcutTable->item(row, 2)) {
                m_selectedShortcutId = item->data(Qt::UserRole).toString();
            }
        } else {
            m_selectedShortcutId.clear();
        }
        updateShortcutEditorFromSelection();
    });
    connect(m_shortcutTable, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row >= 0 && m_shortcutTable) {
            if (auto* item = m_shortcutTable->item(row, 2)) {
                m_selectedShortcutId = item->data(Qt::UserRole).toString();
            }
            updateShortcutEditorFromSelection();
            if (m_shortcutKeyEdit && m_shortcutKeyEdit->isEnabled()) {
                m_shortcutKeyEdit->setFocus();
            }
        }
    });
    connect(m_shortcutKeyEdit, &QKeySequenceEdit::editingFinished, this, [this]() {
        if (m_updatingUi || m_selectedShortcutId.isEmpty() || !m_shortcutKeyEdit) return;
        QKeySequence seq = m_shortcutKeyEdit->keySequence();
        if (seq.count() > 1) {
            seq = QKeySequence(seq[0]);
            const QSignalBlocker b(m_shortcutKeyEdit);
            m_shortcutKeyEdit->setKeySequence(seq);
        }
        commitSelectedShortcut(seq);
    });
    connect(m_btnAssignShortcut, &QPushButton::clicked, this, [this]() {
        if (m_selectedShortcutId.isEmpty() || !m_shortcutKeyEdit) return;
        QKeySequence seq = m_shortcutKeyEdit->keySequence();
        if (seq.count() > 1) {
            seq = QKeySequence(seq[0]);
        }
        commitSelectedShortcut(seq);
    });
    connect(m_btnClearShortcut, &QPushButton::clicked, this, [this]() {
        if (m_selectedShortcutId.isEmpty()) return;
        assignShortcutInDraft(m_selectedShortcutId, QKeySequence(), false);
    });
    connect(m_btnResetShortcut, &QPushButton::clicked, this, [this]() {
        if (m_selectedShortcutId.isEmpty()) return;
        const auto* def = core::AppSettings::findShortcutDefinition(m_selectedShortcutId);
        if (!def) return;
        const QKeySequence defSeq = def->defaultSequence.isEmpty()
            ? QKeySequence()
            : QKeySequence::fromString(def->defaultSequence, QKeySequence::PortableText);
        commitSelectedShortcut(defSeq);
    });
    connect(m_btnResetAllShortcuts, &QPushButton::clicked, this, [this]() {
        if (m_draftCustomShortcuts.isEmpty()) return;
        m_draftCustomShortcuts.clear();
        refreshShortcutsTable();
        updateShortcutEditorFromSelection();
        updateApplyButtonState();
    });

    return page;
}

void PreferencesDialog::connectDirtySignals() {
    if (!m_stack) return;
    const auto markDirty = [this]() {
        if (!m_updatingUi) {
            updateApplyButtonState();
        }
    };
    for (auto* cmb : m_stack->findChildren<QComboBox*>()) {
        if (cmb == m_shortcutCategoryCombo) continue;
        connect(cmb, qOverload<int>(&QComboBox::currentIndexChanged), this, markDirty);
    }
    for (auto* sb : m_stack->findChildren<QSpinBox*>()) {
        connect(sb, qOverload<int>(&QSpinBox::valueChanged), this, markDirty);
    }
    for (auto* dsb : m_stack->findChildren<QDoubleSpinBox*>()) {
        connect(dsb, qOverload<double>(&QDoubleSpinBox::valueChanged), this, markDirty);
    }
    for (auto* chk : m_stack->findChildren<QCheckBox*>()) {
        if (chk == m_chkShortcutsModifiedOnly) continue;
        connect(chk, &QCheckBox::toggled, this, markDirty);
    }
    for (auto* le : m_stack->findChildren<QLineEdit*>()) {
        if (le == m_shortcutFilterEdit) continue;
        if (qobject_cast<QKeySequenceEdit*>(le->parentWidget())) continue;
        connect(le, &QLineEdit::textChanged, this, markDirty);
    }
}

void PreferencesDialog::updateApplyButtonState() {
    if (!m_btnApply) return;
    const bool hasChanges = !(draftData() == m_savedDataSnapshot);
    m_btnApply->setEnabled(hasChanges);
}

bool PreferencesDialog::isReservedShortcutSequence(const QKeySequence& seq, QString* outReason) {
    if (seq.isEmpty()) return false;
    const QKeyCombination combo = seq[0];
    const Qt::Key key = combo.key();
    const Qt::KeyboardModifiers mods =
        combo.keyboardModifiers() & (Qt::ControlModifier | Qt::ShiftModifier | Qt::AltModifier | Qt::MetaModifier);
    const bool hasCmdMod = (mods & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != Qt::NoModifier;

    if (key == Qt::Key_Escape) {
        if (outReason) *outReason = tr("Escape is reserved for canceling active tools and closing panels.");
        return true;
    }
    if (!hasCmdMod && (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space ||
                       key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Backspace)) {
        if (outReason) *outReason = tr("Enter, Space, Tab, and Backspace without Ctrl/Alt are reserved for canvas and dialog navigation.");
        return true;
    }
    if ((key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down) &&
        (mods & Qt::MetaModifier) == Qt::NoModifier) {
        if (outReason) *outReason = tr("Arrow keys are reserved for 2D vector and node nudging.");
        return true;
    }
    return false;
}

QString PreferencesDialog::findConflictingShortcutAction(const QString& actionId, const QKeySequence& seq) const {
    if (seq.isEmpty()) return QString();
    const auto* targetDef = core::AppSettings::findShortcutDefinition(actionId);
    const core::ShortcutContext targetCtx = targetDef ? targetDef->context : core::ShortcutContext::Global;
    core::AppSettingsData tmp;
    tmp.customShortcuts = m_draftCustomShortcuts;
    for (const auto& def : core::AppSettings::shortcutDefinitions()) {
        if (def.id == actionId || def.context != targetCtx) continue;
        const QKeySequence existing = core::AppSettings::resolvedShortcut(tmp, def.id);
        if (!existing.isEmpty() && existing == seq) {
            return def.id;
        }
    }
    return QString();
}

QString PreferencesDialog::findCrossContextOverlapAction(const QString& actionId, const QKeySequence& seq) const {
    if (seq.isEmpty()) return QString();
    const auto* targetDef = core::AppSettings::findShortcutDefinition(actionId);
    const core::ShortcutContext targetCtx = targetDef ? targetDef->context : core::ShortcutContext::Global;
    core::AppSettingsData tmp;
    tmp.customShortcuts = m_draftCustomShortcuts;
    for (const auto& def : core::AppSettings::shortcutDefinitions()) {
        if (def.id == actionId || def.context == targetCtx) continue;
        const bool involvesGlobal = (targetCtx == core::ShortcutContext::Global || def.context == core::ShortcutContext::Global);
        if (!involvesGlobal) continue;
        const QKeySequence existing = core::AppSettings::resolvedShortcut(tmp, def.id);
        if (!existing.isEmpty() && existing == seq) {
            return def.id;
        }
    }
    return QString();
}

bool PreferencesDialog::assignShortcutInDraft(const QString& actionId, const QKeySequence& seq, bool replaceConflicts) {
    const auto* def = core::AppSettings::findShortcutDefinition(actionId);
    if (!def) return false;

    const QString conflictId = findConflictingShortcutAction(actionId, seq);
    if (!conflictId.isEmpty()) {
        if (!replaceConflicts) {
            return false;
        }
        // Clear shortcut on conflicting action (or record empty override if its default was seq)
        const auto* conflictDef = core::AppSettings::findShortcutDefinition(conflictId);
        if (conflictDef && conflictDef->defaultSequence.isEmpty()) {
            m_draftCustomShortcuts.remove(conflictId);
        } else {
            m_draftCustomShortcuts.insert(conflictId, QString());
        }
    }

    const QString newNorm = seq.isEmpty() ? QString() : seq.toString(QKeySequence::PortableText);
    const QString defNorm = def->defaultSequence.isEmpty()
        ? QString()
        : QKeySequence::fromString(def->defaultSequence, QKeySequence::PortableText).toString(QKeySequence::PortableText);
    if (newNorm == defNorm) {
        m_draftCustomShortcuts.remove(actionId);
    } else {
        m_draftCustomShortcuts.insert(actionId, newNorm);
    }

    refreshShortcutsTable();
    updateShortcutEditorFromSelection();
    updateApplyButtonState();
    return true;
}

void PreferencesDialog::commitSelectedShortcut(const QKeySequence& rawSeq) {
    if (m_selectedShortcutId.isEmpty()) return;

    core::AppSettingsData tmp;
    tmp.customShortcuts = m_draftCustomShortcuts;
    const QKeySequence prevSeq = core::AppSettings::resolvedShortcut(tmp, m_selectedShortcutId);
    if (rawSeq == prevSeq) {
        return;
    }

    QString reservedReason;
    if (isReservedShortcutSequence(rawSeq, &reservedReason)) {
        QMessageBox::warning(this, tr("Reserved Shortcut Key"), reservedReason);
        updateShortcutEditorFromSelection();
        return;
    }

    const QString conflictId = findConflictingShortcutAction(m_selectedShortcutId, rawSeq);
    if (!conflictId.isEmpty()) {
        const auto* targetDef = core::AppSettings::findShortcutDefinition(m_selectedShortcutId);
        const auto* conflictDef = core::AppSettings::findShortcutDefinition(conflictId);
        const QString keyText = rawSeq.toString(QKeySequence::NativeText);
        const QString conflictCmd = conflictDef
            ? QCoreApplication::translate("AppSettings", conflictDef->label.toUtf8().constData())
            : conflictId;
        const QString conflictCat = conflictDef
            ? QCoreApplication::translate("AppSettings", conflictDef->category.toUtf8().constData())
            : QString();
        const QString targetCmd = targetDef
            ? QCoreApplication::translate("AppSettings", targetDef->label.toUtf8().constData())
            : m_selectedShortcutId;
        const QString answerText = tr(
            "The shortcut '%1' is already assigned in %2 to:\n  %3 (%4)\n\n"
            "Do you want to replace it and reassign '%1' to '%5'?")
            .arg(keyText)
            .arg(targetDef ? core::AppSettings::contextLabel(targetDef->context) : tr("Global"))
            .arg(conflictCmd)
            .arg(conflictCat)
            .arg(targetCmd);
        const auto res = QMessageBox::question(
            this, tr("Replace Existing Shortcut?"), answerText,
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (res != QMessageBox::Yes) {
            updateShortcutEditorFromSelection();
            return;
        }
        assignShortcutInDraft(m_selectedShortcutId, rawSeq, true);
        return;
    }

    const QString overlapId = findCrossContextOverlapAction(m_selectedShortcutId, rawSeq);
    if (!overlapId.isEmpty()) {
        const auto* overlapDef = core::AppSettings::findShortcutDefinition(overlapId);
        const QString keyText = rawSeq.toString(QKeySequence::NativeText);
        const QString overlapCtx = overlapDef ? core::AppSettings::contextLabel(overlapDef->context) : tr("local mode");
        const QString overlapLabel = overlapDef
            ? QCoreApplication::translate("AppSettings", overlapDef->label.toUtf8().constData())
            : overlapId;
        const QString warnText = tr(
            "The shortcut '%1' is also used by '%2' (%3).\n"
            "When that context is active, the local shortcut takes priority over Global shortcuts.\n\n"
            "Do you want to assign '%1' anyway?")
            .arg(keyText)
            .arg(overlapLabel)
            .arg(overlapCtx);
        const auto res = QMessageBox::question(
            this, tr("Cross-Context Shortcut Overlap"), warnText,
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (res != QMessageBox::Yes) {
            updateShortcutEditorFromSelection();
            return;
        }
    }

    assignShortcutInDraft(m_selectedShortcutId, rawSeq, false);
}

void PreferencesDialog::refreshShortcutsTable() {
    if (!m_shortcutTable) return;
    const QSignalBlocker b(m_shortcutTable);
    const QString catFilter = m_shortcutCategoryCombo ? m_shortcutCategoryCombo->currentData().toString() : QString();
    const QString filter = m_shortcutFilterEdit ? m_shortcutFilterEdit->text().trimmed() : QString();
    const bool modifiedOnly = (m_chkShortcutsModifiedOnly && m_chkShortcutsModifiedOnly->isChecked());

    core::AppSettingsData tmp;
    tmp.customShortcuts = m_draftCustomShortcuts;

    m_shortcutTable->setRowCount(0);
    int rowToSelect = -1;
    for (const auto& def : core::AppSettings::shortcutDefinitions()) {
        const bool isModified = m_draftCustomShortcuts.contains(def.id);
        if (modifiedOnly && !isModified) continue;
        if (!catFilter.isEmpty() && def.category != catFilter) continue;

        const QString catText = QCoreApplication::translate("AppSettings", def.category.toUtf8().constData());
        const QString cmdText = QCoreApplication::translate("AppSettings", def.label.toUtf8().constData());
        const QString ctxText = core::AppSettings::contextLabel(def.context);
        const QKeySequence curSeq = core::AppSettings::resolvedShortcut(tmp, def.id);
        const QString curText = curSeq.isEmpty() ? QStringLiteral("—") : curSeq.toString(QKeySequence::NativeText);
        const QKeySequence defSeq = def.defaultSequence.isEmpty()
            ? QKeySequence()
            : QKeySequence::fromString(def.defaultSequence, QKeySequence::PortableText);
        const QString defText = defSeq.isEmpty() ? QStringLiteral("—") : defSeq.toString(QKeySequence::NativeText);

        if (!filter.isEmpty()) {
            const bool match = catText.contains(filter, Qt::CaseInsensitive) ||
                               def.category.contains(filter, Qt::CaseInsensitive) ||
                               ctxText.contains(filter, Qt::CaseInsensitive) ||
                               cmdText.contains(filter, Qt::CaseInsensitive) ||
                               def.label.contains(filter, Qt::CaseInsensitive) ||
                               curText.contains(filter, Qt::CaseInsensitive) ||
                               defText.contains(filter, Qt::CaseInsensitive);
            if (!match) continue;
        }

        const int r = m_shortcutTable->rowCount();
        m_shortcutTable->insertRow(r);
        auto* itemCat = new QTableWidgetItem(catText);
        auto* itemCtx = new QTableWidgetItem(ctxText);
        auto* itemCmd = new QTableWidgetItem(cmdText);
        auto* itemCur = new QTableWidgetItem(curText);
        auto* itemDef = new QTableWidgetItem(defText);
        itemCmd->setData(Qt::UserRole, def.id);

        if (isModified) {
            QFont f = itemCur->font();
            f.setBold(true);
            itemCur->setFont(f);
            itemCur->setForeground(QColor(0xD9, 0x77, 0x24));
        }

        m_shortcutTable->setItem(r, 0, itemCat);
        m_shortcutTable->setItem(r, 1, itemCtx);
        m_shortcutTable->setItem(r, 2, itemCmd);
        m_shortcutTable->setItem(r, 3, itemCur);
        m_shortcutTable->setItem(r, 4, itemDef);

        if (def.id == m_selectedShortcutId) {
            rowToSelect = r;
        }
    }

    if (rowToSelect >= 0) {
        m_shortcutTable->selectRow(rowToSelect);
    }
}

void PreferencesDialog::updateShortcutEditorFromSelection() {
    const auto* def = m_selectedShortcutId.isEmpty()
        ? nullptr
        : core::AppSettings::findShortcutDefinition(m_selectedShortcutId);
    const bool hasSel = (def != nullptr);

    if (m_shortcutKeyEdit) m_shortcutKeyEdit->setEnabled(hasSel);
    if (m_btnAssignShortcut) m_btnAssignShortcut->setEnabled(hasSel);
    if (m_btnClearShortcut) m_btnClearShortcut->setEnabled(hasSel);
    if (m_btnResetShortcut) m_btnResetShortcut->setEnabled(hasSel);

    if (!hasSel) {
        if (m_lblSelectedShortcutCmd) {
            m_lblSelectedShortcutCmd->setText(tr("Select a command above to customize its keyboard shortcut."));
        }
        if (m_shortcutKeyEdit) {
            const QSignalBlocker b(m_shortcutKeyEdit);
            m_shortcutKeyEdit->clear();
        }
        return;
    }

    if (m_lblSelectedShortcutCmd) {
        const QString catText = QCoreApplication::translate("AppSettings", def->category.toUtf8().constData());
        const QString cmdText = QCoreApplication::translate("AppSettings", def->label.toUtf8().constData());
        m_lblSelectedShortcutCmd->setText(
            QStringLiteral("[%1] %2 -> %3")
                .arg(core::AppSettings::contextLabel(def->context), catText, cmdText));
    }
    if (m_shortcutKeyEdit) {
        core::AppSettingsData tmp;
        tmp.customShortcuts = m_draftCustomShortcuts;
        const QKeySequence cur = core::AppSettings::resolvedShortcut(tmp, def->id);
        const QSignalBlocker b(m_shortcutKeyEdit);
        m_shortcutKeyEdit->setKeySequence(cur);
    }
}

void PreferencesDialog::updateTheme(bool isLight) {
    m_isLight = isLight;
    setStyleSheet(preferencesStyleSheet(isLight));
}

void PreferencesDialog::setCurrentTabIndex(int index) {
    if (!m_sidebar || index < 0 || index >= m_sidebar->count()) return;
    m_sidebar->setCurrentRow(index);
}

int PreferencesDialog::currentTabIndex() const {
    return m_sidebar ? m_sidebar->currentRow() : 0;
}

void PreferencesDialog::updateStageBadge() {
    if (!m_lblStageBadge) return;
    const int idx = currentTabIndex();
    if (idx >= 5) {
        m_lblStageBadge->setText(tr("Shortcuts"));
    } else if (idx >= 3) {
        m_lblStageBadge->setText(tr("3D & CAM"));
    } else {
        m_lblStageBadge->setText(tr("Core & 2D"));
    }
}

void PreferencesDialog::updateGCodeFolderModeEnablement() {
    const bool useFixed = (m_cmbGCodeFolderMode &&
        m_cmbGCodeFolderMode->currentData().toInt() == static_cast<int>(core::GCodeFolderMode::AlwaysUseDefault));
    if (m_lblDefaultGCodeDir) m_lblDefaultGCodeDir->setEnabled(useFixed);
    if (m_txtDefaultGCodeDir) m_txtDefaultGCodeDir->setEnabled(useFixed);
    if (m_btnBrowseGCodeDir) m_btnBrowseGCodeDir->setEnabled(useFixed);
}

void PreferencesDialog::updateGCodeMachineControlsEnablement() {
    const bool dwellOn = (m_chkGCodeSpindleDwell && m_chkGCodeSpindleDwell->isChecked());
    if (m_spinGCodeDwellSeconds) {
        m_spinGCodeDwellSeconds->setEnabled(dwellOn);
    }
}

void PreferencesDialog::updateNudgeUnitAndEnablement() {
    const core::Unit targetUnit = (m_cmbDisplayUnit && m_cmbDisplayUnit->currentData().toInt() == static_cast<int>(core::Unit::Inches))
        ? core::Unit::Inches
        : core::Unit::Millimeters;

    const bool fixedNudge = (!m_cmbNudgeMode || m_cmbNudgeMode->currentData().toInt() == static_cast<int>(core::NudgeMode::FixedMm));

    m_updatingUi = true;
    UnitSpinHelper::convertUnits(m_spinNudgeStep, SpinUnitKind::CoarseLength, 0.001, 1000.0, 1.0, m_activeNudgeDisplayUnit, targetUnit);
    UnitSpinHelper::convertUnits(m_spinNudgeFine, SpinUnitKind::FineLength, 0.001, 1000.0, 0.1, m_activeNudgeDisplayUnit, targetUnit);
    UnitSpinHelper::convertUnits(m_spinNudgeCoarse, SpinUnitKind::CoarseLength, 0.01, 5000.0, 10.0, m_activeNudgeDisplayUnit, targetUnit);
    if (m_spinNudgeStep) m_spinNudgeStep->setEnabled(fixedNudge);
    if (m_spinNudgeFine) m_spinNudgeFine->setEnabled(fixedNudge);
    if (m_spinNudgeCoarse) m_spinNudgeCoarse->setEnabled(fixedNudge);

    UnitSpinHelper::convertUnits(m_spinDefaultSafeZ, SpinUnitKind::CoarseLength, 0.5, 500.0, 1.0, m_activeNudgeDisplayUnit, targetUnit);
    UnitSpinHelper::convertUnits(m_spinDefaultHomeZ, SpinUnitKind::CoarseLength, 0.5, 500.0, 1.0, m_activeNudgeDisplayUnit, targetUnit);
    UnitSpinHelper::convertUnits(m_spinDefaultRapidRate, SpinUnitKind::FeedRate, 100.0, 100000.0, 500.0, m_activeNudgeDisplayUnit, targetUnit);
    UnitSpinHelper::convertUnits(m_spinAccelX, SpinUnitKind::Acceleration, 1.0, 50000.0, 50.0, m_activeNudgeDisplayUnit, targetUnit);
    UnitSpinHelper::convertUnits(m_spinAccelY, SpinUnitKind::Acceleration, 1.0, 50000.0, 50.0, m_activeNudgeDisplayUnit, targetUnit);
    UnitSpinHelper::convertUnits(m_spinAccelZ, SpinUnitKind::Acceleration, 1.0, 50000.0, 50.0, m_activeNudgeDisplayUnit, targetUnit);
    m_activeNudgeDisplayUnit = targetUnit;

    const bool useKin = (m_chkUseMachineAccelLimits && m_chkUseMachineAccelLimits->isChecked());
    if (m_lblAccelX) m_lblAccelX->setEnabled(useKin);
    if (m_lblAccelY) m_lblAccelY->setEnabled(useKin);
    if (m_lblAccelZ) m_lblAccelZ->setEnabled(useKin);
    if (m_spinAccelX) m_spinAccelX->setEnabled(useKin);
    if (m_spinAccelY) m_spinAccelY->setEnabled(useKin);
    if (m_spinAccelZ) m_spinAccelZ->setEnabled(useKin);

    if (m_lblNudgeNormal) m_lblNudgeNormal->setEnabled(fixedNudge);
    if (m_lblNudgeFine) m_lblNudgeFine->setEnabled(fixedNudge);
    if (m_lblNudgeCoarse) m_lblNudgeCoarse->setEnabled(fixedNudge);
    m_updatingUi = false;
}

void PreferencesDialog::setDraftData(const core::AppSettingsData& data) {
    const core::AppSettingsData d = core::AppSettings::sanitized(data);
    m_updatingUi = true;

    if (m_cmbDisplayUnit) {
        const int idx = m_cmbDisplayUnit->findData(static_cast<int>(d.displayUnit));
        if (idx >= 0) m_cmbDisplayUnit->setCurrentIndex(idx);
    }
    if (m_cmbImportUnit) {
        const int idx = m_cmbImportUnit->findData(static_cast<int>(d.defaultImportUnit));
        if (idx >= 0) m_cmbImportUnit->setCurrentIndex(idx);
    }
    if (m_spinMaxRecent) m_spinMaxRecent->setValue(d.maxRecentFiles);
    if (m_chkLegacyArtAssistant) m_chkLegacyArtAssistant->setChecked(d.enableLegacyArtAssistant);
    if (m_chkDoubleClickShapeEditor) m_chkDoubleClickShapeEditor->setChecked(d.doubleClickOpensShapeEditor);
    if (m_cmbLanguage) {
        const int langIdx = m_cmbLanguage->findData(d.languageCode);
        m_cmbLanguage->setCurrentIndex(langIdx >= 0 ? langIdx : 0);
    }

    if (m_sliderSnapTol) m_sliderSnapTol->setValue(d.snapTolerancePx);
    if (m_spinSnapTol) m_spinSnapTol->setValue(d.snapTolerancePx);
    if (m_chkSnapEndpoints) m_chkSnapEndpoints->setChecked(d.snapEndpoints);
    if (m_chkSnapMidpoints) m_chkSnapMidpoints->setChecked(d.snapMidpoints);
    if (m_chkSnapCenters) m_chkSnapCenters->setChecked(d.snapCenters);
    if (m_chkSnapGuidelines) m_chkSnapGuidelines->setChecked(d.snapGuidelines);

    if (m_cmbNudgeMode) {
        const int idx = m_cmbNudgeMode->findData(static_cast<int>(d.nudgeMode));
        if (idx >= 0) m_cmbNudgeMode->setCurrentIndex(idx);
    }

    m_activeNudgeDisplayUnit = d.displayUnit;
    auto initUnitSpin = [&](QDoubleSpinBox* sb, SpinUnitKind kind, double valMm, double minMm, double maxMm, double stepMm) {
        if (!sb) return;
        UnitSpinHelper::configure(sb, kind, minMm, maxMm, stepMm, d.displayUnit);
        UnitSpinHelper::writeMm(sb, valMm, d.displayUnit, true);
    };
    initUnitSpin(m_spinNudgeStep, SpinUnitKind::CoarseLength, d.nudgeStepMm, 0.001, 1000.0, 1.0);
    initUnitSpin(m_spinNudgeFine, SpinUnitKind::FineLength, d.nudgeFineStepMm, 0.001, 1000.0, 0.1);
    initUnitSpin(m_spinNudgeCoarse, SpinUnitKind::CoarseLength, d.nudgeCoarseStepMm, 0.01, 5000.0, 10.0);

    if (m_cmbGridSpacing) {
        const int idx = m_cmbGridSpacing->findData(static_cast<int>(d.gridSpacingMode));
        if (idx >= 0) m_cmbGridSpacing->setCurrentIndex(idx);
    }

    if (m_cmbAutoSave) {
        const int idx = m_cmbAutoSave->findData(d.autoSaveIntervalMinutes);
        if (idx >= 0) m_cmbAutoSave->setCurrentIndex(idx);
    }
    if (m_spinVectorUndo) m_spinVectorUndo->setValue(d.maxVectorUndoSteps);
    if (m_spinReliefUndo) m_spinReliefUndo->setValue(d.maxReliefUndoSteps);

    if (m_cmbDefault3DMaterial) {
        const int idx = m_cmbDefault3DMaterial->findData(d.default3DMaterial);
        if (idx >= 0) m_cmbDefault3DMaterial->setCurrentIndex(idx);
    }
    if (m_cmbDefaultSimQuality) {
        const int idx = m_cmbDefaultSimQuality->findData(d.defaultSimQuality);
        if (idx >= 0) m_cmbDefaultSimQuality->setCurrentIndex(idx);
    }
    if (m_cmbDefaultSculptDisplay) {
        const int idx = m_cmbDefaultSculptDisplay->findData(d.defaultSculptDisplay);
        if (idx >= 0) m_cmbDefaultSculptDisplay->setCurrentIndex(idx);
    }
    if (m_cmbCpuThreads) {
        int idx = m_cmbCpuThreads->findData(d.cpuThreads);
        if (idx < 0 && d.cpuThreads > 0) {
            m_cmbCpuThreads->addItem(tr("%1 threads").arg(d.cpuThreads), d.cpuThreads);
            idx = m_cmbCpuThreads->count() - 1;
        }
        if (idx >= 0) m_cmbCpuThreads->setCurrentIndex(idx);
    }

    initUnitSpin(m_spinDefaultSafeZ, SpinUnitKind::CoarseLength, d.defaultSafeZMm, 0.5, 500.0, 1.0);
    initUnitSpin(m_spinDefaultHomeZ, SpinUnitKind::CoarseLength, d.defaultHomeZMm, 0.5, 500.0, 1.0);
    initUnitSpin(m_spinDefaultRapidRate, SpinUnitKind::FeedRate, d.defaultRapidRateMmMin, 100.0, 100000.0, 500.0);
    if (m_chkUseMachineAccelLimits) m_chkUseMachineAccelLimits->setChecked(d.useMachineAccelerationLimits);
    initUnitSpin(m_spinAccelX, SpinUnitKind::Acceleration, d.accelXMmS2, 1.0, 50000.0, 50.0);
    initUnitSpin(m_spinAccelY, SpinUnitKind::Acceleration, d.accelYMmS2, 1.0, 50000.0, 50.0);
    initUnitSpin(m_spinAccelZ, SpinUnitKind::Acceleration, d.accelZMmS2, 1.0, 50000.0, 50.0);
    if (m_cmbDefaultPostProcessor) {
        int idx = m_cmbDefaultPostProcessor->findData(d.defaultPostProcessor);
        if (idx < 0 && !d.defaultPostProcessor.trimmed().isEmpty()) {
            m_cmbDefaultPostProcessor->addItem(d.defaultPostProcessor, d.defaultPostProcessor);
            idx = m_cmbDefaultPostProcessor->count() - 1;
        }
        m_cmbDefaultPostProcessor->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    if (m_cmbGCodeFolderMode) {
        const int idx = m_cmbGCodeFolderMode->findData(static_cast<int>(d.gcodeFolderMode));
        if (idx >= 0) m_cmbGCodeFolderMode->setCurrentIndex(idx);
    }
    if (m_txtDefaultGCodeDir) m_txtDefaultGCodeDir->setText(d.defaultGCodeDir);
    if (m_cmbGCodeSafetyMode) {
        const int idx = m_cmbGCodeSafetyMode->findData(static_cast<int>(d.gcodeSafetyMode));
        if (idx >= 0) m_cmbGCodeSafetyMode->setCurrentIndex(idx);
    }
    if (m_chkGCodeSeparateFiles) m_chkGCodeSeparateFiles->setChecked(d.gcodeSeparateFiles);
    if (m_chkGCodeAppendDetails) m_chkGCodeAppendDetails->setChecked(d.gcodeAppendDetails);
    if (m_chkGCodeAddHomeMove) m_chkGCodeAddHomeMove->setChecked(d.gcodeAddHomeMove);
    if (m_chkGCodeMistCoolant) m_chkGCodeMistCoolant->setChecked(d.gcodeMistCoolant);
    if (m_chkGCodeFloodCoolant) m_chkGCodeFloodCoolant->setChecked(d.gcodeFloodCoolant);
    if (m_chkGCodeSpindleDwell) m_chkGCodeSpindleDwell->setChecked(d.gcodeSpindleDwell);
    if (m_spinGCodeDwellSeconds) m_spinGCodeDwellSeconds->setValue(d.gcodeSpindleDwellSeconds);
    if (m_chkGCodeToolChangePause) m_chkGCodeToolChangePause->setChecked(d.gcodeToolChangePause);
    if (m_chkGCodeConstantVelocity) m_chkGCodeConstantVelocity->setChecked(d.gcodeConstantVelocity);

    m_draftCustomShortcuts = d.customShortcuts;
    refreshShortcutsTable();
    updateShortcutEditorFromSelection();

    m_updatingUi = false;
    updateNudgeUnitAndEnablement();
    updateGCodeFolderModeEnablement();
    updateGCodeMachineControlsEnablement();
    updateStageBadge();
    updateApplyButtonState();
}

core::AppSettingsData PreferencesDialog::draftData() const {
    core::AppSettingsData d = core::AppSettings::instance().data();

    if (m_cmbDisplayUnit) {
        d.displayUnit = static_cast<core::Unit>(m_cmbDisplayUnit->currentData().toInt());
    }
    d.decimalPrecision = core::AppSettings::decimalsForUnit(d.displayUnit);
    if (m_cmbImportUnit) {
        d.defaultImportUnit = static_cast<core::Unit>(m_cmbImportUnit->currentData().toInt());
    }
    if (m_spinMaxRecent) d.maxRecentFiles = m_spinMaxRecent->value();
    if (m_chkLegacyArtAssistant) d.enableLegacyArtAssistant = m_chkLegacyArtAssistant->isChecked();
    if (m_chkDoubleClickShapeEditor) d.doubleClickOpensShapeEditor = m_chkDoubleClickShapeEditor->isChecked();
    if (m_cmbLanguage) {
        const QString selLang = m_cmbLanguage->currentData().toString().trimmed();
        d.languageCode = selLang.isEmpty() ? QStringLiteral("en_US") : selLang;
    } else {
        d.languageCode = QStringLiteral("en_US");
    }

    if (m_spinSnapTol) d.snapTolerancePx = m_spinSnapTol->value();
    if (m_chkSnapEndpoints) d.snapEndpoints = m_chkSnapEndpoints->isChecked();
    if (m_chkSnapMidpoints) d.snapMidpoints = m_chkSnapMidpoints->isChecked();
    if (m_chkSnapCenters) d.snapCenters = m_chkSnapCenters->isChecked();
    if (m_chkSnapGuidelines) d.snapGuidelines = m_chkSnapGuidelines->isChecked();
    if (m_cmbNudgeMode) {
        d.nudgeMode = static_cast<core::NudgeMode>(m_cmbNudgeMode->currentData().toInt());
    }
    if (m_spinNudgeStep) d.nudgeStepMm = core::AppSettings::unitToMm(m_spinNudgeStep->value(), m_activeNudgeDisplayUnit);
    if (m_spinNudgeFine) d.nudgeFineStepMm = core::AppSettings::unitToMm(m_spinNudgeFine->value(), m_activeNudgeDisplayUnit);
    if (m_spinNudgeCoarse) d.nudgeCoarseStepMm = core::AppSettings::unitToMm(m_spinNudgeCoarse->value(), m_activeNudgeDisplayUnit);
    if (m_cmbGridSpacing) {
        d.gridSpacingMode = static_cast<core::GridSpacingMode>(m_cmbGridSpacing->currentData().toInt());
    }

    if (m_cmbAutoSave) d.autoSaveIntervalMinutes = m_cmbAutoSave->currentData().toInt();
    if (m_spinVectorUndo) d.maxVectorUndoSteps = m_spinVectorUndo->value();
    if (m_spinReliefUndo) d.maxReliefUndoSteps = m_spinReliefUndo->value();

    if (m_cmbDefault3DMaterial) d.default3DMaterial = m_cmbDefault3DMaterial->currentData().toInt();
    if (m_cmbDefaultSimQuality) d.defaultSimQuality = m_cmbDefaultSimQuality->currentData().toInt();
    if (m_cmbDefaultSculptDisplay) d.defaultSculptDisplay = m_cmbDefaultSculptDisplay->currentData().toInt();
    if (m_cmbCpuThreads) d.cpuThreads = m_cmbCpuThreads->currentData().toInt();

    if (m_spinDefaultSafeZ) d.defaultSafeZMm = UnitSpinHelper::readMm(m_spinDefaultSafeZ, m_activeNudgeDisplayUnit);
    if (m_spinDefaultHomeZ) d.defaultHomeZMm = UnitSpinHelper::readMm(m_spinDefaultHomeZ, m_activeNudgeDisplayUnit);
    if (m_spinDefaultRapidRate) d.defaultRapidRateMmMin = UnitSpinHelper::readMm(m_spinDefaultRapidRate, m_activeNudgeDisplayUnit);
    if (m_chkUseMachineAccelLimits) d.useMachineAccelerationLimits = m_chkUseMachineAccelLimits->isChecked();
    if (m_spinAccelX) d.accelXMmS2 = UnitSpinHelper::readMm(m_spinAccelX, m_activeNudgeDisplayUnit);
    if (m_spinAccelY) d.accelYMmS2 = UnitSpinHelper::readMm(m_spinAccelY, m_activeNudgeDisplayUnit);
    if (m_spinAccelZ) d.accelZMmS2 = UnitSpinHelper::readMm(m_spinAccelZ, m_activeNudgeDisplayUnit);
    if (m_cmbDefaultPostProcessor) d.defaultPostProcessor = m_cmbDefaultPostProcessor->currentData().toString();
    if (m_cmbGCodeFolderMode) {
        d.gcodeFolderMode = static_cast<core::GCodeFolderMode>(m_cmbGCodeFolderMode->currentData().toInt());
    }
    if (m_txtDefaultGCodeDir) d.defaultGCodeDir = m_txtDefaultGCodeDir->text().trimmed();
    if (m_cmbGCodeSafetyMode) {
        d.gcodeSafetyMode = static_cast<core::GCodeSafetyMode>(m_cmbGCodeSafetyMode->currentData().toInt());
    }
    if (m_chkGCodeSeparateFiles) d.gcodeSeparateFiles = m_chkGCodeSeparateFiles->isChecked();
    if (m_chkGCodeAppendDetails) d.gcodeAppendDetails = m_chkGCodeAppendDetails->isChecked();
    if (m_chkGCodeAddHomeMove) d.gcodeAddHomeMove = m_chkGCodeAddHomeMove->isChecked();
    if (m_chkGCodeMistCoolant) d.gcodeMistCoolant = m_chkGCodeMistCoolant->isChecked();
    if (m_chkGCodeFloodCoolant) d.gcodeFloodCoolant = m_chkGCodeFloodCoolant->isChecked();
    if (m_chkGCodeSpindleDwell) d.gcodeSpindleDwell = m_chkGCodeSpindleDwell->isChecked();
    if (m_spinGCodeDwellSeconds) d.gcodeSpindleDwellSeconds = m_spinGCodeDwellSeconds->value();
    if (m_chkGCodeToolChangePause) d.gcodeToolChangePause = m_chkGCodeToolChangePause->isChecked();
    if (m_chkGCodeConstantVelocity) d.gcodeConstantVelocity = m_chkGCodeConstantVelocity->isChecked();
    d.customShortcuts = m_draftCustomShortcuts;

    return core::AppSettings::sanitized(d);
}

void PreferencesDialog::applyChanges() {
    const core::AppSettingsData committed = draftData();
    core::AppSettings::instance().setData(committed, true);
    m_savedDataSnapshot = committed;
    updateApplyButtonState();
    emit settingsApplied();
}

void PreferencesDialog::restoreDefaults() {
    setDraftData(core::AppSettingsData{});
}

void PreferencesDialog::promptRestartIfLanguageChanged(
    const QString& previousLanguageCode,
    const QString& committedLanguageCode
) {
    if (previousLanguageCode == committedLanguageCode) return;

    QMessageBox msgBox(this);
    msgBox.setIcon(QMessageBox::Question);
    msgBox.setWindowTitle(tr("Restart Required"));
    msgBox.setText(tr("The interface language has been updated."));
    msgBox.setInformativeText(tr("DegMill needs to restart to apply the new language across all menus, docks, and dialogs.\n\nRestart now?"));
    QPushButton* btnRestart = msgBox.addButton(tr("Restart Now"), QMessageBox::AcceptRole);
    msgBox.addButton(tr("Restart Later"), QMessageBox::RejectRole);
    msgBox.setDefaultButton(btnRestart);
    msgBox.exec();
    if (msgBox.clickedButton() == btnRestart) {
        emit restartRequested();
    }
}

void PreferencesDialog::onApplyClicked() {
    const QString prevLang = m_savedDataSnapshot.languageCode;
    applyChanges();
    bool restart = false;
    QMetaObject::Connection conn = connect(this, &PreferencesDialog::restartRequested, this, [&restart]() {
        restart = true;
    });
    promptRestartIfLanguageChanged(prevLang, m_savedDataSnapshot.languageCode);
    disconnect(conn);
    if (restart) {
        accept();
    }
}

void PreferencesDialog::onOkClicked() {
    const QString prevLang = m_savedDataSnapshot.languageCode;
    applyChanges();
    promptRestartIfLanguageChanged(prevLang, m_savedDataSnapshot.languageCode);
    accept();
}

void PreferencesDialog::onRestoreDefaultsClicked() {
    restoreDefaults();
}

void PreferencesDialog::onExportJsonClicked() {
    const QString path = QFileDialog::getSaveFileName(
        this,
        tr("Export Preferences"),
        QDir::home().filePath(QStringLiteral("degmill_preferences.json")),
        tr("JSON Files (*.json)"));
    if (path.isEmpty()) return;

    if (!core::AppSettings::exportDataToJsonFile(draftData(), path)) {
        QMessageBox::critical(this, tr("Export Error"),
            tr("Failed to write preferences JSON file."));
        return;
    }
    QMessageBox::information(this, tr("Export Preferences"),
        tr("Preferences exported successfully."));
}

void PreferencesDialog::onImportJsonClicked() {
    const QString path = QFileDialog::getOpenFileName(
        this,
        tr("Import Preferences"),
        QDir::homePath(),
        tr("JSON Files (*.json)"));
    if (path.isEmpty()) return;

    core::AppSettingsData imported;
    if (!core::AppSettings::importDataFromJsonFile(path, draftData(), imported)) {
        QMessageBox::warning(this, tr("Import Error"),
            tr("Invalid or incompatible preferences JSON file."));
        return;
    }
    setDraftData(imported);
}

} // namespace degmill::ui
