# -*- coding: utf-8 -*-
"""Достройка оставшейся части полуострова 渝中 в китайском стиле (шаг 5.87).

Дороги, набережные, ступени и рельеф берега берутся из проверенной выгрузки OSM
(tools/cq/osm9.json.gz). Там, где в OSM нет контуров зданий, дома строятся тем же
генератором cq_blocks, что и остальной город: первый этаж с витринами, фасады,
крыши, кровля, вывески. Кварталы идут вдоль улиц, а внутри больших кварталов -
рядами вокруг дворов, как жилые комплексы китайских городов. Затем общий сценарий
make_street5.py расставляет деревья, лавочки, ограждения, номера домов,
дворы, стоянки, машины и прохожих.

Модуль не использует случайные картинки или чужие модели: только карта OSM и
штатные материалы ShopSim. Отдельно его можно запустить для проверки плана
застройки; в сборке его вызывает make_street5.py.
"""
import math
import os
import random

import numpy as np
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

import cq_blocks
import cq_common
from cq_common import write_ssm

HERE = os.path.dirname(os.path.abspath(__file__))
NAMES = ["滨江公寓", "山城花园", "嘉陵雅苑", "江景公寓", "渝中人家", "阳光里",
         "城市花园", "江畔华庭", "山水名居", "现代城", "临江门", "巴渝人家",
         "云顶花园", "两江名居", "金渝小区", "长江花园"]
ROAD_CLS = {"primary": 1, "primary_link": 2, "secondary": 2, "secondary_link": 2,
            "trunk_link": 2, "tertiary": 3, "tertiary_link": 3,
            "unclassified": 4, "residential": 4, "living_street": 4, "service": 5}
LANE_W = {"footway": 3.0, "path": 2.4, "steps": 3.0, "pedestrian": 6.0}


def _rect(c, t, n, w, d):
    return Polygon([tuple(c + t * a + n * b) for a, b in
                    ((-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2))])


def _main_land(water, frame=(-3000.0, -1750.0, 1850.0, 2000.0)):
    land = box(*frame).difference(water).buffer(0)
    return next(g for g in getattr(land, "geoms", [land])
                if g.geom_type == "Polygon" and g.contains(Point(0.0, 0.0)))


def osm_obstacles(d, nodes, target):
    """Полосы дорог, тротуаров и пешеходных путей OSM внутри целевой области.

    Возвращает (препятствия, осевые дороги для постановки домов).
    """
    obstacles, roads = [], []
    for w in d["elements"]:
        if w["type"] != "way":
            continue
        tg = w.get("tags", {})
        hw = tg.get("highway")
        if not hw or tg.get("tunnel") or tg.get("area") == "yes" or str(tg.get("layer", "0")).startswith("-"):
            continue
        pts = [nodes[n] for n in w["nodes"] if n in nodes]
        if len(pts) < 2:
            continue
        ln = LineString(pts)
        if not ln.intersects(target):
            continue
        if hw in ROAD_CLS:
            one = tg.get("oneway") == "yes"
            try:
                lanes = int(tg.get("lanes", 0))
            except (TypeError, ValueError):
                lanes = 0
            if lanes <= 0:
                lanes = {"primary": 2 if one else 4, "secondary": 2, "secondary_link": 1,
                         "primary_link": 1, "trunk_link": 1, "tertiary": 2, "service": 1}.get(hw, 1 if one else 2)
            lanes = min(lanes, 6)
            width = max(4.2, lanes * 3.3 + 0.8)
            sw = {"primary": 4.0, "primary_link": 2.5, "trunk_link": 2.5, "tertiary_link": 2.5,
                  "secondary": 4.0, "tertiary": 3.5, "secondary_link": 2.5,
                  "unclassified": 2.5, "residential": 2.5, "living_street": 2.5,
                  "service": 0.0}[hw]
            obstacles.append(ln.buffer(width / 2 + 4.0, quad_segs=2))
            for a, b in zip(pts, pts[1:]):
                part = LineString([a, b])
                if part.length >= 8.0 and part.intersects(target):
                    roads.append((ROAD_CLS[hw], width, a, b))
        elif hw in LANE_W and not tg.get("bridge") and not tg.get("indoor") and not tg.get("covered") \
                and str(tg.get("layer", "0")) == "0" and str(tg.get("level", "0")) == "0":
            obstacles.append(ln.buffer(LANE_W[hw] / 2 + 1.2, quad_segs=2))
    return obstacles, roads


