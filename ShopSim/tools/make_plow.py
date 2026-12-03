#!/usr/bin/env python3
# ShopSim, шаг 5.13: модели для зимы - отвал снегоуборочной машины, оранжевый маячок, лопата игрока, ком снега.
# Формат .ssm тот же, что у tools/make_models.py. Запуск: python3 tools/make_plow.py  (нужны numpy и Pillow)
import os, sys, math
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_fx import write_ssm, flat, box, icosphere, solid, OUT, F_EMISSIVE

# палитра: клетки 16 x 16 в картинке 64 x 32
PAL = {"orange": (0, 0, (232, 120, 22)), "steel": (1, 0, (58, 60, 64)), "edge": (2, 0, (150, 152, 156)), "black": (3, 0, (24, 24, 26)),
       "yellow": (0, 1, (240, 200, 30)), "wood": (1, 1, (176, 132, 78)), "alu": (2, 1, (186, 190, 196)), "red": (3, 1, (190, 40, 30))}

def palette():
    im = Image.new("RGB", (64, 32))
    for cx, cy, c in PAL.values():
        for y in range(16):
            for x in range(16): im.putpixel((cx * 16 + x, cy * 16 + y), c)
    im.save(os.path.join(OUT, "plow.png"))

def uvc(name):
    cx, cy, _ = PAL[name]
    return ((cx + 0.5) / 4.0, (cy + 0.5) / 2.0)

class Parts:
    def __init__(self): self.pos, self.nrm, self.uv, self.idx = [], [], [], []
    def add(self, tris, colour, m=None, two=False):
        u = uvc(colour)
        if m is not None: tris = [tuple(tuple(m(np.array(p, float))) for p in t) for t in tris]
        if two: tris = tris + [(t[0], t[2], t[1]) for t in tris]
        p, n, uv, ix = flat(tris, lambda q: u)
        o = len(self.pos)
        self.pos += p; self.nrm += n; self.uv += uv; self.idx += [i + o for i in ix]
    def write(self, name, flags=0): write_ssm(name, self.pos, self.nrm, self.uv, self.idx, "plow.png", flags)

def roty(a):
    c, s = math.cos(a), math.sin(a)
    return lambda p: np.array([p[0] * c + p[2] * s, p[1], -p[0] * s + p[2] * c])

def rotx(a):
    c, s = math.cos(a), math.sin(a)
    return lambda p: np.array([p[0], p[1] * c - p[2] * s, p[1] * s + p[2] * c])

def quad(a, b, c, d): return [(a, b, c), (a, c, d)]

def blade():
    P = Parts()
    W, H, N = 3.5, 0.98, 7
    ang = math.radians(26)              # отвал повёрнут: снег уходит вправо
    turn = roty(-ang)
    place = lambda p: turn(p) + np.array([0.0, 0.06, 0.62])
    # изогнутый лист: дуга в сечении, вогнутая сторона вперёд (+z)
    prof = []
    for k in range(N + 1):
        t = k / N
        a = math.radians(-58 + 116 * t)
        prof.append((0.42 * (1 - math.cos(a)) - 0.20, 0.02 + H * t))        # (z, y)
    for k in range(N):
        (z0, y0), (z1, y1) = prof[k], prof[k + 1]
        col = "edge" if k == 0 else "yellow" if k == N - 1 else "orange"
        P.add(quad((-W / 2, y0, z0), (W / 2, y0, z0), (W / 2, y1, z1), (-W / 2, y1, z1)), col, place, two=True)
    # чёрные полосы на жёлтой кромке
    (z0, y0), (z1, y1) = prof[N - 1], prof[N]
    for i in range(7):
        x0 = -W / 2 + W * (i + 0.15) / 7; x1 = x0 + W / 7 * 0.42
        P.add(quad((x0, y0, z0 + 0.012), (x1, y0, z0 + 0.012), (x1 + 0.12, y1, z1 + 0.012), (x0 + 0.12, y1, z1 + 0.012)), "black", place)
    # рёбра жёсткости сзади и боковые щёки
    for x in (-1.55, -0.78, 0.0, 0.78, 1.55):
        P.add(box(x - 0.035, 0.08, -0.34, x + 0.035, 0.92, -0.18), "steel", place)
    P.add(box(-W / 2, 0.42, -0.36, W / 2, 0.52, -0.28), "steel", place)
    # рама и толкающие брусья к машине (не повёрнуты)
    for x in (-0.55, 0.55):
        P.add(box(x - 0.06, 0.30, -0.75, x + 0.06, 0.42, 0.45), "steel")
    P.add(box(-0.62, 0.28, -0.80, 0.62, 0.62, -0.66), "steel")
    P.add(box(-0.09, 0.45, -0.70, 0.09, 0.95, -0.55), "black")      # гидроцилиндр
    P.write("plow_blade")

