// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "HalftoneEngine.hpp"
#include "BezierCurve.hpp"
#include "ClipperEngine.hpp"
#include "VectorDoctor.hpp"

#include <QPainter>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace degmill::geometry {

namespace {

struct LumaField {
    int width{0};
    int height{0};
    std::vector<float> luma; // [0.0 = black, 1.0 = white], row 0 = top of QImage
    core::BitmapLayer bitmap;

    [[nodiscard]] bool valid() const noexcept {
        return width > 0 && height > 0 && !luma.empty() && !bitmap.isEmpty();
    }
};

struct MaskPolygons {
    bool active{false};
    std::vector<std::vector<core::Point2D>> rings;
    core::BoundingBox2D bounds;

    [[nodiscard]] bool contains(double x, double y) const noexcept {
        if (!active) return true;
        if (!bounds.isValid || x < bounds.minPoint.x || x > bounds.maxPoint.x ||
            y < bounds.minPoint.y || y > bounds.maxPoint.y) {
            return false;
        }
        bool inside = false;
        for (const auto& ring : rings) {
            const size_t n = ring.size();
            if (n < 3) continue;
            for (size_t i = 0, j = n - 1; i < n; j = i++) {
                const double yi = ring[i].y;
                const double yj = ring[j].y;
                const bool crosses = ((yi > y) != (yj > y));
                if (crosses) {
                    const double xInt = (ring[j].x - ring[i].x) * (y - yi) / (yj - yi) + ring[i].x;
                    if (x < xInt) inside = !inside;
                }
            }
        }
        return inside;
    }
};

LumaField buildLumaField(const core::BitmapLayer& layer, bool preSmooth) {
    LumaField field;
    field.bitmap = layer;
    if (layer.isEmpty()) return field;

    const QImage& src = layer.image;
    const int w = src.width();
    const int h = src.height();
    if (w <= 0 || h <= 0) return field;

    field.width = w;
    field.height = h;
    field.luma.resize(static_cast<size_t>(w) * static_cast<size_t>(h), 1.0f);

    if (src.format() == QImage::Format_Grayscale16) {
        for (int y = 0; y < h; ++y) {
            const auto* row = reinterpret_cast<const uint16_t*>(src.constScanLine(y));
            float* dst = field.luma.data() + static_cast<size_t>(y) * static_cast<size_t>(w);
            for (int x = 0; x < w; ++x) {
                dst[x] = static_cast<float>(static_cast<double>(row[x]) / 65535.0);
            }
        }
    } else {
        const QImage rgba = (src.format() == QImage::Format_RGBA8888)
            ? src
            : src.convertToFormat(QImage::Format_RGBA8888);
        for (int y = 0; y < h; ++y) {
            const uint8_t* row = rgba.constScanLine(y);
            float* dst = field.luma.data() + static_cast<size_t>(y) * static_cast<size_t>(w);
            for (int x = 0; x < w; ++x) {
                const uint8_t r = row[x * 4 + 0];
                const uint8_t g = row[x * 4 + 1];
                const uint8_t b = row[x * 4 + 2];
                const uint8_t a = row[x * 4 + 3];
                if (a < 128) {
                    dst[x] = 1.0f;
                } else {
                    const double lum = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0;
                    const double alphaFrac = static_cast<double>(a) / 255.0;
                    dst[x] = static_cast<float>(alphaFrac * lum + (1.0 - alphaFrac) * 1.0);
                }
            }
        }
    }

    if (preSmooth && w >= 3 && h >= 3) {
        std::vector<float> tmp(field.luma.size(), 1.0f);
        for (int y = 0; y < h; ++y) {
            const size_t off = static_cast<size_t>(y) * static_cast<size_t>(w);
            for (int x = 0; x < w; ++x) {
                const int xm = std::max(0, x - 1);
                const int xp = std::min(w - 1, x + 1);
                tmp[off + x] = 0.25f * field.luma[off + xm] + 0.50f * field.luma[off + x] + 0.25f * field.luma[off + xp];
            }
        }
        for (int y = 0; y < h; ++y) {
            const int ym = std::max(0, y - 1);
            const int yp = std::min(h - 1, y + 1);
            const size_t offM = static_cast<size_t>(ym) * static_cast<size_t>(w);
            const size_t off0 = static_cast<size_t>(y) * static_cast<size_t>(w);
            const size_t offP = static_cast<size_t>(yp) * static_cast<size_t>(w);
            for (int x = 0; x < w; ++x) {
                field.luma[off0 + x] = 0.25f * tmp[offM + x] + 0.50f * tmp[off0 + x] + 0.25f * tmp[offP + x];
            }
        }
    }

    return field;
}

bool sampleLuminanceWorld(const LumaField& field, double wx, double wy, double& outLuma) noexcept {
    if (!field.valid()) return false;

    double lx = wx;
    double ly = wy;
    if (std::abs(field.bitmap.rotationDeg) > 1e-9) {
        const core::Point2D c = field.bitmap.centerPoint();
        const core::Point2D local = core::Point2D(wx, wy).rotate(-field.bitmap.rotationDeg, c);
        lx = local.x;
        ly = local.y;
    }

    const double u = (lx - field.bitmap.originX) / field.bitmap.widthMm;
    const double vWorld = (ly - field.bitmap.originY) / field.bitmap.heightMm;
    if (u < 0.0 || u > 1.0 || vWorld < 0.0 || vWorld > 1.0) {
        return false;
    }

    const double vImg = 1.0 - vWorld;
    const double fx = std::clamp(u * static_cast<double>(field.width - 1), 0.0, static_cast<double>(field.width - 1));
    const double fy = std::clamp(vImg * static_cast<double>(field.height - 1), 0.0, static_cast<double>(field.height - 1));

    const int x0 = static_cast<int>(std::floor(fx));
    const int y0 = static_cast<int>(std::floor(fy));
    const int x1 = std::min(x0 + 1, field.width - 1);
    const int y1 = std::min(y0 + 1, field.height - 1);
    const double tx = fx - x0;
    const double ty = fy - y0;

    const float v00 = field.luma[static_cast<size_t>(y0) * field.width + x0];
    const float v10 = field.luma[static_cast<size_t>(y0) * field.width + x1];
    const float v01 = field.luma[static_cast<size_t>(y1) * field.width + x0];
    const float v11 = field.luma[static_cast<size_t>(y1) * field.width + x1];

    const double top = v00 * (1.0 - tx) + v10 * tx;
    const double bot = v01 * (1.0 - tx) + v11 * tx;
    outLuma = std::clamp(top * (1.0 - ty) + bot * ty, 0.0, 1.0);
    return true;
}

bool sampleCellIntensity3x3(
    const LumaField& field,
    double wx,
    double wy,
    double cellRadiusMm,
    const HalftoneParams& params,
    double& outIntensity
) noexcept {
    double centerL = 1.0;
    if (!sampleLuminanceWorld(field, wx, wy, centerL)) {
        return false;
    }

    const double step = std::max(0.05, cellRadiusMm * 0.65);
    double sumL = 0.0;
    int count = 0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            double sL = 1.0;
            if (sampleLuminanceWorld(field, wx + dx * step, wy + dy * step, sL)) {
                sumL += sL;
                ++count;
            }
        }
    }
    const double avgL = (count > 0) ? (sumL / static_cast<double>(count)) : centerL;
    const double raw = params.invertTone ? avgL : (1.0 - avgL);
    const double gammaVal = std::clamp(params.gamma, 0.2, 3.0);
    outIntensity = std::clamp(std::pow(std::clamp(raw, 0.0, 1.0), gammaVal), 0.0, 1.0);
    return true;
}

