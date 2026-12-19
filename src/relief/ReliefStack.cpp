// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ReliefStack.hpp"
#include <algorithm>
#include <stdexcept>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace degmill::relief {

ReliefStack::ReliefStack()
    : m_width(100), m_height(100), m_physicalWidth(100.0), m_physicalHeight(100.0),
      m_cachedComposite(100, 100, 100.0, 100.0, 0.0f),
      m_compositeDirty(true) {}

ReliefStack::ReliefStack(int width, int height, double physicalW, double physicalH)
    : m_width(std::max(1, width)),
      m_height(std::max(1, height)),
      m_physicalWidth(physicalW > 0.0 ? physicalW : 100.0),
      m_physicalHeight(physicalH > 0.0 ? physicalH : 100.0),
      m_cachedComposite(m_width, m_height, m_physicalWidth, m_physicalHeight, 0.0f),
      m_compositeDirty(true) {}

ReliefStack::ReliefStack(const ReliefStack& other)
    : m_width(other.m_width),
      m_height(other.m_height),
      m_physicalWidth(other.m_physicalWidth),
      m_physicalHeight(other.m_physicalHeight),
      m_activeLayerIndex(other.m_activeLayerIndex),
      m_activeSide(other.m_activeSide),
      m_compositeDirty(true)
{
    m_layers.reserve(other.m_layers.size());
    for (const auto& layer : other.m_layers) {
        if (layer) {
            m_layers.push_back(std::make_shared<ReliefLayer>(*layer));
        }
    }
}

ReliefStack& ReliefStack::operator=(const ReliefStack& other) {
    if (this != &other) {
        m_width = other.m_width;
        m_height = other.m_height;
        m_physicalWidth = other.m_physicalWidth;
        m_physicalHeight = other.m_physicalHeight;
        m_activeLayerIndex = other.m_activeLayerIndex;
        m_activeSide = other.m_activeSide;
        m_compositeDirty = true;
        m_layers.clear();
        m_layers.reserve(other.m_layers.size());
        for (const auto& layer : other.m_layers) {
            if (layer) {
                m_layers.push_back(std::make_shared<ReliefLayer>(*layer));
            }
        }
    }
    return *this;
}

size_t ReliefStack::addLayer(const std::string& name, BlendMode mode, ReliefSide side) {
    auto layer = std::make_shared<ReliefLayer>(name, m_width, m_height, m_physicalWidth, m_physicalHeight, mode);
    layer->setSide(side);
    m_layers.push_back(layer);
    m_activeLayerIndex = m_layers.size() - 1;
    m_activeSide = side;
    m_compositeDirty = true;
    return m_activeLayerIndex;
}

void ReliefStack::addLayer(std::shared_ptr<ReliefLayer> layer) {
    if (!layer) return;
    m_activeSide = layer->side();
    m_layers.push_back(std::move(layer));
    m_activeLayerIndex = m_layers.size() - 1;
    m_compositeDirty = true;
}

void ReliefStack::insertLayer(size_t index, std::shared_ptr<ReliefLayer> layer) {
    if (!layer) return;
    if (index >= m_layers.size()) {
        m_layers.push_back(std::move(layer));
        m_activeLayerIndex = m_layers.size() - 1;
    } else {
        m_layers.insert(m_layers.begin() + index, std::move(layer));
        m_activeLayerIndex = index;
    }
    m_compositeDirty = true;
}

bool ReliefStack::removeLayer(size_t index) {
    if (index >= m_layers.size()) return false;
    m_layers.erase(m_layers.begin() + index);
    if (m_layers.empty()) {
        m_activeLayerIndex = 0;
    } else if (m_activeLayerIndex >= m_layers.size()) {
        m_activeLayerIndex = m_layers.size() - 1;
    } else if (m_activeLayerIndex > index) {
        --m_activeLayerIndex;
    }
    m_compositeDirty = true;
    return true;
}

bool ReliefStack::moveLayer(size_t fromIndex, size_t toIndex) {
    if (fromIndex >= m_layers.size() || toIndex >= m_layers.size() || fromIndex == toIndex) {
        return false;
    }
    auto layer = m_layers[fromIndex];
    m_layers.erase(m_layers.begin() + fromIndex);
    m_layers.insert(m_layers.begin() + toIndex, layer);
    m_activeLayerIndex = toIndex;
    m_compositeDirty = true;
    return true;
}

