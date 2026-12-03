#!/usr/bin/env python3
"""ShopSim, шаг 5.21: фасады жилых домов по фотографиям.

Окна и остекление лоджий - настоящие фотографии: они вырезаны из фототекстур московского панельного дома
(«Residential building lowpoly (apartment block)», автор Mixazzz, CC0, OpenGameArt). Стены - фотоматериалы Poly Haven (CC0)
и плитка из того же набора. Раскладка, цвета, швы и потёки сделаны по фотографиям настоящих домов серий 1-464 (панельная
пятиэтажка), 1-447 (кирпичная пятиэтажка) и панельных девятиэтажек.

Атлас фасада: 4 столбца (пролёт 3,2 м) x 4 этажа (3,0 м), 2048 px. Маска: R - стекло, G - плотность нарисованной шторы
(у фотоокон 0), B = 255 у фотоокон: шейдер днём показывает само фото, ночью - комнату со светом.

    python3 tools/make_facades.py <папка textures из набора Mixazzz> [--preview файл.jpg]
"""
import os
import random
import sys

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import make_textures as mt          # noqa: E402  (фотоматериалы Poly Haven, запись файлов)

S, C = 2048, 512
PXM, PYM = C / 3.2, C / 3.0
SRC_PXM = 100.0                     # в исходных фототекстурах около 100 px на метр


def find_windows(path):
    """Окна на фототекстуре: всё, что заметно отличается от цвета стены."""
    im = Image.open(path).convert("RGB")
    a = np.asarray(im).astype(np.float32)
    wall = np.median(a.reshape(-1, 3), axis=0)
    d = ndimage.binary_closing(ndimage.binary_opening(np.abs(a - wall).sum(2) > 70, iterations=2), iterations=3)
    lab, _ = ndimage.label(d)
    out = []
    for sl in ndimage.find_objects(lab):
        h, w = sl[0].stop - sl[0].start, sl[1].stop - sl[1].start
        if 100 <= h <= 175 and 90 <= w <= 230:
            out.append(im.crop((sl[1].start, sl[0].start, sl[1].stop, sl[0].stop)))
    return out


def load_sources(src):
    wins = []
    for k in range(1, 8):
        wins += find_windows(os.path.join(src, "my16wins%d.png" % k))
    narrow = [w for w in wins if w.size[0] < 150]
    wide = [w for w in wins if w.size[0] >= 150]
    logg = []
    for k in range(1, 5):
        im = Image.open(os.path.join(src, "balkons%d.png" % k)).convert("RGB")
        for r in range(4):
            for c in range(4):
                logg.append(im.crop((c * 256 + 2, r * 256 + 4, c * 256 + 254, r * 256 + 184)))
    return narrow, wide, logg


def paste(a, mask, im, cx, top, w, h, sharpen=True):
    """Вставляет фото окна размером w x h (px) с центром cx; отмечает стекло в маске."""
    w, h = int(round(w)), int(round(h))
    im = im.resize((w, h), Image.LANCZOS)
    if sharpen:
        im = im.filter(ImageFilter.UnsharpMask(radius=1.6, percent=70, threshold=2))
    x0, y0 = int(round(cx - w / 2)), int(round(top))
    a[y0:y0 + h, x0:x0 + w] = np.asarray(im).astype(np.float32)
    mask[y0 + 5:y0 + h - 5, x0 + 5:x0 + w - 5] = (255, 0, 255)
    return x0, y0, x0 + w, y0 + h


def reveal(a, x0, y0, x1, y1, depth=9):
    """Откос: окно утоплено в стену - тень сверху и слева, светлая кромка снизу."""
    mt.shade_rect(a, x0 - depth, y0 - depth, x1 + depth, y0, 0.55)
    mt.shade_rect(a, x0 - depth, y0, x0, y1, 0.68)
    mt.shade_rect(a, x1, y0, x1 + depth, y1, 0.80)


def sill(a, rnd, x0, x1, y, col=(188, 190, 192)):
    mt.rect(a, x0 - 12, y, x1 + 12, y + 8, col)
    mt.shade_rect(a, x0 - 12, y + 8, x1 + 12, y + 17, 0.70)
    # потёки под отливом: тёмные полосы разной длины, гуще у краёв
    for xx in range(int(x0 - 12), int(x1 + 12), 2):
        edge = min(abs(xx - (x0 - 12)), abs(xx - (x1 + 12)))
        if rnd.random() < (0.55 if edge < 14 else 0.16):
            ln = rnd.uniform(30, 190 if edge < 14 else 90)
            k = rnd.uniform(0.07, 0.20)
            for yy in range(int(y + 17), int(min(y + 17 + ln, S))):
                a[yy, xx:xx + 2] *= 1 - k * (1 - (yy - y - 17) / ln)


