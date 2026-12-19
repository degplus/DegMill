// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ui/VectorLibraryDialog.hpp"
#include "ui/UiTranslationHelpers.hpp"

#include <QButtonGroup>
#include <QComboBox>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace degmill::ui {

namespace {

QString vectorLibraryStyleSheet(bool isLight) {
    if (isLight) {
        return QStringLiteral(
            "QDialog#VecLibRoot { background-color: #FFFFFF; color: #18181B; }"
            "QWidget#VecLibTitleBar, QWidget#VecLibFooter, QWidget#VecLibToolbar { background-color: #F8FAFC; }"
            "QWidget#VecLibTitleBar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#VecLibToolbar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#VecLibFooter { border-top: 1px solid #E2E8F0; }"
            "QWidget#VecLibCats { background-color: #F8FAFC; border-right: 1px solid #E2E8F0; }"
            "QWidget#VecLibInspector, QScrollArea#VecLibInspectorScroll { background-color: #F8FAFC; }"
            "QScrollArea#VecLibInspectorScroll { border-left: 1px solid #E2E8F0; border-top: none; border-right: none; border-bottom: none; }"
            "QLabel#VecLibTitle { color: #18181B; font-size: 13px; font-weight: 700; }"
            "QLabel#VecLibBadge { background-color: rgba(217, 119, 36, 0.14); color: #D97724; "
            "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; font-size: 10px; font-weight: 700; }"
            "QLabel#VecLibMuted { color: #64748B; font-size: 11px; }"
            "QLabel#VecLibValue { color: #18181B; font-size: 11px; font-weight: 700; }"
            "QLabel#VecLibPreviewBox { background-color: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 6px; }"
            "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #CBD5E1; border-radius: 6px; "
            "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
            "  background-color: #FAFAFA; color: #18181B; }"
            "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
            "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #18181B; padding-left: 6px; }"
            "QListWidget#VecLibCatList { background-color: transparent; border: none; outline: none; }"
            "QListWidget#VecLibCatList::item { color: #64748B; border-radius: 5px; padding: 6px 9px; margin-bottom: 2px; font-size: 11px; font-weight: 600; }"
            "QListWidget#VecLibCatList::item:hover { background-color: #EEEEEE; color: #18181B; }"
            "QListWidget#VecLibCatList::item:selected { background-color: rgba(217, 119, 36, 0.14); color: #D97724; border: 1px solid rgba(217, 119, 36, 0.35); }"
            "QListWidget#VecLibGrid { background-color: #E2E8F0; border: none; padding: 10px; outline: none; }"
            "QListWidget#VecLibGrid::item { background-color: #FAFAFA; border: 1px solid #CBD5E1; border-radius: 6px; "
            "  color: #18181B; padding: 6px; margin: 5px; font-size: 11px; font-weight: 600; }"
            "QListWidget#VecLibGrid::item:hover { border-color: #64748B; background-color: #FFFFFF; }"
            "QListWidget#VecLibGrid::item:selected { border: 2px solid #D97724; background-color: #FFFFFF; color: #18181B; }"
            "QLineEdit, QComboBox { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; border-radius: 5px; padding: 5px 8px; font-size: 11px; }"
            "QLineEdit:hover, QComboBox:hover { border-color: #64748B; }"
            "QLineEdit:focus, QComboBox:focus { border: 1px solid #D97724; }"
            "QLineEdit:disabled, QComboBox:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QComboBox QAbstractItemView { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; selection-background-color: #EEEEEE; }"
            "QFrame#VecLibSegGroup { background-color: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 5px; }"
            "QPushButton#VecLibSegBtn { background-color: transparent; border: none; color: #64748B; border-radius: 4px; padding: 5px 6px; font-size: 11px; font-weight: 600; }"
            "QPushButton#VecLibSegBtn:hover:!checked { background-color: #EEEEEE; color: #18181B; }"
            "QPushButton#VecLibSegBtn:checked { background-color: #D97724; color: #FFFFFF; }"
            "QPushButton#VecLibSegBtn:disabled { color: #94A3B8; }"
            "QPushButton { background-color: #F1F2F4; color: #18181B; border: 1px solid #CBD5E1; border-radius: 5px; padding: 6px 11px; font-size: 11px; font-weight: 600; }"
            "QPushButton:hover { background-color: #EEEEEE; border-color: #D97724; }"
            "QPushButton:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QPushButton#VecLibPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
            "QPushButton#VecLibPrimary:hover { background-color: #E58430; border-color: #E58430; }"
            "QPushButton#VecLibPrimary:disabled { background-color: #E2E8F0; color: #94A3B8; border-color: #CBD5E1; }"
        );
    }

    return QStringLiteral(
        "QDialog#VecLibRoot { background-color: #18181B; color: #E4E4E7; }"
        "QWidget#VecLibTitleBar, QWidget#VecLibFooter, QWidget#VecLibToolbar { background-color: #141417; }"
        "QWidget#VecLibTitleBar { border-bottom: 1px solid #27272A; }"
        "QWidget#VecLibToolbar { border-bottom: 1px solid #27272A; }"
        "QWidget#VecLibFooter { border-top: 1px solid #27272A; }"
        "QWidget#VecLibCats { background-color: #141417; border-right: 1px solid #27272A; }"
        "QWidget#VecLibInspector, QScrollArea#VecLibInspectorScroll { background-color: #141417; }"
        "QScrollArea#VecLibInspectorScroll { border-left: 1px solid #27272A; border-top: none; border-right: none; border-bottom: none; }"
        "QLabel#VecLibTitle { color: #E4E4E7; font-size: 13px; font-weight: 700; }"
        "QLabel#VecLibBadge { background-color: rgba(217, 119, 36, 0.16); color: #D97724; "
        "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; font-size: 10px; font-weight: 700; }"
        "QLabel#VecLibMuted { color: #A1A1AA; font-size: 11px; }"
        "QLabel#VecLibValue { color: #E4E4E7; font-size: 11px; font-weight: 700; }"
        "QLabel#VecLibPreviewBox { background-color: #101013; border: 1px solid #38383C; border-radius: 6px; }"
        "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #38383C; border-radius: 6px; "
        "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
        "  background-color: #18181B; color: #E4E4E7; }"
        "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
        "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #E4E4E7; padding-left: 6px; }"
        "QListWidget#VecLibCatList { background-color: transparent; border: none; outline: none; }"
        "QListWidget#VecLibCatList::item { color: #A1A1AA; border-radius: 5px; padding: 6px 9px; margin-bottom: 2px; font-size: 11px; font-weight: 600; }"
        "QListWidget#VecLibCatList::item:hover { background-color: #2A2A2E; color: #E4E4E7; }"
        "QListWidget#VecLibCatList::item:selected { background-color: rgba(217, 119, 36, 0.16); color: #D97724; border: 1px solid rgba(217, 119, 36, 0.35); }"
        "QListWidget#VecLibGrid { background-color: #0B0B0D; border: none; padding: 10px; outline: none; }"
        "QListWidget#VecLibGrid::item { background-color: #18181B; border: 1px solid #38383C; border-radius: 6px; "
        "  color: #E4E4E7; padding: 6px; margin: 5px; font-size: 11px; font-weight: 600; }"
        "QListWidget#VecLibGrid::item:hover { border-color: #A1A1AA; background-color: #222226; }"
        "QListWidget#VecLibGrid::item:selected { border: 2px solid #D97724; background-color: #222226; color: #FFFFFF; }"
        "QLineEdit, QComboBox { background-color: #101013; color: #E4E4E7; border: 1px solid #2E2E33; border-radius: 5px; padding: 5px 8px; font-size: 11px; }"
        "QLineEdit:hover, QComboBox:hover { border-color: #A1A1AA; }"
        "QLineEdit:focus, QComboBox:focus { border: 1px solid #D97724; }"
        "QLineEdit:disabled, QComboBox:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QComboBox QAbstractItemView { background-color: #18181B; color: #E4E4E7; border: 1px solid #38383C; selection-background-color: #2A2A2E; }"
        "QFrame#VecLibSegGroup { background-color: #101013; border: 1px solid #2E2E33; border-radius: 5px; }"
        "QPushButton#VecLibSegBtn { background-color: transparent; border: none; color: #A1A1AA; border-radius: 4px; padding: 5px 6px; font-size: 11px; font-weight: 600; }"
        "QPushButton#VecLibSegBtn:hover:!checked { background-color: #2A2A2E; color: #E4E4E7; }"
        "QPushButton#VecLibSegBtn:checked { background-color: #D97724; color: #FFFFFF; }"
        "QPushButton#VecLibSegBtn:disabled { color: #52525B; }"
        "QPushButton { background-color: #222226; color: #E4E4E7; border: 1px solid #38383C; border-radius: 5px; padding: 6px 11px; font-size: 11px; font-weight: 600; }"
        "QPushButton:hover { background-color: #2A2A2E; border-color: #D97724; }"
        "QPushButton:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QPushButton#VecLibPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
        "QPushButton#VecLibPrimary:hover { background-color: #E58430; border-color: #E58430; }"
        "QPushButton#VecLibPrimary:disabled { background-color: #27272A; color: #52525B; border-color: #27272A; }"
    );
}

core::BoundingBox2D layersBBox(const std::vector<core::VectorLayer>& layers) {
    core::BoundingBox2D bbox;
    for (const auto& l : layers) {
        for (const auto& p : l.polylines) {
            bbox.expandToInclude(p.boundingBox());
        }
    }
    return bbox;
}

void scaleAndPlaceLayers(
    std::vector<core::VectorLayer>& layers,
    double scaleFactor,
    bool centerInModel,
    const core::StockMaterial& stock
) {
    const core::BoundingBox2D raw = layersBBox(layers);
    if (!raw.isValid) return;

    const core::Point2D pivot = raw.minPoint;
    if (std::abs(scaleFactor - 1.0) > 1e-6) {
        for (auto& l : layers) {
            for (auto& poly : l.polylines) {
                for (auto& node : poly.nodes()) {
                    node.point.x = pivot.x + (node.point.x - pivot.x) * scaleFactor;
                    node.point.y = pivot.y + (node.point.y - pivot.y) * scaleFactor;
                    if (node.hasHandleIn) {
                        node.handleIn.x = pivot.x + (node.handleIn.x - pivot.x) * scaleFactor;
                        node.handleIn.y = pivot.y + (node.handleIn.y - pivot.y) * scaleFactor;
                    }
                    if (node.hasHandleOut) {
                        node.handleOut.x = pivot.x + (node.handleOut.x - pivot.x) * scaleFactor;
                        node.handleOut.y = pivot.y + (node.handleOut.y - pivot.y) * scaleFactor;
                    }
                }
            }
        }
    }

    const core::BoundingBox2D scaled = layersBBox(layers);
    if (!scaled.isValid) return;

    const core::Point2D vc = scaled.center();
    double dx = 0.0;
    double dy = 0.0;
    if (centerInModel) {
        const core::Point2D c = stock.physicalBounds().center();
        dx = c.x - vc.x;
        dy = c.y - vc.y;
    } else {
        // Global invariant: Origin (0,0) aligns the combined bounding-box center to (0, 0)
        dx = -vc.x;
        dy = -vc.y;
    }

    for (auto& l : layers) {
        for (auto& poly : l.polylines) {
            for (auto& node : poly.nodes()) {
                node.point.x += dx;
                node.point.y += dy;
                if (node.hasHandleIn) {
                    node.handleIn.x += dx;
                    node.handleIn.y += dy;
                }
                if (node.hasHandleOut) {
                    node.handleOut.x += dx;
                    node.handleOut.y += dy;
                }
            }
        }
    }
}

} // namespace