bool samplePointIntensity(
    const LumaField& field,
    double wx,
    double wy,
    const HalftoneParams& params,
    double& outIntensity
) noexcept {
    double lum = 1.0;
    if (!sampleLuminanceWorld(field, wx, wy, lum)) {
        return false;
    }
    const double raw = params.invertTone ? lum : (1.0 - lum);
    const double gammaVal = std::clamp(params.gamma, 0.2, 3.0);
    outIntensity = std::clamp(std::pow(std::clamp(raw, 0.0, 1.0), gammaVal), 0.0, 1.0);
    return true;
}

std::vector<core::Point2D> tessellateClosedPolyline(const core::Polyline& poly) {
    std::vector<core::Point2D> ring;
    const size_t n = poly.pointCount();
    if (n < 3) return ring;

    for (size_t i = 0; i < n; ++i) {
        const auto& nA = poly.nodeAt(i);
        const auto& nB = poly.nodeAt((i + 1) % n);

        if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
            const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
            for (const auto& bez : beziers) {
                CubicBezier cb(bez.p0, bez.p1, bez.p2, bez.p3);
                const auto pts = cb.tessellate(0.02);
                for (size_t k = 0; k + 1 < pts.size(); ++k) {
                    ring.push_back(pts[k]);
                }
            }
        } else if (nA.hasHandleOut || nB.hasHandleIn) {
            const core::Point2D p0 = nA.point;
            const core::Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const core::Point2D p2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            const core::Point2D p3 = nB.point;
            CubicBezier cb(p0, p1, p2, p3);
            const auto pts = cb.tessellate(0.02);
            for (size_t k = 0; k + 1 < pts.size(); ++k) {
                ring.push_back(pts[k]);
            }
        } else {
            ring.push_back(nA.point);
        }
    }
    return ring;
}

