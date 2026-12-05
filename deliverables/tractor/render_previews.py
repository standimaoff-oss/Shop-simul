#!/usr/bin/env python3
"""Render standalone views of the generated GLB geometry with a small CPU rasterizer.
The previews are rendered from the same meshes and materials used by build_tractor.py.
Dependencies: numpy, Pillow.
"""
from __future__ import annotations
import math
import sys
from pathlib import Path
import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parent
ROOT = OUT.parents[1]
sys.path.insert(0, str(ROOT / "ShopSim" / "tools"))
from build_tractor import MATERIALS, MeshBuilder
from glbmini import load as load_glb


def unit(v):
    v = np.asarray(v, dtype=np.float64)
    return v / max(float(np.linalg.norm(v)), 1e-12)


def srgb_to_linear(c):
    c = np.asarray(c, dtype=np.float64)
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)


def linear_to_srgb(c):
    c = np.maximum(np.asarray(c, dtype=np.float64), 0.0)
    return np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)


def camera_basis(position, target, world_up=(0, 1, 0)):
    p = np.asarray(position, dtype=np.float64)
    t = np.asarray(target, dtype=np.float64)
    forward = unit(t - p)
    right = unit(np.cross(forward, np.asarray(world_up, dtype=np.float64)))
    up = unit(np.cross(right, forward))
    return p, right, up, forward


def build_render_meshes(glb_path: Path):
    # Load back the exported GLB so the preview audits the exact deliverable, not an in-memory source scene.
    doc, parts = load_glb(str(glb_path))
    materials = {}
    for material in doc.get("materials", []):
        pbr = material.get("pbrMetallicRoughness", {})
        factor = pbr.get("baseColorFactor", [.8, .8, .8, 1.0])
        m = {
            "color": np.asarray(factor[:3], dtype=np.float32),
            "alpha": float(factor[3]),
            "metallic": float(pbr.get("metallicFactor", 0.0)),
            "roughness": float(pbr.get("roughnessFactor", .7)),
            "doubleSided": bool(material.get("doubleSided", False)),
        }
        if "emissiveFactor" in material:
            m["emissive"] = np.asarray(material["emissiveFactor"], dtype=np.float32)
        materials[material["name"]] = m
    meshes = []
    material_names = [m["name"] for m in doc.get("materials", [])]
    for name, P, N, U, I, mat_index in parts:
        mat_name = material_names[mat_index] if mat_index >= 0 else ""
        meshes.append({"name": name, "p": np.asarray(P, dtype=np.float32), "n": np.asarray(N, dtype=np.float32),
                       "f": np.asarray(I, dtype=np.int32).reshape(-1, 3), "mat": mat_name})
    # Render-only studio floor; intentionally not part of the exported tractor asset.
    floor = MeshBuilder("Studio_Floor", "floor")
    floor.add_polygon([(-250, 0, -250), (-250, 0, 250), (250, 0, 250), (250, 0, -250)], expected=(0, 1, 0))
    P, N, F = floor.arrays()
    meshes.append({"name": "Studio_Floor", "p": P, "n": N, "f": F.astype(np.int32), "mat": "floor"})
    materials["floor"] = MATERIALS["floor"]
    return meshes, materials


def project_camera(P, camera, width, height):
    pos, right, up, forward = camera["pos"], camera["right"], camera["up"], camera["forward"]
    rel = P.astype(np.float64) - pos[None, :]
    xx = rel @ right
    yy = rel @ up
    zz = rel @ forward
    if camera["ortho"]:
        px_per_m = height / camera["ortho_height"]
        sx = width * .5 + xx * px_per_m
        sy = height * .5 - yy * px_per_m
    else:
        f = width / (2 * math.tan(math.radians(camera["fov"] * .5)))
        safez = np.maximum(zz, .05)
        sx = width * .5 + xx * f / safez
        sy = height * .5 - yy * f / safez
    return np.stack((sx, sy, zz), axis=-1)


