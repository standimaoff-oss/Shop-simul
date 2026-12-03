#!/usr/bin/env python3
"""ShopSim, шаг 5.26: новая уличная скамейка (и урна) вместо прежних моделей.

Источник: набор «Lamp Post Bench TrashCan» (автор loafbrr, CC0), OpenGameArt:
https://opengameart.org/content/lamp-post-bench-trashcan
Из общего glTF берутся узлы Bench и TrashCan + TrashCanLid, текстура BenchTrashCan_Base Color.
Результат: assets/models/bench.ssm, bench_wood.ssm (та же скамейка, тёмная морилка), bin_street.ssm и текстуры.
Перед у скамейки смотрит в +z, длинная сторона - вдоль x (как у прежних моделей).
"""
import base64, io, json, os, sys, urllib.request, zipfile
import numpy as np
from PIL import Image, ImageEnhance

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_models as mm

URL = "https://opengameart.org/sites/default/files/lamppostbenchtrashcan_fbx_gltf_textures_blend.zip"
CACHE = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".cache", "oga_bench")
CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def fetch():
    os.makedirs(CACHE, exist_ok=True)
    z = os.path.join(CACHE, "pack.zip")
    if not os.path.exists(z):
        req = urllib.request.Request(URL, headers={"User-Agent": "Mozilla/5.0"})
        open(z, "wb").write(urllib.request.urlopen(req, timeout=120).read())
    zf = zipfile.ZipFile(z)
    g = json.loads(zf.read("GLTF/LampPostTrachCanBench.gltf"))
    bufs = [base64.b64decode(b["uri"].split(",", 1)[1]) for b in g["buffers"]]
    return g, bufs


def acc(g, bufs, i):
    a = g["accessors"][i]
    bv = g["bufferViews"][a["bufferView"]]
    dt, n = CT[a["componentType"]], NC[a["type"]]
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", 0)
    b = bufs[bv["buffer"]]
    size = np.dtype(dt).itemsize * n
    if stride and stride != size:
        raw = np.frombuffer(b, np.uint8, count=a["count"] * stride, offset=off).reshape(a["count"], stride)[:, :size]
        return np.ascontiguousarray(raw).view(dt).reshape(a["count"], n)
    return np.frombuffer(b, dtype=dt, count=a["count"] * n, offset=off).reshape(a["count"], n)


def node_geo(g, bufs, names):
    P, N, U, I, base = [], [], [], [], 0
    for n in g["nodes"]:
        if n.get("name") not in names:
            continue
        t = np.array(n.get("translation", [0, 0, 0]), np.float32)
        for p in g["meshes"][n["mesh"]]["primitives"]:
            pos = acc(g, bufs, p["attributes"]["POSITION"]).astype(np.float32) + t
            P.append(pos); N.append(acc(g, bufs, p["attributes"]["NORMAL"]).astype(np.float32))
            U.append(acc(g, bufs, p["attributes"]["TEXCOORD_0"]).astype(np.float32))
            I.append(acc(g, bufs, p["indices"]).astype(np.int64).reshape(-1, 3) + base); base += len(pos)
    return np.concatenate(P), np.concatenate(N), np.concatenate(U), np.concatenate(I)


def image(g, bufs, name):
    for im in g["images"]:
        if im["name"] == name:
            bv = g["bufferViews"][im["bufferView"]]
            off = bv.get("byteOffset", 0)
            return Image.open(io.BytesIO(bufs[bv["buffer"]][off:off + bv["byteLength"]])).convert("RGB")
    raise KeyError(name)


def export(name, geo, tex, length=None, height=None, rot=0):
    pos, nrm, uv, idx = geo
    pos = pos.copy(); nrm = nrm.copy()
    for _ in range(rot):                                    # поворот на 90° вокруг вертикали
        pos = np.stack([pos[:, 2], pos[:, 1], -pos[:, 0]], 1); nrm = np.stack([nrm[:, 2], nrm[:, 1], -nrm[:, 0]], 1)
    lo, hi = pos.min(0), pos.max(0)
    s = (length / (hi[0] - lo[0])) if length else (height / (hi[1] - lo[1]))
    pos = (pos - np.array([(lo[0] + hi[0]) / 2, lo[1], (lo[2] + hi[2]) / 2], np.float32)) * s
    part = dict(pos=pos.astype(np.float32), nrm=nrm, uv=uv, idx=idx, tex=tex, flags=mm.F_TWOSIDED, name=name)
    tris, _ = mm.write_ssm(os.path.join(mm.OUT, name + ".ssm"), [part])
    sz = pos.max(0) - pos.min(0)
    print(f"{name:12s} {tris:5d} треуг., размер {sz[0]:.2f} x {sz[1]:.2f} x {sz[2]:.2f} м, текстура {tex}")


def main():
    g, bufs = fetch()
    im = image(g, bufs, "BenchTrashCan_Base Color").resize((1024, 1024), Image.LANCZOS)
    im.save(os.path.join(mm.OUT, "bench_street.jpg"), quality=86)
    dark = ImageEnhance.Brightness(ImageEnhance.Color(im).enhance(0.8)).enhance(0.72)
    dark.save(os.path.join(mm.OUT, "bench_street_dark.jpg"), quality=86)
    rot = int(sys.argv[1]) if len(sys.argv) > 1 else 0
    bench = node_geo(g, bufs, {"Bench"})
    lo, hi = bench[0].min(0), bench[0].max(0)
    print("скамейка в исходнике:", (hi - lo).round(3))
    if (hi - lo)[2] > (hi - lo)[0]:
        rot += 1
    export("bench", bench, "bench_street.jpg", length=1.9, rot=rot)
    export("bench_wood", bench, "bench_street_dark.jpg", length=1.9, rot=rot)
    export("bin_street", node_geo(g, bufs, {"TrashCan", "TrashCanLid"}), "bench_street.jpg", height=0.95)


if __name__ == "__main__":
    main()
