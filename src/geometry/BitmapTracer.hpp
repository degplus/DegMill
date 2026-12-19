// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>
#include <map>
#include <cstdint>

namespace degmill::geometry {

struct TraceOptions {
    int threshold{128};             // 0-255 luminance cutoff (or -1 for Otsu)
    int turdSize{2};                // Minimum pixel area to keep (despeckle)
    double cornerThreshold{1.0};    // Corner sharpness parameter alphamax (0..1.334)
    double optTolerance{0.2};       // Curve optimization tolerance (0..1.0)
    bool colorQuantization{false};  // Multi-level posterized vectorization
    int numColorLevels{4};          // Number of color quantization bands
    bool preserveCurves{false};     // Emit native cubic Bezier nodes instead of line tessellation
    bool sanitizeTopology{false};   // Clean degenerate spans and normalize CCW outer / CW hole orientation
};

struct RgbColor {
    uint8_t r{0};
    uint8_t g{0};
    uint8_t b{0};
    int pixelCount{0};
    double ratio{0.0};
};

struct QuantizedImage {
    int width{0};
    int height{0};
    std::vector<RgbColor> palette;  // Sorted dark -> light (at most 16 entries)
    std::vector<uint8_t> indices;   // Palette index per pixel; 255 = transparent background
};

class BitmapTracer {
public:
    static std::vector<Polyline> traceGrayscale(
        const uint8_t* grayPixels,
        int width,
        int height,
        const TraceOptions& options = {}
    );

    static std::vector<Polyline> traceRGBA(
        const uint8_t* rgbaPixels,
        int width,
        int height,
        const TraceOptions& options = {}
    );

    static std::map<int, std::vector<Polyline>> traceMultiColor(
        const uint8_t* rgbaPixels,
        int width,
        int height,
        int colorLevels = 4,
        const TraceOptions& options = {}
    );

    static QuantizedImage quantizePaletteRGBA(
        const uint8_t* rgbaPixels,
        int width,
        int height,
        int colorLevels = 4
    );

    static std::vector<Polyline> traceSelectedPaletteColors(
        const QuantizedImage& quantized,
        const std::vector<bool>& selectedMask,
        const TraceOptions& options = {}
    );

    static std::vector<Polyline> mapPixelPolylinesToWorld(
        const std::vector<Polyline>& pixelPolys,
        int imgWidthPx,
        int imgHeightPx,
        double originX,
        double originY,
        double widthMm,
        double heightMm,
        double rotationDeg = 0.0,
        bool sanitizeAndOrient = true
    );

    static void sanitizeAndOrientPolylines(std::vector<Polyline>& polylines, double duplicateTol = 0.01);

    static int calculateOtsuThreshold(const uint8_t* grayPixels, int width, int height);
};

} // namespace degmill::geometry
