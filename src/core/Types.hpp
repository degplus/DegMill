// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <cmath>
#include <algorithm>
#include <string>
#include <numbers>
#include <utility>
#include <QImage>

namespace degmill::core {

namespace detail {
[[nodiscard]] constexpr double constexprAbs(double value) noexcept {
    return (value < 0.0) ? -value : value;
}
} // namespace detail

enum class Unit {
    Millimeters = 0,
    Inches = 1
};

enum class OriginPosition {
    BottomLeft = 0,
    TopLeft = 1,
    TopRight = 2,
    BottomRight = 3,
    Center = 4
};

enum class AnchorPosition {
    TopLeft = 0,
    TopCenter = 1,
    TopRight = 2,
    MidLeft = 3,
    Center = 4,
    MidRight = 5,
    BottomLeft = 6,
    BottomCenter = 7,
    BottomRight = 8
};

[[nodiscard]] constexpr std::pair<double, double> getAnchorFactors(AnchorPosition anchor) noexcept {
    switch (anchor) {
        case AnchorPosition::TopLeft:      return {0.0, 1.0};
        case AnchorPosition::TopCenter:    return {0.5, 1.0};
        case AnchorPosition::TopRight:     return {1.0, 1.0};
        case AnchorPosition::MidLeft:      return {0.0, 0.5};
        case AnchorPosition::Center:       return {0.5, 0.5};
        case AnchorPosition::MidRight:     return {1.0, 0.5};
        case AnchorPosition::BottomLeft:   return {0.0, 0.0};
        case AnchorPosition::BottomCenter: return {0.5, 0.0};
        case AnchorPosition::BottomRight:  return {1.0, 0.0};
    }
    return {0.5, 0.5};
}

enum class ZZeroReference {
    TopSurface = 0,
    BottomBed = 1
};

enum class RotationAxis {
    AlongX = 0,
    AlongY = 1
};

enum class RotaryZZero {
    Surface = 0,
    Centerline = 1
};

enum class FilletType {
    Round = 0,        // Fillet arc (Arco de fillet tradicional)
    DogBone = 1,      // Dog bone (Alívio diagonal CNC a 45°)
    TBone = 2,        // T-bone (Alívio lateral alinhado à aresta)
    External = 3,     // External arc (Arco externo invertido)
    ExtendCorner = 4  // Extend / trim to sharp corner (Estender/trimar para canto vivo)
};

struct Point2D {
    double x{0.0};
    double y{0.0};

    constexpr Point2D() = default;
    constexpr Point2D(double xVal, double yVal) : x(xVal), y(yVal) {}

    [[nodiscard]] double distanceTo(const Point2D& other) const noexcept {
        const double dx = x - other.x;
        const double dy = y - other.y;
        return std::hypot(dx, dy);
    }

    [[nodiscard]] double distanceToSq(const Point2D& other) const noexcept {
        const double dx = x - other.x;
        const double dy = y - other.y;
        return (dx * dx) + (dy * dy);
    }

    [[nodiscard]] double length() const noexcept {
        return std::hypot(x, y);
    }

    [[nodiscard]] double dot(const Point2D& other) const noexcept {
        return (x * other.x) + (y * other.y);
    }

    [[nodiscard]] Point2D translate(double dx, double dy) const noexcept {
        return Point2D(x + dx, y + dy);
    }

    [[nodiscard]] Point2D scale(double sx, double sy, const Point2D& origin = {0.0, 0.0}) const noexcept {
        return Point2D(origin.x + (x - origin.x) * sx, origin.y + (y - origin.y) * sy);
    }

    [[nodiscard]] Point2D rotate(double angleDeg, const Point2D& origin = {0.0, 0.0}) const noexcept {
        const double rad = angleDeg * (std::numbers::pi / 180.0);
        const double cosA = std::cos(rad);
        const double sinA = std::sin(rad);
        const double dx = x - origin.x;
        const double dy = y - origin.y;
        return Point2D(
            origin.x + (dx * cosA - dy * sinA),
            origin.y + (dx * sinA + dy * cosA)
        );
    }

    [[nodiscard]] Point2D mirror(char axis = 'x', double origin = 0.0) const noexcept {
        if (axis == 'x' || axis == 'X') {
            return Point2D((2.0 * origin) - x, y);
        } else {
            return Point2D(x, (2.0 * origin) - y);
        }
    }

