# ShopSim, шаг 5.67. Чунцин: текстуры улицы 1 (assets/models/cq_*.jpg|png).
#   python3 tools/cq/make_textures.py tools/cq/src_tex <assets/models>
# Из заготовок, нарисованных ИИ: мостовая (pave_raw.png), облицовка (clad_raw.png), картинка для экрана (ad_raw.png).
# Остальное рисуется здесь: стекло навесных фасадов (три цвета), витрины, вывески с настоящими названиями зданий (по OSM),
# рекламные экраны, палитра, цветники, асфальт.
import sys, os, math
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageEnhance
SRC, OUT = sys.argv[1], sys.argv[2]
rng = np.random.default_rng(11)
FONT = "/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc"
def font(sz): return ImageFont.truetype(FONT, sz, index=2)
def save(im, name, q=86):
    p = os.path.join(OUT, name)
    if name.endswith(".jpg"): im.convert("RGB").save(p, quality=q, optimize=True)
    else: im.save(p, optimize=True)
    print(f"{name:18s} {im.size[0]}x{im.size[1]} {os.path.getsize(p) // 1024} КБ")
def mirror_tile(im):
    """Бесшовная плитка: картинка и три её отражения 2 x 2."""
    w, h = im.size; o = Image.new("RGB", (w * 2, h * 2))
    o.paste(im, (0, 0)); o.paste(im.transpose(Image.FLIP_LEFT_RIGHT), (w, 0)); o.paste(im.transpose(Image.FLIP_TOP_BOTTOM), (0, h)); o.paste(im.transpose(Image.ROTATE_180), (w, h))
    return o

# ---- мостовая: 8 x 8 плит по 0,6 м = 4,8 м; после отражения 9,6 м на плитку текстуры
pv = Image.open(f"{SRC}/pave_raw.jpg").convert("RGB").resize((512, 512), Image.Resampling.LANCZOS)
save(mirror_tile(pv).resize((768, 768), Image.Resampling.LANCZOS), "cq_pave.jpg", 80)
dk = ImageEnhance.Brightness(ImageEnhance.Color(pv).enhance(0.35)).enhance(0.62)                 # тротуары у проезжих улиц - темнее и серее
save(mirror_tile(dk).resize((512, 512), Image.Resampling.LANCZOS), "cq_pave2.jpg", 82)
# ---- облицовка: 5 x 8 плит (6 x 6,4 м); после отражения 12 x 12,8 м
cl = Image.open(f"{SRC}/clad_raw.jpg").convert("RGB").resize((384, 384), Image.Resampling.LANCZOS)
cl = Image.blend(cl, Image.new("RGB", cl.size, (226, 214, 190)), 0.45)
save(mirror_tile(cl), "cq_clad.jpg", 84)
g = ImageEnhance.Color(cl).enhance(0.0); g = Image.blend(g, Image.new("RGB", cl.size, (150, 156, 164)), 0.55)       # серые панели (металл)
save(mirror_tile(g).resize((384, 384), Image.Resampling.LANCZOS), "cq_panel.jpg", 82)

