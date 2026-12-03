#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""ВНИМАНИЕ (шаг 5.33): деревья и кусты игры теперь делает tools/make_sketchfab.py; этот скрипт оставлен для истории, его файлы в игру не идут.

Деревья средней полосы России: берёза, липа, тополь, клён, рябина (шаг 5.9).

Откуда что берётся
  * каркас (ствол и ветки) и расположение листовых пластин - набор Quaternius
    "Ultimate Stylized Nature" (CC0), модели BirchTree_* и MapleTree_*;
    зеркало: https://github.com/agentkaerf/FreeModels
  * кора берёзы - из того же набора; кора остальных - наша фото-текстура assets/textures/bark.jpg;
  * листва рисуется здесь: вместо дюжины огромных "мультяшных" листьев на пластину - сотни мелких
    листьев нужной формы (берёзовый ромбик, липовое сердечко, тополиный треугольник, кленовая
    звезда, перистый лист рябины с гроздьями).

На выходе в assets/models:
  tree_a..tree_f.ssm      - полная модель (2.5-6 тыс. треугольников вместо 20 тыс. у прежних)
  tree_a_m..tree_f_m.ssm  - упрощённая (около 1 тыс.), дальше игра сама делает плоский заменитель
  tree_bark_birch.jpg, tree_bark.jpg, tree_leaf_*.png