def barycentric_grid(x0, x1, y0, y1, p2, den):
    xs = np.arange(x0, x1 + 1, dtype=np.float32) + .5
    ys = np.arange(y0, y1 + 1, dtype=np.float32) + .5
    X, Y = np.meshgrid(xs, ys)
    (ax, ay), (bx, by), (cx, cy) = p2
    w0 = ((by - cy) * (X - cx) + (cx - bx) * (Y - cy)) / den
    w1 = ((cy - ay) * (X - cx) + (ax - cx) * (Y - cy)) / den
    return w0, w1, 1.0 - w0 - w1


def _tri_bbox(sxy, width, height):
    x0 = max(0, int(math.floor(float(np.min(sxy[:, 0])))))
    x1 = min(width - 1, int(math.ceil(float(np.max(sxy[:, 0])))))
    y0 = max(0, int(math.floor(float(np.min(sxy[:, 1])))))
    y1 = min(height - 1, int(math.ceil(float(np.max(sxy[:, 1])))))
    return x0, x1, y0, y1


def raster_depth_triangle(depth, screen, vertices_z, perspective=False, near=.08):
    H, W = depth.shape
    if perspective and np.any(vertices_z <= near):
        return
    sxy = screen[:, :2]
    x0, x1, y0, y1 = _tri_bbox(sxy, W, H)
    if x1 < x0 or y1 < y0:
        return
    (ax, ay), (bx, by), (cx, cy) = sxy
    den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
    if abs(float(den)) < 1e-7:
        return
    # Tile large triangles so the floor never allocates a giant temporary grid.
    for ty in range(y0, y1 + 1, 96):
        yy1 = min(y1, ty + 95)
        for tx in range(x0, x1 + 1, 128):
            xx1 = min(x1, tx + 127)
            w0, w1, w2 = barycentric_grid(tx, xx1, ty, yy1, sxy, den)
            inside = (w0 >= -1e-5) & (w1 >= -1e-5) & (w2 >= -1e-5)
            if not inside.any():
                continue
            if perspective:
                invz = w0 / vertices_z[0] + w1 / vertices_z[1] + w2 / vertices_z[2]
                z = 1.0 / np.maximum(invz, 1e-10)
            else:
                z = w0 * vertices_z[0] + w1 * vertices_z[1] + w2 * vertices_z[2]
            sub = depth[ty:yy1 + 1, tx:xx1 + 1]
            m = inside & (z > near) & (z < sub)
            sub[m] = z[m]


def make_shadow_map(meshes, positions, resolution=800):
    # A directional-light orthographic view fitted tightly to the tractor; this preserves
    # crisp contact shadows without wasting map resolution on the render-only floor.
    target = np.array([0.0, 1.05, 0.0])
    to_light = unit(np.array([-0.62, 1.0, 0.82]))
    light_pos = target + to_light * 9.0
    lp, right, up, forward = camera_basis(light_pos, target)
    allp = np.vstack([m["p"] for m in meshes if m["name"] != "Studio_Floor"])
    rel = allp.astype(np.float64) - lp
    xx, yy, zz = rel @ right, rel @ up, rel @ forward
    margin = .95
    xlo, xhi = float(xx.min() - margin), float(xx.max() + margin)
    ylo, yhi = float(yy.min() - margin), float(yy.max() + margin)
    width = height = int(resolution)
    scale_x = (width - 2) / (xhi - xlo)
    scale_y = (height - 2) / (yhi - ylo)
    def project(P):
        relp = P.astype(np.float64) - lp
        x = (relp @ right - xlo) * scale_x + 1
        y = height - 1 - ((relp @ up - ylo) * scale_y + 1)
        z = relp @ forward
        return np.stack((x, y, z), axis=-1)
    depth = np.full((height, width), np.inf, dtype=np.float32)
    for m in meshes:
        screen = project(m["p"])
        for tri in m["f"]:
            idx = np.asarray(tri, dtype=np.int32)
            raster_depth_triangle(depth, screen[idx], screen[idx, 2], perspective=False, near=-1e6)
    info = {"depth": depth, "pos": lp, "right": right, "up": up, "forward": forward,
            "xlo": xlo, "ylo": ylo, "scale_x": scale_x, "scale_y": scale_y,
            "width": width, "height": height, "direction": to_light}
    return info


