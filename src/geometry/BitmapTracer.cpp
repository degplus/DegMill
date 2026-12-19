// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "BitmapTracer.hpp"
#include "BezierCurve.hpp"
#include "ClipperEngine.hpp"
#include <cmath>
#include <algorithm>
#include <array>
#include <numeric>
#include <numbers>

namespace degmill::geometry {

int BitmapTracer::calculateOtsuThreshold(const uint8_t* grayPixels, int width, int height) {
    if (!grayPixels || width <= 0 || height <= 0) return 128;

    int hist[256] = {0};
    const int total = width * height;
    for (int i = 0; i < total; ++i) {
        hist[grayPixels[i]]++;
    }

    double sum = 0.0;
    for (int i = 0; i < 256; ++i) {
        sum += i * hist[i];
    }

    double sumB = 0.0;
    int wB = 0;
    int wF = 0;
    double maxVar = 0.0;
    double tiedSumT = 0.0;
    int tiedCount = 0;

    for (int t = 0; t < 256; ++t) {
        wB += hist[t];
        if (wB == 0) continue;
        wF = total - wB;
        if (wF == 0) break;

        sumB += static_cast<double>(t * hist[t]);
        const double mB = sumB / wB;
        const double mF = (sum - sumB) / wF;

        const double betweenVar = static_cast<double>(wB) * static_cast<double>(wF) * (mB - mF) * (mB - mF);
        if (betweenVar > maxVar + 1e-6) {
            maxVar = betweenVar;
            tiedSumT = static_cast<double>(t);
            tiedCount = 1;
        } else if (tiedCount > 0 && std::abs(betweenVar - maxVar) <= 1e-6) {
            tiedSumT += static_cast<double>(t);
            tiedCount++;
        }
    }

    if (tiedCount == 0) return 128;
    // Otsu index t separates [0..t] from [t+1..255], and traceGrayscale tests pixel < thresh
    const int midT = static_cast<int>(std::lround(tiedSumT / static_cast<double>(tiedCount)));
    return std::clamp(midT + 1, 1, 255);
}

namespace {

bool nodePairIsTinyLine(const core::Node2D& a, const core::Node2D& b, double tol) {
    if (a.point.distanceTo(b.point) > tol) return false;
    if (a.outgoingSpan == core::SegmentType::Line && !a.hasHandleOut && !b.hasHandleIn) {
        return true;
    }
    if (a.outgoingSpan == core::SegmentType::Bezier) {
        const double d1 = a.hasHandleOut ? a.point.distanceTo(a.handleOut) : 0.0;
        const double d2 = b.hasHandleIn  ? b.point.distanceTo(b.handleIn)  : 0.0;
        return d1 <= tol && d2 <= tol;
    }
    return false;
}

double computeAccurateSignedArea(const Polyline& poly) {
    const auto& nodes = poly.nodes();
    const size_t n = nodes.size();
    if (!poly.isClosed() || n < 2) return 0.0;

    std::vector<Point2D> dense;
    dense.reserve(n * 8);
    dense.push_back(nodes[0].point);

    for (size_t i = 0; i < n; ++i) {
        const auto& nA = nodes[i];
        const auto& nB = nodes[(i + 1) % n];
        if (nA.outgoingSpan == core::SegmentType::Bezier && (nA.hasHandleOut || nB.hasHandleIn)) {
            const Point2D c1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const Point2D c2 = nB.hasHandleIn  ? nB.handleIn  : nB.point;
            CubicBezier bez(nA.point, c1, c2, nB.point);
            for (int step = 1; step <= 12; ++step) {
                dense.push_back(bez.evaluate(static_cast<double>(step) / 12.0));
            }
        } else if (nA.outgoingSpan == core::SegmentType::Arc || std::abs(nA.bulge) > 1e-6) {
            Point2D center;
            double radius = 0.0, startAngle = 0.0, sweep = 0.0;
            if (Polyline::arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
                for (int step = 1; step <= 12; ++step) {
                    const double a = startAngle + sweep * (static_cast<double>(step) / 12.0);
                    dense.emplace_back(center.x + radius * std::cos(a), center.y + radius * std::sin(a));
                }
            } else {
                dense.push_back(nB.point);
            }
        } else {
            dense.push_back(nB.point);
        }
    }

    if (dense.size() < 3) return 0.0;
    double area = 0.0;
    const size_t m = dense.size();
    for (size_t i = 0; i < m; ++i) {
        const size_t j = (i + 1) % m;
        area += (dense[i].x * dense[j].y) - (dense[j].x * dense[i].y);
    }
    return area * 0.5;
}

Polyline collapseDegenerateNodesPreservingCurves(const Polyline& poly, double tol) {
    const size_t count = poly.pointCount();
    if (count <= 2) return poly;

    Polyline result(poly.isClosed());
    result.addNode(poly.nodeAt(0));

    for (size_t i = 1; i < count; ++i) {
        const auto& node = poly.nodeAt(i);
        auto& prev = result.nodeAt(result.pointCount() - 1);
        if (nodePairIsTinyLine(prev, node, tol)) {
            prev.outgoingSpan = node.outgoingSpan;
            prev.bulge = node.bulge;
            prev.handleOut = node.handleOut;
            prev.hasHandleOut = node.hasHandleOut;
        } else {
            result.addNode(node);
        }
    }

    while (result.isClosed() && result.pointCount() > 2) {
        auto& first = result.nodeAt(0);
        const auto& last = result.nodeAt(result.pointCount() - 1);
        if (!nodePairIsTinyLine(last, first, tol)) break;
        first.handleIn = last.handleIn;
        first.hasHandleIn = last.hasHandleIn;
        result.nodes().pop_back();
    }

    for (size_t i = 0; i < result.pointCount(); ++i) {
        auto& nd = result.nodeAt(i);
        if (nd.hasHandleIn && nd.hasHandleOut) {
            const Point2D tIn = nd.point - nd.handleIn;
            const Point2D tOut = nd.handleOut - nd.point;
            const double l1 = tIn.length();
            const double l2 = tOut.length();
            if (l1 > 1e-6 && l2 > 1e-6 &&
                (tIn * (1.0 / l1)).dot(tOut * (1.0 / l2)) > 0.985) {
                nd.type = core::NodeType::Smooth;
            } else {
                nd.type = core::NodeType::Corner;
            }
        } else {
            nd.type = core::NodeType::Corner;
        }
    }

    return result;
}

// Native C++20 dual-grid contour extraction, corridor polygon solver,
// and G1 cubic Bezier spline vectorizer.

struct IntPt {
    int x{0};
    int y{0};
};

struct FittedCurveSegment {
    bool isBezier{false};
    Point2D p0;
    Point2D c1;
    Point2D c2;
    Point2D p3;
};

int64_t cross64(int64_t ax, int64_t ay, int64_t bx, int64_t by) noexcept {
    return ax * by - ay * bx;
}

bool inCone64(int64_t minX, int64_t minY, int64_t maxX, int64_t maxY, int64_t vx, int64_t vy) noexcept {
    return cross64(minX, minY, vx, vy) >= 0 && cross64(vx, vy, maxX, maxY) >= 0;
}

int cardinalDir(const IntPt& a, const IntPt& b) noexcept {
    const int dx = b.x - a.x;
    const int dy = b.y - a.y;
    if (dx > 0) return 0; // E
    if (dy < 0) return 1; // N
    if (dx < 0) return 2; // W
    return 3;             // S
}

std::vector<std::vector<IntPt>> extractBoundaryLoops4Connected(
    const uint8_t* mask,
    int width,
    int height
) {
    std::vector<std::vector<IntPt>> loops;
    if (!mask || width <= 0 || height <= 0) return loops;

    const int vStride = width + 1;
    std::vector<uint8_t> outMask(static_cast<size_t>(vStride) * static_cast<size_t>(height + 1), 0);

    auto isFg = [&](int x, int y) -> bool {
        if (x < 0 || x >= width || y < 0 || y >= height) return false;
        return mask[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] != 0;
    };
    auto vIdx = [vStride](int vx, int vy) -> size_t {
        return static_cast<size_t>(vy) * static_cast<size_t>(vStride) + static_cast<size_t>(vx);
    };

    // Populate directed grid edges keeping foreground on the LEFT in y-down
    // (maps to CCW outer contours and CW internal holes in Cartesian space).
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!isFg(x, y)) continue;
            if (!isFg(x, y - 1)) outMask[vIdx(x + 1, y)]     |= static_cast<uint8_t>(1u << 2); // W
            if (!isFg(x, y + 1)) outMask[vIdx(x, y + 1)]     |= static_cast<uint8_t>(1u << 0); // E
            if (!isFg(x - 1, y)) outMask[vIdx(x, y)]         |= static_cast<uint8_t>(1u << 3); // S
            if (!isFg(x + 1, y)) outMask[vIdx(x + 1, y + 1)] |= static_cast<uint8_t>(1u << 1); // N
        }
    }

    constexpr int dx[4] = {1, 0, -1, 0};
    constexpr int dy[4] = {0, -1, 0, 1};

    for (int vy = 0; vy <= height; ++vy) {
        for (int vx = 0; vx <= width; ++vx) {
            while (outMask[vIdx(vx, vy)] != 0) {
                const uint8_t avail = outMask[vIdx(vx, vy)];
                int dir = 0;
                while (dir < 4 && (avail & (1u << dir)) == 0) {
                    ++dir;
                }
                if (dir >= 4) break;

                std::vector<IntPt> loop;
                int cx = vx;
                int cy = vy;
                const size_t maxSteps = static_cast<size_t>(width + 1) * static_cast<size_t>(height + 1) * 4;
                for (size_t step = 0; step < maxSteps; ++step) {
                    loop.push_back({cx, cy});
                    outMask[vIdx(cx, cy)] &= static_cast<uint8_t>(~(1u << dir));
                    cx += dx[dir];
                    cy += dy[dir];
                    if (cx == vx && cy == vy) {
                        break;
                    }
                    const uint8_t m = outMask[vIdx(cx, cy)];
                    const int leftDir = (dir + 1) & 3;
                    const int rightDir = (dir + 3) & 3;
                    if ((m & (1u << leftDir)) != 0) {
                        dir = leftDir;
                    } else if ((m & (1u << dir)) != 0) {
                        // Continue straight
                    } else if ((m & (1u << rightDir)) != 0) {
                        dir = rightDir;
                    } else {
                        break;
                    }
                }
                if (loop.size() >= 4) {
                    loops.push_back(std::move(loop));
                }
            }
        }
    }
    return loops;
}

