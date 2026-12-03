import sys
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
ShopSim - подготовка текстур.

Фото-текстуры (CC0, свободная лицензия):
  * Poly Haven  https://polyhaven.com   (асфальт, кирпич, бетон, металл, кора...)
  * ambientCG   https://ambientcg.com   (трава, листья, хвоя)
Фасады домов (панель / кирпич / общественные / коммерческие) собираются из этих фото-основ:
на стену накладываются окна, лоджии, швы панелей. Одна плитка = 4 секции x 4 этажа,
секция 3.2 м, этаж 3.0 м - игра кладёт её на стены ровно по этажам.

Запуск:  python3 tools/make_textures.py
"""
import os, io, json, math, zipfile, urllib.request, random
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageEnhance, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, ".cache", "tex_src")
OUT = os.path.join(HERE, "..", "assets", "textures")
os.makedirs(SRC, exist_ok=True)
os.makedirs(OUT, exist_ok=True)
UA = {"User-Agent": "Mozilla/5.0 ShopSim/0.1"}

POLYHAVEN = ["asphalt_02", "asphalt_04", "concrete_pavement", "concrete_pavers", "brown_mud_leaves_01", "park_dirt",
             "concrete_wall_008", "concrete_floor_02", "red_brick_03", "yellow_brick", "plastered_wall_02", "plaster_grey_04",
             "bitumen", "corrugated_iron", "box_profile_metal_sheet", "green_metal_rust", "blue_metal_plate",
             "painted_metal_shutter", "rusty_painted_metal", "bark_brown_02", "brown_planks_05", "green_rough_planks",
             "playground_sand", "rubberized_track", "leafy_grass"]
AMBIENTCG = ["Grass004", "LeafSet024", "LeafSet019"]


def fetch(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120).read()


def src_polyhaven(name):
    p = os.path.join(SRC, name + ".jpg")
    if not os.path.exists(p):
        d = json.loads(fetch("https://api.polyhaven.com/files/" + name))
        open(p, "wb").write(fetch(d["Diffuse"]["1k"]["jpg"]["url"]))
        print("  downloaded", name)
    return Image.open(p).convert("RGB")


def src_ambient(name, what="Color"):
    p = os.path.join(SRC, "%s_%s.jpg" % (name, what))
    if not os.path.exists(p):
        z = zipfile.ZipFile(io.BytesIO(fetch("https://ambientcg.com/get?file=%s_1K-JPG.zip" % name)))
        for n in z.namelist():
            for w in ("Color", "Opacity"):
                if n.endswith("_%s.jpg" % w):
                    open(os.path.join(SRC, "%s_%s.jpg" % (name, w)), "wb").write(z.read(n))
        print("  downloaded", name)
    return Image.open(p)


def save(im, name, q=88):
    p = os.path.join(OUT, name)
    if name.endswith(".png"):
        im.save(p, optimize=True)
    else:
        im.convert("RGB").save(p, quality=q)
    print("%-22s %4dx%-4d %5d KB" % (name, im.size[0], im.size[1], os.path.getsize(p) // 1024))


def adj(im, bright=1.0, sat=1.0, contrast=1.0, tint=None):
    im = ImageEnhance.Color(im).enhance(sat)
    im = ImageEnhance.Contrast(im).enhance(contrast)
    im = ImageEnhance.Brightness(im).enhance(bright)
    if tint:
        a = np.asarray(im).astype(np.float32)
        a *= np.array(tint, np.float32)
        im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    return im


def tile_to(im, size, tile_px):
    t = im.resize((tile_px, tile_px), Image.LANCZOS)
    o = Image.new("RGB", (size, size))
    for y in range(0, size, tile_px):
        for x in range(0, size, tile_px):
            o.paste(t, (x, y))
    return o


# ======================================================================= простые
def simple():
    P = src_polyhaven
    save(P("asphalt_02").resize((1024, 1024)), "asphalt.jpg")
    save(adj(P("asphalt_04"), 0.82, 0.8), "asphalt_yard.jpg")
    save(P("concrete_pavement"), "paving.jpg")
    save(P("concrete_pavers"), "pavers.jpg")
    save(adj(src_ambient("Grass004").convert("RGB"), 0.80, 0.85), "grass.jpg")
    # базовая земля района: вытоптанная трава + земля
    g = np.asarray(adj(src_ambient("Grass004").convert("RGB"), 0.70, 0.62)).astype(np.float32)
    m = np.asarray(adj(P("brown_mud_leaves_01"), 0.80, 0.8)).astype(np.float32)
    l = np.asarray(adj(P("leafy_grass"), 0.72, 0.8)).astype(np.float32)
    save(Image.fromarray((g * 0.45 + m * 0.30 + l * 0.25).astype(np.uint8)), "ground.jpg")
    save(adj(P("park_dirt"), 0.9, 0.7), "dirt.jpg")
    save(P("concrete_wall_008"), "concrete.jpg")
    save(adj(P("concrete_floor_02"), 0.95, 0.6), "concrete_dirty.jpg")
    save(adj(P("bitumen"), 1.3, 0.6, 0.55), "roof.jpg")
    save(P("red_brick_03"), "brick_red.jpg")
    save(adj(P("yellow_brick"), 1.18, 0.22, 0.9, (1.0, 0.99, 0.96)), "brick_white.jpg")
    save(P("plastered_wall_02"), "plaster.jpg")
    save(P("plaster_grey_04"), "plaster_grey.jpg")
    for n, o in (("corrugated_iron", "metal_gray"), ("box_profile_metal_sheet", "profnastil"), ("green_metal_rust", "metal_green"),
                 ("blue_metal_plate", "metal_blue"), ("painted_metal_shutter", "shutter"), ("rusty_painted_metal", "metal_rust"),
                 ("bark_brown_02", "bark"), ("brown_planks_05", "wood"), ("green_rough_planks", "wood_green"),
                 ("playground_sand", "sand"), ("rubberized_track", "rubber")):
        save(P(n).resize((512, 512), Image.LANCZOS), o + ".jpg")
    save(Image.new("RGB", (8, 8), (255, 255, 255)), "white.png")


# ======================================================================= фасады
S = 2048          # размер текстуры фасада
C = S // 4        # одна ячейка: секция 3.2 м x этаж 3.0 м
PXM = C / 3.2     # пикселей на метр по горизонтали
PYM = C / 3.0


def shade_rect(a, x0, y0, x1, y1, k):
    x0, y0, x1, y1 = [int(round(v)) for v in (x0, y0, x1, y1)]
    x0, y0 = max(0, x0), max(0, y0)
    a[y0:y1, x0:x1] *= k


MASK = None   # маска фасада: R - стекло, G - плотность шторы, B - рисунок шторы (складки / ламели)


def draw_glass(a, rnd, x0, y0, x1, y1, tint=(1, 1, 1), curtains=True):
    """стекло: отражение неба (светлее сверху). Шторы / тюль / жалюзи уходят в маску -
    игра рисует за стеклом комнату и накладывает шторы сама (ночью они светятся изнутри)."""
    x0, y0, x1, y1 = [int(round(v)) for v in (x0, y0, x1, y1)]
    x0, y0, x1, y1 = max(0, x0), max(0, y0), min(a.shape[1], x1), min(a.shape[0], y1)
    h, w = y1 - y0, x1 - x0
    if h <= 0 or w <= 0:
        return
    top = np.array([118, 138, 158], np.float32) * rnd.uniform(0.75, 1.1)
    bot = np.array([34, 44, 56], np.float32) * rnd.uniform(0.8, 1.25)
    t = np.linspace(0, 1, h)[:, None, None] ** 0.8
    g = top * (1 - t) + bot * t
    g = np.repeat(g, w, axis=1)
    # диагональный блик
    xx, yy = np.meshgrid(np.arange(w), np.arange(h))
    d = (xx + yy * 0.7 + rnd.uniform(0, 200)) % 260
    g += ((d < 40) * 9.0)[:, :, None]
    g *= np.array(tint, np.float32)
    m = np.zeros((h, w, 3), np.uint8)
    m[..., 0] = 255
    if curtains:
        r = rnd.random()
        if r < 0.50:      # шторы по бокам
            cw = max(2, int(w * rnd.uniform(0.15, 0.42)))
            al = int(255 * rnd.uniform(0.80, 0.97))
            fold = (135 + 120 * (0.5 + 0.5 * np.sin(np.arange(cw) * 0.55))).astype(np.uint8)[None, :]
            if rnd.random() < 0.8:
                m[:, :cw, 1] = al; m[:, :cw, 2] = fold
            if rnd.random() < 0.6:
                m[:, w - cw:, 1] = al; m[:, w - cw:, 2] = fold[:, ::-1]
        elif r < 0.66:    # тюль во всё окно
            m[..., 1] = int(255 * rnd.uniform(0.30, 0.50)); m[..., 2] = 235
        elif r < 0.76:    # жалюзи
            hh = int(h * rnd.uniform(0.4, 1.0))
            st = (150 + 100 * ((np.arange(hh) % 9) < 6)).astype(np.uint8)[:, None]
            m[:hh, :, 1] = 225; m[:hh, :, 2] = st
    if MASK is not None:
        MASK[y0:y1, x0:x1] = m
    a[y0:y1, x0:x1] = g


def rect(a, x0, y0, x1, y1, col):
    x0, y0, x1, y1 = [int(round(v)) for v in (x0, y0, x1, y1)]
    a[max(0, y0):y1, max(0, x0):x1] = np.array(col, np.float32)
    if MASK is not None and a.shape[:2] == MASK.shape[:2]:
        MASK[max(0, y0):y1, max(0, x0):x1] = 0


def window(a, rnd, cx, top, w, h, frame=(232, 232, 228), panes="T", sill=True, lintel=None):
    """окно с откосами, рамой, подоконным отливом и потёками"""
    x0, x1, y0, y1 = cx - w / 2, cx + w / 2, top, top + h
    if lintel is not None:
        rect(a, x0 - 14, y0 - 30, x1 + 14, y0 - 8, lintel)
    shade_rect(a, x0 - 9, y0 - 9, x1 + 9, y1 + 9, 0.62)        # откос (тень проёма)
    shade_rect(a, x0 - 9, y0 - 9, x1 + 9, y0 - 3, 0.75)
    rect(a, x0, y0, x1, y1, frame)
    f = 9
    if panes == "T":      # советская: створка + форточка
        mx = x0 + w * rnd.choice([0.38, 0.62, 0.5])
        draw_glass(a, rnd, x0 + f, y0 + f, mx - f / 2, y1 - f)
        draw_glass(a, rnd, mx + f / 2, y0 + f, x1 - f, y1 - f)
        if rnd.random() < 0.5:
            yy = y0 + h * 0.3
            rect(a, mx + f / 2, yy - 4, x1 - f, yy + 4, frame)
    elif panes == "3":
        for k in range(3):
            draw_glass(a, rnd, x0 + f + (w - f) * k / 3, y0 + f, x0 + (w - f) * (k + 1) / 3, y1 - f)
    elif panes == "2":
        draw_glass(a, rnd, x0 + f, y0 + f, x0 + w / 2 - f / 2, y1 - f)
        draw_glass(a, rnd, x0 + w / 2 + f / 2, y0 + f, x1 - f, y1 - f)
    else:
        draw_glass(a, rnd, x0 + f, y0 + f, x1 - f, y1 - f)
    if sill:
        rect(a, x0 - 12, y1, x1 + 12, y1 + 9, (196, 198, 200))
        shade_rect(a, x0 - 12, y1 + 9, x1 + 12, y1 + 16, 0.72)
        # потёки под окном
        n = int(w)
        for i in range(0, n, 3):
            if rnd.random() < 0.35:
                ln = rnd.uniform(15, 110)
                xx = int(x0 + i)
                for yy in range(int(y1 + 16), int(min(y1 + 16 + ln, a.shape[0]))):
                    a[yy, xx:xx + 3] *= 1 - 0.10 * (1 - (yy - y1 - 16) / ln)


def loggia(a, rnd, cx, cy0, w, glass_top, glass_h, par_h, par_col, frame=(225, 225, 222), glazed=True):
    """застеклённая лоджия: остекление + экран ограждения"""
    x0, x1 = cx - w / 2, cx + w / 2
    y0 = cy0 + glass_top
    y1 = y0 + glass_h
    y2 = y1 + par_h
    shade_rect(a, x0 - 10, y0 - 12, x1 + 10, y2 + 10, 0.6)
    if glazed:
        rect(a, x0, y0, x1, y1, frame)
        n = rnd.choice([4, 5, 6])
        f = 8
        for k in range(n):
            draw_glass(a, rnd, x0 + f + (w - f) * k / n, y0 + f, x0 + (w - f) * (k + 1) / n, y1 - f, curtains=rnd.random() < 0.5)
    else:
        rect(a, x0, y0, x1, y1, (38, 40, 44))
        # бельё / окно в глубине
        draw_glass(a, rnd, x0 + w * 0.15, y0 + 20, x0 + w * 0.55, y1, curtains=True)
    # экран
    pc = np.array(par_col, np.float32) * rnd.uniform(0.9, 1.05)
    rect(a, x0, y1, x1, y2, pc)
    for xx in range(int(x0), int(x1), 14):       # профиль
        shade_rect(a, xx, y1, xx + 3, y2, 0.86)
    shade_rect(a, x0, y1, x1, y1 + 5, 1.12)
    shade_rect(a, x0, y2 - 6, x1, y2, 0.7)
    shade_rect(a, x0 - 10, y2, x1 + 10, y2 + 12, 0.7)   # тень от плиты


def conditioner(a, rnd, x, y):
    rect(a, x, y, x + 62, y + 44, (222, 222, 218))
    shade_rect(a, x, y + 38, x + 62, y + 44, 0.8)
    yy, xx = np.ogrid[0:44, 0:62]
    m = ((xx - 40) ** 2 + (yy - 21) ** 2) < 15 ** 2
    sub = a[int(y):int(y) + 44, int(x):int(x) + 62]
    sub[m[:sub.shape[0], :sub.shape[1]]] *= 0.72
    shade_rect(a, x, y + 44, x + 62, y + 52, 0.75)


def seams(a, every_x=C, every_y=C, dark=0.62):
    for x in range(0, S, every_x):
        shade_rect(a, x - 3, 0, x + 3, S, dark)
        shade_rect(a, x + 3, 0, x + 5, S, 1.06)
    for y in range(0, S, every_y):
        shade_rect(a, 0, y - 3, S, y + 3, dark)
        shade_rect(a, 0, y + 3, S, y + 5, 1.06)


def grime(a, rnd, strength=0.10):
    """крупные неровности тона, чтобы плитка не выглядела стерильной (бесшовно)"""
    n = np.zeros((S, S), np.float32)
    yy, xx = np.meshgrid(np.arange(S), np.arange(S), indexing="ij")
    for k in range(7):
        fx, fy = rnd.choice([1, 2, 3, 4]), rnd.choice([1, 2, 3])
        n += np.sin(xx * 2 * math.pi * fx / S + rnd.uniform(0, 6.28)) * np.sin(yy * 2 * math.pi * fy / S + rnd.uniform(0, 6.28))
    n /= 7
    a *= (1 + n * strength)[:, :, None]


def start_facade():
    global MASK
    MASK = np.zeros((S, S, 3), np.uint8)


def finish(a, name):
    global MASK
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    save(im, name, 90)
    if MASK is not None:
        save(Image.fromarray(MASK), name.replace(".jpg", "_mask.png"))
    MASK = None


def facade_panel():
    """панельная 9-этажка: швы панелей, окна, столбец лоджий"""
    start_facade()
    rnd = random.Random(1)
    base = adj(src_polyhaven("concrete_wall_008"), 1.04, 0.5)
    a = np.asarray(tile_to(base, S, 1024)).astype(np.float32)
    grime(a, rnd, 0.07)
    seams(a)
    for r in range(4):
        for c in range(4):
            x, y = c * C, r * C
            if c == 1:
                loggia(a, rnd, x + C / 2, y, C - 70, 70, 215, 150, (150, 170, 186), glazed=rnd.random() < 0.85)
            else:
                w = 1.5 * PXM if c != 3 else 1.25 * PXM
                window(a, rnd, x + C / 2, y + 0.62 * PYM, w, 1.45 * PYM,
                       frame=(232, 232, 228) if rnd.random() < 0.8 else (120, 96, 78), panes="T")
                if rnd.random() < 0.16:
                    conditioner(a, rnd, x + C / 2 - w / 2 - 20 + rnd.uniform(0, 30), y + 0.62 * PYM + 1.45 * PYM + 30)
    finish(a, "facade_panel.jpg")


def facade_brick(src, out, seed, sat=1.0, bright=1.0, tint=None, par=(170, 172, 168), lintel=(200, 198, 190)):
    """кирпичная 5-этажка (хрущёвка): окна с перемычками, балконы"""
    start_facade()
    rnd = random.Random(seed)
    base = adj(src_polyhaven(src), bright, sat, 1.0, tint)
    a = np.asarray(tile_to(base, S, 256)).astype(np.float32)
    grime(a, rnd, 0.10)
    for r in range(4):
        for c in range(4):
            x, y = c * C, r * C
            if c == 2:
                # балкон: дверь + окно, ограждение
                loggia(a, rnd, x + C / 2, y, C - 90, 78, 208, 150, par, glazed=rnd.random() < 0.6)
            else:
                w = 1.4 * PXM
                window(a, rnd, x + C / 2, y + 0.66 * PYM, w, 1.42 * PYM,
                       frame=(230, 230, 226) if rnd.random() < 0.7 else (112, 90, 74), panes="T", lintel=lintel)
                if rnd.random() < 0.12:
                    conditioner(a, rnd, x + C / 2 + w / 2 - 50, y + 0.66 * PYM + 1.42 * PYM + 26)
    # междуэтажные пояса
    for y in range(0, S, C):
        shade_rect(a, 0, y - 2, S, y + 2, 0.85)
    finish(a, out)


def facade_public():
    """школы, сады, больницы, административные: штукатурка, большие окна"""
    start_facade()
    rnd = random.Random(3)
    base = adj(src_polyhaven("plastered_wall_02"), 1.0, 0.8)
    a = np.asarray(tile_to(base, S, 1024)).astype(np.float32)
    grime(a, rnd, 0.08)
    for r in range(4):
        for c in range(4):
            x, y = c * C, r * C
            window(a, rnd, x + C / 2, y + 0.5 * PYM, 2.0 * PXM, 1.75 * PYM, panes="3")
    for y in range(0, S, C):
        shade_rect(a, 0, y - 5, S, y + 5, 0.84)
        shade_rect(a, 0, y + 5, S, y + 8, 1.05)
    finish(a, "facade_public.jpg")


def facade_commercial():
    """магазины, офисы: витражное остекление, пояса из панелей"""
    start_facade()
    rnd = random.Random(4)
    base = adj(src_polyhaven("plaster_grey_04"), 1.05, 0.5)
    a = np.asarray(tile_to(base, S, 1024)).astype(np.float32)
    grime(a, rnd, 0.05)
    seams(a, C // 2, C, 0.8)
    for r in range(4):
        for c in range(4):
            x, y = c * C, r * C
            x0, x1, y0, y1 = x + 26, x + C - 26, y + 0.28 * PYM, y + 2.55 * PYM
            shade_rect(a, x0 - 8, y0 - 8, x1 + 8, y1 + 8, 0.6)
            rect(a, x0, y0, x1, y1, (70, 74, 80))
            for k in range(2):
                draw_glass(a, rnd, x0 + 8 + (x1 - x0 - 8) * k / 2, y0 + 8, x0 + (x1 - x0 - 8) * (k + 1) / 2, y1 - 8,
                           tint=(0.86, 1.0, 1.12), curtains=False)
    finish(a, "facade_commercial.jpg")


def facade_modern():
    """новая высотка: светлая штукатурка, цветные вставки, пластиковые окна, остеклённые балконы"""
    start_facade()
    rnd = random.Random(5)
    base = adj(src_polyhaven("plastered_wall_02"), 1.06, 0.4)
    a = np.asarray(tile_to(base, S, 1024)).astype(np.float32)
    grime(a, rnd, 0.04)
    # цветная вертикальная вставка за балконами
    a[:, C * 1 + 20:C * 2 - 20] *= np.array([1.0, 0.72, 0.52], np.float32)
    for r in range(4):
        for c in range(4):
            x, y = c * C, r * C
            if c == 1:
                loggia(a, rnd, x + C / 2, y, C - 80, 60, 250, 140, (236, 236, 232), glazed=True)
            else:
                window(a, rnd, x + C / 2, y + 0.6 * PYM, 1.55 * PXM, 1.5 * PYM, panes="2")
                if rnd.random() < 0.25:
                    conditioner(a, rnd, x + C / 2 - 31, y + 0.6 * PYM + 1.5 * PYM + 28)
    for y in range(0, S, C):
        shade_rect(a, 0, y - 2, S, y + 2, 0.9)
    finish(a, "facade_modern.jpg")


# ======================================================================= листва
def facade_pavilion():
    """киоски, павильоны, магазины из сэндвич-панелей: витрины, глухие панели, пояс под вывеску"""
    start_facade()
    rnd = random.Random(8)
    base = adj(src_polyhaven("plaster_grey_04"), 1.22, 0.25, 0.55)
    a = np.asarray(tile_to(base, S, 1024)).astype(np.float32)
    grime(a, rnd, 0.03)
    step = int(1.07 * PXM)
    for x in range(0, S, step):                       # стыки панелей
        shade_rect(a, x - 2, 0, x + 2, S, 0.80)
        shade_rect(a, x + 2, 0, x + 4, S, 1.05)
    for r in range(4):
        y = r * C
        rect(a, 0, y, S, y + 0.52 * PYM, np.array([74, 80, 90]) * rnd.uniform(0.9, 1.1))      # пояс под вывеску
        shade_rect(a, 0, y + 0.52 * PYM, S, y + 0.52 * PYM + 8, 0.7)
        shade_rect(a, 0, y + C - 0.22 * PYM, S, y + C, 0.78)                                   # цоколь
        for c in range(4):
            x = c * C
            if c <= 1:        # витрина во всю секцию
                x0, x1, y0, y1 = x + 14, x + C - 14, y + 0.62 * PYM, y + 2.72 * PYM
                rect(a, x0, y0, x1, y1, (58, 62, 68))
                n = 2 if c == 0 else 3
                for k in range(n):
                    draw_glass(a, rnd, x0 + 9 + (x1 - x0 - 9) * k / n, y0 + 9, x0 + (x1 - x0 - 9) * (k + 1) / n, y1 - 9,
                               tint=(0.9, 1.0, 1.08), curtains=False)
            elif c == 2:      # панель с окном
                window(a, rnd, x + C / 2, y + 0.95 * PYM, 1.5 * PXM, 1.25 * PYM, frame=(70, 74, 80), panes="2", sill=False)
    finish(a, "facade_pavilion.jpg")


# ======================================================================= комнаты за окнами
RT = 256          # сторона одной плитки комнаты


def _wall(base, tint, bright=1.0):
    a = np.asarray(base.resize((RT, RT), Image.LANCZOS)).astype(np.float32)
    a = a / max(a.mean(), 1) * 200 * bright
    return np.clip(a * np.array(tint, np.float32), 0, 255)


def _img(a):
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert("RGBA")


def _box(d, x0, y0, x1, y1, col, edge=0.72, shadow=True):
    """предмет мебели: прямоугольник с тёмным кантом и тенью на стене"""
    if shadow:
        d.rectangle([x0 + 4, y0 + 5, x1 + 6, y1], fill=(0, 0, 0, 70))
    d.rectangle([x0, y0, x1, y1], fill=tuple(int(c) for c in col) + (255,), outline=tuple(int(c * edge) for c in col) + (255,))


def _books(d, rnd, x0, y0, x1, y1, pal):
    x = x0 + 1
    while x < x1 - 2:
        w = rnd.randint(2, 5)
        h = rnd.uniform(0.6, 1.0) * (y1 - y0)
        d.rectangle([x, y1 - h, min(x + w, x1 - 1), y1], fill=rnd.choice(pal) + (255,))
        x += w + rnd.choice([0, 0, 1])


def _shelves(d, rnd, x0, y0, x1, y1, rows, frame, pal, fill=0.85):
    _box(d, x0, y0, x1, y1, frame)
    hh = (y1 - y0) / rows
    for r in range(rows):
        ya, yb = y0 + r * hh + 3, y0 + (r + 1) * hh - 1
        d.rectangle([x0 + 2, ya - 1, x1 - 2, yb], fill=tuple(int(c * 0.45) for c in frame) + (255,))
        if rnd.random() < fill:
            _books(d, rnd, x0 + 3, ya + 1, x1 - 3, yb, pal)


def rooms():
    """атлас 'комнат за окнами': 8 вариантов x 6 плиток (задняя стена, левая, правая, пол, потолок, мебель посреди комнаты).
    Игра по лучу взгляда находит, в какую стену воображаемой комнаты он попал, и берёт цвет отсюда."""
    P = src_polyhaven
    rnd = random.Random(11)
    plaster, lam, parq = P("plastered_wall_04"), P("laminate_floor_02"), P("rectangular_parquet")
    tiles, lino, ceil_src = P("interior_tiles"), P("linoleum_brown"), P("ceiling_interior")
    BOOKS = [(150, 60, 50), (60, 90, 140), (200, 170, 90), (70, 120, 80), (120, 80, 130), (210, 200, 185), (90, 60, 40)]
    GOODS = [(220, 60, 50), (240, 190, 40), (60, 140, 220), (70, 180, 90), (240, 240, 235), (250, 130, 40), (150, 80, 180), (40, 60, 120)]
    M = RT / 3.2      # пикселей на метр
    H = RT            # высота комнаты 3 м = RT

    def Y(m):         # высота над полом -> y в плитке
        return H - m * (RT / 3.0)

    variants = []
    # tint стен, пол, тип
    spec = [
        ("living", (1.00, 0.93, 0.80), parq), ("kitchen", (0.86, 0.97, 0.86), tiles), ("bedroom", (0.84, 0.90, 1.00), lam),
        ("study", (1.00, 0.96, 0.78), lino), ("plain", (0.98, 0.95, 0.92), lam),
        ("shop", (1.0, 1.0, 1.0), tiles), ("office", (0.95, 0.97, 1.0), lino), ("boutique", (1.0, 0.95, 0.9), lam),
    ]
    for kind, tint, floor_src in spec:
        back, left, right = _img(_wall(plaster, tint)), _img(_wall(plaster, tint, 0.92)), _img(_wall(plaster, tint, 0.92))
        fl = np.asarray(floor_src.resize((RT, RT), Image.LANCZOS)).astype(np.float32)
        floor = _img(fl / max(fl.mean(), 1) * (150 if kind != "shop" else 185))
        cl = np.asarray(ceil_src.resize((RT, RT), Image.LANCZOS)).astype(np.float32)
        ceil = _img(cl / max(cl.mean(), 1) * 225)
        mid = Image.new("RGBA", (RT, RT), (0, 0, 0, 0))
        db, dl, dr, dm, dc, dfl = [ImageDraw.Draw(i, "RGBA") for i in (back, left, right, mid, ceil, floor)]
        for d in (db, dl, dr):       # плинтус
            d.rectangle([0, Y(0.09), RT, RT], fill=(120, 95, 70, 255) if kind not in ("shop", "office") else (150, 150, 150, 255))
        commercial = kind in ("shop", "office", "boutique")
        if commercial:               # потолочные светильники-панели
            for cx in (64, 192):
                for cy in (56, 128, 200):
                    dc.rectangle([cx - 30, cy - 14, cx + 30, cy + 14], fill=(255, 255, 250, 255), outline=(190, 190, 190, 255))
        else:                        # люстра
            dc.ellipse([RT / 2 - 34, RT / 2 - 34, RT / 2 + 34, RT / 2 + 34], fill=(255, 244, 214, 90))
            dc.ellipse([RT / 2 - 16, RT / 2 - 16, RT / 2 + 16, RT / 2 + 16], fill=(255, 250, 235, 255), outline=(200, 190, 160, 255))
        wood = rnd.choice([(120, 78, 48), (96, 62, 40), (150, 110, 70), (170, 140, 100)])
        if kind == "living":
            _shelves(db, rnd, 0.25 * M, Y(2.1), 2.2 * M, Y(0.0), 4, wood, BOOKS, 0.8)                 # стенка
            db.rectangle([0.75 * M, Y(1.45), 1.7 * M, Y(0.85)], fill=(18, 20, 24, 255), outline=(60, 60, 60, 255))   # телевизор
            db.rectangle([0.80 * M, Y(1.40), 1.65 * M, Y(0.90)], fill=(50, 70, 110, 255))
            _box(db, 2.45 * M, Y(2.0), 3.0 * M, Y(1.3), (215, 190, 150))                              # картина
            db.rectangle([2.5 * M, Y(1.95), 2.95 * M, Y(1.35)], fill=(90, 130, 110, 255))
            _box(dl, 0.6 * M, Y(1.9), 1.5 * M, Y(1.2), (200, 180, 140)); dl.rectangle([0.66 * M, Y(1.84), 1.44 * M, Y(1.26)], fill=(150, 110, 90, 255))
            _box(dr, 1.6 * M, Y(2.05), 2.5 * M, Y(0.0), (225, 215, 200))                              # дверь
            _box(dm, 0.5 * M, Y(0.85), 2.4 * M, Y(0.0), rnd.choice([(120, 70, 60), (70, 90, 110), (110, 110, 90)]), shadow=False)   # диван
            dm.rectangle([0.5 * M, Y(0.45), 2.4 * M, Y(0.38)], fill=(40, 30, 30, 255))
            dm.line([2.85 * M, Y(0.0), 2.85 * M, Y(1.5)], fill=(40, 40, 40, 255), width=2)            # торшер
            dm.polygon([(2.65 * M, Y(1.5)), (3.05 * M, Y(1.5)), (2.95 * M, Y(1.85)), (2.75 * M, Y(1.85))], fill=(235, 215, 170, 255))
            dfl.rectangle([50, 60, 206, 190], fill=(130, 60, 50, 230), outline=(200, 170, 120, 255), width=3)       # ковёр
        elif kind == "kitchen":
            _box(db, 0.1 * M, Y(2.3), 2.3 * M, Y(1.6), (235, 232, 222))                               # верхние шкафы
            for k in range(1, 4):
                db.line([0.1 * M + k * 0.55 * M, Y(2.3), 0.1 * M + k * 0.55 * M, Y(1.6)], fill=(170, 165, 150, 255))
            db.rectangle([0.1 * M, Y(1.6), 2.3 * M, Y(0.9)], fill=(205, 225, 230, 255))               # фартук
            for k in range(0, int(2.2 * M), 8):
                db.line([0.1 * M + k, Y(1.6), 0.1 * M + k, Y(0.9)], fill=(180, 200, 205, 255))
            _box(db, 0.1 * M, Y(0.9), 2.3 * M, Y(0.0), (228, 224, 212))                               # нижние
            db.rectangle([0.1 * M, Y(0.93), 2.3 * M, Y(0.87)], fill=(90, 80, 70, 255))
            _box(db, 2.4 * M, Y(1.85), 3.1 * M, Y(0.0), (238, 238, 236))                              # холодильник
            db.line([2.4 * M, Y(1.2), 3.1 * M, Y(1.2)], fill=(170, 170, 170, 255))
            _box(dl, 1.2 * M, Y(2.0), 1.9 * M, Y(1.5), (240, 235, 225))
            _box(dm, 0.9 * M, Y(0.76), 2.3 * M, Y(0.70), (190, 150, 100), shadow=False)               # стол
            for x in (1.0, 2.15):
                dm.rectangle([x * M, Y(0.70), x * M + 4, Y(0.0)], fill=(150, 110, 70, 255))
            for x in (0.45, 2.45):                                                                    # стулья
                dm.rectangle([x * M, Y(0.95), x * M + 5, Y(0.0)], fill=(110, 80, 55, 255))
                dm.rectangle([x * M - 10 if x > 1 else x * M, Y(0.48), x * M + 26 if x < 1 else x * M + 5, Y(0.43)], fill=(110, 80, 55, 255))
            dm.line([1.6 * M, 0, 1.6 * M, Y(2.2)], fill=(60, 60, 60, 255))
            dm.pieslice([1.35 * M, Y(2.35), 1.85 * M, Y(1.85)], 180, 360, fill=(240, 200, 120, 255))  # абажур
        elif kind == "bedroom":
            db.rectangle([0.5 * M, Y(2.3), 2.1 * M, Y(0.9)], fill=(140, 50, 45, 255), outline=(90, 30, 30, 255))    # ковёр на стене
            for k in range(6):
                db.rectangle([0.6 * M + k * 6, Y(2.2) + k * 6, 2.0 * M - k * 6, Y(1.0) - k * 6], outline=rnd.choice([(210, 170, 90, 255), (60, 40, 70, 255), (190, 90, 60, 255)]))
            _box(db, 2.3 * M, Y(2.2), 3.15 * M, Y(0.0), wood)                                         # шкаф
            db.line([2.72 * M, Y(2.2), 2.72 * M, Y(0.0)], fill=(50, 30, 20, 255))
            _box(dr, 0.8 * M, Y(2.05), 1.7 * M, Y(0.0), (225, 215, 200))
            _box(dm, 0.3 * M, Y(0.55), 2.5 * M, Y(0.0), (225, 220, 210), shadow=False)                # кровать
            dm.rectangle([0.3 * M, Y(0.55), 2.5 * M, Y(0.32)], fill=rnd.choice([(170, 190, 215, 255), (200, 170, 150, 255)]))
            dm.rectangle([0.3 * M, Y(0.95), 0.42 * M, Y(0.0)], fill=tuple(wood) + (255,))
            dm.ellipse([0.5 * M, Y(0.72), 1.1 * M, Y(0.5)], fill=(245, 245, 240, 255))
        elif kind == "study":
            _shelves(db, rnd, 1.7 * M, Y(2.2), 3.1 * M, Y(0.0), 5, wood, BOOKS, 0.9)
            _box(db, 0.2 * M, Y(2.0), 1.4 * M, Y(1.25), (60, 100, 80))                                # карта / постер
            db.rectangle([0.26 * M, Y(1.94), 1.34 * M, Y(1.31)], fill=(170, 200, 190, 255))
            _box(dl, 0.9 * M, Y(2.05), 1.8 * M, Y(0.0), (225, 215, 200))
            _box(dm, 0.5 * M, Y(0.78), 2.0 * M, Y(0.72), (170, 130, 90), shadow=False)                # письменный стол
            dm.rectangle([0.55 * M, Y(0.72), 0.95 * M, Y(0.0)], fill=(150, 112, 76, 255))
            dm.rectangle([1.9 * M, Y(0.72), 1.96 * M, Y(0.0)], fill=(150, 112, 76, 255))
            dm.rectangle([1.0 * M, Y(1.25), 1.6 * M, Y(0.85)], fill=(25, 25, 30, 255))                # монитор
            dm.rectangle([1.04 * M, Y(1.21), 1.56 * M, Y(0.89)], fill=(120, 160, 210, 255))
            dm.ellipse([2.5 * M, Y(0.75), 2.95 * M, Y(0.35)], fill=(60, 120, 60, 255))                # цветок
            dm.rectangle([2.62 * M, Y(0.35), 2.84 * M, Y(0.0)], fill=(150, 90, 60, 255))
        elif kind == "plain":
            _box(db, 0.3 * M, Y(0.9), 1.5 * M, Y(0.0), wood)                                          # комод
            _box(db, 0.5 * M, Y(1.9), 1.3 * M, Y(1.2), (220, 210, 190)); db.ellipse([0.6 * M, Y(1.8), 1.2 * M, Y(1.3)], fill=(200, 215, 225, 255))
            _box(db, 2.1 * M, Y(2.05), 3.0 * M, Y(0.0), (225, 215, 200))
            _box(dm, 1.9 * M, Y(0.95), 2.9 * M, Y(0.0), rnd.choice([(90, 110, 90), (130, 90, 70)]), shadow=False)   # кресло
            dm.ellipse([0.4 * M, Y(1.35), 1.0 * M, Y(0.7)], fill=(50, 110, 55, 255)); dm.rectangle([0.62 * M, Y(0.7), 0.78 * M, Y(0.0)], fill=(140, 90, 60, 255))
        elif kind == "shop":
            for d in (db, dl, dr):
                _shelves(d, rnd, 0.05 * M, Y(2.1), 3.15 * M, Y(0.08), 5, (232, 232, 228), GOODS, 1.0)
            db.rectangle([0.05 * M, Y(2.45), 3.15 * M, Y(2.15)], fill=rnd.choice([(200, 40, 40, 255), (30, 130, 70, 255), (30, 90, 180, 255)]))
            _shelves(dm, rnd, 0.3 * M, Y(1.45), 2.0 * M, Y(0.05), 4, (225, 225, 220), GOODS, 1.0)     # островной стеллаж
            _box(dm, 2.3 * M, Y(0.95), 3.1 * M, Y(0.0), (70, 80, 95), shadow=False)                   # касса
            dm.rectangle([2.45 * M, Y(1.25), 2.8 * M, Y(0.95)], fill=(30, 30, 34, 255))
        elif kind == "office":
            _box(db, 0.3 * M, Y(2.1), 1.7 * M, Y(1.2), (245, 245, 245)); db.line([0.5 * M, Y(1.8), 1.3 * M, Y(1.6)], fill=(40, 90, 200, 255), width=2)   # доска
            _shelves(db, rnd, 2.1 * M, Y(2.0), 3.1 * M, Y(0.0), 5, (190, 195, 200), [(70, 80, 100), (200, 200, 205), (40, 60, 120), (180, 60, 50)], 0.9)
            _box(dl, 1.0 * M, Y(2.05), 1.9 * M, Y(0.0), (215, 215, 215))
            for x in (0.3, 1.8):
                _box(dm, x * M, Y(0.76), (x + 1.2) * M, Y(0.70), (215, 205, 190), shadow=False)
                dm.rectangle([x * M + 3, Y(0.70), x * M + 8, Y(0.0)], fill=(120, 120, 125, 255)); dm.rectangle([(x + 1.2) * M - 8, Y(0.70), (x + 1.2) * M - 3, Y(0.0)], fill=(120, 120, 125, 255))
                dm.rectangle([(x + 0.35) * M, Y(1.2), (x + 0.9) * M, Y(0.85)], fill=(22, 22, 26, 255)); dm.rectangle([(x + 0.39) * M, Y(1.16), (x + 0.86) * M, Y(0.89)], fill=(170, 200, 235, 255))
        elif kind == "boutique":
            db.rectangle([0.2 * M, Y(1.75), 3.0 * M, Y(1.70)], fill=(190, 190, 195, 255))             # штанга с одеждой
            x = 0.25 * M
            while x < 2.95 * M:
                w = rnd.randint(7, 12)
                db.polygon([(x, Y(1.68)), (x + w, Y(1.68)), (x + w + 2, Y(rnd.uniform(0.7, 1.0))), (x - 2, Y(rnd.uniform(0.7, 1.0)))], fill=rnd.choice(GOODS) + (255,))
                x += w + 2
            _box(db, 0.2 * M, Y(0.45), 3.0 * M, Y(0.0), (235, 230, 222))
            _box(dl, 0.8 * M, Y(2.0), 1.6 * M, Y(0.2), (200, 215, 225)); _box(dr, 0.9 * M, Y(2.05), 1.8 * M, Y(0.0), (225, 215, 200))
            for x in (0.7, 1.6, 2.5):                                                                  # манекены
                dm.ellipse([x * M - 5, Y(1.78), x * M + 5, Y(1.62)], fill=(225, 205, 190, 255))
                dm.polygon([(x * M - 14, Y(1.58)), (x * M + 14, Y(1.58)), (x * M + 11, Y(0.75)), (x * M - 11, Y(0.75))], fill=rnd.choice(GOODS) + (255,))
                dm.rectangle([x * M - 8, Y(0.75), x * M + 8, Y(0.05)], fill=(50, 55, 70, 255))
        # затемнение углов (имитация рассеянного света)
        row = []
        for im in (back, left, right, floor, ceil):
            arr = np.asarray(im).astype(np.float32)
            yy, xx = np.mgrid[0:RT, 0:RT] / (RT - 1.0)
            v = 1.0 - 0.30 * (np.abs(xx - 0.5) * 2) ** 2.2 - 0.25 * (np.abs(yy - 0.5) * 2) ** 2.2
            arr[..., :3] *= v[..., None]
            arr[..., 3] = 255
            row.append(Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.5)))
        row.append(mid.filter(ImageFilter.GaussianBlur(0.4)))
        variants.append(row)
    atlas = Image.new("RGBA", (RT * 6, RT * len(variants)))
    for r, row in enumerate(variants):
        for c, im in enumerate(row):
            atlas.paste(im, (c * RT, r * RT))
    save(atlas, "rooms.png")


def soften(img, k_low, k_high, target):
    """ослабить крупные (k_low) и мелкие (k_high) перепады яркости; target - средний цвет результата"""
    a = np.asarray(img.convert("RGB")).astype(np.float32)
    low = np.asarray(img.convert("RGB").filter(ImageFilter.GaussianBlur(24))).astype(np.float32)
    mean = a.reshape(-1, 3).mean(0)
    tgt = np.array(target, np.float32) if target is not None else mean
    out = tgt + (low - mean) * k_low + (a - low) * k_high
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))


def interior_finish():
    """отделка помещений игрока"""
    P = src_polyhaven
    save(P("floor_tiles_06").resize((1024, 1024), Image.LANCZOS), "int_floor.jpg")
    # стены и потолок: убираем крупные пятна, оставляем мелкую фактуру (иначе в комнате видно повторы)
    save(soften(adj(P("white_plaster_02"), 1.05, 0.6).resize((512, 512), Image.LANCZOS), 0.12, 0.55, (236, 233, 226)), "int_wall.jpg")
    save(soften(adj(P("ceiling_interior"), 1.08, 0.7).resize((512, 512), Image.LANCZOS), 0.35, 0.8, None), "int_ceiling.jpg")
    save(adj(P("smooth_concrete_floor"), 1.0, 0.7).resize((512, 512), Image.LANCZOS), "int_concrete.jpg")
    save(P("laminate_floor_02").resize((512, 512), Image.LANCZOS), "int_wood.jpg")


def bleed(rgb, alpha, iters=24):
    """растягиваем цвет на прозрачные пиксели, чтобы не было тёмной каймы на мипмапах"""
    rgb = rgb.astype(np.float32)
    w = (alpha > 0.5).astype(np.float32)
    for _ in range(iters):
        im = Image.fromarray(np.clip(rgb * w[:, :, None], 0, 255).astype(np.uint8)).filter(ImageFilter.BoxBlur(3))
        ww = Image.fromarray((w * 255).astype(np.uint8)).filter(ImageFilter.BoxBlur(3))
        b = np.asarray(im).astype(np.float32)
        bw = np.asarray(ww).astype(np.float32) / 255
        ok = bw > 0.02
        new = np.where(ok[:, :, None], b / np.maximum(bw, 0.02)[:, :, None], rgb)
        rgb = np.where((w > 0.5)[:, :, None], rgb, new)
        w = np.maximum(w, ok.astype(np.float32))
    return np.clip(rgb, 0, 255).astype(np.uint8)


def leaves():
    rnd = random.Random(7)
    col = src_ambient("LeafSet024", "Color").convert("RGB")
    opa = src_ambient("LeafSet024", "Opacity").convert("L")
    Wd = col.size[0]
    cell = Wd / 3.0
    leaf = []
    for r in range(3):
        for c in range(3):
            bx = (int(c * cell), int(r * cell), int((c + 1) * cell), int((r + 1) * cell))
            l = col.crop(bx).convert("RGBA")
            l.putalpha(opa.crop(bx))
            leaf.append(l)
    N = 512
    canvas = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    d = ImageDraw.Draw(canvas)
    # веточки
    for i in range(16):
        ang = rnd.uniform(0, 6.28)
        r1 = rnd.uniform(120, 235)
        d.line([(N / 2, N / 2), (N / 2 + math.cos(ang) * r1, N / 2 + math.sin(ang) * r1)], fill=(52, 40, 28, 255), width=rnd.choice([2, 3, 4]))
    items = []
    for i in range(210):
        ang = rnd.uniform(0, 6.28)
        rr = abs(rnd.gauss(0, 1)) * 105 + rnd.uniform(0, 50)
        if rr > 238:
            continue
        items.append((rnd.random(), ang, rr))
    for (zz, ang, rr) in sorted(items):
        l = rnd.choice(leaf)
        s = rnd.uniform(52, 92)
        b = 0.42 + 0.5 * zz
        l2 = l.resize((int(s), int(s)), Image.LANCZOS)
        rgb = np.asarray(l2).astype(np.float32)
        rgb[:, :, 0] *= b * rnd.uniform(0.62, 0.9)
        rgb[:, :, 1] *= b * rnd.uniform(0.80, 0.95)
        rgb[:, :, 2] *= b * rnd.uniform(0.45, 0.7)
        l2 = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGBA").rotate(math.degrees(-ang) + 90 + rnd.uniform(-50, 50), expand=True, resample=Image.BICUBIC)
        x = int(N / 2 + math.cos(ang) * rr - l2.size[0] / 2)
        y = int(N / 2 + math.sin(ang) * rr - l2.size[1] / 2)
        canvas.alpha_composite(l2, (max(0, min(N - l2.size[0], x)), max(0, min(N - l2.size[1], y))))
    a = np.asarray(canvas)
    alpha = a[:, :, 3].astype(np.float32) / 255
    rgb = bleed(a[:, :, :3], alpha)
    o = np.dstack([rgb, (np.clip((alpha - 0.3) * 4, 0, 1) * 255).astype(np.uint8)])
    save(Image.fromarray(o, "RGBA"), "leaves.png")
    print("   leaves coverage %.2f" % (o[:, :, 3] > 128).mean())


def spruce():
    col = src_ambient("LeafSet019", "Color").convert("RGB")
    opa = src_ambient("LeafSet019", "Opacity").convert("L")
    Wd, Hd = col.size
    bx = (int(Wd * 0.0), int(Hd * 0.69), int(Wd * 1.0), int(Hd * 1.0))
    c = adj(col.crop(bx), 0.62, 0.85).resize((512, 256), Image.LANCZOS)
    o = opa.crop(bx).resize((512, 256), Image.LANCZOS)
    alpha = np.asarray(o).astype(np.float32) / 255
    rgb = bleed(np.asarray(c), alpha)
    out = np.dstack([rgb, (np.clip((alpha - 0.2) * 3, 0, 1) * 255).astype(np.uint8)])
    save(Image.fromarray(out, "RGBA"), "spruce.png")


# ======================================================================= мелочи
def fences():
    # секционный забор из прутьев (школы, сады, дворы) - плитка 2.5 м x 2 м
    N = 256
    im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    colr = (58, 78, 60, 255)
    for x in range(0, N, 16):
        d.rectangle([x + 6, 10, x + 9, N - 1], fill=colr)
    d.rectangle([0, 34, N, 41], fill=colr)
    d.rectangle([0, N - 46, N, N - 39], fill=colr)
    d.rectangle([0, 0, 7, N], fill=(48, 62, 50, 255))
    d.rectangle([N - 8, 0, N, N], fill=(48, 62, 50, 255))
    a = np.asarray(im).copy()
    a[:, :, :3][a[:, :, 3] == 0] = (58, 78, 60)
    save(Image.fromarray(a, "RGBA"), "fence_bars.png")
    # сварная сетка для спортивных "коробок"
    im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    g = (120, 126, 128, 255)
    for i in range(-N, N * 2, 21):
        d.line([(i, 0), (i + N, N)], fill=g, width=2)
        d.line([(i, 0), (i - N, N)], fill=g, width=2)
    d.rectangle([0, 0, N, 7], fill=(70, 96, 120, 255))
    d.rectangle([0, N - 8, N, N], fill=(70, 96, 120, 255))
    d.rectangle([0, 0, 6, N], fill=(70, 96, 120, 255))
    d.rectangle([N - 7, 0, N, N], fill=(70, 96, 120, 255))
    a = np.asarray(im).copy()
    a[:, :, :3][a[:, :, 3] == 0] = (120, 126, 128)
    save(Image.fromarray(a, "RGBA"), "fence_mesh.png")


def door():
    rnd = random.Random(11)
    Wd, Hd = 256, 512
    base = src_polyhaven("painted_metal_shutter").resize((512, 512)).rotate(90).crop((0, 0, Wd, Hd))
    a = np.asarray(adj(base, 0.55, 0.3, 1.0, (1.05, 0.9, 0.8))).astype(np.float32)
    a = a * 0 + a.mean(axis=(0, 1)) * (0.92 + 0.08 * (a / a.mean()))     # почти гладкий металл
    shade_rect(a, 0, 0, Wd, 16, 0.5)
    shade_rect(a, 0, 0, 12, Hd, 0.5)
    shade_rect(a, Wd - 12, 0, Wd, Hd, 0.5)
    shade_rect(a, 26, 40, Wd - 26, 230, 0.88)
    shade_rect(a, 26, 262, Wd - 26, Hd - 30, 0.88)
    rect(a, Wd - 52, 250, Wd - 34, 300, (190, 190, 185))       # ручка
    rect(a, 22, 200, 50, 250, (60, 62, 66))                    # домофон
    rect(a, 28, 206, 44, 222, (120, 150, 130))
    finish_small(a, "door.jpg")


def finish_small(a, name):
    save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), name, 90)


def signs():
    # знак 5.19 "пешеходный переход"
    N = 128
    im = Image.new("RGB", (N, N), (30, 90, 190))
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, N - 1, N - 1], outline=(240, 240, 240), width=4)
    d.polygon([(N / 2, 14), (N - 14, N - 16), (14, N - 16)], fill=(245, 245, 245))
    # человечек
    d.ellipse([58, 44, 68, 54], fill=(20, 20, 20))
    d.line([(62, 54), (58, 78)], fill=(20, 20, 20), width=6)
    d.line([(58, 78), (46, 102)], fill=(20, 20, 20), width=5)
    d.line([(58, 78), (72, 102)], fill=(20, 20, 20), width=5)
    d.line([(61, 60), (76, 72)], fill=(20, 20, 20), width=4)
    d.line([(61, 60), (48, 70)], fill=(20, 20, 20), width=4)
    for x in range(36, 96, 14):
        d.rectangle([x, 104, x + 8, 108], fill=(20, 20, 20))
    save(im, "sign_cross.png")
    # мягкое пятно света (фонари ночью)
    N = 128
    yy, xx = np.mgrid[0:N, 0:N]
    r = np.hypot(xx - N / 2 + 0.5, yy - N / 2 + 0.5) / (N / 2)
    v = np.clip(1 - r, 0, 1) ** 2.0
    o = (np.dstack([v, v, v]) * 255).astype(np.uint8)
    save(Image.fromarray(o), "glow.png")


def facade_house():
    """частные дома: 4 ряда = 4 вида стен (кирпич, брус, сайдинг, белый кирпич); ячейка = 3,0 м x этаж 2,7 м.
    Столбцы: 0, 1, 3 - окно, 2 - глухая стена. Дерево берётся из готовой wood.jpg, чтобы ничего не качать лишнего."""
    start_facade()
    rnd = random.Random(31)
    a = np.zeros((S, S, 3), np.float32)
    brick = np.asarray(tile_to(adj(src_polyhaven("red_brick_03"), 1.0, 0.95), S, 256)).astype(np.float32)
    white = np.asarray(tile_to(adj(src_polyhaven("yellow_brick"), 1.2, 0.2, 1.0, (1.0, 0.99, 0.95)), S, 256)).astype(np.float32)
    wood = np.asarray(tile_to(adj(Image.open(os.path.join(OUT, "wood.jpg")).convert("RGB"), 0.92, 0.9), S, 512)).astype(np.float32)
    a[0:C] = brick[0:C]
    a[C:2 * C] = wood[0:C]
    a[3 * C:4 * C] = white[0:C]
    # сайдинг: светлая доска внахлёст
    sid = np.zeros((C, S, 3), np.float32) + np.array([226, 218, 196], np.float32)
    sid += np.random.RandomState(5).normal(0, 2.2, (C, S, 1)).astype(np.float32)
    a[2 * C:3 * C] = sid
    pym = C / 2.7
    for y in np.arange(2 * C, 3 * C, 0.19 * pym):
        shade_rect(a, 0, y, S, y + 3, 0.72)
        shade_rect(a, 0, y + 3, S, y + 7, 1.05)
    for y in np.arange(C, 2 * C, 0.15 * pym):            # брус: тёмные швы между венцами
        shade_rect(a, 0, y, S, y + 4, 0.55)
        shade_rect(a, 0, y + 4, S, y + 8, 1.08)
    grime(a, rnd, 0.05)
    pxm = C / 3.0
    frames = [(232, 232, 228), (238, 240, 244), (236, 236, 232), (112, 90, 74)]
    for r in range(4):
        for c in (0, 1, 3):
            x, y = c * C, r * C
            w, h = (1.25 if c != 1 else 1.55) * pxm, 1.3 * pym
            cx, top = x + C / 2, y + 0.62 * pym
            if r == 1:                                    # наличники у деревянного дома
                col = rnd.choice([(236, 238, 240), (70, 120, 170), (236, 238, 240)])
                rect(a, cx - w / 2 - 26, top - 44, cx + w / 2 + 26, top + h + 30, col)
                rect(a, cx - w / 2 - 40, top - 60, cx + w / 2 + 40, top - 40, col)
                shade_rect(a, cx - w / 2 - 40, top - 40, cx + w / 2 + 40, top - 34, 0.7)
            window(a, rnd, cx, top, w, h, frame=frames[r] if rnd.random() < 0.8 else frames[3], panes="T" if c != 1 else "3",
                   lintel=(196, 192, 184) if r in (0, 3) else None)
    for y in range(0, S, C):
        shade_rect(a, 0, y, S, y + 5, 0.8)
    finish(a, "facade_house.jpg")


def interior_floors():
    """шаг 5.5: полы на выбор игрока (отделка помещения)"""
    P = src_polyhaven
    save(P("herringbone_parquet").resize((1024, 1024), Image.LANCZOS), "int_parquet.jpg")
    save(adj(P("granite_tile"), 1.25, 0.8).resize((512, 512), Image.LANCZOS), "int_granite.jpg")
    save(adj(P("marble_01"), 1.04, 0.85).resize((512, 512), Image.LANCZOS), "int_marble.jpg")
    save(adj(P("wood_floor"), 1.05, 0.95).resize((512, 512), Image.LANCZOS), "int_oak.jpg")
    save(adj(P("terrazzo_tiles"), 1.12, 0.75).resize((512, 512), Image.LANCZOS), "int_terrazzo.jpg")


if __name__ == "__main__":
    if len(sys.argv) > 1:                # отдельные части: python3 tools/make_textures.py house floors
        for arg in sys.argv[1:]:
            {"house": facade_house, "floors": interior_floors}[arg]()
        sys.exit(0)
    simple()
    # шаг 5.21: фасады жилых домов (панель, панель-5, кирпич, лестничные столбцы) делает tools/make_facades.py
    # из настоящих фотографий окон; старые рисованные facade_panel() / facade_brick() здесь больше не вызываются.
    facade_public()
    facade_commercial()
    facade_modern()
    facade_pavilion()
    facade_house()
    rooms()
    interior_finish()
    interior_floors()
    leaves()
    spruce()
    fences()
    door()
    signs()
