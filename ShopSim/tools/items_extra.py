# -*- coding: utf-8 -*-
"""ShopSim, шаг 5.5: предметы, которые строятся кодом (без скачивания моделей).
Стеллажи в разных стилях, отдел одежды, мясная витрина, пекарня (печь, витрины, заготовки и выпечка), декор.
Вызывается из tools/make_models.py: build(name, M) -> (части, полки или None); M - сам модуль make_models.
Оси: X - ширина, Y - вверх, Z - глубина, перед предмета смотрит в +Z. Полка: [y, x0, z0, x1, z1, просвет]."""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont

M = None
HANG_H = 0.95          # высота одежды на плечиках: от низа упаковки до верха крючка
U = (0.05, 0.05, 0.95, 0.95)


def box(P, x0, y0, z0, x1, y1, z1, tex, uv=U, fl=0):
    P.append(M.box_part(min(x0, x1), min(y0, y1), min(z0, z1), max(x0, x1), max(y0, y1), max(z0, z1), uv, tex, fl))


def cyl(P, cx, cz, r0, y0, y1, tex, n=12, r1=None, fl=0, caps=True, uv=(0, 0, 1, 1)):
    """вертикальный цилиндр или усечённый конус"""
    r1 = r0 if r1 is None else r1
    u0, v0, u1, v1 = uv
    ang = [2 * np.pi * k / n for k in range(n + 1)]
    for k in range(n):
        a0, a1 = ang[k], ang[k + 1]
        pts = [(cx + r0 * np.sin(a0), y0, cz + r0 * np.cos(a0)), (cx + r0 * np.sin(a1), y0, cz + r0 * np.cos(a1)),
               (cx + r1 * np.sin(a1), y1, cz + r1 * np.cos(a1)), (cx + r1 * np.sin(a0), y1, cz + r1 * np.cos(a0))]
        ua, ub = u0 + (u1 - u0) * k / n, u0 + (u1 - u0) * (k + 1) / n
        P.append(M.quad_part(pts, [(ua, v1), (ub, v1), (ub, v0), (ua, v0)], tex, fl))
    if caps:
        cu, cv, ru, rv = (u0 + u1) / 2, (v0 + v1) / 2, (u1 - u0) / 2, (v1 - v0) / 2
        if r1 > 1e-4:
            P.append(M.quad_part([(cx + r1 * np.sin(a), y1, cz + r1 * np.cos(a)) for a in ang[:-1]], [(cu + ru * np.sin(a), cv - rv * np.cos(a)) for a in ang[:-1]], tex, fl))
        if r0 > 1e-4:
            P.append(M.quad_part([(cx + r0 * np.sin(a), y0, cz + r0 * np.cos(a)) for a in ang[:-1]][::-1], [(cu + ru * np.sin(a), cv - rv * np.cos(a)) for a in ang[:-1]][::-1], tex, fl))


def tube_x(P, y, z, r, x0, x1, tex, n=8):
    P += M.cyl_x_part(0, y, z, r, x0, x1, tex, tex, n=n)


def face(P, x0, y0, x1, y1, z, tex, uv=(0, 0, 1, 1), back=False, fl=0):
    """картинка на вертикальной плоскости z; back - смотрит в -Z"""
    u0, v0, u1, v1 = uv
    if not back:
        P.append(M.quad_part([(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], tex, fl))
    else:
        P.append(M.quad_part([(x1, y0, z), (x0, y0, z), (x0, y1, z), (x1, y1, z)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], tex, fl))


def flat(rgb):
    return M.flat_texture(tuple(int(v) for v in rgb))


_wood_done = {}


def wood(kind):
    """дуб / тёмный орех / светлая берёза - из готовой текстуры пола int_oak.jpg"""
    name = "w_%s.jpg" % kind
    if kind not in _wood_done:
        src = Image.open(os.path.join(M.HERE, "..", "assets", "textures", "int_oak.jpg")).convert("RGB").resize((256, 256), Image.LANCZOS)
        a = np.asarray(src).astype(np.float32)
        if kind == "dark":
            a = a * np.array([0.50, 0.40, 0.34])
        elif kind == "light":
            g = a.mean(2, keepdims=True)
            a = (a * 0.45 + g * 0.55) * np.array([1.42, 1.36, 1.22])
        elif kind == "black":
            g = a.mean(2, keepdims=True)
            a = g * 0.22 + 14
        Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(M.OUT, name), quality=90)
        _wood_done[kind] = True
    return name


def font(px):
    return ImageFont.truetype(os.path.join(M.HERE, "..", "assets", "fonts", "DejaVuSans-Bold.ttf"), px)


def text_img(name, size, bg, lines, deco=None):
    """картинка с надписями: lines = [(текст, y в долях, кегль в долях высоты, цвет)]"""
    im = Image.new("RGB", size, bg)
    d = ImageDraw.Draw(im)
    if deco:
        deco(d, size)
    for txt, y, k, col in lines:
        px = max(8, int(size[1] * k))
        f = font(px)
        while px > 8 and d.textlength(txt, font=f) > size[0] * 0.9:
            px -= 1
            f = font(px)
        d.text((size[0] / 2, size[1] * y), txt, font=f, fill=col, anchor="mm")
    im.save(os.path.join(M.OUT, name), quality=90)
    return name


def crust(name, base, dark, slashes=True):
    rs = np.random.RandomState(len(name) * 7 + 3)
    a = np.zeros((64, 64, 3), np.float32) + np.array(base, np.float32)
    a += rs.normal(0, 9, (64, 64, 1))
    yy = np.linspace(-1, 1, 64)[:, None, None]
    a = a * (1 - 0.28 * np.abs(yy)) + np.array(dark, np.float32) * 0.28 * np.abs(yy)
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    if slashes:
        d = ImageDraw.Draw(im)
        for x in range(4, 64, 12):
            d.line((x, 22, x + 7, 42), fill=tuple(min(255, int(v * 1.25 + 20)) for v in base), width=3)
    im.save(os.path.join(M.OUT, name), quality=90)
    return name


# ----------------------------------------------------------------------------- стеллажи
def shelf_levels(ys, x0, z0, x1, z1, top_clear=0.42):
    lv = []
    for k, y in enumerate(ys):
        clear = (ys[k + 1] - y - 0.045) if k + 1 < len(ys) else top_clear
        lv.append([y, x0, z0, x1, z1, clear])
    return lv


def rack_loft():
    """лофт: чёрный металл и дубовые полки"""
    P = []
    blk, oak = flat((30, 31, 34)), wood("oak")
    W, D, H = 1.2, 0.42, 1.9
    for sx in (-1, 1):
        for sz in (-1, 1):
            x, z = sx * (W / 2 - 0.015), sz * (D / 2 - 0.015)
            box(P, x - 0.015, 0, z - 0.015, x + 0.015, H, z + 0.015, blk)
        box(P, sx * (W / 2 - 0.015) - 0.012, H - 0.03, -D / 2, sx * (W / 2 - 0.015) + 0.012, H, D / 2, blk)
    ys = [0.16, 0.56, 0.96, 1.36, 1.74]
    for y in ys:
        box(P, -W / 2 + 0.005, y - 0.035, -D / 2 + 0.005, W / 2 - 0.005, y, D / 2 - 0.005, oak, (0, 0, 1, 0.35))
        box(P, -W / 2 + 0.03, y - 0.06, -D / 2 + 0.008, W / 2 - 0.03, y - 0.035, -D / 2 + 0.024, blk)
    box(P, -W / 2 + 0.03, 0.6, -D / 2 + 0.006, W / 2 - 0.03, 0.62, -D / 2 + 0.016, blk)
    return P, shelf_levels(ys, -W / 2 + 0.04, -D / 2 + 0.03, W / 2 - 0.04, D / 2 - 0.02, 0.45)


def rack_scandi():
    """скандинавский: белые боковины, берёзовые полки"""
    P = []
    wh, lt = flat((244, 244, 240)), wood("light")
    W, D, H = 1.0, 0.36, 1.72
    for sx in (-1, 1):
        box(P, sx * W / 2, 0, -D / 2, sx * (W / 2 - 0.022), H, D / 2, wh)
    box(P, -W / 2 + 0.022, 0.06, -D / 2, W / 2 - 0.022, H, -D / 2 + 0.008, flat((226, 230, 228)))
    box(P, -W / 2, H, -D / 2, W / 2, H + 0.022, D / 2, lt, (0, 0, 1, 0.3))
    ys = [0.10, 0.50, 0.90, 1.30]
    for y in ys:
        box(P, -W / 2 + 0.022, y - 0.024, -D / 2 + 0.008, W / 2 - 0.022, y, D / 2, lt, (0, 0, 1, 0.3))
    box(P, -W / 2 + 0.022, 0, D / 2 - 0.03, W / 2 - 0.022, 0.076, D / 2 - 0.012, wh)
    return P, shelf_levels(ys, -W / 2 + 0.03, -D / 2 + 0.015, W / 2 - 0.03, D / 2 - 0.01, 0.38) + [[H + 0.022, -W / 2 + 0.02, -D / 2 + 0.02, W / 2 - 0.02, D / 2 - 0.02, 0.45]]


def rack_classic():
    """классика: тёмное дерево, тумба с дверцами и карниз"""
    P = []
    dk, br = wood("dark"), flat((196, 164, 96))
    W, D, H = 1.1, 0.42, 2.1
    for sx in (-1, 1):
        box(P, sx * W / 2, 0, -D / 2, sx * (W / 2 - 0.03), H - 0.08, D / 2, dk)
    box(P, -W / 2 + 0.03, 0, -D / 2, W / 2 - 0.03, H - 0.08, -D / 2 + 0.012, dk)
    box(P, -W / 2 - 0.03, H - 0.08, -D / 2, W / 2 + 0.03, H, D / 2 + 0.03, dk, (0, 0, 1, 0.2))
    box(P, -W / 2 - 0.015, 0, -D / 2, W / 2 + 0.015, 0.07, D / 2 + 0.015, dk, (0, 0, 1, 0.2))
    box(P, -W / 2 + 0.03, 0.07, D / 2 - 0.02, -0.004, 0.60, D / 2, dk, (0.1, 0.1, 0.5, 0.9))
    box(P, 0.004, 0.07, D / 2 - 0.02, W / 2 - 0.03, 0.60, D / 2, dk, (0.5, 0.1, 0.9, 0.9))
    for sx in (-1, 1):
        cyl(P, sx * 0.05, D / 2 + 0.012, 0.012, 0.36, 0.385, br, n=8)
    ys = [0.64, 1.02, 1.38, 1.72]
    for y in ys:
        box(P, -W / 2 + 0.03, y - 0.03, -D / 2 + 0.012, W / 2 - 0.03, y, D / 2 - 0.005, dk, (0, 0, 1, 0.3))
    return P, shelf_levels(ys, -W / 2 + 0.04, -D / 2 + 0.02, W / 2 - 0.04, D / 2 - 0.02, 0.26)


def rack_cube():
    """стеллаж-соты: белые ячейки 3 x 4"""
    P = []
    wh = flat((246, 246, 244))
    W, D, nx, ny, t = 1.38, 0.36, 3, 4, 0.024
    cw = (W - t) / nx
    ch = 0.36
    H = ny * ch + t
    for k in range(nx + 1):
        x = -W / 2 + k * cw
        box(P, x, 0, -D / 2, x + t, H, D / 2, wh)
    lv = []
    for j in range(ny + 1):
        y = j * ch
        box(P, -W / 2, y, -D / 2, W / 2, y + t, D / 2, wh)
        if j < ny:
            for k in range(nx):
                x = -W / 2 + k * cw
                lv.append([y + t, x + t + 0.006, -D / 2 + 0.012, x + cw - 0.006, D / 2 - 0.01, ch - t - 0.012])
    box(P, -W / 2, 0, -D / 2, W / 2, H, -D / 2 + 0.006, flat((214, 220, 222)))
    lv.append([H, -W / 2 + 0.02, -D / 2 + 0.02, W / 2 - 0.02, D / 2 - 0.02, 0.5])
    return P, lv


def rack_wire():
    """сетчатый чёрный: тонкие стойки и полки из прутка"""
    P = []
    blk = flat((34, 35, 38))
    W, D, H = 0.9, 0.45, 1.8
    for sx in (-1, 1):
        for sz in (-1, 1):
            cyl(P, sx * (W / 2 - 0.012), sz * (D / 2 - 0.012), 0.012, 0, H, blk, n=6)
    ys = [0.14, 0.56, 0.98, 1.40]
    for y in ys:
        for sz in (-1, 1):
            box(P, -W / 2, y - 0.03, sz * (D / 2 - 0.004), W / 2, y, sz * (D / 2 - 0.016), blk)
        for sx in (-1, 1):
            box(P, sx * (W / 2 - 0.004), y - 0.03, -D / 2, sx * (W / 2 - 0.016), y, D / 2, blk)
        for k in range(1, 10):
            z = -D / 2 + D * k / 10
            box(P, -W / 2, y - 0.008, z - 0.004, W / 2, y, z + 0.004, blk)
    return P, shelf_levels(ys, -W / 2 + 0.03, -D / 2 + 0.03, W / 2 - 0.03, D / 2 - 0.03, 0.36)