bool isCorridorChordValid(const std::vector<IntPt>& loop, size_t startIdx, size_t len) {
    const size_t m = loop.size();
    if (len <= 1) return true;
    if (len >= m) return false;

    uint8_t dirSeen = 0;
    int64_t coneMinX = 0, coneMinY = 0, coneMaxX = 0, coneMaxY = 0;
    bool hasCone = false;

    for (size_t k = 1; k <= len; ++k) {
        const size_t prev = (startIdx + k - 1) % m;
        const size_t curr = (startIdx + k) % m;
        dirSeen |= static_cast<uint8_t>(1u << cardinalDir(loop[prev], loop[curr]));
        if (dirSeen == 0x0F) return false;

        const int64_t dx = static_cast<int64_t>(loop[curr].x - loop[startIdx].x);
        const int64_t dy = static_cast<int64_t>(loop[curr].y - loop[startIdx].y);
        if (dx == 0 && dy == 0) return false;

        const int64_t endX = 2 * dx;
        const int64_t endY = 2 * dy;
        if (k == len) {
            return !hasCone || inCone64(coneMinX, coneMinY, coneMaxX, coneMaxY, endX, endY);
        }

        const int64_t cx[4] = {endX - 1, endX + 1, endX + 1, endX - 1};
        const int64_t cy[4] = {endY - 1, endY - 1, endY + 1, endY + 1};
        int minI = 0, maxI = 0;
        for (int c = 1; c < 4; ++c) {
            if (cross64(cx[minI], cy[minI], cx[c], cy[c]) < 0) minI = c;
            if (cross64(cx[maxI], cy[maxI], cx[c], cy[c]) > 0) maxI = c;
        }
        const int64_t qMinX = cx[minI], qMinY = cy[minI];
        const int64_t qMaxX = cx[maxI], qMaxY = cy[maxI];

        if (!hasCone) {
            coneMinX = qMinX; coneMinY = qMinY;
            coneMaxX = qMaxX; coneMaxY = qMaxY;
            hasCone = true;
        } else {
            const bool qMinIn = inCone64(coneMinX, coneMinY, coneMaxX, coneMaxY, qMinX, qMinY);
            const bool qMaxIn = inCone64(coneMinX, coneMinY, coneMaxX, coneMaxY, qMaxX, qMaxY);
            const bool cMinIn = inCone64(qMinX, qMinY, qMaxX, qMaxY, coneMinX, coneMinY);
            const bool cMaxIn = inCone64(qMinX, qMinY, qMaxX, qMaxY, coneMaxX, coneMaxY);
            if (!qMinIn && !qMaxIn && !cMinIn && !cMaxIn) {
                return false;
            }
            if (qMinIn) { coneMinX = qMinX; coneMinY = qMinY; }
            if (qMaxIn) { coneMaxX = qMaxX; coneMaxY = qMaxY; }
            if (cross64(coneMinX, coneMinY, coneMaxX, coneMaxY) < 0) {
                return false;
            }
        }
    }
    return true;
}

std::vector<size_t> computeMaxCorridorReaches(const std::vector<IntPt>& loop) {
    const size_t m = loop.size();
    std::vector<size_t> maxReach(m, 1);
    const size_t limit = std::min<size_t>(m - 2, 2048);

    for (size_t i = 0; i < m; ++i) {
        uint8_t dirSeen = 0;
        int64_t coneMinX = 0, coneMinY = 0, coneMaxX = 0, coneMaxY = 0;
        bool hasCone = false;
        size_t bestLen = 1;

        for (size_t k = 1; k <= limit; ++k) {
            const size_t prev = (i + k - 1) % m;
            const size_t curr = (i + k) % m;
            dirSeen |= static_cast<uint8_t>(1u << cardinalDir(loop[prev], loop[curr]));
            if (dirSeen == 0x0F) break;

            const int64_t dx = static_cast<int64_t>(loop[curr].x - loop[i].x);
            const int64_t dy = static_cast<int64_t>(loop[curr].y - loop[i].y);
            if (dx == 0 && dy == 0) break;

            const int64_t endX = 2 * dx;
            const int64_t endY = 2 * dy;
            if (!hasCone || inCone64(coneMinX, coneMinY, coneMaxX, coneMaxY, endX, endY)) {
                bestLen = k;
            }

            const int64_t cx[4] = {endX - 1, endX + 1, endX + 1, endX - 1};
            const int64_t cy[4] = {endY - 1, endY - 1, endY + 1, endY + 1};
            int minI = 0, maxI = 0;
            for (int c = 1; c < 4; ++c) {
                if (cross64(cx[minI], cy[minI], cx[c], cy[c]) < 0) minI = c;
                if (cross64(cx[maxI], cy[maxI], cx[c], cy[c]) > 0) maxI = c;
            }
            const int64_t qMinX = cx[minI], qMinY = cy[minI];
            const int64_t qMaxX = cx[maxI], qMaxY = cy[maxI];

            if (!hasCone) {
                coneMinX = qMinX; coneMinY = qMinY;
                coneMaxX = qMaxX; coneMaxY = qMaxY;
                hasCone = true;
            } else {
                const bool qMinIn = inCone64(coneMinX, coneMinY, coneMaxX, coneMaxY, qMinX, qMinY);
                const bool qMaxIn = inCone64(coneMinX, coneMinY, coneMaxX, coneMaxY, qMaxX, qMaxY);
                const bool cMinIn = inCone64(qMinX, qMinY, qMaxX, qMaxY, coneMinX, coneMinY);
                const bool cMaxIn = inCone64(qMinX, qMinY, qMaxX, qMaxY, coneMaxX, coneMaxY);
                if (!qMinIn && !qMaxIn && !cMinIn && !cMaxIn) {
                    break;
                }
                if (qMinIn) { coneMinX = qMinX; coneMinY = qMinY; }
                if (qMaxIn) { coneMaxX = qMaxX; coneMaxY = qMaxY; }
                if (cross64(coneMinX, coneMinY, coneMaxX, coneMaxY) < 0) {
                    break;
                }
            }
        }
        maxReach[i] = bestLen;
    }
    return maxReach;
}

struct CyclePrefixSums {
    size_t m{0};
    double ox{0.0};
    double oy{0.0};
    std::vector<double> sx;
    std::vector<double> sy;
    std::vector<double> sxx;
    std::vector<double> sxy;
    std::vector<double> syy;
};

CyclePrefixSums buildCyclePrefixSums(const std::vector<IntPt>& loop, int height) {
    CyclePrefixSums ps;
    ps.m = loop.size();
    if (ps.m == 0) return ps;
    ps.ox = static_cast<double>(loop[0].x);
    ps.oy = static_cast<double>(height - loop[0].y);

    const size_t n2 = ps.m * 2;
    ps.sx.assign(n2 + 1, 0.0);
    ps.sy.assign(n2 + 1, 0.0);
    ps.sxx.assign(n2 + 1, 0.0);
    ps.sxy.assign(n2 + 1, 0.0);
    ps.syy.assign(n2 + 1, 0.0);

    for (size_t i = 0; i < n2; ++i) {
        const IntPt& pt = loop[i % ps.m];
        const double x = static_cast<double>(pt.x) - ps.ox;
        const double y = static_cast<double>(height - pt.y) - ps.oy;
        ps.sx[i + 1] = ps.sx[i] + x;
        ps.sy[i + 1] = ps.sy[i] + y;
        ps.sxx[i + 1] = ps.sxx[i] + x * x;
        ps.sxy[i + 1] = ps.sxy[i] + x * y;
        ps.syy[i + 1] = ps.syy[i] + y * y;
    }
    return ps;
}

