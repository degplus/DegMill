# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""Authoritative Test Oracle for Legacy Clean-Room Formats, Tool Database, and Interop."""

import os
import sqlite3
import struct
import zlib
from typing import Dict, Any, List, Optional
from .heightfield_engine import HeightfieldMatrix

class ToolDatabaseOracle:
    """Oracle for SQLite3 tools.db schema creation, query, and validation."""

    @staticmethod
    def create_database(db_path: str) -> None:
        if os.path.exists(db_path):
            os.remove(db_path)
        conn = sqlite3.connect(db_path)
        cursor = conn.cursor()
        
        # Create schema
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS materials (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL UNIQUE,
                description TEXT
            );
        """)
        
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS tool_groups (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL UNIQUE
            );
        """)
        
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS tools (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                tool_number INTEGER NOT NULL,
                name TEXT NOT NULL,
                tool_type TEXT NOT NULL, -- EndMill, BallNose, VBit, BullNose, Drill
                diameter REAL NOT NULL,
                cutting_length REAL,
                total_length REAL,
                tip_angle REAL,         -- for VBit / Drill (deg)
                tip_radius REAL,        -- for BullNose / ConicalRadiused (mm)
                group_id INTEGER,
                FOREIGN KEY (group_id) REFERENCES tool_groups(id)
            );
        """)
        
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS cutting_parameters (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                tool_id INTEGER NOT NULL,
                material_id INTEGER NOT NULL,
                feed_rate REAL NOT NULL,     -- mm/min
                plunge_rate REAL NOT NULL,   -- mm/min
                spindle_speed REAL NOT NULL, -- RPM
                stepdown REAL NOT NULL,      -- mm
                stepover REAL NOT NULL,      -- mm or %
                FOREIGN KEY (tool_id) REFERENCES tools(id),
                FOREIGN KEY (material_id) REFERENCES materials(id)
            );
        """)
        
        # Populate defaults
        cursor.execute("INSERT INTO materials (name) VALUES (\x27Wood / MDF\x27), (\x27Hardwood\x27), (\x27Aluminum\x27), (\x27Plastics\x27), (\x27Brass\x27);")
        cursor.execute("INSERT INTO tool_groups (name) VALUES (\x27End Mills\x27), (\x27Ball Noses\x27), (\x27V-Bits\x27), (\x27Drills\x27);")
        
        # Insert common tools
        cursor.execute("""
            INSERT INTO tools (tool_number, name, tool_type, diameter, cutting_length, total_length, tip_angle, tip_radius, group_id)
            VALUES 
            (1, \x276mm Flat End Mill\x27, \x27EndMill\x27, 6.0, 25.0, 60.0, 0.0, 0.0, 1),
            (2, \x273.175mm Flat End Mill\x27, \x27EndMill\x27, 3.175, 15.0, 45.0, 0.0, 0.0, 1),
            (3, \x276mm Ball Nose\x27, \x27BallNose\x27, 6.0, 20.0, 60.0, 0.0, 3.0, 2),
            (4, \x273mm Ball Nose\x27, \x27BallNose\x27, 3.0, 12.0, 40.0, 0.0, 1.5, 2),
            (5, \x2760 Deg V-Bit 12.7mm\x27, \x27VBit\x27, 12.7, 15.0, 50.0, 60.0, 0.0, 3),
            (6, \x2790 Deg V-Bit 12.7mm\x27, \x27VBit\x27, 12.7, 15.0, 50.0, 90.0, 0.0, 3),
            (7, \x273mm Twist Drill\x27, \x27Drill\x27, 3.0, 30.0, 60.0, 118.0, 0.0, 4);
        """)
        
        # Insert cutting parameters for Wood/MDF (material_id=1)
        cursor.execute("""
            INSERT INTO cutting_parameters (tool_id, material_id, feed_rate, plunge_rate, spindle_speed, stepdown, stepover)
            VALUES
            (1, 1, 2400.0, 800.0, 18000.0, 3.0, 2.4),
            (2, 1, 1500.0, 500.0, 20000.0, 1.5, 1.2),
            (3, 1, 3000.0, 1000.0, 18000.0, 2.0, 0.5),
            (4, 1, 2000.0, 600.0, 20000.0, 1.0, 0.25),
            (5, 1, 1800.0, 600.0, 16000.0, 4.0, 1.0),
            (6, 1, 1800.0, 600.0, 16000.0, 4.0, 1.0),
            (7, 1, 600.0, 400.0, 12000.0, 5.0, 0.0);
        """)
        
        conn.commit()
        conn.close()

    @staticmethod
    def get_tool_by_id(db_path: str, tool_id: int) -> Optional[Dict[str, Any]]:
        conn = sqlite3.connect(db_path)
        conn.row_factory = sqlite3.Row
        cursor = conn.cursor()
        cursor.execute("""
            SELECT t.*, cp.feed_rate, cp.plunge_rate, cp.spindle_speed, cp.stepdown, cp.stepover
            FROM tools t
            LEFT JOIN cutting_parameters cp ON t.id = cp.tool_id
            WHERE t.id = ?
        """, (tool_id,))
        row = cursor.fetchone()
        conn.close()
        return dict(row) if row else None

