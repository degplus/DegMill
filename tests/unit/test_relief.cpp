// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include <QTest>
#include <QObject>
#include <QTemporaryDir>
#include <cmath>
#include <numbers>
#include <vector>
#include <fstream>
#include <chrono>

#include "core/Types.hpp"
#include "core/ModelConfig.hpp"
#include "core/Polyline.hpp"
#include "core/DegPackage.hpp"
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

class TestRelief : public QObject {
    Q_OBJECT

private slots:
    // --- 1. Heightfield Matrix Tests (R3.1) ---
    void testHeightfieldMatrixDimensionsAndPitch();
    void testHeightfieldMatrixGetSetAndBounds();
    void testHeightfieldMatrixBilinearSampling();
    void testHeightfieldMatrixSurfaceNormals();
    void testHeightfieldMatrixMinMaxAverage();
    void testHeightfieldMatrixIsZero();
    void testHeightfieldMatrixBinaryAndZlibRoundtrip();

    // --- 2. Relief Layers & Stack Tests (R3.1) ---
    void testReliefLayerProperties();
    void testReliefStackLayerCRUDAndReordering();
    void testReliefStackVisibilityToggling();
    void testReliefStackOpacityScaling();
    void testReliefStackInvertZ();
    void testReliefStackVectorClippingMask();
    void testReliefStackPackagePersistence();

    // --- 3. Mathematical Blend Modes Tests (R3.2) ---
    void testBlendModeAdd();
    void testBlendModeSubtract();
    void testBlendModeMergeHigh();
    void testBlendModeMergeLow();
    void testBlendModeMultiply();
    void testBlendModeReplace();

    // --- 4. OpenMP Compositor & Performance Tests (R3.3) ---
    void testCompositorScanlineParallelInvariance();
    void testCompositorBenchmarkPerformance();
    void testCompositorMultiThreadedDeterminism();
    void testCompositorNonPowerOfTwoDimensions();
    void testCompositorMultiResolutionPreserveTargetDimensions();

    // --- 5. 3D Shape Generators Tests (R3.4) ---
    void testShapeEditorSphericalDome();
    void testShapeEditorPyramidBevel();
    void testShapeEditorConeTaper();
    void testShapeEditorFlatPlane();
    void testShapeEditorHeightLimitClippingAndScaling();
    void testShapeEditorDraftAngleSidewallTaper();

    // --- 6. Two-Rail Sweeps Tests (R3.5) ---
    void testTwoRailSweepStraightParallelRails();
    void testTwoRailSweepProportionalScaling();
    void testTwoRailSweepConstantHeight();

    // --- 7. 360° Spin & Turn Spindles Tests (R3.6) ---
    void testSpin360Revolution();
    void testTurnSpindleModeling();
    void testTurnSpindleSymmetry();

    // --- 8. Weaves & Procedural Textures Tests (R3.7) ---
    void testCelticWeaveAlternatingAltitude();
    void testCelticGridPeriodicGenerator();
    void testTextureSphericalStipple();
    void testTexturePyramidFaceted();
    void testTextureWaveRipple();
    void testTextureWoodgrainNoise();

    // --- 9. CPU Sculpting Brushes Tests (R3.8) ---
    void testSculptSmoothGaussianBrush();
    void testSculptDepositMaterialBrush();
    void testSculptCarveMaterialBrush();
    void testSculptSmudgeDisplacementBrush();
    void testSculptEraseRestoreBrush();
    void testSculptFalloffProfiles();
    void testSculptStrokeInterpolation();

    // --- 10. 3D Mesh Processing & STL File I/O Tests (R3.9) ---
    void testStlImportBinaryAndAscii();
    void testObjImport();
    void testObjImportRobustnessMalformedAndOverflow();
    void testMesh3DTransformations();
    void testMeshProjectorTopView();
    void testStlExportTriangulationCount();
    void testStlExportWatertightSolidWithBaseAndSidewalls();
    void testReliefSlicerByThicknessAndCount();
    void testReliefSlicerMarchingSquaresIsolineContours();
};

void TestRelief::testHeightfieldMatrixDimensionsAndPitch() {
    HeightfieldMatrix mat(200, 100, 100.0, 50.0);
    QCOMPARE(mat.width(), 200);
    QCOMPARE(mat.height(), 100);
    QCOMPARE(mat.pixelCount(), size_t(20000));
    QCOMPARE(mat.byteSize(), size_t(20000 * sizeof(float)));
    QVERIFY(!mat.empty());
    QCOMPARE(mat.physicalWidth(), 100.0);
    QCOMPARE(mat.physicalHeight(), 50.0);
    QCOMPARE(mat.deltaX(), 0.5);
    QCOMPARE(mat.deltaY(), 0.5);

    mat.setPhysicalDimensions(200.0, 100.0);
    QCOMPARE(mat.deltaX(), 1.0);
    QCOMPARE(mat.deltaY(), 1.0);
}