double chordQuadraticPenalty(
    const CyclePrefixSums& ps,
    const std::vector<IntPt>& loop,
    int height,
    size_t posA,
    size_t posB
) noexcept {
    if (posB <= posA + 1) return 0.0;
    const IntPt& pA = loop[posA % ps.m];
    const IntPt& pB = loop[posB % ps.m];
    const double ax = static_cast<double>(pA.x) - ps.ox;
    const double ay = static_cast<double>(height - pA.y) - ps.oy;
    const double bx = static_cast<double>(pB.x) - ps.ox;
    const double by = static_cast<double>(height - pB.y) - ps.oy;
    const double ex = bx - ax;
    const double ey = by - ay;
    const double len2 = ex * ex + ey * ey;
    if (len2 < 1e-12) return 0.0;

    const size_t lo = posA + 1;
    const size_t hi = posB; // exclusive
    const double cnt = static_cast<double>(hi - lo);
    const double sumX = ps.sx[hi] - ps.sx[lo];
    const double sumY = ps.sy[hi] - ps.sy[lo];
    const double sumXX = ps.sxx[hi] - ps.sxx[lo];
    const double sumXY = ps.sxy[hi] - ps.sxy[lo];
    const double sumYY = ps.syy[hi] - ps.syy[lo];

    // perp = (x - ax) * ey - (y - ay) * ex = x * ey - y * ex + c
    const double c = ay * ex - ax * ey;
    const double sumPerpSq =
        (ey * ey) * sumXX -
        (2.0 * ex * ey) * sumXY +
        (ex * ex) * sumYY +
        2.0 * c * (ey * sumX - ex * sumY) +
        cnt * c * c;
    return std::max(0.0, sumPerpSq / len2);
}

std::vector<Point2D> buildOptimalSubpixelPolygon(const std::vector<IntPt>& loop, int height) {
    const size_t m = loop.size();
    std::vector<Point2D> out;
    if (m < 4) return out;

    // Fast exact path for axis-aligned rectangles/1x1 squares
    std::vector<IntPt> collapsed;
    collapsed.reserve(m);
    for (size_t i = 0; i < m; ++i) {
        const IntPt& prev = loop[(i + m - 1) % m];
        const IntPt& curr = loop[i];
        const IntPt& next = loop[(i + 1) % m];
        if ((curr.x - prev.x) != (next.x - curr.x) || (curr.y - prev.y) != (next.y - curr.y)) {
            collapsed.push_back(curr);
        }
    }
    if (collapsed.size() >= 3 && collapsed.size() <= 4) {
        out.reserve(collapsed.size());
        for (const auto& p : collapsed) {
            out.emplace_back(static_cast<double>(p.x), static_cast<double>(height - p.y));
        }
        return out;
    }

    const auto maxReach = computeMaxCorridorReaches(loop);
    size_t minReachIdx = 0;
    for (size_t i = 1; i < m; ++i) {
        if (maxReach[i] < maxReach[minReachIdx]) {
            minReachIdx = i;
        }
    }

    const CyclePrefixSums ps = buildCyclePrefixSums(loop, height);
    const size_t span = std::max<size_t>(1, maxReach[minReachIdx]);
    const size_t maxStarts = (m <= 4000) ? 8 : ((m <= 16000) ? 2 : 1);
    const size_t numCandidates = std::min<size_t>(span + 1, maxStarts);

    std::vector<size_t> bestPolyIdx;
    int bestSegCount = std::numeric_limits<int>::max();
    double bestPenalty = std::numeric_limits<double>::infinity();

    std::vector<int> dpCount(m + 1);
    std::vector<double> dpPen(m + 1);
    std::vector<int> dpPrev(m + 1);

    for (size_t c = 0; c < numCandidates; ++c) {
        const size_t offset = (numCandidates == 1) ? 0
                            : ((numCandidates == span + 1) ? c : (c * span) / (numCandidates - 1));
        const size_t start = (minReachIdx + offset) % m;

        std::fill(dpCount.begin(), dpCount.end(), std::numeric_limits<int>::max());
        std::fill(dpPen.begin(), dpPen.end(), std::numeric_limits<double>::infinity());
        std::fill(dpPrev.begin(), dpPrev.end(), -1);
        dpCount[0] = 0;
        dpPen[0] = 0.0;

        for (size_t pos = 0; pos < m; ++pos) {
            const int curCnt = dpCount[pos];
            if (curCnt == std::numeric_limits<int>::max()) continue;
            if (curCnt >= bestSegCount) continue;

            const size_t curIdx = (start + pos) % m;
            const size_t maxStep = std::min<size_t>(maxReach[curIdx], m - pos);
            if (maxStep == 0) continue;

            // Evaluate full DP window on curves; on long straight runs evaluate greedy far window + short start
            const size_t farStart = (maxStep > 48) ? (maxStep - 47) : 1;
            auto tryStep = [&](size_t step) {
                const size_t nextPos = pos + step;
                if (nextPos == m && step > 1 && !isCorridorChordValid(loop, curIdx, step)) {
                    return;
                }
                const int candCnt = curCnt + 1;
                if (candCnt > dpCount[nextPos]) return;
                const double candPen = dpPen[pos] + chordQuadraticPenalty(ps, loop, height, start + pos, start + nextPos);
                if (candCnt < dpCount[nextPos] || candPen < dpPen[nextPos] - 1e-9) {
                    dpCount[nextPos] = candCnt;
                    dpPen[nextPos] = candPen;
                    dpPrev[nextPos] = static_cast<int>(pos);
                }
            };

            if (farStart > 1) {
                for (size_t step = 1; step <= 4 && step < farStart; ++step) {
                    tryStep(step);
                }
            }
            for (size_t step = farStart; step <= maxStep; ++step) {
                tryStep(step);
            }
        }

        if (dpCount[m] < std::numeric_limits<int>::max() && dpCount[m] >= 3) {
            if (dpCount[m] < bestSegCount ||
                (dpCount[m] == bestSegCount && dpPen[m] < bestPenalty)) {
                bestSegCount = dpCount[m];
                bestPenalty = dpPen[m];

                std::vector<size_t> rev;
                rev.reserve(static_cast<size_t>(dpCount[m]));
                int cur = static_cast<int>(m);
                while (cur > 0 && dpPrev[static_cast<size_t>(cur)] >= 0) {
                    const int p = dpPrev[static_cast<size_t>(cur)];
                    rev.push_back((start + static_cast<size_t>(p)) % m);
                    cur = p;
                }
                std::reverse(rev.begin(), rev.end());
                if (rev.size() >= 3) {
                    bestPolyIdx = std::move(rev);
                }
            }
        }
    }

    if (bestPolyIdx.size() < 3) {
        out.reserve(collapsed.size());
        for (const auto& p : collapsed) {
            out.emplace_back(static_cast<double>(p.x), static_cast<double>(height - p.y));
        }
        return out;
    }

    // Fit total-least-squares lines to each polygon edge and intersect within +-0.5 px
    struct FittedLine {
        Point2D normal{0.0, 1.0};
        double dist{0.0};
        bool valid{false};
    };

    const size_t kCount = bestPolyIdx.size();
    std::vector<FittedLine> edgeLines(kCount);
    for (size_t e = 0; e < kCount; ++e) {
        const size_t a = bestPolyIdx[e];
        const size_t b = bestPolyIdx[(e + 1) % kCount];
        const size_t segSteps = (b > a) ? (b - a) : (m - a + b);

        double sumX = 0.0, sumY = 0.0;
        const size_t count = segSteps + 1;
        for (size_t s = 0; s <= segSteps; ++s) {
            const IntPt& pt = loop[(a + s) % m];
            sumX += static_cast<double>(pt.x);
            sumY += static_cast<double>(height - pt.y);
        }
        const double mx = sumX / static_cast<double>(count);
        const double my = sumY / static_cast<double>(count);

        double cxx = 0.0, cyy = 0.0, cxy = 0.0;
        for (size_t s = 0; s <= segSteps; ++s) {
            const IntPt& pt = loop[(a + s) % m];
            const double dx = static_cast<double>(pt.x) - mx;
            const double dy = static_cast<double>(height - pt.y) - my;
            cxx += dx * dx;
            cyy += dy * dy;
            cxy += dx * dy;
        }

        const double trace = cxx + cyy;
        const double diff = cxx - cyy;
        const double disc = std::hypot(diff, 2.0 * cxy);
        const double lambdaMin = 0.5 * (trace - disc);

        const Point2D r1(-cxy, cxx - lambdaMin);
        const Point2D r2(cyy - lambdaMin, -cxy);
        const double l1 = r1.dot(r1);
        const double l2 = r2.dot(r2);

        Point2D n;
        if (l1 >= l2 && l1 > 1e-12) {
            n = r1 * (1.0 / std::sqrt(l1));
        } else if (l2 > 1e-12) {
            n = r2 * (1.0 / std::sqrt(l2));
        } else {
            const double ax = static_cast<double>(loop[a].x);
            const double ay = static_cast<double>(height - loop[a].y);
            const double bx = static_cast<double>(loop[b].x);
            const double by = static_cast<double>(height - loop[b].y);
            const double cl = std::hypot(bx - ax, by - ay);
            if (cl > 1e-12) {
                n = Point2D(-(by - ay) / cl, (bx - ax) / cl);
            } else {
                n = Point2D(0.0, 1.0);
            }
        }
        edgeLines[e].normal = n;
        edgeLines[e].dist = n.x * mx + n.y * my;
        edgeLines[e].valid = true;
    }

    out.reserve(kCount);
    for (size_t i = 0; i < kCount; ++i) {
        const auto& l1 = edgeLines[(i + kCount - 1) % kCount];
        const auto& l2 = edgeLines[i];
        const IntPt& origInt = loop[bestPolyIdx[i]];
        const Point2D orig(static_cast<double>(origInt.x), static_cast<double>(height - origInt.y));

        Point2D pt = orig;
        if (l1.valid && l2.valid) {
            const double det = l1.normal.x * l2.normal.y - l1.normal.y * l2.normal.x;
            if (std::abs(det) > 0.05) {
                pt.x = (l1.dist * l2.normal.y - l2.dist * l1.normal.y) / det;
                pt.y = (l1.normal.x * l2.dist - l2.normal.x * l1.dist) / det;
            } else {
                const double signedOff = (l2.normal.x * orig.x + l2.normal.y * orig.y) - l2.dist;
                pt = orig - l2.normal * signedOff;
            }
            pt.x = std::clamp(pt.x, orig.x - 0.5, orig.x + 0.5);
            pt.y = std::clamp(pt.y, orig.y - 0.5, orig.y + 0.5);
        }

        if (out.empty() || out.back().distanceTo(pt) > 1e-4) {
            out.push_back(pt);
        }
    }
    while (out.size() > 2 && out.back().distanceTo(out.front()) <= 1e-4) {
        out.pop_back();
    }
    return out;
}

