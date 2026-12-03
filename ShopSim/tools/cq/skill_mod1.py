# Модуль из регламента TZ_SKILL_Blender_UV_Texturing_ArenaAI.md (раздел 4), без изменений
import json
import math
import bpy
import bmesh
import cv2
import numpy as np
from PIL import Image, ImageDraw

PALETTE_BY_SLOT = [
    (118, 126, 138), (148, 112, 84), (96, 128, 98),
    (142, 132, 96),  (124, 98, 136), (138, 92, 92),
]

def export_uv_and_edge_guides(mesh_objects, out_dir: str, res: int = 2048):
    """
    Строит синхронные UV Layout, UV Mask, Edge Guide (Ivory=Convex, Red=Concave + Cross-Corner)
    и таблицу 3D-швов напрямую из bmesh (работает в `blender -b` без OpenGL/GPU).
    """
    bg_color = (28, 28, 34)
    island_neutral = (112, 112, 118)
    ivory_convex = (255, 246, 224)   # Выступающие наружу рёбра (ловят свет и тёплый мазок)
    red_concave = (217, 43, 43)      # Внутренние складки и пазы (глубокая тень / мох / патина)

    uv_mask = np.zeros((res, res), dtype=np.uint8)
    layout_img = Image.new("RGB", (res, res), bg_color)
    guide_img = Image.new("RGB", (res, res), bg_color)
    d_layout = ImageDraw.Draw(layout_img)
    d_guide = ImageDraw.Draw(guide_img)

    line_w = max(3, int(round(res / 380)))
    cap_r = max(2, line_w // 2 + 1)
    seam_records = []

    def uv_to_px(uv):
        x = int(round(min(max(uv.x, 0.0), 1.0) * (res - 1)))
        y = int(round((1.0 - min(max(uv.y, 0.0), 1.0)) * (res - 1)))
        return (x, y)

    depsgraph = bpy.context.evaluated_depsgraph_get()

    for obj_idx, obj in enumerate(mesh_objects):
        if obj.type != "MESH":
            continue
        eval_obj = obj.evaluated_get(depsgraph)
        mesh = eval_obj.to_mesh()
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bm.transform(obj.matrix_world)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        uv_layer = bm.loops.layers.uv.verify()

        for f in bm.faces:
            pts = [uv_to_px(l[uv_layer].uv) for l in f.loops]
            if len(pts) >= 3:
                cv2.fillPoly(uv_mask, [np.array(pts, dtype=np.int32)], 255)
                slot_col = PALETTE_BY_SLOT[(obj_idx + f.material_index) % len(PALETTE_BY_SLOT)]
                d_layout.polygon(pts, fill=slot_col, outline=(215, 220, 228))
                d_guide.polygon(pts, fill=island_neutral)

        classified_edges = []
        for e in bm.edges:
            if len(e.link_faces) == 2:
                ang = e.calc_face_angle_signed()
                if abs(ang) >= math.radians(16.0):
                    classified_edges.append((e, ang))

            if len(e.link_loops) == 2:
                l0, l1 = e.link_loops[0], e.link_loops[1]
                a0, a1 = uv_to_px(l0[uv_layer].uv), uv_to_px(l0.link_loop_next[uv_layer].uv)
                b0, b1 = uv_to_px(l1.link_loop_next[uv_layer].uv), uv_to_px(l1[uv_layer].uv)
                if math.hypot(a0[0] - b0[0], a0[1] - b0[1]) > 3 or math.hypot(a1[0] - b1[0], a1[1] - b1[1]) > 3:
                    seam_records.append({"obj": obj.name, "uv_a": [a0, a1], "uv_b": [b0, b1]})

        classified_edges.sort(key=lambda item: item[1])  # Сначала вогнутые (Red), поверх — выпуклые (Ivory)

        for e, ang in classified_edges:
            col = ivory_convex if ang > 0 else red_concave
            sharp_scale = min(1.8, max(0.75, abs(ang) / math.radians(45.0)))
            w = max(2, int(round(line_w * sharp_scale)))
            r = max(2, int(round(cap_r * sharp_scale)))
            for l in e.link_loops:
                p1 = uv_to_px(l[uv_layer].uv)
                p2 = uv_to_px(l.link_loop_next[uv_layer].uv)
                d_guide.line([p1, p2], fill=col, width=w)
                d_guide.ellipse([p1[0] - r, p1[1] - r, p1[0] + r, p1[1] + r], fill=col)
                d_guide.ellipse([p2[0] - r, p2[1] - r, p2[0] + r, p2[1] + r], fill=col)

        bm.free()
        eval_obj.to_mesh_clear()

    layout_img.save(f"{out_dir}/uv_layout.png")
    Image.fromarray(uv_mask).save(f"{out_dir}/uv_mask.png")
    guide_img.save(f"{out_dir}/edge_guide.png")
    with open(f"{out_dir}/seam_pairs.json", "w", encoding="utf-8") as fp:
        json.dump(seam_records, fp)
