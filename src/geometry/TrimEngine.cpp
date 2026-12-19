// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "TrimEngine.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace degmill::geometry {

namespace {

constexpr double kDegenerateTol = 1e-7;
constexpr double kParamDedupeTol = 1e-4;
constexpr double kCrossingResidualTol = 1e-4;
constexpr double kTangentOverlapTol = 1e-3;
constexpr int kMaxSubdivDepth = 26;

double cross2D(const Point2D& a, const Point2D& b) noexcept {
    return a.x * b.y - a.y * b.x;
}

double lengthSq(const Point2D& p) noexcept {
    return p.x * p.x + p.y * p.y;
}

BoundingBox2D lineBBox(const Point2D& a, const Point2D& b) noexcept {
    return BoundingBox2D(
        std::min(a.x, b.x), std::min(a.y, b.y),
        std::max(a.x, b.x), std::max(a.y, b.y)
    );
}

bool bboxesOverlap(const BoundingBox2D& a, const BoundingBox2D& b, double pad = 1e-7) noexcept {
    if (!a.isValid || !b.isValid) return false;
    return !(a.maxPoint.x + pad < b.minPoint.x ||
             b.maxPoint.x + pad < a.minPoint.x ||
             a.maxPoint.y + pad < b.minPoint.y ||
             b.maxPoint.y + pad < a.minPoint.y);
}

double bboxMaxExtent(const BoundingBox2D& b) noexcept {
    if (!b.isValid) return 0.0;
    return std::max(b.width(), b.height());
}

TrimSpan makeLineSpan(const Point2D& a, const Point2D& b) noexcept {
    TrimSpan s;
    s.p0 = a;
    s.p1 = a;
    s.p2 = b;
    s.p3 = b;
    s.isCurve = false;
    s.bbox = lineBBox(a, b);
    return s;
}

TrimSpan makeCurveSpan(const Point2D& p0, const Point2D& p1, const Point2D& p2, const Point2D& p3) noexcept {
    TrimSpan s;
    s.p0 = p0;
    s.p1 = p1;
    s.p2 = p2;
    s.p3 = p3;
    s.isCurve = true;
    s.bbox = CubicBezier(p0, p1, p2, p3).exactBoundingBox();
    return s;
}

double distToChord(const Point2D& p, const Point2D& a, const Point2D& b) noexcept {
    const Point2D ab = b - a;
    const double lenSq = lengthSq(ab);
    if (lenSq < 1e-18) return p.distanceTo(a);
    const double t = std::clamp(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / lenSq, 0.0, 1.0);
    const Point2D proj(a.x + t * ab.x, a.y + t * ab.y);
    return p.distanceTo(proj);
}

double curveFlatness(const TrimSpan& s) noexcept {
    if (!s.isCurve) return 0.0;
    return std::max(distToChord(s.p1, s.p0, s.p3), distToChord(s.p2, s.p0, s.p3));
}

bool intersectChords(
    const Point2D& a0,
    const Point2D& a1,
    const Point2D& b0,
    const Point2D& b1,
    double& outU,
    double& outV,
    double slack = 1e-9
) noexcept {
    const Point2D dA = a1 - a0;
    const Point2D dB = b1 - b0;
    const double denom = cross2D(dA, dB);
    if (std::abs(denom) <= 1e-12) {
        return false;
    }
    const Point2D r = b0 - a0;
    const double u = cross2D(r, dB) / denom;
    const double v = cross2D(r, dA) / denom;
    if (u >= -slack && u <= 1.0 + slack && v >= -slack && v <= 1.0 + slack) {
        outU = std::clamp(u, 0.0, 1.0);
        outV = std::clamp(v, 0.0, 1.0);
        return true;
    }
    return false;
}

void collectCollinearLineHits(
    const TrimSpan& a,
    const TrimSpan& b,
    std::vector<std::pair<double, double>>& outHits
) {
    const Point2D dA = a.p3 - a.p0;
    const Point2D dB = b.p3 - b.p0;
    const double lenASq = lengthSq(dA);
    const double lenBSq = lengthSq(dB);
    if (lenASq <= 1e-14 || lenBSq <= 1e-14) return;

    auto projectOnto = [](const Point2D& pt, const Point2D& s0, const Point2D& d, double lenSq, double& outT) {
        const double perpDist = std::abs(cross2D(pt - s0, d)) / std::sqrt(lenSq);
        if (perpDist > 1e-6) return false;
        const double t = ((pt.x - s0.x) * d.x + (pt.y - s0.y) * d.y) / lenSq;
        if (t < -1e-6 || t > 1.0 + 1e-6) return false;
        outT = std::clamp(t, 0.0, 1.0);
        return true;
    };

    double u = 0.0, v = 0.0;
    if (projectOnto(b.p0, a.p0, dA, lenASq, u)) outHits.emplace_back(u, 0.0);
    if (projectOnto(b.p3, a.p0, dA, lenASq, u)) outHits.emplace_back(u, 1.0);
    if (projectOnto(a.p0, b.p0, dB, lenBSq, v)) outHits.emplace_back(0.0, v);
    if (projectOnto(a.p3, b.p0, dB, lenBSq, v)) outHits.emplace_back(1.0, v);
}

struct SubSpan {
    TrimSpan span;
    double t0{0.0};
    double t1{1.0};
};

std::pair<SubSpan, SubSpan> splitSubSpanHalf(const SubSpan& sub) noexcept {
    const double tMid = 0.5 * (sub.t0 + sub.t1);
    if (!sub.span.isCurve) {
        const Point2D mid = (sub.span.p0 + sub.span.p3) * 0.5;
        return {
            SubSpan{makeLineSpan(sub.span.p0, mid), sub.t0, tMid},
            SubSpan{makeLineSpan(mid, sub.span.p3), tMid, sub.t1}
        };
    }
    const auto [left, right] = sub.span.asBezier().subdivide(0.5);
    return {
        SubSpan{makeCurveSpan(left.p0, left.p1, left.p2, left.p3), sub.t0, tMid},
        SubSpan{makeCurveSpan(right.p0, right.p1, right.p2, right.p3), tMid, sub.t1}
    };
}

bool refineCrossingNewton(
    const TrimSpan& origA,
    const TrimSpan& origB,
    double& ta,
    double& tb,
    double taMin,
    double taMax,
    double tbMin,
    double tbMax
) noexcept {
    double curA = ta;
    double curB = tb;
    double bestDist = origA.pointAt(curA).distanceTo(origB.pointAt(curB));

    for (int iter = 0; iter < 6; ++iter) {
        const Point2D f = origA.pointAt(curA) - origB.pointAt(curB);
        if (f.length() < 1e-11) break;

        const Point2D dA = origA.derivativeAt(curA);
        const Point2D dB = origB.derivativeAt(curB);
        // Solve [dA, -dB] * [da, db]^T = -f
        const double det = -dA.x * dB.y + dA.y * dB.x;
        if (std::abs(det) <= 1e-14) break;

        const double da = (-(-f.x) * dB.y + (-f.y) * dB.x) / det;
        const double db = (dA.x * (-f.y) - dA.y * (-f.x)) / det;

        const double nextA = curA + da;
        const double nextB = curB + db;
        const double margin = 1e-4;
        if (nextA < taMin - margin || nextA > taMax + margin ||
            nextB < tbMin - margin || nextB > tbMax + margin) {
            break;
        }
        const double clampedA = std::clamp(nextA, 0.0, 1.0);
        const double clampedB = std::clamp(nextB, 0.0, 1.0);
        const double nextDist = origA.pointAt(clampedA).distanceTo(origB.pointAt(clampedB));
        if (nextDist <= bestDist) {
            curA = clampedA;
            curB = clampedB;
            bestDist = nextDist;
        } else {
            break;
        }
    }

    // Fallback for shallow crossings or tangent contact where Jacobian det is near zero
    if (bestDist > kCrossingResidualTol) {
        for (int iter = 0; iter < 8; ++iter) {
            const Point2D pB = origB.pointAt(curB);
            const Point2D fA = origA.pointAt(curA) - pB;
            const Point2D dA = origA.derivativeAt(curA);
            const double lenASq = lengthSq(dA);
            if (lenASq > 1e-16) {
                const double stepA = -(fA.x * dA.x + fA.y * dA.y) / lenASq;
                const double candA = std::clamp(curA + stepA, taMin, taMax);
                const double dCand = origA.pointAt(candA).distanceTo(pB);
                if (dCand < bestDist) {
                    curA = candA;
                    bestDist = dCand;
                }
            }

            const Point2D pA = origA.pointAt(curA);
            const Point2D fB = origB.pointAt(curB) - pA;
            const Point2D dB = origB.derivativeAt(curB);
            const double lenBSq = lengthSq(dB);
            if (lenBSq > 1e-16) {
                const double stepB = -(fB.x * dB.x + fB.y * dB.y) / lenBSq;
                const double candB = std::clamp(curB + stepB, tbMin, tbMax);
                const double dCand = pA.distanceTo(origB.pointAt(candB));
                if (dCand < bestDist) {
                    curB = candB;
                    bestDist = dCand;
                }
            }
            if (bestDist <= 1e-9) break;
        }
    }

    if (bestDist <= kTangentOverlapTol) {
        ta = curA;
        tb = curB;
        return true;
    }
    return false;
}

void collectCurveOverlapAndTangencyHits(
    const TrimSpan& a,
    const TrimSpan& b,
    std::vector<std::pair<double, double>>& outHits
) {
    if (!a.isCurve && !b.isCurve) return;
    if (!bboxesOverlap(a.bbox, b.bbox, kTangentOverlapTol)) return;

    // 1. Endpoint projections (T-junctions and coincident endpoints between curves/lines)
    for (double uEnd : {0.0, 1.0}) {
        const Point2D pt = a.pointAt(uEnd);
        const double v = b.nearestParameter(pt);
        if (pt.distanceTo(b.pointAt(v)) <= kTangentOverlapTol) {
            outHits.emplace_back(uEnd, v);
        }
    }
    for (double vEnd : {0.0, 1.0}) {
        const Point2D pt = b.pointAt(vEnd);
        const double u = a.nearestParameter(pt);
        if (pt.distanceTo(a.pointAt(u)) <= kTangentOverlapTol) {
            outHits.emplace_back(u, vEnd);
        }
    }

    // 2. Distance profile scan along primary span to capture tangencies & overlap boundaries
    auto scanProfile = [&outHits](const TrimSpan& primary, const TrimSpan& secondary, bool swapUV) {
        auto distAndOther = [&primary, &secondary](double u, double& outV) {
            const Point2D pt = primary.pointAt(u);
            outV = secondary.nearestParameter(pt);
            return pt.distanceTo(secondary.pointAt(outV));
        };

        constexpr int kSteps = 32;
        double uVals[kSteps + 1];
        double vVals[kSteps + 1];
        double dVals[kSteps + 1];
        for (int i = 0; i <= kSteps; ++i) {
            uVals[i] = static_cast<double>(i) / static_cast<double>(kSteps);
            dVals[i] = distAndOther(uVals[i], vVals[i]);
        }

        auto emitHit = [&outHits, swapUV](double u, double v) {
            if (swapUV) {
                outHits.emplace_back(v, u);
            } else {
                outHits.emplace_back(u, v);
            }
        };

        // 2a. Overlap entry/exit transitions (coincident <= kTangentOverlapTol to divergent)
        for (int i = 0; i < kSteps; ++i) {
            const bool inA = (dVals[i] <= kTangentOverlapTol);
            const bool inB = (dVals[i + 1] <= kTangentOverlapTol);
            if (inA == inB) continue;

            double lo = uVals[i];
            double hi = uVals[i + 1];
            double vBest = inA ? vVals[i] : vVals[i + 1];
            double uBest = inA ? lo : hi;
            for (int iter = 0; iter < 18; ++iter) {
                const double mid = 0.5 * (lo + hi);
                double vMid = 0.0;
                const double dMid = distAndOther(mid, vMid);
                const bool inMid = (dMid <= kTangentOverlapTol);
                if (inMid) {
                    uBest = mid;
                    vBest = vMid;
                }
                if (inMid == inA) {
                    lo = mid;
                } else {
                    hi = mid;
                }
            }
            emitHit(uBest, vBest);
        }

        // 2b. Local minima (tangency contacts and shallow-angle crossings)
        for (int i = 1; i < kSteps; ++i) {
            if (dVals[i] <= dVals[i - 1] && dVals[i] <= dVals[i + 1] && dVals[i] <= 0.25) {
                double lo = uVals[i - 1];
                double hi = uVals[i + 1];
                constexpr double kInvPhi = 0.6180339887498949;
                double x1 = hi - kInvPhi * (hi - lo);
                double x2 = lo + kInvPhi * (hi - lo);
                double v1 = 0.0, v2 = 0.0;
                double f1 = distAndOther(x1, v1);
                double f2 = distAndOther(x2, v2);
                for (int iter = 0; iter < 20; ++iter) {
                    if (f1 < f2) {
                        hi = x2;
                        x2 = x1; f2 = f1; v2 = v1;
                        x1 = hi - kInvPhi * (hi - lo);
                        f1 = distAndOther(x1, v1);
                    } else {
                        lo = x1;
                        x1 = x2; f1 = f2; v1 = v2;
                        x2 = lo + kInvPhi * (hi - lo);
                        f2 = distAndOther(x2, v2);
                    }
                }
                const double uBest = (f1 < f2) ? x1 : x2;
                const double vBest = (f1 < f2) ? v1 : v2;
                const double fBest = std::min(f1, f2);
                if (fBest <= kTangentOverlapTol) {
                    emitHit(uBest, vBest);
                }
            }
        }
    };

    scanProfile(a, b, false);
    scanProfile(b, a, true);
}

void deduplicateSpanHits(
    const TrimSpan& origA,
    const TrimSpan& origB,
    std::vector<std::pair<double, double>>& hits
) {
    if (hits.size() <= 1) return;
    std::vector<std::pair<double, double>> merged;
    merged.reserve(hits.size());
    for (const auto& h : hits) {
        bool foundCluster = false;
        for (auto& m : merged) {
            if (std::abs(h.first - m.first) <= kParamDedupeTol &&
                std::abs(h.second - m.second) <= kParamDedupeTol) {
                const double dNew = origA.pointAt(h.first).distanceTo(origB.pointAt(h.second));
                const double dOld = origA.pointAt(m.first).distanceTo(origB.pointAt(m.second));
                if (dNew < dOld) {
                    m = h;
                }
                foundCluster = true;
                break;
            }
        }
        if (!foundCluster) {
            merged.push_back(h);
        }
    }
    hits = std::move(merged);
}

void intersectSubSpansRecursive(
    const TrimSpan& origA,
    const TrimSpan& origB,
    const SubSpan& sa,
    const SubSpan& sb,
    int depth,
    std::vector<std::pair<double, double>>& outHits
) {
    if (outHits.size() >= 256) return;
    if (!bboxesOverlap(sa.span.bbox, sb.span.bbox, 1e-6)) return;

    const bool flatA = !sa.span.isCurve || curveFlatness(sa.span) <= 1e-6;
    const bool flatB = !sb.span.isCurve || curveFlatness(sb.span) <= 1e-6;

    if ((flatA && flatB) || depth >= kMaxSubdivDepth) {
        double u = 0.0, v = 0.0;
        if (intersectChords(sa.span.p0, sa.span.p3, sb.span.p0, sb.span.p3, u, v, 1e-3)) {
            double ta = sa.t0 + u * (sa.t1 - sa.t0);
            double tb = sb.t0 + v * (sb.t1 - sb.t0);
            if (refineCrossingNewton(origA, origB, ta, tb, sa.t0, sa.t1, sb.t0, sb.t1)) {
                outHits.emplace_back(ta, tb);
            }
            return;
        }
        // Tangency fallback on tiny leaf boxes
        if (bboxMaxExtent(sa.span.bbox) <= 1e-3 && bboxMaxExtent(sb.span.bbox) <= 1e-3) {
            double ta = 0.5 * (sa.t0 + sa.t1);
            double tb = 0.5 * (sb.t0 + sb.t1);
            if (origA.pointAt(ta).distanceTo(origB.pointAt(tb)) <= 1e-5) {
                outHits.emplace_back(ta, tb);
            }
        }
        if (depth >= kMaxSubdivDepth || (flatA && flatB)) {
            return;
        }
    }

    const double extA = flatA ? 0.0 : bboxMaxExtent(sa.span.bbox);
    const double extB = flatB ? 0.0 : bboxMaxExtent(sb.span.bbox);

    if (!flatA && !flatB) {
        const auto [a0, a1] = splitSubSpanHalf(sa);
        const auto [b0, b1] = splitSubSpanHalf(sb);
        intersectSubSpansRecursive(origA, origB, a0, b0, depth + 1, outHits);
        intersectSubSpansRecursive(origA, origB, a0, b1, depth + 1, outHits);
        intersectSubSpansRecursive(origA, origB, a1, b0, depth + 1, outHits);
        intersectSubSpansRecursive(origA, origB, a1, b1, depth + 1, outHits);
    } else if (extA >= extB && !flatA) {
        const auto [a0, a1] = splitSubSpanHalf(sa);
        intersectSubSpansRecursive(origA, origB, a0, sb, depth + 1, outHits);
        intersectSubSpansRecursive(origA, origB, a1, sb, depth + 1, outHits);
    } else {
        const auto [b0, b1] = splitSubSpanHalf(sb);
        intersectSubSpansRecursive(origA, origB, sa, b0, depth + 1, outHits);
        intersectSubSpansRecursive(origA, origB, sa, b1, depth + 1, outHits);
    }
}

std::vector<std::pair<double, double>> intersectSpanPair(const TrimSpan& a, const TrimSpan& b) {
    std::vector<std::pair<double, double>> hits;
    if (!bboxesOverlap(a.bbox, b.bbox, 1e-6)) return hits;

    if (!a.isCurve && !b.isCurve) {
        double u = 0.0, v = 0.0;
        if (intersectChords(a.p0, a.p3, b.p0, b.p3, u, v, 1e-9)) {
            hits.emplace_back(u, v);
        } else {
            collectCollinearLineHits(a, b, hits);
        }
        deduplicateSpanHits(a, b, hits);
        return hits;
    }

    SubSpan sa{a, 0.0, 1.0};
    SubSpan sb{b, 0.0, 1.0};
    intersectSubSpansRecursive(a, b, sa, sb, 0, hits);
    collectCurveOverlapAndTangencyHits(a, b, hits);
    deduplicateSpanHits(a, b, hits);

    // Suppress interior points of overlapping curves (only endpoints / separation boundaries are trim stops)
    auto isInteriorOverlapPoint = [](const TrimSpan& spA, const TrimSpan& spB, double u, double v) {
        if (u <= 1e-3 || u >= 1.0 - 1e-3) return false;
        if (v <= 1e-3 || v >= 1.0 - 1e-3) return false;
        const double delta = std::min({0.03, u * 0.5, (1.0 - u) * 0.5});
        if (delta <= 1e-4) return false;
        const Point2D pMinus = spA.pointAt(u - delta);
        const Point2D pPlus  = spA.pointAt(u + delta);
        const double dMinus = pMinus.distanceTo(spB.pointAt(spB.nearestParameter(pMinus)));
        const double dPlus  = pPlus.distanceTo(spB.pointAt(spB.nearestParameter(pPlus)));
        return (dMinus <= 5e-4 && dPlus <= 5e-4);
    };
    hits.erase(
        std::remove_if(hits.begin(), hits.end(), [&](const auto& h) {
            return isInteriorOverlapPoint(a, b, h.first, h.second);
        }),
        hits.end()
    );
    return hits;
}

// A single cubic Bezier can only self-intersect if its control polygon turns past pi.
bool cubicCanSelfIntersect(const TrimSpan& s) noexcept {
    if (!s.isCurve) return false;
    const Point2D d0 = s.p1 - s.p0;
    const Point2D d1 = s.p2 - s.p1;
    const Point2D d2 = s.p3 - s.p2;
    const Point2D dirs[3] = {d0, d1, d2};
    double totalTurn = 0.0;
    bool hasPrev = false;
    Point2D prevDir;
    for (const auto& d : dirs) {
        const double len = d.length();
        if (len <= 1e-12) continue;
        const Point2D u = d / len;
        if (hasPrev) {
            const double dot = std::clamp(prevDir.x * u.x + prevDir.y * u.y, -1.0, 1.0);
            totalTurn += std::acos(dot);
        }
        prevDir = u;
        hasPrev = true;
    }
    return totalTurn > std::numbers::pi * 0.9;
}

void selfIntersectSingleCubicRecursive(
    const TrimSpan& orig,
    const SubSpan& sub,
    int depth,
    std::vector<std::pair<double, double>>& outHits
) {
    if (depth >= 8 || !cubicCanSelfIntersect(sub.span)) return;
    const auto [left, right] = splitSubSpanHalf(sub);

    std::vector<std::pair<double, double>> pairHits;
    intersectSubSpansRecursive(orig, orig, left, right, 0, pairHits);
    for (const auto& h : pairHits) {
        if (std::abs(h.second - h.first) >= 1e-3) {
            outHits.emplace_back(std::min(h.first, h.second), std::max(h.first, h.second));
        }
    }

    selfIntersectSingleCubicRecursive(orig, left, depth + 1, outHits);
    selfIntersectSingleCubicRecursive(orig, right, depth + 1, outHits);
}

bool applySpanToNodes(Node2D& endNode, Node2D& startNode, const TrimSpan& span) noexcept {
    if (!span.isCurve) return false;
    if (span.p1.distanceTo(startNode.point) <= kDegenerateTol &&
        span.p2.distanceTo(span.p3) <= kDegenerateTol) {
        return false;
    }
    startNode.handleOut = span.p1;
    startNode.hasHandleOut = true;
    startNode.type = NodeType::Smooth;
    endNode.handleIn = span.p2;
    endNode.hasHandleIn = true;
    endNode.type = NodeType::Smooth;
    return true;
}

TrimSpan extractSubSpanInterval(const TrimSpan& span, double u0, double u1) noexcept {
    if (!span.isCurve) {
        const Point2D a = span.pointAt(u0);
        const Point2D b = span.pointAt(u1);
        return makeLineSpan(a, b);
    }

    CubicBezier bez = span.asBezier();
    if (u1 < 1.0 - 1e-9) {
        bez = bez.subdivide(u1).first;
    }
    if (u0 > 1e-9) {
        const double localU0 = (u1 > 1e-12) ? std::clamp(u0 / u1, 0.0, 1.0) : 0.0;
        bez = bez.subdivide(localU0).second;
    }
    return makeCurveSpan(bez.p0, bez.p1, bez.p2, bez.p3);
}

} // namespace

