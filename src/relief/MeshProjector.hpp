// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "HeightfieldMatrix.hpp"
#include "core/Types.hpp"
#include <vector>
#include <string>
#include <array>
#include <optional>

namespace degmill::relief {

struct Triangle3D {
    core::Point3D v0;
    core::Point3D v1;
    core::Point3D v2;
    core::Point3D normal;

    constexpr Triangle3D() = default;
    Triangle3D(const core::Point3D& p0, const core::Point3D& p1, const core::Point3D& p2);
    void recomputeNormal() noexcept;
    [[nodiscard]] double area() const noexcept;
    [[nodiscard]] bool isDegenerate(double minArea = 1e-9) const noexcept;
};

struct BoundingBox3D {
    core::Point3D minPt{0.0, 0.0, 0.0};
    core::Point3D maxPt{0.0, 0.0, 0.0};
    bool isValid{false};

    void expand(const core::Point3D& pt) noexcept;
    void expand(const BoundingBox3D& other) noexcept;
    [[nodiscard]] core::Point3D center() const noexcept;
    [[nodiscard]] core::Point3D size() const noexcept;
};

class Mesh3D {
public:
    std::vector<Triangle3D> triangles;

    void clear() noexcept;
    [[nodiscard]] size_t triangleCount() const noexcept { return triangles.size(); }
    [[nodiscard]] bool empty() const noexcept { return triangles.empty(); }
    [[nodiscard]] BoundingBox3D boundingBox() const noexcept;
    size_t removeDegenerateTriangles(double minArea = 1e-9) noexcept;
    [[nodiscard]] double surfaceArea() const noexcept;

    // Transformations
    void translate(double dx, double dy, double dz) noexcept;
    void scale(double sx, double sy, double sz, const core::Point3D& origin = {0.0, 0.0, 0.0}) noexcept;
    void scaleUniform(double s, const core::Point3D& origin = {0.0, 0.0, 0.0}) noexcept;
    void rotateX(double angleDeg, const core::Point3D& origin = {0.0, 0.0, 0.0}) noexcept;
    void rotateY(double angleDeg, const core::Point3D& origin = {0.0, 0.0, 0.0}) noexcept;
    void rotateZ(double angleDeg, const core::Point3D& origin = {0.0, 0.0, 0.0}) noexcept;
    void centerAt(const core::Point3D& targetCenter) noexcept;
};

enum class ProjectionDirection {
    TopView,    // +Z to -Z (Standard 2.5D relief projection)
    BottomView, // -Z to +Z
    FrontView,  // +Y to -Y
    SideView    // +X to -X
};

enum class ProjectionCombineMode {
    MergeHigh, // max(Z_base, Z_mesh)
    MergeLow,  // min(Z_base, Z_mesh)
    Replace,   // Overwrite grid with mesh Z
    Add        // Z_base + Z_mesh
};

class MeshProjector {
public:
    static bool projectMesh(
        const Mesh3D& mesh,
        HeightfieldMatrix& targetMatrix,
        ProjectionDirection direction = ProjectionDirection::TopView,
        ProjectionCombineMode combineMode = ProjectionCombineMode::MergeHigh,
        double baseElevation = 0.0
    );
};

} // namespace degmill::relief
