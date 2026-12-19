// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <limits>
#include <iomanip>
#include <filesystem>
#include <chrono>
#include <cassert>
#include <cstring>
#include <random>
#include <fstream>
#include <sys/resource.h>

#include "geometry/GeometryTypes.hpp"
#include "geometry/BezierCurve.hpp"
#include "geometry/NodeEditor.hpp"
#include "geometry/TransformEngine.hpp"
#include "geometry/ClipperEngine.hpp"
#include "geometry/VectorDoctor.hpp"
#include "geometry/NestingEngine.hpp"
#include "geometry/FontEngine.hpp"
#include "geometry/BitmapTracer.hpp"
#include "geometry/CadFileIO.hpp"

using namespace degmill::core;
using namespace degmill::geometry;
namespace fs = std::filesystem;

// Memory tracking helper
long getRssMemoryKb() {
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage) == 0) {
        return usage.ru_maxrss; // In kilobytes on Linux
    }
    return 0;
}

struct TestResult {
    std::string name;
    bool passed{false};
    std::string details;
    double durationMs{0.0};
};

std::vector<TestResult> g_results;

#define RUN_TEST(fn) do { \
    auto t0 = std::chrono::high_resolution_clock::now(); \
    std::cout << "[RUNNING] " << #fn << " ... " << std::flush; \
    TestResult res; \
    res.name = #fn; \
    try { \
        fn(res); \
    } catch (const std::exception& e) { \
        res.passed = false; \
        res.details = std::string("Unhandled exception: ") + e.what(); \
    } catch (...) { \
        res.passed = false; \
        res.details = "Unhandled non-std exception"; \
    } \
    auto t1 = std::chrono::high_resolution_clock::now(); \
    res.durationMs = std::chrono::duration<double, std::milli>(t1 - t0).count(); \
    if (res.passed) { \
        std::cout << "\033[32m[PASS]\033[0m (" << std::fixed << std::setprecision(2) << res.durationMs << " ms)" << std::endl; \
    } else { \
        std::cout << "\033[31m[FAIL]\033[0m: " << res.details << " (" << std::fixed << std::setprecision(2) << res.durationMs << " ms)" << std::endl; \
    } \
    g_results.push_back(res); \
} while(0)

// Helper font finder
std::string findSystemFont() {
    std::vector<std::string> candidates = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSans.ttf"
    };
    for (const auto& p : candidates) {
        if (fs::exists(p)) return p;
    }
    return "";
}

// -------------------------------------------------------------
// 1. DEGENERATE & PATHOLOGICAL BEZIER CURVES
// -------------------------------------------------------------
void test_degenerate_beziers(TestResult& res) {
    // 1. All 4 points identical
    Point2D pZero(0.0, 0.0);
    CubicBezier bIdent(pZero, pZero, pZero, pZero);

    Point2D eval0 = bIdent.evaluate(0.5);
    if (eval0.distanceTo(pZero) > 1e-9) {
        res.details = "All-identical Bezier evaluation failed";
        return;
    }
    Point2D d0 = bIdent.derivative(0.5);
    Point2D d2_0 = bIdent.secondDerivative(0.5);
    Point2D tan0 = bIdent.tangent(0.5);
    Point2D norm0 = bIdent.normal(0.5);
    double curv0 = bIdent.curvature(0.5);

    if (std::isnan(tan0.x) || std::isnan(tan0.y) || std::isnan(norm0.x) || std::isnan(norm0.y) || std::isnan(curv0)) {
        res.details = "NaN encountered in degenerate Bezier differential properties";
        return;
    }

    auto tessIdent = bIdent.tessellate(0.01);
    if (tessIdent.empty()) {
        res.details = "Tessellation of identical-point Bezier produced empty vector";
        return;
    }

    BoundingBox2D bboxIdent = bIdent.exactBoundingBox();
    if (!bboxIdent.isValid || std::abs(bboxIdent.width()) > 1e-6 || std::abs(bboxIdent.height()) > 1e-6) {
        res.details = "Exact bounding box of identical-point Bezier is invalid";
        return;
    }

    // 2. Collinear control points (straight line degenerate cubic)
    Point2D p0(0, 0), p1(30, 30), p2(70, 70), p3(100, 100);
    CubicBezier bCollinear(p0, p1, p2, p3);
    Point2D mid = bCollinear.evaluate(0.5);
    if (std::abs(mid.x - 50.0) > 1e-6 || std::abs(mid.y - 50.0) > 1e-6) {
        res.details = "Collinear Bezier evaluation drift: mid=" + std::to_string(mid.x) + "," + std::to_string(mid.y);
        return;
    }
    double lenCollinear = bCollinear.approximateLength(64);
    if (std::abs(lenCollinear - std::hypot(100.0, 100.0)) > 1e-3) {
        res.details = "Collinear Bezier length approximate failed: " + std::to_string(lenCollinear);
        return;
    }

    // 3. Cusp loop (self-intersecting loops and sharp cusp)
    Point2D c0(0, 0), c1(100, 100), c2(0, 100), c3(100, 0);
    CubicBezier bCusp(c0, c1, c2, c3);
    auto [leftCusp, rightCusp] = bCusp.subdivide(0.5);
    Point2D cuspMid = bCusp.evaluate(0.5);
    if (leftCusp.p3.distanceTo(cuspMid) > 1e-9 || rightCusp.p0.distanceTo(cuspMid) > 1e-9) {
        res.details = "Subdivision midpoint mismatch on cusp Bezier";
        return;
    }

    // 4. Closest parameter search with extreme distances
    Point2D queryFar(1000000.0, -1000000.0);
    double tClosest = bCusp.findClosestParameter(queryFar);
    if (tClosest < 0.0 || tClosest > 1.0 || std::isnan(tClosest)) {
        res.details = "findClosestParameter returned out-of-bounds t: " + std::to_string(tClosest);
        return;
    }

    // 5. Handle alignment constraints with 0 length
    Point2D nodePt(50, 50);
    Point2D hIn = nodePt;
    Point2D hOut = nodePt;
    CubicBezier::alignSmooth(nodePt, hIn, hOut, true);
    CubicBezier::alignSymmetric(nodePt, hIn, hOut, false);
    if (std::isnan(hIn.x) || std::isnan(hIn.y) || std::isnan(hOut.x) || std::isnan(hOut.y)) {
        res.details = "Handle alignment produced NaN on zero-length handles";
        return;
    }

    res.passed = true;
    res.details = "Degenerate, collinear, cusp, and singularity Bezier math verified without NaN/Inf";
}

