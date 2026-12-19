# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""Authoritative Mathematical Oracle and Verification Model for 2.5D/3D Heightfield Reliefs."""

import math
import struct
import zlib
from typing import List, Optional, Tuple, Dict, Any

class HeightfieldMatrix:
    def __init__(self, width: int, height: int, physical_w: float = 100.0, physical_h: float = 100.0, default_z: float = 0.0):
        self.width = max(1, int(width))
        self.height = max(1, int(height))
        self.physical_w = float(physical_w)
        self.physical_h = float(physical_h)
        self.dx = self.physical_w / self.width
        self.dy = self.physical_h / self.height
        self.data: List[float] = [float(default_z)] * (self.width * self.height)

    def __repr__(self) -> str:
        return f"HeightfieldMatrix({self.width}x{self.height}, physical={self.physical_w}x{self.physical_h}mm)"

    def get(self, x: int, y: int) -> float:
        if 0 <= x < self.width and 0 <= y < self.height:
            return self.data[y * self.width + x]
        return 0.0

    def set(self, x: int, y: int, z: float) -> None:
        if 0 <= x < self.width and 0 <= y < self.height:
            self.data[y * self.width + x] = float(z)

    def get_physical(self, px: float, py: float) -> float:
        """Bilinear interpolation of height at physical coordinates (px, py)."""
        gx = px / self.dx
        gy = py / self.dy
        x0 = int(math.floor(gx))
        y0 = int(math.floor(gy))
        x1 = min(self.width - 1, x0 + 1)
        y1 = min(self.height - 1, y0 + 1)
        x0 = max(0, min(self.width - 1, x0))
        y0 = max(0, min(self.height - 1, y0))
        
        fx = gx - x0
        fy = gy - y0
        
        z00 = self.get(x0, y0)
        z10 = self.get(x1, y0)
        z01 = self.get(x0, y1)
        z11 = self.get(x1, y1)
        
        z0 = z00 * (1 - fx) + z10 * fx
        z1 = z01 * (1 - fx) + z11 * fx
        return z0 * (1 - fy) + z1 * fy

    @property
    def z_min(self) -> float:
        return min(self.data) if self.data else 0.0

    @property
    def z_max(self) -> float:
        return max(self.data) if self.data else 0.0

    def copy(self) -> "HeightfieldMatrix":
        clone = HeightfieldMatrix(self.width, self.height, self.physical_w, self.physical_h)
        clone.data = list(self.data)
        return clone

    def to_binary(self) -> bytes:
        """Packs float32 array in little-endian binary."""
        return struct.pack(f"<{len(self.data)}f", *self.data)

    @classmethod
    def from_binary(cls, raw: bytes, width: int, height: int, physical_w: float, physical_h: float) -> "HeightfieldMatrix":
        expected_size = width * height * 4
        if len(raw) < expected_size:
            raise ValueError(f"Raw binary size {len(raw)} is smaller than expected {expected_size}")
        unpacked = struct.unpack(f"<{width * height}f", raw[:expected_size])
        matrix = cls(width, height, physical_w, physical_h)
        matrix.data = list(unpacked)
        return matrix

    def compress_zlib(self) -> bytes:
        return zlib.compress(self.to_binary(), level=6)

    @classmethod
    def decompress_zlib(cls, compressed: bytes, width: int, height: int, physical_w: float, physical_h: float) -> "HeightfieldMatrix":
        raw = zlib.decompress(compressed)
        return cls.from_binary(raw, width, height, physical_w, physical_h)

    def export_stl_triangles(self) -> List[Tuple[Tuple[float, float, float], Tuple[float, float, float], Tuple[float, float, float]]]:
        triangles = []
        for y in range(self.height - 1):
            for x in range(self.width - 1):
                p00 = (x * self.dx, y * self.dy, self.get(x, y))
                p10 = ((x + 1) * self.dx, y * self.dy, self.get(x + 1, y))
                p01 = (x * self.dx, (y + 1) * self.dy, self.get(x, y + 1))
                p11 = ((x + 1) * self.dx, (y + 1) * self.dy, self.get(x + 1, y + 1))
                # 2 triangles per quad
                triangles.append((p00, p10, p11))
                triangles.append((p00, p11, p01))
        return triangles

class ReliefLayer:
    def __init__(self, name: str, matrix: HeightfieldMatrix, blend_mode: str = "Add",
                 opacity: float = 1.0, visible: bool = True, invert_z: bool = False):
        self.name = name
        self.matrix = matrix
        self.blend_mode = blend_mode # Add, Subtract, MergeHigh, MergeLow, Multiply, Replace
        self.opacity = max(0.0, min(1.0, float(opacity)))
        self.visible = visible
        self.invert_z = invert_z

