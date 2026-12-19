# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""Authoritative Specification and Verification Model for the Native .deg ZIP64 Package."""

import io
import json
import os
import tempfile
import zipfile
import zlib
from typing import Dict, Any, List, Optional
from .heightfield_engine import HeightfieldMatrix, ReliefLayer

class DegModelConfig:
    def __init__(self, width: float = 100.0, height: float = 100.0, thickness: float = 15.0,
                 units: str = "mm", origin_index: int = 0, resolution_x: int = 1000,
                 resolution_y: int = 1000, is_rotary: bool = False,
                 cylinder_diameter: float = 50.0, cylinder_length: float = 200.0,
                 rotary_axis: str = "X", z_zero_position: str = "Surface"):
        self.width = float(width)
        self.height = float(height)
        self.thickness = float(thickness)
        self.units = units.lower()
        self.origin_index = int(origin_index)
        self.resolution_x = int(resolution_x)
        self.resolution_y = int(resolution_y)
        self.is_rotary = bool(is_rotary)
        self.cylinder_diameter = float(cylinder_diameter)
        self.cylinder_length = float(cylinder_length)
        self.rotary_axis = rotary_axis.upper()
        self.z_zero_position = z_zero_position

    def to_dict(self) -> Dict[str, Any]:
        return {
            "width": self.width,
            "height": self.height,
            "thickness": self.thickness,
            "units": self.units,
            "origin_index": self.origin_index,
            "resolution": {
                "x": self.resolution_x,
                "y": self.resolution_y
            },
            "rotary": {
                "is_rotary": self.is_rotary,
                "cylinder_diameter": self.cylinder_diameter,
                "cylinder_length": self.cylinder_length,
                "rotary_axis": self.rotary_axis
            },
            "z_zero_position": self.z_zero_position
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "DegModelConfig":
        rotary = data.get("rotary", {})
        res = data.get("resolution", {})
        return cls(
            width=data.get("width", 100.0),
            height=data.get("height", 100.0),
            thickness=data.get("thickness", 15.0),
            units=data.get("units", "mm"),
            origin_index=data.get("origin_index", 0),
            resolution_x=res.get("x", 1000),
            resolution_y=res.get("y", 1000),
            is_rotary=rotary.get("is_rotary", False),
            cylinder_diameter=rotary.get("cylinder_diameter", 50.0),
            cylinder_length=rotary.get("cylinder_length", 200.0),
            rotary_axis=rotary.get("rotary_axis", "X"),
            z_zero_position=data.get("z_zero_position", "Surface")
        )

class DegContainerOracle:
    """Oracle for .deg ZIP container creation, verification, and inspection."""

    @staticmethod
    def create_deg_package(target_path: str,
                           model_config: DegModelConfig,
                           meta: Optional[Dict[str, Any]] = None,
                           vectors: Optional[Dict[str, Any]] = None,
                           relief_layers: Optional[List[ReliefLayer]] = None,
                           toolpaths: Optional[Dict[str, Any]] = None,
                           preview_png: Optional[bytes] = None) -> None:
        
        meta_dict = meta if meta is not None else {
            "format_version": "1.0",
            "application": "degmill",
            "author": "E2E Test Runner",
            "created_utc": "2026-08-25T15:00:00Z",
            "modified_utc": "2026-08-25T15:00:00Z"
        }
        
        model_dict = model_config.to_dict()
        vectors_dict = vectors if vectors is not None else {"layers": []}
        toolpaths_dict = toolpaths if toolpaths is not None else {"toolpaths": []}
        
        # Build reliefs metadata and binary blobs
        reliefs_stack = []
        relief_blobs = {}
        if relief_layers:
            for idx, layer in enumerate(relief_layers):
                layer_filename = f"reliefs/layer_{idx}.bin"
                reliefs_stack.append({
                    "name": layer.name,
                    "file": layer_filename,
                    "blend_mode": layer.blend_mode,
                    "opacity": layer.opacity,
                    "visible": layer.visible,
                    "invert_z": layer.invert_z
                })
                relief_blobs[layer_filename] = layer.matrix.compress_zlib()
        
        # Write ZIP container atomically
        temp_dir = os.path.dirname(os.path.abspath(target_path))
        os.makedirs(temp_dir, exist_ok=True)
        
        with tempfile.NamedTemporaryFile(dir=temp_dir, delete=False, suffix=".tmp") as tmp_f:
            tmp_name = tmp_f.name
        
        try:
            with zipfile.ZipFile(tmp_name, "w", zipfile.ZIP_DEFLATED) as zf:
                zf.writestr("meta.json", json.dumps(meta_dict, indent=2))
                zf.writestr("model.json", json.dumps(model_dict, indent=2))
                zf.writestr("vectors.json", json.dumps(vectors_dict, indent=2))
                zf.writestr("reliefs/stack.json", json.dumps({"stack": reliefs_stack}, indent=2))
                for blob_name, blob_data in relief_blobs.items():
                    zf.writestr(blob_name, blob_data)
                zf.writestr("toolpaths.json", json.dumps(toolpaths_dict, indent=2))
                if preview_png:
                    zf.writestr("preview.png", preview_png)
                else:
                    # Minimal valid 1x1 PNG header
                    dummy_png = b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDR\x00\x00\x00\x01\x00\x00\x00\x01\x08\x06\x00\x00\x00\x1f\x15c4\x00\x00\x00\nIDATx\x9cc`\x00\x00\x00\x02\x00\x01H\xaf\xa4q\x00\x00\x00\x00IEND\xaeB`\x82"
                    zf.writestr("preview.png", dummy_png)
            
            # Atomic rename
            os.replace(tmp_name, target_path)
        except Exception:
            if os.path.exists(tmp_name):
                os.remove(tmp_name)
            raise

    @staticmethod
    def validate_deg_package(deg_path: str) -> Dict[str, Any]:
        result = {
            "is_valid": True,
            "errors": [],
            "entries": [],
            "has_meta": False,
            "has_model": False,
            "has_vectors": False,
            "has_reliefs_stack": False,
            "has_toolpaths": False,
            "model_config": None
        }
        
        if not os.path.exists(deg_path):
            result["is_valid"] = False
            result["errors"].append(f"File does not exist: {deg_path}")
            return result
        
        try:
            with zipfile.ZipFile(deg_path, "r") as zf:
                # Test CRC on all files
                bad_file = zf.testzip()
                if bad_file is not None:
                    result["is_valid"] = False
                    result["errors"].append(f"Corrupt CRC32 on file: {bad_file}")
                
                namelist = zf.namelist()
                result["entries"] = namelist
                
                if "meta.json" in namelist:
                    result["has_meta"] = True
                    try:
                        json.loads(zf.read("meta.json"))
                    except Exception as e:
                        result["is_valid"] = False
                        result["errors"].append(f"Invalid JSON in meta.json: {e}")
                else:
                    result["is_valid"] = False
                    result["errors"].append("Missing required meta.json")
                
                if "model.json" in namelist:
                    result["has_model"] = True
                    try:
                        mdata = json.loads(zf.read("model.json"))
                        result["model_config"] = DegModelConfig.from_dict(mdata)
                    except Exception as e:
                        result["is_valid"] = False
                        result["errors"].append(f"Invalid JSON in model.json: {e}")
                else:
                    result["is_valid"] = False
                    result["errors"].append("Missing required model.json")
                
                if "vectors.json" in namelist:
                    result["has_vectors"] = True
                    try:
                        json.loads(zf.read("vectors.json"))
                    except Exception as e:
                        result["is_valid"] = False
                        result["errors"].append(f"Invalid JSON in vectors.json: {e}")
                else:
                    result["is_valid"] = False
                    result["errors"].append("Missing required vectors.json")
                
                if "reliefs/stack.json" in namelist:
                    result["has_reliefs_stack"] = True
                    try:
                        stack_data = json.loads(zf.read("reliefs/stack.json"))
                        for item in stack_data.get("stack", []):
                            layer_file = item.get("file")
                            if layer_file not in namelist:
                                result["is_valid"] = False
                                result["errors"].append(f"Missing referenced layer binary: {layer_file}")
                    except Exception as e:
                        result["is_valid"] = False
                        result["errors"].append(f"Invalid JSON in reliefs/stack.json: {e}")
                else:
                    result["is_valid"] = False
                    result["errors"].append("Missing required reliefs/stack.json")
                
                if "toolpaths.json" in namelist:
                    result["has_toolpaths"] = True
                    try:
                        json.loads(zf.read("toolpaths.json"))
                    except Exception as e:
                        result["is_valid"] = False
                        result["errors"].append(f"Invalid JSON in toolpaths.json: {e}")
                else:
                    result["is_valid"] = False
                    result["errors"].append("Missing required toolpaths.json")
        except Exception as e:
            result["is_valid"] = False
            result["errors"].append(f"ZIP decompression failed: {e}")
            
        return result
