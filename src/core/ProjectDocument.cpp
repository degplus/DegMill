// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ProjectDocument.hpp"
#include "AppSettings.hpp"
#include "relief/ReliefFilters.hpp"
#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <QBuffer>
#include <QIODevice>

// miniz for ZIP read/write
#include "miniz/miniz.h"
#include <cstdlib>
#include <unordered_set>

namespace degmill::core {

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

ProjectDocument::ProjectDocument() {
    m_lastModified = QDateTime::currentDateTime();
    // Default: one empty layer
    VectorLayer defaultLayer;
    defaultLayer.name = "Layer 1";
    defaultLayer.color = "#000000";
    m_layers.push_back(defaultLayer);
    m_reliefStack.setDimensions(500, 500, m_stock.width, m_stock.height);
}

void ProjectDocument::newDocument(const StockMaterial& stock) {
    m_stock = stock;
    m_layers.clear();
    VectorLayer layer;
    layer.name = "Layer 1";
    layer.color = "#000000";
    m_layers.push_back(layer);

    // Initialize relief stack dimensions based on stock resolution and aspect ratio
    const int maxPts = std::clamp(stock.resolutionLevel, 50, 16000);
    const double w = std::max(1.0, stock.width);
    const double h = std::max(1.0, stock.height);
    int rw, rh;
    if (w >= h) {
        rw = maxPts;
        rh = std::max(10, static_cast<int>(std::round(maxPts * (h / w))));
    } else {
        rh = maxPts;
        rw = std::max(10, static_cast<int>(std::round(maxPts * (w / h))));
    }
    m_reliefStack.setDimensions(rw, rh, stock.width, stock.height);
    m_reliefStack.clear();
    m_reliefStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Front);
    m_reliefStack.addLayer("Relief Layer 1", relief::BlendMode::Add, relief::ReliefSide::Back);
    m_reliefStack.setActiveSide(relief::ReliefSide::Front);
    m_reliefStack.setActiveLayerIndex(0);
    clearReliefUndo();
    m_bitmapLayers.clear();
    m_activeBitmapLayerIndex = 0;
    m_toolpaths.clear();

    m_filePath.clear();
    m_projectName = QStringLiteral("Untitled");
    m_lastModified = QDateTime::currentDateTime();
    m_dirty = false;
}

// ---------------------------------------------------------------------------
// Display name
// ---------------------------------------------------------------------------

QString ProjectDocument::displayName() const {
    if (m_filePath.isEmpty()) {
        const QString disp = (m_projectName == QStringLiteral("Untitled"))
            ? QCoreApplication::translate("ProjectDocument", "Untitled")
            : m_projectName;
        return disp + QStringLiteral(".deg");
    }
    return QFileInfo(m_filePath).fileName();
}

// ---------------------------------------------------------------------------
// Layer helpers
// ---------------------------------------------------------------------------

void ProjectDocument::addPolylineToLayer(size_t layerIndex, const Polyline& poly) {
    if (layerIndex < m_layers.size()) {
        m_layers[layerIndex].polylines.push_back(poly);
        markDirty();
    }
}

void ProjectDocument::setActiveBitmapLayerIndex(size_t index) {
    if (m_bitmapLayers.empty()) {
        m_activeBitmapLayerIndex = 0;
        return;
    }
    m_activeBitmapLayerIndex = std::min(index, m_bitmapLayers.size() - 1);
}

void ProjectDocument::setBitmapLayers(const std::vector<BitmapLayer>& layers) {
    m_bitmapLayers = layers;
    if (m_bitmapLayers.empty()) {
        m_activeBitmapLayerIndex = 0;
    } else if (m_activeBitmapLayerIndex >= m_bitmapLayers.size()) {
        m_activeBitmapLayerIndex = m_bitmapLayers.size() - 1;
    }
    markDirty();
}

void ProjectDocument::addBitmapLayer(const BitmapLayer& layer) {
    BitmapLayer copy = layer;
    if (copy.id <= 0) {
        copy.id = nextBitmapLayerId();
    } else {
        for (const auto& existing : m_bitmapLayers) {
            if (existing.id == copy.id) {
                copy.id = nextBitmapLayerId();
                break;
            }
        }
    }
    m_bitmapLayers.push_back(std::move(copy));
    m_activeBitmapLayerIndex = m_bitmapLayers.size() - 1;
    markDirty();
}

int ProjectDocument::nextBitmapLayerId() const noexcept {
    int maxId = 0;
    for (const auto& layer : m_bitmapLayers) {
        if (layer.id > maxId) maxId = layer.id;
    }
    return maxId + 1;
}

// ---------------------------------------------------------------------------
// Toolpath helpers
// ---------------------------------------------------------------------------

void ProjectDocument::addToolpath(const cam::Toolpath& tp) {
    cam::Toolpath copy = tp;
    bool idInUse = (copy.id <= 0);
    if (!idInUse) {
        for (const auto& t : m_toolpaths) {
            if (t.id == copy.id) {
                idInUse = true;
                break;
            }
        }
    }
    if (idInUse) {
        copy.id = nextToolpathId();
    }
    m_toolpaths.push_back(copy);
    markDirty();
}

bool ProjectDocument::removeToolpath(int id) {
    auto it = std::remove_if(m_toolpaths.begin(), m_toolpaths.end(),
        [id](const cam::Toolpath& tp) { return tp.id == id; });
    if (it != m_toolpaths.end()) {
        m_toolpaths.erase(it, m_toolpaths.end());
        markDirty();
        return true;
    }
    return false;
}