MaskPolygons buildMaskPolygons(const std::vector<core::Polyline>& maskVectors, const HalftoneParams& params) {
    MaskPolygons mask;
    if (!params.clipToSelectedVectors) return mask;

    std::vector<core::Polyline> closed;
    for (const auto& p : maskVectors) {
        if (p.isClosed() && p.pointCount() >= 3) {
            closed.push_back(p);
        }
    }
    if (closed.empty()) return mask;

    if (std::abs(params.clipMarginMm) > 1e-4) {
        closed = ClipperEngine::offset(closed, -params.clipMarginMm, JoinType::Round, 4.0, 0.02);
        if (closed.empty()) {
            mask.active = true;
            return mask;
        }
    }

    mask.active = true;
    for (const auto& p : closed) {
        auto ring = tessellateClosedPolyline(p);
        if (ring.size() < 3) continue;
        for (const auto& pt : ring) {
            mask.bounds.expandToInclude(pt);
        }
        mask.rings.push_back(std::move(ring));
    }
    return mask;
}

core::BoundingBox2D intersectBounds(const core::BoundingBox2D& a, const core::BoundingBox2D& b) {
    if (!a.isValid) return core::BoundingBox2D();
    if (!b.isValid) return a;
    const double minX = std::max(a.minPoint.x, b.minPoint.x);
    const double minY = std::max(a.minPoint.y, b.minPoint.y);
    const double maxX = std::min(a.maxPoint.x, b.maxPoint.x);
    const double maxY = std::min(a.maxPoint.y, b.maxPoint.y);
    if (minX > maxX || minY > maxY) return core::BoundingBox2D();
    return core::BoundingBox2D(minX, minY, maxX, maxY);
}

struct RotatedBasis {
    core::Point2D center;
    double ux{1.0};
    double uy{0.0};
    double vx{0.0};
    double vy{1.0};
    double uMin{0.0};
    double uMax{0.0};
    double vMin{0.0};
    double vMax{0.0};
};

RotatedBasis computeBasis(const core::BoundingBox2D& box, double angleDeg) {
    RotatedBasis b;
    b.center = box.center();
    const double rad = angleDeg * (std::numbers::pi / 180.0);
    b.ux = std::cos(rad);
    b.uy = std::sin(rad);
    b.vx = -b.uy;
    b.vy = b.ux;

    const core::Point2D corners[4] = {
        box.minPoint,
        core::Point2D(box.maxPoint.x, box.minPoint.y),
        box.maxPoint,
        core::Point2D(box.minPoint.x, box.maxPoint.y)
    };
    b.uMin = 1e18; b.uMax = -1e18;
    b.vMin = 1e18; b.vMax = -1e18;
    for (const auto& c : corners) {
        const double dx = c.x - b.center.x;
        const double dy = c.y - b.center.y;
        const double u = dx * b.ux + dy * b.uy;
        const double v = dx * b.vx + dy * b.vy;
        b.uMin = std::min(b.uMin, u);
        b.uMax = std::max(b.uMax, u);
        b.vMin = std::min(b.vMin, v);
        b.vMax = std::max(b.vMax, v);
    }
    return b;
}

double mapIntensityToSize(double intensity, const HalftoneParams& params, bool isDots) noexcept {
    const double minD = std::max(0.0, std::min(params.minSizeMm, params.maxSizeMm));
    const double maxD = std::max(minD, params.maxSizeMm);
    const double t = (isDots && params.areaWeighted) ? std::sqrt(std::clamp(intensity, 0.0, 1.0)) : std::clamp(intensity, 0.0, 1.0);
    return minD + (maxD - minD) * t;
}

std::vector<HalftoneDot> computeDots(
    const LumaField& field,
    const MaskPolygons& mask,
    const db::ToolDefinition& tool,
    const HalftoneParams& params,
    size_t maxCountLimit = 0,
    bool* outTruncated = nullptr
) {
    if (outTruncated) *outTruncated = false;
    std::vector<HalftoneDot> dots;
    if (!field.valid()) return dots;

    const core::BoundingBox2D targetBox = mask.active
        ? intersectBounds(field.bitmap.boundingBox(), mask.bounds)
        : field.bitmap.boundingBox();
    if (!targetBox.isValid) return dots;

    const double pitch = std::max(0.2, params.pitchMm);
    const bool staggered = (params.pattern == HalftonePattern::StaggeredDots);
    const double du = pitch;
    const double dv = staggered ? (pitch * (std::sqrt(3.0) * 0.5)) : pitch;
    const double cellRadius = 0.45 * pitch;
    const double skipThresh = std::max(0.0, params.skipBelowMm);

    const RotatedBasis basis = computeBasis(targetBox, params.patternAngleDeg);
    const double uSpan = basis.uMax - basis.uMin;
    const double vSpan = basis.vMax - basis.vMin;
    const size_t nRows = static_cast<size_t>(std::max(1.0, std::floor(vSpan / dv) + 2.0));
    const size_t nCols = static_cast<size_t>(std::max(1.0, std::floor(uSpan / du) + 2.0));

    dots.reserve(std::min<size_t>(nRows * nCols, maxCountLimit > 0 ? maxCountLimit : 65536));

    for (size_t row = 0; row < nRows; ++row) {
        const double v = basis.vMin + static_cast<double>(row) * dv;
        const double uShift = (staggered && (row & 1ULL)) ? (0.5 * du) : 0.0;

        for (size_t colIdx = 0; colIdx < nCols; ++colIdx) {
            const size_t col = (params.bidirectional && (row & 1ULL)) ? (nCols - 1 - colIdx) : colIdx;
            const double u = basis.uMin + static_cast<double>(col) * du + uShift;

            const double wx = basis.center.x + u * basis.ux + v * basis.vx;
            const double wy = basis.center.y + u * basis.uy + v * basis.vy;

            if (!mask.contains(wx, wy)) continue;

            double intensity = 0.0;
            if (!sampleCellIntensity3x3(field, wx, wy, cellRadius, params, intensity)) {
                continue;
            }

            const double dia = mapIntensityToSize(intensity, params, true);
            if (dia < skipThresh || dia <= 1e-4) continue;

            HalftoneDot d;
            d.x = wx;
            d.y = wy;
            d.diameter = dia;
            d.cutZ = HalftoneEngine::computeVBitCutZ(dia, tool, params.maxCutDepthMm);
            d.row = row;
            d.col = col;
            dots.push_back(d);

            if (maxCountLimit > 0 && dots.size() >= maxCountLimit) {
                if (outTruncated) *outTruncated = true;
                return dots;
            }
        }
    }

    return dots;
}