// -------------------------------------------------------------
// 2. ZERO-LENGTH, SINGLE-POINT & EXTREME COORDINATE SCALES
// -------------------------------------------------------------
void test_zero_and_extreme_scales(TestResult& res) {
    // 1. Empty polyline operations
    Polyline emptyPoly(false);
    BoundingBox2D bEmpty = emptyPoly.boundingBox();
    if (bEmpty.isValid) {
        res.details = "Empty polyline reported valid bounding box";
        return;
    }
    if (emptyPoly.totalLength() != 0.0 || emptyPoly.area() != 0.0) {
        res.details = "Empty polyline reported non-zero length/area";
        return;
    }
    if (emptyPoly.containsPoint({0, 0})) {
        res.details = "Empty polyline claimed to contain point";
        return;
    }

    // 2. Single-point polyline
    Polyline singlePt(true);
    singlePt.addPoint(42.0, -99.0);
    BoundingBox2D bSingle = singlePt.boundingBox();
    if (!bSingle.isValid || bSingle.width() != 0.0 || bSingle.height() != 0.0) {
        res.details = "Single-point polyline bounding box incorrect";
        return;
    }
    if (singlePt.area() != 0.0 || singlePt.totalLength() != 0.0) {
        res.details = "Single-point polyline reported non-zero length/area";
        return;
    }

    // 3. Extreme coordinate scale: Microscale (1e-6) and Macroscale (1e6)
    Polyline microRect = createRectangle({1e-6, 1e-6}, 2e-6, 3e-6);
    if (std::abs(microRect.area() - 6e-12) > 1e-18) {
        res.details = "Microscale rectangle area drift: " + std::to_string(microRect.area());
        return;
    }

    Polyline macroRect = createRectangle({1e6, 1e6}, 2e6, 3e6);
    if (std::abs(macroRect.area() - 6e12) > 1e4) {
        res.details = "Macroscale rectangle area drift: " + std::to_string(macroRect.area());
        return;
    }

    // 4. Transformations on extreme polylines
    TransformEngine::translate(microRect, 100.0, 100.0);
    TransformEngine::scale(microRect, 0.0, 0.0, {0, 0}); // Collapse to origin
    for (const auto& pt : microRect.points()) {
        if (std::abs(pt.x) > 1e-9 || std::abs(pt.y) > 1e-9) {
            res.details = "Scale by 0 did not collapse points to pivot";
            return;
        }
    }

    // 5. Mirror across degenerate line (p1 == p2)
    Polyline testPoly = createRectangle({10, 10}, 20, 20);
    TransformEngine::mirrorAcrossLine(testPoly, {5, 5}, {5, 5});
    for (const auto& pt : testPoly.points()) {
        if (std::isnan(pt.x) || std::isnan(pt.y) || std::isinf(pt.x) || std::isinf(pt.y)) {
            res.details = "Mirror across zero-length line produced NaN/Inf";
            return;
        }
    }

    // 6. Matrix3x3 singular inversion
    Matrix3x3 singularMatrix{{0, 0, 0, 0, 0, 0, 0, 0, 0}};
    Matrix3x3 inv = singularMatrix.inverse();
    // Inversion of singular matrix returns identity fallback
    Point2D pTest(15.0, 25.0);
    Point2D pTrans = inv.transformPoint(pTest);
    if (pTrans.distanceTo(pTest) > 1e-9) {
        res.details = "Singular matrix inverse did not fallback to identity";
        return;
    }

    // 7. GridArray & RadialArray boundary params
    auto gridEmpty = TransformEngine::gridArray(testPoly, 0, 5, 10, 10);
    if (!gridEmpty.empty()) {
        res.details = "gridArray with 0 rows returned non-empty vector";
        return;
    }
    auto radialEmpty = TransformEngine::radialArray(testPoly, 0, {0, 0});
    if (!radialEmpty.empty()) {
        res.details = "radialArray with 0 count returned non-empty vector";
        return;
    }

    res.passed = true;
    res.details = "Empty paths, micro/macro coordinates, singular transforms, and boundary arrays handled safely";
}

