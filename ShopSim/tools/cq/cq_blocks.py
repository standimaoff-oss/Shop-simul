# ShopSim, шаг 5.73. Типовые здания Чунцина: объёмные фасады по контуру OSM (стекло в глубине, рёбра, пояса перекрытий, витрины,
# вывески, парапет, надстройки). Функции вынесены из tools/cq/make_street1.py без изменений, чтобы ими пользовался
# tools/cq/make_street5.py при достройке новых районов (сам make_street1.py пересобирает город с нуля, и запускать его нельзя).
#   cfg = auto_cfg(номер контура, теги OSM, площадь, расстояние до памятника); m = build(номер, контур от центра, cfg, направление на улицу)
import math, zlib
import numpy as np
from cq_common import *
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
def ring_balconies(m, poly, y0, y1, face, bay=6.5, fh=3.3, depth=1.15):
    """Балконы жилых домов: плита, ограждение и стойки на фасаде со стороны улицы."""
    for (a, b, n, t, L) in edges(poly):
        if L < 8.0 or float(np.dot(n, face)) < 0.15:
            continue
        nb = max(1, int(L / bay)); bw = L / nb
        nf = max(1, int(round((y1 - y0) / fh))); fhh = (y1 - y0) / nf
        for j in range(nf):
            yb = y0 + j * fhh
            if yb < 5.5:
                continue
            for i in range(nb):
                x0 = i * bw + 0.55; x1 = (i + 1) * bw - 0.55
                if x1 - x0 < 1.35:
                    continue
                p0 = a + t * x0; p1 = a + t * x1
                m.ebox("white", p0, p1, yb, yb + 0.16, 0.0, depth, n, ends=True)
                m.ebox("steel", p0, p1, yb + 0.90, yb + 1.02, depth - 0.07, depth, n)
                for xx in (x0 + 0.12, (x0 + x1) * 0.5, x1 - 0.12):
                    m.box("steel", a + t * xx + n * (depth - 0.04), t, n, 0.06, 0.08, yb + 0.16, yb + 0.92)
                for pp in (p0, p1):
                    m.box("steel", pp + n * (depth * 0.5), n, -t, depth, 0.06, yb + 0.88, yb + 1.0)

def facade_ac(m, poly, y0, y1, face, seed=0):
    """Наружные блоки кондиционеров на глухом фасаде — обычная деталь Чунцина."""
    for ei, (a, b, n, t, L) in enumerate(edges(poly)):
        if L < 10.0 or float(np.dot(n, face)) > -0.1:
            continue
        nb = max(1, int(L / 5.5)); bw = L / nb
        nf = max(1, int(round((y1 - y0) / 3.3))); fhh = (y1 - y0) / nf
        for j in range(nf):
            yb = y0 + j * fhh
            for i in range(nb):
                if (i * 3 + j + ei + seed) % 4:
                    continue
                p0 = a + t * (i * bw + bw * 0.55)
                p1 = p0 + t * min(0.9, bw * 0.35)
                m.ebox("cream", p0, p1, yb + 0.35, yb + 0.98, 0.0, 0.46, n, ends=True)
                m.ebox("dark", p0 + t * 0.12, p1 - t * 0.12, yb + 0.47, yb + 0.86, 0.46, 0.49, n)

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
    if kind == "res":
        # Жилой дом: магазины внизу, квартиры с окнами и балконами выше.
        ring_shop(m, poly, 0.0, 5.6, seed=seed, sign_main=cfg.get("sign"), face=face)
        ring_punched(m, poly, 5.88, h, wall=cfg.get("wall", "clad"), glass=cfg.get("glass", "glass_b"),
                     bay=3.4, fh=3.3, win_w=1.9, win_h=1.8, sill=0.85,
                     pier=cfg.get("pier"), band="white")
        m.roof("roof", poly, h); parapet(m, poly, h, 1.2, "white")
        roof_gear(m, inset(poly, 2.5), h, seed, 3 if h < 35 else 5)
        if h >= 12.0:
            ring_balconies(m, poly, 5.88, h, face, bay=6.5, fh=3.3,
                           depth=1.0 if h < 35 else 1.25)
            facade_ac(m, poly, 5.88, h, face, seed)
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