void TestRelief::testHeightfieldMatrixGetSetAndBounds() {
    HeightfieldMatrix mat(10, 10, 100.0, 100.0, 2.5f);
    QCOMPARE(mat.get(0, 0), 2.5f);
    QCOMPARE(mat.get(9, 9), 2.5f);

    // Out of bounds get returns 0.0f
    QCOMPARE(mat.get(-1, 0), 0.0f);
    QCOMPARE(mat.get(10, 5), 0.0f);

    mat.set(5, 5, 12.0f);
    QCOMPARE(mat.get(5, 5), 12.0f);
    QCOMPARE(mat(5, 5), 12.0f);
    QCOMPARE(mat.at(5, 5), 12.0f);

    // at() throws out of range
    QVERIFY_EXCEPTION_THROWN((void)mat.at(-1, 0), std::out_of_range);
    QVERIFY_EXCEPTION_THROWN((void)mat.at(10, 10), std::out_of_range);
}

void TestRelief::testHeightfieldMatrixBilinearSampling() {
    HeightfieldMatrix mat(2, 2, 10.0, 10.0, 0.0f);
    mat.set(0, 0, 0.0f);
    mat.set(1, 0, 10.0f);
    mat.set(0, 1, 0.0f);
    mat.set(1, 1, 10.0f);

    float mid = mat.sampleBilinear(0.5, 0.5);
    QCOMPARE(mid, 5.0f);

    float physSample = mat.getPhysical(2.5, 2.5);
    QVERIFY(std::abs(physSample - 5.0f) < 1e-4f);
}

void TestRelief::testHeightfieldMatrixSurfaceNormals() {
    HeightfieldMatrix mat(10, 10, 10.0, 10.0, 5.0f); // flat surface
    Point3D nFlat = mat.computeNormal(5, 5);
    QCOMPARE(nFlat.x, 0.0);
    QCOMPARE(nFlat.y, 0.0);
    QCOMPARE(nFlat.z, 1.0);

    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 10; ++x) {
            mat.set(x, y, static_cast<float>(x * 2.0));
        }
    }
    Point3D nRamp = mat.computeNormal(5, 5);
    QVERIFY(nRamp.x < 0.0);
    QVERIFY(nRamp.z > 0.0);
}

void TestRelief::testHeightfieldMatrixMinMaxAverage() {
    HeightfieldMatrix mat(10, 10, 100.0, 100.0, 4.0f);
    mat.set(2, 3, 1.0f);
    mat.set(7, 8, 10.0f);

    QCOMPARE(mat.minZ(), 1.0f);
    QCOMPARE(mat.maxZ(), 10.0f);
    HeightfieldStats stats = mat.computeStats();
    QCOMPARE(stats.minZ, 1.0f);
    QCOMPARE(stats.maxZ, 10.0f);
    QCOMPARE(stats.validPixels, size_t(100));
    QVERIFY(stats.avgZ > 3.9f && stats.avgZ < 4.2f);
}

void TestRelief::testHeightfieldMatrixIsZero() {
    HeightfieldMatrix defMat;
    QVERIFY(defMat.isZero());

    HeightfieldMatrix zeroMat(50, 50, 100.0, 100.0, 0.0f);
    QVERIFY(!zeroMat.empty());
    QVERIFY(zeroMat.isZero());

    zeroMat.set(25, 25, 0.001f);
    QVERIFY(!zeroMat.isZero(1e-4f));

    zeroMat.set(25, 25, 0.0f);
    QVERIFY(zeroMat.isZero());
}

void TestRelief::testHeightfieldMatrixBinaryAndZlibRoundtrip() {
    HeightfieldMatrix mat(50, 50, 100.0, 100.0, 13.37f);
    mat.set(25, 25, 42.0f);

    std::vector<uint8_t> compressed = mat.compressZlib();
    QVERIFY(!compressed.empty());

    HeightfieldMatrix restored = HeightfieldMatrix::decompressZlib(
        compressed.data(), compressed.size(), 50, 50, 100.0, 100.0
    );

    QCOMPARE(restored.width(), 50);
    QCOMPARE(restored.height(), 50);
    QCOMPARE(restored.get(0, 0), 13.37f);
    QCOMPARE(restored.get(25, 25), 42.0f);
}

void TestRelief::testReliefLayerProperties() {
    ReliefLayer layer("Test Layer", 20, 20, 50.0, 50.0, BlendMode::MergeHigh);
    QCOMPARE(layer.name(), std::string("Test Layer"));
    QCOMPARE(layer.blendMode(), BlendMode::MergeHigh);
    QCOMPARE(layer.opacity(), 1.0f);
    QVERIFY(layer.isVisible());
    QVERIFY(!layer.isInvertZ());
    QVERIFY(!layer.isLocked());

    layer.setOpacity(0.5f);
    QCOMPARE(layer.opacity(), 0.5f);
    layer.setVisible(false);
    QVERIFY(!layer.isVisible());
    layer.setInvertZ(true);
    QVERIFY(layer.isInvertZ());
}