VectorLibraryDialog::VectorLibraryDialog(
    const core::StockMaterial& stock,
    core::Unit fallbackUnit,
    const std::vector<core::Polyline>& canvasSelection,
    bool isLightTheme,
    QWidget* parent
)
    : QDialog(parent)
    , m_stock(stock)
    , m_fallbackUnit(fallbackUnit)
    , m_canvasSelection(canvasSelection)
    , m_isLight(isLightTheme)
{
    setObjectName(QStringLiteral("VecLibRoot"));
    setWindowTitle(tr("Vector Library"));
    setModal(true);
    setMinimumSize(940, 650);
    resize(1080, 720);

    setupUi();
    updateTheme(m_isLight);
    reloadLibrary();
}

void VectorLibraryDialog::setupUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Title bar
    auto* titleBar = new QWidget(this);
    titleBar->setObjectName(QStringLiteral("VecLibTitleBar"));
    auto* titleLay = new QHBoxLayout(titleBar);
    titleLay->setContentsMargins(16, 10, 16, 10);
    auto* lblTitle = new QLabel(tr("Vector Library"), titleBar);
    lblTitle->setObjectName(QStringLiteral("VecLibTitle"));
    auto* badge = new QLabel(tr("2D ASSETS"), titleBar);
    badge->setObjectName(QStringLiteral("VecLibBadge"));
    auto* sub = new QLabel(tr("Built-in Ornamental Vectors + User Library (.degvec, .svg, .dxf)"), titleBar);
    sub->setObjectName(QStringLiteral("VecLibMuted"));
    titleLay->addWidget(lblTitle);
    titleLay->addWidget(badge);
    titleLay->addStretch(1);
    titleLay->addWidget(sub);
    root->addWidget(titleBar);

    // 3-column body
    auto* body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);

    // Left: Categories
    auto* catPanel = new QWidget(this);
    catPanel->setObjectName(QStringLiteral("VecLibCats"));
    catPanel->setFixedWidth(220);
    auto* catLay = new QVBoxLayout(catPanel);
    catLay->setContentsMargins(10, 12, 10, 12);
    catLay->setSpacing(8);

    auto* catHead = new QLabel(tr("CATEGORIES"), catPanel);
    catHead->setObjectName(QStringLiteral("VecLibMuted"));
    m_catList = new QListWidget(catPanel);
    m_catList->setObjectName(QStringLiteral("VecLibCatList"));
    m_btnNewFolder = new QPushButton(tr("+ New User Folder..."), catPanel);
    catLay->addWidget(catHead);
    catLay->addWidget(m_catList, 1);
    catLay->addWidget(m_btnNewFolder);
    body->addWidget(catPanel);

    // Center: Search + Grid
    auto* centerPanel = new QWidget(this);
    auto* centerLay = new QVBoxLayout(centerPanel);
    centerLay->setContentsMargins(0, 0, 0, 0);
    centerLay->setSpacing(0);

    auto* toolbar = new QWidget(centerPanel);
    toolbar->setObjectName(QStringLiteral("VecLibToolbar"));
    auto* tbLay = new QHBoxLayout(toolbar);
    tbLay->setContentsMargins(12, 8, 12, 8);
    tbLay->setSpacing(8);
    m_editSearch = new QLineEdit(toolbar);
    m_editSearch->setPlaceholderText(tr("Search vectors by name..."));
    m_comboSource = new QComboBox(toolbar);
    m_comboSource->setFixedWidth(145);
    m_comboSource->addItem(tr("All Sources"), 0);
    m_comboSource->addItem(tr("Built-in Only"), 1);
    m_comboSource->addItem(tr("User Library Only"), 2);
    tbLay->addWidget(m_editSearch, 1);
    tbLay->addWidget(m_comboSource);

    m_gridList = new QListWidget(centerPanel);
    m_gridList->setObjectName(QStringLiteral("VecLibGrid"));
    m_gridList->setViewMode(QListView::IconMode);
    m_gridList->setResizeMode(QListView::Adjust);
    m_gridList->setMovement(QListView::Static);
    m_gridList->setIconSize(QSize(112, 92));
    m_gridList->setGridSize(QSize(148, 138));
    m_gridList->setWordWrap(true);

    centerLay->addWidget(toolbar);
    centerLay->addWidget(m_gridList, 1);
    body->addWidget(centerPanel, 1);

    // Right: Inspector inside QScrollArea
    auto* inspScroll = new QScrollArea(this);
    inspScroll->setObjectName(QStringLiteral("VecLibInspectorScroll"));
    inspScroll->setWidgetResizable(true);
    inspScroll->setFrameShape(QFrame::NoFrame);
    inspScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    inspScroll->setFixedWidth(326);

    auto* inspector = new QWidget(inspScroll);
    inspector->setObjectName(QStringLiteral("VecLibInspector"));
    auto* inspLay = new QVBoxLayout(inspector);
    inspLay->setContentsMargins(12, 12, 12, 12);
    inspLay->setSpacing(10);

    m_lblInspectorPreview = new QLabel(inspector);
    m_lblInspectorPreview->setObjectName(QStringLiteral("VecLibPreviewBox"));
    m_lblInspectorPreview->setFixedHeight(152);
    m_lblInspectorPreview->setAlignment(Qt::AlignCenter);
    inspLay->addWidget(m_lblInspectorPreview);

    auto* grpInfo = new QGroupBox(tr("VECTOR DETAILS"), inspector);
    auto* infoLay = new QVBoxLayout(grpInfo);
    infoLay->setSpacing(7);

    auto* nameRow = new QHBoxLayout();
    m_lblSelName = new QLabel(tr("No Selection"), grpInfo);
    m_lblSelName->setObjectName(QStringLiteral("VecLibValue"));
    m_lblSelFmt = new QLabel(QStringLiteral("--"), grpInfo);
    m_lblSelFmt->setObjectName(QStringLiteral("VecLibBadge"));
    nameRow->addWidget(m_lblSelName, 1);
    nameRow->addWidget(m_lblSelFmt);

    auto* dimRow = new QHBoxLayout();
    auto* dimLbl = new QLabel(tr("Result Size:"), grpInfo);
    dimLbl->setObjectName(QStringLiteral("VecLibMuted"));
    m_lblSelDims = new QLabel(QStringLiteral("--"), grpInfo);
    m_lblSelDims->setObjectName(QStringLiteral("VecLibValue"));
    dimRow->addWidget(dimLbl);
    dimRow->addStretch(1);
    dimRow->addWidget(m_lblSelDims);

    auto* unitLbl = new QLabel(tr("File Unit (.svg / .dxf only)"), grpInfo);
    unitLbl->setObjectName(QStringLiteral("VecLibMuted"));
    m_comboUnit = new QComboBox(grpInfo);
    m_comboUnit->addItem(tr("Auto (Detected)"), static_cast<int>(geometry::VectorImportUnitMode::Auto));
    m_comboUnit->addItem(tr("Millimeters (mm)"), static_cast<int>(geometry::VectorImportUnitMode::Millimeters));
    m_comboUnit->addItem(tr("Inches (in x 25.4)"), static_cast<int>(geometry::VectorImportUnitMode::Inches));
    m_comboUnit->addItem(tr("Centimeters (cm x 10)"), static_cast<int>(geometry::VectorImportUnitMode::Centimeters));
    m_comboUnit->addItem(tr("Pixels (96 DPI)"), static_cast<int>(geometry::VectorImportUnitMode::Pixels96Dpi));

    auto* scaleRow = new QHBoxLayout();
    scaleRow->setSpacing(6);
    m_btnOrigScale = new QPushButton(tr("Original 1:1"), grpInfo);
    m_btnFitModel = new QPushButton(tr("Fit to Model"), grpInfo);
    scaleRow->addWidget(m_btnOrigScale, 1);
    scaleRow->addWidget(m_btnFitModel, 1);

    infoLay->addLayout(nameRow);
    infoLay->addLayout(dimRow);
    infoLay->addWidget(unitLbl);
    infoLay->addWidget(m_comboUnit);
    infoLay->addLayout(scaleRow);
    inspLay->addWidget(grpInfo);

    auto* grpInsert = new QGroupBox(tr("INSERTION"), inspector);
    auto* insLay = new QVBoxLayout(grpInsert);
    insLay->setSpacing(6);

    auto* placeFrame = new QFrame(grpInsert);
    placeFrame->setObjectName(QStringLiteral("VecLibSegGroup"));
    auto* placeLay = new QHBoxLayout(placeFrame);
    placeLay->setContentsMargins(2, 2, 2, 2);
    placeLay->setSpacing(3);
    m_grpPlace = new QButtonGroup(this);
    m_btnCenterModel = new QPushButton(tr("Center in Model"), placeFrame);
    m_btnOrigin = new QPushButton(tr("At Origin (0,0)"), placeFrame);
    for (auto* b : {m_btnCenterModel, m_btnOrigin}) {
        b->setObjectName(QStringLiteral("VecLibSegBtn"));
        b->setCheckable(true);
        placeLay->addWidget(b, 1);
    }
    m_grpPlace->addButton(m_btnCenterModel, 0);
    m_grpPlace->addButton(m_btnOrigin, 1);
    m_btnCenterModel->setChecked(true);

    auto* layerFrame = new QFrame(grpInsert);
    layerFrame->setObjectName(QStringLiteral("VecLibSegGroup"));
    auto* layerLay = new QHBoxLayout(layerFrame);
    layerLay->setContentsMargins(2, 2, 2, 2);
    layerLay->setSpacing(3);
    m_grpTargetLayer = new QButtonGroup(this);
    m_btnActiveLayer = new QPushButton(tr("Active Layer"), layerFrame);
    m_btnNewLayer = new QPushButton(tr("New Layer"), layerFrame);
    for (auto* b : {m_btnActiveLayer, m_btnNewLayer}) {
        b->setObjectName(QStringLiteral("VecLibSegBtn"));
        b->setCheckable(true);
        layerLay->addWidget(b, 1);
    }
    m_grpTargetLayer->addButton(m_btnActiveLayer, 0);
    m_grpTargetLayer->addButton(m_btnNewLayer, 1);
    m_btnActiveLayer->setChecked(true);

    insLay->addWidget(placeFrame);
    insLay->addWidget(layerFrame);
    inspLay->addWidget(grpInsert);

    auto* grpUser = new QGroupBox(tr("USER LIBRARY"), inspector);
    auto* userLay = new QVBoxLayout(grpUser);
    userLay->setSpacing(6);
    m_btnSaveSelection = new QPushButton(tr("Save Selection to Library..."), grpUser);
    m_btnSaveSelection->setEnabled(!m_canvasSelection.empty());
    auto* manageRow = new QHBoxLayout();
    manageRow->setSpacing(6);
    m_btnRename = new QPushButton(tr("Rename"), grpUser);
    m_btnDelete = new QPushButton(tr("Delete"), grpUser);
    manageRow->addWidget(m_btnRename, 1);
    manageRow->addWidget(m_btnDelete, 1);
    userLay->addWidget(m_btnSaveSelection);
    userLay->addLayout(manageRow);
    inspLay->addWidget(grpUser);
    inspLay->addStretch(1);

    inspScroll->setWidget(inspector);
    body->addWidget(inspScroll);
    root->addLayout(body, 1);

    // Footer
    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("VecLibFooter"));
    auto* footLay = new QHBoxLayout(footer);
    footLay->setContentsMargins(16, 10, 16, 10);
    auto* pathLbl = new QLabel(
        tr("User folder: %1").arg(core::AssetLibrary::userVectorLibraryDir()),
        footer
    );
    pathLbl->setObjectName(QStringLiteral("VecLibMuted"));
    m_btnClose = new QPushButton(tr("Close"), footer);
    m_btnInsert = new QPushButton(tr("Insert into Drawing"), footer);
    m_btnInsert->setObjectName(QStringLiteral("VecLibPrimary"));
    m_btnInsert->setDefault(true);

    footLay->addWidget(pathLbl, 1);
    footLay->addWidget(m_btnClose);
    footLay->addWidget(m_btnInsert);
    root->addWidget(footer);

    connect(m_catList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* cur, QListWidgetItem*) {
        onCategoryChanged(cur);
    });
    connect(m_editSearch, &QLineEdit::textChanged, this, &VectorLibraryDialog::onFilterChanged);
    connect(m_comboSource, &QComboBox::currentIndexChanged, this, &VectorLibraryDialog::onFilterChanged);
    connect(m_gridList, &QListWidget::currentItemChanged, this, [this](QListWidgetItem*, QListWidgetItem*) {
        onGridSelectionChanged();
    });
    connect(m_gridList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem*) {
        onInsertClicked();
    });
    connect(m_comboUnit, &QComboBox::currentIndexChanged, this, &VectorLibraryDialog::onUnitChanged);
    connect(m_btnOrigScale, &QPushButton::clicked, this, &VectorLibraryDialog::onResetOriginalScale);
    connect(m_btnFitModel, &QPushButton::clicked, this, &VectorLibraryDialog::onFitToModel);
    connect(m_btnNewFolder, &QPushButton::clicked, this, &VectorLibraryDialog::onNewFolderClicked);
    connect(m_btnSaveSelection, &QPushButton::clicked, this, &VectorLibraryDialog::onSaveSelectionClicked);
    connect(m_btnRename, &QPushButton::clicked, this, &VectorLibraryDialog::onRenameClicked);
    connect(m_btnDelete, &QPushButton::clicked, this, &VectorLibraryDialog::onDeleteClicked);
    connect(m_btnClose, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_btnInsert, &QPushButton::clicked, this, &VectorLibraryDialog::onInsertClicked);
}

