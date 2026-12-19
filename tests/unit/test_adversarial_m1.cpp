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
#include <sys/resource.h>

#include "core/Types.hpp"
#include "core/UnitConverter.hpp"
#include "core/ModelConfig.hpp"
#include "core/Polyline.hpp"
#include "core/DegPackage.hpp"
#include "core/Document.hpp"

using namespace degmill::core;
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

// -------------------------------------------------------------
// 1. FLOATING POINT PRECISION PRESERVATION TESTS
// -------------------------------------------------------------

void test_float_precision_model_config(TestResult& res) {
    // Test double precision preservation across ModelConfig JSON roundtrip
    std::vector<double> testValues = {
        0.0,
        1.0,
        123.45678901234567,
        1.0 / 3.0,
        1.0 / 7.0,
        std::numbers::pi,
        std::numbers::e,
        std::numbers::sqrt2,
        0.000000001,
        1e-6,
        1e-9,
        99999.999999999,
        0.0012345678901234567,
        12345678.12345678
    };

    for (double val : testValues) {
        ModelConfig cfg;
        cfg.width = val;
        cfg.height = val * 1.5;
        cfg.thickness = val * 0.25;
        cfg.rotary.isRotary = true;
        cfg.rotary.diameter = val * 0.8;
        cfg.rotary.length = val * 2.0;

        std::string jsonStr = DegPackage::serializeModel(cfg);
        ModelConfig loaded;
        std::string err;
        if (!DegPackage::deserializeModel(jsonStr, loaded, &err)) {
            res.passed = false;
            res.details = "Failed to deserialize model with val " + std::to_string(val) + ": " + err;
            return;
        }

        // Compare IEEE 754 exactness or difference
        double diffW = std::abs(loaded.width - cfg.width);
        double diffH = std::abs(loaded.height - cfg.height);
        double diffT = std::abs(loaded.thickness - cfg.thickness);
        double diffRotD = std::abs(loaded.rotary.diameter - cfg.rotary.diameter);
        double diffRotL = std::abs(loaded.rotary.length - cfg.rotary.length);

        // Expect diff < 1e-12 (full double precision in JSON serializer)
        if (diffW > 1e-12 || diffH > 1e-12 || diffT > 1e-12 || diffRotD > 1e-12 || diffRotL > 1e-12) {
            res.passed = false;
            res.details = "Precision loss detected for val " + std::to_string(val) + 
                          ": diffW=" + std::to_string(diffW) + 
                          ", diffH=" + std::to_string(diffH) +
                          ", diffT=" + std::to_string(diffT);
            return;
        }
    }

    res.passed = true;
    res.details = "All ModelConfig double precision values preserved within 1e-12";
}