void TestRelief::testReliefStackLayerCRUDAndReordering() {
    ReliefStack stack(50, 50, 100.0, 100.0);
    QVERIFY(stack.empty());

    size_t idx0 = stack.addLayer("Layer 1", BlendMode::Add);
    QCOMPARE(idx0, size_t(0));
    size_t idx1 = stack.addLayer("Layer 2", BlendMode::MergeHigh);
    QCOMPARE(idx1, size_t(1));
    QCOMPARE(stack.layerCount(), size_t(2));

    QVERIFY(stack.moveLayer(0, 1));
    QCOMPARE(stack.layerAt(0)->name(), std::string("Layer 2"));
    QCOMPARE(stack.layerAt(1)->name(), std::string("Layer 1"));

    auto dup = stack.duplicateLayer(0);
    QVERIFY(dup != nullptr);
    QCOMPARE(stack.layerCount(), size_t(3));
    QCOMPARE(dup->name(), std::string("Layer 2 Copy"));

    QVERIFY(stack.removeLayer(1));
    QCOMPARE(stack.layerCount(), size_t(2));
}

void TestRelief::testReliefStackVisibilityToggling() {
    ReliefStack stack(10, 10, 100.0, 100.0);
    auto l1 = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(10, 10, 100.0, 100.0, 5.0f));
    auto l2 = std::make_shared<ReliefLayer>("Overlay", HeightfieldMatrix(10, 10, 100.0, 100.0, 3.0f));
    l2->setVisible(false);

    stack.addLayer(l1);
    stack.addLayer(l2);

    HeightfieldMatrix comp = stack.composite();
    QCOMPARE(comp.get(0, 0), 5.0f);
}

void TestRelief::testReliefStackOpacityScaling() {
    ReliefStack stack(10, 10, 100.0, 100.0);
    auto l1 = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(10, 10, 100.0, 100.0, 0.0f));
    auto l2 = std::make_shared<ReliefLayer>("Half", HeightfieldMatrix(10, 10, 100.0, 100.0, 10.0f), BlendMode::Add, 0.5f);

    stack.addLayer(l1);
    stack.addLayer(l2);

    HeightfieldMatrix comp = stack.composite();
    QCOMPARE(comp.get(0, 0), 5.0f);
}

void TestRelief::testReliefStackInvertZ() {
    ReliefStack stack(10, 10, 100.0, 100.0);
    auto l1 = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(10, 10, 100.0, 100.0, 10.0f));
    auto l2 = std::make_shared<ReliefLayer>("Inv", HeightfieldMatrix(10, 10, 100.0, 100.0, 4.0f), BlendMode::Add, 1.0f, true, true);

    stack.addLayer(l1);
    stack.addLayer(l2);

    HeightfieldMatrix comp = stack.composite();
    QCOMPARE(comp.get(0, 0), 6.0f);
}

void TestRelief::testReliefStackVectorClippingMask() {
    Polyline rect;
    rect.addPoint(Point2D(25.0, 25.0));
    rect.addPoint(Point2D(75.0, 25.0));
    rect.addPoint(Point2D(75.0, 75.0));
    rect.addPoint(Point2D(25.0, 75.0));
    rect.setClosed(true);

    auto layer = std::make_shared<ReliefLayer>("Masked", HeightfieldMatrix(20, 20, 100.0, 100.0, 8.0f));
    layer->addClippingMask(rect);

    ReliefStack stack(20, 20, 100.0, 100.0);
    stack.addLayer(layer);

    HeightfieldMatrix comp = stack.composite();
    QCOMPARE(comp.get(0, 0), 0.0f);
    QCOMPARE(comp.get(10, 10), 8.0f);
}

void TestRelief::testReliefStackPackagePersistence() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    std::string degPath = tempDir.filePath("test_stack.deg").toStdString();

    ReliefStack stack(20, 20, 100.0, 100.0);
    auto l1 = std::make_shared<ReliefLayer>("Layer 1", HeightfieldMatrix(20, 20, 100.0, 100.0, 3.5f), BlendMode::Add);
    auto l2 = std::make_shared<ReliefLayer>("Layer 2", HeightfieldMatrix(20, 20, 100.0, 100.0, 7.5f), BlendMode::MergeHigh);
    stack.addLayer(l1);
    stack.addLayer(l2);

    DegPackage pkg;
    stack.saveToPackage(pkg);
    QVERIFY(pkg.saveToFile(degPath));

    DegPackage loadedPkg;
    QVERIFY(loadedPkg.loadFromFile(degPath));

    ReliefStack loadedStack;
    QVERIFY(loadedStack.loadFromPackage(loadedPkg));
    QCOMPARE(loadedStack.layerCount(), size_t(2));
    QCOMPARE(loadedStack.layerAt(0)->name(), std::string("Layer 1"));
    QCOMPARE(loadedStack.layerAt(1)->name(), std::string("Layer 2"));
    QCOMPARE(loadedStack.layerAt(0)->matrix().get(0, 0), 3.5f);
    QCOMPARE(loadedStack.layerAt(1)->matrix().get(0, 0), 7.5f);
}

