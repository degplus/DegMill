// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include <QTest>
#include <QObject>
#include <QTemporaryDir>
#include <cmath>
#include <numbers>

#include "core/Types.hpp"
#include "core/UnitConverter.hpp"
#include "core/ModelConfig.hpp"
#include "core/Polyline.hpp"
#include "core/Vector2D.hpp"
#include "core/DegPackage.hpp"
#include "core/Document.hpp"

using namespace degmill::core;

class TestCore : public QObject {
    Q_OBJECT

private slots:
    // --- UnitConverter Tests ---
    void testUnitConverterMmInchRoundtrip();
    void testUnitConverterGeometryTypes();
    void testUnitConverterFormatting();

    // --- ModelConfig Tests ---
    void testModelConfigFivePointOriginBounds();
    void testModelConfigResolutionSquarePixelPitch();
    void testModelConfigCoordinateTransforms();
    void testModelConfigRotaryCalculations();
    void testModelConfigUnitConversion();

    // --- DegPackage Tests ---
    void testDegPackageMemoryEntries();
    void testDegPackageZipDiskRoundtrip();
    void testDegPackageAtomicSave();
    void testDegPackageInvalidFileHandling();
    void testDegPackageJsonSchemas();

    // --- Document Lifecycle Tests ---
    void testDocumentInitialState();
    void testDocumentDirtyTracking();
    void testDocumentSaveAndReloadRoundtrip();
    void testDocumentUndoRedoStack();
    void testDocumentUndoDepthLimit();
};

void TestCore::testUnitConverterMmInchRoundtrip() {
    double originalMm = 100.0;
    double inches = UnitConverter::mmToInches(originalMm);
    QVERIFY(std::abs(inches - (100.0 / 25.4)) < 1e-9);

    double backToMm = UnitConverter::inchesToMm(inches);
    QVERIFY(std::abs(backToMm - originalMm) < 1e-9);

    // Direct convert
    QVERIFY(std::abs(UnitConverter::convert(25.4, Unit::Millimeters, Unit::Inches) - 1.0) < 1e-9);
    QVERIFY(std::abs(UnitConverter::convert(2.5, Unit::Inches, Unit::Millimeters) - 63.5) < 1e-9);
    QVERIFY(std::abs(UnitConverter::convert(50.0, Unit::Millimeters, Unit::Millimeters) - 50.0) < 1e-9);
}

void TestCore::testUnitConverterGeometryTypes() {
    Point2D ptMm(25.4, 50.8);
    Point2D ptIn = UnitConverter::convert(ptMm, Unit::Millimeters, Unit::Inches);
    QVERIFY(std::abs(ptIn.x - 1.0) < 1e-6);
    QVERIFY(std::abs(ptIn.y - 2.0) < 1e-6);

    Point3D pt3Mm(25.4, 50.8, 76.2);
    Point3D pt3In = UnitConverter::convert(pt3Mm, Unit::Millimeters, Unit::Inches);
    QVERIFY(std::abs(pt3In.x - 1.0) < 1e-6);
    QVERIFY(std::abs(pt3In.y - 2.0) < 1e-6);
    QVERIFY(std::abs(pt3In.z - 3.0) < 1e-6);

    BoundingBox2D bboxMm(Point2D(0.0, 0.0), Point2D(254.0, 127.0));
    BoundingBox2D bboxIn = UnitConverter::convert(bboxMm, Unit::Millimeters, Unit::Inches);
    QVERIFY(std::abs(bboxIn.width() - 10.0) < 1e-6);
    QVERIFY(std::abs(bboxIn.height() - 5.0) < 1e-6);
}

void TestCore::testUnitConverterFormatting() {
    std::string strMm = UnitConverter::formatLength(15.25, Unit::Millimeters, 2);
    QCOMPARE(QString::fromStdString(strMm), QStringLiteral("15.25 mm"));

    std::string strIn = UnitConverter::formatLength(2.5, Unit::Inches, 1);
    QCOMPARE(QString::fromStdString(strIn), QStringLiteral("2.5 in"));

    QCOMPARE(UnitConverter::parseUnit("mm"), Unit::Millimeters);
    QCOMPARE(UnitConverter::parseUnit("in"), Unit::Inches);
    QCOMPARE(UnitConverter::parseUnit("inches"), Unit::Inches);
    QCOMPARE(UnitConverter::parseUnit("imperial"), Unit::Inches);
}

