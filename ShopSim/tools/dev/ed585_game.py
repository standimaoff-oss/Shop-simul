#!/usr/bin/env python3
# Шаг 5.85: отдельные места движения и проверка нового западного района; версии игры.
import sys
p = "/home/user/ShopSim/src/chongqing.cpp"; s = open(p, encoding="utf-8").read()
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:80], s.count(a))
    s = s.replace(a, b)
vals = list(map(float, sys.argv[1:13])); assert len(vals) == 12
coords = ", ".join("{%g, %g}" % (vals[i], vals[i+1]) for i in range(0, 12, 2))
rep("""        static const float SPOT_W[6][2] = {{-981, -170}, {-666, 957}, {-1359, 668}, {-778, 377}, {-1351, -592}, {-1292, 183}};      // шаг 5.84: CQSPOTS=west - шесть мест западного района
        const char* spotEnv = getenv("CQSPOTS"); const bool spotSouth = spotEnv && std::string(spotEnv) == "south", spotWest = spotEnv && std::string(spotEnv) == "west";
        const float (*SPOT)[2] = spotSouth ? SPOT_S : spotWest ? SPOT_W : SPOT_N;
        if (spotSouth) std::printf("CQTEST места проверки движения: юг (CQSPOTS=south)\\n");
        if (spotWest) std::printf("CQTEST места проверки движения: запад (CQSPOTS=west)\\n");""",
"""        static const float SPOT_W[6][2] = {{-981, -170}, {-666, 957}, {-1359, 668}, {-778, 377}, {-1351, -592}, {-1292, 183}};      // шаг 5.84: запад
        static const float SPOT_W2[6][2] = {""" + coords + """};      // шаг 5.85: новый запад
        const char* spotEnv = getenv("CQSPOTS"); const bool spotSouth = spotEnv && std::string(spotEnv) == "south", spotWest = spotEnv && std::string(spotEnv) == "west", spotWest2 = spotEnv && std::string(spotEnv) == "west2";
        const float (*SPOT)[2] = spotSouth ? SPOT_S : spotWest2 ? SPOT_W2 : spotWest ? SPOT_W : SPOT_N;
        if (spotSouth) std::printf("CQTEST места проверки движения: юг (CQSPOTS=south)\\n");
        if (spotWest) std::printf("CQTEST места проверки движения: запад (CQSPOTS=west)\\n");
        if (spotWest2) std::printf("CQTEST места проверки движения: новый запад (CQSPOTS=west2)\\n");""")
insert = """    // шаг 5.85: следующий западный район x=-1500..-2450 м; отдельные счётчики обеспечивают реальное покрытие новой кромки.
    int west2Mdl = 0, west2Walls = 0, west2Roads = 0, west2X = 0;
    for (const Mdl& m : gMdl) if (m.far <= 0 && m.x < -1500.0f && m.name.rfind("cq_b", 0) == 0) west2Mdl++;
    for (const Wall& w : gWalls) if (w.p.size() >= 2 && w.p[0] < -1500.0f) west2Walls++;
    for (const RoadE& r : gRoads) if (r.p.size() >= 4 && r.p[(r.p.size() / 4) * 2] < -1500.0f) west2Roads++;
    for (const Seg& g : gSeg) if (g.ctl > -2 && (g.x0 + g.x1) * 0.5f < -1500.0f) west2X++;
    const bool district19 = district18 && gPlay[0] < -2400.0f && west2Mdl >= 450 && west2Walls >= 800 && west2Roads >= 250 && west2X >= 130;
    std::printf("CQTEST шаг 5.85: play_west=%.0f west2_models=%d west2_walls=%d west2_roads=%d west2_crossings=%d district19=%d\\n",
                gPlay[0], west2Mdl, west2Walls, west2Roads, west2X, (int)district19);
"""
rep('''    std::printf("CQTEST шаг 5.84: play_west=%.0f west_models=%d west_walls=%d west_roads=%d west_crossings=%d view_bridges=%d shore_walks=%d onto_bridge=%.2f district18=%d\\n",
                gPlay[0], westMdl, westWalls, westRoads, westX, (int)gVBr.size(), vbStarts, vbOver, (int)district18);
''', '''    std::printf("CQTEST шаг 5.84: play_west=%.0f west_models=%d west_walls=%d west_roads=%d west_crossings=%d view_bridges=%d shore_walks=%d onto_bridge=%.2f district18=%d\\n",
                gPlay[0], westMdl, westWalls, westRoads, westX, (int)gVBr.size(), vbStarts, vbOver, (int)district18);
''' + insert)
rep("const bool pass = district18 && district17", "const bool pass = district19 && district18 && district17")
open(p, "w", encoding="utf-8").write(s)
print("ED585_GAME_OK")
# version metadata: Android artefacts are intentionally not built; next Android build will carry 0.5.84 / code 88.
p = "/home/user/ShopSim/src/main.cpp"; s = open(p, encoding="utf-8").read()
assert s.count('"0.5.83-android1"') == 1 and s.count('"0.5.83"') == 1
s = s.replace('"0.5.83-android1"', '"0.5.84-android1"').replace('"0.5.83"', '"0.5.84"')
open(p, "w", encoding="utf-8").write(s)
p = "/home/user/ShopSim/android/AndroidManifest.xml"; s = open(p, encoding="utf-8").read()
assert s.count('android:versionCode="87"') == 1 and s.count('android:versionName="0.5.83-android1"') == 1
s = s.replace('android:versionCode="87"', 'android:versionCode="88"').replace('android:versionName="0.5.83-android1"', 'android:versionName="0.5.84-android1"')
open(p, "w", encoding="utf-8").write(s)
print("VERSION_OK")