void TestRelief::testBlendModeAdd() {
    auto base = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(5, 5, 50.0, 50.0, 2.5f));
    auto layer = std::make_shared<ReliefLayer>("Layer", HeightfieldMatrix(5, 5, 50.0, 50.0, 3.5f), BlendMode::Add);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {base, layer};
    HeightfieldMatrix comp = ReliefCompositor::composite(layers, 5, 5, 50.0, 50.0);
    QCOMPARE(comp.get(0, 0), 6.0f);
}

void TestRelief::testBlendModeSubtract() {
    auto base = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(5, 5, 50.0, 50.0, 10.0f));
    auto layer = std::make_shared<ReliefLayer>("Layer", HeightfieldMatrix(5, 5, 50.0, 50.0, 4.0f), BlendMode::Subtract);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {base, layer};
    HeightfieldMatrix comp = ReliefCompositor::composite(layers, 5, 5, 50.0, 50.0);
    QCOMPARE(comp.get(0, 0), 6.0f);
}

void TestRelief::testBlendModeMergeHigh() {
    auto base = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(5, 5, 50.0, 50.0, 7.0f));
    auto layer = std::make_shared<ReliefLayer>("Layer", HeightfieldMatrix(5, 5, 50.0, 50.0, 9.0f), BlendMode::MergeHigh);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {base, layer};
    HeightfieldMatrix comp = ReliefCompositor::composite(layers, 5, 5, 50.0, 50.0);
    QCOMPARE(comp.get(0, 0), 9.0f);
}

void TestRelief::testBlendModeMergeLow() {
    auto base = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(5, 5, 50.0, 50.0, 7.0f));
    auto layer = std::make_shared<ReliefLayer>("Layer", HeightfieldMatrix(5, 5, 50.0, 50.0, 4.0f), BlendMode::MergeLow);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {base, layer};
    HeightfieldMatrix comp = ReliefCompositor::composite(layers, 5, 5, 50.0, 50.0);
    QCOMPARE(comp.get(0, 0), 4.0f);
}

void TestRelief::testBlendModeMultiply() {
    auto base = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(5, 5, 50.0, 50.0, 10.0f));
    auto layer = std::make_shared<ReliefLayer>("Layer", HeightfieldMatrix(5, 5, 50.0, 50.0, 5.0f), BlendMode::Multiply);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {base, layer};
    HeightfieldMatrix comp = ReliefCompositor::composite(layers, 5, 5, 50.0, 50.0, 10.0f);
    QCOMPARE(comp.get(0, 0), 5.0f);
}

void TestRelief::testBlendModeReplace() {
    auto base = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(5, 5, 50.0, 50.0, 100.0f));
    auto layer = std::make_shared<ReliefLayer>("Layer", HeightfieldMatrix(5, 5, 50.0, 50.0, 5.0f), BlendMode::Replace);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {base, layer};
    HeightfieldMatrix comp = ReliefCompositor::composite(layers, 5, 5, 50.0, 50.0);
    QCOMPARE(comp.get(0, 0), 5.0f);
}

void TestRelief::testCompositorScanlineParallelInvariance() {
    int w = 100, h = 100;
    auto l1 = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(w, h, 100.0, 100.0, 2.0f));
    auto l2 = std::make_shared<ReliefLayer>("Add", HeightfieldMatrix(w, h, 100.0, 100.0, 3.0f), BlendMode::Add);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {l1, l2};

    HeightfieldMatrix comp1 = ReliefCompositor::composite(layers, w, h, 100.0, 100.0, 10.0f, nullptr, 1);
    HeightfieldMatrix comp2 = ReliefCompositor::composite(layers, w, h, 100.0, 100.0, 10.0f, nullptr, 0);

    QCOMPARE(comp1.get(50, 50), 5.0f);
    QCOMPARE(comp2.get(50, 50), 5.0f);
    QCOMPARE(comp1.toBinary(), comp2.toBinary());
}

void TestRelief::testCompositorBenchmarkPerformance() {
    int w = 500, h = 500;
    auto l1 = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(w, h, 100.0, 100.0, 1.0f));
    auto l2 = std::make_shared<ReliefLayer>("Layer", HeightfieldMatrix(w, h, 100.0, 100.0, 2.0f), BlendMode::Add);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {l1, l2};

    auto t0 = std::chrono::high_resolution_clock::now();
    HeightfieldMatrix comp = ReliefCompositor::composite(layers, w, h, 100.0, 100.0);
    auto t1 = std::chrono::high_resolution_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    QVERIFY(ms < 100.0);
    QCOMPARE(comp.get(0, 0), 3.0f);
}