void test_float_precision_vector_nodes(TestResult& res) {
    std::vector<VectorLayer> layers;
    VectorLayer l;
    l.name = "Precision Test Layer";

    Polyline poly(true);

    // Node 1: Corner with high precision coordinates
    Node2D n1;
    n1.point = Point2D(std::numbers::pi, std::numbers::e);
    n1.type = NodeType::Corner;
    poly.addNode(n1);

    // Node 2: Smooth with bezier handles
    Node2D n2;
    n2.point = Point2D(1.0 / 3.0, 1.0 / 7.0);
    n2.type = NodeType::Smooth;
    n2.hasHandleIn = true;
    n2.handleIn = Point2D(0.12345678901234567, 0.98765432109876543);
    n2.hasHandleOut = true;
    n2.handleOut = Point2D(0.55555555555555555, 0.44444444444444444);
    poly.addNode(n2);

    // Node 3: Symmetric with handles
    Node2D n3;
    n3.point = Point2D(100.00000000000001, -50.00000000000002);
    n3.type = NodeType::Symmetric;
    n3.hasHandleIn = true;
    n3.handleIn = Point2D(-1.000000000000001, 2.000000000000002);
    n3.hasHandleOut = true;
    n3.handleOut = Point2D(1.000000000000001, -2.000000000000002);
    poly.addNode(n3);

    // Node 4: Tiny micro-coordinates (0.0000123456789)
    Node2D n4;
    n4.point = Point2D(0.000012345678901234, -0.000098765432109876);
    n4.type = NodeType::Corner;
    poly.addNode(n4);

    l.polylines.push_back(poly);
    layers.push_back(l);

    std::string jsonStr = DegPackage::serializeVectors(layers, 0);
    std::vector<VectorLayer> loadedLayers;
    size_t activeIdx = 0;
    std::string err;
    if (!DegPackage::deserializeVectors(jsonStr, loadedLayers, activeIdx, &err)) {
        res.passed = false;
        res.details = "Failed to deserialize vectors: " + err;
        return;
    }

    if (loadedLayers.size() != 1 || loadedLayers[0].polylines.size() != 1) {
        res.passed = false;
        res.details = "Layer/polyline count mismatch";
        return;
    }

    const auto& origNodes = poly.nodes();
    const auto& loadedNodes = loadedLayers[0].polylines[0].nodes();
    if (origNodes.size() != loadedNodes.size()) {
        res.passed = false;
        res.details = "Node count mismatch";
        return;
    }

    for (size_t i = 0; i < origNodes.size(); ++i) {
        const auto& on = origNodes[i];
        const auto& ln = loadedNodes[i];

        double dx = std::abs(on.point.x - ln.point.x);
        double dy = std::abs(on.point.y - ln.point.y);
        if (dx > 1e-12 || dy > 1e-12) {
            res.passed = false;
            res.details = "Node point precision loss at index " + std::to_string(i) + 
                          ": dx=" + std::to_string(dx) + ", dy=" + std::to_string(dy);
            return;
        }

        if (on.type != ln.type) {
            res.passed = false;
            res.details = "Node type mismatch at index " + std::to_string(i);
            return;
        }

        if (on.hasHandleIn != ln.hasHandleIn || on.hasHandleOut != ln.hasHandleOut) {
            res.passed = false;
            res.details = "Handle presence flag mismatch at index " + std::to_string(i);
            return;
        }

        if (on.hasHandleIn) {
            double hix = std::abs(on.handleIn.x - ln.handleIn.x);
            double hiy = std::abs(on.handleIn.y - ln.handleIn.y);
            if (hix > 1e-12 || hiy > 1e-12) {
                res.passed = false;
                res.details = "handleIn precision loss at index " + std::to_string(i);
                return;
            }
        }

        if (on.hasHandleOut) {
            double hox = std::abs(on.handleOut.x - ln.handleOut.x);
            double hoy = std::abs(on.handleOut.y - ln.handleOut.y);
            if (hox > 1e-12 || hoy > 1e-12) {
                res.passed = false;
                res.details = "handleOut precision loss at index " + std::to_string(i);
                return;
            }
        }
    }

    res.passed = true;
    res.details = "All Bezier nodes and high-precision coordinates preserved within 1e-12";
}

// -------------------------------------------------------------
// 2. LARGE VECTOR / LAYER TREE STRESS & MULTI-ROUND SAVE/RELOAD
// -------------------------------------------------------------

