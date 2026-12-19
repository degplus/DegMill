// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "TransformEngine.hpp"
#include "BezierCurve.hpp"
#include <cmath>
#include <numbers>
#include <algorithm>
#include <array>

namespace degmill::geometry {

Matrix3x3 Matrix3x3::identity() {
    return Matrix3x3{{1, 0, 0, 0, 1, 0, 0, 0, 1}};
}

Matrix3x3 Matrix3x3::translation(double dx, double dy) {
    return Matrix3x3{{
        1, 0, dx,
        0, 1, dy,
        0, 0, 1
    }};
}

Matrix3x3 Matrix3x3::scaling(double sx, double sy, const Point2D& pivot) {
    // T(pivot) * S(sx, sy) * T(-pivot)
    return Matrix3x3{{
        sx, 0, pivot.x * (1.0 - sx),
        0, sy, pivot.y * (1.0 - sy),
        0, 0, 1
    }};
}

Matrix3x3 Matrix3x3::rotation(double angleDeg, const Point2D& pivot) {
    const double rad = angleDeg * (std::numbers::pi / 180.0);
    const double c = std::cos(rad);
    const double s = std::sin(rad);

    return Matrix3x3{{
        c, -s, pivot.x * (1.0 - c) + pivot.y * s,
        s,  c, pivot.y * (1.0 - c) - pivot.x * s,
        0,  0, 1
    }};
}

Matrix3x3 Matrix3x3::multiply(const Matrix3x3& other) const noexcept {
    Matrix3x3 res;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            res.m[r * 3 + c] =
                m[r * 3 + 0] * other.m[0 * 3 + c] +
                m[r * 3 + 1] * other.m[1 * 3 + c] +
                m[r * 3 + 2] * other.m[2 * 3 + c];
        }
    }
    return res;
}

Point2D Matrix3x3::transformPoint(const Point2D& pt) const noexcept {
    const double x = m[0] * pt.x + m[1] * pt.y + m[2];
    const double y = m[3] * pt.x + m[4] * pt.y + m[5];
    const double w = m[6] * pt.x + m[7] * pt.y + m[8];
    if (std::abs(w - 1.0) > 1e-12 && std::abs(w) > 1e-12) {
        return Point2D(x / w, y / w);
    }
    return Point2D(x, y);
}

Matrix3x3 Matrix3x3::inverse() const noexcept {
    const double a = m[0], b = m[1], c = m[2];
    const double d = m[3], e = m[4], f = m[5];
    const double g = m[6], h = m[7], k = m[8];

    const double det = a * (e * k - f * h) - b * (d * k - f * g) + c * (d * h - e * g);
    if (std::abs(det) < 1e-12) {
        return Matrix3x3::identity();
    }

    const double invDet = 1.0 / det;
    return Matrix3x3{{
        (e * k - f * h) * invDet, (c * h - b * k) * invDet, (b * f - c * e) * invDet,
        (f * g - d * k) * invDet, (a * k - c * g) * invDet, (c * d - a * f) * invDet,
        (d * h - e * g) * invDet, (g * b - a * h) * invDet, (a * e - b * d) * invDet
    }};
}

void TransformEngine::translate(Polyline& poly, double dx, double dy) {
    for (auto& node : poly.nodes()) {
        node.point = node.point.translate(dx, dy);
        if (node.hasHandleIn) node.handleIn = node.handleIn.translate(dx, dy);
        if (node.hasHandleOut) node.handleOut = node.handleOut.translate(dx, dy);
    }
    for (auto& bridge : poly.bridges()) {
        bridge.position = bridge.position.translate(dx, dy);
    }
}

void TransformEngine::scale(Polyline& poly, double sx, double sy, const Point2D& pivot) {
    for (auto& node : poly.nodes()) {
        node.point = node.point.scale(sx, sy, pivot);
        if (node.hasHandleIn) node.handleIn = node.handleIn.scale(sx, sy, pivot);
        if (node.hasHandleOut) node.handleOut = node.handleOut.scale(sx, sy, pivot);
    }
    for (auto& bridge : poly.bridges()) {
        bridge.position = bridge.position.scale(sx, sy, pivot);
    }
}