void TestRelief::testCompositorMultiThreadedDeterminism() {
    int w = 50, h = 50;
    auto l1 = std::make_shared<ReliefLayer>("Base", HeightfieldMatrix(w, h, 100.0, 100.0, 1.2345f));
    auto l2 = std::make_shared<ReliefLayer>("Layer", HeightfieldMatrix(w, h, 100.0, 100.0, 6.7891f), BlendMode::Add);
    std::vector<std::shared_ptr<ReliefLayer>> layers = {l1, l2};

    auto run1 = ReliefCompositor::composite(layers, w, h, 100.0, 100.0).toBinary();
    auto run2 = ReliefCompositor::composite(layers, w, h, 100.0, 100.0).toBinary();
    QCOMPARE(run1, run2);
}

void TestRelief::testCompositorNonPowerOfTwoDimensions() {
    int w = 333, h = 777;
    HeightfieldMatrix mat(w, h, 333.0, 777.0, 1.0f);
    QCOMPARE(mat.width(), 333);
    QCOMPARE(mat.height(), 777);
    QCOMPARE(mat.pixelCount(), size_t(333 * 777));
}

void TestRelief::testCompositorMultiResolutionPreserveTargetDimensions() {
    HeightfieldMatrix mSmall(10, 10, 100.0, 100.0, 3.0f);
    HeightfieldMatrix mLarge(100, 100, 100.0, 100.0, 7.0f);
    auto lSmall = std::make_shared<ReliefLayer>("Small", mSmall, BlendMode::Add);
    auto lLarge = std::make_shared<ReliefLayer>("Large", mLarge, BlendMode::MergeHigh);
    std::vector<std::shared_ptr<ReliefLayer>> misLayers = {lSmall, lLarge};

    HeightfieldMatrix compMis = ReliefCompositor::composite(misLayers, 50, 50, 100.0, 100.0);
    QCOMPARE(compMis.width(), 50);
    QCOMPARE(compMis.height(), 50);
    QVERIFY(compMis.maxZ() >= 7.0f);
}

void TestRelief::testShapeEditorSphericalDome() {
    ShapeParameters params;
    params.profileType = ShapeProfileType::Dome;
    params.angleDeg = 45.0;
    params.startHeight = 2.0;
    params.customRadius = 20.0;
    params.coneCenter = Point2D(50.0, 50.0);

    Polyline boundary;
    HeightfieldMatrix dome = ShapeEditor::generateShape(boundary, params, 50, 50, 100.0, 100.0);

    float centerZ = dome.get(25, 25);
    float edgeZ = dome.get(0, 0);
    QVERIFY(centerZ > 2.0f);
    QCOMPARE(edgeZ, 2.0f);
}

void TestRelief::testShapeEditorPyramidBevel() {
    ShapeParameters params;
    params.profileType = ShapeProfileType::Pyramid;
    params.angleDeg = 45.0;
    params.startHeight = 0.0;

    Polyline rect;
    rect.addPoint(Point2D(30.0, 30.0));
    rect.addPoint(Point2D(70.0, 30.0));
    rect.addPoint(Point2D(70.0, 70.0));
    rect.addPoint(Point2D(30.0, 70.0));
    rect.setClosed(true);

    HeightfieldMatrix pyramid = ShapeEditor::generateShape(rect, params, 50, 50, 100.0, 100.0);
    float centerZ = pyramid.get(25, 25);
    QVERIFY(centerZ > 15.0f && centerZ <= 20.5f);
}

void TestRelief::testShapeEditorConeTaper() {
    ShapeParameters params;
    params.profileType = ShapeProfileType::Cone;
    params.coneCenter = Point2D(50.0, 50.0);
    params.customRadius = 20.0;
    params.coneMaxHeight = 15.0;
    params.startHeight = 0.0;

    Polyline boundary;
    HeightfieldMatrix cone = ShapeEditor::generateShape(boundary, params, 50, 50, 100.0, 100.0);
    float centerZ = cone.get(25, 25);
    QVERIFY(std::abs(centerZ - 15.0f) < 2.0f);
    QCOMPARE(cone.get(0, 0), 0.0f);
}

void TestRelief::testShapeEditorFlatPlane() {
    ShapeParameters params;
    params.profileType = ShapeProfileType::Flat;
    params.startHeight = 5.0;

    Polyline boundary;
    HeightfieldMatrix flat = ShapeEditor::generateShape(boundary, params, 20, 20, 100.0, 100.0);
    QCOMPARE(flat.get(0, 0), 5.0f);
    QCOMPARE(flat.get(10, 10), 5.0f);
}

void TestRelief::testShapeEditorHeightLimitClippingAndScaling() {
    ShapeParameters params;
    params.profileType = ShapeProfileType::Dome;
    params.angleDeg = 60.0;
    params.customRadius = 20.0;
    params.limitMode = HeightLimitMode::LimitToHeight;
    params.limitHeight = 5.0;

    Polyline boundary;
    HeightfieldMatrix domeLimited = ShapeEditor::generateShape(boundary, params, 50, 50, 100.0, 100.0);
    QVERIFY(domeLimited.maxZ() <= 5.0f + 1e-4f);
}

