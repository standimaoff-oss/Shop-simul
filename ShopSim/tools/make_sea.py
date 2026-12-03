#!/usr/bin/env python3
"""ShopSim, шаг 5.58: модели для моря и гор.

Готовые модели (все CC0, см. LICENSES.md):
  * Quaternius «Animated Fish Pack» (OpenGameArt): три рыбы, дельфин, акула, кит, скат  -> sea_fish1..3, sea_dolphin, sea_shark, sea_whale, sea_manta
  * Quaternius «Pirate Kit» (зеркало на GitHub): корабль, сундук, якорь                  -> sea_wreck, sea_chest, sea_anchor (+ sea_pirate.png)
  * Quaternius «Ultimate Animated Animals»: корова, бык, олениха, олень, лиса            -> alp_cow, alp_cow_eat, alp_bull, alp_deer, alp_deer_eat, alp_stag, alp_fox
  * «Rescue Helicopter (low poly)», blueskinrulez, CC-BY 4.0 (OpenGameArt): вертолёт                    -> heli, heli_rotor
Свои модели (строит этот скрипт): подводная лодка sea_sub и её салон sea_sub_in, кабина вертолёта heli_cabin (вид изнутри),
кораллы sea_coral_a..c, морская звезда sea_star, водоросли sea_weed (+ sea_weed.png), лыжи alp_ski.
Цвета без текстур хранятся в палитре sea_pal.png (клетка на цвет).

Запуск:  python3 tools/make_sea.py     (исходники качаются в tools/.cache/sea)
"""
import base64, json, math, os, struct, sys, urllib.parse, urllib.request, zipfile
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_models as mm
import make_dogs as md

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, "tools", ".cache", "sea")
OUT = os.path.join(ROOT, "assets", "models")
MIRROR = "https://raw.githubusercontent.com/agentkaerf/FreeModels/main/"
FISH_ZIP = "https://opengameart.org/sites/default/files/Animated%20Fish%20Pack%20by%20%40Quaternius.zip"
os.makedirs(CACHE, exist_ok=True)

