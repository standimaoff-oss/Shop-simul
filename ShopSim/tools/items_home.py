# -*- coding: utf-8 -*-
"""ShopSim, шаг 5.15: предметы для квартиры, которые строятся кодом: ковры, шторы, «стенка», шкаф-купе,
кровати, письменный стол, стиральная машина, плоский телевизор, лампы, люстра, бра, полка, книги.
Вызывается из tools/make_models.py (proc="h:имя"): build(name, M) -> (части, полки или None).
Оси как в items_extra.py: X - ширина, Y - вверх, Z - глубина, перед предмета смотрит в +Z."""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import items_extra as X

M = None


def save(im, name, q=90):
    p = os.path.join(M.OUT, name)
    if name.endswith(".png"):
        im.save(p)
    else:
        im.convert("RGB").save(p, quality=q)
    return name


def wool(im, seed, amp=10, blur=0.6):
    """шерстяная фактура: мелкий шум + лёгкое размытие рисунка"""
    rng = np.random.default_rng(seed)
    a = np.asarray(im.convert("RGB").filter(ImageFilter.GaussianBlur(blur))).astype(np.float32)
    n = rng.normal(0, amp, a.shape[:2])[..., None]
    rows = (np.sin(np.arange(a.shape[0]) * 1.9) * 3.0)[:, None, None]
    return Image.fromarray(np.clip(a + n + rows, 0, 255).astype(np.uint8))


def diamond(d, cx, cy, rx, ry, col):
    d.polygon([(cx, cy - ry), (cx + rx, cy), (cx, cy + ry), (cx - rx, cy)], fill=col)


def star8(d, cx, cy, r, c1, c2):
    d.rectangle((cx - r * 0.72, cy - r * 0.72, cx + r * 0.72, cy + r * 0.72), fill=c1)
    diamond(d, cx, cy, r, r, c1)
    diamond(d, cx, cy, r * 0.5, r * 0.5, c2)


def carpet_tex(name, size, pal, seed):
    """советский ковёр: кайма в три полосы, поле со звёздами, ступенчатый медальон в центре. Рисуем четверть и зеркалим."""
    W, H = size
    qw, qh = W // 2, H // 2
    base, dark, cream, gold, blue = pal
    q = Image.new("RGB", (qw, qh), base)
    d = ImageDraw.Draw(q)
    b1, b2 = int(W * 0.055), int(W * 0.05)
    d.rectangle((0, 0, qw, qh), fill=dark)                                       # внешняя кайма
    step = b1 * 1.5
    for k in range(int(qh / step) + 2):
        diamond(d, b1 * 0.55, qh - k * step, b1 * 0.32, b1 * 0.5, cream)
        diamond(d, b1 * 0.55, qh - k * step, b1 * 0.14, b1 * 0.22, base)
    for k in range(int(qw / step) + 2):
        diamond(d, qw - k * step, b1 * 0.55, b1 * 0.5, b1 * 0.32, cream)
        diamond(d, qw - k * step, b1 * 0.55, b1 * 0.22, b1 * 0.14, base)
    d.rectangle((b1, b1, qw, qh), fill=cream)
    d.rectangle((b1 + 4, b1 + 4, qw, qh), fill=gold)                             # вторая полоса: зубцы
    x0 = b1 + 4
    for k in range(int(qh / (b2 * 0.9)) + 2):
        y = qh - k * b2 * 0.9
        d.polygon([(x0, y), (x0 + b2, y - b2 * 0.45), (x0, y - b2 * 0.9)], fill=dark)
    for k in range(int(qw / (b2 * 0.9)) + 2):
        x = qw - k * b2 * 0.9
        d.polygon([(x, x0), (x - b2 * 0.45, x0 + b2), (x - b2 * 0.9, x0)], fill=dark)
    f0 = b1 + 4 + b2
    d.rectangle((f0, f0, qw, qh), fill=cream)
    d.rectangle((f0 + 4, f0 + 4, qw, qh), fill=blue)
    d.rectangle((f0 + 12, f0 + 12, qw, qh), fill=cream)
    d.rectangle((f0 + 15, f0 + 15, qw, qh), fill=base)                           # поле
    fx, fy = f0 + 15, f0 + 15
    for k in range(5, 0, -1):                                                    # угол поля: ступенчатая четверть ромба
        r = k * W * 0.03
        col = [dark, gold, base, cream, blue][k % 5]
        d.polygon([(fx, fy), (fx + r * 1.5, fy), (fx, fy + r * 1.5)], fill=col)
    gx, gy = (qw - fx) / 3.0, (qh - fy) / 4.0                                     # звёзды по полю
    for i in range(3):
        for j in range(4):
            cx, cy = fx + gx * (i + 0.5), fy + gy * (j + 0.5)
            if (qw - cx) / (qw * 0.62) + (qh - cy) / (qh * 0.56) < 1.0:
                continue
            star8(d, cx, cy, W * 0.022, gold if (i + j) % 2 else cream, dark)
    for k, col in enumerate([dark, cream, blue, cream, dark, gold, base, cream, dark]):   # медальон
        s = 1.0 - k * 0.105
        rx, ry = qw * 0.60 * s, qh * 0.54 * s
        d.polygon([(qw, qh - ry), (qw - rx * 0.35, qh - ry * 0.62), (qw - rx * 0.35, qh - ry * 0.40), (qw - rx, qh), (qw, qh)], fill=col)
    star8(d, qw, qh, W * 0.05, gold, dark)
    im = Image.new("RGB", (W, H))
    im.paste(q, (0, 0))
    im.paste(q.transpose(Image.FLIP_LEFT_RIGHT), (qw, 0))
    im.paste(im.crop((0, 0, W, qh)).transpose(Image.FLIP_TOP_BOTTOM), (0, qh))
    return save(wool(im, seed), name)


