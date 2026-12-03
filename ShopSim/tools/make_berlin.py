#!/usr/bin/env python3
"""Шаг 5.30: текстуры Берлина - фасады (полосами по этажам), Рейхстаг, песчаник, атлас вывесок и флагов.

Фасадная текстура 1024 x 1024 - это 4 полосы по 256 точек, в каждой 4 пролёта по 256 точек (сетка 4 x 4, как у фасадов
Самары: по ней игра показывает комнаты за стёклами). Рядом пишется маска окон <имя>_mask.png. Игра кладёт
на каждый этаж стены свою полосу и повторяет её по горизонтали (berlin.inc).

    python3 tools/make_berlin.py          # из корня проекта
"""
import math
import os
import random

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
TEX = os.path.join(HERE, "..", "assets", "textures")
SRC = os.path.join(HERE, "..", "src")
FONT = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf")
FONT_R = os.path.join(HERE, "..", "assets", "fonts", "DejaVuSans.ttf")
SS = 2


def font(size, bold=True):
    return ImageFont.truetype(FONT if bold else FONT_R, size)


def noise(im, amp, seed=1):
    a = np.asarray(im).astype(np.int16)
    rng = np.random.default_rng(seed)
    n = rng.normal(0, amp, a.shape[:2])
    a = a + n[:, :, None] if a.shape[2] == 3 else a
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))


def shade(c, k):
    return tuple(max(0, min(255, int(v * k))) for v in c)


MASK = None        # рисунок маски окон для текущей текстуры: R - стекло, G - плотность штор, B - рисунок штор


def glass(d, box, base=(52, 66, 84), frame=None, cross=(1, 2), curtain=0, arch=False):
    """стекло: в цвете - тёмное с отражением неба, в маске - область, за которой игра показывает комнату.
    curtain: 0 - без штор (конторы, витрины), 1 - шторы по бокам, 2 - тюль на всё окно"""
    x0, y0, x1, y1 = box
    if arch:
        r = (x1 - x0) / 2
        d.pieslice([x0, y0, x1, y0 + 2 * r], 180, 360, fill=shade(base, 1.25))
        yb = y0 + r
    else:
        yb = y0
    d.rectangle([x0, yb, x1, y1], fill=base)
    for i in range(int(y1 - yb)):                       # небо отражается сверху светлее
        k = 1.35 - 0.5 * i / max(1, (y1 - yb))
        d.line([x0, yb + i, x1, yb + i], fill=shade(base, k))
    d.polygon([(x0, yb + (y1 - yb) * 0.55), (x0 + (x1 - x0) * 0.5, yb), (x0 + (x1 - x0) * 0.72, yb), (x0, yb + (y1 - yb) * 0.8)], fill=shade(base, 1.6))
    if MASK is not None:
        m = MASK
        gcol = (255, 150, 200) if curtain == 2 else (255, 0, 0)
        if arch:
            m.pieslice([x0 + 2 * SS, y0 + 2 * SS, x1 - 2 * SS, y0 + 2 * r - 2 * SS], 180, 360, fill=gcol)
        m.rectangle([x0 + 2 * SS, yb + (0 if arch else 2 * SS), x1 - 2 * SS, y1 - 2 * SS], fill=gcol)
        if curtain == 1:
            cw = (x1 - x0) * 0.24
            m.rectangle([x0 + 2 * SS, yb + 2 * SS, x0 + cw, y1 - 2 * SS], fill=(255, 235, 170))
            m.rectangle([x1 - cw, yb + 2 * SS, x1 - 2 * SS, y1 - 2 * SS], fill=(255, 235, 230))
    if frame:
        if arch:
            d.arc([x0, y0, x1, y0 + 2 * r], 180, 360, fill=frame, width=3 * SS)
            d.line([x0, yb, x1, yb], fill=frame, width=2 * SS)
        d.rectangle([x0, yb, x1, y1], outline=frame, width=3 * SS)
        nx, ny = cross
        for i in range(1, nx):
            x = x0 + (x1 - x0) * i / nx
            d.line([x, y0 if arch else yb, x, y1], fill=frame, width=2 * SS)
            if MASK is not None:
                MASK.line([x, y0, x, y1], fill=(0, 0, 0), width=2 * SS)
        for i in range(1, ny):
            y = yb + (y1 - yb) * i / ny
            d.line([x0, y, x1, y], fill=frame, width=2 * SS)
            if MASK is not None:
                MASK.line([x0, y, x1, y], fill=(0, 0, 0), width=2 * SS)


def band_image(specs, seed, name):
    """4 полосы по 4 пролёта, пролёт 256 x 256; рядом пишется маска окон <имя>_mask.png"""
    global MASK
    W = H = 1024 * SS
    im = Image.new("RGB", (W, H), (200, 190, 170))
    mk = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(im)
    MASK = ImageDraw.Draw(mk)
    bw = bh = 256 * SS
    for k, fn in enumerate(specs):
        for b in range(4):
            random.seed(seed * 100 + k * 10 + b)
            fn(d, b * bw, k * bh, bw, bh)
    MASK = None
    im = noise(im.resize((1024, 1024), Image.LANCZOS), 3.0, seed)
    im.save(os.path.join(TEX, name), quality=88)
    mk.resize((1024, 1024), Image.BOX).save(os.path.join(TEX, name.replace(".jpg", "_mask.png")), optimize=True)


def joints(d, x, y, w, h, col, rows, stagger=True, vert=3):
    for r in range(rows + 1):
        yy = y + h * r / rows
        d.line([x, yy, x + w, yy], fill=col, width=SS)
    if vert:
        for r in range(rows):
            off = (w / vert) * (0.5 if (stagger and r % 2) else 0.0)
            for c in range(vert + 1):
                xx = x + off + w * c / vert
                if x <= xx <= x + w:
                    d.line([xx, y + h * r / rows, xx, y + h * (r + 1) / rows], fill=col, width=SS)


def ledge(d, x, y, w, t, col):
    """карниз-полка: светлая кромка сверху, тень снизу"""
    d.rectangle([x, y, x + w, y + t], fill=shade(col, 1.1))
    d.line([x, y, x + w, y], fill=shade(col, 1.2), width=SS)
    d.rectangle([x, y + t, x + w, y + t + 3 * SS], fill=shade(col, 0.7))


def rail(d, x0, y0, x1, y1, col=(40, 42, 46)):
    d.line([x0, y0, x1, y0], fill=col, width=2 * SS); d.line([x0, y1, x1, y1], fill=col, width=2 * SS)
    n = max(4, int((x1 - x0) / (7 * SS)))
    for i in range(n + 1):
        xx = x0 + (x1 - x0) * i / n
        d.line([xx, y0, xx, y1], fill=col, width=SS)


def sign(d, x0, y0, x1, y1, bg, fg):
    d.rectangle([x0, y0, x1, y1], fill=bg)
    for i in range(random.randint(3, 6)):
        xx = x0 + (x1 - x0) * (0.12 + 0.13 * i)
        d.rectangle([xx, y0 + (y1 - y0) * 0.3, xx + (x1 - x0) * 0.08, y1 - (y1 - y0) * 0.3], fill=fg)


SAND = (216, 200, 166)
STUCCO = (238, 232, 214)
MOD = (226, 218, 198)
PLATTE = (208, 202, 190)
GOV = (228, 226, 220)
BRICK = (196, 150, 96)


# ---- A: исторический песчаник
def a0(d, x, y, w, h):
    c = SAND
    d.rectangle([x, y, x + w, y + h], fill=c)
    joints(d, x, y, w, h, shade(c, 0.92), 9)
    for px in (x, x + w * 0.94):                        # лопатки по краям пролёта
        d.rectangle([px, y, px + w * 0.06, y + h], fill=shade(c, 1.05)); d.line([px + w * 0.06 if px == x else px, y, px + w * 0.06 if px == x else px, y + h], fill=shade(c, 0.78), width=SS)
    wx0, wx1, wy0, wy1 = x + w * 0.33, x + w * 0.67, y + h * 0.2, y + h * 0.8
    d.rectangle([wx0 - 10 * SS, wy0 - 10 * SS, wx1 + 10 * SS, wy1 + 6 * SS], fill=shade(c, 1.1), outline=shade(c, 0.74), width=SS)
    d.polygon([(wx0 - 16 * SS, wy0 - 10 * SS), (x + w * 0.5, wy0 - 30 * SS), (wx1 + 16 * SS, wy0 - 10 * SS)], fill=shade(c, 1.14), outline=shade(c, 0.7))
    glass(d, [wx0, wy0, wx1, wy1], frame=(238, 234, 224), cross=(2, 3), curtain=1)
    ledge(d, wx0 - 14 * SS, wy1 + 6 * SS, wx1 - wx0 + 28 * SS, 6 * SS, c)
    for cx in (wx0 - 6 * SS, wx1 - 4 * SS):
        d.rectangle([cx, wy1 + 14 * SS, cx + 10 * SS, wy1 + 26 * SS], fill=shade(c, 1.05), outline=shade(c, 0.72))
    ledge(d, x, y + h - 10 * SS, w, 6 * SS, c)


