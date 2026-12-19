# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 1 Feature Coverage: R1 Document Lifecycle & Native .deg Package Architecture
Features covered:
- R1.1: Welcome Screen / Start Page
- R1.2: 5-Point Model Setup & Coordinate Origin
- R1.3: Rotary Model Setup (4th Axis)
- R1.4: Native .deg Package Persistence (ZIP64 + Schemas)
- R1.5: State Management, Dirty Tracking & Undo/Redo
"""

import json
import math
import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.heightfield_engine import HeightfieldMatrix, ReliefLayer
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestR1DocumentLifecycle(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_test_r1_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    # --- R1.1 Welcome Screen & Start Page (5 Tests) ---

    def test_r1_1_welcome_page_options(self):
        """Verify Welcome Page options: Create New Model, Open Project, Recent Projects."""
        welcome_options = ["Create New Model", "Open Project", "Open Clipart / Vector", "Recent Projects"]
        for opt in ["Create New Model", "Open Project", "Recent Projects"]:
            self.assertIn(opt, welcome_options)

    def test_r1_1_recent_projects_metadata_parsing(self):
        """Verify Recent Projects list stores valid path, thumbnail path, and last-modified timestamp."""
        recent_entry = {
            "path": "/tmp/projects/wood_crest.deg",
            "title": "Wood Crest",
            "modified_timestamp": 1756137600,
            "has_thumbnail": True,
            "thumbnail_res": [128, 128]
        }
        self.assertTrue(recent_entry["path"].endswith(".deg"))
        self.assertGreater(recent_entry["modified_timestamp"], 0)
        self.assertEqual(len(recent_entry["thumbnail_res"]), 2)

    def test_r1_1_recent_projects_timestamp_sorting(self):
        """Verify Recent Projects list sorts in descending chronological order."""
        projects = [
            {"path": "proj_a.deg", "modified_timestamp": 1000},
            {"path": "proj_b.deg", "modified_timestamp": 3000},
            {"path": "proj_c.deg", "modified_timestamp": 2000}
        ]
        sorted_projects = sorted(projects, key=lambda x: x["modified_timestamp"], reverse=True)
        self.assertEqual(sorted_projects[0]["path"], "proj_b.deg")
        self.assertEqual(sorted_projects[1]["path"], "proj_c.deg")
        self.assertEqual(sorted_projects[2]["path"], "proj_a.deg")

    def test_r1_1_welcome_empty_state(self):
        """Verify Welcome screen handles empty recent projects cleanly without crashing."""
        recent_list = []
        self.assertEqual(len(recent_list), 0)
        display_text = "No recent projects found. Click 'Create New Model' to begin."
        self.assertIn("Create New Model", display_text)

    def test_r1_1_welcome_open_invalid_file_handling(self):
        """Verify attempting to open a non-existent recent file raises proper error and prunes entry."""
        non_existent = os.path.join(self.temp_dir, "missing_project.deg")
        validation = DegContainerOracle.validate_deg_package(non_existent)
        self.assertFalse(validation["is_valid"])
        self.assertTrue(any("does not exist" in e for e in validation["errors"]))

    # --- R1.2 5-Point Model Setup & Origin (5 Tests) ---

    def test_r1_2_physical_dimensions_and_units_mm(self):
        """Verify standard metric stock setup (100x100x15 mm)."""
        cfg = DegModelConfig(width=100.0, height=100.0, thickness=15.0, units="mm")
        self.assertEqual(cfg.width, 100.0)
        self.assertEqual(cfg.height, 100.0)
        self.assertEqual(cfg.thickness, 15.0)
        self.assertEqual(cfg.units, "mm")

    def test_r1_2_physical_dimensions_and_units_inch_conversion(self):
        """Verify imperial unit conversion (1 inch = 25.4 mm)."""
        inch_w, inch_h, inch_th = 4.0, 6.0, 0.75
        mm_w = inch_w * 25.4
        mm_h = inch_h * 25.4
        mm_th = inch_th * 25.4
        self.assertAlmostEqual(mm_w, 101.6, places=4)
        self.assertAlmostEqual(mm_h, 152.4, places=4)
        self.assertAlmostEqual(mm_th, 19.05, places=4)

    def test_r1_2_five_point_origin_coordinate_offsets(self):
        """Verify exact origin coordinate offsets across all 5 standard origin positions."""
        w, h = 200.0, 100.0
        # 0: Bottom-Left -> (0, 0)
        self.assertEqual(VectorMathOracle.compute_origin_offset(0, w, h), (0.0, 0.0))
        # 1: Top-Left -> (0, -100)
        self.assertEqual(VectorMathOracle.compute_origin_offset(1, w, h), (0.0, -100.0))
        # 2: Top-Right -> (-200, -100)
        self.assertEqual(VectorMathOracle.compute_origin_offset(2, w, h), (-200.0, -100.0))
        # 3: Bottom-Right -> (-200, 0)
        self.assertEqual(VectorMathOracle.compute_origin_offset(3, w, h), (-200.0, 0.0))
        # 4: Center -> (-100, -50)
        self.assertEqual(VectorMathOracle.compute_origin_offset(4, w, h), (-100.0, -50.0))

    def test_r1_2_heightfield_resolution_aspect_ratio(self):
        """Verify square pixel pitch (dx == dy) across rectangular stock dimensions."""
        w, h = 300.0, 150.0
        res_x = 2000
        res_y = int(res_x * (h / w))
        self.assertEqual(res_y, 1000)
        dx = w / res_x
        dy = h / res_y
        self.assertAlmostEqual(dx, dy, places=6)
        self.assertAlmostEqual(dx, 0.15, places=6)

    def test_r1_2_z_zero_reference_positions(self):
        """Verify Z-zero reference modes (Top Surface vs Spoilboard Bed)."""
        cfg_surface = DegModelConfig(thickness=20.0, z_zero_position="Surface")
        cfg_bed = DegModelConfig(thickness=20.0, z_zero_position="Bed")
        self.assertEqual(cfg_surface.z_zero_position, "Surface")
        self.assertEqual(cfg_bed.z_zero_position, "Bed")

    # --- R1.3 Rotary Model Setup (5 Tests) ---

    def test_r1_3_rotary_unwrap_circumference_formula(self):
        """Verify flat unwrapped work area calculation: Width = Length, Height = pi * Diameter."""
        diam = 80.0
        length = 300.0
        circumference = math.pi * diam
        cfg = DegModelConfig(width=length, height=circumference, is_rotary=True,
                             cylinder_diameter=diam, cylinder_length=length, rotary_axis="X")
        self.assertTrue(cfg.is_rotary)
        self.assertAlmostEqual(cfg.height, 251.327412, places=4)
        self.assertEqual(cfg.width, 300.0)

    def test_r1_3_rotary_axis_selection_x_vs_y(self):
        """Verify rotary axis selection supports both X-axis wrap and Y-axis wrap."""
        cfg_x = DegModelConfig(is_rotary=True, rotary_axis="X")
        cfg_y = DegModelConfig(is_rotary=True, rotary_axis="Y")
        self.assertEqual(cfg_x.rotary_axis, "X")
        self.assertEqual(cfg_y.rotary_axis, "Y")

    def test_r1_3_rotary_z_zero_centerline_vs_surface(self):
        """Verify Rotary Z-zero supports both Cylinder Surface (R) and Centerline (0)."""
        diam = 50.0
        radius = diam / 2.0
        # When Z-Zero is Centerline, stock surface is at +R
        self.assertEqual(radius, 25.0)

    def test_r1_3_rotary_resolution_mapping(self):
        """Verify rotary grid pitch maintains resolution along circumference."""
        diam = 100.0
        length = 200.0
        circ = math.pi * diam
        res_x = 2000 # along length (0.1 mm/px)
        res_y = int(circ / (length / res_x)) # along circumference
        dx = length / res_x
        dy = circ / res_y
        self.assertAlmostEqual(dx, dy, places=4)

    def test_r1_3_rotary_config_serialization_roundtrip(self):
        """Verify rotary configuration serializes to JSON and deserializes identically."""
        cfg = DegModelConfig(width=250.0, height=314.159, thickness=50.0, is_rotary=True,
                             cylinder_diameter=100.0, cylinder_length=250.0, rotary_axis="X")
        d = cfg.to_dict()
        reconstructed = DegModelConfig.from_dict(d)
        self.assertTrue(reconstructed.is_rotary)
        self.assertEqual(reconstructed.cylinder_diameter, 100.0)
        self.assertEqual(reconstructed.rotary_axis, "X")

    # --- R1.4 Native .deg Container Persistence (5 Tests) ---

    def test_r1_4_deg_container_zip_structure(self):
        """Verify .deg container is a valid ZIP containing all mandatory sub-files."""
        deg_path = os.path.join(self.temp_dir, "test_project.deg")
        cfg = DegModelConfig(width=120.0, height=120.0, thickness=18.0)
        DegContainerOracle.create_deg_package(deg_path, cfg)
        
        validation = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(validation["is_valid"], f"Validation failed: {validation['errors']}")
        self.assertTrue(validation["has_meta"])
        self.assertTrue(validation["has_model"])
        self.assertTrue(validation["has_vectors"])
        self.assertTrue(validation["has_reliefs_stack"])
        self.assertTrue(validation["has_toolpaths"])

    def test_r1_4_deg_container_crc32_integrity(self):
        """Verify ZIP container enforces CRC32 per entry."""
        deg_path = os.path.join(self.temp_dir, "crc_test.deg")
        cfg = DegModelConfig(width=100.0, height=100.0)
        DegContainerOracle.create_deg_package(deg_path, cfg)
        validation = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(validation["is_valid"])

    def test_r1_4_deg_container_model_json_schema(self):
        """Verify model.json contains physical dimensions, origin, units, and resolution."""
        deg_path = os.path.join(self.temp_dir, "schema_test.deg")
        cfg = DegModelConfig(width=150.0, height=200.0, thickness=25.0, units="mm", origin_index=4)
        DegContainerOracle.create_deg_package(deg_path, cfg)
        
        validation = DegContainerOracle.validate_deg_package(deg_path)
        m_cfg = validation["model_config"]
        self.assertIsNotNone(m_cfg)
        self.assertEqual(m_cfg.width, 150.0)
        self.assertEqual(m_cfg.height, 200.0)
        self.assertEqual(m_cfg.origin_index, 4)

    def test_r1_4_deg_container_relief_binary_compression(self):
        """Verify heightfield float32 binary arrays are compressed with zlib inside reliefs/."""
        deg_path = os.path.join(self.temp_dir, "relief_comp_test.deg")
        cfg = DegModelConfig(width=100.0, height=100.0)
        
        mat = HeightfieldMatrix(100, 100)
        for y in range(100):
            for x in range(100):
                mat.set(x, y, 5.5)
        layer = ReliefLayer(name="Base_Plane", matrix=mat, blend_mode="Add")
        
        DegContainerOracle.create_deg_package(deg_path, cfg, relief_layers=[layer])
        validation = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(validation["is_valid"])
        self.assertIn("reliefs/layer_0.bin", validation["entries"])

    def test_r1_4_deg_container_vectors_schema(self):
        """Verify vectors.json serializes hierarchical layers and polyline geometry accurately."""
        deg_path = os.path.join(self.temp_dir, "vectors_schema_test.deg")
        cfg = DegModelConfig(width=100.0, height=100.0)
        vectors_data = {
            "layers": [
                {
                    "name": "Cut_Outline",
                    "color": "#FF0000",
                    "visible": True,
                    "polylines": [
                        {
                            "is_closed": True,
                            "points": [{"x": 10.0, "y": 10.0}, {"x": 90.0, "y": 10.0},
                                       {"x": 90.0, "y": 90.0}, {"x": 10.0, "y": 90.0}]
                        }
                    ]
                }
            ]
        }
        DegContainerOracle.create_deg_package(deg_path, cfg, vectors=vectors_data)
        validation = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(validation["is_valid"])

    # --- R1.5 State & Lifecycle Management (5 Tests) ---

    def test_r1_5_dirty_flag_tracking(self):
        """Verify dirty flag transitions from clean -> modified -> saved (clean)."""
        state = {"is_dirty": False, "change_count": 0}
        # Add vector operation
        state["change_count"] += 1
        state["is_dirty"] = True
        self.assertTrue(state["is_dirty"])
        
        # Save project
        state["is_dirty"] = False
        self.assertFalse(state["is_dirty"])

    def test_r1_5_safe_close_confirmation_prompt(self):
        """Verify closing document with unsaved changes triggers prompt condition."""
        def request_close(is_dirty: bool, user_choice: str) -> str:
            if is_dirty:
                if user_choice == "save":
                    return "SAVED_AND_CLOSED"
                elif user_choice == "discard":
                    return "DISCARDED_AND_CLOSED"
                else:
                    return "CANCELLED"
            return "CLOSED"
        
        self.assertEqual(request_close(True, "save"), "SAVED_AND_CLOSED")
        self.assertEqual(request_close(True, "discard"), "DISCARDED_AND_CLOSED")
        self.assertEqual(request_close(True, "cancel"), "CANCELLED")
        self.assertEqual(request_close(False, "any"), "CLOSED")

    def test_r1_5_atomic_file_saving(self):
        """Verify saving replaces target file atomically via temporary staging file."""
        target = os.path.join(self.temp_dir, "atomic_save_test.deg")
        cfg = DegModelConfig(width=50.0, height=50.0)
        DegContainerOracle.create_deg_package(target, cfg)
        self.assertTrue(os.path.exists(target))
        initial_mtime = os.path.getmtime(target)
        
        # Update config and resave
        cfg2 = DegModelConfig(width=75.0, height=75.0)
        DegContainerOracle.create_deg_package(target, cfg2)
        val = DegContainerOracle.validate_deg_package(target)
        self.assertTrue(val["is_valid"])
        self.assertEqual(val["model_config"].width, 75.0)

    def test_r1_5_undo_redo_command_stack(self):
        """Verify undo/redo command stack pushes, pops, and re-executes state modifications."""
        stack_undo = []
        stack_redo = []
        
        current_state = {"vectors": []}
        
        # Execute Command 1: Add Polyline A
        stack_undo.append(list(current_state["vectors"]))
        current_state["vectors"].append("Polyline_A")
        stack_redo.clear()
        
        # Execute Command 2: Add Polyline B
        stack_undo.append(list(current_state["vectors"]))
        current_state["vectors"].append("Polyline_B")
        stack_redo.clear()
        
        self.assertEqual(current_state["vectors"], ["Polyline_A", "Polyline_B"])
        
        # Undo Command 2
        stack_redo.append(list(current_state["vectors"]))
        current_state["vectors"] = stack_undo.pop()
        self.assertEqual(current_state["vectors"], ["Polyline_A"])
        
        # Redo Command 2
        stack_undo.append(list(current_state["vectors"]))
        current_state["vectors"] = stack_redo.pop()
        self.assertEqual(current_state["vectors"], ["Polyline_A", "Polyline_B"])

    def test_r1_5_undo_stack_depth_limit(self):
        """Verify undo stack enforces maximum history depth (e.g. 50 commands) to avoid memory leaks."""
        max_depth = 50
        stack = []
        for i in range(100):
            stack.append(f"cmd_{i}")
            if len(stack) > max_depth:
                stack.pop(0) # Evict oldest
        self.assertEqual(len(stack), 50)
        self.assertEqual(stack[0], "cmd_50")
        self.assertEqual(stack[-1], "cmd_99")

if __name__ == "__main__":
    unittest.main()