Point2D safeUnitVec(const Point2D& v) noexcept {
    const double len = v.length();
    return (len > 1e-12) ? (v * (1.0 / len)) : Point2D(1.0, 0.0);
}

std::vector<double> parameterizeChordLength(const std::vector<Point2D>& pts) {
    const size_t n = pts.size();
    std::vector<double> u(n, 0.0);
    for (size_t i = 1; i < n; ++i) {
        u[i] = u[i - 1] + pts[i].distanceTo(pts[i - 1]);
    }
    const double total = u.back();
    if (total > 1e-12) {
        for (size_t i = 1; i < n; ++i) {
            u[i] /= total;
        }
    }
    u.back() = 1.0;
    return u;
}

CubicBezier generateLeastSquaresBezier(
    const std::vector<Point2D>& pts,
    const std::vector<double>& u,
    const Point2D& tHat1,
    const Point2D& tHat2
) {
    const size_t n = pts.size();
    const Point2D& p0 = pts.front();
    const Point2D& p3 = pts.back();
    const double segLen = p0.distanceTo(p3);

    double c00 = 0.0, c01 = 0.0, c11 = 0.0;
    double x0 = 0.0, x1 = 0.0;

    for (size_t i = 0; i < n; ++i) {
        const double t = u[i];
        const double omt = 1.0 - t;
        const double b0 = omt * omt * omt;
        const double b1 = 3.0 * omt * omt * t;
        const double b2 = 3.0 * omt * t * t;
        const double b3 = t * t * t;

        const Point2D a1 = tHat1 * b1;
        const Point2D a2 = tHat2 * b2;

        c00 += a1.dot(a1);
        c01 += a1.dot(a2);
        c11 += a2.dot(a2);

        const Point2D basePt = p0 * (b0 + b1) + p3 * (b2 + b3);
        const Point2D tmp = pts[i] - basePt;
        x0 += a1.dot(tmp);
        x1 += a2.dot(tmp);
    }

    const double detC0C1 = c00 * c11 - c01 * c01;
    const double detC0X = c00 * x1 - c01 * x0;
    const double detXC1 = x0 * c11 - x1 * c01;

    double alphaL = (std::abs(detC0C1) > 1e-12) ? (detXC1 / detC0C1) : 0.0;
    double alphaR = (std::abs(detC0C1) > 1e-12) ? (detC0X / detC0C1) : 0.0;

    const double eps = 1e-6 * std::max(segLen, 1e-6);
    if (alphaL < eps || alphaR < eps || alphaL > segLen * 1.5 || alphaR > segLen * 1.5) {
        const double dist = segLen / 3.0;
        alphaL = dist;
        alphaR = dist;
    }

    return CubicBezier(p0, p0 + tHat1 * alphaL, p3 + tHat2 * alphaR, p3);
}

void computeMaxBezierError(
    const std::vector<Point2D>& pts,
    const CubicBezier& bez,
    const std::vector<double>& u,
    double& outMaxErrSq,
    size_t& outSplitIdx
) {
    outMaxErrSq = 0.0;
    outSplitIdx = pts.size() / 2;
    for (size_t i = 1; i + 1 < pts.size(); ++i) {
        const Point2D q = bez.evaluate(u[i]);
        const Point2D diff = q - pts[i];
        const double dSq = diff.dot(diff);
        if (dSq >= outMaxErrSq) {
            outMaxErrSq = dSq;
            outSplitIdx = i;
        }
    }
}

void reparameterizeBezier(
    const std::vector<Point2D>& pts,
    const CubicBezier& bez,
    std::vector<double>& u
) {
    for (size_t i = 1; i + 1 < pts.size(); ++i) {
        const double t = u[i];
        const Point2D q = bez.evaluate(t);
        const Point2D q1 = bez.derivative(t);
        const Point2D q2 = bez.secondDerivative(t);
        const Point2D diff = q - pts[i];
        const double num = diff.dot(q1);
        const double den = q1.dot(q1) + diff.dot(q2);
        if (std::abs(den) > 1e-12) {
            const double nextT = t - num / den;
            if (nextT > u[i - 1] && nextT < u[i + 1]) {
                u[i] = nextT;
            }
        }
    }
}

void fitCubicBezierRecursive(
    const std::vector<Point2D>& pts,
    const Point2D& tHat1,
    const Point2D& tHat2,
    double maxErrSq,
    int depth,
    std::vector<FittedCurveSegment>& outSegs
) {
    const size_t n = pts.size();
    if (n < 2) return;
    if (n == 2) {
        const double dist = pts.front().distanceTo(pts.back()) / 3.0;
        outSegs.push_back({true, pts.front(), pts.front() + tHat1 * dist, pts.back() + tHat2 * dist, pts.back()});
        return;
    }

    std::vector<double> u = parameterizeChordLength(pts);
    CubicBezier bez = generateLeastSquaresBezier(pts, u, tHat1, tHat2);

    double errSq = 0.0;
    size_t splitIdx = n / 2;
    computeMaxBezierError(pts, bez, u, errSq, splitIdx);
    if (errSq < maxErrSq) {
        outSegs.push_back({true, bez.p0, bez.p1, bez.p2, bez.p3});
        return;
    }

    if (errSq < maxErrSq * 4.0) {
        for (int iter = 0; iter < 4; ++iter) {
            reparameterizeBezier(pts, bez, u);
            bez = generateLeastSquaresBezier(pts, u, tHat1, tHat2);
            computeMaxBezierError(pts, bez, u, errSq, splitIdx);
            if (errSq < maxErrSq) {
                outSegs.push_back({true, bez.p0, bez.p1, bez.p2, bez.p3});
                return;
            }
        }
    }

    if (depth >= 12 || n <= 3) {
        outSegs.push_back({true, bez.p0, bez.p1, bez.p2, bez.p3});
        return;
    }

    splitIdx = std::clamp<size_t>(splitIdx, 1, n - 2);
    const Point2D tCenter = safeUnitVec(pts[splitIdx + 1] - pts[splitIdx - 1]);

    std::vector<Point2D> leftPts(pts.begin(), pts.begin() + static_cast<ptrdiff_t>(splitIdx + 1));
    std::vector<Point2D> rightPts(pts.begin() + static_cast<ptrdiff_t>(splitIdx), pts.end());

    fitCubicBezierRecursive(leftPts, tHat1, tCenter * -1.0, maxErrSq, depth + 1, outSegs);
    fitCubicBezierRecursive(rightPts, tCenter, tHat2, maxErrSq, depth + 1, outSegs);
}

