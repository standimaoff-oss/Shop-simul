# ShopSim, шаг 5.72. Комнаты за стеклом для зданий-моделей Чунцина: маска комнат и стеклянные витрины первого этажа.
# Написан заново: скрипт шага 5.70 с тем же именем пропал из рабочей папки. Запись маски взята из шейдера cqRoom
# (src/main.cpp) и из уцелевших масок шага 5.70 (assets/models/cq_h_wfc_m.png и др.), так что новые здания выглядят так же.
#
# Сама «комната» - обманка: за стеклом нет ни стен, ни мебели. Шейдер по лучу взгляда считает, в какую стенку коробки
# комнаты луч попал бы, и берёт цвет из атласа комнат (с шага 5.74 - cq_rooms.jpg и прозрачность cq_rooms_a.png; 10 видов комнат, плоский слой мебели в глубине).
# Маска (512x512, та же развёртка, что у атласа здания) говорит шейдеру, где стекло и какая за ним комната:
#   G = вид * 32 + номер окна (0..15); G < 32 - не стекло (переплёт, камень): рисуется сам атлас;
#   R = место по ширине комнаты (1..255), B = место по высоте (0 - потолок, 255 - пол); R и B пишутся и под переплётом,
#       чтобы на краях стекла не было скачка.
# Виды: 1 офис, 2 торговый зал (одежда, косметика), 3 бутик / ювелирный, 4 книжный, 5 вестибюль, 6 жильё (гостиничный номер),
#       7 ресторан.
#
# make(atlas, name) -> (atlas2, mask): atlas - рисунок здания 1024x1024 (PIL RGB); atlas2 - он же со стеклянными витринами
# первого этажа и входом (нарисованные нейросетью витрины заменяются стеклом в переплёте: за ним будет комната).
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

# острова атласа (одни и те же у всех зданий-моделей, см. hero_build.py): x, y, ширина, высота в точках атласа 1024
ISL = {"tower": (8, 8, 288, 512), "tower2": (304, 8, 288, 512), "podium": (640, 8, 320, 320),
       "shop1": (8, 528, 300, 240), "shop2": (316, 528, 300, 240), "entry": (624, 528, 300, 240)}

OFFICE, MALL, SHOP, BOOKS, LOBBY, HOME, FOOD = 1, 2, 3, 4, 5, 6, 7

# что за стеклом у каждого здания, записано в hero_defs.py (ключ rooms): остров -> (вид, столбцов, рядов); у витрин - вид комнаты


def _lines(lum, axis, win=41, thr=9.0):
    """Переплёты - узкие прямые линии через весь остров: столбцы (axis=0) или строки, чья средняя яркость
    заметно отличается от соседей (от медианы в окне win)."""
    m = lum.mean(axis=axis)
    n = len(m); out = np.zeros(n, bool); h = win // 2
    for i in range(n):
        out[i] = abs(m[i] - np.median(m[max(0, i - h):min(n, i + h + 1)])) > thr
    return out


def _glass(a, solid):
    """Где на рисунке стекло. solid - сплошное остекление (башня): не стекло только переплёты-линии.
    Иначе (окно в каменной раме) не стекло ещё и светлый камень (светлый и не синий)."""
    r, g, b = [a[..., k].astype(np.float32) for k in range(3)]
    lum = 0.30 * r + 0.59 * g + 0.11 * b
    frame = np.zeros(lum.shape, bool)
    if solid:
        frame[:, _lines(lum, 0)] = True
        frame[_lines(lum, 1), :] = True
    else:
        stone = (lum > 138) & ((b - r) < 12)
        frame |= np.asarray(Image.fromarray(stone.astype(np.uint8) * 255).filter(ImageFilter.MedianFilter(7))) > 127
    return ~frame


