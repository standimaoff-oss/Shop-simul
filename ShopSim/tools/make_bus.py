#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""ShopSim, шаг 5.7: городской автобус с салоном (низкопольный, 11 м, три двери).

Готовой бесплатной модели автобуса с салоном, в который можно зайти, в свободных наборах (Kenney Car Kit,
Quaternius) нет, поэтому автобус собирается здесь по размерам настоящего городского автобуса:
кузов с вырезанными окнами (сквозь них видно салон и улицу), сиденья, поручни, кабина водителя,
табло маршрута. Две модели: bus.ssm (двери закрыты) и bus_open.ssm (двери открыты - на остановке).

Запуск из папки tools:  python3 make_bus.py
Пишет assets/models/bus.ssm, bus_open.ssm, bus_*.png и строку "car bus ..." в assets/models/cars.txt (вес 0:
автобус не появляется как обычная машина, им управляет отдельный код в traffic.cpp).
Перед у модели смотрит в +z, правая сторона (с дверями) - это -x.
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import make_models as mm

OUT = mm.OUT
F_A = mm.F_ALPHA
F_A2 = mm.F_ALPHA | mm.F_TWOSIDED

HL, HW = 5.5, 1.25            # полдлины, полширины
Y0, Y1 = 0.33, 2.95           # низ кузова, крыша
FLOOR = 0.42                  # пол салона
WY0, WY1 = 1.22, 2.30         # окна по высоте
DOORS = [(3.45, 4.75), (-0.75, 0.75), (-4.55, -3.35)]      # двери на правом борту (z0, z1)
AXLES = (2.5, -2.75)
WR = 0.48