void TestCore::testModelConfigFivePointOriginBounds() {
    ModelConfig cfg;
    cfg.width = 200.0;
    cfg.height = 100.0;
    cfg.thickness = 15.0;

    // 0: Bottom-Left -> offset (0, 0), bounds [0, 200] x [0, 100]
    cfg.origin = OriginPosition::BottomLeft;
    Point2D off0 = cfg.originOffset();
    BoundingBox2D bb0 = cfg.physicalBounds();
    QVERIFY(std::abs(off0.x - 0.0) < 1e-6 && std::abs(off0.y - 0.0) < 1e-6);
    QVERIFY(std::abs(bb0.minPoint.x - 0.0) < 1e-6 && std::abs(bb0.minPoint.y - 0.0) < 1e-6);
    QVERIFY(std::abs(bb0.maxPoint.x - 200.0) < 1e-6 && std::abs(bb0.maxPoint.y - 100.0) < 1e-6);

    // 1: Top-Left -> offset (0, -100), bounds [0, 200] x [-100, 0]
    cfg.origin = OriginPosition::TopLeft;
    Point2D off1 = cfg.originOffset();
    BoundingBox2D bb1 = cfg.physicalBounds();
    QVERIFY(std::abs(off1.x - 0.0) < 1e-6 && std::abs(off1.y - (-100.0)) < 1e-6);
    QVERIFY(std::abs(bb1.minPoint.x - 0.0) < 1e-6 && std::abs(bb1.minPoint.y - (-100.0)) < 1e-6);
    QVERIFY(std::abs(bb1.maxPoint.x - 200.0) < 1e-6 && std::abs(bb1.maxPoint.y - 0.0) < 1e-6);

    // 2: Top-Right -> offset (-200, -100), bounds [-200, 0] x [-100, 0]
    cfg.origin = OriginPosition::TopRight;
    Point2D off2 = cfg.originOffset();
    BoundingBox2D bb2 = cfg.physicalBounds();
    QVERIFY(std::abs(off2.x - (-200.0)) < 1e-6 && std::abs(off2.y - (-100.0)) < 1e-6);
    QVERIFY(std::abs(bb2.minPoint.x - (-200.0)) < 1e-6 && std::abs(bb2.minPoint.y - (-100.0)) < 1e-6);
    QVERIFY(std::abs(bb2.maxPoint.x - 0.0) < 1e-6 && std::abs(bb2.maxPoint.y - 0.0) < 1e-6);

    // 3: Bottom-Right -> offset (-200, 0), bounds [-200, 0] x [0, 100]
    cfg.origin = OriginPosition::BottomRight;
    Point2D off3 = cfg.originOffset();
    BoundingBox2D bb3 = cfg.physicalBounds();
    QVERIFY(std::abs(off3.x - (-200.0)) < 1e-6 && std::abs(off3.y - 0.0) < 1e-6);
    QVERIFY(std::abs(bb3.minPoint.x - (-200.0)) < 1e-6 && std::abs(bb3.minPoint.y - 0.0) < 1e-6);
    QVERIFY(std::abs(bb3.maxPoint.x - 0.0) < 1e-6 && std::abs(bb3.maxPoint.y - 100.0) < 1e-6);

    // 4: Center -> offset (-100, -50), bounds [-100, 100] x [-50, 50]
    cfg.origin = OriginPosition::Center;
    Point2D off4 = cfg.originOffset();
    BoundingBox2D bb4 = cfg.physicalBounds();
    QVERIFY(std::abs(off4.x - (-100.0)) < 1e-6 && std::abs(off4.y - (-50.0)) < 1e-6);
    QVERIFY(std::abs(bb4.minPoint.x - (-100.0)) < 1e-6 && std::abs(bb4.minPoint.y - (-50.0)) < 1e-6);
    QVERIFY(std::abs(bb4.maxPoint.x - 100.0) < 1e-6 && std::abs(bb4.maxPoint.y - 50.0) < 1e-6);
}

