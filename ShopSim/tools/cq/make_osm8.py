#!/usr/bin/env python3
# ShopSim, шаг 5.84. «Весь остров», второй район: запад полуострова 渝中 от прежней кромки (x = -560 м) до x = -1500 м,
# от берега Цзялин до берега Янцзы. К выгрузке шага 5.83 (osm7.json) добавляются дома и дороги этого района. Пишет osm8.json.
#   python3 tools/cq/make_osm8.py <osm7.json> <дома> <дороги> <вода> <дома дальней западной полосы или -> <osm8.json>
# Ответы Overpass на запросы overpass_street18_bld.txt, _hw.txt, _water.txt, _far.txt (02.12.2026 по часам сервера OSM).
# Что добавляется:
#   * дома (way с тегом building), которых нет в osm7.json, с центром на полуострове в рамке x -1500..1750, z -1400..1130 м;
#     дома-отношения (relation building) - только к западу от x = -560 м: наружный контур с тегами отношения;
#   * дороги и дорожки (highway), которых нет в osm7.json, если хотя бы одна точка лежит на полуострове к западу от x = -440 м;
#     линия, которая на 60 % длины идёт по уже имеющейся дороге (ближе 3 м), не берётся;
#   * вода: прежний многоугольник (до x = -1100 м) + продолжение обеих рек до x = -2050 м из отношений 9087399 (Янцзы) и
#     12982622 (Цзялин) - берег к востоку от x = -1100 м остаётся точка в точку прежним;
#   * силуэты "far": прежние, минус те, что стали настоящими домами, плюс дома из ответов за реками и дома полуострова
#     к западу от новой кромки (x -2050..-1500 м) - их черёд в следующих районах; контур упрощён до 3 м;
#   * "vbridges": мосты «только вид» - 黄花园大桥 (Цзялин) и 重庆长江大桥 (Янцзы): ось (середина между проезжими частями OSM,
#     прямая по методу наименьших квадратов), ближний и дальний концы, ширина по разбросу линий + 2 х 7 м.
import json, math, sys
import numpy as np
from shapely.geometry import Polygon, LineString, Point, box
from shapely.ops import polygonize, unary_union
LAT0, LON0 = 29.56010, 106.57336
def xy(lat, lon): return ((lon - LON0) * math.cos(math.radians(LAT0)) * 111320.0, -(lat - LAT0) * 110540.0)
d = json.load(open(sys.argv[1])); B = json.load(open(sys.argv[2]))["elements"]; H = json.load(open(sys.argv[3]))["elements"]
WE = json.load(open(sys.argv[4]))["elements"]; FS = json.load(open(sys.argv[5]))["elements"] if sys.argv[5] != "-" else []
WX, OLDX, OLDFX = -1500.0, -560.0, -1100.0
FR = box(WX - 550.0, -1750, 1850, 2000); NEWPLAY = box(WX, -1400, 1750, 1130)
# ---- вода
N = {e["id"]: xy(e["lat"], e["lon"]) for e in WE if e["type"] == "node"}; W = {e["id"]: e for e in WE if e["type"] == "way"}; wat = []
WBOX = box(WX - 550.0, -1750, OLDFX + 0.5, 2000)
for e in WE:
    if e["type"] != "relation" or e["id"] not in (9087399, 12982622): continue
    outer = [LineString([N[n] for n in W[m["ref"]]["nodes"]]) for m in e["members"] if m.get("role") == "outer" and m["ref"] in W]
    inner = [Polygon([N[n] for n in W[m["ref"]]["nodes"]]) for m in e["members"] if m.get("role") == "inner" and m["ref"] in W and len(W[m["ref"]]["nodes"]) >= 4]
    for p in polygonize(unary_union(outer)):
        q = p.intersection(WBOX)
        for i in inner: q = q.difference(i)
        if not q.is_empty: wat.append(q)