// -------------------------------------------------------------
// 3. NODE EDITOR ADVERSARIAL MUTATIONS
// -------------------------------------------------------------
void test_node_editor_adversarial(TestResult& res) {
    std::vector<Polyline> polylines;
    NodeEditor editor(polylines);

    // 1. Hit test on empty editor
    NodeSelection selEmpty = editor.hitTest({100, 100}, 5.0);
    if (selEmpty.isValid()) {
        res.details = "Hit test on empty editor returned valid selection";
        return;
    }

    // 2. Out-of-bounds selection operations
    editor.setSelection(NodeSelection{10, 5, SelectedElement::NodeVertex});
    if (editor.moveSelected({50, 50})) {
        res.details = "moveSelected succeeded with out-of-bounds selection";
        return;
    }
    if (editor.deleteSelectedNode()) {
        res.details = "deleteSelectedNode succeeded with out-of-bounds selection";
        return;
    }
    if (editor.splitPathAtSelectedNode()) {
        res.details = "splitPathAtSelectedNode succeeded with out-of-bounds selection";
        return;
    }

    // 3. Create a 1-node polyline and delete its node
    polylines.push_back(Polyline(false));
    polylines[0].addPoint(10, 10);
    editor.setSelection(NodeSelection{0, 0, SelectedElement::NodeVertex});
    if (!editor.deleteSelectedNode()) {
        res.details = "deleteSelectedNode failed to delete single node";
        return;
    }
    if (!polylines[0].empty()) {
        res.details = "Polyline was not emptied after deleting its only node";
        return;
    }

    // 4. Split closed polyline into open polyline
    Polyline square = createRectangle({0, 0}, 100, 100);
    polylines = {square};
    NodeEditor ed2(polylines);
    ed2.setSelection(NodeSelection{0, 2, SelectedElement::NodeVertex});
    if (!ed2.splitPathAtSelectedNode()) {
        res.details = "Failed to split closed square at node 2";
        return;
    }
    if (polylines[0].isClosed()) {
        res.details = "Split closed square is still marked as closed";
        return;
    }
    if (polylines[0].pointCount() != 5) {
        res.details = "Split closed square expected 5 vertices, got " + std::to_string(polylines[0].pointCount());
        return;
    }

    // 5. Join endpoints of scrambled lines
    Polyline pA(false);
    pA.addPoint(0, 0);
    pA.addPoint(50, 0);

    Polyline pB(false);
    pB.addPoint(100, 0);
    pB.addPoint(50, 0); // Reverse connection (e1 connects to e2)

    polylines = {pA, pB};
    NodeEditor ed3(polylines);
    if (!ed3.joinEndpoints(0, 1, 0.1)) {
        res.details = "Failed to join reverse endpoints (Case 2: e1 to e2)";
        return;
    }
    if (polylines.size() != 1 || polylines[0].pointCount() != 4) {
        res.details = "Joined polyline count or pointCount mismatch";
        return;
    }

    // 6. Convert span to Bezier on single-segment polyline
    Polyline line2(false);
    line2.addPoint(0, 0);
    line2.addPoint(100, 0);
    polylines = {line2};
    NodeEditor ed4(polylines);
    if (!ed4.convertSpanToBezier(0, 0)) {
        res.details = "convertSpanToBezier failed on 2-point line";
        return;
    }
    if (!polylines[0].nodeAt(0).hasHandleOut || !polylines[0].nodeAt(1).hasHandleIn) {
        res.details = "Handles were not created by convertSpanToBezier";
        return;
    }
    if (!ed4.convertSpanToLine(0, 0)) {
        res.details = "convertSpanToLine failed to revert span";
        return;
    }
    if (polylines[0].nodeAt(0).hasHandleOut || polylines[0].nodeAt(1).hasHandleIn) {
        res.details = "Handles were not removed by convertSpanToLine";
        return;
    }

    res.passed = true;
    res.details = "NodeEditor boundary conditions, invalid selection safety, split, and endpoint join verified";
}

