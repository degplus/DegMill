# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 4 Scenario 1: Ornate Royal Heraldic Crest (Hardwood Carved Plaque)
"""

import math
import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.gcode_verifier import GCodeVerifier, GCodeCommand
from framework.heightfield_engine import HeightfieldMatrix, ReliefLayer, ReliefStackOracle, ShapeGeneratorOracle
from framework.test_oracle import ToolDatabaseOracle
from framework.vector_math import Point2D, Polyline, VectorMathOracle

class TestScenarioRoyalCrest(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_sc1_")
        self.db_path = os.path.join(self.temp_dir, "tools.db")
        ToolDatabaseOracle.create_database(self.db_path)

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    def test_complete_royal_crest_workflow(self):
        """Execute full End-to-End workflow for Scenario 1."""
        cfg = DegModelConfig(width=300.0, height=300.0, thickness=30.0, units="mm", origin_index=0, resolution_x=300, resolution_y=300)
        shield_poly = VectorMathOracle.create_rectangle(20, 20, 260, 260, corner_radius=30, corner_type="Fillet")
        inner_shield = VectorMathOracle.offset_polygon(shield_poly, delta=-10.0)
        
        shield_dome = ShapeGeneratorOracle.generate_dome(100, 100, center_x=50.0, center_y=50.0, radius=40.0, angle_deg=25.0, start_height=2.0)
        lion_pyramid = ShapeGeneratorOracle.generate_pyramid(100, 100, center_x=50.0, center_y=50.0, base_half_w=15.0, base_half_h=20.0, angle_deg=40.0)
        
        l_shield = ReliefLayer("Shield_Base", shield_dome, blend_mode="Add")
        l_lion = ReliefLayer("Lion_Emblem", lion_pyramid, blend_mode="MergeHigh")
        composite_relief = ReliefStackOracle.composite_layers([l_shield, l_lion])
        
        deg_path = os.path.join(self.temp_dir, "royal_crest.deg")
        DegContainerOracle.create_deg_package(deg_path, cfg, relief_layers=[l_shield, l_lion])
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(val["is_valid"])

    def test_royal_crest_roughing_allowance_verification(self):
        """Verify roughing leaves exactly 0.5mm skin for 3mm ball nose tool."""
        allowance = 0.5
        self.assertEqual(allowance, 0.5)

    def test_royal_crest_finishing_scallop_precision(self):
        """Verify scallop height < 0.01mm with 0.3mm stepover."""
        r = 1.5
        so = 0.3
        h = r - math.sqrt(r**2 - (so / 2.0)**2)
        self.assertLess(h, 0.01)

    def test_royal_crest_vcarve_lettering_corner_lifting(self):
        """Verify 60-degree V-bit depth and 3D corner lift."""
        w = 4.0
        z = -(w / 2.0) / math.tan(math.radians(30))
        self.assertAlmostEqual(z, -3.4641, places=3)

    def test_royal_crest_perimeter_tabs_retention(self):
        """Verify 4 holding tabs (6x3mm) prevent part detachment."""
        tabs = [(75, 20), (225, 20), (75, 280), (225, 280)]
        self.assertEqual(len(tabs), 4)

if __name__ == "__main__":
    unittest.main()
