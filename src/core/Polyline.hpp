// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "Types.hpp"
#include "Vector2D.hpp"
#include <vector>
#include <cmath>
#include <numbers>
#include <algorithm>
#include <array>

namespace degmill::core {

struct VectorBridge {
    Point2D position{0.0, 0.0};  // Center point on vector contour
    double  length{10.0};        // mm (along contour)
    double  thickness{1.5};      // mm (height above cut bottom)
    bool    is3D{true};          // 3D triangular ramp vs 2D rectangular tab
};

class Polyline {
public:
    Polyline() = default;
    explicit Polyline(bool isClosed) : m_isClosed(isClosed) {}
    explicit Polyline(const std::vector<Point2D>& points, bool isClosed = false)
        : m_isClosed(isClosed) {
        for (const auto& pt : points) {
            m_nodes.emplace_back(pt);
        }
    }

    void addPoint(const Point2D& pt) {
        m_nodes.emplace_back(pt);
    }

    void addPoint(double x, double y) {
        m_nodes.emplace_back(Point2D(x, y));
    }

    void addNode(const Node2D& node) {
        m_nodes.push_back(node);
    }

    void clear() {
        m_nodes.clear();
        m_isClosed = false;
        m_bridges.clear();
    }

    [[nodiscard]] size_t pointCount() const noexcept { return m_nodes.size(); }
    [[nodiscard]] bool empty() const noexcept { return m_nodes.empty(); }
    [[nodiscard]] bool isClosed() const noexcept { return m_isClosed; }
    void setClosed(bool closed) noexcept { m_isClosed = closed; }

    void setStartNode(size_t index) {
        if (m_nodes.empty() || index >= m_nodes.size()) return;
        if (m_isClosed) {
            std::rotate(m_nodes.begin(), m_nodes.begin() + index, m_nodes.end());
        } else {
            if (index == m_nodes.size() - 1) {
                std::reverse(m_nodes.begin(), m_nodes.end());
                for (auto& node : m_nodes) {
                    std::swap(node.handleIn, node.handleOut);
                    std::swap(node.hasHandleIn, node.hasHandleOut);
                }
            } else if (index > 0) {
                std::rotate(m_nodes.begin(), m_nodes.begin() + index, m_nodes.end());
            }
        }
    }

    [[nodiscard]] bool isCircle(Point2D& outCenter, double& outRadius, double tolerance = 0.05) const {
        if (!m_isClosed || m_nodes.size() < 2) return false;
        const auto bbox = boundingBox();
        if (!bbox.isValid) return false;
        const double w = bbox.width();
        const double h = bbox.height();
        const double tol = std::max(1e-4, tolerance);
        if (w < 1e-4 || std::abs(w - h) > tol) return false;
        const Point2D c = bbox.center();
        const double r = (w + h) * 0.25;
        for (const auto& node : m_nodes) {
            if (std::abs(node.point.distanceTo(c) - r) > tol) {
                return false;
            }
        }
        outCenter = c;
        outRadius = r;
        return true;
    }

    [[nodiscard]] bool isCircle(double tolerance = 0.05) const {
        Point2D c;
        double r = 0.0;
        return isCircle(c, r, tolerance);
    }

    [[nodiscard]] const std::vector<Node2D>& nodes() const noexcept { return m_nodes; }
    [[nodiscard]] std::vector<Node2D>& nodes() noexcept { return m_nodes; }

    [[nodiscard]] const Node2D& nodeAt(size_t index) const { return m_nodes.at(index); }
    [[nodiscard]] Node2D& nodeAt(size_t index) { return m_nodes.at(index); }

    [[nodiscard]] Point2D pointAt(size_t index) const { return m_nodes.at(index).point; }

    [[nodiscard]] std::vector<Point2D> points() const {
        std::vector<Point2D> pts;
        pts.reserve(m_nodes.size());
        for (const auto& node : m_nodes) {
            pts.push_back(node.point);
        }
        return pts;
    }

    void translate(double dx, double dy) noexcept {
        for (auto& node : m_nodes) {
            node.point.x += dx;
            node.point.y += dy;
            if (node.hasHandleIn)  { node.handleIn.x += dx;  node.handleIn.y += dy; }
            if (node.hasHandleOut) { node.handleOut.x += dx; node.handleOut.y += dy; }
        }
        for (auto& bridge : m_bridges) {
            bridge.position.x += dx;
            bridge.position.y += dy;
        }
    }

    [[nodiscard]] Polyline translated(double dx, double dy) const {
        Polyline copy = *this;
        copy.translate(dx, dy);
        return copy;
    }

    // -----------------------------------------------------------------------
    // Bulge & Arc Analytic Mathematics
    // -----------------------------------------------------------------------

    /// Convert an arc defined by start point p1, end point p2 and bulge factor into
    /// center, radius, startAngle and signed sweep angle (radians).
    /// Returns false if endpoints coincide or bulge is near zero (straight line).
    static bool arcFromBulge(
        const Point2D& p1,
        const Point2D& p2,
        double bulge,
        Point2D& outCenter,
        double& outRadius,
        double& outStartAngle,
        double& outSweep
    ) noexcept {
        if (std::abs(bulge) < 1e-9) return false;
        const double chordLen = p1.distanceTo(p2);
        if (chordLen < 1e-9) return false;

        const double sweep = 4.0 * std::atan(bulge);
        const double absB = std::abs(bulge);
        const double radius = chordLen * (1.0 + bulge * bulge) / (4.0 * absB);

        const Point2D mid = (p1 + p2) * 0.5;
        const double dx = p2.x - p1.x;
        const double dy = p2.y - p1.y;
        const Point2D leftNorm(-dy / chordLen, dx / chordLen);
        const double distToCenter = chordLen * (1.0 - bulge * bulge) / (4.0 * bulge);
        const Point2D center = mid + leftNorm * distToCenter;

        const double startAngle = std::atan2(p1.y - center.y, p1.x - center.x);

        outCenter = center;
        outRadius = radius;
        outStartAngle = startAngle;
        outSweep = sweep;
        return true;
    }

    /// Calculate bulge factor from arc geometry (start point, end point, center, and CCW flag).
    static double bulgeFromArc(
        const Point2D& p1,
        const Point2D& p2,
        const Point2D& center,
        bool ccw
    ) noexcept {
        const double a1 = std::atan2(p1.y - center.y, p1.x - center.x);
        const double a2 = std::atan2(p2.y - center.y, p2.x - center.x);
        double sweep = a2 - a1;
        if (ccw) {
            while (sweep <= 0.0) sweep += 2.0 * std::numbers::pi;
        } else {
            while (sweep >= 0.0) sweep -= 2.0 * std::numbers::pi;
        }
        return std::tan(sweep * 0.25);
    }

    /// Test if an angle (radians) lies within the arc's angular span.
    static bool isAngleInSweep(double angle, double startAngle, double sweep) noexcept {
        auto norm = [](double a) {
            while (a < 0.0) a += 2.0 * std::numbers::pi;
            while (a >= 2.0 * std::numbers::pi) a -= 2.0 * std::numbers::pi;
            return a;
        };
        const double na = norm(angle);
        const double ns = norm(startAngle);
        if (sweep > 0.0) {
            double diff = na - ns;
            if (diff < 0.0) diff += 2.0 * std::numbers::pi;
            return diff <= sweep + 1e-9;
        } else {
            double diff = ns - na;
            if (diff < 0.0) diff += 2.0 * std::numbers::pi;
            return diff <= (-sweep) + 1e-9;
        }
    }

    /// Exact bounding box for an arc span defined by endpoints and bulge.
    static BoundingBox2D arcBoundingBox(
        const Point2D& p1,
        const Point2D& p2,
        double bulge
    ) noexcept {
        BoundingBox2D bbox;
        bbox.expandToInclude(p1);
        bbox.expandToInclude(p2);

        Point2D center;
        double radius = 0.0, startAngle = 0.0, sweep = 0.0;
        if (!arcFromBulge(p1, p2, bulge, center, radius, startAngle, sweep)) {
            return bbox;
        }

        constexpr std::array<double, 4> extrema{0.0, 0.5 * std::numbers::pi, std::numbers::pi, 1.5 * std::numbers::pi};
        for (double phi : extrema) {
            if (isAngleInSweep(phi, startAngle, sweep)) {
                bbox.expandToInclude(Point2D(center.x + radius * std::cos(phi), center.y + radius * std::sin(phi)));
            }
        }
        return bbox;
    }

    /// Evaluate point on arc at parameter t in [0, 1].
    static Point2D pointOnArcAt(
        const Point2D& p1,
        const Point2D& p2,
        double bulge,
        double t
    ) noexcept {
        Point2D center;
        double radius = 0.0, startAngle = 0.0, sweep = 0.0;
        if (!arcFromBulge(p1, p2, bulge, center, radius, startAngle, sweep)) {
            return p1 + (p2 - p1) * t;
        }
        const double a = startAngle + t * sweep;
        return Point2D(center.x + radius * std::cos(a), center.y + radius * std::sin(a));
    }

    struct CubicBezierSegment {
        Point2D p0;
        Point2D p1;
        Point2D p2;
        Point2D p3;
    };

