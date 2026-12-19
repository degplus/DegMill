// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "TwoRailSweep.hpp"
#include "ReliefCompositor.hpp"
#include "ReliefCurveUtils.hpp"
#include "ReliefLayer.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

namespace {

struct PreparedSection {
    SampledReliefProfile prof;
    double uPos{0.0};
    bool flip{false};
};

double wrap01(double u) noexcept {
    double r = std::fmod(u, 1.0);
    if (r < 0.0) r += 1.0;
    return r;
}

std::vector<PreparedSection> prepareSections(const TwoRailSweepConfig& config) {
    std::vector<PreparedSection> out;
    for (const auto& sec : config.crossSections) {
        if (sec.profile.pointCount() < 2 || sec.profile.isClosed()) continue;
        PreparedSection ps;
        ps.prof.build(sec.profile);
        if (!ps.prof.valid) continue;
        ps.uPos = std::clamp(sec.railPosition, 0.0, 1.0);
        ps.flip = sec.flipProfile;
        out.push_back(std::move(ps));
    }

    if (out.size() >= 2) {
        bool allZero = true;
        for (const auto& s : out) {
            if (std::abs(s.uPos) > 1e-6) {
                allZero = false;
                break;
            }
        }
        if (allZero) {
            for (size_t i = 0; i < out.size(); ++i) {
                out[i].uPos = static_cast<double>(i) / static_cast<double>(out.size() - 1);
            }
        } else {
            std::stable_sort(out.begin(), out.end(), [](const PreparedSection& a, const PreparedSection& b) {
                return a.uPos < b.uPos;
            });
        }
    }
    return out;
}

struct LoftSegmentSample {
    size_t i0{0};
    size_t i1{0};
    double alpha{0.0};
};

LoftSegmentSample resolveLoftSegment(
    const std::vector<PreparedSection>& sections,
    double u,
    bool smoothBlend
) noexcept {
    if (sections.size() <= 1) return {0, 0, 0.0};
    const double uc = std::clamp(u, 0.0, 1.0);
    if (uc <= sections.front().uPos) return {0, 0, 0.0};
    const size_t last = sections.size() - 1;
    if (uc >= sections.back().uPos) return {last, last, 0.0};

    for (size_t i = 0; i < last; ++i) {
        const double u0 = sections[i].uPos;
        const double u1 = sections[i + 1].uPos;
        if (uc >= u0 && uc <= u1) {
            const double span = u1 - u0;
            double alpha = (span > 1e-9) ? std::clamp((uc - u0) / span, 0.0, 1.0) : 0.0;
            if (smoothBlend) {
                alpha = 0.5 - 0.5 * std::cos(std::numbers::pi * alpha);
            }
            return {i, i + 1, alpha};
        }
    }
    return {last, last, 0.0};
}

double evaluateLoftedProfile(
    const std::vector<PreparedSection>& sections,
    double u,
    double v,
    bool smoothBlend
) noexcept {
    if (sections.empty()) {
        const double centered = 2.0 * std::clamp(v, 0.0, 1.0) - 1.0;
        return std::sqrt(std::max(0.0, 1.0 - centered * centered)) * 5.0;
    }
    const auto seg = resolveLoftSegment(sections, u, smoothBlend);
    const double z0 = sections[seg.i0].prof.evalZ(v, sections[seg.i0].flip, false);
    if (seg.i0 == seg.i1) return z0;
    const double z1 = sections[seg.i1].prof.evalZ(v, sections[seg.i1].flip, false);
    return z0 * (1.0 - seg.alpha) + z1 * seg.alpha;
}

double evaluateLoftedProfileWidth(
    const std::vector<PreparedSection>& sections,
    double u,
    bool smoothBlend
) noexcept {
    if (sections.empty()) return 10.0;
    const auto seg = resolveLoftSegment(sections, u, smoothBlend);
    const double w0 = std::max(1e-4, sections[seg.i0].prof.width);
    if (seg.i0 == seg.i1) return w0;
    const double w1 = std::max(1e-4, sections[seg.i1].prof.width);
    return w0 * (1.0 - seg.alpha) + w1 * seg.alpha;
}

} // namespace