def runner_tex(name):
    W, H = 128, 512
    im = Image.new("RGB", (W, H), (142, 34, 38))
    d = ImageDraw.Draw(im)
    for x0, x1, col in [(0, 10, (36, 72, 44)), (10, 14, (226, 200, 140)), (14, 26, (36, 72, 44)), (26, 30, (20, 20, 22))]:
        d.rectangle((x0, 0, x1, H), fill=col)
        d.rectangle((W - 1 - x1, 0, W - 1 - x0, H), fill=col)
    for k in range(9):
        diamond(d, W / 2, (k + 0.5) * H / 9, 12, 16, (226, 200, 140))
        diamond(d, W / 2, (k + 0.5) * H / 9, 5, 7, (36, 72, 44))
    return save(wool(im, 5), name)


def grey_tex(name):
    W, H = 256, 384
    im = Image.new("RGB", (W, H), (176, 176, 172))
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(3)
    for k in range(-8, 16):
        d.line((k * 40, 0, k * 40 + H * 0.6, H), fill=(128, 130, 132), width=3)
        d.line((k * 40 + H * 0.6, 0, k * 40, H), fill=(214, 212, 204), width=3)
    for _ in range(40):
        x, y = rng.integers(0, W), rng.integers(0, H)
        d.ellipse((x - 14, y - 14, x + 14, y + 14), fill=(168, 168, 166))
    d.rectangle((0, 0, W - 1, H - 1), outline=(96, 98, 102), width=7)
    return save(wool(im, 7, amp=12, blur=1.2), name)


def round_tex(name):
    S = 256
    im = Image.new("RGBA", (S, S), (150, 120, 86, 0))
    d = ImageDraw.Draw(im)
    cols = [(150, 96, 60), (206, 178, 132), (96, 120, 110), (206, 178, 132), (170, 70, 56), (224, 204, 168), (96, 120, 110), (150, 96, 60)]
    for k, c in enumerate(cols):
        r = S / 2 - 2 - k * (S / 2 - 6) / len(cols)
        d.ellipse((S / 2 - r, S / 2 - r, S / 2 + r, S / 2 + r), fill=c + (255,))
    a = np.asarray(im).astype(np.float32)
    a[..., :3] += np.random.default_rng(2).normal(0, 9, (S, S, 1))
    return save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGBA"), name)


def flat_rug(tex, w, d, uv=(0, 0, 1, 1), fl=0):
    P = []
    u0, v0, u1, v1 = uv
    # шаг 5.43: ковёр - плита толщиной 2 см с кромкой, а не лист в 1 см над полом (лист мерцал и просвечивал)
    T = 0.02
    q = M.quad_part([(-w / 2, T, d / 2), (w / 2, T, d / 2), (w / 2, T, -d / 2), (-w / 2, T, -d / 2)],
                    [(u0, v1), (u1, v1), (u1, v0), (u0, v0)], tex, fl)
    q["nrm"][:] = (0, 1, 0)
    P.append(q)
    e = 0.02
    for (a, b, n) in (((-w / 2, d / 2), (w / 2, d / 2), (0, 0, 1)), ((w / 2, -d / 2), (-w / 2, -d / 2), (0, 0, -1)),
                      ((w / 2, d / 2), (w / 2, -d / 2), (1, 0, 0)), ((-w / 2, -d / 2), (-w / 2, d / 2), (-1, 0, 0))):
        s = M.quad_part([(a[0], 0.0, a[1]), (b[0], 0.0, b[1]), (b[0], T, b[1]), (a[0], T, a[1])],
                        [(u0, v0), (u1, v0), (u1, v0 + e), (u0, v0 + e)], tex, fl)
        s["nrm"][:] = n
        P.append(s)
    return P


RED = ((150, 30, 36), (48, 16, 22), (232, 212, 168), (198, 150, 62), (30, 52, 92))
BROWN = ((122, 62, 40), (40, 26, 20), (230, 214, 176), (190, 140, 70), (60, 84, 70))


def carpet_red():
    t = carpet_tex("h_carpet_red.jpg", (384, 576), RED, 11)
    P = flat_rug(t, 2.0, 3.0)
    X.box(P, -1.0, 0, -1.5, 1.0, 0.011, 1.5, X.flat((70, 22, 26)))
    return P, None


def carpet_brown():
    t = carpet_tex("h_carpet_brown.jpg", (384, 512), BROWN, 12)
    P = flat_rug(t, 1.6, 2.2)
    X.box(P, -0.8, 0, -1.1, 0.8, 0.011, 1.1, X.flat((60, 36, 26)))
    return P, None


