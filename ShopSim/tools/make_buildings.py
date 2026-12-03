#!/usr/bin/env python3
"""ShopSim, шаг 5.20: жилые дома из готовых 3D-моделей.

Исходник: «Soviet Panel Apartment House 3D» (GGBotNet, CC0, OpenGameArt) - секция девятиэтажного панельного дома
с фототекстурой. Из неё делаются секции на любое число этажей: лишние этажи вырезаются, недостающие - повторяются
(текстура при этом не растягивается). Крыльцо модели убирается: у игры свой подъезд с рабочей дверью.

Результат (assets/models): bld_<этажей>.ssm, bld_ggb.jpg (фасады), bld_ggb_m.png (маска окон: R - стекло, G - номер окна,
по нему ночью решается, горит ли в окне свет).

Система координат модели: +X - наружу от фасада с подъездом (фасад в плоскости X = 0), Z - вдоль фасада
(подъезд в Z = 0), Y - вверх; метры, этаж = 3,0 м.

    python3 tools/make_buildings.py <папка с распакованной моделью> [--obj папка для проверочных OBJ]
"""
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "assets", "models")
SF_NIGHTWIN = 64
FLOOR_U = 30.75          # высота этажа в единицах модели
PLINTH_U = 12.7          # цоколь
SCALE = 3.0 / FLOOR_U    # метров в единице
LEVELS = [4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16]


def load_obj(path):
    V, T, tris = [], [], []
    for line in open(path, encoding="latin-1"):
        t = line.split()
        if not t:
            continue
        if t[0] == "v":
            V.append([float(x) for x in t[1:4]])
        elif t[0] == "vt":
            T.append([float(x) for x in t[1:3]])
        elif t[0] == "f":
            idx = [[int(a) for a in p.split("/")[:2]] for p in t[1:]]
            for k in range(1, len(idx) - 1):
                tris.append([idx[0], idx[k], idx[k + 1]])
    V, T, tris = np.array(V), np.array(T), np.array(tris)
    return V[tris[:, :, 0] - 1], T[tris[:, :, 1] - 1]        # (n,3,3), (n,3,2)


def clip(P, U, axis, value, below):
    """Отсекает треугольники плоскостью axis = value; остаётся часть ниже (below) или выше."""
    outP, outU = [], []
    sgn = 1.0 if below else -1.0
    for p, u in zip(P, U):
        d = (value - p[:, axis]) * sgn           # >= 0 - внутри
        if (d >= -1e-6).all():
            outP.append(p); outU.append(u); continue
        if (d <= 1e-6).all():
            continue
        poly = []
        for i in range(3):
            j = (i + 1) % 3
            if d[i] >= 0:
                poly.append((p[i], u[i]))
            if (d[i] >= 0) != (d[j] >= 0):
                k = d[i] / (d[i] - d[j])
                poly.append((p[i] + (p[j] - p[i]) * k, u[i] + (u[j] - u[i]) * k))
        for k in range(1, len(poly) - 1):
            outP.append(np.array([poly[0][0], poly[k][0], poly[k + 1][0]]))
            outU.append(np.array([poly[0][1], poly[k][1], poly[k + 1][1]]))
    if not outP:
        return np.zeros((0, 3, 3)), np.zeros((0, 3, 2))
    return np.array(outP), np.array(outU)


def shift(P, dy):
    Q = P.copy(); Q[:, :, 1] += dy
    return Q


def refloor(P, U, n):
    """Секция на n этажей из девятиэтажной: этажи 1-2 (тёмный и песочный) и верхний остаются, средние убираются или повторяются."""
    a = PLINTH_U + 2 * FLOOR_U
    if n == 9:
        return P, U
    if n < 9:
        b = a + (9 - n) * FLOOR_U
        lo = clip(P, U, 1, a, True); hi = clip(P, U, 1, b, False)
        return np.concatenate([lo[0], shift(hi[0], -(b - a))]), np.concatenate([lo[1], hi[1]])
    k = n - 9
    b = a + k * FLOOR_U
    lo = clip(P, U, 1, b, True); hi = clip(P, U, 1, b, False)
    mid = clip(*clip(P, U, 1, a, False), 1, b, True)
    return (np.concatenate([lo[0], shift(mid[0], b - a), shift(hi[0], b - a)]), np.concatenate([lo[1], mid[1], hi[1]]))


