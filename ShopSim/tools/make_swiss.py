#!/usr/bin/env python3
"""Шаг 5.46: текстуры для Швейцарии. Всё рисуется кодом (Pillow), чужих картинок нет.
  swiss_window.jpg / _mask.png - окно шале с переплётом; 4 x 4 клетки по 3,2 x 3,0 м (как у фасадов города):
                                  за стеклом шейдер показывает комнату; в маске R - стекло, G - занавески, B - складки
  swiss_shop.jpg / _mask.png   - витрина: сплошное стекло
  swiss_signs.jpg              - четыре резные вывески
  swiss_stone.jpg              - бутовая кладка (шаг 5.47; нужен numpy)
  swiss_deco.png               - балюстрада, цветы, поленница, штакетник с прозрачностью (шаг 5.47)
Запуск: python3 tools/make_swiss.py <папка assets>"""
import sys, os, random, math
from PIL import Image, ImageDraw, ImageFont, ImageFilter

out = os.path.join(sys.argv[1], "textures")
fonts = os.path.join(sys.argv[1], "fonts")
random.seed(46)
S, C = 1024, 256                       # размер и клетка (3,2 x 3,0 м)
PXM_X, PXM_Y = C / 3.2, C / 3.0        # пикселей на метр

def window():
    tex = Image.new("RGB", (S, S), (236, 232, 222))
    mask = Image.new("RGB", (S, S), (0, 0, 0))
    dt, dm = ImageDraw.Draw(tex), ImageDraw.Draw(mask)
    for cj in range(4):
        for ci in range(4):
            x0, y0 = ci * C, cj * C
            cx = x0 + C / 2
            # окно: 1,24 x 1,38 м, середина на высоте 1,45 м от пола
            wx0, wx1 = cx - 0.62 * PXM_X, cx + 0.62 * PXM_X
            wy0, wy1 = y0 + C - (1.45 + 0.69) * PXM_Y, y0 + C - (1.45 - 0.69) * PXM_Y
            dt.rectangle([x0, y0, x0 + C - 1, y0 + C - 1], fill=(240, 236, 228))
            fr = 0.10 * PXM_X
            gx0, gx1, gy0, gy1 = wx0 + fr, wx1 - fr, wy0 + fr, wy1 - fr
            dt.rectangle([gx0, gy0, gx1, gy1], fill=(66, 84, 104))
            dm.rectangle([gx0, gy0, gx1, gy1], fill=(255, 0, 128))
            kind = (ci + cj * 4) % 8
            gw, gh = gx1 - gx0, gy1 - gy0
            # занавески: у каждой клетки свои
            def curtain(a, b, c, d, g):
                for x in range(int(a), int(c) + 1):
                    fold = 150 + int(80 * (0.5 + 0.5 * __import__("math").sin((x - a) * 0.9 + ci)))
                    dm.line([x, b, x, d], fill=(255, g, fold))
            if kind in (0, 3, 6):                      # раздвинутые шторы по бокам
                curtain(gx0, gy0, gx0 + gw * 0.22, gy1, 225); curtain(gx1 - gw * 0.22, gy0, gx1, gy1, 225)
            if kind in (1, 3, 5):                      # кружевная занавеска на нижней половине
                curtain(gx0, gy0 + gh * 0.52, gx1, gy1, 150)
            if kind == 4:                              # тюль во всё окно
                curtain(gx0, gy0, gx1, gy1, 120)
            if kind in (2, 6):                         # ламбрекен сверху
                curtain(gx0, gy0, gx1, gy0 + gh * 0.16, 215)
            # переплёт: средник и горизонтальные горбыльки
            for box, m in ((dt, (244, 242, 236)), (dm, (0, 0, 0))):
                box.rectangle([cx - 0.03 * PXM_X, gy0, cx + 0.03 * PXM_X, gy1], fill=m)
                for k in (1, 2):
                    yy = gy0 + gh * k / 3
                    box.rectangle([gx0, yy - 0.014 * PXM_Y, gx1, yy + 0.014 * PXM_Y], fill=m)
            # рама: лёгкая тень по внутренней кромке
            dt.rectangle([wx0, wy0, wx1, wy1], outline=(206, 202, 194), width=1)
            dt.rectangle([gx0 - 1, gy0 - 1, gx1 + 1, gy1 + 1], outline=(176, 172, 166), width=1)
    tex.save(os.path.join(out, "swiss_window.jpg"), quality=92)
    mask.save(os.path.join(out, "swiss_window_mask.png"), optimize=True)

