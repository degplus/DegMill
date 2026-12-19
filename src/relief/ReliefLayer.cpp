// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ReliefLayer.hpp"

namespace degmill::relief {

ReliefLayer::ReliefLayer(std::string name, int width, int height, double physicalW, double physicalH, BlendMode blendMode)
    : m_name(std::move(name)),
      m_matrix(width, height, physicalW, physicalH, 0.0f),
      m_blendMode(blendMode),
      m_opacity(1.0f),
      m_visible(true),
      m_invertZ(false),
      m_locked(false),
      m_maskDirty(true) {}

ReliefLayer::ReliefLayer(std::string name, HeightfieldMatrix matrix, BlendMode blendMode, float opacity, bool visible, bool invertZ, ReliefSide side)
    : m_name(std::move(name)),
      m_matrix(std::move(matrix)),
      m_blendMode(blendMode),
      m_opacity(std::clamp(opacity, 0.0f, 1.0f)),
      m_visible(visible),
      m_invertZ(invertZ),
      m_locked(false),
      m_side(side),
      m_maskDirty(true) {}

ReliefLayer::ReliefLayer(const ReliefLayer& other)
    : m_name(other.m_name),
      m_matrix(other.m_matrix),
      m_blendMode(other.m_blendMode),
      m_opacity(other.m_opacity),
      m_visible(other.m_visible),
      m_invertZ(other.m_invertZ),
      m_locked(other.m_locked),
      m_side(other.m_side),
      m_clippingMasks(other.m_clippingMasks),
      m_maskDirty(true) {}

ReliefLayer& ReliefLayer::operator=(const ReliefLayer& other) {
    if (this != &other) {
        m_name = other.m_name;
        m_matrix = other.m_matrix;
        m_blendMode = other.m_blendMode;
        m_opacity = other.m_opacity;
        m_visible = other.m_visible;
        m_invertZ = other.m_invertZ;
        m_locked = other.m_locked;
        m_side = other.m_side;
        m_clippingMasks = other.m_clippingMasks;
        m_rasterMask.reset();
        m_maskDirty = true;
    }
    return *this;
}

void ReliefLayer::addClippingMask(const degmill::core::Polyline& poly) {
    m_clippingMasks.push_back(poly);
    m_maskDirty = true;
}

void ReliefLayer::clearClippingMasks() {
    m_clippingMasks.clear();
    m_rasterMask.reset();
    m_maskDirty = false;
}

const RasterMask* ReliefLayer::rasterMask() const {
    if (m_clippingMasks.empty()) {
        return nullptr;
    }
    if (m_maskDirty || !m_rasterMask) {
        updateRasterMask();
    }
    return m_rasterMask.get();
}

void ReliefLayer::updateRasterMask() const {
    if (m_clippingMasks.empty()) {
        m_rasterMask.reset();
        m_maskDirty = false;
        return;
    }

    if (!m_rasterMask) {
        m_rasterMask = std::make_unique<RasterMask>(m_matrix.width(), m_matrix.height(), 0);
    } else {
        m_rasterMask->resize(m_matrix.width(), m_matrix.height(), 0);
    }

    m_rasterMask->clear(0);
    m_rasterMask->rasterizePolygons(m_clippingMasks, m_matrix.deltaX(), m_matrix.deltaY(), 255);
    m_maskDirty = false;
}

void ReliefLayer::mirror(bool horizontal, bool vertical) {
    m_matrix.mirror(horizontal, vertical);
    m_maskDirty = true;
}

void ReliefLayer::rotate90(int turns) {
    m_matrix.rotate90(turns);
    m_maskDirty = true;
}

bool ReliefLayer::invertZEnvelope() {
    if (m_matrix.isZero()) return false;
    const float minZ = m_matrix.minZ();
    const float maxZ = m_matrix.maxZ();
    m_matrix.invertEnvelope(minZ, maxZ);
    return true;
}

} // namespace degmill::relief
