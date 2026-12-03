# ShopSim, шаг 5.78. Чунцин, монастырь 罗汉寺: готовые 3D-модели из открытых коллекций -> лёгкие сетки для tools/cq/cq_temple.py.
#   blender -b -P tools/cq/lh_import.py -- <папка исходников> <assets/models>
# Исходники (их качает tools/cq/lh_fetch.py): Poly Haven (polyhaven.com, CC0) - мебель, вазы, фонарь, камень; Smithsonian Open Access
# (3d.si.edu, CC0) - курильница-гора «бошаньлу», каменный Будда «Cosmic Buddha».
# Каждая модель: все части склеиваются, сетка упрощается до заданного числа треугольников, низ ставится на ноль, середина - в начало
# координат; пишется tools/cq/lh_models/<имя>.npz (вершины, развёртка, треугольники по материалам) и картинка
# <assets/models>/cq_lh_<имя>[_N].jpg (уменьшенная цветовая карта). Размер в игре задаёт cq_temple.py (высота в метрах).
import bpy, sys, os, json
import numpy as np
SRC, MODELS = sys.argv[sys.argv.index("--") + 1:][:2]
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, "lh_models"); os.makedirs(OUT, exist_ok=True)
# имя: (файл, треугольников, сторона картинки)
LIST = {"table": ("chinese_console_table/chinese_console_table.gltf", 700, 256), "screen": ("chinese_screen_panels/chinese_screen_panels.gltf", 500, 512),
        "vase1": ("brass_vase_01/brass_vase_01.gltf", 320, 256), "vase3": ("brass_vase_03/brass_vase_03.gltf", 320, 256), "diya": ("brass_diya_lantern/brass_diya_lantern.gltf", 420, 256),
        "urn": ("antique_ceramic_vase_01/antique_ceramic_vase_01.gltf", 360, 256), "pot": ("planter_pot_clay/planter_pot_clay.gltf", 220, 256), "stool": ("chinese_stool/chinese_stool.gltf", 360, 256),
        "wlamp": ("wooden_lantern_01/wooden_lantern_01.gltf", 520, 256), "rock": ("namaqualand_boulder_03/namaqualand_boulder_03.gltf", 320, 256),
        "chair": ("chinese_armchair/chinese_armchair.gltf", 700, 256), "tea": ("chinese_tea_table/chinese_tea_table.gltf", 520, 256),
        "censer": ("xianglu.glb", 1500, 512), "cosmic": ("cosmic.glb", 1800, 512)}
rep = {}
for name, (rel, target, side) in LIST.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    try: bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, rel))
    except Exception as ex: rep[name] = "ошибка чтения: %s" % ex; continue
    obs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    if not obs: rep[name] = "нет сеток"; continue
    for o in bpy.context.scene.objects: o.select_set(o.type == "MESH")
    bpy.context.view_layer.objects.active = obs[0]
    if len(obs) > 1: bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    n0 = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    if n0 > target:
        m = ob.modifiers.new("d", "DECIMATE"); m.ratio = target / n0; bpy.ops.object.modifier_apply(modifier="d")
    m = ob.modifiers.new("t", "TRIANGULATE"); bpy.ops.object.modifier_apply(modifier="t")
    me = ob.data; uvl = me.uv_layers.active.data if me.uv_layers.active else None
    co = np.array([v.co[:] for v in me.vertices], dtype=np.float64)
    lo, hi = co.min(axis=0), co.max(axis=0); cx, cy = (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2
    arr = {}; texs = []
    for mi, slot in enumerate(ob.material_slots):
        P = []; U = []
        for p in me.polygons:
            if p.material_index != mi: continue
            for li in p.loop_indices:
                c = me.vertices[me.loops[li].vertex_index].co; uv = uvl[li].uv if uvl else (0.0, 0.0)
                P.append((c[0] - cx, c[2] - lo[2], -(c[1] - cy))); U.append((uv[0], 1.0 - uv[1]))        # Blender (x, y, z вверх) -> игра (x, y вверх, z на юг)
        if not P: continue
        img = None
        if slot.material and slot.material.use_nodes:
            for nd in slot.material.node_tree.nodes:
                if nd.type == "BSDF_PRINCIPLED" and nd.inputs["Base Color"].is_linked:
                    src = nd.inputs["Base Color"].links[0].from_node
                    if src.type == "TEX_IMAGE" and src.image: img = src.image
            if img is None:
                for nd in slot.material.node_tree.nodes:
                    if nd.type == "TEX_IMAGE" and nd.image and nd.image.size[0] > 0: img = nd.image; break
        k = len(texs); tname = "cq_lh_%s%s.jpg" % (name, "" if k == 0 else "_%d" % k)
        if img is not None and img.size[0] > 0:
            img.scale(side, side); img.filepath_raw = os.path.join(MODELS, tname); img.file_format = "JPEG"
            bpy.context.scene.render.image_settings.quality = 82; img.save()
        else: tname = ""
        texs.append(tname); arr["p%d" % k] = np.array(P, dtype=np.float32); arr["u%d" % k] = np.array(U, dtype=np.float32)
    arr["tex"] = np.array(texs); arr["size"] = np.array([hi[0] - lo[0], hi[2] - lo[2], hi[1] - lo[1]], dtype=np.float32)
    np.savez_compressed(os.path.join(OUT, name + ".npz"), **arr)
    rep[name] = dict(tris_src=n0, tris=sum(len(arr[k]) // 3 for k in arr if k[0] == "p"), tex=texs, size=[round(float(x), 3) for x in arr["size"]])
json.dump(rep, open(os.path.join(OUT, "report.json"), "w"), ensure_ascii=False, indent=1)
print("LH_IMPORT_OK", json.dumps(rep, ensure_ascii=False))