void TwoRailSweep::ParametricRail::build(
    const core::Polyline& poly,
    bool reverse,
    size_t /*numSubdivisions*/
) {
    samples.clear();
    cumulativeLengths.clear();
    spanStartSampleIdx.clear();
    spanLengths.clear();
    totalLength = 0.0;
    isClosed = poly.isClosed();

    const size_t n = poly.pointCount();
    if (n < 2) return;

    core::Polyline working = poly;
    if (reverse) {
        working.reverse();
    }

    const size_t segCount = isClosed ? n : (n - 1);
    samples.reserve(segCount * 8 + 1);
    samples.push_back(working.pointAt(0));

    for (size_t i = 0; i < segCount; ++i) {
        spanStartSampleIdx.push_back(samples.size() - 1);
        const size_t beforeIdx = samples.size() - 1;
        appendSpanTessellated(working.nodeAt(i), working.nodeAt((i + 1) % n), samples, 0.03);
        double spanLen = 0.0;
        for (size_t k = beforeIdx + 1; k < samples.size(); ++k) {
            spanLen += samples[k].distanceTo(samples[k - 1]);
        }
        spanLengths.push_back(spanLen);
    }
    spanStartSampleIdx.push_back(samples.size() - 1);

    if (samples.size() < 2) return;
    cumulativeLengths.reserve(samples.size());
    cumulativeLengths.push_back(0.0);
    for (size_t i = 1; i < samples.size(); ++i) {
        const double segLen = samples[i].distanceTo(samples[i - 1]);
        totalLength += segLen;
        cumulativeLengths.push_back(totalLength);
    }
}

core::Point2D TwoRailSweep::ParametricRail::sampleAt(double u) const {
    if (samples.empty()) return core::Point2D(0.0, 0.0);
    if (samples.size() == 1 || totalLength <= 1e-9) return samples.front();

    const double uc = isClosed ? wrap01(u) : std::clamp(u, 0.0, 1.0);
    const double targetS = uc * totalLength;
    auto it = std::lower_bound(cumulativeLengths.begin(), cumulativeLengths.end(), targetS);
    if (it == cumulativeLengths.begin()) return samples.front();
    if (it == cumulativeLengths.end()) return samples.back();

    const size_t idx = static_cast<size_t>(std::distance(cumulativeLengths.begin(), it));
    const size_t prevIdx = idx - 1;
    const double s0 = cumulativeLengths[prevIdx];
    const double s1 = cumulativeLengths[idx];
    const double segLen = s1 - s0;
    const double t = (segLen > 1e-9) ? (targetS - s0) / segLen : 0.0;

    const auto& p0 = samples[prevIdx];
    const auto& p1 = samples[idx];
    return core::Point2D(p0.x + t * (p1.x - p0.x), p0.y + t * (p1.y - p0.y));
}

core::Point2D TwoRailSweep::ParametricRail::sampleBySpan(double u) const {
    if (spanLengths.empty() || spanStartSampleIdx.size() < 2) {
        return sampleAt(u);
    }
    const double uc = isClosed ? wrap01(u) : std::clamp(u, 0.0, 1.0);
    const size_t nSpans = spanLengths.size();
    const double scaled = uc * static_cast<double>(nSpans);
    const size_t sIdx = std::min(nSpans - 1, static_cast<size_t>(std::floor(scaled)));
    const double localU = scaled - static_cast<double>(sIdx);

    const size_t iStart = spanStartSampleIdx[sIdx];
    const size_t iEnd = spanStartSampleIdx[sIdx + 1];
    if (iEnd <= iStart) return samples[std::min(iStart, samples.size() - 1)];

    const double sBase = cumulativeLengths[iStart];
    const double sSpan = cumulativeLengths[iEnd] - sBase;
    if (sSpan <= 1e-9) return samples[iStart];

    const double targetS = sBase + localU * sSpan;
    auto it = std::lower_bound(
        cumulativeLengths.begin() + static_cast<std::ptrdiff_t>(iStart),
        cumulativeLengths.begin() + static_cast<std::ptrdiff_t>(iEnd + 1),
        targetS);
    if (it == cumulativeLengths.begin() + static_cast<std::ptrdiff_t>(iStart)) return samples[iStart];
    if (it == cumulativeLengths.begin() + static_cast<std::ptrdiff_t>(iEnd + 1)) return samples[iEnd];

    const size_t idx = static_cast<size_t>(std::distance(cumulativeLengths.begin(), it));
    const size_t prevIdx = idx - 1;
    const double len = cumulativeLengths[idx] - cumulativeLengths[prevIdx];
    const double t = (len > 1e-9) ? (targetS - cumulativeLengths[prevIdx]) / len : 0.0;
    return core::Point2D(
        samples[prevIdx].x + t * (samples[idx].x - samples[prevIdx].x),
        samples[prevIdx].y + t * (samples[idx].y - samples[prevIdx].y));
}