void TransformEngine::rotate(Polyline& poly, double angleDeg, const Point2D& pivot) {
    for (auto& node : poly.nodes()) {
        node.point = node.point.rotate(angleDeg, pivot);
        if (node.hasHandleIn) node.handleIn = node.handleIn.rotate(angleDeg, pivot);
        if (node.hasHandleOut) node.handleOut = node.handleOut.rotate(angleDeg, pivot);
    }
    for (auto& bridge : poly.bridges()) {
        bridge.position = bridge.position.rotate(angleDeg, pivot);
    }
}

void TransformEngine::mirror(Polyline& poly, char axis, double origin) {
    for (auto& node : poly.nodes()) {
        node.point = node.point.mirror(axis, origin);
        if (node.hasHandleIn) node.handleIn = node.handleIn.mirror(axis, origin);
        if (node.hasHandleOut) node.handleOut = node.handleOut.mirror(axis, origin);
        if (node.outgoingSpan == SegmentType::Arc) {
            node.bulge = -node.bulge;
        }
    }
    for (auto& bridge : poly.bridges()) {
        bridge.position = bridge.position.mirror(axis, origin);
    }
}

namespace {
Point2D mirrorPointAcrossLine(const Point2D& pt, const Point2D& p1, const Point2D& p2) {
    const double dx = p2.x - p1.x;
    const double dy = p2.y - p1.y;
    const double lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-12) {
        return Point2D(2.0 * p1.x - pt.x, 2.0 * p1.y - pt.y);
    }
    const double u = ((pt.x - p1.x) * dx + (pt.y - p1.y) * dy) / lenSq;
    const double projX = p1.x + u * dx;
    const double projY = p1.y + u * dy;
    return Point2D(2.0 * projX - pt.x, 2.0 * projY - pt.y);
}
} // namespace

void TransformEngine::mirrorAcrossLine(Polyline& poly, const Point2D& p1, const Point2D& p2) {
    for (auto& node : poly.nodes()) {
        node.point = mirrorPointAcrossLine(node.point, p1, p2);
        if (node.hasHandleIn) node.handleIn = mirrorPointAcrossLine(node.handleIn, p1, p2);
        if (node.hasHandleOut) node.handleOut = mirrorPointAcrossLine(node.handleOut, p1, p2);
        if (node.outgoingSpan == SegmentType::Arc) {
            node.bulge = -node.bulge;
        }
    }
    for (auto& bridge : poly.bridges()) {
        bridge.position = mirrorPointAcrossLine(bridge.position, p1, p2);
    }
}

void TransformEngine::transform(Polyline& poly, const Matrix3x3& mat) {
    for (auto& node : poly.nodes()) {
        node.point = mat.transformPoint(node.point);
        if (node.hasHandleIn) node.handleIn = mat.transformPoint(node.handleIn);
        if (node.hasHandleOut) node.handleOut = mat.transformPoint(node.handleOut);
    }
    for (auto& bridge : poly.bridges()) {
        bridge.position = mat.transformPoint(bridge.position);
    }
}

void TransformEngine::translate(VectorLayer& layer, double dx, double dy) {
    for (auto& poly : layer.polylines) {
        translate(poly, dx, dy);
    }
}

void TransformEngine::scale(VectorLayer& layer, double sx, double sy, const Point2D& pivot) {
    for (auto& poly : layer.polylines) {
        scale(poly, sx, sy, pivot);
    }
}

void TransformEngine::rotate(VectorLayer& layer, double angleDeg, const Point2D& pivot) {
    for (auto& poly : layer.polylines) {
        rotate(poly, angleDeg, pivot);
    }
}

void TransformEngine::mirror(VectorLayer& layer, char axis, double origin) {
    for (auto& poly : layer.polylines) {
        mirror(poly, axis, origin);
    }
}

void TransformEngine::mirrorAcrossLine(VectorLayer& layer, const Point2D& p1, const Point2D& p2) {
    for (auto& poly : layer.polylines) {
        mirrorAcrossLine(poly, p1, p2);
    }
}