WHITE, BLUE, DARK, ORANGE = (238, 240, 242), (28, 92, 168), (26, 27, 30), (240, 140, 20)
FONT = os.path.join(mm.HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf")


def font(sz):
    for f in (FONT, os.path.join(mm.HERE, "..", "assets", "fonts", "DejaVuSans.ttf")):
        if os.path.exists(f):
            return ImageFont.truetype(f, sz)
    return ImageFont.load_default()


def side_tex(name, right, inner, open_):
    W, H = 2048, 512
    im = Image.new("RGBA", (W, H), (WHITE if not inner else (206, 208, 210)) + (255,))
    d = ImageDraw.Draw(im)

    def X(z):
        return (z + HL) / (2 * HL) * W

    def Y(y):
        return (Y1 - y) / (Y1 - Y0) * H

    if not inner:
        d.rectangle((0, Y(1.02), W, Y(Y0)), fill=BLUE + (255,))                       # синяя юбка
        d.rectangle((0, Y(1.10), W, Y(1.03)), fill=ORANGE + (255,))                   # оранжевая полоса
        d.rectangle((0, Y(Y1), W, Y(2.78)), fill=(225, 228, 232, 255))
        d.rectangle((0, Y(2.36), W, Y(1.16)), fill=DARK + (255,))                     # тёмный пояс окон
        for i in range(40):                                                           # грязь понизу
            k = (1 - i / 40) ** 2 * 0.45
            y = H - 1 - i
            d.line((0, y, W, y), fill=tuple(int(c * (1 - k) + g * k) for c, g in zip(BLUE, (95, 88, 78))) + (255,))
        for za in AXLES:                                                              # арки колёс
            cx, cy, r = X(za), Y(WR), (WR + 0.12) / (2 * HL) * W
            d.ellipse((cx - r, cy - r * 1.02, cx + r, cy + r * 1.02), fill=(16, 16, 18, 255))
        d.rectangle((X(-5.3), Y(1.9), X(-4.75), Y(1.2)), outline=(60, 62, 66, 255), width=3) if not right else None   # решётка мотора слева
        if not right:
            for k in range(6):
                yy = Y(1.85 - k * 0.11)
                d.line((X(-5.25), yy, X(-4.8), yy), fill=(60, 62, 66, 255), width=3)
    else:
        d.rectangle((0, Y(1.0), W, Y(Y0)), fill=(120, 124, 130, 255))                 # нижняя панель салона
        d.rectangle((0, Y(Y1), W, Y(2.5)), fill=(226, 228, 230, 255))
    # окна: прозрачные вырезы со стойками
    edges = [-5.2, -4.62, -3.28, -2.05, -0.82, 0.82, 2.1, 3.38, 4.82, 5.25] if right else [-5.2, -4.0, -2.8, -1.6, -0.4, 0.8, 2.0, 3.2, 4.2, 5.25]
    door_z = DOORS if right else []
    for a, b in zip(edges[:-1], edges[1:]):
        if any(abs((a + b) / 2 - (z0 + z1) / 2) < 0.4 for z0, z1 in door_z):
            continue
        if not right and a < -5.0:
            continue                                                                  # глухая панель моторного отсека
        d.rounded_rectangle((X(a) + 9, Y(WY1), X(b) - 9, Y(WY0)), 12, fill=(0, 0, 0, 0))
        if not inner:                                                                 # форточка: тонкая перемычка
            d.line((X(a) + 9, Y(2.02), X(b) - 9, Y(2.02)), fill=DARK + (255,), width=4)
    # двери
    for z0, z1 in door_z:
        if open_:
            d.rectangle((X(z0) + 4, Y(2.38), X(z1) - 4, Y(FLOOR)), fill=(0, 0, 0, 0))
            for zz in (z0, z1):                                                       # сложенные створки по краям проёма
                x0 = X(zz) - 14 if zz == z1 else X(zz) + 4
                d.rectangle((x0, Y(2.38), x0 + 10, Y(FLOOR)), fill=(40, 42, 46, 255))
        else:
            d.rectangle((X(z0), Y(2.40), X(z1), Y(FLOOR - 0.04)), fill=(34, 36, 40, 255) if not inner else (90, 94, 100, 255))
            zm = (z0 + z1) / 2
            for a, b in ((z0, zm), (zm, z1)):
                d.rounded_rectangle((X(a) + 8, Y(2.30), X(b) - 8, Y(0.62)), 8, fill=(0, 0, 0, 0))
                d.line((X(a) + 8, Y(1.18), X(b) - 8, Y(1.18)), fill=(34, 36, 40, 255), width=5)
            d.line((X(zm), Y(2.40), X(zm), Y(FLOOR)), fill=(12, 12, 14, 255), width=5)
        if not inner:
            d.rectangle((X(z0), Y(FLOOR + 0.02), X(z1), Y(FLOOR - 0.05)), fill=(230, 200, 40, 255))      # жёлтый порог
    im = im.resize((1024, 256), Image.LANCZOS)
    a = np.asarray(im).copy()
    a[..., 3] = np.where(a[..., 3] > 127, 255, 0)
    Image.fromarray(a).save(os.path.join(OUT, name))
    return name


def end_tex(name, front, inner, route="34"):
    W, H = 512, 512
    im = Image.new("RGBA", (W, H), (WHITE if not inner else (206, 208, 210)) + (255,))
    d = ImageDraw.Draw(im)

    def X(x):
        return (x + HW) / (2 * HW) * W

    def Y(y):
        return (Y1 - y) / (Y1 - Y0) * H

    if inner:
        d.rectangle((0, Y(1.0), W, Y(Y0)), fill=(120, 124, 130, 255))
        if front:
            d.rounded_rectangle((X(-1.15), Y(2.42), X(1.15), Y(1.12)), 16, fill=(0, 0, 0, 0))
        else:
            d.rounded_rectangle((X(-1.0), Y(2.28), X(1.0), Y(1.5)), 14, fill=(0, 0, 0, 0))
    elif front:
        d.rectangle((0, Y(1.02), W, Y(Y0)), fill=BLUE + (255,))
        d.rectangle((0, Y(1.10), W, Y(1.03)), fill=ORANGE + (255,))
        d.rectangle((0, Y(2.86), W, Y(1.10)), fill=DARK + (255,))
        d.rounded_rectangle((X(-1.15), Y(2.42), X(1.15), Y(1.12)), 16, fill=(0, 0, 0, 0))                 # лобовое стекло
        d.rectangle((X(-1.1), Y(2.82), X(1.1), Y(2.48)), fill=(8, 8, 8, 255))                             # табло маршрута
        d.text((X(-0.72), Y(2.65)), route, font=font(52), fill=(255, 170, 20, 255), anchor="mm")
        d.text((X(0.28), Y(2.65)), "ВОКЗАЛ", font=font(40), fill=(255, 170, 20, 255), anchor="mm")
        d.rectangle((0, Y(0.62), W, Y(Y0)), fill=(30, 31, 34, 255))                                      # бампер
        for s in (-1, 1):                                                                                 # фары
            d.rounded_rectangle((X(s * 1.12) if s < 0 else X(0.62), Y(0.98), X(-0.62) if s < 0 else X(1.12), Y(0.70)), 10, fill=(40, 42, 46, 255))
            cx = X(s * 0.98)
            d.ellipse((cx - 22, Y(0.94), cx + 22, Y(0.74)), fill=(250, 252, 255, 255))
            cx = X(s * 0.76)
            d.ellipse((cx - 16, Y(0.92), cx + 16, Y(0.76)), fill=(240, 150, 30, 255))
        d.rectangle((X(-0.3), Y(0.58), X(0.3), Y(0.44)), fill=(245, 245, 245, 255), outline=(20, 20, 20, 255), width=3)
        d.text((X(0), Y(0.51)), "ЕК 734 63", font=font(20), fill=(20, 20, 20, 255), anchor="mm")
        d.line((X(-0.9), Y(1.14), X(-0.2), Y(1.42)), fill=(10, 10, 10, 255), width=5)                     # дворники
        d.line((X(0.2), Y(1.14), X(0.9), Y(1.42)), fill=(10, 10, 10, 255), width=5)
    else:
        d.rectangle((0, Y(1.02), W, Y(Y0)), fill=BLUE + (255,))
        d.rectangle((0, Y(1.10), W, Y(1.03)), fill=ORANGE + (255,))
        d.rectangle((X(-1.08), Y(2.36), X(1.08), Y(1.42)), fill=DARK + (255,))
        d.rounded_rectangle((X(-1.0), Y(2.28), X(1.0), Y(1.5)), 14, fill=(0, 0, 0, 0))                    # заднее стекло
        d.rectangle((X(-0.5), Y(2.80), X(0.5), Y(2.48)), fill=(8, 8, 8, 255))
        d.text((X(0), Y(2.64)), route, font=font(52), fill=(255, 170, 20, 255), anchor="mm")
        d.rectangle((X(-0.95), Y(1.36), X(0.95), Y(0.72)), outline=(20, 50, 100, 255), width=4)          # люк мотора
        for k in range(7):
            yy = Y(1.28 - k * 0.08)
            d.line((X(-0.85), yy, X(0.85), yy), fill=(20, 50, 100, 255), width=4)
        d.rectangle((0, Y(0.62), W, Y(Y0)), fill=(30, 31, 34, 255))
        for s in (-1, 1):                                                                                 # фонари
            x0, x1 = sorted((X(s * 1.18), X(s * 1.0)))
            d.rounded_rectangle((x0, Y(1.36), x1, Y(1.06)), 6, fill=(200, 24, 24, 255))
            d.rounded_rectangle((x0, Y(1.04), x1, Y(0.88)), 6, fill=(240, 150, 30, 255))
            d.rounded_rectangle((x0, Y(0.86), x1, Y(0.72)), 6, fill=(240, 240, 240, 255))
        d.rectangle((X(-0.3), Y(0.58), X(0.3), Y(0.44)), fill=(245, 245, 245, 255), outline=(20, 20, 20, 255), width=3)
        d.text((X(0), Y(0.51)), "ЕК 734 63", font=font(20), fill=(20, 20, 20, 255), anchor="mm")
    a = np.asarray(im).copy()
    a[..., 3] = np.where(a[..., 3] > 127, 255, 0)
    Image.fromarray(a).save(os.path.join(OUT, name))
    return name


def floor_tex():
    im = Image.new("RGB", (256, 1024), (62, 64, 68))
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(5)
    px = im.load()
    for _ in range(9000):
        x, y = int(rng.integers(0, 256)), int(rng.integers(0, 1024))
        v = int(rng.integers(50, 90))
        px[x, y] = (v, v, v + 3)
    for z0, z1 in DOORS:                                    # жёлтые полосы у дверей (правый борт = u ближе к 0)
        y0 = (HL - z1) / (2 * HL) * 1024
        y1 = (HL - z0) / (2 * HL) * 1024
        d.rectangle((0, y0, 14, y1), fill=(232, 200, 40))
    im.save(os.path.join(OUT, "bus_floor.jpg"), quality=88)
    return "bus_floor.jpg"


def Q(pts, uvs, tex, flags=0):
    return mm.quad_part(pts, uvs, tex, flags)


def side_quads(parts, tex_ext, tex_int, right):
    x = -HW if right else HW
    xi = x * 0.972
    uv = [(0, 1), (1, 1), (1, 0), (0, 0)]
    p = [(x, Y0, -HL), (x, Y0, HL), (x, Y1, HL), (x, Y1, -HL)]
    pi = [(xi, Y0, -HL), (xi, Y0, HL), (xi, Y1, HL), (xi, Y1, -HL)]
    rev = lambda q: [q[1], q[0], q[3], q[2]]
    if right:      # правый борт (x < 0): наружу - в сторону -x
        parts.append(Q(p, uv, tex_ext, F_A))
        parts.append(Q(rev(pi), rev(uv), tex_int, F_A))
    else:
        parts.append(Q(rev(p), rev(uv), tex_ext, F_A))
        parts.append(Q(pi, uv, tex_int, F_A))


def end_quads(parts, tex_ext, tex_int, front):
    z = HL if front else -HL
    zi = z * 0.985
    uv = [(0, 1), (1, 1), (1, 0), (0, 0)]
    p = [(-HW, Y0, z), (HW, Y0, z), (HW, Y1, z), (-HW, Y1, z)]
    pi = [(-HW, Y0, zi), (HW, Y0, zi), (HW, Y1, zi), (-HW, Y1, zi)]
    if front:      # снаружи смотрим в -z
        parts.append(Q(p, uv, tex_ext, F_A))
        parts.append(Q([pi[1], pi[0], pi[3], pi[2]], [uv[1], uv[0], uv[3], uv[2]], tex_int, F_A))
    else:
        parts.append(Q([p[1], p[0], p[3], p[2]], [uv[1], uv[0], uv[3], uv[2]], tex_ext, F_A))
        parts.append(Q(pi, uv, tex_int, F_A))


def seat(parts, x0, x1, z, facing, fabric, shell, y=FLOOR):
    """двойное сиденье: z - середина подушки, facing = +1 лицом вперёд"""
    B = mm.box_part
    u = (0, 0, 1, 1)
    parts.append(B(x0, y + 0.30, z - 0.22, x1, y + 0.45, z + 0.22, u, fabric))
    zb = z - 0.26 * facing
    parts.append(B(x0, y + 0.40, min(zb, zb - 0.07 * facing), x1, y + 1.02, max(zb, zb - 0.07 * facing), u, fabric))
    parts.append(B(x0 + 0.03, y, z - 0.12, x1 - 0.03, y + 0.30, z + 0.12, u, shell))
    parts.append(B(x0, y + 1.02, min(zb, zb - 0.07 * facing), x1, y + 1.07, max(zb, zb - 0.07 * facing), u, shell))    # ручка на спинке


def build(open_):
    B = mm.box_part
    u = (0, 0, 1, 1)
    parts = []
    suf = "o" if open_ else ""
    ext_l = side_tex("bus_ext_l.png", False, False, False)
    int_l = side_tex("bus_int_l.png", False, True, False)
    ext_r = side_tex("bus_ext_r%s.png" % suf, True, False, open_)
    int_r = side_tex("bus_int_r%s.png" % suf, True, True, open_)
    side_quads(parts, ext_l, int_l, False)
    side_quads(parts, ext_r, int_r, True)
    end_quads(parts, end_tex("bus_front.png", True, False), end_tex("bus_fint.png", True, True), True)
    end_quads(parts, end_tex("bus_rear.png", False, False), end_tex("bus_rint.png", False, True), False)

    roof = mm.flat_texture((228, 230, 233))
    ceil_ = mm.flat_texture((214, 216, 218))
    dark = mm.flat_texture((34, 35, 38))
    grey = mm.flat_texture((120, 124, 130))
    yellow = mm.flat_texture((236, 196, 30))
    fabric = mm.flat_texture((38, 70, 132))
    fabric2 = mm.flat_texture((150, 52, 44))
    lamp = mm.flat_texture((250, 248, 236))
    floor = floor_tex()

    # крыша (снаружи коробка), потолок, пол, днище
    parts.append(B(-HW, Y1 - 0.02, -HL, HW, Y1 + 0.05, HL, u, roof))
    parts.append(B(-0.55, Y1 + 0.05, -1.4, 0.55, Y1 + 0.21, 1.0, u, roof))            # кондиционер
    parts.append(B(-0.4, Y1 + 0.05, 2.6, 0.4, Y1 + 0.11, 3.5, u, grey))               # люк
    parts.append(B(-0.4, Y1 + 0.05, -3.9, 0.4, Y1 + 0.11, -3.0, u, grey))
    parts.append(Q([(-HW, 2.84, HL), (HW, 2.84, HL), (HW, 2.84, -HL), (-HW, 2.84, -HL)], [(0, 0), (1, 0), (1, 1), (0, 1)], ceil_))
    for xs in (-0.5, 0.5):                                                               # светильники
        parts.append(B(xs - 0.09, 2.80, -4.4, xs + 0.09, 2.84, 3.6, u, lamp, mm.F_EMISSIVE))
    parts.append(Q([(-HW, FLOOR, -HL), (HW, FLOOR, -HL), (HW, FLOOR, HL), (-HW, FLOOR, HL)], [(0, 1), (1, 1), (1, 0), (0, 0)], floor))
    parts.append(B(-HW + 0.02, 0.24, -HL + 0.1, HW - 0.02, FLOOR - 0.01, HL - 0.1, u, dark))

    # колёсные ниши в салоне и моторный отсек сзади
    for za in AXLES:
        for s in (-1, 1):
            x0, x1 = sorted((s * 0.72, s * 1.21))
            parts.append(B(x0, FLOOR, za - 0.62, x1, FLOOR + 0.52, za + 0.62, u, grey))
    parts.append(B(-1.21, FLOOR, -5.42, 1.21, FLOOR + 0.40, -4.62, u, grey))            # подиум заднего ряда

    # сиденья: левый борт (x > 0) - ряды вдоль всего салона; правый - между дверями
    def row(xs, zc, facing, fab):
        x0, x1 = (0.36, 1.19) if xs > 0 else (-1.19, -0.36)
        seat(parts, x0, x1, zc, facing, fab, grey)

    k = 0
    for zc in (1.35, 0.55, -0.25, -1.05, -1.75):
        row(1, zc, 1, fabric if k % 3 else fabric2); k += 1
    row(-1, 1.35, 1, fabric)
    row(-1, -1.45, 1, fabric)
    for za in AXLES:                                    # места над колёсами - выше остальных
        for s in (-1, 1):
            x0, x1 = sorted((s * 0.36, s * 1.19))
            seat(parts, x0, x1, za + 0.1, 1, fabric2 if s > 0 else fabric, grey, y=FLOOR + 0.24)
    for zc in (-3.75,):
        row(1, zc, 1, fabric)
    # сиденья на нишах колёс (спиной к борту не делаем - просто выше)
    seat(parts, 0.36, 1.19, AXLES[0] + 0.05, -1, fabric, grey, y=FLOOR + 0.0) if False else None
    # задний ряд на подиуме: пять мест
    seat(parts, -1.19, 1.19, -5.0, 1, fabric, grey, y=FLOOR + 0.40)

    # кабина водителя: слева спереди
    parts.append(B(0.30, FLOOR, 3.55, 0.34, 1.95, 4.05, u, grey))                       # перегородка сбоку
    parts.append(B(0.30, FLOOR, 3.50, 1.20, 1.25, 3.55, u, grey))                       # перегородка сзади
    seat(parts, 0.52, 1.02, 4.05, 1, dark, grey, y=FLOOR + 0.1)
    parts.append(B(0.30, FLOOR, 4.75, 1.21, 1.12, 5.40, u, dark))                       # торпедо
    parts.append(B(-1.21, FLOOR, 4.95, 0.30, 1.05, 5.40, u, dark))
    # руль: наклонный восьмиугольник из брусков
    cx, cy, cz, r = 0.77, 1.22, 4.62, 0.21
    for i in range(8):
        a0, a1 = np.pi * 2 * i / 8, np.pi * 2 * (i + 1) / 8
        xa, ya = cx + r * np.cos(a0), cy + r * np.sin(a0) * 0.75
        xb, yb = cx + r * np.cos(a1), cy + r * np.sin(a1) * 0.75
        za_, zb_ = cz - r * np.sin(a0) * 0.6, cz - r * np.sin(a1) * 0.6
        parts.append(B(min(xa, xb) - 0.015, min(ya, yb) - 0.015, min(za_, zb_) - 0.015, max(xa, xb) + 0.015, max(ya, yb) + 0.015, max(za_, zb_) + 0.015, u, dark))
    parts.append(B(cx - 0.03, 1.05, 4.6, cx + 0.03, 1.22, 4.8, u, dark))
    # валидатор и касса у передней двери
    parts.append(B(-0.34, 1.15, 4.62, -0.22, 1.45, 4.70, u, yellow))

    # поручни: стойки у дверей и сидений, продольные под потолком
    def pole(x, z, y0=FLOOR, y1=2.84):
        parts.append(B(x - 0.02, y0, z - 0.02, x + 0.02, y1, z + 0.02, u, yellow))

    for z0, z1 in DOORS:
        pole(-0.80, z0 - 0.02); pole(-0.80, z1 + 0.02)
    for zc in (2.45, 0.85, -0.75, -2.2, -4.1):
        pole(0.34, zc)
    for xs in (-0.36, 0.36):
        parts.append(B(xs - 0.018, 2.02, -4.5, xs + 0.018, 2.056, 3.4, u, yellow))
        for zc in np.arange(-4.2, 3.3, 1.25):
            parts.append(B(xs - 0.012, 2.05, zc - 0.012, xs + 0.012, 2.84, zc + 0.012, u, yellow))
            parts.append(B(xs - 0.02, 1.82, zc + 0.3, xs + 0.02, 2.02, zc + 0.33, u, grey))            # петли для рук

    # зеркала, поводки дворников не нужны; номер маршрута сбоку - табличка в окне
    for s in (-1, 1):
        parts.append(B(s * 1.25 if s < 0 else 1.25, 2.20, 5.30, s * 1.55 if s > 0 else -1.25, 2.26, 5.36, u, dark)) if False else None
        x0, x1 = sorted((s * 1.26, s * 1.52))
        parts.append(B(x0, 2.22, 5.32, x1, 2.27, 5.37, u, dark))
        x0, x1 = sorted((s * 1.44, s * 1.62))
        parts.append(B(x0, 1.78, 5.33, x1, 2.25, 5.40, u, dark))
    return [p for p in parts if p is not None]


def main():
    for open_ in (False, True):
        parts = mm.merge_parts(mm.fix_winding(build(open_)) if False else build(open_))
        name = "bus_open.ssm" if open_ else "bus.ssm"
        tris, n = mm.write_ssm(os.path.join(OUT, name), parts)
        allp = np.concatenate([p["pos"] for p in parts])
        print(name, tris, "треуг., частей", n, np.round(allp.min(0), 2), np.round(allp.max(0), 2))
    path = os.path.join(OUT, "cars.txt")
    lines = [ln for ln in open(path, encoding="utf-8").read().split("\n") if ln.strip() and not ln.startswith("car bus ")]
    lines.append("car bus 0 %.3f %.3f %.3f %.3f %.2f %.3f %.3f %.3f %.2f" % (HL, HW, 3.16, WR, 1.45, 1.06, AXLES[0], AXLES[1], 0.82))
    open(path, "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print("cars.txt: строка автобуса записана")


if __name__ == "__main__":
    main()
