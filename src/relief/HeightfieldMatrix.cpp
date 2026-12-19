// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "HeightfieldMatrix.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <zlib.h>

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

HeightfieldMatrix::HeightfieldMatrix()
    : m_width(1), m_height(1), m_physicalWidth(100.0), m_physicalHeight(100.0) {
    updatePitch();
    m_data.assign(1, 0.0f);
}

HeightfieldMatrix::HeightfieldMatrix(int width, int height, double physicalWidth, double physicalHeight, float defaultZ)
    : m_width(std::max(1, width)),
      m_height(std::max(1, height)),
      m_physicalWidth(physicalWidth > 0.0 ? physicalWidth : 100.0),
      m_physicalHeight(physicalHeight > 0.0 ? physicalHeight : 100.0) {
    updatePitch();
    m_data.assign(static_cast<size_t>(m_width) * m_height, defaultZ);
}

HeightfieldMatrix::HeightfieldMatrix(const degmill::core::ModelConfig& config, float defaultZ)
    : m_width(std::max(1, config.resolutionX())),
      m_height(std::max(1, config.resolutionY())),
      m_physicalWidth(config.width > 0.0 ? config.width : 100.0),
      m_physicalHeight(config.height > 0.0 ? config.height : 100.0) {
    updatePitch();
    m_data.assign(static_cast<size_t>(m_width) * m_height, defaultZ);
}

HeightfieldMatrix::HeightfieldMatrix(const HeightfieldMatrix& other)
    : m_width(other.m_width),
      m_height(other.m_height),
      m_physicalWidth(other.m_physicalWidth),
      m_physicalHeight(other.m_physicalHeight),
      m_dx(other.m_dx),
      m_dy(other.m_dy),
      m_data(other.m_data) {}

HeightfieldMatrix::HeightfieldMatrix(HeightfieldMatrix&& other) noexcept
    : m_width(other.m_width),
      m_height(other.m_height),
      m_physicalWidth(other.m_physicalWidth),
      m_physicalHeight(other.m_physicalHeight),
      m_dx(other.m_dx),
      m_dy(other.m_dy),
      m_data(std::move(other.m_data)) {
    other.m_width = 0;
    other.m_height = 0;
}

HeightfieldMatrix& HeightfieldMatrix::operator=(const HeightfieldMatrix& other) {
    if (this != &other) {
        m_width = other.m_width;
        m_height = other.m_height;
        m_physicalWidth = other.m_physicalWidth;
        m_physicalHeight = other.m_physicalHeight;
        m_dx = other.m_dx;
        m_dy = other.m_dy;
        m_data = other.m_data;
    }
    return *this;
}

HeightfieldMatrix& HeightfieldMatrix::operator=(HeightfieldMatrix&& other) noexcept {
    if (this != &other) {
        m_width = other.m_width;
        m_height = other.m_height;
        m_physicalWidth = other.m_physicalWidth;
        m_physicalHeight = other.m_physicalHeight;
        m_dx = other.m_dx;
        m_dy = other.m_dy;
        m_data = std::move(other.m_data);
        other.m_width = 0;
        other.m_height = 0;
    }
    return *this;
}

void HeightfieldMatrix::updatePitch() noexcept {
    m_dx = (m_width > 0) ? (m_physicalWidth / static_cast<double>(m_width)) : 1.0;
    m_dy = (m_height > 0) ? (m_physicalHeight / static_cast<double>(m_height)) : 1.0;
}

void HeightfieldMatrix::setPhysicalDimensions(double widthMm, double heightMm) noexcept {
    m_physicalWidth = (widthMm > 0.0) ? widthMm : 100.0;
    m_physicalHeight = (heightMm > 0.0) ? heightMm : 100.0;
    updatePitch();
}

void HeightfieldMatrix::resize(int newWidth, int newHeight, float defaultZ) {
    m_width = std::max(1, newWidth);
    m_height = std::max(1, newHeight);
    updatePitch();
    m_data.assign(static_cast<size_t>(m_width) * m_height, defaultZ);
}

float HeightfieldMatrix::get(int x, int y) const noexcept {
    if (x >= 0 && x < m_width && y >= 0 && y < m_height && !m_data.empty()) {
        return m_data[static_cast<size_t>(y) * m_width + x];
    }
    return 0.0f;
}

void HeightfieldMatrix::set(int x, int y, float z) noexcept {
    if (x >= 0 && x < m_width && y >= 0 && y < m_height && !m_data.empty()) {
        m_data[static_cast<size_t>(y) * m_width + x] = std::isfinite(z) ? z : 0.0f;
    }
}

