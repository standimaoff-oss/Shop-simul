// ShopSim - загрузка города из текстового файла
#include "island.h"
#include "swiss.h"
#include "berlin.h"
#include "beijing.h"
#include "chongqing.h"
#include "city.h"
#include "airport.h"
#include "homes.h"
#include "plat.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <map>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdlib>

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static bool readPoly(std::istringstream& ss, Poly& p) {
    int nr = 0;
    if (!(ss >> nr) || nr < 1 || nr > 1000) return false;
    p.rings.resize(nr);
    for (int r = 0; r < nr; r++) {
        int n = 0;
        if (!(ss >> n) || n < 0 || n > 100000) return false;
        p.rings[r].resize(n);
        for (int i = 0; i < n; i++)
            if (!(ss >> p.rings[r][i].x >> p.rings[r][i].z)) return false;
    }
    // выбрасываем вырожденные дыры
    for (size_t r = p.rings.size(); r-- > 1;)
        if (p.rings[r].size() < 3) p.rings.erase(p.rings.begin() + r);
    return p.rings[0].size() >= 3;
}

static bool readLine(std::istringstream& ss, int n, std::vector<V2>& pts) {
    if (n < 0 || n > 100000) return false;
    pts.resize(n);
    for (int i = 0; i < n; i++)
        if (!(ss >> pts[i].x >> pts[i].z)) return false;
    return true;
}

bool City::load(const char* path) {
    std::string fileText;
    if (!plat::readText(path, fileText)) return false;      // на телефоне файл лежит внутри APK
    std::istringstream f(fileText);
    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::string text;
        size_t bar = line.find('|');
        if (bar != std::string::npos) {
            text = trim(line.substr(bar + 1));
            line = line.substr(0, bar);
        }
        std::istringstream ss(line);
        std::string tag;
        ss >> tag;
        if (tag == "NAME") name = text;
        else if (tag == "ORIGIN") ss >> lat0 >> lon0;
        else if (tag == "BOUNDS") ss >> minx >> minz >> maxx >> maxz;
        else if (tag == "PLAY") ss >> px0 >> pz0 >> px1 >> pz1;
        else if (tag == "B") {
            Building b;
            ss >> b.kind >> b.levels >> b.h >> b.seed;
            if (!readPoly(ss, b.poly)) continue;
            b.minx = b.minz = 1e9f; b.maxx = b.maxz = -1e9f;
            for (auto& p : b.poly.rings[0]) {
                b.minx = std::min(b.minx, p.x); b.maxx = std::max(b.maxx, p.x);
                b.minz = std::min(b.minz, p.z); b.maxz = std::max(b.maxz, p.z);
            }
            buildings.push_back(std::move(b));
        } else if (tag == "R") {
            Road r; int n = 0;
            ss >> r.cls >> r.w >> r.lanes >> r.oneway >> r.dirt >> n;
            if (!readLine(ss, n, r.pts) || n < 2) continue;
            r.name = text;
            roads.push_back(std::move(r));
        } else if (tag == "M") {
            Marking m; int n = 0;
            ss >> m.type >> n;
            if (!readLine(ss, n, m.pts) || n < 2) continue;
            markings.push_back(std::move(m));
        } else if (tag == "A") {
            Area a;
            ss >> a.type >> a.sport;
            if (!readPoly(ss, a.poly)) continue;
            if (a.type == 10) { rivers.push_back(std::move(a.poly)); continue; }
            areas.push_back(std::move(a));
        } else if (tag == "GH") {
            V2 q{0, 0}; ss >> q.x >> q.z; groundHoles.push_back(q);
        } else if (tag == "GP") {
            Poly gp; if (readPoly(ss, gp)) groundPolys.push_back(std::move(gp));
        } else if (tag == "F") {
            Fence fe; int n = 0;
            ss >> fe.kind >> fe.h >> n;
            if (!readLine(ss, n, fe.pts) || n < 2) continue;
            fences.push_back(std::move(fe));
        } else if (tag == "O") {
            Obj o;
            ss >> o.type >> o.x >> o.z >> o.ang >> o.param >> o.gen;
            objs.push_back(std::move(o));
        } else if (tag == "P") {
            Poi p;
            ss >> p.kind >> p.x >> p.z;
            p.name = text;
            pois.push_back(std::move(p));
        } else if (tag == "S") {
            Sign s;
            ss >> s.x >> s.z >> s.ang >> s.lv;
            s.text = text;
            if (!s.text.empty()) signs.push_back(std::move(s));
        } else if (tag == "U") {
            Premise p; int n = 0;
            ss >> p.type >> p.building >> p.ceil >> p.rent >> p.price >> p.traffic >> p.doorEdge >> p.doorT >> n;
            if (!readLine(ss, n, p.pts) || n < 3) continue;
            p.ext.assign(n, 1);
            for (int i = 0; i < n; i++) ss >> p.ext[i];
            size_t b2 = text.find('|');
            p.title = trim(b2 == std::string::npos ? text : text.substr(0, b2));
            if (b2 != std::string::npos) p.addr = trim(text.substr(b2 + 1));
            double a2 = 0;
            for (int i = 0; i < n; i++) { V2 a = p.pts[i], b = p.pts[(i + 1) % n]; a2 += (double)a.x * b.z - (double)b.x * a.z; }
            p.area = (float)std::fabs(a2 * 0.5);
            if (p.doorEdge < 0 || p.doorEdge >= n) p.doorEdge = 0;
            V2 a = p.pts[p.doorEdge], b = p.pts[(p.doorEdge + 1) % n];
            p.door = {a.x + (b.x - a.x) * p.doorT, a.z + (b.z - a.z) * p.doorT};
            float len = std::hypot(b.x - a.x, b.z - a.z);
            V2 nn = {(b.z - a.z) / len, -(b.x - a.x) / len};
            if (a2 < 0) { nn.x = -nn.x; nn.z = -nn.z; }       // нормаль наружу при любом обходе контура
            p.n = nn;
            econScale(p);
            premises.push_back(std::move(p));
        }
    }
    if (px1 <= px0 || pz1 <= pz0) {                 // в старом файле города зоны нет: 120 м от края
        float m = std::min(120.0f, std::min(maxx - minx, maxz - minz) * 0.2f);
        px0 = minx + m; pz0 = minz + m; px1 = maxx - m; pz1 = maxz - m;
    }
    buildBridges();
    planBuildingModels();
    decorate();
    buildGrid();          // шаг 5.14: дворовым украшениям нужна сетка зданий (раньше blocked() здесь всегда отвечал «свободно»)
    decorateSport();      // шаг 5.42 (после сетки зданий: мачты и трибуны не ставятся в дома)
    decorateParks();
    decorateYards();
    buildGrid();
    buildParking();
    decorateServices();
    placeBank();
    placeAirport();
    decoratePrivate();
    fixPremiseDoors();
    addBusStops();
    placeIsland();
    { std::string dir = path; size_t sl = dir.find_last_of("/\\"); dir = sl == std::string::npos ? std::string() : dir.substr(0, sl + 1); placeBerlin(dir); cq::load(dir); sw::loadTerrain(dir); placeSwiss(); if (!bj::load(dir)) printf("CITY beijing: нет данных (beijing.txt)\n"); }
    return !buildings.empty() || !roads.empty();
}

// шаг 5.22: вход в помещение не должен упираться в соседнее здание. Если перед дверью нет свободного места,
// дверь переносится на другую наружную стену того же помещения - туда, где перед ней свободно.
void City::fixPremiseDoors() {
    auto freeScore = [&](V2 d, V2 n) {
        int k = 0;
        for (float t : {1.6f, 3.0f, 5.0f}) if (!blocked(d.x + n.x * t, d.z + n.z * t, 0.4f)) k++;
        return k;
    };
    int moved = 0;
    for (Premise& p : premises) {
        if (freeScore(p.door, p.n) >= 2) continue;
        const int n = (int)p.pts.size();
        double a2 = 0;
        for (int i = 0; i < n; i++) { V2 a = p.pts[i], b = p.pts[(i + 1) % n]; a2 += (double)a.x * b.z - (double)b.x * a.z; }
        float best = 0; int be = -1; float bt = 0.5f; V2 bd{0, 0}, bn{1, 0};
        for (int e = 0; e < n; e++) {
            if (e < (int)p.ext.size() && !p.ext[e]) continue;
            V2 a = p.pts[e], b = p.pts[(e + 1) % n];
            float len = std::hypot(b.x - a.x, b.z - a.z);
            if (len < 1.8f) continue;
            V2 nn = {(b.z - a.z) / len, -(b.x - a.x) / len};
            if (a2 < 0) { nn.x = -nn.x; nn.z = -nn.z; }
            for (float t : {0.5f, 0.3f, 0.7f}) {
                V2 d = {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t};
                int fs = freeScore(d, nn);
                if (fs < 2) continue;
                float sc = fs * 10.0f + std::min(len, 8.0f) - (t == 0.5f ? 0.0f : 0.5f);
                float rd = 60.0f;
                for (const Road& r : roads) {
                    if (r.cls > 6) continue;
                    for (size_t q = 0; q + 1 < r.pts.size(); q++) rd = std::min(rd, distPointSeg(d.x + nn.x * 3.0f, d.z + nn.z * 3.0f, r.pts[q], r.pts[q + 1]));
                }
                sc -= rd * 0.3f;                    // ближе к улице или тротуару - лучше
                if (be < 0 || sc > best) { best = sc; be = e; bt = t; bd = d; bn = nn; }
            }
        }
        if (be >= 0) { p.doorEdge = be; p.doorT = bt; p.door = bd; p.n = bn; moved++; continue; }
        // Свободной наружной стены нет (единственный фасад закрыт пристройкой): помещение переезжает на противоположную
        // сторону того же дома, ко двору. Размер и номер помещения остаются прежними.
        if (p.building < 0 || p.building >= (int)buildings.size() || n != 4) continue;
        const Building& B = buildings[p.building];
        const int e0 = p.doorEdge, e1 = (e0 + 2) % 4;
        V2 a = p.pts[e0], b = p.pts[(e0 + 1) % 4], c = p.pts[e1];
        float len = std::hypot(b.x - a.x, b.z - a.z);
        V2 dir = {(b.x - a.x) / len, (b.z - a.z) / len}, nn = p.n, mid = {(a.x + b.x) * 0.5f, (a.z + b.z) * 0.5f};
        float depth = std::fabs((c.x - b.x) * nn.x + (c.z - b.z) * nn.z), W = 0;
        for (float t = 0.3f; t < 40.0f; t += 0.1f) if (!pointInPoly(B.poly, mid.x - nn.x * t, mid.z - nn.z * t)) { W = t; break; }
        if (W - depth < 0.5f) continue;
        bool done = false;
        for (float sft : {0.0f, 3.0f, -3.0f, 6.0f, -6.0f, 9.0f, -9.0f, 12.0f, -12.0f}) {
            std::vector<V2> np(4);
            V2 cen = {0, 0};
            for (int i = 0; i < 4; i++) { np[i] = {p.pts[i].x - nn.x * (W - depth) + dir.x * sft, p.pts[i].z - nn.z * (W - depth) + dir.z * sft}; cen.x += np[i].x * 0.25f; cen.z += np[i].z * 0.25f; }
            bool ok = true;
            for (int i = 0; i < 4 && ok; i++) ok = pointInPoly(B.poly, np[i].x + (cen.x - np[i].x) * 0.06f, np[i].z + (cen.z - np[i].z) * 0.06f);
            V2 d = {(np[e1].x + np[(e1 + 1) % 4].x) * 0.5f, (np[e1].z + np[(e1 + 1) % 4].z) * 0.5f}, dn = {-nn.x, -nn.z};
            if (!ok || freeScore(d, dn) < 3) continue;
            for (const Obj& o : objs) if (o.type == "entrance" && std::hypot(o.x - d.x, o.z - d.z) < len * 0.5f + 2.2f) ok = false;
            for (const Premise& q : premises) {
                if (&q == &p || q.building != p.building) continue;
                for (V2 v : q.pts) if (std::hypot(v.x - cen.x, v.z - cen.z) < std::max(len, depth) * 0.75f) ok = false;
            }
            if (!ok) continue;
            p.pts = np; p.ext.assign(4, 0); p.ext[e1] = 1;
            p.doorEdge = e1; p.doorT = 0.5f; p.door = d; p.n = dn;
            done = true; moved++;
            break;
        }
        if (!done) printf("CITY premise without free entrance: %s\n", p.title.c_str());
    }
    if (moved) printf("CITY doors moved=%d\n", moved);
}

// ------------------------------------------------------------------ шаг 5.20: дома из готовых 3D-моделей
// Прямоугольный жилой дом в 4-16 этажей без торговых помещений ставится секциями модели: одна секция на подъезд.
// Подъезды дома сдвигаются вдоль стены к подъездам секций (обычно на 1-3 м), чтобы дверь стояла там же, где у модели.
void City::planBuildingModels() {
    bmodels.clear();
    if (!useBuildingModels) return;       // шаг 5.21: по умолчанию все дома строятся стенами, как раньше
    const size_t nb = buildings.size();
    std::vector<char> hasPrem(nb, 0);
    for (const Premise& p : premises) if (p.building >= 0 && p.building < (int)nb) hasPrem[p.building] = 1;
    std::vector<std::vector<int>> ents(nb);
    for (size_t i = 0; i < objs.size(); i++) {
        const Obj& o = objs[i];
        if (o.type != "entrance" || o.param < 0.5f) continue;
        float c = std::cos(o.ang), s = std::sin(o.ang);
        int bi = -1;
        for (float d : {-1.2f, -2.5f, -0.4f}) {
            float x = o.x + c * d, z = o.z + s * d;
            for (size_t k = 0; k < nb && bi < 0; k++) {
                const Building& b = buildings[k];
                if (x < b.minx || x > b.maxx || z < b.minz || z > b.maxz) continue;
                if (pointInPoly(b.poly, x, z)) bi = (int)k;
            }
            if (bi >= 0) break;
        }
        if (bi >= 0) ents[bi].push_back((int)i);
    }
    static const int LV[] = {4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16};
    for (size_t bi = 0; bi < nb; bi++) {
        Building& b = buildings[bi];
        b.model = 0;
        if (b.kind > 2 || hasPrem[bi] || b.poly.rings.size() != 1 || ents[bi].empty()) continue;
        if (std::find(std::begin(LV), std::end(LV), b.levels) == std::end(LV)) continue;
        const auto& ring = b.poly.rings[0];
        const size_t n = ring.size();
        if (n < 4) continue;
        double a2 = 0;
        for (size_t i = 0; i < n; i++) { V2 p = ring[i], q = ring[(i + 1) % n]; a2 += (double)p.x * q.z - (double)q.x * p.z; }
        const float area = (float)std::fabs(a2 * 0.5);
        // наименьший описанный прямоугольник: одна из его сторон идёт вдоль стороны контура
        float best = 1e30f, bu0 = 0, bu1 = 0, bv0 = 0, bv1 = 0; V2 U{1, 0};
        for (size_t i = 0; i < n; i++) {
            V2 p = ring[i], q = ring[(i + 1) % n];
            float len = std::hypot(q.x - p.x, q.z - p.z);
            if (len < 1.0f) continue;
            V2 u = {(q.x - p.x) / len, (q.z - p.z) / len};
            float u0 = 1e30f, u1 = -1e30f, v0 = 1e30f, v1 = -1e30f;
            for (const V2& r : ring) {
                float pu = r.x * u.x + r.z * u.z, pv = -r.x * u.z + r.z * u.x;
                u0 = std::min(u0, pu); u1 = std::max(u1, pu); v0 = std::min(v0, pv); v1 = std::max(v1, pv);
            }
            float ar = (u1 - u0) * (v1 - v0);
            if (ar < best) { best = ar; U = u; bu0 = u0; bu1 = u1; bv0 = v0; bv1 = v1; }
        }
        if (best > 1e29f || area / best < 0.9f) continue;
        V2 V = {-U.z, U.x};
        if (bu1 - bu0 < bv1 - bv0) {            // U - вдоль длинной стороны
            V2 nu = V, nv = {-U.x, -U.z};
            float u0 = bv0, u1 = bv1, v0 = -bu1, v1 = -bu0;
            U = nu; V = nv; bu0 = u0; bu1 = u1; bv0 = v0; bv1 = v1;
        }
        const float L = bu1 - bu0, D = bv1 - bv0;
        if (D < 9.0f || D > 18.5f || L < 15.0f) continue;
        std::vector<std::pair<float, int>> order;
        int side = -1; bool ok = true;
        for (int e : ents[bi]) {
            const Obj& o = objs[e];
            float t = o.x * U.x + o.z * U.z - bu0, sv = o.x * V.x + o.z * V.z - bv0;
            int sd = std::fabs(sv) < 2.0f ? 0 : std::fabs(sv - D) < 2.0f ? 1 : -1;
            if (sd < 0 || (side >= 0 && sd != side)) { ok = false; break; }
            side = sd;
            order.push_back({t, e});
        }
        if (!ok || side < 0) continue;
        const int N = (int)order.size();
        const float sec = L / N;
        if (sec < 15.0f || sec > 36.0f) continue;
        std::sort(order.begin(), order.end());
        const V2 nrm = side == 0 ? V2{-V.x, -V.z} : V;
        const float ang = std::atan2(nrm.z, nrm.x);
        const float sv = side == 0 ? bv0 : bv1;
        unsigned h = (unsigned)b.seed * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        for (int i = 0; i < N; i++) {
            float t = bu0 + (i + 0.5f) * sec;
            Obj& o = objs[order[i].second];
            o.x = U.x * t + V.x * sv; o.z = U.z * t + V.z * sv; o.ang = ang;
            BModel m;
            m.building = (int)bi; m.levels = b.levels; m.variant = (int)(h % 6u);
            m.x = o.x; m.z = o.z; m.ang = ang; m.sDepth = D / 10.2f; m.sLen = sec / 28.58f;
            bmodels.push_back(m);
        }
        b.model = N;
    }
}

