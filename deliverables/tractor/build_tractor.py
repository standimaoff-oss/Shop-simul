#!/usr/bin/env python3
"""Build a standalone, game-ready utility tractor model (GLB + OBJ/MTL).

Coordinates: meters, +Y up, +Z forward, X left/right.  The model is deliberately
kept outside ShopSim/assets: this tool produces a handoff asset, not a game integration.
Dependencies: numpy (pip install numpy).
"""
from __future__ import annotations
import json
import math
import struct
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

import numpy as np

OUT = Path(__file__).resolve().parent


def _srgb8(rgb):
    c = np.asarray(rgb, dtype=np.float64) / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


# Colors are authored in sRGB and stored internally in linear space (glTF PBR).
MATERIALS = {
    "paint_blue":      {"color": _srgb8((36, 91, 132)), "metallic": 0.48, "roughness": 0.31},
    "paint_blue_hi":   {"color": _srgb8((54, 119, 159)), "metallic": 0.42, "roughness": 0.34},
    "paint_blue_dark": {"color": _srgb8((24, 65, 97)), "metallic": 0.42, "roughness": 0.39},
    "roof":            {"color": _srgb8((205, 211, 210)), "metallic": 0.24, "roughness": 0.42},
    "roof_under":      {"color": _srgb8((70, 77, 79)), "metallic": 0.34, "roughness": 0.53},
    "glass":           {"color": _srgb8((91, 137, 151)), "alpha": 0.34, "metallic": 0.12, "roughness": 0.18, "doubleSided": True},
    "rubber":          {"color": _srgb8((25, 28, 28)), "metallic": 0.0, "roughness": 0.91},
    "rubber_hi":       {"color": _srgb8((43, 47, 47)), "metallic": 0.0, "roughness": 0.82},
    "black":           {"color": _srgb8((23, 27, 28)), "metallic": 0.12, "roughness": 0.58},
    "chassis":         {"color": _srgb8((48, 54, 55)), "metallic": 0.58, "roughness": 0.56},
    "steel":           {"color": _srgb8((153, 164, 164)), "metallic": 0.78, "roughness": 0.31},
    "steel_light":     {"color": _srgb8((203, 207, 202)), "metallic": 0.72, "roughness": 0.27},
    "steel_dark":      {"color": _srgb8((81, 91, 92)), "metallic": 0.74, "roughness": 0.4},
    "rim":             {"color": _srgb8((123, 169, 190)), "metallic": 0.67, "roughness": 0.32},
    "rim_hi":          {"color": _srgb8((184, 202, 204)), "metallic": 0.70, "roughness": 0.28},
    "seat":            {"color": _srgb8((36, 40, 39)), "metallic": 0.0, "roughness": 0.75},
    "seat_seam":       {"color": _srgb8((91, 96, 92)), "metallic": 0.0, "roughness": 0.7},
    "amber":           {"color": _srgb8((242, 139, 31)), "metallic": 0.05, "roughness": 0.24, "emissive": _srgb8((106, 37, 2))},
    "red_lens":        {"color": _srgb8((177, 32, 25)), "metallic": 0.04, "roughness": 0.25, "emissive": _srgb8((48, 2, 1))},
    "white_lens":      {"color": _srgb8((239, 229, 196)), "metallic": 0.06, "roughness": 0.2, "emissive": _srgb8((160, 139, 82))},
    "yellow":          {"color": _srgb8((221, 174, 45)), "metallic": 0.26, "roughness": 0.4},
    "floor":           {"color": _srgb8((181, 185, 182)), "metallic": 0.0, "roughness": 0.95},
}


def _unit(v):
    a = np.asarray(v, dtype=np.float64)
    n = float(np.linalg.norm(a))
    if n < 1e-12:
        return a
    return a / n


def _axis_basis(axis):
    """Return u,v with u x v = axis."""
    a = _unit(axis)
    ref = np.array([0.0, 1.0, 0.0]) if abs(a[1]) < 0.88 else np.array([1.0, 0.0, 0.0])
    u = _unit(np.cross(ref, a))
    v = _unit(np.cross(a, u))
    return u, v, a


class MeshBuilder:
    def __init__(self, name: str, material: str, parent: str | None = None):
        self.name = name
        self.material = material
        self.parent = parent
        self.vertices: list[np.ndarray] = []
        self.faces: list[tuple[int, int, int]] = []

    def add_smooth(self, vertices: Iterable, faces: Iterable):
        base = len(self.vertices)
        self.vertices.extend(np.asarray(v, dtype=np.float64) for v in vertices)
        self.faces.extend(tuple(base + int(i) for i in f) for f in faces)

    def add_polygon(self, points: Iterable, expected=None):
        pts = [np.asarray(p, dtype=np.float64) for p in points]
        if len(pts) < 3:
            return
        if expected is not None:
            n = np.cross(pts[1] - pts[0], pts[2] - pts[0])
            if np.dot(n, np.asarray(expected, dtype=np.float64)) < 0:
                pts.reverse()
        base = len(self.vertices)
        self.vertices.extend(pts)
        for i in range(1, len(pts) - 1):
            self.faces.append((base, base + i, base + i + 1))

    def arrays(self):
        if not self.vertices or not self.faces:
            return np.empty((0, 3), np.float32), np.empty((0, 3), np.float32), np.empty((0, 3), np.uint32)
        p = np.asarray(self.vertices, dtype=np.float64)
        f = np.asarray(self.faces, dtype=np.uint32)
        tri = p[f]
        fn = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        lens = np.linalg.norm(fn, axis=1)
        good = lens > 1e-12
        fn[good] /= lens[good, None]
        fn[~good] = (0, 1, 0)
        n = np.zeros_like(p)
        for j in range(3):
            np.add.at(n, f[:, j], fn * np.maximum(lens[:, None], 1e-7))
        nl = np.linalg.norm(n, axis=1)
        n /= np.maximum(nl[:, None], 1e-12)
        return p.astype(np.float32), n.astype(np.float32), f.astype(np.uint32)


@dataclass
class Model:
    meshes: list[MeshBuilder]
    groups: dict[str, np.ndarray]

    def __init__(self):
        self.meshes = []
        self.groups = {}
        self._by_key = {}

    def group(self, name: str, translation):
        self.groups[name] = np.asarray(translation, dtype=np.float64)

    def mesh(self, name: str, material: str, parent: str | None = None):
        key = (name, material, parent)
        if key not in self._by_key:
            b = MeshBuilder(name, material, parent)
            self._by_key[key] = b
            self.meshes.append(b)
        return self._by_key[key]

    def world_vertices(self, mesh: MeshBuilder):
        p = np.asarray(mesh.vertices, dtype=np.float64)
        if mesh.parent:
            p = p + self.groups[mesh.parent][None, :]
        return p


# ------------------------------ small mesh primitives ------------------------------

def add_box(mesh: MeshBuilder, center, size, basis=None):
    c = np.asarray(center, dtype=np.float64)
    h = np.asarray(size, dtype=np.float64) * 0.5
    B = np.eye(3) if basis is None else np.asarray(basis, dtype=np.float64)
    coords = {}
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                coords[(sx, sy, sz)] = c + B @ np.array([sx * h[0], sy * h[1], sz * h[2]])
    quads = [
        [(1, -1, -1), (1, 1, -1), (1, 1, 1), (1, -1, 1)],
        [(-1, -1, 1), (-1, 1, 1), (-1, 1, -1), (-1, -1, -1)],
        [(-1, 1, 1), (1, 1, 1), (1, 1, -1), (-1, 1, -1)],
        [(-1, -1, -1), (1, -1, -1), (1, -1, 1), (-1, -1, 1)],
        [(-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1)],
        [(-1, -1, -1), (-1, 1, -1), (1, 1, -1), (1, -1, -1)],
    ]
    for q in quads:
        mesh.add_polygon([coords[k] for k in q])


