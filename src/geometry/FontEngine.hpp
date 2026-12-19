// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <string>
#include <vector>
#include <memory>
#include <cstdint>

namespace degmill::geometry {

enum class TextAlignment {
    Left,
    Center,
    Right,
    Justified
};

struct TextOptions {
    double fontSize{24.0};
    double tracking{0.0};       // Extra spacing between characters (mm)
    double lineSpacing{1.2};    // Multiplier for line height
    TextAlignment alignment{TextAlignment::Left};
    bool useKerning{true};
};

class FontEngine {
public:
    FontEngine();
    ~FontEngine();

    FontEngine(const FontEngine&) = delete;
    FontEngine& operator=(const FontEngine&) = delete;
    FontEngine(FontEngine&&) noexcept;
    FontEngine& operator=(FontEngine&&) noexcept;

    bool loadFont(const std::string& fontFilePath);
    bool loadFontFromMemory(const uint8_t* data, size_t size);
    [[nodiscard]] bool isLoaded() const noexcept;

    std::vector<Polyline> textToVectors(
        const std::string& text,
        const Point2D& origin = {0.0, 0.0},
        const TextOptions& options = {}
    );

    std::vector<Polyline> textAlongCurve(
        const std::string& text,
        const Polyline& curve,
        const TextOptions& options = {},
        double offsetFromCurve = 0.0,
        bool alignToCurveTangents = true
    );

    BoundingBox2D measureText(const std::string& text, const TextOptions& options = {});

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace degmill::geometry
