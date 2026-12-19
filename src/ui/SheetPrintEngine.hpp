// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QCoreApplication>
#include <QDate>
#include <QImage>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <vector>

#include "core/ProjectDocument.hpp"

class QPrinter;

namespace degmill::ui {

enum class PrintPaperSize {
    A4 = 0,
    A3 = 1,
    Letter = 2
};

enum class PrintScaleMode {
    FitToPage = 0,
    RealScale1To1 = 1
};

enum class PrintCompositionMode {
    SingleSummarySheet = 0,
    SeparatePages = 1
};

enum class PrintVectorColorMode {
    BlackAndWhite = 0,
    LayerColors = 1
};

struct PrintSheetOptions {
    // Content to include
    bool include2DVectors{true};
    PrintVectorColorMode vectorColorMode{PrintVectorColorMode::BlackAndWhite};
    bool showStockAndOrigin{true};
    bool includeBitmaps{false};

    bool include2DToolpaths{true};
    bool showToolpathLegend{true};

    bool include3DSnapshot{true};

    bool includeSummary{true};
    bool clientMode{false};

    // Scale & layout
    PrintScaleMode scaleMode{PrintScaleMode::FitToPage};
    PrintCompositionMode composition{PrintCompositionMode::SingleSummarySheet};
    double tileOverlapMm{5.0};
    bool showCropMarks{true};

    // Integrated page setup
    PrintPaperSize paperSize{PrintPaperSize::A4};
    QPageLayout::Orientation orientation{QPageLayout::Landscape};
    double marginMm{10.0};

    // Metadata & notes
    QString documentTitle;
    QString clientName;
    QString workshopNotes;

    void loadFromSettings();
    void saveToSettings() const;
};

struct PrintTileInfo {
    int row{0};
    int col{0};
    int rows{1};
    int cols{1};
    QRectF worldRectMm; // X/Y span in world coordinates (bottom-up CAD space)
};

enum class PrintPageKind {
    SummarySingle = 0,
    Vectors2D = 1,
    Tile1To1 = 2,
    Snapshot3D = 3,
    SummaryTable = 4
};

struct PrintPageSpec {
    PrintPageKind kind{PrintPageKind::SummarySingle};
    QString label;
    QString headerTag;
    QString scaleBadge;
    PrintTileInfo tile;
    int summaryRowStart{0};
    int summaryRowCount{0};
};

struct PrintTileGrid {
    int cols{1};
    int rows{1};
    double tileAreaWidthMm{0.0};
    double tileAreaHeightMm{0.0};
    std::vector<PrintTileInfo> tiles;
};

class SheetPrintEngine {
    Q_DECLARE_TR_FUNCTIONS(SheetPrintEngine)
public:
    [[nodiscard]] static QSizeF paperDimensionsMm(PrintPaperSize size, QPageLayout::Orientation orient);
    [[nodiscard]] static QPageSize::PageSizeId toQtPageSize(PrintPaperSize size);

    [[nodiscard]] static PrintTileGrid computeTileGrid(
        const core::StockMaterial& stock,
        const PrintSheetOptions& opts
    );

    [[nodiscard]] static std::vector<PrintPageSpec> buildPages(
        const core::ProjectDocument& doc,
        const PrintSheetOptions& opts
    );

    [[nodiscard]] static double computeFitScaleRatio(
        const core::StockMaterial& stock,
        const PrintSheetOptions& opts
    );

    static void renderPage(
        QPainter& painter,
        const QRectF& targetRectPx,
        int pageIndex,
        const std::vector<PrintPageSpec>& pages,
        const core::ProjectDocument& doc,
        const PrintSheetOptions& opts,
        const QImage& snapshot3D,
        const QDate& printDate = QDate::currentDate()
    );

    static bool exportPdf(
        const QString& filePath,
        const core::ProjectDocument& doc,
        const PrintSheetOptions& opts,
        const QImage& snapshot3D,
        QString* errorMessage = nullptr
    );

    static bool printToPrinter(
        QPrinter& printer,
        const core::ProjectDocument& doc,
        const PrintSheetOptions& opts,
        const QImage& snapshot3D,
        QString* errorMessage = nullptr
    );

    static void configurePrinter(QPrinter& printer, const PrintSheetOptions& opts);
};

} // namespace degmill::ui