def add_beam(mesh: MeshBuilder, a, b, width, depth=None):
    a = np.asarray(a, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)
    axis = _unit(b - a)
    length = float(np.linalg.norm(b - a))
    if length < 1e-6:
        return
    ref = np.array([0.0, 1.0, 0.0]) if abs(axis[1]) < 0.88 else np.array([1.0, 0.0, 0.0])
    u = _unit(np.cross(ref, axis))
    v = _unit(np.cross(axis, u))
    add_box(mesh, (a + b) * 0.5, (width, width if depth is None else depth, length), np.column_stack((u, v, axis)))


def add_cylinder(mesh: MeshBuilder, a, b, r0, r1=None, segments=24, cap=True):
    a = np.asarray(a, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)
    axis_vec = b - a
    length = float(np.linalg.norm(axis_vec))
    if length < 1e-8:
        return
    u, v, axis = _axis_basis(axis_vec)
    if r1 is None:
        r1 = r0
    verts = []
    for center, radius in ((a, r0), (b, r1)):
        for i in range(segments):
            t = 2 * math.pi * i / segments
            verts.append(center + radius * (u * math.cos(t) + v * math.sin(t)))
    faces = []
    for i in range(segments):
        j = (i + 1) % segments
        faces.append((i, j, segments + j))
        faces.append((i, segments + j, segments + i))
    mesh.add_smooth(verts, faces)
    if cap:
        base = len(mesh.vertices)
        v0 = [a.copy()] + [a + r0 * (u * math.cos(2 * math.pi * i / segments) + v * math.sin(2 * math.pi * i / segments)) for i in range(segments)]
        f0 = [(0, 1 + (i + 1) % segments, 1 + i) for i in range(segments)]
        mesh.add_smooth(v0, f0)
        v1 = [b.copy()] + [b + r1 * (u * math.cos(2 * math.pi * i / segments) + v * math.sin(2 * math.pi * i / segments)) for i in range(segments)]
        f1 = [(0, 1 + i, 1 + (i + 1) % segments) for i in range(segments)]
        mesh.add_smooth(v1, f1)


def add_sphere(mesh: MeshBuilder, center, radius, rings=12, slices=24):
    """Smooth UV sphere with single pole vertices (no zero-area pole triangles)."""
    c = np.asarray(center, dtype=np.float64)
    verts = [c + np.array([0.0, radius, 0.0])]
    for j in range(1, rings):
        phi = math.pi * j / rings
        for i in range(slices):
            theta = 2 * math.pi * i / slices
            verts.append(c + radius * np.array([math.sin(phi) * math.cos(theta), math.cos(phi), math.sin(phi) * math.sin(theta)]))
    bottom = len(verts)
    verts.append(c + np.array([0.0, -radius, 0.0]))
    faces = []
    def outward(tri):
        pts = np.asarray([verts[k] for k in tri])
        n = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        if np.dot(n, pts.mean(axis=0) - c) < 0:
            return (tri[0], tri[2], tri[1])
        return tri
    # North fan.
    for i in range(slices):
        a = 1 + i
        b = 1 + (i + 1) % slices
        faces.append(outward((0, a, b)))
    # Quad bands between non-pole rings.
    ring_count = rings - 1
    for j in range(ring_count - 1):
        row0 = 1 + j * slices
        row1 = row0 + slices
        for i in range(slices):
            ni = (i + 1) % slices
            a, b, cidx, d = row0 + i, row0 + ni, row1 + ni, row1 + i
            faces.extend((outward((a, b, cidx)), outward((a, cidx, d))))
    # South fan.
    last_row = 1 + (ring_count - 1) * slices
    for i in range(slices):
        a = last_row + i
        b = last_row + (i + 1) % slices
        faces.append(outward((a, bottom, b)))
    mesh.add_smooth(verts, faces)


def add_torus(mesh: MeshBuilder, center, axis, major_radius, minor_radius, major_segments=48, minor_segments=10):
    center = np.asarray(center, dtype=np.float64)
    u, v, n = _axis_basis(axis)
    verts = []
    for i in range(major_segments):
        phi = 2 * math.pi * i / major_segments
        radial = u * math.cos(phi) + v * math.sin(phi)
        for j in range(minor_segments):
            theta = 2 * math.pi * j / minor_segments
            verts.append(center + radial * (major_radius + minor_radius * math.cos(theta)) + n * (minor_radius * math.sin(theta)))
    faces = []
    for i in range(major_segments):
        for j in range(minor_segments):
            i1 = (i + 1) % major_segments
            j1 = (j + 1) % minor_segments
            a = i * minor_segments + j
            b = i1 * minor_segments + j
            c = i1 * minor_segments + j1
            d = i * minor_segments + j1
            faces.extend(((a, b, c), (a, c, d)))
    mesh.add_smooth(verts, faces)


def add_arch_tube(mesh: MeshBuilder, x, cy, cz, path_radius, tube_radius, start, end, steps=36, sides=8):
    """Continuous closed tubular trim following an arch; avoids uncapped segment seams."""
    verts = []
    centers = []
    radial_dirs = []
    tangents = []
    for i in range(steps + 1):
        a = start + (end - start) * i / steps
        radial = np.array([0.0, math.cos(a), math.sin(a)])
        tangent = np.array([0.0, -math.sin(a), math.cos(a)])
        center = np.array([x, cy + path_radius * math.cos(a), cz + path_radius * math.sin(a)])
        centers.append(center)
        radial_dirs.append(radial)
        tangents.append(tangent)
        for j in range(sides):
            phi = 2 * math.pi * j / sides
            offset = np.array([1.0, 0.0, 0.0]) * (tube_radius * math.cos(phi)) + radial * (tube_radius * math.sin(phi))
            verts.append(center + offset)
    faces = []
    for i in range(steps):
        amid = start + (end - start) * (i + .5) / steps
        radial_mid = np.array([0.0, math.cos(amid), math.sin(amid)])
        for j in range(sides):
            j1 = (j + 1) % sides
            a = i * sides + j
            d = i * sides + j1
            c = (i + 1) * sides + j1
            b = (i + 1) * sides + j
            for tri in ((a, d, c), (a, c, b)):
                pts = np.asarray([verts[k] for k in tri])
                normal = np.cross(pts[1] - pts[0], pts[2] - pts[0])
                phi_mid = 2 * math.pi * (j + .5) / sides
                expected = np.array([math.cos(phi_mid), 0.0, 0.0]) + radial_mid * math.sin(phi_mid)
                if np.dot(normal, expected) < 0:
                    tri = (tri[0], tri[2], tri[1])
                faces.append(tri)
    mesh.add_smooth(verts, faces)
    # Separate flat triangle fans cap only the two end rings; radial cap edges are shared.
    for idx, outward in ((0, -tangents[0]), (steps, tangents[-1])):
        cap_center = centers[idx]
        ring = [verts[idx * sides + j] for j in range(sides)]
        base = len(mesh.vertices)
        mesh.vertices.append(cap_center.copy())
        mesh.vertices.extend(np.asarray(p, dtype=np.float64) for p in ring)
        for j in range(sides):
            a, b = base + 1 + j, base + 1 + (j + 1) % sides
            tri = (base, a, b)
            pts = np.asarray([mesh.vertices[k] for k in tri])
            if np.dot(np.cross(pts[1] - pts[0], pts[2] - pts[0]), outward) < 0:
                tri = (base, b, a)
            mesh.faces.append(tri)


def add_loft_box_z(mesh: MeshBuilder, stations, bevel=0.035):
    """Loft a chamfered rectangular body along +Z; stations=(z, center_y, half_x, half_y)."""
    section = []
    for z, cy, hx, hy in stations:
        b = min(bevel, hx * 0.42, hy * 0.42)
        # CCW in the X/Y plane: bottom edge, right edge, top edge, left edge.
        xy = [(-hx + b, -hy), (hx - b, -hy), (hx, -hy + b), (hx, hy - b),
              (hx - b, hy), (-hx + b, hy), (-hx, hy - b), (-hx, -hy + b)]
        section.append([np.array([x, cy + y, z], dtype=np.float64) for x, y in xy])
    for s in range(len(section) - 1):
        a, b = section[s], section[s + 1]
        for i in range(8):
            j = (i + 1) % 8
            mesh.add_polygon((a[i], a[j], b[j], b[i]))
    mesh.add_polygon(list(reversed(section[0])))
    mesh.add_polygon(section[-1])


