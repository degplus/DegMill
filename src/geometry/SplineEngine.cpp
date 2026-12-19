// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SplineEngine.hpp"
#include "BezierCurve.hpp"
#include <cmath>
#include <algorithm>
#include <numbers>

namespace degmill::geometry {

namespace {

Point2D normalizeVec(const Point2D& v) {
    const double len = v.length();
    if (len > 1e-7) return Point2D(v.x / len, v.y / len);
    return Point2D(0.0, 0.0);
}

// Exact circle through 3 points; returns false when collinear.
bool circleFrom3Points(const Point2D& p1, const Point2D& p2, const Point2D& p3,
                       Point2D& outCenter, double& outRadius) {
    const double d = 2.0 * (p1.x * (p2.y - p3.y) + p2.x * (p3.y - p1.y) + p3.x * (p1.y - p2.y));
    if (std::abs(d) < 1e-9) return false;
    const double p1s = p1.x * p1.x + p1.y * p1.y;
    const double p2s = p2.x * p2.x + p2.y * p2.y;
    const double p3s = p3.x * p3.x + p3.y * p3.y;
    const double cx = (p1s * (p2.y - p3.y) + p2s * (p3.y - p1.y) + p3s * (p1.y - p2.y)) / d;
    const double cy = (p1s * (p3.x - p2.x) + p2s * (p1.x - p3.x) + p3s * (p2.x - p1.x)) / d;
    const Point2D center(cx, cy);
    const double radius = center.distanceTo(p1);
    if (radius < 1e-6 || !std::isfinite(radius)) return false;
    outCenter = center;
    outRadius = radius;
    return true;
}

// A Bezier span counts as an arc when its samples lie on a common circle
// within a small deviation (exact kappa arcs deviate by ~0.00027 * radius).
bool isCircularArcSpan(const Point2D& p0, const Point2D& h0, const Point2D& h1,
                       const Point2D& p1) {
    CubicBezier bez(p0, h0, h1, p1);
    const std::vector<Point2D> samples = {
        bez.evaluate(0.0), bez.evaluate(0.25), bez.evaluate(0.5),
        bez.evaluate(0.75), bez.evaluate(1.0)
    };
    Point2D center;
    double radius = 0.0;
    if (!circleFrom3Points(samples[0], samples[2], samples[4], center, radius)) {
        return false;
    }
    const double tol = std::max(0.01, radius * 0.0005);
    for (const auto& p : samples) {
        if (std::abs(p.distanceTo(center) - radius) > tol) {
            return false;
        }
    }
    return true;
}

double pointLineDistance(const Point2D& pt, const Point2D& lineStart, const Point2D& lineEnd) {
    const double dx = lineEnd.x - lineStart.x;
    const double dy = lineEnd.y - lineStart.y;
    const double lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-12) return pt.distanceTo(lineStart);
    const double t = std::clamp(((pt.x - lineStart.x) * dx + (pt.y - lineStart.y) * dy) / lenSq, 0.0, 1.0);
    const Point2D proj(lineStart.x + t * dx, lineStart.y + t * dy);
    return pt.distanceTo(proj);
}

// Fit cubic bezier between pts[first] and pts[last]
void fitCubicSegment(
    const std::vector<Point2D>& pts,
    size_t first,
    size_t last,
    const Point2D& tanL,
    const Point2D& tanR,
    double tolerance,
    Polyline& outPoly
) {
    if (first >= last) return;
    const size_t nPts = last - first + 1;

    const Point2D p0 = pts[first];
    const Point2D p3 = pts[last];
    const double chord = p0.distanceTo(p3);

    if (nPts == 2 || chord < 1e-5) {
        Node2D node(p3, NodeType::Corner);
        outPoly.addNode(node);
        return;
    }

    // Chord-length parameterization
    std::vector<double> u(nPts, 0.0);
    double totalDist = 0.0;
    for (size_t i = 1; i < nPts; ++i) {
        totalDist += pts[first + i].distanceTo(pts[first + i - 1]);
    }
    if (totalDist > 1e-7) {
        double acc = 0.0;
        for (size_t i = 1; i < nPts; ++i) {
            acc += pts[first + i].distanceTo(pts[first + i - 1]);
            u[i] = acc / totalDist;
        }
    }

    // Least-squares fit for handle lengths alpha_l, alpha_r
    double c00 = 0.0, c01 = 0.0, c11 = 0.0;
    double x0 = 0.0, x1 = 0.0;

    for (size_t i = 0; i < nPts; ++i) {
        const double t = u[i];
        const double b0 = (1.0 - t) * (1.0 - t) * (1.0 - t);
        const double b1 = 3.0 * t * (1.0 - t) * (1.0 - t);
        const double b2 = 3.0 * t * t * (1.0 - t);
        const double b3 = t * t * t;

        const Point2D a1 = tanL * b1;
        const Point2D a2 = tanR * b2;

        c00 += a1.dot(a1);
        c01 += a1.dot(a2);
        c11 += a2.dot(a2);

        const Point2D tmp(pts[first + i].x - (p0.x * (b0 + b1) + p3.x * (b2 + b3)),
                          pts[first + i].y - (p0.y * (b0 + b1) + p3.y * (b2 + b3)));
        x0 += a1.dot(tmp);
        x1 += a2.dot(tmp);
    }

    const double det = c00 * c11 - c01 * c01;
    double alphaL = 0.0, alphaR = 0.0;
    if (std::abs(det) > 1e-8) {
        alphaL = (x0 * c11 - x1 * c01) / det;
        alphaR = (c00 * x1 - c01 * x0) / det;
    }

    // Sanity check alpha lengths
    const double segLen = chord / 3.0;
    if (alphaL <= 1e-6 || alphaR <= 1e-6 || alphaL > chord * 2.0 || alphaR > chord * 2.0) {
        alphaL = segLen;
        alphaR = segLen;
    }

    const Point2D p1 = p0 + tanL * alphaL;
    const Point2D p2 = p3 + tanR * alphaR;
    CubicBezier bez(p0, p1, p2, p3);

    // Find maximum deviation
    double maxDist = 0.0;
    size_t splitIndex = first + nPts / 2;
    for (size_t i = 1; i + 1 < nPts; ++i) {
        const Point2D curvePt = bez.evaluate(u[i]);
        const double dist = pts[first + i].distanceTo(curvePt);
        if (dist > maxDist) {
            maxDist = dist;
            splitIndex = first + i;
        }
    }

    if (maxDist <= tolerance || nPts <= 4) {
        if (!outPoly.empty()) {
            auto& lastNode = outPoly.nodes().back();
            lastNode.hasHandleOut = true;
            lastNode.handleOut = p1;
            lastNode.type = NodeType::Smooth;
            lastNode.outgoingSpan = SegmentType::Bezier;
        }
        Node2D endNode(p3, NodeType::Smooth);
        endNode.hasHandleIn = true;
        endNode.handleIn = p2;
        outPoly.addNode(endNode);
    } else {
        // Subdivide at splitIndex
        const Point2D tanCenter = normalizeVec(pts[splitIndex + 1] - pts[splitIndex - 1]);
        fitCubicSegment(pts, first, splitIndex, tanL, tanCenter * -1.0, tolerance, outPoly);
        fitCubicSegment(pts, splitIndex, last, tanCenter, tanR, tolerance, outPoly);
    }
}

} // namespace