def plan(target, existing, road_obstacles, roads, seed=587, density=1.0):
    """План процедурных домов.

    target - земля, которую надо застроить; existing - полигоны уже стоящих
    зданий; road_obstacles - дороги и пути, где строить нельзя; roads -
    список (класс, ширина, точка A, точка B) для фасадов вдоль улиц.
    """
    rng = random.Random(seed)
    obstacles = [existing.buffer(1.5, quad_segs=1)] if not existing.is_empty else []
    obstacles += list(road_obstacles)
    # Набережная остаётся открытой: дома не встают на парапет и откос.
    buildable = target.buffer(-9.0, quad_segs=2).difference(unary_union(obstacles)).buffer(0)
    buildable = unary_union([g for g in getattr(buildable, "geoms", [buildable])
                             if g.geom_type == "Polygon" and g.area > 100.0])
    if buildable.is_empty:
        return []
    # Для проверки попадания контура в свободное место достаточно одной геометрии.
    placed, polys = [], []

    def free(pg):
        if pg.area < 120.0 or buildable.intersection(pg).area < pg.area * 0.965:
            return False
        return all(pg.distance(q) >= 3.0 for q in polys)

    def add(pg, cls, t, n, face=None, depth=0.0):
        polys.append(pg)
        placed.append((cls, pg, np.array(pg.centroid.coords[0]), t, n, face, depth))

    segments = []
    for cls, width, a, b in roads:
        a = np.asarray(a, float)
        b = np.asarray(b, float)
        v = b - a
        length = float(np.linalg.norm(v))
        if length < 8.0:
            continue
        t = v / length
        n = np.array([-t[1], t[0]])
        if not LineString([a, b]).intersects(target):
            continue
        segments.append((cls, width, a, b, t, n, length))
    segments.sort(key=lambda s: (s[0], -s[6]))

    for cls, width, a, b, t, n, length in segments:
        pos = rng.uniform(7.0, 18.0)
        step = rng.uniform(31.0, 45.0) / max(density, 0.4)
        while pos < length - 7.0:
            if cls <= 2:
                along = rng.uniform(22.0, 38.0)
                depth = rng.uniform(18.0, 34.0)
            elif cls == 3:
                along = rng.uniform(20.0, 34.0)
                depth = rng.uniform(17.0, 30.0)
            else:
                along = rng.uniform(17.0, 30.0)
                depth = rng.uniform(15.0, 27.0)
            for side in (-1.0, 1.0):
                off = width / 2 + 4.0 + 1.0 + depth / 2
                c = a + t * pos + n * (side * off)
                pg = _rect(c, t, n, along, depth)
                if free(pg):
                    add(pg, cls, t, n, -n * side, depth)
            pos += step + rng.uniform(-4.0, 8.0)

    # Внутри больших кварталов - ряды домов вокруг общего двора.
    def rows(poly):
        if poly.area < 1700.0:
            return
        rr = poly.minimum_rotated_rectangle
        co = list(rr.exterior.coords)[:4]
        if len(co) < 4:
            return
        edges = [np.array(co[(i + 1) % 4]) - np.array(co[i]) for i in range(4)]
        k = max(range(4), key=lambda i: np.linalg.norm(edges[i]))
        if np.linalg.norm(edges[k]) < 1.0:
            return
        t = edges[k] / np.linalg.norm(edges[k])
        n = np.array([-t[1], t[0]])
        origin = np.array(co[0])
        P = np.array(poly.exterior.coords)
        u = (P - origin) @ t
        v = (P - origin) @ n
        vv = v.min() + 7.0
        while vv < v.max() - 7.0:
            uu = u.min() + 7.0
            while uu < u.max() - 7.0:
                bw = rng.uniform(20.0, 34.0)
                bd = rng.uniform(16.0, 26.0)
                c = origin + t * (uu + bw / 2) + n * (vv + bd / 2)
                pg = _rect(c, t, n, bw, bd)
                # В очень большом пятне середину оставляем под парк/двор.
                if not (poly.area > 12000.0 and poly.boundary.distance(pg.centroid) > 48.0) and free(pg):
                    add(pg, 3, t, n, None, bd)
                uu += bw + rng.uniform(14.0, 22.0)
            vv += bd + rng.uniform(16.0, 26.0)

    for pg in list(getattr(buildable, "geoms", [buildable])):
        rows(pg)
    return placed


