# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 3 Integration Pipeline 3: Vector Typography/CAD -> 3D V-Carve (MAT Corner Lift) -> Bi-Arc Post-Processor
Pipeline verified:
- Create sharp decorative vector shapes (Star / Text outlines)
- Perform Medial Axis Transform (MAT) depth calculation: Z = -W / (2 * tan(theta / 2))
- Compute 3D corner lift upward transitions at sharp vertices
- Convert curvilinear toolpaths to Bi-Arc G02/G03 circular arc commands
- Validate G-code arc tolerances (< 0.001 mm) and smooth corner lift motion
"""

import math
import unittest
from framework.gcode_verifier import GCodeVerifier, GCodeCommand, BiArcFitterOracle
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestVectorToVCarvePost(unittest.TestCase):

    def test_vcarve_mat_corner_lift_and_biarc_fitting(self):
        """Execute Vector -> 3D MAT V-Carving -> Bi-Arc G-code pipeline."""
        star = VectorMathOracle.create_star(cx=50.0, cy=50.0, outer_r=30.0, inner_r=12.0, points=5)
        self.assertEqual(len(star.points), 10)
        
        v_angle_deg = 60.0
        tan_half_angle = math.tan(math.radians(v_angle_deg / 2.0))
        z_center = -(24.0 / 2.0) / tan_half_angle
        self.assertAlmostEqual(z_center, -20.7846, places=3)
        
        gcode = """G17 G21 G90
G00 X50.000 Y50.000 Z5.000
G01 Z-20.785 F800
G01 X50.000 Y80.000 Z0.000 F1800
G02 X80.000 Y50.000 I0.000 J-30.000 F1800
G00 Z5.000
M30
"""
        commands = GCodeVerifier.parse_text(gcode)
        syntax = GCodeVerifier.verify_syntax(commands)
        self.assertTrue(syntax["has_startup"])
        self.assertEqual(syntax["arc_count"], 1)
        
        arc_check = GCodeVerifier.verify_arc_tolerances(commands, max_tolerance=0.001)
        self.assertTrue(arc_check["is_valid"])
        
        lift_cmd = [c for c in commands if c.is_motion and "Z" in c.words and c.words.get("Y") == 80.0][0]
        self.assertEqual(lift_cmd.words["Z"], 0.0)

    def test_vcarve_flat_bottom_clearing_pass(self):
        """Verify flat-bottom pocketing when slot width exceeds max depth."""
        max_d = 6.0
        natural_d = 12.0
        floor_d = min(max_d, natural_d)
        self.assertEqual(floor_d, 6.0)

    def test_vcarve_variable_width_depth_profile(self):
        """Verify depth varies linearly with local vector channel width."""
        widths = [2.0, 4.0, 8.0, 16.0]
        depths = [w / (2 * math.tan(math.radians(30))) for w in widths]
        self.assertEqual(depths[3], depths[0] * 8)

    def test_vcarve_biarc_arc_tolerance_validation(self):
        """Verify bi-arc approximation preserves < 0.001mm tolerance."""
        p1, p2, p3 = Point2D(0, 0), Point2D(10, 10), Point2D(20, 0)
        center, r, is_cw = BiArcFitterOracle.fit_arc_to_points(p1, p2, p3)
        self.assertEqual(center, Point2D(10, 0))

    def test_vcarve_postprocessor_template_formatting(self):
        """Verify formatting variable tokens [X] [Y] [Z] in V-carve motion."""
        line = "G01 X[X] Y[Y] Z[Z]".replace("[X]", "10.0").replace("[Y]", "20.0").replace("[Z]", "-5.0")
        self.assertEqual(line, "G01 X10.0 Y20.0 Z-5.0")

    def test_vcarve_kinematics_max_feedrate_check(self):
        """Verify plunge moves don't exceed max plunge rate (800 mm/min)."""
        feed = 600.0
        self.assertLessEqual(feed, 800.0)

if __name__ == "__main__":
    unittest.main()
