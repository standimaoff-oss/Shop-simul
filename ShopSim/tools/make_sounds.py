#!/usr/bin/env python3
"""ShopSim - звуки: настоящие записи BigSoundBank.com (Joseph Sardin), лицензия CC0 1.0 (bigsoundbank.com/licenses.html).

Скачивает записи, вырезает нужные куски, сводит в моно 24 кГц и пишет OGG в assets/sound/:
короткие звуки (лай, шаги, сканер, монета, касса, двери, гром, гудок) и бесшовные петли
(дождь, ветер, город, птицы, комната, двигатель, сирена, лифт).

Запуск:  pip install soundfile scipy;  python3 tools/make_sounds.py
"""
import os, subprocess
import numpy as np
import soundfile as sf
from scipy.signal import resample_poly

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, "tools", ".cache", "sound_src")
OUT = os.path.join(ROOT, "assets", "sound")
BASE = "https://bigsoundbank.com/UPLOAD/ogg/"
SR = 24000
# имя: (номер записи, начало, конец, с)
SHOTS = {
    "bark1": ("0682", 0.68, 1.14), "bark2": ("2955", 0.00, 0.70), "bark3": ("2955", 0.80, 1.44),
    "beep": ("1417", 0.07, 0.21), "coin": ("0339", 0.03, 0.72), "cash": ("0792", 2.34, 3.12),
    "step_s1": ("2890", 0.30, 0.78), "step_s2": ("2890", 1.41, 2.02), "step_s3": ("2890", 2.65, 3.20), "step_s4": ("2890", 3.86, 4.35),
    "step_w1": ("0165", 0.34, 0.66), "step_w2": ("0165", 1.07, 1.38), "step_w3": ("0165", 1.69, 2.01), "step_w4": ("0165", 2.30, 2.62),
    "thunder1": ("3113", 1.00, 4.90), "thunder2": ("3114", 0.50, 9.00),
    "horn": ("0258", 0.00, 1.55), "cardoor": ("1526", 3.24, 3.80),
    "door_open": ("1703", 1.25, 3.35), "door_close": ("1704", 2.55, 3.25), "engine_start": ("0189", 0.04, 2.30),
}
STEPS_CONCRETE = ("1318", 6)          # шаги по асфальту: берём 6 отдельных шагов из записи
# имя: (номер записи, начало, длина, переход, громкость rms)
LOOPS = {
    "rain": ("1289", 5.0, 24.0, 2.0, 0.075), "wind": ("0659", 60.0, 24.0, 2.5, 0.09), "city": ("0608", 50.0, 28.0, 3.0, 0.065),
    "birds": ("0999", 50.0, 26.0, 2.5, 0.07), "room": ("2387", 10.0, 24.0, 2.5, 0.05), "engine": ("1145", 10.0, 3.0, 0.4, 0.12),
    "siren": ("0886", 2.0, 8.0, 0.5, 0.12), "lift": ("1711", 6.7, 3.0, 0.5, 0.07),
}
SOURCES = {     # для LICENSES.md
    "0682": "Barking of a small dog", "2955": "Barking dog #3", "1417": "Supermarket checkout beep", "0339": "Coin in cup #1", "0792": "Metal drawer",
    "2890": "Footsteps in the snow", "0165": "Footsteps on wooden floor", "1318": "Footsteps on concrete", "3113": "Thunder #2", "3114": "Thunder #3",
    "0258": "Car horn", "1526": "Peugeot 107 door", "1703": "Apartment door opening", "1704": "Apartment door closing", "0189": "Car start (Citroen Saxo)",
    "1289": "Rain on concrete", "0659": "Wind in a tree", "0608": "Crossroads ambience", "0999": "Countryside morning birds", "2387": "Ground-floor apartment ambience",
    "1145": "Iveco Daily diesel engine", "0886": "Two-tone siren", "1711": "Small elevator",
}
_cache = {}


def src(num):
    if num in _cache: return _cache[num]
    path = os.path.join(CACHE, num + ".ogg")
    if not os.path.exists(path) or os.path.getsize(path) < 2000:
        os.makedirs(CACHE, exist_ok=True)
        subprocess.run(["curl", "-s", "-L", "-m", "120", "-A", "Mozilla/5.0 (X11; Linux x86_64)", BASE + num + ".ogg", "-o", path], check=True)
    d, sr = sf.read(path, dtype="float32", always_2d=True)
    m = d.mean(axis=1)
    g = np.gcd(SR, sr)
    m = resample_poly(m, SR // g, sr // g).astype(np.float32)
    _cache[num] = m
    return m


def write(name, x):
    path = os.path.join(OUT, name + ".ogg")
    with sf.SoundFile(path, "w", samplerate=SR, channels=1, format="OGG", subtype="VORBIS", compression_level=0.35) as f:
        for k in range(0, len(x), SR): f.write(x[k:k + SR])
    return os.path.getsize(path)


def shot(m, a, b, peak=0.9):
    x = m[int(a * SR):int(b * SR)].copy()
    fi, fo = int(0.004 * SR), max(int(0.03 * SR), int(len(x) * 0.12))
    x[:fi] *= np.linspace(0, 1, fi); x[-fo:] *= np.linspace(1, 0, fo) ** 2
    return x * (peak / max(float(np.abs(x).max()), 1e-5))


def main():
    os.makedirs(OUT, exist_ok=True)
    total = 0
    for name, (num, a, b) in SHOTS.items():
        total += write(name, shot(src(num), a, b, 0.6 if name.startswith("step") else 0.9))
    # шаги по асфальту: отдельные удары, отсортированные по «похожести» громкости
    num, want = STEPS_CONCRETE
    m = src(num)
    w = int(SR * 0.02)
    env = np.sqrt(np.convolve(m ** 2, np.ones(w) / w, "same"))
    thr = env.max() * 0.10
    idx = np.flatnonzero(env > thr)
    ev = []; s = p = idx[0]
    for i in idx[1:]:
        if i - p > SR * 0.2: ev.append((s, p)); s = i
        p = i
    ev = [(a, b) for a, b in ev if 0.03 * SR < b - a < 0.25 * SR and a > 5 * SR]
    med = np.median([env[a:b].max() for a, b in ev])
    ev.sort(key=lambda e: abs(env[e[0]:e[1]].max() - med))
    for k, (a, b) in enumerate(sorted(ev[:want])):
        total += write("step_a%d" % (k + 1), shot(m, a / SR - 0.015, a / SR + 0.30, 0.6))
    for name, (num, a, length, xf, rms) in LOOPS.items():
        m = src(num)
        n, x = int(length * SR), int(xf * SR)
        seg = m[int(a * SR):int(a * SR) + n + x]
        t = np.linspace(0, 1, x, dtype=np.float32)
        loop = seg[:n].copy()
        loop[:x] = loop[:x] * np.sqrt(t) + seg[n:n + x] * np.sqrt(1 - t)
        loop *= rms / max(float(np.sqrt((loop ** 2).mean())), 1e-5)
        pk = float(np.abs(loop).max())
        if pk > 0.6: loop = np.tanh(loop / 0.6) * 0.6      # мягкий ограничитель: после сжатия OGG пики не выходят за 1.0
        total += write(name, loop)
    files = sorted(os.listdir(OUT))
    print("%d файлов, %d КБ: %s" % (len(files), total // 1024, " ".join(f[:-4] for f in files)))


if __name__ == "__main__":
    main()