def a1(d, x, y, w, h):
    c = shade(SAND, 0.95)
    d.rectangle([x, y, x + w, y + h], fill=c)
    for r in range(7):
        yy = y + h * r / 7
        d.rectangle([x, yy, x + w, yy + 6 * SS], fill=shade(c, 0.7))
        d.line([x, yy + 7 * SS, x + w, yy + 7 * SS], fill=shade(c, 1.1), width=SS)
        for k in range(3):
            xx = x + w * (k + (0.5 if r % 2 else 0)) / 2
            d.rectangle([xx - 2 * SS, yy, xx + 2 * SS, yy + h / 7], fill=shade(c, 0.76))
    bx0, bx1 = x + w * 0.29, x + w * 0.71
    d.pieslice([bx0 - 12 * SS, y + h * 0.14 - 12 * SS, bx1 + 12 * SS, y + h * 0.14 + (bx1 - bx0) + 12 * SS], 180, 360, fill=shade(c, 1.12), outline=shade(c, 0.68))
    d.rectangle([bx0 - 12 * SS, y + h * 0.14 + (bx1 - bx0) / 2, bx1 + 12 * SS, y + h * 0.9], fill=shade(c, 1.12), outline=shade(c, 0.68))
    glass(d, [bx0, y + h * 0.14, bx1, y + h * 0.88], base=(46, 58, 74), frame=(74, 60, 44), cross=(2, 2), arch=True)
    d.polygon([(x + w * 0.5 - 9 * SS, y + h * 0.14 - 16 * SS), (x + w * 0.5 + 9 * SS, y + h * 0.14 - 16 * SS), (x + w * 0.5 + 6 * SS, y + h * 0.14 + 8 * SS), (x + w * 0.5 - 6 * SS, y + h * 0.14 + 8 * SS)], fill=shade(c, 1.18), outline=shade(c, 0.66))
    d.rectangle([x, y + h * 0.9, x + w, y + h], fill=shade(c, 0.78))
    ledge(d, x, y, w, 7 * SS, SAND)


def a2(d, x, y, w, h):
    c = shade(SAND, 0.97)
    d.rectangle([x, y, x + w, y + h], fill=c)
    joints(d, x, y, w, h, shade(c, 0.9), 6)
    ledge(d, x, y, w, 7 * SS, SAND)
    sign(d, x + w * 0.1, y + h * 0.07, x + w * 0.9, y + h * 0.17, random.choice([(40, 46, 60), (96, 30, 34), (30, 70, 50), (24, 24, 28)]), (226, 200, 130))
    d.rectangle([x + w * 0.06, y + h * 0.19, x + w * 0.94, y + h * 0.91], fill=shade(c, 0.66))
    glass(d, [x + w * 0.09, y + h * 0.21, x + w * 0.62, y + h * 0.88], base=(60, 74, 90), frame=(40, 40, 44), cross=(2, 1))
    glass(d, [x + w * 0.66, y + h * 0.21, x + w * 0.91, y + h * 0.9], base=(54, 66, 82), frame=(40, 40, 44), cross=(1, 2))
    d.rectangle([x + w * 0.09, y + h * 0.78, x + w * 0.62, y + h * 0.88], fill=(54, 50, 46))
    d.rectangle([x, y + h * 0.91, x + w, y + h], fill=shade(c, 0.72))


def a3(d, x, y, w, h):
    c = SAND
    d.rectangle([x, y, x + w, y + h], fill=c)
    ledge(d, x, y, w, 10 * SS, c)
    for i in range(12):
        bx = x + w * (i + 0.5) / 12
        d.rectangle([bx - 5 * SS, y + h * 0.08, bx + 5 * SS, y + h * 0.3], fill=shade(c, 1.1), outline=shade(c, 0.7))
    ledge(d, x, y + h * 0.3, w, 8 * SS, c)
    d.rectangle([x, y + h * 0.36, x + w, y + h * 0.4], fill=shade(c, 0.8))
    for i in range(24):
        d.rectangle([x + w * i / 24 + 2 * SS, y + h * 0.4, x + w * (i + 0.55) / 24, y + h * 0.45], fill=shade(c, 1.06))
    joints(d, x, y + h * 0.47, w, h * 0.53, shade(c, 0.9), 5)


# ---- B: доходный дом (штукатурка), мансарда
def b_win(d, cx, y0, y1, hw, c, style):
    d.rectangle([cx - hw - 8 * SS, y0 - 8 * SS, cx + hw + 8 * SS, y1 + 5 * SS], fill=(250, 248, 240), outline=shade(c, 0.74), width=SS)
    if style == 0:
        d.polygon([(cx - hw - 14 * SS, y0 - 8 * SS), (cx, y0 - 28 * SS), (cx + hw + 14 * SS, y0 - 8 * SS)], fill=(250, 248, 240), outline=shade(c, 0.7))
    else:
        d.pieslice([cx - hw - 12 * SS, y0 - 30 * SS, cx + hw + 12 * SS, y0 + 14 * SS], 180, 360, fill=(250, 248, 240), outline=shade(c, 0.7))
        d.rectangle([cx - hw - 8 * SS, y0 - 8 * SS, cx + hw + 8 * SS, y0], fill=(250, 248, 240))
    glass(d, [cx - hw, y0, cx + hw, y1], frame=(252, 252, 248), cross=(2, 3), curtain=random.choice([1, 1, 2]))
    ledge(d, cx - hw - 12 * SS, y1 + 5 * SS, 2 * hw + 24 * SS, 5 * SS, (244, 240, 228))


def b0(d, x, y, w, h):
    c = STUCCO
    d.rectangle([x, y, x + w, y + h], fill=c)
    for k in (0.27, 0.73):
        b_win(d, x + w * k, y + h * 0.24, y + h * 0.8, w * 0.1, c, 0)
    ledge(d, x, y + h - 10 * SS, w, 6 * SS, (248, 244, 232))


def b1(d, x, y, w, h):
    c = STUCCO
    d.rectangle([x, y, x + w, y + h], fill=c)
    b_win(d, x + w * 0.27, y + h * 0.24, y + h * 0.8, w * 0.1, c, 1)
    cx = x + w * 0.73
    d.rectangle([cx - w * 0.11 - 8 * SS, y + h * 0.2, cx + w * 0.11 + 8 * SS, y + h * 0.9], fill=(250, 248, 240), outline=shade(c, 0.74))
    glass(d, [cx - w * 0.11, y + h * 0.24, cx + w * 0.11, y + h * 0.9], frame=(252, 252, 248), cross=(2, 3), curtain=2)
    d.rectangle([cx - w * 0.2, y + h * 0.9, cx + w * 0.2, y + h * 0.94], fill=(214, 208, 196)); d.rectangle([cx - w * 0.2, y + h * 0.94, cx + w * 0.2, y + h * 0.96], fill=shade(c, 0.66))
    rail(d, cx - w * 0.19, y + h * 0.68, cx + w * 0.19, y + h * 0.9)
    for i in range(5):
        d.ellipse([cx - w * 0.17 + i * w * 0.075, y + h * 0.64, cx - w * 0.17 + i * w * 0.075 + 12 * SS, y + h * 0.64 + 10 * SS], fill=random.choice([(220, 60, 80), (240, 180, 60), (200, 80, 160)]))


def b2(d, x, y, w, h):
    c = shade(STUCCO, 0.94)
    d.rectangle([x, y, x + w, y + h], fill=c)
    for r in range(5):
        d.line([x, y + h * r / 5, x + w, y + h * r / 5], fill=shade(c, 0.82), width=2 * SS)
    ledge(d, x, y, w, 7 * SS, (248, 244, 232))
    fr = random.choice([(46, 78, 60), (96, 44, 38), (40, 52, 80), (60, 46, 34)])
    sign(d, x + w * 0.06, y + h * 0.07, x + w * 0.62, y + h * 0.17, fr, (236, 220, 170))
    glass(d, [x + w * 0.07, y + h * 0.2, x + w * 0.6, y + h * 0.86], base=(58, 70, 86), frame=fr, cross=(2, 1))
    d.rectangle([x + w * 0.07, y + h * 0.76, x + w * 0.6, y + h * 0.86], fill=shade(fr, 0.8))
    d.rectangle([x + w * 0.69, y + h * 0.16, x + w * 0.92, y + h * 0.92], fill=(98, 68, 46), outline=(58, 40, 26), width=2 * SS)
    glass(d, [x + w * 0.72, y + h * 0.2, x + w * 0.89, y + h * 0.46], frame=(58, 40, 26), cross=(2, 1))
    for py in (0.52, 0.72):
        d.rectangle([x + w * 0.72, y + h * py, x + w * 0.89, y + h * (py + 0.16)], outline=(58, 40, 26), width=SS)
    d.rectangle([x, y + h * 0.92, x + w, y + h], fill=shade(c, 0.68))


