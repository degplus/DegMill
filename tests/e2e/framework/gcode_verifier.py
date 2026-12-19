# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""Authoritative G-Code Syntax, Bi-Arc Kinematics, and Post-Processor Verification Oracle."""

import math
import re
from typing import List, Dict, Any, Optional, Tuple
from .vector_math import Point2D

class GCodeCommand:
    def __init__(self, raw_line: str, line_no: int):
        self.raw_line = raw_line.strip()
        self.line_no = line_no
        self.words: Dict[str, float] = {}
        self.comment: str = ""
        self.is_motion: bool = False
        self.motion_mode: Optional[str] = None
        self._parse()

    def _parse(self) -> None:
        line = self.raw_line
        # Extract comments in () or after ;
        if ";" in line:
            parts = line.split(";", 1)
            line = parts[0]
            self.comment = parts[1].strip()
        if "(" in line and ")" in line:
            c_match = re.search(r"\((.*?)\)", line)
            if c_match:
                self.comment = c_match.group(1)
                line = re.sub(r"\(.*?\)", "", line)
        
        tokens = re.findall(r"([A-Z])([+-]?\d*\.?\d+)", line.upper())
        for letter, val in tokens:
            self.words[letter] = float(val)
        
        # Check motion mode
        for code in ["G00", "G0", "G01", "G1", "G02", "G2", "G03", "G3"]:
            g_val = float(code[1:])
            if self.words.get("G") == g_val:
                self.is_motion = True
                self.motion_mode = f"G{int(g_val):02d}"
                break

class GCodeVerifier:
    """Verification engine for CNC G-Code files."""

    @staticmethod
    def parse_text(gcode_text: str) -> List[GCodeCommand]:
        commands = []
        for idx, line in enumerate(gcode_text.splitlines(), start=1):
            if line.strip():
                commands.append(GCodeCommand(line, idx))
        return commands

    @staticmethod
    def verify_syntax(commands: List[GCodeCommand]) -> Dict[str, Any]:
        result = {
            "is_valid": True,
            "errors": [],
            "warnings": [],
            "has_startup": False,
            "has_shutdown": False,
            "motion_count": 0,
            "arc_count": 0,
            "linear_count": 0,
            "rapid_count": 0,
            "bounds": {"min_x": float("inf"), "max_x": float("-inf"),
                       "min_y": float("inf"), "max_y": float("-inf"),
                       "min_z": float("inf"), "max_z": float("-inf"),
                       "min_a": float("inf"), "max_a": float("-inf")}
        }
        
        cur_x, cur_y, cur_z, cur_a = 0.0, 0.0, 0.0, 0.0
        
        for cmd in commands:
            w = cmd.words
            if "G" in w:
                g = int(w["G"])
                if g in (17, 20, 21, 90, 91, 54):
                    result["has_startup"] = True
            if "M" in w:
                m = int(w["M"])
                if m in (2, 30):
                    result["has_shutdown"] = True
                    
            if cmd.is_motion:
                result["motion_count"] += 1
                if "X" in w: cur_x = w["X"]
                if "Y" in w: cur_y = w["Y"]
                if "Z" in w: cur_z = w["Z"]
                if "A" in w: cur_a = w["A"]
                
                b = result["bounds"]
                b["min_x"] = min(b["min_x"], cur_x)
                b["max_x"] = max(b["max_x"], cur_x)
                b["min_y"] = min(b["min_y"], cur_y)
                b["max_y"] = max(b["max_y"], cur_y)
                b["min_z"] = min(b["min_z"], cur_z)
                b["max_z"] = max(b["max_z"], cur_z)
                b["min_a"] = min(b["min_a"], cur_a)
                b["max_a"] = max(b["max_a"], cur_a)
                
                if cmd.motion_mode in ("G00", "G0"):
                    result["rapid_count"] += 1
                elif cmd.motion_mode in ("G01", "G1"):
                    result["linear_count"] += 1
                elif cmd.motion_mode in ("G02", "G03", "G2", "G3"):
                    result["arc_count"] += 1
                    
        return result

    @staticmethod
    def verify_arc_tolerances(commands: List[GCodeCommand], max_tolerance: float = 0.001) -> Dict[str, Any]:
        """
        Verifies that G02/G03 circular interpolation commands have equal start and end radii
        within the specified tolerance (default 0.001 mm / 1 micron).
        """
        result = {"is_valid": True, "violations": []}
        cur_x, cur_y = 0.0, 0.0
        
        for cmd in commands:
            w = cmd.words
            if cmd.is_motion and cmd.motion_mode in ("G02", "G03", "G2", "G3"):
                if "I" in w or "J" in w:
                    i_off = w.get("I", 0.0)
                    j_off = w.get("J", 0.0)
                    end_x = w.get("X", cur_x)
                    end_y = w.get("Y", cur_y)
                    
                    center_x = cur_x + i_off
                    center_y = cur_y + j_off
                    
                    r_start = math.hypot(cur_x - center_x, cur_y - center_y)
                    r_end = math.hypot(end_x - center_x, end_y - center_y)
                    
                    diff = abs(r_start - r_end)
                    if diff > max_tolerance:
                        result["is_valid"] = False
                        result["violations"].append({
                            "line": cmd.line_no,
                            "diff_mm": diff,
                            "r_start": r_start,
                            "r_end": r_end,
                            "raw": cmd.raw_line
                        })
            if "X" in w: cur_x = w["X"]
            if "Y" in w: cur_y = w["Y"]
            
        return result

class BiArcFitterOracle:
    """Oracle for bi-arc curve approximation with G02/G03 fitting."""

    @staticmethod
    def fit_arc_to_points(p_start: Point2D, p_mid: Point2D, p_end: Point2D) -> Tuple[Point2D, float, bool]:
        """Fits a circular arc through 3 points. Returns (center, radius, is_cw)."""
        ax, ay = p_start.x, p_start.y
        bx, by = p_mid.x, p_mid.y
        cx, cy = p_end.x, p_end.y
        
        d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by))
        if abs(d) < 1e-9:
            raise ValueError("Colinear points cannot form an arc")
            
        ux = ((ax**2 + ay**2)*(by - cy) + (bx**2 + by**2)*(cy - ay) + (cx**2 + cy**2)*(ay - by)) / d
        uy = ((ax**2 + ay**2)*(cx - bx) + (bx**2 + by**2)*(ax - cx) + (cx**2 + cy**2)*(bx - ax)) / d
        
        center = Point2D(ux, uy)
        radius = center.distance_to(p_start)
        
        # Cross product to determine CW vs CCW
        cp = (bx - ax)*(cy - ay) - (by - ay)*(cx - ax)
        is_cw = (cp < 0)
        
        return center, radius, is_cw
