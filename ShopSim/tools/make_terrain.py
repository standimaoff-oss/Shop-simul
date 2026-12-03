#!/usr/bin/env python3
"""ShopSim, шаг 5.52: карта высот гор Швейцарии.

Горы вокруг деревни больше не считаются формулой шума. Формулы дают только исходную, грубую форму; затем её
размывает программа fastscapelib (https://github.com/fastscape-lem/fastscapelib, лицензия GPL-3.0; в игру её код
не входит - она работает только здесь, при подготовке карты). Это модель развития рельефа, которой пользуются
геоморфологи: вода стекает по склонам, собирается в ручьи и реки, реки врезаются тем быстрее, чем больше воды и
круче уклон (закон «мощности потока»), а склоны понемногу оплывают. Получается то, чего не даёт шум: связная
сеть лощин и ущелий, острые гребни между ними, отроги, расходящиеся от вершин.

Порядок работы:
  1. игра пишет высоты по своим формулам:   ShopSim --swdump analytic.f32 1536
  2. этот скрипт:                           python3 tools/make_terrain.py analytic.f32 assets/textures/swiss_height.png
     (нужны numpy, scipy, pillow, fastscapelib:  pip install fastscapelib numpy scipy pillow)

Карта 1536 x 1536 точек покрывает 12 x 12 км (7,8 м на точку; на большее здесь не хватило памяти - программе нужно
около 1,3 ГБ уже на 2048 x 2048). В деревне и вдоль реки земля не меняется:
там размыв выключен, и после каждого шага высоты возвращаются к исходным.

Файл: PNG, в каждой точке 16-разрядное число (R - младший байт, G - старший). Это не сама высота, а её отличие
от предсказания по трём соседям (слева + сверху - слева сверху): такие числа малы, и файл получается в несколько
раз меньше. Высота = T_OFF + T_STEP * число (см. src/swiss.h).
"""
import argparse
import gc
import sys
import time

import numpy as np
from PIL import Image
from scipy import ndimage

import fastscapelib as fs

TU0, TU1, TV0, TV1 = -6000.0, 6000.0, -4800.0, 7200.0
T_STEP, T_OFF = 0.5, -2000.0
BASE = -620.0           # уровень, к которому стекает вода на краях карты (деревня стоит на высоте 0)


def sstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def river_v(u):
    return 28.0 * np.sin(u * 0.011) + 12.0 * np.sin(u * 0.027 + 1.3)


def village_w(u, v, grow=0.0):
    """Вес прежней земли (как villageW в src/swiss.cpp); grow расширяет зону - для защиты от размыва."""
    d = v - river_v(u)
    au = np.abs(u)
    g = grow
    return (1 - sstep(960 + g, 1160 + g, au)) * sstep(-470 - g, -340 - g, d) * (1 - sstep(440 + g, 580 + g, d))