def sample_shadow(shadow, world):
    rel = world.astype(np.float64) - shadow["pos"][None, :]
    xx = rel @ shadow["right"]
    yy = rel @ shadow["up"]
    zz = rel @ shadow["forward"]
    ix = np.rint((xx - shadow["xlo"]) * shadow["scale_x"] + 1).astype(np.int32)
    iy = np.rint(shadow["height"] - 1 - ((yy - shadow["ylo"]) * shadow["scale_y"] + 1)).astype(np.int32)
    valid = (ix >= 2) & (ix < shadow["width"] - 2) & (iy >= 2) & (iy < shadow["height"] - 2)
    vis = np.ones(len(ix), dtype=np.float32)
    if not valid.any():
        return vis
    sample_ix, sample_iy, sample_z = ix[valid], iy[valid], zz[valid]
    acc = np.zeros(len(sample_ix), dtype=np.float32)
    depth = shadow["depth"]
    bias = .022
    offsets = (-2, -1, 0, 1, 2)
    for dy in offsets:
        for dx in offsets:
            zbuf = depth[sample_iy + dy, sample_ix + dx]
            acc += (sample_z <= zbuf + bias).astype(np.float32)
    vis[valid] = .54 + .46 * (acc / 25.0)
    return vis


def _shade(base, normal, world, view_pos, mat, shadow):
    N = normal / np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-9)
    V = view_pos[None, :] - world
    V /= np.maximum(np.linalg.norm(V, axis=1, keepdims=True), 1e-9)
    if mat.get("doubleSided", False):
        flip = np.sum(N * V, axis=1) < 0
        N[flip] *= -1
    L = shadow["direction"][None, :]
    ndl = np.maximum(np.sum(N * L, axis=1), 0.0)
    fill_dir = unit(np.array([.55, .46, -.54]))
    nd_fill = np.maximum(N @ fill_dir, 0.0)
    vis = sample_shadow(shadow, world)
    # Broad skylight plus warm key and cool fill; directional occlusion only darkens direct light.
    diffuse = .23 + .86 * ndl * vis + .25 * nd_fill
    key_rgb = np.array([1.00, .94, .84], dtype=np.float32)
    fill_rgb = np.array([.70, .82, 1.00], dtype=np.float32)
    result = base[None, :] * (.23 + .86 * ndl[:, None] * vis[:, None] * key_rgb[None, :] + .25 * nd_fill[:, None] * fill_rgb[None, :])
    # A restrained Blinn-Phong approximation keeps enamel, rims and glass from looking flat.
    H = L + V
    H /= np.maximum(np.linalg.norm(H, axis=1, keepdims=True), 1e-9)
    ndh = np.maximum(np.sum(N * H, axis=1), 0.0)
    rough = float(mat.get("roughness", .7))
    metal = float(mat.get("metallic", 0.0))
    power = max(5.0, min(320.0, 2.0 / max(rough ** 2, .006) - 2.0))
    f0 = .04 * (1.0 - metal) + base * metal
    spec = (ndh ** power)[:, None] * f0[None, :] * (0.24 + .42 * (1.0 - rough)) * vis[:, None]
    result += spec
    if "emissive" in mat:
        result += np.asarray(mat["emissive"], dtype=np.float32)[None, :] * .55
    return result


