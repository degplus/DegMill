// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ui/SheetPrintEngine.hpp"
#include "ui/UiTranslationHelpers.hpp"

#include "cam/Toolpath.hpp"
#include "cam/ToolpathMetrics.hpp"
#include "core/AppSettings.hpp"
#include "core/Polyline.hpp"

#include <QFileInfo>
#include <QFont>
#include <QMarginsF>
#include <QPageLayout>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPrinter>
#include <QSettings>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace degmill::ui {

namespace {

// Draw in 0.1 mm units (1 mm = 10 logical units) so QFont::setPixelSize gives exact
// fractional mm typography independent of physical printer / PDF DPI.
constexpr double kUnitsPerMm = 10.0;
constexpr double kCompactHeaderMm = 12.0;
constexpr double kCompactFooterMm = 7.5;
constexpr double kSingleSheetReservedHF = 21.0;

[[nodiscard]] double u(double mm) noexcept {
    return mm * kUnitsPerMm;
}

[[nodiscard]] QRectF uRect(double xMm, double yMm, double wMm, double hMm) noexcept {
    return QRectF(u(xMm), u(yMm), u(wMm), u(hMm));
}

[[nodiscard]] QFont makeMmFont(double heightMm, bool bold = false, bool italic = false) {
    QFont font(QStringLiteral("Sans Serif"));
    font.setPixelSize(std::max(6, static_cast<int>(std::lround(heightMm * kUnitsPerMm))));
    font.setBold(bold);
    font.setItalic(italic);
    return font;
}

[[nodiscard]] QString originDisplayName(core::OriginPosition origin) {
    switch (origin) {
        case core::OriginPosition::BottomLeft:  return SheetPrintEngine::tr("Bottom-Left");
        case core::OriginPosition::TopLeft:     return SheetPrintEngine::tr("Top-Left");
        case core::OriginPosition::TopRight:    return SheetPrintEngine::tr("Top-Right");
        case core::OriginPosition::BottomRight: return SheetPrintEngine::tr("Bottom-Right");
        case core::OriginPosition::Center:      return SheetPrintEngine::tr("Center");
    }
    return SheetPrintEngine::tr("Bottom-Left");
}

[[nodiscard]] QString zZeroDisplayName(core::ZZeroPosition zZero) {
    switch (zZero) {
        case core::ZZeroPosition::Top:    return SheetPrintEngine::tr("Top of Stock (Surface)");
        case core::ZZeroPosition::Bottom: return SheetPrintEngine::tr("Machine Bed (Bottom)");
        case core::ZZeroPosition::Direct: return SheetPrintEngine::tr("Direct (Raw Heightfield)");
    }
    return SheetPrintEngine::tr("Top of Stock (Surface)");
}

[[nodiscard]] QString formatUnitLength(double mm, const core::AppSettings& settings) {
    const int dec = settings.decimals();
    return QStringLiteral("%1 %2")
        .arg(settings.toDisplay(mm), 0, 'f', dec)
        .arg(settings.unitSuffix());
}

[[nodiscard]] QString formatStockSummary(const core::StockMaterial& stock, const core::AppSettings& settings) {
    const int dec = settings.decimals();
    return QStringLiteral("%1 x %2 x %3 %4")
        .arg(settings.toDisplay(stock.width), 0, 'f', dec)
        .arg(settings.toDisplay(stock.height), 0, 'f', dec)
        .arg(settings.toDisplay(stock.thickness), 0, 'f', dec)
        .arg(settings.unitSuffix());
}

[[nodiscard]] QColor resolveVectorColor(const std::string& hexColor, PrintVectorColorMode mode) {
    if (mode == PrintVectorColorMode::BlackAndWhite) {
        return QColor(15, 23, 42); // Crisp slate-black (#0F172A)
    }
    QColor c(QString::fromStdString(hexColor));
    if (!c.isValid() || c.lightness() > 210) {
        return QColor(15, 23, 42);
    }
    return c;
}

[[nodiscard]] QColor resolveToolpathColor(const cam::Toolpath& tp) {
    QColor c(QString::fromStdString(tp.colorHex));
    if (!c.isValid() || c.lightness() > 220) {
        return QColor(46, 125, 50);
    }
    return c;
}

[[nodiscard]] bool isPrintable2DToolpath(const cam::Toolpath& tp) noexcept {
    if (!tp.isCalculated || tp.isLegacyReference || cam::is3DStrategy(tp.strategy)) {
        return false;
    }
    if (tp.points.size() < 2) {
        return false;
    }
    return tp.visible2dCenter || tp.visible2dFootprint;
}

[[nodiscard]] QImage applyBitmapContrast(const core::BitmapLayer& layer) {
    if (layer.image.isNull()) return {};
    const int contrastPct = std::clamp(static_cast<int>(std::lround(layer.contrast * 100.0)), 0, 100);
    QImage img = layer.image.convertToFormat(QImage::Format_ARGB32);
    if (contrastPct < 100) {
        const double c = static_cast<double>(contrastPct) / 100.0;
        const double whiteMix = 255.0 * (1.0 - c);
        const int h = img.height();
        const int w = img.width();
        for (int y = 0; y < h; ++y) {
            auto* scan = reinterpret_cast<QRgb*>(img.scanLine(y));
            for (int x = 0; x < w; ++x) {
                const QRgb px = scan[x];
                const int a = qAlpha(px);
                if (a == 0) continue;
                const int r = std::clamp(static_cast<int>(std::lround(qRed(px) * c + whiteMix)), 0, 255);
                const int g = std::clamp(static_cast<int>(std::lround(qGreen(px) * c + whiteMix)), 0, 255);
                const int b = std::clamp(static_cast<int>(std::lround(qBlue(px) * c + whiteMix)), 0, 255);
                scan[x] = qRgba(r, g, b, a);
            }
        }
    }
    return img;
}

template <typename MapFn>
void appendSpanToPath(
    QPainterPath& path,
    const core::Node2D& nA,
    const core::Node2D& nB,
    MapFn&& toUnits
) {
    if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-9) {
        const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
        for (const auto& bz : beziers) {
            path.cubicTo(toUnits(bz.p1), toUnits(bz.p2), toUnits(bz.p3));
        }
    } else if (nA.hasHandleOut || nB.hasHandleIn) {
        const auto cp1 = toUnits(nA.hasHandleOut ? nA.handleOut : nA.point);
        const auto cp2 = toUnits(nB.hasHandleIn ? nB.handleIn : nB.point);
        path.cubicTo(cp1, cp2, toUnits(nB.point));
    } else {
        path.lineTo(toUnits(nB.point));
    }
}

[[nodiscard]] const QPixmap& footerBrandLogo() {
    static const QPixmap s_logo(QStringLiteral(":/branding/degmill_logo_light_transp.png"));
    return s_logo;
}

struct WorldMapper {
    QPointF worldCenterMm;
    QPointF boxCenterUnits;
    double scaleUnitsPerMm{10.0};

    [[nodiscard]] QPointF map(double wx, double wy) const noexcept {
        return QPointF(
            boxCenterUnits.x() + (wx - worldCenterMm.x()) * scaleUnitsPerMm,
            boxCenterUnits.y() - (wy - worldCenterMm.y()) * scaleUnitsPerMm
        );
    }

    [[nodiscard]] QPointF map(const core::Point2D& pt) const noexcept {
        return map(pt.x, pt.y);
    }
};

