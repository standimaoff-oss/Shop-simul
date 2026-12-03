#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""ShopSim, шаг 5.8: машины, грузовики и автобус из свободной библиотеки Grab3D (https://grab3d.com, CC0 1.0).

  python3 make_vehicles.py            - скачать (в tools/.cache/g3d) и собрать все машины из списка VEH
  python3 make_vehicles.py sedan bus  - только названные

Что делает с каждой моделью (.glb, 16-35 тыс. треугольников, колёса и стёкла отдельными узлами):
  * три уровня детализации: v_<имя>.ssm - исходная сетка (рядом с игроком), _l1 - ~1400 треугольников, _l2 - ~260;
    упрощение - pyfqmr (quadric error), цвет каждой грани берётся с ближайшей грани исходной модели;
  * колёса передней и задней оси - отдельные модели v_<имя>_wheel / _wheelr, в игре они крутятся
    (в _l1 и _l2 колёса вшиты в кузов);
  * одноцветные материалы собраны в маленькую палитру v_<имя>_p.png, текстура кузова - v_<имя>_b.png (512 px);
  * перекраска: «заводской» цвет модели заменяется на несколько цветов - это только другие текстуры
    (v_<имя>_b__<цвет>.png), сетка общая;
  * пишет assets/models/cars.txt (и строку автобуса для маршрута; салон автобуса - tools/make_bus.py).
