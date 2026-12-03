#!/usr/bin/env python3
# ShopSim, шаг 5.75. Выгрузка шага 5.74 (osm5.json) + канатная дорога 长江索道 и Большой театр из ответа Overpass на запрос
# tools/cq/overpass_street9_cable.txt -> osm6.json. Добавляются: две линии aerialway=cable_car (129498052, 1499802147), их станции
# (точки и здание 上新街 584370215), полный контур 重庆大剧院 (486221629; в osm5.json он был только упрощённым силуэтом дальнего берега).
# Из списка силуэтов "far" театр и южная станция убираются - теперь это модели.
#   python3 tools/cq/make_osm6.py <osm5.json> <ответ Overpass> <osm6.json>
import json, sys
d = json.load(open(sys.argv[1])); a = json.load(open(sys.argv[2]))
an = {e["id"]: e for e in a["elements"] if e["type"] == "node"}; have = {(e["type"], e["id"]) for e in d["elements"]}
TAKE = {486221629, 584370215}; add_n = set(); nw = 0
for e in a["elements"]:
    t = e.get("tags", {})
    if e["type"] == "way" and (t.get("aerialway") == "cable_car" or e["id"] in TAKE) and ("way", e["id"]) not in have:
        d["elements"].append({"type": "way", "id": e["id"], "nodes": e["nodes"], "tags": t}); add_n |= set(e["nodes"]); nw += 1
    elif e["type"] == "node" and "aerialway" in t: add_n.add(e["id"])
for n in sorted(add_n):
    if ("node", n) not in have:
        e = an[n]; q = {"type": "node", "id": n, "lat": e["lat"], "lon": e["lon"]}
        if e.get("tags"): q["tags"] = e["tags"]
        d["elements"].append(q)
d["far"] = [f for f in d["far"] if f["id"] not in TAKE]
d["note"] = d.get("note", "") + " | шаг 5.75: + 长江索道 (aerialway), 重庆大剧院 (tools/cq/make_osm6.py)"
json.dump(d, open(sys.argv[3], "w", encoding="utf-8"), ensure_ascii=False, separators=(",", ":"))
print("OSM6_OK линий добавлено", nw, "точек", len(add_n), "силуэтов осталось", len(d["far"]))