void render2DContent(
    QPainter& painter,
    const QRectF& boxMm,
    const QRectF& worldRectMm,
    bool exactScale1To1,
    const core::ProjectDocument& doc,
    const PrintSheetOptions& opts
) {
    const QRectF boxU(u(boxMm.x()), u(boxMm.y()), u(boxMm.width()), u(boxMm.height()));
    painter.save();
    painter.setClipRect(boxU);

    double scaleMm = 1.0;
    if (!exactScale1To1) {
        const double sx = boxMm.width() / std::max(1.0, worldRectMm.width());
        const double sy = boxMm.height() / std::max(1.0, worldRectMm.height());
        scaleMm = std::min(sx, sy);
    }

    WorldMapper mapper;
    mapper.worldCenterMm = worldRectMm.center();
    mapper.boxCenterUnits = boxU.center();
    mapper.scaleUnitsPerMm = scaleMm * kUnitsPerMm;

    // 1. Optional Bitmap underlay
    if (opts.includeBitmaps) {
        for (const auto& layer : doc.bitmapLayers()) {
            if (!layer.visible || layer.isEmpty() || layer.opacity <= 1e-4) continue;
            const QImage img = applyBitmapContrast(layer);
            if (img.isNull()) continue;

            const QPointF centerU = mapper.map(layer.centerPoint());
            const double wU = layer.widthMm * mapper.scaleUnitsPerMm;
            const double hU = layer.heightMm * mapper.scaleUnitsPerMm;
            if (wU < 1.0 || hU < 1.0) continue;

            painter.save();
            painter.setOpacity(std::clamp(layer.opacity, 0.0, 1.0));
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            painter.translate(centerU);
            painter.rotate(-layer.rotationDeg);
            painter.drawImage(QRectF(-wU * 0.5, -hU * 0.5, wU, hU), img);
            painter.restore();
        }
    }

    // 2. Optional Stock border & (0,0) Origin cross
    if (opts.showStockAndOrigin) {
        const core::BoundingBox2D sb = doc.stock().physicalBounds();
        if (sb.isValid) {
            const QPointF tl = mapper.map(sb.minPoint.x, sb.maxPoint.y);
            const QPointF br = mapper.map(sb.maxPoint.x, sb.minPoint.y);
            QPen stockPen(QColor(100, 116, 139), 2.5, Qt::DashLine);
            painter.setPen(stockPen);
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(QRectF(tl, br));
        }

        const QPointF originU = mapper.map(0.0, 0.0);
        const double armU = exactScale1To1 ? u(4.5) : u(3.0);
        QPen originPen(QColor(220, 38, 38), 2.8, Qt::SolidLine);
        painter.setPen(originPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawLine(QPointF(originU.x() - armU, originU.y()), QPointF(originU.x() + armU, originU.y()));
        painter.drawLine(QPointF(originU.x(), originU.y() - armU), QPointF(originU.x(), originU.y() + armU));
        painter.drawEllipse(originU, armU * 0.45, armU * 0.45);
        painter.setFont(makeMmFont(2.1, true));
        painter.drawText(QPointF(originU.x() + armU * 0.65, originU.y() - armU * 0.4), QStringLiteral("(0,0)"));
    }

    // 3. Vector layers (native vector curves)
    if (opts.include2DVectors) {
        painter.setBrush(Qt::NoBrush);
        const double strokeU = exactScale1To1 ? 3.2 : 2.6;
        for (const auto& layer : doc.layers()) {
            if (!layer.visible) continue;
            const QColor col = resolveVectorColor(layer.color, opts.vectorColorMode);
            QPen vecPen(col, strokeU, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter.setPen(vecPen);

            for (const auto& poly : layer.polylines) {
                if (poly.pointCount() < 2) continue;
                const auto& nodes = poly.nodes();
                QPainterPath path;
                path.moveTo(mapper.map(nodes[0].point));
                for (size_t i = 1; i < nodes.size(); ++i) {
                    appendSpanToPath(path, nodes[i - 1], nodes[i], [&](const core::Point2D& pt) {
                        return mapper.map(pt);
                    });
                }
                if (poly.isClosed() && nodes.size() >= 2) {
                    appendSpanToPath(path, nodes.back(), nodes.front(), [&](const core::Point2D& pt) {
                        return mapper.map(pt);
                    });
                    path.closeSubpath();
                }
                painter.drawPath(path);
            }
        }
    }

    // 4. 2D Toolpaths overlay
    if (opts.include2DToolpaths) {
        painter.setBrush(Qt::NoBrush);
        const double tpStrokeU = exactScale1To1 ? 3.0 : 2.4;
        for (const auto& tp : doc.toolpaths()) {
            if (!isPrintable2DToolpath(tp)) continue;

            const QColor tpCol = resolveToolpathColor(tp);
            QPen tpPen(tpCol, tpStrokeU, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter.setPen(tpPen);

            QPainterPath path;
            bool pathOpen = false;
            for (size_t i = 1; i < tp.points.size(); ++i) {
                const auto& p0 = tp.points[i - 1];
                const auto& p1 = tp.points[i];
                if (p1.motion == postp::MotionType::Rapid) {
                    pathOpen = false;
                    continue;
                }
                const double dz = p1.z - p0.z;
                const double dxy = std::hypot(p1.x - p0.x, p1.y - p0.y);
                const bool isPurePlunge = (dz < -0.01 && dxy < 0.05);
                if (isPurePlunge) {
                    if (tp.strategy == cam::ToolpathStrategy::Halftone ||
                        tp.strategy == cam::ToolpathStrategy::Drilling) {
                        const QPointF pt = mapper.map(p1.x, p1.y);
                        painter.drawEllipse(pt, 2.2, 2.2);
                    }
                    pathOpen = false;
                    continue;
                }

                if (!pathOpen) {
                    path.moveTo(mapper.map(p0.x, p0.y));
                    pathOpen = true;
                }

                if (p1.isArc || p1.motion == postp::MotionType::ArcCW || p1.motion == postp::MotionType::ArcCCW) {
                    const double cx = p0.x + p1.i;
                    const double cy = p0.y + p1.j;
                    const double rad = std::hypot(p1.i, p1.j);
                    if (rad > 1e-4) {
                        const double startAng = std::atan2(p0.y - cy, p0.x - cx);
                        double endAng = std::atan2(p1.y - cy, p1.x - cx);
                        const bool isCW = (p1.motion == postp::MotionType::ArcCW);
                        if (isCW) {
                            if (endAng >= startAng) endAng -= 2.0 * std::numbers::pi;
                        } else {
                            if (endAng <= startAng) endAng += 2.0 * std::numbers::pi;
                        }
                        const double sweepRad = endAng - startAng;
                        const QPointF topLeft = mapper.map(cx - rad, cy + rad);
                        const double diamU = 2.0 * rad * mapper.scaleUnitsPerMm;
                        path.arcTo(QRectF(topLeft.x(), topLeft.y(), diamU, diamU),
                                   qRadiansToDegrees(startAng),
                                   qRadiansToDegrees(sweepRad));
                    } else {
                        path.lineTo(mapper.map(p1.x, p1.y));
                    }
                } else {
                    path.lineTo(mapper.map(p1.x, p1.y));
                }
            }
            if (!path.isEmpty()) {
                painter.drawPath(path);
            }
        }
    }

    painter.restore();
}

void renderBoxFrame(QPainter& painter, const QRectF& boxMm, const QString& title, const QString& rightBadge) {
    const QRectF r = uRect(boxMm.x(), boxMm.y(), boxMm.width(), boxMm.height());
    painter.setPen(QPen(QColor(203, 213, 225), 2.5));
    painter.setBrush(Qt::white);
    painter.drawRoundedRect(r, u(1.2), u(1.2));

    const double headerH = 5.5;
    const QRectF headerRect = uRect(boxMm.x() + 2.5, boxMm.y() + 1.0, boxMm.width() - 5.0, headerH);
    painter.setPen(QColor(71, 85, 105));
    painter.setFont(makeMmFont(2.2, true));
    painter.drawText(headerRect, Qt::AlignLeft | Qt::AlignVCenter, title);
    if (!rightBadge.isEmpty()) {
        painter.setFont(makeMmFont(2.0, false));
        painter.drawText(headerRect, Qt::AlignRight | Qt::AlignVCenter, rightBadge);
    }

    painter.setPen(QPen(QColor(226, 232, 240), 2.0));
    painter.drawLine(
        QPointF(u(boxMm.x() + 2.0), u(boxMm.y() + headerH + 1.2)),
        QPointF(u(boxMm.right() - 2.0), u(boxMm.y() + headerH + 1.2))
    );
}

void renderToolpathLegend(QPainter& painter, const QRectF& stripMm, const core::ProjectDocument& doc, const PrintSheetOptions& opts) {
    double curX = stripMm.x();
    const double cy = stripMm.center().y();
    painter.setFont(makeMmFont(1.9, false));
    QFontMetricsF fm(painter.font());

    auto drawEntry = [&](const QColor& c, const QString& label) {
        const double textW = fm.horizontalAdvance(label) / kUnitsPerMm;
        if (curX + 5.0 + textW > stripMm.right()) return;
        painter.setPen(Qt::NoPen);
        painter.setBrush(c);
        painter.drawRect(uRect(curX, cy - 0.5, 3.2, 1.0));
        curX += 4.2;
        painter.setPen(QColor(51, 65, 85));
        painter.drawText(uRect(curX, stripMm.y(), textW + 2.0, stripMm.height()),
                         Qt::AlignLeft | Qt::AlignVCenter, label);
        curX += textW + 4.5;
    };

    if (opts.include2DVectors) {
        drawEntry(opts.vectorColorMode == PrintVectorColorMode::LayerColors
                      ? QColor(29, 78, 216)
                      : QColor(15, 23, 42),
                  SheetPrintEngine::tr("2D Vectors"));
    }
    for (const auto& tp : doc.toolpaths()) {
        if (!isPrintable2DToolpath(tp)) continue;
        drawEntry(resolveToolpathColor(tp), QString::fromStdString(tp.name));
    }
}

void render2DPanel(
    QPainter& painter,
    const QRectF& boxMm,
    const core::ProjectDocument& doc,
    const PrintSheetOptions& opts
) {
    const QString title = (opts.include2DVectors && opts.include2DToolpaths)
        ? SheetPrintEngine::tr("2D VECTOR DRAWING + TOOLPATHS")
        : (opts.include2DToolpaths ? SheetPrintEngine::tr("2D TOOLPATHS OVERLAY") : SheetPrintEngine::tr("2D VECTOR DRAWING"));
    const QString modeTag = (opts.vectorColorMode == PrintVectorColorMode::LayerColors)
        ? SheetPrintEngine::tr("Layer Colors")
        : SheetPrintEngine::tr("Black & White");
    renderBoxFrame(painter, boxMm, title, modeTag);

    const bool hasLegend = opts.include2DToolpaths && opts.showToolpathLegend;
    const double legendH = hasLegend ? 4.8 : 0.0;
    const QRectF drawRectMm(
        boxMm.x() + 3.0,
        boxMm.y() + 8.0,
        std::max(5.0, boxMm.width() - 6.0),
        std::max(5.0, boxMm.height() - 10.5 - legendH)
    );

    const core::BoundingBox2D sb = doc.stock().physicalBounds();
    QRectF worldRect = sb.isValid
        ? QRectF(sb.minPoint.x - 4.0, sb.minPoint.y - 4.0, sb.width() + 8.0, sb.height() + 8.0)
        : QRectF(-55.0, -55.0, 110.0, 110.0);

    render2DContent(painter, drawRectMm, worldRect, false, doc, opts);

    if (hasLegend) {
        const QRectF legendRect(boxMm.x() + 3.0, boxMm.bottom() - legendH - 0.5, boxMm.width() - 6.0, legendH);
        painter.setPen(QPen(QColor(226, 232, 240), 1.8, Qt::DashLine));
        painter.drawLine(QPointF(u(legendRect.x()), u(legendRect.y())),
                         QPointF(u(legendRect.right()), u(legendRect.y())));
        renderToolpathLegend(painter, legendRect, doc, opts);
    }
}

void render3DPanel(
    QPainter& painter,
    const QRectF& boxMm,
    const QImage& snapshot3D
) {
    renderBoxFrame(painter, boxMm, SheetPrintEngine::tr("3D MODEL SNAPSHOT"), SheetPrintEngine::tr("Current Camera View"));
    const QRectF imgArea = uRect(
        boxMm.x() + 3.0,
        boxMm.y() + 8.0,
        std::max(5.0, boxMm.width() - 6.0),
        std::max(5.0, boxMm.height() - 10.5)
    );

    if (snapshot3D.isNull()) {
        painter.setPen(QColor(100, 116, 139));
        painter.setFont(makeMmFont(2.6, false, true));
        painter.drawText(imgArea, Qt::AlignCenter, SheetPrintEngine::tr("3D Viewport snapshot unavailable"));
        return;
    }

    QSizeF scaled = QSizeF(snapshot3D.size());
    scaled.scale(imgArea.size(), Qt::KeepAspectRatio);
    const QRectF dst(
        imgArea.center().x() - scaled.width() * 0.5,
        imgArea.center().y() - scaled.height() * 0.5,
        scaled.width(),
        scaled.height()
    );
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawImage(dst, snapshot3D);
    painter.restore();
}

void renderCropMarksAndMinimap(
    QPainter& painter,
    const QRectF& stageMm,
    const PrintTileInfo& tile,
    const PrintSheetOptions& opts
) {
    if (opts.showCropMarks) {
        painter.setPen(QPen(QColor(220, 38, 38), 2.8, Qt::SolidLine));
        const double len = 4.5;
        const double x0 = stageMm.left();
        const double x1 = stageMm.right();
        const double y0 = stageMm.top();
        const double y1 = stageMm.bottom();
        // Top-Left
        painter.drawLine(QPointF(u(x0), u(y0)), QPointF(u(x0 + len), u(y0)));
        painter.drawLine(QPointF(u(x0), u(y0)), QPointF(u(x0), u(y0 + len)));
        // Top-Right
        painter.drawLine(QPointF(u(x1 - len), u(y0)), QPointF(u(x1), u(y0)));
        painter.drawLine(QPointF(u(x1), u(y0)), QPointF(u(x1), u(y0 + len)));
        // Bottom-Left
        painter.drawLine(QPointF(u(x0), u(y1 - len)), QPointF(u(x0), u(y1)));
        painter.drawLine(QPointF(u(x0), u(y1)), QPointF(u(x0 + len), u(y1)));
        // Bottom-Right
        painter.drawLine(QPointF(u(x1 - len), u(y1)), QPointF(u(x1), u(y1)));
        painter.drawLine(QPointF(u(x1), u(y1 - len)), QPointF(u(x1), u(y1)));
    }

    // Tile badge top-right
    const QString badgeText = opts.tileOverlapMm > 0.1
        ? SheetPrintEngine::tr("TILE (R%1, C%2) · 1:1 · Overlap %3 mm")
              .arg(tile.row + 1)
              .arg(tile.col + 1)
              .arg(opts.tileOverlapMm, 0, 'f', 0)
        : SheetPrintEngine::tr("TILE (R%1, C%2) · 1:1 EXACT")
              .arg(tile.row + 1)
              .arg(tile.col + 1);
    const QRectF badgeU = uRect(stageMm.right() - 48.0, stageMm.top() + 2.0, 46.0, 5.2);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(15, 23, 42, 220));
    painter.drawRoundedRect(badgeU, u(0.9), u(0.9));
    painter.setPen(Qt::white);
    painter.setFont(makeMmFont(2.0, true));
    painter.drawText(badgeU, Qt::AlignCenter, badgeText);

    // Compact tile minimap bottom-right when multi-tile
    if (tile.cols * tile.rows > 1) {
        const double cellW = 4.2;
        const double cellH = 3.1;
        const double gap = 0.6;
        const double mapW = tile.cols * cellW + (tile.cols - 1) * gap + 3.0;
        const double mapH = tile.rows * cellH + (tile.rows - 1) * gap + 6.0;
        const double mx = stageMm.right() - mapW - 2.0;
        const double my = stageMm.bottom() - mapH - 2.0;

        painter.setPen(QPen(QColor(148, 163, 184), 2.0));
        painter.setBrush(QColor(255, 255, 255, 235));
        painter.drawRoundedRect(uRect(mx, my, mapW, mapH), u(0.8), u(0.8));

        painter.setPen(QColor(51, 65, 85));
        painter.setFont(makeMmFont(1.7, true));
        painter.drawText(uRect(mx, my + 0.5, mapW, 3.2), Qt::AlignCenter,
                         SheetPrintEngine::tr("MAP %1x%2").arg(tile.cols).arg(tile.rows));

        for (int r = 0; r < tile.rows; ++r) {
            for (int c = 0; c < tile.cols; ++c) {
                const bool active = (r == tile.row && c == tile.col);
                painter.setPen(QPen(active ? QColor(180, 83, 9) : QColor(148, 163, 184), 1.8));
                painter.setBrush(active ? QColor(217, 119, 36) : QColor(241, 245, 249));
                painter.drawRect(uRect(
                    mx + 1.5 + c * (cellW + gap),
                    my + 4.2 + r * (cellH + gap),
                    cellW,
                    cellH
                ));
            }
        }
    }
}

void renderSummaryPanel(
    QPainter& painter,
    const QRectF& boxMm,
    const core::ProjectDocument& doc,
    const PrintSheetOptions& opts,
    int rowStart,
    int rowCount
) {
    const auto& settings = core::AppSettings::instance();
    const auto& allTps = doc.toolpaths();
    const double rapidRate = settings.data().defaultRapidRateMmMin;
    const cam::KinematicTimeOptions kinematics{
        settings.data().useMachineAccelerationLimits,
        settings.data().accelXMmS2,
        settings.data().accelYMmS2,
        settings.data().accelZMmS2
    };

    std::vector<const cam::Toolpath*> allPtrs;
    allPtrs.reserve(allTps.size());
    for (const auto& tp : allTps) {
        allPtrs.push_back(&tp);
    }
    const auto combinedMetrics = cam::ToolpathMetricsCalculator::calculateCombinedMetrics(
        allPtrs, rapidRate, 1.0, kinematics);

    const QString title = opts.clientMode
        ? SheetPrintEngine::tr("PROJECT SPECIFICATION (CLIENT PRESENTATION)")
        : SheetPrintEngine::tr("JOB & TOOLPATH SUMMARY");
    const QString rightInfo = opts.clientMode
        ? SheetPrintEngine::tr("%1 Operation(s)").arg(allTps.size())
        : SheetPrintEngine::tr("%1 Operation(s) · Est. Total: %2")
              .arg(allTps.size())
              .arg(QString::fromStdString(combinedMetrics.formattedUnitTime));
    renderBoxFrame(painter, boxMm, title, rightInfo);

    double curY = boxMm.y() + 8.0;

    // Prominent Material Setup / Zeroing Strip inside the summary box
    const double stripH = 6.8;
    const QRectF stripU = uRect(boxMm.x() + 2.5, curY, boxMm.width() - 5.0, stripH);
    painter.setPen(QPen(QColor(226, 232, 240), 2.0));
    painter.setBrush(QColor(248, 250, 252));
    painter.drawRoundedRect(stripU, u(0.9), u(0.9));

    const QString zZeroTxt = SheetPrintEngine::tr("Z-Zero: %1").arg(zZeroDisplayName(doc.stock().zZero));
    const QString xyOrigTxt = SheetPrintEngine::tr("XY Origin: %1 (0, 0)").arg(originDisplayName(doc.stock().origin));
    const QString stockTxt = SheetPrintEngine::tr("Stock: %1").arg(formatStockSummary(doc.stock(), settings));

    auto drawChip = [&](double xMm, const QString& txt, bool highlight) -> double {
        painter.setFont(makeMmFont(2.15, true));
        QFontMetricsF fm(painter.font());
        const double wMm = fm.horizontalAdvance(txt) / kUnitsPerMm + 4.4;
        const QRectF chipU = uRect(xMm, curY + 1.0, wMm, stripH - 2.0);
        painter.setPen(QPen(highlight ? QColor(253, 186, 116) : QColor(203, 213, 225), 2.0));
        painter.setBrush(highlight ? QColor(255, 247, 237) : Qt::white);
        painter.drawRoundedRect(chipU, u(0.8), u(0.8));
        painter.setPen(highlight ? QColor(154, 52, 18) : QColor(30, 41, 59));
        painter.drawText(chipU, Qt::AlignCenter, txt);
        return xMm + wMm + 2.0;
    };

    double chipX = boxMm.x() + 4.0;
    chipX = drawChip(chipX, zZeroTxt, true);
    chipX = drawChip(chipX, xyOrigTxt, false);
    drawChip(chipX, stockTxt, false);
    curY += stripH + 2.0;

    // Table columns
    const double tableW = boxMm.width() - 5.0;
    const double tableX = boxMm.x() + 2.5;
    const double rowH = 5.6;

    struct ColDef {
        QString header;
        double weight;
        Qt::Alignment align;
    };

    std::vector<ColDef> cols;
    if (opts.clientMode) {
        cols = {
            {QStringLiteral("#"),                        0.05, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Operation"),          0.34, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Machining Type"),     0.27, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Cut Depth"),          0.16, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Status"),             0.18, Qt::AlignLeft | Qt::AlignVCenter}
        };
    } else {
        cols = {
            {QStringLiteral("#"),                        0.04, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Toolpath"),           0.20, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Strategy"),           0.14, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Tool & Dia"),         0.22, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Depth (Z)"),          0.13, Qt::AlignLeft | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Feed / Plunge"),      0.12, Qt::AlignLeft | Qt::AlignVCenter},
            {QStringLiteral("RPM"),                      0.07, Qt::AlignRight | Qt::AlignVCenter},
            {SheetPrintEngine::tr("Est. Time"),          0.08, Qt::AlignRight | Qt::AlignVCenter}
        };
    }

    // Header row
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(241, 245, 249));
    painter.drawRect(uRect(tableX, curY, tableW, rowH));
    painter.setPen(QPen(QColor(203, 213, 225), 2.0));
    painter.drawLine(QPointF(u(tableX), u(curY + rowH)), QPointF(u(tableX + tableW), u(curY + rowH)));

    painter.setFont(makeMmFont(2.05, true));
    painter.setPen(QColor(51, 65, 85));
    double cx = tableX;
    for (const auto& col : cols) {
        const double cw = tableW * col.weight;
        painter.drawText(uRect(cx + 1.2, curY, cw - 2.4, rowH), col.align, col.header);
        cx += cw;
    }
    curY += rowH;

    if (allTps.empty()) {
        painter.setFont(makeMmFont(2.2, false, true));
        painter.setPen(QColor(100, 116, 139));
        painter.drawText(uRect(tableX, curY + 2.0, tableW, 8.0), Qt::AlignCenter,
                         SheetPrintEngine::tr("No calculated toolpaths in this project."));
        curY += 10.0;
    } else {
        const int endIdx = std::min(static_cast<int>(allTps.size()), rowStart + rowCount);
        for (int idx = rowStart; idx < endIdx; ++idx) {
            const auto& tp = allTps[static_cast<size_t>(idx)];
            const auto metrics = cam::ToolpathMetricsCalculator::calculateToolpathMetrics(
                tp, rapidRate, 1.0, kinematics);
            const QColor tpCol = resolveToolpathColor(tp);

            QStringList cells;
            if (opts.clientMode) {
                const double depthSpan = std::abs(tp.targetDepth - tp.startDepth);
                cells << QString::number(idx + 1)
                      << QString::fromStdString(tp.name)
                      << translatedStrategyName(tp.strategy)
                      << formatUnitLength(depthSpan, settings)
                      << (tp.isCalculated ? SheetPrintEngine::tr("Ready for Approval") : SheetPrintEngine::tr("Pending"));
            } else {
                const QString toolLabel = QStringLiteral("%1 (%2)")
                    .arg(QString::fromStdString(tp.tool.name))
                    .arg(formatUnitLength(tp.tool.diameter, settings));
                const QString depthLabel = QStringLiteral("%1 -> %2")
                    .arg(settings.toDisplay(tp.startDepth), 0, 'f', 1)
                    .arg(formatUnitLength(tp.targetDepth, settings));
                const QString feedLabel = QStringLiteral("%1 / %2")
                    .arg(settings.data().displayUnit == core::Unit::Inches
                             ? QString::number(tp.feedRate / 25.4, 'f', 1)
                             : QString::number(tp.feedRate, 'f', 0))
                    .arg(settings.data().displayUnit == core::Unit::Inches
                             ? QString::number(tp.plungeRate / 25.4, 'f', 1)
                             : QString::number(tp.plungeRate, 'f', 0));
                cells << QString::number(idx + 1)
                      << QString::fromStdString(tp.name)
                      << translatedStrategyName(tp.strategy)
                      << toolLabel
                      << depthLabel
                      << feedLabel
                      << QString::number(static_cast<int>(std::lround(tp.spindleSpeed)))
                      << (tp.isCalculated ? QString::fromStdString(metrics.formattedUnitTime)
                                          : SheetPrintEngine::tr("Pending"));
            }

            cx = tableX;
            for (size_t c = 0; c < cols.size(); ++c) {
                const double cw = tableW * cols[c].weight;
                QRectF cellU = uRect(cx + 1.2, curY, cw - 2.4, rowH);
                if (c == 1) {
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(tpCol);
                    painter.drawRoundedRect(uRect(cx + 1.2, curY + 1.8, 2.0, 2.0), u(0.4), u(0.4));
                    cellU.setLeft(u(cx + 4.0));
                }
                painter.setPen(QColor(15, 23, 42));
                painter.setFont(makeMmFont(2.05, c == 1));
                const QFontMetricsF fm(painter.font());
                const QString elided = fm.elidedText(cells[static_cast<int>(c)], Qt::ElideRight, cellU.width());
                painter.drawText(cellU, cols[c].align, elided);
                cx += cw;
            }

            painter.setPen(QPen(QColor(226, 232, 240), 1.6));
            painter.drawLine(QPointF(u(tableX), u(curY + rowH)), QPointF(u(tableX + tableW), u(curY + rowH)));
            curY += rowH;
        }
    }

    if (opts.clientMode && curY + 8.5 <= boxMm.bottom() - 1.5) {
        const QRectF appU = uRect(tableX, curY + 2.0, tableW, 6.2);
        painter.setPen(QPen(QColor(148, 163, 184), 2.0, Qt::DashLine));
        painter.setBrush(QColor(248, 250, 252));
        painter.drawRoundedRect(appU, u(0.8), u(0.8));
        painter.setPen(QColor(51, 65, 85));
        painter.setFont(makeMmFont(2.0, false));
        painter.drawText(
            uRect(tableX + 2.0, curY + 2.0, tableW - 4.0, 6.2),
            Qt::AlignLeft | Qt::AlignVCenter,
            SheetPrintEngine::tr("Final Dimensions: %1   |   Client Approval: ________________________   Date: ___/___/_____")
                .arg(formatStockSummary(doc.stock(), settings))
        );
    }
}