void sampleBSplineRange(
    const std::vector<Point2D>& poly,
    const std::vector<size_t>& cornerRun,
    std::vector<Point2D>& outSamples
) {
    // cornerRun has >= 3 polygon indices [cA, smooth_1, ..., smooth_k, cB]
    const size_t rSize = cornerRun.size();
    outSamples.clear();
    outSamples.push_back(poly[cornerRun.front()]);

    for (size_t idx = 1; idx + 1 < rSize; ++idx) {
        const size_t prev = cornerRun[idx - 1];
        const size_t curr = cornerRun[idx];
        const size_t next = cornerRun[idx + 1];
        const Point2D mPrev = (poly[prev] + poly[curr]) * 0.5;
        const Point2D mNext = (poly[curr] + poly[next]) * 0.5;
        if (idx == 1 && outSamples.back().distanceTo(mPrev) > 1e-6) {
            outSamples.push_back(mPrev);
        }
        const Point2D c1 = mPrev + (poly[curr] - mPrev) * (2.0 / 3.0);
        const Point2D c2 = mNext + (poly[curr] - mNext) * (2.0 / 3.0);
        const CubicBezier quadAsCubic(mPrev, c1, c2, mNext);
        constexpr int kSamples = 6;
        for (int s = 1; s <= kSamples; ++s) {
            outSamples.push_back(quadAsCubic.evaluate(static_cast<double>(s) / kSamples));
        }
    }
    if (outSamples.back().distanceTo(poly[cornerRun.back()]) > 1e-6) {
        outSamples.push_back(poly[cornerRun.back()]);
    }
}

double maxPerpDistToChord(const std::vector<Point2D>& pts, const Point2D& a, const Point2D& b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double len = std::hypot(dx, dy);
    if (len < 1e-9) return 0.0;
    double maxD = 0.0;
    for (const auto& p : pts) {
        const double d = std::abs((p.x - a.x) * dy - (p.y - a.y) * dx) / len;
        maxD = std::max(maxD, d);
    }
    return maxD;
}

std::vector<FittedCurveSegment> mergeAdjacentBeziers(
    const std::vector<FittedCurveSegment>& segs,
    double maxErrSq
) {
    if (segs.size() <= 1) return segs;
    std::vector<FittedCurveSegment> out;
    out.reserve(segs.size());

    size_t i = 0;
    while (i < segs.size()) {
        if (!segs[i].isBezier) {
            out.push_back(segs[i]);
            ++i;
            continue;
        }

        FittedCurveSegment bestMerged = segs[i];
        size_t bestJ = i;

        std::vector<Point2D> pts;
        for (size_t j = i + 1; j < segs.size() && segs[j].isBezier; ++j) {
            pts.clear();
            pts.push_back(segs[i].p0);
            constexpr int kSamplesPerBez = 9;
            for (size_t m = i; m <= j; ++m) {
                const CubicBezier bz(segs[m].p0, segs[m].c1, segs[m].c2, segs[m].p3);
                for (int s = 1; s <= kSamplesPerBez; ++s) {
                    pts.push_back(bz.evaluate(static_cast<double>(s) / kSamplesPerBez));
                }
            }

            const Point2D tHat1 = safeUnitVec(segs[i].c1 - segs[i].p0);
            const Point2D tHat2 = safeUnitVec(segs[j].c2 - segs[j].p3);
            std::vector<double> u = parameterizeChordLength(pts);
            CubicBezier cand = generateLeastSquaresBezier(pts, u, tHat1, tHat2);

            double errSq = 0.0;
            size_t splitIdx = 0;
            computeMaxBezierError(pts, cand, u, errSq, splitIdx);
            if (errSq >= maxErrSq && errSq < maxErrSq * 4.0) {
                for (int iter = 0; iter < 3; ++iter) {
                    reparameterizeBezier(pts, cand, u);
                    cand = generateLeastSquaresBezier(pts, u, tHat1, tHat2);
                    computeMaxBezierError(pts, cand, u, errSq, splitIdx);
                    if (errSq < maxErrSq) break;
                }
            }

            const double dotStart = safeUnitVec(cand.p1 - cand.p0).dot(tHat1);
            const double dotEnd = safeUnitVec(cand.p2 - cand.p3).dot(tHat2);
            if (errSq < maxErrSq && dotStart > 0.95 && dotEnd > 0.95) {
                bestMerged = {true, cand.p0, cand.p1, cand.p2, cand.p3};
                bestJ = j;
            } else {
                break;
            }
        }

        out.push_back(bestMerged);
        i = bestJ + 1;
    }
    return out;
}

std::vector<FittedCurveSegment> fitPolygonToSegments(
    const std::vector<Point2D>& poly,
    const TraceOptions& options
) {
    std::vector<FittedCurveSegment> segments;
    const size_t k = poly.size();
    if (k < 3) return segments;

    const double ct = std::clamp(options.cornerThreshold, 0.0, 1.334);
    const double sharpTurnRad = 70.0 * (std::numbers::pi / 180.0);

    std::vector<size_t> cornerIndices;
    for (size_t i = 0; i < k; ++i) {
        if (ct <= 1e-4) {
            cornerIndices.push_back(i);
            continue;
        }
        const Point2D& prev = poly[(i + k - 1) % k];
        const Point2D& curr = poly[i];
        const Point2D& next = poly[(i + 1) % k];

        const Point2D mPrev = (prev + curr) * 0.5;
        const Point2D mNext = (curr + next) * 0.5;
        const Point2D base = mNext - mPrev;
        const double baseLen = base.length();
        const double dd = (baseLen > 1e-9)
            ? std::abs((curr.x - mPrev.x) * base.y - (curr.y - mPrev.y) * base.x) / baseLen
            : curr.distanceTo(mPrev);
        const double alpha = (dd > 0.60) ? (4.0 / 3.0) * (1.0 - 0.60 / dd) : 0.0;

        const Point2D d1 = safeUnitVec(curr - prev);
        const Point2D d2 = safeUnitVec(next - curr);
        const double turnRad = std::acos(std::clamp(d1.dot(d2), -1.0, 1.0));
        const bool isSharpCorner = (turnRad > sharpTurnRad) && (ct < 1.25);

        if (alpha > ct || isSharpCorner) {
            cornerIndices.push_back(i);
        }
    }

    const double optTol = std::clamp(options.optTolerance, 0.0, 1.5);
    const double fitErrPx = std::max(0.15, optTol * 2.5);
    const double fitErrSq = fitErrPx * fitErrPx;

    if (cornerIndices.empty()) {
        // Fully smooth closed loop: sample B-spline ring and split at 4 cardinal extremes
        std::vector<Point2D> ringPts;
        ringPts.reserve(k * 6);
        for (size_t i = 0; i < k; ++i) {
            const Point2D& prev = poly[(i + k - 1) % k];
            const Point2D& curr = poly[i];
            const Point2D& next = poly[(i + 1) % k];
            const Point2D mPrev = (prev + curr) * 0.5;
            const Point2D mNext = (curr + next) * 0.5;
            const Point2D c1 = mPrev + (curr - mPrev) * (2.0 / 3.0);
            const Point2D c2 = mNext + (curr - mNext) * (2.0 / 3.0);
            const CubicBezier seg(mPrev, c1, c2, mNext);
            constexpr int kSamples = 6;
            for (int s = 0; s < kSamples; ++s) {
                ringPts.push_back(seg.evaluate(static_cast<double>(s) / kSamples));
            }
        }
        const size_t rN = ringPts.size();
        if (rN < 4) return segments;

        size_t idxMinX = 0, idxMaxX = 0, idxMinY = 0, idxMaxY = 0;
        for (size_t i = 1; i < rN; ++i) {
            if (ringPts[i].x < ringPts[idxMinX].x) idxMinX = i;
            if (ringPts[i].x > ringPts[idxMaxX].x) idxMaxX = i;
            if (ringPts[i].y < ringPts[idxMinY].y) idxMinY = i;
            if (ringPts[i].y > ringPts[idxMaxY].y) idxMaxY = i;
        }
        std::vector<size_t> anchors = {idxMinX, idxMaxY, idxMaxX, idxMinY};
        std::sort(anchors.begin(), anchors.end());
        std::vector<size_t> filtered;
        for (size_t a : anchors) {
            if (filtered.empty() || a - filtered.back() >= 3) {
                filtered.push_back(a);
            }
        }
        if (filtered.size() >= 2 && (rN - filtered.back() + filtered.front()) < 3) {
            filtered.pop_back();
        }
        if (filtered.size() < 2) {
            filtered = {0, rN / 2};
        }

        const size_t numArcs = filtered.size();
        for (size_t a = 0; a < numArcs; ++a) {
            const size_t iStart = filtered[a];
            const size_t iEnd = filtered[(a + 1) % numArcs];
            const size_t spanLen = (iEnd > iStart) ? (iEnd - iStart) : (rN - iStart + iEnd);
            std::vector<Point2D> arcPts;
            arcPts.reserve(spanLen + 1);
            for (size_t s = 0; s <= spanLen; ++s) {
                arcPts.push_back(ringPts[(iStart + s) % rN]);
            }
            const Point2D tStart = safeUnitVec(ringPts[(iStart + 1) % rN] - ringPts[(iStart + rN - 1) % rN]);
            const Point2D tEndFwd = safeUnitVec(ringPts[(iEnd + 1) % rN] - ringPts[(iEnd + rN - 1) % rN]);
            std::vector<FittedCurveSegment> arcSegs;
            fitCubicBezierRecursive(arcPts, tStart, tEndFwd * -1.0, fitErrSq, 0, arcSegs);
            auto merged = mergeAdjacentBeziers(arcSegs, fitErrSq);
            segments.insert(segments.end(), merged.begin(), merged.end());
        }
        return segments;
    }

    // Mixed corners and smooth vertices: process runs between consecutive corners
    const size_t numCorners = cornerIndices.size();
    for (size_t ci = 0; ci < numCorners; ++ci) {
        const size_t cA = cornerIndices[ci];
        const size_t cB = cornerIndices[(ci + 1) % numCorners];
        const size_t steps = (cB > cA) ? (cB - cA) : (k - cA + cB);
        if (steps == 1) {
            segments.push_back({false, poly[cA], poly[cA], poly[cB], poly[cB]});
            continue;
        }

        std::vector<size_t> runIndices;
        runIndices.reserve(steps + 1);
        for (size_t s = 0; s <= steps; ++s) {
            runIndices.push_back((cA + s) % k);
        }

        std::vector<Point2D> sampled;
        sampleBSplineRange(poly, runIndices, sampled);
        if (sampled.size() < 2) continue;

        if (maxPerpDistToChord(sampled, poly[cA], poly[cB]) <= std::max(0.15, optTol)) {
            segments.push_back({false, poly[cA], poly[cA], poly[cB], poly[cB]});
            continue;
        }

        const Point2D tStart = safeUnitVec(poly[(cA + 1) % k] - poly[cA]);
        const Point2D tEndBack = safeUnitVec(poly[(cB + k - 1) % k] - poly[cB]);
        std::vector<FittedCurveSegment> runSegs;
        fitCubicBezierRecursive(sampled, tStart, tEndBack, fitErrSq, 0, runSegs);
        auto merged = mergeAdjacentBeziers(runSegs, fitErrSq);
        segments.insert(segments.end(), merged.begin(), merged.end());
    }
    return segments;
}

