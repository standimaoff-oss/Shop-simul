#!/usr/bin/env python3
"""ShopSim, шаг 5.27: материалы аэропорта.

Всё строится здесь же, без сторонних моделей:
  assets/models/air_plane_a|b|c.ssm   - региональный лайнер (30 м, размах 28 м) в трёх ливреях, нос смотрит в +z,
                                         колёса стоят на y = 0; air_plane_?.jpg - раскраска
  assets/textures/airport_atlas.jpg    - табло, вывески, указатели, витрины киосков, автоматы (материал M_AIRPORT)
  src/airport_atlas.h                  - где что лежит в атласе (пишется этим же скриптом)
  assets/sound/jet.ogg                 - гул реактивных двигателей (синтез: шум + свист турбины), петля

Запуск: python3 tools/make_airport.py
"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_models as mm

HERE = os.path.dirname(os.path.abspath(__file__))
TEX = os.path.join(HERE, "..", "assets", "textures")
SND = os.path.join(HERE, "..", "assets", "sound")
FONT = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf")
FONT_R = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans.ttf")


def font(sz, bold=True):
    return ImageFont.truetype(FONT if bold else FONT_R, sz)


# ------------------------------------------------------------------ сетка самолёта
class Geo:
    def __init__(self):
        self.p, self.n, self.t, self.i = [], [], [], []

    def quad(self, a, b, c, d, ua, ub, uc, ud):
        """a-b-c-d по кругу; нормаль - по правилу правой руки (a->b, a->d)"""
        a, b, c, d = [np.array(v, np.float32) for v in (a, b, c, d)]
        nn = np.cross(b - a, d - a)
        if np.linalg.norm(nn) < 1e-9:
            nn = np.cross(c - b, d - b)
        nn = nn / max(np.linalg.norm(nn), 1e-9)
        k = len(self.p)
        self.p += [a, b, c, d]; self.n += [nn] * 4; self.t += [ua, ub, uc, ud]
        self.i += [[k, k + 1, k + 2], [k, k + 2, k + 3]]

    def tri(self, a, b, c, ua, ub, uc):
        a, b, c = [np.array(v, np.float32) for v in (a, b, c)]
        nn = np.cross(b - a, c - a); nn = nn / max(np.linalg.norm(nn), 1e-9)
        k = len(self.p)
        self.p += [a, b, c]; self.n += [nn] * 3; self.t += [ua, ub, uc]
        self.i += [[k, k + 1, k + 2]]

    def smooth(self, P, N, T, I):
        k = len(self.p)
        self.p += list(P); self.n += list(N); self.t += list(T)
        self.i += [[a + k, b + k, c + k] for a, b, c in I]

    def part(self, tex):
        return dict(pos=np.array(self.p, np.float32), nrm=np.array(self.n, np.float32), uv=np.array(self.t, np.float32),
                    idx=np.array(self.i, np.int64), tex=tex, flags=mm.F_TWOSIDED, name="plane")


# области раскраски (доли текстуры 1024 x 512)
UV_FUS = (0.0, 0.0, 1.0, 0.5)          # борт: u - вдоль фюзеляжа от носа к хвосту, v - от верха к брюху
UV_WING = (0.0, 0.52, 0.48, 0.74)
UV_FIN = (0.5, 0.52, 0.74, 0.98)
UV_ENG = (0.76, 0.52, 0.98, 0.74)
UV_DARK = (0.02, 0.80, 0.10, 0.90)
UV_GREY = (0.14, 0.80, 0.22, 0.90)
UV_TYRE = (0.26, 0.80, 0.34, 0.90)


def uvr(r, u, v):
    return (r[0] + (r[2] - r[0]) * u, r[1] + (r[3] - r[1]) * v)


L, R, YC = 30.0, 1.72, 3.15           # длина, радиус фюзеляжа, высота оси над землёй


def fus_profile():
    """станции вдоль оси: (z, радиус, смещение оси по y)"""
    st = []
    zs = [15.0, 14.75, 14.3, 13.6, 12.6, 11.2, 9.0, 4.0, -1.0, -5.0, -8.0, -10.5, -12.5, -14.0, -15.0]
    for z in zs:
        if z > 9.0:                                    # нос: оживальный
            k = (15.0 - z) / 6.0
            r = R * math.sqrt(max(0.0, 1 - (1 - k) ** 2.2))
            dy = -0.42 * (1 - k) ** 2
        elif z > -5.0:
            r, dy = R, 0.0
        else:                                          # хвост сужается, ось поднимается
            k = (-5.0 - z) / 10.0
            r = R * (1 - 0.86 * k ** 1.25)
            dy = 0.95 * k ** 1.3
        st.append((z, max(r, 0.02), dy))
    return st


def build_plane():
    g = Geo()
    # ---- фюзеляж: тело вращения, борта зеркальные (одна половина раскраски на оба борта)
    st = fus_profile()
    NS = 9                                             # отрезков на полуокружность
    for side in (1, -1):
        P, N, T, I = [], [], [], []
        for si, (z, r, dy) in enumerate(st):
            for k in range(NS + 1):
                ang = math.pi * k / NS                 # 0 - верх, pi - брюхо
                x, y = math.sin(ang) * r * side, YC + dy + math.cos(ang) * r
                P.append((x, y, z)); N.append((math.sin(ang) * side, math.cos(ang), 0.0))
                T.append(uvr(UV_FUS, (15.0 - z) / L, k / NS))
        for si in range(len(st) - 1):
            for k in range(NS):
                a = si * (NS + 1) + k; b = a + 1; c = a + NS + 2; d = a + NS + 1
                I += [[a, b, c], [a, c, d]]
        g.smooth(P, N, T, I)
    # ---- крыло: стреловидное, низкое, с лёгким подъёмом к концам и законцовками
    def wing(root_le, root_te, tip_le, tip_te, x0, x1, y0, y1, th0, th1, uv):
        for s in (1, -1):
            a = (s * x0, y0, root_le); b = (s * x1, y1, tip_le); c = (s * x1, y1, tip_te); d = (s * x0, y0, root_te)
            up = lambda p, t: (p[0], p[1] + t, p[2])
            g.quad(up(a, th0), up(b, th1), up(c, th1 * 0.4), up(d, th0 * 0.4), uvr(uv, 0, 0), uvr(uv, 1, 0), uvr(uv, 1, 1), uvr(uv, 0, 1))
            g.quad(up(d, -th0 * 0.4), up(c, -th1 * 0.4), up(b, -th1), up(a, -th0), uvr(uv, 0, 1), uvr(uv, 1, 1), uvr(uv, 1, 0), uvr(uv, 0, 0))
            g.quad(up(a, -th0), up(b, -th1), up(b, th1), up(a, th0), uvr(UV_GREY, 0, 0), uvr(UV_GREY, 1, 0), uvr(UV_GREY, 1, 1), uvr(UV_GREY, 0, 1))
            g.quad(up(d, th0 * 0.4), up(c, th1 * 0.4), up(c, -th1 * 0.4), up(d, -th0 * 0.4), uvr(UV_GREY, 0, 0), uvr(UV_GREY, 1, 0), uvr(UV_GREY, 1, 1), uvr(UV_GREY, 0, 1))
            g.quad(up(b, th1), up(b, -th1), up(c, -th1 * 0.4), up(c, th1 * 0.4), uvr(UV_GREY, 0, 0), uvr(UV_GREY, 1, 0), uvr(UV_GREY, 1, 1), uvr(UV_GREY, 0, 1))
    wing(3.4, -3.0, -3.6, -5.4, 1.2, 13.6, 1.95, 3.05, 0.34, 0.10, UV_WING)
    for s in (1, -1):                                  # законцовки
        g.quad((s * 13.6, 3.05, -3.6), (s * 13.95, 4.5, -5.0), (s * 13.95, 4.5, -5.7), (s * 13.6, 3.05, -5.4),
               uvr(UV_FIN, 0.1, 0.9), uvr(UV_FIN, 0.3, 0.9), uvr(UV_FIN, 0.3, 0.95), uvr(UV_FIN, 0.1, 0.95))
    # стабилизатор и киль
    wing(-11.2, -13.6, -13.4, -14.7, 0.5, 5.6, 4.35, 4.75, 0.14, 0.06, UV_WING)
    fin = [(-9.2, 4.55), (-13.0, 10.3), (-15.1, 10.3), (-14.3, 4.75)]        # (z, y): перед у корня, перед у вершины, зад у вершины, зад у корня
    for s in (1, -1):
        q = [(s * 0.14 if i in (0, 3) else s * 0.05, y, z) for i, (z, y) in enumerate(fin)]
        uv = [uvr(UV_FIN, 0.02, 0.98), uvr(UV_FIN, 0.60, 0.02), uvr(UV_FIN, 0.98, 0.02), uvr(UV_FIN, 0.86, 0.98)]
        if s > 0:
            g.quad(q[0], q[1], q[2], q[3], *uv)
        else:
            g.quad(q[3], q[2], q[1], q[0], uv[3], uv[2], uv[1], uv[0])
    g.quad((-0.14, 4.55, -9.2), (-0.05, 10.3, -13.0), (0.05, 10.3, -13.0), (0.14, 4.55, -9.2), *[uvr(UV_GREY, 0.5, 0.5)] * 4)
    # ---- двигатели под крылом на пилонах
    def tube(cx, cy, z0, z1, r0, r1, uv, n=12, cap0=None, cap1=None):
        P, N, T, I = [], [], [], []
        for j, (z, r) in enumerate(((z0, r0), (z1, r1))):
            for k in range(n + 1):
                a = 2 * math.pi * k / n
                P.append((cx + math.cos(a) * r, cy + math.sin(a) * r, z)); N.append((math.cos(a), math.sin(a), 0))
                T.append(uvr(uv, j, k / n))
        for k in range(n):
            a = k; b = k + 1; c = n + 1 + k + 1; d = n + 1 + k
            I += [[a, b, c], [a, c, d]]
        g.smooth(P, N, T, I)
        for z, r, cap in ((z0, r0, cap0), (z1, r1, cap1)):
            if cap is None:
                continue
            for k in range(n):
                a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
                g.tri((cx, cy, z), (cx + math.cos(a0) * r, cy + math.sin(a0) * r, z), (cx + math.cos(a1) * r, cy + math.sin(a1) * r, z),
                      uvr(cap, 0.5, 0.5), uvr(cap, 0.5 + 0.5 * math.cos(a0), 0.5 + 0.5 * math.sin(a0)), uvr(cap, 0.5 + 0.5 * math.cos(a1), 0.5 + 0.5 * math.sin(a1)))
    for s in (1, -1):
        ex, ey = s * 4.9, 1.42
        tube(ex, ey, 4.6, 3.6, 0.80, 0.92, UV_ENG, cap0=UV_DARK)
        tube(ex, ey, 3.6, 1.6, 0.92, 0.88, UV_ENG)
        tube(ex, ey, 1.6, 0.9, 0.88, 0.55, UV_GREY, cap1=UV_DARK)
        g.quad((ex, 2.25, 3.4), (ex, 2.25, 1.0), (ex, 2.1, 0.6), (ex, 2.3, 3.6), *[uvr(UV_GREY, 0.5, 0.5)] * 4)       # пилон
        g.quad((ex - s * 0.12, 2.1, 3.2), (ex - s * 0.12, 2.55, 2.0), (ex + s * 0.12, 2.55, 2.0), (ex + s * 0.12, 2.1, 3.2), *[uvr(UV_GREY, 0.5, 0.5)] * 4)
    # ---- шасси: стойки и колёса
    def wheel(cx, cz, r, w):
        P, N, T, I = [], [], [], []
        n = 10
        for j, x in enumerate((cx - w / 2, cx + w / 2)):
            for k in range(n + 1):
                a = 2 * math.pi * k / n
                P.append((x, r + math.sin(a) * r, cz + math.cos(a) * r)); N.append((0, math.sin(a), math.cos(a))); T.append(uvr(UV_TYRE, j, k / n))
        for k in range(n):
            a = k; b = k + 1; c = n + 1 + k + 1; d = n + 1 + k
            I += [[a, b, c], [a, c, d]]
        g.smooth(P, N, T, I)
        for x in (cx - w / 2, cx + w / 2):
            for k in range(n):
                a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
                g.tri((x, r, cz), (x, r + math.sin(a0) * r, cz + math.cos(a0) * r), (x, r + math.sin(a1) * r, cz + math.cos(a1) * r),
                      uvr(UV_GREY, 0.5, 0.5), uvr(UV_TYRE, 0.2, 0.2), uvr(UV_TYRE, 0.8, 0.2))
    def strut(cx, cz, y0, y1, w=0.09):
        for dx, dz in ((w, 0), (0, w)):
            g.quad((cx - dx, y0, cz - dz), (cx + dx, y0, cz + dz), (cx + dx, y1, cz + dz), (cx - dx, y1, cz - dz), *[uvr(UV_GREY, 0.5, 0.5)] * 4)
    strut(0.0, 10.6, 0.35, 1.9); wheel(-0.22, 10.6, 0.36, 0.2); wheel(0.22, 10.6, 0.36, 0.2)
    for s in (1, -1):
        strut(s * 2.55, -1.6, 0.5, 2.2, 0.12); wheel(s * 2.25, -1.6, 0.52, 0.3); wheel(s * 2.85, -1.6, 0.52, 0.3)
    return g


def plane_texture(body, stripe, stripe2, tail, name_ru, tail_txt, engine):
    W, H = 1024, 512
    im = Image.new("RGB", (W, H), (120, 124, 130))
    d = ImageDraw.Draw(im)
    fh = H // 2
    d.rectangle([0, 0, W, fh], fill=body)
    belly = (150, 156, 164)
    d.rectangle([0, int(fh * 0.80), W, fh], fill=belly)
    d.rectangle([0, int(fh * 0.585), W, int(fh * 0.64)], fill=stripe)                 # полоса под окнами
    d.rectangle([0, int(fh * 0.64), W, int(fh * 0.665)], fill=stripe2)
    wy = int(fh * 0.47)                                                             # линия окон
    for k in range(33):
        x = int(W * (0.155 + 0.0185 * k))
        if x > W * 0.80:
            break
        d.rounded_rectangle([x, wy, x + 9, wy + 15], 4, fill=(30, 40, 56), outline=(190, 194, 200))
    for x in (int(W * 0.118), int(W * 0.775)):                                      # двери
        d.rounded_rectangle([x, wy - 12, x + 20, wy + 46], 5, outline=(120, 126, 134), width=2)
        d.rounded_rectangle([x + 6, wy, x + 14, wy + 12], 3, fill=(30, 40, 56))
    # остекление кабины
    d.polygon([(int(W * 0.045), int(fh * 0.30)), (int(W * 0.082), int(fh * 0.24)), (int(W * 0.094), int(fh * 0.40)), (int(W * 0.052), int(fh * 0.44))], fill=(24, 32, 46))
    d.polygon([(int(W * 0.040), int(fh * 0.05)), (int(W * 0.078), int(fh * 0.0)), (int(W * 0.082), int(fh * 0.20)), (int(W * 0.045), int(fh * 0.26))], fill=(24, 32, 46))
    d.ellipse([-10, int(fh * 0.38), 18, int(fh * 0.62)], fill=(60, 64, 70))           # обтекатель радара
    f = font(40)
    d.text((int(W * 0.22), int(fh * 0.10)), name_ru, font=f, fill=tail)
    # хвостовая часть фюзеляжа - в цвет киля
    for x in range(int(W * 0.80), W):
        k = (x - W * 0.80) / (W * 0.2)
        top = int(fh * 0.585 * max(0.0, 1 - k * 1.9))
        d.line([(x, top), (x, int(fh * 0.80))], fill=tail)
    # крыло
    x0, y0, x1, y1 = [int(v) for v in (UV_WING[0] * W, UV_WING[1] * H, UV_WING[2] * W, UV_WING[3] * H)]
    d.rectangle([x0, y0, x1, y1], fill=(196, 200, 206))
    for k in range(1, 6):
        d.line([(x0, y0 + (y1 - y0) * k // 6), (x1, y0 + (y1 - y0) * k // 6)], fill=(170, 174, 182))
    d.rectangle([x0, y1 - 14, x1, y1], fill=(150, 154, 162))
    # киль
    x0, y0, x1, y1 = [int(v) for v in (UV_FIN[0] * W, UV_FIN[1] * H, UV_FIN[2] * W, UV_FIN[3] * H)]
    d.rectangle([x0, y0, x1, y1], fill=tail)
    d.ellipse([x0 + 90, y0 + 60, x0 + 190, y0 + 160], fill=body)
    d.text((x0 + 140, y0 + 110), tail_txt, font=font(54), fill=tail, anchor="mm")
    d.polygon([(x0 + 60, y1 - 60), (x0 + 220, y1 - 90), (x0 + 220, y1 - 70), (x0 + 60, y1 - 40)], fill=stripe2)
    # двигатель
    x0, y0, x1, y1 = [int(v) for v in (UV_ENG[0] * W, UV_ENG[1] * H, UV_ENG[2] * W, UV_ENG[3] * H)]
    d.rectangle([x0, y0, x1, y1], fill=engine)
    d.rectangle([x0, y0, x0 + 26, y1], fill=(206, 210, 216))
    for r, c in ((UV_DARK, (22, 24, 28)), (UV_GREY, (150, 154, 160)), (UV_TYRE, (26, 26, 28))):
        d.rectangle([int(r[0] * W) - 8, int(r[1] * H) - 8, int(r[2] * W) + 8, int(r[3] * H) + 8], fill=c)
    return im.filter(ImageFilter.GaussianBlur(0.4))


LIVERIES = {
    "a": dict(body=(244, 245, 247), stripe=(24, 78, 160), stripe2=(240, 150, 30), tail=(20, 66, 148), name_ru="ВОЛГА-АВИА", tail_txt="В", engine=(24, 78, 160)),
    "b": dict(body=(246, 244, 240), stripe=(196, 36, 40), stripe2=(120, 126, 134), tail=(190, 32, 38), name_ru="САМАРСКИЕ АВИАЛИНИИ", tail_txt="С", engine=(232, 232, 234)),
    "c": dict(body=(240, 244, 242), stripe=(22, 130, 96), stripe2=(240, 200, 40), tail=(18, 118, 88), name_ru="ЖИГУЛИ ЭЙР", tail_txt="Ж", engine=(18, 118, 88)),
}


def make_planes():
    g = build_plane()
    for key, lv in LIVERIES.items():
        tex = f"air_plane_{key}.jpg"
        plane_texture(**lv).save(os.path.join(mm.OUT, tex), quality=84)
        tris, _ = mm.write_ssm(os.path.join(mm.OUT, f"air_plane_{key}.ssm"), [g.part(tex)])
    P = np.array(g.p)
    print(f"самолёт: {tris} треуг., размер {np.ptp(P[:, 0]):.1f} x {np.ptp(P[:, 1]):.1f} x {np.ptp(P[:, 2]):.1f} м, низ y = {P[:, 1].min():.2f}")


# ------------------------------------------------------------------ атлас вывесок
# шаг 5.73: в расписании и на экранах стоек Санкт-Петербург заменён Швейцарией (рейс VG 401, стойка 3), Пекин - Чунцином (VG 501, стойка 5).
# Атлас в игре с шага 5.71 уменьшен вдвое, а исходник не сохранился, поэтому весь атлас заново не собирается: четыре области
# (два табло и два экрана) перерисованы на месте - python3 tools/make_airport.py patch <assets/textures/airport_atlas.jpg>.
FLIGHTS_DEP = [("07:05", "VG 101", "МОСКВА", "1–2", "1", "ПОСАДКА"), ("09:15", "VG 401", "ШВЕЙЦАРИЯ", "3", "2", "РЕГИСТРАЦИЯ"),
               ("11:25", "VG 307", "СОЧИ", "1–2", "2", "ПО РАСПИСАНИЮ"), ("13:35", "JG 412", "КАЗАНЬ", "1–2", "3", "ПО РАСПИСАНИЮ"),
               ("14:05", "VG 501", "ЧУНЦИН", "5", "2", "ПО РАСПИСАНИЮ"), ("17:55", "SM 118", "МОСКВА", "3–4", "1", "ПО РАСПИСАНИЮ"),
               ("20:05", "VG 633", "НОВОСИБИРСК", "1–2", "2", "ЗАДЕРЖАН 20:40"), ("22:15", "JG 705", "МИН. ВОДЫ", "5", "3", "ПО РАСПИСАНИЮ")]
FLIGHTS_ARR = [("06:10", "VG 100", "МОСКВА", "ПРИБЫЛ"), ("08:20", "VG 402", "ШВЕЙЦАРИЯ", "ПРИБЫЛ"), ("10:30", "VG 306", "СОЧИ", "ОЖИДАЕТСЯ 10:25"),
               ("12:40", "JG 411", "КАЗАНЬ", "ПО РАСПИСАНИЮ"), ("14:50", "VG 502", "ЧУНЦИН", "ПО РАСПИСАНИЮ"), ("17:00", "SM 117", "МОСКВА", "ПО РАСПИСАНИЮ")]


def board(title, cols, rows, w, h, widths):
    im = Image.new("RGB", (w, h), (12, 14, 18))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, w, 52], fill=(20, 60, 130))
    d.text((18, 26), title, font=font(30), fill=(255, 255, 255), anchor="lm")
    d.polygon([(w - 70, 34), (w - 30, 18), (w - 40, 30), (w - 24, 34), (w - 40, 38), (w - 30, 50)], fill=(255, 210, 60))
    xs = [14]
    for wd in widths[:-1]:
        xs.append(xs[-1] + int(wd * (w - 28)))
    y = 62
    for x, c in zip(xs, cols):
        d.text((x, y), c, font=font(17, False), fill=(150, 160, 176))
    rh = (h - 92) // len(rows)
    for i, r in enumerate(rows):
        y = 90 + i * rh
        if i % 2 == 0:
            d.rectangle([6, y - 3, w - 6, y + rh - 5], fill=(22, 26, 32))
        for k, (x, v) in enumerate(zip(xs, r)):
            last = k == len(r) - 1
            col = (255, 204, 60) if not last else (110, 230, 120) if v in ("ПОСАДКА", "ПРИБЫЛ", "РЕГИСТРАЦИЯ") else (255, 110, 90) if "ЗАДЕРЖ" in v else (230, 234, 240)
            room = (xs[k + 1] if k + 1 < len(xs) else w - 8) - x - 8
            sz = 22 if not last else 19
            while d.textlength(v, font=font(sz)) > room and sz > 11:
                sz -= 1
            d.text((x, y + rh // 2 - 4), v, font=font(sz), fill=col, anchor="lm")
    return im


def sign(text, sub, w, h, bg=(22, 66, 140), fg=(255, 255, 255), icon=None, size=None):
    im = Image.new("RGB", (w, h), bg)
    d = ImageDraw.Draw(im)
    x = 14
    if icon:
        d.rounded_rectangle([8, 8, h - 8, h - 8], 8, fill=fg)
        d.text((h // 2, h // 2), icon, font=font(int(h * 0.55)), fill=bg, anchor="mm")
        x = h + 6
    sz = size or (int(h * 0.42) if sub else int(h * 0.5))
    f = font(sz)
    while d.textlength(text, font=f) > w - x - 10 and sz > 10:
        sz -= 1; f = font(sz)
    if sub:
        d.text((x, int(h * 0.36)), text, font=f, fill=fg, anchor="lm")
        d.text((x, int(h * 0.76)), sub, font=font(int(h * 0.22), False), fill=tuple(int(c * 0.8 + 40) for c in fg), anchor="lm")
    else:
        d.text((x, h // 2), text, font=f, fill=fg, anchor="lm")
    return im


def poster(city, sub, c0, c1, w=160, h=224):
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    for y in range(h):
        k = y / h
        d.line([(0, y), (w, y)], fill=tuple(int(c0[i] * (1 - k) + c1[i] * k) for i in range(3)))
    d.ellipse([w - 62, 20, w - 22, 60], fill=(255, 236, 170))
    d.polygon([(0, h - 60), (40, h - 110), (80, h - 70), (120, h - 130), (w, h - 80), (w, h), (0, h)], fill=tuple(int(c * 0.45) for c in c1))
    d.polygon([(0, h - 30), (60, h - 62), (110, h - 40), (w, h - 66), (w, h), (0, h)], fill=tuple(int(c * 0.3) for c in c1))
    d.text((w // 2, 96), city, font=font(26), fill=(255, 255, 255), anchor="mm")
    d.text((w // 2, 124), sub, font=font(13, False), fill=(255, 255, 255), anchor="mm")
    d.text((w // 2, h - 12), "ВОЛГА-АВИА", font=font(11), fill=(255, 255, 255), anchor="mm")
    return im


def shelves(w, h, kinds, seed, bg=(232, 228, 220)):
    rnd = np.random.RandomState(seed)
    im = Image.new("RGB", (w, h), bg)
    d = ImageDraw.Draw(im)
    rows = 4
    rh = h // rows
    for r in range(rows):
        y1 = (r + 1) * rh - 5
        d.rectangle([0, y1, w, y1 + 5], fill=(120, 110, 100))
        x = 5
        while x < w - 12:
            kind = kinds[rnd.randint(len(kinds))]
            col = tuple(int(v) for v in rnd.randint(40, 235, 3))
            if kind == "bottle":
                bw, bh = rnd.randint(9, 14), rnd.randint(rh // 2, rh - 12)
                d.rectangle([x, y1 - bh + 8, x + bw, y1], fill=col); d.rectangle([x + bw // 2 - 2, y1 - bh, x + bw // 2 + 2, y1 - bh + 8], fill=(40, 40, 44))
                d.rectangle([x + 1, y1 - bh // 2, x + bw - 1, y1 - bh // 2 + 7], fill=(240, 236, 224))
            elif kind == "mag":
                bw, bh = rnd.randint(18, 24), rh - 14
                d.rectangle([x, y1 - bh, x + bw, y1], fill=col); d.rectangle([x + 2, y1 - bh + 3, x + bw - 2, y1 - bh + 9], fill=(250, 250, 250))
                d.rectangle([x + 4, y1 - bh + 14, x + bw - 4, y1 - 8], fill=tuple(min(255, c + 60) for c in col))
            else:                                       # коробки, сувениры
                bw, bh = rnd.randint(12, 22), rnd.randint(rh // 3, rh - 16)
                d.rectangle([x, y1 - bh, x + bw, y1], fill=col); d.line([(x, y1 - bh + 4), (x + bw, y1 - bh + 4)], fill=(250, 250, 250))
            x += bw + rnd.randint(2, 5)
    return im


def vending(w=128, h=256):
    im = Image.new("RGB", (w, h), (196, 34, 40))
    d = ImageDraw.Draw(im)
    d.rectangle([8, 10, w - 34, h - 70], fill=(24, 28, 34))
    rnd = np.random.RandomState(4)
    for r in range(5):
        for c in range(4):
            x, y = 13 + c * 20, 16 + r * 33
            col = tuple(int(v) for v in rnd.randint(60, 240, 3))
            d.rounded_rectangle([x, y, x + 14, y + 26], 3, fill=col); d.rectangle([x + 2, y + 9, x + 12, y + 15], fill=(245, 245, 240))
    d.rectangle([w - 28, 30, w - 8, 110], fill=(40, 44, 50)); d.rectangle([w - 26, 34, w - 10, 52], fill=(120, 220, 150))
    for k in range(6):
        d.rectangle([w - 26 + (k % 2) * 9, 58 + (k // 2) * 10, w - 20 + (k % 2) * 9, 64 + (k // 2) * 10], fill=(200, 204, 210))
    d.rectangle([14, h - 58, w - 40, h - 24], fill=(20, 22, 26))
    d.text((w // 2, h - 12), "НАПИТКИ", font=font(12), fill=(255, 255, 255), anchor="mm")
    return im


def atm(w=112, h=192):
    im = Image.new("RGB", (w, h), (30, 104, 60))
    d = ImageDraw.Draw(im)
    d.text((w // 2, 16), "БАНКОМАТ", font=font(13), fill=(255, 255, 255), anchor="mm")
    d.rectangle([14, 30, w - 14, 92], fill=(18, 22, 28)); d.rectangle([20, 36, w - 20, 86], fill=(60, 120, 190))
    d.text((w // 2, 60), "Вставьте карту", font=font(9, False), fill=(255, 255, 255), anchor="mm")
    for k in range(12):
        x, y = 22 + (k % 3) * 16, 104 + (k // 3) * 13
        d.rectangle([x, y, x + 12, y + 9], fill=(206, 210, 214))
    d.rectangle([76, 106, w - 16, 112], fill=(16, 16, 18)); d.rectangle([20, 166, w - 20, 178], fill=(16, 16, 18))
    return im


def xray_screen(w=96, h=72):
    im = Image.new("RGB", (w, h), (10, 14, 20))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([14, 16, 70, 58], 8, outline=(60, 200, 230), width=2)
    d.rectangle([24, 26, 40, 46], fill=(240, 150, 40)); d.ellipse([44, 30, 60, 46], fill=(60, 200, 120)); d.rectangle([30, 48, 62, 52], fill=(80, 120, 240))
    d.rectangle([74, 6, 92, 66], fill=(24, 30, 40))
    return im


def menu(w=256, h=128):
    im = Image.new("RGB", (w, h), (40, 30, 24))
    d = ImageDraw.Draw(im)
    d.text((12, 16), "КАФЕ «ВЗЛЁТ»", font=font(18), fill=(255, 214, 120), anchor="lm")
    items = [("Американо", "180"), ("Капучино", "220"), ("Чай", "120"), ("Сэндвич", "290"), ("Круассан", "160"), ("Блины", "240")]
    for i, (n, p) in enumerate(items):
        x, y = 12 + (i % 2) * 124, 44 + (i // 2) * 28
        d.text((x, y), n, font=font(12, False), fill=(240, 234, 220), anchor="lm")
        d.text((x + 108, y), p, font=font(14), fill=(255, 214, 120), anchor="rm")
    return im


def checkin_screen(air, city, flight, col, w=160, h=64):
    im = Image.new("RGB", (w, h), (14, 16, 22))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, w, 22], fill=col)
    sz = 12
    while d.textlength(air, font=font(sz)) > w - 12 and sz > 7:
        sz -= 1
    d.text((6, 11), air, font=font(sz), fill=(255, 255, 255), anchor="lm")
    d.text((6, 36), city, font=font(15), fill=(255, 214, 80), anchor="lm")
    d.text((6, 54), flight, font=font(11, False), fill=(220, 224, 230), anchor="lm")
    return im


def make_atlas():
    W, H = 2048, 1024
    atlas = Image.new("RGB", (W, H), (30, 32, 36))
    items = []
    def add(name, im):
        items.append((name, im))
    add("BOARD_DEP", board("ВЫЛЕТ · DEPARTURES", ["Время", "Рейс", "Направление", "Стойки", "Выход", "Статус"], FLIGHTS_DEP, 800, 400, [0.10, 0.13, 0.33, 0.10, 0.09, 0.25]))
    add("BOARD_ARR", board("ПРИЛЁТ · ARRIVALS", ["Время", "Рейс", "Откуда", "Статус"], FLIGHTS_ARR, 640, 320, [0.14, 0.17, 0.36, 0.33]))
    add("NAME", sign("АЭРОПОРТ  САМАРА", None, 1024, 112, bg=(238, 240, 244), fg=(20, 62, 140), size=84))
    add("S_CHECKIN", sign("РЕГИСТРАЦИЯ", "Check-in", 320, 80, icon="✓"))
    add("S_SECURITY", sign("ДОСМОТР", "Security control", 320, 80, icon="!"))
    add("S_GATES", sign("ВЫХОДЫ 1–3", "Gates 1–3", 320, 80, icon="→"))
    add("S_BAGGAGE", sign("ВЫДАЧА БАГАЖА", "Baggage claim", 320, 80, icon="▣"))
    add("S_INFO", sign("ИНФОРМАЦИЯ", "Information", 320, 80, icon="i"))
    add("S_EXIT", sign("ВЫХОД В ГОРОД", "Exit · Taxi · Bus", 320, 80, bg=(24, 120, 70), icon="←"))
    add("S_DEPART", sign("ВЫЛЕТ", "Departures", 256, 80, icon="↗"))
    add("S_ARRIVE", sign("ПРИЛЁТ", "Arrivals", 256, 80, icon="↘"))
    add("S_WC", sign("ТУАЛЕТЫ", "WC", 256, 80, icon="W"))
    add("S_CAFE", sign("КАФЕ «ВЗЛЁТ»", "кофе · выпечка", 320, 80, bg=(110, 60, 30), fg=(255, 230, 190)))
    add("S_PRESS", sign("ПРЕССА · СУВЕНИРЫ", None, 320, 64, bg=(150, 36, 44)))
    add("S_DUTY", sign("DUTY FREE", "магазин беспошлинной торговли", 320, 80, bg=(24, 24, 28), fg=(236, 200, 110)))
    add("S_TICKETS", sign("АВИАКАССА", "Tickets", 256, 80, icon="₽"))
    add("S_TAXI", sign("ТАКСИ", None, 160, 64, bg=(240, 196, 30), fg=(20, 20, 22)))
    add("S_PARK", sign("ПАРКОВКА", None, 224, 64, icon="P"))
    add("S_STAFF", sign("СЛУЖЕБНЫЙ ВХОД", "Staff only", 256, 64, bg=(120, 124, 130)))
    for k in (1, 2, 3):
        add(f"GATE{k}", sign(f"ВЫХОД {k}", f"Gate {k}", 192, 80, bg=(20, 20, 24), fg=(255, 210, 60)))
        add(f"STAND{k}", sign(str(k), None, 64, 64, bg=(240, 200, 30), fg=(16, 16, 18), size=46))
    for k in range(1, 6):
        add(f"DESK{k}", sign(str(k), None, 64, 64, bg=(22, 66, 140), size=44))
    add("CK_A", checkin_screen("ВОЛГА-АВИА", "МОСКВА", "VG 101 · 07:05", (24, 78, 160)))
    add("CK_B", checkin_screen("ВОЛГА-АВИА", "ШВЕЙЦАРИЯ", "VG 401 · 09:15", (190, 32, 38)))      # шаг 5.73: стойка 3 - Швейцария (был Санкт-Петербург)
    add("CK_C", checkin_screen("ЖИГУЛИ ЭЙР", "КАЗАНЬ", "JG 412 · 13:35", (18, 118, 88)))
    # шаг 5.30: три стойки международных рейсов - острова, Берлин, Пекин
    add("CK_D", checkin_screen("ВОЛГА-АВИА", "ИСЛА-ДОРАДА", "VG 205 · 10:40", (16, 130, 150)))
    add("CK_E", checkin_screen("ВОЛГА-АВИА", "БЕРЛИН", "VG 301 · 12:20", (40, 40, 46)))
    add("CK_F", checkin_screen("ВОЛГА-АВИА", "ЧУНЦИН", "VG 501 · 14:05", (176, 30, 36)))                # шаг 5.73: стойка 5 - Чунцин (был Пекин)
    add("MENU", menu())
    add("POSTER1", poster("СОЧИ", "море круглый год", (40, 140, 220), (250, 190, 110)))
    add("POSTER2", poster("КАЗАНЬ", "выходные на Волге", (120, 70, 170), (240, 140, 120)))
    add("POSTER3", poster("БАЙКАЛ", "через Иркутск", (20, 70, 120), (150, 220, 230)))
    add("SHELF_PRESS", shelves(320, 192, ["mag", "mag", "box"], 3))
    add("SHELF_DUTY", shelves(320, 192, ["bottle", "bottle", "box"], 8, bg=(250, 246, 236)))
    add("SHELF_CAFE", shelves(256, 128, ["box", "bottle"], 5, bg=(70, 50, 38)))
    add("VENDING", vending())
    add("ATM", atm())
    add("XRAY", xray_screen())
    add("TOWER", sign("САМАРА", "вышка · tower", 256, 64, bg=(238, 240, 244), fg=(20, 62, 140)))
    # упаковка полками
    rects = {}
    rows_ = []           # [y, высота, занято по x]: новая область идёт на первую полку, где помещается (шаг 5.30)
    y = rowh = 0
    for name, im in sorted(items, key=lambda t: -t[1].size[1]):
        w, h = im.size
        for sh in rows_:
            if sh[1] >= h and sh[2] + w + 4 <= W + 4:
                break
        else:
            sh = [rows_[-1][0] + rows_[-1][1] + 4 if rows_ else 0, h, 0]
            rows_.append(sh)
        assert sh[0] + h <= H, f"атлас переполнен на {name}"
        atlas.paste(im, (sh[2], sh[0])); rects[name] = (sh[2], sh[0], w, h)
        sh[2] += w + 4
        y, rowh = rows_[-1][0], rows_[-1][1]
    atlas.save(os.path.join(TEX, "airport_atlas.jpg"), quality=86)
    with open(os.path.join(HERE, "..", "src", "airport_atlas.h"), "w", encoding="utf-8") as f:
        f.write("// Создано tools/make_airport.py - не править руками. Области атласа assets/textures/airport_atlas.jpg (u0, v0, u1, v1).\n#pragma once\n")
        f.write("struct AirUV { float u0, v0, u1, v1; };\n")
        for name, _ in items:
            px, py, w, h = rects[name]
            f.write(f"static const AirUV AT_{name} = {{{(px + 1.0) / W:.5f}f, {(py + 1.0) / H:.5f}f, {(px + w - 1.0) / W:.5f}f, {(py + h - 1.0) / H:.5f}f}};\n")
    print(f"атлас: {len(items)} областей, заполнено до y = {y + rowh} из {H}")


# ------------------------------------------------------------------ звук
def make_jet():
    try:
        import soundfile as sf
        from scipy import signal
    except ImportError:
        print("нет soundfile / scipy - звук не создан"); return
    sr, T = 24000, 6.0
    n = int(sr * T)
    rnd = np.random.RandomState(7)
    noise = rnd.randn(n + sr)
    b, a = signal.butter(2, [90 / (sr / 2), 1400 / (sr / 2)], "band")
    roar = signal.lfilter(b, a, noise)
    b, a = signal.butter(2, [2600 / (sr / 2), 5200 / (sr / 2)], "band")
    hiss = signal.lfilter(b, a, rnd.randn(n + sr)) * 0.35
    t = np.arange(n + sr) / sr
    whine = 0.05 * np.sin(2 * np.pi * 2350 * t + 0.6 * np.sin(2 * np.pi * 0.5 * t)) + 0.03 * np.sin(2 * np.pi * 3530 * t)
    rumble = 0.25 * np.sin(2 * np.pi * 62 * t) * (0.7 + 0.3 * np.sin(2 * np.pi * 0.5 * t))
    x = roar * (0.85 + 0.15 * np.sin(2 * np.pi * 1.0 * t)) + hiss + whine + rumble
    x = x[sr // 2:]
    fade = sr // 2                                        # бесшовная петля: конец плавно переходит в начало
    k = np.linspace(0, 1, fade)
    loop = x[:n].copy()
    loop[:fade] = x[:fade] * k + x[n:n + fade] * (1 - k)
    loop = loop / np.abs(loop).max() * 0.8
    os.makedirs(SND, exist_ok=True)
    sf.write(os.path.join(SND, "jet.ogg"), loop.astype(np.float32), sr, format="OGG", subtype="VORBIS")
    print("звук: jet.ogg", os.path.getsize(os.path.join(SND, "jet.ogg")), "байт")


def make_bags():
    """чемоданы пассажиров: 4 цвета, одна текстура 64 x 64 (четверти)"""
    cols = [(34, 40, 60), (170, 38, 44), (40, 120, 150), (120, 124, 130)]
    im = Image.new("RGB", (64, 64))
    d = ImageDraw.Draw(im)
    for k, c in enumerate(cols):
        x, y = (k % 2) * 32, (k // 2) * 32
        d.rectangle([x, y, x + 31, y + 31], fill=c)
        for i in range(4, 28, 6):
            d.line([(x + i, y + 2), (x + i, y + 22)], fill=tuple(int(v * 0.8) for v in c))
        d.rectangle([x, y + 24, x + 31, y + 31], fill=(24, 24, 26))
    im.save(os.path.join(mm.OUT, "air_bag.jpg"), quality=88)
    for k in range(4):
        g = Geo()
        u0, v0 = (k % 2) * 0.5 + 0.03, (k // 2) * 0.5 + 0.03
        body = (u0, v0, u0 + 0.44, v0 + 0.30)
        dark = (u0 + 0.1, v0 + 0.40, u0 + 0.3, v0 + 0.45)
        w, h, t, y0 = 0.21, 0.62, 0.12, 0.07
        P = [(-w, y0, -t), (w, y0, -t), (w, y0 + h, -t), (-w, y0 + h, -t), (-w, y0, t), (w, y0, t), (w, y0 + h, t), (-w, y0 + h, t)]
        for q in ((4, 5, 6, 7), (1, 0, 3, 2), (5, 1, 2, 6), (0, 4, 7, 3), (7, 6, 2, 3), (0, 1, 5, 4)):
            g.quad(*[P[i] for i in q], uvr(body, 0, 1), uvr(body, 1, 1), uvr(body, 1, 0), uvr(body, 0, 0))
        for x in (-0.11, 0.11):                              # ручка и колёсики
            g.quad((x - 0.012, y0 + h, -t + 0.02), (x + 0.012, y0 + h, -t + 0.02), (x + 0.012, 1.0, -t + 0.02), (x - 0.012, 1.0, -t + 0.02), *[uvr(dark, 0.5, 0.5)] * 4)
            g.quad((x - 0.03, 0, -t), (x + 0.03, 0, -t), (x + 0.03, y0, -t), (x - 0.03, y0, -t), *[uvr(dark, 0.5, 0.5)] * 4)
        g.quad((-0.12, 0.98, -t + 0.02), (0.12, 0.98, -t + 0.02), (0.12, 1.01, -t + 0.02), (-0.12, 1.01, -t + 0.02), *[uvr(dark, 0.5, 0.5)] * 4)
        mm.write_ssm(os.path.join(mm.OUT, f"air_bag_{k}.ssm"), [g.part("air_bag.jpg")])
    print("чемоданы: 4 цвета")


def patch_atlas(path):
    """Перерисовать в готовом атласе табло вылета и прилёта и экраны стоек 3 и 5 (области те же, что в src/airport_atlas.h)."""
    at = Image.open(path).convert("RGB"); k = at.size[0] / 2048.0
    parts = {"BOARD_DEP": ((0, 0), board("ВЫЛЕТ · DEPARTURES", ["Время", "Рейс", "Направление", "Стойки", "Выход", "Статус"], FLIGHTS_DEP, 800, 400, [0.10, 0.13, 0.33, 0.10, 0.09, 0.25])),
             "BOARD_ARR": ((804, 0), board("ПРИЛЁТ · ARRIVALS", ["Время", "Рейс", "Откуда", "Статус"], FLIGHTS_ARR, 640, 320, [0.14, 0.17, 0.36, 0.33])),
             "CK_B": ((300, 916), checkin_screen("ВОЛГА-АВИА", "ШВЕЙЦАРИЯ", "VG 401 · 09:15", (190, 32, 38))),
             "CK_F": ((956, 916), checkin_screen("ВОЛГА-АВИА", "ЧУНЦИН", "VG 501 · 14:05", (176, 30, 36)))}
    for name, ((x, y), im) in parts.items():
        w, h = im.size; at.paste(im.resize((int(round(w * k)), int(round(h * k))), Image.LANCZOS), (int(round(x * k)), int(round(y * k))))
    at.save(path, quality=92, optimize=True); print("атлас аэропорта: перерисовано областей", len(parts))


if __name__ == "__main__":
    if len(sys.argv) > 2 and sys.argv[1] == "patch": patch_atlas(sys.argv[2]); sys.exit(0)
    make_bags()
    make_planes()
    make_atlas()
    make_jet()