float& HeightfieldMatrix::at(int x, int y) {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height || m_data.empty()) {
        throw std::out_of_range("HeightfieldMatrix index out of range");
    }
    return m_data[static_cast<size_t>(y) * m_width + x];
}

const float& HeightfieldMatrix::at(int x, int y) const {
    if (x < 0 || x >= m_width || y < 0 || y >= m_height || m_data.empty()) {
        throw std::out_of_range("HeightfieldMatrix index out of range");
    }
    return m_data[static_cast<size_t>(y) * m_width + x];
}

Point2D HeightfieldMatrix::gridToPhysical(int x, int y) const noexcept {
    return Point2D((static_cast<double>(x) + 0.5) * m_dx, (static_cast<double>(y) + 0.5) * m_dy);
}

std::pair<int, int> HeightfieldMatrix::physicalToGrid(double px, double py) const noexcept {
    int gx = static_cast<int>(std::floor(px / m_dx));
    int gy = static_cast<int>(std::floor(py / m_dy));
    return {std::clamp(gx, 0, m_width - 1), std::clamp(gy, 0, m_height - 1)};
}

Point2D HeightfieldMatrix::gridToWorld(int x, int y, const degmill::core::ModelConfig& config) const noexcept {
    Point2D phys = gridToPhysical(x, y);
    return config.modelToWorld(phys);
}

std::pair<int, int> HeightfieldMatrix::worldToGrid(const Point2D& worldPt, const degmill::core::ModelConfig& config) const noexcept {
    Point2D modelPt = config.worldToModel(worldPt);
    return physicalToGrid(modelPt.x, modelPt.y);
}

float HeightfieldMatrix::sampleBilinear(double gx, double gy) const noexcept {
    if (m_data.empty() || m_width <= 0 || m_height <= 0) return 0.0f;
    int x0 = static_cast<int>(std::floor(gx));
    int y0 = static_cast<int>(std::floor(gy));
    int x1 = std::min(m_width - 1, x0 + 1);
    int y1 = std::min(m_height - 1, y0 + 1);
    x0 = std::clamp(x0, 0, m_width - 1);
    y0 = std::clamp(y0, 0, m_height - 1);

    double fx = gx - x0;
    double fy = gy - y0;
    fx = std::clamp(fx, 0.0, 1.0);
    fy = std::clamp(fy, 0.0, 1.0);

    float z00 = get(x0, y0);
    float z10 = get(x1, y0);
    float z01 = get(x0, y1);
    float z11 = get(x1, y1);

    float z0 = static_cast<float>(z00 * (1.0 - fx) + z10 * fx);
    float z1 = static_cast<float>(z01 * (1.0 - fx) + z11 * fx);
    return static_cast<float>(z0 * (1.0 - fy) + z1 * fy);
}

float HeightfieldMatrix::getPhysical(double px, double py) const noexcept {
    if (m_dx <= 1e-12 || m_dy <= 1e-12) return 0.0f;
    return sampleBilinear(px / m_dx, py / m_dy);
}

Point3D HeightfieldMatrix::computeNormal(int x, int y) const noexcept {
    if (m_data.empty() || m_width <= 0 || m_height <= 0) return Point3D(0.0, 0.0, 1.0);

    double dzdx = 0.0;
    if (m_width > 1) {
        if (x <= 0) {
            dzdx = (get(1, y) - get(0, y)) / m_dx;
        } else if (x >= m_width - 1) {
            dzdx = (get(m_width - 1, y) - get(m_width - 2, y)) / m_dx;
        } else {
            dzdx = (get(x + 1, y) - get(x - 1, y)) / (2.0 * m_dx);
        }
    }

    double dzdy = 0.0;
    if (m_height > 1) {
        if (y <= 0) {
            dzdy = (get(x, 1) - get(x, 0)) / m_dy;
        } else if (y >= m_height - 1) {
            dzdy = (get(x, m_height - 1) - get(x, m_height - 2)) / m_dy;
        } else {
            dzdy = (get(x, y + 1) - get(x, y - 1)) / (2.0 * m_dy);
        }
    }

    double nx = -dzdx;
    double ny = -dzdy;
    double nz = 1.0;
    double len = std::hypot(nx, ny, nz);
    if (len > 1e-12) {
        return Point3D(nx / len, ny / len, nz / len);
    }
    return Point3D(0.0, 0.0, 1.0);
}

