#!/usr/bin/env python3
"""Шаг 5.64: надписи из баллончика для стен, заборов и гаражей.

  assets/textures/graffiti.png - 1024 x 512, прозрачный фон, 8 клеток 512 x 128 (2 столбца x 4 ряда).

Буквы ставятся по одной с небольшим поворотом и сдвигом (рука, а не шрифт), край «пылит» мелкими точками,
из нижних кромок стекают потёки. Картинка рисуется с нуля (шрифт DejaVu Sans Bold из системы), чужих изображений нет.
Запуск: python3 tools/make_graffiti.py [папка assets]
"""
import os, sys, random, math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ASSETS = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "assets")
TEX = os.path.join(ASSETS, "textures")
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
FONT_OBL = "/usr/share/fonts/truetype/dejavu/DejaVuSans-BoldOblique.ttf"
CW, CH = 512, 128
S = 2          # рисуем вдвое крупнее и уменьшаем: край ровнее


def font(px, obl=False):
    f = FONT_OBL if obl and os.path.exists(FONT_OBL) else FONT
    return ImageFont.truetype(f, px)


def letters(mask, text, px, rng, x0, base, obl=False, spread=0.86, rot=9, jump=0.06):
    """Буквы по одной: поворот, сдвиг по высоте, разный размер."""
    x = x0
    for ch in text:
        if ch == " ":
            x += px * 0.34
            continue
        f = font(int(px * rng.uniform(0.90, 1.10)), obl)
        bb = f.getbbox(ch)
        w, h = bb[2] - bb[0] + 12, bb[3] + 12
        im = Image.new("L", (w, h), 0)
        ImageDraw.Draw(im).text((6 - bb[0], 4), ch, font=f, fill=255)
        im = im.rotate(rng.uniform(-rot, rot), resample=Image.BICUBIC, expand=True)
        y = int(base - im.size[1] + rng.uniform(-jump, jump) * px)
        mask.paste(Image.composite(Image.new("L", im.size, 255), mask.crop((int(x), y, int(x) + im.size[0], y + im.size[1])), im), (int(x), y))
        x += (bb[2] - bb[0]) * spread + rng.uniform(-0.02, 0.03) * px
    return x


def stroke(mask, pts, width):
    d = ImageDraw.Draw(mask)
    d.line(pts, fill=255, width=width, joint="curve")
    r = width // 2
    for (x, y) in (pts[0], pts[-1]):
        d.ellipse((x - r, y - r, x + r, y + r), fill=255)


def curve(p0, p1, p2, p3, n=24):
    out = []
    for i in range(n + 1):
        t = i / n
        a, b, c, d = (1 - t) ** 3, 3 * t * (1 - t) ** 2, 3 * t * t * (1 - t), t ** 3
        out.append((a * p0[0] + b * p1[0] + c * p2[0] + d * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + d * p3[1]))
    return out


def heart(mask, cx, cy, r, width):
    pts = []
    for i in range(41):
        t = i / 40 * 2 * math.pi
        pts.append((cx + r * 16 * math.sin(t) ** 3 / 17, cy - r * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)) / 17))
    stroke(mask, pts, width)


def spray(mask, rng, drips=3, dust=0.5):
    """Маска краски -> маска с «пылью» по краю и потёками."""
    w, h = mask.size
    a = np.asarray(mask, np.float32) / 255.0
    soft = np.asarray(mask.filter(ImageFilter.GaussianBlur(5 * S)), np.float32) / 255.0
    nrng = np.random.default_rng(rng.randrange(1 << 30))
    noise = nrng.random((h, w), dtype=np.float32)
    out = (a > 0.5) | ((soft > 0.06) & (noise < soft * dust))          # край пылит точками
    out &= ~((a > 0.5) & (noise > 0.985))                               # в самой краске - редкие пропуски
    out = out.astype(np.uint8) * 255
    im = Image.fromarray(out, "L")
    d = ImageDraw.Draw(im)
    cols = np.where(a.max(axis=0) > 0.5)[0]
    for _ in range(drips):                                              # потёки из нижней кромки букв
        if len(cols) == 0:
            break
        x = int(rng.choice(cols))
        ys = np.where(a[:, x] > 0.5)[0]
        y0 = int(ys.max())
        ln = rng.randint(8 * S, 26 * S)
        wd = rng.choice((2, 3, 3)) * S // 2 + 1
        d.line((x, y0 - 2, x, min(h - 2, y0 + ln)), fill=255, width=wd)
        d.ellipse((x - wd, min(h - 4, y0 + ln) - wd, x + wd, min(h - 4, y0 + ln) + wd), fill=255)
    return im