def b3(d, x, y, w, h):
    c = (112, 116, 122)                                 # цинковая мансарда со слуховым окном
    d.rectangle([x, y, x + w, y + h], fill=c)
    for i in range(9):
        xx = x + w * i / 8
        d.line([xx, y + h * 0.06, xx, y + h * 0.86], fill=shade(c, 0.8), width=2 * SS)
        d.line([xx + 2 * SS, y + h * 0.06, xx + 2 * SS, y + h * 0.86], fill=shade(c, 1.15), width=SS)
    d.rectangle([x, y, x + w, y + h * 0.06], fill=shade(c, 0.7))
    cx = x + w * 0.5
    d.rectangle([cx - w * 0.17, y + h * 0.22, cx + w * 0.17, y + h * 0.84], fill=(240, 238, 230), outline=(150, 150, 150), width=SS)
    d.polygon([(cx - w * 0.2, y + h * 0.22), (cx, y + h * 0.08), (cx + w * 0.2, y + h * 0.22)], fill=shade(c, 0.9), outline=shade(c, 0.6))
    glass(d, [cx - w * 0.12, y + h * 0.3, cx + w * 0.12, y + h * 0.8], frame=(252, 252, 248), cross=(2, 2), curtain=1)
    d.rectangle([x, y + h * 0.86, x + w, y + h * 0.92], fill=(236, 232, 220)); d.rectangle([x, y + h * 0.92, x + w, y + h], fill=shade(STUCCO, 0.96))
    ledge(d, x, y + h * 0.86, w, 8 * SS, (244, 240, 228))


# ---- C: современный камень и панельный дом
def c0(d, x, y, w, h):
    d.rectangle([x, y, x + w, y + h], fill=MOD)
    joints(d, x, y, w, h, shade(MOD, 0.93), 4, stagger=False, vert=4)
    for k in (0.25, 0.75):
        cx = x + w * k
        box = [cx - w * 0.105, y + h * 0.12, cx + w * 0.105, y + h * 0.9]
        d.rectangle([box[0] - 6 * SS, box[1] - 6 * SS, box[2] + 6 * SS, box[3] + 6 * SS], fill=shade(MOD, 0.7))
        glass(d, box, base=(44, 56, 72), frame=(96, 84, 60), cross=(1, 2))
        rail(d, box[0], box[3] - h * 0.2, box[2], box[3], (110, 96, 70))
    d.line([x, y + h - 2 * SS, x + w, y + h - 2 * SS], fill=shade(MOD, 0.82), width=2 * SS)


def c1(d, x, y, w, h):
    d.rectangle([x, y, x + w, y + h], fill=shade(MOD, 0.97))
    joints(d, x, y, w, h, shade(MOD, 0.9), 3, stagger=False, vert=4)
    box = [x + w * 0.16, y + h * 0.1, x + w * 0.84, y + h * 0.93]
    d.rectangle([box[0] - 8 * SS, box[1] - 8 * SS, box[2] + 8 * SS, box[3]], fill=shade(MOD, 0.68))
    glass(d, box, base=(50, 62, 78), frame=(104, 88, 60), cross=(3, 2))
    sign(d, x + w * 0.3, y + h * 0.14, x + w * 0.7, y + h * 0.22, (30, 30, 34), (220, 196, 130))
    d.rectangle([x, y + h * 0.93, x + w, y + h], fill=shade(MOD, 0.66))


def c2(d, x, y, w, h):
    c = PLATTE
    d.rectangle([x, y, x + w, y + h], fill=c)
    d.rectangle([x, y, x + w, y + h], outline=shade(c, 0.7), width=2 * SS)
    glass(d, [x + w * 0.1, y + h * 0.18, x + w * 0.46, y + h * 0.64], base=(56, 68, 84), frame=(246, 246, 242), cross=(2, 1), curtain=1)
    # лоджия: тёмный проём, окно в глубине, цветной экран
    d.rectangle([x + w * 0.54, y + h * 0.12, x + w * 0.94, y + h * 0.92], fill=shade(c, 0.62))
    glass(d, [x + w * 0.58, y + h * 0.18, x + w * 0.9, y + h * 0.62], base=(46, 56, 70), frame=(230, 230, 226), cross=(2, 1), curtain=2)
    pc = random.choice([(214, 190, 120), (150, 176, 196), (196, 150, 130), (170, 190, 150)])
    d.rectangle([x + w * 0.54, y + h * 0.66, x + w * 0.94, y + h * 0.92], fill=pc, outline=shade(pc, 0.7), width=SS)
    d.rectangle([x + w * 0.08, y + h * 0.66, x + w * 0.48, y + h * 0.92], fill=shade(c, 0.93), outline=shade(c, 0.74))


def c3(d, x, y, w, h):
    c = shade(PLATTE, 0.84)
    d.rectangle([x, y, x + w, y + h], fill=c)
    sign(d, x, y + h * 0.03, x + w, y + h * 0.17, random.choice([(34, 86, 130), (150, 40, 44), (40, 110, 70), (230, 150, 30)]), (250, 250, 250))
    glass(d, [x + w * 0.04, y + h * 0.21, x + w * 0.96, y + h * 0.9], base=(60, 72, 88), frame=(214, 218, 224), cross=(3, 1))
    d.rectangle([x, y + h * 0.9, x + w, y + h], fill=(88, 86, 82))


# ---- D: стекло, бетон правительственных зданий, кирпичная арка виадука
def d0(d, x, y, w, h):
    glass(d, [x, y, x + w, y + h * 0.8], base=(74, 104, 128))
    d.rectangle([x, y + h * 0.8, x + w, y + h], fill=(58, 76, 92))
    for i in range(3):
        xx = x + w * i / 2
        d.rectangle([xx - 3 * SS, y, xx + 3 * SS, y + h], fill=(196, 202, 208))
        if MASK is not None:
            MASK.rectangle([xx - 4 * SS, y, xx + 4 * SS, y + h], fill=(0, 0, 0))
    d.rectangle([x, y + h - 5 * SS, x + w, y + h], fill=(196, 202, 208))
    d.rectangle([x, y + h * 0.8 - 2 * SS, x + w, y + h * 0.8 + 2 * SS], fill=(170, 178, 186))


def d1(d, x, y, w, h):
    glass(d, [x, y + h * 0.1, x + w, y + h * 0.94], base=(64, 86, 104))
    for i in range(3):
        xx = x + w * i / 2
        d.rectangle([xx - 4 * SS, y, xx + 4 * SS, y + h], fill=(120, 126, 134))
        if MASK is not None:
            MASK.rectangle([xx - 5 * SS, y, xx + 5 * SS, y + h], fill=(0, 0, 0))
    d.rectangle([x, y, x + w, y + h * 0.1], fill=(150, 156, 164))
    d.rectangle([x, y + h * 0.94, x + w, y + h], fill=(80, 82, 86))


def d2(d, x, y, w, h):
    glass(d, [x + w * 0.09, y + h * 0.1, x + w * 0.91, y + h], base=(84, 108, 126))
    d.rectangle([x, y, x + w * 0.09, y + h], fill=GOV); d.rectangle([x + w * 0.91, y, x + w, y + h], fill=GOV)
    d.rectangle([x, y, x + w, y + h * 0.1], fill=GOV)
    d.line([x, y + h * 0.1, x + w, y + h * 0.1], fill=shade(GOV, 0.78), width=2 * SS)
    for i in range(1, 4):
        xx = x + w * 0.09 + w * 0.82 * i / 4
        d.line([xx, y + h * 0.1, xx, y + h], fill=(206, 210, 214), width=3 * SS)
    for i in range(1, 3):
        d.line([x + w * 0.09, y + h * (0.1 + 0.3 * i), x + w * 0.91, y + h * (0.1 + 0.3 * i)], fill=(190, 196, 202), width=2 * SS)


def d3(d, x, y, w, h):
    d.rectangle([x, y, x + w, y + h], fill=BRICK)
    for r in range(24):
        yy = y + h * r / 24
        d.line([x, yy, x + w, yy], fill=shade(BRICK, 0.8), width=SS)
        for c in range(9):
            xx = x + w * (c + (0.5 if r % 2 else 0)) / 8
            d.line([xx, yy, xx, yy + h / 24], fill=shade(BRICK, 0.8), width=SS)
    x0, x1, top = x + w * 0.12, x + w * 0.88, y + h * 0.14
    d.pieslice([x0 - 12 * SS, top - 12 * SS, x1 + 12 * SS, top + (x1 - x0) + 12 * SS], 180, 360, fill=shade(BRICK, 0.72))
    d.rectangle([x0 - 12 * SS, top + (x1 - x0) / 2, x1 + 12 * SS, y + h], fill=shade(BRICK, 0.72))
    glass(d, [x0, top, x1, y + h * 0.96], base=(54, 64, 78), frame=(40, 40, 44), cross=(4, 1), arch=True)
    sign(d, x + w * 0.3, y + h * 0.56, x + w * 0.7, y + h * 0.64, (30, 30, 34), (236, 220, 170))
    ledge(d, x, y, w, 9 * SS, BRICK)