void VectorLibraryDialog::updateTheme(bool isLight) {
    m_isLight = isLight;
    setStyleSheet(vectorLibraryStyleSheet(isLight));
    rebuildGrid(currentItem() ? currentItem()->filePath : QString());
    updateInspector();
}

void VectorLibraryDialog::reloadLibrary(const QString& selectFilePath) {
    m_allItems = core::AssetLibrary::scanVectorLibrary();
    rebuildCategories();
    rebuildGrid(selectFilePath);
}

void VectorLibraryDialog::rebuildCategories() {
    const QString prevCat = m_catList->currentItem()
        ? m_catList->currentItem()->data(Qt::UserRole).toString()
        : QString();

    m_catList->blockSignals(true);
    m_catList->clear();

    auto* allItem = new QListWidgetItem(
        tr("All Vectors (%1)").arg(m_allItems.size()),
        m_catList
    );
    allItem->setData(Qt::UserRole, QString());

    const QStringList cats = core::AssetLibrary::listVectorCategories();
    for (const QString& c : cats) {
        int count = 0;
        for (const auto& it : m_allItems) {
            if (it.category.compare(c, Qt::CaseInsensitive) == 0) count++;
        }
        auto* ci = new QListWidgetItem(QStringLiteral("%1 (%2)").arg(translatedLibraryCategory(c)).arg(count), m_catList);
        ci->setData(Qt::UserRole, c);
    }

    int targetRow = 0;
    if (!prevCat.isEmpty()) {
        for (int i = 0; i < m_catList->count(); ++i) {
            if (m_catList->item(i)->data(Qt::UserRole).toString().compare(prevCat, Qt::CaseInsensitive) == 0) {
                targetRow = i;
                break;
            }
        }
    }
    m_catList->setCurrentRow(targetRow);
    m_catList->blockSignals(false);
}