void simplify3DRdpRange(
    const std::vector<core::Point2D>& pts,
    const std::vector<double>& widths,
    const std::vector<double>& zs,
    size_t i0,
    size_t i1,
    double tolMm,
    std::vector<uint8_t>& keep
) {
    if (i1 <= i0 + 1) return;

    const double ax = pts[i0].x;
    const double ay = pts[i0].y;
    const double az = zs[i0];
    const double bx = pts[i1].x;
    const double by = pts[i1].y;
    const double bz = zs[i1];
    const double abx = bx - ax;
    const double aby = by - ay;
    const double abz = bz - az;
    const double abLenSq = abx * abx + aby * aby + abz * abz;

    const double w0 = widths[i0];
    const double w1 = widths[i1];

    double maxErr = 0.0;
    size_t bestIdx = i0;

    for (size_t i = i0 + 1; i < i1; ++i) {
        const double px = pts[i].x - ax;
        const double py = pts[i].y - ay;
        const double pz = zs[i] - az;
        const double t = (abLenSq > 1e-12) ? std::clamp((px * abx + py * aby + pz * abz) / abLenSq, 0.0, 1.0) : 0.0;
        const double dx = px - t * abx;
        const double dy = py - t * aby;
        const double dz = pz - t * abz;
        const double dist3D = std::sqrt(dx * dx + dy * dy + dz * dz);
        const double dw = std::abs(widths[i] - (w0 + t * (w1 - w0)));
        const double err = std::max(dist3D, dw);
        if (err > maxErr) {
            maxErr = err;
            bestIdx = i;
        }
    }

    if (maxErr > tolMm && bestIdx > i0 && bestIdx < i1) {
        keep[bestIdx] = 1;
        simplify3DRdpRange(pts, widths, zs, i0, bestIdx, tolMm, keep);
        simplify3DRdpRange(pts, widths, zs, bestIdx, i1, tolMm, keep);
    }
}

void simplifyLineSpan(HalftoneLineSpan& span, double tolMm) {
    const size_t n = span.points.size();
    if (n <= 2) return;
    std::vector<uint8_t> keep(n, 0);
    keep[0] = 1;
    keep[n - 1] = 1;
    simplify3DRdpRange(span.points, span.widthsMm, span.cutZs, 0, n - 1, tolMm, keep);

    std::vector<core::Point2D> outPts;
    std::vector<double> outW;
    std::vector<double> outZ;
    outPts.reserve(n);
    outW.reserve(n);
    outZ.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        if (keep[i]) {
            outPts.push_back(span.points[i]);
            outW.push_back(span.widthsMm[i]);
            outZ.push_back(span.cutZs[i]);
        }
    }
    span.points = std::move(outPts);
    span.widthsMm = std::move(outW);
    span.cutZs = std::move(outZ);
}

