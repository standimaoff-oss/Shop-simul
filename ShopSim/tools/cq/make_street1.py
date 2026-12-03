# ShopSim, шаг 5.67. Чунцин, улица 1: пешеходный крест у памятника «Цзефанбэй» (邹容路 / 民权路 / 民族路).
#   python3 tools/cq/make_street1.py <osm3.json> <cq_monument.glb> <assets> [папка зданий-моделей улицы 2]
# Контуры зданий, высоты (где указаны) и оси улиц - OpenStreetMap (ODbL); начало координат - памятник (29.56010, 106.57336),
# x - восток, z - юг, метры. Каждое здание - отдельная модель assets/models/cq_b<номер контура OSM>.ssm с объёмным фасадом:
# утопленное стекло, рёбра-лопатки, пояса перекрытий, витрины с козырьком, вывески, экраны, парапет, надстройки на крыше.
# Высоты и вид зданий без данных в OSM подобраны по снимкам площади (см. LICENSES.md) и отмечены в таблице CFG как «оценка».
import sys, os, json, math, zlib
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cq_common import *
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import glbmini
OSM, GLB, ASSETS = sys.argv[1], sys.argv[2], sys.argv[3]
HERO_DIR = sys.argv[4] if len(sys.argv) > 4 else os.path.expanduser("~/.cache/cqh")      # шаг 5.68: папка с моделями зданий улицы 2 (hero_build / hero_tex / hero_finish)
HERE = os.path.dirname(os.path.abspath(__file__))
MODELS = os.path.join(ASSETS, "models")
LAT0, LON0 = 29.56010, 106.57336
RADIUS = 240.0
# ---------------------------------------------------------------- шаг 5.68, улица 2: пешеходная 民族路 от памятника на северо-восток до 临江支路 (313 м)
ST2 = [(18.0, -24.0), (202.0, -277.0), (211.0, -317.0)]                   # ось улицы (OSM, контур 59146772) и короткий выход к перекрёстку
ST2_SIDE = 62.0                                                          # здания по обе стороны на такую глубину
def dseg(p, a, b):
    t = max(0.0, min(1.0, ((p[0] - a[0]) * (b[0] - a[0]) + (p[1] - a[1]) * (b[1] - a[1])) / ((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2)))
    return math.hypot(p[0] - a[0] - t * (b[0] - a[0]), p[1] - a[1] - t * (b[1] - a[1]))
def st2_dist(p): return min(dseg(p, ST2[i], ST2[i + 1]) for i in range(len(ST2) - 1))
# ---------------------------------------------------------------- шаг 5.69, улица 3: 邹容路 от памятника на запад до 中华路 (пешеходная часть 165 м + проезд 67 м)
ST3 = [(-27.0, -13.0), (-173.0, -91.0), (-231.0, -122.0)]                 # ось (OSM, контуры 59146715 и 59146778)
ST3_SIDE = 50.0
def st3_dist(p): return min(dseg(p, ST3[i], ST3[i + 1]) for i in range(len(ST3) - 1))
# здания-модели (Blender, регламент UV / PBR): контур OSM -> имя; сетка и текстуры лежат в HERO_DIR/<имя>
HERO = {1314075403: "wfc", 412612144: "times", 439938678: "jinyu", 846586995: "ochre",
        1430534886: "wtc", 809713447: "guotai", 412612153: "cbest", 704026255: "book"}       # шаг 5.69: улица 3
HERO_FP = json.load(open(os.path.join(HERE, "hero_footprints.json"), encoding="utf-8"))
HERO_POD = {fp["pod_way"]: k for k, fp in HERO_FP.items() if "pod_way" in fp}
HERO_TITLE = {"wfc": "重庆环球金融中心 (WFC)", "times": "重庆时代广场 (Times Square)", "jinyu": "金渝大厦", "ochre": "жилая башня в охристой плитке (28 этажей)"}
HERO_TITLE.update({"wtc": "重庆世界贸易中心 (WTC)", "guotai": "重庆国泰广场", "cbest": "重庆百货 (重百大楼)", "book": "重庆书城"})
from hero_defs import HEROES
def hero_h(hn, tg):
    """Высота здания-модели и её источник для списка зданий."""
    if HEROES[hn].get("est"): return HEROES[hn]["h"], "оценка"
    return (float(str(tg.get("height", 0)).replace("m", "") or 0) or (float(tg.get("building:levels", 0)) * 3.8 + 2.0)), "OSM"
SF_EMISSIVE, SF_NIGHTWIN = 8, 64
def hero_ssm(name):
    """glb из Blender -> assets/models/cq_h_<имя>.ssm + атлас .jpg + маска ночных окон _m.png. Оси glTF совпадают с игрой: x - восток, y - вверх, z - юг."""
    from PIL import Image
    w = os.path.join(HERO_DIR, name); tex = f"cq_h_{name}.jpg"
    Image.open(f"{w}/textures/base_color.png").convert("RGB").save(os.path.join(MODELS, tex), quality=84, optimize=True)
    Image.open(f"{w}/textures/night_mask.png").convert("RGB").resize((512, 512), Image.NEAREST).save(os.path.join(MODELS, f"cq_h_{name}_m.png"), optimize=True)
    mats = {"wall": (tex, SF_NIGHTWIN), "trim": (tex, 0), "sign": (tex, SF_EMISSIVE)}
    hm = Mesh()
    for (nm, P, N, U, I, mi) in glbmini.load(f"{w}/export/cq_h_{name}.glb")[1]:
        kind = "sign" if nm.endswith("_Signs") else ("trim" if nm.endswith("_Trim") else "wall")
        dd = hm._part(kind); b = len(dd["P"]); dd["P"].extend(P); dd["N"].extend(N); dd["U"].extend([tuple(u) for u in U]); dd["I"].extend((I + b).tolist())
    return write_ssm(os.path.join(MODELS, f"cq_h_{name}.ssm"), hm, mats)[0]
def xy(lat, lon): return ((lon - LON0) * math.cos(math.radians(LAT0)) * 111320.0, -(lat - LAT0) * 110540.0)

# материал -> (текстура, флаги .ssm); 8 = светится (без освещения)
PALN = ["white", "dark", "gold", "grey", "red", "steel", "black", "stone", "cream", "green", "soil", "brown", "glow", "neon", "amber", "roof"]
MATS = {"glass_a": ("cq_glass_a.jpg", 0), "glass_b": ("cq_glass_b.jpg", 0), "glass_c": ("cq_glass_c.jpg", 0), "glass_d": ("cq_glass_d.jpg", 0), "lattice": ("cq_lattice.jpg", 0),
        "clad": ("cq_clad.jpg", 0), "panel": ("cq_panel.jpg", 0), "shop": ("cq_shop.jpg", 0), "signs": ("cq_signs.jpg", 8), "ads": ("cq_ads.jpg", 8),
        "pal": ("cq_pal.png", 0), "pal_e": ("cq_pal.png", 8), "pave": ("cq_pave.jpg", 0), "pave2": ("cq_pave2.jpg", 0), "road": ("cq_road.jpg", 0), "flower": ("cq_flower.jpg", 0),
        "mon": ("cq_monument.jpg", 0)}
def pal_uv(name):
    k = PALN.index(name); u, v = (k % 4 + 0.5) / 4.0, (k // 4 + 0.5) / 4.0
    return [(u - 0.06, v - 0.06), (u + 0.06, v - 0.06), (u + 0.06, v + 0.06), (u - 0.06, v + 0.06)]
def P3(q, y): return (q[0], y, q[1])
def N3(n): return np.array([n[0], 0.0, n[1]])
EMIS = ("glow", "neon", "amber")

class B(Mesh):
    """Сетка здания: стены, брусья вдоль ребра, рёбра-лопатки, крыши."""
    def colour(self, col, pts, out):
        self.poly("pal_e" if col in EMIS else "pal", pts, pal_uv(col)[:len(pts)] if len(pts) <= 4 else [pal_uv(col)[0]] * len(pts), out)
    def wall(self, mat, a, b, y0, y1, n, off=0.0, uv=None, tile=(6.0, 6.4)):
        a = np.asarray(a, float) + n * off; b = np.asarray(b, float) + n * off; L = float(np.linalg.norm(b - a))
        if L < 1e-4 or y1 - y0 < 1e-4: return
        pts = [P3(a, y0), P3(b, y0), P3(b, y1), P3(a, y1)]
        if mat in PALN: self.colour(mat, pts, N3(n)); return
        if uv is None: u0, u1, v0, v1 = 0.0, L / tile[0], 0.0, (y1 - y0) / tile[1]
        else: u0, u1, v0, v1 = uv
        self.poly(mat, pts, [(u1, v1), (u0, v1), (u0, v0), (u1, v0)], N3(n))        # снаружи ребро a->b идёт справа налево: иначе надписи зеркальны
    def ebox(self, mat, a, b, y0, y1, d0, d1, n, top=True, bottom=True, ends=False):
        """Брус вдоль ребра a-b между глубинами d0 (внутри) и d1 (снаружи)."""
        a = np.asarray(a, float); b = np.asarray(b, float)
        self.wall(mat, a, b, y0, y1, n, d1)
        up = np.array([0.0, 1.0, 0.0]); a0, a1, b0, b1 = a + n * d0, a + n * d1, b + n * d0, b + n * d1
        if top: self.flat(mat, [P3(a0, y1), P3(a1, y1), P3(b1, y1), P3(b0, y1)], up)
        if bottom: self.flat(mat, [P3(a0, y0), P3(a1, y0), P3(b1, y0), P3(b0, y0)], -up)
        if ends:
            t = (b - a) / max(np.linalg.norm(b - a), 1e-9); t3 = N3(t)
            self.flat(mat, [P3(a0, y0), P3(a1, y0), P3(a1, y1), P3(a0, y1)], -t3); self.flat(mat, [P3(b0, y0), P3(b1, y0), P3(b1, y1), P3(b0, y1)], t3)
    def flat(self, mat, pts, out, tile=6.0):
        if mat in PALN: self.colour(mat, pts, out); return
        nrm = np.abs(np.asarray(out, float))
        if nrm[1] > 0.7: uv = [(p[0] / tile, p[2] / tile) for p in pts]
        else: uv = [((p[0] + p[2]) / tile, -p[1] / tile) for p in pts]
        self.poly(mat, pts, uv, out)
    def fin(self, mat, p, t, n, w, y0, y1, d0, d1, top=False):
        a = np.asarray(p, float) - t * (w / 2); b = np.asarray(p, float) + t * (w / 2)
        self.ebox(mat, a, b, y0, y1, d0, d1, n, top=top, bottom=False, ends=True)
    def box(self, mat, c, t, n, sx, sz, y0, y1):
        """Отдельный брус: середина c, вдоль t - sx, вдоль n - sz."""
        t = np.asarray(t, float); n = np.asarray(n, float); c = np.asarray(c, float)
        self.ebox(mat, c - t * (sx / 2), c + t * (sx / 2), y0, y1, -sz / 2, sz / 2, n, ends=True)
        self.wall(mat, c + t * (sx / 2), c - t * (sx / 2), y0, y1, -n, sz / 2)
    def roof(self, mat, poly, y, tile=6.0):
        for (i, j, k) in triangulate(poly):
            self.flat(mat, [P3(poly[i], y), P3(poly[j], y), P3(poly[k], y)], np.array([0.0, 1.0, 0.0]), tile)
    def corner_posts(self, mat, poly, y0, y1, s=0.7):
        for (a, b, n, t, L) in edges(poly):
            c = a - n * (s * 0.2) + t * (s * 0.2)
            for (ax, an) in ((t, n), (n, -t), (-t, -n), (-n, t)):
                self.wall(mat, c - ax * (s / 2), c + ax * (s / 2), y0, y1, an, s / 2)

# ---------------------------------------------------------------- виды фасадов (кольцо стен вокруг контура от y0 до y1)
def ring_curtain(m, poly, y0, y1, glass="glass_a", frame="steel", bay=1.6, fh=4.0, fin_d=0.32, fin_every=1, fin_w=0.20, sp_h=0.9, sp_d=0.06, rec=0.25, sp_every=1, neon=None):
    """Навесной стеклянный фасад: стекло утоплено на rec, наружу выступают вертикальные рёбра и пояса перекрытий."""
    H = y1 - y0; nf = max(1, int(round(H / fh))); fhh = H / nf
    for (a, b, n, t, L) in edges(poly):
        if L < 1.2: m.wall(frame, a, b, y0, y1, n); continue
        nb = max(1, int(round(L / bay)))
        m.wall(glass, a, b, y0, y1, n, -rec, uv=(0.0, nb / 4.0, 0.0, nf / 4.0))
        for i in range(0, nb + 1, fin_every):
            m.fin(frame, a + t * (L * i / nb), t, n, fin_w, y0, y1, -rec, fin_d)
        if neon:                                                          # светящиеся вертикали (синие линии на тёмной башне со снимков)
            for i in range(fin_every * 2, nb, fin_every * 4): m.wall(neon, a + t * (L * i / nb - 0.12), a + t * (L * i / nb + 0.12), y0, y1, n, fin_d + 0.02)
        for j in range(0, nf + 1, sp_every):
            ya = max(y0, y0 + j * fhh - sp_h / 2); yb = min(y1, y0 + j * fhh + sp_h / 2)
            if yb - ya > 0.05: m.ebox(frame, a, b, ya, yb, -rec, sp_d, n, top=j < nf, bottom=j > 0)
    m.corner_posts(frame, poly, y0, y1, 0.8)
def ring_punched(m, poly, y0, y1, wall="clad", glass="glass_b", bay=3.4, fh=3.3, win_w=2.1, win_h=1.9, rec=0.32, sill=0.85, pier=None, band="white"):
    """Стена с утопленными окнами: откосы, подоконная полка, вертикальные лопатки между пролётами."""
    H = y1 - y0; nf = max(1, int(round(H / fh))); fhh = H / nf; wh = min(win_h, fhh - sill - 0.35)
    for (a, b, n, t, L) in edges(poly):
        nb = int(L / bay)
        if nb < 1: m.wall(wall, a, b, y0, y1, n); continue
        bw = L / nb; ww = min(win_w, bw - 0.8); n3 = N3(n); t3 = N3(t); up = np.array([0.0, 1.0, 0.0])
        for j in range(nf):
            yb = y0 + j * fhh; ys = yb + sill; yt = ys + wh
            m.wall(wall, a, b, yb, ys, n); m.wall(wall, a, b, yt, yb + fhh, n)
            for i in range(nb + 1):                                       # простенки
                x0 = max(0.0, i * bw - (bw - ww) / 2); x1 = min(L, i * bw + (bw - ww) / 2)
                m.wall(wall, a + t * x0, a + t * x1, ys, yt, n)
            for i in range(nb):
                x0 = i * bw + (bw - ww) / 2; x1 = x0 + ww; p0 = a + t * x0; p1 = a + t * x1; q0 = p0 - n * rec; q1 = p1 - n * rec
                cu, cv = ((i * 7 + j * 3) % 4) / 4.0, ((i + j * 5) % 4) / 4.0
                m.poly(glass, [P3(q0, ys), P3(q1, ys), P3(q1, yt), P3(q0, yt)], [(cu, cv + 0.25), (cu + 0.25, cv + 0.25), (cu + 0.25, cv), (cu, cv)], n3)
                m.colour("cream", [P3(p0, ys), P3(q0, ys), P3(q0, yt), P3(p0, yt)], t3); m.colour("cream", [P3(q1, ys), P3(p1, ys), P3(p1, yt), P3(q1, yt)], -t3)
                m.colour("grey", [P3(p0, ys), P3(p1, ys), P3(q1, ys), P3(q0, ys)], up); m.colour("cream", [P3(q0, yt), P3(q1, yt), P3(p1, yt), P3(p0, yt)], -up)
                m.ebox(band, p0 - t * 0.1, p1 + t * 0.1, ys - 0.12, ys, 0.0, 0.14, n, ends=True)        # подоконная полка
        if pier:
            for i in range(nb + 1): m.fin(pier, a + t * (i * bw), t, n, 0.45, y0, y1, 0.0, 0.22)
    m.corner_posts(wall if not pier else pier, poly, y0, y1, 0.5)
def ring_clad(m, poly, y0, y1, wall="clad", frame="white", bay=4.2, fin_d=0.30, strip="glass_c", strips=True, fh=4.6):
    """Глухая облицовка торгового центра: лопатки, горизонтальные тяги, вертикальные стеклянные вставки в нишах."""
    H = y1 - y0; nf = max(1, int(round(H / fh))); fhh = H / nf
    for (a, b, n, t, L) in edges(poly):
        nb = max(1, int(round(L / bay)))
        if L < 3.0: m.wall(wall, a, b, y0, y1, n); continue
        bw = L / nb
        for i in range(nb):
            p0 = a + t * (i * bw); p1 = a + t * ((i + 1) * bw)
            if strips and i % 3 == 1 and bw > 2.5:                        # ниша со стеклом: откосы и стекло в глубине 0,35 м
                g0 = p0 + t * 0.5; g1 = p1 - t * 0.5
                m.wall(wall, p0, g0, y0, y1, n); m.wall(wall, g1, p1, y0, y1, n)
                m.wall(strip, g0, g1, y0, y1, n, -0.35, uv=(0.0, 0.5, 0.0, nf / 4.0))
                m.flat("grey", [P3(g0, y0), P3(g0 - n * 0.35, y0), P3(g0 - n * 0.35, y1), P3(g0, y1)], N3(t)); m.flat("grey", [P3(g1 - n * 0.35, y0), P3(g1, y0), P3(g1, y1), P3(g1 - n * 0.35, y1)], -N3(t))
            else: m.wall(wall, p0, p1, y0, y1, n)
        for i in range(nb + 1): m.fin(frame, a + t * (i * bw), t, n, 0.35, y0, y1, 0.0, fin_d)
        for j in range(1, nf): m.ebox(frame, a, b, y0 + j * fhh - 0.14, y0 + j * fhh + 0.14, 0.0, 0.12, n)
    m.corner_posts(frame, poly, y0, y1, 0.6)
def ring_shop(m, poly, y0, y1, frame="dark", bay=7.0, rec=0.8, canopy=1.7, seed=0, sign_main=None, face=None):
    """Первый этаж: витрины в глубине между столбами, вывески над каждой, сплошной козырёк."""
    hs = 1.15; yg = y1 - hs                                               # верх витрин
    for ei, (a, b, n, t, L) in enumerate(edges(poly)):
        if L < 3.0: m.wall("clad", a, b, y0, y1, n); continue
        nb = max(1, int(round(L / bay))); bw = L / nb
        m.wall("shop", a, b, y0, yg, n, -rec, uv=(0.0, nb / 4.0 * 1.0, 0.0, 1.0))
        m.flat("stone", [P3(a, y0 + 0.02), P3(b, y0 + 0.02), P3(b - n * rec, y0 + 0.02), P3(a - n * rec, y0 + 0.02)], np.array([0.0, 1.0, 0.0]))     # порог
        for i in range(nb + 1): m.fin(frame, a + t * (i * bw), t, n, 0.8, y0, yg, -rec, 0.06)
        m.ebox(frame, a, b, yg, y1, -rec, 0.0, n, top=False)
        for i in range(nb):                                               # вывески: короб выступает на 0,22 м
            k = 8 + (seed + ei * 5 + i * 3) % 8
            if sign_main is not None and face is not None and float(np.dot(n, face)) > 0.5 and i == nb // 2: k = sign_main
            p0 = a + t * (i * bw + 0.5); p1 = a + t * ((i + 1) * bw - 0.5)
            m.ebox("black", p0, p1, yg + 0.1, y1 - 0.1, 0.0, 0.22, n, ends=True)
            u0, v0 = (k % 2) * 0.5, (k // 2) / 8.0
            m.wall("signs", p0 + t * 0.06, p1 - t * 0.06, yg + 0.16, y1 - 0.16, n, 0.24, uv=(u0, u0 + 0.5, v0, v0 + 0.125))
        m.ebox("white", a, b, y1, y1 + 0.28, -0.1, canopy, n)             # козырёк
def screen(m, a, t, n, x0, x1, y0, y1, cell, d=0.45):
    """Рекламный экран: короб с рамой, картинка светится."""
    p0 = a + t * x0; p1 = a + t * x1
    m.ebox("black", p0, p1, y0, y1, 0.0, d, n, ends=True)
    u0, v0 = (cell % 2) * 0.5, (cell // 2) * 0.5
    m.wall("ads", p0 + t * 0.25, p1 - t * 0.25, y0 + 0.25, y1 - 0.25, n, d + 0.03, uv=(u0 + 0.004, u0 + 0.496, v0 + 0.004, v0 + 0.496))
def parapet(m, poly, y, h=1.2, mat="white", w=0.35):
    inner = inset(poly, w); E = edges(poly); EI = edges(inner)
    for (a, b, n, t, L) in E: m.wall(mat, a, b, y, y + h, n, 0.02)
    for i in range(len(poly)):
        a, b = poly[i], poly[(i + 1) % len(poly)]; ia, ib = inner[i], inner[(i + 1) % len(inner)]
        m.flat(mat, [P3(a, y + h), P3(b, y + h), P3(ib, y + h), P3(ia, y + h)], np.array([0.0, 1.0, 0.0]))
    for (a, b, n, t, L) in EI: m.wall(mat, a, b, y, y + h, -n)
def roof_gear(m, poly, y, seed, count=5):
    """Надстройки: лифтовые будки, венткороба, баки."""
    rs = np.random.default_rng(seed); c = centroid(poly); xs = [p[0] for p in poly]; zs = [p[1] for p in poly]; made = 0; tries = 0
    while made < count and tries < 200:
        tries += 1; x = rs.uniform(min(xs), max(xs)); z = rs.uniform(min(zs), max(zs)); sx = rs.uniform(2.5, 7.0); sz = rs.uniform(2.5, 6.0); h = rs.uniform(1.6, 4.2)
        if not all(inside(poly, x + dx * (sx / 2 + 1.5), z + dz * (sz / 2 + 1.5)) for dx in (-1, 1) for dz in (-1, 1)): continue
        m.box(["grey", "steel", "white", "cream"][made % 4], (x, z), np.array([1.0, 0.0]), np.array([0.0, 1.0]), sx, sz, y, y + h); made += 1

# ---------------------------------------------------------------- здания. h - высота из OSM, если не указано «оценка»
# kind: mall - торговый центр; tower - башня на подиуме; hotel - гостиница с окнами; pav - павильон
CFG = {
    412612153: dict(name="重庆百货 (универмаг «Чунцин»)", kind="mall", h=28.0, wall="clad", sign=0, screens=[1, 3], canopy_gold=False),                 # h из OSM
    412612144: dict(name="重庆时代广场 (Times Square)", kind="tower", h=195.0, pod=31.0, pod_wall="lattice", glass="glass_a", frame="steel", ts=0.42, sign=1, screens=[0], crown="step"),   # h из OSM; подиум и башня - оценка
    439938678: dict(name="金渝大厦", kind="tower", h=228.0, pod=24.0, pod_wall="glass_b", glass="glass_b", frame="dark", ts=0.80, neon="neon", sign=4, screens=[2], crown="spire"),   # h из OSM
    412612146: dict(name="扬子岛酒店 (гостиница «Янцзы Айленд»)", kind="hotel", h=92.0, pod=14.0, sign=3),                                               # высота - оценка
    412612145: dict(name="торговый дом на восточной стороне площади", kind="mall", h=38.0, wall="panel", sign=5, screens=[0, 1]),                       # высота - оценка
    923829979: dict(name="торговый центр на южной стороне площади", kind="mall", h=36.0, wall="clad", sign=7, screens=[1, 2], canopy_gold=True),        # высота - оценка; золотой козырёк - по снимку
    704026255: dict(name="одноэтажный торговый ряд", kind="pav", h=7.0),                                                                                # 1 этаж из OSM
}
def auto_cfg(wid, tags, area, dist):
    h = None
    try: h = float(str(tags.get("height", "")).replace("m", "").strip())
    except ValueError: h = None
    lv = tags.get("building:levels")
    if h is None and lv:
        try: h = float(lv) * 3.8 + 2.0
        except ValueError: h = None
    k = zlib.crc32(str(wid).encode())
    est = h is None
    if h is None: h = 34.0 if area > 3500 else (26.0 + (k % 5) * 3.0)
    name = tags.get("name", "без названия")
    if h > 60:
        ts = 1.0 if area < 2400 else max(0.38, min(0.9, math.sqrt(2000.0 / area)))
        return dict(name=name, kind="tower", h=h, pod=min(28.0, 16.0 + (k % 4) * 4.0), pod_wall=["glass_c", "clad", "panel", "glass_a"][k % 4], glass=["glass_a", "glass_b", "glass_c", "glass_d"][(k >> 3) % 4],
                    frame=["steel", "dark", "white", "steel"][(k >> 3) % 4], ts=ts, crown=["step", "spire", "flat"][(k >> 5) % 3], est=est, far=dist > 150)
    if h < 9: return dict(name=name, kind="pav", h=max(h, 5.0), est=est)
    return dict(name=name, kind="mall", h=h, wall=["clad", "panel"][k % 2], screens=[], est=est, far=dist > 150)

def build(wid, poly, cfg, to_origin):
    """poly - контур в координатах здания (центр в нуле); to_origin - направление на памятник."""
    m = B(); kind = cfg["kind"]; h = cfg["h"]; seed = wid % 1000; far = cfg.get("far", False)
    face = np.array(to_origin) / max(np.linalg.norm(to_origin), 1e-6)
    E = edges(poly)
    def put_screens(y0, y1, cells):
        fac = sorted([e for e in E if float(np.dot(e[2], face)) > 0.35 and e[4] > 12.0], key=lambda e: -e[4])
        for e, cell in zip(fac, cells):
            a, b, n, t, L = e; w = min(L * 0.62, (y1 - y0) * 1.3); x0 = (L - w) / 2
            screen(m, a, t, n, x0, x0 + w, y0, y1, cell)
    def main_sign(y, k):
        fac = sorted([e for e in E if float(np.dot(e[2], face)) > 0.35 and e[4] > 10.0], key=lambda e: -e[4])
        if not fac or k is None: return
        a, b, n, t, L = fac[-1] if len(fac) > 1 else fac[0]; w = min(L * 0.7, 16.0); hh = w / 4.0; x0 = (L - w) / 2
        m.ebox("black", a + t * x0, a + t * (x0 + w), y, y + hh, 0.0, 0.3, n, ends=True)
        u0, v0 = (k % 2) * 0.5, (k // 2) / 8.0
        m.wall("signs", a + t * (x0 + 0.1), a + t * (x0 + w - 0.1), y + 0.1, y + hh - 0.1, n, 0.33, uv=(u0, u0 + 0.5, v0, v0 + 0.125))
    if kind == "pav":
        ring_shop(m, poly, 0.0, 4.6, seed=seed); m.roof("roof", poly, h - 1.0)
        for (a, b, n, t, L) in E: m.wall("panel", a, b, 4.88, h, n)
        parapet(m, poly, h - 1.0, 1.0, "grey"); roof_gear(m, inset(poly, 2.0), h - 1.0, seed, 3)
        return m
    if kind == "mall":
        ring_shop(m, poly, 0.0, 5.6, seed=seed, sign_main=cfg.get("sign"), face=face)
        ring_clad(m, poly, 5.88, h, wall=cfg.get("wall", "clad"), strips=not far, bay=4.2 if not far else 8.0)
        put_screens(9.0, min(h - 3.0, 27.0), cfg.get("screens", [])); main_sign(h - 6.5 if h > 30 else h - 5.0, cfg.get("sign"))
        m.roof("roof", poly, h); parapet(m, poly, h, 1.3, "white"); roof_gear(m, inset(poly, 3.0), h, seed, 6 if not far else 3)
        if cfg.get("canopy_gold"):                                        # выступающий подсвеченный карниз (жёлтая кромка крыши со снимка)
            for (a, b, n, t, L) in E:
                if float(np.dot(n, face)) > -0.2: m.ebox("gold", a, b, h + 1.3, h + 1.9, -0.5, 3.2, n); m.wall("amber", a, b, h + 1.36, h + 1.84, n, 3.22)
        return m
    pod = cfg.get("pod", 0.0); ts = cfg.get("ts", 1.0)
    tp = poly if ts >= 0.999 else scale_poly(poly, ts, cfg.get("tc"))
    if kind == "hotel":
        ring_shop(m, poly, 0.0, 5.6, seed=seed, sign_main=cfg.get("sign"), face=face)
        ring_clad(m, poly, 5.88, pod, wall="clad", bay=4.0); m.roof("roof", poly, pod); parapet(m, poly, pod, 1.1, "white")
        tp = inset(poly, 2.2)
        ring_punched(m, tp, pod, h - 6.0, wall="clad", glass="glass_b", pier="white")
        ring_curtain(m, tp, h - 6.0, h, glass="glass_b", frame="white", bay=2.4, fh=6.0, fin_d=0.5)
        m.roof("roof", tp, h); parapet(m, tp, h, 1.2, "white"); roof_gear(m, inset(tp, 2.5), h, seed, 3); main_sign(h - 5.2, cfg.get("sign"))
        return m
    # tower
    g = cfg.get("glass", "glass_a"); fr = cfg.get("frame", "steel")
    if pod > 0:
        ring_shop(m, poly, 0.0, 5.6, seed=seed, sign_main=cfg.get("sign"), face=face)
        pw = cfg.get("pod_wall", "clad")
        if pw in ("clad", "panel"): ring_clad(m, poly, 5.88, pod, wall=pw, bay=4.2 if not far else 8.0, strips=not far)
        else: ring_curtain(m, poly, 5.88, pod, glass=pw, frame="white", bay=3.2 if not far else 6.4, fh=5.0, fin_d=0.4, fin_w=0.3)
        put_screens(9.0, pod - 2.0, cfg.get("screens", [])); main_sign(pod - 5.5, cfg.get("sign"))
        if ts < 0.999: m.roof("roof", poly, pod); parapet(m, poly, pod, 1.2, "white"); roof_gear(m, inset(poly, 3.0), pod, seed, 4)
    crown = cfg.get("crown", "flat"); top = h if crown == "flat" else h * 0.93
    bay = 1.6 if not far else 3.2
    mech = [pod + (top - pod) * f for f in (0.36, 0.70)] if top - pod > 90 else []                 # технические этажи - глухие пояса
    y = pod
    for ym in mech + [top]:
        ring_curtain(m, tp, y, ym - (4.5 if ym != top else 0.0), glass=g, frame=fr, bay=bay, fin_every=1 if not far else 1, neon=cfg.get("neon"), sp_every=1 if not far else 2)
        if ym != top:
            for (a, b, n, t, L) in edges(tp): m.ebox("grey", a, b, ym - 4.5, ym, -0.25, 0.45, n)
            for (a, b, n, t, L) in edges(tp):
                for i in range(int(L / 1.2)): m.fin("dark", a + t * (0.6 + i * 1.2), t, n, 0.5, ym - 3.9, ym - 0.6, 0.45, 0.5)     # жалюзи
        y = ym
    if crown == "step":
        t2 = scale_poly(tp, 0.82); t3 = scale_poly(tp, 0.55)
        m.roof("roof", tp, top); parapet(m, tp, top, 1.2, fr)
        ring_curtain(m, t2, top, top + (h - top) * 0.6, glass=g, frame=fr, bay=bay, fh=4.0); m.roof("roof", t2, top + (h - top) * 0.6)
        ring_curtain(m, t3, top + (h - top) * 0.6, h, glass=g, frame=fr, bay=bay, fh=4.0); m.roof("roof", t3, h); parapet(m, t3, h, 1.0, fr)
    elif crown == "spire":
        t2 = scale_poly(tp, 0.7); m.roof("roof", tp, top); parapet(m, tp, top, 1.2, fr)
        ring_curtain(m, t2, top, h, glass=g, frame=fr, bay=bay, fh=4.0, neon=cfg.get("neon")); m.roof("roof", t2, h)
        c = centroid(tp); m.box("steel", c, np.array([1.0, 0.0]), np.array([0.0, 1.0]), 1.2, 1.2, h, h + 14.0); m.box("steel", c, np.array([1.0, 0.0]), np.array([0.0, 1.0]), 0.4, 0.4, h + 14.0, h + 30.0)
    else:
        m.roof("roof", tp, h); parapet(m, tp, h, 2.4, fr); roof_gear(m, inset(tp, 3.0), h, seed, 4)
    return m

# ---------------------------------------------------------------- данные OSM
d = json.load(open(OSM)); nodes = {e["id"]: (e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
ways = [e for e in d["elements"] if e["type"] == "way"]
lines = ["# ShopSim: Чунцин, улицы 1-3 (площадь у памятника «Цзефанбэй», пешеходные 民族路 и 邹容路). Файл пишет tools/cq/make_street1.py; данные OpenStreetMap (ODbL).",
         "# M модель x z | P n x z ... - стена (контур здания) | C x z r - круглая преграда | START x z взгляд_x взгляд_z | N x z название | T вид x z угол масштаб - дерево, скамейка, урна | W x0 z0 x1 z1 слева справа - дорожка прохожих",
         f"O {LAT0} {LON0}", f"PLAY {-300:.0f} {-352:.0f} {RADIUS + 40:.0f} {RADIUS - 10:.0f}", "START -24 40 0 0"]
stats = []; total_tris = 0; footprints = []; heroes_done = []
for w in ways:
    tg = w.get("tags", {})
    if "building" not in tg: continue
    pts = [xy(*nodes[n]) for n in w["nodes"] if n in nodes]
    if len(pts) < 4: continue
    poly = orient(pts); dist = min(math.hypot(*p) for p in poly)
    in2 = min(st2_dist(q) for q in poly) < ST2_SIDE or min(st3_dist(q) for q in poly) < ST3_SIDE                       # шаг 5.68: дома вдоль улицы 2 за пределами круга улицы 1
    if (dist > RADIUS and not in2) or abs(area2(poly)) < 60: continue
    ar = abs(area2(poly)); poly = simplify(poly, 2.0 if dist < 150 else 4.0, 7.0 if dist < 150 else 14.0); c = centroid(poly)
    if w["id"] == 589752618: continue                                     # сам памятник - отдельная модель
    if w["id"] in HERO_POD: continue                                      # шаг 5.68: подиум, вошедший в модель здания (WFC)
    if w["id"] in HERO:                                                   # шаг 5.68: вместо типового блока - модель из Blender
        hn = HERO[w["id"]]; fp = HERO_FP[hn]; c = fp["c"]; poly = [(c[0] + x, c[1] + z) for x, z in fp.get("pod", fp["poly"])]
        tris = hero_ssm(hn); total_tris += tris
        lines.append(f"M cq_h_{hn} {c[0]:.2f} {c[1]:.2f}"); lines.append("P %d %s" % (len(poly), " ".join(f"{x:.1f} {z:.1f}" for x, z in poly)))
        nm_ = tg.get("name") or fp.get("pod_tags", {}).get("name") or (HERO_TITLE[hn] if hn == "book" else None)      # 重庆书城 - название точки OSM внутри контура
        if nm_: lines.append(f"N {c[0]:.1f} {c[1]:.1f} {nm_}")
        footprints.append(poly)
        stats.append((dist, w["id"], HERO_TITLE[hn], "модель", hero_h(hn, tg)[0], hero_h(hn, tg)[1], tris)); heroes_done.append(hn)
        continue
    cfg = CFG.get(w["id"]) or auto_cfg(w["id"], tg, ar, dist)
    local = [(x - c[0], z - c[1]) for x, z in poly]
    m = build(w["id"], local, cfg, (-c[0], -c[1]))
    name = f"cq_b{w['id']}"; tris, chunks = write_ssm(os.path.join(MODELS, name + ".ssm"), m, MATS); total_tris += tris
    lines.append(f"M {name} {c[0]:.2f} {c[1]:.2f}"); lines.append("P %d %s" % (len(poly), " ".join(f"{x:.1f} {z:.1f}" for x, z in poly)))
    if "name" in tg: lines.append(f"N {c[0]:.1f} {c[1]:.1f} {tg['name']}")
    footprints.append(poly)
    stats.append((dist, w["id"], cfg["name"], cfg["kind"], cfg["h"], "оценка" if cfg.get("est") or w["id"] in (412612146, 412612145, 923829979) else "OSM", tris))

# ---------------------------------------------------------------- земля, улицы, площадка памятника, фонари
g = B(); UP = np.array([0.0, 1.0, 0.0]); R0 = 900.0                    # мостовая до горизонта: дальше улицы 1 города пока нет
def ground_quad(mat, pts, y, tile):
    g.poly(mat, [(x, y, z) for x, z in pts], [(x / tile, z / tile) for x, z in pts], UP)
ground_quad("pave2", [(-R0, -R0), (R0, -R0), (R0, R0), (-R0, R0)], 0.0, 4.8)
PED = []                                                                  # шаг 5.68: (ось, ширина) пешеходных улиц - чтобы красная каёмка одной не шла поперёк другой
def strip(mat, pts, wdt, y, tile, edge=None):
    for i in range(len(pts) - 1):
        a = np.array(pts[i]); b = np.array(pts[i + 1]); L = np.linalg.norm(b - a)
        if L < 0.5: continue
        t = (b - a) / L; n = np.array([t[1], -t[0]]); a2 = a - t * (wdt * 0.25); b2 = b + t * (wdt * 0.25)
        ground_quad(mat, [a2 - n * wdt / 2, b2 - n * wdt / 2, b2 + n * wdt / 2, a2 + n * wdt / 2], y, tile)
        if edge:
            L2e = float(np.linalg.norm(b2 - a2)); ns = max(1, int(math.ceil(L2e / 3.0)))
            for s in (-1, 1):
                q = n * (s * wdt / 2); run = None
                for k in range(ns + 1):                                   # каёмка кусками по 3 м; куски внутри чужой мостовой пропускаются
                    ok = False
                    if k < ns:
                        m = a2 + t * (L2e * (k + 0.5) / ns) + q
                        ok = not any(pp is not pts and any(dseg(m, pp[j], pp[j + 1]) < ww / 2 - 0.3 for j in range(len(pp) - 1)) for pp, ww in PED)
                    if ok and run is None: run = k
                    if not ok and run is not None:
                        p0 = a2 + t * (L2e * run / ns); p1 = a2 + t * (L2e * k / ns); run = None
                        g.colour(edge, [P3(p0 + q - n * 0.5, y + 0.01), P3(p1 + q - n * 0.5, y + 0.01), P3(p1 + q + n * 0.5, y + 0.01), P3(p0 + q + n * 0.5, y + 0.01)], UP)
roads = []
for w in ways:
    tg = w.get("tags", {}); hw = tg.get("highway")
    if not hw or tg.get("tunnel") or tg.get("area") == "yes" or hw in ("steps", "footway", "elevator", "corridor", "construction"): continue
    pts = [xy(*nodes[n]) for n in w["nodes"] if n in nodes]
    if len(pts) < 2 or (min(math.hypot(*p) for p in pts) > RADIUS + 30 and min(st2_dist(p) for p in pts) > 40.0 and min(st3_dist(p) for p in pts) > 40.0): continue
    roads.append((hw, tg.get("name", ""), pts))
for hw, nm, pts in roads:                                                 # сначала проезжие, поверх - пешеходные
    if hw != "pedestrian": strip("road", pts, 14.0 if hw in ("secondary", "tertiary", "primary") else 8.0, 0.04, 3.0)
for hw, nm, pts in roads:
    if hw == "pedestrian": PED.append((pts, 24.0 if nm in ("邹容路", "民族路", "民权路") else 13.0))
for hw, nm, pts in roads:
    if hw == "pedestrian": strip("pave", pts, 24.0 if nm in ("邹容路", "民族路", "民权路") else 13.0, 0.08, 9.6, "red")
def disc(mat, r0, r1, y, seg=48, tile=9.6, col=None):
    for i in range(seg):
        a0 = 2 * math.pi * i / seg; a1 = 2 * math.pi * (i + 1) / seg
        pts = [(r0 * math.cos(a0), r0 * math.sin(a0)), (r1 * math.cos(a0), r1 * math.sin(a0)), (r1 * math.cos(a1), r1 * math.sin(a1)), (r0 * math.cos(a1), r0 * math.sin(a1))]
        if r0 < 1e-6: pts = pts[1:]
        if col: g.colour(col, [P3(p, y) for p in pts], UP)
        else: ground_quad(mat, pts, y, tile)
disc("pave", 0.0, 36.0, 0.10); disc(None, 35.0, 36.0, 0.11, col="red"); disc(None, 13.4, 14.0, 0.11, col="stone")
# площадка: круг радиусом 10 м высотой 1,6 м (официальные размеры); четыре лестницы по 8 ступеней к улицам, между ними - цветники уступами
PLAT_R, PLAT_H, STEP_N, TREAD = 10.0, 1.6, 8, 0.30
ROT = math.radians(26.0)                                                  # лестницы смотрят вдоль улиц (крест повёрнут)
def ring_wall(mat, r, y0, y1, a0, a1, seg, out=1.0):
    for i in range(seg):
        b0 = a0 + (a1 - a0) * i / seg; b1 = a0 + (a1 - a0) * (i + 1) / seg
        p0 = (r * math.cos(b0), r * math.sin(b0)); p1 = (r * math.cos(b1), r * math.sin(b1)); nn = np.array([math.cos((b0 + b1) / 2), 0.0, math.sin((b0 + b1) / 2)]) * out
        pts = [P3(p0, y0), P3(p1, y0), P3(p1, y1), P3(p0, y1)]
        if mat in PALN: g.colour(mat, pts, nn)
        else: g.poly(mat, pts, [(r * b0 / 2.4, -y0 / 2.4), (r * b1 / 2.4, -y0 / 2.4), (r * b1 / 2.4, -y1 / 2.4), (r * b0 / 2.4, -y1 / 2.4)], nn)
def ring_top(mat, r0, r1, y, a0, a1, seg):
    for i in range(seg):
        b0 = a0 + (a1 - a0) * i / seg; b1 = a0 + (a1 - a0) * (i + 1) / seg
        pts = [(r0 * math.cos(b0), r0 * math.sin(b0)), (r1 * math.cos(b0), r1 * math.sin(b0)), (r1 * math.cos(b1), r1 * math.sin(b1)), (r0 * math.cos(b1), r0 * math.sin(b1))]
        if mat in PALN: g.colour(mat, [P3(p, y) for p in pts], UP)
        else: ground_quad(mat, pts, y, 2.4 if mat == "flower" else 9.6)
disc("pave", 0.0, PLAT_R, PLAT_H + 0.0, tile=4.8)
STAIR_HALF = math.radians(17.0)
for q in range(4):
    ac = ROT + q * math.pi / 2
    for s in range(1, STEP_N):                                            # ступени: площадка s на высоте s * 0,2 м, нижняя - сама мостовая
        r_out = PLAT_R + (STEP_N - s) * TREAD; yt = PLAT_H * s / STEP_N
        ring_wall("stone", r_out, yt - PLAT_H / STEP_N, yt, ac - STAIR_HALF, ac + STAIR_HALF, 4)
        ring_top("stone", r_out - TREAD, r_out, yt, ac - STAIR_HALF, ac + STAIR_HALF, 4)
    ring_wall("stone", PLAT_R, PLAT_H * (STEP_N - 1) / STEP_N, PLAT_H, ac - STAIR_HALF, ac + STAIR_HALF, 4)
    for sgn in (-1, 1):                                                   # щёки лестницы
        ae = ac + sgn * STAIR_HALF; c = np.array([math.cos(ae), math.sin(ae)]); tn = np.array([-c[1], c[0]]) * sgn
        g.ebox("stone", c * PLAT_R, c * (PLAT_R + STEP_N * TREAD + 0.2), 0.0, PLAT_H + 0.25, 0.0, 0.5, tn, ends=True)
        g.wall("stone", c * (PLAT_R + STEP_N * TREAD + 0.2), c * PLAT_R, 0.0, PLAT_H + 0.25, -tn, 0.0)
    a0 = ac + STAIR_HALF + 0.5 / PLAT_R; a1 = ac + math.pi / 2 - STAIR_HALF - 0.5 / PLAT_R            # цветник между лестницами: два уступа
    for k, (r_in, r_out, y) in enumerate(((PLAT_R, PLAT_R + 1.3, 1.05), (PLAT_R + 1.3, PLAT_R + 2.6, 0.5))):
        ring_wall("stone", r_out, 0.0 if k == 1 else 0.5, y, a0, a1, 10); ring_top("stone", r_out - 0.28, r_out, y, a0, a1, 10); ring_top("flower", r_in, r_out - 0.28, y - 0.06, a0, a1, 10)
        for ae, sg in ((a0, -1), (a1, 1)):
            c = np.array([math.cos(ae), math.sin(ae)]); tn = np.array([-c[1], c[0]]) * sg
            g.wall("stone", c * r_in, c * r_out, 0.0, y, tn, 0.0)
    ring_wall("stone", PLAT_R, 1.0, PLAT_H, a0 - 0.5 / PLAT_R, a1 + 0.5 / PLAT_R, 12)
    ring_wall("stone", PLAT_R + 0.02, PLAT_H, PLAT_H + 0.45, a0, a1, 10); ring_top("stone", PLAT_R - 0.3, PLAT_R + 0.02, PLAT_H + 0.45, a0, a1, 10); ring_wall("stone", PLAT_R - 0.3, PLAT_H, PLAT_H + 0.45, a0, a1, 10, -1.0)    # парапет
def lamp(x, z, y=0.1):
    """Парадный фонарь: гранёный столб, четыре рожка и верхний шар (как на площади)."""
    c = np.array([x, z]); ex = np.array([1.0, 0.0]); ez = np.array([0.0, 1.0])
    g.box("stone", c, ex, ez, 0.6, 0.6, y, y + 0.7); g.box("white", c, ex, ez, 0.26, 0.26, y + 0.7, y + 4.6); g.box("white", c, ex, ez, 0.44, 0.44, y + 3.5, y + 3.7)
    def globe(px, pz, py, r=0.24):
        cc = np.array([px, pz]); g.box("glow", cc, ex, ez, r * 1.4, r * 1.4, py - r, py + r); g.box("glow", cc, (ex + ez) / math.sqrt(2), (ez - ex) / math.sqrt(2), r * 1.4, r * 1.4, py - r * 0.8, py + r * 0.8)
        for (p0, p1) in (((px - r * 0.7, pz - r * 0.7), (px + r * 0.7, pz - r * 0.7)),):
            g.colour("glow", [(px - r * 0.7, py + r, pz - r * 0.7), (px + r * 0.7, py + r, pz - r * 0.7), (px + r * 0.7, py + r, pz + r * 0.7), (px - r * 0.7, py + r, pz + r * 0.7)], UP)
    for (dx, dz) in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        g.box("white", c + np.array([dx, dz]) * 0.45, np.array([float(dx), float(dz)]) if dx else ex, ez if dx else np.array([float(dx), float(dz)]), 0.9 if dx else 0.08, 0.08 if dx else 0.9, y + 3.9, y + 3.98)
        globe(x + dx * 0.9, z + dz * 0.9, y + 4.25)
    globe(x, z, y + 4.95, 0.3)
lamps = []
for i in range(8):
    a = ROT + math.pi / 4 + i * math.pi / 4 + (0.0 if i % 2 == 0 else 0.0)
    if i % 2 == 0: lamps.append((16.5 * math.cos(a), 16.5 * math.sin(a)))
    else: lamps += [(20.5 * math.cos(a - 0.42), 20.5 * math.sin(a - 0.42)), (20.5 * math.cos(a + 0.42), 20.5 * math.sin(a + 0.42))]
for hw, nm, pts in roads:
    if hw != "pedestrian" or nm not in ("邹容路", "民族路", "民权路"): continue
    for i in range(len(pts) - 1):
        a = np.array(pts[i]); b = np.array(pts[i + 1]); L = np.linalg.norm(b - a)
        if L < 1: continue
        t = (b - a) / L; n = np.array([t[1], -t[0]]); s = 12.0
        while s < L:
            for sd in (-1, 1):
                p = a + t * s + n * (sd * 8.5)
                if 30 < math.hypot(*p) < (352.0 if nm == "民族路" else RADIUS - 8) and not any(inside(f, p[0], p[1]) for f in footprints) and all(math.hypot(p[0] - q[0], p[1] - q[1]) > 14 for q in lamps): lamps.append((float(p[0]), float(p[1])))
            s += 24.0
a3 = np.array(ST3[1]); b3 = np.array(ST3[2]); L3 = float(np.linalg.norm(b3 - a3)); t3 = (b3 - a3) / L3; n3 = np.array([t3[1], -t3[0]]); s = 10.0
while s < L3:                                                             # шаг 5.69: фонари вдоль проезжего конца 邹容路 (у тротуаров)
    for sd in (-1, 1):
        p = a3 + t3 * s + n3 * (sd * 9.5)
        if not any(inside(f, p[0], p[1]) for f in footprints) and all(math.hypot(p[0] - q[0], p[1] - q[1]) > 14 for q in lamps): lamps.append((float(p[0]), float(p[1])))
    s += 24.0
for (x, z) in lamps: lamp(x, z)
# шаг 5.68, улица 2: деревья в два ряда между фонарями, скамейки под ними (спинкой к домам), урны у фонарей. В игре это обычные
# модели города (упрощаются и пропадают вдали сами - важно для слабых видеокарт), строка «T вид x z угол масштаб».
props = []
a2 = np.array(ST2[0]); b2 = np.array(ST2[1]); L2 = float(np.linalg.norm(b2 - a2)); t2 = (b2 - a2) / L2; n2 = np.array([t2[1], -t2[0]])
def free_at(p, r): return not any(inside(f, p[0] + dx * r, p[1] + dz * r) for f in footprints for dx, dz in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)))
s2 = 48.0; k2 = 0
while s2 < L2 - 8.0:
    for sd in (-1, 1):
        p = a2 + t2 * s2 + n2 * (sd * 9.6)
        if math.hypot(*p) > 44.0 and free_at(p, 3.0) and all(math.hypot(p[0] - q[0], p[1] - q[1]) > 5.0 for q in lamps):
            props.append(("tree", float(p[0]), float(p[1]), (k2 * 2.399) % 6.283, 0.92 + 0.07 * ((k2 * 7) % 5)))
            if k2 % 2 == 0:
                q = a2 + t2 * (s2 + 3.4) + n2 * (sd * 8.4)
                if free_at(q, 1.5): props.append(("bench", float(q[0]), float(q[1]), math.atan2(-n2[1] * sd, -n2[0] * sd), 1.0))
        k2 += 1
    s2 += 24.0
for (x, z) in lamps:
    if st2_dist((x, z)) < 12.0 and math.hypot(x, z) > 60.0 and len([1 for pr in props if pr[0] == "bin"]) < 10:
        q = np.array([x, z]) + t2 * 1.3
        if free_at(q, 0.8): props.append(("bin", float(q[0]), float(q[1]), 0.0, 1.0))
# шаг 5.69, улица 3 (邹容路): то же - деревья в два ряда, скамейки, урны на пешеходной части
n_s2 = len(props); a3 = np.array(ST3[0]); b3 = np.array(ST3[1]); L3 = float(np.linalg.norm(b3 - a3)); t3 = (b3 - a3) / L3; n3 = np.array([t3[1], -t3[0]])
s3 = 30.0; k3 = 0
while s3 < L3 - 6.0:
    for sd in (-1, 1):
        for off in (9.6, 6.6):                                       # в OSM дома стоят к оси 邹容路 ближе, чем к 民族路: где ряд не помещается, он сдвигается к оси
            p = a3 + t3 * s3 + n3 * (sd * off)
            if math.hypot(*p) > 44.0 and free_at(p, 2.6) and all(math.hypot(p[0] - q[0], p[1] - q[1]) > 4.0 for q in lamps):
                props.append(("tree", float(p[0]), float(p[1]), (k3 * 2.399 + 1.0) % 6.283, 0.90 + 0.07 * ((k3 * 3) % 5)))
                if k3 % 2 == 1:
                    q = a3 + t3 * (s3 + 3.4) + n3 * (sd * off)
                    if free_at(q, 1.5): props.append(("bench", float(q[0]), float(q[1]), math.atan2(-n3[1] * sd, -n3[0] * sd), 1.0))
                break
        k3 += 1
    s3 += 16.0
for (x, z) in lamps:
    if st3_dist((x, z)) < 12.0 and math.hypot(x, z) > 60.0 and len([1 for pr in props[n_s2:] if pr[0] == "bin"]) < 6:
        q = np.array([x, z]) + t3 * 1.3
        if free_at(q, 0.8): props.append(("bin", float(q[0]), float(q[1]), 0.0, 1.0))
gt, _ = write_ssm(os.path.join(MODELS, "cq_s1_ground.ssm"), g, MATS); total_tris += gt
lines.insert(5, "M cq_s1_ground 0 0")
for (x, z) in lamps: lines.append(f"C {x:.1f} {z:.1f} 0.45")
lines.append(f"LAMPS {len(lamps)}")
for (kind, x, z, ang, sc) in props:
    lines.append(f"T {kind} {x:.2f} {z:.2f} {ang:.3f} {sc:.2f}")
    if kind == "tree": lines.append(f"C {x:.1f} {z:.1f} 0.40")

# ---------------------------------------------------------------- памятник: glb из Blender -> .ssm; лицевая грань - на северо-северо-восток, к улице Миньцзу
TH = math.atan2(0.6, -0.8); c_, s_ = math.cos(TH), math.sin(TH); RM = np.array([[c_, 0, s_], [0, 1, 0], [-s_, 0, c_]])
mm = Mesh(); mt = 0
for (nm, P, N, U, I, mi) in glbmini.load(GLB)[1]:
    if not nm.startswith("Mon_"): continue
    P = P @ RM.T + np.array([0.0, PLAT_H, 0.0]); N = N @ RM.T
    dd = mm._part("mon"); b = len(dd["P"]); dd["P"].extend(P); dd["N"].extend(N); dd["U"].extend([tuple(u) for u in U]); dd["I"].extend((I + b).tolist()); mt += len(I) // 3
mtri, mch = write_ssm(os.path.join(MODELS, "cq_monument.ssm"), mm, MATS); total_tris += mtri
lines.insert(6, "M cq_monument 0 0")
lines.append("C 0 0 4.9")
# шаг 5.69: прохожие. Дорожки (строка «W x0 z0 x1 z1 слева справа»): кольцо вокруг памятника и оси пешеходных улиц; для каждого
# отрезка - свободная ширина по обе стороны от оси (до стен, фонарей, деревьев, скамеек, урн). «Слева» - сторона -n, n = (tz, -tx).
OBST = [(x, z, 0.8) for (x, z) in lamps] + [(x, z, {"tree": 0.8, "bench": 1.3, "bin": 0.6}[k]) for (k, x, z, a_, s_) in props] + [(0.0, 0.0, 22.0)]
def clear_w(a, b, wmax):
    a = np.array(a, float); b = np.array(b, float); L = float(np.linalg.norm(b - a)); t = (b - a) / L; n = np.array([t[1], -t[0]]); w = {-1: wmax, 1: wmax}
    for (ox, oz, r) in OBST:
        v = np.array([ox, oz]) - a; s = float(v @ t); o = float(v @ n)
        if -r - 0.5 <= s <= L + r + 0.5:
            sd = 1 if o >= 0 else -1; w[sd] = min(w[sd], max(0.0, abs(o) - r - 0.5))
    for sd in (-1, 1):
        k = 0.0
        while k <= L:
            p0 = a + t * k; o = 0.0
            while o + 0.5 <= w[sd] and free_at(p0 + n * (sd * (o + 0.5)), 0.6): o += 0.5
            w[sd] = min(w[sd], o); k += 1.0
    return max(0.0, w[-1] - 0.2), max(0.0, w[1] - 0.2)
wsegs = []; ends = []
for hw, nm, pts in roads:
    if hw != "pedestrian" or nm not in ("邹容路", "民族路", "民权路"): continue
    q = [(float(p[0]), float(p[1])) for p in pts]
    if any(not (-270 < x < 270 and -340 < z < 220) for x, z in q): continue      # за этими пределами города пока нет
    if math.hypot(*q[-1]) < math.hypot(*q[0]): q.reverse()
    if math.hypot(*q[0]) < 34.0: ends.append(q[0])
    wsegs += [(q[i], q[i + 1], 7.0) for i in range(len(q) - 1)]
ends.sort(key=lambda p: math.atan2(p[1], p[0])); ring = []
for i, p in enumerate(ends):                                              # кольцо: дуги между началами улиц, кусками не больше 30 градусов
    q = ends[(i + 1) % len(ends)]; a0 = math.atan2(p[1], p[0]); a1 = math.atan2(q[1], q[0])
    if a1 <= a0: a1 += 2 * math.pi
    r0, r1 = math.hypot(*p), math.hypot(*q); mm = max(1, int(math.ceil((a1 - a0) / math.radians(30.0)))); prev = p
    for j in range(1, mm + 1):
        f_ = j / mm; cur = q if j == mm else ((r0 + (r1 - r0) * f_) * math.cos(a0 + (a1 - a0) * f_), (r0 + (r1 - r0) * f_) * math.sin(a0 + (a1 - a0) * f_))
        ring.append((prev, cur, 6.0)); prev = cur
wlen = 0.0; wn = 0
for (a, b, wmax) in ring + wsegs:
    L = math.hypot(b[0] - a[0], b[1] - a[1])
    if L < 2.0: continue
    wl, wr = clear_w(a, b, wmax); lines.append(f"W {a[0]:.2f} {a[1]:.2f} {b[0]:.2f} {b[1]:.2f} {wl:.1f} {wr:.1f}"); wlen += L; wn += 1
print(f"WALK_OK дорожек {wn} (кольцо {len(ring)}), длина {wlen:.0f} м")

open(os.path.join(ASSETS, "chongqing.txt"), "w", encoding="utf-8").write("\n".join(lines) + "\n")
stats.sort()
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "street1_buildings.txt"), "w", encoding="utf-8") as f:
    f.write("# Улица 1: здания (расстояние до памятника, м; контур OSM; название; вид; высота, м; источник высоты; треугольников)\n")
    for s in stats: f.write("%5.0f  %-11d %-44s %-6s %6.1f  %-7s %6d\n" % s)
assert sorted(heroes_done) == sorted(HERO.values()), heroes_done
with open(os.path.join(HERE, "street2_buildings.txt"), "w", encoding="utf-8") as f:
    f.write("# Улица 2 (民族路): здания не дальше %d м от оси улицы (расстояние до оси, м; до памятника, м; контур OSM; название; вид; высота, м; источник высоты; треугольников)\n" % ST2_SIDE)
    for s in sorted(stats, key=lambda q: q[1]):
        fp = next((e for e in ways if e["id"] == s[1]), None); pts2 = [xy(*nodes[n]) for n in fp["nodes"] if n in nodes]
        d2 = min(st2_dist(q) for q in pts2)
        if d2 < ST2_SIDE: f.write("%4.0f %5.0f  %-11d %-44s %-6s %6.1f  %-7s %6d\n" % ((d2,) + s))
with open(os.path.join(HERE, "street3_buildings.txt"), "w", encoding="utf-8") as f:
    f.write("# Улица 3 (邹容路 к западу от памятника): здания не дальше %d м от оси улицы (расстояние до оси, м; до памятника, м; контур OSM; название; вид; высота, м; источник высоты; треугольников)\n" % ST3_SIDE)
    for s in sorted(stats, key=lambda q: q[1]):
        fp = next((e for e in ways if e["id"] == s[1]), None); pts3 = [xy(*nodes[n]) for n in fp["nodes"] if n in nodes]
        d3 = min(st3_dist(q) for q in pts3)
        if d3 < ST3_SIDE: f.write("%4.0f %5.0f  %-11d %-44s %-6s %6.1f  %-7s %6d\n" % ((d3,) + s))
p3 = props[n_s2:]
print(f"STREET3_OK деревьев {len([1 for q in p3 if q[0] == 'tree'])}, скамеек {len([1 for q in p3 if q[0] == 'bench'])}, урн {len([1 for q in p3 if q[0] == 'bin'])}")
print(f"STREET2_OK моделей из Blender {len(heroes_done)}, деревьев {len([1 for q in props[:n_s2] if q[0] == 'tree'])}, скамеек {len([1 for q in props[:n_s2] if q[0] == 'bench'])}, урн {len([1 for q in props[:n_s2] if q[0] == 'bin'])}")
print(f"STREET1_OK зданий {len(stats)}, фонарей {len(lamps)}, памятник {mtri} тр. в {mch} кусках, земля {gt} тр., всего {total_tris} тр.")