def reichstag():
    global MASK
    W = H = 1024 * SS
    c = (214, 200, 170)
    im = Image.new("RGB", (W, H), c)
    mk = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(im)
    MASK = ImageDraw.Draw(mk)
    bw = 256 * SS
    for b in range(4):
        x = b * bw
        # главный ордер: 0..512
        y, h = 0, 512 * SS
        joints(d, x, y, bw, h, shade(c, 0.92), 16)
        ledge(d, x, y, bw, h * 0.035, c)
        for px in (x - bw * 0.07, x + bw * 0.93):       # полуколонны по краям пролёта
            for i in range(int(bw * 0.14)):
                k = 0.8 + 0.42 * math.sin(math.pi * i / (bw * 0.14))
                d.line([px + i, y + h * 0.1, px + i, y + h * 0.96], fill=shade(c, k))
            d.rectangle([px - 4 * SS, y + h * 0.05, px + bw * 0.14 + 4 * SS, y + h * 0.1], fill=shade(c, 1.12), outline=shade(c, 0.7))
            d.rectangle([px - 3 * SS, y + h * 0.96, px + bw * 0.14 + 3 * SS, y + h], fill=shade(c, 1.05), outline=shade(c, 0.72))
            for i in range(5):
                d.arc([px + bw * 0.14 * i / 5, y + h * 0.055, px + bw * 0.14 * (i + 1) / 5, y + h * 0.1], 0, 180, fill=shade(c, 0.7), width=SS)
        gb = [x + bw * 0.34, y + h * 0.1, x + bw * 0.66, y + h * 0.27]
        d.rectangle([gb[0] - 8 * SS, gb[1] - 6 * SS, gb[2] + 8 * SS, gb[3] + 8 * SS], fill=shade(c, 1.1), outline=shade(c, 0.72))
        glass(d, gb, frame=(90, 84, 70), cross=(2, 2))
        cx, r = x + bw * 0.5, bw * 0.2
        top = y + h * 0.36
        d.pieslice([cx - r - 12 * SS, top - 12 * SS, cx + r + 12 * SS, top + 2 * r + 12 * SS], 180, 360, fill=shade(c, 1.1), outline=shade(c, 0.7))
        d.rectangle([cx - r - 12 * SS, top + r, cx + r + 12 * SS, y + h * 0.9], fill=shade(c, 1.1), outline=shade(c, 0.7))
        glass(d, [cx - r, top, cx + r, y + h * 0.84], base=(44, 56, 72), frame=(90, 84, 70), cross=(3, 4), arch=True)
        d.polygon([(cx - 8 * SS, top - 14 * SS), (cx + 8 * SS, top - 14 * SS), (cx + 5 * SS, top + 6 * SS), (cx - 5 * SS, top + 6 * SS)], fill=shade(c, 1.15), outline=shade(c, 0.7))
        for i in range(7):                              # балюстрада под окном
            bx = cx - r + 2 * r * (i + 0.5) / 7
            d.rectangle([bx - 3 * SS, y + h * 0.85, bx + 3 * SS, y + h * 0.9], fill=shade(c, 1.1), outline=shade(c, 0.7))
        d.rectangle([cx - r - 12 * SS, y + h * 0.9, cx + r + 12 * SS, y + h * 0.92], fill=shade(c, 1.12), outline=shade(c, 0.7))
        # руст первого этажа: 512..768
        y, h = 512 * SS, 256 * SS
        cc = shade(c, 0.93)
        d.rectangle([x, y, x + bw, y + h], fill=cc)
        for r_ in range(8):
            yy = y + h * r_ / 8
            d.rectangle([x, yy, x + bw, yy + 5 * SS], fill=shade(cc, 0.72))
            d.line([x, yy + 6 * SS, x + bw, yy + 6 * SS], fill=shade(cc, 1.1), width=SS)
            for cix in range(3):
                xx = x + bw * (cix + (0.5 if r_ % 2 else 0.0)) / 2
                d.rectangle([xx - 2 * SS, yy, xx + 2 * SS, yy + h / 8], fill=shade(cc, 0.76))
        r = bw * 0.16
        glass(d, [cx - r, y + h * 0.26, cx + r, y + h * 0.8], base=(44, 54, 68), frame=(60, 56, 50), cross=(3, 3), arch=True)
        d.rectangle([x, y + h * 0.9, x + bw, y + h], fill=shade(cc, 0.8))
        d.rectangle([x, y, x + bw, y + 8 * SS], fill=shade(c, 1.12))
        # аттик: 768..896
        y, h = 768 * SS, 128 * SS
        d.rectangle([x, y, x + bw, y + h], fill=c)
        for i in range(9):
            bx = x + bw * (i + 0.5) / 9
            d.rectangle([bx - 5 * SS, y + h * 0.08, bx + 5 * SS, y + h * 0.4], fill=shade(c, 1.1), outline=shade(c, 0.7))
        d.rectangle([x, y, x + bw, y + h * 0.08], fill=shade(c, 1.14)); d.rectangle([x, y + h * 0.4, x + bw, y + h * 0.48], fill=shade(c, 1.12), outline=shade(c, 0.74))
        d.rectangle([x + bw * 0.1, y + h * 0.56, x + bw * 0.9, y + h * 0.8], outline=shade(c, 0.76), width=2 * SS)
        d.rectangle([x, y + h * 0.86, x + bw, y + h * 0.93], fill=shade(c, 1.12))
        for i in range(20):
            d.rectangle([x + bw * i / 20 + 2 * SS, y + h * 0.93, x + bw * (i + 0.55) / 20, y + h], fill=shade(c, 0.82))
        # гладкая кладка: 896..1024
        y, h = 896 * SS, 128 * SS
        d.rectangle([x, y, x + bw, y + h], fill=c)
        joints(d, x, y, bw, h, shade(c, 0.9), 4)
    MASK = None
    mk.resize((1024, 1024), Image.BOX).save(os.path.join(TEX, "berlin_reich_mask.png"), optimize=True)
    im = im.resize((1024, 1024), Image.LANCZOS)
    return noise(im, 3.0, 77)


def stone():
    S = 512 * SS
    c = (214, 200, 170)
    im = Image.new("RGB", (S, S), c)
    d = ImageDraw.Draw(im)
    rnd = random.Random(5)
    rows = 8
    for r in range(rows):
        y0 = S * r / rows
        cols = 4
        for k in range(cols + 1):
            x0 = S * (k - (0.5 if r % 2 else 0)) / cols
            col = shade(c, rnd.uniform(0.93, 1.06))
            d.rectangle([x0, y0, x0 + S / cols, y0 + S / rows], fill=col, outline=shade(c, 0.8), width=SS)
    im = im.filter(ImageFilter.GaussianBlur(0.6 * SS)).resize((512, 512), Image.LANCZOS)
    return noise(im, 4.0, 9)


def water():
    """спокойная речная вода: тёмно-зелёная, с мелкой рябью; плитка повторяется без шва"""
    S = 256
    rng = np.random.default_rng(3)
    a = np.zeros((S, S))
    yy, xx = np.mgrid[0:S, 0:S]
    for k in range(18):
        fx, fy = rng.integers(1, 7), rng.integers(2, 12)
        a += np.sin(2 * np.pi * (fx * xx + fy * yy) / S + rng.uniform(0, 6.28)) * rng.uniform(0.3, 1.0) / (fx + fy) ** 0.5
    a = (a - a.min()) / (a.max() - a.min())
    base = np.array([44, 70, 74]); hi = np.array([96, 126, 132])
    img = base[None, None, :] + (hi - base)[None, None, :] * (a[:, :, None] ** 2.2)
    return Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))


# ---------------------------------------------------------------- атлас вывесок и флагов (с прозрачностью)
class Atlas:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        self.x = self.y = self.row = 0
        self.regs = []

    def add(self, name, img):
        img = img.convert("RGBA")
        if self.x + img.width + 2 > self.w:
            self.x = 0; self.y += self.row + 4; self.row = 0
        assert self.y + img.height <= self.h, name
        self.im.paste(img, (self.x, self.y))
        self.regs.append((name, self.x, self.y, img.width, img.height))
        self.x += img.width + 4; self.row = max(self.row, img.height)


def text_img(text, w, h, bg, fg, size, border=None, bold=True):
    im = Image.new("RGBA", (w * SS, h * SS), bg)
    d = ImageDraw.Draw(im)
    f = font(size * SS, bold)
    while d.textlength(text, font=f) > w * SS * 0.94 and size > 6:
        size -= 1; f = font(size * SS, bold)
    bb = d.textbbox((0, 0), text, font=f)
    d.text(((w * SS - (bb[2] - bb[0])) / 2 - bb[0], (h * SS - (bb[3] - bb[1])) / 2 - bb[1]), text, font=f, fill=fg)
    if border:
        d.rectangle([0, 0, w * SS - 1, h * SS - 1], outline=border, width=2 * SS)
    return im.resize((w, h), Image.LANCZOS)


def flag(cols, vertical=False, w=160, h=96):
    im = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(im)
    n = len(cols)
    for i, c in enumerate(cols):
        if vertical:
            d.rectangle([w * i / n, 0, w * (i + 1) / n, h], fill=c)
        else:
            d.rectangle([0, h * i / n, w, h * (i + 1) / n], fill=c)
    return im