// ------------------------------------------------------------------ парк: памятник и поменьше деревьев (шаг 5.9)
void City::decorate() {
    solids.clear(); hasMonument = false; hasXmas = false;
    // главный парк - самый большой из тех, что целиком в игровой зоне и ближе к середине карты
    int best = -1; float bestScore = 0; V2 bc{0, 0};
    for (size_t i = 0; i < areas.size(); i++) {
        const Area& a = areas[i];
        if (a.type != 1 || a.poly.rings.empty() || a.poly.rings[0].size() < 3) continue;
        const auto& r = a.poly.rings[0];
        float ar = 0, cx = 0, cz = 0;
        for (size_t k = 0, j = r.size() - 1; k < r.size(); j = k++) { ar += r[j].x * r[k].z - r[k].x * r[j].z; cx += r[k].x; cz += r[k].z; }
        ar = std::fabs(ar) * 0.5f; cx /= r.size(); cz /= r.size();
        if (!inPlay(cx, cz, 90.0f)) continue;
        float score = ar / (1.0f + std::hypot(cx, cz) / 400.0f);
        if (score > bestScore) { bestScore = score; best = (int)i; bc = {cx, cz}; }
    }
    auto hsh = [](float x, float z) {
        unsigned h = (unsigned)(int)(x * 37.0f) * 2654435761u ^ (unsigned)(int)(z * 53.0f) * 40503u;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        return (h & 0xffff) / 65535.0f;
    };
    // в парках деревьев чуть меньше: убираем примерно каждое четвёртое
    std::vector<const Area*> parks;
    for (const Area& a : areas) if (a.type == 1) parks.push_back(&a);
    {
        std::vector<Obj> keep;
        keep.reserve(objs.size());
        for (const Obj& o : objs) {
            bool drop = false;
            if ((o.type == "tree" || o.type == "spruce") && hsh(o.x, o.z) < 0.27f)
                for (const Area* a : parks) if (pointInPoly(a->poly, o.x, o.z)) { drop = true; break; }
            if (!drop) keep.push_back(o);
        }
        objs.swap(keep);
    }
    if (best < 0) return;
    // место под памятник: внутри парка, подальше от дорожек и края, поближе к середине
    const Poly& pp = areas[best].poly;
    auto pathDist = [&](float x, float z) {
        float d = 1e9f;
        for (const Road& r : roads)
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                if (std::min(r.pts[i].x, r.pts[i + 1].x) - 30 > x || std::max(r.pts[i].x, r.pts[i + 1].x) + 30 < x ||
                    std::min(r.pts[i].z, r.pts[i + 1].z) - 30 > z || std::max(r.pts[i].z, r.pts[i + 1].z) + 30 < z) continue;
                d = std::min(d, distPointSeg(x, z, r.pts[i], r.pts[i + 1]) - r.w * 0.5f);
            }
        return d;
    };
    auto edgeDist = [&](float x, float z) {
        float d = 1e9f;
        for (const auto& r : pp.rings) for (size_t k = 0, j = r.size() - 1; k < r.size(); j = k++) d = std::min(d, distPointSeg(x, z, r[j], r[k]));
        return d;
    };
    const float R = 10.5f;
    bool found = false; V2 m{0, 0}; float bd = 1e9f;
    for (float dz = -70; dz <= 70; dz += 3.0f)
        for (float dx = -70; dx <= 70; dx += 3.0f) {
            float x = bc.x + dx, z = bc.z + dz, d = std::hypot(dx, dz);
            if (d >= bd || !pointInPoly(pp, x, z) || edgeDist(x, z) < R + 8.0f) continue;
            float pd = pathDist(x, z);
            if (pd < R + 1.5f || pd > R + 14.0f) continue;          // рядом с дорожкой, но не на ней
            bool bld = false;
            for (const Building& b : buildings) if (x > b.minx - R - 4 && x < b.maxx + R + 4 && z > b.minz - R - 4 && z < b.maxz + R + 4) { bld = true; break; }
            if (bld) continue;
            bd = d; m = {x, z}; found = true;
        }
    if (!found) return;
    // лицом к ближайшей дорожке
    V2 np = m; float nd = 1e9f;
    for (const Road& r : roads)
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            float t; float d = distPointSeg(m.x, m.z, r.pts[i], r.pts[i + 1], &t);
            if (d < nd) { nd = d; np = {r.pts[i].x + (r.pts[i + 1].x - r.pts[i].x) * t, r.pts[i].z + (r.pts[i + 1].z - r.pts[i].z) * t}; }
        }
    float ang = std::atan2(np.z - m.z, np.x - m.x);
    // расчищаем площадку
    {
        std::vector<Obj> keep;
        for (const Obj& o : objs) if (std::hypot(o.x - m.x, o.z - m.z) > R + 2.5f) keep.push_back(o);
        objs.swap(keep);
    }
    // круглая мощёная площадка и аллея к дорожке
    Area pl; pl.type = 9;
    pl.poly.rings.emplace_back();
    for (int i = 0; i < 28; i++) { float a = i * 6.2831853f / 28; pl.poly.rings[0].push_back({m.x + std::cos(a) * R, m.z + std::sin(a) * R}); }
    areas.push_back(pl);
    if (nd > R - 0.5f && nd < 40.0f) {
        V2 d = {(np.x - m.x) / nd, (np.z - m.z) / nd}, s = {-d.z, d.x};
        Area al; al.type = 9;
        al.poly.rings.emplace_back();
        V2 a0 = {m.x + d.x * (R - 1.0f), m.z + d.z * (R - 1.0f)}, a1 = {np.x - d.x * 0.3f, np.z - d.z * 0.3f};
        al.poly.rings[0] = {{a0.x - s.x * 2.2f, a0.z - s.z * 2.2f}, {a1.x - s.x * 2.2f, a1.z - s.z * 2.2f}, {a1.x + s.x * 2.2f, a1.z + s.z * 2.2f}, {a0.x + s.x * 2.2f, a0.z + s.z * 2.2f}};
        areas.push_back(al);
    }
    auto put = [&](const char* type, float x, float z, float a, float param = 0) {
        Obj o; o.type = type; o.x = x; o.z = z; o.ang = a; o.param = param; o.gen = 1;
        objs.push_back(o);
    };
    put("monument", m.x, m.z, ang);
    for (int i = 0; i < 6; i++) {               // скамейки по кругу лицом к памятнику (кроме входа)
        float a = ang + (i + 1) * 6.2831853f / 7.0f;
        float x = m.x + std::cos(a) * (R - 1.3f), z = m.z + std::sin(a) * (R - 1.3f);
        put("bench", x, z, std::atan2(m.z - z, m.x - x));
        if (i % 3 == 0) put("bin", x + std::cos(a + 1.5708f) * 1.6f, z + std::sin(a + 1.5708f) * 1.6f, 0);
    }
    for (int i = 0; i < 4; i++) {
        float a = ang + 0.7853982f + i * 1.5707963f;
        put("lamp_park", m.x + std::cos(a) * (R - 0.6f), m.z + std::sin(a) * (R - 0.6f), 0);
    }
    for (int i = 0; i < 4; i++) {               // голубые ели за памятником - как принято у мемориалов
        float a = ang + 3.14159f + (i - 1.5f) * 0.42f;
        put("spruce", m.x + std::cos(a) * (R + 2.2f), m.z + std::sin(a) * (R + 2.2f), 0, 1.25f);
    }
    for (int s2 = -1; s2 <= 1; s2 += 2) {       // вазоны с цветами у входа на площадку
        float a = ang + s2 * 0.36f;
        put("planter", m.x + std::cos(a) * (R - 0.9f), m.z + std::sin(a) * (R - 0.9f), a);
    }
    {   // шаг 5.33: новогодняя ёлка - на площадке у памятника
        float a = ang + 0.60f;                   // справа от входа на площадку, перед первой скамейкой
        xmas = {m.x + std::cos(a) * (R - 3.9f), m.z + std::sin(a) * (R - 3.9f)}; hasXmas = true;
        put("xmas", xmas.x, xmas.z, 0);
    }
    monument = m; hasMonument = true;
    solids.push_back({m, 2.6f});
    solids.push_back({{m.x + std::cos(ang) * 4.4f, m.z + std::sin(ang) * 4.4f}, 1.0f});
}

// ------------------------------------------------------------------ шаг 5.42: спортивные площадки и парки
// Футбольное поле в файле города - это зелёный многоугольник и двое ворот. По воротам находится ось и длина поля, по
// многоугольнику - ширина; дальше поле размечается (боковые и лицевые линии, средняя линия, центральный круг, штрафные
// и вратарские площади), по углам ставятся мачты с прожекторами, за воротами - сетки, у боковой линии - скамейки
// запасных, у больших полей - трибуна. Баскетбольные площадки (прямоугольники с резиновым покрытием) получают разметку
// и два щита с кольцами.
static float roadGapAt(const City& c, float x, float z) {
    float d = 1e9f;
    for (const Road& r : c.roads)
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            if (std::min(r.pts[i].x, r.pts[i + 1].x) - 12 > x || std::max(r.pts[i].x, r.pts[i + 1].x) + 12 < x ||
                std::min(r.pts[i].z, r.pts[i + 1].z) - 12 > z || std::max(r.pts[i].z, r.pts[i + 1].z) + 12 < z) continue;
            d = std::min(d, distPointSeg(x, z, r.pts[i], r.pts[i + 1]) - r.w * 0.5f);
        }
    return d;
}
void City::decorateSport() {
    auto put = [&](const char* type, float x, float z, float a, float param = 0) {
        Obj o; o.type = type; o.x = x; o.z = z; o.ang = a; o.param = param; o.gen = 1;
        objs.push_back(o);
    };
    auto line = [&](std::initializer_list<V2> pts) { Marking m; m.type = 1; m.pts = pts; markings.push_back(std::move(m)); };
    auto freeAt = [&](float x, float z, float gap) { return inPlay(x, z, 4.0f) && !insideBuilding(x, z) && roadGapAt(*this, x, z) > gap; };
    // ---- футбол: пары ворот, стоящих друг к другу лицом
    std::vector<int> goals;
    for (size_t i = 0; i < objs.size(); i++) if (objs[i].type == "goal") goals.push_back((int)i);
    std::vector<char> used(goals.size(), 0);
    for (size_t a = 0; a < goals.size(); a++) {
        if (used[a]) continue;
        const Obj ga = objs[goals[a]];
        const V2 fa = {std::cos(ga.ang), std::sin(ga.ang)};
        int best = -1; float bd = 1e9f;
        for (size_t b = a + 1; b < goals.size(); b++) {
            if (used[b]) continue;
            const Obj& gb = objs[goals[b]];
            float dx = gb.x - ga.x, dz = gb.z - ga.z, d = std::hypot(dx, dz);
            if (d < 12.0f || d > 130.0f) continue;
            if ((dx * fa.x + dz * fa.z) / d < 0.96f) continue;                               // вторые ворота - прямо перед первыми
            if (std::cos(gb.ang) * fa.x + std::sin(gb.ang) * fa.z > -0.9f) continue;         // и смотрят навстречу
            if (d < bd) { bd = d; best = (int)b; }
        }
        if (best < 0) continue;
        used[a] = used[best] = 1;
        const Obj gb = objs[goals[best]];
        const V2 c = {(ga.x + gb.x) * 0.5f, (ga.z + gb.z) * 0.5f}, sd = {-fa.z, fa.x};
        const float hl = bd * 0.5f;
        // ширина: сколько поля помещается в многоугольнике площадки по обе стороны оси
        const Area* ar = nullptr;
        for (const Area& q : areas) if (q.type == 3 && pointInPoly(q.poly, c.x, c.z)) { ar = &q; break; }
        float hw = hl * 0.62f;
        if (ar) {
            float room = 1e9f;
            for (float t : {-0.8f, 0.0f, 0.8f})
                for (int sgn = -1; sgn <= 1; sgn += 2) {
                    float w = 0;
                    while (w < 60.0f && pointInPoly(ar->poly, c.x + fa.x * hl * t + sd.x * sgn * (w + 0.5f), c.z + fa.z * hl * t + sd.z * sgn * (w + 0.5f))) w += 0.5f;
                    room = std::min(room, w);
                }
            hw = room - 0.8f;
        }
        hw = std::clamp(hw, hl * 0.42f, hl * 0.70f);
        auto P = [&](float along, float across) { return V2{c.x + fa.x * along + sd.x * across, c.z + fa.z * along + sd.z * across}; };
        // разметка (размеры настоящего поля, уменьшенные под длину этого)
        const float k = std::clamp(hl / 52.5f, 0.38f, 1.0f);
        line({P(-hl, -hw), P(hl, -hw), P(hl, hw), P(-hl, hw), P(-hl, -hw)});
        line({P(0, -hw), P(0, hw)});
        {
            Marking m; m.type = 1;
            const float r = std::min(9.15f * k, hw * 0.45f);
            for (int i = 0; i <= 28; i++) { float t = i * 6.2831853f / 28; m.pts.push_back(P(std::cos(t) * r, std::sin(t) * r)); }
            markings.push_back(std::move(m));
            line({P(-0.12f, 0), P(0.12f, 0)});
        }
        for (int e = -1; e <= 1; e += 2) {
            const float pd = std::min(16.5f * k, hl * 0.45f), pw = std::min(20.15f * k, hw * 0.85f), gd = 5.5f * k, gw2 = std::min(9.16f * k, pw * 0.6f);
            line({P(e * hl, -pw), P(e * (hl - pd), -pw), P(e * (hl - pd), pw), P(e * hl, pw)});
            if (gw2 > 2.2f) line({P(e * hl, -gw2), P(e * (hl - gd), -gw2), P(e * (hl - gd), gw2), P(e * hl, gw2)});
            line({P(e * (hl - 11.0f * k) - 0.1f, 0), P(e * (hl - 11.0f * k) + 0.1f, 0)});                 // точка пенальти
            // сетка за воротами, чтобы мяч не улетал
            Fence fe; fe.kind = 2; fe.h = 4.0f; fe.tint = 0;
            const float nw = std::min(hw, 9.0f);
            V2 n0 = P(e * (hl + 3.0f), -nw), n1 = P(e * (hl + 3.0f), nw);
            if (freeAt(n0.x, n0.z, 0.6f) && freeAt(n1.x, n1.z, 0.6f) && freeAt((n0.x + n1.x) * 0.5f, (n0.z + n1.z) * 0.5f, 0.6f)) { fe.pts = {n0, n1}; fences.push_back(fe); }
        }
        // прожекторы: у большого поля четыре мачты по углам, у дворового - две посередине
        const bool big = hl > 30.0f;
        const float mastH = big ? 15.0f : 9.0f;
        std::vector<V2> masts;
        if (big) { for (int e = -1; e <= 1; e += 2) for (int q = -1; q <= 1; q += 2) masts.push_back(P(e * hl * 0.62f, q * (hw + 3.2f))); }
        else { masts.push_back(P(0, hw + 2.2f)); masts.push_back(P(0, -(hw + 2.2f))); }
        for (const V2& m : masts) {
            if (!freeAt(m.x, m.z, 0.8f)) continue;
            put("floodlight", m.x, m.z, std::atan2(c.z - m.z, c.x - m.x), mastH);
            sportStat[2]++;
        }
        // скамейки запасных и трибуна
        for (int q = -1; q <= 1; q += 2) {
            V2 b = P(q * std::min(7.0f, hl * 0.4f), -(hw + 2.4f));
            if (freeAt(b.x, b.z, 1.2f)) put("bench", b.x, b.z, std::atan2(sd.z, sd.x));
        }
        if (big) {
            const float len = std::min(26.0f, hl * 0.8f);
            V2 st = P(0, hw + 5.5f);
            bool ok = true;
            for (float t : {-0.5f, 0.0f, 0.5f}) { V2 q = P(t * len, hw + 6.0f); if (!freeAt(q.x, q.z, 2.0f)) ok = false; }
            if (ok) { put("stand", st.x, st.z, std::atan2(-sd.z, -sd.x), len); sportStat[3]++; }
        }
        // на поле и у кромки не должно остаться кустов, урн и деревьев
        {
            std::vector<Obj> keep;
            for (const Obj& o : objs) {
                float dx = o.x - c.x, dz = o.z - c.z, al = dx * fa.x + dz * fa.z, ac = dx * sd.x + dz * sd.z;
                bool inside = std::fabs(al) < hl + 1.0f && std::fabs(ac) < hw + 1.0f;
                if (inside && (o.type == "tree" || o.type == "bush" || o.type == "spruce" || o.type == "bin" || (o.type == "bench" && o.gen == 0) || o.type == "lamp_yard" || o.type == "lamp_park")) continue;
                keep.push_back(o);
            }
            objs.swap(keep);
            goals.clear();
            for (size_t i = 0; i < objs.size(); i++) if (objs[i].type == "goal") goals.push_back((int)i);
            if (goals.size() != used.size()) used.resize(goals.size(), 0);
        }
        sportStat[0]++;
    }
    // ---- баскетбол: четырёхугольные площадки с резиновым покрытием
    for (const Area& q : areas) {
        if (q.type != 3 || q.sport != 2 || q.poly.rings.empty()) continue;
        const auto& r = q.poly.rings[0];
        if (r.size() < 4 || r.size() > 6) continue;
        V2 c{0, 0}; for (const V2& p : r) { c.x += p.x; c.z += p.z; } c.x /= r.size(); c.z /= r.size();
        V2 ax{1, 0}; float bl = 0;
        for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++) { float d = std::hypot(r[i].x - r[j].x, r[i].z - r[j].z); if (d > bl) { bl = d; ax = {(r[i].x - r[j].x) / d, (r[i].z - r[j].z) / d}; } }
        const V2 sd = {-ax.z, ax.x};
        float hl = 0, hw = 0;
        for (const V2& p : r) { hl = std::max(hl, std::fabs((p.x - c.x) * ax.x + (p.z - c.z) * ax.z)); hw = std::max(hw, std::fabs((p.x - c.x) * sd.x + (p.z - c.z) * sd.z)); }
        hl -= 0.7f; hw -= 0.7f;
        if (hl < 6.0f || hl > 22.0f || hw < 3.5f || !inPlay(c.x, c.z, 6.0f)) continue;
        hl = std::min(hl, 14.0f); hw = std::min(hw, 7.5f);
        auto P = [&](float along, float across) { return V2{c.x + ax.x * along + sd.x * across, c.z + ax.z * along + sd.z * across}; };
        line({P(-hl, -hw), P(hl, -hw), P(hl, hw), P(-hl, hw), P(-hl, -hw)});
        line({P(0, -hw), P(0, hw)});
        { Marking m; m.type = 1; for (int i = 0; i <= 20; i++) { float t = i * 6.2831853f / 20; m.pts.push_back(P(std::cos(t) * 1.8f, std::sin(t) * 1.8f)); } markings.push_back(std::move(m)); }
        for (int e = -1; e <= 1; e += 2) {
            const float kd = std::min(5.8f, hl * 0.42f), kw = std::min(2.45f, hw * 0.5f);
            line({P(e * hl, -kw), P(e * (hl - kd), -kw), P(e * (hl - kd), kw), P(e * hl, kw)});
            { Marking m; m.type = 1; const float rr = std::min(6.6f, hw - 0.4f);                               // трёхочковая дуга
              for (int i = 0; i <= 16; i++) { float t = -1.5708f + i * 3.14159f / 16; m.pts.push_back(P(e * (hl - 1.2f - std::cos(t) * rr), std::sin(t) * rr)); }
              bool fits = rr + 1.2f < hl; if (fits) markings.push_back(std::move(m)); }
            V2 h = P(e * (hl + 0.3f), 0);
            put("hoop", h.x, h.z, std::atan2(-e * ax.z, -e * ax.x));
        }
        std::vector<Obj> keep;
        for (const Obj& o : objs) {
            float dx = o.x - c.x, dz = o.z - c.z;
            bool inside = std::fabs(dx * ax.x + dz * ax.z) < hl + 0.5f && std::fabs(dx * sd.x + dz * sd.z) < hw + 0.5f;
            if (inside && (o.type == "tree" || o.type == "bush" || o.type == "spruce" || o.type == "bin")) continue;
            keep.push_back(o);
        }
        objs.swap(keep);
        sportStat[1]++;
    }
    printf("CITY sport: pitches=%d courts=%d floodlights=%d stands=%d\n", sportStat[0], sportStat[1], sportStat[2], sportStat[3]);
}

