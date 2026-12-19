// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QPixmap>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStringList>
#include <vector>

#include "core/Types.hpp"
#include "geometry/CadFileIO.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "relief/MeshProjector.hpp"

namespace degmill::core {

struct VectorLibraryItem {
    QString id;
    QString name;
    QString category;
    QString filePath;
    QString format; // "DEGVEC", "SVG", "DXF"
    bool isBuiltIn{false};
    double widthMm{0.0};
    double heightMm{0.0};
    int contourCount{0};
};

struct ReliefLibraryItem {
    QString id;
    QString name;
    QString category;
    QString filePath;
    QString format; // "OBJ", "STL", "RLF"
    bool isBuiltIn{false};
    double widthMm{0.0};
    double heightMm{0.0};
    double depthMm{0.0};
    int triangleCount{0};
};

class AssetLibrary {
public:
    // Optional root override for isolated unit tests
    static void setUserLibraryRootOverride(const QString& rootDir);
    [[nodiscard]] static QString userVectorLibraryDir();

    [[nodiscard]] static QStringList defaultVectorCategories();
    [[nodiscard]] static QStringList listVectorCategories();
    [[nodiscard]] static std::vector<VectorLibraryItem> scanVectorLibrary();

    static bool saveDegvecFile(
        const QString& filePath,
        const QString& name,
        const QString& category,
        const std::vector<VectorLayer>& layers
    );

    static bool loadDegvecFile(
        const QString& filePath,
        std::vector<VectorLayer>& outLayers,
        QString* outName = nullptr,
        QString* outCategory = nullptr
    );

    static bool loadVectorItem(
        const VectorLibraryItem& item,
        geometry::VectorImportUnitMode unitMode,
        Unit fallbackUnit,
        std::vector<VectorLayer>& outLayers
    );

    [[nodiscard]] static QString saveSelectionToVectorLibrary(
        const std::vector<Polyline>& selectedPolylines,
        const QString& category,
        const QString& name
    );

    static bool createUserVectorCategory(const QString& categoryName);
    static bool renameUserVectorItem(const QString& filePath, const QString& newName);
    static bool deleteUserVectorItem(const QString& filePath);

    [[nodiscard]] static QPainterPath polylineToPainterPath(const Polyline& poly);
    [[nodiscard]] static QPixmap renderVectorThumbnail(
        const std::vector<VectorLayer>& layers,
        const QSize& size,
        const QColor& strokeColor,
        const QColor& bgColor = Qt::transparent,
        const QRectF& stockBoundsMm = QRectF(),
        const QColor& stockStrokeColor = QColor(217, 119, 36, 160)
    );

    // 3D Relief Library (Subphase 5B)
    [[nodiscard]] static QString userReliefLibraryDir();
    [[nodiscard]] static QStringList defaultReliefCategories();
    [[nodiscard]] static QStringList listReliefCategories();
    [[nodiscard]] static std::vector<ReliefLibraryItem> scanReliefLibrary();

    static bool loadReliefMesh(
        const ReliefLibraryItem& item,
        relief::Mesh3D& outMesh,
        std::string* errorMsg = nullptr
    );

    [[nodiscard]] static QString saveActiveReliefToLibrary(
        const relief::HeightfieldMatrix& heightfield,
        const QString& category,
        const QString& name
    );

    static bool createUserReliefCategory(const QString& categoryName);
    static bool renameUserReliefItem(const QString& filePath, const QString& newName);
    static bool deleteUserReliefItem(const QString& filePath);

    [[nodiscard]] static QImage renderReliefThumbnail(
        const relief::Mesh3D& mesh,
        const QSize& size = QSize(160, 160)
    );
    [[nodiscard]] static QPixmap cachedReliefThumbnail(
        const ReliefLibraryItem& item,
        const relief::Mesh3D* preloadedMesh = nullptr,
        const QSize& size = QSize(160, 160)
    );
};

} // namespace degmill::core