def make_atlas():
    A = Atlas(1024, 1024)
    A.add("DDV", text_img("DEM DEUTSCHEN VOLKE", 768, 64, (206, 192, 160, 255), (92, 74, 48, 255), 44))
    A.add("SOVIET", text_img("ВЕЧНАЯ СЛАВА ГЕРОЯМ, ПАВШИМ В БОЯХ ЗА СВОБОДУ И НЕЗАВИСИМОСТЬ СОВЕТСКОГО СОЮЗА", 1000, 40, (196, 190, 180, 255), (150, 116, 40, 255), 24))
    A.add("FLAG_DE", flag([(20, 20, 20), (214, 30, 34), (250, 204, 30)]))
    eu = flag([(20, 50, 150)])
    d = ImageDraw.Draw(eu)
    for i in range(12):
        a = i * math.pi / 6
        cx, cy = 80 + math.cos(a) * 30, 48 + math.sin(a) * 30
        d.regular_polygon((cx, cy, 5), 5, rotation=0, fill=(250, 210, 40))
    A.add("FLAG_EU", eu)
    be = flag([(214, 30, 34), (250, 250, 250), (250, 250, 250), (250, 250, 250), (214, 30, 34)])
    d = ImageDraw.Draw(be); d.ellipse([62, 28, 98, 68], fill=(30, 30, 30))
    A.add("FLAG_BERLIN", be)
    us = flag([(190, 30, 50) if i % 2 == 0 else (250, 250, 250) for i in range(13)])
    d = ImageDraw.Draw(us); d.rectangle([0, 0, 64, 51], fill=(40, 50, 110))
    for r in range(5):
        for c in range(6):
            d.ellipse([5 + c * 10, 5 + r * 9, 8 + c * 10, 8 + r * 9], fill=(250, 250, 250))
    A.add("FLAG_US", us)
    uk = flag([(20, 40, 120)])
    d = ImageDraw.Draw(uk)
    d.line([0, 0, 160, 96], fill=(250, 250, 250), width=18); d.line([0, 96, 160, 0], fill=(250, 250, 250), width=18)
    d.line([0, 0, 160, 96], fill=(200, 20, 40), width=7); d.line([0, 96, 160, 0], fill=(200, 20, 40), width=7)
    d.rectangle([66, 0, 94, 96], fill=(250, 250, 250)); d.rectangle([0, 34, 160, 62], fill=(250, 250, 250))
    d.rectangle([72, 0, 88, 96], fill=(200, 20, 40)); d.rectangle([0, 40, 160, 56], fill=(200, 20, 40))
    A.add("FLAG_UK", uk)
    A.add("FLAG_FR", flag([(30, 50, 140), (250, 250, 250), (220, 40, 50)], vertical=True))
    A.add("FLAG_RU", flag([(250, 250, 250), (30, 60, 160), (210, 40, 40)]))
    A.add("FLAG_PL", flag([(250, 250, 250), (214, 30, 60)]))
    # знаки: метро, городская электричка, остановка автобуса
    def sign(shape, bg, letter, fg, size=96):
        im = Image.new("RGBA", (size * SS, size * SS), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        if shape == "sq":
            d.rounded_rectangle([2 * SS, 2 * SS, size * SS - 2 * SS, size * SS - 2 * SS], 8 * SS, fill=bg)
        else:
            d.ellipse([2 * SS, 2 * SS, size * SS - 2 * SS, size * SS - 2 * SS], fill=bg, outline=fg if shape == "ring" else None, width=5 * SS)
        f = font(int(size * 0.68) * SS)
        bb = d.textbbox((0, 0), letter, font=f)
        d.text(((size * SS - (bb[2] - bb[0])) / 2 - bb[0], (size * SS - (bb[3] - bb[1])) / 2 - bb[1]), letter, font=f, fill=fg)
        return im.resize((size, size), Image.LANCZOS)
    A.add("SIGN_U", sign("sq", (20, 70, 160, 255), "U", (250, 250, 250, 255)))
    A.add("SIGN_S", sign("circle", (0, 130, 60, 255), "S", (250, 250, 250, 255)))
    A.add("SIGN_H", sign("ring", (250, 220, 40, 255), "H", (0, 110, 60, 255)))
    A.add("STATION", text_img("Brandenburger Tor", 384, 56, (250, 250, 250, 255), (20, 20, 20, 255), 34, border=(20, 20, 20, 255)))
    A.add("AIRPORT", text_img("✈ BER Airport · FEX", 384, 56, (20, 70, 160, 255), (250, 250, 250, 255), 30))
    NAMES = ["Platz der Republik", "Scheidemannstraße", "Ebertstraße", "Straße des 17. Juni", "Unter den Linden", "Pariser Platz", "Wilhelmstraße",
             "Dorotheenstraße", "Behrenstraße", "Platz des 18. März", "Friedrich-Ebert-Platz", "Reichstagufer", "Paul-Löbe-Allee", "Hannah-Arendt-Straße"]
    for i, n in enumerate(NAMES):
        A.add("ST%d" % i, text_img(n, 320, 44, (250, 250, 250, 255), (16, 16, 16, 255), 27, border=(16, 16, 16, 255), bold=False))
    # туристический щит с планом, афишная тумба, бронзовая дверь
    im = Image.new("RGBA", (128 * SS, 128 * SS), (240, 240, 236, 255)); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 128 * SS, 22 * SS], fill=(20, 70, 160)); d.text((8 * SS, 3 * SS), "i  Berlin", font=font(14 * SS), fill=(250, 250, 250))
    d.rectangle([8 * SS, 30 * SS, 120 * SS, 120 * SS], fill=(214, 226, 200))
    d.line([8 * SS, 70 * SS, 120 * SS, 62 * SS], fill=(250, 250, 250), width=5 * SS); d.line([70 * SS, 30 * SS, 76 * SS, 120 * SS], fill=(250, 250, 250), width=4 * SS)
    d.polygon([(8 * SS, 34 * SS), (60 * SS, 30 * SS), (70 * SS, 44 * SS), (8 * SS, 52 * SS)], fill=(120, 170, 220))
    d.ellipse([52 * SS, 60 * SS, 62 * SS, 70 * SS], fill=(220, 40, 40))
    A.add("INFO", im.resize((128, 128), Image.LANCZOS))
    im = Image.new("RGBA", (256 * SS, 128 * SS), (236, 230, 214, 255)); d = ImageDraw.Draw(im)
    PC = [(200, 50, 50), (40, 90, 160), (240, 190, 40), (40, 130, 90), (120, 60, 140), (30, 30, 34)]
    for i in range(6):
        d.rectangle([(4 + i * 42) * SS, 8 * SS, (42 + i * 42) * SS, 120 * SS], fill=PC[i])
        d.text(((8 + i * 42) * SS, 16 * SS), ["OPER", "KINO", "JAZZ", "EXPO", "TANZ", "ROCK"][i], font=font(11 * SS), fill=(250, 250, 250))
        d.rectangle([(9 + i * 42) * SS, 44 * SS, (37 + i * 42) * SS, 100 * SS], fill=shade(PC[i], 1.4))
    A.add("POSTERS", im.resize((256, 128), Image.LANCZOS))
    im = Image.new("RGBA", (128 * SS, 224 * SS), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    br = (92, 70, 44)
    d.pieslice([4 * SS, 4 * SS, 124 * SS, 124 * SS], 180, 360, fill=br); d.rectangle([4 * SS, 64 * SS, 124 * SS, 224 * SS], fill=br)
    d.line([64 * SS, 20 * SS, 64 * SS, 224 * SS], fill=shade(br, 0.6), width=3 * SS)
    for cx0 in (12, 70):
        for ry in (78, 130, 180):
            d.rectangle([cx0 * SS, ry * SS, (cx0 + 46) * SS, (ry + 40) * SS], outline=shade(br, 1.5), width=2 * SS)
    d.arc([14 * SS, 14 * SS, 114 * SS, 114 * SS], 180, 360, fill=shade(br, 1.5), width=2 * SS)
    A.add("PORTAL", im.resize((128, 224), Image.LANCZOS))
    # указатель «в аэропорт»: синяя стела с самолётом - стоит у каждого места, откуда можно уехать домой
    im = Image.new("RGBA", (112 * SS, 224 * SS), (20, 70, 160, 255)); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 112 * SS - 1, 224 * SS - 1], outline=(250, 250, 250), width=3 * SS)
    f = font(64 * SS)
    d.text((56 * SS, 44 * SS), "✈", font=f, fill=(250, 250, 250), anchor="mm")
    d.text((56 * SS, 104 * SS), "BER", font=font(34 * SS), fill=(250, 250, 250), anchor="mm")
    d.text((56 * SS, 138 * SS), "Flughafen", font=font(17 * SS), fill=(250, 250, 250), anchor="mm")
    d.rectangle([10 * SS, 158 * SS, 102 * SS, 160 * SS], fill=(250, 250, 250))
    d.text((56 * SS, 180 * SS), "В аэропорт", font=font(15 * SS), fill=(255, 226, 120), anchor="mm")
    d.text((56 * SS, 202 * SS), "и в Самару", font=font(15 * SS), fill=(255, 226, 120), anchor="mm")
    A.add("TOTEM", im.resize((112, 224), Image.LANCZOS))
    # струя фонтана
    im = Image.new("RGBA", (64, 128), (0, 0, 0, 0)); px = im.load()
    for y in range(128):
        for x in range(64):
            sp = 4 + 24 * (y / 128.0) ** 1.6
            a = max(0.0, 1 - abs(x - 32) / sp)
            px[x, y] = (236, 246, 252, int(200 * a * (0.5 + 0.5 * y / 128)))
    A.add("JET", im)
    # прозрачные точки берут цвет ближайших непрозрачных, чтобы на краях не было тёмной каймы
    arr = np.asarray(A.im).copy()
    A.im = Image.fromarray(arr)
    A.im.save(os.path.join(TEX, "berlin_atlas.png"), optimize=True)
    with open(os.path.join(SRC, "berlin_atlas.h"), "w", encoding="utf-8") as f:
        f.write("// создано tools/make_berlin.py - не править руками\n#pragma once\nstruct BerUV { float u0, v0, u1, v1; };\n")
        for name, x, y, w, h in A.regs:
            f.write("static const BerUV BT_%s = {%.5ff, %.5ff, %.5ff, %.5ff};\n" % (name, (x + 0.5) / A.w, (y + 0.5) / A.h, (x + w - 0.5) / A.w, (y + h - 0.5) / A.h))
        f.write("static const BerUV* const BT_STREET[%d] = {%s};\n" % (len(NAMES), ", ".join("&BT_ST%d" % i for i in range(len(NAMES)))))
        f.write("static const char* const BT_STREET_NAME[%d] = {%s};\n" % (len(NAMES), ", ".join('"%s"' % n for n in NAMES)))
    print("атлас Берлина: %d областей, заполнено до y = %d" % (len(A.regs), A.y + A.row))