def table_promo():
    """промо-стол в два яруса"""
    P = []
    oak, blk = wood("oak"), flat((30, 31, 34))
    W, D = 1.3, 0.85
    for sx in (-1, 1):
        for sz in (-1, 1):
            x, z = sx * (W / 2 - 0.05), sz * (D / 2 - 0.05)
            box(P, x - 0.025, 0, z - 0.025, x + 0.025, 0.56, z + 0.025, blk)
    box(P, -W / 2, 0.56, -D / 2, W / 2, 0.60, D / 2, oak, (0, 0, 1, 0.6))
    box(P, -W / 2 + 0.06, 0.16, -D / 2 + 0.06, W / 2 - 0.06, 0.19, D / 2 - 0.06, oak, (0, 0, 1, 0.6))
    w2, d2 = 0.84, 0.36
    box(P, -w2 / 2 + 0.03, 0.60, -d2 / 2 + 0.03, w2 / 2 - 0.03, 0.87, d2 / 2 - 0.03, blk)
    box(P, -w2 / 2, 0.87, -d2 / 2, w2 / 2, 0.90, d2 / 2, oak, (0, 0, 1, 0.4))
    lv = [[0.90, -w2 / 2 + 0.01, -d2 / 2 + 0.01, w2 / 2 - 0.01, d2 / 2 - 0.01, 0.6],
          [0.60, -W / 2 + 0.02, d2 / 2 + 0.005, W / 2 - 0.02, D / 2 - 0.02, 0.6],
          [0.60, -W / 2 + 0.02, -D / 2 + 0.02, W / 2 - 0.02, -d2 / 2 - 0.005, 0.6],
          [0.19, -W / 2 + 0.09, -D / 2 + 0.09, W / 2 - 0.09, D / 2 - 0.09, 0.33]]
    return P, lv


def bin_dump():
    """корзина-накопитель для распродаж"""
    P = []
    st, red = flat((196, 200, 206)), flat((206, 44, 48))
    W, D, H = 0.8, 0.6, 0.82
    for sx in (-1, 1):
        for sz in (-1, 1):
            box(P, sx * W / 2, 0, sz * D / 2, sx * (W / 2 - 0.022), H, sz * (D / 2 - 0.022), st)
    for y in (0.36, 0.52, 0.68, H - 0.02):
        for sz in (-1, 1):
            box(P, -W / 2, y, sz * D / 2, W / 2, y + 0.014, sz * (D / 2 - 0.012), st)
        for sx in (-1, 1):
            box(P, sx * W / 2, y, -D / 2, sx * (W / 2 - 0.012), y + 0.014, D / 2, st)
    for k in range(1, 8):
        x = -W / 2 + W * k / 8
        for sz in (-1, 1):
            box(P, x - 0.004, 0.36, sz * D / 2, x + 0.004, H, sz * (D / 2 - 0.008), st)
    box(P, -W / 2 + 0.01, 0.345, -D / 2 + 0.01, W / 2 - 0.01, 0.36, D / 2 - 0.01, st)
    t = text_img("x_sale_band.jpg", (256, 48), (206, 44, 48), [("РАСПРОДАЖА", 0.5, 0.62, (255, 255, 255))])
    box(P, -W / 2 + 0.02, H - 0.16, D / 2, W / 2 - 0.02, H - 0.03, D / 2 + 0.006, red)
    face(P, -W / 2 + 0.02, H - 0.16, W / 2 - 0.02, H - 0.03, D / 2 + 0.007, t)
    return P, [[0.36, -W / 2 + 0.03, -D / 2 + 0.03, W / 2 - 0.03, D / 2 - 0.03, 0.6]]


def crate_stand():
    """овощной развал: два яруса деревянных ящиков"""
    P = []
    oak, lt = wood("oak"), wood("light")
    W, D = 1.2, 0.8
    lv = []
    for (z0, z1, y) in ((0.0, D / 2, 0.52), (-D / 2, 0.0, 0.82)):
        for sx in (-1, 1):
            for z in (z0 + 0.03, z1 - 0.03):
                box(P, sx * (W / 2 - 0.03) - 0.025, 0, z - 0.025, sx * (W / 2 - 0.03) + 0.025, y, z + 0.025, oak)
        box(P, -W / 2, y - 0.03, z0, W / 2, y, z1, lt, (0, 0, 1, 0.4))
        for k in range(2):                      # бортики ящиков
            x0, x1 = -W / 2 + k * W / 2, -W / 2 + (k + 1) * W / 2
            box(P, x0, y, z1 - 0.014, x1, y + 0.09, z1, lt, (0, 0, 1, 0.15))
            box(P, x0, y, z0, x1, y + 0.13, z0 + 0.014, lt, (0, 0, 1, 0.2))
            box(P, x0, y, z0, x0 + 0.014, y + 0.11, z1, lt, (0, 0, 0.5, 0.2))
            box(P, x1 - 0.014, y, z0, x1, y + 0.11, z1, lt, (0, 0, 0.5, 0.2))
            lv.append([y, x0 + 0.02, z0 + 0.02, x1 - 0.02, z1 - 0.02, 0.5])
    return P, lv


# ----------------------------------------------------------------------------- одежда
def rail(kind):
    P = []
    W = 1.2 if kind == "single" else 1.4
    met = flat((204, 208, 214)) if kind == "single" else flat((30, 31, 34))
    ry = 1.57
    for sx in (-1, 1):
        x = sx * (W / 2 - 0.015)
        box(P, x - 0.015, 0.03, -0.015, x + 0.015, ry + 0.014, 0.015, met)
        box(P, x - 0.02, 0, -0.27, x + 0.02, 0.03, 0.27, met)
    tube_x(P, ry, 0, 0.014, -W / 2 + 0.01, W / 2 - 0.01, met)
    box(P, -W / 2 + 0.03, 0.10, -0.012, W / 2 - 0.03, 0.124, 0.012, met)
    if kind == "loft":
        oak = wood("oak")
        box(P, -W / 2 + 0.03, 0.124, -0.2, W / 2 - 0.03, 0.15, 0.2, oak, (0, 0, 1, 0.3))
        box(P, -W / 2 - 0.01, ry + 0.014, -0.16, W / 2 + 0.01, ry + 0.04, 0.16, oak, (0, 0, 1, 0.3))
    y = ry + 0.014 - HANG_H
    return P, [[y, -W / 2 + 0.05, -0.33, W / 2 - 0.05, 0.33, HANG_H + 0.005]]


def garments(kind):
    """одежда на плечиках: низ упаковки - воображаемая плоскость под вешалом, верх крючка - на высоте HANG_H"""
    P = []
    st, wd = flat((190, 194, 200)), wood("light")
    if kind == "tshirts":
        cols, n, step, th, y0, slv = [(236, 236, 232), (52, 92, 160), (206, 60, 56), (40, 42, 48), (236, 196, 70), (86, 150, 110)], 6, 0.075, 0.016, 0.30, 0.20
    else:
        cols, n, step, th, y0, slv = [(44, 52, 70), (120, 62, 44), (62, 86, 66), (30, 30, 34)], 4, 0.12, 0.04, 0.14, 0.52
    for i in range(n):
        x = (i - (n - 1) / 2) * step
        c = flat(cols[i % len(cols)])
        box(P, x - 0.004, HANG_H - 0.06, -0.004, x + 0.004, HANG_H, 0.004, st)
        box(P, x - 0.006, HANG_H - 0.085, -0.2, x + 0.006, HANG_H - 0.06, 0.2, wd)
        box(P, x - th, y0, -0.2, x + th, HANG_H - 0.075, 0.2, c)
        for sz in (-1, 1):
            box(P, x - th, HANG_H - 0.075 - slv, sz * 0.2, x + th, HANG_H - 0.085, sz * 0.295, c)
        if kind == "jackets":
            box(P, x - th - 0.004, y0 + 0.02, -0.006, x + th + 0.004, HANG_H - 0.12, 0.006, flat((200, 200, 204)))
    # невидимая точка в y = 0: начало отсчёта упаковки остаётся на воображаемой плоскости под вешалом
    P.append(M.quad_part([(0, 0, 0), (0.0004, 0, 0), (0, 0, 0.0004)], [(0, 0), (0, 0), (0, 0)], st))
    return P, None


def jeans():
    P = []
    cols = [(54, 78, 124), (36, 52, 88), (84, 110, 150), (40, 42, 50)]
    for s in range(2):
        for k in range(4):
            x = (s - 0.5) * 0.30
            dz = 0.006 * ((k * 7 + s * 3) % 3 - 1)
            box(P, x - 0.135, k * 0.036, -0.16 + dz, x + 0.135, k * 0.036 + 0.033, 0.16 + dz, flat(cols[(k + s) % 4]))
            box(P, x - 0.05, k * 0.036 + 0.006, 0.16 + dz, x + 0.05, k * 0.036 + 0.028, 0.162 + dz, flat((196, 150, 90)))
    return P, None


def shoes():
    P = []
    t = M.label_texture("goods_shoes.jpg", (236, 232, 222), (190, 70, 40), "ОБУВЬ", "р. 36–45", "band", top=(236, 232, 222))
    for i in range(3):
        for j in range(2):
            x, y = (i - 1) * 0.185, j * 0.115
            M.lbox(P, x - 0.088, y, -0.15, x + 0.088, y + 0.112, 0.15, t, front=(0.02, 0.5, 0.48, 0.98), side=(0.52, 0.02, 0.98, 0.7), top=(0.52, 0.02, 0.98, 0.7))
    return P, None


def mannequin():
    P = []
    wh, st = flat((238, 236, 232)), flat((196, 200, 206))
    shirt, jean = flat((196, 62, 58)), flat((48, 70, 116))
    cyl(P, 0, 0, 0.19, 0, 0.02, st, n=16)
    for sx in (-1, 1):
        cyl(P, sx * 0.085, 0, 0.058, 0.02, 0.88, jean, n=8, r1=0.078)
        cyl(P, sx * 0.235, 0, 0.04, 0.82, 1.40, shirt if True else wh, n=8, r1=0.05)
        cyl(P, sx * 0.235, 0, 0.034, 0.70, 0.82, wh, n=8, r1=0.038)
    box(P, -0.17, 0.80, -0.095, 0.17, 0.96, 0.095, jean)
    box(P, -0.185, 0.94, -0.105, 0.185, 1.42, 0.105, shirt)
    cyl(P, 0, 0, 0.048, 1.42, 1.50, wh, n=8)
    cyl(P, 0, 0, 0.078, 1.50, 1.60, wh, n=10, r1=0.094)
    cyl(P, 0, 0, 0.094, 1.60, 1.70, wh, n=10, r1=0.062)
    return P, None


def fitting_room():
    P = []
    wh, oak, st = flat((240, 240, 236)), wood("oak"), flat((196, 200, 206))
    cur = flat((122, 44, 60))
    W, D, H = 1.0, 1.0, 2.1
    box(P, -W / 2, 0, -D / 2, W / 2, H, -D / 2 + 0.03, wh)
    for sx in (-1, 1):
        box(P, sx * W / 2, 0, -D / 2, sx * (W / 2 - 0.03), H, D / 2, wh)
        box(P, sx * (W / 2 + 0.004), 0, D / 2 - 0.04, sx * (W / 2 - 0.05), H + 0.004, D / 2 + 0.004, oak, (0, 0, 0.2, 1))
    box(P, -W / 2 + 0.05, H - 0.12, D / 2 - 0.038, W / 2 - 0.05, H + 0.002, D / 2 + 0.002, oak, (0, 0, 1, 0.2))
    tube_x(P, H - 0.16, D / 2 - 0.07, 0.012, -W / 2 + 0.03, W / 2 - 0.03, st)
    for k in range(6):                                     # штора складками, отодвинута на две трети
        x = -W / 2 + 0.05 + k * 0.1
        box(P, x, 0.12, D / 2 - 0.085 - 0.02 * (k % 2), x + 0.1, H - 0.17, D / 2 - 0.065 - 0.02 * (k % 2), cur)
    mir = mirror_tex()
    face(P, -0.22, 0.45, 0.22, 1.85, -D / 2 + 0.032, mir)
    box(P, -W / 2 + 0.03, 0.40, -D / 2 + 0.03, -W / 2 + 0.33, 0.44, -D / 2 + 0.40, oak)
    box(P, -W / 2 + 0.05, 0, -D / 2 + 0.05, -W / 2 + 0.09, 0.40, -D / 2 + 0.09, st)
    box(P, -W / 2 + 0.27, 0, -D / 2 + 0.34, -W / 2 + 0.31, 0.40, -D / 2 + 0.38, st)
    return P, None


def glass_tex():
    """«стекло» витрин: почти всё прозрачно, остаются тонкие блики и кромка"""
    im = Image.new("RGBA", (128, 128), (236, 246, 250, 0))
    d = ImageDraw.Draw(im)
    for x0 in (18, 30, 84):
        d.line((x0, 127, x0 + 46, 0), fill=(240, 248, 252, 255), width=1 if x0 != 30 else 2)
    d.rectangle((0, 0, 127, 127), outline=(214, 224, 230, 255), width=2)
    im.save(os.path.join(M.OUT, "x_glass.png"))
    return "x_glass.png"


def mirror_tex():
    a = np.zeros((128, 64, 3), np.float32)
    yy, xx = np.mgrid[0:128, 0:64]
    g = 0.5 + 0.5 * np.sin((xx * 2 + yy) / 40.0)
    a[:] = np.array([176, 196, 210], np.float32)
    a += g[..., None] * np.array([52, 44, 36], np.float32)
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(M.OUT, "x_mirror.jpg"), quality=92)
    return "x_mirror.jpg"


