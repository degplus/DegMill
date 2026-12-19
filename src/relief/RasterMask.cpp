// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "RasterMask.hpp"
#include <algorithm>
#include <cmath>

namespace degmill::relief {

RasterMask::RasterMask(int width, int height, uint8_t defaultVal)
    : m_width(std::max(0, width)), m_height(std::max(0, height)) {
    m_mask.assign(static_cast<size_t>(m_width) * m_height, defaultVal);
}

void RasterMask::resize(int width, int height, uint8_t defaultVal) {
    m_width = std::max(0, width);
    m_height = std::max(0, height);
    m_mask.assign(static_cast<size_t>(m_width) * m_height, defaultVal);
}

void RasterMask::clear(uint8_t val) {
    std::fill(m_mask.begin(), m_mask.end(), val);
}

void RasterMask::fill(uint8_t val) {
    std::fill(m_mask.begin(), m_mask.end(), val);
}

void RasterMask::rasterizePolygon(const degmill::core::Polyline& poly, double dx, double dy, uint8_t fillVal) {
    if (poly.pointCount() < 3 || m_width <= 0 || m_height <= 0 || dx <= 1e-12 || dy <= 1e-12) return;

    std::vector<degmill::core::Polyline> polys = {poly};
    rasterizePolygons(polys, dx, dy, fillVal);
}

void RasterMask::rasterizePolygons(const std::vector<degmill::core::Polyline>& polys, double dx, double dy, uint8_t fillVal) {
    if (m_width <= 0 || m_height <= 0 || dx <= 1e-12 || dy <= 1e-12) return;

    struct Edge {
        double yMin;
        double yMax;
        double xAtYMin;
        double invSlope; // dx / dy
    };

    std::vector<Edge> allEdges;

    for (const auto& poly : polys) {
        size_t n = poly.pointCount();
        if (n < 3) continue;

        for (size_t i = 0; i < n; ++i) {
            size_t nextIdx = (i + 1 == n) ? 0 : i + 1;
            const auto& p1 = poly.pointAt(i);
            const auto& p2 = poly.pointAt(nextIdx);

            if (std::abs(p1.y - p2.y) < 1e-9) continue; // skip horizontal edges

            Edge edge;
            if (p1.y < p2.y) {
                edge.yMin = p1.y;
                edge.yMax = p2.y;
                edge.xAtYMin = p1.x;
                edge.invSlope = (p2.x - p1.x) / (p2.y - p1.y);
            } else {
                edge.yMin = p2.y;
                edge.yMax = p1.y;
                edge.xAtYMin = p2.x;
                edge.invSlope = (p1.x - p2.x) / (p1.y - p2.y);
            }
            allEdges.push_back(edge);
        }
    }

    if (allEdges.empty()) return;

    for (int y = 0; y < m_height; ++y) {
        double py = (static_cast<double>(y) + 0.5) * dy;
        std::vector<double> intersections;

        for (const auto& edge : allEdges) {
            if (py >= edge.yMin && py < edge.yMax) {
                double xInt = edge.xAtYMin + (py - edge.yMin) * edge.invSlope;
                intersections.push_back(xInt);
            }
        }

        std::sort(intersections.begin(), intersections.end());

        for (size_t i = 0; i + 1 < intersections.size(); i += 2) {
            double xStartPhys = intersections[i];
            double xEndPhys = intersections[i + 1];
            if (xEndPhys < 0.0 || xStartPhys >= static_cast<double>(m_width) * dx) {
                continue;
            }

            int xStart = std::clamp(static_cast<int>(std::floor(xStartPhys / dx)), 0, m_width - 1);
            int xEnd = std::clamp(static_cast<int>(std::floor(xEndPhys / dx)), 0, m_width - 1);

            size_t rowOffset = static_cast<size_t>(y) * m_width;
            for (int x = xStart; x <= xEnd; ++x) {
                m_mask[rowOffset + x] = fillVal;
            }
        }
    }
}

} // namespace degmill::relief
