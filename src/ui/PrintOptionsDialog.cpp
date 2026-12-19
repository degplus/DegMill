// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ui/PrintOptionsDialog.hpp"
#include "core/AppSettings.hpp"
#include "ui/ThemeIcon.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace degmill::ui {

namespace {

QString printDialogStyleSheet(bool isLight) {
    if (isLight) {
        return QStringLiteral(
            "QDialog#PrintDialogRoot { background-color: #FFFFFF; color: #18181B; }"
            "QWidget#PrintTitleBar, QWidget#PrintFooter, QWidget#PrintPreviewToolbar { background-color: #F8FAFC; }"
            "QWidget#PrintTitleBar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#PrintPreviewToolbar { border-bottom: 1px solid #E2E8F0; }"
            "QWidget#PrintFooter { border-top: 1px solid #E2E8F0; }"
            "QLabel#PrintTitle { color: #18181B; font-size: 13px; font-weight: 700; }"
            "QLabel#PrintStageBadge { background-color: rgba(217, 119, 36, 0.14); color: #D97724; "
            "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; "
            "  font-size: 10px; font-weight: 700; }"
            "QScrollArea#PrintSidebarScroll, QWidget#PrintSidebarContent { background-color: #F8FAFC; border: none; }"
            "QScrollArea#PrintSidebarScroll { border-right: 1px solid #E2E8F0; }"
            "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #CBD5E1; border-radius: 6px; "
            "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
            "  background-color: #FAFAFA; color: #18181B; }"
            "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
            "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #18181B; padding-left: 6px; }"
            "QLabel { color: #18181B; font-size: 11px; }"
            "QLabel#PrintSubLabel { color: #64748B; font-weight: 600; font-size: 11px; }"
            "QLabel:disabled { color: #94A3B8; }"
            "QLabel#PrintChip { background-color: #F1F2F4; border: 1px solid #CBD5E1; color: #18181B; "
            "  border-radius: 4px; padding: 3px 8px; font-size: 11px; font-weight: 600; }"
            "QLabel#PrintHintPill { background-color: rgba(217, 119, 36, 0.12); color: #B45309; "
            "  border: 1px solid rgba(217, 119, 36, 0.30); border-radius: 4px; padding: 5px 8px; font-size: 10px; }"
            "QLabel#PrintFooterNote { color: #64748B; font-size: 11px; }"
            "QComboBox, QLineEdit, QPlainTextEdit { background-color: #FFFFFF; color: #18181B; "
            "  border: 1px solid #CBD5E1; border-radius: 5px; padding: 4px 8px; font-size: 11px; }"
            "QComboBox:hover, QLineEdit:hover, QPlainTextEdit:hover { border-color: #64748B; }"
            "QComboBox:focus, QLineEdit:focus, QPlainTextEdit:focus { border: 1px solid #D97724; }"
            "QComboBox:disabled, QLineEdit:disabled, QPlainTextEdit:disabled { "
            "  background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QComboBox QAbstractItemView { background-color: #FFFFFF; color: #18181B; border: 1px solid #CBD5E1; "
            "  selection-background-color: #EEEEEE; selection-color: #18181B; }"
            "QCheckBox { color: #18181B; font-size: 11px; font-weight: 600; spacing: 7px; }"
            "QCheckBox:disabled { color: #94A3B8; }"
            "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #94A3B8; border-radius: 3px; background-color: #FFFFFF; }"
            "QCheckBox::indicator:hover { border-color: #D97724; }"
            "QCheckBox::indicator:checked { background-color: #D97724; border-color: #D97724; image: url(:/icons/icons/common/check.svg); }"
            "QCheckBox::indicator:disabled { background-color: #F1F5F9; border-color: #CBD5E1; }"
            "QFrame#PrintSegGroup { background-color: #FFFFFF; border: 1px solid #CBD5E1; border-radius: 5px; }"
            "QPushButton#PrintSegBtn { background-color: transparent; border: none; color: #64748B; "
            "  border-radius: 4px; padding: 4px 7px; font-size: 11px; font-weight: 600; }"
            "QPushButton#PrintSegBtn:hover:!checked { background-color: #EEEEEE; color: #18181B; }"
            "QPushButton#PrintSegBtn:checked { background-color: #D97724; color: #FFFFFF; }"
            "QPushButton#PrintSegBtn:disabled { color: #94A3B8; background-color: transparent; }"
            "QPushButton { background-color: #F1F2F4; color: #18181B; border: 1px solid #CBD5E1; "
            "  border-radius: 5px; padding: 6px 13px; font-size: 11px; font-weight: 600; }"
            "QPushButton:hover { background-color: #EEEEEE; border-color: #D97724; }"
            "QPushButton:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
            "QPushButton#PrintBtnPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
            "QPushButton#PrintBtnPrimary:hover { background-color: #E58430; border-color: #E58430; }"
            "QPushButton#PrintBtnPrimary:disabled { background-color: #E2E8F0; color: #94A3B8; border-color: #CBD5E1; }"
            "QPushButton#PrintPagerBtn { background-color: #F1F2F4; color: #18181B; border: 1px solid #CBD5E1; "
            "  border-radius: 4px; padding: 4px 9px; font-size: 11px; font-weight: 600; }"
            "QPushButton#PrintPagerBtn:hover { background-color: #EEEEEE; border-color: #D97724; }"
            "QPushButton#PrintPagerBtn:checked { background-color: #D97724; color: #FFFFFF; border-color: #D97724; }"
            "QPushButton#PrintPagerBtn:disabled { background-color: #F1F5F9; color: #94A3B8; border-color: #E2E8F0; }"
        );
    }

    return QStringLiteral(
        "QDialog#PrintDialogRoot { background-color: #18181B; color: #E4E4E7; }"
        "QWidget#PrintTitleBar, QWidget#PrintFooter, QWidget#PrintPreviewToolbar { background-color: #141417; }"
        "QWidget#PrintTitleBar { border-bottom: 1px solid #27272A; }"
        "QWidget#PrintPreviewToolbar { border-bottom: 1px solid #27272A; }"
        "QWidget#PrintFooter { border-top: 1px solid #27272A; }"
        "QLabel#PrintTitle { color: #E4E4E7; font-size: 13px; font-weight: 700; }"
        "QLabel#PrintStageBadge { background-color: rgba(217, 119, 36, 0.16); color: #D97724; "
        "  border: 1px solid rgba(217, 119, 36, 0.35); border-radius: 4px; padding: 3px 8px; "
        "  font-size: 10px; font-weight: 700; }"
        "QScrollArea#PrintSidebarScroll, QWidget#PrintSidebarContent { background-color: #141417; border: none; }"
        "QScrollArea#PrintSidebarScroll { border-right: 1px solid #27272A; }"
        "QGroupBox { font-weight: 700; font-size: 11px; border: 1px solid #38383C; border-radius: 6px; "
        "  margin-top: 6px; padding-top: 26px; padding-left: 10px; padding-right: 10px; padding-bottom: 10px; "
        "  background-color: #18181B; color: #E4E4E7; }"
        "QGroupBox::title { subcontrol-origin: padding; subcontrol-position: top left; left: 10px; top: 8px; "
        "  background-color: transparent; border: none; border-left: 3px solid #D97724; color: #E4E4E7; padding-left: 6px; }"
        "QLabel { color: #E4E4E7; font-size: 11px; }"
        "QLabel#PrintSubLabel { color: #A1A1AA; font-weight: 600; font-size: 11px; }"
        "QLabel:disabled { color: #52525B; }"
        "QLabel#PrintChip { background-color: #222226; border: 1px solid #38383C; color: #E4E4E7; "
        "  border-radius: 4px; padding: 3px 8px; font-size: 11px; font-weight: 600; }"
        "QLabel#PrintHintPill { background-color: rgba(217, 119, 36, 0.14); color: #D97724; "
        "  border: 1px solid rgba(217, 119, 36, 0.30); border-radius: 4px; padding: 5px 8px; font-size: 10px; }"
        "QLabel#PrintFooterNote { color: #A1A1AA; font-size: 11px; }"
        "QComboBox, QLineEdit, QPlainTextEdit { background-color: #101013; color: #E4E4E7; "
        "  border: 1px solid #2E2E33; border-radius: 5px; padding: 4px 8px; font-size: 11px; }"
        "QComboBox:hover, QLineEdit:hover, QPlainTextEdit:hover { border-color: #A1A1AA; }"
        "QComboBox:focus, QLineEdit:focus, QPlainTextEdit:focus { border: 1px solid #D97724; }"
        "QComboBox:disabled, QLineEdit:disabled, QPlainTextEdit:disabled { "
        "  background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QComboBox QAbstractItemView { background-color: #18181B; color: #E4E4E7; border: 1px solid #38383C; "
        "  selection-background-color: #2A2A2E; selection-color: #FFFFFF; }"
        "QCheckBox { color: #E4E4E7; font-size: 11px; font-weight: 600; spacing: 7px; }"
        "QCheckBox:disabled { color: #52525B; }"
        "QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #52525B; border-radius: 3px; background-color: #141416; }"
        "QCheckBox::indicator:hover { border-color: #D97724; }"
        "QCheckBox::indicator:checked { background-color: #D97724; border-color: #D97724; image: url(:/icons/icons/common/check.svg); }"
        "QCheckBox::indicator:disabled { background-color: #141416; border-color: #27272A; }"
        "QFrame#PrintSegGroup { background-color: #101013; border: 1px solid #2E2E33; border-radius: 5px; }"
        "QPushButton#PrintSegBtn { background-color: transparent; border: none; color: #A1A1AA; "
        "  border-radius: 4px; padding: 4px 7px; font-size: 11px; font-weight: 600; }"
        "QPushButton#PrintSegBtn:hover:!checked { background-color: #2A2A2E; color: #E4E4E7; }"
        "QPushButton#PrintSegBtn:checked { background-color: #D97724; color: #FFFFFF; }"
        "QPushButton#PrintSegBtn:disabled { color: #52525B; background-color: transparent; }"
        "QPushButton { background-color: #222226; color: #E4E4E7; border: 1px solid #38383C; "
        "  border-radius: 5px; padding: 6px 13px; font-size: 11px; font-weight: 600; }"
        "QPushButton:hover { background-color: #2A2A2E; border-color: #D97724; }"
        "QPushButton:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
        "QPushButton#PrintBtnPrimary { background-color: #D97724; color: #FFFFFF; border: 1px solid #D97724; font-weight: 700; }"
        "QPushButton#PrintBtnPrimary:hover { background-color: #E58430; border-color: #E58430; }"
        "QPushButton#PrintBtnPrimary:disabled { background-color: #222226; color: #52525B; border-color: #27272A; }"
        "QPushButton#PrintPagerBtn { background-color: #222226; color: #E4E4E7; border: 1px solid #38383C; "
        "  border-radius: 4px; padding: 4px 9px; font-size: 11px; font-weight: 600; }"
        "QPushButton#PrintPagerBtn:hover { background-color: #2A2A2E; border-color: #D97724; }"
        "QPushButton#PrintPagerBtn:checked { background-color: #D97724; color: #FFFFFF; border-color: #D97724; }"
        "QPushButton#PrintPagerBtn:disabled { background-color: #141416; color: #52525B; border-color: #27272A; }"
    );
}

QWidget* createSubIndentContainer(QWidget* parent, QVBoxLayout*& outLayout) {
    auto* wrap = new QWidget(parent);
    auto* row = new QHBoxLayout(wrap);
    row->setContentsMargins(16, 0, 0, 4);
    row->setSpacing(8);

    auto* bar = new QFrame(wrap);
    bar->setFixedWidth(2);
    bar->setStyleSheet(QStringLiteral("background-color: #38383C; border: none;"));
    row->addWidget(bar);

    outLayout = new QVBoxLayout();
    outLayout->setContentsMargins(2, 0, 0, 0);
    outLayout->setSpacing(6);
    row->addLayout(outLayout, 1);
    return wrap;
}

QPushButton* makeSegBtn(const QString& text, QWidget* parent) {
    auto* btn = new QPushButton(text, parent);
    btn->setObjectName(QStringLiteral("PrintSegBtn"));
    btn->setCheckable(true);
    btn->setAutoDefault(false);
    return btn;
}

QFrame* wrapSegButtons(const std::vector<QPushButton*>& btns, QWidget* parent) {
    auto* frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("PrintSegGroup"));
    auto* lay = new QHBoxLayout(frame);
    lay->setContentsMargins(2, 2, 2, 2);
    lay->setSpacing(2);
    for (auto* b : btns) {
        lay->addWidget(b, 1);
    }
    return frame;
}

} // namespace

