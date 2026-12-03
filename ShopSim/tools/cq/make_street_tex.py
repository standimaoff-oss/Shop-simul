# ShopSim, шаг 5.71. Чунцин: текстуры дорог, тротуаров и уличного декора. Всё рисуется здесь, без нейросети и чужих изображений.
#   python3 tools/cq/make_street_tex.py <assets>
#   models/cq_walk.jpg   - тротуарная плитка (повторяется каждые 2,4 м)
#   models/cq_curb.jpg   - гранит бортового камня
#   models/cq_tact.jpg   - жёлтая тактильная плитка (полоса для слепых вдоль тротуара)
#   models/cq_decor.png  - атлас декора: секция ограждения, таблички с названиями улиц, дорожные знаки, люк, огни светофоров, щит остановки
# REG - места в атласе (доли 0..1: u0, v0, u1, v1), ими пользуется tools/cq/roads3d.py.
import os, sys, math
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

S = 512
FONT = "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc"
NAMES = [("邹容路", "ZOURONG RD"), ("民权路", "MINQUAN RD"), ("民族路", "MINZU RD"), ("八一路", "BAYI RD"),
         ("五四路", "WUSI RD"), ("中华路", "ZHONGHUA RD"), ("五一路", "WUYI RD"), ("青年路", "QINGNIAN RD")]
PX = {"rail": (0, 0, 384, 128), "bus": (384, 0, 512, 128), "cross": (0, 384, 64, 448), "busstop": (64, 384, 128, 448), "limit": (128, 384, 192, 448),
      "nopark": (192, 384, 256, 448), "manhole": (256, 384, 320, 448), "grate": (320, 384, 384, 448), "ped_red": (384, 384, 448, 448), "ped_green": (448, 384, 512, 448),
      "l_red": (0, 448, 32, 480), "l_yel_off": (32, 448, 64, 480), "l_grn_off": (64, 448, 96, 480), "l_red_off": (96, 448, 128, 480), "l_grn": (128, 448, 160, 480),
      "post": (160, 448, 192, 480)}