// Парки: вдоль дорожек, проходящих через парк, через каждые ~24 м ставятся фонари (поочерёдно с разных сторон), между
// ними скамейки с урнами. В двух самых больших парках, где нет памятника, появляется фонтан на мощёной площадке со
// скамейками, клумбами и фонарями, ещё в парке - беседка.
void City::decorateParks() {
    auto put = [&](const char* type, float x, float z, float a, float param = 0) {
        Obj o; o.type = type; o.x = x; o.z = z; o.ang = a; o.param = param; o.gen = 1;
        objs.push_back(o);
    };
    struct Park { const Area* a; float area; V2 c; };
    std::vector<Park> parks;
    for (const Area& a : areas) {
        if (a.type != 1 || a.poly.rings.empty() || a.poly.rings[0].size() < 3) continue;
        const auto& r = a.poly.rings[0];
        float ar = 0, cx = 0, cz = 0;
        for (size_t k = 0, j = r.size() - 1; k < r.size(); j = k++) { ar += r[j].x * r[k].z - r[k].x * r[j].z; cx += r[k].x; cz += r[k].z; }
        parks.push_back({&a, std::fabs(ar) * 0.5f, {cx / r.size(), cz / r.size()}});
    }
    if (parks.empty()) return;
    auto nearObj = [&](float x, float z, float rad, std::initializer_list<const char*> types) {
        for (const Obj& o : objs) {
            if (std::fabs(o.x - x) > rad || std::fabs(o.z - z) > rad) continue;
            if (std::hypot(o.x - x, o.z - z) > rad) continue;
            for (const char* t : types) if (o.type == t) return true;
        }
        return false;
    };
    auto anyObj = [&](float x, float z, float rad) {
        for (const Obj& o : objs) if (std::fabs(o.x - x) < rad && std::fabs(o.z - z) < rad && std::hypot(o.x - x, o.z - z) < rad && o.type != "bush" && o.type != "tree" && o.type != "spruce") return true;
        return false;
    };
    auto edgeDist = [&](const Poly& p, float x, float z) {
        float d = 1e9f;
        for (const auto& r : p.rings) for (size_t k = 0, j = r.size() - 1; k < r.size(); j = k++) d = std::min(d, distPointSeg(x, z, r[j], r[k]));
        return d;
    };
    // ---- фонари и скамейки вдоль дорожек
    for (size_t ri = 0; ri < roads.size(); ri++) {
        const Road& r = roads[ri];
        if (r.cls < 5 || r.cls > 7 || r.pts.size() < 2) continue;
        float run = 6.0f + (ri % 5) * 2.0f; int n = 0;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            V2 a = r.pts[i], b = r.pts[i + 1];
            float len = std::hypot(b.x - a.x, b.z - a.z);
            if (len < 0.1f) continue;
            V2 d = {(b.x - a.x) / len, (b.z - a.z) / len}, s = {-d.z, d.x};
            for (float t = 0; t < len; t += 1.0f) {
                run += 1.0f;
                if (run < 12.0f) continue;
                float x = a.x + d.x * t, z = a.z + d.z * t;
                bool inPark = false;
                for (const Park& p : parks) if (pointInPoly(p.a->poly, x, z)) { inPark = true; break; }
                if (!inPark || !inPlay(x, z, 6.0f)) continue;
                run = 0; n++;
                const float side = (n / 2) % 2 ? 1.0f : -1.0f, off = r.w * 0.5f + 0.9f;
                float px = x + s.x * side * off, pz = z + s.z * side * off;
                if (insideBuilding(px, pz) || roadGapAt(*this, px, pz) < 0.35f) continue;
                if (n % 2 == 0) {                       // фонарь
                    if (nearObj(px, pz, 13.0f, {"lamp_park", "lamp", "lamp_yard"}) || anyObj(px, pz, 1.2f)) continue;
                    put("lamp_park", px, pz, 0);
                    parkStat[0]++;
                } else {                                // скамейка лицом к дорожке, через одну - урна
                    if (nearObj(px, pz, 9.0f, {"bench"}) || anyObj(px, pz, 1.6f)) continue;
                    put("bench", px, pz, std::atan2(-s.z * side, -s.x * side));
                    if (n % 4 == 1 && !anyObj(px + d.x * 1.5f, pz + d.z * 1.5f, 0.8f)) put("bin", px + d.x * 1.5f, pz + d.z * 1.5f, 0);
                    parkStat[1]++;
                }
            }
        }
    }
    // ---- фонтан и беседка
    std::sort(parks.begin(), parks.end(), [](const Park& a, const Park& b) { return a.area > b.area; });
    auto clearSpot = [&](const Park& p, float R, V2 avoid, float avoidR, V2& out) {
        const auto& r = p.a->poly.rings[0];
        float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
        for (const V2& q : r) { x0 = std::min(x0, q.x); z0 = std::min(z0, q.z); x1 = std::max(x1, q.x); z1 = std::max(z1, q.z); }
        float best = -1e9f; bool found = false;
        for (float z = z0 + R; z <= z1 - R; z += 3.0f)
            for (float x = x0 + R; x <= x1 - R; x += 3.0f) {
                if (!pointInPoly(p.a->poly, x, z) || !inPlay(x, z, 30.0f)) continue;
                float ed = edgeDist(p.a->poly, x, z);
                if (ed < R + 2.0f) continue;
                float rd = roadGapAt(*this, x, z);
                if (rd < R + 1.5f || rd > 40.0f) continue;
                if (std::hypot(x - avoid.x, z - avoid.z) < avoidR) continue;
                if (hasMonument && std::hypot(x - monument.x, z - monument.z) < 30.0f) continue;
                bool bad = false;
                for (const Area& q : areas) if ((q.type == 3 || q.type == 4 || q.type == 6 || q.type == 9) && pointInPoly(q.poly, x, z)) { bad = true; break; }
                for (float t = 0; t < 6.2f && !bad; t += 0.785f) {
                    float qx = x + std::cos(t) * R, qz = z + std::sin(t) * R;
                    if (insideBuilding(qx, qz)) bad = true;
                    for (const Area& q : areas) if ((q.type == 3 || q.type == 4 || q.type == 6) && pointInPoly(q.poly, qx, qz)) { bad = true; break; }
                }
                if (bad || anyObj(x, z, R + 1.0f)) continue;
                float score = std::min(ed, 25.0f) - rd * 0.6f;         // подальше от края, поближе к дорожке
                if (score > best) { best = score; out = {x, z}; found = true; }
            }
        return found;
    };
    int fountains = 0, gazebos = 0;
    for (const Park& p : parks) {
        if (p.area < 1500.0f) continue;
        V2 f{1e6f, 1e6f};
        if (fountains < 2) {
            V2 m;
            const float R = 5.8f;
            if (clearSpot(p, R, {1e6f, 1e6f}, 0, m)) {
                std::vector<Obj> keep;
                for (const Obj& o : objs) if (std::hypot(o.x - m.x, o.z - m.z) > R + 1.5f) keep.push_back(o);
                objs.swap(keep);
                Area pl; pl.type = 9; pl.poly.rings.emplace_back();
                for (int i = 0; i < 28; i++) { float a = i * 6.2831853f / 28; pl.poly.rings[0].push_back({m.x + std::cos(a) * R, m.z + std::sin(a) * R}); }
                areas.push_back(pl);
                put("fountain", m.x, m.z, 0);
                for (int i = 0; i < 8; i++) {
                    float a = i * 0.7853982f + 0.3927f, x = m.x + std::cos(a) * (R - 0.9f), z = m.z + std::sin(a) * (R - 0.9f);
                    if (i % 2 == 0) put("bench", x, z, std::atan2(m.z - z, m.x - x));
                    else put("flowerbed", m.x + std::cos(a) * (R + 0.9f), m.z + std::sin(a) * (R + 0.9f), a, (float)(i * 7 + fountains * 3 + 1));
                }
                for (int i = 0; i < 4; i++) { float a = i * 1.5707963f; put("lamp_park", m.x + std::cos(a) * (R - 0.5f), m.z + std::sin(a) * (R - 0.5f), 0); }
                // аллея к ближайшей дорожке
                V2 np = m; float nd = 1e9f;
                for (const Road& r : roads) for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                    float t; float d = distPointSeg(m.x, m.z, r.pts[i], r.pts[i + 1], &t);
                    if (d < nd) { nd = d; np = {r.pts[i].x + (r.pts[i + 1].x - r.pts[i].x) * t, r.pts[i].z + (r.pts[i + 1].z - r.pts[i].z) * t}; }
                }
                if (nd > R && nd < 45.0f) {
                    V2 d = {(np.x - m.x) / nd, (np.z - m.z) / nd}, s = {-d.z, d.x};
                    V2 a0 = {m.x + d.x * (R - 0.6f), m.z + d.z * (R - 0.6f)}, a1 = {np.x - d.x * 0.3f, np.z - d.z * 0.3f};
                    Area al; al.type = 9; al.poly.rings.emplace_back();
                    al.poly.rings[0] = {{a0.x - s.x * 1.6f, a0.z - s.z * 1.6f}, {a1.x - s.x * 1.6f, a1.z - s.z * 1.6f}, {a1.x + s.x * 1.6f, a1.z + s.z * 1.6f}, {a0.x + s.x * 1.6f, a0.z + s.z * 1.6f}};
                    areas.push_back(al);
                    std::vector<Obj> keep2;
                    for (const Obj& o : objs) {
                        float t; float dd = distPointSeg(o.x, o.z, a0, a1, &t);
                        if (dd < 2.2f && o.gen == 0) continue;
                        keep2.push_back(o);
                    }
                    objs.swap(keep2);
                }
                f = m; fountains++; parkStat[2]++;
                printf("CITY park fountain at %.1f %.1f\n", m.x, m.z);
            }
        }
        if (gazebos < 3) {
            V2 g;
            if (clearSpot(p, 3.6f, f, 22.0f, g)) {
                std::vector<Obj> keep;
                for (const Obj& o : objs) if (std::hypot(o.x - g.x, o.z - g.z) > 4.6f) keep.push_back(o);
                objs.swap(keep);
                V2 np = g; float nd = 1e9f;
                for (const Road& r : roads) for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                    float t; float d = distPointSeg(g.x, g.z, r.pts[i], r.pts[i + 1], &t);
                    if (d < nd) { nd = d; np = {r.pts[i].x + (r.pts[i + 1].x - r.pts[i].x) * t, r.pts[i].z + (r.pts[i + 1].z - r.pts[i].z) * t}; }
                }
                put("gazebo", g.x, g.z, std::atan2(np.z - g.z, np.x - g.x));
                gazebos++; parkStat[3]++;
                printf("CITY park gazebo at %.1f %.1f\n", g.x, g.z);
            }
        }
    }
    printf("CITY parks: lamps=%d benches=%d fountains=%d gazebos=%d\n", parkStat[0], parkStat[1], parkStat[2], parkStat[3]);
}

