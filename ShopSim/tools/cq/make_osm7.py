#!/usr/bin/env python3
# ShopSim, шаг 5.83. «Весь остров»: к выгрузке шага 5.75 (osm6.json) добавляется юг полуострова 渝中 - от прежней южной кромки
# площадки (z = 480 м) до берега Янцзы, и пропущенные раньше дома у западной кромки. Пишет osm7.json.
#   python3 tools/cq/make_osm7.py <osm6.json> <дома> <дороги> <вода> <дома южного берега или -> <osm7.json>
# Ответы Overpass на запросы overpass_street17_bld.txt, _hw.txt, _water.txt, _far.txt (01.12.2026 по часам сервера OSM).
# Что добавляется:
#   * дома (way с тегом building), которых нет в osm6.json, с центром на полуострове в рамке x -560..1750, z -1400..1130 м;
#     дома-отношения (relation building) - только к югу от z = 480 м: наружный контур с тегами отношения;
#   * дороги и дорожки (highway), которых нет в osm6.json, если хотя бы одна точка лежит на полуострове к югу от z = 440 м
#     или к западу от x = -440 м; линия, которая на 60 % длины идёт по уже имеющейся дороге (ближе 3 м), не берётся
#     (так отсеиваются линии, которые в OSM за это время разрезали и перенумеровали);
#   * вода: прежний многоугольник (до z = 1150 м) + продолжение Янцзы до z = 2000 м из отношения 9087399 - берег к северу от
#     z = 1150 м остаётся точка в точку прежним;
#   * силуэты дальних берегов "far": прежние, минус те, что стали настоящими домами, плюс остальные дома из ответов, которые
#     стоят не на полуострове (за реками) - контур упрощён до 3 м, как в шаге 5.74.
import json, math, sys
from shapely.geometry import Polygon, LineString, Point, box
from shapely.ops import polygonize, unary_union
LAT0, LON0 = 29.56010, 106.57336
def xy(lat, lon): return ((lon - LON0) * math.cos(math.radians(LAT0)) * 111320.0, -(lat - LAT0) * 110540.0)
d = json.load(open(sys.argv[1])); B = json.load(open(sys.argv[2]))["elements"]; H = json.load(open(sys.argv[3]))["elements"]
WE = json.load(open(sys.argv[4]))["elements"]; FS = json.load(open(sys.argv[5]))["elements"] if sys.argv[5] != "-" else []
FR = box(-1100, -1750, 1850, 2000); NEWPLAY = box(-560, -1400, 1750, 1130)
# ---- вода
N = {e["id"]: xy(e["lat"], e["lon"]) for e in WE if e["type"] == "node"}; W = {e["id"]: e for e in WE if e["type"] == "way"}; wat = []
for e in WE:
    if e["type"] != "relation" or e["id"] != 9087399: continue
    outer = [LineString([N[n] for n in W[m["ref"]]["nodes"]]) for m in e["members"] if m.get("role") == "outer" and m["ref"] in W]
    inner = [Polygon([N[n] for n in W[m["ref"]]["nodes"]]) for m in e["members"] if m.get("role") == "inner" and m["ref"] in W]
    for p in polygonize(unary_union(outer)):
        q = p.intersection(box(-1100, 1149.5, 1850, 2000))
        for i in inner: q = q.difference(i)
        if not q.is_empty: wat.append(q)