def add_surface_quad(mesh: MeshBuilder, points, expected):
    mesh.add_polygon(points, expected=expected)


def add_tire(mesh: MeshBuilder, half_width, profile, segments=64):
    """Smooth agricultural-tire shell, revolved about the local X axle."""
    verts = []
    for x, radius in profile:
        for j in range(segments):
            t = 2 * math.pi * j / segments
            verts.append((x, radius * math.cos(t), radius * math.sin(t)))
    faces = []
    m = len(profile)
    # Profile is ordered clockwise in (x, radius); angular x profile winding gives outward normals.
    for i in range(m):
        ni = (i + 1) % m
        for j in range(segments):
            nj = (j + 1) % segments
            a = i * segments + j
            b = i * segments + nj
            c = ni * segments + nj
            d = ni * segments + j
            faces.extend(((a, b, c), (a, c, d)))
    mesh.add_smooth(verts, faces)


def add_tread(mesh: MeshBuilder, radius, half_width, count, height, lug_ratio=0.77):
    """One-piece V-chevron lug per pitch, without coincident internal split faces."""
    period = 2 * math.pi * radius / count
    half_l = period * lug_ratio * 0.5
    base_r = radius - height * 0.42
    top_r = radius + height * 0.55
    for k in range(count):
        theta = 2 * math.pi * k / count
        tangent = np.array([0.0, -math.sin(theta), math.cos(theta)])
        radial = np.array([0.0, math.cos(theta), math.sin(theta)])
        shift = period * 0.39
        # Boundary of the whole V lug in (axle, circumference) coordinates.
        outline = [(-half_width, -half_l + shift), (0.0, -half_l),
                   (half_width, -half_l + shift), (half_width, half_l + shift),
                   (0.0, half_l), (-half_width, half_l + shift)]
        def point(x, s, r):
            ang = theta + s / max(radius, 1e-5)
            return np.array([x, r * math.cos(ang), r * math.sin(ang)], dtype=np.float64)
        low = [point(x, s, base_r) for x, s in outline]
        high = [point(x, s, top_r) for x, s in outline]
        # The crown is split into two convex quads which meet at a shared center ridge;
        # no hidden face is duplicated between left and right tread arms.
        left_top = [point(0.0, -half_l, top_r), point(-half_width, -half_l + shift, top_r),
                    point(-half_width, half_l + shift, top_r), point(0.0, half_l, top_r)]
        right_top = [point(0.0, -half_l, top_r), point(0.0, half_l, top_r),
                     point(half_width, half_l + shift, top_r), point(half_width, -half_l + shift, top_r)]
        left_low = [point(0.0, -half_l, base_r), point(-half_width, -half_l + shift, base_r),
                    point(-half_width, half_l + shift, base_r), point(0.0, half_l, base_r)]
        right_low = [point(0.0, -half_l, base_r), point(0.0, half_l, base_r),
                     point(half_width, half_l + shift, base_r), point(half_width, -half_l + shift, base_r)]
        mesh.add_polygon(left_top, expected=radial)
        mesh.add_polygon(right_top, expected=radial)
        mesh.add_polygon(list(reversed(left_low)), expected=-radial)
        mesh.add_polygon(list(reversed(right_low)), expected=-radial)
        # Close the six perimeter edges; the two inner center-ridge edges remain shared.
        edge_normals = [-tangent, -tangent, np.array([1., 0., 0.]), tangent, tangent, np.array([-1., 0., 0.])]
        for i in range(6):
            j = (i + 1) % 6
            mesh.add_polygon((low[i], low[j], high[j], high[i]), expected=edge_normals[i])


def add_wheel(model: Model, key: str, center, radius, width, rear=True):
    group = f"Wheel_{key}"
    model.group(group, center)
    parent = group
    half = width * 0.5
    if rear:
        profile = [(-half, radius * .72), (-half, radius * .79), (-half * .84, radius * .88),
                   (-half * .55, radius * .965), (0, radius), (half * .55, radius * .965),
                   (half * .84, radius * .88), (half, radius * .79), (half, radius * .72),
                   (half * .73, radius * .685), (-half * .73, radius * .685)]
        tread_half, count, tread_h = width * .385, 28, .085
        rim_r = radius * .54
    else:
        profile = [(-half, radius * .73), (-half, radius * .81), (-half * .78, radius * .92),
                   (-half * .42, radius * .985), (0, radius), (half * .42, radius * .985),
                   (half * .78, radius * .92), (half, radius * .81), (half, radius * .73),
                   (half * .70, radius * .69), (-half * .70, radius * .69)]
        tread_half, count, tread_h = width * .36, 23, .062
        rim_r = radius * .53
    tire = model.mesh(f"Tire_{key}", "rubber", parent)
    add_tire(tire, half, profile, segments=72 if rear else 60)
    tread = model.mesh(f"Chevron_Tread_{key}", "rubber_hi", parent)
    add_tread(tread, radius, tread_half, count, tread_h)

    # Moulded sidewall bead and a fine outer groove on both sides.
    for side in (-1.0, 1.0):
        x = side * (half * .82)
        band = model.mesh(f"Sidewall_Bead_{key}", "rubber_hi", parent)
        add_torus(band, (x, 0, 0), (1, 0, 0), radius * .755, .012 if rear else .009, 48, 8)
        fine = model.mesh(f"Sidewall_Groove_{key}", "rubber", parent)
        add_torus(fine, (side * (half * .90), 0, 0), (1, 0, 0), radius * .68, .008, 48, 7)

    # Steel rim barrel, dished faces, bead rings and wheel centers.
    barrel = model.mesh(f"Rim_Barrel_{key}", "rim", parent)
    add_cylinder(barrel, (-half * .72, 0, 0), (half * .72, 0, 0), rim_r * .91, segments=48)
    for side in (-1.0, 1.0):
        xface = side * (half * .76)
        face = model.mesh(f"Rim_Dish_{key}", "rim", parent)
        add_cylinder(face, (xface, 0, 0), (xface + side * .012, 0, 0), rim_r, segments=48)
        lip = model.mesh(f"Rim_Lip_{key}", "rim_hi", parent)
        add_torus(lip, (side * (half * .80), 0, 0), (1, 0, 0), rim_r * .93, .018 if rear else .012, 48, 8)
        center_hub = model.mesh(f"Hub_{key}", "steel", parent)
        add_cylinder(center_hub, (side * half * .81, 0, 0), (side * (half * .98), 0, 0), rim_r * .38, segments=32)
        hub_cap = model.mesh(f"Hub_Cap_{key}", "steel_light", parent)
        add_cylinder(hub_cap, (side * half * .98, 0, 0), (side * (half * 1.035), 0, 0), rim_r * .19, segments=28)
        inner_ring = model.mesh(f"Rim_Inner_Ring_{key}", "steel_dark", parent)
        add_torus(inner_ring, (side * half * .84, 0, 0), (1, 0, 0), rim_r * .56, .012, 40, 7)
        # Eight stout spokes give the dish a cast-metal silhouette.
        spokes = model.mesh(f"Rim_Spokes_{key}", "rim_hi", parent)
        for i in range(8):
            ang = 2 * math.pi * i / 8 + .14
            r0, r1 = rim_r * .25, rim_r * .79
            p0 = np.array([side * half * .82, r0 * math.cos(ang), r0 * math.sin(ang)])
            p1 = np.array([side * half * .82, r1 * math.cos(ang + .04), r1 * math.sin(ang + .04)])
            add_beam(spokes, p0, p1, .055 if rear else .038, .040 if rear else .030)
        nuts = model.mesh(f"Wheel_Nuts_{key}", "steel_dark", parent)
        nut_r = rim_r * .63
        for i in range(10 if rear else 8):
            ang = 2 * math.pi * i / (10 if rear else 8)
            y, z = nut_r * math.cos(ang), nut_r * math.sin(ang)
            add_cylinder(nuts, (side * half * .86, y, z), (side * half * .99, y, z), .021 if rear else .016, segments=8)


