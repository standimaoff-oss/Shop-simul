# ShopSim, шаг 5.74. Вантовые мосты Чунцина: 千厮门大桥 (через Цзялин, одна башня) и 东水门大桥 (через Янцзы, две башни).
# Оба моста - «близнецы» одной постройки (2014): ванты в одной плоскости по оси, башня-веретено (ноги расходятся вокруг полотна и
# сходятся над ним), двухъярусная ферма (сверху машины, снизу метро линии 6). Ось и длина - OpenStreetMap; место башен, их высота,
# шаг вант, высота фермы и ширина полотна - оценка (не обмер). Уклона нет: в игре город плоский, полотно лежит на уровне улиц.
#   m = Mesh(); info = build(m, A, B, s0, s1, towers=[(s, высота над полотном)], water=(sa, sb), wy=уровень воды)
# s - метры вдоль оси от точки A; полотно строится от s0 до s1, ферма и ограждение - над водой (sa..sb с запасом).
import math
import numpy as np
PALN = ["white", "dark", "gold", "grey", "red", "steel", "black", "stone", "cream", "green", "soil", "brown", "glow", "neon", "amber", "roof"]
HALF, ROADW, MED, SWW = 12.0, 8.0, 1.0, 3.0          # полуширина полотна; проезжая часть одного направления; полуширина разделителя; тротуар
RY, SWY = 0.06, 0.20
TR_TOP, TR_BOT, TR_R = -0.7, -11.6, 9.4              # ферма: верхний и нижний пояс, расстояние плоскостей от оси
UP = np.array([0.0, 1.0, 0.0])
def pal_uv(name):
    k = PALN.index(name); u, v = (k % 4 + 0.5) / 4.0, (k // 4 + 0.5) / 4.0
    return [(u - 0.06, v - 0.06), (u + 0.06, v - 0.06), (u + 0.06, v + 0.06), (u - 0.06, v + 0.06)]

def build(m, A, B, s0, s1, towers, water, wy, seg=20.0):
    A = np.array(A, float); B = np.array(B, float); L = float(np.linalg.norm(B - A)); t = (B - A) / L; r = np.array([-t[1], t[0]])
    def W(s, o, y): q = A + t * s + r * o; return (float(q[0]), float(y), float(q[1]))
    t3 = np.array([t[0], 0.0, t[1]]); r3 = np.array([r[0], 0.0, r[1]])
    def col(c, pts, out): m.poly("pal", pts, pal_uv(c)[:len(pts)], out)
    def strip(mat, o0, o1, y, sa, sb, tile):
        if mat in PALN: col(mat, [W(sa, o0, y), W(sb, o0, y), W(sb, o1, y), W(sa, o1, y)], UP)
        else: m.poly(mat, [W(sa, o0, y), W(sb, o0, y), W(sb, o1, y), W(sa, o1, y)], [(o0 / tile, sa / tile), (o0 / tile, sb / tile), (o1 / tile, sb / tile), (o1 / tile, sa / tile)], UP)
    def beam(c, sa, oa, ya, sb, ob, yb, w, h):
        """Брус между двумя точками (s, o, y): сечение w (поперёк направления, в плане) x h (по высоте)."""
        p0 = np.array(W(sa, oa, ya)); p1 = np.array(W(sb, ob, yb)); d = p1 - p0; ln = float(np.linalg.norm(d))
        if ln < 1e-6: return
        d /= ln; side = np.cross(d, UP)
        if np.linalg.norm(side) < 1e-6: side = r3.copy()
        side /= np.linalg.norm(side); up2 = np.cross(side, d); a = side * (w / 2); b = up2 * (h / 2)
        for k, (u, v) in enumerate(((a, b), (b, -a), (-a, -b), (-b, a))):
            col(c, [p0 + u - v, p1 + u - v, p1 + u + v, p0 + u + v], u)
    def vbox(c, s, o, hs, ho, y0, y1, top=True):
        q = [(s - hs, o - ho), (s + hs, o - ho), (s + hs, o + ho), (s - hs, o + ho)]
        for k in range(4):
            a, b = q[k], q[(k + 1) % 4]; mid = ((a[0] + b[0]) / 2 - s) * t3 + ((a[1] + b[1]) / 2 - o) * r3
            col(c, [W(a[0], a[1], y0), W(b[0], b[1], y0), W(b[0], b[1], y1), W(a[0], a[1], y1)], mid)
        if top: col(c, [W(a[0], a[1], y1) for a in q], UP)
    wa, wb = water; n = max(1, int(round((s1 - s0) / seg)))
    # ---------------------------------------------------------------- полотно
    for k in range(n):
        sa = s0 + (s1 - s0) * k / n; sb = s0 + (s1 - s0) * (k + 1) / n
        for sg in (-1, 1):
            strip("road", sg * MED, sg * (MED + ROADW), RY, sa, sb, 3.0)
            strip("walk", sg * (MED + ROADW + 0.2), sg * HALF, SWY, sa, sb, 2.4)
            strip("curb", sg * (MED + ROADW), sg * (MED + ROADW + 0.2), SWY, sa, sb, 1.2)
            m.poly("curb", [W(sa, sg * (MED + ROADW), RY), W(sb, sg * (MED + ROADW), RY), W(sb, sg * (MED + ROADW), SWY), W(sa, sg * (MED + ROADW), SWY)],
                   [(sa / 1.2, 0), (sb / 1.2, 0), (sb / 1.2, 0.12), (sa / 1.2, 0.12)], -r3 * sg)
            strip("white", sg * (MED + 0.25), sg * (MED + 0.40), RY + 0.012, sa, sb, 1.0); strip("white", sg * (MED + ROADW - 0.40), sg * (MED + ROADW - 0.25), RY + 0.012, sa, sb, 1.0)
            for j in range(int((sb - sa) / 6.0)):                                    # прерывистая линия между двумя полосами
                strip("white", sg * (MED + ROADW / 2 - 0.075), sg * (MED + ROADW / 2 + 0.075), RY + 0.012, sa + j * 6.0, sa + j * 6.0 + 2.0, 1.0)
        strip("curb", -MED, MED, 0.30, sa, sb, 1.2)                                  # разделитель: в нём стоят ванты
        for sg in (-1, 1):
            m.poly("curb", [W(sa, sg * MED, RY), W(sb, sg * MED, RY), W(sb, sg * MED, 0.30), W(sa, sg * MED, 0.30)], [(sa / 1.2, 0), (sb / 1.2, 0), (sb / 1.2, 0.2), (sa / 1.2, 0.2)], r3 * sg)
    # ---------------------------------------------------------------- плита, ферма и нижний ярус - над водой
    ta, tb = max(s0, wa - 14.0), min(s1, wb + 14.0); npan = max(2, int(round((tb - ta) / 13.0))); pl = (tb - ta) / npan
    for sg in (-1, 1):
        col("stone", [W(ta, sg * (HALF + 0.2), -0.7), W(tb, sg * (HALF + 0.2), -0.7), W(tb, sg * (HALF + 0.2), SWY), W(ta, sg * (HALF + 0.2), SWY)], r3 * sg)      # торец плиты
    col("stone", [W(ta, -HALF - 0.2, -0.7), W(tb, -HALF - 0.2, -0.7), W(tb, HALF + 0.2, -0.7), W(ta, HALF + 0.2, -0.7)], -UP)
    col("dark", [W(ta, -TR_R, TR_BOT + 0.5), W(tb, -TR_R, TR_BOT + 0.5), W(tb, TR_R, TR_BOT + 0.5), W(ta, TR_R, TR_BOT + 0.5)], UP)               # пол нижнего яруса (метро)
    col("stone", [W(ta, -TR_R, TR_BOT - 0.5), W(tb, -TR_R, TR_BOT - 0.5), W(tb, TR_R, TR_BOT - 0.5), W(ta, TR_R, TR_BOT - 0.5)], -UP)
    for sg in (-1, 1):
        o = sg * TR_R
        beam("red", ta, o, TR_TOP - 0.5, tb, o, TR_TOP - 0.5, 0.9, 1.0); beam("red", ta, o, TR_BOT, tb, o, TR_BOT, 0.9, 1.0)
        for k in range(npan + 1):
            sv = ta + k * pl; beam("red", sv, o, TR_BOT, sv, o, TR_TOP - 0.5, 0.6, 0.6)
            if k < npan:
                if k % 2 == 0: beam("red", sv, o, TR_BOT, sv + pl, o, TR_TOP - 0.5, 0.55, 0.55)
                else: beam("red", sv, o, TR_TOP - 0.5, sv + pl, o, TR_BOT, 0.55, 0.55)
    # ---------------------------------------------------------------- ограждение: стойки через 4 м, два поручня (на суше его нет - на мост входят с набережной)
    rails = []
    for sg in (-1, 1):
        o = sg * (HALF - 0.12); nr = max(1, int(round((s1 - wa) / seg)))
        for k in range(nr):
            sa = wa + (s1 - wa) * k / nr; sb = wa + (s1 - wa) * (k + 1) / nr
            beam("steel", sa, o, SWY + 1.12, sb, o, SWY + 1.12, 0.10, 0.08); beam("steel", sa, o, SWY + 0.6, sb, o, SWY + 0.6, 0.05, 0.05)
            col("steel", [W(sa, o, SWY), W(sb, o, SWY), W(sb, o, SWY + 0.14), W(sa, o, SWY + 0.14)], -r3 * sg)
        for k in range(int((s1 - wa) / 4.0) + 1): vbox("steel", wa + k * 4.0, o, 0.05, 0.05, SWY, SWY + 1.12, top=False)
        a0 = A + t * wa + r * (sg * HALF); a1 = A + t * s1 + r * (sg * HALF); rails.append((float(a0[0]), float(a0[1]), float(a1[0]), float(a1[1])))
    e0 = A + t * s1 - r * HALF; e1 = A + t * s1 + r * HALF; rails.append((float(e0[0]), float(e0[1]), float(e1[0]), float(e1[1])))                  # дальний конец закрыт
    for o in np.arange(-HALF + 1.0, HALF, 2.0): vbox("white" if int(o) % 4 == 0 else "red", s1 - 0.3, o, 0.3, 1.0, RY, 1.0)                           # щит «проезда нет»
    # ---------------------------------------------------------------- опоры
    piers = [ta + 4.0, tb - 4.0]; ts = sorted(s for s, h in towers)
    for a, b in zip([wa] + ts, ts + [wb]):
        if b - a > 170.0 and (a == wa or b == wb): piers.append((a + b) / 2)        # длинный береговой пролёт - промежуточная опора
    for s in piers:
        vbox("stone", s, 0.0, 2.2, 10.5, wy - 2.0, TR_BOT - 0.5, top=False)
    # ---------------------------------------------------------------- башни-веретёна и ванты
    cables = 0
    for (st, H) in towers:
        ym, hj = 7.0, H * 0.44
        def w_of(y):
            if y <= ym: return 5.5 + 10.3 * math.sin(math.pi / 2 * (y - wy) / (ym - wy))
            if y >= hj: return 0.0
            return 15.8 * math.cos(math.pi / 2 * (y - ym) / (hj - ym)) ** 1.25
        ys = [wy - 2.0, wy + 4.0, -6.0, 0.0, ym] + [ym + (hj - ym) * k / 7.0 for k in range(1, 8)]
        for sg in (-1, 1):
            for ya, yb in zip(ys, ys[1:]):
                oa, ob = sg * w_of(max(ya, wy)), sg * w_of(yb); ha, hb = 1.9 - 0.5 * (ya - wy) / (hj - wy), 1.9 - 0.5 * (yb - wy) / (hj - wy); la, lb = 3.0 - 0.8 * (ya - wy) / (hj - wy), 3.0 - 0.8 * (yb - wy) / (hj - wy)
                ra = [(st - la, oa - ha), (st + la, oa - ha), (st + la, oa + ha), (st - la, oa + ha)]; rb = [(st - lb, ob - hb), (st + lb, ob - hb), (st + lb, ob + hb), (st - lb, ob + hb)]
                for k in range(4):
                    a0, a1, b0, b1 = ra[k], ra[(k + 1) % 4], rb[k], rb[(k + 1) % 4]; mid = ((a0[0] + a1[0]) / 2 - st) * t3 + ((a0[1] + a1[1]) / 2 - oa) * r3
                    col("cream", [W(a0[0], a0[1], ya), W(a1[0], a1[1], ya), W(b1[0], b1[1], yb), W(b0[0], b0[1], yb)], mid)
        yc = [hj, hj + (H - hj) * 0.5, H]; hw = [2.4, 2.0, 1.5]; hl = [2.4, 2.1, 1.7]                    # верхний ствол
        for k in range(2):
            ra = [(st - hl[k], -hw[k]), (st + hl[k], -hw[k]), (st + hl[k], hw[k]), (st - hl[k], hw[k])]; rb = [(st - hl[k + 1], -hw[k + 1]), (st + hl[k + 1], -hw[k + 1]), (st + hl[k + 1], hw[k + 1]), (st - hl[k + 1], hw[k + 1])]
            for j in range(4):
                a0, a1, b0, b1 = ra[j], ra[(j + 1) % 4], rb[j], rb[(j + 1) % 4]; mid = ((a0[0] + a1[0]) / 2 - st) * t3 + ((a0[1] + a1[1]) / 2) * r3
                col("cream", [W(a0[0], a0[1], yc[k]), W(a1[0], a1[1], yc[k]), W(b1[0], b1[1], yc[k + 1]), W(b0[0], b0[1], yc[k + 1])], mid)
        col("cream", [W(st - 1.7, -1.5, H), W(st + 1.7, -1.5, H), W(st + 1.7, 1.5, H), W(st - 1.7, 1.5, H)], UP)
        vbox("red", st, 0.0, 0.25, 0.25, H, H + 6.0)                                 # сигнальная мачта
        vbox("stone", st, 0.0, 4.5, 9.0, wy - 2.0, wy + 4.0)                          # ростверк в воде
        beam("cream", st, -w_of(TR_BOT), TR_BOT - 1.0, st, w_of(TR_BOT), TR_BOT - 1.0, 3.0, 2.2)      # поперечная балка под фермой
        others = [s for s in ts if s != st]
        for sg in (-1, 1):                                                           # ванты: 9 на сторону, не дальше середины пролёта до соседней башни
            lim = (wb + 10.0 if sg > 0 else wa - 10.0); nb = [s for s in others if (s - st) * sg > 0]
            reach = min(abs(lim - st), abs(nb[0] - st) / 2 - 6.0 if nb else 1e9) - 6.0; nc = 9; step = (reach - 26.0) / (nc - 1)
            for k in range(nc):
                dx = 26.0 + step * k; ya = hj + 8.0 + (H - hj - 14.0) * k / (nc - 1)
                beam("white", st + sg * dx, 0.0, 0.3, st + sg * 1.2, 0.0, ya, 0.32, 0.32); cables += 1
    return dict(len=round(L), deck=(round(s0), round(s1)), water=(round(wa), round(wb)), towers=[(round(s), h) for s, h in towers], piers=len(piers), cables=cables, rails=rails,
                walk=[tuple(float(v) for v in np.concatenate([A + t * (wa + 2.0) + r * (sg * (HALF - 1.6)), A + t * (s1 - 3.0) + r * (sg * (HALF - 1.6))])) for sg in (-1, 1)])
