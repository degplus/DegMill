// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ui/VectorImportDialog.hpp"
#include "core/AssetLibrary.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFileInfo>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace degmill::ui {

namespace {

QString vectorImportStyleSheet(bool isLight) {
    if (isLight) {
        return QStringLiteral(
            "QDialog#VecImportRoot { background-color: #FFFFFF; color: #18181B; }"
            "QWidget#VecImportTitleBar, QWidget#VecImportFooter { background-color: #F8FAFC; }"
            "QWidget#VecImportTitleBar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#VecImportFooter { border-top: 1px solid #E2E8F0; }"
            "QWidget#VecImportSidebar, QScrollArea#VecImportSidebarScroll, QWidget#VecImportSidebarScroll > QWidget > QWidget { background-color: #F8FAFC; }"
            "QScrollArea#VecImportSidebarScroll { border-left: 1px solid #E2E8F0; border-top: none; border-right: none; border-bottom: none; }"
            "QWidget#VecImportStage { background-color: #E2E8F0; }"
            "QWidget#VecImportHud { background-color: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 6px; }"
            "QLabel#VecImportTitle { color: #18181B; font-size: 13px; font-weight: 700; }"
            "QLabel#VecImportBadge { background-color: rgba(217, 119, 36, 0.14); color: #D97724; "
            "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; font-size: 10px; font-weight: 700; }"
            "QLabel#VecImportDetected { background-color: rgba(16, 185, 129, 0.12); color: #059669; "
            "  border-radius: 4px; padding: 3px 8px; font-size: 10px; font-weight: 700; }"
            "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #CBD5E1; border-radius: 6px; "
            "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
            "  background-color: #FAFAFA; color: #18181B; }"
            "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
            "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #18181B; padding-left: 6px; }"
            "QLabel { color: #18181B; font-size: 11px; }"
            "QLabel#VecImportMuted { color: #64748B; font-size: 11px; }"
            "QLabel#VecImportValue { color: #18181B; font-size: 11px; font-weight: 700; }"
            "QLabel#VecImportIgnored { color: #0284C7; font-size: 11px; font-weight: 600; }"
            "QLabel#VecImportNote { color: #64748B; background-color: #FFFFFF; border: 1px solid #E2E8F0; "
            "  border-radius: 5px; padding: 6px 8px; font-size: 10.5px; }"
            "QComboBox { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; border-radius: 5px; padding: 5px 8px; font-size: 11px; }"
            "QComboBox:hover { border-color: #64748B; }"
            "QComboBox:focus { border: 1px solid #D97724; }"
            "QComboBox:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QComboBox QAbstractItemView { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; "
            "  selection-background-color: #EEEEEE; selection-color: #18181B; }"
            "QFrame#VecSegGroup { background-color: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 5px; }"
            "QPushButton#VecSegBtn { background-color: transparent; border: none; color: #64748B; border-radius: 4px; padding: 5px 6px; font-size: 11px; font-weight: 600; }"
            "QPushButton#VecSegBtn:hover:!checked { background-color: #EEEEEE; color: #18181B; }"
            "QPushButton#VecSegBtn:checked { background-color: #D97724; color: #FFFFFF; }"
            "QPushButton#VecSegBtn:disabled { color: #94A3B8; background-color: transparent; }"
            "QCheckBox { color: #18181B; font-size: 11px; font-weight: 600; spacing: 7px; }"
            "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #94A3B8; border-radius: 3px; background-color: #FFFFFF; }"
            "QCheckBox::indicator:checked { background-color: #D97724; border-color: #D97724; image: url(:/icons/icons/common/check.svg); }"
            "QPushButton { background-color: #F1F2F4; color: #18181B; border: 1px solid #CBD5E1; border-radius: 5px; padding: 6px 12px; font-size: 11px; font-weight: 600; }"
            "QPushButton:hover { background-color: #EEEEEE; border-color: #D97724; }"
            "QPushButton:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QPushButton#VecBtnPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
            "QPushButton#VecBtnPrimary:hover { background-color: #E58430; border-color: #E58430; }"
            "QPushButton#VecBtnPrimary:disabled { background-color: #E2E8F0; color: #94A3B8; border-color: #CBD5E1; }"
        );
    }

    return QStringLiteral(
        "QDialog#VecImportRoot { background-color: #18181B; color: #E4E4E7; }"
        "QWidget#VecImportTitleBar, QWidget#VecImportFooter { background-color: #141417; }"
        "QWidget#VecImportTitleBar { border-bottom: 1px solid #27272A; }"
        "QWidget#VecImportFooter { border-top: 1px solid #27272A; }"
        "QWidget#VecImportSidebar, QScrollArea#VecImportSidebarScroll, QWidget#VecImportSidebarScroll > QWidget > QWidget { background-color: #141417; }"
        "QScrollArea#VecImportSidebarScroll { border-left: 1px solid #27272A; border-top: none; border-right: none; border-bottom: none; }"
        "QWidget#VecImportStage { background-color: #0B0B0D; }"
        "QWidget#VecImportHud { background-color: #18181B; border: 1px solid #38383C; border-radius: 6px; }"
        "QLabel#VecImportTitle { color: #E4E4E7; font-size: 13px; font-weight: 700; }"
        "QLabel#VecImportBadge { background-color: rgba(217, 119, 36, 0.16); color: #D97724; "
        "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; font-size: 10px; font-weight: 700; }"
        "QLabel#VecImportDetected { background-color: rgba(16, 185, 129, 0.14); color: #34D399; "
        "  border-radius: 4px; padding: 3px 8px; font-size: 10px; font-weight: 700; }"
        "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #38383C; border-radius: 6px; "
        "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
        "  background-color: #18181B; color: #E4E4E7; }"
        "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
        "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #E4E4E7; padding-left: 6px; }"
        "QLabel { color: #E4E4E7; font-size: 11px; }"
        "QLabel#VecImportMuted { color: #A1A1AA; font-size: 11px; }"
        "QLabel#VecImportValue { color: #E4E4E7; font-size: 11px; font-weight: 700; }"
        "QLabel#VecImportIgnored { color: #38BDF8; font-size: 11px; font-weight: 600; }"
        "QLabel#VecImportNote { color: #A1A1AA; background-color: #101013; border: 1px solid #27272A; "
        "  border-radius: 5px; padding: 6px 8px; font-size: 10.5px; }"
        "QComboBox { background-color: #101013; color: #E4E4E7; border: 1px solid #2E2E33; border-radius: 5px; padding: 5px 8px; font-size: 11px; }"
        "QComboBox:hover { border-color: #A1A1AA; }"
        "QComboBox:focus { border: 1px solid #D97724; }"
        "QComboBox:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QComboBox QAbstractItemView { background-color: #18181B; color: #E4E4E7; border: 1px solid #38383C; "
        "  selection-background-color: #2A2A2E; selection-color: #FFFFFF; }"
        "QFrame#VecSegGroup { background-color: #101013; border: 1px solid #2E2E33; border-radius: 5px; }"
        "QPushButton#VecSegBtn { background-color: transparent; border: none; color: #A1A1AA; border-radius: 4px; padding: 5px 6px; font-size: 11px; font-weight: 600; }"
        "QPushButton#VecSegBtn:hover:!checked { background-color: #2A2A2E; color: #E4E4E7; }"
        "QPushButton#VecSegBtn:checked { background-color: #D97724; color: #FFFFFF; }"
        "QPushButton#VecSegBtn:disabled { color: #52525B; background-color: transparent; }"
        "QCheckBox { color: #E4E4E7; font-size: 11px; font-weight: 600; spacing: 7px; }"
        "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #52525B; border-radius: 3px; background-color: #141416; }"
        "QCheckBox::indicator:checked { background-color: #D97724; border-color: #D97724; image: url(:/icons/icons/common/check.svg); }"
        "QPushButton { background-color: #222226; color: #E4E4E7; border: 1px solid #38383C; border-radius: 5px; padding: 6px 12px; font-size: 11px; font-weight: 600; }"
        "QPushButton:hover { background-color: #2A2A2E; border-color: #D97724; }"
        "QPushButton:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QPushButton#VecBtnPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
        "QPushButton#VecBtnPrimary:hover { background-color: #E58430; border-color: #E58430; }"
        "QPushButton#VecBtnPrimary:disabled { background-color: #27272A; color: #52525B; border-color: #27272A; }"
    );
}

void translateLayers(std::vector<core::VectorLayer>& layers, double dx, double dy) {
    if (std::abs(dx) < 1e-9 && std::abs(dy) < 1e-9) return;
    for (auto& layer : layers) {
        for (auto& poly : layer.polylines) {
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

core::BoundingBox2D computeLayersBBox(const std::vector<core::VectorLayer>& layers) {
    core::BoundingBox2D bbox;
    for (const auto& l : layers) {
        for (const auto& p : l.polylines) {
            bbox.expandToInclude(p.boundingBox());
        }
    }
    return bbox;
}

} // namespace

class VectorImportPreviewWidget : public QWidget {
public:
    explicit VectorImportPreviewWidget(QWidget* parent = nullptr)
        : QWidget(parent) {
        setMinimumSize(420, 380);
    }

    void setData(
        std::vector<core::VectorLayer> layers,
        const QRectF& stockRectMm,
        bool drawStock,
        bool isLight
    ) {
        m_layers = std::move(layers);
        m_stockRectMm = stockRectMm;
        m_drawStock = drawStock;
        m_isLight = isLight;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QColor bg = m_isLight ? QColor(QStringLiteral("#E2E8F0")) : QColor(QStringLiteral("#0B0B0D"));
        const QColor gridCol = m_isLight ? QColor(15, 23, 42, 16) : QColor(255, 255, 255, 12);
        const QColor strokeCol = m_isLight ? QColor(QStringLiteral("#18181B")) : QColor(QStringLiteral("#E4E4E7"));
        const QColor stockCol = QColor(217, 119, 36, 190);

        p.fillRect(rect(), bg);
        p.setPen(QPen(gridCol, 1.0));
        for (int x = 0; x < width(); x += 24) p.drawLine(x, 0, x, height());
        for (int y = 0; y < height(); y += 24) p.drawLine(0, y, width(), y);

        const QPixmap pix = core::AssetLibrary::renderVectorThumbnail(
            m_layers,
            size(),
            strokeCol,
            Qt::transparent,
            m_drawStock ? m_stockRectMm : QRectF(),
            stockCol
        );
        p.drawPixmap(0, 0, pix);
    }

private:
    std::vector<core::VectorLayer> m_layers;
    QRectF m_stockRectMm;
    bool m_drawStock{true};
    bool m_isLight{false};
};

VectorImportDialog::VectorImportDialog(
    const QString& filePath,
    const core::StockMaterial& stock,
    core::Unit fallbackUnit,
    bool isLightTheme,
    bool hasOpenModel,
    QWidget* parent
)
    : QDialog(parent)
    , m_filePath(filePath)
    , m_stock(stock)
    , m_fallbackUnit(fallbackUnit)
    , m_isLight(isLightTheme)
    , m_hasOpenModel(hasOpenModel)
{
    setObjectName(QStringLiteral("VecImportRoot"));
    setWindowTitle(tr("Import Vectors"));
    setModal(true);
    setMinimumSize(860, 640);
    resize(980, 700);

    m_meta = geometry::CadFileIO::inspectVectorFile(filePath.toStdString(), fallbackUnit);
    setupUi();
    updateTheme(m_isLight);
    reloadVectorPreview();
}

void VectorImportDialog::setupUi() {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Title Bar
    auto* titleBar = new QWidget(this);
    titleBar->setObjectName(QStringLiteral("VecImportTitleBar"));
    auto* titleLay = new QHBoxLayout(titleBar);
    titleLay->setContentsMargins(16, 10, 16, 10);

    m_lblTitle = new QLabel(
        tr("Import Vectors — %1").arg(QFileInfo(m_filePath).fileName()),
        titleBar
    );
    m_lblTitle->setObjectName(QStringLiteral("VecImportTitle"));
    auto* liveBadge = new QLabel(tr("LIVE PREVIEW"), titleBar);
    liveBadge->setObjectName(QStringLiteral("VecImportBadge"));
    m_lblDetectedBadge = new QLabel(
        tr("Detected: %1").arg(QString::fromStdString(m_meta.detectedUnitLabel)),
        titleBar
    );
    m_lblDetectedBadge->setObjectName(QStringLiteral("VecImportDetected"));

    titleLay->addWidget(m_lblTitle);
    titleLay->addWidget(liveBadge);
    titleLay->addStretch(1);
    titleLay->addWidget(m_lblDetectedBadge);
    rootLayout->addWidget(titleBar);

    // Main Split
    auto* mainRow = new QHBoxLayout();
    mainRow->setContentsMargins(0, 0, 0, 0);
    mainRow->setSpacing(0);

    auto* stage = new QWidget(this);
    stage->setObjectName(QStringLiteral("VecImportStage"));
    auto* stageLay = new QVBoxLayout(stage);
    stageLay->setContentsMargins(16, 16, 16, 16);
    stageLay->setSpacing(10);

    m_previewWidget = new VectorImportPreviewWidget(stage);
    stageLay->addWidget(m_previewWidget, 1);

    auto* hud = new QWidget(stage);
    hud->setObjectName(QStringLiteral("VecImportHud"));
    auto* hudLay = new QHBoxLayout(hud);
    hudLay->setContentsMargins(12, 8, 12, 8);
    m_lblHudCounts = new QLabel(hud);
    m_lblHudIgnored = new QLabel(hud);
    m_lblHudIgnored->setObjectName(QStringLiteral("VecImportIgnored"));
    m_lblHudSize = new QLabel(hud);
    m_lblHudSize->setObjectName(QStringLiteral("VecImportBadge"));
    hudLay->addWidget(m_lblHudCounts);
    hudLay->addStretch(1);
    hudLay->addWidget(m_lblHudIgnored);
    hudLay->addStretch(1);
    hudLay->addWidget(m_lblHudSize);
    stageLay->addWidget(hud);

    mainRow->addWidget(stage, 1);

    // Right Sidebar inside QScrollArea so labels/controls never squish
    auto* sideScroll = new QScrollArea(this);
    sideScroll->setObjectName(QStringLiteral("VecImportSidebarScroll"));
    sideScroll->setWidgetResizable(true);
    sideScroll->setFrameShape(QFrame::NoFrame);
    sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sideScroll->setFixedWidth(372);

    auto* sidebar = new QWidget(sideScroll);
    sidebar->setObjectName(QStringLiteral("VecImportSidebar"));
    auto* sideLay = new QVBoxLayout(sidebar);
    sideLay->setContentsMargins(12, 12, 12, 12);
    sideLay->setSpacing(10);

    // Card 1: UNIT & PHYSICAL SIZE
    auto* grpUnit = new QGroupBox(tr("UNIT & PHYSICAL SIZE"), sidebar);
    auto* unitLay = new QVBoxLayout(grpUnit);
    unitLay->setSpacing(8);

    auto* unitLbl = new QLabel(tr("Import Unit"), grpUnit);
    unitLbl->setObjectName(QStringLiteral("VecImportMuted"));
    m_comboUnit = new QComboBox(grpUnit);
    if (m_meta.isSvg) {
        m_comboUnit->addItem(
            tr("Auto — Document Size (%1)").arg(QString::fromStdString(m_meta.detectedUnitLabel)),
            static_cast<int>(geometry::VectorImportUnitMode::Auto)
        );
        m_comboUnit->addItem(tr("Raw ViewBox Units as mm (1 unit = 1 mm)"), static_cast<int>(geometry::VectorImportUnitMode::Millimeters));
        m_comboUnit->addItem(tr("Raw ViewBox Units as Inches (x 25.4)"), static_cast<int>(geometry::VectorImportUnitMode::Inches));
        m_comboUnit->addItem(tr("Raw ViewBox Units as cm (x 10)"), static_cast<int>(geometry::VectorImportUnitMode::Centimeters));
    } else {
        m_comboUnit->addItem(
            tr("Auto (%1)").arg(QString::fromStdString(m_meta.detectedUnitLabel)),
            static_cast<int>(geometry::VectorImportUnitMode::Auto)
        );
        m_comboUnit->addItem(tr("Millimeters (mm)"), static_cast<int>(geometry::VectorImportUnitMode::Millimeters));
        m_comboUnit->addItem(tr("Inches (in x 25.4)"), static_cast<int>(geometry::VectorImportUnitMode::Inches));
        m_comboUnit->addItem(tr("Centimeters (cm x 10)"), static_cast<int>(geometry::VectorImportUnitMode::Centimeters));
    }
    m_comboUnit->addItem(tr("Pixels (96 DPI)"), static_cast<int>(geometry::VectorImportUnitMode::Pixels96Dpi));
    m_comboUnit->addItem(tr("Pixels (72 DPI)"), static_cast<int>(geometry::VectorImportUnitMode::Pixels72Dpi));
    m_comboUnit->setMinimumHeight(28);

    auto* wRow = new QHBoxLayout();
    auto* wLbl = new QLabel(tr("Width:"), grpUnit);
    wLbl->setObjectName(QStringLiteral("VecImportMuted"));
    m_lblWidthVal = new QLabel(tr("0.00 mm"), grpUnit);
    m_lblWidthVal->setObjectName(QStringLiteral("VecImportValue"));
    wRow->addWidget(wLbl);
    wRow->addStretch(1);
    wRow->addWidget(m_lblWidthVal);

    auto* hRow = new QHBoxLayout();
    auto* hLbl = new QLabel(tr("Height:"), grpUnit);
    hLbl->setObjectName(QStringLiteral("VecImportMuted"));
    m_lblHeightVal = new QLabel(tr("0.00 mm"), grpUnit);
    m_lblHeightVal->setObjectName(QStringLiteral("VecImportValue"));
    hRow->addWidget(hLbl);
    hRow->addStretch(1);
    hRow->addWidget(m_lblHeightVal);

    auto* scalePillRow = new QHBoxLayout();
    auto* scaleLbl = new QLabel(tr("Scale Mode:"), grpUnit);
    scaleLbl->setObjectName(QStringLiteral("VecImportMuted"));
    m_lblScalePill = new QLabel(tr("1:1 ORIGINAL"), grpUnit);
    m_lblScalePill->setObjectName(QStringLiteral("VecImportBadge"));
    scalePillRow->addWidget(scaleLbl);
    scalePillRow->addStretch(1);
    scalePillRow->addWidget(m_lblScalePill);

    auto* scaleBtnRow = new QHBoxLayout();
    scaleBtnRow->setSpacing(6);
    m_btnOrigScale = new QPushButton(tr("Reset 1:1 Original"), grpUnit);
    m_btnFitModel = new QPushButton(tr("Fit to Model"), grpUnit);
    m_btnFitModel->setEnabled(m_hasOpenModel);
    scaleBtnRow->addWidget(m_btnOrigScale, 1);
    scaleBtnRow->addWidget(m_btnFitModel, 1);

    unitLay->addWidget(unitLbl);
    unitLay->addWidget(m_comboUnit);
    unitLay->addLayout(wRow);
    unitLay->addLayout(hRow);
    unitLay->addLayout(scalePillRow);
    unitLay->addLayout(scaleBtnRow);
    sideLay->addWidget(grpUnit);

    // Card 2: PLACEMENT ON MODEL
    auto* grpPlace = new QGroupBox(tr("PLACEMENT ON MODEL"), sidebar);
    auto* placeLay = new QVBoxLayout(grpPlace);
    placeLay->setSpacing(8);

    auto* segPlaceFrame = new QFrame(grpPlace);
    segPlaceFrame->setObjectName(QStringLiteral("VecSegGroup"));
    auto* segPlaceLay = new QHBoxLayout(segPlaceFrame);
    segPlaceLay->setContentsMargins(2, 2, 2, 2);
    segPlaceLay->setSpacing(3);

    m_grpPlacement = new QButtonGroup(this);
    m_btnPlaceCenter = new QPushButton(tr("Center"), segPlaceFrame);
    m_btnPlaceOrigin = new QPushButton(tr("Origin (0,0)"), segPlaceFrame);
    m_btnPlaceFile   = new QPushButton(tr("File Coords"), segPlaceFrame);
    for (auto* b : {m_btnPlaceCenter, m_btnPlaceOrigin, m_btnPlaceFile}) {
        b->setObjectName(QStringLiteral("VecSegBtn"));
        b->setCheckable(true);
        segPlaceLay->addWidget(b, 1);
    }
    m_grpPlacement->addButton(m_btnPlaceCenter, static_cast<int>(VectorImportPlacement::CenterInModel));
    m_grpPlacement->addButton(m_btnPlaceOrigin, static_cast<int>(VectorImportPlacement::AtOrigin));
    m_grpPlacement->addButton(m_btnPlaceFile, static_cast<int>(VectorImportPlacement::KeepOriginal));
    m_btnPlaceCenter->setChecked(true);

    auto* placeNote = new QLabel(
        tr("Default preserves 1:1 scale. Origin (0,0) places the combined bounding-box center at (0, 0)."),
        grpPlace
    );
    placeNote->setObjectName(QStringLiteral("VecImportNote"));
    placeNote->setWordWrap(true);

    placeLay->addWidget(segPlaceFrame);
    placeLay->addWidget(placeNote);
    sideLay->addWidget(grpPlace);

    // Card 3: LAYERS & CLEANUP
    auto* grpLayers = new QGroupBox(tr("LAYERS & CLEANUP"), sidebar);
    auto* layerLay = new QVBoxLayout(grpLayers);
    layerLay->setSpacing(8);

    auto* segLayerFrame = new QFrame(grpLayers);
    segLayerFrame->setObjectName(QStringLiteral("VecSegGroup"));
    auto* segLayerLay = new QHBoxLayout(segLayerFrame);
    segLayerLay->setContentsMargins(2, 2, 2, 2);
    segLayerLay->setSpacing(3);

    m_grpLayers = new QButtonGroup(this);
    m_btnKeepLayers = new QPushButton(tr("Keep File Layers"), segLayerFrame);
    m_btnActiveLayer = new QPushButton(tr("Active Layer"), segLayerFrame);
    for (auto* b : {m_btnKeepLayers, m_btnActiveLayer}) {
        b->setObjectName(QStringLiteral("VecSegBtn"));
        b->setCheckable(true);
        segLayerLay->addWidget(b, 1);
    }
    m_grpLayers->addButton(m_btnKeepLayers, 0);
    m_grpLayers->addButton(m_btnActiveLayer, 1);
    m_btnKeepLayers->setChecked(true);
    if (!m_hasOpenModel) {
        m_btnActiveLayer->setEnabled(false);
    }

    m_chkJoinSegments = new QCheckBox(tr("Auto-join connected segments (0.01 mm)"), grpLayers);
    m_chkJoinSegments->setChecked(true);

    layerLay->addWidget(segLayerFrame);
    layerLay->addWidget(m_chkJoinSegments);
    sideLay->addWidget(grpLayers);
    sideLay->addStretch(1);

    sideScroll->setWidget(sidebar);
    mainRow->addWidget(sideScroll);
    rootLayout->addLayout(mainRow, 1);

    // Footer
    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("VecImportFooter"));
    auto* footLay = new QHBoxLayout(footer);
    footLay->setContentsMargins(16, 10, 16, 10);

    auto* footHint = new QLabel(tr("Import preserves arcs & Bezier curves (Undoable via Ctrl+Z)"), footer);
    footHint->setObjectName(QStringLiteral("VecImportMuted"));
    m_btnCancel = new QPushButton(tr("Cancel"), footer);
    m_btnImport = new QPushButton(tr("Import Vectors"), footer);
    m_btnImport->setObjectName(QStringLiteral("VecBtnPrimary"));
    m_btnImport->setDefault(true);

    footLay->addWidget(footHint);
    footLay->addStretch(1);
    footLay->addWidget(m_btnCancel);
    footLay->addWidget(m_btnImport);
    rootLayout->addWidget(footer);

    connect(m_comboUnit, &QComboBox::currentIndexChanged, this, &VectorImportDialog::onOptionsChanged);
    connect(m_grpPlacement, &QButtonGroup::idClicked, this, &VectorImportDialog::onOptionsChanged);
    connect(m_grpLayers, &QButtonGroup::idClicked, this, &VectorImportDialog::onOptionsChanged);
    connect(m_chkJoinSegments, &QCheckBox::toggled, this, &VectorImportDialog::onOptionsChanged);
    connect(m_btnOrigScale, &QPushButton::clicked, this, &VectorImportDialog::onResetOriginalScale);
    connect(m_btnFitModel, &QPushButton::clicked, this, &VectorImportDialog::onFitToModel);
    connect(m_btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_btnImport, &QPushButton::clicked, this, &QDialog::accept);
}

void VectorImportDialog::updateTheme(bool isLight) {
    m_isLight = isLight;
    setStyleSheet(vectorImportStyleSheet(isLight));
    if (m_previewWidget) {
        const auto b = m_stock.physicalBounds();
        const QRectF stockRect(b.minPoint.x, b.minPoint.y, b.width(), b.height());
        m_previewWidget->setData(m_previewLayers, stockRect, m_hasOpenModel, m_isLight);
    }
}

geometry::VectorImportUnitMode VectorImportDialog::selectedUnitMode() const noexcept {
    if (!m_comboUnit) return geometry::VectorImportUnitMode::Auto;
    return static_cast<geometry::VectorImportUnitMode>(m_comboUnit->currentData().toInt());
}

VectorImportPlacement VectorImportDialog::placement() const noexcept {
    if (!m_grpPlacement) return VectorImportPlacement::CenterInModel;
    return static_cast<VectorImportPlacement>(m_grpPlacement->checkedId());
}

bool VectorImportDialog::keepFileLayers() const noexcept {
    return !m_btnActiveLayer || !m_btnActiveLayer->isChecked();
}

void VectorImportDialog::onOptionsChanged() {
    reloadVectorPreview();
}

void VectorImportDialog::onResetOriginalScale() {
    m_fitScaleMultiplier = 1.0;
    reloadVectorPreview();
}

void VectorImportDialog::onFitToModel() {
    if (!m_hasOpenModel) return;
    // Compute 1:1 un-fitted bounds first
    m_fitScaleMultiplier = 1.0;
    reloadVectorPreview();
    if (m_resultWidthMm > 1e-4 && m_resultHeightMm > 1e-4) {
        const double targetW = std::max(1.0, m_stock.width * 0.90);
        const double targetH = std::max(1.0, m_stock.height * 0.90);
        m_fitScaleMultiplier = std::min(targetW / m_resultWidthMm, targetH / m_resultHeightMm);
        if (m_btnPlaceCenter) m_btnPlaceCenter->setChecked(true);
        reloadVectorPreview();
    }
}

void VectorImportDialog::reloadVectorPreview() {
    geometry::CadImportOptions opts;
    opts.defaultUnit = m_fallbackUnit;
    opts.unitMode = selectedUnitMode();
    opts.scaleFactor = m_fitScaleMultiplier;
    opts.joinLinesIntoPolylines = m_chkJoinSegments ? m_chkJoinSegments->isChecked() : true;

    std::vector<core::VectorLayer> layers;
    const bool ok = m_meta.isSvg
        ? geometry::CadFileIO::importSVG(m_filePath.toStdString(), layers, opts)
        : geometry::CadFileIO::importDXF(m_filePath.toStdString(), layers, opts);

    const core::BoundingBox2D bbox = computeLayersBBox(layers);
    if (ok && bbox.isValid) {
        m_resultWidthMm = bbox.width();
        m_resultHeightMm = bbox.height();

        const VectorImportPlacement place = placement();
        if (place == VectorImportPlacement::CenterInModel) {
            const auto stockCenter = m_hasOpenModel
                ? m_stock.physicalBounds().center()
                : core::Point2D(0.0, 0.0);
            const auto vecCenter = bbox.center();
            translateLayers(layers, stockCenter.x - vecCenter.x, stockCenter.y - vecCenter.y);
        } else if (place == VectorImportPlacement::AtOrigin) {
            const auto vecCenter = bbox.center();
            translateLayers(layers, -vecCenter.x, -vecCenter.y);
        }
    } else {
        m_resultWidthMm = 0.0;
        m_resultHeightMm = 0.0;
    }

    int contours = 0;
    for (const auto& l : layers) contours += static_cast<int>(l.polylines.size());
    m_previewLayers = std::move(layers);

    m_lblWidthVal->setText(tr("%1 mm").arg(m_resultWidthMm, 0, 'f', 2));
    m_lblHeightVal->setText(tr("%1 mm").arg(m_resultHeightMm, 0, 'f', 2));
    m_lblScalePill->setText(
        std::abs(m_fitScaleMultiplier - 1.0) < 1e-4
            ? tr("1:1 ORIGINAL")
            : tr("FIT (%1x)").arg(m_fitScaleMultiplier, 0, 'f', 2)
    );
    m_lblHudCounts->setText(
        tr("Contours: %1  |  Layers: %2").arg(contours).arg(m_previewLayers.size())
    );
    if (m_meta.ignoredImageCount > 0) {
        m_lblHudIgnored->setText(
            tr("%1 embedded raster image(s) ignored").arg(m_meta.ignoredImageCount)
        );
        m_lblHudIgnored->setVisible(true);
    } else {
        m_lblHudIgnored->clear();
        m_lblHudIgnored->setVisible(false);
    }
    m_lblHudSize->setText(
        tr("Result: %1 x %2 mm").arg(m_resultWidthMm, 0, 'f', 2).arg(m_resultHeightMm, 0, 'f', 2)
    );

    if (m_btnImport) {
        m_btnImport->setEnabled(ok && contours > 0);
    }

    const auto b = m_stock.physicalBounds();
    const QRectF stockRect(b.minPoint.x, b.minPoint.y, b.width(), b.height());
    if (m_previewWidget) {
        m_previewWidget->setData(m_previewLayers, stockRect, m_hasOpenModel, m_isLight);
    }
}

std::vector<core::VectorLayer> VectorImportDialog::importedLayers() const {
    return m_previewLayers;
}

} // namespace degmill::ui