std::vector<Polyline> TransformEngine::gridArray(
    const Polyline& source,
    int rows,
    int cols,
    double spacingX,
    double spacingY
) {
    std::vector<Polyline> result;
    if (rows <= 0 || cols <= 0) return result;
    result.reserve(rows * cols);

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            Polyline copy = source;
            translate(copy, c * spacingX, r * spacingY);
            result.push_back(copy);
        }
    }
    return result;
}

std::vector<Polyline> TransformEngine::radialArray(
    const Polyline& source,
    int count,
    const Point2D& center,
    double totalAngleDeg,
    bool rotateObjects
) {
    std::vector<Polyline> result;
    if (count <= 0) return result;
    result.reserve(count);

    const double angleStep = (std::abs(totalAngleDeg - 360.0) < 1e-6)
        ? (360.0 / static_cast<double>(count))
        : (count > 1 ? (totalAngleDeg / static_cast<double>(count - 1)) : 0.0);

    const Point2D srcCenter = source.boundingBox().center();

    for (int i = 0; i < count; ++i) {
        const double angle = i * angleStep;
        Polyline copy = source;
        if (rotateObjects) {
            rotate(copy, angle, center);
        } else {
            Point2D rotatedCenter = srcCenter.rotate(angle, center);
            translate(copy, rotatedCenter.x - srcCenter.x, rotatedCenter.y - srcCenter.y);
        }
        result.push_back(copy);
    }
    return result;
}

std::vector<Polyline> TransformEngine::blockCopy(
    const std::vector<Polyline>& subjects,
    const BlockCopyConfig& config
) {
    std::vector<Polyline> result;
    if (subjects.empty() || config.rows <= 0 || config.cols <= 0) {
        return result;
    }

    BoundingBox2D totalBbox;
    for (const auto& poly : subjects) {
        totalBbox.expandToInclude(poly.boundingBox());
    }

    const double signX = config.dirRight ? 1.0 : -1.0;
    const double signY = config.dirUp ? 1.0 : -1.0;

    const double pitchX = (config.useGap ? (totalBbox.width() + config.spacingX) : config.spacingX) * signX;
    const double pitchY = (config.useGap ? (totalBbox.height() + config.spacingY) : config.spacingY) * signY;

    result.reserve(subjects.size() * config.rows * config.cols);

    for (int r = 0; r < config.rows; ++r) {
        const double shiftX = (r % 2 == 1) ? (config.rowShiftX * signX) : 0.0;
        for (int c = 0; c < config.cols; ++c) {
            const double shiftY = (c % 2 == 1) ? (config.colShiftY * signY) : 0.0;
            const double dx = c * pitchX + shiftX;
            const double dy = r * pitchY + shiftY;

            for (const auto& poly : subjects) {
                Polyline copy = poly;
                translate(copy, dx, dy);
                result.push_back(std::move(copy));
            }
        }
    }
    return result;
}

std::vector<Polyline> TransformEngine::rotateCopy(
    const std::vector<Polyline>& subjects,
    const RotateCopyConfig& config
) {
    std::vector<Polyline> result;
    if (subjects.empty() || config.count <= 0) {
        return result;
    }

    BoundingBox2D totalBbox;
    for (const auto& poly : subjects) {
        totalBbox.expandToInclude(poly.boundingBox());
    }
    const Point2D srcCenter = totalBbox.center();

    const double angleStep = (std::abs(config.totalAngleDeg - 360.0) < 1e-6)
        ? (360.0 / static_cast<double>(config.count))
        : (config.count > 1 ? (config.totalAngleDeg / static_cast<double>(config.count - 1)) : 0.0);

    result.reserve(subjects.size() * config.count);

    for (int i = 0; i < config.count; ++i) {
        const double angle = i * angleStep;
        for (const auto& poly : subjects) {
            Polyline copy = poly;
            if (config.rotateObjects) {
                rotate(copy, angle, config.center);
            } else {
                Point2D rotatedCenter = srcCenter.rotate(angle, config.center);
                translate(copy, rotatedCenter.x - srcCenter.x, rotatedCenter.y - srcCenter.y);
            }
            result.push_back(std::move(copy));
        }
    }
    return result;
}

