// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ShapeEditor.hpp"
#include "ReliefCompositor.hpp"
#include "ReliefLayer.hpp"
#include "geometry/BezierCurve.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <vector>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

namespace {

struct PrecomputedSegment {
    double p1x{0.0};
    double p1y{0.0};
    double p2x{0.0};
    double p2y{0.0};
    double vx{0.0};
    double vy{0.0};
    double invSegLenSq{0.0};
    double minX{0.0};
    double maxX{0.0};
    double minY{0.0};
    double maxY{0.0};
};

struct SpatialSegmentGrid {
    double originX{0.0};
    double originY{0.0};
    double cellW{1.0};
    double cellH{1.0};
    int cols{1};
    int rows{1};
    std::vector<int> cellOffsets;
    std::vector<int> cellSegIndices;
};

core::Polyline flattenClosedPolylineLocal(
    const core::Polyline& worldPoly,
    const core::Point2D& originMin,
    double tessTol
) {
    core::Polyline local(true);
    const size_t n = worldPoly.pointCount();
    if (!worldPoly.isClosed() || n < 2) {
        return local;
    }

    const double tol = std::clamp(tessTol, 0.02, 0.15);
    for (size_t i = 0; i < n; ++i) {
        const auto& nA = worldPoly.nodeAt(i);
        const auto& nB = worldPoly.nodeAt((i + 1) % n);

        if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
            const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
            for (const auto& bez : beziers) {
                geometry::CubicBezier cb(bez.p0, bez.p1, bez.p2, bez.p3);
                const auto pts = cb.tessellate(tol);
                for (size_t k = 0; k + 1 < pts.size(); ++k) {
                    local.addPoint(pts[k] - originMin);
                }
            }
        } else if (nA.hasHandleOut || nB.hasHandleIn) {
            const core::Point2D p0 = nA.point;
            const core::Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const core::Point2D p2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            const core::Point2D p3 = nB.point;
            geometry::CubicBezier cb(p0, p1, p2, p3);
            const auto pts = cb.tessellate(tol);
            for (size_t k = 0; k + 1 < pts.size(); ++k) {
                local.addPoint(pts[k] - originMin);
            }
        } else {
            local.addPoint(nA.point - originMin);
        }
    }
    return local;
}

void appendPolygonSegments(
    const core::Polyline& poly,
    std::vector<PrecomputedSegment>& outSegments,
    core::BoundingBox2D& outBbox
) {
    const size_t n = poly.pointCount();
    if (n < 3) {
        return;
    }

    outSegments.reserve(outSegments.size() + n);
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const auto& p1 = poly.pointAt(j);
        const auto& p2 = poly.pointAt(i);
        outBbox.expandToInclude(p1);

        PrecomputedSegment seg;
        seg.p1x = p1.x;
        seg.p1y = p1.y;
        seg.p2x = p2.x;
        seg.p2y = p2.y;
        seg.vx = p2.x - p1.x;
        seg.vy = p2.y - p1.y;
        const double lenSq = seg.vx * seg.vx + seg.vy * seg.vy;
        seg.invSegLenSq = (lenSq > 1e-12) ? (1.0 / lenSq) : 0.0;
        seg.minX = std::min(p1.x, p2.x);
        seg.maxX = std::max(p1.x, p2.x);
        seg.minY = std::min(p1.y, p2.y);
        seg.maxY = std::max(p1.y, p2.y);
        outSegments.push_back(seg);
    }
}

void edt1D(
    const double* f,
    double* d,
    int n,
    double stepMm,
    std::vector<int>& v,
    std::vector<double>& z
) {
    if (n <= 0) return;
    const double h2 = stepMm * stepMm;
    const double inv2h2 = 1.0 / (2.0 * h2);

    int k = 0;
    v[0] = 0;
    z[0] = -std::numeric_limits<double>::infinity();
    z[1] = std::numeric_limits<double>::infinity();

    for (int q = 1; q < n; ++q) {
        double s = 0.0;
        while (true) {
            const int r = v[k];
            const double dq = static_cast<double>(q);
            const double dr = static_cast<double>(r);
            s = (f[q] - f[r]) * inv2h2 / (dq - dr) + 0.5 * (dq + dr);
            if (s > z[k] || k == 0) {
                break;
            }
            --k;
        }
        if (s > z[k]) {
            ++k;
        } else {
            // Replace root when parabola at q dominates v[0] everywhere left of z[1]
            v[0] = q;
            z[0] = -std::numeric_limits<double>::infinity();
            z[1] = std::numeric_limits<double>::infinity();
            continue;
        }
        v[k] = q;
        z[k] = s;
        z[k + 1] = std::numeric_limits<double>::infinity();
    }

    k = 0;
    for (int q = 0; q < n; ++q) {
        const double dq = static_cast<double>(q);
        while (z[k + 1] < dq) {
            ++k;
        }
        const double delta = dq - static_cast<double>(v[k]);
        d[q] = h2 * delta * delta + f[v[k]];
    }
}

