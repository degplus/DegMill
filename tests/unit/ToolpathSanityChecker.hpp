// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <vector>
#include <string>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <clipper2/clipper.h>
#include "cam/Toolpath.hpp"
#include "core/Polyline.hpp"
#include "geometry/BezierCurve.hpp"

namespace degmill::test {

struct SanityResult {
    bool passed{true};
    int rapidGougeCount{0};
    int depthViolationCount{0};
    int islandInvasionCount{0};
    int invalidFeedCount{0};
    std::vector<std::string> errors;

    [[nodiscard]] std::string summary() const {
        std::ostringstream ss;
        ss << "SanityResult: " << (passed ? "PASSED" : "FAILED")
           << " (RapidGouges=" << rapidGougeCount
           << ", DepthViolations=" << depthViolationCount
           << ", IslandInvasions=" << islandInvasionCount
           << ", InvalidFeeds=" << invalidFeedCount << ")";
        for (const auto& err : errors) {
            ss << "\n  [ERROR] " << err;
        }
        return ss.str();
    }
};

class ToolpathSanityChecker {
public:
    /// Computes the exact minimum distance from point P to segment AB.
    static double pointSegmentDistance(const core::Point2D& p, const core::Point2D& a, const core::Point2D& b) {
        double dx = b.x - a.x;
        double dy = b.y - a.y;
        double l2 = dx * dx + dy * dy;
        if (l2 < 1e-12) return std::hypot(p.x - a.x, p.y - a.y);
        double t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0, 1.0);
        double projX = a.x + t * dx;
        double projY = a.y + t * dy;
        return std::hypot(p.x - projX, p.y - projY);
    }

    /// Discretizes polylines into high-resolution Clipper2 PathD (evaluating arc bulges and Béziers).
    static Clipper2Lib::PathsD discretizeIslands(const std::vector<core::Polyline>& islands, double tolerance = 0.01) {
        Clipper2Lib::PathsD paths;
        for (const auto& isl : islands) {
            Clipper2Lib::PathD path;
            const size_t count = isl.pointCount();
            if (count == 0) continue;
            for (size_t i = 0; i < count; ++i) {
                const auto& nA = isl.nodeAt(i);
                const size_t nextIdx = (i + 1) % count;
                const auto& nB = isl.nodeAt(nextIdx);
                if (i + 1 < count || isl.isClosed()) {
                    if (nA.outgoingSpan == core::SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
                        const auto beziers = core::Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
                        for (const auto& bez : beziers) {
                            geometry::CubicBezier cb(bez.p0, bez.p1, bez.p2, bez.p3);
                            auto pts = cb.tessellate(tolerance);
                            for (size_t k = 0; k + 1 < pts.size(); ++k) {
                                path.push_back(Clipper2Lib::PointD(pts[k].x, pts[k].y));
                            }
                        }
                        continue;
                    }
                    if (nA.hasHandleOut || nB.hasHandleIn) {
                        core::Point2D hA = nA.hasHandleOut ? nA.handleOut : nA.point;
                        core::Point2D hB = nB.hasHandleIn ? nB.handleIn : nB.point;
                        geometry::CubicBezier bez(nA.point, hA, hB, nB.point);
                        auto pts = bez.tessellate(tolerance);
                        for (size_t k = 0; k + 1 < pts.size(); ++k) {
                            path.push_back(Clipper2Lib::PointD(pts[k].x, pts[k].y));
                        }
                        continue;
                    }
                }
                path.push_back(Clipper2Lib::PointD(nA.point.x, nA.point.y));
            }
            if (!path.empty()) {
                paths.push_back(path);
            }
        }
        return paths;
    }

