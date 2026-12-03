#!/usr/bin/env python3
"""ShopSim, шаг 5.14: текстуры для станций экстренных служб, дворовых заборчиков и бетонных плит ПО-2.
Всё рисуется здесь (Pillow), сторонних материалов нет.
  svc_atlas.png  - вывески, таблички, щиты, флаги (раскладка должна совпадать с SVC_* в src/stations.inc)
  fence_yard.png - секция низкого сварного заборчика палисадника (с прозрачностью)
  fence_po2.jpg  - бетонная плита забора ПО-2 («ромбики»)
  road_decal.png - люки, решётки ливнёвки, заплатки и трещины асфальта (с прозрачностью)
"""
import os, math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.path.join(ROOT, "assets", "textures")
FB = os.path.join(ROOT, "assets", "fonts", "DejaVuSans-Bold.ttf")
FR = os.path.join(ROOT, "assets", "fonts", "DejaVuSans.ttf")


def font(sz, bold=True):
    return ImageFont.truetype(FB if bold else FR, sz)


def ctext(d, box, text, f, fill, dy=0):
    x0, y0, x1, y1 = box
    bb = d.textbbox((0, 0), text, font=f)
    d.text(((x0 + x1) / 2 - (bb[0] + bb[2]) / 2, (y0 + y1) / 2 - (bb[1] + bb[3]) / 2 + dy), text, font=f, fill=fill)


def fit(text, w, start, bold=True):
    sz = start
    while sz > 8:
        f = font(sz, bold)
        if f.getbbox(text)[2] <= w:
            return f
        sz -= 2
    return font(8, bold)


def noise(img, amp, seed):
    a = np.asarray(img).astype(np.float32)
    rs = np.random.RandomState(seed)
    n = rs.normal(0, amp, a.shape[:2])[:, :, None]
    a[..., :3] = np.clip(a[..., :3] + n, 0, 255)
    return Image.fromarray(a.astype(np.uint8), img.mode)