class LegacyFileOracle:
    """Oracle for parsing and constructing legacy binary and text formats."""

    RLF_MAGIC = b"RLF0" # 4-byte identifier for legacy standalone relief
    ART_MAGIC = b"\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1" # OLE CFBF compound container signature

    @staticmethod
    def create_rlf_file(file_path: str, matrix: HeightfieldMatrix) -> None:
        """
        Writes a clean-room .rlf binary structure:
        Header (40 bytes):
          - Magic: 4 bytes (RLF0)
          - Version: uint32 (e.g. 1)
          - Grid Width: uint32
          - Grid Height: uint32
          - Physical Width (mm): float32
          - Physical Height (mm): float32
          - Min Z (mm): float32
          - Max Z (mm): float32
          - Data format: uint32 (0 = float32 unscaled)
        Body:
          - Zlib compressed raw float32 buffer
        """
        raw_floats = matrix.to_binary()
        compressed = zlib.compress(raw_floats, level=6)
        
        header = struct.pack(
            "<4sIIIIffffI",
            LegacyFileOracle.RLF_MAGIC,
            1, # Version
            matrix.width,
            matrix.height,
            0, # Reserved
            matrix.physical_w,
            matrix.physical_h,
            matrix.z_min,
            matrix.z_max,
            0  # Format
        )
        
        with open(file_path, "wb") as f:
            f.write(header)
            f.write(compressed)

    @staticmethod
    def parse_rlf_file(file_path: str) -> Dict[str, Any]:
        with open(file_path, "rb") as f:
            header_bytes = f.read(40)
            if len(header_bytes) < 40:
                raise ValueError("Truncated .rlf header")
            
            magic, version, width, height, reserved, phys_w, phys_h, z_min, z_max, fmt = struct.unpack(
                "<4sIIIIffffI", header_bytes
            )
            
            if magic != LegacyFileOracle.RLF_MAGIC:
                raise ValueError(f"Invalid RLF magic bytes: {magic}")
            
            compressed_data = f.read()
            decompressed = zlib.decompress(compressed_data)
            matrix = HeightfieldMatrix.from_binary(decompressed, width, height, phys_w, phys_h)
            
            return {
                "version": version,
                "width": width,
                "height": height,
                "physical_w": phys_w,
                "physical_h": phys_h,
                "z_min": z_min,
                "z_max": z_max,
                "matrix": matrix
            }

    @staticmethod
    def create_sample_con_file(file_path: str, description: str = "LinuxCNC G-Code (mm)", ext: str = "ngc") -> None:
        content = f"""DESCRIPTION = "{description}"
FILE_EXTENSION = "{ext}"
UNITS = MM
LINE_NUM_START = 10
LINE_NUM_INCREMENT = 10
LINE_NUM_MAXIMUM = 999999

FORMAT = [SEQ] | T | N | 1.0 | 1.0
FORMAT = [X]   | T | X | 1.3 | 1.0
FORMAT = [Y]   | T | Y | 1.3 | 1.0
FORMAT = [Z]   | T | Z | 1.3 | 1.0
FORMAT = [A]   | T | A | 1.3 | 1.0
FORMAT = [I]   | T | I | 1.3 | 1.0
FORMAT = [J]   | T | J | 1.3 | 1.0
FORMAT = [F]   | T | F | 1.0 | 1.0
FORMAT = [S]   | T | S | 1.0 | 1.0
FORMAT = [T]   | T | T | 1.0 | 1.0

STARTUP = "G17 G21 G90 G94 G54"
TOOLCHANGE = "M05 \n M06 T[T] \n G43 H[T] \n S[S] M03"
FIRST_RAPID_RATE_MOVE = "G00 [X] [Y] [Z] [S] M03"
RAPID_RATE_MOVE = "G00 [X] [Y] [Z]"
FIRST_FEED_RATE_MOVE = "G01 [X] [Y] [Z] [F]"
FEED_RATE_MOVE = "G01 [X] [Y] [Z]"
CW_ARC_MOVE = "G02 [X] [Y] [I] [J] [F]"
CCW_ARC_MOVE = "G03 [X] [Y] [I] [J] [F]"
ROTARY_FEED_RATE_MOVE = "G01 [X] [A] [Z] [F]"
SHUTDOWN = "M05 \n G00 Z25.0 \n G00 X0 Y0 \n M30"
"""
        with open(file_path, "w") as f:
            f.write(content)

    @staticmethod
    def parse_con_file(file_path: str) -> Dict[str, Any]:
        result = {
            "description": "",
            "file_extension": "gcode",
            "units": "MM",
            "formats": {},
            "blocks": {}
        }
        with open(file_path, "r") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith(";"):
                    continue
                if "=" in line:
                    key, val = line.split("=", 1)
                    key = key.strip().upper()
                    val = val.strip().strip('"\x27')
                    if key == "DESCRIPTION":
                        result["description"] = val
                    elif key == "FILE_EXTENSION":
                        result["file_extension"] = val
                    elif key == "UNITS":
                        result["units"] = val
                    elif key == "FORMAT":
                        parts = [p.strip() for p in val.split("|")]
                        if parts:
                            var_name = parts[0].strip("[]")
                            result["formats"][var_name] = parts
                    else:
                        result["blocks"][key] = val
        return result