    /// Validates that no cutting or rapid move violates the material bottom envelope.
    static bool checkNoGougeBelowBottom(const cam::Toolpath& tp, double zBottom,
                                        double tolerance = 0.05, SanityResult* outResult = nullptr) {
        bool ok = true;
        for (size_t i = 0; i < tp.points.size(); ++i) {
            const auto& pt = tp.points[i];
            if (pt.z < zBottom - tolerance) {
                ok = false;
                if (outResult) {
                    outResult->passed = false;
                    outResult->depthViolationCount++;
                    if (outResult->errors.size() < 20) {
                        std::ostringstream ss;
                        ss << "Point " << i << " at (" << pt.x << ", " << pt.y << ", " << pt.z
                           << ") cuts below bottom " << zBottom << " (tolerance=" << tolerance << ")";
                        outResult->errors.push_back(ss.str());
                    }
                }
            }
        }
        return ok;
    }

    /// Validates that rapid moves (G0) never cut material below the surface.
    static bool checkNoRapidGouge(const cam::Toolpath& tp, [[maybe_unused]] double safeZ,
                                  double tolerance = 0.05, SanityResult* outResult = nullptr) {
        bool ok = true;
        for (size_t i = 1; i < tp.points.size(); ++i) {
            const auto& prev = tp.points[i - 1];
            const auto& curr = tp.points[i];

            if (curr.motion == postp::MotionType::Rapid) {
                double dxy2 = (curr.x - prev.x) * (curr.x - prev.x) + (curr.y - prev.y) * (curr.y - prev.y);
                bool isLateral = dxy2 > 0.01;
                bool isPlungingDown = curr.z < prev.z - tolerance;

                // 1. Rapid downward plunge into material below surface (Z < -tolerance) is a critical crash!
                if (isPlungingDown && curr.z < -tolerance) {
                    ok = false;
                    if (outResult) {
                        outResult->passed = false;
                        outResult->rapidGougeCount++;
                        if (outResult->errors.size() < 20) {
                            std::ostringstream ss;
                            ss << "Rapid downward plunge into material between point " << (i - 1)
                               << " (" << prev.x << ", " << prev.y << ", " << prev.z << ") and point " << i
                               << " (" << curr.x << ", " << curr.y << ", " << curr.z << ")!";
                            outResult->errors.push_back(ss.str());
                        }
                    }
                }

                // 2. Rapid lateral motion (XY) while inside material (Z < -tolerance) is a severe side collision!
                if (isLateral && (curr.z < -tolerance || prev.z < -tolerance)) {
                    ok = false;
                    if (outResult) {
                        outResult->passed = false;
                        outResult->rapidGougeCount++;
                        if (outResult->errors.size() < 20) {
                            std::ostringstream ss;
                            ss << "Rapid lateral motion inside material between point " << (i - 1)
                               << " (" << prev.x << ", " << prev.y << ", " << prev.z << ") and point " << i
                               << " (" << curr.x << ", " << curr.y << ", " << curr.z << ")!";
                            outResult->errors.push_back(ss.str());
                        }
                    }
                }
            }
        }
        return ok;
    }

    /// Pure floating-point 2D ray-casting point-in-polygon test (Jordan curve theorem).
    static bool isPointInsidePolygon(const core::Point2D& pt, const Clipper2Lib::PathD& polygon) {
        if (polygon.size() < 3) return false;
        bool inside = false;
        const size_t n = polygon.size();
        for (size_t i = 0, j = n - 1; i < n; j = i++) {
            const double xi = polygon[i].x, yi = polygon[i].y;
            const double xj = polygon[j].x, yj = polygon[j].y;
            if (((yi > pt.y) != (yj > pt.y)) &&
                (pt.x < (xj - xi) * (pt.y - yi) / (yj - yi) + xi)) {
                inside = !inside;
            }
        }
        return inside;
    }

