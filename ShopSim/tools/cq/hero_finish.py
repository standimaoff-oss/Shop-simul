# ShopSim, шаг 5.68. Здания улицы 2 в Чунцине, этапы 7-9 регламента в режиме «полный стек PBR на базовой сетке»:
# общий PBR-материал (модуль 4.4), экспорт glb / blend, проверочные рендеры Cycles CPU без шумоподавления.
# Рельеф в сетку не выдавливается: фасады - стекло, металл и точные стыки (по таблице регламента - 0 %), а лёгкая сетка
# нужна игре на слабых видеокартах. Глиняный рендер показывает настоящий объём сетки: ниши витрин, столбы, рёбра, пояса.
#   blender -b --factory-startup <папка>/export/<имя>_base.blend --python tools/cq/hero_finish.py -- <имя> <папка> [samples]
import bpy, sys, os, math, json
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from skill_mod4 import build_shared_blender43_pbr_material, configure_safe_cycles_and_export
from hero_defs import HEROES
a = sys.argv[sys.argv.index("--") + 1:]; NAME, W = a[0], a[1]; SAMPLES = int(a[2]) if len(a) > 2 else 24
T = f"{W}/textures"; info = json.load(open(f"{W}/guides/islands.json", encoding="utf-8"))
objs = [o for o in bpy.data.objects if o.type == "MESH"]
def tris(o): return sum(len(p.vertices) - 2 for p in o.data.polygons)
for im in list(bpy.data.images):
    if im.users == 0: bpy.data.images.remove(im)
build_shared_blender43_pbr_material(objs, "CQ_" + HEROES[NAME]["prefix"], f"{T}/base_color.png", f"{T}/normal.png", f"{T}/roughness.png", None)
os.makedirs(f"{W}/renders", exist_ok=True)
configure_safe_cycles_and_export(f"{W}/export/cq_h_{NAME}.glb", None, samples=SAMPLES, res_x=640, res_y=800)
bb = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
H = max(v.z for v in bb); RB = max(math.hypot(v.x, v.y) for v in bb)
f = Vector((info["street_dir"][0], -info["street_dir"][1], 0.0)).normalized(); s = Vector((f.y, -f.x, 0.0))      # к улице; вправо, если смотреть с улицы
def simple_mat(name, col, rough=0.8):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = (*col, 1); b.inputs["Roughness"].default_value = rough
    return m
bpy.ops.mesh.primitive_plane_add(size=3000, location=(0, 0, 0)); gr = bpy.context.object; gr.name = "QA_Ground"; gr.data.materials.append(simple_mat("QA_Paving", (0.46, 0.45, 0.43)))
sun = bpy.data.lights.new("Sun", "SUN"); sun.energy = 2.6; sun.angle = math.radians(2.0)
so = bpy.data.objects.new("Sun", sun); bpy.context.scene.collection.objects.link(so)
phi = math.atan2(f.y, f.x)
def sun_from(deg, elev=52.0): so.rotation_euler = (math.radians(elev), 0, phi + math.radians(deg) + math.pi / 2)
sun_from(35.0)
w = bpy.data.worlds.new("World"); bpy.context.scene.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.62, 0.74, 0.95, 1); w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.9
cam = bpy.data.cameras.new("Cam"); co = bpy.data.objects.new("Cam", cam); bpy.context.scene.collection.objects.link(co); bpy.context.scene.camera = co
cam.clip_end = 5000.0
sc = bpy.context.scene; sc.view_settings.view_transform = "Filmic"
def shot(name, pos, target, lens=35, res=(640, 800)):
    co.location = Vector(pos); d = Vector(target) - Vector(pos); co.rotation_euler = d.to_track_quat("-Z", "Y").to_euler(); cam.lens = lens
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.filepath = f"{W}/renders/{name}.png"; bpy.ops.render.render(write_still=True); print("RENDERED", name, flush=True)
D = max(H * 1.22, RB * 2.6); mid = Vector((0, 0, H * 0.5))
shot("v1_front", f * D + Vector((0, 0, H * 0.42)), mid)                       # со стороны улицы
shot("v2_right", s * D + Vector((0, 0, H * 0.42)), mid)
shot("v3_back", -f * D + Vector((0, 0, H * 0.42)), mid)
shot("v4_left", -s * D + Vector((0, 0, H * 0.42)), mid)
shot("v5_top", (f + s * 0.7).normalized() * (RB * 2.4) + Vector((0, 0, H + RB * 1.3)), Vector((0, 0, H * 0.86)), lens=32)      # венчание и крыши
shot("v6_base", f * (RB * 1.25 + 26.0) + s * 14.0 + Vector((0, 0, 2.2)), Vector((0, 0, 12.0)), lens=24, res=(900, 700))        # подиум с улицы, с высоты человека
shot("hero_3q", (f + s * 0.8).normalized() * (D * 0.95) + Vector((0, 0, H * 0.3)), Vector((0, 0, H * 0.47)), lens=35, res=(720, 960))
clay = simple_mat("QA_Clay", (0.42, 0.41, 0.40), 0.95)
bpy.context.view_layer.material_override = clay
sun_from(80.0, 76.0); sun.energy = 3.0; w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.25
shot("clay_relief_check", f * (RB * 1.1 + 18.0) + s * 10.0 + Vector((0, 0, 3.0)), Vector((0, 0, 9.0)) + f * (RB * 0.5), lens=28, res=(900, 700))
bpy.context.view_layer.material_override = None
sun_from(35.0); sun.energy = 2.6; w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.9
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.file.pack_all(); bpy.ops.wm.save_as_mainfile(filepath=f"{W}/export/cq_h_{NAME}.blend", compress=True)
rep = {"name": NAME, "tris": {o.name: tris(o) for o in objs}, "tris_total": sum(tris(o) for o in objs), "height_m": round(H, 1), "relief": "не применялся (режим PBR на базовой сетке)"}
json.dump(rep, open(f"{W}/export/report.json", "w", encoding="utf-8"), ensure_ascii=False, indent=1)
print("FINISH_OK", NAME, rep["tris_total"])