Point3D HeightfieldMatrix::computeNormalPhysical(double px, double py) const noexcept {
    double epsX = m_dx > 0.0 ? m_dx * 0.5 : 0.5;
    double epsY = m_dy > 0.0 ? m_dy * 0.5 : 0.5;
    double zR = getPhysical(px + epsX, py);
    double zL = getPhysical(px - epsX, py);
    double zU = getPhysical(px, py + epsY);
    double zD = getPhysical(px, py - epsY);
    double dzdx = (zR - zL) / (2.0 * epsX);
    double dzdy = (zU - zD) / (2.0 * epsY);
    double nx = -dzdx;
    double ny = -dzdy;
    double nz = 1.0;
    double len = std::hypot(nx, ny, nz);
    if (len > 1e-12) {
        return Point3D(nx / len, ny / len, nz / len);
    }
    return Point3D(0.0, 0.0, 1.0);
}

HeightfieldStats HeightfieldMatrix::computeStats() const {
    HeightfieldStats stats{};
    if (m_data.empty()) return stats;

    float minV = m_data[0];
    float maxV = m_data[0];
    double sum = 0.0;
    double sqSum = 0.0;
    const size_t count = m_data.size();
    const std::ptrdiff_t countSigned = static_cast<std::ptrdiff_t>(count);

#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        float localMinV = minV;
        float localMaxV = maxV;
        double localSum = 0.0;
        double localSqSum = 0.0;
#if defined(_OPENMP)
        #pragma omp for schedule(static) nowait
#endif
        for (std::ptrdiff_t i = 0; i < countSigned; ++i) {
            const float v = m_data[static_cast<size_t>(i)];
            if (v < localMinV) localMinV = v;
            if (v > localMaxV) localMaxV = v;
            localSum += v;
            localSqSum += static_cast<double>(v) * v;
        }
#if defined(_OPENMP)
        #pragma omp critical
#endif
        {
            if (localMinV < minV) minV = localMinV;
            if (localMaxV > maxV) maxV = localMaxV;
            sum += localSum;
            sqSum += localSqSum;
        }
#if defined(_OPENMP)
    }
#endif

    stats.minZ = minV;
    stats.maxZ = maxV;
    stats.validPixels = count;
    stats.avgZ = static_cast<float>(sum / count);
    stats.rmsZ = static_cast<float>(std::sqrt(sqSum / count));
    return stats;
}

float HeightfieldMatrix::minZ() const {
    if (m_data.empty()) return 0.0f;
    float minV = m_data[0];
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(m_data.size());
#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        float localMinV = minV;
#if defined(_OPENMP)
        #pragma omp for schedule(static) nowait
#endif
        for (std::ptrdiff_t i = 0; i < count; ++i) {
            const size_t idx = static_cast<size_t>(i);
            if (m_data[idx] < localMinV) localMinV = m_data[idx];
        }
#if defined(_OPENMP)
        #pragma omp critical
#endif
        {
            if (localMinV < minV) minV = localMinV;
        }
#if defined(_OPENMP)
    }
#endif
    return minV;
}

float HeightfieldMatrix::maxZ() const {
    if (m_data.empty()) return 0.0f;
    float maxV = m_data[0];
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(m_data.size());
#if defined(_OPENMP)
    #pragma omp parallel
    {
#endif
        float localMaxV = maxV;
#if defined(_OPENMP)
        #pragma omp for schedule(static) nowait
#endif
        for (std::ptrdiff_t i = 0; i < count; ++i) {
            const size_t idx = static_cast<size_t>(i);
            if (m_data[idx] > localMaxV) localMaxV = m_data[idx];
        }
#if defined(_OPENMP)
        #pragma omp critical
#endif
        {
            if (localMaxV > maxV) maxV = localMaxV;
        }
#if defined(_OPENMP)
    }
#endif
    return maxV;
}

float HeightfieldMatrix::averageZ() const {
    if (m_data.empty()) return 0.0f;
    double sum = 0.0;
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(m_data.size());
#if defined(_OPENMP)
    #pragma omp parallel for reduction(+:sum) schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < count; ++i) {
        sum += m_data[static_cast<size_t>(i)];
    }
    return static_cast<float>(sum / count);
}

bool HeightfieldMatrix::isZero(float tol) const noexcept {
    if (m_data.empty()) return true;
    for (float v : m_data) {
        if (std::abs(v) > tol) return false;
    }
    return true;
}

void HeightfieldMatrix::fill(float value) {
    std::fill(m_data.begin(), m_data.end(), value);
}

void HeightfieldMatrix::clear() {
    fill(0.0f);
}

void HeightfieldMatrix::scaleZ(float factor) {
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(m_data.size());
#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < count; ++i) {
        m_data[static_cast<size_t>(i)] *= factor;
    }
}

void HeightfieldMatrix::offsetZ(float deltaZ) {
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(m_data.size());
#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < count; ++i) {
        m_data[static_cast<size_t>(i)] += deltaZ;
    }
}

