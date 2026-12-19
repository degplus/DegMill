# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus

"""Authoritative Mathematical Oracle and Verification Model for 2D CAD and Geometry."""

import math
from typing import List, Tuple, Optional, Dict, Any

class Point2D:
    def __init__(self, x: float = 0.0, y: float = 0.0):
        self.x = float(x)
        self.y = float(y)

    def __repr__(self) -> str:
        return f"Point2D({self.x:.4f}, {self.y:.4f})"

    def __eq__(self, other: object) -> bool:
        if not isinstance(other, Point2D):
            return False
        return math.isclose(self.x, other.x, abs_tol=1e-5) and math.isclose(self.y, other.y, abs_tol=1e-5)

    def distance_to(self, other: "Point2D") -> float:
        return math.hypot(self.x - other.x, self.y - other.y)

    def translate(self, dx: float, dy: float) -> "Point2D":
        return Point2D(self.x + dx, self.y + dy)

    def scale(self, sx: float, sy: float, origin: Optional["Point2D"] = None) -> "Point2D":
        ox = origin.x if origin else 0.0
        oy = origin.y if origin else 0.0
        return Point2D(ox + (self.x - ox) * sx, oy + (self.y - oy) * sy)

    def rotate(self, angle_deg: float, origin: Optional["Point2D"] = None) -> "Point2D":
        rad = math.radians(angle_deg)
        cos_a = math.cos(rad)
        sin_a = math.sin(rad)
        ox = origin.x if origin else 0.0
        oy = origin.y if origin else 0.0
        dx = self.x - ox
        dy = self.y - oy
        return Point2D(ox + (dx * cos_a - dy * sin_a), oy + (dx * sin_a + dy * cos_a))

    def mirror(self, axis: str = "x", origin: float = 0.0) -> "Point2D":
        if axis.lower() == "x":
            return Point2D(2 * origin - self.x, self.y)
        elif axis.lower() == "y":
            return Point2D(self.x, 2 * origin - self.y)
        else:
            raise ValueError(f"Unknown mirror axis: {axis}")

class BoundingBox2D:
    def __init__(self, min_x: float = 0.0, min_y: float = 0.0, max_x: float = 0.0, max_y: float = 0.0):
        self.min_x = float(min_x)
        self.min_y = float(min_y)
        self.max_x = float(max_x)
        self.max_y = float(max_y)

    @property
    def width(self) -> float:
        return max(0.0, self.max_x - self.min_x)

    @property
    def height(self) -> float:
        return max(0.0, self.max_y - self.min_y)

    @property
    def center(self) -> Point2D:
        return Point2D((self.min_x + self.max_x) / 2.0, (self.min_y + self.max_y) / 2.0)

    def contains_point(self, pt: Point2D) -> bool:
        return (self.min_x - 1e-6 <= pt.x <= self.max_x + 1e-6) and (self.min_y - 1e-6 <= pt.y <= self.max_y + 1e-6)

    def intersects(self, other: "BoundingBox2D") -> bool:
        return not (self.max_x < other.min_x or self.min_x > other.max_x or
                    self.max_y < other.min_y or self.min_y > other.max_y)

class Node2D:
    def __init__(self, point: Point2D, node_type: str = "Smooth",
                 handle_in: Optional[Point2D] = None, handle_out: Optional[Point2D] = None):
        self.point = point
        self.node_type = node_type
        self.handle_in = handle_in
        self.handle_out = handle_out

class Polyline:
    def __init__(self, points: Optional[List[Point2D]] = None, is_closed: bool = False, layer: str = "Default"):
        self.points: List[Point2D] = points if points is not None else []
        self.is_closed = is_closed
        self.layer = layer
        self.nodes: List[Node2D] = [Node2D(p) for p in self.points]

    def add_point(self, p: Point2D) -> None:
        self.points.append(p)
        self.nodes.append(Node2D(p))

    def bounding_box(self) -> BoundingBox2D:
        if not self.points:
            return BoundingBox2D(0, 0, 0, 0)
        xs = [p.x for p in self.points]
        ys = [p.y for p in self.points]
        return BoundingBox2D(min(xs), min(ys), max(xs), max(ys))

    def length(self) -> float:
        if len(self.points) < 2:
            return 0.0
        total = 0.0
        for i in range(len(self.points) - 1):
            total += self.points[i].distance_to(self.points[i + 1])
        if self.is_closed and len(self.points) >= 3:
            total += self.points[-1].distance_to(self.points[0])
        return total

    def signed_area(self) -> float:
        if len(self.points) < 3 or not self.is_closed:
            return 0.0
        area = 0.0
        n = len(self.points)
        for i in range(n):
            j = (i + 1) % n
            area += self.points[i].x * self.points[j].y
            area -= self.points[j].x * self.points[i].y
        return area / 2.0

    @property
    def area(self) -> float:
        return abs(self.signed_area())

    def contains_point(self, pt: Point2D) -> bool:
        if len(self.points) < 3:
            return False
        inside = False
        n = len(self.points)
        for i in range(n):
            j = (i + 1) % n
            xi, yi = self.points[i].x, self.points[i].y
            xj, yj = self.points[j].x, self.points[j].y
            intersect = ((yi > pt.y) != (yj > pt.y)) and (pt.x < (xj - xi) * (pt.y - yi) / (yj - yi + 1e-12) + xi)
            if intersect:
                inside = not inside
        return inside

    def transform(self, dx: float = 0, dy: float = 0, sx: float = 1, sy: float = 1,
                  rotation_deg: float = 0, pivot: Optional[Point2D] = None) -> "Polyline":
        new_pts = []
        for p in self.points:
            pt = p.scale(sx, sy, pivot)
            pt = pt.rotate(rotation_deg, pivot)
            pt = pt.translate(dx, dy)
            new_pts.append(pt)
        return Polyline(new_pts, is_closed=self.is_closed, layer=self.layer)