// -------------------------------------------------------------
// 4. MALFORMED & CORRUPTED CAD FILE I/O (DXF & SVG)
// -------------------------------------------------------------
void test_corrupted_cad_io(TestResult& res) {
    fs::path tempDir = fs::temp_directory_path() / "degmill_adversarial_cad";
    fs::create_directories(tempDir);

    // 1. Non-existent files
    std::vector<VectorLayer> layers;
    if (CadFileIO::importDXF((tempDir / "nonexistent.dxf").string(), layers)) {
        res.details = "importDXF succeeded on non-existent file";
        return;
    }
    if (CadFileIO::importSVG((tempDir / "nonexistent.svg").string(), layers)) {
        res.details = "importSVG succeeded on non-existent file";
        return;
    }

    // 2. Corrupted DXF with garbage tokens, missing sections, and infinite bulge
    std::string malformedDxf = 
        "0\nSECTION\n2\nENTITIES\n"
        "0\nLINE\n8\nMyLayer\n10\nNaN\n20\n10.0\n11\n50.0\n21\nInf\n"
        "0\nCIRCLE\n8\nMyLayer\n10\n100.0\n20\n100.0\n40\n-50.0\n" // Negative radius
        "0\nLWPOLYLINE\n8\nMyLayer\n90\n4\n70\n1\n"
        "10\n0.0\n20\n0.0\n42\n1e20\n" // Extreme bulge
        "10\n100.0\n20\n0.0\n42\n-1e20\n"
        "10\n100.0\n20\n100.0\n"
        "10\n0.0\n20\n100.0\n"
        "0\nRANDOM_UNKNOWN_ENTITY\n999\nGARBAGE\n"
        "0\nENDSEC\n"; // Missing EOF

    fs::path dxfPath = tempDir / "malformed.dxf";
    {
        std::ofstream f(dxfPath);
        f << malformedDxf;
    }

    layers.clear();
    bool dxfOk = CadFileIO::importDXF(dxfPath.string(), layers);
    if (!dxfOk) {
        res.details = "importDXF crashed or rejected recoverable malformed DXF";
        return;
    }

    // 3. Corrupted SVG path strings in parseSvgPath
    std::vector<std::string> evilSvgPaths = {
        "",
        "   ",
        "M",
        "M 10",
        "M 10 20 C",
        "M 10 20 C 30 40 50",
        "M 10 20 A -10 -20 999 1 0 50 60",
        "M 10 20 Q 30",
        "M 10 20 S 40",
        "M 10 20 H V Z",
        "M 1e308 1e308 L -1e308 -1e308 Z",
        "M 0 0 c 10 10 20 20 30 30 s 10 10 20 20 q 5 5 10 10 a 5 5 0 0 1 10 10 z",
        "ZZZZZZZZMMMMMMMMLLLLLLLL",
        "M 0 0 L 10 0 L 10 10 L 0 10 Z M 50 50 L 60 50 L 60 60 L 50 60 Z"
    };

    for (const auto& pathData : evilSvgPaths) {
        auto parsed = CadFileIO::parseSvgPath(pathData);
        for (const auto& poly : parsed) {
            for (const auto& pt : poly.points()) {
                if (std::isnan(pt.x) || std::isnan(pt.y)) {
                    res.details = "parseSvgPath produced NaN on string: " + pathData;
                    return;
                }
            }
        }
    }

    // 4. SVG export and re-import roundtrip
    Polyline rect = createRectangle({10, 20}, 80, 60);
    VectorLayer vLayer;
    vLayer.name = "TestExport";
    vLayer.polylines = {rect};
    fs::path svgPath = tempDir / "export_test.svg";
    if (!CadFileIO::exportSVG(svgPath.string(), {vLayer})) {
        res.details = "exportSVG failed to write file";
        return;
    }

    std::vector<VectorLayer> importedSvgLayers;
    if (!CadFileIO::importSVG(svgPath.string(), importedSvgLayers)) {
        res.details = "importSVG failed to parse generated SVG";
        return;
    }
    if (importedSvgLayers.empty() || importedSvgLayers[0].polylines.empty()) {
        res.details = "importSVG parsed 0 polylines from valid SVG";
        return;
    }

    fs::remove_all(tempDir);
    res.passed = true;
    res.details = "Malformed DXF/SVG fuzzed, corrupted inputs safely absorbed, SVG roundtrip verified";
}

