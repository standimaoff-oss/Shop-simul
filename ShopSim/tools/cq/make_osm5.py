# ShopSim, шаг 5.74. Сокращает ответ Overpass до того, что нужно сборке Чунцина, и пишет tools/cq/osm5.json.gz.
#   python3 tools/cq/make_osm5.py <ответ на overpass_street7.txt> <ответ на overpass_street8_far.txt> <osm5.json>
# Остаются: дома, дороги и рельсы в рамке x -450..1800, z -1500..450 м (метры от памятника); берега рек (отношения OSM 9087399 -
# Янцзы и 12982622 - Цзялин) одним многоугольником "water", обрезанным рамкой и упрощённым до 1,5 м; контуры домов дальних
# берегов "far" (упрощены до 3 м, высота - тег height или этажи x 3,3 м, если они есть).
import json, math, sys
from shapely.geometry import Polygon, LineString, Point, box
from shapely.ops import polygonize, unary_union
LAT0, LON0 = 29.56010, 106.57336
def xy(lat, lon): return ((lon - LON0) * math.cos(math.radians(LAT0)) * 111320.0, -(lat - LAT0) * 110540.0)
E = json.load(open(sys.argv[1]))["elements"]
N = {e["id"]: xy(e["lat"], e["lon"]) for e in E if e["type"] == "node"}; W = {e["id"]: e for e in E if e["type"] == "way"}; R = [e for e in E if e["type"] == "relation"]
FR = box(-1100, -1750, 1850, 1150); wat = []
for e in R:
    if e.get("tags", {}).get("natural") != "water": continue
    outer = [LineString([N[n] for n in W[m["ref"]]["nodes"]]) for m in e["members"] if m.get("role") == "outer" and m["ref"] in W]
    inner = [Polygon([N[n] for n in W[m["ref"]]["nodes"]]) for m in e["members"] if m.get("role") == "inner" and m["ref"] in W]
    for p in polygonize(unary_union(outer)):
        q = p.intersection(FR)
        for i in inner: q = q.difference(i)
        if not q.is_empty: wat.append(q)
WAT = unary_union(wat).simplify(1.5)
KEEP = box(-450, -1500, 1800, 450); relw = {m["ref"] for r in R if "building" in r.get("tags", {}) for m in r["members"]}; keep = []; used = set()
for e in W.values():
    t = e.get("tags", {}); pts = [N[n] for n in e["nodes"] if n in N]
    if not pts or not (e["id"] in relw or any(KEEP.contains(Point(p)) for p in pts)): continue
    if e["id"] not in relw and not any(k in t for k in ("building", "building:part", "highway", "railway")): continue
    keep.append(e); used.update(e["nodes"])
nodes = [dict(type="node", id=e["id"], lat=round(e["lat"], 7), lon=round(e["lon"], 7)) for e in E if e["type"] == "node" and e["id"] in used]
have = {e["id"] for e in keep}
F = json.load(open(sys.argv[2]))["elements"]; FN = {e["id"]: (e["lat"], e["lon"]) for e in F if e["type"] == "node"}; far = []
for e in F:
    if e["type"] != "way" or e["id"] in have: continue
    t = e.get("tags", {}); pts = [xy(*FN[n]) for n in e["nodes"] if n in FN]
    if len(pts) < 4: continue
    pg = Polygon(pts).buffer(0)
    if pg.is_empty or pg.area < 150 or not FR.contains(pg.centroid): continue
    h = None
    for key, k in (("height", 1.0), ("building:levels", 3.3)):
        try: h = float(str(t.get(key, "")).replace("m", "").strip()) * k; break
        except ValueError: pass
    q = pg.simplify(3.0)
    if q.geom_type == "Polygon": far.append(dict(id=e["id"], h=h, name=t.get("name"), p=[[round(x, 1), round(z, 1)] for x, z in list(q.exterior.coords)[:-1]]))
out = dict(note="ShopSim 5.74: ответ Overpass (overpass_street7.txt, 30.11.2026), сокращённый; water - берега рек, far - дома дальних берегов (overpass_street8_far.txt)",
           elements=nodes + keep + [r for r in R if "building" in r.get("tags", {})],
           water=dict(ext=[[round(x, 1), round(z, 1)] for x, z in WAT.exterior.coords], holes=[[[round(x, 1), round(z, 1)] for x, z in i.coords] for i in WAT.interiors]), far=far)
open(sys.argv[3], "w", encoding="utf-8").write(json.dumps(out, ensure_ascii=False, separators=(",", ":")))
print("OSM5_OK узлов", len(nodes), "линий", len(keep), "дальних домов", len(far), "вода, м2", round(WAT.area))