class VectorMathOracle:

    @staticmethod
    def create_rectangle(x: float, y: float, w: float, h: float, corner_radius: float = 0.0, corner_type: str = "Square") -> Polyline:
        if corner_radius <= 0 or corner_type == "Square":
            pts = [Point2D(x, y), Point2D(x + w, y), Point2D(x + w, y + h), Point2D(x, y + h)]
            return Polyline(pts, is_closed=True)
        elif corner_type == "Fillet":
            r = min(corner_radius, w / 2.0, h / 2.0)
            pts = []
            segments = 8
            for k in range(segments + 1):
                ang = -math.pi/2 + (math.pi/2) * (k / segments)
                pts.append(Point2D(x + w - r + r * math.cos(ang), y + r + r * math.sin(ang)))
            for k in range(segments + 1):
                ang = 0 + (math.pi/2) * (k / segments)
                pts.append(Point2D(x + w - r + r * math.cos(ang), y + h - r + r * math.sin(ang)))
            for k in range(segments + 1):
                ang = math.pi/2 + (math.pi/2) * (k / segments)
                pts.append(Point2D(x + r + r * math.cos(ang), y + h - r + r * math.sin(ang)))
            for k in range(segments + 1):
                ang = math.pi + (math.pi/2) * (k / segments)
                pts.append(Point2D(x + r + r * math.cos(ang), y + r + r * math.sin(ang)))
            return Polyline(pts, is_closed=True)
        elif corner_type == "DogBone":
            r = corner_radius
            pts = [
                Point2D(x, y + r), Point2D(x, y + h - r),
                Point2D(x - r * 0.707, y + h + r * 0.707),
                Point2D(x + r, y + h), Point2D(x + w - r, y + h),
                Point2D(x + w + r * 0.707, y + h + r * 0.707),
                Point2D(x + w, y + h - r), Point2D(x + w, y + r),
                Point2D(x + w + r * 0.707, y - r * 0.707),
                Point2D(x + w - r, y), Point2D(x + r, y),
                Point2D(x - r * 0.707, y - r * 0.707)
            ]
            return Polyline(pts, is_closed=True)
        return Polyline([Point2D(x, y), Point2D(x + w, y), Point2D(x + w, y + h), Point2D(x, y + h)], is_closed=True)

    @staticmethod
    def create_circle(cx: float, cy: float, radius: float, num_segments: int = 64) -> Polyline:
        pts = []
        for i in range(num_segments):
            theta = 2.0 * math.pi * (i / num_segments)
            pts.append(Point2D(cx + radius * math.cos(theta), cy + radius * math.sin(theta)))
        return Polyline(pts, is_closed=True)

    @staticmethod
    def create_regular_polygon(cx: float, cy: float, radius: float, sides: int = 6) -> Polyline:
        pts = []
        for i in range(sides):
            theta = 2.0 * math.pi * (i / sides)
            pts.append(Point2D(cx + radius * math.cos(theta), cy + radius * math.sin(theta)))
        return Polyline(pts, is_closed=True)

    @staticmethod
    def create_star(cx: float, cy: float, outer_r: float, inner_r: float, points: int = 5) -> Polyline:
        pts = []
        for i in range(points * 2):
            r = outer_r if i % 2 == 0 else inner_r
            theta = math.pi * (i / points) - math.pi / 2
            pts.append(Point2D(cx + r * math.cos(theta), cy + r * math.sin(theta)))
        return Polyline(pts, is_closed=True)

    @staticmethod
    def evaluate_cubic_bezier(p0: Point2D, p1: Point2D, p2: Point2D, p3: Point2D, t: float) -> Point2D:
        u = 1.0 - t
        x = (u**3)*p0.x + 3*(u**2)*t*p1.x + 3*u*(t**2)*p2.x + (t**3)*p3.x
        y = (u**3)*p0.y + 3*(u**2)*t*p1.y + 3*u*(t**2)*p2.y + (t**3)*p3.y
        return Point2D(x, y)

    @staticmethod
    def offset_polygon(poly: Polyline, delta: float, corner_type: str = "Round") -> Polyline:
        if len(poly.points) < 3 or not poly.is_closed:
            return poly
        pts = poly.points
        n = len(pts)
        sign = 1.0 if poly.signed_area() >= 0 else -1.0
        out_pts = []
        for i in range(n):
            prev_pt = pts[(i - 1 + n) % n]
            curr_pt = pts[i]
            next_pt = pts[(i + 1) % n]
            
            e1 = Point2D(curr_pt.x - prev_pt.x, curr_pt.y - prev_pt.y)
            e2 = Point2D(next_pt.x - curr_pt.x, next_pt.y - curr_pt.y)
            l1 = math.hypot(e1.x, e1.y)
            l2 = math.hypot(e2.x, e2.y)
            if l1 < 1e-9 or l2 < 1e-9:
                continue
            # Outward normal for CCW polygon: (e.y / l, -e.x / l)
            n1 = Point2D(e1.y / l1 * sign, -e1.x / l1 * sign)
            n2 = Point2D(e2.y / l2 * sign, -e2.x / l2 * sign)
            
            bisector = Point2D(n1.x + n2.x, n1.y + n2.y)
            blen = math.hypot(bisector.x, bisector.y)
            if blen < 1e-9:
                bisector = n1
            else:
                bisector = Point2D(bisector.x / blen, bisector.y / blen)
                
            dot = n1.x * bisector.x + n1.y * bisector.y
            scale = 1.0 / max(0.1, dot)
            out_pts.append(Point2D(curr_pt.x + delta * bisector.x * scale,
                                   curr_pt.y + delta * bisector.y * scale))
        return Polyline(out_pts, is_closed=True, layer=poly.layer)

    @staticmethod
    def vector_doctor_diagnose(poly: Polyline, tolerance: float = 0.01) -> Dict[str, Any]:
        results = {
            "is_open": not poly.is_closed or (len(poly.points) > 0 and poly.points[0].distance_to(poly.points[-1]) > tolerance),
            "duplicate_nodes": [],
            "self_intersections": [],
            "zero_length_spans": []
        }
        pts = poly.points
        n = len(pts)
        if n < 2:
            return results
            
        for i in range(n - 1):
            if pts[i].distance_to(pts[i+1]) < tolerance:
                results["duplicate_nodes"].append((i, i+1))
                results["zero_length_spans"].append((i, i+1))
        
        # Self-intersections check
        max_i = n - 1 if poly.is_closed else n - 2
        for i in range(max_i):
            p1 = pts[i]
            p2 = pts[(i + 1) % n if poly.is_closed else i + 1]
            
            start_j = i + 2
            max_j = n if poly.is_closed else n - 1
            for j in range(start_j, max_j):
                if poly.is_closed and i == 0 and (j == n - 1 or j == n):
                    continue
                p3 = pts[j]
                p4 = pts[(j + 1) % n if poly.is_closed else j + 1]
                if VectorMathOracle._segments_intersect(p1, p2, p3, p4):
                    results["self_intersections"].append((i, j))
        return results

    @staticmethod
    def _segments_intersect(p1: Point2D, p2: Point2D, p3: Point2D, p4: Point2D) -> bool:
        def ccw(a, b, c):
            return (c.y - a.y) * (b.x - a.x) > (b.y - a.y) * (c.x - a.x)
        return (ccw(p1, p3, p4) != ccw(p2, p3, p4)) and (ccw(p1, p2, p3) != ccw(p1, p2, p4))

    @staticmethod
    def vector_doctor_repair(poly: Polyline, tolerance: float = 0.01) -> Polyline:
        if not poly.points:
            return poly
        cleaned = [poly.points[0]]
        for pt in poly.points[1:]:
            if pt.distance_to(cleaned[-1]) >= tolerance:
                cleaned.append(pt)
        is_closed = poly.is_closed
        if len(cleaned) >= 3 and cleaned[0].distance_to(cleaned[-1]) < tolerance:
            cleaned.pop()
            is_closed = True
        return Polyline(cleaned, is_closed=is_closed, layer=poly.layer)

    @staticmethod
    def compute_origin_offset(origin_index: int, width: float, height: float) -> Tuple[float, float]:
        if origin_index == 0:
            return (0.0, 0.0)
        elif origin_index == 1:
            return (0.0, -height)
        elif origin_index == 2:
            return (-width, -height)
        elif origin_index == 3:
            return (-width, 0.0)
        elif origin_index == 4:
            return (-width / 2.0, -height / 2.0)
        else:
            raise ValueError(f"Invalid origin index: {origin_index}. Must be 0..4")
