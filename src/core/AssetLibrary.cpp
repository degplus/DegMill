// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "core/AssetLibrary.hpp"
#include "io/LegacyArtReader.hpp"
#include "relief/StlFileIO.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPen>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace degmill::core {

namespace {

QString s_userRootOverride;

QString sanitizeFileSlug(const QString& raw) {
    QString s = raw.trimmed().toLower();
    static const QRegularExpression nonAlnum(QStringLiteral("[^a-z0-9_-]+"));
    s.replace(nonAlnum, QStringLiteral("-"));
    s.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (s.isEmpty()) s = QStringLiteral("item");
    return s;
}

QJsonObject serializeLayersToJson(
    const QString& name,
    const QString& category,
    const std::vector<VectorLayer>& layers
) {
    QJsonArray layersArray;
    for (const auto& layer : layers) {
        QJsonObject layerObj;
        layerObj[QStringLiteral("name")]    = QString::fromStdString(layer.name);
        layerObj[QStringLiteral("color")]   = QString::fromStdString(layer.color);
        layerObj[QStringLiteral("visible")] = layer.visible;
        layerObj[QStringLiteral("locked")]  = layer.locked;

        QJsonArray polylinesArray;
        for (const auto& poly : layer.polylines) {
            if (poly.pointCount() < 2) continue;
            QJsonObject polyObj;
            polyObj[QStringLiteral("closed")]  = poly.isClosed();
            polyObj[QStringLiteral("groupId")] = poly.groupId();

            QJsonArray nodesArray;
            for (const auto& node : poly.nodes()) {
                QJsonObject nodeObj;
                nodeObj[QStringLiteral("x")]      = node.point.x;
                nodeObj[QStringLiteral("y")]      = node.point.y;
                nodeObj[QStringLiteral("type")]   = static_cast<int>(node.type);
                nodeObj[QStringLiteral("hasIn")]  = node.hasHandleIn;
                nodeObj[QStringLiteral("hxIn")]   = node.handleIn.x;
                nodeObj[QStringLiteral("hyIn")]   = node.handleIn.y;
                nodeObj[QStringLiteral("hasOut")] = node.hasHandleOut;
                nodeObj[QStringLiteral("hxOut")]  = node.handleOut.x;
                nodeObj[QStringLiteral("hyOut")]  = node.handleOut.y;
                nodeObj[QStringLiteral("span")]   = static_cast<int>(node.outgoingSpan);
                nodeObj[QStringLiteral("bulge")]  = node.bulge;
                nodesArray.append(nodeObj);
            }
            polyObj[QStringLiteral("nodes")] = nodesArray;
            polylinesArray.append(polyObj);
        }
        layerObj[QStringLiteral("polylines")] = polylinesArray;
        layersArray.append(layerObj);
    }

    QJsonObject root;
    root[QStringLiteral("format")]   = QStringLiteral("degmill-vector-asset");
    root[QStringLiteral("version")]  = 1;
    root[QStringLiteral("name")]     = name;
    root[QStringLiteral("category")] = category;
    root[QStringLiteral("layers")]   = layersArray;
    return root;
}

void computeLayersStats(const std::vector<VectorLayer>& layers, double& outW, double& outH, int& outCount) {
    BoundingBox2D bbox;
    outCount = 0;
    for (const auto& l : layers) {
        for (const auto& p : l.polylines) {
            bbox.expandToInclude(p.boundingBox());
            outCount++;
        }
    }
    if (bbox.isValid) {
        outW = bbox.width();
        outH = bbox.height();
    } else {
        outW = 0.0;
        outH = 0.0;
    }
}

} // namespace

void AssetLibrary::setUserLibraryRootOverride(const QString& rootDir) {
    s_userRootOverride = rootDir;
}

QString AssetLibrary::userVectorLibraryDir() {
    QString base = s_userRootOverride;
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    const QString dir = base + QStringLiteral("/vector_library");
    QDir().mkpath(dir);
    return dir;
}

QStringList AssetLibrary::defaultVectorCategories() {
    return {
        QStringLiteral("Frames & Borders"),
        QStringLiteral("Corners"),
        QStringLiteral("Flourishes & Rosettes"),
        QStringLiteral("Badges & Shields"),
        QStringLiteral("User Library")
    };
}

QStringList AssetLibrary::listVectorCategories() {
    QStringList cats = defaultVectorCategories();
    const QDir userDir(userVectorLibraryDir());
    const QStringList subdirs = userDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString& sub : subdirs) {
        if (!cats.contains(sub, Qt::CaseInsensitive)) {
            cats.append(sub);
        }
    }
    return cats;
}