std::shared_ptr<ReliefLayer> ReliefStack::duplicateLayer(size_t index) {
    if (index >= m_layers.size()) return nullptr;
    const auto& src = m_layers[index];
    auto clone = std::make_shared<ReliefLayer>(
        src->name() + " Copy",
        src->matrix(),
        src->blendMode(),
        src->opacity(),
        src->isVisible(),
        src->isInvertZ()
    );
    clone->setLocked(src->isLocked());
    for (const auto& mask : src->clippingMasks()) {
        clone->addClippingMask(mask);
    }
    m_layers.insert(m_layers.begin() + index + 1, clone);
    m_activeLayerIndex = index + 1;
    m_compositeDirty = true;
    return clone;
}

bool ReliefStack::mergeLayerDown(size_t index) {
    if (index == 0 || index >= m_layers.size()) return false;

    auto bottom = m_layers[index - 1];
    auto top = m_layers[index];

    std::vector<std::shared_ptr<ReliefLayer>> pairLayers = {bottom, top};
    HeightfieldMatrix merged = ReliefCompositor::composite(pairLayers, m_width, m_height, m_physicalWidth, m_physicalHeight);

    bottom->setMatrix(std::move(merged));
    m_layers.erase(m_layers.begin() + index);
    m_activeLayerIndex = index - 1;
    m_compositeDirty = true;
    return true;
}

bool ReliefStack::resetActiveLayer() {
    if (m_layers.empty()) {
        addLayer("Relief Layer 1", BlendMode::Add, ReliefSide::Front);
        addLayer("Relief Layer 1", BlendMode::Add, ReliefSide::Back);
        setActiveSide(ReliefSide::Front);
        setActiveLayerIndex(0);
        m_compositeDirty = true;
        return true;
    }
    auto layer = activeLayer();
    if (!layer) {
        layer = m_layers.front();
    }
    if (!layer) {
        return false;
    }
    layer->matrix().fill(0.0f);
    m_compositeDirty = true;
    return true;
}

void ReliefStack::clear() {
    m_layers.clear();
    m_activeLayerIndex = 0;
    m_compositeDirty = true;
}

std::shared_ptr<ReliefLayer> ReliefStack::layerAt(size_t index) {
    if (index >= m_layers.size()) return nullptr;
    return m_layers[index];
}

std::shared_ptr<const ReliefLayer> ReliefStack::layerAt(size_t index) const {
    if (index >= m_layers.size()) return nullptr;
    return m_layers[index];
}

void ReliefStack::setActiveLayerIndex(size_t index) noexcept {
    if (index < m_layers.size()) {
        m_activeLayerIndex = index;
    }
}

std::shared_ptr<ReliefLayer> ReliefStack::activeLayer() {
    if (m_activeLayerIndex < m_layers.size() && m_layers[m_activeLayerIndex] && m_layers[m_activeLayerIndex]->side() == m_activeSide) {
        return m_layers[m_activeLayerIndex];
    }
    for (size_t i = 0; i < m_layers.size(); ++i) {
        if (m_layers[i] && m_layers[i]->side() == m_activeSide) {
            m_activeLayerIndex = i;
            return m_layers[i];
        }
    }
    return nullptr;
}

std::shared_ptr<const ReliefLayer> ReliefStack::activeLayer() const {
    if (m_activeLayerIndex < m_layers.size() && m_layers[m_activeLayerIndex] && m_layers[m_activeLayerIndex]->side() == m_activeSide) {
        return m_layers[m_activeLayerIndex];
    }
    for (size_t i = 0; i < m_layers.size(); ++i) {
        if (m_layers[i] && m_layers[i]->side() == m_activeSide) {
            return m_layers[i];
        }
    }
    return nullptr;
}

void ReliefStack::setDimensions(int width, int height, double physicalW, double physicalH) {
    m_width = std::max(1, width);
    m_height = std::max(1, height);
    m_physicalWidth = (physicalW > 0.0) ? physicalW : 100.0;
    m_physicalHeight = (physicalH > 0.0) ? physicalH : 100.0;
    m_compositeDirty = true;
}

