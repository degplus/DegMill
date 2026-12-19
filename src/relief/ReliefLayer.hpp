// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "RasterMask.hpp"
#include "core/Polyline.hpp"
#include <string>
#include <vector>
#include <memory>
#include <algorithm>

namespace degmill::relief {

class ReliefLayer {
public:
    explicit ReliefLayer(std::string name = "Relief Layer",
                         int width = 100, int height = 100,
                         double physicalW = 100.0, double physicalH = 100.0,
                         BlendMode blendMode = BlendMode::Add);

    explicit ReliefLayer(std::string name, HeightfieldMatrix matrix,
                         BlendMode blendMode = BlendMode::Add,
                         float opacity = 1.0f, bool visible = true, bool invertZ = false,
                         ReliefSide side = ReliefSide::Front);

    ReliefLayer(const ReliefLayer& other);
    ReliefLayer& operator=(const ReliefLayer& other);
    ReliefLayer(ReliefLayer&& other) noexcept = default;
    ReliefLayer& operator=(ReliefLayer&& other) noexcept = default;

    ~ReliefLayer() = default;

    // Metadata
    [[nodiscard]] const std::string& name() const noexcept { return m_name; }
    void setName(std::string name) { m_name = std::move(name); }

    [[nodiscard]] ReliefSide side() const noexcept { return m_side; }
    void setSide(ReliefSide side) noexcept { m_side = side; }

    [[nodiscard]] BlendMode blendMode() const noexcept { return m_blendMode; }
    void setBlendMode(BlendMode mode) noexcept { m_blendMode = mode; }

    [[nodiscard]] float opacity() const noexcept { return m_opacity; }
    void setOpacity(float opacity) noexcept { m_opacity = std::clamp(opacity, 0.0f, 1.0f); }

    [[nodiscard]] bool isVisible() const noexcept { return m_visible; }
    void setVisible(bool visible) noexcept { m_visible = visible; }

    [[nodiscard]] bool isInvertZ() const noexcept { return m_invertZ; }
    void setInvertZ(bool invert) noexcept { m_invertZ = invert; }

    [[nodiscard]] bool isLocked() const noexcept { return m_locked; }
    void setLocked(bool locked) noexcept { m_locked = locked; }

    // Matrix
    [[nodiscard]] const HeightfieldMatrix& matrix() const noexcept { return m_matrix; }
    [[nodiscard]] HeightfieldMatrix& matrix() noexcept { return m_matrix; }
    [[nodiscard]] const HeightfieldMatrix& heightfield() const noexcept { return m_matrix; }
    [[nodiscard]] HeightfieldMatrix& heightfield() noexcept { return m_matrix; }
    void setMatrix(HeightfieldMatrix mat) { m_matrix = std::move(mat); m_maskDirty = true; }
    void mirror(bool horizontal, bool vertical);
    void rotate90(int turns);
    bool invertZEnvelope();

    // Vector Clipping Mask
    [[nodiscard]] const std::vector<degmill::core::Polyline>& clippingMasks() const noexcept { return m_clippingMasks; }
    void addClippingMask(const degmill::core::Polyline& poly);
    void clearClippingMasks();
    [[nodiscard]] bool hasClippingMask() const noexcept { return !m_clippingMasks.empty(); }

    [[nodiscard]] const RasterMask* rasterMask() const;
    void updateRasterMask() const;

private:
    std::string m_name;
    HeightfieldMatrix m_matrix;
    BlendMode m_blendMode{BlendMode::Add};
    float m_opacity{1.0f};
    bool m_visible{true};
    bool m_invertZ{false};
    bool m_locked{false};
    ReliefSide m_side{ReliefSide::Front};

    std::vector<degmill::core::Polyline> m_clippingMasks;
    mutable std::unique_ptr<RasterMask> m_rasterMask;
    mutable bool m_maskDirty{true};
};

} // namespace degmill::relief
