# Модуль из регламента TZ_SKILL_Blender_UV_Texturing_ArenaAI.md (раздел 4), без изменений
import gc
import heapq
import math
import bpy
import bmesh
import cv2
import numpy as np
from PIL import Image
from mathutils import Vector

def build_stone_and_plank_relief_field(
    base_color_path: str,
    height_path: str,
    uv_mask_path: str,
    work_res: int = 1024,
) -> np.ndarray:
    """
    Строит полосовое поле деликатного 3D-рельефа [-0.15, +1.0] в разрешении 1024x1024 (экономия >550 МБ ОЗУ):
    - выделяет округлые купола камней/плах (distanceTransform от тёмных швов раствора/пазов);
    - автоматически обнуляет смещение на гладких зонах (штукатурка, ровная доска) через маску локальной активности;
    - смещает рельеф преимущественно наружу [-0.15, +1.0], исключая щели под накладными деталями.
    """
    col_s = np.array(Image.open(base_color_path).convert("RGB").resize((work_res, work_res), Image.Resampling.BILINEAR))
    h_s = np.array(Image.open(height_path).convert("L").resize((work_res, work_res), Image.Resampling.BILINEAR))
    m_s = np.array(Image.open(uv_mask_path).convert("L").resize((work_res, work_res), Image.Resampling.NEAREST))

    h = h_s.astype(np.float32) / 255.0
    lum = cv2.cvtColor(col_s, cv2.COLOR_RGB2GRAY).astype(np.float32) / 255.0
    del col_s, h_s

    # 1. Отсечение микрошума (он остаётся в Normal Map) + полосовая составляющая Height Map
    h_sm = cv2.GaussianBlur(h, (0, 0), sigmaX=1.8)
    h_band = h_sm - cv2.GaussianBlur(h_sm, (0, 0), sigmaX=28.0)

    # 2. Маска локальной фактурной активности (высокая на камнях/кладке, ~0 на гладкой штукатурке)
    lum_sm = cv2.GaussianBlur(lum, (0, 0), sigmaX=1.5)
    local_mean = cv2.GaussianBlur(lum_sm, (0, 0), sigmaX=11.0)
    local_std = np.sqrt(cv2.GaussianBlur((lum_sm - local_mean) ** 2, (0, 0), sigmaX=10.0))
    activity = np.clip((local_std - 0.022) / 0.060, 0.0, 1.0)

    # 3. Реконструкция округлых подушек камней/плах от тёмных швов раствора
    crevice = np.clip(local_mean - lum_sm, 0.0, 0.35)
    seam_bin = (crevice > 0.034).astype(np.uint8)
    dome = cv2.distanceTransform(1 - seam_bin, cv2.DIST_L2, 5)
    dome = cv2.GaussianBlur(np.clip(dome / 5.8, 0.0, 1.0), (0, 0), sigmaX=1.5)

    pillow = (0.75 * dome + 0.45 * h_band - np.clip(crevice * 2.8, 0.0, 0.40)) * activity
    valid = pillow[m_s > 127]
    p98 = max(float(np.percentile(np.abs(valid), 98)) if valid.size else 0.25, 0.05)
    relief_field = np.clip(pillow / p98, -0.15, 1.0).astype(np.float32)
    gc.collect()
    return relief_field