void TestCore::testModelConfigResolutionSquarePixelPitch() {
    ModelConfig cfg;
    cfg.resolutionLevel = 2000;

    // Case 1: W > H (300 x 150)
    cfg.width = 300.0;
    cfg.height = 150.0;
    auto [nx1, ny1] = cfg.gridDimensions();
    QCOMPARE(nx1, 2000);
    QCOMPARE(ny1, 1000);
    auto [dx1, dy1] = cfg.pixelPitch();
    QVERIFY(std::abs(dx1 - 0.15) < 1e-6);
    QVERIFY(std::abs(dy1 - 0.15) < 1e-6);
    QVERIFY(std::abs(dx1 - dy1) < 1e-6);

    // Case 2: H > W (100 x 200)
    cfg.width = 100.0;
    cfg.height = 200.0;
    auto [nx2, ny2] = cfg.gridDimensions();
    QCOMPARE(nx2, 1000);
    QCOMPARE(ny2, 2000);
    auto [dx2, dy2] = cfg.pixelPitch();
    QVERIFY(std::abs(dx2 - 0.10) < 1e-6);
    QVERIFY(std::abs(dy2 - 0.10) < 1e-6);
    QVERIFY(std::abs(dx2 - dy2) < 1e-6);

    // Case 3: Square (100 x 100)
    cfg.width = 100.0;
    cfg.height = 100.0;
    auto [nx3, ny3] = cfg.gridDimensions();
    QCOMPARE(nx3, 2000);
    QCOMPARE(ny3, 2000);
    auto [dx3, dy3] = cfg.pixelPitch();
    QVERIFY(std::abs(dx3 - 0.05) < 1e-6);
    QVERIFY(std::abs(dy3 - 0.05) < 1e-6);
}

void TestCore::testModelConfigCoordinateTransforms() {
    ModelConfig cfg;
    cfg.width = 100.0;
    cfg.height = 100.0;
    cfg.resolutionLevel = 1000;
    cfg.origin = OriginPosition::Center; // Origin at Center -> offset is (-50, -50)

    Point2D worldZero(0.0, 0.0);
    Point2D modelPt = cfg.worldToModel(worldZero);
    QVERIFY(std::abs(modelPt.x - 50.0) < 1e-6);
    QVERIFY(std::abs(modelPt.y - 50.0) < 1e-6);

    Point2D backToWorld = cfg.modelToWorld(modelPt);
    QVERIFY(std::abs(backToWorld.x - 0.0) < 1e-6);
    QVERIFY(std::abs(backToWorld.y - 0.0) < 1e-6);

    auto [col, row] = cfg.worldToGrid(worldZero);
    QCOMPARE(col, 500);
    QCOMPARE(row, 500);

    Point2D gridWorld = cfg.gridToWorld(col, row);
    // Center of pixel (500, 500)
    QVERIFY(std::abs(gridWorld.x - 0.05) < 1e-3);
    QVERIFY(std::abs(gridWorld.y - 0.05) < 1e-3);
}

void TestCore::testModelConfigRotaryCalculations() {
    RotaryConfig rot;
    rot.isRotary = true;
    rot.diameter = 80.0;
    rot.length = 300.0;
    rot.axis = RotationAxis::AlongX;

    double circ = rot.circumference();
    QVERIFY(std::abs(circ - (std::numbers::pi * 80.0)) < 1e-6);

    QCOMPARE(rot.unwrappedWidth(), 300.0);
    QVERIFY(std::abs(rot.unwrappedHeight() - circ) < 1e-6);

    rot.axis = RotationAxis::AlongY;
    QVERIFY(std::abs(rot.unwrappedWidth() - circ) < 1e-6);
    QCOMPARE(rot.unwrappedHeight(), 300.0);
}