Point2D TrimSpan::pointAt(double u) const noexcept {
    const double uc = std::clamp(u, 0.0, 1.0);
    if (!isCurve) {
        return p0 + (p3 - p0) * uc;
    }
    return CubicBezier(p0, p1, p2, p3).evaluate(uc);
}

Point2D TrimSpan::derivativeAt(double u) const noexcept {
    const double uc = std::clamp(u, 0.0, 1.0);
    if (!isCurve) {
        return p3 - p0;
    }
    return CubicBezier(p0, p1, p2, p3).derivative(uc);
}

double TrimSpan::nearestParameter(const Point2D& pt) const noexcept {
    if (!isCurve) {
        const Point2D d = p3 - p0;
        const double lenSq = lengthSq(d);
        if (lenSq <= 1e-18) return 0.0;
        return std::clamp(((pt.x - p0.x) * d.x + (pt.y - p0.y) * d.y) / lenSq, 0.0, 1.0);
    }
    return CubicBezier(p0, p1, p2, p3).findClosestParameter(pt);
}

Point2D TrimPath::pointAt(double t) const noexcept {
    if (spans.empty()) return Point2D{};
    const size_t n = spans.size();
    const double clamped = std::clamp(t, 0.0, static_cast<double>(n));
    size_t idx = static_cast<size_t>(std::floor(clamped));
    if (idx >= n) {
        return spans.back().p3;
    }
    const double localU = clamped - static_cast<double>(idx);
    return spans[idx].pointAt(localU);
}

