// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include "core/Types.hpp"
#include "cam/Toolpath.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "relief/ReliefLayer.hpp"
#include "db/ToolDatabase.hpp"
#include "postp/PostProcessor.hpp"

#include <vector>
#include <string>
#include <optional>
#include <functional>
#include <cstdint>
#include <memory>
#include <algorithm>

namespace degmill::cam {

struct SimDirtyRect {
    int  xMin{0};
    int  yMin{0};
    int  xMax{-1};
    int  yMax{-1};
    bool valid{false};

    void expand(int gx0, int gy0, int gx1, int gy1) noexcept {
        if (gx0 > gx1 || gy0 > gy1) return;
        if (!valid) {
            xMin = gx0;
            yMin = gy0;
            xMax = gx1;
            yMax = gy1;
            valid = true;
        } else {
            xMin = std::min(xMin, gx0);
            yMin = std::min(yMin, gy0);
            xMax = std::max(xMax, gx1);
            yMax = std::max(yMax, gy1);
        }
    }

    void expand(const SimDirtyRect& other) noexcept {
        if (other.valid) {
            expand(other.xMin, other.yMin, other.xMax, other.yMax);
        }
    }

    void reset() noexcept {
        xMin = 0;
        yMin = 0;
        xMax = -1;
        yMax = -1;
        valid = false;
    }
};

struct SimMotionSegment {
    postp::ToolpathPoint p0;
    postp::ToolpathPoint p1;
    db::ToolDefinition   tool;
    int                  toolId{0};
};

/**
 * @brief High-performance 3D Volumetric Machining Simulator block (Dexel simulation engine).
 *
 * Utilizes a discrete Z-Dexel Heightfield Matrix to simulate material removal with analytical
 * continuous swept volume across End Mill, Ball Nose, V-Bit, Engraving, and Bull Nose tools.
 * Tracks tool assignment per cell for multi-color post-simulation inspection, and supports
 * 2D connected-component island flood fill (Delete Waste Material).
 */
class SimulationBlock {
public:
    enum class ColorMode {
        MaterialShaded = 0,
        ToolColor = 1,
        DepthRamp = 2
    };

    SimulationBlock() = default;
    SimulationBlock(
        const core::StockMaterial& stock,
        double zTop,
        double zBottom,
        double resolutionMm,
        std::optional<core::BoundingBox2D> bounds = std::nullopt
    ) {
        initialize(stock, resolutionMm, zTop, zBottom, bounds);
    }
    ~SimulationBlock() = default;

    // Non-copyable for large memory buffers, but movable
    SimulationBlock(const SimulationBlock&) = default;
    SimulationBlock& operator=(const SimulationBlock&) = default;
    SimulationBlock(SimulationBlock&&) noexcept = default;
    SimulationBlock& operator=(SimulationBlock&&) noexcept = default;

    /**
     * @brief Initializes the virgin workpiece stock block for simulation.
     * @param stock Workpiece stock material settings.
     * @param resolutionMm Spatial step size per cell in mm (e.g. 0.25 for Fast, 0.12 for Standard).
     * @param zTop Top surface of the block in mm.
     * @param zBottom Bottom surface / bed level of the block in mm.
     * @param bounds Optional 2D bounding box (if simulating only inside selected vector).
     * @return True if initialized successfully with valid dimensions.
     */
    bool initialize(
        const core::StockMaterial& stock,
        double resolutionMm,
        double zTop = 0.0,
        double zBottom = -15.0,
        std::optional<core::BoundingBox2D> bounds = std::nullopt
    );

    /**
     * @brief Resets the current block back to virgin stock at zTop and clears tool tracking.
     */
    void reset();

    /**
     * @brief Clears all internal matrix and tool data, invalidating the simulation block.
     */
    void clear();

    // Query state & dimensions
    [[nodiscard]] bool isValid() const noexcept { return m_isValid && !m_matrix.empty(); }
    [[nodiscard]] int width() const noexcept { return m_matrix.width(); }
    [[nodiscard]] int height() const noexcept { return m_matrix.height(); }
    [[nodiscard]] double physicalWidth() const noexcept { return m_matrix.physicalWidth(); }
    [[nodiscard]] double physicalHeight() const noexcept { return m_matrix.physicalHeight(); }
    [[nodiscard]] double resolution() const noexcept { return m_resolutionMm; }
    [[nodiscard]] double zTop() const noexcept { return m_zTop; }
    [[nodiscard]] double zBottom() const noexcept { return m_zBottom; }
    [[nodiscard]] double originX() const noexcept { return m_originX; }
    [[nodiscard]] double originY() const noexcept { return m_originY; }