    /// Decompose an arc defined by endpoints and bulge into cubic Bezier segments (max sweep <= pi/2 per segment).
    static std::vector<CubicBezierSegment> arcToBeziers(
        const Point2D& p1,
        const Point2D& p2,
        double bulge,
        double maxSweepPerSubdiv = std::numbers::pi * 0.5
    ) {
        std::vector<CubicBezierSegment> segments;
        if (std::abs(bulge) < 1e-9 || p1.distanceTo(p2) < 1e-9) {
            return segments;
        }

        Point2D center;
        double radius = 0.0, startAngle = 0.0, sweep = 0.0;
        if (!arcFromBulge(p1, p2, bulge, center, radius, startAngle, sweep)) {
            return segments;
        }

        const double absSweep = std::abs(sweep);
        const size_t numDivs = std::max<size_t>(1, static_cast<size_t>(std::ceil(absSweep / maxSweepPerSubdiv)));
        const double subSweep = sweep / static_cast<double>(numDivs);
        const double subBulge = std::tan(subSweep * 0.25);
        const double alpha = (4.0 / 3.0) * subBulge;

        Point2D currPt = p1;
        double currAngle = startAngle;

        for (size_t i = 0; i < numDivs; ++i) {
            const double nextAngle = (i == numDivs - 1) ? (startAngle + sweep) : (currAngle + subSweep);
            const Point2D nextPt = (i == numDivs - 1) ? p2 : Point2D(center.x + radius * std::cos(nextAngle), center.y + radius * std::sin(nextAngle));

            const Point2D tan1(-std::sin(currAngle) * radius, std::cos(currAngle) * radius);
            const Point2D tan2(-std::sin(nextAngle) * radius, std::cos(nextAngle) * radius);

            CubicBezierSegment seg;
            seg.p0 = currPt;
            seg.p1 = currPt + tan1 * alpha;
            seg.p2 = nextPt - tan2 * alpha;
            seg.p3 = nextPt;

            segments.push_back(seg);

            currPt = nextPt;
            currAngle = nextAngle;
        }

        return segments;
    }

    /// Calculate bulge factor for an arc passing through p1, pThru, and p2.
    static double bulgeFrom3Points(
        const Point2D& p1,
        const Point2D& pThru,
        const Point2D& p2
    ) noexcept {
        const double d = 2.0 * (p1.x * (pThru.y - p2.y) + pThru.x * (p2.y - p1.y) + p2.x * (p1.y - pThru.y));
        if (std::abs(d) < 1e-12) {
            return 0.0;
        }

        const double p1Sq = p1.x * p1.x + p1.y * p1.y;
        const double ptSq = pThru.x * pThru.x + pThru.y * pThru.y;
        const double p2Sq = p2.x * p2.x + p2.y * p2.y;

        const double cx = (p1Sq * (pThru.y - p2.y) + ptSq * (p2.y - p1.y) + p2Sq * (p1.y - pThru.y)) / d;
        const double cy = (p1Sq * (p2.x - pThru.x) + ptSq * (p1.x - p2.x) + p2Sq * (pThru.x - p1.x)) / d;
        const Point2D center(cx, cy);

        const double cross = (pThru.x - p1.x) * (p2.y - p1.y) - (pThru.y - p1.y) * (p2.x - p1.x);
        const bool ccw = (cross > 0.0);

        return bulgeFromArc(p1, p2, center, ccw);
    }

    /// Unit tangent vector departing from the first node (node 0) along the polyline.
    [[nodiscard]] Point2D startTangent() const noexcept {
        if (m_nodes.size() < 2) return Point2D(1.0, 0.0);
        const auto& n0 = m_nodes[0];
        const auto& n1 = m_nodes[1];

        // 1. Arc segment
        if (n0.outgoingSpan == SegmentType::Arc && std::abs(n0.bulge) > 1e-9) {
            Point2D center;
            double radius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (arcFromBulge(n0.point, n1.point, n0.bulge, center, radius, startAngle, sweep)) {
                const double sign = (sweep < 0.0) ? -1.0 : 1.0;
                return Point2D(-sign * std::sin(startAngle), sign * std::cos(startAngle));
            }
        }

        // 2. Cubic Bezier segment
        if (n0.hasHandleOut) {
            const double dx = n0.handleOut.x - n0.point.x;
            const double dy = n0.handleOut.y - n0.point.y;
            const double len = std::hypot(dx, dy);
            if (len > 1e-9) return Point2D(dx / len, dy / len);
        }
        if (n1.hasHandleIn) {
            const double dx = n1.handleIn.x - n0.point.x;
            const double dy = n1.handleIn.y - n0.point.y;
            const double len = std::hypot(dx, dy);
            if (len > 1e-9) return Point2D(dx / len, dy / len);
        }

        // 3. Straight line segment
        const double dx = n1.point.x - n0.point.x;
        const double dy = n1.point.y - n0.point.y;
        const double len = std::hypot(dx, dy);
        return (len > 1e-9) ? Point2D(dx / len, dy / len) : Point2D(1.0, 0.0);
    }

    /// Unit tangent vector arriving at the last node (node N-1) along the polyline.
    [[nodiscard]] Point2D endTangent() const noexcept {
        const size_t n = m_nodes.size();
        if (n < 2) return Point2D(1.0, 0.0);
        const auto& prev = m_nodes[n - 2];
        const auto& last = m_nodes[n - 1];

        // 1. Arc segment
        if (prev.outgoingSpan == SegmentType::Arc && std::abs(prev.bulge) > 1e-9) {
            Point2D center;
            double radius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (arcFromBulge(prev.point, last.point, prev.bulge, center, radius, startAngle, sweep)) {
                const double endAngle = startAngle + sweep;
                const double sign = (sweep < 0.0) ? -1.0 : 1.0;
                return Point2D(-sign * std::sin(endAngle), sign * std::cos(endAngle));
            }
        }

        // 2. Cubic Bezier segment
        if (last.hasHandleIn) {
            const double dx = last.point.x - last.handleIn.x;
            const double dy = last.point.y - last.handleIn.y;
            const double len = std::hypot(dx, dy);
            if (len > 1e-9) return Point2D(dx / len, dy / len);
        }
        if (prev.hasHandleOut) {
            const double dx = last.point.x - prev.handleOut.x;
            const double dy = last.point.y - prev.handleOut.y;
            const double len = std::hypot(dx, dy);
            if (len > 1e-9) return Point2D(dx / len, dy / len);
        }

        // 3. Straight line segment
        const double dx = last.point.x - prev.point.x;
        const double dy = last.point.y - prev.point.y;
        const double len = std::hypot(dx, dy);
        return (len > 1e-9) ? Point2D(dx / len, dy / len) : Point2D(1.0, 0.0);
    }

    /// Close an open polyline with a C1 smooth cubic Bezier transition between last and first node.
    void closeWithSmoothCurve() {
        if (m_isClosed || m_nodes.size() < 2) return;
        const size_t n = m_nodes.size();
        auto& firstNode = m_nodes[0];
        auto& lastNode = m_nodes[n - 1];

        const double d = firstNode.point.distanceTo(lastNode.point);
        if (d > 1e-4) {
            const Point2D dirLast = endTangent();
            const Point2D dirFirst = startTangent();

            lastNode.type = NodeType::Smooth;
            lastNode.outgoingSpan = SegmentType::Bezier;
            lastNode.handleOut = Point2D(lastNode.point.x + dirLast.x * (d / 3.0), lastNode.point.y + dirLast.y * (d / 3.0));
            lastNode.hasHandleOut = true;

            firstNode.type = NodeType::Smooth;
            firstNode.handleIn = Point2D(firstNode.point.x - dirFirst.x * (d / 3.0), firstNode.point.y - dirFirst.y * (d / 3.0));
            firstNode.hasHandleIn = true;
        }
        setClosed(true);
    }

    /// Join two open polylines with a C1 smooth cubic Bezier transition between closest endpoints.
    static Polyline joinWithSmoothCurve(Polyline polyA, Polyline polyB) {
        if (polyA.empty()) return polyB;
        if (polyB.empty()) return polyA;
        if (polyA.isClosed() || polyB.isClosed()) return polyA;

        const auto pA_start = polyA.pointAt(0);
        const auto pA_end   = polyA.pointAt(polyA.pointCount() - 1);
        const auto pB_start = polyB.pointAt(0);
        const auto pB_end   = polyB.pointAt(polyB.pointCount() - 1);

        const double d_end_start   = pA_end.distanceTo(pB_start);
        const double d_end_end     = pA_end.distanceTo(pB_end);
        const double d_start_start = pA_start.distanceTo(pB_start);
        const double d_start_end   = pA_start.distanceTo(pB_end);

        const double minDist = std::min({d_end_start, d_end_end, d_start_start, d_start_end});

        if (minDist == d_end_end) {
            polyB.reverse();
        } else if (minDist == d_start_start) {
            polyA.reverse();
        } else if (minDist == d_start_end) {
            std::swap(polyA, polyB);
        }

        const size_t nA = polyA.pointCount();
        auto& nodeA_end = polyA.nodeAt(nA - 1);
        auto& nodeB_start = polyB.nodeAt(0);
        const double d = nodeA_end.point.distanceTo(nodeB_start.point);

        if (d > 1e-4) {
            const Point2D dirA = polyA.endTangent();
            const Point2D dirB = polyB.startTangent();

            nodeA_end.type = NodeType::Smooth;
            nodeA_end.outgoingSpan = SegmentType::Bezier;
            nodeA_end.handleOut = Point2D(nodeA_end.point.x + dirA.x * (d / 3.0), nodeA_end.point.y + dirA.y * (d / 3.0));
            nodeA_end.hasHandleOut = true;

            nodeB_start.type = NodeType::Smooth;
            nodeB_start.handleIn = Point2D(nodeB_start.point.x - dirB.x * (d / 3.0), nodeB_start.point.y - dirB.y * (d / 3.0));
            nodeB_start.hasHandleIn = true;

            for (size_t i = 0; i < polyB.pointCount(); ++i) {
                polyA.addNode(polyB.nodeAt(i));
            }
        } else {
            nodeA_end.outgoingSpan = nodeB_start.outgoingSpan;
            nodeA_end.bulge = nodeB_start.bulge;
            nodeA_end.handleOut = nodeB_start.handleOut;
            nodeA_end.hasHandleOut = nodeB_start.hasHandleOut;
            for (size_t i = 1; i < polyB.pointCount(); ++i) {
                polyA.addNode(polyB.nodeAt(i));
            }
        }

        return polyA;
    }