void computeSeparableEdtSqMm(
    std::span<const uint8_t> insideMask,
    int bboxW,
    int bboxH,
    double dx,
    double dy,
    std::vector<double>& outEdtSqMm
) {
    const size_t bboxCount = static_cast<size_t>(bboxW) * static_cast<size_t>(bboxH);
    constexpr double kInf = 1e20;
    std::vector<double> pass1(bboxCount, kInf);
    outEdtSqMm.assign(bboxCount, kInf);

#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        std::vector<double> fRow(static_cast<size_t>(bboxW), kInf);
        std::vector<double> dRow(static_cast<size_t>(bboxW), kInf);
        std::vector<int> v(static_cast<size_t>(bboxW), 0);
        std::vector<double> z(static_cast<size_t>(bboxW + 1), 0.0);
#if defined(_OPENMP)
        #pragma omp for schedule(static)
#endif
        for (int ly = 0; ly < bboxH; ++ly) {
            const size_t rowBase = static_cast<size_t>(ly) * static_cast<size_t>(bboxW);
            for (int lx = 0; lx < bboxW; ++lx) {
                fRow[static_cast<size_t>(lx)] = (insideMask[rowBase + static_cast<size_t>(lx)] == 0) ? 0.0 : kInf;
            }
            edt1D(fRow.data(), dRow.data(), bboxW, dx, v, z);
            for (int lx = 0; lx < bboxW; ++lx) {
                pass1[rowBase + static_cast<size_t>(lx)] = dRow[static_cast<size_t>(lx)];
            }
        }
#if defined(_OPENMP)
    }
#endif

#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        std::vector<double> fCol(static_cast<size_t>(bboxH), kInf);
        std::vector<double> dCol(static_cast<size_t>(bboxH), kInf);
        std::vector<int> v(static_cast<size_t>(bboxH), 0);
        std::vector<double> z(static_cast<size_t>(bboxH + 1), 0.0);
#if defined(_OPENMP)
        #pragma omp for schedule(static)
#endif
        for (int lx = 0; lx < bboxW; ++lx) {
            for (int ly = 0; ly < bboxH; ++ly) {
                fCol[static_cast<size_t>(ly)] = pass1[static_cast<size_t>(ly) * static_cast<size_t>(bboxW) + static_cast<size_t>(lx)];
            }
            edt1D(fCol.data(), dCol.data(), bboxH, dy, v, z);
            for (int ly = 0; ly < bboxH; ++ly) {
                outEdtSqMm[static_cast<size_t>(ly) * static_cast<size_t>(bboxW) + static_cast<size_t>(lx)] =
                    dCol[static_cast<size_t>(ly)];
            }
        }
#if defined(_OPENMP)
    }
#endif
}

SpatialSegmentGrid buildSpatialSegmentGrid(
    std::span<const PrecomputedSegment> segments,
    const core::BoundingBox2D& bbox,
    double dx,
    double dy
) {
    SpatialSegmentGrid grid;
    const double physW = std::max(dx, bbox.width());
    const double physH = std::max(dy, bbox.height());
    const double targetCell = std::max({4.0 * dx, 4.0 * dy, std::max(physW, physH) / 64.0});

    grid.originX = bbox.minPoint.x;
    grid.originY = bbox.minPoint.y;
    grid.cols = std::clamp(static_cast<int>(std::ceil(physW / targetCell)), 1, 128);
    grid.rows = std::clamp(static_cast<int>(std::ceil(physH / targetCell)), 1, 128);
    grid.cellW = physW / static_cast<double>(grid.cols);
    grid.cellH = physH / static_cast<double>(grid.rows);

    const int numCells = grid.cols * grid.rows;
    std::vector<int> counts(static_cast<size_t>(numCells), 0);

    const int segCount = static_cast<int>(segments.size());
    for (int si = 0; si < segCount; ++si) {
        const auto& seg = segments[static_cast<size_t>(si)];
        const int c0 = std::clamp(static_cast<int>(std::floor((seg.minX - grid.originX) / grid.cellW)), 0, grid.cols - 1);
        const int c1 = std::clamp(static_cast<int>(std::floor((seg.maxX - grid.originX) / grid.cellW)), 0, grid.cols - 1);
        const int r0 = std::clamp(static_cast<int>(std::floor((seg.minY - grid.originY) / grid.cellH)), 0, grid.rows - 1);
        const int r1 = std::clamp(static_cast<int>(std::floor((seg.maxY - grid.originY) / grid.cellH)), 0, grid.rows - 1);
        for (int r = r0; r <= r1; ++r) {
            const int rowOff = r * grid.cols;
            for (int c = c0; c <= c1; ++c) {
                ++counts[static_cast<size_t>(rowOff + c)];
            }
        }
    }

    grid.cellOffsets.assign(static_cast<size_t>(numCells + 1), 0);
    for (int ci = 0; ci < numCells; ++ci) {
        grid.cellOffsets[static_cast<size_t>(ci + 1)] =
            grid.cellOffsets[static_cast<size_t>(ci)] + counts[static_cast<size_t>(ci)];
    }

    grid.cellSegIndices.resize(static_cast<size_t>(grid.cellOffsets.back()));
    std::vector<int> cursor = grid.cellOffsets;

    for (int si = 0; si < segCount; ++si) {
        const auto& seg = segments[static_cast<size_t>(si)];
        const int c0 = std::clamp(static_cast<int>(std::floor((seg.minX - grid.originX) / grid.cellW)), 0, grid.cols - 1);
        const int c1 = std::clamp(static_cast<int>(std::floor((seg.maxX - grid.originX) / grid.cellW)), 0, grid.cols - 1);
        const int r0 = std::clamp(static_cast<int>(std::floor((seg.minY - grid.originY) / grid.cellH)), 0, grid.rows - 1);
        const int r1 = std::clamp(static_cast<int>(std::floor((seg.maxY - grid.originY) / grid.cellH)), 0, grid.rows - 1);
        for (int r = r0; r <= r1; ++r) {
            const int rowOff = r * grid.cols;
            for (int c = c0; c <= c1; ++c) {
                const int cellId = rowOff + c;
                grid.cellSegIndices[static_cast<size_t>(cursor[static_cast<size_t>(cellId)]++)] = si;
            }
        }
    }

    return grid;
}

