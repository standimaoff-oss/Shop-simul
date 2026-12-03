# ShopSim, шаг 5.67. Памятник «Цзефанбэй», этапы 7-9 регламента: деликатный рельеф кладки цоколя (модуль 4.3),
# общий PBR-материал и экспорт glb / blend (модуль 4.4), проверочные рендеры Cycles CPU без шумоподавления.
#   blender -b --factory-startup <папка>/export/monument_base.blend --python tools/cq/mon_finish.py -- <папка> [samples]
import bpy, sys, os, math, json, gc
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from skill_mod3 import build_stone_and_plank_relief_field, apply_subtle_texture_mesh_relief
from skill_mod4 import build_shared_blender43_pbr_material, configure_safe_cycles_and_export
a = sys.argv[sys.argv.index("--") + 1:]; W = a[0]; SAMPLES = int(a[1]) if len(a) > 1 else 24
T = f"{W}/textures"
objs = [o for o in bpy.data.objects if o.type == "MESH" and o.name.startswith("Mon_")]
def tris(o): return sum(len(p.vertices) - 2 for p in o.data.polygons)
rep = {"tris_before": {o.name: tris(o) for o in objs}}

stone = bpy.data.objects["Mon_Stone"]
bb = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]          # диагональ всего памятника (как в регламенте)
diag = (Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb))) - Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb)))).length
field = build_stone_and_plank_relief_field(f"{T}/base_color.png", f"{T}/height.png", f"{W}/guides/uv_mask.png")
RATIO = float(os.environ.get("RELIEF_RATIO", "0.0018")); GRID = int(os.environ.get("RELIEF_GRID", "70"))
r = apply_subtle_texture_mesh_relief(stone, field, asset_bbox_diag=diag, amplitude_ratio=RATIO, grid_divisions=GRID, flat_decimate_ratio=0.35)
rep["relief"] = dict(r, bbox_diag_m=round(diag, 2), amplitude_ratio=RATIO, grid_divisions=GRID, target="Mon_Stone")
del field; gc.collect()
rep["tris_after"] = {o.name: tris(o) for o in objs}
print("RELIEF", rep["relief"], rep["tris_after"])

for im in list(bpy.data.images):
    if im.users == 0: bpy.data.images.remove(im)
mat = build_shared_blender43_pbr_material(objs, "CQ_Monument", f"{T}/base_color.png", f"{T}/normal.png", f"{T}/roughness.png", None)
configure_safe_cycles_and_export(f"{W}/export/cq_monument.glb", None, samples=SAMPLES, res_x=640, res_y=800)

# ---- сцена для проверки: площадка 20 м, мостовая, солнце, небо, камера (в glb не попадают)
def simple_mat(name, col, rough=0.8):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = (*col, 1); b.inputs["Roughness"].default_value = rough
    return m
bpy.ops.mesh.primitive_cylinder_add(vertices=64, radius=10.0, depth=1.6, location=(0, 0, -0.8)); plat = bpy.context.object; plat.name = "QA_Platform"
plat.data.materials.append(simple_mat("QA_Stone", (0.42, 0.44, 0.45)))
bpy.ops.mesh.primitive_plane_add(size=400, location=(0, 0, -1.6)); gr = bpy.context.object; gr.name = "QA_Ground"; gr.data.materials.append(simple_mat("QA_Paving", (0.5, 0.48, 0.45)))
sun = bpy.data.lights.new("Sun", "SUN"); sun.energy = 2.6; sun.angle = math.radians(2.0)
so = bpy.data.objects.new("Sun", sun); bpy.context.scene.collection.objects.link(so); so.rotation_euler = (math.radians(52), 0, math.radians(-35))
w = bpy.data.worlds.new("World"); bpy.context.scene.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.62, 0.74, 0.95, 1); w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.9
cam = bpy.data.cameras.new("Cam"); co = bpy.data.objects.new("Cam", cam); bpy.context.scene.collection.objects.link(co); bpy.context.scene.camera = co
sc = bpy.context.scene; sc.view_settings.view_transform = "Filmic"
def shot(name, pos, target, lens=35, res=(640, 800)):
    co.location = Vector(pos); d = Vector(target) - Vector(pos); co.rotation_euler = d.to_track_quat("-Z", "Y").to_euler(); cam.lens = lens
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.filepath = f"{W}/renders/{name}.png"; bpy.ops.render.render(write_still=True); print("RENDERED", name, flush=True)
R = 44.0
shot("v1_front", (0, -R, 3), (0, 0, 12.2))                       # лицевая грань с надписью
shot("v2_right", (R, 0, 3), (0, 0, 12.2))
shot("v3_back", (0, R, 3), (0, 0, 12.2))
shot("v4_left", (-R * 0.707, -R * 0.707, 3), (0, 0, 12.2))       # нечётная грань с окнами - прямо на камеру
shot("v5_top", (15, -17, 34), (0, 0, 21), lens=40)               # верх: часы, площадка, фонарь, шлем
shot("v6_base", (7.5, -11, 2.2), (0, 0, 2.6), lens=30)           # цоколь вблизи: кладка, плиты, дверь
shot("hero_3q", (20, -34, 7), (0, 0, 12.0), lens=35, res=(720, 960))
# глиняный рендер под скользящим светом: виден только рельеф сетки (без карт)
clay = simple_mat("QA_Clay", (0.42, 0.41, 0.40), 0.95)
bpy.context.view_layer.material_override = clay
so.rotation_euler = (math.radians(80), 0, math.radians(-75)); sun.energy = 3.0; w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.25
shot("clay_relief_check", (4.6, -7.6, 2.2), (1.2, -2.0, 2.3), lens=32, res=(900, 700))
bpy.context.view_layer.material_override = None
so.rotation_euler = (math.radians(52), 0, math.radians(-35)); sun.energy = 2.6; w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.9
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.file.pack_all(); bpy.ops.wm.save_as_mainfile(filepath=f"{W}/export/cq_monument.blend", compress=True)
json.dump(rep, open(f"{W}/export/relief_report.json", "w"), indent=1)
print("FINISH_OK")
