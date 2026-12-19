// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include "BezierCurve.hpp"
#include <utility>
#include <vector>

namespace degmill::geometry {

/// Normalized span for exact native trimming: either a straight line (p0 -> p3)
/// or a cubic Bezier curve (p0, p1, p2, p3).
struct TrimSpan {
    Point2D p0{0.0, 0.0};
    Point2D p1{0.0, 0.0};
    Point2D p2{0.0, 0.0};
    Point2D p3{0.0, 0.0};
    bool isCurve{false};
    BoundingBox2D bbox;

    [[nodiscard]] Point2D pointAt(double u) const noexcept;
    [[nodiscard]] Point2D derivativeAt(double u) const noexcept;
    [[nodiscard]] double nearestParameter(const Point2D& pt) const noexcept;
    [[nodiscard]] CubicBezier asBezier() const noexcept {
        return CubicBezier(p0, p1, p2, p3);
    }
};

/// Normalized polyline representation indexed over global parameter t in [0, spans.size()].
struct TrimPath {
    bool closed{false};
    std::vector<TrimSpan> spans;
    BoundingBox2D bbox;

    [[nodiscard]] bool empty() const noexcept { return spans.empty(); }
    [[nodiscard]] size_t size() const noexcept { return spans.size(); }
    [[nodiscard]] Point2D initialPoint() const noexcept { return spans.empty() ? Point2D{} : spans.front().p0; }
    [[nodiscard]] Point2D finalPoint() const noexcept { return spans.empty() ? Point2D{} : spans.back().p3; }
    [[nodiscard]] Point2D pointAt(double t) const noexcept;
    [[nodiscard]] double nearestTime(const Point2D& pt) const noexcept;
};

/// Result of trimming a target polyline against cutting contours at a cursor position.
struct TrimResult {
    bool valid{false};
    Polyline deletedPiece;
    std::vector<Polyline> remainingPieces;
};

/// Native C++20 geometry engine for exact line/arc/Bezier intersections,
/// sub-path extraction, and interactive scissors trimming without external dependencies.
class TrimEngine {
public:
    /// Convert a DegMill Polyline into a normalized TrimPath (lines + cubic Beziers).
    [[nodiscard]] static TrimPath toTrimPath(const Polyline& poly);

    /// Convert a vector of DegMill Polylines into normalized TrimPaths.
    [[nodiscard]] static std::vector<TrimPath> toTrimPaths(const std::vector<Polyline>& polylines);

    /// Convert a TrimPath back to a DegMill Polyline (preserving lines and cubic Bezier handles).
    [[nodiscard]] static Polyline toPolyline(const TrimPath& path);

    /// Concatenate two open polylines sharing a seam at a.back() == b.front().
    [[nodiscard]] static Polyline concatPolylines(const Polyline& a, const Polyline& b);

    /// Extract the sub-polyline over global parameter interval [tFrom, tTo] in [0, path.size()].
    [[nodiscard]] static Polyline portion(const TrimPath& path, double tFrom, double tTo);

    /// Find all intersection parameter pairs (ta, tb) between target and each path in others.
    /// Returned pairs hold global times ta in [0, target.size()] and tb in [0, other.size()].
    [[nodiscard]] static std::vector<std::pair<double, double>> crossings(
        const TrimPath& target,
        const std::vector<TrimPath>& others
    );

    /// Find genuine self-intersection parameter pairs (ta, tb) with ta < tb on path.
    [[nodiscard]] static std::vector<std::pair<double, double>> selfCrossings(const TrimPath& path);

    /// Full interactive trim evaluation for targetPoly against otherPolys at mouseWorldPos.
    [[nodiscard]] static TrimResult evaluateTrim(
        const Polyline& targetPoly,
        const std::vector<Polyline>& otherPolys,
        const Point2D& mouseWorldPos,
        double snapTol = 0.08
    );
};

} // namespace degmill::geometry