    /// Validates that cutting passes do not invade islands (obstacles / unmachined bosses).
    static bool checkNoIslandInvasion(const cam::Toolpath& tp,
                                      const std::vector<core::Polyline>& islands,
                                      double toolRadius,
                                      double tolerance = 0.05,
                                      SanityResult* outResult = nullptr) {
        if (islands.empty()) return true;

        Clipper2Lib::PathsD islandPaths = discretizeIslands(islands, 0.005);

        bool ok = true;
        for (size_t i = 0; i < tp.points.size(); ++i) {
            const auto& pt = tp.points[i];
            if (pt.motion == postp::MotionType::Rapid || pt.z >= -0.01) continue;

            std::vector<core::Point2D> samplePts;
            samplePts.emplace_back(pt.x, pt.y);

            if (i > 0 && (pt.isArc || pt.motion == postp::MotionType::ArcCW || pt.motion == postp::MotionType::ArcCCW)) {
                const auto& prev = tp.points[i - 1];
                const double cx = prev.x + pt.i;
                const double cy = prev.y + pt.j;
                const double r = std::hypot(pt.i, pt.j);
                if (r > 1e-4) {
                    const double th0 = std::atan2(prev.y - cy, prev.x - cx);
                    double th1 = std::atan2(pt.y - cy, pt.x - cx);
                    const bool isCW = (pt.motion == postp::MotionType::ArcCW);
                    if (isCW && th1 >= th0) th1 -= 2.0 * M_PI;
                    else if (!isCW && th1 <= th0) th1 += 2.0 * M_PI;
                    const double sweep = std::abs(th1 - th0);
                    const int steps = std::clamp(static_cast<int>(std::ceil(sweep / (10.0 * (M_PI / 180.0)))), 4, 32);
                    for (int s = 1; s < steps; ++s) {
                        const double frac = static_cast<double>(s) / static_cast<double>(steps);
                        const double th = th0 + frac * (th1 - th0);
                        samplePts.emplace_back(cx + r * std::cos(th), cy + r * std::sin(th));
                    }
                }
            }

            bool pointFailed = false;
            for (const auto& p : samplePts) {
                for (const auto& path : islandPaths) {
                    if (path.size() < 3) continue;

                    // 1. Tool center inside island body is an absolute crash
                    if (isPointInsidePolygon(p, path)) {
                        ok = false;
                        pointFailed = true;
                        if (outResult) {
                            outResult->passed = false;
                            outResult->islandInvasionCount++;
                            if (outResult->errors.size() < 20) {
                                std::ostringstream ss;
                                ss << "Tool center at point " << i << " (" << p.x << ", " << p.y << ", z=" << pt.z
                                   << ") is INSIDE island body!";
                                outResult->errors.push_back(ss.str());
                            }
                        }
                        break;
                    }

                    // 2. Minimum distance from tool center to island boundary
                    double minDist = 1e9;
                    for (size_t k = 0; k < path.size(); ++k) {
                        size_t kNext = (k + 1) % path.size();
                        core::Point2D a(path[k].x, path[k].y);
                        core::Point2D b(path[kNext].x, path[kNext].y);
                        minDist = std::min(minDist, pointSegmentDistance(p, a, b));
                    }

                    if (minDist < toolRadius - tolerance) {
                        ok = false;
                        pointFailed = true;
                        if (outResult) {
                            outResult->passed = false;
                            outResult->islandInvasionCount++;
                            if (outResult->errors.size() < 20) {
                                std::ostringstream ss;
                                ss << "Tool cutter edge at point " << i << " (" << p.x << ", " << p.y << ", z=" << pt.z
                                   << ") penetrates island by " << (toolRadius - minDist) << " mm (minDist=" << minDist
                                   << ", toolRadius=" << toolRadius << ")!";
                                outResult->errors.push_back(ss.str());
                            }
                        }
                        break;
                    }
                }
                if (pointFailed) break;
            }
        }
        return ok;
    }

    /// Master validation combining all universal sanity checks.
    static SanityResult validate(const cam::Toolpath& tp,
                                 double safeZ,
                                 double zBottom,
                                 const std::vector<core::Polyline>& islands = {},
                                 double toolRadius = 0.0,
                                 double tolerance = 0.05) {
        SanityResult res;
        checkNoGougeBelowBottom(tp, zBottom, tolerance, &res);
        checkNoRapidGouge(tp, safeZ, tolerance, &res);
        checkNoIslandInvasion(tp, islands, toolRadius, tolerance, &res);
        return res;
    }
};

} // namespace degmill::test