double pointToSegmentSqDist(double px, double py, const PrecomputedSegment& seg) noexcept {
    double t = 0.0;
    if (seg.invSegLenSq > 0.0) {
        t = ((px - seg.p1x) * seg.vx + (py - seg.p1y) * seg.vy) * seg.invSegLenSq;
        t = std::clamp(t, 0.0, 1.0);
    }
    const double qx = seg.p1x + t * seg.vx;
    const double qy = seg.p1y + t * seg.vy;
    return (px - qx) * (px - qx) + (py - qy) * (py - qy);
}

double queryGridMinSqDist(
    double px,
    double py,
    double initialBoundSq,
    std::span<const PrecomputedSegment> segments,
    const SpatialSegmentGrid& grid,
    std::vector<uint32_t>& segStamp,
    uint32_t& stampCounter
) {
    ++stampCounter;
    if (stampCounter == 0) {
        std::fill(segStamp.begin(), segStamp.end(), 0);
        stampCounter = 1;
    }

    double minSqDist = initialBoundSq;
    bool foundAny = false;

    const int cx = std::clamp(static_cast<int>(std::floor((px - grid.originX) / grid.cellW)), 0, grid.cols - 1);
    const int cy = std::clamp(static_cast<int>(std::floor((py - grid.originY) / grid.cellH)), 0, grid.rows - 1);
    const int maxRing = std::max({cx, grid.cols - 1 - cx, cy, grid.rows - 1 - cy});
    const double minCellDim = std::min(grid.cellW, grid.cellH);

    auto testCell = [&](int gx, int gy) {
        const double cellX0 = grid.originX + static_cast<double>(gx) * grid.cellW;
        const double cellX1 = cellX0 + grid.cellW;
        const double cellY0 = grid.originY + static_cast<double>(gy) * grid.cellH;
        const double cellY1 = cellY0 + grid.cellH;

        double cdx = 0.0;
        if (px < cellX0) cdx = cellX0 - px;
        else if (px > cellX1) cdx = px - cellX1;
        double cdy = 0.0;
        if (py < cellY0) cdy = cellY0 - py;
        else if (py > cellY1) cdy = py - cellY1;
        if ((cdx * cdx + cdy * cdy) >= minSqDist) {
            return;
        }

        const int cellId = gy * grid.cols + gx;
        const int beginIdx = grid.cellOffsets[static_cast<size_t>(cellId)];
        const int endIdx = grid.cellOffsets[static_cast<size_t>(cellId + 1)];
        for (int idx = beginIdx; idx < endIdx; ++idx) {
            const int si = grid.cellSegIndices[static_cast<size_t>(idx)];
            if (segStamp[static_cast<size_t>(si)] == stampCounter) {
                continue;
            }
            segStamp[static_cast<size_t>(si)] = stampCounter;

            const auto& seg = segments[static_cast<size_t>(si)];
            double sdx = 0.0;
            if (px < seg.minX) sdx = seg.minX - px;
            else if (px > seg.maxX) sdx = px - seg.maxX;
            double sdy = 0.0;
            if (py < seg.minY) sdy = seg.minY - py;
            else if (py > seg.maxY) sdy = py - seg.maxY;
            if ((sdx * sdx + sdy * sdy) >= minSqDist) {
                continue;
            }

            const double dSq = pointToSegmentSqDist(px, py, seg);
            if (dSq < minSqDist) {
                minSqDist = dSq;
                foundAny = true;
            }
        }
    };

    for (int ring = 0; ring <= maxRing; ++ring) {
        if (ring >= 2) {
            const double ringMinDist = static_cast<double>(ring - 1) * minCellDim;
            if (ringMinDist * ringMinDist >= minSqDist) {
                break;
            }
        }
        const int x0 = std::max(0, cx - ring);
        const int x1 = std::min(grid.cols - 1, cx + ring);
        if (ring == 0) {
            testCell(cx, cy);
        } else {
            if (cy - ring >= 0) {
                for (int gx = x0; gx <= x1; ++gx) testCell(gx, cy - ring);
            }
            if (cy + ring < grid.rows) {
                for (int gx = x0; gx <= x1; ++gx) testCell(gx, cy + ring);
            }
            const int innerY0 = std::max(0, cy - ring + 1);
            const int innerY1 = std::min(grid.rows - 1, cy + ring - 1);
            if (cx - ring >= 0) {
                for (int gy = innerY0; gy <= innerY1; ++gy) testCell(cx - ring, gy);
            }
            if (cx + ring < grid.cols) {
                for (int gy = innerY0; gy <= innerY1; ++gy) testCell(cx + ring, gy);
            }
        }
    }

    if (!foundAny) {
        double exactMinSq = std::numeric_limits<double>::max();
        for (const auto& seg : segments) {
            double sdx = 0.0;
            if (px < seg.minX) sdx = seg.minX - px;
            else if (px > seg.maxX) sdx = px - seg.maxX;
            double sdy = 0.0;
            if (py < seg.minY) sdy = seg.minY - py;
            else if (py > seg.maxY) sdy = py - seg.maxY;
            if ((sdx * sdx + sdy * sdy) >= exactMinSq) {
                continue;
            }
            const double dSq = pointToSegmentSqDist(px, py, seg);
            if (dSq < exactMinSq) {
                exactMinSq = dSq;
                foundAny = true;
            }
        }
        if (foundAny) {
            minSqDist = exactMinSq;
        }
    }

    return foundAny ? std::sqrt(minSqDist) : 0.0;
}