def build(models_dir, mats, placed, lines, walls, new_b, new_stats, seed=587):
    """Строит модели и дописывает строки карты. Возвращает (число домов, треугольники)."""
    from cq_temple import MATS as TEMPLE_MATS
    rng = random.Random(seed + 1)
    all_tris = 0
    for idx, (road_cls, pg, c, t, n, face, depth) in enumerate(placed):
        wid = -9100001 - idx
        area = pg.area
        if road_cls <= 2:
            h = rng.uniform(26.0, 71.0)
        elif road_cls == 3:
            h = rng.uniform(16.0, 52.0)
        else:
            h = rng.uniform(9.0, 32.0)
        tags = {"building": "apartments" if h > 15 else "residential",
                "building:levels": str(max(3, int(round(h / 3.3)))),
                "height": "%.1f" % h}
        name = None
        if idx % 4 == 0:
            name = NAMES[(idx // 4) % len(NAMES)]
            tags["name"] = name
        cfg = cq_blocks.auto_cfg(wid, tags, area, 0.0)
        cfg["far"] = False                 # весь новый район виден вблизи: полный фасад
        poly = cq_common.simplify(cq_common.orient(list(pg.exterior.coords)[:-1]), 1.2, 8.0)
        cc = cq_common.centroid(poly)
        is_yard = face is None
        if is_yard:
            face = np.array([-cc[0], -cc[1]], float)
        m = cq_blocks.build(wid, [(x - cc[0], z - cc[1]) for x, z in poly], cfg, face)
        tris = write_ssm(os.path.join(models_dir, "cq_b%d.ssm" % wid), m,
                         dict(cq_blocks.MATS, pal=mats["pal"], **TEMPLE_MATS))[0]
        all_tris += tris
        lines.append("M cq_b%d %.2f %.2f" % (wid, cc[0], cc[1]))
        lines.append("P %d %s" % (len(poly), " ".join("%.1f %.1f" % (x, z) for x, z in poly)))
        if name:
            lines.append("N %.1f %.1f %s" % (cc[0], cc[1], name))
        walls.append(Polygon(poly).buffer(0))
        new_b.append((wid, pg, cfg["h"]))
        new_stats.append((wid, name or "", cfg["kind"], round(cfg["h"], 1),
                          "процедурно: запад, двор" if is_yard else "процедурно: запад, по улице",
                          round(cc[0]), round(cc[1]), tris))
    return len(placed), all_tris


def _demo():
    """Проверка плана без сборки: python3 cq_infill.py <osm9.json>"""
    import json
    import sys
    LAT0, LON0 = 29.56010, 106.57336
    def xy(lat, lon):
        return ((lon - LON0) * math.cos(math.radians(LAT0)) * 111320.0,
                -(lat - LAT0) * 110540.0)
    d = json.load(open(sys.argv[1], encoding="utf-8"))
    nodes = {e["id"]: xy(e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
    from shapely.geometry import Polygon
    water = Polygon(d["water"]["ext"], d["water"]["holes"]).buffer(0)
    main = _main_land(water)
    target = main.intersection(box(-3000.0, -1400.0, -2450.0, 1400.0))
    ob, roads = osm_obstacles(d, nodes, target)
    placed = plan(target, Polygon(), ob, roads)
    print("INFILL_PLAN", len(placed), "buildings;", len(roads), "road segments")


if __name__ == "__main__":
    _demo()