VectorInfo SplineEngine::analyzeVectors(const std::vector<Polyline>& polylines) {
    VectorInfo info;
    for (const auto& poly : polylines) {
        const size_t count = poly.pointCount();
        if (count == 0) continue;
        info.points += count;

        const size_t segmentCount = poly.isClosed() ? count : (count > 1 ? count - 1 : 0);
        for (size_t i = 0; i < segmentCount; ++i) {
            const auto& nA = poly.nodeAt(i);
            const auto& nB = poly.nodeAt((i + 1) % count);
            if (nA.hasHandleIn) info.points++;
            if (nA.hasHandleOut) info.points++;

            if (nA.outgoingSpan == SegmentType::Arc || std::abs(nA.bulge) > 1e-6) {
                info.arcs++;
            } else if (nA.hasHandleOut || nB.hasHandleIn) {
                const Point2D hA = nA.hasHandleOut ? nA.handleOut : nA.point;
                const Point2D hB = nB.hasHandleIn ? nB.handleIn : nB.point;
                if (isCircularArcSpan(nA.point, hA, hB, nB.point)) {
                    info.arcs++;
                } else {
                    info.beziers++;
                }
            } else {
                info.lines++;
            }
        }
    }
    info.totalSpans = info.lines + info.beziers + info.arcs;
    return info;
}