void HeightfieldMatrix::clampZ(float minVal, float maxVal) {
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(m_data.size());
#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < count; ++i) {
        const size_t idx = static_cast<size_t>(i);
        m_data[idx] = std::clamp(m_data[idx], minVal, maxVal);
    }
}

void HeightfieldMatrix::invert() {
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(m_data.size());
#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < count; ++i) {
        const size_t idx = static_cast<size_t>(i);
        m_data[idx] = -m_data[idx];
    }
}

void HeightfieldMatrix::invertEnvelope(float minZ, float maxZ) {
    const float sum = minZ + maxZ;
    const std::ptrdiff_t count = static_cast<std::ptrdiff_t>(m_data.size());
#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (std::ptrdiff_t i = 0; i < count; ++i) {
        const size_t idx = static_cast<size_t>(i);
        m_data[idx] = sum - m_data[idx];
    }
}

void HeightfieldMatrix::mirror(bool horizontal, bool vertical) {
    if (!horizontal && !vertical) return;
    if (m_width <= 0 || m_height <= 0 || m_data.empty()) return;

    if (horizontal) {
#if defined(_OPENMP)
        #pragma omp parallel for schedule(static)
#endif
        for (int y = 0; y < m_height; ++y) {
            size_t rowOffset = static_cast<size_t>(y) * m_width;
            for (int x = 0; x < m_width / 2; ++x) {
                std::swap(m_data[rowOffset + x], m_data[rowOffset + (m_width - 1 - x)]);
            }
        }
    }

    if (vertical) {
#if defined(_OPENMP)
        #pragma omp parallel for schedule(static)
#endif
        for (int y = 0; y < m_height / 2; ++y) {
            int oppY = m_height - 1 - y;
            size_t row1 = static_cast<size_t>(y) * m_width;
            size_t row2 = static_cast<size_t>(oppY) * m_width;
            for (int x = 0; x < m_width; ++x) {
                std::swap(m_data[row1 + x], m_data[row2 + x]);
            }
        }
    }
}

void HeightfieldMatrix::rotate90(int turns) {
    int t = ((turns % 4) + 4) % 4;
    if (t == 0) return;
    if (m_width <= 0 || m_height <= 0 || m_data.empty()) return;

    if (t == 2) {
        // 180 degrees: in-place flip both horizontal and vertical
        mirror(true, true);
        return;
    }

    int newW = m_height;
    int newH = m_width;
    std::vector<float> newData(static_cast<size_t>(newW) * newH, 0.0f);

    if (t == 1) {
        // 90 deg Clockwise in Cartesian space: x_new = y_old, y_new = (m_width - 1) - x_old
#if defined(_OPENMP)
        #pragma omp parallel for schedule(static)
#endif
        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                int nx = y;
                int ny = (m_width - 1) - x;
                newData[static_cast<size_t>(ny) * newW + nx] = m_data[static_cast<size_t>(y) * m_width + x];
            }
        }
    } else if (t == 3) {
        // 90 deg Counter-Clockwise (270 CW): x_new = (m_height - 1) - y_old, y_new = x_old
#if defined(_OPENMP)
        #pragma omp parallel for schedule(static)
#endif
        for (int y = 0; y < m_height; ++y) {
            for (int x = 0; x < m_width; ++x) {
                int nx = (m_height - 1) - y;
                int ny = x;
                newData[static_cast<size_t>(ny) * newW + nx] = m_data[static_cast<size_t>(y) * m_width + x];
            }
        }
    }

    m_width = newW;
    m_height = newH;
    m_data = std::move(newData);
    std::swap(m_physicalWidth, m_physicalHeight);
    updatePitch();
}

HeightfieldMatrix HeightfieldMatrix::resample(int targetWidth, int targetHeight) const {
    int tw = std::max(1, targetWidth);
    int th = std::max(1, targetHeight);
    HeightfieldMatrix result(tw, th, m_physicalWidth, m_physicalHeight, 0.0f);

    double sx = static_cast<double>(m_width) / static_cast<double>(tw);
    double sy = static_cast<double>(m_height) / static_cast<double>(th);

#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < th; ++y) {
        double gy = (static_cast<double>(y) + 0.5) * sy - 0.5;
        for (int x = 0; x < tw; ++x) {
            double gx = (static_cast<double>(x) + 0.5) * sx - 0.5;
            result.set(x, y, sampleBilinear(gx, gy));
        }
    }
    return result;
}

