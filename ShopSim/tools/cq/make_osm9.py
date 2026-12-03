#!/usr/bin/env python3
# ShopSim, шаг 5.85. «Весь остров», третий район: запад полуострова 渝中 от прежней кромки x = -1500 м до x = -2450 м.
# К выгрузке шага 5.84 (osm8.json) добавляются дома и дороги следующего района; пишет osm9.json.
#   python3 tools/cq/make_osm9.py <osm8.json> <дома> <дороги> <вода> <дома западной полосы или -> <osm9.json>
# Ответы Overpass: overpass_street19_bld.txt, _hw.txt, _water.txt, _far.txt.
# Координаты прежней части сохраняются; дома за новой кромкой остаются лёгкими силуэтами, вода двух рек продолжается до x=-3000 м.
import json, math, sys
from shapely.geometry import Polygon, LineString, Point, box
from shapely.ops import polygonize, unary_union
LAT0, LON0 = 29.56010, 106.57336
def xy(lat, lon): return ((lon - LON0) * math.cos(math.radians(LAT0)) * 111320.0, -(lat - LAT0) * 110540.0)
d = json.load(open(sys.argv[1], encoding="utf-8")); B = json.load(open(sys.argv[2], encoding="utf-8"))["elements"]; H = json.load(open(sys.argv[3], encoding="utf-8"))["elements"]
WE = json.load(open(sys.argv[4], encoding="utf-8"))["elements"]; FS = json.load(open(sys.argv[5], encoding="utf-8"))["elements"] if sys.argv[5] != "-" else []
WX, OLDX = -2450.0, -1500.0
FR = box(-3000.0, -1750, 1850, 2000); NEWPLAY = box(WX, -1400, 1750, 1130)
# ---- вода: продолжение Янцзы и Цзялин на запад; прежняя геометрия к востоку от границы неизменна.
N = {e["id"]: xy(e["lat"], e["lon"]) for e in WE if e["type"] == "node"}; W = {e["id"]: e for e in WE if e["type"] == "way"}; wat = []
WBOX = box(-3000.0, -1750, OLDX + 0.5, 2000)
for e in WE:
    if e["type"] != "relation" or e["id"] not in (9087399, 12982622): continue
    outer = [LineString([N[n] for n in W[m["ref"]]["nodes"] if n in N]) for m in e["members"] if m.get("role") == "outer" and m["ref"] in W]
    inner = [Polygon([N[n] for n in W[m["ref"]]["nodes"] if n in N]) for m in e["members"] if m.get("role") == "inner" and m["ref"] in W and len(W[m["ref"]]["nodes"]) >= 4]
    for p in polygonize(unary_union([q for q in outer if q.length > 0])):
        q = p.intersection(WBOX)
        for i in inner: q = q.difference(i)
        if not q.is_empty: wat.append(q)
assert wat, "Overpass water relations did not yield any polygons in the new area"
OLDW = Polygon(d["water"]["ext"], d["water"]["holes"]).buffer(0)
WEST = unary_union(wat).simplify(1.5)
WAT = unary_union([OLDW, WEST, box(OLDX - 1.0, -1750, OLDX + 0.5, 2000).intersection(WEST.buffer(1.5))]).buffer(0)
if WAT.geom_type != "Polygon": WAT = max(WAT.geoms, key=lambda q: q.area)
KEEP = box(OLDX + 2.0, -1750, 1850, 2000)
assert abs(WAT.intersection(KEEP).area - OLDW.intersection(KEEP).area) < 1.0, (WAT.intersection(KEEP).area, OLDW.intersection(KEEP).area)
MAIN = max((p for p in getattr(FR.difference(WAT), "geoms", [FR.difference(WAT)]) if p.geom_type == "Polygon"), key=lambda q: q.contains(Point(0.0, 0.0)))
assert MAIN.contains(Point(0.0, 0.0)) and MAIN.intersection(NEWPLAY).area > 100000.0, (MAIN.bounds, MAIN.intersection(NEWPLAY).area)
have = {(e["type"], e["id"]) for e in d["elements"]}; have_n = {e["id"] for e in d["elements"] if e["type"] == "node"}
old_nodes = {e["id"]: xy(e["lat"], e["lon"]) for e in d["elements"] if e["type"] == "node"}
add = []; add_nodes = {}
def take(e, src_nodes, tags=None):
    add.append({"type": "way", "id": e["id"], "nodes": e["nodes"], "tags": tags if tags is not None else e.get("tags", {})})
    for n in e["nodes"]:
        if n not in have_n:
            assert n in src_nodes, (e["id"], n)
            add_nodes[n] = src_nodes[n]
# ---- дома и силуэты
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
# ---- дороги: добавляются только новые OSM-линии на суше западнее прежней кромки; повторы геометрии отсекаются.
HN = {e["id"]: e for e in H if e["type"] == "node"}; nh = 0; dup = 0
OLDHW = unary_union([LineString([old_nodes[n] for n in e["nodes"] if n in old_nodes]).buffer(3.0, quad_segs=2) for e in d["elements"]
                     if e["type"] == "way" and "highway" in e.get("tags", {}) and sum(n in old_nodes for n in e["nodes"]) >= 2])
ZONE = MAIN.buffer(30.0).intersection(box(WX - 100.0, -1400, -440, 1160))
for e in H:
    if e["type"] != "way" or "highway" not in e.get("tags", {}) or ("way", e["id"]) in have: continue
    pts = [xy(HN[n]["lat"], HN[n]["lon"]) for n in e["nodes"] if n in HN]
    if len(pts) < 2 or not any(ZONE.contains(Point(p)) for p in pts): continue
    ln = LineString(pts)
    if ln.length < 0.5: continue
    if ln.intersection(OLDHW).length > 0.6 * ln.length: dup += 1; continue
    take(e, HN); nh += 1
# В выгрузке osm8 уже есть два построенных моста «только вид»; сохраняются прежними.
d["elements"] = [dict(type="node", id=n, lat=round(e["lat"], 7), lon=round(e["lon"], 7)) for n, e in sorted(add_nodes.items())] + d["elements"] + add
d["far"] = [f for f in d["far"] if f["id"] not in moved] + newfar
d["water"] = dict(ext=[[round(x, 1), round(z, 1)] for x, z in WAT.exterior.coords], holes=[[[round(x, 1), round(z, 1)] for x, z in i.coords] for i in WAT.interiors])
d["note"] = d.get("note", "") + " | шаг 5.85: запад полуострова до x = -2450 м, вода до x = -3000 м, силуэты западной кромки (tools/cq/make_osm9.py)"
json.dump(d, open(sys.argv[6], "w", encoding="utf-8"), ensure_ascii=False, separators=(",", ":"))
print("OSM9_OK домов", nb, "домов-отношений", nrel, "дорог", nh, "повторов дорог отброшено", dup, "точек", len(add_nodes), "силуэтов", len(d["far"]), "(новых", len(newfar), ", из них на полуострове", int(nfar_pen), ") вода, м2", round(WAT.area))