# ---- стекло навесного фасада: плитка 4 x 4 ячейки (ячейка = пролёт x этаж), у каждой свой оттенок, отражение неба, шторы
def glass(name, top, bot, frame, lit=0.10, S=512):
    im = Image.new("RGB", (S, S)); d = ImageDraw.Draw(im); c = S // 4
    for j in range(4):
        for i in range(4):
            k = 0.86 + 0.28 * rng.random(); x0, y0 = i * c, j * c
            for y in range(c):
                f = y / (c - 1); col = [int(min(255, (top[q] * (1 - f) + bot[q] * f) * k)) for q in range(3)]
                d.line([(x0, y0 + y), (x0 + c, y0 + y)], fill=tuple(col))
            if rng.random() < 0.30:                                    # опущенная штора
                hh = int(c * (0.25 + 0.4 * rng.random())); d.rectangle([x0, y0, x0 + c, y0 + hh], fill=tuple(int(v * 0.8 + 40) for v in top))
            if rng.random() < lit: d.rectangle([x0, y0 + c // 3, x0 + c, y0 + c], fill=(236, 214, 160))        # свет внутри
            d.rectangle([x0, y0 + int(c * 0.78), x0 + c, y0 + c], fill=tuple(int(v * 0.55) for v in bot))       # непрозрачная полоса перекрытия
    im = im.filter(ImageFilter.GaussianBlur(0.8)); d = ImageDraw.Draw(im)
    for i in range(5):
        d.line([(i * c, 0), (i * c, S)], fill=frame, width=5); d.line([(0, i * c), (S, i * c)], fill=frame, width=4)
        if i < 4: d.line([(i * c + c // 2, 0), (i * c + c // 2, S)], fill=frame, width=2)
    n = rng.normal(0, 3.0, (S, S, 1)); im = Image.fromarray(np.clip(np.array(im).astype(np.float32) + n, 0, 255).astype(np.uint8))
    save(im, name, 84)
glass("cq_glass_a.jpg", (150, 196, 226), (58, 104, 140), (196, 204, 210))         # голубое
glass("cq_glass_b.jpg", (64, 84, 110), (16, 24, 38), (40, 46, 56), lit=0.16)      # тёмное
glass("cq_glass_c.jpg", (196, 206, 206), (104, 122, 128), (224, 226, 224))        # серебристое
glass("cq_glass_d.jpg", (120, 170, 150), (40, 84, 78), (210, 214, 206))           # зелёное
# стекло торгового подиума с белой косой решёткой (как у «Таймс-сквер» на снимках площади)
S = 512; im = Image.open(os.path.join(OUT, "cq_glass_a.jpg")).convert("RGB"); d = ImageDraw.Draw(im)
for k in range(-4, 9):
    d.line([(k * 128, 0), (k * 128 + S, S)], fill=(240, 240, 236), width=9); d.line([(k * 128, S), (k * 128 + S, 0)], fill=(240, 240, 236), width=9)
save(im, "cq_lattice.jpg", 84)

# ---- витрины первого этажа: 4 ячейки по ширине
S = 512; im = Image.new("RGB", (S * 2, S // 2), (30, 28, 26)); d = ImageDraw.Draw(im); cw = S // 2; H = S // 2
for i in range(4):
    x0 = i * cw; warm = [(250, 232, 190), (236, 240, 244), (252, 222, 170), (240, 226, 214)][i]
    for y in range(H):
        f = y / H; d.line([(x0 + 6, y), (x0 + cw - 6, y)], fill=tuple(int(v * (1.0 - 0.45 * f)) for v in warm))
    for k in range(3):                                                 # товар на подиумах: манекены и стойки (силуэты)
        cx = x0 + cw * (0.2 + 0.3 * k) + rng.integers(-8, 8); col = tuple(int(c) for c in rng.integers(40, 200, 3))
        if (i + k) % 2 == 0:
            d.ellipse([cx - 9, H * 0.36, cx + 9, H * 0.36 + 18], fill=(60, 56, 54)); d.polygon([(cx - 20, H * 0.9), (cx - 14, H * 0.46), (cx + 14, H * 0.46), (cx + 20, H * 0.9)], fill=col)
        else:
            d.rectangle([cx - 22, H * 0.55, cx + 22, H * 0.9], fill=(250, 248, 240)); d.rectangle([cx - 14, H * 0.42, cx + 14, H * 0.55], fill=col)
    d.rectangle([x0, 0, x0 + cw, 10], fill=(24, 22, 22)); d.rectangle([x0, H - 14, x0 + cw, H], fill=(52, 50, 48))
    d.line([(x0 + 3, 0), (x0 + 3, H)], fill=(20, 20, 20), width=7); d.line([(x0 + cw // 2, 0), (x0 + cw // 2, H)], fill=(34, 34, 34), width=3)
save(im, "cq_shop.jpg", 84)

# ---- вывески (светятся): 2 столбца x 8 строк, ячейка 512 x 128
SIGNS = [("重庆百货", (200, 20, 24), (255, 240, 200)), ("重庆时代广场", (20, 22, 26), (240, 212, 140)), ("TIMES SQUARE", (20, 22, 26), (236, 236, 236)), ("扬子岛酒店", (120, 16, 20), (255, 226, 150)),
         ("金鹰财富中心", (24, 26, 34), (250, 206, 96)), ("解放碑步行街", (190, 24, 28), (255, 244, 214)), ("新华国际", (16, 40, 96), (240, 244, 250)), ("大都会广场", (30, 30, 34), (250, 250, 244)),
         ("重庆小面", (236, 190, 40), (150, 20, 16)), ("老火锅", (170, 16, 16), (255, 214, 90)), ("珠宝 · 钟表", (16, 16, 18), (236, 206, 130)), ("山城书店", (24, 70, 56), (244, 240, 220)),
         ("茶 · 咖啡", (70, 44, 26), (244, 232, 204)), ("时尚女装", (232, 80, 130), (255, 255, 255)), ("数码广场", (20, 90, 190), (255, 255, 255)), ("药房", (20, 130, 70), (255, 255, 255))]
im = Image.new("RGB", (1024, 1024)); d = ImageDraw.Draw(im)
for k, (txt, bg, fg) in enumerate(SIGNS):
    x0, y0 = (k % 2) * 512, (k // 2) * 128
    d.rectangle([x0, y0, x0 + 511, y0 + 127], fill=bg); d.rectangle([x0 + 4, y0 + 4, x0 + 507, y0 + 123], outline=tuple(min(255, v + 40) for v in bg), width=3)
    sz = 92
    while sz > 20 and d.textlength(txt, font=font(sz)) > 470: sz -= 4
    d.text((x0 + 256, y0 + 62), txt, font=font(sz), fill=fg, anchor="mm")
save(im, "cq_signs.jpg", 88)

# ---- рекламные экраны (светятся): 2 x 2 ячейки 512 x 512 (экраны вертикальные и горизонтальные берут ячейку целиком)
ads = Image.new("RGB", (1024, 1024)); d = ImageDraw.Draw(ads)
a = Image.open(f"{SRC}/ad_raw.jpg").convert("RGB"); w, h = a.size; a = a.crop((0, (h - w * 1.25) // 2, w, (h + w * 1.25) // 2)).resize((512, 512), Image.Resampling.LANCZOS)
ads.paste(a, (0, 0)); d.text((256, 462), "精 准 · 永 恒", font=font(44), fill=(240, 244, 255), anchor="mm")
for y in range(512):                                                   # красный экран «解放碑» (такой виден на снимках площади)
    f = y / 511; d.line([(512, y), (1023, y)], fill=(int(226 - 40 * f), int(30 + 10 * f), int(52 + 20 * f)))
d.ellipse([730, 40, 806, 116], outline=(255, 255, 255), width=10); d.polygon([(745, 108), (791, 108), (768, 150)], fill=(255, 255, 255))
for i, ch in enumerate("解放碑"): d.text((768, 215 + i * 96), ch, font=font(92), fill=(255, 255, 255), anchor="mm")
d.text((768, 478), "CHONGQING", font=font(40), fill=(255, 226, 226), anchor="mm")
for y in range(512):                                                   # ночной город над рекой
    f = y / 511; d.line([(0, 512 + y), (511, 512 + y)], fill=(int(20 + 60 * f), int(24 + 30 * f), int(70 + 60 * f)))
for i in range(26):
    bw = int(rng.integers(12, 30)); bh = int(rng.integers(60, 250)); x = int(rng.integers(0, 500)); col = (int(18 + rng.integers(0, 22)),) * 2 + (int(40 + rng.integers(0, 40)),)
    d.rectangle([x, 512 + 380 - bh, x + bw, 512 + 380], fill=col)
    for q in range(bh // 9):
        if rng.random() < 0.7: d.line([(x + 2, 512 + 380 - bh + 4 + q * 9), (x + bw - 2, 512 + 380 - bh + 4 + q * 9)], fill=(250, 214, 120), width=2)
d.rectangle([0, 892, 511, 1023], fill=(14, 20, 50)); d.text((256, 930), "山城重庆", font=font(70), fill=(255, 236, 170), anchor="mm"); d.text((256, 992), "欢 迎 您", font=font(40), fill=(230, 236, 255), anchor="mm")
for y in range(512):                                                   # жёлто-красный экран «火锅»
    f = y / 511; d.line([(512, 512 + y), (1023, 512 + y)], fill=(int(250 - 60 * f), int(170 - 120 * f), int(30)))
d.ellipse([612, 700, 924, 900], fill=(150, 20, 14), outline=(60, 30, 20), width=12)
for i in range(40): x = int(rng.integers(640, 896)); y = int(rng.integers(730, 870)); d.ellipse([x, y, x + 14, y + 9], fill=(230, 60, 30))
d.text((768, 610), "重庆火锅", font=font(96), fill=(120, 10, 10), anchor="mm"); d.text((768, 960), "麻 · 辣 · 鲜 · 香", font=font(46), fill=(255, 240, 200), anchor="mm")
save(ads, "cq_ads.jpg", 86)

# ---- палитра 4 x 4 (ячейка 16 точек): отделка, металл, свет
PAL = {"white": (236, 236, 232), "dark": (44, 46, 52), "gold": (236, 180, 70), "grey": (150, 154, 160), "red": (150, 60, 50), "steel": (190, 196, 204), "black": (20, 20, 22), "stone": (120, 124, 128),
       "cream": (226, 212, 184), "green": (60, 110, 60), "soil": (70, 52, 40), "brown": (104, 78, 60), "glow": (255, 244, 214), "neon": (70, 150, 255), "amber": (255, 190, 70), "roof": (112, 114, 118)}
im = Image.new("RGB", (64, 64))
for k, (nm, col) in enumerate(PAL.items()):
    x0, y0 = (k % 4) * 16, (k // 4) * 16; n = rng.normal(0, 2.5 if nm not in ("glow", "neon", "amber") else 0, (16, 16, 1))
    im.paste(Image.fromarray(np.clip(np.array(col, np.float32)[None, None, :] + n, 0, 255).astype(np.uint8)), (x0, y0))
save(im, "cq_pal.png")
# ---- цветники и асфальт
S = 256; a = np.zeros((S, S, 3), np.float32) + np.array((54, 104, 48), np.float32) + rng.normal(0, 14, (S, S, 1))
im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)); d = ImageDraw.Draw(im)
for i in range(900):
    x, y = int(rng.integers(0, S)), int(rng.integers(0, S)); band = (x // 64 + y // 64) % 2
    col = (226, 40, 36) if band == 0 else (250, 206, 40); r = int(rng.integers(2, 5)); d.ellipse([x - r, y - r, x + r, y + r], fill=tuple(int(v * (0.8 + 0.2 * rng.random())) for v in col))
save(im, "cq_flower.jpg", 84)
a = np.zeros((S, S, 3), np.float32) + 62 + rng.normal(0, 9, (S, S, 1)) + rng.normal(0, 3, (S, S, 3))
save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.6)), "cq_road.jpg", 80)
