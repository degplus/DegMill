// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ReliefPreviewSession.hpp"
#include "ReliefCompositor.hpp"
#include <vector>

namespace degmill::relief {

void ReliefPreviewSession::begin(const ReliefStack& stack) {
    m_targetSide = stack.activeSide();
    m_targetLayerIndex = stack.activeLayerIndex();
    const auto active = stack.activeLayer();
    if (active) {
        const auto& allLayers = stack.layers();
        for (size_t i = 0; i < allLayers.size(); ++i) {
            if (allLayers[i] == active) {
                m_targetLayerIndex = i;
                break;
            }
        }
    }
    m_active = true;
}

void ReliefPreviewSession::cancel() noexcept {
    m_active = false;
    m_targetLayerIndex = 0;
}

HeightfieldMatrix ReliefPreviewSession::buildCompositePreview(
    const ReliefStack& stack,
    const HeightfieldMatrix& candidateActiveMatrix,
    float refZ,
    bool matchCandidateResolution
) const {
    const auto& allLayers = stack.layers();
    if (allLayers.empty()) {
        return candidateActiveMatrix;
    }

    const ReliefSide side = m_active ? m_targetSide : stack.activeSide();
    std::shared_ptr<const ReliefLayer> targetLayer;
    if (m_active && m_targetLayerIndex < allLayers.size() && allLayers[m_targetLayerIndex] &&
        allLayers[m_targetLayerIndex]->side() == side) {
        targetLayer = allLayers[m_targetLayerIndex];
    } else {
        targetLayer = stack.activeLayer();
    }

    std::vector<std::shared_ptr<ReliefLayer>> sideLayers;
    sideLayers.reserve(allLayers.size());

    bool substituted = false;
    for (const auto& layer : allLayers) {
        if (!layer || layer->side() != side) continue;
        if (layer == targetLayer && !substituted) {
            auto tempLayer = std::make_shared<ReliefLayer>(
                layer->name(),
                candidateActiveMatrix,
                layer->blendMode(),
                layer->opacity(),
                layer->isVisible(),
                layer->isInvertZ(),
                layer->side()
            );
            for (const auto& maskPoly : layer->clippingMasks()) {
                tempLayer->addClippingMask(maskPoly);
            }
            sideLayers.push_back(std::move(tempLayer));
            substituted = true;
        } else {
            sideLayers.push_back(layer);
        }
    }

    if (!substituted) {
        auto extraLayer = std::make_shared<ReliefLayer>(
            "Preview Layer",
            candidateActiveMatrix,
            BlendMode::Add,
            1.0f,
            true,
            false,
            side
        );
        sideLayers.push_back(std::move(extraLayer));
    }

    const int targetW = (matchCandidateResolution && !candidateActiveMatrix.empty())
        ? candidateActiveMatrix.width()
        : stack.width();
    const int targetH = (matchCandidateResolution && !candidateActiveMatrix.empty())
        ? candidateActiveMatrix.height()
        : stack.height();

    return ReliefCompositor::composite(
        sideLayers,
        targetW,
        targetH,
        stack.physicalWidth(),
        stack.physicalHeight(),
        refZ
    );
}

} // namespace degmill::relief