    constexpr Point2D operator+(const Point2D& other) const noexcept {
        return Point2D(x + other.x, y + other.y);
    }

    constexpr Point2D operator-(const Point2D& other) const noexcept {
        return Point2D(x - other.x, y - other.y);
    }

    constexpr Point2D operator*(double scalar) const noexcept {
        return Point2D(x * scalar, y * scalar);
    }

    constexpr Point2D operator/(double scalar) const noexcept {
        return Point2D(x / scalar, y / scalar);
    }

    constexpr bool operator==(const Point2D& other) const noexcept {
        return (detail::constexprAbs(x - other.x) < 1e-6) && (detail::constexprAbs(y - other.y) < 1e-6);
    }
};

struct Point3D {
    double x{0.0};
    double y{0.0};
    double z{0.0};

    constexpr Point3D() = default;
    constexpr Point3D(double xVal, double yVal, double zVal) : x(xVal), y(yVal), z(zVal) {}

    [[nodiscard]] double distanceTo(const Point3D& other) const noexcept {
        const double dx = x - other.x;
        const double dy = y - other.y;
        const double dz = z - other.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    constexpr Point3D operator+(const Point3D& other) const noexcept {
        return Point3D(x + other.x, y + other.y, z + other.z);
    }

    constexpr Point3D operator-(const Point3D& other) const noexcept {
        return Point3D(x - other.x, y - other.y, z - other.z);
    }

    constexpr Point3D operator*(double scalar) const noexcept {
        return Point3D(x * scalar, y * scalar, z * scalar);
    }

    constexpr bool operator==(const Point3D& other) const noexcept {
        return (detail::constexprAbs(x - other.x) < 1e-6) &&
               (detail::constexprAbs(y - other.y) < 1e-6) &&
               (detail::constexprAbs(z - other.z) < 1e-6);
    }
};

struct BoundingBox2D {
    Point2D minPoint{0.0, 0.0};
    Point2D maxPoint{0.0, 0.0};
    bool isValid{false};

    constexpr BoundingBox2D() = default;
    constexpr BoundingBox2D(const Point2D& minPt, const Point2D& maxPt)
        : minPoint(minPt), maxPoint(maxPt), isValid(true) {}
    constexpr BoundingBox2D(double minX, double minY, double maxX, double maxY)
        : minPoint(minX, minY), maxPoint(maxX, maxY), isValid(true) {}

    void expandToInclude(const Point2D& pt) noexcept {
        if (!isValid) {
            minPoint = pt;
            maxPoint = pt;
            isValid = true;
            return;
        }
        minPoint.x = std::min(minPoint.x, pt.x);
        minPoint.y = std::min(minPoint.y, pt.y);
        maxPoint.x = std::max(maxPoint.x, pt.x);
        maxPoint.y = std::max(maxPoint.y, pt.y);
    }

    void expandToInclude(const BoundingBox2D& other) noexcept {
        if (!other.isValid) return;
        if (!isValid) {
            minPoint = other.minPoint;
            maxPoint = other.maxPoint;
            isValid = true;
            return;
        }
        minPoint.x = std::min(minPoint.x, other.minPoint.x);
        minPoint.y = std::min(minPoint.y, other.minPoint.y);
        maxPoint.x = std::max(maxPoint.x, other.maxPoint.x);
        maxPoint.y = std::max(maxPoint.y, other.maxPoint.y);
    }

    [[nodiscard]] double width() const noexcept { return isValid ? std::max(0.0, maxPoint.x - minPoint.x) : 0.0; }
    [[nodiscard]] double height() const noexcept { return isValid ? std::max(0.0, maxPoint.y - minPoint.y) : 0.0; }
    [[nodiscard]] Point2D center() const noexcept {
        return isValid ? Point2D((minPoint.x + maxPoint.x) * 0.5, (minPoint.y + maxPoint.y) * 0.5) : Point2D(0.0, 0.0);
    }

    [[nodiscard]] bool contains(const Point2D& pt) const noexcept {
        if (!isValid) return false;
        return (pt.x >= minPoint.x - 1e-6) && (pt.x <= maxPoint.x + 1e-6) &&
               (pt.y >= minPoint.y - 1e-6) && (pt.y <= maxPoint.y + 1e-6);
    }

