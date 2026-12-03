#!/usr/bin/env python3
"""ShopSim, шаг 5.58: трассы горных туров (лыжный спуск и тропа с восхождением) -> src/swiss_tour_paths.h.

Высоты берутся из снимка рельефа: `SW_DUMP=/tmp/swh.bin ShopSim --newgame --nosound --swtest` (351 x 351 float32, шаг 10 м,
u и v от -1750 до 1750). Снимок надо делать БЕЗ вырезанных трасс (SW_NOTOUR=1), иначе трасса строится по самой себе.
Рельеф сглаживается (60 м), по нему идёт линия с заданным уклоном: спуск - наискось вниз, тропа - наискось вверх с поворотом.
"""
import sys, os
import numpy as np
from scipy.ndimage import gaussian_filter
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = sys.argv[1] if len(sys.argv) > 1 else "/tmp/swh.bin"
h = np.fromfile(src, dtype=np.float32).reshape(351, 351)
hs = gaussian_filter(h, 6.0)
gy, gx = np.gradient(hs, 10.0)
def bil(a, u, v):
    x = (u + 1750) / 10; y = (v + 1750) / 10; i = int(np.floor(x)); j = int(np.floor(y)); fx = x - i; fy = y - j
    return a[j, i] * (1 - fx) * (1 - fy) + a[j, i + 1] * fx * (1 - fy) + a[j + 1, i] * (1 - fx) * fy + a[j + 1, i + 1] * fx * fy
def walk(u, v, slope, side, n, step=20.0, turn=None):
    pts = [[u, v, bil(hs, u, v)]]
    for k in range(n):
        g = np.array([bil(gx, u, v), bil(gy, u, v)]); L = np.linalg.norm(g); e = g / L
        sd = side if turn is None or k < turn else -side
        c = np.clip(slope / L, -1, 1); s = np.sqrt(1 - c * c); p = np.array([-e[1], e[0]]) * sd
        d = e * c + p * s
        u += d[0] * step; v += d[1] * step
        pts.append([u, v, bil(hs, u, v)])
    return pts
def flat_end(pts, at_start, length):
    a, b = (pts[0], pts[1]) if at_start else (pts[-1], pts[-2])
    d = np.array([a[0] - b[0], a[1] - b[1]]); d /= np.linalg.norm(d)
    q = [a[0] + d[0] * length, a[1] + d[1] * length, a[2]]
    return [q] + pts if at_start else pts + [q]
# лыжная трасса: 900 м, уклон 0,33 (18 градусов), сверху и снизу ровные площадки
ski = walk(-900, 1600, -0.33, 1, 45)
for i in range(1, len(ski)): ski[i][2] = min(ski[i][2], ski[i - 1][2] - 1.0)
n_ski = len(ski)
ski = flat_end(flat_end(ski, True, 46), False, 56)
ski_hw = [17.0] * len(ski)
# тропа: 680 м с уклоном 0,17 и поворотом, затем 80 м крутого подъёма (уклон 0,55) и площадка у креста
hike = walk(231, 1137, 0.17, 1, 34, turn=20)
for i in range(1, len(hike)): hike[i][2] = max(hike[i][2], hike[i - 1][2] + 0.5)
n_trail = len(hike)
climb = walk(hike[-1][0], hike[-1][1], 0.55, 1, 4)[1:]
for i, q in enumerate(climb): q[2] = max(q[2], hike[-1][2] + 9.0 * (i + 1))
hike = hike + climb
hike = flat_end(flat_end(hike, True, 44), False, 14)
hike_hw = [15.0, 15.0] + [8.0] * (n_trail - 1) + [6.5] * 4 + [8.0]
def emit(name, pts, hw):
    s = "static const TP %s[] = {\n" % name
    for q, w in zip(pts, hw): s += "    {%.1ff, %.1ff, %.1ff, %.1ff},\n" % (q[0], q[1], q[2], w)
    return s + "};\n"
out = "// ShopSim, шаг 5.58: трассы горных туров. Файл создаёт tools/make_tour_paths.py, руками не править.\n"
out += "// Точка: u, v (местные оси Швейцарии), высота полотна, половина ширины.\n"
out += emit("SKI_P", ski, ski_hw) + emit("HIKE_P", hike, hike_hw)
out += "static const int HIKE_CLIMB0 = %d;      // с этой точки тропы начинается крутой подъём с тросом\n" % (n_trail)
open(os.path.join(ROOT, "src", "swiss_tour_paths.h"), "w").write(out)
for nm, p in (("ski", ski), ("hike", hike)):
    dev = [bil(h, a, b) - c for a, b, c in p]
    L = sum(np.hypot(p[i + 1][0] - p[i][0], p[i + 1][1] - p[i][1]) for i in range(len(p) - 1))
    print(nm, "pts", len(p), "len %.0f" % L, "h %.0f -> %.0f" % (p[0][2], p[-1][2]), "dev %.0f..%.0f" % (min(dev), max(dev)),
          "u %.0f..%.0f v %.0f..%.0f" % (min(q[0] for q in p), max(q[0] for q in p), min(q[1] for q in p), max(q[1] for q in p)))
    print("   start (%.0f, %.0f) end (%.0f, %.0f)" % (p[0][0], p[0][1], p[-1][0], p[-1][1]))