OLDW = Polygon(d["water"]["ext"], d["water"]["holes"]).buffer(0)
WEST = unary_union(wat).simplify(1.5)
WAT = unary_union([OLDW, WEST, box(OLDFX - 1.0, -1750, OLDFX + 0.5, 2000).intersection(WEST.buffer(1.5))]).buffer(0)
if WAT.geom_type != "Polygon": WAT = max(WAT.geoms, key=lambda q: q.area)
KEEP = box(OLDFX + 2.0, -1750, 1850, 2000)
assert abs(WAT.intersection(KEEP).area - OLDW.intersection(KEEP).area) < 1.0, (WAT.intersection(KEEP).area, OLDW.intersection(KEEP).area)
MAIN = max((p for p in getattr(FR.difference(WAT), "geoms", [])), key=lambda q: q.contains(Point(0.0, 0.0)))
assert MAIN.contains(Point(0.0, 0.0)) and MAIN.contains(Point(-1400.0, 0.0))
have = {(e["type"], e["id"]) for e in d["elements"]}; have_n = {e["id"] for e in d["elements"] if e["type"] == "node"}
old_nodes = {e["id"]: xy(e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
add = []; add_nodes = {}
def take(e, src_nodes, tags=None):
    add.append({"type": "way", "id": e["id"], "nodes": e["nodes"], "tags": tags if tags is not None else e.get("tags", {})})
    for n in e["nodes"]:
        if n not in have_n: add_nodes[n] = src_nodes[n]
# ---- дома
BN = {e["id"]: e for e in B if e["type"] == "node"}; BW = {e["id"]: e for e in B if e["type"] == "way"}; nb = 0; nrel = 0; newfar = []; nfar_pen = 0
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
def is_far(c): return FR.contains(c) and (not MAIN.contains(c) or c.x < WX)
for e in B:
    if e["type"] != "way" or "building" not in e.get("tags", {}) or ("way", e["id"]) in have: continue
    pg = poly_of(e, BN)
    if pg is None: continue
    c = pg.centroid
    if NEWPLAY.contains(c) and MAIN.contains(c): take(e, BN); nb += 1; moved.add(e["id"])
    elif e["id"] not in far_ids and pg.area >= 150 and is_far(c):
        f = far_of(e, pg)
        if f: newfar.append(f); nfar_pen += MAIN.contains(c)
for e in B:
    if e["type"] != "relation" or "building" not in e.get("tags", {}): continue
    for m in e["members"]:
        w = BW.get(m["ref"])
        if m.get("role") != "outer" or w is None or "building" in w.get("tags", {}) or ("way", w["id"]) in have or w["id"] in moved: continue
        pg = poly_of(w, BN)
        if pg is None: continue
        c = pg.centroid
        if NEWPLAY.contains(c) and MAIN.contains(c) and c.x < OLDX:
            take(w, BN, {k: v for k, v in e["tags"].items() if k != "type"}); nrel += 1; moved.add(w["id"])
FN = {e["id"]: e for e in FS if e["type"] == "node"}; seen = far_ids | {f["id"] for f in newfar} | moved | {i for t, i in have if t == "way"}
for e in FS:
    if e["type"] != "way" or "building" not in e.get("tags", {}) or e["id"] in seen: continue
    pg = poly_of(e, FN)
    if pg is None or pg.area < 150 or not is_far(pg.centroid): continue
    f = far_of(e, pg)
    if f: newfar.append(f); seen.add(e["id"]); nfar_pen += MAIN.contains(pg.centroid)
# ---- дороги
HN = {e["id"]: e for e in H if e["type"] == "node"}; nh = 0; dup = 0
OLDHW = unary_union([LineString([old_nodes[n] for n in e["nodes"] if n in old_nodes]).buffer(3.0, quad_segs=2) for e in d["elements"]
                     if e["type"] == "way" and "highway" in e.get("tags", {}) and sum(n in old_nodes for n in e["nodes"]) >= 2])
ZONE = MAIN.buffer(30.0).intersection(box(WX - 100.0, -1400, -440, 1160))
for e in H:
    if e["type"] != "way" or "highway" not in e.get("tags", {}) or ("way", e["id"]) in have: continue
    pts = [xy(HN[n]["lat"], HN[n]["lon"]) for n in e["nodes"]]
    if len(pts) < 2 or not any(ZONE.contains(Point(p)) for p in pts): continue
    ln = LineString(pts)
    if ln.length < 0.5: continue
    if ln.intersection(OLDHW).length > 0.6 * ln.length: dup += 1; continue
    take(e, HN); nh += 1
# ---- мосты «только вид»
vb = []
for name in ("黄花园大桥", "重庆长江大桥"):
    P = []
    for e in H:
        t = e.get("tags", {})
        if e["type"] == "way" and t.get("name") == name and t.get("bridge") and t.get("highway") == "trunk":
            ln = LineString([xy(HN[n]["lat"], HN[n]["lon"]) for n in e["nodes"]])
            P += [ln.interpolate(s).coords[0] for s in np.arange(0.0, ln.length, 5.0)]
    P = np.array(P); c = P.mean(axis=0); u = np.linalg.svd(P - c)[2][0]
    far_pt = max(P, key=lambda p: -MAIN.distance(Point(p)) * -1.0 if False else Point(p).distance(MAIN))
    if np.dot(far_pt - c, u) < 0: u = -u                                # ось смотрит от полуострова на тот берег
    s = (P - c) @ u; n_ = np.array([-u[1], u[0]]); o = (P - c) @ n_
    A = c + u * s.min(); Bp = c + u * s.max()
    vb.append(dict(name=name, A=[round(float(A[0]), 1), round(float(A[1]), 1)], B=[round(float(Bp[0]), 1), round(float(Bp[1]), 1)], half=round(float(o.max() - o.min()) / 2 + 7.0, 1), off=round(float(o.max() + o.min()) / 2, 2)))
d["elements"] = [dict(type="node", id=n, lat=round(e["lat"], 7), lon=round(e["lon"], 7)) for n, e in sorted(add_nodes.items())] + d["elements"] + add
d["far"] = [f for f in d["far"] if f["id"] not in moved] + newfar
d["water"] = dict(ext=[[round(x, 1), round(z, 1)] for x, z in WAT.exterior.coords], holes=[[[round(x, 1), round(z, 1)] for x, z in i.coords] for i in WAT.interiors])
d["vbridges"] = vb
d["note"] = d.get("note", "") + " | шаг 5.84: запад полуострова до x = -1500 м, вода до x = -2050 м, мосты «только вид» (tools/cq/make_osm8.py, ответы Overpass 02.12.2026)"
json.dump(d, open(sys.argv[6], "w", encoding="utf-8"), ensure_ascii=False, separators=(",", ":"))
print("OSM8_OK домов", nb, "домов-отношений", nrel, "дорог", nh, "повторов дорог отброшено", dup, "точек", len(add_nodes), "силуэтов", len(d["far"]), "(новых", len(newfar), ", из них на полуострове", int(nfar_pen), ") вода, м2", round(WAT.area), "мосты", vb)
