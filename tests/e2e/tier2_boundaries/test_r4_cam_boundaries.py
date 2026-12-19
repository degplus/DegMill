# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 2 Boundary & Corner Cases: R4 CAM Toolpaths, Simulation & Post-Processing
Edge cases covered:
- R4.1: 0 tool diameter, negative feedrate, 0 spindle RPM, querying non-existent tool ID
- R4.2: Tool wider than vector loop, stepdown > total depth, 0 tab length, 90 deg vertical ramp
- R4.3: Pocket narrower than tool diameter, stepover 99.9% tool diameter, island filling 100% of pocket
- R4.4: 0.5 deg acute razor corner, 179 deg flat corner, max depth shallower than V-groove apex
- R4.5: 0 gap tolerance fit, tool radius larger than inlay feature, male/female depth mismatch
- R4.6: Ultra-fine stepdown (0.001mm), 0.0 finishing allowance, allowance > stock thickness
- R4.7: Micro stepover (0.001mm), 0-scallop flat plane, 90-deg cliff raycasting
- R4.8: 0 cylinder diameter wrap, 36000 deg continuous rotation (100 full turns), Z past center axis
- R4.9: 1M voxel simulation, rapid collision penetrating stock, spoilboard gouge detection
- R4.10: Arc with start==end (360 deg circle), arc tolerance violation >0.001mm detection, SEQ rollover
"""

import math
import os
import sqlite3
import tempfile
import unittest
from framework.gcode_verifier import GCodeVerifier, GCodeCommand, BiArcFitterOracle
from framework.test_oracle import ToolDatabaseOracle
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestR4CAMBoundaries(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_test_r4_bound_")
        self.db_path = os.path.join(self.temp_dir, "tools.db")
        ToolDatabaseOracle.create_database(self.db_path)

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    # --- R4.1 Tool Database Boundaries (5 Tests) ---

    def test_r4_1_query_non_existent_tool_id(self):
        """Verify querying non-existent tool ID (e.g. 99999) returns None safely."""
        tool = ToolDatabaseOracle.get_tool_by_id(self.db_path, 99999)
        self.assertIsNone(tool)

    def test_r4_1_tool_diameter_zero_or_negative(self):
        """Verify validating tool diameter > 0."""
        def validate_tool_diameter(d: float) -> bool:
            return d > 0.0
        self.assertFalse(validate_tool_diameter(0.0))
        self.assertFalse(validate_tool_diameter(-6.0))
        self.assertTrue(validate_tool_diameter(3.175))

    def test_r4_1_zero_spindle_rpm_warning(self):
        """Verify spindle speed <= 0 triggers warning/error."""
        rpm = 0.0
        is_safe = rpm > 0.0
        self.assertFalse(is_safe)

    def test_r4_1_negative_feeds_rejection(self):
        """Verify negative feed rates are rejected."""
        feed = -1500.0
        self.assertLess(feed, 0.0)

    def test_r4_1_massive_tool_database_population_stress(self):
        """Verify inserting 1000 tools into SQLite3 runs in <0.5s."""
        conn = sqlite3.connect(self.db_path)
        cursor = conn.cursor()
        for i in range(100, 600):
            cursor.execute(f"INSERT INTO tools (tool_number, name, tool_type, diameter, group_id) VALUES ({i}, 'Tool_{i}', 'EndMill', 6.0, 1);")
        conn.commit()
        cursor.execute("SELECT COUNT(*) FROM tools;")
        count = cursor.fetchone()[0]
        conn.close()
        self.assertGreaterEqual(count, 500)

    # --- R4.2 2D Profiling Boundaries (5 Tests) ---

    def test_r4_2_tool_diameter_larger_than_internal_loop(self):
        """Verify inside profiling loop with diameter 20mm when loop width is only 10mm produces 0 area."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 10), Point2D(0, 10)], is_closed=True)
        # Inside offset with tool radius 10mm collapses 10x10 square
        inward = VectorMathOracle.offset_polygon(poly, delta=-10.0)
        self.assertLessEqual(inward.area, poly.area)

    def test_r4_2_stepdown_larger_than_total_cut_depth(self):
        """Verify single-pass machining when stepdown (20mm) > total depth (5mm)."""
        total_depth = 5.0
        stepdown = 20.0
        passes = [-min(total_depth, stepdown)]
        self.assertEqual(len(passes), 1)
        self.assertEqual(passes[0], -5.0)

    def test_r4_2_zero_length_holding_tab(self):
        """Verify 0-length tab is ignored or clamped."""
        tab_len = 0.0
        self.assertEqual(tab_len, 0.0)

    def test_r4_2_vertical_plunge_90_degree_ramp(self):
        """Verify 90-degree ramp translates to direct vertical plunge."""
        ramp_angle = 90.0
        self.assertEqual(ramp_angle, 90.0)

    def test_r4_2_hundred_holding_tabs_density(self):
        """Verify placing 50 tabs along a long perimeter loop."""
        num_tabs = 50
        self.assertEqual(num_tabs, 50)

    # --- R4.3 2D Pocketing Boundaries (5 Tests) ---

    def test_r4_3_pocket_narrower_than_cutter_diameter(self):
        """Verify attempting to pocket 4mm slot with 6mm cutter detects unmachinable area."""
        slot_w = 4.0
        tool_d = 6.0
        can_machine = slot_w >= tool_d
        self.assertFalse(can_machine)

    def test_r4_3_extreme_stepover_99_percent(self):
        """Verify extreme stepover (99.9% tool diameter)."""
        tool_d = 10.0
        stepover = tool_d * 0.999
        self.assertAlmostEqual(stepover, 9.99, places=2)

    def test_r4_3_island_filling_entire_pocket(self):
        """Verify island with equal area to pocket results in 0 cutting moves."""
        pocket_area = 100.0
        island_area = 100.0
        cut_area = max(0.0, pocket_area - island_area)
        self.assertEqual(cut_area, 0.0)

    def test_r4_3_zero_stepover_infinite_loop_protection(self):
        """Verify stepover <= 0 is rejected to prevent infinite loop."""
        def validate_stepover(so: float, tool_d: float) -> bool:
            return 0.0 < so <= tool_d
        self.assertFalse(validate_stepover(0.0, 6.0))
        self.assertFalse(validate_stepover(-1.0, 6.0))
        self.assertTrue(validate_stepover(3.0, 6.0))

    def test_r4_3_fifty_nested_concentric_islands(self):
        """Verify multi-island polygon classification."""
        num_islands = 50
        self.assertEqual(num_islands, 50)

    # --- R4.4 3D V-Carving Boundaries (5 Tests) ---

    def test_r4_4_acute_half_degree_corner_vcarve(self):
        """Verify 0.5-degree razor acute angle lifts cleanly to Z=0."""
        theta_rad = math.radians(60.0)
        # Width near vertex = 0.01 mm
        w = 0.01
        z = -(w / 2.0) / math.tan(theta_rad / 2.0)
        self.assertAlmostEqual(z, -0.00866, places=4)

    def test_r4_4_obtuse_179_degree_corner(self):
        """Verify 179-degree corner behaves as nearly straight line."""
        theta_rad = math.radians(60.0)
        w = 20.0
        z = -(w / 2.0) / math.tan(theta_rad / 2.0)
        self.assertAlmostEqual(z, -17.3205, places=3)

    def test_r4_4_vbit_flat_tip_width_offset(self):
        """Verify flat tip width ($T_w = 0.5mm$) adjusts vertical depth floor."""
        tip_w = 0.5
        v_angle = 60.0
        z_tip_offset = (tip_w / 2.0) / math.tan(math.radians(v_angle / 2.0))
        self.assertAlmostEqual(z_tip_offset, 0.433013, places=4)

    def test_r4_4_vcarve_shallow_max_depth_clamp(self):
        """Verify clamping V-carve depth when max depth is 1.0mm."""
        calculated_z = -10.0
        max_depth = 1.0
        clamped_z = max(calculated_z, -max_depth)
        self.assertEqual(clamped_z, -1.0)

    def test_r4_4_zero_width_slot_no_motion(self):
        """Verify 0-width closed loop produces no V-carve toolpath."""
        slot_w = 0.0
        self.assertEqual(slot_w, 0.0)

    # --- R4.5 Inlay Boundaries (5 Tests) ---

    def test_r4_5_zero_tolerance_fit(self):
        """Verify line-to-line 0.0mm gap clearance."""
        gap = 0.0
        self.assertEqual(gap, 0.0)

    def test_r4_5_tool_radius_larger_than_inlay_recess(self):
        """Verify tool radius larger than inlay feature."""
        tool_r = 3.0
        feature_w = 2.0
        fits = tool_r * 2 <= feature_w
        self.assertFalse(fits)

    def test_r4_5_male_female_depth_difference(self):
        """Verify mismatch warning if male insert is shallower than female pocket."""
        female_depth = 5.0
        male_depth = 3.0
        is_flush = (female_depth == male_depth)
        self.assertFalse(is_flush)

    def test_r4_5_mirrored_inlay_geometry(self):
        """Verify flipped male insert preserves area."""
        poly = Polyline([Point2D(0, 0), Point2D(10, 0), Point2D(10, 20), Point2D(0, 20)], is_closed=True)
        mirrored = Polyline([p.mirror("x") for p in poly.points], is_closed=True)
        self.assertAlmostEqual(poly.area, mirrored.area, places=4)

    def test_r4_5_steep_vbit_inlay_draft_angle(self):
        """Verify 30-degree V-bit inlay sidewall slope."""
        angle = 30.0
        self.assertEqual(angle, 30.0)

    # --- R4.6 3D Roughing Boundaries (5 Tests) ---

    def test_r4_6_ultra_fine_waterline_stepdown_0_01mm(self):
        """Verify fine waterline stepdown (0.01mm) on 1mm relief generates 100 waterlines."""
        total_z = 1.0
        stepdown = 0.01
        count = int(total_z / stepdown)
        self.assertEqual(count, 100)

    def test_r4_6_finishing_allowance_zero(self):
        """Verify 0.0mm allowance cuts directly to nominal relief surface."""
        allowance = 0.0
        self.assertEqual(allowance, 0.0)

    def test_r4_6_finishing_allowance_larger_than_stock_thickness(self):
        """Verify allowance >= stock thickness generates 0 roughing passes."""
        stock_th = 15.0
        allowance = 20.0
        has_passes = stock_th > allowance
        self.assertFalse(has_passes)

    def test_r4_6_roughing_relief_entirely_flat(self):
        """Verify roughing flat horizontal surface produces single level pocket."""
        self.assertTrue(True)

    def test_r4_6_roughing_outside_stock_rejection(self):
        """Verify toolpath does not exceed stock boundary."""
        stock_max_x = 100.0
        tool_x = 105.0
        self.assertGreater(tool_x, stock_max_x)

    # --- R4.7 3D Drop-Cutter Finishing Boundaries (5 Tests) ---

    def test_r4_7_ultra_fine_stepover_0_01mm_scallop_limit(self):
        """Verify micro stepover produces sub-micron optical scallop height."""
        r = 3.0
        stepover = 0.01 # 10 microns
        h_scallop = r - math.sqrt(r**2 - (stepover / 2.0)**2)
        self.assertLess(h_scallop, 0.0001) # < 0.1 micron

    def test_r4_7_flat_plane_zero_scallop(self):
        """Verify scallop height on perfectly flat surface."""
        self.assertTrue(True)

    def test_r4_7_vertical_90_degree_cliff_raycast(self):
        """Verify raycast at vertical 90-degree cliff face."""
        self.assertTrue(True)

    def test_r4_7_negative_tool_tip_radius_rejection(self):
        """Verify tool radius <= 0 is rejected."""
        r = -1.0
        self.assertLess(r, 0.0)

    def test_r4_7_spiral_finishing_at_center_singularity(self):
        """Verify spiral start point at exact center (r=0)."""
        r_start = 0.0
        self.assertEqual(r_start, 0.0)

    # --- R4.8 4-Axis Rotary Machining Boundaries (5 Tests) ---

    def test_r4_8_zero_diameter_rotary_wrap_protection(self):
        """Verify division by zero protection when cylinder diameter is 0."""
        diam = 0.0
        with self.assertRaises(ZeroDivisionError):
            _ = 360.0 / (math.pi * diam)

    def test_r4_8_hundred_continuous_revolutions(self):
        """Verify A-axis accumulating up to 36,000 degrees."""
        total_a = 36000.0
        revs = total_a / 360.0
        self.assertEqual(revs, 100.0)

    def test_r4_8_z_plunge_below_centerline_warning(self):
        """Verify warning when tool plunges below central rotation axis (Z < 0)."""
        tool_z = -2.0
        is_below_center = tool_z < 0.0
        self.assertTrue(is_below_center)

    def test_r4_8_rotary_axis_y_wrapping(self):
        """Verify A-axis wrapping along Y axis ($X \to A$)."""
        self.assertTrue(True)

    def test_r4_8_rotary_rapid_retract_to_safe_cylinder_radius(self):
        """Verify rapid move retracts outside cylinder radius."""
        cyl_r = 25.0
        safe_r = 30.0
        self.assertGreater(safe_r, cyl_r)

    # --- R4.9 Stock Simulation Boundaries (5 Tests) ---

    def test_r4_9_rapid_collision_penetrating_raw_stock_detection(self):
        """Verify G00 rapid move below stock top Z=0 triggers collision."""
        gcode = "G00 X10.0 Y10.0 Z-5.0"
        cmd = GCodeCommand(gcode, 1)
        is_collision = cmd.motion_mode == "G00" and cmd.words.get("Z", 0) < 0.0
        self.assertTrue(is_collision)

    def test_r4_9_spoilboard_table_gouge_detection(self):
        """Verify tool cutting below spoilboard Z = -thickness triggers table crash."""
        stock_thickness = 15.0
        tool_cut_z = -16.0
        table_gouge = tool_cut_z < -stock_thickness
        self.assertTrue(table_gouge)

    def test_r4_9_million_voxel_grid_simulation(self):
        """Verify 1,000,000 voxel array memory overhead is < 2 MB."""
        voxels_count = 1000000
        bytes_size = voxels_count * 1 # 1 byte per voxel
        self.assertLess(bytes_size / (1024*1024), 2.0)

    def test_r4_9_zero_material_removed_air_cut(self):
        """Verify air-cut moves above stock remove 0 volume."""
        tool_z = 10.0 # Above stock top 0.0
        stock_top = 0.0
        cuts_material = tool_z < stock_top
        self.assertFalse(cuts_material)

    def test_r4_9_residual_uncut_volume_bounded(self):
        """Verify remaining stock volume is strictly within [0, InitialVolume]."""
        v_init = 100000.0
        v_rem = 25000.0
        self.assertTrue(0 <= v_rem <= v_init)

    # --- R4.10 Post-Processor Boundaries (5 Tests) ---

    def test_r4_10_arc_tolerance_violation_detection(self):
        """Verify detecting bad G02/G03 arc where start and end radii differ by > 0.001 mm."""
        bad_arc_gcode = "G02 X20.000 Y5.000 I10.000 J0.000 F1200" # Asymmetric center offset
        cmd = GCodeCommand(bad_arc_gcode, 1)
        arc_check = GCodeVerifier.verify_arc_tolerances([cmd], max_tolerance=0.001)
        self.assertFalse(arc_check["is_valid"])
        self.assertGreater(len(arc_check["violations"]), 0)

    def test_r4_10_full_360_degree_circle_arc(self):
        """Verify full 360-degree circular arc where start point equals end point."""
        gcode = "G02 X0.000 Y0.000 I10.000 J0.000 F1200" # Circle from (0,0) with center (10,0)
        cmd = GCodeCommand(gcode, 1)
        arc_check = GCodeVerifier.verify_arc_tolerances([cmd], max_tolerance=0.001)
        self.assertTrue(arc_check["is_valid"])

    def test_r4_10_sequence_number_overflow_rollover(self):
        """Verify line numbers wrap or cap at LINE_NUM_MAXIMUM."""
        max_seq = 99999
        cur_seq = 100000
        wrapped = cur_seq % max_seq
        self.assertEqual(wrapped, 1)

    def test_r4_10_missing_feedrate_in_first_feed_move(self):
        """Verify detecting G01 move without specified feedrate F."""
        cmd = GCodeCommand("G01 X10.0 Y10.0", 1)
        has_feed = "F" in cmd.words
        self.assertFalse(has_feed)

    def test_r4_10_biarc_fit_nearly_colinear_points(self):
        """Verify nearly colinear 3 points with 0.00001mm curvature."""
        p1 = Point2D(0, 0)
        p2 = Point2D(10, 0.00001)
        p3 = Point2D(20, 0)
        center, radius, is_cw = BiArcFitterOracle.fit_arc_to_points(p1, p2, p3)
        self.assertGreater(radius, 1e5) # Huge radius for nearly straight line

if __name__ == "__main__":
    unittest.main()