void renderHeader(
    QPainter& painter,
    const QRectF& headerMm,
    const PrintPageSpec& page,
    const core::ProjectDocument& doc,
    const PrintSheetOptions& opts
) {
    const auto& settings = core::AppSettings::instance();
    const QString title = opts.documentTitle.trimmed().isEmpty()
        ? doc.displayName()
        : opts.documentTitle.trimmed();

    QString sub = SheetPrintEngine::tr("Stock: %1 · XY Origin: %2 · Z-Zero: %3")
        .arg(formatStockSummary(doc.stock(), settings))
        .arg(originDisplayName(doc.stock().origin))
        .arg(zZeroDisplayName(doc.stock().zZero));
    if (!opts.clientName.trimmed().isEmpty()) {
        sub += SheetPrintEngine::tr(" · Client: %1").arg(opts.clientName.trimmed());
    }

    painter.setPen(QColor(15, 23, 42));
    painter.setFont(makeMmFont(3.5, true));
    painter.drawText(uRect(headerMm.x(), headerMm.y(), headerMm.width() * 0.68, 5.2),
                     Qt::AlignLeft | Qt::AlignVCenter, title);

    painter.setPen(QColor(71, 85, 105));
    painter.setFont(makeMmFont(2.2, false));
    painter.drawText(uRect(headerMm.x(), headerMm.y() + 5.2, headerMm.width() * 0.68, 4.2),
                     Qt::AlignLeft | Qt::AlignVCenter, sub);

    // Right side: page tag & scale badge
    painter.setPen(QColor(51, 65, 85));
    painter.setFont(makeMmFont(2.15, false));
    painter.drawText(uRect(headerMm.x() + headerMm.width() * 0.68, headerMm.y(), headerMm.width() * 0.32, 4.6),
                     Qt::AlignRight | Qt::AlignVCenter, page.headerTag);

    const QFont badgeFont = makeMmFont(2.15, true);
    painter.setFont(badgeFont);
    QFontMetricsF fm(badgeFont);
    const double badgeW = std::min(headerMm.width() * 0.32, fm.horizontalAdvance(page.scaleBadge) / kUnitsPerMm + 4.4);
    const QRectF badgeU = uRect(headerMm.right() - badgeW, headerMm.y() + 4.8, badgeW, 4.5);
    painter.setPen(QPen(QColor(203, 213, 225), 2.0));
    painter.setBrush(QColor(241, 245, 249));
    painter.drawRoundedRect(badgeU, u(0.8), u(0.8));
    painter.setPen(QColor(15, 23, 42));
    painter.drawText(badgeU, Qt::AlignCenter, page.scaleBadge);

    painter.setPen(QPen(QColor(30, 41, 59), 3.2));
    painter.drawLine(QPointF(u(headerMm.x()), u(headerMm.bottom())),
                     QPointF(u(headerMm.right()), u(headerMm.bottom())));
}