"""
import colorsys, io, json, os, struct, sys, urllib.request
import numpy as np
from PIL import Image
from scipy.spatial import cKDTree
import math
import pyfqmr
import make_models as mm
import make_street as ms

CACHE = os.path.join(mm.HERE, ".cache", "g3d")
OUT = mm.OUT
UA = "Mozilla/5.0 (ShopSimBuilder/0.6)"

WHITE, SILVER, GREY, BLACK = (236, 237, 238), (172, 176, 182), (104, 108, 114), (30, 31, 34)
BLUE, RED, BEIGE, GREEN, CHERRY, SKY, SAND, ORANGE = (36, 62, 120), (160, 30, 32), (188, 172, 142), (46, 84, 62), (104, 24, 38), (104, 150, 196), (206, 190, 150), (214, 110, 34)
YELLOW = (240, 190, 40)
KEEP = None      # оставить родной цвет

# имя -> (файл Grab3D, масштаб, [(цвет, rgb|None, вес в потоке)], свойства)
#   park: вес среди припаркованных (0 = не паркуется), speed: множитель скорости
VEH = {
    "lada":    ("1980s-sedan", 0.93, [("white", WHITE, 9), ("beige", BEIGE, 6), ("cherry", CHERRY, 5), ("blue", KEEP, 4), ("green", GREEN, 4)], dict(park=1.3)),
    "hatch80": ("1980s-hatchback", 0.98, [("white", WHITE, 5), ("red", RED, 4), ("silver", SILVER, 4)], dict(park=1.2)),
    "sedan90": ("1990s-sedan", 0.97, [("silver", SILVER, 7), ("black", BLACK, 5), ("white", WHITE, 5), ("own", KEEP, 3)], dict(park=1.0)),
    "hatch90": ("1990s-hatchback", 1.0, [("silver", SILVER, 5), ("sky", SKY, 3), ("white", WHITE, 4)], dict(park=1.0)),
    "wagon90": ("1990s-station-wagon", 0.96, [("grey", GREY, 4), ("white", WHITE, 3), ("green", GREEN, 2)], dict(park=1.0)),
    "jeep":    ("1990s-suv", 0.95, [("black", BLACK, 4), ("white", WHITE, 3), ("own", KEEP, 2)], dict(park=0.9)),
    "minivan": ("1990s-minivan", 1.0, [("silver", SILVER, 3), ("own", KEEP, 2)], dict(park=0.8)),
    "sedan":   ("sedan", 0.98, [("white", WHITE, 8), ("silver", SILVER, 7), ("black", BLACK, 6), ("blue", BLUE, 3)], dict(park=1.0)),
    "hatch":   ("hatchback", 1.0, [("white", WHITE, 5), ("red", RED, 4), ("own", KEEP, 2)], dict(park=1.0)),
    "suv":     ("suv", 0.98, [("black", BLACK, 5), ("white", WHITE, 5), ("grey", GREY, 4)], dict(park=1.0)),
    "wagon":   ("station-wagon", 0.98, [("silver", SILVER, 4), ("blue", BLUE, 2), ("white", WHITE, 3)], dict(park=1.0)),
    "compact": ("compact-car", 1.0, [("red", RED, 3), ("white", WHITE, 4), ("sky", SKY, 2)], dict(park=1.0)),
    "pickup":  ("pickup-truck", 0.95, [("white", WHITE, 2), ("grey", GREY, 2)], dict(park=0.5)),
    "taxi":    ("taxi", 0.97, [("own", KEEP, 6)], dict(park=0.15)),
    "police":  ("police-car", 0.97, [("own", KEEP, 1)], dict(park=0.0)),
    "van":     ("delivery-van", 0.93, [("white", WHITE, 5), ("own", KEEP, 1)], dict(park=0.5, speed=0.92)),
    "minibus": ("minibus", 0.93, [("white", WHITE, 4), ("yellow", YELLOW, 3)], dict(park=0.1, speed=0.9)),
    "truck":   ("delivery-truck", 0.86, [("white", WHITE, 4), ("own", KEEP, 2)], dict(park=0.15, speed=0.85)),
    "dump":    ("dump-truck", 0.78, [("orange", ORANGE, 2), ("own", KEEP, 1)], dict(park=0.0, speed=0.8)),
    "garbage": ("garbage-truck", 0.84, [("own", KEEP, 1)], dict(park=0.0, speed=0.75)),
    "ambul":   ("ambulance", 0.90, [("own", KEEP, 1)], dict(park=0.0, speed=1.05)),
    "fire":    ("fire-truck", 0.90, [("own", KEEP, 1)], dict(park=0.0, speed=0.95, weight_k=0.5)),
    "citybus": ("city-bus", 0.884, [("own", KEEP, 0), ("white", WHITE, 0)], dict(park=0.0, bus=True)),
}


def download(src):
    os.makedirs(CACHE, exist_ok=True)
    p = os.path.join(CACHE, src + ".glb")
    if not os.path.exists(p):
        for suffix in ("-light.glb", ".glb"):
            try:
                req = urllib.request.Request("https://grab3d.com/dl/%s/%s%s" % (src, src, suffix), headers={"User-Agent": UA})
                d = urllib.request.urlopen(req, timeout=120).read()
                if d[:4] == b"glTF":
                    open(p, "wb").write(d)
                    break
            except Exception:
                pass
    return p


class GLB(ms.G):
    def __init__(self, path):
        d = open(path, "rb").read()
        ln = struct.unpack("<I", d[12:16])[0]
        self.j = json.loads(d[20:20 + ln])
        self.bufs = [d[20 + ln + 8:]]
        self.dir = ""


def srgb(c):
    return tuple(int(round(255 * (max(0.0, min(1.0, x)) ** (1 / 2.2)))) for x in c[:3])


def weld(pos, nrm, uv, idx):
    key = np.round(np.column_stack([pos * 2e4, nrm * 50, uv * 4096])).astype(np.int64)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    return pos[first], nrm[first], uv[first], inv.reshape(-1)[idx]


def recolour_px(a, paint, target):
    """a - float RGB 0..255 (N,3); пиксели цвета paint -> target, с сохранением светотени"""
    ph, ps, pv = colorsys.rgb_to_hsv(*[x / 255 for x in paint])
    mx, mn = a.max(1), a.min(1)
    v = mx / 255
    s = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0)
    d = np.maximum(mx - mn, 1e-6)
    h = np.where(mx == a[:, 0], ((a[:, 1] - a[:, 2]) / d) % 6, np.where(mx == a[:, 1], (a[:, 2] - a[:, 0]) / d + 2, (a[:, 0] - a[:, 1]) / d + 4)) / 6
    dh = np.abs(((h - ph + 0.5) % 1) - 0.5)
    m = (dh < 0.075) & (s > max(0.12, ps * 0.35)) & (v > 0.12)
    ratio = (a[m] @ np.array([0.30, 0.59, 0.11])) / max(np.dot(paint, [0.30, 0.59, 0.11]), 1)
    out = a.copy()
    t = np.array(target, np.float64)
    out[m] = np.clip(t[None, :] * ratio[:, None] + np.maximum(ratio[:, None] - 1.0, 0) * 40, 0, 255)
    return out, float(m.mean())


def find_paint(tex, flats):
    """цвет кузова: одноцветный материал *paint*, иначе самый частый насыщенный цвет текстуры"""
    for name, c in flats:
        if "paint" in name:
            return c
    a = np.asarray(tex.resize((128, 128))).reshape(-1, 3).astype(np.float64)
    mx, mn = a.max(1), a.min(1)
    s = np.where(mx > 0, (mx - mn) / np.maximum(mx, 1), 0)
    sel = a[(s > 0.2) & (mx > 60)]
    if len(sel) < 400:
        return None
    q = (sel // 24).astype(np.int64)
    key = q[:, 0] * 10000 + q[:, 1] * 100 + q[:, 2]
    vals, cnt = np.unique(key, return_counts=True)
    k = vals[cnt.argmax()]
    return tuple(int(x) for x in sel[key == k].mean(0))


def cluster(P, F, cell):
    """упрощение склейкой вершин по сетке: грубо, но надёжно для несвязных сеток"""
    key = np.round(P / cell).astype(np.int64)
    _, inv = np.unique(key, axis=0, return_inverse=True)
    inv = inv.reshape(-1)
    n = inv.max() + 1
    v = np.zeros((n, 3)); c = np.zeros(n)
    np.add.at(v, inv, P); np.add.at(c, inv, 1)
    v /= c[:, None]
    f = inv[F]
    f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])]
    f = f[np.unique(np.sort(f, axis=1), axis=0, return_index=True)[1]]
    return v.astype(np.float32), f


def simplify(P, F, target):
    s = pyfqmr.Simplify()
    s.setMesh(P.astype(np.float64), F.astype(np.int32))
    s.simplify_mesh(target_count=target, aggressiveness=7, max_iterations=300, preserve_border=False, verbose=False)
    v, f, _ = s.getMesh()
    v, f = np.asarray(v, np.float32), np.asarray(f, np.int64)
    cell = 0.03
    while len(f) > target * 1.25 and cell < 0.8:      # несвязные куски quadric не берёт - добиваем склейкой по сетке
        v2, f2 = cluster(v, f, cell)
        if len(f2) <= target * 1.25 or cell * 1.25 >= 0.8:
            return v2, f2
        cell *= 1.25
    return v, f


def build(name, cfg):
    src, scale, colours, opt = cfg
    g = GLB(download(src))
    prims = g.walk(None)
    # --- материалы
    texs = {}        # номер картинки -> имя файла
    flats = []       # (имя материала, sRGB)
    mat_kind = {}
    for mi, m in enumerate(g.j["materials"]):
        pbr = m.get("pbrMetallicRoughness", {})
        nm = m.get("name", "").lower()
        if "baseColorTexture" in pbr and "tire" not in nm:
            src_i = g.j["textures"][pbr["baseColorTexture"]["index"]]["source"]
            mat_kind[mi] = ("tex", src_i)
            texs.setdefault(src_i, None)
        else:
            c = srgb(pbr.get("baseColorFactor", [1, 1, 1, 1]))
            if "tire" in nm: c = (24, 24, 26)
            if "glass" in nm: c = (34, 46, 62)
            if "light" in nm and "tail" not in nm and "marker" not in nm: c = (250, 244, 226)
            if "display" in nm: c = (255, 176, 40)
            mat_kind[mi] = ("flat", c, nm)
            flats.append((nm, c))
    # палитра
    ucol = []
    for nm, c in flats:
        if c not in ucol: ucol.append(c)
    paint_flat = [c for nm, c in flats if "paint" in nm or ("hubcap" in nm and any(k in nm for k in ("mint", "sky", "sage", "peach", "coral", "butter")) and False)]
    def cell_uv(c):
        i = ucol.index(c)
        return ((i % 8) + 0.5) / 8.0, ((i // 8) + 0.5) / 8.0
    images = {}
    for si in texs:
        im = g.j["images"][si]
        bv = g.j["bufferViews"][im["bufferView"]]
        images[si] = Image.open(io.BytesIO(g.bufs[0][bv.get("byteOffset", 0):bv.get("byteOffset", 0) + bv["byteLength"]])).convert("RGB")
    main_tex = max(images, key=lambda k: sum(len(p[5]) for p in prims if mat_kind[p[1]][0] == "tex" and mat_kind[p[1]][1] == k)) if images else None
    paint = find_paint(images[main_tex], flats) if main_tex is not None else (paint_flat[0] if paint_flat else None)
    tex_name = {}
    for k, si in enumerate(sorted(images)):
        tex_name[si] = "v_%s_b%s.png" % (name, "" if si == main_tex else str(k))
    pal_name = "v_%s_p.png" % name

    # --- геометрия по узлам
    allp = np.concatenate([p[2] for p in prims])
    wheels = {}
    for p in prims:
        if "_wheel_" in p[0]:
            wheels.setdefault(p[0], []).append(p)
    wc = {k: np.concatenate([q[2] for q in v]) for k, v in wheels.items()}
    centre = {k: (v.min(0) + v.max(0)) / 2 for k, v in wc.items()}
    zs = sorted(set(round(float(c[2]), 1) for c in centre.values()))
    zf, zr = max(zs), min(zs)
    front = [k for k, c in centre.items() if abs(c[2] - zf) < 0.15]
    rear = [k for k, c in centre.items() if abs(c[2] - zr) < 0.15]
    fl = max(front, key=lambda k: centre[k][0])
    rl = max(rear, key=lambda k: centre[k][0])
    spin = set(front + rear)
    z0 = (allp[:, 2].min() + allp[:, 2].max()) / 2
    y0 = allp[:, 1].min()
    off = np.array([0, y0, z0], np.float32)

    def conv(p, centre_at=None):
        nname, mat, pos, nrm, uv, idx = p
        k = mat_kind[mat]
        if k[0] == "tex":
            tex, uv2 = tex_name[k[1]], uv
        else:
            tex, uv2 = pal_name, np.tile(np.array(cell_uv(k[1]), np.float32), (len(pos), 1))
        o = off if centre_at is None else centre_at
        return dict(pos=((pos - o) * scale).astype(np.float32), nrm=nrm, uv=uv2.astype(np.float32), idx=idx.reshape(-1, 3), tex=tex, flags=0, name=nname)

    body = [conv(p) for p in prims if p[0] not in spin]
    full = [conv(p) for p in prims]

    def finish(parts):
        out = []
        for P in mm.merge_parts(parts):
            pos, nrm, uv, idx = weld(P["pos"], P["nrm"], P["uv"], P["idx"].reshape(-1))
            out.append(dict(pos=pos, nrm=nrm, uv=uv, idx=idx.reshape(-1, 3), tex=P["tex"], flags=0, name=name))
        return out

    t0, _ = mm.write_ssm(os.path.join(OUT, "v_%s.ssm" % name), finish(body))
    wheel_names = []
    wdim = []
    for tag, wn, ref in (("wheel", fl, None), ("wheelr", rl, fl)):
        c = centre[wn].astype(np.float32)
        parts = [conv(p, c) for p in wheels[wn]]
        if ref is not None:      # задняя ось может быть шире или уже передней: сдвиг вшит в модель
            dx = float(centre[wn][0] - centre[ref][0]) * scale
            for P in parts: P["pos"] = P["pos"] + np.array([dx, 0, 0], np.float32)
        mm.write_ssm(os.path.join(OUT, "v_%s_%s.ssm" % (name, tag)), finish(parts))
        wheel_names.append("v_%s_%s" % (name, tag))
        wdim.append(float(wc[wn][:, 1].max() - wc[wn][:, 1].min()) / 2 * scale)
    # --- упрощённые уровни: кузов, стёкла и мелочь упрощаются по отдельности (цвета не смешиваются),
    #     колёса заменяются простыми цилиндрами
    def grp_of(p):
        if "_wheel_" in p[0]: return "wheel"
        k = mat_kind[p[1]]
        if k[0] == "tex": return "body"
        return "glass" if "glass" in k[2] else "misc"
    groups = {}
    for p in prims: groups.setdefault(grp_of(p), []).append(conv(p))

    def lod_group(parts, target):
        P = np.concatenate([q["pos"] for q in parts])
        F = np.concatenate([q["idx"] + n for q, n in zip(parts, np.cumsum([0] + [len(q["pos"]) for q in parts[:-1]]))])
        part_of = np.concatenate([np.full(len(q["idx"]), i) for i, q in enumerate(parts)])
        UVc = np.concatenate([q["uv"][q["idx"]].mean(1) for q in parts])
        tree = cKDTree(P[F].mean(1))
        key = np.round(P * 2000).astype(np.int64)
        _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
        Pw, Fw = P[first], inv.reshape(-1)[F]
        Fw = Fw[(Fw[:, 0] != Fw[:, 1]) & (Fw[:, 1] != Fw[:, 2]) & (Fw[:, 0] != Fw[:, 2])]
        if len(Fw) > target: v, f = simplify(Pw, Fw, target)
        else: v, f = Pw, Fw
        tri = v[f]
        n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        ln = np.linalg.norm(n, axis=1)
        ok = ln > 1e-10
        tri, n = tri[ok], n[ok] / ln[ok][:, None]
        _, near = tree.query(tri.mean(1))
        src_tri = P[F[near]]                 # ориентация грани - как у ближайшей исходной
        sn = np.cross(src_tri[:, 1] - src_tri[:, 0], src_tri[:, 2] - src_tri[:, 0])
        flip = (sn * n).sum(1) < 0
        tri[flip] = tri[flip][:, ::-1]
        n[flip] = -n[flip]
        out = []
        for pi in np.unique(part_of[near]):
            m = part_of[near] == pi
            k = int(m.sum())
            out.append(dict(pos=tri[m].reshape(-1, 3).astype(np.float32), nrm=np.repeat(n[m], 3, axis=0).astype(np.float32),
                            uv=np.repeat(UVc[near[m]], 3, axis=0).astype(np.float32), idx=np.arange(k * 3).reshape(-1, 3), tex=parts[pi]["tex"], flags=0, name=name))
        return out

    tire_c = (24, 24, 26)
    def lod_wheels(sides):
        out = []
        for wn, plist in wheels.items():
            pts = (wc[wn] - off) * scale
            lo, hi = pts.min(0), pts.max(0)
            c = (lo + hi) / 2
            r = float(hi[1] - lo[1]) / 2
            hub = None; best = 0
            for q in plist:
                k = mat_kind[q[1]]
                if k[0] == "flat" and k[1] != tire_c and len(q[5]) > best: best = len(q[5]); hub = k[1]
            uvt = cell_uv(tire_c) if tire_c in ucol else cell_uv(ucol[0])
            uvh = cell_uv(hub) if hub is not None else uvt
            sgn = 1.0 if c[0] > 0 else -1.0
            xo, xi = c[0] + sgn * (hi[0] - lo[0]) / 2, c[0] - sgn * (hi[0] - lo[0]) / 2
            pos = []; nrm = []; uv = []
            def tri3(a, b_, c_, nn, t):
                if np.dot(np.cross(np.subtract(b_, a), np.subtract(c_, a)), nn) < 0: b_, c_ = c_, b_
                pos.extend([a, b_, c_]); nrm.extend([nn] * 3); uv.extend([t] * 3)
            for i in range(sides):
                a0, a1 = 2 * math.pi * i / sides, 2 * math.pi * (i + 1) / sides
                am = (a0 + a1) / 2
                y0_, z0_, y1_, z1_ = math.cos(a0), math.sin(a0), math.cos(a1), math.sin(a1)
                nn = (0.0, math.cos(am), math.sin(am))
                p00 = (xo, c[1] + r * y0_, c[2] + r * z0_); p01 = (xo, c[1] + r * y1_, c[2] + r * z1_)
                p10 = (xi, c[1] + r * y0_, c[2] + r * z0_); p11 = (xi, c[1] + r * y1_, c[2] + r * z1_)
                tri3(p00, p01, p11, nn, uvt); tri3(p00, p11, p10, nn, uvt)
                rh = r * 0.62
                h0 = (xo, c[1] + rh * y0_, c[2] + rh * z0_); h1 = (xo, c[1] + rh * y1_, c[2] + rh * z1_)
                no = (sgn, 0.0, 0.0)
                if sides >= 8:
                    tri3(p00, p01, h1, no, uvt); tri3(p00, h1, h0, no, uvt)
                    tri3((xo, c[1], c[2]), h0, h1, no, uvh)
                else:
                    tri3((xo, c[1], c[2]), p00, p01, no, uvt)       # издалека колесо просто тёмное (раньше через один сектор шёл цвет диска - "шахматка")
            k = len(pos)
            out.append(dict(pos=np.array(pos, np.float32), nrm=np.array(nrm, np.float32), uv=np.array(uv, np.float32),
                            idx=np.arange(k).reshape(-1, 3), tex=pal_name, flags=0, name=name))
        return out

    # --- дальние уровни: "натянутая оболочка". Упрощение исходной сетки (quadric, склейка вершин) рвало кузов:
    #     дыры, пропавшие стёкла, мятые бока. Здесь кузов режется на поперечные сечения, в каждом берётся внешний
    #     контур, сечения соединяются лентами - получается цельная замкнутая форма без дыр.
    #     Цвет каждой грани - с ближайшей точки исходной модели (кузов, стекло, фары, бампер).
    def loft(parts, nsl, K):
        P = np.concatenate([q["pos"] for q in parts]).astype(np.float64)
        F = np.concatenate([q["idx"] + n for q, n in zip(parts, np.cumsum([0] + [len(q["pos"]) for q in parts[:-1]]))])
        part_of = np.concatenate([np.full(len(q["idx"]), i) for i, q in enumerate(parts)])
        UVc = np.concatenate([q["uv"][q["idx"]].mean(1) for q in parts])
        tri = P[F]
        area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1) * 0.5 + 1e-12
        rng = np.random.default_rng(7)
        ns = 160000
        fi = rng.choice(len(F), ns, p=area / area.sum())
        u, v = rng.random(ns), rng.random(ns)
        m = u + v > 1; u[m], v[m] = 1 - u[m], 1 - v[m]
        S = tri[fi, 0] + (tri[fi, 1] - tri[fi, 0]) * u[:, None] + (tri[fi, 2] - tri[fi, 0]) * v[:, None]
        S = np.concatenate([S, tri.mean(1)]); fi = np.concatenate([fi, np.arange(len(F))])
        z0_, z1_ = S[:, 2].min(), S[:, 2].max()
        dz = (z1_ - z0_) / nsl
        ang0 = (np.arange(K) + 0.5) / K * 2 * math.pi - math.pi
        rings = []
        for i in range(nsl + 1):
            zc = z0_ + dz * i
            h = max(dz * 0.5, 0.20)              # тонкий слой даёт рваный контур: берём с перекрытием
            pts = S[(S[:, 2] > zc - h) & (S[:, 2] < zc + h)]
            if len(pts) < 40: rings.append(None); continue
            cy = (pts[:, 1].min() + pts[:, 1].max()) / 2
            a = np.arctan2(pts[:, 1] - cy, pts[:, 0])
            r = np.hypot(pts[:, 0], pts[:, 1] - cy)
            b = np.clip(((a + math.pi) / (2 * math.pi) * K).astype(int), 0, K - 1)
            rr = np.zeros(K)
            np.maximum.at(rr, b, r)
            if (rr <= 0).any():                  # пустые сектора - по соседям
                good = np.where(rr > 0)[0]
                for k in np.where(rr <= 0)[0]:
                    d = np.minimum((good - k) % K, (k - good) % K)
                    rr[k] = rr[good[d.argmin()]]
            rr = np.maximum(rr, np.maximum(np.roll(rr, 1), np.roll(rr, -1)) * 0.80)       # без острых провалов
            # симметрия лево-право: сектор k (угол a) и зеркальный (угол pi - a)
            mir = np.array([int(np.argmin(np.abs(((math.pi - ang0[k]) - ang0 + math.pi) % (2 * math.pi) - math.pi))) for k in range(K)])
            rr = (rr + rr[mir]) / 2
            xm = np.abs(pts[:, 0]).max(); ylo, yhi = pts[:, 1].min(), pts[:, 1].max()
            rings.append(np.stack([np.clip(rr * np.cos(ang0), -xm, xm), np.clip(cy + rr * np.sin(ang0), ylo, yhi), np.full(K, zc)], 1))
        good = [i for i, r_ in enumerate(rings) if r_ is not None]
        for i in range(len(rings)):
            if rings[i] is None:
                j = min(good, key=lambda g_: abs(g_ - i))
                rings[i] = rings[j].copy(); rings[i][:, 2] = z0_ + dz * i
        # нос и корма: крайние кольца чуть сужены, чтобы форма не была обрублена
        for i, kk in ((0, 0.90), (nsl, 0.90)):
            c = rings[i].mean(0)
            rings[i][:, :2] = c[:2] + (rings[i][:, :2] - c[:2]) * kk
        V = np.array(rings)                       # (nsl+1, K, 3)
        tris = []; qcs = []
        for i in range(nsl):
            for k in range(K):
                k2 = (k + 1) % K
                a_, b_, c_, d_ = V[i, k], V[i, k2], V[i + 1, k2], V[i + 1, k]
                tris.append((a_, b_, c_)); tris.append((a_, c_, d_))
                qc_ = (a_ + b_ + c_ + d_) / 4; qcs.append(qc_); qcs.append(qc_)
        for i, sgn in ((0, -1.0), (nsl, 1.0)):
            c = V[i].mean(0)
            for k in range(K):
                tris.append((c, V[i, k], V[i, (k + 1) % K])); qcs.append((c + V[i, k] + V[i, (k + 1) % K]) / 3)
        T = np.array(tris)
        cen = T.mean(1)
        n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
        ln = np.linalg.norm(n, axis=1)
        ok = ln > 1e-10
        T, cen, n = T[ok], cen[ok], n[ok] / ln[ok][:, None]
        QC = np.array(qcs)[ok]
        axis = np.stack([np.zeros(len(cen)), np.full(len(cen), (S[:, 1].min() + S[:, 1].max()) / 2), cen[:, 2]], 1)
        outward = cen - axis
        capm = np.abs(n[:, 2]) > 0.95
        outward[capm] = np.stack([np.zeros(capm.sum()), np.zeros(capm.sum()), np.sign(cen[capm, 2] - (z0_ + z1_) / 2)], 1)
        flip = (outward * n).sum(1) < 0
        T[flip] = T[flip][:, ::-1]; n[flip] = -n[flip]
        # сглаженные нормали: среднее по совпадающим вершинам
        key = np.round(T.reshape(-1, 3) * 1000).astype(np.int64)
        _, inv = np.unique(key, axis=0, return_inverse=True)
        inv = inv.reshape(-1)
        acc = np.zeros((inv.max() + 1, 3))
        np.add.at(acc, inv, np.repeat(n, 3, axis=0))
        acc /= np.linalg.norm(acc, axis=1)[:, None] + 1e-12
        vn = acc[inv].reshape(-1, 3, 3)
        vn = vn * 0.6 + n[:, None, :] * 0.4
        vn /= np.linalg.norm(vn, axis=2)[:, :, None]
        _, near = cKDTree(S).query(QC)           # цвет - один на четырёхугольник, иначе стёкла идут зубцами
        near = fi[near]
        out = []
        for pi in np.unique(part_of[near]):
            m = part_of[near] == pi
            k = int(m.sum())
            out.append(dict(pos=T[m].reshape(-1, 3).astype(np.float32), nrm=vn[m].reshape(-1, 3).astype(np.float32),
                            uv=np.repeat(UVc[near[m]], 3, axis=0).astype(np.float32), idx=np.arange(k * 3).reshape(-1, 3), tex=parts[pi]["tex"], flags=0, name=name))
        return out

    counts = [t0]
    shell = groups.get("body", []) + groups.get("glass", []) + groups.get("misc", [])
    length = float(allp[:, 2].max() - allp[:, 2].min()) * scale
    for tag, nsl, K, sides in (("l1", int(np.clip(length / 0.17, 24, 46)), 22, 10), ("l2", int(np.clip(length / 0.5, 9, 18)), 12, 6)):
        parts = loft(shell, nsl, K) + lod_wheels(sides)
        tcount, _ = mm.write_ssm(os.path.join(OUT, "v_%s_%s.ssm" % (name, tag)), finish(parts))
        counts.append(tcount)
    # --- текстуры и перекраска
    pal0 = np.zeros((64, 64, 3), np.uint8)
    for i, c in enumerate(ucol):
        pal0[(i // 8) * 8:(i // 8) * 8 + 8, (i % 8) * 8:(i % 8) * 8 + 8] = c
    base_imgs = {si: images[si].resize((512, 512), Image.LANCZOS) for si in images}
    frac = 0.0
    for cname, col, _w in colours:
        suffix = "" if col is None else "__" + cname
        pal = pal0.copy()
        if col is not None and paint is not None:
            a, _ = recolour_px(pal.reshape(-1, 3).astype(np.float64), paint, col)
            pal = a.reshape(64, 64, 3).astype(np.uint8)
        if col is None or not os.path.exists(os.path.join(OUT, pal_name)):
            Image.fromarray(pal0).save(os.path.join(OUT, pal_name))
        if col is not None:
            Image.fromarray(pal).save(os.path.join(OUT, pal_name.replace(".png", suffix + ".png")))
        for si, im in base_imgs.items():
            fn = tex_name[si]
            if not os.path.exists(os.path.join(OUT, fn)) or col is None:
                im.quantize(96, method=Image.MEDIANCUT, dither=Image.NONE).save(os.path.join(OUT, fn), optimize=True)
            if col is not None and paint is not None:
                a, fr = recolour_px(np.asarray(im).reshape(-1, 3).astype(np.float64), paint, col)
                frac = max(frac, fr)
                Image.fromarray(a.reshape(512, 512, 3).astype(np.uint8)).quantize(96, method=Image.MEDIANCUT, dither=Image.NONE).save(os.path.join(OUT, fn.replace(".png", suffix + ".png")), optimize=True)
    size = (allp.max(0) - allp.min(0)) * scale
    wx = float(centre[fl][0]) * scale
    zf2, zr2 = float(centre[fl][2] - z0) * scale, float(centre[rl][2] - z0) * scale
    print("%-8s %-20s %5.2f x %4.2f x %4.2f  треуг. %5d / %4d / %3d  колесо r %.2f  оси %+.2f %+.2f  цвет кузова %s, перекрашено %.0f%%, цветов %d" %
          (name, src, size[2], size[0], size[1], counts[0], counts[1], counts[2], wdim[0], zf2, zr2, paint, frac * 100, len(colours)))
    rows = []
    for cname, col, w in colours:
        full_name = "v_%s%s" % (name, "" if col is None else "@" + cname)
        rows.append(dict(name=full_name, weight=w, hl=size[2] / 2, hw=min(size[0] / 2, 1.3), h=size[1], wr=wdim[0], wx=wx, zf=zf2, zr=zr2,
                         speed=opt.get("speed", 1.0), wheel=wheel_names[0], wheelr=wheel_names[1], park=opt.get("park", 1.0), bus=opt.get("bus", False)))
    return rows


def main():
    names = [a for a in sys.argv[1:]] or list(VEH)
    rows = []
    for n in names:
        rows += build(n, VEH[n])
    if len(sys.argv) > 1:
        return
    # старые машины Kenney больше не нужны
    for f in os.listdir(OUT):
        if f.startswith("car_") and not f.startswith(("car_cover", "car_lights")) and f.endswith((".ssm", ".png")):
            os.remove(os.path.join(OUT, f))
    with open(os.path.join(OUT, "cars.txt"), "w", encoding="utf-8") as f:
        f.write("# ShopSim: машины на улицах (tools/make_vehicles.py; модели Grab3D, CC0 1.0)\n")
        f.write("# car модель[@цвет] вес полдлины полширины высота радиус_колеса 1 x_колеса z_переднего z_заднего скорость колесо колесо_зад вес_на_парковке\n")
        for r in rows:
            if r["bus"]:
                continue
            f.write("car %s %d %.3f %.3f %.3f %.3f 1.00 %.3f %.3f %.3f %.2f %s %s %.2f\n" %
                    (r["name"], r["weight"], r["hl"], r["hw"], r["h"], r["wr"], r["wx"], r["zf"], r["zr"], r["speed"], r["wheel"], r["wheelr"], r["park"]))
        b = [r for r in rows if r["bus"]]
        if b:   # автобус маршрута: в потоке сам не появляется (вес 0), его пускает игра; снаружи - эта модель, в салоне - bus.ssm
            r = b[0]
            f.write("car bus 0 %.3f %.3f %.3f %.3f 1.00 %.3f %.3f %.3f 0.82 %s %s 0\n" % (r["hl"], 1.25, r["h"], r["wr"], r["wx"], r["zf"], r["zr"], r["wheel"], r["wheelr"]))
            f.write("busext %s\n" % r["name"])
    print("машин:", len(rows), "->", os.path.join(OUT, "cars.txt"))


if __name__ == "__main__":
    main()