# ================================================================ шаг 5.32: Пекин
CJK = "/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc"      # шрифт с иероглифами нужен только при сборке текстур (apt install fonts-noto-cjk)


def cjk(size):
    try:
        return ImageFont.truetype(CJK, size)
    except Exception:
        return font(size)


GREYB = (150, 152, 156)
MONU = (232, 214, 170)


def brick(d, x, y, w, h, c, rows=20):
    d.rectangle([x, y, x + w, y + h], fill=c)
    for r in range(rows):
        yy = y + h * r / rows
        d.line([x, yy, x + w, yy], fill=shade(c, 0.82), width=SS)
        for k in range(11):
            xx = x + w * (k + (0.5 if r % 2 else 0)) / 10
            d.line([xx, yy, xx, yy + h / rows], fill=shade(c, 0.84), width=SS)


def j0(d, x, y, w, h):          # хутун: серый кирпич, окно с красной рамой или красная дверь
    brick(d, x, y, w, h, GREYB)
    d.rectangle([x, y, x + w, y + h * 0.07], fill=shade(GREYB, 0.7))
    b = (x // w) % 4
    if b == 1:
        d.rectangle([x + w * 0.3, y + h * 0.22, x + w * 0.7, y + h * 0.95], fill=(150, 40, 34), outline=(90, 24, 20), width=3 * SS)
        d.line([x + w * 0.5, y + h * 0.22, x + w * 0.5, y + h * 0.95], fill=(90, 24, 20), width=2 * SS)
        for cx in (0.45, 0.55):
            d.ellipse([x + w * cx - 5 * SS, y + h * 0.58, x + w * cx + 5 * SS, y + h * 0.58 + 10 * SS], fill=(214, 170, 60))
        d.rectangle([x + w * 0.26, y + h * 0.14, x + w * 0.74, y + h * 0.22], fill=(60, 64, 70))
        for cx in (0.27, 0.73):
            d.rectangle([x + w * cx - 9 * SS, y + h * 0.84, x + w * cx + 9 * SS, y + h * 0.95], fill=(196, 196, 190), outline=(120, 120, 120))
        d.text((x + w * 0.5, y + h * 0.18), "福", font=cjk(11 * SS), fill=(214, 170, 60), anchor="mm")
    elif b == 3:
        d.rectangle([x + w * 0.36, y + h * 0.34, x + w * 0.64, y + h * 0.62], fill=(190, 40, 36))
        d.text((x + w * 0.5, y + h * 0.48), "福", font=cjk(34 * SS), fill=(236, 200, 80), anchor="mm")
    else:
        box = [x + w * 0.3, y + h * 0.3, x + w * 0.7, y + h * 0.72]
        d.rectangle([box[0] - 6 * SS, box[1] - 6 * SS, box[2] + 6 * SS, box[3] + 6 * SS], fill=(150, 40, 34))
        glass(d, box, base=(58, 64, 72), frame=(120, 34, 30), cross=(4, 3), curtain=2)
    d.rectangle([x, y + h * 0.95, x + w, y + h], fill=shade(GREYB, 0.72))


def j1(d, x, y, w, h):          # здания у площади: тёплый камень, высокие окна между лопатками
    c = MONU
    d.rectangle([x, y, x + w, y + h], fill=c)
    joints(d, x, y, w, h, shade(c, 0.94), 6, stagger=False, vert=2)
    for px in (x, x + w * 0.9):
        d.rectangle([px, y, px + w * 0.1, y + h], fill=shade(c, 1.06)); d.line([px + (w * 0.1 if px == x else 0), y, px + (w * 0.1 if px == x else 0), y + h], fill=shade(c, 0.78), width=SS)
    for k in (0.33, 0.67):
        cx = x + w * k
        box = [cx - w * 0.085, y + h * 0.12, cx + w * 0.085, y + h * 0.88]
        d.rectangle([box[0] - 6 * SS, box[1] - 6 * SS, box[2] + 6 * SS, box[3] + 6 * SS], fill=shade(c, 1.1), outline=shade(c, 0.72))
        glass(d, box, base=(50, 60, 74), frame=(110, 96, 70), cross=(2, 4), curtain=1)
    ledge(d, x, y + h - 10 * SS, w, 6 * SS, c)


def j2(d, x, y, w, h):          # первый этаж монументального здания: цоколь, двери
    c = shade(MONU, 0.95)
    d.rectangle([x, y, x + w, y + h], fill=c)
    joints(d, x, y, w, h, shade(c, 0.9), 5)
    ledge(d, x, y, w, 8 * SS, MONU)
    box = [x + w * 0.24, y + h * 0.16, x + w * 0.76, y + h * 0.92]
    d.rectangle([box[0] - 8 * SS, box[1] - 8 * SS, box[2] + 8 * SS, box[3]], fill=shade(c, 0.7))
    glass(d, box, base=(48, 58, 72), frame=(120, 100, 60), cross=(3, 3))
    d.rectangle([x, y + h * 0.92, x + w, y + h], fill=(150, 146, 140))


def j3(d, x, y, w, h):          # китайская лавка: красные столбы, расписная балка, вывеска, фонари
    d.rectangle([x, y, x + w, y + h], fill=(120, 124, 128))
    d.rectangle([x, y, x + w, y + h * 0.1], fill=(60, 64, 70))
    d.rectangle([x, y + h * 0.1, x + w, y + h * 0.2], fill=(30, 90, 110))
    for k in range(8):
        d.rectangle([x + w * k / 8 + 3 * SS, y + h * 0.12, x + w * (k + 0.5) / 8, y + h * 0.18], fill=(214, 170, 60) if k % 2 else (60, 150, 90))
    for px in (x, x + w * 0.93):
        d.rectangle([px, y + h * 0.2, px + w * 0.07, y + h], fill=(160, 36, 30))
    words = ["北京烤鸭", "茶 叶", "饺子馆", "丝 绸", "书 店", "同仁堂", "超 市", "老北京面馆"]
    random.shuffle(words)
    d.rectangle([x + w * 0.16, y + h * 0.22, x + w * 0.84, y + h * 0.38], fill=(24, 22, 20), outline=(214, 170, 60), width=2 * SS)
    d.text((x + w * 0.5, y + h * 0.3), words[0], font=cjk(26 * SS), fill=(236, 200, 80), anchor="mm")
    glass(d, [x + w * 0.1, y + h * 0.42, x + w * 0.58, y + h * 0.92], base=(60, 70, 84), frame=(120, 34, 30), cross=(3, 2))
    glass(d, [x + w * 0.64, y + h * 0.42, x + w * 0.9, y + h * 0.95], base=(52, 60, 74), frame=(120, 34, 30), cross=(2, 2))
    for cx in (0.1, 0.9):
        d.ellipse([x + w * cx - 12 * SS, y + h * 0.24, x + w * cx + 12 * SS, y + h * 0.24 + 30 * SS], fill=(214, 40, 34), outline=(236, 200, 80), width=SS)
    d.rectangle([x, y + h * 0.95, x + w, y + h], fill=(100, 100, 100))


def make_beijing():
    band_image([j0, j1, j2, j3], 21, "beijing_fac.jpg")
    # черепица: светло-серая, красится цветом вершины (жёлтая глазурь дворцов, серая - хутунов)
    S = 256 * SS
    im = Image.new("RGB", (S, S), (214, 214, 214)); d = ImageDraw.Draw(im)
    for c in range(16):
        x0 = S * c / 16
        for i in range(int(S / 16)):
            k = 0.72 + 0.5 * math.sin(math.pi * i / (S / 16))
            d.line([x0 + i, 0, x0 + i, S], fill=shade((214, 214, 214), k))
    for r in range(8):
        d.line([0, S * r / 8, S, S * r / 8], fill=(150, 150, 150), width=2 * SS)
        d.line([0, S * r / 8 + 2 * SS, S, S * r / 8 + 2 * SS], fill=(240, 240, 240), width=SS)
    noise(im.resize((256, 256), Image.LANCZOS), 3.0, 31).save(os.path.join(TEX, "beijing_roof.jpg"), quality=88)
    A = Atlas(1024, 1024)
    fl = Image.new("RGBA", (160 * SS, 106 * SS), (214, 30, 30, 255)); d = ImageDraw.Draw(fl)
    def star(cx, cy, r, rot=0.0):
        pts = []
        for k in range(10):
            a = rot - math.pi / 2 + k * math.pi / 5
            rr = r if k % 2 == 0 else r * 0.38
            pts.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr))
        d.polygon(pts, fill=(250, 220, 40))
    star(27 * SS, 27 * SS, 16 * SS)
    for (cx, cy) in ((53, 11), (64, 21), (64, 37), (53, 48)):
        star(cx * SS, cy * SS, 5.3 * SS, math.atan2(27 - cy, 27 - cx) + math.pi / 2)
    A.add("FLAG_CN", fl.resize((160, 106), Image.LANCZOS))
    em = Image.new("RGBA", (96 * SS, 96 * SS), (0, 0, 0, 0)); d = ImageDraw.Draw(em)
    d.ellipse([2 * SS, 2 * SS, 94 * SS, 94 * SS], fill=(204, 30, 30), outline=(236, 196, 60), width=6 * SS)
    star(48 * SS, 30 * SS, 12 * SS)
    for k in range(4):
        a = math.pi * (0.25 + 0.17 * k)
        star(48 * SS - math.cos(a) * 26 * SS * (1 if k < 2 else -1) * 0 + (k - 1.5) * 13 * SS, 50 * SS + abs(k - 1.5) * -4 * SS, 4.5 * SS)
    d.rectangle([26 * SS, 60 * SS, 70 * SS, 72 * SS], fill=(236, 196, 60)); d.polygon([(22 * SS, 60 * SS), (48 * SS, 50 * SS), (74 * SS, 60 * SS)], fill=(236, 196, 60))
    A.add("EMBLEM", em.resize((96, 96), Image.LANCZOS))
    def rsign(bg, txt, sub):
        im = Image.new("RGBA", (96 * SS, 96 * SS), (0, 0, 0, 0)); dd = ImageDraw.Draw(im)
        dd.rounded_rectangle([2 * SS, 2 * SS, 94 * SS, 94 * SS], 10 * SS, fill=bg)
        dd.text((48 * SS, 38 * SS), txt, font=cjk(34 * SS), fill=(250, 250, 250), anchor="mm")
        dd.text((48 * SS, 74 * SS), sub, font=font(15 * SS), fill=(250, 250, 250), anchor="mm")
        return im.resize((96, 96), Image.LANCZOS)
    A.add("SIGN_U", rsign((20, 80, 170, 255), "地铁", "Subway"))
    A.add("SIGN_H", rsign((20, 130, 70, 255), "公交", "Bus"))
    for nm, txt in (("SLOGAN1", "中华人民共和国万岁"), ("SLOGAN2", "世界人民大团结万岁")):
        im = Image.new("RGBA", (480 * SS, 40 * SS), (176, 30, 28, 255)); dd = ImageDraw.Draw(im)
        dd.text((240 * SS, 19 * SS), txt, font=cjk(30 * SS), fill=(250, 250, 250), anchor="mm")
        A.add(nm, im.resize((480, 40), Image.LANCZOS))
    im = Image.new("RGBA", (112 * SS, 224 * SS), (20, 70, 160, 255)); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 112 * SS - 1, 224 * SS - 1], outline=(250, 250, 250), width=3 * SS)
    d.text((56 * SS, 44 * SS), "✈", font=font(64 * SS), fill=(250, 250, 250), anchor="mm")
    d.text((56 * SS, 104 * SS), "PEK", font=font(34 * SS), fill=(250, 250, 250), anchor="mm")
    d.text((56 * SS, 138 * SS), "首都机场", font=cjk(20 * SS), fill=(250, 250, 250), anchor="mm")
    d.rectangle([10 * SS, 158 * SS, 102 * SS, 160 * SS], fill=(250, 250, 250))
    d.text((56 * SS, 180 * SS), "В аэропорт", font=font(15 * SS), fill=(255, 226, 120), anchor="mm")
    d.text((56 * SS, 202 * SS), "и в Самару", font=font(15 * SS), fill=(255, 226, 120), anchor="mm")
    A.add("TOTEM", im.resize((112, 224), Image.LANCZOS))
    # портрет в раме над средним проездом ворот: условный силуэт без черт лица
    im = Image.new("RGBA", (128 * SS, 160 * SS), (150, 120, 60, 255)); d = ImageDraw.Draw(im)
    d.rectangle([8 * SS, 8 * SS, 120 * SS, 152 * SS], fill=(206, 190, 160))
    d.ellipse([42 * SS, 28 * SS, 86 * SS, 84 * SS], fill=(196, 160, 130))
    d.pieslice([42 * SS, 24 * SS, 86 * SS, 60 * SS], 180, 360, fill=(40, 36, 34))
    d.polygon([(20 * SS, 152 * SS), (30 * SS, 100 * SS), (50 * SS, 84 * SS), (78 * SS, 84 * SS), (98 * SS, 100 * SS), (108 * SS, 152 * SS)], fill=(120, 126, 120))
    A.add("PORTRAIT", im.resize((128, 160), Image.LANCZOS))
    im = Image.new("RGBA", (128 * SS, 128 * SS), (240, 240, 236, 255)); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 128 * SS, 24 * SS], fill=(176, 30, 28)); d.text((64 * SS, 12 * SS), "天安门广场", font=cjk(15 * SS), fill=(250, 250, 250), anchor="mm")
    d.rectangle([8 * SS, 32 * SS, 120 * SS, 120 * SS], fill=(226, 220, 200)); d.rectangle([50 * SS, 40 * SS, 78 * SS, 112 * SS], fill=(214, 206, 190), outline=(120, 120, 120))
    d.rectangle([52 * SS, 34 * SS, 76 * SS, 40 * SS], fill=(190, 40, 36)); d.ellipse([60 * SS, 70 * SS, 68 * SS, 78 * SS], fill=(220, 40, 40))
    A.add("INFO", im.resize((128, 128), Image.LANCZOS))
    im = Image.new("RGBA", (64, 128), (0, 0, 0, 0)); px = im.load()
    for yy in range(128):
        for xx in range(64):
            sp = 4 + 24 * (yy / 128.0) ** 1.6
            a = max(0.0, 1 - abs(xx - 32) / sp)
            px[xx, yy] = (236, 246, 252, int(200 * a * (0.5 + 0.5 * yy / 128)))
    A.add("JET", im)
    NEW = []
    # ---- шаг 5.34: вывески лавок, таблички улиц, дорожные знаки, экраны и растяжки
    def two_line(w, h, bg, fg, han, sub, hs, ss2, border=None, radius=0):
        im = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0)); dd = ImageDraw.Draw(im)
        dd.rounded_rectangle([0, 0, w * SS - 1, h * SS - 1], radius * SS, fill=bg, outline=border, width=3 * SS if border else 0)
        dd.text((w * SS / 2, h * SS * (0.40 if sub else 0.5)), han, font=cjk(hs * SS), fill=fg, anchor="mm")
        if sub:
            dd.text((w * SS / 2, h * SS * 0.80), sub, font=font(ss2 * SS), fill=fg, anchor="mm")
        return im.resize((w, h), Image.LANCZOS)
    SHOPS = [("超 市", "Supermarket", (196, 36, 30), (250, 240, 200)), ("饺 子 馆", "Dumplings", (120, 30, 24), (240, 200, 90)),
             ("茶 叶", "Tea", (30, 90, 60), (240, 226, 170)), ("药 店", "Pharmacy", (30, 120, 70), (250, 250, 250)),
             ("书 店", "Books", (40, 60, 120), (250, 250, 250)), ("面 馆", "Noodles", (214, 150, 30), (120, 24, 20)),
             ("理 发", "Barber", (236, 236, 236), (190, 30, 40)), ("水 果", "Fruit", (60, 140, 50), (255, 240, 120)),
             ("便 利 店", "24 h", (240, 240, 240), (20, 110, 80)), ("烟 酒", "Tobacco · Wine", (150, 30, 30), (240, 210, 110)),
             ("宾 馆", "Hotel", (60, 40, 30), (236, 200, 90)), ("北京烤鸭", "Roast duck", (176, 30, 28), (250, 220, 120))]
    for k, (han, sub, bg, fg) in enumerate(SHOPS):
        NEW.append(("SHOP%d" % k, two_line(240, 56, bg + (255,), fg, han, sub, 26, 11, border=shade(bg, 0.7))))
    PLATES = [("长安街", "CHANG'AN JIE"), ("南池子大街", "NANCHIZI DAJIE"), ("前门大街", "QIANMEN DAJIE"), ("南长街", "NANCHANG JIE"),
              ("广场东侧路", "GUANGCHANG DONGCE LU"), ("广场西侧路", "GUANGCHANG XICE LU"), ("正义路", "ZHENGYI LU"), ("胡同", "HUTONG")]
    for k, (han, sub) in enumerate(PLATES):
        NEW.append(("PLATE%d" % k, two_line(176, 56, (20, 70, 160, 255), (250, 250, 250), han, sub, 24, 10, border=(250, 250, 250), radius=4)))
    # указатель над проспектом
    im = Image.new("RGBA", (480 * SS, 120 * SS), (20, 70, 160, 255)); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 480 * SS - 1, 120 * SS - 1], outline=(250, 250, 250), width=4 * SS)
    for k, (arrow, han, sub) in enumerate((("←", "西 单", "Xidan"), ("↑", "天安门", "Tian'anmen"), ("→", "王府井", "Wangfujing"))):
        cx = (80 + 160 * k) * SS
        d.text((cx, 26 * SS), arrow, font=font(34 * SS), fill=(250, 250, 250), anchor="mm")
        d.text((cx, 66 * SS), han, font=cjk(28 * SS), fill=(250, 250, 250), anchor="mm")
        d.text((cx, 98 * SS), sub, font=font(14 * SS), fill=(250, 250, 250), anchor="mm")
        if k:
            d.line([(160 * k) * SS, 12 * SS, (160 * k) * SS, 108 * SS], fill=(250, 250, 250), width=2 * SS)
    NEW.append(("GANTRY", im.resize((480, 120), Image.LANCZOS)))
    def round_sign(kind):
        im = Image.new("RGBA", (96 * SS, 96 * SS), (0, 0, 0, 0)); dd = ImageDraw.Draw(im)
        if kind == "cross":                     # пешеходный переход: синий квадрат, белый треугольник, человек
            dd.rounded_rectangle([2 * SS, 2 * SS, 94 * SS, 94 * SS], 8 * SS, fill=(20, 80, 180))
            dd.polygon([(48 * SS, 12 * SS), (86 * SS, 82 * SS), (10 * SS, 82 * SS)], fill=(250, 250, 250))
            dd.ellipse([43 * SS, 34 * SS, 53 * SS, 44 * SS], fill=(20, 20, 20))
            dd.line([48 * SS, 44 * SS, 46 * SS, 62 * SS], fill=(20, 20, 20), width=5 * SS)
            dd.line([46 * SS, 62 * SS, 38 * SS, 76 * SS], fill=(20, 20, 20), width=4 * SS); dd.line([46 * SS, 62 * SS, 56 * SS, 76 * SS], fill=(20, 20, 20), width=4 * SS)
            dd.line([47 * SS, 50 * SS, 58 * SS, 56 * SS], fill=(20, 20, 20), width=3 * SS); dd.line([47 * SS, 50 * SS, 38 * SS, 56 * SS], fill=(20, 20, 20), width=3 * SS)
        elif kind == "noentry":
            dd.ellipse([2 * SS, 2 * SS, 94 * SS, 94 * SS], fill=(214, 30, 30)); dd.rectangle([16 * SS, 40 * SS, 80 * SS, 56 * SS], fill=(250, 250, 250))
        elif kind == "nohonk":                  # гудеть запрещено
            dd.ellipse([2 * SS, 2 * SS, 94 * SS, 94 * SS], fill=(250, 250, 250), outline=(214, 30, 30), width=9 * SS)
            dd.polygon([(30 * SS, 40 * SS), (44 * SS, 40 * SS), (62 * SS, 28 * SS), (62 * SS, 68 * SS), (44 * SS, 56 * SS), (30 * SS, 56 * SS)], fill=(20, 20, 20))
            dd.line([20 * SS, 76 * SS, 76 * SS, 20 * SS], fill=(214, 30, 30), width=8 * SS)
        else:                                   # ограничение скорости
            dd.ellipse([2 * SS, 2 * SS, 94 * SS, 94 * SS], fill=(250, 250, 250), outline=(214, 30, 30), width=10 * SS)
            dd.text((48 * SS, 47 * SS), kind, font=font(40 * SS), fill=(20, 20, 20), anchor="mm")
        return im.resize((96, 96), Image.LANCZOS)
    for nm, kd in (("SIGN_CROSS", "cross"), ("SIGN_NOENTRY", "noentry"), ("SIGN_NOHONK", "nohonk"), ("SIGN_40", "40"), ("SIGN_60", "60")):
        NEW.append((nm, round_sign(kd)))
    for nm, txt, sub in (("LED1", "祝福祖国", "BEIJING"), ("LED2", "北京欢迎你", "WELCOME TO BEIJING")):
        im = Image.new("RGBA", (480 * SS, 150 * SS), (150, 14, 14, 255)); d = ImageDraw.Draw(im)
        for yy in range(0, 150 * SS, 3 * SS):
            d.line([0, yy, 480 * SS, yy], fill=(120, 8, 8), width=SS)
        d.text((240 * SS, 60 * SS), txt, font=cjk(72 * SS), fill=(255, 214, 60), anchor="mm")
        d.text((240 * SS, 124 * SS), sub, font=font(22 * SS), fill=(255, 236, 170), anchor="mm")
        NEW.append((nm, im.resize((480, 150), Image.LANCZOS)))
    for nm, txt in (("BANNER1", "欢度佳节"), ("BANNER2", "国泰民安")):
        im = Image.new("RGBA", (48 * SS, 200 * SS), (204, 28, 28, 255)); d = ImageDraw.Draw(im)
        d.rectangle([0, 0, 48 * SS - 1, 200 * SS - 1], outline=(240, 200, 70), width=3 * SS)
        for k, ch in enumerate(txt):
            d.text((24 * SS, (30 + 46 * k) * SS), ch, font=cjk(34 * SS), fill=(250, 214, 80), anchor="mm")
        NEW.append((nm, im.resize((48, 200), Image.LANCZOS)))
    # ворота двора: красные створки с медными кольцами, чёрная доска над ними
    im = Image.new("RGBA", (128 * SS, 128 * SS), (150, 34, 28, 255)); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 128 * SS, 20 * SS], fill=(40, 44, 50)); d.rectangle([34 * SS, 3 * SS, 94 * SS, 17 * SS], fill=(24, 22, 20), outline=(214, 170, 60), width=SS)
    d.text((64 * SS, 10 * SS), "吉祥", font=cjk(12 * SS), fill=(236, 200, 80), anchor="mm")
    d.line([64 * SS, 20 * SS, 64 * SS, 128 * SS], fill=(84, 20, 16), width=3 * SS)
    for cx in (50, 78):
        d.ellipse([(cx - 8) * SS, 66 * SS, (cx + 8) * SS, 82 * SS], fill=(214, 170, 60), outline=(120, 90, 30), width=2 * SS)
    for cx in (8, 120):
        d.rectangle([(cx - 8) * SS, 20 * SS, (cx + 8) * SS, 128 * SS], fill=(196, 40, 34))
    for k, tx in enumerate(("福", "春")):
        d.rectangle([(22 + 62 * k) * SS, 30 * SS, (44 + 62 * k) * SS, 52 * SS], fill=(214, 40, 34), outline=(236, 200, 80), width=SS)
        d.text(((33 + 62 * k) * SS, 41 * SS), tx, font=cjk(18 * SS), fill=(250, 220, 90), anchor="mm")
    d.rectangle([0, 120 * SS, 128 * SS, 128 * SS], fill=(120, 120, 122))
    NEW.append(("GATE", im.resize((128, 128), Image.LANCZOS)))
    # солнечный водонагреватель на крыше: ряд тёмных трубок и бак
    im = Image.new("RGBA", (96 * SS, 64 * SS), (190, 196, 204, 255)); d = ImageDraw.Draw(im)
    for k in range(12):
        d.rectangle([(4 + 7.5 * k) * SS, 14 * SS, (8 + 7.5 * k) * SS, 62 * SS], fill=(24, 30, 60))
        d.line([(5 + 7.5 * k) * SS, 14 * SS, (5 + 7.5 * k) * SS, 62 * SS], fill=(90, 110, 170), width=SS)
    d.rectangle([0, 0, 96 * SS, 12 * SS], fill=(226, 228, 232)); d.line([0, 12 * SS, 96 * SS, 12 * SS], fill=(120, 124, 130), width=SS)
    NEW.append(("SOLAR", im.resize((96, 64), Image.LANCZOS)))
    for nm, img in sorted(NEW, key=lambda q: -q[1].height):       # высокие - первыми: полки атласа заполняются плотнее
        A.add(nm, img)
    A.im.save(os.path.join(TEX, "beijing_atlas.png"), optimize=True)
    with open(os.path.join(SRC, "beijing_atlas.h"), "w", encoding="utf-8") as f:
        f.write("// создано tools/make_berlin.py - не править руками\n#pragma once\nstruct BjUV { float u0, v0, u1, v1; };\n")
        for name, x, y, w, h in A.regs:
            f.write("static const BjUV JT_%s = {%.5ff, %.5ff, %.5ff, %.5ff};\n" % (name, (x + 0.5) / A.w, (y + 0.5) / A.h, (x + w - 0.5) / A.w, (y + h - 0.5) / A.h))
    print("атлас Пекина: %d областей, заполнено до y = %d" % (len(A.regs), A.y + A.row))


def main():
    make_beijing()
    band_image([a0, a1, a2, a3], 11, "berlin_fac_a.jpg")
    band_image([b0, b1, b2, b3], 12, "berlin_fac_b.jpg")
    band_image([c0, c1, c2, c3], 13, "berlin_fac_c.jpg")
    band_image([d0, d1, d2, d3], 14, "berlin_fac_d.jpg")
    reichstag().save(os.path.join(TEX, "berlin_reich.jpg"), quality=88)
    stone().save(os.path.join(TEX, "berlin_stone.jpg"), quality=88)
    water().save(os.path.join(TEX, "berlin_water.jpg"), quality=88)
    make_atlas()
    for n in ("berlin_fac_a.jpg", "berlin_fac_b.jpg", "berlin_fac_c.jpg", "berlin_fac_d.jpg", "berlin_fac_a_mask.png", "berlin_reich_mask.png", "berlin_reich.jpg", "berlin_stone.jpg", "berlin_atlas.png"):
        print(n, os.path.getsize(os.path.join(TEX, n)))


if __name__ == "__main__":
    main()