// -------------------------------------------------------------
// 5. CLIPPER2 BOOLEANS & EXTREME OFFSETS
// -------------------------------------------------------------
void test_clipper_extreme_booleans_and_offsets(TestResult& res) {
    // 1. Self-intersecting bowtie polygon
    Polyline bowtie(true);
    bowtie.addPoint(0, 0);
    bowtie.addPoint(100, 100);
    bowtie.addPoint(100, 0);
    bowtie.addPoint(0, 100);

    Polyline rect = createRectangle({25, 25}, 50, 50);

    // Boolean Union & Intersection
    auto unionRes = ClipperEngine::booleanOperation({bowtie}, {rect}, BooleanOp::Union);
    auto interRes = ClipperEngine::booleanOperation({bowtie}, {rect}, BooleanOp::Intersection);
    auto diffRes = ClipperEngine::booleanOperation({bowtie}, {rect}, BooleanOp::Difference);
    auto xorRes = ClipperEngine::booleanOperation({bowtie}, {rect}, BooleanOp::Xor);

    if (unionRes.empty() || interRes.empty()) {
        res.details = "Clipper boolean failed on self-intersecting subject";
        return;
    }

    // 2. Offsetting with extreme collapse (-10000 on 100x100 square)
    Polyline square = createRectangle({0, 0}, 100, 100);
    auto collapsed = ClipperEngine::offset({square}, -1000.0);
    if (!collapsed.empty()) {
        res.details = "Massive negative offset did not collapse polygon to empty";
        return;
    }

    // 3. Offsetting with massive positive expansion (+10000)
    auto hugeOffset = ClipperEngine::offset({square}, 10000.0, JoinType::Round);
    if (hugeOffset.empty()) {
        res.details = "Huge positive offset returned empty";
        return;
    }
    BoundingBox2D hBox = hugeOffset[0].boundingBox();
    if (hBox.width() < 20000.0) {
        res.details = "Huge positive offset width incorrect: " + std::to_string(hBox.width());
        return;
    }

    // 4. Offset both sides on open line
    Polyline openLine = createLine({0, 0}, {100, 0});
    auto stroke = ClipperEngine::offsetBothSides({openLine}, 5.0, JoinType::Square);
    if (stroke.empty() || !stroke[0].isClosed()) {
        res.details = "offsetBothSides on open line failed to create closed stroke";
        return;
    }

    // 5. Scissor slicing with tangent / non-intersecting / zero-length cut lines
    Polyline cutZero = createLine({50, 50}, {50, 50});
    auto [sL0, sR0] = ClipperEngine::slice(square, cutZero);
    if (sL0.empty() || !sR0.empty()) {
        res.details = "Slice with zero-length cut line failed to return original subject";
        return;
    }

    Polyline cutThrough = createLine({-50, 50}, {150, 50});
    auto [sLeft, sRight] = ClipperEngine::slice(square, cutThrough);
    if (sLeft.empty() || sRight.empty()) {
        res.details = "Slice through center of square failed to split into 2 halves";
        return;
    }

    res.passed = true;
    res.details = "Self-intersecting booleans, extreme negative/positive offsets, open stroke, and slicing verified";
}

// -------------------------------------------------------------
// 6. VECTOR DOCTOR DIAGNOSIS & REPAIR STRESS
// -------------------------------------------------------------
void test_vector_doctor_stress(TestResult& res) {
    // 1. Pathological polygon with 100 duplicate coincident points
    Polyline dupePoly(true);
    for (int i = 0; i < 25; ++i) {
        dupePoly.addPoint(0.0, 0.0);
    }
    for (int i = 0; i < 25; ++i) {
        dupePoly.addPoint(100.0, 0.0);
    }
    for (int i = 0; i < 25; ++i) {
        dupePoly.addPoint(100.0, 100.0);
    }
    for (int i = 0; i < 25; ++i) {
        dupePoly.addPoint(0.0, 100.0);
    }

    DiagnosticReport repDupe = VectorDoctor::diagnose(dupePoly, 0.01);
    if (!repDupe.hasIssues || repDupe.duplicateNodes.empty()) {
        res.details = "VectorDoctor failed to diagnose 100 duplicate nodes";
        return;
    }

    Polyline cleanDupe = VectorDoctor::removeDuplicates(dupePoly, 0.01);
    if (cleanDupe.pointCount() != 4) {
        res.details = "removeDuplicates expected 4 vertices, got " + std::to_string(cleanDupe.pointCount());
        return;
    }

    // 2. Self-intersecting figure-8 repair
    Polyline fig8(true);
    fig8.addPoint(0, 0);
    fig8.addPoint(100, 100);
    fig8.addPoint(100, 0);
    fig8.addPoint(0, 100);

    DiagnosticReport repFig8 = VectorDoctor::diagnose(fig8);
    if (!repFig8.hasIssues || repFig8.selfIntersections.empty()) {
        res.details = "VectorDoctor failed to detect self-intersection in figure-8";
        return;
    }

    auto resolved = VectorDoctor::resolveSelfIntersections(fig8);
    if (resolved.empty()) {
        res.details = "resolveSelfIntersections returned empty vector";
        return;
    }

    // 3. Auto-join scrambled multi-segment chain
    std::vector<Polyline> scrambled;
    // Circle split into 16 unordered segments
    const int N = 16;
    const double radius = 50.0;
    const Point2D center(100, 100);
    for (int i = 0; i < N; ++i) {
        double a1 = (2.0 * std::numbers::pi * i) / N;
        double a2 = (2.0 * std::numbers::pi * (i + 1)) / N;
        Polyline seg(false);
        if (i % 2 == 1) { // Flip orientation of every other segment
            seg.addPoint(center.x + radius * std::cos(a2), center.y + radius * std::sin(a2));
            seg.addPoint(center.x + radius * std::cos(a1), center.y + radius * std::sin(a1));
        } else {
            seg.addPoint(center.x + radius * std::cos(a1), center.y + radius * std::sin(a1));
            seg.addPoint(center.x + radius * std::cos(a2), center.y + radius * std::sin(a2));
        }
        scrambled.push_back(seg);
    }

    // Shuffle segments
    std::mt19937 g(42);
    std::shuffle(scrambled.begin(), scrambled.end(), g);

    auto joined = VectorDoctor::autoJoin(scrambled, 0.1);
    if (joined.size() != 1 || !joined[0].isClosed()) {
        res.details = "autoJoin failed to reconstruct closed loop from 16 scrambled/reversed segments; got size=" + std::to_string(joined.size());
        return;
    }

    res.passed = true;
    res.details = "Duplicate node purging, figure-8 self-intersection repair, and scrambled segment auto-join verified";
}