    [[nodiscard]] bool intersects(const BoundingBox2D& other) const noexcept {
        if (!isValid || !other.isValid) return false;
        return !(maxPoint.x < other.minPoint.x || minPoint.x > other.maxPoint.x ||
                 maxPoint.y < other.minPoint.y || minPoint.y > other.maxPoint.y);
    }

    [[nodiscard]] bool approxEquals(const BoundingBox2D& other, double eps = 1e-4) const noexcept {
        if (!isValid || !other.isValid) return isValid == other.isValid;
        return std::abs(minPoint.x - other.minPoint.x) <= eps &&
               std::abs(minPoint.y - other.minPoint.y) <= eps &&
               std::abs(maxPoint.x - other.maxPoint.x) <= eps &&
               std::abs(maxPoint.y - other.maxPoint.y) <= eps;
    }

    [[nodiscard]] BoundingBox2D pad(double padding) const noexcept {
        if (!isValid) return *this;
        return BoundingBox2D(
            minPoint.x - padding, minPoint.y - padding,
            maxPoint.x + padding, maxPoint.y + padding
        );
    }
};

struct RotaryConfig {
    bool isRotary{false};
    double diameter{50.0};
    double length{100.0};
    RotationAxis axis{RotationAxis::AlongX};
    RotaryZZero zZero{RotaryZZero::Surface};

    [[nodiscard]] double circumference() const noexcept {
        return std::numbers::pi * diameter;
    }

    [[nodiscard]] double unwrappedWidth() const noexcept {
        return (axis == RotationAxis::AlongX) ? length : circumference();
    }

    [[nodiscard]] double unwrappedHeight() const noexcept {
        return (axis == RotationAxis::AlongX) ? circumference() : length;
    }

    constexpr bool operator==(const RotaryConfig& other) const noexcept {
        return (isRotary == other.isRotary) &&
               (detail::constexprAbs(diameter - other.diameter) < 1e-6) &&
               (detail::constexprAbs(length - other.length) < 1e-6) &&
               (axis == other.axis) &&
               (zZero == other.zZero);
    }
};

enum class ZZeroPosition {
    Top = 0,
    Bottom = 1,
    Direct = 2
};

// ---------------------------------------------------------------------------
// StockMaterial — the physical workpiece envelope (stock block).
// Shared by ProjectDocument, ModelSetupDialog, and Viewport2D.
// ---------------------------------------------------------------------------
struct StockMaterial {
    double width{100.0};         // X dimension
    double height{100.0};        // Y dimension
    double thickness{15.0};      // Z dimension (Stock Thickness)
    Unit unit{Unit::Millimeters};
    OriginPosition origin{OriginPosition::BottomLeft};
    int  resolutionLevel{2000};  // Longer edge resolution for heightfield matrix
    std::string materialName{"Wood (MDF)"};

    // Material Setup parameters
    ZZeroPosition zZero{ZZeroPosition::Top};
    double modelThickness{0.0};
    double topOffset{0.0};
    double bottomOffset{0.0};

    constexpr bool operator==(const StockMaterial& other) const noexcept {
        return (detail::constexprAbs(width - other.width) < 1e-6) &&
               (detail::constexprAbs(height - other.height) < 1e-6) &&
               (detail::constexprAbs(thickness - other.thickness) < 1e-6) &&
               (unit == other.unit) &&
               (origin == other.origin) &&
               (resolutionLevel == other.resolutionLevel) &&
               (zZero == other.zZero) &&
               (detail::constexprAbs(modelThickness - other.modelThickness) < 1e-6) &&
               (detail::constexprAbs(topOffset - other.topOffset) < 1e-6) &&
               (detail::constexprAbs(bottomOffset - other.bottomOffset) < 1e-6);
    }

    constexpr bool operator!=(const StockMaterial& other) const noexcept {
        return !(*this == other);
    }