void renderFooter(
    QPainter& painter,
    const QRectF& footerMm,
    int pageIndex,
    int totalPages,
    const PrintSheetOptions& opts,
    const QDate& printDate
) {
    painter.setPen(QPen(QColor(203, 213, 225), 2.0));
    painter.drawLine(QPointF(u(footerMm.x()), u(footerMm.y())),
                     QPointF(u(footerMm.right()), u(footerMm.y())));

    const QPixmap& logo = footerBrandLogo();
    double logoDrawW = 0.0;
    const double logoDrawH = 3.6;
    if (!logo.isNull() && logo.height() > 0) {
        logoDrawW = logoDrawH * (static_cast<double>(logo.width()) / static_cast<double>(logo.height()));
    }

    const QString pageMeta = SheetPrintEngine::tr("%1 · Page %2 of %3")
        .arg(printDate.toString(QStringLiteral("yyyy-MM-dd")))
        .arg(pageIndex + 1)
        .arg(std::max(1, totalPages));

    painter.setFont(makeMmFont(2.05, false));
    QFontMetricsF fm(painter.font());
    const double metaW = fm.horizontalAdvance(pageMeta) / kUnitsPerMm + 2.0;
    const double rightReserve = metaW + (logoDrawW > 0.0 ? logoDrawW + 3.5 : 0.0);

    const QString notesStr = opts.workshopNotes.trimmed().isEmpty()
        ? SheetPrintEngine::tr("Notes: —")
        : SheetPrintEngine::tr("Notes: %1").arg(opts.workshopNotes.trimmed());
    const QRectF notesRect = uRect(footerMm.x(), footerMm.y() + 1.0,
                                   std::max(10.0, footerMm.width() - rightReserve - 3.0),
                                   footerMm.height() - 1.0);
    painter.setPen(QColor(71, 85, 105));
    painter.drawText(notesRect, Qt::AlignLeft | Qt::AlignVCenter,
                     fm.elidedText(notesStr, Qt::ElideRight, notesRect.width()));

    const double metaX = footerMm.right() - (logoDrawW > 0.0 ? logoDrawW + 2.5 : 0.0) - metaW;
    painter.drawText(uRect(metaX, footerMm.y() + 1.0, metaW, footerMm.height() - 1.0),
                     Qt::AlignRight | Qt::AlignVCenter, pageMeta);

    if (logoDrawW > 0.0) {
        painter.save();
        painter.setOpacity(0.68);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const double lx = footerMm.right() - logoDrawW;
        const double ly = footerMm.y() + 1.0 + (footerMm.height() - 1.0 - logoDrawH) * 0.5;
        painter.drawPixmap(uRect(lx, ly, logoDrawW, logoDrawH), logo, QRectF(logo.rect()));
        painter.restore();
    }
}

} // namespace