def mirror_floor():
    P = []
    oak = wood("oak")
    box(P, -0.31, 0.03, -0.02, 0.31, 1.72, 0.02, oak, (0, 0, 0.3, 1))
    box(P, -0.31, 0, -0.2, 0.31, 0.03, 0.2, oak, (0, 0, 1, 0.3))
    face(P, -0.26, 0.09, 0.26, 1.67, 0.021, mirror_tex())
    return P, None


# ----------------------------------------------------------------------------- мясо
def meat_counter():
    P = []
    wh, dk, st = flat((242, 243, 245)), flat((46, 50, 58)), flat((200, 204, 210))
    red = text_img("x_meat_band.jpg", (512, 64), (168, 36, 40), [("МЯСО · ПТИЦА · ФАРШ", 0.5, 0.56, (255, 255, 255))])
    gl = glass_tex()
    W, D = 1.5, 0.9
    box(P, -W / 2, 0, -D / 2, W / 2, 0.1, D / 2 - 0.03, dk)
    box(P, -W / 2, 0.1, -D / 2, W / 2, 0.80, D / 2, wh)
    face(P, -W / 2, 0.52, W / 2, 0.74, D / 2 + 0.002, red)
    box(P, -W / 2 + 0.04, 0.80, -D / 2 + 0.30, W / 2 - 0.04, 0.83, D / 2 - 0.05, st)                # охлаждаемая дека
    box(P, -W / 2, 0.80, -D / 2, W / 2, 0.93, -D / 2 + 0.28, st)                                    # рабочая полка продавца
    for sx in (-1, 1):                                                                              # боковины со стеклом
        box(P, sx * W / 2, 0.80, -D / 2 + 0.28, sx * (W / 2 - 0.03), 0.86, D / 2, wh)
        P.append(M.quad_part([(sx * (W / 2 - 0.015), 0.86, D / 2 - 0.01), (sx * (W / 2 - 0.015), 0.86, -D / 2 + 0.28),
                              (sx * (W / 2 - 0.015), 1.24, -D / 2 + 0.28), (sx * (W / 2 - 0.015), 1.24, D / 2 - 0.2)], [(0, 1), (1, 1), (1, 0), (0, 0)], gl, M.F_ALPHA | M.F_TWOSIDED))
    P.append(M.quad_part([(-W / 2 + 0.03, 0.80, D / 2 - 0.01), (W / 2 - 0.03, 0.80, D / 2 - 0.01), (W / 2 - 0.03, 1.24, D / 2 - 0.2), (-W / 2 + 0.03, 1.24, D / 2 - 0.2)],
                         [(0, 1), (2, 1), (2, 0), (0, 0)], gl, M.F_ALPHA | M.F_TWOSIDED))             # гнутое стекло спереди
    box(P, -W / 2, 1.24, -D / 2 + 0.26, W / 2, 1.26, D / 2 - 0.19, st)
    box(P, -W / 2 + 0.05, 1.225, -D / 2 + 0.3, W / 2 - 0.05, 1.238, -D / 2 + 0.36, flat((255, 244, 236)), fl=M.F_EMISSIVE)
    return P, [[0.83, -W / 2 + 0.06, -D / 2 + 0.31, W / 2 - 0.06, D / 2 - 0.09, 0.30]]


def trays(name, base, accent, text, sub, nx, nz, w, h, d):
    P = []
    t = M.label_texture(name, base, accent, text, sub, "meat", top=(240, 240, 236))
    for i in range(nx):
        for j in range(nz):
            x, z = (i - (nx - 1) / 2) * (w + 0.012), (j - (nz - 1) / 2) * (d + 0.012)
            M.lbox(P, x - w / 2, 0, z - d / 2, x + w / 2, h, z + d / 2, t, front=(0.52, 0.02, 0.98, 0.3), side=(0.52, 0.02, 0.98, 0.3), top=(0.01, 0.01, 0.49, 0.99))
    return P, None


# ----------------------------------------------------------------------------- пекарня
def oven():
    P = []
    st, dk, blk = flat((198, 202, 208)), flat((120, 124, 130)), flat((26, 27, 30))
    W, D = 0.85, 0.8
    for sx in (-1, 1):
        for sz in (-1, 1):
            x, z = sx * (W / 2 - 0.025), sz * (D / 2 - 0.025)
            box(P, x - 0.02, 0, z - 0.02, x + 0.02, 0.82, z + 0.02, st)
        for y in (0.2, 0.34, 0.48, 0.62):                          # направляющие под противни
            box(P, sx * (W / 2 - 0.045), y, -D / 2 + 0.03, sx * (W / 2 - 0.075), y + 0.012, D / 2 - 0.03, dk)
    for y in (0.2, 0.48):
        box(P, -W / 2 + 0.06, y + 0.012, -D / 2 + 0.05, W / 2 - 0.06, y + 0.03, D / 2 - 0.05, dk)
    box(P, -W / 2, 0.80, -D / 2, W / 2, 0.84, D / 2, st)
    box(P, -W / 2, 0.84, -D / 2, W / 2, 1.64, D / 2, st)
    box(P, -W / 2 + 0.03, 0.88, D / 2, W / 2 - 0.20, 1.60, D / 2 + 0.03, dk)
    # окно дверцы: тёплый свет и противни
    im = Image.new("RGB", (64, 96), (40, 22, 10))
    d = ImageDraw.Draw(im)
    for y in range(96):
        k = 1 - abs(y - 40) / 70.0
        d.line((0, y, 64, y), fill=(int(70 + 150 * k), int(34 + 80 * k), int(8 + 20 * k)))
    for y in (22, 44, 66, 86):
        d.rectangle((2, y, 62, y + 2), fill=(36, 30, 26))
        for x in range(8, 60, 12):
            d.ellipse((x - 5, y - 8, x + 5, y), fill=(206, 140, 60))
    im.save(os.path.join(M.OUT, "x_oven_glass.jpg"), quality=92)
    face(P, -W / 2 + 0.09, 0.95, W / 2 - 0.26, 1.53, D / 2 + 0.031, "x_oven_glass.jpg", fl=M.F_EMISSIVE)
    cyl(P, W / 2 - 0.225, D / 2 + 0.065, 0.012, 0.96, 1.52, st, n=8)
    for y in (0.99, 1.49):
        box(P, W / 2 - 0.235, y - 0.01, D / 2 + 0.03, W / 2 - 0.215, y + 0.01, D / 2 + 0.07, st)
    box(P, W / 2 - 0.17, 0.88, D / 2, W / 2 - 0.02, 1.60, D / 2 + 0.018, blk)
    box(P, W / 2 - 0.15, 1.44, D / 2 + 0.018, W / 2 - 0.04, 1.52, D / 2 + 0.021, flat((120, 255, 150)), fl=M.F_EMISSIVE)
    for y in (1.02, 1.16, 1.30):
        box(P, W / 2 - 0.125, y - 0.03, D / 2 + 0.018, W / 2 - 0.065, y + 0.03, D / 2 + 0.04, st)
    box(P, -0.12, 1.64, -D / 2 + 0.08, 0.12, 1.74, -D / 2 + 0.26, dk)
    return P, None


def bakery_counter():
    """хлебный стеллаж: дуб, бортики-корзины, вывеска"""
    P = []
    oak, dk = wood("oak"), wood("dark")
    W, D, H = 1.2, 0.55, 1.62
    for sx in (-1, 1):
        box(P, sx * W / 2, 0, -D / 2, sx * (W / 2 - 0.03), H - 0.2, D / 2, oak, (0, 0, 0.4, 1))
    box(P, -W / 2 + 0.03, 0.08, -D / 2, W / 2 - 0.03, H - 0.2, -D / 2 + 0.012, dk)
    box(P, -W / 2 + 0.03, 0, D / 2 - 0.05, W / 2 - 0.03, 0.08, D / 2 - 0.03, dk)
    ys = [0.36, 0.72, 1.06]
    for y in ys:
        box(P, -W / 2 + 0.03, y - 0.028, -D / 2 + 0.012, W / 2 - 0.03, y, D / 2, oak, (0, 0, 1, 0.4))
        box(P, -W / 2 + 0.03, y, D / 2 - 0.014, W / 2 - 0.03, y + 0.07, D / 2, oak, (0, 0, 1, 0.12))
    t = text_img("x_bread_sign.jpg", (512, 96), (58, 40, 30), [("СВЕЖИЙ ХЛЕБ", 0.5, 0.58, (250, 226, 170))])
    box(P, -W / 2, H - 0.2, -D / 2, W / 2, H, -D / 2 + 0.04, dk)
    face(P, -W / 2 + 0.02, H - 0.185, W / 2 - 0.02, H - 0.015, -D / 2 + 0.041, t)
    box(P, -W / 2 + 0.05, H - 0.23, -D / 2 + 0.04, W / 2 - 0.05, H - 0.215, -D / 2 + 0.1, flat((255, 236, 200)), fl=M.F_EMISSIVE)
    lv = [[y, -W / 2 + 0.04, -D / 2 + 0.02, W / 2 - 0.04, D / 2 - 0.02, c] for y, c in zip(ys, (0.3, 0.28, 0.3))]
    return P, lv


def bakery_case():
    """прилавок со стеклянной витриной для выпечки"""
    P = []
    oak, dk, st = wood("oak"), flat((40, 42, 46)), flat((200, 204, 210))
    gl = glass_tex()
    W, D = 1.2, 0.7
    box(P, -W / 2, 0, -D / 2, W / 2, 0.08, D / 2 - 0.03, dk)
    box(P, -W / 2, 0.08, -D / 2, W / 2, 0.86, D / 2, oak, (0, 0, 1, 0.7))
    box(P, -W / 2 - 0.01, 0.86, -D / 2 - 0.01, W / 2 + 0.01, 0.89, D / 2 + 0.01, dk)
    G = M.F_ALPHA | M.F_TWOSIDED
    face(P, -W / 2 + 0.02, 0.89, W / 2 - 0.02, 1.30, D / 2 - 0.02, gl, (0, 0, 2, 1), fl=G)
    for sx in (-1, 1):
        x = sx * (W / 2 - 0.02)
        P.append(M.quad_part([(x, 0.89, D / 2 - 0.02), (x, 0.89, -D / 2 + 0.1), (x, 1.30, -D / 2 + 0.1), (x, 1.30, D / 2 - 0.02)], [(0, 1), (1, 1), (1, 0), (0, 0)], gl, G))
        box(P, x - 0.01, 0.89, D / 2 - 0.03, x + 0.01, 1.30, D / 2 - 0.01, st)
    box(P, -W / 2 + 0.01, 1.30, -D / 2 + 0.08, W / 2 - 0.01, 1.32, D / 2 - 0.005, st)
    box(P, -W / 2 + 0.03, 1.087, -D / 2 + 0.12, W / 2 - 0.03, 1.095, D / 2 - 0.04, st)
    box(P, -W / 2 + 0.05, 1.285, -D / 2 + 0.12, W / 2 - 0.05, 1.298, -D / 2 + 0.18, flat((255, 232, 190)), fl=M.F_EMISSIVE)
    return P, [[0.89, -W / 2 + 0.04, -D / 2 + 0.12, W / 2 - 0.04, D / 2 - 0.04, 0.18], [1.095, -W / 2 + 0.04, -D / 2 + 0.13, W / 2 - 0.04, D / 2 - 0.05, 0.17]]


def dough(kind):
    names = {"baguette": ("БАГЕТ", (60, 120, 196)), "croissant": ("КРУАССАН", (70, 140, 170)), "bun": ("БУЛОЧКА", (96, 110, 190)), "loaf": ("ХЛЕБ", (50, 100, 150))}
    txt, col = names[kind]
    P = []
    t = M.label_texture("goods_dough_%s.jpg" % kind, col, (255, 255, 255), txt, "заморозка · выпекать", "dark", top=col)
    M.lbox(P, -0.2, 0, -0.15, 0.2, 0.2, 0.15, t, front=(0.02, 0.02, 0.48, 0.98), side=(0.52, 0.02, 0.98, 0.7), top=(0.52, 0.02, 0.98, 0.7))
    return P, None