// ============================================================================
// Live White-Paper Sheet Preview Widget
// ============================================================================
class SheetPreviewWidget : public QWidget {
public:
    SheetPreviewWidget(
        const core::ProjectDocument& doc,
        const QImage& snapshot3D,
        QWidget* parent = nullptr
    )
        : QWidget(parent)
        , m_document(doc)
        , m_snapshot3D(snapshot3D)
    {
        setMinimumSize(460, 360);
    }

    void setState(
        const PrintSheetOptions& opts,
        const std::vector<PrintPageSpec>& pages,
        int pageIndex,
        bool isLight
    ) {
        m_options = opts;
        m_pages = pages;
        m_pageIndex = pageIndex;
        m_isLight = isLight;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        // Desk stage background
        p.fillRect(rect(), m_isLight ? QColor(203, 213, 225) : QColor(11, 11, 13));

        const QSizeF paperMm = SheetPrintEngine::paperDimensionsMm(m_options.paperSize, m_options.orientation);
        const double pad = 22.0;
        const double availW = std::max(40.0, width() - 2.0 * pad);
        const double availH = std::max(40.0, height() - 2.0 * pad);
        const double scale = std::min(availW / paperMm.width(), availH / paperMm.height());
        const double sheetW = paperMm.width() * scale;
        const double sheetH = paperMm.height() * scale;
        const QRectF sheetRect(
            (width() - sheetW) * 0.5,
            (height() - sheetH) * 0.5,
            sheetW,
            sheetH
        );

        // Soft paper shadow
        p.setPen(Qt::NoPen);
        p.setBrush(m_isLight ? QColor(15, 23, 42, 42) : QColor(0, 0, 0, 140));
        p.drawRect(sheetRect.translated(4.0, 5.0));

        // Render page using the exact same engine used for PDF / Printer
        SheetPrintEngine::renderPage(
            p, sheetRect, m_pageIndex, m_pages, m_document, m_options, m_snapshot3D);

        // Crisp paper outline
        p.setPen(QPen(QColor(209, 213, 219), 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRect(sheetRect);
    }

private:
    const core::ProjectDocument& m_document;
    QImage m_snapshot3D;
    PrintSheetOptions m_options;
    std::vector<PrintPageSpec> m_pages;
    int m_pageIndex{0};
    bool m_isLight{false};
};

// ============================================================================
// PrintOptionsDialog
// ============================================================================
PrintOptionsDialog::PrintOptionsDialog(
    const core::ProjectDocument& document,
    const QImage& snapshot3D,
    bool isLightTheme,
    PrintDefaultAction defaultAction,
    QWidget* parent
)
    : QDialog(parent)
    , m_document(document)
    , m_snapshot3D(snapshot3D)
    , m_isLight(isLightTheme)
    , m_defaultAction(defaultAction)
{
    setObjectName(QStringLiteral("PrintDialogRoot"));
    setWindowFlags(Qt::Window | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    setWindowTitle(tr("Print & Export PDF"));
    resize(1160, 740);
    setMinimumSize(940, 620);

    setupUi();
    loadInitialOptions();
    updateTheme(m_isLight);
    syncSubGroupStates();
    rebuildPreview();
}

void PrintOptionsDialog::setupUi() {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Title Bar
    auto* titleBar = new QWidget(this);
    titleBar->setObjectName(QStringLiteral("PrintTitleBar"));
    auto* titleLay = new QHBoxLayout(titleBar);
    titleLay->setContentsMargins(16, 10, 16, 10);
    titleLay->setSpacing(10);

    auto* titleIcon = new QLabel(titleBar);
    titleIcon->setPixmap(
        ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-print.svg"), m_isLight).pixmap(18, 18));
    titleLay->addWidget(titleIcon);

    auto* lblTitle = new QLabel(tr("Print & Export Sheet"), titleBar);
    lblTitle->setObjectName(QStringLiteral("PrintTitle"));
    titleLay->addWidget(lblTitle);
    titleLay->addStretch(1);

    m_lblBadge = new QLabel(tr("White Paper Output Always Enforced"), titleBar);
    m_lblBadge->setObjectName(QStringLiteral("PrintStageBadge"));
    titleLay->addWidget(m_lblBadge);
    rootLayout->addWidget(titleBar);

    // Main Split Area
    auto* mainRow = new QHBoxLayout();
    mainRow->setContentsMargins(0, 0, 0, 0);
    mainRow->setSpacing(0);

    // Left Scrollable Cards
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("PrintSidebarScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFixedWidth(366);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* sideContent = new QWidget(scroll);
    sideContent->setObjectName(QStringLiteral("PrintSidebarContent"));
    auto* sideLay = new QVBoxLayout(sideContent);
    sideLay->setContentsMargins(12, 10, 12, 12);
    sideLay->setSpacing(10);

    // ---- Card 1: CONTENT TO INCLUDE ----
    auto* grpContent = new QGroupBox(tr("CONTENT TO INCLUDE"), sideContent);
    auto* contentLay = new QVBoxLayout(grpContent);
    contentLay->setSpacing(6);

    m_chk2DVectors = new QCheckBox(tr("2D Vector Drawing"), grpContent);
    contentLay->addWidget(m_chk2DVectors);

    QVBoxLayout* sub2DLay = nullptr;
    m_grp2DSub = createSubIndentContainer(grpContent, sub2DLay);
    auto* colorRow = new QHBoxLayout();
    colorRow->setSpacing(8);
    auto* lblColors = new QLabel(tr("Vector Colors"), m_grp2DSub);
    lblColors->setObjectName(QStringLiteral("PrintSubLabel"));
    colorRow->addWidget(lblColors);
    m_btnColorBw = makeSegBtn(tr("Black & White"), m_grp2DSub);
    m_btnColorLayer = makeSegBtn(tr("Layer Colors"), m_grp2DSub);
    m_grpColorMode = new QButtonGroup(this);
    m_grpColorMode->addButton(m_btnColorBw, 0);
    m_grpColorMode->addButton(m_btnColorLayer, 1);
    colorRow->addWidget(wrapSegButtons({m_btnColorBw, m_btnColorLayer}, m_grp2DSub), 1);
    sub2DLay->addLayout(colorRow);

    m_chkStockOrigin = new QCheckBox(tr("Show Stock Border && Origin (0,0)"), m_grp2DSub);
    m_chkBitmaps = new QCheckBox(tr("Include Bitmap Layer"), m_grp2DSub);
    sub2DLay->addWidget(m_chkStockOrigin);
    sub2DLay->addWidget(m_chkBitmaps);
    contentLay->addWidget(m_grp2DSub);

    m_chk2DToolpaths = new QCheckBox(tr("2D Toolpaths Overlay"), grpContent);
    contentLay->addWidget(m_chk2DToolpaths);

    QVBoxLayout* subTpLay = nullptr;
    m_grpTpSub = createSubIndentContainer(grpContent, subTpLay);
    m_chkTpLegend = new QCheckBox(tr("Show Toolpath Color Legend"), m_grpTpSub);
    subTpLay->addWidget(m_chkTpLegend);
    contentLay->addWidget(m_grpTpSub);

    m_chk3DSnapshot = new QCheckBox(tr("3D Model Snapshot (Current View)"), grpContent);
    contentLay->addWidget(m_chk3DSnapshot);

    m_chkSummary = new QCheckBox(tr("Job && Toolpath Summary Sheet"), grpContent);
    contentLay->addWidget(m_chkSummary);

    QVBoxLayout* subSumLay = nullptr;
    m_grpSummarySub = createSubIndentContainer(grpContent, subSumLay);
    m_chkClientMode = new QCheckBox(tr("Client Mode (Hide RPM / Feeds / Time)"), m_grpSummarySub);
    subSumLay->addWidget(m_chkClientMode);
    contentLay->addWidget(m_grpSummarySub);
    sideLay->addWidget(grpContent);

    // ---- Card 2: SCALE & LAYOUT ----
    auto* grpScale = new QGroupBox(tr("SCALE && LAYOUT"), sideContent);
    auto* scaleLay = new QVBoxLayout(grpScale);
    scaleLay->setSpacing(7);

    auto* lblScaleMode = new QLabel(tr("2D Scale Mode"), grpScale);
    lblScaleMode->setObjectName(QStringLiteral("PrintSubLabel"));
    scaleLay->addWidget(lblScaleMode);

    m_btnScaleFit = makeSegBtn(tr("Fit to Page"), grpScale);
    m_btnScaleReal = makeSegBtn(tr("Real Scale 1:1"), grpScale);
    m_grpScaleMode = new QButtonGroup(this);
    m_grpScaleMode->addButton(m_btnScaleFit, 0);
    m_grpScaleMode->addButton(m_btnScaleReal, 1);
    scaleLay->addWidget(wrapSegButtons({m_btnScaleFit, m_btnScaleReal}, grpScale));

    m_boxComposition = new QWidget(grpScale);
    auto* compLay = new QVBoxLayout(m_boxComposition);
    compLay->setContentsMargins(0, 2, 0, 0);
    compLay->setSpacing(4);
    auto* lblComp = new QLabel(tr("Multi-Section Composition"), m_boxComposition);
    lblComp->setObjectName(QStringLiteral("PrintSubLabel"));
    compLay->addWidget(lblComp);
    m_btnCompSingle = makeSegBtn(tr("Single Summary Sheet"), m_boxComposition);
    m_btnCompSeparate = makeSegBtn(tr("Separate Pages"), m_boxComposition);
    m_grpComposition = new QButtonGroup(this);
    m_grpComposition->addButton(m_btnCompSingle, 0);
    m_grpComposition->addButton(m_btnCompSeparate, 1);
    compLay->addWidget(wrapSegButtons({m_btnCompSingle, m_btnCompSeparate}, m_boxComposition));
    scaleLay->addWidget(m_boxComposition);

    m_boxTileOpts = new QWidget(grpScale);
    auto* tileLay = new QVBoxLayout(m_boxTileOpts);
    tileLay->setContentsMargins(0, 2, 0, 0);
    tileLay->setSpacing(6);
    auto* ovRow = new QHBoxLayout();
    auto* lblOv = new QLabel(tr("Tile Overlap"), m_boxTileOpts);
    lblOv->setObjectName(QStringLiteral("PrintSubLabel"));
    ovRow->addWidget(lblOv);
    m_btnOv0 = makeSegBtn(QStringLiteral("0 mm"), m_boxTileOpts);
    m_btnOv5 = makeSegBtn(QStringLiteral("5 mm"), m_boxTileOpts);
    m_btnOv10 = makeSegBtn(QStringLiteral("10 mm"), m_boxTileOpts);
    m_grpOverlap = new QButtonGroup(this);
    m_grpOverlap->addButton(m_btnOv0, 0);
    m_grpOverlap->addButton(m_btnOv5, 5);
    m_grpOverlap->addButton(m_btnOv10, 10);
    ovRow->addWidget(wrapSegButtons({m_btnOv0, m_btnOv5, m_btnOv10}, m_boxTileOpts), 1);
    tileLay->addLayout(ovRow);

    m_chkCropMarks = new QCheckBox(tr("Show Corner Cut && Alignment Marks"), m_boxTileOpts);
    tileLay->addWidget(m_chkCropMarks);

    auto* lblHint = new QLabel(
        tr("In 1:1 mode, 2D templates print at exact 1 mm = 1 mm across tiles. "
                       "3D Snapshot and Summary follow on extra pages."),
        m_boxTileOpts);
    lblHint->setObjectName(QStringLiteral("PrintHintPill"));
    lblHint->setWordWrap(true);
    tileLay->addWidget(lblHint);
    scaleLay->addWidget(m_boxTileOpts);
    sideLay->addWidget(grpScale);

    // ---- Card 3: PAGE SETUP ----
    auto* grpPage = new QGroupBox(tr("PAGE SETUP"), sideContent);
    auto* pageLay = new QVBoxLayout(grpPage);
    pageLay->setSpacing(6);

    auto* paperRow = new QHBoxLayout();
    auto* lblPaper = new QLabel(tr("Paper Size"), grpPage);
    lblPaper->setObjectName(QStringLiteral("PrintSubLabel"));
    m_comboPaper = new QComboBox(grpPage);
    m_comboPaper->addItem(tr("A4 (210 x 297 mm)"), static_cast<int>(PrintPaperSize::A4));
    m_comboPaper->addItem(tr("A3 (297 x 420 mm)"), static_cast<int>(PrintPaperSize::A3));
    m_comboPaper->addItem(tr("Letter (215.9 x 279.4 mm)"), static_cast<int>(PrintPaperSize::Letter));
    paperRow->addWidget(lblPaper);
    paperRow->addWidget(m_comboPaper, 1);
    pageLay->addLayout(paperRow);

    auto* orientRow = new QHBoxLayout();
    auto* lblOrient = new QLabel(tr("Orientation"), grpPage);
    lblOrient->setObjectName(QStringLiteral("PrintSubLabel"));
    m_btnLand = makeSegBtn(tr("Landscape"), grpPage);
    m_btnPort = makeSegBtn(tr("Portrait"), grpPage);
    m_grpOrient = new QButtonGroup(this);
    m_grpOrient->addButton(m_btnLand, static_cast<int>(QPageLayout::Landscape));
    m_grpOrient->addButton(m_btnPort, static_cast<int>(QPageLayout::Portrait));
    orientRow->addWidget(lblOrient);
    orientRow->addWidget(wrapSegButtons({m_btnLand, m_btnPort}, grpPage), 1);
    pageLay->addLayout(orientRow);

    auto* marginRow = new QHBoxLayout();
    auto* lblMargin = new QLabel(tr("Margins"), grpPage);
    lblMargin->setObjectName(QStringLiteral("PrintSubLabel"));
    m_comboMargin = new QComboBox(grpPage);
    m_comboMargin->addItem(tr("Narrow (5 mm)"), 5.0);
    m_comboMargin->addItem(tr("Standard (10 mm)"), 10.0);
    m_comboMargin->addItem(tr("Wide (15 mm)"), 15.0);
    marginRow->addWidget(lblMargin);
    marginRow->addWidget(m_comboMargin, 1);
    pageLay->addLayout(marginRow);
    sideLay->addWidget(grpPage);

    // ---- Card 4: SHEET METADATA & NOTES ----
    auto* grpMeta = new QGroupBox(tr("SHEET METADATA && NOTES"), sideContent);
    auto* metaLay = new QVBoxLayout(grpMeta);
    metaLay->setSpacing(5);

    auto* lblDocTitle = new QLabel(tr("Document Title"), grpMeta);
    lblDocTitle->setObjectName(QStringLiteral("PrintSubLabel"));
    m_editTitle = new QLineEdit(grpMeta);
    metaLay->addWidget(lblDocTitle);
    metaLay->addWidget(m_editTitle);

    auto* lblClient = new QLabel(tr("Client / Customer (Optional)"), grpMeta);
    lblClient->setObjectName(QStringLiteral("PrintSubLabel"));
    m_editClient = new QLineEdit(grpMeta);
    m_editClient->setPlaceholderText(tr("e.g. Atelier Woodcraft"));
    metaLay->addWidget(lblClient);
    metaLay->addWidget(m_editClient);

    auto* lblNotes = new QLabel(tr("Workshop / Approval Notes"), grpMeta);
    lblNotes->setObjectName(QStringLiteral("PrintSubLabel"));
    m_editNotes = new QPlainTextEdit(grpMeta);
    m_editNotes->setFixedHeight(52);
    m_editNotes->setPlaceholderText(tr("Material clamping notes, bit reminders, or client approval comments..."));
    metaLay->addWidget(lblNotes);
    metaLay->addWidget(m_editNotes);
    sideLay->addWidget(grpMeta);
    sideLay->addStretch(1);

    scroll->setWidget(sideContent);
    mainRow->addWidget(scroll);

    // Right Preview Stage
    auto* previewCol = new QWidget(this);
    auto* previewLay = new QVBoxLayout(previewCol);
    previewLay->setContentsMargins(0, 0, 0, 0);
    previewLay->setSpacing(0);

    auto* previewToolbar = new QWidget(previewCol);
    previewToolbar->setObjectName(QStringLiteral("PrintPreviewToolbar"));
    auto* tbLay = new QHBoxLayout(previewToolbar);
    tbLay->setContentsMargins(14, 8, 14, 8);
    tbLay->setSpacing(8);

    m_chipPaper = new QLabel(previewToolbar);
    m_chipPaper->setObjectName(QStringLiteral("PrintChip"));
    m_chipScale = new QLabel(previewToolbar);
    m_chipScale->setObjectName(QStringLiteral("PrintChip"));
    tbLay->addWidget(m_chipPaper);
    tbLay->addWidget(m_chipScale);
    tbLay->addStretch(1);

    m_pagerContainer = new QWidget(previewToolbar);
    m_pagerLayout = new QHBoxLayout(m_pagerContainer);
    m_pagerLayout->setContentsMargins(0, 0, 0, 0);
    m_pagerLayout->setSpacing(4);
    tbLay->addWidget(m_pagerContainer);
    previewLay->addWidget(previewToolbar);

    m_previewWidget = new SheetPreviewWidget(m_document, m_snapshot3D, previewCol);
    previewLay->addWidget(m_previewWidget, 1);
    mainRow->addWidget(previewCol, 1);

    rootLayout->addLayout(mainRow, 1);

    // Footer
    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("PrintFooter"));
    auto* footLay = new QHBoxLayout(footer);
    footLay->setContentsMargins(16, 10, 16, 10);
    footLay->setSpacing(8);

    auto* footNote = new QLabel(
        tr("Page Setup is integrated directly in this dialog · White sheet output enforced."),
        footer);
    footNote->setObjectName(QStringLiteral("PrintFooterNote"));
    footLay->addWidget(footNote);
    footLay->addStretch(1);

    m_btnCancel = new QPushButton(tr("Cancel"), footer);
    m_btnCancel->setAutoDefault(false);
    m_btnPrint = new QPushButton(
        ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-print.svg"), m_isLight),
        tr("Print..."), footer);
    m_btnExportPdf = new QPushButton(
        ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-export-pdf.svg"), m_isLight),
        tr("Export PDF..."), footer);

    if (m_defaultAction == PrintDefaultAction::ExportPdf) {
        m_btnExportPdf->setObjectName(QStringLiteral("PrintBtnPrimary"));
        m_btnExportPdf->setDefault(true);
    } else {
        m_btnPrint->setObjectName(QStringLiteral("PrintBtnPrimary"));
        m_btnPrint->setDefault(true);
    }

    footLay->addWidget(m_btnCancel);
    footLay->addWidget(m_btnPrint);
    footLay->addWidget(m_btnExportPdf);
    rootLayout->addWidget(footer);

    // Signal connections
    auto connectChanged = [this](auto* sender, auto signal) {
        connect(sender, signal, this, &PrintOptionsDialog::onOptionsChanged);
    };
    connectChanged(m_chk2DVectors, &QCheckBox::toggled);
    connectChanged(m_chkStockOrigin, &QCheckBox::toggled);
    connectChanged(m_chkBitmaps, &QCheckBox::toggled);
    connectChanged(m_chk2DToolpaths, &QCheckBox::toggled);
    connectChanged(m_chkTpLegend, &QCheckBox::toggled);
    connectChanged(m_chk3DSnapshot, &QCheckBox::toggled);
    connectChanged(m_chkSummary, &QCheckBox::toggled);
    connectChanged(m_chkClientMode, &QCheckBox::toggled);
    connectChanged(m_chkCropMarks, &QCheckBox::toggled);

    connect(m_grpColorMode, &QButtonGroup::idClicked, this, &PrintOptionsDialog::onOptionsChanged);
    connect(m_grpScaleMode, &QButtonGroup::idClicked, this, [this](int) {
        m_currentPage = 0;
        onOptionsChanged();
    });
    connect(m_grpComposition, &QButtonGroup::idClicked, this, [this](int) {
        m_currentPage = 0;
        onOptionsChanged();
    });
    connect(m_grpOverlap, &QButtonGroup::idClicked, this, [this](int) {
        m_currentPage = 0;
        onOptionsChanged();
    });
    connect(m_grpOrient, &QButtonGroup::idClicked, this, [this](int) {
        m_currentPage = 0;
        onOptionsChanged();
    });

    connect(m_comboPaper, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        m_currentPage = 0;
        onOptionsChanged();
    });
    connect(m_comboMargin, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        m_currentPage = 0;
        onOptionsChanged();
    });
    connect(m_editTitle, &QLineEdit::textChanged, this, &PrintOptionsDialog::onOptionsChanged);
    connect(m_editClient, &QLineEdit::textChanged, this, &PrintOptionsDialog::onOptionsChanged);
    connect(m_editNotes, &QPlainTextEdit::textChanged, this, &PrintOptionsDialog::onOptionsChanged);

    connect(m_btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_btnPrint, &QPushButton::clicked, this, &PrintOptionsDialog::onPrintClicked);
    connect(m_btnExportPdf, &QPushButton::clicked, this, &PrintOptionsDialog::onExportPdfClicked);
}

void PrintOptionsDialog::loadInitialOptions() {
    PrintSheetOptions opts;
    opts.loadFromSettings();

    m_chk2DVectors->setChecked(opts.include2DVectors);
    (opts.vectorColorMode == PrintVectorColorMode::LayerColors ? m_btnColorLayer : m_btnColorBw)->setChecked(true);
    m_chkStockOrigin->setChecked(opts.showStockAndOrigin);
    m_chkBitmaps->setChecked(opts.includeBitmaps);
    m_chk2DToolpaths->setChecked(opts.include2DToolpaths);
    m_chkTpLegend->setChecked(opts.showToolpathLegend);
    m_chk3DSnapshot->setChecked(opts.include3DSnapshot);
    m_chkSummary->setChecked(opts.includeSummary);
    m_chkClientMode->setChecked(opts.clientMode);

    (opts.scaleMode == PrintScaleMode::RealScale1To1 ? m_btnScaleReal : m_btnScaleFit)->setChecked(true);
    (opts.composition == PrintCompositionMode::SeparatePages ? m_btnCompSeparate : m_btnCompSingle)->setChecked(true);

    if (opts.tileOverlapMm < 2.5) {
        m_btnOv0->setChecked(true);
    } else if (opts.tileOverlapMm >= 7.5) {
        m_btnOv10->setChecked(true);
    } else {
        m_btnOv5->setChecked(true);
    }
    m_chkCropMarks->setChecked(opts.showCropMarks);

    const int paperIdx = m_comboPaper->findData(static_cast<int>(opts.paperSize));
    m_comboPaper->setCurrentIndex(paperIdx >= 0 ? paperIdx : 0);

    (opts.orientation == QPageLayout::Portrait ? m_btnPort : m_btnLand)->setChecked(true);

    int marginIdx = m_comboMargin->findData(opts.marginMm);
    if (marginIdx < 0) marginIdx = 1;
    m_comboMargin->setCurrentIndex(marginIdx);

    m_editTitle->setText(m_document.displayName());
}

void PrintOptionsDialog::updateTheme(bool isLight) {
    m_isLight = isLight;
    setStyleSheet(printDialogStyleSheet(isLight));
    if (m_btnPrint) {
        m_btnPrint->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-print.svg"), isLight));
    }
    if (m_btnExportPdf) {
        m_btnExportPdf->setIcon(ThemeIcon::get(QStringLiteral(":/icons/icons/file/file-export-pdf.svg"), isLight));
    }
    rebuildPreview();
}

PrintSheetOptions PrintOptionsDialog::currentOptions() const {
    PrintSheetOptions opts;
    opts.include2DVectors = m_chk2DVectors->isChecked();
    opts.vectorColorMode = (m_grpColorMode->checkedId() == 1)
        ? PrintVectorColorMode::LayerColors
        : PrintVectorColorMode::BlackAndWhite;
    opts.showStockAndOrigin = m_chkStockOrigin->isChecked();
    opts.includeBitmaps = m_chkBitmaps->isChecked();
    opts.include2DToolpaths = m_chk2DToolpaths->isChecked();
    opts.showToolpathLegend = m_chkTpLegend->isChecked();
    opts.include3DSnapshot = m_chk3DSnapshot->isChecked();
    opts.includeSummary = m_chkSummary->isChecked();
    opts.clientMode = m_chkClientMode->isChecked();

    opts.scaleMode = (m_grpScaleMode->checkedId() == 1)
        ? PrintScaleMode::RealScale1To1
        : PrintScaleMode::FitToPage;
    opts.composition = (m_grpComposition->checkedId() == 1)
        ? PrintCompositionMode::SeparatePages
        : PrintCompositionMode::SingleSummarySheet;
    opts.tileOverlapMm = static_cast<double>(std::max(0, m_grpOverlap->checkedId()));
    opts.showCropMarks = m_chkCropMarks->isChecked();

    opts.paperSize = static_cast<PrintPaperSize>(m_comboPaper->currentData().toInt());
    opts.orientation = static_cast<QPageLayout::Orientation>(m_grpOrient->checkedId());
    opts.marginMm = m_comboMargin->currentData().toDouble();

    opts.documentTitle = m_editTitle->text();
    opts.clientName = m_editClient->text();
    opts.workshopNotes = m_editNotes->toPlainText();
    return opts;
}

void PrintOptionsDialog::syncSubGroupStates() {
    const bool has2D = m_chk2DVectors->isChecked();
    m_grp2DSub->setEnabled(has2D);
    m_grpTpSub->setEnabled(m_chk2DToolpaths->isChecked());
    m_grpSummarySub->setEnabled(m_chkSummary->isChecked());

    const bool isReal = (m_grpScaleMode->checkedId() == 1);
    m_boxComposition->setVisible(!isReal);
    m_boxTileOpts->setVisible(isReal);

    const bool hasAny = m_chk2DVectors->isChecked() ||
                        m_chk2DToolpaths->isChecked() ||
                        m_chk3DSnapshot->isChecked() ||
                        m_chkSummary->isChecked();
    m_btnPrint->setEnabled(hasAny);
    m_btnExportPdf->setEnabled(hasAny);
}

void PrintOptionsDialog::onOptionsChanged() {
    syncSubGroupStates();
    rebuildPreview();
}

void PrintOptionsDialog::setCurrentPageIndex(int index) {
    if (m_pages.empty()) {
        m_currentPage = 0;
    } else {
        m_currentPage = std::clamp(index, 0, static_cast<int>(m_pages.size()) - 1);
    }
    rebuildPreview();
}

void PrintOptionsDialog::rebuildPreview() {
    const PrintSheetOptions opts = currentOptions();
    m_pages = SheetPrintEngine::buildPages(m_document, opts);
    if (m_currentPage >= static_cast<int>(m_pages.size())) {
        m_currentPage = std::max(0, static_cast<int>(m_pages.size()) - 1);
    }

    const QSizeF paperMm = SheetPrintEngine::paperDimensionsMm(opts.paperSize, opts.orientation);
    QString paperName = QStringLiteral("A4");
    if (opts.paperSize == PrintPaperSize::A3) paperName = QStringLiteral("A3");
    if (opts.paperSize == PrintPaperSize::Letter) paperName = QStringLiteral("Letter");

    m_chipPaper->setText(tr("%1 %2 · %3 x %4 mm")
        .arg(paperName)
        .arg(opts.orientation == QPageLayout::Landscape ? tr("Landscape") : tr("Portrait"))
        .arg(paperMm.width(), 0, 'f', 0)
        .arg(paperMm.height(), 0, 'f', 0));

    if (!m_pages.empty()) {
        m_chipScale->setText(m_pages[static_cast<size_t>(m_currentPage)].scaleBadge);
    } else {
        m_chipScale->setText(tr("No Content"));
    }

    rebuildPagerBar();
    if (m_previewWidget) {
        m_previewWidget->setState(opts, m_pages, m_currentPage, m_isLight);
    }
}

void PrintOptionsDialog::rebuildPagerBar() {
    while (QLayoutItem* item = m_pagerLayout->takeAt(0)) {
        if (QWidget* w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }

    const int total = static_cast<int>(m_pages.size());
    auto* btnPrev = new QPushButton(tr("< Prev"), m_pagerContainer);
    btnPrev->setObjectName(QStringLiteral("PrintPagerBtn"));
    btnPrev->setEnabled(total > 0 && m_currentPage > 0);
    connect(btnPrev, &QPushButton::clicked, this, [this]() {
        setCurrentPageIndex(m_currentPage - 1);
    });
    m_pagerLayout->addWidget(btnPrev);

    constexpr int kMaxDirectButtons = 6;
    if (total <= kMaxDirectButtons) {
        for (int i = 0; i < total; ++i) {
            auto* b = new QPushButton(
                QStringLiteral("%1. %2").arg(i + 1).arg(m_pages[static_cast<size_t>(i)].label),
                m_pagerContainer);
            b->setObjectName(QStringLiteral("PrintPagerBtn"));
            b->setCheckable(true);
            b->setChecked(i == m_currentPage);
            connect(b, &QPushButton::clicked, this, [this, i]() {
                setCurrentPageIndex(i);
            });
            m_pagerLayout->addWidget(b);
        }
    } else {
        auto* lblCount = new QLabel(
            tr("Page %1 of %2 (%3)")
                .arg(m_currentPage + 1)
                .arg(total)
                .arg(m_pages[static_cast<size_t>(m_currentPage)].label),
            m_pagerContainer);
        lblCount->setObjectName(QStringLiteral("PrintChip"));
        m_pagerLayout->addWidget(lblCount);
    }

    auto* btnNext = new QPushButton(tr("Next >"), m_pagerContainer);
    btnNext->setObjectName(QStringLiteral("PrintPagerBtn"));
    btnNext->setEnabled(total > 0 && m_currentPage < total - 1);
    connect(btnNext, &QPushButton::clicked, this, [this]() {
        setCurrentPageIndex(m_currentPage + 1);
    });
    m_pagerLayout->addWidget(btnNext);
}

void PrintOptionsDialog::onPrintClicked() {
    const PrintSheetOptions opts = currentOptions();
    opts.saveToSettings();

    QPrinter printer(QPrinter::HighResolution);
    SheetPrintEngine::configurePrinter(printer, opts);
    printer.setDocName(opts.documentTitle.trimmed().isEmpty()
                           ? m_document.displayName()
                           : opts.documentTitle.trimmed());

    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle(tr("Print Sheet"));
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    // Enforce user's selected paper/orientation layout cleanly
    SheetPrintEngine::configurePrinter(printer, opts);

    QString errMsg;
    if (!SheetPrintEngine::printToPrinter(printer, m_document, opts, m_snapshot3D, &errMsg)) {
        QMessageBox::warning(this, tr("Print Failed"), errMsg);
        return;
    }
    accept();
}

void PrintOptionsDialog::onExportPdfClicked() {
    const PrintSheetOptions opts = currentOptions();
    opts.saveToSettings();

    QSettings s = core::AppSettings::createSettings();
    const QString lastDir = s.value(QStringLiteral("Print/LastPdfDir"), QDir::homePath()).toString();
    QString baseName = opts.documentTitle.trimmed().isEmpty()
        ? m_document.displayName()
        : opts.documentTitle.trimmed();
    baseName.replace(QLatin1Char('/'), QLatin1Char('_'));
    if (baseName.isEmpty()) baseName = QStringLiteral("degmill_sheet");

    QString filePath = QFileDialog::getSaveFileName(
        this,
        tr("Export PDF Sheet"),
        lastDir + QLatin1Char('/') + baseName + QStringLiteral(".pdf"),
        tr("PDF Document (*.pdf)")
    );
    if (filePath.isEmpty()) return;

    if (!filePath.endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive)) {
        filePath += QStringLiteral(".pdf");
    }

    s.setValue(QStringLiteral("Print/LastPdfDir"), QFileInfo(filePath).absolutePath());

    QString errMsg;
    if (!SheetPrintEngine::exportPdf(filePath, m_document, opts, m_snapshot3D, &errMsg)) {
        QMessageBox::warning(this, tr("Export PDF Failed"), errMsg);
        return;
    }

    QMessageBox::information(
        this,
        tr("Export PDF"),
        tr("Saved PDF sheet successfully:\n%1").arg(filePath)
    );
    accept();
}

} // namespace degmill::ui