def shovel():
    # лопата для снега: черенок вдоль +z от руки, совок впереди. Начало координат - там, где держит правая рука.
    P = Parts()
    n = 6
    r = 0.017
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        p0, p1 = (math.cos(a0) * r, math.sin(a0) * r), (math.cos(a1) * r, math.sin(a1) * r)
        P.add(quad((p0[0], p0[1], -0.42), (p1[0], p1[1], -0.42), (p1[0], p1[1], 0.80), (p0[0], p0[1], 0.80)), "wood", two=True)
    # ручка-скоба сзади
    P.add(box(-0.07, -0.02, -0.50, 0.07, 0.02, -0.46), "black")
    P.add(box(-0.07, -0.02, -0.46, -0.05, 0.02, -0.40), "black"); P.add(box(0.05, -0.02, -0.46, 0.07, 0.02, -0.40), "black")
    # совок: широкий, слегка вогнутый, с бортиками и стальной кромкой
    W, L, m = 0.46, 0.40, 5
    tilt = rotx(math.radians(-14))
    put = lambda p: tilt(p - np.array([0, 0, 0.80])) + np.array([0, 0, 0.80])
    for i in range(m):
        x0, x1 = -W / 2 + W * i / m, -W / 2 + W * (i + 1) / m
        y = lambda x: 0.035 * (2 * x / W) ** 2 - 0.02
        col = "red"
        P.add(quad((x0, y(x0), 0.80), (x1, y(x1), 0.80), (x1, y(x1), 0.80 + L), (x0, y(x0), 0.80 + L)), col, put, two=True)
    P.add(quad((-W / 2, 0.015, 0.80), (-W / 2, 0.075, 0.80), (-W / 2, 0.035, 0.80 + L), (-W / 2, 0.015, 0.80 + L)), "red", put, two=True)
    P.add(quad((W / 2, 0.015, 0.80), (W / 2, 0.075, 0.80), (W / 2, 0.035, 0.80 + L), (W / 2, 0.015, 0.80 + L)), "red", put, two=True)
    P.add(quad((-W / 2, -0.02, 0.80), (W / 2, -0.02, 0.80), (W / 2, 0.08, 0.80), (-W / 2, 0.08, 0.80)), "red", put, two=True)
    P.add(box(-W / 2, -0.012, 0.80 + L - 0.03, W / 2, 0.022, 0.80 + L + 0.012), "alu", put)
    P.write("shovel")

def main():
    palette()
    one = lambda p: (0.5, 0.5)
    solid("fx_orange.png", (255, 150, 20)); solid("fx_snow.png", (236, 240, 248))
    write_ssm("beacon_o", *flat(box(-.5, -.5, -.5, .5, .5, .5), one), "fx_orange.png", F_EMISSIVE)
    pos, nrm, uv, idx = [], [], [], []
    for (cx, cy, cz, r) in [(0, 0, 0, 0.36), (0.22, 0.10, 0.05, 0.25), (-0.16, 0.14, 0.17, 0.26), (-0.04, -0.12, -0.22, 0.27), (0.05, 0.24, -0.08, 0.2)]:
        c = np.array([cx, cy, cz])
        for tr in icosphere(1.0, 1):
            for q in tr:
                idx.append(len(pos)); pos.append(c + q * r); nrm.append(q); uv.append((0.5, 0.5))
    write_ssm("fx_snow", pos, nrm, uv, idx, "fx_snow.png", 0)
    blade(); shovel()

if __name__ == "__main__":
    main()
