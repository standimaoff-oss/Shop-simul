# ShopSim, шаг 5.75. Канатная дорога 长江索道 через Янцзы (открыта в 1987 г.): две кабины ходят навстречу друг другу между станциями
# 新华路 (северный берег, в городе) и 上新街 (южный берег). Из OpenStreetMap - оси двух путей (линии 129498052 и 1499802147, 1 174 м)
# и контуры станций. Высота причалов, провис каната, вид кабины и причалов - оценка (не обмер).
#   cabin(m)                                  - кабина: начало координат - каретка на канате, ось X - вдоль пути, пол на HANG ниже каната
#   line(m, A, B, ya, yb, sag, s0, s1, off)   - канаты двух путей и два причала; A, B - концы оси в станциях (x, z), s0 / s1 - метры от A до
#                                               причалов; возвращает точки причалов
import math
import numpy as np
from cq_bridge import pal_uv
UP = np.array([0.0, 1.0, 0.0])
HANG, BODY_L, BODY_W, BODY_H = 3.6, 5.6, 2.8, 2.6          # подвес (канат - крыша), длина, ширина и высота кабины
FLOOR = HANG + BODY_H                                      # пол кабины ниже каната на столько

def col(m, c, pts, out): m.poly("pal", [np.asarray(p, float) for p in pts], pal_uv(c)[:len(pts)], np.asarray(out, float))
def obox(m, c, cen, ex, ey, ez, hx, hy, hz, skip=""):
    """Брус: центр, три единичные оси и полуразмеры по ним; skip - какие грани не нужны ('+y-y...')."""
    cen = np.asarray(cen, float); ex = np.asarray(ex, float); ey = np.asarray(ey, float); ez = np.asarray(ez, float)
    for name, n, a, b, hn, ha, hb in (("+x", ex, ey, ez, hx, hy, hz), ("-x", -ex, ey, ez, hx, hy, hz), ("+y", ey, ex, ez, hy, hx, hz),
                                      ("-y", -ey, ex, ez, hy, hx, hz), ("+z", ez, ex, ey, hz, hx, hy), ("-z", -ez, ex, ey, hz, hx, hy)):
        if name in skip: continue
        q = cen + n * hn; col(m, c, [q - a * ha - b * hb, q + a * ha - b * hb, q + a * ha + b * hb, q - a * ha + b * hb], n)
def beam(m, c, p0, p1, w, h=None):
    p0 = np.asarray(p0, float); p1 = np.asarray(p1, float); d = p1 - p0; ln = float(np.linalg.norm(d))
    if ln < 1e-6: return
    d /= ln; side = np.cross(d, UP)
    if np.linalg.norm(side) < 1e-6: side = np.array([1.0, 0.0, 0.0])
    side /= np.linalg.norm(side); obox(m, c, (p0 + p1) / 2, d, np.cross(side, d), side, ln / 2, (h or w) / 2, w / 2, skip="+x-x")

X, Y, Z = np.array([1.0, 0.0, 0.0]), UP, np.array([0.0, 0.0, 1.0])
def cabin(m):
    hl, hw = BODY_L / 2, BODY_W / 2; top, bot = -HANG, -FLOOR
    obox(m, "steel", (0, 0.05, 0), X, Y, Z, 1.3, 0.2, 0.28)                                    # каретка
    for sx in (-0.9, -0.3, 0.3, 0.9): obox(m, "black", (sx, 0.32, 0), X, Y, Z, 0.2, 0.2, 0.09)       # ролики
    beam(m, "steel", (0, -0.1, 0), (0, top + 0.9, 0), 0.26)                                    # подвес и траверса
    for sx in (-1, 1): beam(m, "steel", (0, top + 0.9, 0), (sx * (hl - 0.5), top + 0.06, 0), 0.18)
    obox(m, "white", (0, top + 0.07, 0), X, Y, Z, hl + 0.12, 0.07, hw + 0.12)                  # крыша (снизу - потолок)
    obox(m, "dark", (0, bot - 0.08, 0), X, Y, Z, hl + 0.06, 0.08, hw + 0.06)                   # пол
    sill, lint = bot + 1.02, top - 0.42                                                        # окна без стёкол: между подоконником и перемычкой
    for sz in (-1, 1):
        obox(m, "red", (0, (bot + sill) / 2, sz * hw), X, Y, Z, hl, (sill - bot) / 2, 0.035)
        obox(m, "red", (0, (lint + top) / 2, sz * hw), X, Y, Z, hl, (top - lint) / 2, 0.035)
        obox(m, "cream", (0, bot + 0.62, sz * (hw + 0.045)), X, Y, Z, hl, 0.07, 0.012, skip="+x-x")          # светлая полоса по борту
        for sx in (-hl + 0.07, -hl / 3, hl / 3, hl - 0.07): obox(m, "white", (sx, (sill + lint) / 2, sz * hw), X, Y, Z, 0.07, (lint - sill) / 2, 0.05, skip="+y-y")
        obox(m, "steel", (0, sill + 0.12, sz * (hw - 0.14)), X, Y, Z, hl - 0.1, 0.025, 0.025, skip="+x-x")     # поручень
    for sx in (-1, 1):
        obox(m, "red", (sx * hl, (bot + sill) / 2, 0), X, Y, Z, 0.035, (sill - bot) / 2, hw)
        obox(m, "red", (sx * hl, (lint + top) / 2, 0), X, Y, Z, 0.035, (top - lint) / 2, hw)
        obox(m, "white", (sx * hl, (sill + lint) / 2, 0), X, Y, Z, 0.05, (lint - sill) / 2, 0.07, skip="+y-y")
    return m