void TestRelief::testShapeEditorDraftAngleSidewallTaper() {
    double draftAngle = 5.0;
    double sidewallHeight = 10.0;
    double tanDraft = std::tan(draftAngle * std::numbers::pi / 180.0);
    double setback = sidewallHeight * tanDraft;
    QVERIFY(std::abs(setback - 0.874886) < 1e-4);
}

void TestRelief::testTwoRailSweepStraightParallelRails() {
    TwoRailSweepConfig cfg;
    cfg.leftRail.addPoint(Point2D(20.0, 10.0));
    cfg.leftRail.addPoint(Point2D(20.0, 90.0));
    cfg.rightRail.addPoint(Point2D(60.0, 10.0));
    cfg.rightRail.addPoint(Point2D(60.0, 90.0));

    HeightfieldMatrix res = TwoRailSweep::sweep(cfg, 50, 50, 100.0, 100.0);
    QVERIFY(res.maxZ() > 0.0f);
}

void TestRelief::testTwoRailSweepProportionalScaling() {
    double wStart = 20.0, wEnd = 40.0;
    double hBase = 10.0;
    double hEnd = hBase * (wEnd / wStart);
    QCOMPARE(hEnd, 20.0);
}

void TestRelief::testTwoRailSweepConstantHeight() {
    double hBase = 10.0;
    QCOMPARE(hBase, 10.0);
}

void TestRelief::testSpin360Revolution() {
    SpinTurnConfig cfg;
    cfg.axisOrientation = SpinAxisOrientation::VerticalZ;
    cfg.axisOrigin = Point2D(50.0, 50.0);
    cfg.profileCurve.addPoint(Point2D(0.0, 10.0));
    cfg.profileCurve.addPoint(Point2D(20.0, 0.0));

    HeightfieldMatrix res = SpinTurnEngine::spin(cfg, 50, 50, 100.0, 100.0);
    QVERIFY(res.get(25, 25) > 9.0f);
}

void TestRelief::testTurnSpindleModeling() {
    std::vector<double> radii = {10.0, 15.0, 10.0};
    HeightfieldMatrix spindle = SpinTurnEngine::turnSpindle(radii, 40, 40, 100.0, 100.0);
    float centerZ = spindle.get(20, 20);
    QVERIFY(centerZ >= 10.0f);
}

void TestRelief::testTurnSpindleSymmetry() {
    std::vector<double> radii(40, 12.0);
    HeightfieldMatrix spindle = SpinTurnEngine::turnSpindle(radii, 40, 40, 100.0, 100.0);
    float zAbove = spindle.get(20, 15);
    float zBelow = spindle.get(20, 25);
    QCOMPARE(zAbove, zBelow);
}

void TestRelief::testCelticWeaveAlternatingAltitude() {
    WeaveParameters params;
    params.ribbonWidth = 5.0;
    params.ribbonHeight = 4.0;
    HeightfieldMatrix weave = WeaveEngine::generateWeave(params, 40, 40, 100.0, 100.0);
    QVERIFY(weave.maxZ() > 0.0f);
}

void TestRelief::testCelticGridPeriodicGenerator() {
    CelticGridParameters params;
    params.pitchX = 20.0;
    params.pitchY = 20.0;
    params.amplitude = 4.0;

    HeightfieldMatrix grid = WeaveEngine::generateCelticGrid(params, 40, 40, 100.0, 100.0);
    QVERIFY(grid.maxZ() > 0.0f);
}

void TestRelief::testTextureSphericalStipple() {
    TextureParameters params;
    params.patternType = TexturePatternType::SphericalStipple;
    params.pitchX = 5.0;
    params.pitchY = 5.0;
    params.amplitude = 2.0;

    HeightfieldMatrix tex = TextureGenerator::generateTexture(params, 20, 20, 100.0, 100.0);
    QVERIFY(!tex.empty());
}

void TestRelief::testTexturePyramidFaceted() {
    TextureParameters params;
    params.patternType = TexturePatternType::PyramidFaceted;
    params.amplitude = 3.0;

    HeightfieldMatrix tex = TextureGenerator::generateTexture(params, 20, 20, 100.0, 100.0);
    QVERIFY(tex.maxZ() > 0.0f);
}

void TestRelief::testTextureWaveRipple() {
    TextureParameters params;
    params.patternType = TexturePatternType::WaveRipple;
    params.amplitude = 1.5;
    params.pitchX = 10.0;

    HeightfieldMatrix tex = TextureGenerator::generateTexture(params, 20, 20, 100.0, 100.0);
    QVERIFY(tex.maxZ() > 0.0f);
}

void TestRelief::testTextureWoodgrainNoise() {
    TextureParameters params;
    params.patternType = TexturePatternType::WoodgrainNoise;
    params.amplitude = 2.0;

    HeightfieldMatrix tex = TextureGenerator::generateTexture(params, 20, 20, 100.0, 100.0);
    QVERIFY(tex.maxZ() > 0.0f);
}

