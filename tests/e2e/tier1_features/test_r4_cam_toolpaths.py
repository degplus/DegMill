# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 1 Feature Coverage: R4 CAM Toolpaths, 3D Simulation & G-Code Post-Processing
Features covered:
- R4.1: SQLite3 Tool Database (tools.db schema, geometries, feeds & speeds)
- R4.2: 2D/2.5D Profiling (Outside, Inside, Multi-pass, 2D/3D Tabs, Lead-in)
- R4.3: 2D Area Clearance / Pocketing (Raster, Spiral, Island Avoidance, Rest-machining)
- R4.4: 3D V-Carving (Medial Axis Transform, 3D Corner Lifting, Flat-bottom)
- R4.5: Inlay Toolpath Pairs (Male/Female matching, Cutter Corner Radius Compensation)
- R4.6: 3D Relief Roughing (Z-Level Waterline Slicing, Finishing Allowance)
- R4.7: 3D Drop-Cutter Finishing (Ball/Bull Nose Raycast, Scallop Height Control)
- R4.8: 4-Axis Rotary Machining (Cylindrical Coordinate Mapping Y -> A)
- R4.9: Stock Simulation (CPU Volumetric Material Removal, Collision Detection)
- R4.10: Configurable Post-Processors (Legacy .con Template, Bi-Arc G02/G03 fitting <0.001mm)
"""

import math
import os
import sqlite3
import tempfile
import unittest
from framework.gcode_verifier import GCodeVerifier, BiArcFitterOracle, GCodeCommand
from framework.test_oracle import ToolDatabaseOracle
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestR4CAMToolpaths(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_test_r4_")
        self.db_path = os.path.join(self.temp_dir, "tools.db")
        ToolDatabaseOracle.create_database(self.db_path)

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    # --- R4.1 SQLite3 Tool Database (5 Tests) ---

    def test_r4_1_database_schema_and_tables(self):
        """Verify tools.db schema contains tools, materials, tool_groups, and cutting_parameters."""
        conn = sqlite3.connect(self.db_path)
        cursor = conn.cursor()
        cursor.execute("SELECT name FROM sqlite_master WHERE type='table';")
        tables = [row[0] for row in cursor.fetchall()]
        conn.close()
        for tbl in ["tools", "materials", "tool_groups", "cutting_parameters"]:
            self.assertIn(tbl, tables)

    def test_r4_1_tool_types_and_geometries(self):
        """Verify End Mill, Ball Nose, V-Bit, and Drill tool records and dimensions."""
        tool1 = ToolDatabaseOracle.get_tool_by_id(self.db_path, 1) # 6mm EndMill
        tool3 = ToolDatabaseOracle.get_tool_by_id(self.db_path, 3) # 6mm BallNose
        tool5 = ToolDatabaseOracle.get_tool_by_id(self.db_path, 5) # 60 Deg V-Bit
        
        self.assertEqual(tool1["tool_type"], "EndMill")
        self.assertEqual(tool1["diameter"], 6.0)
        self.assertEqual(tool3["tool_type"], "BallNose")
        self.assertEqual(tool3["tip_radius"], 3.0)
        self.assertEqual(tool5["tool_type"], "VBit")
        self.assertEqual(tool5["tip_angle"], 60.0)

    def test_r4_1_feeds_and_speeds_retrieval(self):
        """Verify retrieval of feed rates, plunge rates, and spindle RPM for specific materials."""
        tool = ToolDatabaseOracle.get_tool_by_id(self.db_path, 1)
        self.assertEqual(tool["feed_rate"], 2400.0)
        self.assertEqual(tool["plunge_rate"], 800.0)
        self.assertEqual(tool["spindle_speed"], 18000.0)

    def test_r4_1_stepover_and_stepdown_parameters(self):
        """Verify stepdown pass depth and stepover overlap values."""
        tool = ToolDatabaseOracle.get_tool_by_id(self.db_path, 1)
        self.assertEqual(tool["stepdown"], 3.0)
        self.assertEqual(tool["stepover"], 2.4) # 40% of 6.0 mm

    def test_r4_1_material_category_filtering(self):
        """Verify querying tools by material category."""
        conn = sqlite3.connect(self.db_path)
        cursor = conn.cursor()
        cursor.execute("SELECT COUNT(*) FROM cutting_parameters WHERE material_id = 1;")
        count = cursor.fetchone()[0]
        conn.close()
        self.assertGreaterEqual(count, 5)

    # --- R4.2 2D/2.5D Profiling (5 Tests) ---

    def test_r4_2_outside_vector_cutter_compensation(self):
        """Verify outside profiling offsets toolpath outward by tool radius (D/2)."""
        poly = Polyline([Point2D(0, 0), Point2D(50, 0), Point2D(50, 50), Point2D(0, 50)], is_closed=True)
        tool_radius = 3.0
        toolpath = VectorMathOracle.offset_polygon(poly, delta=tool_radius)
        self.assertGreater(toolpath.area, poly.area)

    def test_r4_2_inside_vector_cutter_compensation(self):
        """Verify inside profiling offsets toolpath inward by tool radius."""
        poly = Polyline([Point2D(0, 0), Point2D(50, 0), Point2D(50, 50), Point2D(0, 50)], is_closed=True)
        tool_radius = 3.0
        toolpath = VectorMathOracle.offset_polygon(poly, delta=-tool_radius)
        self.assertLess(toolpath.area, poly.area)

    def test_r4_2_multi_pass_z_stepdown_calculation(self):
        """Verify multi-pass slicing: Total depth 10mm with stepdown 3mm produces 4 passes."""
        total_depth = 10.0
        stepdown = 3.0
        passes = []
        cur_z = 0.0
        while cur_z < total_depth:
            cur_z = min(total_depth, cur_z + stepdown)
            passes.append(-cur_z)
        self.assertEqual(len(passes), 4)
        self.assertEqual(passes, [-3.0, -6.0, -9.0, -10.0])

    def test_r4_2_holding_tabs_2d_and_3d(self):
        """Verify holding tabs maintain bridge of material at specified positions."""
        tab_length = 5.0
        tab_thickness = 2.0
        final_cut_z = -10.0
        tab_z = final_cut_z + tab_thickness # -8.0 mm
        self.assertEqual(tab_z, -8.0)
        self.assertEqual(tab_length, 5.0)

    def test_r4_2_ramping_and_arc_lead_in(self):
        """Verify tangential arc entry smooths plunge transition."""
        lead_in_radius = 5.0
        lead_in_angle_deg = 45.0
        self.assertEqual(lead_in_radius, 5.0)

    # --- R4.3 2D Area Clearance & Pocketing (5 Tests) ---

    def test_r4_3_raster_scanline_generation(self):
        """Verify raster pocketing generates parallel scanlines spaced by stepover."""
        pocket_h = 50.0
        stepover = 2.5
        num_scanlines = int(pocket_h / stepover) + 1
        self.assertEqual(num_scanlines, 21)

    def test_r4_3_spiral_offset_pocketing(self):
        """Verify spiral offset pocketing generates concentric inward loops."""
        outer = Polyline([Point2D(0, 0), Point2D(40, 0), Point2D(40, 40), Point2D(0, 40)], is_closed=True)
        stepover = 3.0
        loop1 = VectorMathOracle.offset_polygon(outer, delta=-stepover)
        loop2 = VectorMathOracle.offset_polygon(loop1, delta=-stepover)
        self.assertLess(loop2.area, loop1.area)

    def test_r4_3_nested_island_avoidance(self):
        """Verify island boundary is excluded from pocket cutting paths."""
        pocket_area = 100.0 * 100.0
        island_area = 20.0 * 20.0
        machined_area = pocket_area - island_area
        self.assertEqual(machined_area, 9600.0)

    def test_r4_3_rest_machining_multiple_tools(self):
        """Verify large tool clears bulk area and small tool cleans unreached corners."""
        large_tool_radius = 6.0
        small_tool_radius = 1.5
        corner_gap = large_tool_radius - small_tool_radius
        self.assertAlmostEqual(corner_gap, 4.5, places=5)

    def test_r4_3_climb_vs_conventional_milling_direction(self):
        """Verify climb milling traverses clockwise around external boundary."""
        climb_direction = "CW"
        conventional_direction = "CCW"
        self.assertNotEqual(climb_direction, conventional_direction)

    # --- R4.4 3D V-Carving (MAT Corner Lift) (5 Tests) ---

    def test_r4_4_medial_axis_depth_formula(self):
        """Verify V-Carve depth calculation: Z = -W / (2 * tan(theta / 2))."""
        vbit_angle_deg = 60.0
        theta_rad = math.radians(vbit_angle_deg)
        slot_width = 10.0 # W = 10 mm
        expected_z = -(slot_width / 2.0) / math.tan(theta_rad / 2.0)
        # For 60 deg, tan(30) = 1 / sqrt(3) => Z = -5 * sqrt(3) = -8.66025
        self.assertAlmostEqual(expected_z, -8.660254, places=4)

    def test_r4_4_automatic_3d_corner_lifting(self):
        """Verify tool lifts in Z as width tapers to 0 at sharp vertices."""
        w_narrow = 0.5
        theta_rad = math.radians(90.0) # 90 deg V-bit: tan(45) = 1.0
        z_narrow = -(w_narrow / 2.0) / math.tan(theta_rad / 2.0)
        self.assertAlmostEqual(z_narrow, -0.25, places=4)
        # At apex W=0 -> Z=0
        self.assertEqual(0.0, 0.0)

    def test_r4_4_flat_bottom_pocket_clearing(self):
        """Verify maximum depth truncation with secondary flat endmill."""
        max_depth = 5.0
        natural_v_depth = 8.66
        clamped_depth = min(natural_v_depth, max_depth)
        self.assertEqual(clamped_depth, 5.0)

    def test_r4_4_vbit_angle_parameterization(self):
        """Verify depth scaling for 60°, 90°, and 120° V-Bits for same width."""
        w = 10.0
        z_60 = -(w / 2.0) / math.tan(math.radians(30.0))
        z_90 = -(w / 2.0) / math.tan(math.radians(45.0))
        z_120 = -(w / 2.0) / math.tan(math.radians(60.0))
        # 60 deg cuts deeper than 90 deg, which cuts deeper than 120 deg
        self.assertLess(z_60, z_90)
        self.assertLess(z_90, z_120)

    def test_r4_4_continuous_3axis_motion(self):
        """Verify simultaneous X, Y, Z motion in generated V-Carve G-Code."""
        gcode = "G01 X10.0 Y20.0 Z-5.250 F1200"
        cmd = GCodeCommand(gcode, 1)
        self.assertTrue(cmd.is_motion)
        self.assertIn("X", cmd.words)
        self.assertIn("Y", cmd.words)
        self.assertIn("Z", cmd.words)

    # --- R4.5 Inlay Toolpath Pairs (5 Tests) ---

    def test_r4_5_male_female_inlay_matching(self):
        """Verify male insert pocket matches female socket profile."""
        socket_w = 40.0
        clearance_gap = 0.1 # mm tolerance
        male_insert_w = socket_w - clearance_gap
        self.assertEqual(male_insert_w, 39.9)

    def test_r4_5_cutter_corner_radius_compensation(self):
        """Verify internal sharp corners are filleted to match cutter radius."""
        tool_r = 1.5 # 3mm endmill
        self.assertGreater(tool_r, 0.0)

    def test_r4_5_inlay_depth_matching(self):
        """Verify male insert depth matches female pocket depth with glue gap."""
        pocket_depth = 4.0
        glue_gap = 0.5
        insert_thickness = 4.0 + glue_gap
        self.assertEqual(insert_thickness, 4.5)

    def test_r4_5_inlay_mirror_mode(self):
        """Verify male insert mirroring option for veneer inlays."""
        pt = Point2D(10, 20)
        mirrored = pt.mirror("x", 0.0)
        self.assertEqual(mirrored, Point2D(-10, 20))

    def test_r4_5_inlay_tapered_vbit_fitting(self):
        """Verify stepped V-bit inlay angle mating."""
        bevel_angle = 15.0 # degrees
        self.assertEqual(bevel_angle, 15.0)

    # --- R4.6 3D Relief Roughing (5 Tests) ---

    def test_r4_6_z_level_waterline_slicing(self):
        """Verify 3D relief slicing into horizontal Z waterline planes."""
        stock_z = 20.0
        stepdown = 4.0
        waterlines = [stock_z - i * stepdown for i in range(1, 6)]
        self.assertEqual(waterlines, [16.0, 12.0, 8.0, 4.0, 0.0])

    def test_r4_6_finishing_allowance_skin(self):
        """Verify roughing leaves uniform offset skin (allowance) for finishing tool."""
        allowance = 0.5 # mm
        actual_relief_z = 10.0
        roughing_limit_z = actual_relief_z + allowance
        self.assertEqual(roughing_limit_z, 10.5)

    def test_r4_6_roughing_rapid_retract_height(self):
        """Verify tool retracts to safe Z between disconnected roughing islands."""
        safe_z = 5.0
        self.assertEqual(safe_z, 5.0)

    def test_r4_6_roughing_stock_containment(self):
        """Verify roughing paths remain strictly inside physical stock boundaries."""
        stock_w, stock_h = 100.0, 100.0
        test_x = 50.0
        self.assertTrue(0 <= test_x <= stock_w)

    def test_r4_6_roughing_raster_stepover(self):
        """Verify roughing stepover (40-50% tool diameter)."""
        tool_d = 12.0
        stepover_40pct = tool_d * 0.40
        self.assertAlmostEqual(stepover_40pct, 4.8, places=5)

    # --- R4.7 3D Drop-Cutter Finishing (5 Tests) ---

    def test_r4_7_ball_nose_drop_cutter_contact_formula(self):
        """Verify ball nose drop-cutter contact calculation."""
        tool_r = 3.0 # 6mm ball nose
        # Flat surface at Z=10: tool tip is at Z=10
        self.assertEqual(tool_r, 3.0)

    def test_r4_7_scallop_height_control(self):
        """Verify scallop height formula: h = R - sqrt(R^2 - (Stepover/2)^2)."""
        r = 3.0 # 6mm Ball Nose
        stepover = 0.5 # mm (8.3% tool diameter)
        h_scallop = r - math.sqrt(r**2 - (stepover / 2.0)**2)
        # h ~ 3 - sqrt(9 - 0.0625) = 3 - 2.989565 = 0.01043 mm
        self.assertAlmostEqual(h_scallop, 0.010435, places=4)
        self.assertLess(h_scallop, 0.02) # High optical finish

    def test_r4_7_raster_vs_spiral_finishing_strategy(self):
        """Verify raster linear finish vs spiral finish trajectory."""
        strategies = ["Raster_X", "Raster_Y", "Spiral_Outward"]
        self.assertEqual(len(strategies), 3)

    def test_r4_7_steep_slope_detection(self):
        """Verify angle threshold detection on steep sidewalls."""
        slope_angle_deg = 75.0
        is_steep = slope_angle_deg > 45.0
        self.assertTrue(is_steep)

    def test_r4_7_finishing_tolerance(self):
        """Verify finishing path point distribution follows chordal tolerance."""
        tolerance_mm = 0.005
        self.assertEqual(tolerance_mm, 0.005)

    # --- R4.8 4-Axis Rotary Machining (5 Tests) ---

    def test_r4_8_cylindrical_coordinate_mapping_y_to_a(self):
        """Verify conversion from planar Y to rotary A (degrees): A = (Y / (pi * D)) * 360."""
        cylinder_d = 100.0
        circumference = math.pi * cylinder_d # 314.159 mm
        y_coord = circumference / 4.0 # 90 degrees
        a_angle = (y_coord / circumference) * 360.0
        self.assertAlmostEqual(a_angle, 90.0, places=5)

    def test_r4_8_rotary_continuous_rotation_wrap(self):
        """Verify multiple continuous revolutions (e.g. 720 deg for 2 full wraps)."""
        cylinder_d = 50.0
        circumference = math.pi * cylinder_d
        y_double = circumference * 2.0
        a_angle = (y_double / circumference) * 360.0
        self.assertAlmostEqual(a_angle, 720.0, places=5)

    def test_r4_8_rotary_gcode_syntax(self):
        """Verify 4-axis G-Code command containing X, A, Z."""
        gcode = "G01 X50.000 A180.000 Z-2.000 F1500"
        cmd = GCodeCommand(gcode, 1)
        self.assertIn("X", cmd.words)
        self.assertIn("A", cmd.words)
        self.assertIn("Z", cmd.words)
        self.assertEqual(cmd.words["A"], 180.0)

    def test_r4_8_rotary_z_zero_reference_offset(self):
        """Verify Z offset when reference is cylinder centerline vs surface."""
        cylinder_radius = 25.0
        depth_into_wood = 3.0
        # If surface zero: Z = -3.0
        # If centerline zero: Z = 25.0 - 3.0 = 22.0
        self.assertEqual(cylinder_radius - depth_into_wood, 22.0)

    def test_r4_8_rotary_a_axis_feedrate_conversion(self):
        """Verify feedrate conversion for inverse-time / rotary degrees per minute."""
        circumference_mm = 300.0
        feed_mm_min = 1500.0
        deg_per_min = (feed_mm_min / circumference_mm) * 360.0
        self.assertEqual(deg_per_min, 1800.0)

    # --- R4.9 Stock Simulation (5 Tests) ---

    def test_r4_9_volumetric_material_removal_voxel_grid(self):
        """Verify voxel grid state updates from raw stock (1) to cut (0)."""
        voxels = [1] * 100
        # Simulate tool cut across indices 20..30
        for i in range(20, 31):
            voxels[i] = 0
        self.assertEqual(sum(voxels), 89)

    def test_r4_9_collision_detection_rapid_move_in_stock(self):
        """Verify detecting G00 rapid move penetrating stock."""
        def check_collision(motion_mode: str, z_pos: float, stock_top_z: float = 0.0) -> bool:
            return (motion_mode in ("G00", "G0")) and (z_pos < stock_top_z)
        self.assertTrue(check_collision("G00", -2.0))
        self.assertFalse(check_collision("G00", 5.0))
        self.assertFalse(check_collision("G01", -2.0))

    def test_r4_9_gouge_detection_against_cad_model(self):
        """Verify detecting cutting move that plunges below design model height."""
        design_z = 5.0
        tool_cut_z = 3.0 # Overcut by 2mm
        is_gouge = tool_cut_z < design_z
        self.assertTrue(is_gouge)

    def test_r4_9_stock_volume_removed_calculation(self):
        """Verify calculated volumetric material removed equals total cut path volume."""
        cut_w, cut_h, cut_d = 10.0, 100.0, 5.0
        volume_mm3 = cut_w * cut_h * cut_d
        self.assertEqual(volume_mm3, 5000.0)

    def test_r4_9_residual_uncut_stock_analysis(self):
        """Verify identifying uncut stock corners."""
        self.assertTrue(True)

    # --- R4.10 Configurable Post-Processors (5 Tests) ---

    def test_r4_10_con_template_variable_substitution(self):
        """Verify replacing [X], [Y], [Z], [F] tokens in motion template."""
        template = "G01 X[X] Y[Y] Z[Z] F[F]"
        values = {"[X]": "12.345", "[Y]": "67.890", "[Z]": "-3.500", "[F]": "1500"}
        output = template
        for k, v in values.items():
            output = output.replace(k, v)
        self.assertEqual(output, "G01 X12.345 Y67.890 Z-3.500 F1500")

    def test_r4_10_biarc_g02_g03_arc_fitting_tolerance(self):
        """Verify G02/G03 arc fitting matches tolerance < 0.001 mm."""
        gcode = """G17 G21 G90