void evaluateLegacyCircularShape(
    const core::Point2D& customLocalCenter,
    const ShapeParameters& params,
    int w,
    int h,
    double dx,
    double dy,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    ShapeDistanceField field;
    field.gridWidth = w;
    field.gridHeight = h;
    field.dx = dx;
    field.dy = dy;
    field.originMin = core::Point2D(0.0, 0.0);
    field.minGx = 0;
    field.maxGx = w - 1;
    field.minGy = 0;
    field.maxGy = h - 1;

    const size_t totalPixels = static_cast<size_t>(w) * static_cast<size_t>(h);
    field.bboxDist.assign(totalPixels, -1.0f);

    const double fallbackRadius = std::min(w * dx, h * dy) * 0.5;
    const core::Point2D fallbackCenter(w * dx * 0.5, h * dy * 0.5);
    const double rUse = (params.customRadius > 0.0) ? params.customRadius : fallbackRadius;
    const core::Point2D cUse = params.autoConeCenter ? fallbackCenter : customLocalCenter;

    double scannedMaxDist = 0.0;
    double sumX = 0.0;
    double sumY = 0.0;
    size_t insideCount = 0;

    for (int gy = 0; gy < h; ++gy) {
        const double py = (static_cast<double>(gy) + 0.5) * dy;
        const size_t rowBase = static_cast<size_t>(gy) * static_cast<size_t>(w);
        for (int gx = 0; gx < w; ++gx) {
            const double px = (static_cast<double>(gx) + 0.5) * dx;
            const double dCenter = std::hypot(px - cUse.x, py - cUse.y);
            if (dCenter <= rUse) {
                const double distEdge = std::max(0.0, rUse - dCenter);
                field.bboxDist[rowBase + static_cast<size_t>(gx)] = static_cast<float>(distEdge);
                scannedMaxDist = std::max(scannedMaxDist, distEdge);
                sumX += px;
                sumY += py;
                ++insideCount;
            }
        }
    }

    if (insideCount > 0) {
        field.scannedMaxDist = scannedMaxDist;
        field.centroid = core::Point2D(sumX / static_cast<double>(insideCount), sumY / static_cast<double>(insideCount));
        field.insideCount = insideCount;
        field.valid = true;
    }

    (void)ShapeEditor::evaluateFromDistanceField(field, params, outContribution, outCoverageMask);
}

} // namespace

