#!/usr/bin/env python3
"""Текстуры Poly Haven (CC0) для Швейцарии.
swiss_ground.jpg (768 x 768, повторяется): R - яркость луга («Leafy Grass»), G - лесной подстилки («Forest Leaves 02»),
B - гальки («Gravel»). Цвет задаёт шейдер, хранится только рисунок.
swiss_stone.jpg (768 x 768): кладка из дикого камня («Old Stone Wall») - заменяет нарисованную кодом.
Запуск: python3 tools/make_ground.py <leafy_grass_diff.jpg> <forest_leaves_02_diff.jpg> <gravel_diff.jpg> <old_stone_wall_diff.jpg> <папка assets>"""
import sys
import numpy as np
from PIL import Image
def lum(path):
    d = np.asarray(Image.open(path).convert('RGB').resize((768, 768), Image.LANCZOS)).astype(np.float32) / 255.0
    l = d[..., 0] * 0.30 + d[..., 1] * 0.59 + d[..., 2] * 0.11
    lo, hi = np.percentile(l, 1.0), np.percentile(l, 99.0)
    return np.clip((l - lo) / (hi - lo), 0.0, 1.0)
out = sys.argv[5]
img = np.stack([lum(sys.argv[1]), lum(sys.argv[2]), lum(sys.argv[3])], axis=-1)
Image.fromarray((img * 255.0 + 0.5).astype(np.uint8)).save(out + '/textures/swiss_ground.jpg', quality=72, subsampling=0)
w = np.asarray(Image.open(sys.argv[4]).convert('RGB').resize((768, 768), Image.LANCZOS)).astype(np.float32) / 255.0
g = (w[..., 0] * 0.30 + w[..., 1] * 0.59 + w[..., 2] * 0.11)[..., None]
w = g + (w - g) * 0.8                       # чуть спокойнее по цвету
w = np.clip(w * (0.50 / float(g.mean())), 0.0, 1.0)      # средняя яркость как у прежней светлой кладки
Image.fromarray((w * 255.0 + 0.5).astype(np.uint8)).save(out + '/textures/swiss_stone.jpg', quality=80)
print('ok')