double TrimPath::nearestTime(const Point2D& pt) const noexcept {
    if (spans.empty()) return 0.0;
    double bestDistSq = std::numeric_limits<double>::max();
    double bestT = 0.0;

    for (size_t i = 0; i < spans.size(); ++i) {
        const double u = spans[i].nearestParameter(pt);
        const Point2D closest = spans[i].pointAt(u);
        const double dSq = (closest.x - pt.x) * (closest.x - pt.x) +
                           (closest.y - pt.y) * (closest.y - pt.y);
        if (dSq < bestDistSq) {
            bestDistSq = dSq;
            bestT = static_cast<double>(i) + u;
        }
    }
    return bestT;
}

TrimPath TrimEngine::toTrimPath(const Polyline& poly) {
    TrimPath path;
    path.closed = poly.isClosed();
    const size_t n = poly.pointCount();
    if (n < 2) return path;

    const size_t segmentCount = poly.isClosed() ? n : n - 1;
    for (size_t i = 0; i < segmentCount; ++i) {
        const Node2D& nA = poly.nodeAt(i);
        const Node2D& nB = poly.nodeAt((i + 1) % n);

        if (nA.outgoingSpan == SegmentType::Arc && std::abs(nA.bulge) > 1e-6) {
            const auto beziers = Polyline::arcToBeziers(nA.point, nB.point, nA.bulge);
            if (beziers.empty()) {
                TrimSpan s = makeLineSpan(nA.point, nB.point);
                path.bbox.expandToInclude(s.bbox);
                path.spans.push_back(s);
            } else {
                for (const auto& bez : beziers) {
                    TrimSpan s = makeCurveSpan(bez.p0, bez.p1, bez.p2, bez.p3);
                    path.bbox.expandToInclude(s.bbox);
                    path.spans.push_back(s);
                }
            }
        } else if (nA.hasHandleOut || nB.hasHandleIn) {
            const Point2D c1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const Point2D c2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            TrimSpan s = makeCurveSpan(nA.point, c1, c2, nB.point);
            path.bbox.expandToInclude(s.bbox);
            path.spans.push_back(s);
        } else {
            TrimSpan s = makeLineSpan(nA.point, nB.point);
            path.bbox.expandToInclude(s.bbox);
            path.spans.push_back(s);
        }
    }

    return path;
}

