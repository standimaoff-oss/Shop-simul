#!/usr/bin/env python3
"""
ShopSim - подготовка 3D-моделей.

Берёт свободные (CC0) модели Poly Haven в формате glTF, упрощает тяжёлые (у дерева в оригинале
1-4 млн треугольников) и пишет компактные файлы assets/models/*.ssm + текстуры.

    pip install numpy scipy pillow
    python3 tools/make_models.py            # все модели
    python3 tools/make_models.py tree_a     # только одна
    python3 tools/make_models.py items      # только предметы для магазина + assets/items.txt

Исходники кэшируются в tools/.cache/models_src (скачиваются автоматически).

Формат .ssm (little-endian):
    'SSM1', u32 число_частей, f32 bbmin[3], f32 bbmax[3]
    часть: u8 длина_имени, имя текстуры, u32 флаги, u32 вершин, u32 индексов,
           f32 pmin[3], pmax[3], uvmin[2], uvmax[2],
           вершины { u16 pos[3]; i8 nrm[3]; u8 0; u16 uv[2] }, индексы u16
    флаги: 1 альфа-тест, 2 двусторонняя, 4 листва, 8 светится, 16 стекло
"""
import io
import json
import os
import struct
import sys
import urllib.request

import numpy as np
import scipy.sparse as sp
import scipy.sparse.csgraph as cg
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, ".cache", "models_src")
OUT = os.path.join(HERE, "..", "assets", "models")
os.makedirs(SRC, exist_ok=True)
os.makedirs(OUT, exist_ok=True)
UA = {"User-Agent": "ShopSimBuilder/0.2 (game prototype)"}

F_ALPHA, F_TWOSIDED, F_FOLIAGE, F_EMISSIVE, F_GLASS = 1, 2, 4, 8, 16

# ---------------------------------------------------------------------------------------------
#  Что делаем. op:  keep | cluster(h) | cards(keep, scale) | thin(keep, scale) | drop
#  min_ext - выбросить связные куски мельче этого размера (мелкие веточки), м (до масштабирования)
# ---------------------------------------------------------------------------------------------
MODELS = {
    "tree_a": dict(src="island_tree_02", scale=2.3, origin="trunk", tex=512, parts={
        "island_tree_02": dict(op="cluster", h=0.045),
        "island_tree_02_branches": dict(op="cluster", h=0.034, min_ext=0.34),
        "island_tree_02_leaves": dict(op="cards", keep=0.21, scale=2.35, flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="leaves_alpha"),
    }),
    "tree_b": dict(src="island_tree_01", scale=1.75, origin="trunk", tex=512, parts={
        "island_tree_01": dict(op="cluster", h=0.05),
        "island_tree_01_branches": dict(op="cluster", h=0.04, min_ext=0.4),
        "island_tree_01_leaves": dict(op="cards", keep=0.16, scale=2.5, flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="leaves_alpha"),
    }),
    "tree_c": dict(src="jacaranda_tree", scale=0.62, origin="trunk", tex=1024, parts={
        "jacaranda_tree_trunk": dict(op="cluster", h=0.14),
        "jacaranda_tree_branches": dict(op="cluster", h=0.12, min_ext=2.2),
        "jacaranda_tree_leaves": dict(op="cards", keep=0.085, scale=2.5, flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="leaves_alpha"),
    }),
    # шаг 5.7: средние уровни детализации деревьев (от 20 до 70 м): ствол и ветки грубее, листвы втрое меньше, но крупнее
    "tree_a_m": dict(src="island_tree_02", scale=2.3, origin="trunk", tex=512, parts={
        "island_tree_02": dict(op="cluster", h=0.16),
        "island_tree_02_branches": dict(op="cluster", h=0.12, min_ext=0.9),
        "island_tree_02_leaves": dict(op="cards", keep=0.055, scale=4.3, flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="leaves_alpha"),
    }),
    "tree_b_m": dict(src="island_tree_01", scale=1.75, origin="trunk", tex=512, parts={
        "island_tree_01": dict(op="cluster", h=0.18),
        "island_tree_01_branches": dict(op="cluster", h=0.14, min_ext=1.0),
        "island_tree_01_leaves": dict(op="cards", keep=0.042, scale=4.6, flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="leaves_alpha"),
    }),
    "tree_c_m": dict(src="jacaranda_tree", scale=0.62, origin="trunk", tex=1024, parts={
        "jacaranda_tree_trunk": dict(op="cluster", h=0.45),
        "jacaranda_tree_branches": dict(op="cluster", h=0.4, min_ext=5.0),
        "jacaranda_tree_leaves": dict(op="cards", keep=0.022, scale=4.7, flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="leaves_alpha"),
    }),
    "bush_a": dict(src="shrub_02", nodes=["shrub_02_a"], scale=1.0, origin="center", tex=512,
                   parts={"shrub_02": dict(op="keep", flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="Alpha")}),
    "bush_b": dict(src="shrub_02", nodes=["shrub_02_b"], scale=1.0, origin="center", tex=512,
                   parts={"shrub_02": dict(op="keep", flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="Alpha")}),
    "bush_c": dict(src="shrub_02", nodes=["shrub_02_c"], scale=1.0, origin="center", tex=512,
                   parts={"shrub_02": dict(op="keep", flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="Alpha")}),
    "bush_d": dict(src="shrub_02", nodes=["shrub_02_d"], scale=1.0, origin="center", tex=512,
                   parts={"shrub_02": dict(op="keep", flags=F_ALPHA | F_TWOSIDED | F_FOLIAGE, alpha="Alpha")}),
    "lamp_park": dict(src="street_lamp_01", scale=1.0, origin="center", tex=1024, parts={
        "street_lamp_01": dict(op="cluster", h=0.011),
        "street_lamp_01_glass": dict(op="keep", flags=F_TWOSIDED | F_GLASS | F_EMISSIVE),
        "street_lamp_01_bulb": dict(op="keep", flags=F_EMISSIVE),
    }),
    "bench": dict(src="modular_street_seating", scale=1.0, origin="center", tex=512,
                  nodes=["crossbar", "legs_double", "legs_single", "suspended_support_01", "back_support_r", "back_support_l",
                         "arm_rest_01", "arm_rest_02", "seat", "seat_back"], parts={"*": dict(op="cluster", h=0.012)}),
    "bench_wood": dict(src="painted_wooden_bench", scale=1.45, origin="center", tex=512, parts={"*": dict(op="keep")}),
    "bin": dict(src="metal_trash_can", scale=0.8, origin="center", tex=512,
                nodes=["metal_trash_can", "metal_trash_can_handle_left", "metal_trash_can_handle_right"], parts={"*": dict(op="keep", flags=F_TWOSIDED)}),
    "bin_rust": dict(src="metal_trash_can", scale=0.8, origin="center", tex=512,
                     nodes=["metal_trash_can_rust", "metal_trash_can_rust_handle_left", "metal_trash_can_rust_handle_right", "metal_trash_can_rust_lid"],
                     parts={"*": dict(op="keep", flags=F_TWOSIDED)}),
    "utility_box_a": dict(src="utility_box_01", scale=1.25, origin="center", tex=512, parts={"*": dict(op="keep")}),
    "utility_box_b": dict(src="utility_box_02", scale=1.25, origin="center", tex=512, parts={"*": dict(op="keep")}),
    "car_cover": dict(src="covered_car", scale=1.0, origin="center", tex=1024, parts={"*": dict(op="keep", flags=F_TWOSIDED)}),
    "planter": dict(src="planter_box_01", scale=1.5, origin="center", tex=512, parts={"*": dict(op="keep", flags=F_TWOSIDED)}),
    "trashbag": dict(src="trashbag", scale=1.0, origin="center", tex=256, parts={"*": dict(op="keep")}),
    # шаг 5.60: двор частного дома - стол со стульями (Poly Haven, CC0)
    "yard_set": dict(src="outdoor_table_chair_set_01", scale=1.0, origin="center", tex=512, parts={"*": dict(op="keep", flags=F_TWOSIDED)}),
}


# ---------------------------------------------------------------------------------------------
def http(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=180).read()


_files_cache = {}


def api_files(asset):
    if asset not in _files_cache:
        p = os.path.join(SRC, asset, "files.json")
        if not os.path.exists(p):
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "wb").write(http("https://api.polyhaven.com/files/" + asset))
        _files_cache[asset] = json.load(open(p))
    return _files_cache[asset]


def fetch_asset(asset):
    g = api_files(asset)["gltf"]["1k"]["gltf"]
    items = [(asset + ".gltf", g["url"])]
    for k, v in g.get("include", {}).items():
        rest = os.path.basename(k).replace(asset, "")       # в самом имени модели бывает "_metal_", "_disp..."
        if any(t in rest for t in ("_nor_", "_arm_", "_rough_", "_disp", "_metal", "_ao_", "_spec", "_bump", "_emis", "_trans", "_sss", "_mask", "_alpha", "_opacity")):
            continue
        items.append((k, v["url"]))
    for rel, url in items:
        p = os.path.join(SRC, asset, rel)
        if os.path.exists(p) and os.path.getsize(p) > 0:
            continue
        os.makedirs(os.path.dirname(p), exist_ok=True)
        print("   скачиваю", rel)
        open(p, "wb").write(http(url))


def fetch_alpha(asset, key):
    p = os.path.join(SRC, asset, "textures", f"{asset}_{key}.png")
    if not os.path.exists(p):
        v = api_files(asset)[key]["1k"]
        fmt = "jpg" if "jpg" in v else "png"
        os.makedirs(os.path.dirname(p), exist_ok=True)
        im = Image.open(io.BytesIO(http(v[fmt]["url"])))
        if im.mode == "RGBA":
            im = im.split()[3]
        elif im.mode.startswith("I"):
            a = np.asarray(im).astype(np.float32)
            im = Image.fromarray((a / max(a.max(), 1) * 255).astype(np.uint8))
        im.convert("L").save(p)
    return Image.open(p).convert("L")


# ---------------------------------------------------------------------------------------------
CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


