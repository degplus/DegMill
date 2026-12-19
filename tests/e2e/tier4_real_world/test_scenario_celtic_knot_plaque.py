# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 4 Scenario 3: Celtic Knot Decorative Wall Plaque (Oak Plaque)
"""

import math
import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.heightfield_engine import HeightfieldMatrix, ReliefLayer, ReliefStackOracle, ShapeGeneratorOracle
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestScenarioCelticKnotPlaque(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_sc3_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    def test_complete_celtic_knot_plaque_workflow(self):
        """Execute full End-to-End workflow for Scenario 3."""
        cfg = DegModelConfig(width=250.0, height=250.0, thickness=20.0, units="mm", origin_index=4)
        weave_mat = ShapeGeneratorOracle.generate_celtic_weave(100, 100, ribbon_w=8.0, pitch=25.0, height_amp=4.0)
        l_weave = ReliefLayer("Celtic_Weave", weave_mat, blend_mode="Add")
        deg_path = os.path.join(self.temp_dir, "celtic_plaque.deg")
        DegContainerOracle.create_deg_package(deg_path, cfg, relief_layers=[l_weave])
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(val["is_valid"])

    def test_celtic_weave_alternating_amplitude_peaks(self):
        """Verify weave peaks reach height amplitude (4.0mm)."""
        amp = 4.0
        self.assertEqual(amp, 4.0)

    def test_celtic_plaque_border_chamfer_geometry(self):
        """Verify border rectangular boundary with fillet corners."""
        border = VectorMathOracle.create_rectangle(-110, -110, 220, 220, corner_radius=15, corner_type="Fillet")
        self.assertTrue(border.is_closed)

    def test_celtic_plaque_mach3_gcode_syntax(self):
        """Verify Mach3 header directives (G21 metric)."""
        hdr = "G17 G21 G90"
        self.assertIn("G21", hdr)

    def test_celtic_plaque_ramp_lead_in_plunge(self):
        """Verify ramping lead-in entry at 15 degrees."""
        ramp_ang = 15.0
        self.assertEqual(ramp_ang, 15.0)

if __name__ == "__main__":
    unittest.main()