void TestCore::testModelConfigUnitConversion() {
    ModelConfig cfg;
    cfg.width = 100.0;
    cfg.height = 50.0;
    cfg.thickness = 10.0;
    cfg.unit = Unit::Millimeters;
    cfg.rotary.isRotary = true;
    cfg.rotary.diameter = 25.4;
    cfg.rotary.length = 254.0;

    cfg.convertToUnit(Unit::Inches);
    QCOMPARE(cfg.unit, Unit::Inches);
    QVERIFY(std::abs(cfg.width - (100.0 / 25.4)) < 1e-6);
    QVERIFY(std::abs(cfg.height - (50.0 / 25.4)) < 1e-6);
    QVERIFY(std::abs(cfg.thickness - (10.0 / 25.4)) < 1e-6);
    QVERIFY(std::abs(cfg.rotary.diameter - 1.0) < 1e-6);
    QVERIFY(std::abs(cfg.rotary.length - 10.0) < 1e-6);

    cfg.convertToUnit(Unit::Millimeters);
    QCOMPARE(cfg.unit, Unit::Millimeters);
    QVERIFY(std::abs(cfg.width - 100.0) < 1e-6);
}

void TestCore::testDegPackageMemoryEntries() {
    DegPackage pkg;
    pkg.addEntry("meta.json", "{\"format_version\": \"1.0\"}");
    pkg.addEntry("custom/data.txt", "Hello CAD/CAM!");

    std::vector<uint8_t> binaryData = {0x01, 0x02, 0x03, 0x04, 0xFF};
    pkg.addEntry("binary.bin", binaryData);

    QVERIFY(pkg.hasEntry("meta.json"));
    QVERIFY(pkg.hasEntry("custom/data.txt"));
    QVERIFY(pkg.hasEntry("binary.bin"));
    QVERIFY(!pkg.hasEntry("non_existent.txt"));

    QCOMPARE(QString::fromStdString(pkg.getTextEntry("custom/data.txt")), QStringLiteral("Hello CAD/CAM!"));
    QCOMPARE(pkg.getBinaryEntry("binary.bin"), binaryData);
}

void TestCore::testDegPackageZipDiskRoundtrip() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QString degPath = tempDir.filePath("test_project.deg");

    DegPackage pkg;
    pkg.addEntry("meta.json", DegPackage::serializeMeta("Test Author", "Unit test comment"));
    
    ModelConfig cfg;
    cfg.width = 150.0;
    cfg.height = 120.0;
    cfg.thickness = 18.0;
    cfg.origin = OriginPosition::Center;
    pkg.addEntry("model.json", DegPackage::serializeModel(cfg));

    std::vector<VectorLayer> layers;
    VectorLayer l1;
    l1.name = "Contour Layer";
    l1.color = "#FF0000";
    Polyline rect = Polyline::createRectangle(Point2D(10.0, 10.0), 80.0, 50.0);
    l1.polylines.push_back(rect);
    layers.push_back(l1);

    pkg.addEntry("vectors.json", DegPackage::serializeVectors(layers));

    std::string err;
    QVERIFY2(pkg.saveToFile(degPath.toStdString(), &err), err.c_str());
    QVERIFY(QFile::exists(degPath));

    DegPackage loadedPkg;
    QVERIFY2(loadedPkg.loadFromFile(degPath.toStdString(), &err), err.c_str());

    QVERIFY(loadedPkg.hasEntry("meta.json"));
    QVERIFY(loadedPkg.hasEntry("model.json"));
    QVERIFY(loadedPkg.hasEntry("vectors.json"));
    QVERIFY(loadedPkg.hasEntry("reliefs/stack.json"));
    QVERIFY(loadedPkg.hasEntry("toolpaths.json"));
    QVERIFY(loadedPkg.hasEntry("preview.png"));

    ModelConfig loadedCfg;
    QVERIFY(DegPackage::deserializeModel(loadedPkg.getTextEntry("model.json"), loadedCfg));
    QCOMPARE(loadedCfg.width, 150.0);
    QCOMPARE(loadedCfg.height, 120.0);
    QCOMPARE(loadedCfg.thickness, 18.0);
    QCOMPARE(loadedCfg.origin, OriginPosition::Center);

    std::vector<VectorLayer> loadedLayers;
    size_t activeIdx = 0;
    QVERIFY(DegPackage::deserializeVectors(loadedPkg.getTextEntry("vectors.json"), loadedLayers, activeIdx));
    QCOMPARE(loadedLayers.size(), static_cast<size_t>(1));
    QCOMPARE(QString::fromStdString(loadedLayers[0].name), QStringLiteral("Contour Layer"));
    QCOMPARE(loadedLayers[0].polylines.size(), static_cast<size_t>(1));
    QCOMPARE(loadedLayers[0].polylines[0].pointCount(), static_cast<size_t>(4));
    QVERIFY(loadedLayers[0].polylines[0].isClosed());
}

