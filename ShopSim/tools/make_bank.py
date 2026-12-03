#!/usr/bin/env python3
"""Шаг 5.24: фасад банка (assets/textures/bank_facade.jpg), собирается из примитивов по фотографии здания Банка России:
жёлтая штукатурка, белый декор, высокие арочные окна второго этажа, рустованный первый этаж, надпись золотом.
Атлас 1024x1024: верхний ряд - четыре секции 256x512 (арочное окно, рустованная секция с окном, вход, глухая секция);
ниже - вывеска 1024x192, карниз 1024x128 (повторяется по горизонтали), руст 512x192 и штукатурка 512x192."""
import os, random
from PIL import Image, ImageDraw, ImageFont, ImageFilter
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "textures", "bank_facade.jpg")
random.seed(7)
YEL, YEL2, WHT, SHD = (232, 194, 92), (214, 172, 74), (246, 242, 232), (188, 182, 168)
GLASS0, GLASS1, FRAME = (58, 74, 92), (112, 138, 160), (196, 150, 60)

def noise(im, amt=7):
    px = im.load()
    for y in range(im.size[1]):
        for x in range(im.size[0]):
            d = random.randint(-amt, amt)
            r, g, b = px[x, y]
            px[x, y] = (max(0, min(255, r + d)), max(0, min(255, g + d)), max(0, min(255, b + d)))
    return im

def glass(d, box, arch=False):
    x0, y0, x1, y1 = box
    for y in range(y0, y1):
        t = (y - y0) / max(1, y1 - y0)
        c = tuple(int(GLASS1[i] + (GLASS0[i] - GLASS1[i]) * t) for i in range(3))
        d.line([(x0, y), (x1, y)], fill=c)

def stucco(w, h, col):
    return noise(Image.new("RGB", (w, h), col), 6)

def rust(w, h):
    im = stucco(w, h, (236, 232, 222))
    d = ImageDraw.Draw(im)
    for y in range(0, h, 48):
        d.rectangle([0, y, w, y + 5], fill=(176, 170, 156)); d.line([(0, y + 6), (w, y + 6)], fill=(252, 250, 244))
    for r, y in enumerate(range(0, h, 48)):
        for x in range((r % 2) * 64, w, 128):
            d.rectangle([x, y + 6, x + 3, y + 48], fill=(190, 184, 170))
    return im

def upper():
    im = stucco(256, 512, YEL); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 256, 14], fill=WHT); d.rectangle([0, 14, 256, 18], fill=SHD)                 # тяга под карнизом
    d.rectangle([52, 34, 204, 78], fill=YEL2); d.rectangle([52, 34, 204, 78], outline=WHT, width=4)  # филёнка с лепниной
    for cx in (92, 128, 164):
        d.ellipse([cx - 13, 43, cx + 13, 69], outline=WHT, width=4); d.ellipse([cx - 4, 52, cx + 4, 60], fill=WHT)
    # арочное окно: белый наличник, замковый камень
    d.rectangle([56, 190, 200, 440], fill=WHT); d.pieslice([56, 118, 200, 262], 180, 360, fill=WHT)
    d.rectangle([60, 440, 196, 446], fill=SHD)
    glass(d, (72, 190, 184, 430)); 
    m = Image.new("L", (256, 512), 0); ImageDraw.Draw(m).pieslice([72, 134, 184, 246], 180, 360, fill=255)
    g = Image.new("RGB", (256, 512), GLASS1); im.paste(g, (0, 0), m); d = ImageDraw.Draw(im)
    d.arc([72, 134, 184, 246], 180, 360, fill=FRAME, width=5)
    for a in (210, 240, 270, 300, 330):                                                              # веерная фрамуга
        import math
        d.line([(128, 190), (128 + 56 * math.cos(math.radians(a)), 190 + 56 * math.sin(math.radians(a)))], fill=FRAME, width=3)
    d.rectangle([72, 186, 184, 192], fill=FRAME); d.rectangle([72, 190, 77, 430], fill=FRAME); d.rectangle([179, 190, 184, 430], fill=FRAME)
    d.rectangle([125, 190, 131, 430], fill=FRAME); d.rectangle([72, 300, 184, 305], fill=FRAME); d.rectangle([72, 425, 184, 430], fill=FRAME)
    d.line([(84, 420), (118, 200)], fill=(150, 174, 192), width=6); d.line([(140, 420), (172, 240)], fill=(140, 164, 184), width=4)
    d.polygon([(114, 112), (142, 112), (138, 146), (118, 146)], fill=WHT, outline=SHD)                # замок
    d.rectangle([44, 440, 212, 452], fill=WHT); d.rectangle([44, 452, 212, 456], fill=SHD)            # подоконная тяга
    for x in range(64, 196, 22):                                                                      # балясины
        d.rectangle([x, 458, x + 10, 496], fill=WHT); d.line([(x + 10, 458), (x + 10, 496)], fill=SHD)
    d.rectangle([44, 496, 212, 512], fill=WHT)
    return im