def build_tractor() -> Model:
    M = Model()

    # Main ladder chassis and transmission.
    ch = M.mesh("Main_Chassis", "chassis")
    add_box(ch, (0, .69, -.12), (.61, .27, 3.18))
    rails = M.mesh("Frame_Rails", "steel_dark")
    for x in (-.34, .34):
        add_box(rails, (x, .69, -.12), (.12, .22, 3.05))
        add_box(rails, (x, .49, -.32), (.08, .12, .64))
    gearbox = M.mesh("Transmission_Housing", "chassis")
    add_loft_box_z(gearbox, [(-.96, .76, .35, .23), (-.72, .78, .39, .29), (-.12, .78, .35, .30)], .045)
    engine = M.mesh("Diesel_Engine", "chassis")
    add_loft_box_z(engine, [(.10, .91, .29, .23), (.28, .91, .34, .29), (1.16, .88, .30, .26)], .035)
    engine_detail = M.mesh("Engine_Details", "steel_dark")
    add_box(engine_detail, (0, .66, .60), (.59, .15, .93))
    for side in (-1, 1):
        add_box(engine_detail, (side * .31, .88, .48), (.05, .29, .69))
        for i in range(4):
            add_box(engine_detail, (side * .342, .83 + i * .055, .56), (.018, .018, .55))
    # Front and rear axles, differential housings, drive shafts and steering links.
    axle = M.mesh("Front_Axle", "steel_dark")
    add_box(axle, (0, .54, .92), (1.44, .15, .20))
    add_sphere(axle, (0, .54, .92), .17, 10, 20)
    add_cylinder(axle, (-.82, .54, .92), (.82, .54, .92), .095, segments=24)
    rear_axle = M.mesh("Rear_Axle", "steel_dark")
    add_cylinder(rear_axle, (-.95, .79, -1.12), (.95, .79, -1.12), .135, segments=28)
    add_sphere(rear_axle, (0, .78, -1.12), .22, 12, 24)
    driveline = M.mesh("Driveline", "steel_dark")
    add_cylinder(driveline, (0, .58, .59), (0, .72, -.78), .082, .065, 20)
    add_beam(driveline, (-.49, .51, .90), (.49, .51, .90), .055, .07)
    for side in (-1, 1):
        add_cylinder(driveline, (side * .36, .61, .88), (side * .69, .53, .94), .042, segments=14)
        add_sphere(driveline, (side * .70, .53, .94), .072, 8, 14)
        add_box(driveline, (side * .86, .72, -1.12), (.16, .21, .35))

    # Blue bonnet, with tapered shoulders and a small top break.
    hood = M.mesh("Engine_Bonnet", "paint_blue")
    add_loft_box_z(hood, [
        (-.02, 1.44, .455, .365),
        (.22, 1.48, .475, .405),
        (1.42, 1.46, .432, .354),
        (1.84, 1.34, .385, .285),
    ], .055)
    hood_trim = M.mesh("Bonnet_Trim", "paint_blue_hi")
    # Raised narrow upper accent and two side seam strips.
    add_loft_box_z(hood_trim, [(0.12, 1.879, .355, .018), (1.35, 1.823, .315, .017)], .012)
    seams = M.mesh("Bonnet_Side_Trim", "steel_dark")
    for side in (-1, 1):
        add_beam(seams, (side * .469, 1.18, .18), (side * .435, 1.18, 1.39), .018, .018)
        add_box(seams, (side * .445, 1.16, .18), (.022, .09, .075))

    # Recessed front grille and radiator mesh.
    grille_frame = M.mesh("Front_Grille_Frame", "paint_blue_dark")
    add_box(grille_frame, (0, 1.405, 1.858), (.715, .52, .035))
    grille = M.mesh("Radiator_Grille", "black")
    add_box(grille, (0, 1.405, 1.881), (.60, .414, .018))
    bars = M.mesh("Grille_Vertical_Fins", "steel_dark")
    for i in range(15):
        x = -.274 + i * .0392
        add_box(bars, (x, 1.405, 1.897), (.012, .378, .018))
    horizontal = M.mesh("Grille_Horizontal_Fins", "black")
    for y in (1.27, 1.38, 1.49, 1.54):
        add_box(horizontal, (0, y, 1.898), (.605, .012, .020))
    grille_badge = M.mesh("Front_Badge", "steel_light")
    add_box(grille_badge, (0, 1.676, 1.904), (.19, .045, .014))

    lamps = M.mesh("Front_Lamp_Housings", "black")
    lenses = M.mesh("Front_Headlamps", "white_lens")
    bezels = M.mesh("Headlamp_Bezels", "steel_light")
    indicators = M.mesh("Front_Indicators", "amber")
    for side in (-1, 1):
        x = side * .317
        add_cylinder(lamps, (x, 1.625, 1.875), (x, 1.625, 1.918), .084, segments=28)
        add_torus(bezels, (x, 1.625, 1.920), (0, 0, 1), .073, .011, 32, 8)
        add_cylinder(lenses, (x, 1.625, 1.918), (x, 1.625, 1.932), .061, segments=28)
        add_box(indicators, (side * .375, 1.245, 1.894), (.052, .092, .032))
        add_box(indicators, (side * .455, 1.39, 1.69), (.018, .086, .045))

    # Dark front ballast block, tow eye and step-shaped weight stack.
    bumper = M.mesh("Front_Ballast", "chassis")
    add_box(bumper, (0, .79, 1.94), (1.07, .20, .24))
    add_box(bumper, (0, .91, 1.85), (.76, .08, .20))
    weights = M.mesh("Front_Weights", "steel_dark")
    for i in range(4):
        add_box(weights, (0, .79, 1.79 - i * .105), (.58 - i * .045, .12, .11))
    tow = M.mesh("Front_Tow_Hook", "steel")
    add_cylinder(tow, (0, .66, 2.01), (0, .66, 2.12), .043, segments=16)
    add_torus(tow, (0, .66, 2.10), (0, 1, 0), .066, .018, 24, 8)

    # Side engine service panels, cooling slots and fasteners.
    for side in (-1, 1):
        panel = M.mesh(f"Side_Service_Panel_{'L' if side < 0 else 'R'}", "paint_blue_hi")
        add_box(panel, (side * .461, 1.42, .86), (.025, .255, .53))
        vent = M.mesh(f"Side_Vent_Recess_{'L' if side < 0 else 'R'}", "paint_blue_dark")
        add_box(vent, (side * .478, 1.428, .89), (.018, .186, .385))
        slats = M.mesh(f"Cooling_Louvers_{'L' if side < 0 else 'R'}", "black")
        for i in range(7):
            y = 1.355 + i * .024
            add_beam(slats, (side * .492, y, .716), (side * .492, y + .038, 1.04), .014, .020)
        bolts = M.mesh(f"Service_Panel_Bolts_{'L' if side < 0 else 'R'}", "steel_light")
        for z in (.63, 1.09):
            for y in (1.32, 1.52):
                add_cylinder(bolts, (side * .48, y, z), (side * .495, y, z), .012, segments=8)
        # Lower blue side rail and raised model plate.
        trim = M.mesh(f"Lower_Bonnet_Rail_{'L' if side < 0 else 'R'}", "paint_blue_dark")
        add_beam(trim, (side * .44, 1.06, .18), (side * .41, 1.06, 1.32), .055, .055)
        label = M.mesh(f"Drive_Label_Plate_{'L' if side < 0 else 'R'}", "steel_dark")
        add_box(label, (side * .484, 1.49, .27), (.020, .12, .27))
        # Compact, unbranded raised "85" model badge, built as clean seven-segment strokes.
        decal = M.mesh(f"85_Model_Badge_{'L' if side < 0 else 'R'}", "steel_light")
        cx, cy = .30, 1.50  # text runs along Z on the side panel
        # Each digit is laid out in the Y/Z plane; segment names follow a standard 7-segment display.
        digit_segments = {"8": "abcdefg", "5": "acdfg"}
        strokes = {
            "a": (0.0,  .036, 0.0,  .012, .042),
            "g": (0.0,  0.000, 0.0, .012, .042),
            "d": (0.0, -.036, 0.0, .012, .042),
            "f": (0.0,  .018, -.024, .030, .012),
            "b": (0.0,  .018,  .024, .030, .012),
            "e": (0.0, -.018, -.024, .030, .012),
            "c": (0.0, -.018,  .024, .030, .012),
        }
        mirrored_segments = str.maketrans({"f": "b", "b": "f", "e": "c", "c": "e"})
        for digit_i, digit in enumerate(("8", "5")):
            # The opposite side is viewed from the opposite X direction: mirror both glyphs
            # and their positions so the small model badge reads "85" from either side.
            zshift = cx + ((digit_i - .5) if side < 0 else (.5 - digit_i)) * .068
            segment_codes = digit_segments[digit]
            if side > 0 and digit == "5":
                segment_codes = segment_codes.translate(mirrored_segments)
            for code in segment_codes:
                _, dy, dz, sy, sz = strokes[code]
                add_box(decal, (side * .499, cy + dy, zshift + dz), (.010, sy, sz))

    # Exhaust stack, heat guard and intake canister.
    exhaust = M.mesh("Exhaust_Stack", "steel_dark")
    add_cylinder(exhaust, (.318, 1.75, .66), (.318, 2.43, .66), .044, .038, 24)
    add_cylinder(exhaust, (.318, 2.40, .66), (.318, 2.47, .66), .055, .048, 24)
    add_torus(exhaust, (.318, 1.90, .66), (0, 1, 0), .057, .012, 24, 8)
    exhaust_guard = M.mesh("Exhaust_Heat_Guard", "black")
    add_cylinder(exhaust_guard, (.318, 1.82, .66), (.318, 2.15, .66), .072, .060, 24)
    for i in range(6):
        add_box(exhaust_guard, (.318, 1.88 + i * .043, .72), (.065, .010, .012))
    intake = M.mesh("Air_Filter", "black")
    add_cylinder(intake, (-.325, 1.74, .48), (-.325, 2.32, .48), .055, .055, 24)
    add_cylinder(intake, (-.325, 2.30, .48), (-.325, 2.38, .48), .080, .070, 24)
    add_torus(intake, (-.325, 2.19, .48), (0, 1, 0), .060, .009, 24, 7)

    # Cabin lower platform, dark floor and side access steps.
    cab_floor = M.mesh("Cab_Floor", "black")
    add_box(cab_floor, (0, 1.78, -.37), (1.13, .12, 1.22))
    tank = M.mesh("Fuel_Tank", "paint_blue_dark")
    add_box(tank, (0, 1.62, -.60), (.84, .18, .45))
    steps = M.mesh("Cab_Steps", "steel_dark")
    for side in (-1, 1):
        add_box(steps, (side * .72, 1.13, -.28), (.32, .07, .46))
        add_box(steps, (side * .70, 1.34, -.30), (.29, .06, .40))
        # Perforated non-slip step dots.
        dots = M.mesh(f"Step_Grip_{'L' if side < 0 else 'R'}", "steel_light")
        for z in (-.44, -.31, -.18):
            for xoff in (-.08, .0, .08):
                add_sphere(dots, (side * .72 + xoff, 1.171, z), .016, 6, 8)

    # Cab glazing, structural pillars, seals, door and roof.
    cab_frame = M.mesh("Cab_Safety_Frame", "steel_dark")
    z_fb, z_ft = .28, .095
    z_rb, z_rt = -1.02, -.86
    y_bottom, y_top = 1.79, 2.53
    half_w = .60
    for side in (-1, 1):
        # Four structural uprights, slightly swept to follow cab glazing.
        add_beam(cab_frame, (side * .55, y_bottom, z_fb), (side * .60, y_top, z_ft), .063, .064)
        add_beam(cab_frame, (side * .55, y_bottom, z_rb), (side * .60, y_top, z_rt), .063, .064)
        add_beam(cab_frame, (side * .60, y_bottom, -.36), (side * .60, y_top, -.36), .060, .062)
        add_beam(cab_frame, (side * .55, 1.84, z_fb), (side * .55, 1.84, z_rb), .045, .05)
        add_beam(cab_frame, (side * .60, 2.48, z_ft), (side * .60, 2.48, z_rt), .055, .055)
    # Front and rear cross members, roof rails.
    add_beam(cab_frame, (-.55, 1.84, z_fb), (.55, 1.84, z_fb), .055, .055)
    add_beam(cab_frame, (-.60, 2.48, z_ft), (.60, 2.48, z_ft), .060, .060)
    add_beam(cab_frame, (-.55, 1.84, z_rb), (.55, 1.84, z_rb), .055, .055)
    add_beam(cab_frame, (-.60, 2.48, z_rt), (.60, 2.48, z_rt), .060, .060)

    glass = M.mesh("Cab_Glass_Panels", "glass")
    # Front windshield, slight rearward rake; +Z-facing normal.
    add_surface_quad(glass, [(-.50, 1.98, .265), (.50, 1.98, .265), (.535, 2.43, .105), (-.535, 2.43, .105)], (0, 0, 1))
    # Rear screen.
    add_surface_quad(glass, [(.50, 1.98, -.995), (-.50, 1.98, -.995), (-.535, 2.43, -.835), (.535, 2.43, -.835)], (0, 0, -1))
    for side in (-1, 1):
        # Main side door glass and rear quarter glass.
        x = side * .575
        exp = (side, 0, 0)
        add_surface_quad(glass, [(x, 1.99, .13), (x, 1.99, -.33), (x, 2.42, -.33), (x, 2.42, .13)], exp)
        add_surface_quad(glass, [(x, 1.99, -.40), (x, 1.99, -.91), (x, 2.42, -.81), (x, 2.42, -.40)], exp)
        # Painted lower door skin, handle, latch and hinges.
        door = M.mesh(f"Cab_Door_Skin_{'L' if side < 0 else 'R'}", "paint_blue")
        add_box(door, (side * .578, 1.885, -.105), (.048, .135, .55))
        handle = M.mesh(f"Door_Handle_{'L' if side < 0 else 'R'}", "steel_light")
        add_box(handle, (side * .612, 1.91, -.27), (.018, .025, .11))
        hinges = M.mesh(f"Door_Hinges_{'L' if side < 0 else 'R'}", "steel_dark")
        for y in (1.82, 1.94):
            add_box(hinges, (side * .613, y, .03), (.022, .05, .07))
        seal = M.mesh(f"Door_Window_Seal_{'L' if side < 0 else 'R'}", "black")
        for z in (.13, -.33, -.40, -.91):
            add_beam(seal, (side * .588, 2.0, z), (side * .588, 2.41, z + (0 if z > -.35 else .08)), .012, .012)
    # Glass gaskets and windshield wipers.
    seals = M.mesh("Windshield_Rubbers", "black")
    for side in (-1, 1):
        add_beam(seals, (side * .51, 1.98, .272), (side * .545, 2.43, .112), .018, .022)
    add_beam(seals, (-.51, 1.98, .272), (.51, 1.98, .272), .018, .022)
    add_beam(seals, (-.545, 2.43, .112), (.545, 2.43, .112), .018, .022)
    wipers = M.mesh("Glass_Wipers", "black")
    add_beam(wipers, (-.36, 2.005, .270), (.08, 2.075, .235), .018, .012)
    add_beam(wipers, (.12, 2.00, .270), (.44, 2.08, .235), .016, .012)
    add_beam(wipers, (-.39, 2.42, -.83), (.35, 2.40, -.82), .016, .012)

    roof = M.mesh("Cab_Roof", "roof")
    add_loft_box_z(roof, [(-1.02, 2.55, .655, .085), (-.90, 2.57, .67, .12), (.16, 2.57, .67, .12), (.27, 2.55, .64, .085)], .055)
    roof_under = M.mesh("Roof_Underside", "roof_under")
    add_box(roof_under, (0, 2.478, -.37), (1.17, .045, 1.22))
    roof_details = M.mesh("Roof_Ribs", "steel_dark")
    for z in (-.82, -.55, -.28, -.01):
        add_box(roof_details, (0, 2.48, z), (1.12, .025, .028))

    # Cab interior: seat, dashboard, steering and controls.
    interior = M.mesh("Cab_Interior", "seat")
    add_box(interior, (0, 1.83, -.54), (.42, .11, .43))
    add_box(interior, (0, 2.055, -.74), (.42, .43, .13), np.array([[1,0,0],[0,.92,-.39],[0,.39,.92]], dtype=float))
    add_box(interior, (0, 1.96, -.50), (.50, .06, .12))
    # Seat seams / cushion panels.
    seat_seams = M.mesh("Seat_Stitching", "seat_seam")
    add_beam(seat_seams, (-.18, 1.90, -.70), (.18, 1.90, -.70), .012, .012)
    add_beam(seat_seams, (-.18, 2.09, -.67), (.18, 2.09, -.67), .012, .012)
    controls = M.mesh("Dashboard", "black")
    add_box(controls, (0, 2.08, .17), (.91, .20, .14))
    add_box(controls, (0, 2.15, .22), (.56, .10, .10))
    gauge_faces = M.mesh("Dashboard_Gauges", "steel_dark")
    for x in (-.26, -.08, .10, .27):
        add_cylinder(gauge_faces, (x, 2.14, .225), (x, 2.157, .225), .044, segments=20)
    gauge_glass = M.mesh("Gauge_Glass", "glass")
    for x in (-.26, -.08, .10, .27):
        add_cylinder(gauge_glass, (x, 2.157, .225), (x, 2.163, .225), .034, segments=20)
    steering = M.mesh("Steering_Column", "steel_dark")
    add_cylinder(steering, (0, 1.91, .33), (0, 2.145, .18), .035, .027, 16)
    steering_wheel = M.mesh("Steering_Wheel", "black")
    add_torus(steering_wheel, (0, 2.15, .18), (0, 0, 1), .165, .015, 40, 8)
    for i in range(3):
        ang = 2 * math.pi * i / 3 + .25
        add_beam(steering_wheel, (0, 2.15, .18), (.145 * math.cos(ang), 2.15 + .145 * math.sin(ang), .18), .018, .018)
    controls_levers = M.mesh("Gear_And_Hydraulic_Levers", "steel_dark")
    for x, z in ((.30, -.18), (.39, -.30), (-.31, -.15)):
        add_cylinder(controls_levers, (x, 1.80, z), (x, 2.03, z + .035), .014, .011, 12)
        add_sphere(controls_levers, (x, 2.04, z + .035), .033, 8, 12)
    pedals = M.mesh("Pedals", "steel_dark")
    add_beam(pedals, (-.34, 1.79, .28), (-.40, 1.87, .18), .044, .023)
    add_beam(pedals, (.31, 1.79, .27), (.36, 1.87, .17), .044, .023)

    # Exterior mirrors, work lights, beacon and small antenna.
    mirrors = M.mesh("Mirror_Arms", "steel_dark")
    mirror_heads = M.mesh("Side_Mirrors", "black")
    mirror_glass = M.mesh("Mirror_Glass", "steel_light")
    for side in (-1, 1):
        add_beam(mirrors, (side * .61, 2.28, .03), (side * .84, 2.35, .16), .025, .027)
        add_beam(mirrors, (side * .84, 2.35, .16), (side * .91, 2.35, .16), .022, .022)
        add_box(mirror_heads, (side * .96, 2.37, .16), (.12, .20, .075))
        add_box(mirror_glass, (side * 1.025, 2.37, .16), (.008, .15, .135))
    worklights = M.mesh("Roof_Worklight_Housings", "black")
    worklenses = M.mesh("Roof_Work_Lenses", "white_lens")
    for side in (-1, 1):
        for z in (.14, -.91):
            add_box(worklights, (side * .49, 2.61, z), (.18, .12, .15))
            add_box(worklenses, (side * .49, 2.61, z + (.08 if z > 0 else -.08)), (.12, .075, .018))
    beacon_base = M.mesh("Beacon_Base", "steel_dark")
    add_cylinder(beacon_base, (0, 2.64, -.39), (0, 2.69, -.39), .09, segments=24)
    beacon = M.mesh("Amber_Beacon", "amber")
    add_cylinder(beacon, (0, 2.68, -.39), (0, 2.72, -.39), .066, segments=24)
    add_sphere(beacon, (0, 2.755, -.39), .061, 10, 24)
    add_torus(beacon, (0, 2.70, -.39), (0, 1, 0), .066, .009, 24, 7)
    antenna = M.mesh("Cab_Antenna", "steel_dark")
    add_cylinder(antenna, (-.47, 2.66, -.83), (-.52, 2.95, -.91), .008, .004, 10)

    # Rear cab panel and rear lights / license plate.
    rear_skin = M.mesh("Rear_Cab_Panel", "paint_blue_dark")
    add_box(rear_skin, (0, 1.91, -1.035), (.92, .19, .065))
    tail = M.mesh("Rear_Lamp_Housings", "black")
    tail_red = M.mesh("Rear_Tail_Lamps", "red_lens")
    tail_amber = M.mesh("Rear_Indicators", "amber")
    for side in (-1, 1):
        add_box(tail, (side * .50, 1.67, -1.05), (.16, .25, .075))
        add_box(tail_red, (side * .50, 1.70, -1.008), (.11, .10, .025))
        add_box(tail_amber, (side * .50, 1.58, -1.008), (.11, .075, .025))
        add_box(tail_red, (side * .50, 1.82, -1.008), (.09, .035, .025))
    plate = M.mesh("Rear_Plate", "steel_light")
    add_box(plate, (0, 1.60, -1.085), (.28, .12, .025))

    # Rear 3-point hitch, PTO shaft, drawbar, lift rods and hydraulic couplers.
    hitch = M.mesh("Rear_Hitch", "steel_dark")
    add_box(hitch, (0, .58, -1.54), (.58, .22, .28))
    add_box(hitch, (0, .69, -1.46), (.40, .16, .18))
    add_cylinder(hitch, (-.35, .51, -1.58), (.35, .51, -1.58), .055, segments=18)
    for side in (-1, 1):
        add_beam(hitch, (side * .31, .59, -1.30), (side * .45, .45, -1.92), .09, .075)
        add_sphere(hitch, (side * .45, .45, -1.92), .074, 8, 14)
        add_beam(hitch, (side * .27, .58, -1.34), (side * .31, .82, -1.82), .045, .05)
        add_cylinder(hitch, (side * .28, .57, -1.39), (side * .28, .88, -1.85), .028, .020, 14)
        add_cylinder(hitch, (side * .47, .47, -1.89), (side * .47, .47, -1.96), .028, segments=12)
    add_beam(hitch, (0, .86, -1.38), (0, .62, -1.92), .065, .06)
    pto = M.mesh("PTO_Shaft", "steel")
    add_cylinder(pto, (0, .59, -1.60), (0, .59, -1.86), .073, .061, 20)
    pto_tip = M.mesh("PTO_Splines", "steel_light")
    add_cylinder(pto_tip, (0, .59, -1.84), (0, .59, -1.93), .042, segments=20)
    for i in range(8):
        ang = 2 * math.pi * i / 8
        y = .59 + .067 * math.cos(ang)
        x = .067 * math.sin(ang)
        add_beam(pto_tip, (x, y, -1.83), (x, y, -1.92), .010, .010)
    drawbar = M.mesh("Drawbar", "steel_dark")
    add_beam(drawbar, (0, .43, -1.50), (0, .38, -2.02), .11, .09)
    add_box(drawbar, (0, .37, -2.01), (.22, .12, .14))
    add_cylinder(drawbar, (0, .30, -2.02), (0, .43, -2.02), .035, segments=14)

    # Wheels are independent pivot nodes for easy animation/steering in an engine.
    wheels = [
        ("RL", (-.88, .80, -1.12), .745, .48, True),
        ("RR", ( .88, .80, -1.12), .745, .48, True),
        ("FL", (-.73, .550, .92), .515, .32, False),
        ("FR", ( .73, .550, .92), .515, .32, False),
    ]
    for key, center, radius, width, rear in wheels:
        add_wheel(M, key, center, radius, width, rear)

    # Rear wheel-arch sheet metal: crown and skirts are closed thin shells, not open paper faces.
    fender = M.mesh("Rear_Fender_Crowns", "paint_blue")
    skirt = M.mesh("Rear_Fender_Skirts", "paint_blue_hi")
    edge = M.mesh("Fender_Edge_Trim", "steel_dark")
    for side in (-1, 1):
        cx, cy, cz = side * .88, .80, -1.12
        R = .745
        start, end = math.radians(-112), math.radians(112)
        steps = 36
        x0, x1 = cx - .34, cx + .34
        r_outer, r_inner = R + .085, R + .057
        def arc_point(x, r, a):
            return (x, cy + r * math.cos(a), cz + r * math.sin(a))
        # Closed crown shell over the tire, with a 28 mm sheet thickness.
        for i in range(steps):
            a0 = start + (end - start) * i / steps
            a1 = start + (end - start) * (i + 1) / steps
            mid = (a0 + a1) * .5
            radial = (0, math.cos(mid), math.sin(mid))
            tangent = (0, -math.sin(mid), math.cos(mid))
            # Outer and inner skins.
            add_surface_quad(fender, (arc_point(x0, r_outer, a0), arc_point(x1, r_outer, a0),
                                      arc_point(x1, r_outer, a1), arc_point(x0, r_outer, a1)), radial)
            add_surface_quad(fender, (arc_point(x0, r_inner, a1), arc_point(x1, r_inner, a1),
                                      arc_point(x1, r_inner, a0), arc_point(x0, r_inner, a0)), tuple(-v for v in radial))
            # Left/right return flanges close the thickness along the crown edges.
            add_surface_quad(fender, (arc_point(x0, r_outer, a0), arc_point(x0, r_outer, a1),
                                      arc_point(x0, r_inner, a1), arc_point(x0, r_inner, a0)), (-1, 0, 0))
            add_surface_quad(fender, (arc_point(x1, r_outer, a1), arc_point(x1, r_outer, a0),
                                      arc_point(x1, r_inner, a0), arc_point(x1, r_inner, a1)), (1, 0, 0))
            # The two open ends of the arch are capped once per segment.
            if i == 0:
                add_surface_quad(fender, (arc_point(x0, r_outer, a0), arc_point(x1, r_outer, a0),
                                          arc_point(x1, r_inner, a0), arc_point(x0, r_inner, a0)), tuple(-v for v in tangent))
            if i == steps - 1:
                add_surface_quad(fender, (arc_point(x0, r_inner, a1), arc_point(x1, r_inner, a1),
                                          arc_point(x1, r_outer, a1), arc_point(x0, r_outer, a1)), tangent)

        # Outer side skirts are closed curved sheets, inset from their visible face.
        for sx in (-1, 1):
            x_outer = cx + sx * .35
            x_inner = x_outer - sx * .026
            skirt_r0, skirt_r1 = R + .02, R + .13
            for i in range(steps):
                a0 = start + (end - start) * i / steps
                a1 = start + (end - start) * (i + 1) / steps
                mid = (a0 + a1) * .5
                radial = (0, math.cos(mid), math.sin(mid))
                tangent = (0, -math.sin(mid), math.cos(mid))
                # Visible outside and hidden inside skin.
                add_surface_quad(skirt, (arc_point(x_outer, skirt_r0, a0), arc_point(x_outer, skirt_r1, a0),
                                          arc_point(x_outer, skirt_r1, a1), arc_point(x_outer, skirt_r0, a1)), (sx, 0, 0))
                add_surface_quad(skirt, (arc_point(x_inner, skirt_r0, a1), arc_point(x_inner, skirt_r1, a1),
                                          arc_point(x_inner, skirt_r1, a0), arc_point(x_inner, skirt_r0, a0)), (-sx, 0, 0))
                # Curved upper/lower returns and end caps close the sheet thickness.
                add_surface_quad(skirt, (arc_point(x_outer, skirt_r1, a0), arc_point(x_inner, skirt_r1, a0),
                                          arc_point(x_inner, skirt_r1, a1), arc_point(x_outer, skirt_r1, a1)), radial)
                add_surface_quad(skirt, (arc_point(x_outer, skirt_r0, a1), arc_point(x_inner, skirt_r0, a1),
                                          arc_point(x_inner, skirt_r0, a0), arc_point(x_outer, skirt_r0, a0)), tuple(-v for v in radial))
                if i == 0:
                    add_surface_quad(skirt, (arc_point(x_outer, skirt_r0, a0), arc_point(x_inner, skirt_r0, a0),
                                              arc_point(x_inner, skirt_r1, a0), arc_point(x_outer, skirt_r1, a0)), tuple(-v for v in tangent))
                if i == steps - 1:
                    add_surface_quad(skirt, (arc_point(x_outer, skirt_r1, a1), arc_point(x_inner, skirt_r1, a1),
                                              arc_point(x_inner, skirt_r0, a1), arc_point(x_outer, skirt_r0, a1)), tangent)
            # Slim continuous metal bead follows the exposed outer edge with only two end caps.
            add_arch_tube(edge, x_outer + sx * .012, cy, cz, R + .13, .012, start, end, steps=steps, sides=8)

    # Fender reflectors and small marker lamps.
    fender_lamps = M.mesh("Fender_Marker_Lamps", "red_lens")
    fender_amber = M.mesh("Fender_Amber_Reflectors", "amber")
    for side in (-1, 1):
        add_box(fender_lamps, (side * 1.255, 1.23, -1.61), (.028, .11, .16))
        add_box(fender_amber, (side * 1.255, 1.28, -.60), (.024, .075, .11))

    # Small hydraulic lines and service fittings visible below the cab.
    hydraulic = M.mesh("Hydraulic_Lines", "steel_dark")
    for side in (-1, 1):
        add_cylinder(hydraulic, (side * .42, .87, -.93), (side * .44, .82, -1.36), .014, .010, 10)
        add_cylinder(hydraulic, (side * .44, .82, -1.36), (side * .33, .62, -1.59), .012, .009, 10)
        add_cylinder(hydraulic, (side * .43, .90, -.92), (side * .42, 1.02, -1.17), .010, segments=9)

    return M


