# ShopSim, шаги 5.76-5.78. Чунцин: монастырь 罗汉寺 (Лоханьсы) - единственный храм среди башен района 小什字.
# Из OpenStreetMap взяты только место и размеры главного зала 大雄宝殿 (линия 1309512032, 580 м2) и его название. ВСЁ остальное - оценка:
# шаг 5.76 - сам зал (площадка, красные столбы, две крыши с приподнятыми углами, золотой конёк);
# шаг 5.77 - в зал можно войти (статуя Будды на лотосе), двор за жёлтой стеной, ворота 山门, боковые залы, курильница;
# шаг 5.78 (по просьбе игрока) - монастырь повёрнут лицом к ближней улице (ось - по касательной к дороге, её считает make_street5.py),
#   все постройки увеличены в 1,5 раза (множитель S; зал стал 37 х 35 м - это уже не контур OSM), участок 73 х 68 м (больше не помещается
#   между улицей и соседними домами), перед воротами - площадь до тротуара; во дворе - колокольня и барабанная башня, пруд, камни, бамбук,
#   каменный Будда; мебель, вазы, лампы, камни, курильница и каменный Будда - готовые 3D-модели (Poly Haven и Smithsonian, CC0; их
#   готовит tools/cq/lh_import.py, лёгкие сетки лежат в tools/cq/lh_models/). Чертежей и снимков монастыря в работе не было.
#   monastery(poly, centre, face_dir, clip) - poly: контур зала OSM в метрах вокруг центра модели (x, z); centre - куда поставить середину зала,
#   face_dir - куда смотрит вход, clip - дороги с тротуарами (shapely), которые нельзя занимать площадью. Возвращает словарь: сетки зала и двора,
#   стены, круглые преграды, высоты пола (площадка и скат лестницы), модели игры (деревья, скамейки, бамбук), дорожку прохожих, точки проверок.
#   make_tex(path)  - текстура cq_luohan.png: 32 цвета и две доски с надписями (шрифт Noto Serif CJK)
import json, math, os
import numpy as np
import shapely
from shapely.geometry import Point, Polygon
HERE = os.path.dirname(os.path.abspath(__file__))
from cq_common import Mesh
UP = np.array([0.0, 1.0, 0.0])
RGB = {"ochre": (212, 160, 66), "verm": (170, 46, 34), "tile": (62, 64, 70), "tile2": (92, 94, 98), "gold": (236, 184, 70), "bronze": (92, 76, 52), "stone": (150, 148, 140),
       "stone2": (114, 114, 110), "pave": (150, 144, 134), "cream": (228, 214, 186), "wood": (98, 68, 48), "teal": (36, 104, 110), "lotus": (226, 150, 156), "white": (212, 210, 202),
       "ceil": (74, 52, 40), "green": (58, 104, 58), "board": (20, 30, 66), "ash": (186, 184, 178), "lamp": (255, 236, 190), "flame": (255, 214, 110), "lant": (226, 44, 28),
       "carpet": (150, 36, 40)}
COLS = list(RGB); EMI = ("lamp", "flame", "lant")                    # эти цвета светятся (без теней, днём и ночью)
MATS = {"lh": ("cq_luohan.png", 0), "lh_e": ("cq_luohan.png", 8), "lh_pave": ("cq_walk.jpg", 0), "lh_grass": ("cq_grass.jpg", 0)}
S = 1.5                                                               # шаг 5.78: все размеры ниже - «до увеличения», в игре всё в S раз больше
_REP = json.load(open(os.path.join(HERE, "lh_models", "report.json"), encoding="utf-8")); _NPZ = {}
for _n, _r in _REP.items():                                           # готовые модели: материал lhm_<имя>[_k] -> картинка cq_lh_<имя>[_k].jpg
    for _k, _t in enumerate(_r["tex"]): MATS["lhm_%s%s" % (_n, "" if _k == 0 else "_%d" % _k)] = (_r["tex"][0] if _n == "diya" else _t, 0)   # у лампы три одинаковые картинки
LH_TEX = sorted({v[0] for k, v in MATS.items() if k.startswith("lhm_")})
FONT = "/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc"
BASE, COL_TOP, EAVE1, DRUM0, DRUM1, EAVE2, RIDGE = 1.2, 6.0, 6.3, 8.6, 10.6, 10.4, 14.2        # отметки зала, м
YARD = (-24.33, 24.33, -14.0, 31.33); YARD_Y = 0.06                   # двор: вдоль фасада зала и по оси зала (к улице - плюс); плиты на 9 см выше земли

