// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "MeshProjector.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <limits>

#if defined(_OPENMP)
#include <omp.h>
#endif

namespace degmill::relief {

namespace {

inline Point3D crossProduct(const Point3D& a, const Point3D& b) {
    return Point3D(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

inline Point3D normalize(const Point3D& p) {
    double len = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z);
    if (len > 1e-12) {
        return Point3D(p.x / len, p.y / len, p.z / len);
    }
    return Point3D(0.0, 0.0, 1.0);
}

} // anonymous namespace

Triangle3D::Triangle3D(const core::Point3D& p0, const core::Point3D& p1, const core::Point3D& p2)
    : v0(p0), v1(p1), v2(p2) {
    recomputeNormal();
}

void Triangle3D::recomputeNormal() noexcept {
    core::Point3D u = v1 - v0;
    core::Point3D v = v2 - v0;
    normal = normalize(crossProduct(u, v));
}

double Triangle3D::area() const noexcept {
    core::Point3D cp = crossProduct(v1 - v0, v2 - v0);
    return 0.5 * std::sqrt(cp.x * cp.x + cp.y * cp.y + cp.z * cp.z);
}

bool Triangle3D::isDegenerate(double minArea) const noexcept {
    if (v0 == v1 || v1 == v2 || v0 == v2) return true;
    return area() < minArea;
}

void BoundingBox3D::expand(const core::Point3D& pt) noexcept {
    if (!isValid) {
        minPt = pt;
        maxPt = pt;
        isValid = true;
    } else {
        minPt.x = std::min(minPt.x, pt.x);
        minPt.y = std::min(minPt.y, pt.y);
        minPt.z = std::min(minPt.z, pt.z);
        maxPt.x = std::max(maxPt.x, pt.x);
        maxPt.y = std::max(maxPt.y, pt.y);
        maxPt.z = std::max(maxPt.z, pt.z);
    }
}

void BoundingBox3D::expand(const BoundingBox3D& other) noexcept {
    if (other.isValid) {
        expand(other.minPt);
        expand(other.maxPt);
    }
}

core::Point3D BoundingBox3D::center() const noexcept {
    if (!isValid) return core::Point3D(0.0, 0.0, 0.0);
    return core::Point3D((minPt.x + maxPt.x) * 0.5, (minPt.y + maxPt.y) * 0.5, (minPt.z + maxPt.z) * 0.5);
}

core::Point3D BoundingBox3D::size() const noexcept {
    if (!isValid) return core::Point3D(0.0, 0.0, 0.0);
    return core::Point3D(maxPt.x - minPt.x, maxPt.y - minPt.y, maxPt.z - minPt.z);
}

void Mesh3D::clear() noexcept {
    triangles.clear();
}

BoundingBox3D Mesh3D::boundingBox() const noexcept {
    BoundingBox3D bbox;
    for (const auto& tri : triangles) {
        bbox.expand(tri.v0);
        bbox.expand(tri.v1);
        bbox.expand(tri.v2);
    }
    return bbox;
}

size_t Mesh3D::removeDegenerateTriangles(double minArea) noexcept {
    size_t initialCount = triangles.size();
    triangles.erase(
        std::remove_if(triangles.begin(), triangles.end(), [minArea](const Triangle3D& t) {
            return t.isDegenerate(minArea);
        }),
        triangles.end()
    );
    return initialCount - triangles.size();
}

double Mesh3D::surfaceArea() const noexcept {
    double total = 0.0;
    for (const auto& t : triangles) {
        total += t.area();
    }
    return total;
}

void Mesh3D::translate(double dx, double dy, double dz) noexcept {
    core::Point3D offset(dx, dy, dz);
    for (auto& tri : triangles) {
        tri.v0 = tri.v0 + offset;
        tri.v1 = tri.v1 + offset;
        tri.v2 = tri.v2 + offset;
    }
}

void Mesh3D::scale(double sx, double sy, double sz, const core::Point3D& origin) noexcept {
    for (auto& tri : triangles) {
        tri.v0 = origin + core::Point3D((tri.v0.x - origin.x) * sx, (tri.v0.y - origin.y) * sy, (tri.v0.z - origin.z) * sz);
        tri.v1 = origin + core::Point3D((tri.v1.x - origin.x) * sx, (tri.v1.y - origin.y) * sy, (tri.v1.z - origin.z) * sz);
        tri.v2 = origin + core::Point3D((tri.v2.x - origin.x) * sx, (tri.v2.y - origin.y) * sy, (tri.v2.z - origin.z) * sz);
        tri.recomputeNormal();
    }
}

void Mesh3D::scaleUniform(double s, const core::Point3D& origin) noexcept {
    scale(s, s, s, origin);
}

void Mesh3D::rotateX(double angleDeg, const core::Point3D& origin) noexcept {
    double rad = angleDeg * std::numbers::pi / 180.0;
    double c = std::cos(rad);
    double s = std::sin(rad);

    for (auto& tri : triangles) {
        auto rotPt = [&](const core::Point3D& p) {
            double dy = p.y - origin.y;
            double dz = p.z - origin.z;
            return core::Point3D(p.x, origin.y + dy * c - dz * s, origin.z + dy * s + dz * c);
        };
        tri.v0 = rotPt(tri.v0);
        tri.v1 = rotPt(tri.v1);
        tri.v2 = rotPt(tri.v2);
        tri.recomputeNormal();
    }
}

void Mesh3D::rotateY(double angleDeg, const core::Point3D& origin) noexcept {
    double rad = angleDeg * std::numbers::pi / 180.0;
    double c = std::cos(rad);
    double s = std::sin(rad);

    for (auto& tri : triangles) {
        auto rotPt = [&](const core::Point3D& p) {
            double dx = p.x - origin.x;
            double dz = p.z - origin.z;
            return core::Point3D(origin.x + dx * c + dz * s, p.y, origin.z - dx * s + dz * c);
        };
        tri.v0 = rotPt(tri.v0);
        tri.v1 = rotPt(tri.v1);
        tri.v2 = rotPt(tri.v2);
        tri.recomputeNormal();
    }
}

void Mesh3D::rotateZ(double angleDeg, const core::Point3D& origin) noexcept {
    double rad = angleDeg * std::numbers::pi / 180.0;
    double c = std::cos(rad);
    double s = std::sin(rad);

    for (auto& tri : triangles) {
        auto rotPt = [&](const core::Point3D& p) {
            double dx = p.x - origin.x;
            double dy = p.y - origin.y;
            return core::Point3D(origin.x + dx * c - dy * s, origin.y + dx * s + dy * c, p.z);
        };
        tri.v0 = rotPt(tri.v0);
        tri.v1 = rotPt(tri.v1);
        tri.v2 = rotPt(tri.v2);
        tri.recomputeNormal();
    }
}

void Mesh3D::centerAt(const core::Point3D& targetCenter) noexcept {
    BoundingBox3D bbox = boundingBox();
    if (!bbox.isValid) return;
    core::Point3D currCenter = bbox.center();
    translate(targetCenter.x - currCenter.x, targetCenter.y - currCenter.y, targetCenter.z - currCenter.z);
}

bool MeshProjector::projectMesh(
    const Mesh3D& mesh,
    HeightfieldMatrix& targetMatrix,
    ProjectionDirection direction,
    ProjectionCombineMode combineMode,
    double baseElevation
) {
    if (mesh.empty() || targetMatrix.empty()) return false;

    Mesh3D projMesh = mesh;
    if (direction == ProjectionDirection::BottomView) {
        projMesh.rotateX(180.0);
    } else if (direction == ProjectionDirection::FrontView) {
        projMesh.rotateX(90.0);
    } else if (direction == ProjectionDirection::SideView) {
        projMesh.rotateY(90.0);
    }

    int w = targetMatrix.width();
    int h = targetMatrix.height();
    double dx = targetMatrix.deltaX();
    double dy = targetMatrix.deltaY();

    const size_t totalPixels = static_cast<size_t>(w) * h;
    constexpr float kEmptyZ = -std::numeric_limits<float>::infinity();
    std::vector<float> meshDepth(totalPixels, kEmptyZ);

    for (const auto& tri : projMesh.triangles) {
        double minX = std::min({tri.v0.x, tri.v1.x, tri.v2.x});
        double maxX = std::max({tri.v0.x, tri.v1.x, tri.v2.x});
        double minY = std::min({tri.v0.y, tri.v1.y, tri.v2.y});
        double maxY = std::max({tri.v0.y, tri.v1.y, tri.v2.y});

        int gx0 = std::clamp(static_cast<int>(std::floor(minX / dx)), 0, w - 1);
        int gx1 = std::clamp(static_cast<int>(std::ceil(maxX / dx)), 0, w - 1);
        int gy0 = std::clamp(static_cast<int>(std::floor(minY / dy)), 0, h - 1);
        int gy1 = std::clamp(static_cast<int>(std::ceil(maxY / dy)), 0, h - 1);

        double denom = (tri.v1.y - tri.v2.y) * (tri.v0.x - tri.v2.x) + (tri.v2.x - tri.v1.x) * (tri.v0.y - tri.v2.y);
        if (std::abs(denom) < 1e-12) continue;

        for (int y = gy0; y <= gy1; ++y) {
            double py = (static_cast<double>(y) + 0.5) * dy;
            size_t rowOffset = static_cast<size_t>(y) * w;
            for (int x = gx0; x <= gx1; ++x) {
                double px = (static_cast<double>(x) + 0.5) * dx;

                double w0 = ((tri.v1.y - tri.v2.y) * (px - tri.v2.x) + (tri.v2.x - tri.v1.x) * (py - tri.v2.y)) / denom;
                double w1 = ((tri.v2.y - tri.v0.y) * (px - tri.v2.x) + (tri.v0.x - tri.v2.x) * (py - tri.v2.y)) / denom;
                double w2 = 1.0 - w0 - w1;

                if (w0 >= -1e-4 && w1 >= -1e-4 && w2 >= -1e-4) {
                    double z = w0 * tri.v0.z + w1 * tri.v1.z + w2 * tri.v2.z + baseElevation;
                    float fz = static_cast<float>(z);
                    size_t idx = rowOffset + x;
                    meshDepth[idx] = std::max(meshDepth[idx], fz);
                }
            }
        }
    }

    // 2-pass 8-neighborhood seam gap infill: interpolate pinhole dropouts surrounded by valid mesh pixels
    for (int pass = 0; pass < 2; ++pass) {
        std::vector<std::pair<size_t, float>> infillUpdates;
        for (int y = 1; y < h - 1; ++y) {
            size_t rowOffset = static_cast<size_t>(y) * w;
            for (int x = 1; x < w - 1; ++x) {
                size_t idx = rowOffset + x;
                if (meshDepth[idx] <= -1e30f) {
                    float zL  = meshDepth[idx - 1];
                    float zR  = meshDepth[idx + 1];
                    float zD  = meshDepth[idx - w];
                    float zU  = meshDepth[idx + w];
                    float zDL = meshDepth[idx - w - 1];
                    float zDR = meshDepth[idx - w + 1];
                    float zUL = meshDepth[idx + w - 1];
                    float zUR = meshDepth[idx + w + 1];

                    bool hasOpposingH = (zL > -1e30f && zR > -1e30f);
                    bool hasOpposingV = (zD > -1e30f && zU > -1e30f);
                    bool hasOpposingD1 = (zDL > -1e30f && zUR > -1e30f);
                    bool hasOpposingD2 = (zDR > -1e30f && zUL > -1e30f);

                    int validCardinals = (zL > -1e30f) + (zR > -1e30f) + (zD > -1e30f) + (zU > -1e30f);
                    int validDiagonals = (zDL > -1e30f) + (zDR > -1e30f) + (zUL > -1e30f) + (zUR > -1e30f);
                    int totalValid = validCardinals + validDiagonals;

                    if (hasOpposingH || hasOpposingV || hasOpposingD1 || hasOpposingD2 || totalValid >= 4) {
                        float sum = 0.0f;
                        if (zL > -1e30f) sum += zL;
                        if (zR > -1e30f) sum += zR;
                        if (zD > -1e30f) sum += zD;
                        if (zU > -1e30f) sum += zU;
                        if (zDL > -1e30f) sum += zDL;
                        if (zDR > -1e30f) sum += zDR;
                        if (zUL > -1e30f) sum += zUL;
                        if (zUR > -1e30f) sum += zUR;
                        infillUpdates.emplace_back(idx, sum / static_cast<float>(totalValid));
                    }
                }
            }
        }
        if (infillUpdates.empty()) break;
        for (const auto& [idx, val] : infillUpdates) {
            meshDepth[idx] = val;
        }
    }

    // Composite projected mesh depth buffer into targetMatrix
    for (size_t idx = 0; idx < totalPixels; ++idx) {
        float fz = meshDepth[idx];
        if (fz <= -1e30f) continue; // Outside mesh projection footprint

        float curr = targetMatrix.data()[idx];
        if (combineMode == ProjectionCombineMode::MergeHigh) {
            targetMatrix.data()[idx] = std::max(curr, fz);
        } else if (combineMode == ProjectionCombineMode::MergeLow) {
            targetMatrix.data()[idx] = std::min(curr, fz);
        } else if (combineMode == ProjectionCombineMode::Add) {
            targetMatrix.data()[idx] = curr + fz;
        } else {
            targetMatrix.data()[idx] = fz;
        }
    }

    return true;
}

} // namespace degmill::relief
