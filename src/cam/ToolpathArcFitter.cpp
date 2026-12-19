// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "ToolpathArcFitter.hpp"

namespace degmill::cam {

namespace {

// Compute exterior turning angle in radians between incoming vector (pCur - pPrev) and outgoing (pNext - pCur)
double turningAngleRad(
    const postp::ToolpathPoint& pPrev,
    const postp::ToolpathPoint& pCur,
    const postp::ToolpathPoint& pNext
) {
    const double ux = pCur.x - pPrev.x;
    const double uy = pCur.y - pPrev.y;
    const double vx = pNext.x - pCur.x;
    const double vy = pNext.y - pCur.y;
    const double lenU = std::hypot(ux, uy);
    const double lenV = std::hypot(vx, vy);
    if (lenU < 1e-7 || lenV < 1e-7) return 0.0;

    const double dot = (ux * vx + uy * vy) / (lenU * lenV);
    const double clampedDot = std::clamp(dot, -1.0, 1.0);
    return std::acos(clampedDot);
}

} // namespace

std::vector<postp::ToolpathPoint> ToolpathArcFitter::fitCuttingSequence(
    const std::vector<postp::ToolpathPoint>& seq,
    double tol
) const {
    if (seq.size() < 3) {
        return seq;
    }

    const double effectiveTol = std::max(m_config.minArcSagitta, (tol > 0.0) ? tol : m_config.tolerance);
    const double maxCornerAngleRad = m_config.maxCornerAngleDeg * (std::numbers::pi / 180.0);
    const size_t nPts = seq.size();
    std::vector<postp::ToolpathPoint> result;
    result.reserve(nPts);

    // Initial starting anchor point (e.g. plunge position)
    result.push_back(seq[0]);

    size_t curr = 0;
    while (curr + 1 < nPts) {
        size_t bestArcEnd = curr;
        double bestArcCx = 0.0;
        double bestArcCy = 0.0;
        bool bestArcIsCW = false;

        const size_t maxArcLookahead = std::min(nPts, curr + 64);
        for (size_t j = curr + 2; j < maxArcLookahead; ++j) {
            // Cannot span across moves with different feed rates
            if (std::abs(seq[j].feedRate - seq[curr + 1].feedRate) > 1e-3) {
                break;
            }

            // 1. Sharp corner check: an arc span is strictly prohibited from containing or crossing a sharp corner
            bool hasSharpCorner = false;
            for (size_t k = curr + 1; k < j; ++k) {
                const double turnAngle = turningAngleRad(seq[k - 1], seq[k], seq[k + 1]);
                if (turnAngle > maxCornerAngleRad) {
                    hasSharpCorner = true;
                    break;
                }
            }
            if (hasSharpCorner) {
                // Interior sharp corner encountered: cannot extend arc to or past this vertex
                break;
            }

            const auto& pA = seq[curr];
            const auto& pB = seq[j];
            const auto& pM = seq[curr + (j - curr) / 2];

            // Collinearity check via cross product determinant
            const double D = 2.0 * (pA.x * (pM.y - pB.y) + pM.x * (pB.y - pA.y) + pB.x * (pA.y - pM.y));
            if (std::abs(D) < 1e-7) break; // Collinear -> cannot form a circular arc

            // Circle center (Ux, Uy)
            const double Ux = ((pA.x * pA.x + pA.y * pA.y) * (pM.y - pB.y) +
                               (pM.x * pM.x + pM.y * pM.y) * (pB.y - pA.y) +
                               (pB.x * pB.x + pB.y * pB.y) * (pA.y - pM.y)) / D;
            const double Uy = ((pA.x * pA.x + pA.y * pA.y) * (pB.x - pM.x) +
                               (pM.x * pM.x + pM.y * pM.y) * (pA.x - pB.x) +
                               (pB.x * pB.x + pB.y * pB.y) * (pM.x - pA.x)) / D;
            const double R = std::hypot(pA.x - Ux, pA.y - Uy);

            if (R < m_config.minArcRadius || R > m_config.maxArcRadius) break;

            // Direction orientation (signed cross product)
            const double cross = (pM.x - pA.x) * (pB.y - pM.y) - (pM.y - pA.y) * (pB.x - pM.x);
            const bool isCW = (cross < 0.0);

            // Angular sweep limit <= 180 degrees per arc span
            double thA = std::atan2(pA.y - Uy, pA.x - Ux);
            double thB = std::atan2(pB.y - Uy, pB.x - Ux);
            double sweep = isCW ? (thA - thB) : (thB - thA);
            while (sweep < 0.0) sweep += 2.0 * std::numbers::pi;
            while (sweep > 2.0 * std::numbers::pi) sweep -= 2.0 * std::numbers::pi;
            if (sweep > m_config.maxSweepRadians) break;

            // 2. Segment length uniformity: prevent bridging long straight walls (e.g. 24mm) with small fillet chords (0.2mm)
            double minSegLen = std::numeric_limits<double>::max();
            double maxSegLen = 0.0;
            for (size_t k = curr; k < j; ++k) {
                const double segLen = std::hypot(seq[k + 1].x - seq[k].x, seq[k + 1].y - seq[k].y);
                minSegLen = std::min(minSegLen, segLen);
                maxSegLen = std::max(maxSegLen, segLen);
            }
            if (maxSegLen > 1.0 && maxSegLen > m_config.maxSegLengthRatio * minSegLen) break;

            // 3. Every individual chord segment must satisfy chordLen <= maxChordToRadiusRatio * R
            bool allFit = true;
            const double maxChordLen = m_config.maxChordToRadiusRatio * R;
            for (size_t k = curr; k < j; ++k) {
                const double segLen = std::hypot(seq[k + 1].x - seq[k].x, seq[k + 1].y - seq[k].y);
                if (segLen > maxChordLen) {
                    allFit = false;
                    break;
                }
            }
            if (!allFit) break;

            // 4. Monotonic curvature direction check: no inflection / reversal of sign across the arc
            for (size_t k = curr + 1; k < j; ++k) {
                const double kCross = (seq[k].x - seq[k - 1].x) * (seq[k + 1].y - seq[k].y) -
                                      (seq[k].y - seq[k - 1].y) * (seq[k + 1].x - seq[k].x);
                if (isCW && kCross > 1e-6) {
                    allFit = false;
                    break;
                }
                if (!isCW && kCross < -1e-6) {
                    allFit = false;
                    break;
                }
            }
            if (!allFit) break;

            // 5. All intermediate points must lie within tolerance of radius R
            for (size_t k = curr + 1; k < j; ++k) {
                const double distK = std::hypot(seq[k].x - Ux, seq[k].y - Uy);
                if (std::abs(distK - R) > effectiveTol) {
                    allFit = false;
                    break;
                }
            }

            if (allFit) {
                if (sweep >= m_config.minSweepRadians) {
                    bestArcEnd = j;
                    bestArcCx = Ux;
                    bestArcCy = Uy;
                    bestArcIsCW = isCW;
                }
            } else {
                break;
            }
        }

        if (bestArcEnd > curr + 1) {
            // Check final candidate arc sagitta (slight arc remover)
            const auto& pA = seq[curr];
            const auto& pB = seq[bestArcEnd];
            const double chordMidX = (pA.x + pB.x) * 0.5;
            const double chordMidY = (pA.y + pB.y) * 0.5;
            const double dChordMid = std::hypot(chordMidX - bestArcCx, chordMidY - bestArcCy);
            const double finalR = std::hypot(pA.x - bestArcCx, pA.y - bestArcCy);
            const double finalSagitta = std::abs(finalR - dChordMid);

            if (finalSagitta >= m_config.minArcSagitta) {
                // Emit circular arc split at cardinal axes (0, 90, 180, 270 deg) to bestArcEnd
                postp::ToolpathPoint arcPt = seq[bestArcEnd];
                arcPt.motion = bestArcIsCW ? postp::MotionType::ArcCW : postp::MotionType::ArcCCW;
                arcPt.isArc = true;
                arcPt.i = bestArcCx - seq[curr].x;
                arcPt.j = bestArcCy - seq[curr].y;
                postp::PostProcessor::splitArcAtCardinalAxes(seq[curr], arcPt, result);
                curr = bestArcEnd;
                continue;
            }
        }

        // Try to find the longest straight line segment
        size_t bestLineEnd = curr + 1;
        const size_t maxLineLookahead = std::min(nPts, curr + 128);
        for (size_t j = curr + 2; j < maxLineLookahead; ++j) {
            // Cannot span across moves with different feed rates
            if (std::abs(seq[j].feedRate - seq[curr + 1].feedRate) > 1e-3) {
                break;
            }

            // A straight line cannot jump over a sharp corner
            bool hasSharpCorner = false;
            for (size_t k = curr + 1; k < j; ++k) {
                const double turnAngle = turningAngleRad(seq[k - 1], seq[k], seq[k + 1]);
                if (turnAngle > maxCornerAngleRad) {
                    hasSharpCorner = true;
                    break;
                }
            }
            if (hasSharpCorner) break;

            const auto& pA = seq[curr];
            const auto& pB = seq[j];
            const double chordLen = std::hypot(pB.x - pA.x, pB.y - pA.y);
            if (chordLen < 1e-6) break;

            bool allOnLine = true;
            for (size_t k = curr + 1; k < j; ++k) {
                const auto& pK = seq[k];
                const double dist = std::abs((pB.y - pA.y) * pK.x - (pB.x - pA.x) * pK.y + pB.x * pA.y - pB.y * pA.x) / chordLen;
                if (dist > effectiveTol) {
                    allOnLine = false;
                    break;
                }
            }
            if (allOnLine) {
                bestLineEnd = j;
            } else {
                break;
            }
        }

        postp::ToolpathPoint linePt = seq[bestLineEnd];
        linePt.motion = postp::MotionType::LinearFeed;
        linePt.isArc = false;
        linePt.i = 0.0;
        linePt.j = 0.0;
        result.push_back(linePt);
        curr = bestLineEnd;
    }

    return result;
}

std::vector<postp::ToolpathPoint> ToolpathArcFitter::fitToolpath(
    const std::vector<postp::ToolpathPoint>& points,
    double toleranceOverride
) const {
    if (points.size() < 3) return points;

    const double tol = (toleranceOverride > 0.0) ? toleranceOverride : m_config.tolerance;
    std::vector<postp::ToolpathPoint> result;
    result.reserve(points.size());

    std::vector<postp::ToolpathPoint> cuttingSeq;

    auto flushCuttingSeq = [&]() {
        if (cuttingSeq.empty()) return;
        if (cuttingSeq.size() >= 3) {
            auto fitted = fitCuttingSequence(cuttingSeq, tol);
            for (const auto& pt : fitted) {
                result.push_back(pt);
            }
        } else {
            for (const auto& pt : cuttingSeq) {
                result.push_back(pt);
            }
        }
        cuttingSeq.clear();
    };

    for (size_t i = 0; i < points.size(); ++i) {
        const auto& pt = points[i];

        // Rapid moves or pre-existing arcs break cutting passes and are flushed directly
        if (pt.motion == postp::MotionType::Rapid || pt.isArc ||
            pt.motion == postp::MotionType::ArcCW || pt.motion == postp::MotionType::ArcCCW) {
            flushCuttingSeq();
            result.push_back(pt);
            continue;
        }

        // Check if point belongs to current constant-Z cutting pass
        if (cuttingSeq.empty()) {
            cuttingSeq.push_back(pt);
        } else {
            const double deltaZ = std::abs(pt.z - cuttingSeq.back().z);
            if (deltaZ < 1e-4) {
                cuttingSeq.push_back(pt);
            } else {
                // Z height changed (plunge, ramp, or vertical step)
                flushCuttingSeq();
                cuttingSeq.push_back(pt);
            }
        }
    }
    flushCuttingSeq();

    return result;
}

} // namespace degmill::cam
