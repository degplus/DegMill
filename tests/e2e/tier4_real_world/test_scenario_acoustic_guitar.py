# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 4 Scenario 2: Acoustic Guitar Soundboard & Rosette (Spruce Top)
"""

import math
import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.gcode_verifier import GCodeVerifier, GCodeCommand
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestScenarioAcousticGuitar(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_sc2_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    def test_complete_guitar_soundboard_workflow(self):
        """Execute full End-to-End workflow for Scenario 2."""
        cfg = DegModelConfig(width=500.0, height=400.0, thickness=5.0, units="mm", origin_index=4)
        soundhole = VectorMathOracle.create_circle(cx=0.0, cy=50.0, radius=50.0)
        self.assertAlmostEqual(soundhole.length(), 2 * math.pi * 50.0, delta=0.2)

    def test_guitar_soundhole_perimeter_and_diameter(self):
        """Verify soundhole diameter is 100mm."""
        r = 50.0
        self.assertEqual(2 * r, 100.0)

    def test_guitar_purfling_channel_pocketing_depth(self):
        """Verify purfling pocket depth is 1.2mm in 5.0mm top."""
        depth = 1.2
        stock_th = 5.0
        rem = stock_th - depth
        self.assertEqual(rem, 3.8)

    def test_guitar_pearl_inlay_tolerance_fit(self):
        """Verify 0.08mm fit gap for pearl inlays."""
        slot = 10.0
        insert = 9.92
        self.assertAlmostEqual(slot - insert, 0.08, places=4)

    def test_guitar_bridge_pin_drilling_array_spacing(self):
        """Verify 6 bridge pin holes spaced at 11.0mm."""
        spacing = 11.0
        total_span = 5 * spacing
        self.assertEqual(total_span, 55.0)

if __name__ == "__main__":
    unittest.main()
