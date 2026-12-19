// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "core/Polyline.hpp"
#include <vector>
#include <cstdint>
#include <memory>

namespace degmill::relief {

class RasterMask {
public:
    RasterMask() = default;
    RasterMask(int width, int height, uint8_t defaultVal = 255);

    void resize(int width, int height, uint8_t defaultVal = 255);
    void clear(uint8_t val = 0);
    void fill(uint8_t val = 255);

    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }
    [[nodiscard]] bool empty() const noexcept { return m_mask.empty() || m_width <= 0 || m_height <= 0; }

    [[nodiscard]] bool isInside(int x, int y) const noexcept {
        if (x < 0 || x >= m_width || y < 0 || y >= m_height || m_mask.empty()) return false;
        return m_mask[static_cast<size_t>(y) * m_width + x] > 0;
    }

    [[nodiscard]] uint8_t getAlpha(int x, int y) const noexcept {
        if (x < 0 || x >= m_width || y < 0 || y >= m_height || m_mask.empty()) return 0;
        return m_mask[static_cast<size_t>(y) * m_width + x];
    }

    void set(int x, int y, uint8_t val) noexcept {
        if (x >= 0 && x < m_width && y >= 0 && y < m_height && !m_mask.empty()) {
            m_mask[static_cast<size_t>(y) * m_width + x] = val;
        }
    }

    [[nodiscard]] const uint8_t* data() const noexcept { return m_mask.data(); }
    [[nodiscard]] uint8_t* data() noexcept { return m_mask.data(); }
    [[nodiscard]] const std::vector<uint8_t>& buffer() const noexcept { return m_mask; }

    // Rasterize closed Polylines using scanline parity
    void rasterizePolygon(const degmill::core::Polyline& poly, double dx, double dy, uint8_t fillVal = 255);
    void rasterizePolygons(const std::vector<degmill::core::Polyline>& polys, double dx, double dy, uint8_t fillVal = 255);

private:
    int m_width{0};
    int m_height{0};
    std::vector<uint8_t> m_mask;
};

} // namespace degmill::relief