def bread(kind):
    P = []
    if kind == "baguette":
        t = crust("x_crust_baguette.jpg", (206, 146, 66), (140, 84, 30))
        for j in range(6):
            z = (j - 2.5) * 0.068
            for q in M.cyl_x_part(0, 0.031, z, 0.031, -0.26, 0.26, t, t, n=8):
                if len(q["pos"]) == 4:
                    q["uv"] = np.array([(0, 0.2), (0, 0.8), (1, 0.8), (1, 0.2)], np.float32)
                else:
                    q["uv"] = (np.array([0.5, 0.05]) + (q["uv"] - 0.5) * 0.08).astype(np.float32)
                P.append(q)
    elif kind == "croissant":
        t = crust("x_crust_croissant.jpg", (214, 150, 62), (150, 88, 28))
        for i in range(4):
            for j in range(2):
                x, z = (i - 1.5) * 0.15, (j - 0.5) * 0.11
                for (xa, xb, r, dz) in ((-0.058, -0.026, 0.02, 0.018), (-0.026, 0.026, 0.03, 0.0), (0.026, 0.058, 0.02, 0.018)):
                    for q in M.cyl_x_part(0, r, z + dz, r, x + xa, x + xb, t, t, n=8):
                        if len(q["pos"]) != 4:
                            q["uv"] = (np.array([0.5, 0.05]) + (q["uv"] - 0.5) * 0.08).astype(np.float32)
                        else:
                            q["uv"] = np.array([(0, 0.2), (0, 0.8), (0.4, 0.8), (0.4, 0.2)], np.float32)
                        P.append(q)
    elif kind == "bun":
        t = crust("x_crust_bun.jpg", (196, 132, 62), (120, 70, 30), slashes=False)
        im = Image.open(os.path.join(M.OUT, t)).convert("RGB")
        d = ImageDraw.Draw(im)
        for r in (6, 14, 22):
            d.ellipse((32 - r, 32 - r, 32 + r, 32 + r), outline=(110, 62, 30), width=2)
        im.save(os.path.join(M.OUT, t), quality=90)
        for i in range(4):
            for j in range(2):
                x, z = (i - 1.5) * 0.105, (j - 0.5) * 0.105
                cyl(P, x, z, 0.05, 0, 0.03, t, n=10, r1=0.048, uv=(0, 0, 1, 0.12))
                cyl(P, x, z, 0.048, 0.03, 0.052, t, n=10, r1=0.034, uv=(0.1, 0.1, 0.9, 0.9))
    else:
        t = crust("x_crust_loaf.jpg", (170, 110, 56), (96, 58, 28))
        for i in range(5):
            x = (i - 2) * 0.125
            poly = [(x - 0.055, -0.10), (x - 0.04, -0.125), (x + 0.04, -0.125), (x + 0.055, -0.10), (x + 0.055, 0.10), (x + 0.04, 0.125), (x - 0.04, 0.125), (x - 0.055, 0.10)]
            P += M.prism_part(poly[::-1], 0, 0.085, (0, 0, 1, 1), t)
            poly2 = [(x + (px - x) * 0.72, pz * 0.86) for px, pz in poly]
            P += M.prism_part(poly2[::-1], 0.085, 0.105, (0, 0.15, 1, 0.85), t)
    return P, None


# ----------------------------------------------------------------------------- декор
def rug():
    def deco(d, s):
        w, h = s
        d.rectangle((0, 0, w, h), fill=(134, 36, 40))
        d.rectangle((14, 14, w - 14, h - 14), outline=(226, 196, 130), width=5)
        d.rectangle((30, 30, w - 30, h - 30), fill=(96, 26, 34))
        for k in range(5):
            cx = w * (k + 0.5) / 5
            d.polygon([(cx, h * 0.28), (cx + 26, h / 2), (cx, h * 0.72), (cx - 26, h / 2)], fill=(226, 196, 130))
            d.polygon([(cx, h * 0.38), (cx + 12, h / 2), (cx, h * 0.62), (cx - 12, h / 2)], fill=(40, 60, 96))
    t = text_img("x_rug.jpg", (384, 256), (134, 36, 40), [], deco)
    P = []
    box(P, -1.0, 0, -0.7, 1.0, 0.012, 0.7, t, (0, 0, 1, 1))
    return P, None


def poster(kind):
    spec = {
        "sale": ((206, 40, 44), [("СКИДКИ", 0.2, 0.15, (255, 255, 255)), ("−30%", 0.5, 0.3, (255, 226, 80)), ("на всё по пятницам", 0.82, 0.06, (255, 255, 255))]),
        "bread": ((70, 48, 34), [("СВЕЖАЯ", 0.18, 0.11, (250, 226, 170)), ("ВЫПЕЧКА", 0.32, 0.11, (250, 226, 170)), ("каждый час", 0.84, 0.065, (255, 255, 255))]),
        "fashion": ((28, 30, 36), [("НОВАЯ", 0.2, 0.11, (255, 255, 255)), ("КОЛЛЕКЦИЯ", 0.34, 0.1, (255, 255, 255)), ("осень — зима", 0.84, 0.06, (230, 190, 120))]),
    }[kind]

    def deco(d, s):
        w, h = s
        d.rectangle((8, 8, w - 8, h - 8), outline=(255, 255, 255), width=3)
        if kind == "bread":
            d.ellipse((w * 0.2, h * 0.48, w * 0.8, h * 0.7), fill=(206, 146, 66))
            for k in range(4):
                x = w * (0.32 + 0.12 * k)
                d.line((x, h * 0.52, x + 14, h * 0.64), fill=(240, 200, 130), width=5)
        elif kind == "fashion":
            d.polygon([(w * 0.3, h * 0.48), (w * 0.7, h * 0.48), (w * 0.78, h * 0.58), (w * 0.66, h * 0.62), (w * 0.66, h * 0.76), (w * 0.34, h * 0.76), (w * 0.34, h * 0.62), (w * 0.22, h * 0.58)], fill=(230, 190, 120))
    t = text_img("x_poster_%s.jpg" % kind, (256, 360), spec[0], spec[1], deco)
    P = []
    box(P, -0.31, 0, 0, 0.31, 0.86, 0.018, flat((24, 24, 26)))
    face(P, -0.295, 0.015, 0.295, 0.845, 0.019, t)
    return P, None


def board_chalk():
    def deco(d, s):
        w, h = s
        d.rectangle((6, 6, w - 6, h - 6), outline=(236, 236, 226), width=2)
        d.ellipse((w * 0.36, h * 0.52, w * 0.64, h * 0.66), outline=(250, 210, 130), width=4)
        d.line((w * 0.2, h * 0.42, w * 0.8, h * 0.42), fill=(236, 236, 226), width=2)
    t = text_img("x_chalk.jpg", (192, 288), (36, 44, 42), [("СЕГОДНЯ", 0.14, 0.09, (255, 255, 240)), ("свежий хлеб", 0.3, 0.075, (250, 210, 130)), ("кофе 99 ₽", 0.78, 0.085, (255, 255, 240)), ("заходите!", 0.9, 0.06, (160, 220, 170))], deco)
    P = []
    oak = wood("oak")
    box(P, -0.31, 0.12, -0.02, 0.31, 1.06, 0.02, oak, (0, 0, 0.5, 1))
    face(P, -0.28, 0.16, 0.28, 1.03, 0.021, t)
    face(P, -0.28, 0.16, 0.28, 1.03, -0.021, t, back=True)
    for sx in (-1, 1):
        box(P, sx * 0.31, 0, -0.22, sx * 0.27, 0.04, 0.22, oak, (0, 0, 0.2, 1))
        box(P, sx * 0.31, 0.04, -0.02, sx * 0.27, 0.12, 0.02, oak, (0, 0, 0.2, 1))
    return P, None


def banner_rollup():
    def deco(d, s):
        w, h = s
        d.rectangle((0, h * 0.62, w, h), fill=(255, 255, 255))
        d.ellipse((w * 0.2, h * 0.3, w * 0.8, h * 0.52), fill=(255, 226, 80))
    t = text_img("x_rollup.jpg", (192, 480), (36, 112, 190), [("АКЦИЯ", 0.12, 0.085, (255, 255, 255)), ("2 = 3", 0.41, 0.1, (36, 60, 110)), ("третий товар", 0.72, 0.045, (36, 60, 110)), ("в подарок", 0.8, 0.045, (36, 60, 110))], deco)
    P = []
    st = flat((190, 194, 200))
    box(P, -0.44, 0, -0.09, 0.44, 0.06, 0.09, st)
    box(P, -0.01, 0.06, -0.03, 0.01, 2.0, -0.015, st)
    box(P, -0.41, 1.98, -0.016, 0.41, 2.0, 0.006, st)
    face(P, -0.4, 0.06, 0.4, 1.98, 0.0, t)
    face(P, -0.4, 0.06, 0.4, 1.98, -0.004, flat((226, 228, 232)), back=True)
    return P, None


def lamp_floor():
    P = []
    blk = flat((30, 31, 34))
    cyl(P, 0, 0, 0.16, 0, 0.02, blk, n=14)
    cyl(P, 0, 0, 0.012, 0.02, 1.36, blk, n=6)
    cyl(P, 0, 0, 0.21, 1.30, 1.60, flat((255, 240, 206)), n=14, r1=0.15, fl=M.F_EMISSIVE | M.F_TWOSIDED, caps=False)
    return P, None


def basket_stack():
    P = []
    red, blk = flat((204, 44, 48)), flat((30, 31, 34))
    w, d = 0.44, 0.30
    for k in range(5):
        y0 = k * 0.055
        y1 = y0 + 0.20
        ya = y0 if k == 0 else y1 - 0.055
        for sz in (-1, 1):
            box(P, -w / 2, ya, sz * d / 2, w / 2, y1, sz * (d / 2 - 0.012), red)
        for sx in (-1, 1):
            box(P, sx * w / 2, ya, -d / 2, sx * (w / 2 - 0.012), y1, d / 2, red)
    box(P, -w / 2 + 0.012, 0.0, -d / 2 + 0.012, w / 2 - 0.012, 0.012, d / 2 - 0.012, red)
    top = 4 * 0.055 + 0.20
    for sz in (-1, 1):
        box(P, -0.12, top, sz * 0.06, 0.12, top + 0.014, sz * 0.06 + 0.014, blk)
    return P, None


def screen_divider():
    P = []
    oak = wood("oak")
    W, H = 1.2, 1.8
    box(P, -W / 2, 0.04, -0.025, W / 2, 0.10, 0.025, oak, (0, 0, 1, 0.1))
    box(P, -W / 2, H - 0.06, -0.025, W / 2, H, 0.025, oak, (0, 0, 1, 0.1))
    n = 13
    for k in range(n):
        x = -W / 2 + 0.02 + (W - 0.04) * k / (n - 1)
        box(P, x - 0.02, 0.10, -0.018, x + 0.02, H - 0.06, 0.018, oak, (0, 0, 0.1, 1))
    for sx in (-1, 1):
        box(P, sx * (W / 2 - 0.02) - 0.03, 0, -0.2, sx * (W / 2 - 0.02) + 0.03, 0.04, 0.2, oak, (0, 0, 0.2, 1))
    return P, None


def bench_soft():
    P = []
    blk, oak, fab = flat((30, 31, 34)), wood("oak"), flat((72, 96, 110))
    for sx in (-1, 1):
        for sz in (-1, 1):
            x, z = sx * 0.5, sz * 0.17
            box(P, x - 0.02, 0, z - 0.02, x + 0.02, 0.25, z + 0.02, blk)
    box(P, -0.56, 0.25, -0.22, 0.56, 0.29, 0.22, oak, (0, 0, 1, 0.3))
    box(P, -0.55, 0.29, -0.21, 0.55, 0.42, 0.21, fab)
    for x in (-0.18, 0.18):
        box(P, x - 0.003, 0.29, -0.212, x + 0.003, 0.422, 0.212, flat((52, 72, 84)))
    return P, None


def sign_dept(kind):
    spec = {"meat": ("МЯСО", (160, 36, 40)), "bakery": ("ВЫПЕЧКА", (112, 72, 40)), "clothes": ("ОДЕЖДА", (36, 44, 60)),
            "milk": ("МОЛОКО", (40, 110, 180)), "veg": ("ОВОЩИ · ФРУКТЫ", (60, 130, 70))}[kind]
    t = text_img("x_dept_%s.jpg" % kind, (384, 112), spec[1], [(spec[0], 0.5, 0.6, (255, 255, 255))],
                 lambda d, s: d.rectangle((5, 5, s[0] - 5, s[1] - 5), outline=(255, 255, 255), width=2))
    P = []
    st = flat((190, 194, 200))
    for sx in (-1, 1):
        box(P, sx * 0.5 - 0.004, -0.36, -0.004, sx * 0.5 + 0.004, 0, 0.004, st)
    box(P, -0.62, -0.72, -0.012, 0.62, -0.36, 0.012, flat(spec[1]))
    face(P, -0.62, -0.72, 0.62, -0.36, 0.013, t)
    face(P, -0.62, -0.72, 0.62, -0.36, -0.013, t, back=True)
    return P, None


# ----------------------------------------------------------------------------- шаг 5.6: уличная еда и киоск
def roll_x(P, y, z, r, x0, x1, tex, n=8, band=(0.2, 0.8)):
    """валик вдоль X с текстурой корочки (багет, булка, сосиска, шаурма)"""
    for q in M.cyl_x_part(0, y, z, r, x0, x1, tex, tex, n=n):
        if len(q["pos"]) == 4:
            q["uv"] = np.array([(0, band[0]), (0, band[1]), (1, band[1]), (1, band[0])], np.float32)
        else:
            q["uv"] = (np.array([0.5, 0.05]) + (q["uv"] - 0.5) * 0.08).astype(np.float32)
        P.append(q)


def steel_table(P, W, D, top=0.88, shelf=0.25):
    st, dk = flat((200, 204, 210)), flat((120, 124, 130))
    for sx in (-1, 1):
        for sz in (-1, 1):
            x, z = sx * (W / 2 - 0.03), sz * (D / 2 - 0.03)
            box(P, x - 0.02, 0, z - 0.02, x + 0.02, top, z + 0.02, st)
    box(P, -W / 2 + 0.02, shelf, -D / 2 + 0.02, W / 2 - 0.02, shelf + 0.02, D / 2 - 0.02, dk)
    box(P, -W / 2, top, -D / 2, W / 2, top + 0.02, D / 2, st)
    return st, dk


def heat_tex():
    im = Image.new("RGB", (32, 64), (60, 20, 8))
    d = ImageDraw.Draw(im)
    for y in range(4, 64, 8):
        d.rectangle((2, y, 29, y + 3), fill=(255, 120, 30))
        d.line((2, y + 1, 29, y + 1), fill=(255, 200, 90))
    im.save(os.path.join(M.OUT, "x_heat.jpg"), quality=92)
    return "x_heat.jpg"