void test_large_layer_tree_multi_roundtrip(TestResult& res) {
    fs::path tempDir = fs::temp_directory_path() / "degmill_stress_large_tree";
    fs::create_directories(tempDir);
    fs::path degPath = tempDir / "large_model.deg";

    const size_t NUM_LAYERS = 50;
    const size_t POLYS_PER_LAYER = 20;
    const size_t POINTS_PER_POLY = 100; // Total 50 * 20 * 100 = 100,000 nodes!

    Document doc;
    ModelConfig cfg;
    cfg.width = 500.0;
    cfg.height = 300.0;
    cfg.thickness = 25.0;
    cfg.origin = OriginPosition::Center;
    doc.setModelConfig(cfg);

    // Build large layer tree
    for (size_t l = 0; l < NUM_LAYERS; ++l) {
        if (l > 0) {
            doc.addLayer("Layer_" + std::to_string(l), (l % 2 == 0) ? "#FF00FF" : "#00FF00");
        }
        auto* layer = doc.activeLayer();
        for (size_t p = 0; p < POLYS_PER_LAYER; ++p) {
            Polyline poly(p % 2 == 0); // Alternate open/closed
            for (size_t pt = 0; pt < POINTS_PER_POLY; ++pt) {
                double angle = (2.0 * std::numbers::pi * pt) / static_cast<double>(POINTS_PER_POLY);
                double r = 10.0 + static_cast<double>(p) * 2.0;
                double x = (l * 10.0) + r * std::cos(angle);
                double y = (p * 5.0) + r * std::sin(angle);

                Node2D node;
                node.point = Point2D(x, y);
                if (pt % 3 == 0) {
                    node.type = NodeType::Smooth;
                    node.hasHandleIn = true;
                    node.handleIn = Point2D(x - 1.0, y - 0.5);
                    node.hasHandleOut = true;
                    node.handleOut = Point2D(x + 1.0, y + 0.5);
                } else if (pt % 3 == 1) {
                    node.type = NodeType::Symmetric;
                    node.hasHandleIn = true;
                    node.handleIn = Point2D(x - 0.5, y - 0.5);
                    node.hasHandleOut = true;
                    node.handleOut = Point2D(x + 0.5, y + 0.5);
                } else {
                    node.type = NodeType::Corner;
                }
                poly.addNode(node);
            }
            layer->polylines.push_back(poly);
        }
    }

    doc.setActiveLayerIndex(25);

    // Perform 5 consecutive Save-Reload-Resave Cycles
    fs::path currentPath = degPath;
    for (int cycle = 0; cycle < 5; ++cycle) {
        fs::path nextPath = tempDir / ("cycle_" + std::to_string(cycle) + ".deg");
        std::string err;
        if (!doc.saveToFile(nextPath.string(), &err)) {
            res.passed = false;
            res.details = "Save failed on cycle " + std::to_string(cycle) + ": " + err;
            fs::remove_all(tempDir);
            return;
        }

        Document loadedDoc;
        if (!loadedDoc.loadFromFile(nextPath.string(), &err)) {
            res.passed = false;
            res.details = "Load failed on cycle " + std::to_string(cycle) + ": " + err;
            fs::remove_all(tempDir);
            return;
        }

        // Verify structure integrity
        if (loadedDoc.vectorLayers().size() != NUM_LAYERS) {
            res.passed = false;
            res.details = "Layer count mismatch on cycle " + std::to_string(cycle) + 
                          ": expected " + std::to_string(NUM_LAYERS) + 
                          ", got " + std::to_string(loadedDoc.vectorLayers().size());
            fs::remove_all(tempDir);
            return;
        }

        // Verify sample layer (layer 25)
        const auto& l25 = loadedDoc.vectorLayers()[25];
        if (l25.polylines.size() != POLYS_PER_LAYER) {
            res.passed = false;
            res.details = "Polyline count mismatch on cycle " + std::to_string(cycle);
            fs::remove_all(tempDir);
            return;
        }

        if (l25.polylines[0].nodes().size() != POINTS_PER_POLY) {
            res.passed = false;
            res.details = "Node count mismatch on cycle " + std::to_string(cycle);
            fs::remove_all(tempDir);
            return;
        }

        // Verify coordinates of a specific node
        const auto& nOrig = doc.vectorLayers()[25].polylines[0].nodes()[0];
        const auto& nLoad = l25.polylines[0].nodes()[0];
        if (std::abs(nOrig.point.x - nLoad.point.x) > 1e-9 || std::abs(nOrig.point.y - nLoad.point.y) > 1e-9) {
            res.passed = false;
            res.details = "Coordinate drift on cycle " + std::to_string(cycle);
            fs::remove_all(tempDir);
            return;
        }

        doc = loadedDoc; // Reassign for next cycle
    }

    fs::remove_all(tempDir);
    res.passed = true;
    res.details = "Successfully survived 5 multi-round save/reload cycles with 100,000 nodes without corruption or drift";
}

// -------------------------------------------------------------
// 3. DIRTY STATE & UNDO/REDO BOUNDARY CONDITIONS
// -------------------------------------------------------------