std::vector<TrimPath> TrimEngine::toTrimPaths(const std::vector<Polyline>& polylines) {
    std::vector<TrimPath> result;
    result.reserve(polylines.size());
    for (const auto& poly : polylines) {
        TrimPath p = toTrimPath(poly);
        if (!p.empty()) {
            result.push_back(std::move(p));
        }
    }
    return result;
}

Polyline TrimEngine::toPolyline(const TrimPath& path) {
    if (path.empty()) return Polyline(false);

    Polyline poly(path.closed);
    poly.addNode(Node2D(path.initialPoint()));
    auto& nodes = poly.nodes();

    const size_t spanCount = path.spans.size();
    for (size_t i = 0; i < spanCount; ++i) {
        const TrimSpan& span = path.spans[i];
        const size_t startIndex = nodes.size() - 1;
        const bool isLast = (i + 1 == spanCount);

        if (path.closed && isLast) {
            applySpanToNodes(nodes.front(), nodes[startIndex], span);
            if (nodes.front().hasHandleIn) {
                nodes.front().type = NodeType::Smooth;
            }
            continue;
        }

        Node2D endNode(span.p3);
        applySpanToNodes(endNode, nodes[startIndex], span);
        nodes.push_back(std::move(endNode));
    }
    return poly;
}