// шаг 5.10: дворы не должны быть одинаковыми. У подъездов и в глубине дворов расставляем то, что есть
// в любом российском дворе: клумбы из крашеных шин, сушилки для белья, стол с лавками, турник для ковров,
// палисадник с низким заборчиком. Всё считается при загрузке из номера подъезда - файл города не меняется.
void City::decorateYards() {
    auto roadDist = [&](float x, float z) {
        float d = 1e9f;
        for (const Road& r : roads)
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                if (std::min(r.pts[i].x, r.pts[i + 1].x) - 14 > x || std::max(r.pts[i].x, r.pts[i + 1].x) + 14 < x ||
                    std::min(r.pts[i].z, r.pts[i + 1].z) - 14 > z || std::max(r.pts[i].z, r.pts[i + 1].z) + 14 < z) continue;
                d = std::min(d, distPointSeg(x, z, r.pts[i], r.pts[i + 1]) - r.w * 0.5f);
            }
        return d;
    };
    const size_t n0 = objs.size();
    auto freeSpot = [&](float x, float z, float rad, float roadGap) {
        if (!inPlay(x, z, 12.0f) || blocked(x, z, rad + 0.5f)) return false;
        if (roadDist(x, z) < rad + roadGap) return false;
        for (const ParkRow& p : parkRows) {
            float dx = x - p.o.x, dz = z - p.o.z;
            float u = dx * p.along.x + dz * p.along.z, v = dx * p.deep.x + dz * p.deep.z;
            if (u > -rad - 1 && u < p.n * p.bw + rad + 1 && v > -rad - 1 && v < p.bd + rad + 1) return false;
        }
        for (const Solid& sd : solids) if (std::hypot(x - sd.p.x, z - sd.p.z) < sd.r + rad + 0.5f) return false;
        for (size_t i = 0; i < objs.size(); i++) {
            const Obj& o = objs[i];
            float need = i >= n0 ? rad + 2.5f : (o.type == "tree" || o.type == "spruce") ? rad + 0.6f : o.type == "bush" ? rad * 0.6f : rad + 1.2f;
            if (std::fabs(o.x - x) < need && std::fabs(o.z - z) < need && std::hypot(o.x - x, o.z - z) < need) return false;
        }
        return true;
    };
    auto put = [&](const char* type, float x, float z, float a, float param) {
        Obj o; o.type = type; o.x = x; o.z = z; o.ang = a; o.param = param; o.gen = 1;
        objs.push_back(o);
    };
    int made[7] = {0, 0, 0, 0, 0, 0, 0};
    for (size_t i = 0; i < n0; i++) {
        const Obj e = objs[i];
        if (e.type != "entrance" || e.param < 0.5f || !inPlay(e.x, e.z, 10.0f)) continue;
        unsigned h = (unsigned)(i * 2654435761u) ^ (unsigned)((int)(e.x * 7.0f) * 73856093) ^ (unsigned)((int)(e.z * 7.0f) * 19349663);
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        const float fx = std::cos(e.ang), fz = std::sin(e.ang), rx = -fz, rz = fx;
        auto at = [&](float lf, float lr, float& x, float& z) { x = e.x + fx * lf + rx * lr; z = e.z + fz * lf + rz * lr; };
        float x, z;
        // 1) у самого подъезда: клумба из шин или палисадник - с одной стороны от двери
        int nearKind = h % 5;                       // 0, 1 - шины; 2 - палисадник; 3, 4 - ничего
        float side = (h >> 4) & 1 ? 1.0f : -1.0f;
        if (nearKind <= 1) { at(1.3f, side * 3.1f, x, z); if (freeSpot(x, z, 0.8f, 0.3f)) { put("tyre_bed", x, z, e.ang, (float)((h >> 8) % 1000)); made[0]++; } }
        else if (nearKind == 2) { at(1.5f, side * 4.0f, x, z); if (freeSpot(x, z, 1.5f, 0.3f)) { put("palisade", x, z, e.ang, (float)((h >> 8) % 1000)); made[1]++; } }
        // шаг 5.14: палисадники вдоль фасада по обе стороны подъезда - газон за низким сварным заборчиком, внутри
        // клумба и кусты. Длина - пока вдоль стены свободно (нет проезда, стоянки, соседнего подъезда, лавки).
        {
            std::vector<const Obj*> nearObjs;
            for (size_t j = 0; j < objs.size(); j++) {
                const Obj& o = objs[j];
                if (j == i || o.type == "none" || o.type == "tree" || o.type == "spruce" || o.type == "bush" || o.type == "tyre_bed") continue;
                if (std::fabs(o.x - e.x) < 16 && std::fabs(o.z - e.z) < 16) nearObjs.push_back(&o);
            }
            for (int sd = -1; sd <= 1; sd += 2) {
                unsigned hs = h ^ (sd > 0 ? 0x9e3779b9u : 0x7f4a7c15u); hs ^= hs >> 15; hs *= 2246822519u; hs ^= hs >> 13;
                if (hs % 10 >= 8) continue;
                if (nearKind == 2 && side == (float)sd) continue;                    // здесь уже штакетник
                const float S0 = 3.6f, F0 = 0.7f, F1 = 3.3f;
                auto clearAt = [&](float lf, float lr) {
                    float px, pz; at(lf, lr, px, pz);
                    if (!inPlay(px, pz, 12.0f) || blocked(px, pz, 0.35f) || roadDist(px, pz) < 0.5f) return false;
                    for (const ParkRow& p : parkRows) {
                        float dx = px - p.o.x, dz = pz - p.o.z, u = dx * p.along.x + dz * p.along.z, v = dx * p.deep.x + dz * p.deep.z;
                        if (u > -0.6f && u < p.n * p.bw + 0.6f && v > -0.6f && v < p.bd + 0.6f) return false;
                    }
                    for (const Premise& pm : premises) if (std::hypot(pm.door.x - px, pm.door.z - pz) < 5.0f) return false;
                    for (const Obj* o : nearObjs) if (std::fabs(o->x - px) < 1.15f && std::fabs(o->z - pz) < 1.15f) return false;
                    return true;
                };
                float L = 0;
                for (int k = 0; k <= 5; k++) {
                    float lr = sd * (S0 + k * 2.0f);
                    float wx, wz; at(-0.7f, lr, wx, wz);
                    if (!insideBuilding(wx, wz)) break;                              // стена кончилась
                    if (!clearAt(F1, lr) || !clearAt((F0 + F1) * 0.5f, lr) || !clearAt(F0 + 0.1f, lr)) break;
                    L = k * 2.0f;
                }
                if (L < 3.9f) continue;
                Fence fe; fe.kind = 3; fe.h = 0.72f;
                auto pt = [&](float lf, float lr) { float px, pz; at(lf, lr, px, pz); return V2{px, pz}; };
                fe.pts = {pt(F0, sd * S0), pt(F1, sd * S0), pt(F1, sd * (S0 + L)), pt(F0, sd * (S0 + L))};
                fences.push_back(fe);
                at(1.9f, sd * (S0 + 1.5f), x, z); put("flowerbed", x, z, e.ang, (float)(hs % 1000));
                if (L >= 5.9f && (hs >> 11) % 3) { at(1.7f, sd * (S0 + L - 1.3f), x, z); put("bush", x, z, e.ang, 0.8f + (hs >> 14) % 5 * 0.08f); }
                if (L >= 7.9f && (hs >> 17) % 2) { at(2.1f, sd * (S0 + L * 0.55f), x, z); put((hs >> 19) % 3 ? "bush" : "flowerbed", x, z, e.ang, (hs >> 19) % 3 ? 0.7f : (float)((hs >> 8) % 1000)); }
                made[1]++;
            }
        }
        // 2) в глубине двора: одно из трёх, если нашлось место
        // шаг 5.15: 4 - гараж-«ракушка», 5 - детский уголок (ракета, грибок или балансир и ряд вкопанных шин), 6 - пусто
        int farKind = (h >> 20) % 7;                // 0, 1 сушилка; 2 стол; 3 турник
        if (farKind > 5) continue;
        for (int t = 0; t < 6; t++) {
            float lf = 9.0f + t * 2.5f, lr = (((h >> (9 + t)) & 7) - 3.5f) * 2.0f;
            at(lf, lr, x, z);
            float rad = farKind <= 1 ? 3.2f : farKind == 2 ? 1.6f : farKind == 4 ? 3.1f : farKind == 5 ? 3.6f : 1.5f;
            if (!freeSpot(x, z, rad, farKind == 4 ? 0.6f : 1.2f)) continue;
            float a = e.ang + ((h >> 26) & 1 ? 1.5708f : 0.0f);
            if (farKind == 4) {
                put("shell_garage", x, z, a, (float)((h >> 8) % 1000));
                for (float d : {-1.15f, 1.15f}) solids.push_back({{x + std::cos(a) * d, z + std::sin(a) * d}, 1.3f});
                made[5]++; break;
            }
            if (farKind == 5) {
                int kd = (h >> 12) % 3;
                put(kd == 0 ? "rocket" : kd == 1 ? "mushroom" : "seesaw", x, z, a, (float)((h >> 8) % 1000));
                solids.push_back({{x, z}, kd == 0 ? 0.95f : 0.2f});
                put("tyre_row", x + std::cos(a) * 2.5f, z + std::sin(a) * 2.5f, a, (float)((h >> 5) % 1000));
                made[6]++; break;
            }
            if (farKind <= 1) { put("clothesline", x, z, a, (float)((h >> 8) % 1000)); made[2]++; }
            else if (farKind == 2) { put("yard_table", x, z, a, (float)((h >> 8) % 1000)); solids.push_back({{x, z}, 1.0f}); made[3]++; }
            else { put("carpet_bar", x, z, a, 0); made[4]++; }
            break;
        }
    }
    if (getenv("SHOPSIM_YARDDIAG")) for (size_t i = n0; i < objs.size(); i += 9) printf("YARD %s %.1f %.1f ang=%.2f\n", objs[i].type.c_str(), objs[i].x, objs[i].z, objs[i].ang);
    printf("YARDS tyre_beds=%d palisades=%d clotheslines=%d tables=%d carpet_bars=%d garages=%d kids=%d\n", made[0], made[1], made[2], made[3], made[4], made[5], made[6]);
}