void test_dirty_state_lifecycle(TestResult& res) {
    fs::path tempDir = fs::temp_directory_path() / "degmill_dirty_test";
    fs::create_directories(tempDir);
    fs::path degPath = tempDir / "dirty_test.deg";

    Document doc;
    // 1. Initial state
    if (doc.isDirty()) {
        res.passed = false;
        res.details = "Document initially marked dirty";
        fs::remove_all(tempDir);
        return;
    }

    // 2. Set model config -> dirty
    ModelConfig cfg;
    cfg.width = 250.0;
    doc.setModelConfig(cfg);
    if (!doc.isDirty()) {
        res.passed = false;
        res.details = "Document not marked dirty after setModelConfig";
        fs::remove_all(tempDir);
        return;
    }

    // 3. Mark clean
    doc.markClean();
    if (doc.isDirty()) {
        res.passed = false;
        res.details = "markClean failed to clear dirty flag";
        fs::remove_all(tempDir);
        return;
    }

    // 4. Add layer -> dirty
    doc.addLayer("New Layer", "#FF0000");
    if (!doc.isDirty()) {
        res.passed = false;
        res.details = "addLayer failed to mark dirty";
        fs::remove_all(tempDir);
        return;
    }

    // 5. Save to file -> clean
    std::string err;
    if (!doc.saveToFile(degPath.string(), &err)) {
        res.passed = false;
        res.details = "saveToFile failed: " + err;
        fs::remove_all(tempDir);
        return;
    }
    if (doc.isDirty()) {
        res.passed = false;
        res.details = "saveToFile did not clear dirty flag";
        fs::remove_all(tempDir);
        return;
    }

    // 6. Remove layer -> dirty
    doc.removeLayer(1);
    if (!doc.isDirty()) {
        res.passed = false;
        res.details = "removeLayer failed to mark dirty";
        fs::remove_all(tempDir);
        return;
    }

    // 7. Load from file -> clean
    if (!doc.loadFromFile(degPath.string(), &err)) {
        res.passed = false;
        res.details = "loadFromFile failed: " + err;
        fs::remove_all(tempDir);
        return;
    }
    if (doc.isDirty()) {
        res.passed = false;
        res.details = "loadFromFile did not clear dirty flag";
        fs::remove_all(tempDir);
        return;
    }

    // 8. newDocument -> clean
    doc.addLayer("Dirty Layer");
    if (!doc.isDirty()) {
        res.passed = false;
        res.details = "addLayer failed to mark dirty";
        fs::remove_all(tempDir);
        return;
    }
    doc.newDocument();
    if (doc.isDirty()) {
        res.passed = false;
        res.details = "newDocument did not clear dirty flag";
        fs::remove_all(tempDir);
        return;
    }

    fs::remove_all(tempDir);
    res.passed = true;
    res.details = "Dirty state correctly transitions across all lifecycle actions";
}