def _storefront(d, x, y, w, h, frame, glass, entry):
    """Стеклянная витрина (или вход) на острове первого этажа; возвращает прямоугольник комнаты и список стёкол."""
    if entry: gx0, gy0, gx1, gy1 = x + 46, y + 32, x + w - 46, y + h - 20
    else: gx0, gy0, gx1, gy1 = x + 14, y + 46, x + w - 14, y + h - 24
    d.rectangle([gx0 - 5, gy0 - 5, gx1 + 5, gy1 + 5], fill=frame)
    d.rectangle([gx0, gy0, gx1, gy1], fill=glass)
    tr = gy0 + int((gy1 - gy0) * 0.24)                    # фрамуга
    W = gx1 - gx0
    vs = [gx0 + W // 3, gx0 + 2 * W // 3] if not entry else [gx0 + W // 4, gx0 + 3 * W // 4]
    d.rectangle([gx0, tr - 2, gx1, tr + 2], fill=frame)
    for vx in vs: d.rectangle([vx - 2, gy0, vx + 2, gy1], fill=frame)
    cx = (gx0 + gx1) // 2                                 # двустворчатая дверь посередине
    d.rectangle([cx - 1, tr, cx + 1, gy1], fill=frame)
    hy0, hy1 = tr + int((gy1 - tr) * 0.38), tr + int((gy1 - tr) * 0.66)
    for hx in (cx - 9, cx + 7): d.rectangle([hx, hy0, hx + 2, hy1], fill=(196, 198, 200))
    panes = []
    xs = [gx0] + vs + [gx1]
    for i in range(len(xs) - 1):
        x0, x1 = xs[i] + (3 if i else 0), xs[i + 1] - (3 if i < len(xs) - 2 else 0)
        panes.append((x0, gy0, x1, tr - 3))
        if i == 1:                                        # средний пролёт: две створки, ручки - не стекло
            panes.append((x0, tr + 3, cx - 12, gy1)); panes.append((cx - 5, tr + 3, cx - 2, gy1))
            panes.append((cx + 2, tr + 3, cx + 5, gy1)); panes.append((cx + 12, tr + 3, x1, gy1))
            panes.append((cx - 12, tr + 3, cx - 5, hy0 - 2)); panes.append((cx - 12, hy1 + 3, cx - 5, gy1))
            panes.append((cx + 5, tr + 3, cx + 12, hy0 - 2)); panes.append((cx + 5, hy1 + 3, cx + 12, gy1))
        else: panes.append((x0, tr + 3, x1, gy1))
    return (gx0, gy0, gx1, gy1), panes


def make(atlas, name, night=None):
    import os, sys
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from hero_defs import HEROES
    hero = HEROES[name]; rr = hero["rooms"]; pal = hero["pal"]
    df = dict(rr); df["tower2"] = rr["tower"]
    df["frame"] = tuple(int(v * 0.3 + 40) for v in pal["frame"]); df["glass"] = (22, 25, 30)
    atlas = atlas.convert("RGB").copy()
    S = atlas.size[0]; assert S == 1024
    d = ImageDraw.Draw(atlas)
    R = np.zeros((S, S), np.float32); B = np.zeros((S, S), np.float32); G = np.zeros((S, S), np.uint8)
    stat = {}

    def room(rx0, ry0, rx1, ry1, clip, pad=6):
        """Место в комнате: R по ширине, B по высоте; с запасом вокруг (под переплётом и камнем), но не дальше clip."""
        x0, y0, x1, y1 = max(clip[0], rx0 - pad), max(clip[1], ry0 - pad), min(clip[2], rx1 + pad), min(clip[3], ry1 + pad)
        xs = np.clip((np.arange(x0, x1) + 0.5 - rx0) / max(rx1 - rx0, 1), 0, 1)
        ys = np.clip((np.arange(y0, y1) + 0.5 - ry0) / max(ry1 - ry0, 1), 0, 1)
        R[y0:y1, x0:x1] = 1.0 + xs[None, :] * 254.0
        B[y0:y1, x0:x1] = ys[:, None] * 255.0

    # 1. витрины первого этажа и вход: стекло рисуется скриптом
    wid = 1
    for k in ("shop1", "shop2", "entry"):
        x, y, w, h = ISL[k]
        rr, panes = _storefront(d, x, y, w, h, df["frame"], df["glass"], k == "entry")
        room(*rr, clip=(x, y, x + w, y + h))
        for (x0, y0, x1, y1) in panes:
            if x1 > x0 and y1 > y0: G[y0:y1 + 1, x0:x1 + 1] = df[k] * 32 + wid
        stat[k] = df[k]; wid += 1

    # 2. этажи: стекло - по рисунку, комнаты - по сетке (столбцы x ряды на остров)
    a = np.asarray(atlas)
    for k, base in (("tower2", 0), ("tower", 4), ("podium", 12)):
        kind, nc, nr = df[k]
        x, y, w, h = ISL[k]
        if night is not None:                             # стекло - по разметке атласа (hero_tex.py пишет её в night_mask.png, канал R),
            nm = np.asarray(night.convert("RGB").resize((S, S), Image.NEAREST))[y:y + h, x:x + w, 0] > 127
            nm = np.asarray(Image.fromarray(nm.astype(np.uint8) * 255).filter(ImageFilter.MinFilter(3))) > 127
            crop = a[y:y + h, x:x + w].astype(np.float32); lum = 0.30 * crop[..., 0] + 0.59 * crop[..., 1] + 0.11 * crop[..., 2]
            fr = np.zeros(lum.shape, bool)                # ... минус переплёты, которые нейросеть дорисовала внутри стекла
            if hero["style"] != "punched" and k != "podium": fr[:, _lines(lum, 0)] = True; fr[_lines(lum, 1), :] = True
            gl = nm & ~fr
            if hero["style"] == "punched" and k != "podium":      # окна в стене: нейросеть рисует их крупнее разметки - стекло берём с рисунка
                big = np.asarray(Image.fromarray(nm.astype(np.uint8) * 255).filter(ImageFilter.MaxFilter(41))) > 127
                gl = _glass(a[y:y + h, x:x + w], solid=False) & big
                gl[:, _lines(lum, 0, 9, 14.0)] = False
        else: gl = _glass(a[y:y + h, x:x + w], solid=(k != "podium"))
        n = 0
        for j in range(nr):
            for i in range(nc):
                cx0, cx1 = x + round(w * i / nc), x + round(w * (i + 1) / nc)
                cy0, cy1 = y + round(h * j / nr), y + round(h * (j + 1) / nr)
                sub = gl[cy0 - y:cy1 - y, cx0 - x:cx1 - x]
                ys, xs = np.nonzero(sub)
                if len(xs) < 0.15 * sub.size: continue
                if nc == 1 or k == "podium":              # одно окно на ряд: комната - по границам стекла
                    rx0, rx1 = cx0 + int(xs.min()), cx0 + int(xs.max()) + 1
                    ry0, ry1 = cy0 + int(ys.min()), cy0 + int(ys.max()) + 1
                else:                                     # сплошное остекление: комната - ячейка сетки
                    rx0, rx1, ry0, ry1 = cx0, cx1, cy0, cy1
                room(rx0, ry0, rx1, ry1, clip=(cx0, cy0, cx1, cy1))
                g = (kind[j % len(kind)] if isinstance(kind, tuple) else kind) * 32 + (base + n) % 16      # вид можно задать по рядам
                blk = G[cy0:cy1, cx0:cx1]; blk[sub] = g
                n += 1
        stat[k] = (kind, n)

    m = np.zeros((S, S, 3), np.uint8)
    m[..., 0] = np.clip(np.round(R), 0, 255); m[..., 1] = G; m[..., 2] = np.clip(np.round(B), 0, 255)
    # маска вдвое мельче атласа: R и B - среднее, G - точка стекла, только если все четыре точки - одно и то же стекло
    Rm = m[..., 0].reshape(S // 2, 2, S // 2, 2).astype(np.float32).mean((1, 3))
    Bm = m[..., 2].reshape(S // 2, 2, S // 2, 2).astype(np.float32).mean((1, 3))
    g4 = G.reshape(S // 2, 2, S // 2, 2)
    same = (g4.min((1, 3)) == g4.max((1, 3)))
    Gm = np.where(same, g4[:, 0, :, 0], 0).astype(np.uint8)
    out = np.dstack([np.round(Rm).astype(np.uint8), Gm, np.round(Bm).astype(np.uint8)])
    stat["glass_share"] = round(float((Gm > 31).mean()), 4)
    return atlas, Image.fromarray(out, "RGB"), stat


if __name__ == "__main__":
    import sys
    at, mk, st = make(Image.open(sys.argv[1]), sys.argv[2], Image.open(sys.argv[5]) if len(sys.argv) > 5 else None)
    if sys.argv[3].endswith(".png"): at.save(sys.argv[3])
    else: at.save(sys.argv[3], quality=84, optimize=True)
    mk.save(sys.argv[4], optimize=True)
    print("ROOMS_MASK", sys.argv[2], st)