void PrintSheetOptions::loadFromSettings() {
    QSettings s = core::AppSettings::createSettings();
    s.beginGroup(QStringLiteral("Print"));
    include2DVectors    = s.value(QStringLiteral("include2DVectors"), true).toBool();
    vectorColorMode     = static_cast<PrintVectorColorMode>(s.value(QStringLiteral("vectorColorMode"), 0).toInt());
    showStockAndOrigin  = s.value(QStringLiteral("showStockAndOrigin"), true).toBool();
    includeBitmaps      = s.value(QStringLiteral("includeBitmaps"), false).toBool();
    include2DToolpaths  = s.value(QStringLiteral("include2DToolpaths"), true).toBool();
    showToolpathLegend  = s.value(QStringLiteral("showToolpathLegend"), true).toBool();
    include3DSnapshot   = s.value(QStringLiteral("include3DSnapshot"), true).toBool();
    includeSummary      = s.value(QStringLiteral("includeSummary"), true).toBool();
    clientMode          = s.value(QStringLiteral("clientMode"), false).toBool();
    scaleMode           = static_cast<PrintScaleMode>(s.value(QStringLiteral("scaleMode"), 0).toInt());
    composition         = static_cast<PrintCompositionMode>(s.value(QStringLiteral("composition"), 0).toInt());
    tileOverlapMm       = s.value(QStringLiteral("tileOverlapMm"), 5.0).toDouble();
    showCropMarks       = s.value(QStringLiteral("showCropMarks"), true).toBool();
    paperSize           = static_cast<PrintPaperSize>(s.value(QStringLiteral("paperSize"), 0).toInt());
    orientation         = static_cast<QPageLayout::Orientation>(
        s.value(QStringLiteral("orientation"), static_cast<int>(QPageLayout::Landscape)).toInt());
    marginMm            = s.value(QStringLiteral("marginMm"), 10.0).toDouble();
    s.endGroup();
}

