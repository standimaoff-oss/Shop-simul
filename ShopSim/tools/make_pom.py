#!/usr/bin/env python3
"""Карта высот для рельефных текстур (Parallax Occlusion Mapping): assets/textures/pom_heights.jpg, 768 x 768.
R - кладка swiss_stone.jpg: карта смещений Poly Haven «Old Stone Wall» (CC0), тот же снимок, что и сама текстура.
G - брусчатка pavers.jpg, B - плитка paving.jpg: высота получена из самих текстур (швы темнее камня - значит ниже).
Запуск: python3 tools/make_pom.py <old_stone_wall_disp.jpg> <папка assets>"""
import sys
import numpy as np
from PIL import Image, ImageFilter
disp, out = sys.argv[1], sys.argv[2]
def norm(a):
    lo, hi = np.percentile(a, 1.0), np.percentile(a, 99.0)
    return np.clip((a - lo) / (hi - lo), 0.0, 1.0)
def from_disp(path):
    return norm(np.asarray(Image.open(path).convert('L').resize((768, 768), Image.LANCZOS)).astype(np.float32))
def from_lum(path):
    im = Image.open(path).convert('L').resize((768, 768), Image.LANCZOS)
    fine = np.asarray(im.filter(ImageFilter.GaussianBlur(1.6))).astype(np.float32)
    wide = np.asarray(im.filter(ImageFilter.GaussianBlur(24))).astype(np.float32)
    h = norm(fine - wide)                     # крупные пятна цвета убраны: остаются швы и сколы
    return np.clip((h - 0.18) / 0.5, 0.0, 1.0) ** 0.8          # швы - резкое дно, верх камня почти ровный
img = np.stack([from_disp(disp), from_lum(out + '/textures/pavers.jpg'), from_lum(out + '/textures/paving.jpg')], axis=-1)
Image.fromarray((img * 255.0 + 0.5).astype(np.uint8)).save(out + '/textures/pom_heights.jpg', quality=80, subsampling=0)
print('pom_heights.jpg ok')