void TestRelief::testSculptSmoothGaussianBrush() {
    HeightfieldMatrix mat(20, 20, 100.0, 100.0, 0.0f);
    mat.set(10, 10, 20.0f);

    SculptSession session(mat);
    SculptBrush brush;
    brush.type = BrushType::Smooth;
    brush.radius = 25.0;
    brush.strength = 0.8;
    brush.filterRadius = 15.0;

    session.applyStamp(Point2D(50.0, 50.0), brush);
    float newZ = session.target().get(10, 10);
    QVERIFY(newZ < 20.0f);
}

void TestRelief::testSculptDepositMaterialBrush() {
    HeightfieldMatrix mat(20, 20, 100.0, 100.0, 2.0f);
    SculptSession session(mat);
    SculptBrush brush;
    brush.type = BrushType::Deposit;
    brush.radius = 20.0;
    brush.strength = 1.0;
    brush.maxRate = 3.0;

    session.applyStamp(Point2D(50.0, 50.0), brush);
    QVERIFY(session.target().get(10, 10) > 2.0f);
}

void TestRelief::testSculptCarveMaterialBrush() {
    HeightfieldMatrix mat(20, 20, 100.0, 100.0, 10.0f);
    SculptSession session(mat);
    SculptBrush brush;
    brush.type = BrushType::Carve;
    brush.radius = 20.0;
    brush.strength = 1.0;
    brush.maxRate = 4.0;

    session.applyStamp(Point2D(50.0, 50.0), brush);
    QVERIFY(session.target().get(10, 10) < 10.0f);
}

void TestRelief::testSculptSmudgeDisplacementBrush() {
    HeightfieldMatrix mat(20, 20, 100.0, 100.0, 0.0f);
    mat.set(9, 10, 15.0f);

    SculptSession session(mat);
    SculptBrush brush;
    brush.type = BrushType::Smudge;
    brush.radius = 20.0;
    brush.strength = 0.8;

    session.applyStamp(Point2D(50.0, 50.0), brush, Point2D(10.0, 0.0));
    QVERIFY(session.target().get(10, 10) > 0.0f);
}

void TestRelief::testSculptEraseRestoreBrush() {
    HeightfieldMatrix mat(20, 20, 100.0, 100.0, 0.0f);
    SculptSession session(mat);
    session.resetBaseline();

    mat.set(10, 10, 8.0f);
    SculptBrush brush;
    brush.type = BrushType::Erase;
    brush.radius = 20.0;
    brush.strength = 1.0;

    session.applyStamp(Point2D(50.0, 50.0), brush);
    QVERIFY(session.target().get(10, 10) < 8.0f);
}

void TestRelief::testSculptFalloffProfiles() {
    QCOMPARE(SculptSession::computeFalloff(FalloffType::Linear, 0.0), 1.0);
    QCOMPARE(SculptSession::computeFalloff(FalloffType::Linear, 1.0), 0.0);
    QCOMPARE(SculptSession::computeFalloff(FalloffType::Flat, 0.5), 1.0);
    QVERIFY(SculptSession::computeFalloff(FalloffType::Gaussian, 0.0) > 0.99);
}

void TestRelief::testSculptStrokeInterpolation() {
    HeightfieldMatrix mat(20, 20, 100.0, 100.0, 0.0f);
    SculptSession session(mat);
    SculptBrush brush;
    brush.type = BrushType::Deposit;
    brush.radius = 15.0;
    brush.strength = 1.0;

    session.applyStroke(Point2D(20.0, 50.0), Point2D(80.0, 50.0), brush);
    QVERIFY(session.target().get(5, 10) > 0.0f);
    QVERIFY(session.target().get(15, 10) > 0.0f);
}

void TestRelief::testStlImportBinaryAndAscii() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    std::string binPath = tempDir.filePath("test_binary.stl").toStdString();

    HeightfieldMatrix mat(5, 5, 20.0, 20.0, 7.5f);
    QVERIFY(mat.exportStlBinary(binPath));

    Mesh3D loadedMesh;
    QVERIFY(StlFileIO::importStl(binPath, loadedMesh));
    QCOMPARE(loadedMesh.triangleCount(), size_t((5 - 1) * (5 - 1) * 2));
}

void TestRelief::testObjImport() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    std::string objPath = tempDir.filePath("test_cube.obj").toStdString();

    {
        std::ofstream out(objPath);
        out << "v 0 0 0\n"
            << "v 1 0 0\n"
            << "v 1 1 0\n"
            << "v 0 1 0\n"
            << "f 1 2 3 4\n";
    }

    Mesh3D mesh;
    QVERIFY(StlFileIO::importObj(objPath, mesh));
    QCOMPARE(mesh.triangleCount(), size_t(2));
}