bool TwoRailSweep::isValidConfig(const TwoRailSweepConfig& config, std::string* outReason) {
    if (config.leftRail.pointCount() < 2) {
        if (outReason) *outReason = "Select Rail 1 (2+ nodes).";
        return false;
    }
    if (config.rightRail.pointCount() < 2) {
        if (outReason) *outReason = "Select Rail 2 (2+ nodes).";
        return false;
    }
    for (const auto& sec : config.crossSections) {
        if (sec.profile.isClosed()) {
            if (outReason) *outReason = "Cross-section profiles must be OPEN vectors.";
            return false;
        }
    }
    if (prepareSections(config).empty() && !config.crossSections.empty()) {
        if (outReason) *outReason = "Select at least one valid open Cross-Section (2+ nodes).";
        return false;
    }
    return true;
}

bool TwoRailSweep::generateContribution(
    const TwoRailSweepConfig& config,
    const core::StockMaterial& stock,
    int gridWidth,
    int gridHeight,
    HeightfieldMatrix& outContribution,
    std::vector<uint8_t>& outCoverageMask
) {
    if (!isValidConfig(config)) {
        return false;
    }

    const int w = std::max(1, gridWidth);
    const int h = std::max(1, gridHeight);
    outContribution = HeightfieldMatrix(w, h, stock.width, stock.height, 0.0f);
    outCoverageMask.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

    ParametricRail leftRail;
    ParametricRail rightRail;
    leftRail.build(config.leftRail, config.reverseRail1);
    rightRail.build(config.rightRail, config.reverseRail2);
    if (leftRail.samples.size() < 2 || rightRail.samples.size() < 2) {
        return false;
    }

    const std::vector<PreparedSection> sections = prepareSections(config);
    const bool useSpanAlign = config.sweepBetweenSpans &&
                              leftRail.spanCount() > 0 &&
                              leftRail.spanCount() == rightRail.spanCount();

    double rightUOffset = 0.0;
    const bool bothClosed = leftRail.isClosed && rightRail.isClosed;
    if (bothClosed) {
        if (config.alignClosedSeam) {
            const core::Point2D pStart = leftRail.sampleAt(0.0);
            constexpr int kProbeSteps = 360;
            double bestDistSq = std::numeric_limits<double>::max();
            for (int k = 0; k < kProbeSteps; ++k) {
                const double uTest = static_cast<double>(k) / static_cast<double>(kProbeSteps);
                const core::Point2D q = rightRail.sampleAt(uTest);
                const double d2 = (q.x - pStart.x) * (q.x - pStart.x) + (q.y - pStart.y) * (q.y - pStart.y);
                if (d2 < bestDistSq) {
                    bestDistSq = d2;
                    rightUOffset = uTest;
                }
            }
        }
        rightUOffset = wrap01(rightUOffset + config.closedSeamShift);
    }

    auto sampleLeft = [&](double u) -> core::Point2D {
        return useSpanAlign ? leftRail.sampleBySpan(u) : leftRail.sampleAt(u);
    };
    auto sampleRight = [&](double u) -> core::Point2D {
        const double ur = bothClosed ? wrap01(u + rightUOffset) : u;
        return useSpanAlign ? rightRail.sampleBySpan(ur) : rightRail.sampleAt(ur);
    };

    const auto stockBounds = stock.physicalBounds();
    const double x0 = stockBounds.minPoint.x;
    const double y0 = stockBounds.minPoint.y;
    const double dx = stock.width / (w > 1 ? (w - 1) : 1);
    const double dy = stock.height / (h > 1 ? (h - 1) : 1);

    const int nU = std::clamp(std::max(w, h) * 2, 96, 900);
    const int nV = std::clamp(std::max(w, h) / 2, 40, 220);

    std::vector<double> uVals(static_cast<size_t>(nU));
    std::vector<core::Point2D> lPts(static_cast<size_t>(nU));
    std::vector<core::Point2D> rPts(static_cast<size_t>(nU));
    std::vector<double> scales(static_cast<size_t>(nU));
    for (int i = 0; i < nU; ++i) {
        const double u = static_cast<double>(i) / static_cast<double>(nU - 1);
        uVals[i] = u;
        lPts[i] = sampleLeft(u);
        rPts[i] = sampleRight(u);
        const double widthAtU = lPts[i].distanceTo(rPts[i]);
        const double refProfileW = evaluateLoftedProfileWidth(sections, u, config.smoothSectionBlend);
        scales[i] = (config.scalingMode == SweepScalingMode::Proportional)
            ? (widthAtU / refProfileW)
            : 1.0;
    }

    std::vector<double> vVals(static_cast<size_t>(nV));
    for (int j = 0; j < nV; ++j) {
        vVals[j] = static_cast<double>(j) / static_cast<double>(nV - 1);
    }

    // Precompute profile Z(u, v) grid so inner raster loop stays lightweight
    std::vector<double> zGrid(static_cast<size_t>(nU) * static_cast<size_t>(nV), 0.0);
#if defined(_OPENMP)
#pragma omp parallel for schedule(static)
#endif
    for (int i = 0; i < nU; ++i) {
        const double u = uVals[i];
        const double s = scales[i] * config.heightScale;
        const size_t row = static_cast<size_t>(i) * static_cast<size_t>(nV);
        for (int j = 0; j < nV; ++j) {
            const double baseZ = evaluateLoftedProfile(sections, u, vVals[j], config.smoothSectionBlend);
            zGrid[row + static_cast<size_t>(j)] = baseZ * s + config.zOffset;
        }
    }

    struct GridTriangle {
        core::Point3D v0, v1, v2;
    };
    std::vector<GridTriangle> triangles;
    triangles.reserve(static_cast<size_t>(nU - 1) * static_cast<size_t>(nV - 1) * 2);

    for (int i = 0; i < nU - 1; ++i) {
        const auto& l0 = lPts[i];
        const auto& r0 = rPts[i];
        const auto& l1 = lPts[i + 1];
        const auto& r1 = rPts[i + 1];
        const size_t row0 = static_cast<size_t>(i) * static_cast<size_t>(nV);
        const size_t row1 = static_cast<size_t>(i + 1) * static_cast<size_t>(nV);

        for (int j = 0; j < nV - 1; ++j) {
            const double v0 = vVals[j];
            const double v1 = vVals[j + 1];

            const core::Point3D pt00(l0.x + v0 * (r0.x - l0.x), l0.y + v0 * (r0.y - l0.y), zGrid[row0 + j]);
            const core::Point3D pt10(l1.x + v0 * (r1.x - l1.x), l1.y + v0 * (r1.y - l1.y), zGrid[row1 + j]);
            const core::Point3D pt01(l0.x + v1 * (r0.x - l0.x), l0.y + v1 * (r0.y - l0.y), zGrid[row0 + j + 1]);
            const core::Point3D pt11(l1.x + v1 * (r1.x - l1.x), l1.y + v1 * (r1.y - l1.y), zGrid[row1 + j + 1]);

            triangles.push_back({pt00, pt10, pt11});
            triangles.push_back({pt00, pt11, pt01});
        }
    }

    // Rasterize triangles into heightfield matrix aligned to StockMaterial bounds
    for (const auto& tri : triangles) {
        const double minX = std::min({tri.v0.x, tri.v1.x, tri.v2.x});
        const double maxX = std::max({tri.v0.x, tri.v1.x, tri.v2.x});
        const double minY = std::min({tri.v0.y, tri.v1.y, tri.v2.y});
        const double maxY = std::max({tri.v0.y, tri.v1.y, tri.v2.y});

        const int gx0 = std::clamp(static_cast<int>(std::floor((minX - x0) / dx)), 0, w - 1);
        const int gx1 = std::clamp(static_cast<int>(std::ceil((maxX - x0) / dx)), 0, w - 1);
        const int gy0 = std::clamp(static_cast<int>(std::floor((minY - y0) / dy)), 0, h - 1);
        const int gy1 = std::clamp(static_cast<int>(std::ceil((maxY - y0) / dy)), 0, h - 1);

        const double denom = (tri.v1.y - tri.v2.y) * (tri.v0.x - tri.v2.x) +
                             (tri.v2.x - tri.v1.x) * (tri.v0.y - tri.v2.y);
        if (std::abs(denom) < 1e-12) continue;
        const double invDenom = 1.0 / denom;

        for (int gy = gy0; gy <= gy1; ++gy) {
            const double py = y0 + static_cast<double>(gy) * dy;
            const size_t rowBase = static_cast<size_t>(gy) * static_cast<size_t>(w);
            for (int gx = gx0; gx <= gx1; ++gx) {
                const double px = x0 + static_cast<double>(gx) * dx;

                const double w0 = ((tri.v1.y - tri.v2.y) * (px - tri.v2.x) +
                                   (tri.v2.x - tri.v1.x) * (py - tri.v2.y)) * invDenom;
                const double w1 = ((tri.v2.y - tri.v0.y) * (px - tri.v2.x) +
                                   (tri.v0.x - tri.v2.x) * (py - tri.v2.y)) * invDenom;
                const double w2 = 1.0 - w0 - w1;

                if (w0 >= -1e-4 && w1 >= -1e-4 && w2 >= -1e-4) {
                    const double z = w0 * tri.v0.z + w1 * tri.v1.z + w2 * tri.v2.z;
                    const size_t idx = rowBase + static_cast<size_t>(gx);
                    const float zF = static_cast<float>(z);
                    if (outCoverageMask[idx] == 0 || zF > outContribution.data()[idx]) {
                        outContribution.data()[idx] = zF;
                        outCoverageMask[idx] = 255;
                    }
                }
            }
        }
    }

    return true;
}

