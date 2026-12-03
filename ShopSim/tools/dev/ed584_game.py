import sys
# правки игры шага 5.84: строка VB, проверка district18, CQSPOTS=west, предел прохожих. Аргументы: шесть пар x z мест запада, предел прохожих
sp = [float(a) for a in sys.argv[1:13]]; cap = int(sys.argv[13])
p = "/home/user/ShopSim/src/chongqing.cpp"; s = open(p, encoding="utf-8").read()
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (a[:70], s.count(a)); s = s.replace(a, b)
rep("std::vector<BrEnd> gBrEnd;", "std::vector<BrEnd> gBrEnd;\nstruct VBr { float ax, az, tx, tz, wa, s1, half; };      // шаг 5.84: мост «только вид» (строка VB): ось, место берега на оси, конец полотна, полуширина\nstd::vector<VBr> gVBr;")
rep("""        else if (k == "BE") {""", """        else if (k == "VB") { VBr b{0, 0, 0, 0, 0, 0, 0}; ss >> b.ax >> b.az >> b.tx >> b.tz >> b.wa >> b.s1 >> b.half; if (ss) gVBr.push_back(b); }
        else if (k == "BE") {""")
rep("few ? 300.0f : 1500.0f);      // шаг 5.83: город вырос на треть - людей до 1500 (было 1150), чтобы на улицах было так же людно",
    "few ? 300.0f : %d.0f);      // шаг 5.84: город снова вырос - людей до %d (в 5.83 было 1500), чтобы на улицах было так же людно" % (cap, cap))
rep("""        const char* spotEnv = getenv("CQSPOTS"); const bool spotSouth = spotEnv && std::string(spotEnv) == "south";
        const float (*SPOT)[2] = spotSouth ? SPOT_S : SPOT_N;
        if (spotSouth) std::printf("CQTEST места проверки движения: юг (CQSPOTS=south)\\n");""",
"""        static const float SPOT_W[6][2] = {{%g, %g}, {%g, %g}, {%g, %g}, {%g, %g}, {%g, %g}, {%g, %g}};      // шаг 5.84: CQSPOTS=west - шесть мест западного района
        const char* spotEnv = getenv("CQSPOTS"); const bool spotSouth = spotEnv && std::string(spotEnv) == "south", spotWest = spotEnv && std::string(spotEnv) == "west";
        const float (*SPOT)[2] = spotSouth ? SPOT_S : spotWest ? SPOT_W : SPOT_N;
        if (spotSouth) std::printf("CQTEST места проверки движения: юг (CQSPOTS=south)\\n");
        if (spotWest) std::printf("CQTEST места проверки движения: запад (CQSPOTS=west)\\n");""" % tuple(sp))
rep("initWalkers(1500); gWalkActive", "initWalkers(%d); gWalkActive" % cap)
rep("""    long long incPaid = 0; bool incense = gInc.ok;""", """    // шаг 5.84: «весь остров», запад - от прежней кромки x = -560 м до x = -1500 м; мосты 黄花园大桥 и 重庆长江大桥 только для вида:
    // от берега идём по оси моста и по четырём линиям рядом - дальше кромки берега (с запасом 1,5 м) пройти нельзя
    int westMdl = 0, westWalls = 0, westRoads = 0, westX = 0;
    for (const Mdl& m : gMdl) if (m.far <= 0 && m.x < -560.0f && m.name.rfind("cq_b", 0) == 0) westMdl++;
    for (const Wall& w : gWalls) if (w.p.size() >= 2 && w.p[0] < -560.0f) westWalls++;
    for (const RoadE& r : gRoads) if (r.p.size() >= 4 && r.p[(r.p.size() / 4) * 2] < -560.0f) westRoads++;
    for (const Seg& g : gSeg) if (g.ctl > -2 && (g.x0 + g.x1) * 0.5f < -560.0f) westX++;
    float vbOver = -1e9f; int vbStarts = 0, vbBridges = 0;
    for (const VBr& b : gVBr) {
        int got = 0;
        for (int k = -2; k <= 2; k++) {
            const float off = (float)k * b.half * 0.4f;
            for (float back = 3.0f; back <= 40.0f; back += 1.0f) {
                float x1 = CX + b.ax + b.tx * (b.wa - back) - b.tz * off, z1 = CZ + b.az + b.tz * (b.wa - back) + b.tx * off;
                if (blocked(x1, z1, 0.35f)) continue;
                for (int i = 0; i < 800; i++) {
                    float nx = x1 + b.tx * 0.1f, nz = z1 + b.tz * 0.1f; const float ox = x1, oz = z1; walk(ox, oz, nx, nz, 0.35f);
                    if (std::hypot(nx - ox, nz - oz) < 0.02f) break;
                    x1 = nx; z1 = nz; vbOver = std::max(vbOver, (x1 - CX - b.ax) * b.tx + (z1 - CZ - b.az) * b.tz - b.wa);
                }
                vbOver = std::max(vbOver, (x1 - CX - b.ax) * b.tx + (z1 - CZ - b.az) * b.tz - b.wa);
                got++; vbStarts++; break;
            }
        }
        if (got > 0) vbBridges++;
    }
    const bool district18 = district17 && gPlay[0] < -1450.0f && westMdl >= 150 && westWalls >= 150 && westRoads >= 60 && westX >= 30
                            && (int)gVBr.size() == 2 && vbBridges == 2 && vbOver <= 1.5f;
    std::printf("CQTEST шаг 5.84: play_west=%.0f west_models=%d west_walls=%d west_roads=%d west_crossings=%d view_bridges=%d shore_walks=%d onto_bridge=%.2f district18=%d\\n",
                gPlay[0], westMdl, westWalls, westRoads, westX, (int)gVBr.size(), vbStarts, vbOver, (int)district18);
    long long incPaid = 0; bool incense = gInc.ok;""")
rep("const bool pass = district17 && district16", "const bool pass = district18 && district17 && district16")
open(p, "w", encoding="utf-8").write(s)
p = "/home/user/ShopSim/src/main.cpp"; s = open(p, encoding="utf-8").read()
rep('#define SHOPSIM_VERSION "0.5.82-android1"', '#define SHOPSIM_VERSION "0.5.83-android1"'); rep('#define SHOPSIM_VERSION "0.5.82"', '#define SHOPSIM_VERSION "0.5.83"')
open(p, "w", encoding="utf-8").write(s)
p = "/home/user/ShopSim/android/AndroidManifest.xml"; s = open(p, encoding="utf-8").read()
rep('android:versionCode="86"', 'android:versionCode="87"'); rep('android:versionName="0.5.82-android1"', 'android:versionName="0.5.83-android1"')
open(p, "w", encoding="utf-8").write(s)
print("ED2_OK")