def shop():
    tex = Image.new("RGB", (256, 256), (70, 88, 106))
    px = tex.load()
    for y in range(256):
        for x in range(256):
            n = random.randint(-3, 3)
            px[x, y] = (70 + n, 88 + n, 106 + n)
    tex.save(os.path.join(out, "swiss_shop.jpg"), quality=92)
    Image.new("RGB", (64, 64), (255, 0, 128)).save(os.path.join(out, "swiss_shop_mask.png"), optimize=True)

def signs():
    W, H = 1024, 512
    im = Image.new("RGB", (W, H), (70, 44, 26))
    d = ImageDraw.Draw(im)
    names = ["BÄCKEREI · KONDITOREI", "SOUVENIRS · ALPKÄSE", "HOTEL ALPENBLICK", "BAHNHOF"]
    for i, t in enumerate(names):
        y0 = i * 128
        for y in range(128):                           # доска: волокна вдоль
            for x in range(0, W, 4):
                n = random.randint(-6, 6)
                d.line([x, y0 + y, x + 3, y0 + y], fill=(86 + n + (y % 7 == 0) * -10, 54 + n, 32 + n))
        d.rectangle([6, y0 + 6, W - 7, y0 + 121], outline=(214, 180, 104), width=5)
        size = 78
        while True:
            f = ImageFont.truetype(os.path.join(fonts, "DejaVuSans-Bold.ttf"), size)
            bb = d.textbbox((0, 0), t, font=f)
            if bb[2] - bb[0] < W - 70 or size < 20: break
            size -= 2
        tx, ty = (W - (bb[2] - bb[0])) / 2 - bb[0], y0 + (128 - (bb[3] - bb[1])) / 2 - bb[1]
        d.text((tx + 3, ty + 3), t, font=f, fill=(38, 22, 12))
        d.text((tx, ty), t, font=f, fill=(246, 226, 170))
    im.save(os.path.join(out, "swiss_signs.jpg"), quality=92)

# ------------------------------------------------------------------ шаг 5.47
def stone():
    """swiss_stone.jpg - бутовая кладка (цоколи, набережная, опоры мостов); повторяется без швов."""
    import numpy as np
    rng = np.random.default_rng(4701)
    N, n = 512, 120
    pts = rng.random((n, 2)) * N
    tone = rng.random(n)
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    f1 = np.full((N, N), 1e9, np.float32); f2 = np.full((N, N), 1e9, np.float32); idx = np.zeros((N, N), np.int32)
    for i in range(n):
        dx = np.abs(xx - pts[i, 0]); dx = np.minimum(dx, N - dx)
        dy = np.abs(yy - pts[i, 1]) * 1.45; dy = np.minimum(dy, N * 1.45 - dy)      # камни шире, чем выше
        d = np.sqrt(dx * dx + dy * dy)
        near = d < f1
        f2 = np.where(near, f1, np.minimum(f2, d)); idx = np.where(near, i, idx); f1 = np.where(near, d, f1)
    edge = np.clip((f2 - f1) / 9.0, 0, 1)                        # 0 в шве, 1 в середине камня
    grain = rng.random((N, N)).astype(np.float32)
    g = Image.fromarray((grain * 255).astype("uint8")).filter(ImageFilter.GaussianBlur(1.2))
    grain = np.asarray(g, np.float32) / 255.0
    t = tone[idx]
    base = np.stack([150 + 46 * t, 146 + 42 * t, 138 + 36 * t], -1)
    warm = (tone[idx] * 7.3 % 1.0 > 0.72)[..., None]
    base = np.where(warm, base * np.array([1.06, 0.98, 0.86]), base)
    col = base * (0.80 + 0.36 * grain[..., None]) * (0.62 + 0.38 * edge[..., None] ** 0.6)
    mortar = np.array([96, 92, 86], np.float32)
    k = np.clip(edge * 3.2, 0, 1)[..., None]
    col = mortar * (1 - k) + col * k
    Image.fromarray(np.clip(col, 0, 255).astype("uint8")).save(os.path.join(out, "swiss_stone.jpg"), quality=90)