std::vector<HalftoneLineSpan> computeLineSpans(
    const LumaField& field,
    const MaskPolygons& mask,
    const db::ToolDefinition& tool,
    const HalftoneParams& params,
    bool forToolpath,
    size_t maxSpanLimit = 0,
    bool* outTruncated = nullptr
) {
    if (outTruncated) *outTruncated = false;
    std::vector<HalftoneLineSpan> spans;
    if (!field.valid()) return spans;

    const core::BoundingBox2D targetBox = mask.active
        ? intersectBounds(field.bitmap.boundingBox(), mask.bounds)
        : field.bitmap.boundingBox();
    if (!targetBox.isValid) return spans;

    const double pitch = std::max(0.2, params.pitchMm);
    const double step = std::clamp(params.sampleStepMm, 0.05, 5.0);
    const double skipThresh = std::max(0.0, params.skipBelowMm);
    const bool isSine = (params.pattern == HalftonePattern::SineWave);
    const double wavePeriod = std::max(0.2, params.wavePeriodMm);
    const double constSineZ = HalftoneEngine::computeVBitCutZ(params.maxSizeMm, tool, params.maxCutDepthMm);

    const RotatedBasis basis = computeBasis(targetBox, params.patternAngleDeg);
    const double uSpan = basis.uMax - basis.uMin;
    const double vSpan = basis.vMax - basis.vMin;
    const size_t nLines = static_cast<size_t>(std::max(1.0, std::floor(vSpan / pitch) + 2.0));
    const size_t nSamples = static_cast<size_t>(std::max(2.0, std::ceil(uSpan / step) + 1.0));

    for (size_t lineIdx = 0; lineIdx < nLines; ++lineIdx) {
        const double v = basis.vMin + static_cast<double>(lineIdx) * pitch;
        const bool reverseDir = (forToolpath && params.bidirectional && (lineIdx & 1ULL));

        HalftoneLineSpan currentSpan;
        currentSpan.lineIndex = lineIdx;

        auto flushSpan = [&]() {
            if (currentSpan.points.size() >= 2) {
                if (forToolpath) {
                    simplifyLineSpan(currentSpan, isSine ? 0.010 : 0.008);
                } else {
                    simplifyLineSpan(currentSpan, isSine ? 0.015 : 0.012);
                }
                if (currentSpan.points.size() >= 2) {
                    spans.push_back(std::move(currentSpan));
                }
            }
            currentSpan = HalftoneLineSpan{};
            currentSpan.lineIndex = lineIdx;
        };

        for (size_t si = 0; si < nSamples; ++si) {
            const size_t sIdx = reverseDir ? (nSamples - 1 - si) : si;
            const double u = basis.uMin + static_cast<double>(sIdx) * step;
            const double sAlong = u - basis.uMin;

            const double baseX = basis.center.x + u * basis.ux + v * basis.vx;
            const double baseY = basis.center.y + u * basis.uy + v * basis.vy;

            if (!mask.contains(baseX, baseY)) {
                flushSpan();
                if (maxSpanLimit > 0 && spans.size() >= maxSpanLimit) {
                    if (outTruncated) *outTruncated = true;
                    return spans;
                }
                continue;
            }

            double intensity = 0.0;
            if (!samplePointIntensity(field, baseX, baseY, params, intensity)) {
                flushSpan();
                if (maxSpanLimit > 0 && spans.size() >= maxSpanLimit) {
                    if (outTruncated) *outTruncated = true;
                    return spans;
                }
                continue;
            }

            const double width = mapIntensityToSize(intensity, params, false);
            const bool isBlank = (width < skipThresh || width <= 1e-4);

            if (isBlank && (params.liftOnWhite || !forToolpath)) {
                flushSpan();
                if (maxSpanLimit > 0 && spans.size() >= maxSpanLimit) {
                    if (outTruncated) *outTruncated = true;
                    return spans;
                }
                continue;
            }

            double px = baseX;
            double py = baseY;
            if (isSine) {
                const double amp = 0.45 * pitch * intensity;
                const double latOffset = amp * std::sin((2.0 * std::numbers::pi * sAlong) / wavePeriod);
                px += latOffset * basis.vx;
                py += latOffset * basis.vy;
            }

            double cutZ = 0.0;
            if (!isBlank) {
                cutZ = (isSine && !params.modulateZDepth)
                    ? constSineZ
                    : HalftoneEngine::computeVBitCutZ(width, tool, params.maxCutDepthMm);
            }

            currentSpan.points.emplace_back(px, py);
            currentSpan.widthsMm.push_back(isBlank ? 0.0 : width);
            currentSpan.cutZs.push_back(cutZ);
        }

        flushSpan();
        if (maxSpanLimit > 0 && spans.size() >= maxSpanLimit) {
            if (outTruncated) *outTruncated = true;
            return spans;
        }
    }

    return spans;
}

} // namespace

double HalftoneEngine::computeVBitCutZ(
    double widthMm,
    const db::ToolDefinition& tool,
    double maxCutDepthMm
) noexcept {
    const double maxAbsDepth = std::max(0.01, std::abs(maxCutDepthMm));
    if (widthMm <= 1e-6) return 0.0;

    const double dTip = tool.effectiveTipDiameter();
    const double alphaDeg = std::clamp((tool.vAngle > 0.0) ? tool.vAngle : 60.0, 1.0, 179.0);
    const double halfRad = (alphaDeg * 0.5) * (std::numbers::pi / 180.0);
    const double tanHalf = std::max(1e-4, std::tan(halfRad));

    if (widthMm <= dTip) {
        if (dTip > 1e-6) {
            const double shallow = 0.05 * (widthMm / dTip);
            return -std::min(shallow, maxAbsDepth);
        }
        return 0.0;
    }

    const double zRaw = -(widthMm - dTip) / (2.0 * tanHalf);
    return std::max(zRaw, -maxAbsDepth);
}

