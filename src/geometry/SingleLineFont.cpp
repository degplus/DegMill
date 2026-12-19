// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "SingleLineFont.hpp"
#include "ArcOffsetEngine.hpp"
#include "BezierCurve.hpp"
#include <QFile>
#include <QFileInfo>
#include <QXmlStreamReader>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <map>
#include <numbers>
#include <vector>

namespace degmill::geometry {

namespace {

struct StrokePath {
    std::vector<Point2D> points;
};

struct GlyphData {
    double width{500.0};
    std::vector<StrokePath> strokes;
};

using GlyphMap = std::map<QChar, GlyphData>;

GlyphMap loadSvgFont(const QString& resourcePath) {
    GlyphMap glyphs;

    const QString fileName = QFileInfo(resourcePath).fileName();
    const QStringList candidatePaths = {
        resourcePath,
        QStringLiteral("resources/fonts/") + fileName
    };

    QFile file;
    for (const auto& p : candidatePaths) {
        file.setFileName(p);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            break;
        }
    }

    if (!file.isOpen()) {
        return glyphs;
    }

    QXmlStreamReader xml(&file);
    while (!xml.atEnd() && !xml.hasError()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == QStringLiteral("glyph")) {
            const auto attrs = xml.attributes();
            const QString unicodeStr = attrs.value(QStringLiteral("unicode")).toString();
            if (unicodeStr.isEmpty()) continue;
            const QChar ch = unicodeStr[0];

            GlyphData g;
            g.width = attrs.value(QStringLiteral("horiz-adv-x")).toDouble();
            if (g.width <= 0.0) g.width = 500.0;

            const QString dStr = attrs.value(QStringLiteral("d")).toString();
            if (!dStr.isEmpty()) {
                const auto tokens = dStr.split(' ', Qt::SkipEmptyParts);
                StrokePath currentStroke;
                int i = 0;
                while (i < tokens.size()) {
                    const QString& tok = tokens[i];
                    if (tok == QStringLiteral("M")) {
                        if (currentStroke.points.size() >= 2) {
                            g.strokes.push_back(currentStroke);
                        }
                        currentStroke.points.clear();
                        if (i + 2 < tokens.size()) {
                            double x = tokens[i + 1].toDouble();
                            double y = tokens[i + 2].toDouble();
                            currentStroke.points.push_back(Point2D(x, y));
                            i += 3;
                        } else {
                            break;
                        }
                    } else if (tok == QStringLiteral("L")) {
                        if (i + 2 < tokens.size()) {
                            double x = tokens[i + 1].toDouble();
                            double y = tokens[i + 2].toDouble();
                            currentStroke.points.push_back(Point2D(x, y));
                            i += 3;
                        } else {
                            break;
                        }
                    } else {
                        bool okX = false;
                        double x = tok.toDouble(&okX);
                        if (okX && i + 1 < tokens.size()) {
                            bool okY = false;
                            double y = tokens[i + 1].toDouble(&okY);
                            if (okY) {
                                currentStroke.points.push_back(Point2D(x, y));
                                i += 2;
                                continue;
                            }
                        }
                        ++i;
                    }
                }
                if (currentStroke.points.size() >= 2) {
                    g.strokes.push_back(currentStroke);
                }
            }

            glyphs[ch] = g;
        }
    }

    return glyphs;
}

const GlyphMap& getFontGlyphs(SingleLineMode mode) {
    static const GlyphMap sansGlyphs = loadSvgFont(QStringLiteral(":/fonts/fonts/HersheySans1.svg"));
    static const GlyphMap serifGlyphs = loadSvgFont(QStringLiteral(":/fonts/fonts/HersheySerifMed.svg"));
    static const GlyphMap scriptGlyphs = loadSvgFont(QStringLiteral(":/fonts/fonts/HersheyScript1.svg"));

    if (mode == SingleLineMode::HersheySerif) {
        return serifGlyphs.empty() ? sansGlyphs : serifGlyphs;
    }
    if (mode == SingleLineMode::HersheyScript) {
        return scriptGlyphs.empty() ? sansGlyphs : scriptGlyphs;
    }
    return sansGlyphs;
}