HeightfieldMatrix HeightfieldMatrix::cappedForMeshExport(int maxDimension) const {
    const int cap = std::max(2, maxDimension);
    const int maxDim = std::max(m_width, m_height);
    if (maxDim <= cap || m_width < 2 || m_height < 2) {
        return *this;
    }

    const double ratio = static_cast<double>(cap) / static_cast<double>(maxDim);
    const int tw = std::max(2, static_cast<int>(std::lround(m_width * ratio)));
    const int th = std::max(2, static_cast<int>(std::lround(m_height * ratio)));
    HeightfieldMatrix result(tw, th, m_physicalWidth, m_physicalHeight, 0.0f);

    const double sx = static_cast<double>(m_width - 1) / static_cast<double>(tw - 1);
    const double sy = static_cast<double>(m_height - 1) / static_cast<double>(th - 1);

#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < th; ++y) {
        const double gy = std::clamp(static_cast<double>(y) * sy, 0.0, static_cast<double>(m_height - 1));
        const int ny = std::clamp(static_cast<int>(std::lround(gy)), 0, m_height - 1);
        for (int x = 0; x < tw; ++x) {
            const double gx = std::clamp(static_cast<double>(x) * sx, 0.0, static_cast<double>(m_width - 1));
            const int nx = std::clamp(static_cast<int>(std::lround(gx)), 0, m_width - 1);
            // Keep flat Z == 0 floor strictly 0.0 so skipFlatZero=true never emits flat border cells
            if (std::abs(get(nx, ny)) < 1e-6f) {
                result.set(x, y, 0.0f);
            } else {
                result.set(x, y, sampleBilinear(gx, gy));
            }
        }
    }
    return result;
}

HeightfieldMatrix HeightfieldMatrix::cropRegion(
    double srcMinXMm,
    double srcMinYMm,
    double cropWidthMm,
    double cropHeightMm,
    int targetWidth,
    int targetHeight
) const {
    const int tw = std::max(1, targetWidth);
    const int th = std::max(1, targetHeight);
    const double cw = (cropWidthMm > 1e-6) ? cropWidthMm : 1.0;
    const double ch = (cropHeightMm > 1e-6) ? cropHeightMm : 1.0;
    HeightfieldMatrix result(tw, th, cw, ch, 0.0f);

    if (m_data.empty() || m_width <= 0 || m_height <= 0 || m_dx <= 1e-12 || m_dy <= 1e-12) {
        return result;
    }

    const double dstDx = result.deltaX();
    const double dstDy = result.deltaY();
    const bool exactPitchX = std::abs(m_dx - dstDx) < 1e-6;
    const bool exactPitchY = std::abs(m_dy - dstDy) < 1e-6;

#if defined(_OPENMP)
    #pragma omp parallel for schedule(static)
#endif
    for (int y = 0; y < th; ++y) {
        const double srcPhysY = srcMinYMm + (static_cast<double>(y) + 0.5) * dstDy;
        const double gy = srcPhysY / m_dy - 0.5;
        if (gy < -0.5 || gy > static_cast<double>(m_height) - 0.5) {
            continue;
        }
        const bool snapY = exactPitchY && std::abs(gy - std::round(gy)) < 1e-4;
        const int iy = std::clamp(static_cast<int>(std::lround(gy)), 0, m_height - 1);

        for (int x = 0; x < tw; ++x) {
            const double srcPhysX = srcMinXMm + (static_cast<double>(x) + 0.5) * dstDx;
            const double gx = srcPhysX / m_dx - 0.5;
            if (gx < -0.5 || gx > static_cast<double>(m_width) - 0.5) {
                continue;
            }
            if (snapY && exactPitchX && std::abs(gx - std::round(gx)) < 1e-4) {
                const int ix = std::clamp(static_cast<int>(std::lround(gx)), 0, m_width - 1);
                result.set(x, y, get(ix, iy));
            } else {
                const double clampedGx = std::clamp(gx, 0.0, static_cast<double>(m_width - 1));
                const double clampedGy = std::clamp(gy, 0.0, static_cast<double>(m_height - 1));
                result.set(x, y, sampleBilinear(clampedGx, clampedGy));
            }
        }
    }
    return result;
}

std::vector<uint8_t> HeightfieldMatrix::toBinary() const {
    size_t byteCount = m_data.size() * sizeof(float);
    std::vector<uint8_t> buf(byteCount);
    if (byteCount > 0) {
        std::memcpy(buf.data(), m_data.data(), byteCount);
    }
    return buf;
}

HeightfieldMatrix HeightfieldMatrix::fromBinary(const uint8_t* rawData, size_t sizeBytes, int width, int height, double physicalW, double physicalH) {
    size_t expectedFloats = static_cast<size_t>(width) * height;
    size_t expectedBytes = expectedFloats * sizeof(float);
    if (sizeBytes < expectedBytes) {
        throw std::runtime_error("Binary buffer too small for HeightfieldMatrix");
    }
    HeightfieldMatrix mat(width, height, physicalW, physicalH);
    std::memcpy(mat.data(), rawData, expectedBytes);
    return mat;
}