def carpet_wall():
    """ковёр на стену: тот же красный ковёр, повёрнутый длинной стороной по горизонтали, на рейке"""
    t = carpet_tex("h_carpet_red.jpg", (384, 576), RED, 11)
    P = []
    w, h = 2.3, 1.55
    P.append(M.quad_part([(-w / 2, 0, 0.014), (w / 2, 0, 0.014), (w / 2, h, 0.014), (-w / 2, h, 0.014)], [(0, 0), (0, 1), (1, 1), (1, 0)], t))
    X.box(P, -w / 2, 0, 0, w / 2, h, 0.013, X.flat((70, 22, 26)))
    X.box(P, -w / 2 - 0.03, h - 0.01, 0, w / 2 + 0.03, h + 0.025, 0.03, X.wood("dark"), (0, 0, 1, 0.1))
    return P, None


def carpet_runner():
    return flat_rug(runner_tex("h_runner.jpg"), 0.75, 2.6), None


def rug_grey():
    return flat_rug(grey_tex("h_rug_grey.jpg"), 1.6, 2.3), None


def rug_round():
    return flat_rug(round_tex("h_rug_round.png"), 1.5, 1.5, fl=M.F_ALPHA), None


# ----------------------------------------------------------------------------- шторы
def fabric_tex(name, base, pattern):
    W, H = 128, 256
    a = np.zeros((H, W, 3), np.float32)
    a[:] = np.array(base, np.float32)
    yy, xx = np.mgrid[0:H, 0:W]
    a *= (0.80 + 0.20 * np.cos(xx / W * 2 * np.pi * 4))[..., None]                # складки
    a *= (1.0 - 0.18 * (yy / H))[..., None]
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    if pattern == "flowers":
        rng = np.random.default_rng(4)
        for _ in range(46):
            x, y = int(rng.integers(0, W)), int(rng.integers(0, H))
            c = [(206, 120, 110), (226, 206, 150), (150, 170, 130)][int(rng.integers(0, 3))]
            for k in range(5):
                an = k * 1.2566
                d.ellipse((x + 4 * np.cos(an) - 2, y + 4 * np.sin(an) - 2, x + 4 * np.cos(an) + 2, y + 4 * np.sin(an) + 2), fill=c)
    elif pattern == "stripes":
        for y in range(0, H, 22):
            d.rectangle((0, y, W, y + 3), fill=tuple(int(v * 0.72) for v in base))
    return save(im.filter(ImageFilter.GaussianBlur(0.5)), name)


def curtains(kind):
    base, pat = {"beige": ((214, 196, 160), "flowers"), "blue": ((92, 116, 150), "stripes"), "green": ((104, 132, 100), "plain")}[kind]
    t = fabric_tex("h_curtain_%s.jpg" % kind, base, pat)
    P = []
    W, H, top = 2.5, 2.32, 2.36
    X.box(P, -W / 2 - 0.04, top - 0.045, 0.0, W / 2 + 0.04, top, 0.11, X.wood("dark"), (0, 0, 1, 0.08))       # карниз
    for sgn in (-1, 1):                                                         # два полотна в складку
        xa, xb = sgn * W / 2, sgn * (W / 2 - 0.62)
        n = 10
        for k in range(n):
            x0, x1 = xa + (xb - xa) * k / n, xa + (xb - xa) * (k + 1) / n
            z0, z1 = (0.085 if k % 2 == 0 else 0.035), (0.035 if k % 2 == 0 else 0.085)
            pts = [(x0, 0.04, z0), (x1, 0.04, z1), (x1, top - 0.045, z1), (x0, top - 0.045, z0)]
            if sgn > 0:
                pts = [pts[1], pts[0], pts[3], pts[2]]
            u0, u1 = k / n, (k + 1) / n
            uv = [(u0, 1), (u1, 1), (u1, 0), (u0, 0)]
            if sgn > 0:
                uv = [uv[1], uv[0], uv[3], uv[2]]
            P.append(M.quad_part(pts, uv, t, M.F_TWOSIDED))
    lam = [(-W / 2, top - 0.30, 0.10), (W / 2, top - 0.30, 0.10), (W / 2, top - 0.02, 0.10), (-W / 2, top - 0.02, 0.10)]   # ламбрекен
    P.append(M.quad_part(lam, [(0, 0.16), (3, 0.16), (3, 0), (0, 0)], t, M.F_TWOSIDED))
    return P, None


# ----------------------------------------------------------------------------- «стенка» и шкафы
def lacquer(name, base):
    src = Image.open(os.path.join(M.OUT, X.wood("oak"))).convert("RGB").resize((256, 256))
    a = np.asarray(src).astype(np.float32)
    g = a.mean(2, keepdims=True) / 150.0
    a = g * np.array(base, np.float32)
    yy, xx = np.mgrid[0:256, 0:256]
    a += (np.exp(-((xx - yy * 0.4 - 60) / 26.0) ** 2) * 34)[..., None]           # блик лака
    return save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), name)


