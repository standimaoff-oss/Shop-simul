#!/usr/bin/env python3
"""ShopSim - люди: модели Quaternius "Ultimate Modular Men / Women" (CC0) -> assets/people/{men,women}.ssk

Каждый персонаж пакета состоит из четырёх частей (голова, тело, ноги, обувь) на общем скелете,
поэтому части можно смешивать. Скрипт:
  * скачивает нужные .gltf (зеркало пакетов на GitHub; оригинал - quaternius.com, лицензия CC0);
  * выбрасывает кости пальцев (62 кости -> около 24), веса пальцев переходят на запястье;
  * "запекает" анимации (стоит, идёт, берёт с полки, машет) в готовые матрицы костей по кадрам;
  * добавляет пакет с покупками, привязанный к правой руке;
  * пишет двоичный файл .ssk, который читает src/people.cpp.

Запуск:  python3 tools/make_people.py
"""
import base64, json, os, struct, sys, urllib.parse, urllib.request
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, "tools", ".cache", "people_src")
OUT = os.path.join(ROOT, "assets", "people")
MIRROR = "https://raw.githubusercontent.com/agentkaerf/FreeModels/main/"
PACKS = {
    "men": ("Ultimate Modular Men- Feb 2022", ["Casual_2", "Casual_Hoodie", "Suit", "Worker", "Punk", "Farmer"]),
    "women": ("Ultimate Modular Women - April 2022", ["Casual", "Formal", "Suit", "Worker", "Punk"]),
}
HEIGHT = {"men": 1.77, "women": 1.66}          # рост после масштабирования, м
CLIPS = [("Idle_Neutral", "idle", True), ("Walk", "walk", True), ("Interact", "take", False), ("Wave", "wave", False)]
FPS = 30.0
KINDS = {"Body": 0, "Feet": 1, "Head": 2, "Legs": 3, "Pants": 3}
SKIP_NODES = {"Pistol"}

CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def fetch(pack, name):
    folder, _ = PACKS[pack]
    path = os.path.join(CACHE, pack, name + ".gltf")
    if not os.path.exists(path) or os.path.getsize(path) < 100000:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        url = MIRROR + urllib.parse.quote(f"{folder}/Individual Characters/glTF/{name}.gltf")
        print("  скачиваю", url)
        req = urllib.request.Request(url, headers={"User-Agent": "ShopSimBuilder/0.4"})
        with urllib.request.urlopen(req, timeout=120) as r, open(path, "wb") as f:
            f.write(r.read())
    g = json.load(open(path, encoding="utf8"))
    buf = base64.b64decode(g["buffers"][0]["uri"].split(",", 1)[1])
    return g, buf


def acc(g, buf, i):
    a = g["accessors"][i]
    bv = g["bufferViews"][a["bufferView"]]
    n = NC[a["type"]]
    dt = np.dtype(CT[a["componentType"]])
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    st = bv.get("byteStride", 0)
    if st and st != dt.itemsize * n:
        raw = np.frombuffer(buf, np.uint8, count=st * a["count"], offset=off).reshape(a["count"], st)[:, :dt.itemsize * n].copy()
        return raw.view(dt).reshape(a["count"], n)
    return np.frombuffer(buf, dt, count=a["count"] * n, offset=off).reshape(a["count"], n).copy()


def quat_mat(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def trs(t, r, s):
    m = np.eye(4)
    m[:3, :3] = quat_mat(r) * np.asarray(s)[None, :]
    m[:3, 3] = t
    return m


def srgb(lin):
    lin = np.clip(np.asarray(lin[:3], dtype=float), 0, 1)
    return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * lin ** (1 / 2.4) - 0.055)


def role_of(name, kind):
    """0 - цвет как есть, 1 кожа, 2 кожа темнее, 3 волосы, 4 одежда (перекрашивается)"""
    n = name.lower()
    if n == "skin":
        return 1
    if n == "skin_darker":
        return 2
    if n.startswith("hair") or n in ("eyebrows", "moustache"):
        return 3
    if n in ("eye", "earrings", "gold"):
        return 0
    if kind == 2:                       # на голове всё остальное - шляпы, каски, губы: оставляем
        return 0
    if n in ("worker_vest", "worker_yellow"):
        return 0
    return 4