def shawarma_station():
    """стол с вертикальным грилем, доской, гастроёмкостями, прижимным грилем и тёплой полкой.
    Точки для готовки (см. RECIPES в src/shop_cook.cpp): доска (-0.10, 0.92, 0.15), гриль (-0.56, 0.99, 0.0),
    тёплая полка y = 1.32, z = -0.21, x = -0.62 + 0.22 k"""
    P = []
    W, D = 1.5, 0.7
    st, dk = steel_table(P, W, D)
    blk = flat((34, 36, 40))
    band = text_img("x_shawarma_band.jpg", (512, 96), (188, 44, 30), [("ШАУРМА", 0.5, 0.62, (255, 240, 200))])
    box(P, -W / 2 + 0.05, 0.36, D / 2 - 0.035, W / 2 - 0.05, 0.80, D / 2 - 0.02, flat((188, 44, 30)))
    face(P, -W / 2 + 0.25, 0.46, W / 2 - 0.25, 0.70, D / 2 - 0.019, band)
    # вертикальный гриль
    box(P, 0.28, 0.90, -D / 2 + 0.01, 0.72, 1.70, -D / 2 + 0.13, dk)
    face(P, 0.32, 0.98, 0.68, 1.62, -D / 2 + 0.131, heat_tex(), fl=M.F_EMISSIVE)
    box(P, 0.28, 1.70, -D / 2 + 0.01, 0.72, 1.74, D / 2 - 0.30, st)
    cyl(P, 0.5, -0.03, 0.18, 0.90, 0.935, st, n=14)
    cyl(P, 0.5, -0.03, 0.012, 0.93, 1.71, st, n=6)
    meat = crust("x_meat_spit.jpg", (150, 84, 44), (84, 40, 18))
    cyl(P, 0.5, -0.03, 0.135, 0.985, 1.50, meat, n=14, r1=0.10, uv=(0, 0.1, 1, 0.9))
    cyl(P, 0.5, -0.03, 0.10, 1.50, 1.56, meat, n=14, r1=0.05, uv=(0, 0.1, 1, 0.5))
    # доска и гастроёмкости
    box(P, -0.34, 0.90, 0.0, 0.14, 0.92, 0.31, wood("light"), (0, 0, 1, 0.6))
    for k, col in enumerate(((206, 52, 40), (110, 168, 70), (240, 236, 220))):
        x0 = -0.32 + k * 0.17
        box(P, x0, 0.90, -0.30, x0 + 0.15, 0.975, -0.08, st)
        box(P, x0 + 0.012, 0.972, -0.288, x0 + 0.138, 0.98, -0.092, flat(col))
    # прижимной гриль
    box(P, -0.72, 0.90, -0.17, -0.40, 0.975, 0.17, blk)
    box(P, -0.71, 0.975, -0.16, -0.41, 0.985, 0.16, dk)
    P.append(M.box_part(-0.71, 1.07, -0.16, -0.41, 1.115, 0.10, U, blk))
    box(P, -0.59, 1.115, 0.06, -0.53, 1.135, 0.20, st)
    box(P, -0.72, 0.975, -0.19, -0.40, 1.09, -0.16, blk)
    # тёплая полка над столом
    for x in (-0.73, 0.22):
        box(P, x, 0.90, -D / 2 + 0.02, x + 0.02, 1.30, -D / 2 + 0.04, st)
    box(P, -0.74, 1.30, -D / 2 + 0.01, 0.25, 1.318, -0.08, st)
    box(P, -0.70, 1.52, -D / 2 + 0.02, 0.22, 1.54, -0.14, dk)
    for x in (-0.73, 0.22):
        box(P, x, 1.318, -D / 2 + 0.02, x + 0.02, 1.52, -D / 2 + 0.04, st)
    box(P, -0.66, 1.505, -0.30, 0.18, 1.52, -0.18, flat((255, 170, 90)), fl=M.F_EMISSIVE)
    return P, None


def hotdog_grill():
    """стол с роликовым грилем, доской и подогревом булочек.
    Точки: ролики (-0.25, 1.035, -0.02), доска (0.20, 0.917, 0.14), готовое: y = 1.152, z = -0.17, x = 0.10 + 0.12 k"""
    P = []
    W, D = 1.1, 0.62
    st, dk = steel_table(P, W, D)
    blk = flat((34, 36, 40))
    band = text_img("x_hotdog_band.jpg", (512, 96), (236, 176, 36), [("ХОТ-ДОГИ", 0.5, 0.62, (150, 30, 24))])
    box(P, -W / 2 + 0.05, 0.36, D / 2 - 0.035, W / 2 - 0.05, 0.80, D / 2 - 0.02, flat((236, 176, 36)))
    face(P, -W / 2 + 0.18, 0.46, W / 2 - 0.18, 0.70, D / 2 - 0.019, band)
    box(P, -0.50, 0.90, -0.24, 0.0, 0.99, 0.20, blk)
    box(P, -0.50, 0.99, -0.24, -0.47, 1.05, 0.20, st)
    box(P, -0.03, 0.99, -0.24, 0.0, 1.05, 0.20, st)
    for k in range(7):
        tube_x(P, 1.015, -0.20 + k * 0.06, 0.02, -0.47, -0.03, st, n=8)
    box(P, -0.44, 0.93, 0.20, -0.36, 0.96, 0.205, flat((255, 90, 40)), fl=M.F_EMISSIVE)
    box(P, 0.06, 0.90, 0.02, 0.36, 0.915, 0.27, wood("light"), (0, 0, 1, 0.6))
    box(P, 0.04, 0.90, -0.29, 0.52, 1.15, -0.05, st)
    face(P, 0.07, 0.94, 0.49, 1.11, -0.049, heat_tex(), fl=M.F_EMISSIVE)
    for k, col in enumerate(((206, 40, 30), (236, 190, 40))):
        cyl(P, 0.45, 0.08 + k * 0.1, 0.028, 0.90, 1.04, flat(col), n=8)
        cyl(P, 0.45, 0.08 + k * 0.1, 0.01, 1.04, 1.085, flat(col), n=6)
    return P, None


def microwave():
    P = []
    wh, blk, dk = flat((236, 237, 240)), flat((30, 31, 34)), flat((120, 124, 130))
    W, D = 0.6, 0.5
    box(P, -W / 2, 0, -D / 2, W / 2, 0.06, D / 2 - 0.03, dk)
    box(P, -W / 2, 0.06, -D / 2, W / 2, 0.86, D / 2, wh)
    for sx in (-1, 1):
        box(P, sx * 0.02, 0.12, D / 2, sx * 0.27, 0.80, D / 2 + 0.012, flat((222, 224, 228)))
        box(P, sx * 0.05, 0.42, D / 2 + 0.012, sx * 0.065, 0.54, D / 2 + 0.03, dk)
    box(P, -0.27, 0.86, -0.20, 0.27, 1.19, 0.20, blk)
    im = Image.new("RGB", (64, 48), (24, 20, 16))
    d = ImageDraw.Draw(im)
    d.rectangle((4, 4, 59, 43), fill=(120, 84, 40))
    d.ellipse((14, 26, 50, 40), fill=(210, 200, 190))
    for x in range(6, 60, 4):
        d.line((x, 4, x, 43), fill=(60, 44, 24))
    im.save(os.path.join(M.OUT, "x_mw_glass.jpg"), quality=92)
    face(P, -0.25, 0.89, 0.12, 1.16, 0.201, "x_mw_glass.jpg", fl=M.F_EMISSIVE)
    box(P, 0.15, 1.10, 0.20, 0.25, 1.15, 0.203, flat((120, 255, 150)), fl=M.F_EMISSIVE)
    for y in (0.93, 1.0, 1.06):
        box(P, 0.16, y - 0.018, 0.20, 0.24, y + 0.018, 0.21, dk)
    box(P, 0.125, 0.90, 0.20, 0.14, 1.15, 0.225, dk)
    return P, None


def hot_case():
    """тепловая витрина: тумба и стеклянный короб с подогревом"""
    P = []
    red, dk, st = flat((176, 40, 34)), flat((40, 42, 46)), flat((200, 204, 210))
    gl = glass_tex()
    W, D = 0.9, 0.6
    band = text_img("x_hot_band.jpg", (512, 80), (176, 40, 34), [("ГОРЯЧАЯ ВЫПЕЧКА", 0.5, 0.6, (255, 236, 190))])
    box(P, -W / 2, 0, -D / 2, W / 2, 0.08, D / 2 - 0.03, dk)
    box(P, -W / 2, 0.08, -D / 2, W / 2, 0.88, D / 2, red)
    face(P, -W / 2 + 0.04, 0.52, W / 2 - 0.04, 0.70, D / 2 + 0.002, band)
    box(P, -W / 2 - 0.01, 0.88, -D / 2 - 0.01, W / 2 + 0.01, 0.905, D / 2 + 0.01, st)
    G = M.F_ALPHA | M.F_TWOSIDED
    face(P, -W / 2 + 0.02, 0.905, W / 2 - 0.02, 1.33, D / 2 - 0.02, gl, (0, 0, 2, 1), fl=G)
    for sx in (-1, 1):
        x = sx * (W / 2 - 0.02)
        P.append(M.quad_part([(x, 0.905, D / 2 - 0.02), (x, 0.905, -D / 2 + 0.04), (x, 1.33, -D / 2 + 0.04), (x, 1.33, D / 2 - 0.02)], [(0, 1), (1, 1), (1, 0), (0, 0)], gl, G))
        box(P, x - 0.01, 0.905, D / 2 - 0.03, x + 0.01, 1.33, D / 2 - 0.01, st)
        box(P, x - 0.01, 0.905, -D / 2 + 0.03, x + 0.01, 1.33, -D / 2 + 0.05, st)
    box(P, -W / 2 + 0.01, 1.33, -D / 2 + 0.03, W / 2 - 0.01, 1.36, D / 2 - 0.005, red)
    box(P, -W / 2 + 0.03, 1.112, -D / 2 + 0.06, W / 2 - 0.03, 1.12, D / 2 - 0.04, st)
    box(P, -W / 2 + 0.06, 1.315, -0.05, W / 2 - 0.06, 1.328, 0.05, flat((255, 150, 70)), fl=M.F_EMISSIVE)
    return P, [[0.905, -W / 2 + 0.04, -D / 2 + 0.07, W / 2 - 0.04, D / 2 - 0.04, 0.19], [1.12, -W / 2 + 0.04, -D / 2 + 0.07, W / 2 - 0.04, D / 2 - 0.04, 0.18]]


def food_box(key):
    """коробка с ингредиентами или замороженной выпечкой"""
    names = {"meat": ("МЯСО ДЛЯ ШАУРМЫ", "30 порций", (150, 50, 40)), "lavash": ("ЛАВАШ", "30 листов", (196, 150, 70)),
             "veg": ("ОВОЩИ И СОУС", "для шаурмы · 30 порций", (70, 140, 70)), "sausage": ("СОСИСКИ", "для хот-догов · 40 шт.", (180, 60, 60)),
             "bun": ("БУЛОЧКИ", "для хот-догов · 40 шт.", (200, 140, 60)), "sauce": ("КЕТЧУП · ГОРЧИЦА", "40 порций", (200, 40, 30)),
             "pie": ("ПИРОЖКИ", "заморозка · разогреть", (70, 110, 170)), "samsa": ("САМСА", "заморозка · разогреть", (90, 100, 160)),
             "sosiska": ("СОСИСКА В ТЕСТЕ", "заморозка · разогреть", (60, 120, 150))}
    txt, sub, col = names[key]
    P = []
    t = M.label_texture("goods_fb_%s.jpg" % key, col, (255, 255, 255), txt, sub, "dark", top=col)
    M.lbox(P, -0.2, 0, -0.15, 0.2, 0.2, 0.15, t, front=(0.02, 0.02, 0.48, 0.98), side=(0.52, 0.02, 0.98, 0.7), top=(0.52, 0.02, 0.98, 0.7))
    return P, None


def paper_tray(P, w, d):
    box(P, -w / 2, 0, -d / 2, w / 2, 0.008, d / 2, flat((236, 232, 222)))


def hot_food(kind):
    P = []
    if kind == "pie":
        t = crust("x_crust_pie.jpg", (212, 156, 70), (150, 90, 30), slashes=False)
        paper_tray(P, 0.46, 0.24)
        for i in range(3):
            for j in range(2):
                x, z = (i - 1) * 0.15, (j - 0.5) * 0.11
                roll_x(P, 0.038, z, 0.032, x - 0.062, x + 0.062, t)
    elif kind == "samsa":
        t = crust("x_crust_samsa.jpg", (222, 170, 84), (160, 100, 36), slashes=False)
        paper_tray(P, 0.50, 0.26)
        for k, (x, z) in enumerate(((-0.16, -0.06), (0.0, -0.06), (0.16, -0.06), (-0.08, 0.065), (0.08, 0.065))):
            cyl(P, x, z, 0.07, 0.008, 0.05, t, n=3, r1=0.03, uv=(0, 0.2, 1, 0.8))
    else:
        t = crust("x_crust_sos.jpg", (216, 160, 72), (156, 96, 34), slashes=False)
        sa = flat((176, 70, 56))
        paper_tray(P, 0.50, 0.24)
        for i in range(3):
            for j in range(2):
                x, z = (i - 1) * 0.165, (j - 0.5) * 0.11
                roll_x(P, 0.036, z, 0.03, x - 0.055, x + 0.055, t)
                P += M.cyl_x_part(0, 0.036, z, 0.014, x - 0.075, x + 0.075, sa, sa, n=6)
    return P, None