void VectorLibraryDialog::rebuildGrid(const QString& selectFilePath) {
    const QString selectedCat = m_catList->currentItem()
        ? m_catList->currentItem()->data(Qt::UserRole).toString()
        : QString();
    const QString query = m_editSearch->text().trimmed();
    const int srcFilter = m_comboSource->currentData().toInt();
    const QColor strokeCol = m_isLight ? QColor(QStringLiteral("#18181B")) : QColor(QStringLiteral("#E4E4E7"));

    m_gridList->blockSignals(true);
    m_gridList->clear();

    int selectRow = -1;
    for (size_t i = 0; i < m_allItems.size(); ++i) {
        const auto& item = m_allItems[i];
        if (!selectedCat.isEmpty() && item.category.compare(selectedCat, Qt::CaseInsensitive) != 0) {
            continue;
        }
        if (srcFilter == 1 && !item.isBuiltIn) continue;
        if (srcFilter == 2 && item.isBuiltIn) continue;
        if (!query.isEmpty() && !item.name.contains(query, Qt::CaseInsensitive)) {
            continue;
        }

        std::vector<core::VectorLayer> thumbLayers;
        core::AssetLibrary::loadVectorItem(
            item,
            geometry::VectorImportUnitMode::Auto,
            m_fallbackUnit,
            thumbLayers
        );

        const QPixmap thumb = core::AssetLibrary::renderVectorThumbnail(
            thumbLayers,
            QSize(112, 92),
            strokeCol
        );

        const QString label = QStringLiteral("%1\n%2 x %3 mm")
            .arg(item.name)
            .arg(item.widthMm, 0, 'f', 1)
            .arg(item.heightMm, 0, 'f', 1);

        auto* gi = new QListWidgetItem(QIcon(thumb), label, m_gridList);
        gi->setData(Qt::UserRole, static_cast<int>(i));
        gi->setToolTip(tr("%1 (%2)\n%3").arg(item.name, item.format, item.category));

        if (!selectFilePath.isEmpty() && item.filePath == selectFilePath) {
            selectRow = m_gridList->count() - 1;
        }
    }

    if (m_gridList->count() > 0) {
        m_gridList->setCurrentRow(selectRow >= 0 ? selectRow : 0);
    }
    m_gridList->blockSignals(false);
    onGridSelectionChanged();
}