ShapeDistanceField ShapeEditor::precomputeDistanceField(
    std::span<const core::Polyline> boundaries,
    const core::StockMaterial& stock,
    int gridWidth,
    int gridHeight
) {
    ShapeDistanceField field;
    const int w = std::max(1, gridWidth);
    const int h = std::max(1, gridHeight);
    const double physicalW = std::max(1e-3, stock.width);
    const double physicalH = std::max(1e-3, stock.height);
    const double dx = physicalW / static_cast<double>(w);
    const double dy = physicalH / static_cast<double>(h);
    const core::Point2D originMin = stock.physicalBounds().minPoint;

    field.gridWidth = w;
    field.gridHeight = h;
    field.dx = dx;
    field.dy = dy;
    field.originMin = originMin;

    const double tessTol = std::clamp(0.20 * std::min(dx, dy), 0.02, 0.15);
    std::vector<PrecomputedSegment> allSegments;
    core::BoundingBox2D combinedBbox;

    for (const auto& poly : boundaries) {
        const core::Polyline local = flattenClosedPolylineLocal(poly, originMin, tessTol);
        appendPolygonSegments(local, allSegments, combinedBbox);
    }

    if (allSegments.empty() || !combinedBbox.isValid) {
        return field;
    }

    const int minGx = std::clamp(static_cast<int>(std::floor(combinedBbox.minPoint.x / dx)) - 1, 0, w - 1);
    const int maxGx = std::clamp(static_cast<int>(std::ceil(combinedBbox.maxPoint.x / dx)) + 1, 0, w - 1);
    const int minGy = std::clamp(static_cast<int>(std::floor(combinedBbox.minPoint.y / dy)) - 1, 0, h - 1);
    const int maxGy = std::clamp(static_cast<int>(std::ceil(combinedBbox.maxPoint.y / dy)) + 1, 0, h - 1);
    if (minGx > maxGx || minGy > maxGy) {
        return field;
    }

    field.minGx = minGx;
    field.maxGx = maxGx;
    field.minGy = minGy;
    field.maxGy = maxGy;

    const int bboxW = maxGx - minGx + 1;
    const int bboxH = maxGy - minGy + 1;
    const size_t bboxCount = static_cast<size_t>(bboxW) * static_cast<size_t>(bboxH);

    // 1. Build 1D scanline CSR buckets and rasterize exact even-odd insideMask
    std::vector<int> rowCounts(static_cast<size_t>(bboxH), 0);
    const int segCount = static_cast<int>(allSegments.size());
    for (int si = 0; si < segCount; ++si) {
        const auto& seg = allSegments[static_cast<size_t>(si)];
        const int r0 = std::max(0, static_cast<int>(std::floor(seg.minY / dy - 0.5)) - minGy);
        const int r1 = std::min(bboxH - 1, static_cast<int>(std::ceil(seg.maxY / dy - 0.5)) - minGy);
        for (int ly = r0; ly <= r1; ++ly) {
            ++rowCounts[static_cast<size_t>(ly)];
        }
    }
    std::vector<int> rowOffsets(static_cast<size_t>(bboxH + 1), 0);
    for (int ly = 0; ly < bboxH; ++ly) {
        rowOffsets[static_cast<size_t>(ly + 1)] = rowOffsets[static_cast<size_t>(ly)] + rowCounts[static_cast<size_t>(ly)];
    }
    std::vector<int> rowSegIds(static_cast<size_t>(rowOffsets.back()));
    std::vector<int> rowCursor = rowOffsets;
    for (int si = 0; si < segCount; ++si) {
        const auto& seg = allSegments[static_cast<size_t>(si)];
        const int r0 = std::max(0, static_cast<int>(std::floor(seg.minY / dy - 0.5)) - minGy);
        const int r1 = std::min(bboxH - 1, static_cast<int>(std::ceil(seg.maxY / dy - 0.5)) - minGy);
        for (int ly = r0; ly <= r1; ++ly) {
            rowSegIds[static_cast<size_t>(rowCursor[static_cast<size_t>(ly)]++)] = si;
        }
    }

    std::vector<uint8_t> insideMask(bboxCount, 0);
    size_t rawInsideCount = 0;

#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        std::vector<double> xCross;
        size_t localRawInside = 0;
#if defined(_OPENMP)
        #pragma omp for schedule(dynamic, 8) nowait
#endif
        for (int ly = 0; ly < bboxH; ++ly) {
            const int gy = minGy + ly;
            const double py = (static_cast<double>(gy) + 0.5) * dy;
            xCross.clear();

            const int bBegin = rowOffsets[static_cast<size_t>(ly)];
            const int bEnd = rowOffsets[static_cast<size_t>(ly + 1)];
            for (int idx = bBegin; idx < bEnd; ++idx) {
                const auto& seg = allSegments[static_cast<size_t>(rowSegIds[static_cast<size_t>(idx)])];
                if ((seg.p1y > py) != (seg.p2y > py)) {
                    const double xc = (seg.p2x - seg.p1x) * (py - seg.p1y) / (seg.p2y - seg.p1y) + seg.p1x;
                    xCross.push_back(xc);
                }
            }
            if (xCross.size() < 2) {
                continue;
            }
            std::sort(xCross.begin(), xCross.end());
            const size_t rowBase = static_cast<size_t>(ly) * static_cast<size_t>(bboxW);
            const size_t pairCount = xCross.size() / 2;
            for (size_t k = 0; k < pairCount; ++k) {
                const double x0 = xCross[2 * k];
                const double x1 = xCross[2 * k + 1];
                int lxStart = std::max(0, static_cast<int>(std::floor(x0 / dx - 0.5)) - minGx);
                while (lxStart < bboxW && (static_cast<double>(minGx + lxStart) + 0.5) * dx < x0) {
                    ++lxStart;
                }
                int lxEnd = std::min(bboxW, static_cast<int>(std::ceil(x1 / dx - 0.5)) - minGx + 1);
                while (lxEnd > lxStart && (static_cast<double>(minGx + lxEnd - 1) + 0.5) * dx >= x1) {
                    --lxEnd;
                }
                for (int lx = lxStart; lx < lxEnd; ++lx) {
                    insideMask[rowBase + static_cast<size_t>(lx)] = 1;
                    ++localRawInside;
                }
            }
        }
#if defined(_OPENMP)
        #pragma omp critical
#endif
        {
            rawInsideCount += localRawInside;
        }
#if defined(_OPENMP)
    }