# ---------------------------------------------------------------- палитра
PAL, PN = [], 16
def pal(rgb):
    c = tuple(int(max(0, min(255, round(x)))) for x in rgb)
    if c not in PAL: PAL.append(c)
    i = PAL.index(c)
    return ((i % PN + 0.5) / PN, (i // PN + 0.5) / PN)
def save_pal():
    im = Image.new("RGB", (PN * 4, PN * 4), (128, 128, 128))
    for i, c in enumerate(PAL):
        x, y = (i % PN) * 4, (i // PN) * 4
        for dx in range(4):
            for dy in range(4): im.putpixel((x + dx, y + dy), c)
    im.save(os.path.join(OUT, "sea_pal.png"))
    print("sea_pal.png: цветов", len(PAL))

def fetch(url, name):
    path = os.path.join(CACHE, name)
    if not os.path.exists(path) or os.path.getsize(path) < 500:
        req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=180) as r, open(path, "wb") as f: f.write(r.read())
    return path

def nrm(v):
    v = np.asarray(v, float); l = np.linalg.norm(v, axis=-1, keepdims=True)
    return v / np.maximum(l, 1e-12)

class G:
    """Сборка сетки: вершины со своим цветом (точка палитры) и нормалью."""
    def __init__(s): s.P, s.N, s.U, s.I = [], [], [], []
    def v(s, p, n, col):
        s.P.append([float(x) for x in p]); s.N.append([float(x) for x in n]); s.U.append(pal(col)); return len(s.P) - 1
    def tri(s, a, b, c, col, n=None):
        a, b, c = (np.asarray(x, float) for x in (a, b, c))
        fn = nrm(np.cross(b - a, c - a))
        ns = (fn, fn, fn) if n is None else n
        s.I.append([s.v(a, ns[0], col), s.v(b, ns[1], col), s.v(c, ns[2], col)])
    def quad(s, a, b, c, d, col): s.tri(a, b, c, col); s.tri(a, c, d, col)
    def box(s, lo, hi, col, m=None):
        x0, y0, z0 = lo; x1, y1, z1 = hi
        c = [np.array(p, float) for p in ((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1))]
        if m is not None: c = [m(p) for p in c]
        for q in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (3, 7, 6, 2), (0, 4, 7, 3), (1, 2, 6, 5)): s.quad(c[q[0]], c[q[1]], c[q[2]], c[q[3]], col)
    def loft(s, rings, col, caps=(True, True), smooth=True):
        """rings: список колец (n точек), col - цвет или функция от середины грани. Грани смотрят наружу от оси колец."""
        R = [np.asarray(r, float) for r in rings]; n = len(R[0]); cen = [r.mean(0) for r in R]
        colf = col if callable(col) else (lambda c: col)
        # нормали вершин: от оси кольца, с поправкой на сужение
        VN = []
        for k, r in enumerate(R):
            a, b = R[max(k - 1, 0)], R[min(k + 1, len(R) - 1)]
            out = []
            for j in range(n):
                t1 = b[j] - a[j]; t2 = r[(j + 1) % n] - r[(j - 1) % n]
                nn = np.cross(t2, t1)
                if np.linalg.norm(nn) < 1e-9: nn = r[j] - cen[k]
                if np.dot(nn, r[j] - cen[k]) < 0: nn = -nn
                out.append(nrm(nn))
            VN.append(out)
        for k in range(len(R) - 1):
            for j in range(n):
                j1 = (j + 1) % n
                a, b, c, d = R[k][j], R[k][j1], R[k + 1][j1], R[k + 1][j]
                mid = (a + b + c + d) / 4; cc = colf(mid)
                fn = np.cross(b - a, d - a)
                if np.linalg.norm(fn) < 1e-12: fn = np.cross(c - b, d - b)
                flip = np.dot(fn, mid - (cen[k] + cen[k + 1]) / 2) < 0
                na, nb, nc, nd = VN[k][j], VN[k][j1], VN[k + 1][j1], VN[k + 1][j]
                if not smooth: na = nb = nc = nd = nrm(-fn if flip else fn)
                if flip: s.tri(a, d, c, cc, (na, nd, nc)); s.tri(a, c, b, cc, (na, nc, nb))
                else: s.tri(a, b, c, cc, (na, nb, nc)); s.tri(a, c, d, cc, (na, nc, nd))
        for end, on in ((0, caps[0]), (-1, caps[1])):
            if not on: continue
            r = R[end]; c0 = cen[end]; axis = nrm(cen[0] - cen[1]) if end == 0 else nrm(cen[-1] - cen[-2])
            cc = colf(c0)
            for j in range(n):
                a, b = r[j], r[(j + 1) % n]
                if np.dot(np.cross(a - c0, b - c0), axis) < 0: a, b = b, a
                s.tri(c0, a, b, cc, (axis, axis, axis))
    def tube(s, p0, p1, r, col, n=8, r1=None, caps=(True, True)):
        p0, p1 = np.asarray(p0, float), np.asarray(p1, float); ax = nrm(p1 - p0)
        u = nrm(np.cross(ax, [0, 1, 0] if abs(ax[1]) < 0.9 else [1, 0, 0])); w = np.cross(ax, u)
        r1 = r if r1 is None else r1
        ring = lambda p, rr: [p + (u * math.cos(2 * math.pi * j / n) + w * math.sin(2 * math.pi * j / n)) * rr for j in range(n)]
        s.loft([ring(p0, r), ring(p1, r1)], col, caps)
    def add(s, o, m=None):
        base = len(s.P)
        for p, n in zip(o.P, o.N):
            if m is None: s.P.append(p); s.N.append(n)
            else: q, nn = m(np.array(p), np.array(n)); s.P.append(list(q)); s.N.append(list(nn))
        s.U += o.U; s.I += [[i + base for i in t] for t in o.I]
    def part(s, tex="sea_pal.png", flags=0):
        return dict(pos=np.array(s.P, np.float64), nrm=nrm(np.array(s.N, np.float64)), uv=np.array(s.U, np.float64), idx=np.array(s.I, np.int64).reshape(-1), tex=tex, flags=flags)

def ell(z, rx, ry, cx=0.0, cy=0.0, n=16, p=2.0):
    """кольцо в плоскости z: суперэллипс (p = 2 - эллипс, больше - квадратнее)"""
    out = []
    for j in range(n):
        a = 2 * math.pi * j / n; c, sn = math.cos(a), math.sin(a)
        out.append([cx + rx * math.copysign(abs(c) ** (2 / p), c), cy + ry * math.copysign(abs(sn) ** (2 / p), sn), z])
    return out

def write(name, parts):
    tris, _ = mm.write_ssm(os.path.join(OUT, name + ".ssm"), parts)
    allp = np.concatenate([p["pos"] for p in parts])
    print("%-14s треугольников %5d  размер %s" % (name, tris, np.round(allp.max(0) - allp.min(0), 2)))

# ---------------------------------------------------------------- рыбы и звери моря (OBJ, цвет - материал)
def load_obj(path):
    V, VN, F, mats, cur = [], [], [], {}, None
    mtl = os.path.splitext(path)[0] + ".mtl"
    name = None
    for l in open(mtl, encoding="utf-8", errors="ignore"):
        t = l.split()
        if not t: continue
        if t[0] == "newmtl": name = t[1]
        elif t[0] == "Kd" and name: mats[name] = [float(x) for x in t[1:4]]
    for l in open(path, encoding="utf-8", errors="ignore"):
        t = l.split()
        if not t: continue
        if t[0] == "v": V.append([float(x) for x in t[1:4]])
        elif t[0] == "vn": VN.append([float(x) for x in t[1:4]])
        elif t[0] == "usemtl": cur = t[1]
        elif t[0] == "f":
            idx = [[int(x) if x else 0 for x in (w.split("/") + ["", ""])[:3]] for w in t[1:]]
            for k in range(1, len(idx) - 1): F.append((idx[0], idx[k], idx[k + 1], cur))
    return np.array(V), np.array(VN), F, mats

# цвета: в пакете рыбы серо-бурые; для тропического моря подкрашены (имя материала -> цвет sRGB)
FISH = {
    "sea_fish1": ("Fish1", 0.42, {"*": None}, [(255, 150, 30), (250, 246, 240), (30, 30, 36)]),         # рыба-клоун: оранжевая с белым
    "sea_fish2": ("Fish2", 0.50, {"*": None}, [(250, 214, 40), (40, 60, 120), (245, 245, 240)]),          # жёлтая рыба-ангел
    "sea_fish3": ("Fish3", 0.36, {"*": None}, [(60, 150, 230), (250, 220, 60), (20, 30, 60)]),            # синий хирург
    "sea_dolphin": ("Dolphin", 2.5, None, None),
    "sea_shark": ("Shark", 3.4, None, None),
    "sea_whale": ("Whale", 13.0, None, None),
    "sea_manta": ("Manta ray", 4.2, None, None),
}
def fish():
    z = fetch(FISH_ZIP, "fish.zip")
    d = os.path.join(CACHE, "fish")
    if not os.path.isdir(d): zipfile.ZipFile(z).extractall(d)
    base = os.path.join(d, "Animated Fish Pack by @Quaternius", "OBJ")
    for name, (src, length, recol, cols) in FISH.items():
        V, VN, F, mats = load_obj(os.path.join(base, src + ".obj"))
        mn, mx = V.min(0), V.max(0)
        sc = length / (mx[2] - mn[2])
        c = np.array([(mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2])
        order = sorted(mats, key=lambda m: -sum(1 for f in F if f[3] == m))      # материалы по числу граней: тело, брюхо, мелочи
        g = G()
        for a, b, cc, m in F:
            if cols: col = cols[min(order.index(m), len(cols) - 1)]
            else:
                kd = np.array(mats.get(m, [0.5, 0.5, 0.5])); col = md.srgb(kd) * 255 * 1.08
            ps = [(V[i[0] - 1] - c) * sc for i in (a, b, cc)]
            ns = [VN[i[2] - 1] if i[2] else None for i in (a, b, cc)]
            g.tri(ps[0], ps[1], ps[2], col, None if any(n is None for n in ns) else ns)
        write(name, [g.part()])

# ---------------------------------------------------------------- glTF: статичные (с атласом) и звери в позе
def gltf_open(url, name):
    g = json.load(open(fetch(url, name)))
    buf = base64.b64decode(g["buffers"][0]["uri"].split(",", 1)[1])
    return g, buf

def gltf_static(src, name, length, yaw=0.0, ground=True):
    g, buf = gltf_open(MIRROR + urllib.parse.quote("Pirate Kit - Nov 2023/glTF/%s.gltf" % src), src + ".gltf")
    nodes = g["nodes"]; parent = {}
    for i, n in enumerate(nodes):
        for c in n.get("children", []): parent[c] = i
    def world(i):
        n = nodes[i]
        m = np.array(n["matrix"], float).reshape(4, 4).T if "matrix" in n else md.trs(n.get("translation", [0, 0, 0]), n.get("rotation", [0, 0, 0, 1]), n.get("scale", [1, 1, 1]))
        return world(parent[i]) @ m if i in parent else m
    P, N, U, I = [], [], [], []; v0 = 0
    for i, n in enumerate(nodes):
        if "mesh" not in n: continue
        M = world(i); R = M[:3, :3]
        for pr in g["meshes"][n["mesh"]]["primitives"]:
            a = pr["attributes"]
            p = md.acc(g, buf, a["POSITION"]).astype(float)
            P.append(p @ R.T + M[:3, 3]); N.append(nrm(md.acc(g, buf, a["NORMAL"]).astype(float) @ np.linalg.inv(R)))
            U.append(md.acc(g, buf, a["TEXCOORD_0"]).astype(float)); I.append(md.acc(g, buf, pr["indices"]).astype(int).reshape(-1) + v0); v0 += len(p)
    P, N, U, I = np.vstack(P), np.vstack(N), np.vstack(U), np.concatenate(I)
    mn, mx = P.min(0), P.max(0)
    ax = 2 if (mx[2] - mn[2]) >= (mx[0] - mn[0]) else 0
    sc = length / (mx[ax] - mn[ax])
    P = (P - [(mn[0] + mx[0]) / 2, mn[1] if ground else (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2]) * sc
    if yaw:
        c, s = math.cos(yaw), math.sin(yaw); Rm = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]); P = P @ Rm.T; N = N @ Rm.T
    write(name, [dict(pos=P, nrm=N, uv=U, idx=I, tex="sea_pirate.png", flags=0)])

def pirate():
    at = fetch(MIRROR + urllib.parse.quote("Pirate Kit - Nov 2023/Atlas_Pirate.png"), "Atlas_Pirate.png")
    Image.open(at).convert("RGB").save(os.path.join(OUT, "sea_pirate.png"))
    gltf_static("Ship_Large", "sea_wreck", 24.0)
    gltf_static("Prop_Chest_Gold", "sea_chest", 1.0)
    gltf_static("Prop_Anchor", "sea_anchor", 1.6)

def animal(src, outs, length):
    """outs: [(имя модели, клип, доля клипа 0..1)]"""
    g, buf = gltf_open(MIRROR + urllib.parse.quote("Ultimate Animated Animals - July 2021/glTF/%s.gltf" % src), src + ".gltf")
    nodes = g["nodes"]; parent = {}
    for i, n in enumerate(nodes):
        for c in n.get("children", []): parent[c] = i
    skin = g["skins"][0]; joints = skin["joints"]
    ibm = md.acc(g, buf, skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
    base = [(np.array(n.get("translation", [0, 0, 0]), float), np.array(n.get("rotation", [0, 0, 0, 1]), float), np.array(n.get("scale", [1, 1, 1]), float)) for n in nodes]
    def pose(local):
        cache = {}
        def glob(i):
            if i in cache: return cache[i]
            t, r, s = local.get(i, base[i]); m = md.trs(t, r, s)
            if i in parent: m = glob(parent[i]) @ m
            cache[i] = m; return m
        return np.stack([glob(j) @ ibm[k] for k, j in enumerate(joints)])
    P, N, J, W, I, C = [], [], [], [], [], []; v0 = 0
    for mesh in g["meshes"]:
        for pr in mesh["primitives"]:
            a = pr["attributes"]
            if "JOINTS_0" not in a: continue
            p = md.acc(g, buf, a["POSITION"]).astype(float)
            P.append(p); N.append(md.acc(g, buf, a["NORMAL"]).astype(float)); J.append(md.acc(g, buf, a["JOINTS_0"]).astype(int))
            w = md.acc(g, buf, a["WEIGHTS_0"]).astype(float)
            if w.max() > 1.5: w = w / (255.0 if w.max() <= 255 else 65535.0)
            W.append(w / np.maximum(w.sum(axis=1, keepdims=True), 1e-9))
            I.append(md.acc(g, buf, pr["indices"]).astype(int).reshape(-1) + v0); v0 += len(p)
            col = md.srgb(g["materials"][pr.get("material", 0)].get("pbrMetallicRoughness", {}).get("baseColorFactor", [0.5, 0.5, 0.5, 1])[:3]) * 255
            C.append(np.tile(col, (len(p), 1)))
    P, N, J, W, I, C = np.vstack(P), np.vstack(N), np.vstack(J), np.vstack(W), np.concatenate(I), np.vstack(C)
    def frame(clip, frac):
        anim = next(a for a in g["animations"] if a["name"] == clip)
        local = {}; dur = 0; chans = []
        for ch in anim["channels"]:
            s = anim["samplers"][ch["sampler"]]; t = md.acc(g, buf, s["input"]).astype(float)[:, 0]; v = md.acc(g, buf, s["output"]).astype(float)
            chans.append((ch["target"]["node"], ch["target"]["path"], t, v)); dur = max(dur, t[-1])
        tt = dur * frac
        for node, path, t, v in chans:
            i = int(np.clip(np.searchsorted(t, tt) - 1, 0, len(t) - 2)) if len(t) > 1 else 0
            f = 0.0 if len(t) < 2 else float(np.clip((tt - t[i]) / max(t[i + 1] - t[i], 1e-9), 0, 1))
            a = v[i]; b = v[min(i + 1, len(v) - 1)]
            if path == "rotation":
                if np.dot(a, b) < 0: b = -b
                q = a * (1 - f) + b * f; q = q / np.linalg.norm(q)
            else: q = a * (1 - f) + b * f
            cur = list(local.get(node, base[node])); cur[{"translation": 0, "rotation": 1, "scale": 2}[path]] = q; local[node] = tuple(cur)
        return pose(local)
    sc = None
    for name, clip, frac in outs:
        M = frame(clip, frac)
        ph = np.hstack([P, np.ones((len(P), 1))]); nh = N
        Pp = np.zeros((len(P), 3)); Nn = np.zeros((len(P), 3))
        for k in range(4):
            Pp += W[:, k:k + 1] * np.einsum("nij,nj->ni", M[J[:, k]], ph)[:, :3]
            Nn += W[:, k:k + 1] * np.einsum("nij,nj->ni", M[J[:, k]][:, :3, :3], nh)
        if sc is None: sc = length / (Pp[:, 2].max() - Pp[:, 2].min())
        Pp = (Pp - [Pp[:, 0].mean(), Pp[:, 1].min(), (Pp[:, 2].max() + Pp[:, 2].min()) / 2]) * sc
        uv = np.array([pal(c) for c in C])
        write(name, [dict(pos=Pp, nrm=nrm(Nn), uv=uv, idx=I, tex="sea_pal.png", flags=0)])

def animals():
    animal("Cow", [("alp_cow", "Idle", 0.0), ("alp_cow_eat", "Eating", 0.5)], 2.3)
    animal("Bull", [("alp_bull", "Idle", 0.3)], 2.5)
    animal("Deer", [("alp_deer", "Idle", 0.0), ("alp_deer_eat", "Eating", 0.5)], 1.6)
    animal("Stag", [("alp_stag", "Idle", 0.2)], 2.0)
    animal("Fox", [("alp_fox", "Idle", 0.0)], 0.95)

# ---------------------------------------------------------------- свои модели
YEL, WHT, DARK, GLASS, STEEL, RED, BLK = (242, 190, 36), (240, 240, 236), (52, 56, 62), (40, 74, 92), (150, 156, 162), (206, 34, 30), (26, 28, 32)

# ---------------------------------------------------------------- подводная лодка (шаг 5.59: большая, с салоном)
SUB_RO, SUB_RI, SUB_FLOOR, SUB_WY, SUB_WR = 1.85, 1.72, -1.05, 0.45, 0.46      # корпус снаружи и изнутри, пол салона, высота и радиус иллюминаторов
SUB_LEN, SUB_NOSE, SUB_HULL_R = 17.0, 7.8, 1.9                                   # шаг 5.60: готовый корпус: длина, где нос, радиус
SUB_WZ = (-2.2, -0.6, 1.0, 2.6, 4.2)                                           # иллюминаторы по длине (с каждого борта)
SUB_CAB0, SUB_CAB1, SUB_ENG0 = -3.3, 5.4, -5.6                                 # салон: от переборки до купола; машинное отделение за переборкой

def tri_to(g, a, b, c, col, want, n=None):
    """треугольник лицом в сторону want"""
    a, b, c = (np.asarray(x, float) for x in (a, b, c))
    if np.dot(np.cross(b - a, c - a), want) < 0: b, c = c, b; n = None if n is None else (n[0], n[2], n[1])
    g.tri(a, b, c, col, n)

def submarine():
    """Туристическая подводная лодка: 15,8 м, нос +z, ось корпуса y = 0. Снаружи - sea_sub; изнутри - sea_sub_in:
    салон со скамьями и десятью иллюминаторами (настоящие проёмы), кабина под стеклянным куполом, машинное отделение, трап к люку."""
    BRASS, PANEL, CEIL, FLOORC = (204, 162, 62), (150, 160, 170), (238, 238, 232), (72, 76, 84)
    # шаг 5.60: корпус - готовая модель «Ballistic missile submarine» (Sketlux, CC0, OpenGameArt). Файл sub_lo.glb готовит
    # tools/make_boats.py prep. Модель вытянута под салон: длина 17 м, диаметр 3,8 м; нос у исходника смотрит в -z.
    # Раскраска (жёлтый корпус, белая полоса, стеклянный нос) и иллюминаторы по местам окон салона добавлены здесь.
    import glbmini
    _, ps = glbmini.load(os.path.join(ROOT, "tools", ".cache", "boats", "sub_lo.glb"))
    hull = [p for p in ps if p[0] == "Sphere"][0][1]; hmn, hmx = hull.min(0), hull.max(0)
    cx, cy = (hmn[0] + hmx[0]) / 2, (hmn[1] + hmx[1]) / 2
    SX, SY, SZ = 2 * SUB_HULL_R / (hmx[0] - hmn[0]), 2 * SUB_HULL_R / (hmx[1] - hmn[1]), SUB_LEN / (hmx[2] - hmn[2])
    def conv(P):
        y = (P[:, 1] - cy) * SY; y = np.where(y > 1.7, 1.7 + (y - 1.7) * 0.62, y)        # рубка и мачты пониже: лодку вытянули в толщину
        return np.stack([-(P[:, 0] - cx) * SX, y, SUB_NOSE - (P[:, 2] - hmn[2]) * SZ], 1)
    def hull_col(c):
        if c[2] > SUB_NOSE - 1.9: return GLASS
        if abs(c[1] + 0.75) < 0.26 and c[2] > -6.0: return WHT
        if c[1] < -1.25: return (196, 150, 24)
        return YEL
    PART_COL = {"Cube": WHT, "Cube.001": RED, "Cube.002": RED, "Cube.003": RED, "Cube.004": RED, "Cylinder": STEEL, "Cylinder.001": STEEL, "Cylinder.002": STEEL}
    g = G(); hp = conv(hull)
    for nm, P, N, U, I, m in ps:
        Q = conv(P); Nn = nrm(N * np.array([-1.0 / SX, 1.0 / SY, -1.0 / SZ]))
        for t in I.reshape(-1, 3):
            col = hull_col(Q[t].mean(0)) if nm == "Sphere" else PART_COL.get(nm, (86, 90, 98))        # шары на палубе - крышки люков
            g.I.append([g.v(Q[k], Nn[k], col) for k in t])
    tw = SUB_WY
    for z in SUB_WZ:                                                  # иллюминаторы: там же, где окна салона
        near = hp[(np.abs(hp[:, 2] - z) < 0.5) & (np.abs(hp[:, 1] - tw) < 0.45)]; r = np.abs(near[:, 0]).max()
        for sx in (-1, 1):
            g.tube((sx * (r - 0.10), tw, z), (sx * (r + 0.05), tw, z), SUB_WR + 0.10, BRASS, 18)
            g.tube((sx * (r + 0.03), tw, z), (sx * (r + 0.07), tw, z), SUB_WR, GLASS, 18)
    write("sea_sub", [g.part()])

    # ---------------- изнутри
    c = G()
    RI = SUB_RI; t0 = math.asin(SUB_FLOOR / RI); thw = math.asin(SUB_WY / RI); hth = 0.8 / RI
    P = lambda th, z, r=RI: np.array([r * math.cos(th), r * math.sin(th), z])
    Nin = lambda th: np.array([-math.cos(th), -math.sin(th), 0.0])
    def patch(th_a, th_b, z_a, z_b, colr, r=RI):
        nt = max(1, int(math.ceil(abs(th_b - th_a) / math.radians(7.5))))
        for i in range(nt):
            a0, a1 = th_a + (th_b - th_a) * i / nt, th_a + (th_b - th_a) * (i + 1) / nt
            q = [P(a0, z_a, r), P(a1, z_a, r), P(a1, z_b, r), P(a0, z_b, r)]; n = [Nin(a0), Nin(a1), Nin(a1), Nin(a0)]
            cc = colr((a0 + a1) / 2) if callable(colr) else colr
            tri_to(c, q[0], q[1], q[2], cc, Nin((a0 + a1) / 2), (n[0], n[1], n[2])); tri_to(c, q[0], q[2], q[3], cc, Nin((a0 + a1) / 2), (n[0], n[2], n[3]))
    wallc = lambda th: PANEL if math.sin(th) * RI < -0.12 else CEIL if math.sin(th) * RI > 1.10 else (226, 228, 224)
    zb0, zb1 = SUB_WZ[0] - 0.8, SUB_WZ[-1] + 0.8                     # полоса с иллюминаторами
    for side in (0, 1):
        tc = thw if side == 0 else math.pi - thw
        lo, hi = (t0, tc - hth) if side == 0 else (tc + hth, math.pi - t0)
        patch(lo, hi, zb0, zb1, wallc)                               # стена под окнами
        for zk in SUB_WZ:                                            # кольцо вокруг проёма: от круга к квадрату
            N, RR = 32, 3
            def pt(phi, k):
                tq = 0.8 / max(abs(math.cos(phi)), abs(math.sin(phi))); rr = SUB_WR + (tq - SUB_WR) * k / RR
                return tc + rr * math.cos(phi) / RI, zk + rr * math.sin(phi)
            for i in range(N):
                f0, f1 = 2 * math.pi * i / N, 2 * math.pi * (i + 1) / N
                for k in range(RR):
                    A = [pt(f0, k), pt(f1, k), pt(f1, k + 1), pt(f0, k + 1)]
                    q = [P(a, z) for a, z in A]; n = [Nin(a) for a, z in A]
                    tri_to(c, q[0], q[1], q[2], (226, 228, 224), n[0], (n[0], n[1], n[2])); tri_to(c, q[0], q[2], q[3], (226, 228, 224), n[0], (n[0], n[2], n[3]))
            for i in range(24):                                      # латунный обод
                f0, f1 = 2 * math.pi * i / 24, 2 * math.pi * (i + 1) / 24
                a0, z0 = tc + SUB_WR * math.cos(f0) / RI, zk + SUB_WR * math.sin(f0); a1, z1 = tc + SUB_WR * math.cos(f1) / RI, zk + SUB_WR * math.sin(f1)
                c.tube(P(a0, z0, RI - 0.02), P(a1, z1, RI - 0.02), 0.05, BRASS, 6, caps=(False, False))
    patch(thw + hth, math.pi - thw - hth, zb0, zb1, wallc)           # потолок
    for za, zb in ((SUB_CAB0, zb0), (zb1, SUB_CAB1)): patch(t0, math.pi - t0, za, zb, wallc)
    patch(t0, math.pi - t0, SUB_ENG0, SUB_CAB0, (124, 130, 138))     # машинное отделение
    # пол
    fw = math.sqrt(RI * RI - SUB_FLOOR * SUB_FLOOR)
    c.box((-fw, SUB_FLOOR - 0.08, SUB_ENG0), (fw, SUB_FLOOR, SUB_CAB1), FLOORC)
    c.box((-0.62, SUB_FLOOR, SUB_CAB0 + 0.1), (0.62, SUB_FLOOR + 0.012, 5.0), (112, 116, 124))
    c.box((-1.15, SUB_FLOOR - 0.08, SUB_CAB1), (1.15, SUB_FLOOR, 6.62), FLOORC)
    # скамьи вдоль бортов: сиденье и спинка под окнами
    for sx in (-1, 1):
        for k in range(10):
            z0 = -2.95 + k * 0.79; cc = (40, 84, 150) if k % 2 == 0 else (52, 104, 170)
            x0, x1 = (0.80, 1.47) if sx > 0 else (-1.47, -0.80)
            c.box((x0, SUB_FLOOR, z0), (x1, -0.66, z0 + 0.77), (60, 64, 72)); c.box((x0, -0.66, z0 + 0.02), (x1, -0.58, z0 + 0.75), cc)
            xb0, xb1 = (1.40, 1.52) if sx > 0 else (-1.52, -1.40)
            c.box((xb0, -0.58, z0 + 0.02), (xb1, -0.10, z0 + 0.75), cc)
    # потолок: светильники, поручни, трубы
    for z in np.arange(-2.6, 5.0, 1.6): c.box((-0.20, 1.60, z - 0.45), (0.20, 1.66, z + 0.45), (255, 250, 226)); c.box((-0.24, 1.66, z - 0.5), (0.24, 1.70, z + 0.5), (170, 174, 180))
    for sx in (-0.56, 0.56):
        c.tube((sx, 1.18, -3.0), (sx, 1.18, 5.0), 0.022, STEEL, 6)
        for z in np.arange(-3.0, 5.01, 1.6): c.tube((sx, 1.18, z), (sx * 1.25, 1.52, z), 0.016, STEEL, 5)
    c.tube((1.02, 1.30, SUB_ENG0), (1.02, 1.30, 5.3), 0.045, (190, 50, 44), 8); c.tube((-1.02, 1.30, SUB_ENG0), (-1.02, 1.30, 5.3), 0.045, (50, 96, 180), 8)
    c.tube((-0.88, 1.42, SUB_ENG0), (-0.88, 1.42, 5.3), 0.03, (220, 220, 214), 6)
    # переборки: полосы по высоте внутри круга, в средней - дверной проём
    def bulk(z, door, colr, facing):
        y = SUB_FLOOR
        while y < RI - 0.02:
            y1 = min(y + 0.12, RI); ym = (y + y1) / 2; xc = math.sqrt(max(RI * RI - ym * ym, 0.0)) + 0.03
            spans = [(-xc, xc)] if (door is None or ym > door[1]) else [(-xc, -door[0]), (door[0], xc)]
            for a, b in spans:
                for f in facing: tri_to(c, (a, y, z), (b, y, z), (b, y1, z), colr, (0, 0, f)); tri_to(c, (a, y, z), (b, y1, z), (a, y1, z), colr, (0, 0, f))
            y = y1
    DOOR = (0.42, 0.90)
    bulk(SUB_CAB0 + 0.04, DOOR, (214, 216, 212), (1,)); bulk(SUB_CAB0 - 0.04, DOOR, (150, 156, 162), (-1,))
    bulk(SUB_ENG0 + 0.02, None, (150, 156, 162), (1,))
    for sx in (-1, 1): c.box((sx * 0.42 - 0.05, SUB_FLOOR, SUB_CAB0 - 0.07), (sx * 0.42 + 0.05, DOOR[1], SUB_CAB0 + 0.07), (236, 190, 40))      # рама двери
    c.box((-0.47, DOOR[1], SUB_CAB0 - 0.07), (0.47, DOOR[1] + 0.10, SUB_CAB0 + 0.07), (236, 190, 40))
    c.box((-0.42, SUB_FLOOR, SUB_CAB0 - 0.07), (0.42, SUB_FLOOR + 0.10, SUB_CAB0 + 0.07), (236, 190, 40))                                       # комингс
    # на переборке салона: огнетушитель, глубиномер, схема
    c.tube((0.95, -0.80, SUB_CAB0 + 0.16), (0.95, -0.30, SUB_CAB0 + 0.16), 0.08, (206, 34, 30), 10); c.tube((0.95, -0.30, SUB_CAB0 + 0.16), (0.95, -0.22, SUB_CAB0 + 0.16), 0.03, DARK, 6)
    c.tube((0.92, 0.45, SUB_CAB0 + 0.05), (0.92, 0.45, SUB_CAB0 + 0.09), 0.20, BRASS, 16); c.tube((0.92, 0.45, SUB_CAB0 + 0.09), (0.92, 0.45, SUB_CAB0 + 0.10), 0.17, (245, 245, 240), 16)
    c.box((0.91, 0.45, SUB_CAB0 + 0.10), (0.93, 0.60, SUB_CAB0 + 0.11), (200, 30, 30), lambda p: np.array([p[0] + (p[1] - 0.45) * 0.5, p[1], p[2]]))
    c.box((-1.22, 0.10, SUB_CAB0 + 0.05), (-0.62, 0.70, SUB_CAB0 + 0.07), (36, 96, 150)); c.box((-1.16, 0.16, SUB_CAB0 + 0.07), (-0.68, 0.64, SUB_CAB0 + 0.075), (120, 190, 220))
    c.box((-1.05, 0.30, SUB_CAB0 + 0.075), (-0.80, 0.42, SUB_CAB0 + 0.08), (236, 190, 40))
    # машинное отделение: дизель слева, шкафы справа, вентиль, трап к люку
    c.box((-1.36, SUB_FLOOR, -5.25), (-0.46, -0.20, -3.75), (58, 92, 72))
    for z in (-5.0, -4.6, -4.2, -3.95): c.tube((-0.92, -0.20, z), (-0.92, 0.06, z), 0.13, (90, 96, 104), 10)
    c.tube((-0.92, 0.02, -5.1), (-0.92, 0.02, -3.85), 0.04, (190, 120, 40), 6)
    c.tube((-0.60, -0.45, -3.72), (-0.60, -0.45, -3.62), 0.22, (40, 44, 50), 14)
    c.box((0.46, SUB_FLOOR, -5.25), (1.30, 0.62, -3.75), (176, 180, 186))
    for i, cc in enumerate(((60, 200, 120), (230, 190, 40), (220, 60, 50), (60, 200, 120), (60, 150, 220), (240, 240, 240))):
        c.box((0.445, 0.30 - (i // 3) * 0.22, -5.0 + (i % 3) * 0.42), (0.46, 0.42 - (i // 3) * 0.22, -4.78 + (i % 3) * 0.42), cc)
    c.box((0.445, -0.75, -5.1), (0.46, -0.20, -3.9), (120, 126, 134))
    for i in range(16):                                               # красный вентиль на трубе
        f0, f1 = 2 * math.pi * i / 16, 2 * math.pi * (i + 1) / 16
        c.tube((0.40, 0.95 + 0.16 * math.sin(f0), -4.45 + 0.16 * math.cos(f0)), (0.40, 0.95 + 0.16 * math.sin(f1), -4.45 + 0.16 * math.cos(f1)), 0.022, (206, 34, 30), 5, caps=(False, False))
    c.tube((0.40, 0.95, -4.45), (0.75, 0.95, -4.45), 0.03, STEEL, 6); c.tube((0.75, 0.95, SUB_ENG0), (0.75, 0.95, -3.4), 0.05, (60, 130, 90), 8)
    for sx in (-0.22, 0.22): c.tube((sx, SUB_FLOOR, -5.44), (sx, 1.70, -5.44), 0.025, (236, 190, 40), 6)
    for y in np.arange(SUB_FLOOR + 0.28, 1.6, 0.28): c.tube((-0.22, y, -5.44), (0.22, y, -5.44), 0.02, (236, 190, 40), 6)
    c.tube((0, 1.60, -5.15), (0, 1.66, -5.15), 0.42, (206, 34, 30), 16); c.tube((0, 1.52, -5.15), (0, 1.60, -5.15), 0.15, STEEL, 10)
    # кабина: рама купола, рёбра, кресло, пульт
    ARC = [(5.4, 1.72), (6.2, 1.62), (6.9, 1.32), (7.3, 0.92), (7.55, 0.34)]
    for i in range(28):
        a0, a1 = t0 + (math.pi - 2 * t0) * i / 28, t0 + (math.pi - 2 * t0) * (i + 1) / 28
        c.tube(P(a0, SUB_CAB1, RI - 0.04), P(a1, SUB_CAB1, RI - 0.04), 0.07, (60, 64, 72), 6, caps=(False, False))
    for th in (math.pi / 2, math.radians(22), math.radians(158)):
        for (z0, r0), (z1, r1) in zip(ARC[:-1], ARC[1:]): c.tube(P(th, z0, r0 - 0.03), P(th, z1, r1 - 0.03), 0.028, (60, 64, 72), 5)
    c.box((-0.27, SUB_FLOOR, 5.22), (0.27, -0.62, 5.74), (44, 48, 56)); c.box((-0.25, -0.62, 5.22), (0.25, -0.54, 5.74), (40, 84, 150)); c.box((-0.25, -0.54, 5.18), (0.25, 0.16, 5.28), (40, 84, 150))
    slant = lambda p: np.array([p[0], p[1] + (p[2] - 6.22) * 0.55, p[2]])
    c.box((-0.80, SUB_FLOOR, 6.26), (0.80, -0.20, 6.58), (52, 56, 64)); c.box((-0.80, -0.20, 6.18), (0.80, -0.12, 6.58), (64, 68, 76), slant)
    for i, cc in enumerate(((60, 200, 120), (60, 150, 220), (230, 190, 40), (60, 150, 220), (220, 60, 50))):
        x = -0.60 + i * 0.30; c.box((x - 0.11, -0.115, 6.24), (x + 0.11, -0.105, 6.52), (20, 38, 52), slant)      # тёмный экран
        c.box((x - 0.09, -0.106, 6.45), (x + 0.09, -0.098, 6.50), cc, slant)                                       # светящаяся полоска и столбик на нём
        c.box((x - 0.09, -0.106, 6.28), (x - 0.04, -0.098, 6.42), tuple(int(v * 0.6) for v in cc), slant)
    for sx in (-0.34, 0.34):
        c.tube((sx, -0.22, 6.20), (sx, -0.02, 6.10), 0.02, BLK, 6); c.tube((sx, -0.02, 6.10), (sx, 0.05, 6.08), 0.035, (206, 34, 30), 8)
    write("sea_sub_in", [c.part()])

# ---------------------------------------------------------------- вертолёт: готовая модель (шаг 5.59)
HELI_ZIP = "https://opengameart.org/sites/default/files/rescue_helicopter_free_low_poly_model.gltf_.zip"
HELI_SC, HELI_Y0 = 0.9, 0.13
HELI_COL = {0: (204, 52, 38), 1: (92, 96, 102), 2: (56, 62, 74), 3: (236, 222, 60), 4: (92, 132, 158)}      # красный, серый, лопасти, жёлтый, стекло
def heli_ready():
    """«Rescue Helicopter (low poly)», автор blueskinrulez (CC-BY 4.0, OpenGameArt). Корпус -> heli, несущий винт -> heli_rotor
    (ось вращения - начало координат; место втулки на корпусе печатается). Нос +z, полозья на y = 0."""
    z = fetch(HELI_ZIP, "heli_oga.zip"); d = os.path.join(CACHE, "heli_oga")
    if not os.path.isdir(d): zipfile.ZipFile(z).extractall(d)
    g = json.load(open(os.path.join(d, "scene.gltf"))); buf = open(os.path.join(d, "scene.bin"), "rb").read()
    nodes = g["nodes"]; parent = {}
    for i, n in enumerate(nodes):
        for ch in n.get("children", []): parent[ch] = i
    def world(i):
        n = nodes[i]
        m = np.array(n["matrix"], float).reshape(4, 4).T if "matrix" in n else md.trs(n.get("translation", [0, 0, 0]), n.get("rotation", [0, 0, 0, 1]), n.get("scale", [1, 1, 1]))
        return world(parent[i]) @ m if i in parent else m
    def up(i):
        while i in parent:
            i = parent[i]
            if nodes[i].get("name", "").startswith(("Cylinder.004", "Cube.005", "Cube.003", "Cube.004", "Cube.006")): return True
        return False
    sets = {False: ([], [], [], []), True: ([], [], [], [])}; hub = None
    for i, n in enumerate(nodes):
        if "mesh" not in n: continue
        M = world(i); R = M[:3, :3]; rot = up(i); P, N, U, I = sets[rot]; v0 = sum(len(p) for p in P)
        for pr in g["meshes"][n["mesh"]]["primitives"]:
            p = md.acc(g, buf, pr["attributes"]["POSITION"]).astype(float) @ R.T + M[:3, 3]
            nn = nrm(md.acc(g, buf, pr["attributes"]["NORMAL"]).astype(float) @ np.linalg.inv(R))
            if rot and nodes[parent[parent[i]]].get("name", "").startswith("Cylinder.004"): hub = [(p[:, 0].min() + p[:, 0].max()) / 2, p[:, 1].min(), (p[:, 2].min() + p[:, 2].max()) / 2]
            P.append(p); N.append(nn); U.append(np.tile(pal(HELI_COL[pr["material"]]), (len(p), 1)))
            I.append(md.acc(g, buf, pr["indices"]).astype(int).reshape(-1) + v0); v0 += len(p)
    flip = np.array([-1.0, 1.0, -1.0])                                # нос был на -z: разворот на 180 градусов
    for rot, name in ((False, "heli"), (True, "heli_rotor")):
        P, N, U, I = (np.vstack(sets[rot][0]), np.vstack(sets[rot][1]), np.vstack(sets[rot][2]), np.concatenate(sets[rot][3]))
        org = np.array(hub) if rot else np.array([0, HELI_Y0, 0])
        write(name, [dict(pos=(P - org) * flip * HELI_SC, nrm=N * flip, uv=U, idx=I, tex="sea_pal.png", flags=0)])
    print("heli hub (model space):", np.round((np.array(hub) - [0, HELI_Y0, 0]) * flip * HELI_SC, 3))

def heli_body():
    g = G()
    # фюзеляж: кабина-капля, нос +z, полозья на y = 0
    zs = [-2.3, -1.9, -1.2, -0.2, 0.9, 1.8, 2.4, 2.85, 3.05]
    rx = [0.30, 0.62, 0.92, 0.98, 0.98, 0.90, 0.70, 0.42, 0.12]
    ry = [0.34, 0.66, 0.92, 0.98, 0.98, 0.88, 0.66, 0.40, 0.12]
    cy = [1.72, 1.56, 1.42, 1.40, 1.40, 1.36, 1.28, 1.20, 1.16]
    def col(c):
        x, y, z = c
        if z > 1.55 and y > 1.02: return GLASS                                   # лобовое стекло
        if 1.38 < y < 2.08 and abs(x) > 0.55 and -0.95 < z < 1.5 and not (0.18 < z < 0.34): return GLASS      # окна дверей
        if 1.02 < y < 1.14: return WHT
        return RED
    g.loft([ell(z, a, b, cy=c, n=22, p=2.6) for z, a, b, c in zip(zs, rx, ry, cy)], col)
    # хвостовая балка, киль, стабилизатор
    g.loft([ell(-1.9, 0.30, 0.32, cy=1.80, n=10), ell(-4.2, 0.20, 0.22, cy=1.95, n=10), ell(-6.6, 0.11, 0.13, cy=2.08, n=10)], lambda c: WHT if int((c[2] + 7) * 1.3) % 2 else RED)
    g.box((-0.05, 1.55, -7.25), (0.05, 3.05, -6.35), RED, lambda p: np.array([p[0], p[1], p[2] - (p[1] - 1.55) * 0.35]))
    g.box((-0.95, 2.02, -5.75), (0.95, 2.08, -5.25), RED)
    for sx in (-0.95, 0.95): g.box((sx - 0.03, 1.78, -5.8), (sx + 0.03, 2.34, -5.2), WHT)
    # обтекатель двигателя и вал винта
    g.loft([ell(-1.7, 0.42, 0.26, cy=2.38, n=12, p=3), ell(-0.4, 0.55, 0.34, cy=2.42, n=12, p=3), ell(0.9, 0.42, 0.24, cy=2.36, n=12, p=3)], WHT)
    g.tube((0, 2.55, -0.2), (0, 3.02, -0.2), 0.09, DARK, 8)
    g.tube((0, 2.98, -0.2), (0, 3.06, -0.2), 0.26, DARK, 10)
    for sx in (-0.34, 0.34): g.tube((sx, 2.48, -1.2), (sx, 2.48, -1.95), 0.11, DARK, 8)     # выхлоп
    # полозья
    for sx in (-1.05, 1.05):
        g.tube((sx, 0.06, -1.5), (sx, 0.06, 1.9), 0.055, DARK, 8)
        g.tube((sx, 0.06, 1.9), (sx, 0.22, 2.25), 0.055, DARK, 8)
        for z in (-0.9, 1.1): g.tube((sx, 0.06, z), (sx * 0.62, 0.62, z), 0.045, DARK, 6)
    g.box((-0.02, 2.60, 2.0), (0.02, 2.66, 2.0 + 0.0001), DARK)
    # кабина изнутри: пол, потолок, стойки, пороги дверей, кресла пилотов, приборная доска. Глаз пассажира - (0.42, 1.62, -0.35)
    c = G()
    GREY, LITE, SEAT = (86, 90, 96), (186, 188, 184), (44, 60, 92)
    c.box((-0.96, 0.52, -1.25), (0.96, 0.60, 2.3), (70, 72, 76))                      # пол
    c.box((-0.96, 2.12, -1.25), (0.96, 2.20, 1.7), LITE)                               # потолок
    c.box((-0.96, 0.60, -1.30), (0.96, 2.12, -1.22), LITE)                             # задняя стенка
    for sx in (-1, 1):
        x0, x1 = (0.90, 0.98) if sx > 0 else (-0.98, -0.90)
        c.box((x0, 0.60, -1.25), (x1, 1.34, 1.55), GREY)                               # борт под окнами
        c.box((x0, 2.02, -1.25), (x1, 2.14, 1.55), GREY)                               # над окнами
        for z0, z1 in ((-1.25, -1.0), (0.16, 0.36), (1.42, 1.60)): c.box((x0, 1.34, z0), (x1, 2.02, z1), GREY)      # стойки
        c.box((x0 - 0.02 * sx, 1.30, -1.0), (x1, 1.36, 1.42), RED)                     # красная полоса под стеклом
    # кресла пилотов (спинки и подголовники), у левого - шлем пилота
    for sx in (-0.45, 0.45):
        c.box((sx - 0.24, 0.60, 0.70), (sx + 0.24, 1.02, 1.22), SEAT)
        c.box((sx - 0.24, 1.02, 0.66), (sx + 0.24, 1.72, 0.78), SEAT)
        c.box((sx - 0.12, 1.72, 0.68), (sx + 0.12, 1.92, 0.76), SEAT)
    hx = -0.45
    c.loft([ell(0.90 + dz, rr, rr, cx=hx, cy=1.86 + 0.0, n=10) for dz, rr in ((-0.15, 0.05), (-0.11, 0.12), (0.0, 0.155), (0.11, 0.12), (0.15, 0.05))], WHT)
    c.box((hx - 0.20, 1.30, 0.80), (hx + 0.20, 1.72, 1.00), (224, 120, 30))            # плечи пилота в оранжевом
    # приборная доска с экранами и стойка между креслами
    c.box((-0.80, 1.02, 1.62), (0.80, 1.40, 1.90), (34, 36, 40))
    for x in (-0.55, -0.2, 0.2, 0.55):
        c.box((x - 0.13, 1.12, 1.60), (x + 0.13, 1.34, 1.625), (18, 34, 48))                 # тёмный экран
        c.box((x - 0.11, 1.225, 1.596), (x + 0.11, 1.235, 1.60), (110, 220, 250))             # линия горизонта
        c.box((x - 0.11, 1.14, 1.596), (x - 0.03, 1.16, 1.60), (90, 220, 120)); c.box((x + 0.05, 1.14, 1.596), (x + 0.11, 1.16, 1.60), (240, 180, 50))
    c.box((-0.14, 0.60, 1.0), (0.14, 1.08, 1.7), (44, 46, 50))
    for sx in (-1, 1):                                                                # передние стойки лобового стекла
        c.box((sx * 0.84 - 0.04, 1.40, 1.55), (sx * 0.84 + 0.04, 2.14, 1.63), GREY, lambda p, sx=sx: np.array([p[0] - sx * (p[1] - 1.4) * 0.30, p[1], p[2] + (2.14 - p[1]) * 0.9]))
    c.box((-0.03, 1.40, 1.9), (0.03, 2.14, 1.96), GREY, lambda p: np.array([p[0], p[1], p[2] + (2.14 - p[1]) * 0.55 - 0.25]))
    # диван пассажиров (виден внизу кадра)
    c.box((-0.90, 0.60, -1.20), (0.90, 1.00, -0.55), SEAT)
    write("heli_cabin", [c.part()])

def corals():
    rng = np.random.default_rng(58)
    # ветвистый коралл
    g = G()
    def branch(p, d, r, depth):
        ln = (0.34 if depth == 0 else 0.26) * (0.8 + 0.4 * rng.random())
        q = p + d * ln
        g.tube(p, q, r, (232, 86, 60) if depth < 2 else (250, 150, 110), 6, r1=r * 0.72, caps=(False, True))
        if depth >= 3: return
        for k in range(2 if depth else 3):
            a = rng.random() * 6.28; t = 0.55 + 0.25 * rng.random()
            nd = nrm(d + t * np.array([math.cos(a), 0.25, math.sin(a)]))
            branch(q, nd, r * 0.72, depth + 1)
    branch(np.array([0, -0.05, 0.0]), np.array([0, 1.0, 0]), 0.07, 0)
    write("sea_coral_a", [g.part()])
    # коралл-мозговик: бугристый купол
    g = G(); rings = []
    for i in range(9):
        th = (i / 8) * math.pi * 0.5
        ring = []
        for j in range(14):
            ph = 2 * math.pi * j / 14
            rr = 0.38 * (1 + 0.10 * math.sin(ph * 5 + i * 1.7) + 0.06 * math.sin(ph * 9 - i))
            ring.append([rr * math.cos(th) * math.cos(ph), 0.30 * math.sin(th) * (1 + 0.05 * math.sin(ph * 4)) - 0.03, rr * math.cos(th) * math.sin(ph)])
        rings.append(ring)
    g.loft(rings, lambda c: (206, 110, 170) if int((math.atan2(c[2], c[0]) + 4) * 4.5 + c[1] * 9) % 2 else (170, 84, 150), (False, True))
    write("sea_coral_b", [g.part()])
    # трубчатые губки
    g = G()
    for k in range(6):
        a = k * 1.05 + 0.3; d = 0.0 if k == 0 else 0.16 + 0.05 * (k % 2); h = 0.34 + 0.38 * rng.random(); r = 0.055 + 0.03 * rng.random()
        x, z = math.cos(a) * d, math.sin(a) * d
        col = (246, 204, 50) if k % 3 else (150, 96, 200)
        lean = np.array([x, 0, z]) * 0.5
        g.tube((x, -0.04, z), np.array([x, h, z]) + lean, r * 0.8, col, 8, r1=r * 1.25, caps=(False, False))
        g.tube(np.array([x, h, z]) + lean, np.array([x, h - 0.10, z]) + lean * 0.8, r * 1.0, (60, 40, 30), 8, r1=r * 0.5, caps=(False, True))
    write("sea_coral_c", [g.part()])
    # морская звезда
    g = G(); pts = []
    for k in range(10):
        a = k * math.pi / 5; r = 0.16 if k % 2 == 0 else 0.055
        pts.append(np.array([math.cos(a) * r, 0.0, math.sin(a) * r]))
    top = np.array([0, 0.035, 0.0])
    for k in range(10):
        a, b = pts[k], pts[(k + 1) % 10]
        if np.cross(b - a, top - a)[1] < 0: a, b = b, a
        g.tri(a, b, top, (236, 120, 40) if k % 2 else (250, 150, 60))
    write("sea_star", [g.part()])
    # водоросли: три скрещённые пластины с нарисованными лентами
    W, H = 128, 256
    im = Image.new("RGBA", (W, H), (40, 90, 40, 0)); dr = ImageDraw.Draw(im)
    for k in range(7):
        x0 = 14 + k * 16 + rng.integers(-4, 5); ph = rng.random() * 6.28; hh = int(H * (0.55 + 0.45 * rng.random()))
        colr = [(38, 120, 62), (60, 140, 50), (96, 128, 44), (30, 100, 80)][k % 4]
        for y in range(H - 1, H - hh, -1):
            t = (H - y) / hh; x = x0 + 9 * math.sin(ph + t * 5.0) * t; w = 5.5 * (1 - t) ** 0.6 + 1.0
            sh = 0.75 + 0.35 * t
            dr.line([(x - w, y), (x + w, y)], fill=(int(colr[0] * sh), int(colr[1] * sh), int(colr[2] * sh), 255))
    im.save(os.path.join(OUT, "sea_weed.png"))
    P, N, U, I = [], [], [], []
    for k in range(3):
        a = k * math.pi / 3; dx, dz = math.cos(a) * 0.45, math.sin(a) * 0.45
        b = len(P)
        P += [[-dx, 0, -dz], [dx, 0, -dz * -1 if False else dz], [dx, 1.8, dz], [-dx, 1.8, -dz]]
        N += [[0, 1, 0]] * 4; U += [[0, 1], [1, 1], [1, 0], [0, 0]]; I += [b, b + 1, b + 2, b, b + 2, b + 3]
    mm.write_ssm(os.path.join(OUT, "sea_weed.ssm"), [dict(pos=np.array(P, float), nrm=np.array(N, float), uv=np.array(U, float), idx=np.array(I), tex="sea_weed.png", flags=mm.F_ALPHA | mm.F_TWOSIDED)])
    print("sea_weed")

def skis():
    """пара лыж с палками: лежит на снегу / видна внизу кадра у лыжника. Носки смотрят в +z."""
    g = G()
    for sx in (-0.16, 0.16):
        g.box((sx - 0.05, 0.0, -0.85), (sx + 0.05, 0.02, 0.80), (220, 40, 40))
        g.box((sx - 0.05, 0.0, 0.80), (sx + 0.05, 0.02, 0.98), (220, 40, 40), lambda p: np.array([p[0], p[1] + max(0.0, p[2] - 0.80) * 0.55, p[2]]))
        g.box((sx - 0.045, 0.02, -0.12), (sx + 0.045, 0.07, 0.16), (30, 30, 34))
    write("alp_ski", [g.part()])

def signs():
    """Вывески и разметка шага 5.58 одной картинкой 1024x1024 (assets/textures/signs58.jpg). Раскладка - в src/signs58.h."""
    from PIL import ImageFont
    fonts = os.path.join(ROOT, "assets", "fonts")
    F = lambda size, bold=True: ImageFont.truetype(os.path.join(fonts, "DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"), size)
    im = Image.new("RGB", (1024, 1024), (90, 90, 90)); d = ImageDraw.Draw(im)
    def fit(box, text, col, start=120, bold=True, shadow=None):
        x0, y0, x1, y1 = box; size = start
        while True:
            f = F(size, bold); bb = d.textbbox((0, 0), text, font=f)
            if (bb[2] - bb[0] <= x1 - x0 and bb[3] - bb[1] <= y1 - y0) or size <= 10: break
            size -= 2
        tx, ty = x0 + ((x1 - x0) - (bb[2] - bb[0])) / 2 - bb[0], y0 + ((y1 - y0) - (bb[3] - bb[1])) / 2 - bb[1]
        if shadow: d.text((tx + 3, ty + 3), text, font=f, fill=shadow)
        d.text((tx, ty), text, font=f, fill=col)
    # 1. морской прокат: синяя доска, белые буквы
    d.rectangle([0, 0, 1023, 159], fill=(18, 54, 104)); d.rectangle([6, 6, 1017, 153], outline=(250, 250, 250), width=5)
    fit((30, 20, 994, 140), "ПРОКАТ · ЛОДКИ · ЯХТЫ · ПОДЛОДКИ", (255, 255, 255), 90)
    # 2. цены проката
    d.rectangle([0, 160, 511, 319], fill=(250, 248, 240)); d.rectangle([4, 164, 507, 315], outline=(18, 54, 104), width=4)
    for i, t in enumerate(("Моторная лодка — 3 000 ₽/час", "Яхта — 15 000 ₽/час", "Подводная лодка — 25 000 ₽/час")): fit((20, 172 + i * 46, 492, 172 + i * 46 + 42), t, (18, 44, 84), 30)
    # 3. вертолётные туры (резная доска)
    rng = np.random.default_rng(3)
    for y in range(160, 320):
        for x in range(512, 1024, 4):
            n = int(rng.integers(-6, 7)); d.line([x, y, x + 3, y], fill=(86 + n - (y % 7 == 0) * 10, 54 + n, 32 + n))
    d.rectangle([518, 166, 1017, 313], outline=(214, 180, 104), width=5)
    fit((540, 178, 996, 250), "HELI · ALPIN", (246, 226, 170), 70, shadow=(38, 22, 12))
    fit((540, 252, 996, 304), "Вертолётные туры в горы", (246, 226, 170), 34, shadow=(38, 22, 12))
    # 4. вертолётная площадка: бетон, жёлтый круг, белая H
    d.rectangle([0, 320, 511, 831], fill=(112, 114, 116))
    for k in range(2600):
        x, y = int(rng.integers(0, 512)), int(rng.integers(320, 832)); v = int(rng.integers(-10, 11)); d.point((x, y), fill=(112 + v, 114 + v, 116 + v))
    d.ellipse([36, 356, 475, 795], outline=(242, 196, 30), width=20)
    d.rectangle([168, 446, 208, 706], fill=(246, 246, 240)); d.rectangle([304, 446, 344, 706], fill=(246, 246, 240)); d.rectangle([168, 556, 344, 596], fill=(246, 246, 240))
    d.rectangle([0, 320, 511, 831], outline=(246, 246, 240), width=10)
    # 5. доска с турами
    d.rectangle([512, 320, 1023, 575], fill=(250, 248, 240)); d.rectangle([518, 326, 1017, 569], outline=(180, 30, 30), width=5)
    fit((530, 334, 1006, 372), "ТУРЫ НА ВЕРТОЛЁТЕ", (180, 30, 30), 34)
    for i, t in enumerate(("1. Ледник Вайсхорн, 2 880 м:", "    спуск на лыжах — 38 000 ₽", "2. Гребень Ротхорн, 2 350 м:", "    скалы и горная тропа — 26 000 ₽", "Полёт около двух минут, обратно бесплатно")):
        fit((534, 380 + i * 37, 1004, 380 + i * 37 + 32), t, (30, 30, 34), 26, bold=(i % 2 == 0 and i < 4))
    # 6. жёлтые указатели горных троп и красно-белая веха лыжни
    for i, t in enumerate(("Gipfelkreuz  25 min", "Klettersteig  10 min", "Heliport  15 min", "Aussicht  5 min")):
        y0 = 576 + i * 64
        d.rectangle([512, y0, 1023, y0 + 63], fill=(250, 204, 20)); d.rectangle([515, y0 + 3, 1020, y0 + 60], outline=(20, 20, 20), width=3)
        d.rectangle([520, y0 + 8, 560, y0 + 55], fill=(250, 250, 250)); d.rectangle([520, y0 + 22, 560, y0 + 41], fill=(210, 30, 30))
        fit((576, y0 + 8, 1010, y0 + 56), t, (20, 20, 20), 38)
    # 7. нижний ряд: вершина, станция, полосы ветроуказателя, веха
    d.rectangle([0, 832, 383, 1023], fill=(250, 248, 240)); d.rectangle([5, 837, 378, 1018], outline=(60, 40, 26), width=5)
    fit((20, 846, 364, 930), "ROTHORN", (60, 40, 26), 70); fit((20, 934, 364, 1008), "2 350 m", (60, 40, 26), 56)
    d.rectangle([384, 832, 767, 1023], fill=(26, 60, 110)); d.rectangle([389, 837, 762, 1018], outline=(250, 250, 250), width=5)
    fit((400, 846, 752, 930), "WEISSHORN", (250, 250, 250), 60); fit((400, 934, 752, 1008), "Piste 1 · 2 880 m", (250, 250, 250), 40)
    for k in range(4): d.rectangle([768 + k * 64, 832, 831 + k * 64, 1023], fill=(240, 110, 20) if k % 2 == 0 else (250, 250, 250))
    im.save(os.path.join(ROOT, "assets", "textures", "signs58.jpg"), quality=92)
    print("signs58.jpg")

if __name__ == "__main__":
    what = ["fish", "pirate", "animals", "sub", "heli", "corals", "skis", "signs"]      # палитра общая на все модели: строим всегда всё
    if "fish" in what: fish()
    if "pirate" in what: pirate()
    if "animals" in what: animals()
    if "sub" in what: submarine()
    if "heli" in what: heli_ready()                     # шаг 5.61: кабину изнутри (heli_cabin) строит tools/make_tour.py
    if "corals" in what: corals()
    # шаг 5.61: лыжи (alp_ski) строит tools/make_tour.py
    if "signs" in what: signs()
    save_pal()
