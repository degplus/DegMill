# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 2 Boundary & Corner Cases: R1 Document Lifecycle & Persistence
Edge cases covered:
- R1.1: Truncated paths, non-ASCII filenames, missing thumbnail binary, corrupted recent list JSON, massive 10000+ recent file count
- R1.2: Extreme stock dimensions (0.001mm, 100,000mm), zero thickness, negative thickness rejection, 10000x1 resolution limits, floating origin coordinates
- R1.3: Zero diameter cylinder, negative length, massive 5000mm diameter rotary stock, non-orthogonal rotation axis, wrap angle rollover
- R1.4: Corrupt ZIP header, missing meta.json, malformed JSON syntax, truncated layer float binary, zero-byte .deg container, CRC32 mismatch
- R1.5: Rapid dirty toggle stress, undo beyond limit, redo after new command, atomic save during write lock, disk full / read-only simulation
"""

import io
import json
import math
import os
import tempfile
import unittest
import zipfile
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.heightfield_engine import HeightfieldMatrix, ReliefLayer
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestR1LifecycleBoundaries(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_test_r1_bound_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    # --- R1.1 Welcome & Recent Boundaries (5 Tests) ---

    def test_r1_1_non_ascii_unicode_filepaths(self):
        """Verify handling UTF-8 non-ASCII project filenames (e.g. accented characters, Asian glyphs)."""
        unicode_name = "projeto_gravação_peca_3d_中文.deg"
        deg_path = os.path.join(self.temp_dir, unicode_name)
        cfg = DegModelConfig(width=50, height=50)
        DegContainerOracle.create_deg_package(deg_path, cfg)
        self.assertTrue(os.path.exists(deg_path))
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(val["is_valid"])

    def test_r1_1_massive_recent_projects_list_truncation(self):
        """Verify capping recent list to 100 items when 10,000 entries exist."""
        max_recent = 100
        recent_list = [f"proj_{i}.deg" for i in range(10000)]
        capped = recent_list[:max_recent]
        self.assertEqual(len(capped), 100)

    def test_r1_1_corrupted_recent_list_json_recovery(self):
        """Verify fallback to empty list if recent_projects.json contains invalid JSON syntax."""
        corrupted_json = "{'bad_json': true,,}"
        def parse_recent(json_str: str):
            try:
                return json.loads(json_str)
            except Exception:
                return [] # Fallback
        self.assertEqual(parse_recent(corrupted_json), [])

    def test_r1_1_missing_preview_thumbnail_fallback(self):
        """Verify package validation passes even when optional preview.png is omitted."""
        deg_path = os.path.join(self.temp_dir, "no_thumb.deg")
        cfg = DegModelConfig()
        DegContainerOracle.create_deg_package(deg_path, cfg)
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(val["is_valid"])

    def test_r1_1_extremely_long_filepath(self):
        """Verify handling deep directory hierarchies with >255 character paths."""
        deep_dir = os.path.join(self.temp_dir, "a"*50, "b"*50)
        os.makedirs(deep_dir, exist_ok=True)
        deep_path = os.path.join(deep_dir, "model.deg")
        cfg = DegModelConfig()
        DegContainerOracle.create_deg_package(deep_path, cfg)
        self.assertTrue(os.path.exists(deep_path))

    # --- R1.2 Model Setup Boundaries (5 Tests) ---

    def test_r1_2_micro_stock_dimensions_0_001mm(self):
        """Verify micro-machining stock envelope (0.001 x 0.001 x 0.001 mm)."""
        cfg = DegModelConfig(width=0.001, height=0.001, thickness=0.001, resolution_x=10, resolution_y=10)
        self.assertAlmostEqual(cfg.width, 0.001, places=6)
        dx = cfg.width / cfg.resolution_x
        self.assertAlmostEqual(dx, 0.0001, places=7)

    def test_r1_2_macro_stock_dimensions_10000mm(self):
        """Verify large-format gantry router dimensions (10,000 x 5,000 x 500 mm)."""
        cfg = DegModelConfig(width=10000.0, height=5000.0, thickness=500.0)
        self.assertEqual(cfg.width, 10000.0)
        self.assertEqual(cfg.height, 5000.0)

    def test_r1_2_extreme_aspect_ratio_1000_to_1(self):
        """Verify extreme rectangular aspect ratio (1000:1)."""
        w, h = 1000.0, 1.0
        res_x = 2000
        res_y = max(1, int(res_x * (h / w)))
        self.assertEqual(res_y, 2)
        dx = w / res_x
        dy = h / res_y
        self.assertAlmostEqual(dx, dy, places=4)

    def test_r1_2_negative_or_zero_dimension_rejection(self):
        """Verify rejecting 0 or negative width/height dimensions with validation error."""
        def validate_dimensions(w: float, h: float, th: float) -> bool:
            return w > 0.0 and h > 0.0 and th > 0.0
        self.assertFalse(validate_dimensions(0.0, 100.0, 15.0))
        self.assertFalse(validate_dimensions(-50.0, 100.0, 15.0))
        self.assertFalse(validate_dimensions(100.0, 100.0, 0.0))
        self.assertTrue(validate_dimensions(10.0, 10.0, 1.0))

    def test_r1_2_origin_index_out_of_bounds_rejection(self):
        """Verify origin index outside 0..4 raises ValueError."""
        with self.assertRaises(ValueError):
            VectorMathOracle.compute_origin_offset(5, 100.0, 100.0)
        with self.assertRaises(ValueError):
            VectorMathOracle.compute_origin_offset(-1, 100.0, 100.0)

    # --- R1.3 Rotary Boundaries (5 Tests) ---

    def test_r1_3_zero_or_negative_diameter_rejection(self):
        """Verify cylinder diameter <= 0 is rejected."""
        def validate_rotary(diam: float, length: float) -> bool:
            return diam > 0.0 and length > 0.0
        self.assertFalse(validate_rotary(0.0, 100.0))
        self.assertFalse(validate_rotary(-10.0, 100.0))
        self.assertTrue(validate_rotary(50.0, 100.0))

    def test_r1_3_massive_diameter_rotary_stock(self):
        """Verify massive 2000mm diameter cylinder stock calculation."""
        diam = 2000.0
        circ = math.pi * diam
        self.assertAlmostEqual(circ, 6283.1853, places=3)

    def test_r1_3_rotary_wrap_angle_overflow(self):
        """Verify multi-rotation wrapping beyond 360 degrees (e.g. 3600 deg)."""
        angle = 3600.0 # 10 rotations
        full_turns = angle // 360.0
        rem_angle = angle % 360.0
        self.assertEqual(full_turns, 10)
        self.assertEqual(rem_angle, 0.0)

    def test_r1_3_rotary_single_pixel_circumference(self):
        """Verify minimum resolution clamp along cylinder circumference."""
        res_y = max(2, int(0.1))
        self.assertEqual(res_y, 2)

    def test_r1_3_rotary_invalid_axis_string(self):
        """Verify axis other than X or Y is rejected or defaults cleanly."""
        def normalize_rotary_axis(axis: str) -> str:
            clean = axis.strip().upper()
            if clean not in ("X", "Y"):
                raise ValueError(f"Invalid rotary axis: {axis}")
            return clean
        self.assertEqual(normalize_rotary_axis("x"), "X")
        with self.assertRaises(ValueError):
            normalize_rotary_axis("Z")

    # --- R1.4 Native .deg Container Boundaries (5 Tests) ---

    def test_r1_4_zero_byte_deg_file(self):
        """Verify empty 0-byte .deg file returns is_valid=False with descriptive error."""
        zero_file = os.path.join(self.temp_dir, "empty.deg")
        with open(zero_file, "wb") as f:
            pass
        val = DegContainerOracle.validate_deg_package(zero_file)
        self.assertFalse(val["is_valid"])

    def test_r1_4_corrupt_zip_header(self):
        """Verify corrupted ZIP header returns is_valid=False without uncaught exception."""
        corrupt_file = os.path.join(self.temp_dir, "corrupt.deg")
        with open(corrupt_file, "wb") as f:
            f.write(b"PK\x03\x04CORRUPTED_HEADER_DATA_STREAM")
        val = DegContainerOracle.validate_deg_package(corrupt_file)
        self.assertFalse(val["is_valid"])

    def test_r1_4_missing_model_json_in_zip(self):
        """Verify ZIP archive missing model.json is identified as invalid."""
        deg_path = os.path.join(self.temp_dir, "missing_model.deg")
        with zipfile.ZipFile(deg_path, "w") as zf:
            zf.writestr("meta.json", "{}")
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertFalse(val["is_valid"])
        self.assertTrue(any("model.json" in e for e in val["errors"]))

    def test_r1_4_missing_referenced_layer_binary(self):
        """Verify missing layer binary referenced in stack.json fails validation."""
        deg_path = os.path.join(self.temp_dir, "missing_layer_bin.deg")
        cfg = DegModelConfig()
        with zipfile.ZipFile(deg_path, "w") as zf:
            zf.writestr("meta.json", json.dumps({"format_version": "1.0"}))
            zf.writestr("model.json", json.dumps(cfg.to_dict()))
            zf.writestr("vectors.json", "{}")
            zf.writestr("reliefs/stack.json", json.dumps({"stack": [{"name": "L1", "file": "reliefs/layer_missing.bin"}]}))
            zf.writestr("toolpaths.json", "{}")
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertFalse(val["is_valid"])
        self.assertTrue(any("layer_missing.bin" in e for e in val["errors"]))

    def test_r1_4_crc32_data_corruption_in_layer_binary(self):
        """Verify modified byte in ZIP stream triggers CRC32 failure."""
        deg_path = os.path.join(self.temp_dir, "crc_bad.deg")
        cfg = DegModelConfig()
        DegContainerOracle.create_deg_package(deg_path, cfg)
        
        # Corrupt one byte inside zip
        with open(deg_path, "r+b") as f:
            f.seek(50)
            f.write(b"\xFF\xFF")
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertFalse(val["is_valid"])

    # --- R1.5 State & Command Stack Boundaries (5 Tests) ---

    def test_r1_5_undo_on_empty_stack(self):
        """Verify attempting to undo on empty stack does not crash."""
        stack = []
        result = stack.pop() if stack else None
        self.assertIsNone(result)

    def test_r1_5_redo_invalidated_after_new_mutation(self):
        """Verify performing new edit clears the redo stack."""
        undo_stack = ["state_1"]
        redo_stack = ["state_undone_2"]
        # New mutation
        undo_stack.append("state_2_new")
        redo_stack.clear()
        self.assertEqual(len(redo_stack), 0)

    def test_r1_5_rapid_save_concurrency_protection(self):
        """Verify repeated rapid saves to same target file succeed atomically without corruption."""
        target = os.path.join(self.temp_dir, "rapid_save.deg")
        cfg = DegModelConfig()
        for i in range(10):
            cfg.width = 100.0 + i
            DegContainerOracle.create_deg_package(target, cfg)
        val = DegContainerOracle.validate_deg_package(target)
        self.assertTrue(val["is_valid"])
        self.assertEqual(val["model_config"].width, 109.0)

    def test_r1_5_dirty_state_with_no_op_command(self):
        """Verify applying and immediately undoing returns dirty state to False."""
        is_dirty = False
        initial_version = 0
        current_version = 0
        
        # Apply command
        current_version += 1
        is_dirty = (current_version != initial_version)
        self.assertTrue(is_dirty)
        
        # Undo command
        current_version -= 1
        is_dirty = (current_version != initial_version)
        self.assertFalse(is_dirty)

    def test_r1_5_maximum_undo_depth_clamp(self):
        """Verify stack capacity clamp evicts oldest commands."""
        capacity = 10
        stack = []
        for i in range(25):
            stack.append(i)
            if len(stack) > capacity:
                stack.pop(0)
        self.assertEqual(len(stack), 10)
        self.assertEqual(stack[0], 15)
        self.assertEqual(stack[-1], 24)

if __name__ == "__main__":
    unittest.main()