namespace {

struct CurveSample {
    Point2D pt;
    double tangentAngleDeg{0.0};
};

CurveSample samplePolylineAtLength(const Polyline& curve, double targetS) {
    CurveSample sample;
    const size_t n = curve.pointCount();
    if (n < 2) {
        if (n == 1) sample.pt = curve.pointAt(0);
        return sample;
    }

    const size_t segmentCount = curve.isClosed() ? n : n - 1;
    double accumulated = 0.0;

    for (size_t i = 0; i < segmentCount; ++i) {
        const auto& nA = curve.nodeAt(i);
        const auto& nB = curve.nodeAt((i + 1) % n);
        double segLen = 0.0;
        const bool isArc = (nA.outgoingSpan == SegmentType::Arc || std::abs(nA.bulge) > 1e-6);
        const bool isBezier = (!isArc && (nA.hasHandleOut || nB.hasHandleIn));

        Point2D center;
        double radius = 0.0, startAngle = 0.0, sweep = 0.0;
        CubicBezier bez;
        constexpr int BEZ_SAMPLES = 64;
        std::array<double, BEZ_SAMPLES + 1> bezCumLen{};

        if (isArc && Polyline::arcFromBulge(nA.point, nB.point, nA.bulge, center, radius, startAngle, sweep)) {
            segLen = radius * std::abs(sweep);
        } else if (isBezier) {
            const Point2D p0 = nA.point;
            const Point2D p1 = nA.hasHandleOut ? nA.handleOut : nA.point;
            const Point2D p2 = nB.hasHandleIn ? nB.handleIn : nB.point;
            const Point2D p3 = nB.point;
            bez = CubicBezier(p0, p1, p2, p3);

            bezCumLen[0] = 0.0;
            Point2D prevPt = p0;
            for (int k = 1; k <= BEZ_SAMPLES; ++k) {
                const double t = static_cast<double>(k) / static_cast<double>(BEZ_SAMPLES);
                const Point2D curPt = bez.evaluate(t);
                bezCumLen[k] = bezCumLen[k - 1] + prevPt.distanceTo(curPt);
                prevPt = curPt;
            }
            segLen = bezCumLen[BEZ_SAMPLES];
        } else {
            segLen = nA.point.distanceTo(nB.point);
        }

        if (targetS <= accumulated + segLen || i == segmentCount - 1) {
            const double localS = std::clamp(targetS - accumulated, 0.0, segLen);

            if (isArc && std::abs(sweep) > 1e-9) {
                const double t = (segLen > 1e-9) ? std::clamp(localS / segLen, 0.0, 1.0) : 0.0;
                const double curAngle = startAngle + t * sweep;
                sample.pt = Point2D(center.x + radius * std::cos(curAngle), center.y + radius * std::sin(curAngle));
                const double tangRad = curAngle + (sweep >= 0.0 ? (std::numbers::pi * 0.5) : (-std::numbers::pi * 0.5));
                sample.tangentAngleDeg = tangRad * (180.0 / std::numbers::pi);
            } else if (isBezier && segLen > 1e-9) {
                auto it = std::upper_bound(bezCumLen.begin(), bezCumLen.end(), localS);
                const int k = std::clamp(static_cast<int>(std::distance(bezCumLen.begin(), it)) - 1, 0, BEZ_SAMPLES - 1);
                const double spanLen = bezCumLen[k + 1] - bezCumLen[k];
                const double frac = (spanLen > 1e-12) ? ((localS - bezCumLen[k]) / spanLen) : 0.0;
                const double t = std::clamp((static_cast<double>(k) + frac) / static_cast<double>(BEZ_SAMPLES), 0.0, 1.0);
                sample.pt = bez.evaluate(t);
                const Point2D tanVec = bez.tangent(t);
                sample.tangentAngleDeg = std::atan2(tanVec.y, tanVec.x) * (180.0 / std::numbers::pi);
            } else {
                const double t = (segLen > 1e-9) ? std::clamp(localS / segLen, 0.0, 1.0) : 0.0;
                sample.pt = nA.point + (nB.point - nA.point) * t;
                const double tangRad = std::atan2(nB.point.y - nA.point.y, nB.point.x - nA.point.x);
                sample.tangentAngleDeg = tangRad * (180.0 / std::numbers::pi);
            }
            return sample;
        }

        accumulated += segLen;
    }

    sample.pt = curve.nodeAt(curve.isClosed() ? 0 : n - 1).point;
    return sample;
}

Point2D warpPoint(
    const Point2D& pt,
    EnvelopePreset preset,
    double intensity,
    const BoundingBox2D& bbox
) {
    const double w = bbox.width();
    const double h = bbox.height();
    if (w < 1e-6 || h < 1e-6) return pt;

    const double u = std::clamp((pt.x - bbox.minPoint.x) / w, 0.0, 1.0);
    const double v = std::clamp((pt.y - bbox.minPoint.y) / h, 0.0, 1.0);
    const Point2D center = bbox.center();

    switch (preset) {
        case EnvelopePreset::ArcTopBottom: {
            const double deltaY = 4.0 * u * (1.0 - u) * (intensity * h * 0.5);
            return Point2D(pt.x, pt.y + deltaY);
        }
        case EnvelopePreset::TrapezoidPerspective: {
            const double scaleX = 1.0 - intensity * v * 0.5;
            const double newX = center.x + (pt.x - center.x) * scaleX;
            return Point2D(newX, pt.y);
        }
        case EnvelopePreset::HourglassSqueeze: {
            const double pinch = 4.0 * v * (1.0 - v) * intensity * 0.5;
            const double newX = center.x + (pt.x - center.x) * (1.0 - pinch);
            return Point2D(newX, pt.y);
        }
    }
    return pt;
}

} // namespace

