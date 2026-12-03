#!/usr/bin/env python3
"""Шаг 5.31: готовые 3D-модели для Берлина - бронзовый солдат мемориала, кони квадриги, фонтан, двухэтажный автобус,
фургон с уличной едой, велосипед.

Источник: grab3d.com (CC0 1.0, без входа): https://grab3d.com/dl/<имя>/<имя>.glb
  soldier, horse, fountain, double-decker-bus, food-truck, bicycle
Шаг 5.32: танк Т-34-85 и гаубица для советского мемориала - OpenGameArt, CC0:
  https://opengameart.org/content/t-3485 (автор Lotnik, файл Rudy.blend)
  https://opengameart.org/content/blender-models-for-freeciv-units (набор cimpletoon, файл howitzer.blend)
Файлы .blend переводятся в OBJ программой assimp (apt install assimp-utils).

Модели тяжёлые (до 800 тыс. треугольников), поэтому каждая упрощается (pyfqmr), цвета материалов сводятся в палитру
assets/models/ber_props.png, результат - assets/models/ber_*.ssm.

    pip install pyfqmr
    python3 tools/make_landmarks.py
"""
import io
import json
import os
import struct
import subprocess
import sys
import zipfile
import urllib.request

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_models as mm

CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".cache", "grab3d")
CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
PAL = []           # цвета палитры: клетка 4 x 4 точки в картинке 64 x 64


def fetch(name):
    os.makedirs(CACHE, exist_ok=True)
    p = os.path.join(CACHE, name + ".glb")
    if not os.path.exists(p) or os.path.getsize(p) < 200000:
        tmp = "/tmp/g_%s.glb" % name
        if os.path.exists(tmp) and os.path.getsize(tmp) > 200000:
            open(p, "wb").write(open(tmp, "rb").read())
        else:
            req = urllib.request.Request("https://grab3d.com/dl/%s/%s.glb" % (name, name), headers={"User-Agent": "Mozilla/5.0"})
            open(p, "wb").write(urllib.request.urlopen(req, timeout=300).read())
    return p


def load_glb(path):
    f = open(path, "rb")
    f.read(12)
    ln, _ = struct.unpack("<II", f.read(8))
    g = json.loads(f.read(ln))
    ln2, _ = struct.unpack("<II", f.read(8))
    return g, f.read(ln2)


def acc(g, b, i):
    a = g["accessors"][i]
    bv = g["bufferViews"][a["bufferView"]]
    dt, n = CT[a["componentType"]], NC[a["type"]]
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", 0)
    size = np.dtype(dt).itemsize * n
    if stride and stride != size:
        raw = np.frombuffer(b, np.uint8, count=a["count"] * stride, offset=off).reshape(a["count"], stride)[:, :size]
        return np.ascontiguousarray(raw).view(dt).reshape(a["count"], n)
    return np.frombuffer(b, dtype=dt, count=a["count"] * n, offset=off).reshape(a["count"], n)


def node_matrix(n):
    if "matrix" in n:
        return np.array(n["matrix"], np.float64).reshape(4, 4).T
    m = np.eye(4)
    if "scale" in n:
        m = np.diag(list(n["scale"]) + [1.0]) @ m
    if "rotation" in n:
        x, y, z, w = n["rotation"]
        r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 0], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 0],
                      [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), 0], [0, 0, 0, 1]])
        m = r @ m
    if "translation" in n:
        t = np.eye(4); t[:3, 3] = n["translation"]
        m = t @ m
    return m


def mat_color(g, b, mi):
    """цвет материала: множитель, умноженный на средний цвет его текстуры"""
    if mi is None:
        return (200, 200, 200)
    m = g["materials"][mi]
    pbr = m.get("pbrMetallicRoughness", {})
    c = np.array(pbr.get("baseColorFactor", [1, 1, 1, 1])[:3], np.float64)
    tex = pbr.get("baseColorTexture")
    if tex is not None:
        try:
            im = g["images"][g["textures"][tex["index"]]["source"]]
            bv = g["bufferViews"][im["bufferView"]]
            off = bv.get("byteOffset", 0)
            pic = Image.open(io.BytesIO(b[off:off + bv["byteLength"]])).convert("RGB").resize((16, 16))
            c = c * (np.asarray(pic).reshape(-1, 3).mean(0) / 255.0) ** 2.2
        except Exception:
            pass
    return tuple(int(v) for v in np.clip(c ** (1 / 2.2) * 255, 0, 255))