def lavash_tex():
    rs = np.random.RandomState(11)
    a = np.zeros((64, 64, 3), np.float32) + np.array((234, 216, 176), np.float32)
    a += rs.normal(0, 5, (64, 64, 1))
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    for k in range(26):
        x, y, r = rs.randint(2, 62), rs.randint(2, 62), rs.randint(2, 5)
        d.ellipse((x - r, y - r, x + r, y + r), fill=(196, 150, 96))
    im.save(os.path.join(M.OUT, "x_lavash.jpg"), quality=90)
    return "x_lavash.jpg"


def food_prop(kind):
    """то, что лежит на станции во время готовки, и готовые блюда; длинная сторона вдоль X"""
    P = []
    if kind == "lavash" or kind == "open":
        cyl(P, 0, 0, 0.145, 0, 0.006, lavash_tex(), n=14)
        if kind == "open":
            box(P, -0.10, 0.006, -0.045, 0.10, 0.03, 0.005, crust("x_meat_cut.jpg", (150, 84, 44), (90, 44, 20), slashes=False))
            box(P, -0.10, 0.006, 0.008, 0.10, 0.022, 0.03, flat((110, 168, 70)))
            box(P, -0.09, 0.006, 0.032, 0.09, 0.02, 0.05, flat((206, 52, 40)))
    elif kind == "shawarma":
        lv = lavash_tex()
        roll_x(P, 0.034, 0, 0.034, -0.10, 0.10, lv, band=(0.0, 1.0))
        fo = flat((206, 210, 216))
        P += M.cyl_x_part(0, 0.034, 0, 0.037, -0.102, -0.01, fo, fo, n=8)
    elif kind == "sausage":
        sa = flat((176, 70, 56))
        P += M.cyl_x_part(0, 0.016, 0, 0.016, -0.09, 0.09, sa, sa, n=8)
    elif kind == "bun":
        roll_x(P, 0.028, 0, 0.028, -0.08, 0.08, crust("x_crust_hbun.jpg", (220, 166, 80), (160, 100, 40), slashes=False))
    elif kind == "hotdog":
        roll_x(P, 0.028, 0, 0.028, -0.08, 0.08, crust("x_crust_hbun.jpg", (220, 166, 80), (160, 100, 40), slashes=False))
        sa = flat((176, 70, 56))
        P += M.cyl_x_part(0, 0.05, 0, 0.016, -0.095, 0.095, sa, sa, n=8)
        box(P, -0.07, 0.064, -0.004, 0.07, 0.069, 0.004, flat((236, 190, 40)))
    return P, None


def snack(kind):
    P = []
    if kind == "soda":
        cols = ((62, 30, 22), (236, 140, 30), (70, 150, 70))
        for i in range(4):
            for j in range(3):
                x, z = (i - 1.5) * 0.072, (j - 1) * 0.072
                body, cap = flat(cols[j]), flat((210, 40, 36))
                cyl(P, x, z, 0.032, 0, 0.16, body, n=8)
                cyl(P, x, z, 0.032, 0.16, 0.2, body, n=8, r1=0.013, caps=False)
                cyl(P, x, z, 0.015, 0.2, 0.222, cap, n=6)
    elif kind == "chips":
        t = M.label_texture("goods_chips.jpg", (244, 196, 40), (200, 40, 30), "ЧИПСЫ", "с солью", "band", top=(244, 196, 40))
        for i in range(5):
            for j in range(2):
                x, z = (i - 2) * 0.15, (j - 0.5) * 0.075
                M.lbox(P, x - 0.07, 0, z - 0.03, x + 0.07, 0.2, z + 0.03, t, front=(0.02, 0.02, 0.48, 0.98), side=(0.52, 0.02, 0.98, 0.7), top=(0.52, 0.02, 0.98, 0.7))
    else:
        t = M.label_texture("goods_choco.jpg", (96, 52, 30), (240, 200, 60), "БАТОНЧИК", "шоколадный", "dark", top=(96, 52, 30))
        M.lbox(P, -0.16, 0, -0.1, 0.16, 0.05, 0.1, t, front=(0.02, 0.02, 0.48, 0.98), side=(0.52, 0.02, 0.98, 0.7), top=(0.52, 0.02, 0.98, 0.7))
        M.lbox(P, -0.16, 0.05, -0.1, 0.16, 0.14, -0.08, t, front=(0.02, 0.02, 0.48, 0.98), side=(0.52, 0.02, 0.98, 0.7), top=(0.52, 0.02, 0.98, 0.7))
        bar = flat((60, 30, 18))
        for i in range(6):
            for j in range(2):
                x, z = (i - 2.5) * 0.05, -0.03 + j * 0.08
                box(P, x - 0.02, 0.05, z - 0.035, x + 0.02, 0.066, z + 0.035, flat((200, 60, 40)) if (i + j) % 2 else bar)
    return P, None


# ---------------------------------------------------------------- шаг 5.22: кассы
def pos_tex(name, kind):
    """экраны касс: 0 - монитор кассира, 1 - табло покупателя, 2 - экран кассы самообслуживания"""
    if kind == 0:
        def deco(d, size):
            w, h = size
            d.rectangle([0, 0, w, h * 0.16], fill=(28, 98, 170))
            d.rectangle([w * 0.04, h * 0.22, w * 0.60, h * 0.94], fill=(236, 240, 246))
            for i in range(7):
                y = h * (0.27 + i * 0.09)
                d.rectangle([w * 0.07, y, w * (0.30 + 0.05 * ((i * 7) % 4)), y + h * 0.03], fill=(70, 80, 96))
                d.rectangle([w * 0.48, y, w * 0.57, y + h * 0.03], fill=(70, 80, 96))
            for r in range(3):
                for c in range(2):
                    col = [(46, 150, 84), (40, 110, 190), (214, 150, 40), (196, 60, 60), (96, 104, 120), (96, 104, 120)][r * 2 + c]
                    d.rectangle([w * (0.64 + c * 0.17), h * (0.22 + r * 0.25), w * (0.79 + c * 0.17), h * (0.42 + r * 0.25)], fill=col)
        return text_img(name, (256, 192), (20, 28, 40), [("КАССА", 0.08, 0.11, (255, 255, 255))], deco)
    if kind == 1:
        return text_img(name, (256, 96), (8, 12, 14), [("ИТОГО", 0.3, 0.3, (90, 230, 120)), ("СПАСИБО ЗА ПОКУПКУ", 0.72, 0.26, (90, 230, 120))])

    def deco2(d, size):
        w, h = size
        d.rectangle([0, 0, w, h * 0.14], fill=(226, 44, 52))
        d.rounded_rectangle([w * 0.12, h * 0.52, w * 0.88, h * 0.70], radius=10, fill=(46, 160, 90))
        d.rounded_rectangle([w * 0.12, h * 0.76, w * 0.88, h * 0.90], radius=10, fill=(60, 120, 200))
    return text_img(name, (256, 256), (240, 243, 247), [("САМООБСЛУЖИВАНИЕ", 0.07, 0.085, (255, 255, 255)), ("Отсканируйте", 0.26, 0.10, (40, 48, 60)),
                                                        ("товар", 0.38, 0.10, (40, 48, 60)), ("ОПЛАТИТЬ", 0.61, 0.09, (255, 255, 255)), ("Позвать продавца", 0.83, 0.07, (255, 255, 255))], deco2)


def belt_tex():
    name = "x_pos_belt.jpg"
    rnd = np.random.RandomState(5)
    a = np.full((64, 256, 3), 30, np.float32) + rnd.normal(0, 3.0, (64, 256, 1))
    a[:, ::16] += 9
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(M.OUT, name), quality=88)
    return name


def checkout_belt():
    """Кассовый бокс с лентой. Покупатель подходит со стороны +Z, кассир стоит со стороны -Z.
    Лента: x от -1.25 до -0.16, верх 0.875. Упаковка: x от 0.36 до 1.27, верх 0.86."""
    P = []
    body, dark, steel, blk = flat((230, 232, 236)), flat((50, 54, 62)), flat((178, 182, 188)), flat((22, 23, 26))
    red, grn = flat((206, 40, 46)), flat((60, 220, 110))
    band = text_img("x_pos_band.jpg", (512, 64), (206, 36, 44), [("КАССА", 0.5, 0.62, (255, 255, 255))])
    num = text_img("x_pos_num.jpg", (128, 128), (32, 160, 76), [("КАССА", 0.3, 0.26, (255, 255, 255)), ("СВОБОДНА", 0.66, 0.2, (255, 255, 255))])
    W, D = 2.6, 0.9
    box(P, -W / 2 + 0.02, 0, -0.06, W / 2 - 0.02, 0.10, D / 2 - 0.04, dark)
    box(P, -W / 2, 0.10, -0.10, W / 2, 0.84, D / 2, body)                               # корпус со стороны покупателя
    face(P, -W / 2, 0.48, W / 2, 0.64, D / 2 + 0.002, band)
    box(P, -W / 2, 0.84, -0.10, -0.12, 0.87, D / 2, steel)                              # рама ленты
    box(P, -W / 2 + 0.05, 0.87, -0.04, -0.16, 0.875, D / 2 - 0.07, belt_tex(), uv=(0, 0, 4, 1))
    box(P, -0.86, 0.875, -0.03, -0.83, 0.915, D / 2 - 0.08, red)                        # разделитель покупок
    box(P, -0.12, 0.84, -0.10, 0.36, 0.875, D / 2, steel)                               # блок сканера
    box(P, -0.04, 0.875, 0.03, 0.28, 0.878, 0.31, blk)                                  # стекло сканера
    box(P, -0.04, 0.875, -0.10, 0.28, 1.10, -0.05, dark)                                # вертикальный сканер
    face(P, -0.02, 0.90, 0.26, 1.08, -0.049, blk)
    box(P, 0.36, 0.84, -0.10, W / 2, 0.86, D / 2, steel)                                # зона упаковки с бортиками
    box(P, 0.36, 0.86, D / 2 - 0.03, W / 2, 0.94, D / 2, body)
    box(P, W / 2 - 0.03, 0.86, -0.10, W / 2, 0.94, D / 2 - 0.03, body)
    box(P, 0.80, 0.86, -0.10, 0.82, 0.94, D / 2 - 0.03, body)
    box(P, -0.55, 0.10, -D / 2, -0.50, 0.84, -0.10, body)                               # место кассира: боковины, стол, денежный ящик
    box(P, 0.95, 0.10, -D / 2, 1.00, 0.84, -0.10, body)
    box(P, -0.50, 0.70, -D / 2 + 0.02, 0.95, 0.74, -0.10, body)
    box(P, 0.30, 0.54, -D / 2 + 0.04, 0.90, 0.70, -0.12, dark)
    box(P, 0.52, 0.60, -D / 2 + 0.03, 0.68, 0.63, -D / 2 + 0.045, steel)
    box(P, 0.50, 0.74, -D / 2 + 0.08, 0.94, 0.76, -0.22, blk)                           # клавиатура
    box(P, 0.78, 0.84, -0.16, 0.82, 1.12, -0.12, dark)                                  # стойка монитора
    box(P, 0.61, 1.08, -0.20, 0.99, 1.38, -0.17, blk)
    face(P, 0.625, 1.095, 0.975, 1.365, -0.201, pos_tex("x_pos_screen.jpg", 0), back=True, fl=M.F_EMISSIVE)
    box(P, 0.65, 1.40, -0.20, 0.95, 1.51, -0.17, blk)                                   # табло покупателя
    face(P, 0.66, 1.41, 0.94, 1.50, -0.169, pos_tex("x_pos_cust.jpg", 1), fl=M.F_EMISSIVE)
    box(P, 0.305, 0.875, D / 2 - 0.12, 0.335, 1.00, D / 2 - 0.09, dark)                  # платёжный терминал на стойке
    box(P, 0.26, 1.00, D / 2 - 0.17, 0.38, 1.035, D / 2 - 0.03, blk)
    box(P, 0.28, 1.035, D / 2 - 0.15, 0.36, 1.038, D / 2 - 0.10, flat((70, 150, 220)), fl=M.F_EMISSIVE)
    box(P, 1.17, 0.94, -0.085, 1.20, 1.95, -0.055, steel)                               # световое табло над кассой
    box(P, 1.06, 1.95, -0.12, 1.30, 2.19, -0.02, dark)
    face(P, 1.07, 1.96, 1.29, 2.18, -0.019, num, fl=M.F_EMISSIVE)
    face(P, 1.07, 1.96, 1.29, 2.18, -0.121, num, back=True, fl=M.F_EMISSIVE)
    box(P, 1.14, 2.19, -0.10, 1.22, 2.24, -0.04, grn, fl=M.F_EMISSIVE)
    return P, None


