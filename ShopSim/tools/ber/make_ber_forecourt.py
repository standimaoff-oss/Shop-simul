# ShopSim, шаг 5.87. Берлин, район 1: вымощенный подход к западному входу Рейхстага (Platz der Republik).
# Модель из Blender (регламент: сетка, UV, экспорт glb). Плиты гранита 2 x 3 м, швы 2 см, высота плиты 12 см,
# бордюр 15 см по обеим сторонам. Локальные оси совпадают с фреймом Рейхстага в игре: X - ось фасада (f),
# Z - ось подхода (r). В Blender: Bx = X, By = -Z, Bz = вверх; экспорт glTF даёт игровые координаты (x, y вверх, z).
#   blender -b --factory-startup --python tools/ber/make_ber_forecourt.py -- <out.glb> <z_ближний> <z_дальний>
import bpy, bmesh, sys, random
from mathutils import Vector
a = sys.argv[sys.argv.index("--") + 1:]
OUT, ZN, ZF = a[0], float(a[1]), float(a[2])          # ZN ближе к портику (меньше по модулю), ZF дальше
LO, HI = min(ZN, ZF), max(ZN, ZF)
HW = 12.0; SA = 2.0; SB = 3.0; J = 0.02; TOP = 0.12; KW = 0.3; KH = 0.15
random.seed(5)

def add_box(bm, uvl, x0, x1, y0, y1, z0, z1, ou, ov):
    """Коробка в координатах Blender; UV - по плоскости X/Y с поворотом на случайное смещение плиты."""
    res = bmesh.ops.create_cube(bm, size=1.0)
    for v in res["verts"]:
        v.co = Vector(((v.co.x + 0.5) * (x1 - x0) + x0, (v.co.y + 0.5) * (y1 - y0) + y0, (v.co.z + 0.5) * (z1 - z0) + z0))
    faces = {f for v in res["verts"] for f in v.link_faces}          # грани коробки (create_cube в 4.3 не отдаёт faces)
    for f in faces:
        for l in f.loops:
            l[uvl].uv = (l.vert.co.x / 2.0 + ou, l.vert.co.y / 3.0 + ov)

def build(name, boxes_fn):
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap")
    boxes_fn(bm, uvl)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    return ob

NA = int(round(2 * HW / SA)); NB = int(round((HI - LO) / SB))
def slabs(bm, uvl):
    for i in range(NA):
        x0 = -HW + i * SA + J / 2; x1 = x0 + SA - J
        for k in range(NB):
            zl = LO + k * (HI - LO) / NB; zh = zl + (HI - LO) / NB
            y0 = -zh + J / 2; y1 = -zl - J / 2                  # By = -Z
            top = TOP + random.uniform(-0.002, 0.002)
            add_box(bm, uvl, x0, x1, y0, y1, 0.0, top, random.random(), random.random())

def kerbs(bm, uvl):
    for x0, x1 in ((-HW - KW, -HW), (HW, HW + KW)):
        add_box(bm, uvl, x0, x1, -HI, -LO, 0.0, KH, 0.0, 0.0)

ob1 = build("BerFC_Slabs", slabs)
ob2 = build("BerFC_Kerb", kerbs)
bpy.ops.object.select_all(action="DESELECT")
ob1.select_set(True); ob2.select_set(True)
bpy.context.view_layer.objects.active = ob1
bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", use_selection=True, export_yup=True, export_apply=True)
print("BER_FC_OK slabs", NA * NB, "kerb 2", "tris", len(ob1.data.polygons) * 2 + len(ob2.data.polygons) * 2)
