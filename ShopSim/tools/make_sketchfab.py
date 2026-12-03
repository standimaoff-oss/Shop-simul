#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Шаг 5.33: растительность из моделей Sketchfab (все - CC Attribution, авторы указаны в LICENSES.md).

  kit     Shapespark low poly exterior plants kit (Shapespark)  -> деревья tree_a..f, кусты bush_a..d,
                                                                   клевер, высокая трава, ромашки (plant_*)
  palms   Palm Trees (YadroGames)                               -> palm_a..d
  bamboo  Free Bamboo Set (JonhGillessen)                       -> bamboo_a..c, bamboo_bush
  xmas    2.5k Followers Christmas Special (SpatialNeglect)     -> xmas_tree
  plants  Plants Ready (Marbles studio)                         -> plant_leaf_a..e (скрещённые пластины со снимками растений)
  grass   Realtime Grass (mfhscoobydoo)                         -> grass_tuft.png (травинки для пучков травы)

Исходники (.glb) лежат в tools/.cache/skf. Если их нет, скрипт скачает их сам, но Sketchfab отдаёт файлы
только по личному ключу:  SKETCHFAB_TOKEN=<ключ> python3 make_sketchfab.py
Ключ в проект не записывается.

Запуск:  cd tools && python3 make_sketchfab.py [kit palms bamboo xmas plants grass]
"""
import io, json, math, os, struct, sys, urllib.request
import numpy as np
from PIL import Image
from scipy import ndimage
import make_models as mm

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "assets", "models")
CACHE = os.path.join(HERE, ".cache", "skf")
UIDS = {
    "grass": "07d38555cae844f7abdeace9d19c4777", "plants": "7cb66b15705447f9a3fb533a33e2d73f",
    "bamboo": "e9f9fa5397814f81bf85ad06acf5bf30", "xmas": "1fd1cdc4c2d94ecfa8d80a25f1818e8c",
    "kit": "de9e79fc07b748d1a6ac055b49ee5c67", "palms": "55690379305145488e20afb05fc687e6",
}
A, TWO, FOL, EMI, EVER = 1, 2, 4, 8, 32
CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def fetch(key):
    os.makedirs(CACHE, exist_ok=True)
    p = os.path.join(CACHE, key + ".glb")
    if os.path.exists(p):
        return p
    tok = os.environ.get("SKETCHFAB_TOKEN")
    if not tok:
        sys.exit("нет %s; задайте SKETCHFAB_TOKEN, чтобы скачать модель %s" % (p, UIDS[key]))
    req = urllib.request.Request("https://api.sketchfab.com/v3/models/%s/download" % UIDS[key], headers={"Authorization": "Token " + tok})
    url = json.load(urllib.request.urlopen(req, timeout=60))["glb"]["url"]
    with urllib.request.urlopen(url, timeout=600) as r, open(p, "wb") as f:
        f.write(r.read())
    return p


class Glb:
    def __init__(s, key):
        f = open(fetch(key), "rb"); f.read(12)
        l, _ = struct.unpack("<II", f.read(8)); s.g = json.loads(f.read(l))
        l, _ = struct.unpack("<II", f.read(8)); s.b = f.read(l)

    def acc(s, i):
        a = s.g["accessors"][i]; bv = s.g["bufferViews"][a["bufferView"]]; n = NC[a["type"]]; dt = np.dtype(CT[a["componentType"]])
        off = bv.get("byteOffset", 0) + a.get("byteOffset", 0); st = bv.get("byteStride", 0)
        if st and st != dt.itemsize * n:
            raw = np.frombuffer(s.b, np.uint8, st * (a["count"] - 1) + dt.itemsize * n, off)
            idx = np.arange(a["count"])[:, None] * st + np.arange(dt.itemsize * n)[None, :]
            arr = np.frombuffer(raw[idx].tobytes(), dt).reshape(a["count"], n)
        else:
            arr = np.frombuffer(s.b, dt, a["count"] * n, off).reshape(a["count"], n)
        if a.get("normalized"):
            return arr.astype(np.float64) / np.iinfo(dt).max
        return arr.astype(np.float64) if a["componentType"] == 5126 else arr

    def image(s, ti):
        im = s.g["images"][s.g["textures"][ti]["source"]]; bv = s.g["bufferViews"][im["bufferView"]]
        o = bv.get("byteOffset", 0)
        return Image.open(io.BytesIO(s.b[o:o + bv["byteLength"]]))

    def mat_tex(s, name):
        for m in s.g["materials"]:
            if m.get("name") == name:
                return s.image(m["pbrMetallicRoughness"]["baseColorTexture"]["index"])
        raise KeyError(name)

    def prims(s, pred=None):
        """все треугольники сцены в мировых координатах: [{path, mat, pos, nrm, uv, idx}]"""
        out = []

        def M(n):
            if "matrix" in n:
                return np.array(n["matrix"], float).reshape(4, 4).T
            m = np.eye(4)
            if "scale" in n:
                m = np.diag(list(n["scale"]) + [1.0])
            if "rotation" in n:
                x, y, z, w = n["rotation"]; R = np.eye(4)
                R[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                             [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
                m = R @ m
            if "translation" in n:
                T = np.eye(4); T[:3, 3] = n["translation"]; m = T @ m
            return m

        def rec(i, W, path):
            n = s.g["nodes"][i]; W2 = W @ M(n); p2 = path + "/" + n.get("name", "")
            if "mesh" in n and (pred is None or pred(p2)):
                for pr in s.g["meshes"][n["mesh"]]["primitives"]:
                    if pr.get("mode", 4) != 4:
                        continue
                    P = s.acc(pr["attributes"]["POSITION"]); P = (np.c_[P, np.ones(len(P))] @ W2.T)[:, :3]
                    I = s.acc(pr["indices"]).reshape(-1, 3).astype(np.int64) if "indices" in pr else np.arange(len(P)).reshape(-1, 3)
                    if np.linalg.det(W2[:3, :3]) < 0:
                        I = I[:, ::-1]
                    if "NORMAL" in pr["attributes"]:
                        N = s.acc(pr["attributes"]["NORMAL"]) @ np.linalg.inv(W2[:3, :3])
                        N = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
                    else:
                        N = normals(P, I)
                    UV = s.acc(pr["attributes"]["TEXCOORD_0"]).astype(np.float64) if "TEXCOORD_0" in pr["attributes"] else np.zeros((len(P), 2))
                    out.append(dict(path=p2, mat=s.g["materials"][pr["material"]].get("name", ""), pos=P, nrm=N, uv=UV, idx=I))
            for c in n.get("children", []):
                rec(c, W2, p2)

        for r in s.g["scenes"][s.g.get("scene", 0)]["nodes"]:
            rec(r, np.eye(4), "")
        return out


def normals(pos, idx):
    n = np.zeros_like(pos)
    fn = np.cross(pos[idx[:, 1]] - pos[idx[:, 0]], pos[idx[:, 2]] - pos[idx[:, 0]])
    for k in range(3):
        np.add.at(n, idx[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def part(p, tex, flags, uv=None):
    return dict(pos=np.array(p["pos"], np.float64), nrm=np.array(p["nrm"], np.float64), uv=np.array(p["uv"] if uv is None else uv, np.float64), idx=np.array(p["idx"], np.int64), tex=tex, flags=flags)


def merge(parts):
    """части с одной текстурой и флагами сливаются: меньше вызовов отрисовки"""
    out = {}
    for p in parts:
        if len(p["idx"]) == 0:
            continue
        k = (p["tex"], p["flags"])
        if k not in out:
            out[k] = dict(pos=[], nrm=[], uv=[], idx=[], n=0, tex=p["tex"], flags=p["flags"])
        o = out[k]
        o["pos"].append(p["pos"]); o["nrm"].append(p["nrm"]); o["uv"].append(p["uv"]); o["idx"].append(p["idx"] + o["n"]); o["n"] += len(p["pos"])
    res = []
    for o in out.values():
        res.append(dict(pos=np.concatenate(o["pos"]).astype(np.float32), nrm=np.concatenate(o["nrm"]).astype(np.float32), uv=np.concatenate(o["uv"]).astype(np.float32),
                        idx=np.concatenate(o["idx"]), tex=o["tex"], flags=o["flags"]))
    return res


def place(parts, origin, scale, rot=0.0):
    c, s = math.cos(rot), math.sin(rot)
    R = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    for p in parts:
        p["pos"] = ((p["pos"] - origin) * scale) @ R.T
        p["nrm"] = p["nrm"] @ R.T
    return parts


def save(name, parts):
    parts = merge(parts)
    tris, n = mm.write_ssm(os.path.join(OUT, name + ".ssm"), parts)
    allp = np.concatenate([p["pos"] for p in parts])
    print("  %-14s %5d треуг., частей %d, размер %.1f x %.1f x %.1f м" % (name, tris, n, *(allp.max(0) - allp.min(0))))


# ------------------------------------------------------------------ текстуры
def bleed(im):
    """цвет листьев растекается в прозрачные места: при уменьшении картинки по краям нет тёмной каймы"""
    a = np.asarray(im.convert("RGBA")).astype(np.float64)
    al = a[..., 3:4] / 255.0
    solid = al[..., 0] > 0.5
    if not solid.any():
        return im.convert("RGBA")
    out = np.empty_like(a[..., :3]); out[:] = a[..., :3][solid].mean(0)
    for r in (40, 12, 4, 1.5):
        w = ndimage.gaussian_filter(al[..., 0] * solid, r)
        for c in range(3):
            f = ndimage.gaussian_filter(a[..., c] * al[..., 0] * solid, r) / np.maximum(w, 1e-5)
            out[..., c] = np.where(w > 0.02, f, out[..., c])
    out[solid] = a[..., :3][solid]
    return Image.fromarray(np.dstack([np.clip(out, 0, 255), a[..., 3]]).astype(np.uint8), "RGBA")


def resize_rgba(im, size):
    im = bleed(im)
    rgb = im.convert("RGB").resize(size, Image.LANCZOS)
    al = im.getchannel("A").resize(size, Image.LANCZOS)
    rgb.putalpha(al)
    return rgb


def save_png(im, name, colors=255):
    """PNG с палитрой: втрое меньше обычного, а на листве разницы не видно"""
    p = os.path.join(OUT, name)
    a = np.asarray(im)[..., 3]
    hard = im.copy()
    hard.putalpha(Image.fromarray(np.where(a > 96, 255, 0).astype(np.uint8)))      # прозрачность двух видов: есть лист или нет
    q = hard.quantize(colors, method=Image.FASTOCTREE, dither=Image.NONE)
    q.save(p, optimize=True)
    print("  %-22s %4d x %-4d %4d КБ" % (name, im.size[0], im.size[1], os.path.getsize(p) // 1024))


def save_jpg(im, name, size, q=86):
    p = os.path.join(OUT, name)
    im.convert("RGB").resize(size, Image.LANCZOS).save(p, quality=q)
    print("  %-22s %4d x %-4d %4d КБ" % (name, size[0], size[1], os.path.getsize(p) // 1024))


class Atlas:
    """несколько картинок с прозрачностью на одном листе; uv(k, uv) пересчитывает развёртку в клетку"""

    def __init__(s, cols, rows, W, H, pad=3):
        s.cols, s.rows, s.W, s.H, s.pad = cols, rows, W, H, pad
        s.cw, s.ch = W // cols, H // rows
        s.im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        s.n = 0
        s.cell = {}
        s.grade = None                # множители цвета: листва набора желтовата, в игре её ещё и подкрашивает каждое дерево по-своему

    def add(s, key, im, crop=None):
        if key in s.cell:
            return
        im = im.convert("RGBA")
        if crop:
            im = im.crop((int(crop[0] * im.size[0]), int(crop[1] * im.size[1]), int(crop[2] * im.size[0]), int(crop[3] * im.size[1])))
        k = s.n; s.n += 1
        col, row = k % s.cols, k // s.cols
        w, h = s.cw - 2 * s.pad, s.ch - 2 * s.pad
        if s.grade is not None:
            a = np.asarray(im).astype(np.float64); a[..., :3] = np.clip(a[..., :3] * np.array(s.grade), 0, 255); im = Image.fromarray(a.astype(np.uint8), "RGBA")
        s.im.paste(resize_rgba(im, (w, h)), (col * s.cw + s.pad, row * s.ch + s.pad))
        s.cell[key] = (col * s.cw + s.pad, row * s.ch + s.pad, w, h, crop or (0, 0, 1, 1))

    def uv(s, key, uv):
        x, y, w, h, cr = s.cell[key]
        u = (np.clip(uv[:, 0], cr[0], cr[2]) - cr[0]) / (cr[2] - cr[0])
        v = (np.clip(uv[:, 1], cr[1], cr[3]) - cr[1]) / (cr[3] - cr[1])
        return np.c_[(x + u * w) / s.W, (y + v * h) / s.H]

    def finish(s):
        """фон клеток заливается цветом листвы (под прозрачностью), чтобы мелкие уровни текстуры не темнели"""
        return bleed(s.im)


def simplify(p, target):
    """упрощение сетки; развёртка берётся у ближайшей исходной вершины (годится для однотонных деталей)"""
    import pyfqmr
    from scipy.spatial import cKDTree
    if len(p["idx"]) <= target:
        return p
    sm = pyfqmr.Simplify()
    sm.setMesh(np.ascontiguousarray(p["pos"], np.float64), np.ascontiguousarray(p["idx"], np.int32))
    sm.simplify_mesh(target_count=int(target), aggressiveness=6, preserve_border=True, verbose=False)
    v, f, _ = sm.getMesh()
    v = np.asarray(v, np.float64); f = np.asarray(f, np.int64)
    _, near = cKDTree(p["pos"]).query(v)
    q = dict(p); q.update(pos=v, idx=f, uv=p["uv"][near], nrm=normals(v, f))
    return q


def resurf(p, target):
    """упрощение сетки с картинкой: вершины сначала свариваются (в наборе каждый треугольник сам по себе), а развёртка
    каждого нового треугольника продолжает развёртку ближайшего старого с той же стороны (у фасадов она плоская)"""
    import pyfqmr
    from scipy.spatial import cKDTree
    pos = np.asarray(p["pos"], np.float64); idx = np.asarray(p["idx"], np.int64).reshape(-1, 3); uv = np.asarray(p["uv"], np.float64)
    if len(idx) <= target:
        return p
    key = np.round(pos / 0.002).astype(np.int64)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    inv = inv.reshape(-1)
    wpos = pos[first]; widx = inv[idx]
    ok = (widx[:, 0] != widx[:, 1]) & (widx[:, 1] != widx[:, 2]) & (widx[:, 0] != widx[:, 2])
    widx = widx[ok]
    sm = pyfqmr.Simplify()
    sm.setMesh(np.ascontiguousarray(wpos), np.ascontiguousarray(widx, np.int32))
    sm.simplify_mesh(target_count=int(target), aggressiveness=7, preserve_border=len(idx) < 1500, verbose=False)
    v, f, _ = sm.getMesh()
    v = np.asarray(v, np.float64); f = np.asarray(f, np.int64)
    A, B, C = pos[idx[:, 0]], pos[idx[:, 1]], pos[idx[:, 2]]
    on = np.cross(B - A, C - A); oa = np.linalg.norm(on, axis=1); good = oa > 1e-7
    on = on / np.maximum(oa, 1e-12)[:, None]
    oc = (A + B + C) / 3
    tree = cKDTree(oc[good]); gi = np.nonzero(good)[0]
    P = v[f]                                           # (m, 3, 3)
    nn = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); nn = nn / np.maximum(np.linalg.norm(nn, axis=1), 1e-12)[:, None]
    _, cand = tree.query(P.mean(1), k=min(6, len(gi)))
    cand = gi[np.atleast_2d(cand).reshape(len(f), -1)]
    dots = np.einsum("mkc,mc->mk", on[cand], nn)
    pick = cand[np.arange(len(f)), np.argmax(dots > 0.6, axis=1)]
    a, b, c = A[pick], B[pick], C[pick]
    v0, v1 = b - a, c - a
    d00 = (v0 * v0).sum(1); d01 = (v0 * v1).sum(1); d11 = (v1 * v1).sum(1); den = np.maximum(d00 * d11 - d01 * d01, 1e-14)
    out_uv = np.zeros((len(f), 3, 2))
    ua, ub, uc = uv[idx[pick, 0]], uv[idx[pick, 1]], uv[idx[pick, 2]]
    for k in range(3):
        v2 = P[:, k] - a
        d20 = (v2 * v0).sum(1); d21 = (v2 * v1).sum(1)
        bb = (d11 * d20 - d01 * d21) / den; cc = (d00 * d21 - d01 * d20) / den
        out_uv[:, k] = ua + (ub - ua) * bb[:, None] + (uc - ua) * cc[:, None]
    q = dict(p)
    q.update(pos=P.reshape(-1, 3), idx=np.arange(len(f) * 3).reshape(-1, 3), uv=out_uv.reshape(-1, 2), nrm=np.repeat(nn, 3, axis=0))
    return q


def base_xz(pos, frac=0.04):
    y0, y1 = pos[:, 1].min(), pos[:, 1].max()
    low = pos[pos[:, 1] < y0 + (y1 - y0) * frac]
    return np.array([low[:, 0].mean(), y0, low[:, 2].mean()])


# ------------------------------------------------------------------ набор Shapespark: деревья, кусты, травы
def do_kit():
    print("Shapespark low poly exterior plants kit")
    g = Glb("kit")
    P = g.prims()

    def node(name):
        return [p for p in P if ("/" + name + "_") in p["path"]]

    save_jpg(g.mat_tex("trunk-01"), "kit_bark.jpg", (256, 512))
    species = {1: ["branch-0%d-1" % i for i in range(1, 6)], 2: ["branch-2-0%d" % i for i in range(1, 6)], 3: ["branch-0%d" % i for i in range(1, 6)]}
    atl = {}
    for sp, mats in species.items():
        a = Atlas(3, 2, 1024, 1024)
        a.grade = (0.86, 1.0, 0.84)
        for m in mats:
            a.add(m, g.mat_tex(m))
        atl[sp] = a
        save_png(a.finish(), "kit_leaf%d.png" % sp)
    shrub = Atlas(4, 2, 1024, 512)
    for m in ["shrubbery-1-0%d" % i for i in range(1, 5)] + ["shrubbery-2-0%d" % i for i in range(1, 5)]:
        shrub.add(m, g.mat_tex(m))
    save_png(shrub.finish(), "kit_shrub.png")
    ground = Atlas(4, 4, 1024, 1024)
    for m in ["hedge-01", "hedge-01.001", "hedge-01.002", "hedge-01.003", "clover-01", "clover-02", "clover-03", "clover-04", "clover-05",
              "high-grass-1-01", "high-grass-1-02", "flowers-01.001", "flowers-01.002"]:
        ground.add(m, g.mat_tex(m))
    save_png(ground.finish(), "kit_ground.png")

    def convert(prims, flags_leaf=A | TWO | FOL):
        parts = []
        for p in prims:
            m = p["mat"]
            if m.startswith("trunk"):
                parts.append(part(p, "kit_bark.jpg", 0))
                continue
            done = False
            for sp, a in atl.items():
                if m in a.cell:
                    parts.append(part(p, "kit_leaf%d.png" % sp, flags_leaf, a.uv(m, p["uv"]))); done = True
            if m in shrub.cell:
                parts.append(part(p, "kit_shrub.png", flags_leaf, shrub.uv(m, p["uv"]))); done = True
            if m in ground.cell:
                parts.append(part(p, "kit_ground.png", flags_leaf, ground.uv(m, p["uv"]))); done = True
            assert done, m
        return parts

    def origin_of(prims):
        tr = [p["pos"] for p in prims if p["mat"].startswith("trunk")]
        if tr:
            return base_xz(np.concatenate(tr), 0.03)
        allp = np.concatenate([p["pos"] for p in prims])
        return np.array([(allp[:, 0].min() + allp[:, 0].max()) / 2, allp[:, 1].min(), (allp[:, 2].min() + allp[:, 2].max()) / 2])

    def build(name, src, height=None, width=None, lift=0.0, flags=A | TWO | FOL):
        prims = node(src)
        assert prims, src
        allp = np.concatenate([p["pos"] for p in prims])
        o = origin_of(prims)
        ext = allp.max(0) - allp.min(0)
        sc = height / ext[1] if height else width / max(ext[0], ext[2])
        parts = place(convert(prims, flags), o, sc)
        for p in parts:
            p["pos"][:, 1] += lift
        save(name, parts)

    # те же имена, что были у прежних деревьев: город, Берлин и Пекин получают новые модели без правок расстановки
    build("tree_a", "Tree-01-1", 10.5)
    build("tree_b", "Tree-02-1", 11.0)
    build("tree_c", "Tree-03-1", 13.5)
    build("tree_d", "Tree-01-3", 9.5)
    build("tree_e", "Tree-02-2", 10.5)
    build("tree_f", "Tree-03-4", 6.2)
    build("tree_g", "Tree-01-2", 10.0)
    build("tree_h", "Tree-02-3", 9.0)
    build("tree_i", "Tree-03-2", 12.0)
    build("bush_a", "Bush-05", 1.9)
    build("bush_b", "Bush-03", 1.5)
    build("bush_c", "Hedge-01", 1.35)
    build("bush_d", "Bush-01", 1.25)
    build("bush_e", "Bush-04", 1.3)
    # мелочь на газонах
    build("plant_clover_a", "Clover-01", width=1.5, lift=0.035)
    build("plant_clover_b", "Clover-03", width=1.5, lift=0.035)
    build("plant_tall", "Grass-01", 0.95)
    build("plant_tall_b", "Grass-03", 0.8)
    build("plant_daisy", "Flowers-02", 0.62)
    build("plant_daisy_b", "Flowers-01", width=1.5, lift=0.04)


# ------------------------------------------------------------------ пальмы
def do_palms():
    print("Palm Trees")
    g = Glb("palms")
    P = g.prims()
    leaf = Atlas(3, 1, 768, 512)
    for m in ("Leaf_1", "Leaf_2", "Leaf_3"):
        leaf.add(m, g.mat_tex(m))
    save_png(leaf.finish(), "palm_leaf.png")
    for k in range(1, 5):
        save_jpg(g.mat_tex("Bark_%d" % k), "palm_bark%d.jpg" % k, (256, 256))
    for k, nm in zip(range(1, 5), "abcd"):
        prims = [p for p in P if "/Bark_%d/" % k in p["path"] + "/" or p["path"].endswith("/Bark_%d" % k) or "/Bark_%d/" % k in p["path"]]
        prims = [p for p in P if ("/Bark_%d" % k) in p["path"]]
        # у файла ось Z вверх не используется: высота по Y
        bark = np.concatenate([p["pos"] for p in prims if p["mat"].startswith("Bark")])
        o = base_xz(bark, 0.03)
        parts = []
        for p in prims:
            if p["mat"].startswith("Bark"):
                parts.append(part(p, "palm_bark%d.jpg" % k, 0))
            else:
                parts.append(part(p, "palm_leaf.png", A | TWO | FOL | EVER, leaf.uv(p["mat"], p["uv"])))
        place(parts, o, 2.0)
        for p in parts:
            p["pos"][:, 1] -= 0.12
        save("palm_" + nm, parts)


# ------------------------------------------------------------------ бамбук
def tube(pos, uv, sides=7, rings=12, thin=0.6):
    """ствол бамбука заново: вместо 1300 треугольников - сотня с небольшим, по тем же изгибам и той же развёртке по высоте"""
    y0, y1 = pos[:, 1].min(), pos[:, 1].max()
    ys = np.linspace(y0, y1, rings + 1)
    cen, rad = [], []
    for y in ys:
        m = np.abs(pos[:, 1] - y) < (y1 - y0) / rings * 0.75
        q = pos[m] if m.sum() >= 3 else pos
        c = np.array([(q[:, 0].min() + q[:, 0].max()) / 2, y, (q[:, 2].min() + q[:, 2].max()) / 2])
        cen.append(c); rad.append(max(0.02, (q[:, 0].max() - q[:, 0].min() + q[:, 2].max() - q[:, 2].min()) / 4 * thin))
    k = np.polyfit(pos[:, 1], uv[:, 1], 1) if np.ptp(uv[:, 1]) > 1e-6 else (1.0 / (y1 - y0), 0)
    kk = np.polyfit(pos[:, 1], uv[:, 0], 1)
    along_u = abs(kk[0]) * (y1 - y0) > abs(k[0]) * (y1 - y0)          # развёртка может идти вдоль U
    V, N, T, I = [], [], [], []
    for i, (c, r) in enumerate(zip(cen, rad)):
        for j in range(sides + 1):
            a = j / sides * 2 * math.pi
            n = np.array([math.cos(a), 0, math.sin(a)])
            V.append(c + n * r); N.append(n)
            t = (kk[0] * c[1] + kk[1]) if along_u else (k[0] * c[1] + k[1])
            T.append((t, j / sides) if along_u else (j / sides, t))
    for i in range(rings):
        for j in range(sides):
            a = i * (sides + 1) + j; b = a + sides + 1
            I += [(a, b, a + 1), (a + 1, b, b + 1)]
    return dict(pos=np.array(V), nrm=np.array(N), uv=np.array(T), idx=np.array(I))


def do_bamboo():
    print("Free Bamboo Set")
    g = Glb("bamboo")
    P = g.prims()
    SC = 0.33
    save_jpg(g.mat_tex("bambooMat"), "bamboo_stem1.jpg", (64, 512))
    save_jpg(g.mat_tex("bamboooldnew"), "bamboo_stem2.jpg", (64, 512))
    save_jpg(g.mat_tex("bambooold"), "bamboo_stem3.jpg", (64, 512))
    save_jpg(g.mat_tex("bamboobranch"), "bamboo_twig.jpg", (32, 256))
    lf = Atlas(1, 1, 512, 512, pad=0)
    lf.grade = (0.78, 0.86, 0.74)
    lf.add("leaf", g.mat_tex("bambooalpha_basecolor"))
    save_png(lf.finish(), "bamboo_leaf.png")
    STEM = {"bambooMat": "bamboo_stem1.jpg", "bamboooldnew": "bamboo_stem2.jpg", "bambooold": "bamboo_stem3.jpg", "bamboobranch": "bamboo_twig.jpg"}

    def build(name, src, twigs, sc=SC, tubes=True):
        prims = [p for p in P if ("/" + src) in p["path"]]
        assert prims, src
        # ствол - самый высокий и узкий кусок
        def slim(p):
            e = p["pos"].max(0) - p["pos"].min(0)
            return e[1] / max(e[0], e[2], 1e-3)
        stem = max((p for p in prims if p["mat"] != "bambooalpha_basecolor"), key=slim)
        o = base_xz(stem["pos"], 0.02)
        parts = []
        for p in prims:
            if p is stem and len(p["idx"]) > 400 and tubes:
                parts.append(part(tube(p["pos"], p["uv"]), STEM[p["mat"]], 0))
            elif p["mat"] == "bambooalpha_basecolor":
                parts.append(part(p, "bamboo_leaf.png", A | TWO | FOL | EVER))
            else:
                parts.append(part(simplify(p, twigs), STEM[p["mat"]], 0))
        place(parts, o, sc)
        save(name, parts)

    build("bamboo_a", "bambooBlock.008_21", 260)
    build("bamboo_b", "bambooBlock.014_15", 260)
    build("bamboo_c", "bambooBlock.011_18", 260)
    build("bamboo_bush", "bambooBranch.008_4", 420, 0.42, False)


# ------------------------------------------------------------------ новогодняя ёлка
def do_xmas():
    print("2.5k Followers Christmas Special")
    g = Glb("xmas")
    P = g.prims()
    SC = 4.6                                   # в файле ёлка комнатная (2,2 м); на площади - десять метров
    br = g.mat_tex("material").convert("RGBA")
    save_png(resize_rgba(br, (1024, 1024)), "xmas_branch.png")
    save_jpg(g.mat_tex("decorations"), "xmas_deco.jpg", (512, 512), 88)
    save_jpg(g.mat_tex("gifts"), "xmas_gifts.jpg", (512, 512), 86)
    save_jpg(g.mat_tex("pie.002"), "xmas_trunk.jpg", (128, 128))
    pal = Image.new("RGB", (8, 2))
    COL = [(255, 60, 40), (255, 200, 60), (70, 150, 255), (90, 255, 110)]
    for i, c in enumerate(COL):
        for x in range(2):
            for y in range(2):
                pal.putpixel((i * 2 + x, y), c)
    pal.save(os.path.join(OUT, "xmas_light.png"))
    parts = []
    lights = []
    for p in P:
        top = p["path"].split("/")
        grp = next((t for t in top if t in ("stand", "star", "bulbs", "gifts", "lights", "Plane.002")), "")
        if grp == "Plane.002":
            if p["mat"] == "material":
                parts.append(part(p, "xmas_branch.png", A | TWO | FOL | EVER))
            else:
                parts.append(part(p, "xmas_trunk.jpg", 0))
        elif grp == "gifts":
            parts.append(part(p, "xmas_gifts.jpg", 0))
        elif grp == "star":
            parts.append(part(p, "xmas_deco.jpg", EMI))
        elif grp == "stand":
            parts.append(part(simplify(p, 260), "xmas_deco.jpg", 0))
        elif grp == "bulbs":
            parts.append(part(simplify(p, 70), "xmas_deco.jpg", 0))
        elif grp == "lights" and p["mat"] == "decorations":
            lab, nc = mm.components(p["pos"], p["idx"])
            for c in range(nc):
                q = p["pos"][lab == c]
                if len(q):
                    lights.append(q.mean(0))
    # гирлянда: вместо 60 тысяч треугольников проводов и лампочек - светящиеся "капли" на тех же местах
    lights = np.array(lights)
    if len(lights) > 260:
        lights = lights[np.random.default_rng(3).choice(len(lights), 260, replace=False)]
    V, N, T, I = [], [], [], []
    r = 0.011
    OCT = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], float)
    FACE = [(0, 2, 4), (4, 2, 1), (1, 2, 5), (5, 2, 0), (4, 3, 0), (1, 3, 4), (5, 3, 1), (0, 3, 5)]
    for k, c in enumerate(lights):
        b = len(V)
        for d in OCT:
            V.append(c + d * r); N.append(d); T.append(((k % 4) * 0.25 + 0.125, 0.5))
        I += [(b + a, b + bb, b + cc) for a, bb, cc in FACE]
    if len(V):
        parts.append(dict(pos=np.array(V), nrm=np.array(N), uv=np.array(T), idx=np.array(I), tex="xmas_light.png", flags=EMI))
    tree = np.concatenate([p["pos"] for p in parts if p["tex"] == "xmas_trunk.jpg"])
    o = base_xz(tree, 0.05); o[1] = 0.0
    place(parts, o, SC)
    save("xmas_tree", parts)
    print("  огоньков гирлянды:", len(lights))


# ------------------------------------------------------------------ Plants Ready: снимки растений на скрещённых пластинах
def render_card(pos, col, yaw, size, bounds):
    """вид сбоку без перспективы: точки поверхности растения ложатся на картинку, ближние закрывают дальние"""
    c, s = math.cos(yaw), math.sin(yaw)
    x = pos[:, 0] * c + pos[:, 2] * s
    z = -pos[:, 0] * s + pos[:, 2] * c
    y = pos[:, 1]
    half, h = bounds
    px = np.clip(((x / half) * 0.5 + 0.5) * (size - 1), 0, size - 1).astype(int)
    py = np.clip((1.0 - y / h) * (size - 1), 0, size - 1).astype(int)
    o = np.argsort(z)
    img = np.zeros((size, size, 4))
    img[py[o], px[o], :3] = col[o]; img[py[o], px[o], 3] = 1.0
    # точки ложатся с просветами: закрываем дырочки
    al = ndimage.binary_closing(img[..., 3] > 0.5, iterations=1)
    im = Image.fromarray((img * 255).astype(np.uint8), "RGBA")
    im = bleed(im)
    im.putalpha(Image.fromarray((al * 255).astype(np.uint8)))
    return im


def do_plants():
    print("Plants Ready")
    g = Glb("plants")
    P = g.prims()
    p = P[0]
    tex = np.asarray(g.mat_tex(p["mat"]).convert("RGB")).astype(np.float64) / 255.0
    lab, nc = mm.components(p["pos"], p["idx"])
    # листья одного растения - отдельные куски; собираем их в растения по расстоянию между центрами
    cen = np.zeros((nc, 3)); cnt = np.zeros(nc)
    np.add.at(cen, lab, p["pos"]); np.add.at(cnt, lab, 1)
    cen /= cnt[:, None]
    from scipy.cluster.hierarchy import fcluster, linkage
    Z = linkage(cen[:, [0, 2]], "single")
    cl = fcluster(Z, 0.33, "distance")
    tri_lab = cl[lab[p["idx"][:, 0]] ]
    ids, tri_n = np.unique(tri_lab, return_counts=True)
    plants = []
    for i, n in zip(ids, tri_n):
        m = tri_lab == i
        vv = p["pos"][np.unique(p["idx"][m])]
        e = vv.max(0) - vv.min(0)
        if n > 600 and e[1] > 0.12:
            plants.append((i, n, e, (vv.min(0) + vv.max(0)) / 2))
    plants.sort(key=lambda t: -t[2][1] * max(t[2][0], t[2][2]))
    print("  растений в файле:", len(plants))
    pick = plants[:16:3][:5] if len(plants) >= 13 else plants[:5]
    rng = np.random.default_rng(5)
    CELL = 256
    atlas = Image.new("RGBA", (CELL * 4, CELL * 4), (0, 0, 0, 0))
    k = 0
    for pi, (cid, n, e, c) in enumerate(pick):
        m = tri_lab == cid
        tri = p["idx"][m]
        a = p["pos"][tri]
        ar = 0.5 * np.linalg.norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]), axis=1)
        ns = 500000
        ti = rng.choice(len(ar), ns, p=ar / ar.sum())
        r1 = np.sqrt(rng.random(ns)); r2 = rng.random(ns)
        w = np.c_[1 - r1, r1 * (1 - r2), r1 * r2]
        pos = (a[ti] * w[:, :, None]).sum(1)
        uv = (p["uv"][tri[ti]] * w[:, :, None]).sum(1)
        nn = (p["nrm"][tri[ti]] * w[:, :, None]).sum(1)
        col = tex[(uv[:, 1] % 1.0 * (tex.shape[0] - 1)).astype(int), (uv[:, 0] % 1.0 * (tex.shape[1] - 1)).astype(int)]
        col = np.clip(col * 1.0 * (0.75 + 0.25 * np.abs(nn[:, 1]))[:, None] * (0.7 + 0.3 * np.clip(pos[:, 1:2] / max(e[1], 1e-3), 0, 1)), 0, 1)
        y0 = p["pos"][np.unique(tri)][:, 1].min()
        pos = pos - np.array([c[0], y0, c[2]])
        half = max(e[0], e[2]) * 0.5 * 1.04; h = e[1] * 1.03
        V, N, T, I = [], [], [], []
        for v in range(3):
            yaw = v * math.pi / 3
            im = render_card(pos, col, yaw, CELL - 4, (half, h))
            cx, cy = (k % 4) * CELL + 2, (k // 4) * CELL + 2
            atlas.paste(im, (cx, cy)); k += 1
            u0, u1, v0, v1 = cx / atlas.size[0], (cx + CELL - 4) / atlas.size[0], cy / atlas.size[1], (cy + CELL - 4) / atlas.size[1]
            dx, dz = math.cos(yaw), math.sin(yaw)
            b = len(V)
            V += [(-dx * half, 0, -dz * half), (dx * half, 0, dz * half), (dx * half, h, dz * half), (-dx * half, h, -dz * half)]
            N += [(0, 1, 0)] * 4
            T += [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]
            I += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
        sc = min(2.6, 1.5 / (2 * half))                     # в файле комнатные растения и целые грядки; на газоне - куст до полутора метров
        parts = [dict(pos=np.array(V, float) * sc, nrm=np.array(N, float), uv=np.array(T, float), idx=np.array(I), tex="plants_cards.png", flags=A | TWO | FOL | EVER)]
        save("plant_leaf_" + "abcde"[pi], parts)
    save_png(atlas, "plants_cards.png")


# ------------------------------------------------------------------ трава
def do_grass():
    print("Realtime Grass")
    g = Glb("grass")
    old = os.path.join(OUT, "grass_tuft.png")
    W, H = 512, 256
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    plates = [g.mat_tex(m).convert("RGBA") for m in ("Plate1", "Plate2", "Plate3")]
    # в исходнике травинки растут сверху вниз (корни у верхнего края) - переворачиваем; в пучке - два слоя травинок
    def tuft(a, b, shift):
        t = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
        for src, dx, hh, dark in ((b, shift, 200, 0.78), (a, 0, 256, 1.0)):
            s = src.transpose(Image.FLIP_TOP_BOTTOM)
            rows = np.where((np.asarray(s)[..., 3] > 60).sum(1) > 6)[0]            # пустой верх отрезаем: травинки во всю высоту пучка
            s = s.crop((0, int(rows.min()), s.size[0], s.size[1])).resize((512, hh), Image.LANCZOS)
            s = s.crop((dx, 0, dx + 256, hh))
            arr = np.asarray(s).astype(np.float64); arr[..., :3] *= dark
            s = Image.fromarray(arr.astype(np.uint8), "RGBA")
            t.alpha_composite(s, (0, 256 - hh))
        return t
    left = tuft(plates[0], plates[1], 130)
    right = tuft(plates[2], plates[0], 60)
    # цвет приводим к прежней траве: оттенок газона, времена года и засуха в игре считаются от него
    def tone(im, target=(0.30, 0.345, 0.15)):
        a = np.asarray(im).astype(np.float64) / 255.0
        m = a[..., 3] > 0.5
        mean = a[m][:, :3].mean(0)
        lum = a[..., :3] @ np.array([0.3, 0.59, 0.11])
        lm = lum[m].mean()
        rel = np.clip(lum / lm, 0.35, 2.0)[..., None]
        a[..., :3] = np.clip(0.55 * a[..., :3] / mean * np.array(target) + 0.45 * rel * np.array(target), 0, 1)
        # к корням темнее, кончики светлее и желтее
        y = np.linspace(1.08, 0.58, a.shape[0])[:, None, None]
        a[..., :3] = np.clip(a[..., :3] * y, 0, 1)
        return Image.fromarray((a * 255).astype(np.uint8), "RGBA")
    left, right = tone(left), tone(right)
    # правая половина - с цветами: ромашки из набора Shapespark
    try:
        k = Glb("kit")
        fl = k.mat_tex("flowers-01.001").convert("RGBA")
        a = np.asarray(fl)[..., 3] > 128
        lab, n = ndimage.label(a)
        boxes = ndimage.find_objects(lab)
        boxes = [b for b in boxes if 30 < (b[0].stop - b[0].start) < 200][:9]
        rng = np.random.default_rng(11)
        for i, b in enumerate(boxes):
            d = fl.crop((b[1].start, b[0].start, b[1].stop, b[0].stop)).resize((26, 18), Image.LANCZOS)       # сплюснуты: на траву смотрят сбоку
            x = int(14 + (i % 5) * 46 + rng.integers(-8, 8)); y = int(40 + rng.integers(0, 90))
            right.alpha_composite(d, (x, y))
    except SystemExit:
        pass
    out.paste(left, (0, 0)); out.paste(right, (256, 0))
    out = bleed(out)
    out.save(old, optimize=True)
    print("  grass_tuft.png %d КБ" % (os.path.getsize(old) // 1024))
    ground = g.mat_tex("Material").convert("RGB")
    ground.resize((256, 256), Image.LANCZOS).save(os.path.join(HERE, ".cache", "skf", "grass_ground.jpg"), quality=85)


# ------------------------------------------------------------------ Гонконг: квартал старой торговой улицы


JOBS = {"kit": do_kit, "palms": do_palms, "bamboo": do_bamboo, "xmas": do_xmas, "plants": do_plants, "grass": do_grass}

if __name__ == "__main__":
    for j in (sys.argv[1:] or list(JOBS)):
        JOBS[j]()