def self_checkout():
    """Касса самообслуживания: покупатель стоит со стороны +Z."""
    P = []
    body, dark, steel, blk = flat((236, 238, 242)), flat((48, 52, 60)), flat((180, 184, 190)), flat((22, 23, 26))
    band = text_img("x_pos_band2.jpg", (512, 96), (226, 44, 52), [("КАССА САМООБСЛУЖИВАНИЯ", 0.5, 0.42, (255, 255, 255))])
    box(P, -0.48, 0, -0.26, 0.48, 0.08, 0.26, dark)
    box(P, -0.50, 0.08, -0.30, 0.50, 0.80, 0.30, body)
    face(P, -0.50, 0.42, 0.50, 0.60, 0.302, band)
    box(P, -0.50, 0.80, -0.30, -0.02, 0.82, 0.30, steel)                                # весовая платформа для пакета
    box(P, -0.02, 0.80, -0.30, 0.50, 0.86, 0.30, dark)                                  # дека со сканером
    box(P, 0.06, 0.86, -0.08, 0.42, 0.864, 0.22, blk)
    box(P, -0.02, 0.86, -0.30, 0.50, 1.60, -0.20, body)                                 # колонна с экраном
    box(P, 0.03, 1.06, -0.20, 0.45, 1.52, -0.17, blk)
    face(P, 0.045, 1.075, 0.435, 1.505, -0.169, pos_tex("x_pos_self.jpg", 2), fl=M.F_EMISSIVE)
    box(P, 0.29, 0.90, -0.20, 0.44, 1.03, -0.14, blk)                                   # терминал для карты
    box(P, 0.31, 0.985, -0.14, 0.42, 1.02, -0.137, flat((70, 150, 220)), fl=M.F_EMISSIVE)
    box(P, 0.06, 0.93, -0.20, 0.24, 0.975, -0.185, steel)                               # выдача чека
    box(P, -0.48, 0.82, -0.28, -0.45, 1.26, -0.25, steel)                               # стойка для пакетов
    box(P, -0.48, 1.23, -0.28, -0.06, 1.26, -0.25, steel)
    box(P, -0.44, 0.90, -0.27, -0.08, 1.23, -0.255, flat((244, 244, 240)))
    box(P, 0.225, 1.60, -0.265, 0.255, 1.84, -0.235, steel)                             # сигнальная лампа
    box(P, 0.19, 1.84, -0.30, 0.29, 1.95, -0.20, flat((60, 220, 110)), fl=M.F_EMISSIVE)
    return P, None


def antitheft_gate():
    """Шаг 5.24: антикражные рамки - две стойки у выхода, покупатель проходит между ними (вдоль Z)."""
    P = []
    body, dark, edge = flat((238, 240, 244)), flat((54, 58, 66)), flat((176, 180, 188))
    for sx in (-1, 1):
        x0, x1 = sx * 0.56 - 0.03, sx * 0.56 + 0.03
        box(P, x0 - 0.03, 0, -0.26, x1 + 0.03, 0.05, 0.26, dark)                       # опорная плита
        box(P, x0, 0.05, -0.22, x1, 1.52, -0.17, body)                                # рама антенны
        box(P, x0, 0.05, 0.17, x1, 1.52, 0.22, body)
        box(P, x0, 1.47, -0.22, x1, 1.56, 0.22, body)
        box(P, x0, 0.05, -0.17, x1, 0.20, 0.17, body)
        for k in range(3):                                                             # витки антенны внутри рамы
            y = 0.48 + k * 0.33
            box(P, x0 + 0.018, y, -0.17, x1 - 0.018, y + 0.022, 0.17, edge)
        box(P, x0 + 0.02, 0.20, -0.012, x1 - 0.02, 1.47, 0.012, edge)
        box(P, x0 - 0.004, 1.56, -0.07, x1 + 0.004, 1.62, 0.07, flat((230, 60, 50)), fl=M.F_EMISSIVE)   # сигнальная лампа
    return P, None


# ---------------------------------------------------------------- шаг 5.38: ресторан
def r_chair(P, cx, cz, face, wd, seat):
    """стул: face = +1 смотрит в +Z, -1 в -Z; сиденье на 0,46 м"""
    blk = flat((34, 30, 28))
    for sx in (-1, 1):
        for sz in (-1, 1):
            box(P, cx + sx * 0.18 - 0.018, 0, cz + sz * 0.18 - 0.018, cx + sx * 0.18 + 0.018, 0.44, cz + sz * 0.18 + 0.018, wd, (0, 0, 0.1, 0.5))
    box(P, cx - 0.21, 0.44, cz - 0.21, cx + 0.21, 0.47, cz + 0.21, wd, (0, 0, 0.5, 0.5))
    box(P, cx - 0.195, 0.47, cz - 0.195, cx + 0.195, 0.505, cz + 0.195, seat)
    zb = cz - face * 0.20
    for sx in (-1, 1):
        box(P, cx + sx * 0.18 - 0.018, 0.44, zb - 0.018, cx + sx * 0.18 + 0.018, 0.92, zb + 0.018, wd, (0, 0, 0.1, 0.5))
    box(P, cx - 0.20, 0.66, zb - 0.014, cx + 0.20, 0.92, zb + 0.014, wd, (0, 0, 0.5, 0.3))
    box(P, cx - 0.17, 0.69, zb + face * 0.014, cx + 0.17, 0.89, zb + face * 0.030, seat)
    del blk


def r_setting(P, cx, cz, face):
    """приборы перед гостем: салфетка, вилка, нож, бокал"""
    box(P, cx - 0.17, 0.762, cz - 0.11, cx + 0.17, 0.765, cz + 0.11, flat((150, 44, 50)))
    st = flat((206, 208, 212))
    box(P, cx - 0.15, 0.765, cz - 0.07, cx - 0.135, 0.770, cz + 0.07, st)
    box(P, cx + 0.135, 0.765, cz - 0.07, cx + 0.15, 0.770, cz + 0.07, st)
    cyl(P, cx + 0.11, cz - face * 0.085, 0.028, 0.765, 0.775, flat((226, 232, 238)), n=8)
    cyl(P, cx + 0.11, cz - face * 0.085, 0.006, 0.775, 0.84, flat((226, 232, 238)), n=6, caps=False)
    cyl(P, cx + 0.11, cz - face * 0.085, 0.022, 0.84, 0.92, flat((214, 226, 236)), n=8, r1=0.034)


def resto_table(n):
    """стол со скатертью и стульями: на двоих (0,8 м) или на четверых (1,35 м). Стулья стоят с двух длинных сторон."""
    P = []
    wd, cloth, seat = wood("walnut"), flat((246, 244, 238)), flat((136, 40, 46))
    W = 0.80 if n == 2 else 1.35
    D = 0.80
    box(P, -0.05, 0, -0.05, 0.05, 0.70, 0.05, wd, (0, 0, 0.1, 0.6)) if n == 2 else None
    if n == 4:
        for sx in (-1, 1):
            box(P, sx * 0.45 - 0.04, 0, -0.04, sx * 0.45 + 0.04, 0.70, 0.04, wd, (0, 0, 0.1, 0.6))
            box(P, sx * 0.45 - 0.05, 0, -0.26, sx * 0.45 + 0.05, 0.04, 0.26, wd, (0, 0, 0.1, 0.4))
    else:
        box(P, -0.24, 0, -0.24, 0.24, 0.035, 0.24, wd, (0, 0, 0.3, 0.3))
    box(P, -W / 2, 0.70, -D / 2, W / 2, 0.74, D / 2, wd, (0, 0, 1, 0.6))
    box(P, -W / 2 - 0.012, 0.56, -D / 2 - 0.012, W / 2 + 0.012, 0.762, D / 2 + 0.012, cloth)
    xs = (0.0,) if n == 2 else (-0.34, 0.34)
    for x in xs:
        for f in (-1, 1):
            r_chair(P, x, -f * 0.62, f, wd, seat)        # стул со стороны -Z смотрит в +Z и наоборот
            r_setting(P, x, -f * 0.22, f)
    cyl(P, 0, 0, 0.035, 0.762, 0.84, flat((70, 110, 70)), n=8)                    # вазочка с цветком
    cyl(P, 0, 0, 0.006, 0.84, 0.95, flat((60, 120, 60)), n=5, caps=False)
    cyl(P, 0, 0, 0.03, 0.95, 0.98, flat((230, 80, 90)), n=7)
    return P, None


def resto_booth():
    """кабинка: стол и два мягких дивана со спинками, на четверых"""
    P = []
    wd, lea, lea2 = wood("walnut"), flat((124, 36, 40)), flat((98, 28, 32))
    box(P, -0.04, 0, -0.04, 0.04, 0.70, 0.04, wd, (0, 0, 0.1, 0.6))
    box(P, -0.30, 0, -0.20, 0.30, 0.035, 0.20, wd, (0, 0, 0.3, 0.3))
    box(P, -0.62, 0.70, -0.38, 0.62, 0.745, 0.38, wd, (0, 0, 1, 0.6))
    for f in (-1, 1):
        z0 = -f * 0.52                                      # ближний к столу край дивана
        z1 = -f * 1.02
        box(P, -0.66, 0, min(z0, z1), 0.66, 0.30, max(z0, z1), wd, (0, 0, 1, 0.3))
        box(P, -0.65, 0.30, min(z0, z1 + f * 0.10), 0.65, 0.47, max(z0, z1 + f * 0.10), lea)
        box(P, -0.66, 0.30, min(z1, z1 + f * 0.12), 0.66, 1.18, max(z1, z1 + f * 0.12), lea2)
        box(P, -0.66, 1.18, min(z1 - f * 0.01, z1 + f * 0.13), 0.66, 1.22, max(z1 - f * 0.01, z1 + f * 0.13), wd, (0, 0, 1, 0.2))
        for x in (-0.33, 0.33):
            box(P, x - 0.30, 0.47, min(z0, z1 + f * 0.12), x + 0.30, 0.50, max(z0, z1 + f * 0.12), lea2)
            r_setting(P, x * 0.92, -f * 0.20, f)
    return P, None


def resto_chair():
    P = []
    r_chair(P, 0, 0, 1, wood("walnut"), flat((136, 40, 46)))
    return P, None


def resto_stove():
    """ресторанная плита: духовка, шесть конфорок, сковорода и кастрюля, вытяжной зонт"""
    P = []
    st, dk, blk = flat((198, 202, 208)), flat((112, 116, 122)), flat((26, 26, 28))
    W, D, H = 1.20, 0.80, 0.90
    box(P, -W / 2, 0.12, -D / 2, W / 2, H, D / 2, st)
    for sx in (-1, 1):
        for sz in (-1, 1):
            box(P, sx * (W / 2 - 0.06) - 0.03, 0, sz * (D / 2 - 0.06) - 0.03, sx * (W / 2 - 0.06) + 0.03, 0.12, sz * (D / 2 - 0.06) + 0.03, dk)
    for sx in (-1, 1):                                       # дверцы духовок с окном и ручкой
        x = sx * 0.29
        box(P, x - 0.26, 0.20, D / 2, x + 0.26, 0.66, D / 2 + 0.012, dk)
        box(P, x - 0.18, 0.32, D / 2 + 0.012, x + 0.18, 0.54, D / 2 + 0.016, blk)
        box(P, x - 0.22, 0.60, D / 2 + 0.03, x + 0.22, 0.625, D / 2 + 0.05, st)
    for k in range(6):                                       # ручки
        cyl(P, -0.45 + k * 0.18, D / 2 + 0.02, 0.022, 0.74, 0.80, blk, n=8)
    box(P, -W / 2, H, -D / 2, W / 2, H + 0.012, D / 2, blk)
    for ix in range(3):
        for iz in range(2):
            cx, cz = (ix - 1) * 0.38, (iz - 0.5) * 0.36
            cyl(P, cx, cz, 0.12, H + 0.012, H + 0.03, dk, n=10)
            cyl(P, cx, cz, 0.06, H + 0.03, H + 0.034, flat((70, 110, 230)), n=8, fl=M.F_EMISSIVE)
    cyl(P, -0.38, 0.18, 0.15, H + 0.034, H + 0.075, blk, n=12)                       # сковорода
    box(P, -0.40, H + 0.05, 0.32, -0.36, H + 0.07, 0.56, blk)
    cyl(P, -0.38, 0.18, 0.13, H + 0.075, H + 0.08, flat((176, 96, 44)), n=10)
    cyl(P, 0.38, -0.18, 0.14, H + 0.034, H + 0.24, st, n=12)                         # кастрюля
    cyl(P, 0.38, -0.18, 0.125, H + 0.24, H + 0.245, flat((186, 60, 40)), n=10)
    box(P, -W / 2, H, -D / 2, W / 2, H + 0.42, -D / 2 + 0.03, st)                    # задний борт
    box(P, -W / 2 + 0.05, H + 0.30, -D / 2 + 0.03, W / 2 - 0.05, H + 0.32, -D / 2 + 0.22, st)      # полка для тарелок
    for k in range(3):
        cyl(P, -0.3 + k * 0.3, -D / 2 + 0.13, 0.10, H + 0.32, H + 0.36, flat((244, 244, 240)), n=10)
    # вытяжной зонт на стойках
    for sx in (-1, 1):
        box(P, sx * (W / 2 - 0.02) - 0.02, H + 0.42, -D / 2, sx * (W / 2 - 0.02) + 0.02, 1.95, -D / 2 + 0.04, st)
    hood = [(-W / 2 - 0.04, 1.95, -D / 2), (W / 2 + 0.04, 1.95, -D / 2), (W / 2 + 0.04, 1.95, D / 2 - 0.05), (-W / 2 - 0.04, 1.95, D / 2 - 0.05)]
    top = [(-0.28, 2.32, -D / 2), (0.28, 2.32, -D / 2), (0.28, 2.32, -0.05), (-0.28, 2.32, -0.05)]
    for a in range(4):
        b = (a + 1) % 4
        P.append(M.quad_part([hood[a], hood[b], top[b], top[a]], [(0, 1), (1, 1), (1, 0), (0, 0)], st, M.F_TWOSIDED))
    P.append(M.quad_part(top, [(0, 0), (1, 0), (1, 1), (0, 1)], st, M.F_TWOSIDED))
    box(P, -W / 2 - 0.04, 1.90, -D / 2, W / 2 + 0.04, 1.95, D / 2 - 0.05, dk)
    box(P, -0.20, 2.32, -D / 2 + 0.02, 0.20, 2.60, -0.12, dk)
    box(P, -0.5, 1.895, -0.2, 0.5, 1.90, 0.1, flat((255, 244, 214)), fl=M.F_EMISSIVE)
    return P, None


