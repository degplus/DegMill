// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "VectorDoctor.hpp"
#include "ClipperEngine.hpp"
#include "BezierCurve.hpp"
#include <cmath>
#include <algorithm>

namespace degmill::geometry {

namespace {

bool findIntersection(
    const Point2D& p1, const Point2D& p2,
    const Point2D& p3, const Point2D& p4,
    Point2D& outPt,
    bool includeEndpoints = false,
    double tolerance = 0.01
) {
    const double d = (p1.x - p2.x) * (p3.y - p4.y) - (p1.y - p2.y) * (p3.x - p4.x);
    constexpr double eps = 1e-6;

    if (std::abs(d) > 1e-12) {
        const double t = ((p1.x - p3.x) * (p3.y - p4.y) - (p1.y - p3.y) * (p3.x - p4.x)) / d;
        const double u = -((p1.x - p2.x) * (p1.y - p3.y) - (p1.y - p2.y) * (p1.x - p3.x)) / d;

        if (includeEndpoints) {
            if (t >= -eps && t <= 1.0 + eps && u >= -eps && u <= 1.0 + eps) {
                const double tClamped = std::clamp(t, 0.0, 1.0);
                outPt = Point2D(p1.x + tClamped * (p2.x - p1.x), p1.y + tClamped * (p2.y - p1.y));
                return true;
            }
        } else {
            if (t > eps && t < 1.0 - eps && u > eps && u < 1.0 - eps) {
                outPt = Point2D(p1.x + t * (p2.x - p1.x), p1.y + t * (p2.y - p1.y));
                return true;
            }
        }
        return false;
    }

    // Parallel or colinear segments
    if (!includeEndpoints) return false;

    const double vx = p2.x - p1.x;
    const double vy = p2.y - p1.y;
    const double l2 = vx * vx + vy * vy;
    if (l2 < 1e-12) return false;

    const double invL = 1.0 / std::sqrt(l2);
    const double dist3 = std::abs((p3.x - p1.x) * vy - (p3.y - p1.y) * vx) * invL;
    const double dist4 = std::abs((p4.x - p1.x) * vy - (p4.y - p1.y) * vx) * invL;

    if (dist3 <= tolerance && dist4 <= tolerance) {
        const double t3 = ((p3.x - p1.x) * vx + (p3.y - p1.y) * vy) / l2;
        const double t4 = ((p4.x - p1.x) * vx + (p4.y - p1.y) * vy) / l2;
        const double tMin = std::min(t3, t4);
        const double tMax = std::max(t3, t4);
        const double oStart = std::max(0.0, tMin);
        const double oEnd = std::min(1.0, tMax);
        if (oEnd > oStart + 1e-4) {
            const double tMid = 0.5 * (oStart + oEnd);
            outPt = Point2D(p1.x + tMid * vx, p1.y + tMid * vy);
            return true;
        }
    }

    return false;
}

struct SampledSegment {
    Point2D p1;
    Point2D p2;
    size_t spanIndex{0};
    size_t subIndex{0};
};

std::vector<SampledSegment> samplePolylineSpans(const Polyline& poly, double tolerance = 0.02) {
    std::vector<SampledSegment> result;
    const size_t n = poly.pointCount();
    if (n < 2) return result;
    const size_t segCount = poly.isClosed() ? n : (n - 1);

    for (size_t i = 0; i < segCount; ++i) {
        const auto& n0 = poly.nodeAt(i);
        const auto& n1 = poly.nodeAt((i + 1) % n);

        const bool isBezier = (n0.hasHandleOut || n1.hasHandleIn);
        const bool isArc = (!isBezier && n0.outgoingSpan == SegmentType::Arc && std::abs(n0.bulge) > 1e-9);

        if (isBezier) {
            Point2D cp0 = n0.hasHandleOut ? n0.handleOut : n0.point;
            Point2D cp1 = n1.hasHandleIn ? n1.handleIn : n1.point;
            CubicBezier cb(n0.point, cp0, cp1, n1.point);
            std::vector<Point2D> pts = cb.tessellate(std::max(0.005, tolerance));
            if (pts.size() >= 2) {
                for (size_t k = 0; k + 1 < pts.size(); ++k) {
                    result.push_back({pts[k], pts[k + 1], i, k});
                }
            } else {
                result.push_back({n0.point, n1.point, i, 0});
            }
        } else if (isArc) {
            Point2D center;
            double radius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (Polyline::arcFromBulge(n0.point, n1.point, n0.bulge, center, radius, startAngle, sweep) && radius > 1e-6) {
                const double arcLen = std::abs(sweep) * radius;
                int steps = std::clamp(static_cast<int>(std::ceil(arcLen / (tolerance * 5.0))), 8, 128);
                const double dAngle = sweep / steps;
                Point2D prevPt = n0.point;
                for (int s = 1; s <= steps; ++s) {
                    const double ang = startAngle + s * dAngle;
                    Point2D currPt = (s == steps) ? n1.point : Point2D(center.x + radius * std::cos(ang), center.y + radius * std::sin(ang));
                    result.push_back({prevPt, currPt, i, static_cast<size_t>(s - 1)});
                    prevPt = currPt;
                }
            } else {
                result.push_back({n0.point, n1.point, i, 0});
            }
        } else {
            result.push_back({n0.point, n1.point, i, 0});
        }
    }
    return result;
}

} // namespace

bool VectorDoctor::arePolylinesDuplicate(const Polyline& a, const Polyline& b, double tolerance) {
    if (a.isClosed() != b.isClosed()) return false;
    const size_t nA = a.pointCount();
    const size_t nB = b.pointCount();
    if (nA < 2 || nB < 2) return false;

    const auto bboxA = a.boundingBox();
    const auto bboxB = b.boundingBox();
    if (!bboxA.isValid || !bboxB.isValid) return false;
    const double tolBBox = std::max(tolerance, 0.05);
    if (std::abs(bboxA.minPoint.x - bboxB.minPoint.x) > tolBBox ||
        std::abs(bboxA.minPoint.y - bboxB.minPoint.y) > tolBBox ||
        std::abs(bboxA.maxPoint.x - bboxB.maxPoint.x) > tolBBox ||
        std::abs(bboxA.maxPoint.y - bboxB.maxPoint.y) > tolBBox) {
        return false;
    }

    if (nA == nB) {
        bool matchForward = true;
        for (size_t k = 0; k < nA; ++k) {
            if (a.nodeAt(k).point.distanceTo(b.nodeAt(k).point) > tolerance) {
                matchForward = false;
                break;
            }
        }
        if (matchForward) return true;

        bool matchReverse = true;
        for (size_t k = 0; k < nA; ++k) {
            if (a.nodeAt(k).point.distanceTo(b.nodeAt(nA - 1 - k).point) > tolerance) {
                matchReverse = false;
                break;
            }
        }
        if (matchReverse) return true;

        if (a.isClosed()) {
            for (size_t shift = 1; shift < nA; ++shift) {
                bool matchShiftFwd = true;
                for (size_t k = 0; k < nA; ++k) {
                    if (a.nodeAt(k).point.distanceTo(b.nodeAt((k + shift) % nA).point) > tolerance) {
                        matchShiftFwd = false;
                        break;
                    }
                }
                if (matchShiftFwd) return true;

                bool matchShiftRev = true;
                for (size_t k = 0; k < nA; ++k) {
                    if (a.nodeAt(k).point.distanceTo(b.nodeAt((nA + shift - k) % nA).point) > tolerance) {
                        matchShiftRev = false;
                        break;
                    }
                }
                if (matchShiftRev) return true;
            }
        }
    }

    return false;
}

DiagnosticReport VectorDoctor::diagnose(const Polyline& poly, double tolerance) {
    DiagnosticReport report;
    const size_t count = poly.pointCount();
    if (count < 2) return report;

    // Check Open Endpoints
    if (!poly.isClosed()) {
        report.isOpen = true;
        const Point2D start = poly.nodeAt(0).point;
        const Point2D end = poly.nodeAt(count - 1).point;
        const double gap = start.distanceTo(end);
        report.openEndpoints.push_back(OpenEndpointInfo{0, start, end, gap});
        report.hasIssues = true;
    }

    // Check Duplicate Nodes & Zero-length segments
    for (size_t i = 0; i < count; ++i) {
        size_t nextIdx = (i + 1) % count;
        if (!poly.isClosed() && nextIdx == 0) continue;

        double dist = poly.nodeAt(i).point.distanceTo(poly.nodeAt(nextIdx).point);
        if (dist <= tolerance) {
            report.duplicateNodes.push_back(DuplicateNodeInfo{
                0, static_cast<int>(i), static_cast<int>(nextIdx), poly.nodeAt(i).point
            });
            report.zeroLengthSegments.push_back(poly.nodeAt(i).point);
            report.hasIssues = true;
        }
    }

    // Check Self-Intersections using high-precision curve span sampling
    const size_t segCount = poly.isClosed() ? count : (count - 1);
    const auto sampled = samplePolylineSpans(poly, std::max(0.01, tolerance));
    for (size_t i = 0; i < sampled.size(); ++i) {
        const auto& s1 = sampled[i];
        for (size_t j = i + 1; j < sampled.size(); ++j) {
            const auto& s2 = sampled[j];

            if (s1.spanIndex == s2.spanIndex) {
                if (s2.subIndex <= s1.subIndex + 1) continue;
            } else if (s2.spanIndex == s1.spanIndex + 1) {
                if (s1.p2.distanceTo(s2.p1) < 1e-5) continue;
            } else if (poly.isClosed() && s1.spanIndex == 0 && s2.spanIndex == segCount - 1) {
                if (s1.p1.distanceTo(s2.p2) < 1e-5) continue;
            }

            Point2D interPt;
            if (findIntersection(s1.p1, s1.p2, s2.p1, s2.p2, interPt)) {
                bool alreadyExists = false;
                for (const auto& existing : report.selfIntersections) {
                    if (existing.location.distanceTo(interPt) < std::max(0.05, tolerance * 2.0)) {
                        alreadyExists = true;
                        break;
                    }
                }
                if (!alreadyExists) {
                    report.selfIntersections.push_back(SelfIntersectionInfo{
                        0, interPt, static_cast<int>(s1.spanIndex), static_cast<int>(s2.spanIndex)
                    });
                    report.hasIssues = true;
                }
            }
        }
    }

    return report;
}

DiagnosticReport VectorDoctor::diagnoseLayer(const std::vector<Polyline>& paths, double tolerance) {
    DiagnosticReport totalReport;
    for (size_t pi = 0; pi < paths.size(); ++pi) {
        auto rep = diagnose(paths[pi], tolerance);
        if (rep.hasIssues) {
            totalReport.hasIssues = true;
            for (auto& ep : rep.openEndpoints) {
                ep.polylineIndex = static_cast<int>(pi);
                totalReport.openEndpoints.push_back(ep);
            }
            for (auto& dn : rep.duplicateNodes) {
                dn.polylineIndex = static_cast<int>(pi);
                totalReport.duplicateNodes.push_back(dn);
            }
            for (auto& si : rep.selfIntersections) {
                si.polylineIndex = static_cast<int>(pi);
                totalReport.selfIntersections.push_back(si);
            }
            for (auto& zl : rep.zeroLengthSegments) {
                totalReport.zeroLengthSegments.push_back(zl);
            }
        }
    }

    // Check duplicate coincident polylines across layer
    std::vector<bool> isDuplicate(paths.size(), false);
    for (size_t i = 0; i < paths.size(); ++i) {
        if (isDuplicate[i]) continue;
        for (size_t j = i + 1; j < paths.size(); ++j) {
            if (isDuplicate[j]) continue;
            if (arePolylinesDuplicate(paths[i], paths[j], tolerance)) {
                isDuplicate[j] = true;
                totalReport.hasIssues = true;
                Point2D repPt = paths[j].empty() ? Point2D{} : paths[j].nodeAt(0).point;
                totalReport.duplicateVectors.push_back(DuplicateVectorInfo{
                    static_cast<int>(i), static_cast<int>(j), repPt
                });
            }
        }
    }

    // Check intersections between pairs of distinct polylines
    for (size_t i = 0; i < paths.size(); ++i) {
        if (isDuplicate[i]) continue;
        const auto bbA = paths[i].boundingBox();
        if (!bbA.isValid) continue;

        for (size_t j = i + 1; j < paths.size(); ++j) {
            if (isDuplicate[j]) continue;
            const auto bbB = paths[j].boundingBox();
            if (!bbB.isValid) continue;

            if (bbA.minPoint.x > bbB.maxPoint.x + tolerance || bbB.minPoint.x > bbA.maxPoint.x + tolerance ||
                bbA.minPoint.y > bbB.maxPoint.y + tolerance || bbB.minPoint.y > bbA.maxPoint.y + tolerance) {
                continue;
            }

            const auto sampledA = samplePolylineSpans(paths[i], std::max(0.01, tolerance));
            const auto sampledB = samplePolylineSpans(paths[j], std::max(0.01, tolerance));

            for (const auto& s1 : sampledA) {
                for (const auto& s2 : sampledB) {
                    Point2D interPt;
                    if (findIntersection(s1.p1, s1.p2, s2.p1, s2.p2, interPt, true, tolerance)) {
                        // Skip if both paths are open, and intersection is only at their mutual tips
                        if (!paths[i].isClosed() && !paths[j].isClosed()) {
                            const bool s1End = (s1.p1.distanceTo(paths[i].nodeAt(0).point) < 1e-4 && s1.p1.distanceTo(interPt) < 1e-4) ||
                                               (s1.p2.distanceTo(paths[i].nodeAt(paths[i].pointCount() - 1).point) < 1e-4 && s1.p2.distanceTo(interPt) < 1e-4);
                            const bool s2End = (s2.p1.distanceTo(paths[j].nodeAt(0).point) < 1e-4 && s2.p1.distanceTo(interPt) < 1e-4) ||
                                               (s2.p2.distanceTo(paths[j].nodeAt(paths[j].pointCount() - 1).point) < 1e-4 && s2.p2.distanceTo(interPt) < 1e-4);
                            if (s1End && s2End) {
                                continue;
                            }
                        }

                        bool alreadyExists = false;
                        for (const auto& existing : totalReport.selfIntersections) {
                            if (existing.location.distanceTo(interPt) < std::max(0.05, tolerance * 2.0)) {
                                alreadyExists = true;
                                break;
                            }
                        }
                        if (!alreadyExists) {
                            totalReport.selfIntersections.push_back(SelfIntersectionInfo{
                                static_cast<int>(i), interPt, static_cast<int>(s1.spanIndex), static_cast<int>(s2.spanIndex)
                            });
                            totalReport.hasIssues = true;
                        }
                    }
                }
            }
        }
    }

    return totalReport;
}

std::vector<Polyline> VectorDoctor::deleteDuplicateVectors(const std::vector<Polyline>& paths, double tolerance, size_t* outDeletedCount) {
    std::vector<Polyline> result;
    result.reserve(paths.size());
    std::vector<bool> isDuplicate(paths.size(), false);

    size_t delCount = 0;
    for (size_t i = 0; i < paths.size(); ++i) {
        if (isDuplicate[i]) continue;
        for (size_t j = i + 1; j < paths.size(); ++j) {
            if (isDuplicate[j]) continue;
            if (arePolylinesDuplicate(paths[i], paths[j], tolerance)) {
                isDuplicate[j] = true;
                delCount++;
            }
        }
        result.push_back(paths[i]);
    }

    if (outDeletedCount) {
        *outDeletedCount = delCount;
    }
    return result;
}

Polyline VectorDoctor::removeDuplicates(const Polyline& poly, double tolerance) {
    const size_t count = poly.pointCount();
    if (count <= 1) return poly;

    Polyline result(poly.isClosed());
    result.addNode(poly.nodeAt(0));

    for (size_t i = 1; i < count; ++i) {
        const auto& node = poly.nodeAt(i);
        if (node.point.distanceTo(result.nodeAt(result.pointCount() - 1).point) > tolerance) {
            result.addNode(node);
        }
    }

    if (result.isClosed() && result.pointCount() > 2) {
        if (result.nodeAt(0).point.distanceTo(result.nodeAt(result.pointCount() - 1).point) <= tolerance) {
            result.nodes().pop_back();
        }
    }

    return result;
}

namespace {

void appendPolylineNodes(Polyline& p1, const Polyline& p2) {
    if (p2.empty()) return;
    if (p1.empty()) {
        p1 = p2;
        return;
    }

    // Seam node: merge p2[0] into p1.back() without creating duplicate coincident points
    auto& seamNode = p1.nodeAt(p1.pointCount() - 1);
    const auto& p2First = p2.nodeAt(0);

    seamNode.outgoingSpan = p2First.outgoingSpan;
    seamNode.bulge = p2First.bulge;
    seamNode.handleOut = p2First.handleOut;
    seamNode.hasHandleOut = p2First.hasHandleOut;

    // Append subsequent nodes
    for (size_t k = 1; k < p2.pointCount(); ++k) {
        p1.addNode(p2.nodeAt(k));
    }
}

} // namespace

std::vector<Polyline> VectorDoctor::autoJoin(const std::vector<Polyline>& paths, double tolerance) {
    std::vector<Polyline> workPool = paths;
    bool changed = true;

    while (changed) {
        changed = false;
        for (size_t i = 0; i < workPool.size() && !changed; ++i) {
            auto& p1 = workPool[i];
            if (p1.empty()) continue;

            // Self-close check: if endpoints meet, merge the duplicate end node into start node
            if (!p1.isClosed() && p1.pointCount() >= 3) {
                if (p1.nodeAt(0).point.distanceTo(p1.nodeAt(p1.pointCount() - 1).point) <= tolerance) {
                    auto& firstNode = p1.nodeAt(0);
                    const auto& lastNode = p1.nodeAt(p1.pointCount() - 1);
                    if (lastNode.hasHandleIn) {
                        firstNode.handleIn = lastNode.handleIn;
                        firstNode.hasHandleIn = true;
                    }
                    p1.nodes().pop_back();
                    p1.setClosed(true);
                    changed = true;
                    break;
                }
            }

            if (p1.isClosed()) continue;

            for (size_t j = i + 1; j < workPool.size(); ++j) {
                auto& p2 = workPool[j];
                if (p2.empty() || p2.isClosed()) continue;

                Point2D s1 = p1.nodeAt(0).point;
                Point2D e1 = p1.nodeAt(p1.pointCount() - 1).point;
                Point2D s2 = p2.nodeAt(0).point;
                Point2D e2 = p2.nodeAt(p2.pointCount() - 1).point;

                if (e1.distanceTo(s2) <= tolerance) {
                    appendPolylineNodes(p1, p2);
                    workPool.erase(workPool.begin() + j);
                    changed = true;
                    break;
                } else if (e1.distanceTo(e2) <= tolerance) {
                    p2.reverse();
                    appendPolylineNodes(p1, p2);
                    workPool.erase(workPool.begin() + j);
                    changed = true;
                    break;
                } else if (s1.distanceTo(e2) <= tolerance) {
                    appendPolylineNodes(p2, p1);
                    workPool[i] = std::move(p2);
                    workPool.erase(workPool.begin() + j);
                    changed = true;
                    break;
                } else if (s1.distanceTo(s2) <= tolerance) {
                    p1.reverse();
                    appendPolylineNodes(p1, p2);
                    workPool.erase(workPool.begin() + j);
                    changed = true;
                    break;
                }
            }
        }
    }

    return workPool;
}

std::vector<Polyline> VectorDoctor::resolveSelfIntersections(const Polyline& poly) {
    if (!poly.isClosed() || poly.pointCount() < 4) {
        return {poly};
    }
    return ClipperEngine::booleanOperation({poly}, {}, BooleanOp::Union, FillRule::NonZero);
}

std::vector<Polyline> VectorDoctor::repair(const Polyline& poly, const RepairOptions& options) {
    Polyline cleaned = poly;
    if (options.removeDuplicates) {
        cleaned = removeDuplicates(cleaned, options.tolerance);
    }

    std::vector<Polyline> result;
    if (options.resolveSelfIntersections && cleaned.isClosed()) {
        result = resolveSelfIntersections(cleaned);
    } else {
        result = {cleaned};
    }

    if (options.autoJoinEndpoints) {
        result = autoJoin(result, options.tolerance);
    }

    return result;
}

std::vector<Polyline> VectorDoctor::repairLayer(const std::vector<Polyline>& paths, const RepairOptions& options) {
    std::vector<Polyline> step1;
    step1.reserve(paths.size());

    for (const auto& poly : paths) {
        auto rep = repair(poly, options);
        step1.insert(step1.end(), rep.begin(), rep.end());
    }

    if (options.autoJoinEndpoints) {
        return autoJoin(step1, options.tolerance);
    }

    return step1;
}

} // namespace degmill::geometry