def smooth_noise(n, cells, rng):
    """Плавный шум: случайная решётка cells x cells, растянутая на n x n (кубическая интерполяция)."""
    g = rng.random((cells + 3, cells + 3)).astype(np.float32)
    z = ndimage.zoom(g, (n + 3 * n // cells) / (cells + 3), order=3)
    o = n // cells
    return np.ascontiguousarray(z[o:o + n, o:o + n])


def massif(n, rng):
    """Крупная форма дальних гор: гребни (складки шума) нескольких размеров. 0..1."""
    out = np.zeros((n, n), np.float32)
    amp, tot, wgt = 1.0, 0.0, np.ones((n, n), np.float32)
    for cells in (5, 9, 17, 33):
        r = 1.0 - np.abs(2.0 * smooth_noise(n, cells, rng) - 1.0)
        r = r * r
        out += amp * r * wgt
        wgt = np.clip(r * 1.6, 0.0, 1.0)
        tot += amp
        amp *= 0.5
    return out / tot


def slope_limit(z, sc, cell, iters, keep=None):
    """Осыпание: склон не может быть круче sc (у каждой точки свой предел). Точка, которая выше соседа больше, чем
    позволяет предел, опускается; лишнее считается унесённым реками. От прорезанных ручьёв вверх идут ровные склоны,
    а там, где встречаются склоны двух соседних лощин, остаётся острый гребень."""
    n = z.shape[0]
    offs = [(dy, dx) for dy in range(-2, 3) for dx in range(-2, 3) if (dy, dx) != (0, 0) and max(abs(dy), abs(dx)) + min(abs(dy), abs(dx)) <= 3
            and not (abs(dy) == 2 and dx == 0) and not (abs(dx) == 2 and dy == 0)]      # 16 направлений: грани осыпей не выстраиваются по сетке
    for _ in range(iters):
        p = np.pad(z, 2, mode='edge')
        m = z.copy()
        for dy, dx in offs:
            np.minimum(m, p[2 + dy:2 + dy + n, 2 + dx:2 + dx + n] + sc * (cell * np.hypot(dy, dx)), out=m)
        if keep is not None:
            m = keep[0] * keep[1] + m * (1.0 - keep[1])
        if np.max(z - m) < 0.02:
            z = m
            break
        z = m
    return z


def hillshade(z, cell, az=315.0, alt=40.0):
    gy, gx = np.gradient(z, cell)
    a, e = np.radians(az), np.radians(alt)
    lx, ly, lz = np.sin(a) * np.cos(e), -np.cos(a) * np.cos(e), np.sin(e)
    n = np.sqrt(gx * gx + gy * gy + 1.0)
    return np.clip((-gx * lx - gy * ly + lz) / n, 0.0, 1.0)


def encode(z):
    q = np.clip(np.rint((z - T_OFF) / T_STEP), 0, 65535).astype(np.int64)
    a = np.zeros_like(q); a[:, 1:] = q[:, :-1]
    b = np.zeros_like(q); b[1:, :] = q[:-1, :]
    d = np.zeros_like(q); d[1:, 1:] = q[:-1, :-1]
    r = (q - a - b + d) & 0xFFFF
    rgb = np.zeros(q.shape + (3,), np.uint8)
    rgb[..., 0] = r & 0xFF
    rgb[..., 1] = r >> 8
    return rgb, q


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('analytic')
    ap.add_argument('out')
    ap.add_argument('--n', type=int, default=1536)
    ap.add_argument('--years', type=float, default=30000.0)
    ap.add_argument('--dt', type=float, default=500.0)
    ap.add_argument('--k', type=float, default=1.0e-4)
    ap.add_argument('--m', type=float, default=0.4)
    ap.add_argument('--diff', type=float, default=0.006)
    ap.add_argument('--peaks', type=float, default=1100.0)
    ap.add_argument('--cap', type=float, default=0.40)
    ap.add_argument('--vee', type=float, default=0.60)
    ap.add_argument('--sc', type=float, default=1.05, help='предельный уклон склона')
    ap.add_argument('--cliff', type=float, default=1.3, help='прибавка к пределу на прочной породе')
    ap.add_argument('--band', type=float, default=240.0, help='шаг прочных пластов по высоте, м')
    ap.add_argument('--seed', type=int, default=7)
    ap.add_argument('--preview', default='')
    a = ap.parse_args()

    raw = np.fromfile(a.analytic, np.float32)
    n0 = int(round(np.sqrt(raw.size)))
    A = raw.reshape(n0, n0).astype(np.float64)
    del raw
    n = a.n
    if n != n0:
        f = n0 // n
        A = A.reshape(n, f, n, f).mean(axis=(1, 3))
    cell = (TU1 - TU0) / n
    u = TU0 + (np.arange(n) + 0.5) * cell
    v = TV0 + (np.arange(n) + 0.5) * cell
    U, V = np.meshgrid(u.astype(np.float32), v.astype(np.float32))
    rng = np.random.default_rng(a.seed)

    # --- исходная форма
    wpin = village_w(U, V).astype(np.float32)                       # здесь земля остаётся прежней
    wsafe = village_w(U, V, 60.0).astype(np.float32)                # здесь размыв ослаблен
    # формулы игры дают мелкую рябь (шум мельче клетки сетки) - сглаживаем: мелкие формы создаст размыв
    As = ndimage.gaussian_filter(A, 18.0 / cell)
    z0 = A * wsafe + As * (1.0 - wsafe)
    # вдали формулы растут без меры (до 5 км) и слишком круты (крутые бугры шума) - дальше 2,2-3,6 км от деревни
    # исходная форма своя: длинные хребты и седловины (складки шума размером 1,5-4 км), к югу горы выше
    z0 = np.where(z0 > 1400.0, 1400.0 + (z0 - 1400.0) * a.cap, z0)
    r = np.hypot(U, V - 100.0)
    far = sstep(2200.0, 3600.0, r)
    base = 950.0 + 650.0 * sstep(-1000.0, 5500.0, V) + 250.0 * sstep(2500.0, 5500.0, np.abs(U))
    M = base.copy()
    amp, prev = 1.0, 1.0
    for cells in (4, 7, 13, 25, 49):             # складки от 3 км до 250 м; мелкие - только на склонах крупных
        rd = np.clip(1.0 - np.abs(2.0 * smooth_noise(n, cells, rng) - 1.0), 0.0, 1.0) ** 1.4
        M += a.peaks * amp * (rd - 0.45) * prev
        prev = 0.35 + 0.65 * rd
        amp *= 0.50
    z0 = z0 * (1.0 - far) + M * far
    # главная долина: котловина к северу от деревни получает выход - ущелье уходит на северо-восток и за отрогом
    # поворачивает к восточному краю карты (от деревни устье не видно). Шаг 5.53: дно спускается от -360 до BASE (было
    # от -880 до -1150 - слишком глубокий провал у самой деревни); вторая долина - для реки, которая срывается с уступа
    # к востоку от деревни и впадает в главную (та же линия, что русло в src/swiss.cpp)
    wob = 120.0 * (smooth_noise(n, 24, rng) - 0.5)

    def carve(z, path, f0, f1):
        path = np.array(path, float)
        seg = np.diff(path, axis=0)
        seglen = np.hypot(seg[:, 0], seg[:, 1])
        cum = np.concatenate([[0.0], np.cumsum(seglen)])
        dist = np.full((n, n), 1e9, np.float32)
        along = np.zeros((n, n), np.float32)
        for i in range(len(seg)):
            px, py = U - path[i, 0], V - path[i, 1]
            t = np.clip((px * seg[i, 0] + py * seg[i, 1]) / (seglen[i] ** 2), 0.0, 1.0)
            dd = np.hypot(px - t * seg[i, 0], py - t * seg[i, 1])
            m = dd < dist
            dist[m] = dd[m]
            along[m] = cum[i] + t[m] * seglen[i]
        floor = f0 + (f1 - f0) * sstep(0.0, cum[-1], along)
        return np.minimum(z, floor + a.vee * np.maximum(dist + wob - 90.0, 0.0))

    z0 = carve(z0, [[-200, -1700], [1500, -1750], [2300, -2600], [2500, -3600], [3500, -4200], [5000, -4300], [6100, -4000]], -360.0, BASE)
    z0 = carve(z0, [[1200, 26], [1500, -20], [1760, -260], [2050, -900], [2270, -1900], [2300, -2600]], -70.0, -452.0)
    del wob, M, base, rd, prev, far, r, As
    gc.collect()
    # шероховатость: бугры от 60 до 500 м и мелкая рябь - ручьи находят себе дорогу, а не идут по линейке
    rough = 26.0 * (smooth_noise(n, 24, rng) - 0.5) + 14.0 * (smooth_noise(n, 60, rng) - 0.5) + 7.0 * (smooth_noise(n, 180, rng) - 0.5)
    z0 += (rough + (rng.random((n, n)) - 0.5) * 1.5) * (1.0 - wsafe)
    z0 = A * wpin + z0 * (1.0 - wpin)
    del rough, U, V
    gc.collect()

    # --- порода: местами она прочнее - размывается медленнее и держит обрывы; прочные пласты лежат поясами по высоте
    hard = sstep(0.50, 0.72, 0.6 * smooth_noise(n, 10, rng) + 0.4 * smooth_noise(n, 26, rng)).astype(np.float32)
    bandn = (220.0 * (smooth_noise(n, 12, rng) - 0.5) + 60.0 * (smooth_noise(n, 40, rng) - 0.5)).astype(np.float32)
    scn = (0.70 + 0.60 * (0.45 * smooth_noise(n, 9, rng) + 0.35 * smooth_noise(n, 40, rng) + 0.20 * smooth_noise(n, 150, rng))).astype(np.float32)      # предел уклона неодинаков: склоны не плоские

    def crit(zz):
        band = sstep(0.05, 0.55, np.sin((zz + bandn) * (2.0 * np.pi / a.band))).astype(np.float32)
        sc = a.sc * scn + a.cliff * hard * band
        return (sc * (1.0 - wsafe) + 9.0 * wsafe).astype(np.float32)          # в деревне предела нет: там земля прежняя

    keep = (A, wpin)
    z0 = slope_limit(z0, crit(z0), cell, 400, keep)
    # --- размыв
    grid = fs.RasterGrid([n, n], [cell, cell], fs.NodeStatus.FIXED_VALUE)
    graph = fs.FlowGraph(grid, [fs.SingleFlowRouter(), fs.MSTSinkResolver()])
    kmap = a.k * (1.0 - wsafe) ** 2 * (1.0 - 0.55 * hard)
    spl = fs.SPLEroder(graph, kmap, a.m, 1.0, 1e-4)
    dk = (a.diff * a.dt / (cell * cell)) * (1.0 - wsafe)      # оплывание склонов считаем сами (так меньше памяти)
    assert dk.max() < 0.2
    z = z0.copy()
    del kmap
    gc.collect()
    g0y, g0x = np.gradient(z0, cell)
    print('start: z %.0f..%.0f, slope 50/90/99: %s' % (z0.min(), z0.max(), ' '.join('%.2f' % np.percentile(np.hypot(g0x, g0y)[wpin < 0.5], p) for p in (50, 90, 99))), flush=True)
    del g0x, g0y
    steps = int(round(a.years / a.dt))
    t0 = time.time()
    area = None
    for s in range(steps):
        zu = z
        # куда течёт вода, считается по слегка «встряхнутой» поверхности (на крутых склонах - на доли клетки): иначе на ровном
        # склоне каждая строка сетки стала бы отдельным ручейком, и склон покрылся бы полосами
        gy, gx = np.gradient(zu, cell)
        jit = (rng.random((n, n)) - 0.5) * 0.9 * cell * np.minimum(np.hypot(gx, gy), 1.2) * (1.0 - wsafe)
        graph.update_routes(zu + jit)
        area = graph.accumulate(1.0)
        e1 = spl.erode(zu, area, a.dt)
        z = zu - e1
        z += dk * ndimage.laplace(z, mode='nearest')
        z = A * wpin + z * (1.0 - wpin)
        del zu, e1, jit, gx, gy
        z = slope_limit(z, crit(z), cell, 6, keep)
        if s % 10 == 0 or s == steps - 1:
            print('step %d/%d  %.0f s  z %.0f..%.0f  area max %.1f km2' % (s + 1, steps, time.time() - t0, z.min(), z.max(), area.max() / 1e6), flush=True)

    gy, gx = np.gradient(z, cell)
    sl = np.hypot(gx, gy)
    out = (wpin < 0.5)
    print('slope percentiles 50/75/90/97/99: ' + ' '.join('%.2f' % np.percentile(sl[out], p) for p in (50, 75, 90, 97, 99)))
    print('changed vs start: mean %.1f m, max cut %.0f m, max fill %.0f m' % (np.abs(z - z0).mean(), (z0 - z).max(), (z - z0).max()))

    rgb, q = encode(z)
    Image.fromarray(rgb, 'RGB').save(a.out, optimize=True)
    # проверка: файл читается обратно в те же высоты
    back = np.asarray(Image.open(a.out)).astype(np.int64)
    res = back[..., 0] | (back[..., 1] << 8)
    rec = np.cumsum(np.cumsum(res, axis=0), axis=1) & 0xFFFF
    assert np.array_equal(rec, q), 'карта не восстанавливается из файла'
    print('saved %s  %d x %d  heights %.0f..%.0f m' % (a.out, n, n, z.min(), z.max()))

    if a.preview:
        hs = 0.25 + 0.75 * hillshade(z * 0.45, cell)
        sl8 = np.clip(sl / 2.5, 0, 1)
        Image.fromarray((sl8 * 255).astype(np.uint8)).save(a.preview + '_slope.png')
        Image.fromarray((hs * 255).astype(np.uint8)).save(a.preview + '_shade.png')
        hs0 = 0.25 + 0.75 * hillshade(z0 * 0.45, cell)
        Image.fromarray((hs0 * 255).astype(np.uint8)).save(a.preview + '_shade0.png')
        zz = (z - z.min()) / (z.max() - z.min())
        Image.fromarray((zz * 255).astype(np.uint8)).save(a.preview + '_height.png')
        la = np.log10(np.maximum(area, cell * cell))
        la = (la - la.min()) / (la.max() - la.min())
        Image.fromarray((la * 255).astype(np.uint8)).save(a.preview + '_flow.png')
        np.save(a.preview + '_z.npy', z.astype(np.float32))


if __name__ == '__main__':
    sys.exit(main())
