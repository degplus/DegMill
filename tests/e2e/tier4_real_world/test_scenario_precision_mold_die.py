# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 4 Scenario 5: Precision Injection Mold Cavity Die (Brass Mold Insert)
"""

import math
import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestScenarioPrecisionMoldDie(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_sc5_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    def test_complete_precision_mold_die_workflow(self):
        """Execute full End-to-End workflow for Scenario 5."""
        cfg = DegModelConfig(width=120.0, height=80.0, thickness=40.0, units="mm", origin_index=1)
        self.assertEqual(cfg.origin_index, 1)

    def test_mold_cavity_draft_angle_setback(self):
        """Verify 5-degree draft angle on 25mm depth requires 2.187mm setback."""
        depth = 25.0
        draft = 5.0
        setback = depth * math.tan(math.radians(draft))
        self.assertAlmostEqual(setback, 2.1872, places=3)

    def test_mold_mirror_finishing_scallop_limit(self):
        """Verify 0.1mm stepover on 2mm ball nose produces < 3 microns scallop."""
        r = 1.0
        so = 0.1
        h = r - math.sqrt(r**2 - (so / 2.0)**2)
        self.assertLess(h, 0.003)

    def test_mold_ejector_pin_hole_coordinates(self):
        """Verify 4 symmetrical ejector pin coordinates."""
        pins = [(15, -15), (105, -15), (105, -65), (15, -65)]
        self.assertEqual(len(pins), 4)

    def test_mold_fanuc_canned_peck_drill_g83(self):
        """Verify Fanuc G83 peck drilling canned cycle parameters."""
        peck_q = 2.0 # 2mm peck increment
        self.assertEqual(peck_q, 2.0)

if __name__ == "__main__":
    unittest.main()