    [[nodiscard]] const relief::HeightfieldMatrix& matrix() const noexcept { return m_matrix; }
    [[nodiscard]] relief::HeightfieldMatrix& matrix() noexcept { return m_matrix; }
    [[nodiscard]] const std::vector<uint16_t>& toolColorMap() const noexcept { return m_toolColorMap; }
    [[nodiscard]] const core::StockMaterial& stock() const noexcept { return m_stock; }

    [[nodiscard]] SimDirtyRect dirtyRect() const noexcept { return m_dirtyRect; }
    void clearDirtyRect() const noexcept { m_dirtyRect.reset(); }
    SimDirtyRect consumeDirtyRect() const noexcept {
        const SimDirtyRect r = m_dirtyRect;
        m_dirtyRect.reset();
        return r;
    }

    // Coordinate transformations
    [[nodiscard]] core::Point2D gridToWorld(int gx, int gy) const noexcept;
    [[nodiscard]] std::pair<int, int> worldToGrid(double wx, double wy) const noexcept;

    /**
     * @brief Discretizes a toolpath (expanding arcs into 10-degree chords) into linear cut segments.
     */
    static void appendToolpathSegments(const Toolpath& toolpath, std::vector<SimMotionSegment>& outSegments);

    /**
     * @brief Cuts material along a linear motion segment from p0 to p1 using swept volume.
     * @param p0 Start point of the cut motion.
     * @param p1 End point of the cut motion.
     * @param tool Cutting tool definition and geometry.
     * @param toolId Tool ID assigned to modified cells for tool-color rendering.
     */
    void applyCutSegment(
        const postp::ToolpathPoint& p0,
        const postp::ToolpathPoint& p1,
        const db::ToolDefinition& tool,
        int toolId = 0
    );

    /**
     * @brief Simulates a batch of linear motion segments in parallel horizontal strips (OpenMP).
     */
    void applySegmentsBatch(
        const SimMotionSegment* segments,
        size_t count,
        std::function<void(int current, int total)> progress = nullptr,
        std::function<bool()> cancellationCheck = nullptr
    );

    /**
     * @brief Simulates an entire toolpath trajectory over the stock block.
     * @param toolpath Toolpath to carve into the stock.
     * @param progress Optional progress callback receiving (currentStep, totalSteps).
     */
    void applyToolpath(
        const Toolpath& toolpath,
        std::function<void(int current, int total)> progress = nullptr,
        std::function<bool()> cancellationCheck = nullptr
    );

    /**
     * @brief Deletes detached cutoff waste material (Island Flood-Fill / "Orange Bucket" tool).
     *
     * Performs a 2D connected-component flood fill from the clicked world coordinate.
     * If the clicked region is bounded by through-cut channels (Z <= zBottom + tolerance),
     * all connected material in that detached island is erased down to zBottom.
     *
     * @param clickX World X coordinate where user clicked.
     * @param clickY World Y coordinate where user clicked.
     * @param tolerance Threshold above zBottom considered cut-through.
     * @return True if a waste island was detected and erased, false otherwise.
     */
    bool deleteWasteMaterial(double clickX, double clickY, double tolerance = 0.1);

    /**
     * @brief Converts the current simulated block into a new 3D Relief Layer (Canonical CAD/CAM layout).
     * @param layerName Name for the new relief layer.
     * @return ReliefLayer containing the simulated heightfield.
     */
    [[nodiscard]] relief::ReliefLayer toReliefLayer(const std::string& layerName = "Simulated Relief") const;

private:
    relief::HeightfieldMatrix m_matrix;
    std::vector<uint16_t>     m_toolColorMap;
    core::StockMaterial       m_stock;
    mutable SimDirtyRect      m_dirtyRect;
    double                    m_resolutionMm{0.25};
    double                    m_zTop{0.0};
    double                    m_zBottom{-15.0};
    double                    m_originX{0.0};
    double                    m_originY{0.0};
    bool                      m_isValid{false};
};

} // namespace degmill::cam