std::vector<Polyline> TransformEngine::pasteAlongCurve(
    const std::vector<Polyline>& subjects,
    const Polyline& guideCurve,
    const PasteAlongCurveConfig& config
) {
    std::vector<Polyline> result;
    if (subjects.empty() || guideCurve.pointCount() < 2) {
        return result;
    }

    const double totalLen = guideCurve.totalLength();
    if (totalLen < 1e-6) {
        return result;
    }

    BoundingBox2D totalBbox;
    for (const auto& poly : subjects) {
        totalBbox.expandToInclude(poly.boundingBox());
    }
    const Point2D srcCenter = totalBbox.center();

    std::vector<double> distances;
    if (config.useCount) {
        const int count = std::max(1, config.count);
        if (guideCurve.isClosed()) {
            const double step = totalLen / static_cast<double>(count);
            for (int i = 0; i < count; ++i) {
                distances.push_back(i * step);
            }
        } else {
            if (count == 1) {
                distances.push_back(totalLen * 0.5);
            } else {
                const double step = totalLen / static_cast<double>(count - 1);
                for (int i = 0; i < count; ++i) {
                    distances.push_back(std::min(totalLen, i * step));
                }
            }
        }
    } else {
        const double step = (config.distance > 1e-4) ? config.distance : 10.0;
        for (double s = 0.0; s <= totalLen + 1e-6; s += step) {
            distances.push_back(std::min(totalLen, s));
        }
        if (distances.empty()) {
            distances.push_back(0.0);
        }
    }

    result.reserve(subjects.size() * distances.size());

    for (double s : distances) {
        const CurveSample sample = samplePolylineAtLength(guideCurve, s);

        for (const auto& poly : subjects) {
            Polyline copy = poly;
            // Center subject at (0, 0)
            translate(copy, -srcCenter.x, -srcCenter.y);

            // Rotate tangentially if requested
            if (config.alignToCurve) {
                rotate(copy, sample.tangentAngleDeg, {0.0, 0.0});
            }

            // Translate to point on curve
            translate(copy, sample.pt.x, sample.pt.y);
            result.push_back(std::move(copy));
        }
    }

    return result;
}