// шаг 5.12: станции экстренных служб. Полиция и скорая ставятся рядом с настоящими адресами с карты
// (вневедомственная охрана на востоке района, медсанчасть в центре), пожарной части на карте района нет - для неё
// берётся свободный участок подальше от двух других. Участок 23 x 20 м ищется вплотную к проезжей улице.
void City::decorateServices() {
    stations.clear(); svcSpots.clear();
    const float W = SVC_W, APRON = SVC_APRON, DEPTH = SVC_DEPTH;  // ширина участка, глубина площадки, глубина до задней стены
    struct Box { float x0, z0, x1, z1; };
    std::vector<Box> rb(roads.size());
    for (size_t i = 0; i < roads.size(); i++) {
        Box b{1e9f, 1e9f, -1e9f, -1e9f};
        for (V2 p : roads[i].pts) { b.x0 = std::min(b.x0, p.x); b.z0 = std::min(b.z0, p.z); b.x1 = std::max(b.x1, p.x); b.z1 = std::max(b.z1, p.z); }
        rb[i] = b;
    }
    static const char* REMOVABLE[] = {"tree", "spruce", "bush", "bench", "bin", "lamp", "lamp_yard", "lamp_park", "planter", "trashbag", "utility_box",
                                      "tyre_bed", "palisade", "clothesline", "yard_table", "carpet_bar", "car_cover", "bollard", "none",
                                      "shell_garage", "tyre_row", "rocket", "seesaw", "mushroom"};
    auto removable = [&](const std::string& t) { for (const char* r : REMOVABLE) if (t == r) return true; return false; };
    struct Cand { V2 o, n, t, gate; int road; float score; };
    auto lotOk = [&](const Cand& c) {
        auto P = [&](float d, float a) { return V2{c.o.x + c.n.x * d + c.t.x * a, c.o.z + c.n.z * d + c.t.z * a}; };
        const float hw = roads[c.road].w * 0.5f;
        // улица перед участком прямая: края въезда лежат на той же дороге
        for (int s2 = -1; s2 <= 1; s2 += 2) {
            V2 q = P(-hw, s2 * (W * 0.5f + 3.0f));
            float d = 1e9f;
            const Road& r = roads[c.road];
            for (size_t k = 0; k + 1 < r.pts.size(); k++) d = std::min(d, distPointSeg(q.x, q.z, r.pts[k], r.pts[k + 1]));
            if (d > 0.8f) return false;
        }
        V2 mid = P(DEPTH * 0.5f, 0);
        std::vector<int> near;
        for (size_t j = 0; j < roads.size(); j++) {
            if ((int)j == c.road) continue;
            if (mid.x < rb[j].x0 - 30 || mid.x > rb[j].x1 + 30 || mid.z < rb[j].z0 - 30 || mid.z > rb[j].z1 + 30) continue;
            near.push_back((int)j);
        }
        for (float d = -hw; d <= DEPTH + 1.6f; d += 1.5f)
            for (float a = -W * 0.5f - 1.5f; a <= W * 0.5f + 1.6f; a += 1.5f) {
                V2 p = P(d, a);
                if (!inPlay(p.x, p.z, 25.0f)) return false;
                if (d > 0 && blocked(p.x, p.z, 2.5f)) return false;
                for (int j : near) {
                    const Road& r = roads[j];
                    bool drive = r.cls <= 4 || r.cls == 10;
                    if (!drive && d < 4.6f) continue;                       // тротуар вдоль улицы пересекает только въезд
                    float m = r.w * 0.5f + (drive ? 1.2f : 0.3f);
                    for (size_t k = 0; k + 1 < r.pts.size(); k++) if (distPointSeg(p.x, p.z, r.pts[k], r.pts[k + 1]) < m) return false;
                }
                if (d < 0.5f) continue;
                for (const Area& ar : areas) if ((ar.type == 1 || ar.type == 3 || ar.type == 4 || ar.type == 6 || ar.type == 7) && pointInPoly(ar.poly, p.x, p.z)) return false;
                for (const ParkRow& pr : parkRows) {
                    float dx = p.x - pr.o.x, dz = p.z - pr.o.z;
                    float u = dx * pr.along.x + dz * pr.along.z, v = dx * pr.deep.x + dz * pr.deep.z;
                    if (u > -1.5f && u < pr.n * pr.bw + 1.5f && v > -1.5f && v < pr.bd + 1.5f) return false;
                }
                for (const Solid& sd : solids) if (std::hypot(p.x - sd.p.x, p.z - sd.p.z) < sd.r + 2.0f) return false;
            }
        auto local = [&](float x, float z, float& d, float& a) { float dx = x - c.o.x, dz = z - c.o.z; d = dx * c.n.x + dz * c.n.z; a = dx * c.t.x + dz * c.t.z; };
        for (const Obj& ob : objs) {
            float d, a; local(ob.x, ob.z, d, a);
            if (std::fabs(a) > W * 0.5f + 2.0f || d > DEPTH + 1.5f || d < -2.0f * hw - 4.0f) continue;
            if (d < -0.5f) { if (ob.type == "busstop" || ob.type == "zebra" || ob.type == "tlight" || ob.type == "sign_cross") return false; continue; }
            if (!removable(ob.type)) return false;
        }
        for (const Fence& fe : fences)
            for (size_t k = 0; k + 1 < fe.pts.size(); k++) {
                V2 p0 = fe.pts[k], p1 = fe.pts[k + 1];
                int ns = std::max(1, (int)(std::hypot(p1.x - p0.x, p1.z - p0.z) / 1.0f));
                if (std::min(p0.x, p1.x) > mid.x + 30 || std::max(p0.x, p1.x) < mid.x - 30 || std::min(p0.z, p1.z) > mid.z + 30 || std::max(p0.z, p1.z) < mid.z - 30) continue;
                for (int i = 0; i <= ns; i++) {
                    float d, a; local(p0.x + (p1.x - p0.x) * i / ns, p0.z + (p1.z - p0.z) * i / ns, d, a);
                    if (d > 0.3f && d < DEPTH + 1.0f && std::fabs(a) < W * 0.5f + 1.0f) return false;
                }
            }
        for (const Premise& pm : premises) { float d, a; local(pm.door.x, pm.door.z, d, a); if (d > -2 && d < DEPTH + 6 && std::fabs(a) < W * 0.5f + 5) return false; }
        return true;
    };
    struct Want { int service; V2 anchor; const char* name; const char* sign; const char* poi; };
    Want wants[3] = {
        {0, {548.9f, -583.4f}, "Отдел полиции", "ПОЛИЦИЯ", "amenity:police"},
        {1, {-112.0f, 19.7f}, "Подстанция скорой помощи", "СКОРАЯ ПОМОЩЬ", "amenity:clinic"},
        {2, {0, 0}, "Пожарная часть", "ПОЖАРНАЯ ЧАСТЬ", "amenity:fire_station"},
    };
    for (int wi = 0; wi < 3; wi++) {
        Want& w = wants[wi];
        if (w.service == 2) {           // пожарная часть: угол игровой зоны, самый дальний от полиции и скорой
            float best = -1;
            for (int cx = 0; cx < 5; cx++) for (int cz = 0; cz < 5; cz++) {
                V2 q = {px0 + (px1 - px0) * (0.15f + 0.175f * cx), pz0 + (pz1 - pz0) * (0.15f + 0.175f * cz)};
                float d = 1e9f;
                for (const Station& st : stations) d = std::min(d, std::hypot(q.x - st.o.x, q.z - st.o.z));
                d -= std::hypot(q.x, q.z) * 0.35f;                         // и не на самой окраине
                if (d > best) { best = d; w.anchor = q; }
            }
        }
        const Cand* got = nullptr;
        std::vector<Cand> cands;
        for (int pass = 0; pass < 2 && !got; pass++) {      // сначала рядом с ориентиром, потом - где найдётся свободный участок
        const float RAD = pass == 0 ? 420.0f : 3000.0f;
        cands.clear();
        for (size_t ri = 0; ri < roads.size(); ri++) {
            const Road& r = roads[ri];
            if (r.cls < 1 || r.cls > 3 || r.dirt) continue;
            if (w.anchor.x < rb[ri].x0 - RAD || w.anchor.x > rb[ri].x1 + RAD || w.anchor.z < rb[ri].z0 - RAD || w.anchor.z > rb[ri].z1 + RAD) continue;
            for (size_t k = 0; k + 1 < r.pts.size(); k++) {
                V2 a = r.pts[k], b = r.pts[k + 1];
                float len = std::hypot(b.x - a.x, b.z - a.z);
                if (len < W + 8.0f) continue;
                V2 tt = {(b.x - a.x) / len, (b.z - a.z) / len};
                for (float s = W * 0.5f + 4.0f; s <= len - W * 0.5f - 4.0f; s += 4.0f)
                    for (int side = -1; side <= 1; side += 2) {
                        Cand c;
                        c.n = {-tt.z * side, tt.x * side};
                        c.t = {-c.n.z, c.n.x};
                        c.gate = {a.x + tt.x * s, a.z + tt.z * s};
                        c.o = {c.gate.x + c.n.x * r.w * 0.5f, c.gate.z + c.n.z * r.w * 0.5f};
                        c.road = (int)ri;
                        c.score = std::hypot(c.o.x + c.n.x * 10 - w.anchor.x, c.o.z + c.n.z * 10 - w.anchor.z);
                        bool close = false;
                        for (const Station& st : stations) if (std::hypot(c.o.x - st.o.x, c.o.z - st.o.z) < 150.0f) close = true;
                        if (!close && c.score < RAD && (pass == 0 || c.score >= 420.0f)) cands.push_back(c);
                    }
            }
        }
        std::sort(cands.begin(), cands.end(), [](const Cand& p, const Cand& q) { return p.score < q.score; });
        for (const Cand& c : cands) if (lotOk(c)) { got = &c; break; }
        }
        if (!got) { printf("SERVICES %s: участок не найден (кандидатов %d)\n", w.name, (int)cands.size()); continue; }
        const Cand c = *got;
        auto P = [&](float d, float a) { return V2{c.o.x + c.n.x * d + c.t.x * a, c.o.z + c.n.z * d + c.t.z * a}; };
        for (Obj& ob : objs) {                                              // расчищаем участок (тип меняем, а не удаляем: номера объектов задают их внешний вид)
            float dx = ob.x - c.o.x, dz = ob.z - c.o.z, d = dx * c.n.x + dz * c.n.z, a = dx * c.t.x + dz * c.t.z;
            if (d > -0.5f && d < DEPTH + 1.5f && std::fabs(a) < W * 0.5f + 2.0f) ob.type = "none";
        }
        Building b;
        b.kind = 10; b.levels = 2; b.h = 0; b.seed = 9100 + w.service * 37;      // 10 = здание строит propStation (шаг 5.14)
        std::vector<V2> ring = {P(APRON, -W * 0.5f + 0.5f), P(APRON, W * 0.5f - 0.5f), P(DEPTH, W * 0.5f - 0.5f), P(DEPTH, -W * 0.5f + 0.5f)};
        float ar2 = 0;
        for (size_t k = 0, j = ring.size() - 1; k < ring.size(); j = k++) ar2 += ring[j].x * ring[k].z - ring[k].x * ring[j].z;
        const float ref = buildings.empty() || buildings[0].poly.rings.empty() ? 1.0f : [&] {
            const auto& r0 = buildings[0].poly.rings[0]; float s0 = 0;
            for (size_t k = 0, j = r0.size() - 1; k < r0.size(); j = k++) s0 += r0[j].x * r0[k].z - r0[k].x * r0[j].z;
            return s0; }();
        if ((ar2 > 0) != (ref > 0)) std::reverse(ring.begin(), ring.end());   // тот же обход контура, что у домов с карты
        b.minx = b.minz = 1e9f; b.maxx = b.maxz = -1e9f;
        for (V2 p : ring) { b.minx = std::min(b.minx, p.x); b.maxx = std::max(b.maxx, p.x); b.minz = std::min(b.minz, p.z); b.maxz = std::max(b.maxz, p.z); }
        b.poly.rings.push_back(ring);
        buildings.push_back(std::move(b));
        Station st;
        st.service = w.service; st.o = c.o; st.n = c.n; st.t = c.t; st.gate = c.gate; st.name = w.name;
        stations.push_back(st);
        Obj o; o.type = "svc_station"; o.x = c.o.x; o.z = c.o.z; o.ang = std::atan2(c.n.z, c.n.x); o.param = (float)w.service; o.gen = 1;
        objs.push_back(o);
        // шаг 5.14: вывеска теперь часть самого здания (stations.inc). Участок обносится забором, слева газон с елями,
        // лавкой и фонарём; у полиции - будка КПП (препятствие).
        {
            V2 rr{-c.n.z, c.n.x};
            auto L = [&](float d, float a) { return V2{c.o.x + c.n.x * d + rr.x * a, c.o.z + c.n.z * d + rr.z * a}; };
            const float hw = W * 0.5f + 0.25f;
            Fence fe;
            fe.kind = w.service == 0 ? 4 : w.service == 1 ? 0 : 1;
            fe.h = w.service == 0 ? 2.0f : w.service == 1 ? 1.35f : 1.9f;
            fe.pts = {L(0.9f, -hw), L(DEPTH + 1.3f, -hw), L(DEPTH + 1.3f, hw), L(w.service == 0 ? 4.1f : 0.9f, hw)};
            fences.push_back(fe);
            auto put = [&](const char* type, float d, float a, float ang, float param) {
                V2 p = L(d, a); Obj ob; ob.type = type; ob.x = p.x; ob.z = p.z; ob.ang = ang; ob.param = param; ob.gen = w.service == 0 ? 2 : 1; objs.push_back(ob);
            };
            const float face = std::atan2(-c.n.z, -c.n.x);
            if (w.service != 2) {
                put("spruce", 2.6f, -11.5f, 0, 0.8f); put("spruce", 5.4f, -11.7f, 0, 0.95f); put("spruce", 8.0f, -11.4f, 0, 0.7f);
            }
            if (w.service == 1) { put("bench", 10.6f, -11.3f, face, 0); put("bin", 10.7f, -9.9f, 0, 0); }
            if (w.service == 0) { V2 k = L(2.8f, 11.5f); solids.push_back({k, 1.55f}); }
        }
        V2 pp = P(APRON + 4.0f, 0);
        Poi poi; poi.kind = w.poi; poi.x = pp.x; poi.z = pp.z; poi.name = w.name;
        pois.push_back(poi);
        for (int k = 0; k < 2; k++) {                                       // две машины на площадке, третье место - для вернувшейся с вызова
            V2 q = P(6.9f, (k == 0 ? -6.0f : 6.0f));
            svcSpots.push_back({q.x, q.z, std::atan2(-c.n.x, -c.n.z), w.service, (int)stations.size() - 1});
        }
        const Road* rd = &roads[c.road];
        printf("SERVICES %s: %.1f %.1f, въезд с дороги «%s» (%.0f м от ориентира)\n", w.name, c.o.x + c.n.x * 8, c.o.z + c.n.z * 8, rd->name.c_str(), c.score);
    }
    buildGrid();
}

void City::buildGrid() {
    gw = std::max(1, (int)std::ceil((maxx - minx) / gridCell));
    gh = std::max(1, (int)std::ceil((maxz - minz) / gridCell));
    grid.assign((size_t)gw * gh, {});
    for (size_t i = 0; i < buildings.size(); i++) {
        const Building& b = buildings[i];
        int x0 = std::clamp((int)std::floor((b.minx - minx) / gridCell), 0, gw - 1);
        int x1 = std::clamp((int)std::floor((b.maxx - minx) / gridCell), 0, gw - 1);
        int z0 = std::clamp((int)std::floor((b.minz - minz) / gridCell), 0, gh - 1);
        int z1 = std::clamp((int)std::floor((b.maxz - minz) / gridCell), 0, gh - 1);
        for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++) grid[(size_t)z * gw + x].push_back((int)i);
    }
}

// ------------------------------------------------------------------ парковки (шаг 5.8)
// Машины больше не стоят где попало вдоль проездов. Места двух видов:
//  1) стоянки с карты (amenity=parking): ряды мест 2.5 x 5 м с проездами между рядами;
//  2) «карманы» у дворовых проездов: 4-7 мест перпендикулярно проезду там, где есть свободная земля.
// Список рядов нужен и генератору мира (асфальт и разметка), и уличному движению (сами машины).
void City::buildParking() {
    parkRows.clear();
    struct Box { float x0, z0, x1, z1; };
    std::vector<Box> rb(roads.size());
    for (size_t i = 0; i < roads.size(); i++) {
        Box b{1e9f, 1e9f, -1e9f, -1e9f};
        for (V2 p : roads[i].pts) { b.x0 = std::min(b.x0, p.x); b.z0 = std::min(b.z0, p.z); b.x1 = std::max(b.x1, p.x); b.z1 = std::max(b.z1, p.z); }
        rb[i] = b;
    }
    auto roadNear = [&](float x, float z, float margin, int skip) {
        for (size_t i = 0; i < roads.size(); i++) {
            if ((int)i == skip) continue;
            const Road& r = roads[i];
            float m = r.w * 0.5f + margin;
            if (x < rb[i].x0 - m || x > rb[i].x1 + m || z < rb[i].z0 - m || z > rb[i].z1 + m) continue;
            for (size_t k = 0; k + 1 < r.pts.size(); k++)
                if (distPointSeg(x, z, r.pts[k], r.pts[k + 1]) < m) return true;
        }
        return false;
    };
    std::map<long long, std::vector<std::pair<V2, float>>> og;
    auto cell = [](float x, float z) { return (long long)((int)std::floor(x / 8.0f) + 4096) * 8192 + ((int)std::floor(z / 8.0f) + 4096); };
    for (const Obj& o : objs) {
        if (o.type == "zebra") continue;
        float r = o.type == "car_cover" ? 3.2f : (o.type == "shopdoor" || o.type == "entrance" || o.type == "busstop") ? 4.0f : (o.type == "tree" || o.type == "spruce") ? 1.5f : 1.0f;
        og[cell(o.x, o.z)].push_back({{o.x, o.z}, r});
    }
    auto objNear = [&](float x, float z) {
        for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) {
            auto it = og.find(cell(x + dx * 8.0f, z + dz * 8.0f));
            if (it == og.end()) continue;
            for (auto& q : it->second) if (std::hypot(q.first.x - x, q.first.z - z) < q.second) return true;
        }
        return false;
    };
    struct ABox { Box b; const Area* a; };
    std::vector<ABox> bad;
    for (const Area& a : areas) {
        if (a.type != 3 && a.type != 4 && a.type != 6 && a.type != 7 && a.type != 5) continue;
        if (a.poly.rings.empty()) continue;
        Box b{1e9f, 1e9f, -1e9f, -1e9f};
        for (V2 p : a.poly.rings[0]) { b.x0 = std::min(b.x0, p.x); b.z0 = std::min(b.z0, p.z); b.x1 = std::max(b.x1, p.x); b.z1 = std::max(b.z1, p.z); }
        bad.push_back({b, &a});
    }
    auto areaBad = [&](float x, float z) {
        for (const ABox& q : bad)
            if (x >= q.b.x0 && x <= q.b.x1 && z >= q.b.z0 && z <= q.b.z1 && pointInPoly(q.a->poly, x, z)) return true;
        return false;
    };
    auto fenceNear = [&](float x, float z) {
        for (const Fence& f : fences)
            for (size_t k = 0; k + 1 < f.pts.size(); k++)
                if (std::fabs(f.pts[k].x - x) < 60 && std::fabs(f.pts[k].z - z) < 60 && distPointSeg(x, z, f.pts[k], f.pts[k + 1]) < 0.9f) return true;
        return false;
    };
    auto doorNear = [&](float x, float z) {
        for (const Premise& p : premises) if (std::hypot(p.door.x - x, p.door.z - z) < 7.0f) return true;
        return false;
    };
    auto inRow = [&](float x, float z, float m) {
        for (const ParkRow& r : parkRows) {
            float dx = x - r.o.x, dz = z - r.o.z;
            float a = dx * r.along.x + dz * r.along.z, d = dx * r.deep.x + dz * r.deep.z;
            if (a > -m && a < r.n * r.bw + m && d > -m && d < r.bd + m) return true;
        }
        return false;
    };
    // --- 1) стоянки
    for (const Area& ar : areas) {
        if (ar.type != 5 || ar.poly.rings.empty()) continue;
        const std::vector<V2>& ring = ar.poly.rings[0];
        size_t n = ring.size();
        V2 u{1, 0}; float best = 0;
        for (size_t i = 0; i < n; i++) {
            V2 a = ring[i], b = ring[(i + 1) % n];
            float l = std::hypot(b.x - a.x, b.z - a.z);
            if (l > best) { best = l; u = {(b.x - a.x) / l, (b.z - a.z) / l}; }
        }
        V2 v{-u.z, u.x};
        float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
        for (V2 p : ring) {
            float pu = p.x * u.x + p.z * u.z, pv = p.x * v.x + p.z * v.z;
            u0 = std::min(u0, pu); u1 = std::max(u1, pu); v0 = std::min(v0, pv); v1 = std::max(v1, pv);
        }
        float H = v1 - v0;
        if (H < 4.4f) continue;
        // полосы рядов поперёк стоянки: [места][проезд 6 м][места] и снова
        struct Band { float t; int dir; float bd; };
        std::vector<Band> bands;
        if (H < 10.5f) bands.push_back({v0 + 0.2f, +1, std::min(5.0f, H - 0.4f)});
        else {
            float t = v0 + 0.25f;
            while (t + 5.0f <= v1 - 0.2f) {
                bands.push_back({t, +1, 5.0f});                       // носом к +v, проезд дальше
                if (t + 16.0f <= v1 - 0.2f) bands.push_back({t + 16.0f, -1, 5.0f});     // ряд напротив, носом к -v
                t += 16.0f;
            }
        }
        for (const Band& bd : bands) {
            int run = 0; float runStart = 0;
            auto flush = [&]() {
                if (run >= 2) {
                    ParkRow r;
                    r.n = run; r.bd = bd.bd; r.pad = false;
                    float du = runStart, dv = bd.t;
                    if (bd.dir > 0) { r.along = u; r.deep = v; r.o = {u.x * du + v.x * dv, u.z * du + v.z * dv}; }
                    else { r.along = u; r.deep = {-v.x, -v.z}; r.o = {u.x * du + v.x * dv, u.z * du + v.z * dv}; }
                    parkRows.push_back(r);
                }
                run = 0;
            };
            for (float s = u0 + 0.3f; s + 2.5f <= u1 - 0.2f; s += 2.5f) {
                bool ok = true;
                for (int k = 0; k < 5 && ok; k++) {
                    float a = s + (k == 0 || k == 3 ? 0.25f : k == 4 ? 1.25f : 2.25f);
                    float d = (k < 2 ? 0.3f : k == 4 ? bd.bd * 0.5f : bd.bd - 0.3f);
                    float tv = bd.t + bd.dir * d;
                    float x = u.x * a + v.x * tv, z = u.z * a + v.z * tv;
                    ok = pointInPoly(ar.poly, x, z) && !insideBuilding(x, z) && !roadNear(x, z, 0.15f, -1) && !objNear(x, z) && !fenceNear(x, z) && inPlay(x, z, -60.0f);
                }
                if (ok) { if (run == 0) runStart = s; run++; if (run == 14) { flush(); } }
                else flush();
            }
            flush();
        }
    }
    // --- 2) карманы у дворовых проездов
    unsigned seed = 424242u;
    auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; };
    for (size_t ri = 0; ri < roads.size(); ri++) {
        const Road& r = roads[ri];
        if (r.cls != 4 || r.dirt || r.pts.size() < 2) continue;
        float since = 6.0f + rnd() * 10.0f;       // сколько метров прошли от прошлого кармана
        float gap = 0;
        for (size_t k = 0; k + 1 < r.pts.size(); k++) {
            V2 a = r.pts[k], b = r.pts[k + 1];
            float L = std::hypot(b.x - a.x, b.z - a.z);
            if (L < 14.0f) { since += L; continue; }
            V2 t{(b.x - a.x) / L, (b.z - a.z) / L}, nrm{-t.z, t.x};
            float s = 3.0f;
            while (s < L - 13.0f) {
                if (since < gap) { s += 3.0f; since += 3.0f; continue; }
                int want = 4 + (int)(rnd() * 4.0f);
                bool placed = false;
                int side0 = rnd() < 0.5f ? 1 : -1;
                for (int q = 0; q < 2 && !placed; q++) {
                    int side = q == 0 ? side0 : -side0;
                    for (int nb = want; nb >= 3 && !placed; nb--) {
                        float len = nb * 2.5f;
                        if (s + len > L - 3.0f) continue;
                        V2 dp{nrm.x * side, nrm.z * side};
                        float off = r.w * 0.5f + 0.1f;
                        bool ok = true;
                        for (float al = -0.6f; al <= len + 0.6f && ok; al += 1.2f)
                            for (float d = 0.5f; d <= 5.6f && ok; d += 1.25f) {
                                float x = a.x + t.x * (s + al) + dp.x * (off + d), z = a.z + t.z * (s + al) + dp.z * (off + d);
                                ok = inPlay(x, z, -60.0f) && x > minx + 10 && x < maxx - 10 && z > minz + 10 && z < maxz - 10 &&
                                     !blocked(x, z, 0.9f) && !roadNear(x, z, 0.35f, (int)ri) && !objNear(x, z) && !areaBad(x, z) && !inRow(x, z, 0.8f) && !fenceNear(x, z) && !doorNear(x, z);
                            }
                        if (!ok) continue;
                        ParkRow pr;
                        pr.n = nb; pr.pad = true; pr.along = t; pr.deep = dp;
                        pr.o = {a.x + t.x * s + dp.x * off, a.z + t.z * s + dp.z * off};
                        parkRows.push_back(pr);
                        placed = true;
                        s += len; since = 0; gap = 14.0f + rnd() * 22.0f;
                    }
                }
                if (!placed) { s += 4.0f; since += 4.0f; }
            }
            since += std::max(0.0f, L - s);
        }
    }
}