void PrintSheetOptions::saveToSettings() const {
    QSettings s = core::AppSettings::createSettings();
    s.beginGroup(QStringLiteral("Print"));
    s.setValue(QStringLiteral("include2DVectors"), include2DVectors);
    s.setValue(QStringLiteral("vectorColorMode"), static_cast<int>(vectorColorMode));
    s.setValue(QStringLiteral("showStockAndOrigin"), showStockAndOrigin);
    s.setValue(QStringLiteral("includeBitmaps"), includeBitmaps);
    s.setValue(QStringLiteral("include2DToolpaths"), include2DToolpaths);
    s.setValue(QStringLiteral("showToolpathLegend"), showToolpathLegend);
    s.setValue(QStringLiteral("include3DSnapshot"), include3DSnapshot);
    s.setValue(QStringLiteral("includeSummary"), includeSummary);
    s.setValue(QStringLiteral("clientMode"), clientMode);
    s.setValue(QStringLiteral("scaleMode"), static_cast<int>(scaleMode));
    s.setValue(QStringLiteral("composition"), static_cast<int>(composition));
    s.setValue(QStringLiteral("tileOverlapMm"), tileOverlapMm);
    s.setValue(QStringLiteral("showCropMarks"), showCropMarks);
    s.setValue(QStringLiteral("paperSize"), static_cast<int>(paperSize));
    s.setValue(QStringLiteral("orientation"), static_cast<int>(orientation));
    s.setValue(QStringLiteral("marginMm"), marginMm);
    s.endGroup();
}

QSizeF SheetPrintEngine::paperDimensionsMm(PrintPaperSize size, QPageLayout::Orientation orient) {
    double w = 210.0;
    double h = 297.0;
    switch (size) {
        case PrintPaperSize::A4:     w = 210.0;   h = 297.0;   break;
        case PrintPaperSize::A3:     w = 297.0;   h = 420.0;   break;
        case PrintPaperSize::Letter: w = 215.9;   h = 279.4;   break;
    }
    return (orient == QPageLayout::Landscape) ? QSizeF(h, w) : QSizeF(w, h);
}

QPageSize::PageSizeId SheetPrintEngine::toQtPageSize(PrintPaperSize size) {
    switch (size) {
        case PrintPaperSize::A4:     return QPageSize::A4;
        case PrintPaperSize::A3:     return QPageSize::A3;
        case PrintPaperSize::Letter: return QPageSize::Letter;
    }
    return QPageSize::A4;
}

PrintTileGrid SheetPrintEngine::computeTileGrid(
    const core::StockMaterial& stock,
    const PrintSheetOptions& opts
) {
    const QSizeF paperMm = paperDimensionsMm(opts.paperSize, opts.orientation);
    const double printableW = std::max(20.0, paperMm.width() - 2.0 * opts.marginMm);
    const double printableH = std::max(20.0, paperMm.height() - 2.0 * opts.marginMm - kSingleSheetReservedHF);

    const core::BoundingBox2D sb = stock.physicalBounds();
    const double stockW = sb.isValid ? std::max(1.0, sb.width()) : std::max(1.0, stock.width);
    const double stockH = sb.isValid ? std::max(1.0, sb.height()) : std::max(1.0, stock.height);
    const core::Point2D stockCenter = sb.isValid ? sb.center() : core::Point2D(0.0, 0.0);

    const double overlap = std::clamp(opts.tileOverlapMm, 0.0, std::min(printableW, printableH) * 0.45);
    const double stepX = std::max(10.0, printableW - overlap);
    const double stepY = std::max(10.0, printableH - overlap);

    int cols = 1;
    if (stockW > printableW + 1e-4) {
        cols = std::max(1, static_cast<int>(std::ceil((stockW - overlap - 1e-6) / stepX)));
    }
    int rows = 1;
    if (stockH > printableH + 1e-4) {
        rows = std::max(1, static_cast<int>(std::ceil((stockH - overlap - 1e-6) / stepY)));
    }

    const double totalGridW = (cols - 1) * stepX + printableW;
    const double totalGridH = (rows - 1) * stepY + printableH;
    const double startX = stockCenter.x - totalGridW * 0.5;
    const double topY = stockCenter.y + totalGridH * 0.5;

    PrintTileGrid grid;
    grid.cols = cols;
    grid.rows = rows;
    grid.tileAreaWidthMm = printableW;
    grid.tileAreaHeightMm = printableH;
    grid.tiles.reserve(static_cast<size_t>(cols * rows));

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const double minX = startX + c * stepX;
            const double maxY = topY - r * stepY;
            const double minY = maxY - printableH;
            PrintTileInfo ti;
            ti.row = r;
            ti.col = c;
            ti.rows = rows;
            ti.cols = cols;
            ti.worldRectMm = QRectF(minX, minY, printableW, printableH);
            grid.tiles.push_back(ti);
        }
    }
    return grid;
}