def deco():
    """swiss_deco.png - четыре полосы с прозрачностью (каждая повторяется по горизонтали):
       0 резная балюстрада балкона (4 м x 1 м), 1 цветы в ящике: слева красная герань, справа розовые и белые петунии (4 м x 0,5 м),
       2 поленница (4 м x 1 м), 3 штакетник (4 м x 1 м)."""
    rnd = random.Random(4702)
    W, R = 1024, 256
    im = Image.new("RGBA", (W, W), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    def wood(x0, y0, x1, y1, base, vertical=True):
        d.rectangle([x0, y0, x1, y1], fill=base + (255,))
        for _ in range(int((x1 - x0 + 1) * (y1 - y0 + 1) / 90)):
            k = rnd.randint(-16, 12)
            c = (max(0, base[0] + k), max(0, base[1] + k), max(0, base[2] + k), 255)
            if vertical:
                x = rnd.randint(int(x0), int(x1)); ya = rnd.randint(int(y0), int(y1)); d.line([x, ya, x, min(y1, ya + rnd.randint(8, 60))], fill=c)
            else:
                y = rnd.randint(int(y0), int(y1)); xa = rnd.randint(int(x0), int(x1)); d.line([xa, y, min(x1, xa + rnd.randint(8, 80)), y], fill=c)
    # --- 0: балюстрада. 16 досок на 4 м, в каждой прорезь-сердечко или ромб; сверху перила, снизу брус
    y0 = 6
    nb = 16; bw = W / nb
    for i in range(nb):
        x0 = i * bw
        wood(x0 + 5, y0 + 26, x0 + bw - 6, y0 + 222, (122, 84, 52))
        d.line([x0 + 5, y0 + 26, x0 + 5, y0 + 222], fill=(84, 56, 34, 255), width=2)
        cx, cy = x0 + bw / 2, y0 + 118
        if i % 2 == 0:                                                   # сердечко
            r = 9
            d.ellipse([cx - 2 * r, cy - r - 4, cx, cy + r - 4], fill=(0, 0, 0, 0)); d.ellipse([cx, cy - r - 4, cx + 2 * r, cy + r - 4], fill=(0, 0, 0, 0))
            d.polygon([(cx - 2 * r + 2, cy + 1), (cx + 2 * r - 2, cy + 1), (cx, cy + 26)], fill=(0, 0, 0, 0))
        else:                                                            # ромб и два кружка
            d.polygon([(cx, cy - 22), (cx + 13, cy), (cx, cy + 22), (cx - 13, cy)], fill=(0, 0, 0, 0))
            d.ellipse([cx - 6, cy - 50, cx + 6, cy - 38], fill=(0, 0, 0, 0)); d.ellipse([cx - 6, cy + 38, cx + 6, cy + 50], fill=(0, 0, 0, 0))
    wood(0, y0, W - 1, y0 + 28, (104, 70, 44), False)
    d.line([0, y0 + 28, W, y0 + 28], fill=(64, 42, 26, 255), width=2)
    wood(0, y0 + 218, W - 1, y0 + 243, (104, 70, 44), False)
    # --- 1: цветы. Листва снизу свисает, сверху шапки цветов
    y0 = R + 6
    for half in range(2):
        xa, xb = half * W // 2, (half + 1) * W // 2
        for _ in range(900):                                             # листья
            x = rnd.randint(xa, xb - 1); y = y0 + int(44 + rnd.random() ** 0.7 * 176); r = rnd.randint(6, 12)
            g = rnd.randint(-22, 22)
            for dx in (-W // 2, 0, W // 2):                              # край половины замыкается на себя
                xx = x + dx
                if xa - 20 <= xx <= xb + 20: d.ellipse([xx - r, y - r * 1.3, xx + r, y + r * 1.3], fill=(48 + g, 104 + g, 38 + g // 2, 255))
        # цветы: полоса сжата по высоте вдвое (4 м x 0,5 м), поэтому лепестки рисуются вытянутыми - на ящике они круглые.
        # Сверху цветы стоят реже и неровно: край шапки - отдельные головки, а не линейка
        for _ in range(250):
            x = rnd.randint(xa, xb - 1); y = y0 + int(26 + rnd.random() ** 0.8 * 128); r = rnd.randint(6, 10)
            if half == 0: c = rnd.choice([(214, 30, 38), (196, 22, 30), (232, 52, 48), (206, 26, 60), (224, 40, 40)])
            else: c = rnd.choice([(238, 110, 170), (246, 240, 236), (226, 80, 150), (250, 196, 220), (168, 70, 190)])
            for dx in (-W // 2, 0, W // 2):
                xx = x + dx
                if xa - 20 <= xx <= xb + 20:
                    d.ellipse([xx - r * 1.05, y - r * 1.5 + 5, xx + r * 1.05, y + r * 2.3 + 5], fill=(30, 66, 26, 255))      # тень под головкой
                    for k in range(5):
                        a = k * 1.2566 + x * 0.37
                        ax, ay = xx + math.cos(a) * r * 0.52, y + math.sin(a) * r * 1.04
                        t = 0.84 + 0.20 * ((k * 3 + x) % 5) / 4.0
                        cc = (min(255, int(c[0] * t)), min(255, int(c[1] * t)), min(255, int(c[2] * t)), 255)
                        d.ellipse([ax - r * 0.56, ay - r * 1.12, ax + r * 0.56, ay + r * 1.12], fill=cc)
                    d.ellipse([xx - 2, y - 4, xx + 2, y + 4], fill=(250, 220, 90, 255))
    d.rectangle([0, R, W, R + 5], fill=(0, 0, 0, 0)); d.rectangle([0, 2 * R - 6, W, 2 * R], fill=(0, 0, 0, 0))
    # --- 2: поленница: торцы поленьев
    y0 = 2 * R
    d.rectangle([0, y0, W, y0 + R - 1], fill=(44, 30, 20, 255))
    row = 0; y = y0 + 4
    while y < y0 + R - 8:
        x = -rnd.randint(0, 30)
        hgt = rnd.randint(34, 46)
        while x < W:
            w = rnd.randint(30, 50)
            c = rnd.choice([(196, 160, 108), (210, 176, 124), (182, 144, 96), (222, 190, 140), (170, 130, 86)])
            shape = rnd.random()
            box = [x + 1, y + 1, x + w - 2, y + hgt - 2]
            if shape < 0.45: d.ellipse(box, fill=c + (255,), outline=(96, 66, 42, 255), width=3)
            elif shape < 0.8: d.pieslice([x + 1, y + 1, x + w - 2, y + 2 * hgt - 4], 180, 360, fill=c + (255,), outline=(96, 66, 42, 255), width=3)
            else: d.polygon([(x + 2, y + hgt - 2), (x + w - 3, y + hgt - 2), (x + w / 2, y + 2)], fill=c + (255,), outline=(96, 66, 42, 255))
            cx, cy = x + w / 2, y + hgt * 0.6
            for rr in (5, 10): d.ellipse([cx - rr, cy - rr * 0.8, cx + rr, cy + rr * 0.8], outline=(150, 112, 72, 255))
            x += w - 2
        y += hgt - 3; row += 1
    # --- 3: штакетник: 20 планок с острым верхом, две поперечины
    d.rectangle([0, 3 * R, W, W], fill=(0, 0, 0, 0))                     # нижний ряд поленьев не залезает на соседнюю полосу
    y0 = 3 * R + 6
    npk = 20; pw = W / npk
    wood(0, y0 + 70, W - 1, y0 + 86, (128, 96, 64), False); wood(0, y0 + 190, W - 1, y0 + 206, (128, 96, 64), False)
    for i in range(npk):
        x0 = i * pw
        wood(x0 + 9, y0 + 34, x0 + pw - 10, y0 + 244, (150, 114, 76))
        d.polygon([(x0 + 9, y0 + 34), (x0 + pw - 10, y0 + 34), (x0 + pw / 2, y0 + 8)], fill=(150, 114, 76, 255))
        d.line([x0 + 9, y0 + 34, x0 + 9, y0 + 244], fill=(100, 72, 46, 255), width=2)
    im.save(os.path.join(out, "swiss_deco.png"), optimize=True)

window(); shop(); signs(); stone(); deco()
print("swiss textures ok")
