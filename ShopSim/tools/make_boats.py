#!/usr/bin/env python3
"""ShopSim, шаг 5.60: готовые модели для лодок, яхты и подводной лодки (вместо собранных из коробок).

  isl_boat, isl_boat2   «Zodiac boat», RedC130, CC BY 4.0 (Sketchfab)       - надувная моторная лодка с консолью, два цвета баллонов
  isl_yacht             «motoryacht 35», angelo raffaele catalano, CC BY 4.0 - моторная яхта
  (подлодка)            «Ballistic missile submarine», Sketlux, CC0 (OpenGameArt) - корпус готовит этот скрипт, а в игру его
                        кладёт tools/make_sea.py (общая палитра sea_pal.png и размеры салона): файл tools/.cache/boats/sub_lo.glb

Исходники лодки и яхты - очень подробные (121 и 773 тысячи треугольников), подлодка лежит в .blend. Поэтому работа идёт в два шага:
  python3 tools/make_boats.py prep     нужен Blender как модуль (pip install bpy): скачать, упростить, сохранить *_lo.glb
  python3 tools/make_boats.py          собрать .ssm и палитру boat_pal.png из *_lo.glb (Blender не нужен)
Цвета - из материалов моделей (текстур у них нет). Изменено: упрощение сетки, масштаб, борта яхты перекрашены из чёрного в белый,
у второй лодки баллоны синие.
"""
import math, os, sys, urllib.request
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import glbmini

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, "tools", ".cache", "boats")
OUT = os.path.join(ROOT, "assets", "models")
OW = "https://raw.githubusercontent.com/bob6664569/open-water/main/site/assets/boats/"       # копии моделей Sketchfab в открытом проекте
SRC = {
    "zodiac": (OW + "zodiac_boat.glb", "zodiac_boat.glb", 10000),
    "yacht": (OW + "motoryacht_10.7r.glb", "motoryacht.glb", 70000),
    "sub": ("https://opengameart.org/sites/default/files/missilesub1.blend", "missilesub1.blend", 0),
}
os.makedirs(CACHE, exist_ok=True)

def fetch(url, name):
    path = os.path.join(CACHE, name)
    if not os.path.exists(path) or os.path.getsize(path) < 500:
        req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=300) as r, open(path, "wb") as f: f.write(r.read())
    return path

def prep():
    import bpy
    for key, (url, name, target) in SRC.items():
        src = fetch(url, name); dst = os.path.join(CACHE, key + "_lo.glb")
        if name.endswith(".blend"): bpy.ops.wm.open_mainfile(filepath=src)
        else:
            bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=src)
        ms = [o for o in bpy.data.objects if o.type == "MESH"]
        cnt = lambda o: sum(len(p.vertices) - 2 for p in o.data.polygons)
        tot = sum(cnt(o) for o in ms)
        for o in ms if target else []:
            n = cnt(o); r = min(1.0, max(target / tot, 60.0 / max(n, 1)))
            bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
            bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=1e-5); bpy.ops.object.mode_set(mode="OBJECT")
            if r < 0.98:
                m = o.modifiers.new("d", "DECIMATE"); m.ratio = r; bpy.ops.object.modifier_apply(modifier="d")
        bpy.ops.export_scene.gltf(filepath=dst, export_format="GLB", export_apply=True)
        print("PREP %-7s треугольников %d -> %d" % (key, tot, sum(cnt(o) for o in ms)))

