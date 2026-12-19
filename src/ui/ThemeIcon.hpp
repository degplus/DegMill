// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <QIcon>
#include <QString>

namespace degmill::ui {

/**
 * @brief Utility for theme-aware icon retrieval.
 *
 * In Dark mode (default), returns the canonical SVG icon as-is.
 * In Light mode, renders vector SVG icons with neutral strokes (#e4e4e7 / white)
 * transformed into crisp charcoal black (#18181B) while preserving mechanical
 * amber (#D97724) and secondary gray (#A1A1AA) unchanged.
 */
class ThemeIcon {
public:
    [[nodiscard]] static QIcon get(const QString& resourcePath, bool isLight);
    static void clearCache();
};

} // namespace degmill::ui