def atlas():
    S = 1024
    im = Image.new("RGB", (S, S), (60, 62, 66))
    d = ImageDraw.Draw(im)

    def board(y, bg, edge, fg, title, sub, emblem):
        d.rectangle([0, y, S - 1, y + 127], fill=edge)
        d.rectangle([6, y + 6, S - 7, y + 121], fill=bg)
        d.rectangle([12, y + 12, S - 13, y + 115], outline=fg, width=2)
        emblem(64, y + 64)
        f = fit(title, S - 170, 62)
        ctext(d, (128, y + 14, S - 20, y + 84), title, f, fg)
        ctext(d, (128, y + 80, S - 20, y + 116), sub, fit(sub, S - 200, 26, False), fg)

    def shield(cx, cy):       # геральдический щит с орлом-намёком
        d.polygon([(cx - 30, cy - 36), (cx + 30, cy - 36), (cx + 30, cy + 6), (cx, cy + 40), (cx - 30, cy + 6)], fill=(200, 40, 44), outline=(236, 200, 90))
        d.ellipse([cx - 14, cy - 22, cx + 14, cy + 6], fill=(236, 200, 90))
        d.polygon([(cx - 22, cy - 6), (cx, cy - 16), (cx + 22, cy - 6), (cx, cy + 18)], fill=(236, 200, 90))

    def cross(cx, cy, r=34, col=(214, 36, 40)):
        d.ellipse([cx - r - 8, cy - r - 8, cx + r + 8, cy + r + 8], fill=(245, 245, 242))
        w = r * 0.36
        d.rectangle([cx - w, cy - r, cx + w, cy + r], fill=col)
        d.rectangle([cx - r, cy - w, cx + r, cy + w], fill=col)

    def star(cx, cy):         # звезда МЧС: белая восьмиконечная с оранжевым кругом и синим треугольником
        pts = []
        for k in range(16):
            a = math.pi * k / 8
            r = 40 if k % 2 == 0 else 22
            pts.append((cx + r * math.sin(a), cy - r * math.cos(a)))
        d.polygon(pts, fill=(240, 240, 236))
        d.ellipse([cx - 19, cy - 19, cx + 19, cy + 19], fill=(240, 130, 30))
        d.polygon([(cx, cy - 15), (cx + 13, cy + 9), (cx - 13, cy + 9)], fill=(30, 60, 150))

    board(0, (26, 74, 160), (18, 46, 104), (245, 246, 250), "ОТДЕЛ ПОЛИЦИИ", "УПРАВЛЕНИЕ МВД РОССИИ ПО ГОРОДУ САМАРЕ", shield)
    board(128, (196, 32, 40), (130, 20, 26), (250, 248, 244), "СКОРАЯ МЕДИЦИНСКАЯ ПОМОЩЬ", "ПОДСТАНЦИЯ № 3  ·  ТЕЛЕФОН 103", cross)
    board(256, (104, 26, 24), (60, 14, 14), (240, 208, 120), "ПОЖАРНО-СПАСАТЕЛЬНАЯ ЧАСТЬ № 7", "ГЛАВНОЕ УПРАВЛЕНИЕ МЧС РОССИИ ПО САМАРСКОЙ ОБЛАСТИ", star)

    # ряд 384..512: четыре таблички 256x128
    def plate(i, bg, fg, l1, l2=None, edge=None):
        x = i * 256
        d.rectangle([x, 384, x + 255, 511], fill=edge or tuple(int(c * 0.6) for c in bg))
        d.rectangle([x + 5, 389, x + 250, 506], fill=bg)
        if l2:
            ctext(d, (x + 8, 392, x + 248, 452), l1, fit(l1, 228, 44), fg)
            ctext(d, (x + 8, 448, x + 248, 504), l2, fit(l2, 228, 30, False), fg)
        else:
            ctext(d, (x + 8, 392, x + 248, 504), l1, fit(l1, 220, 70), fg)
    plate(0, (26, 74, 160), (245, 246, 250), "КПП")
    plate(1, (26, 74, 160), (245, 246, 250), "ДЕЖУРНАЯ ЧАСТЬ", "круглосуточно  ·  102")
    plate(2, (245, 245, 240), (190, 30, 36), "ПРИЁМНОЕ", "вход для пациентов")
    plate(3, (200, 34, 30), (250, 246, 236), "ПОЖАРНЫЙ ЩИТ", "ПЩ-А  ·  101")

    # ряд 512..768: красный крест, доска у двери, стенд с объявлениями, пожарный щит
    d.rectangle([0, 512, 255, 767], fill=(246, 246, 243))
    cross(128, 640, 92)
    d.rectangle([256, 512, 511, 767], fill=(96, 20, 30))                       # доска учреждения (бордо с золотом)
    d.rectangle([266, 522, 501, 757], outline=(226, 190, 100), width=3)
    d.ellipse([356, 536, 412, 592], outline=(226, 190, 100), width=4)
    d.polygon([(384, 544), (398, 584), (370, 584)], fill=(226, 190, 100))
    for k, t in enumerate(["МВД РОССИИ", "ОТДЕЛ ПОЛИЦИИ № 4", "по Промышленному", "району г. Самары"]):
        ctext(d, (266, 604 + k * 36, 501, 640 + k * 36), t, fit(t, 216, 26, k < 2), (232, 198, 110))
    d.rectangle([512, 512, 767, 767], fill=(52, 84, 132))                      # стенд «Информация»
    d.rectangle([520, 520, 759, 556], fill=(236, 238, 242))
    ctext(d, (520, 520, 759, 556), "ИНФОРМАЦИЯ", font(24), (30, 60, 110))
    rnd = random.Random(5)
    for r in range(2):
        for c in range(3):
            x, y = 524 + c * 80, 566 + r * 100
            col = rnd.choice([(250, 250, 246), (246, 240, 214), (236, 244, 250)])
            d.rectangle([x, y, x + 70, y + 90], fill=col)
            d.rectangle([x + 6, y + 6, x + 64, y + 14], fill=rnd.choice([(190, 40, 40), (40, 70, 140), (40, 40, 44)]))
            for ln in range(8):
                d.line([x + 6, y + 22 + ln * 8, x + rnd.randint(40, 64), y + 22 + ln * 8], fill=(110, 112, 118), width=2)
    d.rectangle([768, 512, 1023, 767], fill=(196, 34, 30))                     # пожарный щит: лопата, багор, топор, ведро
    d.rectangle([774, 518, 1017, 761], outline=(250, 240, 220), width=3)
    d.line([810, 540, 810, 700], fill=(196, 150, 90), width=8)                 # лопата
    d.polygon([(792, 690), (828, 690), (824, 746), (810, 754), (796, 746)], fill=(60, 62, 66))
    d.line([858, 536, 858, 750], fill=(196, 150, 90), width=7)                 # багор
    d.line([858, 536, 858, 520], fill=(50, 50, 54), width=5)
    d.arc([858, 524, 884, 556], 180, 360, fill=(50, 50, 54), width=5)
    d.line([908, 560, 908, 730], fill=(196, 150, 90), width=8)                 # топор
    d.polygon([(900, 552), (946, 544), (952, 600), (900, 592)], fill=(60, 62, 66))
    d.polygon([(946, 632), (1006, 632), (996, 744), (956, 744)], fill=(214, 44, 38), outline=(120, 20, 18))   # ведро-конус
    d.arc([950, 606, 1002, 660], 180, 360, fill=(50, 50, 54), width=4)

    # ряд 768..1024
    d.rectangle([0, 768, 255, 895], fill=(248, 248, 244))                      # указатель пожарного гидранта
    d.rectangle([4, 772, 251, 891], outline=(200, 30, 30), width=8)
    ctext(d, (0, 772, 255, 840), "ПГ", font(60), (200, 30, 30))
    ctext(d, (0, 838, 255, 890), "К-150   4 м", font(26), (200, 30, 30))
    d.rectangle([0, 896, 255, 1023], fill=(248, 248, 244))                     # лента шлагбаума: красно-белые полосы
    for k in range(-2, 8):
        d.polygon([(k * 64, 1023), (k * 64 + 32, 1023), (k * 64 + 96, 896), (k * 64 + 64, 896)], fill=(206, 34, 34))
    for k, col in enumerate([(240, 240, 240), (36, 70, 170), (204, 40, 40)]):  # флаг России
        d.rectangle([256, 768 + k * 43, 511, 768 + (k + 1) * 43 + 1], fill=col)
    d.rectangle([256, 896, 511, 1023], fill=(34, 60, 150))                     # флаг МЧС (упрощённо)
    d.line([256, 896, 511, 1023], fill=(240, 130, 30), width=10)
    d.line([256, 1023, 511, 896], fill=(240, 130, 30), width=10)
    d.line([384, 896, 384, 1023], fill=(240, 130, 30), width=10)
    d.line([256, 960, 511, 960], fill=(240, 130, 30), width=10)
    star(384, 960)
    # номера ворот 1..4 в белых кругах
    for k in range(4):
        x, y = 512 + (k % 2) * 128, 768 + (k // 2) * 128
        d.rectangle([x, y, x + 127, y + 127], fill=(250, 250, 246))
        d.ellipse([x + 10, y + 10, x + 117, y + 117], outline=(190, 30, 30), width=8)
        ctext(d, (x, y, x + 127, y + 127), str(k + 1), font(70), (190, 30, 30), -4)
    # «Въезд запрещён» / «Стоянка служебного транспорта» / «Осторожно, выезд»
    d.rectangle([768, 768, 1023, 895], fill=(250, 220, 40))
    ctext(d, (768, 772, 1023, 832), "ОСТОРОЖНО!", fit("ОСТОРОЖНО!", 236, 40), (20, 20, 20))
    ctext(d, (768, 830, 1023, 892), "ВЫЕЗД СПЕЦТРАНСПОРТА", fit("ВЫЕЗД СПЕЦТРАНСПОРТА", 240, 26), (20, 20, 20))
    d.rectangle([768, 896, 1023, 1023], fill=(246, 246, 242))
    d.rectangle([772, 900, 1019, 1019], outline=(30, 60, 150), width=5)
    ctext(d, (768, 900, 1023, 960), "СТОЯНКА ТОЛЬКО", fit("СТОЯНКА ТОЛЬКО", 230, 30), (30, 60, 150))
    ctext(d, (768, 956, 1023, 1018), "ДЛЯ СЛУЖЕБНЫХ МАШИН", fit("ДЛЯ СЛУЖЕБНЫХ МАШИН", 236, 24), (30, 60, 150))
    im = noise(im, 3.0, 1)
    im.save(os.path.join(OUT, "svc_atlas.png"), optimize=True)


def fence_yard():
    # секция 2 м x 0.7 м: рамка из уголка, внутри - «солнышко» из прутка, как у советских дворовых оград
    W, H, K = 512, 180, 4
    im = Image.new("RGBA", (W * K, H * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    g = (58, 128, 66, 255)
    def ln(p, q, w): d.line([p[0] * K, p[1] * K, q[0] * K, q[1] * K], fill=g, width=w * K)
    ln((0, 6), (W, 6), 9); ln((0, H - 34), (W, H - 34), 8)
    for x in (5, W - 5): ln((x, 0), (x, H), 10)
    for x in (W // 4, W // 2, 3 * W // 4): ln((x, 6), (x, H - 34), 6)
    for c in range(4):                       # в каждой четверти - расходящиеся прутья
        x0, x1 = c * W / 4, (c + 1) * W / 4
        cx = (x0 + x1) / 2
        for k in range(-3, 4):
            ln((cx, H - 34), (cx + k * (x1 - x0) / 7.0, 8), 4)
        d.arc([(cx - 30) * K, (H - 34 - 30) * K, (cx + 30) * K, (H - 34 + 30) * K], 180, 360, fill=g, width=4 * K)
    im = im.resize((W, H), Image.LANCZOS)
    a = np.asarray(im).copy()
    rs = np.random.RandomState(3)
    n = rs.normal(0, 9, a.shape[:2])
    for c in range(3): a[..., c] = np.clip(a[..., c] + n, 0, 255)
    rust = rs.rand(H, W) > 0.965                      # облезшая краска
    a[rust & (a[..., 3] > 0), :3] = (112, 80, 60)
    canvas = np.zeros((256, 512, 4), np.uint8); canvas[..., :3] = (58, 128, 66)
    canvas[256 - H:, :, :] = a
    canvas[canvas[..., 3] == 0, :3] = (58, 128, 66)
    Image.fromarray(canvas, "RGBA").save(os.path.join(OUT, "fence_yard.png"), optimize=True)


def fence_po2():
    # плита 2.5 x 1.7 м (текстура 512x384): 4x3 выпуклых «пирамидки» в рамке, внизу - стакан и просвет
    W, H = 512, 384
    h = np.zeros((H, W), np.float32)
    x0, y0, x1, y1 = 26, 22, W - 26, H - 60
    cw, ch = (x1 - x0) / 4.0, (y1 - y0) / 3.0
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    for r in range(3):
        for c in range(4):
            cx, cy = x0 + (c + 0.5) * cw, y0 + (r + 0.5) * ch
            dx, dy = np.abs(xx - cx) / (cw / 2 - 5), np.abs(yy - cy) / (ch / 2 - 5)
            m = np.maximum(dx, dy)
            h = np.maximum(h, np.clip(1 - m, 0, 1) * 1.0)
    frame = (xx < x0 - 6) | (xx > x1 + 6) | (yy < y0 - 6) | (yy > y1 + 6)
    h[frame] = 0.55
    gx, gy = np.gradient(h)[1], np.gradient(h)[0]
    lum = 176 + (-gx * 900 - gy * 1500)
    lum = np.clip(lum, 96, 238)
    rs = np.random.RandomState(11)
    lum += rs.normal(0, 5, lum.shape)
    blot = Image.fromarray((rs.rand(H // 16, W // 16) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)
    lum += (np.asarray(blot).astype(np.float32) - 128) * 0.14
    streak = Image.fromarray((rs.rand(1, W // 6) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)
    lum -= np.clip(np.asarray(streak).astype(np.float32) - 150, 0, 255) * 0.22 * (yy / H)
    a = np.stack([lum * 1.0, lum * 0.985, lum * 0.95], -1)
    a[yy > H - 26] *= 0.72                              # низ плиты грязнее
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).save(os.path.join(OUT, "fence_po2.jpg"), quality=88)


def road_decal():
    # 512x512, четыре ячейки 256: люк, решётка ливнёвки, заплатка, трещины
    S, K = 512, 2
    im = Image.new("RGBA", (S * K, S * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    def P(*v): return [x * K for x in v]
    # люк
    d.ellipse(P(18, 18, 238, 238), fill=(52, 50, 48, 255))
    d.ellipse(P(30, 30, 226, 226), fill=(94, 88, 82, 255))
    d.ellipse(P(40, 40, 216, 216), fill=(70, 66, 62, 255))
    for k in range(12):
        a = math.pi * k / 6
        d.line(P(128 + 34 * math.cos(a), 128 + 34 * math.sin(a), 128 + 84 * math.cos(a), 128 + 84 * math.sin(a)), fill=(104, 98, 90, 255), width=7 * K)
    d.ellipse(P(100, 100, 156, 156), fill=(98, 92, 86, 255))
    d.ellipse(P(60, 120, 76, 136), fill=(24, 24, 24, 255)); d.ellipse(P(180, 120, 196, 136), fill=(24, 24, 24, 255))
    # решётка
    d.rectangle(P(276, 60, 492, 196), fill=(56, 54, 52, 255))
    d.rectangle(P(286, 70, 482, 186), fill=(20, 20, 20, 255))
    for k in range(9):
        x = 290 + k * 22
        d.rectangle(P(x, 70, x + 10, 186), fill=(84, 80, 76, 255))
    d.rectangle(P(286, 122, 482, 134), fill=(84, 80, 76, 255))
    # заплатка: тёмный свежий асфальт с неровным краем
    rnd = random.Random(8)
    pts = []
    for k in range(28):
        t = k / 28.0
        if t < 0.25: x, y = 20 + t * 4 * 216, 276
        elif t < 0.5: x, y = 236, 276 + (t - 0.25) * 4 * 216
        elif t < 0.75: x, y = 236 - (t - 0.5) * 4 * 216, 492
        else: x, y = 20, 492 - (t - 0.75) * 4 * 216
        pts.append(((x + rnd.uniform(-5, 5)) * K, (y + rnd.uniform(-5, 5)) * K))
    d.polygon(pts, fill=(66, 66, 70, 255))
    d.line(pts + [pts[0]], fill=(40, 40, 44, 255), width=3 * K)
    # трещины
    for s in range(5):
        x, y = rnd.uniform(280, 480), rnd.uniform(270, 300)
        p = [(x * K, y * K)]
        while y < 500:
            x = min(500, max(268, x + rnd.uniform(-16, 16))); y += rnd.uniform(8, 20)
            p.append((x * K, y * K))
            if rnd.random() < 0.12:
                bx, by = x, y
                q = [(bx * K, by * K)]
                for _ in range(rnd.randint(2, 5)):
                    bx = min(500, max(268, bx + rnd.uniform(-22, 22))); by = min(504, by + rnd.uniform(-4, 12)); q.append((bx * K, by * K))
                d.line(q, fill=(22, 22, 24, 170), width=2 * K)
        d.line(p, fill=(18, 18, 20, 200), width=rnd.choice([2, 3]) * K)
    im = im.resize((S, S), Image.LANCZOS)
    a = np.asarray(im).copy()
    rs = np.random.RandomState(4)
    n = rs.normal(0, 7, a.shape[:2])
    for c in range(3): a[..., c] = np.clip(a[..., c] + n, 0, 255)
    Image.fromarray(a, "RGBA").save(os.path.join(OUT, "road_decal.png"), optimize=True)




def recolor_fire():
    """Пожарная машина из набора grab3d лососево-розовая; перекрашиваем кузов в насыщенный красный (повторный запуск безвреден)."""
    p = os.path.join(ROOT, "assets", "models", "v_fire_b.png")
    a = np.asarray(Image.open(p).convert("RGB")).astype(np.float32)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    m = (r > 170) & (g > 70) & (g < 160) & (b > 60) & (b < 150) & (r - g > 60)
    k = (r[m] / 240.0)[:, None]
    a[m] = np.clip(k * np.array([204.0, 30.0, 24.0]), 0, 255)
    Image.fromarray(a.astype(np.uint8)).quantize(96).save(p, optimize=True)
    print("v_fire_b.png", int(m.sum()), "px")


if __name__ == "__main__":
    atlas(); fence_yard(); fence_po2(); road_decal()
    for n in ("svc_atlas.png", "fence_yard.png", "fence_po2.jpg", "road_decal.png"):
        print(n, os.path.getsize(os.path.join(OUT, n)))
    recolor_fire()