def apply_subtle_texture_mesh_relief(
    obj,
    relief_field: np.ndarray,
    asset_bbox_diag: float = None,
    amplitude_ratio: float = 0.0022,
    grid_divisions: int = 210,
    sharp_pin_deg: float = 24.0,
    flat_decimate_ratio: float = 0.22,
):
    """
    Применяет деликатное физическое 3D-выдавливание текстуры к целевому меш-объекту (например, каменной кладке):
    1. Режет геометрию изотропной ортогональной сеткой bisect_plane (без веерных треугольников-иголок).
    2. Жёстко фиксирует углы (>= sharp_pin_deg), границы и UV-швы (w_pin = 0 -> smoothstep Дейкстры).
    3. Мягко смещает вершины по сшитым нормалям на amplitude_meters = asset_bbox_diag * amplitude_ratio.
    4. Упрощает ТОЛЬКО плоские участки (штукатурку) через Decimate + depsgraph с защитой UV и швов.
    """
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.transform(obj.matrix_world)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)

    xs = [v.co.x for v in bm.verts]
    ys = [v.co.y for v in bm.verts]
    zs = [v.co.z for v in bm.verts]
    if not xs:
        bm.free()
        return {"status": "empty"}

    if asset_bbox_diag is None:
        asset_bbox_diag = math.sqrt((max(xs) - min(xs)) ** 2 + (max(ys) - min(ys)) ** 2 + (max(zs) - min(zs)) ** 2)

    amplitude_meters = max(0.0005, asset_bbox_diag * amplitude_ratio)
    grid_step = max(0.015, asset_bbox_diag / float(grid_divisions))
    pin_fade_dist = grid_step * 1.25

    # 1. Изотропная ортогональная нарезка плоскостями X / Y / Z (сохраняет 100% точную интерполяцию UV)
    for axis_idx, (mn, mx, nrm) in enumerate([
        (min(xs), max(xs), Vector((1.0, 0.0, 0.0))),
        (min(ys), max(ys), Vector((0.0, 1.0, 0.0))),
        (min(zs), max(zs), Vector((0.0, 0.0, 1.0))),
    ]):
        pos = mn + grid_step
        while pos < mx - 1e-4:
            pt = Vector((0.0, 0.0, 0.0))
            pt[axis_idx] = pos
            geom_all = list(bm.verts) + list(bm.edges) + list(bm.faces)
            bmesh.ops.bisect_plane(bm, geom=geom_all, dist=1e-5, plane_co=pt, plane_no=nrm)
            pos += grid_step

    ngons = [f for f in bm.faces if len(f.verts) > 3]
    if ngons:
        bmesh.ops.triangulate(bm, faces=ngons)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    uv_layer = bm.loops.layers.uv.verify()
    bm.verts.index_update()
    verts = list(bm.verts)

    # 2. Фиксация конструктивных углов, границ и UV-швов + расчёт плавного отступа Дейкстрой
    sharp_rad = math.radians(sharp_pin_deg)
    dist_arr = np.full(len(verts), 1e9, dtype=np.float64)
    pq = []
    for e in bm.edges:
        is_struct = (
            e.is_boundary
            or e.seam
            or len(e.link_faces) != 2
            or abs(e.calc_face_angle_signed()) >= sharp_rad
        )
        e.smooth = not is_struct
        if is_struct:
            for v in e.verts:
                if dist_arr[v.index] > 0.0:
                    dist_arr[v.index] = 0.0
                    pq.append((0.0, v.index))
    heapq.heapify(pq)

    while pq:
        d_u, u_idx = heapq.heappop(pq)
        if d_u > dist_arr[u_idx] or d_u >= pin_fade_dist:
            continue
        u = verts[u_idx]
        for e in u.link_edges:
            w = e.other_vert(u)
            nd = d_u + e.calc_length()
            if nd < dist_arr[w.index] and nd <= pin_fade_dist * 1.05:
                dist_arr[w.index] = nd
                heapq.heappush(pq, (nd, w.index))

    # 3. Билинейная выборка поля рельефа и смещение по сшитым взвешенным нормалям вершин
    H, W = relief_field.shape
    def sample_bilinear(u_coord: float, v_coord: float) -> float:
        x = min(max(u_coord, 0.0), 1.0) * (W - 1)
        y = (1.0 - min(max(v_coord, 0.0), 1.0)) * (H - 1)
        x0, y0 = int(x), int(y)
        x1, y1 = min(x0 + 1, W - 1), min(y0 + 1, H - 1)
        fx, fy = x - x0, y - y0
        return float(
            (relief_field[y0, x0] * (1.0 - fx) + relief_field[y0, x1] * fx) * (1.0 - fy)
            + (relief_field[y1, x0] * (1.0 - fx) + relief_field[y1, x1] * fx) * fy
        )

    v_normals = []
    for v in verts:
        acc = Vector((0.0, 0.0, 0.0))
        for f in v.link_faces:
            acc += f.normal * max(f.calc_area(), 1e-8)
        v_normals.append(acc.normalized() if acc.length > 1e-9 else v.normal.copy())

    flat_vert_indices = []
    max_applied = 0.0
    for idx, v in enumerate(verts):
        if not v.link_loops:
            continue
        h_val = sum(sample_bilinear(l[uv_layer].uv.x, l[uv_layer].uv.y) for l in v.link_loops) / len(v.link_loops)
        d = dist_arr[idx]
        if d > 1e-6:
            t = min(1.0, d / max(pin_fade_dist, 1e-6))
            w_pin = t * t * (3.0 - 2.0 * t)
            delta = h_val * amplitude_meters * w_pin
            v.co += v_normals[idx] * delta
            max_applied = max(max_applied, abs(delta))
        if abs(h_val) < 0.06 and d > pin_fade_dist:
            flat_vert_indices.append(idx)

    for f in bm.faces:
        f.smooth = True
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.transform(obj.matrix_world.inverted())
    tris_pre_dec = len(bm.faces)
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()

    # 4. Безопасная оптимизация ТОЛЬКО плоских участков (штукатурки) через depsgraph с защитой UV
    if flat_vert_indices and 0.05 < flat_decimate_ratio < 0.99:
        vg = obj.vertex_groups.new(name="FlatZonesOnly")
        vg.add(flat_vert_indices, 1.0, "REPLACE")
        dec = obj.modifiers.new(name="FlatZoneDecimate", type="DECIMATE")
        dec.decimate_type = "COLLAPSE"
        dec.vertex_group = vg.name
        dec.ratio = flat_decimate_ratio
        dec.delimit = {"UV", "MATERIAL", "SEAM", "SHARP"}
        deps = bpy.context.evaluated_depsgraph_get()
        old_mesh = obj.data
        obj.data = bpy.data.meshes.new_from_object(obj.evaluated_get(deps))
        obj.modifiers.clear()
        obj.vertex_groups.clear()
        bpy.data.meshes.remove(old_mesh)

    return {
        "amplitude_mm": round(amplitude_meters * 1000.0, 2),
        "max_applied_mm": round(max_applied * 1000.0, 2),
        "tris_pre_decimate": tris_pre_dec,
        "tris_final": len(obj.data.polygons),
    }