Запуск:  cd tools && python3 make_trees.py
"""
import json, math, os, random, sys, urllib.parse, urllib.request
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import scipy.sparse as sp
import scipy.sparse.csgraph as cg
import make_models as mm

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "assets", "models")
TEXDIR = os.path.join(HERE, "..", "assets", "textures")
CACHE = os.path.join(HERE, ".cache", "qn")
BASE = "https://raw.githubusercontent.com/agentkaerf/FreeModels/main/Ultimate Stylized Nature - May 2022/glTF/"

# имя -> исходник, масштаб, сжатие по ширине, растяжение по высоте, листва, кора, размер пластины, доля пластин вдали
TREES = {
    "tree_a": dict(src="BirchTree_2", h=10.5, wide=1.15, leaf="birch", bark="birch", card=1.25, sink=0.10),
    "tree_b": dict(src="BirchTree_3", h=11.0, wide=1.30, leaf="lime", bark="dark", card=1.30, sink=0.0, thin=0.75),
    "tree_c": dict(src="BirchTree_1", h=15.0, wide=0.62, leaf="poplar", bark="grey", card=1.45, sink=0.0, fill=True),
    "tree_d": dict(src="BirchTree_5", h=9.5, wide=1.05, leaf="birch", bark="birch", card=1.25, sink=0.10),
    "tree_e": dict(src="MapleTree_3", h=10.5, wide=0.70, leaf="maple", bark="dark", card=1.15, sink=0.0, thin=0.7),
    "tree_f": dict(src="BirchTree_4", h=5.6, wide=1.15, leaf="rowan", bark="grey", card=1.30, sink=0.0, thin=0.6),
}


def fetch(name):
    os.makedirs(CACHE, exist_ok=True)
    p = os.path.join(CACHE, name)
    if not os.path.exists(p):
        req = urllib.request.Request(BASE.replace(" ", "%20") + urllib.parse.quote(name), headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=120) as r, open(p, "wb") as f:
            f.write(r.read())
    return p


def load_gltf(stem):
    g = json.load(open(fetch(stem + ".gltf")))
    buf = open(fetch(g["buffers"][0]["uri"]), "rb").read()

    def acc(i):
        a = g["accessors"][i]; bv = g["bufferViews"][a["bufferView"]]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[a["type"]]
        dt = {5126: np.float32, 5123: np.uint16, 5125: np.uint32, 5121: np.uint8}[a["componentType"]]
        off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        arr = np.frombuffer(buf, dt, a["count"] * n, off)
        return arr.reshape(-1, n) if n > 1 else arr

    out = {}
    for m in g["meshes"]:
        for p in m["primitives"]:
            nm = g["materials"][p["material"]]["name"]
            key = "leaves" if "Leaves" in nm else "bark"
            out[key] = dict(pos=acc(p["attributes"]["POSITION"]).astype(np.float64), nrm=acc(p["attributes"]["NORMAL"]).astype(np.float64),
                            uv=acc(p["attributes"]["TEXCOORD_0"]).astype(np.float64), idx=acc(p["indices"]).reshape(-1, 3).astype(np.int64))
    return out


def components(pos, idx):
    key = np.round(pos * 2000).astype(np.int64)
    _, inv = np.unique(key, axis=0, return_inverse=True)
    inv = inv.ravel()
    I = inv[idx]
    n = int(inv.max()) + 1
    A = sp.coo_matrix((np.ones(len(I) * 2), (np.r_[I[:, 0], I[:, 1]], np.r_[I[:, 1], I[:, 2]])), shape=(n, n))
    _, lab = cg.connected_components(A, directed=False)
    return lab[I[:, 0]]


def part(pos, nrm, uv, idx, tex, flags, name):
    return dict(pos=np.asarray(pos, np.float32), nrm=np.asarray(nrm, np.float32), uv=np.asarray(uv, np.float32), idx=np.asarray(idx, np.int64), tex=tex, flags=flags, name=name)


def simplify(pos, nrm, uv, idx, target):
    """Упрощение коры: pyfqmr, UV и нормали берём у ближайшей исходной вершины."""
    import pyfqmr
    from scipy.spatial import cKDTree
    key = np.round(pos * 2000).astype(np.int64)
    uq, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    inv = inv.ravel()
    s = pyfqmr.Simplify()
    s.setMesh(pos[first], inv[idx])
    s.simplify_mesh(target_count=target, aggressiveness=6, preserve_border=False, verbose=False)
    v, f, _ = s.getMesh()
    if len(f) == 0:
        return pos, nrm, uv, idx
    _, near = cKDTree(pos).query(v)
    return v, nrm[near], uv[near], f.astype(np.int64)


def build(name, cfg):
    src = load_gltf(cfg["src"])
    bark, leaves = src["bark"], src["leaves"]
    # ствол в начало координат
    low = bark["pos"][bark["pos"][:, 1] < bark["pos"][:, 1].min() + 0.25]
    c0 = np.array([low[:, 0].mean(), bark["pos"][:, 1].min(), low[:, 2].mean()])
    H0 = max(bark["pos"][:, 1].max(), leaves["pos"][:, 1].max()) - c0[1]
    sy = cfg["h"] / H0
    sx = sy * cfg["wide"]
    S = np.array([sx, sy, sx])

    def tf(p):
        return (p - c0) * S

    bp = tf(bark["pos"])
    # стволы в наборе по-мультяшному толстые: сжимаем ствол (кусок сетки, стоящий на земле) к его оси
    thin = cfg.get("thin", 0.62)
    blab0 = components(bark["pos"], bark["idx"])
    lowest = int(np.argmin(bark["pos"][:, 1]))
    tri_of = np.where((bark["idx"] == lowest).any(1))[0]
    if len(tri_of):
        tv = np.unique(bark["idx"][blab0 == blab0[tri_of[0]]])
        # вершины-двойники (швы UV) двигаем вместе
        key = np.round(bark["pos"] * 2000).astype(np.int64)
        _, inv = np.unique(key, axis=0, return_inverse=True); inv = inv.ravel()
        tv = np.where(np.isin(inv, inv[tv]))[0]
        ys = bp[tv, 1]
        bins = np.linspace(ys.min(), ys.max() + 1e-6, 15)
        bi = np.clip(np.digitize(ys, bins) - 1, 0, 13)
        cen = np.zeros((14, 2)); ok = np.zeros(14, bool)
        for b in range(14):
            m = bi == b
            if m.any(): cen[b] = bp[tv[m]][:, [0, 2]].mean(0); ok[b] = True
        for b in range(14):
            if not ok[b]: cen[b] = cen[np.where(ok)[0][np.argmin(np.abs(np.where(ok)[0] - b))]]
        mid_y = (bins[:-1] + bins[1:]) / 2
        cx = np.interp(ys, mid_y, cen[:, 0]); cz = np.interp(ys, mid_y, cen[:, 1])
        k = thin + (1 - thin) * np.clip((ys - ys.min()) / max(ys.max() - ys.min(), 1e-6), 0, 1) ** 2 * 0.5
        bp[tv, 0] = cx + (bp[tv, 0] - cx) * k
        bp[tv, 2] = cz + (bp[tv, 2] - cz) * k
    bn = bark["nrm"] / S
    bn /= np.maximum(np.linalg.norm(bn, axis=1, keepdims=True), 1e-9)
    buv = bark["uv"].copy()
    bark_tex = {"birch": "tree_bark_birch.jpg", "dark": "tree_bark.jpg", "grey": "tree_bark_grey.jpg"}[cfg["bark"]]
    if cfg["bark"] != "birch":
        buv *= np.array([0.5, 0.5])

    # --- листва: каждая пластина - четырёхугольник, растягиваем вокруг центра и чуть "утапливаем" к стволу
    lp = tf(leaves["pos"])
    lab = components(leaves["pos"], leaves["idx"])
    ncomp = int(lab.max()) + 1
    crown_c = np.array([0.0, lp[:, 1].mean(), 0.0])
    rng = np.random.RandomState(abs(hash(name)) % 100000)
    L_pos = []; L_uv = []; L_idx = []; L_keep = []; base = 0
    order = rng.permutation(ncomp)
    extra = []
    for ci in order:
        tris = leaves["idx"][lab == ci]
        vid = np.unique(tris)
        P = lp[vid]
        cen = P.mean(0)
        P2 = cen + (P - cen) * cfg["card"] * rng.uniform(0.85, 1.2)
        if cfg["sink"] > 0:
            P2 += (crown_c - cen) * cfg["sink"] * np.array([1, 0, 1])
        remap = {int(v): i for i, v in enumerate(vid)}
        L_pos.append(P2); L_uv.append(leaves["uv"][vid])
        L_idx.append(np.array([[remap[int(a)] for a in t] for t in tris]) + base)
        L_keep.append(np.full(len(tris), len(L_keep)))
        base += len(vid)
        if cfg.get("fill") and rng.rand() < 0.55:        # тополь: крона плотная почти от земли - добавляем пластины вдоль ствола
            q = cen.copy(); q[1] = rng.uniform(0.22, 0.95) * cfg["h"]
            k = 1.0 - 0.55 * (q[1] / cfg["h"])
            a = rng.uniform(0, 6.283)
            q[0] = math.cos(a) * rng.uniform(0.3, 1.25) * k; q[2] = math.sin(a) * rng.uniform(0.3, 1.25) * k
            extra.append((P2 - cen, q, leaves["uv"][vid], np.array([[remap[int(a_)] for a_ in t] for t in tris])))
    for d, q, uv, ti in extra:
        L_pos.append(q + d); L_uv.append(uv); L_idx.append(ti + base); L_keep.append(np.full(len(ti), len(L_keep)))
        base += len(d)
    LP = np.concatenate(L_pos); LUV = np.concatenate(L_uv); LI = np.concatenate(L_idx); LK = np.concatenate(L_keep)
    # "пухлые" нормали: от центра кроны наружу и вверх - крона освещается как целое, а не как набор карточек
    crown_c = np.array([0.0, LP[:, 1].min() * 0.55 + LP[:, 1].max() * 0.45, 0.0])
    LN = (LP - crown_c) * np.array([1.0, 0.8, 1.0]) + np.array([0, 0.9, 0])
    LN /= np.maximum(np.linalg.norm(LN, axis=1, keepdims=True), 1e-9)
    leaf_tex = "tree_leaf_%s.png" % cfg["leaf"]
    FL = mm.F_ALPHA | mm.F_TWOSIDED | mm.F_FOLIAGE

    full = [part(bp, bn, buv, bark["idx"], bark_tex, 0, name), part(LP, LN, LUV, LI, leaf_tex, FL, name)]
    t_full, _ = mm.write_ssm(os.path.join(OUT, name + ".ssm"), full)

    # --- упрощённая: только ствол и толстые ветки, листовых пластин меньше, но они крупнее
    blab = components(bark["pos"], bark["idx"])
    keep_t = np.zeros(len(bark["idx"]), bool)
    for ci in range(int(blab.max()) + 1):
        m = blab == ci
        P = bp[np.unique(bark["idx"][m])]
        if np.linalg.norm(P.max(0) - P.min(0)) > 0.22 * cfg["h"]:
            keep_t |= m
    if keep_t.sum() < 50:
        keep_t[:] = True
    mv, mn, muv, mi = simplify(bp, bn, buv, bark["idx"][keep_t], 380)
    nq = int(LK.max()) + 1
    sel = np.arange(nq) % 4 == 0
    msk = sel[LK]
    used = np.unique(LI[msk])
    rm = -np.ones(len(LP), np.int64); rm[used] = np.arange(len(used))
    MP = LP[used].copy()
    # растягиваем оставшиеся пластины вокруг их центров
    for qi in np.where(sel)[0]:
        vv = np.unique(LI[LK == qi]); loc = rm[vv]
        cen = MP[loc].mean(0)
        MP[loc] = cen + (MP[loc] - cen) * 1.75
    mid = [part(mv, mn, muv, mi, bark_tex, 0, name), part(MP, LN[used], LUV[used], rm[LI[msk]], leaf_tex, FL, name)]
    t_mid, _ = mm.write_ssm(os.path.join(OUT, name + "_m.ssm"), mid)
    ext = np.abs(np.concatenate([bp, LP])[:, [0, 2]]).max()
    print("%-7s %-12s высота %.1f м, крона %.1f м: %d / %d треугольников" % (name, cfg["src"], cfg["h"], ext * 2, t_full, t_mid))


# ------------------------------------------------------------------ текстуры листвы
def leaf_poly(kind, rnd):
    """Контур листа в единицах длины листа: черешок в (0,0), кончик в (1,0)."""
    pts = []
    if kind == "birch":          # ромбически-яйцевидный с острым кончиком и зубчиками
        prof = [(0.0, 0.0), (0.08, 0.20), (0.22, 0.36), (0.38, 0.40), (0.55, 0.31), (0.75, 0.17), (0.9, 0.07), (1.0, 0.0)]
    elif kind == "lime":         # сердечко
        prof = [(0.0, 0.0), (-0.06, 0.16), (0.0, 0.34), (0.16, 0.46), (0.36, 0.47), (0.56, 0.38), (0.74, 0.24), (0.9, 0.09), (1.0, 0.0)]
    elif kind == "poplar":       # треугольно-дельтовидный
        prof = [(0.0, 0.0), (0.0, 0.26), (0.08, 0.44), (0.24, 0.45), (0.45, 0.33), (0.68, 0.19), (0.88, 0.07), (1.0, 0.0)]
    elif kind == "maple":        # пять острых лопастей
        prof = [(0.0, 0.0), (0.02, 0.10), (-0.10, 0.36), (0.10, 0.27), (0.14, 0.50), (0.36, 0.56), (0.38, 0.34), (0.56, 0.42), (0.66, 0.30),
                (0.62, 0.17), (0.80, 0.15), (1.0, 0.0)]
    else:                        # листочек рябины - узкий
        prof = [(0.0, 0.0), (0.12, 0.13), (0.4, 0.17), (0.7, 0.13), (0.9, 0.06), (1.0, 0.0)]
    up = [(x, y * rnd.uniform(0.92, 1.08)) for x, y in prof]
    if kind in ("birch", "poplar", "lime"):         # зубчики
        fine = []
        for i in range(len(up) - 1):
            (x0, y0), (x1, y1) = up[i], up[i + 1]
            fine.append((x0, y0))
            if 0 < i < len(up) - 2:
                fine.append(((x0 + x1) / 2, (y0 + y1) / 2 * 0.93))
        fine.append(up[-1]); up = fine
    pts = up + [(x, -y) for x, y in reversed(up[1:-1])]
    return pts


def make_leaf_tex(kind, path, seed, size=512):
    SS = 2
    W = size * SS
    rnd = random.Random(seed)
    base = {"birch": (92, 124, 54), "lime": (64, 100, 44), "poplar": (60, 96, 48), "maple": (72, 108, 44), "rowan": (68, 104, 46)}[kind]
    n_leaf = {"birch": 190, "lime": 120, "poplar": 150, "maple": 80, "rowan": 0}[kind]
    leaf_len = {"birch": 0.085, "lime": 0.115, "poplar": 0.10, "maple": 0.15, "rowan": 0.05}[kind] * W
    img = Image.new("RGBA", (W, W), (int(base[0] * 0.8), int(base[1] * 0.8), int(base[2] * 0.8), 0))      # фон цвета листвы: без светлой каймы на краях
    d = ImageDraw.Draw(img)
    cx = cy = W / 2
    twig = (84, 62, 44, 255)

    def col(depth):
        k = (0.62 + 0.38 * depth) * rnd.uniform(0.86, 1.12)
        hue = rnd.uniform(-1, 1)
        r = base[0] * k * (1 + 0.10 * hue); g = base[1] * k; b = base[2] * k * (1 - 0.12 * hue)
        g = max(g, r * 0.97, b * 1.3)
        return (int(min(255, r)), int(min(255, g)), int(min(255, b)), 255)

    def draw_leaf(x, y, ang, L, depth, k=None):
        k = k or kind
        c = col(depth)
        ca, sa = math.cos(ang), math.sin(ang)
        pts = [(x + (px * ca - py * sa) * L, y + (px * sa + py * ca) * L) for px, py in leaf_poly(k, rnd)]
        d.polygon(pts, fill=c)
        # половинка листа чуть светлее (свет скользит), жилка темнее
        half = [(x, y)] + [p for p in pts[1:len(pts) // 2 + 1]]
        if len(half) > 2:
            d.polygon(half, fill=(min(255, int(c[0] * 1.10)), min(255, int(c[1] * 1.09)), min(255, int(c[2] * 1.06)), 255))
        tip = (x + ca * L, y + sa * L)
        vein = (int(c[0] * 0.80), int(c[1] * 0.84), int(c[2] * 0.78), 255)
        d.line([(x, y), tip], fill=vein, width=max(1, int(L * 0.035)))
        if L > 40:
            for t in (0.3, 0.5, 0.7):
                bx, by = x + ca * L * t, y + sa * L * t
                for sgn in (-1, 1):
                    a2 = ang + sgn * 0.85
                    ll = L * 0.26 * (1 - t * 0.6)
                    d.line([(bx, by), (bx + math.cos(a2) * ll, by + math.sin(a2) * ll)], fill=vein, width=max(1, int(L * 0.02)))

    # веточки
    twigs = []
    for i in range(7):
        a = rnd.uniform(0, 6.283); r = rnd.uniform(0.25, 0.44) * W
        x1, y1 = cx + math.cos(a) * r, cy + math.sin(a) * r
        d.line([(cx, cy), (x1, y1)], fill=twig, width=max(2, int(W * 0.006)))
        twigs.append((a, r))
        for j in range(3):
            t = rnd.uniform(0.35, 0.9); a2 = a + rnd.uniform(-0.9, 0.9); r2 = rnd.uniform(0.08, 0.18) * W
            bx, by = cx + math.cos(a) * r * t, cy + math.sin(a) * r * t
            d.line([(bx, by), (bx + math.cos(a2) * r2, by + math.sin(a2) * r2)], fill=twig, width=max(1, int(W * 0.004)))
    if kind == "rowan":
        # перистые листья: стержень и 11-15 узких листочков попарно
        for i in range(64):
            depth = i / 63.0
            a = rnd.uniform(0, 6.283); r = rnd.uniform(0.0, 0.30) * W
            x0, y0 = cx + math.cos(a) * r, cy + math.sin(a) * r
            a2 = a + rnd.uniform(-1.0, 1.0)
            Ls = rnd.uniform(0.15, 0.22) * W
            x1, y1 = x0 + math.cos(a2) * Ls, y0 + math.sin(a2) * Ls
            d.line([(x0, y0), (x1, y1)], fill=(70, 98, 44, 255), width=max(2, int(W * 0.004)))
            npair = rnd.randint(5, 7)
            for j in range(npair):
                t = 0.18 + 0.78 * j / npair
                bx, by = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
                for sgn in (-1, 1):
                    draw_leaf(bx, by, a2 + sgn * rnd.uniform(0.85, 1.1), leaf_len * rnd.uniform(0.85, 1.1), depth)
            draw_leaf(x1, y1, a2, leaf_len, depth)
        # гроздья: тёмно-красные, чтобы зимой остались на ветках
        for i in range(4):
            a = rnd.uniform(0, 6.283); r = rnd.uniform(0.08, 0.36) * W
            bx, by = cx + math.cos(a) * r, cy + math.sin(a) * r
            for j in range(11):
                ox, oy = rnd.gauss(0, W * 0.016), rnd.gauss(0, W * 0.016)
                rr = W * 0.0075
                cr = rnd.choice([(150, 34, 20, 255), (138, 28, 18, 255), (160, 44, 22, 255)])
                d.ellipse([bx + ox - rr, by + oy - rr, bx + ox + rr, by + oy + rr], fill=cr)
    else:
        for i in range(n_leaf):
            depth = i / float(n_leaf - 1)
            # распределение: гуще к середине, край неровный
            a = rnd.uniform(0, 6.283)
            r = (rnd.random() ** 0.62) * (0.40 + 0.05 * math.sin(a * 3 + seed) + 0.03 * math.sin(a * 7)) * W
            x, y = cx + math.cos(a) * r, cy + math.sin(a) * r
            ang = a + rnd.uniform(-1.3, 1.3)
            draw_leaf(x, y, ang, leaf_len * rnd.uniform(0.75, 1.2), depth)
    # уменьшаем по каналам с предумножением на прозрачность, потом делим обратно: цвет на краях не "плывёт"
    arr = np.asarray(img).astype(np.float32) / 255.0
    pm = np.dstack([arr[..., :3] * arr[..., 3:4], arr[..., 3:4]])
    sm = pm.reshape(size, SS, size, SS, 4).mean((1, 3))
    al = sm[..., 3:4]
    bg = np.array([base[0], base[1], base[2]], np.float32) / 255.0 * 0.8
    rgb = np.where(al > 0.01, sm[..., :3] / np.maximum(al, 0.01), bg)
    a8 = np.where(al[..., 0] > 0.45, 255, 0).astype(np.uint8)
    out = np.dstack([np.clip(rgb * 255, 0, 255).astype(np.uint8), a8])
    Image.fromarray(out, "RGBA").save(path, optimize=True)


def make_bark():
    # берёза: белая кора с чёрными чечевичками из набора, плюс немного фактуры настоящей коры
    b = Image.open(fetch("BirchTree_Bark.jpg")).convert("RGB").resize((512, 512), Image.LANCZOS)
    photo = Image.open(os.path.join(TEXDIR, "bark.jpg")).convert("L").resize((512, 512), Image.LANCZOS)
    ba = np.asarray(b).astype(np.float32) / 255.0
    ph = np.asarray(photo).astype(np.float32) / 255.0
    ph = (ph - ph.mean()) * 0.55
    lum = ba.mean(2, keepdims=True)
    white = np.clip(lum * 1.22 + 0.06, 0, 1)                       # светлее и без розового оттенка
    out = np.where(lum > 0.42, white * np.array([0.96, 0.95, 0.91]), ba * 0.75)
    out = np.clip(out + ph[..., None] * 0.35, 0, 1)
    Image.fromarray((out * 255).astype(np.uint8)).save(os.path.join(OUT, "tree_bark_birch.jpg"), quality=86)
    p = Image.open(os.path.join(TEXDIR, "bark.jpg")).convert("RGB").resize((512, 512), Image.LANCZOS)
    pa = np.asarray(p).astype(np.float32)
    Image.fromarray(np.clip(pa * np.array([0.80, 0.76, 0.72]), 0, 255).astype(np.uint8)).save(os.path.join(OUT, "tree_bark.jpg"), quality=86)
    g = pa.mean(2, keepdims=True)
    grey = np.clip((pa * 0.35 + g * 0.65) * np.array([1.02, 1.04, 0.98]) * 1.08, 0, 255)       # тополь, рябина: серо-зеленоватая
    Image.fromarray(grey.astype(np.uint8)).save(os.path.join(OUT, "tree_bark_grey.jpg"), quality=86)


def make_grass_tex(path, size=256):
    """Пучки травы для "крестиков" (две скрещённые пластины). Слева - просто трава, справа - с одуванчиками и клевером.
    Цвета стеблей берём из текстуры газона (assets/textures/grass.jpg), чтобы пучки сливались с землёй."""
    SS = 3
    ground = np.asarray(Image.open(os.path.join(TEXDIR, "grass.jpg")).convert("RGB")).reshape(-1, 3)
    rnd = random.Random(5)
    W, H = size * 2 * SS, size * SS
    mean = ground.mean(0)
    img = Image.new("RGBA", (W, H), (int(mean[0]), int(mean[1]), int(mean[2]), 0))
    d = ImageDraw.Draw(img)
    for half in range(2):
        x0 = half * size * SS
        blades = []
        for i in range(150):
            bx = x0 + rnd.uniform(0.06, 0.94) * size * SS
            hgt = rnd.uniform(0.25, 0.95) ** 1.3 * H * (0.55 + 0.45 * math.sin(math.pi * (bx - x0) / (size * SS)))
            lean = rnd.gauss(0, 0.22)
            c = ground[rnd.randrange(len(ground))].astype(np.float32)
            blades.append((hgt, bx, lean, c))
        blades.sort(key=lambda b: -b[0])              # высокие - позади
        for hgt, bx, lean, c in blades:
            wb = rnd.uniform(0.012, 0.022) * size * SS
            k = rnd.uniform(0.9, 1.2)
            n = 7
            L = []; R = []
            for j in range(n + 1):
                t = j / n
                x = bx + lean * hgt * t * t
                y = H - 1 - hgt * t
                w = wb * (1 - t) ** 0.8
                L.append((x - w, y)); R.append((x + w, y))
                if j > 0:
                    sh = 0.60 + 0.45 * t                 # у земли темнее
                    col = tuple(int(min(255, v * k * sh)) for v in c) + (255,)
                    d.polygon([L[j - 1], R[j - 1], R[j], L[j]], fill=col)
        if half == 1:
            for i in range(5):                          # одуванчики
                fx = x0 + rnd.uniform(0.15, 0.85) * size * SS; fy = H - rnd.uniform(0.35, 0.8) * H
                d.line([(fx, H), (fx, fy)], fill=(96, 120, 52, 255), width=SS * 2)
                r = rnd.uniform(0.028, 0.04) * size * SS
                d.ellipse([fx - r, fy - r * 0.7, fx + r, fy + r * 0.7], fill=(236, 196, 30, 255))
                d.ellipse([fx - r * 0.5, fy - r * 0.35, fx + r * 0.5, fy + r * 0.35], fill=(246, 216, 60, 255))
            for i in range(4):                          # клевер
                fx = x0 + rnd.uniform(0.1, 0.9) * size * SS; fy = H - rnd.uniform(0.2, 0.5) * H
                d.line([(fx, H), (fx, fy)], fill=(84, 108, 50, 255), width=SS * 2)
                r = rnd.uniform(0.02, 0.028) * size * SS
                d.ellipse([fx - r, fy - r, fx + r, fy + r], fill=(226, 214, 224, 255))
    arr = np.asarray(img).astype(np.float32) / 255.0
    pm = np.dstack([arr[..., :3] * arr[..., 3:4], arr[..., 3:4]])
    sm = pm.reshape(size, SS, size * 2, SS, 4).mean((1, 3))
    al = sm[..., 3:4]
    rgb = np.where(al > 0.01, sm[..., :3] / np.maximum(al, 0.01), mean / 255.0)
    a8 = np.clip(al[..., 0] * 255 * 1.5, 0, 255).astype(np.uint8)
    Image.fromarray(np.dstack([np.clip(rgb * 255, 0, 255).astype(np.uint8), a8]), "RGBA").save(path, optimize=True)


def main():
    make_bark()
    make_grass_tex(os.path.join(OUT, "grass_tuft.png"))
    for i, k in enumerate(("birch", "lime", "poplar", "maple", "rowan")):
        make_leaf_tex(k, os.path.join(OUT, "tree_leaf_%s.png" % k), 11 + i * 7)
    for name, cfg in TREES.items():
        build(name, cfg)
    # прежние тропические деревья больше не нужны
    for f in os.listdir(OUT):
        if f.startswith(("island_tree_", "jacaranda_tree_")):
            os.remove(os.path.join(OUT, f))


if __name__ == "__main__":
    main()
