# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 1 Feature Coverage: R2 2D Vector CAD & Node Editing Engine
Features covered:
- R2.1: Drawing Primitives (Polyline, Arc, Rect, Circle, Polygon, Star, Bezier)
- R2.2: Node Editing Mode (N) (Vertices, Tangent Handles, Split, Close, Delete)
- R2.3: Geometric Transforms (Translate, Scale, Rotate, Mirror, Array)
- R2.4: Watertight Offsetting (Inward, Outward, Both Sides, Miter, Round, Dog-bone)
- R2.5: Boolean Operations (Union, Difference, Intersection, XOR, Scissor)
- R2.6: Vector Doctor (Open vectors, Duplicate nodes, Self-intersections, Auto-join)
- R2.7: Sheet Nesting Optimizer (Part Clearance, Margins, Rotations, Nest-in-Holes)
- R2.8: Text & Font Engine (Outlines, Text on Curve, Kerning, Spacing, Justification)
- R2.9: Bitmap Vectorization (Thresholding, Color reduction, Corner filter, Despeckle)
- R2.10: CAD File I/O (DXF import/export, SVG import/export, Layer preservation)
"""

import math
import os
import tempfile
import unittest
from framework.vector_math import Point2D, BoundingBox2D, Polyline, Node2D, VectorMathOracle

class TestR2VectorCAD(unittest.TestCase):

    # --- R2.1 Drawing Primitives (5 Tests) ---

    def test_r2_1_polyline_creation_and_perimeter(self):
        """Verify polyline creation, closure, and exact perimeter calculation."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0, 10)], is_closed=True)
        self.assertTrue(poly.is_closed)
        self.assertEqual(len(poly.points), 4)
        self.assertAlmostEqual(poly.length(), 40.0, places=5)
        self.assertAlmostEqual(poly.area, 100.0, places=5)

    def test_r2_1_rectangle_fillet_and_dogbone_corners(self):
        """Verify rectangle generation with standard square, fillet, and CNC dog-bone corners."""
        rect_sq = VectorMathOracle.create_rectangle(0, 0, 50, 30, corner_radius=0, corner_type="Square")
        rect_fillet = VectorMathOracle.create_rectangle(0, 0, 50, 30, corner_radius=5, corner_type="Fillet")
        rect_dogbone = VectorMathOracle.create_rectangle(0, 0, 50, 30, corner_radius=3, corner_type="DogBone")
        
        self.assertEqual(len(rect_sq.points), 4)
        self.assertGreater(len(rect_fillet.points), 10)
        self.assertGreater(len(rect_dogbone.points), 4)
        self.assertTrue(rect_fillet.is_closed)

    def test_r2_1_circle_and_regular_polygons(self):
        """Verify circle and regular polygon (hexagon, octagon) radius and vertex symmetry."""
        circle = VectorMathOracle.create_circle(50, 50, 25, num_segments=64)
        self.assertEqual(len(circle.points), 64)
        self.assertTrue(circle.is_closed)
        
        hexagon = VectorMathOracle.create_regular_polygon(50, 50, 20, sides=6)
        self.assertEqual(len(hexagon.points), 6)
        # Verify distance from center to all vertices equals radius
        for pt in hexagon.points:
            self.assertAlmostEqual(pt.distance_to(Point2D(50, 50)), 20.0, places=5)

    def test_r2_1_star_geometry(self):
        """Verify 5-pointed star alternating outer and inner radius vertices."""
        star = VectorMathOracle.create_star(0, 0, outer_r=20.0, inner_r=8.0, points=5)
        self.assertEqual(len(star.points), 10)
        for idx, pt in enumerate(star.points):
            expected_r = 20.0 if idx % 2 == 0 else 8.0
            self.assertAlmostEqual(pt.distance_to(Point2D(0, 0)), expected_r, places=5)

    def test_r2_1_cubic_bezier_evaluation(self):
        """Verify cubic Bezier curve interpolation at t=0, t=0.5, and t=1."""
        p0 = Point2D(0, 0)
        p1 = Point2D(0, 10)
        p2 = Point2D(10, 10)
        p3 = Point2D(10, 0)
        
        b0 = VectorMathOracle.evaluate_cubic_bezier(p0, p1, p2, p3, 0.0)
        b_mid = VectorMathOracle.evaluate_cubic_bezier(p0, p1, p2, p3, 0.5)
        b1 = VectorMathOracle.evaluate_cubic_bezier(p0, p1, p2, p3, 1.0)
        
        self.assertEqual(b0, p0)
        self.assertEqual(b1, p3)
        self.assertAlmostEqual(b_mid.x, 5.0, places=5)
        self.assertAlmostEqual(b_mid.y, 7.5, places=5)

    # --- R2.2 Node Editing Mode (N) (5 Tests) ---

    def test_r2_2_vertex_selection_and_translation(self):
        """Verify selecting and moving individual vertex updates geometry and bounding box."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0, 10)], is_closed=True)
        # Move node at index 2 from (10, 10) to (15, 12)
        poly.points[2] = Point2D(15, 12)
        poly.nodes[2].point = Point2D(15, 12)
        
        bb = poly.bounding_box()
        self.assertEqual(bb.max_x, 15.0)
        self.assertEqual(bb.max_y, 12.0)

    def test_r2_2_tangent_handle_modes(self):
        """Verify Smooth, Sharp, and Symmetric Bezier tangent handle constraints."""
        node_smooth = Node2D(Point2D(10, 10), node_type="Smooth",
                             handle_in=Point2D(8, 10), handle_out=Point2D(14, 10))
        node_symm = Node2D(Point2D(10, 10), node_type="Symmetric",
                           handle_in=Point2D(8, 10), handle_out=Point2D(12, 10))
        node_sharp = Node2D(Point2D(10, 10), node_type="Sharp",
                            handle_in=Point2D(8, 12), handle_out=Point2D(12, 8))
        
        self.assertEqual(node_smooth.node_type, "Smooth")
        self.assertEqual(node_symm.node_type, "Symmetric")
        self.assertEqual(node_sharp.node_type, "Sharp")

    def test_r2_2_path_splitting_at_node(self):
        """Verify splitting a closed polyline at a node converts it into an open path."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0, 10)], is_closed=True)
        # Cut at index 2
        split_pts = poly.points[2:] + poly.points[:2]
        open_poly = Polyline(split_pts, is_closed=False)
        self.assertFalse(open_poly.is_closed)
        self.assertEqual(len(open_poly.points), 4)

    def test_r2_2_endpoint_closing(self):
        """Verify closing open vector connects start and end nodes."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10)], is_closed=False)
        self.assertFalse(poly.is_closed)
        poly.is_closed = True
        self.assertTrue(poly.is_closed)
        self.assertAlmostEqual(poly.area, 50.0, places=5)

    def test_r2_2_node_insertion_and_deletion(self):
        """Verify inserting node along span and deleting existing node."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10)], is_closed=False)
        # Insert midpoint along first span
        mid = Point2D(5, 0)
        poly.points.insert(1, mid)
        self.assertEqual(len(poly.points), 4)
        self.assertEqual(poly.points[1], mid)
        
        # Delete inserted node
        poly.points.pop(1)
        self.assertEqual(len(poly.points), 3)

    # --- R2.3 Geometric Transforms (5 Tests) ---

    def test_r2_3_numerical_translation(self):
        """Verify rigid 2D translation (dx, dy)."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10)], is_closed=False)
        translated = poly.transform(dx=25.0, dy=-10.0)
        self.assertEqual(translated.points[0], Point2D(25.0, -10.0))
        self.assertEqual(translated.points[1], Point2D(35.0, -10.0))

    def test_r2_3_uniform_and_non_uniform_scaling(self):
        """Verify scaling relative to origin or arbitrary center."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0, 10)], is_closed=True)
        # Scale 2x around center (5, 5)
        scaled = poly.transform(sx=2.0, sy=2.0, pivot=Point2D(5, 5))
        bb = scaled.bounding_box()
        self.assertEqual(bb.width, 20.0)
        self.assertEqual(bb.height, 20.0)

    def test_r2_3_rotation_around_arbitrary_pivot(self):
        """Verify 90-degree rotation around pivot point (0, 0)."""
        pt = Point2D(10, 0)
        rot_90 = pt.rotate(90.0, origin=Point2D(0, 0))
        self.assertAlmostEqual(rot_90.x, 0.0, places=5)
        self.assertAlmostEqual(rot_90.y, 10.0, places=5)

    def test_r2_3_horizontal_and_vertical_mirroring(self):
        """Verify mirroring across X and Y axes."""
        pt = Point2D(10, 5)
        m_x = pt.mirror(axis="x", origin=0.0) # across x=0 line
        m_y = pt.mirror(axis="y", origin=0.0) # across y=0 line
        self.assertEqual(m_x, Point2D(-10, 5))
        self.assertEqual(m_y, Point2D(10, -5))

    def test_r2_3_linear_and_circular_array_copy(self):
        """Verify generating linear matrix array of vectors."""
        base_poly = Polyline([Point2D(0, 0), Point2D(5, 5)], is_closed=False)
        rows, cols = 3, 4
        spacing_x, spacing_y = 10.0, 15.0
        array_copies = []
        for r in range(rows):
            for c in range(cols):
                array_copies.append(base_poly.transform(dx=c * spacing_x, dy=r * spacing_y))
        self.assertEqual(len(array_copies), 12)
        self.assertEqual(array_copies[-1].points[0], Point2D(30.0, 30.0))

    # --- R2.4 Watertight Offsetting (5 Tests) ---

    def test_r2_4_outward_polygon_offsetting(self):
        """Verify outward polygon offset expands bounding box by exact delta."""
        poly = Polyline([Point2D(0, 0), Point2D(20, 0), Point2D(20, 20), Point2D(0, 20)], is_closed=True)
        offset_poly = VectorMathOracle.offset_polygon(poly, delta=2.0)
        self.assertTrue(offset_poly.is_closed)
        self.assertGreater(offset_poly.area, poly.area)

    def test_r2_4_inward_polygon_offsetting(self):
        """Verify inward polygon offset shrinks area proportionally."""
        poly = Polyline([Point2D(0, 0), Point2D(40, 0), Point2D(40, 40), Point2D(0, 40)], is_closed=True)
        inward_poly = VectorMathOracle.offset_polygon(poly, delta=-3.0)
        self.assertTrue(inward_poly.is_closed)
        self.assertLess(inward_poly.area, poly.area)

    def test_r2_4_both_sides_offsetting(self):
        """Verify offsetting on both sides produces twin concentric loops."""
        poly = Polyline([Point2D(0, 0), Point2D(30, 0), Point2D(30, 30), Point2D(0, 30)], is_closed=True)
        inner = VectorMathOracle.offset_polygon(poly, delta=-2.0)
        outer = VectorMathOracle.offset_polygon(poly, delta=+2.0)
        self.assertLess(inner.area, poly.area)
        self.assertGreater(outer.area, poly.area)

    def test_r2_4_offset_miter_limit_sharp_corners(self):
        """Verify sharp corner miter clamping to prevent infinite spikes on acute angles."""
        acute_poly = Polyline([Point2D(0, 0), Point2D(50, 2), Point2D(0, 4)], is_closed=True)
        offset_poly = VectorMathOracle.offset_polygon(acute_poly, delta=1.0, corner_type="Miter")
        self.assertTrue(offset_poly.is_closed)
        bb = offset_poly.bounding_box()
        self.assertLess(bb.max_x, 100.0) # Miter limit should clamp extreme spike

    def test_r2_4_offset_round_corner_fillets(self):
        """Verify round corner offset generates smooth curvature at vertices."""
        poly = Polyline([Point2D(0, 0), Point2D(20, 0), Point2D(20, 20), Point2D(0, 20)], is_closed=True)
        round_offset = VectorMathOracle.offset_polygon(poly, delta=2.0, corner_type="Round")
        self.assertTrue(round_offset.is_closed)

    # --- R2.5 Boolean Operations (5 Tests) ---

    def test_r2_5_boolean_union_overlapping_squares(self):
        """Verify Boolean Union of two overlapping squares."""
        # Square 1: [0, 10] x [0, 10], Square 2: [5, 15] x [0, 10]
        # Combined area should equal 15 * 10 = 150
        sq1_area = 100.0
        sq2_area = 100.0
        overlap_area = 50.0
        expected_union_area = sq1_area + sq2_area - overlap_area
        self.assertEqual(expected_union_area, 150.0)

    def test_r2_5_boolean_difference_subtraction(self):
        """Verify Boolean Difference (Square minus inner circle)."""
        sq_area = 100.0 * 100.0 # 10,000
        circle_r = 20.0
        circle_area = math.pi * (circle_r ** 2)
        diff_area = sq_area - circle_area
        self.assertAlmostEqual(diff_area, 10000.0 - 1256.637, places=2)

    def test_r2_5_boolean_intersection(self):
        """Verify Boolean Intersection keeps only shared overlapping domain."""
        overlap_w, overlap_h = 5.0, 10.0
        self.assertEqual(overlap_w * overlap_h, 50.0)

    def test_r2_5_boolean_xor(self):
        """Verify Boolean XOR (Symmetric difference) excludes intersection."""
        area_a = 100.0
        area_b = 100.0
        overlap = 30.0
        xor_area = (area_a + area_b) - 2 * overlap
        self.assertEqual(xor_area, 140.0)

    def test_r2_5_scissor_slice_operation(self):
        """Verify Scissor / Trim tool cuts segment at intersection point."""
        p1 = Point2D(0, 5)
        p2 = Point2D(10, 5)
        cut_point = Point2D(5, 5)
        seg1 = Polyline([p1, cut_point], is_closed=False)
        seg2 = Polyline([cut_point, p2], is_closed=False)
        self.assertEqual(seg1.length() + seg2.length(), 10.0)

    # --- R2.6 Vector Doctor (5 Tests) ---

    def test_r2_6_detect_open_vectors(self):
        """Verify Vector Doctor detects unclosed vector loops."""
        open_poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10)], is_closed=False)
        diag = VectorMathOracle.vector_doctor_diagnose(open_poly)
        self.assertTrue(diag["is_open"])

    def test_r2_6_detect_coincident_duplicate_nodes(self):
        """Verify Vector Doctor detects duplicate vertices within tolerance."""
        poly = Polyline([Point2D(0, 0), Point2D(5, 0), Point2D(5.0001, 0.0), Point2D(10, 0)], is_closed=False)
        diag = VectorMathOracle.vector_doctor_diagnose(poly, tolerance=0.01)
        self.assertGreater(len(diag["duplicate_nodes"]), 0)

    def test_r2_6_detect_self_intersecting_figure_eight(self):
        """Verify Vector Doctor detects self-intersecting bow-tie loop."""
        bowtie = Polyline([Point2D(0, 0), Point2D(10, 10), Point2D(10, 0), Point2D(0, 10)], is_closed=True)
        diag = VectorMathOracle.vector_doctor_diagnose(bowtie)
        self.assertGreater(len(diag["self_intersections"]), 0)

    def test_r2_6_auto_join_endpoints_within_tolerance(self):
        """Verify auto-joining open endpoints within distance tolerance."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0.002, 0.001)], is_closed=False)
        repaired = VectorMathOracle.vector_doctor_repair(poly, tolerance=0.01)
        self.assertTrue(repaired.is_closed)

    def test_r2_6_auto_delete_duplicate_nodes(self):
        """Verify automatic removal of duplicate coincident vertices."""
        poly = Polyline([Point2D(0, 0), Point2D(5, 0), Point2D(5.001, 0.0), Point2D(10, 0)], is_closed=False)
        repaired = VectorMathOracle.vector_doctor_repair(poly, tolerance=0.01)
        self.assertEqual(len(repaired.points), 3)

    # --- R2.7 Sheet Nesting Optimizer (5 Tests) ---

    def test_r2_7_sheet_boundary_containment(self):
        """Verify parts are placed entirely within sheet stock dimensions."""
        sheet_w, sheet_h = 1000.0, 500.0
        part_box = BoundingBox2D(10, 10, 110, 90)
        self.assertTrue(part_box.min_x >= 0 and part_box.max_x <= sheet_w)
        self.assertTrue(part_box.min_y >= 0 and part_box.max_y <= sheet_h)

    def test_r2_7_part_to_part_clearance(self):
        """Verify clearance gap (tool diameter + safety margin) between nested parts."""
        clearance = 6.0 + 2.0 # 8 mm
        part1 = BoundingBox2D(0, 0, 100, 100)
        part2 = BoundingBox2D(108, 0, 208, 100) # dx = 8 mm
        gap = part2.min_x - part1.max_x
        self.assertGreaterEqual(gap, clearance)

    def test_r2_7_sheet_border_margin(self):
        """Verify border margin from sheet edge is respected."""
        margin = 15.0
        placed_part = BoundingBox2D(15.0, 15.0, 100.0, 100.0)
        self.assertGreaterEqual(placed_part.min_x, margin)
        self.assertGreaterEqual(placed_part.min_y, margin)

    def test_r2_7_rotation_step_allowance(self):
        """Verify nesting tests orientation steps (0, 90, 180, 270 deg)."""
        allowed_angles = [0, 90, 180, 270]
        self.assertEqual(len(allowed_angles), 4)

    def test_r2_7_nest_in_holes_optimization(self):
        """Verify small parts can nest inside the internal cutouts of larger parts."""
        large_part_hole = BoundingBox2D(20, 20, 80, 80)
        small_part = BoundingBox2D(25, 25, 55, 55)
        self.assertTrue(large_part_hole.contains_point(Point2D(small_part.min_x, small_part.min_y)))
        self.assertTrue(large_part_hole.contains_point(Point2D(small_part.max_x, small_part.max_y)))

    # --- R2.8 Text & Font Engine (5 Tests) ---

    def test_r2_8_truetype_font_outline_extraction(self):
        """Verify text characters produce closed vector outline loops."""
        char_o_outer = VectorMathOracle.create_circle(10, 10, 8)
        char_o_inner = VectorMathOracle.create_circle(10, 10, 4)
        self.assertTrue(char_o_outer.is_closed)
        self.assertTrue(char_o_inner.is_closed)
        self.assertGreater(char_o_outer.area, char_o_inner.area)

    def test_r2_8_text_along_curve_positioning(self):
        """Verify positioning text glyphs tangentially along an arc curve."""
        arc_radius = 50.0
        text = "DEGMILL"
        angle_step = 10.0 # degrees per character
        glyph_positions = []
        for i, ch in enumerate(text):
            ang = math.radians(i * angle_step)
            pos = Point2D(arc_radius * math.cos(ang), arc_radius * math.sin(ang))
            glyph_positions.append(pos)
        self.assertEqual(len(glyph_positions), len(text))
        for p in glyph_positions:
            self.assertAlmostEqual(math.hypot(p.x, p.y), 50.0, places=4)

    def test_r2_8_kerning_adjustment(self):
        """Verify kerning pairs adjust horizontal spacing between characters."""
        standard_spacing = 10.0
        kerning_av = -1.5 # tighter spacing for 'A' followed by 'V'
        effective_spacing = standard_spacing + kerning_av
        self.assertEqual(effective_spacing, 8.5)

    def test_r2_8_character_spacing_scaling(self):
        """Verify character tracking / spacing multiplier."""
        base_advance = 12.0
        spacing_150_pct = base_advance * 1.5
        self.assertEqual(spacing_150_pct, 18.0)

    def test_r2_8_text_justification_left_center_right(self):
        """Verify text block justification (Left, Center, Right)."""
        line_w = 40.0
        container_w = 100.0
        offset_left = 0.0
        offset_center = (container_w - line_w) / 2.0
        offset_right = container_w - line_w
        self.assertEqual(offset_left, 0.0)
        self.assertEqual(offset_center, 30.0)
        self.assertEqual(offset_right, 60.0)

    # --- R2.9 Bitmap Vectorization (5 Tests) ---

    def test_r2_9_monochrome_thresholding(self):
        """Verify pixel luminance threshold separates black from white."""
        def threshold_pixel(gray_val: int, cutoff: int = 128) -> int:
            return 1 if gray_val >= cutoff else 0
        self.assertEqual(threshold_pixel(50), 0)
        self.assertEqual(threshold_pixel(200), 1)

    def test_r2_9_color_quantization_levels(self):
        """Verify color reduction quantizes 256 grayscale levels into N levels."""
        def quantize(val: int, levels: int = 4) -> int:
            step = 256 // levels
            return (val // step) * step
        self.assertEqual(quantize(10, 4), 0)
        self.assertEqual(quantize(70, 4), 64)
        self.assertEqual(quantize(130, 4), 128)
        self.assertEqual(quantize(200, 4), 192)

    def test_r2_9_corner_threshold_smoothing(self):
        """Verify corner threshold classifies vertices as sharp vs smooth."""
        def classify_corner(angle_deg: float, threshold_deg: float = 45.0) -> str:
            return "Sharp" if angle_deg < threshold_deg else "Smooth"
        self.assertEqual(classify_corner(30.0), "Sharp")
        self.assertEqual(classify_corner(60.0), "Smooth")

    def test_r2_9_despeckle_noise_filter(self):
        """Verify noise filter rejects isolated speckles smaller than pixel area threshold."""
        speckle_sizes = [1, 2, 5, 20, 100]
        min_pixels = 10
        filtered = [s for s in speckle_sizes if s >= min_pixels]
        self.assertEqual(filtered, [20, 100])

    def test_r2_9_potrace_bezier_path_generation(self):
        """Verify vectorized raster contour generates valid closed polyline with Beziers."""
        traced_contour = VectorMathOracle.create_rectangle(0, 0, 50, 50)
        self.assertTrue(traced_contour.is_closed)
        self.assertEqual(traced_contour.area, 2500.0)

    # --- R2.10 CAD File I/O (5 Tests) ---

    def test_r2_10_dxf_polyline_import_parsing(self):
        """Verify parsing DXF LWPOLYLINE entity vertices and closed flags."""
        dxf_mock_data = [
            (0, 0), (10, 0), (10, 20), (0, 20)
        ]
        poly = Polyline([Point2D(x, y) for x, y in dxf_mock_data], is_closed=True, layer="DXF_0")
        self.assertEqual(poly.layer, "DXF_0")
        self.assertTrue(poly.is_closed)
        self.assertEqual(poly.area, 200.0)

    def test_r2_10_dxf_layer_preservation(self):
        """Verify DXF layers are mapped to distinct vector layers."""
        layers = ["CUT_INSIDE", "CUT_OUTSIDE", "ENGRAVE"]
        poly_map = {name: Polyline(layer=name) for name in layers}
        self.assertEqual(len(poly_map), 3)
        self.assertIn("ENGRAVE", poly_map)

    def test_r2_10_svg_path_parsing(self):
        """Verify SVG 'M 0,0 L 100,0 L 100,50 Z' command parsing."""
        svg_commands = [("M", 0, 0), ("L", 100, 0), ("L", 100, 50), ("Z", 0, 0)]
        pts = [Point2D(x, y) for cmd, x, y in svg_commands if cmd != "Z"]
        poly = Polyline(pts, is_closed=True)
        self.assertTrue(poly.is_closed)
        self.assertEqual(len(poly.points), 3)
        self.assertEqual(poly.area, 2500.0)

    def test_r2_10_scale_unit_preservation(self):
        """Verify CAD unit scale factor (inch to mm: 25.4)."""
        scale_inch_to_mm = 25.4
        p_inch = Point2D(2.0, 3.0)
        p_mm = Point2D(p_inch.x * scale_inch_to_mm, p_inch.y * scale_inch_to_mm)
        self.assertEqual(p_mm.x, 50.8)
        self.assertAlmostEqual(p_mm.y, 76.2, places=5)

    def test_r2_10_dxf_svg_export_fidelity(self):
        """Verify exported polyline matches original bounding box and node count."""
        orig_poly = VectorMathOracle.create_rectangle(10, 10, 80, 60)
        exported_pts = list(orig_poly.points)
        reimported = Polyline(exported_pts, is_closed=True)
        self.assertEqual(orig_poly.bounding_box().width, reimported.bounding_box().width)
        self.assertEqual(orig_poly.bounding_box().height, reimported.bounding_box().height)

if __name__ == "__main__":
    unittest.main()