def cell(draw_fn, color, seed, drips=3, outline=None):
    rng = random.Random(seed)
    mask = Image.new("L", (CW * S, CH * S), 0)
    draw_fn(mask, rng)
    m = spray(mask, rng, drips)
    rgba = Image.new("RGBA", m.size, color + (0,))
    if outline:                                                         # «пузырь»: светлая заливка в тёмном контуре
        fat = mask.filter(ImageFilter.MaxFilter(4 * S + 1))
        om = spray(fat, rng, drips)
        rgba = Image.new("RGBA", m.size, outline + (0,))
        rgba.putalpha(om)
        fill = Image.new("RGBA", m.size, color + (255,))
        rgba.paste(fill, (0, 0), mask)
    else:
        rgba.putalpha(m)
    rgba = rgba.resize((CW, CH), Image.LANCZOS)
    a = np.asarray(rgba).copy()
    # прозрачные точки получают цвет краски, а не чёрный: при уменьшении на видеокарте край не темнеет
    solid = a[..., 3] > 127
    base = np.array((outline or color), np.uint8)
    a[~solid, :3] = base
    a[..., 3] = np.where(a[..., 3] > 96, 255, 0)
    # краска неровная: местами бледнее
    nrng = np.random.default_rng(seed)
    tone = np.asarray(Image.fromarray((nrng.random((CH // 8, CW // 8)) * 255).astype(np.uint8)).resize((CW, CH), Image.BICUBIC), np.float32) / 255.0
    a[..., :3] = np.clip(a[..., :3].astype(np.float32) * (0.86 + 0.28 * tone[..., None]), 0, 255).astype(np.uint8)
    return Image.fromarray(a, "RGBA")


def main():
    P = S
    def tsoy(m, r): letters(m, "ЦОЙ ЖИВ", 74 * P, r, 20 * P, 104 * P, obl=True)
    def vasya(m, r): letters(m, "ЗДЕСЬ БЫЛ ВАСЯ", 43 * P, r, 12 * P, 86 * P, rot=7)
    def love(m, r):
        x = letters(m, "МАША + ДИМА", 48 * P, r, 12 * P, 92 * P, obl=True)
        heart(m, min(x + 44 * P, 470 * P), 58 * P, 30 * P, 7 * P)
    def kino(m, r):
        x = letters(m, "КИНО", 86 * P, r, 60 * P, 100 * P, spread=0.92)
        stroke(m, curve((50 * P, 110 * P), (160 * P, 122 * P), (300 * P, 104 * P), (x + 30 * P, 114 * P)), 7 * P)
    def region(m, r): letters(m, "163", 104 * P, r, 130 * P, 118 * P, obl=True, spread=0.95, rot=6, jump=0.03)
    def tag(m, r):                                                      # размашистая подпись одной линией
        y = 64 * P
        pts = []
        x = 30 * P
        for i in range(7):
            x2 = x + r.uniform(46, 70) * P
            pts += curve((x, y + r.uniform(-8, 8) * P), (x + 10 * P, y - r.uniform(40, 58) * P), (x2 - 30 * P, y + r.uniform(40, 58) * P), (x2, y + r.uniform(-8, 8) * P), 14)
            x = x2
        stroke(m, pts, 8 * P)
        stroke(m, curve((20 * P, 100 * P), (150 * P, 122 * P), (330 * P, 96 * P), (490 * P, 108 * P)), 6 * P)
        stroke(m, [(452 * P, 30 * P), (476 * P, 16 * P), (470 * P, 44 * P), (494 * P, 28 * P)], 6 * P)
    def rap(m, r):
        x = letters(m, "ДВОР 9", 70 * P, r, 28 * P, 100 * P, obl=True, rot=11)
        stroke(m, [(x + 20 * P, 86 * P), (x + 90 * P, 60 * P)], 8 * P)       # стрелка
        stroke(m, [(x + 62 * P, 50 * P), (x + 90 * P, 60 * P), (x + 72 * P, 84 * P)], 8 * P)
    def smile(m, r):
        x = letters(m, "2007", 80 * P, r, 24 * P, 104 * P, spread=0.93)
        cx, cy, rr = x + 76 * P, 62 * P, 40 * P
        stroke(m, [(cx + rr * math.cos(t / 30 * 2 * math.pi), cy + rr * math.sin(t / 30 * 2 * math.pi)) for t in range(31)], 7 * P)
        stroke(m, [(cx - 14 * P, cy - 14 * P), (cx - 14 * P, cy - 4 * P)], 8 * P)
        stroke(m, [(cx + 14 * P, cy - 14 * P), (cx + 14 * P, cy - 4 * P)], 8 * P)
        stroke(m, [(cx + 22 * P * math.cos(t), cy + 6 * P + 18 * P * math.sin(t)) for t in [0.25 + i * (math.pi - 0.5) / 12 for i in range(13)]], 6 * P)

    cells = [
        (tsoy, (26, 26, 30), 11, 4, None), (vasya, (34, 52, 120), 12, 3, None),
        (love, (150, 28, 34), 13, 2, None), (kino, (24, 24, 26), 14, 4, None),
        (region, (226, 226, 220), 15, 3, (22, 22, 26)), (tag, (36, 110, 62), 16, 2, None),
        (rap, (96, 44, 128), 17, 3, None), (smile, (214, 132, 26), 18, 2, None),
    ]
    atlas = Image.new("RGBA", (CW * 2, CH * 4), (0, 0, 0, 0))
    for i, (fn, col, seed, drips, outl) in enumerate(cells):
        im = cell(fn, col, seed, drips, outl)
        atlas.paste(im, ((i % 2) * CW, (i // 2) * CH))
    # сохраняем с палитрой в 48 цветов (прозрачность - в ней же): файл в несколько раз меньше
    os.makedirs(TEX, exist_ok=True)
    path = os.path.join(TEX, "graffiti.png")
    atlas.quantize(colors=48, method=Image.FASTOCTREE, dither=Image.NONE).save(path, optimize=True)
    print("graffiti.png", os.path.getsize(path))


if __name__ == "__main__":
    main()
