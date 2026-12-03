#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""ShopSim, шаг 5.7: уличные мелочи из свободных наборов Quaternius (CC0), зеркало github.com/agentkaerf/FreeModels.

  python3 make_street.py          - скачать и собрать все модели из списка MODELS
  python3 make_street.py info     - только показать, что лежит в исходных файлах (узлы, размеры)

Исходники - glTF с общей текстурой-атласом. Каждая модель превращается в assets/models/<имя>.ssm,
атлас - в assets/models/q_<набор>.png. Высота подгоняется под настоящие размеры (фонарь 8 м, гидрант 0.75 м).
"""
import base64, io, json, os, sys, urllib.parse, urllib.request
import numpy as np
from PIL import Image
import make_models as mm

BASE = "https://raw.githubusercontent.com/agentkaerf/FreeModels/main/"
ZK = "Zombie Apocalypse Kit - March 2024/Environment/glTF/"
MV = "Medieval Village MegaKit[Standard]/glTF/"
CACHE = os.path.join(mm.HERE, ".cache", "quat")
OUT = mm.OUT

# имя -> (файл, узлы (None = все), высота в метрах (None = как есть * scale), scale, поворот вокруг вертикали, что считать началом координат)
MODELS = {
    "lamp_street": (ZK + "StreetLights.gltf", None, 8.2, 1.0, 0, "base"),
    "hydrant": (ZK + "FireHydrant.gltf", None, 0.78, 1.0, 0, "center"),
    "tlight": (ZK + "TrafficLight_1.gltf", None, 4.6, 1.0, 0, "base"),
    "cone": (ZK + "TrafficCone_1.gltf", None, 0.62, 1.0, 0, "center"),
    "barrier": (ZK + "PlasticBarrier.gltf", None, 0.95, 1.0, 0, "center"),
    "fence_metal": (MV + "Prop_MetalFence_Simple.gltf", None, 1.25, 1.0, 0, "center"),
    "fence_ornate": (MV + "Prop_MetalFence_Ornament.gltf", None, 1.45, 1.0, 0, "center"),
    "balcony_rail": (MV + "Balcony_Simple_Straight.gltf", None, None, 1.0, 0, "center"),
}
CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def fetch(rel):
    path = os.path.join(CACHE, rel.replace("/", "__"))
    if not os.path.exists(path):
        os.makedirs(CACHE, exist_ok=True)
        req = urllib.request.Request(BASE + urllib.parse.quote(rel), headers={"User-Agent": "ShopSimBuilder/0.3"})
        open(path, "wb").write(urllib.request.urlopen(req, timeout=60).read())
    return open(path, "rb").read()


class G:
    def __init__(self, rel):
        self.dir = rel.rsplit("/", 1)[0] + "/"
        self.j = json.loads(fetch(rel))
        self.bufs = []
        for b in self.j["buffers"]:
            u = b["uri"]
            self.bufs.append(base64.b64decode(u.split(",", 1)[1]) if u.startswith("data:") else fetch(self.dir + urllib.parse.unquote(u)))

    def acc(self, i):
        a = self.j["accessors"][i]
        bv = self.j["bufferViews"][a["bufferView"]]
        n = NC[a["type"]]
        dt = np.dtype(CT[a["componentType"]])
        off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        stride = bv.get("byteStride", 0)
        buf = self.bufs[bv["buffer"]]
        if stride and stride != dt.itemsize * n:
            raw = np.frombuffer(buf, np.uint8, count=stride * (a["count"] - 1) + dt.itemsize * n, offset=off)
            idx = (np.arange(a["count"])[:, None] * stride + np.arange(dt.itemsize * n)[None, :]).ravel()
            arr = np.frombuffer(raw[idx].tobytes(), dt).reshape(a["count"], n)
        else:
            arr = np.frombuffer(buf, dt, count=a["count"] * n, offset=off).reshape(a["count"], n)
        if a.get("normalized") and dt.kind in "iu":
            arr = arr.astype(np.float32) / np.iinfo(dt).max
        return arr

    def image(self, mat):
        pbr = self.j["materials"][mat].get("pbrMetallicRoughness", {})
        if "baseColorTexture" not in pbr:
            return None, pbr.get("baseColorFactor", [1, 1, 1, 1])
        im = self.j["images"][self.j["textures"][pbr["baseColorTexture"]["index"]]["source"]]
        if "bufferView" in im:
            bv = self.j["bufferViews"][im["bufferView"]]
            data = self.bufs[bv["buffer"]][bv.get("byteOffset", 0):bv.get("byteOffset", 0) + bv["byteLength"]]
            name = im.get("name", "atlas")
        elif im["uri"].startswith("data:"):
            data = base64.b64decode(im["uri"].split(",", 1)[1]); name = im.get("name", "atlas")
        else:
            data = fetch(self.dir + urllib.parse.unquote(im["uri"])); name = os.path.splitext(os.path.basename(im["uri"]))[0]
        return (name, data), pbr.get("baseColorFactor", [1, 1, 1, 1])

    def node_matrix(self, n):
        nd = self.j["nodes"][n]
        if "matrix" in nd:
            return np.array(nd["matrix"], np.float64).reshape(4, 4).T
        M = np.eye(4)
        if "scale" in nd:
            M = np.diag(list(nd["scale"]) + [1.0]) @ M
        if "rotation" in nd:
            x, y, z, w = nd["rotation"]
            R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 0], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 0],
                          [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), 0], [0, 0, 0, 1]])
            M = R @ M
        if "translation" in nd:
            T = np.eye(4); T[:3, 3] = nd["translation"]
            M = T @ M
        return M

    def walk(self, want=None):
        """-> список (имя узла, материал, pos, nrm, uv, idx) в мировых координатах сцены"""
        out = []

        def rec(n, M, on):
            nd = self.j["nodes"][n]
            M2 = M @ self.node_matrix(n)
            on2 = on or want is None or nd.get("name") in want
            if "mesh" in nd and on2:
                for pr in self.j["meshes"][nd["mesh"]]["primitives"]:
                    at = pr["attributes"]
                    pos = self.acc(at["POSITION"]).astype(np.float64)
                    nrm = self.acc(at["NORMAL"]).astype(np.float64) if "NORMAL" in at else np.tile([0, 1, 0], (len(pos), 1)).astype(np.float64)
                    uv = self.acc(at["TEXCOORD_0"]).astype(np.float32) if "TEXCOORD_0" in at else np.zeros((len(pos), 2), np.float32)
                    idx = self.acc(pr["indices"]).astype(np.int64).reshape(-1, 3) if "indices" in pr else np.arange(len(pos)).reshape(-1, 3)
                    pos = pos @ M2[:3, :3].T + M2[:3, 3]
                    Nm = np.linalg.inv(M2[:3, :3]).T
                    nrm = nrm @ Nm.T
                    nrm /= np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9)
                    if np.linalg.det(M2[:3, :3]) < 0:
                        idx = idx[:, ::-1]
                    out.append((nd.get("name", ""), pr.get("material", 0), pos.astype(np.float32), nrm.astype(np.float32), uv, idx))
            for c in nd.get("children", []):
                rec(c, M2, on2)

        sc = self.j["scenes"][self.j.get("scene", 0)]
        for n in sc["nodes"]:
            rec(n, np.eye(4), False)
        return out


def build(name, cfg, info=False):
    rel, nodes, height, scale, rot, origin = cfg
    g = G(rel)
    prims = g.walk(nodes)
    allp = np.concatenate([p[2] for p in prims])
    lo, hi = allp.min(0), allp.max(0)
    if info:
        print(name, "узлы:", sorted(set(p[0] for p in prims)), "размер", np.round(hi - lo, 2), "от", np.round(lo, 2), "треуг.", sum(len(p[5]) for p in prims),
              "материалы", [(m.get("name"), "tex" if "baseColorTexture" in m.get("pbrMetallicRoughness", {}) else [round(x, 2) for x in m.get("pbrMetallicRoughness", {}).get("baseColorFactor", [1, 1, 1])[:3]]) for m in g.j["materials"]])
        return
    s = (height / (hi[1] - lo[1])) if height else scale
    if origin == "base":            # начало координат - у основания (самая нижняя часть модели: столб)
        low = allp[allp[:, 1] < lo[1] + 0.05 * (hi[1] - lo[1])]
        ox, oz = low[:, 0].mean(), low[:, 2].mean()
    else:
        ox, oz = (lo[0] + hi[0]) / 2, (lo[2] + hi[2]) / 2
    parts = []
    for nname, mat, pos, nrm, uv, idx in prims:
        img, fac = g.image(mat)
        mname = g.j["materials"][mat].get("name", "")
        flags = 0
        if img is None:
            c = tuple(int(np.clip(x, 0, 1) ** (1 / 2.2) * 255) for x in fac[:3])
            tex = mm.flat_texture(c)
            if "Light" in mname or "light" in mname:
                tex = mm.flat_texture((255, 244, 214)); flags = mm.F_EMISSIVE
            uv = np.full((len(pos), 2), 0.5, np.float32)
        else:
            tn = "q_" + "".join(ch for ch in (rel.split("/")[0].split(" ")[0] + "_" + img[0]) if ch.isalnum() or ch == "_").lower() + ".png"
            tp = os.path.join(OUT, tn)
            if not os.path.exists(tp):
                im = Image.open(io.BytesIO(img[1])).convert("RGB")
                if max(im.size) > 512:
                    im = im.resize((512, 512), Image.LANCZOS)
                im.save(tp)
            tex = tn
        P = dict(pos=((pos - np.array([ox, lo[1], oz], np.float32)) * s).astype(np.float32), nrm=nrm, uv=uv, idx=idx, tex=tex, flags=flags, name=nname)
        if rot:
            mm.rot_y(P, rot)
        parts.append(P)
    parts = mm.merge_parts(parts)
    tris, n = mm.write_ssm(os.path.join(OUT, name + ".ssm"), parts)
    allp = np.concatenate([p["pos"] for p in parts])
    print(f"{name:14s} {tris:6d} треуг., частей {n}, размер {np.round(allp.max(0) - allp.min(0), 2)}, текстуры {sorted(set(p['tex'] for p in parts))}")


if __name__ == "__main__":
    info = len(sys.argv) > 1 and sys.argv[1] == "info"
    names = [a for a in sys.argv[1:] if a != "info"] or list(MODELS)
    for n in names:
        build(n, MODELS[n], info)