std::vector<Polyline> TransformEngine::applyEnvelopeDistortion(
    const std::vector<Polyline>& subjects,
    EnvelopePreset preset,
    double intensity
) {
    std::vector<Polyline> result;
    if (subjects.empty()) return result;

    BoundingBox2D totalBbox;
    for (const auto& poly : subjects) {
        totalBbox.expandToInclude(poly.boundingBox());
    }

    result.reserve(subjects.size());

    for (const auto& poly : subjects) {
        Polyline warped = poly;
        for (size_t i = 0; i < warped.pointCount(); ++i) {
            auto& node = warped.nodeAt(i);
            if (node.hasHandleIn) {
                node.handleIn = warpPoint(node.handleIn, preset, intensity, totalBbox);
            }
            if (node.hasHandleOut) {
                node.handleOut = warpPoint(node.handleOut, preset, intensity, totalBbox);
            }
            node.point = warpPoint(node.point, preset, intensity, totalBbox);
        }
        result.push_back(std::move(warped));
    }
    return result;
}

std::vector<Polyline> TransformEngine::coonsPatchDistort(
    const std::vector<Polyline>& subjects,
    const Polyline& bottomCurve,
    const Polyline& topCurve,
    const Polyline& leftCurve,
    const Polyline& rightCurve
) {
    std::vector<Polyline> result;
    if (subjects.empty()) return result;

    const double lenB = bottomCurve.totalLength();
    const double lenT = topCurve.totalLength();
    const double lenL = leftCurve.totalLength();
    const double lenR = rightCurve.totalLength();
    if (lenB < 1e-6 || lenT < 1e-6 || lenL < 1e-6 || lenR < 1e-6) {
        return subjects;
    }

    BoundingBox2D totalBbox;
    for (const auto& poly : subjects) {
        totalBbox.expandToInclude(poly.boundingBox());
    }

    const Point2D p00 = samplePolylineAtLength(bottomCurve, 0.0).pt;
    const Point2D p10 = samplePolylineAtLength(bottomCurve, lenB).pt;
    const Point2D p01 = samplePolylineAtLength(topCurve, 0.0).pt;
    const Point2D p11 = samplePolylineAtLength(topCurve, lenT).pt;

    auto warpCoons = [&](const Point2D& pt) -> Point2D {
        const double u = std::clamp((pt.x - totalBbox.minPoint.x) / totalBbox.width(), 0.0, 1.0);
        const double v = std::clamp((pt.y - totalBbox.minPoint.y) / totalBbox.height(), 0.0, 1.0);

        const Point2D cB = samplePolylineAtLength(bottomCurve, u * lenB).pt;
        const Point2D cT = samplePolylineAtLength(topCurve, u * lenT).pt;
        const Point2D cL = samplePolylineAtLength(leftCurve, v * lenL).pt;
        const Point2D cR = samplePolylineAtLength(rightCurve, v * lenR).pt;

        // Bilinear blend of corner points:
        const Point2D cornerBlend(
            (1.0 - u) * (1.0 - v) * p00.x + u * (1.0 - v) * p10.x + (1.0 - u) * v * p01.x + u * v * p11.x,
            (1.0 - u) * (1.0 - v) * p00.y + u * (1.0 - v) * p10.y + (1.0 - u) * v * p01.y + u * v * p11.y
        );

        return Point2D(
            (1.0 - v) * cB.x + v * cT.x + (1.0 - u) * cL.x + u * cR.x - cornerBlend.x,
            (1.0 - v) * cB.y + v * cT.y + (1.0 - u) * cL.y + u * cR.y - cornerBlend.y
        );
    };

    result.reserve(subjects.size());
    for (const auto& poly : subjects) {
        Polyline warped = poly;
        for (size_t i = 0; i < warped.pointCount(); ++i) {
            auto& node = warped.nodeAt(i);
            if (node.hasHandleIn) {
                node.handleIn = warpCoons(node.handleIn);
            }
            if (node.hasHandleOut) {
                node.handleOut = warpCoons(node.handleOut);
            }
            node.point = warpCoons(node.point);
        }
        result.push_back(std::move(warped));
    }
    return result;
}

} // namespace degmill::geometry