HalftoneEstimate HalftoneEngine::estimate(
    const core::BitmapLayer& bitmap,
    const std::vector<core::Polyline>& maskVectors,
    const db::ToolDefinition& tool,
    const HalftoneParams& params
) {
    HalftoneEstimate est;
    if (bitmap.isEmpty()) return est;

    const LumaField field = buildLumaField(bitmap, false);
    const MaskPolygons mask = buildMaskPolygons(maskVectors, params);

    const bool isDots = (params.pattern == HalftonePattern::GridDots ||
                         params.pattern == HalftonePattern::StaggeredDots);
    if (isDots) {
        const auto dots = computeDots(field, mask, tool, params);
        est.elementCount = dots.size();
        for (const auto& d : dots) {
            est.deepestCutZ = std::min(est.deepestCutZ, d.cutZ);
            est.maxWidthMm = std::max(est.maxWidthMm, d.diameter);
        }
    } else {
        HalftoneParams estParams = params;
        estParams.sampleStepMm = std::max(params.sampleStepMm, 0.5);
        const auto spans = computeLineSpans(field, mask, tool, estParams, false);
        est.elementCount = spans.size();
        for (const auto& sp : spans) {
            for (double z : sp.cutZs) est.deepestCutZ = std::min(est.deepestCutZ, z);
            for (double w : sp.widthsMm) est.maxWidthMm = std::max(est.maxWidthMm, w);
        }
    }

    est.valid = true;
    est.exceedsToolDiameter = (params.output == HalftoneOutput::VBitToolpath &&
                               tool.diameter > 0.0 &&
                               est.maxWidthMm > tool.diameter + 1e-4);
    return est;
}

HalftonePreview HalftoneEngine::buildPreview(
    const core::BitmapLayer& bitmap,
    const std::vector<core::Polyline>& maskVectors,
    const db::ToolDefinition& tool,
    const HalftoneParams& params,
    size_t maxPreviewDots,
    size_t maxPreviewLines
) {
    HalftonePreview preview;
    if (bitmap.isEmpty()) return preview;

    const LumaField field = buildLumaField(bitmap, params.preSmooth);
    const MaskPolygons mask = buildMaskPolygons(maskVectors, params);

    preview.isDotPattern = (params.pattern == HalftonePattern::GridDots ||
                            params.pattern == HalftonePattern::StaggeredDots);

    if (preview.isDotPattern) {
        preview.dots = computeDots(field, mask, tool, params, maxPreviewDots, &preview.truncated);
        preview.estimate.elementCount = preview.dots.size();
        for (const auto& d : preview.dots) {
            preview.estimate.deepestCutZ = std::min(preview.estimate.deepestCutZ, d.cutZ);
            preview.estimate.maxWidthMm = std::max(preview.estimate.maxWidthMm, d.diameter);
        }
    } else {
        preview.lines = computeLineSpans(field, mask, tool, params, false, maxPreviewLines, &preview.truncated);
        preview.estimate.elementCount = preview.lines.size();
        for (const auto& sp : preview.lines) {
            for (double z : sp.cutZs) preview.estimate.deepestCutZ = std::min(preview.estimate.deepestCutZ, z);
            for (double w : sp.widthsMm) preview.estimate.maxWidthMm = std::max(preview.estimate.maxWidthMm, w);
        }
    }

    preview.estimate.valid = true;
    preview.estimate.exceedsToolDiameter = (params.output == HalftoneOutput::VBitToolpath &&
                                            tool.diameter > 0.0 &&
                                            preview.estimate.maxWidthMm > tool.diameter + 1e-4);
    return preview;
}