bool City::insideBuilding(float x, float z) const {
    if (swBld0 >= 0 && sw::zone(x, z)) {                    // шаг 5.47: Швейцария - только помещения под магазин (остальное закрывает sw::blocked)
        for (size_t i = (size_t)swBld0; i < buildings.size(); i++) {
            const Building& b = buildings[i];
            if (x >= b.minx && x <= b.maxx && z >= b.minz && z <= b.maxz && pointInPoly(b.poly, x, z)) return true;
        }
        return false;
    }
    if (berBld0 >= 0 && ber::zone(x, z)) {                  // шаг 5.30: Берлин - только помещения под магазин (остальное закрывает ber::blocked)
        for (size_t i = (size_t)berBld0; i < (swBld0 >= 0 ? (size_t)swBld0 : buildings.size()); i++) {
            const Building& b = buildings[i];
            if (x >= b.minx && x <= b.maxx && z >= b.minz && z <= b.maxz && pointInPoly(b.poly, x, z)) return true;
        }
        return false;
    }
    if (islBld0 >= 0 && isl::zone(x, z)) {                  // острова лежат за пределами сетки города
        for (size_t i = (size_t)islBld0; i < (berBld0 >= 0 ? (size_t)berBld0 : buildings.size()); i++) {
            const Building& b = buildings[i];
            if (x >= b.minx && x <= b.maxx && z >= b.minz && z <= b.maxz) return true;
        }
        return false;
    }
    for (const Solid& q : solids) if ((x - q.p.x) * (x - q.p.x) + (z - q.p.z) * (z - q.p.z) < q.r * q.r) return true;
    if (grid.empty()) return false;
    int gx = (int)std::floor((x - minx) / gridCell), gz = (int)std::floor((z - minz) / gridCell);
    if (gx < 0 || gz < 0 || gx >= gw || gz >= gh) return false;
    for (int i : grid[(size_t)gz * gw + gx]) {
        const Building& b = buildings[i];
        if (x < b.minx || x > b.maxx || z < b.minz || z > b.maxz) continue;
        if (pointInPoly(b.poly, x, z)) return true;
    }
    return false;
}

// шаг 5.28: торговые помещения на острове Исла-Дорада. Здания - вид 10 (сетку строит island.inc), стены с проёмами - Shop.
// шаг 5.30: три помещения в Берлине. Прямоугольники повёрнуты по улицам; стены с проёмами строит Shop, пояс и козырёк - berlin_lm.inc.
void City::placeBerlin(const std::string& assets) {
    if (!ber::load(assets)) { printf("CITY berlin: нет данных (berlin.txt)\n"); return; }
    berBld0 = (int)buildings.size(); berPrem0 = (int)premises.size();
    for (int i = 0; i < ber::NSHOP; i++) {
        const ber::ShopDef& s = ber::SHOPS[i];
        const V2 n = {std::cos(s.ang), std::sin(s.ang)}, d = {-n.z, n.x}, c = {ber::BX + s.x, ber::BZ + s.z};
        std::vector<V2> ring = {{c.x + n.x * s.hd - d.x * s.hw, c.z + n.z * s.hd - d.z * s.hw}, {c.x + n.x * s.hd + d.x * s.hw, c.z + n.z * s.hd + d.z * s.hw},
                                {c.x - n.x * s.hd + d.x * s.hw, c.z - n.z * s.hd + d.z * s.hw}, {c.x - n.x * s.hd - d.x * s.hw, c.z - n.z * s.hd - d.z * s.hw}};
        Building b;
        b.kind = 10; b.levels = 1; b.h = s.ceil + 1.0f; b.seed = 5300 + i;
        b.poly.rings.push_back(ring);
        b.minx = b.minz = 1e9f; b.maxx = b.maxz = -1e9f;
        for (V2 q : ring) { b.minx = std::min(b.minx, q.x); b.maxx = std::max(b.maxx, q.x); b.minz = std::min(b.minz, q.z); b.maxz = std::max(b.maxz, q.z); }
        buildings.push_back(b);
        Premise p;
        p.type = s.type; p.title = s.title; p.addr = s.addr; p.building = berBld0 + i; p.ceil = s.ceil;
        p.rent = s.rent; p.price = s.price; econScale(p); p.traffic = s.traffic; p.doorEdge = 0; p.doorT = 0.5f;
        p.pts = ring; p.ext.assign(4, 1);
        p.area = 4.0f * s.hw * s.hd;
        p.door = {(ring[0].x + ring[1].x) * 0.5f, (ring[0].z + ring[1].z) * 0.5f};
        p.n = n;
        premises.push_back(std::move(p));
    }
    printf("CITY berlin: premises %d..%d\n", berPrem0, berPrem0 + ber::NSHOP - 1);
}

// шаг 5.47: три помещения под магазин на Рыночной площади швейцарской деревни. Площадь лежит на высоте 0, поэтому
// помещение устроено как берлинское; верхний этаж и крышу над ним строит swiss.cpp.
void City::placeSwiss() {
    swBld0 = (int)buildings.size(); swPrem0 = (int)premises.size();
    for (int i = 0; i < sw::NSHOP; i++) {
        const sw::ShopDef& s = sw::SHOPS[i];
        const V2 n = {std::cos(s.ang), std::sin(s.ang)}, d = {-n.z, n.x}, c = {sw::SX + s.u, sw::SZ + s.v};
        std::vector<V2> ring = {{c.x + n.x * s.hd - d.x * s.hw, c.z + n.z * s.hd - d.z * s.hw}, {c.x + n.x * s.hd + d.x * s.hw, c.z + n.z * s.hd + d.z * s.hw},
                                {c.x - n.x * s.hd + d.x * s.hw, c.z - n.z * s.hd + d.z * s.hw}, {c.x - n.x * s.hd - d.x * s.hw, c.z - n.z * s.hd - d.z * s.hw}};
        Building b;
        b.kind = 10; b.levels = 1; b.h = s.ceil + 1.0f; b.seed = 5470 + i;
        b.poly.rings.push_back(ring);
        b.minx = b.minz = 1e9f; b.maxx = b.maxz = -1e9f;
        for (V2 q : ring) { b.minx = std::min(b.minx, q.x); b.maxx = std::max(b.maxx, q.x); b.minz = std::min(b.minz, q.z); b.maxz = std::max(b.maxz, q.z); }
        buildings.push_back(b);
        Premise p;
        p.type = s.type; p.title = s.title; p.addr = s.addr; p.building = swBld0 + i; p.ceil = s.ceil;
        p.rent = s.rent; p.price = s.price; econScale(p); p.traffic = s.traffic; p.doorEdge = 0; p.doorT = 0.5f;
        p.pts = ring; p.ext.assign(4, 1);
        p.area = 4.0f * s.hw * s.hd;
        p.door = {(ring[0].x + ring[1].x) * 0.5f, (ring[0].z + ring[1].z) * 0.5f};
        p.n = n;
        premises.push_back(std::move(p));
    }
    printf("CITY swiss: premises %d..%d\n", swPrem0, swPrem0 + sw::NSHOP - 1);
}

void City::placeIsland() {
    islBld0 = (int)buildings.size(); islPrem0 = (int)premises.size();
    for (int i = 0; i < isl::NSHOP; i++) {
        const isl::ShopDef& s = isl::SHOPS[i];
        const float x0 = isl::IX + s.u0, x1 = isl::IX + s.u1, z0 = isl::IZ + s.v0, z1 = isl::IZ + s.v1;
        Building b;
        b.kind = 10; b.levels = 1; b.h = s.ceil + 1.0f; b.seed = 5280 + i;
        std::vector<V2> ring = s.door == 0 ? std::vector<V2>{{x1, z0}, {x1, z1}, {x0, z1}, {x0, z0}} : std::vector<V2>{{x0, z1}, {x0, z0}, {x1, z0}, {x1, z1}};
        b.poly.rings.push_back(ring);
        b.minx = x0; b.maxx = x1; b.minz = z0; b.maxz = z1;
        buildings.push_back(b);
        Premise p;
        p.type = s.type; p.title = s.title; p.addr = s.addr; p.building = islBld0 + i; p.ceil = s.ceil;
        p.rent = s.rent; p.price = s.price; econScale(p); p.traffic = s.traffic; p.doorEdge = 0; p.doorT = 0.5f;
        p.pts = ring; p.ext.assign(4, 1);
        p.area = (s.u1 - s.u0) * (s.v1 - s.v0);
        p.door = {(ring[0].x + ring[1].x) * 0.5f, (ring[0].z + ring[1].z) * 0.5f};
        p.n = {s.door == 0 ? 1.0f : -1.0f, 0.0f};
        premises.push_back(std::move(p));
    }
    printf("CITY island: premises %d..%d\n", islPrem0, islPrem0 + isl::NSHOP - 1);
}