bool AssetLibrary::saveDegvecFile(
    const QString& filePath,
    const QString& name,
    const QString& category,
    const std::vector<VectorLayer>& layers
) {
    QFileInfo fi(filePath);
    QDir().mkpath(fi.absolutePath());
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const QJsonObject root = serializeLayersToJson(name, category, layers);
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

bool AssetLibrary::loadDegvecFile(
    const QString& filePath,
    std::vector<VectorLayer>& outLayers,
    QString* outName,
    QString* outCategory
) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (doc.isNull() || !doc.isObject()) return false;

    const QJsonObject root = doc.object();
    const QString fmt = root.value(QStringLiteral("format")).toString();
    if (!fmt.isEmpty() && fmt != QStringLiteral("degmill-vector-asset")) {
        return false;
    }
    if (outName) *outName = root.value(QStringLiteral("name")).toString();
    if (outCategory) *outCategory = root.value(QStringLiteral("category")).toString();

    outLayers.clear();
    const QJsonArray layersArray = root.value(QStringLiteral("layers")).toArray();
    for (const auto& lv : layersArray) {
        const QJsonObject lObj = lv.toObject();
        VectorLayer layer;
        layer.name    = lObj.value(QStringLiteral("name")).toString(QStringLiteral("Vector")).toStdString();
        layer.color   = lObj.value(QStringLiteral("color")).toString(QStringLiteral("#000000")).toStdString();
        layer.visible = lObj.value(QStringLiteral("visible")).toBool(true);
        layer.locked  = lObj.value(QStringLiteral("locked")).toBool(false);

        const QJsonArray polys = lObj.value(QStringLiteral("polylines")).toArray();
        for (const auto& pv : polys) {
            const QJsonObject pObj = pv.toObject();
            Polyline poly;
            poly.setClosed(pObj.value(QStringLiteral("closed")).toBool(false));
            poly.setGroupId(pObj.value(QStringLiteral("groupId")).toInt(0));

            const QJsonArray nodes = pObj.value(QStringLiteral("nodes")).toArray();
            for (const auto& nv : nodes) {
                const QJsonObject nObj = nv.toObject();
                Node2D node;
                node.point.x      = nObj.value(QStringLiteral("x")).toDouble(0.0);
                node.point.y      = nObj.value(QStringLiteral("y")).toDouble(0.0);
                node.type         = static_cast<NodeType>(nObj.value(QStringLiteral("type")).toInt(0));
                node.hasHandleIn  = nObj.value(QStringLiteral("hasIn")).toBool(false);
                node.handleIn.x   = nObj.value(QStringLiteral("hxIn")).toDouble(0.0);
                node.handleIn.y   = nObj.value(QStringLiteral("hyIn")).toDouble(0.0);
                node.hasHandleOut = nObj.value(QStringLiteral("hasOut")).toBool(false);
                node.handleOut.x  = nObj.value(QStringLiteral("hxOut")).toDouble(0.0);
                node.handleOut.y  = nObj.value(QStringLiteral("hyOut")).toDouble(0.0);
                node.outgoingSpan = static_cast<SegmentType>(nObj.value(QStringLiteral("span")).toInt(0));
                node.bulge        = nObj.value(QStringLiteral("bulge")).toDouble(0.0);
                if (std::abs(node.bulge) > 1e-6) {
                    node.outgoingSpan = SegmentType::Arc;
                }
                poly.addNode(node);
            }
            if (poly.pointCount() >= 2) {
                layer.polylines.push_back(std::move(poly));
            }
        }
        if (!layer.polylines.empty()) {
            outLayers.push_back(std::move(layer));
        }
    }
    return !outLayers.empty();
}

bool AssetLibrary::loadVectorItem(
    const VectorLibraryItem& item,
    geometry::VectorImportUnitMode unitMode,
    Unit fallbackUnit,
    std::vector<VectorLayer>& outLayers
) {
    if (item.format == QStringLiteral("DEGVEC")) {
        return loadDegvecFile(item.filePath, outLayers);
    }
    geometry::CadImportOptions opts;
    opts.defaultUnit = fallbackUnit;
    opts.unitMode = unitMode;
    opts.joinLinesIntoPolylines = true;
    if (item.format == QStringLiteral("SVG")) {
        return geometry::CadFileIO::importSVG(item.filePath.toStdString(), outLayers, opts);
    }
    if (item.format == QStringLiteral("DXF")) {
        return geometry::CadFileIO::importDXF(item.filePath.toStdString(), outLayers, opts);
    }
    return false;
}

