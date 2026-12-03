# ShopSim, шаг 5.68. Здания улицы 2 в Чунцине, этапы 1-3 регламента: сетка (bmesh), развёртка (общие острова модулей фасада),
# карты uv_layout / uv_mask / edge_guide (модуль 4.1).
#   blender -b --factory-startup --python tools/cq/hero_build.py -- <wfc|times|jinyu|ochre|wtc|guotai|cbest|book> <рабочая папка>
# (шаг 5.69: добавлены четыре здания улицы 3 - 邹容路)
# Контур - OpenStreetMap (tools/cq/hero_footprints.json: x - восток, z - юг, метры от центра контура). В Blender: X - восток,
# Y - север, Z - вверх, начало - центр контура на уровне мостовой.
import bpy, bmesh, sys, os, json, math
import numpy as np
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from cq_common import orient, edges, inset, scale_poly, centroid, triangulate, inside
from hero_defs import R, ISL, HEROES
a = sys.argv[sys.argv.index("--") + 1:]; NAME, OUT = a[0], a[1]
H = HEROES[NAME]; FP = json.load(open(os.path.join(HERE, "hero_footprints.json"), encoding="utf-8"))[NAME]
poly = orient(FP["poly"]); face2 = np.array(FP["to_street"], float); face2 /= np.linalg.norm(face2)
PRE = H["prefix"]; T, PD, TR, SG = PRE + "_Tower", PRE + "_Podium", PRE + "_Trim", PRE + "_Signs"
F = {T: [], PD: [], TR: [], SG: []}
UP, DN = (0.0, 1.0, 0.0), (0.0, -1.0, 0.0); QUV = [(0, 0), (1, 0), (1, 1), (0, 1)]
def uvmap(isl, luv):
    x, y, w, h = ISL[isl]
    return [((x + 2 + u * (w - 4)) / R, 1.0 - (y + 2 + (1.0 - v) * (h - 4)) / R) for u, v in luv]
def face(obj, isl, pts, luv, nrm): F[obj].append((pts, uvmap(isl, luv), nrm, isl))
def P(q, y): return (float(q[0]), float(y), float(q[1]))
def N3(n): return (float(n[0]), 0.0, float(n[1]))
def wall(obj, isl, l, r, y0, y1, n, uv=(0, 1, 0, 1)):
    """l, r - левый и правый конец, если смотреть снаружи."""
    l = np.asarray(l, float); r = np.asarray(r, float)
    if y1 - y0 < 1e-3 or np.linalg.norm(r - l) < 1e-3: return
    u0, u1, v0, v1 = uv
    face(obj, isl, [P(l, y0), P(r, y0), P(r, y1), P(l, y1)], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)], N3(n))
def E(p): return [(b, a, n, (a - b) / L, L) for (a, b, n, t, L) in edges(p)]          # (левый, правый, нормаль, вправо, длина)
def grid(obj, isl, p, y0, y1, mw, mh, alt=None, off=0.0):
    for ei, (l, r, n, lr, L) in enumerate(E(p)):
        nb = max(1, int(round(L / mw))); nr = max(1, int(round((y1 - y0) / mh))); rh = (y1 - y0) / nr
        if nb == 1 and L < 0.7 * mw:                                       # узкая грань: часть модуля, а не сжатый модуль
            for j in range(nr): wall(obj, isl, l + n * off, r + n * off, y0 + j * rh, y0 + (j + 1) * rh, n, uv=(0, L / mw, 0, 1))
            continue
        for i in range(nb):
            p0 = l + lr * (L * i / nb) + n * off; p1 = l + lr * (L * (i + 1) / nb) + n * off
            for j in range(nr):
                k = isl if not alt or ((i * 7 + j * 13 + ei * 3) % 5) < 3 else alt
                wall(obj, k, p0, p1, y0 + j * rh, y0 + (j + 1) * rh, n)
def fin(obj, isl, p, lr, n, w, d0, d1, y0, y1, cap=False):
    l = p - lr * (w / 2); r = p + lr * (w / 2)
    wall(obj, isl, l + n * d1, r + n * d1, y0, y1, n); wall(obj, isl, l + n * d0, l + n * d1, y0, y1, -lr); wall(obj, isl, r + n * d1, r + n * d0, y0, y1, lr)
    if cap: face(obj, isl, [P(l + n * d0, y1), P(l + n * d1, y1), P(r + n * d1, y1), P(r + n * d0, y1)], [(0, 0), (1, 0), (1, 0.1), (0, 0.1)], UP)
def fins(obj, isl, p, y0, y1, mw, w, d, every=1):
    for (l, r, n, lr, L) in E(p):
        nb = max(1, int(round(L / mw)))
        for i in range(0, nb + 1, every): fin(obj, isl, l + lr * (L * i / nb), lr, n, w, 0.0, d, y0, y1)
