#!/usr/bin/env python3
"""ShopSim - собаки: модели Quaternius "Ultimate Animated Animals" (CC0) -> assets/models/dog_*.sdg

Хаски и сиба-ину со скелетом и анимациями. Скрипт скачивает .gltf (зеркало пакета на GitHub; оригинал -
quaternius.com), оставляет только кости, к которым привязаны вершины, «запекает» нужные анимации в готовые
матрицы костей по кадрам (уже с масштабом: длина собаки = 1, лапы на земле, нос смотрит по +Z) и пишет
двоичный файл, который читает src/life.cpp.

Запуск:  python3 tools/make_dogs.py
"""
import base64, json, os, struct, urllib.parse, urllib.request
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, "tools", ".cache", "dogs")
OUT = os.path.join(ROOT, "assets", "models")
MIRROR = "https://raw.githubusercontent.com/agentkaerf/FreeModels/main/"
FOLDER = "Ultimate Animated Animals - July 2021/glTF"
DOGS = [("Husky", "dog_husky"), ("ShibaInu", "dog_shiba")]
# клип в игре: имя в пакете, кадров в секунду
CLIPS = [("Idle", 10.0), ("Walk", 20.0), ("Gallop", 24.0), ("Jump_ToIdle", 12.0), ("Eating", 10.0)]
CT = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def fetch(name):
    path = os.path.join(CACHE, name + ".gltf")
    if not os.path.exists(path) or os.path.getsize(path) < 100000:
        os.makedirs(CACHE, exist_ok=True)
        req = urllib.request.Request(MIRROR + urllib.parse.quote(f"{FOLDER}/{name}.gltf"), headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=120) as r, open(path, "wb") as f:
            f.write(r.read())
    return path


def acc(g, buf, i):
    a = g["accessors"][i]; bv = g["bufferViews"][a["bufferView"]]
    n = NC[a["type"]]; dt = np.dtype(CT[a["componentType"]])
    off = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", 0)
    if stride and stride != dt.itemsize * n:
        raw = np.frombuffer(buf, np.uint8, count=stride * a["count"], offset=off).reshape(a["count"], stride)[:, :dt.itemsize * n]
        return np.frombuffer(raw.tobytes(), dt).reshape(a["count"], n)
    return np.frombuffer(buf, dt, count=a["count"] * n, offset=off).reshape(a["count"], n)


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
    lin = np.clip(np.asarray(lin, float), 0, 1)
    return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * lin ** (1 / 2.4) - 0.055)


