// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QString>
#include <QDateTime>
#include <QStringList>
#include <vector>
#include <string>
#include <optional>
#include <functional>
#include "Types.hpp"    // StockMaterial, Unit, OriginPosition, Point2D
#include "Polyline.hpp" // Polyline, VectorLayer
#include "relief/ReliefStack.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "cam/Toolpath.hpp"

namespace degmill::core {

// Application-level document state: holds all data for one .deg project.
// VectorLayer is defined in Polyline.hpp and shared across the codebase.
class ProjectDocument {
public:
    using ProgressCallback = std::function<void(int percent, const QString& stage)>;

    ProjectDocument();

    // --- File operations ---
    bool saveToFile(const QString& filePath, const ProgressCallback& progressCb = {});
    bool saveRecoveryCopy(const QString& filePath);
    bool loadFromFile(const QString& filePath, const ProgressCallback& progressCb = {});
    void newDocument(const StockMaterial& stock);

    // --- Dirty state (unsaved changes) ---
    [[nodiscard]] bool isDirty()   const { return m_dirty; }
    void markDirty() { m_dirty = true; }
    void markClean() { m_dirty = false; }

    // --- File path management ---
    [[nodiscard]] bool    hasFilePath()  const { return !m_filePath.isEmpty(); }
    [[nodiscard]] QString filePath()     const { return m_filePath; }
    void                  setFilePath(const QString& path) { m_filePath = path; }
    [[nodiscard]] QString displayName()  const;

    // --- Error handling ---
    [[nodiscard]] QString errorMessage() const { return m_errorMessage; }

    // --- Stock / model config ---
    [[nodiscard]] const StockMaterial& stock() const { return m_stock; }
    [[nodiscard]] StockMaterial&       stock()       { return m_stock; }
    void setStock(const StockMaterial& s) { m_stock = s; markDirty(); }

    // --- Vector layers ---
    [[nodiscard]] const std::vector<VectorLayer>& layers() const { return m_layers; }
    [[nodiscard]] std::vector<VectorLayer>&       layers()       { return m_layers; }
    void addLayer(const VectorLayer& layer)   { m_layers.push_back(layer); markDirty(); }
    void addPolylineToLayer(size_t layerIndex, const Polyline& poly);

    // --- Bitmap layers ---
    [[nodiscard]] const std::vector<BitmapLayer>& bitmapLayers() const noexcept { return m_bitmapLayers; }
    [[nodiscard]] std::vector<BitmapLayer>&       bitmapLayers()       noexcept { return m_bitmapLayers; }
    [[nodiscard]] size_t activeBitmapLayerIndex() const noexcept { return m_activeBitmapLayerIndex; }
    void setActiveBitmapLayerIndex(size_t index);
    void setBitmapLayers(const std::vector<BitmapLayer>& layers);
    void addBitmapLayer(const BitmapLayer& layer);
    [[nodiscard]] int nextBitmapLayerId() const noexcept;

    // --- Relief stack & compositing ---
    [[nodiscard]] const relief::ReliefStack& reliefStack() const noexcept { return m_reliefStack; }
    [[nodiscard]] relief::ReliefStack&       reliefStack()       noexcept { return m_reliefStack; }
    [[nodiscard]] bool hasRelief() const noexcept { return !m_reliefStack.empty(); }
    [[nodiscard]] const relief::HeightfieldMatrix& compositeRelief() const { return m_reliefStack.cachedComposite(); }

    // --- Relief Undo / Redo ---
    struct ReliefUndoState {
        relief::ReliefStack stack;
        QString description;
    };
    using ReliefUndoCallback = std::function<void(const QString&)>;
    void setReliefUndoCallback(ReliefUndoCallback cb) { m_reliefUndoCallback = std::move(cb); }
    void pushReliefUndo(const QString& description);
    bool undoRelief();
    bool redoRelief();
    [[nodiscard]] bool canUndoRelief() const noexcept { return !m_reliefUndoHistory.empty(); }
    [[nodiscard]] bool canRedoRelief() const noexcept { return !m_reliefRedoHistory.empty(); }
    [[nodiscard]] QString lastReliefUndoDescription() const;
    [[nodiscard]] QString lastReliefRedoDescription() const;
    void clearReliefUndo();

    // --- Toolpaths ---
    [[nodiscard]] const std::vector<cam::Toolpath>& toolpaths() const noexcept { return m_toolpaths; }
    [[nodiscard]] std::vector<cam::Toolpath>&       toolpaths()       noexcept { return m_toolpaths; }
    [[nodiscard]] int nextToolpathId() const {
        int maxId = 0;
        for (const auto& t : m_toolpaths) {
            if (t.id > maxId) maxId = t.id;
        }
        return maxId + 1;
    }
    void addToolpath(const cam::Toolpath& tp);
    bool removeToolpath(int id);
    [[nodiscard]] std::optional<cam::Toolpath> getToolpathById(int id) const;
    void setToolpathVisible(int id, bool visible);
    void setToolpaths(const std::vector<cam::Toolpath>& toolpaths);
    void reorderToolpaths(const std::vector<int>& ids);
    void clearToolpaths();