# --------------------------------- file exporters ---------------------------------
def _material_json(name, mat):
    color = list(map(float, mat["color"]))
    alpha = float(mat.get("alpha", 1.0))
    pbr = {"baseColorFactor": color + [alpha], "metallicFactor": float(mat.get("metallic", 0.0)), "roughnessFactor": float(mat.get("roughness", .7))}
    out = {"name": name, "pbrMetallicRoughness": pbr, "doubleSided": bool(mat.get("doubleSided", False))}
    if alpha < 0.999:
        out["alphaMode"] = "BLEND"
    em = mat.get("emissive")
    if em is not None:
        out["emissiveFactor"] = list(map(float, em))
    return out


def export_glb(model: Model, path: Path):
    bin_data = bytearray()
    buffer_views, accessors, meshes, nodes = [], [], [], []
    material_names = list(dict.fromkeys(b.material for b in model.meshes if b.faces))
    material_index = {n: i for i, n in enumerate(material_names)}
    root_children = []
    wheel_nodes = {}
    for group_name, translation in model.groups.items():
        idx = len(nodes)
        nodes.append({"name": group_name, "translation": list(map(float, translation)), "children": []})
        wheel_nodes[group_name] = idx
        root_children.append(idx)

    for b in model.meshes:
        if not b.faces:
            continue
        P, N, F = b.arrays()
        if len(P) == 0:
            continue
        while len(bin_data) % 4:
            bin_data.append(0)
        p_off = len(bin_data)
        p_bytes = P.astype("<f4", copy=False).tobytes()
        bin_data.extend(p_bytes)
        p_view = len(buffer_views)
        buffer_views.append({"buffer": 0, "byteOffset": p_off, "byteLength": len(p_bytes), "target": 34962})
        p_min = P.min(axis=0).astype(float).tolist()
        p_max = P.max(axis=0).astype(float).tolist()
        p_acc = len(accessors)
        accessors.append({"bufferView": p_view, "componentType": 5126, "count": int(len(P)), "type": "VEC3", "min": p_min, "max": p_max})

        while len(bin_data) % 4:
            bin_data.append(0)
        n_off = len(bin_data)
        n_bytes = N.astype("<f4", copy=False).tobytes()
        bin_data.extend(n_bytes)
        n_view = len(buffer_views)
        buffer_views.append({"buffer": 0, "byteOffset": n_off, "byteLength": len(n_bytes), "target": 34962})
        n_acc = len(accessors)
        accessors.append({"bufferView": n_view, "componentType": 5126, "count": int(len(N)), "type": "VEC3"})

        while len(bin_data) % 4:
            bin_data.append(0)
        i_off = len(bin_data)
        i_bytes = F.astype("<u4", copy=False).tobytes()
        bin_data.extend(i_bytes)
        i_view = len(buffer_views)
        buffer_views.append({"buffer": 0, "byteOffset": i_off, "byteLength": len(i_bytes), "target": 34963})
        i_acc = len(accessors)
        accessors.append({"bufferView": i_view, "componentType": 5125, "count": int(F.size), "type": "SCALAR", "min": [int(F.min())], "max": [int(F.max())]})

        meshes.append({"name": b.name, "primitives": [{"attributes": {"POSITION": p_acc, "NORMAL": n_acc}, "indices": i_acc, "material": material_index[b.material], "mode": 4}]})
        node = {"name": b.name, "mesh": len(meshes) - 1}
        if b.parent:
            parent_idx = wheel_nodes[b.parent]
            node_idx = len(nodes)
            nodes.append(node)
            nodes[parent_idx]["children"].append(node_idx)
        else:
            node_idx = len(nodes)
            nodes.append(node)
            root_children.append(node_idx)

    root_index = len(nodes)
    nodes.append({"name": "T-85 4x4 Utility Tractor", "children": root_children})
    doc = {
        "asset": {"version": "2.0", "generator": "Arena Tractor Asset Builder", "copyright": "Original procedural model; no third-party tractor assets.", "extras": {"units": "meters", "upAxis": "Y", "forwardAxis": "+Z", "triangles": int(sum(len(b.faces) for b in model.meshes))}},
        "scene": 0,
        "scenes": [{"name": "Tractor", "nodes": [root_index]}],
        "nodes": nodes,
        "meshes": meshes,
        "materials": [_material_json(n, MATERIALS[n]) for n in material_names],
        "accessors": accessors,
        "bufferViews": buffer_views,
        "buffers": [{"byteLength": len(bin_data)}],
    }
    js = json.dumps(doc, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
    while len(js) % 4:
        js += b" "
    while len(bin_data) % 4:
        bin_data.append(0)
    total = 12 + 8 + len(js) + 8 + len(bin_data)
    glb = struct.pack("<4sII", b"glTF", 2, total)
    glb += struct.pack("<I4s", len(js), b"JSON") + js
    glb += struct.pack("<I4s", len(bin_data), b"BIN\x00") + bin_data
    path.write_bytes(glb)


def _linear_to_srgb(c):
    c = np.asarray(c, dtype=np.float64)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.maximum(c, 0) ** (1 / 2.4) - 0.055)


