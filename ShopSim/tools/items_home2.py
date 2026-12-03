# -*- coding: utf-8 -*-
"""ShopSim, шаг 5.43: сантехника, кухня, прихожая и ещё мебель для квартиры - модели, построенные кодом.
Раньше ванна, унитаз, раковина, кухонный гарнитур, холодильник и обувница были частью стен квартиры
(коробки, которые нельзя ни продать, ни переставить). Теперь это предметы каталога.
Вызывается из tools/items_home.py: BUILD2[name]() -> (части, полки или None). Оси: X - ширина, Y - вверх, Z - глубина,
перед предмета смотрит в +Z. Округлые тела (чаши, подушки) строятся «натяжкой» по кольцам с гладкими нормалями."""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import items_extra as X
import items_home as HM

M = None


def ring(cx, cz, rx, rz, n=24, p=2.5):
    """суперэллипс: p = 2 - овал, больше - ближе к прямоугольнику со скруглёнными углами"""
    out = []
    for k in range(n):
        a = 2 * np.pi * k / n
        c, s = np.cos(a), np.sin(a)
        out.append((cx + rx * np.sign(c) * abs(c) ** (2.0 / p), cz + rz * np.sign(s) * abs(s) ** (2.0 / p)))
    return out


def loft(P, rings, tex, inside=False, fl=0):
    """гладкая поверхность по кольцам [(y, [(x, z), ...])]; inside - нормали внутрь (чаша)"""
    n = len(rings[0][1])
    pos = np.array([(x, y, z) for (y, r) in rings for (x, z) in r], np.float64)
    idx = []
    for i in range(len(rings) - 1):
        for k in range(n):
            a, b = i * n + k, i * n + (k + 1) % n
            c, d = a + n, b + n
            idx += [(a, b, d), (a, d, c)]
    idx = np.array(idx, np.int64)
    t = pos[idx]
    fn = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    nrm = np.zeros_like(pos)
    for j in range(3):
        np.add.at(nrm, idx[:, j], fn)
    ln = np.linalg.norm(nrm, axis=1)
    nrm /= np.maximum(ln, 1e-12)[:, None]
    cen = np.array([np.mean([p[0] for p in rings[len(rings) // 2][1]]), 0, np.mean([p[1] for p in rings[len(rings) // 2][1]])])
    rad = pos - cen
    rad[:, 1] = 0
    outward = float((nrm * rad).sum()) > 0
    if outward == inside:
        nrm = -nrm
        idx = idx[:, ::-1].copy()
    uv = np.zeros((len(pos), 2), np.float32) + 0.5
    P.append(dict(pos=pos.astype(np.float32), nrm=nrm.astype(np.float32), uv=uv, idx=idx, tex=tex, flags=fl, name="loft"))


def cap(P, y, pts, tex, up=True, fl=0):
    q = [(x, y, z) for (x, z) in pts]
    # кольца идут против часовой, если смотреть снизу; для нормали вверх порядок обратный
    q = q[::-1] if up else q
    part = M.quad_part(q, [(0.5, 0.5)] * len(q), tex, fl)
    part["nrm"][:] = (0, 1 if up else -1, 0)
    P.append(part)


def band(P, y, outer, inner, tex, up=True):
    """плоское кольцо между двумя контурами (бортик)"""
    n = len(outer)
    for k in range(n):
        a, b = outer[k], outer[(k + 1) % n]
        c, d = inner[k], inner[(k + 1) % n]
        q = [(a[0], y, a[1]), (b[0], y, b[1]), (d[0], y, d[1]), (c[0], y, c[1])]
        part = M.quad_part(q if not up else q[::-1], [(0.5, 0.5)] * 4, tex)
        part["nrm"][:] = (0, 1 if up else -1, 0)
        P.append(part)


def pillow(P, x0, y0, z0, x1, y1, z1, tex, p=5.0, n=20):
    """подушка: коробка со скруглёнными углами и выпуклым верхом"""
    cx, cz, rx, rz = (x0 + x1) / 2, (z0 + z1) / 2, (x1 - x0) / 2, (z1 - z0) / 2
    h = y1 - y0
    rs = [(y0, ring(cx, cz, rx * 0.96, rz * 0.96, n, p)), (y0 + h * 0.2, ring(cx, cz, rx, rz, n, p)), (y0 + h * 0.72, ring(cx, cz, rx, rz, n, p)),
          (y0 + h * 0.93, ring(cx, cz, rx * 0.93, rz * 0.93, n, p)), (y1, ring(cx, cz, rx * 0.72, rz * 0.72, n, p))]
    loft(P, rs, tex)
    cap(P, y1, rs[-1][1], tex, True)


def nquad(P, pts, nrm, tex, uvs=None, fl=0):
    """четырёхугольник с заданной нормалью (обход поправит fix_winding)"""
    part = M.quad_part(pts, uvs or [(0.5, 0.5)] * len(pts), tex, fl)
    part["nrm"][:] = nrm
    P.append(part)


def tile_tex():
    def draw(d, w, h):
        for k in range(0, w, 32):
            d.line((k, 0, k, h), fill=(196, 204, 208), width=2)
        for k in range(0, h, 32):
            d.line((0, k, w, k), fill=(196, 204, 208), width=2)
    return tex_img("h_tile.jpg", 128, 128, (232, 238, 240), draw)


def chrome():
    return X.flat((198, 204, 210))


def tube(P, a, b, r, tex, n=8):
    """трубка между двумя точками (вдоль одной из осей)"""
    (ax, ay, az), (bx, by, bz) = a, b
    if abs(by - ay) >= max(abs(bx - ax), abs(bz - az)):
        X.cyl(P, ax, az, r, min(ay, by), max(ay, by), tex, n=n)
    elif abs(bx - ax) >= abs(bz - az):
        P += M.cyl_x_part(0, ay, az, r, min(ax, bx), max(ax, bx), tex, tex, n=n)
    else:
        X.box(P, ax - r, ay - r, min(az, bz), ax + r, ay + r, max(az, bz), tex)


def tex_img(name, w, h, base, draw):
    im = Image.new("RGB", (w, h), base)
    draw(ImageDraw.Draw(im), w, h)
    return HM.save(im.filter(ImageFilter.GaussianBlur(0.4)), name)


# ---------------------------------------------------------------- сантехника
def bath():
    P = []
    wh, wh2 = X.flat((244, 245, 243)), X.flat((226, 230, 232))
    ch = chrome()
    o = [(0.07, ring(0, 0, 0.62, 0.25, 28, 3.2)), (0.16, ring(0, 0, 0.67, 0.29, 28, 3.4)), (0.40, ring(0, 0, 0.705, 0.32, 28, 3.6)),
         (0.535, ring(0, 0, 0.725, 0.335, 28, 3.8)), (0.56, ring(0, 0, 0.73, 0.34, 28, 4.0))]
    loft(P, o, wh)
    inner_top = ring(0, 0, 0.66, 0.275, 28, 3.6)
    band(P, 0.56, o[-1][1], inner_top, wh, True)
    i = [(0.56, inner_top), (0.50, ring(0, 0, 0.645, 0.262, 28, 3.4)), (0.30, ring(0, 0, 0.615, 0.24, 28, 3.2)),
         (0.17, ring(0, 0, 0.56, 0.205, 28, 3.0)), (0.13, ring(0, 0, 0.47, 0.15, 28, 2.8))]
    loft(P, i, wh2, inside=True)
    cap(P, 0.13, i[-1][1], wh2, True)
    cap(P, 0.07, o[0][1], wh, False)
    X.cyl(P, 0.42, 0.0, 0.028, 0.131, 0.134, X.flat((120, 124, 130)), n=12)           # слив
    X.cyl(P, -0.60, 0.0, 0.022, 0.44, 0.446, ch, n=10)                                 # перелив
    for sx in (-0.5, 0.5):                                                             # ножки
        for sz in (-0.17, 0.17):
            X.cyl(P, sx, sz, 0.035, 0.0, 0.075, ch, n=10, r1=0.022)
    # смеситель на стене и душевая стойка
    zb = -0.34
    X.box(P, 0.32, 0.72, zb, 0.52, 0.78, zb + 0.07, ch)
    for sx in (0.34, 0.50):
        X.cyl(P, sx, zb + 0.035, 0.022, 0.78, 0.82, ch, n=10)
    X.box(P, 0.405, 0.735, zb + 0.07, 0.435, 0.765, zb + 0.22, ch)                     # излив
    X.box(P, 0.405, 0.70, zb + 0.19, 0.435, 0.74, zb + 0.22, ch)
    X.cyl(P, 0.42, zb + 0.03, 0.011, 0.78, 1.98, ch, n=8)                              # стойка
    X.box(P, 0.41, 1.96, zb + 0.02, 0.43, 1.98, zb + 0.26, ch)
    X.cyl(P, 0.42, zb + 0.25, 0.085, 1.925, 1.945, ch, n=16, r1=0.03)                  # лейка
    X.cyl(P, 0.42, zb + 0.25, 0.085, 1.92, 1.925, X.flat((120, 124, 130)), n=16)
    return P, None


def toilet():
    P = []
    wh, wh2, ch = X.flat((244, 245, 243)), X.flat((230, 232, 232)), chrome()
    zc = 0.08
    body = [(0.0, ring(0, zc - 0.05, 0.125, 0.20, 22, 2.6)), (0.05, ring(0, zc - 0.05, 0.13, 0.205, 22, 2.6)), (0.22, ring(0, zc - 0.03, 0.12, 0.205, 22, 2.4)),
            (0.33, ring(0, zc, 0.165, 0.235, 22, 2.3)), (0.385, ring(0, zc, 0.185, 0.25, 22, 2.3)), (0.40, ring(0, zc, 0.185, 0.25, 22, 2.3))]
    loft(P, body, wh)
    seat = [(0.40, ring(0, zc, 0.19, 0.255, 22, 2.3)), (0.418, ring(0, zc, 0.192, 0.257, 22, 2.3))]
    loft(P, seat, wh2)
    lid = [(0.418, ring(0, zc, 0.188, 0.253, 22, 2.3)), (0.44, ring(0, zc, 0.184, 0.249, 22, 2.3)), (0.448, ring(0, zc, 0.16, 0.225, 22, 2.3))]
    loft(P, lid, wh)
    cap(P, 0.448, lid[-1][1], wh, True)
    # бачок
    tk = [(0.36, ring(0, -0.225, 0.185, 0.085, 20, 5.0)), (0.40, ring(0, -0.225, 0.195, 0.09, 20, 5.0)), (0.76, ring(0, -0.225, 0.20, 0.092, 20, 5.0))]
    loft(P, tk, wh)
    cap(P, 0.36, tk[0][1], wh, False)
    ld = [(0.76, ring(0, -0.225, 0.208, 0.098, 20, 5.0)), (0.785, ring(0, -0.225, 0.208, 0.098, 20, 5.0)), (0.795, ring(0, -0.225, 0.19, 0.082, 20, 5.0))]
    loft(P, ld, wh2)
    cap(P, 0.795, ld[-1][1], wh2, True)
    cap(P, 0.76, ld[0][1], wh2, False)
    X.cyl(P, 0, -0.225, 0.028, 0.795, 0.803, ch, n=12)                                 # кнопка
    X.box(P, -0.06, 0.30, -0.16, 0.06, 0.40, -0.10, wh)                                # перемычка к бачку
    return P, None


def faucet(P, x, y, z, ch, reach=0.12, h=0.16):
    X.cyl(P, x, z, 0.02, y, y + 0.03, ch, n=10)
    X.cyl(P, x, z, 0.011, y + 0.03, y + h, ch, n=8)
    X.box(P, x - 0.011, y + h - 0.02, z, x + 0.011, y + h, z + reach, ch)
    X.box(P, x - 0.011, y + h - 0.045, z + reach - 0.022, x + 0.011, y + h - 0.02, z + reach, ch)
    X.box(P, x + 0.02, y + 0.03, z - 0.006, x + 0.07, y + 0.042, z + 0.006, ch)       # рычаг


def sink_pedestal():
    P = []
    wh, wh2, ch = X.flat((244, 245, 243)), X.flat((228, 231, 232)), chrome()
    ped = [(0.0, ring(0, -0.07, 0.095, 0.085, 16, 2.4)), (0.06, ring(0, -0.07, 0.08, 0.07, 16, 2.4)), (0.70, ring(0, -0.07, 0.065, 0.06, 16, 2.4))]
    loft(P, ped, wh)
    o = [(0.68, ring(0, -0.03, 0.13, 0.10, 24, 2.6)), (0.78, ring(0, 0.0, 0.235, 0.165, 24, 2.8)), (0.845, ring(0, 0.0, 0.25, 0.185, 24, 3.0)), (0.86, ring(0, 0.0, 0.25, 0.185, 24, 3.0))]
    loft(P, o, wh)
    it = ring(0, 0.02, 0.20, 0.13, 24, 2.6)
    band(P, 0.86, o[-1][1], it, wh, True)
    i = [(0.86, it), (0.82, ring(0, 0.02, 0.185, 0.118, 24, 2.5)), (0.755, ring(0, 0.02, 0.10, 0.065, 24, 2.3))]
    loft(P, i, wh2, inside=True)
    cap(P, 0.755, i[-1][1], wh2, True)
    X.cyl(P, 0, 0.02, 0.018, 0.756, 0.758, X.flat((120, 124, 130)), n=10)
    faucet(P, 0, 0.86, -0.15, ch, reach=0.11, h=0.13)
    return P, None


def bath_mirror():
    P = []
    wh, ch = X.flat((240, 241, 240)), chrome()
    X.box(P, -0.26, 0.10, 0.0, 0.26, 0.82, 0.022, wh)
    X.face(P, -0.24, 0.12, 0.24, 0.80, 0.0235, X.mirror_tex())
    X.box(P, -0.27, 0.0, 0.0, 0.27, 0.014, 0.11, X.flat((214, 226, 230)))              # стеклянная полочка
    for sx in (-0.2, 0.2):
        X.box(P, sx - 0.008, 0.0, 0.0, sx + 0.008, 0.05, 0.02, ch)
    X.box(P, -0.20, 0.86, 0.0, 0.20, 0.90, 0.05, ch)                                   # светильник
    X.box(P, -0.19, 0.852, 0.008, 0.19, 0.86, 0.046, X.flat((255, 244, 214)), fl=M.F_EMISSIVE)
    X.cyl(P, -0.16, 0.06, 0.022, 0.014, 0.11, X.flat((90, 150, 190)), n=10)            # стакан и флакон
    X.cyl(P, 0.14, 0.05, 0.02, 0.014, 0.13, X.flat((226, 170, 190)), n=10, r1=0.012)
    return P, None


def towel_rail():
    P = []
    ch = chrome()
    for sx in (-0.22, 0.22):
        X.cyl(P, sx, 0.055, 0.013, 0.0, 0.72, ch, n=8)
    for k in range(6):
        y = 0.04 + k * 0.128
        P += M.cyl_x_part(0, y, 0.055, 0.011, -0.22, 0.22, ch, ch, n=8)
    for sx in (-0.22, 0.22):
        for y in (0.08, 0.64):
            X.box(P, sx - 0.012, y - 0.012, 0.0, sx + 0.012, y + 0.012, 0.055, ch)
    tw = HM.fabric_tex("h_towel.jpg", (86, 150, 190), "stripes")
    X.box(P, -0.17, 0.30, 0.036, 0.13, 0.70, 0.044, tw, (0, 0, 1, 1))
    X.box(P, -0.17, 0.42, 0.066, 0.13, 0.70, 0.074, tw, (0, 0, 1, 0.7))
    X.box(P, -0.17, 0.692, 0.036, 0.13, 0.70, 0.074, tw, (0, 0, 1, 0.05))
    return P, None


def shower_cabin():
    P = []
    wh, ch = X.flat((244, 245, 243)), chrome()
    gl = X.glass_tex()
    G = M.F_ALPHA | M.F_TWOSIDED | M.F_GLASS
    W = 0.9
    h = W / 2
    tray = [(0.0, ring(0, 0, h, h, 24, 8.0)), (0.11, ring(0, 0, h, h, 24, 8.0)), (0.13, ring(0, 0, h - 0.012, h - 0.012, 24, 8.0))]
    loft(P, tray, wh)
    it = ring(0, 0, h - 0.07, h - 0.07, 24, 7.0)
    band(P, 0.13, tray[-1][1], it, wh, True)
    i = [(0.13, it), (0.07, ring(0, 0, h - 0.10, h - 0.10, 24, 6.0))]
    loft(P, i, X.flat((230, 232, 232)), inside=True)
    cap(P, 0.07, i[-1][1], X.flat((230, 232, 232)), True)
    X.cyl(P, 0, 0, 0.035, 0.071, 0.074, ch, n=12)
    # стенки к стене - плитка, две наружные - стекло в хромированной раме
    tl = tile_tex()
    X.box(P, -h, 0.13, -h, h, 2.0, -h + 0.015, tl, (0, 0, 1, 2))
    X.box(P, -h, 0.13, -h, -h + 0.015, 2.0, h, tl, (0, 0, 1, 2))
    for (x0, z0, x1, z1) in ((-h, h - 0.012, h, h - 0.004), (h - 0.012, -h, h - 0.004, h)):
        X.box(P, x0, 0.14, z0, x1, 1.98, z1, gl, (0, 0, 1, 1), G)
    for (px, pz) in ((h - 0.012, h - 0.012), (-h + 0.012, h - 0.012), (h - 0.012, -h + 0.012), (0.0, h - 0.008)):
        X.box(P, px - 0.012, 0.13, pz - 0.012, px + 0.012, 2.0, pz + 0.012, ch)
    X.box(P, -h, 1.98, h - 0.024, h, 2.0, h, ch)
    X.box(P, h - 0.024, 1.98, -h, h, 2.0, h, ch)
    X.box(P, 0.05, 0.95, h, 0.07, 1.25, h + 0.03, ch)                                  # ручка двери
    X.cyl(P, -h + 0.06, -h + 0.06, 0.011, 0.9, 1.95, ch, n=8)                          # стойка душа
    X.box(P, -h + 0.05, 1.93, -h + 0.05, -h + 0.07, 1.95, -h + 0.30, ch)
    X.cyl(P, -h + 0.06, -h + 0.30, 0.10, 1.90, 1.92, ch, n=16, r1=0.04)
    X.box(P, -h + 0.02, 0.95, -h + 0.02, -h + 0.16, 1.03, -h + 0.07, ch)
    return P, None


def door_tex(name, base, kind):
    """фасад: рамка с филёнкой; kind 0 дверца, 1 три ящика, 2 гладкий глянец"""
    def draw(d, w, h):
        dk = tuple(int(v * 0.86) for v in base)
        lt = tuple(min(255, int(v * 1.05)) for v in base)
        d.rectangle((0, 0, w - 1, h - 1), outline=dk, width=2)
        if kind == 0:
            d.rectangle((14, 14, w - 15, h - 15), outline=dk, width=3)
            d.rectangle((17, 17, w - 18, h - 18), outline=lt, width=2)
        elif kind == 1:
            for k in range(3):
                y0, y1 = int(h * k / 3) + 2, int(h * (k + 1) / 3) - 2
                d.rectangle((2, y0, w - 3, y1), outline=dk, width=2)
                d.rectangle((12, y0 + 10, w - 13, y1 - 10), outline=lt, width=2)
    return tex_img(name, 128, 256, base, draw)


def worktop_tex():
    rng = np.random.default_rng(8)
    a = np.zeros((128, 128, 3), np.float32) + np.array((86, 82, 78), np.float32)
    a += rng.normal(0, 9, (128, 128, 1))
    for _ in range(260):
        x, y = rng.integers(0, 128, 2)
        a[y, x] = (200, 196, 188)
    return HM.save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.6)), "h_worktop.jpg")


KBASE = (232, 228, 216)


def k_body(P, w=0.6, door=0, top=True):
    """нижний кухонный шкаф: цоколь, корпус, фасад с ручкой, столешница"""
    hw = w / 2
    body = X.flat((226, 222, 210))
    X.box(P, -hw + 0.02, 0.0, -0.28, hw - 0.02, 0.10, 0.24, X.flat((58, 56, 54)))
    X.box(P, -hw, 0.10, -0.30, hw, 0.85, 0.28, body)
    dt = door_tex("h_kdoor%d.jpg" % door, KBASE, door)
    X.box(P, -hw + 0.004, 0.105, 0.28, hw - 0.004, 0.845, 0.298, dt, (0, 0, 1, 1))
    ch = chrome()
    if door == 1:
        for k in range(3):
            y = 0.105 + 0.74 * (k + 0.72) / 3
            P += M.cyl_x_part(0, y, 0.312, 0.007, -0.09, 0.09, ch, ch, n=8)
            for sx in (-0.08, 0.08):
                X.box(P, sx - 0.006, y - 0.006, 0.298, sx + 0.006, y + 0.006, 0.312, ch)
    else:
        P += M.cyl_x_part(0, 0.77, 0.312, 0.007, -0.09, 0.09, ch, ch, n=8)
        for sx in (-0.08, 0.08):
            X.box(P, sx - 0.006, 0.764, 0.298, sx + 0.006, 0.776, 0.312, ch)
    if top:
        X.box(P, -hw, 0.85, -0.30, hw, 0.89, 0.31, worktop_tex(), (0, 0, 1, 1))


def kitchen_base():
    P = []
    k_body(P, 0.6, 0)
    return P, [[0.89, -0.3, -0.3, 0.3, 0.31, 0.5]]


def kitchen_drawers():
    P = []
    k_body(P, 0.6, 1)
    return P, [[0.89, -0.3, -0.3, 0.3, 0.31, 0.5]]


def kitchen_sink():
    P = []
    k_body(P, 0.6, 0, top=False)
    wt, st, st2, ch = worktop_tex(), X.flat((196, 200, 204)), X.flat((150, 154, 160)), chrome()
    x0, x1, z0, z1 = -0.21, 0.21, -0.17, 0.19                                         # чаша мойки
    X.box(P, -0.30, 0.85, -0.30, 0.30, 0.89, z0, wt)                                   # столешница вокруг чаши
    X.box(P, -0.30, 0.85, z1, 0.30, 0.89, 0.31, wt)
    X.box(P, -0.30, 0.85, z0, x0, 0.89, z1, wt)
    X.box(P, x1, 0.85, z0, 0.30, 0.89, z1, wt)
    yb = 0.72
    for q, nn in (([(x0, 0.892, z0), (x0, yb, z0), (x1, yb, z0), (x1, 0.892, z0)], (0, 0, 1)), ([(x1, 0.892, z1), (x1, yb, z1), (x0, yb, z1), (x0, 0.892, z1)], (0, 0, -1)),
                  ([(x0, 0.892, z1), (x0, yb, z1), (x0, yb, z0), (x0, 0.892, z0)], (1, 0, 0)), ([(x1, 0.892, z0), (x1, yb, z0), (x1, yb, z1), (x1, 0.892, z1)], (-1, 0, 0))):
        nquad(P, q, nn, st2)
    nquad(P, [(x0, yb, z0), (x0, yb, z1), (x1, yb, z1), (x1, yb, z0)], (0, 1, 0), st)
    for (a, b, c, d) in ((x0 - 0.012, z0 - 0.012, x1 + 0.012, z0), (x0 - 0.012, z1, x1 + 0.012, z1 + 0.012), (x0 - 0.012, z0, x0, z1), (x1, z0, x1 + 0.012, z1)):
        X.box(P, a, 0.889, b, c, 0.894, d, st)                                         # бортик
    X.cyl(P, 0, 0.0, 0.025, yb, yb + 0.003, st2, n=12)
    faucet(P, 0, 0.89, -0.25, ch, reach=0.20, h=0.28)
    return P, None


def stove():
    P = []
    wh = X.flat((240, 240, 238))

    def front(d, w, h):
        d.rectangle((0, 0, w, 44), fill=(226, 228, 230))
        for k in range(5):
            cx = 26 + k * 51
            d.ellipse((cx - 13, 9, cx + 13, 35), fill=(60, 62, 66), outline=(150, 154, 158), width=2)
            d.line((cx, 12, cx, 22), fill=(236, 236, 236), width=2)
        d.rectangle((16, 58, w - 16, 196), fill=(28, 30, 34), outline=(120, 124, 130), width=3)
        d.rectangle((28, 72, w - 28, 182), fill=(44, 46, 52))
        d.line((36, 150, w - 36, 150), fill=(90, 92, 98), width=2)
        d.line((36, 118, w - 36, 118), fill=(90, 92, 98), width=2)
        d.rectangle((0, 210, w, h), fill=(232, 232, 230), outline=(190, 192, 194))
    ft = tex_img("h_stove_front.jpg", 256, 256, (240, 240, 238), front)

    def hob(d, w, h):
        d.rectangle((0, 0, w, h), fill=(24, 25, 28))
        for (cx, cy, r) in ((70, 74, 46), (186, 74, 34), (70, 186, 34), (186, 186, 46)):
            d.ellipse((cx - r, cy - r, cx + r, cy + r), outline=(110, 112, 118), width=3)
            d.ellipse((cx - r * 0.55, cy - r * 0.55, cx + r * 0.55, cy + r * 0.55), outline=(70, 72, 78), width=2)
    ht = tex_img("h_stove_hob.jpg", 256, 256, (24, 25, 28), hob)
    X.box(P, -0.30, 0.0, -0.30, 0.30, 0.86, 0.29, wh)
    X.face(P, -0.30, 0.0, 0.30, 0.86, 0.291, ft)
    nquad(P, [(-0.29, 0.862, 0.28), (0.29, 0.862, 0.28), (0.29, 0.862, -0.25), (-0.29, 0.862, -0.25)], (0, 1, 0), ht, [(0, 1), (1, 1), (1, 0), (0, 0)])
    X.box(P, -0.30, 0.86, -0.30, 0.30, 0.93, -0.26, wh)                                # задний бортик
    ch = chrome()
    P += M.cyl_x_part(0, 0.665, 0.318, 0.009, -0.21, 0.21, ch, ch, n=8)               # ручка духовки
    for sx in (-0.2, 0.2):
        X.box(P, sx - 0.007, 0.658, 0.29, sx + 0.007, 0.672, 0.318, ch)
    for (cx, cz, r) in ((-0.135, -0.11, 0.085), (0.135, 0.13, 0.085), (0.135, -0.11, 0.065), (-0.135, 0.13, 0.065)):     # решётки конфорок
        X.cyl(P, cx, cz, r, 0.863, 0.872, X.flat((40, 41, 45)), n=14, r1=r * 0.9)
    return P, [[0.875, -0.28, -0.25, 0.28, 0.28, 0.5]]


def kitchen_wall():
    P = []
    X.box(P, -0.30, 0.0, 0.0, 0.30, 0.70, 0.30, X.flat((226, 222, 210)))
    dt = door_tex("h_kdoor0.jpg", KBASE, 0)
    for k in range(2):
        xa = -0.30 + k * 0.30
        X.box(P, xa + 0.003, 0.004, 0.30, xa + 0.297, 0.696, 0.318, dt, (0, 0, 1, 1))
        hx = xa + (0.26 if k == 0 else 0.04)
        X.box(P, hx - 0.006, 0.05, 0.318, hx + 0.006, 0.17, 0.332, chrome())
    return P, None


def hood():
    P = []
    st, st2 = X.flat((202, 205, 208)), X.flat((170, 174, 178))
    X.box(P, -0.30, 0.0, 0.0, 0.30, 0.05, 0.48, st)
    X.box(P, -0.26, -0.004, 0.06, 0.26, 0.0, 0.44, X.flat((70, 72, 76)))               # фильтр
    a = [(-0.30, 0.05, 0.0), (0.30, 0.05, 0.0), (0.30, 0.05, 0.48), (-0.30, 0.05, 0.48)]
    b = [(-0.12, 0.26, 0.0), (0.12, 0.26, 0.0), (0.12, 0.26, 0.24), (-0.12, 0.26, 0.24)]
    for k, nn in ((1, (0.9, 0.44, 0)), (2, (0, 0.75, 0.66)), (3, (-0.9, 0.44, 0))):         # скаты зонта (задний у стены не нужен)
        k2 = (k + 1) % 4
        nquad(P, [a[k], a[k2], b[k2], b[k]], nn, st2)
    X.box(P, -0.12, 0.26, 0.0, 0.12, 0.72, 0.24, st)                                   # короб
    X.box(P, -0.10, 0.012, 0.481, 0.10, 0.038, 0.484, X.flat((40, 42, 46)))
    return P, None


def fridge_home():
    P = []
    wh, gr, ch = X.flat((238, 240, 241)), X.flat((196, 200, 204)), chrome()
    X.box(P, -0.30, 0.03, -0.32, 0.30, 1.85, 0.26, wh)
    X.box(P, -0.28, 0.0, -0.30, 0.28, 0.03, 0.22, X.flat((50, 52, 56)))
    for (y0, y1) in ((0.05, 0.66), (0.675, 1.84)):                                     # две двери
        d = [(y0, ring(0, 0.285, 0.298, 0.032, 16, 9.0)), (y1, ring(0, 0.285, 0.298, 0.032, 16, 9.0))]
        loft(P, d, wh)
        cap(P, y1, d[1][1], wh, True)
        cap(P, y0, d[0][1], wh, False)
    X.box(P, -0.262, 0.30, 0.317, -0.238, 0.62, 0.345, ch)                             # ручки
    X.box(P, -0.262, 0.72, 0.317, -0.238, 1.25, 0.345, ch)
    X.box(P, 0.08, 1.62, 0.3172, 0.22, 1.69, 0.3185, X.flat((24, 30, 34)))             # табло
    X.box(P, 0.10, 1.64, 0.3185, 0.15, 1.67, 0.3192, X.flat((120, 230, 170)), fl=M.F_EMISSIVE)
    X.box(P, -0.30, 1.85, -0.32, 0.30, 1.853, 0.26, gr)
    return P, [[1.853, -0.3, -0.32, 0.3, 0.26, 0.5]]


def bath_cabinet():
    P = []
    wh = X.flat((240, 241, 240))
    X.box(P, -0.175, 0.08, -0.15, 0.175, 1.80, 0.13, wh)
    for sx in (-0.15, 0.15):
        for sz in (-0.12, 0.10):
            X.cyl(P, sx, sz, 0.015, 0.0, 0.08, chrome(), n=8)
    dt = door_tex("h_bdoor.jpg", (236, 238, 238), 0)
    X.box(P, -0.172, 0.085, 0.13, 0.172, 0.98, 0.146, dt, (0, 0, 1, 1))
    X.box(P, -0.172, 0.99, 0.13, 0.172, 1.795, 0.146, dt, (0, 0, 1, 1))
    for y in (0.86, 1.10):
        X.box(P, 0.12, y, 0.146, 0.135, y + 0.1, 0.16, chrome())
    return P, [[1.80, -0.175, -0.15, 0.175, 0.13, 0.5]]


# ---------------------------------------------------------------- прихожая
def shoe(P, x, y, z, col, L=0.25, flip=False):
    s = -1 if flip else 1
    tx = X.flat(col)
    r = [(y, ring(x, z, 0.045, L / 2, 14, 2.6)), (y + 0.035, ring(x, z, 0.047, L / 2, 14, 2.6)), (y + 0.06, ring(x, z + s * 0.01, 0.04, L / 2 - 0.02, 14, 2.4))]
    loft(P, r, tx)
    cap(P, y + 0.06, r[-1][1], tx, True)
    up = [(y + 0.05, ring(x, z - s * 0.055, 0.04, 0.06, 12, 2.4)), (y + 0.115, ring(x, z - s * 0.06, 0.036, 0.05, 12, 2.4))]
    loft(P, up, tx)
    cap(P, y + 0.115, up[-1][1], X.flat(tuple(int(v * 0.5) for v in col)), True)


def shoe_rack():
    P = []
    wd = X.wood("oak")
    W, H, D = 0.9, 0.52, 0.30
    for sx in (-W / 2, W / 2 - 0.022):
        X.box(P, sx, 0.0, -D / 2, sx + 0.022, H, D / 2, wd, (0, 0, 0.2, 1))
    X.box(P, -W / 2, H - 0.025, -D / 2, W / 2, H, D / 2, wd, (0, 0, 1, 0.3))
    for y in (0.06, 0.28):
        for k in range(5):                                                             # рейки полок
            z = -D / 2 + 0.03 + k * 0.058
            X.box(P, -W / 2 + 0.02, y, z, W / 2 - 0.02, y + 0.016, z + 0.036, wd, (0, 0, 1, 0.1))
    cols = [(40, 40, 44), (120, 82, 52), (196, 60, 54), (226, 226, 222), (56, 76, 116)]
    k = 0
    for y in (0.076, 0.296):
        for px in (-0.30, 0.0, 0.30):
            if y > 0.2 and px == 0.0:
                continue
            for dx in (-0.055, 0.055):
                shoe(P, px + dx, y, 0.0, cols[k % len(cols)])
            k += 1
    return P, [[H, -W / 2, -D / 2, W / 2, D / 2, 0.6]]


def coat(P, x, y, z, col, h=0.78):
    tx = HM.fabric_tex("h_coat_%02x%02x%02x.jpg" % col, col, "none")
    r = [(y, ring(x, z, 0.19, 0.055, 16, 3.0)), (y + h * 0.75, ring(x, z, 0.205, 0.06, 16, 3.0)), (y + h * 0.92, ring(x, z, 0.19, 0.05, 16, 2.6)),
         (y + h, ring(x, z, 0.06, 0.035, 16, 2.2))]
    loft(P, r, tx)
    cap(P, y, r[0][1], tx, False)
    cap(P, y + h, r[-1][1], tx, True)
    for s in (-1, 1):                                                                  # рукава
        sl = [(y + h * 0.22, ring(x + s * 0.215, z, 0.04, 0.045, 10, 2.4)), (y + h * 0.9, ring(x + s * 0.20, z, 0.05, 0.05, 10, 2.4))]
        loft(P, sl, tx)
        cap(P, y + h * 0.22, sl[0][1], tx, False)


def coat_rack():
    P = []
    wd, ch = X.wood("dark"), chrome()
    X.box(P, -0.45, 0.80, 0.0, 0.45, 0.94, 0.022, wd, (0, 0, 1, 0.2))
    for k in range(5):
        hx = -0.36 + k * 0.18
        X.box(P, hx - 0.008, 0.84, 0.022, hx + 0.008, 0.856, 0.075, ch)
        X.cyl(P, hx, 0.075, 0.014, 0.84, 0.885, ch, n=8)
    X.box(P, -0.45, 1.06, 0.0, 0.45, 1.082, 0.24, wd, (0, 0, 1, 0.3))                  # полка для шапок
    for sx in (-0.40, 0.40):
        X.box(P, sx - 0.011, 0.94, 0.0, sx + 0.011, 1.06, 0.20, wd, (0, 0, 0.1, 0.3))
    coat(P, -0.20, 0.0, 0.085, (70, 76, 90), 0.86)
    coat(P, 0.24, 0.16, 0.085, (126, 88, 62), 0.70)
    hat = X.flat((60, 56, 60))
    X.cyl(P, 0.18, 0.12, 0.11, 1.082, 1.10, hat, n=16)                                 # шляпа
    X.cyl(P, 0.18, 0.12, 0.075, 1.10, 1.17, hat, n=16, r1=0.068)
    sc = HM.fabric_tex("h_scarf.jpg", (170, 60, 56), "stripes")
    X.box(P, -0.33, 1.082, 0.04, -0.12, 1.13, 0.19, sc, (0, 0, 1, 0.3))                # сложенный шарф
    return P, None


def hall_mirror():
    P = []
    wd = X.wood("dark")
    W, H = 0.56, 1.45
    X.box(P, -W / 2, 0.0, 0.0, W / 2, H, 0.03, wd, (0, 0, 0.3, 1))
    X.face(P, -W / 2 + 0.045, 0.045, W / 2 - 0.045, H - 0.045, 0.0312, X.mirror_tex())
    return P, None


# ---------------------------------------------------------------- ещё мебель
def bookcase():
    P = []
    wd = X.wood("oak")
    W, H, D = 0.9, 2.0, 0.30
    X.box(P, -W / 2, 0.0, -D / 2, -W / 2 + 0.022, H, D / 2, wd, (0, 0, 0.2, 1))
    X.box(P, W / 2 - 0.022, 0.0, -D / 2, W / 2, H, D / 2, wd, (0, 0, 0.2, 1))
    X.box(P, -W / 2, 0.0, -D / 2, W / 2, H, -D / 2 + 0.012, wd, (0.3, 0, 1, 1))
    ys = [0.06, 0.44, 0.82, 1.20, 1.58]
    for y in ys + [H - 0.022]:
        X.box(P, -W / 2, y, -D / 2, W / 2, y + 0.022, D / 2, wd, (0, 0, 1, 0.15))
    X.box(P, -W / 2 + 0.02, 0.0, -D / 2 + 0.02, W / 2 - 0.02, 0.06, D / 2 - 0.03, X.flat((40, 30, 24)))
    bt = HM.books_tex()
    for i, y in enumerate(ys):
        if i in (1, 3):
            continue                                                                   # две полки свободны - под свои вещи
        x1 = W / 2 - 0.03 - (0.16 if i == 2 else 0.0)
        X.box(P, -W / 2 + 0.03, y + 0.022, -D / 2 + 0.03, x1, y + 0.022 + 0.27, D / 2 - 0.06, bt, (0, 0, 1, 1))
    lv = [[ys[1] + 0.022, -W / 2 + 0.03, -D / 2 + 0.03, W / 2 - 0.03, D / 2 - 0.02, 0.33], [ys[3] + 0.022, -W / 2 + 0.03, -D / 2 + 0.03, W / 2 - 0.03, D / 2 - 0.02, 0.33],
          [H, -W / 2, -D / 2, W / 2, D / 2, 0.45]]
    return P, lv


def sofa_corner():
    P = []
    fb = HM.fabric_tex("h_sofa_grey.jpg", (120, 128, 138), "none")
    fb2 = HM.fabric_tex("h_sofa_grey2.jpg", (146, 152, 160), "none")
    leg = X.flat((60, 46, 36))
    # длинная часть вдоль X (2,4 м), короткая выступает вперёд справа (ещё 0,8 м)
    X.box(P, -1.2, 0.08, -0.45, 1.2, 0.30, 0.45, fb, (0, 0, 1, 0.3))
    X.box(P, 0.35, 0.08, 0.45, 1.2, 0.30, 1.25, fb, (0, 0, 1, 0.3))
    pillow(P, -1.2, 0.26, -0.48, 1.2, 0.78, -0.24, fb)                                 # спинка
    pillow(P, 1.0, 0.26, -0.30, 1.23, 0.78, 1.25, fb)
    pillow(P, -1.23, 0.26, -0.30, -1.02, 0.62, 0.45, fb)                               # подлокотник
    for k in range(2):                                                                 # сиденья
        xa = -1.0 + k * 0.68
        pillow(P, xa, 0.28, -0.26, xa + 0.67, 0.46, 0.46, fb2, 6.0)
    pillow(P, 0.36, 0.28, -0.26, 1.0, 0.46, 0.46, fb2, 6.0)
    pillow(P, 0.36, 0.28, 0.46, 1.0, 0.46, 1.25, fb2, 6.0)
    for k in range(3):                                                                 # подушки спинки
        xa = -0.98 + k * 0.66
        pillow(P, xa, 0.44, -0.30, xa + 0.62, 0.80, -0.12, fb2, 4.0)
    cu = HM.fabric_tex("h_cushion.jpg", (196, 150, 70), "stripes")
    pillow(P, -0.95, 0.46, -0.12, -0.55, 0.74, 0.06, cu, 3.5)
    for (lx, lz) in ((-1.15, -0.40), (-1.15, 0.40), (1.15, -0.40), (1.15, 1.20), (0.40, 1.20), (0.0, 0.40)):
        X.cyl(P, lx, lz, 0.03, 0.0, 0.08, leg, n=8)
    return P, None


def wardrobe_white():
    P = []
    W, H, D = 1.5, 2.2, 0.58
    body = X.flat((236, 234, 228))
    X.box(P, -W / 2 + 0.02, 0.0, -D / 2 + 0.02, W / 2 - 0.02, 0.08, D / 2 - 0.05, X.flat((200, 196, 188)))
    X.box(P, -W / 2, 0.08, -D / 2, W / 2, H - 0.05, D / 2 - 0.02, body)
    X.box(P, -W / 2 - 0.02, H - 0.05, -D / 2, W / 2 + 0.02, H, D / 2 + 0.01, body)   # карниз
    dt = door_tex("h_wdoor.jpg", (240, 238, 232), 0)
    for k in range(3):
        xa = -W / 2 + k * W / 3
        X.box(P, xa + 0.004, 0.085, D / 2 - 0.02, xa + W / 3 - 0.004, H - 0.055, D / 2, dt, (0, 0, 1, 1))
        hx = xa + (W / 3 - 0.05 if k != 2 else 0.05)
        X.box(P, hx - 0.007, 1.0, D / 2, hx + 0.007, 1.18, D / 2 + 0.022, X.flat((206, 180, 110)))
    return P, None


def dresser_white():
    P = []
    W, H, D = 0.9, 0.86, 0.45
    body = X.flat((236, 234, 228))
    for (lx, lz) in ((-W / 2 + 0.04, -D / 2 + 0.04), (W / 2 - 0.04, -D / 2 + 0.04), (-W / 2 + 0.04, D / 2 - 0.05), (W / 2 - 0.04, D / 2 - 0.05)):
        X.cyl(P, lx, lz, 0.022, 0.0, 0.1, X.flat((150, 112, 78)), n=8, r1=0.03)
    X.box(P, -W / 2, 0.10, -D / 2, W / 2, H - 0.025, D / 2 - 0.02, body)
    X.box(P, -W / 2 - 0.012, H - 0.025, -D / 2, W / 2 + 0.012, H, D / 2 + 0.005, X.wood("oak"), (0, 0, 1, 0.5))
    lt, dk = X.flat((244, 243, 238)), X.flat((206, 180, 110))
    for k in range(4):
        y0 = 0.115 + k * 0.18
        X.box(P, -W / 2 + 0.008, y0, D / 2 - 0.02, W / 2 - 0.008, y0 + 0.168, D / 2 - 0.002, lt)
        for sx in (-0.2, 0.2):
            X.cyl(P, sx, D / 2 + 0.006, 0.014, y0 + 0.075, y0 + 0.095, dk, n=8)
    return P, [[H, -W / 2, -D / 2, W / 2, D / 2, 0.6]]


def aquarium():
    P = []
    G = M.F_ALPHA | M.F_TWOSIDED | M.F_GLASS
    W, D = 0.8, 0.36
    wd = X.wood("dark")
    X.box(P, -W / 2, 0.0, -D / 2, W / 2, 0.70, D / 2 - 0.015, wd, (0, 0, 1, 1))        # тумба
    for k in range(2):
        xa = -W / 2 + k * W / 2
        X.box(P, xa + 0.004, 0.03, D / 2 - 0.015, xa + W / 2 - 0.004, 0.69, D / 2, wd, (0.1, 0, 0.6, 1))
        hx = xa + (W / 2 - 0.04 if k == 0 else 0.04)
        X.box(P, hx - 0.006, 0.42, D / 2, hx + 0.006, 0.54, D / 2 + 0.018, chrome())
    y0, y1 = 0.70, 1.14
    X.box(P, -W / 2, y0, -D / 2, W / 2, y0 + 0.02, D / 2, X.flat((30, 30, 34)))        # поддон
    rng = np.random.default_rng(5)
    a = np.zeros((64, 64, 3), np.float32) + np.array((176, 160, 130), np.float32)
    a += rng.normal(0, 22, (64, 64, 1))
    gv = HM.save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), "h_gravel.jpg")
    X.box(P, -W / 2 + 0.01, y0 + 0.02, -D / 2 + 0.01, W / 2 - 0.01, y0 + 0.06, D / 2 - 0.01, gv, (0, 0, 1, 1))
    X.box(P, -W / 2 + 0.008, y0 + 0.02, -D / 2 + 0.008, W / 2 - 0.008, y1, -D / 2 + 0.012, X.flat((40, 96, 130)))        # задняя стенка-фон
    gr, gr2 = X.flat((60, 140, 70)), X.flat((40, 110, 60))
    for (px, pz, h) in ((-0.30, -0.08, 0.28), (-0.24, -0.02, 0.2), (0.28, -0.06, 0.32), (0.20, 0.04, 0.16), (0.02, -0.1, 0.24)):
        for j in range(3):
            X.cyl(P, px + (j - 1) * 0.022, pz + (j % 2) * 0.02, 0.011, y0 + 0.06, y0 + 0.06 + h * (0.7 + 0.15 * j), gr if j != 1 else gr2, n=5, r1=0.002)
    X.cyl(P, -0.05, 0.05, 0.06, y0 + 0.06, y0 + 0.11, X.flat((120, 116, 110)), n=9, r1=0.035)                       # камень
    for (fx, fy, fz, col, s) in ((-0.12, 0.92, 0.02, (240, 130, 40), 1), (0.16, 0.86, -0.04, (240, 190, 60), -1), (0.05, 1.0, 0.06, (220, 70, 60), 1), (-0.26, 0.98, -0.02, (90, 150, 220), -1)):
        ft = X.flat(col)
        P += M.cyl_x_part(0, fy, fz, 0.018, fx - 0.03, fx + 0.03, ft, ft, n=8)
        X.box(P, fx - s * 0.03 - (0.022 if s > 0 else 0), fy - 0.02, fz - 0.003, fx - s * 0.03 + (0.022 if s < 0 else 0), fy + 0.02, fz + 0.003, ft)
    wt = Image.new("RGBA", (8, 8), (120, 190, 220, 70))
    wt.save(__import__("os").path.join(M.OUT, "h_aqua.png"))
    X.box(P, -W / 2 + 0.006, y0 + 0.02, -D / 2 + 0.006, W / 2 - 0.006, y1 - 0.03, D / 2 - 0.006, "h_aqua.png", (0, 0, 1, 1), G)
    X.box(P, -W / 2, y0 + 0.02, -D / 2, W / 2, y1, D / 2, X.glass_tex(), (0, 0, 1, 1), G)
    X.box(P, -W / 2 - 0.004, y1, -D / 2 - 0.004, W / 2 + 0.004, y1 + 0.05, D / 2 + 0.004, X.flat((30, 30, 34)))     # крышка с лампой
    X.box(P, -W / 2 + 0.05, y1 - 0.006, -0.03, W / 2 - 0.05, y1, 0.03, X.flat((230, 244, 255)), fl=M.F_EMISSIVE)
    return P, [[y1 + 0.05, -W / 2, -D / 2, W / 2, D / 2, 0.5]]


BUILD2 = {
    "bath": bath, "toilet": toilet, "sink_pedestal": sink_pedestal, "bath_mirror": bath_mirror, "towel_rail": towel_rail,
    "shower_cabin": shower_cabin, "bath_cabinet": bath_cabinet,
    "kitchen_base": kitchen_base, "kitchen_drawers": kitchen_drawers, "kitchen_sink": kitchen_sink, "stove": stove,
    "kitchen_wall": kitchen_wall, "hood": hood, "fridge_home": fridge_home,
    "shoe_rack": shoe_rack, "coat_rack": coat_rack, "hall_mirror": hall_mirror,
    "bookcase": bookcase, "sofa_corner": sofa_corner, "wardrobe_white": wardrobe_white, "dresser_white": dresser_white, "aquarium": aquarium,
}