double SheetPrintEngine::computeFitScaleRatio(
    const core::StockMaterial& stock,
    const PrintSheetOptions& opts
) {
    const QSizeF paperMm = paperDimensionsMm(opts.paperSize, opts.orientation);
    const double printableW = std::max(20.0, paperMm.width() - 2.0 * opts.marginMm);
    const double printableH = std::max(20.0, paperMm.height() - 2.0 * opts.marginMm - kSingleSheetReservedHF);
    const bool has2D = opts.include2DVectors || opts.include2DToolpaths;

    double availW = printableW - 6.0;
    double availH = printableH - 12.0;
    if (opts.scaleMode == PrintScaleMode::FitToPage && opts.composition == PrintCompositionMode::SingleSummarySheet) {
        if (has2D && opts.include3DSnapshot) {
            availW = (printableW - 4.0) * 0.5 - 6.0;
        }
        if (opts.includeSummary) {
            availH = (printableH - 3.0) * 0.54 - 12.0;
        }
    }

    const core::BoundingBox2D sb = stock.physicalBounds();
    const double stockW = (sb.isValid ? sb.width() : stock.width) + 8.0;
    const double stockH = (sb.isValid ? sb.height() : stock.height) + 8.0;
    const double sx = std::max(0.01, availW) / std::max(1.0, stockW);
    const double sy = std::max(0.01, availH) / std::max(1.0, stockH);
    const double scale = std::min(sx, sy);
    return 1.0 / std::max(scale, 0.01);
}

std::vector<PrintPageSpec> SheetPrintEngine::buildPages(
    const core::ProjectDocument& doc,
    const PrintSheetOptions& opts
) {
    std::vector<PrintPageSpec> pages;
    const bool has2D = opts.include2DVectors || opts.include2DToolpaths;
    const bool hasAny = has2D || opts.include3DSnapshot || opts.includeSummary;
    if (!hasAny) {
        return pages;
    }

    const int totalTps = static_cast<int>(doc.toolpaths().size());
    const QString fitScaleTxt = has2D
        ? SheetPrintEngine::tr("Scale 1:%1 (Fit)").arg(computeFitScaleRatio(doc.stock(), opts), 0, 'f', 2)
        : SheetPrintEngine::tr("Visual Sheet");

    auto appendSummaryOverflow = [&](int startRow) {
        constexpr int kRowsPerFullPage = 16;
        int cur = startRow;
        while (cur < totalTps) {
            const int take = std::min(kRowsPerFullPage, totalTps - cur);
            PrintPageSpec pg;
            pg.kind = PrintPageKind::SummaryTable;
            pg.label = SheetPrintEngine::tr("Summary (Cont.)");
            pg.headerTag = opts.clientMode ? SheetPrintEngine::tr("Client Specification") : SheetPrintEngine::tr("Job & Toolpath Summary");
            pg.scaleBadge = opts.clientMode ? SheetPrintEngine::tr("Client Spec") : SheetPrintEngine::tr("CNC Job Sheet");
            pg.summaryRowStart = cur;
            pg.summaryRowCount = take;
            pages.push_back(pg);
            cur += take;
        }
    };

    if (opts.scaleMode == PrintScaleMode::FitToPage) {
        if (opts.composition == PrintCompositionMode::SingleSummarySheet) {
            constexpr int kRowsCompact = 5;
            PrintPageSpec pg;
            pg.kind = PrintPageKind::SummarySingle;
            pg.label = SheetPrintEngine::tr("Summary Sheet");
            pg.headerTag = opts.clientMode ? SheetPrintEngine::tr("Client Approval Sheet") : SheetPrintEngine::tr("Workshop Job Sheet");
            pg.scaleBadge = fitScaleTxt;
            pg.summaryRowStart = 0;
            pg.summaryRowCount = (has2D || opts.include3DSnapshot) ? std::min(totalTps, kRowsCompact) : std::min(totalTps, 16);
            pages.push_back(pg);

            if (opts.includeSummary && totalTps > pg.summaryRowCount) {
                appendSummaryOverflow(pg.summaryRowCount);
            }
        } else {
            if (has2D) {
                PrintPageSpec pg;
                pg.kind = PrintPageKind::Vectors2D;
                pg.label = SheetPrintEngine::tr("2D Drawing");
                pg.headerTag = SheetPrintEngine::tr("2D Vector Drawing");
                pg.scaleBadge = fitScaleTxt;
                pages.push_back(pg);
            }
            if (opts.include3DSnapshot) {
                PrintPageSpec pg;
                pg.kind = PrintPageKind::Snapshot3D;
                pg.label = SheetPrintEngine::tr("3D Snapshot");
                pg.headerTag = SheetPrintEngine::tr("3D Model Snapshot");
                pg.scaleBadge = SheetPrintEngine::tr("3D Perspective View");
                pages.push_back(pg);
            }
            if (opts.includeSummary) {
                constexpr int kRowsPerFullPage = 16;
                PrintPageSpec pg;
                pg.kind = PrintPageKind::SummaryTable;
                pg.label = SheetPrintEngine::tr("Summary");
                pg.headerTag = opts.clientMode ? SheetPrintEngine::tr("Client Specification") : SheetPrintEngine::tr("Job & Toolpath Summary");
                pg.scaleBadge = opts.clientMode ? SheetPrintEngine::tr("Client Spec") : SheetPrintEngine::tr("CNC Job Sheet");
                pg.summaryRowStart = 0;
                pg.summaryRowCount = std::min(totalTps, kRowsPerFullPage);
                pages.push_back(pg);
                if (totalTps > kRowsPerFullPage) {
                    appendSummaryOverflow(kRowsPerFullPage);
                }
            }
        }
    } else {
        // Real Scale 1:1 (Workshop Template)
        if (has2D) {
            const PrintTileGrid grid = computeTileGrid(doc.stock(), opts);
            for (const auto& ti : grid.tiles) {
                PrintPageSpec pg;
                pg.kind = PrintPageKind::Tile1To1;
                pg.label = SheetPrintEngine::tr("Tile (%1,%2)").arg(ti.row + 1).arg(ti.col + 1);
                pg.headerTag = SheetPrintEngine::tr("Workshop Template · Tile (%1,%2) of %3x%4")
                    .arg(ti.row + 1).arg(ti.col + 1).arg(ti.rows).arg(ti.cols);
                pg.scaleBadge = SheetPrintEngine::tr("1:1 EXACT (1mm=1mm)");
                pg.tile = ti;
                pages.push_back(pg);
            }
        }
        if (opts.include3DSnapshot) {
            PrintPageSpec pg;
            pg.kind = PrintPageKind::Snapshot3D;
            pg.label = SheetPrintEngine::tr("3D Snapshot");
            pg.headerTag = SheetPrintEngine::tr("3D Model Snapshot");
            pg.scaleBadge = SheetPrintEngine::tr("3D Reference View");
            pages.push_back(pg);
        }
        if (opts.includeSummary) {
            constexpr int kRowsPerFullPage = 16;
            PrintPageSpec pg;
            pg.kind = PrintPageKind::SummaryTable;
            pg.label = SheetPrintEngine::tr("Summary");
            pg.headerTag = opts.clientMode ? SheetPrintEngine::tr("Client Specification") : SheetPrintEngine::tr("Job & Toolpath Summary");
            pg.scaleBadge = opts.clientMode ? SheetPrintEngine::tr("Client Spec") : SheetPrintEngine::tr("CNC Job Sheet");
            pg.summaryRowStart = 0;
            pg.summaryRowCount = std::min(totalTps, kRowsPerFullPage);
            pages.push_back(pg);
            if (totalTps > kRowsPerFullPage) {
                appendSummaryOverflow(kRowsPerFullPage);
            }
        }
    }

    return pages;
}