// шаг 5.24: участок под банк - свободное место 31 x 20 м у улицы, поближе к центру игровой зоны.
void City::placeBank() {
    hasBank = false; bankBuilding = -1;
    const float W = 31.0f, DEPTH = 20.0f;
    static const char* REMOVABLE[] = {"tree", "spruce", "bush", "bench", "bin", "lamp", "lamp_yard", "lamp_park", "planter", "trashbag", "utility_box",
                                      "tyre_bed", "palisade", "clothesline", "yard_table", "carpet_bar", "car_cover", "bollard", "none", "flowerbed",
                                      "shell_garage", "tyre_row", "rocket", "seesaw", "mushroom"};
    auto removable = [&](const std::string& t) { for (const char* r : REMOVABLE) if (t == r) return true; return false; };
    const V2 mid = {(px0 + px1) * 0.5f, (pz0 + pz1) * 0.5f};
    float best = 1e9f; V2 bo{0, 0}, bn{1, 0}, bt{0, 1};
    for (size_t ri = 0; ri < roads.size(); ri++) {
        const Road& r = roads[ri];
        if (r.cls < 1 || r.cls > 3) continue;
        for (size_t k = 0; k + 1 < r.pts.size(); k++) {
            V2 a = r.pts[k], b = r.pts[k + 1];
            float len = std::hypot(b.x - a.x, b.z - a.z);
            if (len < W + 6.0f) continue;
            V2 t = {(b.x - a.x) / len, (b.z - a.z) / len};
            for (float s = W * 0.5f + 3.0f; s <= len - W * 0.5f - 3.0f; s += 6.0f)
                for (int side = -1; side <= 1; side += 2) {
                    V2 n = {-t.z * side, t.x * side};
                    V2 o = {a.x + t.x * s + n.x * r.w * 0.5f, a.z + t.z * s + n.z * r.w * 0.5f};
                    float score = std::hypot(o.x - mid.x, o.z - mid.z) + (r.cls == 3 ? 40.0f : 0.0f);
                    if (score >= best) continue;
                    auto P = [&](float d, float al) { return V2{o.x + n.x * d + t.x * al, o.z + n.z * d + t.z * al}; };
                    bool ok = true;
                    for (float d = 0.5f; d <= DEPTH + 2.1f && ok; d += 2.0f)
                        for (float al = -W * 0.5f - 2.0f; al <= W * 0.5f + 2.1f && ok; al += 2.0f) {
                            V2 p = P(d, al);
                            if (!inPlay(p.x, p.z, 30.0f) || blocked(p.x, p.z, 2.2f)) { ok = false; break; }
                            for (size_t j = 0; j < roads.size() && ok; j++) {
                                const Road& q = roads[j];
                                if (j == ri && d < 4.0f) continue;
                                float need = q.w * 0.5f + (q.cls <= 4 ? 2.0f : 1.2f);
                                if (q.cls >= 5 && d < 3.6f) continue;                   // тротуар вдоль улицы остаётся перед банком
                                for (size_t m = 0; m + 1 < q.pts.size(); m++)
                                    if (distPointSeg(p.x, p.z, q.pts[m], q.pts[m + 1]) < need) { ok = false; break; }
                            }
                            for (const ParkRow& pr : parkRows) {
                                float dx = p.x - pr.o.x, dz = p.z - pr.o.z, u = dx * pr.along.x + dz * pr.along.z, v = dx * pr.deep.x + dz * pr.deep.z;
                                if (u > -1.5f && u < pr.n * pr.bw + 1.5f && v > -1.5f && v < pr.bd + 1.5f) ok = false;
                            }
                        }
                    if (!ok) continue;
                    for (const Station& st : stations) if (std::hypot(o.x - st.o.x, o.z - st.o.z) < 70.0f) ok = false;
                    for (const Premise& pm : premises) if (std::hypot(pm.door.x - P(DEPTH * 0.5f, 0).x, pm.door.z - P(DEPTH * 0.5f, 0).z) < 26.0f) ok = false;
                    for (const Obj& ob : objs) {
                        float dx = ob.x - o.x, dz = ob.z - o.z, d = dx * n.x + dz * n.z, al = dx * t.x + dz * t.z;
                        if (d > -0.5f && d < DEPTH + 1.5f && std::fabs(al) < W * 0.5f + 1.5f && !removable(ob.type)) { ok = false; break; }
                    }
                    if (!ok) continue;
                    best = score; bo = o; bn = n; bt = t;
                }
        }
    }
    if (best > 1e8f) { printf("CITY bank: участок не найден\n"); return; }
    bankO = bo; bankN = bn; bankT = {-bn.z, bn.x};          // t - как третья ось у Frame в bank.inc
    auto P = [&](float d, float al) { return V2{bo.x + bn.x * d + bt.x * al, bo.z + bn.z * d + bt.z * al}; };
    for (Obj& ob : objs) {
        float dx = ob.x - bo.x, dz = ob.z - bo.z, d = dx * bn.x + dz * bn.z, al = dx * bt.x + dz * bt.z;
        if (d > -0.5f && d < DEPTH + 1.5f && std::fabs(al) < W * 0.5f + 2.0f) ob.type = "none";
    }
    Building b;
    b.kind = 10; b.levels = 2; b.h = 0; b.seed = 9777;                    // 10 = здание строит отдельный код (как станции служб)
    // в плане - буква Т: середина с колоннами выступает к улице, крылья отступают на 2,4 м (там растут ели, как на фото)
    std::vector<V2> ring = {P(5.0f, -7.5f), P(5.0f, 7.5f), P(7.4f, 7.5f), P(7.4f, 13.5f), P(18.6f, 13.5f), P(18.6f, -13.5f), P(7.4f, -13.5f), P(7.4f, -7.5f)};
    for (float sa : {-12.0f, -9.3f, 9.3f, 12.0f}) {
        V2 q = P(5.2f, sa);
        Obj sp; sp.type = "spruce"; sp.x = q.x; sp.z = q.z; sp.param = sa < -10 || sa > 10 ? 1.15f : 0.95f;
        objs.push_back(sp);
    }
    b.poly.rings.push_back(ring);
    b.minx = b.minz = 1e9f; b.maxx = b.maxz = -1e9f;
    for (V2 q : ring) { b.minx = std::min(b.minx, q.x); b.maxx = std::max(b.maxx, q.x); b.minz = std::min(b.minz, q.z); b.maxz = std::max(b.maxz, q.z); }
    bankBuilding = (int)buildings.size();
    buildings.push_back(std::move(b));
    bankDoor = P(5.0f, 0.0f);
    hasBank = true;
    buildGrid();
    printf("CITY bank at %.1f %.1f door %.1f %.1f\n", bo.x, bo.z, bankDoor.x, bankDoor.z);
}

bool City::wallNear(float x, float z, float radius) const {
    if (wallGrid.empty()) return false;
    int gx = (int)std::floor((x - minx) / gridCell), gz = (int)std::floor((z - minz) / gridCell);
    if (gx < 0 || gz < 0 || gx >= gw || gz >= gh) return false;
    for (int i : wallGrid[(size_t)gz * gw + gx])
        if (distPointSeg(x, z, walls[i].a, walls[i].b) < radius) return true;
    return false;
}

// Заборы частного сектора. У каждого частного дома вдоль ближайшей улицы ставится забор с калиткой напротив дома и
// два боковых крыла вглубь участка. Забор не ставится на проезд, на дорожку, в здание и поверх соседского забора.
void City::decoratePrivate() {
    walls.clear(); wallGrid.clear();
    struct Seg { V2 a, b; };
    std::vector<Seg> made;
    int count = 0;
    for (size_t bi = 0; bi < buildings.size(); bi++) {
        const Building& B = buildings[bi];
        if (B.kind != 9 || B.poly.rings.empty() || B.poly.rings[0].size() < 3) continue;
        const std::vector<V2>& ring = B.poly.rings[0];
        V2 c = {0, 0};
        for (V2 q : ring) { c.x += q.x; c.z += q.z; }
        c.x /= (float)ring.size(); c.z /= (float)ring.size();
        if (!inPlay(c.x, c.z, -60.0f)) continue;
        // дороги рядом и ближайшая улица
        std::vector<const Road*> nearR;
        const Road* best = nullptr; float bd = 34.0f; V2 bp{0, 0}, bt{1, 0};
        for (const Road& r : roads) {
            bool nr = false;
            for (size_t k = 0; k + 1 < r.pts.size(); k++) {
                float t = 0, d = distPointSeg(c.x, c.z, r.pts[k], r.pts[k + 1], &t);
                if (d < 60.0f) nr = true;
                if (r.cls <= 4 && d < bd) {
                    bd = d; best = &r;
                    V2 a = r.pts[k], b = r.pts[k + 1];
                    float l = std::max(0.01f, std::hypot(b.x - a.x, b.z - a.z));
                    bp = {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t}; bt = {(b.x - a.x) / l, (b.z - a.z) / l};
                }
            }
            if (nr) nearR.push_back(&r);
        }
        if (!best) continue;
        V2 n = {-bt.z, bt.x};
        if ((c.x - bp.x) * n.x + (c.z - bp.z) * n.z < 0) { n.x = -n.x; n.z = -n.z; }
        float dmin = 1e9f, dmax = -1e9f, amin = 1e9f, amax = -1e9f;
        for (V2 q : ring) {
            float d = (q.x - bp.x) * n.x + (q.z - bp.z) * n.z, a = (q.x - bp.x) * bt.x + (q.z - bp.z) * bt.z;
            dmin = std::min(dmin, d); dmax = std::max(dmax, d); amin = std::min(amin, a); amax = std::max(amax, a);
        }
        const float d0 = best->w * 0.5f + 2.4f;
        if (dmin < d0 + 2.0f || dmin > d0 + 16.0f) continue;
        unsigned hs = (unsigned)B.seed * 2654435761u + 77u; hs ^= hs >> 15;
        // один вид забора на несколько соседних домов: зависит от улицы и положения вдоль неё
        unsigned st = (unsigned)((best - roads.data()) * 131 + (int)std::floor(((bp.x * bt.x + bp.z * bt.z)) / 45.0f) * 17 + 5);
        st ^= st >> 3; st *= 2654435761u; st ^= st >> 13;
        const int kind = (st % 10) < 4 ? 5 : (st % 10) < 8 ? 6 : 4;         // 5 дощатый, 6 цветной профлист, 4 серый профлист
        const float fh = kind == 5 ? 1.55f : 1.85f;
        const int tint = (int)((st >> 8) % 6);
        auto P = [&](float d, float a) { return V2{bp.x + n.x * d + bt.x * a, bp.z + n.z * d + bt.z * a}; };
        auto okAt = [&](V2 q) {
            if (blocked(q.x, q.z, 0.9f)) return false;
            for (const Road* r : nearR) {
                float need = r->cls <= 4 ? r->w * 0.5f + 1.2f : r->cls <= 8 ? r->w * 0.5f + 0.7f : r->w * 0.5f + 1.5f;
                for (size_t k = 0; k + 1 < r->pts.size(); k++) if (distPointSeg(q.x, q.z, r->pts[k], r->pts[k + 1]) < need) return false;
            }
            for (const Seg& sg : made) if (distPointSeg(q.x, q.z, sg.a, sg.b) < 0.7f) return false;
            for (const Obj& o : objs) if ((o.type == "entrance" || o.type == "busstop") && std::hypot(o.x - q.x, o.z - q.z) < 3.0f) return false;
            for (const ParkRow& pr : parkRows) {                             // не через стоянку
                float dx = q.x - pr.o.x, dz = q.z - pr.o.z, u = dx * pr.along.x + dz * pr.along.z, v = dx * pr.deep.x + dz * pr.deep.z;
                if (u > -0.8f && u < pr.n * pr.bw + 0.8f && v > -0.8f && v < pr.bd + 0.8f) return false;
            }
            return true;
        };
        // линия от (d,a0) до (d1,a1) с шагом 0,5 м: в забор идут непрерывные куски длиной от 2,5 м
        std::vector<Seg> mine;
        auto run = [&](float dA, float aA, float dB, float aB, float gapA0, float gapA1) {
            float L = std::hypot(dB - dA, aB - aA);
            int ns = std::max(2, (int)std::ceil(L / 0.5f));
            int from = -1;
            for (int k = 0; k <= ns + 1; k++) {
                bool ok = false;
                if (k <= ns) {
                    float t = (float)k / ns, d = dA + (dB - dA) * t, a = aA + (aB - aA) * t;
                    ok = !(a > gapA0 && a < gapA1 && dA == dB) && okAt(P(d, a));
                }
                if (ok && from < 0) from = k;
                if (!ok && from >= 0) {
                    float t0 = (float)from / ns, t1 = (float)(k - 1) / ns;
                    if ((t1 - t0) * L >= 2.5f) {
                        Fence fe; fe.kind = kind; fe.h = fh; fe.tint = tint;
                        fe.pts = {P(dA + (dB - dA) * t0, aA + (aB - aA) * t0), P(dA + (dB - dA) * t1, aA + (aB - aA) * t1)};
                        mine.push_back({fe.pts[0], fe.pts[1]});
                        fences.push_back(std::move(fe));
                    }
                    from = -1;
                }
            }
        };
        const float a0 = amin - 2.6f, a1 = amax + 2.6f, ac = (amin + amax) * 0.5f + ((hs >> 4) % 3 - 1) * 1.2f;
        run(d0, a0, d0, a1, ac - 0.75f, ac + 0.75f);                         // вдоль улицы, с калиткой
        if (mine.empty()) continue;
        const float deep = std::min(dmax + 2.5f, d0 + 22.0f);
        run(d0 + 0.5f, a0, deep, a0, 0, 0);                                  // боковые крылья
        run(d0 + 0.5f, a1, deep, a1, 0, 0);
        for (const Seg& sg : mine) { made.push_back(sg); walls.push_back({sg.a, sg.b}); }
        count++;
    }
    if (gw > 0 && gh > 0 && !walls.empty()) {
        wallGrid.assign((size_t)gw * gh, {});
        for (size_t i = 0; i < walls.size(); i++) {
            const WallSeg& w = walls[i];
            int x0 = (int)std::floor((std::min(w.a.x, w.b.x) - 1.0f - minx) / gridCell), x1 = (int)std::floor((std::max(w.a.x, w.b.x) + 1.0f - minx) / gridCell);
            int z0 = (int)std::floor((std::min(w.a.z, w.b.z) - 1.0f - minz) / gridCell), z1 = (int)std::floor((std::max(w.a.z, w.b.z) + 1.0f - minz) / gridCell);
            for (int z = std::max(0, z0); z <= std::min(gh - 1, z1); z++)
                for (int x = std::max(0, x0); x <= std::min(gw - 1, x1); x++) wallGrid[(size_t)z * gw + x].push_back((int)i);
        }
    }
    printf("CITY private fences: houses=%d segments=%d\n", count, (int)walls.size());
}

// ---- шаг 5.25: зал банка. Размеры согласованы с src/bank.inc (внутренние грани стен, стойка, мебель).
bool City::bankLocal(float x, float z, float& a, float& d) const {
    if (!hasBank) return false;
    float dx = x - bankO.x, dz = z - bankO.z;
    d = dx * bankN.x + dz * bankN.z; a = dx * bankT.x + dz * bankT.z;
    return d > 3.0f && d < 19.0f && std::fabs(a) < 14.0f;
}

bool City::bankWalk(float x, float z) const {
    float a, d;
    if (!bankLocal(x, z, a, d)) return false;
    float aa = std::fabs(a);
    if (aa <= 0.95f && d >= 4.9f && d <= 5.5f) return bankDoorOpen;                    // дверной проём
    bool room = (aa <= 7.1f && d >= 5.4f && d <= 7.9f) || (aa <= 13.1f && d >= 7.8f && d <= 11.6f);
    if (!room) return false;
    if (std::fabs(aa - 4.5f) < 0.30f && std::fabs(d - 8.9f) < 0.30f) return false;     // колонны
    if (std::fabs(aa - 10.4f) < 1.55f && d < 8.42f) return false;                      // скамьи под окнами
    if (a > 6.45f && d > 5.95f && d < 7.75f) return false;                             // банкоматы у правой стены выступа
    if (std::fabs(a - 2.6f) < 0.26f && std::fabs(d - 6.6f) < 0.26f) return false;      // терминал очереди
    return true;
}

bool City::bankInside(float x, float z) const {
    float a, d;
    return bankLocal(x, z, a, d) && d > 5.2f && bankWalk(x, z);
}

float City::bankFloor(float x, float z) const {
    float a, d;
    if (!bankLocal(x, z, a, d)) return 0;
    if (d >= 4.92f) return bankWalk(x, z) ? 0.45f : 0.0f;
    if (std::fabs(a) < 2.7f && d > 3.84f) return 0.45f * std::min(1.0f, (d - 3.84f) / 0.9f);     // ступени
    return 0;
}

