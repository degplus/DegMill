// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "GeometryTypes.hpp"
#include <vector>
#include <array>

namespace degmill::geometry {

class Matrix3x3 {
public:
    // Row-major 3x3 matrix:
    // [ m[0] m[1] m[2] ]
    // [ m[3] m[4] m[5] ]
    // [ m[6] m[7] m[8] ]
    std::array<double, 9> m{1, 0, 0, 0, 1, 0, 0, 0, 1};

    constexpr Matrix3x3() = default;
    constexpr explicit Matrix3x3(const std::array<double, 9>& values) : m(values) {}

    static Matrix3x3 identity();
    static Matrix3x3 translation(double dx, double dy);
    static Matrix3x3 scaling(double sx, double sy, const Point2D& pivot = {0, 0});
    static Matrix3x3 rotation(double angleDeg, const Point2D& pivot = {0, 0});

    [[nodiscard]] Matrix3x3 multiply(const Matrix3x3& other) const noexcept;
    [[nodiscard]] Point2D transformPoint(const Point2D& pt) const noexcept;
    [[nodiscard]] Matrix3x3 inverse() const noexcept;

    Matrix3x3 operator*(const Matrix3x3& other) const noexcept {
        return multiply(other);
    }
};

struct BlockCopyConfig {
    int rows{2};
    int cols{2};
    double spacingX{10.0};
    double spacingY{10.0};
    bool useGap{true};
    double rowShiftX{0.0};
    double colShiftY{0.0};
    bool dirRight{true}; // true: +X (Right), false: -X (Left)
    bool dirUp{true};    // true: +Y (Up), false: -Y (Down)
};

struct RotateCopyConfig {
    int count{6};
    Point2D center{0.0, 0.0};
    double totalAngleDeg{360.0};
    bool rotateObjects{true};
};

struct PasteAlongCurveConfig {
    int count{5};
    double distance{20.0};
    bool useCount{true};
    bool alignToCurve{true};
};

enum class EnvelopePreset {
    ArcTopBottom,
    TrapezoidPerspective,
    HourglassSqueeze
};

class TransformEngine {
public:
    static void translate(Polyline& poly, double dx, double dy);
    static void scale(Polyline& poly, double sx, double sy, const Point2D& pivot = {0.0, 0.0});
    static void rotate(Polyline& poly, double angleDeg, const Point2D& pivot = {0.0, 0.0});
    static void mirror(Polyline& poly, char axis = 'x', double origin = 0.0);
    static void mirrorAcrossLine(Polyline& poly, const Point2D& p1, const Point2D& p2);
    static void transform(Polyline& poly, const Matrix3x3& mat);

    // Layer overloads
    static void translate(VectorLayer& layer, double dx, double dy);
    static void scale(VectorLayer& layer, double sx, double sy, const Point2D& pivot = {0.0, 0.0});
    static void rotate(VectorLayer& layer, double angleDeg, const Point2D& pivot = {0.0, 0.0});
    static void mirror(VectorLayer& layer, char axis = 'x', double origin = 0.0);
    static void mirrorAcrossLine(VectorLayer& layer, const Point2D& p1, const Point2D& p2);

    // Array duplication
    static std::vector<Polyline> gridArray(
        const Polyline& source,
        int rows,
        int cols,
        double spacingX,
        double spacingY
    );

    static std::vector<Polyline> radialArray(
        const Polyline& source,
        int count,
        const Point2D& center,
        double totalAngleDeg = 360.0,
        bool rotateObjects = true
    );

    // Phase 9: Advanced Duplication & Distortion
    static std::vector<Polyline> blockCopy(
        const std::vector<Polyline>& subjects,
        const BlockCopyConfig& config
    );

    static std::vector<Polyline> rotateCopy(
        const std::vector<Polyline>& subjects,
        const RotateCopyConfig& config
    );

    static std::vector<Polyline> pasteAlongCurve(
        const std::vector<Polyline>& subjects,
        const Polyline& guideCurve,
        const PasteAlongCurveConfig& config
    );

    static std::vector<Polyline> applyEnvelopeDistortion(
        const std::vector<Polyline>& subjects,
        EnvelopePreset preset,
        double intensity = 0.5
    );

    static std::vector<Polyline> coonsPatchDistort(
        const std::vector<Polyline>& subjects,
        const Polyline& bottomCurve,
        const Polyline& topCurve,
        const Polyline& leftCurve,
        const Polyline& rightCurve
    );
};

} // namespace degmill::geometry
