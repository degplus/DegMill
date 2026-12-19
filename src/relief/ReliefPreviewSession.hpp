// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefStack.hpp"
#include <memory>

namespace degmill::relief {

/**
 * @brief Non-destructive 3D live preview session for relief creation and filtering.
 *
 * Keeps the document's ReliefStack untouched during interactive slider/control
 * adjustments and builds a temporary composite HeightfieldMatrix with a candidate
 * replacement for the active layer. Undo is recorded only when Apply commits.
 */
class ReliefPreviewSession {
public:
    ReliefPreviewSession() = default;

    void begin(const ReliefStack& stack);
    void cancel() noexcept;

    [[nodiscard]] bool isActive() const noexcept { return m_active; }
    [[nodiscard]] ReliefSide targetSide() const noexcept { return m_targetSide; }
    [[nodiscard]] size_t targetLayerIndex() const noexcept { return m_targetLayerIndex; }

    /**
     * @brief Composites the target side of stack using candidateActiveMatrix in place
     *        of the active layer, without mutating stack.
     */
    [[nodiscard]] HeightfieldMatrix buildCompositePreview(
        const ReliefStack& stack,
        const HeightfieldMatrix& candidateActiveMatrix,
        float refZ = 10.0f,
        bool matchCandidateResolution = false
    ) const;

private:
    bool m_active{false};
    ReliefSide m_targetSide{ReliefSide::Front};
    size_t m_targetLayerIndex{0};
};

} // namespace degmill::relief