    // Returns the physical bounding box of the stock in world coordinates,
    // anchored so that the chosen origin corresponds to (0, 0).
    [[nodiscard]] BoundingBox2D physicalBounds() const {
        BoundingBox2D bbox;
        switch (origin) {
            case OriginPosition::BottomLeft:
                bbox = BoundingBox2D(0.0, 0.0, width, height);
                break;
            case OriginPosition::Center:
                bbox = BoundingBox2D(-width * 0.5, -height * 0.5,
                                      width * 0.5,  height * 0.5);
                break;
            case OriginPosition::TopLeft:
                bbox = BoundingBox2D(0.0, -height, width, 0.0);
                break;
            case OriginPosition::TopRight:
                bbox = BoundingBox2D(-width, -height, 0.0, 0.0);
                break;
            case OriginPosition::BottomRight:
                bbox = BoundingBox2D(-width, 0.0, 0.0, height);
                break;
        }
        return bbox;
    }

    [[nodiscard]] int resolutionX() const noexcept {
        if (width >= height && width > 0.0) return resolutionLevel;
        if (height > 0.0) return std::max(1, static_cast<int>(std::round(resolutionLevel * (width / height))));
        return resolutionLevel;
    }

    [[nodiscard]] int resolutionY() const noexcept {
        if (height >= width && height > 0.0) return resolutionLevel;
        if (width > 0.0) return std::max(1, static_cast<int>(std::round(resolutionLevel * (height / width))));
        return resolutionLevel;
    }

    // Convert internal model coordinates (0 to width, 0 to height) to World coordinates
    [[nodiscard]] Point2D modelToWorld(const Point2D& modelPt) const noexcept {
        const auto bounds = physicalBounds();
        return Point2D(bounds.minPoint.x + modelPt.x, bounds.minPoint.y + modelPt.y);
    }

    // Convert World coordinates to internal model coordinates
    [[nodiscard]] Point2D worldToModel(const Point2D& worldPt) const noexcept {
        const auto bounds = physicalBounds();
        return Point2D(worldPt.x - bounds.minPoint.x, worldPt.y - bounds.minPoint.y);
    }
};

// Type alias for backward compatibility across modules
using ModelConfig = StockMaterial;

// ---------------------------------------------------------------------------
// BitmapLayer — 2D reference/tracing bitmap positioned in world space (mm).
// ---------------------------------------------------------------------------
struct BitmapLayer {
    int id{0};
    std::string name{"Bitmap Layer 1"};
    bool visible{true};
    double opacity{1.0};        // 0.0 (transparent) .. 1.0 (opaque)
    double contrast{1.0};       // 0.0 (washed out to white) .. 1.0 (original vivid image)
    QImage image;
    double originX{0.0};        // Bottom-left X in world coordinates (mm)
    double originY{0.0};        // Bottom-left Y in world coordinates (mm)
    double widthMm{0.0};        // Physical width in mm
    double heightMm{0.0};       // Physical height in mm
    double rotationDeg{0.0};    // Counter-clockwise rotation around centerPoint() (degrees)
    double sourceDpiX{96.0};    // Detected or user-specified horizontal DPI
    double sourceDpiY{96.0};    // Detected or user-specified vertical DPI
    bool hasNativeDpi{false};   // True when source file carried valid physical DPI metadata
    bool keepAspectRatio{true};
    bool locked{true};          // True = background locked; false = unlocked for interactive realign
    double pivotOffsetX{0.0};   // Rotation pivot X offset from centerPoint() in unrotated local mm
    double pivotOffsetY{0.0};   // Rotation pivot Y offset from centerPoint() in unrotated local mm
    int colorLevels{0};         // 0 = original colors; >0 reserved for color-reduced vectorization

    [[nodiscard]] bool isEmpty() const noexcept {
        return image.isNull() || widthMm <= 1e-6 || heightMm <= 1e-6;
    }

    [[nodiscard]] Point2D centerPoint() const noexcept {
        return Point2D(originX + widthMm * 0.5, originY + heightMm * 0.5);
    }

    [[nodiscard]] Point2D pivotPoint() const noexcept {
        const Point2D c = centerPoint();
        if (std::abs(pivotOffsetX) <= 1e-9 && std::abs(pivotOffsetY) <= 1e-9) {
            return c;
        }
        const Point2D localPivot(pivotOffsetX, pivotOffsetY);
        const Point2D rotated = (std::abs(rotationDeg) < 1e-9)
            ? localPivot
            : localPivot.rotate(rotationDeg, Point2D(0.0, 0.0));
        return Point2D(c.x + rotated.x, c.y + rotated.y);
    }

    [[nodiscard]] bool hasCustomPivot() const noexcept {
        return std::hypot(pivotOffsetX, pivotOffsetY) > 1e-4;
    }

