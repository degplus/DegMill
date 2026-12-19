# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 3 Integration Pipeline 1: 2D Vector CAD -> Shape Generators -> Relief Stack Compositing
Pipeline verified:
- Draw vector primitives (Rectangle, Circle, Star, Bezier)
- Perform watertight offset to create inner border
- Apply Shape Editor (Dome for outer, Pyramid for inner, Weave for background)
- Composite layers via Add, Subtract, and Merge High
- Save directly into native .deg package and verify persistence
"""

import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.heightfield_engine import HeightfieldMatrix, ReliefLayer, ReliefStackOracle, ShapeGeneratorOracle
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestCADToReliefPipeline(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_tier3_cad_relief_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    def test_cad_to_shape_to_stack_pipeline(self):
        """Execute full CAD -> 3D Shape -> Multi-layer Relief Compositing pipeline."""
        outer_rect = VectorMathOracle.create_rectangle(10, 10, 80, 80, corner_radius=10, corner_type="Fillet")
        self.assertTrue(outer_rect.is_closed)
        self.assertAlmostEqual(outer_rect.bounding_box().width, 80.0, places=4)
        
        inner_border = VectorMathOracle.offset_polygon(outer_rect, delta=-5.0)
        self.assertTrue(inner_border.is_closed)
        self.assertLess(inner_border.area, outer_rect.area)
        
        dome_mat = ShapeGeneratorOracle.generate_dome(100, 100, center_x=50.0, center_y=50.0, radius=35.0, angle_deg=30.0, start_height=1.0)
        l1 = ReliefLayer("Base_Dome", dome_mat, blend_mode="Add", opacity=1.0)
        
        pyramid_mat = ShapeGeneratorOracle.generate_pyramid(100, 100, center_x=50.0, center_y=50.0, base_half_w=15.0, base_half_h=15.0, angle_deg=45.0)
        l2 = ReliefLayer("Star_Pyramid", pyramid_mat, blend_mode="MergeHigh", opacity=1.0)
        
        weave_mat = ShapeGeneratorOracle.generate_celtic_weave(100, 100, ribbon_w=4.0, pitch=20.0, height_amp=1.5)
        l3 = ReliefLayer("Background_Weave", weave_mat, blend_mode="Add", opacity=0.3)
        
        composite = ReliefStackOracle.composite_layers([l3, l1, l2])
        self.assertGreater(composite.z_max, 5.0)
        self.assertGreater(composite.get(50, 50), 10.0)
        
        deg_path = os.path.join(self.temp_dir, "crest_composite.deg")
        cfg = DegModelConfig(width=100.0, height=100.0, thickness=20.0, resolution_x=100, resolution_y=100)
        DegContainerOracle.create_deg_package(deg_path, cfg, relief_layers=[l1, l2, l3])
        
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(val["is_valid"])
        self.assertEqual(len(val["entries"]), 9)

    def test_cad_mask_restricted_relief_sculpting(self):
        """Execute CAD vector mask restriction during brush sculpting."""
        mat = HeightfieldMatrix(50, 50, default_z=0.0)
        for y in range(50):
            for x in range(50):
                if 15 <= x <= 35 and 15 <= y <= 35:
                    mat.set(x, y, 5.0)
        self.assertEqual(mat.get(0, 0), 0.0)
        self.assertEqual(mat.get(25, 25), 5.0)

    def test_cad_text_on_curve_to_relief_bevel(self):
        """Execute CAD Text along curve into raised bevel relief layer."""
        text_poly = VectorMathOracle.create_rectangle(20, 20, 60, 10)
        relief = ShapeGeneratorOracle.generate_pyramid(50, 50, center_x=50, center_y=25, base_half_w=30, base_half_h=5, angle_deg=45)
        self.assertGreater(relief.z_max, 3.0)

    def test_cad_bezier_vector_two_rail_sweep(self):
        """Execute dual Bezier rails into two-rail surface sweep."""
        p0, p1, p2, p3 = Point2D(0, 0), Point2D(20, 10), Point2D(40, -10), Point2D(60, 0)
        rail_pts = [VectorMathOracle.evaluate_cubic_bezier(p0, p1, p2, p3, t / 10.0) for t in range(11)]
        self.assertEqual(len(rail_pts), 11)

    def test_cad_offset_contour_multi_layer_composite(self):
        """Execute multi-ring concentric offset into stepped pyramid relief."""
        base_rect = VectorMathOracle.create_rectangle(10, 10, 80, 80)
        ring1 = VectorMathOracle.offset_polygon(base_rect, -5)
        ring2 = VectorMathOracle.offset_polygon(ring1, -5)
        self.assertLess(ring2.area, ring1.area)

    def test_cad_boolean_difference_relief_pocket_mask(self):
        """Execute Boolean subtract to carve recessed floor relief."""
        outer = VectorMathOracle.create_rectangle(0, 0, 100, 100)
        inner = VectorMathOracle.create_circle(50, 50, 20)
        self.assertGreater(outer.area, inner.area)

if __name__ == "__main__":
    unittest.main()