#endif

    if (rawInsideCount == 0) {
        return field;
    }

    // 2. Separable 2D EDT gives tight upper-bound search radius per interior pixel
    std::vector<double> edtSqMm;
    computeSeparableEdtSqMm(insideMask, bboxW, bboxH, dx, dy, edtSqMm);

    // 3. Uniform 2D spatial grid of segments for exact sub-pixel Euclidean distance
    const SpatialSegmentGrid spatialGrid = buildSpatialSegmentGrid(allSegments, combinedBbox, dx, dy);
    const double pixelDiag = std::hypot(dx, dy);

    field.bboxDist.assign(bboxCount, -1.0f);
    double scannedMaxDist = 0.0;
    double sumInsideX = 0.0;
    double sumInsideY = 0.0;
    size_t insideCount = 0;

#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        std::vector<uint32_t> segStamp(allSegments.size(), 0);
        uint32_t stampCounter = 0;
        double localMaxDist = 0.0;
        double localSumX = 0.0;
        double localSumY = 0.0;
        size_t localInsideCount = 0;
#if defined(_OPENMP)
        #pragma omp for schedule(dynamic, 4) nowait
#endif
        for (int ly = 0; ly < bboxH; ++ly) {
            const int gy = minGy + ly;
            const double py = (static_cast<double>(gy) + 0.5) * dy;
            const size_t localRow = static_cast<size_t>(ly) * static_cast<size_t>(bboxW);
            for (int lx = 0; lx < bboxW; ++lx) {
                const size_t lIdx = localRow + static_cast<size_t>(lx);
                if (insideMask[lIdx] == 0) {
                    continue;
                }
                const int gx = minGx + lx;
                const double px = (static_cast<double>(gx) + 0.5) * dx;

                const double edtSq = edtSqMm[lIdx];
                double boundSq = std::numeric_limits<double>::max();
                if (edtSq < 1e17) {
                    const double boundMm = std::sqrt(edtSq) + 2.0 * pixelDiag;
                    boundSq = boundMm * boundMm;
                }

                const double distEdge = queryGridMinSqDist(
                    px, py, boundSq, allSegments, spatialGrid, segStamp, stampCounter);
                field.bboxDist[lIdx] = static_cast<float>(distEdge);
                if (distEdge > localMaxDist) {
                    localMaxDist = distEdge;
                }
                localSumX += px;
                localSumY += py;
                ++localInsideCount;
            }
        }
#if defined(_OPENMP)
        #pragma omp critical
#endif
        {
            if (localMaxDist > scannedMaxDist) {
                scannedMaxDist = localMaxDist;
            }
            sumInsideX += localSumX;
            sumInsideY += localSumY;
            insideCount += localInsideCount;
        }
#if defined(_OPENMP)
    }
#endif

    if (insideCount == 0) {
        field.bboxDist.clear();
        return field;
    }

    field.scannedMaxDist = scannedMaxDist;
    field.centroid = core::Point2D(
        sumInsideX / static_cast<double>(insideCount),
        sumInsideY / static_cast<double>(insideCount)
    );
    field.insideCount = insideCount;
    field.valid = true;
    return field;
}

