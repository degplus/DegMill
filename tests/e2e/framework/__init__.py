# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""DegMill E2E Test Framework — Framework Primitives and Helper Utilities."""

from .vector_math import Point2D, BoundingBox2D, Polyline, VectorMathOracle
from .heightfield_engine import HeightfieldMatrix, ReliefStackOracle, SculptBrushOracle
from .deg_container import DegContainerOracle, DegModelConfig
from .gcode_verifier import GCodeVerifier, BiArcFitterOracle
from .test_oracle import LegacyFileOracle, ToolDatabaseOracle

__all__ = [
    "Point2D",
    "BoundingBox2D",
    "Polyline",
    "VectorMathOracle",
    "HeightfieldMatrix",
    "ReliefStackOracle",
    "SculptBrushOracle",
    "DegContainerOracle",
    "DegModelConfig",
    "GCodeVerifier",
    "BiArcFitterOracle",
    "LegacyFileOracle",
    "ToolDatabaseOracle",
]