def resto_pass():
    """раздаточный стол: стальной стол с полкой-подогревом и лампами, стопка тарелок"""
    P = []
    st, dk = steel_table(P, 1.40, 0.60, top=0.90, shelf=0.22)
    for sx in (-1, 1):
        box(P, sx * 0.66 - 0.015, 0.92, -0.26, sx * 0.66 + 0.015, 1.36, -0.23, st)
    box(P, -0.70, 1.36, -0.30, 0.70, 1.39, 0.02, st)
    for x in (-0.4, 0.0, 0.4):
        box(P, x - 0.10, 1.345, -0.22, x + 0.10, 1.36, -0.06, flat((255, 170, 70)), fl=M.F_EMISSIVE)
    for k in range(6):
        cyl(P, -0.50, 0.08, 0.11, 0.92 + k * 0.012, 0.93 + k * 0.012, flat((244, 244, 240)), n=10)
    cyl(P, 0.45, 0.05, 0.05, 0.92, 0.97, flat((186, 190, 196)), n=8)               # звонок
    cyl(P, 0.45, 0.05, 0.012, 0.97, 0.99, dk, n=6)
    box(P, 0.0, 0.92, 0.0, 0.26, 0.925, 0.20, flat((250, 250, 246)))                # чеки заказов
    box(P, -0.70, 1.39, -0.30, 0.70, 1.41, -0.28, dk)
    return P, None


def resto_bar():
    """барная стойка 1,8 м с полкой бутылок позади"""
    P = []
    wd, top, blk = wood("walnut"), flat((36, 34, 36)), flat((24, 24, 26))
    box(P, -0.90, 0, -0.10, 0.90, 1.06, 0.20, wd, (0, 0, 1, 0.8))
    box(P, -0.94, 1.06, -0.16, 0.94, 1.10, 0.30, top)
    box(P, -0.90, 0.10, 0.20, 0.90, 0.14, 0.26, flat((196, 170, 90)))              # подножка
    box(P, -0.90, 0, -0.70, 0.90, 0.90, -0.42, wd, (0, 0, 1, 0.8))                 # задний шкаф
    box(P, -0.90, 0.90, -0.70, 0.90, 0.93, -0.40, top)
    box(P, -0.90, 0.93, -0.70, 0.90, 1.95, -0.66, wd, (0, 0, 1, 0.8))
    cols = [(60, 110, 60), (150, 60, 40), (210, 180, 90), (40, 60, 120), (200, 200, 210), (120, 40, 90)]
    for row, y in enumerate((1.30, 1.62)):
        box(P, -0.88, y, -0.66, 0.88, y + 0.02, -0.46, top)
        for k in range(11):
            x = -0.80 + k * 0.16
            c = flat(cols[(k + row * 2) % 6])
            cyl(P, x, -0.56, 0.035, y + 0.02, y + 0.19, c, n=7)
            cyl(P, x, -0.56, 0.013, y + 0.19, y + 0.27, c, n=5)
    for k in range(9):
        cyl(P, -0.72 + k * 0.18, -0.54, 0.035, 0.93, 1.02, flat((220, 230, 238)), n=7, r1=0.04)
    cyl(P, 0.55, 0.05, 0.05, 1.10, 1.36, flat((196, 170, 90)), n=8)               # пивной кран
    box(P, 0.52, 1.30, 0.05, 0.58, 1.33, 0.20, flat((196, 170, 90)))
    box(P, -0.6, 1.10, -0.02, -0.3, 1.105, 0.18, blk)
    return P, None


def bar_stool():
    P = []
    st, lea = flat((40, 40, 44)), flat((124, 36, 40))
    cyl(P, 0, 0, 0.20, 0, 0.025, st, n=12)
    cyl(P, 0, 0, 0.03, 0.025, 0.72, st, n=8, caps=False)
    cyl(P, 0, 0, 0.15, 0.30, 0.315, flat((190, 194, 200)), n=12)
    cyl(P, 0, 0, 0.18, 0.72, 0.80, lea, n=12)
    return P, None


def resto_plate(kind):
    """тарелка с блюдом (ставится на стол перед гостем): 0 суп, 1 второе, 2 салат, 3 пицца, 4 десерт, 5 чашка"""
    P = []
    wh = flat((246, 246, 242))
    if kind == 5:
        cyl(P, 0, 0, 0.065, 0, 0.008, wh, n=10)
        cyl(P, 0, 0, 0.032, 0.008, 0.07, wh, n=9, r1=0.042)
        cyl(P, 0, 0, 0.036, 0.07, 0.072, flat((70, 40, 24)), n=9)
        box(P, 0.04, 0.025, -0.006, 0.062, 0.055, 0.006, wh)
        return P, None
    if kind == 6:                                            # лимонад: высокий стакан с трубочкой и долькой
        cyl(P, 0, 0, 0.032, 0, 0.13, flat((244, 214, 96)), n=9, r1=0.038)
        cyl(P, 0, 0, 0.039, 0.13, 0.15, flat((226, 236, 240)), n=9)
        cyl(P, 0.012, 0.0, 0.004, 0.05, 0.20, flat((220, 60, 60)), n=5, caps=False)
        box(P, -0.045, 0.135, -0.012, -0.02, 0.165, 0.012, flat((250, 236, 90)))
        return P, None
    if kind == 7:                                            # коктейль: бокал на ножке
        cyl(P, 0, 0, 0.034, 0, 0.006, flat((226, 236, 240)), n=9)
        cyl(P, 0, 0, 0.005, 0.006, 0.09, flat((226, 236, 240)), n=5, caps=False)
        cyl(P, 0, 0, 0.008, 0.09, 0.15, flat((236, 110, 140)), n=9, r1=0.055)
        cyl(P, 0, 0, 0.054, 0.15, 0.152, flat((244, 150, 170)), n=9)
        cyl(P, 0.03, 0.0, 0.011, 0.152, 0.172, flat((120, 170, 60)), n=6)
        return P, None
    r = 0.15 if kind == 3 else 0.115
    cyl(P, 0, 0, r * 0.6, 0, 0.012, wh, n=12, r1=r)
    if kind == 0:
        cyl(P, 0, 0, 0.06, 0.012, 0.05, wh, n=12, r1=0.10)
        cyl(P, 0, 0, 0.092, 0.05, 0.052, flat((170, 36, 40)), n=12)
        cyl(P, 0.02, 0.01, 0.025, 0.052, 0.058, flat((250, 250, 244)), n=7)
    elif kind == 1:
        box(P, -0.07, 0.012, -0.045, 0.02, 0.04, 0.04, flat((110, 60, 36)))
        for k in range(5):
            box(P, 0.03 + (k % 2) * 0.02, 0.012, -0.05 + k * 0.02, 0.085, 0.026 + (k % 2) * 0.008, -0.035 + k * 0.02, flat((226, 186, 90)))
        cyl(P, -0.02, 0.07, 0.022, 0.012, 0.03, flat((80, 150, 60)), n=6)
    elif kind == 2:
        cyl(P, 0, 0, 0.085, 0.012, 0.04, flat((96, 160, 70)), n=9, r1=0.06)
        for k in range(5):
            a = k * 1.3
            box(P, 0.045 * np.cos(a) - 0.012, 0.04, 0.045 * np.sin(a) - 0.012, 0.045 * np.cos(a) + 0.012, 0.052, 0.045 * np.sin(a) + 0.012, flat((226, 60, 50) if k % 2 else (240, 226, 170)))
    elif kind == 3:
        cyl(P, 0, 0, 0.135, 0.012, 0.022, flat((226, 176, 96)), n=14)
        cyl(P, 0, 0, 0.118, 0.022, 0.025, flat((206, 60, 40)), n=14)
        for k in range(7):
            a = k * 0.9
            cyl(P, 0.07 * np.cos(a), 0.07 * np.sin(a), 0.02, 0.025, 0.028, flat((250, 244, 220)), n=6)
        cyl(P, 0, 0, 0.012, 0.025, 0.03, flat((60, 130, 60)), n=5)
    elif kind == 6 or kind == 7:
        pass
    else:
        box(P, -0.045, 0.012, -0.03, 0.045, 0.05, 0.03, flat((244, 226, 170)))
        box(P, -0.045, 0.05, -0.03, 0.045, 0.058, 0.03, flat((190, 40, 60)))
        box(P, -0.045, 0.012, -0.03, 0.045, 0.02, 0.03, flat((176, 120, 70)))
    return P, None


BUILD = {
    "resto_table2": lambda: resto_table(2), "resto_table4": lambda: resto_table(4), "resto_booth": resto_booth, "resto_chair": resto_chair,
    "resto_stove": resto_stove, "resto_pass": resto_pass, "resto_bar": resto_bar, "bar_stool": bar_stool,
    "resto_plate0": lambda: resto_plate(0), "resto_plate1": lambda: resto_plate(1), "resto_plate2": lambda: resto_plate(2),
    "resto_plate3": lambda: resto_plate(3), "resto_plate4": lambda: resto_plate(4), "resto_plate5": lambda: resto_plate(5),
    "resto_plate6": lambda: resto_plate(6), "resto_plate7": lambda: resto_plate(7),
    "antitheft_gate": antitheft_gate,
    "checkout_belt": checkout_belt, "self_checkout": self_checkout,
    "rack_loft": rack_loft, "rack_scandi": rack_scandi, "rack_classic": rack_classic, "rack_cube": rack_cube, "rack_wire": rack_wire,
    "table_promo": table_promo, "bin_dump": bin_dump, "crate_stand": crate_stand,
    "rail_single": lambda: rail("single"), "rail_loft": lambda: rail("loft"),
    "tshirts": lambda: garments("tshirts"), "jackets": lambda: garments("jackets"), "jeans": jeans, "shoes": shoes,
    "mannequin": mannequin, "fitting_room": fitting_room, "mirror_floor": mirror_floor,
    "meat_counter": meat_counter,
    "chicken": lambda: trays("goods_chicken.jpg", (240, 240, 236), (232, 190, 160), "ЦЫПЛЁНОК", "охлаждённый", 3, 2, 0.2, 0.07, 0.15),
    "mince": lambda: trays("goods_mince.jpg", (240, 240, 236), (190, 70, 66), "ФАРШ", "домашний", 4, 2, 0.15, 0.045, 0.13),
    "oven": oven, "bakery_counter": bakery_counter, "bakery_case": bakery_case,
    "dough_baguette": lambda: dough("baguette"), "dough_croissant": lambda: dough("croissant"), "dough_bun": lambda: dough("bun"), "dough_loaf": lambda: dough("loaf"),
    "bread_baguette": lambda: bread("baguette"), "bread_croissant": lambda: bread("croissant"), "bread_bun": lambda: bread("bun"), "bread_loaf": lambda: bread("loaf"),
    "rug": rug, "poster_sale": lambda: poster("sale"), "poster_bread": lambda: poster("bread"), "poster_fashion": lambda: poster("fashion"),
    "board_chalk": board_chalk, "banner_rollup": banner_rollup, "lamp_floor": lamp_floor, "basket_stack": basket_stack,
    "screen_divider": screen_divider, "bench_soft": bench_soft,
    "sign_meat": lambda: sign_dept("meat"), "sign_bakery": lambda: sign_dept("bakery"), "sign_clothes": lambda: sign_dept("clothes"),
    "sign_milk": lambda: sign_dept("milk"), "sign_veg": lambda: sign_dept("veg"),
    # шаг 5.6
    "shawarma_station": shawarma_station, "hotdog_grill": hotdog_grill, "microwave": microwave, "hot_case": hot_case,
    "fb_meat": lambda: food_box("meat"), "fb_lavash": lambda: food_box("lavash"), "fb_veg": lambda: food_box("veg"),
    "fb_sausage": lambda: food_box("sausage"), "fb_bun": lambda: food_box("bun"), "fb_sauce": lambda: food_box("sauce"),
    "fb_pie": lambda: food_box("pie"), "fb_samsa": lambda: food_box("samsa"), "fb_sosiska": lambda: food_box("sosiska"),
    "hot_pie": lambda: hot_food("pie"), "hot_samsa": lambda: hot_food("samsa"), "hot_sosiska": lambda: hot_food("sosiska"),
    "p_lavash": lambda: food_prop("lavash"), "p_open": lambda: food_prop("open"), "p_shawarma": lambda: food_prop("shawarma"),
    "p_sausage": lambda: food_prop("sausage"), "p_bun": lambda: food_prop("bun"), "p_hotdog": lambda: food_prop("hotdog"),
    "soda": lambda: snack("soda"), "chips": lambda: snack("chips"), "choco": lambda: snack("choco"),
}


def build(name, module):
    global M
    M = module
    parts, levels = BUILD[name]()
    for p in parts:
        p["pos"] = p["pos"].astype(np.float32)
    return M.fix_winding(parts), levels