def gather(g, b):
    """все треугольники сцены с учётом положений узлов: список (вершины, грани, номер материала)"""
    out = []

    def walk(ni, M):
        n = g["nodes"][ni]
        M2 = M @ node_matrix(n)
        if "mesh" in n:
            for p in g["meshes"][n["mesh"]]["primitives"]:
                if p.get("mode", 4) != 4:
                    continue
                pos = acc(g, b, p["attributes"]["POSITION"]).astype(np.float64)
                pos = (M2[:3, :3] @ pos.T).T + M2[:3, 3]
                idx = acc(g, b, p["indices"]).astype(np.int64).reshape(-1, 3) if "indices" in p else np.arange(len(pos)).reshape(-1, 3)
                out.append((pos, idx, p.get("material")))
        for c in n.get("children", []):
            walk(c, M2)
    sc = g["scenes"][g.get("scene", 0)]
    for ni in sc["nodes"]:
        walk(ni, np.eye(4))
    return out


def pal_uv(col):
    if col not in PAL:
        PAL.append(col)
    k = PAL.index(col)
    return ((k % 16) * 4 + 2) / 64.0, ((k // 16) * 4 + 2) / 64.0


def simplify(pos, idx, target):
    import pyfqmr
    if len(idx) <= target:
        return pos, idx
    s = pyfqmr.Simplify()
    s.setMesh(pos, idx)
    s.simplify_mesh(target_count=int(target), aggressiveness=6, preserve_border=True, verbose=False)
    v, f, _ = s.getMesh()
    return np.asarray(v, np.float64), np.asarray(f, np.int64)


def normals(pos, idx):
    n = np.zeros_like(pos)
    fn = np.cross(pos[idx[:, 1]] - pos[idx[:, 0]], pos[idx[:, 2]] - pos[idx[:, 0]])
    for k in range(3):
        np.add.at(n, idx[:, k], fn)
    l = np.linalg.norm(n, axis=1, keepdims=True)
    return n / np.maximum(l, 1e-12)


def convert(src, name, target, size_axis, size, flat=None, recolor=None, rot=0):
    g, b = load_glb(fetch(src))
    prims = gather(g, b)
    total = sum(len(p[1]) for p in prims)
    groups = {}
    for pos, idx, mi in prims:
        col = flat if flat else mat_color(g, b, mi)
        if recolor:
            col = recolor(col)
        groups.setdefault(col, []).append((pos, idx))
    P, N, U, I, base = [], [], [], [], 0
    for col, lst in groups.items():
        pos = np.concatenate([p for p, _ in lst]); off = 0; idx = []
        for p, i in lst:
            idx.append(i + off); off += len(p)
        idx = np.concatenate(idx)
        # одинаковые вершины склеиваем, чтобы упрощение не рвало сетку по швам
        key = np.round(pos * 20000).astype(np.int64)
        _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
        pos, idx = pos[first], inv.reshape(-1)[idx]
        idx = idx[(idx[:, 0] != idx[:, 1]) & (idx[:, 1] != idx[:, 2]) & (idx[:, 0] != idx[:, 2])]
        if len(idx) == 0:
            continue
        pos, idx = simplify(pos, idx, max(24, target * len(idx) / max(total, 1)))
        if len(idx) == 0:
            continue
        u = pal_uv(col)
        P.append(pos); N.append(normals(pos, idx)); U.append(np.tile(np.array(u, np.float32), (len(pos), 1))); I.append(idx + base); base += len(pos)
    pos = np.concatenate(P); nrm = np.concatenate(N); uv = np.concatenate(U); idx = np.concatenate(I)
    for _ in range(rot):
        pos = np.stack([pos[:, 2], pos[:, 1], -pos[:, 0]], 1); nrm = np.stack([nrm[:, 2], nrm[:, 1], -nrm[:, 0]], 1)
    lo, hi = pos.min(0), pos.max(0)
    s = size / (hi[size_axis] - lo[size_axis])
    pos = (pos - np.array([(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2])) * s
    part = dict(pos=pos.astype(np.float32), nrm=nrm.astype(np.float32), uv=uv.astype(np.float32), idx=idx, tex="ber_props.png", flags=mm.F_TWOSIDED, name=name)
    tris, _ = mm.write_ssm(os.path.join(mm.OUT, name + ".ssm"), [part])
    sz = pos.max(0) - pos.min(0)
    print(f"{name:14s} {total:7d} -> {tris:5d} треуг., {sz[0]:.2f} x {sz[1]:.2f} x {sz[2]:.2f} м, цветов {len(groups)}")


def fetch_url(url, fname):
    os.makedirs(CACHE, exist_ok=True)
    p = os.path.join(CACHE, fname)
    if not os.path.exists(p) or os.path.getsize(p) < 1000:
        tmp = os.path.join("/tmp/mdl", fname)
        if os.path.exists(tmp):
            open(p, "wb").write(open(tmp, "rb").read())
        else:
            req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
            open(p, "wb").write(urllib.request.urlopen(req, timeout=300).read())
    return p


def convert_blend(blend, name, color, length, drop_below=None):
    """файл Blender -> OBJ (assimp) -> SSM одним цветом; ось z Blender - вверх, нос модели - в сторону -y"""
    obj = blend[:-6] + ".obj"
    if not os.path.exists(obj):
        subprocess.run(["assimp", "export", blend, obj], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    V, F = [], []
    for ln in open(obj, encoding="utf-8", errors="ignore"):
        if ln.startswith("v "):
            x, y, z = [float(t) for t in ln.split()[1:4]]
            V.append((x, z, -y))
        elif ln.startswith("f "):
            ids = [int(t.split("/")[0]) - 1 for t in ln.split()[1:]]
            for k in range(1, len(ids) - 1):
                F.append((ids[0], ids[k], ids[k + 1]))
    pos = np.array(V, np.float64); idx = np.array(F, np.int64)
    if drop_below is not None:                      # убрать подставку сцены (плоскость под моделью)
        keep = (pos[idx][:, :, 1] > drop_below).any(1)
        idx = idx[keep]
    used = np.unique(idx)
    remap = -np.ones(len(pos), np.int64); remap[used] = np.arange(len(used))
    pos, idx = pos[used], remap[idx]
    lo, hi = pos.min(0), pos.max(0)
    s = length / (hi[2] - lo[2])
    pos = (pos - np.array([(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2])) * s
    nrm = normals(pos, idx)
    # у плоских деталей стороны видны с обеих сторон: сетка рисуется двусторонней
    u = pal_uv(color)
    part = dict(pos=pos.astype(np.float32), nrm=nrm.astype(np.float32), uv=np.tile(np.array(u, np.float32), (len(pos), 1)), idx=idx, tex="ber_props.png", flags=mm.F_TWOSIDED, name=name)
    tris, _ = mm.write_ssm(os.path.join(mm.OUT, name + ".ssm"), [part])
    sz = pos.max(0) - pos.min(0)
    print(f"{name:14s} {len(F):7d} -> {tris:5d} треуг., {sz[0]:.2f} x {sz[1]:.2f} x {sz[2]:.2f} м")


def bus_yellow(c):
    r, g, b = c
    if r > 110 and r > g * 1.6 and r > b * 1.6:        # красный кузов - в жёлтый берлинских автобусов
        return (242, 204, 30)
    return c


def main():
    convert("soldier", "ber_soldier", 3600, 1, 6.2, flat=(104, 126, 108))
    convert("horse", "ber_horse", 2200, 1, 2.9, flat=(98, 144, 124))
    convert("fountain", "ber_fountain", 6000, 0, 5.2)
    convert("double-decker-bus", "ber_bus", 9000, 1, 4.4, recolor=bus_yellow)
    convert("food-truck", "ber_foodtruck", 7000, 2, 6.0)
    convert("bicycle", "ber_bike", 2600, 2, 1.75)
    # шаг 5.32: техника мемориала
    convert_blend(fetch_url("https://opengameart.org/sites/default/files/Rudy.blend", "Rudy.blend"), "ber_tank", (70, 88, 60), 7.6)
    z = fetch_url("https://opengameart.org/sites/default/files/cimpletoon.zip", "cimpletoon.zip")
    hb = os.path.join(CACHE, "howitzer.blend")
    if not os.path.exists(hb):
        open(hb, "wb").write(zipfile.ZipFile(z).read("cimpletoon/howitzer.blend"))
    convert_blend(hb, "ber_howitzer", (74, 92, 64), 6.6)
    im = Image.new("RGB", (64, 64), (128, 128, 128))
    px = im.load()
    for k, c in enumerate(PAL[:256]):
        for dy in range(4):
            for dx in range(4):
                px[(k % 16) * 4 + dx, (k // 16) * 4 + dy] = c
    im.save(os.path.join(mm.OUT, "ber_props.png"))
    print("палитра: цветов", len(PAL))


if __name__ == "__main__":
    main()