// -------------------------------------------------------------
// 7. NESTING ENGINE BOUNDARIES & EXTREME CONSTRAINTS
// -------------------------------------------------------------
void test_nesting_engine_extreme(TestResult& res) {
    NestSheet sheet;
    sheet.width = 500.0;
    sheet.height = 300.0;
    sheet.margin = 10.0;

    // 1. Part that is physically larger than sheet
    NestPart hugePart;
    hugePart.id = 1;
    hugePart.outline = createRectangle({0, 0}, 1000.0, 1000.0);
    hugePart.quantity = 1;

    NestResult resHuge = NestingEngine::nest({hugePart}, sheet);
    if (!resHuge.placedParts.empty() || resHuge.unplacedPartIds.empty()) {
        res.details = "Oversized part was incorrectly placed on sheet";
        return;
    }
    if (resHuge.unplacedPartIds[0] != 1) {
        res.details = "unplacedPartIds missing part ID 1";
        return;
    }

    // 2. Nesting small parts inside holes of a large part
    NestPart framePart;
    framePart.id = 10;
    framePart.outline = createRectangle({0, 0}, 200, 200);
    Polyline hole = createRectangle({30, 30}, 140, 140);
    framePart.holes.push_back(hole);
    framePart.quantity = 1;

    NestPart innerPart;
    innerPart.id = 20;
    innerPart.outline = createRectangle({0, 0}, 50, 50);
    innerPart.quantity = 2;

    NestConfig cfg;
    cfg.partClearance = 5.0;
    cfg.sheetMargin = 10.0;
    cfg.nestInHoles = true;

    NestResult resHoles = NestingEngine::nest({framePart, innerPart}, sheet, cfg);
    if (resHoles.placedParts.size() != 3) {
        res.details = "Expected 3 placed parts (frame + 2 inners), got " + std::to_string(resHoles.placedParts.size());
        return;
    }

    bool foundNested = false;
    for (const auto& pl : resHoles.placedParts) {
        if (pl.nestedInHole && pl.parentPartId == 10) {
            foundNested = true;
            break;
        }
    }
    if (!foundNested) {
        res.details = "Nest-in-hole failed to mark nested part with parentPartId";
        return;
    }

    // 3. Multi-sheet overflow
    std::vector<NestPart> parts;
    for (int i = 0; i < 20; ++i) {
        NestPart p;
        p.id = 100 + i;
        p.outline = createRectangle({0, 0}, 120, 80);
        p.quantity = 1;
        parts.push_back(p);
    }

    NestResult resMulti = NestingEngine::nest(parts, sheet, cfg);
    if (resMulti.sheetsUsed < 2) {
        res.details = "Multi-part nesting failed to allocate necessary sheets";
        return;
    }
    if (resMulti.materialUtilizationPercent <= 0.0 || resMulti.materialUtilizationPercent > 100.0) {
        res.details = "Invalid material utilization percent: " + std::to_string(resMulti.materialUtilizationPercent);
        return;
    }

    res.passed = true;
    res.details = "Oversized part rejection, nest-in-holes, multi-sheet allocation, and utilization metrics verified";
}