Polyline SplineEngine::splinePolyline(
    const Polyline& poly,
    double tolerance,
    bool preserveStraight,
    double minLineLength
) {
    const size_t count = poly.pointCount();
    if (count < 3) return poly;
    const bool isClosed = poly.isClosed();

    // 1. Tessellate existing polyline to clean points
    std::vector<Point2D> pts;
    for (size_t i = 0; i < count; ++i) {
        const auto& nA = poly.nodeAt(i);
        if (i + 1 == count && !isClosed) {
            pts.push_back(nA.point);
            break;
        }
        const auto& nB = poly.nodeAt((i + 1) % count);
        if (nA.hasHandleOut || nB.hasHandleIn) {
            Point2D hA = nA.hasHandleOut ? nA.handleOut : nA.point;
            Point2D hB = nB.hasHandleIn ? nB.handleIn : nB.point;
            CubicBezier bez(nA.point, hA, hB, nB.point);
            auto tess = bez.tessellate(std::max(0.005, tolerance * 0.5));
            for (size_t k = 0; k + 1 < tess.size(); ++k) {
                pts.push_back(tess[k]);
            }
        } else {
            pts.push_back(nA.point);
        }
    }

    if (pts.size() < 3) return poly;

    // 2. Identify sharp corners vs smooth curvature
    const size_t nPts = pts.size();
    std::vector<size_t> corners;
    corners.push_back(0);

    for (size_t i = 1; i < nPts; ++i) {
        if (!isClosed && (i + 1 >= nPts)) continue;
        const size_t iPrev = (i + nPts - 1) % nPts;
        const size_t iNext = (i + 1) % nPts;
        const Point2D v0 = pts[i] - pts[iPrev];
        const Point2D v1 = pts[iNext] - pts[i];
        const double l0 = v0.length();
        const double l1 = v1.length();
        if (l0 > 1e-5 && l1 > 1e-5) {
            const double dot = std::clamp((v0.x * v1.x + v0.y * v1.y) / (l0 * l1), -1.0, 1.0);
            const double turn = std::acos(dot);
            if (turn > (45.0 * std::numbers::pi / 180.0)) { // Sharp turn > 45 deg
                corners.push_back(i);
            }
        }
    }

    if (isClosed) {
        if (corners.size() == 1) {
            corners.push_back(nPts / 2);
        }
    } else {
        if (corners.back() != nPts - 1) {
            corners.push_back(nPts - 1);
        }
    }

    Polyline result(isClosed);
    result.addNode(Node2D(pts[corners.front()], NodeType::Corner));

    for (size_t c = 0; c < corners.size(); ++c) {
        const size_t startIdx = corners[c];
        const size_t endIdx = (c + 1 < corners.size()) ? corners[c + 1] : (isClosed ? corners[0] : nPts - 1);

        if (!isClosed && c + 1 >= corners.size()) break;

        // Check if section is a straight line
        const Point2D p0 = pts[startIdx];
        const Point2D p1 = pts[endIdx];
        const double chordLen = p0.distanceTo(p1);

        bool isStraight = false;
        if (preserveStraight && chordLen >= minLineLength) {
            double maxDev = 0.0;
            const size_t spanCount = (endIdx > startIdx) ? (endIdx - startIdx) : (nPts - startIdx + endIdx);
            for (size_t s = 1; s < spanCount; ++s) {
                const size_t ptIdx = (startIdx + s) % nPts;
                const double dev = pointLineDistance(pts[ptIdx], p0, p1);
                if (dev > maxDev) maxDev = dev;
            }
            if (maxDev <= tolerance) {
                isStraight = true;
            }
        }

        if (isStraight) {
            if (!result.empty()) {
                result.nodes().back().outgoingSpan = SegmentType::Line;
            }
            Node2D lineEndNode(p1, NodeType::Corner);
            result.addNode(lineEndNode);
        } else {
            // Extract section points
            std::vector<Point2D> secPts;
            if (endIdx > startIdx) {
                secPts.assign(pts.begin() + startIdx, pts.begin() + endIdx + 1);
            } else {
                secPts.assign(pts.begin() + startIdx, pts.end());
                secPts.insert(secPts.end(), pts.begin(), pts.begin() + endIdx + 1);
            }

            if (secPts.size() >= 2) {
                const Point2D tanL = normalizeVec(secPts[1] - secPts[0]);
                const Point2D tanR = normalizeVec(secPts[secPts.size() - 2] - secPts.back());
                fitCubicSegment(secPts, 0, secPts.size() - 1, tanL, tanR, tolerance, result);
            }
        }
    }

    if (isClosed && result.pointCount() > 1) {
        // Ensure start node has smooth transition if corners wasn't a sharp turn
        if (result.nodeAt(0).hasHandleOut && result.nodes().back().hasHandleIn) {
            result.nodeAt(0).type = NodeType::Smooth;
            result.nodes().back().outgoingSpan = SegmentType::Bezier;
        }
    }

    return result;
}

std::vector<Polyline> SplineEngine::splineVectors(
    const std::vector<Polyline>& polylines,
    double tolerance,
    bool preserveStraight,
    double minLineLength
) {
    std::vector<Polyline> results;
    results.reserve(polylines.size());
    for (const auto& poly : polylines) {
        results.push_back(splinePolyline(poly, tolerance, preserveStraight, minLineLength));
    }
    return results;
}

} // namespace degmill::geometry
