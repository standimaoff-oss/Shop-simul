#!/usr/bin/env python3
"""Карта высот для асфальта и кирпича (шаг 5.54): assets/textures/pbr_heights.jpg, 768 x 768.
R - асфальт (asphalt.jpg = Poly Haven «Asphalt 02»), G - красный кирпич (brick_red.jpg = «Red Brick 03»),
B - светлый кирпич (brick_white.jpg = «Yellow Brick»). Берутся карты смещений (Displacement, 1k) тех же снимков, что и
сами текстуры: шейдер по ним наклоняет поверхность (швы кладки, зерно и трещины асфальта ловят свет и тень).
Запуск: python3 tools/make_pbr.py <asphalt_02_disp.jpg> <red_brick_03_disp.jpg> <yellow_brick_disp.jpg> <папка assets>"""
import sys
import numpy as np
from PIL import Image, ImageFilter
a, r, y, out = sys.argv[1:5]
def norm(x, lo=1.0, hi=99.0):
    l, h = np.percentile(x, lo), np.percentile(x, hi)
    return np.clip((x - l) / (h - l), 0.0, 1.0)
def load(path, wide=0):
    im = Image.open(path).convert('L').resize((768, 768), Image.LANCZOS)
    x = np.asarray(im).astype(np.float32)
    if wide:                                  # пологие волны убираем: нужен только мелкий рельеф
        x = x - np.asarray(im.filter(ImageFilter.GaussianBlur(wide))).astype(np.float32)
    return norm(x)
img = np.stack([load(a, 20), load(r), load(y)], axis=-1)
Image.fromarray((img * 255.0 + 0.5).astype(np.uint8)).save(out + '/textures/pbr_heights.jpg', quality=78, subsampling=0)
print('pbr_heights.jpg ok', [round(float(img[..., k].mean()), 3) for k in range(3)])