struct StrokeCurveSpan {
    bool isBezier{false};
    Point2D p0;
    Point2D c1;
    Point2D c2;
    Point2D p3;
};

Point2D safeUnitVec(const Point2D& v) noexcept {
    const double len = v.length();
    return (len > 1e-12) ? (v * (1.0 / len)) : Point2D(1.0, 0.0);
}

std::vector<double> parameterizeChord(const std::vector<Point2D>& pts) {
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

CubicBezier fitSingleCubicLeastSquares(
    const std::vector<Point2D>& pts,
    const std::vector<double>& u,
    const Point2D& tHat1,
    const Point2D& tHat2
) {
    const Point2D& p0 = pts.front();
    const Point2D& p3 = pts.back();
    const double segLen = p0.distanceTo(p3);

    double c00 = 0.0, c01 = 0.0, c11 = 0.0;
    double x0 = 0.0, x1 = 0.0;

    for (size_t i = 0; i < pts.size(); ++i) {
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

void computeCubicFitError(
    const std::vector<Point2D>& pts,
    const CubicBezier& bez,
    const std::vector<double>& u,
    double& outMaxErrSq,
    size_t& outSplitIdx
) {
    outMaxErrSq = 0.0;
    outSplitIdx = pts.size() / 2;
    for (size_t i = 1; i + 1 < pts.size(); ++i) {
        const Point2D diff = bez.evaluate(u[i]) - pts[i];
        const double dSq = diff.dot(diff);
        if (dSq >= outMaxErrSq) {
            outMaxErrSq = dSq;
            outSplitIdx = i;
        }
    }
}

void reparameterizeCubic(
    const std::vector<Point2D>& pts,
    const CubicBezier& bez,
    std::vector<double>& u
) {
    for (size_t i = 1; i + 1 < pts.size(); ++i) {
        const double t = u[i];
        const Point2D q1 = bez.derivative(t);
        const Point2D q2 = bez.secondDerivative(t);
        const Point2D diff = bez.evaluate(t) - pts[i];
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

void fitCubicChain(
    const std::vector<Point2D>& pts,
    const Point2D& tHat1,
    const Point2D& tHat2,
    double maxErrSq,
    int depth,
    std::vector<StrokeCurveSpan>& outSpans
) {
    const size_t n = pts.size();
    if (n < 2) return;
    if (n == 2) {
        const double dist = pts.front().distanceTo(pts.back()) / 3.0;
        outSpans.push_back({true, pts.front(), pts.front() + tHat1 * dist, pts.back() + tHat2 * dist, pts.back()});
        return;
    }

    std::vector<double> u = parameterizeChord(pts);
    CubicBezier bez = fitSingleCubicLeastSquares(pts, u, tHat1, tHat2);

    double errSq = 0.0;
    size_t splitIdx = n / 2;
    computeCubicFitError(pts, bez, u, errSq, splitIdx);
    if (errSq < maxErrSq) {
        outSpans.push_back({true, bez.p0, bez.p1, bez.p2, bez.p3});
        return;
    }

    if (errSq < maxErrSq * 4.0) {
        for (int iter = 0; iter < 4; ++iter) {
            reparameterizeCubic(pts, bez, u);
            bez = fitSingleCubicLeastSquares(pts, u, tHat1, tHat2);
            computeCubicFitError(pts, bez, u, errSq, splitIdx);
            if (errSq < maxErrSq) {
                outSpans.push_back({true, bez.p0, bez.p1, bez.p2, bez.p3});
                return;
            }
        }
    }

    if (depth >= 8 || n <= 3) {
        outSpans.push_back({true, bez.p0, bez.p1, bez.p2, bez.p3});
        return;
    }

    splitIdx = std::clamp<size_t>(splitIdx, 1, n - 2);
    const Point2D tCenter = safeUnitVec(pts[splitIdx + 1] - pts[splitIdx - 1]);

    std::vector<Point2D> leftPts(pts.begin(), pts.begin() + static_cast<ptrdiff_t>(splitIdx + 1));
    std::vector<Point2D> rightPts(pts.begin() + static_cast<ptrdiff_t>(splitIdx), pts.end());

    fitCubicChain(leftPts, tHat1, tCenter * -1.0, maxErrSq, depth + 1, outSpans);
    fitCubicChain(rightPts, tCenter, tHat2, maxErrSq, depth + 1, outSpans);
}

Polyline smoothStrokeLocked(const std::vector<Point2D>& rawPts, bool isClosed, double scale, double heightMm) {
    std::vector<Point2D> pts;
    pts.reserve(rawPts.size());
    for (const auto& p : rawPts) {
        if (pts.empty() || pts.back().distanceTo(p) > 1e-5) {
            pts.push_back(p);
        }
    }
    while (isClosed && pts.size() > 2 && pts.back().distanceTo(pts.front()) <= 1e-5) {
        pts.pop_back();
    }

    if (pts.size() <= 2 || (isClosed && pts.size() <= 3)) {
        return Polyline(pts, isClosed);
    }

    const size_t n = pts.size();
    const size_t segCount = isClosed ? n : (n - 1);

    // Structural straight runs in Hershey grid coordinates (> 142 grid units)
    // are locked strictly as Line segments so bars/stems never bow.
    constexpr double kStraightGridThreshold = 142.0;
    constexpr double kCornerRad = 58.0 * (std::numbers::pi / 180.0);
    constexpr double kSmoothJunctionRad = 48.0 * (std::numbers::pi / 180.0);

    std::vector<bool> isStraightSeg(segCount, false);
    for (size_t s = 0; s < segCount; ++s) {
        const Point2D& a = pts[s];
        const Point2D& b = pts[(s + 1) % n];
        const double gridLen = a.distanceTo(b) / std::max(scale, 1e-9);
        if (gridLen > kStraightGridThreshold) {
            isStraightSeg[s] = true;
        }
    }

    auto vertexTurnAngle = [&](size_t i) -> double {
        if (!isClosed && (i == 0 || i + 1 >= n)) return std::numbers::pi;
        const Point2D& pPrev = pts[(i + n - 1) % n];
        const Point2D& pCurr = pts[i];
        const Point2D& pNext = pts[(i + 1) % n];
        const Point2D d1 = safeUnitVec(pCurr - pPrev);
        const Point2D d2 = safeUnitVec(pNext - pCurr);
        return std::acos(std::clamp(d1.dot(d2), -1.0, 1.0));
    };

    std::vector<bool> isBreak(n, false);
    std::vector<size_t> breaks;
    for (size_t i = 0; i < n; ++i) {
        bool brk = false;
        if (!isClosed && (i == 0 || i + 1 == n)) {
            brk = true;
        } else {
            const size_t prevSeg = (i + segCount - 1) % segCount;
            const size_t nextSeg = i;
            if (isStraightSeg[prevSeg] || isStraightSeg[nextSeg]) {
                brk = true;
            } else if (vertexTurnAngle(i) > kCornerRad) {
                brk = true;
            }
        }
        if (brk) {
            isBreak[i] = true;
            breaks.push_back(i);
        }
    }

    const double fitErr = std::max(0.015, 0.003 * heightMm);
    const double fitErrSq = fitErr * fitErr;

    std::vector<StrokeCurveSpan> spans;

    if (isClosed && breaks.empty()) {
        // Closed curved loop without straight sides (e.g. Serif/Script 'O'):
        // split at cardinal extrema with shared tangents.
        size_t iMinX = 0, iMaxX = 0, iMinY = 0, iMaxY = 0;
        for (size_t i = 1; i < n; ++i) {
            if (pts[i].x < pts[iMinX].x) iMinX = i;
            if (pts[i].x > pts[iMaxX].x) iMaxX = i;
            if (pts[i].y < pts[iMinY].y) iMinY = i;
            if (pts[i].y > pts[iMaxY].y) iMaxY = i;
        }
        std::vector<size_t> anchors = {iMinX, iMaxY, iMaxX, iMinY};
        std::sort(anchors.begin(), anchors.end());
        std::vector<size_t> filtered;
        for (size_t a : anchors) {
            if (filtered.empty() || a - filtered.back() >= 2) {
                filtered.push_back(a);
            }
        }
        if (filtered.size() >= 2 && (n - filtered.back() + filtered.front()) < 2) {
            filtered.pop_back();
        }
        if (filtered.size() < 2) {
            filtered = {0, n / 2};
        }

        const size_t numArcs = filtered.size();
        for (size_t a = 0; a < numArcs; ++a) {
            const size_t iStart = filtered[a];
            const size_t iEnd = filtered[(a + 1) % numArcs];
            const size_t len = (iEnd > iStart) ? (iEnd - iStart) : (n - iStart + iEnd);
            std::vector<Point2D> sub;
            sub.reserve(len + 1);
            for (size_t s = 0; s <= len; ++s) {
                sub.push_back(pts[(iStart + s) % n]);
            }
            const Point2D tStart = safeUnitVec(pts[(iStart + 1) % n] - pts[(iStart + n - 1) % n]);
            const Point2D tEndFwd = safeUnitVec(pts[(iEnd + 1) % n] - pts[(iEnd + n - 1) % n]);
            fitCubicChain(sub, tStart, tEndFwd * -1.0, fitErrSq, 0, spans);
        }
    } else {
        const size_t runCount = isClosed ? breaks.size() : (breaks.size() - 1);
        for (size_t bi = 0; bi < runCount; ++bi) {
            const size_t idxA = breaks[bi];
            const size_t idxB = breaks[(bi + 1) % breaks.size()];
            const size_t len = (idxB > idxA) ? (idxB - idxA) : (n - idxA + idxB);

            if (len == 1 && isStraightSeg[idxA]) {
                spans.push_back({false, pts[idxA], pts[idxA], pts[idxB], pts[idxB]});
                continue;
            }

            std::vector<Point2D> sub;
            sub.reserve(len + 1);
            for (size_t s = 0; s <= len; ++s) {
                sub.push_back(pts[(idxA + s) % n]);
            }
            if (sub.size() < 2) continue;

            // Compute exact incoming/outgoing tangents, forcing G1 alignment with
            // adjacent locked straight segments when the turn is smooth (<= 48 deg).
            bool smoothFromPrev = false;
            Point2D tStart = safeUnitVec(sub[1] - sub[0]);
            if (isClosed || idxA > 0) {
                const size_t prevSeg = (idxA + segCount - 1) % segCount;
                if (isStraightSeg[prevSeg] && vertexTurnAngle(idxA) <= kSmoothJunctionRad) {
                    tStart = safeUnitVec(pts[idxA] - pts[(idxA + n - 1) % n]);
                    smoothFromPrev = true;
                }
            }

            bool smoothToNext = false;
            Point2D tEndBack = safeUnitVec(sub[sub.size() - 2] - sub.back());
            if (isClosed || idxB + 1 < n) {
                const size_t nextSeg = idxB % segCount;
                if (isStraightSeg[nextSeg] && vertexTurnAngle(idxB) <= kSmoothJunctionRad) {
                    tEndBack = safeUnitVec(pts[idxB] - pts[(idxB + 1) % n]);
                    smoothToNext = true;
                }
            }

            if (sub.size() == 2 && !smoothFromPrev && !smoothToNext) {
                spans.push_back({false, sub.front(), sub.front(), sub.back(), sub.back()});
            } else {
                fitCubicChain(sub, tStart, tEndBack, fitErrSq, 0, spans);
            }
        }
    }

    if (spans.empty()) {
        return Polyline(pts, isClosed);
    }

    Polyline poly(isClosed);
    const size_t spanCount = spans.size();
    for (size_t i = 0; i < spanCount; ++i) {
        const auto& sp = spans[i];
        core::Node2D nd(sp.p0);
        if (i > 0 || isClosed) {
            const auto& prevSp = spans[(i + spanCount - 1) % spanCount];
            if (prevSp.isBezier) {
                nd.handleIn = prevSp.c2;
                nd.hasHandleIn = true;
            }
        }
        if (sp.isBezier) {
            nd.outgoingSpan = core::SegmentType::Bezier;
            nd.handleOut = sp.c1;
            nd.hasHandleOut = true;
        } else {
            nd.outgoingSpan = core::SegmentType::Line;
        }

        if (nd.hasHandleIn || nd.hasHandleOut) {
            Point2D tIn(1.0, 0.0);
            Point2D tOut(1.0, 0.0);
            bool hasInDir = false, hasOutDir = false;
            if (nd.hasHandleIn && nd.point.distanceTo(nd.handleIn) > 1e-6) {
                tIn = safeUnitVec(nd.point - nd.handleIn);
                hasInDir = true;
            } else if (i > 0 || isClosed) {
                const auto& prevSp = spans[(i + spanCount - 1) % spanCount];
                if (prevSp.p3.distanceTo(prevSp.p0) > 1e-6) {
                    tIn = safeUnitVec(prevSp.p3 - prevSp.p0);
                    hasInDir = true;
                }
            }
            if (nd.hasHandleOut && nd.handleOut.distanceTo(nd.point) > 1e-6) {
                tOut = safeUnitVec(nd.handleOut - nd.point);
                hasOutDir = true;
            } else if (sp.p3.distanceTo(sp.p0) > 1e-6) {
                tOut = safeUnitVec(sp.p3 - sp.p0);
                hasOutDir = true;
            }
            if (hasInDir && hasOutDir && tIn.dot(tOut) > 0.985) {
                nd.type = core::NodeType::Smooth;
            }
        }
        poly.addNode(nd);
    }

    if (!isClosed) {
        core::Node2D endNd(spans.back().p3);
        if (spans.back().isBezier) {
            endNd.handleIn = spans.back().c2;
            endNd.hasHandleIn = true;
        }
        poly.addNode(endNd);
    }

    return poly;
}

bool arcFromStartTangentAndEnd(
    const Point2D& p0,
    const Point2D& t0,
    const Point2D& p1,
    ArcSegment& outSeg
) {
    const Point2D w = p1 - p0;
    const double chordLen = w.length();
    if (chordLen < 1e-9) return false;
    const double cross = t0.x * w.y - t0.y * w.x;
    const double dot = t0.x * w.x + t0.y * w.y;
    const double alpha = std::atan2(cross, dot);
    if (std::abs(alpha) < 1e-4) {
        outSeg = ArcSegment::makeLine(p0, p1);
        return true;
    }
    if (std::abs(std::abs(alpha) - std::numbers::pi) < 1e-3) {
        return false;
    }
    const double sinAlpha = std::sin(alpha);
    if (std::abs(sinAlpha) < 1e-7) {
        outSeg = ArcSegment::makeLine(p0, p1);
        return true;
    }
    const double radius = chordLen / (2.0 * std::abs(sinAlpha));
    if (radius > 5000.0 * chordLen) {
        outSeg = ArcSegment::makeLine(p0, p1);
        return true;
    }
    const Point2D n0(-t0.y, t0.x);
    const double signedR = w.dot(w) / (2.0 * w.dot(n0));
    const Point2D center = p0 + n0 * signedR;
    const double a0 = std::atan2(p0.y - center.y, p0.x - center.x);
    const double sweep = 2.0 * alpha;
    outSeg = ArcSegment::makeArc(p0, p1, center, std::abs(signedR), a0, sweep);
    return true;
}

double distToArcSegment(const Point2D& pt, const ArcSegment& seg) {
    if (seg.kind == ArcSegment::Line) {
        const Point2D ab = seg.p1 - seg.p0;
        const double l2 = ab.dot(ab);
        if (l2 < 1e-12) return pt.distanceTo(seg.p0);
        const double t = std::clamp((pt - seg.p0).dot(ab) / l2, 0.0, 1.0);
        return pt.distanceTo(seg.p0 + ab * t);
    }
    const double mid = seg.startAngle + seg.sweep * 0.5;
    double ang = std::atan2(pt.y - seg.center.y, pt.x - seg.center.x);
    while (ang - mid > std::numbers::pi) ang -= 2.0 * std::numbers::pi;
    while (ang - mid < -std::numbers::pi) ang += 2.0 * std::numbers::pi;
    const double rel = (seg.sweep >= 0.0) ? (ang - seg.startAngle) : (seg.startAngle - ang);
    if (rel >= -0.02 && rel <= std::abs(seg.sweep) + 0.02) {
        return std::abs(pt.distanceTo(seg.center) - seg.radius);
    }
    return std::min(pt.distanceTo(seg.p0), pt.distanceTo(seg.p1));
}

void appendExactTangentBiarcs(
    const CubicBezier& bez,
    double tolerance,
    int depth,
    std::vector<ArcSegment>& out
) {
    const double chordLen = bez.p0.distanceTo(bez.p3);
    if (chordLen < 1e-9) return;

    const Point2D v = bez.p3 - bez.p0;
    const Point2D vUnit = safeUnitVec(v);
    const double d1 = std::abs((bez.p1 - bez.p0).x * (-vUnit.y) + (bez.p1 - bez.p0).y * vUnit.x);
    const double d2 = std::abs((bez.p2 - bez.p0).x * (-vUnit.y) + (bez.p2 - bez.p0).y * vUnit.x);
    if (std::max(d1, d2) <= tolerance * 0.5 || depth >= 8) {
        out.push_back(ArcSegment::makeLine(bez.p0, bez.p3));
        return;
    }

    const Point2D t0 = bez.tangent(0.0);
    const Point2D t1 = bez.tangent(1.0);
    const Point2D tSum = t0 + t1;
    const double a = 2.0 * (1.0 - t0.dot(t1));
    const double b = 2.0 * v.dot(tSum);
    const double c = -v.dot(v);

    double d = -1.0;
    if (a > 1e-8) {
        const double disc = b * b - 4.0 * a * c;
        if (disc >= 0.0) {
            d = (-b + std::sqrt(disc)) / (2.0 * a);
        }
    } else if (std::abs(v.dot(tSum)) > 1e-8) {
        d = v.dot(v) / (2.0 * v.dot(tSum));
    }

    if (d > 1e-7 && d < chordLen * 4.0) {
        const Point2D q1 = bez.p0 + t0 * d;
        const Point2D q2 = bez.p3 - t1 * d;
        const Point2D jPt = (q1 + q2) * 0.5;
        const Point2D tMid = safeUnitVec(q2 - q1);

        ArcSegment seg1, seg2;
        if (arcFromStartTangentAndEnd(bez.p0, t0, jPt, seg1) &&
            arcFromStartTangentAndEnd(jPt, tMid, bez.p3, seg2)) {
            double maxDev = 0.0;
            constexpr int kSamples = 16;
            for (int i = 1; i < kSamples; ++i) {
                const Point2D pt = bez.evaluate(static_cast<double>(i) / kSamples);
                const double dist = std::min(distToArcSegment(pt, seg1), distToArcSegment(pt, seg2));
                maxDev = std::max(maxDev, dist);
                if (maxDev > tolerance) break;
            }
            if (maxDev <= tolerance) {
                out.push_back(seg1);
                out.push_back(seg2);
                return;
            }
        }
    }

    auto [left, right] = bez.subdivide(0.5);
    appendExactTangentBiarcs(left, tolerance, depth + 1, out);
    appendExactTangentBiarcs(right, tolerance, depth + 1, out);
}

Polyline convertBezierPolylineToTangentArcs(const Polyline& bezPoly, double tolerance) {
    const size_t n = bezPoly.pointCount();
    if (n < 2) return bezPoly;

    std::vector<ArcSegment> segs;
    const size_t segCount = bezPoly.isClosed() ? n : (n - 1);
    for (size_t i = 0; i < segCount; ++i) {
        const auto& nA = bezPoly.nodeAt(i);
        const auto& nB = bezPoly.nodeAt((i + 1) % n);
        if (nA.outgoingSpan == core::SegmentType::Bezier && (nA.hasHandleOut || nB.hasHandleIn)) {
            const Point2D c1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const Point2D c2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            const CubicBezier bez(nA.point, c1, c2, nB.point);
            appendExactTangentBiarcs(bez, tolerance, 0, segs);
        } else if (nA.point.distanceTo(nB.point) > 1e-9) {
            segs.push_back(ArcSegment::makeLine(nA.point, nB.point));
        }
    }

    Polyline out = ArcOffsetEngine::toPolyline(segs, bezPoly.isClosed());
    const size_t m = out.pointCount();
    if (m < 2) return out;
    const size_t outSegs = out.isClosed() ? m : (m - 1);

    auto spanTangent = [&](size_t idx, bool atEnd) -> Point2D {
        const auto& a = out.nodeAt(idx);
        const auto& b = out.nodeAt((idx + 1) % m);
        if (a.outgoingSpan == core::SegmentType::Arc && std::abs(a.bulge) > 1e-6) {
            const Point2D chord = safeUnitVec(b.point - a.point);
            const double rot = 2.0 * std::atan(a.bulge) * (atEnd ? 1.0 : -1.0);
            const double c = std::cos(rot), s = std::sin(rot);
            return Point2D(chord.x * c - chord.y * s, chord.x * s + chord.y * c);
        }
        return safeUnitVec(b.point - a.point);
    };

    for (size_t i = 0; i < m; ++i) {
        if (!out.isClosed() && (i == 0 || i + 1 == m)) continue;
        const Point2D tIn = spanTangent((i + outSegs - 1) % outSegs, true);
        const Point2D tOut = spanTangent(i % outSegs, false);
        if (tIn.dot(tOut) > 0.985) {
            out.nodeAt(i).type = core::NodeType::Smooth;
        }
    }
    return out;
}

} // namespace

std::vector<Polyline> SingleLineFont::generateStrokes(
    const std::string& text,
    double heightMm,
    const Point2D& origin,
    double trackingMm,
    SingleLineMode mode
) {
    std::vector<Polyline> result;
    if (text.empty() || heightMm <= 0.0) return result;

    const auto& glyphTable = getFontGlyphs(mode);
    if (glyphTable.empty()) return result;

    constexpr double kCapHeightGrid = 662.0; // Standard Hershey capital letter grid height (baseline at y=0)
    const double scale = heightMm / kCapHeightGrid;

    double penX = origin.x;
    const double penY = origin.y;

    const QString qText = QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));

    for (const QChar& ch : qText) {
        if (ch == QLatin1Char('\n')) {
            continue;
        }

        auto it = glyphTable.find(ch);
        if (it == glyphTable.end()) {
            it = glyphTable.find(QLatin1Char('?'));
        }
        if (it == glyphTable.end()) {
            it = glyphTable.find(QLatin1Char(' '));
        }
        if (it == glyphTable.end()) {
            penX += 378.0 * scale + trackingMm;
            continue;
        }

        const auto& glyph = it->second;

        for (const auto& stroke : glyph.strokes) {
            if (stroke.points.size() < 2) continue;
            std::vector<Point2D> scaledPts;
            scaledPts.reserve(stroke.points.size());
            for (const auto& pt : stroke.points) {
                scaledPts.emplace_back(penX + pt.x * scale, penY + pt.y * scale);
            }

            bool closed = false;
            if (scaledPts.size() >= 3 && scaledPts.front().distanceTo(scaledPts.back()) < 1e-4) {
                scaledPts.pop_back();
                closed = true;
            }

            Polyline poly = smoothStrokeLocked(scaledPts, closed, scale, heightMm);
            if (mode == SingleLineMode::SmoothArcs) {
                const double biarcTol = std::max(0.005, 0.0015 * heightMm);
                poly = convertBezierPolylineToTangentArcs(poly, biarcTol);
            }

            result.push_back(std::move(poly));
        }

        penX += glyph.width * scale + trackingMm;
    }

    return result;
}

BoundingBox2D SingleLineFont::measureText(
    const std::string& text,
    double heightMm,
    double trackingMm,
    SingleLineMode mode
) {
    auto strokes = generateStrokes(text, heightMm, {0.0, 0.0}, trackingMm, mode);
    BoundingBox2D bbox;
    for (const auto& stroke : strokes) {
        bbox.expandToInclude(stroke.boundingBox());
    }
    return bbox;
}

} // namespace degmill::geometry