std::vector<std::shared_ptr<ReliefLayer>> ReliefStack::layersForSide(ReliefSide side) const {
    std::vector<std::shared_ptr<ReliefLayer>> result;
    for (const auto& l : m_layers) {
        if (l && l->side() == side) {
            result.push_back(l);
        }
    }
    return result;
}

void ReliefStack::setActiveSide(ReliefSide side) noexcept {
    if (m_activeSide != side) {
        m_activeSide = side;
        m_compositeDirty = true;
    }
    if (m_activeLayerIndex >= m_layers.size() || (m_layers[m_activeLayerIndex] && m_layers[m_activeLayerIndex]->side() != side)) {
        for (size_t i = 0; i < m_layers.size(); ++i) {
            if (m_layers[i] && m_layers[i]->side() == side) {
                m_activeLayerIndex = i;
                break;
            }
        }
    }
}

HeightfieldMatrix ReliefStack::compositeSide(ReliefSide side, float refZ) const {
    auto sideLayers = layersForSide(side);
    return ReliefCompositor::composite(sideLayers, m_width, m_height, m_physicalWidth, m_physicalHeight, refZ);
}

HeightfieldMatrix ReliefStack::composite(float refZ) const {
    return compositeSide(m_activeSide, refZ);
}

const HeightfieldMatrix& ReliefStack::cachedComposite(float refZ) const {
    if (m_compositeDirty) {
        m_cachedComposite = composite(refZ);
        m_compositeDirty = false;
    }
    return m_cachedComposite;
}

void ReliefStack::mirror(bool horizontal, bool vertical) {
    if (!horizontal && !vertical) return;
    for (auto& layer : m_layers) {
        if (layer) layer->mirror(horizontal, vertical);
    }
    m_compositeDirty = true;
}

void ReliefStack::rotate90(int turns) {
    int t = ((turns % 4) + 4) % 4;
    if (t == 0) return;
    for (auto& layer : m_layers) {
        if (layer) layer->rotate90(turns);
    }
    if (t == 1 || t == 3) {
        std::swap(m_width, m_height);
        std::swap(m_physicalWidth, m_physicalHeight);
    }
    m_compositeDirty = true;
}

void ReliefStack::invertZ() {
    for (ReliefSide side : {ReliefSide::Front, ReliefSide::Back}) {
        auto sideLayers = layersForSide(side);
        if (sideLayers.empty()) continue;

        HeightfieldMatrix comp = compositeSide(side);
        if (comp.isZero()) continue;

        const float compMin = comp.minZ();
        const float compMax = comp.maxZ();

        std::vector<std::shared_ptr<ReliefLayer>> activeSideLayers;
        for (const auto& layer : sideLayers) {
            if (layer && layer->isVisible() && layer->opacity() > 0.0f && !layer->matrix().isZero()) {
                activeSideLayers.push_back(layer);
            }
        }
        if (activeSideLayers.empty()) continue;

        const auto& base = activeSideLayers[0];
        bool canInvertAdditively = (base->blendMode() == BlendMode::Add) &&
                                   (base->opacity() >= 0.99999f) &&
                                   !base->hasClippingMask() &&
                                   !base->isInvertZ() &&
                                   (base->matrix().width() == m_width && base->matrix().height() == m_height);
        if (canInvertAdditively) {
            for (size_t i = 1; i < activeSideLayers.size(); ++i) {
                const auto mode = activeSideLayers[i]->blendMode();
                if (mode != BlendMode::Add && mode != BlendMode::Subtract) {
                    canInvertAdditively = false;
                    break;
                }
            }
        }

        if (canInvertAdditively) {
            base->matrix().invertEnvelope(compMin, compMax);
            for (size_t i = 1; i < activeSideLayers.size(); ++i) {
                activeSideLayers[i]->matrix().invert();
            }
        } else {
            comp.invertEnvelope(compMin, compMax);
            base->setMatrix(std::move(comp));
            base->setBlendMode(BlendMode::Add);
            base->setOpacity(1.0f);
            base->setInvertZ(false);
            base->clearClippingMasks();
            for (size_t i = 1; i < activeSideLayers.size(); ++i) {
                activeSideLayers[i]->matrix().fill(0.0f);
            }
        }
    }
    m_compositeDirty = true;
}