def line(m, A, B, ya, yb, sag, s0, s1, off, seg=30):
    A = np.array(A, float); B = np.array(B, float); L = float(np.linalg.norm(B - A)); t = (B - A) / L; r = np.array([-t[1], t[0]])
    t3 = np.array([t[0], 0.0, t[1]]); r3 = np.array([r[0], 0.0, r[1]])
    def W(s, o, y): q = A + t * s + r * o; return np.array([q[0], y, q[1]])
    def cy(s): u = (s - s0) / (s1 - s0); return ya + (yb - ya) * u - 4.0 * sag * u * (1.0 - u)
    for o in (-off, off):
        beam(m, "black", W(0.0, o, ya), W(s0, o, ya), 0.24); beam(m, "black", W(s1, o, yb), W(L, o, yb), 0.24)         # в станциях канат идёт ровно
        for k in range(seg):
            sa, sb = s0 + (s1 - s0) * k / seg, s0 + (s1 - s0) * (k + 1) / seg
            beam(m, "black", W(sa, o, cy(sa)), W(sb, o, cy(sb)), 0.24)
            beam(m, "dark", W(sa, o + 0.9, cy(sa) - 0.5), W(sb, o + 0.9, cy(sb) - 0.5), 0.12)                          # тяговый канат
    def dock(s, y, sgn):
        """Причал: площадка под кабинами, перила, навес над канатами, подкосы к стене станции. sgn = +1 - станция позади (меньшие s)."""
        fl = y - FLOOR - 0.16; hw_ = off + BODY_W / 2 + 2.2; a, b = s - sgn * 5.2, s + sgn * 4.4; mid = (a + b) / 2; hl_ = abs(b - a) / 2
        obox(m, "grey", W(mid, 0.0, fl - 0.2), t3, UP, r3, hl_, 0.2, hw_)
        for o in (-hw_, hw_):
            beam(m, "steel", W(a, o, fl + 1.1), W(b, o, fl + 1.1), 0.08); beam(m, "steel", W(a, o, fl + 0.55), W(b, o, fl + 0.55), 0.05)
            for k in range(5): q = a + (b - a) * k / 4; beam(m, "steel", W(q, o, fl), W(q, o, fl + 1.1), 0.07)
            beam(m, "steel", W(b, o, fl - 0.4), W(a, o, fl - 6.0), 0.3)                                                # подкос к стене
            beam(m, "steel", W(a, o, fl), W(a, o, y + 2.2), 0.3); beam(m, "steel", W(b, o, fl), W(b, o, y + 2.2), 0.22)   # стойки навеса
        obox(m, "red", W(mid, 0.0, y + 2.3), t3, UP, r3, hl_ + 0.5, 0.12, hw_ + 0.5)                                    # навес
        for o in (-off, off): obox(m, "steel", W(s, o, y + 1.4), t3, UP, r3, 1.6, 0.8, 0.5)                             # шкивы под навесом
    dock(s0, ya, 1.0); dock(s1, yb, -1.0)
    return dict(len=round(L, 1), dock_a=[round(float(v), 2) for v in (A + t * s0)], dock_b=[round(float(v), 2) for v in (A + t * s1)], ride=round(s1 - s0, 1))