std::vector<VectorLibraryItem> AssetLibrary::scanVectorLibrary() {
    std::vector<VectorLibraryItem> items;

    auto appendFile = [&](const QString& filePath, const QString& defaultCat, bool builtIn) {
        const QFileInfo fi(filePath);
        const QString ext = fi.suffix().toLower();
        if (ext != QStringLiteral("degvec") && ext != QStringLiteral("svg") && ext != QStringLiteral("dxf")) {
            return;
        }
        VectorLibraryItem item;
        item.filePath = filePath;
        item.isBuiltIn = builtIn;
        item.id = filePath;
        item.name = fi.completeBaseName();
        item.category = defaultCat;

        std::vector<VectorLayer> layers;
        if (ext == QStringLiteral("degvec")) {
            item.format = QStringLiteral("DEGVEC");
            QString jsonName, jsonCat;
            if (!loadDegvecFile(filePath, layers, &jsonName, &jsonCat)) return;
            if (!jsonName.isEmpty()) item.name = jsonName;
            if (builtIn && !jsonCat.isEmpty()) item.category = jsonCat;
        } else if (ext == QStringLiteral("svg")) {
            item.format = QStringLiteral("SVG");
            const auto meta = geometry::CadFileIO::inspectVectorFile(filePath.toStdString());
            const double scale = geometry::CadFileIO::unitModeToMmScale(geometry::VectorImportUnitMode::Auto, meta);
            item.widthMm = meta.rawWidthMm * scale;
            item.heightMm = meta.rawHeightMm * scale;
            item.contourCount = meta.contourCount;
            items.push_back(std::move(item));
            return;
        } else {
            item.format = QStringLiteral("DXF");
            const auto meta = geometry::CadFileIO::inspectVectorFile(filePath.toStdString());
            const double scale = geometry::CadFileIO::unitModeToMmScale(geometry::VectorImportUnitMode::Auto, meta);
            item.widthMm = meta.rawWidthMm * scale;
            item.heightMm = meta.rawHeightMm * scale;
            item.contourCount = meta.contourCount;
            items.push_back(std::move(item));
            return;
        }

        computeLayersStats(layers, item.widthMm, item.heightMm, item.contourCount);
        items.push_back(std::move(item));
    };

    // 1. Built-in Qt resource vectors
    QDirIterator builtInIt(QStringLiteral(":/library/vectors"), QDir::Files, QDirIterator::Subdirectories);
    while (builtInIt.hasNext()) {
        const QString resPath = builtInIt.next();
        const QString relDir = QFileInfo(resPath).dir().dirName();
        const QString cat = (relDir == QStringLiteral("vectors")) ? QStringLiteral("Frames & Borders") : relDir;
        appendFile(resPath, cat, true);
    }

    // 2. Writable User Library (supports .degvec, .svg, .dxf)
    const QString userRoot = userVectorLibraryDir();
    QDirIterator userIt(userRoot, QDir::Files, QDirIterator::Subdirectories);
    while (userIt.hasNext()) {
        const QString diskPath = userIt.next();
        const QString rel = QDir(userRoot).relativeFilePath(QFileInfo(diskPath).absolutePath());
        const QString cat = (rel == QStringLiteral(".") || rel.isEmpty())
            ? QStringLiteral("User Library")
            : rel;
        appendFile(diskPath, cat, false);
    }

    std::sort(items.begin(), items.end(), [](const VectorLibraryItem& a, const VectorLibraryItem& b) {
        if (a.isBuiltIn != b.isBuiltIn) return a.isBuiltIn > b.isBuiltIn;
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return items;
}

QString AssetLibrary::saveSelectionToVectorLibrary(
    const std::vector<Polyline>& selectedPolylines,
    const QString& category,
    const QString& name
) {
    if (selectedPolylines.empty() || name.trimmed().isEmpty()) return {};

    BoundingBox2D bbox;
    for (const auto& p : selectedPolylines) {
        bbox.expandToInclude(p.boundingBox());
    }
    if (!bbox.isValid) return {};

    VectorLayer layer;
    layer.name = name.trimmed().toStdString();
    layer.color = "#000000";
    const double ox = bbox.minPoint.x;
    const double oy = bbox.minPoint.y;

    for (const auto& src : selectedPolylines) {
        if (src.pointCount() < 2) continue;
        Polyline p = src;
        for (auto& node : p.nodes()) {
            node.point.x -= ox;
            node.point.y -= oy;
            if (node.hasHandleIn) {
                node.handleIn.x -= ox;
                node.handleIn.y -= oy;
            }
            if (node.hasHandleOut) {
                node.handleOut.x -= ox;
                node.handleOut.y -= oy;
            }
        }
        layer.polylines.push_back(std::move(p));
    }
    if (layer.polylines.empty()) return {};

    const QString cleanCat = category.trimmed().isEmpty() ? QStringLiteral("User Library") : category.trimmed();
    QString targetDir = userVectorLibraryDir();
    if (cleanCat.compare(QStringLiteral("User Library"), Qt::CaseInsensitive) != 0) {
        targetDir += QStringLiteral("/") + cleanCat;
    }
    QDir().mkpath(targetDir);

    const QString slug = sanitizeFileSlug(name);
    QString outPath = targetDir + QStringLiteral("/") + slug + QStringLiteral(".degvec");
    int suffix = 2;
    while (QFileInfo::exists(outPath)) {
        outPath = targetDir + QStringLiteral("/") + slug + QStringLiteral("-%1.degvec").arg(suffix++);
    }

    if (!saveDegvecFile(outPath, name.trimmed(), cleanCat, {layer})) {
        return {};
    }
    return outPath;
}

bool AssetLibrary::createUserVectorCategory(const QString& categoryName) {
    const QString clean = categoryName.trimmed();
    if (clean.isEmpty() || clean.contains(QStringLiteral("/")) || clean.contains(QStringLiteral("\\"))) {
        return false;
    }
    return QDir().mkpath(userVectorLibraryDir() + QStringLiteral("/") + clean);
}

bool AssetLibrary::renameUserVectorItem(const QString& filePath, const QString& newName) {
    const QString clean = newName.trimmed();
    if (clean.isEmpty() || filePath.startsWith(QStringLiteral(":/"))) return false;
    const QFileInfo fi(filePath);
    if (!fi.exists()) return false;

    if (fi.suffix().compare(QStringLiteral("degvec"), Qt::CaseInsensitive) == 0) {
        std::vector<VectorLayer> layers;
        QString oldName, cat;
        if (!loadDegvecFile(filePath, layers, &oldName, &cat)) return false;
        const QString newPath = fi.absolutePath() + QStringLiteral("/") + sanitizeFileSlug(clean) + QStringLiteral(".degvec");
        if (newPath != filePath && QFileInfo::exists(newPath)) return false;
        if (!saveDegvecFile(newPath, clean, cat, layers)) return false;
        if (newPath != filePath) QFile::remove(filePath);
        return true;
    }

    const QString newPath = fi.absolutePath() + QStringLiteral("/") + clean + QStringLiteral(".") + fi.suffix();
    if (newPath == filePath || QFileInfo::exists(newPath)) return false;
    return QFile::rename(filePath, newPath);
}

bool AssetLibrary::deleteUserVectorItem(const QString& filePath) {
    if (filePath.startsWith(QStringLiteral(":/"))) return false;
    return QFile::remove(filePath);
}

QPainterPath AssetLibrary::polylineToPainterPath(const Polyline& poly) {
    QPainterPath path;
    const size_t n = poly.pointCount();
    if (n < 2) return path;

    auto toQPt = [](const Point2D& p) { return QPointF(p.x, -p.y); };

    auto appendSpan = [&](const Node2D& a, const Node2D& b) {
        if (a.outgoingSpan == SegmentType::Arc && std::abs(a.bulge) > 1e-9) {
            const auto beziers = Polyline::arcToBeziers(a.point, b.point, a.bulge);
            for (const auto& bz : beziers) {
                path.cubicTo(toQPt(bz.p1), toQPt(bz.p2), toQPt(bz.p3));
            }
        } else if (a.hasHandleOut || b.hasHandleIn) {
            const QPointF cp1 = toQPt(a.hasHandleOut ? a.handleOut : a.point);
            const QPointF cp2 = toQPt(b.hasHandleIn ? b.handleIn : b.point);
            path.cubicTo(cp1, cp2, toQPt(b.point));
        } else {
            path.lineTo(toQPt(b.point));
        }
    };

    path.moveTo(toQPt(poly.nodeAt(0).point));
    for (size_t i = 0; i + 1 < n; ++i) {
        appendSpan(poly.nodeAt(i), poly.nodeAt(i + 1));
    }
    if (poly.isClosed() && n >= 2) {
        appendSpan(poly.nodeAt(n - 1), poly.nodeAt(0));
        path.closeSubpath();
    }
    return path;
}

QPixmap AssetLibrary::renderVectorThumbnail(
    const std::vector<VectorLayer>& layers,
    const QSize& size,
    const QColor& strokeColor,
    const QColor& bgColor,
    const QRectF& stockBoundsMm,
    const QColor& stockStrokeColor
) {
    QPixmap pix(size);
    pix.fill(bgColor);

    QPainterPath combined;
    for (const auto& layer : layers) {
        for (const auto& poly : layer.polylines) {
            combined.addPath(polylineToPainterPath(poly));
        }
    }

    QRectF bounds = combined.boundingRect();
    QRectF stockQtRect;
    if (stockBoundsMm.isValid() && stockBoundsMm.width() > 0.0 && stockBoundsMm.height() > 0.0) {
        // Flip Y for Qt coordinate system
        stockQtRect = QRectF(
            stockBoundsMm.left(),
            -stockBoundsMm.bottom(),
            stockBoundsMm.width(),
            stockBoundsMm.height()
        );
        bounds = bounds.isValid() ? bounds.united(stockQtRect) : stockQtRect;
    }
    if (!bounds.isValid() || (bounds.width() < 1e-6 && bounds.height() < 1e-6)) {
        return pix;
    }

    const double pad = std::max(8.0, std::min(size.width(), size.height()) * 0.10);
    const double availW = std::max(4.0, size.width() - 2.0 * pad);
    const double availH = std::max(4.0, size.height() - 2.0 * pad);
    const double bw = std::max(1e-3, bounds.width());
    const double bh = std::max(1e-3, bounds.height());
    const double scale = std::min(availW / bw, availH / bh);

    QPainter painter(&pix);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QPointF canvasCenter(size.width() * 0.5, size.height() * 0.5);
    const QPointF boundsCenter = bounds.center();
    painter.translate(canvasCenter);
    painter.scale(scale, scale);
    painter.translate(-boundsCenter);

    if (stockQtRect.isValid()) {
        QPen stockPen(stockStrokeColor, 1.4 / scale, Qt::DashLine);
        painter.setPen(stockPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(stockQtRect);
    }

    QPen vecPen(strokeColor, 1.5 / scale, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(vecPen);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(combined);

    return pix;
}

// ---------------------------------------------------------------------------
// 3D Relief Library (Subphase 5B)
// ---------------------------------------------------------------------------

QString AssetLibrary::userReliefLibraryDir() {
    QString base = s_userRootOverride;
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    const QString dir = base + QStringLiteral("/3d_library");
    QDir().mkpath(dir);
    return dir;
}

QStringList AssetLibrary::defaultReliefCategories() {
    return {
        QStringLiteral("Coats of Arms & Shields"),
        QStringLiteral("Corners"),
        QStringLiteral("Flourishes & Rosettes"),
        QStringLiteral("Frames & Mouldings"),
        QStringLiteral("User 3D Library")
    };
}

QStringList AssetLibrary::listReliefCategories() {
    QStringList cats = defaultReliefCategories();
    const QDir userDir(userReliefLibraryDir());
    const QStringList subdirs = userDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString& sub : subdirs) {
        if (sub.startsWith(QLatin1Char('.'))) continue;
        if (!cats.contains(sub, Qt::CaseInsensitive)) {
            cats.append(sub);
        }
    }
    return cats;
}

bool AssetLibrary::loadReliefMesh(
    const ReliefLibraryItem& item,
    relief::Mesh3D& outMesh,
    std::string* errorMsg
) {
    outMesh.clear();
    bool ok = false;
    const QString fmt = item.format.toUpper();

    if (item.filePath.startsWith(QStringLiteral(":/"))) {
        QFile f(item.filePath);
        if (!f.open(QIODevice::ReadOnly)) {
            if (errorMsg) *errorMsg = "Cannot open built-in 3D asset resource.";
            return false;
        }
        const QByteArray bytes = f.readAll();
        if (fmt == QStringLiteral("OBJ")) {
            ok = relief::StlFileIO::importObjFromData(bytes.toStdString(), outMesh, errorMsg);
        } else if (fmt == QStringLiteral("STL")) {
            ok = relief::StlFileIO::importStlFromData(
                reinterpret_cast<const uint8_t*>(bytes.constData()),
                static_cast<size_t>(bytes.size()),
                outMesh,
                errorMsg
            );
        }
    } else {
        const std::string stdPath = item.filePath.toStdString();
        if (fmt == QStringLiteral("OBJ")) {
            ok = relief::StlFileIO::importObj(stdPath, outMesh, errorMsg);
        } else if (fmt == QStringLiteral("STL")) {
            ok = relief::StlFileIO::importStl(stdPath, outMesh, errorMsg);
        } else if (fmt == QStringLiteral("RLF")) {
            relief::HeightfieldMatrix hf;
            ok = io::LegacyArtReader::loadRlfFile(stdPath, hf, errorMsg);
            if (ok && !hf.empty()) {
                const auto tris = hf.exportStlTriangles(true);
                outMesh.triangles.reserve(tris.size());
                for (const auto& t : tris) {
                    outMesh.triangles.emplace_back(t[0], t[1], t[2]);
                }
            }
        }
    }

    if (ok) {
        outMesh.removeDegenerateTriangles();
        ok = !outMesh.empty();
    }
    return ok;
}

namespace {

QString reliefCacheBasePath(const QString& filePath) {
    const QString cacheDir = AssetLibrary::userReliefLibraryDir() + QStringLiteral("/.thumb_cache");
    QDir().mkpath(cacheDir);

    const QFileInfo fi(filePath);
    const QString keyInput = QStringLiteral("%1|%2|%3")
        .arg(filePath)
        .arg(fi.size())
        .arg(fi.lastModified().toMSecsSinceEpoch());
    const QByteArray hash = QCryptographicHash::hash(keyInput.toUtf8(), QCryptographicHash::Sha256).toHex();
    return cacheDir + QStringLiteral("/") + QString::fromLatin1(hash);
}

bool readReliefMetaCache(const QString& filePath, ReliefLibraryItem& item) {
    const QString metaPath = reliefCacheBasePath(filePath) + QStringLiteral(".meta.json");
    QFile f(metaPath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;
    const QJsonObject obj = doc.object();
    const int tris = obj.value(QStringLiteral("triangleCount")).toInt(0);
    if (tris <= 0) return false;
    item.widthMm = obj.value(QStringLiteral("widthMm")).toDouble(0.0);
    item.heightMm = obj.value(QStringLiteral("heightMm")).toDouble(0.0);
    item.depthMm = obj.value(QStringLiteral("depthMm")).toDouble(0.0);
    item.triangleCount = tris;
    return true;
}

void writeReliefMetaCache(const QString& filePath, double w, double h, double d, int tris) {
    if (tris <= 0) return;
    const QString metaPath = reliefCacheBasePath(filePath) + QStringLiteral(".meta.json");
    QFile f(metaPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    QJsonObject obj;
    obj[QStringLiteral("widthMm")] = w;
    obj[QStringLiteral("heightMm")] = h;
    obj[QStringLiteral("depthMm")] = d;
    obj[QStringLiteral("triangleCount")] = tris;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

QImage renderHeightfieldThumbnail(
    const relief::HeightfieldMatrix& hf,
    double minX,
    double maxX,
    double minY,
    double maxY,
    const QSize& size = QSize(160, 160)
) {
    const int W = std::max(32, size.width());
    const int H = std::max(32, size.height());
    QImage img(W, H, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    const double spanX = maxX - minX;
    const double spanY = maxY - minY;
    if (hf.width() < 2 || hf.height() < 2 || spanX < 1e-6 || spanY < 1e-6) {
        return img;
    }

    const double pad = std::max(6.0, std::min(W, H) * 0.10);
    const double scale = std::min((W - 2.0 * pad) / spanX, (H - 2.0 * pad) / spanY);
    const double cx = (minX + maxX) * 0.5;
    const double cy = (minY + maxY) * 0.5;
    const double halfW = W * 0.5;
    const double halfH = H * 0.5;

    const double lx = -0.42, ly = 0.48, lz = 0.77;
    const double llen = std::sqrt(lx * lx + ly * ly + lz * lz);
    const double Lx = lx / llen, Ly = ly / llen, Lz = lz / llen;
    const double hx = Lx, hy = Ly, hz = Lz + 1.0;
    const double hlen = std::sqrt(hx * hx + hy * hy + hz * hz);

    const double dx = hf.deltaX();
    const double dy = hf.deltaY();
    const int gxMin = std::max(0, static_cast<int>(std::floor(minX / dx)));
    const int gxMax = std::min(hf.width() - 1, static_cast<int>(std::ceil(maxX / dx)));
    const int gyMin = std::max(0, static_cast<int>(std::floor(minY / dy)));
    const int gyMax = std::min(hf.height() - 1, static_cast<int>(std::ceil(maxY / dy)));

    for (int py = 0; py < H; ++py) {
        const double wy = cy + (halfH - (py + 0.5)) / scale;
        if (wy < minY || wy > maxY) continue;
        const int gy = std::clamp(static_cast<int>(std::round(wy / dy)), gyMin, gyMax);
        const int gyU = std::min(hf.height() - 1, gy + 1);
        const int gyD = std::max(0, gy - 1);
        QRgb* rowPtr = reinterpret_cast<QRgb*>(img.scanLine(py));

        for (int px = 0; px < W; ++px) {
            const double wx = cx + ((px + 0.5) - halfW) / scale;
            if (wx < minX || wx > maxX) continue;
            const int gx = std::clamp(static_cast<int>(std::round(wx / dx)), gxMin, gxMax);
            const float z = hf.get(gx, gy);
            if (std::abs(z) < 1e-5f) continue;

            const int gxR = std::min(hf.width() - 1, gx + 1);
            const int gxL = std::max(0, gx - 1);
            const double dzdx = (hf.get(gxR, gy) - hf.get(gxL, gy)) / std::max(1e-6, (gxR - gxL) * dx);
            const double dzdy = (hf.get(gx, gyU) - hf.get(gx, gyD)) / std::max(1e-6, (gyU - gyD) * dy);
            double nx = -dzdx, ny = -dzdy, nz = 1.0;
            const double nlen = std::sqrt(nx * nx + ny * ny + nz * nz);
            nx /= nlen; ny /= nlen; nz /= nlen;

            const double diff = std::max(0.0, nx * Lx + ny * Ly + nz * Lz);
            const double ndoth = std::max(0.0, (nx * hx + ny * hy + nz * hz) / hlen);
            const double spec = std::pow(ndoth, 28.0) * 0.35;
            const double lit = std::clamp(0.24 + 0.72 * diff + spec, 0.0, 1.0);
            const int r = std::clamp(static_cast<int>(58.0 + 190.0 * lit), 0, 255);
            const int g = std::clamp(static_cast<int>(36.0 + 158.0 * lit), 0, 255);
            const int b = std::clamp(static_cast<int>(14.0 + 96.0 * lit * lit), 0, 255);
            rowPtr[px] = qRgba(r, g, b, 255);
        }
    }
    return img;
}

} // namespace

std::vector<ReliefLibraryItem> AssetLibrary::scanReliefLibrary() {
    std::vector<ReliefLibraryItem> items;

    auto appendFile = [&](const QString& filePath, const QString& defaultCat, bool builtIn) {
        const QFileInfo fi(filePath);
        if (fi.absolutePath().contains(QStringLiteral(".thumb_cache"))) return;
        const QString ext = fi.suffix().toLower();
        if (ext != QStringLiteral("obj") && ext != QStringLiteral("stl") && ext != QStringLiteral("rlf")) {
            return;
        }
        ReliefLibraryItem item;
        item.id = filePath;
        item.filePath = filePath;
        item.isBuiltIn = builtIn;
        item.format = ext.toUpper();
        item.name = fi.completeBaseName();
        item.name.replace(QLatin1Char('-'), QLatin1Char(' '));
        item.name.replace(QLatin1Char('_'), QLatin1Char(' '));
        if (!item.name.isEmpty()) {
            QStringList words = item.name.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            for (QString& w : words) {
                w[0] = w[0].toUpper();
            }
            item.name = words.join(QLatin1Char(' '));
        }
        item.category = defaultCat;

        if (readReliefMetaCache(filePath, item)) {
            items.push_back(std::move(item));
            return;
        }

        relief::Mesh3D mesh;
        if (loadReliefMesh(item, mesh)) {
            const auto bb = mesh.boundingBox();
            const auto sz = bb.size();
            item.widthMm = sz.x;
            item.heightMm = sz.y;
            item.depthMm = sz.z;
            item.triangleCount = static_cast<int>(mesh.triangleCount());
            writeReliefMetaCache(filePath, item.widthMm, item.heightMm, item.depthMm, item.triangleCount);
            const QString pngPath = reliefCacheBasePath(filePath) + QStringLiteral(".png");
            if (!QFileInfo::exists(pngPath)) {
                const QImage img = renderReliefThumbnail(mesh, QSize(160, 160));
                if (!img.isNull()) img.save(pngPath, "PNG");
            }
            items.push_back(std::move(item));
        }
    };

    // 1. Built-in Qt resource 3D reliefs (.obj)
    QDirIterator builtInIt(QStringLiteral(":/library/reliefs"), QDir::Files, QDirIterator::Subdirectories);
    while (builtInIt.hasNext()) {
        const QString resPath = builtInIt.next();
        const QString relDir = QFileInfo(resPath).dir().dirName();
        const QString cat = (relDir == QStringLiteral("reliefs")) ? QStringLiteral("Coats of Arms & Shields") : relDir;
        appendFile(resPath, cat, true);
    }

    // 2. Writable User 3D Library (.obj, .stl, .rlf)
    const QString userRoot = userReliefLibraryDir();
    QDirIterator userIt(userRoot, QDir::Files, QDirIterator::Subdirectories);
    while (userIt.hasNext()) {
        const QString diskPath = userIt.next();
        const QString rel = QDir(userRoot).relativeFilePath(QFileInfo(diskPath).absolutePath());
        const QString cat = (rel == QStringLiteral(".") || rel.isEmpty())
            ? QStringLiteral("User 3D Library")
            : rel;
        appendFile(diskPath, cat, false);
    }

    std::sort(items.begin(), items.end(), [](const ReliefLibraryItem& a, const ReliefLibraryItem& b) {
        if (a.isBuiltIn != b.isBuiltIn) return a.isBuiltIn > b.isBuiltIn;
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return items;
}

QString AssetLibrary::saveActiveReliefToLibrary(
    const relief::HeightfieldMatrix& heightfield,
    const QString& category,
    const QString& name
) {
    if (heightfield.empty() || heightfield.isZero() || name.trimmed().isEmpty()) {
        return {};
    }

    const QString cleanCat = category.trimmed().isEmpty() ? QStringLiteral("User 3D Library") : category.trimmed();
    QString targetDir = userReliefLibraryDir();
    if (cleanCat.compare(QStringLiteral("User 3D Library"), Qt::CaseInsensitive) != 0) {
        targetDir += QStringLiteral("/") + cleanCat;
    }
    QDir().mkpath(targetDir);

    const QString slug = sanitizeFileSlug(name);
    QString outPath = targetDir + QStringLiteral("/") + slug + QStringLiteral(".obj");
    int suffix = 2;
    while (QFileInfo::exists(outPath)) {
        outPath = targetDir + QStringLiteral("/") + slug + QStringLiteral("-%1.obj").arg(suffix++);
    }

    // Cap exported 3D library mesh at 2000 px max dimension (preserving physical mm dimensions and Z=0 floor)
    const relief::HeightfieldMatrix exportHf = heightfield.cappedForMeshExport(2000);

    // Export strictly non-zero relief geometry (skipFlatZero = true) without mutating active project
    if (!exportHf.exportObj(outPath.toStdString(), slug.toStdString(), true)) {
        return {};
    }

    // Pre-seed .meta.json and shaded .png thumbnail directly from exportHf
    // so the library never re-reads the newly written OBJ from disk.
    const int w = exportHf.width();
    const int h = exportHf.height();
    const double dx = exportHf.deltaX();
    const double dy = exportHf.deltaY();
    double minX = 1e30, maxX = -1e30, minY = 1e30, maxY = -1e30;
    float minZ = 1e30f, maxZ = -1e30f;
    size_t keptCells = 0;

    for (int y = 0; y < h - 1; ++y) {
        const double py0 = y * dy;
        const double py1 = (y + 1) * dy;
        for (int x = 0; x < w - 1; ++x) {
            const float z00 = exportHf.get(x, y);
            const float z10 = exportHf.get(x + 1, y);
            const float z01 = exportHf.get(x, y + 1);
            const float z11 = exportHf.get(x + 1, y + 1);
            if (std::abs(z00) < 1e-6f && std::abs(z10) < 1e-6f &&
                std::abs(z01) < 1e-6f && std::abs(z11) < 1e-6f) {
                continue;
            }
            const double px0 = x * dx;
            const double px1 = (x + 1) * dx;
            minX = std::min(minX, px0); maxX = std::max(maxX, px1);
            minY = std::min(minY, py0); maxY = std::max(maxY, py1);
            minZ = std::min({minZ, z00, z10, z01, z11});
            maxZ = std::max({maxZ, z00, z10, z01, z11});
            keptCells++;
        }
    }

    if (keptCells > 0 && maxX > minX && maxY > minY) {
        const QString base = reliefCacheBasePath(outPath);
        writeReliefMetaCache(outPath, maxX - minX, maxY - minY, static_cast<double>(maxZ - minZ), static_cast<int>(keptCells * 2));
        const QImage thumbImg = renderHeightfieldThumbnail(exportHf, minX, maxX, minY, maxY, QSize(160, 160));
        if (!thumbImg.isNull()) {
            thumbImg.save(base + QStringLiteral(".png"), "PNG");
        }
    }
    return outPath;
}

bool AssetLibrary::createUserReliefCategory(const QString& categoryName) {
    const QString clean = categoryName.trimmed();
    if (clean.isEmpty() || clean.startsWith(QLatin1Char('.')) ||
        clean.contains(QLatin1Char('/')) || clean.contains(QLatin1Char('\\'))) {
        return false;
    }
    return QDir().mkpath(userReliefLibraryDir() + QStringLiteral("/") + clean);
}

bool AssetLibrary::renameUserReliefItem(const QString& filePath, const QString& newName) {
    const QString clean = newName.trimmed();
    if (clean.isEmpty() || filePath.startsWith(QStringLiteral(":/"))) return false;
    const QFileInfo fi(filePath);
    if (!fi.exists()) return false;
    const QString newPath = fi.absolutePath() + QStringLiteral("/") + sanitizeFileSlug(clean) + QStringLiteral(".") + fi.suffix().toLower();
    if (newPath == filePath || QFileInfo::exists(newPath)) return false;
    return QFile::rename(filePath, newPath);
}

bool AssetLibrary::deleteUserReliefItem(const QString& filePath) {
    if (filePath.startsWith(QStringLiteral(":/"))) return false;
    return QFile::remove(filePath);
}

QImage AssetLibrary::renderReliefThumbnail(const relief::Mesh3D& mesh, const QSize& size) {
    const int W = std::max(32, size.width());
    const int H = std::max(32, size.height());
    QImage img(W, H, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    if (mesh.empty()) return img;

    const auto bb = mesh.boundingBox();
    const auto sz = bb.size();
    if (sz.x < 1e-6 || sz.y < 1e-6) return img;

    const double pad = std::max(6.0, std::min(W, H) * 0.10);
    const double scale = std::min((W - 2.0 * pad) / sz.x, (H - 2.0 * pad) / sz.y);
    const double cx = (bb.minPt.x + bb.maxPt.x) * 0.5;
    const double cy = (bb.minPt.y + bb.maxPt.y) * 0.5;
    const double halfW = W * 0.5;
    const double halfH = H * 0.5;

    std::vector<float> zbuf(static_cast<size_t>(W) * H, -1e30f);

    // Normalized top-left studio light
    const double lx = -0.42, ly = 0.48, lz = 0.77;
    const double llen = std::sqrt(lx * lx + ly * ly + lz * lz);
    const double Lx = lx / llen, Ly = ly / llen, Lz = lz / llen;

    auto mapX = [&](double wx) { return halfW + (wx - cx) * scale; };
    auto mapY = [&](double wy) { return halfH - (wy - cy) * scale; };

    for (const auto& tri : mesh.triangles) {
        const double ux = tri.v1.x - tri.v0.x, uy = tri.v1.y - tri.v0.y, uz = tri.v1.z - tri.v0.z;
        const double vx = tri.v2.x - tri.v0.x, vy = tri.v2.y - tri.v0.y, vz = tri.v2.z - tri.v0.z;
        double nx = uy * vz - uz * vy;
        double ny = uz * vx - ux * vz;
        double nz = ux * vy - uy * vx;
        const double nlen = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (nlen < 1e-12) continue;
        nx /= nlen; ny /= nlen; nz /= nlen;
        if (nz < 0.0) { nx = -nx; ny = -ny; nz = -nz; }

        const double x0 = mapX(tri.v0.x), y0 = mapY(tri.v0.y), z0 = tri.v0.z;
        const double x1 = mapX(tri.v1.x), y1 = mapY(tri.v1.y), z1 = tri.v1.z;
        const double x2 = mapX(tri.v2.x), y2 = mapY(tri.v2.y), z2 = tri.v2.z;

        const double area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
        if (std::abs(area) < 1e-6) continue;
        const double invArea = 1.0 / area;

        const int minPx = std::max(0, static_cast<int>(std::floor(std::min({x0, x1, x2}))));
        const int maxPx = std::min(W - 1, static_cast<int>(std::ceil(std::max({x0, x1, x2}))));
        const int minPy = std::max(0, static_cast<int>(std::floor(std::min({y0, y1, y2}))));
        const int maxPy = std::min(H - 1, static_cast<int>(std::ceil(std::max({y0, y1, y2}))));

        const double diff = std::max(0.0, nx * Lx + ny * Ly + nz * Lz);
        // Blinn-Phong half vector with view=(0,0,1)
        const double hx = Lx, hy = Ly, hz = Lz + 1.0;
        const double hlen = std::sqrt(hx * hx + hy * hy + hz * hz);
        const double ndoth = std::max(0.0, (nx * hx + ny * hy + nz * hz) / hlen);
        const double spec = std::pow(ndoth, 28.0) * 0.35;

        const double lit = std::clamp(0.24 + 0.72 * diff + spec, 0.0, 1.0);
        // Classic warm gold-bronze relief shading
        const int r = std::clamp(static_cast<int>(58.0 + 190.0 * lit), 0, 255);
        const int g = std::clamp(static_cast<int>(36.0 + 158.0 * lit), 0, 255);
        const int b = std::clamp(static_cast<int>(14.0 + 96.0 * lit * lit), 0, 255);
        const QRgb shadeRgb = qRgba(r, g, b, 255);

        for (int py = minPy; py <= maxPy; ++py) {
            const double sy = py + 0.5;
            QRgb* rowPtr = reinterpret_cast<QRgb*>(img.scanLine(py));
            for (int px = minPx; px <= maxPx; ++px) {
                const double sx = px + 0.5;
                const double w0 = ((x1 - sx) * (y2 - sy) - (y1 - sy) * (x2 - sx)) * invArea;
                const double w1 = ((x2 - sx) * (y0 - sy) - (y2 - sy) * (x0 - sx)) * invArea;
                const double w2 = 1.0 - w0 - w1;
                if (w0 >= -1e-4 && w1 >= -1e-4 && w2 >= -1e-4) {
                    const float z = static_cast<float>(w0 * z0 + w1 * z1 + w2 * z2);
                    const size_t idx = static_cast<size_t>(py) * W + px;
                    if (z > zbuf[idx]) {
                        zbuf[idx] = z;
                        rowPtr[px] = shadeRgb;
                    }
                }
            }
        }
    }
    return img;
}

QPixmap AssetLibrary::cachedReliefThumbnail(
    const ReliefLibraryItem& item,
    const relief::Mesh3D* preloadedMesh,
    const QSize& size
) {
    const QString cachePath = reliefCacheBasePath(item.filePath) + QStringLiteral(".png");

    QPixmap cached;
    if (QFileInfo::exists(cachePath) && cached.load(cachePath)) {
        if (cached.size() == size || size.isEmpty()) {
            return cached;
        }
        return cached.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    relief::Mesh3D localMesh;
    const relief::Mesh3D* meshPtr = preloadedMesh;
    if (!meshPtr || meshPtr->empty()) {
        if (loadReliefMesh(item, localMesh)) {
            meshPtr = &localMesh;
        }
    }
    if (!meshPtr || meshPtr->empty()) return QPixmap();

    const QImage img = renderReliefThumbnail(*meshPtr, QSize(160, 160));
    if (!img.isNull()) {
        img.save(cachePath, "PNG");
    }
    QPixmap pix = QPixmap::fromImage(img);
    if (!pix.isNull() && pix.size() != size && !size.isEmpty()) {
        return pix.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return pix;
}

} // namespace degmill::core
