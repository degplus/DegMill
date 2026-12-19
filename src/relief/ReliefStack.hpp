// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "ReliefLayer.hpp"
#include "ReliefCompositor.hpp"
#include "core/DegPackage.hpp"
#include <vector>
#include <memory>
#include <string>

namespace degmill::relief {

class ReliefStack {
public:
    ReliefStack();
    explicit ReliefStack(int width, int height, double physicalW = 100.0, double physicalH = 100.0);
    ReliefStack(const ReliefStack& other);
    ReliefStack& operator=(const ReliefStack& other);
    ReliefStack(ReliefStack&& other) noexcept = default;
    ReliefStack& operator=(ReliefStack&& other) noexcept = default;
    ~ReliefStack() = default;

    // Layer Management (CRUD)
    size_t addLayer(const std::string& name = "Relief Layer", BlendMode mode = BlendMode::Add, ReliefSide side = ReliefSide::Front);
    void addLayer(std::shared_ptr<ReliefLayer> layer);
    void insertLayer(size_t index, std::shared_ptr<ReliefLayer> layer);
    bool removeLayer(size_t index);
    bool moveLayer(size_t fromIndex, size_t toIndex);
    std::shared_ptr<ReliefLayer> duplicateLayer(size_t index);
    bool mergeLayerDown(size_t index);
    bool resetActiveLayer();
    void clear();

    [[nodiscard]] size_t layerCount() const noexcept { return m_layers.size(); }
    [[nodiscard]] bool empty() const noexcept { return m_layers.empty(); }

    [[nodiscard]] std::shared_ptr<ReliefLayer> layerAt(size_t index);
    [[nodiscard]] std::shared_ptr<const ReliefLayer> layerAt(size_t index) const;

    [[nodiscard]] const std::vector<std::shared_ptr<ReliefLayer>>& layers() const noexcept { return m_layers; }
    [[nodiscard]] std::vector<std::shared_ptr<ReliefLayer>> layersForSide(ReliefSide side) const;

    // Active Layer & Side Tracking
    [[nodiscard]] size_t activeLayerIndex() const noexcept { return m_activeLayerIndex; }
    void setActiveLayerIndex(size_t index) noexcept;
    [[nodiscard]] std::shared_ptr<ReliefLayer> activeLayer();
    [[nodiscard]] std::shared_ptr<const ReliefLayer> activeLayer() const;

    [[nodiscard]] ReliefSide activeSide() const noexcept { return m_activeSide; }
    void setActiveSide(ReliefSide side) noexcept;

    // Dimensions
    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }
    [[nodiscard]] double physicalWidth() const noexcept { return m_physicalWidth; }
    [[nodiscard]] double physicalHeight() const noexcept { return m_physicalHeight; }
    void setDimensions(int width, int height, double physicalW, double physicalH);

    [[nodiscard]] HeightfieldMatrix composite(float refZ = 10.0f) const;
    [[nodiscard]] HeightfieldMatrix compositeSide(ReliefSide side, float refZ = 10.0f) const;
    [[nodiscard]] const HeightfieldMatrix& cachedComposite(float refZ = 10.0f) const;
    void invalidateComposite() noexcept { m_compositeDirty = true; }

    // Transformations
    void mirror(bool horizontal, bool vertical);
    void rotate90(int turns);
    void invertZ();
    void crop(double relMinXMm, double relMinYMm, double cropWidthMm, double cropHeightMm, int targetWidth, int targetHeight);

    // Persistence with degcore::DegPackage
    [[nodiscard]] std::string serializeStackJson() const;
    bool deserializeStackJson(const std::string& jsonStr, std::string* errorMsg = nullptr);
    void saveToPackage(degmill::core::DegPackage& package) const;
    bool loadFromPackage(const degmill::core::DegPackage& package, std::string* errorMsg = nullptr);

private:
    int m_width{100};
    int m_height{100};
    double m_physicalWidth{100.0};
    double m_physicalHeight{100.0};
    size_t m_activeLayerIndex{0};
    ReliefSide m_activeSide{ReliefSide::Front};

    std::vector<std::shared_ptr<ReliefLayer>> m_layers;
    mutable HeightfieldMatrix m_cachedComposite;
    mutable bool m_compositeDirty{true};
};

} // namespace degmill::relief
