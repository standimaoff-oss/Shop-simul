#!/usr/bin/env python3
"""ShopSim, шаг 5.61: кабина вертолёта изнутри и лыжное снаряжение.

Строит (всё своё, без чужих исходников):
  * heli_cabin  - салон вертолёта для вида из кресла: приборная доска с экранами и приборами, центральный пульт,
                  потолочный щиток, кресла с ремнями, пилот в шлеме, ручки «шаг-газ» и циклического шага, педали,
                  двери с ручками и карманами, стойки, окна в потолке и в полу носа, огнетушитель, аптечка, гарнитуры
  * alp_ski     - лыжи с ботинками, креплениями и палками в руках (вид от первого лица)
  * ski_track   - отрезок лыжни (полоса 1 x 1 м, растягивается игрой), ski_scrape - след заноса, ski_puff - ком снега
  * heli_cab.jpg - одна текстура на всё: рисунки приборов сверху, образцы цветов снизу

Запуск:  python3 tools/make_tour.py
Начало координат кабины - как у прежней: пол на y = 0.60, нос +z, глаза пассажира (0.42, 1.60, 0.94).
"""
import math, os, random, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_models as mm
import make_sea as ms

OUT = ms.OUT
TEX = "heli_cab.jpg"
AS = 2048                       # сторона текстуры
SW0, SWC, SWN = 1728, 64, 32    # образцы цветов: начало по y, клетка, клеток в ряду
COLS = []
def pal(rgb):
    c = tuple(int(max(0, min(255, round(x)))) for x in rgb)
    if c not in COLS: COLS.append(c)
    i = COLS.index(c)
    assert i < SWN * 5
    return ((i % SWN + 0.5) * SWC / AS, (SW0 + (i // SWN + 0.5) * SWC) / AS)
ms.pal = pal                    # сборщик сеток из make_sea красит вершины из нашей текстуры
G, ell, nrm = ms.G, ms.ell, ms.nrm

# участки текстуры (x0, y0, x1, y1)
R_PANEL = (0, 0, 2048, 512)
R_PED = (0, 512, 320, 1536)
R_OVH = (320, 512, 832, 1366)
R_CARPET = (832, 512, 1344, 1024)
R_FABRIC = (1344, 512, 1856, 1024)
R_LINER = (832, 1024, 1344, 1536)
R_DOOR = (1344, 1024, 1856, 1536)
R_EXIT = (0, 1536, 256, 1632)
R_REG = (256, 1536, 512, 1632)
R_BELT = (512, 1536, 1024, 1632)
R_MAP = (0, 1632, 256, 1728)
R_CROSS = (256, 1632, 352, 1728)
R_COMPASS = (352, 1632, 608, 1728)
R_TRACK = (1856, 512, 1920, 1024)
R_SCRAPE = (1920, 512, 2048, 1024)
# экраны на доске (в точках рисунка доски): светятся сами
SCREENS = [(60, 66, 400, 446), (430, 66, 770, 446), (820, 132, 1100, 446), (1280, 66, 1620, 446), (1650, 66, 1990, 446), (812, 36, 1238, 112)]

FB = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
FM = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"
def font(sz, mono=False):
    try: return ImageFont.truetype(FM if mono else FB, sz)
    except Exception: return ImageFont.load_default()

def ctext(d, xy, s, f, fill):
    b = d.textbbox((0, 0), s, font=f)
    d.text((xy[0] - (b[2] + b[0]) / 2, xy[1] - (b[3] + b[1]) / 2), s, font=f, fill=fill)

def noise_tile(size, base, amp, seed, blur=0.0):
    rng = np.random.default_rng(seed)
    n = rng.normal(0, amp, (size, size, 1))                          # серый шум: цветной почти не виден, а сжимается плохо
    a = np.clip(np.array(base, float)[None, None, :] + n, 0, 255).astype(np.uint8)
    im = Image.fromarray(a, "RGB")
    return im.filter(ImageFilter.GaussianBlur(blur)) if blur > 0 else im

# ---------------------------------------------------------------- рисунки приборов
def pfd(d, r, spd, alt, hdg, bank):
    x0, y0, x1, y1 = r; w, h = x1 - x0, y1 - y0; cx, cy = (x0 + x1) / 2, y0 + h * 0.44
    d.rectangle(r, fill=(6, 8, 10))
    ax0, ay0, ax1, ay1 = x0 + 6, y0 + 30, x1 - 6, y0 + h * 0.80
    t = math.tan(math.radians(bank)); hy = cy + 14
    d.rectangle((ax0, ay0, ax1, ay1), fill=(38, 118, 214))
    d.polygon([(ax0, hy + t * (cx - ax0)), (ax1, hy - t * (ax1 - cx)), (ax1, ay1), (ax0, ay1)], fill=(142, 92, 44))
    d.line([(ax0, hy + t * (cx - ax0)), (ax1, hy - t * (ax1 - cx))], fill=(255, 255, 255), width=3)
    f = font(13)
    for k in (-2, -1, 1, 2):                      # лестница тангажа
        yy = hy - k * 34; ww = 46 if k % 2 == 0 else 26
        d.line([(cx - ww, yy + t * ww), (cx + ww, yy - t * ww)], fill=(255, 255, 255), width=2)
        if k % 2 == 0: d.text((cx + ww + 5, yy - 9), str(abs(k) * 5), font=f, fill=(255, 255, 255))
    d.arc((cx - 120, cy - 120, cx + 120, cy + 120), 210, 330, fill=(255, 255, 255), width=2)      # шкала крена
    for a in (-45, -30, -20, -10, 0, 10, 20, 30, 45):
        ra = math.radians(a - 90); d.line([(cx + 120 * math.cos(ra), cy + 120 * math.sin(ra)), (cx + 132 * math.cos(ra), cy + 132 * math.sin(ra))], fill=(255, 255, 255), width=2)
    d.polygon([(cx, cy - 118), (cx - 8, cy - 104), (cx + 8, cy - 104)], fill=(255, 220, 40))
    d.line([(cx - 70, cy), (cx - 24, cy), (cx - 24, cy + 10)], fill=(255, 220, 40), width=5)         # самолётик
    d.line([(cx + 70, cy), (cx + 24, cy), (cx + 24, cy + 10)], fill=(255, 220, 40), width=5)
    d.rectangle((cx - 4, cy - 4, cx + 4, cy + 4), fill=(255, 220, 40))
    fm = font(16, True); fb = font(21, True)
    for side, val, step in ((0, spd, 10), (1, alt, 100)):                  # ленты скорости и высоты
        tx0 = ax0 if side == 0 else ax1 - 62; tx1 = tx0 + 62
        d.rectangle((tx0, ay0 + 14, tx1, ay1 - 10), fill=(26, 30, 36))
        for k in range(-3, 4):
            yy = cy - k * 36; v = (val // step + k) * step
            if yy < ay0 + 22 or yy > ay1 - 18: continue
            d.line([(tx1 - 9, yy), (tx1, yy)] if side == 0 else [(tx0, yy), (tx0 + 9, yy)], fill=(230, 230, 230), width=2)
            d.text((tx0 + (4 if side == 0 else 12), yy - 9), str(v), font=fm, fill=(230, 230, 230))
        d.rectangle((tx0 - 2, cy - 17, tx1 + 2, cy + 17), fill=(0, 0, 0), outline=(255, 255, 255), width=2)
        ctext(d, ((tx0 + tx1) / 2, cy), str(val), fb, (80, 255, 110) if side == 0 else (255, 255, 255))
    if spd:                                                              # зелёная и красная зоны скорости
        d.rectangle((ax0 + 62, cy - 90, ax0 + 67, cy + 60), fill=(60, 220, 90)); d.rectangle((ax0 + 62, ay0 + 14, ax0 + 67, cy - 90), fill=(230, 50, 40))
    d.rectangle((x0, y0, x1, y0 + 28), fill=(6, 8, 10))
    f2 = font(15)
    for k, (s, c) in enumerate((("SAS", (80, 255, 110)), ("ALT", (80, 255, 110)), ("HDG", (80, 255, 110)), ("GPS", (230, 90, 230)))):
        d.text((x0 + 14 + k * (w - 28) / 4, y0 + 6), s, font=f2, fill=c)
    # курсовой прибор снизу
    hc = (cx, y1 + 62); rr = 128
    d.rectangle((x0, ay1, x1, y1), fill=(6, 8, 10))
    d.pieslice((hc[0] - rr, hc[1] - rr, hc[0] + rr, hc[1] + rr), 180, 360, fill=(22, 26, 32), outline=(230, 230, 230), width=2)
    for k in range(-6, 7):
        a = math.radians(-90 + k * 10); deg = (hdg + k * 10) % 360
        r1 = rr - (14 if k % 3 == 0 else 8)
        d.line([(hc[0] + rr * math.cos(a), hc[1] + rr * math.sin(a)), (hc[0] + r1 * math.cos(a), hc[1] + r1 * math.sin(a))], fill=(230, 230, 230), width=2)
        if k % 3 == 0:
            lab = {0: "N", 90: "E", 180: "S", 270: "W"}.get(deg, "%d" % (deg // 10))
            ctext(d, (hc[0] + (rr - 27) * math.cos(a), hc[1] + (rr - 27) * math.sin(a)), lab, f, (230, 230, 230))
    d.polygon([(cx, y1 - 70), (cx - 7, y1 - 82), (cx + 7, y1 - 82)], fill=(255, 255, 255))
    d.line([(cx, y1 - 60), (cx, y1 - 4)], fill=(230, 90, 230), width=3)
    d.rectangle((cx - 26, ay1 + 2, cx + 26, ay1 + 22), fill=(0, 0, 0), outline=(255, 255, 255))
    ctext(d, (cx, ay1 + 12), "%03d" % hdg, font(15, True), (255, 255, 255))
    d.text((x0 + 8, y1 - 22), "GS %d" % (spd - 4), font=f, fill=(230, 90, 230)); d.text((x1 - 78, y1 - 22), "QNH 1018", font=f, fill=(90, 220, 250))

def terrain_map(w, h, seed):
    rng = np.random.default_rng(seed)
    z = np.zeros((h, w))
    for o in range(5):
        n = 2 ** (o + 1); g = rng.random((n + 2, n + 2))
        im = Image.fromarray((g * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)
        z += np.asarray(im, float) / 255.0 / (1.6 ** o)
    z = (z - z.min()) / (z.max() - z.min())
    ramp = np.array([[20, 60, 28], [38, 96, 40], [96, 120, 52], [150, 122, 70], [130, 100, 80], [170, 160, 150], [240, 242, 246]], float)
    q = np.clip(z * 1.15 - 0.05, 0, 0.999) * (len(ramp) - 1); i = q.astype(int); f = (q - i)[..., None]
    col = ramp[i] * (1 - f) + ramp[np.minimum(i + 1, len(ramp) - 1)] * f
    gy, gx = np.gradient(z)
    col *= np.clip(1.0 + (gx - gy) * 26.0, 0.55, 1.45)[..., None]            # отмывка рельефа
    iso = np.abs((z * 14) % 1.0 - 0.5) > 0.46
    col[iso] *= 0.72
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8), "RGB")

def mfd(im, d, r, seed, title):
    x0, y0, x1, y1 = r; w, h = x1 - x0, y1 - y0
    im.paste(terrain_map(w, h, seed), (x0, y0))
    cx, cy = x0 + w * 0.5, y0 + h * 0.66
    pts = [(cx - 20, y1 - 14), (cx, cy), (cx + 34, cy - 70), (cx + 22, cy - 150), (cx + 80, y0 + 40)]
    d.line(pts, fill=(240, 80, 240), width=4)
    f = font(13)
    for (px, py), nm in zip(pts[2:], ("GORNR", "ROTHN", "GLCR")):
        d.polygon([(px, py - 8), (px + 8, py), (px, py + 8), (px - 8, py)], outline=(255, 255, 255), fill=(240, 80, 240))
        d.text((px + 11, py - 8), nm, font=f, fill=(255, 255, 255))
    for rr in (60, 120): d.arc((cx - rr, cy - rr, cx + rr, cy + rr), 200, 340, fill=(255, 255, 255), width=1)
    d.polygon([(cx, cy - 13), (cx - 9, cy + 10), (cx, cy + 5), (cx + 9, cy + 10)], fill=(255, 255, 255), outline=(0, 0, 0))
    d.rectangle((x0, y0, x1, y0 + 24), fill=(0, 0, 0)); d.rectangle((x0, y1 - 24, x1, y1), fill=(0, 0, 0))
    d.text((x0 + 8, y0 + 4), title, font=font(14), fill=(90, 220, 250)); d.text((x1 - 96, y0 + 4), "RNG 5 NM", font=f, fill=(255, 255, 255))
    d.text((x0 + 8, y1 - 20), "DTK 142°", font=f, fill=(240, 80, 240)); d.text((x0 + w * 0.36, y1 - 20), "DIS 3.4", font=f, fill=(240, 80, 240)); d.text((x1 - 92, y1 - 20), "ETE 02:10", font=f, fill=(240, 80, 240))
    d.rectangle((x1 - 60, y0 + 34, x1 - 8, y0 + 86), fill=(0, 0, 0), outline=(200, 200, 200))
    ctext(d, (x1 - 34, y0 + 48), "TERR", font(11), (80, 255, 110)); ctext(d, (x1 - 34, y0 + 68), "TOPO", font(11), (200, 200, 200))

def arc_gauge(d, cx, cy, r, val, label, unit, red=0.9, yel=0.78):
    a0, a1 = 150, 390
    def seg(f0, f1, col, wdt=7): d.arc((cx - r, cy - r, cx + r, cy + r), a0 + (a1 - a0) * f0, a0 + (a1 - a0) * f1, fill=col, width=wdt)
    seg(0, yel, (60, 220, 90)); seg(yel, red, (240, 200, 40)); seg(red, 1.0, (235, 50, 40))
    for k in range(11):
        a = math.radians(a0 + (a1 - a0) * k / 10)
        d.line([(cx + (r - 9) * math.cos(a), cy + (r - 9) * math.sin(a)), (cx + (r - 16) * math.cos(a), cy + (r - 16) * math.sin(a))], fill=(230, 230, 230), width=2)
    a = math.radians(a0 + (a1 - a0) * val)
    d.line([(cx, cy), (cx + (r - 12) * math.cos(a), cy + (r - 12) * math.sin(a))], fill=(255, 255, 255), width=4)
    d.ellipse((cx - 6, cy - 6, cx + 6, cy + 6), fill=(255, 255, 255))
    ctext(d, (cx, cy + r * 0.48), "%d" % round(val * 110), font(19, True), (80, 255, 110))
    ctext(d, (cx, cy - r * 0.42), label, font(13), (90, 220, 250)); ctext(d, (cx + r * 0.62, cy + r * 0.50), unit, font(11), (200, 200, 200))

def eicas(d, r):
    x0, y0, x1, y1 = r; w = x1 - x0
    d.rectangle(r, fill=(4, 6, 8))
    arc_gauge(d, x0 + w * 0.27, y0 + 70, 56, 0.66, "TQ", "%"); arc_gauge(d, x0 + w * 0.73, y0 + 70, 56, 0.84, "N1", "%")
    f = font(12); fm = font(14, True)
    bars = (("TOT", 0.62, "642"), ("NR", 0.80, "100"), ("OIL P", 0.55, "4.1"), ("OIL T", 0.48, "78"), ("HYD", 0.70, "41"), ("FUEL", 0.58, "312"))
    bx0 = x0 + 14; bw = (w - 28) / len(bars)
    for k, (nm, v, s) in enumerate(bars):
        bx = bx0 + k * bw + bw / 2; top, bot = y0 + 150, y0 + 258
        d.rectangle((bx - 6, top, bx + 6, bot), outline=(200, 200, 200))
        d.rectangle((bx + 8, top, bx + 11, top + 14), fill=(235, 50, 40)); d.rectangle((bx + 8, top + 14, bx + 11, top + 30), fill=(240, 200, 40)); d.rectangle((bx + 8, top + 30, bx + 11, bot - 14), fill=(60, 220, 90))
        d.rectangle((bx - 5, bot - (bot - top) * v, bx + 5, bot - 1), fill=(60, 220, 90))
        ctext(d, (bx, bot + 12), nm, f, (90, 220, 250)); ctext(d, (bx, bot + 30), s, fm, (255, 255, 255))
    d.line([(x0 + 8, y0 + 142), (x1 - 8, y0 + 142)], fill=(90, 90, 90))
    d.text((x0 + 10, y1 - 20), "OAT -4°C", font=f, fill=(255, 255, 255)); d.text((x1 - 96, y1 - 20), "GW 2180 KG", font=f, fill=(255, 255, 255))

def round_gauge(d, cx, cy, r, kind):
    d.ellipse((cx - r - 7, cy - r - 7, cx + r + 7, cy + r + 7), fill=(22, 23, 26), outline=(92, 96, 102), width=3)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(8, 9, 11))
    f = font(11)
    if kind == "att":
        d.pieslice((cx - r, cy - r, cx + r, cy + r), 174, 366, fill=(40, 120, 214)); d.pieslice((cx - r, cy - r, cx + r, cy + r), -6, 186, fill=(140, 90, 44))
        d.line([(cx - r, cy + 5), (cx + r, cy - 5)], fill=(255, 255, 255), width=2)
        for k in (-1, 1): d.line([(cx - 14, cy - k * 16), (cx + 14, cy - k * 16 - 2)], fill=(255, 255, 255), width=1)
        d.line([(cx - 30, cy), (cx - 10, cy)], fill=(255, 190, 30), width=4); d.line([(cx + 30, cy), (cx + 10, cy)], fill=(255, 190, 30), width=4)
        d.ellipse((cx - 3, cy - 3, cx + 3, cy + 3), fill=(255, 190, 30))
        return
    n = 12 if kind == "spd" else 10
    if kind == "spd":
        d.arc((cx - r + 4, cy - r + 4, cx + r - 4, cy + r - 4), -60, 150, fill=(60, 220, 90), width=5); d.arc((cx - r + 4, cy - r + 4, cx + r - 4, cy + r - 4), 150, 200, fill=(240, 200, 40), width=5)
    for k in range(n * 5):
        a = math.radians(-90 + 360.0 * k / (n * 5)); big = k % 5 == 0
        d.line([(cx + (r - 3) * math.cos(a), cy + (r - 3) * math.sin(a)), (cx + (r - (12 if big else 7)) * math.cos(a), cy + (r - (12 if big else 7)) * math.sin(a))], fill=(240, 240, 240), width=2 if big else 1)
        if big and (kind == "alt" or k % 10 == 0):
            ctext(d, (cx + (r - 22) * math.cos(a), cy + (r - 22) * math.sin(a)), str(k // 5 if kind == "alt" else k // 5 * 20), f, (240, 240, 240))
    ctext(d, (cx, cy + r * 0.42), "KNOTS" if kind == "spd" else "ALT", font(9), (200, 200, 200))
    for a, ln, wd in (((118 if kind == "spd" else 52), r - 12, 3), ((0 if kind == "spd" else 160), (0 if kind == "spd" else r * 0.55), 5)):
        if ln <= 0: continue
        ra = math.radians(a - 90); d.line([(cx, cy), (cx + ln * math.cos(ra), cy + ln * math.sin(ra))], fill=(255, 255, 255), width=wd)
    d.ellipse((cx - 5, cy - 5, cx + 5, cy + 5), fill=(60, 62, 66))

def knob(d, cx, cy, r, mark=40):
    d.ellipse((cx - r - 2, cy - r - 1, cx + r + 2, cy + r + 4), fill=(8, 8, 9))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(52, 54, 58), outline=(120, 124, 130), width=2)
    for k in range(12):
        a = math.radians(k * 30); d.line([(cx + (r - 1) * math.cos(a), cy + (r - 1) * math.sin(a)), (cx + (r - 4) * math.cos(a), cy + (r - 4) * math.sin(a))], fill=(24, 24, 26), width=2)
    a = math.radians(mark - 90); d.line([(cx, cy), (cx + (r - 3) * math.cos(a), cy + (r - 3) * math.sin(a))], fill=(240, 240, 240), width=2)

def screw(d, x, y):
    d.ellipse((x - 5, y - 5, x + 5, y + 5), fill=(96, 98, 102), outline=(20, 20, 22)); d.line([(x - 3, y - 2), (x + 3, y + 2)], fill=(30, 30, 32), width=2)

def toggle(d, x, y, up, label, f, guard=None):
    if guard: d.rectangle((x - 13, y - 22, x + 13, y + 16), outline=guard, width=3)
    d.ellipse((x - 9, y - 6, x + 9, y + 12), fill=(150, 152, 156), outline=(30, 30, 32), width=2)
    d.line([(x, y + 3), (x, y - 15 if up else y + 19)], fill=(226, 228, 232), width=6)
    d.ellipse((x - 5, (y - 20 if up else y + 14), x + 5, (y - 10 if up else y + 24)), fill=(240, 240, 240))
    ctext(d, (x, y + 34), label, f, (236, 236, 236))

def draw_panel():
    im = noise_tile(2048, (38, 40, 45), 2.0, 1, 0.7).crop((0, 0, 2048, 512)); d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 2047, 511), outline=(16, 17, 19), width=6)
    for x in (22, 786, 1262, 2026):
        for y in (22, 490): screw(d, x, y)
    d.line([(790, 10), (790, 502)], fill=(18, 19, 21), width=3); d.line([(1258, 10), (1258, 502)], fill=(18, 19, 21), width=3)
    f = font(12)
    for k, r in enumerate(SCREENS[:5]):
        x0, y0, x1, y1 = r
        d.rounded_rectangle((x0 - 14, y0 - 14, x1 + 14, y1 + 42), 10, fill=(24, 25, 28), outline=(70, 73, 78), width=2)
        nkey = 6 if k != 2 else 5
        for j in range(nkey):                                         # кнопки под экраном
            kx = x0 + (j + 0.5) * (x1 - x0) / nkey
            d.rounded_rectangle((kx - 18, y1 + 10, kx + 18, y1 + 32), 4, fill=(58, 60, 65), outline=(110, 114, 120))
            ctext(d, (kx, y1 + 21), (("PFD", "NAV", "MAP", "TERR", "WX", "MENU") if k != 2 else ("ENG", "FUEL", "ELEC", "HYD", "STAT"))[j], font(9), (230, 230, 230))
    pfd(d, SCREENS[0], 118, 2450, 142, 4); mfd(im, d, SCREENS[1], 5, "MAP · ZERMATT")
    eicas(d, SCREENS[2]); mfd(im, d, SCREENS[3], 9, "TERRAIN"); pfd(d, SCREENS[4], 118, 2450, 142, 4)
    for r in (SCREENS[0], SCREENS[1], SCREENS[3], SCREENS[4]):
        knob(d, r[0] - 2, r[3] + 52, 12, 30); knob(d, r[2] + 2, r[3] + 52, 12, 300)
    # табло сигналов
    x0, y0, x1, y1 = SCREENS[5]
    d.rectangle((x0 - 6, y0 - 6, x1 + 6, y1 + 6), fill=(14, 15, 17), outline=(70, 73, 78), width=2)
    labs = (("ENG FIRE", (90, 22, 18)), ("LOW RPM", (90, 22, 18)), ("XMSN OIL", (90, 22, 18)), ("BATT HOT", (90, 22, 18)), ("FUEL LOW", (92, 70, 14)), ("CHIP", (92, 70, 14)), ("GEN", (92, 70, 14)), ("DOOR", (92, 70, 14)),
            ("HYD 1", (92, 70, 14)), ("HYD 2", (92, 70, 14)), ("PITOT HT", (40, 230, 90)), ("SAS ON", (40, 230, 90)), ("AP", (40, 230, 90)), ("LDG LT", (20, 70, 30)), ("FLOATS", (20, 70, 30)), ("HOOK", (20, 70, 30)))
    cw, ch = (x1 - x0) / 8, (y1 - y0) / 2
    for k, (s, c) in enumerate(labs):
        cx0, cy0 = x0 + (k % 8) * cw, y0 + (k // 8) * ch
        d.rectangle((cx0 + 2, cy0 + 2, cx0 + cw - 2, cy0 + ch - 2), fill=c)
        lit = c[1] > 200
        ctext(d, (cx0 + cw / 2, cy0 + ch / 2), s, font(9), (10, 30, 12) if lit else tuple(min(255, int(v * 2.3)) for v in c))
    # резервные приборы справа от экрана двигателя
    for k, kind in enumerate(("spd", "att", "alt")): round_gauge(d, 1178, 186 + k * 112, 44, kind)
    # нижний ряд: тумблеры, часы
    for k, s in enumerate(("BATT", "GEN", "AVIO", "PITOT", "LDG", "NAV", "STROBE")):
        toggle(d, 836 + k * 40, 472, k < 4, "", f)
        ctext(d, (836 + k * 40, 498), s, font(8), (220, 220, 220))
    d.rectangle((1126, 458, 1236, 498), fill=(4, 8, 6), outline=(90, 94, 100), width=2); ctext(d, (1181, 478), "13:02:41", font(17, True), (80, 255, 110))
    for x, s in ((230, "PFD 2"), (600, "MFD 2"), (960, "EICAS"), (1450, "MFD 1"), (1820, "PFD 1")): ctext(d, (x, 18 if s != "EICAS" else 122), s, font(11), (170, 174, 180))
    return im

def lcd(d, r, text, col=(80, 255, 110), sz=22):
    d.rectangle(r, fill=(3, 9, 6), outline=(90, 94, 100), width=2); ctext(d, ((r[0] + r[2]) / 2, (r[1] + r[3]) / 2), text, font(sz, True), col)

def draw_ped():
    W, H = 320, 1024
    im = noise_tile(1024, (34, 36, 40), 2.0, 2, 0.7).crop((0, 0, W, H)); d = ImageDraw.Draw(im); f = font(11)
    d.rectangle((0, 0, W - 1, H - 1), outline=(14, 15, 17), width=5)
    y = 16
    for nm, a, b in (("COM 1", "118.375", "121.500"), ("COM 2", "124.700", "130.900"), ("NAV 1", "113.90", "110.50")):
        d.rounded_rectangle((12, y, W - 12, y + 100), 6, fill=(22, 23, 26), outline=(74, 77, 82), width=2)
        d.text((22, y + 6), nm, font=f, fill=(210, 210, 210)); d.text((W - 96, y + 6), "STBY", font=f, fill=(210, 210, 210))
        lcd(d, (20, y + 24, 152, y + 62), a); lcd(d, (168, y + 24, 300, y + 62), b, (240, 190, 60))
        ctext(d, (160, y + 43), "↔", font(16), (240, 240, 240))
        knob(d, 46, y + 80, 12, 60); knob(d, 274, y + 80, 12, 200)
        for k in range(5): d.rounded_rectangle((88 + k * 30, y + 70, 112 + k * 30, y + 90), 3, fill=(60, 62, 67), outline=(112, 116, 122))
        y += 110
    d.rounded_rectangle((12, y, W - 12, y + 84), 6, fill=(22, 23, 26), outline=(74, 77, 82), width=2)       # ответчик
    d.text((22, y + 6), "XPDR", font=f, fill=(210, 210, 210)); lcd(d, (20, y + 26, 150, y + 70), "7000", (240, 190, 60), 28)
    for k, s in enumerate(("IDT", "ALT", "ON", "SBY")):
        d.rounded_rectangle((164 + (k % 2) * 68, y + 24 + (k // 2) * 26, 224 + (k % 2) * 68, y + 46 + (k // 2) * 26), 3, fill=(60, 62, 67), outline=(112, 116, 122)); ctext(d, (194 + (k % 2) * 68, y + 35 + (k // 2) * 26), s, font(10), (236, 236, 236))
    y += 96
    d.rounded_rectangle((12, y, W - 12, y + 230), 6, fill=(22, 23, 26), outline=(74, 77, 82), width=2)      # пульт навигации с клавишами
    lcd(d, (22, y + 10, W - 22, y + 70), "DTO GLCR 3.4", (90, 220, 250), 20)
    keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890"
    for k in range(30):
        kx, ky = 26 + (k % 6) * 46, y + 82 + (k // 6) * 28
        d.rounded_rectangle((kx, ky, kx + 38, ky + 22), 3, fill=(62, 64, 69), outline=(118, 122, 128)); ctext(d, (kx + 19, ky + 11), keys[k], font(12), (240, 240, 240))
    y += 242
    d.rounded_rectangle((12, y, W - 12, y + 96), 6, fill=(22, 23, 26), outline=(74, 77, 82), width=2)       # переговорное устройство
    d.text((22, y + 6), "AUDIO", font=f, fill=(210, 210, 210))
    for k, s in enumerate(("COM1", "COM2", "NAV1", "ICS", "PA", "MKR")):
        kx = 24 + k * 47
        d.rounded_rectangle((kx, y + 26, kx + 40, y + 54), 3, fill=(60, 62, 67), outline=(112, 116, 122)); ctext(d, (kx + 20, y + 44), s, font(9), (236, 236, 236))
        d.rectangle((kx + 12, y + 29, kx + 28, y + 34), fill=(60, 240, 90) if k in (0, 3) else (26, 60, 30))
    knob(d, 60, y + 76, 11, 120); knob(d, 160, y + 76, 11, 20); knob(d, 260, y + 76, 11, 250)
    y += 108
    d.rounded_rectangle((12, y, W - 12, H - 14), 6, fill=(22, 23, 26), outline=(74, 77, 82), width=2)       # аварийные краны и свет
    for k, (s, g) in enumerate((("FUEL", (230, 40, 30)), ("HYD", None), ("FLOAT", (240, 200, 40)), ("LIGHT", None), ("HEAT", None), ("VENT", None))):
        toggle(d, 44 + k * 46, y + 44, k % 2 == 0, s, font(10), g)
    for k in range(8): d.line([(20 + k * 36, H - 30), (38 + k * 36, H - 18)], fill=(240, 200, 40), width=7)
    return im

def draw_ovh():
    W, H = 512, 854
    im = noise_tile(1024, (30, 32, 36), 2.0, 3, 0.7).crop((0, 0, W, H)); d = ImageDraw.Draw(im)
    d.rectangle((0, 0, W - 1, H - 1), outline=(12, 13, 15), width=6)
    for x in (18, W - 18):
        for y in (18, H - 18): screw(d, x, y)
    f = font(10)
    d.text((34, 26), "CIRCUIT BREAKERS", font=font(13), fill=(230, 230, 230))
    names = ("BATT", "GEN", "INV", "AVIO", "COM1", "COM2", "NAV", "XPDR", "PFD", "MFD", "EICS", "SAS", "AP", "TRIM", "HYD", "FUEL", "PUMP", "IGN", "STRT", "PITOT", "LDG", "POS", "STRB", "CABIN", "HEAT", "VENT", "WIPER", "HOOK", "FLOAT", "ELT", "ICS", "SPARE")
    amps = (5, 10, 3, 5, 5, 5, 3, 3, 5, 5, 5, 3, 5, 3, 10, 5, 10, 5, 15, 10, 10, 3, 3, 5, 10, 5, 5, 10, 5, 1, 1, 5)
    for k, (s, a) in enumerate(zip(names, amps)):
        cx, cy = 54 + (k % 8) * 58, 78 + (k // 8) * 64
        d.ellipse((cx - 15, cy - 15, cx + 15, cy + 15), fill=(10, 10, 11), outline=(110, 112, 118), width=2)
        d.ellipse((cx - 9, cy - 9, cx + 9, cy + 9), fill=(34, 35, 38)); ctext(d, (cx, cy), str(a), font(11), (240, 240, 240))
        ctext(d, (cx, cy + 25), s, f, (220, 220, 220))
    y = 344
    d.line([(24, y - 8), (W - 24, y - 8)], fill=(90, 92, 98), width=2)
    rows = (("ENGINE", ("START", "IGN", "FUEL P", "GOV", "ANTI ICE", "FIRE T"), (None, None, None, None, None, (230, 40, 30))),
            ("ELECTRICAL", ("BATT", "GEN", "EXT PWR", "INV", "AVIONIC", "EMER"), (None, None, None, None, None, (240, 200, 40))),
            ("LIGHTS", ("POS", "STROBE", "LANDING", "SEARCH", "CABIN", "INSTR"), (None,) * 6),
            ("SYSTEMS", ("HYD", "SAS", "PITOT", "WIPER", "HEATER", "FLOATS"), (None, None, None, None, None, (240, 200, 40))))
    for j, (title, sw, gd) in enumerate(rows):
        yy = y + j * 112
        d.rectangle((24, yy, W - 24, yy + 20), fill=(60, 62, 68)); d.text((32, yy + 3), title, font=font(12), fill=(240, 240, 240))
        for k, (s, g) in enumerate(zip(sw, gd)): toggle(d, 62 + k * 78, yy + 52, (k + j) % 3 != 0, s, f, g)
    knob(d, 90, H - 44, 16, 80); knob(d, 256, H - 44, 16, 200); knob(d, 422, H - 44, 16, 310)
    for x, s in ((90, "INSTR LT"), (256, "CABIN TEMP"), (422, "VENT")): ctext(d, (x, H - 16), s, f, (220, 220, 220))
    return im

def draw_atlas():
    A = Image.new("RGB", (AS, AS), (128, 128, 128))
    A.paste(draw_panel(), R_PANEL[:2]); A.paste(draw_ped(), R_PED[:2]); A.paste(draw_ovh(), R_OVH[:2])
    A.paste(noise_tile(512, (58, 60, 68), 13.0, 11, 1.2), R_CARPET[:2])
    fab = noise_tile(512, (50, 56, 74), 7.0, 12, 0.9); d = ImageDraw.Draw(fab)
    for y in range(0, 512, 128):                                          # простёжка сиденья
        d.line([(0, y + 2), (512, y + 2)], fill=(28, 32, 44), width=5); d.line([(0, y + 7), (512, y + 7)], fill=(76, 84, 106), width=2)
        for x in range(4, 512, 12): d.line([(x, y + 2), (x + 6, y + 2)], fill=(120, 126, 140), width=1)
    A.paste(fab, R_FABRIC[:2])
    lin = noise_tile(512, (192, 193, 188), 3.0, 13, 0.5); d = ImageDraw.Draw(lin)
    for y in range(8, 512, 16):
        for x in range(8, 512, 16): d.ellipse((x - 1.5, y - 1.5, x + 1.5, y + 1.5), fill=(150, 151, 147))
    A.paste(lin, R_LINER[:2])
    A.paste(noise_tile(512, (104, 108, 114), 4.0, 14, 0.5), R_DOOR[:2])
    d = ImageDraw.Draw(A)
    def plac(r, bg, text, fg, sz, border=None):
        d.rectangle((r[0], r[1], r[2] - 1, r[3] - 1), fill=bg, outline=border or fg, width=4)
        ctext(d, ((r[0] + r[2]) / 2, (r[1] + r[3]) / 2), text, font(sz), fg)
    plac(R_EXIT, (20, 140, 60), "EXIT", (255, 255, 255), 56)
    plac(R_REG, (16, 16, 18), "HB-ZSM", (240, 240, 240), 46)
    plac(R_BELT, (236, 236, 230), "FASTEN SEAT BELT · NO SMOKING", (24, 24, 26), 26)
    A.paste(terrain_map(256, 96, 21).point(lambda v: int(v * 0.5 + 120)), R_MAP[:2])
    d.rectangle((R_CROSS[0], R_CROSS[1], R_CROSS[2] - 1, R_CROSS[3] - 1), fill=(24, 140, 60))
    cx, cy = (R_CROSS[0] + R_CROSS[2]) / 2, (R_CROSS[1] + R_CROSS[3]) / 2
    d.rectangle((cx - 30, cy - 10, cx + 30, cy + 10), fill=(255, 255, 255)); d.rectangle((cx - 10, cy - 30, cx + 10, cy + 30), fill=(255, 255, 255))
    x0, y0, x1, y1 = R_COMPASS
    d.rectangle((x0, y0, x1 - 1, y1 - 1), fill=(8, 8, 10))
    for k, s in enumerate(("12", "", "S", "", "21", "", "24", "")):
        x = x0 + 16 + k * 30
        d.line([(x, y0 + 14), (x, y0 + (40 if s else 28))], fill=(240, 240, 240), width=3)
        if s: ctext(d, (x, y0 + 66), s, font(28), (240, 240, 240))
    # лыжня: тёмная канавка с бортиками; след заноса: рваная полоса
    x0, y0, x1, y1 = R_TRACK
    for x in range(x0, x1):
        t = abs((x - x0 + 0.5) / (x1 - x0) * 2 - 1)
        c = (84 + 90 * t ** 2, 106 + 84 * t ** 2, 156 + 60 * t ** 2) if t < 0.72 else (246, 249, 255)
        d.line([(x, y0), (x, y1 - 1)], fill=tuple(int(v) for v in c))
    rng = np.random.default_rng(31)
    x0, y0, x1, y1 = R_SCRAPE
    n = rng.random((y1 - y0, x1 - x0)); n = np.asarray(Image.fromarray((n * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)), float) / 255.0
    streak = np.asarray(Image.fromarray((rng.random((y1 - y0, 8)) * 255).astype(np.uint8)).resize((x1 - x0, y1 - y0), Image.BICUBIC), float) / 255.0
    v = np.clip(0.55 + 0.9 * (n - 0.5) + 0.5 * (streak - 0.5), 0, 1)[..., None]
    sc = np.array([118, 138, 182], float) * (1 - v) + np.array([206, 216, 236], float) * v
    A.paste(Image.fromarray(sc.astype(np.uint8), "RGB"), (x0, y0))
    for i, c in enumerate(COLS):
        x, y = (i % SWN) * SWC, SW0 + (i // SWN) * SWC
        d.rectangle((x, y, x + SWC - 1, y + SWC - 1), fill=c)
    A.save(os.path.join(OUT, TEX), quality=80, subsampling=0, optimize=True)
    print("%s: %d цветов, %d байт" % (TEX, len(COLS), os.path.getsize(os.path.join(OUT, TEX))))

# ---------------------------------------------------------------- сетки с рисунком
def tquad(g, a, b, c, d, rect, inset=1.5):
    """a, b, c, d - углы так, как их видит зритель: левый верхний, правый верхний, правый нижний, левый нижний"""
    x0, y0, x1, y1 = rect[0] + inset, rect[1] + inset, rect[2] - inset, rect[3] - inset
    a, b, c, d = (np.asarray(p, float) for p in (a, b, c, d))
    n = nrm(np.cross(d - a, c - a)); base = len(g.P)
    for p, uv in ((a, (x0, y0)), (b, (x1, y0)), (c, (x1, y1)), (d, (x0, y1))):
        g.P.append(list(p)); g.N.append(list(n)); g.U.append((uv[0] / AS, uv[1] / AS))
    g.I += [[base, base + 3, base + 2], [base, base + 2, base + 1]]

def tface(g, a, b, c, d, rect, tile=0.5):
    """то же, но рисунок повторяется плиткой tile метров"""
    a, b, c, d = (np.asarray(p, float) for p in (a, b, c, d))
    lu, lv = np.linalg.norm(b - a), np.linalg.norm(d - a)
    nu, nv = max(1, int(math.ceil(lu / tile - 1e-6))), max(1, int(math.ceil(lv / tile - 1e-6)))
    W, H = rect[2] - rect[0], rect[3] - rect[1]
    P = lambda u, v: a + (b - a) * u + (d - a) * v + (c - b - d + a) * u * v
    for i in range(nu):
        for j in range(nv):
            u0, u1 = i * tile / lu, min(1.0, (i + 1) * tile / lu); v0, v1 = j * tile / lv, min(1.0, (j + 1) * tile / lv)
            fu, fv = (u1 - u0) * lu / tile, (v1 - v0) * lv / tile
            tquad(g, P(u0, v0), P(u1, v0), P(u1, v1), P(u0, v1), (rect[0], rect[1], rect[0] + W * fu, rect[1] + H * fv))

def tbox(g, lo, hi, rect, m=None, tile=0.5, faces="xXyYzZ"):
    x0, y0, z0 = lo; x1, y1, z1 = hi
    c = [np.array(p, float) for p in ((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1))]
    if m is not None: c = [m(p) for p in c]
    for q, nm in (((0, 3, 2, 1), "z"), ((4, 5, 6, 7), "Z"), ((0, 1, 5, 4), "y"), ((3, 7, 6, 2), "Y"), ((0, 4, 7, 3), "x"), ((1, 2, 6, 5), "X")):
        if nm in faces: tface(g, c[q[0]], c[q[3]], c[q[2]], c[q[1]], rect, tile)

def ring_y(y, rx, rz, cx, cz, n=12, p=2.4):
    out = []
    for j in range(n):
        a = 2 * math.pi * j / n; c, s = math.cos(a), math.sin(a)
        out.append([cx + rx * math.copysign(abs(c) ** (2 / p), c), y, cz + rz * math.copysign(abs(s) ** (2 / p), s)])
    return out

def limb(g, pts, r, col, n=8):
    for a, b in zip(pts[:-1], pts[1:]): g.tube(a, b, r, col, n)
    for p in pts[1:-1]: ball(g, p, r * 1.05, col, 8)

def ball(g, c, r, col, n=10, sy=1.0):
    rings = []
    for k in range(7):
        t = -1 + 2 * k / 6.0; rr = max(0.02, math.sqrt(max(0.0, 1 - t * t))) * r
        rings.append(ell(c[2] + t * r, rr, rr * sy, cx=c[0], cy=c[1], n=n))
    g.loft(rings, col)

# ---------------------------------------------------------------- кабина
def cabin():
    c = G(); e = G()                                  # e - экраны: светятся сами
    GREY, DGREY, BLK, METAL, RED, ORG = (112, 116, 122), (62, 65, 70), (26, 27, 30), (150, 154, 160), (200, 34, 30), (228, 112, 30)
    WHT, YEL, SKIN, STRAP = (236, 236, 232), (240, 200, 40), (212, 168, 138), (140, 142, 146)
    # --- пол: ковёр до кресел, дальше - рама с окнами под ногами
    tbox(c, (-0.96, 0.52, -1.25), (0.96, 0.60, 1.46), R_CARPET, faces="Y")
    c.box((-0.96, 0.50, -1.25), (0.96, 0.52, 1.46), DGREY)
    c.box((-0.22, 0.50, 1.46), (0.22, 0.60, 2.30), DGREY)                              # балка под пультом
    for sx in (-1, 1):
        c.tube((sx * 0.93, 0.56, 1.46), (sx * 0.93, 0.56, 2.30), 0.035, DGREY, 8)      # рамка нижнего окна
        c.tube((sx * 0.93, 0.56, 2.30), (sx * 0.22, 0.56, 2.30), 0.035, DGREY, 8)
        c.tube((sx * 0.93, 0.56, 2.30), (sx * 0.93, 1.02, 2.30), 0.035, DGREY, 8)
        c.tube((sx * 0.93, 0.56, 1.50), (sx * 0.93, 1.02, 1.50), 0.035, DGREY, 8)
        c.tube((sx * 0.58, 0.56, 1.46), (sx * 0.58, 0.56, 2.30), 0.02, DGREY, 6)       # переплёт
        c.box((sx * 0.60 - 0.36, 0.585, 1.40), (sx * 0.60 + 0.36, 0.605, 1.47), METAL)  # порожек ковра
    # --- потолок: обшивка, два окна над передними креслами
    def liner(lo, hi): tbox(c, lo, hi, R_LINER, faces="y"); c.box((lo[0], hi[1], lo[2]), (hi[0], hi[1] + 0.03, hi[2]), DGREY)
    liner((-0.96, 2.12, -1.25), (0.96, 2.20, 0.92))
    liner((-0.26, 2.12, 0.92), (0.26, 2.20, 1.62))
    liner((-0.96, 2.12, 1.50), (-0.26, 2.20, 1.62)); liner((0.26, 2.12, 1.50), (0.96, 2.20, 1.62))
    liner((-0.96, 2.12, 0.92), (-0.82, 2.20, 1.50)); liner((0.82, 2.12, 0.92), (0.96, 2.20, 1.50))
    for sx in (-1, 1):
        for z in (0.92, 1.50): c.box((sx * 0.54 - 0.29, 2.10, z - 0.015), (sx * 0.54 + 0.29, 2.125, z + 0.015), DGREY)      # окантовка окна
        for x in (0.26, 0.82): c.box((sx * x - 0.015, 2.10, 0.92), (sx * x + 0.015, 2.125, 1.50), DGREY)
        c.tube((sx * 0.86, 2.06, -0.30), (sx * 0.86, 2.06, -0.04), 0.014, METAL, 6)                                         # поручни над дверями
        for z in (-0.30, -0.04): c.tube((sx * 0.86, 2.06, z), (sx * 0.86, 2.12, z), 0.014, METAL, 6)
        for z in (-0.6, 0.55): c.tube((sx * 0.45, 2.085, z), (sx * 0.45, 2.12, z), 0.045, BLK, 10)                          # обдув
        c.box((sx * 0.45 - 0.07, 2.10, -0.02), (sx * 0.45 + 0.07, 2.12, 0.10), (250, 244, 214))                             # плафон
    # --- задняя стенка, аптечка, огнетушитель, табличка
    tbox(c, (-0.96, 0.60, -1.30), (0.96, 2.12, -1.22), R_LINER, faces="Z")
    c.box((0.52, 1.60, -1.225), (0.80, 1.86, -1.16), (24, 140, 60)); tquad(c, (0.775, 1.84, -1.158), (0.545, 1.84, -1.158), (0.545, 1.62, -1.158), (0.775, 1.62, -1.158), R_CROSS)
    tquad(c, (0.36, 2.06, -1.218), (-0.36, 2.06, -1.218), (-0.36, 1.93, -1.218), (0.36, 1.93, -1.218), R_BELT)
    c.tube((-0.70, 1.45, -1.14), (-0.70, 1.85, -1.14), 0.065, RED, 12); c.tube((-0.70, 1.85, -1.14), (-0.70, 1.93, -1.14), 0.03, BLK, 8)
    c.box((-0.74, 1.93, -1.16), (-0.60, 1.96, -1.12), BLK); c.box((-0.78, 1.55, -1.22), (-0.62, 1.58, -1.06), METAL); c.box((-0.78, 1.76, -1.22), (-0.62, 1.79, -1.06), METAL)
    # --- борта: двери с обшивкой, подлокотником, карманом и ручкой; стойки; рамки окон
    for sx in (-1, 1):
        x0, x1 = (0.90, 0.98) if sx > 0 else (-0.98, -0.90); xi = sx * 0.90
        tbox(c, (x0, 0.60, -1.25), (x1, 1.32, 1.55), R_DOOR, faces="x" if sx > 0 else "X")       # под окнами
        tbox(c, (x0, 2.02, -1.25), (x1, 2.14, 1.55), R_DOOR, faces="xy" if sx > 0 else "Xy")     # над окнами
        for z0, z1 in ((-1.25, -1.08), (0.20, 0.32), (1.46, 1.58)): c.box((x0, 1.32, z0), (x1, 2.02, z1), GREY)      # стойки
        c.box((xi - sx * 0.035, 1.30, -1.08), (xi + sx * 0.02, 1.335, 1.46), DGREY)             # подоконник
        c.box((xi - sx * 0.012, 1.335, -1.08), (xi, 1.352, 1.46), RED)                           # красная кромка
        for z0, z1 in ((-1.08, 0.20), (0.32, 1.46)):                                             # резиновая рамка стекла
            for y in (1.345, 2.01): c.box((xi - sx * 0.012, y - 0.012, z0), (xi + sx * 0.01, y + 0.012, z1), BLK)
            for z in (z0 + 0.012, z1 - 0.012): c.box((xi - sx * 0.012, 1.345, z - 0.012), (xi + sx * 0.01, 2.01, z + 0.012), BLK)
        fz0, fz1 = 0.78, 1.20                                                                    # форточка в передней двери
        for y in (1.42, 1.72): c.box((xi - sx * 0.003, y - 0.004, fz0), (xi + sx * 0.003, y + 0.004, fz1), BLK)
        for z in (fz0, fz1): c.box((xi - sx * 0.003, 1.42, z - 0.004), (xi + sx * 0.003, 1.72, z + 0.004), BLK)
        c.box((xi - sx * 0.012, 1.555, fz0 + 0.015), (xi, 1.585, fz0 + 0.03), BLK)
        for z0, z1 in ((-0.95, 0.05), (0.45, 1.35)):
            c.box((xi - sx * 0.07, 1.06, z0), (xi, 1.12, z1), DGREY)                             # подлокотник
            c.box((xi - sx * 0.05, 0.70, z0 + 0.05), (xi, 0.92, z1 - 0.05), DGREY)               # карман
            c.box((xi - sx * 0.05, 0.92, z0 + 0.05), (xi - sx * 0.04, 0.95, z1 - 0.05), BLK)
            c.tube((xi - sx * 0.03, 1.20, z1 - 0.20), (xi - sx * 0.03, 1.20, z1 - 0.06), 0.014, METAL, 6)      # ручка двери
            c.box((xi - sx * 0.03, 1.17, z1 - 0.06), (xi, 1.23, z1 - 0.03), METAL)
        mz = 0.62                                                                                # карта в кармане передней двери
        a, b = (xi - sx * 0.052, 1.04, mz + (0.30 if sx > 0 else 0.0)), (xi - sx * 0.052, 1.04, mz + (0.0 if sx > 0 else 0.30))
        tquad(c, a, b, (b[0], 0.86, b[2]), (a[0], 0.86, a[2]), R_MAP)
        ez = -0.44                                                                               # табличка EXIT над задней дверью
        a, b = (xi - sx * 0.002, 2.115, ez + (0.16 if sx > 0 else -0.16)), (xi - sx * 0.002, 2.115, ez - (0.16 if sx > 0 else -0.16))
        tquad(c, a, b, (b[0], 2.045, b[2]), (a[0], 2.045, a[2]), R_EXIT)
        # нос: борт под лобовым стеклом
        tbox(c, (x0, 1.02, 1.55), (x1, 1.42, 2.30), R_DOOR, faces="x" if sx > 0 else "X")
    c.box((-0.96, 1.00, 2.28), (0.96, 1.42, 2.34), DGREY)                                        # передняя стенка под стеклом
    # --- рама лобового стекла, дворники, компас
    for sx in (-1, 1):
        c.box((sx * 0.86 - 0.045, 1.40, 1.55), (sx * 0.86 + 0.045, 2.14, 1.64), GREY, lambda p, sx=sx: np.array([p[0] - sx * (p[1] - 1.4) * 0.22, p[1], p[2] + (2.14 - p[1]) * 0.92]))
        c.box((sx * 0.40 - 0.012, 1.45, 2.345), (sx * 0.40 + 0.012, 1.47, 2.36), BLK, lambda p, sx=sx: np.array([p[0] + sx * (p[2] - 2.345) * 30 * 0.0 + (0.42 * sx if p[1] > 1.46 else 0.0) * 0.0, p[1], p[2]]))
        c.tube((sx * 0.30, 1.44, 2.32), (sx * 0.74, 1.50, 2.30), 0.012, BLK, 6)                 # дворник
    c.box((-0.03, 1.40, 1.9), (0.03, 2.14, 1.97), GREY, lambda p: np.array([p[0], p[1], p[2] + (2.14 - p[1]) * 0.62 - 0.27]))
    c.box((-0.90, 2.06, 1.58), (0.90, 2.14, 1.66), GREY)
    c.box((-0.075, 1.98, 1.58), (0.075, 2.07, 1.70), BLK)                                        # магнитный компас под верхней рамой
    tquad(c, (0.062, 2.062, 1.578), (-0.062, 2.062, 1.578), (-0.062, 1.99, 1.578), (0.062, 1.99, 1.578), R_COMPASS)
    # --- приборная доска с козырьком
    tilt = lambda p: np.array([p[0], p[1], p[2] + (p[1] - 0.98) * 0.14])
    c.box((-0.82, 0.98, 1.60), (0.82, 1.40, 2.28), BLK, tilt)
    PW, PH = R_PANEL[2], R_PANEL[3]
    def pp(px, py, dz=0.0):                                                                      # точка рисунка доски -> место в кабине (зритель видит +x слева)
        y = 1.395 - py / PH * 0.41
        return (0.82 - px / PW * 1.64, y, 1.598 + (y - 0.98) * 0.14 - dz)
    tquad(c, pp(0, 0), pp(PW, 0), pp(PW, PH), pp(0, PH), R_PANEL, 0.5)
    for r in SCREENS:
        tquad(e, pp(r[0], r[1], 0.003), pp(r[2], r[1], 0.003), pp(r[2], r[3], 0.003), pp(r[0], r[3], 0.003), r, 0.5)
    c.box((-0.90, 1.40, 1.50), (0.90, 1.445, 2.34), BLK)                                         # козырёк
    c.box((-0.90, 1.385, 1.48), (0.90, 1.45, 1.52), DGREY)
    for x in (-0.55, 0.0, 0.55): c.box((x - 0.09, 1.445, 1.95), (x + 0.09, 1.452, 2.20), (16, 16, 18))      # решётки обдува стекла
    c.box((0.52, 1.445, 1.62), (0.74, 1.47, 1.86), (30, 34, 44)); c.box((0.53, 1.47, 1.63), (0.73, 1.474, 1.85), (232, 230, 220))      # планшет с картой на козырьке
    # --- центральный пульт между креслами: наклонный, с радиостанциями
    def ped(p):
        t = (p[2] - 0.92) / (1.66 - 0.92)
        return np.array([p[0], p[1] if p[1] < 0.7 else 0.84 + 0.16 * t, p[2]])
    c.box((-0.125, 0.60, 0.92), (0.125, 1.0, 1.66), DGREY, ped)
    tquad(c, (0.115, 1.002, 1.66), (-0.115, 1.002, 1.66), (-0.115, 0.842, 0.92), (0.115, 0.842, 0.92), R_PED, 0.5)
    c.box((-0.125, 0.60, 1.66), (0.125, 1.0, 1.75), DGREY)
    # --- потолочный щиток с рычагами двигателя
    c.box((-0.215, 2.03, 0.80), (0.215, 2.125, 1.58), BLK)
    tquad(c, (0.20, 2.028, 0.82), (-0.20, 2.028, 0.82), (-0.20, 2.028, 1.56), (0.20, 2.028, 1.56), R_OVH, 0.5)
    for x, col in ((-0.07, YEL), (0.07, YEL)):
        c.tube((x, 2.03, 1.30), (x, 1.96, 1.25), 0.008, METAL, 6); c.tube((x - 0.02, 1.96, 1.25), (x + 0.02, 1.96, 1.25), 0.014, col, 8)
    c.tube((0.0, 2.03, 0.98), (0.0, 1.97, 0.92), 0.008, METAL, 6); c.tube((-0.025, 1.97, 0.92), (0.025, 1.97, 0.92), 0.014, RED, 8)      # тормоз винта
    # --- кресла
    def seat(x, z0):
        c.box((x - 0.20, 0.60, z0 + 0.08), (x + 0.20, 0.64, z0 + 0.46), METAL)
        for dx in (-0.16, 0.16): c.box((x + dx - 0.02, 0.64, z0 + 0.10), (x + dx + 0.02, 0.86, z0 + 0.42), DGREY)
        c.box((x - 0.24, 0.84, z0 + 0.0), (x + 0.24, 0.88, z0 + 0.52), BLK)
        tbox(c, (x - 0.24, 0.88, z0 + 0.02), (x + 0.24, 1.00, z0 + 0.52), R_FABRIC, lambda p: np.array([p[0], p[1] - (0.03 if p[2] > z0 + 0.3 and p[1] > 0.9 else 0.0), p[2]]), 0.5, "xXYZ")
        for dx in (-0.245, 0.215): c.box((x + dx, 0.90, z0 + 0.04), (x + dx + 0.03, 1.035, z0 + 0.48), (38, 42, 56))      # боковые валики
        lean = lambda p: np.array([p[0], p[1], p[2] - (p[1] - 0.98) * 0.13])
        c.box((x - 0.25, 0.96, z0 - 0.06), (x + 0.25, 1.72, z0 - 0.02), BLK, lean)                                        # чашка спинки
        tbox(c, (x - 0.24, 0.98, z0 - 0.02), (x + 0.24, 1.70, z0 + 0.07), R_FABRIC, lean, 0.5, "xXYZ")
        for dx in (-0.245, 0.215): c.box((x + dx, 1.02, z0 - 0.02), (x + dx + 0.03, 1.50, z0 + 0.10), (38, 42, 56), lean)
        for dx in (-0.07, 0.07): c.tube((x + dx, 1.69, z0 - 0.07), (x + dx, 1.78, z0 - 0.085), 0.012, METAL, 6)
        tbox(c, (x - 0.13, 1.76, z0 - 0.03), (x + 0.13, 1.96, z0 + 0.06), R_FABRIC, lean, 0.5)
        for dx in (-0.10, 0.10):                                                                                          # плечевые ремни
            c.box((x + dx - 0.022, 1.06, z0 + 0.071), (x + dx + 0.022, 1.70, z0 + 0.078), STRAP, lean)
        c.box((x - 0.05, 1.03, z0 + 0.074), (x + 0.05, 1.10, z0 + 0.088), METAL, lean)                                    # замок
        c.box((x - 0.24, 1.001, z0 + 0.10), (x + 0.24, 1.006, z0 + 0.145), STRAP)                                          # поясной ремень
    seat(0.45, 0.70); seat(-0.45, 0.70)
    # диван пассажиров
    tbox(c, (-0.88, 0.86, -1.18), (0.88, 1.00, -0.56), R_FABRIC, None, 0.5, "YZ")
    c.box((-0.88, 0.60, -1.18), (0.88, 0.86, -0.60), BLK)
    tbox(c, (-0.88, 1.00, -1.22), (0.88, 1.66, -1.10), R_FABRIC, lambda p: np.array([p[0], p[1], p[2] - (p[1] - 1.0) * 0.06]), 0.5, "YZ")
    for x in (-0.58, 0.0, 0.58):
        tbox(c, (x - 0.13, 1.68, -1.24), (x + 0.13, 1.88, -1.15), R_FABRIC, None, 0.5)
        c.box((x - 0.20, 1.001, -1.02), (x + 0.20, 1.006, -0.975), STRAP); c.box((x - 0.04, 1.004, -1.03), (x + 0.04, 1.02, -0.965), METAL)
    # --- органы управления: ручка циклического шага, «шаг-газ», педали
    for x in (-0.45, 0.45):
        limb(c, [(x, 0.60, 1.42), (x, 0.80, 1.40), (x, 1.04, 1.30)], 0.016, METAL, 8)
        c.tube((x, 0.60, 1.42), (x, 0.66, 1.42), 0.05, BLK, 10)                                  # чехол
        c.tube((x, 1.02, 1.31), (x, 1.17, 1.26), 0.026, BLK, 10); c.box((x - 0.03, 1.15, 1.235), (x + 0.03, 1.20, 1.285), BLK)
        c.box((x - 0.012, 1.20, 1.25), (x + 0.012, 1.215, 1.27), RED); c.box((x + 0.012, 1.185, 1.24), (x + 0.026, 1.205, 1.26), WHT)
        cx = x - 0.29 if x < 0 else x - 0.275                                                    # рычаг слева от кресла (для нас - справа: мы смотрим в +z)
        cx = x + 0.29 if x < 0 else x + 0.0
    for x in (-0.45 - 0.29, 0.45 - 0.29):                                                        # «шаг-газ» у левой руки каждого кресла (левая рука - на стороне +x)
        xx = x + 0.58
        limb(c, [(xx, 0.66, 0.74), (xx, 0.93, 1.16)], 0.018, METAL, 8)
        c.tube((xx, 0.90, 1.11), (xx, 0.955, 1.20), 0.027, BLK, 10)                              # вращающаяся рукоять газа
        c.box((xx - 0.035, 0.94, 1.19), (xx + 0.035, 1.00, 1.27), DGREY)                         # коробка с кнопками
        c.box((xx - 0.02, 1.00, 1.20), (xx - 0.005, 1.012, 1.215), RED); c.box((xx + 0.005, 1.00, 1.22), (xx + 0.02, 1.012, 1.235), YEL); c.box((xx - 0.01, 1.00, 1.245), (xx + 0.01, 1.016, 1.26), WHT)
        c.box((xx - 0.05, 0.60, 0.66), (xx + 0.05, 0.70, 0.84), BLK)
    for x in (-0.45, 0.45):
        for dx in (-0.13, 0.13):
            c.box((x + dx - 0.045, 0.68, 1.80), (x + dx + 0.045, 0.84, 1.815), METAL, lambda p: np.array([p[0], p[1], p[2] + (p[1] - 0.68) * 0.35]))
            for yy in (0.71, 0.75, 0.79): c.box((x + dx - 0.045, yy, 1.797 + (yy - 0.68) * 0.35), (x + dx + 0.045, yy + 0.012, 1.803 + (yy - 0.68) * 0.35), BLK)
            c.tube((x + dx, 0.76, 1.84), (x + dx * 0.5, 1.02, 2.02), 0.012, DGREY, 6)
    # --- пилот в правом (для зрителя) кресле: шлем с тёмным стеклом, оранжевый комбинезон, руки на ручках, ноги на педалях
    px, hy, hz = -0.45, 1.66, 0.90
    def helm(m):
        if m[2] > hz + 0.045 and hy - 0.065 < m[1] < hy + 0.035: return (20, 24, 34)            # светофильтр
        if m[2] > hz + 0.06 and m[1] <= hy - 0.065: return SKIN
        return WHT
    rings = []
    for k in range(9):
        t = -1 + 2 * k / 8.0; rr = max(0.03, math.sqrt(max(0.0, 1 - t * t))) * 0.15
        rings.append(ell(hz + t * 0.165, rr * 0.92, rr, cx=px, cy=hy, n=14))
    c.loft(rings, helm)
    for sx in (-1, 1): c.tube((px + sx * 0.125, hy - 0.02, hz - 0.01), (px + sx * 0.15, hy - 0.02, hz - 0.01), 0.055, (40, 42, 48), 10)      # наушники шлема
    c.tube((px + 0.13, hy - 0.06, hz + 0.02), (px + 0.05, hy - 0.10, hz + 0.15), 0.006, BLK, 5); c.box((px + 0.03, hy - 0.115, hz + 0.14), (px + 0.06, hy - 0.09, hz + 0.165), BLK)      # микрофон
    c.tube((px, 1.44, 0.87), (px, 1.54, 0.89), 0.055, SKIN, 8)
    c.loft([ring_y(y, rx, rz, px, cz, 12) for y, rx, rz, cz in ((1.00, 0.17, 0.12, 0.90), (1.15, 0.18, 0.125, 0.88), (1.34, 0.20, 0.12, 0.86), (1.45, 0.19, 0.10, 0.855), (1.49, 0.08, 0.07, 0.86))], ORG)
    c.box((px - 0.10, 1.10, 0.975), (px - 0.06, 1.46, 0.985), STRAP); c.box((px + 0.06, 1.10, 0.975), (px + 0.10, 1.46, 0.985), STRAP)       # его ремни
    limb(c, [(px - 0.20, 1.42, 0.87), (px - 0.24, 1.18, 1.00), (px - 0.03, 1.14, 1.24)], 0.048, ORG, 8)       # правая рука - на ручке циклического шага
    ball(c, (px - 0.01, 1.14, 1.27), 0.05, BLK, 8)
    limb(c, [(px + 0.20, 1.42, 0.87), (px + 0.27, 1.15, 0.98), (px + 0.29, 0.99, 1.14)], 0.048, ORG, 8)       # левая - на «шаг-газе»
    ball(c, (px + 0.29, 0.97, 1.17), 0.05, BLK, 8)
    for sx in (-1, 1):
        limb(c, [(px + sx * 0.10, 1.03, 0.92), (px + sx * 0.14, 1.06, 1.38), (px + sx * 0.13, 0.76, 1.74)], 0.065, ORG, 8)
        c.box((px + sx * 0.13 - 0.05, 0.66, 1.66), (px + sx * 0.13 + 0.05, 0.76, 1.86), BLK)                 # ботинок
    # --- гарнитуры: одна висит на крючке у нашей двери, одна лежит на диване
    def headset(o, yaw):
        cs, sn = math.cos(yaw), math.sin(yaw)
        T = lambda p: (o[0] + p[0] * cs + p[2] * sn, o[1] + p[1], o[2] - p[0] * sn + p[2] * cs)
        pts = [T((0.085 * math.cos(a), 0.085 * math.sin(a) * 1.15, 0)) for a in np.linspace(math.radians(-8), math.radians(188), 9)]
        limb(c, pts, 0.011, BLK, 6)
        for sx in (-1, 1):
            c.tube(T((sx * 0.07, -0.05, 0)), T((sx * 0.105, -0.05, 0)), 0.046, (40, 110, 60), 10); c.tube(T((sx * 0.06, -0.05, 0)), T((sx * 0.07, -0.05, 0)), 0.05, BLK, 10)
        c.tube(T((0.09, -0.07, 0)), T((0.05, -0.12, 0.09)), 0.005, BLK, 5)
    c.tube((0.88, 1.92, 0.26), (0.80, 1.94, 0.26), 0.008, METAL, 5)
    headset((0.80, 1.84, 0.26), math.pi / 2)
    headset((0.50, 1.07, -0.86), 0.5)
    parts = [c.part(TEX), e.part(TEX, mm.F_EMISSIVE)]
    ms.write("heli_cabin", parts)

# ---------------------------------------------------------------- лыжи, палки, след
def skis():
    g = G()
    SKI, SKI2, BLK, BOOT, BUCK, POLE, GLOVE = (214, 36, 40), (250, 250, 250), (26, 27, 30), (48, 52, 62), (230, 190, 40), (190, 194, 200), (30, 32, 38)
    for sx in (-0.16, 0.16):
        zs = [-0.86, -0.80, -0.3, 0.30, 0.70, 0.84, 0.93, 0.99]
        hw = [0.040, 0.050, 0.046, 0.046, 0.052, 0.050, 0.040, 0.018]
        ys = [0.012, 0.0, 0.0, 0.0, 0.0, 0.018, 0.055, 0.105]
        for k in range(len(zs) - 1):                                      # полотно лыжи с загнутым носком
            a = (sx - hw[k], ys[k] + 0.02, zs[k]); b = (sx + hw[k], ys[k] + 0.02, zs[k]); c2 = (sx + hw[k + 1], ys[k + 1] + 0.02, zs[k + 1]); d2 = (sx - hw[k + 1], ys[k + 1] + 0.02, zs[k + 1])
            col = SKI2 if k in (2,) else SKI
            g.quad(a, d2, c2, b, col)
            a0, b0, c0, d0 = [(p[0], p[1] - 0.02, p[2]) for p in (a, b, c2, d2)]
            g.quad(a0, b0, c0, d0, BLK); g.quad(a, a0, d0, d2, BLK); g.quad(b, c2, c0, b0, BLK)
        g.box((sx - 0.012, 0.0205, 0.34), (sx + 0.012, 0.0215, 0.66), SKI2)
        g.box((sx - 0.042, 0.02, -0.20), (sx + 0.042, 0.045, 0.20), BLK)                    # платформа крепления
        g.box((sx - 0.036, 0.045, 0.14), (sx + 0.036, 0.085, 0.22), (200, 204, 210))         # носок крепления
        g.box((sx - 0.036, 0.045, -0.24), (sx + 0.036, 0.10, -0.15), (200, 204, 210))        # пятка
        g.box((sx - 0.012, 0.10, -0.27), (sx + 0.012, 0.125, -0.17), SKI)
        g.box((sx - 0.05, 0.045, -0.15), (sx + 0.05, 0.14, 0.15), BOOT)                      # ботинок
        g.box((sx - 0.047, 0.14, -0.15), (sx + 0.047, 0.20, 0.06), BOOT, lambda p: np.array([p[0], p[1], p[2] + (p[1] - 0.14) * 0.3]))
        g.loft([ring_y(y, 0.055, 0.07, sx, cz, 10) for y, cz in ((0.18, -0.05), (0.30, -0.035), (0.42, -0.02))], BOOT)
        for y, cz in ((0.24, -0.04), (0.34, -0.03)): g.box((sx - 0.058, y, cz + 0.02), (sx + 0.058, y + 0.022, cz + 0.075), BUCK)
        g.box((sx - 0.03, 0.10, 0.02), (sx + 0.03, 0.118, 0.12), BUCK)
        g.loft([ring_y(y, 0.064, 0.078, sx, cz, 10) for y, cz in ((0.40, -0.02), (0.50, -0.03), (0.58, -0.05))], (30, 44, 84))      # низ штанины поверх ботинка
    # палки в руках: видны внизу кадра
    for sx in (-1, 1):
        hand = np.array([sx * 0.42, 0.90, -0.22]); tip = np.array([sx * 0.56, 0.14, -1.00])
        g.tube(tuple(hand + (hand - tip) * 0.10), tuple(tip), 0.009, POLE, 6)
        g.tube(tuple(hand + (hand - tip) * 0.12), tuple(hand - (hand - tip) * 0.06), 0.017, BLK, 8)
        ball(g, tuple(hand), 0.046, GLOVE, 8)
        g.tube(tuple(hand + np.array([-sx * 0.01, 0.0, -0.04])), tuple(hand + np.array([-sx * 0.03, 0.05, -0.22])), 0.040, (30, 44, 84), 8)      # манжета куртки
    ms.write("alp_ski", [g.part(TEX)])
    # отрезок лыжни: полоса 1 x 1 м в плоскости xz (x - поперёк, z - вдоль), рисунок - канавка
    for name, rect in (("ski_track", R_TRACK), ("ski_scrape", R_SCRAPE)):
        t = G(); tquad(t, (-0.5, 0, 0), (0.5, 0, 0), (0.5, 0, 1), (-0.5, 0, 1), rect, 3.0)
        ms.write(name, [t.part(TEX)])
    p = G()
    for k in range(3):
        a = k * 2.1; ball(p, (0.35 * math.cos(a), 0.2 * math.sin(a * 1.7), 0.35 * math.sin(a)), 0.55 + 0.1 * k, (212, 222, 240), 7)
    ms.write("ski_puff", [p.part(TEX)])

if __name__ == "__main__":
    cabin(); skis(); draw_atlas()