OLDW = Polygon(d["water"]["ext"], d["water"]["holes"]).buffer(0)
SOUTH = unary_union(wat).simplify(1.5)
WAT = unary_union([OLDW, SOUTH, box(-1100, 1149.0, 1850, 1150.5).intersection(SOUTH.buffer(1.5))]).buffer(0)
if WAT.geom_type != "Polygon": WAT = max(WAT.geoms, key=lambda q: q.area)
assert abs(WAT.intersection(box(-1100, -1750, 1850, 1148)).area - OLDW.intersection(box(-1100, -1750, 1850, 1148)).area) < 1.0
MAIN = max((p for p in getattr(FR.difference(WAT), "geoms", [])), key=lambda q: q.contains(Point(0.0, 0.0)))
have = {(e["type"], e["id"]) for e in d["elements"]}; have_n = {e["id"] for e in d["elements"] if e["type"] == "node"}
old_nodes = {e["id"]: xy(e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
add = []; add_nodes = {}
def take(e, src_nodes, tags=None):
    add.append({"type": "way", "id": e["id"], "nodes": e["nodes"], "tags": tags if tags is not None else e.get("tags", {})})
    for n in e["nodes"]:
        if n not in have_n: add_nodes[n] = src_nodes[n]
# ---- дома
BN = {e["id"]: e for e in B if e["type"] == "node"}; BW = {e["id"]: e for e in B if e["type"] == "way"}; nb = 0; nrel = 0; newfar = []
def poly_of(e, nn):
    pts = [xy(nn[n]["lat"], nn[n]["lon"]) for n in e["nodes"] if n in nn]
    if len(pts) < 4: return None
    pg = Polygon(pts).buffer(0)
    if pg.is_empty: return None
    return pg if pg.geom_type == "Polygon" else max(pg.geoms, key=lambda q: q.area)
def far_of(e, pg):
    t = e.get("tags", {}); h = None
    for key, k in (("height", 1.0), ("building:levels", 3.3)):
        try: h = float(str(t.get(key, "")).replace("m", "").strip()) * k; break
        except ValueError: pass
    q = pg.simplify(3.0)
    if q.geom_type == "Polygon" and len(q.exterior.coords) >= 4: return dict(id=e["id"], h=h, name=t.get("name"), p=[[round(x, 1), round(z, 1)] for x, z in list(q.exterior.coords)[:-1]])
far_ids = {f["id"] for f in d["far"]}; moved = set()
for e in B:
    if e["type"] != "way" or "building" not in e.get("tags", {}) or ("way", e["id"]) in have: continue
    pg = poly_of(e, BN)
    if pg is None: continue
    c = pg.centroid
    if NEWPLAY.contains(c) and MAIN.contains(c): take(e, BN); nb += 1; moved.add(e["id"])
    elif e["id"] not in far_ids and pg.area >= 150 and FR.contains(c) and not MAIN.contains(c):
        f = far_of(e, pg)
        if f: newfar.append(f)
for e in B:
    if e["type"] != "relation" or "building" not in e.get("tags", {}): continue
    for m in e["members"]:
        w = BW.get(m["ref"])
        if m.get("role") != "outer" or w is None or "building" in w.get("tags", {}) or ("way", w["id"]) in have or w["id"] in moved: continue
        pg = poly_of(w, BN)
        if pg is None: continue
        c = pg.centroid
        if NEWPLAY.contains(c) and MAIN.contains(c) and c.y > 480.0:
            take(w, BN, {k: v for k, v in e["tags"].items() if k != "type"}); nrel += 1; moved.add(w["id"])
FN = {e["id"]: e for e in FS if e["type"] == "node"}; seen = far_ids | {f["id"] for f in newfar} | moved | {i for t, i in have if t == "way"}
for e in FS:
    if e["type"] != "way" or e["id"] in seen: continue
    pg = poly_of(e, FN)
    if pg is None or pg.area < 150 or not FR.contains(pg.centroid) or MAIN.contains(pg.centroid): continue
    f = far_of(e, pg)
    if f: newfar.append(f); seen.add(e["id"])
# ---- дороги
HN = {e["id"]: e for e in H if e["type"] == "node"}; nh = 0; dup = 0
OLDHW = unary_union([LineString([old_nodes[n] for n in e["nodes"] if n in old_nodes]).buffer(3.0, quad_segs=2) for e in d["elements"]
                     if e["type"] == "way" and "highway" in e.get("tags", {}) and sum(n in old_nodes for n in e["nodes"]) >= 2])
ZONE = MAIN.buffer(30.0).intersection(box(-560, -1400, 1300, 1160))
for e in H:
    if e["type"] != "way" or "highway" not in e.get("tags", {}) or ("way", e["id"]) in have: continue
    pts = [xy(HN[n]["lat"], HN[n]["lon"]) for n in e["nodes"]]
    if len(pts) < 2 or not any((p[1] > 440.0 or p[0] < -440.0) and ZONE.contains(Point(p)) for p in pts): continue
    ln = LineString(pts)
    if ln.length < 0.5: continue
    if ln.intersection(OLDHW).length > 0.6 * ln.length: dup += 1; continue
    take(e, HN); nh += 1
d["elements"] = [dict(type="node", id=n, lat=round(e["lat"], 7), lon=round(e["lon"], 7)) for n, e in sorted(add_nodes.items())] + d["elements"] + add
d["far"] = [f for f in d["far"] if f["id"] not in moved] + newfar
d["water"] = dict(ext=[[round(x, 1), round(z, 1)] for x, z in WAT.exterior.coords], holes=[[[round(x, 1), round(z, 1)] for x, z in i.coords] for i in WAT.interiors])
d["note"] = d.get("note", "") + " | шаг 5.83: юг полуострова до Янцзы, вода до z = 2000 м (tools/cq/make_osm7.py, ответы Overpass 01.12.2026)"
json.dump(d, open(sys.argv[6], "w", encoding="utf-8"), ensure_ascii=False, separators=(",", ":"))
print("OSM7_OK домов", nb, "домов-отношений", nrel, "дорог", nh, "повторов дорог отброшено", dup, "точек", len(add_nodes), "силуэтов", len(d["far"]), "(новых", len(newfar), ") вода, м2", round(WAT.area))
