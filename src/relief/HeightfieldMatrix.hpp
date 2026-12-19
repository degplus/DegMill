// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "ReliefTypes.hpp"
#include "core/Types.hpp"
#include <vector>
#include <cstdint>
#include <array>
#include <string>
#include <string_view>
#include <span>
#include <memory>

namespace degmill::relief {

class HeightfieldMatrix {
public:
    HeightfieldMatrix();
    HeightfieldMatrix(int width, int height, double physicalWidth = 100.0, double physicalHeight = 100.0, float defaultZ = 0.0f);
    explicit HeightfieldMatrix(const degmill::core::ModelConfig& config, float defaultZ = 0.0f);
    ~HeightfieldMatrix() = default;

    HeightfieldMatrix(const HeightfieldMatrix& other);
    HeightfieldMatrix(HeightfieldMatrix&& other) noexcept;
    HeightfieldMatrix& operator=(const HeightfieldMatrix& other);
    HeightfieldMatrix& operator=(HeightfieldMatrix&& other) noexcept;

    // Dimensions & Grid metrics
    [[nodiscard]] int width() const noexcept { return m_width; }
    [[nodiscard]] int height() const noexcept { return m_height; }
    [[nodiscard]] size_t pixelCount() const noexcept { return static_cast<size_t>(m_width) * static_cast<size_t>(m_height); }
    [[nodiscard]] size_t byteSize() const noexcept { return pixelCount() * sizeof(float); }
    [[nodiscard]] bool empty() const noexcept { return m_data.empty() || m_width <= 0 || m_height <= 0; }
    [[nodiscard]] bool isZero(float tol = 1e-6f) const noexcept;

    // Physical dimensions & coordinate scaling
    [[nodiscard]] double physicalWidth() const noexcept { return m_physicalWidth; }
    [[nodiscard]] double physicalHeight() const noexcept { return m_physicalHeight; }
    [[nodiscard]] double deltaX() const noexcept { return m_dx; }
    [[nodiscard]] double deltaY() const noexcept { return m_dy; }

    void setPhysicalDimensions(double widthMm, double heightMm) noexcept;
    void resize(int newWidth, int newHeight, float defaultZ = 0.0f);

    // Pixel accessors (discrete grid)
    [[nodiscard]] float get(int x, int y) const noexcept;
    void set(int x, int y, float z) noexcept;
    [[nodiscard]] float operator()(int x, int y) const noexcept { return get(x, y); }
    [[nodiscard]] float& at(int x, int y);
    [[nodiscard]] const float& at(int x, int y) const;

    // Direct buffer pointer for SIMD/OpenMP operations
    [[nodiscard]] float* data() noexcept { return m_data.data(); }
    [[nodiscard]] const float* data() const noexcept { return m_data.data(); }
    [[nodiscard]] std::span<float> span() noexcept { return std::span<float>(m_data); }
    [[nodiscard]] std::span<const float> span() const noexcept { return std::span<const float>(m_data); }

    // Coordinate Transformations
    [[nodiscard]] Point2D gridToPhysical(int x, int y) const noexcept;
    [[nodiscard]] std::pair<int, int> physicalToGrid(double px, double py) const noexcept;
    [[nodiscard]] Point2D gridToWorld(int x, int y, const degmill::core::ModelConfig& config) const noexcept;
    [[nodiscard]] std::pair<int, int> worldToGrid(const Point2D& worldPt, const degmill::core::ModelConfig& config) const noexcept;

    // Sub-pixel Bilinear Interpolation & Spatial Queries
    [[nodiscard]] float getPhysical(double px, double py) const noexcept;
    [[nodiscard]] float sampleBilinear(double gx, double gy) const noexcept;

    // Surface Normal Computation
    [[nodiscard]] Point3D computeNormal(int x, int y) const noexcept;
    [[nodiscard]] Point3D computeNormalPhysical(double px, double py) const noexcept;

    // Statistical Properties (OpenMP accelerated)
    [[nodiscard]] HeightfieldStats computeStats() const;
    [[nodiscard]] float minZ() const;
    [[nodiscard]] float maxZ() const;
    [[nodiscard]] float averageZ() const;

    // Grid Manipulations
    void fill(float value);
    void clear();
    void scaleZ(float factor);
    void offsetZ(float deltaZ);
    void clampZ(float minVal, float maxVal);
    void invert();
    void invertEnvelope(float minZ, float maxZ);
    void mirror(bool horizontal, bool vertical);
    void rotate90(int turns);
    [[nodiscard]] HeightfieldMatrix resample(int targetWidth, int targetHeight) const;
    [[nodiscard]] HeightfieldMatrix cappedForMeshExport(int maxDimension = 2000) const;
    [[nodiscard]] HeightfieldMatrix cropRegion(double srcMinXMm, double srcMinYMm, double cropWidthMm, double cropHeightMm, int targetWidth, int targetHeight) const;

    // Serialization & Binary I/O
    [[nodiscard]] std::vector<uint8_t> toBinary() const;
    static HeightfieldMatrix fromBinary(const uint8_t* rawData, size_t sizeBytes, int width, int height, double physicalW, double physicalH);
    [[nodiscard]] std::vector<uint8_t> compressZlib(int level = 6) const;
    static HeightfieldMatrix decompressZlib(const uint8_t* compressedData, size_t sizeBytes, int width, int height, double physicalW, double physicalH);

    // STL / OBJ Mesh Triangulation Export (R3.9) & Optimization
    [[nodiscard]] std::vector<std::array<Point3D, 3>> exportStlTriangles(bool skipFlatZero = true) const;
    [[nodiscard]] bool exportStlBinary(const std::string& filePath, const std::string& header = "DEGMILL STL EXPORT", bool skipFlatZero = true) const;
    [[nodiscard]] bool exportStlAscii(const std::string& filePath, const std::string& solidName = "degmill_relief", bool skipFlatZero = true) const;
    [[nodiscard]] bool exportObj(const std::string& filePath, const std::string& objectName = "degmill_relief", bool skipFlatZero = true) const;

private:
    void updatePitch() noexcept;

    int m_width{1};
    int m_height{1};
    double m_physicalWidth{100.0};
    double m_physicalHeight{100.0};
    double m_dx{1.0};
    double m_dy{1.0};
    std::vector<float> m_data;
};

} // namespace degmill::relief
