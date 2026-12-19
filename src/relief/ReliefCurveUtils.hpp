// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "core/Polyline.hpp"
#include "geometry/BezierCurve.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace degmill::relief {

// Tessellates a single span (Line, bulge Arc, or cubic Bezier) appending points after nA.point.
inline void appendSpanTessellated(
    const core::Node2D& nA,
    const core::Node2D& nB,
    std::vector<core::Point2D>& outPts,
    double tol = 0.03
) {
    if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
        const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
        for (const auto& bez : beziers) {
            geometry::CubicBezier cb(bez.p0, bez.p1, bez.p2, bez.p3);
            const auto sub = cb.tessellate(tol);
            for (size_t k = 1; k < sub.size(); ++k) {
                outPts.push_back(sub[k]);
            }
        }
    } else if (nA.hasHandleOut || nB.hasHandleIn) {
        const core::Point2D p0 = nA.point;
        const core::Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
        const core::Point2D p2 = nB.hasHandleIn ? nB.handleIn : nB.point;
        const core::Point2D p3 = nB.point;
        geometry::CubicBezier cb(p0, p1, p2, p3);
        const auto sub = cb.tessellate(tol);
        for (size_t k = 1; k < sub.size(); ++k) {
            outPts.push_back(sub[k]);
        }
    } else {
        outPts.push_back(nB.point);
    }
}

// Tessellates a CAD Polyline (lines, bulge arcs, cubic Beziers) into dense 2D points.
[[nodiscard]] inline std::vector<core::Point2D> tessellatePolylinePoints(
    const core::Polyline& poly,
    double tol = 0.03
) {
    std::vector<core::Point2D> pts;
    const size_t n = poly.pointCount();
    if (n < 2) {
        if (n == 1) pts.push_back(poly.pointAt(0));
        return pts;
    }

    const size_t segCount = poly.isClosed() ? n : (n - 1);
    pts.reserve(segCount * 4 + 1);
    pts.push_back(poly.pointAt(0));

    for (size_t i = 0; i < segCount; ++i) {
        appendSpanTessellated(poly.nodeAt(i), poly.nodeAt((i + 1) % n), pts, tol);
    }

    std::vector<core::Point2D> clean;
    clean.reserve(pts.size());
    for (const auto& pt : pts) {
        if (clean.empty() || pt.distanceTo(clean.back()) > 1e-6) {
            clean.push_back(pt);
        }
    }
    if (poly.isClosed() && clean.size() >= 2 && clean.front().distanceTo(clean.back()) < 1e-6) {
        clean.pop_back();
    }
    return clean;
}

// Samples an open 2D cross-section curve as height Z(v) relative to minY across v in [0, 1].
struct SampledReliefProfile {
    std::vector<core::Point2D> pts;
    double xStart{0.0};
    double xEnd{0.0};
    double minY{0.0};
    double maxY{0.0};
    double width{0.0};
    bool valid{false};

    void build(const core::Polyline& poly) {
        pts = tessellatePolylinePoints(poly, 0.02);
        if (pts.size() < 2) {
            valid = false;
            return;
        }
        xStart = pts.front().x;
        xEnd = pts.back().x;
        minY = pts.front().y;
        maxY = pts.front().y;
        double minX = pts.front().x;
        double maxX = pts.front().x;
        for (const auto& pt : pts) {
            minY = std::min(minY, pt.y);
            maxY = std::max(maxY, pt.y);
            minX = std::min(minX, pt.x);
            maxX = std::max(maxX, pt.x);
        }
        width = std::max(std::abs(xEnd - xStart), maxX - minX);
        valid = (width > 1e-6);
    }

    [[nodiscard]] double evalZ(double v, bool flip, bool mirrorHalf = false) const noexcept {
        if (!valid || pts.size() < 2) return 0.0;
        double vv = std::clamp(v, 0.0, 1.0);
        if (mirrorHalf) {
            vv = (vv <= 0.5) ? (vv * 2.0) : ((1.0 - vv) * 2.0);
        }
        if (flip) {
            vv = 1.0 - vv;
        }

        const double dxSpan = xEnd - xStart;
        if (std::abs(dxSpan) <= 1e-6) {
            const double pos = vv * static_cast<double>(pts.size() - 1);
            const size_t i0 = std::min(pts.size() - 1, static_cast<size_t>(std::floor(pos)));
            const size_t i1 = std::min(pts.size() - 1, i0 + 1);
            const double frac = pos - static_cast<double>(i0);
            const double y = pts[i0].y * (1.0 - frac) + pts[i1].y * frac;
            return y - minY;
        }

        const double xTarget = xStart + vv * dxSpan;
        bool found = false;
        double bestY = minY;
        for (size_t i = 0; i + 1 < pts.size(); ++i) {
            const double x0 = pts[i].x;
            const double x1 = pts[i + 1].x;
            const double lo = std::min(x0, x1) - 1e-9;
            const double hi = std::max(x0, x1) + 1e-9;
            if (xTarget >= lo && xTarget <= hi) {
                const double segDx = x1 - x0;
                const double t = (std::abs(segDx) > 1e-9)
                    ? std::clamp((xTarget - x0) / segDx, 0.0, 1.0)
                    : 0.5;
                const double y = pts[i].y + t * (pts[i + 1].y - pts[i].y);
                if (!found || y > bestY) {
                    bestY = y;
                    found = true;
                }
            }
        }
        if (!found) {
            bestY = (vv < 0.5) ? pts.front().y : pts.back().y;
        }
        return bestY - minY;
    }

    [[nodiscard]] double evalModulation(double u) const noexcept {
        if (!valid) return 1.0;
        const double rangeY = maxY - minY;
        if (rangeY <= 1e-6) return 1.0;
        return std::clamp(evalZ(u, false, false) / rangeY, 0.0, 1.0);
    }
};

} // namespace degmill::relief
