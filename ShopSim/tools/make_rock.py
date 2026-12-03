#!/usr/bin/env python3
"""Текстура скалы для гор Швейцарии: assets/textures/swiss_rock.jpg (1024 x 1024, повторяется).
Источник: Poly Haven «Rock Face 03» (CC0): rock_face_03_diff_1k.jpg и rock_face_03_nor_gl_1k.jpg.
Каналы: R - яркость камня (растянута на весь диапазон), G и B - наклон поверхности (x и y карты нормалей).
Цвет камня задаёт шейдер, поэтому хранится только яркость.
Запуск: python3 tools/make_rock.py <diff.jpg> <nor_gl.jpg> <папка assets>"""
import sys
import numpy as np
from PIL import Image
diff, nor, out = sys.argv[1], sys.argv[2], sys.argv[3]
d = np.asarray(Image.open(diff).convert('RGB').resize((1024, 1024), Image.LANCZOS)).astype(np.float32) / 255.0
n = np.asarray(Image.open(nor).convert('RGB').resize((1024, 1024), Image.LANCZOS)).astype(np.float32) / 255.0
lum = d[..., 0] * 0.30 + d[..., 1] * 0.59 + d[..., 2] * 0.11
lo, hi = np.percentile(lum, 1.0), np.percentile(lum, 99.0)
lum = np.clip((lum - lo) / (hi - lo), 0.0, 1.0)
img = np.stack([lum, n[..., 0], n[..., 1]], axis=-1)
Image.fromarray((img * 255.0 + 0.5).astype(np.uint8)).save(out + '/textures/swiss_rock.jpg', quality=82, subsampling=0)
print('swiss_rock.jpg: mean lum %.3f' % lum.mean())