Polyline TrimEngine::concatPolylines(const Polyline& a, const Polyline& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;

    Polyline result = a;
    result.setClosed(false);

    auto& resNodes = result.nodes();
    const auto& bNodes = b.nodes();

    if (!resNodes.empty() && !bNodes.empty()) {
        auto& seam = resNodes.back();
        const auto& bStart = bNodes.front();
        seam.outgoingSpan = bStart.outgoingSpan;
        seam.hasHandleOut = bStart.hasHandleOut;
        seam.handleOut = bStart.handleOut;
        seam.bulge = bStart.bulge;

        for (size_t i = 1; i < bNodes.size(); ++i) {
            resNodes.push_back(bNodes[i]);
        }
    }
    return result;
}

Polyline TrimEngine::portion(const TrimPath& path, double tFrom, double tTo) {
    if (path.empty() || tTo <= tFrom + 1e-6) return Polyline(false);

    const double maxT = static_cast<double>(path.spans.size());
    const double clampedFrom = std::clamp(tFrom, 0.0, maxT);
    const double clampedTo = std::clamp(tTo, 0.0, maxT);
    if (clampedTo <= clampedFrom + 1e-6) return Polyline(false);

    TrimPath subPath;
    subPath.closed = false;

    const size_t iStart = static_cast<size_t>(std::floor(clampedFrom));
    const size_t iEnd = std::min(path.spans.size() - 1, static_cast<size_t>(std::floor(clampedTo - 1e-12)));

    for (size_t i = iStart; i <= iEnd; ++i) {
        const double u0 = std::clamp(clampedFrom - static_cast<double>(i), 0.0, 1.0);
        const double u1 = std::clamp(clampedTo - static_cast<double>(i), 0.0, 1.0);
        if (u1 - u0 <= 1e-7) continue;

        TrimSpan piece = extractSubSpanInterval(path.spans[i], u0, u1);
        if (piece.p0.distanceTo(piece.p3) <= 1e-8 && !piece.isCurve) continue;
        subPath.bbox.expandToInclude(piece.bbox);
        subPath.spans.push_back(piece);
    }

    if (subPath.empty()) return Polyline(false);
    return toPolyline(subPath);
}