const core::VectorLibraryItem* VectorLibraryDialog::currentItem() const {
    auto* cur = m_gridList->currentItem();
    if (!cur) return nullptr;
    const int idx = cur->data(Qt::UserRole).toInt();
    if (idx < 0 || idx >= static_cast<int>(m_allItems.size())) return nullptr;
    return &m_allItems[static_cast<size_t>(idx)];
}

void VectorLibraryDialog::onCategoryChanged(QListWidgetItem*) {
    rebuildGrid();
}

void VectorLibraryDialog::onFilterChanged() {
    rebuildGrid(currentItem() ? currentItem()->filePath : QString());
}

void VectorLibraryDialog::onGridSelectionChanged() {
    m_fitScaleMultiplier = 1.0;
    updateInspector();
}

void VectorLibraryDialog::onUnitChanged() {
    m_fitScaleMultiplier = 1.0;
    updateInspector();
}

void VectorLibraryDialog::onResetOriginalScale() {
    m_fitScaleMultiplier = 1.0;
    updateInspector();
}

void VectorLibraryDialog::onFitToModel() {
    m_fitScaleMultiplier = 1.0;
    updateInspector();
    if (m_resultWidthMm > 1e-4 && m_resultHeightMm > 1e-4) {
        const double targetW = std::max(1.0, m_stock.width * 0.90);
        const double targetH = std::max(1.0, m_stock.height * 0.90);
        m_fitScaleMultiplier = std::min(targetW / m_resultWidthMm, targetH / m_resultHeightMm);
        if (m_btnCenterModel) m_btnCenterModel->setChecked(true);
        updateInspector();
    }
}