// ------------------------------------------------------------------ шаг 5.26: дополнительные автобусные остановки
// На карте остановки стоят парами у нескольких перекрёстков, между ними - по полкилометра пустой улицы.
// Добавляем павильоны вдоль больших улиц там, где до ближайшей остановки далеко.
void City::addBusStops() {
    busStopsAdded = 0;
    std::vector<V2> stops;
    for (const Obj& o : objs) if (o.type == "busstop") stops.push_back({o.x, o.z});
    static const char* REMOVABLE[] = {"tree", "spruce", "bush", "bench", "bin", "lamp_yard", "lamp_park", "planter", "trashbag", "utility_box", "tyre_bed", "flowerbed", "palisade"};
    auto removable = [&](const std::string& t) { for (const char* r : REMOVABLE) if (t == r) return true; return false; };
    float offSum = 0; int offN = 0;
    for (const V2& s : stops) {                    // на каком расстоянии от края проезжей части стоят остановки карты
        float best = 1e9f;
        for (const Road& r : roads) if (r.cls <= 2) for (size_t i = 0; i + 1 < r.pts.size(); i++) best = std::min(best, distPointSeg(s.x, s.z, r.pts[i], r.pts[i + 1]) - r.w * 0.5f);
        if (best < 8.0f) { offSum += best; offN++; }
    }
    const float OFF = offN ? std::clamp(offSum / offN, 1.2f, 3.2f) : 2.2f;
    for (size_t ri = 0; ri < roads.size(); ri++) {
        const Road& r = roads[ri];
        if (r.cls > 2 || r.dirt || r.pts.size() < 2) continue;
        float total = 0;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) total += std::hypot(r.pts[i + 1].x - r.pts[i].x, r.pts[i + 1].z - r.pts[i].z);
        if (total < 110.0f) continue;
        float next = 55.0f, acc = 0;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            V2 a = r.pts[i], b = r.pts[i + 1];
            float L = std::hypot(b.x - a.x, b.z - a.z);
            if (L < 1e-3f) continue;
            V2 d = {(b.x - a.x) / L, (b.z - a.z) / L}, n = {-d.z, d.x};          // n - вправо по ходу (x на восток, z на юг)
            while (next < acc + L) {
                float t = next - acc;
                next += 35.0f;
                if (acc + t > total - 45.0f) continue;
                for (int side = 0; side < 2; side++) {
                    if (side == 1 && r.oneway) continue;
                    float sg = side ? -1.0f : 1.0f;
                    V2 c = {a.x + d.x * t, a.z + d.z * t};
                    V2 q = {c.x + n.x * sg * (r.w * 0.5f + OFF), c.z + n.z * sg * (r.w * 0.5f + OFF)};
                    if (!inPlay(q.x, q.z, 45.0f) || blocked(q.x, q.z, 2.6f)) continue;
                    bool ok = true;
                    for (const V2& s : stops) if (std::hypot(s.x - q.x, s.z - q.z) < 185.0f) { ok = false; break; }
                    if (!ok) continue;
                    for (size_t rj = 0; rj < roads.size() && ok; rj++) {           // не у перекрёстка, не на выезде из двора, не на чужой дороге
                        const Road& o = roads[rj];
                        if (rj == ri || o.cls > 4) continue;
                        for (size_t k = 0; k + 1 < o.pts.size(); k++) if (distPointSeg(q.x, q.z, o.pts[k], o.pts[k + 1]) < o.w * 0.5f + 16.0f) { ok = false; break; }
                    }
                    for (const Premise& p : premises) if (ok && std::hypot(p.door.x - q.x, p.door.z - q.z) < 9.0f) ok = false;
                    for (const Obj& o : objs) if (ok && !removable(o.type) && o.type != "none" && o.type != "lamp" && std::hypot(o.x - q.x, o.z - q.z) < 6.5f) ok = false;
                    if (hasBank && std::hypot(bankDoor.x - q.x, bankDoor.z - q.z) < 22.0f) ok = false;
                    { float aa, ad; if (airLocal(q.x, q.z, aa, ad) && std::fabs(aa) < 60.0f && ad > -12.0f && ad < 12.0f) ok = false; }   // перед аэровокзалом - свой карман
                    for (const Station& st : stations) if (ok && std::hypot(st.o.x - q.x, st.o.z - q.z) < 30.0f) ok = false;
                    if (!ok) continue;
                    for (Obj& o : objs) if (removable(o.type) && std::hypot(o.x - q.x, o.z - q.z) < 3.4f) o.type = "none";
                    Obj o; o.type = "busstop"; o.x = q.x; o.z = q.z; o.ang = std::atan2(-n.z * sg, -n.x * sg); o.gen = 1;      // открытой стороной к дороге
                    objs.push_back(o);
                    stops.push_back(q);
                    busStopsAdded++;
                    if (std::getenv("SHOPSIM_STOPDBG")) printf("STOPDBG %.1f %.1f ang %.2f road %.1f %.1f\n", q.x, q.z, o.ang, c.x, c.z);
                }
            }
            acc += L;
        }
    }
    printf("CITY bus stops: map=%d added=%d offset=%.2f\n", (int)stops.size() - busStopsAdded, busStopsAdded, OFF);
}

// ------------------------------------------------------------------ шаг 5.26: хитбоксы уличных предметов
void City::buildColliders() {
    cols.clear();
    auto circle = [&](const Obj& o, float rad, float lf = 0, float lr = 0) {
        Col c; float ca = std::cos(o.ang), sa = std::sin(o.ang);
        c.x = o.x + ca * lf - sa * lr; c.z = o.z + sa * lf + ca * lr; c.rad = rad;
        cols.push_back(c);
    };
    auto box = [&](const Obj& o, float f0, float f1, float r0, float r1) {
        Col c; c.x = o.x; c.z = o.z; c.c = std::cos(o.ang); c.s = std::sin(o.ang);
        c.f0 = f0; c.f1 = f1; c.r0 = r0; c.r1 = r1;
        cols.push_back(c);
    };
    // перед дверью помещения и перед подъездом проход всегда свободен: предмет, оказавшийся прямо на пути, остаётся без хитбокса
    auto inDoorway = [&](const Obj& o) {
        for (const Premise& p : premises) {
            float dx = o.x - p.door.x, dz = o.z - p.door.z;
            float along = dx * p.n.x + dz * p.n.z, side = std::fabs(-dx * p.n.z + dz * p.n.x);
            if (along > -1.0f && along < 6.0f && side < 1.5f) return true;
        }
        return false;
    };
    int skipped = 0;
    for (const Obj& o : objs) {
        const std::string& t = o.type;
        float size = o.param > 0.1f ? o.param : 1.0f;
        if (t != "entrance" && t != "shopdoor" && t != "zebra" && inDoorway(o)) { skipped++; continue; }
        if (t == "tree") circle(o, std::clamp(0.2f + 0.1f * size, 0.24f, 0.45f));
        else if (t == "spruce") circle(o, 0.5f);
        else if (t == "bush") circle(o, std::clamp(0.42f * size, 0.3f, 0.75f));
        else if (t == "bin") circle(o, 0.3f);
        else if (t == "trashbag") circle(o, 0.26f);
        else if (t == "bench") box(o, -0.34f, 0.34f, -0.95f, 0.95f);
        else if (t == "lamp" || t == "lamp_yard" || t == "lamp_park") circle(o, 0.14f);
        else if (t == "utility_box") box(o, -0.3f, 0.3f, -0.55f, 0.55f);
        else if (t == "planter") circle(o, 0.45f);
        else if (t == "car_cover") circle(o, 1.05f);
        else if (t == "containers") { float W = std::clamp((int)o.param, 2, 5) * 1.45f + 0.9f; box(o, -1.5f, 1.1f, -W / 2, W / 2); }
        else if (t == "busstop") { box(o, -0.99f, -0.91f, -2.0f, 2.0f); box(o, -0.95f, 0.45f, -2.04f, -1.96f); box(o, -0.95f, 0.45f, 1.96f, 2.04f); }
        else if (t == "tlight") circle(o, 0.12f);
        else if (t == "sign_cross") circle(o, 0.07f);
        else if (t == "bollard") circle(o, 0.12f);
        else if (t == "swing") { box(o, -0.7f, 0.7f, -1.36f, -1.24f); box(o, -0.7f, 0.7f, 1.24f, 1.36f); box(o, -0.22f, 0.22f, -1.24f, 1.24f); }
        else if (t == "slide") box(o, -0.55f, 3.0f, -0.5f, 0.5f);
        else if (t == "carousel") circle(o, 1.15f);
        else if (t == "goal") { box(o, -1.0f, 0.04f, -1.55f, -1.45f); box(o, -1.0f, 0.04f, 1.45f, 1.55f); }
        else if (t == "floodlight") circle(o, 0.26f);
        else if (t == "hoop") circle(o, 0.14f, -0.9f, 0);
        else if (t == "stand") box(o, -2.5f, 0.35f, -size * 0.5f, size * 0.5f);
        else if (t == "fountain") circle(o, 3.35f);
        else if (t == "gazebo") { for (int i = 0; i < 6; i++) { float a = (i + 0.5f) * 1.0471976f; circle(o, 0.13f, std::cos(a) * 2.6f, std::sin(a) * 2.6f); } }
        else if (t == "monument") box(o, -2.0f, 2.0f, -2.0f, 2.0f);
        else if (t == "tyre_bed") circle(o, 0.4f);
        else if (t == "flowerbed") box(o, -0.7f, 0.7f, -1.2f, 1.2f);
        else if (t == "palisade") box(o, -0.7f, 0.7f, -1.5f, 1.5f);
        else if (t == "clothesline") { circle(o, 0.1f, 0, -2.6f); circle(o, 0.1f, 0, 2.6f); }
        else if (t == "yard_table") box(o, -0.86f, 0.86f, -0.75f, 0.75f);
        else if (t == "carpet_bar") box(o, -0.07f, 0.07f, -1.24f, 1.24f);
        else if (t == "shell_garage") box(o, -2.3f, 2.3f, -1.26f, 1.26f);
        else if (t == "rocket") circle(o, 0.95f);
        else if (t == "seesaw") box(o, -1.5f, 1.5f, -0.2f, 0.2f);
        else if (t == "mushroom") circle(o, 0.25f);
    }
    if (hasAir) {                                          // шаг 5.27: колонны козырька, флагштоки, указатели, будка у служебных ворот
        auto at = [&](float a, float d, float rad) { V2 q = airPt(a, d); Col c; c.x = q.x; c.z = q.z; c.rad = rad; cols.push_back(c); };
        for (float ca : {-36.0f, -24.0f, -12.0f, 0.0f, 12.0f, 24.0f, 36.0f}) at(ca, 6.0f, 0.24f);
        for (float fa : {42.5f, 44.5f, 46.5f}) at(fa, 6.2f, 0.1f);
        at(10.0f, 3.9f, 0.08f); at(-72.6f, 4.3f, 0.08f);
        V2 q = airPt(airGateA + 7.4f, 52.0f);
        Col c; c.x = q.x; c.z = q.z; c.c = airN.x; c.s = airN.z; c.f0 = -1.4f; c.f1 = 1.4f; c.r0 = -1.2f; c.r1 = 1.2f;
        cols.push_back(c);
    }
    colSkipped = skipped;
    const float CS = 8.0f;
    colX = minx - 16.0f; colZ = minz - 16.0f;
    colW = std::max(1, (int)std::ceil((maxx - minx + 32.0f) / CS)); colH = std::max(1, (int)std::ceil((maxz - minz + 32.0f) / CS));
    colGrid.assign((size_t)colW * colH, {});
    for (size_t i = 0; i < cols.size(); i++) {
        const Col& c = cols[i];
        float ext = c.rad > 0 ? c.rad : std::hypot(std::max(std::fabs(c.f0), std::fabs(c.f1)), std::max(std::fabs(c.r0), std::fabs(c.r1)));
        int x0 = std::clamp((int)std::floor((c.x - ext - 0.6f - colX) / CS), 0, colW - 1), x1 = std::clamp((int)std::floor((c.x + ext + 0.6f - colX) / CS), 0, colW - 1);
        int z0 = std::clamp((int)std::floor((c.z - ext - 0.6f - colZ) / CS), 0, colH - 1), z1 = std::clamp((int)std::floor((c.z + ext + 0.6f - colZ) / CS), 0, colH - 1);
        for (int iz = z0; iz <= z1; iz++) for (int ix = x0; ix <= x1; ix++) colGrid[(size_t)iz * colW + ix].push_back((int)i);
    }
}

bool City::propHit(float x, float z, float radius) const {
    if (colGrid.empty()) return false;
    int ix = (int)std::floor((x - colX) / 8.0f), iz = (int)std::floor((z - colZ) / 8.0f);
    if (ix < 0 || iz < 0 || ix >= colW || iz >= colH) return false;
    for (int i : colGrid[(size_t)iz * colW + ix]) {
        const Col& c = cols[i];
        float dx = x - c.x, dz = z - c.z;
        if (c.rad > 0) { float rr = c.rad + radius; if (dx * dx + dz * dz < rr * rr) return true; continue; }
        float lf = dx * c.c + dz * c.s, lr = -dx * c.s + dz * c.c;
        float ef = lf < c.f0 ? c.f0 - lf : lf > c.f1 ? lf - c.f1 : 0.0f, er = lr < c.r0 ? c.r0 - lr : lr > c.r1 ? lr - c.r1 : 0.0f;
        if (ef * ef + er * er < radius * radius) return true;
    }
    return false;
}

bool City::xmasOn = false;
// ---------------------------------------------------------------- шаг 5.35: река и мосты
bool City::onRiver(float x, float z) const {
    if (x < rvx0 || x > rvx1 || z < rvz0 || z > rvz1) return false;
    for (const Poly& pl : rivers) {
        bool in = false;
        for (const auto& r : pl.rings) { size_t n = r.size(); for (size_t i = 0; i < n; i++) { V2 p = r[i], q = r[(i + 1) % n]; if ((p.z > z) != (q.z > z) && x < p.x + (q.x - p.x) * (z - p.z) / (q.z - p.z)) in = !in; } }
        if (in) return true;
    }
    return false;
}
bool City::onBridge(float x, float z, float extra) const {
    for (const BridgeSeg& b : bridges) {
        float ex = b.b.x - b.a.x, ez = b.b.z - b.a.z, l2 = ex * ex + ez * ez, t = l2 > 1e-6f ? std::clamp(((x - b.a.x) * ex + (z - b.a.z) * ez) / l2, 0.0f, 1.0f) : 0.0f;
        if (std::hypot(x - b.a.x - ex * t, z - b.a.z - ez * t) < b.hw + extra) return true;
    }
    return false;
}
void City::buildBridges() {
    bridges.clear();
    for (const Poly& pl : rivers) for (const auto& r : pl.rings) for (V2 p : r) { rvx0 = std::min(rvx0, p.x); rvx1 = std::max(rvx1, p.x); rvz0 = std::min(rvz0, p.z); rvz1 = std::max(rvz1, p.z); }
    if (rivers.empty()) return;
    for (const Road& r : roads) {
        if (r.cls == 10) continue;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            V2 a = r.pts[i], b = r.pts[i + 1]; float len = std::hypot(b.x - a.x, b.z - a.z);
            if (len < 0.05f) continue;
            float t0 = -1, tl = -1;
            auto flush = [&]() {
                if (t0 < 0) return;
                float s0 = std::max(0.0f, t0 - 2.5f), s1 = std::min(len, tl + 2.5f);
                bridges.push_back({{a.x + (b.x - a.x) * s0 / len, a.z + (b.z - a.z) * s0 / len}, {a.x + (b.x - a.x) * s1 / len, a.z + (b.z - a.z) * s1 / len}, r.w * 0.5f + (r.cls <= 4 ? 2.6f : 0.5f), r.cls});
                t0 = -1;
            };
            for (float t = 0; t <= len; t += 0.5f) {
                if (onRiver(a.x + (b.x - a.x) * t / len, a.z + (b.z - a.z) * t / len)) { if (t0 < 0) t0 = t; tl = t; }
                else flush();
            }
            flush();
        }
    }
    printf("CITY river: polygons %d, bridges %d\n", (int)rivers.size(), (int)bridges.size());
}

bool City::blocked(float x, float z, float radius) const {
    if (xmasOn && hasXmas && std::hypot(x - xmas.x, z - xmas.z) < 1.5f + radius) return true;       // ствол, подставка и подарки ёлки
    if (homes::yardBlocked(x, z, radius)) return true;                 // шаг 5.60: забор и обстановка двора своего дома
    if (x >= rvx0 && onRiver(x, z) && !onBridge(x, z, -radius * 0.5f)) return true;                    // шаг 5.35: в реку не зайти, по мосту - можно
    if (islBld0 >= 0 && isl::zone(x, z) && isl::blocked(x, z, radius)) return true;
    if (sw::zone(x, z) && sw::blocked(x, z, radius)) return true;      // шаг 5.45: Швейцария (шаг 5.47: стены магазинов на площади - общим порядком, ниже)
    if (bj::zone(x, z)) return bj::blocked(x, z, radius);      // шаг 5.32: Пекин
    if (ber::zone(x, z) && ber::blocked(x, z, radius)) return true;
    auto solid = [&](float px, float pz) { return (insideBuilding(px, pz) && !bankWalk(px, pz) && !airWalk(px, pz)) || airClosed(px, pz); };
    if (solid(x, z)) return true;
    if (wallNear(x, z, std::max(0.12f, radius * 0.55f))) return true;
    for (int i = 0; i < 8; i++) {
        float a = i * 0.7853982f;
        if (solid(x + std::cos(a) * radius, z + std::sin(a) * radius)) return true;
    }
    return false;
}

const Road* City::nearestNamedRoad(float x, float z, float maxDist, float* outDist) const {
    const Road* best = nullptr;
    float bd = maxDist;
    for (const Road& r : roads) {
        if (r.name.empty()) continue;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            float d = distPointSeg(x, z, r.pts[i], r.pts[i + 1]);
            if (d < bd) { bd = d; best = &r; }
        }
    }
    if (outDist) *outDist = bd;
    return best;
}
