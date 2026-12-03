#!/usr/bin/env python3
# ShopSim, шаг 5.12: модели эффектов для экстренных служб - проблесковые маячки, клубы дыма, языки пламени, струя воды.
# Формат .ssm тот же, что у tools/make_models.py. Запуск: python3 tools/make_fx.py
import os, struct, math
import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "models")
F_EMISSIVE = 8

def write_ssm(name, pos, nrm, uv, idx, tex, flags):
    pos, nrm, uv = np.asarray(pos, np.float32), np.asarray(nrm, np.float32), np.asarray(uv, np.float32)
    idx = np.asarray(idx, np.uint16)
    with open(os.path.join(OUT, name + ".ssm"), "wb") as f:
        f.write(b"SSM1"); f.write(struct.pack("<I", 1)); f.write(struct.pack("<6f", *pos.min(0), *pos.max(0)))
        nm = tex.encode()
        pmin, pmax, umin, umax = pos.min(0), pos.max(0), uv.min(0), uv.max(0)
        f.write(struct.pack("<B", len(nm))); f.write(nm)
        f.write(struct.pack("<III", flags, len(pos), idx.size))
        f.write(struct.pack("<10f", *pmin, *pmax, *umin, *umax))
        v = np.zeros(len(pos), dtype=[("p", "<u2", 3), ("n", "i1", 3), ("z", "u1"), ("t", "<u2", 2)])
        v["p"] = np.round((pos - pmin) / np.maximum(pmax - pmin, 1e-9) * 65535)
        v["n"] = np.round(np.clip(nrm, -1, 1) * 127)
        v["t"] = np.round((uv - umin) / np.maximum(umax - umin, 1e-9) * 65535)
        f.write(v.tobytes()); f.write(idx.astype("<u2").tobytes())
    print(name, len(idx) // 3, "tri")

def flat(tris, uvf):
    """Плоская заливка: у каждого треугольника свои вершины и своя нормаль."""
    pos, nrm, uv, idx = [], [], [], []
    for a, b, c in tris:
        a, b, c = np.array(a, float), np.array(b, float), np.array(c, float)
        n = np.cross(b - a, c - a); n /= max(np.linalg.norm(n), 1e-9)
        for p in (a, b, c):
            idx.append(len(pos)); pos.append(p); nrm.append(n); uv.append(uvf(p))
    return pos, nrm, uv, idx

def box(x0, y0, z0, x1, y1, z1):
    q = [((x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)), ((x1,y0,z0),(x0,y0,z0),(x0,y1,z0),(x1,y1,z0)),
         ((x1,y0,z1),(x1,y0,z0),(x1,y1,z0),(x1,y1,z1)), ((x0,y0,z0),(x0,y0,z1),(x0,y1,z1),(x0,y1,z0)),
         ((x0,y1,z1),(x1,y1,z1),(x1,y1,z0),(x0,y1,z0)), ((x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1))]
    t = []
    for a, b, c, d in q: t += [(a, b, c), (a, c, d)]
    return t

def icosphere(r, sub):
    t = (1 + 5 ** 0.5) / 2
    v = [(-1,t,0),(1,t,0),(-1,-t,0),(1,-t,0),(0,-1,t),(0,1,t),(0,-1,-t),(0,1,-t),(t,0,-1),(t,0,1),(-t,0,-1),(-t,0,1)]
    v = [np.array(p, float) / np.linalg.norm(p) for p in v]
    f = [(0,11,5),(0,5,1),(0,1,7),(0,7,10),(0,10,11),(1,5,9),(5,11,4),(11,10,2),(10,7,6),(7,1,8),
         (3,9,4),(3,4,2),(3,2,6),(3,6,8),(3,8,9),(4,9,5),(2,4,11),(6,2,10),(8,6,7),(9,8,1)]
    tris = [(v[a], v[b], v[c]) for a, b, c in f]
    for _ in range(sub):
        nt = []
        for a, b, c in tris:
            ab, bc, ca = [(p + q) / np.linalg.norm(p + q) for p, q in ((a, b), (b, c), (c, a))]
            nt += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        tris = nt
    return [tuple(p * r for p in tr) for tr in tris]

def solid(name, rgb):
    Image.new("RGB", (4, 4), rgb).save(os.path.join(OUT, name))

def gradient(name, stops, h=32):
    im = Image.new("RGB", (4, h))
    for y in range(h):
        k = y / (h - 1) * (len(stops) - 1)
        i = min(int(k), len(stops) - 2); f = k - i
        c = tuple(int(stops[i][j] + (stops[i + 1][j] - stops[i][j]) * f) for j in range(3))
        for x in range(4): im.putpixel((x, y), c)
    im.save(os.path.join(OUT, name))

def main():
    one = lambda p: (0.5, 0.5)
    solid("fx_red.png", (255, 40, 30)); solid("fx_blue.png", (40, 110, 255)); solid("fx_water.png", (190, 225, 255))
    solid("fx_smoke.png", (165, 163, 160)); solid("fx_soot.png", (40, 38, 37))
    gradient("fx_flame.png", [(255, 244, 170), (255, 190, 50), (255, 110, 20), (200, 40, 10)])   # сверху вниз по v: v=0 - верх картинки
    write_ssm("beacon_r", *flat(box(-.5, -.5, -.5, .5, .5, .5), one), "fx_red.png", F_EMISSIVE)
    write_ssm("beacon_b", *flat(box(-.5, -.5, -.5, .5, .5, .5), one), "fx_blue.png", F_EMISSIVE)
    # клуб дыма: гроздь из четырёх шаров с гладкими нормалями - в столбе они сливаются в клубящуюся массу
    rng = np.random.RandomState(7)
    pos, nrm, uv, idx = [], [], [], []
    for (cx, cy, cz, r) in [(0, 0, 0, 0.36), (0.22, 0.10, 0.05, 0.25), (-0.16, 0.14, 0.17, 0.26), (-0.04, -0.12, -0.22, 0.27), (0.05, 0.24, -0.08, 0.2)]:
        c = np.array([cx, cy, cz])
        for tr in icosphere(1.0, 1):
            for q in tr:
                idx.append(len(pos)); pos.append(c + q * r); nrm.append(q); uv.append((0.5, 0.5))
    solid("fx_smoke2.png", (88, 86, 84))
    write_ssm("fx_puff", pos, nrm, uv, idx, "fx_smoke.png", 0)
    write_ssm("fx_puff2", pos, nrm, uv, idx, "fx_smoke2.png", 0)
    write_ssm("fx_soot", pos, nrm, uv, idx, "fx_soot.png", 0)
    write_ssm("fx_drop", *flat(icosphere(0.5, 0), one), "fx_water.png", F_EMISSIVE)
    # язык пламени: капля, низ в y = 0, верх в y = 1; цвет по высоте
    ring, n = [], 6
    prof = [(0.0, 0.16), (0.22, 0.34), (0.5, 0.26), (0.78, 0.12), (1.0, 0.0)]
    tris = []
    for (y0, r0), (y1, r1) in zip(prof[:-1], prof[1:]):
        for k in range(n):
            a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
            p00 = (math.cos(a0) * r0, y0, math.sin(a0) * r0); p01 = (math.cos(a1) * r0, y0, math.sin(a1) * r0)
            p10 = (math.cos(a0) * r1, y1, math.sin(a0) * r1); p11 = (math.cos(a1) * r1, y1, math.sin(a1) * r1)
            tris.append((p00, p10, p11))
            if r1 > 0: pass
            tris.append((p00, p11, p01))
    tris = [t for t in tris if np.linalg.norm(np.cross(np.array(t[1]) - np.array(t[0]), np.array(t[2]) - np.array(t[0]))) > 1e-7]
    write_ssm("fx_flame", *flat(tris, lambda p: (0.5, 1.0 - 0.94 * p[1] - 0.03)), "fx_flame.png", F_EMISSIVE | 2)

if __name__ == "__main__":
    main()