def display_tex():
    """сервант за стеклом: полки с хрусталём и сервизом"""
    W, H = 256, 128
    im = Image.new("RGB", (W, H), (58, 40, 30))
    d = ImageDraw.Draw(im)
    d.rectangle((6, 6, W - 7, H - 7), fill=(196, 206, 210))
    for y in (H // 2, H - 10):
        d.rectangle((6, y - 3, W - 7, y), fill=(226, 236, 240))
    rng = np.random.default_rng(8)
    for row, yb in enumerate((H // 2 - 3, H - 13)):
        x = 14
        while x < W - 26:
            w = int(rng.integers(10, 22)); h = int(rng.integers(16, 40))
            kind = int(rng.integers(0, 3))
            if kind == 0:       # бокал
                d.polygon([(x, yb - h), (x + w, yb - h), (x + w * 0.6, yb - h * 0.45), (x + w * 0.4, yb - h * 0.45)], fill=(238, 246, 250), outline=(150, 170, 180))
                d.line((x + w / 2, yb - h * 0.45, x + w / 2, yb), fill=(170, 186, 196), width=2)
                d.line((x + 2, yb, x + w - 2, yb), fill=(170, 186, 196), width=2)
            elif kind == 1:     # чашка с блюдцем
                d.rectangle((x, yb - 12, x + w, yb - 2), fill=(250, 250, 246), outline=(60, 80, 150))
                d.line((x - 3, yb - 1, x + w + 3, yb - 1), fill=(60, 80, 150), width=2)
            else:               # ваза
                d.ellipse((x, yb - h, x + w, yb), fill=(214, 228, 236), outline=(140, 160, 176))
                for q in range(3):
                    d.line((x + 2 + q * w / 3, yb - h + 4, x + w / 3 + q * w / 3, yb - 3), fill=(250, 254, 255), width=1)
            x += w + int(rng.integers(6, 14))
    d.line((W // 2, 6, W // 2, H - 7), fill=(58, 40, 30), width=4)
    d.line((30, H - 12, 96, 8), fill=(236, 244, 248), width=2)
    d.line((170, H - 12, 226, 8), fill=(236, 244, 248), width=1)
    return save(im, "h_display.jpg")


def books_tex():
    W, H = 256, 128
    im = Image.new("RGB", (W, H), (36, 26, 20))
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(21)
    cols = [(120, 36, 36), (36, 60, 110), (40, 96, 70), (196, 170, 110), (90, 60, 40), (30, 30, 34), (150, 90, 40), (110, 110, 120), (130, 40, 80)]
    x = 2
    while x < W - 4:
        w = int(rng.integers(8, 20)); h = int(rng.integers(88, 122))
        c = cols[int(rng.integers(0, len(cols)))]
        d.rectangle((x, H - h, x + w - 1, H), fill=c)
        d.rectangle((x + 2, H - h + 12, x + w - 3, H - h + 16), fill=(226, 200, 130))
        d.rectangle((x + 2, H - 22, x + w - 3, H - 19), fill=(226, 200, 130))
        x += w
    return save(im, "h_books.jpg")


def handle(P, x, y, z, vert=True):
    c = X.flat((206, 180, 110))
    if vert:
        X.box(P, x - 0.008, y - 0.06, z, x + 0.008, y + 0.06, z + 0.022, c)
    else:
        X.box(P, x - 0.06, y - 0.008, z, x + 0.06, y + 0.008, z + 0.022, c)


def stenka():
    """мебельная стенка: шкаф, ниша под телевизор с сервантом наверху, книжные полки"""
    P = []
    wd = lacquer("h_lacquer.jpg", (112, 62, 36))
    wd2 = lacquer("h_lacquer2.jpg", (136, 80, 44))
    W, H, D = 3.0, 2.1, 0.55
    x0, zb, zf = -W / 2, -D / 2, D / 2
    cx0, cx1 = x0 + 0.76, x0 + 2.24                                               # середина: ниша под телевизор
    ny0, ny1 = 0.55, 1.47
    # шаг 5.43: корпус собран из частей вокруг настоящей ниши (раньше ниша была нарисована тёмной плашкой и телевизор в неё не вставал)
    X.box(P, x0 + 0.03, 0, zb + 0.03, x0 + W - 0.03, 0.06, zf - 0.06, X.flat((30, 22, 18)))   # цоколь
    X.box(P, x0, 0.06, zb, cx0, H, zf - 0.02, wd, (0, 0, 0.25, 1))                # левая секция
    X.box(P, cx1, 0.06, zb, x0 + W, H, zf - 0.02, wd, (0.75, 0, 1, 1))            # правая секция
    X.box(P, cx0, 0.06, zb, cx1, ny0, zf - 0.02, wd, (0.25, 0.7, 0.75, 1))        # тумба под нишей
    X.box(P, cx0, ny1, zb, cx1, H, zf - 0.02, wd, (0.25, 0, 0.75, 0.3))           # антресоль над нишей
    X.box(P, cx0, ny0, zb, cx1, ny1, zb + 0.02, wd2, (0.2, 0.2, 0.8, 0.8))        # задняя стенка ниши
    for k in range(2):                                                            # шкаф слева: две двери
        xa = x0 + 0.02 + k * 0.365
        X.box(P, xa, 0.08, zf - 0.02, xa + 0.355, H - 0.02, zf, wd2, (0.1, 0, 0.5, 1))
        handle(P, xa + (0.325 if k == 0 else 0.03), 1.05, zf)
    for k in range(3):
        xa = cx0 + k * (cx1 - cx0) / 3
        X.box(P, xa + 0.005, 0.08, zf - 0.02, xa + (cx1 - cx0) / 3 - 0.005, 0.53, zf, wd2, (0.2, 0.3, 0.7, 0.7))
        handle(P, xa + (cx1 - cx0) / 6, 0.44, zf, False)
    X.box(P, cx0 + 0.02, 1.49, zf - 0.02, cx1 - 0.02, H - 0.03, zf - 0.012, display_tex(), (0, 0, 1, 1))
    rx0, rx1 = x0 + 2.26, x0 + W - 0.02                                           # справа: двери внизу, книги, двери наверху
    X.box(P, rx0, 0.08, zf - 0.02, rx1, 0.62, zf, wd2, (0.5, 0, 0.9, 0.5))
    handle(P, rx0 + 0.06, 0.4, zf)
    X.box(P, rx0, 0.64, zf - 0.02, rx1, 1.62, zf - 0.012, books_tex(), (0, 0, 1, 1))
    for y in (0.96, 1.29):
        X.box(P, rx0, y - 0.012, zf - 0.02, rx1, y + 0.012, zf - 0.008, wd2, (0, 0, 1, 0.1))
    X.box(P, rx0, 1.64, zf - 0.02, rx1, H - 0.02, zf, wd2, (0.5, 0.5, 0.9, 1))
    handle(P, rx0 + 0.06, 1.74, zf)
    lv = [[ny0, cx0 + 0.02, zb + 0.03, cx1 - 0.02, zf - 0.03, ny1 - ny0 - 0.02], [H, x0, zb, x0 + W, zf, 0.35]]
    return P, lv


def wardrobe_slide():
    """шкаф-купе: зеркальная дверь и дверь под дерево в алюминиевых рамках"""
    P = []
    lt = X.wood("light")
    al = X.flat((188, 190, 194))
    W, H, D = 1.6, 2.3, 0.6
    X.box(P, -W / 2, 0, -D / 2, W / 2, H, D / 2 - 0.03, lt, (0, 0, 1, 1))
    X.box(P, -W / 2, 0.04, D / 2 - 0.03, 0.02, H - 0.04, D / 2 - 0.012, al)
    X.face(P, -W / 2 + 0.03, 0.07, -0.01, H - 0.07, D / 2 - 0.011, X.mirror_tex())
    X.box(P, -0.02, 0.04, D / 2 - 0.018, W / 2, H - 0.04, D / 2, al)
    X.face(P, 0.01, 0.07, W / 2 - 0.03, H - 0.07, D / 2 + 0.001, lt, (0.1, 0, 0.6, 1))
    X.box(P, -W / 2, 0, D / 2 - 0.03, W / 2, 0.04, D / 2, al)
    X.box(P, -W / 2, H - 0.04, D / 2 - 0.03, W / 2, H, D / 2, al)
    return P, None


def plaid_tex(name, c1, c2, c3):
    S = 128
    im = Image.new("RGB", (S, S), c1)
    d = ImageDraw.Draw(im)
    for k in range(0, S, 32):
        d.rectangle((k, 0, k + 12, S), fill=c2)
    ov = Image.new("RGB", (S, S), c1)
    d2 = ImageDraw.Draw(ov)
    for k in range(0, S, 32):
        d2.rectangle((0, k, S, k + 12), fill=c2)
    im = Image.blend(im, ov, 0.5)
    d = ImageDraw.Draw(im)
    for k in range(0, S, 32):
        d.line((k + 22, 0, k + 22, S), fill=c3, width=2)
        d.line((0, k + 22, S, k + 22), fill=c3, width=2)
    return save(wool(im, 9, amp=7), name)


def bed(width, kind):
    P = []
    wd = X.wood("oak") if kind == 0 else X.wood("dark")
    L = 2.02
    w = width / 2
    X.box(P, -w, 0.18, -L / 2, w, 0.32, L / 2, wd, (0, 0, 1, 0.3))                 # царги
    for sx in (-1, 1):
        for sz in (-1, 1):
            X.box(P, sx * w - sx * 0.07, 0, sz * L / 2 - sz * 0.07, sx * w, 0.18, sz * L / 2, wd, (0, 0, 0.2, 0.3))
    X.box(P, -w, 0.18, -L / 2 - 0.04, w, 0.95, -L / 2, wd, (0, 0, 1, 0.8))          # изголовье
    X.box(P, -w, 0.18, L / 2, w, 0.52, L / 2 + 0.03, wd, (0, 0, 1, 0.4))            # изножье
    X.box(P, -w + 0.03, 0.32, -L / 2 + 0.01, w - 0.03, 0.50, L / 2 - 0.01, X.flat((236, 234, 226)))      # матрас
    pl = plaid_tex("h_plaid%d.jpg" % kind, *([(70, 96, 140), (40, 60, 100), (220, 214, 190)] if kind == 0 else [(150, 132, 100), (104, 122, 90), (226, 220, 200)]))
    X.box(P, -w + 0.01, 0.34, -L / 2 + 0.62, w - 0.01, 0.545, L / 2 - 0.005, pl, (0, 0, width / 0.8, 1.6))   # одеяло
    npil = 1 if width < 1.2 else 2
    for k in range(npil):
        cx = 0 if npil == 1 else (k - 0.5) * width * 0.5
        X.box(P, cx - 0.30, 0.50, -L / 2 + 0.08, cx + 0.30, 0.60, -L / 2 + 0.50, X.flat((246, 244, 238)))
        X.box(P, cx - 0.26, 0.60, -L / 2 + 0.12, cx + 0.26, 0.635, -L / 2 + 0.46, X.flat((240, 238, 230)))
    return P, None


def desk():
    P = []
    wd = X.wood("light")
    X.box(P, -0.6, 0.72, -0.3, 0.6, 0.75, 0.3, wd, (0, 0, 1, 0.5))
    X.box(P, -0.6, 0, -0.3, -0.575, 0.72, 0.3, wd, (0, 0, 0.1, 1))
    X.box(P, 0.18, 0.06, -0.29, 0.6, 0.72, 0.28, wd, (0.5, 0, 1, 1))
    X.box(P, -0.575, 0.3, -0.29, 0.18, 0.7, -0.275, wd, (0, 0, 1, 0.4))
    for k in range(3):
        y = 0.1 + k * 0.205
        X.box(P, 0.195, y, 0.28, 0.585, y + 0.19, 0.295, wd, (0.1, 0.1 + k * 0.3, 0.9, 0.35 + k * 0.3))
        X.box(P, 0.33, y + 0.09, 0.295, 0.45, y + 0.105, 0.315, X.flat((60, 62, 66)))
    return P, [[0.75, -0.6, -0.3, 0.6, 0.3, 9.0]]


def washer():
    S = 256
    im = Image.new("RGB", (S, S), (240, 240, 238))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, S, 46), fill=(226, 228, 230))
    d.rectangle((14, 12, 84, 36), fill=(206, 210, 214), outline=(150, 154, 160))
    d.ellipse((150, 8, 182, 40), fill=(250, 250, 250), outline=(120, 124, 130), width=3)
    d.rectangle((196, 14, 240, 34), fill=(24, 40, 36))
    d.text((204, 16), "1:25", fill=(120, 255, 170))
    d.ellipse((48, 66, 208, 226), fill=(200, 204, 210), outline=(140, 144, 150), width=4)
    d.ellipse((70, 88, 186, 204), fill=(40, 52, 66), outline=(90, 96, 104), width=5)
    d.pieslice((70, 88, 186, 204), 200, 320, fill=(70, 90, 112))
    d.rectangle((0, 236, S, S), fill=(214, 216, 218))
    front = save(im, "h_washer.jpg")
    P = []
    wh = X.flat((240, 240, 238))
    X.box(P, -0.3, 0, -0.25, 0.3, 0.85, 0.24, wh)
    X.face(P, -0.3, 0, 0.3, 0.85, 0.241, front)
    return P, [[0.85, -0.3, -0.25, 0.3, 0.24, 9.0]]


def tv_flat():
    W, H = 384, 216
    yy, xx = np.mgrid[0:H, 0:W]
    a = np.zeros((H, W, 3), np.float32)
    a[..., 0] = 90 + 150 * (yy / H); a[..., 1] = 150 + 60 * (yy / H); a[..., 2] = 236 - 70 * (yy / H)
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    d.ellipse((250, 60, 310, 120), fill=(255, 240, 180))
    d.polygon([(0, 216), (0, 150), (90, 110), (170, 160), (250, 120), (384, 170), (384, 216)], fill=(52, 96, 70))
    d.polygon([(0, 216), (0, 180), (140, 150), (260, 190), (384, 160), (384, 216)], fill=(36, 70, 56))
    d.rectangle((0, 188, W, H), fill=(20, 40, 90))
    d.text((12, 194), "НОВОСТИ  ·  Самара +22°  ·  курс без изменений", fill=(255, 255, 255), font=X.font(13))
    d.rectangle((W - 62, 10, W - 12, 32), fill=(200, 30, 40))
    d.text((W - 37, 21), "ТВ-1", fill=(255, 255, 255), font=X.font(13), anchor="mm")
    scr = save(im, "h_tv_screen.jpg")
    P = []
    dk = X.flat((22, 23, 26))
    w, h = 0.98, 0.57
    X.box(P, -w / 2, 0.06, -0.02, w / 2, 0.06 + h, 0.02, dk)
    q = M.box_part(-w / 2 + 0.012, 0.072, 0.02, w / 2 - 0.012, 0.06 + h - 0.012, 0.022, (0, 0, 1, 1), scr, M.F_EMISSIVE)
    q["idx"] = q["idx"][:2]
    P.append(q)
    for sx in (-1, 1):
        X.box(P, sx * 0.34 - 0.02, 0, -0.1, sx * 0.34 + 0.02, 0.06, 0.1, dk)
    return P, None


# ----------------------------------------------------------------------------- свет
WARM = (255, 232, 186)


def lamp_table():
    P = []
    X.cyl(P, 0, 0, 0.075, 0, 0.02, X.flat((58, 96, 110)), n=12)
    X.cyl(P, 0, 0, 0.06, 0.02, 0.2, X.flat((58, 96, 110)), n=12, r1=0.035)
    X.cyl(P, 0, 0, 0.008, 0.2, 0.3, X.flat((190, 170, 110)), n=6)
    X.cyl(P, 0, 0, 0.15, 0.27, 0.44, X.flat(WARM), n=14, r1=0.09, fl=M.F_EMISSIVE | M.F_TWOSIDED, caps=False)
    return P, None


def lamp_shade():
    """торшер с тканевым абажуром"""
    P = []
    br = X.flat((150, 120, 70))
    X.cyl(P, 0, 0, 0.17, 0, 0.025, br, n=14)
    X.cyl(P, 0, 0, 0.014, 0.025, 1.42, br, n=6)
    X.cyl(P, 0, 0, 0.27, 1.33, 1.66, X.flat((255, 214, 150)), n=16, r1=0.17, fl=M.F_EMISSIVE | M.F_TWOSIDED, caps=False)
    X.cyl(P, 0, 0, 0.275, 1.30, 1.33, X.flat((170, 90, 50)), n=16, fl=M.F_TWOSIDED, caps=False)
    return P, None


def sconce():
    P = []
    br = X.flat((176, 150, 90))
    X.box(P, -0.05, 0.02, 0, 0.05, 0.16, 0.015, br)
    X.box(P, -0.008, 0.08, 0.015, 0.008, 0.096, 0.11, br)
    X.cyl(P, 0, 0.11, 0.008, 0.08, 0.17, br, n=6)
    X.cyl(P, 0, 0.11, 0.085, 0.15, 0.29, X.flat(WARM), n=12, r1=0.05, fl=M.F_EMISSIVE | M.F_TWOSIDED, caps=False)
    return P, None


def chandelier():
    """люстра на пять рожков; верх (потолок) в y = 0"""
    P = []
    br = X.flat((184, 156, 92))
    X.cyl(P, 0, 0, 0.06, -0.03, 0, br, n=10)
    X.cyl(P, 0, 0, 0.01, -0.38, -0.03, br, n=6)
    X.cyl(P, 0, 0, 0.05, -0.46, -0.38, br, n=10, r1=0.03)
    for k in range(5):
        a = k * 2 * np.pi / 5
        cx, cz = 0.25 * np.sin(a), 0.25 * np.cos(a)
        pts = [(0.03 * np.sin(a), -0.44, 0.03 * np.cos(a)), (cx, -0.47, cz), (cx, -0.455, cz), (0.03 * np.sin(a), -0.425, 0.03 * np.cos(a))]
        P.append(M.quad_part(pts, [(0, 0), (1, 0), (1, 1), (0, 1)], br, M.F_TWOSIDED))
        s, c = np.sin(a + np.pi / 2) * 0.008, np.cos(a + np.pi / 2) * 0.008
        pts = [(0.03 * np.sin(a) + s, -0.435, 0.03 * np.cos(a) + c), (cx + s, -0.465, cz + c), (cx - s, -0.465, cz - c), (0.03 * np.sin(a) - s, -0.435, 0.03 * np.cos(a) - c)]
        P.append(M.quad_part(pts, [(0, 0), (1, 0), (1, 1), (0, 1)], br, M.F_TWOSIDED))
        X.cyl(P, cx, cz, 0.014, -0.47, -0.42, br, n=6)
        X.cyl(P, cx, cz, 0.05, -0.42, -0.30, X.flat(WARM), n=10, r1=0.085, fl=M.F_EMISSIVE | M.F_TWOSIDED, caps=False)
    return P, None


def wall_shelf():
    P = []
    wd = X.wood("oak")
    X.box(P, -0.45, 0.14, 0, 0.45, 0.165, 0.22, wd, (0, 0, 1, 0.25))
    for sx in (-0.34, 0.34):
        P.append(M.quad_part([(sx, 0, 0.0), (sx, 0.14, 0.18), (sx, 0.14, 0.0)], [(0, 1), (1, 0), (0, 0)], X.flat((40, 40, 44)), M.F_TWOSIDED))
    return P, [[0.165, -0.45, 0.0, 0.45, 0.22, 0.45]]


def books_row():
    P = []
    rng = np.random.default_rng(31)
    cols = [(120, 36, 36), (36, 60, 110), (40, 96, 70), (196, 170, 110), (90, 60, 40), (30, 30, 34), (150, 90, 40), (130, 40, 80)]
    x = -0.19
    while x < 0.17:
        w = float(rng.uniform(0.022, 0.05)); h = float(rng.uniform(0.18, 0.25)); dd = float(rng.uniform(0.12, 0.16))
        X.box(P, x, 0, -dd / 2, x + w - 0.002, h, dd / 2, X.flat(cols[int(rng.integers(0, len(cols)))]))
        x += w
    return P, None


# ----------------------------------------------------------------------------- картины
def paint_tex(name, kind):
    """живопись «маслом»: пейзаж из пятен, размытый и с мазками. kind 0 - берёзовая роща (вертикальная), 1 - река на закате"""
    rng = np.random.default_rng(40 + kind)
    W, H = (192, 272) if kind == 0 else (288, 192)
    im = Image.new("RGB", (W, H))
    d = ImageDraw.Draw(im)
    if kind == 0:
        for y in range(H):                                   # небо и трава
            t = y / H
            c = (150 + 60 * (1 - t), 190 + 30 * (1 - t), 220) if t < 0.62 else (96 - 40 * (t - 0.62), 140 - 30 * (t - 0.62), 60)
            d.line((0, y, W, y), fill=tuple(int(v) for v in c))
        for _ in range(260):                                 # дальняя листва
            x, y, r = rng.integers(0, W), rng.integers(0, int(H * 0.6)), rng.integers(6, 16)
            g = int(rng.integers(90, 170))
            d.ellipse((x - r, y - r, x + r, y + r), fill=(int(g * 0.55), g, int(g * 0.3)) if rng.random() < 0.8 else (210, 190, 70))
        for k in range(7):                                   # стволы берёз
            x = int((k + 0.5) * W / 7 + rng.integers(-8, 8)); w = int(rng.integers(5, 10)); y1 = int(H * rng.uniform(0.72, 0.95))
            d.rectangle((x - w // 2, 0, x + w // 2, y1), fill=(232, 230, 222))
            for _ in range(10):
                yy = int(rng.integers(0, y1))
                d.rectangle((x - w // 2, yy, x + int(rng.integers(-1, w // 2)), yy + 2), fill=(40, 40, 40))
        for _ in range(120):
            x, y = rng.integers(0, W), rng.integers(int(H * 0.62), H)
            d.line((x, y, x + int(rng.integers(-3, 3)), y - int(rng.integers(3, 9))), fill=(60, int(rng.integers(110, 170)), 50), width=1)
        for _ in range(30):
            x, y = rng.integers(0, W), rng.integers(int(H * 0.7), H)
            d.ellipse((x - 2, y - 2, x + 2, y + 2), fill=(240, 220, 90) if rng.random() < 0.5 else (230, 230, 240))
    else:
        for y in range(H):
            t = y / H
            if t < 0.5: c = (250 - 90 * (0.5 - t) * 2, 170 + 30 * (0.5 - t) * 2 - 60 * t, 110 + 110 * (0.5 - t) * 2)
            else: c = (70, 92, 60)
            d.line((0, y, W, y), fill=tuple(int(np.clip(v, 0, 255)) for v in c))
        d.ellipse((W * 0.62 - 16, H * 0.42 - 16, W * 0.62 + 16, H * 0.42 + 16), fill=(255, 236, 170))       # солнце
        for _ in range(60):                                  # дальний лес
            x, r = rng.integers(0, W), rng.integers(8, 20)
            d.ellipse((x - r, H * 0.5 - r * 0.9, x + r, H * 0.5 + r * 0.5), fill=(40, int(rng.integers(60, 90)), 50))
        pts = [(W * 0.45, H * 0.52), (W * 0.75, H * 0.52), (W * 0.9, H * 0.7), (W * 1.0, H), (W * 0.2, H), (W * 0.5, H * 0.72)]
        d.polygon(pts, fill=(150, 150, 190))                 # река
        for _ in range(50):
            x, y = rng.integers(int(W * 0.3), int(W * 0.95)), rng.integers(int(H * 0.56), H)
            d.line((x, y, x + int(rng.integers(6, 18)), y), fill=(250, 200, 150), width=1)
        for _ in range(140):
            x, y = rng.integers(0, W), rng.integers(int(H * 0.55), H)
            d.line((x, y, x + int(rng.integers(-3, 3)), y - int(rng.integers(3, 8))), fill=(int(rng.integers(60, 120)), int(rng.integers(100, 150)), 50), width=1)
        d.polygon([(W * 0.08, H * 0.62), (W * 0.2, H * 0.50), (W * 0.32, H * 0.62)], fill=(110, 70, 50))    # избушка
        d.rectangle((W * 0.1, H * 0.62, W * 0.3, H * 0.74), fill=(140, 100, 66))
        d.rectangle((W * 0.17, H * 0.65, W * 0.22, H * 0.70), fill=(255, 220, 120))
    im = im.filter(ImageFilter.GaussianBlur(1.1))
    a = np.asarray(im).astype(np.float32)
    a += rng.normal(0, 7, a.shape[:2])[..., None]            # мазки и холст
    a[::3, :, :] *= 0.96
    return save(Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)), name)


def picture(kind):
    w, h = (0.60, 0.84) if kind == 0 else (0.90, 0.60)
    t = paint_tex("h_paint%d.jpg" % kind, kind)
    P = []
    fr = X.wood("dark") if kind == 0 else X.flat((176, 140, 70))
    b = 0.05
    P.append(M.quad_part([(-w / 2 + b, b, 0.012), (w / 2 - b, b, 0.012), (w / 2 - b, h - b, 0.012), (-w / 2 + b, h - b, 0.012)], [(0, 1), (1, 1), (1, 0), (0, 0)], t))
    X.box(P, -w / 2, 0, 0, -w / 2 + b, h, 0.03, fr, (0, 0, 0.1, 1))
    X.box(P, w / 2 - b, 0, 0, w / 2, h, 0.03, fr, (0, 0, 0.1, 1))
    X.box(P, -w / 2 + b, 0, 0, w / 2 - b, b, 0.03, fr, (0, 0, 1, 0.1))
    X.box(P, -w / 2 + b, h - b, 0, w / 2 - b, h, 0.03, fr, (0, 0, 1, 0.1))
    X.box(P, -w / 2 + b, b, 0, w / 2 - b, h - b, 0.008, X.flat((60, 50, 40)))
    return P, None


BUILD = {
    "picture_a": lambda: picture(0), "picture_b": lambda: picture(1),
    "carpet_red": carpet_red, "carpet_brown": carpet_brown, "carpet_wall": carpet_wall, "carpet_runner": carpet_runner,
    "rug_grey": rug_grey, "rug_round": rug_round,
    "curtains_beige": lambda: curtains("beige"), "curtains_blue": lambda: curtains("blue"), "curtains_green": lambda: curtains("green"),
    "stenka": stenka, "wardrobe_slide": wardrobe_slide, "bed_single": lambda: bed(0.9, 0), "bed_double": lambda: bed(1.6, 1),
    "desk": desk, "washer": washer, "tv_flat": tv_flat,
    "lamp_table": lamp_table, "lamp_shade": lamp_shade, "sconce": sconce, "chandelier": chandelier,
    "wall_shelf": wall_shelf, "books_row": books_row,
}


def build(name, module):
    global M
    M = module
    X.M = module
    if name in BUILD:
        parts, levels = BUILD[name]()
    else:                               # шаг 5.43: сантехника, кухня, прихожая
        import items_home2
        items_home2.M = module
        parts, levels = items_home2.BUILD2[name]()
    for p in parts:
        p["pos"] = p["pos"].astype(np.float32)
    return M.fix_winding(parts), levels