class ReliefStackOracle:
    """Authoritative OpenMP parallel layer compositing model."""

    @staticmethod
    def composite_layers(layers: List[ReliefLayer], base_matrix: Optional[HeightfieldMatrix] = None,
                         ref_z: float = 10.0) -> HeightfieldMatrix:
        if not layers and base_matrix is None:
            return HeightfieldMatrix(10, 10)
        
        target = base_matrix.copy() if base_matrix else HeightfieldMatrix(
            layers[0].matrix.width, layers[0].matrix.height,
            layers[0].matrix.physical_w, layers[0].matrix.physical_h
        )
        
        w = target.width
        h = target.height
        
        for layer in layers:
            if not layer.visible:
                continue
            
            src_mat = layer.matrix
            opac = layer.opacity
            inv = -1.0 if layer.invert_z else 1.0
            mode = layer.blend_mode.lower()
            
            for y in range(h):
                for x in range(w):
                    base_val = target.get(x, y)
                    layer_val = src_mat.get(x, y) * inv * opac
                    
                    if mode == "add":
                        new_val = base_val + layer_val
                    elif mode == "subtract":
                        new_val = base_val - layer_val
                    elif mode == "mergehigh" or mode == "merge_high":
                        new_val = max(base_val, layer_val)
                    elif mode == "mergelow" or mode == "merge_low":
                        new_val = min(base_val, layer_val)
                    elif mode == "multiply":
                        denom = ref_z if abs(ref_z) > 1e-6 else 1.0
                        new_val = (base_val * layer_val) / denom
                    elif mode == "replace":
                        new_val = layer_val
                    else:
                        new_val = base_val + layer_val
                    
                    target.set(x, y, new_val)
        return target

class ShapeGeneratorOracle:
    """Authoritative generators for 3D relief shapes from 2D bounds."""

    @staticmethod
    def generate_dome(width: int, height: int, center_x: float, center_y: float,
                      radius: float, angle_deg: float = 45.0, start_height: float = 0.0,
                      limit_height: Optional[float] = None) -> HeightfieldMatrix:
        mat = HeightfieldMatrix(width, height)
        rad = math.radians(min(90.0, max(0.1, angle_deg)))
        # Sphere radius R such that circle radius r corresponds to subtended half angle rad
        # r = R * sin(rad) => R = r / sin(rad)
        sphere_r = radius / math.sin(rad)
        h_offset = sphere_r * math.cos(rad)
        
        for y in range(height):
            py = (y / height) * 100.0
            for x in range(width):
                px = (x / width) * 100.0
                dist = math.hypot(px - center_x, py - center_y)
                if dist <= radius:
                    # z = sqrt(R^2 - dist^2) - h_offset
                    val = math.sqrt(max(0.0, sphere_r**2 - dist**2)) - h_offset + start_height
                    if limit_height is not None:
                        val = min(val, limit_height)
                    mat.set(x, y, max(0.0, val))
                else:
                    base_h = start_height if limit_height is None else min(start_height, limit_height)
                    mat.set(x, y, base_h)
        return mat

    @staticmethod
    def generate_pyramid(width: int, height: int, center_x: float, center_y: float,
                         base_half_w: float, base_half_h: float, angle_deg: float = 45.0,
                         start_height: float = 0.0, limit_height: Optional[float] = None) -> HeightfieldMatrix:
        mat = HeightfieldMatrix(width, height)
        slope = math.tan(math.radians(min(89.0, max(0.1, angle_deg))))
        
        for y in range(height):
            py = (y / height) * 100.0
            for x in range(width):
                px = (x / width) * 100.0
                dx = abs(px - center_x)
                dy = abs(py - center_y)
                if dx <= base_half_w and dy <= base_half_h:
                    dist_to_edge = min(base_half_w - dx, base_half_h - dy)
                    val = dist_to_edge * slope + start_height
                    if limit_height is not None:
                        val = min(val, limit_height)
                    mat.set(x, y, max(0.0, val))
                else:
                    base_h = start_height if limit_height is None else min(start_height, limit_height)
                    mat.set(x, y, base_h)
        return mat

    @staticmethod
    def generate_cone(width: int, height: int, center_x: float, center_y: float,
                      radius: float, max_height: float, start_height: float = 0.0) -> HeightfieldMatrix:
        mat = HeightfieldMatrix(width, height)
        if radius <= 1e-9:
            for y in range(height):
                for x in range(width):
                    mat.set(x, y, start_height)
            return mat
        for y in range(height):
            py = (y / height) * 100.0
            for x in range(width):
                px = (x / width) * 100.0
                dist = math.hypot(px - center_x, py - center_y)
                if dist <= radius:
                    val = (1.0 - dist / radius) * max_height + start_height
                    mat.set(x, y, max(0.0, val))
                else:
                    mat.set(x, y, start_height)
        return mat

    @staticmethod
    def generate_turned_spindle(width: int, height: int, profile_radii: List[float]) -> HeightfieldMatrix:
        """Generates a 360-degree turned cylinder/spindle along the horizontal X axis."""
        mat = HeightfieldMatrix(width, height)
        cy = height / 2.0
        n_prof = len(profile_radii)
        
        for x in range(width):
            prof_idx = min(n_prof - 1, int((x / width) * n_prof))
            r = profile_radii[prof_idx]
            for y in range(height):
                dy = abs(y - cy)
                if dy <= r:
                    z = math.sqrt(max(0.0, r**2 - dy**2))
                    mat.set(x, y, z)
                else:
                    mat.set(x, y, 0.0)
        return mat

    @staticmethod
    def generate_celtic_weave(width: int, height: int, ribbon_w: float, pitch: float, height_amp: float) -> HeightfieldMatrix:
        mat = HeightfieldMatrix(width, height)
        for y in range(height):
            for x in range(width):
                # Simulated sinusoidal alternating over/under weave
                z1 = math.sin(x / pitch * 2 * math.pi) * height_amp
                z2 = math.cos(y / pitch * 2 * math.pi) * height_amp
                mat.set(x, y, abs(z1 - z2))
        return mat