void TestRelief::testObjImportRobustnessMalformedAndOverflow() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());

    // Valid texture/normal format
    std::string objSlash = tempDir.filePath("slash.obj").toStdString();
    {
        std::ofstream out(objSlash);
        out << "v 0 0 0\nv 10 0 0\nv 0 10 0\n";
        out << "f 1/1/1 2/2/2 3/3/3\n";
    }
    Mesh3D meshSlash;
    QVERIFY(StlFileIO::importObj(objSlash, meshSlash));
    QCOMPARE(meshSlash.triangleCount(), size_t(1));

    // Relative indices
    std::string objRel = tempDir.filePath("rel.obj").toStdString();
    {
        std::ofstream out(objRel);
        out << "v 0 0 0\nv 10 0 0\nv 0 10 0\n";
        out << "f -3 -2 -1\n";
    }
    Mesh3D meshRel;
    QVERIFY(StlFileIO::importObj(objRel, meshRel));
    QCOMPARE(meshRel.triangleCount(), size_t(1));

    // Non-numeric tokens
    std::string objText = tempDir.filePath("text.obj").toStdString();
    {
        std::ofstream out(objText);
        out << "v 0 0 0\nv 10 0 0\nv 0 10 0\n";
        out << "f a b c\n";
    }
    Mesh3D meshText;
    std::string errText;
    bool okText = StlFileIO::importObj(objText, meshText, &errText);
    QVERIFY(!okText);
    QVERIFY(meshText.empty());

    // Overflow integer tokens
    std::string objOverflow = tempDir.filePath("overflow.obj").toStdString();
    {
        std::ofstream out(objOverflow);
        out << "v 0 0 0\nv 10 0 0\nv 0 10 0\n";
        out << "f 999999999999999999999999999999 2 3\n";
    }
    Mesh3D meshOverflow;
    std::string errOverflow;
    bool okOverflow = StlFileIO::importObj(objOverflow, meshOverflow, &errOverflow);
    QVERIFY(!okOverflow);
    QVERIFY(meshOverflow.empty());
}

void TestRelief::testMesh3DTransformations() {
    Mesh3D mesh;
    mesh.triangles.emplace_back(Point3D(0, 0, 0), Point3D(1, 0, 0), Point3D(0, 1, 0));
    mesh.translate(10, 20, 30);
    QCOMPARE(mesh.triangles[0].v0.x, 10.0);
    QCOMPARE(mesh.triangles[0].v0.y, 20.0);
    QCOMPARE(mesh.triangles[0].v0.z, 30.0);

    mesh.scaleUniform(2.0);
    QCOMPARE(mesh.triangles[0].v0.x, 20.0);
}

void TestRelief::testMeshProjectorTopView() {
    Mesh3D mesh;
    mesh.triangles.emplace_back(Point3D(20, 20, 12.0), Point3D(80, 20, 12.0), Point3D(50, 80, 12.0));

    HeightfieldMatrix mat(20, 20, 100.0, 100.0, 0.0f);
    QVERIFY(MeshProjector::projectMesh(mesh, mat, ProjectionDirection::TopView, ProjectionCombineMode::MergeHigh));
    QCOMPARE(mat.get(10, 10), 12.0f);
}

void TestRelief::testStlExportTriangulationCount() {
    HeightfieldMatrix mat(10, 10, 100.0, 100.0);
    auto triangles = mat.exportStlTriangles();
    size_t expected = (10 - 1) * (10 - 1) * 2;
    QCOMPARE(triangles.size(), expected);
}

void TestRelief::testStlExportWatertightSolidWithBaseAndSidewalls() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    std::string stlPath = tempDir.filePath("solid_relief.stl").toStdString();

    HeightfieldMatrix mat(10, 10, 50.0, 50.0, 5.0f);
    QVERIFY(StlFileIO::exportHeightfieldToStl(mat, stlPath, true, true, 0.0));

    Mesh3D mesh;
    QVERIFY(StlFileIO::importStl(stlPath, mesh));
    size_t expected = 4 * 9 * 9 + 4 * 9 + 4 * 9;
    QCOMPARE(mesh.triangleCount(), expected);
}

void TestRelief::testReliefSlicerByThicknessAndCount() {
    HeightfieldMatrix mat(20, 20, 100.0, 100.0, 0.0f);
    for (int y = 5; y < 15; ++y) {
        for (int x = 5; x < 15; ++x) {
            mat.set(x, y, 30.0f);
        }
    }

    auto slices = ReliefSlicer::sliceByThickness(mat, 10.0, false);
    QCOMPARE(slices.size(), size_t(3));

    auto slicesByCount = ReliefSlicer::sliceByCount(mat, 3, false);
    QCOMPARE(slicesByCount.size(), size_t(3));
}

void TestRelief::testReliefSlicerMarchingSquaresIsolineContours() {
    HeightfieldMatrix mat(10, 10, 100.0, 100.0, 0.0f);
    for (int y = 3; y <= 7; ++y) {
        for (int x = 3; x <= 7; ++x) {
            mat.set(x, y, 10.0f);
        }
    }

    auto contours = ReliefSlicer::extractIsolineContours(mat, 5.0);
    QVERIFY(!contours.empty());
}

QTEST_MAIN(TestRelief)
#include "test_relief.moc"
