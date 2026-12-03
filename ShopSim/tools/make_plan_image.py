#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""План Чунцина сверху по данным игры: готовые и неготовые зоны.

Берёт геометрию из assets/chongqing.txt (дороги R, дорожки W/WX, контуры P, подписи N,
рамка PLAY) и берега из tools/cq/osm9.json.gz — той же выгрузки, из которой собран город
шага 5.86. Ничего не требует от 3D-движка, поэтому работает и без Windows/OpenGL.

Запуск:
    python3 tools/make_plan_image.py [папка assets] [выход.png]

Если папка assets не задана, скрипт ищет assets/chongqing.txt рядом с проектом,
а если его нет — читает файл прямо из ../ShopSim-win64.zip.
Зависимости: numpy, matplotlib, shapely (pip install ...).
"""
import io
import json
import math
import os
import sys
import zipfile

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import PathPatch, Rectangle
from matplotlib.path import Path
from matplotlib.lines import Line2D
from shapely.geometry import LineString, Polygon, box
from shapely.ops import unary_union

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
FRAME = (-560.0, -1750.0, 1850.0, 2000.0)    # шаг 5.88: западнее x = -560 м удалено
BARRIER_X = -490.0                            # 70 м от западного края карты


def read_map(assets):
    p = os.path.join(assets, "chongqing.txt")
    if os.path.exists(p):
        return open(p, encoding="utf-8").read()
    for zp in (os.path.join(ROOT, "..", "ShopSim-win64.zip"),
               os.path.join(ROOT, "ShopSim-win64.zip"),
               "ShopSim-win64.zip"):
        if os.path.exists(zp):
            with zipfile.ZipFile(zp) as z:
                return z.read("ShopSim/assets/chongqing.txt").decode("utf-8")
    raise SystemExit("не найден chongqing.txt: задайте папку assets первым аргументом")


def read_osm():
    p = os.path.join(HERE, "cq", "osm9.json.gz")
    if not os.path.exists(p):
        raise SystemExit("нет tools/cq/osm9.json.gz")
    import gzip
    with gzip.open(p, "rt", encoding="utf-8") as f:
        return json.load(f)


def poly_path(poly):
    """Shapely Polygon (с дырками) -> matplotlib Path."""
    verts, codes = [], []
    rings = [poly.exterior] + list(poly.interiors)
    for ring in rings:
        xy = list(ring.coords)
        if len(xy) < 3:
            continue
        verts.extend(xy)
        codes.extend([Path.MOVETO] + [Path.LINETO] * (len(xy) - 2) + [Path.CLOSEPOLY])
    return Path(verts, codes)


def add_poly(ax, geom, **kw):
    if geom.is_empty:
        return
    geoms = getattr(geom, "geoms", [geom])
    for g in geoms:
        if g.geom_type == "Polygon" and g.area > 0.5:
            ax.add_patch(PathPatch(poly_path(g), **kw))


def area_km2(g):
    return g.area / 1e6


def fmt_area(g):
    a = area_km2(g)
    return ("%.2f" % a).replace(".", ",").rstrip("0").rstrip(",")


def main():
    assets = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "assets")
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "docs", "chongqing_plan.png")
    os.makedirs(os.path.dirname(out), exist_ok=True)

    roads, paths, walls, new_walls, labels, barriers = [], [], [], [], [], []
    play = None
    last_new = False
    for ln in read_map(assets).splitlines():
        p = ln.split()
        if not p:
            continue
        k = p[0]
        try:
            if k == "PLAY":
                play = tuple(map(float, p[1:5]))
            elif k == "R":
                n = int(p[13])
                vals = list(map(float, p[14:14 + 2 * n]))
                pts = list(zip(vals[0::2], vals[1::2]))
                roads.append((int(p[6]), float(p[5]), pts))       # класс, ширина, линия
            elif k in ("W", "WX"):
                x0, z0, x1, z1 = map(float, p[1:5])
                paths.append((k, [(x0, z0), (x1, z1)]))
            elif k == "M":
                last_new = len(p) > 1 and p[1].startswith("cq_b-")
            elif k == "P":
                n = int(p[1])
                vals = list(map(float, p[2:2 + 2 * n]))
                poly = list(zip(vals[0::2], vals[1::2]))
                walls.append(poly)
                if last_new:
                    new_walls.append(poly)
            elif k == "N":
                labels.append((float(p[1]), float(p[2]), " ".join(p[3:])))
            elif k == "L":
                x0, z0, x1, z1 = map(float, p[1:5])
                if abs(x0 - BARRIER_X) < 0.05 and abs(x1 - BARRIER_X) < 0.05:
                    barriers.append((x0, z0, x1, z1))
        except (ValueError, IndexError):
            continue
    if play is None:
        raise SystemExit("в карте нет PLAY")

    osm = read_osm()
    water = Polygon(osm["water"]["ext"], osm["water"]["holes"]).buffer(0)
    frame = box(*FRAME)
    land = frame.difference(water).buffer(0)
    main = max((g for g in getattr(land, "geoms", [land]) if g.geom_type == "Polygon"),
               key=lambda g: g.area)
    # главная суша — та, где стоит памятник (0,0); остальные куски — дальние берега
    main = next((g for g in getattr(land, "geoms", [land])
                 if g.geom_type == "Polygon" and g.contains(box(-2, -2, 2, 2).centroid)), main)
    other_land = land.difference(main)

    play_poly = main.intersection(box(play[0], play[1], play[2], play[3]))
    # Шаг 5.88: область западнее x = -560 м удалена. На плане её нет,
    # размытия тоже нет; в 70 м от нового края стоит барьер.
    done = play_poly
    roads_only = Polygon()
    not_built = main.difference(play_poly)
    buffer_zone = main.intersection(box(play[0], play[1], BARRIER_X, play[3]))

    fig = plt.figure(figsize=(18, 12), facecolor="#f4f1ea")
    ax = fig.add_axes([0.025, 0.045, 0.725, 0.885])
    side = fig.add_axes([0.766, 0.045, 0.215, 0.885])
    side.axis("off")
    ax.set_facecolor("#b9dbe4")

    # вода и суша
    add_poly(ax, frame.difference(land), facecolor="#a8d2de", edgecolor="none", zorder=0)
    add_poly(ax, land, facecolor="#e7e1d3", edgecolor="#8fa6aa", linewidth=0.7, zorder=1)

    # зоны: полупрозрачная заливка поверх суши
    add_poly(ax, done, facecolor="#59b86a", edgecolor="none", alpha=0.30, zorder=2)
    add_poly(ax, buffer_zone, facecolor="#8c9399", edgecolor="none", alpha=0.45, zorder=3)
    add_poly(ax, other_land, facecolor="#8c9399", edgecolor="none", alpha=0.55, zorder=2)
    # Единый зелёный контур: прежних красных штриховок и размытых областей нет.
    add_poly(ax, play_poly, facecolor="none", edgecolor="#2b7a3b", linewidth=1.3,
             linestyle=(0, (5, 3)), zorder=4)

    # дорожки и переходы
    for k, pts in paths:
        ax.plot([q[0] for q in pts], [q[1] for q in pts],
                color="#b8ad96" if k == "W" else "#d79b36",
                linewidth=0.30 if k == "W" else 0.55,
                alpha=0.55 if k == "W" else 0.8, zorder=5, solid_capstyle="round")

    # дороги для машин
    for cls, width, pts in roads:
        col = "#5d6165" if cls <= 2 else "#77756f" if cls == 3 else "#928c81"
        lw = 1.25 if cls <= 1 else 0.95 if cls <= 3 else 0.62
        ax.plot([q[0] for q in pts], [q[1] for q in pts], color=col, linewidth=lw,
                alpha=0.92, zorder=6, solid_capstyle="round", solid_joinstyle="round")

    # здания: контуры P. Мелкие стены тоже остаются на плане, но тоньше.
    for poly in walls:
        if len(poly) < 3:
            continue
        pg = Polygon(poly).buffer(0)
        if pg.is_empty:
            continue
        a = pg.area
        add_poly(ax, pg,
                 facecolor="#8f897e" if a > 45 else "#a39b8c",
                 edgecolor="#56524b" if a > 45 else "#7b7468",
                 linewidth=0.25 if a > 45 else 0.18,
                 alpha=0.95, zorder=7)

    # шаг 5.89: дома, которыми достроены большие пустоши, выделены охрой
    for poly in new_walls:
        if len(poly) < 3:
            continue
        pg = Polygon(poly).buffer(0)
        if pg.is_empty:
            continue
        add_poly(ax, pg, facecolor="#c47b3a", edgecolor="#7a3f16", linewidth=0.35,
                 alpha=0.98, zorder=8)

    # подписанные здания-модели — золотая точка
    for x, z, name in labels:
        if name.startswith("⑤") or name.startswith("⑥") or name.startswith("⑦"):
            continue
        ax.plot(x, z, marker="o", markersize=1.7, color="#b27a13", zorder=8)

    # барьер у западного края карты
    for x0, z0, x1, z1 in barriers:
        ax.plot([x0, x1], [z0, z1], color="#b3261e", linewidth=1.8, zorder=11,
                solid_capstyle="round")
    # мосты: пешеходные BE и «только вид» VB
    for ln in read_map(assets).splitlines():
        p = ln.split()
        if p and p[0] in ("BE", "VB"):
            ax0, az0, tx, tz, s1, half = map(float, p[1:7])
            x1, z1 = ax0 + tx * s1, az0 + tz * s1
            ax.plot([ax0, x1], [az0, z1], color="#c25c4a" if p[0] == "BE" else "#8a8f94",
                    linewidth=2.2 if p[0] == "BE" else 1.7,
                    linestyle="-" if p[0] == "BE" else (0, (4, 2)), zorder=9)

    # подписи зон
    def zone_text(x, z, title, body, color="#173c24"):
        ax.text(x, z, title + "\n" + body, ha="center", va="center", fontsize=9.0,
                fontweight="bold", color=color, zorder=12,
                bbox=dict(boxstyle="round,pad=0.35", facecolor="#ffffff", edgecolor=color,
                          alpha=0.88, linewidth=0.9))

    zone_text(50, -780, "ЦЕНТР + ВОСТОК", "улицы 1–5, набережные, мыс Чаотяньмэнь\nготово: шаги 5.67–5.89")
    zone_text(830, -40, "ДОСТРОЕНО", "пустоши между кварталами\nшаг 5.89 · охра — новые дома")
    zone_text(-120, 730, "ЮГ ДО ЯНЦЗЫ", "готово: шаг 5.83")
    zone_text(-380, -700, "БАРЬЕР", "70 м от западного края карты", color="#8f1d17")
    ax.text(500, -1610, "ТОЛЬКО ВИД · СЕВЕРНЫЙ БЕРЕГ", ha="center", va="center",
            fontsize=9, color="#4c5459", fontweight="bold", zorder=12)
    ax.text(1280, 850, "ТОЛЬКО ВИД\nЮЖНЫЙ БЕРЕГ", ha="center", va="center",
            fontsize=9, color="#4c5459", fontweight="bold", zorder=12)
    ax.text(55, -230, "память\nЦзефанбэй", ha="center", fontsize=7.6, color="#302d28", zorder=12)
    ax.text(210, -585, "Хунъяддун", ha="left", fontsize=8, color="#302d28", zorder=12)
    ax.text(1015, -895, "Raffles City", ha="left", fontsize=8, color="#302d28", zorder=12)
    ax.text(465, -245, "монастырь Лоханьсы", ha="left", fontsize=8, color="#302d28", zorder=12)
    ax.text(-470, 1120, "Край карты: x = −560 м", ha="left", fontsize=7.5, color="#302d28", zorder=12)

    # реки
    ax.text(-750, -1500, "река Цзялин", ha="center", fontsize=11, style="italic",
            color="#2f6f84", zorder=10)
    ax.text(300, 1510, "река Янцзы", ha="center", fontsize=11, style="italic",
            color="#2f6f84", zorder=10)

    # рамка, стрелка севера, масштаб
    ax.set_xlim(FRAME[0] - 70, FRAME[2] + 70)
    ax.set_ylim(FRAME[3] + 70, FRAME[1] - 70)      # z на юг вниз: север сверху
    ax.set_aspect("equal")
    ax.set_xticks([])
    ax.set_yticks([])
    for s in ax.spines.values():
        s.set_edgecolor("#6e6a61")
        s.set_linewidth(1.0)
    ax.annotate("", xy=(0.965, 0.935), xytext=(0.965, 0.855), xycoords="axes fraction",
                arrowprops=dict(arrowstyle="-|>", color="#25323a", lw=2.0))
    ax.text(0.965, 0.955, "С", transform=ax.transAxes, ha="center", va="bottom",
            fontsize=13, fontweight="bold", color="#25323a")
    # 1 км
    x0 = FRAME[0] + 160
    z0 = FRAME[3] - 100
    ax.plot([x0, x0 + 1000], [z0, z0], color="#25323a", linewidth=3.0, zorder=15)
    ax.plot([x0, x0], [z0 - 35, z0 + 35], color="#25323a", linewidth=1.2, zorder=15)
    ax.plot([x0 + 1000, x0 + 1000], [z0 - 35, z0 + 35], color="#25323a", linewidth=1.2, zorder=15)
    ax.text(x0 + 500, z0 - 85, "1 км", ha="center", fontsize=9, color="#25323a", zorder=15)
    ax.set_title("ЧУНЦИН · ПЛАН СВЕРХУ · ШАГ 5.89\nпустоши острова достроены · западнее x = −560 м удалено · барьер в 70 м",
                 fontsize=17, fontweight="bold", color="#20252a", pad=14)

    # ---------------------------------------------------------------- боковая панель
    side.text(0.0, 0.985, "ЛЕГЕНДА ЗОН", fontsize=13, fontweight="bold", color="#20252a",
              va="top")
    entries = [
        ("#59b86a", "Готово, полный город", "%s км² · весь полуостров" % fmt_area(done)),
        ("#c47b3a", "Достроено, шаг 5.89", "%d домов в больших пустошах" % len(new_walls)),
        ("#8c9399", "Только вид / недоступно", "%s км² · дальние берега" % fmt_area(other_land)),
        ("#c25c4a", "Мост, можно пройти", "Цяньсымэнь, Дуншуймэнь"),
        ("#a8d2de", "Вода", "Янцзы и Цзялин"),
        ("#8c9399", "Полоса без застройки", "70 м от края до барьера"),
        ("#b3261e", "Барьер", "70 м от западного края карты"),
    ]
    y = 0.935
    for color, title, sub in entries:
        side.add_patch(Rectangle((0.0, y - 0.028), 0.065, 0.028,
                                 facecolor=color, edgecolor="#555", linewidth=0.6,
                                 transform=side.transAxes))
        side.text(0.085, y - 0.003, title, fontsize=9.6, fontweight="bold", color="#20252a",
                  va="top", transform=side.transAxes)
        side.text(0.085, y - 0.028, sub, fontsize=8.2, color="#4a4a46", va="top",
                  transform=side.transAxes)
        y -= 0.077

    y -= 0.012
    side.text(0.0, y, "ЧТО УЖЕ ЕСТЬ", fontsize=11.5, fontweight="bold", color="#20252a", va="top")
    y -= 0.035
    map_lines = read_map(assets).splitlines()
    typ_n = sum(1 for ln in map_lines if ln.startswith("M cq_b"))
    hero_n = sum(1 for ln in map_lines if ln.startswith("M cq_h_"))
    road_km = sum(LineString(pts).length for _, _, pts in roads) / 1000.0
    have = [
        "оставлена восточная часть полуострова Юйчжун;",
        "достроено %d домов в пустошах между кварталами;" % len(new_walls),
        "%s зданий на карте, %d здания-модели;" % (f"{typ_n:,}".replace(",", " "), hero_n),
        "улицы %.0f км, перекрёстки и переходы;" % road_km,
        "машины, светофоры, прохожие и дворы;",
        "барьер в 70 м от западного края;",
        "две реки, 2 моста, канатная дорога.",
    ]
    for t in have:
        side.text(0.0, y, "• " + t, fontsize=8.5, color="#33373a", va="top", wrap=True)
        y -= 0.040

    y -= 0.012
    side.text(0.0, y, "ЧТО ЕЩЁ НЕ СДЕЛАНО", fontsize=11.5, fontweight="bold",
              color="#7a4b12", va="top")
    y -= 0.035
    todo = [
        "магазины и жильё в Чунцине;",
        "отель в небоскрёбе и ИИ людей — заказ шага 5.76, после города;",
        "рельеф, тоннели и второй уровень дорог;",
        "скорость и загрузка на Intel HD 620 не измерены;",
        "Android-сборка с Чунцином не проверялась.",
    ]
    for t in todo:
        side.text(0.0, y, "• " + t, fontsize=8.5, color="#33373a", va="top", wrap=True)
        y -= 0.047

    side.text(0.0, 0.012,
              "Зелёная рамка — граница PLAY. Западнее x = −560 м\n"
              "карта удалена по отметке на присланном плане. Барьер\n"
              "стоит на x = −490 м, в 70 м от края; между ним и краем —\n"
              "пустая полоса. Пустоши внутри острова достроены (шаг 5.89).\n"
              "Дальние берега\n"
              "за реками внутри рамки — только вид.",
              fontsize=7.8, color="#555", va="bottom", transform=side.transAxes)

    fig.canvas.draw()
    ax_bbox = ax.get_window_extent(fig.canvas.get_renderer())
    fig_w, fig_h = fig.bbox.width, fig.bbox.height
    fig.savefig(out, dpi=170, facecolor=fig.get_facecolor())
    plt.close(fig)
    # Фрагменты для галереи: барьер, южная кромка и новые кварталы. Режем
    # готовый план по координатам осей, поэтому на них видны те же дома/дороги.
    try:
        from PIL import Image
        im = Image.open(out).convert("RGB")
        W, H = im.size
        # set_aspect("equal") меняет фактический прямоугольник осей внутри
        # заданного add_axes, поэтому берём его из matplotlib, а не из долей.
        scale = W / fig_w
        left, aw, ah = ax_bbox.x0 * scale, ax_bbox.width * scale, ax_bbox.height * scale
        top = (fig_h - ax_bbox.y1) * scale
        xmin, xmax = FRAME[0] - 70.0, FRAME[2] + 70.0
        ztop, zbottom = FRAME[1] - 70.0, FRAME[3] + 70.0
        def crop(name, xa, xb, za, zb):
            x0 = int(max(0, left + (xa - xmin) / (xmax - xmin) * aw))
            x1 = int(min(W, left + (xb - xmin) / (xmax - xmin) * aw))
            y0 = int(max(0, top + (za - ztop) / (zbottom - ztop) * ah))
            y1 = int(min(H, top + (zb - ztop) / (zbottom - ztop) * ah))
            if x1 > x0 and y1 > y0:
                im.crop((x0, y0, x1, y1)).save(os.path.join(os.path.dirname(out), name), optimize=True)
        crop("chongqing_barrier.png", -650.0, -250.0, -1300.0, 1300.0)
        crop("chongqing_south.png", -560.0, 1250.0, 880.0, 1400.0)
        crop("chongqing_infill.png", -500.0, 1210.0, -450.0, 520.0)
    except Exception as ex:
        print("фрагменты не созданы:", ex)
    print("план:", out)
    print("площади, км²: готово %.3f, не построено %.3f, только вид %.3f" %
          (area_km2(done), area_km2(not_built), area_km2(other_land)))
    print("объекты карты: дороги %d, дорожки %d, контуры %d, подписи %d, барьер %d" %
          (len(roads), len(paths), len(walls), len(labels), len(barriers)))


if __name__ == "__main__":
    main()