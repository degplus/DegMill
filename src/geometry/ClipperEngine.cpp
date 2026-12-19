// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ClipperEngine.hpp"
#include "ArcFitter.hpp"
#include "ArcOffsetEngine.hpp"
#include "BezierCurve.hpp"
#include "VectorDoctor.hpp"
#include "clipper2/clipper.h"
#include <cmath>
#include <algorithm>

namespace degmill::geometry {

namespace {

// Remove self-intersection loops of an open polyline (e.g. concave side
// of curves where curvature radius < delta). Injects the exact intersection
// point as a sharp vertex (CAD/CAM semantics: collapsed regions form sharp corners).

Polyline filletMiterPolygon(const Polyline& poly, double R, bool isOutwardOffset) {
    const size_t n = poly.pointCount();
    if (n < 3) return poly;
    Polyline result(true);

    const double area = poly.signedArea();
    const double sign = (area < 0.0) ? -1.0 : 1.0;

    for (size_t i = 0; i < n; ++i) {
        const size_t prevIdx = (i + n - 1) % n;
        const size_t nextIdx = (i + 1) % n;
        const Point2D pPrev = poly.nodeAt(prevIdx).point;
        const Point2D M     = poly.nodeAt(i).point;
        const Point2D pNext = poly.nodeAt(nextIdx).point;

        const Point2D vIn  = M - pPrev;
        const Point2D vOut = pNext - M;
        const double lenIn  = vIn.length();
        const double lenOut = vOut.length();
        if (lenIn < 1e-6 || lenOut < 1e-6) {
            result.addNode(Node2D(M, NodeType::Corner));
            continue;
        }

        const Point2D dIn  = vIn / lenIn;
        const Point2D dOut = vOut / lenOut;

        const double cross = dIn.x * dOut.y - dIn.y * dOut.x;
        const double dot   = std::clamp(dIn.x * dOut.x + dIn.y * dOut.y, -1.0, 1.0);
        const double theta = std::acos(dot);

        const bool isConvex = (cross * sign > 0.0);
        const bool shouldRound = isOutwardOffset ? isConvex : (!isConvex);

        const double setback = R * std::tan(theta * 0.5);

        if (shouldRound && theta > 0.02 && setback > 1e-4 && setback < lenIn * 0.99 && setback < lenOut * 0.99) {
            const Point2D pStart = M - dIn * setback;
            const Point2D pEnd   = M + dOut * setback;

            const double b = (cross > 0.0 ? 1.0 : -1.0) * std::tan(theta * 0.25);

            Node2D nStart(pStart, NodeType::Corner, SegmentType::Arc, b);
            Node2D nEnd(pEnd, NodeType::Corner, SegmentType::Line, 0.0);

            result.addNode(nStart);
            result.addNode(nEnd);
        } else {
            result.addNode(Node2D(M, NodeType::Corner));
        }
    }

    return result;
}

Clipper2Lib::PathD polylineToPathD(const Polyline& poly) {
    Clipper2Lib::PathD path;
    const size_t count = poly.pointCount();
    if (count == 0) return path;

    for (size_t i = 0; i < count; ++i) {
        const auto& nA = poly.nodeAt(i);
        const size_t nextIdx = (i + 1) % count;
        const auto& nB = poly.nodeAt(nextIdx);

        if (i + 1 < count || poly.isClosed()) {
            if (nA.outgoingSpan == SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
                const auto beziers = Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
                for (const auto& bez : beziers) {
                    CubicBezier cb(bez.p0, bez.p1, bez.p2, bez.p3);
                    auto pts = cb.tessellate(0.01);
                    for (size_t k = 0; k + 1 < pts.size(); ++k) {
                        path.push_back(Clipper2Lib::PointD(pts[k].x, pts[k].y));
                    }
                }
                continue;
            }
            if (nA.hasHandleOut || nB.hasHandleIn) {
                Point2D hA = nA.hasHandleOut ? nA.handleOut : nA.point;
                Point2D hB = nB.hasHandleIn ? nB.handleIn : nB.point;
                CubicBezier bez(nA.point, hA, hB, nB.point);
                auto pts = bez.tessellate(0.01);
                for (size_t k = 0; k + 1 < pts.size(); ++k) {
                    path.push_back(Clipper2Lib::PointD(pts[k].x, pts[k].y));
                }
                continue;
            }
        }
        path.push_back(Clipper2Lib::PointD(nA.point.x, nA.point.y));
    }
    return path;
}

Clipper2Lib::PathsD polylinesToPathsD(const std::vector<Polyline>& polylines) {
    Clipper2Lib::PathsD paths;
    paths.reserve(polylines.size());
    for (const auto& poly : polylines) {
        if (!poly.empty()) {
            paths.push_back(polylineToPathD(poly));
        }
    }
    return paths;
}

std::vector<Polyline> pathsDToPolylines(const Clipper2Lib::PathsD& paths, bool isClosed) {
    std::vector<Polyline> result;
    result.reserve(paths.size());
    for (const auto& path : paths) {
        if (path.empty()) continue;
        Polyline poly(isClosed);
        for (const auto& pt : path) {
            poly.addPoint(pt.x, pt.y);
        }
        result.push_back(poly);
    }
    return result;
}

Clipper2Lib::ClipType toClipperClipType(BooleanOp op) {
    switch (op) {
    case BooleanOp::Union: return Clipper2Lib::ClipType::Union;
    case BooleanOp::Difference: return Clipper2Lib::ClipType::Difference;
    case BooleanOp::Intersection: return Clipper2Lib::ClipType::Intersection;
    case BooleanOp::Xor: return Clipper2Lib::ClipType::Xor;
    }
    return Clipper2Lib::ClipType::Union;
}

Clipper2Lib::FillRule toClipperFillRule(FillRule rule) {
    switch (rule) {
    case FillRule::EvenOdd: return Clipper2Lib::FillRule::EvenOdd;
    case FillRule::NonZero: return Clipper2Lib::FillRule::NonZero;
    case FillRule::Positive: return Clipper2Lib::FillRule::Positive;
    case FillRule::Negative: return Clipper2Lib::FillRule::Negative;
    }
    return Clipper2Lib::FillRule::NonZero;
}

} // namespace

std::vector<Polyline> ClipperEngine::booleanOperation(
    const std::vector<Polyline>& subjects,
    const std::vector<Polyline>& clips,
    BooleanOp op,
    FillRule rule
) {
    auto subjPaths = polylinesToPathsD(subjects);
    auto clipPaths = polylinesToPathsD(clips);

    Clipper2Lib::PathsD solution = Clipper2Lib::BooleanOp(
        toClipperClipType(op),
        toClipperFillRule(rule),
        subjPaths,
        clipPaths,
        4
    );

    std::vector<Polyline> rawPolys = pathsDToPolylines(solution, true);
    std::vector<Polyline> result;
    result.reserve(rawPolys.size());

    const bool anyInputHasCurves = std::any_of(subjects.begin(), subjects.end(), [](const Polyline& p){ return p.hasCurves(); }) ||
                                   std::any_of(clips.begin(), clips.end(), [](const Polyline& p){ return p.hasCurves(); });

    for (auto& rawPoly : rawPolys) {
        if (rawPoly.pointCount() < 3) continue;

        // 1. Sanitize raw Clipper output: eliminate any micro-distance coincident nodes
        Polyline poly = VectorDoctor::removeDuplicates(rawPoly, 1e-4);
        if (poly.pointCount() < 3) continue;

        if (anyInputHasCurves) {
            // 2. Reconstruct exact G2/G3 circular arcs (bulge) while preserving sharp corners
            poly = ArcFitter::fitArcs(poly, 0.010, true, 30.0);

            // 3. Topology sanitization: remove residual coincident/near-coincident nodes at seams
            poly = VectorDoctor::removeDuplicates(poly, 1e-4);
        } else {
            // Pure straight shapes: collapse redundant collinear vertices
            poly = ArcFitter::fitArcs(poly, 0.010, true, 1.0);
            poly = VectorDoctor::removeDuplicates(poly, 1e-4);
        }

        // A closed lens (e.g. overlap of two circles) is legitimately made of just two arc nodes
        const bool isArcLens = poly.pointCount() == 2 && poly.hasCurves();
        if (poly.pointCount() >= 3 || isArcLens) {
            result.push_back(std::move(poly));
        }
    }

    return result;
}

Polyline ClipperEngine::offsetOpenPolyline(
    const Polyline& poly,
    double delta,
    JoinType joinType,
    double miterLimit,
    double arcTolerance
) {
    if (poly.pointCount() < 2 || std::abs(delta) < 1e-9) {
        return poly;
    }

    Polyline openPoly = poly;
    openPoly.setClosed(false);
    return ArcOffsetEngine::offsetPolyline(openPoly, delta, joinType, miterLimit, arcTolerance);
}

std::vector<Polyline> ClipperEngine::offset(
    const std::vector<Polyline>& polylines,
    double delta,
    JoinType joinType,
    double miterLimit,
    double arcTolerance
) {
    if (std::abs(delta) < 1e-9) {
        return polylines;
    }

    std::vector<Polyline> result;

    // 0. Compute nesting depth for each closed polyline among all input polylines
    // Even depth (0, 2...): outer boundaries/islands (effective delta = delta)
    // Odd depth (1, 3...): inner holes/miolos (effective delta = -delta)
    std::vector<double> effectiveDeltas(polylines.size(), delta);
    for (size_t i = 0; i < polylines.size(); ++i) {
        if (!polylines[i].isClosed() || polylines[i].pointCount() <= 2) continue;
        const auto bboxI = polylines[i].boundingBox();
        const auto testPt = polylines[i].nodeAt(0).point;
        int depth = 0;

        for (size_t j = 0; j < polylines.size(); ++j) {
            if (i == j || !polylines[j].isClosed() || polylines[j].pointCount() <= 2) continue;
            const auto bboxJ = polylines[j].boundingBox();
            if (bboxJ.contains(bboxI.minPoint) && bboxJ.contains(bboxI.maxPoint)) {
                if (polylines[j].containsPoint(testPt)) {
                    depth++;
                }
            }
        }
        if (depth % 2 != 0) {
            effectiveDeltas[i] = -delta;
        }
    }

    struct PolyTask {
        Polyline poly;
        double deltaVal{0.0};
    };
    std::vector<PolyTask> pureClosedTasks;
    std::vector<PolyTask> curvedClosedTasks;

    for (size_t i = 0; i < polylines.size(); ++i) {
        const auto& poly = polylines[i];
        const double curDelta = effectiveDeltas[i];

        if (poly.isClosed() && poly.pointCount() > 2) {
            if (poly.hasCurves()) {
                curvedClosedTasks.push_back({poly, curDelta});
            } else {
                pureClosedTasks.push_back({poly, curDelta});
            }
        } else {
            result.push_back(offsetOpenPolyline(poly, curDelta, joinType, miterLimit, arcTolerance));
        }
    }

    // 1. Pure straight polygons (e.g. star, rectangle, triangle, CAD polygons):
    // Use Clipper2 (InflatePaths) for exact CAD/CAM polygon offset.
    // Retains 100% straight lines, handles acute collapsing corners as sharp acute
    // intersections (CAD/CAM semantics), and formats round corners as exact cubic Bezier arcs (kappa).
    if (!pureClosedTasks.empty()) {
        const Clipper2Lib::JoinType cJoin = (joinType == JoinType::Square)
            ? Clipper2Lib::JoinType::Square
            : Clipper2Lib::JoinType::Miter;

        for (const auto& task : pureClosedTasks) {
            const auto& poly = task.poly;
            const double curDelta = task.deltaVal;
            const bool wasClockwise = poly.isClockwise();
            Clipper2Lib::PathD path;
            path.reserve(poly.pointCount());
            for (size_t i = 0; i < poly.pointCount(); ++i) {
                path.emplace_back(poly.nodeAt(i).point.x, poly.nodeAt(i).point.y);
            }
            if (wasClockwise) {
                std::reverse(path.begin(), path.end());
            }
            Clipper2Lib::PathsD paths = {path};
            Clipper2Lib::PathsD solution = Clipper2Lib::InflatePaths(
                paths, curDelta, cJoin, Clipper2Lib::EndType::Polygon, miterLimit, 4, 0.01
            );

            for (const auto& solPath : solution) {
                if (solPath.size() < 3) continue;
                Polyline p(true);
                for (const auto& pt : solPath) {
                    p.addPoint(pt.x, pt.y);
                }
                if (joinType == JoinType::Round) {
                    p = filletMiterPolygon(p, std::abs(curDelta), curDelta > 0.0);
                }
                if (wasClockwise && !p.isClockwise()) {
                    p.reverse();
                }
                result.push_back(p);
            }
        }
    }

    // 2. Closed polylines with curves (e.g. organic shapes, Beziers):
    // Use Clipper2 (InflatePaths) on the discretized contour with sub-micron precision,
    // followed by ArcFitter::fitArcs to reconstruct exact native G2/G3 circular arcs (bulge).
    if (!curvedClosedTasks.empty()) {
        const Clipper2Lib::JoinType cJoin = (joinType == JoinType::Square)
            ? Clipper2Lib::JoinType::Square
            : (joinType == JoinType::Miter ? Clipper2Lib::JoinType::Miter : Clipper2Lib::JoinType::Round);

        for (const auto& task : curvedClosedTasks) {
            const auto& poly = task.poly;
            const double curDelta = task.deltaVal;
            Clipper2Lib::PathD path = polylineToPathD(poly);
            if (path.size() < 3) continue;

            const bool wasNegative = !Clipper2Lib::IsPositive(path);
            if (wasNegative) {
                std::reverse(path.begin(), path.end());
            }

            Clipper2Lib::PathsD paths = {path};
            Clipper2Lib::PathsD solution = Clipper2Lib::InflatePaths(
                paths, curDelta, cJoin, Clipper2Lib::EndType::Polygon, miterLimit, 4, arcTolerance
            );

            for (const auto& solPath : solution) {
                if (solPath.size() < 3) continue;
                std::vector<Point2D> pts;
                pts.reserve(solPath.size());
                for (const auto& pt : solPath) {
                    pts.emplace_back(pt.x, pt.y);
                }

                Polyline p = ArcFitter::fitArcs(pts, true, arcTolerance);

                if (wasNegative) {
                    p.reverse();
                }
                result.push_back(p);
            }
        }
    }

    return result;
}

std::vector<Polyline> ClipperEngine::offsetBothSides(
    const std::vector<Polyline>& polylines,
    double delta,
    JoinType joinType,
    double miterLimit,
    double arcTolerance
) {
    std::vector<Polyline> result;
    const double absDelta = std::abs(delta);
    if (absDelta < 1e-9) return polylines;

    for (const auto& poly : polylines) {
        if (poly.isClosed() && poly.pointCount() > 2) {
            auto out = offset({poly}, absDelta, joinType, miterLimit, arcTolerance);
            auto in = offset({poly}, -absDelta, joinType, miterLimit, arcTolerance);
            result.insert(result.end(), out.begin(), out.end());
            result.insert(result.end(), in.begin(), in.end());
        } else {
            auto right = offsetOpenPolyline(poly, absDelta, joinType, miterLimit, arcTolerance);
            auto left  = offsetOpenPolyline(poly, -absDelta, joinType, miterLimit, arcTolerance);
            result.push_back(right);
            result.push_back(left);
        }
    }
    return result;
}

std::pair<std::vector<Polyline>, std::vector<Polyline>> ClipperEngine::slice(
    const Polyline& subject,
    const Polyline& cutLine
) {
    if (cutLine.pointCount() < 2 || subject.empty()) {
        return {{subject}, {}};
    }

    BoundingBox2D bbox = subject.boundingBox();
    Point2D c = bbox.center();

    Point2D p1 = cutLine.nodeAt(0).point;
    Point2D p2 = cutLine.nodeAt(cutLine.pointCount() - 1).point;
    Point2D dir = p2 - p1;
    double dLen = dir.length();
    if (dLen < 1e-9) {
        return {{subject}, {}};
    }
    dir = dir / dLen;
    Point2D norm(-dir.y, dir.x);

    // Project bbox center onto the infinite line through p1 and p2
    const double tProj = (c.x - p1.x) * dir.x + (c.y - p1.y) * dir.y;
    const Point2D pProj(p1.x + dir.x * tProj, p1.y + dir.y * tProj);

    const double span = std::max(bbox.width(), bbox.height()) * 10.0 + 1000.0;
    Point2D e1 = pProj - dir * span;
    Point2D e2 = pProj + dir * span;

    // Half plane 1 (positive norm side)
    Polyline hp1(true);
    hp1.addPoint(e1);
    hp1.addPoint(e2);
    hp1.addPoint(e2 + norm * span);
    hp1.addPoint(e1 + norm * span);

    // Half plane 2 (negative norm side)
    Polyline hp2(true);
    hp2.addPoint(e1);
    hp2.addPoint(e1 - norm * span);
    hp2.addPoint(e2 - norm * span);
    hp2.addPoint(e2);

    if (subject.isClosed()) {
        auto left = booleanOperation({subject}, {hp1}, BooleanOp::Intersection);
        auto right = booleanOperation({subject}, {hp2}, BooleanOp::Intersection);
        return {left, right};
    } else {
        auto subjPaths = polylinesToPathsD({subject});
        auto hp1Paths = polylinesToPathsD({hp1});
        auto hp2Paths = polylinesToPathsD({hp2});

        Clipper2Lib::ClipperD c1;
        c1.AddOpenSubject(subjPaths);
        c1.AddClip(hp1Paths);
        Clipper2Lib::PathsD open1, closedDummy1;
        c1.Execute(Clipper2Lib::ClipType::Intersection, Clipper2Lib::FillRule::NonZero, closedDummy1, open1);

        Clipper2Lib::ClipperD c2;
        c2.AddOpenSubject(subjPaths);
        c2.AddClip(hp2Paths);
        Clipper2Lib::PathsD open2, closedDummy2;
        c2.Execute(Clipper2Lib::ClipType::Intersection, Clipper2Lib::FillRule::NonZero, closedDummy2, open2);

        auto left = pathsDToPolylines(open1, false);
        auto right = pathsDToPolylines(open2, false);
        return {left, right};
    }
}

std::pair<std::vector<Polyline>, std::vector<Polyline>> ClipperEngine::slice(
    const Polyline& subject,
    const Point2D& p1,
    const Point2D& p2
) {
    Polyline cutLine(false);
    cutLine.addPoint(p1);
    cutLine.addPoint(p2);
    return slice(subject, cutLine);
}

std::vector<Polyline> ClipperEngine::clipToBoundary(
    const std::vector<Polyline>& subjects,
    const Polyline& boundary,
    bool keepInside
) {
    if (boundary.empty() || !boundary.isClosed() || subjects.empty()) {
        return subjects;
    }

    std::vector<Polyline> closedSubjects;
    std::vector<Polyline> openSubjects;
    for (const auto& s : subjects) {
        if (s.empty()) continue;
        if (s.isClosed()) {
            closedSubjects.push_back(s);
        } else {
            openSubjects.push_back(s);
        }
    }

    std::vector<Polyline> result;

    if (!closedSubjects.empty()) {
        BooleanOp op = keepInside ? BooleanOp::Intersection : BooleanOp::Difference;
        auto closedRes = booleanOperation(closedSubjects, {boundary}, op);
        for (auto& p : closedRes) {
            result.push_back(std::move(p));
        }
    }

    if (!openSubjects.empty()) {
        Clipper2Lib::ClipperD clipper;
        clipper.AddOpenSubject(polylinesToPathsD(openSubjects));
        clipper.AddClip(polylinesToPathsD({boundary}));
        Clipper2Lib::PathsD openSol, closedDummy;
        Clipper2Lib::ClipType op = keepInside ? Clipper2Lib::ClipType::Intersection : Clipper2Lib::ClipType::Difference;
        clipper.Execute(op, Clipper2Lib::FillRule::NonZero, closedDummy, openSol);
        auto openRes = pathsDToPolylines(openSol, false);
        for (auto& p : openRes) {
            result.push_back(std::move(p));
        }
    }

    return result;
}

bool ClipperEngine::hasIntersection(
    const std::vector<Polyline>& subjects,
    const std::vector<Polyline>& clips
) {
    if (subjects.empty() || clips.empty()) return false;
    auto subjPaths = polylinesToPathsD(subjects);
    auto clipPaths = polylinesToPathsD(clips);
    Clipper2Lib::PathsD solution = Clipper2Lib::Intersect(subjPaths, clipPaths, Clipper2Lib::FillRule::NonZero, 4);
    return !solution.empty();
}

bool ClipperEngine::isContainedIn(
    const Polyline& inner,
    const std::vector<Polyline>& boundary
) {
    if (boundary.empty() || inner.empty()) return false;

    const auto innerBox = inner.boundingBox();
    BoundingBox2D bBox;
    for (const auto& b : boundary) {
        bBox.expandToInclude(b.boundingBox());
    }
    if (innerBox.minPoint.x < bBox.minPoint.x - 1e-4 ||
        innerBox.minPoint.y < bBox.minPoint.y - 1e-4 ||
        innerBox.maxPoint.x > bBox.maxPoint.x + 1e-4 ||
        innerBox.maxPoint.y > bBox.maxPoint.y + 1e-4) {
        return false;
    }

    auto subjPaths = polylinesToPathsD({inner});
    auto clipPaths = polylinesToPathsD(boundary);
    Clipper2Lib::PathsD diff = Clipper2Lib::Difference(subjPaths, clipPaths, Clipper2Lib::FillRule::NonZero, 4);
    return diff.empty();
}

bool ClipperEngine::checkCollision(
    const Polyline& cand,
    const std::vector<Polyline>& obstacles,
    double clearance
) {
    if (obstacles.empty()) return false;

    const BoundingBox2D candBox = cand.boundingBox().pad(clearance * 0.5);

    Polyline normCand = cand;
    if (normCand.isClockwise()) normCand.reverse();

    auto subjPaths = polylinesToPathsD({normCand});
    if (subjPaths.empty()) return false;

    Clipper2Lib::PathsD testSubjectPaths;
    if (clearance > 1e-4) {
        testSubjectPaths = Clipper2Lib::InflatePaths(
            subjPaths, clearance, Clipper2Lib::JoinType::Round, Clipper2Lib::EndType::Polygon, 2.0, 4, 0.01
        );
    } else {
        testSubjectPaths = subjPaths;
    }

    for (const auto& obs : obstacles) {
        const BoundingBox2D obsBox = obs.boundingBox().pad(clearance * 0.5);
        if (!candBox.intersects(obsBox)) {
            continue;
        }

        Polyline normObs = obs;
        if (normObs.isClockwise()) normObs.reverse();
        auto clipPaths = polylinesToPathsD({normObs});

        Clipper2Lib::PathsD inter = Clipper2Lib::Intersect(testSubjectPaths, clipPaths, Clipper2Lib::FillRule::NonZero, 4);
        if (!inter.empty()) return true;
    }
    return false;
}

} // namespace degmill::geometry