def make_tex(path):
    from PIL import Image, ImageDraw, ImageFont
    if os.path.exists(path) and not os.path.exists(FONT):
        return                                                       # в песочнице нет Noto CJK: сохраняем уже собранную доску с надписями
    im = Image.new("RGB", (512, 512), (0, 0, 0)); d = ImageDraw.Draw(im)
    for k, n in enumerate(COLS): d.rectangle([k % 8 * 64, k // 8 * 64, k % 8 * 64 + 63, k // 8 * 64 + 63], fill=RGB[n])
    for row, text in enumerate(("罗汉寺", "大雄宝殿")):               # доски 4:1: тёмно-синее поле, золотая рама и знаки
        y0 = 256 + 128 * row; d.rectangle([0, y0, 511, y0 + 127], fill=RGB["gold"]); d.rectangle([8, y0 + 8, 503, y0 + 119], fill=(150, 104, 30))
        d.rectangle([13, y0 + 13, 498, y0 + 114], fill=RGB["board"])
        f = ImageFont.truetype(FONT, 88, index=2); n = len(text); step = 440 / n
        for i, ch in enumerate(text):
            bb = d.textbbox((0, 0), ch, font=f); d.text((36 + step * (i + 0.5) - (bb[0] + bb[2]) / 2, y0 + 64 - (bb[1] + bb[3]) / 2), ch, font=f, fill=RGB["gold"])
    im.save(path, optimize=True)

def uvc(name, n=4): k = COLS.index(name); return [((k % 8 + 0.5) / 8.0, (k // 8 + 0.5) / 8.0)] * n
def face(M, c, pts, out): M.poly("lh_e" if c in EMI else "lh", [np.asarray(p, float) for p in pts], uvc(c, len(pts)), np.asarray(out, float))
def box0(M, c, cen, ex, ey, ez, hx, hy, hz, skip=""):
    """Брус: центр, три единичные оси и полуразмеры по ним; skip - какие грани не нужны ('+y-y...')."""
    cen = np.asarray(cen, float)
    for name, n, a, b, hn, ha, hb in (("+x", ex, ey, ez, hx, hy, hz), ("-x", -ex, ey, ez, hx, hy, hz), ("+y", ey, ex, ez, hy, hx, hz),
                                      ("-y", -ey, ex, ez, hy, hx, hz), ("+z", ez, ex, ey, hz, hx, hy), ("-z", -ez, ex, ey, hz, hx, hy)):
        if name in skip: continue
        q = cen + n * hn; face(M, c, [q - a * ha - b * hb, q + a * ha - b * hb, q + a * ha + b * hb, q - a * ha + b * hb], n)

def monastery(poly, centre=None, face_dir=None, clip=None):
    co = np.array(list(Polygon(poly).minimum_rotated_rectangle.exterior.coords)[:4]); c2 = co.mean(axis=0)
    e1, e2 = co[1] - co[0], co[2] - co[1]
    if np.linalg.norm(e1) < np.linalg.norm(e2): e1, e2 = e2, e1
    a, b = float(np.linalg.norm(e1)) / 2, float(np.linalg.norm(e2)) / 2; u, v = e1 / (2 * a), e2 / (2 * b)
    if v[1] < 0: v = -v                                                   # вход - с южной стороны (оценка)
    if u[0] < 0: u = -u                                                   # u - на восток: надписи читаются слева направо
    if face_dir is not None:                                              # шаг 5.78: вход смотрит на улицу
        v = np.asarray(face_dir, float); v = v / np.linalg.norm(v); u = np.array([v[1], -v[0]])
    if centre is not None: c2 = np.asarray(centre, float)
    U, V = np.array([u[0], 0.0, u[1]]), np.array([v[0], 0.0, v[1]])
    def P(s, t, y): q = c2 + (u * s + v * t) * S; return np.array([q[0], y * S, q[1]])
    def R(s0, s1, t0, t1): return [tuple(float(x) for x in c2 + (u * s + v * t) * S) for s, t in ((s0, t0), (s1, t0), (s1, t1), (s0, t1))]
    def box(M, c, cen, ex, ey, ez, hx, hy, hz, skip=""): box0(M, c, cen, ex, ey, ez, hx * S, hy * S, hz * S, skip)
    hm, cm = Mesh(), Mesh(); walls = []; circ = []; props = []; tests = []
    def C(s, t, r): q = c2 + (u * s + v * t) * S; circ.append((float(q[0]), float(q[1]), r * S))
    def tp(s, t): q = c2 + (u * s + v * t) * S; return (float(q[0]), float(q[1]))
    def prop(kind, s, t, face=(0.0, 1.0), sc=1.0): q = tp(s, t); f = u * face[0] + v * face[1]; props.append((kind, q[0], q[1], float(f[0]), float(f[1]), sc))      # face - куда смотрит (s, t)
    def Q(tag, s, t, blocked, y0=-0.1, y1=0.3): q = tp(s, t); tests.append((tag, q[0], q[1], int(blocked), y0, y1))
    def put(M, name, s, t, y, h=None, rot=0.0, size=None):
        """Готовая модель (tools/cq/lh_models/<имя>.npz): низ в точке (s, t, y), высота h метров в игре или size = (длина, высота, глубина)."""
        if name not in _NPZ: _NPZ[name] = np.load(os.path.join(HERE, "lh_models", name + ".npz"))
        d = _NPZ[name]; sz = d["size"]; k = (h / sz[1],) * 3 if size is None else (size[0] / sz[0], size[1] / sz[1], size[2] / sz[2])
        o = P(s, t, y); ax = U * math.cos(rot) + V * math.sin(rot); az = -U * math.sin(rot) + V * math.cos(rot)
        for i in range(len(d["tex"])):
            p = d["p%d" % i].astype(float); uv = d["u%d" % i]; mat = "lhm_%s%s" % (name, "" if i == 0 else "_%d" % i)
            w = o[None, :] + np.outer(p[:, 0] * k[0], ax) + np.outer(p[:, 1] * k[1], UP) + np.outer(p[:, 2] * k[2], az)
            for j in range(0, len(w) - 2, 3):
                n = np.cross(w[j + 1] - w[j], w[j + 2] - w[j])
                if float(np.dot(n, n)) > 1e-14: M.poly(mat, [w[j], w[j + 1], w[j + 2]], [tuple(uv[j]), tuple(uv[j + 1]), tuple(uv[j + 2])], n)
    def blk(M, c, s0, s1, t0, t1, y0, y1, skip="-y"): box(M, c, P((s0 + s1) / 2, (t0 + t1) / 2, (y0 + y1) / 2), U, UP, V, abs(s1 - s0) / 2, (y1 - y0) / 2, abs(t1 - t0) / 2, skip)
    def prism(M, c, s, t, y0, y1, r0, r1, n=8, cap=True, bottom=False):
        """Усечённый «бочонок» с эллипсом в плане: r0 и r1 - полуоси (вдоль фасада, вдоль оси) внизу и вверху."""
        ang = [2 * math.pi * (k + 0.5) / n for k in range(n)]
        lo = [P(s + r0[0] * math.cos(q), t + r0[1] * math.sin(q), y0) for q in ang]; hi = [P(s + r1[0] * math.cos(q), t + r1[1] * math.sin(q), y1) for q in ang]
        for k in range(n):
            k2 = (k + 1) % n; mid = (lo[k] + lo[k2] + hi[k] + hi[k2]) / 4 - P(s, t, (y0 + y1) / 2)
            if max(r1) < 1e-6: face(M, c, [lo[k], lo[k2], hi[k]], mid)
            else: face(M, c, [lo[k], lo[k2], hi[k2], hi[k]], mid)
        if cap and max(r1) > 1e-6: face(M, c, hi, UP)
        if bottom: face(M, c, lo, -UP)
    def ring(Pf, A, B, ha, hb, y, lift):                                  # четыре стороны крыши: (угол, середина, угол, наружная нормаль)
        k = [Pf(-ha, -hb, y + lift), Pf(ha, -hb, y + lift), Pf(ha, hb, y + lift), Pf(-ha, hb, y + lift)]
        mid = [Pf(0, -hb, y), Pf(ha, 0, y), Pf(0, hb, y), Pf(-ha, 0, y)]; nr = [-B, A, B, -A]
        return [(k[i], mid[i], k[(i + 1) % 4], nr[i]) for i in range(4)]
    def band(M, r0, r1, colr, under=None):
        for (a0, m0, b0, n), (a1, m1, b1, _) in zip(r0, r1):
            face(M, colr, [a0, m0, m1, a1], n + UP); face(M, colr, [m0, b0, b1, m1], n + UP)
            if under:                                                     # низ свеса виден с земли
                d = np.array([0.0, 0.12, 0.0]); face(M, under, [a0 - d, m0 - d, m1 - d, a1 - d], -UP); face(M, under, [m0 - d, b0 - d, b1 - d, m1 - d], -UP)
    def top(M, Pf, A, B, q1, rl, yr):                                     # верх крыши: скаты к коньку длиной 2 rl вдоль A, золотой конёк
        ra, rb = Pf(-rl, 0, yr), Pf(rl, 0, yr)
        for i, (a1, m1, b1, n) in enumerate(q1):
            if i in (0, 2):                                               # длинные стороны: угол - конец конька
                g0, g1 = (ra, rb) if i == 0 else (rb, ra)
                face(M, "tile", [a1, m1, (g0 + g1) / 2, g0], n + UP); face(M, "tile", [m1, b1, g1, (g0 + g1) / 2], n + UP)
            else:
                g = rb if i == 1 else ra; face(M, "tile", [a1, m1, g], n + UP); face(M, "tile", [m1, b1, g], n + UP)
        box(M, "gold", Pf(0, 0, yr + 0.2), A, UP, B, rl + 0.4, 0.25, 0.16)
        for sg in (-1, 1): box(M, "gold", Pf(sg * (rl + 0.4), 0, yr + 0.6), A, UP, B, 0.18, 0.45, 0.16)
    def roof(M, s, t, long_t, ha, hb, ye, yr, over, lift):                # крыша малого здания: свес с приподнятыми углами и конёк
        A, B = (V, U) if long_t else (U, V)
        def Pf(x, z, y): return P(s + z, t + x, y) if long_t else P(s + x, t + z, y)
        q0 = ring(Pf, A, B, ha + over, hb + over, ye, lift); q1 = ring(Pf, A, B, ha - 0.3, hb - 0.3, ye + 0.75, 0.2)
        band(M, q0, q1, "tile", "wood"); top(M, Pf, A, B, q1, max(1.0, (ha - 0.3) - (hb - 0.3) * 0.7), yr)
    def lantern(M, s, t, y):                                              # красный фонарик на шнуре: низ на высоте y
        prism(M, "lant", s, t, y + 0.08, y + 0.4, (0.2, 0.2), (0.3, 0.3), 6, cap=False); prism(M, "lant", s, t, y + 0.4, y + 0.72, (0.3, 0.3), (0.2, 0.2), 6, cap=False)
        prism(M, "gold", s, t, y, y + 0.08, (0.2, 0.2), (0.2, 0.2), 6, cap=False, bottom=True); prism(M, "gold", s, t, y + 0.72, y + 0.8, (0.2, 0.2), (0.2, 0.2), 6)
        blk(M, "gold", s - 0.02, s + 0.02, t - 0.02, t + 0.02, y + 0.8, y + 1.25, "+y-y")

    # ================================================================ главный зал 大雄宝殿 (модель cq_b<номер>)
    HB = int(round(BASE * S * 100)); floor = [(R(-a, a, -b, b), HB)]                 # пол двора - земля (плиты на 3 см выше), площадка зала - 1,8 м
    blk(hm, "stone", -a, a, -b, b, 0.0, BASE)                             # площадка
    SW = 4.0                                                              # лестница: шесть ступеней по 0,3 м (в игре), полуширина 6 м; пол на ней - ровный скат (ramp)
    ramp = dict(o=(float(c2[0]), float(c2[1])), u=(float(u[0]), float(u[1])), v=(float(v[0]), float(v[1])), sw=SW * S, t0=b * S, t1=(b + 1.5) * S, h0=HB, h1=9)
    for k in range(6):
        y = BASE - 0.2 * (k + 1); blk(hm, "stone2" if k % 2 == 0 else "stone", -SW, SW, b + 0.25 * k, b + 0.25 * (k + 1), 0.0, max(y, YARD_Y), "-y-z")
    for sg in (-1, 1):                                                    # щёки лестницы
        s0, s1 = sorted((sg * SW, sg * (SW + 0.6))); blk(hm, "stone", s0, s1, b, b + 1.5, 0.0, BASE); blk(hm, "white", s0 + 0.08, s1 - 0.08, b + 0.95, b + 1.4, BASE, BASE + 1.0)
        walls.append(R(s0, s1, b, b + 1.5))
    def rail(s0, s1, t0, t1):                                             # каменное ограждение площадки: плита и столбики
        blk(hm, "white", s0, s1, t0, t1, BASE, BASE + 0.8); walls.append(R(s0, s1, t0, t1))
        along_s = abs(s1 - s0) > abs(t1 - t0); L = abs(s1 - s0) if along_s else abs(t1 - t0); n = max(1, int(round(L / 2.3)))
        for i in range(n + 1):
            q = i / n; ps, pt = (s0 + (s1 - s0) * q, (t0 + t1) / 2) if along_s else ((s0 + s1) / 2, t0 + (t1 - t0) * q)
            blk(hm, "white", ps - 0.16, ps + 0.16, pt - 0.16, pt + 0.16, BASE, BASE + 1.05)
    rail(-a, a, -b, -b + 0.24); rail(-a, -a + 0.24, -b, b); rail(a - 0.24, a, -b, b); rail(-a, -SW, b - 0.24, b); rail(SW, a, b - 0.24, b)
    # столбы галереи, расписная балка над ними
    ca, cb = a - 1.0, b - 1.0; na, nb = max(2, int(round(2 * ca / 4.2))), max(2, int(round(2 * cb / 4.2))); pts = []
    for i in range(na + 1): s = -ca + 2 * ca * i / na; pts += [(s, -cb), (s, cb)]
    for i in range(1, nb): t = -cb + 2 * cb * i / nb; pts += [(-ca, t), (ca, t)]
    for s, t in pts:
        blk(hm, "verm", s - 0.28, s + 0.28, t - 0.28, t + 0.28, BASE + 0.25, COL_TOP, "+y-y"); blk(hm, "stone", s - 0.4, s + 0.4, t - 0.4, t + 0.4, BASE, BASE + 0.25); C(s, t, 0.34)
    for sg in (-1, 1):
        blk(hm, "teal", -ca - 0.3, ca + 0.3, sg * cb - 0.3, sg * cb + 0.3, COL_TOP, COL_TOP + 0.6, ""); blk(hm, "teal", sg * ca - 0.3, sg * ca + 0.3, -cb + 0.3, cb - 0.3, COL_TOP, COL_TOP + 0.6, "+z-z")
        blk(hm, "gold", -ca - 0.32, ca + 0.32, sg * (cb + 0.3), sg * (cb + 0.32), COL_TOP + 0.24, COL_TOP + 0.36, "")
    # стены зала (двусторонние), дверь посередине фасада
    wa, wb = a - 3.2, b - 3.2; TW, DH, WT = 0.4, 1.8, COL_TOP + 0.6
    def wseg(s0, s1, t0, t1, y0=BASE, skip="+y-y"): blk(hm, "cream", s0, s1, t0, t1, y0, WT, skip); (walls.append(R(s0, s1, t0, t1)) if y0 == BASE else None)
    wseg(-wa, wa, -wb, -wb + TW); wseg(-wa, -wa + TW, -wb + TW, wb - TW); wseg(wa - TW, wa, -wb + TW, wb - TW)
    wseg(-wa, -DH, wb - TW, wb); wseg(DH, wa, wb - TW, wb); wseg(-DH, DH, wb - TW, wb, BASE + 3.6, "+y")
    for sg in (-1, 1):
        s0, s1 = sorted((sg * DH, sg * (DH + 1.7))); blk(hm, "verm", s0, s1, wb, wb + 0.08, BASE + 0.05, BASE + 3.6, "-z")          # створки распахнуты к стене
        blk(hm, "gold", sg * (DH + 0.25) - 0.06, sg * (DH + 0.25) + 0.06, wb + 0.08, wb + 0.14, BASE + 1.6, BASE + 2.0, "-z")
        s0, s1 = sorted((sg * 5.2, sg * 7.6)); blk(hm, "wood", s0, s1, wb, wb + 0.05, BASE + 1.3, BASE + 3.3, "-z")                  # окна-решётки
        blk(hm, "wood", sg * wa, sg * (wa + 0.05), -min(2.6, wb - 1.0), min(2.6, wb - 1.0), BASE + 1.3, BASE + 3.3, "+y-y")
        blk(hm, "verm", sg * DH - 0.12, sg * DH + 0.12, wb - TW - 0.02, wb + 0.02, BASE, BASE + 3.6, "+y-y")                          # дверная рама
    blk(hm, "verm", -DH - 0.12, DH + 0.12, wb - TW - 0.02, wb + 0.02, BASE + 3.6, BASE + 3.84, "")
    # пол и потолок внутри, потолок галереи (иначе изнутри крыша прозрачна), ковёр к алтарю
    face(hm, "pave", [P(-wa + TW, -wb + TW, BASE + 0.012), P(wa - TW, -wb + TW, BASE + 0.012), P(wa - TW, wb, BASE + 0.012), P(-wa + TW, wb, BASE + 0.012)], UP)
    face(hm, "carpet", [P(-1.3, 2.4, BASE + 0.024), P(1.3, 2.4, BASE + 0.024), P(1.3, wb - TW, BASE + 0.024), P(-1.3, wb - TW, BASE + 0.024)], UP)
    face(hm, "ceil", [P(-a + 0.7, -b + 0.7, WT + 0.02), P(a - 0.7, -b + 0.7, WT + 0.02), P(a - 0.7, b - 0.7, WT + 0.02), P(-a + 0.7, b - 0.7, WT + 0.02)], -UP)
    for t in (-4.2, 0.0, 4.2): blk(hm, "wood", -wa + TW, wa - TW, t - 0.2, t + 0.2, WT - 0.45, WT + 0.01, "+y")                       # балки потолка
    for s in (-5.2, 5.2):
        for t in (-3.6, 3.2): blk(hm, "verm", s - 0.3, s + 0.3, t - 0.3, t + 0.3, BASE, WT - 0.4, "+y-y"); C(s, t, 0.36)
    # статуя Будды на лотосе (общий вид, не копия настоящей): основание, лотос, ноги, торс, голова, нимб
    bt = -2.0; y = BASE
    prism(hm, "stone", 0, bt, y, y + 0.5, (2.3, 2.0), (2.3, 2.0)); prism(hm, "lotus", 0, bt, y + 0.5, y + 1.0, (1.7, 1.45), (2.1, 1.8)); prism(hm, "gold", 0, bt, y + 1.0, y + 1.1, (1.9, 1.6), (1.9, 1.6))
    prism(hm, "gold", 0, bt + 0.1, y + 1.1, y + 1.75, (1.55, 1.0), (1.3, 0.85)); prism(hm, "gold", 0, bt, y + 1.75, y + 3.05, (0.95, 0.62), (0.8, 0.5))
    prism(hm, "gold", 0, bt, y + 3.05, y + 3.2, (0.8, 0.5), (0.3, 0.3), cap=False); prism(hm, "gold", 0, bt, y + 3.2, y + 3.78, (0.4, 0.4), (0.42, 0.42), cap=False)
    prism(hm, "board", 0, bt, y + 3.78, y + 4.0, (0.44, 0.44), (0.36, 0.36)); prism(hm, "board", 0, bt, y + 4.0, y + 4.22, (0.2, 0.2), (0.14, 0.14))
    for sg in (-1, 1):
        s0, s1 = sorted((sg * 0.8, sg * 1.2)); blk(hm, "gold", s0, s1, bt - 0.22, bt + 0.24, y + 2.05, y + 2.95, "-y")
        s0, s1 = sorted((sg * 0.2, sg * 1.15)); blk(hm, "gold", s0, s1, bt + 0.3, bt + 0.72, y + 1.75, y + 2.06, "-y")
    blk(hm, "gold", -0.34, 0.34, bt + 0.6, bt + 0.95, y + 1.75, y + 1.98, "-y")
    ang = [2 * math.pi * (k + 0.5) / 10 for k in range(10)]
    face(hm, "gold", [P(1.6 * math.cos(q), bt - 0.8, y + 3.35 + 1.6 * math.sin(q)) for q in ang], V); face(hm, "verm", [P(1.2 * math.cos(q), bt - 0.78, y + 3.35 + 1.2 * math.sin(q)) for q in ang], V)
    blk(hm, "verm", -4.2, 4.2, -wb + TW, -wb + TW + 0.04, BASE, WT - 0.5, "-z+y-y"); blk(hm, "gold", -4.3, 4.3, -wb + TW, -wb + TW + 0.03, WT - 0.5, WT - 0.38, "-z")   # завеса за статуей
    C(0, bt, 2.4)
    # шаг 5.78: алтарь и убранство зала - готовые модели (Poly Haven, CC0): стол, латунные вазы и лампы, ширмы, кресла с чайным столиком, табуреты, фонари, вазы
    TY = BASE + 1.2 / S
    put(hm, "table", 0, 1.5, BASE, size=(5.4, 1.2, 1.2)); walls.append(R(-1.8, 1.8, 1.1, 1.9))
    for sg in (-1, 1):
        put(hm, "vase1", sg * 1.45, 1.5, TY, h=0.95, rot=sg * 0.7); put(hm, "diya", sg * 0.75, 1.5, TY, h=0.7); put(hm, "vase3", sg * 0.3, 1.62, TY, h=0.42, rot=sg * 1.9)
        put(hm, "urn", sg * 3.3, bt + 0.4, BASE, h=1.7, rot=sg * 1.1); C(sg * 3.3, bt + 0.4, 0.42)
        put(hm, "screen", sg * (wa - TW - 0.25), -2.4, BASE, h=3.3, rot=sg * math.pi / 2); put(hm, "screen", sg * (wa - TW - 0.25), 0.4, BASE, h=3.3, rot=sg * math.pi / 2)
        walls.append(R(*sorted((sg * (wa - TW - 0.5), sg * (wa - TW))), -4.0, 2.0))
        put(hm, "wlamp", sg * 2.6, wb - TW - 0.6, BASE, h=1.5); C(sg * 2.6, wb - TW - 0.6, 0.25)
        for q in (-0.75, 0.75): put(hm, "stool", sg * 1.6 + q, 3.3, BASE, h=0.5); C(sg * 1.6 + q, 3.3, 0.2)
    put(hm, "chair", -wa + TW + 1.0, 4.9, BASE, h=1.45, rot=math.pi / 2); put(hm, "chair", -wa + TW + 1.0, 6.9, BASE, h=1.45, rot=math.pi / 2)
    put(hm, "tea", -wa + TW + 1.0, 5.9, BASE, h=0.6); walls.append(R(-wa + TW, -wa + TW + 1.45, 4.3, 7.5))
    prism(hm, "bronze", 0, 1.38, TY, TY + 0.2, (0.2, 0.16), (0.3, 0.24)); face(hm, "ash", [P(0.28 * math.cos(q), 1.38 + 0.22 * math.sin(q), TY + 0.19) for q in ang], UP)
    for s_ in (-1.05, 1.05):                                              # свечи
        blk(hm, "verm", s_ - 0.03, s_ + 0.03, 1.36, 1.42, TY, TY + 0.3, "-y"); prism(hm, "flame", s_, 1.39, TY + 0.3, TY + 0.42, (0.04, 0.04), (0.0, 0.0), 4, cap=False)
    # нижняя крыша: вогнутый скат, углы приподняты; верхний ярус стен и верхняя крыша с коньком
    r0, r1, r2 = ring(P, U, V, a + 1.2, b + 1.2, EAVE1, 0.9), ring(P, U, V, a - 1.4, b - 1.4, EAVE1 + 0.85, 0.3), ring(P, U, V, a - 3.6, b - 3.6, DRUM0, 0.0)
    band(hm, r0, r1, "tile", "wood"); band(hm, r1, r2, "tile")
    da, db = a - 3.6, b - 3.6
    blk(hm, "verm", -da, da, -db, db, DRUM0 - 0.2, DRUM1 + 0.2, "+y-y"); blk(hm, "teal", -da - 0.03, da + 0.03, -db - 0.03, db + 0.03, DRUM1 - 0.5, DRUM1 + 0.2, "+y-y")
    q0, q1 = ring(P, U, V, da + 1.4, db + 1.4, EAVE2, 0.8), ring(P, U, V, da - 0.6, db - 0.6, EAVE2 + 1.0, 0.25)
    band(hm, q0, q1, "tile", "wood"); top(hm, P, U, V, q1, max(1.5, (da - 0.6) - (db - 0.6) * 0.7), RIDGE)
    box(hm, "gold", P(0, 0, RIDGE + 0.95), U, UP, V, 0.28, 0.6, 0.28)
    # доска «大雄宝殿» над входом и фонарики в пролётах галереи
    hm.poly("lh", [P(-2.0, cb + 0.34, COL_TOP - 1.05), P(2.0, cb + 0.34, COL_TOP - 1.05), P(2.0, cb + 0.34, COL_TOP - 0.05), P(-2.0, cb + 0.34, COL_TOP - 0.05)], [(0.0, 1.0), (1.0, 1.0), (1.0, 0.75), (0.0, 0.75)], V)
    face(hm, "wood", [P(-2.0, cb + 0.33, COL_TOP - 1.05), P(2.0, cb + 0.33, COL_TOP - 1.05), P(2.0, cb + 0.33, COL_TOP - 0.05), P(-2.0, cb + 0.33, COL_TOP - 0.05)], -V)
    bay = 2 * ca / na
    for i in range(na):
        s = -ca + bay * (i + 0.5)
        if abs(s) > 1.0: lantern(hm, s, cb + 0.05, COL_TOP - 1.25)

    # ================================================================ двор (модель cq_luohan); шаг 5.78 - новая планировка
    s0, s1, t0, t1 = YARD; Yg = YARD_Y; GH, GD = 6.0, 2.5                 # ворота: полуширина и полуглубина
    def pave(mat, sa, sb, ta, tb, y=Yg, step=3.0):                        # каменные плиты: текстура тротуара города
        q = [P(sa, ta, y), P(sb, ta, y), P(sb, tb, y), P(sa, tb, y)]; cm.poly(mat, q, [(p[0] / step, p[2] / step) for p in q], UP)
    def flat(c, sa, sb, ta, tb, y): face(cm, c, [P(sa, ta, y), P(sb, ta, y), P(sb, tb, y), P(sa, tb, y)], UP)
    pave("lh_pave", s0, s1, t0, t1); flat("stone2", -1.6, 1.6, b + 1.5, t1 - GD, Yg + 0.008)                     # дорожка от ворот к залу
    def lawn(sa, sb, ta, tb):                                             # газон с низким каменным бортом
        pave("lh_grass", sa, sb, ta, tb, Yg + 0.03, 3.0)
        for q in ((sa - 0.12, sb + 0.12, ta - 0.12, ta), (sa - 0.12, sb + 0.12, tb, tb + 0.12), (sa - 0.12, sa, ta, tb), (sb, sb + 0.12, ta, tb)): blk(cm, "stone", q[0], q[1], q[2], q[3], Yg, 0.12)
    def planter(s, t, r=0.9):                                             # каменная лунка под дерево
        for q in ((s - r, s + r, t - r, t - r + 0.15), (s - r, s + r, t + r - 0.15, t + r), (s - r, s - r + 0.15, t - r + 0.15, t + r - 0.15), (s + r - 0.15, s + r, t - r + 0.15, t + r - 0.15)):
            blk(cm, "stone", q[0], q[1], q[2], q[3], 0.0, 0.3)
        flat("green", s - r + 0.15, s + r - 0.15, t - r + 0.15, t + r - 0.15, 0.2)
    def potted(s, t, h=0.95):                                             # глиняный горшок (готовая модель) с подстриженным кустом
        put(cm, "pot", s, t, Yg, h=h); hp = h / S; prism(cm, "green", s, t, Yg + hp * 0.85, Yg + hp * 1.5, (hp * 0.5, hp * 0.5), (hp * 0.62, hp * 0.62), 6, cap=False)
        prism(cm, "green", s, t, Yg + hp * 1.5, Yg + hp * 2.0, (hp * 0.62, hp * 0.62), (hp * 0.3, hp * 0.3), 6); C(s, t, hp * 0.6)
    def pavilion(s, t, kind):                                             # колокольня / барабанная башня: площадка, четыре столба, крыша
        blk(cm, "stone", s - 2.3, s + 2.3, t - 2.3, t + 2.3, 0.0, 0.3)
        for ds in (-1.8, 1.8):
            for dt in (-1.8, 1.8): blk(cm, "verm", s + ds - 0.2, s + ds + 0.2, t + dt - 0.2, t + dt + 0.2, 0.3, 3.3, "+y-y"); C(s + ds, t + dt, 0.28)
        blk(cm, "teal", s - 2.1, s + 2.1, t - 2.1, t + 2.1, 3.3, 3.75, ""); blk(cm, "wood", s - 1.9, s + 1.9, t - 1.9, t + 1.9, 3.75, 4.3, "+y-y")
        roof(cm, s, t, False, 2.2, 2.2, 3.75, 5.6, 0.8, 0.5)
        if kind == "bell":
            prism(cm, "bronze", s, t, 1.0, 2.3, (0.72, 0.72), (0.55, 0.55), 10, cap=False, bottom=True); prism(cm, "bronze", s, t, 2.3, 2.6, (0.55, 0.55), (0.16, 0.16), 10)
            prism(cm, "gold", s, t, 1.0, 1.12, (0.75, 0.75), (0.75, 0.75), 10, cap=False); blk(cm, "wood", s - 0.06, s + 0.06, t - 0.06, t + 0.06, 2.6, 3.3, "+y-y")
            blk(cm, "wood", s + 0.9, s + 1.9, t - 0.07, t + 0.07, 1.5, 1.64, "")                                      # било на шнурах
        else:
            for ds in (-0.55, 0.55): blk(cm, "wood", s + ds - 0.07, s + ds + 0.07, t - 0.6, t + 0.6, 0.3, 1.0, "-y")
            prism(cm, "verm", s, t, 1.0, 2.2, (0.85, 0.85), (0.85, 0.85), 12, cap=False, bottom=True); prism(cm, "cream", s, t, 2.2, 2.24, (0.85, 0.85), (0.8, 0.8), 12)
            prism(cm, "gold", s, t, 1.05, 1.15, (0.87, 0.87), (0.87, 0.87), 12, cap=False); prism(cm, "gold", s, t, 2.05, 2.15, (0.87, 0.87), (0.87, 0.87), 12, cap=False)
        C(s, t, 0.95)
    def pwall(sa, sb, ta, tb):                                            # жёлтая стена с черепичным гребнем
        along_s = abs(sb - sa) > abs(tb - ta)
        if along_s: tm = (ta + tb) / 2; qa, qb, qc, qd = (sa, tm - 0.25), (sb, tm + 0.25), (sa, tm - 0.32), (sb, tm + 0.32)
        else: sm = (sa + sb) / 2; qa, qb, qc, qd = (sm - 0.25, ta), (sm + 0.25, tb), (sm - 0.32, ta), (sm + 0.32, tb)
        blk(cm, "ochre", qa[0], qb[0], qa[1], qb[1], 0.5, 2.8, "+y-y"); blk(cm, "stone2", qc[0], qd[0], qc[1], qd[1], 0.0, 0.5)
        if along_s:
            e = [P(sa, tm - 0.6, 2.75), P(sb, tm - 0.6, 2.75), P(sb, tm, 3.25), P(sa, tm, 3.25), P(sa, tm + 0.6, 2.75), P(sb, tm + 0.6, 2.75)]
            face(cm, "tile", [e[0], e[1], e[2], e[3]], -V + UP); face(cm, "tile", [e[3], e[2], e[5], e[4]], V + UP); face(cm, "tile", [e[0], e[3], e[4]], -U); face(cm, "tile", [e[1], e[5], e[2]], U)
            face(cm, "wood", [e[0], e[1], e[5], e[4]], -UP); walls.append(R(sa, sb, tm - 0.32, tm + 0.32))
        else:
            e = [P(sm - 0.6, ta, 2.75), P(sm - 0.6, tb, 2.75), P(sm, tb, 3.25), P(sm, ta, 3.25), P(sm + 0.6, ta, 2.75), P(sm + 0.6, tb, 2.75)]
            face(cm, "tile", [e[0], e[1], e[2], e[3]], -U + UP); face(cm, "tile", [e[3], e[2], e[5], e[4]], U + UP); face(cm, "tile", [e[0], e[3], e[4]], -V); face(cm, "tile", [e[1], e[5], e[2]], V)
            face(cm, "wood", [e[0], e[1], e[5], e[4]], -UP); walls.append(R(sm - 0.32, sm + 0.32, ta, tb))
    pwall(s0, s1, t0, t0); pwall(s0, s0, t0, t1); pwall(s1, s1, t0, t1); pwall(s0, -GH, t1, t1); pwall(GH, s1, t1, t1)
    # ---- ворота 山门: три пролёта, средний открыт
    for s in (-5.7, -1.9, 1.9, 5.7):
        for t in (t1 - GD + 0.25, t1 + GD - 0.25): blk(cm, "verm", s - 0.25, s + 0.25, t - 0.25, t + 0.25, 0.0, 4.4, "+y-y")
    for sg in (-1, 1):
        sa, sb = sorted((sg * 1.9, sg * 5.7)); blk(cm, "ochre", sa, sb, t1 - GD + 0.35, t1 + GD - 0.35, 0.5, 4.4, "+y-y"); blk(cm, "stone2", sa, sb, t1 - GD + 0.28, t1 + GD - 0.28, 0.0, 0.5)
        for tt, nv in ((t1 + GD - 0.33, V), (t1 - GD + 0.33, -V)):       # круглые окна
            face(cm, "wood", [P(sg * 3.8 + 0.95 * math.cos(q), tt, 2.5 + 0.95 * math.sin(q)) for q in ang], nv)
            face(cm, "board", [P(sg * 3.8 + 0.78 * math.cos(q), tt + 0.012 * (1 if nv is V else -1), 2.5 + 0.78 * math.sin(q)) for q in ang], nv)
        walls.append(R(sg * 1.65, sg * GH, t1 - GD, t1 + GD) if sg > 0 else R(-GH, -1.65, t1 - GD, t1 + GD))
        sa, sb = sorted((sg * 1.56, sg * 1.64)); blk(cm, "verm", sa, sb, t1 - GD + 0.3, t1 - 0.5, 0.06, 3.7, "-y")                       # створки ворот распахнуты внутрь
        for yy in (1.0, 1.9, 2.8): blk(cm, "gold", sg * 1.52, sg * 1.56, t1 - GD + 0.5, t1 - 0.7, yy, yy + 0.07, "+y-y") if sg > 0 else blk(cm, "gold", -1.56, -1.52, t1 - GD + 0.5, t1 - 0.7, yy, yy + 0.07, "+y-y")
        lantern(cm, sg * 3.8, t1 + GD + 0.75, 3.05)
        # каменные львы у ворот (общий вид)
        ls, lt = sg * 4.0, t1 + GD + 2.1
        blk(cm, "stone", ls - 0.55, ls + 0.55, lt - 0.8, lt + 0.8, 0.0, 0.9); prism(cm, "white", ls, lt - 0.1, 0.9, 1.75, (0.42, 0.62), (0.34, 0.4))
        blk(cm, "white", ls - 0.36, ls + 0.36, lt + 0.02, lt + 0.62, 1.55, 2.25, "-y"); blk(cm, "white", ls - 0.2, ls + 0.2, lt + 0.62, lt + 0.8, 1.6, 1.95, "-y-z")
        for q in (-0.26, 0.26): blk(cm, "white", ls + q - 0.1, ls + q + 0.1, lt + 0.3, lt + 0.62, 0.9, 1.6, "-y")
        C(ls, lt, 0.95)
    blk(cm, "teal", -GH, GH, t1 - GD, t1 + GD, 4.4, 5.0, ""); blk(cm, "gold", -GH - 0.02, GH + 0.02, t1 - GD - 0.02, t1 + GD + 0.02, 4.62, 4.74, "+y-y")
    blk(cm, "wood", -GH + 0.25, GH - 0.25, t1 - GD + 0.25, t1 + GD - 0.25, 5.0, 5.68, "+y-y")                        # заполнение под крышей: иначе в щель видно небо
    roof(cm, 0.0, t1, False, GH, GD, 5.0, 7.5, 1.3, 0.7)
    cm.poly("lh", [P(-1.7, t1 + GD + 0.05, 4.3), P(1.7, t1 + GD + 0.05, 4.3), P(1.7, t1 + GD + 0.05, 5.15), P(-1.7, t1 + GD + 0.05, 5.15)], [(0.0, 0.75), (1.0, 0.75), (1.0, 0.5), (0.0, 0.5)], V)
    face(cm, "wood", [P(-1.7, t1 + GD + 0.04, 4.3), P(1.7, t1 + GD + 0.04, 4.3), P(1.7, t1 + GD + 0.04, 5.15), P(-1.7, t1 + GD + 0.04, 5.15)], -V)
    # ---- курильница посреди двора: готовая модель (бронзовая «гора» бошаньлу, Smithsonian) на каменном основании, перед ней - лоток для благовоний
    bs, bq = 0.0, 20.5
    prism(cm, "stone", bs, bq, Yg, 0.45, (1.5, 1.5), (1.35, 1.35)); prism(cm, "stone2", bs, bq, 0.45, 0.6, (1.0, 1.0), (0.9, 0.9)); put(cm, "censer", bs, bq, 0.6, h=3.0); C(bs, bq, 1.55)
    blk(cm, "bronze", bs - 1.2, bs + 1.2, bq + 2.2, bq + 2.7, 0.55, 0.8, ""); flat("ash", bs - 1.14, bs + 1.14, bq + 2.26, bq + 2.64, 0.805)
    for ds in (-1.05, 1.05): blk(cm, "bronze", bs + ds - 0.07, bs + ds + 0.07, bq + 2.3, bq + 2.6, Yg, 0.55, "+y-y")
    for k, ds in enumerate((-0.8, -0.45, -0.1, 0.3, 0.62, 0.9)):
        dt = 2.36 + 0.06 * (k % 3); blk(cm, "verm", bs + ds - 0.02, bs + ds + 0.02, bq + dt - 0.02, bq + dt + 0.02, 0.8, 1.25, "-y+y"); blk(cm, "flame", bs + ds - 0.03, bs + ds + 0.03, bq + dt - 0.03, bq + dt + 0.03, 1.25, 1.3, "-y")
    walls.append(R(bs - 1.2, bs + 1.2, bq + 2.2, bq + 2.7))
    # ---- каменные фонари вдоль дорожки
    for ls, lt in ((-4.6, 16.2), (4.6, 16.2), (-4.6, 25.6), (4.6, 25.6)):
        blk(cm, "stone", ls - 0.32, ls + 0.32, lt - 0.32, lt + 0.32, Yg, 0.35); blk(cm, "stone", ls - 0.13, ls + 0.13, lt - 0.13, lt + 0.13, 0.35, 1.3, "+y-y")
        blk(cm, "stone", ls - 0.3, ls + 0.3, lt - 0.3, lt + 0.3, 1.3, 1.4, ""); blk(cm, "lamp", ls - 0.2, ls + 0.2, lt - 0.2, lt + 0.2, 1.4, 1.8, "+y-y")
        prism(cm, "stone2", ls, lt, 1.8, 2.15, (0.48, 0.48), (0.0, 0.0), 4, cap=False, bottom=True); C(ls, lt, 0.45)
    # ---- два боковых зала: площадка, галерея к двору, стены, крыша
    for sg in (-1, 1):
        si, so, ta, tb = sg * 16.6, sg * 23.4, 14.6, 27.6; lo, hi = sorted((si, so)); tm = (ta + tb) / 2
        blk(cm, "stone", lo, hi, ta, tb, 0.0, 0.5); walls.append(R(lo, hi, ta, tb))
        wi, wo = sorted((sg * 18.0, sg * 23.0)); blk(cm, "cream", wi, wo, ta + 0.4, tb - 0.4, 0.5, 4.4, "+y-y")
        for k in range(5):
            t = ta + 0.45 + (tb - ta - 0.9) * k / 4; blk(cm, "verm", sg * 17.05 - 0.2, sg * 17.05 + 0.2, t - 0.2, t + 0.2, 0.5, 4.4, "+y-y")
            if k in (0, 3): lantern(cm, sg * 17.05, t + (tb - ta - 0.9) / 8, 3.0)
        blk(cm, "teal", lo, hi, ta, tb, 4.4, 4.9, "")
        f0, f1 = sorted((sg * 18.0 - sg * 0.04, sg * 18.0))
        blk(cm, "verm", f0, f1, tm - 1.4, tm + 1.4, 0.55, 3.5, "+y-y")           # дверь и окна-решётки на фасаде к двору
        for tq in (tm - 4.3, tm + 4.3): blk(cm, "wood", f0, f1, tq - 1.0, tq + 1.0, 1.5, 3.3, "+y-y")
        blk(cm, "wood", lo + 0.25, hi - 0.25, ta + 0.25, tb - 0.25, 4.9, 5.58, "+y-y")
        roof(cm, sg * 20.0, tm, True, (tb - ta) / 2, 3.4, 4.9, 7.4, 0.7, 0.6)
        # деревья в лунках, скамейки и горшки перед боковым залом
        for tt in (15.8, 26.2): planter(sg * 11.0, tt); prop("tree", sg * 11.0, tt, sc=1.05); C(sg * 11.0, tt, 0.35)
        prop("bench", sg * 12.6, 21.0, (-sg, 0.0)); walls.append(R(min(sg * 12.2, sg * 13.0), max(sg * 12.2, sg * 13.0), 20.2, 21.8))
        for tt in (14.2, 27.8): potted(sg * 2.6, tt)
        put(cm, "urn", sg * 5.6, b + 1.9, Yg, h=1.9, rot=sg * 0.8); C(sg * 5.6, b + 1.9, 0.5)
    # ---- сады по сторонам зала: слева - пруд с лотосами, камни (готовая модель), бамбук и колокольня; справа - каменный Будда (Smithsonian), вазы, стела и барабанная башня
    for sg in (-1, 1):
        lawn(sg * 14.2 if sg > 0 else -23.3, 23.3 if sg > 0 else -14.2, -12.6, 1.6)
        for tt in (-12.9,): [prop("bamboo", sg * q, tt) for q in (14.5, 17.5, 20.5, 23.0)]
        pavilion(sg * 18.6, 7.4, "bell" if sg < 0 else "drum")
    for q in (-9.0, -4.5, 0.0, 4.5, 9.0): prop("bamboo", q, -13.0)
    ps, pt = -18.7, -5.4; an = [2 * math.pi * (k + 0.5) / 12 for k in range(12)]                                       # пруд
    prism(cm, "stone", ps, pt, Yg, 0.34, (3.4, 2.7), (3.3, 2.6), 12, cap=False); face(cm, "stone", [P(ps + 3.3 * math.cos(q), pt + 2.6 * math.sin(q), 0.34) for q in an], UP)
    face(cm, "teal", [P(ps + 3.0 * math.cos(q), pt + 2.3 * math.sin(q), 0.345) for q in an], UP)
    for ds, dt, r in ((-1.4, 0.5, 0.42), (0.6, -0.9, 0.5), (1.5, 0.8, 0.36), (-0.3, 1.2, 0.3), (-1.7, -0.9, 0.3)):
        prism(cm, "green", ps + ds, pt + dt, 0.35, 0.37, (r, r), (r, r), 7); prism(cm, "lotus", ps + ds + r * 0.3, pt + dt, 0.37, 0.52, (0.06, 0.06), (0.16, 0.16), 5)
    walls.append([tp(ps + 3.4 * math.cos(q), pt + 2.7 * math.sin(q)) for q in an])
    for rs, rt, rh, rr in ((-21.9, -9.6, 3.2, 0.6), (-15.6, -9.9, 2.0, 2.1), (-22.3, -1.2, 1.5, 4.0), (-16.0, -1.0, 1.0, 5.2)):
        put(cm, "rock", rs, rt, Yg, h=rh, rot=rr); C(rs, rt, rh * 0.42 / S)
    prop("tree", -22.2, -5.4, sc=0.9); C(-22.2, -5.4, 0.3)
    cs, ct = 18.7, -6.0                                                    # каменный Будда на постаменте, по сторонам - вазы
    blk(cm, "stone", cs - 1.3, cs + 1.3, ct - 1.1, ct + 1.1, Yg, 0.35); blk(cm, "stone2", cs - 1.0, cs + 1.0, ct - 0.85, ct + 0.85, 0.35, 0.8); put(cm, "cosmic", cs, ct, 0.8, h=4.2); walls.append(R(cs - 1.3, cs + 1.3, ct - 1.1, ct + 1.1))
    for ds in (-2.6, 2.6): put(cm, "urn", cs + ds, ct + 0.6, Yg, h=1.5, rot=ds); C(cs + ds, ct + 0.6, 0.4)
    blk(cm, "stone", 22.0, 23.2, -10.6, -10.0, Yg, 0.3); blk(cm, "stone2", 22.1, 23.1, -10.5, -10.1, 0.3, 2.4); walls.append(R(22.0, 23.2, -10.6, -10.0))     # стела
    prop("tree", 15.4, -10.6, sc=0.9); C(15.4, -10.6, 0.3); prop("bench", 18.7, -1.2, (0.0, -1.0)); walls.append(R(17.9, 19.5, -1.6, -0.8))
    # ---- площадь перед воротами: от стены до тротуара улицы (clip - дороги и тротуары), плиты, дорожка, флагштоки, стела с названием, деревья, скамейки, столбики
    FT = t1 + 13.2; fc = Polygon(R(-23.0, 23.0, t1 + 0.34, FT))
    if clip is not None:
        fc = fc.difference(clip).buffer(-0.4).buffer(0.3); fc = max(getattr(fc, "geoms", [fc]), key=lambda g: g.area) if not fc.is_empty else fc
    fct = []
    if not fc.is_empty:
        for tr in shapely.constrained_delaunay_triangles(fc).geoms:
            q = list(tr.exterior.coords)[:3]; cm.poly("lh_pave", [np.array([x, Yg * S, z]) for x, z in q], [(x / 3.0, z / 3.0) for x, z in q], UP)
    def infc(s, t, m=1.2): return (not fc.is_empty) and fc.contains(Point(tp(s, t)).buffer(m))
    ft_ = t1 + GD
    while ft_ < FT and infc(0.0, ft_ + 0.5, 1.7): ft_ += 0.5
    flat("stone2", -1.6, 1.6, t1 + GD, ft_, Yg + 0.008)
    for sg in (-1, 1):
        if infc(sg * 9.5, t1 + 4.6):                                      # флагшток
            blk(cm, "stone", sg * 9.5 - 0.4, sg * 9.5 + 0.4, t1 + 4.2, t1 + 5.0, 0.0, 0.5); blk(cm, "ash", sg * 9.5 - 0.05, sg * 9.5 + 0.05, t1 + 4.55, t1 + 4.65, 0.5, 8.0, "-y")
            face(cm, "verm", [P(sg * 9.5 + 0.05, t1 + 4.6, 6.4), P(sg * 9.5 + 1.75, t1 + 4.6, 6.4), P(sg * 9.5 + 1.75, t1 + 4.6, 7.8), P(sg * 9.5 + 0.05, t1 + 4.6, 7.8)], V)
            face(cm, "verm", [P(sg * 9.5 + 0.05, t1 + 4.59, 6.4), P(sg * 9.5 + 1.75, t1 + 4.59, 6.4), P(sg * 9.5 + 1.75, t1 + 4.59, 7.8), P(sg * 9.5 + 0.05, t1 + 4.59, 7.8)], -V); C(sg * 9.5, t1 + 4.6, 0.45)
        for ss, tt in ((sg * 14.0, t1 + 4.2), (sg * 20.0, t1 + 4.2), (sg * 14.0, t1 + 9.4), (sg * 20.0, t1 + 9.4)):
            if infc(ss, tt): planter(ss, tt); prop("tree", ss, tt, sc=1.0); C(ss, tt, 0.35)
        if infc(sg * 17.0, t1 + 6.8): prop("bench", sg * 17.0, t1 + 6.8, (0.0, 1.0)); walls.append(R(sg * 17.0 - 0.8, sg * 17.0 + 0.8, t1 + 6.4, t1 + 7.2))
        if infc(sg * 7.0, t1 + GD + 0.9, 0.5): potted(sg * 7.0, t1 + GD + 0.9, 1.1)
    if infc(11.0, t1 + 8.2):                                              # стела с названием монастыря
        blk(cm, "stone", 9.2, 12.8, t1 + 7.8, t1 + 8.6, 0.0, 0.45); blk(cm, "stone2", 9.5, 12.5, t1 + 8.0, t1 + 8.4, 0.45, 1.75)
        cm.poly("lh", [P(9.7, t1 + 8.41, 0.72), P(12.3, t1 + 8.41, 0.72), P(12.3, t1 + 8.41, 1.37), P(9.7, t1 + 8.41, 1.37)], [(0.0, 0.75), (1.0, 0.75), (1.0, 0.5), (0.0, 0.5)], V)
        walls.append(R(9.2, 12.8, t1 + 7.8, t1 + 8.6))
    if infc(-11.0, t1 + 8.2): put(cm, "rock", -11.0, t1 + 8.2, Yg, h=2.4, rot=1.3); C(-11.0, t1 + 8.2, 0.9)
    q_ = -21.0
    while q_ <= 21.0:                                                     # каменные столбики у края площади
        if abs(q_) > 2.5 and infc(q_, FT - 0.9, 0.4): blk(cm, "stone", q_ - 0.14, q_ + 0.14, FT - 1.04, FT - 0.76, 0.0, 0.55); C(q_, FT - 0.9, 0.2)
        q_ += 2.0
    # ---- дорожка прохожих: от края площади через ворота вокруг курильницы; точки проверок для игры (строки Q и QW в chongqing.txt)
    def W(sa, ta, sb, tb): qa = tp(sa, ta); qb = tp(sb, tb); return (qa[0], qa[1], qb[0], qb[1], 0.6, 0.6)
    paths = [W(0.0, ft_ - 0.6, 0.0, 28.0), W(0.0, 28.0, -5.5, 21.0), W(-5.5, 21.0, 0.0, 15.2), W(0.0, 15.2, 5.5, 21.0), W(5.5, 21.0, 0.0, 28.0)]
    HR = BASE * S
    Q("gate", 0.0, t1, 0); Q("court", 0.0, 26.5, 0); Q("burner", 0.0, bq + 3.4, 0); Q("stair", 0.0, b + 0.75, 0, HR * 0.3, HR * 0.7); Q("door", 0.0, wb - 0.2, 0, HR - 0.1, HR + 0.1)
    Q("inside", 0.0, 4.5, 0, HR - 0.1, HR + 0.1); Q("gallery", a - 2.1, 0.0, 0, HR - 0.1, HR + 0.1); Q("forecourt", 0.0, t1 + GD + 2.0, 0)
    Q("buddha", 0.0, bt, 1); Q("altar", 0.0, 1.5, 1); Q("wall", s1, 10.0, 1); Q("side", 20.0, 21.0, 1); Q("rail", a - 0.12, 0.0, 1); Q("pond", ps, pt, 1); Q("censer", bs, bq, 1); Q("stone_buddha", cs, ct, 1)
    walk = [tp(*q) for q in ((0.0, t1 + GD + 3.0), (0.0, 27.0), (-4.2, bq + 0.5), (0.0, 15.0), (0.0, 5.0), (6.5, 4.0), (6.5, -6.0))]
    marks = dict(gate=tp(0.0, t1), burner=tp(bs, bq + 2.45), hall=tp(0.0, 0.0), court=tp(0.0, 26.5), front=tp(0.0, ft_))
    plot = Polygon(R(s0 - 0.4, s1 + 0.4, t0 - 0.4, t1 + GD + 0.2)).union(fc.buffer(0.0) if not fc.is_empty else Polygon())
    YC = int(round(Yg * S * 100)); floor = [(R(s0, s1, t0, t1 + GD), YC)] + ([(list(fc.exterior.coords)[:-1], YC)] if not fc.is_empty else []) + floor
    return dict(hall=hm, yard=cm, walls=walls, circles=circ, floor=floor, ramp=ramp, props=props, paths=paths, h=(RIDGE + 1.65) * S, marks=marks, tests=tests, walk=walk, hall_floor=HR,
                plot=plot, axis=(float(u[0]), float(u[1]), float(v[0]), float(v[1])))