    void setPivotPoint(const Point2D& worldPt) noexcept {
        const Point2D c = centerPoint();
        const Point2D rel(worldPt.x - c.x, worldPt.y - c.y);
        const Point2D local = (std::abs(rotationDeg) < 1e-9)
            ? rel
            : rel.rotate(-rotationDeg, Point2D(0.0, 0.0));
        pivotOffsetX = local.x;
        pivotOffsetY = local.y;
    }

    void resetPivot() noexcept {
        pivotOffsetX = 0.0;
        pivotOffsetY = 0.0;
    }

    [[nodiscard]] BoundingBox2D unrotatedBounds() const noexcept {
        if (widthMm <= 0.0 || heightMm <= 0.0) return BoundingBox2D();
        return BoundingBox2D(originX, originY, originX + widthMm, originY + heightMm);
    }

    [[nodiscard]] BoundingBox2D boundingBox() const noexcept {
        if (widthMm <= 0.0 || heightMm <= 0.0) return BoundingBox2D();
        if (std::abs(rotationDeg) < 1e-9) {
            return unrotatedBounds();
        }
        const Point2D c = centerPoint();
        const Point2D corners[4] = {
            Point2D(originX, originY).rotate(rotationDeg, c),
            Point2D(originX + widthMm, originY).rotate(rotationDeg, c),
            Point2D(originX + widthMm, originY + heightMm).rotate(rotationDeg, c),
            Point2D(originX, originY + heightMm).rotate(rotationDeg, c)
        };
        BoundingBox2D bbox;
        for (const auto& pt : corners) {
            bbox.expandToInclude(pt);
        }
        return bbox;
    }

    void translate(double dx, double dy) noexcept {
        originX += dx;
        originY += dy;
    }

    void centerInBounds(const BoundingBox2D& bounds) noexcept {
        if (!bounds.isValid) return;
        const Point2D targetCenter = bounds.center();
        originX = targetCenter.x - widthMm * 0.5;
        originY = targetCenter.y - heightMm * 0.5;
    }

    void applyDpiScale(double dpiX, double dpiY) noexcept {
        if (image.isNull() || dpiX <= 1e-6 || dpiY <= 1e-6) return;
        const Point2D oldCenter = (widthMm > 1e-6 && heightMm > 1e-6)
            ? centerPoint()
            : Point2D(0.0, 0.0);
        sourceDpiX = dpiX;
        sourceDpiY = dpiY;
        widthMm = (static_cast<double>(image.width()) * 25.4) / dpiX;
        heightMm = (static_cast<double>(image.height()) * 25.4) / dpiY;
        originX = oldCenter.x - widthMm * 0.5;
        originY = oldCenter.y - heightMm * 0.5;
    }

    void fitToBounds(const BoundingBox2D& bounds, bool preserveAspect) noexcept {
        if (!bounds.isValid) return;
        const double targetW = bounds.width();
        const double targetH = bounds.height();
        if (targetW <= 1e-6 || targetH <= 1e-6) return;

        rotationDeg = 0.0;
        if (preserveAspect && !image.isNull() && image.width() > 0 && image.height() > 0) {
            const double imgAspect = static_cast<double>(image.width()) / static_cast<double>(image.height());
            const double boxAspect = targetW / targetH;
            if (imgAspect >= boxAspect) {
                widthMm = targetW;
                heightMm = targetW / imgAspect;
            } else {
                heightMm = targetH;
                widthMm = targetH * imgAspect;
            }
        } else {
            widthMm = targetW;
            heightMm = targetH;
        }
        centerInBounds(bounds);
        resetPivot();
    }

    void rotateAround(double angleDeg, const Point2D& pivot) noexcept {
        const Point2D newCenter = centerPoint().rotate(angleDeg, pivot);
        rotationDeg = std::fmod(rotationDeg + angleDeg, 360.0);
        if (rotationDeg > 180.0) rotationDeg -= 360.0;
        if (rotationDeg <= -180.0) rotationDeg += 360.0;
        originX = newCenter.x - widthMm * 0.5;
        originY = newCenter.y - heightMm * 0.5;
    }

