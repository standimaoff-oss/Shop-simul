#!/usr/bin/env python3
"""ShopSim, шаг 5.60: двор частного дома (IDEAS 36). Простые модели, собранные кодом:
  yard_picket  - секция штакетника 2,0 x 1,05 м (вдоль x, середина в нуле)
  yard_post    - столб калитки 0,14 x 1,25 м
  yard_mangal  - мангал с углями и шампурами
  yard_bed     - клумба 1,8 x 0,7 м с кирпичным бортиком и цветами
  yard_flowers - цветы в деревянный ящик у крыльца
  yard_pad     - площадка под машину 3,0 x 5,4 м из плитки
  yard_carport - навес над площадкой (четыре столба и крыша)
  yard_garage, yard_gdoor - гараж и полотно его ворот (шаг 5.62)
Стол со стулом (yard_set) и ящики с цветами (planter) - готовые модели Poly Haven, см. tools/make_models.py."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_models as mm
OUT = mm.OUT
UV = (0, 0, 1, 1)
rng = np.random.default_rng(560)

def box(x0, y0, z0, x1, y1, z1, rgb, flags=0, tex=None, uv=UV):
    p = mm.box_part(x0, y0, z0, x1, y1, z1, uv, tex or mm.flat_texture(rgb), flags)
    for k in ("pos", "nrm", "uv"): p[k] = np.array(p[k], np.float32)
    p["idx"] = np.array(p["idx"]).reshape(-1)
    return p

def save(name, parts):
    parts = mm.merge_parts(parts)
    tris, n = mm.write_ssm(os.path.join(OUT, name + ".ssm"), parts)
    allp = np.concatenate([p["pos"] for p in parts])
    print("%-13s %5d треуг., частей %d, %s .. %s" % (name, tris, n, allp.min(0).round(2), allp.max(0).round(2)))

def picket():
    W = (236, 232, 222)
    P = [box(-1.0, 0.28, -0.035, 1.0, 0.36, 0.0, W), box(-1.0, 0.74, -0.035, 1.0, 0.82, 0.0, W)]
    n = 13
    for i in range(n):
        x = -1.0 + (i + 0.5) * 2.0 / n
        P.append(box(x - 0.045, 0.06, 0.0, x + 0.045, 0.98, 0.022, W))
        P.append(box(x - 0.024, 0.98, 0.0, x + 0.024, 1.05, 0.022, W))          # заострённый верх
    for x in (-1.0, 1.0): P.append(box(x - 0.05, 0.0, -0.085, x + 0.05, 1.0, -0.005, (214, 208, 196)))
    save("yard_picket", P)

def post():
    save("yard_post", [box(-0.07, 0, -0.07, 0.07, 1.2, 0.07, (120, 86, 60)), box(-0.09, 1.2, -0.09, 0.09, 1.25, 0.09, (96, 68, 48))])

def mangal():
    S, D = (58, 60, 64), (34, 35, 38)
    P = []
    for sx in (-0.36, 0.36):
        for sz in (-0.13, 0.13): P.append(box(sx - 0.015, 0, sz - 0.015, sx + 0.015, 0.62, sz + 0.015, D))
    P += [box(-0.42, 0.62, -0.17, 0.42, 0.64, 0.17, S), box(-0.42, 0.64, -0.17, 0.42, 0.82, -0.155, S), box(-0.42, 0.64, 0.155, 0.42, 0.82, 0.17, S),
          box(-0.42, 0.64, -0.17, -0.405, 0.82, 0.17, S), box(0.405, 0.64, -0.17, 0.42, 0.82, 0.17, S)]
    im = Image.new("RGB", (64, 32), (40, 22, 16)); d = ImageDraw.Draw(im)       # угли
    for _ in range(90):
        x, y, r = rng.integers(0, 64), rng.integers(0, 32), rng.integers(1, 4)
        d.ellipse((x - r, y - r, x + r, y + r), fill=tuple(int(v) for v in rng.choice([(255, 120, 30), (230, 70, 20), (120, 40, 20), (60, 30, 24), (255, 190, 80)])))
    im.save(os.path.join(OUT, "yard_coals.png"))
    P.append(box(-0.40, 0.70, -0.15, 0.40, 0.725, 0.15, None, flags=8, tex="yard_coals.png"))
    for i in range(5):                                                            # шампуры с мясом
        x = -0.28 + i * 0.14
        P.append(box(x - 0.004, 0.825, -0.30, x + 0.004, 0.833, 0.24, (190, 192, 196)))
        P.append(box(x - 0.012, 0.815, -0.36, x + 0.012, 0.843, -0.30, (110, 74, 48)))
        for j in range(4):
            z = -0.115 + j * 0.075
            P.append(box(x - 0.026, 0.808, z - 0.03, x + 0.026, 0.852, z + 0.03, (150, 82, 46) if (i + j) % 3 else (176, 104, 56)))
    save("yard_mangal", P)

def bed():
    P = []
    B = [(168, 84, 62), (150, 74, 56), (182, 96, 70)]
    n = 9
    for i in range(n):                                                            # кирпичи бортика
        x0 = -0.9 + i * 1.8 / n
        for z in (-0.35, 0.29): P.append(box(x0 + 0.005, 0, z, x0 + 1.8 / n - 0.005, 0.13, z + 0.06, B[i % 3]))
    for i in range(3):
        z0 = -0.29 + i * 0.58 / 3
        for x in (-0.9, 0.84): P.append(box(x, 0, z0 + 0.005, x + 0.06, 0.13, z0 + 0.58 / 3 - 0.005, B[(i + 1) % 3]))
    P.append(box(-0.84, 0, -0.29, 0.84, 0.10, 0.29, (62, 46, 34)))
    P += flowers(34, 0.76, 0.22, 0.10)
    save("yard_bed", P)
    # цветы в деревянный ящик у крыльца (planter: 1,36 x 0,62 м, земля на высоте 0,5 м)
    save("yard_flowers", [box(-0.56, 0.44, -0.20, 0.56, 0.52, 0.20, (62, 46, 34))] + flowers(26, 0.50, 0.15, 0.52))

def flowers(n, hx, hz, y0):
    P = []
    C = [(232, 60, 70), (250, 204, 50), (244, 244, 240), (226, 96, 180), (250, 140, 40), (150, 110, 230)]
    for _ in range(n):
        x, z, h = rng.uniform(-hx, hx), rng.uniform(-hz, hz), rng.uniform(0.16, 0.34)
        P.append(box(x - 0.008, y0, z - 0.008, x + 0.008, y0 + h, z + 0.008, (58, 128, 52)))
        P.append(box(x - 0.05, y0 + h * 0.45, z - 0.012, x + 0.05, y0 + h * 0.5, z + 0.012, (70, 146, 60)))
        c = C[rng.integers(0, len(C))]
        P.append(box(x - 0.045, y0 + h, z - 0.045, x + 0.045, y0 + h + 0.035, z + 0.045, c))
        P.append(box(x - 0.018, y0 + h + 0.035, z - 0.018, x + 0.018, y0 + h + 0.05, z + 0.018, (250, 210, 60)))
    return P

def pad():
    im = Image.new("RGB", (128, 128), (150, 148, 142)); d = ImageDraw.Draw(im)
    for j in range(8):
        for i in range(-1, 5):
            x0 = i * 32 + (16 if j % 2 else 0); y0 = j * 16
            g = int(rng.integers(132, 168))
            d.rectangle((x0 + 1, y0 + 1, x0 + 30, y0 + 14), fill=(g, g - 3, g - 9))
    im.save(os.path.join(OUT, "yard_tiles.png"))
    save("yard_pad", [box(-1.5, 0.0, -2.7, 1.5, 0.04, 2.7, None, tex="yard_tiles.png", uv=(0, 0, 3, 5.4))])

def carport():
    W, R = (120, 86, 60), (86, 92, 100)
    P = []
    for x in (-1.42, 1.42):
        for z in (-2.5, 2.5): P.append(box(x - 0.06, 0, z - 0.06, x + 0.06, 2.3, z + 0.06, W))
        P.append(box(x - 0.05, 2.3, -2.7, x + 0.05, 2.42, 2.7, W))
    for z in (-2.5, 0.0, 2.5): P.append(box(-1.5, 2.42, z - 0.04, 1.5, 2.50, z + 0.04, W))
    P.append(box(-1.62, 2.50, -2.85, 1.62, 2.54, 2.85, R))
    save("yard_carport", P)

def garage():
    """шаг 5.62 (IDEAS 35): гараж 3,5 x 6,0 x 2,6 м. Ось z - наружу от дома: ворота на z = +3, задняя стена у дома.
    yard_garage - стены, пол, крыша, верстак, стеллаж, канистры; yard_gdoor - полотно ворот 2,5 x 2,12 м (игра сматывает его вверх)."""
    im = Image.new("RGB", (256, 256), (150, 142, 132)); d = ImageDraw.Draw(im)      # кирпич
    for j in range(16):
        for i in range(-1, 5):
            x0 = i * 64 + (32 if j % 2 else 0); y0 = j * 16
            r = int(rng.integers(140, 176)); g = int(r * rng.uniform(0.44, 0.54)); b = int(r * rng.uniform(0.30, 0.40))
            d.rectangle((x0 + 2, y0 + 2, x0 + 61, y0 + 13), fill=(r, g, b))
    im.save(os.path.join(OUT, "yard_brick.png"))
    im = Image.new("RGB", (64, 256), (214, 216, 218)); d = ImageDraw.Draw(im)       # ламели ворот
    for j in range(0, 256, 16):
        d.rectangle((0, j, 63, j + 2), fill=(150, 153, 158)); d.rectangle((0, j + 3, 63, j + 5), fill=(236, 238, 240)); d.rectangle((0, j + 12, 63, j + 15), fill=(190, 193, 197))
    im.save(os.path.join(OUT, "yard_gdoor.png"))
    B = "yard_brick.png"
    CON, ROOF, TRIM, WOOD, STEEL, RED, BLK = (132, 132, 128), (70, 74, 82), (232, 232, 226), (150, 112, 70), (120, 126, 134), (190, 40, 34), (30, 30, 32)
    W, L, H, T = 1.75, 3.0, 2.5, 0.14               # половина ширины, половина длины, высота стен, толщина
    DW, DH = 1.25, 2.12                             # половина ширины ворот, их высота
    P = [box(-W, 0.0, -L, W, 0.05, L, CON)]
    P.append(box(-W - 0.2, 0.0, L, W + 0.2, 0.03, L + 0.9, CON))                               # въезд
    for sx in (-1, 1):                                                                         # боковые стены (кирпич снаружи и внутри)
        x0, x1 = (W - T, W) if sx > 0 else (-W, -W + T)
        P.append(box(x0, 0.05, -L, x1, H, L, None, tex=B, uv=(0, 0, 6.0, 2.6)))
        P.append(box(-W if sx < 0 else DW, 0.05, L - T, -DW if sx < 0 else W, H, L, None, tex=B, uv=(0, 0, 0.6, 2.6)))      # простенки у ворот
        P.append(box(sx * DW - 0.03, 0.05, L - T - 0.02, sx * DW + 0.03, DH, L + 0.02, TRIM))                              # наличник
    P.append(box(-W, 0.05, -L, W, H, -L + T, None, tex=B, uv=(0, 0, 3.5, 2.6)))                 # задняя стена
    P.append(box(-DW, DH, L - T, DW, H, L, None, tex=B, uv=(0, 0, 2.5, 0.4)))                   # перемычка над воротами
    P.append(box(-DW - 0.03, DH, L - T - 0.02, DW + 0.03, DH + 0.06, L + 0.02, TRIM))
    P.append(box(-DW, DH - 0.02, L - T - 0.26, DW, H - 0.04, L - T, STEEL))                     # короб, куда сматывается полотно
    P.append(box(-W - 0.22, H, -L - 0.12, W + 0.22, H + 0.10, L + 0.30, ROOF))                  # крыша с выносом
    P.append(box(-W - 0.24, H - 0.06, -L - 0.14, W + 0.24, H, L + 0.32, TRIM))                  # карниз
    P.append(box(-0.16, DH + 0.14, L, 0.16, DH + 0.24, L + 0.10, BLK))                          # фонарь над воротами
    P.append(box(-0.12, DH + 0.11, L + 0.01, 0.12, DH + 0.14, L + 0.09, (255, 244, 200), flags=mm.F_EMISSIVE))
    P.append(box(-0.25, H - 0.05, -0.6, 0.25, H - 0.01, 0.6, (250, 248, 236), flags=mm.F_EMISSIVE))       # лампа под потолком
    # верстак у задней стены: столешница, ножки, тиски, ящик с инструментом, доска с инструментами
    z0 = -L + T
    P.append(box(-1.45, 0.86, z0, 0.55, 0.92, z0 + 0.62, WOOD))
    for x in (-1.40, 0.44):
        for z in (z0 + 0.04, z0 + 0.52): P.append(box(x, 0.05, z, x + 0.06, 0.86, z + 0.06, STEEL))
    P.append(box(-1.42, 0.30, z0 + 0.03, 0.52, 0.34, z0 + 0.59, WOOD))
    P.append(box(-1.2, 0.92, z0 + 0.30, -0.98, 1.06, z0 + 0.50, STEEL)); P.append(box(-1.16, 1.06, z0 + 0.34, -1.02, 1.12, z0 + 0.46, BLK))      # тиски
    P.append(box(-0.30, 0.92, z0 + 0.14, 0.22, 1.12, z0 + 0.40, RED)); P.append(box(-0.10, 1.12, z0 + 0.24, 0.02, 1.16, z0 + 0.30, BLK))        # ящик с инструментом
    P.append(box(-1.40, 1.20, z0, 0.50, 1.95, z0 + 0.02, (176, 150, 112)))                                                                # доска
    for k, (x, hh, col) in enumerate(((-1.25, 0.34, STEEL), (-1.05, 0.26, RED), (-0.86, 0.40, BLK), (-0.62, 0.22, (40, 90, 170)), (-0.40, 0.30, STEEL), (-0.16, 0.36, (230, 180, 40)), (0.10, 0.24, BLK), (0.32, 0.32, RED))):
        P.append(box(x, 1.84 - hh, z0 + 0.02, x + 0.07, 1.84, z0 + 0.05, col)); P.append(box(x - 0.03, 1.84 - hh, z0 + 0.02, x + 0.10, 1.84 - hh + 0.08, z0 + 0.055, col))
    for x in (0.34, 0.75): P.append(box(x, 0.34, z0 + 0.1, x + 0.30, 0.62, z0 + 0.5, (168, 132, 88)))         # коробки под верстаком
    # стеллаж у стены справа от верстака: полки, банки, канистра; у другой стены - стопка колёс и лопата
    sx0 = W - T - 0.42
    for y in (0.45, 1.0, 1.55): P.append(box(sx0, y, z0 + 0.75, W - T, y + 0.04, z0 + 2.15, WOOD))
    for z in (z0 + 0.75, z0 + 2.11): P.append(box(sx0, 0.05, z, sx0 + 0.05, 1.9, z + 0.04, STEEL))
    for k, (z, y, col, hh) in enumerate(((0.9, 0.49, (40, 90, 170), 0.26), (1.25, 0.49, (230, 180, 40), 0.22), (1.6, 0.49, RED, 0.30), (0.95, 1.04, (60, 140, 70), 0.24), (1.4, 1.04, TRIM, 0.20), (1.8, 1.04, BLK, 0.28), (1.1, 1.59, (168, 132, 88), 0.22), (1.65, 1.59, (168, 132, 88), 0.26))):
        P.append(box(sx0 + 0.08, y, z0 + z, sx0 + 0.34, y + hh, z0 + z + 0.24, col))
    P.append(box(sx0 + 0.02, 0.05, z0 + 2.35, sx0 + 0.36, 0.50, z0 + 2.62, RED)); P.append(box(sx0 + 0.14, 0.50, z0 + 2.42, sx0 + 0.24, 0.56, z0 + 2.52, BLK))      # канистра
    for k in range(4):                                                                                                                        # стопка колёс
        P.append(box(-W + T + 0.06, 0.05 + k * 0.22, z0 + 0.95, -W + T + 0.70, 0.25 + k * 0.22, z0 + 1.59, BLK))
        P.append(box(-W + T + 0.24, 0.07 + k * 0.22, z0 + 1.13, -W + T + 0.52, 0.255 + k * 0.22, z0 + 1.41, (170, 174, 180)))
    P.append(box(-W + T + 0.02, 0.05, z0 + 1.9, -W + T + 0.06, 1.5, z0 + 1.94, WOOD)); P.append(box(-W + T + 0.02, 0.05, z0 + 1.80, -W + T + 0.05, 0.36, z0 + 2.04, STEEL))      # лопата
    save("yard_garage", P)
    save("yard_gdoor", [box(-DW, 0.0, -0.025, DW, DH, 0.025, None, tex="yard_gdoor.png", uv=(0, 0, 1, 1)), box(-DW, 0.0, -0.035, DW, 0.07, 0.035, BLK)])

if __name__ == "__main__":
    picket(); post(); mangal(); bed(); pad(); carport(); garage()