void VectorLibraryDialog::updateInspector() {
    const auto* item = currentItem();
    if (!item) {
        m_currentLayers.clear();
        m_lblInspectorPreview->setPixmap(QPixmap());
        m_lblSelName->setText(tr("No Selection"));
        m_lblSelFmt->setText(QStringLiteral("--"));
        m_lblSelDims->setText(QStringLiteral("--"));
        m_comboUnit->setEnabled(false);
        m_btnOrigScale->setEnabled(false);
        m_btnFitModel->setEnabled(false);
        m_btnRename->setEnabled(false);
        m_btnDelete->setEnabled(false);
        m_btnInsert->setEnabled(false);
        return;
    }

    const auto unitMode = static_cast<geometry::VectorImportUnitMode>(m_comboUnit->currentData().toInt());
    std::vector<core::VectorLayer> loaded;
    core::AssetLibrary::loadVectorItem(*item, unitMode, m_fallbackUnit, loaded);

    const core::BoundingBox2D raw = layersBBox(loaded);
    m_resultWidthMm = raw.isValid ? raw.width() * m_fitScaleMultiplier : 0.0;
    m_resultHeightMm = raw.isValid ? raw.height() * m_fitScaleMultiplier : 0.0;
    m_currentLayers = std::move(loaded);

    const QColor strokeCol = m_isLight ? QColor(QStringLiteral("#18181B")) : QColor(QStringLiteral("#E4E4E7"));
    m_lblInspectorPreview->setPixmap(
        core::AssetLibrary::renderVectorThumbnail(m_currentLayers, QSize(270, 140), strokeCol)
    );
    m_lblSelName->setText(item->name);
    m_lblSelFmt->setText(item->format);
    m_lblSelDims->setText(tr("%1 x %2 mm")
        .arg(m_resultWidthMm, 0, 'f', 1)
        .arg(m_resultHeightMm, 0, 'f', 1));

    const bool supportsUnits = (item->format == QStringLiteral("SVG") || item->format == QStringLiteral("DXF"));
    m_comboUnit->setEnabled(supportsUnits);
    m_btnOrigScale->setEnabled(true);
    m_btnFitModel->setEnabled(true);
    m_btnRename->setEnabled(!item->isBuiltIn);
    m_btnDelete->setEnabled(!item->isBuiltIn);
    m_btnInsert->setEnabled(!m_currentLayers.empty() && m_resultWidthMm > 1e-4);
}