std::optional<cam::Toolpath> ProjectDocument::getToolpathById(int id) const {
    for (const auto& tp : m_toolpaths) {
        if (tp.id == id) return tp;
    }
    return std::nullopt;
}

void ProjectDocument::setToolpathVisible(int id, bool visible) {
    for (auto& tp : m_toolpaths) {
        if (tp.id == id) {
            tp.visible = visible;
            tp.visible3d = visible;
            markDirty();
            return;
        }
    }
}

void ProjectDocument::setToolpaths(const std::vector<cam::Toolpath>& toolpaths) {
    m_toolpaths = toolpaths;
    markDirty();
}

void ProjectDocument::reorderToolpaths(const std::vector<int>& ids) {
    std::vector<cam::Toolpath> reordered;
    reordered.reserve(m_toolpaths.size());
    for (int id : ids) {
        auto opt = getToolpathById(id);
        if (opt) reordered.push_back(*opt);
    }
    for (const auto& tp : m_toolpaths) {
        if (std::find(ids.begin(), ids.end(), tp.id) == ids.end()) {
            reordered.push_back(tp);
        }
    }
    m_toolpaths = std::move(reordered);
    markDirty();
}

void ProjectDocument::clearToolpaths() {
    m_toolpaths.clear();
    markDirty();
}

// ---------------------------------------------------------------------------
// JSON serialization — meta.json
// ---------------------------------------------------------------------------

QString ProjectDocument::serializeMetaJson() const {
    QJsonObject obj;
    obj[QStringLiteral("app")]          = QStringLiteral("DegMill");
    obj[QStringLiteral("version")]      = QStringLiteral("0.1.0");
    obj[QStringLiteral("projectName")]  = m_projectName;
    obj[QStringLiteral("savedAt")]      = QDateTime::currentDateTime().toString(Qt::ISODate);
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Indented));
}

// ---------------------------------------------------------------------------
// JSON serialization — model.json
// ---------------------------------------------------------------------------