void SheetPrintEngine::renderPage(
    QPainter& painter,
    const QRectF& targetRectPx,
    int pageIndex,
    const std::vector<PrintPageSpec>& pages,
    const core::ProjectDocument& doc,
    const PrintSheetOptions& opts,
    const QImage& snapshot3D,
    const QDate& printDate
) {
    const QSizeF paperMm = paperDimensionsMm(opts.paperSize, opts.orientation);
    const double pxPerMm = std::min(
        targetRectPx.width() / std::max(1.0, paperMm.width()),
        targetRectPx.height() / std::max(1.0, paperMm.height())
    );

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.translate(targetRectPx.topLeft());
    painter.scale(pxPerMm / kUnitsPerMm, pxPerMm / kUnitsPerMm);

    // Pure white paper background regardless of active UI theme
    painter.fillRect(uRect(0.0, 0.0, paperMm.width(), paperMm.height()), Qt::white);

    if (pages.empty() || pageIndex < 0 || pageIndex >= static_cast<int>(pages.size())) {
        painter.setPen(QColor(100, 116, 139));
        painter.setFont(makeMmFont(3.5, false));
        painter.drawText(uRect(0.0, 0.0, paperMm.width(), paperMm.height()), Qt::AlignCenter,
                         SheetPrintEngine::tr("Select at least one section on the left to preview the sheet."));
        painter.restore();
        return;
    }

    const PrintPageSpec& page = pages[static_cast<size_t>(pageIndex)];
    const double m = std::max(2.0, opts.marginMm);
    const double cw = std::max(20.0, paperMm.width() - 2.0 * m);
    const double ch = std::max(20.0, paperMm.height() - 2.0 * m);

    const QRectF headerRect(m, m, cw, kCompactHeaderMm);
    const QRectF footerRect(m, m + ch - kCompactFooterMm, cw, kCompactFooterMm);
    const QRectF bodyRect(m, m + kCompactHeaderMm + 2.0, cw, std::max(10.0, ch - kSingleSheetReservedHF));

    renderHeader(painter, headerRect, page, doc, opts);

    switch (page.kind) {
        case PrintPageKind::SummarySingle: {
            const bool has2D = opts.include2DVectors || opts.include2DToolpaths;
            const bool hasVisual = has2D || opts.include3DSnapshot;
            if (hasVisual && opts.includeSummary) {
                const double visH = bodyRect.height() * 0.56;
                const QRectF visRect(bodyRect.x(), bodyRect.y(), bodyRect.width(), visH);
                if (has2D && opts.include3DSnapshot) {
                    const double halfW = (visRect.width() - 3.0) * 0.5;
                    render2DPanel(painter, QRectF(visRect.x(), visRect.y(), halfW, visH), doc, opts);
                    render3DPanel(painter, QRectF(visRect.x() + halfW + 3.0, visRect.y(), halfW, visH), snapshot3D);
                } else if (has2D) {
                    render2DPanel(painter, visRect, doc, opts);
                } else {
                    render3DPanel(painter, visRect, snapshot3D);
                }
                const QRectF sumRect(bodyRect.x(), bodyRect.y() + visH + 2.5,
                                     bodyRect.width(), bodyRect.height() - visH - 2.5);
                renderSummaryPanel(painter, sumRect, doc, opts, page.summaryRowStart, page.summaryRowCount);
            } else if (hasVisual) {
                if (has2D && opts.include3DSnapshot) {
                    const double halfW = (bodyRect.width() - 3.0) * 0.5;
                    render2DPanel(painter, QRectF(bodyRect.x(), bodyRect.y(), halfW, bodyRect.height()), doc, opts);
                    render3DPanel(painter, QRectF(bodyRect.x() + halfW + 3.0, bodyRect.y(), halfW, bodyRect.height()), snapshot3D);
                } else if (has2D) {
                    render2DPanel(painter, bodyRect, doc, opts);
                } else {
                    render3DPanel(painter, bodyRect, snapshot3D);
                }
            } else if (opts.includeSummary) {
                renderSummaryPanel(painter, bodyRect, doc, opts, page.summaryRowStart, page.summaryRowCount);
            }
            break;
        }
        case PrintPageKind::Vectors2D:
            render2DPanel(painter, bodyRect, doc, opts);
            break;
        case PrintPageKind::Tile1To1:
            painter.setPen(QPen(QColor(148, 163, 184), 2.0, Qt::DashLine));
            painter.setBrush(Qt::white);
            painter.drawRect(uRect(bodyRect.x(), bodyRect.y(), bodyRect.width(), bodyRect.height()));
            render2DContent(painter, bodyRect, page.tile.worldRectMm, true, doc, opts);
            renderCropMarksAndMinimap(painter, bodyRect, page.tile, opts);
            break;
        case PrintPageKind::Snapshot3D:
            render3DPanel(painter, bodyRect, snapshot3D);
            break;
        case PrintPageKind::SummaryTable:
            renderSummaryPanel(painter, bodyRect, doc, opts, page.summaryRowStart, page.summaryRowCount);
            break;
    }

    renderFooter(painter, footerRect, pageIndex, static_cast<int>(pages.size()), opts, printDate);
    painter.restore();
}

void SheetPrintEngine::configurePrinter(QPrinter& printer, const PrintSheetOptions& opts) {
    QPageLayout layout(
        QPageSize(toQtPageSize(opts.paperSize)),
        opts.orientation,
        QMarginsF(0.0, 0.0, 0.0, 0.0),
        QPageLayout::Millimeter
    );
    printer.setPageLayout(layout);
    printer.setFullPage(true);
}

bool SheetPrintEngine::exportPdf(
    const QString& filePath,
    const core::ProjectDocument& doc,
    const PrintSheetOptions& opts,
    const QImage& snapshot3D,
    QString* errorMessage
) {
    const auto pages = buildPages(doc, opts);
    if (pages.empty()) {
        if (errorMessage) *errorMessage = SheetPrintEngine::tr("No printable sections selected.");
        return false;
    }

    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(filePath);
    printer.setDocName(opts.documentTitle.trimmed().isEmpty() ? doc.displayName() : opts.documentTitle.trimmed());
    configurePrinter(printer, opts);

    return printToPrinter(printer, doc, opts, snapshot3D, errorMessage);
}

bool SheetPrintEngine::printToPrinter(
    QPrinter& printer,
    const core::ProjectDocument& doc,
    const PrintSheetOptions& opts,
    const QImage& snapshot3D,
    QString* errorMessage
) {
    const auto pages = buildPages(doc, opts);
    if (pages.empty()) {
        if (errorMessage) *errorMessage = SheetPrintEngine::tr("No printable sections selected.");
        return false;
    }

    QPainter painter;
    if (!painter.begin(&printer)) {
        if (errorMessage) *errorMessage = SheetPrintEngine::tr("Failed to initialize print output device.");
        return false;
    }

    const QRectF pageRectPx = printer.pageRect(QPrinter::DevicePixel);
    for (int i = 0; i < static_cast<int>(pages.size()); ++i) {
        if (i > 0 && !printer.newPage()) {
            if (errorMessage) *errorMessage = SheetPrintEngine::tr("Failed to advance to next page.");
            painter.end();
            return false;
        }
        renderPage(painter, pageRectPx, i, pages, doc, opts, snapshot3D);
    }

    painter.end();
    return true;
}

} // namespace degmill::ui