def noise(rnd, size, cells, amp):
    """Плавный бесшовный шум: пятна сырости и выгорания."""
    g = np.array([[rnd.uniform(-1, 1) for _ in range(cells)] for _ in range(cells)], np.float32)
    im = Image.fromarray(((g + 1) * 127.5).astype(np.uint8)).resize((size, size), Image.BICUBIC)
    return 1.0 + (np.asarray(im).astype(np.float32) / 127.5 - 1.0) * amp


def panel_tones(a, rnd, amp):
    """У каждой панели свой оттенок: панели красили и чинили в разное время."""
    for r in range(4):
        for c in range(4):
            k = 1 + rnd.uniform(-amp, amp)
            tint = np.array([k * (1 + rnd.uniform(-0.012, 0.012)), k, k * (1 + rnd.uniform(-0.015, 0.015))], np.float32)
            a[r * C:(r + 1) * C, c * C:(c + 1) * C] *= tint


def seams(a, rnd, dark, light=None, width=5):
    """Швы между панелями: мастика неровной ширины, местами свежая заделка."""
    for k in range(0, S + 1, C):
        for vertical in (False, True):
            for t0 in range(0, S, 64):
                wv = width + rnd.choice([-1, 0, 0, 1])
                kk = dark * rnd.uniform(0.9, 1.1)
                fresh = light is not None and rnd.random() < 0.12
                lo, hi = k - wv // 2 - 1, k + (wv + 1) // 2
                if vertical:
                    if fresh: mt.rect(a, lo - 3, t0, hi + 3, t0 + 64, light)
                    else: mt.shade_rect(a, lo, t0, hi, t0 + 64, kk)
                else:
                    if fresh: mt.rect(a, t0, lo - 3, t0 + 64, hi + 3, light)
                    else: mt.shade_rect(a, t0, lo, t0 + 64, hi, kk)
    # под горизонтальным швом стена темнее: туда стекает вода
    for k in range(0, S, C):
        for d in range(60):
            a[k + 4 + d] *= 1 - 0.05 * (1 - d / 60.0)


def finish(a, mask, name):
    a *= noise(random.Random(5), S, 6, 0.045)[:, :, None]
    mt.save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), name, 80)
    mt.save(Image.fromarray(mask), name.replace(".jpg", "_mask.png"))


def base_from(im, tile_px, tint=(1, 1, 1), bright=1.0, sat=1.0):
    im = mt.adj(im, bright, sat, 1.0, tint)
    return np.asarray(mt.tile_to(im, S, tile_px)).astype(np.float32)