class Gltf:
    def __init__(self, path):
        self.dir = os.path.dirname(path)
        self.j = json.load(open(path))
        self.bufs = {}

    def buf(self, i):
        if i not in self.bufs:
            self.bufs[i] = np.memmap(os.path.join(self.dir, self.j["buffers"][i]["uri"]), mode="r")
        return self.bufs[i]

    def acc(self, i):
        a = self.j["accessors"][i]
        bv = self.j["bufferViews"][a["bufferView"]]
        dt, n = CT[a["componentType"]], NC[a["type"]]
        off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        stride = bv.get("byteStride", 0)
        b = self.buf(bv["buffer"])
        size = np.dtype(dt).itemsize * n
        if stride and stride != size:
            raw = np.lib.stride_tricks.as_strided(b[off:], shape=(a["count"], stride), strides=(stride, 1))[:, :size]
            arr = np.ascontiguousarray(raw).view(dt).reshape(a["count"], n)
        else:
            arr = np.frombuffer(b, dtype=dt, count=a["count"] * n, offset=off).reshape(a["count"], n)
        if a.get("normalized"):
            arr = arr.astype(np.float32) / np.iinfo(dt).max
        return arr

    def node_mats(self):
        out = {}

        def mat(n):
            if "matrix" in n:
                return np.array(n["matrix"], np.float64).reshape(4, 4).T
            T, R, S = np.eye(4), np.eye(4), np.eye(4)
            if "translation" in n:
                T[:3, 3] = n["translation"]
            if "rotation" in n:
                x, y, z, w = n["rotation"]
                R[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                             [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                             [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
            if "scale" in n:
                S[0, 0], S[1, 1], S[2, 2] = n["scale"]
            return T @ R @ S

        def rec(i, M):
            n = self.j["nodes"][i]
            W = M @ mat(n)
            out[i] = W
            for c in n.get("children", []):
                rec(c, W)

        for r in self.j["scenes"][self.j.get("scene", 0)]["nodes"]:
            rec(r, np.eye(4))
        return out


def load_parts(asset, nodes=None):
    """-> {имя материала: (pos, nrm, uv, idx)} в мировых координатах модели"""
    g = Gltf(os.path.join(SRC, asset, asset + ".gltf"))
    j = g.j
    acc = {}
    for ni, W in g.node_mats().items():
        n = j["nodes"][ni]
        if "mesh" not in n or (nodes and n.get("name") not in nodes):
            continue
        R = W[:3, :3]
        Rn = np.linalg.inv(R).T
        flip = np.linalg.det(R) < 0
        for p in j["meshes"][n["mesh"]]["primitives"]:
            mat = j["materials"][p["material"]]
            pos = np.asarray(g.acc(p["attributes"]["POSITION"]), np.float64) @ R.T + W[:3, 3]
            nrm = np.asarray(g.acc(p["attributes"]["NORMAL"]), np.float64) @ Rn.T
            nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
            uv = np.asarray(g.acc(p["attributes"]["TEXCOORD_0"]), np.float64).copy()
            tt = mat.get("pbrMetallicRoughness", {}).get("baseColorTexture", {}).get("extensions", {}).get("KHR_texture_transform")
            if tt:
                uv = uv * np.array(tt.get("scale", [1, 1])) + np.array(tt.get("offset", [0, 0]))
            idx = np.asarray(g.acc(p["indices"]), np.int64).reshape(-1, 3)
            if flip:
                idx = idx[:, ::-1]
            a = acc.setdefault(mat["name"], dict(pos=[], nrm=[], uv=[], idx=[], n=0, mat=mat))
            a["pos"].append(pos.astype(np.float32)); a["nrm"].append(nrm.astype(np.float32)); a["uv"].append(uv.astype(np.float32))
            a["idx"].append(idx + a["n"]); a["n"] += len(pos)
    out = {}
    for name, a in acc.items():
        tex = None
        bct = a["mat"].get("pbrMetallicRoughness", {}).get("baseColorTexture")
        if bct is not None:
            tex = j["images"][j["textures"][bct["index"]]["source"]]["uri"]
        out[name] = dict(pos=np.concatenate(a["pos"]), nrm=np.concatenate(a["nrm"]), uv=np.concatenate(a["uv"]),
                         idx=np.concatenate(a["idx"]), tex=tex, mat=a["mat"])
    return out


# ---------------------------------------------------------------------------------------------
def components(pos, idx):
    """связные куски (по совпадающим позициям) -> (метка вершины, число кусков)"""
    key = np.round(pos.astype(np.float64) * 20000).astype(np.int64)
    _, inv = np.unique(key, axis=0, return_inverse=True)
    inv = inv.reshape(-1)
    w = inv[idx]
    n = int(inv.max()) + 1
    A = sp.coo_matrix((np.ones(len(w) * 2, np.int8), (np.r_[w[:, 0], w[:, 1]], np.r_[w[:, 1], w[:, 2]])), shape=(n, n))
    nc, lab = cg.connected_components(A, directed=False)
    return lab[inv], nc


def compact(P, idx):
    used = np.unique(idx)
    remap = np.full(len(P["pos"]), -1, np.int64)
    remap[used] = np.arange(len(used))
    return dict(pos=P["pos"][used], nrm=P["nrm"][used], uv=P["uv"][used], idx=remap[idx])


def drop_small(P, min_ext):
    lab, nc = components(P["pos"], P["idx"])
    mn = np.full((nc, 3), 1e9, np.float32); mx = -mn
    np.minimum.at(mn, lab, P["pos"]); np.maximum.at(mx, lab, P["pos"])
    ok = np.linalg.norm(mx - mn, axis=1) >= min_ext
    return compact(P, P["idx"][ok[lab[P["idx"][:, 0]]]])


def op_cluster(P, h):
    """упрощение слиянием вершин по сетке с шагом h; швы развёртки сохраняются (uv делится на корзины)"""
    pos, uv, idx = P["pos"], P["uv"], P["idx"]
    cell = np.floor(pos / h).astype(np.int64)
    _, cid = np.unique(cell, axis=0, return_inverse=True)
    cid = cid.reshape(-1)
    ncell = int(cid.max()) + 1
    cnt = np.bincount(cid, minlength=ncell).astype(np.float64)
    cpos = np.stack([np.bincount(cid, pos[:, k], ncell) / cnt for k in range(3)], 1)
    ub = np.floor(uv / 0.2).astype(np.int64)
    key = np.stack([cid, ub[:, 0], ub[:, 1]], 1)
    _, vid = np.unique(key, axis=0, return_inverse=True)
    vid = vid.reshape(-1)
    nv = int(vid.max()) + 1
    vc = np.bincount(vid, minlength=nv).astype(np.float64)
    nuv = np.stack([np.bincount(vid, uv[:, k], nv) / vc for k in range(2)], 1)
    nn = np.stack([np.bincount(vid, P["nrm"][:, k], nv) for k in range(3)], 1)
    nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-9)
    v2c = np.zeros(nv, np.int64); v2c[vid] = cid
    t = vid[idx]
    c = cid[idx]
    ok = (c[:, 0] != c[:, 1]) & (c[:, 1] != c[:, 2]) & (c[:, 0] != c[:, 2])
    t = t[ok]
    # одинаковые треугольники - один раз
    _, first = np.unique(np.sort(v2c[t], axis=1), axis=0, return_index=True)
    t = t[np.sort(first)]
    return compact(dict(pos=cpos[v2c].astype(np.float32), nrm=nn.astype(np.float32), uv=nuv.astype(np.float32)), t)


def op_thin(P, keep, scale, rng):
    """оставить часть кусков (хвоя, листья-геометрия), увеличив оставшиеся"""
    lab, nc = components(P["pos"], P["idx"])
    sel = rng.random(nc) < keep
    cnt = np.bincount(lab, minlength=nc).astype(np.float64)
    cen = np.stack([np.bincount(lab, P["pos"][:, k], nc) / np.maximum(cnt, 1) for k in range(3)], 1)
    pos = (cen[lab] + (P["pos"] - cen[lab]) * scale).astype(np.float32)
    Q = dict(pos=pos, nrm=P["nrm"], uv=P["uv"])
    return compact(Q, P["idx"][sel[lab[P["idx"][:, 0]]]])


def op_cards(P, keep, scale, rng):
    """каждый лист (изогнутая сетка из 20-40 треугольников) -> плоская карточка из двух треугольников"""
    lab, nc = components(P["pos"], P["idx"])
    order = np.argsort(lab, kind="stable")
    bounds = np.searchsorted(lab[order], np.arange(nc + 1))
    sel = np.nonzero(rng.random(nc) < keep)[0]
    pos, uv = P["pos"].astype(np.float64), P["uv"].astype(np.float64)
    out_p, out_uv, cens = [], [], []
    for c in sel:
        vi = order[bounds[c]:bounds[c + 1]]
        if len(vi) < 3:
            continue
        p = pos[vi]
        cen = p.mean(0)
        q = p - cen
        _, s, vt = np.linalg.svd(q, full_matrices=False)
        a1, a2 = vt[0], vt[1]
        st = np.stack([q @ a1, q @ a2], 1)
        A = np.c_[st, np.ones(len(st))]
        M, *_ = np.linalg.lstsq(A, uv[vi], rcond=None)
        lo, hi = st.min(0), st.max(0)
        corners = np.array([[lo[0], lo[1]], [hi[0], lo[1]], [hi[0], hi[1]], [lo[0], hi[1]]])
        out_p.append(cen + (corners[:, :1] * a1 + corners[:, 1:] * a2) * scale)
        out_uv.append(np.c_[corners, np.ones(4)] @ M)
        cens.append(cen)
    n = len(out_p)
    pos = np.concatenate(out_p).astype(np.float32)
    uvs = np.concatenate(out_uv).astype(np.float32)
    cens = np.array(cens)
    crown = cens.mean(0)
    rad = np.percentile(np.linalg.norm(cens - crown, axis=1), 90)
    nr = cens - crown + np.array([0, 0.35 * rad, 0])
    nr /= np.maximum(np.linalg.norm(nr, axis=1, keepdims=True), 1e-9)
    nrm = np.repeat(nr, 4, axis=0).astype(np.float32)
    base = np.arange(n)[:, None] * 4
    idx = np.concatenate([base + np.array([0, 1, 2]), base + np.array([0, 2, 3])])
    return dict(pos=pos, nrm=nrm, uv=uvs, idx=idx)


# ---------------------------------------------------------------------------------------------
def bleed(rgb, alpha, iters=16):
    """растягиваем цвет листьев под прозрачные пиксели, чтобы на мип-уровнях не было тёмной каймы"""
    rgb = rgb.astype(np.float32)
    known = alpha > 40
    for _ in range(iters):
        acc = np.zeros_like(rgb); w = np.zeros(alpha.shape, np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            k = np.roll(known, (dy, dx), (0, 1))
            acc += np.roll(rgb, (dy, dx), (0, 1)) * k[..., None]
            w += k
        new = (~known) & (w > 0)
        rgb[new] = acc[new] / w[new][:, None]
        known = known | new
    if (~known).any():
        rgb[~known] = rgb[known].mean(0)
    return rgb


def export_texture(asset, uri, size, alpha_key=None):
    base = os.path.splitext(os.path.basename(uri))[0].replace("_1k", "")
    im = Image.open(os.path.join(SRC, asset, uri)).convert("RGB")
    if alpha_key:
        name = base + ".png"
        a = fetch_alpha(asset, alpha_key)
        if im.size[0] > size:
            im = im.resize((size, size), Image.LANCZOS)
        a = a.resize(im.size, Image.LANCZOS)
        an = np.asarray(a)
        rgb = bleed(np.asarray(im), an)
        Image.fromarray(np.dstack([np.clip(rgb, 0, 255).astype(np.uint8), an])).save(os.path.join(OUT, name), optimize=True)
    else:
        name = base + ".jpg"
        if im.size[0] > size:
            im = im.resize((size, size), Image.LANCZOS)
        im.save(os.path.join(OUT, name), quality=88)
    return name


def write_ssm(path, parts):
    allp = np.concatenate([p["pos"] for p in parts])
    chunks = []
    for p in parts:
        idx = p["idx"]
        # raylib хранит индексы как u16 -> режем на куски до 65535 вершин
        start = 0
        tri_per = 21000
        while start < len(idx):
            sub = idx[start:start + tri_per]
            start += tri_per
            c = compact(p, sub)
            c["tex"], c["flags"] = p["tex"], p["flags"]
            chunks.append(c)
    with open(path, "wb") as f:
        f.write(b"SSM1")
        f.write(struct.pack("<I", len(chunks)))
        f.write(struct.pack("<6f", *allp.min(0), *allp.max(0)))
        for c in chunks:
            nm = c["tex"].encode()
            pmin, pmax = c["pos"].min(0), c["pos"].max(0)
            umin, umax = c["uv"].min(0), c["uv"].max(0)
            f.write(struct.pack("<B", len(nm))); f.write(nm)
            f.write(struct.pack("<III", c["flags"], len(c["pos"]), c["idx"].size))
            f.write(struct.pack("<10f", *pmin, *pmax, *umin, *umax))
            v = np.zeros(len(c["pos"]), dtype=[("p", "<u2", 3), ("n", "i1", 3), ("z", "u1"), ("t", "<u2", 2)])
            v["p"] = np.round((c["pos"] - pmin) / np.maximum(pmax - pmin, 1e-9) * 65535)
            v["n"] = np.round(np.clip(c["nrm"], -1, 1) * 127)
            v["t"] = np.round((c["uv"] - umin) / np.maximum(umax - umin, 1e-9) * 65535)
            f.write(v.tobytes())
            f.write(c["idx"].astype("<u2").tobytes())
    return sum(c["idx"].size // 3 for c in chunks), len(chunks)


def build(name, cfg):
    asset = cfg["src"]
    fetch_asset(asset)
    raw = load_parts(asset, cfg.get("nodes"))
    rng = np.random.default_rng(abs(hash(name)) % 1000 + 7)
    rng = np.random.default_rng(sum(map(ord, name)))
    parts = []
    src_tris = 0
    for mname, P in raw.items():
        rule = cfg["parts"].get(mname) or cfg["parts"].get("*")
        src_tris += len(P["idx"])
        if rule is None or rule["op"] == "drop" or P["tex"] is None:
            continue
        Q = dict(pos=P["pos"], nrm=P["nrm"], uv=P["uv"], idx=P["idx"])
        if rule.get("min_ext"):
            Q = drop_small(Q, rule["min_ext"])
        if rule["op"] == "cluster":
            Q = op_cluster(Q, rule["h"])
        elif rule["op"] == "cards":
            Q = op_cards(Q, rule["keep"], rule["scale"], rng)
        elif rule["op"] == "thin":
            Q = op_thin(Q, rule["keep"], rule["scale"], rng)
        if len(Q["idx"]) == 0:
            continue
        Q["flags"] = rule.get("flags", 0)
        Q["tex"] = export_texture(asset, P["tex"], cfg.get("tex", 512), rule.get("alpha"))
        Q["name"] = mname
        parts.append(Q)
    # начало координат: у дерева - основание ствола, у остального - центр габарита; низ на y = 0
    allp = np.concatenate([p["pos"] for p in parts])
    lo, hi = allp.min(0), allp.max(0)
    if cfg.get("origin") == "trunk":
        base = allp[allp[:, 1] < lo[1] + 0.03 * (hi[1] - lo[1])]
        ox, oz = base[:, 0].mean(), base[:, 2].mean()
    else:
        ox, oz = (lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2
    s = cfg.get("scale", 1.0)
    for p in parts:
        p["pos"] = ((p["pos"] - np.array([ox, lo[1], oz], np.float32)) * s).astype(np.float32)
    tris, nch = write_ssm(os.path.join(OUT, name + ".ssm"), parts)
    allp = np.concatenate([p["pos"] for p in parts])
    sz = allp.max(0) - allp.min(0)
    print(f"{name:14s} {src_tris:8d} -> {tris:6d} треуг., частей {nch}, размер {sz[0]:.2f} x {sz[1]:.2f} x {sz[2]:.2f} м  "
          + ", ".join(f"{p['name'].replace(asset + '_', '') or 'main'}:{len(p['idx'])}" for p in parts))


# =============================================================================================
#  ПРЕДМЕТЫ ДЛЯ МАГАЗИНА (этап 3): каталог оборудования, мебели и товара
#  kind: 0 - стоит на полу, 1 - мелкий (на полу или на полке / столе), 2 - на стене, 3 - на потолке
#  surf: "all" - класть можно на все полки, "top" - только сверху
#  piece: src (модель Poly Haven), nodes, scale, rot (град. вокруг вертикали), cluster (шаг упрощения, м),
#         array (nx, nz) - размножить рядами, gap - зазор, offset (x, y, z), drop - выбросить материалы
# =============================================================================================
def P_(src, **kw):
    d = dict(src=src)
    d.update(kw)
    return d


ITEMS = [
    # --- стеллажи
    dict(id="shelf_steel", name="Стеллаж металлический 0,6 м", cat="Стеллажи", price=6900, kind=0, surf="all", pieces=[P_("steel_frame_shelves_02")]),
    dict(id="shelf_steel_wide", name="Стеллаж металлический 1,1 м", cat="Стеллажи", price=11500, kind=0, surf="all", pieces=[P_("steel_frame_shelves_01", scale=0.1)]),
    dict(id="shelf_steel_drawers", name="Стеллаж с ящиками 2,35 м", cat="Стеллажи", price=24000, kind=0, surf="all", pieces=[P_("steel_frame_shelves_03")]),
    dict(id="rack_metal", name="Стеллаж складской 0,9 м", cat="Стеллажи", price=8700, kind=0, surf="all", pieces=[P_("worn_metal_rack")]),
    dict(id="shelf_display", name="Стеллаж-витрина деревянный", cat="Стеллажи", price=15800, kind=0, surf="all", pieces=[P_("wooden_display_shelves_01", rot=90)]),
    dict(id="shelf_wood", name="Стеллаж деревянный 1 м", cat="Стеллажи", price=5200, kind=0, surf="all", pieces=[P_("Shelf_01")]),
    dict(id="shelf_book", name="Шкаф-стеллаж 1,4 м", cat="Стеллажи", price=9800, kind=0, surf="all", pieces=[P_("wooden_bookshelf_worn", cluster=0.012)]),
    dict(id="shelf_small", name="Этажерка 0,5 м", cat="Стеллажи", price=3400, kind=0, surf="all", pieces=[P_("painted_wooden_shelves")]),
    # --- торговые стеллажи (шаг 5.2): белые металлические, как в магазинах; модели строит этот же файл
    dict(id="gondola", name="Стеллаж торговый пристенный 1 м", cat="Стеллажи", price=7400, kind=0, proc="gondola"),
    dict(id="gondola_narrow", name="Стеллаж торговый узкий 0,66 м", cat="Стеллажи", price=5600, kind=0, proc="gondola_narrow"),
    dict(id="gondola_tall", name="Стеллаж торговый высокий 2,4 м", cat="Стеллажи", price=9900, kind=0, proc="gondola_tall"),
    dict(id="gondola_low", name="Стеллаж островной низкий, двусторонний", cat="Стеллажи", price=10800, kind=0, proc="gondola_low"),
    dict(id="gondola_corner", name="Стеллаж торговый угловой", cat="Стеллажи", price=8900, kind=0, proc="gondola_corner"),
    # --- касса и прилавки
    dict(id="cash_register", name="Кассовый аппарат", cat="Касса и прилавки", price=32000, kind=1, pieces=[P_("CashRegister_01", cluster=0.006, rot=180, drop=["CashRegister_01_glass"])]),
    dict(id="counter_metal", name="Прилавок металлический 2 м", cat="Касса и прилавки", price=18500, kind=0, surf="top", pieces=[P_("metal_office_desk")]),
    dict(id="cabinet", name="Тумба-прилавок 1,2 м", cat="Касса и прилавки", price=9400, kind=0, surf="top", pieces=[P_("painted_wooden_cabinet")]),
    dict(id="drawers", name="Комод-прилавок 1,7 м", cat="Касса и прилавки", price=16200, kind=0, surf="top", pieces=[P_("vintage_wooden_drawer_01")]),
    dict(id="table_big", name="Стол большой 2,4 м", cat="Касса и прилавки", price=12800, kind=0, surf="top", pieces=[P_("painted_wooden_table")]),
    dict(id="table_low", name="Подиум деревянный 1,8 м", cat="Касса и прилавки", price=6100, kind=0, surf="top", pieces=[P_("WoodenTable_01")]),
    dict(id="coffee_cart", name="Кофейная стойка", cat="Касса и прилавки", price=86000, kind=0, pieces=[P_("CoffeeCart_01", cluster=0.012)]),
    # --- техника
    dict(id="tv_wall", name="ТВ-панель на стену 50\"", cat="Техника", price=38000, kind=2, proc="tv_wall"),
    dict(id="computer", name="Компьютер (управление магазином)", cat="Техника", price=45000, kind=1, proc="computer"),
    dict(id="tv_crt", name="Телевизор", cat="Техника", price=14500, kind=1, pieces=[P_("Television_01")]),
    dict(id="tv_small", name="Телевизор малый", cat="Техника", price=9800, kind=1, pieces=[P_("television_02")]),
    dict(id="boombox", name="Магнитола", cat="Техника", price=7600, kind=1, pieces=[P_("boombox", cluster=0.004)]),
    dict(id="camera", name="Камера наблюдения", cat="Техника", price=6900, kind=2, pieces=[P_("security_camera_01", cluster=0.004, drop=["security_camera_01_glass"])]),
    dict(id="wall_clock", name="Часы настенные", cat="Техника", price=1900, kind=2, pieces=[P_("wall_clock", drop=["wall_clock_glass"])]),
    dict(id="ceiling_fan", name="Вентилятор потолочный", cat="Техника", price=8200, kind=3, pieces=[P_("ceiling_fan", cluster=0.008)]),
    dict(id="lamp_ceiling", name="Светильник подвесной", cat="Техника", price=5400, kind=3, pieces=[P_("modern_ceiling_lamp_01")]),
    # --- мебель
    dict(id="chair_wood", name="Стул деревянный", cat="Мебель", price=2300, kind=0, pieces=[P_("painted_wooden_chair_01")]),
    dict(id="chair_plastic", name="Стул пластиковый", cat="Мебель", price=1200, kind=0, pieces=[P_("plastic_monobloc_chair_01")]),
    dict(id="stool_metal", name="Табурет металлический", cat="Мебель", price=2900, kind=0, pieces=[P_("metal_stool_01", cluster=0.006)]),
    dict(id="sofa", name="Диван", cat="Мебель", price=21000, kind=0, pieces=[P_("Sofa_01")]),
    dict(id="cabinet_tall", name="Шкаф высокий", cat="Мебель", price=13500, kind=0, pieces=[P_("painted_wooden_cabinet_02", scale=0.84)]),
    # --- склад и хозяйство
    dict(id="cart", name="Тележка складская", cat="Склад", price=14000, kind=0, surf="top", pieces=[P_("industrial_storage_cart", cluster=0.01)]),
    dict(id="box_cardboard", name="Коробка картонная", cat="Склад", price=150, kind=1, pieces=[P_("cardboard_box_01", cluster=0.008)]),
    dict(id="crate_plastic", name="Ящик пластиковый", cat="Склад", price=450, kind=1, pieces=[P_("plastic_crate_02")]),
    dict(id="crate_wood", name="Ящик деревянный", cat="Склад", price=1300, kind=0, pieces=[P_("wooden_crate_02")]),
    dict(id="wet_floor_sign", name="Табличка «Мокрый пол»", cat="Склад", price=650, kind=0, solid=False, pieces=[P_("WetFloorSign_01")]),
    dict(id="extinguisher", name="Огнетушитель", cat="Склад", price=2100, kind=1, pieces=[P_("korean_fire_extinguisher_01", cluster=0.005)]),
    dict(id="plant_small", name="Растение в горшке", cat="Склад", price=900, kind=1, pieces=[P_("potted_plant_04", scale=1.6)]),
    dict(id="first_aid", name="Аптечка", cat="Склад", price=1800, kind=1, pieces=[P_("medical_box")]),
    # --- товар (выкладывается на полки вручную)
    dict(id="goods_condensed", units=10, name="Сгущёнка, 10 банок", cat="Товар", price=1100, kind=1, tex=256,
         pieces=[P_("russian_food_cans_01", nodes=["russian_food_cans_01_can_cond"], scale=1.9, array=(5, 2), gap=0.008)]),
    dict(id="goods_fish", units=10, name="Рыбные консервы, 10 банок", cat="Товар", price=1500, kind=1, tex=256,
         pieces=[P_("russian_food_cans_01", nodes=["russian_food_cans_01_can_fish"], scale=1.9, array=(5, 2), gap=0.008)]),
    dict(id="goods_salt", units=8, name="Соль, 8 пачек", cat="Товар", price=320, kind=1, tex=256,
         pieces=[P_("russian_food_cans_01", nodes=["russian_food_cans_01_salt_box"], scale=1.9, array=(4, 2), gap=0.008)]),
    dict(id="goods_grocery", units=12, name="Бакалея: молоко, томаты, фасоль, сардины", cat="Товар", price=2400, kind=1, tex=512,
         pieces=[P_("long_life_food", array=(1, 3), gap=0.012)]),
    dict(id="goods_cheese", units=9, name="Сыр плавленый, 9 коробок", cat="Товар", price=1350, kind=1, tex=256,
         pieces=[P_("CheeseBox_01", array=(3, 3), gap=0.01)]),
    dict(id="goods_bleach", units=8, name="Отбеливатель, 8 бутылок", cat="Товар", price=1280, kind=1, tex=256,
         pieces=[P_("bleach_bottle", cluster=0.007, array=(4, 2), gap=0.012)]),
    dict(id="goods_cleaner", units=8, name="Чистящее средство, 8 бутылок", cat="Товар", price=1760, kind=1, tex=256,
         pieces=[P_("multi_cleaner_bottle", cluster=0.009, array=(4, 2), gap=0.012)]),
    dict(id="goods_water", units=6, name="Вода 5 л, 6 бутылей", cat="Товар", price=840, kind=1, tex=256,
         pieces=[P_("plastic_bottle_gallon", cluster=0.012, array=(3, 2), gap=0.015)]),
    dict(id="goods_spray", units=12, name="Краска-аэрозоль, 2 ряда", cat="Товар", price=2600, kind=1, tex=256,
         pieces=[P_("spray_paint_bottles", cluster=0.004, array=(2, 2), gap=0.012)]),
    dict(id="goods_apples", units=20, name="Яблоки, ящик", cat="Товар", price=1900, kind=1, tex=256,
         pieces=[P_("plastic_crate_02"), P_("food_apple_01", cluster=0.012, array=(4, 3), gap=0.012, offset=(0, 0.075, 0), jitter=1.0)]),
    # --- шаг 5.3: товар, который открывается по мере роста магазина (свои модели), и оборудование под него
    dict(id="goods_notebooks", units=20, name="Тетради, 20 штук", cat="Товар", price=560, kind=1, proc="goods:notebooks"),
    dict(id="goods_pens", units=12, name="Ручки, 12 наборов", cat="Товар", price=540, kind=1, proc="goods:pens"),
    dict(id="goods_paper", units=5, name="Бумага А4, 5 пачек", cat="Товар", price=1300, kind=1, proc="goods:paper"),
    dict(id="goods_milk", units=8, name="Молоко 1 л, 8 пакетов", cat="Товар", price=500, kind=1, proc="goods:milk"),
    dict(id="goods_yogurt", units=12, name="Йогурт, 12 стаканчиков", cat="Товар", price=384, kind=1, proc="goods:yogurt"),
    dict(id="goods_sausage", units=6, name="Колбаса варёная, 6 батонов", cat="Товар", price=1860, kind=1, proc="goods:sausage"),
    dict(id="goods_meat", units=6, name="Мясо охлаждённое, 6 лотков", cat="Товар", price=2040, kind=1, proc="goods:meat"),
    dict(id="goods_dumplings", units=8, name="Пельмени, 8 пачек", cat="Товар", price=1520, kind=1, proc="goods:dumplings"),
    dict(id="goods_icecream", units=12, name="Мороженое, 12 брикетов", cat="Товар", price=576, kind=1, proc="goods:icecream"),
    dict(id="goods_phones", units=4, name="Смартфоны, 4 штуки", cat="Товар", price=46000, kind=1, proc="goods:phones"),
    dict(id="goods_headphones", units=6, name="Наушники, 6 коробок", cat="Товар", price=11400, kind=1, proc="goods:headphones"),
    dict(id="goods_powerbank", units=8, name="Внешние аккумуляторы, 8 штук", cat="Товар", price=7600, kind=1, proc="goods:powerbank"),
    dict(id="fridge_open", name="Холодильная горка 1,25 м", cat="Холод и витрины", price=68000, kind=0, proc="fridge"),
    dict(id="freezer_chest", name="Ларь морозильный 1,2 м", cat="Холод и витрины", price=42000, kind=0, proc="freezer"),
    dict(id="showcase_lock", name="Витрина для электроники с замком", cat="Холод и витрины", price=36000, kind=0, proc="showcase"),
    # --- шаг 5.5: предметы из tools/items_extra.py (стили стеллажей, одежда, мясо, пекарня, декор)
    dict(id="rack_loft", name="Стеллаж «Лофт»: металл и дуб 1,2 м", cat="Стеллажи", price=14900, kind=0, proc="x:rack_loft"),
    dict(id="rack_scandi", name="Стеллаж «Сканди»: белый с берёзой 1 м", cat="Стеллажи", price=12400, kind=0, proc="x:rack_scandi"),
    dict(id="rack_classic", name="Шкаф-витрина «Классика», тёмное дерево", cat="Стеллажи", price=23500, kind=0, proc="x:rack_classic"),
    dict(id="rack_cube", name="Стеллаж-соты белый, 12 ячеек", cat="Стеллажи", price=16800, kind=0, proc="x:rack_cube"),
    dict(id="rack_wire", name="Стеллаж сетчатый чёрный 0,9 м", cat="Стеллажи", price=8900, kind=0, proc="x:rack_wire"),
    dict(id="table_promo", name="Промо-стол двухъярусный, дуб", cat="Стеллажи", price=9800, kind=0, proc="x:table_promo"),
    dict(id="bin_dump", name="Корзина-накопитель «Распродажа»", cat="Стеллажи", price=5200, kind=0, proc="x:bin_dump"),
    dict(id="crate_stand", name="Овощной развал, ящики в два яруса", cat="Стеллажи", price=11200, kind=0, proc="x:crate_stand"),
    dict(id="rail_single", name="Вешало напольное хром 1,2 м", cat="Одежда", price=6400, kind=0, proc="x:rail_single"),
    dict(id="rail_loft", name="Вешало «Лофт» с полкой 1,4 м", cat="Одежда", price=11800, kind=0, proc="x:rail_loft"),
    dict(id="mannequin", name="Манекен", cat="Одежда", price=9500, kind=0, proc="x:mannequin"),
    dict(id="fitting_room", name="Примерочная кабина", cat="Одежда", price=28000, kind=0, proc="x:fitting_room"),
    dict(id="mirror_floor", name="Зеркало напольное", cat="Одежда", price=7200, kind=0, proc="x:mirror_floor"),
    dict(id="goods_tshirts", units=6, name="Футболки на плечиках, 6 штук", cat="Товар", price=2700, kind=1, proc="x:tshirts"),
    dict(id="goods_jackets", units=4, name="Куртки на плечиках, 4 штуки", cat="Товар", price=11200, kind=1, proc="x:jackets"),
    dict(id="goods_jeans", units=8, name="Джинсы, 8 штук", cat="Товар", price=9600, kind=1, proc="x:jeans"),
    dict(id="goods_shoes", units=6, name="Обувь, 6 коробок", cat="Товар", price=10800, kind=1, proc="x:shoes"),
    dict(id="meat_counter", name="Витрина мясная охлаждаемая 1,5 м", cat="Холод и витрины", price=94000, kind=0, proc="x:meat_counter"),
    dict(id="goods_chicken", units=6, name="Цыплёнок охлаждённый, 6 лотков", cat="Товар", price=1500, kind=1, proc="x:chicken"),
    dict(id="goods_mince", units=8, name="Фарш домашний, 8 лотков", cat="Товар", price=1760, kind=1, proc="x:mince"),
    dict(id="oven_bakery", name="Печь конвекционная на подставке", cat="Пекарня", price=78000, kind=0, proc="x:oven"),
    dict(id="bakery_counter", name="Хлебный стеллаж «Свежий хлеб»", cat="Пекарня", price=21000, kind=0, proc="x:bakery_counter"),
    dict(id="bakery_case", name="Прилавок-витрина для выпечки", cat="Пекарня", price=46000, kind=0, proc="x:bakery_case"),
    dict(id="dough_baguette", units=12, name="Багет замороженный, 12 заготовок", cat="Товар", price=300, kind=1, proc="x:dough_baguette"),
    dict(id="dough_croissant", units=16, name="Круассан замороженный, 16 заготовок", cat="Товар", price=560, kind=1, proc="x:dough_croissant"),
    dict(id="dough_bun", units=16, name="Булочка с корицей замороженная, 16 заготовок", cat="Товар", price=400, kind=1, proc="x:dough_bun"),
    dict(id="dough_loaf", units=10, name="Хлеб деревенский замороженный, 10 заготовок", cat="Товар", price=320, kind=1, proc="x:dough_loaf"),
    dict(id="bread_baguette", units=6, name="Багет свежий, 6 штук", cat="Товар", price=150, kind=1, proc="x:bread_baguette"),
    dict(id="bread_croissant", units=8, name="Круассаны свежие, 8 штук", cat="Товар", price=280, kind=1, proc="x:bread_croissant"),
    dict(id="bread_bun", units=8, name="Булочки с корицей, 8 штук", cat="Товар", price=200, kind=1, proc="x:bread_bun"),
    dict(id="bread_loaf", units=5, name="Хлеб деревенский, 5 буханок", cat="Товар", price=160, kind=1, proc="x:bread_loaf"),
    # шаг 5.6: киоск и уличная еда
    dict(id="shawarma_station", name="Станция для шаурмы: вертел, гриль, стол", cat="Уличная еда", price=68000, kind=0, proc="x:shawarma_station"),
    dict(id="hotdog_grill", name="Гриль роликовый для хот-догов со столом", cat="Уличная еда", price=34000, kind=0, proc="x:hotdog_grill"),
    dict(id="microwave", name="Микроволновая печь на тумбе", cat="Уличная еда", price=14500, kind=0, proc="x:microwave"),
    dict(id="hot_case", name="Тепловая витрина 0,9 м", cat="Уличная еда", price=38000, kind=0, proc="x:hot_case"),
    dict(id="ing_meat", units=30, name="Мясо для шаурмы, 30 порций", cat="Уличная еда", price=1650, kind=1, proc="x:fb_meat"),
    dict(id="ing_lavash", units=30, name="Лаваш, 30 листов", cat="Уличная еда", price=360, kind=1, proc="x:fb_lavash"),
    dict(id="ing_veg", units=30, name="Овощи и соус для шаурмы, 30 порций", cat="Уличная еда", price=690, kind=1, proc="x:fb_veg"),
    dict(id="ing_sausage", units=40, name="Сосиски для хот-догов, 40 штук", cat="Уличная еда", price=1120, kind=1, proc="x:fb_sausage"),
    dict(id="ing_bun", units=40, name="Булочки для хот-догов, 40 штук", cat="Уличная еда", price=480, kind=1, proc="x:fb_bun"),
    dict(id="ing_sauce", units=40, name="Кетчуп и горчица, 40 порций", cat="Уличная еда", price=200, kind=1, proc="x:fb_sauce"),
    dict(id="frz_pie", units=12, name="Пирожки с картошкой замороженные, 12 штук", cat="Уличная еда", price=300, kind=1, proc="x:fb_pie"),
    dict(id="frz_samsa", units=10, name="Самса замороженная, 10 штук", cat="Уличная еда", price=420, kind=1, proc="x:fb_samsa"),
    dict(id="frz_sosiska", units=12, name="Сосиска в тесте замороженная, 12 штук", cat="Уличная еда", price=384, kind=1, proc="x:fb_sosiska"),
    dict(id="hot_pie", units=6, name="Пирожки с картошкой горячие, 6 штук", cat="Товар", price=150, kind=1, proc="x:hot_pie"),
    dict(id="hot_samsa", units=5, name="Самса горячая, 5 штук", cat="Товар", price=210, kind=1, proc="x:hot_samsa"),
    dict(id="hot_sosiska", units=6, name="Сосиска в тесте горячая, 6 штук", cat="Товар", price=192, kind=1, proc="x:hot_sosiska"),
    dict(id="dish_shawarma", units=1, name="Шаурма", cat="Товар", price=90, kind=1, proc="x:p_shawarma"),
    dict(id="dish_hotdog", units=1, name="Хот-дог", cat="Товар", price=45, kind=1, proc="x:p_hotdog"),
    dict(id="prop_lavash", name="Лаваш на доске", cat="Товар", price=0, kind=1, proc="x:p_lavash"),
    dict(id="prop_open", name="Шаурма раскрытая", cat="Товар", price=0, kind=1, proc="x:p_open"),
    dict(id="prop_sausage", name="Сосиска на гриле", cat="Товар", price=0, kind=1, proc="x:p_sausage"),
    dict(id="prop_bun", name="Булочка", cat="Товар", price=0, kind=1, proc="x:p_bun"),
    dict(id="goods_soda", units=12, name="Газировка 0,5 л, 12 бутылок", cat="Товар", price=540, kind=1, proc="x:soda"),
    dict(id="goods_chips", units=10, name="Чипсы, 10 пачек", cat="Товар", price=600, kind=1, proc="x:chips"),
    dict(id="goods_choco", units=24, name="Шоколадные батончики, 24 штуки", cat="Товар", price=720, kind=1, proc="x:choco"),
    dict(id="rug", name="Ковёр 2 × 1,4 м", cat="Декор", price=6800, kind=0, solid=False, proc="x:rug"),
    dict(id="poster_sale", name="Плакат «Скидки»", cat="Декор", price=1500, kind=2, proc="x:poster_sale"),
    dict(id="poster_bread", name="Плакат «Свежая выпечка»", cat="Декор", price=1500, kind=2, proc="x:poster_bread"),
    dict(id="poster_fashion", name="Плакат «Новая коллекция»", cat="Декор", price=1500, kind=2, proc="x:poster_fashion"),
    dict(id="board_chalk", name="Штендер меловой", cat="Декор", price=3200, kind=0, proc="x:board_chalk"),
    dict(id="banner_rollup", name="Ролл-ап «Акция»", cat="Декор", price=4200, kind=0, proc="x:banner_rollup"),
    dict(id="lamp_floor", name="Торшер", cat="Декор", price=5600, kind=0, proc="x:lamp_floor"),
    dict(id="basket_stack", name="Стопка покупательских корзин", cat="Декор", price=3800, kind=0, proc="x:basket_stack"),
    dict(id="screen_divider", name="Ширма реечная, дуб", cat="Декор", price=8400, kind=0, proc="x:screen_divider"),
    dict(id="bench_soft", name="Банкетка мягкая", cat="Декор", price=7400, kind=0, proc="x:bench_soft"),
    # --- шаг 5.38: ресторан (tools/items_extra.py)
    dict(id="resto_table2", name="Стол на двоих со стульями", cat="Ресторан", price=14500, kind=0, proc="x:resto_table2"),
    dict(id="resto_table4", name="Стол на четверых со стульями", cat="Ресторан", price=24800, kind=0, proc="x:resto_table4"),
    dict(id="resto_booth", name="Кабинка: стол и два дивана, на четверых", cat="Ресторан", price=39500, kind=0, proc="x:resto_booth"),
    dict(id="resto_stove", name="Плита ресторанная с вытяжкой", cat="Ресторан", price=86000, kind=0, proc="x:resto_stove"),
    dict(id="resto_pass", name="Стол раздаточный с подогревом", cat="Ресторан", price=31000, kind=0, proc="x:resto_pass"),
    dict(id="resto_bar", name="Барная стойка 1,8 м", cat="Ресторан", price=58000, kind=0, proc="x:resto_bar"),
    dict(id="bar_stool", name="Стул барный", cat="Ресторан", price=4200, kind=0, proc="x:bar_stool"),
    dict(id="resto_chair", name="Стул ресторанный", cat="Ресторан", price=3900, kind=0, proc="x:resto_chair"),
    dict(id="resto_plate0", name="Блюдо 0", cat="Товар", price=0, kind=1, proc="x:resto_plate0"),
    dict(id="resto_plate1", name="Блюдо 1", cat="Товар", price=0, kind=1, proc="x:resto_plate1"),
    dict(id="resto_plate2", name="Блюдо 2", cat="Товар", price=0, kind=1, proc="x:resto_plate2"),
    dict(id="resto_plate3", name="Блюдо 3", cat="Товар", price=0, kind=1, proc="x:resto_plate3"),
    dict(id="resto_plate4", name="Блюдо 4", cat="Товар", price=0, kind=1, proc="x:resto_plate4"),
    dict(id="resto_plate5", name="Блюдо 5", cat="Товар", price=0, kind=1, proc="x:resto_plate5"),
    dict(id="resto_plate6", name="Блюдо 6", cat="Товар", price=0, kind=1, proc="x:resto_plate6"),
    dict(id="resto_plate7", name="Блюдо 7", cat="Товар", price=0, kind=1, proc="x:resto_plate7"),
    dict(id="sign_meat", name="Указатель отдела «Мясо»", cat="Декор", price=3900, kind=3, proc="x:sign_meat"),
    dict(id="sign_bakery", name="Указатель отдела «Выпечка»", cat="Декор", price=3900, kind=3, proc="x:sign_bakery"),
    dict(id="sign_clothes", name="Указатель отдела «Одежда»", cat="Декор", price=3900, kind=3, proc="x:sign_clothes"),
    dict(id="sign_milk", name="Указатель отдела «Молоко»", cat="Декор", price=3900, kind=3, proc="x:sign_milk"),
    dict(id="sign_veg", name="Указатель отдела «Овощи и фрукты»", cat="Декор", price=3900, kind=3, proc="x:sign_veg"),
    # --- шаг 5.15: обстановка квартиры (модели Poly Haven и свои из tools/items_home.py)
    dict(id="bed_single", name="Кровать односпальная", cat="Дом: мебель", price=14500, kind=0, proc="h:bed_single"),
    dict(id="bed_double", name="Кровать двуспальная", cat="Дом: мебель", price=26800, kind=0, proc="h:bed_double"),
    dict(id="bed_gothic", name="Кровать резная двуспальная", cat="Дом: мебель", price=64000, kind=0, pieces=[P_("GothicBed_01", cluster=0.02)]),
    dict(id="daybed", name="Кушетка", cat="Дом: мебель", price=17500, kind=0, pieces=[P_("vintage_day_bed")]),
    dict(id="sofa_two", name="Диван двухместный", cat="Дом: мебель", price=28500, kind=0, pieces=[P_("sofa_02")]),
    dict(id="sofa_big", name="Диван большой", cat="Дом: мебель", price=46000, kind=0, pieces=[P_("sofa_03", cluster=0.012)]),
    dict(id="armchair", name="Кресло классическое", cat="Дом: мебель", price=15800, kind=0, pieces=[P_("ArmChair_01")]),
    dict(id="armchair_green", name="Кресло зелёное", cat="Дом: мебель", price=13200, kind=0, pieces=[P_("GreenChair_01")]),
    dict(id="armchair_modern", name="Кресло современное", cat="Дом: мебель", price=18900, kind=0, pieces=[P_("modern_arm_chair_01", cluster=0.012)]),
    dict(id="lounge_chair", name="Кресло для отдыха", cat="Дом: мебель", price=24500, kind=0, pieces=[P_("mid_century_lounge_chair")]),
    dict(id="rocking_chair", name="Кресло-качалка", cat="Дом: мебель", price=11900, kind=0, pieces=[P_("Rockingchair_01", cluster=0.01)]),
    dict(id="ottoman", name="Пуф", cat="Дом: мебель", price=5400, kind=0, pieces=[P_("Ottoman_01")]),
    dict(id="stenka", name="Стенка мебельная 3 м", cat="Дом: мебель", price=58000, kind=0, proc="h:stenka"),
    dict(id="wardrobe_slide", name="Шкаф-купе с зеркалом", cat="Дом: мебель", price=32500, kind=0, proc="h:wardrobe_slide"),
    dict(id="wardrobe", name="Шкаф платяной резной", cat="Дом: мебель", price=41000, kind=0, pieces=[P_("GothicCabinet_01", scale=0.82, cluster=0.015)]),
    dict(id="commode", name="Комод", cat="Дом: мебель", price=16400, kind=0, surf="top", pieces=[P_("GothicCommode_01")]),
    dict(id="console", name="Консоль", cat="Дом: мебель", price=19800, kind=0, surf="top", pieces=[P_("ClassicConsole_01", cluster=0.01)]),
    dict(id="tv_stand", name="Тумба под телевизор", cat="Дом: мебель", price=9800, kind=0, surf="top", pieces=[P_("WoodenTable_03")]),
    dict(id="sideboard", name="Тумба длинная 2,4 м", cat="Дом: мебель", price=27500, kind=0, surf="top", pieces=[P_("modern_wooden_cabinet", cluster=0.012)]),
    dict(id="nightstand", name="Тумбочка прикроватная", cat="Дом: мебель", price=5900, kind=0, surf="top", pieces=[P_("ClassicNightstand_01")]),
    dict(id="nightstand_painted", name="Тумбочка крашеная", cat="Дом: мебель", price=3200, kind=0, surf="top", pieces=[P_("painted_wooden_nightstand")]),
    dict(id="desk", name="Стол письменный", cat="Дом: мебель", price=11200, kind=0, proc="h:desk"),
    dict(id="table_round", name="Стол круглый", cat="Дом: мебель", price=9600, kind=0, surf="top", pieces=[P_("round_wooden_table_02")]),
    dict(id="table_dining", name="Стол обеденный", cat="Дом: мебель", price=15400, kind=0, surf="top", pieces=[P_("dining_table", scale=0.82)]),
    dict(id="table_kitchen", name="Стол кухонный", cat="Дом: мебель", price=6200, kind=0, surf="top", pieces=[P_("wooden_table_02")]),
    dict(id="coffee_table", name="Столик журнальный", cat="Дом: мебель", price=7800, kind=0, surf="top", pieces=[P_("modern_coffee_table_01", rot=90)]),
    dict(id="coffee_table_round", name="Столик журнальный круглый", cat="Дом: мебель", price=8900, kind=0, surf="top", pieces=[P_("coffee_table_round_01", scale=0.7)]),
    dict(id="side_table", name="Столик приставной", cat="Дом: мебель", price=4600, kind=0, surf="top", pieces=[P_("side_table_01")]),
    dict(id="chair_dining", name="Стул с высокой спинкой", cat="Дом: мебель", price=3400, kind=0, pieces=[P_("painted_wooden_chair_02")]),
    dict(id="stool_wood", name="Табурет", cat="Дом: мебель", price=1400, kind=0, pieces=[P_("painted_wooden_stool")]),
    dict(id="screen_folding", name="Ширма", cat="Дом: мебель", price=8700, kind=0, pieces=[P_("chinese_screen_panels")]),
    # --- шаг 5.43: сантехника, кухня, прихожая и ещё мебель (tools/items_home2.py)
    dict(id="bookcase", name="Стеллаж книжный", cat="Дом: мебель", price=12400, kind=0, proc="h:bookcase"),
    dict(id="sofa_corner", name="Диван угловой", cat="Дом: мебель", price=64500, kind=0, proc="h:sofa_corner"),
    dict(id="wardrobe_white", name="Шкаф трёхдверный белый", cat="Дом: мебель", price=36800, kind=0, proc="h:wardrobe_white"),
    dict(id="dresser_white", name="Комод белый", cat="Дом: мебель", price=13900, kind=0, proc="h:dresser_white"),
    dict(id="aquarium", name="Аквариум на тумбе", cat="Дом: мебель", price=28500, kind=0, proc="h:aquarium"),
    dict(id="bath", name="Ванна с душем", cat="Дом: сантехника", price=42000, kind=0, proc="h:bath"),
    dict(id="shower_cabin", name="Душевая кабина", cat="Дом: сантехника", price=56000, kind=0, proc="h:shower_cabin"),
    dict(id="toilet", name="Унитаз", cat="Дом: сантехника", price=14800, kind=0, proc="h:toilet"),
    dict(id="sink_pedestal", name="Раковина на пьедестале", cat="Дом: сантехника", price=9600, kind=0, proc="h:sink_pedestal"),
    dict(id="bath_mirror", name="Зеркало с полкой и подсветкой", cat="Дом: сантехника", price=5200, kind=2, proc="h:bath_mirror"),
    dict(id="towel_rail", name="Полотенцесушитель", cat="Дом: сантехника", price=6900, kind=2, proc="h:towel_rail"),
    dict(id="bath_cabinet", name="Пенал для ванной", cat="Дом: сантехника", price=8400, kind=0, proc="h:bath_cabinet"),
    dict(id="kitchen_base", name="Кухонная тумба 60 см", cat="Дом: кухня", price=9800, kind=0, proc="h:kitchen_base"),
    dict(id="kitchen_drawers", name="Кухонная тумба с ящиками", cat="Дом: кухня", price=12600, kind=0, proc="h:kitchen_drawers"),
    dict(id="kitchen_sink", name="Тумба с мойкой", cat="Дом: кухня", price=16500, kind=0, proc="h:kitchen_sink"),
    dict(id="stove", name="Плита с духовкой", cat="Дом: кухня", price=31500, kind=0, proc="h:stove"),
    dict(id="kitchen_wall", name="Шкаф навесной 60 см", cat="Дом: кухня", price=7400, kind=2, proc="h:kitchen_wall"),
    dict(id="hood", name="Вытяжка", cat="Дом: кухня", price=11800, kind=2, proc="h:hood"),
    dict(id="fridge_home", name="Холодильник двухкамерный", cat="Дом: кухня", price=46500, kind=0, proc="h:fridge_home"),
    dict(id="shoe_rack", name="Обувница", cat="Дом: прихожая", price=4900, kind=0, proc="h:shoe_rack"),
    dict(id="coat_rack", name="Вешалка настенная с полкой", cat="Дом: прихожая", price=5600, kind=2, proc="h:coat_rack"),
    dict(id="hall_mirror", name="Зеркало в рост", cat="Дом: прихожая", price=6800, kind=2, proc="h:hall_mirror"),
    dict(id="chandelier", name="Люстра на пять рожков", cat="Дом: свет и техника", price=7900, kind=3, proc="h:chandelier"),
    dict(id="lantern_chandelier", name="Люстра-фонарь", cat="Дом: свет и техника", price=11500, kind=3, pieces=[P_("lantern_chandelier_01", cluster=0.008)]),
    dict(id="lamp_shade", name="Торшер с абажуром", cat="Дом: свет и техника", price=4800, kind=0, proc="h:lamp_shade"),
    dict(id="lamp_table", name="Лампа настольная", cat="Дом: свет и техника", price=2400, kind=1, proc="h:lamp_table"),
    dict(id="sconce", name="Бра", cat="Дом: свет и техника", price=1900, kind=2, proc="h:sconce"),
    dict(id="tv_flat", name="Телевизор плоский 43\"", cat="Дом: свет и техника", price=29900, kind=1, proc="h:tv_flat"),
    dict(id="washer", name="Стиральная машина", cat="Дом: свет и техника", price=27500, kind=0, proc="h:washer"),
    dict(id="laptop", name="Ноутбук", cat="Дом: свет и техника", price=38000, kind=1, tex=256, pieces=[P_("classic_laptop", cluster=0.006, scale=0.6)]),
    dict(id="game_console", name="Игровая приставка", cat="Дом: свет и техника", price=34000, kind=1, tex=256, pieces=[P_("gaming_console", cluster=0.005)]),
    dict(id="kettle", name="Чайник электрический", cat="Дом: свет и техника", price=2100, kind=1, tex=256, pieces=[P_("vintage_electric_kettle", cluster=0.005)]),
    dict(id="alarm_clock", name="Будильник", cat="Дом: свет и техника", price=900, kind=1, tex=256, pieces=[P_("alarm_clock_01", cluster=0.004)]),
    dict(id="clock_floor", name="Часы напольные", cat="Дом: свет и техника", price=36000, kind=0, pieces=[P_("vintage_grandfather_clock_01", cluster=0.012)]),
    dict(id="carpet_red", name="Ковёр красный 2 × 3 м", cat="Дом: ковры и декор", price=12800, kind=0, solid=False, proc="h:carpet_red"),
    dict(id="carpet_brown", name="Ковёр коричневый 1,6 × 2,2 м", cat="Дом: ковры и декор", price=8400, kind=0, solid=False, proc="h:carpet_brown"),
    dict(id="carpet_wall", name="Ковёр на стену", cat="Дом: ковры и декор", price=9900, kind=2, proc="h:carpet_wall"),
    dict(id="carpet_runner", name="Дорожка ковровая 2,6 м", cat="Дом: ковры и декор", price=3600, kind=0, solid=False, proc="h:carpet_runner"),
    dict(id="rug_grey", name="Ковёр серый 1,6 × 2,3 м", cat="Дом: ковры и декор", price=7200, kind=0, solid=False, proc="h:rug_grey"),
    dict(id="rug_round", name="Коврик круглый плетёный", cat="Дом: ковры и декор", price=2900, kind=0, solid=False, proc="h:rug_round"),
    dict(id="curtains_beige", name="Шторы бежевые в цветочек", cat="Дом: ковры и декор", price=5200, kind=2, proc="h:curtains_beige"),
    dict(id="curtains_blue", name="Шторы синие", cat="Дом: ковры и декор", price=5200, kind=2, proc="h:curtains_blue"),
    dict(id="curtains_green", name="Шторы зелёные", cat="Дом: ковры и декор", price=5200, kind=2, proc="h:curtains_green"),
    dict(id="wall_shelf", name="Полка настенная", cat="Дом: ковры и декор", price=1800, kind=2, proc="h:wall_shelf"),
    dict(id="books_row", name="Книги, стопка", cat="Дом: ковры и декор", price=1200, kind=1, proc="h:books_row"),
    dict(id="picture_a", name="Картина «Берёзовая роща»", cat="Дом: ковры и декор", price=3400, kind=2, proc="h:picture_a"),
    dict(id="picture_b", name="Картина «Закат над рекой»", cat="Дом: ковры и декор", price=3800, kind=2, proc="h:picture_b"),
    dict(id="picture_c", name="Картина в золочёной раме", cat="Дом: ковры и декор", price=5600, kind=2, tex=256, pieces=[P_("fancy_picture_frame_01")]),
    dict(id="mirror_ornate", name="Зеркало в резной раме", cat="Дом: ковры и декор", price=7400, kind=2, tex=256, pieces=[P_("ornate_mirror_01", cluster=0.006)]),
    dict(id="dartboard", name="Дартс", cat="Дом: ковры и декор", price=1700, kind=2, tex=256, pieces=[P_("dartboard", cluster=0.004)]),
    dict(id="vase_a", name="Ваза керамическая", cat="Дом: ковры и декор", price=1500, kind=1, tex=256, pieces=[P_("ceramic_vase_01", cluster=0.016)]),
    dict(id="vase_b", name="Ваза круглая", cat="Дом: ковры и декор", price=1300, kind=1, tex=256, pieces=[P_("ceramic_vase_02", cluster=0.016)]),
    dict(id="vase_tall", name="Ваза высокая", cat="Дом: ковры и декор", price=1600, kind=1, tex=256, pieces=[P_("ceramic_vase_03", cluster=0.008)]),
    dict(id="pillows", name="Подушки диванные", cat="Дом: ковры и декор", price=2200, kind=1, tex=256, pieces=[P_("throw_pillows_01")]),
    dict(id="photo_frame", name="Фоторамка", cat="Дом: ковры и декор", price=600, kind=1, tex=256, pieces=[P_("standing_picture_frame_01", rot=90)]),
    dict(id="rubber_duck", name="Утка резиновая", cat="Дом: ковры и декор", price=250, kind=1, tex=256, pieces=[P_("rubber_duck_toy", cluster=0.006, scale=0.4)]),
    # --- шаг 5.22: профессиональные кассы (tools/items_extra.py)
    dict(id="checkout_belt", name="Кассовый бокс с лентой 2,6 м", cat="Касса и прилавки", price=148000, kind=0, proc="x:checkout_belt"),
    dict(id="self_checkout", name="Касса самообслуживания", cat="Касса и прилавки", price=265000, kind=0, proc="x:self_checkout"),
    dict(id="antitheft_gate", name="Антикражные рамки", cat="Техника", price=38000, kind=0, solid=False, proc="x:antitheft_gate"),
]

# свойства для игры (пишутся в items.txt третьим полем): grp - группа товара (открывается договором с поставщиком),
# need - какое оборудование нужно товару, zone - что даёт оборудование, tol - какую наценку терпит покупатель
ATTRS = {
    "goods_water": "grp=base tol=0.50", "goods_salt": "grp=base tol=0.70", "goods_condensed": "grp=base tol=0.50", "goods_fish": "grp=base tol=0.45",
    "goods_grocery": "grp=base tol=0.45", "goods_cheese": "grp=base tol=0.50", "goods_apples": "grp=base tol=0.55",
    "goods_bleach": "grp=chem tol=0.60", "goods_cleaner": "grp=chem tol=0.60", "goods_spray": "grp=chem tol=0.55",
    "goods_notebooks": "grp=office tol=0.90", "goods_pens": "grp=office tol=0.95", "goods_paper": "grp=office tol=0.60",
    "goods_milk": "grp=dairy need=cold tol=0.40", "goods_yogurt": "grp=dairy need=cold tol=0.55", "goods_sausage": "grp=dairy need=cold tol=0.42",
    "goods_meat": "grp=meat need=cold tol=0.38", "goods_dumplings": "grp=meat need=frozen tol=0.45", "goods_icecream": "grp=meat need=frozen tol=0.80",
    "goods_phones": "grp=tech need=secure tol=0.22", "goods_headphones": "grp=tech need=secure tol=0.38", "goods_powerbank": "grp=tech need=secure tol=0.45",
    "fridge_open": "zone=cold", "freezer_chest": "zone=frozen", "showcase_lock": "zone=secure",
    # шаг 5.5: zone=hang - вешало (только одежда на плечиках), zone=bakery - хлебная витрина; bake= что получится в печи,
    # oven= сколько заготовок входит в печь, fresh=1 - к утру списывается, made=1 - не продаётся на рынке (делается в магазине)
    "rail_single": "zone=hang", "rail_loft": "zone=hang", "meat_counter": "zone=cold",
    "goods_tshirts": "grp=clothes need=hang tol=1.00", "goods_jackets": "grp=clothes need=hang tol=0.85",
    "goods_jeans": "grp=clothes tol=0.90", "goods_shoes": "grp=clothes tol=0.80",
    "goods_chicken": "grp=meat need=cold tol=0.36", "goods_mince": "grp=meat need=cold tol=0.40",
    "oven_bakery": "oven=24", "bakery_counter": "zone=bakery", "bakery_case": "zone=bakery",
    "dough_baguette": "grp=bakery bake=bread_baguette", "dough_croissant": "grp=bakery bake=bread_croissant",
    "dough_bun": "grp=bakery bake=bread_bun", "dough_loaf": "grp=bakery bake=bread_loaf",
    "bread_baguette": "grp=bakery need=bakery tol=1.70 fresh=1 made=1", "bread_croissant": "grp=bakery need=bakery tol=1.60 fresh=1 made=1",
    "bread_bun": "grp=bakery need=bakery tol=1.80 fresh=1 made=1", "bread_loaf": "grp=bakery need=bakery tol=1.50 fresh=1 made=1",
    # шаг 5.6: cook= станция готовит блюдо с этим номером рецепта, ing= ингредиент (рецепт * 4 + место), dish= готовое блюдо,
    # mw=1 - микроволновка и то, что в ней греют; heat= минут на загрузку; zone=hot - тепловая витрина; prop=1 - служебная модель
    "resto_table2": "seats=2 seatz=0.62", "resto_table4": "seats=4 seatx=0.34 seatz=0.62", "resto_booth": "seats=4 seatx=0.33 seatz=0.74 tabley=0.747", "resto_stove": "stove=1",
    "resto_plate0": "made=1 prop=1", "resto_plate1": "made=1 prop=1", "resto_plate2": "made=1 prop=1", "resto_plate3": "made=1 prop=1", "resto_plate4": "made=1 prop=1", "resto_plate5": "made=1 prop=1", "resto_plate6": "made=1 prop=1", "resto_plate7": "made=1 prop=1",
    "shawarma_station": "cook=0", "hotdog_grill": "cook=1", "microwave": "oven=6 mw=1 heat=4", "hot_case": "zone=hot",
    "ing_meat": "grp=bakery ing=0", "ing_lavash": "grp=bakery ing=1", "ing_veg": "grp=bakery ing=2",
    "ing_sausage": "grp=bakery ing=4", "ing_bun": "grp=bakery ing=5", "ing_sauce": "grp=bakery ing=6",
    "frz_pie": "grp=bakery bake=hot_pie mw=1", "frz_samsa": "grp=bakery bake=hot_samsa mw=1", "frz_sosiska": "grp=bakery bake=hot_sosiska mw=1",
    "hot_pie": "grp=bakery need=hot tol=2.20 fresh=1 made=1", "hot_samsa": "grp=bakery need=hot tol=1.90 fresh=1 made=1",
    "hot_sosiska": "grp=bakery need=hot tol=2.00 fresh=1 made=1",
    "dish_shawarma": "grp=bakery dish=0 tol=2.60 made=1", "dish_hotdog": "grp=bakery dish=1 tol=2.80 made=1",
    "prop_lavash": "made=1 prop=1", "prop_open": "made=1 prop=1", "prop_sausage": "made=1 prop=1", "prop_bun": "made=1 prop=1",
    "goods_soda": "grp=base tol=0.95", "goods_chips": "grp=base tol=0.85", "goods_choco": "grp=base tol=0.90",
}


def flat_texture(rgb):
    name = "flat_%02x%02x%02x.png" % tuple(rgb)
    p = os.path.join(OUT, name)
    if not os.path.exists(p):
        Image.new("RGB", (4, 4), tuple(rgb)).save(p)
    return name


def rot_y(P, deg):
    a = np.radians(deg)
    c, s_ = np.cos(a), np.sin(a)
    R = np.array([[c, 0, s_], [0, 1, 0], [-s_, 0, c]], np.float32)
    P["pos"] = (P["pos"] @ R.T).astype(np.float32)
    P["nrm"] = (P["nrm"] @ R.T).astype(np.float32)


def merge_parts(parts):
    """склеить части с одинаковой текстурой и флагами"""
    out = {}
    for p in parts:
        k = (p["tex"], p["flags"])
        if k not in out:
            out[k] = dict(pos=[], nrm=[], uv=[], idx=[], n=0, tex=p["tex"], flags=p["flags"], name=p.get("name", ""))
        o = out[k]
        o["pos"].append(p["pos"]); o["nrm"].append(p["nrm"]); o["uv"].append(p["uv"]); o["idx"].append(p["idx"] + o["n"]); o["n"] += len(p["pos"])
    res = []
    for o in out.values():
        res.append(dict(pos=np.concatenate(o["pos"]).astype(np.float32), nrm=np.concatenate(o["nrm"]).astype(np.float32),
                        uv=np.concatenate(o["uv"]).astype(np.float32), idx=np.concatenate(o["idx"]), tex=o["tex"], flags=o["flags"], name=o["name"]))
    return res


def box_part(x0, y0, z0, x1, y1, z1, uv, tex, flags=0):
    """параллелепипед; uv = (u0, v0, u1, v1) на все грани"""
    c = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    faces = [((4, 5, 6, 7), (0, 0, 1)), ((1, 0, 3, 2), (0, 0, -1)), ((5, 1, 2, 6), (1, 0, 0)), ((0, 4, 7, 3), (-1, 0, 0)), ((7, 6, 2, 3), (0, 1, 0)), ((0, 1, 5, 4), (0, -1, 0))]
    pos, nrm, uvs, idx = [], [], [], []
    u0, v0, u1, v1 = uv
    for f, n in faces:
        b = len(pos)
        for k, (uu, vv) in zip(f, ((u0, v1), (u1, v1), (u1, v0), (u0, v0))):
            pos.append(c[k]); nrm.append(n); uvs.append((uu, vv))
        idx += [(b, b + 1, b + 2), (b, b + 2, b + 3)]
    return dict(pos=np.array(pos, np.float32), nrm=np.array(nrm, np.float32), uv=np.array(uvs, np.float32), idx=np.array(idx, np.int64), tex=tex, flags=flags, name="box")


def proc_tv_wall():
    """плоская ТВ-панель с рекламной заставкой (своей модели телевизора на стену в свободных библиотеках нет)"""
    from PIL import ImageDraw, ImageFont
    W, H = 512, 288
    im = Image.new("RGB", (W, H))
    px = np.zeros((H, W, 3), np.float32)
    yy, xx = np.mgrid[0:H, 0:W]
    px[..., 0] = 235 - 70 * (xx / W) - 40 * (yy / H)
    px[..., 1] = 70 + 60 * (xx / W) + 30 * (yy / H)
    px[..., 2] = 40 + 30 * (yy / H)
    im = Image.fromarray(np.clip(px, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    font = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf")
    f1, f2, f3 = ImageFont.truetype(font, 92), ImageFont.truetype(font, 38), ImageFont.truetype(font, 24)
    d.ellipse((330, 40, 500, 210), fill=(255, 222, 60))
    d.text((415, 125), "−20%", font=ImageFont.truetype(font, 50), fill=(190, 30, 30), anchor="mm")
    d.text((24, 40), "АКЦИЯ", font=f1, fill=(255, 255, 255))
    d.text((28, 150), "НЕДЕЛИ", font=f2, fill=(255, 240, 200))
    d.rectangle((0, 236, W, H), fill=(28, 30, 36))
    d.text((W // 2, 262), "скидки на всё · каждый день новые цены", font=f3, fill=(235, 235, 235), anchor="mm")
    im.save(os.path.join(OUT, "tv_wall_screen.jpg"), quality=90)
    dark = flat_texture((22, 23, 26))
    w, h, dz = 1.12, 0.65, 0.045
    parts = [box_part(-w / 2, 0, 0, w / 2, h, dz, (0, 0, 1, 1), dark),
             box_part(-0.16, 0.2, -0.03, 0.16, 0.45, 0.0, (0, 0, 1, 1), dark)]
    b = 0.012
    scr = box_part(-w / 2 + b, b, dz, w / 2 - b, h - b, dz + 0.002, (0, 0, 1, 1), "tv_wall_screen.jpg", F_EMISSIVE)
    scr["idx"] = scr["idx"][:2]           # только передняя грань
    parts.append(scr)
    for p in parts:
        p["pos"][:, 2] += 0.03
    return parts


def proc_computer():
    """компьютер управляющего: монитор с рабочим столом, клавиатура, мышь (за ним игрок управляет магазином)"""
    from PIL import ImageDraw, ImageFont
    W, H = 512, 288
    px = np.zeros((H, W, 3), np.float32)
    yy, xx = np.mgrid[0:H, 0:W]
    px[..., 0] = 18 + 20 * (xx / W)
    px[..., 1] = 60 + 50 * (yy / H)
    px[..., 2] = 120 + 60 * (1 - yy / H)
    im = Image.fromarray(np.clip(px, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    font = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf")
    f1, f2 = ImageFont.truetype(font, 26), ImageFont.truetype(font, 15)
    d.rectangle((0, 0, W, 34), fill=(16, 24, 40))
    d.text((14, 4), "МАГАЗИН · управление", font=f1, fill=(240, 244, 250))
    tiles = [("Рынок", (46, 140, 86)), ("Персонал", (52, 110, 190)), ("Планировка", (200, 130, 40)), ("Камеры", (150, 70, 160)), ("Торговля", (190, 64, 60)), ("Отчёт", (70, 84, 104))]
    for k, (name, col) in enumerate(tiles):
        x0, y0 = 22 + (k % 3) * 160, 54 + (k // 3) * 112
        d.rounded_rectangle((x0, y0, x0 + 144, y0 + 96), 10, fill=col)
        d.rounded_rectangle((x0 + 52, y0 + 14, x0 + 92, y0 + 54), 6, fill=(255, 255, 255))
        d.text((x0 + 72, y0 + 76), name, font=f2, fill=(255, 255, 255), anchor="mm")
    im.save(os.path.join(OUT, "computer_screen.jpg"), quality=90)
    kb = Image.new("RGB", (128, 48), (34, 36, 40))
    dk = ImageDraw.Draw(kb)
    for r in range(4):
        for c in range(14):
            dk.rectangle((5 + c * 8.5, 5 + r * 10, 11 + c * 8.5, 12 + r * 10), fill=(74, 78, 86))
    kb.save(os.path.join(OUT, "computer_keys.jpg"), quality=90)
    dark, grey = flat_texture((24, 25, 28)), flat_texture((60, 63, 68))
    parts = [box_part(-0.275, 0.115, -0.03, 0.275, 0.46, -0.004, (0, 0, 1, 1), dark),          # корпус монитора
             box_part(-0.03, 0.0, -0.075, 0.03, 0.2, -0.03, (0, 0, 1, 1), dark),               # стойка
             box_part(-0.11, 0.0, -0.13, 0.11, 0.012, 0.03, (0, 0, 1, 1), dark),               # основание
             box_part(-0.21, 0.0, 0.1, 0.21, 0.018, 0.235, (0, 0, 1, 1), grey),                # клавиатура
             box_part(0.25, 0.0, 0.13, 0.31, 0.028, 0.225, (0, 0, 1, 1), dark)]                # мышь
    scr = box_part(-0.262, 0.128, -0.004, 0.262, 0.447, -0.002, (0, 0, 1, 1), "computer_screen.jpg", F_EMISSIVE)
    scr["idx"] = scr["idx"][:2]            # только передняя грань
    parts.append(scr)
    keys = box_part(-0.205, 0.018, 0.105, 0.205, 0.0195, 0.23, (0, 1, 1, 0), "computer_keys.jpg")
    keys["idx"] = keys["idx"][8:10]        # только верхняя грань
    parts.append(keys)
    return parts


def quad_part(pts, uvs, tex, flags=0):
    """четырёхугольник (или любой выпуклый многоугольник) по точкам против часовой стрелки, если смотреть снаружи"""
    pts = np.array(pts, np.float32)
    n = np.cross(pts[1] - pts[0], pts[2] - pts[0])
    n = n / max(np.linalg.norm(n), 1e-9)
    idx = [(0, i, i + 1) for i in range(1, len(pts) - 1)]
    return dict(pos=pts, nrm=np.tile(n, (len(pts), 1)).astype(np.float32), uv=np.array(uvs, np.float32), idx=np.array(idx, np.int64), tex=tex, flags=flags, name="quad")


def prism_part(poly, y0, y1, uv, tex, flags=0):
    """вертикальная призма по выпуклому контуру poly [(x, z)] (обход против часовой, если смотреть сверху)"""
    parts = []
    u0, v0, u1, v1 = uv
    xs = [q[0] for q in poly]; zs = [q[1] for q in poly]
    sx, sz = max(max(xs) - min(xs), 1e-6), max(max(zs) - min(zs), 1e-6)
    def tuv(q):
        return (u0 + (u1 - u0) * (q[0] - min(xs)) / sx, v0 + (v1 - v0) * (q[1] - min(zs)) / sz)
    # сверху видно обход по часовой -> для нормали вверх точки идут в обратном порядке
    parts.append(quad_part([(q[0], y1, q[1]) for q in poly[::-1]], [tuv(q) for q in poly[::-1]], tex, flags))
    parts.append(quad_part([(q[0], y0, q[1]) for q in poly], [tuv(q) for q in poly], tex, flags))
    n = len(poly)
    for i in range(n):
        a, b = poly[i], poly[(i + 1) % n]
        parts.append(quad_part([(b[0], y0, b[1]), (a[0], y0, a[1]), (a[0], y1, a[1]), (b[0], y1, b[1])], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], tex, flags))
    return parts


def cyl_x_part(cx, cy, cz, r, x0, x1, tex_side, tex_tread, n=22):
    """цилиндр вдоль оси X (колесо): торцы - картинка диска, обод - протектор"""
    parts = []
    ang = [2 * np.pi * i / n for i in range(n)]
    ring = [(cy + r * np.sin(a), cz + r * np.cos(a)) for a in ang]
    for x, sgn in ((x0, -1), (x1, 1)):
        pts = [(x, y, z) for (y, z) in ring]
        uvs = [(0.5 + 0.5 * np.cos(a) * sgn, 0.5 - 0.5 * np.sin(a)) for a in ang]
        if sgn < 0:
            pts, uvs = pts[::-1], uvs[::-1]
        q = quad_part(pts, uvs, tex_side)
        q["nrm"][:] = (sgn, 0, 0)
        parts.append(q)
    for i in range(n):
        (ya, za), (yb, zb) = ring[i], ring[(i + 1) % n]
        q = quad_part([(x0, ya, za), (x0, yb, zb), (x1, yb, zb), (x1, ya, za)], [(0, 0), (0.2, 0), (0.2, 1), (0, 1)], tex_tread)
        q["nrm"][:] = (0, np.sin(ang[i] + np.pi / n), np.cos(ang[i] + np.pi / n))
        parts.append(q)
    return parts


def fix_winding(parts):
    """развернуть треугольники, у которых обход не совпал с нормалью (чтобы не пропадали при отсечении задних граней)"""
    for p in parts:
        t = p["pos"][p["idx"]]
        n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
        want = p["nrm"][p["idx"][:, 0]]
        bad = (n * want).sum(1) < 0
        p["idx"][bad] = p["idx"][bad][:, ::-1]
    return parts


def gondola_textures():
    from PIL import ImageDraw, ImageFont
    rng = np.random.default_rng(7)
    # белая эмаль с лёгкой неровностью
    Image.new("RGB", (8, 8), (233, 233, 229)).save(os.path.join(OUT, "gondola_white.jpg"), quality=95)
    # перфорированная задняя стенка
    im = Image.new("RGB", (256, 256), (226, 227, 224))
    d = ImageDraw.Draw(im)
    for y in range(8, 256, 16):
        for x in range(8, 256, 16):
            d.rounded_rectangle((x - 4, y - 1.5, x + 4, y + 1.5), 1, fill=(120, 122, 124))
    im.save(os.path.join(OUT, "gondola_back.jpg"), quality=90)
    # ценникодержатель: полоса с ценниками
    im = Image.new("RGB", (512, 32), (238, 238, 236))
    d = ImageDraw.Draw(im)
    font = ImageFont.truetype(os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf"), 13)
    d.rectangle((0, 0, 512, 3), fill=(190, 192, 194))
    d.rectangle((0, 28, 512, 32), fill=(176, 178, 180))
    cols = [(255, 232, 90), (255, 255, 255), (255, 232, 90), (250, 120, 90), (255, 255, 255), (255, 232, 90)]
    for k in range(6):
        x = 10 + k * 84
        d.rectangle((x, 6, x + 62, 26), fill=cols[k], outline=(120, 120, 120))
        # шаг 5.43: цифр на полосе больше нет - настоящую цену товара игра пишет сама (Shop::drawPriceTags)
        d.line((x + 8, 12, x + 54, 12), fill=(150, 150, 150), width=1)
        d.line((x + 8, 19, x + 40, 19), fill=(170, 170, 170), width=1)
    im.save(os.path.join(OUT, "gondola_price.jpg"), quality=90)
    return "gondola_white.jpg", "gondola_back.jpg", "gondola_price.jpg", flat_texture((92, 96, 102))


def gondola_shelf(parts, x0, x1, z0, z1, y, white, price, th=0.03):
    """полка: лист, ценникодержатель по переднему краю, кронштейны"""
    parts.append(box_part(x0, y - th, z0, x1, y, z1, (0.1, 0.1, 0.9, 0.9), white))
    fr = box_part(x0, y - th - 0.012, z1, x1, y + 0.004, z1 + 0.006, (0, 0, (x1 - x0), 1), price)
    fr["idx"] = fr["idx"][:2]
    parts.append(fr)


def proc_gondola(kind):
    """торговый стеллаж: пристенный, узкий, высокий, островной двусторонний, угловой. Возвращает (части, полки)"""
    white, back, price, grey = gondola_textures()
    parts, levels = [], []
    W = {"gondola": 1.0, "gondola_narrow": 0.665, "gondola_tall": 1.0, "gondola_low": 1.0, "gondola_corner": 0.0}[kind]
    if kind in ("gondola", "gondola_narrow", "gondola_tall"):
        H = 2.4 if kind == "gondola_tall" else 2.0
        Dp, sd = 0.44, 0.37                                    # глубина основания и верхних полок
        hs = [0.16, 0.55, 0.90, 1.25, 1.60] + ([1.95] if kind == "gondola_tall" else [])
        zb = -Dp / 2
        parts.append(box_part(-W / 2, 0, zb, W / 2, 0.13, Dp / 2, (0, 0, 1, 1), grey))                 # цоколь
        bp = box_part(-W / 2 + 0.02, 0.13, zb + 0.012, W / 2 - 0.02, H - 0.02, zb + 0.03, (0, 0, W / 0.5, (H - 0.15) / 0.5), back)
        parts.append(bp)
        for sx in (-1, 1):                                                                              # стойки
            parts.append(box_part(sx * W / 2 - (0.03 if sx > 0 else 0), 0, zb, sx * W / 2 + (0.03 if sx < 0 else 0), H, zb + 0.06, (0, 0, 1, 1), grey))
        for k, y in enumerate(hs):
            z1 = Dp / 2 if k == 0 else zb + 0.03 + sd
            gondola_shelf(parts, -W / 2 + 0.004, W / 2 - 0.004, zb + 0.03, z1, y, white, price)
            if k:
                for sx in (-1, 1):                                                                      # кронштейны
                    parts.append(box_part(sx * (W / 2 - 0.02) - 0.008, y - 0.10, zb + 0.03, sx * (W / 2 - 0.02) + 0.008, y - 0.03, z1 - 0.06, (0, 0, 1, 1), grey))
            top = hs[k + 1] - 0.03 - y if k + 1 < len(hs) else 9.0
            levels.append([y, -W / 2 + 0.01, zb + 0.035, W / 2 - 0.01, z1 - 0.005, top - 0.005])
    elif kind == "gondola_low":
        H, Dp, sd = 1.36, 0.86, 0.36
        hs = [0.16, 0.56, 0.96]
        parts.append(box_part(-W / 2, 0, -Dp / 2, W / 2, 0.13, Dp / 2, (0, 0, 1, 1), grey))
        parts.append(box_part(-W / 2 + 0.02, 0.13, -0.012, W / 2 - 0.02, H - 0.02, 0.012, (0, 0, W / 0.5, (H - 0.15) / 0.5), back))
        for sx in (-1, 1):
            parts.append(box_part(sx * W / 2 - (0.03 if sx > 0 else 0), 0, -0.04, sx * W / 2 + (0.03 if sx < 0 else 0), H, 0.04, (0, 0, 1, 1), grey))
        parts.append(box_part(-W / 2, H - 0.02, -0.05, W / 2, H, 0.05, (0, 0, 1, 1), white))           # верхняя планка
        for sz in (1, -1):
            for k, y in enumerate(hs):
                z1 = Dp / 2 if k == 0 else 0.012 + sd
                sub = []
                gondola_shelf(sub, -W / 2 + 0.004, W / 2 - 0.004, 0.012, z1, y, white, price)
                if k:
                    for sx in (-1, 1):
                        sub.append(box_part(sx * (W / 2 - 0.02) - 0.008, y - 0.10, 0.012, sx * (W / 2 - 0.02) + 0.008, y - 0.03, z1 - 0.06, (0, 0, 1, 1), grey))
                if sz < 0:
                    for q in sub:
                        rot_y(q, 180)
                parts += sub
                top = hs[k + 1] - 0.03 - y if k + 1 < len(hs) else 9.0
                lv = [y, -W / 2 + 0.01, 0.017, W / 2 - 0.01, z1 - 0.005, top - 0.005]
                if sz < 0:
                    lv = [y, -W / 2 + 0.01, -(z1 - 0.005), W / 2 - 0.01, -0.017, top - 0.005]
                levels.append(lv)
    else:
        # угловой: две задние стенки вдоль -X и -Z, полки пятиугольные; стыкуется с пристенными стеллажами глубиной 0,44 м
        a, t, H = 0.40, 0.44, 2.0
        hs = [0.16, 0.55, 0.90, 1.25, 1.60]
        poly = [(-a, -a), (a, -a), (a, -a + t), (-a + t, a), (-a, a)]                # сверху против часовой? проверит fix_winding
        def inset(k):
            return [(-a + 0.03, -a + 0.03), (a - 0.004, -a + 0.03), (a - 0.004, -a + t - k), (-a + t - k, a - 0.004), (-a + 0.03, a - 0.004)]
        parts += prism_part(poly, 0, 0.13, (0, 0, 1, 1), grey)
        parts.append(box_part(-a + 0.012, 0.13, -a + 0.012, a - 0.02, H - 0.02, -a + 0.03, (0, 0, 2 * a / 0.5, (H - 0.15) / 0.5), back))
        parts.append(box_part(-a + 0.012, 0.13, -a + 0.012, -a + 0.03, H - 0.02, a - 0.02, (0, 0, 2 * a / 0.5, (H - 0.15) / 0.5), back))
        for (px, pz) in ((-a, -a), (a - 0.03, -a), (-a, a - 0.03)):
            parts.append(box_part(px, 0, pz, px + 0.03, H, pz + 0.03, (0, 0, 1, 1), grey))
        for k, y in enumerate(hs):
            kk = 0.0 if k == 0 else 0.07
            pl = inset(kk)
            parts += prism_part(pl, y - 0.03, y, (0.1, 0.1, 0.9, 0.9), white)
            # ценникодержатель по косому переднему краю
            p1, p2 = pl[2], pl[3]
            L = float(np.hypot(p2[0] - p1[0], p2[1] - p1[1]))
            nx, nz = (p2[1] - p1[1]) / L, -(p2[0] - p1[0]) / L
            if nx + nz < 0:
                nx, nz = -nx, -nz
            o = 0.005
            parts.append(quad_part([(p1[0] + nx * o, y - 0.042, p1[1] + nz * o), (p2[0] + nx * o, y - 0.042, p2[1] + nz * o), (p2[0] + nx * o, y + 0.004, p2[1] + nz * o), (p1[0] + nx * o, y + 0.004, p1[1] + nz * o)],
                                   [(0, 1), (L, 1), (L, 0), (0, 0)], price, F_TWOSIDED))
            top = hs[k + 1] - 0.03 - y if k + 1 < len(hs) else 9.0
            e = (t - kk) / 2 - 0.012                       # вписанный в пятиугольник квадрат
            levels.append([y, -a + 0.035, -a + 0.035, e, e, top - 0.005])
    fix_winding(parts)
    return parts, levels


def proc_truck():
    """бортовой грузовик доставки (вроде «Газели»): кабина, кузов с бортами, откинутый задний борт. Перед смотрит в +Z"""
    from PIL import ImageDraw, ImageFont, ImageFilter
    rng = np.random.default_rng(11)
    font = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf")
    TEX = os.path.join(HERE, "..", "assets", "textures")
    # --- краска
    Image.new("RGB", (8, 8), (236, 236, 236)).save(os.path.join(OUT, "truck_paint.jpg"), quality=95)
    # --- бок кабины: профиль z 0.75..2.85, y 0.50..2.10
    Z0, Z1, Y0, Y1 = 0.75, 2.85, 0.50, 2.10
    SW_, SH_ = 840, 640
    def px(z, y):
        return ((z - Z0) / (Z1 - Z0) * SW_, (Y1 - y) / (Y1 - Y0) * SH_)
    im = Image.new("RGB", (SW_, SH_), (236, 236, 236))
    d = ImageDraw.Draw(im)
    # грязь понизу
    for i in range(70):
        y = SH_ - 1 - i
        k = (1 - i / 70) ** 2 * 0.35
        d.line((0, y, SW_, y), fill=tuple(int(236 * (1 - k) + c * k) for c in (120, 105, 90)))
    # окно двери
    win = [px(1.02, 1.36), px(1.98, 1.36), px(1.74, 1.93), px(1.02, 1.93)]
    d.polygon(win, fill=(20, 22, 26))
    wi = [px(1.05, 1.39), px(1.93, 1.39), px(1.72, 1.90), px(1.05, 1.90)]
    d.polygon(wi, fill=(52, 70, 86))
    d.polygon([px(1.30, 1.90), px(1.55, 1.90), px(1.42, 1.39), px(1.17, 1.39)], fill=(84, 106, 124))
    d.line([px(1.36, 1.39), px(1.36, 1.90)], fill=(20, 22, 26), width=5)       # стойка форточки
    # контур двери
    door = [px(0.98, 0.66), px(2.03, 0.66), px(2.03, 1.33), px(1.78, 1.97), px(0.98, 1.97)]
    d.line(door + [door[0]], fill=(150, 152, 156), width=3)
    d.rounded_rectangle(px(1.05, 1.24) + px(1.22, 1.18), 3, fill=(30, 30, 32))  # ручка
    # молдинг и арка колеса
    d.rectangle(px(0.75, 0.80) + px(2.85, 0.74), fill=(60, 62, 66))
    cx, cy = px(1.75, 0.50)
    r = 0.50 / (Z1 - Z0) * SW_
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(24, 24, 26))
    # поворотник
    d.rounded_rectangle(px(2.52, 1.10) + px(2.64, 1.04), 2, fill=(240, 150, 30))
    im.save(os.path.join(OUT, "truck_side.jpg"), quality=90)
    # --- перед: решётка, фары, номер
    im = Image.new("RGB", (512, 256), (236, 236, 236))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 150, 512, 256), fill=(34, 35, 38))                         # бампер
    d.rounded_rectangle((150, 30, 362, 138), 10, fill=(26, 27, 30))            # решётка
    for y in range(44, 132, 14):
        d.line((160, y, 352, y), fill=(70, 72, 76), width=4)
    d.ellipse((236, 64, 276, 104), fill=(200, 202, 206)); d.ellipse((244, 72, 268, 96), fill=(40, 60, 120))
    for x0 in (22, 380):                                                        # фары
        d.rounded_rectangle((x0, 40, x0 + 110, 128), 16, fill=(40, 42, 46))
        d.rounded_rectangle((x0 + 8, 48, x0 + 76, 120), 12, fill=(225, 232, 238))
        d.ellipse((x0 + 20, 60, x0 + 66, 106), fill=(250, 252, 255))
        d.rounded_rectangle((x0 + 80, 52, x0 + 102, 116), 6, fill=(240, 150, 30))
    d.rectangle((186, 176, 326, 216), fill=(245, 245, 245), outline=(20, 20, 20), width=3)
    d.text((256, 196), "В 528 ОР 163", font=ImageFont.truetype(font, 18), fill=(20, 20, 20), anchor="mm")
    for x0 in (40, 432):
        d.ellipse((x0, 180, x0 + 40, 216), fill=(230, 236, 240))
    im.save(os.path.join(OUT, "truck_front.jpg"), quality=90)
    # --- лобовое стекло
    gy = np.linspace(0, 1, 128)[:, None, None]
    g = np.array([150, 176, 196]) * (1 - gy) + np.array([46, 62, 78]) * gy + np.zeros((128, 256, 3))
    im = Image.fromarray(np.clip(g, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 255, 127), outline=(22, 22, 24), width=7)
    d.line((60, 118, 120, 84), fill=(18, 18, 20), width=3); d.line((150, 118, 210, 84), fill=(18, 18, 20), width=3)
    im.save(os.path.join(OUT, "truck_glass.jpg"), quality=90)
    # --- доски пола кузова
    wood = Image.open(os.path.join(TEX, "wood.jpg")).convert("RGB").resize((512, 512))
    wa = np.asarray(wood).astype(np.float32) * 0.78
    wa[:, ::64] *= 0.55; wa[:, 1::64] *= 0.75
    Image.fromarray(np.clip(wa, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "truck_wood.jpg"), quality=88)
    # --- борт: серый металл с рёбрами
    im = Image.new("RGB", (512, 96), (150, 156, 162))
    d = ImageDraw.Draw(im)
    for y in (6, 34, 62, 88):
        d.rectangle((0, y, 512, y + 3), fill=(118, 123, 129)); d.rectangle((0, y + 3, 512, y + 5), fill=(176, 181, 186))
    for x in range(0, 512, 128):
        d.rectangle((x, 0, x + 10, 96), fill=(124, 129, 135))
    na = np.asarray(im).astype(np.float32) + rng.normal(0, 3, (96, 512, 1))
    Image.fromarray(np.clip(na, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "truck_board.jpg"), quality=88)
    # --- колесо
    im = Image.new("RGB", (256, 256), (22, 22, 24))
    d = ImageDraw.Draw(im)
    d.ellipse((2, 2, 254, 254), fill=(26, 26, 28)); d.ellipse((14, 14, 242, 242), fill=(34, 34, 36))
    d.ellipse((62, 62, 194, 194), fill=(150, 154, 160)); d.ellipse((76, 76, 180, 180), fill=(196, 200, 205))
    for k in range(6):
        aa = k * np.pi / 3
        x, y = 128 + 36 * np.cos(aa), 128 + 36 * np.sin(aa)
        d.ellipse((x - 7, y - 7, x + 7, y + 7), fill=(90, 94, 100))
    d.ellipse((108, 108, 148, 148), fill=(120, 124, 130))
    im.save(os.path.join(OUT, "truck_wheel.jpg"), quality=90)
    # --- задние фонари и номер
    im = Image.new("RGB", (512, 64), (40, 42, 46))
    d = ImageDraw.Draw(im)
    for x0 in (8, 400):
        d.rounded_rectangle((x0, 10, x0 + 40, 54), 5, fill=(200, 30, 30)); d.rounded_rectangle((x0 + 44, 10, x0 + 70, 54), 5, fill=(240, 150, 30)); d.rounded_rectangle((x0 + 74, 10, x0 + 100, 54), 5, fill=(235, 235, 235))
    d.rectangle((196, 12, 316, 52), fill=(245, 245, 245), outline=(20, 20, 20), width=3)
    d.text((256, 32), "В 528 ОР 163", font=ImageFont.truetype(font, 16), fill=(20, 20, 20), anchor="mm")
    im.save(os.path.join(OUT, "truck_rear.jpg"), quality=90)

    paint, side, front, glass, woodt, board, wheel, rear = "truck_paint.jpg", "truck_side.jpg", "truck_front.jpg", "truck_glass.jpg", "truck_wood.jpg", "truck_board.jpg", "truck_wheel.jpg", "truck_rear.jpg"
    dark, tread = flat_texture((30, 31, 34)), flat_texture((20, 20, 22))
    P = []
    hw = 1.0
    # профиль кабины (z, y), обход: низ-зад -> низ-перед -> вверх по капоту -> стекло -> крыша
    prof = [(0.75, 0.55), (2.80, 0.55), (2.82, 1.02), (2.60, 1.20), (2.08, 1.30), (1.72, 2.03), (0.75, 2.06)]
    def suv(z, y):
        return ((z - Z0) / (Z1 - Z0), (Y1 - y) / (Y1 - Y0))
    # бока: два выпуклых куска
    hood = [prof[1], prof[2], prof[3], prof[4], (2.08, 0.55)]
    cabp = [prof[0], (2.08, 0.55), prof[4], prof[5], prof[6]]
    for poly in (hood, cabp):
        for sx in (-1, 1):
            pts = [(sx * hw, y, z) for (z, y) in poly]
            uvs = [suv(z, y) for (z, y) in poly]
            q = quad_part(pts, uvs, side)
            q["nrm"][:] = (sx, 0, 0)
            P.append(q)
    def strip(i, tex, uv=(0, 0, 1, 1)):
        (z0, y0), (z1, y1) = prof[i], prof[i + 1]
        u0, v0, u1, v1 = uv
        q = quad_part([(-hw, y0, z0), (hw, y0, z0), (hw, y1, z1), (-hw, y1, z1)], [(u1, v1), (u0, v1), (u0, v0), (u1, v0)], tex)
        P.append(q)
        return q
    strip(0, dark)                                   # днище
    strip(1, front, (0, 0.42, 1, 1.0))               # бампер и низ решётки
    strip(2, front, (0, 0.0, 1, 0.42))               # фары, верх решётки
    strip(3, paint)                                  # капот
    strip(4, glass)                                  # лобовое стекло
    strip(5, paint)                                  # крыша
    q = quad_part([(hw, 0.55, 0.75), (-hw, 0.55, 0.75), (-hw, 2.06, 0.75), (hw, 2.06, 0.75)], [(0, 1), (1, 1), (1, 0), (0, 0)], paint)   # задняя стенка кабины
    P.append(q)
    wq = quad_part([(0.55, 1.45, 0.745), (-0.55, 1.45, 0.745), (-0.55, 1.9, 0.745), (0.55, 1.9, 0.745)], [(0.1, 0.9), (0.9, 0.9), (0.9, 0.1), (0.1, 0.1)], glass)
    P.append(wq)
    P.append(box_part(-1.03, 0.42, 2.78, 1.03, 0.60, 2.92, (0, 0, 1, 1), dark))                    # бампер
    for sx in (-1, 1):                                                                             # зеркала
        P.append(box_part(sx * 1.0 - (0 if sx > 0 else 0.16), 1.52, 1.96, sx * 1.0 + (0.16 if sx > 0 else 0), 1.56, 2.0, (0, 0, 1, 1), dark))
        P.append(box_part(sx * 1.16 - 0.03, 1.36, 1.93, sx * 1.16 + 0.03, 1.74, 2.03, (0, 0, 1, 1), dark))
    # рама, бак, брызговики
    P.append(box_part(-0.45, 0.42, -2.75, 0.45, 0.62, 0.8, (0, 0, 1, 1), dark))
    P.append(box_part(0.50, 0.40, -0.55, 0.92, 0.74, 0.35, (0, 0, 1, 1), dark))
    P.append(box_part(-0.95, 0.40, -0.35, -0.50, 0.78, 0.30, (0, 0, 1, 1), flat_texture((70, 74, 80))))
    for sx in (-1, 1):
        P.append(box_part(sx * 0.80 - 0.26, 0.80, -1.95, sx * 0.80 + 0.26, 0.84, -0.95, (0, 0, 1, 1), dark))
        P.append(box_part(sx * 0.80 - 0.26, 0.30, -1.97, sx * 0.80 + 0.26, 0.84, -1.94, (0, 0, 1, 1), dark))
    # колёса
    R = 0.37
    for sx in (-1, 1):
        P += cyl_x_part(0, R, 1.75, R, sx * 0.97 - 0.13, sx * 0.97 + 0.13 if sx < 0 else sx * 0.97 - 0.13 + 0.26, wheel, tread)
        P += cyl_x_part(0, R, -1.45, R, sx * 0.80 - 0.23, sx * 0.80 + 0.23, wheel, tread)
    P.append(box_part(-0.80, R - 0.05, -1.50, 0.80, R + 0.05, -1.40, (0, 0, 1, 1), dark))          # мост
    # кузов: пол 0.98..1.04, внутренний размер 2.0 x 3.3
    BX, BZ0, BZ1, BY = 1.04, -2.82, 0.62, 1.04
    fl = box_part(-BX, BY - 0.07, BZ0, BX, BY, BZ1, (0, 0, 2.0, 3.3), woodt)
    P.append(fl)
    P.append(box_part(-BX, BY - 0.16, BZ0, BX, BY - 0.07, BZ1, (0, 0, 1, 1), dark))
    for k in range(5):                                                                             # поперечины
        z = BZ0 + 0.25 + k * 0.72
        P.append(box_part(-BX + 0.02, 0.62, z, BX - 0.02, BY - 0.16, z + 0.07, (0, 0, 1, 1), dark))
    bh = 0.42
    for sx in (-1, 1):                                                                             # боковые борта
        b = box_part(sx * BX - (0.04 if sx > 0 else 0), BY, BZ0, sx * BX + (0.04 if sx < 0 else 0), BY + bh, BZ1, (0, 0, 1, 1), board)
        P.append(b)
    P.append(box_part(-BX, BY, BZ1 - 0.04, BX, BY + bh + 0.5, BZ1, (0, 0, 1, 1), board))           # передний борт (высокий)
    P.append(box_part(-BX, BY - 0.07 - bh, BZ0 - 0.045, BX, BY - 0.07, BZ0 - 0.005, (0, 0, 1, 1), board))   # задний борт откинут вниз
    P.append(box_part(-0.98, 0.40, BZ0 + 0.02, 0.98, 0.50, BZ0 + 0.08, (0, 0, 1, 1), dark))        # противоподкатный брус
    rl = box_part(-0.98, 0.50, BZ0 + 0.10, 0.98, 0.60, BZ0 + 0.14, (0, 1, 1, 0), rear)
    P.append(rl)
    rl2 = quad_part([(0.98, 0.42, BZ0 - 0.05), (-0.98, 0.42, BZ0 - 0.05), (-0.98, 0.55, BZ0 - 0.05), (0.98, 0.55, BZ0 - 0.05)], [(0, 1), (1, 1), (1, 0), (0, 0)], rear)
    P.append(rl2)
    fix_winding(P)
    return P



def lbox(parts, x0, y0, z0, x1, y1, z1, tex, front=(0, 0, 0.5, 1), side=(0.5, 0, 1, 1), top=None, back=None, flags=0):
    """коробка с этикеткой: перед (+Z) и зад - картинка front, бока и верх - side / top; дна нет"""
    top = top or side
    back = back or front
    def q(pts, uv):
        u0, v0, u1, v1 = uv
        parts.append(quad_part(pts, [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], tex, flags))
    q([(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], front)
    q([(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)], back)
    q([(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)], side)
    q([(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)], side)
    q([(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)], top)


def label_texture(name, base, accent, text, sub="", style="band", top=None):
    """картинка 256x128: слева этикетка (перед упаковки), справа - бок и верх"""
    from PIL import ImageDraw, ImageFont
    fp = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf")
    im = Image.new("RGB", (256, 128), base)
    d = ImageDraw.Draw(im)
    if style == "band":
        d.rectangle((0, 70, 127, 127), fill=accent)
        d.ellipse((38, 8, 90, 60), fill=accent)
    elif style == "dark":
        d.rectangle((6, 6, 121, 121), outline=accent, width=3)
        d.rounded_rectangle((34, 14, 94, 74), 8, fill=accent)
    elif style == "stripe":
        for y in range(0, 128, 16):
            d.rectangle((0, y, 127, y + 7), fill=accent)
        d.rectangle((10, 34, 117, 94), fill=base)
    elif style == "meat":
        rng = np.random.default_rng(len(name) * 31 + 7)
        d.rectangle((0, 0, 127, 127), fill=(236, 236, 232))
        for k in range(26):
            x, y = rng.integers(14, 114, 2)
            r = int(rng.integers(10, 22))
            c = accent if k % 3 else (min(255, accent[0] + 40), accent[1] + 30, accent[2] + 30)
            d.ellipse((x - r, y - r, x + r, y + r), fill=c)
        for k in range(18):
            x, y = rng.integers(14, 114, 2)
            d.line((x, y, x + int(rng.integers(-14, 14)), y + int(rng.integers(-14, 14))), fill=(246, 222, 214), width=2)
        d.rectangle((0, 0, 127, 127), outline=(240, 240, 238), width=10)
        d.rectangle((70, 84, 122, 120), fill=(255, 255, 255))
    for txt, y, size, col in ((text, 92 if style in ("band",) else 100 if style == "dark" else 64 if style == "stripe" else 96, 22, None), (sub, 112, 11, None)):
        if not txt:
            continue
        f = ImageFont.truetype(fp, size)
        while size > 7 and d.textlength(txt, font=f) > (48 if style == "meat" else 118):
            size -= 1
            f = ImageFont.truetype(fp, size)
        fill = (255, 255, 255) if style in ("band", "dark") else (30, 30, 36)
        if style == "meat":
            fill = (40, 40, 44); d.text((96, 96 if txt == text else 110), txt, font=f, fill=fill, anchor="mm")
        else:
            d.text((64, y if txt == text else 114), txt, font=f, fill=fill, anchor="mm")
    # правая половина: бок и верх
    d.rectangle((128, 0, 255, 127), fill=top or base)
    d.rectangle((128, 96, 255, 127), fill=accent)
    im.save(os.path.join(OUT, name), quality=92)
    return name


def proc_goods(kind):
    """упаковки товара шага 5.3: коробки, пакеты, стаканчики с напечатанными этикетками"""
    parts = []
    F, S, T = (0.01, 0.01, 0.49, 0.99), (0.52, 0.02, 0.98, 0.70), (0.52, 0.02, 0.98, 0.70)
    def grid(nx, nz, w, h, d, gap, tex, ny=1, front=F, side=S, top=T, jit=0.0):
        rng = np.random.default_rng(nx * 17 + nz)
        for k in range(ny):
            for i in range(nx):
                for j in range(nz):
                    x = (i - (nx - 1) / 2) * (w + gap) + (rng.random() - 0.5) * jit
                    z = (j - (nz - 1) / 2) * (d + gap) + (rng.random() - 0.5) * jit
                    y = k * (h + 0.001)
                    lbox(parts, x - w / 2, y, z - d / 2, x + w / 2, y + h, z + d / 2, tex, front, side, top)
    if kind == "notebooks":          # 4 стопки по 5 тетрадей
        t = label_texture("goods_notebooks.jpg", (52, 120, 190), (245, 245, 240), "ТЕТРАДЬ", "48 листов", "stripe", top=(52, 120, 190))
        t2 = label_texture("goods_notebooks2.jpg", (60, 160, 96), (245, 245, 240), "ТЕТРАДЬ", "в клетку", "stripe", top=(60, 160, 96))
        for i in range(4):
            x = (i - 1.5) * 0.185
            tex = t if i % 2 == 0 else t2
            for k in range(5):
                lbox(parts, x - 0.085, k * 0.011, -0.105, x + 0.085, k * 0.011 + 0.010, 0.105, tex, (0.52, 0.72, 0.98, 0.76), (0.52, 0.72, 0.98, 0.76), (0.01, 0.01, 0.49, 0.99))
    elif kind == "pens":             # 6 x 2 коробочек с ручками
        t = label_texture("goods_pens.jpg", (245, 196, 40), (30, 60, 150), "РУЧКИ", "синие, 10 шт.", "band")
        grid(6, 2, 0.085, 0.12, 0.05, 0.012, t)
    elif kind == "paper":            # стопка из 5 пачек
        t = label_texture("goods_paper.jpg", (250, 250, 248), (40, 110, 200), "A4", "500 листов", "band", top=(250, 250, 248))
        for k in range(5):
            dx = (0.006, -0.004, 0.003, -0.006, 0.0)[k]
            lbox(parts, -0.1485 + dx, k * 0.054, -0.105, 0.1485 + dx, k * 0.054 + 0.053, 0.105, t, (0.01, 0.55, 0.49, 0.99), (0.52, 0.72, 0.98, 0.99), (0.01, 0.01, 0.49, 0.99))
    elif kind == "milk":             # 4 x 2 пакета 1 л
        t = label_texture("goods_milk.jpg", (250, 250, 252), (40, 120, 215), "МОЛОКО", "3,2 %  1 л", "band", top=(250, 250, 252))
        grid(4, 2, 0.072, 0.20, 0.072, 0.008, t)
        for i in range(4):               # "крыши" пакетов
            for j in range(2):
                x = (i - 1.5) * 0.08; z = (j - 0.5) * 0.08
                parts.append(quad_part([(x - 0.036, 0.20, z + 0.036), (x + 0.036, 0.20, z + 0.036), (x + 0.036, 0.225, z), (x - 0.036, 0.225, z)], [(0.52, 0.7), (0.98, 0.7), (0.98, 0.3), (0.52, 0.3)], t))
                parts.append(quad_part([(x + 0.036, 0.20, z - 0.036), (x - 0.036, 0.20, z - 0.036), (x - 0.036, 0.225, z), (x + 0.036, 0.225, z)], [(0.52, 0.7), (0.98, 0.7), (0.98, 0.3), (0.52, 0.3)], t))
    elif kind == "yogurt":           # 6 x 2 стаканчиков
        t = label_texture("goods_yogurt.jpg", (255, 250, 245), (226, 70, 120), "ЙОГУРТ", "клубника", "band", top=(232, 232, 236))
        for i in range(6):
            for j in range(2):
                cx, cz, r0, r1 = (i - 2.5) * 0.072, (j - 0.5) * 0.072, 0.026, 0.033
                n = 10
                for k in range(n):
                    a0, a1 = 2 * np.pi * k / n, 2 * np.pi * (k + 1) / n
                    u0, u1 = 0.02 + 0.46 * k / n, 0.02 + 0.46 * (k + 1) / n
                    q = quad_part([(cx + r0 * np.sin(a0), 0, cz + r0 * np.cos(a0)), (cx + r0 * np.sin(a1), 0, cz + r0 * np.cos(a1)),
                                   (cx + r1 * np.sin(a1), 0.085, cz + r1 * np.cos(a1)), (cx + r1 * np.sin(a0), 0.085, cz + r1 * np.cos(a0))],
                                  [(u0, 0.99), (u1, 0.99), (u1, 0.3), (u0, 0.3)], t)
                    parts.append(q)
                parts.append(quad_part([(cx + r1 * np.sin(2 * np.pi * k / n), 0.085, cz + r1 * np.cos(2 * np.pi * k / n)) for k in range(n)],
                                       [(0.75 + 0.2 * np.sin(2 * np.pi * k / n), 0.35 + 0.3 * np.cos(2 * np.pi * k / n)) for k in range(n)], t))
    elif kind == "sausage":          # 3 x 2 батона
        t = label_texture("goods_sausage.jpg", (214, 120, 110), (150, 30, 40), "ДОКТОРСКАЯ", "варёная", "band", top=(214, 120, 110))
        for i in range(2):
            for j in range(3):
                cz = (j - 1) * 0.066; x0 = (i - 1) * 0.262 + 0.004
                for q in cyl_x_part(0, 0.03, cz, 0.03, x0, x0 + 0.254, t, t, n=10):
                    uv = q["uv"]
                    if len(q["pos"]) == 4:        # обод: растянуть этикетку по длине батона
                        q["uv"] = np.array([(0.02, 0.6), (0.02, 0.99), (0.48, 0.99), (0.48, 0.6)], np.float32)
                    else:
                        q["uv"] = (np.array([0.75, 0.4]) + (uv - 0.5) * 0.1).astype(np.float32)
                    parts.append(q)
    elif kind == "meat":             # 3 x 2 лотка под плёнкой
        t = label_texture("goods_meat.jpg", (240, 240, 236), (176, 46, 50), "СВИНИНА", "охлаждённая", "meat", top=(240, 240, 236))
        grid(3, 2, 0.19, 0.045, 0.14, 0.012, t, front=(0.52, 0.02, 0.98, 0.3), side=(0.52, 0.02, 0.98, 0.3), top=(0.01, 0.01, 0.49, 0.99))
    elif kind == "dumplings":        # 2 x 2 пачки в два слоя
        t = label_texture("goods_dumplings.jpg", (200, 34, 44), (252, 236, 200), "ПЕЛЬМЕНИ", "800 г", "dark", top=(200, 34, 44))
        grid(2, 2, 0.20, 0.06, 0.15, 0.01, t, ny=2, front=(0.52, 0.02, 0.98, 0.3), side=(0.52, 0.02, 0.98, 0.3), top=(0.01, 0.01, 0.49, 0.99), jit=0.012)
    elif kind == "icecream":         # 4 x 3 брикета
        t = label_texture("goods_icecream.jpg", (70, 150, 220), (255, 255, 255), "ПЛОМБИР", "", "dark", top=(70, 150, 220))
        grid(4, 3, 0.062, 0.035, 0.115, 0.008, t, front=(0.52, 0.02, 0.98, 0.3), side=(0.52, 0.02, 0.98, 0.3), top=(0.01, 0.01, 0.49, 0.99))
    elif kind == "phones":           # 4 коробки стоя
        t = label_texture("goods_phones.jpg", (24, 26, 34), (90, 170, 255), "СМАРТФОН", "128 ГБ", "dark", top=(24, 26, 34))
        grid(4, 1, 0.095, 0.18, 0.04, 0.02, t)
    elif kind == "headphones":       # 3 x 2 коробки
        t = label_texture("goods_headphones.jpg", (245, 245, 247), (230, 90, 40), "НАУШНИКИ", "беспроводные", "band", top=(245, 245, 247))
        grid(3, 2, 0.16, 0.19, 0.07, 0.012, t)
    elif kind == "powerbank":        # 4 x 2 блистера стоя
        t = label_texture("goods_powerbank.jpg", (36, 150, 110), (20, 40, 50), "10 000 мА·ч", "аккумулятор", "band", top=(36, 150, 110))
        grid(4, 2, 0.085, 0.15, 0.028, 0.014, t)
    for p in parts:
        p["pos"] = p["pos"].astype(np.float32)
    return fix_winding(parts)


def cold_textures():
    from PIL import ImageDraw
    Image.new("RGB", (8, 8), (240, 241, 243)).save(os.path.join(OUT, "cold_white.jpg"), quality=95)
    Image.new("RGB", (8, 8), (52, 58, 66)).save(os.path.join(OUT, "cold_dark.jpg"), quality=95)
    Image.new("RGB", (8, 8), (250, 252, 255)).save(os.path.join(OUT, "cold_light.jpg"), quality=95)
    im = Image.new("RGB", (128, 32), (36, 110, 190))            # синяя полоса с названием по верху
    d = ImageDraw.Draw(im)
    d.rectangle((0, 26, 128, 32), fill=(230, 232, 236))
    im.save(os.path.join(OUT, "cold_band.jpg"), quality=92)
    im = Image.new("RGB", (64, 64), (196, 214, 226))            # матовое стекло / лёд
    d = ImageDraw.Draw(im)
    for k in range(0, 64, 8):
        d.line((k, 0, k + 20, 64), fill=(210, 226, 236), width=2)
    im.save(os.path.join(OUT, "cold_glass.jpg"), quality=92)
    return "cold_white.jpg", "cold_dark.jpg", "cold_light.jpg", "cold_band.jpg", "cold_glass.jpg"


def proc_fridge():
    """открытая холодильная горка: белый корпус, тёмное нутро, пять полок с ценниками, светящийся козырёк"""
    white, dark, light, band, glass = cold_textures()
    _, _, price, grey = gondola_textures()
    W, H, D = 1.25, 2.0, 0.70
    parts, levels = [], []
    u = (0.1, 0.1, 0.9, 0.9)
    parts.append(box_part(-W / 2, 0, -D / 2, W / 2, 0.22, D / 2, u, white))                      # основание с агрегатом
    parts.append(box_part(-W / 2 + 0.02, 0.03, D / 2, W / 2 - 0.02, 0.17, D / 2 + 0.012, (0, 0, 1, 1), grey))     # решётка
    parts.append(box_part(-W / 2, 0.22, -D / 2, W / 2, H, -D / 2 + 0.06, u, white))              # задняя стенка
    parts.append(box_part(-W / 2 + 0.03, 0.22, -D / 2 + 0.06, W / 2 - 0.03, H - 0.2, -D / 2 + 0.07, u, dark))     # тёмное нутро
    for sx in (-1, 1):                                                                             # боковины
        x0, x1 = (W / 2 - 0.035, W / 2) if sx > 0 else (-W / 2, -W / 2 + 0.035)
        parts.append(box_part(x0, 0.22, -D / 2, x1, H, D / 2 - 0.12, u, white))
    parts.append(box_part(-W / 2, H - 0.2, -D / 2, W / 2, H, D / 2 - 0.06, u, white))             # козырёк
    parts.append(box_part(-W / 2, H - 0.2, D / 2 - 0.06, W / 2, H, D / 2 - 0.05, (0, 0, 1, 1), band))
    parts.append(box_part(-W / 2 + 0.05, H - 0.215, -D / 2 + 0.12, W / 2 - 0.05, H - 0.2, D / 2 - 0.12, u, light, F_EMISSIVE))   # лампа
    parts.append(box_part(-W / 2, 0.22, D / 2 - 0.05, W / 2, 0.30, D / 2, u, white))              # передний бортик
    hs = [0.24, 0.62, 0.95, 1.28, 1.58]
    for k, y in enumerate(hs):
        z1 = D / 2 - 0.06 if k == 0 else D / 2 - 0.16 - 0.03 * k
        if k:
            gondola_shelf(parts, -W / 2 + 0.035, W / 2 - 0.035, -D / 2 + 0.07, z1, y, white, price)
        else:
            parts.append(box_part(-W / 2 + 0.035, y - 0.02, -D / 2 + 0.07, W / 2 - 0.035, y, z1, u, dark))
        clear = (hs[k + 1] - y - 0.035) if k + 1 < len(hs) else (H - 0.215 - y)
        levels.append([y, -W / 2 + 0.05, -D / 2 + 0.08, W / 2 - 0.05, z1 - 0.01, clear])
    return fix_winding(parts), levels


def proc_freezer():
    """морозильный ларь: белая ванна, синий пояс, внутри корзина; товар кладут сверху"""
    white, dark, light, band, glass = cold_textures()
    W, H, D = 1.2, 0.86, 0.66
    parts = []
    u = (0.1, 0.1, 0.9, 0.9)
    t = 0.05
    parts.append(box_part(-W / 2, 0, -D / 2, W / 2, 0.42, D / 2, u, white))                       # нижняя часть целиком
    for (x0, z0, x1, z1) in ((-W / 2, -D / 2, W / 2, -D / 2 + t), (-W / 2, D / 2 - t, W / 2, D / 2), (-W / 2, -D / 2 + t, -W / 2 + t, D / 2 - t), (W / 2 - t, -D / 2 + t, W / 2, D / 2 - t)):
        parts.append(box_part(x0, 0.42, z0, x1, H, z1, u, white))                                 # стенки ванны
    parts.append(box_part(-W / 2 + t, 0.42, -D / 2 + t, W / 2 - t, 0.43, D / 2 - t, (0, 0, 4, 2), glass))       # дно во льду
    parts.append(box_part(-W / 2 - 0.004, 0.60, -D / 2 - 0.004, W / 2 + 0.004, 0.70, D / 2 + 0.004, (0, 0, 1, 1), band))     # пояс
    parts.append(box_part(-W / 2 - 0.01, H, -D / 2 - 0.01, W / 2 + 0.01, H + 0.012, -D / 2 + t, u, dark))       # рамка под стекло
    parts.append(box_part(-W / 2 - 0.01, H, D / 2 - t, W / 2 + 0.01, H + 0.012, D / 2 + 0.01, u, dark))
    levels = [[0.43, -W / 2 + t + 0.01, -D / 2 + t + 0.01, W / 2 - t - 0.01, D / 2 - t - 0.01, 0.40]]
    return fix_winding(parts), levels


def proc_showcase():
    """витрина для дорогого товара: чёрная тумба с замком, стойки, четыре полки, зеркальная задняя стенка, подсветка"""
    white, dark, light, band, glass = cold_textures()
    black = flat_texture((28, 30, 34))
    steel = flat_texture((186, 190, 196))
    W, H, D = 1.0, 1.9, 0.42
    parts, levels = [], []
    u = (0.1, 0.1, 0.9, 0.9)
    parts.append(box_part(-W / 2, 0, -D / 2, W / 2, 0.46, D / 2, u, black))                        # тумба
    parts.append(box_part(-0.035, 0.30, D / 2, 0.035, 0.36, D / 2 + 0.012, u, steel))              # замок
    parts.append(box_part(-W / 2 + 0.02, 0.05, D / 2, -0.01, 0.42, D / 2 + 0.004, u, dark))        # дверцы тумбы
    parts.append(box_part(0.01, 0.05, D / 2, W / 2 - 0.02, 0.42, D / 2 + 0.004, u, dark))
    parts.append(box_part(-W / 2 + 0.02, 0.46, -D / 2, W / 2 - 0.02, H - 0.06, -D / 2 + 0.012, (0, 0, 3, 5), glass))   # задняя стенка
    for sx in (-1, 1):
        for sz in (-1, 1):
            x0, x1 = (W / 2 - 0.03, W / 2) if sx > 0 else (-W / 2, -W / 2 + 0.03)
            z0, z1 = (D / 2 - 0.03, D / 2) if sz > 0 else (-D / 2, -D / 2 + 0.03)
            parts.append(box_part(x0, 0.46, z0, x1, H, z1, u, black))                              # стойки
    parts.append(box_part(-W / 2, H - 0.06, -D / 2, W / 2, H, D / 2, u, black))                    # крышка
    parts.append(box_part(-W / 2 + 0.06, H - 0.07, -D / 2 + 0.06, W / 2 - 0.06, H - 0.06, D / 2 - 0.06, u, light, F_EMISSIVE))   # подсветка
    hs = [0.46, 0.84, 1.18, 1.50]
    for k, y in enumerate(hs):
        if k:
            parts.append(box_part(-W / 2 + 0.03, y - 0.012, -D / 2 + 0.012, W / 2 - 0.03, y, D / 2 - 0.03, (0, 0, 3, 1), glass))
            parts.append(box_part(-W / 2 + 0.03, y - 0.014, D / 2 - 0.034, W / 2 - 0.03, y + 0.002, D / 2 - 0.03, u, steel))
        clear = (hs[k + 1] - y - 0.02) if k + 1 < len(hs) else (H - 0.075 - y)
        levels.append([y, -W / 2 + 0.04, -D / 2 + 0.02, W / 2 - 0.04, D / 2 - 0.04, clear])
    return fix_winding(parts), levels


def piece_parts(pc, tex_size):
    asset = pc["src"]
    fetch_asset(asset)
    raw = load_parts(asset, pc.get("nodes"))
    out = []
    for mname, P in raw.items():
        if mname in pc.get("drop", []):
            continue
        Q = dict(pos=P["pos"].copy(), nrm=P["nrm"].copy(), uv=P["uv"].copy(), idx=P["idx"].copy())
        if pc.get("cluster") and len(Q["idx"]) > 600:
            Q = op_cluster(Q, pc["cluster"])
        if len(Q["idx"]) == 0:
            continue
        if P["tex"] is None:
            col = P["mat"].get("pbrMetallicRoughness", {}).get("baseColorFactor", [0.6, 0.6, 0.6, 1])
            Q["tex"] = flat_texture([int(255 * min(1, max(0, c)) ** (1 / 2.2)) for c in col[:3]])
        else:
            Q["tex"] = export_texture(asset, P["tex"], tex_size)
        Q["flags"] = pc.get("flags", 0)
        Q["name"] = mname
        out.append(Q)
    if not out:
        return out
    s = pc.get("scale", 1.0)
    for Q in out:
        Q["pos"] = (Q["pos"] * s).astype(np.float32)
        if pc.get("rot"):
            rot_y(Q, pc["rot"])
    allp = np.concatenate([Q["pos"] for Q in out])
    lo, hi = allp.min(0), allp.max(0)
    cen = np.array([(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2], np.float32)
    for Q in out:
        Q["pos"] = Q["pos"] - cen
    size = hi - lo
    if pc.get("array"):
        nx, nz = pc["array"]
        gap = pc.get("gap", 0.01)
        rng = np.random.default_rng(sum(map(ord, asset)) + nx * 7 + nz)
        copies = []
        for ix in range(nx):
            for iz in range(nz):
                off = np.array([(ix - (nx - 1) / 2) * (size[0] + gap), 0, (iz - (nz - 1) / 2) * (size[2] + gap)], np.float32)
                ang = rng.uniform(-180, 180) if pc.get("jitter") else rng.uniform(-5, 5)
                for Q in out:
                    C = dict(pos=Q["pos"].copy(), nrm=Q["nrm"].copy(), uv=Q["uv"], idx=Q["idx"], tex=Q["tex"], flags=Q["flags"], name=Q["name"])
                    rot_y(C, ang)
                    C["pos"] = C["pos"] + off
                    copies.append(C)
        out = copies
    if pc.get("offset"):
        for Q in out:
            Q["pos"] = Q["pos"] + np.array(pc["offset"], np.float32)
    return out


def find_levels(parts, mode, sx, sz):
    """горизонтальные поверхности, на которые можно ставить мелкие предметы: [(y, x0, z0, x1, z1, просвет)]"""
    ys, areas, boxes = [], [], []
    for p in parts:
        t = p["pos"][p["idx"]]
        n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
        a = np.linalg.norm(n, axis=1) / 2
        up = (n[:, 1] / np.maximum(a * 2, 1e-12)) > 0.94
        if not up.any():
            continue
        ys.append(t[up][:, :, 1].mean(1)); areas.append(a[up])
        boxes.append(np.c_[t[up][:, :, 0].min(1), t[up][:, :, 2].min(1), t[up][:, :, 0].max(1), t[up][:, :, 2].max(1)])
    if not ys:
        return []
    ys, areas, boxes = np.concatenate(ys), np.concatenate(areas), np.concatenate(boxes)
    order = np.argsort(ys)
    ys, areas, boxes = ys[order], areas[order], boxes[order]
    groups, start = [], 0
    for i in range(1, len(ys) + 1):
        if i == len(ys) or ys[i] - ys[i - 1] > 0.035:
            groups.append((start, i)); start = i
    lv = []
    for a, b in groups:
        ar = areas[a:b].sum()
        if ar < 0.28 * sx * sz:
            continue
        w = areas[a:b] > 0
        bx = boxes[a:b]
        # габарит поверхности - по площади, без случайных мелких выступов
        x0, z0 = np.percentile(bx[:, 0], 2), np.percentile(bx[:, 1], 2)
        x1, z1 = np.percentile(bx[:, 2], 98), np.percentile(bx[:, 3], 98)
        lv.append([float(ys[a:b].max()), float(x0), float(z0), float(x1), float(z1), 9.0])
    lv.sort()
    lv = [l for l in lv if l[0] > 0.04]
    for i in range(len(lv) - 1):
        lv[i][5] = lv[i + 1][0] - lv[i][0] - 0.035
    lv = [l for l in lv if l[5] > 0.13]
    if mode == "top":
        lv = lv[-1:]
        if lv:
            lv[0][5] = 9.0
    return lv


def build_item(it):
    tex_size = it.get("tex", 512)
    fixed_levels = None
    if it.get("proc", "").startswith("gondola"):
        parts, fixed_levels = proc_gondola(it["proc"])
    elif it.get("proc", "").startswith("goods:"):
        parts = proc_goods(it["proc"][6:])
    elif it.get("proc") == "fridge":
        parts, fixed_levels = proc_fridge()
    elif it.get("proc") == "freezer":
        parts, fixed_levels = proc_freezer()
    elif it.get("proc") == "showcase":
        parts, fixed_levels = proc_showcase()
    elif it.get("proc", "").startswith("x:"):          # шаг 5.5: tools/items_extra.py
        import items_extra
        parts, fixed_levels = items_extra.build(it["proc"][2:], sys.modules[__name__])
    elif it.get("proc", "").startswith("h:"):          # шаг 5.15: tools/items_home.py
        import items_home
        parts, fixed_levels = items_home.build(it["proc"][2:], sys.modules[__name__])
    elif it.get("proc") == "tv_wall":
        parts = proc_tv_wall()
    elif it.get("proc") == "computer":
        parts = proc_computer()
    else:
        parts = []
        for pc in it["pieces"]:
            parts += piece_parts(pc, tex_size)
    parts = merge_parts(parts)
    allp = np.concatenate([p["pos"] for p in parts])
    lo, hi = allp.min(0), allp.max(0)
    kind = it["kind"]
    if kind == 2:       # на стене: задняя плоскость в z = 0, перед смотрит в +Z
        org = np.array([(lo[0] + hi[0]) / 2, lo[1], lo[2]], np.float32)
    elif kind == 3:     # на потолке: верх в y = 0
        org = np.array([(lo[0] + hi[0]) / 2, hi[1], (lo[2] + hi[2]) / 2], np.float32)
    else:
        org = np.array([(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2], np.float32)
    for p in parts:
        p["pos"] = (p["pos"] - org).astype(np.float32)
    tris, nch = write_ssm(os.path.join(OUT, it["id"] + ".ssm"), parts)
    size = hi - lo
    # упрощённая копия мелких предметов для показа издалека (товар на полках в глубине зала)
    lod_path = os.path.join(OUT, it["id"] + "_lod.ssm")
    lod_tris = 0
    if kind == 1 and tris > 1500:
        cell = float(max(size)) / it.get("lod_cells", 18)
        lod = []
        for p in parts:
            q = op_cluster(p, cell) if len(p["idx"]) > 200 else dict(pos=p["pos"], nrm=p["nrm"], uv=p["uv"], idx=p["idx"])
            if len(q["idx"]) == 0:
                continue
            q["tex"], q["flags"], q["name"] = p["tex"], p["flags"], p.get("name", "")
            lod.append(q)
        if lod:
            lod_tris, _ = write_ssm(lod_path, lod)
    elif os.path.exists(lod_path):
        os.remove(lod_path)
    levels = find_levels(parts, it["surf"], size[0], size[2]) if it.get("surf") else []
    if fixed_levels is not None:        # у своих моделей полки известны точно; пересчёт в оси модели (начало - центр низа)
        levels = [[l[0] - org[1], l[1] - org[0], l[2] - org[2], l[3] - org[0], l[4] - org[2], l[5]] for l in fixed_levels]
    print(f"{it['id']:20s} {tris:6d} треуг. (издалека {lod_tris:5d}), {size[0]:.2f} x {size[1]:.2f} x {size[2]:.2f} м, полок {len(levels)}: " + " ".join(f"{l[0]:.2f}" for l in levels))
    solid = it.get("solid", kind == 0)
    lines = [f"I {it['id']} {kind} {it['price']} {size[0]:.3f} {size[1]:.3f} {size[2]:.3f} {1 if solid else 0} {it.get('units', 0)} | {it['name']} | {it['cat']}" + attr_tail(it["id"])]
    for l in levels:
        lines.append("L " + " ".join(f"{v:.3f}" for v in l))
    return lines


def attr_tail(item_id):
    return (" | " + ATTRS[item_id]) if item_id in ATTRS else ""


def annotate_items():
    """вписать свойства ATTRS в уже готовый items.txt (без пересборки моделей)"""
    path = os.path.join(OUT, "..", "items.txt")
    out = []
    for ln in open(path, encoding="utf-8").read().split("\n"):
        if ln.startswith("I "):
            f = [x.strip() for x in ln.split("|")]
            ln = " | ".join(f[:3]) + attr_tail(f[0].split()[1])
        out.append(ln)
    head = "# после раздела может идти третье поле: grp= группа товара, need= нужное оборудование, zone= что даёт оборудование, tol= терпимая наценка"
    if head not in out:
        out.insert(3, head)
    open(path, "w", encoding="utf-8").write("\n".join(out))


def build_items():
    lines = ["# ShopSim: каталог предметов. Создаётся tools/make_models.py items",
             "# I id вид цена ширина высота глубина твёрдый штук | название | раздел      (вид: 0 пол, 1 мелкий, 2 стена, 3 потолок)",
             "# L высота x0 z0 x1 z1 просвет      (полка, на которую можно ставить мелкие предметы)"]
    for it in ITEMS:
        lines += build_item(it)
    open(os.path.join(OUT, "..", "items.txt"), "w", encoding="utf-8").write("\n".join(lines) + "\n")


def build_some_items(ids):
    """собрать только указанные предметы и вписать их строки в items.txt (остальной каталог не трогаем)"""
    path = os.path.join(OUT, "..", "items.txt")
    lines = open(path, encoding="utf-8").read().split("\n")
    order = [it["id"] for it in ITEMS]
    blocks, head, cur = {}, [], None            # id -> строки (I + L)
    for ln in lines:
        if ln.startswith("I "):
            cur = ln.split()[1]; blocks[cur] = [ln]
        elif ln.startswith("L ") and cur:
            blocks[cur].append(ln)
        elif ln.startswith("#"):
            head.append(ln)
    for it in ITEMS:
        if it["id"] in ids:
            blocks[it["id"]] = build_item(it)
    out = head[:]
    for i in order:
        if i in blocks:
            out += blocks[i]
    open(path, "w", encoding="utf-8").write("\n".join(out) + "\n")


if __name__ == "__main__":
    want = sys.argv[1:] or (list(MODELS) + ["items", "truck"])
    some = [n[5:] for n in want if n.startswith("item:")]
    if some:
        build_some_items(some)
    if "annotate" in want:
        annotate_items()
        want = [n for n in want if n != "annotate"]
    for n in want:
        if n.startswith("item:"):
            continue
        if n == "truck":                # грузовик доставки: отдельная модель, не предмет каталога
            parts = merge_parts(proc_truck())
            tris, _ = write_ssm(os.path.join(OUT, "truck.ssm"), parts)
            allp = np.concatenate([p["pos"] for p in parts])
            print("truck", tris, "треуг.", allp.min(0), allp.max(0))
            continue
        if n == "items":
            build_items()
        else:
            build(n, MODELS[n])