bool ShapeEditor::evaluateFromDistanceField(
    const ShapeDistanceField& field,
    const ShapeParameters& params,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    const int w = std::max(1, field.gridWidth);
    const int h = std::max(1, field.gridHeight);
    const double dx = std::max(1e-6, field.dx);
    const double dy = std::max(1e-6, field.dy);
    const double physicalW = static_cast<double>(w) * dx;
    const double physicalH = static_cast<double>(h) * dy;

    outContribution = HeightfieldMatrix(w, h, physicalW, physicalH, 0.0f);
    outCoverageMask.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

    if (!field.valid || field.insideCount == 0 || field.minGx > field.maxGx || field.minGy > field.maxGy) {
        return false;
    }

    const int bboxW = field.maxGx - field.minGx + 1;
    const int bboxH = field.maxGy - field.minGy + 1;
    const size_t bboxCount = static_cast<size_t>(bboxW) * static_cast<size_t>(bboxH);
    if (field.bboxDist.size() != bboxCount) {
        return false;
    }

    double maxDist = (params.customRadius > 0.0) ? params.customRadius : field.scannedMaxDist;
    if (maxDist <= 1e-6) {
        maxDist = std::max(dx, dy);
    }

    const core::Point2D center = params.autoConeCenter
        ? field.centroid
        : (params.coneCenter - field.originMin);

    const double angleRad = std::clamp(params.angleDeg, 0.1, 89.9) * std::numbers::pi / 180.0;
    const double draftRad = std::clamp(params.draftAngleDeg, 0.0, 45.0) * std::numbers::pi / 180.0;
    const double tanDraft = std::tan(draftRad);
    const double slope = std::tan(angleRad);
    const double sinAngle = std::sin(angleRad);
    const double sphereR = (sinAngle > 1e-6) ? (maxDist / sinAngle) : maxDist;
    const double hOffset = sphereR * std::cos(angleRad);

    std::vector<float> bboxZ(bboxCount, 0.0f);
    float peakZ = -std::numeric_limits<float>::infinity();

#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        float localPeakZ = -std::numeric_limits<float>::infinity();
#if defined(_OPENMP)
        #pragma omp for schedule(static) nowait
#endif
        for (int ly = 0; ly < bboxH; ++ly) {
            const int gy = field.minGy + ly;
            const double py = (static_cast<double>(gy) + 0.5) * dy;
            const size_t localRow = static_cast<size_t>(ly) * static_cast<size_t>(bboxW);
            for (int lx = 0; lx < bboxW; ++lx) {
                const size_t lIdx = localRow + static_cast<size_t>(lx);
                const float distEdgeF = field.bboxDist[lIdx];
                if (distEdgeF < 0.0f) {
                    continue;
                }
                const double distEdge = static_cast<double>(distEdgeF);
                const int gx = field.minGx + lx;
                const double px = (static_cast<double>(gx) + 0.5) * dx;

                double zVal = params.startHeight;
                switch (params.profileType) {
                    case ShapeProfileType::Dome: {
                        const double dApex = std::max(0.0, maxDist - distEdge);
                        const double zDome = std::sqrt(std::max(0.0, sphereR * sphereR - dApex * dApex)) - hOffset;
                        zVal = params.startHeight + zDome;
                        break;
                    }
                    case ShapeProfileType::Pyramid: {
                        zVal = params.startHeight + distEdge * slope;
                        break;
                    }
                    case ShapeProfileType::Cone: {
                        const double dCenter = std::hypot(px - center.x, py - center.y);
                        if (maxDist > 1e-9) {
                            zVal = params.startHeight + std::max(0.0, 1.0 - dCenter / maxDist) * params.coneMaxHeight;
                        }
                        break;
                    }
                    case ShapeProfileType::Flat: {
                        zVal = params.startHeight;
                        break;
                    }
                }

                if (draftRad > 1e-4 && tanDraft > 1e-6) {
                    const double zDraft = distEdge / tanDraft;
                    if (zVal >= 0.0) {
                        zVal = std::min(zVal, zDraft);
                    } else {
                        zVal = std::max(zVal, -zDraft);
                    }
                }

                const float fz = std::isfinite(zVal) ? static_cast<float>(zVal) : static_cast<float>(params.startHeight);
                bboxZ[lIdx] = fz;
                if (fz > localPeakZ) {
                    localPeakZ = fz;
                }
            }
        }
#if defined(_OPENMP)
        #pragma omp critical
#endif
        {
            if (localPeakZ > peakZ) {
                peakZ = localPeakZ;
            }
        }
#if defined(_OPENMP)
    }
#endif

    const float startH = static_cast<float>(params.startHeight);
    const float limitH = static_cast<float>(params.limitHeight);
    float* contribPtr = outContribution.data();

#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (int ly = 0; ly < bboxH; ++ly) {
        const int gy = field.minGy + ly;
        const size_t localRow = static_cast<size_t>(ly) * static_cast<size_t>(bboxW);
        const size_t globalRow = static_cast<size_t>(gy) * static_cast<size_t>(w);
        for (int lx = 0; lx < bboxW; ++lx) {
            const size_t lIdx = localRow + static_cast<size_t>(lx);
            if (field.bboxDist[lIdx] < 0.0f) {
                continue;
            }
            float val = bboxZ[lIdx];
            if (params.limitMode == HeightLimitMode::LimitToHeight) {
                val = std::min(val, limitH);
            } else if (params.limitMode == HeightLimitMode::ScaleToHeight && peakZ > startH) {
                val = startH + (val - startH) * ((limitH - startH) / (peakZ - startH));
            }
            const int gx = field.minGx + lx;
            const size_t gIdx = globalRow + static_cast<size_t>(gx);
            contribPtr[gIdx] = std::isfinite(val) ? val : 0.0f;
            outCoverageMask[gIdx] = 255;
        }
    }
    return true;
}

bool ShapeEditor::applyDistanceFieldToMatrix(
    HeightfieldMatrix& target,
    const ShapeDistanceField& field,
    const ShapeParameters& params,
    BlendMode blendMode,
    float refZ
) {
    if (target.empty() || !field.valid) {
        return false;
    }
    if (field.gridWidth != target.width() || field.gridHeight != target.height()) {
        return false;
    }

    HeightfieldMatrix contribution;
    std::vector<uint8_t> coverageMask;
    if (!evaluateFromDistanceField(field, params, contribution, coverageMask)) {
        return false;
    }

    ReliefCompositor::blendLayer(
        target.data(),
        contribution.data(),
        coverageMask.data(),
        target.width(),
        target.height(),
        blendMode,
        1.0f,
        false,
        refZ
    );
    return true;
}