std::vector<Polyline> traceBinaryMask(
    const uint8_t* mask,
    int width,
    int height,
    const TraceOptions& options
) {
    std::vector<Polyline> polylines;
    if (!mask || width <= 0 || height <= 0) return polylines;

    const auto loops = extractBoundaryLoops4Connected(mask, width, height);
    const int64_t minArea = static_cast<int64_t>(std::max(0, options.turdSize));

    for (const auto& loop : loops) {
        int64_t area2 = 0;
        const size_t m = loop.size();
        for (size_t i = 0; i < m; ++i) {
            const auto& a = loop[i];
            const auto& b = loop[(i + 1) % m];
            area2 += static_cast<int64_t>(a.x) * b.y - static_cast<int64_t>(b.x) * a.y;
        }
        const int64_t pixelArea = std::abs(area2) / 2;
        if (pixelArea < minArea) {
            continue;
        }

        const auto polyPts = buildOptimalSubpixelPolygon(loop, height);
        const auto segments = fitPolygonToSegments(polyPts, options);
        if (segments.empty()) continue;

        if (!options.preserveCurves) {
            Polyline poly(true);
            for (const auto& seg : segments) {
                if (!seg.isBezier) {
                    if (poly.empty() || poly.nodes().back().point.distanceTo(seg.p0) > 1e-4) {
                        poly.addPoint(seg.p0);
                    }
                    poly.addPoint(seg.p3);
                } else {
                    CubicBezier bez(seg.p0, seg.c1, seg.c2, seg.p3);
                    auto pts = bez.tessellate(0.1);
                    for (size_t s = 0; s < pts.size(); ++s) {
                        if (poly.empty() || poly.nodes().back().point.distanceTo(pts[s]) > 1e-4) {
                            poly.addPoint(pts[s]);
                        }
                    }
                }
            }
            while (poly.pointCount() > 2 &&
                   poly.nodes().back().point.distanceTo(poly.nodes().front().point) <= 1e-4) {
                poly.nodes().pop_back();
            }
            if (poly.pointCount() >= 3) {
                polylines.push_back(std::move(poly));
            }
            continue;
        }

        const size_t segCount = segments.size();
        Polyline poly(true);
        for (size_t i = 0; i < segCount; ++i) {
            const auto& seg = segments[i];
            const auto& prevSeg = segments[(i + segCount - 1) % segCount];

            core::Node2D nd(seg.p0);
            if (prevSeg.isBezier) {
                nd.handleIn = prevSeg.c2;
                nd.hasHandleIn = true;
            }
            if (seg.isBezier) {
                nd.outgoingSpan = core::SegmentType::Bezier;
                nd.handleOut = seg.c1;
                nd.hasHandleOut = true;
            } else {
                nd.outgoingSpan = core::SegmentType::Line;
            }
            poly.addNode(nd);
        }

        poly = collapseDegenerateNodesPreservingCurves(poly, 1e-4);
        if (poly.pointCount() >= 2) {
            polylines.push_back(std::move(poly));
        }
    }

    if (options.sanitizeTopology && !polylines.empty()) {
        BitmapTracer::sanitizeAndOrientPolylines(polylines, 0.01);
    }
    return polylines;
}

} // namespace

void BitmapTracer::sanitizeAndOrientPolylines(std::vector<Polyline>& polylines, double duplicateTol) {
    std::vector<Polyline> cleaned;
    cleaned.reserve(polylines.size());
    std::vector<double> signedAreas;
    signedAreas.reserve(polylines.size());
    std::vector<core::BoundingBox2D> bboxes;
    bboxes.reserve(polylines.size());

    for (auto& poly : polylines) {
        Polyline p = collapseDegenerateNodesPreservingCurves(poly, duplicateTol);
        bool hasCurves = false;
        for (const auto& nd : p.nodes()) {
            if (nd.hasHandleIn || nd.hasHandleOut || nd.outgoingSpan != core::SegmentType::Line) {
                hasCurves = true;
                break;
            }
        }
        if (p.pointCount() < 2 || (!hasCurves && p.pointCount() < 3)) {
            continue;
        }
        const double area = computeAccurateSignedArea(p);
        if (p.isClosed() && std::abs(area) < 1e-6) {
            continue;
        }
        bboxes.push_back(p.boundingBox());
        signedAreas.push_back(area);
        cleaned.push_back(std::move(p));
    }

    const size_t n = cleaned.size();
    for (size_t i = 0; i < n; ++i) {
        if (!cleaned[i].isClosed()) continue;
        const double areaI = std::abs(signedAreas[i]);
        int depth = 0;
        for (size_t j = 0; j < n; ++j) {
            if (i == j || !cleaned[j].isClosed()) continue;
            if (std::abs(signedAreas[j]) <= areaI) continue;
            if (!bboxes[j].intersects(bboxes[i])) continue;
            if (ClipperEngine::isContainedIn(cleaned[i], {cleaned[j]})) {
                depth++;
            }
        }
        const bool wantCCW = (depth % 2 == 0);
        if (wantCCW && signedAreas[i] < 0.0) {
            cleaned[i].reverse();
        } else if (!wantCCW && signedAreas[i] > 0.0) {
            cleaned[i].reverse();
        }
    }

    polylines = std::move(cleaned);
}