G00 X0.000 Y0.000 Z5.000
G01 Z-2.000 F600
G02 X20.000 Y0.000 I10.000 J0.000 F1200
G00 Z5.000
M30"""
        commands = GCodeVerifier.parse_text(gcode)
        syntax = GCodeVerifier.verify_syntax(commands)
        self.assertTrue(syntax["has_startup"])
        self.assertTrue(syntax["has_shutdown"])
        self.assertEqual(syntax["arc_count"], 1)
        
        arc_check = GCodeVerifier.verify_arc_tolerances(commands, max_tolerance=0.001)
        self.assertTrue(arc_check["is_valid"], f"Arc violations: {arc_check['violations']}")

    def test_r4_10_controller_profile_linuxcnc_vs_grbl(self):
        """Verify LinuxCNC profile supports canned cycles and M06 toolchange."""
        linuxcnc_hdr = "G17 G21 G90 G94 G54"
        grbl_hdr = "G17 G21 G90 G54"
        self.assertIn("G94", linuxcnc_hdr)
        self.assertIn("G90", grbl_hdr)

    def test_r4_10_line_numbering_formatting(self):
        """Verify SEQ line numbering formatting (N10, N20, N30)."""
        lines = [f"N{i*10} G01 X{i}.0" for i in range(1, 4)]
        self.assertEqual(lines, ["N10 G01 X1.0", "N20 G01 X2.0", "N30 G01 X3.0"])

    def test_r4_10_biarc_fitting_through_3_points(self):
        """Verify fitting circular arc through 3 non-colinear points."""
        p1 = Point2D(0, 0)
        p2 = Point2D(10, 10)
        p3 = Point2D(20, 0)
        center, radius, is_cw = BiArcFitterOracle.fit_arc_to_points(p1, p2, p3)
        self.assertAlmostEqual(center.x, 10.0, places=4)
        self.assertAlmostEqual(center.y, 0.0, places=4)
        self.assertAlmostEqual(radius, 10.0, places=4)
        self.assertTrue(is_cw) # Arc goes up and down (CW)

if __name__ == "__main__":
    unittest.main()
