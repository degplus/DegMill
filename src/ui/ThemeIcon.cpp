// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ThemeIcon.hpp"
#include <QFile>
#include <QBuffer>
#include <QImageReader>
#include <QMap>
#include <QMutex>
#include <QMutexLocker>

namespace degmill::ui {

static QMap<QString, QIcon> s_lightIconCache;
static QMutex s_cacheMutex;

QIcon ThemeIcon::get(const QString& resourcePath, bool isLight) {
    if (!isLight) {
        return QIcon(resourcePath);
    }

    if (!resourcePath.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
        return QIcon(resourcePath);
    }

    QMutexLocker locker(&s_cacheMutex);
    auto it = s_lightIconCache.find(resourcePath);
    if (it != s_lightIconCache.end()) {
        return it.value();
    }

    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return QIcon(resourcePath);
    }

    QByteArray data = file.readAll();
    file.close();

    // Canonical Theme Color Invariants:
    // 1. White/light strokes and shapes become crisp charcoal black (#18181B).
    // Mechanical amber (#D97724, #FF8C00) and semantic colors remain untouched.
    data.replace("#e4e4e7", "#18181b");
    data.replace("#E4E4E7", "#18181b");
    data.replace("#f4f4f5", "#18181b");
    data.replace("#F4F4F5", "#18181b");
    data.replace("#ffffff", "#18181b");
    data.replace("#FFFFFF", "#18181b");
    data.replace("\"#fff\"", "\"#18181b\"");
    data.replace("\"#FFF\"", "\"#18181b\"");
    data.replace(": #fff;", ": #18181b;");
    data.replace(":#fff;", ":#18181b;");
    data.replace(": #FFF;", ": #18181b;");
    data.replace(":#FFF;", ":#18181b;");
    data.replace("stroke: white", "stroke: #18181b");
    data.replace("stroke:white", "stroke:#18181b");
    data.replace("fill: white", "fill: #18181b");
    data.replace("fill:white", "fill:#18181b");
    data.replace("stroke=\"white\"", "stroke=\"#18181b\"");
    data.replace("fill=\"white\"", "fill=\"#18181b\"");

    // 2. Dark container/stock fills (#27272a, #202024, etc.) become subtle light surfaces (#e4e4e7)
    // Applied after white replacement so that light fills are preserved.
    data.replace("fill=\"#27272a\"", "fill=\"#e4e4e7\"");
    data.replace("fill=\"#27272A\"", "fill=\"#e4e4e7\"");
    data.replace("fill=\"#18181b\"", "fill=\"#e4e4e7\"");
    data.replace("fill=\"#18181B\"", "fill=\"#e4e4e7\"");
    data.replace("fill=\"#202023\"", "fill=\"#e4e4e7\"");
    data.replace("fill=\"#202024\"", "fill=\"#e4e4e7\"");
    data.replace("fill: #27272a", "fill: #e4e4e7");
    data.replace("fill: #27272A", "fill: #e4e4e7");

    QIcon icon;
    // Canonical DegMill sizes: 16 (menus), 20 (tree widgets), 24 (toolbars), 28 (context bar), 30 (ResponsiveToolGrid), and HiDPI 2x:
    for (int s : {16, 20, 24, 28, 30, 32, 40, 48, 60}) {
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "SVG");
        reader.setScaledSize(QSize(s, s));
        const QImage img = reader.read();
        if (!img.isNull()) {
            icon.addPixmap(QPixmap::fromImage(img));
        }
    }

    if (icon.isNull() || icon.availableSizes().isEmpty()) {
        icon = QIcon(resourcePath);
    }

    s_lightIconCache.insert(resourcePath, icon);
    return icon;
}

void ThemeIcon::clearCache() {
    // Retain cached rasterized icons in RAM for zero-latency theme switching.
}

} // namespace degmill::ui