std::vector<Polyline> BitmapTracer::mapPixelPolylinesToWorld(
    const std::vector<Polyline>& pixelPolys,
    int imgWidthPx,
    int imgHeightPx,
    double originX,
    double originY,
    double widthMm,
    double heightMm,
    double rotationDeg,
    bool sanitizeAndOrient
) {
    if (imgWidthPx <= 0 || imgHeightPx <= 0 || widthMm <= 1e-6 || heightMm <= 1e-6) {
        return {};
    }

    const Point2D worldCenter(originX + widthMm * 0.5, originY + heightMm * 0.5);
    const double rad = rotationDeg * (std::numbers::pi / 180.0);
    const double cosA = std::cos(rad);
    const double sinA = std::sin(rad);
    const double invW = 1.0 / static_cast<double>(imgWidthPx);
    const double invH = 1.0 / static_cast<double>(imgHeightPx);

    auto mapPt = [&](const Point2D& pxPt) -> Point2D {
        const double lx = (pxPt.x * invW - 0.5) * widthMm;
        const double ly = (pxPt.y * invH - 0.5) * heightMm;
        return Point2D(
            worldCenter.x + (lx * cosA - ly * sinA),
            worldCenter.y + (lx * sinA + ly * cosA)
        );
    };

    std::vector<Polyline> out;
    out.reserve(pixelPolys.size());
    for (const auto& src : pixelPolys) {
        Polyline mapped(src.isClosed());
        for (const auto& nd : src.nodes()) {
            core::Node2D wnd = nd;
            wnd.point = mapPt(nd.point);
            if (wnd.hasHandleIn)  wnd.handleIn = mapPt(nd.handleIn);
            if (wnd.hasHandleOut) wnd.handleOut = mapPt(nd.handleOut);
            mapped.addNode(wnd);
        }
        out.push_back(std::move(mapped));
    }

    if (sanitizeAndOrient) {
        sanitizeAndOrientPolylines(out, 0.01);
    }
    return out;
}

std::vector<Polyline> BitmapTracer::traceGrayscale(
    const uint8_t* grayPixels,
    int width,
    int height,
    const TraceOptions& options
) {
    if (!grayPixels || width <= 0 || height <= 0) return {};

    const size_t total = static_cast<size_t>(width) * static_cast<size_t>(height);
    const uint8_t* srcPixels = grayPixels;
    std::vector<uint8_t> smoothedGray;

    // Gentle 3x3 separable [1, 2, 1]/4 pre-smoothing for non-binary anti-aliased / compressed images
    if (options.optTolerance >= 0.05 && width >= 3 && height >= 3) {
        std::array<uint8_t, 256> seen{};
        int distinctLevels = 0;
        for (size_t i = 0; i < total; ++i) {
            const uint8_t v = grayPixels[i];
            if (!seen[v]) {
                seen[v] = 1;
                if (++distinctLevels > 2) break;
            }
        }
        if (distinctLevels > 2) {
            std::vector<uint8_t> horiz(total);
            smoothedGray.resize(total);
            for (int y = 0; y < height; ++y) {
                const size_t row = static_cast<size_t>(y) * static_cast<size_t>(width);
                horiz[row] = grayPixels[row];
                for (int x = 1; x + 1 < width; ++x) {
                    const int val = static_cast<int>(grayPixels[row + static_cast<size_t>(x - 1)])
                                  + 2 * static_cast<int>(grayPixels[row + static_cast<size_t>(x)])
                                  + static_cast<int>(grayPixels[row + static_cast<size_t>(x + 1)]);
                    horiz[row + static_cast<size_t>(x)] = static_cast<uint8_t>((val + 2) >> 2);
                }
                horiz[row + static_cast<size_t>(width - 1)] = grayPixels[row + static_cast<size_t>(width - 1)];
            }
            for (int x = 0; x < width; ++x) {
                smoothedGray[static_cast<size_t>(x)] = horiz[static_cast<size_t>(x)];
                smoothedGray[static_cast<size_t>(height - 1) * static_cast<size_t>(width) + static_cast<size_t>(x)] =
                    horiz[static_cast<size_t>(height - 1) * static_cast<size_t>(width) + static_cast<size_t>(x)];
            }
            for (int y = 1; y + 1 < height; ++y) {
                const size_t prevRow = static_cast<size_t>(y - 1) * static_cast<size_t>(width);
                const size_t currRow = static_cast<size_t>(y) * static_cast<size_t>(width);
                const size_t nextRow = static_cast<size_t>(y + 1) * static_cast<size_t>(width);
                for (int x = 0; x < width; ++x) {
                    const int val = static_cast<int>(horiz[prevRow + static_cast<size_t>(x)])
                                  + 2 * static_cast<int>(horiz[currRow + static_cast<size_t>(x)])
                                  + static_cast<int>(horiz[nextRow + static_cast<size_t>(x)]);
                    smoothedGray[currRow + static_cast<size_t>(x)] = static_cast<uint8_t>((val + 2) >> 2);
                }
            }
            srcPixels = smoothedGray.data();
        }
    }

    int thresh = options.threshold;
    if (thresh < 0) {
        thresh = calculateOtsuThreshold(srcPixels, width, height);
    }

    std::vector<uint8_t> mask(total, 0);
    for (size_t idx = 0; idx < total; ++idx) {
        if (srcPixels[idx] < thresh) {
            mask[idx] = 1;
        }
    }

    return traceBinaryMask(mask.data(), width, height, options);
}

std::vector<Polyline> BitmapTracer::traceRGBA(
    const uint8_t* rgbaPixels,
    int width,
    int height,
    const TraceOptions& options
) {
    if (!rgbaPixels || width <= 0 || height <= 0) return {};

    std::vector<uint8_t> gray(width * height);
    for (int i = 0; i < width * height; ++i) {
        uint8_t r = rgbaPixels[i * 4 + 0];
        uint8_t g = rgbaPixels[i * 4 + 1];
        uint8_t b = rgbaPixels[i * 4 + 2];
        uint8_t a = rgbaPixels[i * 4 + 3];

        if (a < 128) {
            gray[i] = 255; // Transparent -> White background
        } else {
            // Rec.601 luminance
            gray[i] = static_cast<uint8_t>(0.299 * r + 0.587 * g + 0.114 * b);
        }
    }

    return traceGrayscale(gray.data(), width, height, options);
}

std::map<int, std::vector<Polyline>> BitmapTracer::traceMultiColor(
    const uint8_t* rgbaPixels,
    int width,
    int height,
    int colorLevels,
    const TraceOptions& options
) {
    std::map<int, std::vector<Polyline>> result;
    if (!rgbaPixels || width <= 0 || height <= 0 || colorLevels <= 0) return result;

    std::vector<uint8_t> gray(width * height);
    for (int i = 0; i < width * height; ++i) {
        uint8_t r = rgbaPixels[i * 4 + 0];
        uint8_t g = rgbaPixels[i * 4 + 1];
        uint8_t b = rgbaPixels[i * 4 + 2];
        uint8_t a = rgbaPixels[i * 4 + 3];
        gray[i] = (a < 128) ? 255 : static_cast<uint8_t>(0.299 * r + 0.587 * g + 0.114 * b);
    }

    for (int lvl = 0; lvl < colorLevels; ++lvl) {
        int maxLuma = ((lvl + 1) * 255) / colorLevels;
        std::vector<uint8_t> mask(static_cast<size_t>(width) * static_cast<size_t>(height), 0);

        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const size_t idx = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
                if (gray[idx] <= maxLuma) {
                    mask[idx] = 1;
                }
            }
        }

        auto polylines = traceBinaryMask(mask.data(), width, height, options);
        if (!polylines.empty()) {
            result[lvl] = std::move(polylines);
        }
    }

    return result;
}

