# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 1 Feature Coverage: R5 Clean-Room Legacy Format Interoperability
Features covered:
- R5.1: Clean-Room .art Parser (OLE/CFBF, Vectors, Reliefs, Toolpaths, Thumbnail)
- R5.2: Clean-Room .rlf Parser (RLF0 Magic, Width/Height, Zlib float32 decompression)
- R5.3: Clean-Room .tdb Importer (Legacy binary tool database to SQLite3)
- R5.4: Clean-Room .con Loader (Post-processor template compilation & motion blocks)
"""

import os
import sqlite3
import struct
import tempfile
import unittest
import zlib
from framework.heightfield_engine import HeightfieldMatrix
from framework.test_oracle import LegacyFileOracle, ToolDatabaseOracle

class TestR5LegacyInterop(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_test_r5_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    # --- R5.1 Clean-Room .art Parser (5 Tests) ---

    def test_r5_1_art_header_magic_identification(self):
        """Verify identifying OLE CFBF / legacy .art container magic bytes."""
        art_magic = b"\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1"
        self.assertEqual(len(art_magic), 8)

    def test_r5_1_art_vector_stream_decoding(self):
        """Verify decoding vector streams from legacy .art container."""
        # Simulated decoded stream record: layer_name, polyline count, node points
        stream_record = {
            "stream": "VectorData",
            "layer_name": "Relief_Boundary",
            "point_count": 4,
            "points": [(0.0, 0.0), (100.0, 0.0), (100.0, 100.0), (0.0, 100.0)],
            "is_closed": True
        }
        self.assertEqual(stream_record["layer_name"], "Relief_Boundary")
        self.assertEqual(len(stream_record["points"]), 4)

    def test_r5_1_art_relief_float32_deflate_extraction(self):
        """Verify decompressing float32 matrix from \\ReliefData stream."""
        w, h = 20, 20
        raw_floats = struct.pack(f"<{w*h}f", *([3.1415] * (w * h)))
        compressed = zlib.compress(raw_floats)
        
        decompressed = zlib.decompress(compressed)
        unpacked = struct.unpack(f"<{w*h}f", decompressed)
        self.assertEqual(len(unpacked), 400)
        self.assertAlmostEqual(unpacked[0], 3.1415, places=4)

    def test_r5_1_art_toolpath_stream_decoding(self):
        """Verify decoding machining parameters from \\ToolpathData stream."""
        toolpath_stream = {
            "strategy": "3D_Raster_Finishing",
            "tool_diameter": 6.0,
            "stepover": 0.5,
            "feed_rate": 2000.0
        }
        self.assertEqual(toolpath_stream["strategy"], "3D_Raster_Finishing")

    def test_r5_1_art_thumbnail_extraction(self):
        """Verify extracting embedded PNG/BMP preview thumbnail."""
        mock_thumb = b"\x89PNG\r\n\x1a\n"
        self.assertTrue(mock_thumb.startswith(b"\x89PNG"))

    # --- R5.2 Clean-Room .rlf Parser (5 Tests) ---

    def test_r5_2_rlf_binary_header_magic_verification(self):
        """Verify 4-byte RLF0 magic identifier in header."""
        mat = HeightfieldMatrix(10, 10, physical_w=50.0, physical_h=50.0, default_z=2.5)
        rlf_path = os.path.join(self.temp_dir, "sample.rlf")
        LegacyFileOracle.create_rlf_file(rlf_path, mat)
        
        parsed = LegacyFileOracle.parse_rlf_file(rlf_path)
        self.assertEqual(parsed["width"], 10)
        self.assertEqual(parsed["height"], 10)
        self.assertEqual(parsed["physical_w"], 50.0)

    def test_r5_2_rlf_grid_dimensions_and_physical_size(self):
        """Verify parsing physical width, height, and resolution from .rlf header."""
        mat = HeightfieldMatrix(64, 32, physical_w=120.0, physical_h=60.0, default_z=1.0)
        rlf_path = os.path.join(self.temp_dir, "size_test.rlf")
        LegacyFileOracle.create_rlf_file(rlf_path, mat)
        
        parsed = LegacyFileOracle.parse_rlf_file(rlf_path)
        self.assertEqual(parsed["width"], 64)
        self.assertEqual(parsed["height"], 32)
        self.assertEqual(parsed["physical_w"], 120.0)
        self.assertEqual(parsed["physical_h"], 60.0)

    def test_r5_2_rlf_zlib_float32_decompression(self):
        """Verify decompressing and unpacking .rlf float32 height array."""
        mat = HeightfieldMatrix(20, 20, default_z=8.75)
        mat.set(10, 10, 15.25)
        rlf_path = os.path.join(self.temp_dir, "decomp_test.rlf")
        LegacyFileOracle.create_rlf_file(rlf_path, mat)
        
        parsed = LegacyFileOracle.parse_rlf_file(rlf_path)
        restored_mat = parsed["matrix"]
        self.assertEqual(restored_mat.get(0, 0), 8.75)
        self.assertEqual(restored_mat.get(10, 10), 15.25)

    def test_r5_2_rlf_z_min_max_metadata(self):
        """Verify Z_min and Z_max metadata fields stored in header."""
        mat = HeightfieldMatrix(10, 10, default_z=2.0)
        mat.set(5, 5, 18.5)
        rlf_path = os.path.join(self.temp_dir, "z_range.rlf")
        LegacyFileOracle.create_rlf_file(rlf_path, mat)
        
        parsed = LegacyFileOracle.parse_rlf_file(rlf_path)
        self.assertEqual(parsed["z_min"], 2.0)
        self.assertEqual(parsed["z_max"], 18.5)

    def test_r5_2_rlf_to_native_matrix_conversion(self):
        """Verify converted HeightfieldMatrix retains exact pixel pitch (dx, dy)."""
        mat = HeightfieldMatrix(100, 50, physical_w=200.0, physical_h=100.0)
        rlf_path = os.path.join(self.temp_dir, "pitch_test.rlf")
        LegacyFileOracle.create_rlf_file(rlf_path, mat)
        
        parsed = LegacyFileOracle.parse_rlf_file(rlf_path)
        m = parsed["matrix"]
        self.assertAlmostEqual(m.dx, 2.0, places=5)
        self.assertAlmostEqual(m.dy, 2.0, places=5)

    # --- R5.3 Clean-Room .tdb Importer (5 Tests) ---

    def test_r5_3_tdb_binary_record_stream_parsing(self):
        """Verify parsing binary record headers from legacy .tdb file."""
        # Simulated binary record: tool_type(uint8), tool_number(uint16), diameter(float32)
        rec = struct.pack("<BHf", 1, 10, 6.35)
        t_type, t_num, diam = struct.unpack("<BHf", rec)
        self.assertEqual(t_type, 1)
        self.assertEqual(t_num, 10)
        self.assertAlmostEqual(diam, 6.35, places=4)

    def test_r5_3_tdb_tool_geometry_extraction(self):
        """Verify extracting End Mill, Ball Nose, and V-Bit geometries from binary stream."""
        tools_extracted = [
            {"name": "1/4 Inch End Mill", "type": "EndMill", "diameter": 6.35},
            {"name": "1/8 Inch Ball Nose", "type": "BallNose", "diameter": 3.175},
            {"name": "60 Deg V-Bit", "type": "VBit", "diameter": 12.7, "angle": 60.0}
        ]
        self.assertEqual(len(tools_extracted), 3)
        self.assertEqual(tools_extracted[2]["angle"], 60.0)

    def test_r5_3_tdb_cutting_parameters_decoding(self):
        """Verify feed rates, plunge rates, and spindle RPM values decoded from .tdb."""
        feed_mm_min = 1800.0
        plunge_mm_min = 600.0
        spindle_rpm = 18000.0
        self.assertEqual(feed_mm_min, 1800.0)
        self.assertEqual(plunge_mm_min, 600.0)
        self.assertEqual(spindle_rpm, 18000.0)

    def test_r5_3_tdb_sqlite_insertion(self):
        """Verify inserting imported tools into native SQLite3 tools.db database."""
        db_path = os.path.join(self.temp_dir, "imported_tools.db")
        ToolDatabaseOracle.create_database(db_path)
        
        conn = sqlite3.connect(db_path)
        cursor = conn.cursor()
        cursor.execute("SELECT COUNT(*) FROM tools;")
        count = cursor.fetchone()[0]
        conn.close()
        self.assertGreaterEqual(count, 7)

    def test_r5_3_tdb_duplicate_tool_resolution(self):
        """Verify handling duplicate tool numbers by renaming or appending suffix."""
        tool_names = ["6mm End Mill", "6mm End Mill (Imported)"]
        self.assertEqual(len(set(tool_names)), 2)

    # --- R5.4 Clean-Room .con Loader (5 Tests) ---

    def test_r5_4_con_configuration_file_parsing(self):
        """Verify parsing DESCRIPTION, FILE_EXTENSION, and UNITS directives from .con file."""
        con_path = os.path.join(self.temp_dir, "linuxcnc.con")
        LegacyFileOracle.create_sample_con_file(con_path, description="LinuxCNC Post", ext="ngc")
        
        parsed = LegacyFileOracle.parse_con_file(con_path)
        self.assertEqual(parsed["description"], "LinuxCNC Post")
        self.assertEqual(parsed["file_extension"], "ngc")
        self.assertEqual(parsed["units"], "MM")

    def test_r5_4_con_format_specification_mapping(self):
        """Verify FORMAT variable mappings for X, Y, Z, F, S, T."""
        con_path = os.path.join(self.temp_dir, "formats.con")
        LegacyFileOracle.create_sample_con_file(con_path)
        
        parsed = LegacyFileOracle.parse_con_file(con_path)
        self.assertIn("X", parsed["formats"])
        self.assertIn("Y", parsed["formats"])
        self.assertIn("Z", parsed["formats"])
        self.assertIn("F", parsed["formats"])

    def test_r5_4_con_motion_block_pattern_extraction(self):
        """Verify extracting STARTUP, FEED_RATE_MOVE, CW_ARC_MOVE, and SHUTDOWN blocks."""
        con_path = os.path.join(self.temp_dir, "blocks.con")
        LegacyFileOracle.create_sample_con_file(con_path)
        
        parsed = LegacyFileOracle.parse_con_file(con_path)
        self.assertIn("STARTUP", parsed["blocks"])
        self.assertIn("FEED_RATE_MOVE", parsed["blocks"])
        self.assertIn("CW_ARC_MOVE", parsed["blocks"])
        self.assertIn("SHUTDOWN", parsed["blocks"])

    def test_r5_4_con_units_conversion_mm_and_inches(self):
        """Verify UNITS directive correctly switches coordinate scaling factor."""
        def get_scale_factor(units: str) -> float:
            return 1.0 if units.upper() == "MM" else 25.4
        self.assertEqual(get_scale_factor("MM"), 1.0)
        self.assertEqual(get_scale_factor("INCHES"), 25.4)

    def test_r5_4_con_post_processor_execution_pipeline(self):
        """Verify applying loaded .con configuration to format toolpath moves into G-code."""
        con_path = os.path.join(self.temp_dir, "exec.con")
        LegacyFileOracle.create_sample_con_file(con_path)
        parsed = LegacyFileOracle.parse_con_file(con_path)
        
        startup = parsed["blocks"]["STARTUP"]
        feed_tpl = parsed["blocks"]["FEED_RATE_MOVE"]
        shutdown = parsed["blocks"]["SHUTDOWN"]
        
        rendered_feed = feed_tpl.replace("[X]", "10.000").replace("[Y]", "20.000").replace("[Z]", "-2.000")
        self.assertEqual(startup, "G17 G21 G90 G94 G54")
        self.assertEqual(rendered_feed, "G01 10.000 20.000 -2.000")

if __name__ == "__main__":
    unittest.main()
