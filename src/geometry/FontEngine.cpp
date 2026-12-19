// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "FontEngine.hpp"
#include "BezierCurve.hpp"
#include "TransformEngine.hpp"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <cmath>
#include <sstream>
#include <iostream>

namespace degmill::geometry {

struct DecomposeContext {
    std::vector<Polyline> contours;
    Polyline currentContour{true};
    Point2D currentPt{0, 0};
    double scale{1.0 / 64.0};
    Point2D pen{0, 0};
};

namespace {

int ftMoveTo(const FT_Vector* to, void* user) {
    auto* ctx = static_cast<DecomposeContext*>(user);
    if (!ctx->currentContour.empty()) {
        ctx->contours.push_back(ctx->currentContour);
        ctx->currentContour = Polyline(true);
    }
    ctx->currentPt = Point2D(ctx->pen.x + to->x * ctx->scale, ctx->pen.y + to->y * ctx->scale);
    ctx->currentContour.addPoint(ctx->currentPt);
    return 0;
}

int ftLineTo(const FT_Vector* to, void* user) {
    auto* ctx = static_cast<DecomposeContext*>(user);
    Point2D pt(ctx->pen.x + to->x * ctx->scale, ctx->pen.y + to->y * ctx->scale);
    ctx->currentContour.addPoint(pt);
    ctx->currentPt = pt;
    return 0;
}

int ftConicTo(const FT_Vector* control, const FT_Vector* to, void* user) {
    auto* ctx = static_cast<DecomposeContext*>(user);
    Point2D p0 = ctx->currentPt;
    Point2D q(ctx->pen.x + control->x * ctx->scale, ctx->pen.y + control->y * ctx->scale);
    Point2D p3(ctx->pen.x + to->x * ctx->scale, ctx->pen.y + to->y * ctx->scale);

    Point2D p1 = p0 + (q - p0) * (2.0 / 3.0);
    Point2D p2 = p3 + (q - p3) * (2.0 / 3.0);

    if (!ctx->currentContour.empty()) {
        auto& lastNode = ctx->currentContour.nodes().back();
        lastNode.handleOut = p1;
        lastNode.hasHandleOut = true;
    }

    core::Node2D newNode(p3, core::NodeType::Smooth);
    newNode.handleIn = p2;
    newNode.hasHandleIn = true;
    ctx->currentContour.addNode(newNode);
    ctx->currentPt = p3;
    return 0;
}

int ftCubicTo(const FT_Vector* control1, const FT_Vector* control2, const FT_Vector* to, void* user) {
    auto* ctx = static_cast<DecomposeContext*>(user);
    Point2D p1(ctx->pen.x + control1->x * ctx->scale, ctx->pen.y + control1->y * ctx->scale);
    Point2D p2(ctx->pen.x + control2->x * ctx->scale, ctx->pen.y + control2->y * ctx->scale);
    Point2D p3(ctx->pen.x + to->x * ctx->scale, ctx->pen.y + to->y * ctx->scale);

    if (!ctx->currentContour.empty()) {
        auto& lastNode = ctx->currentContour.nodes().back();
        lastNode.handleOut = p1;
        lastNode.hasHandleOut = true;
    }

    core::Node2D newNode(p3, core::NodeType::Smooth);
    newNode.handleIn = p2;
    newNode.hasHandleIn = true;
    ctx->currentContour.addNode(newNode);
    ctx->currentPt = p3;
    return 0;
}

} // namespace

struct FontEngine::Impl {
    FT_Library library{nullptr};
    FT_Face face{nullptr};
    bool loaded{false};
    std::vector<uint8_t> memoryBuffer;

    Impl() {
        FT_Init_FreeType(&library);
    }