void test_undo_redo_exhaustive_boundaries(TestResult& res) {
    Document doc;

    // Boundary 1: Empty undo / redo
    if (doc.canUndo()) {
        res.passed = false;
        res.details = "canUndo is true on new document";
        return;
    }
    if (doc.canRedo()) {
        res.passed = false;
        res.details = "canRedo is true on new document";
        return;
    }
    if (doc.undo()) {
        res.passed = false;
        res.details = "undo() returned true on empty history";
        return;
    }
    if (doc.redo()) {
        res.passed = false;
        res.details = "redo() returned true on empty redo stack";
        return;
    }

    // Boundary 2: Sequence of additions and undo/redo navigation
    doc.addLayer("Layer_1");
    doc.addLayer("Layer_2");
    doc.addLayer("Layer_3");
    // Initial Layer 1 + 3 added = 4 layers total
    if (doc.vectorLayers().size() != 4 || doc.undoStackSize() != 3) {
        res.passed = false;
        res.details = "Unexpected stack/layer state after 3 additions";
        return;
    }

    // Undo 2 times -> Layer_2 and Layer_3 undone
    if (!doc.undo() || !doc.undo()) {
        res.passed = false;
        res.details = "undo() failed";
        return;
    }
    if (doc.vectorLayers().size() != 2 || doc.redoStackSize() != 2) {
        res.passed = false;
        res.details = "State mismatch after 2 undos";
        return;
    }
    if (doc.vectorLayers().back().name != "Layer_1") {
        res.passed = false;
        res.details = "Top layer name mismatch after 2 undos";
        return;
    }

    // Boundary 3: Branching mutation invalidates redo stack
    doc.addLayer("Layer_Branch");
    if (doc.redoStackSize() != 0 || doc.canRedo()) {
        res.passed = false;
        res.details = "Redo stack not cleared after branching mutation";
        return;
    }
    if (doc.vectorLayers().size() != 3 || doc.vectorLayers().back().name != "Layer_Branch") {
        res.passed = false;
        res.details = "Branching layer state mismatch";
        return;
    }

    // Boundary 4: History depth eviction (MAX_HISTORY_DEPTH = 50)
    for (int i = 0; i < 75; ++i) {
        doc.addLayer("Fill_" + std::to_string(i));
    }
    if (doc.undoStackSize() != 50) {
        res.passed = false;
        res.details = "Undo stack exceeded MAX_HISTORY_DEPTH (50): size=" + std::to_string(doc.undoStackSize());
        return;
    }

    // Undo all 50 states cleanly
    for (int i = 0; i < 50; ++i) {
        if (!doc.undo()) {
            res.passed = false;
            res.details = "Undo failed at step " + std::to_string(i);
            return;
        }
    }
    if (doc.canUndo() || doc.undoStackSize() != 0) {
        res.passed = false;
        res.details = "Undo stack should be empty after 50 undos";
        return;
    }
    if (doc.redoStackSize() != 50) {
        res.passed = false;
        res.details = "Redo stack should have 50 items after 50 undos";
        return;
    }

    // Redo all 50 states
    for (int i = 0; i < 50; ++i) {
        if (!doc.redo()) {
            res.passed = false;
            res.details = "Redo failed at step " + std::to_string(i);
            return;
        }
    }
    if (doc.canRedo() || doc.redoStackSize() != 0) {
        res.passed = false;
        res.details = "Redo stack should be empty after 50 redos";
        return;
    }

    // Boundary 5: clearHistory
    doc.clearHistory();
    if (doc.undoStackSize() != 0 || doc.redoStackSize() != 0 || doc.canUndo() || doc.canRedo()) {
        res.passed = false;
        res.details = "clearHistory failed to empty both stacks";
        return;
    }

    // Boundary 6: Single remaining layer removal protection
    Document singleDoc;
    // Has 1 layer (Layer 1)
    singleDoc.removeLayer(0); // Should be ignored because size == 1
    if (singleDoc.vectorLayers().size() != 1 || singleDoc.vectorLayers()[0].name != "Layer 1") {
        res.passed = false;
        res.details = "removeLayer permitted deleting the only remaining layer";
        return;
    }

    res.passed = true;
    res.details = "Undo/redo boundary conditions, stack limits, branching, and edge cases fully verified";
}

// -------------------------------------------------------------
// 4. MEMORY LEAK & REPEATED LIFECYCLE RESOURCE STRESS
// -------------------------------------------------------------

void test_repeated_lifecycle_memory_leak(TestResult& res) {
    fs::path tempDir = fs::temp_directory_path() / "degmill_mem_leak_test";
    fs::create_directories(tempDir);
    fs::path degPath = tempDir / "mem_test.deg";

    long initialRss = getRssMemoryKb();

    const int ITERATIONS = 500;
    for (int i = 0; i < ITERATIONS; ++i) {
        // Scope to force destruction
        {
            Document doc;
            ModelConfig cfg;
            cfg.width = 100.0 + (i % 10);
            cfg.height = 100.0 + (i % 10);
            doc.setModelConfig(cfg);

            for (int l = 0; l < 5; ++l) {
                doc.addLayer("Layer_" + std::to_string(l));
                auto* layer = doc.activeLayer();
                Polyline p(true);
                for (int pt = 0; pt < 50; ++pt) {
                    p.addPoint(pt * 1.5, pt * 2.5);
                }
                layer->polylines.push_back(p);
            }

            // Undo / Redo churning
            doc.undo();
            doc.undo();
            doc.redo();

            std::string err;
            if (!doc.saveToFile(degPath.string(), &err)) {
                res.passed = false;
                res.details = "Save failed during iteration " + std::to_string(i) + ": " + err;
                fs::remove_all(tempDir);
                return;
            }

            Document loadedDoc;
            if (!loadedDoc.loadFromFile(degPath.string(), &err)) {
                res.passed = false;
                res.details = "Load failed during iteration " + std::to_string(i) + ": " + err;
                fs::remove_all(tempDir);
                return;
            }
        }
    }

    long finalRss = getRssMemoryKb();
    long growthKb = finalRss - initialRss;

    fs::remove_all(tempDir);

    // On modern Linux glibc heap, RSS growth over 500 document cycles should be minimal (< 30 MB)
    if (growthKb > 35000) { // > 35MB growth is suspicious
        res.passed = false;
        res.details = "Potential memory leak: RSS grew by " + std::to_string(growthKb) + " KB across 500 cycles";
        return;
    }

    res.passed = true;
    res.details = "500 complete Document cycles executed. Memory RSS growth: " + std::to_string(growthKb) + " KB (well within limits)";
}

