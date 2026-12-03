#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Проверка достройки острова (шаг 5.89).

Запуск: python3 tools/cq/check_finish.py <папка assets>

Проверяет, что новые дома cq_b-9200001... стоят на суше восточнее барьера,
не пересекают дороги, дорожки и друг друга, все модели карты существуют,
а геометрия дорожных тайлов G не заходит западнее x = -490 м.
"""
import gzip
import json
import math
import os
import sys

from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import ssmread

BARRIER_X = -490.0


def main(assets):
    path = os.path.join(assets, "chongqing.txt")
    roads, paths, new_polys, new_models, all_models, g_tiles = [], [], [], [], [], []
    play = None
    last_new = False
    for ln in open(path, encoding="utf-8"):
        q = ln.split()
        if not q:
            continue
        if q[0] == "PLAY":
            play = tuple(map(float, q[1:5]))
        elif q[0] == "M":
            last_new = len(q) > 1 and q[1].startswith("cq_b-")
            all_models.append((q[1], float(q[2]), float(q[3])))
            if last_new:
                new_models.append((q[1], float(q[2]), float(q[3])))
        elif q[0] == "G":
            g_tiles.append((q[1], float(q[2]), float(q[3])))
        elif q[0] == "P":
            n = int(q[1]); v = list(map(float, q[2:2 + 2 * n]))
            pg = Polygon(zip(v[::2], v[1::2])).buffer(0)
            if last_new:
                new_polys.append(pg)
        elif q[0] == "R":
            n = int(q[13]); v = list(map(float, q[14:14 + 2 * n]))
            roads.append(LineString(zip(v[::2], v[1::2])).buffer(float(q[5]) / 2, quad_segs=2))
        elif q[0] in ("W", "WX"):
            x0, z0, x1, z1 = map(float, q[1:5])
            paths.append(LineString([(x0, z0), (x1, z1)]).buffer(0.7 if q[0] == "W" else 1.4))
    assert play == (-560.0, -1400.0, 1750.0, 1400.0), play
    assert len(new_models) == len(new_polys) and new_models, (len(new_models), len(new_polys))
    assert len({n for n, _, _ in new_models}) == len(new_models), "повторы новых моделей"
    ids = sorted(int(n[4:]) for n, _, _ in new_models)
    assert min(ids) == -9200000 - len(new_models) and max(ids) == -9200001, ids[:2] + ids[-2:]
    assert ids == list(range(min(ids), max(ids) + 1)), "пропуски в номерах новых моделей"
    missing = [n for n, _, _ in all_models + g_tiles
               if not os.path.isfile(os.path.join(assets, "models", n + ".ssm"))]
    assert not missing, "нет моделей: %s" % missing[:5]
    R = unary_union(roads)
    W = unary_union(paths)
    N = unary_union(new_polys)
    road_overlap = N.intersection(R).area
    path_overlap = N.intersection(W).area
    assert road_overlap < 0.5, "дома на проезжей части: %.2f м²" % road_overlap
    assert path_overlap < 1.0, "дома на дорожках: %.2f м²" % path_overlap
    new_new = 0.0
    for i, a in enumerate(new_polys):
        for b in new_polys[i + 1:]:
            if a.intersects(b):
                new_new += a.intersection(b).area
    assert new_new < 1.0, "новые дома пересекаются: %.2f м²" % new_new
    min_new_x = min(x for _, x, _ in new_models)
    assert min_new_x >= BARRIER_X, min_new_x
    # Земля/вода: новый дом стоит на главной суше, а не в реке.
    here = os.path.dirname(os.path.abspath(__file__))
    with gzip.open(os.path.join(here, "osm9.json.gz"), "rt", encoding="utf-8") as f:
        d = json.load(f)
    water = Polygon(d["water"]["ext"], d["water"]["holes"]).buffer(0)
    land = box(*(-560, -1750, 1850, 2000)).difference(water).buffer(0)
    main_land = next(g for g in getattr(land, "geoms", [land])
                     if g.geom_type == "Polygon" and g.contains(Point(0, 0)))
    in_water = sum(pg.intersection(water).area for pg in new_polys)
    off_land = sum(pg.difference(main_land).area for pg in new_polys)
    assert in_water < 1.0, "дома в воде: %.2f м²" % in_water
    assert off_land < 1.0, "дома вне суши: %.2f м²" % off_land
    min_v = (1e9, None)
    for n, x, z in new_models:
        for part in ssmread.read(os.path.join(assets, "models", n + ".ssm")):
            for v in part["pos"]:
                if v[0] + x < min_v[0]:
                    min_v = (v[0] + x, n)
    assert min_v[0] >= BARRIER_X - 0.01, min_v
    min_g = (1e9, None)
    for n, x, z in g_tiles:
        for part in ssmread.read(os.path.join(assets, "models", n + ".ssm")):
            for v in part["pos"]:
                if v[0] + x < min_g[0]:
                    min_g = (v[0] + x, n)
                assert v[0] + x >= BARRIER_X - 0.01, ("тайл западнее барьера", n, v[0] + x)
    print("FINISH_CHECK PASS новых домов %d, площадь %.0f м², min x модели %.2f м" %
          (len(new_models), N.area, min_v[0]))
    print("FINISH_CHECK PASS пересечения: дороги %.3f м², дорожки %.3f м², дома-дома %.3f м²" %
          (road_overlap, path_overlap, new_new))
    print("FINISH_CHECK PASS вода %.3f м², вне суши %.3f м², min x тайлов G %.2f м" %
          (in_water, off_land, min_g[0]))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "assets")