def raster_color_triangle(color, depth, screen, world_p, world_n, material, camera, shadow, alpha_pass=False):
    H, W, _ = color.shape
    zvals = screen[:, 2]
    if not camera["ortho"] and np.any(zvals <= .08):
        return
    sxy = screen[:, :2]
    x0, x1, y0, y1 = _tri_bbox(sxy, W, H)
    if x1 < x0 or y1 < y0:
        return
    (ax, ay), (bx, by), (cx, cy) = sxy
    den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
    if abs(float(den)) < 1e-7:
        return
    base = np.asarray(material["color"], dtype=np.float32)
    alpha = float(material.get("alpha", 1.0))
    for ty in range(y0, y1 + 1, 96):
        yy1 = min(y1, ty + 95)
        for tx in range(x0, x1 + 1, 128):
            xx1 = min(x1, tx + 127)
            w0, w1, w2 = barycentric_grid(tx, xx1, ty, yy1, sxy, den)
            inside = (w0 >= -1e-5) & (w1 >= -1e-5) & (w2 >= -1e-5)
            if not inside.any():
                continue
            if camera["ortho"]:
                q0, q1, q2 = w0, w1, w2
                z = w0 * zvals[0] + w1 * zvals[1] + w2 * zvals[2]
            else:
                invz = w0 / zvals[0] + w1 / zvals[1] + w2 / zvals[2]
                z = 1.0 / np.maximum(invz, 1e-10)
                q0 = (w0 / zvals[0]) * z
                q1 = (w1 / zvals[1]) * z
                q2 = (w2 / zvals[2]) * z
            dsub = depth[ty:yy1 + 1, tx:xx1 + 1]
            if alpha_pass:
                mask = inside & (z > .08) & (z < dsub + .002)
            else:
                mask = inside & (z > .08) & (z < dsub)
            if not mask.any():
                continue
            qs = [q0[mask], q1[mask], q2[mask]]
            world = qs[0][:, None] * world_p[0][None, :] + qs[1][:, None] * world_p[1][None, :] + qs[2][:, None] * world_p[2][None, :]
            normal = qs[0][:, None] * world_n[0][None, :] + qs[1][:, None] * world_n[1][None, :] + qs[2][:, None] * world_n[2][None, :]
            shaded = _shade(base, normal, world, camera["pos"], material, shadow)
            dst = color[ty:yy1 + 1, tx:xx1 + 1]
            sub = dst[mask]
            if alpha_pass:
                dst[mask] = shaded * alpha + sub * (1.0 - alpha)
            else:
                dst[mask] = shaded
                dsub[mask] = z[mask]