void VectorLibraryDialog::onNewFolderClicked() {
    bool ok = false;
    const QString name = QInputDialog::getText(
        this,
        tr("New User Folder"),
        tr("Folder name:"),
        QLineEdit::Normal,
        QString(),
        &ok
    ).trimmed();
    if (!ok || name.isEmpty()) return;
    if (!core::AssetLibrary::createUserVectorCategory(name)) {
        QMessageBox::warning(this, tr("New User Folder"), tr("Invalid folder name."));
        return;
    }
    reloadLibrary();
}

void VectorLibraryDialog::onSaveSelectionClicked() {
    if (m_canvasSelection.empty()) return;
    bool ok = false;
    const QString name = QInputDialog::getText(
        this,
        tr("Save Selection to Vector Library"),
        tr("Vector item name:"),
        QLineEdit::Normal,
        tr("Custom Vector"),
        &ok
    ).trimmed();
    if (!ok || name.isEmpty()) return;

    QString cat = QStringLiteral("User Library");
    if (m_catList->currentItem()) {
        const QString c = m_catList->currentItem()->data(Qt::UserRole).toString();
        if (!c.isEmpty()) cat = c;
    }

    const QString savedPath = core::AssetLibrary::saveSelectionToVectorLibrary(m_canvasSelection, cat, name);
    if (savedPath.isEmpty()) {
        QMessageBox::critical(this, tr("Save to Vector Library"), tr("Failed to save selected vectors."));
        return;
    }
    reloadLibrary(savedPath);
}

