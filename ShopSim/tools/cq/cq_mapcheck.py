#!/usr/bin/env python3
"""Проверка дорожек прохожих в assets/chongqing.txt (шаг 5.81). Запуск: python3 cq_mapcheck.py <chongqing.txt>

1. Каждая дорожка (W) и каждый переход (WX) на всю свою ширину свободны по правилу игры cq::blocked: столб (C) с запасом 0,2 м,
   ограждение (L) с запасом 0,26 м, дом (P) с запасом 0,2 м, край площадки (PLAY). Проверка точная: полоса дорожки против каждой преграды.
2. Сеть дорожек: сколько отдельных кусков, какая доля длины в самом большом, сколько тупиков. Узел - как в игре: концы ближе 1,5 м - один узел.
3. Дорожки (W), которые лежат на проезжей части (R): должно быть 0 - через улицу ведут только переходы (WX).
Печатает: BAD n of m | NET parts=… main=…% dead_ends=… | ON_ROAD n
"""
import sys, math
from shapely.geometry import Point, LineString, Polygon
from shapely.strtree import STRtree
from shapely.ops import unary_union
geo = []; W = []; play = None; roads = []
for l in open(sys.argv[1], encoding="utf-8", errors="replace"):
    p = l.split()
    if not p: continue
    if p[0] == "C": geo.append(Point(float(p[1]), float(p[2])).buffer(float(p[3]) + 0.2))
    elif p[0] == "L": geo.append(LineString([(float(p[1]), float(p[2])), (float(p[3]), float(p[4]))]).buffer(0.26))
    elif p[0] == "P":
        n = int(p[1]); c = [float(x) for x in p[2:2 + 2 * n]]
        if n >= 3: geo.append(Polygon(list(zip(c[0::2], c[1::2]))).buffer(0).buffer(0.2))
    elif p[0] in ("W", "WX"): W.append((p[0], [float(x) for x in p[1:7]]))
    elif p[0] == "PLAY": play = [float(x) for x in p[1:5]]
    elif p[0] == "R":
        n = int(p[13]); c = [float(x) for x in p[14:14 + 2 * n]]; roads.append(LineString(list(zip(c[0::2], c[1::2]))).buffer(float(p[5]) / 2 - 0.4, cap_style="flat"))
tree = STRtree(geo)
def hit(g):
    x0, z0, x1, z1 = g.bounds
    return x0 < play[0] or x1 > play[2] or z0 < play[1] or z1 > play[3] or any(geo[int(i)].intersects(g) for i in tree.query(g))
bad = 0
for k, (x0, z0, x1, z1, wl, wr) in W:
    L = math.hypot(x1 - x0, z1 - z0); tx = (x1 - x0) / L; tz = (z1 - z0) / L
    band = Polygon([(x0 - tz * wl, z0 + tx * wl), (x1 - tz * wl, z1 + tx * wl), (x1 + tz * wr, z1 - tx * wr), (x0 + tz * wr, z0 - tx * wr)]) if wl + wr > 0.01 else LineString([(x0, z0), (x1, z1)])
    if hit(band) or hit(LineString([(x0, z0), (x1, z1)])): bad += 1; print(k, "%.2f %.2f -> %.2f %.2f" % (x0, z0, x1, z1), "L=%.1f wl=%.2f wr=%.2f" % (L, wl, wr))
print("BAD", bad, "of", len(W))
cells = {}; pts = []; par = []
def node(x, z):
    kx, kz = int(math.floor(x / 1.5)), int(math.floor(z / 1.5))
    for ix in (kx - 1, kx, kx + 1):
        for iz in (kz - 1, kz, kz + 1):
            for j in cells.get((ix, iz), ()):
                if math.hypot(pts[j][0] - x, pts[j][1] - z) < 1.5: return j
    cells.setdefault((kx, kz), []).append(len(pts)); pts.append((x, z)); par.append(len(par)); return len(pts) - 1
def find(i):
    while par[i] != i: par[i] = par[par[i]]; i = par[i]
    return i
ends = []; deg = {}
for k, (x0, z0, x1, z1, wl, wr) in W:
    a = node(x0, z0); b = node(x1, z1); ends.append((a, b)); par[find(a)] = find(b); deg[a] = deg.get(a, 0) + 1; deg[b] = deg.get(b, 0) + 1
ln = {}
for (k, (x0, z0, x1, z1, wl, wr)), (a, b) in zip(W, ends): ln[find(a)] = ln.get(find(a), 0.0) + math.hypot(x1 - x0, z1 - z0)
tot = sum(ln.values())
print("NET parts=%d main=%.1f%% dead_ends=%d paths=%d crossings=%d length_m=%.0f" % (len(ln), 100.0 * max(ln.values()) / tot, sum(1 for v in deg.values() if v == 1), sum(1 for k, _ in W if k == "W"), sum(1 for k, _ in W if k == "WX"), tot))
RS = unary_union(roads) if roads else None
print("ON_ROAD", sum(1 for k, (x0, z0, x1, z1, wl, wr) in W if k == "W" and RS is not None and LineString([(x0, z0), (x1, z1)]).intersection(RS).length > 0.5))
