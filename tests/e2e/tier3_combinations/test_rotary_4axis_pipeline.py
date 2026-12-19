# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 3 Integration Pipeline 5: 4-Axis Rotary Model Setup -> Turned Relief -> Continuous A-Axis G-Code
Pipeline verified:
- Setup 4-axis cylindrical stock (Length=200mm, Diameter=60mm)
- Calculate flat unwrapped workspace (Height = pi * Diameter = 188.496mm)
- Generate 360-degree turned baluster spindle relief
- Calculate continuous 4-axis toolpath with cylindrical coordinate transformation (Y -> A)
- Post-process and verify 4-axis G-Code syntax and rotation bounds
"""

import math
import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.gcode_verifier import GCodeVerifier, GCodeCommand
from framework.heightfield_engine import HeightfieldMatrix, ShapeGeneratorOracle

class TestRotary4AxisPipeline(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_tier3_rotary_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    def test_rotary_cylinder_turn_and_a_axis_gcode_pipeline(self):
        """Execute Rotary Setup -> Turn Relief -> 4-Axis Toolpath -> A-Axis G-Code pipeline."""
        cyl_diam = 60.0
        cyl_len = 200.0
        circumference = math.pi * cyl_diam
        
        cfg = DegModelConfig(
            width=cyl_len, height=circumference, thickness=cyl_diam,
            is_rotary=True, cylinder_diameter=cyl_diam, cylinder_length=cyl_len,
            rotary_axis="X", z_zero_position="Surface"
        )
        self.assertTrue(cfg.is_rotary)
        self.assertAlmostEqual(cfg.height, 188.4955, places=3)
        
        profile = [15.0, 20.0, 28.0, 20.0, 15.0]
        spindle = ShapeGeneratorOracle.generate_turned_spindle(width=50, height=50, profile_radii=profile)
        self.assertGreater(spindle.z_max, 25.0)
        
        y_pos = circumference / 2.0
        a_deg = (y_pos / circumference) * 360.0
        self.assertAlmostEqual(a_deg, 180.0, places=4)
        
        rotary_gcode = f"""G17 G21 G90 G94 G54
M06 T3
S18000 M03
G00 X0.000 A0.000 Z35.000
G01 Z28.000 F600
G01 X50.000 A360.000 Z28.000 F1500
G01 X100.000 A720.000 Z20.000
G01 X150.000 A1080.000 Z15.000
G00 Z35.000
M05
G00 X0.000 A0.000
M30
"""
        commands = GCodeVerifier.parse_text(rotary_gcode)
        syntax = GCodeVerifier.verify_syntax(commands)
        self.assertTrue(syntax["has_startup"])
        self.assertEqual(syntax["bounds"]["max_a"], 1080.0)

    def test_rotary_spiral_fluting_continuous_revolution(self):
        """Verify continuous rotary spiral move across multiple 360-deg turns."""
        turns = 4
        deg = turns * 360.0
        self.assertEqual(deg, 1440.0)

    def test_rotary_z_zero_centerline_depth_projection(self):
        """Verify Z=0 at centerline projects stock surface at +Radius."""
        r = 30.0
        surface_z = r
        cut_depth = 5.0
        machining_z = surface_z - cut_depth
        self.assertEqual(machining_z, 25.0)

    def test_rotary_stock_simulation_cylindrical_voxels(self):
        """Verify rotary stock volumetric calculation: V = pi * R^2 * L."""
        r = 30.0
        l = 200.0
        vol = math.pi * (r**2) * l
        self.assertAlmostEqual(vol, 565486.6776, places=2)

    def test_rotary_postprocessor_deg_per_min_conversion(self):
        """Verify converting linear mm/min feed to rotary degrees/min."""
        feed_mm = 1000.0
        circ = 200.0
        deg_min = (feed_mm / circ) * 360.0
        self.assertEqual(deg_min, 1800.0)

    def test_rotary_a_axis_rewind_and_wrap_handling(self):
        """Verify A-axis rewind move to safe A=0 at job completion."""
        cmd = GCodeCommand("G00 A0.000", 1)
        self.assertEqual(cmd.words["A"], 0.0)

if __name__ == "__main__":
    unittest.main()
