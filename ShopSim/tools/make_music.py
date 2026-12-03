#!/usr/bin/env python3
"""ShopSim - музыка уличных музыкантов: настоящие записи с OpenGameArt.org, все под CC0 (общественное достояние).

Скрипт скачивает дорожки, сводит в моно 32 кГц, вырезает кусок около 80 секунд, делает бесшовную петлю
(конец плавно переходит в начало) и пишет OGG Vorbis в assets/music/.

Запуск:  pip install soundfile scipy;  python3 tools/make_music.py
"""
import os, sys, urllib.request
import numpy as np
import soundfile as sf
from scipy.signal import resample_poly

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, "tools", ".cache", "music_src")
OUT = os.path.join(ROOT, "assets", "music")
BASE = "https://opengameart.org/sites/default/files/"
SR = 32000
# имя в игре, файл на OpenGameArt, начало (с), длина (с), страница, автор
TRACKS = [
    ("guitar1", "apple_cider.ogg", 16.0, 84.0, "apple-cider", "Zane Little Music"),
    ("guitar2", "a_small_fire_will_do.wav", 0.0, 64.0, "a-small-fire-will-do-calming-loop", "Trex0n"),
    ("guitar3", "Etirwer%20%28Looped%29_0.ogg", 0.0, 65.0, "etirwer", "Kistol"),
    ("accordion1", "accordion_sample2_0.ogg", 0.0, 80.0, "the-accordion-sample", "Spring Spring"),
    ("accordion2", "the_accordion_sample_iv_0.ogg", 0.0, 80.0, "the-accordion-sample-iv", "Spring Spring"),
]
XF = 2.5          # секунд перекрёстного перехода конца в начало


def fetch(name):
    path = os.path.join(CACHE, name.replace("%20", "_").replace("%28", "").replace("%29", ""))
    if not os.path.exists(path) or os.path.getsize(path) < 100000:
        os.makedirs(CACHE, exist_ok=True)
        req = urllib.request.Request(BASE + name, headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=120) as r, open(path, "wb") as f:
            f.write(r.read())
    return path


def main():
    os.makedirs(OUT, exist_ok=True)
    for out, src, start, length, page, author in TRACKS:
        d, sr = sf.read(fetch(src), dtype="float32", always_2d=True)
        m = d.mean(axis=1)
        a = int(start * sr); b = min(len(m), a + int((length + XF) * sr))
        m = m[a:b]
        g = np.gcd(SR, sr)
        m = resample_poly(m, SR // g, sr // g).astype(np.float32)
        n = len(m) - int(XF * SR)
        x = int(XF * SR)
        t = np.linspace(0, 1, x, dtype=np.float32)
        loop = m[:n].copy()
        # хвост (то, что звучит после конца петли) вливается в начало: стык петли без щелчка и без провала
        loop[:x] = loop[:x] * np.sqrt(t) + m[n:n + x] * np.sqrt(1 - t)
        rms = float(np.sqrt((loop ** 2).mean()))
        loop *= 0.11 / max(rms, 1e-4)
        peak = float(np.abs(loop).max())
        if peak > 0.95: loop = np.tanh(loop / 0.95 * 1.2) / np.tanh(1.2) * 0.95      # мягкое ограничение пиков
        path = os.path.join(OUT, out + ".ogg")
        with sf.SoundFile(path, "w", samplerate=SR, channels=1, format="OGG", subtype="VORBIS", compression_level=0.72) as f:
            for k in range(0, len(loop), SR):
                f.write(loop[k:k + SR])
        print("%s: %.0f с, %d КБ, пик %.2f (%s, %s)" % (out, len(loop) / SR, os.path.getsize(path) // 1024, float(np.abs(loop).max()), author, page))


if __name__ == "__main__":
    main()