std::vector<std::pair<double, double>> TrimEngine::crossings(
    const TrimPath& target,
    const std::vector<TrimPath>& others
) {
    std::vector<std::pair<double, double>> result;
    if (target.empty()) return result;

    auto sameParamOnPath = [](double t1, double t2, const TrimPath& p) noexcept {
        if (std::abs(t1 - t2) <= kParamDedupeTol) return true;
        if (p.closed && !p.empty()) {
            const double n = static_cast<double>(p.size());
            if (std::abs(std::abs(t1 - t2) - n) <= kParamDedupeTol) return true;
        }
        return false;
    };

    for (const auto& other : others) {
        if (other.empty() || !bboxesOverlap(target.bbox, other.bbox, 1e-6)) continue;

        std::vector<std::pair<double, double>> pathHits;
        for (size_t i = 0; i < target.spans.size(); ++i) {
            const TrimSpan& sa = target.spans[i];
            if (!bboxesOverlap(sa.bbox, other.bbox, 1e-6)) continue;

            for (size_t j = 0; j < other.spans.size(); ++j) {
                const auto spanHits = intersectSpanPair(sa, other.spans[j]);
                for (const auto& h : spanHits) {
                    const double ta = static_cast<double>(i) + h.first;
                    const double tb = static_cast<double>(j) + h.second;
                    bool duplicate = false;
                    for (const auto& existing : pathHits) {
                        if (sameParamOnPath(ta, existing.first, target) &&
                            sameParamOnPath(tb, existing.second, other)) {
                            duplicate = true;
                            break;
                        }
                    }
                    if (!duplicate) {
                        pathHits.emplace_back(ta, tb);
                    }
                }
            }
        }
        result.insert(result.end(), pathHits.begin(), pathHits.end());
    }
    return result;
}

