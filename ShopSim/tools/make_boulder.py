#!/usr/bin/env python3
"""Текстура валунов и камней: assets/textures/rock_boulder.jpg (512 x 512, повторяется). Шаг 5.57.
Делается из яркости снимка скалы assets/textures/swiss_rock.jpg (Poly Haven «Rock Face 03», CC0, см. make_rock.py):
тёплый и холодный серый пятнами, жёлто-зелёный лишайник на светлых местах, рыжие потёки.
Запуск: python3 tools/make_boulder.py <папка assets/textures>"""
import sys, os
import numpy as np
from PIL import Image, ImageFilter
A = sys.argv[1].rstrip('/') + '/'
im = np.asarray(Image.open(A + 'swiss_rock.jpg').convert('RGB').resize((512, 512), Image.LANCZOS)).astype(np.float32) / 255.0
b = im[..., 0]
rng = np.random.default_rng(7)
def smooth(blur):
    a = rng.random((512, 512)).astype(np.float32)
    t = Image.fromarray((a * 255).astype(np.uint8))
    big = Image.new('L', (1536, 1536))          # размытие по плитке 3 x 3: края сходятся
    for i in range(3):
        for j in range(3):
            big.paste(t, (i * 512, j * 512))
    big = big.filter(ImageFilter.GaussianBlur(blur)).crop((512, 512, 1024, 1024))
    x = np.asarray(big).astype(np.float32) / 255.0
    return (x - x.min()) / (x.max() - x.min() + 1e-6)
lo, mid, fine = smooth(46), smooth(14), smooth(3)
z = b * 0
base = np.stack([z + 0.60, z + 0.585, z + 0.555], -1)
warm = np.stack([z + 0.66, z + 0.60, z + 0.52], -1); cold = np.stack([z + 0.50, z + 0.53, z + 0.56], -1)
col = base * (1 - lo[..., None]) + (warm * mid[..., None] + cold * (1 - mid[..., None])) * lo[..., None]
col = col * (0.42 + 0.95 * b[..., None])
lich = np.clip((mid * 0.6 + fine * 0.4 - 0.62) * 6, 0, 1) * np.clip((b - 0.35) * 3, 0, 1)
lc = np.stack([z + 0.62, z + 0.66, z + 0.36], -1)
rust = np.clip((lo * 0.5 + fine * 0.5 - 0.66) * 7, 0, 1) * 0.5
rc = np.stack([z + 0.62, z + 0.44, z + 0.30], -1)
col = col * (1 - lich[..., None] * 0.55) + lc * lich[..., None] * 0.55 * (0.6 + 0.6 * b[..., None])
col = col * (1 - rust[..., None] * 0.4) + rc * rust[..., None] * 0.4 * (0.6 + 0.6 * b[..., None])
Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)).save(A + 'rock_boulder.jpg', quality=88)
print(os.path.getsize(A + 'rock_boulder.jpg'))
