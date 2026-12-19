// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cmath>
#include <cassert>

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
    std::cout << "Testing OBJ malformed inputs..." << std::endl;
    // Test 1: OBJ with non-numeric vertex index in face
    {
        std::ofstream out("/tmp/test_bad_obj.obj");
        out << "v 0 0 0\nv 1 0 0\nv 0 1 0\n";
        out << "f 1/foo/bar 2 3\n";
        out.close();

        Mesh3D mesh;
        std::string err;
        try {
            bool ok = StlFileIO::importObj("/tmp/test_bad_obj.obj", mesh, &err);
            std::cout << "OBJ non-numeric index handled gracefully: ok=" << ok << ", err=" << err << std::endl;
        } catch (const std::exception& e) {
            std::cout << "CRASH / UNCAUGHT EXCEPTION in OBJ import: " << e.what() << std::endl;
        }
    }

    // Test 2: OBJ with huge integer index (stoi overflow)
    {
        std::ofstream out("/tmp/test_bad_obj2.obj");
        out << "v 0 0 0\nv 1 0 0\nv 0 1 0\n";
        out << "f 999999999999999999999999999999 2 3\n";
        out.close();

        Mesh3D mesh;
        std::string err;
        try {
            bool ok = StlFileIO::importObj("/tmp/test_bad_obj2.obj", mesh, &err);
            std::cout << "OBJ overflow index handled gracefully: ok=" << ok << ", err=" << err << std::endl;
        } catch (const std::exception& e) {
            std::cout << "CRASH / UNCAUGHT EXCEPTION in OBJ import stoi overflow: " << e.what() << std::endl;
        }
    }

    // Test 3: Truncated binary STL
    {
        std::ofstream out("/tmp/test_trunc.stl", std::ios::binary);
        char header[80]{};
        out.write(header, 80);
        uint32_t count = 1000;
        out.write(reinterpret_cast<char*>(&count), 4);
        // Only write 1 triangle (50 bytes) instead of 1000 (50000 bytes)
        char tri[50]{};
        out.write(tri, 50);
        out.close();

        Mesh3D mesh;
        std::string err;
        try {
            bool ok = StlFileIO::importStl("/tmp/test_trunc.stl", mesh, &err);
            std::cout << "Truncated binary STL handled gracefully: ok=" << ok << ", count=" << mesh.triangleCount() << ", err=" << err << std::endl;
        } catch (const std::exception& e) {
            std::cout << "CRASH / UNCAUGHT EXCEPTION in STL import: " << e.what() << std::endl;
        }
    }

    // Test 4: NaN/Inf in sampleBilinear
    {
        HeightfieldMatrix mat(10, 10, 100.0, 100.0, 1.0f);
        float z1 = mat.sampleBilinear(std::numeric_limits<double>::quiet_NaN(), 5.0);
        float z2 = mat.sampleBilinear(5.0, std::numeric_limits<double>::infinity());
        std::cout << "sampleBilinear NaN/Inf: z1=" << z1 << ", z2=" << z2 << std::endl;
    }

    // Test 5: Sculpting with huge filter radius
    {
        HeightfieldMatrix mat(20, 20, 20.0, 20.0, 1.0f);
        SculptSession session(mat);
        SculptBrush brush;
        brush.type = BrushType::Smooth;
        brush.radius = 5.0;
        brush.filterRadius = 1000.0; // 1000mm filter on 20mm grid
        try {
            session.applyStamp(Point2D(10.0, 10.0), brush);
            std::cout << "Huge filter radius smooth stamp passed!" << std::endl;
        } catch (const std::exception& e) {
            std::cout << "Sculpt smooth stamp exception: " << e.what() << std::endl;
        }
    }

    return 0;
}