std::vector<uint8_t> HeightfieldMatrix::compressZlib(int level) const {
    std::vector<uint8_t> raw = toBinary();
    uLongf destLen = compressBound(static_cast<uLong>(raw.size()));
    std::vector<uint8_t> compressed(destLen);

    z_stream strm{};
    strm.zalloc = Z_NULL;
    strm.zfree = Z_NULL;
    strm.opaque = Z_NULL;

    if (deflateInit(&strm, level) != Z_OK) {
        throw std::runtime_error("deflateInit failed");
    }

    strm.avail_in = static_cast<uInt>(raw.size());
    strm.next_in = raw.data();
    strm.avail_out = static_cast<uInt>(compressed.size());
    strm.next_out = compressed.data();

    deflate(&strm, Z_FINISH);
    destLen = strm.total_out;
    deflateEnd(&strm);

    compressed.resize(destLen);
    return compressed;
}

HeightfieldMatrix HeightfieldMatrix::decompressZlib(const uint8_t* compressedData, size_t sizeBytes, int width, int height, double physicalW, double physicalH) {
    if (!compressedData || sizeBytes == 0) {
        return HeightfieldMatrix(width, height, physicalW, physicalH, 0.0f);
    }

    size_t expectedFloats = (width > 0 && height > 0) ? (static_cast<size_t>(width) * height) : 0;
    size_t initialBytes = (expectedFloats > 0) ? (expectedFloats * sizeof(float)) : (sizeBytes * 4);
    if (initialBytes < 65536) initialBytes = 65536;

    std::vector<uint8_t> decompressed(initialBytes);

    z_stream strm{};
    strm.zalloc = Z_NULL;
    strm.zfree = Z_NULL;
    strm.opaque = Z_NULL;
    strm.avail_in = static_cast<uInt>(sizeBytes);
    strm.next_in = const_cast<Bytef*>(compressedData);

    if (inflateInit(&strm) != Z_OK) {
        throw std::runtime_error("inflateInit failed");
    }

    size_t totalBytes = 0;
    int ret = Z_OK;
    while (ret == Z_OK) {
        if (totalBytes >= decompressed.size()) {
            decompressed.resize(decompressed.size() * 2);
        }
        strm.avail_out = static_cast<uInt>(decompressed.size() - totalBytes);
        strm.next_out = decompressed.data() + totalBytes;
        ret = inflate(&strm, Z_NO_FLUSH);
        totalBytes = strm.total_out;
        if (ret == Z_STREAM_END) break;
        if (ret != Z_OK && ret != Z_BUF_ERROR) {
            inflateEnd(&strm);
            throw std::runtime_error("inflate decompression failed");
        }
    }
    inflateEnd(&strm);
    decompressed.resize(totalBytes);

    size_t totalFloats = totalBytes / sizeof(float);
    int finalW = width;
    int finalH = height;

    if (finalW > 0 && finalH > 0 && static_cast<size_t>(finalW) * finalH != totalFloats) {
        if (finalW > 0 && totalFloats % finalW == 0) {
            finalH = static_cast<int>(totalFloats / finalW);
        } else if (finalH > 0 && totalFloats % finalH == 0) {
            finalW = static_cast<int>(totalFloats / finalH);
        }
    } else if (finalW <= 0 || finalH <= 0) {
        int side = static_cast<int>(std::round(std::sqrt(totalFloats)));
        if (static_cast<size_t>(side) * side == totalFloats) {
            finalW = side;
            finalH = side;
        }
    }

    return fromBinary(decompressed.data(), decompressed.size(), finalW, finalH, physicalW, physicalH);
}

std::vector<std::array<Point3D, 3>> HeightfieldMatrix::exportStlTriangles(bool skipFlatZero) const {
    std::vector<std::array<Point3D, 3>> triangles;
    if (m_width < 2 || m_height < 2) return triangles;

    triangles.reserve(static_cast<size_t>(m_width - 1) * (m_height - 1) * 2);

    for (int y = 0; y < m_height - 1; ++y) {
        double y0 = static_cast<double>(y) * m_dy;
        double y1 = static_cast<double>(y + 1) * m_dy;
        for (int x = 0; x < m_width - 1; ++x) {
            float z00 = get(x, y);
            float z10 = get(x + 1, y);
            float z01 = get(x, y + 1);
            float z11 = get(x + 1, y + 1);

            // Optimization: skip flat zero-plane canvas cells to prevent gigabyte-sized STL files
            if (skipFlatZero && std::abs(z00) < 1e-6f && std::abs(z10) < 1e-6f &&
                std::abs(z01) < 1e-6f && std::abs(z11) < 1e-6f) {
                continue;
            }

            double x0 = static_cast<double>(x) * m_dx;
            double x1 = static_cast<double>(x + 1) * m_dx;

            Point3D p00(x0, y0, z00);
            Point3D p10(x1, y0, z10);
            Point3D p01(x0, y1, z01);
            Point3D p11(x1, y1, z11);

            triangles.push_back({p00, p10, p11});
            triangles.push_back({p00, p11, p01});
        }
    }

    if (triangles.empty() && m_width >= 2 && m_height >= 2) {
        Point3D p00(0.0, 0.0, 0.0);
        Point3D p10(m_physicalWidth, 0.0, 0.0);
        Point3D p01(0.0, m_physicalHeight, 0.0);
        Point3D p11(m_physicalWidth, m_physicalHeight, 0.0);
        triangles.push_back({p00, p10, p11});
        triangles.push_back({p00, p11, p01});
    }

    return triangles;
}

