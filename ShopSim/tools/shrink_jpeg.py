#!/usr/bin/env python3
"""Шаг 5.62: уменьшить вес картинок JPEG в папке с материалами игры (с потерей качества, один раз).

Картинки, сохранённые с качеством 85 и выше, пересохраняются с качеством 80 (цветовая субдискретизация
остаётся прежней). Уже лёгкие картинки (качество ниже 85) не трогаются, поэтому повторный запуск ничего
не меняет и качество не падает от раза к разу. Не трогаются карты высот (там в картинке числа, а не цвет),
небо (на плавных переходах заметны ступени) и листы с вывесками (мелкий текст).

  python3 tools/shrink_jpeg.py assets            пересохранить
  python3 tools/shrink_jpeg.py --dry assets      только посчитать
"""
import glob, io, os, sys
from PIL import Image

KEEP = ("pbr_heights.jpg", "pom_heights.jpg", "sky_pano.jpg", "signs58.jpg", "swiss_signs.jpg", "x_bread_sign.jpg")
Q_FROM, Q_TO, MIN_GAIN = 85, 80, 0.10


def _luma_sums():
    im = Image.new("RGB", (16, 16), (120, 130, 140))
    out = {}
    for q in range(40, 101):
        b = io.BytesIO()
        im.save(b, "JPEG", quality=q)
        b.seek(0)
        out[q] = sum(Image.open(b).quantization[0])
    return out


def main():
    dry = "--dry" in sys.argv
    dirs = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not dirs:
        sys.exit(__doc__)
    sums = _luma_sums()
    n = kept = 0
    before = after = 0
    for d in dirs:
        for p in sorted(glob.glob(os.path.join(d, "**", "*.jp*g"), recursive=True)):
            size = os.path.getsize(p)
            if os.path.basename(p) in KEEP:
                kept += 1
                continue
            im = Image.open(p)
            if im.format != "JPEG" or im.mode not in ("RGB", "L"):
                kept += 1
                continue
            s = sum(im.quantization[0])
            q = min(sums, key=lambda k: abs(sums[k] - s))
            if q < Q_FROM:
                kept += 1
                continue
            b = io.BytesIO()
            im.save(b, "JPEG", quality=Q_TO, optimize=True, subsampling="keep")
            if b.tell() > size * (1 - MIN_GAIN):
                kept += 1
                continue
            n += 1
            before += size
            after += b.tell()
            if not dry:
                with open(p + ".tmp", "wb") as f:
                    f.write(b.getvalue())
                os.replace(p + ".tmp", p)
    print("пересохранено %d, оставлено %d, байт было %d, стало %d (меньше на %d)" % (n, kept, before, after, before - after))


if __name__ == "__main__":
    main()