def ground(door=False):
    im = rust(256, 512); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 256, 16], fill=WHT); d.rectangle([0, 16, 256, 21], fill=SHD)
    if not door:
        d.rectangle([62, 150, 194, 420], fill=WHT); d.rectangle([62, 420, 194, 428], fill=SHD)
        d.polygon([(104, 118), (152, 118), (146, 150), (110, 150)], fill=WHT, outline=SHD)
        glass(d, (76, 164, 180, 408))
        d.rectangle([76, 164, 180, 408], outline=FRAME, width=5); d.rectangle([125, 164, 131, 408], fill=FRAME); d.rectangle([76, 240, 180, 245], fill=FRAME)
        for x in range(84, 180, 16): d.line([(x, 250), (x, 404)], fill=(30, 32, 36), width=2)          # решётка
        for y in (290, 350): d.line([(78, y), (178, y)], fill=(30, 32, 36), width=2)
        d.rectangle([54, 428, 202, 440], fill=WHT)
    else:
        d.rectangle([40, 150, 216, 512], fill=WHT); d.pieslice([40, 62, 216, 238], 180, 360, fill=WHT)
        m = Image.new("L", (256, 512), 0); ImageDraw.Draw(m).pieslice([58, 80, 198, 220], 180, 360, fill=255)
        im.paste(Image.new("RGB", (256, 512), GLASS0), (0, 0), m); d = ImageDraw.Draw(im)
        d.arc([58, 80, 198, 220], 180, 360, fill=FRAME, width=6)
        import math
        for a in (216, 252, 288, 324):
            d.line([(128, 150), (128 + 70 * math.cos(math.radians(a)), 150 + 70 * math.sin(math.radians(a)))], fill=FRAME, width=4)
        wood, wood2 = (96, 62, 36), (72, 46, 26)
        d.rectangle([58, 150, 198, 512], fill=wood); d.rectangle([58, 146, 198, 156], fill=FRAME)
        d.rectangle([126, 156, 130, 512], fill=wood2)
        for x0 in (68, 138):
            d.rectangle([x0, 172, x0 + 50, 300], outline=wood2, width=5); d.rectangle([x0, 320, x0 + 50, 492], outline=wood2, width=5)
            glass(d, (x0 + 8, 180, x0 + 42, 292))
        d.rectangle([116, 330, 122, 390], fill=(214, 176, 80)); d.rectangle([134, 330, 140, 390], fill=(214, 176, 80))
        d.polygon([(110, 40), (146, 40), (140, 76), (116, 76)], fill=WHT, outline=SHD)
    return im

def blind():
    im = stucco(256, 512, YEL); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 256, 14], fill=WHT); d.rectangle([0, 14, 256, 18], fill=SHD)
    d.rectangle([56, 120, 200, 440], outline=WHT, width=5); d.rectangle([62, 126, 194, 434], fill=YEL2)
    d.rectangle([44, 440, 212, 452], fill=WHT); d.rectangle([44, 496, 212, 512], fill=WHT)
    return im

def sign():
    im = stucco(1024, 192, (238, 222, 170)); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 1024, 12], fill=WHT); d.rectangle([0, 180, 1024, 192], fill=WHT)
    d.rectangle([150, 34, 874, 158], fill=(244, 238, 222), outline=WHT, width=6)
    d.rectangle([156, 40, 868, 152], outline=SHD, width=2)
    for cx in (70, 954):                                                                              # розетки по краям
        d.rectangle([cx - 44, 44, cx + 44, 148], outline=WHT, width=5)
        d.ellipse([cx - 28, 68, cx + 28, 124], outline=WHT, width=5); d.ellipse([cx - 9, 87, cx + 9, 105], fill=WHT)
    font = None
    for p in ("/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf", os.path.join(ROOT, "assets", "fonts", "DejaVuSans-Bold.ttf")):
        if os.path.exists(p): font = ImageFont.truetype(p, 58); break
    txt = "Б А Н К   Р О С С И И"
    w = d.textlength(txt, font=font)
    d.text((512 - w / 2 + 3, 65), txt, font=font, fill=(120, 92, 30))
    d.text((512 - w / 2, 62), txt, font=font, fill=(226, 184, 74))
    return im

def cornice():
    im = stucco(1024, 128, WHT); d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 1024, 20], fill=(250, 248, 240)); d.rectangle([0, 20, 1024, 26], fill=SHD)
    for x in range(0, 1024, 32):                                                                      # сухарики
        d.rectangle([x + 4, 28, x + 22, 50], fill=(252, 250, 244)); d.rectangle([x + 22, 28, x + 26, 50], fill=(170, 164, 150))
    d.rectangle([0, 52, 1024, 58], fill=SHD)
    for x in range(0, 1024, 128):                                                                     # фриз с венками
        d.ellipse([x + 44, 66, x + 84, 106], outline=(206, 200, 186), width=5); d.rectangle([x + 4, 84, x + 36, 88], fill=(206, 200, 186)); d.rectangle([x + 92, 84, x + 124, 88], fill=(206, 200, 186))
    d.rectangle([0, 112, 1024, 118], fill=SHD)
    return im

def main():
    at = Image.new("RGB", (1024, 1024), YEL)
    at.paste(upper(), (0, 0)); at.paste(ground(False), (256, 0)); at.paste(ground(True), (512, 0)); at.paste(blind(), (768, 0))
    at.paste(sign(), (0, 512)); at.paste(cornice(), (0, 704)); at.paste(rust(512, 192), (0, 832)); at.paste(stucco(512, 192, YEL), (512, 832))
    at = at.filter(ImageFilter.GaussianBlur(0.5))
    at.save(OUT, quality=90)
    print("bank facade ->", OUT, os.path.getsize(OUT))

if __name__ == "__main__":
    main()
