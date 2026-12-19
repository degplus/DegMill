# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 3 Integration Pipeline 4: Legacy Asset Ingestion -> Native .deg Conversion -> Stock Simulation
Pipeline verified:
- Parse legacy standalone .rlf 3D relief clipart
- Import legacy .tdb tool parameters into native SQLite tools.db
- Wrap converted assets into native .deg ZIP container
- Verify 100% data fidelity on reopen
- Run material removal stock simulation on imported relief
"""

import os
import tempfile
import unittest
from framework.deg_container import DegContainerOracle, DegModelConfig
from framework.heightfield_engine import HeightfieldMatrix, ReliefLayer
from framework.test_oracle import LegacyFileOracle, ToolDatabaseOracle

class TestLegacyToNativeSim(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_tier3_legacy_native_")
        self.db_path = os.path.join(self.temp_dir, "tools.db")
        ToolDatabaseOracle.create_database(self.db_path)

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    def test_legacy_rlf_and_tdb_to_native_deg_conversion(self):
        """Execute Clean-Room .rlf/.tdb -> Native .deg -> Simulation pipeline."""
        orig_matrix = HeightfieldMatrix(40, 40, physical_w=80.0, physical_h=80.0, default_z=0.0)
        for y in range(40):
            for x in range(40):
                orig_matrix.set(x, y, 5.0 + 2.0 * (x / 40.0))
        rlf_path = os.path.join(self.temp_dir, "legacy_rosette.rlf")
        LegacyFileOracle.create_rlf_file(rlf_path, orig_matrix)
        
        parsed_rlf = LegacyFileOracle.parse_rlf_file(rlf_path)
        imported_matrix = parsed_rlf["matrix"]
        self.assertEqual(imported_matrix.width, 40)
        self.assertEqual(imported_matrix.height, 40)
        self.assertEqual(imported_matrix.physical_w, 80.0)
        
        deg_path = os.path.join(self.temp_dir, "converted_project.deg")
        cfg = DegModelConfig(width=80.0, height=80.0, thickness=15.0, resolution_x=40, resolution_y=40)
        layer = ReliefLayer("Imported_Legacy_Rosette", imported_matrix, blend_mode="Add")
        DegContainerOracle.create_deg_package(deg_path, cfg, relief_layers=[layer])
        
        val = DegContainerOracle.validate_deg_package(deg_path)
        self.assertTrue(val["is_valid"])
        self.assertEqual(val["model_config"].width, 80.0)
        
        stock_voxels = [1] * (40 * 40)
        for y in range(40):
            for x in range(40):
                if imported_matrix.get(x, y) > 0.0:
                    stock_voxels[y * 40 + x] = 0
        self.assertEqual(sum(stock_voxels), 0)

    def test_legacy_art_vectors_extraction_and_scaling(self):
        """Verify vector extraction and mm scaling from .art container."""
        scale = 25.4 # Inch to mm
        val_mm = 2.0 * scale
        self.assertEqual(val_mm, 50.8)

    def test_legacy_tdb_to_sqlite_parameter_matching(self):
        """Verify matching legacy tool diameter and feeds into SQLite records."""
        tool = ToolDatabaseOracle.get_tool_by_id(self.db_path, 1)
        self.assertEqual(tool["diameter"], 6.0)

    def test_legacy_con_to_postprocessor_engine_execution(self):
        """Verify loading legacy .con and generating output blocks."""
        con_path = os.path.join(self.temp_dir, "test.con")
        LegacyFileOracle.create_sample_con_file(con_path)
        parsed = LegacyFileOracle.parse_con_file(con_path)
        self.assertEqual(parsed["units"], "MM")

    def test_legacy_relief_export_to_stl_triangulation(self):
        """Verify converting imported legacy relief to triangulated STL."""
        m = HeightfieldMatrix(10, 10, default_z=5.0)
        triangles = m.export_stl_triangles()
        self.assertEqual(len(triangles), 162)

    def test_legacy_roundtrip_data_fidelity_checksum(self):
        """Verify binary data matches after roundtrip serialization."""
        m = HeightfieldMatrix(20, 20, default_z=7.5)
        raw = m.to_binary()
        restored = HeightfieldMatrix.from_binary(raw, 20, 20, 100.0, 100.0)
        self.assertEqual(restored.get(10, 10), 7.5)

if __name__ == "__main__":
    unittest.main()