void TestCore::testDegPackageAtomicSave() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QString degPath = tempDir.filePath("atomic_test.deg");

    DegPackage pkg1;
    ModelConfig cfg1;
    cfg1.width = 50.0;
    pkg1.addEntry("model.json", DegPackage::serializeModel(cfg1));
    QVERIFY(pkg1.saveToFile(degPath.toStdString()));

    // Resave with modified data
    DegPackage pkg2;
    ModelConfig cfg2;
    cfg2.width = 99.0;
    pkg2.addEntry("model.json", DegPackage::serializeModel(cfg2));
    QVERIFY(pkg2.saveToFile(degPath.toStdString()));

    DegPackage loaded;
    QVERIFY(loaded.loadFromFile(degPath.toStdString()));
    ModelConfig resCfg;
    QVERIFY(DegPackage::deserializeModel(loaded.getTextEntry("model.json"), resCfg));
    QCOMPARE(resCfg.width, 99.0);
}

void TestCore::testDegPackageInvalidFileHandling() {
    DegPackage pkg;
    std::string err;
    QVERIFY(!pkg.loadFromFile("/non/existent/path/degmill_missing.deg", &err));
    QVERIFY(!err.empty());

    QTemporaryDir tempDir;
    QString corruptPath = tempDir.filePath("corrupt.deg");
    QFile f(corruptPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("This is not a zip file!");
    f.close();

    QVERIFY(!pkg.loadFromFile(corruptPath.toStdString(), &err));
}

void TestCore::testDegPackageJsonSchemas() {
    ModelConfig cfg;
    cfg.width = 123.45;
    cfg.height = 67.89;
    cfg.thickness = 12.0;
    cfg.origin = OriginPosition::TopRight;
    cfg.unit = Unit::Inches;
    cfg.rotary.isRotary = true;
    cfg.rotary.diameter = 40.0;
    cfg.rotary.length = 150.0;
    cfg.rotary.axis = RotationAxis::AlongY;

    std::string jsonStr = DegPackage::serializeModel(cfg);
    ModelConfig roundtrip;
    std::string err;
    QVERIFY2(DegPackage::deserializeModel(jsonStr, roundtrip, &err), err.c_str());

    QVERIFY(std::abs(roundtrip.width - 123.45) < 1e-5);
    QVERIFY(std::abs(roundtrip.height - 67.89) < 1e-5);
    QVERIFY(std::abs(roundtrip.thickness - 12.0) < 1e-5);
    QCOMPARE(roundtrip.origin, OriginPosition::TopRight);
    QCOMPARE(roundtrip.unit, Unit::Inches);
    QVERIFY(roundtrip.rotary.isRotary);
    QCOMPARE(roundtrip.rotary.diameter, 40.0);
    QCOMPARE(roundtrip.rotary.length, 150.0);
    QCOMPARE(roundtrip.rotary.axis, RotationAxis::AlongY);
}

void TestCore::testDocumentInitialState() {
    Document doc;
    QVERIFY(!doc.isDirty());
    QVERIFY(doc.filePath().empty());
    QCOMPARE(doc.vectorLayers().size(), static_cast<size_t>(1));
    QCOMPARE(QString::fromStdString(doc.vectorLayers()[0].name), QStringLiteral("Layer 1"));
    QVERIFY(doc.activeLayer() != nullptr);
}

void TestCore::testDocumentDirtyTracking() {
    Document doc;
    QVERIFY(!doc.isDirty());

    doc.addLayer("Second Layer", "#FF00FF");
    QVERIFY(doc.isDirty());
    QCOMPARE(doc.vectorLayers().size(), static_cast<size_t>(2));

    doc.markClean();
    QVERIFY(!doc.isDirty());

    ModelConfig newCfg;
    newCfg.width = 250.0;
    doc.setModelConfig(newCfg);
    QVERIFY(doc.isDirty());
    QCOMPARE(doc.modelConfig().width, 250.0);
}

void TestCore::testDocumentSaveAndReloadRoundtrip() {
    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    QString degPath = tempDir.filePath("doc_roundtrip.deg");

    Document doc;
    ModelConfig cfg;
    cfg.width = 180.0;
    cfg.height = 90.0;
    cfg.thickness = 25.0;
    cfg.origin = OriginPosition::BottomRight;
    doc.setModelConfig(cfg);

    doc.addLayer("Milling Geometry", "#00FF00");
    Polyline circ = Polyline::createCircle(Point2D(45.0, 45.0), 30.0);
    doc.vectorLayers().back().polylines.push_back(circ);

    std::string err;
    QVERIFY2(doc.saveToFile(degPath.toStdString(), &err), err.c_str());
    QVERIFY(!doc.isDirty());
    QCOMPARE(QString::fromStdString(doc.filePath()), degPath);

    Document loadedDoc;
    QVERIFY2(loadedDoc.loadFromFile(degPath.toStdString(), &err), err.c_str());
    QVERIFY(!loadedDoc.isDirty());
    QCOMPARE(loadedDoc.modelConfig().width, 180.0);
    QCOMPARE(loadedDoc.modelConfig().height, 90.0);
    QCOMPARE(loadedDoc.modelConfig().thickness, 25.0);
    QCOMPARE(loadedDoc.modelConfig().origin, OriginPosition::BottomRight);

    QCOMPARE(loadedDoc.vectorLayers().size(), static_cast<size_t>(2));
    QCOMPARE(QString::fromStdString(loadedDoc.vectorLayers()[1].name), QStringLiteral("Milling Geometry"));
    QCOMPARE(loadedDoc.vectorLayers()[1].polylines.size(), static_cast<size_t>(1));
    QCOMPARE(loadedDoc.vectorLayers()[1].polylines[0].pointCount(), static_cast<size_t>(64));
    QVERIFY(loadedDoc.vectorLayers()[1].polylines[0].isClosed());
}

void TestCore::testDocumentUndoRedoStack() {
    Document doc;
    QVERIFY(!doc.canUndo());
    QVERIFY(!doc.canRedo());

    doc.addLayer("Layer A");
    QVERIFY(doc.canUndo());
    QCOMPARE(doc.vectorLayers().size(), static_cast<size_t>(2));

    doc.addLayer("Layer B");
    QCOMPARE(doc.vectorLayers().size(), static_cast<size_t>(3));

    // Undo Layer B
    QVERIFY(doc.undo());
    QCOMPARE(doc.vectorLayers().size(), static_cast<size_t>(2));
    QCOMPARE(QString::fromStdString(doc.vectorLayers()[1].name), QStringLiteral("Layer A"));
    QVERIFY(doc.canRedo());

    // Redo Layer B
    QVERIFY(doc.redo());
    QCOMPARE(doc.vectorLayers().size(), static_cast<size_t>(3));
    QCOMPARE(QString::fromStdString(doc.vectorLayers()[2].name), QStringLiteral("Layer B"));
}

void TestCore::testDocumentUndoDepthLimit() {
    Document doc;
    for (int i = 0; i < 70; ++i) {
        doc.addLayer("Layer " + std::to_string(i));
    }
    // Depth limit is 50
    QCOMPARE(doc.undoStackSize(), static_cast<size_t>(50));
}

QTEST_MAIN(TestCore)
#include "test_core.moc"
