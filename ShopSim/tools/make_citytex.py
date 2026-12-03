#!/usr/bin/env python3
"""Шаг 5.53: фототекстуры для Берлина, Пекина и островов и панорама неба - из материалов Poly Haven (CC0).

Использование: tools/make_citytex.py <папка assets/textures> [папка для скачанного]
Скрипт скачивает снимки (1k, а панораму - 8k JPG), приводит средний цвет к прежней текстуре игры (стены и крыши в игре
подкрашены цветом вершин - средний цвет менять нельзя) и записывает файлы под прежними именами.
Нужны pillow и numpy. В игру скрипт не входит.
"""
import json, os, sys, urllib.request
import numpy as np
from PIL import Image

API = 'https://api.polyhaven.com/files/'


def get(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'ShopSim-dev/1.0'}), timeout=60).read()


def fetch(asset, cache, sky=False):
    p = os.path.join(cache, asset + '.jpg')
    if not os.path.exists(p):
        f = json.loads(get(API + asset))
        open(p, 'wb').write(get(f['tonemapped']['url'] if sky else f['Diffuse']['1k']['jpg']['url']))
    return p


def load(p, n):
    return np.asarray(Image.open(p).convert('RGB').resize((n, n), Image.LANCZOS), dtype=np.float32)


def match(new, old, k, contrast, gray=False):
    """k - насколько средний цвет тянется к прежнему (1 - полностью), contrast - во сколько раз меняется контраст."""
    m_old = old.reshape(-1, 3).mean(0)
    if gray:
        new = np.repeat((new @ np.array([0.299, 0.587, 0.114], np.float32))[..., None], 3, 2)
    m_new = new.reshape(-1, 3).mean(0)
    tgt = m_new * (1 - k) + m_old * k
    return (new - m_new) * contrast * (tgt.mean() / max(m_new.mean(), 1.0)) + tgt


# имя в игре, материал Poly Haven, размер, повторов, k, контраст, серый
JOBS = [
    ('berlin_stone.jpg', 'large_sandstone_blocks_01', 384, 2, 0.75, 0.90, False),   # песчаник: 9 рядов на плитку (было 8)
    ('beijing_roof.jpg', 'ceramic_roof_01', 512, 1, 1.00, 0.75, True),              # черепица; цвет даёт подкраска вершин
    ('island_sand.jpg', 'coast_sand_01', 512, 1, 0.85, 0.80, False),
    ('island_stucco.jpg', 'white_rough_plaster', 256, 2, 1.00, 0.26, True),          # белая штукатурка: только лёгкая фактура
    ('island_roof.jpg', 'clay_roof_tiles_02', 512, 1, 0.60, 0.90, False),
]


def main():
    out = sys.argv[1]
    cache = sys.argv[2] if len(sys.argv) > 2 else '.'
    for name, asset, n, rep, k, con, gray in JOBS:
        dst = os.path.join(out, name)
        old = load(dst, 64)
        a = np.tile(load(fetch(asset, cache), n), (rep, rep, 1))
        Image.fromarray(np.clip(match(a, old, k, con, gray) + 0.5, 0, 255).astype(np.uint8)).save(dst, quality=80, optimize=True)
        print(name, a.shape[:2], os.path.getsize(dst))
    # панорама неба: верхняя полусфера (нижняя в файле - зеркальная заглушка), 1024 x 256
    sk = Image.open(fetch('kloofendal_48d_partly_cloudy_puresky', cache, sky=True)).convert('RGB')
    w, h = sk.size
    sk.crop((0, 0, w, h // 2)).resize((1024, 256), Image.LANCZOS).save(os.path.join(out, 'sky_pano.jpg'), quality=84, optimize=True)
    print('sky_pano.jpg', os.path.getsize(os.path.join(out, 'sky_pano.jpg')))


if __name__ == '__main__':
    main()
