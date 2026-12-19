// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ReliefSlicer.hpp"
#include <algorithm>
#include <cmath>
#include <map>

namespace degmill::relief {

std::vector<ReliefSlice> ReliefSlicer::sliceByThickness(
    const HeightfieldMatrix& matrix,
    double sliceThickness,
    bool extractContours
) {
    std::vector<ReliefSlice> slices;
    if (matrix.empty() || sliceThickness <= 1e-4) return slices;

    float minZ = matrix.minZ();
    float maxZ = matrix.maxZ();
    double totalRange = std::max(0.0, static_cast<double>(maxZ - minZ));

    size_t count = std::max(size_t(1), static_cast<size_t>(std::ceil(totalRange / sliceThickness)));
    if (totalRange <= 1e-6) count = 1;

    slices.reserve(count);

    int w = matrix.width();
    int h = matrix.height();
    double pw = matrix.physicalWidth();
    double ph = matrix.physicalHeight();

    for (size_t k = 0; k < count; ++k) {
        ReliefSlice slice;
        slice.index = k;
        slice.zBottom = minZ + k * sliceThickness;
        slice.zTop = slice.zBottom + sliceThickness;
        slice.thickness = sliceThickness;
        slice.sliceMatrix = HeightfieldMatrix(w, h, pw, ph, 0.0f);

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                float z = matrix.get(x, y);
                float relZ = std::clamp(z - static_cast<float>(slice.zBottom), 0.0f, static_cast<float>(sliceThickness));
                slice.sliceMatrix.set(x, y, relZ);
            }
        }

        if (extractContours) {
            slice.boundaryContours = extractIsolineContours(matrix, slice.zBottom);
        }

        slices.push_back(std::move(slice));
    }

    return slices;
}

std::vector<ReliefSlice> ReliefSlicer::sliceByCount(
    const HeightfieldMatrix& matrix,
    size_t sliceCount,
    bool extractContours
) {
    if (matrix.empty() || sliceCount == 0) return {};

    float minZ = matrix.minZ();
    float maxZ = matrix.maxZ();
    double totalRange = std::max(0.0, static_cast<double>(maxZ - minZ));
    double thickness = (totalRange > 1e-6) ? (totalRange / sliceCount) : 1.0;

    return sliceByThickness(matrix, thickness, extractContours);
}

std::vector<core::Polyline> ReliefSlicer::extractIsolineContours(
    const HeightfieldMatrix& matrix,
    double zElevation
) {
    std::vector<core::Polyline> contours;
    if (matrix.width() < 2 || matrix.height() < 2) return contours;

    int w = matrix.width();
    int h = matrix.height();
    double dx = matrix.deltaX();
    double dy = matrix.deltaY();
    float zElev = static_cast<float>(zElevation);

    struct Segment {
        core::Point2D p1;
        core::Point2D p2;
    };
    std::vector<Segment> segments;

    auto interp = [](double x0, double x1, float z0, float z1, float targetZ) -> double {
        float denom = z1 - z0;
        if (std::abs(denom) < 1e-6f) return x0;
        float t = std::clamp((targetZ - z0) / denom, 0.0f, 1.0f);
        return x0 + t * (x1 - x0);
    };

    for (int y = 0; y < h - 1; ++y) {
        double y0 = y * dy;
        double y1 = (y + 1) * dy;
        for (int x = 0; x < w - 1; ++x) {
            double x0 = x * dx;
            double x1 = (x + 1) * dx;

            float z00 = matrix.get(x, y);
            float z10 = matrix.get(x + 1, y);
            float z11 = matrix.get(x + 1, y + 1);
            float z01 = matrix.get(x, y + 1);

            int mask = 0;
            if (z00 >= zElev) mask |= 1;
            if (z10 >= zElev) mask |= 2;
            if (z11 >= zElev) mask |= 4;
            if (z01 >= zElev) mask |= 8;

            if (mask == 0 || mask == 15) continue;

            core::Point2D edgeBottom(interp(x0, x1, z00, z10, zElev), y0);
            core::Point2D edgeRight(x1, interp(y0, y1, z10, z11, zElev));
            core::Point2D edgeTop(interp(x0, x1, z01, z11, zElev), y1);
            core::Point2D edgeLeft(x0, interp(y0, y1, z00, z01, zElev));

            switch (mask) {
                case 1:  case 14: segments.push_back({edgeLeft, edgeBottom}); break;
                case 2:  case 13: segments.push_back({edgeBottom, edgeRight}); break;
                case 3:  case 12: segments.push_back({edgeLeft, edgeRight}); break;
                case 4:  case 11: segments.push_back({edgeRight, edgeTop}); break;
                case 5:
                    segments.push_back({edgeLeft, edgeTop});
                    segments.push_back({edgeBottom, edgeRight});
                    break;
                case 6:  case 9:  segments.push_back({edgeBottom, edgeTop}); break;
                case 7:  case 8:  segments.push_back({edgeLeft, edgeTop}); break;
                case 10:
                    segments.push_back({edgeLeft, edgeBottom});
                    segments.push_back({edgeRight, edgeTop});
                    break;
            }
        }
    }

    // Stitch segments into polylines
    std::vector<bool> used(segments.size(), false);
    for (size_t i = 0; i < segments.size(); ++i) {
        if (used[i]) continue;

        core::Polyline poly;
        poly.addPoint(segments[i].p1);
        poly.addPoint(segments[i].p2);
        used[i] = true;

        bool extended = true;
        while (extended) {
            extended = false;
            core::Point2D tip = poly.pointAt(poly.pointCount() - 1);
            for (size_t j = 0; j < segments.size(); ++j) {
                if (used[j]) continue;
                if (std::hypot(segments[j].p1.x - tip.x, segments[j].p1.y - tip.y) < 1e-4) {
                    poly.addPoint(segments[j].p2);
                    used[j] = true;
                    extended = true;
                    break;
                } else if (std::hypot(segments[j].p2.x - tip.x, segments[j].p2.y - tip.y) < 1e-4) {
                    poly.addPoint(segments[j].p1);
                    used[j] = true;
                    extended = true;
                    break;
                }
            }
        }

        if (poly.pointCount() >= 2) {
            const auto& pFirst = poly.pointAt(0);
            const auto& pLast = poly.pointAt(poly.pointCount() - 1);
            if (std::hypot(pFirst.x - pLast.x, pFirst.y - pLast.y) < 1e-4) {
                poly.setClosed(true);
            }
            contours.push_back(std::move(poly));
        }
    }

    return contours;
}

} // namespace degmill::relief