def write_ssm(path, P, U, tex, flags):
    e1, e2 = P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]
    N = np.cross(e1, e2)
    ln = np.linalg.norm(N, axis=1)
    keep = ln > 1e-7
    P, U, N = P[keep], U[keep], N[keep] / ln[keep][:, None]
    verts = np.concatenate([P.reshape(-1, 3), np.repeat(N, 3, axis=0), U.reshape(-1, 2)], axis=1)
    key = np.round(verts * [1000, 1000, 1000, 50, 50, 50, 4096, 4096]).astype(np.int64)
    _, first, inv = np.unique(key, axis=0, return_index=True, return_inverse=True)
    verts = verts[first]
    idx = inv.reshape(-1)
    assert len(verts) < 65535
    pos, nrm, uv = verts[:, :3], verts[:, 3:6], verts[:, 6:8]
    pmin, pmax, umin, umax = pos.min(0), pos.max(0), uv.min(0), uv.max(0)
    with open(path, "wb") as f:
        f.write(b"SSM1"); f.write(struct.pack("<I", 1)); f.write(struct.pack("<6f", *pmin, *pmax))
        nm = tex.encode()
        f.write(struct.pack("<B", len(nm))); f.write(nm)
        f.write(struct.pack("<III", flags, len(pos), idx.size))
        f.write(struct.pack("<10f", *pmin, *pmax, *umin, *umax))
        v = np.zeros(len(pos), dtype=[("p", "<u2", 3), ("n", "i1", 3), ("z", "u1"), ("t", "<u2", 2)])
        v["p"] = np.round((pos - pmin) / np.maximum(pmax - pmin, 1e-9) * 65535)
        v["n"] = np.round(np.clip(nrm, -1, 1) * 127)
        v["t"] = np.round((uv - umin) / np.maximum(umax - umin, 1e-9) * 65535)
        f.write(v.tobytes()); f.write(idx.astype("<u2").tobytes())
    return idx.size // 3, pmin, pmax


def write_obj(path, P, U, tex):
    with open(path, "w") as f:
        f.write("mtllib %s.mtl\nusemtl m\n" % os.path.basename(path)[:-4])
        for p in P.reshape(-1, 3): f.write("v %.4f %.4f %.4f\n" % tuple(p))
        for u in U.reshape(-1, 2): f.write("vt %.5f %.5f\n" % tuple(u))
        for i in range(len(P)): f.write("f %d/%d %d/%d %d/%d\n" % (3 * i + 1, 3 * i + 1, 3 * i + 2, 3 * i + 2, 3 * i + 3, 3 * i + 3))
    open(path[:-4] + ".mtl", "w").write("newmtl m\nmap_Kd %s\n" % tex)


# Окна на атласе GGBotNet стоят правильной решёткой; координаты сняты с картинки (в долях стороны, атлас 1024 px).
# Автоматический поиск по тёмным пятнам ошибается на тёмных этажах и на окнах со шторами, поэтому решётка задана явно.
GRID_COLS_A = [(66, 97), (122, 153), (180, 213), (241, 272), (302, 335), (364, 396), (425, 458), (487, 521), (551, 583)]
GRID_COLS_B = [(66, 97), (122, 153), (182, 213), (242, 274), (304, 336), (366, 398), (428, 462), (492, 524), (553, 585)]
GRID = [((188, 232), GRID_COLS_A), ((268, 303), GRID_COLS_A), ((590, 620), GRID_COLS_B), ((652, 700), GRID_COLS_B), ((735, 768), GRID_COLS_B)]


