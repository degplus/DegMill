// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cmath>
#include <cassert>
#include <limits>

#include "relief/ReliefTypes.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "relief/RasterMask.hpp"
#include "relief/ReliefLayer.hpp"
#include "relief/ReliefCompositor.hpp"
#include "relief/ReliefStack.hpp"
#include "relief/ShapeEditor.hpp"
#include "relief/TwoRailSweep.hpp"
#include "relief/SpinTurnEngine.hpp"
#include "relief/WeaveEngine.hpp"
#include "relief/TextureGenerator.hpp"
#include "relief/SculptEngine.hpp"
#include "relief/MeshProjector.hpp"
#include "relief/StlFileIO.hpp"
#include "relief/ReliefSlicer.hpp"

using namespace degmill::core;
using namespace degmill::relief;

int main() {
    std::cout << "--- Testing ShapeEditor Edge Cases ---" << std::endl;
    {
        Polyline poly;
        // degenerate polyline with 2 points
        poly.addPoint(Point2D(0, 0));
        poly.addPoint(Point2D(10, 10));
        ShapeParameters params;
        params.profileType = ShapeProfileType::Dome;
        params.angleDeg = -10.0; // negative angle
        params.draftAngleDeg = -5.0; // negative draft
        params.limitMode = HeightLimitMode::LimitToHeight;
        params.limitHeight = -5.0;
        HeightfieldMatrix m = ShapeEditor::generateShape(poly, params, 50, 50, 100.0, 100.0);
        std::cout << "ShapeEditor negative angles: min=" << m.minZ() << ", max=" << m.maxZ() << std::endl;
    }

    std::cout << "--- Testing TwoRailSweep Collinear & Intersecting Rails ---" << std::endl;
    {
        TwoRailSweepConfig cfg;
        cfg.leftRail.addPoint(Point2D(0, 0));
        cfg.leftRail.addPoint(Point2D(100, 0));
        // Collinear right rail (exact duplicate)
        cfg.rightRail.addPoint(Point2D(0, 0));
        cfg.rightRail.addPoint(Point2D(100, 0));

        HeightfieldMatrix m = TwoRailSweep::sweep(cfg, 50, 50, 100.0, 100.0);
        std::cout << "TwoRailSweep collinear rails: min=" << m.minZ() << ", max=" << m.maxZ() << std::endl;

        // Intersecting rails (X shape)
        cfg.rightRail.clear();
        cfg.rightRail.addPoint(Point2D(0, 50));
        cfg.rightRail.addPoint(Point2D(100, -50));
        HeightfieldMatrix m2 = TwoRailSweep::sweep(cfg, 50, 50, 100.0, 100.0);
        std::cout << "TwoRailSweep X rails: min=" << m2.minZ() << ", max=" << m2.maxZ() << std::endl;
    }

    std::cout << "--- Testing SculptSession Edge Cases ---" << std::endl;
    {
        HeightfieldMatrix m(50, 50, 100.0, 100.0, 5.0f);
        SculptSession session(m);
        SculptBrush brush;
        brush.type = BrushType::Smudge;
        brush.radius = 1000.0; // Radius > matrix dimension
        brush.strength = 1.5;
        // Out of bounds stamps
        session.applyStamp(Point2D(-500.0, -500.0), brush, Point2D(100.0, 100.0));
        session.applyStamp(Point2D(500.0, 500.0), brush, Point2D(100.0, 100.0));
        // Rapid 500-step smudge stroke
        session.applyStroke(Point2D(-50.0, -50.0), Point2D(150.0, 150.0), brush);
        std::cout << "SculptSession extreme brush: min=" << m.minZ() << ", max=" << m.maxZ() << std::endl;
    }

    std::cout << "--- Testing MeshProjector Edge Cases ---" << std::endl;
    {
        HeightfieldMatrix m(50, 50, 100.0, 100.0, 0.0f);
        Mesh3D mesh;
        // Degenerate triangle (collapsed to single point)
        mesh.triangles.emplace_back(Point3D(10, 10, 5), Point3D(10, 10, 5), Point3D(10, 10, 5));
        // Degenerate collinear triangle
        mesh.triangles.emplace_back(Point3D(0, 0, 5), Point3D(10, 0, 5), Point3D(20, 0, 5));
        // Valid triangle
        mesh.triangles.emplace_back(Point3D(10, 10, 10), Point3D(40, 10, 10), Point3D(25, 40, 15));
        bool ok = MeshProjector::projectMesh(mesh, m);
        std::cout << "MeshProjector degenerate triangles: ok=" << ok << ", maxZ=" << m.maxZ() << std::endl;
    }

    std::cout << "--- Testing ReliefSlicer Edge Cases ---" << std::endl;
    {
        HeightfieldMatrix m(50, 50, 100.0, 100.0, 0.0f); // Completely flat
        auto slices = ReliefSlicer::sliceByThickness(m, 2.0, true);
        std::cout << "ReliefSlicer flat matrix slices count: " << slices.size() << std::endl;
        auto slices0 = ReliefSlicer::sliceByThickness(m, 0.0, true);
        std::cout << "ReliefSlicer slice thickness 0 count: " << slices0.size() << std::endl;
    }

    std::cout << "--- Testing Zlib / Binary Corrupted Streams ---" << std::endl;
    {
        try {
            std::vector<uint8_t> junk = {0x1f, 0x8b, 0x00, 0x00, 0xff, 0xff};
            auto mat = HeightfieldMatrix::decompressZlib(junk.data(), junk.size(), 10, 10, 100, 100);
            std::cout << "Zlib junk unexpectedly succeeded!" << std::endl;
        } catch (const std::exception& e) {
            std::cout << "Zlib junk correctly threw exception: " << e.what() << std::endl;
        }
    }

    return 0;
}