for k, (zh, en) in enumerate(NAMES): PX["name_" + zh] = ((k % 2) * 256, 128 + (k // 2) * 64, (k % 2) * 256 + 256, 128 + (k // 2) * 64 + 64)
E = 1.5 / S
REG = {k: (v[0] / S + E, v[1] / S + E, v[2] / S - E, v[3] / S - E) for k, v in PX.items()}

def font(sz, idx=2): return ImageFont.truetype(FONT, sz, index=idx)
def ctext(d, box, s, f, fill):
    x0, y0, x1, y1 = box; bb = d.textbbox((0, 0), s, font=f)
    d.text(((x0 + x1) / 2 - (bb[0] + bb[2]) / 2, (y0 + y1) / 2 - (bb[1] + bb[3]) / 2), s, font=f, fill=fill)

def walker(d, cx, cy, h, col):
    """Фигурка идущего человека высотой h (для знака перехода и пешеходного светофора)."""
    r = h * 0.10; w = max(2, int(h * 0.09))
    d.ellipse([cx - r, cy - h * 0.5, cx + r, cy - h * 0.5 + 2 * r], fill=col)
    d.line([cx, cy - h * 0.28, cx - h * 0.04, cy + h * 0.05], fill=col, width=w + 1)
    d.line([cx - h * 0.04, cy + h * 0.05, cx - h * 0.2, cy + h * 0.46], fill=col, width=w); d.line([cx - h * 0.04, cy + h * 0.05, cx + h * 0.16, cy + h * 0.46], fill=col, width=w)
    d.line([cx, cy - h * 0.2, cx - h * 0.2, cy - h * 0.02], fill=col, width=w); d.line([cx, cy - h * 0.2, cx + h * 0.18, cy - h * 0.04], fill=col, width=w)

def standing(d, cx, cy, h, col):
    r = h * 0.10; w = max(2, int(h * 0.09))
    d.ellipse([cx - r, cy - h * 0.5, cx + r, cy - h * 0.5 + 2 * r], fill=col)
    d.rectangle([cx - h * 0.11, cy - h * 0.27, cx + h * 0.11, cy + h * 0.08], fill=col)
    d.line([cx - h * 0.06, cy + h * 0.08, cx - h * 0.06, cy + h * 0.46], fill=col, width=w); d.line([cx + h * 0.06, cy + h * 0.08, cx + h * 0.06, cy + h * 0.46], fill=col, width=w)

def lamp(d, box, col, on):
    x0, y0, x1, y1 = box; d.rectangle(box, fill=(18, 18, 20, 255)); c = col if on else tuple(int(v * 0.22) for v in col)
    d.ellipse([x0 + 3, y0 + 3, x1 - 4, y1 - 4], fill=c + (255,))
    if on: d.ellipse([x0 + 8, y0 + 8, x1 - 9, y1 - 9], fill=tuple(min(255, v + 60) for v in col) + (255,))

def decor():
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    # секция ограждения 3 x 1,05 м: белые стойки и перекладины, зелёная полоса сверху, частые прутья; между ними прозрачно
    x0, y0, x1, y1 = PX["rail"]; W = (236, 238, 236, 255); G = (38, 120, 84, 255)
    d.rectangle([x0, y0 + 6, x1 - 1, y0 + 17], fill=G); d.rectangle([x0, y0 + 18, x1 - 1, y0 + 25], fill=W); d.rectangle([x0, y1 - 22, x1 - 1, y1 - 15], fill=W)
    for k in range(0, 25):
        x = x0 + 8 + k * 15.3; d.rectangle([x, y0 + 25, x + 3, y1 - 22], fill=W)
    for x in (x0, x1 - 9): d.rectangle([x, y0, x + 8, y1 - 1], fill=W)
    d.rectangle([x0 + 150, y0 + 44, x0 + 234, y0 + 84], fill=(36, 96, 170, 255)); ctext(d, (x0 + 150, y0 + 44, x0 + 234, y0 + 84), "文明出行", font(18), (255, 255, 255, 255))
    # щит остановки: синий с белой схемой маршрутов
    x0, y0, x1, y1 = PX["bus"]; d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=(240, 242, 244, 255)); d.rectangle([x0, y0, x1 - 1, y0 + 30], fill=(28, 92, 168, 255))
    ctext(d, (x0, y0, x1, y0 + 30), "解放碑", font(20), (255, 255, 255, 255))
    for j, col in enumerate(((204, 40, 40), (30, 140, 80), (230, 150, 20), (90, 60, 160))):
        y = y0 + 44 + j * 20; d.rectangle([x0 + 8, y - 6, x0 + 30, y + 6], fill=col + (255,)); ctext(d, (x0 + 8, y - 7, x0 + 30, y + 6), str((401, 111, 262, 181)[j]), font(10), (255, 255, 255, 255))
        d.line([x0 + 36, y, x1 - 10, y], fill=col + (255,), width=2)
        for k in range(6): d.ellipse([x0 + 38 + k * 15, y - 3, x0 + 44 + k * 15, y + 3], fill=(255, 255, 255, 255), outline=col + (255,))
    # таблички с названиями улиц: синие, белые иероглифы и латиница
    for zh, en in NAMES:
        x0, y0, x1, y1 = PX["name_" + zh]; d.rounded_rectangle([x0 + 1, y0 + 1, x1 - 2, y1 - 2], 6, fill=(24, 78, 160, 255), outline=(250, 250, 250, 255), width=3)
        ctext(d, (x0, y0 + 2, x1, y0 + 40), zh, font(30), (255, 255, 255, 255)); ctext(d, (x0, y0 + 38, x1, y1 - 4), en, font(15), (255, 255, 255, 255))
    # знаки
    x0, y0, x1, y1 = PX["cross"]; d.rounded_rectangle([x0 + 1, y0 + 1, x1 - 2, y1 - 2], 5, fill=(26, 90, 180, 255), outline=(255, 255, 255, 255), width=2)
    d.polygon([(x0 + 32, y0 + 8), (x0 + 56, y0 + 54), (x0 + 8, y0 + 54)], fill=(255, 255, 255, 255)); walker(d, x0 + 32, y0 + 37, 30, (20, 20, 24, 255))
    x0, y0, x1, y1 = PX["busstop"]; d.ellipse([x0 + 1, y0 + 1, x1 - 2, y1 - 2], fill=(26, 90, 180, 255), outline=(255, 255, 255, 255), width=2); ctext(d, (x0, y0, x1, y1 - 2), "公交", font(22), (255, 255, 255, 255))
    x0, y0, x1, y1 = PX["limit"]; d.ellipse([x0 + 1, y0 + 1, x1 - 2, y1 - 2], fill=(255, 255, 255, 255), outline=(206, 30, 36, 255), width=7); ctext(d, (x0, y0, x1, y1 - 2), "30", font(28), (16, 16, 18, 255))
    x0, y0, x1, y1 = PX["nopark"]; d.ellipse([x0 + 1, y0 + 1, x1 - 2, y1 - 2], fill=(30, 80, 170, 255), outline=(206, 30, 36, 255), width=7); d.line([x0 + 14, y0 + 14, x1 - 15, y1 - 15], fill=(206, 30, 36, 255), width=7)
    # люк и решётка
    x0, y0, x1, y1 = PX["manhole"]; d.ellipse([x0 + 1, y0 + 1, x1 - 2, y1 - 2], fill=(66, 64, 62, 255), outline=(40, 40, 40, 255), width=3)
    for k in range(-4, 5): d.line([x0 + 32 + k * 6 - 14, y0 + 10, x0 + 32 + k * 6 + 14, y1 - 11], fill=(86, 84, 80, 255), width=1); d.line([x0 + 32 + k * 6 + 14, y0 + 10, x0 + 32 + k * 6 - 14, y1 - 11], fill=(52, 50, 48, 255), width=1)
    d.ellipse([x0 + 1, y0 + 1, x1 - 2, y1 - 2], outline=(40, 40, 40, 255), width=4); d.ellipse([x0 + 24, y0 + 24, x1 - 25, y1 - 25], fill=(58, 56, 54, 255), outline=(92, 90, 86, 255))
    x0, y0, x1, y1 = PX["grate"]; d.rectangle([x0, y0 + 10, x1 - 1, y1 - 11], fill=(30, 30, 32, 255), outline=(96, 96, 96, 255), width=3)
    for k in range(9): d.rectangle([x0 + 6 + k * 6, y0 + 14, x0 + 8 + k * 6, y1 - 15], fill=(110, 110, 108, 255))
    # пешеходный светофор: красный стоящий и зелёный идущий человек
    x0, y0, x1, y1 = PX["ped_red"]; d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=(14, 14, 16, 255)); standing(d, x0 + 32, y0 + 32, 46, (255, 52, 40, 255))
    x0, y0, x1, y1 = PX["ped_green"]; d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=(14, 14, 16, 255)); walker(d, x0 + 32, y0 + 32, 46, (40, 240, 110, 255))
    lamp(d, PX["l_red"], (255, 40, 30), True); lamp(d, PX["l_yel_off"], (255, 190, 30), False); lamp(d, PX["l_grn_off"], (30, 230, 90), False)
    lamp(d, PX["l_red_off"], (255, 40, 30), False); lamp(d, PX["l_grn"], (30, 230, 90), True)
    d.rectangle(PX["post"], fill=(232, 234, 232, 255))
    # цвет прозрачных мест - как у соседних непрозрачных (иначе при уменьшении текстуры по краям темнеет)
    a = np.array(im); solid = a[:, :, 3] > 0
    blur = np.array(Image.fromarray(a[:, :, :3] * solid[:, :, None]).filter(ImageFilter.GaussianBlur(4))).astype(np.float32)
    wgt = np.array(Image.fromarray((solid * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(4))).astype(np.float32) / 255.0
    a[:, :, :3] = np.where(solid[:, :, None], a[:, :, :3], np.clip(blur / np.maximum(wgt[:, :, None], 0.02), 0, 255).astype(np.uint8))
    return Image.fromarray(a, "RGBA")

def walk(rng):
    """Тротуар: мелкий серый кирпич 20 x 10 см вразбежку, отдельные камни темнее и розоватые; плитка 2,4 м -> 256 точек."""
    n = 256; a = np.zeros((n, n, 3), np.float32); bw, bh = n / 12.0, n / 24.0
    for j in range(24):
        for i in range(-1, 13):
            x0 = (i + (0.5 if j % 2 else 0.0)) * bw; y0 = j * bh; k = rng.random(); base = np.array([150, 148, 144], np.float32) + rng.normal(0, 5)
            if k < 0.16: base = np.array([168, 142, 132], np.float32) + rng.normal(0, 4)
            elif k < 0.30: base = base * 0.88
            xs = np.arange(int(math.floor(x0)), int(math.ceil(x0 + bw))) % n; ys = np.arange(int(y0), int(math.ceil(y0 + bh))) % n
            a[np.ix_(ys, xs)] = base
    seam = np.zeros((n, n), np.float32)
    for j in range(24): seam[int(j * bh) % n, :] = 1
    for j in range(24):
        for i in range(13):
            x = int((i + (0.5 if j % 2 else 0.0)) * bw) % n; seam[int(j * bh):int((j + 1) * bh), x] = 1
    a = a * (1 - 0.30 * seam[:, :, None]) + rng.normal(0, 3.0, (n, n, 1))
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))