void ReliefStack::crop(double relMinXMm, double relMinYMm, double cropWidthMm, double cropHeightMm, int targetWidth, int targetHeight) {
    m_width = std::max(1, targetWidth);
    m_height = std::max(1, targetHeight);
    m_physicalWidth = (cropWidthMm > 1e-6) ? cropWidthMm : 1.0;
    m_physicalHeight = (cropHeightMm > 1e-6) ? cropHeightMm : 1.0;

    for (auto& layer : m_layers) {
        if (!layer) continue;
        if (layer->matrix().empty() || layer->matrix().isZero()) {
            HeightfieldMatrix blank(m_width, m_height, m_physicalWidth, m_physicalHeight, 0.0f);
            layer->setMatrix(std::move(blank));
        } else {
            layer->setMatrix(layer->matrix().cropRegion(
                relMinXMm, relMinYMm, m_physicalWidth, m_physicalHeight, m_width, m_height));
        }
    }
    m_compositeDirty = true;
}

namespace {

std::string sanitizeUtf8(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (size_t i = 0; i < input.size(); ++i) {
        uint8_t c = static_cast<uint8_t>(input[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
        } else if ((c >> 5) == 0x6 && i + 1 < input.size() && (static_cast<uint8_t>(input[i + 1]) >> 6) == 0x2) {
            out.push_back(input[i]);
            out.push_back(input[++i]);
        } else if ((c >> 4) == 0xE && i + 2 < input.size() && (static_cast<uint8_t>(input[i + 1]) >> 6) == 0x2 && (static_cast<uint8_t>(input[i + 2]) >> 6) == 0x2) {
            out.push_back(input[i]);
            out.push_back(input[++i]);
            out.push_back(input[++i]);
        } else if (c >= 0xA0) {
            // Convert Latin-1 code point to 2-byte UTF-8
            out.push_back(static_cast<char>(0xC0 | ((c >> 6) & 0x1F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            out.push_back('?');
        }
    }
    return out;
}

} // namespace

std::string ReliefStack::serializeStackJson() const {
    try {
        json j;
        j["width"] = m_width;
        j["height"] = m_height;
        j["physicalWidth"] = m_physicalWidth;
        j["physicalHeight"] = m_physicalHeight;
        j["activeLayerIndex"] = m_activeLayerIndex;
        j["activeSide"] = reliefSideToString(m_activeSide);

        json layerArray = json::array();
        for (size_t i = 0; i < m_layers.size(); ++i) {
            const auto& layer = m_layers[i];
            json lj;
            lj["index"] = i;
            lj["name"] = sanitizeUtf8(layer->name());
            lj["blendMode"] = blendModeToString(layer->blendMode());
            lj["opacity"] = layer->opacity();
            lj["visible"] = layer->isVisible();
            lj["invertZ"] = layer->isInvertZ();
            lj["locked"] = layer->isLocked();
            lj["side"] = reliefSideToString(layer->side());
            lj["width"] = layer->matrix().width();
            lj["height"] = layer->matrix().height();
            lj["physicalWidth"] = layer->matrix().physicalWidth();
            lj["physicalHeight"] = layer->matrix().physicalHeight();
            lj["file"] = "layer_" + std::to_string(i) + ".bin";
            layerArray.push_back(lj);
        }
        j["layers"] = layerArray;
        return j.dump(2);
    } catch (const std::exception&) {
        return "{\n  \"error\": \"Relief stack serialization failed\"\n}";
    }
}

bool ReliefStack::deserializeStackJson(const std::string& jsonStr, std::string* errorMsg) {
    try {
        auto j = json::parse(jsonStr);
        m_width = j.value("width", 100);
        m_height = j.value("height", 100);
        m_physicalWidth = j.value("physicalWidth", 100.0);
        m_physicalHeight = j.value("physicalHeight", 100.0);
        m_activeLayerIndex = j.value("activeLayerIndex", 0);
        std::string activeSideStr = j.value("activeSide", "Front");
        m_activeSide = stringToReliefSide(activeSideStr);

        m_layers.clear();
        if (j.contains("layers") && j["layers"].is_array()) {
            for (const auto& lj : j["layers"]) {
                std::string name = lj.value("name", "Layer");
                BlendMode mode = stringToBlendMode(lj.value("blendMode", "Add"));
                float opacity = lj.value("opacity", 1.0f);
                bool visible = lj.value("visible", true);
                bool invertZ = lj.value("invertZ", false);
                bool locked = lj.value("locked", false);
                std::string sideStr = lj.value("side", "Front");
                ReliefSide side = stringToReliefSide(sideStr);

                int layerW = lj.value("width", m_width);
                int layerH = lj.value("height", m_height);
                double layerPhysW = lj.value("physicalWidth", m_physicalWidth);
                double layerPhysH = lj.value("physicalHeight", m_physicalHeight);

                HeightfieldMatrix mat(layerW, layerH, layerPhysW, layerPhysH, 0.0f);
                auto layer = std::make_shared<ReliefLayer>(name, std::move(mat), mode, opacity, visible, invertZ, side);
                layer->setLocked(locked);
                m_layers.push_back(layer);
            }
        }
        if (m_activeLayerIndex >= m_layers.size() && !m_layers.empty()) {
            m_activeLayerIndex = m_layers.size() - 1;
        }
        m_compositeDirty = true;
        return true;
    } catch (const std::exception& e) {
        if (errorMsg) *errorMsg = e.what();
        return false;
    }
}

void ReliefStack::saveToPackage(degmill::core::DegPackage& package) const {
    package.addEntry("reliefs/stack.json", serializeStackJson());
    for (size_t i = 0; i < m_layers.size(); ++i) {
        const auto& layer = m_layers[i];
        std::vector<uint8_t> compressed = layer->matrix().compressZlib();
        std::string fileName = "reliefs/layer_" + std::to_string(i) + ".bin";
        package.addEntry(fileName, compressed);
    }
}

bool ReliefStack::loadFromPackage(const degmill::core::DegPackage& package, std::string* errorMsg) {
    if (!package.hasEntry("reliefs/stack.json")) {
        if (errorMsg) *errorMsg = "Package missing reliefs/stack.json";
        return false;
    }

    std::string jsonStr = package.getTextEntry("reliefs/stack.json");
    try {
        auto j = json::parse(jsonStr);
        m_width = j.value("width", 100);
        m_height = j.value("height", 100);
        m_physicalWidth = j.value("physicalWidth", 100.0);
        m_physicalHeight = j.value("physicalHeight", 100.0);
        m_activeLayerIndex = j.value("activeLayerIndex", 0);

        m_layers.clear();
        if (j.contains("layers") && j["layers"].is_array()) {
            for (const auto& lj : j["layers"]) {
                std::string name = lj.value("name", "Layer");
                BlendMode mode = stringToBlendMode(lj.value("blendMode", "Add"));
                float opacity = lj.value("opacity", 1.0f);
                bool visible = lj.value("visible", true);
                bool invertZ = lj.value("invertZ", false);
                bool locked = lj.value("locked", false);
                std::string binFile = lj.value("file", "");

                HeightfieldMatrix mat(m_width, m_height, m_physicalWidth, m_physicalHeight, 0.0f);
                std::string packageBinPath = "reliefs/" + binFile;
                if (!binFile.empty() && package.hasEntry(packageBinPath)) {
                    const auto& compData = package.getBinaryEntry(packageBinPath);
                    mat = HeightfieldMatrix::decompressZlib(compData.data(), compData.size(), m_width, m_height, m_physicalWidth, m_physicalHeight);
                }

                auto layer = std::make_shared<ReliefLayer>(name, std::move(mat), mode, opacity, visible, invertZ);
                layer->setLocked(locked);
                m_layers.push_back(layer);
            }
        }
        if (m_activeLayerIndex >= m_layers.size() && !m_layers.empty()) {
            m_activeLayerIndex = m_layers.size() - 1;
        }
        m_compositeDirty = true;
        return true;
    } catch (const std::exception& e) {
        if (errorMsg) *errorMsg = e.what();
        return false;
    }
}

} // namespace degmill::relief