QuantizedImage BitmapTracer::quantizePaletteRGBA(
    const uint8_t* rgbaPixels,
    int width,
    int height,
    int colorLevels
) {
    QuantizedImage out;
    if (!rgbaPixels || width <= 0 || height <= 0) return out;
    out.width = width;
    out.height = height;

    const int targetK = std::clamp(colorLevels, 1, 16);
    const size_t totalPx = static_cast<size_t>(width) * static_cast<size_t>(height);
    out.indices.assign(totalPx, 255);

    struct SamplePx { uint8_t r, g, b; };
    std::vector<SamplePx> samples;
    const size_t maxSamples = 160000;
    const size_t stride = std::max<size_t>(1, totalPx / maxSamples);
    samples.reserve(std::min(totalPx, maxSamples));

    for (size_t i = 0; i < totalPx; i += stride) {
        const uint8_t a = rgbaPixels[i * 4 + 3];
        if (a < 128) continue;
        samples.push_back({rgbaPixels[i * 4 + 0], rgbaPixels[i * 4 + 1], rgbaPixels[i * 4 + 2]});
    }
    if (samples.empty()) {
        for (size_t i = 0; i < totalPx; ++i) {
            if (rgbaPixels[i * 4 + 3] >= 128) {
                samples.push_back({rgbaPixels[i * 4 + 0], rgbaPixels[i * 4 + 1], rgbaPixels[i * 4 + 2]});
            }
        }
    }
    if (samples.empty()) return out;

    // Median-cut initialization for deterministic RGB palette
    struct Bucket { size_t begin, end; };
    std::vector<Bucket> buckets{{0, samples.size()}};

    auto bucketRange = [&](const Bucket& b, int& outAxis, int& outSpan) {
        uint8_t minC[3] = {255, 255, 255};
        uint8_t maxC[3] = {0, 0, 0};
        for (size_t k = b.begin; k < b.end; ++k) {
            minC[0] = std::min(minC[0], samples[k].r); maxC[0] = std::max(maxC[0], samples[k].r);
            minC[1] = std::min(minC[1], samples[k].g); maxC[1] = std::max(maxC[1], samples[k].g);
            minC[2] = std::min(minC[2], samples[k].b); maxC[2] = std::max(maxC[2], samples[k].b);
        }
        const int rSpan = maxC[0] - minC[0];
        const int gSpan = maxC[1] - minC[1];
        const int bSpan = maxC[2] - minC[2];
        if (rSpan >= gSpan && rSpan >= bSpan) { outAxis = 0; outSpan = rSpan; }
        else if (gSpan >= rSpan && gSpan >= bSpan) { outAxis = 1; outSpan = gSpan; }
        else { outAxis = 2; outSpan = bSpan; }
    };

    while (static_cast<int>(buckets.size()) < targetK) {
        int bestIdx = -1;
        int bestAxis = 0;
        double bestScore = 0.0;
        for (size_t bi = 0; bi < buckets.size(); ++bi) {
            if (buckets[bi].end - buckets[bi].begin < 2) continue;
            int axis = 0, span = 0;
            bucketRange(buckets[bi], axis, span);
            if (span <= 0) continue;
            const double score = static_cast<double>(span) * std::sqrt(static_cast<double>(buckets[bi].end - buckets[bi].begin));
            if (score > bestScore) {
                bestScore = score;
                bestIdx = static_cast<int>(bi);
                bestAxis = axis;
            }
        }
        if (bestIdx < 0) break;

        Bucket chosen = buckets[bestIdx];
        const size_t mid = chosen.begin + (chosen.end - chosen.begin) / 2;
        std::nth_element(samples.begin() + static_cast<ptrdiff_t>(chosen.begin),
                         samples.begin() + static_cast<ptrdiff_t>(mid),
                         samples.begin() + static_cast<ptrdiff_t>(chosen.end),
                         [bestAxis](const SamplePx& a, const SamplePx& b) {
                             if (bestAxis == 0) return a.r < b.r;
                             if (bestAxis == 1) return a.g < b.g;
                             return a.b < b.b;
                         });
        buckets[bestIdx] = {chosen.begin, mid};
        buckets.push_back({mid, chosen.end});
    }

    struct Centroid { double r, g, b; };
    std::vector<Centroid> centroids;
    centroids.reserve(buckets.size());
    for (const auto& b : buckets) {
        if (b.end <= b.begin) continue;
        double sr = 0.0, sg = 0.0, sb = 0.0;
        for (size_t k = b.begin; k < b.end; ++k) {
            sr += samples[k].r;
            sg += samples[k].g;
            sb += samples[k].b;
        }
        const double inv = 1.0 / static_cast<double>(b.end - b.begin);
        centroids.push_back({sr * inv, sg * inv, sb * inv});
    }

    // 5 fast k-means refinement iterations on sampled pixels
    std::vector<double> sumR(centroids.size(), 0.0), sumG(centroids.size(), 0.0), sumB(centroids.size(), 0.0);
    std::vector<size_t> counts(centroids.size(), 0);
    for (int iter = 0; iter < 5; ++iter) {
        std::fill(sumR.begin(), sumR.end(), 0.0);
        std::fill(sumG.begin(), sumG.end(), 0.0);
        std::fill(sumB.begin(), sumB.end(), 0.0);
        std::fill(counts.begin(), counts.end(), 0);

        for (const auto& s : samples) {
            size_t bestC = 0;
            double bestDist = 1e18;
            for (size_t ci = 0; ci < centroids.size(); ++ci) {
                const double dr = s.r - centroids[ci].r;
                const double dg = s.g - centroids[ci].g;
                const double db = s.b - centroids[ci].b;
                const double d2 = dr * dr + dg * dg + db * db;
                if (d2 < bestDist) {
                    bestDist = d2;
                    bestC = ci;
                }
            }
            sumR[bestC] += s.r;
            sumG[bestC] += s.g;
            sumB[bestC] += s.b;
            counts[bestC]++;
        }
        for (size_t ci = 0; ci < centroids.size(); ++ci) {
            if (counts[ci] > 0) {
                const double inv = 1.0 / static_cast<double>(counts[ci]);
                centroids[ci].r = sumR[ci] * inv;
                centroids[ci].g = sumG[ci] * inv;
                centroids[ci].b = sumB[ci] * inv;
            }
        }
    }

    // Assign every opaque pixel in the full image to its nearest centroid
    std::fill(sumR.begin(), sumR.end(), 0.0);
    std::fill(sumG.begin(), sumG.end(), 0.0);
    std::fill(sumB.begin(), sumB.end(), 0.0);
    std::fill(counts.begin(), counts.end(), 0);
    size_t opaqueTotal = 0;

    for (size_t i = 0; i < totalPx; ++i) {
        if (rgbaPixels[i * 4 + 3] < 128) continue;
        const double r = rgbaPixels[i * 4 + 0];
        const double g = rgbaPixels[i * 4 + 1];
        const double b = rgbaPixels[i * 4 + 2];
        size_t bestC = 0;
        double bestDist = 1e18;
        for (size_t ci = 0; ci < centroids.size(); ++ci) {
            const double dr = r - centroids[ci].r;
            const double dg = g - centroids[ci].g;
            const double db = b - centroids[ci].b;
            const double d2 = dr * dr + dg * dg + db * db;
            if (d2 < bestDist) {
                bestDist = d2;
                bestC = ci;
            }
        }
        out.indices[i] = static_cast<uint8_t>(bestC);
        sumR[bestC] += r;
        sumG[bestC] += g;
        sumB[bestC] += b;
        counts[bestC]++;
        opaqueTotal++;
    }

    // Build non-empty palette sorted dark -> light and remap indices
    std::vector<size_t> oldToNew(centroids.size(), 255);
    struct TempPal { RgbColor col; size_t origIdx; double luma; };
    std::vector<TempPal> tempPal;
    for (size_t ci = 0; ci < centroids.size(); ++ci) {
        if (counts[ci] == 0) continue;
        const double inv = 1.0 / static_cast<double>(counts[ci]);
        RgbColor rc;
        rc.r = static_cast<uint8_t>(std::clamp(std::lround(sumR[ci] * inv), 0L, 255L));
        rc.g = static_cast<uint8_t>(std::clamp(std::lround(sumG[ci] * inv), 0L, 255L));
        rc.b = static_cast<uint8_t>(std::clamp(std::lround(sumB[ci] * inv), 0L, 255L));
        rc.pixelCount = static_cast<int>(counts[ci]);
        rc.ratio = opaqueTotal > 0 ? static_cast<double>(counts[ci]) / static_cast<double>(opaqueTotal) : 0.0;
        const double luma = 0.299 * rc.r + 0.587 * rc.g + 0.114 * rc.b;
        tempPal.push_back({rc, ci, luma});
    }

    std::sort(tempPal.begin(), tempPal.end(), [](const TempPal& a, const TempPal& b) {
        return a.luma < b.luma;
    });

    out.palette.reserve(tempPal.size());
    for (size_t newIdx = 0; newIdx < tempPal.size(); ++newIdx) {
        oldToNew[tempPal[newIdx].origIdx] = newIdx;
        out.palette.push_back(tempPal[newIdx].col);
    }

    for (size_t i = 0; i < totalPx; ++i) {
        const uint8_t oldIdx = out.indices[i];
        if (oldIdx < oldToNew.size()) {
            out.indices[i] = static_cast<uint8_t>(oldToNew[oldIdx]);
        }
    }

    return out;
}

std::vector<Polyline> BitmapTracer::traceSelectedPaletteColors(
    const QuantizedImage& quantized,
    const std::vector<bool>& selectedMask,
    const TraceOptions& options
) {
    if (quantized.width <= 0 || quantized.height <= 0 || quantized.indices.empty() || selectedMask.empty()) {
        return {};
    }

    const int width = quantized.width;
    const int height = quantized.height;
    std::vector<uint8_t> mask(static_cast<size_t>(width) * static_cast<size_t>(height), 0);
    bool anyForeground = false;

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t pxIdx = static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x);
            const uint8_t idx = quantized.indices[pxIdx];
            if (idx < selectedMask.size() && selectedMask[idx]) {
                mask[pxIdx] = 1;
                anyForeground = true;
            }
        }
    }

    if (!anyForeground) return {};

    return traceBinaryMask(mask.data(), width, height, options);
}

} // namespace degmill::geometry