def window_mask(im, size=512):
    """Маска окон: R - стекло, G - номер окна (1..255)."""
    a = np.asarray(im.convert("RGB")).astype(np.float32)
    lum = a @ np.array([0.299, 0.587, 0.114], dtype=np.float32)
    H, W = lum.shape
    k = W / 800.0
    R = np.zeros((H, W), np.uint8); G = np.zeros((H, W), np.uint8)
    rng = np.random.RandomState(7)
    wins = []
    for (y0, y1), cols in GRID:
        for (x0, x1) in cols:
            wins.append([int(y0 * k) + 2, int(y1 * k) - 1, int(x0 * k) + 2, int(x1 * k) - 1])
    # окна лестничной клетки: почти чёрные квадраты в правой полосе атласа
    lab2, _ = ndimage.label(ndimage.binary_opening(lum < 62, iterations=1) & (lum > 3))
    for k2, sl in enumerate(ndimage.find_objects(lab2), 1):
        h, w = sl[0].stop - sl[0].start, sl[1].stop - sl[1].start
        if 16 <= h <= 60 and 16 <= w <= 60 and (lab2[sl] == k2).sum() > 0.6 * h * w and sl[1].start > 0.8 * W and sl[0].stop < 0.9 * H:
            wins.append([sl[0].start, sl[0].stop, sl[1].start, sl[1].stop])
    # лоджии: 9 этажей (по горизонтали атласа) x 4 секции; светится верхняя, застеклённая часть ячейки
    for fl in range(9):
        for bay in range(4):
            x0 = 40 + fl * (422 / 9.0); y0 = 340 + bay * 55
            wins.append([int((y0 + 7) * k), int((y0 + 48) * k), int((x0 + 5) * k), int((x0 + 30) * k)])
    cnt = 0
    for bx in wins:
        if G[bx[0]:bx[1], bx[2]:bx[3]].any():
            continue
        R[bx[0]:bx[1], bx[2]:bx[3]] = 255
        G[bx[0]:bx[1], bx[2]:bx[3]] = rng.randint(1, 256)
        cnt += 1
    # номер окна «растекается» за края стекла: при сглаживании на границе он не смешивается с соседним
    filled = G > 0
    ind = ndimage.distance_transform_edt(~filled, return_distances=False, return_indices=True)
    G = G[ind[0], ind[1]]
    m = Image.merge("RGB", [Image.fromarray(R).filter(ImageFilter.GaussianBlur(0.8)), Image.fromarray(G), Image.fromarray(np.zeros((H, W), np.uint8))])
    return m.resize((size, size), Image.NEAREST), cnt


def main():
    src = sys.argv[1]
    dbg = sys.argv[sys.argv.index("--obj") + 1] if "--obj" in sys.argv else None
    P, U = load_obj(os.path.join(src, "spah9lvl.obj"))
    # крыльцо модели (выступ вперёд) убираем
    keep = P[:, :, 2].max(1) < 5.0
    P, U = P[keep], U[keep]
    front = P[:, :, 2].max()
    xc = 0.5 * (P[:, :, 0].min() + P[:, :, 0].max())
    os.makedirs(OUT, exist_ok=True)
    im = Image.open(os.path.join(src, "spah9lvl.png")).convert("RGB")
    im.save(os.path.join(OUT, "bld_ggb.jpg"), quality=86)
    mask, cnt = window_mask(im)
    mask.save(os.path.join(OUT, "bld_ggb_m.png"), optimize=True)
    print("окон в маске:", cnt)
    if dbg:
        os.makedirs(dbg, exist_ok=True)
        im.save(os.path.join(dbg, "bld_ggb.jpg"))
        ov = np.asarray(im).copy(); mk = np.asarray(mask.resize(im.size, Image.NEAREST))
        ov[mk[:, :, 0] > 128] = (ov[mk[:, :, 0] > 128] * 0.3 + np.array([255, 200, 60]) * 0.7).astype(np.uint8)
        Image.fromarray(ov).save(os.path.join(dbg, "mask_overlay.jpg"))
    for n in LEVELS:
        Pn, Un = refloor(P, U, n)
        # (x, y, z) -> (z - фасад, y, -(x - центр)): фасад с подъездом смотрит в +X
        Q = np.stack([(Pn[:, :, 2] - front), Pn[:, :, 1], -(Pn[:, :, 0] - xc)], axis=2) * SCALE
        Uf = Un.copy(); Uf[:, :, 1] = 1.0 - Uf[:, :, 1]
        tris, pmin, pmax = write_ssm(os.path.join(OUT, "bld_%d.ssm" % n), Q, Uf, "bld_ggb.jpg", SF_NIGHTWIN)
        print("bld_%d: %d треугольников, %.1f x %.1f x %.1f м (глубина, высота, длина)" % (n, tris, *(pmax - pmin)))
        if dbg and n in (5, 9, 12):
            write_obj(os.path.join(dbg, "bld_%d.obj" % n), Q, Un, "bld_ggb.jpg")


if __name__ == "__main__":
    main()