class Rig:
    def __init__(self, g, buf):
        self.g = g
        nodes = g["nodes"]
        self.parent = [-1] * len(nodes)
        for i, n in enumerate(nodes):
            for c in n.get("children", []):
                self.parent[c] = i
        self.order = []
        def walk(i):
            self.order.append(i)
            for c in nodes[i].get("children", []):
                walk(c)
        for r in g["scenes"][g.get("scene", 0)]["nodes"]:
            walk(r)
        sk = g["skins"][0]
        self.joints = sk["joints"]
        self.jnames = [nodes[j]["name"] for j in self.joints]
        self.ibm = acc(g, buf, sk["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(np.float64)
        self.rest = []
        for n in nodes:
            self.rest.append((np.array(n.get("translation", [0, 0, 0]), float), np.array(n.get("rotation", [0, 0, 0, 1]), float),
                              np.array(n.get("scale", [1, 1, 1]), float)))

    def globals(self, pose):
        nodes = self.g["nodes"]
        G = [None] * len(nodes)
        for i in self.order:
            t, r, s = pose.get(i, self.rest[i])
            m = np.array(nodes[i]["matrix"], float).reshape(4, 4).T if "matrix" in nodes[i] else trs(t, r, s)
            G[i] = m if self.parent[i] < 0 else G[self.parent[i]] @ m
        return G

    def skin(self, pose):
        G = self.globals(pose)
        return np.stack([G[j] @ self.ibm[k] for k, j in enumerate(self.joints)])


def bake_clip(rig, g, buf, name):
    anim = next(a for a in g["animations"] if a["name"] == name)
    tracks = {}
    dur = 0.0
    for ch in anim["channels"]:
        sm = anim["samplers"][ch["sampler"]]
        t = acc(g, buf, sm["input"])[:, 0].astype(float)
        v = acc(g, buf, sm["output"]).astype(float)
        dur = max(dur, float(t.max()))
        tracks.setdefault(ch["target"]["node"], {})[ch["target"]["path"]] = (t, v)
    n = int(round(dur * FPS)) + 1
    frames = []
    for k in range(n):
        tt = min(k / FPS, dur)
        pose = {}
        for node, tr in tracks.items():
            T, R, S = [x.copy() for x in rig.rest[node]]
            for path, (t, v) in tr.items():
                i = int(np.clip(np.searchsorted(t, tt, side="right") - 1, 0, len(t) - 1))
                j = min(i + 1, len(t) - 1)
                f = 0.0 if t[j] <= t[i] else (tt - t[i]) / (t[j] - t[i])
                if path == "rotation":
                    a, b = v[i], v[j]
                    if np.dot(a, b) < 0:
                        b = -b
                    q = a * (1 - f) + b * f
                    R = q / np.linalg.norm(q)
                elif path == "translation":
                    T = v[i] * (1 - f) + v[j] * f
                elif path == "scale":
                    S = v[i] * (1 - f) + v[j] * f
            pose[node] = (T, R, S)
        frames.append(rig.skin(pose))
    return np.stack(frames), dur


def bag_part(S_wrist, wrist_pos, scale):
    """Пакет с покупками: строится в позе "стоит", переводится в исходную позу и целиком привязан к запястью."""
    inv = np.linalg.inv(S_wrist)
    k = 1.0 / scale
    cx, cy, cz = wrist_pos
    top = cy - 0.11 * k
    w, h, d = 0.13 * k, 0.30 * k, 0.065 * k            # полуширина (вдоль хода), высота, полутолщина
    V, N, I, SL = [], [], [], []

    def quad(p, n, slot):
        b = len(V)
        for q in p:
            V.append(q); N.append(n); SL.append(slot)
        I.extend([b, b + 1, b + 2, b, b + 2, b + 3])

    x0, x1, z0, z1, y0, y1 = cx - d, cx + d, cz - w, cz + w, top - h, top
    quad([(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], (1, 0, 0), 0)
    quad([(x0, y0, z1), (x0, y1, z1), (x0, y1, z0), (x0, y0, z0)], (-1, 0, 0), 0)
    quad([(x0, y0, z0), (x0, y1, z0), (x1, y1, z0), (x1, y0, z0)], (0, 0, -1), 0)
    quad([(x1, y0, z1), (x1, y1, z1), (x0, y1, z1), (x0, y0, z1)], (0, 0, 1), 0)
    quad([(x0, y0, z1), (x0, y0, z0), (x1, y0, z0), (x1, y0, z1)], (0, -1, 0), 0)
    quad([(x0, y1, z0), (x0, y1, z1), (x1, y1, z1), (x1, y1, z0)], (0, 1, 0), 1)       # сверху видно покупки
    # ручки: две узкие полоски от краёв пакета к ладони
    hy = cy - 0.035 * k
    for sx in (-1, 1):
        xx = cx + sx * d * 0.6
        for sz in (-1, 1):
            a, b2 = (xx, top, cz + sz * w * 0.55), (xx, hy, cz + sz * 0.012 * k)
            t = 0.009 * k
            quad([(a[0], a[1], a[2] - t), (b2[0], b2[1], b2[2] - t), (b2[0], b2[1], b2[2] + t), (a[0], a[1], a[2] + t)], (sx, 0, 0), 0)
    V = np.array(V, float); N = np.array(N, float)
    Vb = (inv[:3, :3] @ V.T).T + inv[:3, 3]
    Nb = (inv[:3, :3] @ N.T).T
    Nb /= np.linalg.norm(Nb, axis=1)[:, None]
    return Vb, Nb, np.array(SL), np.array(I)


class Quads:
    """набор четырёхугольников, жёстко привязанных к одной кости (строится в позе "стоит")"""
    def __init__(self):
        self.V, self.N, self.I, self.SL = [], [], [], []

    def quad(self, p, slot, two=False):
        p = [np.array(q, float) for q in p]
        n = np.cross(p[1] - p[0], p[2] - p[0])
        n = n / (np.linalg.norm(n) + 1e-12)
        b = len(self.V)
        for q in p:
            self.V.append(q); self.N.append(n); self.SL.append(slot)
        self.I.extend([b, b + 1, b + 2, b, b + 2, b + 3])
        if two:
            self.quad(p[::-1], slot)

    def box(self, x0, y0, z0, x1, y1, z1, slot, bottom=True, top=True):
        self.quad([(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)], slot)
        self.quad([(x0, y0, z1), (x0, y1, z1), (x0, y1, z0), (x0, y0, z0)], slot)
        self.quad([(x0, y0, z0), (x0, y1, z0), (x1, y1, z0), (x1, y0, z0)], slot)
        self.quad([(x1, y0, z1), (x1, y1, z1), (x0, y1, z1), (x0, y0, z1)], slot)
        if bottom: self.quad([(x0, y0, z1), (x0, y0, z0), (x1, y0, z0), (x1, y0, z1)], slot)
        if top: self.quad([(x0, y1, z0), (x0, y1, z1), (x1, y1, z1), (x1, y1, z0)], slot)

    def part(self, S_bone, joint, name, kind, slots):
        inv = np.linalg.inv(S_bone)
        V = np.array(self.V, float); N = np.array(self.N, float)
        Vb = (inv[:3, :3] @ V.T).T + inv[:3, 3]
        Nb = (inv[:3, :3] @ N.T).T
        Nb /= np.linalg.norm(Nb, axis=1)[:, None]
        J = np.zeros((len(Vb), 4), int); J[:, 0] = joint
        W = np.zeros((len(Vb), 4)); W[:, 0] = 1
        return dict(name=name, kind=kind, slots=slots, V=Vb, N=Nb, SL=np.array(self.SL), J=J, W=W, I=np.array(self.I))


def basket_parts(S_wrist, wp, scale, joint):
    """Корзина покупателя в левой руке (вид 5) и товар в ней (вид 6)"""
    k = 1.0 / scale
    side = 1.0 if wp[0] >= 0 else -1.0
    cx, cz = wp[0] + side * 0.12 * k, wp[2] + 0.02 * k
    top = wp[1] - 0.17 * k
    hw, hl, hh, t = 0.125 * k, 0.20 * k, 0.19 * k, 0.008 * k
    x0, x1, z0, z1, y0 = cx - hw, cx + hw, cz - hl, cz + hl, top - hh
    B = Quads()
    for (ax, ay, az, bx, by, bz) in ((x0, y0, z0, x0 + t, top, z1), (x1 - t, y0, z0, x1, top, z1), (x0, y0, z0, x1, top, z0 + t), (x0, y0, z1 - t, x1, top, z1)):
        B.box(ax, ay, az, bx, by, bz, 0)
    B.box(x0, y0, z0, x1, y0 + t, z1, 0)
    B.box(x0 - t, top - 0.02 * k, z0 - t, x1 + t, top, z0, 1); B.box(x0 - t, top - 0.02 * k, z1, x1 + t, top, z1 + t, 1)      # кант
    hy = wp[1] - 0.035 * k                       # ручка-дуга через ширину
    for sx in (-1, 1):
        a = (cx + sx * hw, top, cz); b = (cx + sx * hw * 0.75, hy, cz)
        B.quad([(a[0], a[1], a[2] - 0.012 * k), (b[0], b[1], b[2] - 0.012 * k), (b[0], b[1], b[2] + 0.012 * k), (a[0], a[1], a[2] + 0.012 * k)], 1, two=True)
    B.quad([(cx - hw * 0.75, hy, cz - 0.012 * k), (cx + hw * 0.75, hy, cz - 0.012 * k), (cx + hw * 0.75, hy, cz + 0.012 * k), (cx - hw * 0.75, hy, cz + 0.012 * k)], 1, two=True)
    G = Quads()
    G.box(x0 + 0.02 * k, y0 + t, z0 + 0.02 * k, x1 - 0.02 * k, top - 0.07 * k, z1 - 0.02 * k, 0, bottom=False)
    G.box(cx - 0.085 * k, top - 0.07 * k, cz - 0.15 * k, cx - 0.01 * k, top + 0.05 * k, cz - 0.07 * k, 1, bottom=False)       # пакет молока
    G.box(cx + 0.01 * k, top - 0.07 * k, cz + 0.03 * k, cx + 0.09 * k, top - 0.01 * k, cz + 0.15 * k, 2, bottom=False)       # коробка
    return (B.part(S_wrist, joint, "basket", 5, [("Basket", np.array([0.78, 0.16, 0.14]), 0), ("Rim", np.array([0.2, 0.2, 0.22]), 0)]),
            G.part(S_wrist, joint, "basket_goods", 6, [("G1", np.array([0.85, 0.72, 0.35]), 0), ("G2", np.array([0.93, 0.94, 0.96]), 0), ("G3", np.array([0.35, 0.55, 0.80]), 0)]))


def scarf_part(S_head, c, r, joint, fc, fr):
    """Платок на голову (вид 7): эллипсоид поверх причёски с вырезом для лица, узел под подбородком и угол на спине"""
    Q = Quads()
    rx, ry, rz = r[0] * 1.07, r[1] * 1.05, r[2] * 1.07
    NL, NA = 9, 16

    def pt(i, j):
        th = np.pi * (0.02 + 0.60 * i / NL)              # от макушки вниз, до ушей (ниже платком служит сама причёска, её красит игра)
        ph = 2 * np.pi * j / NA
        return np.array([c[0] + rx * np.sin(th) * np.sin(ph), c[1] + 0.03 * ry + ry * np.cos(th), c[2] + rz * np.sin(th) * np.cos(ph)])

    for i in range(NL):
        for j in range(NA):
            a, b, d, e = pt(i, j), pt(i + 1, j), pt(i + 1, j + 1), pt(i, j + 1)
            m = (a + b + d + e) / 4
            if m[2] > fc[2] + 0.10 * fr[2] and m[1] < fc[1] + 0.70 * fr[1] and abs(m[0] - fc[0]) < 0.95 * fr[0]:
                continue                                 # лицо открыто
            Q.quad([a, b, d, e], 0, two=True)
    Q.box(fc[0] - 0.03, fc[1] - fr[1] * 1.38, fc[2] + fr[2] * 0.55, fc[0] + 0.03, fc[1] - fr[1] * 1.08, fc[2] + fr[2] * 0.85, 0)             # узел под подбородком
    Q.quad([(c[0] - rx * 0.8, c[1] - ry * 0.55, c[2] - rz * 0.82), (c[0], c[1] - ry * 2.05, c[2] - rz * 0.95), (c[0], c[1] - ry * 2.05, c[2] - rz * 0.95), (c[0] + rx * 0.8, c[1] - ry * 0.55, c[2] - rz * 0.82)], 0, two=True)
    return Q.part(S_head, joint, "scarf", 7, [("Scarf", np.array([0.75, 0.20, 0.25]), 0)])


def sit_clip(rig, idle):
    """Поза "сидит" из позы "стоит": таз опускается до высоты колен, бёдра поворачиваются вперёд, голени сдвигаются вперёд"""
    def jpos(name):
        i = rig.jnames.index(name)
        return (idle[0][i] @ np.linalg.inv(rig.ibm[i]))[:3, 3]
    out = idle.copy()
    hipL, kneeL = jpos("UpperLeg.L"), jpos("LowerLeg.L")
    thigh = float(np.linalg.norm(kneeL - hipL))
    dy = float(hipL[1] - kneeL[1])
    down = np.eye(4); down[1, 3] = -dy
    fwd = np.eye(4); fwd[2, 3] = thigh; fwd[1, 3] = -(dy - thigh) * 0.0
    Rx = np.eye(4); Rx[1, 1] = 0; Rx[1, 2] = 1; Rx[2, 1] = -1; Rx[2, 2] = 0        # поворот на -90 градусов вокруг X: вниз -> вперёд (+z)
    for i, name in enumerate(rig.jnames):
        if name.startswith("UpperLeg"):
            h = jpos(name)
            T0 = np.eye(4); T0[:3, 3] = -h
            T1 = np.eye(4); T1[:3, 3] = h
            M = down @ T1 @ Rx @ T0
        elif name.startswith(("LowerLeg", "Foot", "PT")):
            M = fwd
        elif name.startswith(("UpperArm", "LowerArm", "Wrist")):
            # руки чуть вперёд, на колени
            sh = jpos("UpperArm." + name[-1])
            a = -0.55
            Ra = np.eye(4); Ra[1, 1] = np.cos(a); Ra[1, 2] = -np.sin(a); Ra[2, 1] = np.sin(a); Ra[2, 2] = np.cos(a)
            T0 = np.eye(4); T0[:3, 3] = -sh
            T1 = np.eye(4); T1[:3, 3] = sh
            M = down @ T1 @ Ra @ T0
        else:
            M = down
        out[:, i] = np.einsum("ij,fjk->fik", M, idle[:, i])
    return out, dy


def build(pack):
    folder, names = PACKS[pack]
    print(f"== {pack}")
    rig = None
    keep = None
    remap = None
    parts = []
    clips = []
    scale = 1.0
    for ci, name in enumerate(names):
        g, buf = fetch(pack, name)
        r = Rig(g, buf)
        if rig is None:
            rig = r
            # кости пальцев и вспомогательные - на родителя
            def is_finger(n):
                return n.split(".")[0].rstrip("1234") in ("Index", "Middle", "Ring", "Pinky", "Thumb")
            jidx = {j: k for k, j in enumerate(r.joints)}
            target = []
            for k, j in enumerate(r.joints):
                t = k
                while is_finger(r.jnames[t]):
                    t = jidx[r.parent[r.joints[t]]]
                target.append(t)
            keep = sorted(set(target))
            new = {k: i for i, k in enumerate(keep)}
            remap = np.array([new[t] for t in target])
            # анимации
            ymax = 0.0
            for src, short, loop in CLIPS:
                fr, dur = bake_clip(r, g, buf, src)
                if loop:
                    fr = fr[:-1]
                clips.append([short, fr, loop, 0.0])
            ref_names = r.jnames
        else:
            assert r.jnames == ref_names, f"{name}: другой скелет"
            assert np.abs(r.ibm - rig.ibm).max() < 1e-4, f"{name}: другие матрицы привязки"
        nodes = g["nodes"]
        for n in nodes:
            if "mesh" not in n or n["name"] in SKIP_NODES:
                continue
            suffix = n["name"].split("_")[-1]
            if suffix not in KINDS:
                print("  пропуск узла", n["name"]); continue
            kind = KINDS[suffix]
            V, N, SL, JN, WT, I = [], [], [], [], [], []
            slots = []
            base = 0
            for p in g["meshes"][n["mesh"]]["primitives"]:
                mat = g["materials"][p["material"]]
                key = mat["name"]
                if key not in [s[0] for s in slots]:
                    col = srgb(mat.get("pbrMetallicRoughness", {}).get("baseColorFactor", [0.8, 0.8, 0.8, 1]))
                    slots.append((key, col, role_of(key, kind)))
                si = [s[0] for s in slots].index(key)
                P = acc(g, buf, p["attributes"]["POSITION"]).astype(float)
                Nn = acc(g, buf, p["attributes"]["NORMAL"]).astype(float)
                J = acc(g, buf, p["attributes"]["JOINTS_0"]).astype(int)
                W = acc(g, buf, p["attributes"]["WEIGHTS_0"]).astype(float)
                if W.dtype != float or p["attributes"]["WEIGHTS_0"] is None:
                    pass
                wa = g["accessors"][p["attributes"]["WEIGHTS_0"]]
                if wa["componentType"] == 5121: W = W / 255.0
                if wa["componentType"] == 5123: W = W / 65535.0
                idx = acc(g, buf, p["indices"])[:, 0].astype(int)
                # кости -> сокращённый набор, одинаковые складываем
                J2 = remap[J]
                Wn = np.zeros_like(W); Jn = np.zeros_like(J2)
                for v in range(len(P)):
                    d = {}
                    for jj, ww in zip(J2[v], W[v]):
                        if ww > 0: d[jj] = d.get(jj, 0) + ww
                    it = sorted(d.items(), key=lambda x: -x[1])[:4]
                    tot = sum(w for _, w in it) or 1.0
                    for q, (jj, ww) in enumerate(it):
                        Jn[v, q] = jj; Wn[v, q] = ww / tot
                V.append(P); N.append(Nn); SL.append(np.full(len(P), si)); JN.append(Jn); WT.append(Wn); I.append(idx + base)
                base += len(P)
            V = np.concatenate(V); N = np.concatenate(N); SL = np.concatenate(SL); JN = np.concatenate(JN); WT = np.concatenate(WT); I = np.concatenate(I)
            assert len(slots) <= 8, (n["name"], len(slots))
            assert len(V) < 65536
            parts.append(dict(name=f"{name}_{suffix}"[:23], kind=kind, slots=slots, V=V, N=N, SL=SL, J=JN, W=WT, I=I))
            print(f"  {n['name']:<16} вид {kind}  вершин {len(V):5d}  треугольников {len(I)//3:5d}  цвета: " + ", ".join(f"{s[0]}:{s[2]}" for s in slots))

    # рост: по позе "стоит"
    S0 = clips[0][1][0]
    top = 0.0
    for p in parts:
        if p["kind"] != 2: continue
        # кожа: вершины по самой тяжёлой кости
        Sv = S0[np.array(keep)][p["J"][:, 0]] if False else None
    full = clips[0][1][0]
    ymax = 0.0
    for p in parts:
        Sv = full[np.array(keep)[p["J"]]]                       # (n,4,4,4)
        pos = np.einsum("nq,nqij,nj->ni", p["W"], Sv[:, :, :3, :], np.concatenate([p["V"], np.ones((len(p["V"]), 1))], 1))
        if p["kind"] == 2 and "Punk" not in p["name"] and "Farmer" not in p["name"] and "Worker" not in p["name"]:
            ymax = max(ymax, pos[:, 1].max())
    scale = HEIGHT[pack] / ymax
    print(f"  рост в исходнике {ymax:.3f} м -> масштаб {scale:.3f}; костей {len(keep)} из {len(rig.joints)}")

    # скорость шага: когда стопа на земле, она едет назад со скоростью ходьбы
    walk = clips[1][1]
    fi = rig.jnames.index("Foot.L")
    bind = np.linalg.inv(rig.ibm[fi])[:, 3]
    fp = np.einsum("fij,j->fi", walk[:, fi], bind)[:, :3]
    n = len(fp)
    vel = (np.roll(fp, -1, 0) - fp) * FPS
    low = fp[:, 1] < fp[:, 1].min() + 0.03
    speed = float(np.abs(vel[low][:, [0, 2]]).max(0).mean() if low.sum() > 2 else 1.2) * scale
    hz = np.abs(vel[low]).mean(0)
    print(f"  ходьба: {n} кадров, скорость {speed:.2f} м/с, ось движения {'z' if hz[2] > hz[0] else 'x'}, знак {np.sign(vel[low][:, 2].mean()):+.0f}")
    clips[1][3] = speed
    root_i = rig.jnames.index("Hips")
    hb = np.linalg.inv(rig.ibm[root_i])[:, 3]
    hp = np.einsum("fij,j->fi", walk[:, root_i], hb)[:, :3]
    print(f"  таз при ходьбе: x {np.ptp(hp[:,0]):.3f} y {np.ptp(hp[:,1]):.3f} z {np.ptp(hp[:,2]):.3f} (должен оставаться на месте)")

    # пакет в правой руке
    wi = rig.jnames.index("Wrist.R")
    Sw = clips[0][1][0][wi]
    wp = (Sw @ np.linalg.inv(rig.ibm[wi]))[:3, 3]
    Vb, Nb, SLb, Ib = bag_part(Sw, wp, scale)
    Jb = np.zeros((len(Vb), 4), int); Jb[:, 0] = remap[wi]
    Wb = np.zeros((len(Vb), 4)); Wb[:, 0] = 1
    parts.append(dict(name="bag", kind=4, slots=[("Bag", np.array([0.93, 0.93, 0.90]), 0), ("Goods", np.array([0.62, 0.30, 0.22]), 4)],
                      V=Vb, N=Nb, SL=SLb, J=Jb, W=Wb, I=Ib))

    # шаг 5.7: корзина в левой руке, платок, поза "сидит"
    wl = rig.jnames.index("Wrist.L")
    Sl = clips[0][1][0][wl]
    wpl = (Sl @ np.linalg.inv(rig.ibm[wl]))[:3, 3]
    parts.extend(basket_parts(Sl, wpl, scale, remap[wl]))
    hi = rig.jnames.index("Head")
    Sh = clips[0][1][0][hi]
    hjoint = (Sh @ np.linalg.inv(rig.ibm[hi]))[:3, 3]
    hp0 = next(p for p in parts if p["kind"] == 2)
    Sv = full[np.array(keep)[hp0["J"]]]
    hpos = np.einsum("nq,nqij,nj->ni", hp0["W"], Sv[:, :, :3, :], np.concatenate([hp0["V"], np.ones((len(hp0["V"]), 1))], 1))
    skin_slots = [k for k, sl in enumerate(hp0["slots"]) if sl[2] == 1]
    sel = np.isin(hp0["SL"], skin_slots) & (hpos[:, 1] > hjoint[1] + 0.02)
    lo, hi2 = hpos[sel].min(0), hpos[sel].max(0)
    hc, hr = (lo + hi2) / 2, (hi2 - lo) / 2
    hr[0] = min(hr[0], hr[2] * 0.95)                 # уши не считаем
    print(f"  голова: центр {np.round(hc * scale, 3)}, полуоси {np.round(hr * scale, 3)} м")
    if pack == "women":
        selA = hpos[:, 1] > hjoint[1] + 0.03                  # вся голова с причёской: платок должен её закрыть
        loA, hiA = hpos[selA].min(0), hpos[selA].max(0)
        ac, ar = (loA + hiA) / 2, (hiA - loA) / 2
        parts.append(scarf_part(Sh, ac, ar, remap[hi], hc, hr))
    sit, drop = sit_clip(rig, clips[0][1])
    clips.append(["sit", sit, True, 0.0])
    print(f"  сидя: таз ниже на {drop * scale:.2f} м")

    # --- запись
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, pack + ".ssk")
    with open(path, "wb") as f:
        f.write(b"SSK1")
        f.write(struct.pack("<IIIff", len(keep), len(clips), len(parts), scale, HEIGHT[pack]))
        for short, fr, loop, speed in clips:
            f.write(struct.pack("<16sfIIf", short.encode(), FPS, len(fr), 1 if loop else 0, speed))
            m = fr[:, keep, :3, :].astype("<f4")            # кадр x кость x 3 строки x 4
            f.write(m.tobytes())
        for p in parts:
            f.write(struct.pack("<24sIIII", p["name"].encode(), p["kind"], len(p["slots"]), len(p["V"]), len(p["I"])))
            for nm, col, role in p["slots"]:
                c = np.clip(np.round(np.asarray(col) * 255), 0, 255).astype(int)
                f.write(struct.pack("<BBBB", int(c[0]), int(c[1]), int(c[2]), role))
            f.write(p["V"].astype("<f4").tobytes())
            f.write(p["N"].astype("<f4").tobytes())
            f.write(p["SL"].astype("u1").tobytes())
            f.write(p["J"].astype("u1").tobytes())
            f.write(np.clip(np.round(p["W"] * 255), 0, 255).astype("u1").tobytes())
            f.write(p["I"].astype("<u2").tobytes())
    print(f"  -> {os.path.relpath(path, ROOT)}  {os.path.getsize(path)/1024:.0f} КБ, частей {len(parts)}, кадров {sum(len(c[1]) for c in clips)}")


if __name__ == "__main__":
    for pack in PACKS:
        build(pack)
