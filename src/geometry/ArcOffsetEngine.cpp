// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ArcOffsetEngine.hpp"
#include "ArcFitter.hpp"
#include "clipper2/clipper.h"
#include <cmath>
#include <numbers>
#include <algorithm>

namespace degmill::geometry {

namespace {

// ---------------------------------------------------------------------------
// Analytic offset of individual segments
// ---------------------------------------------------------------------------

// Offset a line segment by delta along its left normal.
// The normal points to the left of the travel direction (p0 → p1).
ArcSegment offsetLine(const ArcSegment& seg, double delta) {
    const double dx = seg.p1.x - seg.p0.x;
    const double dy = seg.p1.y - seg.p0.y;
    const double len = std::hypot(dx, dy);
    if (len < 1e-9) return seg;

    // Right normal (consistent with DegMill convention for outward = positive delta)
    const double nx = dy / len;
    const double ny = -dx / len;

    const Point2D p0(seg.p0.x + nx * delta, seg.p0.y + ny * delta);
    const Point2D p1(seg.p1.x + nx * delta, seg.p1.y + ny * delta);
    return ArcSegment::makeLine(p0, p1);
}

// Offset an arc segment: same center, radius ± delta.
// For a CCW arc (positive sweep), the "outward" direction is away from center,
// so outward offset increases radius. For CW arc (negative sweep), outward
// offset decreases radius.
ArcSegment offsetArc(const ArcSegment& seg, double delta) {
    // For CCW    // For Right normal outward convention:
    // CCW (sweep > 0) -> right normal is OUTWARD -> R increases by delta
    // CW (sweep < 0) -> right normal is INWARD -> R decreases by delta
    const double newRadius = seg.radius + (seg.sweep > 0 ? delta : -delta);

    if (newRadius <= 1e-9) {
        // Arc collapsed: return degenerate (will be filtered later)
        return ArcSegment::makeLine(seg.center, seg.center);
    }

    // Recompute start and end points on the new radius
    const double a0 = seg.startAngle;
    const double a1 = seg.startAngle + seg.sweep;
    const Point2D p0(seg.center.x + newRadius * std::cos(a0),
                     seg.center.y + newRadius * std::sin(a0));
    const Point2D p1(seg.center.x + newRadius * std::cos(a1),
                     seg.center.y + newRadius * std::sin(a1));

    return ArcSegment::makeArc(p0, p1, seg.center, newRadius, a0, seg.sweep);
}

// ---------------------------------------------------------------------------
// Corner/join handling between consecutive offset segments
// ---------------------------------------------------------------------------

// Compute the tangent direction at the end of a segment.
Point2D endTangent(const ArcSegment& seg) {
    if (seg.kind == ArcSegment::Line) {
        const Point2D d = seg.p1 - seg.p0;
        const double len = d.length();
        if (len < 1e-9) return Point2D(1.0, 0.0);
        return d / len;
    }
    // Arc: tangent is perpendicular to radius at end point
    const double aEnd = seg.startAngle + seg.sweep;
    if (seg.sweep > 0.0) {
        return Point2D(-std::sin(aEnd), std::cos(aEnd));
    }
    return Point2D(std::sin(aEnd), -std::cos(aEnd));
}

// Compute the tangent direction at the start of a segment.
Point2D startTangent(const ArcSegment& seg) {
    if (seg.kind == ArcSegment::Line) {
        const Point2D d = seg.p1 - seg.p0;
        const double len = d.length();
        if (len < 1e-9) return Point2D(1.0, 0.0);
        return d / len;
    }
    if (seg.sweep > 0.0) {
        return Point2D(-std::sin(seg.startAngle), std::cos(seg.startAngle));
    }
    return Point2D(std::sin(seg.startAngle), -std::cos(seg.startAngle));
}

// Line-line intersection. Returns false if parallel.
bool lineLineIntersect(const Point2D& p1, const Point2D& d1,
                       const Point2D& p2, const Point2D& d2,
                       Point2D& outPt) {
    const double denom = d1.x * d2.y - d1.y * d2.x;
    if (std::abs(denom) < 1e-12) return false;
    const double t = ((p2.x - p1.x) * d2.y - (p2.y - p1.y) * d2.x) / denom;
    outPt = Point2D(p1.x + t * d1.x, p1.y + t * d1.y);
    return true;
}

// Create a fillet arc between two offset segments at a convex corner.
// The arc has radius = |delta| and connects the end of seg_prev to the
// start of seg_next, centered at the original corner vertex.
ArcSegment createFilletArc(const ArcSegment& prevOff, const ArcSegment& nextOff,
                           double delta) {
    const Point2D pEnd = prevOff.p1;
    const Point2D pStart = nextOff.p0;

    // The fillet center is the original unoffset corner point, which is at
    // distance |delta| from both pEnd and pStart.
    // For simplicity, compute center from the intersection of the normals
    // at pEnd and pStart.
    const Point2D t1 = endTangent(prevOff);
    const Point2D t2 = startTangent(nextOff);
    const Point2D n1(t1.y, -t1.x);  // Right normal at end of prev
    const Point2D n2(t2.y, -t2.x);  // Right normal at start of next

    Point2D center;
    if (!lineLineIntersect(pEnd, n1, pStart, n2, center)) {
        // Parallel: just connect with a line
        return ArcSegment::makeLine(pEnd, pStart);
    }

    const double radius = std::abs(delta);
    const double a0 = std::atan2(pEnd.y - center.y, pEnd.x - center.x);
    const double a1 = std::atan2(pStart.y - center.y, pStart.x - center.x);

    // Determine sweep direction: we want the shorter arc that goes from
    // pEnd to pStart in the direction consistent with the travel.
    double sweep = a1 - a0;
    // Normalize to the correct direction based on delta sign
    if (delta > 0.0) {
        // Outward offset: fillet should go CCW for CCW paths
        while (sweep < 0.0) sweep += 2.0 * std::numbers::pi;
        if (sweep > std::numbers::pi + 0.01) {
            sweep -= 2.0 * std::numbers::pi;
        }
    } else {
        while (sweep > 0.0) sweep -= 2.0 * std::numbers::pi;
        if (sweep < -(std::numbers::pi + 0.01)) {
            sweep += 2.0 * std::numbers::pi;
        }
    }

    return ArcSegment::makeArc(pEnd, pStart, center, radius, a0, sweep);
}

// ---------------------------------------------------------------------------
// Self-intersection detection on a segment chain
// ---------------------------------------------------------------------------

// Discretize an ArcSegment chain to a polyline for Clipper2 cleanup.
std::vector<Point2D> discretizeChain(const std::vector<ArcSegment>& segs,
                                     double tolerance) {
    std::vector<Point2D> pts;
    for (const auto& seg : segs) {
        if (seg.kind == ArcSegment::Line) {
            if (pts.empty() || pts.back().distanceTo(seg.p0) > 1e-7) {
                pts.push_back(seg.p0);
            }
            pts.push_back(seg.p1);
        } else {
            // Discretize arc
            const double absSweep = std::abs(seg.sweep);
            const int steps = std::max(4, static_cast<int>(
                std::ceil(absSweep / (2.0 * std::acos(1.0 - tolerance / std::max(seg.radius, 1e-6))))));
            for (int s = 0; s <= steps; ++s) {
                const double a = seg.startAngle + seg.sweep * static_cast<double>(s) / static_cast<double>(steps);
                Point2D pt(seg.center.x + seg.radius * std::cos(a),
                           seg.center.y + seg.radius * std::sin(a));
                if (pts.empty() || pts.back().distanceTo(pt) > 1e-7) {
                    pts.push_back(pt);
                }
            }
        }
    }
    return pts;
}

// Check if a polyline self-intersects (simple O(n^2) sweep).
bool hasSelfIntersection(const std::vector<Point2D>& pts, bool isClosed) {
    if (pts.size() < 4) return false;
    const size_t n = pts.size();
    for (size_t i = 0; i + 2 < n; ++i) {
        for (size_t j = i + 2; j + 1 < n; ++j) {
            // Skip closure endpoints only if the polyline is closed
            if (isClosed && i == 0 && j + 1 >= n - 1) continue;
            const Point2D& a = pts[i];
            const Point2D& b = pts[i + 1];
            const Point2D& c = pts[j];
            const Point2D& d = pts[j + 1];
            const double denom = (b.x - a.x) * (d.y - c.y) - (b.y - a.y) * (d.x - c.x);
            if (std::abs(denom) < 1e-12) continue;
            const double t = ((c.x - a.x) * (d.y - c.y) - (c.y - a.y) * (d.x - c.x)) / denom;
            const double u = ((c.x - a.x) * (b.y - a.y) - (c.y - a.y) * (b.x - a.x)) / denom;
            if (t > 1e-4 && t < 1.0 - 1e-4 && u > 1e-4 && u < 1.0 - 1e-4) {
                return true;
            }
        }
    }
    return false;
}

} // anonymous namespace

// ---------------------------------------------------------------------------
// ArcOffsetEngine public API
// ---------------------------------------------------------------------------

std::vector<ArcSegment> ArcOffsetEngine::offsetSegments(
    const std::vector<ArcSegment>& segments,
    double delta,
    bool isClosed,
    JoinType joinType,
    double miterLimit
) {
    if (segments.empty() || std::abs(delta) < 1e-9) return segments;

    // 1. Offset each segment individually
    std::vector<ArcSegment> offsetSegs;
    offsetSegs.reserve(segments.size());
    for (const auto& seg : segments) {
        if (seg.kind == ArcSegment::Line) {
            offsetSegs.push_back(offsetLine(seg, delta));
        } else {
            auto offSeg = offsetArc(seg, delta);
            // Skip collapsed arcs
            if (offSeg.kind == ArcSegment::Arc && offSeg.radius > 1e-9) {
                offsetSegs.push_back(offSeg);
            } else if (offSeg.kind == ArcSegment::Line &&
                       offSeg.p0.distanceTo(offSeg.p1) > 1e-9) {
                offsetSegs.push_back(offSeg);
            }
        }
    }

    if (offsetSegs.empty()) return {};

    // 2. Handle corners/joins between consecutive offset segments
    std::vector<ArcSegment> result;
    const size_t n = offsetSegs.size();
    const size_t joinCount = isClosed ? n : n - 1;

    for (size_t i = 0; i < n; ++i) {
        result.push_back(offsetSegs[i]);

        if (i < joinCount) {
            const size_t nextIdx = (i + 1) % n;
            const auto& curr = offsetSegs[i];
            const auto& next = offsetSegs[nextIdx];

            // Gap between end of current and start of next?
            const double gap = curr.p1.distanceTo(next.p0);
            if (gap < 1e-6) continue; // No gap: segments are already connected

            const Point2D t1 = endTangent(curr);
            const Point2D t2 = startTangent(next);
            const double dot = std::clamp(t1.x * t2.x + t1.y * t2.y, -1.0, 1.0);

            // Smooth transition between consecutive biarcs of the same curve:
            // Snap endpoints directly without inserting spurious lines or micro-fillets.
            if (gap < 0.1 && dot > 0.99) {
                offsetSegs[nextIdx].p0 = curr.p1;
                continue;
            }

            // Determine if this is a convex or concave corner
            const double cross = t1.x * t2.y - t1.y * t2.x;

            // For outward offset (delta > 0), convex corners need fillet
            // For inward offset (delta < 0), concave corners need fillet
            const bool needsFillet = (delta > 0.0) ? (cross > 1e-6) : (cross < -1e-6);

            if (needsFillet && joinType == JoinType::Round) {
                result.push_back(createFilletArc(curr, next, delta));
            } else if (needsFillet && joinType == JoinType::Square) {
                // Bevel: straight line from end to start
                result.push_back(ArcSegment::makeLine(curr.p1, next.p0));
            } else {
                // Miter/Sharp: extend lines to intersection
                const Point2D d1 = endTangent(curr);
                const Point2D d2 = startTangent(next);
                Point2D inter;
                if (lineLineIntersect(curr.p1, d1, next.p0,
                                      Point2D(-d2.x, -d2.y), inter)) {
                    const double spikeLen = inter.distanceTo(curr.p1);
                    const double limit = std::abs(delta) * (1.0 + miterLimit);
                    if (spikeLen <= limit) {
                        // Miter: snap/extend segments to intersection point directly
                        if (curr.kind == ArcSegment::Line) {
                            result.back().p1 = inter;
                        } else {
                            result.push_back(ArcSegment::makeLine(curr.p1, inter));
                        }
                        if (next.kind == ArcSegment::Line) {
                            offsetSegs[nextIdx].p0 = inter;
                        } else {
                            result.push_back(ArcSegment::makeLine(inter, next.p0));
                        }
                    } else {
                        // Miter limit exceeded: bevel
                        result.push_back(ArcSegment::makeLine(curr.p1, next.p0));
                    }
                } else {
                    result.push_back(ArcSegment::makeLine(curr.p1, next.p0));
                }
            }
        }
    }

    return result;
}

Polyline ArcOffsetEngine::toPolyline(
    const std::vector<ArcSegment>& segments,
    bool isClosed
) {
    Polyline result(isClosed);
    if (segments.empty()) return result;

    for (const auto& seg : segments) {
        if (seg.p0.distanceTo(seg.p1) < 1e-9) continue;

        if (seg.kind == ArcSegment::Line) {
            // Add start point if not already there
            if (result.empty() || result.nodes().back().point.distanceTo(seg.p0) > 1e-6) {
                result.addNode(Node2D(seg.p0, NodeType::Corner));
            } else {
                result.nodes().back().outgoingSpan = SegmentType::Line;
                result.nodes().back().bulge = 0.0;
            }
            // Add end point
            result.addNode(Node2D(seg.p1, NodeType::Corner));
        } else {
            // Native arc segment
            const double bulge = std::tan(seg.sweep * 0.25);
            if (result.empty() || result.nodes().back().point.distanceTo(seg.p0) > 1e-6) {
                result.addNode(Node2D(seg.p0, NodeType::Corner, SegmentType::Arc, bulge));
            } else {
                result.nodes().back().outgoingSpan = SegmentType::Arc;
                result.nodes().back().bulge = bulge;
            }
            // Add end point
            result.addNode(Node2D(seg.p1, NodeType::Corner));
        }
    }

    // For closed polylines, merge last and first node if they coincide
    if (isClosed && result.pointCount() > 2) {
        const auto& first = result.nodeAt(0);
        const auto& last = result.nodes().back();
        if (first.point.distanceTo(last.point) < 1e-6) {
            result.nodes().pop_back();
        }
    }

    return result;
}

Polyline ArcOffsetEngine::offsetPolyline(
    const Polyline& poly,
    double delta,
    JoinType joinType,
    double miterLimit,
    double biarcTolerance
) {
    if (poly.pointCount() < 2 || std::abs(delta) < 1e-9) return poly;

    // Normalization for closed paths: always operate in CCW order so that
    // delta > 0 is strictly outward and delta < 0 is strictly inward.
    const bool wasClockwise = poly.isClosed() && poly.isClockwise();
    Polyline workPoly = poly;
    if (wasClockwise) {
        workPoly.reverse();
    }

    // Step 1: Convert Bezier spans to line/arc segments
    auto segments = BiarcConverter::convertPolyline(workPoly, biarcTolerance);
    if (segments.empty()) return poly;

    // Step 2: Analytic offset of each segment
    auto offsetSegs = offsetSegments(segments, delta, workPoly.isClosed(),
                                     joinType, miterLimit);
    if (offsetSegs.empty()) return Polyline(workPoly.isClosed());

    // Step 3: Check for self-intersections (Clipper2 safety net)
    auto pts = discretizeChain(offsetSegs, biarcTolerance);
    Polyline outPoly(workPoly.isClosed());

    if (hasSelfIntersection(pts, workPoly.isClosed())) {
        // Fallback: use Clipper2 to clean up, then refit arcs
        if (workPoly.isClosed()) {
            Clipper2Lib::PathD path;
            path.reserve(pts.size());
            for (const auto& pt : pts) {
                path.emplace_back(pt.x, pt.y);
            }
            // Union with NonZero trims off internal self-intersecting loops (fish-tails)
            Clipper2Lib::PathsD solution = Clipper2Lib::Union(
                {path}, {}, Clipper2Lib::FillRule::NonZero);
            if (solution.empty()) return Polyline(true);

            // Select the outer loop (largest absolute area)
            size_t bestIdx = 0;
            double maxArea = 0.0;
            for (size_t k = 0; k < solution.size(); ++k) {
                const double a = std::abs(Clipper2Lib::Area(solution[k]));
                if (a > maxArea) {
                    maxArea = a;
                    bestIdx = k;
                }
            }

            // Take the cleaned path and refit arcs
            std::vector<Point2D> cleanPts;
            cleanPts.reserve(solution[bestIdx].size());
            for (const auto& pt : solution[bestIdx]) {
                cleanPts.emplace_back(pt.x, pt.y);
            }
            outPoly = ArcFitter::fitArcs(cleanPts, true, biarcTolerance);
        } else {
            // Open polyline: remove loops manually
            for (size_t pass = 0; pass < 8; ++pass) {
                if (pts.size() < 4) break;
                bool removed = false;
                for (size_t i = 0; i + 2 < pts.size(); ++i) {
                    for (size_t j = i + 2; j + 1 < pts.size(); ++j) {
                        const Point2D& a = pts[i];
                        const Point2D& b = pts[i + 1];
                        const Point2D& c = pts[j];
                        const Point2D& d = pts[j + 1];
                        const double denom = (b.x - a.x) * (d.y - c.y) -
                                             (b.y - a.y) * (d.x - c.x);
                        if (std::abs(denom) < 1e-12) continue;
                        const double t = ((c.x - a.x) * (d.y - c.y) -
                                          (c.y - a.y) * (d.x - c.x)) / denom;
                        const double u = ((c.x - a.x) * (b.y - a.y) -
                                          (c.y - a.y) * (b.x - a.x)) / denom;
                        if (t > 1e-4 && t < 1.0 - 1e-4 && u > 1e-4 && u < 1.0 - 1e-4) {
                            Point2D inter(a.x + t * (b.x - a.x), a.y + t * (b.y - a.y));
                            std::vector<Point2D> clean;
                            clean.insert(clean.end(), pts.begin(), pts.begin() + i + 1);
                            clean.push_back(inter);
                            clean.insert(clean.end(), pts.begin() + j + 1, pts.end());
                            pts = std::move(clean);
                            removed = true;
                            break;
                        }
                    }
                    if (removed) break;
                }
                if (!removed) break;
            }
            outPoly = ArcFitter::fitArcs(pts, false, biarcTolerance);
        }
    } else {
        // Step 4: Convert clean result to Polyline
        outPoly = toPolyline(offsetSegs, workPoly.isClosed());
    }

    if (wasClockwise && !outPoly.isClockwise()) {
        outPoly.reverse();
    }
    return outPoly;
}

} // namespace degmill::geometry