def band(obj, isl, l, r, n, lr, y0, y1, d0, d1, top=True, bottom=True, ext=None):
    e = d1 if ext is None else ext; l2 = l - lr * e; r2 = r + lr * e
    wall(obj, isl, l2 + n * d1, r2 + n * d1, y0, y1, n)
    if top: face(obj, isl, [P(l2 + n * d1, y1), P(r2 + n * d1, y1), P(r2 + n * d0, y1), P(l2 + n * d0, y1)], QUV, UP)
    if bottom: face(obj, isl, [P(l2 + n * d0, y0), P(r2 + n * d0, y0), P(r2 + n * d1, y0), P(l2 + n * d1, y0)], QUV, DN)
def ring_band(obj, isl, p, y0, y1, d0, d1):
    for (l, r, n, lr, L) in E(p): band(obj, isl, l, r, n, lr, y0, y1, d0, d1)
def roof(obj, isl, p, y):
    xs = [q[0] for q in p]; zs = [q[1] for q in p]; x0, x1, z0, z1 = min(xs), max(xs), min(zs), max(zs)
    for tri in triangulate(p):
        pts = [p[i] for i in tri]
        face(obj, isl, [P(q, y) for q in pts], [((q[0] - x0) / (x1 - x0), (q[1] - z0) / (z1 - z0)) for q in pts], UP)
def parapet(obj, isl, p, y, h=1.2, w=0.4):
    for (l, r, n, lr, L) in E(p):
        wall(obj, isl, l, r, y, y + h, n, uv=(0, 1, 0, 0.3)); wall(obj, isl, r - n * w - lr * w, l - n * w + lr * w, y, y + h, -n, uv=(0, 1, 0, 0.3))
        face(obj, isl, [P(l, y + h), P(r, y + h), P(r - n * w, y + h), P(l - n * w, y + h)], [(0, 0), (1, 0), (1, 0.1), (0, 0.1)], UP)
def box(obj, isl, c, sx, sz, y0, y1):
    q = orient([(c[0] - sx / 2, c[1] - sz / 2), (c[0] + sx / 2, c[1] - sz / 2), (c[0] + sx / 2, c[1] + sz / 2), (c[0] - sx / 2, c[1] + sz / 2)])
    for (l, r, n, lr, L) in E(q): wall(obj, isl, l, r, y0, y1, n)
    roof(obj, isl, q, y1)
def plate(isl, e, x0, w, y0, hh, d=0.35):
    """Вывеска или экран: короб на грани e, картинка спереди."""
    l, r, n, lr, L = e; p0 = l + lr * x0; p1 = l + lr * (x0 + w)
    wall(SG, isl, p0 + n * d, p1 + n * d, y0, y0 + hh, n)
    wall(TR, "trimH", p0, p0 + n * d, y0, y0 + hh, -lr, uv=(0, 0.05, 0, 1)); wall(TR, "trimH", p1 + n * d, p1, y0, y0 + hh, lr, uv=(0, 0.05, 0, 1))
    face(TR, "trimH", [P(p0 + n * d, y0 + hh), P(p1 + n * d, y0 + hh), P(p1, y0 + hh), P(p0, y0 + hh)], QUV, UP)
    face(TR, "trimH", [P(p0, y0), P(p1, y0), P(p1 + n * d, y0), P(p0 + n * d, y0)], QUV, DN)