class SculptBrushOracle:
    """Authoritative mathematical model for digital sculpting brushes."""

    @staticmethod
    def apply_brush(matrix: HeightfieldMatrix, brush_type: str, center_x: int, center_y: int,
                    radius_px: int, strength: float = 0.5, falloff: str = "CosineBell",
                    smudge_dx: float = 0, smudge_dy: float = 0) -> None:
        r2 = radius_px * radius_px
        if r2 == 0:
            return
        
        x_min = max(0, center_x - radius_px)
        x_max = min(matrix.width - 1, center_x + radius_px)
        y_min = max(0, center_y - radius_px)
        y_max = min(matrix.height - 1, center_y + radius_px)
        
        btype = brush_type.lower()
        
        # Snapshot for smudge / blur
        backup = {}
        for y in range(y_min, y_max + 1):
            for x in range(x_min, x_max + 1):
                backup[(x, y)] = matrix.get(x, y)
        
        for y in range(y_min, y_max + 1):
            for x in range(x_min, x_max + 1):
                dist = math.hypot(x - center_x, y - center_y)
                if dist > radius_px:
                    continue
                
                # Compute falloff factor [0..1]
                t = dist / radius_px
                if falloff == "Linear":
                    factor = 1.0 - t
                elif falloff == "CosineBell":
                    factor = 0.5 * (1.0 + math.cos(math.pi * t))
                elif falloff == "Spherical":
                    factor = math.sqrt(max(0.0, 1.0 - t * t))
                elif falloff == "Flat":
                    factor = 1.0
                else:
                    factor = 1.0 - t
                
                weight = factor * strength
                curr_z = backup[(x, y)]
                
                if btype == "deposit":
                    matrix.set(x, y, curr_z + weight * 2.0)
                elif btype == "carve":
                    matrix.set(x, y, max(0.0, curr_z - weight * 2.0))
                elif btype == "smooth":
                    # Local average in 3x3 kernel
                    neighbors = []
                    for ny in (y-1, y, y+1):
                        for nx in (x-1, x, x+1):
                            if (nx, ny) in backup:
                                neighbors.append(backup[(nx, ny)])
                    avg = sum(neighbors) / len(neighbors) if neighbors else curr_z
                    matrix.set(x, y, curr_z * (1.0 - weight) + avg * weight)
                elif btype == "smudge":
                    sx = int(x - smudge_dx)
                    sy = int(y - smudge_dy)
                    sample_z = backup.get((sx, sy), curr_z)
                    matrix.set(x, y, curr_z * (1.0 - weight) + sample_z * weight)
                elif btype == "erase":
                    matrix.set(x, y, curr_z * (1.0 - weight))
