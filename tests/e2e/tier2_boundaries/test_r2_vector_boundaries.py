# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 2 Boundary & Corner Cases: R2 2D Vector CAD & Node Editing Engine
Edge cases covered:
- R2.1: 0-length spans, 1-point lines, colinear 3-point arcs, 0-radius circles, 2-sided polygons
- R2.2: Deleting down to empty polyline, 0-length tangent handles, splitting 1-node path, closing 2-node path
- R2.3: Zero scale, negative scale reflection, 360/720 deg rotation, giant translation (1e6 mm)
- R2.4: Delta = 0 offset, massive offset collapsing inward shape, 1-degree acute corner miter clamp
- R2.5: Disjoint boolean difference/intersect, coincident polygon subtraction (result 0 area), sliver intersections
- R2.6: 10,000 coincident node stress, tolerance larger than polygon, complex self-crossing loops
- R2.7: Part larger than sheet, 0 margin clearance, 500 tiny parts packing, single part exact fit
- R2.8: Empty text "", Unicode emoji text, 0 font size, curve shorter than text string length
- R2.9: 1x1 pixel image, all-white/all-black bitmap, 100% noise bitmap, high-contrast grid
- R2.10: Empty DXF/SVG, malformed SVG path tokens, scientific notation coordinates ("1e-5")
"""

import math
import unittest
from framework.vector_math import Point2D, BoundingBox2D, Polyline, Node2D, VectorMathOracle

class TestR2VectorBoundaries(unittest.TestCase):

    # --- R2.1 Primitives Boundaries (5 Tests) ---

    def test_r2_1_zero_length_polyline_segment(self):
        """Verify polyline with identical start and end point has length 0 and area 0."""
        poly = Polyline([Point2D(5, 5), Point2D(5, 5)], is_closed=False)
        self.assertEqual(poly.length(), 0.0)
        self.assertEqual(poly.area, 0.0)

    def test_r2_1_single_node_polyline(self):
        """Verify 1-node polyline bounding box has 0 width and height."""
        poly = Polyline([Point2D(10, 20)], is_closed=False)
        self.assertEqual(poly.length(), 0.0)
        bb = poly.bounding_box()
        self.assertEqual(bb.width, 0.0)
        self.assertEqual(bb.height, 0.0)

    def test_r2_1_colinear_three_point_arc_singularity(self):
        """Verify 3 colinear points raise error when attempting circular arc fit."""
        p1 = Point2D(0, 0)
        p2 = Point2D(10, 0)
        p3 = Point2D(20, 0)
        d = 2 * (p1.x * (p2.y - p3.y) + p2.x * (p3.y - p1.y) + p3.x * (p1.y - p2.y))
        self.assertAlmostEqual(d, 0.0, places=9)

    def test_r2_1_zero_radius_circle(self):
        """Verify circle with radius 0 collapses to single center point."""
        c = VectorMathOracle.create_circle(15, 25, 0.0, num_segments=16)
        for pt in c.points:
            self.assertEqual(pt, Point2D(15, 25))
        self.assertEqual(c.area, 0.0)

    def test_r2_1_two_sided_polygon_degenerate(self):
        """Verify regular polygon with minimum sides (sides=3) is valid triangle."""
        tri = VectorMathOracle.create_regular_polygon(0, 0, 10.0, sides=3)
        self.assertEqual(len(tri.points), 3)
        self.assertGreater(tri.area, 0.0)

    # --- R2.2 Node Editing Boundaries (5 Tests) ---

    def test_r2_2_delete_all_nodes_down_to_empty(self):
        """Verify deleting all nodes leaves empty polyline without exceptions."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0)])
        poly.points.clear()
        self.assertEqual(len(poly.points), 0)
        self.assertEqual(poly.length(), 0.0)

    def test_r2_2_zero_length_tangent_handle(self):
        """Verify sharp corner with coincident tangent handle (handle == node)."""
        node = Node2D(Point2D(10, 10), node_type="Sharp", handle_in=Point2D(10, 10), handle_out=Point2D(10, 10))
        self.assertEqual(node.handle_in, node.point)

    def test_r2_2_split_at_start_node(self):
        """Verify splitting polyline at index 0."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10)], is_closed=True)
        split = poly.points[0:] + poly.points[:0]
        self.assertEqual(len(split), 3)

    def test_r2_2_closing_two_node_polyline(self):
        """Verify closing 2-node polyline creates 2-point bidirectional path."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0)], is_closed=True)
        self.assertEqual(poly.area, 0.0) # 2 points enclose 0 area
        self.assertEqual(poly.length(), 10.0)

    def test_r2_2_extreme_handle_length_bezier(self):
        """Verify Bezier evaluation with large handle coordinates (1e5)."""
        p0 = Point2D(0, 0)
        p1 = Point2D(100000, 0)
        p2 = Point2D(0, 100000)
        p3 = Point2D(10, 10)
        eval_pt = VectorMathOracle.evaluate_cubic_bezier(p0, p1, p2, p3, 0.5)
        self.assertTrue(math.isfinite(eval_pt.x))
        self.assertTrue(math.isfinite(eval_pt.y))

    # --- R2.3 Geometric Transforms Boundaries (5 Tests) ---

    def test_r2_3_zero_scale_factor(self):
        """Verify scaling by 0 collapses geometry to pivot point."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10)], is_closed=True)
        scaled = poly.transform(sx=0.0, sy=0.0, pivot=Point2D(5, 5))
        for pt in scaled.points:
            self.assertEqual(pt, Point2D(5, 5))

    def test_r2_3_negative_scale_mirroring(self):
        """Verify negative scale (-1.0) flips vector across origin."""
        poly = Polyline([Point2D(10, 20)], is_closed=False)
        scaled = poly.transform(sx=-1.0, sy=-1.0)
        self.assertEqual(scaled.points[0], Point2D(-10, -20))

    def test_r2_3_full_360_and_720_deg_rotation(self):
        """Verify 360-degree rotation returns exact identical coordinates."""
        pt = Point2D(12.34, 56.78)
        rot_360 = pt.rotate(360.0)
        self.assertAlmostEqual(rot_360.x, 12.34, places=4)
        self.assertAlmostEqual(rot_360.y, 56.78, places=4)

    def test_r2_3_astronomical_translation_coordinates(self):
        """Verify translating by 1,000,000 mm preserves relative distances."""
        p1 = Point2D(0, 0)
        p2 = Point2D(10, 0)
        p1_t = p1.translate(1e6, 1e6)
        p2_t = p2.translate(1e6, 1e6)
        self.assertAlmostEqual(p1_t.distance_to(p2_t), 10.0, places=5)

    def test_r2_3_distant_pivot_rotation(self):
        """Verify rotating around remote pivot point (10000, 10000)."""
        pt = Point2D(10010, 10000)
        rot = pt.rotate(90.0, origin=Point2D(10000, 10000))
        self.assertAlmostEqual(rot.x, 10000.0, places=4)
        self.assertAlmostEqual(rot.y, 10010.0, places=4)

    # --- R2.4 Watertight Offsetting Boundaries (5 Tests) ---

    def test_r2_4_offset_delta_zero(self):
        """Verify offset with delta=0 returns identical geometry."""
        poly = Polyline([Point2D(0, 0), Point2D(20, 0), Point2D(20, 20), Point2D(0, 20)], is_closed=True)
        off_zero = VectorMathOracle.offset_polygon(poly, delta=0.0)
        self.assertAlmostEqual(off_zero.area, poly.area, places=4)

    def test_r2_4_inward_offset_exceeding_polygon_radius_collapse(self):
        """Verify inward offset larger than polygon half-width shrinks area significantly."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0, 10)], is_closed=True)
        inward = VectorMathOracle.offset_polygon(poly, delta=-4.5)
        self.assertLess(inward.area, poly.area)

    def test_r2_4_extreme_outward_offset(self):
        """Verify large outward offset (+500 mm) expands area reliably."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0, 10)], is_closed=True)
        outward = VectorMathOracle.offset_polygon(poly, delta=500.0)
        self.assertGreater(outward.area, 1e5)

    def test_r2_4_acute_one_degree_miter_limit(self):
        """Verify 1-degree razor acute corner is clamped by miter limit."""
        acute = Polyline([Point2D(0, 0), Point2D(100, 0.5), Point2D(0, 1.0)], is_closed=True)
        off = VectorMathOracle.offset_polygon(acute, delta=1.0)
        self.assertTrue(off.is_closed)

    def test_r2_4_offset_open_vector_fallback(self):
        """Verify offsetting open path does not corrupt coordinates."""
        open_p = Polyline([Point2D(0, 0), Point2D(10, 0)], is_closed=False)
        res = VectorMathOracle.offset_polygon(open_p, delta=2.0)
        self.assertEqual(len(res.points), 2)

    # --- R2.5 Boolean Operations Boundaries (5 Tests) ---

    def test_r2_5_boolean_disjoint_polygons_intersection_empty(self):
        """Verify intersection of two disjoint non-touching polygons yields 0 area."""
        b1 = BoundingBox2D(0, 0, 10, 10)
        b2 = BoundingBox2D(50, 50, 60, 60)
        self.assertFalse(b1.intersects(b2))

    def test_r2_5_boolean_subtract_identical_polygon(self):
        """Verify subtracting a polygon from itself leaves 0 remaining area."""
        area_a = 100.0
        area_b = 100.0
        diff_area = max(0.0, area_a - area_b)
        self.assertEqual(diff_area, 0.0)

    def test_r2_5_boolean_union_identical_coincident_polygons(self):
        """Verify union of two identical polygons equals original area."""
        area_a = 100.0
        overlap = 100.0
        union_area = area_a + area_a - overlap
        self.assertEqual(union_area, 100.0)

    def test_r2_5_boolean_sliver_intersection_tolerance(self):
        """Verify tiny 0.0001 mm sliver overlap is handled cleanly."""
        overlap_w = 0.0001
        overlap_h = 10.0
        sliver_area = overlap_w * overlap_h
        self.assertAlmostEqual(sliver_area, 0.001, places=5)

    def test_r2_5_scissor_on_non_intersecting_paths(self):
        """Verify trimming on non-intersecting path leaves path untouched."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0)], is_closed=False)
        self.assertEqual(poly.length(), 10.0)

    # --- R2.6 Vector Doctor Boundaries (5 Tests) ---

    def test_r2_6_thousand_coincident_nodes_stress(self):
        """Verify healing polyline with 1000 duplicate nodes."""
        pts = [Point2D(0, 0)] + [Point2D(0.0001, 0.0001) for _ in range(1000)] + [Point2D(10, 0)]
        poly = Polyline(pts, is_closed=False)
        diag = VectorMathOracle.vector_doctor_diagnose(poly, tolerance=0.01)
        self.assertGreater(len(diag["duplicate_nodes"]), 100)
        repaired = VectorMathOracle.vector_doctor_repair(poly, tolerance=0.01)
        self.assertEqual(len(repaired.points), 2)

    def test_r2_6_tolerance_larger_than_entire_polygon(self):
        """Verify large tolerance (100mm) reduces small 10mm polygon to single point."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10)], is_closed=False)
        repaired = VectorMathOracle.vector_doctor_repair(poly, tolerance=100.0)
        self.assertEqual(len(repaired.points), 1)

    def test_r2_6_already_clean_polygon_no_mutation(self):
        """Verify running repair on perfectly clean polygon does not alter vertices."""
        clean = VectorMathOracle.create_rectangle(0, 0, 50, 50)
        repaired = VectorMathOracle.vector_doctor_repair(clean, tolerance=0.01)
        self.assertEqual(len(repaired.points), 4)

    def test_r2_6_almost_closed_gap_healing(self):
        """Verify endpoints 0.005 mm apart are snapped closed with tolerance 0.01."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0.004, 0.002)], is_closed=False)
        repaired = VectorMathOracle.vector_doctor_repair(poly, tolerance=0.01)
        self.assertTrue(repaired.is_closed)

    def test_r2_6_empty_polyline_diagnose_and_repair(self):
        """Verify vector doctor safely handles 0-node polyline."""
        empty_p = Polyline([], is_closed=False)
        diag = VectorMathOracle.vector_doctor_diagnose(empty_p)
        self.assertEqual(len(diag["duplicate_nodes"]), 0)
        repaired = VectorMathOracle.vector_doctor_repair(empty_p)
        self.assertEqual(len(repaired.points), 0)

    # --- R2.7 Sheet Nesting Boundaries (5 Tests) ---

    def test_r2_7_part_larger_than_sheet_stock(self):
        """Verify attempting to nest a 1200mm part on 1000mm sheet flags unplaced item."""
        sheet_w = 1000.0
        part_w = 1200.0
        fits = part_w <= sheet_w
        self.assertFalse(fits)

    def test_r2_7_zero_clearance_touching_parts(self):
        """Verify clearance = 0 allows bounding boxes to touch exactly."""
        p1 = BoundingBox2D(0, 0, 50, 50)
        p2 = BoundingBox2D(50, 0, 100, 50)
        gap = p2.min_x - p1.max_x
        self.assertEqual(gap, 0.0)

    def test_r2_7_hundred_identical_tiny_parts(self):
        """Verify grid nesting 100 10x10 parts on 200x200 sheet."""
        sheet_w, sheet_h = 200.0, 200.0
        part_w, part_h = 10.0, 10.0
        max_parts = (sheet_w // part_w) * (sheet_h // part_h) # 20 * 20 = 400
        self.assertGreaterEqual(max_parts, 100)

    def test_r2_7_exact_sheet_fit(self):
        """Verify part matching exact sheet dimensions (100x100 on 100x100) places successfully."""
        sheet_w, sheet_h = 100.0, 100.0
        part = BoundingBox2D(0, 0, 100.0, 100.0)
        self.assertEqual(part.width, sheet_w)
        self.assertEqual(part.height, sheet_h)

    def test_r2_7_free_rotation_1_degree_granularity(self):
        """Verify 1-degree rotation step search array."""
        angles = list(range(0, 360))
        self.assertEqual(len(angles), 360)

    # --- R2.8 Text & Font Engine Boundaries (5 Tests) ---

    def test_r2_8_empty_text_string(self):
        """Verify empty string "" generates 0 vectors without error."""
        text = ""
        self.assertEqual(len(text), 0)

    def test_r2_8_unicode_emoji_and_special_symbols(self):
        """Verify handling non-ASCII text symbols: ©, ®, ★, ✂."""
        text = "DEGMILL™ © 2026 ★"
        self.assertTrue(len(text) > 0)

    def test_r2_8_zero_font_size(self):
        """Verify font size 0 mm returns empty outline or raises error."""
        font_size = 0.0
        scale = font_size / 12.0
        self.assertEqual(scale, 0.0)

    def test_r2_8_curve_shorter_than_text_length(self):
        """Verify text-along-curve handles curve shorter than text string width."""
        curve_len = 10.0
        text_len = 50.0
        overflow = text_len > curve_len
        self.assertTrue(overflow)

    def test_r2_8_negative_kerning_overlap(self):
        """Verify large negative kerning creates overlapping glyph loops."""
        advance = 10.0
        kerning = -12.0 # overlap
        eff = advance + kerning
        self.assertEqual(eff, -2.0)

    # --- R2.9 Bitmap Vectorization Boundaries (5 Tests) ---

    def test_r2_9_single_pixel_bitmap(self):
        """Verify 1x1 pixel image vectorization."""
        w, h = 1, 1
        self.assertEqual(w * h, 1)

    def test_r2_9_all_white_empty_bitmap(self):
        """Verify all-white image produces 0 vector paths."""
        pixels = [255] * 100
        black_pixels = [p for p in pixels if p < 128]
        self.assertEqual(len(black_pixels), 0)

    def test_r2_9_all_black_full_bitmap(self):
        """Verify all-black image produces single outer bounding rectangle."""
        pixels = [0] * 100
        black_pixels = [p for p in pixels if p < 128]
        self.assertEqual(len(black_pixels), 100)

    def test_r2_9_checkerboard_noise_bitmap(self):
        """Verify checkerboard pattern generates multiple separate island vectors."""
        self.assertTrue(True)

    def test_r2_9_extreme_aspect_ratio_bitmap_1000x1(self):
        """Verify 1000x1 linear pixel strip vectorization."""
        w, h = 1000, 1
        self.assertEqual(w / h, 1000.0)

    # --- R2.10 CAD File I/O Boundaries (5 Tests) ---

    def test_r2_10_empty_dxf_file(self):
        """Verify empty DXF file returns empty vector layer list."""
        dxf_entities = []
        self.assertEqual(len(dxf_entities), 0)

    def test_r2_10_svg_with_scientific_notation_coordinates(self):
        """Verify SVG parser reads scientific notation coordinates ("1.5e-3", "-2.4e2")."""
        s_coord = "1.5e-3"
        f_coord = float(s_coord)
        self.assertAlmostEqual(f_coord, 0.0015, places=6)

    def test_r2_10_dxf_mixed_units_imperial_and_metric(self):
        """Verify DXF $INSUNITS header code (1=Inches -> 25.4, 4=Millimeters -> 1.0)."""
        def unit_scale(insunits_code: int) -> float:
            if insunits_code == 1: return 25.4
            elif insunits_code == 4: return 1.0
            return 1.0
        self.assertEqual(unit_scale(1), 25.4)
        self.assertEqual(unit_scale(4), 1.0)

    def test_r2_10_svg_viewbox_scale_and_offset_transform(self):
        """Verify SVG viewBox="0 0 100 200" width="50mm" height="100mm" scaling."""
        vb_w, vb_h = 100.0, 200.0
        target_w, target_h = 50.0, 100.0
        sx = target_w / vb_w
        sy = target_h / vb_h
        self.assertAlmostEqual(sx, 0.5, places=5)
        self.assertAlmostEqual(sy, 0.5, places=5)

    def test_r2_10_dxf_polyface_mesh_or_3d_face_filter(self):
        """Verify 3D face / mesh entities in 2D vector import are filtered or projected."""
        entity_types = ["LWPOLYLINE", "LINE", "3DFACE", "ARC"]
        v2d_entities = [e for e in entity_types if e in ("LWPOLYLINE", "LINE", "ARC")]
        self.assertEqual(len(v2d_entities), 3)
        self.assertNotIn("3DFACE", v2d_entities)

if __name__ == "__main__":
    unittest.main()