bool HeightfieldMatrix::exportStlBinary(const std::string& filePath, const std::string& header, bool skipFlatZero) const {
    std::ofstream out(filePath, std::ios::binary);
    if (!out) return false;

    char headerBuf[80]{};
    size_t copyLen = std::min(header.size(), size_t(79));
    std::memcpy(headerBuf, header.data(), copyLen);
    out.write(headerBuf, 80);

    auto triangles = exportStlTriangles(skipFlatZero);
    uint32_t triangleCount = static_cast<uint32_t>(triangles.size());
    out.write(reinterpret_cast<const char*>(&triangleCount), 4);

    for (const auto& tri : triangles) {
        Point3D u = tri[1] - tri[0];
        Point3D v = tri[2] - tri[0];
        Point3D normal = normalize(crossProduct(u, v));

        float record[12] = {
            static_cast<float>(normal.x), static_cast<float>(normal.y), static_cast<float>(normal.z),
            static_cast<float>(tri[0].x), static_cast<float>(tri[0].y), static_cast<float>(tri[0].z),
            static_cast<float>(tri[1].x), static_cast<float>(tri[1].y), static_cast<float>(tri[1].z),
            static_cast<float>(tri[2].x), static_cast<float>(tri[2].y), static_cast<float>(tri[2].z)
        };
        out.write(reinterpret_cast<const char*>(record), sizeof(record));
        uint16_t attr = 0;
        out.write(reinterpret_cast<const char*>(&attr), 2);
    }
    return out.good();
}

bool HeightfieldMatrix::exportStlAscii(const std::string& filePath, const std::string& solidName, bool skipFlatZero) const {
    std::ofstream out(filePath);
    if (!out) return false;
    out.imbue(std::locale::classic());

    out << "solid " << solidName << "\n";
    auto triangles = exportStlTriangles(skipFlatZero);
    for (const auto& tri : triangles) {
        Point3D u = tri[1] - tri[0];
        Point3D v = tri[2] - tri[0];
        Point3D normal = normalize(crossProduct(u, v));

        out << "  facet normal " << normal.x << " " << normal.y << " " << normal.z << "\n";
        out << "    outer loop\n";
        out << "      vertex " << tri[0].x << " " << tri[0].y << " " << tri[0].z << "\n";
        out << "      vertex " << tri[1].x << " " << tri[1].y << " " << tri[1].z << "\n";
        out << "      vertex " << tri[2].x << " " << tri[2].y << " " << tri[2].z << "\n";
        out << "    endloop\n";
        out << "  endfacet\n";
    }
    out << "endsolid " << solidName << "\n";
    return out.good();
}