    ~Impl() {
        if (face) {
            FT_Done_Face(face);
            face = nullptr;
        }
        if (library) {
            FT_Done_FreeType(library);
            library = nullptr;
        }
    }
};

FontEngine::FontEngine() : m_impl(std::make_unique<Impl>()) {}
FontEngine::~FontEngine() = default;

FontEngine::FontEngine(FontEngine&&) noexcept = default;
FontEngine& FontEngine::operator=(FontEngine&&) noexcept = default;

bool FontEngine::loadFont(const std::string& fontFilePath) {
    if (!m_impl->library) return false;
    if (m_impl->face) {
        FT_Done_Face(m_impl->face);
        m_impl->face = nullptr;
        m_impl->loaded = false;
    }
    m_impl->memoryBuffer.clear();

    FT_Error err = FT_New_Face(m_impl->library, fontFilePath.c_str(), 0, &m_impl->face);
    if (err != 0) {
        return false;
    }
    m_impl->loaded = true;
    return true;
}

bool FontEngine::loadFontFromMemory(const uint8_t* data, size_t size) {
    if (!m_impl->library || !data || size == 0) return false;
    if (m_impl->face) {
        FT_Done_Face(m_impl->face);
        m_impl->face = nullptr;
        m_impl->loaded = false;
    }
    m_impl->memoryBuffer.assign(data, data + size);

    FT_Error err = FT_New_Memory_Face(
        m_impl->library,
        m_impl->memoryBuffer.data(),
        static_cast<FT_Long>(m_impl->memoryBuffer.size()),
        0,
        &m_impl->face
    );
    if (err != 0) {
        return false;
    }
    m_impl->loaded = true;
    return true;
}

bool FontEngine::isLoaded() const noexcept {
    return m_impl && m_impl->loaded;
}

std::vector<Polyline> FontEngine::textToVectors(
    const std::string& text,
    const Point2D& origin,
    const TextOptions& options
) {
    std::vector<Polyline> result;
    if (!isLoaded() || text.empty() || options.fontSize <= 0.0) return result;

    FT_Set_Pixel_Sizes(m_impl->face, 0, static_cast<FT_UInt>(options.fontSize));

    FT_Outline_Funcs funcs;
    funcs.move_to = ftMoveTo;
    funcs.line_to = ftLineTo;
    funcs.conic_to = ftConicTo;
    funcs.cubic_to = ftCubicTo;
    funcs.shift = 0;
    funcs.delta = 0;

    // Split lines
    std::vector<std::string> lines;
    std::istringstream stream(text);
    std::string lineStr;
    while (std::getline(stream, lineStr)) {
        lines.push_back(lineStr);
    }
    if (lines.empty()) return result;

    const double lineHeight = options.fontSize * options.lineSpacing;
    double currentY = origin.y;

    for (const auto& line : lines) {
        // Measure line width for alignment
        double totalLineWidth = 0.0;
        FT_UInt prevGlyph = 0;
        for (char c : line) {
            FT_UInt glyphIdx = FT_Get_Char_Index(m_impl->face, static_cast<unsigned char>(c));
            if (options.useKerning && prevGlyph != 0 && glyphIdx != 0) {
                FT_Vector kern;
                FT_Get_Kerning(m_impl->face, prevGlyph, glyphIdx, FT_KERNING_DEFAULT, &kern);
                totalLineWidth += kern.x / 64.0;
            }
            if (FT_Load_Glyph(m_impl->face, glyphIdx, FT_LOAD_NO_BITMAP) == 0) {
                totalLineWidth += (m_impl->face->glyph->advance.x / 64.0) + options.tracking;
            }
            prevGlyph = glyphIdx;
        }

        double alignOffsetX = 0.0;
        if (options.alignment == TextAlignment::Center) {
            alignOffsetX = -totalLineWidth * 0.5;
        } else if (options.alignment == TextAlignment::Right) {
            alignOffsetX = -totalLineWidth;
        }

        double penX = origin.x + alignOffsetX;
        prevGlyph = 0;

        for (char c : line) {
            FT_UInt glyphIdx = FT_Get_Char_Index(m_impl->face, static_cast<unsigned char>(c));
            if (options.useKerning && prevGlyph != 0 && glyphIdx != 0) {
                FT_Vector kern;
                FT_Get_Kerning(m_impl->face, prevGlyph, glyphIdx, FT_KERNING_DEFAULT, &kern);
                penX += kern.x / 64.0;
            }

            if (FT_Load_Glyph(m_impl->face, glyphIdx, FT_LOAD_NO_BITMAP) == 0) {
                FT_GlyphSlot slot = m_impl->face->glyph;
                if (slot->format == FT_GLYPH_FORMAT_OUTLINE) {
                    DecomposeContext ctx;
                    ctx.pen = Point2D(penX, currentY);
                    ctx.scale = 1.0 / 64.0;

                    FT_Outline_Decompose(&slot->outline, &funcs, &ctx);
                    if (!ctx.currentContour.empty()) {
                        ctx.contours.push_back(ctx.currentContour);
                    }

                    result.insert(result.end(), ctx.contours.begin(), ctx.contours.end());
                }
                penX += (slot->advance.x / 64.0) + options.tracking;
            }
            prevGlyph = glyphIdx;
        }

        currentY -= lineHeight; // Standard CAD/CAM typography down direction
    }

    return result;
}

BoundingBox2D FontEngine::measureText(const std::string& text, const TextOptions& options) {
    auto vectors = textToVectors(text, {0, 0}, options);
    BoundingBox2D bbox;
    for (const auto& poly : vectors) {
        bbox.expandToInclude(poly.boundingBox());
    }
    return bbox;
}

std::vector<Polyline> FontEngine::textAlongCurve(
    const std::string& text,
    const Polyline& curve,
    const TextOptions& options,
    double offsetFromCurve,
    bool alignToCurveTangents
) {
    std::vector<Polyline> result;
    if (!isLoaded() || text.empty() || curve.pointCount() < 2 || options.fontSize <= 0.0) {
        return result;
    }

    // 1. Calculate cumulative arc length along curve
    std::vector<double> cumLens;
    cumLens.push_back(0.0);
    double totalCurveLen = 0.0;

    for (size_t i = 0; i < curve.pointCount() - 1; ++i) {
        double segLen = curve.nodeAt(i).point.distanceTo(curve.nodeAt(i + 1).point);
        totalCurveLen += segLen;
        cumLens.push_back(totalCurveLen);
    }
    if (curve.isClosed() && curve.pointCount() > 2) {
        double segLen = curve.nodeAt(curve.pointCount() - 1).point.distanceTo(curve.nodeAt(0).point);
        totalCurveLen += segLen;
        cumLens.push_back(totalCurveLen);
    }

    if (totalCurveLen < 1e-6) return result;

    auto sampleCurve = [&](double s, Point2D& pos, Point2D& tangent) {
        s = std::clamp(s, 0.0, totalCurveLen);
        size_t segIdx = 0;
        while (segIdx + 1 < cumLens.size() && cumLens[segIdx + 1] < s) {
            segIdx++;
        }
        if (segIdx + 1 >= cumLens.size()) {
            segIdx = cumLens.size() - 2;
        }

        double s0 = cumLens[segIdx];
        double s1 = cumLens[segIdx + 1];
        double segLen = s1 - s0;
        double t = (segLen > 1e-9) ? (s - s0) / segLen : 0.0;

        size_t idxA = segIdx;
        size_t idxB = (segIdx + 1) % curve.pointCount();
        Point2D pA = curve.nodeAt(idxA).point;
        Point2D pB = curve.nodeAt(idxB).point;

        pos = pA + (pB - pA) * t;
        Point2D d = pB - pA;
        double len = d.length();
        tangent = (len > 1e-9) ? (d / len) : Point2D(1, 0);
    };

    FT_Set_Pixel_Sizes(m_impl->face, 0, static_cast<FT_UInt>(options.fontSize));

    FT_Outline_Funcs funcs;
    funcs.move_to = ftMoveTo;
    funcs.line_to = ftLineTo;
    funcs.conic_to = ftConicTo;
    funcs.cubic_to = ftCubicTo;
    funcs.shift = 0;
    funcs.delta = 0;

    double sPos = 0.0;
    FT_UInt prevGlyph = 0;

    for (char c : text) {
        FT_UInt glyphIdx = FT_Get_Char_Index(m_impl->face, static_cast<unsigned char>(c));
        if (options.useKerning && prevGlyph != 0 && glyphIdx != 0) {
            FT_Vector kern;
            FT_Get_Kerning(m_impl->face, prevGlyph, glyphIdx, FT_KERNING_DEFAULT, &kern);
            sPos += kern.x / 64.0;
        }

        if (FT_Load_Glyph(m_impl->face, glyphIdx, FT_LOAD_NO_BITMAP) == 0) {
            FT_GlyphSlot slot = m_impl->face->glyph;
            double adv = (slot->advance.x / 64.0);

            // Center of glyph arc position
            double glyphCenterS = sPos + adv * 0.5;

            Point2D ptOnCurve, tanCurve;
            sampleCurve(glyphCenterS, ptOnCurve, tanCurve);

            Point2D normCurve(-tanCurve.y, tanCurve.x);
            Point2D anchor = ptOnCurve + normCurve * offsetFromCurve;

            double angleDeg = std::atan2(tanCurve.y, tanCurve.x) * (180.0 / std::numbers::pi);

            if (slot->format == FT_GLYPH_FORMAT_OUTLINE) {
                DecomposeContext ctx;
                ctx.pen = Point2D(-adv * 0.5, 0.0); // local center
                ctx.scale = 1.0 / 64.0;

                FT_Outline_Decompose(&slot->outline, &funcs, &ctx);
                if (!ctx.currentContour.empty()) {
                    ctx.contours.push_back(ctx.currentContour);
                }

                for (auto& poly : ctx.contours) {
                    if (alignToCurveTangents) {
                        TransformEngine::rotate(poly, angleDeg, {0, 0});
                    }
                    TransformEngine::translate(poly, anchor.x, anchor.y);
                    result.push_back(poly);
                }
            }

            sPos += adv + options.tracking;
        }
        prevGlyph = glyphIdx;
    }

    return result;
}

} // namespace degmill::geometry