std::vector<std::pair<double, double>> TrimEngine::selfCrossings(const TrimPath& path) {
    std::vector<std::pair<double, double>> result;
    const size_t n = path.spans.size();
    if (n == 0) return result;

    for (size_t i = 0; i < n; ++i) {
        if (path.spans[i].isCurve) {
            std::vector<std::pair<double, double>> intraHits;
            selfIntersectSingleCubicRecursive(path.spans[i], SubSpan{path.spans[i], 0.0, 1.0}, 0, intraHits);
            for (const auto& h : intraHits) {
                result.emplace_back(static_cast<double>(i) + h.first,
                                    static_cast<double>(i) + h.second);
            }
        }

        for (size_t j = i + 1; j < n; ++j) {
            const auto pairHits = intersectSpanPair(path.spans[i], path.spans[j]);
            for (const auto& h : pairHits) {
                const double ta = static_cast<double>(i) + h.first;
                const double tb = static_cast<double>(j) + h.second;
                if (std::abs(tb - ta) < 1e-3) continue;
                if (path.closed && i == 0 && j + 1 == n && h.first < 1e-3 && h.second > 1.0 - 1e-3) {
                    continue;
                }
                result.emplace_back(ta, tb);
            }
        }
    }
    return result;
}

TrimResult TrimEngine::evaluateTrim(
    const Polyline& targetPoly,
    const std::vector<Polyline>& otherPolys,
    const Point2D& mouseWorldPos,
    double snapTol
) {
    TrimResult cand;
    if (targetPoly.pointCount() < 2) return cand;

    const TrimPath path = toTrimPath(targetPoly);
    if (path.empty()) return cand;
    const double N = static_cast<double>(path.size());

    const std::vector<TrimPath> othersPaths = toTrimPaths(otherPolys);
    std::vector<double> ts;

    // 1. Transversal & tangent crossings with other contours
    if (!othersPaths.empty()) {
        for (const auto& x : crossings(path, othersPaths)) {
            ts.push_back(x.first);
        }
    }

    // 2. Self-crossings on target path
    for (const auto& sx : selfCrossings(path)) {
        if (std::abs(sx.second - sx.first) >= 1e-3) {
            ts.push_back(sx.first);
            ts.push_back(sx.second);
        }
    }

    // 3. Touching endpoints and vertices from other paths (T-junctions and trimmed ends)
    for (const auto& other : othersPaths) {
        if (other.empty()) continue;
        std::vector<Point2D> testPts;
        testPts.reserve(other.size() + 2);
        testPts.push_back(other.initialPoint());
        testPts.push_back(other.finalPoint());
        for (const auto& sp : other.spans) {
            testPts.push_back(sp.p0);
        }
        for (const auto& tp : testPts) {
            const double t = path.nearestTime(tp);
            if (tp.distanceTo(path.pointAt(t)) <= snapTol) {
                ts.push_back(t);
            }
        }
    }

    // 4. Endpoints/vertices of target path touching other paths
    for (size_t k = 0; k <= path.size(); ++k) {
        const Point2D vp = (k < path.size()) ? path.spans[k].p0 : path.finalPoint();
        for (const auto& other : othersPaths) {
            if (other.empty()) continue;
            const double ot = other.nearestTime(vp);
            if (other.pointAt(ot).distanceTo(vp) <= snapTol) {
                ts.push_back(static_cast<double>(k));
                break;
            }
        }
    }

    // Sort and deduplicate parameters (preserving distant points on large spans and real self-loops)
    std::sort(ts.begin(), ts.end());
    std::vector<double> uniqueTs;
    for (double t : ts) {
        if (t < -1e-4 || t > N + 1e-4) continue;
        const double clampedT = std::clamp(t, 0.0, N);
        if (uniqueTs.empty()) {
            uniqueTs.push_back(clampedT);
            continue;
        }
        const double prevT = uniqueTs.back();
        const double dt = std::abs(clampedT - prevT);
        const double geomDist = path.pointAt(clampedT).distanceTo(path.pointAt(prevT));
        const bool sameTinySpan = (dt <= 1e-3 && geomDist <= 1e-3);
        const bool sameCluster =
            (dt <= 0.05 && geomDist <= 1e-3 &&
             path.pointAt(0.5 * (prevT + clampedT)).distanceTo(path.pointAt(prevT)) <= 2e-3);
        if (!sameTinySpan && !sameCluster) {
            uniqueTs.push_back(clampedT);
        }
    }

    // For closed paths, 0.0 and N are the same seam point
    if (path.closed && uniqueTs.size() > 1) {
        if (std::abs(uniqueTs.back() - N) < 1e-3 && std::abs(uniqueTs.front() - 0.0) < 1e-3) {
            uniqueTs.pop_back();
        }
    }

    const double tMouse = path.nearestTime(mouseWorldPos);
    Polyline delPiece;
    std::vector<Polyline> remPieces;

    if (!path.closed) {
        std::vector<double> inner;
        for (double t : uniqueTs) {
            if (t > 1e-3 && t < N - 1e-3) {
                inner.push_back(t);
            }
        }

        if (inner.empty()) {
            // Check if the entire open vector lies directly on top of another contour
            bool fullyOverlapped = !othersPaths.empty();
            if (fullyOverlapped) {
                for (double frac : {0.05, 0.25, 0.50, 0.75, 0.95}) {
                    const Point2D samplePt = path.pointAt(frac * N);
                    bool hitAny = false;
                    for (const auto& other : othersPaths) {
                        if (other.empty()) continue;
                        const double ot = other.nearestTime(samplePt);
                        if (other.pointAt(ot).distanceTo(samplePt) <= snapTol) {
                            hitAny = true;
                            break;
                        }
                    }
                    if (!hitAny) {
                        fullyOverlapped = false;
                        break;
                    }
                }
            }
            if (!fullyOverlapped) {
                return cand;
            }
            delPiece = targetPoly;
            delPiece.setClosed(false);
            cand.deletedPiece = std::move(delPiece);
            cand.remainingPieces.clear();
            cand.valid = true;
            return cand;
        }

        if (tMouse <= inner.front()) {
            delPiece = portion(path, 0.0, inner.front());
            Polyline rp = portion(path, inner.front(), N);
            if (rp.pointCount() >= 2) remPieces.push_back(std::move(rp));
        } else if (tMouse >= inner.back()) {
            delPiece = portion(path, inner.back(), N);
            Polyline rp = portion(path, 0.0, inner.back());
            if (rp.pointCount() >= 2) remPieces.push_back(std::move(rp));
        } else {
            size_t idx = 0;
            while (idx + 1 < inner.size() && inner[idx + 1] < tMouse) ++idx;
            if (idx + 1 >= inner.size()) {
                idx = (inner.size() >= 2) ? inner.size() - 2 : 0;
            }
            const double tA = inner[idx];
            const double tB = inner[idx + 1];

            delPiece = portion(path, tA, tB);

            const Point2D pA = path.pointAt(tA);
            const Point2D pB = path.pointAt(tB);
            const bool isSelfLoop = (pA.distanceTo(pB) <= snapTol);

            if (isSelfLoop) {
                Polyline leadIn = portion(path, 0.0, tA);
                Polyline leadOut = portion(path, tB, N);
                Polyline joined = concatPolylines(leadIn, leadOut);
                if (joined.pointCount() >= 2) {
                    remPieces.push_back(std::move(joined));
                }
            } else {
                if (tA > 1e-3) {
                    Polyline p1 = portion(path, 0.0, tA);
                    if (p1.pointCount() >= 2) remPieces.push_back(std::move(p1));
                }
                if (N - tB > 1e-3) {
                    Polyline p2 = portion(path, tB, N);
                    if (p2.pointCount() >= 2) remPieces.push_back(std::move(p2));
                }
            }
        }
    } else {
        if (uniqueTs.size() < 2) {
            return cand;
        }

        if (tMouse < uniqueTs.front() || tMouse > uniqueTs.back()) {
            const double tA = uniqueTs.back();
            const double tB = uniqueTs.front();

            Polyline pDel1 = portion(path, tA, N);
            Polyline pDel2 = portion(path, 0.0, tB);
            delPiece = concatPolylines(pDel1, pDel2);

            Polyline pRem = portion(path, tB, tA);
            if (path.pointAt(tB).distanceTo(path.pointAt(tA)) <= snapTol) {
                pRem.setClosed(true);
            }
            if (pRem.pointCount() >= 2) remPieces.push_back(std::move(pRem));
        } else {
            size_t idx = 0;
            while (idx + 1 < uniqueTs.size() && uniqueTs[idx + 1] < tMouse) ++idx;
            if (idx + 1 >= uniqueTs.size()) {
                idx = (uniqueTs.size() >= 2) ? uniqueTs.size() - 2 : 0;
            }
            const double tA = uniqueTs[idx];
            const double tB = uniqueTs[idx + 1];

            delPiece = portion(path, tA, tB);

            Polyline pRem1 = portion(path, tB, N);
            Polyline pRem2 = portion(path, 0.0, tA);
            Polyline pRem = concatPolylines(pRem1, pRem2);
            if (path.pointAt(tB).distanceTo(path.pointAt(tA)) <= snapTol) {
                pRem.setClosed(true);
            }
            if (pRem.pointCount() >= 2) remPieces.push_back(std::move(pRem));
        }
    }

    if (delPiece.pointCount() < 2) return cand;

    cand.deletedPiece = std::move(delPiece);
    cand.remainingPieces = std::move(remPieces);
    cand.valid = true;
    return cand;
}

} // namespace degmill::geometry