    void mirrorAround(bool horizontal, bool vertical, const Point2D& pivot) {
        if (!horizontal && !vertical) return;
        Point2D c = centerPoint();
        if (horizontal) {
            c.x = 2.0 * pivot.x - c.x;
            pivotOffsetX = -pivotOffsetX;
        }
        if (vertical) {
            c.y = 2.0 * pivot.y - c.y;
            pivotOffsetY = -pivotOffsetY;
        }
        originX = c.x - widthMm * 0.5;
        originY = c.y - heightMm * 0.5;
        if (horizontal != vertical) {
            rotationDeg = -rotationDeg;
            if (rotationDeg <= -180.0) rotationDeg += 360.0;
            if (rotationDeg > 180.0) rotationDeg -= 360.0;
        }
        if (!image.isNull()) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
            Qt::Orientations orient;
            if (horizontal) orient |= Qt::Horizontal;
            if (vertical)   orient |= Qt::Vertical;
            if (orient) image = image.flipped(orient);
#else
            image = image.mirrored(horizontal, vertical);
#endif
        }
    }

    /**
     * @brief Returns a copy of @p src with color channels inverted while strictly
     *        preserving the alpha channel and 16-bit grayscale precision.
     */
    [[nodiscard]] static QImage invertImageColors(const QImage& src) {
        if (src.isNull()) return {};

        const QImage::Format fmt = src.format();
        if (fmt == QImage::Format_Grayscale16) {
            QImage out = src.copy();
            const int w = out.width();
            const int h = out.height();
            for (int y = 0; y < h; ++y) {
                auto* row = reinterpret_cast<quint16*>(out.scanLine(y));
                for (int x = 0; x < w; ++x) {
                    row[x] = static_cast<quint16>(65535U - row[x]);
                }
            }
            return out;
        }

        if (fmt == QImage::Format_Grayscale8) {
            QImage out = src.copy();
            const int w = out.width();
            const int h = out.height();
            for (int y = 0; y < h; ++y) {
                uchar* row = out.scanLine(y);
                for (int x = 0; x < w; ++x) {
                    row[x] = static_cast<uchar>(255U - row[x]);
                }
            }
            return out;
        }

        if (fmt == QImage::Format_RGBA64 ||
            fmt == QImage::Format_RGBA64_Premultiplied ||
            fmt == QImage::Format_RGBX64) {
            QImage out = src.convertToFormat(QImage::Format_RGBA64);
            const int w = out.width();
            const int h = out.height();
            for (int y = 0; y < h; ++y) {
                auto* row = reinterpret_cast<quint16*>(out.scanLine(y));
                for (int x = 0; x < w; ++x) {
                    const int base = x * 4;
                    row[base + 0] = static_cast<quint16>(65535U - row[base + 0]);
                    row[base + 1] = static_cast<quint16>(65535U - row[base + 1]);
                    row[base + 2] = static_cast<quint16>(65535U - row[base + 2]);
                    // Preserve row[base + 3] (16-bit alpha) unchanged
                }
            }
            return out;
        }

        if (src.hasAlphaChannel()) {
            QImage out = src.convertToFormat(QImage::Format_RGBA8888);
            const int w = out.width();
            const int h = out.height();
            for (int y = 0; y < h; ++y) {
                uchar* row = out.scanLine(y);
                for (int x = 0; x < w; ++x) {
                    const int base = x * 4;
                    row[base + 0] = static_cast<uchar>(255U - row[base + 0]);
                    row[base + 1] = static_cast<uchar>(255U - row[base + 1]);
                    row[base + 2] = static_cast<uchar>(255U - row[base + 2]);
                    // Preserve row[base + 3] (alpha) unchanged
                }
            }
            return out;
        }

        QImage out = src.convertToFormat(QImage::Format_RGB888);
        const int w = out.width();
        const int h = out.height();
        for (int y = 0; y < h; ++y) {
            uchar* row = out.scanLine(y);
            const int byteCount = w * 3;
            for (int i = 0; i < byteCount; ++i) {
                row[i] = static_cast<uchar>(255U - row[i]);
            }
        }
        return out;
    }

    /**
     * @brief Inverts this layer's bitmap colors in place while keeping alpha intact.
     * @return True if the layer contained a valid image and was inverted.
     */
    bool invertColors() {
        if (image.isNull()) return false;
        QImage inverted = invertImageColors(image);
        if (inverted.isNull()) return false;
        image = std::move(inverted);
        return true;
    }
};

} // namespace degmill::core