def facade(name, base, rnd, src, cols, seam=None, lintel=None, tones=0.0, wh=1.42, sill_y=0.80):
    """cols - что стоит в каждом из 4 столбцов: 'n' окно в две створки, 'w' широкое окно, 'l' лоджия, 'b' балконная дверь с окном."""
    narrow, wide, logg = src
    a = base.copy()
    mask = np.zeros((S, S, 3), np.uint8)
    if tones > 0: panel_tones(a, rnd, tones)
    if seam: seams(a, rnd, *seam)
    # столбец лестничной клетки (над подъездом): окна уже и стоят на полэтажа ниже - между этажами
    st = a[:, :C].copy(); stm = np.zeros((S, C, 3), np.uint8)
    for r in range(4):
        top = r * C + 1.80 * PYM
        if lintel is not None:
            mt.rect(st, C / 2 - 0.5 * 1.15 * PXM - 20, top - 32, C / 2 + 0.5 * 1.15 * PXM + 20, top - 9, np.array(lintel, np.float32) * rnd.uniform(0.92, 1.04))
        bx = paste(st, stm, rnd.choice(narrow), C / 2, top, 1.15 * PXM, 1.08 * PYM)
        reveal(st, *bx)
        sill(st, rnd, bx[0], bx[2], bx[3])
    st *= noise(random.Random(9), S, 6, 0.045)[:, :C, None]
    for r in range(4):
        for c in range(4):
            x, y = c * C, r * C
            kind = cols[c]
            top = y + sill_y * PYM
            if kind == "l":          # лоджия на весь пролёт: остекление и экран под ним
                im = rnd.choice(logg)
                w, h = C - 44, 1.50 * PYM
                bx = paste(a, mask, im, x + C / 2, y + 0.42 * PYM, w, h)
                reveal(a, *bx, depth=7)
                scr = np.array(rnd.choice([(196, 168, 92), (150, 78, 60), (128, 150, 168), (170, 172, 168), (120, 140, 120)]), np.float32) * rnd.uniform(0.85, 1.05)
                mt.rect(a, bx[0], bx[3], bx[2], bx[3] + 0.98 * PYM, scr)
                for xx in range(bx[0], bx[2], 12): mt.shade_rect(a, xx, bx[3], xx + 2, bx[3] + 0.98 * PYM, 0.88)
                mt.shade_rect(a, bx[0], bx[3] + 0.98 * PYM - 8, bx[2], bx[3] + 0.98 * PYM + 10, 0.62)
                continue
            im = rnd.choice(wide if kind in ("w", "b") else narrow)
            w = (1.95 if kind in ("w", "b") else 1.32) * PXM
            if lintel is not None:
                mt.rect(a, x + C / 2 - w / 2 - 22, top - 34, x + C / 2 + w / 2 + 22, top - 9, np.array(lintel, np.float32) * rnd.uniform(0.92, 1.04))
                mt.shade_rect(a, x + C / 2 - w / 2 - 22, top - 9, x + C / 2 + w / 2 + 22, top - 5, 0.7)
            bx = paste(a, mask, im, x + C / 2, top, w, wh * PYM)
            reveal(a, *bx)
            sill(a, rnd, bx[0], bx[2], bx[3])
    finish(a, mask, name)
    return a, st, stm


def main():
    src = load_sources(sys.argv[1])
    print("окон: узких %d, широких %d; лоджий %d" % (len(src[0]), len(src[1]), len(src[2])))
    tile = Image.open(os.path.join(sys.argv[1], "whiteplitka.png")).convert("RGB")
    out = []
    # панельная девятиэтажка: мелкая бежевая плитка, светлые швы, столбец лоджий
    out.append(facade("facade_panel.jpg", base_from(tile, 256, tint=(1.035, 0.985, 0.955), bright=1.03, sat=0.9), random.Random(11), src, "wlnn", seam=(0.72, (176, 172, 160), 6), tones=0.035))
    # панельная пятиэтажка серии 1-464: крашеный бетон, тёмная мастика в швах, заплаты, балконный столбец
    out.append(facade("facade_panel5.jpg", base_from(mt.src_polyhaven("concrete_wall_008"), 1024, tint=(1.045, 1.0, 0.965), bright=1.16, sat=0.25), random.Random(12), src, "nbnn",
                      seam=(0.50, (150, 150, 142), 7), tones=0.07))
    # кирпичные пятиэтажки серии 1-447: красный и силикатный кирпич, бетонные перемычки над окнами
    out.append(facade("facade_brick_red.jpg", base_from(mt.src_polyhaven("red_brick_03"), 256, bright=0.96), random.Random(13), src, "nnbn", lintel=(186, 182, 172)))
    out.append(facade("facade_brick_white.jpg", base_from(mt.src_polyhaven("yellow_brick"), 256, tint=(1.0, 0.99, 0.96), bright=1.16, sat=0.22), random.Random(14), src, "nnbn", lintel=(170, 168, 160)))
    # лестничные столбцы всех четырёх фасадов - в одном атласе: 0 панель-9, 1 панель-5, 2 красный кирпич, 3 силикатный
    mt.save(Image.fromarray(np.clip(np.concatenate([o[1] for o in out], axis=1), 0, 255).astype(np.uint8)), "facade_stair.jpg", 80)
    mt.save(Image.fromarray(np.concatenate([o[2] for o in out], axis=1)), "facade_stair_mask.png")
    if "--preview" in sys.argv:
        p = sys.argv[sys.argv.index("--preview") + 1]
        row = np.concatenate([o[0][:1024, :1024] for o in out], axis=1)
        Image.fromarray(np.clip(row, 0, 255).astype(np.uint8)).resize((1600, 400), Image.LANCZOS).save(p, quality=85)


if __name__ == "__main__":
    main()
