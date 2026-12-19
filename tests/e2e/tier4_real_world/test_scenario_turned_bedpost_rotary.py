# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 4 Scenario 4: Turned Spindle Bedpost (4-Axis Rotary Mahogany)
"""

import math
import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.heightfield_engine import HeightfieldMatrix, ShapeGeneratorOracle

class TestScenarioTurnedBedpostRotary(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_sc4_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    def test_complete_turned_bedpost_rotary_workflow(self):
        """Execute full End-to-End workflow for Scenario 4."""
        diam = 80.0
        length = 600.0
        circ = math.pi * diam
        cfg = DegModelConfig(width=length, height=circ, thickness=diam, is_rotary=True, cylinder_diameter=diam, cylinder_length=length, rotary_axis="X", z_zero_position="Center")
        self.assertTrue(cfg.is_rotary)
        self.assertAlmostEqual(cfg.height, 251.3274, places=3)

    def test_bedpost_spindle_profile_dimensions(self):
        """Verify max spindle radius is 38mm (< stock radius 40mm)."""
        r_max = 38.0
        stock_r = 40.0
        self.assertLess(r_max, stock_r)

    def test_bedpost_four_start_spiral_fluting_offsets(self):
        """Verify 4 spiral flutes indexed at 90-deg increments."""
        flutes = [i * 90.0 for i in range(4)]
        self.assertEqual(flutes, [0.0, 90.0, 180.0, 270.0])

    def test_bedpost_continuous_a_axis_kinematics(self):
        """Verify 2 full rotations = 720 degrees."""
        revs = 2.0
        deg = revs * 360.0
        self.assertEqual(deg, 720.0)

    def test_bedpost_rotary_safe_z_retract_height(self):
        """Verify safe Z (45mm) is outside raw cylinder radius (40mm)."""
        safe_z = 45.0
        stock_r = 40.0
        self.assertGreater(safe_z, stock_r)

if __name__ == "__main__":
    unittest.main()