// -------------------------------------------------------------
// 8. FONT ENGINE ADVERSARIAL STRESS
// -------------------------------------------------------------
void test_font_engine_adversarial(TestResult& res) {
    FontEngine engine;

    // 1. Unloaded engine calls
    if (engine.isLoaded()) {
        res.details = "Fresh FontEngine reported isLoaded = true";
        return;
    }
    auto vUnloaded = engine.textToVectors("Hello World");
    if (!vUnloaded.empty()) {
        res.details = "Unloaded FontEngine returned vectors";
        return;
    }

    // 2. Load non-existent font & 0-byte memory buffer
    if (engine.loadFont("/path/to/invalid/font.ttf")) {
        res.details = "loadFont succeeded on invalid font path";
        return;
    }
    uint8_t garbageData[64] = {0x00, 0xFF, 0x12, 0x34};
    if (engine.loadFontFromMemory(garbageData, sizeof(garbageData))) {
        res.details = "loadFontFromMemory succeeded on corrupted buffer";
        return;
    }

    // 3. Load valid system font
    std::string fontPath = findSystemFont();
    if (fontPath.empty()) {
        res.details = "No system TTF font found on system for test";
        return;
    }

    if (!engine.loadFont(fontPath)) {
        res.details = "Failed to load system font: " + fontPath;
        return;
    }

    // 4. Pathological strings (empty, control chars, emojis, non-ASCII)
    std::string emptyStr = "";
    auto vEmpty = engine.textToVectors(emptyStr);
    if (!vEmpty.empty()) {
        res.details = "textToVectors on empty string returned vectors";
        return;
    }

    std::string unprintableStr = "\x01\x02\x03\t\r\n\x7F\xFF";
    auto vUnprintable = engine.textToVectors(unprintableStr);
    // Should not crash

    // 5. textAlongCurve on degenerate curve
    Polyline ptCurve(false);
    ptCurve.addPoint(50, 50); // Single point
    auto vPtCurve = engine.textAlongCurve("CAD", ptCurve);
    if (!vPtCurve.empty()) {
        res.details = "textAlongCurve on single-point curve returned vectors";
        return;
    }

    // 6. textAlongCurve on valid arc
    Polyline arcCurve = createArcCenter({100, 100}, 80.0, 0.0, std::numbers::pi);
    auto vArc = engine.textAlongCurve("DEGMILL CAD", arcCurve);
    if (vArc.empty()) {
        res.details = "textAlongCurve failed on valid arc curve";
        return;
    }

    // 7. Measure text with extreme font sizes
    TextOptions optHuge;
    optHuge.fontSize = 10000.0;
    BoundingBox2D bHuge = engine.measureText("Huge", optHuge);
    if (!bHuge.isValid || bHuge.width() < 1000.0) {
        res.details = "measureText failed for huge font size";
        return;
    }

    res.passed = true;
    res.details = "Font loading resilience, corrupted data handling, unprintable strings, and textAlongCurve verified";
}

// -------------------------------------------------------------
// 9. BITMAP TRACER PATHOLOGICAL IMAGES
// -------------------------------------------------------------
void test_bitmap_tracer_adversarial(TestResult& res) {
    // 1. Null / 0x0 inputs
    auto tNull = BitmapTracer::traceGrayscale(nullptr, 100, 100);
    if (!tNull.empty()) {
        res.details = "traceGrayscale on null pointer returned polylines";
        return;
    }
    uint8_t dummyPix = 0;
    auto tZero = BitmapTracer::traceGrayscale(&dummyPix, 0, 0);
    if (!tZero.empty()) {
        res.details = "traceGrayscale on 0x0 image returned polylines";
        return;
    }

    // 2. 1x1 image (black, white)
    uint8_t black1x1 = 0;
    auto tBlack1x1 = BitmapTracer::traceGrayscale(&black1x1, 1, 1);
    uint8_t white1x1 = 255;
    auto tWhite1x1 = BitmapTracer::traceGrayscale(&white1x1, 1, 1);

    // 3. 100x100 all-black and all-white
    std::vector<uint8_t> allBlack(100 * 100, 0);
    auto tAllBlack = BitmapTracer::traceGrayscale(allBlack.data(), 100, 100);

    std::vector<uint8_t> allWhite(100 * 100, 255);
    auto tAllWhite = BitmapTracer::traceGrayscale(allWhite.data(), 100, 100);
    if (!tAllWhite.empty()) {
        res.details = "traceGrayscale on all-white image returned polylines";
        return;
    }

    // 4. High-frequency 1x1 checkerboard noise (stress Potrace decomposition)
    const int W = 64, H = 64;
    std::vector<uint8_t> checker(W * H);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            checker[y * W + x] = ((x + y) % 2 == 0) ? 0 : 255;
        }
    }
    TraceOptions optNoise;
    optNoise.turdSize = 0; // Keep all speckles
    auto tChecker = BitmapTracer::traceGrayscale(checker.data(), W, H, optNoise);
    // Verify no crash or infinite loop

    // 5. Multi-color posterization
    std::vector<uint8_t> rgbaGrad(W * H * 4);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            int idx = (y * W + x) * 4;
            rgbaGrad[idx + 0] = static_cast<uint8_t>((x * 255) / W);
            rgbaGrad[idx + 1] = static_cast<uint8_t>((y * 255) / H);
            rgbaGrad[idx + 2] = 128;
            rgbaGrad[idx + 3] = (x < 10) ? 0 : 255; // Alpha transparency
        }
    }

    auto multiRes = BitmapTracer::traceMultiColor(rgbaGrad.data(), W, H, 4);
    if (multiRes.empty()) {
        res.details = "traceMultiColor returned empty map on gradient image";
        return;
    }

    // 6. Otsu threshold on flat image
    int otsuBlack = BitmapTracer::calculateOtsuThreshold(allBlack.data(), 100, 100);
    int otsuWhite = BitmapTracer::calculateOtsuThreshold(allWhite.data(), 100, 100);
    if (otsuBlack < 0 || otsuBlack > 255 || otsuWhite < 0 || otsuWhite > 255) {
        res.details = "Otsu threshold produced out-of-range values";
        return;
    }

    res.passed = true;
    res.details = "Null pointers, 1x1 images, all-black/white, checkerboard noise, and multi-color tracing verified";
}