double ShapeEditor::pointToPolygonDistance(const core::Point2D& pt, const core::Polyline& poly, bool& isInside) {
    const size_t n = poly.pointCount();
    if (n < 3) {
        isInside = false;
        return 0.0;
    }

    isInside = false;
    double minSqDist = std::numeric_limits<double>::max();

    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const auto& p1 = poly.pointAt(i);
        const auto& p2 = poly.pointAt(j);

        if (((p1.y > pt.y) != (p2.y > pt.y)) &&
            (pt.x < (p2.x - p1.x) * (pt.y - p1.y) / (p2.y - p1.y) + p1.x)) {
            isInside = !isInside;
        }

        const double vx = p2.x - p1.x;
        const double vy = p2.y - p1.y;
        const double segLenSq = vx * vx + vy * vy;
        double t = 0.0;
        if (segLenSq > 1e-12) {
            t = ((pt.x - p1.x) * vx + (pt.y - p1.y) * vy) / segLenSq;
            t = std::clamp(t, 0.0, 1.0);
        }
        const double qx = p1.x + t * vx;
        const double qy = p1.y + t * vy;
        const double sqDist = (pt.x - qx) * (pt.x - qx) + (pt.y - qy) * (pt.y - qy);
        if (sqDist < minSqDist) {
            minSqDist = sqDist;
        }
    }

    return (minSqDist < std::numeric_limits<double>::max()) ? std::sqrt(minSqDist) : 0.0;
}

double ShapeEditor::pointToPolygonsDistance(
    const core::Point2D& pt,
    std::span<const core::Polyline> polys,
    bool& isInside
) {
    isInside = false;
    double minDist = std::numeric_limits<double>::max();
    bool hasAny = false;

    for (const auto& poly : polys) {
        if (poly.pointCount() < 3) {
            continue;
        }
        bool polyInside = false;
        const double d = pointToPolygonDistance(pt, poly, polyInside);
        if (polyInside) {
            isInside = !isInside;
        }
        if (d < minDist) {
            minDist = d;
            hasAny = true;
        }
    }
    return hasAny ? minDist : 0.0;
}

bool ShapeEditor::generateShapeContribution(
    std::span<const core::Polyline> boundaries,
    const core::StockMaterial& stock,
    const ShapeParameters& params,
    int gridWidth,
    int gridHeight,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    const int w = std::max(1, gridWidth);
    const int h = std::max(1, gridHeight);
    const double physicalW = std::max(1e-3, stock.width);
    const double physicalH = std::max(1e-3, stock.height);

    const ShapeDistanceField field = precomputeDistanceField(boundaries, stock, w, h);
    if (!field.valid) {
        outContribution = HeightfieldMatrix(w, h, physicalW, physicalH, 0.0f);
        outCoverageMask.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);
        return false;
    }

    return evaluateFromDistanceField(field, params, outContribution, outCoverageMask);
}

HeightfieldMatrix ShapeEditor::generateShape(
    const core::Polyline& boundary,
    const ShapeParameters& params,
    int gridWidth,
    int gridHeight,
    double physicalWidth,
    double physicalHeight
) {
    const int w = std::max(1, gridWidth);
    const int h = std::max(1, gridHeight);
    const double pw = std::max(1e-3, physicalWidth);
    const double ph = std::max(1e-3, physicalHeight);
    const double dx = pw / static_cast<double>(w);
    const double dy = ph / static_cast<double>(h);

    HeightfieldMatrix contribution;
    std::vector<uint8_t> coverageMask;

    if (boundary.pointCount() >= 2) {
        core::Polyline closedCopy = boundary;
        if (!closedCopy.isClosed()) {
            closedCopy.setClosed(true);
        }
        core::StockMaterial localStock;
        localStock.width = pw;
        localStock.height = ph;
        localStock.origin = core::OriginPosition::BottomLeft;
        const std::vector<core::Polyline> one = {closedCopy};
        if (generateShapeContribution(one, localStock, params, w, h, contribution, coverageMask)) {
            return contribution;
        }
    }

    // Legacy fallback when no boundary is supplied: centered circular shape
    evaluateLegacyCircularShape(
        params.coneCenter,
        params,
        w,
        h,
        dx,
        dy,
        contribution,
        coverageMask
    );
    return contribution;
}

bool ShapeEditor::applyToMatrix(
    HeightfieldMatrix& target,
    std::span<const core::Polyline> boundaries,
    const core::StockMaterial& stock,
    const ShapeParameters& params,
    BlendMode blendMode,
    float refZ
) {
    if (target.empty()) {
        return false;
    }

    const ShapeDistanceField field = precomputeDistanceField(boundaries, stock, target.width(), target.height());
    return applyDistanceFieldToMatrix(target, field, params, blendMode, refZ);
}

void ShapeEditor::applyToMatrix(
    HeightfieldMatrix& target,
    const core::Polyline& boundary,
    const ShapeParameters& params,
    BlendMode blendMode
) {
    if (target.empty()) {
        return;
    }
    HeightfieldMatrix shape = generateShape(
        boundary,
        params,
        target.width(),
        target.height(),
        target.physicalWidth(),
        target.physicalHeight()
    );

    auto layer = std::make_shared<ReliefLayer>("Shape", std::move(shape), blendMode);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {layer};
    target = ReliefCompositor::composite(
        layers, target.width(), target.height(), target.physicalWidth(), target.physicalHeight(), 10.0f, &target);
}

} // namespace degmill::relief