void VectorLibraryDialog::onRenameClicked() {
    const auto* item = currentItem();
    if (!item || item->isBuiltIn) return;
    bool ok = false;
    const QString newName = QInputDialog::getText(
        this,
        tr("Rename Library Vector"),
        tr("New name:"),
        QLineEdit::Normal,
        item->name,
        &ok
    ).trimmed();
    if (!ok || newName.isEmpty() || newName == item->name) return;
    if (!core::AssetLibrary::renameUserVectorItem(item->filePath, newName)) {
        QMessageBox::warning(this, tr("Rename"), tr("Could not rename item (name may already exist)."));
        return;
    }
    reloadLibrary();
}

void VectorLibraryDialog::onDeleteClicked() {
    const auto* item = currentItem();
    if (!item || item->isBuiltIn) return;
    const auto res = QMessageBox::question(
        this,
        tr("Delete Library Vector"),
        tr("Permanently delete '%1' from your User Library?").arg(item->name),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );
    if (res != QMessageBox::Yes) return;
    core::AssetLibrary::deleteUserVectorItem(item->filePath);
    reloadLibrary();
}

void VectorLibraryDialog::onInsertClicked() {
    if (!m_btnInsert->isEnabled()) return;
    accept();
}

bool VectorLibraryDialog::insertIntoNewLayer() const noexcept {
    return m_btnNewLayer && m_btnNewLayer->isChecked();
}

QString VectorLibraryDialog::selectedItemName() const {
    const auto* item = currentItem();
    return item ? item->name : tr("Library Vector");
}

std::vector<core::VectorLayer> VectorLibraryDialog::layersToInsert() const {
    std::vector<core::VectorLayer> out = m_currentLayers;
    const bool center = !m_btnOrigin || !m_btnOrigin->isChecked();
    scaleAndPlaceLayers(out, m_fitScaleMultiplier, center, m_stock);
    return out;
}

} // namespace degmill::ui