def render_view(meshes, materials, shadow, camera_spec, output, size, background_top=(.70, .77, .81), background_bottom=(.86, .88, .88), supersample=1.25, include_floor=True):
    out_width, out_height = size
    width, height = int(round(out_width * supersample)), int(round(out_height * supersample))
    camera = dict(camera_spec)
    camera["pos"], camera["right"], camera["up"], camera["forward"] = camera_basis(camera["position"], camera["target"], camera.get("world_up", (0, 1, 0)))
    camera["ortho"] = bool(camera.get("ortho", False))
    if not include_floor:
        meshes = [m for m in meshes if m["name"] != "Studio_Floor"]
    color = np.zeros((height, width, 3), dtype=np.float32)
    top = srgb_to_linear(background_top)
    bottom = srgb_to_linear(background_bottom)
    for y in range(height):
        t = y / max(height - 1, 1)
        color[y, :, :] = top * (1 - t) + bottom * t
    depth = np.full((height, width), np.inf, dtype=np.float32)

    projected = []
    for m in meshes:
        screen = project_camera(m["p"], camera, width, height)
        projected.append((m, screen))

    # Opaque meshes first; the studio floor is just another opaque mesh and writes depth.
    opaque = [(m, s) for m, s in projected if float(materials[m["mat"]].get("alpha", 1.0)) >= .999]
    transparent = [(m, s) for m, s in projected if float(materials[m["mat"]].get("alpha", 1.0)) < .999]
    for m, screen in opaque:
        mat = materials[m["mat"]]
        for tri in m["f"]:
            idx = np.asarray(tri, dtype=np.int32)
            if not mat.get("doubleSided", False):
                pts = m["p"][idx].astype(np.float64)
                face_n = np.cross(pts[1] - pts[0], pts[2] - pts[0])
                if np.dot(face_n, camera["pos"] - pts.mean(axis=0)) <= 0:
                    continue
            raster_color_triangle(color, depth, screen[idx], m["p"][idx], m["n"][idx], mat, camera, shadow, False)

    # Transparent glass is sorted by triangle-center depth, back to front.
    trans_tris = []
    for m, screen in transparent:
        for tri in m["f"]:
            idx = np.asarray(tri, dtype=np.int32)
            zmean = float(np.mean(screen[idx, 2]))
            trans_tris.append((zmean, m, screen, idx))
    trans_tris.sort(key=lambda item: item[0], reverse=True)
    for _, m, screen, idx in trans_tris:
        mat = materials[m["mat"]]
        raster_color_triangle(color, depth, screen[idx], m["p"][idx], m["n"][idx], mat, camera, shadow, True)

    # Gentle studio tone map and sRGB transfer. The physical mesh remains untouched.
    mapped = (color * (2.51 * color + .03)) / (color * (2.43 * color + .59) + .14)
    srgb = np.clip(linear_to_srgb(np.clip(mapped, 0, 1)), 0, 1)
    image = Image.fromarray(np.uint8(np.clip(srgb * 255 + .5, 0, 255)), mode="RGB")
    if (width, height) != (out_width, out_height):
        image = image.resize((out_width, out_height), Image.Resampling.LANCZOS)
    image.save(output, quality=95)
    print(f"Rendered {output.name}: {out_width}x{out_height} (supersampled x{supersample:.2f})")


def main():
    glb_path = OUT / "tractor_t85.glb"
    if not glb_path.is_file():
        raise FileNotFoundError(f"Build the model first: {glb_path}")
    meshes, materials = build_render_meshes(glb_path)
    # One shared directional shadow map for all orthographic/perspective views.
    shadow = make_shadow_map(meshes, None, resolution=1200)
    views = [
        ("tractor_render_hero.png", (1440, 1000), {
            "position": (-5.35, 3.75, 5.95), "target": (0, 1.28, .05), "fov": 39, "ortho": False}, True),
        ("tractor_render_side.png", (1440, 1000), {
            "position": (-8.0, 2.55, .0), "target": (0, 1.38, .0), "ortho": True, "ortho_height": 3.65}, True),
        ("tractor_render_right.png", (1440, 1000), {
            "position": (8.0, 2.55, .0), "target": (0, 1.38, .0), "ortho": True, "ortho_height": 3.65}, True),
        ("tractor_render_front.png", (1120, 1120), {
            "position": (0, 2.65, 8.0), "target": (0, 1.36, .02), "ortho": True, "ortho_height": 3.25}, True),
        ("tractor_render_rear.png", (1120, 1120), {
            "position": (0, 2.65, -8.0), "target": (0, 1.36, -.02), "ortho": True, "ortho_height": 3.25}, True),
        ("tractor_render_top.png", (1120, 1120), {
            "position": (0, 8.0, 0), "target": (0, .95, 0), "world_up": (0, 0, 1), "ortho": True, "ortho_height": 5.05}, True),
        ("tractor_render_bottom.png", (1120, 1120), {
            "position": (0, -8.0, 0), "target": (0, .85, 0), "world_up": (0, 0, 1), "ortho": True, "ortho_height": 5.05}, False),
    ]
    for name, size, camera, include_floor in views:
        render_view(meshes, materials, shadow, camera, OUT / name, size, include_floor=include_floor)


if __name__ == "__main__":
    main()