bool TwoRailSweep::applyToMatrix(
    HeightfieldMatrix& target,
    const TwoRailSweepConfig& config,
    const core::StockMaterial& stock,
    float refZ
) {
    if (target.empty()) return false;
    HeightfieldMatrix contribution;
    std::vector<uint8_t> coverageMask;
    if (!generateContribution(config, stock, target.width(), target.height(), contribution, coverageMask)) {
        return false;
    }

    ReliefCompositor::blendLayer(
        target.data(),
        contribution.data(),
        coverageMask.data(),
        target.width(),
        target.height(),
        config.blendMode,
        1.0f,
        false,
        refZ,
        0);
    return true;
}

HeightfieldMatrix TwoRailSweep::sweep(
    const TwoRailSweepConfig& config,
    int gridWidth,
    int gridHeight,
    double physicalWidth,
    double physicalHeight
) {
    core::StockMaterial localStock;
    localStock.width = physicalWidth;
    localStock.height = physicalHeight;
    localStock.origin = core::OriginPosition::BottomLeft;

    HeightfieldMatrix result(std::max(1, gridWidth), std::max(1, gridHeight), physicalWidth, physicalHeight, 0.0f);
    std::vector<uint8_t> mask;
    if (!generateContribution(config, localStock, result.width(), result.height(), result, mask)) {
        result.fill(0.0f);
    }
    return result;
}

void TwoRailSweep::applySweep(HeightfieldMatrix& target, const TwoRailSweepConfig& config) {
    core::StockMaterial localStock;
    localStock.width = target.physicalWidth();
    localStock.height = target.physicalHeight();
    localStock.origin = core::OriginPosition::BottomLeft;
    applyToMatrix(target, config, localStock, 10.0f);
}

} // namespace degmill::relief