QString ProjectDocument::serializeModelJson() const {
    QJsonObject stock;
    stock[QStringLiteral("width")]           = m_stock.width;
    stock[QStringLiteral("height")]          = m_stock.height;
    stock[QStringLiteral("thickness")]       = m_stock.thickness;
    stock[QStringLiteral("unit")]            = (m_stock.unit == Unit::Millimeters) ? QStringLiteral("mm") : QStringLiteral("in");
    stock[QStringLiteral("resolution")]      = m_stock.resolutionLevel;
    stock[QStringLiteral("origin")]          = static_cast<int>(m_stock.origin);
    stock[QStringLiteral("z_zero")]          = static_cast<int>(m_stock.zZero);
    stock[QStringLiteral("top_offset")]      = m_stock.topOffset;
    stock[QStringLiteral("bottom_offset")]   = m_stock.bottomOffset;
    stock[QStringLiteral("model_thickness")] = m_stock.modelThickness;

    QJsonObject root;
    root[QStringLiteral("stock")] = stock;
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

// ---------------------------------------------------------------------------
// JSON serialization — vectors.json
// ---------------------------------------------------------------------------

QString ProjectDocument::serializeVectorsJson() const {
    QJsonArray layersArray;
    for (const auto& layer : m_layers) {
        QJsonObject layerObj;
        layerObj[QStringLiteral("name")]    = QString::fromStdString(layer.name);
        layerObj[QStringLiteral("color")]   = QString::fromStdString(layer.color);
        layerObj[QStringLiteral("visible")] = layer.visible;
        layerObj[QStringLiteral("locked")]  = layer.locked;

        QJsonArray polylinesArray;
        for (const auto& poly : layer.polylines) {
            QJsonObject polyObj;
            polyObj[QStringLiteral("closed")] = poly.isClosed();
            polyObj[QStringLiteral("groupId")] = poly.groupId();
            if (!poly.originalLayerName().empty()) {
                polyObj[QStringLiteral("origLayer")] = QString::fromStdString(poly.originalLayerName());
            }

            QJsonArray nodesArray;
            for (const auto& node : poly.nodes()) {
                QJsonObject nodeObj;
                nodeObj[QStringLiteral("x")]          = node.point.x;
                nodeObj[QStringLiteral("y")]          = node.point.y;
                nodeObj[QStringLiteral("type")]       = static_cast<int>(node.type);
                nodeObj[QStringLiteral("hasIn")]      = node.hasHandleIn;
                nodeObj[QStringLiteral("hxIn")]       = node.handleIn.x;
                nodeObj[QStringLiteral("hyIn")]       = node.handleIn.y;
                nodeObj[QStringLiteral("hasOut")]     = node.hasHandleOut;
                nodeObj[QStringLiteral("hxOut")]      = node.handleOut.x;
                nodeObj[QStringLiteral("hyOut")]      = node.handleOut.y;
                nodeObj[QStringLiteral("span")]       = static_cast<int>(node.outgoingSpan);
                nodeObj[QStringLiteral("bulge")]      = node.bulge;
                nodesArray.append(nodeObj);
            }
            polyObj[QStringLiteral("nodes")] = nodesArray;
            polylinesArray.append(polyObj);
        }
        layerObj[QStringLiteral("polylines")] = polylinesArray;
        layersArray.append(layerObj);
    }

    QJsonObject root;
    root[QStringLiteral("layers")] = layersArray;
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

// ---------------------------------------------------------------------------
// JSON parsing — meta.json
// ---------------------------------------------------------------------------

bool ProjectDocument::parseMetaJson(const QByteArray& data) {
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (doc.isNull()) {
        m_errorMessage = QCoreApplication::translate("ProjectDocument", "meta.json parse error: %1").arg(err.errorString());
        return false;
    }
    const QJsonObject obj = doc.object();
    m_projectName = obj.value(QStringLiteral("projectName")).toString(QStringLiteral("Untitled"));
    const QString savedAt = obj.value(QStringLiteral("savedAt")).toString();
    if (!savedAt.isEmpty()) {
        m_lastModified = QDateTime::fromString(savedAt, Qt::ISODate);
    }
    return true;
}

// ---------------------------------------------------------------------------
// JSON parsing — model.json
// ---------------------------------------------------------------------------

bool ProjectDocument::parseModelJson(const QByteArray& data) {
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (doc.isNull()) {
        m_errorMessage = QCoreApplication::translate("ProjectDocument", "model.json parse error: %1").arg(err.errorString());
        return false;
    }
    const QJsonObject stock = doc.object().value(QStringLiteral("stock")).toObject();
    m_stock.width          = stock.value(QStringLiteral("width")).toDouble(100.0);
    m_stock.height         = stock.value(QStringLiteral("height")).toDouble(100.0);
    m_stock.thickness      = stock.value(QStringLiteral("thickness")).toDouble(15.0);
    m_stock.unit           = (stock.value(QStringLiteral("unit")).toString() == QStringLiteral("mm"))
                             ? Unit::Millimeters : Unit::Inches;
    m_stock.resolutionLevel = stock.value(QStringLiteral("resolution")).toInt(2000);
    m_stock.origin         = static_cast<OriginPosition>(
                                 stock.value(QStringLiteral("origin")).toInt(
                                     static_cast<int>(OriginPosition::BottomLeft)));
    m_stock.zZero          = static_cast<ZZeroPosition>(
                                 stock.value(QStringLiteral("z_zero")).toInt(
                                     static_cast<int>(ZZeroPosition::Top)));
    m_stock.topOffset      = stock.value(QStringLiteral("top_offset")).toDouble(0.0);
    m_stock.bottomOffset   = stock.value(QStringLiteral("bottom_offset")).toDouble(0.0);
    m_stock.modelThickness = stock.value(QStringLiteral("model_thickness")).toDouble(0.0);
    return true;
}

// ---------------------------------------------------------------------------
// JSON parsing — vectors.json
// ---------------------------------------------------------------------------

bool ProjectDocument::parseVectorsJson(const QByteArray& data) {
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (doc.isNull()) {
        m_errorMessage = QCoreApplication::translate("ProjectDocument", "vectors.json parse error: %1").arg(err.errorString());
        return false;
    }
    m_layers.clear();
    const QJsonArray layersArray = doc.object().value(QStringLiteral("layers")).toArray();
    for (const auto& layerVal : layersArray) {
        const QJsonObject layerObj = layerVal.toObject();
        VectorLayer layer;
        layer.name    = layerObj.value(QStringLiteral("name")).toString(QStringLiteral("Layer 1")).toStdString();
        layer.color   = layerObj.value(QStringLiteral("color")).toString(QStringLiteral("#000000")).toStdString();
        layer.visible = layerObj.value(QStringLiteral("visible")).toBool(true);
        layer.locked  = layerObj.value(QStringLiteral("locked")).toBool(false);

        const QJsonArray polylinesArray = layerObj.value(QStringLiteral("polylines")).toArray();
        for (const auto& polyVal : polylinesArray) {
            const QJsonObject polyObj = polyVal.toObject();
            Polyline poly;
            poly.setClosed(polyObj.value(QStringLiteral("closed")).toBool(false));
            poly.setGroupId(polyObj.value(QStringLiteral("groupId")).toInt(0));
            if (polyObj.contains(QStringLiteral("origLayer"))) {
                poly.setOriginalLayerName(polyObj.value(QStringLiteral("origLayer")).toString().toStdString());
            }

            const QJsonArray nodesArray = polyObj.value(QStringLiteral("nodes")).toArray();
            for (const auto& nodeVal : nodesArray) {
                const QJsonObject nodeObj = nodeVal.toObject();
                Node2D node;
                node.point.x       = nodeObj.value(QStringLiteral("x")).toDouble(0.0);
                node.point.y       = nodeObj.value(QStringLiteral("y")).toDouble(0.0);
                node.type          = static_cast<NodeType>(nodeObj.value(QStringLiteral("type")).toInt(static_cast<int>(NodeType::Corner)));
                node.hasHandleIn   = nodeObj.value(QStringLiteral("hasIn")).toBool(false);
                node.handleIn.x    = nodeObj.value(QStringLiteral("hxIn")).toDouble(0.0);
                node.handleIn.y    = nodeObj.value(QStringLiteral("hyIn")).toDouble(0.0);
                node.hasHandleOut  = nodeObj.value(QStringLiteral("hasOut")).toBool(false);
                node.handleOut.x   = nodeObj.value(QStringLiteral("hxOut")).toDouble(0.0);
                node.handleOut.y   = nodeObj.value(QStringLiteral("hyOut")).toDouble(0.0);
                node.outgoingSpan  = static_cast<SegmentType>(nodeObj.value(QStringLiteral("span")).toInt(static_cast<int>(SegmentType::Line)));
                node.bulge         = nodeObj.value(QStringLiteral("bulge")).toDouble(0.0);
                if (std::abs(node.bulge) > 1e-6) {
                    node.outgoingSpan = SegmentType::Arc;
                }
                poly.addNode(node);
            }
            if (poly.pointCount() >= 2) {
                layer.polylines.push_back(poly);
            }
        }
        m_layers.push_back(layer);
    }
    // Ensure at least one layer
    if (m_layers.empty()) {
        VectorLayer defaultLayer;
        defaultLayer.name = "Layer 1";
        defaultLayer.color = "#000000";
        m_layers.push_back(defaultLayer);
    }
    return true;
}

// ---------------------------------------------------------------------------
// JSON serialization & parsing — bitmaps.json
// ---------------------------------------------------------------------------

QString ProjectDocument::serializeBitmapsJson() const {
    QJsonArray layersArray;
    for (size_t i = 0; i < m_bitmapLayers.size(); ++i) {
        const auto& layer = m_bitmapLayers[i];
        QJsonObject obj;
        obj[QStringLiteral("id")]              = layer.id;
        obj[QStringLiteral("name")]            = QString::fromStdString(layer.name);
        obj[QStringLiteral("visible")]         = layer.visible;
        obj[QStringLiteral("opacity")]         = layer.opacity;
        obj[QStringLiteral("contrast")]        = layer.contrast;
        obj[QStringLiteral("originX")]         = layer.originX;
        obj[QStringLiteral("originY")]         = layer.originY;
        obj[QStringLiteral("widthMm")]         = layer.widthMm;
        obj[QStringLiteral("heightMm")]        = layer.heightMm;
        obj[QStringLiteral("rotationDeg")]     = layer.rotationDeg;
        obj[QStringLiteral("sourceDpiX")]      = layer.sourceDpiX;
        obj[QStringLiteral("sourceDpiY")]      = layer.sourceDpiY;
        obj[QStringLiteral("hasNativeDpi")]    = layer.hasNativeDpi;
        obj[QStringLiteral("keepAspectRatio")] = layer.keepAspectRatio;
        obj[QStringLiteral("pivotOffsetX")]    = layer.pivotOffsetX;
        obj[QStringLiteral("pivotOffsetY")]    = layer.pivotOffsetY;
        obj[QStringLiteral("colorLevels")]     = layer.colorLevels;
        if (!layer.image.isNull()) {
            obj[QStringLiteral("entry")] = QStringLiteral("bitmaps/layer_%1.png").arg(i);
        }
        layersArray.append(obj);
    }

    QJsonObject root;
    root[QStringLiteral("activeIndex")] = static_cast<int>(m_activeBitmapLayerIndex);
    root[QStringLiteral("layers")]      = layersArray;
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

bool ProjectDocument::parseBitmapsJson(const QByteArray& data) {
    m_bitmapLayers.clear();
    m_activeBitmapLayerIndex = 0;
    if (data.isEmpty()) return true;

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (doc.isNull()) {
        m_errorMessage = QCoreApplication::translate("ProjectDocument", "bitmaps.json parse error: %1").arg(err.errorString());
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray layersArray = root.value(QStringLiteral("layers")).toArray();
    std::unordered_set<int> seenIds;
    int maxId = 0;

    for (const auto& val : layersArray) {
        const QJsonObject obj = val.toObject();
        BitmapLayer layer;
        layer.id              = obj.value(QStringLiteral("id")).toInt(0);
        layer.name            = obj.value(QStringLiteral("name")).toString(QStringLiteral("Bitmap Layer")).toStdString();
        layer.visible         = obj.value(QStringLiteral("visible")).toBool(true);
        layer.opacity         = std::clamp(obj.value(QStringLiteral("opacity")).toDouble(1.0), 0.0, 1.0);
        layer.contrast        = std::clamp(obj.value(QStringLiteral("contrast")).toDouble(1.0), 0.0, 1.0);
        layer.originX         = obj.value(QStringLiteral("originX")).toDouble(0.0);
        layer.originY         = obj.value(QStringLiteral("originY")).toDouble(0.0);
        layer.widthMm         = std::max(0.0, obj.value(QStringLiteral("widthMm")).toDouble(0.0));
        layer.heightMm        = std::max(0.0, obj.value(QStringLiteral("heightMm")).toDouble(0.0));
        layer.rotationDeg     = obj.value(QStringLiteral("rotationDeg")).toDouble(0.0);
        layer.sourceDpiX      = std::max(1.0, obj.value(QStringLiteral("sourceDpiX")).toDouble(96.0));
        layer.sourceDpiY      = std::max(1.0, obj.value(QStringLiteral("sourceDpiY")).toDouble(96.0));
        layer.hasNativeDpi    = obj.value(QStringLiteral("hasNativeDpi")).toBool(false);
        layer.keepAspectRatio = obj.value(QStringLiteral("keepAspectRatio")).toBool(true);
        layer.locked          = true;
        layer.pivotOffsetX    = obj.value(QStringLiteral("pivotOffsetX")).toDouble(0.0);
        layer.pivotOffsetY    = obj.value(QStringLiteral("pivotOffsetY")).toDouble(0.0);
        layer.colorLevels     = obj.value(QStringLiteral("colorLevels")).toInt(0);

        if (layer.id <= 0 || seenIds.count(layer.id)) {
            layer.id = -1;
        } else {
            seenIds.insert(layer.id);
            if (layer.id > maxId) maxId = layer.id;
        }
        m_bitmapLayers.push_back(std::move(layer));
    }

    for (auto& layer : m_bitmapLayers) {
        if (layer.id <= 0) {
            layer.id = ++maxId;
        }
    }

    if (!m_bitmapLayers.empty()) {
        const int activeIdx = root.value(QStringLiteral("activeIndex")).toInt(0);
        m_activeBitmapLayerIndex = static_cast<size_t>(std::clamp(activeIdx, 0, static_cast<int>(m_bitmapLayers.size() - 1)));
    }
    return true;
}

// ---------------------------------------------------------------------------
// JSON serialization — reliefs.json
// ---------------------------------------------------------------------------

QString ProjectDocument::serializeReliefsJson() const {
    return QString::fromStdString(m_reliefStack.serializeStackJson());
}

bool ProjectDocument::parseReliefsJson(const QByteArray& data) {
    if (data.isEmpty()) return true;
    std::string err;
    return m_reliefStack.deserializeStackJson(std::string(data.constData(), data.size()), &err);
}

// ---------------------------------------------------------------------------
// JSON serialization — toolpaths.json
// ---------------------------------------------------------------------------

QString ProjectDocument::serializeToolpathsJson() const {
    nlohmann::json root = nlohmann::json::array();
    for (const auto& tp : m_toolpaths) {
        root.push_back(tp.toJson());
    }
    std::string s = root.dump(2);
    return QString::fromUtf8(s.c_str(), static_cast<qsizetype>(s.size()));
}

bool ProjectDocument::parseToolpathsJson(const QByteArray& data) {
    m_toolpaths.clear();
    if (data.isEmpty()) return true;
    try {
        auto root = nlohmann::json::parse(std::string(data.constData(), data.size()));
        if (!root.is_array()) return false;
        std::unordered_set<int> seenIds;
        int maxId = 0;
        for (const auto& item : root) {
            auto tp = cam::Toolpath::fromJson(item);
            if (tp.id <= 0 || seenIds.count(tp.id)) {
                tp.id = -1;
            } else {
                seenIds.insert(tp.id);
                if (tp.id > maxId) maxId = tp.id;
            }
            m_toolpaths.push_back(tp);
        }
        for (auto& tp : m_toolpaths) {
            if (tp.id <= 0) {
                tp.id = ++maxId;
            }
        }
        return true;
    } catch (...) {
        return false;
    }
}

// ---------------------------------------------------------------------------
// ZIP write (.deg package)
// ---------------------------------------------------------------------------

bool ProjectDocument::writeZipPackage(const QString& filePath, const ProgressCallback& progressCb) {
    auto report = [&](int pct, const QString& stage) {
        if (progressCb) {
            progressCb(std::clamp(pct, 0, 100), stage);
        }
    };

    try {
        report(5, QCoreApplication::translate("ProjectDocument", "Creating .deg archive..."));
        mz_zip_archive zip;
        mz_zip_zero_struct(&zip);

        const QByteArray pathBytes = filePath.toLocal8Bit();
        if (!mz_zip_writer_init_file(&zip, pathBytes.constData(), 0)) {
            m_errorMessage = QCoreApplication::translate("ProjectDocument", "Cannot create .deg file: %1").arg(filePath);
            return false;
        }

        auto addFile = [&](const char* name, const QString& content) -> bool {
            const QByteArray bytes = content.toUtf8();
            return mz_zip_writer_add_mem(&zip, name, bytes.constData(),
                                         static_cast<size_t>(bytes.size()),
                                         MZ_BEST_COMPRESSION) == MZ_TRUE;
        };

        report(15, QCoreApplication::translate("ProjectDocument", "Saving model & vectors..."));
        const bool ok = addFile("meta.json",      serializeMetaJson())
                     && addFile("model.json",     serializeModelJson())
                     && addFile("vectors.json",   serializeVectorsJson())
                     && addFile("bitmaps.json",   serializeBitmapsJson())
                     && addFile("reliefs.json",   serializeReliefsJson())
                     && addFile("toolpaths.json", serializeToolpathsJson());

        if (!ok) {
            m_errorMessage = QCoreApplication::translate("ProjectDocument", "Failed writing files into .deg package.");
            mz_zip_writer_finalize_archive(&zip);
            mz_zip_writer_end(&zip);
            return false;
        }

        // Write PNG image data for each non-null bitmap layer
        const size_t bmpCount = m_bitmapLayers.size();
        for (size_t i = 0; i < bmpCount; ++i) {
            const int pct = 25 + static_cast<int>(((i + 1) * 30) / std::max<size_t>(1, bmpCount));
            report(pct, QCoreApplication::translate("ProjectDocument", "Saving bitmaps (%1/%2)...").arg(i + 1).arg(bmpCount));
            const auto& bmpLayer = m_bitmapLayers[i];
            if (!bmpLayer.image.isNull()) {
                QByteArray pngBytes;
                QBuffer buffer(&pngBytes);
                buffer.open(QIODevice::WriteOnly);
                if (bmpLayer.image.save(&buffer, "PNG")) {
                    const std::string entryName = "bitmaps/layer_" + std::to_string(i) + ".png";
                    mz_zip_writer_add_mem(&zip, entryName.c_str(), pngBytes.constData(),
                                          static_cast<size_t>(pngBytes.size()), MZ_NO_COMPRESSION);
                }
            }
        }

        // Write binary compressed matrix data for each relief layer
        const size_t relCount = m_reliefStack.layerCount();
        for (size_t i = 0; i < relCount; ++i) {
            const int pct = 55 + static_cast<int>(((i + 1) * 35) / std::max<size_t>(1, relCount));
            report(pct, QCoreApplication::translate("ProjectDocument", "Saving 3D reliefs (%1/%2)...").arg(i + 1).arg(relCount));
            const auto layer = m_reliefStack.layerAt(i);
            if (layer && !layer->matrix().empty()) {
                std::vector<uint8_t> comp = layer->matrix().compressZlib();
                std::string entryName = "reliefs/layer_" + std::to_string(i) + ".bin";
                mz_zip_writer_add_mem(&zip, entryName.c_str(), comp.data(), comp.size(), MZ_BEST_COMPRESSION);
            }
        }

        report(95, QCoreApplication::translate("ProjectDocument", "Finalizing .deg archive..."));
        mz_zip_writer_finalize_archive(&zip);
        mz_zip_writer_end(&zip);
        report(100, QCoreApplication::translate("ProjectDocument", "Project saved."));
        return true;
    } catch (const std::exception& e) {
        m_errorMessage = QCoreApplication::translate("ProjectDocument", "Exception while saving project: %1")
            .arg(QString::fromUtf8(e.what()));
        return false;
    } catch (...) {
        m_errorMessage = QCoreApplication::translate("ProjectDocument", "Unknown exception while saving project.");
        return false;
    }
}

// ---------------------------------------------------------------------------
// ZIP read (.deg package)
// ---------------------------------------------------------------------------

bool ProjectDocument::readZipPackage(const QString& filePath, const ProgressCallback& progressCb) {
    auto report = [&](int pct, const QString& stage) {
        if (progressCb) {
            progressCb(std::clamp(pct, 0, 100), stage);
        }
    };

    try {
        report(5, QCoreApplication::translate("ProjectDocument", "Opening .deg archive..."));
        mz_zip_archive zip;
        mz_zip_zero_struct(&zip);

        const QByteArray pathBytes = filePath.toLocal8Bit();
        if (!mz_zip_reader_init_file(&zip, pathBytes.constData(), 0)) {
            m_errorMessage = QCoreApplication::translate("ProjectDocument", "Cannot open .deg file: %1").arg(filePath);
            return false;
        }

        auto readFile = [&](const char* name) -> QByteArray {
            size_t size = 0;
            void* data = mz_zip_reader_extract_file_to_heap(&zip, name, &size, 0);
            if (!data) return {};
            QByteArray result(static_cast<const char*>(data), static_cast<int>(size));
            free(data);
            return result;
        };

        report(15, QCoreApplication::translate("ProjectDocument", "Reading project metadata..."));
        const QByteArray metaData      = readFile("meta.json");
        const QByteArray modelData     = readFile("model.json");
        const QByteArray vectorsData   = readFile("vectors.json");
        const QByteArray bitmapsData   = readFile("bitmaps.json");
        const QByteArray reliefsData   = readFile("reliefs.json");
        const QByteArray toolpathsData = readFile("toolpaths.json");

        if (metaData.isEmpty() || modelData.isEmpty() || vectorsData.isEmpty()) {
            mz_zip_reader_end(&zip);
            m_errorMessage = QCoreApplication::translate("ProjectDocument", "Corrupt or incomplete .deg package.");
            return false;
        }

        report(25, QCoreApplication::translate("ProjectDocument", "Loading model & vectors..."));
        const bool ok = parseMetaJson(metaData)
                     && parseModelJson(modelData)
                     && parseVectorsJson(vectorsData);

        if (ok && !bitmapsData.isEmpty()) {
            if (parseBitmapsJson(bitmapsData)) {
                const QJsonDocument bmpDoc = QJsonDocument::fromJson(bitmapsData);
                const QJsonArray bmpArr = bmpDoc.object().value(QStringLiteral("layers")).toArray();
                const size_t bmpCount = m_bitmapLayers.size();
                for (size_t i = 0; i < bmpCount; ++i) {
                    const int pct = 30 + static_cast<int>(((i + 1) * 25) / std::max<size_t>(1, bmpCount));
                    report(pct, QCoreApplication::translate("ProjectDocument", "Loading bitmaps (%1/%2)...").arg(i + 1).arg(bmpCount));
                    QString entryPath = QStringLiteral("bitmaps/layer_%1.png").arg(i);
                    if (i < static_cast<size_t>(bmpArr.size())) {
                        const QString jsonEntry = bmpArr[static_cast<int>(i)].toObject().value(QStringLiteral("entry")).toString();
                        if (!jsonEntry.isEmpty()) {
                            entryPath = jsonEntry;
                        }
                    }
                    const QByteArray pngBytes = readFile(entryPath.toUtf8().constData());
                    if (!pngBytes.isEmpty()) {
                        m_bitmapLayers[i].image = QImage::fromData(pngBytes, "PNG");
                    }
                }
            }
        } else if (ok) {
            m_bitmapLayers.clear();
            m_activeBitmapLayerIndex = 0;
        }

        mz_zip_reader_end(&zip);

        if (ok && !reliefsData.isEmpty()) {
            parseReliefsJson(reliefsData);
            // Load compressed binary layers
            if (!m_reliefStack.empty()) {
                mz_zip_archive zipLayers;
                mz_zip_zero_struct(&zipLayers);
                if (mz_zip_reader_init_file(&zipLayers, pathBytes.constData(), 0)) {
                    const size_t relCount = m_reliefStack.layerCount();
                    for (size_t i = 0; i < relCount; ++i) {
                        const int pct = 55 + static_cast<int>(((i + 1) * 35) / std::max<size_t>(1, relCount));
                        report(pct, QCoreApplication::translate("ProjectDocument", "Loading 3D reliefs (%1/%2)...").arg(i + 1).arg(relCount));
                        std::string entryName = "reliefs/layer_" + std::to_string(i) + ".bin";
                        size_t entrySize = 0;
                        void* entryData = mz_zip_reader_extract_file_to_heap(&zipLayers, entryName.c_str(), &entrySize, 0);
                        if (entryData) {
                            auto layer = m_reliefStack.layerAt(i);
                            if (layer) {
                                int lw = layer->matrix().width() > 0 ? layer->matrix().width() : m_reliefStack.width();
                                int lh = layer->matrix().height() > 0 ? layer->matrix().height() : m_reliefStack.height();
                                double lpw = layer->matrix().physicalWidth() > 0.0 ? layer->matrix().physicalWidth() : m_reliefStack.physicalWidth();
                                double lph = layer->matrix().physicalHeight() > 0.0 ? layer->matrix().physicalHeight() : m_reliefStack.physicalHeight();

                                layer->matrix() = relief::HeightfieldMatrix::decompressZlib(
                                     static_cast<const uint8_t*>(entryData),
                                     entrySize,
                                     lw,
                                     lh,
                                     lpw,
                                     lph
                                );
                            }
                            free(entryData);
                        }
                    }
                    mz_zip_reader_end(&zipLayers);
                    m_reliefStack.invalidateComposite();
                }
            }
        }

        report(95, QCoreApplication::translate("ProjectDocument", "Loading toolpaths..."));
        if (!toolpathsData.isEmpty()) {
            parseToolpathsJson(toolpathsData);
        } else {
            m_toolpaths.clear();
        }

        if (ok) {
            report(100, QCoreApplication::translate("ProjectDocument", "Project loaded."));
        }
        return ok;
    } catch (const std::exception& e) {
        m_errorMessage = QCoreApplication::translate("ProjectDocument", "Exception while reading project: %1")
            .arg(QString::fromUtf8(e.what()));
        return false;
    } catch (...) {
        m_errorMessage = QCoreApplication::translate("ProjectDocument", "Unknown exception while reading project.");
        return false;
    }
}

// ---------------------------------------------------------------------------
// Public save / load
// ---------------------------------------------------------------------------

bool ProjectDocument::saveToFile(const QString& filePath, const ProgressCallback& progressCb) {
    m_errorMessage.clear();
    if (!writeZipPackage(filePath, progressCb)) {
        return false;
    }
    m_filePath = filePath;
    m_lastModified = QDateTime::currentDateTime();
    m_dirty = false;
    addRecentFile(filePath);
    return true;
}

bool ProjectDocument::saveRecoveryCopy(const QString& filePath) {
    m_errorMessage.clear();
    return writeZipPackage(filePath);
}

bool ProjectDocument::loadFromFile(const QString& filePath, const ProgressCallback& progressCb) {
    m_errorMessage.clear();
    if (!readZipPackage(filePath, progressCb)) {
        return false;
    }
    m_filePath = filePath;
    m_dirty = false;
    clearReliefUndo();
    addRecentFile(filePath);
    return true;
}

ProjectDocument::CropModelResult ProjectDocument::cropModel(
    const std::vector<Polyline>& selectedClosedVectors,
    std::vector<double>* hGuidelines,
    std::vector<double>* vGuidelines
) {
    CropModelResult res;

    std::vector<Polyline> validClosed;
    BoundingBox2D cropBox;
    for (const auto& poly : selectedClosedVectors) {
        if (poly.isClosed() && (poly.pointCount() >= 3 || (poly.pointCount() >= 2 && poly.hasCurves()))) {
            const auto pb = poly.boundingBox();
            if (pb.isValid) {
                cropBox.expandToInclude(pb);
                validClosed.push_back(poly);
            }
        }
    }

    if (validClosed.empty() || !cropBox.isValid) {
        res.errorMessage = QCoreApplication::translate("ProjectDocument", "Please select at least one closed vector to crop the model.");
        return res;
    }

    const StockMaterial oldStock = m_stock;
    const BoundingBox2D oldBounds = oldStock.physicalBounds();
    const double minX = std::max(cropBox.minPoint.x, oldBounds.minPoint.x);
    const double minY = std::max(cropBox.minPoint.y, oldBounds.minPoint.y);
    const double maxX = std::min(cropBox.maxPoint.x, oldBounds.maxPoint.x);
    const double maxY = std::min(cropBox.maxPoint.y, oldBounds.maxPoint.y);
    const double cropW = maxX - minX;
    const double cropH = maxY - minY;

    if (cropW <= 0.1 || cropH <= 0.1) {
        res.errorMessage = QCoreApplication::translate("ProjectDocument", "The selected crop region does not overlap the stock bounds with a valid area (> 0.1 mm).");
        return res;
    }

    // Option B: preserve physical pixel density (px/mm) 1:1
    const double oldPxPerMmX = (oldStock.width > 1e-6)
        ? (static_cast<double>(oldStock.resolutionX()) / oldStock.width) : 10.0;
    const double oldPxPerMmY = (oldStock.height > 1e-6)
        ? (static_cast<double>(oldStock.resolutionY()) / oldStock.height) : 10.0;
    const double oldPxPerMm = std::max(oldPxPerMmX, oldPxPerMmY);

    StockMaterial newStock = oldStock;
    newStock.width = cropW;
    newStock.height = cropH;
    newStock.resolutionLevel = std::clamp(
        static_cast<int>(std::lround(std::max(cropW, cropH) * oldPxPerMm)), 50, 16000);

    const BoundingBox2D newBounds = newStock.physicalBounds();
    const Point2D shift(newBounds.minPoint.x - minX, newBounds.minPoint.y - minY);

    // 1. Translate all vectors, text entities, bitmaps, and guidelines (non-destructive)
    if (std::abs(shift.x) > 1e-9 || std::abs(shift.y) > 1e-9) {
        for (auto& layer : m_layers) {
            for (auto& poly : layer.polylines) {
                poly.translate(shift.x, shift.y);
            }
        }
        translateTextEntities(shift.x, shift.y);
        for (auto& bmp : m_bitmapLayers) {
            bmp.translate(shift.x, shift.y);
        }
        if (hGuidelines) {
            for (double& gy : *hGuidelines) {
                gy += shift.y;
            }
        }
        if (vGuidelines) {
            for (double& gx : *vGuidelines) {
                gx += shift.x;
            }
        }
    }

    // 2. Crop 3D ReliefStack (both Front and Back layers) preserving 1:1 density
    const double relMinX = minX - oldBounds.minPoint.x;
    const double relMinY = minY - oldBounds.minPoint.y;
    m_reliefStack.crop(relMinX, relMinY, cropW, cropH, newStock.resolutionX(), newStock.resolutionY());

    // Zero relief outside non-rectangular closed contour(s) (or non-full-box contours)
    bool isExactSingleRect = false;
    if (validClosed.size() == 1 && !validClosed[0].hasCurves() && validClosed[0].pointCount() == 4) {
        const auto pb = validClosed[0].boundingBox();
        const double rectArea = pb.width() * pb.height();
        if (std::abs(validClosed[0].area() - rectArea) <= 1e-2 &&
            pb.minPoint.x <= minX + 1e-4 && pb.minPoint.y <= minY + 1e-4 &&
            pb.maxPoint.x >= maxX - 1e-4 && pb.maxPoint.y >= maxY - 1e-4) {
            isExactSingleRect = true;
        }
    }

    if (!isExactSingleRect) {
        std::vector<Polyline> shiftedClosed = validClosed;
        for (auto& p : shiftedClosed) {
            p.translate(shift.x, shift.y);
        }
        for (size_t i = 0; i < m_reliefStack.layerCount(); ++i) {
            auto rLayer = m_reliefStack.layerAt(i);
            if (rLayer && !rLayer->matrix().empty() && !rLayer->matrix().isZero()) {
                relief::ReliefFilters::zeroByVectors(
                    rLayer->matrix(), relief::ZeroVectorScope::Outside, shiftedClosed, newStock, 0.0);
            }
        }
        m_reliefStack.invalidateComposite();
    }

    m_stock = newStock;
    for (auto& tp : m_toolpaths) {
        if (tp.isCalculated) {
            tp.isOutdated = true;
        }
    }
    markDirty();

    res.success = true;
    res.shift = shift;
    return res;
}

// ---------------------------------------------------------------------------
// Relief Undo / Redo
// ---------------------------------------------------------------------------

void ProjectDocument::pushReliefUndo(const QString& description) {
    m_reliefUndoHistory.push_back({m_reliefStack, description});
    const size_t maxSteps = static_cast<size_t>(std::max(1, AppSettings::instance().data().maxReliefUndoSteps));
    while (m_reliefUndoHistory.size() > maxSteps) {
        m_reliefUndoHistory.erase(m_reliefUndoHistory.begin());
    }
    m_reliefRedoHistory.clear();
    if (m_reliefUndoCallback) {
        m_reliefUndoCallback(description);
    }
}

bool ProjectDocument::undoRelief() {
    if (m_reliefUndoHistory.empty()) return false;
    m_reliefRedoHistory.push_back({m_reliefStack, m_reliefUndoHistory.back().description});
    m_reliefStack = std::move(m_reliefUndoHistory.back().stack);
    m_reliefUndoHistory.pop_back();
    m_reliefStack.invalidateComposite();
    markDirty();
    return true;
}

bool ProjectDocument::redoRelief() {
    if (m_reliefRedoHistory.empty()) return false;
    m_reliefUndoHistory.push_back({m_reliefStack, m_reliefRedoHistory.back().description});
    m_reliefStack = std::move(m_reliefRedoHistory.back().stack);
    m_reliefRedoHistory.pop_back();
    m_reliefStack.invalidateComposite();
    markDirty();
    return true;
}

QString ProjectDocument::lastReliefUndoDescription() const {
    if (m_reliefUndoHistory.empty()) return QString();
    return m_reliefUndoHistory.back().description;
}

QString ProjectDocument::lastReliefRedoDescription() const {
    if (m_reliefRedoHistory.empty()) return QString();
    return m_reliefRedoHistory.back().description;
}

void ProjectDocument::clearReliefUndo() {
    m_reliefUndoHistory.clear();
    m_reliefRedoHistory.clear();
}

// ---------------------------------------------------------------------------
// Recent files — persisted via QSettings
// ---------------------------------------------------------------------------

QStringList ProjectDocument::recentFiles() {
    QSettings settings = AppSettings::createSettings();
    return settings.value(QStringLiteral("recentProjects")).toStringList();
}

void ProjectDocument::addRecentFile(const QString& filePath) {
    if (filePath.isEmpty()) return;
    QSettings settings = AppSettings::createSettings();
    QStringList files = settings.value(QStringLiteral("recentProjects")).toStringList();
    files.removeAll(filePath);
    files.prepend(filePath);
    const int maxRecent = std::max(1, AppSettings::instance().data().maxRecentFiles);
    while (files.size() > maxRecent) {
        files.removeLast();
    }
    settings.setValue(QStringLiteral("recentProjects"), files);
}

void ProjectDocument::removeRecentFile(const QString& filePath) {
    if (filePath.isEmpty()) return;
    QSettings settings = AppSettings::createSettings();
    QStringList files = settings.value(QStringLiteral("recentProjects")).toStringList();
    files.removeAll(filePath);
    settings.setValue(QStringLiteral("recentProjects"), files);
}

} // namespace degmill::core