def export_obj(model: Model, obj_path: Path):
    mtl_path = obj_path.with_suffix(".mtl")
    with mtl_path.open("w", encoding="utf-8") as f:
        f.write("# Original procedural tractor model; PBR materials approximated for Wavefront OBJ.\n")
        for name, m in MATERIALS.items():
            rgb = np.clip(_linear_to_srgb(m["color"]), 0, 1)
            f0 = 0.04 * (1 - float(m.get("metallic", 0))) + rgb * float(m.get("metallic", 0))
            rough = float(m.get("roughness", .7))
            ns = max(8, min(1000, int(2.0 / max(rough * rough, .02))))
            f.write(f"\nnewmtl {name}\nKa {rgb[0]*.16:.5f} {rgb[1]*.16:.5f} {rgb[2]*.16:.5f}\n")
            f.write(f"Kd {rgb[0]:.5f} {rgb[1]:.5f} {rgb[2]:.5f}\nKs {f0[0]:.5f} {f0[1]:.5f} {f0[2]:.5f}\nNs {ns}\n")
            if "alpha" in m:
                f.write(f"d {float(m['alpha']):.5f}\n")
    with obj_path.open("w", encoding="utf-8") as f:
        f.write("# T-85 4x4 Utility Tractor; units are meters; +Y up, +Z forward.\n")
        f.write(f"mtllib {mtl_path.name}\n")
        vertex_base = 1
        for b in model.meshes:
            if not b.faces:
                continue
            P, N, F = b.arrays()
            if b.parent:
                P = P.astype(np.float64) + model.groups[b.parent][None, :]
            f.write(f"\no {b.name}\nusemtl {b.material}\n")
            for p in P:
                f.write(f"v {p[0]:.6f} {p[1]:.6f} {p[2]:.6f}\n")
            for n in N:
                f.write(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}\n")
            for tri in F:
                a, bidx, c = (int(x) + vertex_base for x in tri)
                f.write(f"f {a}//{a} {bidx}//{bidx} {c}//{c}\n")
            vertex_base += len(P)