# ---------------------------------------------------------------- палитра и запись
PAL, PN = [], 16
def pal(rgb):
    c = tuple(int(max(0, min(255, round(x)))) for x in rgb)
    if c not in PAL: PAL.append(c)
    i = PAL.index(c)
    return ((i % PN + 0.5) / PN, (i // PN + 0.5) / PN)
def save_pal():
    im = Image.new("RGB", (PN * 4, PN * 4), (128, 128, 128))
    for i, c in enumerate(PAL):
        for dx in range(4):
            for dy in range(4): im.putpixel(((i % PN) * 4 + dx, (i // PN) * 4 + dy), c)
    im.save(os.path.join(OUT, "boat_pal.png")); print("boat_pal.png: цветов", len(PAL))

def srgb(c):
    c = np.asarray(c[:3], float)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - 0.055) * 255

def load(key, recolor=None, skip=(), nomat=None):
    """-> части [(имя материала, P, N, I, цвет)] в координатах исходника"""
    g, ps = glbmini.load(os.path.join(CACHE, key + "_lo.glb")); out = []
    for nm, P, N, U, I, m in ps:
        if len(I) % 3 or (m < 0 and nomat is None): continue
        if m < 0: out.append(("(без материала) " + nm, P, N, I, np.array(nomat, float))); continue      # кресла и мелочи лодки
        mat = g["materials"][m]; name = mat.get("name", "")
        if name in skip: continue
        col = srgb(mat.get("pbrMetallicRoughness", {}).get("baseColorFactor", [1, 1, 1, 1]))
        if recolor and name in recolor: col = np.array(recolor[name], float)
        out.append((name, P, N, I, col))
    return out

def build(name, parts, length, water, box=None, verbose=False, glass=(), clip=None, inside=None):
    """Нос исходника смотрит в -z: разворот на 180 градусов. Длина по z = length, ватерлиния (в долях высоты корпуса water) - на y = 0."""
    if box is not None:                                        # упрощение иногда выбрасывает одиночные вершины далеко в сторону
        lo, hi = np.array(box[0]), np.array(box[1]); kept = []
        for nm, P, N, I, col in parts:
            bad = ((P < lo) | (P > hi)).any(1); T = I.reshape(-1, 3); T = T[~bad[T].any(1)]
            used = np.unique(T); remap = -np.ones(len(P), int); remap[used] = np.arange(len(used))
            if len(used): kept.append((nm, P[used], N[used], remap[T].reshape(-1), col))
        parts = kept
    allp = np.vstack([p[1] for p in parts]); mn, mx = allp.min(0), allp.max(0)
    sc = length / (mx[2] - mn[2]); org = np.array([(mn[0] + mx[0]) / 2, mn[1] + water / sc, (mn[2] + mx[2]) / 2]); flip = np.array([-1.0, 1.0, -1.0])
    S = {False: [[], [], [], [], 0], True: [[], [], [], [], 0]}
    for nm, p, n, i, col in parts:
        q = (p - org) * sc * flip
        if clip and nm in clip:                               # оставить только треугольники внутри коробки (в долях длины модели)
            c = q[i.reshape(-1, 3)].mean(1) / length; ok = ((c > clip[nm][0]) & (c < clip[nm][1])).all(1); i = i.reshape(-1, 3)[ok].reshape(-1)
            if not len(i): continue
        if nm in glass and inside is not None:                 # стёкла - лицом наружу от точки inside (место рулевого)
            T = i.reshape(-1, 3); fn = np.cross(q[T[:, 1]] - q[T[:, 0]], q[T[:, 2]] - q[T[:, 0]]); back = (fn * (q[T].mean(1) - np.array(inside))).sum(1) < 0
            T[back] = T[back][:, ::-1]; i = T.reshape(-1); n = n.copy()
        P, N, U, I, v0 = S[nm in glass]
        if verbose: print("   %-34s y %5.2f..%5.2f  z %6.2f..%6.2f  x %5.2f..%5.2f  цвет %s  тр. %d" % (nm, q[:, 1].min(), q[:, 1].max(), q[:, 2].min(), q[:, 2].max(), q[:, 0].min(), q[:, 0].max(), np.round(col).astype(int), len(i) // 3))
        P.append(q); N.append(n * flip); U.append(np.tile(pal(col), (len(p), 1))); I.append(i + v0); S[nm in glass][4] = v0 + len(p)
    # 2 = двусторонние грани: у исходников тонкие стенки. Стёкла - отдельной частью и односторонние: снаружи тёмные, изнутри (с места рулевого) их не видно
    out = [dict(pos=np.vstack(P), nrm=np.vstack(N), uv=np.vstack(U), idx=np.concatenate(I), tex="boat_pal.png", flags=0 if gl else 2) for gl, (P, N, U, I, _) in S.items() if P]
    part = out[0]
    import make_models as mm
    tris, _ = mm.write_ssm(os.path.join(OUT, name + ".ssm"), out)
    a = part["pos"]; print("%-10s треугольников %5d  размер %s  y от %.2f до %.2f" % (name, tris, np.round(a.max(0) - a.min(0), 2), a[:, 1].min(), a[:, 1].max()))
    return part

def preview(part, path, yaw=2.4, pitch=0.4, size=(620, 400)):
    im = np.asarray(Image.open(os.path.join(OUT, "boat_pal.png")).convert("RGB"))
    col = np.array([im[int(v * im.shape[0]), int(u * im.shape[1])] for u, v in part["uv"]], float)
    glbmini.render([(part["pos"], part["nrm"], col, part["idx"])], None, path, size=size, yaw=yaw, pitch=pitch, bg=(120, 150, 180))

BOAT_LEN, BOAT_WATER = 7.0, 0.39          # лодка: длина и осадка, м
YACHT_LEN, YACHT_WATER = 14.0, 0.72       # яхта
ZSKIP = (); ZSEAT = (58, 60, 66)
ZGL = ("Zodiac_Verre_translucide_gris_clair", "Zodiac_Verre_translucide_vert"); YGL = ("blinn6", "blinn7", "blinn13")
# «Zodiac_NEUTRE» в исходнике - прозрачная оболочка всей лодки, но кресла есть только в ней: берём её только в кокпите за консолью
ZCLIP = {"Zodiac_NEUTRE": (np.array([-0.115, 0.018, -0.445]), np.array([0.115, 0.148, -0.145]))}
ZGLASS = {"Zodiac_NEUTRE": (58, 60, 66), "Zodiac_Verre_translucide_gris_clair": (150, 186, 204), "Zodiac_Verre_translucide_vert": (120, 170, 160)}
YCOL = {"lambert1": (24, 44, 70), "fiancate": (238, 238, 232), "blinn6": (58, 78, 96), "blinn7": (52, 66, 80), "blinn13": (150, 186, 204)}     # борта белые, стёкла - тёмные

def main():
    v = "-v" in sys.argv
    z = load("zodiac", ZGLASS, ZSKIP, ZSEAT)
    boat = build("isl_boat", z, BOAT_LEN, BOAT_WATER, verbose=v, glass=ZGL, clip=ZCLIP, inside=(0.0, 1.0, -1.2))
    blue = dict(ZGLASS); blue.update({"Zodiac_couleur_boudin.": (30, 78, 150), "Zodiac_Rouge_Fonc": (236, 190, 40), "Zodiac_Rouge_Clair": (244, 208, 60)})
    build("isl_boat2", load("zodiac", blue, ZSKIP, ZSEAT), BOAT_LEN, BOAT_WATER, glass=ZGL, clip=ZCLIP, inside=(0.0, 1.0, -1.2))
    yacht = build("isl_yacht", load("yacht", YCOL), YACHT_LEN, YACHT_WATER, box=((-0.75, -0.05, -2.5), (0.75, 1.6, 2.35)), verbose=v, glass=YGL, inside=(-0.4, 2.5, 0.3))
    save_pal()
    if "-p" in sys.argv:
        for nm, part in (("boat", boat), ("yacht", yacht)):
            for k, (yw, pt) in enumerate(((2.4, 0.4), (1.5708, 0.0), (0.0, 1.5707))): preview(part, "/tmp/t/%s%d.jpg" % (nm, k), yw, pt)

if __name__ == "__main__":
    prep() if "prep" in sys.argv else main()