def shops(p, y1=6.4, bay=7.0, rec=0.6):
    """Первый этаж: витрины в глубине между каменными столбами, перемычка, козырёк; на грани к улице - главный вход."""
    yg = y1 - 0.9
    for ei, (l, r, n, lr, L) in enumerate(E(p)):
        if L < 3.0: wall(PD, "stone", l, r, 0.0, y1, n); continue
        nb = max(1, int(round(L / bay))); bw = L / nb; main = float(np.dot(n, face2)) > 0.6 and L > 12.0
        for i in range(nb):
            isl = "entry" if (main and i == nb // 2) else ("shop1" if (i + ei) % 2 == 0 else "shop2")
            wall(PD, isl, l + lr * (i * bw) - n * rec, l + lr * ((i + 1) * bw) - n * rec, 0.0, yg, n)
        for i in range(nb + 1): fin(PD, "stone", l + lr * (i * bw), lr, n, 0.9, -rec, 0.05, 0.0, yg)
        band(TR, "trimH", l, r, n, lr, yg, y1, -rec, 0.0, top=False, bottom=True, ext=0.0)
        band(PD, "stone", l, r, n, lr, y1, y1 + 0.35, 0.0, 1.5)
# шаг 5.68: у WFC башня (контур 1314075403) стоит внутри торгового подиума (соседний контур 1423606094, огибает башню со стороны
# улицы) - подиум строится по объединённому контуру "pod", башня - по своему, без отступа
POD = orient(FP["pod"]) if "pod" in FP else poly
FE = sorted(E(POD), key=lambda e: -float(np.dot(e[2], face2)) + (0.0 if e[4] > 14 else 9.0))      # грани: сначала обращённые к улице
MAIN, SECOND = FE[0], FE[1]
def centred(e, w): return (e[4] - w) / 2.0
META = {}
if NAME == "wfc":
    # 340 м (OSM): цоколь в четыре яруса, стеклянный ствол с рёбрами, два технических этажа, ступенчатое венчание
    shops(POD); grid(PD, "podium", POD, 6.4, 31.6, 9.2, 8.4); ring_band(TR, "trimH", POD, 31.6, 32.8, 0.0, 0.5); roof(TR, "roof", POD, 32.8); parapet(TR, "stone", POD, 32.8, 1.0)
    tp = poly
    for ya, yb in ((32.8, 118.0), (122.8, 206.0), (210.8, 292.0)): grid(T, "tower", tp, ya, yb, 9.0, 16.0, alt="tower2")
    for ya in (118.0, 206.0): grid(T, "mech", tp, ya, ya + 4.8, 9.0, 4.8)
    fins(TR, "trimV", tp, 32.8, 292.0, 9.0, 0.55, 0.45)
    ring_band(TR, "trimH", tp, 292.0, 293.2, 0.0, 0.5); roof(TR, "roof", tp, 293.2)
    c1, c2, c3 = inset(tp, 3.5), inset(tp, 8.0), inset(tp, 12.5)
    grid(T, "tower", c1, 293.2, 311.2, 9.0, 18.0, alt="tower2"); roof(TR, "roof", c1, 311.2)
    grid(T, "tower", c2, 311.2, 327.2, 9.0, 16.0, alt="tower2"); roof(TR, "roof", c2, 327.2)
    grid(T, "tower", c3, 327.2, 340.0, 9.0, 12.8, alt="tower2"); roof(TR, "roof", c3, 340.0); parapet(TR, "stone", c3, 340.0, 1.0)
    plate("screen", MAIN, centred(MAIN, 17.8), 17.8, 9.5, 10.0, 0.5); plate("sign1", MAIN, centred(MAIN, 16.0), 16.0, 22.5, 4.0)
    plate("sign2", SECOND, centred(SECOND, 12.0), 12.0, 22.5, 3.0)
    META = dict(podium="6,4-31,6 м, контур OSM 1423606094 + 1314075403", tower="32,8-292 м по контуру OSM 1314075403", crown="три уступа 293-340 м", module_m=[9.0, 16.0])
elif NAME == "times":
    # 195 м (OSM): торговый подиум 31,6 м с белой решёткой по стеклу и большим экраном, тёмно-синяя башня (42 % контура - оценка)
    shops(poly); grid(PD, "podium", poly, 6.4, 31.6, 8.4, 8.4); parapet(TR, "stone", poly, 31.6, 1.2); roof(TR, "roof", poly, 31.6)
    tp = scale_poly(poly, 0.42)
    grid(T, "tower", tp, 31.6, 104.0, 9.0, 16.0, alt="tower2"); grid(T, "mech", tp, 104.0, 108.8, 9.0, 4.8); grid(T, "tower", tp, 108.8, 181.0, 9.0, 16.0, alt="tower2")
    fins(TR, "trimV", tp, 31.6, 181.0, 9.0, 0.4, 0.35)
    ring_band(TR, "trimH", tp, 181.0, 182.0, 0.0, 0.4); roof(TR, "roof", tp, 182.0)
    t2, t3 = scale_poly(tp, 0.82), scale_poly(tp, 0.55)
    grid(T, "tower", t2, 182.0, 190.0, 9.0, 16.0); roof(TR, "roof", t2, 190.0)
    grid(T, "tower", t3, 190.0, 195.0, 9.0, 16.0); roof(TR, "roof", t3, 195.0); parapet(TR, "stone", t3, 195.0, 1.0)
    plate("screen", MAIN, centred(MAIN, 24.0), 24.0, 11.0, 13.5, 0.6); plate("sign1", MAIN, centred(MAIN, 16.0), 16.0, 26.0, 4.0)
    plate("sign2", SECOND, centred(SECOND, 16.0), 16.0, 24.0, 4.0)
    META = dict(podium="6,4-31,6 м", tower="31,6-181 м, 42 % контура", crown="два уступа 182-195 м", module_m=[9.0, 16.0])
elif NAME == "jinyu":
    # 228 м (OSM): подиум 24 м, тёмная стеклянная башня (80 % контура - оценка) с синими светящимися вертикалями, венчание и шпиль
    shops(poly); grid(PD, "podium", poly, 6.4, 24.0, 8.8, 8.8); parapet(TR, "stone", poly, 24.0, 1.2); roof(TR, "roof", poly, 24.0)
    tp = scale_poly(poly, 0.8)
    grid(T, "tower", tp, 24.0, 114.0, 9.0, 16.0, alt="tower2"); grid(T, "mech", tp, 114.0, 118.8, 9.0, 4.8); grid(T, "tower", tp, 118.8, 212.0, 9.0, 16.0, alt="tower2")
    fins(TR, "trimV", tp, 24.0, 212.0, 9.0, 0.35, 0.3)
    ring_band(TR, "trimH", tp, 212.0, 213.0, 0.0, 0.4); roof(TR, "roof", tp, 213.0)
    t2 = scale_poly(tp, 0.7); grid(T, "tower", t2, 213.0, 228.0, 9.0, 15.0, alt="tower2"); roof(TR, "roof", t2, 228.0); parapet(TR, "stone", t2, 228.0, 1.0)
    c = centroid(tp); box(TR, "trimV", c, 1.4, 1.4, 228.0, 242.0); box(TR, "trimV", c, 0.5, 0.5, 242.0, 258.0)
    plate("screen", MAIN, centred(MAIN, 16.0), 16.0, 8.6, 9.0, 0.5); plate("sign1", MAIN, centred(MAIN, 12.0), 12.0, 19.2, 3.0)
    plate("sign2", SECOND, centred(SECOND, 12.0), 12.0, 19.2, 3.0)
    META = dict(podium="6,4-24 м", tower="24-212 м, 80 % контура", crown="уступ 213-228 м и шпиль до 258 м", module_m=[9.0, 16.0])
elif NAME == "wtc":
    # шаг 5.69. 283 м (OSM, контур башни 1430534886; у контура подиума 64902246 записано 262 м и 60 этажей): торговый подиум 36 м (оценка),
    # светло-голубая стеклянная башня с белыми вертикалями, два технических этажа, уступы и шпиль
    shops(POD); grid(PD, "podium", POD, 6.4, 36.0, 9.2, 7.4); ring_band(TR, "trimH", POD, 36.0, 37.2, 0.0, 0.5); roof(TR, "roof", POD, 37.2); parapet(TR, "stone", POD, 37.2, 1.0)
    tp = poly
    for ya, yb in ((37.2, 117.2), (122.0, 202.0), (206.8, 246.8)): grid(T, "tower", tp, ya, yb, 9.0, 16.0, alt="tower2")
    for ya in (117.2, 202.0): grid(T, "mech", tp, ya, ya + 4.8, 9.0, 4.8)
    fins(TR, "trimV", tp, 37.2, 246.8, 9.0, 0.6, 0.5)
    ring_band(TR, "trimH", tp, 246.8, 248.0, 0.0, 0.5); roof(TR, "roof", tp, 248.0)
    c1, c2 = inset(tp, 3.0), inset(tp, 7.0)
    grid(T, "tower", c1, 248.0, 262.0, 9.0, 14.0, alt="tower2"); roof(TR, "roof", c1, 262.0)
    grid(T, "mech", c2, 262.0, 267.0, 9.0, 5.0); roof(TR, "roof", c2, 267.0); parapet(TR, "stone", c2, 267.0, 0.8)
    c = centroid(tp); box(TR, "trimV", c, 1.6, 1.6, 267.0, 275.0); box(TR, "trimV", c, 0.6, 0.6, 275.0, 283.0)
    plate("screen", MAIN, centred(MAIN, 24.0), 24.0, 10.5, 13.5, 0.6); plate("sign1", MAIN, centred(MAIN, 18.0), 18.0, 26.5, 4.5)
    plate("sign2", SECOND, centred(SECOND, 12.0), 12.0, 26.5, 3.0)
    META = dict(podium="6,4-36 м, контур OSM 64902246", tower="37,2-246,8 м по контуру OSM 1430534886", crown="уступы 248-267 м и шпиль до 283 м", module_m=[9.0, 16.0])
elif NAME == "guotai":
    # шаг 5.69. Торговый центр; высоты в OSM нет - 31,6 м до парапета по оценке: два яруса тёмных панелей со стеклом, сверху пояс
    # золотистых вертикальных ламелей со щелями окон, на крыше - технические надстройки
    shops(poly); grid(PD, "podium", poly, 6.4, 22.4, 9.6, 8.0); ring_band(TR, "trimH", poly, 22.0, 22.6, 0.0, 0.4)
    grid(T, "tower", poly, 22.6, 30.6, 4.5, 8.0, alt="tower2")
    ring_band(TR, "trimH", poly, 30.6, 31.6, 0.0, 0.6); roof(TR, "roof", poly, 31.6); parapet(TR, "stone", poly, 31.6, 1.2)
    core = inset(poly, 14.0); xs = [q[0] for q in poly]; zs = [q[1] for q in poly]; got = []
    for i in range(1, 12):
        for j in range(1, 12):
            q = (min(xs) + (max(xs) - min(xs)) * i / 12.0, min(zs) + (max(zs) - min(zs)) * j / 12.0)
            if all(inside(poly, q[0] + dx, q[1] + dz) for dx in (-16.0, 0.0, 16.0) for dz in (-16.0, 0.0, 16.0)) and all(math.hypot(q[0] - g[0], q[1] - g[1]) > 44.0 for g in got): got.append(q)
    for k, q in enumerate(got[:5]): box(T, "mech", q, 16.0 if k % 2 == 0 else 11.0, 11.0 if k % 2 == 0 else 16.0, 31.6, 35.6)
    plate("screen", MAIN, centred(MAIN, 24.0), 24.0, 8.4, 13.5, 0.6); plate("sign1", MAIN, centred(MAIN, 18.0), 18.0, 24.4, 4.5)
    plate("sign2", SECOND, centred(SECOND, 16.0), 16.0, 16.0, 4.0)
    META = dict(podium="6,4-22,4 м", tower="пояс ламелей 22,6-30,6 м", crown="парапет 32,8 м, надстройки до 35,6 м", module_m=[4.5, 8.0], roof_boxes=len(got[:5]))
elif NAME == "cbest":
    # шаг 5.69. 28 м (OSM): каменный универмаг с большими окнами, экран на фасаде к памятнику, сверху стеклянный ярус с отступом (оценка по снимкам)
    shops(poly); grid(PD, "podium", poly, 6.4, 27.2, 8.4, 6.93); ring_band(TR, "trimH", poly, 27.2, 28.0, 0.0, 0.7); roof(TR, "roof", poly, 28.0); parapet(TR, "stone", poly, 28.0, 1.0)
    att = inset(poly, 4.0); grid(T, "tower", att, 28.0, 36.0, 4.5, 8.0, alt="tower2"); ring_band(TR, "trimH", att, 36.0, 36.6, 0.0, 0.5); roof(TR, "roof", att, 36.6)
    box(T, "mech", centroid(att), 9.0, 6.0, 36.6, 39.6)
    plate("screen", MAIN, centred(MAIN, 16.0), 16.0, 9.6, 9.0, 0.5); plate("sign1", MAIN, centred(MAIN, 10.0), 10.0, 20.4, 2.5)
    plate("sign2", SECOND, centred(SECOND, 12.0), 12.0, 19.6, 3.0)
    META = dict(podium="6,4-28 м (OSM)", tower="стеклянный ярус 28-36 м с отступом 4 м", crown="надстройка до 39,6 м", module_m=[4.5, 8.0])
elif NAME == "book":
    # шаг 5.69. В OSM у контура один этаж - это явно неверно (на снимках многоэтажное здание в синем стекле с золотистыми поясами): 46 м по оценке.
    # Настоящий фасад скруглён - здесь он идёт по прямому контуру OSM.
    shops(poly); grid(PD, "podium", poly, 6.4, 14.8, 8.4, 8.4); ring_band(TR, "trimH", poly, 14.8, 15.6, 0.0, 0.5)
    grid(T, "tower", poly, 15.6, 41.2, 7.2, 12.8, alt="tower2")
    ring_band(TR, "trimH", poly, 28.1, 28.7, 0.0, 0.35); fins(TR, "trimV", poly, 15.6, 41.2, 14.4, 0.4, 0.3)
    ring_band(TR, "trimH", poly, 41.2, 42.4, 0.0, 0.6); roof(TR, "roof", poly, 42.4)
    att = inset(poly, 2.5); grid(T, "mech", att, 42.4, 46.0, 9.0, 3.6); roof(TR, "roof", att, 46.0); parapet(TR, "stone", att, 46.0, 0.8)
    plate("screen", MAIN, centred(MAIN, 12.0), 12.0, 7.4, 6.75, 0.4); plate("sign1", MAIN, centred(MAIN, 12.0), 12.0, 16.4, 3.0)
    plate("sign2", SECOND, centred(SECOND, 16.0), 16.0, 16.4, 4.0)
    META = dict(podium="6,4-14,8 м", tower="15,6-41,2 м", crown="аттик 42,4-46 м", module_m=[7.2, 12.8])
elif NAME == "hyatt":
    # шаг 5.71. 137 м (OSM): каменный подиум с витринами до 23 м, над ним пластина гостиницы в тёмном стекле со светлыми вертикалями,
    # технический этаж и надстройка. Деление по высоте и облик - оценка (снимков самого здания в работе не было).
    shops(poly); grid(PD, "podium", poly, 6.4, 22.0, 8.0, 7.8); ring_band(TR, "trimH", poly, 22.0, 23.0, 0.0, 0.6); roof(TR, "roof", poly, 23.0); parapet(TR, "stone", poly, 23.0, 1.0)
    tp = inset(poly, 3.0); grid(T, "tower", tp, 23.0, 127.0, 8.4, 13.0, alt="tower2"); fins(TR, "trimV", tp, 23.0, 127.0, 8.4, 0.5, 0.4)
    grid(T, "mech", tp, 127.0, 131.8, 9.0, 4.8); ring_band(TR, "trimH", tp, 131.8, 133.0, 0.0, 0.5); roof(TR, "roof", tp, 133.0)
    c1 = inset(tp, 4.0); grid(T, "mech", c1, 133.0, 137.0, 9.0, 4.0); roof(TR, "roof", c1, 137.0)
    TFE = sorted(E(tp), key=lambda e: -float(np.dot(e[2], face2)))
    plate("sign1", MAIN, centred(MAIN, 20.0), 20.0, 15.6, 5.0); plate("sign2", TFE[0], centred(TFE[0], 18.0), 18.0, 127.4, 4.2)
    plate("screen", SECOND, centred(SECOND, 9.6), 9.6, 9.0, 5.4, 0.4)
    META = dict(podium="6,4-23 м", tower="23-127 м, отступ 3 м", crown="технический этаж и надстройка до 137 м (OSM)", module_m=[8.4, 13.0])
elif NAME == "south":
    # шаг 5.71. Высоты в OSM нет: 44 м по оценке. Каменный торговый дом по невыпуклому контуру OSM, экран на фасаде к улице,
    # сверху стеклянный ярус с отступом 6 м (контур "inner" из hero_fp.py).
    shops(poly); grid(PD, "podium", poly, 6.4, 34.4, 8.4, 7.0); ring_band(TR, "trimH", poly, 34.4, 35.4, 0.0, 0.7); roof(TR, "roof", poly, 35.4); parapet(TR, "stone", poly, 35.4, 1.0)
    att = orient(FP["inner"]); grid(T, "tower", att, 35.4, 43.4, 4.5, 8.0, alt="tower2"); ring_band(TR, "trimH", att, 43.4, 44.0, 0.0, 0.5); roof(TR, "roof", att, 44.0)
    plate("screen", MAIN, centred(MAIN, 16.0), 16.0, 9.6, 9.0, 0.5); plate("sign1", MAIN, centred(MAIN, 12.0), 12.0, 21.6, 3.0)
    plate("sign2", SECOND, centred(SECOND, 12.0), 12.0, 20.4, 3.0)
    META = dict(podium="6,4-35,4 м (оценка)", tower="стеклянный ярус 35,4-43,4 м с отступом 6 м", crown="пояс до 44 м", module_m=[4.5, 8.0])
elif "auto" in H:
    # шаг 5.72: общая сборка по записи auto из hero_defs.py - первый этаж с витринами, подиум, башня с отступом (или по доле площади
    # контура: у больших торговых кварталов башня занимает часть подиума со стороны улицы), технический этаж, уступы венчания.
    A = H["auto"]; py, pmw, pmh = A["pod"]; ty, tmw, tmh = A["tower"]
    if not A.get("nopod"):                              # nopod - башня стоит на подиуме соседнего контура: своего первого этажа и подиума нет
        shops(poly); grid(PD, "podium", poly, 6.4, py - 1.0, pmw, pmh); ring_band(TR, "trimH", poly, py - 1.0, py, 0.0, 0.6); roof(TR, "roof", poly, py); parapet(TR, "stone", poly, py, 1.0)
    if A.get("parts"):
        # шаг 5.74: несколько башен на общем подиуме (来福士: восемь башен-парусов и галерея 水晶连廊; 庆隆海客瀛洲: три жилые башни)
        from shapely.geometry import Polygon as SPoly
        podg = SPoly(poly); top_y = py; prow = np.array(A.get("prow", (0.0, -1.0)), float); prow /= np.linalg.norm(prow); kinds = {}
        def sail_ring(q, d, t):
            """Контур башни-паруса на доле высоты t: задняя грань стоит, передняя (к стрелке мыса) выгибается и сходит на нет."""
            c = np.array(centroid(q)); pr = np.array([-d[1], d[0]]); us = [float(np.dot(np.array(v) - c, d)) for v in q]; u0 = min(us)
            sc = 1.0 + 0.16 * math.sin(math.pi * 0.9 * t) - 0.5 * t ** 3; wd = 1.0 - 0.10 * t * t
            return [tuple(c + d * (u0 + (u - u0) * sc) + pr * (float(np.dot(np.array(v) - c, pr)) * wd)) for v, u in zip(q, us)]
        def loft(isl_of, r0, r1, y0, y1, nbs, row):
            for ei, (e0, e1) in enumerate(zip(E(r0), E(r1))):
                (l0, q0, n, lr, L), (l1, q1, n1, lr1, L1) = e0, e1; nb = nbs[ei]
                for i in range(nb):
                    f0, f1 = i / nb, (i + 1) / nb
                    face(T, isl_of(ei, i, row), [P(l0 + (q0 - l0) * f0, y0), P(l0 + (q0 - l0) * f1, y0), P(l1 + (q1 - l1) * f1, y1), P(l1 + (q1 - l1) * f0, y1)], QUV, N3(n))
        for part in FP["parts"]:
            q = orient(part["poly"]); h = float(part["h"]); kind = part["kind"]; kinds[kind] = kinds.get(kind, 0) + 1
            y0 = py if podg.contains(SPoly(q).buffer(-1.5)) else 0.0                # башня вне контура подиума стоит на земле
            if kind == "t":
                grid(T, "tower", q, y0, h - 4.8, tmw, tmh, alt="tower2")
                if A.get("fins"): fins(TR, "trimV", q, y0, h - 4.8, tmw, 0.5, 0.4, every=2)
                grid(T, "mech", q, h - 4.8, h, 9.0, 4.8); ring_band(TR, "trimH", q, h, h + 1.0, 0.0, 0.5); roof(TR, "roof", q, h + 1.0)
                c1 = inset(q, 3.5); grid(T, "mech", c1, h + 1.0, h + 5.0, 9.0, 4.0); roof(TR, "roof", c1, h + 5.0); top_y = max(top_y, h + 5.0)
            elif kind == "c":
                yb = float(part["tags"].get("min_height", 250.0)); ym = yb + (h - yb) * 0.55; nbs = [max(1, int(round(e[4] / (tmw * 2)))) for e in E(q)]; c1 = inset(q, 7.0)
                loft(lambda ei, i, row: "tower", q, q, yb, ym, nbs, 0); loft(lambda ei, i, row: "tower2", q, c1, ym, h, nbs, 1); roof(T, "tower2", c1, h)
                xs = [v[0] for v in q]; zs = [v[1] for v in q]
                for tri in triangulate(q):                                         # днище галереи видно с земли
                    pts = [q[i] for i in tri]; face(TR, "trimH", [P(v, yb) for v in pts], [((v[0] - min(xs)) / (max(xs) - min(xs)), 0.5) for v in pts], DN)
                top_y = max(top_y, h)
            else:
                rect = list(SPoly(q).minimum_rotated_rectangle.exterior.coords); e1 = np.array(rect[1]) - np.array(rect[0]); e2 = np.array(rect[2]) - np.array(rect[1])
                d = (e1 if np.linalg.norm(e1) < np.linalg.norm(e2) else e2); d = d / np.linalg.norm(d)
                if abs(np.linalg.norm(e1) - np.linalg.norm(e2)) < 4.0: d = prow.copy()              # квадратная башня: парус смотрит на стрелку мыса
                if float(np.dot(d, prow)) < 0: d = -d
                nr = max(2, int(round((h - y0) / tmh))); rings = [sail_ring(q, d, k / nr) for k in range(nr + 1)]; nbs = [max(1, int(round(e[4] / tmw))) for e in E(q)]
                front = [float(np.dot(e[2], d)) > 0.5 for e in E(q)]
                for k in range(nr):
                    loft(lambda ei, i, row: "tower2" if front[ei] else "tower", rings[k], rings[k + 1], y0 + (h - y0) * k / nr, y0 + (h - y0) * (k + 1) / nr, nbs, k)
                roof(TR, "roof", rings[-1], h); top_y = max(top_y, h)
        sw1 = min(20.0, MAIN[4] - 4.0); plate("sign1", MAIN, centred(MAIN, sw1), sw1, py - 1.0 - sw1 / 4.0 - 1.2, sw1 / 4.0)
        sw2 = min(12.0, SECOND[4] - 4.0); plate("sign2", SECOND, centred(SECOND, sw2), sw2, py - 1.0 - sw2 / 4.0 - 1.2, sw2 / 4.0)
        scw = min(12.8, MAIN[4] - sw1 - 6.0)
        if scw > 6.0: plate("screen", MAIN, 2.0, scw, 8.4, scw * 9.0 / 16.0, 0.4)
        META = dict(podium="6,4-%.1f м" % py, tower="башен на подиуме: %s" % ", ".join("%s x %d" % kv for kv in sorted(kinds.items())), crown="до %.1f м" % top_y, module_m=[tmw, tmh])
    else:
        if A.get("inner"): tp = orient(FP["inner"])
        elif A.get("area"):
            from shapely.geometry import Polygon as SPoly, box as sbox
            from shapely import affinity
            g0 = SPoly(poly).buffer(-A["inset"], join_style=2); g0 = max(getattr(g0, "geoms", [g0]), key=lambda q: q.area)
            ang = math.degrees(math.atan2(face2[1], face2[0])); gr = affinity.rotate(g0, -ang, origin=(0, 0)); bx0, bz0, bx1, bz1 = gr.bounds
            lo, hi = bx0, bx1                                                   # полоса со стороны улицы (после поворота улица - в сторону +x)
            for _ in range(30):
                mid = (lo + hi) / 2
                if gr.intersection(sbox(mid, bz0 - 1, bx1 + 1, bz1 + 1)).area > A["area"] * SPoly(poly).area: lo = mid
                else: hi = mid
            cut = gr.intersection(sbox(lo, bz0 - 1, bx1 + 1, bz1 + 1)); cut = max(getattr(cut, "geoms", [cut]), key=lambda q: q.area)
            cut = affinity.rotate(cut, ang, origin=(0, 0)).simplify(2.0)
            tp = orient([(float(x), float(z)) for x, z in list(cut.exterior.coords)[:-1]])
        else: tp = inset(poly, A["inset"]) if A["inset"] > 0 else poly
        mech = 0.6 if A.get("inner") else 4.8
        grid(T, "tower", tp, py, ty - mech, tmw, tmh, alt="tower2")
        if A.get("fins"): fins(TR, "trimV", tp, py, ty - mech, tmw, 0.5, 0.4)
        if A.get("inner"): ring_band(TR, "trimH", tp, ty - mech, ty, 0.0, 0.5); roof(TR, "roof", tp, ty); top_y = ty
        else:
            grid(T, "mech", tp, ty - mech, ty, 9.0, mech); ring_band(TR, "trimH", tp, ty, ty + 1.0, 0.0, 0.5); roof(TR, "roof", tp, ty + 1.0); top_y = ty + 1.0
            for (ins, cy) in A.get("crown", []):
                c1 = inset(tp, ins); grid(T, "mech", c1, top_y, cy, 9.0, max(3.0, cy - top_y)); roof(TR, "roof", c1, cy); top_y = cy
        TFE = sorted(E(tp), key=lambda e: -float(np.dot(e[2], face2)) + (0.0 if e[4] > 14 else 9.0))
        sw1 = min(20.0, MAIN[4] - 4.0)
        if A.get("nopod"): plate("sign1", TFE[0], centred(TFE[0], sw1 * 0.8), sw1 * 0.8, py + 2.0, sw1 * 0.2)
        else: plate("sign1", MAIN, centred(MAIN, sw1), sw1, py - 1.0 - sw1 / 4.0 - 1.2, sw1 / 4.0)
        if not A.get("inner"):
            sw2 = min(18.0, TFE[0][4] - 3.0); plate("sign2", TFE[0], centred(TFE[0], sw2), sw2, ty - mech - sw2 / 4.0 - 1.0, sw2 / 4.0)
        else:
            sw2 = min(12.0, SECOND[4] - 4.0); plate("sign2", SECOND, centred(SECOND, sw2), sw2, py - 1.0 - sw2 / 4.0 - 1.2, sw2 / 4.0)
        scw = min(12.8, SECOND[4] - 4.0) if not A.get("inner") else min(12.8, MAIN[4] - sw1 - 6.0)
        if scw > 6.0 and not A.get("nopod"):
            if not A.get("inner"): plate("screen", SECOND, centred(SECOND, scw), scw, 8.4, scw * 9.0 / 16.0, 0.4)
            else: plate("screen", MAIN, 2.0, scw, 8.4, scw * 9.0 / 16.0, 0.4)
        META = dict(podium="6,4-%.1f м" % py, tower="%.1f-%.1f м, %d точек контура" % (py, ty, len(tp)), crown="до %.1f м" % top_y, module_m=[tmw, tmh])
else:
    # 28 этажей (OSM), 108,4 м: два торговых этажа, охристая плитка с окнами, белые угловые лопатки, аттик, бак на крыше
    shops(poly); grid(PD, "podium", poly, 6.4, 14.8, 8.4, 8.4); ring_band(TR, "trimH", poly, 14.8, 15.6, 0.0, 0.4)
    grid(T, "tower", poly, 15.6, 100.4, 9.3, 14.13, alt="tower2")
    for (l, r, n, lr, L) in E(poly):
        fin(TR, "trimV", l + lr * 0.8, lr, n, 1.6, 0.0, 0.3, 15.6, 100.4); fin(TR, "trimV", r - lr * 0.8, lr, n, 1.6, 0.0, 0.3, 15.6, 100.4)
    ring_band(TR, "trimH", poly, 100.4, 101.6, 0.0, 0.6); roof(TR, "roof", poly, 101.6)
    att = inset(poly, 1.8); grid(T, "mech", att, 101.6, 108.4, 9.3, 6.8); roof(TR, "roof", att, 108.4); parapet(TR, "stone", att, 108.4, 1.0)
    box(PD, "stone", centroid(att), 5.0, 4.0, 108.4, 112.4)
    plate("screen", MAIN, centred(MAIN, 12.0), 12.0, 7.4, 6.75, 0.4); plate("sign1", SECOND, centred(SECOND, 8.0), 8.0, 7.6, 2.0)
    META = dict(podium="6,4-14,8 м", tower="15,6-100,4 м", crown="аттик 101,6-108,4 м", module_m=[9.3, 14.13])

# ------------------------------------------------------------------ сетки
bpy.ops.wm.read_factory_settings(use_empty=True)
objs = []; info = {"name": NAME, "title": H["title"], "way": H["way"], "atlas": R, "islands": ISL, "meta": META, "objects": {}}
for name, faces in F.items():
    if not faces: continue
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap"); used = {}
    for pts, uvs, nrm, isl in faces:
        vs = [bm.verts.new((p[0], -p[2], p[1])) for p in pts]
        try: f = bm.faces.new(vs)
        except ValueError: continue
        for lp, uv in zip(f.loops, uvs): lp[uvl].uv = uv
        f.normal_update()
        if f.normal.dot(Vector((nrm[0], -nrm[2], nrm[1]))) < 0: f.normal_flip()
        used[isl] = used.get(isl, 0) + 1
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); objs.append(ob)
    info["objects"][name] = {"faces": len(me.polygons), "tris": sum(len(p.vertices) - 2 for p in me.polygons), "islands": used}
os.makedirs(os.path.join(OUT, "guides"), exist_ok=True); os.makedirs(os.path.join(OUT, "export"), exist_ok=True)
info["street_dir"] = [float(face2[0]), float(face2[1])]
info["main_edge_len"] = float(MAIN[4])
json.dump(info, open(os.path.join(OUT, "guides", "islands.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
from skill_mod1 import export_uv_and_edge_guides
bpy.context.view_layer.update()
export_uv_and_edge_guides(objs, os.path.join(OUT, "guides"), res=R)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "export", NAME + "_base.blend"))
print("BUILD_OK", NAME, "tris", sum(v["tris"] for v in info["objects"].values()), {k: v["tris"] for k, v in info["objects"].items()})