// -------------------------------------------------------------
// 10. ENDURANCE, MEMORY LEAK & LIFECYCLE STRESS
// -------------------------------------------------------------
void test_endurance_and_memory_leak(TestResult& res) {
    long memStart = getRssMemoryKb();
    const int ITERATIONS = 500;

    std::string fontPath = findSystemFont();

    for (int iter = 0; iter < ITERATIONS; ++iter) {
        // 1. Primitive creation
        Polyline poly1 = createRectangle({0, 0}, 100, 50, 10.0, CornerType::Fillet);
        Polyline poly2 = createCircle({50, 25}, 20.0, 32);
        Polyline poly3 = createStar({150, 50}, 40.0, 20.0, 5);

        // 2. Node editing
        std::vector<Polyline> editList = {poly1, poly2};
        NodeEditor editor(editList);
        editor.setSelection(NodeSelection{0, 1, SelectedElement::NodeVertex});
        editor.moveSelected({105, 5});
        editor.insertNodeAlongSegment(0, 2, 0.5);

        // 3. Transformations
        TransformEngine::rotate(editList[0], 45.0, {50, 25});
        TransformEngine::scale(editList[1], 1.5, 0.8, {50, 25});

        // 4. Clipper booleans & offsets
        auto un = ClipperEngine::booleanOperation({editList[0]}, {editList[1]}, BooleanOp::Union);
        auto off = ClipperEngine::offset(un, 2.5, JoinType::Round);

        // 5. Vector Doctor
        for (const auto& p : off) {
            auto rep = VectorDoctor::diagnose(p);
            auto fixed = VectorDoctor::repair(p);
        }

        // 6. Nesting
        NestPart pA{1, poly1, {}, 1, {0.0, 90.0}, 1};
        NestPart pB{2, poly3, {}, 2, {0.0, 180.0}, 1};
        NestSheet sheet{500, 300, 10};
        auto nestRes = NestingEngine::nest({pA, pB}, sheet);

        // 7. Typography
        if (!fontPath.empty() && iter % 10 == 0) {
            FontEngine fontEng;
            fontEng.loadFont(fontPath);
            auto textVecs = fontEng.textToVectors("CAD " + std::to_string(iter));
            auto alongVecs = fontEng.textAlongCurve("CAM", poly2);
        }

        // 8. Raster vectorization
        if (iter % 10 == 0) {
            uint8_t imgData[16 * 16];
            for (int i = 0; i < 256; ++i) imgData[i] = (i + iter) % 256;
            auto traced = BitmapTracer::traceGrayscale(imgData, 16, 16);
        }
    }

    long memEnd = getRssMemoryKb();
    long memGrowth = memEnd - memStart;

    // Allow reasonable RSS growth from static buffers or heap fragmentation, but fail on true leak (> 10 MB)
    if (memGrowth > 10 * 1024) { // 10 MB
        res.details = "Excessive memory growth detected: " + std::to_string(memGrowth) + " KB over " + std::to_string(ITERATIONS) + " iterations";
        return;
    }

    res.passed = true;
    res.details = "500 complete geometry lifecycle cycles passed. Memory RSS growth: " + std::to_string(memGrowth) + " KB (no memory leak)";
}

// -------------------------------------------------------------
// MAIN TEST HARNESS RUNNER
// -------------------------------------------------------------
int main(int argc, char** argv) {
    (void)argc; (void)argv;

    std::cout << "\n======================================================================" << std::endl;
    std::cout << "  DEGMILL M2 EMPIRICAL ADVERSARIAL STRESS TEST HARNESS (CHALLENGER 1)  " << std::endl;
    std::cout << "======================================================================" << std::endl;

    RUN_TEST(test_degenerate_beziers);
    RUN_TEST(test_zero_and_extreme_scales);
    RUN_TEST(test_node_editor_adversarial);
    RUN_TEST(test_corrupted_cad_io);
    RUN_TEST(test_clipper_extreme_booleans_and_offsets);
    RUN_TEST(test_vector_doctor_stress);
    RUN_TEST(test_nesting_engine_extreme);
    RUN_TEST(test_font_engine_adversarial);
    RUN_TEST(test_bitmap_tracer_adversarial);
    RUN_TEST(test_endurance_and_memory_leak);

    std::cout << "\n======================================================================" << std::endl;
    std::cout << "  EXECUTION SUMMARY                                                   " << std::endl;
    std::cout << "======================================================================" << std::endl;

    int passedCount = 0;
    int failedCount = 0;

    for (const auto& r : g_results) {
        std::cout << std::left << std::setw(45) << r.name << " | "
                  << (r.passed ? "\033[32mPASS\033[0m" : "\033[31mFAIL\033[0m") << " | "
                  << r.details << std::endl;
        if (r.passed) passedCount++;
        else failedCount++;
    }

    std::cout << "----------------------------------------------------------------------" << std::endl;
    std::cout << "Total: " << g_results.size() << " | Passed: " << passedCount << " | Failed: " << failedCount << std::endl;
    std::cout << "======================================================================\n" << std::endl;

    return (failedCount == 0) ? 0 : 1;
}