std::vector<core::Polyline> HalftoneEngine::generateVectors(
    const core::BitmapLayer& bitmap,
    const std::vector<core::Polyline>& maskVectors,
    const HalftoneParams& params
) {
    std::vector<core::Polyline> out;
    if (bitmap.isEmpty()) return out;

    const LumaField field = buildLumaField(bitmap, params.preSmooth);
    const MaskPolygons mask = buildMaskPolygons(maskVectors, params);
    db::ToolDefinition dummyTool;
    dummyTool.type = db::ToolType::VBit;
    dummyTool.vAngle = 60.0;

    if (params.pattern == HalftonePattern::GridDots ||
        params.pattern == HalftonePattern::StaggeredDots) {
        const auto dots = computeDots(field, mask, dummyTool, params);
        out.reserve(dots.size());
        for (const auto& d : dots) {
            if (d.diameter <= 1e-4) continue;
            core::Polyline circle = core::Polyline::createCircle(core::Point2D(d.x, d.y), d.diameter * 0.5);
            if (circle.signedArea() < 0.0) circle.reverse();
            out.push_back(std::move(circle));
        }
        return out;
    }

    const auto spans = computeLineSpans(field, mask, dummyTool, params, false);
    out.reserve(spans.size());

    if (params.pattern == HalftonePattern::SineWave) {
        for (const auto& sp : spans) {
            if (sp.points.size() < 2) continue;
            core::Polyline wave(false);
            for (const auto& pt : sp.points) {
                wave.addPoint(pt);
            }
            out.push_back(VectorDoctor::removeDuplicates(wave, 1e-4));
        }
        return out;
    }

    // LineScan -> CCW closed variable-width ribbon contours
    for (const auto& sp : spans) {
        const size_t n = sp.points.size();
        if (n < 2) continue;

        std::vector<core::Point2D> leftSide(n);
        std::vector<core::Point2D> rightSide(n);

        for (size_t i = 0; i < n; ++i) {
            const core::Point2D& pPrev = sp.points[(i > 0) ? (i - 1) : 0];
            const core::Point2D& pNext = sp.points[(i + 1 < n) ? (i + 1) : (n - 1)];
            core::Point2D dir = pNext - pPrev;
            const double len = dir.length();
            core::Point2D normal(0.0, 1.0);
            if (len > 1e-9) {
                normal = core::Point2D(-dir.y / len, dir.x / len);
            }
            const double halfW = std::max(0.02, sp.widthsMm[i] * 0.5);
            leftSide[i] = sp.points[i] + normal * halfW;
            rightSide[i] = sp.points[i] - normal * halfW;
        }

        core::Polyline ribbon(true);
        for (size_t i = 0; i < n; ++i) {
            ribbon.addPoint(leftSide[i]);
        }
        for (size_t i = n; i > 0; --i) {
            ribbon.addPoint(rightSide[i - 1]);
        }
        ribbon = VectorDoctor::removeDuplicates(ribbon, 1e-4);
        if (ribbon.pointCount() >= 3) {
            if (ribbon.signedArea() < 0.0) {
                ribbon.reverse();
            }
            out.push_back(std::move(ribbon));
        }
    }

    return out;
}

std::vector<postp::ToolpathPoint> HalftoneEngine::generateToolpathPoints(
    const core::BitmapLayer& bitmap,
    const std::vector<core::Polyline>& maskVectors,
    const db::ToolDefinition& tool,
    const HalftoneParams& params,
    double* outDeepestZ
) {
    if (outDeepestZ) *outDeepestZ = 0.0;
    std::vector<postp::ToolpathPoint> points;
    if (bitmap.isEmpty()) return points;

    const LumaField field = buildLumaField(bitmap, params.preSmooth);
    const MaskPolygons mask = buildMaskPolygons(maskVectors, params);
    const double safeZ = (params.safeZ > 0.0) ? params.safeZ : 5.0;
    const double feedRate = (tool.feedRate > 0.0) ? tool.feedRate : 1800.0;
    const double plungeRate = (tool.plungeRate > 0.0) ? tool.plungeRate : 500.0;
    const double stepdown = (params.respectToolStepdown && tool.stepdown > 1e-4) ? tool.stepdown : 0.0;

    auto makePt = [](postp::MotionType m, double x, double y, double z, double f = 0.0) {
        postp::ToolpathPoint pt;
        pt.motion = m;
        pt.x = x;
        pt.y = y;
        pt.z = z;
        pt.feedRate = f;
        return pt;
    };

    double deepestZ = 0.0;

    if (params.pattern == HalftonePattern::GridDots ||
        params.pattern == HalftonePattern::StaggeredDots) {
        const auto dots = computeDots(field, mask, tool, params);
        points.reserve(dots.size() * 3);

        for (const auto& d : dots) {
            if (d.cutZ >= -1e-6) continue;
            deepestZ = std::min(deepestZ, d.cutZ);

            if (stepdown > 0.0 && std::abs(d.cutZ) > stepdown + 1e-6) {
                const int nPasses = static_cast<int>(std::ceil(std::abs(d.cutZ) / stepdown));
                for (int p = 1; p <= nPasses; ++p) {
                    const double zPass = (p == nPasses) ? d.cutZ : std::max(d.cutZ, -static_cast<double>(p) * stepdown);
                    points.push_back(makePt(postp::MotionType::Rapid, d.x, d.y, safeZ));
                    points.push_back(makePt(postp::MotionType::LinearFeed, d.x, d.y, zPass, plungeRate));
                    points.push_back(makePt(postp::MotionType::Rapid, d.x, d.y, safeZ));
                }
            } else {
                points.push_back(makePt(postp::MotionType::Rapid, d.x, d.y, safeZ));
                points.push_back(makePt(postp::MotionType::LinearFeed, d.x, d.y, d.cutZ, plungeRate));
                points.push_back(makePt(postp::MotionType::Rapid, d.x, d.y, safeZ));
            }
        }

        if (outDeepestZ) *outDeepestZ = deepestZ;
        return points;
    }

    const auto spans = computeLineSpans(field, mask, tool, params, true);
    for (const auto& sp : spans) {
        if (sp.points.size() < 2) continue;

        double spanMinZ = 0.0;
        for (double z : sp.cutZs) spanMinZ = std::min(spanMinZ, z);
        if (spanMinZ >= -1e-6) continue;
        deepestZ = std::min(deepestZ, spanMinZ);

        const int nPasses = (stepdown > 0.0 && std::abs(spanMinZ) > stepdown + 1e-6)
            ? static_cast<int>(std::ceil(std::abs(spanMinZ) / stepdown))
            : 1;

        for (int pass = 1; pass <= nPasses; ++pass) {
            const double zFloor = (pass == nPasses)
                ? spanMinZ
                : std::max(spanMinZ, -static_cast<double>(pass) * stepdown);

            const auto& firstPt = sp.points.front();
            const double firstZ = std::max(sp.cutZs.front(), zFloor);
            points.push_back(makePt(postp::MotionType::Rapid, firstPt.x, firstPt.y, safeZ));
            points.push_back(makePt(postp::MotionType::LinearFeed, firstPt.x, firstPt.y, firstZ, plungeRate));

            for (size_t i = 1; i < sp.points.size(); ++i) {
                const double z = std::max(sp.cutZs[i], zFloor);
                points.push_back(makePt(postp::MotionType::LinearFeed, sp.points[i].x, sp.points[i].y, z, feedRate));
            }
            points.push_back(makePt(postp::MotionType::Rapid, sp.points.back().x, sp.points.back().y, safeZ));
        }
    }

    if (outDeepestZ) *outDeepestZ = deepestZ;
    return points;
}

