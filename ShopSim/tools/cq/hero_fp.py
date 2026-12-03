# ShopSim, шаг 5.69. Контуры зданий-моделей из ответа Overpass -> tools/cq/hero_footprints.json (дополняет файл, старые записи не трогает).
#   python3 tools/cq/hero_fp.py <osm6.json>
# Запись: id - контур OSM, c - центр (x - восток, z - юг, метры от памятника), poly - контур от центра, to_street - куда смотрит
# главный фасад, tags - теги OSM; pod / pod_way - контур подиума, если башня стоит внутри отдельного контура.
import json, sys, os, math
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from cq_common import orient, centroid, simplify, area2
LAT0, LON0 = 29.56010, 106.57336
def xy(lat, lon): return ((lon - LON0) * math.cos(math.radians(LAT0)) * 111320.0, -(lat - LAT0) * 110540.0)
ST3 = [(-27.0, -13.0), (-173.0, -91.0), (-231.0, -122.0)]                # ось 邹容路 к западу от памятника (OSM 59146715, 59146778)
# имя: (контур, контур подиума или None, точка, на которую смотрит главный фасад, или None - ближайшая точка оси улицы, допуск упрощения)
# шаг 5.71: два здания улицы 5; прежние записи уже лежат в hero_footprints.json. Пятое поле - отступ внутреннего контура "inner"
# (стеклянный ярус на крыше торгового дома): считается через shapely, потому что контур невыпуклый.
# шаг 5.72: шесть зданий (записи шага 5.71 уже в файле). Точка взгляда главного фасада - ближайшая большая улица.
# У торгового центра (metro) юго-западная сторона закрыта гостиницей (общая стена), поэтому главный фасад - восточный, к 五一路.
# шаг 5.73: шесть зданий новых районов (прежние записи уже в файле); данные - tools/cq/osm4.json. Точка взгляда - ближайшая улица.
# шаг 5.74: шесть зданий мыса 朝天门; данные - tools/cq/osm5.json. Шестое поле - башни на общем подиуме (контур, высота, вид):
# у 来福士 это восемь башен и стеклянная галерея 水晶连廊 на высоте 250 м, у 庆隆海客瀛洲 - три жилые башни. Вид: s - башня-парус
# 250 м, n - башня-парус 350 м, c - галерея, t - прямая башня.
# шаг 5.75: канатная дорога и юго-запад; данные - tools/cq/osm6.json (записи шага 5.74 уже в файле). 日月光中心广场 - торговый подиум с
# башней 486221605 (194 м по OSM) внутри контура; 恒大解放碑中心 - контур башни (подиум 809271289 остаётся типовым домом).
# шаг 5.76: пять зданий внутри готового города (прежние записи уже в файле); данные - tools/cq/osm6.json. 联合国际 - подиум 464928512 с башней
# 412612158 (287 м по OSM) внутри контура; остальные - контур башни целиком.
# шаг 5.77: четыре здания (прежние записи уже в файле); данные - tools/cq/osm6.json. 地王广场 - торговый подиум 809713487 с башней
# 809713488 внутри контура (высоты в OSM нет - оценка); три жилые башни без названия в OSM - контур башни целиком.
NEW = {"diwang": (809713487, None, (188.3, -258.8), 2.0, 0.0, [(809713488, 145.0, "t")]), "baixiang": (870022298, None, (725.0, 84.2), 1.5, 0.0, []),
       "qiansi": (748940003, None, (364.0, -644.7), 1.5, 0.0, []), "jialing": (1128462224, None, (479.1, -674.6), 1.5, 0.0, [])}
d = json.load(open(sys.argv[1])); nodes = {e["id"]: (e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
ways = {e["id"]: e for e in d["elements"] if e["type"] == "way"}
def outline(wid, tol):
    p = [xy(*nodes[n]) for n in ways[wid]["nodes"] if n in nodes]
    return simplify(orient(p), tol, tol * 3.5)
def near(p):
    best = None
    for a, b in zip(ST3, ST3[1:]):
        t = max(0.0, min(1.0, ((p[0] - a[0]) * (b[0] - a[0]) + (p[1] - a[1]) * (b[1] - a[1])) / ((b[0] - a[0]) ** 2 + (b[1] - a[1]) ** 2)))
        q = (a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])); dd = math.hypot(q[0] - p[0], q[1] - p[1])
        if best is None or dd < best[0]: best = (dd, q)
    return best[1]
path = os.path.join(HERE, "hero_footprints.json"); FP = json.load(open(path, encoding="utf-8"))
for name, (wid, pod, look, tol, inner, parts) in NEW.items():
    p = outline(wid, tol); c = centroid(p); src = outline(pod, tol) if pod else p; cs = centroid(src); tgt = look or near(cs)
    e = {"id": wid, "c": [round(c[0], 2), round(c[1], 2)], "poly": [[round(x - c[0], 2), round(z - c[1], 2)] for x, z in p],
         "to_street": [round(tgt[0] - cs[0], 1), round(tgt[1] - cs[1], 1)], "area": round(abs(area2(p))), "tags": dict(ways[wid].get("tags", {}))}
    if inner > 0:
        from shapely.geometry import Polygon
        g = Polygon(p).buffer(-inner, join_style=2)
        if g.geom_type == "MultiPolygon": g = max(g.geoms, key=lambda q: q.area)
        q = simplify(orient(list(g.exterior.coords)[:-1]), 1.5, 5.0); e["inner"] = [[round(x - c[0], 2), round(z - c[1], 2)] for x, z in q]
    if pod:
        e["pod"] = [[round(x - c[0], 2), round(z - c[1], 2)] for x, z in src]; e["pod_way"] = pod; e["pod_tags"] = dict(ways[pod].get("tags", {}))
        e["pod_area"] = round(abs(area2(src)))
    if parts:                                           # шаг 5.74: башни на общем подиуме - контуры от центра подиума
        e["parts"] = []
        for pw, ph, kind in parts:
            q = outline(pw, 1.5 if kind != "c" else 2.5); qc = centroid(q)
            e["parts"].append({"way": pw, "h": ph, "kind": kind, "c": [round(qc[0] - c[0], 2), round(qc[1] - c[1], 2)], "poly": [[round(x - c[0], 2), round(z - c[1], 2)] for x, z in q],
                               "tags": dict(ways[pw].get("tags", {}))})
    FP[name] = e; print(name, wid, "точек", len(p), "площадь", e["area"], "центр", e["c"], "фасад к", e["to_street"], "подиум", len(e.get("pod", [])), e.get("pod_area", ""))
json.dump(FP, open(path, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
