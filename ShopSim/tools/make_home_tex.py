#!/usr/bin/env python3
"""ShopSim, шаг 5.15: текстуры, нарисованные кодом (Pillow), без сторонних материалов.
  assets/textures/wallpaper.jpg  - обои с узором (светлые: цвет задаёт игра)
  assets/textures/yard_atlas.png - ограждения и остекление балконов, бельё, цветочные ящики, двери подъездов,
                                   доска объявлений, таблички «Подъезд N» (раскладка - в CELLS ниже и в worldgen.cpp)
Запуск без параметров: python3 tools/make_home_tex.py"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
TEX = os.path.join(HERE, "..", "assets", "textures")
FONT = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf")


def font(px):
    return ImageFont.truetype(FONT, px)


def noise(im, amp, seed, alpha_keep=True):
    a = np.asarray(im).astype(np.float32)
    n = np.random.default_rng(seed).normal(0, amp, a.shape[:2])[..., None]
    a[..., :3] = np.clip(a[..., :3] + n, 0, 255)
    return Image.fromarray(a.astype(np.uint8), im.mode)


def wallpaper():
    S = 512
    im = Image.new("RGB", (S, S), (236, 234, 228))
    d = ImageDraw.Draw(im)
    c1, c2 = (214, 210, 200), (246, 245, 242)
    n = 8
    for i in range(n):                       # полосы
        x = i * S / n
        d.rectangle((x, 0, x + S / n * 0.5, S), fill=(230, 227, 220))
        d.line((x, 0, x, S), fill=c1, width=2)
        d.line((x + S / n * 0.5, 0, x + S / n * 0.5, S), fill=c2, width=2)
    for i in range(n):                       # узор: ромб с лепестками, в шахматном порядке
        for j in range(n + 1):
            cx = (i + 0.25) * S / n
            cy = (j + (0.5 if i % 2 else 0.0)) * S / n
            r = S / n * 0.2
            d.polygon([(cx, cy - r * 1.5), (cx + r * 0.7, cy), (cx, cy + r * 1.5), (cx - r * 0.7, cy)], fill=c1)
            d.ellipse((cx - r * 0.3, cy - r * 0.3, cx + r * 0.3, cy + r * 0.3), fill=c2)
            for sx in (-1, 1):
                d.ellipse((cx + sx * r * 1.0 - 3, cy - 3, cx + sx * r * 1.0 + 3, cy + 3), fill=c1)
    im = noise(im.filter(ImageFilter.GaussianBlur(0.6)), 3, 1)
    im.save(os.path.join(TEX, "wallpaper.jpg"), quality=90)
    print("wallpaper.jpg")


# ---------------------------------------------------------------------------------------------
A = 1024
CELLS = {}          # имя -> (x, y, w, h) в пикселях; печатается в конце как таблица для worldgen.cpp


def streaks(d, x0, y0, w, h, rng, col, n=14):
    for _ in range(n):
        x = x0 + int(rng.integers(2, w - 2)); l = int(rng.integers(h // 4, h))
        d.line((x, y0 + int(rng.integers(0, h // 3)), x, y0 + l), fill=col, width=int(rng.integers(1, 3)))


def rail(d, x0, y0, w, h, kind, rng):
    """ограждение балкона: 256 x 128"""
    if kind == 0:       # бетонный экран с потёками
        d.rectangle((x0, y0, x0 + w, y0 + h), fill=(176, 172, 164, 255))
        d.rectangle((x0, y0, x0 + w, y0 + 8), fill=(120, 118, 112, 255))
        streaks(d, x0, y0 + 8, w, h - 8, rng, (146, 140, 130, 255))
        streaks(d, x0, y0 + 8, w, h - 8, rng, (150, 110, 80, 255), 5)
    elif kind in (1, 6, 7):   # крашеный лист: сине-зелёный, жёлтый, сурик
        base = {1: (64, 122, 132), 6: (196, 170, 84), 7: (132, 62, 44)}[kind]
        d.rectangle((x0, y0, x0 + w, y0 + h), fill=base + (255,))
        for k in range(4):
            x = x0 + k * w // 4
            d.line((x, y0, x, y0 + h), fill=tuple(int(v * 0.7) for v in base) + (255,), width=3)
        d.rectangle((x0, y0, x0 + w, y0 + 7), fill=(60, 60, 62, 255))
        for _ in range(26):     # облупилась краска
            x, y = x0 + int(rng.integers(0, w)), y0 + int(rng.integers(10, h))
            r = int(rng.integers(2, 9))
            d.ellipse((x - r, y - r // 2, x + r, y + r // 2), fill=(150, 146, 138, 255) if rng.random() < 0.6 else (120, 78, 54, 255))
        streaks(d, x0, y0 + 8, w, h - 8, rng, tuple(int(v * 0.8) for v in base) + (255,), 10)
    elif kind == 2:     # профлист
        for x in range(w):
            v = 196 + int(34 * np.sin(x / 8.0 * np.pi))
            d.line((x0 + x, y0, x0 + x, y0 + h), fill=(v, v, v + 4, 255))
        d.rectangle((x0, y0, x0 + w, y0 + 6), fill=(90, 92, 96, 255))
    elif kind == 3:     # вагонка
        for k in range(16):
            x = x0 + k * w // 16
            v = int(rng.integers(-14, 14))
            d.rectangle((x, y0, x + w // 16 - 1, y0 + h), fill=(150 + v, 104 + v, 64 + v, 255))
            d.line((x, y0, x, y0 + h), fill=(84, 56, 34, 255), width=2)
        d.rectangle((x0, y0, x0 + w, y0 + 7), fill=(96, 66, 42, 255))
    elif kind == 4:     # сайдинг
        for k in range(8):
            y = y0 + k * h // 8
            d.rectangle((x0, y, x0 + w, y + h // 8), fill=(232, 232, 226, 255))
            d.line((x0, y + h // 8 - 2, x0 + w, y + h // 8 - 2), fill=(176, 176, 170, 255), width=2)
    elif kind == 5:     # решётка из прутьев с полосой (сквозная)
        d.rectangle((x0, y0, x0 + w, y0 + 7), fill=(52, 54, 58, 255))
        d.rectangle((x0, y0 + h - 8, x0 + w, y0 + h), fill=(52, 54, 58, 255))
        for k in range(22):
            x = x0 + 4 + k * (w - 8) // 21
            d.rectangle((x - 1, y0, x + 2, y0 + h), fill=(58, 60, 64, 255))
        d.rectangle((x0, y0 + h // 2 - 16, x0 + w, y0 + h // 2 + 22), fill=(96, 110, 96, 255))
        streaks(d, x0, y0 + h // 2 - 16, w, 38, rng, (80, 90, 78, 255), 8)


def glazing(d, x0, y0, w, h, kind, rng):
    """остекление: 256 x 160; стекло - тёмное, с отражением неба; за стеклом шторы и хлам"""
    frame = [(226, 224, 216), (240, 240, 240), (110, 80, 58), (206, 200, 186)][kind]
    n = [5, 3, 4, 4][kind]
    fw = [7, 9, 7, 6][kind]
    for i in range(n):
        xa, xb = x0 + i * w // n, x0 + (i + 1) * w // n
        for y in range(h):
            t = y / h
            v = (int(70 + 80 * (1 - t)), int(96 + 80 * (1 - t)), int(120 + 80 * (1 - t)))
            d.line((xa, y0 + y, xb, y0 + y), fill=v + (255,))
        q = rng.random()
        if q < 0.35:        # занавеска
            col = [(226, 220, 204), (190, 150, 140), (150, 170, 190), (214, 200, 150)][int(rng.integers(0, 4))]
            d.rectangle((xa + 2, y0 + 4, xb - 2, y0 + int(h * rng.uniform(0.6, 1.0))), fill=col + (255,))
            for k in range(3):
                x = xa + (k + 1) * (xb - xa) // 4
                d.line((x, y0 + 4, x, y0 + h * 0.6), fill=tuple(int(c * 0.86) for c in col) + (255,), width=2)
        elif q < 0.5:       # фанера или фольга
            d.rectangle((xa + 2, y0 + h // 2, xb - 2, y0 + h), fill=(170, 140, 100, 255))
        d.line((xa + 6, y0 + h - 8, xb - 8, y0 + 10), fill=(200, 220, 236, 255), width=1)
    for i in range(n + 1):
        x = min(x0 + i * w // n, x0 + w - fw // 2 - 1)
        d.rectangle((x - fw // 2, y0, x + fw // 2, y0 + h), fill=frame + (255,))
    d.rectangle((x0, y0, x0 + w, y0 + fw), fill=frame + (255,))
    d.rectangle((x0, y0 + h - fw, x0 + w, y0 + h), fill=frame + (255,))
    if kind in (0, 2):
        d.rectangle((x0, y0 + h // 3, x0 + w, y0 + h // 3 + fw - 2), fill=frame + (255,))


def laundry(d, x0, y0, w, h, rng):
    """бельё на верёвке: 256 x 96, фон прозрачный"""
    d.line((x0, y0 + 5, x0 + w, y0 + 5), fill=(60, 60, 60, 255), width=2)
    x = x0 + 6
    cols = [(236, 236, 232), (200, 60, 60), (60, 100, 170), (240, 200, 80), (120, 170, 120), (230, 150, 170), (70, 70, 80), (250, 250, 250), (150, 110, 170)]
    while x < x0 + w - 30:
        c = cols[int(rng.integers(0, len(cols)))]
        k = int(rng.integers(0, 4))
        if k == 0:      # простыня / полотенце
            ww, hh = int(rng.integers(34, 64)), int(rng.integers(50, h - 10))
            d.rectangle((x, y0 + 5, x + ww, y0 + 5 + hh), fill=c + (255,))
            d.line((x + ww // 3, y0 + 5, x + ww // 3, y0 + 5 + hh), fill=tuple(int(v * 0.86) for v in c) + (255,), width=2)
            if rng.random() < 0.5:
                d.rectangle((x, y0 + hh - 6, x + ww, y0 + hh), fill=tuple(int(v * 0.7) for v in c) + (255,))
        elif k == 1:    # футболка
            ww, hh = 40, 52
            d.polygon([(x, y0 + 8), (x + 10, y0 + 5), (x + 30, y0 + 5), (x + 40, y0 + 8), (x + 44, y0 + 26), (x + 34, y0 + 28), (x + 33, y0 + hh), (x + 7, y0 + hh), (x + 6, y0 + 28), (x - 4, y0 + 26)], fill=c + (255,))
        elif k == 2:    # штаны
            ww, hh = 30, int(rng.integers(60, h - 8))
            d.rectangle((x, y0 + 5, x + ww, y0 + 22), fill=c + (255,))
            d.rectangle((x, y0 + 22, x + 13, y0 + hh), fill=c + (255,))
            d.rectangle((x + 17, y0 + 22, x + ww, y0 + hh), fill=c + (255,))
        else:           # носки и мелочь
            ww = 26
            for q in range(3):
                d.rectangle((x + q * 9, y0 + 5, x + q * 9 + 6, y0 + 26), fill=c + (255,))
        d.rectangle((x + 2, y0 + 1, x + 5, y0 + 9), fill=(196, 150, 90, 255))        # прищепки
        d.rectangle((x + ww - 6, y0 + 1, x + ww - 3, y0 + 9), fill=(196, 150, 90, 255))
        x += ww + int(rng.integers(5, 14))


def flowers(d, x0, y0, w, h, rng, box=(120, 84, 56)):
    d.rectangle((x0 + 4, y0 + h - 22, x0 + w - 4, y0 + h - 2), fill=box + (255,))
    d.line((x0 + 4, y0 + h - 22, x0 + w - 4, y0 + h - 22), fill=(70, 48, 32, 255), width=2)
    for _ in range(90):
        x, y = x0 + int(rng.integers(8, w - 8)), y0 + int(rng.integers(8, h - 20))
        d.ellipse((x - 5, y - 4, x + 5, y + 4), fill=(52 + int(rng.integers(0, 40)), 110 + int(rng.integers(0, 50)), 44, 255))
    for _ in range(40):
        x, y = x0 + int(rng.integers(8, w - 8)), y0 + int(rng.integers(6, h - 26))
        c = [(220, 50, 60), (240, 120, 160), (250, 220, 70), (240, 240, 240), (200, 80, 200)][int(rng.integers(0, 5))]
        d.ellipse((x - 4, y - 4, x + 4, y + 4), fill=c + (255,))


def door(im, d, x0, y0, w, h, kind, rng):
    base = [(104, 108, 112), (112, 72, 50)][kind]
    d.rectangle((x0, y0, x0 + w, y0 + h), fill=(70, 72, 74, 255))                    # коробка
    d.rectangle((x0 + 10, y0 + 10, x0 + w - 10, y0 + h), fill=base + (255,))
    hi, lo = tuple(min(255, int(v * 1.14)) for v in base), tuple(int(v * 0.78) for v in base)
    for (a, b, c, e) in [(26, 30, w - 26, h * 0.42), (26, h * 0.47, w - 26, h - 24)]:      # филёнки
        d.rectangle((x0 + a, y0 + b, x0 + c, y0 + e), outline=lo + (255,), width=3)
        d.line((x0 + a + 3, y0 + b + 3, x0 + c - 3, y0 + b + 3), fill=hi + (255,), width=2)
    for k in range(7):                                                               # заклёпки и потёртости
        d.ellipse((x0 + 16, y0 + 30 + k * (h - 60) // 6 - 3, x0 + 22, y0 + 30 + k * (h - 60) // 6 + 3), fill=lo + (255,))
    d.rectangle((x0 + w - 44, y0 + h * 0.50, x0 + w - 32, y0 + h * 0.60), fill=(40, 40, 42, 255))      # ручка
    d.rectangle((x0 + w - 70, y0 + h * 0.36, x0 + w - 28, y0 + h * 0.46), fill=(48, 50, 54, 255))      # домофон
    d.rectangle((x0 + w - 66, y0 + h * 0.37, x0 + w - 32, y0 + h * 0.40), fill=(30, 60, 44, 255))
    for i in range(3):
        for j in range(3):
            d.ellipse((x0 + w - 64 + i * 11, y0 + h * 0.41 + j * 5, x0 + w - 59 + i * 11, y0 + h * 0.41 + j * 5 + 3), fill=(170, 174, 178, 255))
    for _ in range(4 if kind == 0 else 2):                                           # объявления на двери
        px, py = x0 + int(rng.integers(34, w - 110)), y0 + int(rng.integers(60, int(h * 0.4)))
        pw, ph = int(rng.integers(34, 60)), int(rng.integers(26, 46))
        d.rectangle((px, py, px + pw, py + ph), fill=(238, 234, 220, 255))
        for q in range(3):
            d.line((px + 4, py + 6 + q * 8, px + pw - 6, py + 6 + q * 8), fill=(90, 90, 96, 255), width=2)
    streaks(d, x0 + 12, y0 + int(h * 0.6), w - 24, int(h * 0.4), rng, lo + (255,), 12)
    d.rectangle((x0 + 10, y0 + h - 22, x0 + w - 10, y0 + h), fill=tuple(int(v * 0.6) for v in base) + (255,))    # отбойник


def board(d, x0, y0, w, h, rng):
    d.rectangle((x0, y0, x0 + w, y0 + h), fill=(110, 78, 50, 255))
    d.rectangle((x0 + 8, y0 + 8, x0 + w - 8, y0 + h - 8), fill=(150, 116, 78, 255))
    d.rectangle((x0 + 8, y0 + 8, x0 + w - 8, y0 + 34), fill=(46, 84, 150, 255))
    d.text((x0 + w // 2, y0 + 21), "ИНФОРМАЦИЯ", font=font(18), fill=(255, 255, 255, 255), anchor="mm")
    for _ in range(9):
        px, py = x0 + int(rng.integers(14, w - 80)), y0 + int(rng.integers(40, h - 70))
        pw, ph = int(rng.integers(44, 76)), int(rng.integers(40, 62))
        c = [(244, 242, 232), (250, 236, 150), (236, 244, 250), (250, 214, 200)][int(rng.integers(0, 4))]
        d.rectangle((px, py, px + pw, py + ph), fill=c + (255,))
        d.rectangle((px + 4, py + 4, px + pw - 4, py + 10), fill=(60, 60, 70, 255))
        for q in range(4):
            d.line((px + 4, py + 16 + q * 7, px + pw - int(rng.integers(4, 20)), py + 16 + q * 7), fill=(110, 110, 118, 255), width=2)
        d.ellipse((px + pw // 2 - 2, py + 1, px + pw // 2 + 2, py + 5), fill=(200, 40, 40, 255))


def atlas():
    im = Image.new("RGBA", (A, A), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(515)
    for k in range(8):                                  # ограждения: 2 ряда по 4
        x, y = (k % 4) * 256, (k // 4) * 128
        rail(d, x, y, 256, 128, k, rng)
        CELLS["rail%d" % k] = (x, y, 256, 128)
    for k in range(4):                                  # остекление
        glazing(d, k * 256, 256, 256, 160, k, rng)
        CELLS["glaze%d" % k] = (k * 256, 256, 256, 160)
    for k in range(4):                                  # бельё
        laundry(d, k * 256, 420, 256, 96, rng)
        CELLS["laundry%d" % k] = (k * 256, 420, 256, 96)
    for k in range(2):                                  # цветочные ящики
        flowers(d, k * 256, 520, 256, 72, rng, [(120, 84, 56), (60, 110, 80)][k])
        CELLS["flowers%d" % k] = (k * 256, 520, 256, 72)
    # коврик через перила и лыжи / санки на балконе
    d.rectangle((512 + 20, 524, 512 + 150, 590), fill=(150, 40, 46, 255))
    d.rectangle((512 + 30, 534, 512 + 140, 580), outline=(230, 200, 140, 255), width=3)
    for q in range(4):
        d.polygon([(512 + 44 + q * 26, 557), (512 + 54 + q * 26, 545), (512 + 64 + q * 26, 557), (512 + 54 + q * 26, 569)], fill=(230, 200, 140, 255))
    CELLS["rug"] = (512 + 20, 524, 130, 66)
    for k in range(2):                                  # двери подъезда
        door(im, d, k * 256, 608, 256, 416, k, rng)
        CELLS["door%d" % k] = (k * 256, 608, 256, 416)
    board(d, 512, 608, 256, 200, rng)
    CELLS["board"] = (512, 608, 256, 200)
    for k in range(6):                                  # таблички «Подъезд N»
        y = 816 + k * 34
        d.rectangle((512, y, 767, y + 32), fill=(34, 76, 150, 255))
        d.rectangle((514, y + 2, 765, y + 30), outline=(255, 255, 255, 255), width=2)
        d.text((640, y + 16), "ПОДЪЕЗД %d" % (k + 1), font=font(21), fill=(255, 255, 255, 255), anchor="mm")
        CELLS["plate%d" % k] = (512, y, 256, 32)
    # правая колонка: табличка про дверь, граффити, объявления на стене
    d.rectangle((768, 608, 1023, 668), fill=(244, 240, 226, 255))
    d.rectangle((770, 610, 1021, 666), outline=(180, 40, 40, 255), width=3)
    d.text((896, 628), "УВАЖАЕМЫЕ ЖИЛЬЦЫ!", font=font(15), fill=(180, 40, 40, 255), anchor="mm")
    d.text((896, 650), "закрывайте дверь — берегите тепло", font=font(11), fill=(40, 40, 46, 255), anchor="mm")
    CELLS["notice"] = (768, 608, 256, 60)
    g = Image.new("RGBA", (256, 120), (0, 0, 0, 0))
    gd = ImageDraw.Draw(g)
    pts = [(10, 90), (30, 30), (50, 90), (70, 30), (95, 90), (120, 40), (150, 86), (176, 30), (200, 88), (240, 50)]
    gd.line(pts, fill=(30, 30, 34, 230), width=7, joint="curve")
    gd.line([(20, 104), (236, 100)], fill=(190, 40, 46, 220), width=5)
    im.alpha_composite(g.filter(ImageFilter.GaussianBlur(0.7)), (768, 676))
    CELLS["graffiti"] = (768, 676, 256, 120)
    for _ in range(7):                                  # объявления, наклеенные на стену
        px, py = 768 + int(rng.integers(6, 180)), 804 + int(rng.integers(4, 60))
        pw, ph = int(rng.integers(44, 70)), int(rng.integers(34, 54))
        c = [(244, 242, 232), (250, 236, 150), (236, 244, 250)][int(rng.integers(0, 3))]
        d.rectangle((px, py, px + pw, py + ph), fill=c + (255,))
        for q in range(4):
            d.line((px + 4, py + 6 + q * 7, px + pw - 6, py + 6 + q * 7), fill=(100, 100, 108, 255), width=2)
        for q in range(pw // 8):
            d.line((px + 4 + q * 8, py + ph - 9, px + 4 + q * 8, py + ph), fill=(120, 120, 126, 255), width=1)
    CELLS["ads"] = (768, 804, 256, 116)
    # номер дома: синяя табличка с белой цифрой (цифра - для вида)
    for k in range(3):
        x = 768 + k * 84
        d.rectangle((x, 928, x + 80, 1020), fill=(30, 70, 150, 255))
        d.rectangle((x + 3, 931, x + 77, 1017), outline=(255, 255, 255, 255), width=2)
        d.text((x + 40, 974), ["12", "7А", "34"][k], font=font(40), fill=(255, 255, 255, 255), anchor="mm")
        CELLS["house%d" % k] = (x, 928, 80, 92)
    # грязь и шум, затем расширяем цвет в прозрачные области (чтобы на мипах не было чёрных кромок)
    a = np.asarray(im).astype(np.float32)
    a[..., :3] = np.clip(a[..., :3] + np.random.default_rng(9).normal(0, 4, (A, A, 1)), 0, 255)
    rgb, al = a[..., :3].copy(), a[..., 3]
    known = al > 0
    for _ in range(6):
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            sh = np.roll(rgb, (dy, dx), (0, 1)); kn = np.roll(known, (dy, dx), (0, 1))
            m = (~known) & kn
            rgb[m] = sh[m]; known = known | m
    a[..., :3] = rgb
    Image.fromarray(a.astype(np.uint8), "RGBA").save(os.path.join(TEX, "yard_atlas.png"))
    print("yard_atlas.png", os.path.getsize(os.path.join(TEX, "yard_atlas.png")))
    for kname, (x, y, w, h) in CELLS.items():
        print("  %-10s %4d %4d %4d %4d" % (kname, x, y, w, h))


if __name__ == "__main__":
    wallpaper()
    atlas()