bool HalftoneEngine::resolveSourceBitmap(
    const std::vector<core::BitmapLayer>& layers,
    size_t activeLayerIndex,
    int sourceMode,
    int preferredLayerId,
    bool darkenComposite,
    core::BitmapLayer& outLayer
) {
    if (layers.empty()) return false;

    const int mode = std::clamp(sourceMode, 0, 1);
    if (mode == 0) {
        size_t idx = std::min(activeLayerIndex, layers.size() - 1);
        if (preferredLayerId > 0) {
            for (size_t i = 0; i < layers.size(); ++i) {
                if (layers[i].id == preferredLayerId && !layers[i].isEmpty()) {
                    idx = i;
                    break;
                }
            }
        }
        const auto& l = layers[idx];
        if (l.isEmpty()) return false;
        outLayer = l;
        return true;
    }

    core::BoundingBox2D unionBox;
    double maxPxPerMm = 4.0;
    int visCount = 0;
    for (const auto& l : layers) {
        if (!l.visible || l.isEmpty()) continue;
        unionBox.expandToInclude(l.boundingBox());
        maxPxPerMm = std::max(maxPxPerMm, static_cast<double>(l.image.width()) / std::max(0.1, l.widthMm));
        maxPxPerMm = std::max(maxPxPerMm, static_cast<double>(l.image.height()) / std::max(0.1, l.heightMm));
        ++visCount;
    }
    if (visCount <= 0 || !unionBox.isValid || unionBox.width() <= 0.1 || unionBox.height() <= 0.1) {
        return false;
    }

    const double wMm = unionBox.width();
    const double hMm = unionBox.height();
    int outW = std::max(64, static_cast<int>(std::ceil(wMm * maxPxPerMm)));
    int outH = std::max(64, static_cast<int>(std::ceil(hMm * maxPxPerMm)));
    constexpr int kMaxCompositeDim = 2400;
    if (std::max(outW, outH) > kMaxCompositeDim) {
        const double scale = static_cast<double>(kMaxCompositeDim) / static_cast<double>(std::max(outW, outH));
        outW = std::max(64, static_cast<int>(std::lround(outW * scale)));
        outH = std::max(64, static_cast<int>(std::lround(outH * scale)));
    }

    QImage merged(outW, outH, QImage::Format_ARGB32);
    merged.fill(darkenComposite ? Qt::white : Qt::transparent);
    {
        QPainter p(&merged);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setCompositionMode(darkenComposite
            ? QPainter::CompositionMode_Darken
            : QPainter::CompositionMode_SourceOver);
        const double pxPerMmX = static_cast<double>(outW) / wMm;
        const double pxPerMmY = static_cast<double>(outH) / hMm;
        for (const auto& l : layers) {
            if (!l.visible || l.isEmpty()) continue;
            const auto c = l.centerPoint();
            const double cxPx = (c.x - unionBox.minPoint.x) * pxPerMmX;
            const double cyPx = (unionBox.maxPoint.y - c.y) * pxPerMmY;
            const double wPx = l.widthMm * pxPerMmX;
            const double hPx = l.heightMm * pxPerMmY;
            p.save();
            p.translate(cxPx, cyPx);
            p.rotate(-l.rotationDeg);
            p.drawImage(QRectF(-wPx * 0.5, -hPx * 0.5, wPx, hPx), l.image);
            p.restore();
        }
    }

    outLayer = core::BitmapLayer{};
    outLayer.name = "Merged Visible Layers";
    outLayer.originX = unionBox.minPoint.x;
    outLayer.originY = unionBox.minPoint.y;
    outLayer.widthMm = wMm;
    outLayer.heightMm = hMm;
    outLayer.rotationDeg = 0.0;
    outLayer.image = merged.convertToFormat(QImage::Format_RGBA8888);
    return true;
}

} // namespace degmill::geometry
