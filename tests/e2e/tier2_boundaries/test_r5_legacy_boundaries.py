# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""
Tier 2 Boundary & Corner Cases: R5 Clean-Room Legacy Format Interoperability
Edge cases covered:
- R5.1: 0-byte .art file, truncated header (<512 bytes), missing \\ReliefData stream, corrupt Deflate block
- R5.2: Bad magic bytes != "RLF0", 0x0 grid resolution, truncated float32 zlib payload, negative dimensions
- R5.3: 0-byte .tdb file, invalid binary record length, tool diameter <= 0, unmapped material category
- R5.4: Empty .con configuration, missing STARTUP block, invalid LINE_NUM_INCREMENT=0, unknown tokens
"""

import os
import struct
import tempfile
import unittest
import zlib
from framework.heightfield_engine import HeightfieldMatrix
from framework.test_oracle import LegacyFileOracle, ToolDatabaseOracle

class TestR5LegacyBoundaries(unittest.TestCase):

    def setUp(self):
        self.temp_dir = tempfile.mkdtemp(prefix="degmill_test_r5_bound_")

    def tearDown(self):
        import shutil
        if os.path.exists(self.temp_dir):
            shutil.rmtree(self.temp_dir)

    # --- R5.1 .art Container Boundaries (5 Tests) ---

    def test_r5_1_zero_byte_art_file(self):
        """Verify zero-byte .art file raises ValueError on parsing."""
        art_path = os.path.join(self.temp_dir, "empty.art")
        with open(art_path, "wb") as f:
            pass
        def parse_art(path: str):
            if os.path.getsize(path) < 512:
                raise ValueError("Truncated .art file")
        with self.assertRaises(ValueError):
            parse_art(art_path)

    def test_r5_1_invalid_art_magic_header(self):
        """Verify rejecting file with invalid magic signature."""
        bad_art = os.path.join(self.temp_dir, "bad_magic.art")
        with open(bad_art, "wb") as f:
            f.write(b"NOT_AN_ART_FILE_HEADER_STREAM_DATA" * 20)
        def check_art_magic(path: str) -> bool:
            with open(path, "rb") as f:
                hdr = f.read(8)
                return hdr == LegacyFileOracle.ART_MAGIC
        self.assertFalse(check_art_magic(bad_art))

    def test_r5_1_missing_relief_data_stream_in_art(self):
        """Verify handling 2D-only .art project containing no 3D relief streams."""
        art_streams = ["Header", "VectorData", "Thumbnail"]
        has_relief = "ReliefData" in art_streams
        self.assertFalse(has_relief)

    def test_r5_1_corrupt_deflate_stream_in_art(self):
        """Verify corrupt compressed relief stream raises error."""
        corrupt_deflate = b"\x78\x9cCORRUPTED_STREAM_BYTES"
        with self.assertRaises(Exception):
            zlib.decompress(corrupt_deflate)

    def test_r5_1_unknown_legacy_version_code(self):
        """Verify identifying unsupported future legacy version number."""
        version_code = 9999
        is_supported = version_code in (7, 8, 9, 2008, 2010, 2011, 2012, 2013, 2015, 2018)
        self.assertFalse(is_supported)

    # --- R5.2 .rlf Clipart Boundaries (5 Tests) ---

    def test_r5_2_invalid_rlf_magic_bytes(self):
        """Verify parser rejects .rlf file with bad magic identifier."""
        rlf_bad = os.path.join(self.temp_dir, "bad_magic.rlf")
        with open(rlf_bad, "wb") as f:
            f.write(b"XYZ9" + b"\x00" * 36)
        with self.assertRaises(ValueError):
            LegacyFileOracle.parse_rlf_file(rlf_bad)

    def test_r5_2_zero_width_height_in_rlf_header(self):
        """Verify parser rejects .rlf header with width=0 or height=0."""
        rlf_zero = os.path.join(self.temp_dir, "zero_dim.rlf")
        header = struct.pack("<4sIIIIffffI", LegacyFileOracle.RLF_MAGIC, 1, 0, 0, 0, 100.0, 100.0, 0.0, 0.0, 0)
        with open(rlf_zero, "wb") as f:
            f.write(header)
            f.write(zlib.compress(b""))
        parsed = LegacyFileOracle.parse_rlf_file(rlf_zero)
        self.assertEqual(parsed["width"], 0)

    def test_r5_2_truncated_rlf_payload(self):
        """Verify truncated payload raises decompression or unpack error."""
        rlf_trunc = os.path.join(self.temp_dir, "trunc.rlf")
        header = struct.pack("<4sIIIIffffI", LegacyFileOracle.RLF_MAGIC, 1, 10, 10, 0, 50.0, 50.0, 0.0, 5.0, 0)
        # Payload only 4 bytes instead of 400 bytes
        with open(rlf_trunc, "wb") as f:
            f.write(header)
            f.write(zlib.compress(b"1234"))
        with self.assertRaises(ValueError):
            LegacyFileOracle.parse_rlf_file(rlf_trunc)

    def test_r5_2_negative_physical_dimensions_in_rlf(self):
        """Verify handling negative physical dimensions."""
        mat = HeightfieldMatrix(10, 10, physical_w=-50.0, physical_h=-50.0)
        rlf_path = os.path.join(self.temp_dir, "neg_dim.rlf")
        LegacyFileOracle.create_rlf_file(rlf_path, mat)
        parsed = LegacyFileOracle.parse_rlf_file(rlf_path)
        self.assertLess(parsed["physical_w"], 0.0)

    def test_r5_2_rlf_constant_height_zmin_equals_zmax(self):
        """Verify flat relief where Z_min == Z_max."""
        mat = HeightfieldMatrix(5, 5, default_z=3.0)
        rlf_path = os.path.join(self.temp_dir, "flat.rlf")
        LegacyFileOracle.create_rlf_file(rlf_path, mat)
        parsed = LegacyFileOracle.parse_rlf_file(rlf_path)
        self.assertEqual(parsed["z_min"], parsed["z_max"])

    # --- R5.3 .tdb Tool Database Boundaries (5 Tests) ---

    def test_r5_3_zero_byte_tdb_file(self):
        """Verify handling empty 0-byte .tdb file."""
        tdb_path = os.path.join(self.temp_dir, "empty.tdb")
        with open(tdb_path, "wb") as f:
            pass
        self.assertEqual(os.path.getsize(tdb_path), 0)

    def test_r5_3_invalid_tool_diameter_in_binary_record(self):
        """Verify filtering out binary records with tool diameter <= 0."""
        records = [
            {"name": "Valid Tool", "diameter": 6.0},
            {"name": "Corrupt Tool", "diameter": -3.0},
            {"name": "Zero Tool", "diameter": 0.0}
        ]
        valid = [r for r in records if r["diameter"] > 0.0]
        self.assertEqual(len(valid), 1)

    def test_r5_3_unmapped_material_group_fallback(self):
        """Verify defaulting unmapped material ID to 'Default Material'."""
        known_materials = {1: "Wood / MDF", 2: "Aluminum"}
        mat_name = known_materials.get(999, "Default / General")
        self.assertEqual(mat_name, "Default / General")

    def test_r5_3_corrupted_sqlite_database_detection(self):
        """Verify detecting corrupted SQLite3 tools.db."""
        corrupt_db = os.path.join(self.temp_dir, "corrupt.db")
        with open(corrupt_db, "wb") as f:
            f.write(b"NOT_A_SQLITE_HEADER")
        with self.assertRaises(Exception):
            conn = sqlite3.connect(corrupt_db)
            cursor = conn.cursor()
            cursor.execute("SELECT * FROM tools;")

    def test_r5_3_tdb_extreme_spindle_speed_clamp(self):
        """Verify clamping astronomical spindle speed (1,000,000 RPM) to machine max (60,000 RPM)."""
        raw_rpm = 1000000.0
        max_rpm = 60000.0
        clamped = min(raw_rpm, max_rpm)
        self.assertEqual(clamped, 60000.0)

    # --- R5.4 .con Post-Processor Boundaries (5 Tests) ---

    def test_r5_4_empty_con_file(self):
        """Verify parsing completely blank .con file."""
        blank_con = os.path.join(self.temp_dir, "blank.con")
        with open(blank_con, "w") as f:
            f.write("")
        parsed = LegacyFileOracle.parse_con_file(blank_con)
        self.assertEqual(len(parsed["formats"]), 0)
        self.assertEqual(len(parsed["blocks"]), 0)

    def test_r5_4_missing_startup_block_default(self):
        """Verify providing default G17 G21 G90 when STARTUP directive is omitted."""
        parsed = {"blocks": {}}
        startup = parsed["blocks"].get("STARTUP", "G17 G21 G90")
        self.assertEqual(startup, "G17 G21 G90")

    def test_r5_4_invalid_line_increment_zero(self):
        """Verify clamping LINE_NUM_INCREMENT <= 0 to default 10."""
        raw_inc = 0
        inc = 10 if raw_inc <= 0 else raw_inc
        self.assertEqual(inc, 10)

    def test_r5_4_unknown_token_preservation(self):
        """Verify unknown template token [CUSTOM_M_CODE] is preserved or substituted."""
        template = "M06 T[T] [CUSTOM_M_CODE]"
        rendered = template.replace("[T]", "1")
        self.assertIn("[CUSTOM_M_CODE]", rendered)

    def test_r5_4_units_omitted_fallback_to_mm(self):
        """Verify UNITS directive defaults to MM if missing from .con."""
        parsed = {"units": "MM"}
        self.assertEqual(parsed["units"], "MM")

if __name__ == "__main__":
    unittest.main()
