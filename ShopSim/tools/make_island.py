#!/usr/bin/env python3
"""Шаг 5.28: туристические острова. Всё создаётся этим скриптом, чужих материалов нет.
  assets/textures/island_atlas.png  - атлас с прозрачностью: лист пальмы, окна со ставнями, двери, вывески, зонты, солома
  assets/textures/island_roof.jpg   - терракотовая черепица (повторяется)
  assets/models/isl_buoy|sale.ssm + isl_models.jpg - буй (качается на волнах), щит «FOR SALE»; лодка и яхта - в tools/make_boats.py
  assets/sound/sea.ogg              - прибой (синтез), петля
  src/island_atlas.h                - области атласа
Запуск: python3 tools/make_island.py
"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_models as mm
import make_airport as ma

HERE = ma.HERE; TEX = ma.TEX; SND = ma.SND
font = ma.font
rnd = np.random.RandomState(528)


def frond(w=160, h=448):
    S = 3
    im = Image.new("RGBA", (w * S, h * S), (60, 120, 40, 0))
    d = ImageDraw.Draw(im)
    cx = w * S / 2
    n = 46
    for i in range(n):
        t = i / (n - 1)
        y = h * S * (0.97 - 0.93 * t)
        ln = w * S * 0.47 * (0.35 + 0.65 * math.sin(math.pi * min(1.0, t * 1.25 + 0.12)) ** 0.7) * (1.0 - 0.55 * t ** 3)
        for sgn in (-1, 1):
            g = 96 + int(rnd.randint(0, 50)); r = 40 + int(rnd.randint(0, 34))
            tipx = cx + sgn * ln * (0.96 + 0.08 * rnd.rand()); tipy = y - ln * (0.42 + 0.2 * rnd.rand()) + ln * 0.5 * (1 - t) * 0.3
            wd = S * (5.2 - 2.2 * t)
            d.polygon([(cx, y - wd), (cx, y + wd), (tipx, tipy)], fill=(r, g, 30, 255))
            d.line([(cx, y), (tipx, tipy)], fill=(r + 26, g + 34, 52, 255), width=S)
    d.line([(cx, h * S * 0.995), (cx, h * S * 0.03)], fill=(118, 132, 52, 255), width=3 * S)
    return im.resize((w, h), Image.LANCZOS)


SS = 3      # рисуем втрое крупнее и уменьшаем: края без «лесенки»


def _ss(w, h, fill):
    return Image.new("RGBA", (w * SS, h * SS), fill)


def _fin(im, w, h):
    return im.resize((w, h), Image.LANCZOS)


def _shade(c, k):
    return tuple(int(max(0, min(255, v * k))) for v in c[:3])


def _glass(d, x0, y0, x1, y1, seed=0, curtain=True):
    """стекло: тёмное, сверху тень откоса, блик неба наискось, по краям занавески"""
    hgt = y1 - y0
    for i in range(int(hgt)):
        t = i / max(1, hgt - 1)
        c = (int(30 + 34 * t), int(48 + 44 * t), int(66 + 50 * t))
        d.line([(x0, y0 + i), (x1, y0 + i)], fill=c)
    w = x1 - x0
    d.polygon([(x0, y0 + hgt * 0.62), (x1, y0 + hgt * 0.20), (x1, y0 + hgt * 0.36), (x0, y0 + hgt * 0.78)], fill=(96, 134, 164))
    d.polygon([(x0, y0 + hgt * 0.84), (x1, y0 + hgt * 0.46), (x1, y0 + hgt * 0.50), (x0, y0 + hgt * 0.88)], fill=(120, 156, 182))
    if curtain:
        cw = w * 0.2
        for sx in (0, 1):
            for i in range(int(cw)):
                t = i / cw
                xx = x0 + i if sx == 0 else x1 - i
                sh = 226 + 22 * math.sin(t * 9 + seed)
                d.line([(xx, y0), (xx, y1)], fill=(int(sh), int(sh - 4), int(sh - 16)))
    d.rectangle([x0, y0, x1, y0 + hgt * 0.07], fill=(20, 30, 42))          # тень от откоса


def _shutter(d, x0, y0, x1, y1, col):
    d.rectangle([x0, y0, x1, y1], fill=_shade(col, 0.82))
    m = (x1 - x0) * 0.12
    d.rectangle([x0 + m, y0 + m, x1 - m, y1 - m], fill=col)
    st = (y1 - y0) / 22.0
    y = y0 + m
    while y < y1 - m - st:
        d.rectangle([x0 + m, y, x1 - m, y + st * 0.45], fill=_shade(col, 1.16))
        d.rectangle([x0 + m, y + st * 0.45, x1 - m, y + st], fill=_shade(col, 0.66))
        y += st
    d.rectangle([x0 + m, (y0 + y1) / 2 - st * 0.5, x1 - m, (y0 + y1) / 2 + st * 0.5], fill=_shade(col, 0.9))
    d.line([(x1, y0), (x1, y1)], fill=_shade(col, 0.5), width=SS)


def window(w=192, h=240, shut=(38, 104, 148), frame=(250, 248, 242), tall=False):
    """окно с распахнутыми ставнями: наличник, откос с тенью, переплёт, занавески, подоконник (tall - балконная дверь)"""
    im = _ss(w, h, (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    W, H = w * SS, h * SS
    sw = W * 0.21                       # ширина ставни
    top = H * 0.04; bot = H * (0.985 if tall else 0.90)
    d.rectangle([0, 0, W, H], fill=(246, 242, 232, 255))
    # наличник
    d.rectangle([sw - 4 * SS, top - 2 * SS, W - sw + 4 * SS, bot + 2 * SS], fill=(236, 230, 216))
    d.rectangle([sw, top + 2 * SS, W - sw, bot], fill=_shade(frame, 0.92))
    gx0, gy0, gx1, gy1 = sw + 6 * SS, top + 8 * SS, W - sw - 6 * SS, bot - 5 * SS
    _glass(d, gx0, gy0, gx1, gy1, seed=w + h)
    # переплёт
    bw = 3 * SS
    d.rectangle([(gx0 + gx1) / 2 - bw, gy0, (gx0 + gx1) / 2 + bw, gy1], fill=frame)
    for k in ((0.34, 0.67) if not tall else (0.25, 0.5, 0.75)):
        yy = gy0 + (gy1 - gy0) * k
        d.rectangle([gx0, yy - bw * 0.6, gx1, yy + bw * 0.6], fill=frame)
    d.rectangle([gx0 - 3 * SS, gy0 - 3 * SS, gx1 + 3 * SS, gy0], fill=frame); d.rectangle([gx0 - 3 * SS, gy1, gx1 + 3 * SS, gy1 + 3 * SS], fill=frame)
    d.rectangle([gx0 - 3 * SS, gy0, gx0, gy1], fill=frame); d.rectangle([gx1, gy0, gx1 + 3 * SS, gy1], fill=_shade(frame, 0.86))
    if tall:
        d.rectangle([gx0, gy0 + (gy1 - gy0) * 0.78, gx1, gy1], fill=_shade(frame, 0.97))
        d.rectangle([(gx0 + gx1) / 2 - bw, gy0, (gx0 + gx1) / 2 + bw, gy1], fill=_shade(frame, 0.9))
    _shutter(d, 2 * SS, top, sw - 5 * SS, bot, shut)
    _shutter(d, W - sw + 5 * SS, top, W - 2 * SS, bot, shut)
    if not tall:                         # подоконник с тенью под ним и ящик с цветами
        d.rectangle([sw - 8 * SS, bot, W - sw + 8 * SS, bot + 7 * SS], fill=(226, 218, 200))
        d.rectangle([sw - 8 * SS, bot + 7 * SS, W - sw + 8 * SS, bot + 11 * SS], fill=(196, 188, 172))
        if (w + h) % 2 == 0:
            d.rectangle([sw + 2 * SS, bot - 9 * SS, W - sw - 2 * SS, bot], fill=(150, 84, 54))
            for k in range(14):
                xx = sw + 4 * SS + (W - 2 * sw - 8 * SS) * k / 13.0
                d.ellipse([xx - 5 * SS, bot - 17 * SS, xx + 5 * SS, bot - 7 * SS], fill=(52, 126, 56) if k % 3 else (226, 60, 96))
    return _fin(im, w, h)


def arch_door(w=160, h=272, wood=(112, 68, 38)):
    """дверь под аркой: каменный портал, двустворчатая филёнчатая дверь, веерное окно"""
    im = _ss(w, h, (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    W, H = w * SS, h * SS
    stone = (224, 212, 190)
    m = W * 0.11
    d.rectangle([0, W * 0.5, W, H], fill=stone); d.pieslice([0, 0, W, W], 180, 360, fill=stone)
    for k in range(9):                   # клинья арки
        a = math.pi + math.pi * k / 8.0
        d.line([(W / 2 + math.cos(a) * (W / 2 - m), W / 2 + math.sin(a) * (W / 2 - m)), (W / 2 + math.cos(a) * W / 2, W / 2 + math.sin(a) * W / 2)], fill=_shade(stone, 0.8), width=SS)
    for yy in range(int(W * 0.5), H, int(H * 0.085)):
        d.line([(0, yy), (m, yy)], fill=_shade(stone, 0.8), width=SS); d.line([(W - m, yy), (W, yy)], fill=_shade(stone, 0.8), width=SS)
    d.rectangle([m, W * 0.5, W - m, H], fill=(30, 22, 16)); d.pieslice([m, m, W - m, W - m], 180, 360, fill=(30, 22, 16))
    # веерное окно
    d.pieslice([m + 5 * SS, m + 5 * SS, W - m - 5 * SS, W - m - 5 * SS], 180, 360, fill=(52, 78, 100))
    for k in range(1, 6):
        a = math.pi + math.pi * k / 6.0
        d.line([(W / 2, W / 2), (W / 2 + math.cos(a) * (W / 2 - m - 5 * SS), W / 2 + math.sin(a) * (W / 2 - m - 5 * SS))], fill=_shade(wood, 1.2), width=2 * SS)
    d.rectangle([m, W * 0.5 - 3 * SS, W - m, W * 0.5 + 4 * SS], fill=_shade(wood, 0.8))
    # створки
    for sx in (0, 1):
        x0 = m + 3 * SS + sx * (W / 2 - m - 2 * SS); x1 = x0 + W / 2 - m - 5 * SS
        d.rectangle([x0, W * 0.5 + 6 * SS, x1, H - 2 * SS], fill=wood)
        for (a, b) in ((0.04, 0.42), (0.47, 0.70), (0.75, 0.97)):
            y0 = W * 0.5 + 6 * SS + (H - W * 0.5 - 8 * SS) * a; y1 = W * 0.5 + 6 * SS + (H - W * 0.5 - 8 * SS) * b
            d.rectangle([x0 + 5 * SS, y0, x1 - 5 * SS, y1], fill=_shade(wood, 0.72))
            d.rectangle([x0 + 8 * SS, y0 + 3 * SS, x1 - 8 * SS, y1 - 3 * SS], fill=_shade(wood, 1.14))
            d.line([(x0 + 8 * SS, y1 - 3 * SS), (x1 - 8 * SS, y1 - 3 * SS)], fill=_shade(wood, 0.6), width=SS)
        hx = x1 - 5 * SS if sx == 0 else x0 + 5 * SS
        d.ellipse([hx - 4 * SS, H * 0.62 - 4 * SS, hx + 4 * SS, H * 0.62 + 4 * SS], fill=(214, 178, 92))
    d.rectangle([m, H - 4 * SS, W - m, H], fill=(150, 140, 124))
    return _fin(im, w, h)


def door(w=128, h=240):
    """простая входная дверь в раме (виллы, маяк, служебные)"""
    im = _ss(w, h, (236, 230, 216, 255)); d = ImageDraw.Draw(im)
    W, H = w * SS, h * SS; wood = (120, 74, 42)
    d.rectangle([8 * SS, 8 * SS, W - 8 * SS, H], fill=_shade(wood, 0.7))
    d.rectangle([12 * SS, 12 * SS, W - 12 * SS, H - 2 * SS], fill=wood)
    for x in range(12 * SS, W - 12 * SS, 13 * SS):
        d.line([(x, 12 * SS), (x, H)], fill=_shade(wood, 0.84), width=SS)
    for (a, b) in ((0.07, 0.44), (0.52, 0.93)):
        d.rectangle([24 * SS, H * a, W - 24 * SS, H * b], fill=_shade(wood, 0.68))
        d.rectangle([29 * SS, H * a + 5 * SS, W - 29 * SS, H * b - 5 * SS], fill=_shade(wood, 1.12))
    d.ellipse([W - 30 * SS, H * 0.48 - 6 * SS, W - 18 * SS, H * 0.48 + 6 * SS], fill=(214, 178, 92))
    return _fin(im, w, h)


def shop_window(w=288, h=256, frame=(70, 46, 30), items=0):
    """витрина: деревянная рама, фрамуга, стекло с бликом, товар на полках, цоколь из плитки"""
    im = _ss(w, h, (246, 242, 232, 255)); d = ImageDraw.Draw(im)
    W, H = w * SS, h * SS
    d.rectangle([0, 0, W, H], fill=frame)
    d.rectangle([0, H * 0.84, W, H], fill=(60, 96, 120))
    for x in range(0, W, int(W / 12)):
        d.line([(x, H * 0.84), (x, H)], fill=(40, 70, 92), width=SS)
    d.line([(0, H * 0.92), (W, H * 0.92)], fill=(40, 70, 92), width=SS)
    d.rectangle([0, H * 0.82, W, H * 0.845], fill=_shade(frame, 1.3))
    gx0, gy0, gx1, gy1 = 8 * SS, 8 * SS, W - 8 * SS, H * 0.82
    _glass(d, gx0, gy0, gx1, gy1, curtain=False)
    rs = np.random.RandomState(77 + items)
    cols = [(226, 80, 70), (240, 190, 60), (70, 150, 190), (240, 240, 232), (90, 170, 100), (220, 120, 170)]
    for row in range(2):                 # полки с товаром за стеклом
        yb = gy0 + (gy1 - gy0) * (0.62 + 0.3 * row)
        d.rectangle([gx0 + 6 * SS, yb, gx1 - 6 * SS, yb + 3 * SS], fill=(206, 190, 160))
        x = gx0 + 12 * SS
        while x < gx1 - 26 * SS:
            ww = rs.randint(10, 22) * SS; hh = rs.randint(14, 36) * SS
            c = cols[rs.randint(len(cols))]
            if rs.rand() < 0.5: d.rectangle([x, yb - hh, x + ww, yb], fill=c)
            else: d.ellipse([x, yb - hh, x + ww, yb], fill=c)
            x += ww + rs.randint(3, 9) * SS
    d.polygon([(gx0, gy0 + (gy1 - gy0) * 0.5), (gx1, gy0 + (gy1 - gy0) * 0.12), (gx1, gy0 + (gy1 - gy0) * 0.2), (gx0, gy0 + (gy1 - gy0) * 0.58)], fill=(150, 180, 200))
    d.rectangle([gx0, gy0 + (gy1 - gy0) * 0.24, gx1, gy0 + (gy1 - gy0) * 0.265], fill=frame)       # фрамуга
    for k in (1, 2):
        xx = gx0 + (gx1 - gx0) * k / 3.0
        d.rectangle([xx - 2 * SS, gy0, xx + 2 * SS, gy0 + (gy1 - gy0) * 0.25], fill=frame)
    d.rectangle([W / 2 - 3 * SS, gy0, W / 2 + 3 * SS, gy1], fill=frame) if items % 2 else None
    return _fin(im, w, h)


def rail(w=128, h=96):
    """кованое ограждение балкона: поручень, стойки с завитком (прозрачный фон)"""
    im = _ss(w, h, (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    W, H = w * SS, h * SS; c = (34, 34, 38, 255)
    d.rectangle([0, 0, W, 6 * SS], fill=c); d.rectangle([0, H - 8 * SS, W, H - 4 * SS], fill=c); d.rectangle([0, 14 * SS, W, 17 * SS], fill=c)
    n = 8
    for k in range(n):
        x = W * (k + 0.5) / n
        d.rectangle([x - 1.6 * SS, 6 * SS, x + 1.6 * SS, H - 8 * SS], fill=c)
        if k % 2 == 0:
            d.arc([x + 2 * SS, H * 0.36, x + W / n - 2 * SS, H * 0.36 + W / n - 4 * SS], 0, 360, fill=c, width=2 * SS)
    return _fin(im, w, h)


def lift_door(w=144, h=240):
    im = _ss(w, h, (206, 200, 188, 255)); d = ImageDraw.Draw(im)
    W, H = w * SS, h * SS
    d.rectangle([10 * SS, 26 * SS, W - 10 * SS, H], fill=(120, 124, 130))
    for sx in (0, 1):
        x0 = 14 * SS + sx * (W / 2 - 13 * SS); x1 = x0 + W / 2 - 16 * SS
        for i in range(int(x1 - x0)):
            t = i / (x1 - x0); v = int(176 + 44 * math.sin(t * math.pi))
            d.line([(x0 + i, 30 * SS), (x0 + i, H - 2 * SS)], fill=(v, v + 2, v + 6))
    d.line([(W / 2, 30 * SS), (W / 2, H)], fill=(60, 62, 66), width=SS)
    d.rectangle([W / 2 - 22 * SS, 6 * SS, W / 2 + 22 * SS, 22 * SS], fill=(20, 22, 26))
    d.polygon([(W / 2 - 6 * SS, 18 * SS), (W / 2, 9 * SS), (W / 2 + 6 * SS, 18 * SS)], fill=(240, 150, 40))
    return _fin(im, w, h)


def garage_door(w=224, h=192):
    im = _ss(w, h, (214, 216, 220, 255)); d = ImageDraw.Draw(im)
    W, H = w * SS, h * SS
    for y in range(0, H, 12 * SS):
        d.rectangle([0, y, W, y + 6 * SS], fill=(226, 228, 232)); d.rectangle([0, y + 6 * SS, W, y + 12 * SS], fill=(186, 190, 196))
    d.rectangle([0, 0, W, 8 * SS], fill=(120, 124, 130)); d.rectangle([0, 0, 6 * SS, H], fill=(120, 124, 130)); d.rectangle([W - 6 * SS, 0, W, H], fill=(120, 124, 130))
    d.rectangle([0, H - 10 * SS, W, H], fill=(236, 190, 40))
    for x in range(0, W, 24 * SS):
        d.polygon([(x, H), (x + 12 * SS, H), (x + 22 * SS, H - 10 * SS), (x + 10 * SS, H - 10 * SS)], fill=(30, 30, 34))
    return _fin(im, w, h)


def rose(w=128, h=128):
    im = _ss(w, h, (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    W = w * SS; cx = W / 2
    d.ellipse([0, 0, W, W], fill=(224, 212, 190, 255)); d.ellipse([10 * SS, 10 * SS, W - 10 * SS, W - 10 * SS], fill=(30, 40, 60, 255))
    cols = [(200, 60, 60), (60, 110, 190), (236, 190, 60), (70, 150, 110)]
    for k in range(12):
        a0, a1 = 360 * k / 12.0 + 2, 360 * (k + 1) / 12.0 - 2
        d.pieslice([14 * SS, 14 * SS, W - 14 * SS, W - 14 * SS], a0, a1, fill=cols[k % 4] + (255,))
    d.ellipse([cx - 16 * SS, cx - 16 * SS, cx + 16 * SS, cx + 16 * SS], fill=(224, 212, 190, 255)); d.ellipse([cx - 10 * SS, cx - 10 * SS, cx + 10 * SS, cx + 10 * SS], fill=(236, 190, 60, 255))
    return _fin(im, w, h)


def digits(w=320, h=44):
    im = Image.new("RGBA", (w, h), (20, 44, 78, 255)); d = ImageDraw.Draw(im)
    f = font(36)
    for k in range(10):
        d.text((k * 32 + 16, h / 2), str(k), font=f, fill=(244, 226, 170), anchor="mm")
    return im


def painting(kind, w=112, h=80):
    im = _ss(w, h, (150, 110, 60, 255)); d = ImageDraw.Draw(im)
    W, H = w * SS, h * SS; m = 6 * SS
    d.rectangle([m - SS, m - SS, W - m + SS, H - m + SS], fill=(90, 62, 30))
    for i in range(int(H - 2 * m)):
        t = i / (H - 2 * m)
        if kind == 0: c = (int(120 + 110 * t), int(180 + 40 * t), int(236 - 30 * t)) if t < 0.55 else (int(30 + 20 * t), int(120 + 60 * t), int(170 + 30 * t))
        else: c = (int(250 - 20 * t), int(170 + 40 * t), int(110 + 80 * t)) if t < 0.6 else (int(226 - 40 * t), int(200 - 30 * t), int(150 - 20 * t))
        d.line([(m, m + i), (W - m, m + i)], fill=c)
    if kind == 0:
        d.polygon([(m, H * 0.72), (W * 0.45, H * 0.62), (W * 0.6, H - m), (m, H - m)], fill=(238, 222, 180))
        d.polygon([(W * 0.62, H * 0.5), (W * 0.7, H * 0.3), (W * 0.78, H * 0.5)], fill=(250, 250, 246)); d.line([(W * 0.7, H * 0.3), (W * 0.7, H * 0.56)], fill=(60, 40, 30), width=SS)
        d.rectangle([W * 0.6, H * 0.5, W * 0.8, H * 0.56], fill=(120, 60, 40))
    else:
        d.ellipse([W * 0.56, H * 0.2, W * 0.76, H * 0.2 + W * 0.2], fill=(255, 236, 170))
        d.line([(W * 0.3, H - m), (W * 0.34, H * 0.4)], fill=(80, 56, 34), width=3 * SS)
        for a in range(-150, 31, 30):
            d.line([(W * 0.34, H * 0.4), (W * 0.34 + math.cos(math.radians(a)) * W * 0.16, H * 0.4 + math.sin(math.radians(a)) * H * 0.2 + abs(math.cos(math.radians(a))) * H * 0.08)], fill=(40, 110, 50), width=3 * SS)
    return _fin(im, w, h)


def sign(text, sub, w, h, bg, fg, size=None, border=None):
    im = Image.new("RGBA", (w, h), bg + (255,))
    d = ImageDraw.Draw(im)
    if border:
        d.rectangle([3, 3, w - 4, h - 4], outline=border, width=3)
    sz = size or int(h * (0.46 if sub else 0.6))
    f = font(sz)
    while d.textlength(text, font=f) > w - 24 and sz > 10:
        sz -= 2; f = font(sz)
    d.text((w / 2, h * (0.38 if sub else 0.5)), text, font=f, fill=fg, anchor="mm")
    if sub:
        d.text((w / 2, h * 0.76), sub, font=font(int(h * 0.2), False), fill=fg, anchor="mm")
    return im


def stripes(w, h, c0, c1, n):
    im = Image.new("RGBA", (w, h), c0 + (255,))
    d = ImageDraw.Draw(im)
    for k in range(n):
        if k % 2:
            d.rectangle([k * w // n, 0, (k + 1) * w // n - 1, h], fill=c1)
    return im


def thatch(w=192, h=96):
    a = np.zeros((h, w, 3), np.float32)
    base = np.array([186, 150, 84], np.float32)
    for x in range(w):
        col = base * (0.78 + 0.3 * rnd.rand())
        a[:, x] = col
    yy = np.linspace(0, 1, h)[:, None, None]
    a *= (0.72 + 0.28 * np.abs(np.sin(yy * math.pi * 5)))
    a += rnd.randn(h, w, 1) * 9
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.5)).convert("RGBA")
    return im


def pool(w=128, h=128):
    im = Image.new("RGBA", (w, h), (86, 196, 214, 255))
    d = ImageDraw.Draw(im)
    for k in range(0, w, 16):
        d.line([(k, 0), (k, h)], fill=(150, 226, 236), width=1)
        d.line([(0, k), (w, k)], fill=(150, 226, 236), width=1)
    return im


def roof_tex(s=256):
    a = np.zeros((s, s, 3), np.float32)
    xx, yy = np.meshgrid(np.arange(s), np.arange(s))
    rows = 8; cols = 8
    ph = (yy * rows / s) % 1.0
    row = (yy * rows // s)
    cx = ((xx * cols / s) + 0.0) % 1.0
    barrel = np.sin(cx * math.pi) ** 0.8
    shade = 0.62 + 0.38 * barrel
    shade *= 0.74 + 0.26 * ph
    tone = rnd.rand(rows, cols)[row % rows, (xx * cols // s) % cols]
    base = np.stack([188 + 36 * tone, 92 + 26 * tone, 58 + 14 * tone], -1)
    a = base * shade[..., None] + rnd.randn(s, s, 1) * 5
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.6))


VILLAS = ["VILLA AZUL", "VILLA CORAL", "VILLA PALMA", "VILLA SOL", "VILLA PERLA"]


def make_atlas():
    W, H = 2048, 1024
    atlas = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    items = []
    gold, navy, cream, white = (214, 176, 92), (20, 44, 78), (246, 240, 226), (255, 255, 255)
    items.append(("FROND", frond()))
    items.append(("WIN", window()))
    items.append(("DOOR", door()))
    # шаг 5.29: окна с разными ставнями, балконные двери, порталы, витрины, кованые ограждения, лифт, ворота, цифры номеров
    items.append(("WINA", window(shut=(112, 78, 46), frame=(244, 238, 224))))
    items.append(("WINB", window(shut=(46, 112, 78))))
    items.append(("BALC", window(176, 288, tall=True)))
    items.append(("BALCB", window(176, 288, shut=(46, 112, 78), tall=True)))
    items.append(("ADOOR", arch_door()))
    items.append(("ADOORB", arch_door(wood=(44, 86, 110))))
    items.append(("SHOPW0", shop_window(items=0)))
    items.append(("SHOPW1", shop_window(frame=(34, 78, 66), items=1)))
    items.append(("SHOPW2", shop_window(frame=(236, 232, 222), items=2)))
    items.append(("RAIL", rail()))
    items.append(("LIFT", lift_door()))
    items.append(("GARAGE", garage_door()))
    items.append(("ROSE", rose()))
    items.append(("DIGITS", digits()))
    items.append(("ART0", painting(0)))
    items.append(("ART1", painting(1)))
    SIGNS = [("CAFE", "CAFÉ CENTRAL", "desayunos · tapas", (120, 40, 44), white), ("BAKERY", "PANADERÍA", "pan · dulces", (236, 222, 190), (110, 60, 30)),
             ("PHARM", "FARMACIA", "+ 24 h", (30, 130, 70), white), ("SOUV", "SOUVENIRS", "regalos · postcards", (30, 110, 160), white),
             ("ICE", "HELADERÍA", "gelato · ice cream", (236, 120, 150), white), ("BANK", "BANCO DORADA", "cambio · exchange", navy, gold),
             ("REST", "RESTAURANTE LA PERLA", "pescado · mariscos · paella", (250, 246, 236), navy), ("MARKET", "MERCADO MUNICIPAL", "frutas · pescado · flores", (250, 246, 236), (150, 60, 30)),
             ("RENT", "RENT · ALQUILER", "golf cart · scooter · прокат", (240, 190, 40), (30, 30, 34)), ("BOATS", "BOAT RENTAL", "barcos · yates · прокат", white, navy),
             ("FARO", "CAFÉ DEL FARO", "coffee · sea view", (250, 246, 236), (160, 50, 44)), ("FIRE", "BOMBEROS", "aeropuerto", (190, 30, 34), white),
             ("RECEP", "RECEPTION", "recepción · стойка", cream, (150, 110, 40)), ("HREST", "RESTAURANT", "breakfast 7–11 · dinner 18–23", cream, (150, 110, 40)),
             ("LOUNGE", "LOBBY BAR", "cocktails · piano", cream, (150, 110, 40)), ("ARRIV", "ARRIVALS", "llegadas · прилёт", navy, white),
             ("BAGG", "BAGGAGE CLAIM", "equipaje · багаж", navy, white), ("TOWN", "AYUNTAMIENTO", "Isla Dorada", (250, 246, 236), navy),
             ("DIVE", "DIVE CENTER", "snorkel · buceo", (20, 110, 130), white), ("APART", "APARTAMENTOS", "sol y mar", (250, 246, 236), (30, 110, 160))]
    for nm, t1, t2, bg, fg in SIGNS:
        items.append((nm, sign(t1, t2, 256, 64, bg, fg, None, fg)))
    items.append(("AIRPORT", sign("ISLA DORADA  AIRPORT", None, 480, 64, navy, white, 52, gold)))
    items.append(("HOTEL", sign("GRAND HOTEL DORADA", "★ ★ ★ ★ ★   resort & spa", 416, 80, cream, (150, 110, 40), None, gold)))
    items.append(("BAR", sign("BEACH BAR", "cocktails · fresh juice · ice cream", 288, 72, (30, 120, 130), white)))
    items.append(("TICKETS", sign("TICKETS", "billetes · билеты", 224, 72, navy, white, None, gold)))
    items.append(("DEPART", sign("DEPARTURES →", "salidas · вылет", 224, 72, navy, white, None, gold)))
    items.append(("PASEO", sign("PASEO DEL MAR", None, 256, 56, (30, 80, 150), white, None, white)))
    items.append(("MARINA", sign("MARINA DORADA", "yacht club", 256, 72, white, navy, None, navy)))
    items.append(("WELCOME", sign("BIENVENIDOS · WELCOME", "Isla Dorada & Isla Perla", 384, 72, cream, navy, None, gold)))
    for k, nm in enumerate(VILLAS):
        items.append((f"VILLA{k}", sign(nm, None, 192, 48, cream, navy, None, gold)))
    sale = sign("FOR SALE", "se vende · продаётся", 224, 128, (196, 30, 36), white, 50, white)
    items.append(("SALE", sale))
    items.append(("PRIVATE", sign("PRIVATE", "propiedad privada", 256, 72, (34, 96, 60), white, None, white)))
    items.append(("PARA0", stripes(128, 32, (238, 238, 232), (36, 110, 170), 8)))
    items.append(("PARA1", stripes(128, 32, (244, 236, 210), (214, 80, 60), 8)))
    items.append(("PARA2", stripes(128, 32, (250, 246, 236), (240, 180, 40), 8)))
    items.append(("AWN0", stripes(256, 48, (250, 246, 238), (26, 92, 142), 16)))
    items.append(("AWN1", stripes(256, 48, (250, 246, 238), (176, 44, 48), 16)))
    items.append(("AWN2", stripes(256, 48, (250, 246, 238), (30, 112, 84), 16)))
    items.append(("THATCH", thatch()))
    items.append(("POOL", pool()))
    # укладка: крупные вперёд, каждой области - первое свободное место (сетка 8 точек)
    G = 8
    occ = np.zeros((H // G, W // G), bool)
    rects = {}
    for name, im in sorted(items, key=lambda t: (-t[1].size[1], -t[1].size[0])):
        w, h = im.size
        cw, ch = (w + 6 + G - 1) // G, (h + 6 + G - 1) // G
        done = False
        for gy in range(0, H // G - ch + 1):
            row = occ[gy:gy + ch]
            free = ~row.any(axis=0)
            run = 0
            for gx in range(W // G):
                run = run + 1 if free[gx] else 0
                if run >= cw:
                    x0 = gx - cw + 1
                    occ[gy:gy + ch, x0:x0 + cw] = True
                    atlas.paste(im, (x0 * G, gy * G)); rects[name] = (x0 * G, gy * G, w, h)
                    done = True; break
            if done: break
        assert done, f"атлас переполнен на {name}"
    y = max(r[1] + r[3] for r in rects.values()); rowh = 0
    # цвет прозрачных точек берётся у ближайшей непрозрачной: у листьев и кованых решёток нет чужой каймы на мелких уровнях текстуры
    from scipy import ndimage as _nd
    a = np.array(atlas)
    m = a[..., 3] == 0
    idx = _nd.distance_transform_edt(m, return_distances=False, return_indices=True)
    for c in range(3):
        a[..., c] = a[..., c][idx[0], idx[1]]
    Image.fromarray(a).save(os.path.join(TEX, "island_atlas.png"), optimize=True)
    roof_tex().save(os.path.join(TEX, "island_roof.jpg"), quality=86)
    # белая штукатурка "под мастерок": почти белая, с мягкими разводами (повторяется без шва)
    rs = np.random.RandomState(528)
    n = rs.rand(256, 256).astype(np.float32)
    from scipy import ndimage
    big = ndimage.gaussian_filter(n, 9, mode="wrap"); fine = ndimage.gaussian_filter(n, 1.2, mode="wrap")
    big = (big - big.min()) / (big.max() - big.min()); fine = (fine - fine.min()) / (fine.max() - fine.min())
    v = 236 + big * 14 + (fine - 0.5) * 9
    st = np.stack([v, v - 1, v - 4], -1).clip(0, 255).astype(np.uint8)
    Image.fromarray(st).save(os.path.join(TEX, "island_stucco.jpg"), quality=88)
    # светлый коралловый песок: мелкое зерно и редкие ракушки
    g = rs.rand(256, 256).astype(np.float32)
    grain = ndimage.gaussian_filter(g, 0.7, mode="wrap"); grain = (grain - grain.mean()) / grain.std()
    dune = ndimage.gaussian_filter(g, 14, mode="wrap"); dune = (dune - dune.mean()) / dune.std()
    v = 232 + grain * 7 + dune * 5
    sand = np.stack([v + 6, v - 4, v - 30], -1)
    sh = rs.rand(256, 256) > 0.9985
    sand[sh] = (250, 246, 236)
    Image.fromarray(sand.clip(0, 255).astype(np.uint8)).save(os.path.join(TEX, "island_sand.jpg"), quality=88)
    with open(os.path.join(HERE, "..", "src", "island_atlas.h"), "w", encoding="utf-8") as f:
        f.write("// Создано tools/make_island.py - не править руками. Области атласа assets/textures/island_atlas.png (u0, v0, u1, v1).\n#pragma once\n")
        f.write("struct IslUV { float u0, v0, u1, v1; };\n")
        for name, _ in items:
            px, py, w, h = rects[name]
            f.write(f"static const IslUV IT_{name} = {{{(px + 1.5) / W:.5f}f, {(py + 1.5) / H:.5f}f, {(px + w - 1.5) / W:.5f}f, {(py + h - 1.5) / H:.5f}f}};\n")
    print(f"атлас островов: {len(items)} областей, заполнено до y = {y + rowh} из {H}")


# ------------------------------------------------------------------ модели (палитра 8 x 8 клеток в isl_models.jpg)
PAL = {"white": (244, 244, 240), "navy": (22, 44, 82), "wood": (150, 104, 60), "red": (206, 44, 40), "glass": (52, 84, 110),
       "grey": (150, 156, 162), "teal": (30, 132, 140), "cream": (236, 222, 190), "yellow": (240, 196, 48), "dark": (40, 42, 48)}
PKEYS = list(PAL)


def pal_uv(name):
    k = PKEYS.index(name)
    return ((k % 4 + 0.5) / 4 * 0.5, (k // 4 + 0.5) / 4 * 0.5)


def models_texture():
    im = Image.new("RGB", (256, 256), (128, 128, 128))
    d = ImageDraw.Draw(im)
    for k, nm in enumerate(PKEYS):
        x, y = (k % 4) * 32, (k // 4) * 32
        d.rectangle([x, y, x + 31, y + 31], fill=PAL[nm])
    s = sign("FOR SALE", "se vende · продаётся", 256, 128, (196, 30, 36), (255, 255, 255), 56, (255, 255, 255)).convert("RGB")
    im.paste(s, (0, 128))
    im.save(os.path.join(mm.OUT, "isl_models.jpg"), quality=88)


def hull(g, L, B, Hh, col, deck, sheer=0.25, n=10, y0=-0.35):
    """лодочный корпус: нос в +z. Сечения - от кормы к носу, борт слегка развален."""
    secs = []
    for i in range(n + 1):
        t = i / n
        z = -L / 2 + L * t
        wk = (1 - max(0.0, (t - 0.45) / 0.55) ** 1.8) * (0.86 + 0.14 * min(1, t / 0.15))
        top = y0 + Hh + sheer * t * t
        secs.append((z, B / 2 * wk, top))
    u = pal_uv(col); ud = pal_uv(deck)
    for i in range(n):
        z0, w0, t0 = secs[i]; z1, w1, t1 = secs[i + 1]
        for s in (-1, 1):
            a = (s * w0 * 0.55, y0, z0); b = (s * w1 * 0.55, y0, z1); c = (s * w1, t1, z1); e = (s * w0, t0, z0)
            if s > 0: g.quad(a, b, c, e, u, u, u, u)
            else: g.quad(b, a, e, c, u, u, u, u)
        g.quad((-w0 * 0.55, y0, z0), (w0 * 0.55, y0, z0), (w1 * 0.55, y0, z1), (-w1 * 0.55, y0, z1), u, u, u, u)
        g.quad((-w0, t0 - 0.06, z0), (-w1, t1 - 0.06, z1), (w1, t1 - 0.06, z1), (w0, t0 - 0.06, z0), ud, ud, ud, ud)
    z0, w0, t0 = secs[0]
    g.quad((-w0, t0, z0), (w0, t0, z0), (w0 * 0.55, y0, z0), (-w0 * 0.55, y0, z0), u, u, u, u)
    return secs


def box(g, x0, y0, z0, x1, y1, z1, col):
    u = pal_uv(col) if isinstance(col, str) else col
    U = [u] * 4 if not isinstance(u, list) else u
    g.quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), *U)
    g.quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), *U)
    g.quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), *U)
    g.quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), *U)
    g.quad((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0), *U)
    g.quad((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), *U)


def make_models():
    models_texture()
    # шаг 5.60: лодка и яхта - готовые модели, их собирает tools/make_boats.py (isl_boat, isl_boat2, isl_yacht)
    nb = ny = 0
    g = ma.Geo()                       # буй
    n = 8
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        for (r0, y0, r1, y1, col) in ((0.2, -0.5, 0.48, -0.1, "red"), (0.48, -0.1, 0.48, 0.3, "red"), (0.48, 0.3, 0.14, 0.75, "white"), (0.14, 0.75, 0.1, 1.5, "red")):
            u = pal_uv(col)
            g.quad((math.sin(a0) * r0, y0, math.cos(a0) * r0), (math.sin(a1) * r0, y0, math.cos(a1) * r0),
                   (math.sin(a1) * r1, y1, math.cos(a1) * r1), (math.sin(a0) * r1, y1, math.cos(a0) * r1), u, u, u, u)
    box(g, -0.12, 1.5, -0.12, 0.12, 1.72, 0.12, "yellow")
    mm.write_ssm(os.path.join(mm.OUT, "isl_buoy.ssm"), [g.part("isl_models.jpg")])
    g = ma.Geo()                       # щит «продаётся» на двух стойках, лицом в +z
    for x in (-0.62, 0.62):
        box(g, x - 0.04, 0, -0.04, x + 0.04, 1.5, 0.04, "white")
    box(g, -0.72, 0.66, -0.03, 0.72, 1.46, 0.03, "white")
    U = [(0.01, 0.99), (0.99, 0.99), (0.99, 0.51), (0.01, 0.51)]
    g.quad((-0.7, 0.68, 0.035), (0.7, 0.68, 0.035), (0.7, 1.44, 0.035), (-0.7, 1.44, 0.035), *U)
    g.quad((0.7, 0.68, -0.035), (-0.7, 0.68, -0.035), (-0.7, 1.44, -0.035), (0.7, 1.44, -0.035), *U)
    mm.write_ssm(os.path.join(mm.OUT, "isl_sale.ssm"), [g.part("isl_models.jpg")])
    def wheel(g, x, y, z, r, wd, col="dark", n=10):
        """колесо: ось вдоль x"""
        u = pal_uv(col)
        for i in range(n):
            a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
            p0 = (y + math.sin(a0) * r, z + math.cos(a0) * r); p1 = (y + math.sin(a1) * r, z + math.cos(a1) * r)
            g.quad((x - wd, p0[0], p0[1]), (x + wd, p0[0], p0[1]), (x + wd, p1[0], p1[1]), (x - wd, p1[0], p1[1]), u, u, u, u)
            for sx in (-1, 1):
                g.tri((x + sx * wd, y, z), (x + sx * wd, p0[0], p0[1]), (x + sx * wd, p1[0], p1[1]), u, u, u)
    # шаг 5.29: электрокар (гольф-кар) на четверых, нос в +z
    g = ma.Geo()
    box(g, -0.6, 0.22, -1.25, 0.6, 0.42, 1.25, "white")               # платформа
    box(g, -0.58, 0.42, 0.75, 0.58, 0.82, 1.22, "white")              # передок
    box(g, -0.5, 0.82, 0.86, 0.5, 0.86, 1.1, "dark")
    box(g, -0.56, 0.42, -0.2, 0.56, 0.60, 0.3, "cream"); box(g, -0.56, 0.60, -0.26, 0.56, 1.02, -0.14, "cream")       # переднее сиденье
    box(g, -0.56, 0.42, -1.1, 0.56, 0.60, -0.6, "cream"); box(g, -0.56, 0.60, -0.6, 0.56, 1.02, -0.48, "cream")       # заднее (спиной)
    for x in (-0.56, 0.56):
        for z in (-1.18, 0.74):
            box(g, x - 0.025, 0.42, z - 0.025, x + 0.025, 1.78, z + 0.025, "dark")
    box(g, -0.66, 1.78, -1.3, 0.66, 1.85, 0.92, "teal")               # крыша
    # шаг 5.36: вместо глухого стекла - рамка (от первого лица сквозь него надо видеть дорогу); руль рисует игра
    box(g, -0.56, 1.48, 0.715, 0.56, 1.53, 0.765, "dark"); box(g, -0.5, 0.86, 0.72, 0.5, 0.90, 0.75, "dark")
    box(g, -0.3, 0.9, 0.5, -0.26, 1.0, 0.68, "dark")                  # рулевая колонка
    for x in (-0.3, 0.3): box(g, x - 0.08, 0.6, 1.22, x + 0.08, 0.72, 1.25, "yellow")
    box(g, -0.6, 0.3, -1.3, 0.6, 0.4, -1.25, "dark"); box(g, -0.6, 0.3, 1.25, 0.6, 0.4, 1.3, "dark")
    for x in (-0.56, 0.56):
        for z in (-0.85, 0.85): wheel(g, x, 0.22, z, 0.22, 0.09)
    tc, _ = mm.write_ssm(os.path.join(mm.OUT, "isl_cart.ssm"), [g.part("isl_models.jpg")])
    # скутер, нос в +z
    g = ma.Geo()
    wheel(g, 0, 0.22, 0.62, 0.22, 0.05); wheel(g, 0, 0.22, -0.58, 0.22, 0.06)
    box(g, -0.14, 0.26, -0.3, 0.14, 0.34, 0.42, "red")                # пол
    box(g, -0.16, 0.34, -0.82, 0.16, 0.74, -0.2, "red")               # корпус под сиденьем
    box(g, -0.15, 0.74, -0.86, 0.15, 0.82, -0.12, "dark")             # сиденье
    box(g, -0.17, 0.3, 0.38, 0.17, 0.98, 0.5, "red")                  # щиток
    box(g, -0.03, 0.9, 0.36, 0.03, 1.12, 0.44, "grey"); box(g, -0.3, 1.08, 0.36, 0.3, 1.12, 0.42, "dark")             # руль
    box(g, -0.08, 0.92, 0.5, 0.08, 1.06, 0.55, "yellow")              # фара
    box(g, -0.12, 0.42, 0.5, 0.12, 0.5, 0.86, "red")                  # переднее крыло
    box(g, -0.06, 0.6, -0.9, 0.06, 0.68, -0.84, "yellow")
    ts, _ = mm.write_ssm(os.path.join(mm.OUT, "isl_scooter.ssm"), [g.part("isl_models.jpg")])
    # дверь гостиничного номера: петли на оси y (x = 0), полотно уходит в +x, лицом в +z
    g = ma.Geo()
    box(g, 0.0, 0.0, -0.022, 0.92, 2.06, 0.022, "wood")
    for (y0, y1) in ((0.14, 0.92), (1.04, 1.92)):
        box(g, 0.12, y0, 0.022, 0.80, y1, 0.03, "cream"); box(g, 0.12, y0, -0.03, 0.80, y1, -0.022, "cream")
    box(g, 0.80, 0.98, -0.07, 0.86, 1.02, 0.07, "yellow")
    mm.write_ssm(os.path.join(mm.OUT, "isl_door.ssm"), [g.part("isl_models.jpg")])
    print(f"модели: лодка {nb} треуг., яхта {ny} треуг., электрокар {tc}, скутер {ts}, буй, щит, дверь")


def make_sea():
    try:
        import soundfile as sf
        from scipy import signal
    except ImportError:
        print("нет soundfile / scipy - звук не создан"); return
    sr, T = 24000, 12.0
    n = int(sr * T)
    fade = sr // 2
    m = n + fade                                   # с запасом: хвост вмешивается в начало, петля без шва
    t = np.arange(m) / sr
    def band(lo, hi, seed):
        b, a = signal.butter(2, [lo / (sr / 2), hi / (sr / 2)], "band")
        x = signal.lfilter(b, a, np.random.RandomState(seed).randn(m + n))
        return x[n // 2:n // 2 + m]
    x = np.zeros(m)
    for k, (per, ph, amp) in enumerate(((6.0, 0.0, 1.0), (4.0, 1.3, 0.7), (12.0, 2.2, 0.5))):     # периоды делят 12 с
        s = (t / per + ph / 6.283) % 1.0
        env = np.where(s < 0.28, (s / 0.28) ** 2.2, np.exp(-(s - 0.28) * 4.2))
        x += band(240, 2600, 20 + k) * env * amp + band(1800, 6000, 30 + k) * env ** 2 * amp * 0.5
    x += band(90, 500, 40) * 0.35
    k = np.linspace(0, 1, fade)
    y = x[:n].copy()
    y[:fade] = x[:fade] * np.sqrt(k) + x[n:n + fade] * np.sqrt(1 - k)
    x = y
    x = x / np.abs(x).max() * 0.8
    sf.write(os.path.join(SND, "sea.ogg"), x.astype(np.float32), sr, format="OGG", subtype="VORBIS")
    print("звук: sea.ogg", os.path.getsize(os.path.join(SND, "sea.ogg")), "байт")


if __name__ == "__main__":
    make_atlas()
    make_models()
    make_sea()