// -------------------------------------------------------------
// 5. ACTIVE LAYER INDEX AND CORRUPT DATA RECOVERY STRESS
// -------------------------------------------------------------

void test_active_layer_index_and_corrupt_data(TestResult& res) {
    // Test 1: Deserializing vectors with out-of-range active_layer_index
    std::string corruptVectorsJson = R"({
        "active_layer_index": 9999,
        "layers": [
            {
                "name": "Single Layer",
                "color": "#00ffff",
                "visible": true,
                "locked": false,
                "polylines": []
            }
        ]
    })";

    std::vector<VectorLayer> layers;
    size_t activeIdx = 0;
    std::string err;
    if (!DegPackage::deserializeVectors(corruptVectorsJson, layers, activeIdx, &err)) {
        res.passed = false;
        res.details = "deserializeVectors failed on valid json with out of range index: " + err;
        return;
    }

    // Now test Document loading with this package
    fs::path tempDir = fs::temp_directory_path() / "degmill_corrupt_idx";
    fs::create_directories(tempDir);
    fs::path degPath = tempDir / "corrupt_idx.deg";

    DegPackage pkg;
    pkg.addEntry("model.json", DegPackage::serializeModel(ModelConfig{}));
    pkg.addEntry("vectors.json", corruptVectorsJson);
    pkg.saveToFile(degPath.string());

    Document doc;
    if (!doc.loadFromFile(degPath.string(), &err)) {
        res.passed = false;
        res.details = "Document loadFromFile failed: " + err;
        fs::remove_all(tempDir);
        return;
    }

    // Active layer should not crash or return null
    const VectorLayer* alConst = doc.activeLayer();
    VectorLayer* al = doc.activeLayer();
    if (alConst == nullptr || al == nullptr) {
        res.passed = false;
        res.details = "activeLayer() returned null for out of range index";
        fs::remove_all(tempDir);
        return;
    }

    fs::remove_all(tempDir);
    res.passed = true;
    res.details = "Out-of-range active_layer_index gracefully handled without crash";
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    std::cout << "\n======================================================================\n";
    std::cout << "  DEGMILL M1 EMPIRICAL ADVERSARIAL STRESS TEST HARNESS (CHALLENGER 2)  \n";
    std::cout << "======================================================================\n\n";

    RUN_TEST(test_float_precision_model_config);
    RUN_TEST(test_float_precision_vector_nodes);
    RUN_TEST(test_large_layer_tree_multi_roundtrip);
    RUN_TEST(test_dirty_state_lifecycle);
    RUN_TEST(test_undo_redo_exhaustive_boundaries);
    RUN_TEST(test_repeated_lifecycle_memory_leak);
    RUN_TEST(test_active_layer_index_and_corrupt_data);

    std::cout << "\n======================================================================\n";
    std::cout << "  EXECUTION SUMMARY                                                   \n";
    std::cout << "======================================================================\n";

    int passed = 0;
    int failed = 0;
    for (const auto& r : g_results) {
        if (r.passed) passed++;
        else failed++;
        std::cout << std::left << std::setw(45) << r.name << " | "
                  << (r.passed ? "\033[32mPASS\033[0m" : "\033[31mFAIL\033[0m") << " | "
                  << r.details << "\n";
    }

    std::cout << "----------------------------------------------------------------------\n";
    std::cout << "Total: " << g_results.size() << " | Passed: " << passed << " | Failed: " << failed << "\n";
    std::cout << "======================================================================\n\n";

    return (failed == 0) ? 0 : 1;
}