def write_stats(model: Model, path: Path):
    allv = []
    tris = 0
    for b in model.meshes:
        if b.vertices:
            allv.append(model.world_vertices(b))
            tris += len(b.faces)
    P = np.vstack(allv)
    mn, mx = P.min(axis=0), P.max(axis=0)
    stats = {
        "asset": "T-85 4x4 Utility Tractor",
        "format": "glTF 2.0 binary (.glb), Wavefront OBJ + MTL",
        "units": "meters",
        "axes": {"up": "+Y", "forward": "+Z", "left_right": "+X/-X"},
        "dimensions_m": {"length": round(float(mx[2] - mn[2]), 3), "width": round(float(mx[0] - mn[0]), 3), "height": round(float(mx[1] - mn[1]), 3)},
        "bounds_min": [round(float(x), 4) for x in mn],
        "bounds_max": [round(float(x), 4) for x in mx],
        "triangle_count": tris,
        "mesh_count": sum(bool(b.faces) for b in model.meshes),
        "separate_pivot_nodes": ["Wheel_RL", "Wheel_RR", "Wheel_FL", "Wheel_FR"],
        "integration": "Standalone deliverable only; not copied into ShopSim/assets and not referenced by game code.",
    }
    path.write_text(json.dumps(stats, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    model = build_tractor()
    export_glb(model, OUT / "tractor_t85.glb")
    export_obj(model, OUT / "tractor_t85.obj")
    write_stats(model, OUT / "tractor_stats.json")
    print(f"Wrote {OUT / 'tractor_t85.glb'}")
    print(f"Meshes: {sum(bool(b.faces) for b in model.meshes)}, triangles: {sum(len(b.faces) for b in model.meshes)}")


if __name__ == "__main__":
    main()