bool HeightfieldMatrix::exportObj(const std::string& filePath, const std::string& objectName, bool skipFlatZero) const {
    if (m_width < 2 || m_height < 2) return false;

    std::ofstream out(filePath, std::ios::binary);
    if (!out) return false;

    auto appendFloat = [](std::string& dst, double val) {
        if (std::abs(val) < 1e-12) val = 0.0;
        char tmp[64];
        auto [ptr, ec] = std::to_chars(tmp, tmp + sizeof(tmp), val, std::chars_format::general, 7);
        if (ec == std::errc{}) {
            dst.append(tmp, static_cast<size_t>(ptr - tmp));
        } else {
            dst.push_back('0');
        }
    };
    auto appendInt = [](std::string& dst, int val) {
        char tmp[32];
        auto [ptr, ec] = std::to_chars(tmp, tmp + sizeof(tmp), val);
        if (ec == std::errc{}) {
            dst.append(tmp, static_cast<size_t>(ptr - tmp));
        } else {
            dst.push_back('0');
        }
    };

    const size_t totalVerts = static_cast<size_t>(m_width) * static_cast<size_t>(m_height);
    std::vector<int> vertexIndices(totalVerts, 0);

    size_t keptCellCount = 0;
    for (int y = 0; y < m_height - 1; ++y) {
        for (int x = 0; x < m_width - 1; ++x) {
            const float z00 = get(x, y);
            const float z10 = get(x + 1, y);
            const float z01 = get(x, y + 1);
            const float z11 = get(x + 1, y + 1);
            if (skipFlatZero && std::abs(z00) < 1e-6f && std::abs(z10) < 1e-6f &&
                std::abs(z01) < 1e-6f && std::abs(z11) < 1e-6f) {
                continue;
            }
            const size_t idx00 = static_cast<size_t>(y) * m_width + x;
            const size_t idx10 = idx00 + 1;
            const size_t idx01 = static_cast<size_t>(y + 1) * m_width + x;
            const size_t idx11 = idx01 + 1;
            vertexIndices[idx00] = 1;
            vertexIndices[idx10] = 1;
            vertexIndices[idx01] = 1;
            vertexIndices[idx11] = 1;
            ++keptCellCount;
        }
    }

    std::string buf;
    buf.reserve(65536);
    auto flushIfNeeded = [&]() {
        if (buf.size() >= 65536) {
            out.write(buf.data(), static_cast<std::streamsize>(buf.size()));
            buf.clear();
        }
    };

    buf.append("# DegMill 3D Mesh Export\n");
    if (!objectName.empty()) {
        buf.append("o ");
        buf.append(objectName);
        buf.push_back('\n');
    }

    if (keptCellCount == 0) {
        // Match exportStlTriangles() fallback for completely flat Z == 0 reliefs
        const double w = m_physicalWidth;
        const double h = m_physicalHeight;
        buf.append("v 0 0 0\n");
        buf.append("v "); appendFloat(buf, w); buf.append(" 0 0\n");
        buf.append("v 0 "); appendFloat(buf, h); buf.append(" 0\n");
        buf.append("v "); appendFloat(buf, w); buf.push_back(' '); appendFloat(buf, h); buf.append(" 0\n");
        buf.append("f 1 2 4\n");
        buf.append("f 1 4 3\n");
        out.write(buf.data(), static_cast<std::streamsize>(buf.size()));
        return out.good();
    }

    int nextObjIndex = 1;
    for (int y = 0; y < m_height; ++y) {
        const double py = static_cast<double>(y) * m_dy;
        const size_t rowBase = static_cast<size_t>(y) * m_width;
        for (int x = 0; x < m_width; ++x) {
            const size_t idx = rowBase + x;
            if (vertexIndices[idx] == 0) continue;
            vertexIndices[idx] = nextObjIndex++;

            buf.append("v ");
            appendFloat(buf, static_cast<double>(x) * m_dx);
            buf.push_back(' ');
            appendFloat(buf, py);
            buf.push_back(' ');
            appendFloat(buf, static_cast<double>(m_data[idx]));
            buf.push_back('\n');
            flushIfNeeded();
        }
    }

    for (int y = 0; y < m_height - 1; ++y) {
        for (int x = 0; x < m_width - 1; ++x) {
            const size_t idx00 = static_cast<size_t>(y) * m_width + x;
            const size_t idx10 = idx00 + 1;
            const size_t idx01 = static_cast<size_t>(y + 1) * m_width + x;
            const size_t idx11 = idx01 + 1;

            const int i00 = vertexIndices[idx00];
            const int i10 = vertexIndices[idx10];
            const int i01 = vertexIndices[idx01];
            const int i11 = vertexIndices[idx11];
            if (i00 == 0 || i10 == 0 || i01 == 0 || i11 == 0) continue;

            const float z00 = m_data[idx00];
            const float z10 = m_data[idx10];
            const float z01 = m_data[idx01];
            const float z11 = m_data[idx11];
            if (skipFlatZero && std::abs(z00) < 1e-6f && std::abs(z10) < 1e-6f &&
                std::abs(z01) < 1e-6f && std::abs(z11) < 1e-6f) {
                continue;
            }

            buf.append("f ");
            appendInt(buf, i00); buf.push_back(' ');
            appendInt(buf, i10); buf.push_back(' ');
            appendInt(buf, i11); buf.push_back('\n');

            buf.append("f ");
            appendInt(buf, i00); buf.push_back(' ');
            appendInt(buf, i11); buf.push_back(' ');
            appendInt(buf, i01); buf.push_back('\n');
            flushIfNeeded();
        }
    }

    if (!buf.empty()) {
        out.write(buf.data(), static_cast<std::streamsize>(buf.size()));
    }
    return out.good();
}

} // namespace degmill::relief