def convert(src, out):
    g = json.load(open(fetch(src)))
    buf = base64.b64decode(g["buffers"][0]["uri"].split(",", 1)[1])
    nodes = g["nodes"]
    parent = {}
    for i, n in enumerate(nodes):
        for c in n.get("children", []): parent[c] = i
    skin = g["skins"][0]
    joints = skin["joints"]
    ibm = acc(g, buf, skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
    base = [(np.array(n.get("translation", [0, 0, 0]), float), np.array(n.get("rotation", [0, 0, 0, 1]), float), np.array(n.get("scale", [1, 1, 1]), float)) for n in nodes]

    def pose(local):                    # local: {узел: (t, r, s)} -> глобальные матрицы костей
        cache = {}
        def glob(i):
            if i in cache: return cache[i]
            t, r, s = local.get(i, base[i])
            m = trs(t, r, s)
            if i in parent: m = glob(parent[i]) @ m
            cache[i] = m
            return m
        return np.stack([glob(j) @ ibm[k] for k, j in enumerate(joints)])

    # сетка
    P, N, J, W, I, R = [], [], [], [], [], []
    v0 = 0
    for pr in g["meshes"][0]["primitives"]:
        a = pr["attributes"]
        p = acc(g, buf, a["POSITION"]).astype(float)
        P.append(p); N.append(acc(g, buf, a["NORMAL"]).astype(float))
        J.append(acc(g, buf, a["JOINTS_0"]).astype(int)); w = acc(g, buf, a["WEIGHTS_0"]).astype(float)
        if w.max() > 1.5: w = w / (255.0 if w.max() <= 255 else 65535.0)
        W.append(w / np.maximum(w.sum(axis=1, keepdims=True), 1e-9))
        I.append(acc(g, buf, pr["indices"]).astype(int).reshape(-1, 3) + v0)
        R.append(np.full(len(p), min(pr.get("material", 0), 5)))
        v0 += len(p)
    P, N, J, W, I, R = np.vstack(P), np.vstack(N), np.vstack(J), np.vstack(W), np.vstack(I), np.concatenate(R)
    used = sorted(set(J[W > 1e-4].tolist()))
    remap = {j: k for k, j in enumerate(used)}
    Jn = np.vectorize(lambda j: remap.get(j, 0))(J)
    Jn[W <= 1e-4] = 0

    def skinned(M):
        ph = np.hstack([P, np.ones((len(P), 1))])
        out = np.zeros((len(P), 3))
        for k in range(4):
            out += W[:, k:k + 1] * np.einsum("nij,nj->ni", M[J[:, k]], ph)[:, :3]
        return out

    def clip_frames(name, fps):
        anim = next(a for a in g["animations"] if a["name"] == name)
        chans = []
        dur = 0
        for ch in anim["channels"]:
            s = anim["samplers"][ch["sampler"]]
            t = acc(g, buf, s["input"]).astype(float)[:, 0]
            v = acc(g, buf, s["output"]).astype(float)
            chans.append((ch["target"]["node"], ch["target"]["path"], t, v))
            dur = max(dur, t[-1])
        n = max(2, int(round(dur * fps)))
        frames = []
        for k in range(n):
            tt = dur * k / n                               # петля: последний кадр не повторяет первый
            local = {}
            for node, path, t, v in chans:
                i = int(np.clip(np.searchsorted(t, tt) - 1, 0, len(t) - 2)) if len(t) > 1 else 0
                f = 0.0 if len(t) < 2 else float(np.clip((tt - t[i]) / max(t[i + 1] - t[i], 1e-9), 0, 1))
                a = v[i]; b = v[min(i + 1, len(v) - 1)]
                if path == "rotation":
                    if np.dot(a, b) < 0: b = -b
                    q = a * (1 - f) + b * f; q = q / np.linalg.norm(q)
                else: q = a * (1 - f) + b * f
                cur = list(local.get(node, base[node]))
                cur[{"translation": 0, "rotation": 1, "scale": 2}[path]] = q
                local[node] = tuple(cur)
            frames.append(pose(local))
        return frames, n / dur

    clips = [clip_frames(nm, fps) for nm, fps in CLIPS]
    # нормировка по стойке: длина 1, лапы на земле, середина между лапами в начале координат
    rest = skinned(clips[0][0][0])
    zmin, zmax = rest[:, 2].min(), rest[:, 2].max()
    names = [nodes[j]["name"] for j in joints]
    tail = set(k for k, nm in enumerate(names) if nm.startswith("Tail"))
    body = np.array([J[i, np.argmax(W[i])] not in tail for i in range(len(P))])
    zmin = rest[body, 2].min()
    sc = 1.0 / (zmax - zmin)
    Nrm = np.eye(4) * sc; Nrm[3, 3] = 1
    Nrm[:3, 3] = [-rest[:, 0].mean() * sc, -rest[:, 1].min() * sc, -(zmin + zmax) * 0.5 * sc]
    neck, head = names.index("Neck2"), names.index("Head")
    bind = [np.linalg.inv(ibm[k])[:3, 3] for k in (neck, head)]
    # толщина шеи: расстояние вершин, привязанных к шее, от оси шея-голова
    M0 = clips[0][0][0]
    a0 = (M0[neck] @ np.append(bind[0], 1))[:3]; a1 = (M0[head] @ np.append(bind[1], 1))[:3]
    ax = (a1 - a0) / np.linalg.norm(a1 - a0)
    nv = np.array([i for i in range(len(P)) if J[i, np.argmax(W[i])] in (neck, names.index("Neck1"))])
    rel = rest[nv] - a0
    neck_r = float(np.percentile(np.linalg.norm(rel - np.outer(rel @ ax, ax), axis=1), 80)) * sc if len(nv) else 0.1
    cols = [srgb(m.get("pbrMetallicRoughness", {}).get("baseColorFactor", [0.5, 0.5, 0.5, 1])[:3]) for m in g["materials"]][:6]
    while len(cols) < 6: cols.append(cols[-1])

    with open(os.path.join(OUT, out + ".sdg"), "wb") as f:
        f.write(b"SDG1")
        f.write(struct.pack("<6I", len(P), len(I), len(used), len(clips), remap[neck], remap[head]))
        f.write(struct.pack("<7f", *bind[0], *bind[1], neck_r))
        for c in cols: f.write(struct.pack("<3B", *[int(round(x * 255)) for x in c]))
        f.write(b"\0\0")
        for i in range(len(P)):
            w = np.round(W[i] * 255).astype(int); w[np.argmax(w)] += 255 - w.sum()
            f.write(struct.pack("<3f4B4BB3x", *P[i], *[int(x) for x in Jn[i]], *[int(x) for x in w], int(R[i])))
        f.write(I.astype("<u2").tobytes())
        nf = 0
        for frames, fps in clips:
            f.write(struct.pack("<If", len(frames), fps))
            for M in frames:
                MM = np.einsum("ij,njk->nik", Nrm, M[used])
                f.write(MM[:, :3, :].astype("<f4").tobytes())
            nf += len(frames)
    h = (rest[:, 1].max() - rest[:, 1].min()) * sc
    print("%s: %d вершин, %d треуг., костей %d из %d, кадров %d, высота %.2f длины, шея r=%.3f, %d КБ" %
          (out, len(P), len(I), len(used), len(joints), nf, h, neck_r, os.path.getsize(os.path.join(OUT, out + ".sdg")) // 1024))


if __name__ == "__main__":
    for src, out in DOGS: convert(src, out)