    // --- Vector Text Entities (DegMill parametric text re-editing) ---
    struct TextEntity {
        int groupId{0};
        QString text;
        QString fontName;
        double heightMm{20.0};
        bool bold{false};
        bool italic{false};
        double cx{0.0};
        double cy{0.0};
        int fontType{0};
        double trackingMm{0.0};
    };

    [[nodiscard]] int nextGroupId() const {
        int maxId = 0;
        for (const auto& layer : m_layers) {
            for (const auto& poly : layer.polylines) {
                if (poly.groupId() > maxId) maxId = poly.groupId();
            }
        }
        for (const auto& [gid, _] : m_textEntities) {
            if (gid > maxId) maxId = gid;
        }
        return maxId + 1;
    }

    void setTextEntity(int groupId, const TextEntity& entity) {
        m_textEntities[groupId] = entity;
        markDirty();
    }

    [[nodiscard]] std::optional<TextEntity> textEntity(int groupId) const {
        auto it = m_textEntities.find(groupId);
        if (it != m_textEntities.end()) return it->second;
        return std::nullopt;
    }

    void removeTextEntity(int groupId) {
        m_textEntities.erase(groupId);
        markDirty();
    }

    [[nodiscard]] const std::map<int, TextEntity>& textEntities() const noexcept { return m_textEntities; }
    void setTextEntities(const std::map<int, TextEntity>& entities) {
        m_textEntities = entities;
        markDirty();
    }
    void translateTextEntities(double dx, double dy) {
        for (auto& [gid, ent] : m_textEntities) {
            ent.cx += dx;
            ent.cy += dy;
        }
    }

    // --- Whole-Model Crop ---
    struct CropModelResult {
        bool success{false};
        QString errorMessage;
        Point2D shift{0.0, 0.0};
    };
    CropModelResult cropModel(
        const std::vector<Polyline>& selectedClosedVectors,
        std::vector<double>* hGuidelines = nullptr,
        std::vector<double>* vGuidelines = nullptr
    );

    // --- Metadata ---
    [[nodiscard]] QString    projectName()  const { return m_projectName; }
    void setProjectName(const QString& n) { m_projectName = n; markDirty(); }
    [[nodiscard]] QDateTime  lastModified() const { return m_lastModified; }

    // --- Recent files (application-scoped, persisted via QSettings) ---
    static QStringList recentFiles();
    static void addRecentFile(const QString& filePath);
    static void removeRecentFile(const QString& filePath);
    static constexpr int kMaxRecentFiles = 10;

    // --- JSON Serialization & Parsing (usable for tests and import/export) ---
    [[nodiscard]] QString serializeMetaJson()      const;
    [[nodiscard]] QString serializeModelJson()     const;
    [[nodiscard]] QString serializeVectorsJson()   const;
    [[nodiscard]] QString serializeBitmapsJson()   const;
    [[nodiscard]] QString serializeReliefsJson()   const;
    [[nodiscard]] QString serializeToolpathsJson() const;

    bool parseMetaJson(const QByteArray& data);
    bool parseModelJson(const QByteArray& data);
    bool parseVectorsJson(const QByteArray& data);
    bool parseBitmapsJson(const QByteArray& data);
    bool parseReliefsJson(const QByteArray& data);
    bool parseToolpathsJson(const QByteArray& data);

private:
    bool writeZipPackage(const QString& filePath, const ProgressCallback& progressCb = {});
    bool readZipPackage(const QString& filePath, const ProgressCallback& progressCb = {});

    StockMaterial            m_stock;
    std::vector<VectorLayer> m_layers;
    std::vector<BitmapLayer> m_bitmapLayers;
    size_t                   m_activeBitmapLayerIndex{0};
    relief::ReliefStack      m_reliefStack;
    std::vector<cam::Toolpath> m_toolpaths;
    std::vector<ReliefUndoState> m_reliefUndoHistory;
    std::vector<ReliefUndoState> m_reliefRedoHistory;
    ReliefUndoCallback       m_reliefUndoCallback;
    static constexpr size_t  kMaxReliefUndoSteps = 20;
    QString                  m_filePath;
    QString                  m_projectName{"Untitled"};
    QDateTime                m_lastModified;
    bool                     m_dirty{false};
    QString                  m_errorMessage;
    std::map<int, TextEntity> m_textEntities;
};

} // namespace degmill::core
