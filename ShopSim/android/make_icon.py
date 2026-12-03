#!/usr/bin/env python3
"""Значок приложения: витрина с полосатым навесом. Пишет res/mipmap-*/ic_launcher.png."""
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
S = 768                                     # рисуем крупно, потом уменьшаем

def draw():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    # небо - вертикальный переход, внизу тротуар
    for y in range(0, 420):
        k = y / 420.0
        c = (int(46 + 66 * k), int(98 + 76 * k), int(166 + 54 * k), 255)
        d.line([(0, y), (S - 1, y)], fill=c)
    d.rectangle([0, 420, S - 1, S - 1], fill=(70, 74, 82, 255))
    # здание
    d.rectangle([130, 250, 638, 640], fill=(236, 226, 206, 255))
    d.rectangle([130, 610, 638, 640], fill=(150, 140, 126, 255))
    # витрина и дверь
    d.rectangle([165, 380, 410, 590], fill=(120, 190, 225, 255))
    d.polygon([(165, 520), (300, 380), (350, 380), (165, 575)], fill=(165, 215, 240, 255))
    d.rectangle([165, 380, 410, 590], outline=(60, 66, 76, 255), width=10)
    d.rectangle([460, 380, 595, 610], fill=(88, 150, 190, 255))
    d.rectangle([460, 380, 595, 610], outline=(60, 66, 76, 255), width=10)
    d.ellipse([565, 486, 583, 504], fill=(245, 200, 60, 255))
    # вывеска
    d.rounded_rectangle([170, 150, 598, 240], radius=16, fill=(24, 120, 60, 255))
    for i, x in enumerate(range(215, 560, 62)):                                   # "буквы" вывески
        d.rounded_rectangle([x, 178, x + 40, 212], radius=6, fill=(255, 255, 255, 255))
    # навес: красно-белые полосы
    n = 8
    w = (678 - 90) / n
    for i in range(n):
        x0 = 90 + i * w
        col = (214, 48, 49, 255) if i % 2 == 0 else (250, 250, 248, 255)
        d.polygon([(x0 + 22 if i == 0 else x0, 255), (x0 + w, 255), (x0 + w, 340), (x0, 340)], fill=col)
        d.pieslice([x0, 305, x0 + w, 375], 0, 180, fill=col)
    d.rectangle([90, 248, 678, 262], fill=(120, 30, 34, 255))
    # скруглённые углы значка
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, S - 1, S - 1], radius=150, fill=255)
    im.putalpha(mask)
    return im

def main():
    im = draw()
    for name, size in (("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)):
        out = os.path.join(HERE, "res", "mipmap-" + name)
        os.makedirs(out, exist_ok=True)
        im.resize((size, size), Image.LANCZOS).save(os.path.join(out, "ic_launcher.png"), optimize=True)
    im.resize((512, 512), Image.LANCZOS).save(os.path.join(HERE, "icon_512.png"), optimize=True)

if __name__ == "__main__":
    main()