def curb(rng):
    n = 128; a = np.full((n, n, 3), 172.0, np.float32) + rng.normal(0, 9.0, (n, n, 1)) + rng.normal(0, 2.0, (n, n, 3))
    sp = rng.random((n, n)) < 0.04; a[sp] *= 0.72
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.5))

def tact(rng):
    """Тактильная плитка 40 x 40 см: жёлтая, продольные рифы заменены точками (рисунок не зависит от направления тротуара)."""
    n = 64; im = Image.new("RGB", (n, n), (226, 176, 36)); d = ImageDraw.Draw(im)
    for j in range(4):
        for i in range(4):
            cx, cy = 8 + i * 16, 8 + j * 16; d.ellipse([cx - 4, cy - 3, cx + 4, cy + 5], fill=(170, 126, 20)); d.ellipse([cx - 4, cy - 4, cx + 4, cy + 4], fill=(244, 200, 60))
    d.line([0, 0, n, 0], fill=(180, 136, 26)); d.line([0, 0, 0, n], fill=(180, 136, 26))
    a = np.array(im).astype(np.float32) + rng.normal(0, 3.0, (n, n, 1))
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))

def main():
    out = os.path.join(sys.argv[1], "models"); rng = np.random.default_rng(571)
    walk(rng).save(os.path.join(out, "cq_walk.jpg"), quality=86, optimize=True)
    curb(rng).save(os.path.join(out, "cq_curb.jpg"), quality=86, optimize=True)
    tact(rng).save(os.path.join(out, "cq_tact.jpg"), quality=88, optimize=True)
    decor().save(os.path.join(out, "cq_decor.png"), optimize=True)
    print("STREET_TEX_OK", {k: os.path.getsize(os.path.join(out, k)) for k in ("cq_walk.jpg", "cq_curb.jpg", "cq_tact.jpg", "cq_decor.png")})

if __name__ == "__main__": main()