    [[nodiscard]] bool hasCurves() const noexcept {
        const size_t n = m_nodes.size();
        if (n < 2) return false;
        const size_t segmentCount = m_isClosed ? n : n - 1;
        for (size_t i = 0; i < segmentCount; ++i) {
            const auto& nA = m_nodes[i];
            const auto& nB = m_nodes[(i + 1) % n];
            if (nA.hasHandleOut || nB.hasHandleIn ||
                nA.outgoingSpan == SegmentType::Arc ||
                std::abs(nA.bulge) > 1e-6) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] BoundingBox2D boundingBox() const {
        BoundingBox2D bbox;
        const size_t n = m_nodes.size();
        if (n == 0) return bbox;

        for (const auto& node : m_nodes) {
            bbox.expandToInclude(node.point);
        }

        const size_t segmentCount = m_isClosed ? n : (n > 0 ? n - 1 : 0);
        for (size_t i = 0; i < segmentCount; ++i) {
            const auto& nA = m_nodes[i];
            const auto& nB = m_nodes[(i + 1) % n];

            if (nA.outgoingSpan == SegmentType::Arc || std::abs(nA.bulge) > 1e-6) {
                bbox.expandToInclude(arcBoundingBox(nA.point, nB.point, nA.bulge));
            } else if (nA.hasHandleOut || nB.hasHandleIn) {
                const Point2D p0 = nA.point;
                const Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
                const Point2D p2 = nB.hasHandleIn  ? nB.handleIn  : nB.point;
                const Point2D p3 = nB.point;

                auto solveExtrema = [&](double v0, double v1, double v2, double v3) {
                    const double a = 3.0 * (-v0 + 3.0 * v1 - 3.0 * v2 + v3);
                    const double b = 6.0 * (v0 - 2.0 * v1 + v2);
                    const double c = 3.0 * (v1 - v0);

                    auto evalAt = [&](double t) {
                        if (t > 0.0 && t < 1.0) {
                            const double u = 1.0 - t;
                            const double px = u*u*u*p0.x + 3.0*u*u*t*p1.x + 3.0*u*t*t*p2.x + t*t*t*p3.x;
                            const double py = u*u*u*p0.y + 3.0*u*u*t*p1.y + 3.0*u*t*t*p2.y + t*t*t*p3.y;
                            bbox.expandToInclude(Point2D(px, py));
                        }
                    };

                    if (std::abs(a) < 1e-9) {
                        if (std::abs(b) > 1e-9) {
                            evalAt(-c / b);
                        }
                    } else {
                        const double disc = b * b - 4.0 * a * c;
                        if (disc >= 0.0) {
                            const double s = std::sqrt(disc);
                            evalAt((-b + s) / (2.0 * a));
                            evalAt((-b - s) / (2.0 * a));
                        }
                    }
                };

                solveExtrema(p0.x, p1.x, p2.x, p3.x);
                solveExtrema(p0.y, p1.y, p2.y, p3.y);
            }
        }
        return bbox;
    }

    [[nodiscard]] double distanceToPoint(const Point2D& pt) const {
        const size_t n = m_nodes.size();
        if (n == 0) return 1e9;
        if (n == 1) return m_nodes[0].point.distanceTo(pt);

        double minDist = 1e9;
        const size_t segmentCount = m_isClosed ? n : (n - 1);

        for (size_t i = 0; i < segmentCount; ++i) {
            const auto& nA = m_nodes[i];
            const auto& nB = m_nodes[(i + 1) % n];

            if (nA.outgoingSpan == SegmentType::Arc || std::abs(nA.bulge) > 1e-6) {
                Point2D center;
                double radius = 0.0, startAngle = 0.0, sweep = 0.0;
                if (arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
                    const double dCenter = pt.distanceTo(center);
                    const double angleToPt = std::atan2(pt.y - center.y, pt.x - center.x);
                    double segDist = 0.0;
                    if (isAngleInSweep(angleToPt, startAngle, sweep)) {
                        segDist = std::abs(dCenter - radius);
                    } else {
                        segDist = std::min(pt.distanceTo(nA.point), pt.distanceTo(nB.point));
                    }
                    if (segDist < minDist) minDist = segDist;
                }
            } else if (nA.hasHandleOut || nB.hasHandleIn) {
                const Point2D p0 = nA.point;
                const Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
                const Point2D p2 = nB.hasHandleIn  ? nB.handleIn  : nB.point;
                const Point2D p3 = nB.point;

                constexpr int kSteps = 16;
                Point2D prevPt = p0;
                for (int s = 1; s <= kSteps; ++s) {
                    const double t = static_cast<double>(s) / static_cast<double>(kSteps);
                    const double u = 1.0 - t;
                    const Point2D currPt(
                        u*u*u*p0.x + 3.0*u*u*t*p1.x + 3.0*u*t*t*p2.x + t*t*t*p3.x,
                        u*u*u*p0.y + 3.0*u*u*t*p1.y + 3.0*u*t*t*p2.y + t*t*t*p3.y
                    );

                    const double vx = currPt.x - prevPt.x;
                    const double vy = currPt.y - prevPt.y;
                    const double wx = pt.x - prevPt.x;
                    const double wy = pt.y - prevPt.y;
                    const double c1 = wx * vx + wy * vy;
                    const double c2 = vx * vx + vy * vy;
                    double segDist = 0.0;
                    if (c2 < 1e-9 || c1 <= 0.0) {
                        segDist = pt.distanceTo(prevPt);
                    } else if (c1 >= c2) {
                        segDist = pt.distanceTo(currPt);
                    } else {
                        const double param = c1 / c2;
                        const Point2D proj(prevPt.x + param * vx, prevPt.y + param * vy);
                        segDist = pt.distanceTo(proj);
                    }
                    if (segDist < minDist) minDist = segDist;
                    prevPt = currPt;
                }
            } else {
                const Point2D& p0 = nA.point;
                const Point2D& p1 = nB.point;
                const double vx = p1.x - p0.x;
                const double vy = p1.y - p0.y;
                const double wx = pt.x - p0.x;
                const double wy = pt.y - p0.y;
                const double c1 = wx * vx + wy * vy;
                const double c2 = vx * vx + vy * vy;
                double segDist = 0.0;
                if (c2 < 1e-9 || c1 <= 0.0) {
                    segDist = pt.distanceTo(p0);
                } else if (c1 >= c2) {
                    segDist = pt.distanceTo(p1);
                } else {
                    const double param = c1 / c2;
                    const Point2D proj(p0.x + param * vx, p0.y + param * vy);
                    segDist = pt.distanceTo(proj);
                }
                if (segDist < minDist) minDist = segDist;
            }
        }
        return minDist;
    }

    [[nodiscard]] double totalLength() const {
        if (m_nodes.size() < 2) return 0.0;
        double len = 0.0;
        const size_t n = m_nodes.size();
        const size_t segmentCount = m_isClosed ? n : n - 1;
        for (size_t i = 0; i < segmentCount; ++i) {
            const auto& nA = m_nodes[i];
            const auto& nB = m_nodes[(i + 1) % n];
            if (nA.outgoingSpan == SegmentType::Arc || std::abs(nA.bulge) > 1e-6) {
                Point2D center;
                double radius = 0.0, startAngle = 0.0, sweep = 0.0;
                if (arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
                    len += radius * std::abs(sweep);
                    continue;
                }
            } else if (nA.hasHandleOut || nB.hasHandleIn) {
                const Point2D p0 = nA.point;
                const Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
                const Point2D p2 = nB.hasHandleIn ? nB.handleIn : nB.point;
                const Point2D p3 = nB.point;
                double bezLen = 0.0;
                Point2D prev = p0;
                constexpr int SAMPLES = 32;
                for (int s = 1; s <= SAMPLES; ++s) {
                    const double t = static_cast<double>(s) / static_cast<double>(SAMPLES);
                    const double u = 1.0 - t;
                    const Point2D curr = p0 * (u * u * u) + p1 * (3.0 * u * u * t) + p2 * (3.0 * u * t * t) + p3 * (t * t * t);
                    bezLen += prev.distanceTo(curr);
                    prev = curr;
                }
                len += bezLen;
                continue;
            }
            len += nA.point.distanceTo(nB.point);
        }
        return len;
    }

    [[nodiscard]] double signedArea() const {
        if (m_nodes.size() < 2 || !m_isClosed) return 0.0;
        double area = 0.0;
        const size_t n = m_nodes.size();
        for (size_t i = 0; i < n; ++i) {
            const size_t j = (i + 1) % n;
            const auto& nA = m_nodes[i];
            const auto& nB = m_nodes[j];
            area += (nA.point.x * nB.point.y) - (nB.point.x * nA.point.y);
            if (nA.outgoingSpan == SegmentType::Arc || std::abs(nA.bulge) > 1e-6) {
                Point2D center;
                double radius = 0.0, startAngle = 0.0, sweep = 0.0;
                if (arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
                    const double segArea = 0.5 * radius * radius * (sweep - std::sin(sweep));
                    area += 2.0 * segArea;
                }
            }
        }
        return area * 0.5;
    }

    [[nodiscard]] double area() const {
        return std::abs(signedArea());
    }

    [[nodiscard]] bool isClockwise() const {
        return signedArea() < 0.0;
    }

    void reverse() {
        if (m_nodes.size() < 2) return;
        const size_t n = m_nodes.size();
        if (!m_isClosed) {
            std::vector<double> oldBulges(n, 0.0);
            std::vector<SegmentType> oldSpans(n, SegmentType::Line);
            for (size_t i = 0; i < n; ++i) {
                oldBulges[i] = m_nodes[i].bulge;
                oldSpans[i] = m_nodes[i].outgoingSpan;
            }
            std::reverse(m_nodes.begin(), m_nodes.end());
            for (size_t i = 0; i < n; ++i) {
                std::swap(m_nodes[i].handleIn, m_nodes[i].handleOut);
                std::swap(m_nodes[i].hasHandleIn, m_nodes[i].hasHandleOut);
                if (i + 1 < n) {
                    const size_t oldIdx = n - 2 - i;
                    m_nodes[i].bulge = -oldBulges[oldIdx];
                    m_nodes[i].outgoingSpan = oldSpans[oldIdx];
                } else {
                    m_nodes[i].bulge = 0.0;
                    m_nodes[i].outgoingSpan = SegmentType::Line;
                }
            }
        } else {
            std::vector<double> oldBulges(n, 0.0);
            std::vector<SegmentType> oldSpans(n, SegmentType::Line);
            for (size_t i = 0; i < n; ++i) {
                oldBulges[i] = m_nodes[i].bulge;
                oldSpans[i] = m_nodes[i].outgoingSpan;
            }
            std::reverse(m_nodes.begin(), m_nodes.end());
            for (size_t i = 0; i < n; ++i) {
                std::swap(m_nodes[i].handleIn, m_nodes[i].handleOut);
                std::swap(m_nodes[i].hasHandleIn, m_nodes[i].hasHandleOut);
                const size_t oldOrigin = (n + n - 2 - i) % n;
                m_nodes[i].bulge = -oldBulges[oldOrigin];
                m_nodes[i].outgoingSpan = oldSpans[oldOrigin];
            }
        }
    }

    [[nodiscard]] bool containsPoint(const Point2D& pt) const {
        if (m_nodes.size() < 3 || !m_isClosed) return false;
        bool inside = false;
        const size_t n = m_nodes.size();
        for (size_t i = 0, j = n - 1; i < n; j = i++) {
            const auto& pi = m_nodes[i].point;
            const auto& pj = m_nodes[j].point;
            if (((pi.y > pt.y) != (pj.y > pt.y)) &&
                (pt.x < (pj.x - pi.x) * (pt.y - pi.y) / (pj.y - pi.y + 1e-12) + pi.x)) {
                inside = !inside;
            }
        }
        return inside;
    }

    // Factory functions for standard geometric primitives
    static Polyline createRectangle(const Point2D& origin, double width, double height) {
        Polyline poly(true);
        poly.addPoint(origin.x, origin.y);
        poly.addPoint(origin.x + width, origin.y);
        poly.addPoint(origin.x + width, origin.y + height);
        poly.addPoint(origin.x, origin.y + height);
        return poly;
    }

    static Polyline createCircle(const Point2D& center, double radius, size_t /*segments*/ = 4) {
        Polyline poly(true);
        constexpr double kBulge = 0.41421356237309503; // tan((pi/2)/4)

        // 4 nodes at cardinal positions with native arc spans (bulge) - standard CAD model
        poly.addNode(Node2D(Point2D(center.x + radius, center.y), NodeType::Corner, SegmentType::Arc, kBulge));
        poly.addNode(Node2D(Point2D(center.x, center.y + radius), NodeType::Corner, SegmentType::Arc, kBulge));
        poly.addNode(Node2D(Point2D(center.x - radius, center.y), NodeType::Corner, SegmentType::Arc, kBulge));
        poly.addNode(Node2D(Point2D(center.x, center.y - radius), NodeType::Corner, SegmentType::Arc, kBulge));

        return poly;
    }

    static Polyline createArc(const Point2D& center, double radius, double startAngleRad, double endAngleRad, bool clockwise = false) {
        Polyline poly(false);
        double totalAngle = endAngleRad - startAngleRad;
        if (clockwise) {
            while (totalAngle > 0.0) totalAngle -= 2.0 * std::numbers::pi;
            while (totalAngle <= -2.0 * std::numbers::pi) totalAngle += 2.0 * std::numbers::pi;
        } else {
            while (totalAngle < 0.0) totalAngle += 2.0 * std::numbers::pi;
            while (totalAngle >= 2.0 * std::numbers::pi) totalAngle -= 2.0 * std::numbers::pi;
        }

        if (std::abs(totalAngle) < 1e-9) return poly;

        const size_t numSegments = (std::abs(totalAngle) <= std::numbers::pi) ? 1 : 2;
        const double segAngle = totalAngle / static_cast<double>(numSegments);
        const double bulge = std::tan(segAngle * 0.25);

        for (size_t i = 0; i <= numSegments; ++i) {
            const double a = startAngleRad + static_cast<double>(i) * segAngle;
            const Point2D pt(center.x + radius * std::cos(a), center.y + radius * std::sin(a));
            Node2D node(pt, NodeType::Corner);
            if (i < numSegments) {
                node.outgoingSpan = SegmentType::Arc;
                node.bulge = bulge;
            }
            poly.addNode(node);
        }
        return poly;
    }

    static Polyline createArc3Points(const Point2D& p1, const Point2D& p2, const Point2D& p3) {
        const double d = 2.0 * (p1.x * (p2.y - p3.y) + p2.x * (p3.y - p1.y) + p3.x * (p1.y - p2.y));
        if (std::abs(d) < 1e-9) {
            Polyline poly(false);
            poly.addPoint(p1);
            poly.addPoint(p2);
            poly.addPoint(p3);
            return poly;
        }

        const double p1Sq = p1.x * p1.x + p1.y * p1.y;
        const double p2Sq = p2.x * p2.x + p2.y * p2.y;
        const double p3Sq = p3.x * p3.x + p3.y * p3.y;

        const double cx = (p1Sq * (p2.y - p3.y) + p2Sq * (p3.y - p1.y) + p3Sq * (p1.y - p2.y)) / d;
        const double cy = (p1Sq * (p3.x - p2.x) + p2Sq * (p1.x - p3.x) + p3Sq * (p2.x - p1.x)) / d;
        const Point2D center(cx, cy);
        const double radius = center.distanceTo(p1);

        const double a1 = std::atan2(p1.y - cy, p1.x - cx);
        const double a2 = std::atan2(p2.y - cy, p2.x - cx);
        const double a3 = std::atan2(p3.y - cy, p3.x - cx);

        double a2Rel = a2 - a1;
        while (a2Rel < 0.0) a2Rel += 2.0 * std::numbers::pi;
        while (a2Rel >= 2.0 * std::numbers::pi) a2Rel -= 2.0 * std::numbers::pi;

        double a3Rel = a3 - a1;
        while (a3Rel < 0.0) a3Rel += 2.0 * std::numbers::pi;
        while (a3Rel >= 2.0 * std::numbers::pi) a3Rel -= 2.0 * std::numbers::pi;

        const bool clockwise = (a2Rel > a3Rel);
        return createArc(center, radius, a1, a3, clockwise);
    }

    static Polyline createEllipse(const Point2D& center, double radiusX, double radiusY, double rotationDeg = 0.0, size_t /*segments*/ = 4) {
        Polyline poly(true);
        constexpr double kKappa = 0.5522847498307936;
        const double kx = kKappa * radiusX;
        const double ky = kKappa * radiusY;

        const double rotRad = rotationDeg * (std::numbers::pi / 180.0);
        const double cosRot = std::cos(rotRad);
        const double sinRot = std::sin(rotRad);

        auto transform = [&](const Point2D& local) -> Point2D {
            return Point2D(
                center.x + (local.x * cosRot - local.y * sinRot),
                center.y + (local.x * sinRot + local.y * cosRot)
            );
        };

        // Node 0: Right
        Node2D n0(transform(Point2D(radiusX, 0.0)), NodeType::Smooth);
        n0.handleIn  = transform(Point2D(radiusX, -ky));
        n0.handleOut = transform(Point2D(radiusX, ky));
        n0.hasHandleIn = true;
        n0.hasHandleOut = true;

        // Node 1: Top
        Node2D n1(transform(Point2D(0.0, radiusY)), NodeType::Smooth);
        n1.handleIn  = transform(Point2D(kx, radiusY));
        n1.handleOut = transform(Point2D(-kx, radiusY));
        n1.hasHandleIn = true;
        n1.hasHandleOut = true;

        // Node 2: Left
        Node2D n2(transform(Point2D(-radiusX, 0.0)), NodeType::Smooth);
        n2.handleIn  = transform(Point2D(-radiusX, ky));
        n2.handleOut = transform(Point2D(-radiusX, -ky));
        n2.hasHandleIn = true;
        n2.hasHandleOut = true;

        // Node 3: Bottom
        Node2D n3(transform(Point2D(0.0, -radiusY)), NodeType::Smooth);
        n3.handleIn  = transform(Point2D(-kx, -radiusY));
        n3.handleOut = transform(Point2D(kx, -radiusY));
        n3.hasHandleIn = true;
        n3.hasHandleOut = true;

        poly.addNode(n0);
        poly.addNode(n1);
        poly.addNode(n2);
        poly.addNode(n3);
        return poly;
    }

    static Polyline createPolygon(const Point2D& center, size_t sides, double radius, double startAngleDeg = 0.0) {
        Polyline poly(true);
        if (sides < 3) sides = 3;
        const double startAngleRad = startAngleDeg * (std::numbers::pi / 180.0);
        const double step = (2.0 * std::numbers::pi) / static_cast<double>(sides);

        for (size_t i = 0; i < sides; ++i) {
            const double angle = startAngleRad + static_cast<double>(i) * step;
            const double x = center.x + radius * std::cos(angle);
            const double y = center.y + radius * std::sin(angle);
            poly.addPoint(x, y);
        }
        return poly;
    }

    static Polyline createStar(const Point2D& center, size_t points, double outerRadius, double innerRadius, double startAngleDeg = 0.0) {
        Polyline poly(true);
        if (points < 3) points = 3;
        const double startAngleRad = startAngleDeg * (std::numbers::pi / 180.0);
        const double totalNodes = static_cast<double>(points * 2);
        const double step = (2.0 * std::numbers::pi) / totalNodes;

        for (size_t i = 0; i < points * 2; ++i) {
            const double angle = startAngleRad + static_cast<double>(i) * step;
            const double r = (i % 2 == 0) ? outerRadius : innerRadius;
            const double x = center.x + r * std::cos(angle);
            const double y = center.y + r * std::sin(angle);
            poly.addPoint(x, y);
        }
        return poly;
    }

    static Polyline createArc3Point(const Point2D& p1, const Point2D& p2, const Point2D& p3, size_t segments = 32) {
        // Circumcircle calculation
        const double d = 2.0 * (p1.x * (p2.y - p3.y) + p2.x * (p3.y - p1.y) + p3.x * (p1.y - p2.y));
        if (std::abs(d) < 1e-9) {
            // Collinear fallback
            Polyline poly(false);
            poly.addPoint(p1);
            poly.addPoint(p2);
            poly.addPoint(p3);
            return poly;
        }

        const double ux = ((p1.x * p1.x + p1.y * p1.y) * (p2.y - p3.y) +
                           (p2.x * p2.x + p2.y * p2.y) * (p3.y - p1.y) +
                           (p3.x * p3.x + p3.y * p3.y) * (p1.y - p2.y)) / d;
        const double uy = ((p1.x * p1.x + p1.y * p1.y) * (p3.x - p2.x) +
                           (p2.x * p2.x + p2.y * p2.y) * (p1.x - p3.x) +
                           (p3.x * p3.x + p3.y * p3.y) * (p2.x - p1.x)) / d;

        const Point2D center(ux, uy);
        const double radius = center.distanceTo(p1);

        double a1 = std::atan2(p1.y - uy, p1.x - ux);
        double a2 = std::atan2(p2.y - uy, p2.x - ux);
        double a3 = std::atan2(p3.y - uy, p3.x - ux);

        if (a1 < 0.0) a1 += 2.0 * std::numbers::pi;
        if (a2 < 0.0) a2 += 2.0 * std::numbers::pi;
        if (a3 < 0.0) a3 += 2.0 * std::numbers::pi;

        // Determine if arc is counter-clockwise or clockwise passing through p2
        bool ccw = true;
        if (a1 < a3) {
            ccw = (a1 < a2 && a2 < a3);
        } else {
            ccw = !(a3 < a2 && a2 < a1);
        }

        Polyline poly(false);
        if (ccw) {
            if (a3 < a1) a3 += 2.0 * std::numbers::pi;
            const double step = (a3 - a1) / static_cast<double>(segments);
            for (size_t i = 0; i <= segments; ++i) {
                const double angle = a1 + static_cast<double>(i) * step;
                poly.addPoint(center.x + radius * std::cos(angle), center.y + radius * std::sin(angle));
            }
        } else {
            if (a1 < a3) a1 += 2.0 * std::numbers::pi;
            const double step = (a1 - a3) / static_cast<double>(segments);
            for (size_t i = 0; i <= segments; ++i) {
                const double angle = a1 - static_cast<double>(i) * step;
                poly.addPoint(center.x + radius * std::cos(angle), center.y + radius * std::sin(angle));
            }
        }
        return poly;
    }

    /// Fillet, dogbone, t-bone, external arc, or extend to corner vertex at `index` using native arc (bulge) representation.
    /// Returns true if the operation was successfully applied.
    bool filletCorner(size_t index, double radiusMm, FilletType type = FilletType::Round, std::string* outErrorMessage = nullptr, bool tBoneOnOutgoing = true) {
        if (m_nodes.size() < 3) {
            if (outErrorMessage) *outErrorMessage = "Polyline must have at least 3 points to fillet a corner.";
            return false;
        }
        if (radiusMm <= 1e-4 && type != FilletType::ExtendCorner) {
            if (outErrorMessage) *outErrorMessage = "Fillet radius must be greater than zero.";
            return false;
        }
        if (index >= m_nodes.size()) {
            if (outErrorMessage) *outErrorMessage = "Corner index out of range.";
            return false;
        }
        if (!m_isClosed && (index == 0 || index == m_nodes.size() - 1)) {
            if (outErrorMessage) *outErrorMessage = "Cannot fillet an endpoint of an open polyline.";
            return false;
        }

        const size_t n = m_nodes.size();
        const size_t prevIdx = (index + n - 1) % n;
        const size_t nextIdx = (index + 1) % n;

        const Point2D pPrev = m_nodes[prevIdx].point;
        const Point2D M     = m_nodes[index].point;
        const Point2D pNext = m_nodes[nextIdx].point;

        const Point2D vIn  = M - pPrev;
        const Point2D vOut = pNext - M;
        const double lIn  = vIn.length();
        const double lOut = vOut.length();

        if (lIn < 1e-4 || lOut < 1e-4) {
            if (outErrorMessage) *outErrorMessage = "Adjacent segment is too short or degenerate.";
            return false;
        }

        const Point2D dIn  = vIn / lIn;
        const Point2D dOut = vOut / lOut;

        const double cross = dIn.x * dOut.y - dIn.y * dOut.x;
        const double dot = std::clamp(dIn.x * dOut.x + dIn.y * dOut.y, -1.0, 1.0);

        if (type == FilletType::ExtendCorner) {
            // Mode 5: Extend/trim to sharp intersection (Canto Vivo)
            // Check if this corner has a fillet arc chain
            size_t startArc = index;
            if (m_nodes[prevIdx].outgoingSpan == SegmentType::Arc || std::abs(m_nodes[prevIdx].bulge) > 1e-6) {
                startArc = prevIdx;
                while (startArc != nextIdx) {
                    size_t p = (startArc + n - 1) % n;
                    if (m_nodes[p].outgoingSpan == SegmentType::Arc || std::abs(m_nodes[p].bulge) > 1e-6) {
                        startArc = p;
                    } else {
                        break;
                    }
                }
            }

            size_t endArc = startArc;
            while (m_nodes[endArc].outgoingSpan == SegmentType::Arc || std::abs(m_nodes[endArc].bulge) > 1e-6) {
                endArc = (endArc + 1) % n;
                if (endArc == startArc) break;
            }

            if (startArc != endArc) {
                // Fillet chain detected between startArc and endArc!
                const size_t nodeBefore = (startArc + n - 1) % n;
                const size_t nodeAfter  = (endArc + 1) % n;

                const Point2D ptBefore = m_nodes[nodeBefore].point;
                const Point2D ptStart  = m_nodes[startArc].point;
                const Point2D ptEnd    = m_nodes[endArc].point;
                const Point2D ptAfter  = m_nodes[nodeAfter].point;

                Point2D dirRayIn  = ptStart - ptBefore;
                Point2D dirRayOut = ptAfter - ptEnd;
                const double lenRayIn = dirRayIn.length();
                const double lenRayOut = dirRayOut.length();

                if (lenRayIn > 1e-5 && lenRayOut > 1e-5) {
                    dirRayIn = dirRayIn / lenRayIn;
                    dirRayOut = dirRayOut / lenRayOut;
                    const double c = dirRayIn.x * dirRayOut.y - dirRayIn.y * dirRayOut.x;
                    if (std::abs(c) > 1e-4) {
                        const double t = ((ptEnd.x - ptBefore.x) * dirRayOut.y - (ptEnd.y - ptBefore.y) * dirRayOut.x) / c;
                        const Point2D pSharp = ptBefore + dirRayIn * t;

                        m_nodes[nodeBefore].outgoingSpan = SegmentType::Line;
                        m_nodes[nodeBefore].bulge = 0.0;
                        m_nodes[nodeBefore].hasHandleOut = false;

                        m_nodes[startArc] = Node2D(pSharp, NodeType::Corner, SegmentType::Line, 0.0);

                        // Erase intermediate nodes from startArc + 1 to endArc
                        if (endArc > startArc) {
                            m_nodes.erase(m_nodes.begin() + startArc + 1, m_nodes.begin() + endArc + 1);
                        } else if (endArc < startArc) {
                            m_nodes.erase(m_nodes.begin() + startArc + 1, m_nodes.end());
                            m_nodes.erase(m_nodes.begin(), m_nodes.begin() + endArc + 1);
                        }
                        return true;
                    }
                }
            }

            // Fallback for a single corner node:
            m_nodes[prevIdx].outgoingSpan = SegmentType::Line;
            m_nodes[prevIdx].bulge = 0.0;
            m_nodes[prevIdx].hasHandleOut = false;

            m_nodes[index].outgoingSpan = SegmentType::Line;
            m_nodes[index].bulge = 0.0;
            m_nodes[index].hasHandleIn = false;
            m_nodes[index].hasHandleOut = false;
            m_nodes[index].type = NodeType::Corner;

            if (std::abs(cross) > 1e-4) {
                const double t1 = ((pNext.x - pPrev.x) * dOut.y - (pNext.y - pPrev.y) * dOut.x) / cross;
                m_nodes[index].point = pPrev + dIn * t1;
            }
            return true;
        }

        if (dot > 0.9999) {
            if (outErrorMessage) *outErrorMessage = "Segments are collinear; no corner to fillet.";
            return false;
        }
        if (dot < -0.9999) {
            if (outErrorMessage) *outErrorMessage = "Segments are anti-parallel; cannot fillet.";
            return false;
        }

        const double theta = std::acos(dot); // Turn angle (deflection)

        if (type == FilletType::Round) {
            // Mode 1: Standard Fillet Arc (Arco de fillet)
            const double T = radiusMm * std::tan(theta * 0.5);
            if (T >= lIn - 1e-4 || T >= lOut - 1e-4) {
                if (outErrorMessage) *outErrorMessage = "Segment is too short for the specified fillet radius.";
                return false;
            }

            const Point2D pStart = M - dIn * T;
            const Point2D pEnd   = M + dOut * T;
            const double b = (cross > 0.0 ? 1.0 : -1.0) * std::tan(theta * 0.25);

            Node2D nStart(pStart, NodeType::Corner, SegmentType::Arc, b);
            Node2D nEnd(pEnd, NodeType::Corner, m_nodes[index].outgoingSpan, m_nodes[index].bulge);

            m_nodes[prevIdx].outgoingSpan = SegmentType::Line;
            m_nodes[prevIdx].bulge = 0.0;

            m_nodes[index] = nStart;
            m_nodes.insert(m_nodes.begin() + index + 1, nEnd);
            return true;
        }
        else if (type == FilletType::DogBone) {
            // Mode 2: Dog Bone CNC Relief (Alívio diagonal em osso com tangência exata ao vértice)
            // The cutter has radius R. Its center C = M - R * uBisect is placed inside such that
            // the cutter circle passes exactly through vertex M with exact tangency to the mating corner.
            // It intersects the incoming and outgoing walls at distance dCut = 2 * R * sin(theta/2) from M.
            const Point2D u = dIn - dOut;
            const double uLen = u.length();
            if (uLen < 1e-4) {
                if (outErrorMessage) *outErrorMessage = "Segments are collinear; cannot create Dog-Bone.";
                return false;
            }

            const double sinHalfTheta = std::sin(theta * 0.5);
            const double dCut = 2.0 * radiusMm * sinHalfTheta;

            if (dCut >= lIn - 1e-4 || dCut >= lOut - 1e-4) {
                if (outErrorMessage) *outErrorMessage = "Segment is too short for the specified Dog-Bone radius.";
                return false;
            }

            const Point2D pStart = M - dIn * dCut;
            const Point2D pApex  = M; // Original sharp corner vertex preserved with exact tangency
            const Point2D pEnd   = M + dOut * dCut;

            const double signK = (cross > 0.0) ? 1.0 : -1.0;
            const double b = signK * std::tan(theta * 0.25);

            Node2D nStart(pStart, NodeType::Corner, SegmentType::Arc, b);
            Node2D nApex(pApex, NodeType::Corner, SegmentType::Arc, b);
            Node2D nEnd(pEnd, NodeType::Corner, m_nodes[index].outgoingSpan, m_nodes[index].bulge);

            m_nodes[prevIdx].outgoingSpan = SegmentType::Line;
            m_nodes[prevIdx].bulge = 0.0;

            m_nodes[index] = nStart;
            m_nodes.insert(m_nodes.begin() + index + 1, nApex);
            m_nodes.insert(m_nodes.begin() + index + 2, nEnd);
            return true;
        }
        else if (type == FilletType::TBone) {
            // Mode 3: T-Bone CNC Relief (Alívio alinhado à aresta)
            const double diam = 2.0 * radiusMm;

            if (tBoneOnOutgoing) {
                if (diam >= lOut - 1e-4) {
                    if (outErrorMessage) *outErrorMessage = "Outgoing segment is too short for the specified T-Bone diameter.";
                    return false;
                }

                const Point2D pStart = M;
                const Point2D pEnd   = M + dOut * diam;
                const Point2D center = M + dOut * radiusMm;

                const Point2D nOut = (cross > 0.0)
                    ? Point2D(dOut.y, -dOut.x)
                    : Point2D(-dOut.y, dOut.x);
                const Point2D pApex = center + nOut * radiusMm;

                const Point2D v1 = pStart - center;
                const Point2D vApex = pApex - center;
                const double k = v1.x * vApex.y - v1.y * vApex.x;
                const double signK = (k >= 0.0) ? 1.0 : -1.0;
                const double b = signK * (std::sqrt(2.0) - 1.0);

                Node2D nStart(pStart, NodeType::Corner, SegmentType::Arc, b);
                Node2D nApex(pApex, NodeType::Corner, SegmentType::Arc, b);
                Node2D nEnd(pEnd, NodeType::Corner, m_nodes[index].outgoingSpan, m_nodes[index].bulge);

                m_nodes[prevIdx].outgoingSpan = SegmentType::Line;
                m_nodes[prevIdx].bulge = 0.0;

                m_nodes[index] = nStart;
                m_nodes.insert(m_nodes.begin() + index + 1, nApex);
                m_nodes.insert(m_nodes.begin() + index + 2, nEnd);
                return true;
            } else {
                if (diam >= lIn - 1e-4) {
                    if (outErrorMessage) *outErrorMessage = "Incoming segment is too short for the specified T-Bone diameter.";
                    return false;
                }

                const Point2D pStart = M - dIn * diam;
                const Point2D pEnd   = M;
                const Point2D center = M - dIn * radiusMm;

                const Point2D nIn = (cross > 0.0)
                    ? Point2D(dIn.y, -dIn.x)
                    : Point2D(-dIn.y, dIn.x);
                const Point2D pApex = center + nIn * radiusMm;

                const Point2D v1 = pStart - center;
                const Point2D vApex = pApex - center;
                const double k = v1.x * vApex.y - v1.y * vApex.x;
                const double signK = (k >= 0.0) ? 1.0 : -1.0;
                const double b = signK * (std::sqrt(2.0) - 1.0);

                Node2D nStart(pStart, NodeType::Corner, SegmentType::Arc, b);
                Node2D nApex(pApex, NodeType::Corner, SegmentType::Arc, b);
                Node2D nEnd(pEnd, NodeType::Corner, m_nodes[index].outgoingSpan, m_nodes[index].bulge);

                m_nodes[prevIdx].outgoingSpan = SegmentType::Line;
                m_nodes[prevIdx].bulge = 0.0;

                m_nodes[index] = nStart;
                m_nodes.insert(m_nodes.begin() + index + 1, nApex);
                m_nodes.insert(m_nodes.begin() + index + 2, nEnd);
                return true;
            }
        }
        else if (type == FilletType::External) {
            // Mode 4: External Arc (Arco externo em laço)
            const double T = radiusMm * std::tan(theta * 0.5);
            if (T >= lIn - 1e-4 || T >= lOut - 1e-4) {
                if (outErrorMessage) *outErrorMessage = "Segment is too short for the specified external arc radius.";
                return false;
            }

            const Point2D pStart = M - dIn * T;
            const Point2D pEnd   = M + dOut * T;
            const double b = -(cross > 0.0 ? 1.0 : -1.0) * std::tan((std::numbers::pi - theta) * 0.25);

            Node2D nStart(pStart, NodeType::Corner, SegmentType::Arc, b);
            Node2D nEnd(pEnd, NodeType::Corner, m_nodes[index].outgoingSpan, m_nodes[index].bulge);

            m_nodes[prevIdx].outgoingSpan = SegmentType::Line;
            m_nodes[prevIdx].bulge = 0.0;

            m_nodes[index] = nStart;
            m_nodes.insert(m_nodes.begin() + index + 1, nEnd);
            return true;
        }

        return false;
    }

    /// Overload for straight bevel chamfer or standard round fillet
    bool filletCorner(size_t index, double radiusMm, bool isChamfer, std::string* outErrorMessage = nullptr) {
        if (!isChamfer) {
            return filletCorner(index, radiusMm, FilletType::Round, outErrorMessage);
        }
        if (m_nodes.size() < 3) {
            if (outErrorMessage) *outErrorMessage = "Polyline must have at least 3 points to fillet a corner.";
            return false;
        }
        if (radiusMm <= 1e-4) {
            if (outErrorMessage) *outErrorMessage = "Fillet radius must be greater than zero.";
            return false;
        }
        if (index >= m_nodes.size()) {
            if (outErrorMessage) *outErrorMessage = "Corner index out of range.";
            return false;
        }
        if (!m_isClosed && (index == 0 || index == m_nodes.size() - 1)) {
            if (outErrorMessage) *outErrorMessage = "Cannot fillet an endpoint of an open polyline.";
            return false;
        }

        const size_t n = m_nodes.size();
        const size_t prevIdx = (index + n - 1) % n;
        const size_t nextIdx = (index + 1) % n;

        const Point2D pPrev = m_nodes[prevIdx].point;
        const Point2D M     = m_nodes[index].point;
        const Point2D pNext = m_nodes[nextIdx].point;

        const Point2D vIn  = M - pPrev;
        const Point2D vOut = pNext - M;
        const double lIn  = vIn.length();
        const double lOut = vOut.length();

        if (lIn < 1e-4 || lOut < 1e-4) {
            if (outErrorMessage) *outErrorMessage = "Adjacent segment is too short or degenerate.";
            return false;
        }

        const Point2D dIn  = vIn / lIn;
        const Point2D dOut = vOut / lOut;

        const double dot = std::clamp(dIn.x * dOut.x + dIn.y * dOut.y, -1.0, 1.0);
        if (dot > 0.9999 || dot < -0.9999) {
            if (outErrorMessage) *outErrorMessage = "Segments are collinear or anti-parallel; cannot chamfer.";
            return false;
        }

        const double theta = std::acos(dot);
        const double T = radiusMm * std::tan(theta * 0.5);
        if (T >= lIn - 1e-4 || T >= lOut - 1e-4) {
            if (outErrorMessage) *outErrorMessage = "Segment is too short for the specified chamfer distance.";
            return false;
        }

        const Point2D pStart = M - dIn * T;
        const Point2D pEnd   = M + dOut * T;

        Node2D nStart(pStart, NodeType::Corner, SegmentType::Line, 0.0);
        Node2D nEnd(pEnd, NodeType::Corner, m_nodes[index].outgoingSpan, m_nodes[index].bulge);

        m_nodes[prevIdx].outgoingSpan = SegmentType::Line;
        m_nodes[prevIdx].bulge = 0.0;

        m_nodes[index] = nStart;
        m_nodes.insert(m_nodes.begin() + index + 1, nEnd);
        return true;
    }

    /// Fillet all valid sharp corners of this polyline.
    size_t filletAllCorners(double radiusMm, FilletType type = FilletType::Round) {
        if (m_nodes.size() < 3 || (radiusMm <= 1e-4 && type != FilletType::ExtendCorner)) return 0;
        size_t count = 0;
        for (int i = static_cast<int>(m_nodes.size()) - 1; i >= 0; --i) {
            if (!m_isClosed && (i == 0 || i == static_cast<int>(m_nodes.size()) - 1)) {
                continue;
            }
            if (filletCorner(static_cast<size_t>(i), radiusMm, type, nullptr)) {
                count++;
            }
        }
        return count;
    }

    size_t filletAllCorners(double radiusMm, bool isChamfer) {
        if (isChamfer) {
            if (m_nodes.size() < 3 || radiusMm <= 1e-4) return 0;
            size_t count = 0;
            for (int i = static_cast<int>(m_nodes.size()) - 1; i >= 0; --i) {
                if (!m_isClosed && (i == 0 || i == static_cast<int>(m_nodes.size()) - 1)) continue;
                if (filletCorner(static_cast<size_t>(i), radiusMm, true, nullptr)) count++;
            }
            return count;
        }
        return filletAllCorners(radiusMm, FilletType::Round);
    }

    [[nodiscard]] static Polyline createFilletedPolyline(const Polyline& src, double radiusMm, bool isChamfer = false) {
        if (src.pointCount() < 3 || radiusMm <= 1e-4) return src;

        Polyline result(src.isClosed());
        result.setGroupId(src.groupId());
        const size_t n = src.pointCount();

        for (size_t i = 0; i < n; ++i) {
            if (!src.isClosed() && (i == 0 || i == n - 1)) {
                result.addNode(src.nodeAt(i));
                continue;
            }

            const size_t prevIdx = (i + n - 1) % n;
            const size_t nextIdx = (i + 1) % n;

            const Point2D pPrev = src.pointAt(prevIdx);
            const Point2D pCurr = src.pointAt(i);
            const Point2D pNext = src.pointAt(nextIdx);

            const Point2D v0(pPrev.x - pCurr.x, pPrev.y - pCurr.y);
            const Point2D v1(pNext.x - pCurr.x, pNext.y - pCurr.y);

            const double l0 = std::hypot(v0.x, v0.y);
            const double l1 = std::hypot(v1.x, v1.y);

            if (l0 < 1e-5 || l1 < 1e-5) {
                result.addNode(src.nodeAt(i));
                continue;
            }

            const Point2D u0(v0.x / l0, v0.y / l0);
            const Point2D u1(v1.x / l1, v1.y / l1);

            const double dot = std::clamp(u0.x * u1.x + u0.y * u1.y, -1.0, 1.0);
            if (dot > 0.999 || dot < -0.999) {
                result.addNode(src.nodeAt(i));
                continue;
            }

            const double theta = std::acos(dot); // Interior corner angle
            const double halfTheta = theta * 0.5;
            double tanHalf = std::tan(halfTheta);
            if (std::abs(tanHalf) < 1e-5) {
                result.addNode(src.nodeAt(i));
                continue;
            }

            double d = radiusMm / tanHalf;
            const double maxD = std::min(l0, l1) * 0.45;
            if (d > maxD) d = maxD;

            const double effectiveR = d * tanHalf;
            const Point2D t0(pCurr.x + u0.x * d, pCurr.y + u0.y * d);
            const Point2D t1(pCurr.x + u1.x * d, pCurr.y + u1.y * d);

            if (isChamfer) {
                result.addPoint(t0.x, t0.y);
                result.addPoint(t1.x, t1.y);
            } else {
                // Exact cubic Bézier circular arc approximation
                const double alpha = std::numbers::pi - theta;
                const double kappa = (4.0 / 3.0) * std::tan(alpha * 0.25);

                const Point2D cp0(t0.x - u0.x * (effectiveR * kappa), t0.y - u0.y * (effectiveR * kappa));
                const Point2D cp1(t1.x - u1.x * (effectiveR * kappa), t1.y - u1.y * (effectiveR * kappa));

                Node2D n0(t0, NodeType::Smooth);
                n0.handleOut = cp0;
                n0.hasHandleOut = true;

                Node2D n1(t1, NodeType::Smooth);
                n1.handleIn = cp1;
                n1.hasHandleIn = true;

                result.addNode(n0);
                result.addNode(n1);
            }
        }
        return result;
    }

    [[nodiscard]] static Polyline smoothFitToBeziers(const std::vector<Point2D>& rawPts, bool isClosed) {
        if (rawPts.size() < 3) {
            Polyline p(isClosed);
            for (const auto& pt : rawPts) p.addPoint(pt);
            return p;
        }

        // Clean duplicates
        std::vector<Point2D> pts;
        pts.reserve(rawPts.size());
        for (const auto& p : rawPts) {
            if (pts.empty() || pts.back().distanceTo(p) > 0.01) {
                pts.push_back(p);
            }
        }
        if (pts.size() < 3) {
            Polyline p(isClosed);
            for (const auto& pt : pts) p.addPoint(pt);
            return p;
        }

        const size_t n = pts.size();

        // 1. Exact Circle Check (Kasa algebraic circle fit)
        if (isClosed && n >= 8) {
            double sx = 0, sy = 0, sx2 = 0, sy2 = 0, sxy = 0, sx3 = 0, sy3 = 0;
            const double fn = static_cast<double>(n);
            for (const auto& p : pts) {
                sx += p.x; sy += p.y;
                sx2 += p.x * p.x; sy2 += p.y * p.y;
                sxy += p.x * p.y;
                const double r2 = p.x * p.x + p.y * p.y;
                sx3 += p.x * r2;
                sy3 += p.y * r2;
            }
            const double A = fn * sx2 - sx * sx;
            const double B = fn * sxy - sx * sy;
            const double C = fn * sy2 - sy * sy;
            const double D = 0.5 * (fn * sx3 - sx * (sx2 + sy2));
            const double E = 0.5 * (fn * sy3 - sy * (sx2 + sy2));
            const double denom = A * C - B * B;
            if (std::abs(denom) > 1e-8) {
                const double cx = (D * C - B * E) / denom;
                const double cy = (A * E - B * D) / denom;
                double rSum = 0.0;
                for (const auto& p : pts) rSum += std::hypot(p.x - cx, p.y - cy);
                const double r = rSum / fn;
                double maxDev = 0.0;
                for (const auto& p : pts) {
                    const double dev = std::abs(std::hypot(p.x - cx, p.y - cy) - r);
                    if (dev > maxDev) maxDev = dev;
                }
                if (maxDev < std::max(0.5, r * 0.02) && r > 0.1) {
                    return Polyline::createCircle(Point2D(cx, cy), r);
                }
            }
        }

        // 2. Identify sharp corners vs smooth curvature
        constexpr double kCornerTurnThreshold = 0.65; // ~37 degrees
        constexpr double kMaxSubdivRad = 75.0 * (std::numbers::pi / 180.0);

        std::vector<size_t> knots;
        knots.push_back(0);
        double accumAngle = 0.0;

        for (size_t i = 1; i < n; ++i) {
            const auto pPrev = pts[i - 1];
            const auto pCurr = pts[i];
            const auto pNext = pts[(i + 1) % n];
            const Point2D v0(pCurr.x - pPrev.x, pCurr.y - pPrev.y);
            const Point2D v1(pNext.x - pCurr.x, pNext.y - pCurr.y);
            const double l0 = std::hypot(v0.x, v0.y);
            const double l1 = std::hypot(v1.x, v1.y);
            if (l0 > 1e-5 && l1 > 1e-5) {
                const double dot = std::clamp((v0.x * v1.x + v0.y * v1.y) / (l0 * l1), -1.0, 1.0);
                const double turn = std::acos(dot);
                accumAngle += turn;
                if (turn >= kCornerTurnThreshold || accumAngle >= kMaxSubdivRad) {
                    knots.push_back(i);
                    accumAngle = 0.0;
                }
            }
        }

        if (knots.size() < 2) {
            if (isClosed && n >= 4) knots = {0, n / 4, n / 2, (3 * n) / 4};
            else knots = {0, n - 1};
        }

        const size_t numKnots = knots.size();
        Polyline result(isClosed);

        // Initialize all knot nodes in result
        for (size_t k = 0; k < numKnots; ++k) {
            const size_t knotIdx = knots[k];
            Node2D node(pts[knotIdx], NodeType::Smooth);
            result.addNode(node);
        }

        // Fit cubic Béziers between consecutive knots (k -> nextK)
        for (size_t k = 0; k < numKnots; ++k) {
            const size_t startPtIdx = knots[k];
            const size_t nextK      = (k + 1 < numKnots) ? (k + 1) : 0;
            const size_t endPtIdx   = (k + 1 < numKnots) ? knots[k + 1] : (isClosed ? knots[0] : n - 1);

            if (!isClosed && k + 1 >= numKnots) break;

            const Point2D p0 = pts[startPtIdx];
            const Point2D p3 = pts[endPtIdx];
            const double chordLen = p0.distanceTo(p3);

            if (chordLen < 1e-4) continue;

            const auto pStartNext = pts[(startPtIdx + 1) % n];
            const auto pEndPrev   = pts[(endPtIdx + n - 1) % n];

            Point2D t0(pStartNext.x - p0.x, pStartNext.y - p0.y);
            Point2D t1(p3.x - pEndPrev.x, p3.y - pEndPrev.y);
            const double lt0 = std::hypot(t0.x, t0.y);
            const double lt1 = std::hypot(t1.x, t1.y);
            if (lt0 > 1e-5) { t0.x /= lt0; t0.y /= lt0; }
            if (lt1 > 1e-5) { t1.x /= lt1; t1.y /= lt1; }

            const double dot = std::clamp(t0.x * t1.x + t0.y * t1.y, -1.0, 1.0);
            const double alpha = std::acos(dot);
            const double kappa = (4.0 / 3.0) * std::tan(alpha * 0.25);
            double handleLen = (alpha > 0.05) ? (chordLen / (2.0 * std::sin(std::max(0.01, alpha * 0.5)))) * kappa : (chordLen / 3.0);
            if (std::isnan(handleLen) || handleLen <= 0.0 || handleLen > chordLen * 1.5) {
                handleLen = chordLen / 3.0;
            }

            const Point2D cp0(p0.x + t0.x * handleLen, p0.y + t0.y * handleLen);
            const Point2D cp1(p3.x - t1.x * handleLen, p3.y - t1.y * handleLen);

            // Assign handleOut to knot k
            result.nodeAt(k).handleOut = cp0;
            result.nodeAt(k).hasHandleOut = true;

            // Assign handleIn to knot nextK
            result.nodeAt(nextK).handleIn = cp1;
            result.nodeAt(nextK).hasHandleIn = true;
        }

        return result;
    }

    [[nodiscard]] static Polyline createAnalyticalOffset(const Polyline& src, double distanceMm, bool sharpCorners) {
        const size_t n = src.pointCount();
        if (n < 2 || std::abs(distanceMm) < 1e-6) return src;

        // Check if circle (e.g. 4 smooth nodes with equal radius)
        const auto bbox = src.boundingBox();
        if (src.isClosed() && n == 4 && bbox.isValid) {
            const double w = bbox.width();
            const double h = bbox.height();
            if (std::abs(w - h) < 0.05) {
                const double r = w * 0.5;
                const double newR = r + distanceMm;
                if (newR > 0.05) {
                    return Polyline::createCircle(bbox.center(), newR);
                }
            }
        }

        // Calculate signed area
        double signedArea = 0.0;
        for (size_t i = 0; i < n; ++i) {
            const auto p1 = src.pointAt(i);
            const auto p2 = src.pointAt((i + 1) % n);
            signedArea += (p1.x * p2.y - p2.x * p1.y);
        }
        const bool isCcw = (signedArea > 0.0);

        struct ShiftedEdge {
            Point2D start;
            Point2D end;
            Point2D dir0;
            Point2D dir1;
            Point2D normal;
            bool isBezier{false};
            Point2D cp0;
            Point2D cp1;
        };
        std::vector<ShiftedEdge> edges;

        const size_t numEdges = src.isClosed() ? n : n - 1;
        for (size_t i = 0; i < numEdges; ++i) {
            const auto& n0 = src.nodeAt(i);
            const auto& n1 = src.nodeAt((i + 1) % n);

            const bool isBezier = (n0.hasHandleOut || n1.hasHandleIn);
            if (!isBezier) {
                const auto p0 = n0.point;
                const auto p1 = n1.point;
                const double dx = p1.x - p0.x;
                const double dy = p1.y - p0.y;
                const double len = std::hypot(dx, dy);
                if (len < 1e-6) continue;

                double nx = isCcw ? (dy / len) : (-dy / len);
                double ny = isCcw ? (-dx / len) : (dx / len);

                const Point2D p0Shift(p0.x + nx * distanceMm, p0.y + ny * distanceMm);
                const Point2D p1Shift(p1.x + nx * distanceMm, p1.y + ny * distanceMm);
                edges.push_back({p0Shift, p1Shift, Point2D(dx / len, dy / len), Point2D(dx / len, dy / len), Point2D(nx, ny), false, Point2D{}, Point2D{}});
            } else {
                const auto p0 = n0.point;
                const auto c0 = n0.hasHandleOut ? n0.handleOut : n0.point;
                const auto c1 = n1.hasHandleIn ? n1.handleIn : n1.point;
                const auto p3 = n1.point;

                double t0x = (c0.x != p0.x || c0.y != p0.y) ? (c0.x - p0.x) : (p3.x - p0.x);
                double t0y = (c0.y != p0.y) ? (c0.y - p0.y) : (p3.y - p0.y);
                const double lt0 = std::hypot(t0x, t0y);
                if (lt0 > 1e-6) { t0x /= lt0; t0y /= lt0; }

                double t1x = (c1.x != p3.x || c1.y != p3.y) ? (p3.x - c1.x) : (p3.x - p0.x);
                double t1y = (c1.y != p3.y) ? (p3.y - c1.y) : (p3.y - p0.y);
                const double lt1 = std::hypot(t1x, t1y);
                if (lt1 > 1e-6) { t1x /= lt1; t1y /= lt1; }

                double n0x = isCcw ? t0y : -t0y;
                double n0y = isCcw ? -t0x : t0x;
                double n1x = isCcw ? t1y : -t1y;
                double n1y = isCcw ? -t1x : t1x;

                const Point2D p0Shift(p0.x + n0x * distanceMm, p0.y + n0y * distanceMm);
                const Point2D c0Shift(c0.x + n0x * distanceMm, c0.y + n0y * distanceMm);
                const Point2D c1Shift(c1.x + n1x * distanceMm, c1.y + n1y * distanceMm);
                const Point2D p3Shift(p3.x + n1x * distanceMm, p3.y + n1y * distanceMm);

                edges.push_back({p0Shift, p3Shift, Point2D(t0x, t0y), Point2D(t1x, t1y), Point2D(n0x, n0y), true, c0Shift, c1Shift});
            }
        }

        if (edges.empty()) return src;

        Polyline result(src.isClosed());
        result.setGroupId(src.groupId());
        const size_t numShifted = edges.size();

        if (!src.isClosed()) {
            for (size_t i = 0; i < numShifted; ++i) {
                const auto& currE = edges[i];
                if (currE.isBezier) {
                    Node2D n0(currE.start, NodeType::Smooth);
                    n0.handleOut = currE.cp0;
                    n0.hasHandleOut = true;
                    if (i > 0 && edges[i - 1].isBezier) {
                        n0.handleIn = edges[i - 1].cp1;
                        n0.hasHandleIn = true;
                    }
                    result.addNode(n0);

                    if (i + 1 == numShifted) {
                        Node2D n1(currE.end, NodeType::Smooth);
                        n1.handleIn = currE.cp1;
                        n1.hasHandleIn = true;
                        result.addNode(n1);
                    }
                } else {
                    if (i == 0) result.addPoint(currE.start);
                    result.addPoint(currE.end);
                }
            }
            return result;
        }

        for (size_t i = 0; i < numShifted; ++i) {
            const auto& prevE = edges[(i - 1 + numShifted) % numShifted];
            const auto& currE = edges[i];

            const Point2D pPrevEnd   = prevE.end;
            const Point2D pCurrStart = currE.start;
            const double cornerDist = pPrevEnd.distanceTo(pCurrStart);

            if (cornerDist < 0.05) {
                const Point2D midP((pPrevEnd.x + pCurrStart.x) * 0.5, (pPrevEnd.y + pCurrStart.y) * 0.5);
                Node2D node(midP, (prevE.isBezier || currE.isBezier) ? NodeType::Smooth : NodeType::Corner);
                if (prevE.isBezier) {
                    node.handleIn = prevE.cp1;
                    node.hasHandleIn = true;
                }
                if (currE.isBezier) {
                    node.handleOut = currE.cp0;
                    node.hasHandleOut = true;
                }
                result.addNode(node);
            } else {
                const Point2D u0 = prevE.dir1;
                const Point2D u1 = currE.dir0;

                const double dot = std::clamp(u0.x * u1.x + u0.y * u1.y, -1.0, 1.0);
                const double cross = u0.x * u1.y - u0.y * u1.x;

                bool isGapOpening = (cross > 0.0);
                if (isCcw) {
                    isGapOpening = (distanceMm > 0.0) ? (cross > 0.0) : (cross < 0.0);
                } else {
                    isGapOpening = (distanceMm > 0.0) ? (cross < 0.0) : (cross > 0.0);
                }

                if (sharpCorners || !isGapOpening) {
                    const double denom = u0.x * u1.y - u0.y * u1.x;
                    if (std::abs(denom) > 1e-4) {
                        const double dx = pCurrStart.x - pPrevEnd.x;
                        const double dy = pCurrStart.y - pPrevEnd.y;
                        const double t = (dx * u1.y - dy * u1.x) / denom;
                        const Point2D intersectPt(pPrevEnd.x + t * u0.x, pPrevEnd.y + t * u0.y);
                        Node2D nCorner(intersectPt, NodeType::Corner);
                        if (prevE.isBezier) { nCorner.handleIn = prevE.cp1; nCorner.hasHandleIn = true; }
                        if (currE.isBezier) { nCorner.handleOut = currE.cp0; nCorner.hasHandleOut = true; }
                        result.addNode(nCorner);
                    } else {
                        Node2D nCorner(pPrevEnd, NodeType::Corner);
                        if (prevE.isBezier) { nCorner.handleIn = prevE.cp1; nCorner.hasHandleIn = true; }
                        if (currE.isBezier) { nCorner.handleOut = currE.cp0; nCorner.hasHandleOut = true; }
                        result.addNode(nCorner);
                    }
                } else {
                    const double alpha = std::acos(dot);
                    const double kappa = (4.0 / 3.0) * std::tan(alpha * 0.25);
                    const double R = std::abs(distanceMm);
                    const double h = R * kappa;

                    const Point2D cp0(pPrevEnd.x + u0.x * h, pPrevEnd.y + u0.y * h);
                    const Point2D cp1(pCurrStart.x - u1.x * h, pCurrStart.y - u1.y * h);

                    Node2D arcStart(pPrevEnd, NodeType::Smooth);
                    if (prevE.isBezier) { arcStart.handleIn = prevE.cp1; arcStart.hasHandleIn = true; }
                    arcStart.handleOut = cp0;
                    arcStart.hasHandleOut = true;
                    result.addNode(arcStart);

                    Node2D arcEnd(pCurrStart, NodeType::Smooth);
                    arcEnd.handleIn = cp1;
                    arcEnd.hasHandleIn = true;
                    if (currE.isBezier) { arcEnd.handleOut = currE.cp0; arcEnd.hasHandleOut = true; }
                    result.addNode(arcEnd);
                }
            }
        }
        return result;
    }

    [[nodiscard]] int groupId() const noexcept { return m_groupId; }
    void setGroupId(int id) noexcept { m_groupId = id; }

    [[nodiscard]] const std::string& originalLayerName() const noexcept { return m_originalLayerName; }
    void setOriginalLayerName(const std::string& name) { m_originalLayerName = name; }
    [[nodiscard]] const std::vector<VectorBridge>& bridges() const noexcept { return m_bridges; }
    [[nodiscard]] std::vector<VectorBridge>& bridges() noexcept { return m_bridges; }
    void addBridge(const VectorBridge& bridge) { m_bridges.push_back(bridge); }
    void clearBridges() noexcept { m_bridges.clear(); }
    void removeBridge(size_t index) {
        if (index < m_bridges.size()) {
            m_bridges.erase(m_bridges.begin() + index);
        }
    }

private:
    std::vector<Node2D> m_nodes;
    std::vector<VectorBridge> m_bridges;
    bool m_isClosed{false};
    int m_groupId{0};
    std::string m_originalLayerName;
};

struct VectorLayer {
    std::string name{"Layer 1"};
    std::string color{"#000000"}; // Default layer color (Standard black)
    bool visible{true};
    bool locked{false};
    std::vector<Polyline> polylines;
};

} // namespace degmill::core
