// ShopSim, шаг 5.67. Чунцин, улица 1 (см. chongqing.h); шаг 5.68 - улица 2: деревья, скамейки и урны (строка T)
#include "chongqing.h"
#include "models.h"
#include "perf.h"
#include "plat.h"
#include "island.h"
#include "shop.h"
#include "snd.h"
#include "traffic.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

namespace cq {

namespace {
struct Wall { std::vector<float> p; float x0, z0, x1, z1; };
struct Circ { float x, z, r; };
struct Mdl { std::string name; float x, z; float far = 0; };      // far > 0 (строка G, шаг 5.71): квадрат дороги, виден только ближе far
struct Prop { std::string kind; float x, z, ang, sc; };      // шаг 5.68: дерево, скамейка, урна - обычные модели города (упрощаются и пропадают вдали)
std::vector<Prop> gProps;
// шаг 5.69: прохожие. Дорожка - отрезок оси пешеходной улицы или кольца у памятника со свободной шириной влево (сторона -n) и вправо
// (+n), n = (tz, -tx); дорожки с общим концом соединены. Прохожий идёт по правой стороне по ходу, в конце выбирает продолжение.
struct Seg { float x0, z0, x1, z1, wl, wr, len, tx, tz; int a, b; int ctl = -2, grp = 0; };      // шаг 5.80: ctl > -2 - переход через улицу (-1 - без светофора)
struct Node { float x, z; };
struct Walker { int seg = -1; float s = 0, off = 0, u = 0.5f, speed = 1.3f; int fwd = 1, sex = 0; unsigned look = 1; bool old = false;
                int want = -1, wnode = -1; float wait = 0, cs = 0; bool stand = false; int held = -1; float heldT = 0, px = 0, pz = 0, pa = 0; };      // held - номер машины, у борта которой он стоит      // шаг 5.80: ждёт у перехода want; cs - скорость на переходе
struct WalkStat { long enter = 0, sig = 0, red = 0, late = 0, done = 0, gaveUp = 0, waits = 0, steps = 0, back = 0, ends = 0, thru = 0; float waitMax = 0; double waitSum = 0; } gWalkStat; bool gWalkTest = false;      // для --cqtest
std::vector<unsigned char> gXUsed;
std::vector<Seg> gSeg; std::vector<Node> gNode; std::vector<std::vector<int>> gAdj; std::vector<Walker> gWalkers;
float gSegLen = 0; unsigned gSeed = 20231u;
struct CableK { float ax = 0, az = 0, ay = 0, bx = 0, bz = 0, by = 0, sag = 0, off = 0, floor = 0, ex = 0, ez = 0; bool ok = false; } gCab;      // шаг 5.75: канатная дорога
int gCabId = -2, gRide = -1; float gCabT = 0; bool gRideFar = false, gCabHold = false; std::string gRideMsg;
float rnd() { gSeed = gSeed * 1664525u + 1013904223u; return (float)((gSeed >> 8) & 0xFFFFu) / 65535.0f; }
int nodeAt(float x, float z) {
    for (size_t i = 0; i < gNode.size(); i++) if (std::hypot(gNode[i].x - x, gNode[i].z - z) < 1.5f) return (int)i;
    gNode.push_back({x, z}); gAdj.emplace_back(); return (int)gNode.size() - 1;
}
float sideTarget(const Seg& g, const Walker& w) { return w.fwd > 0 ? -(0.1f + 0.9f * w.u) * g.wl : (0.1f + 0.9f * w.u) * g.wr; }
void placeWalker(Walker& w) {
    float pick = rnd() * gSegLen; size_t i = 0;
    for (; i + 1 < gSeg.size(); i++) { if (pick < gSeg[i].len) break; pick -= gSeg[i].len; }
    for (size_t k = 0; k < gSeg.size() && gSeg[i].ctl > -2; k++) i = (i + 1) % gSeg.size();      // шаг 5.80: не посреди перехода
    w.seg = (int)i; w.s = rnd() * gSeg[i].len; w.fwd = rnd() < 0.5f ? 1 : -1; w.off = sideTarget(gSeg[i], w); w.want = -1; w.wait = 0; w.stand = false;
}
// шаг 5.80: можно ли сейчас выходить на переход g (cs - с какой скоростью идти); машины для светофора: 0 - зелёный. Определены ниже, у светофоров.
bool crossOk(const Seg& g, float px, float pz, float speed, float t, float waited, float& cs);
int crossCars(const Seg& g, float t);
int carInWay(float x, float z, float nx, float nz);
bool carSlow(int k);
void enterSeg(Walker& w, int pick, int node, float px, float pz) {      // место на новой дорожке - проекция прежнего, чтобы человек не «прыгал» на повороте
    const Seg& ng = gSeg[(size_t)pick]; w.seg = pick; w.fwd = ng.a == node ? 1 : -1;
    w.s = std::clamp((px - ng.x0) * ng.tx + (pz - ng.z0) * ng.tz, 0.01f, ng.len - 0.01f);
    w.off = std::clamp((px - ng.x0) * ng.tz - (pz - ng.z0) * ng.tx, -ng.wl, ng.wr);
}
void stepWalker(Walker& w, float dt, float t, float& x, float& z, float& ang) {
    const Seg* g = &gSeg[(size_t)w.seg]; w.stand = false; w.held = -1;
    if (w.want >= 0) {                              // стоит у перехода: ждёт зелёного человечка (или пока проедут машины)
        const Seg& ng = gSeg[(size_t)w.want]; float cs = w.speed;
        x = g->x0 + g->tx * w.s + g->tz * w.off; z = g->z0 + g->tz * w.s - g->tx * w.off;
        if (!crossOk(ng, x, z, w.speed, t, w.wait, cs)) {
            w.wait += dt; w.stand = true;
            const bool fromA = ng.a == w.wnode; ang = std::atan2((fromA ? ng.x1 : ng.x0) - x, (fromA ? ng.z1 : ng.z0) - z);
            if (w.wait > 75.0f) { w.want = -1; w.wait = 0; w.fwd = -w.fwd; if (gWalkTest) gWalkStat.gaveUp++; }      // не дождался - уходит обратно
            return;
        }
        if (gWalkTest) { gWalkStat.enter++; gWalkStat.waitMax = std::max(gWalkStat.waitMax, w.wait); gWalkStat.waitSum += w.wait; if (w.wait > 0) gWalkStat.waits++; if ((size_t)w.want < gXUsed.size()) gXUsed[(size_t)w.want] = 1; if (ng.ctl >= 0) { gWalkStat.sig++; if (crossCars(ng, t) != 2) gWalkStat.red++; } }
        enterSeg(w, w.want, w.wnode, x, z); w.cs = cs; w.want = -1; w.wait = 0; g = &gSeg[(size_t)w.seg];
    }
    const bool onX = g->ctl > -2;
    if (onX) {                                      // на мостовой человек не идёт в бок машины: стоит, пока она не проедет (такого машины не ждут)
        const float cx0 = g->x0 + g->tx * w.s + g->tz * w.off, cz0 = g->z0 + g->tz * w.s - g->tx * w.off;
        w.held = carInWay(cx0, cz0, cx0 + g->tx * (float)w.fwd * 0.9f, cz0 + g->tz * (float)w.fwd * 0.9f);
        if (w.held < 0) w.heldT = 0; else if ((w.heldT += dt) > 3.0f && carSlow(w.held)) { w.held = -1; if (gWalkTest) gWalkStat.thru++; }      // машина так и стоит - протискивается мимо
        if (w.held >= 0) {
            w.stand = true; x = cx0; z = cz0; ang = std::atan2(g->tx * (float)w.fwd, g->tz * (float)w.fwd);
            if (gWalkTest && g->ctl >= 0) { gWalkStat.steps++; if (crossCars(*g, t) == 0) gWalkStat.late++; }
            return;
        }
    }
    w.s += w.fwd * (onX ? std::max(w.speed, w.cs) : w.speed) * dt;
    if (gWalkTest && onX && g->ctl >= 0) { gWalkStat.steps++; if (crossCars(*g, t) == 0) gWalkStat.late++; }
    if (w.s < 0 || w.s > g->len) {                  // конец дорожки: продолжение выбирается случайно, назад - только из тупика
        const int node = w.s < 0 ? g->a : g->b; const std::vector<int>& adj = gAdj[(size_t)node]; int pick = w.seg;
        float wsum = 0;                             // шаг 5.80: выбор среди остальных дорожек узла; через улицу идут реже, чем вдоль неё
        for (int a : adj) if (a != w.seg) wsum += gSeg[(size_t)a].ctl > -2 ? 0.6f : 1.0f;
        if (wsum > 0) { float r = rnd() * wsum; for (int a : adj) if (a != w.seg) { pick = a; r -= gSeg[(size_t)a].ctl > -2 ? 0.6f : 1.0f; if (r <= 0) break; } }
        const float sc = std::clamp(w.s, 0.0f, g->len), px = g->x0 + g->tx * sc + g->tz * w.off, pz = g->z0 + g->tz * sc - g->tx * w.off;
        if (gWalkTest && onX) gWalkStat.done++;
        if (gWalkTest) gWalkStat.ends++;
        if (gSeg[(size_t)pick].ctl > -2) {          // дальше - переход (или назад по тому же переходу из тупика): встать у края и ждать
            w.want = pick; w.wnode = node; w.wait = 0; w.stand = true;
            w.s = onX ? sc : std::clamp(sc - (float)w.fwd * 0.45f * (float)(w.look % 4u), 0.0f, g->len);       // ждущие стоят не в одной точке и не на мостовой
        }
        else if (pick == w.seg) { w.fwd = -w.fwd; w.s = sc; if (gWalkTest) gWalkStat.back++; }      // тупик: разворот
        else enterSeg(w, pick, node, px, pz);
        g = &gSeg[(size_t)w.seg];
    }
    const float lat = w.stand || g->ctl > -2 ? 0.0f : std::clamp(sideTarget(*g, w) - w.off, -0.45f * dt, 0.45f * dt); w.off += lat;      // через дорогу - прямо
    x = g->x0 + g->tx * w.s + g->tz * w.off; z = g->z0 + g->tz * w.s - g->tx * w.off;
    const float vx = g->tx * w.fwd * w.speed + g->tz * (lat / std::max(dt, 1e-4f)), vz = g->tz * w.fwd * w.speed - g->tx * (lat / std::max(dt, 1e-4f));
    ang = std::atan2(vx, vz);
}
void initWalkers(size_t n) {
    gWalkers.assign(n, Walker()); unsigned k = 0;
    for (Walker& w : gWalkers) {
        w.sex = rnd() < 0.52f ? 1 : 0; w.look = 61000u + 41u * ++k; w.old = rnd() < 0.12f; w.u = rnd();
        w.speed = (w.old ? 0.95f : 1.25f) * (0.85f + 0.3f * rnd()); placeWalker(w);
    }
}
std::vector<Wall> gWalls;
// шаг 5.71: дороги и тротуары. Ограждение у бортового камня - отрезок-преграда (строка L); высота пола под ногами - из клеток 0,5 м
// (файл строки F: 0 - прежняя мостовая, иначе сантиметры: асфальт 6, тротуар 20). Между клетками высота меняется плавно - это и есть шаг на бордюр.
struct Line { float x0, z0, x1, z1; };
std::vector<Line> gLines;
struct BrEnd { float ax, az, tx, tz, s1, half; };      // шаг 5.83: ось моста и дальний конец полотна (строка BE) - за него хода нет
std::vector<BrEnd> gBrEnd;
struct VBr { float ax, az, tx, tz, wa, s1, half; };      // шаг 5.84: мост «только вид» (строка VB): ось, место берега на оси, конец полотна, полуширина
std::vector<VBr> gVBr;
std::vector<unsigned char> gFloor; int gFw = 0, gFh = 0; float gFx = 0, gFz = 0, gFc = 0.5f;
void loadFloor(const std::string& path) {
    std::vector<unsigned char> d; gFloor.clear(); gFw = gFh = 0;
    if (!plat::readBytes(path, d) || d.size() < 24 || std::memcmp(d.data(), "CQF1", 4) != 0) return;
    int w = 0, h = 0; float v[3] = {0, 0, 0.5f}; std::memcpy(&w, &d[4], 4); std::memcpy(&h, &d[8], 4); std::memcpy(v, &d[12], 12);
    if (w <= 0 || h <= 0 || w > 12000 || h > 8192 || v[2] <= 0.0f) return;
    std::vector<unsigned char> g; g.reserve((size_t)w * (size_t)h);
    for (size_t o = 24; o + 3 <= d.size() && g.size() < (size_t)w * (size_t)h; o += 3) g.insert(g.end(), (size_t)d[o] | ((size_t)d[o + 1] << 8), d[o + 2]);
    if (g.size() != (size_t)w * (size_t)h) return;
    gFloor.swap(g); gFw = w; gFh = h; gFx = v[0]; gFz = v[1]; gFc = v[2];
}
std::vector<Circ> gCirc;
std::vector<Mdl> gMdl;
float gPlay[4] = {-230, -230, 230, 230};
struct Parked { float x, z, yaw; };                       // шаг 5.78: машина на стоянке (строка PK карты); модель и цвет - по номеру машины
std::vector<Parked> gParked; std::vector<int> gCarTypes;
// шаг 5.79: машины едут по дорогам, светофоры переключаются. Дорога (строка R карты) - кусок улицы между перекрёстками: ломаная p (x, z),
// узлы a и b, для каждого конца - расстояние от узла до стоп-линии, светофор и его группа (-1 - светофора нет); xs - переходы со светофором
// посреди дороги (место от конца a, светофор). Светофор (SC): перекрёсток - круг 60 с, две группы плеч по очереди; переход - круг 50 с.
// Огни (SV - для машин, SP - для пешеходов): в моделях города все линзы тёмные, горящую рисует игра поверх.
struct Cross { float s; int other; float so, back; };          // место, где эту дорогу пересекает другая без общего узла (в жизни - эстакада): здесь уступают
struct ZoneX { float first, second; int xi; bool operator<(const ZoneX& o) const { return first < o.first; } };      // шаг 5.82: отрезок дороги под «зеброй» и номер перехода в gSeg
struct RoadE { int a = 0, b = 0, one = 0, lanes = 1, cls = 0, lane0 = 0; float w = 4.2f, len = 0, gap[2] = {2.5f, 2.5f}, hold[2] = {2.5f, 2.5f}; float stop[2] = {0, 0}; int ctl[2] = {-1, -1}, grp[2] = {0, 0}, exits[2] = {0, 0};
               std::vector<float> p, cum; std::vector<std::pair<float, int>> xs; std::vector<Cross> cx; std::vector<ZoneX> zx[2]; };      // zx (шаг 5.82) - где дорогу пересекают переходы прохожих
struct SigC { int kind = 0; float off = 0; };
struct Head { float x = 0, y = 0, z = 0, yaw = 0, fx = 0, fz = 1; int ctl = -1, grp = 0; };
struct MCar { int road = -1, dir = 1, type = -1, next = -1, ndir = 1, lane = 0, nlane = 0, blk = -1, node = -1, lastNode = -1, vctl = -1, vgrp = 0; bool pass = false; float d = 0, v = 0, vmax = 10, hl = 2.2f, x = 0, z = 0, yaw = 0, spin = 0, off = 0, stuck = 0, free = 0, vturn = 99;
              bool turn = false; float bx[3] = {0, 0, 0}, bz[3] = {0, 0, 0}, bl = 1, bu = 0; };
std::vector<RoadE> gRoads; std::vector<SigC> gSig; std::vector<Head> gHeadV, gHeadP; std::vector<std::vector<int>> gRAdj; std::vector<float> gNodeR; std::vector<int> gClu; const float SHORT_LINK = 20.0f; float gRoadW = -1;
int laneCount(const RoadE& r); float laneOff(const RoadE& r, int lane);
std::vector<int> gXIdx; std::vector<MCar> gCars; std::vector<V2> gWalkNear, gWalkX; std::vector<int> gWalkXBy; size_t gWalkActive = 0; float gRoadLen = 0;      // gWalkX (шаг 5.80) - прохожие, идущие через дорогу: их машины пропускают заранее
struct CarStat { long samples = 0, off = 0, overlap = 0, red = 0, lines = 0, turns = 0, gone = 0, placed = 0, commit = 0, held = 0, jam = 0, hit = 0, zeb = 0, zebWalk = 0, keep = 0; double vsum = 0; float stuckMax = 0; } gCarStat;      // для --cqtest
struct TestPt { std::string tag; float x, z; int blocked; float y0, y1; };      // шаг 5.78: точки проверки монастыря (строки Q и QW карты) - при перестройке двора код менять не нужно
std::vector<TestPt> gTestPts; std::vector<Vector2> gTestWalk;
struct Incense { float bx = 0, bz = 0, gx = 0, gz = 0; bool ok = false; } gInc;      // шаг 5.77: монастырь 罗汉寺 - курильница во дворе и ворота (строка I карты)
std::vector<V2> gExits; float gArrYaw = 0; std::string gPrompt; int gFly = 0;      // шаг 5.72: остановки автобуса в аэропорт (мир)
float gStart[4] = {-24, 40, 0, 0};
bool gOk = false;
const float ROT = 26.0f * 3.14159265f / 180.0f;         // лестницы площадки смотрят вдоль улиц
const float STAIR_HALF = 17.0f * 3.14159265f / 180.0f;
const float STAIR_OUT = PLAT_R + 8 * 0.30f;             // внешний край нижней ступени

bool inPoly(const Wall& w, float x, float z) {
    bool c = false; const size_t n = w.p.size() / 2;
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const float xi = w.p[i * 2], zi = w.p[i * 2 + 1], xj = w.p[j * 2], zj = w.p[j * 2 + 1];
        if ((zi > z) != (zj > z) && x < xi + (z - zi) * (xj - xi) / (zj - zi)) c = !c;
    }
    return c;
}
float segDist2(float x, float z, float ax, float az, float bx, float bz) {
    const float dx = bx - ax, dz = bz - az, l2 = dx * dx + dz * dz;
    float t = l2 > 1e-9f ? ((x - ax) * dx + (z - az) * dz) / l2 : 0.0f; t = std::clamp(t, 0.0f, 1.0f);
    const float px = ax + dx * t - x, pz = az + dz * t - z; return px * px + pz * pz;
}
// угол от оси ближайшей лестницы площадки (0 - по оси)
float stairOff(float lx, float lz) {
    float a = std::atan2(lz, lx) - ROT; const float q = 1.5707963f;
    a = std::fmod(a, q); if (a < 0) a += q;
    return std::min(a, q - a);
}
}

bool ok() { return gOk; }

bool load(const std::string& assets) {
    gInc = Incense{}; gRoads.clear(); gRoadW = -1; gSig.clear(); gHeadV.clear(); gHeadP.clear(); gRAdj.clear(); gNodeR.clear(); gClu.clear(); gCars.clear(); gWalkNear.clear(); gWalkX.clear(); gWalkXBy.clear(); gRoadLen = 0; gParked.clear(); gTestPts.clear(); gTestWalk.clear(); gWalls.clear(); gCirc.clear(); gMdl.clear(); gProps.clear(); gSeg.clear(); gNode.clear(); gAdj.clear(); gWalkers.clear(); gSegLen = 0; gOk = false; gLines.clear(); gFloor.clear(); gFw = gFh = 0; gExits.clear(); gCab = CableK{}; gRide = -1;
    std::string text;
    if (!plat::readText((assets + "chongqing.txt").c_str(), text)) return false;
    std::istringstream f(text); std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line); std::string k; ss >> k;
        if (k == "M" || k == "G") { Mdl m; ss >> m.name >> m.x >> m.z; if (k == "G") ss >> m.far; if (!m.name.empty()) gMdl.push_back(m); }
        else if (k == "P") {
            int n = 0; ss >> n; Wall w; w.x0 = w.z0 = 1e9f; w.x1 = w.z1 = -1e9f;
            for (int i = 0; i < n; i++) { float x = 0, z = 0; ss >> x >> z; w.p.push_back(x); w.p.push_back(z); w.x0 = std::min(w.x0, x); w.x1 = std::max(w.x1, x); w.z0 = std::min(w.z0, z); w.z1 = std::max(w.z1, z); }
            if (n >= 3 && ss) gWalls.push_back(w);
        }
        else if (k == "T") { Prop p{"", 0, 0, 0, 1}; ss >> p.kind >> p.x >> p.z >> p.ang >> p.sc; if (!p.kind.empty()) gProps.push_back(p); }
        else if (k == "W" || k == "WX") {           // шаг 5.69: дорожка прохожих; шаг 5.80: WX - переход через улицу (светофор и группа, -1 - без светофора)
            Seg g{}; ss >> g.x0 >> g.z0 >> g.x1 >> g.z1 >> g.wl >> g.wr; g.len = std::hypot(g.x1 - g.x0, g.z1 - g.z0); g.ctl = -2; g.grp = 0;
            if (k == "WX") { ss >> g.ctl >> g.grp; if (!ss) { g.ctl = -1; g.grp = 0; } }
            if (g.len > 1.0f) { g.tx = (g.x1 - g.x0) / g.len; g.tz = (g.z1 - g.z0) / g.len; g.a = nodeAt(g.x0, g.z0); g.b = nodeAt(g.x1, g.z1); gAdj[(size_t)g.a].push_back((int)gSeg.size()); gAdj[(size_t)g.b].push_back((int)gSeg.size()); gSegLen += g.len; gSeg.push_back(g); }
        }
        else if (k == "C") { Circ c{0, 0, 0}; ss >> c.x >> c.z >> c.r; if (c.r > 0) gCirc.push_back(c); }
        else if (k == "L") { Line l{0, 0, 0, 0}; ss >> l.x0 >> l.z0 >> l.x1 >> l.z1; if (ss) gLines.push_back(l); }
        else if (k == "F") { std::string fn; ss >> fn; if (!fn.empty()) loadFloor(assets + fn); }
        else if (k == "X") {                        // шаг 5.72: остановка автобуса в аэропорт; у первой - куда смотрит приехавший
            float x = 0, z = 0, lx = 0, lz = 0; ss >> x >> z >> lx >> lz;
            if (gExits.empty()) gArrYaw = std::atan2(lx - x, -(lz - z));
            gExits.push_back({CX + x, CZ + z});
        }
        else if (k == "K") { ss >> gCab.ax >> gCab.az >> gCab.ay >> gCab.bx >> gCab.bz >> gCab.by >> gCab.sag >> gCab.off >> gCab.floor >> gCab.ex >> gCab.ez; gCab.ok = (bool)ss; }      // шаг 5.75: канатная дорога
        else if (k == "PK") { Parked c{0, 0, 0}; ss >> c.x >> c.z >> c.yaw; if (ss) gParked.push_back(c); }
        else if (k == "R") {                        // шаг 5.79: дорога для машин (номер дороги - по порядку строк, на него ссылается RX)
            RoadE r; int n = 0; ss >> r.a >> r.b >> r.one >> r.lanes >> r.w >> r.cls >> r.stop[0] >> r.ctl[0] >> r.grp[0] >> r.stop[1] >> r.ctl[1] >> r.grp[1] >> n;
            for (int i = 0; i < n; i++) { float x = 0, z = 0; ss >> x >> z; r.p.push_back(x); r.p.push_back(z); }
            if (!ss || n < 2) { r.p.assign({0, 0, 0, 0}); r.one = 1; }
            r.cum.push_back(0);
            for (size_t i = 1; i * 2 < r.p.size(); i++) r.cum.push_back(r.cum.back() + std::hypot(r.p[i * 2] - r.p[i * 2 - 2], r.p[i * 2 + 1] - r.p[i * 2 - 1]));
            r.len = r.cum.back(); r.lanes = std::max(1, r.lanes); gRoads.push_back(r);
        }
        else if (k == "RX") { int r = -1, c = -1; float at = 0; ss >> r >> at >> c; if (ss && r >= 0 && r < (int)gRoads.size()) gRoads[(size_t)r].xs.push_back({at, c}); }
        else if (k == "SC") { SigC c; ss >> c.kind >> c.off; gSig.push_back(c); }
        else if (k == "SV" || k == "SP") {
            Head h; ss >> h.x >> h.y >> h.z >> h.fx >> h.fz >> h.ctl >> h.grp; h.yaw = std::atan2(h.fx, h.fz); h.x += h.fx * 0.02f; h.z += h.fz * 0.02f;
            if (ss) (k == "SV" ? gHeadV : gHeadP).push_back(h);
        }
        else if (k == "Q") { TestPt t{"", 0, 0, 0, 0, 0}; ss >> t.tag >> t.x >> t.z >> t.blocked >> t.y0 >> t.y1; if (ss) gTestPts.push_back(t); }
        else if (k == "QW") { float x, z; while (ss >> x >> z) gTestWalk.push_back({x, z}); }
        else if (k == "I") { ss >> gInc.bx >> gInc.bz >> gInc.gx >> gInc.gz; gInc.ok = (bool)ss; }      // шаг 5.77: курильница и ворота монастыря
        else if (k == "VB") { VBr b{0, 0, 0, 0, 0, 0, 0}; ss >> b.ax >> b.az >> b.tx >> b.tz >> b.wa >> b.s1 >> b.half; if (ss) gVBr.push_back(b); }
        else if (k == "BE") { BrEnd b{0, 0, 0, 0, 0, 0}; ss >> b.ax >> b.az >> b.tx >> b.tz >> b.s1 >> b.half; if (ss) gBrEnd.push_back(b); }
        else if (k == "PLAY") ss >> gPlay[0] >> gPlay[1] >> gPlay[2] >> gPlay[3];
        else if (k == "START") ss >> gStart[0] >> gStart[1] >> gStart[2] >> gStart[3];
    }
    // шаг 5.79: граф дорог. gRAdj[узел] - концы дорог в узле (дорога * 2 + конец); exits - сколько есть продолжений с этого конца;
    // gNodeR - где у перекрёстка без светофора кончается дорога и начинается поворот
    int nn = 0; for (const RoadE& r : gRoads) nn = std::max(nn, std::max(r.a, r.b) + 1);
    gRAdj.assign((size_t)nn, {}); gNodeR.assign((size_t)nn, 1.5f); gClu.resize((size_t)nn);
    for (int n = 0; n < nn; n++) gClu[(size_t)n] = n;                       // узлы, связанные короткой перемычкой, - один сложный перекрёсток
    for (int it = 0; it < 8; it++) for (const RoadE& r : gRoads) if (r.len >= 0.5f && r.len < SHORT_LINK) { const int m = std::min(gClu[(size_t)r.a], gClu[(size_t)r.b]); gClu[(size_t)r.a] = gClu[(size_t)r.b] = m; }
    for (size_t i = 0; i < gRoads.size(); i++) { const RoadE& r = gRoads[i]; if (r.len < 0.5f) continue; gRAdj[(size_t)r.a].push_back((int)i * 2); gRAdj[(size_t)r.b].push_back((int)i * 2 + 1); gRoadLen += r.len; }
    for (size_t n = 0; n < gRAdj.size(); n++) if (gRAdj[n].size() >= 3) { float w = 0; for (int e : gRAdj[n]) w = std::max(w, gRoads[(size_t)(e / 2)].w); gNodeR[n] = w * 0.5f + 0.5f; }
    for (size_t i = 0; i < gRoads.size(); i++) for (int e = 0; e < 2; e++) {
        RoadE& r = gRoads[i]; int cnt = 0;
        for (int o : gRAdj[(size_t)(e ? r.b : r.a)]) { if (o / 2 == (int)i) continue; if (gRoads[(size_t)(o / 2)].one && (o & 1)) continue; cnt++; }
        r.exits[e] = cnt;
    }
    // gap - где у конца дороги начинается дуга поворота (полуширина самой широкой улицы узла); hold - где машина ждёт, пока перекрёсток занят:
    // если соседнее плечо отходит под острым углом - там, где проезжие части двух плеч расходятся совсем (иначе машины на них стоят друг в друге)
    auto armDir = [&](const RoadE& r, int e) { const size_t n = r.p.size() / 2; const float nx = e ? r.p[n * 2 - 2] : r.p[0], nz = e ? r.p[n * 2 - 1] : r.p[1]; V2 t; const float q = std::min(r.len, 12.0f);
                                               const float sa = e ? r.len - q : q; const size_t m = r.cum.size(); size_t i = 1; while (i + 1 < m && r.cum[i] < sa) i++;
                                               const float l = std::max(1e-4f, r.cum[i] - r.cum[i - 1]), u = (sa - r.cum[i - 1]) / l, px = r.p[i * 2 - 2] + (r.p[i * 2] - r.p[i * 2 - 2]) * u, pz = r.p[i * 2 - 1] + (r.p[i * 2 + 1] - r.p[i * 2 - 1]) * u;
                                               const float dl = std::max(1e-4f, std::hypot(px - nx, pz - nz)); t = {(px - nx) / dl, (pz - nz) / dl}; return t; };
    for (size_t i = 0; i < gRoads.size(); i++) for (int e = 0; e < 2; e++) {
        RoadE& r = gRoads[i]; if (r.len < 0.5f) continue;
        const int node = e ? r.b : r.a; float g = std::max(2.5f, gNodeR[(size_t)node]), h = 0; const V2 d0 = armDir(r, e);
        for (int o : gRAdj[(size_t)node]) {
            if (o / 2 == (int)i) continue;
            const RoadE& q = gRoads[(size_t)(o / 2)]; const V2 d1 = armDir(q, o & 1); const float cs = d0.x * d1.x + d0.z * d1.z;
            if (cs > 0.5f) h = std::max(h, std::min(30.0f, (r.w + q.w) / (4.0f * std::sqrt(std::max(0.004f, (1.0f - cs) * 0.5f)))));
        }
        if (r.ctl[e] >= 0 && r.stop[e] > 3.5f) g = std::min(g, std::max(2.5f, r.stop[e] - 1.0f));      // дуга начинается за стоп-линией
        r.gap[e] = std::min(g, r.len * 0.45f); r.hold[e] = std::min(std::max(r.gap[e], h), std::max(r.gap[e], r.len * 0.6f));
    }
    // шаг 5.82: zx - отрезки дороги (вдоль оси, от конца a), занятые переходами прохожих: на них машина не останавливается
    gXIdx.clear(); for (size_t i = 0; i < gSeg.size(); i++) if (gSeg[i].ctl > -2) gXIdx.push_back((int)i);
    for (RoadE& r : gRoads) {                               // zx[0] - для едущих от a к b, zx[1] - навстречу; считается по линиям полос, а не по оси
        r.zx[0].clear(); r.zx[1].clear(); if (r.len < 0.5f) continue;
        for (int di = 0; di < 2; di++) {
            if (di == 1 && r.one) continue;
            for (int xi : gXIdx) {
                const Seg& g = gSeg[(size_t)xi]; std::vector<std::pair<float, float>> hit;
                for (int ln = 0; ln < laneCount(r); ln++) {
                    const float lat = (di ? -1.0f : 1.0f) * laneOff(r, ln);
                    for (size_t i = 1; i * 2 < r.p.size(); i++) {
                        const float ux = r.p[i * 2] - r.p[i * 2 - 2], uz = r.p[i * 2 + 1] - r.p[i * 2 - 1], l = std::hypot(ux, uz); if (l < 1e-3f) continue;
                        const float ax = r.p[i * 2 - 2] - uz / l * lat, az = r.p[i * 2 - 1] + ux / l * lat;
                        const float den = ux * g.tz - uz * g.tx; if (std::fabs(den) < 0.25f * l) continue;       // переход почти вдоль дороги - не пересечение
                        const float wx = g.x0 - ax, wz = g.z0 - az, tt = (wx * g.tz - wz * g.tx) / den, sg = (wx * uz - wz * ux) / den;
                        if (tt < -0.5f / l || tt > 1 + 0.5f / l || sg < 0 || sg > g.len) continue;
                        const float sn = std::fabs(den) / l, at = r.cum[i - 1] + tt * l;
                        hit.push_back({at, std::min(4.0f, ((g.wl + g.wr) * 0.5f + 0.2f) / sn)});
                    }
                }
                std::sort(hit.begin(), hit.end());              // петля может пересечь один и тот же переход дважды: точки дальше 8 м друг от друга - разные зоны
                for (size_t h = 0; h < hit.size();) {
                    size_t e = h; float he = hit[h].second; while (e + 1 < hit.size() && hit[e + 1].first - hit[e].first < 8.0f) { e++; he = std::max(he, hit[e].second); }
                    r.zx[di].push_back({std::max(0.0f, hit[h].first - he), std::min(r.len, hit[e].first + he), xi}); h = e + 1;
                }
            }
            auto& z = r.zx[di]; std::sort(z.begin(), z.end());
            for (size_t i = 0; i + 1 < z.size();) { if (z[i + 1].first <= z[i].second + 0.5f) { z[i].second = std::max(z[i].second, z[i + 1].second); z.erase(z.begin() + (long)i + 1); } else i++; }
        }
    }
    // левые полосы односторонней улицы, которые лежат на проезжей части встречной (две половины проспекта в OSM бывают ближе своих ширин), не используются
    for (size_t i = 0; i < gRoads.size(); i++) {
        RoadE& r = gRoads[i]; if (!r.one || r.lanes < 2 || r.len < 12.0f) continue;
        for (int lane = 0; lane + 1 < r.lanes; lane++) {
            const float off = ((float)lane + 0.5f) * (r.w / (float)r.lanes) - r.w * 0.5f; int pts = 0, bad = 0;
            for (float sa = 4.0f; sa < r.len - 4.0f; sa += 4.0f) {
                const size_t m = r.cum.size(); size_t k = 1; while (k + 1 < m && r.cum[k] < sa) k++;
                const float l = std::max(1e-4f, r.cum[k] - r.cum[k - 1]), u = (sa - r.cum[k - 1]) / l, tx = (r.p[k * 2] - r.p[k * 2 - 2]) / l, tz = (r.p[k * 2 + 1] - r.p[k * 2 - 1]) / l;
                const float px = r.p[k * 2 - 2] + tx * l * u - tz * off, pz = r.p[k * 2 - 1] + tz * l * u + tx * off; bool hit = false;
                for (size_t j = 0; j < gRoads.size() && !hit; j++) {
                    const RoadE& q = gRoads[j]; if (j == i || q.len < 0.5f || q.a == r.a || q.a == r.b || q.b == r.a || q.b == r.b) continue;      // соседи по узлу сходятся законно
                    for (size_t c = 1; c * 2 < q.p.size() && !hit; c++) {
                        const float ax = q.p[c * 2 - 2], az = q.p[c * 2 - 1], bx = q.p[c * 2], bz = q.p[c * 2 + 1], ql = std::max(1e-4f, std::hypot(bx - ax, bz - az));
                        if (q.one && ((bx - ax) * tx + (bz - az) * tz) / ql > -0.3f) continue;       // попутная - не мешает
                        const float lim = q.w * 0.5f + 0.6f; if (segDist2(px, pz, ax, az, bx, bz) < lim * lim) hit = true;
                    }
                }
                pts++; if (hit) bad++;
            }
            if (pts > 0 && (bad >= 3 || bad * 6 > pts)) r.lane0 = lane + 1; else break;
        }
    }
    // пересечения дорог без общего узла (эстакады и развязки, которые в игре лежат на земле): уступает дорога классом ниже (при равных - с большим номером)
    for (size_t i = 0; i < gRoads.size(); i++) for (size_t j = i + 1; j < gRoads.size(); j++) {
        RoadE& A = gRoads[i]; RoadE& B = gRoads[j];
        if (A.len < 0.5f || B.len < 0.5f || A.a == B.a || A.a == B.b || A.b == B.a || A.b == B.b) continue;
        float ax0 = 1e9f, ax1 = -1e9f, az0 = 1e9f, az1 = -1e9f, bx0 = 1e9f, bx1 = -1e9f, bz0 = 1e9f, bz1 = -1e9f;
        for (size_t k = 0; k * 2 < A.p.size(); k++) { ax0 = std::min(ax0, A.p[k * 2]); ax1 = std::max(ax1, A.p[k * 2]); az0 = std::min(az0, A.p[k * 2 + 1]); az1 = std::max(az1, A.p[k * 2 + 1]); }
        for (size_t k = 0; k * 2 < B.p.size(); k++) { bx0 = std::min(bx0, B.p[k * 2]); bx1 = std::max(bx1, B.p[k * 2]); bz0 = std::min(bz0, B.p[k * 2 + 1]); bz1 = std::max(bz1, B.p[k * 2 + 1]); }
        if (ax0 > bx1 || bx0 > ax1 || az0 > bz1 || bz0 > az1) continue;
        for (size_t k = 1; k * 2 < A.p.size(); k++) for (size_t m = 1; m * 2 < B.p.size(); m++) {
            const float x1 = A.p[k * 2 - 2], z1 = A.p[k * 2 - 1], x2 = A.p[k * 2], z2 = A.p[k * 2 + 1], x3 = B.p[m * 2 - 2], z3 = B.p[m * 2 - 1], x4 = B.p[m * 2], z4 = B.p[m * 2 + 1];
            const float den = (x2 - x1) * (z4 - z3) - (z2 - z1) * (x4 - x3); if (std::fabs(den) < 1e-6f) continue;
            const float ua = ((x3 - x1) * (z4 - z3) - (z3 - z1) * (x4 - x3)) / den, ub = ((x3 - x1) * (z2 - z1) - (z3 - z1) * (x2 - x1)) / den;
            if (ua < 0 || ua > 1 || ub < 0 || ub > 1) continue;
            const float sa = A.cum[k - 1] + ua * (A.cum[k] - A.cum[k - 1]), sb = B.cum[m - 1] + ub * (B.cum[m] - B.cum[m - 1]);
            const float sn = std::max(0.35f, std::fabs(den) / std::max(1e-4f, std::hypot(x2 - x1, z2 - z1) * std::hypot(x4 - x3, z4 - z3)));      // синус угла пересечения
            auto nearEnd = [](const RoadE& r, float q) { return q < 14.0f || (!r.one && q > r.len - 14.0f); };      // сразу за перекрёстком уступить негде
            const bool aYields = nearEnd(A, sa) != nearEnd(B, sb) ? nearEnd(B, sb) : A.cls < B.cls;
            if (aYields) A.cx.push_back({sa, (int)j, sb, (B.w * 0.5f + 1.5f) / sn + 1.0f}); else B.cx.push_back({sb, (int)i, sa, (A.w * 0.5f + 1.5f) / sn + 1.0f});
        }
    }
    gOk = !gMdl.empty();
    return gOk;
}

void addModels() {
    if (!gOk) return;
    int n = 0;
    for (const Mdl& m : gMdl) if (mdl::addFar(m.name.c_str(), CX + m.x, 0.0f, CZ + m.z, 0.0f)) { n++; if (m.far > 0) mdl::limitFar(m.name.c_str(), m.far); }
    // шаг 5.68: на улицах Чунцина растут фикусы; в игре пока стоит самое похожее на них дерево с круглой кроной
    int np = 0;
    for (const Prop& p : gProps) {
        const char* name = p.kind == "tree" ? "tree_c" : p.kind == "bench" ? "bench" : p.kind == "bin" ? "bin_street" : p.kind.c_str();      // шаг 5.78: иначе - имя модели игры (куст, бамбук)
        if (name && !mdl::has(name)) name = p.kind == "tree" ? "tree_a" : nullptr;
        if (!name || !mdl::has(name)) continue;
        mdl::add(name, CX + p.x, CZ + p.z, p.kind == "bench" ? p.ang - 1.5707963f : p.ang, p.sc);
        np++;
    }
    std::printf("Чунцин: моделей %d из %d, деревьев, скамеек и урн %d из %d\n", n, (int)gMdl.size(), np, (int)gProps.size());
}

float floorY(float x, float z) {
    const float lx = x - CX, lz = z - CZ, r = std::hypot(lx, lz);
    if (r <= PLAT_R) return PLAT_H;
    if (r < STAIR_OUT && stairOff(lx, lz) < STAIR_HALF) return PLAT_H * (STAIR_OUT - r) / (STAIR_OUT - PLAT_R);
    const float base = r < 36.0f ? 0.10f : 0.08f;
    if (gFw > 0 && r > 36.0f) {                         // шаг 5.71: асфальт ниже мостовой, тротуар выше
        const float fx = (lx - gFx) / gFc - 0.5f, fz = (lz - gFz) / gFc - 0.5f; const int i = (int)std::floor(fx), j = (int)std::floor(fz);
        if (i >= 0 && j >= 0 && i + 1 < gFw && j + 1 < gFh) {
            const float u = fx - (float)i, v = fz - (float)j;
            auto H = [&](int a, int b) { const unsigned char c = gFloor[(size_t)b * (size_t)gFw + (size_t)a]; return c ? (float)c * 0.01f : base; };
            return (H(i, j) * (1 - u) + H(i + 1, j) * u) * (1 - v) + (H(i, j + 1) * (1 - u) + H(i + 1, j + 1) * u) * v;
        }
    }
    return base;
}

bool blocked(float x, float z, float r) {
    const float lx = x - CX, lz = z - CZ;
    if (lx < gPlay[0] || lx > gPlay[2] || lz < gPlay[1] || lz > gPlay[3]) return true;
    const float rr = std::hypot(lx, lz);
    if (rr < 13.0f + r) {                               // площадка: подняться можно только по четырём лестницам
        const float off = stairOff(lx, lz), free = STAIR_HALF - (0.55f + r) / std::max(rr, 4.0f);
        if (rr > PLAT_R - 0.35f - r && off > free) return true;
    }
    for (const Circ& c : gCirc) { const float dx = lx - c.x, dz = lz - c.z, d = c.r + r; if (dx * dx + dz * dz < d * d) return true; }
    for (const Line& l : gLines) {                      // шаг 5.71: ограждения вдоль дороги
        if (lx < std::min(l.x0, l.x1) - r - 0.1f || lx > std::max(l.x0, l.x1) + r + 0.1f || lz < std::min(l.z0, l.z1) - r - 0.1f || lz > std::max(l.z0, l.z1) + r + 0.1f) continue;
        if (segDist2(lx, lz, l.x0, l.z0, l.x1, l.z1) < (r + 0.06f) * (r + 0.06f)) return true;
    }
    for (const Wall& w : gWalls) {
        if (lx < w.x0 - r || lx > w.x1 + r || lz < w.z0 - r || lz > w.z1 + r) continue;
        if (inPoly(w, lx, lz)) return true;
        const size_t n = w.p.size() / 2;
        for (size_t i = 0, j = n - 1; i < n; j = i++)
            if (segDist2(lx, lz, w.p[j * 2], w.p[j * 2 + 1], w.p[i * 2], w.p[i * 2 + 1]) < r * r) return true;
    }
    return false;
}

void walk(float ox, float oz, float& x, float& z, float r) {
    if (!gOk || !blocked(x, z, r)) return;
    if (!blocked(x, oz, r)) { z = oz; return; }
    if (!blocked(ox, z, r)) { x = ox; return; }
    if (!blocked(ox, oz, r)) { x = ox; z = oz; }       // если уже стоим в стене (после перемещения) - не держим
}

void start(float& x, float& z, float& yaw) {
    x = CX + gStart[0]; z = CZ + gStart[1];
    yaw = std::atan2(gStart[2] - gStart[0], -(gStart[3] - gStart[1]));
}

// ---------------------------------------------------------------- шаг 5.75: канатная дорога 长江索道
// Цикл: стоянка (кабина 0 у причала A, кабина 1 у B) - ход - стоянка (наоборот) - ход. Игрок садится в ту кабину, что стоит у A,
// едет до B, стоит там и возвращается; у A его высаживает на тротуар у входа.
namespace {
const float CAB_V = 11.0f, CAB_DWELL = 16.0f, CAB_EYE = 1.62f, CAB_WAIT = 20.0f;
float cabMove() { return std::hypot(gCab.bx - gCab.ax, gCab.bz - gCab.az) / CAB_V * 1.25f; }      // время хода (с разгоном и торможением)
float cabU0(float t) {                                    // где кабина 0: 0 - причал A, 1 - причал B
    const float T = cabMove(), D = CAB_DWELL; t = std::fmod(t, 2.0f * (T + D));
    if (t < D) return 0.0f;
    if (t < D + T) { const float x = (t - D) / T; return x * x * (3.0f - 2.0f * x); }
    if (t < 2.0f * D + T) return 1.0f;
    const float x = (t - 2.0f * D - T) / T; return 1.0f - x * x * (3.0f - 2.0f * x);
}
Vector3 cabPos(int k, float u) {                          // точка каната (мир) для кабины k
    const float dx = gCab.bx - gCab.ax, dz = gCab.bz - gCab.az, L = std::max(1.0f, std::hypot(dx, dz)), o = k == 0 ? -gCab.off : gCab.off;
    return {CX + gCab.ax + dx * u - dz / L * o, gCab.ay + (gCab.by - gCab.ay) * u - 4.0f * gCab.sag * u * (1.0f - u), CZ + gCab.az + dz * u + dx / L * o};
}
int cabAtA(float t, float& wait) {                        // какая кабина стоит у A (-1 - никакая; wait - сколько ждать)
    const float T = cabMove(), D = CAB_DWELL, c = std::fmod(t, 2.0f * (T + D));
    if (c < D) { wait = 0; return 0; }
    if (c >= D + T && c < 2.0f * D + T) { wait = 0; return 1; }
    wait = c < D + T ? D + T - c : 2.0f * (T + D) - c; return -1;
}
}
bool riding() { return gRide >= 0; }
bool cable(Shop& shop, Vector3& player, float dt, bool walk, bool act) {
    if (!gOk || !gCab.ok) return false;
    if (!zone(player.x, player.z)) { gRide = -1; return false; }
    if (!gCabHold) gCabT += dt;
    const float u0 = cabU0(gCabT);
    Vector3 c[2] = {cabPos(0, u0), cabPos(1, 1.0f - u0)};
    if (gRide >= 0) {
        if (!walk) { gRide = -1; return false; }
        const float u = gRide == 0 ? u0 : 1.0f - u0;
        if (u > 0.999f) gRideFar = true;
        player = {c[gRide].x, c[gRide].y - gCab.floor + CAB_EYE, c[gRide].z};
        const float left = std::hypot(gCab.bx - gCab.ax, gCab.bz - gCab.az) * (gRideFar ? u : 1.0f - u);
        gPrompt.clear();
        if (gRideFar && u > 0.999f) gRideMsg = "Канатная дорога: южный берег, станция Шансиньцзе. Кабина идёт обратно";
        else gRideMsg = TextFormat(gRideFar ? "Канатная дорога через Янцзы · до станции Синьхуалу %.0f м" : "Канатная дорога через Янцзы · до южного берега %.0f м", left);
        if (gRideFar && u < 0.001f) {                     // вернулись: высадка у входа
            gRide = -1; gRideFar = false; gRideMsg.clear();
            player = {CX + gCab.ex, 1.7f + floorY(CX + gCab.ex, CZ + gCab.ez), CZ + gCab.ez};
            shop.notify("Канатная дорога: вы снова на станции Синьхуалу", 4.0f); snd::play(snd::DOOR_CLOSE, 0.5f);
        }
        return true;
    }
    gRideMsg.clear();
    static bool atGate = false; const bool wasAt = atGate;
    atGate = walk && std::hypot(player.x - CX - gCab.ex, player.z - CZ - gCab.ez) <= 3.6f;
    if (!atGate || !gPrompt.empty()) return false;
    float wait = 0; int k = cabAtA(gCabT, wait);
    if (k < 0 && !wasAt && wait > CAB_WAIT) { gCabT += wait - CAB_WAIT; wait = CAB_WAIT; }      // игрок подошёл ко входу: ждать кабину не дольше CAB_WAIT секунд (кабины в это время далеко над рекой)
    if (k < 0) { gPrompt = TextFormat("канатная дорога через Янцзы: кабина придёт через %.0f с", std::ceil(wait)); return false; }
    gPrompt = TextFormat("канатная дорога через Янцзы: туда и обратно, %d ₽", CABLE_FARE);
    if (!act) return false;
    if (shop.money < CABLE_FARE) { shop.notify(TextFormat("Билет на канатную дорогу стоит %d ₽ — не хватает денег", CABLE_FARE), 5.0f); snd::play(snd::WRONG, 0.5f); return false; }
    shop.money -= CABLE_FARE; snd::play(snd::COIN, 0.6f); snd::play(snd::DOOR_CLOSE, 0.5f);
    {   // кабина отправляется через 4 секунды
        const float T = cabMove(), D = CAB_DWELL, cyc = 2.0f * (T + D), cph = std::fmod(gCabT, cyc), end = k == 0 ? D : 2.0f * D + T;
        if (end - cph > 4.0f) gCabT += end - cph - 4.0f;
    }
    gRide = k; gRideFar = false; gPrompt.clear();
    shop.notify(TextFormat("Канатная дорога: билет туда и обратно −%d ₽. Смотрите по сторонам — мышью", CABLE_FARE), 6.0f);
    const float uu = k == 0 ? cabU0(gCabT) : 1.0f - cabU0(gCabT); const Vector3 q = cabPos(k, uu);
    player = {q.x, q.y - gCab.floor + CAB_EYE, q.z};
    return true;
}
const std::string& rideText() { return gRideMsg; }

// ---------------------------------------------------------------- шаг 5.79: светофоры и машины на дорогах
namespace {
// для машин: 0 - зелёный, 1 - жёлтый, 2 - красный. Перекрёсток: 25 с зелёный, 3 с жёлтый, 2 с красный всем, потом вторая группа.
// Переход: 30 с машинам зелёный, 3 с жёлтый, 17 с красный.
int sigCar(int ctl, int grp, float t) {
    if (ctl < 0 || ctl >= (int)gSig.size()) return 0;
    const SigC& c = gSig[(size_t)ctl];
    if (c.kind == 0) { float u = std::fmod(t + c.off + (grp ? 30.0f : 0.0f), 60.0f); if (u < 0) u += 60.0f; return u < 25.0f ? 0 : u < 28.0f ? 1 : 2; }
    float u = std::fmod(t + c.off, 50.0f); if (u < 0) u += 50.0f; return u < 30.0f ? 0 : u < 33.0f ? 1 : 2;
}
// зелёный человечек: на перекрёстке - пока едет другая группа (без последних трёх секунд), на переходе - 13 с из 17 красных для машин
bool sigWalk(int ctl, int grp, float t) {
    if (ctl < 0 || ctl >= (int)gSig.size()) return true;
    const SigC& c = gSig[(size_t)ctl];
    if (c.kind == 0) { float u = std::fmod(t + c.off + (grp ? 30.0f : 0.0f), 60.0f); if (u < 0) u += 60.0f; return u >= 30.0f && u < 52.0f; }
    float u = std::fmod(t + c.off, 50.0f); if (u < 0) u += 50.0f; return u >= 34.0f && u < 47.0f;
}
// шаг 5.80: прохожие на переходах. crossCars - сигнал машинам той улицы, которую пересекает переход g (0 - зелёный, 2 - красный).
int crossCars(const Seg& g, float t) { return g.ctl < 0 ? 2 : sigCar(g.ctl, gSig[(size_t)std::min((int)gSig.size() - 1, g.ctl)].kind == 0 ? g.grp : 0, t); }
// Выходить можно, если горит зелёный человечек и до зелёного для машин хватит времени дойти (если нужно - быстрым шагом, до 1,9 м/с).
// На переходе без светофора - если рядом нет едущей к нему машины; прождав 10 с, человек идёт (машины его пропустят).
bool crossOk(const Seg& g, float px, float pz, float speed, float t, float waited, float& cs) {
    cs = speed; bool coming = false;
    // путь человека: прямо вдоль перехода, на том же расстоянии от его оси, где он стоит
    const float off = std::clamp((px - g.x0) * g.tz - (pz - g.z0) * g.tx, -g.wl, g.wr), ax = g.x0 + g.tz * off, az = g.z0 - g.tx * off;
    for (const MCar& c : gCars) {                       // машина стоит на его пути или подъезжает
        if (c.road < 0 || std::fabs(c.x - g.x0) > g.len + 40.0f || std::fabs(c.z - g.z0) > g.len + 40.0f) continue;
        const float u = std::clamp((c.x - ax) * g.tx + (c.z - az) * g.tz, 0.0f, g.len), qx = ax + g.tx * u - c.x, qz = az + g.tz * u - c.z, d = std::hypot(qx, qz);
        if (d < c.hl + (c.v < 0.3f ? 0.9f : 2.0f)) return false;
        if (c.v > 1.0f && d < 6.0f + c.v * 2.2f && qx * std::sin(c.yaw) + qz * std::cos(c.yaw) > 0) coming = true;
    }
    if (g.ctl >= 0 && g.ctl < (int)gSig.size()) {
        const SigC& c = gSig[(size_t)g.ctl]; float left = 0;
        if (c.kind == 0) { float u = std::fmod(t + c.off + (g.grp ? 30.0f : 0.0f), 60.0f); if (u < 0) u += 60.0f; if (u >= 30.0f && u < 52.0f) left = 58.0f - u; }
        else { float u = std::fmod(t + c.off, 50.0f); if (u < 0) u += 50.0f; if (u >= 34.0f && u < 47.0f) left = 48.5f - u; }
        if (left <= 0 || g.len > left * 1.9f) return false;
        cs = std::max(speed, g.len / left); return true;
    }
    return !coming || waited > 10.0f;
}
// точка (nx, nz), куда человек шагнёт, - внутри машины, а сам он (x, z) ещё снаружи и не перед её бампером
bool carSlow(int k) { return k >= 0 && k < (int)gCars.size() && gCars[(size_t)k].v < 0.3f; }
int carInWay(float x, float z, float nx, float nz) {
    for (size_t k = 0; k < gCars.size(); k++) {
        const MCar& c = gCars[k];
        if (c.road < 0 || std::fabs(c.x - x) > 7.0f || std::fabs(c.z - z) > 7.0f) continue;
        const float sy = std::sin(c.yaw), cy = std::cos(c.yaw);
        const float f1 = (nx - c.x) * sy + (nz - c.z) * cy, s1 = -(nx - c.x) * cy + (nz - c.z) * sy, f0 = (x - c.x) * sy + (z - c.z) * cy, s0 = -(x - c.x) * cy + (z - c.z) * sy;
        if (std::fabs(f1) < c.hl + 0.1f && std::fabs(s1) < 1.3f && !(std::fabs(f0) < c.hl + 0.1f && std::fabs(s0) < 1.3f) && std::fabs(f0) < c.hl + 0.1f) return (int)k;
    }
    return -1;
}
V2 roadAt(const RoadE& r, float s, V2& t) {               // точка и направление оси на расстоянии s от конца a
    const size_t n = r.cum.size(); size_t i = 1; s = std::clamp(s, 0.0f, r.len);
    while (i + 1 < n && r.cum[i] < s) i++;
    const float x0 = r.p[i * 2 - 2], z0 = r.p[i * 2 - 1], x1 = r.p[i * 2], z1 = r.p[i * 2 + 1], l = std::max(1e-4f, r.cum[i] - r.cum[i - 1]), u = (s - r.cum[i - 1]) / l;
    t = {(x1 - x0) / l, (z1 - z0) / l}; return {x0 + (x1 - x0) * u, z0 + (z1 - z0) * u};
}
// сколько полос у машины в её сторону и где середина полосы вправо от оси (движение правостороннее)
int laneCount(const RoadE& r) { return r.one ? r.lanes - r.lane0 : std::max(1, r.lanes / 2); }
float laneOff(const RoadE& r, int lane) { return r.one ? ((float)(lane + r.lane0) + 0.5f) * (r.w / (float)r.lanes) - r.w * 0.5f : ((float)lane + 0.5f) * (r.w * 0.5f / (float)laneCount(r)); }
// где на дороге кончается прямой ход и начинается дуга поворота (от узла на конце e)
float endGap(const RoadE& r, int e) { return r.gap[e]; }
void carAt(const MCar& c, float d, V2& pos, V2& dir) {    // место машины на дороге: d - путь от конца, с которого она въехала
    const RoadE& r = gRoads[(size_t)c.road]; V2 t; const V2 p = roadAt(r, c.dir > 0 ? d : r.len - d, t);
    dir = {t.x * (float)c.dir, t.z * (float)c.dir}; pos = {p.x - dir.z * c.off, p.z + dir.x * c.off};
}
bool placeCar(MCar& c, size_t self, V2 cam, float dmin, float dmax) {
    c.road = -1; c.turn = false; c.next = -1; c.blk = -1; c.node = -1; c.lastNode = -1; c.vctl = -1; c.pass = false; c.stuck = c.free = 0;
    if (gRoads.empty()) return false;
    static std::vector<float> cumW;                 // дорога выбирается по длине и числу полос: иначе на проспекте столько же машин, сколько в переулке
    if (cumW.size() != gRoads.size() || cumW.back() != gRoadW) {
        cumW.assign(gRoads.size(), 0.0f); float sum = 0;
        for (size_t k = 0; k < gRoads.size(); k++) { const RoadE& q = gRoads[k]; if (q.len >= SHORT_LINK + 4.0f) sum += q.len * (float)(q.one ? laneCount(q) : 2 * laneCount(q)) * (1.0f + 0.35f * (float)q.cls); cumW[k] = sum; }
        gRoadW = sum;
    }
    if (gRoadW <= 0) return false;
    for (int tries = 0; tries < 24; tries++) {
        const int ri = std::min((int)gRoads.size() - 1, (int)(std::upper_bound(cumW.begin(), cumW.end(), rnd() * gRoadW) - cumW.begin())); const RoadE& r = gRoads[(size_t)ri];
        if (r.len < SHORT_LINK + 4.0f) continue;
        int dir = r.one ? 1 : (rnd() < 0.5f ? 1 : -1);
        if (r.exits[dir > 0 ? 1 : 0] == 0 && r.len < 150.0f) { if (r.one) continue; dir = -dir; if (r.exits[dir > 0 ? 1 : 0] == 0) continue; }      // в короткий тупик не едем
        const int e1 = dir > 0 ? 1 : 0, e0 = 1 - e1; const float lo = endGap(r, e0); float hi = r.len - endGap(r, e1);
        if (r.ctl[e1] >= 0) hi = std::min(hi, r.len - r.stop[e1] - c.hl - 3.0f);        // не ставить машину за стоп-линию
        if (hi < lo + 1.0f) continue;
        MCar t = c; t.road = ri; t.dir = dir; t.lane = std::min(laneCount(r) - 1, (int)(rnd() * (float)laneCount(r))); t.off = laneOff(r, t.lane); t.d = lo + rnd() * (hi - lo);
        bool bad = false;
        for (const auto& x : r.xs) { const float dc = dir > 0 ? x.first : r.len - x.first; if (t.d > dc - c.hl - 6.0f && t.d < dc + 4.0f) bad = true; }      // и на переход
        if (bad) continue;
        V2 pos, d; carAt(t, t.d, pos, d);
        for (const V2& wk : gWalkX) {                   // шаг 5.80: и на прохожего, идущего через дорогу
            const float ox = wk.x - pos.x, oz = wk.z - pos.z; if (std::fabs(ox) > 20.0f || std::fabs(oz) > 20.0f) continue;
            const float ah = ox * d.x + oz * d.z; if (ah > -5.0f && ah < 16.0f && std::fabs(-ox * d.z + oz * d.x) < 3.0f) { bad = true; break; }
        }
        if (bad) continue;
        const float dist = std::hypot(pos.x - cam.x, pos.z - cam.z);
        if (dist > dmax || dist < dmin) continue;
        for (size_t k = 0; k < gCars.size() && !bad; k++) if (k != self && gCars[k].road >= 0 && std::hypot(gCars[k].x - pos.x, gCars[k].z - pos.z) < 16.0f) bad = true;
        if (bad) continue;
        c = t; c.x = pos.x; c.z = pos.z; c.yaw = std::atan2(d.x, d.z); c.v = c.vmax * 0.6f; gCarStat.placed++;
        return true;
    }
    return false;
}
// куда ехать с конца дороги: чаще прямо и по улице крупнее; на встречную полосу односторонней улицы и в короткий тупик - нельзя
// Выбор на одном узле: откуда (дорога from, направление din, полоса lane из nl), какие продолжения годятся. Возвращает «дорога * 2 + конец» или -1.
// Правый поворот - из правой полосы, левый - из левой (иначе пути машин одной улицы пересекаются); если иначе никуда - из любой; в тупик - только
// если больше некуда. base - направление, с которым машина подъехала к перекрёстку: назад через сложный перекрёсток не разворачиваемся.
int chooseAt(int node, int from, V2 din, V2 base, int lane, int nl, const int* used, int nused, int& sideOut) {
    int cand[8], side[8]; float wgt[8]; int n = 0; float sum = 0;
    for (int pass = 0; pass < 3 && n == 0; pass++)
        for (int o : gRAdj[(size_t)node]) {
            const int ri = o / 2, e = o & 1; const RoadE& q = gRoads[(size_t)ri];
            if (ri == from || (q.one && e == 1) || q.len < 3.0f || n >= 8) continue;
            bool was = false; for (int u = 0; u < nused; u++) if (used[u] == ri) was = true;
            if (was) continue;
            if (pass < 2 && q.exits[1 - e] == 0 && q.len < 150.0f) continue;
            V2 t; roadAt(q, e ? q.len - 0.5f : 0.5f, t); if (e) t = {-t.x, -t.z};
            const float sc = t.x * din.x + t.z * din.z, cr = din.x * t.z - din.z * t.x; if (sc < -0.8f || t.x * base.x + t.z * base.z < -0.8f) continue;       // разворот на месте
            const int sd = sc > 0.7f ? 0 : cr > 0 ? 1 : -1;                              // прямо, направо, налево
            if (pass == 0 && nl >= 2 && ((sd > 0 && lane != nl - 1) || (sd < 0 && lane != 0))) continue;
            cand[n] = o; side[n] = sd; wgt[n] = (sc > 0.7f ? 3.0f : sc > -0.2f ? 1.4f : 0.3f) * (1.0f + (float)q.cls); sum += wgt[n]; n++;
        }
    if (n == 0) return -1;
    float pick = rnd() * sum; int k = 0; for (; k + 1 < n; k++) { if (pick < wgt[k]) break; pick -= wgt[k]; }
    sideOut = side[k]; return cand[k];
}
// Куда ехать с конца дороги. Короткие перемычки (до 20 м) внутри сложного перекрёстка (две половины проспекта пересекают другую улицу) машина
// проезжает без остановки: выбирает сразу весь путь до первой длинной дороги и едет по одной дуге; все узлы такого перекрёстка - одна группа
// (gClu), по ней машины и решают, кто кому мешает. Светофор перемычки (если у своей дороги его нет) действует у въезда на перекрёсток.
void pickNext(MCar& c) {
    const RoadE& r = gRoads[(size_t)c.road]; const int e1 = c.dir > 0 ? 1 : 0, node = e1 ? r.b : r.a;
    V2 pin, din; carAt(c, r.len, pin, din); const V2 base = din;
    int used[6] = {c.road, -1, -1, -1, -1, -1}, nused = 1, lane = c.lane, nl = laneCount(r), from = c.road, at = node, o = -1;
    c.vctl = -1; c.vgrp = 0;
    for (int hop = 0; hop < 5; hop++) {
        int sd = 0; const int pick = chooseAt(at, from, din, base, lane, nl, used, nused, sd);
        if (pick < 0) { if (hop == 0) { c.next = -2; return; } break; }      // из перемычки ехать некуда - остаёмся на ней
        o = pick; const RoadE& q = gRoads[(size_t)(o / 2)]; const int nq = laneCount(q);
        lane = sd > 0 ? nq - 1 : sd < 0 ? 0 : std::min(lane, nq - 1);        // направо - в правую полосу, налево - в левую, прямо - в свою
        if (q.len >= SHORT_LINK || hop == 4) break;
        const int far = 1 - (o & 1);                                         // конец перемычки, к которому едем
        if (c.vctl < 0 && r.ctl[e1] < 0 && q.ctl[far] >= 0) { c.vctl = q.ctl[far]; c.vgrp = q.grp[far]; }
        V2 t; roadAt(q, far ? q.len : 0.0f, t); din = far ? t : V2{-t.x, -t.z};
        used[nused++] = o / 2; from = o / 2; at = far ? q.b : q.a; nl = nq;
    }
    const RoadE& q = gRoads[(size_t)(o / 2)];
    c.next = o / 2; c.ndir = (o & 1) ? -1 : 1; c.node = gClu[(size_t)node]; c.nlane = lane;
    V2 t; roadAt(q, (o & 1) ? q.len - 0.5f : 0.5f, t); if (o & 1) t = {-t.x, -t.z};
    const float sc = t.x * base.x + t.z * base.z; c.vturn = sc > 0.92f ? 99.0f : sc > 0.3f ? 5.5f : 4.0f;
    // дуга через перекрёсток: из своей полосы в полосу новой дороги (считается заранее - по ней машины решают, кто кому мешает)
    V2 p0, d0; carAt(c, r.len - endGap(r, e1), p0, d0);
    MCar tc = c; tc.road = c.next; tc.dir = c.ndir; tc.off = laneOff(q, c.nlane);
    V2 p2, d2; carAt(tc, endGap(q, c.ndir > 0 ? 0 : 1), p2, d2);
    const float cr = d0.x * d2.z - d0.z * d2.x, ex = p2.x - p0.x, ez = p2.z - p0.z, ch = std::hypot(ex, ez);
    V2 p1 = {(p0.x + p2.x) * 0.5f, (p0.z + p2.z) * 0.5f};
    if (std::fabs(cr) > 0.15f) { const float a = (ex * d2.z - ez * d2.x) / cr, b = (ex * d0.z - ez * d0.x) / cr; if (a > 0.3f && b < -0.3f && a < ch * 3.0f && -b < ch * 3.0f) p1 = {p0.x + d0.x * a, p0.z + d0.z * a}; }      // p0 + a d0 = p2 + b d2
    c.bx[0] = p0.x; c.bz[0] = p0.z; c.bx[1] = p1.x; c.bz[1] = p1.z; c.bx[2] = p2.x; c.bz[2] = p2.z;
    c.bl = std::max(1.0f, (ch + std::hypot(p1.x - p0.x, p1.z - p0.z) + std::hypot(p2.x - p1.x, p2.z - p1.z)) * 0.5f); c.bu = 0;
}
float curveGap(const MCar& a, float ua, const MCar& b, float ub) {      // наименьшее расстояние между остатками дуг двух машин (от долей ua и ub до конца)
    float best = 1e9f, qx[12], qz[12];
    for (int j = 0; j < 12; j++) { const float u = ub + (1 - ub) * (float)j / 11.0f, w = 1 - u; qx[j] = w * w * b.bx[0] + 2 * w * u * b.bx[1] + u * u * b.bx[2]; qz[j] = w * w * b.bz[0] + 2 * w * u * b.bz[1] + u * u * b.bz[2]; }
    for (int i = 0; i < 12; i++) {
        const float u = ua + (1 - ua) * (float)i / 11.0f, w = 1 - u, x = w * w * a.bx[0] + 2 * w * u * a.bx[1] + u * u * a.bx[2], z = w * w * a.bz[0] + 2 * w * u * a.bz[1] + u * u * a.bz[2];
        for (int j = 0; j < 12; j++) best = std::min(best, std::hypot(qx[j] - x, qz[j] - z));
    }
    return best;
}
// сколько метров по пути машины c до машины o, если та впереди на этом пути (та же полоса дороги, дуга из той же полосы или полоса, куда c
// сейчас повернёт); иначе -1. По пути, а не по прямой: за изгибом улицы и за углом перекрёстка «конус перед капотом» машину не видит.
float pathGap(const MCar& c, const MCar& o) {
    const RoadE& r = gRoads[(size_t)c.road];
    const bool sameLane = o.road == c.road && o.dir == c.dir && o.lane == c.lane;
    if (!c.turn) {
        if (sameLane && !o.turn) return o.d > c.d ? o.d - c.d : -1.0f;
        const float toEnd = r.len - endGap(r, c.dir > 0 ? 1 : 0) - c.d;
        if (sameLane && o.turn) return toEnd + o.bu * o.bl;
        if (c.next >= 0 && !o.turn && o.road == c.next && o.dir == c.ndir && o.lane == c.nlane) { const RoadE& q = gRoads[(size_t)c.next]; return toEnd + c.bl + o.d - endGap(q, c.ndir > 0 ? 0 : 1); }
        return -1.0f;
    }
    if (!o.turn && o.road == c.next && o.dir == c.ndir && o.lane == c.nlane) { const RoadE& q = gRoads[(size_t)c.next]; return (1.0f - c.bu) * c.bl + o.d - endGap(q, c.ndir > 0 ? 0 : 1); }
    if (o.turn && sameLane && o.next == c.next && o.nlane == c.nlane && o.bu > c.bu) return (o.bu - c.bu) * c.bl;
    return -1.0f;
}
// один шаг движения всех машин. t - время для светофоров; player и прохожие (gWalkNear) - в координатах карты; test - считать нарушения
void stepCars(V2 cam, V2 pl, float t, float dt, bool anywhere, bool test) {
    const bool few = perf::T.peopleFar < 110.0f;                    // машины живут вокруг игрока: появляются за 90-170 м, пропадают дальше 200 м (на слабом ПК их меньше и круг теснее)
    const size_t want = few ? 36 : 110; const float rIn = few ? 70.0f : 90.0f, rOut = few ? 130.0f : 170.0f, rGone = rOut + 30.0f;
    if (gCarTypes.empty() || gCarTypes[0] < 0) return;
    if (gCars.size() != want) {
        gCars.assign(want, MCar());
        for (MCar& c : gCars) { c.type = gCarTypes[(size_t)std::min((int)gCarTypes.size() - 1, (int)(rnd() * (float)gCarTypes.size()))]; c.vmax = 8.0f + 4.5f * rnd(); traffic::SaleCar info; if (traffic::typeInfo(c.type, info)) c.hl = info.hl; }
    }
    if (anywhere) for (MCar& c : gCars) if (c.road >= 0 && std::hypot(c.x - cam.x, c.z - cam.z) > rGone) c.road = -1;      // игрок перенёсся: машины сразу встают вокруг нового места
    for (size_t i = 0; i < gCars.size(); i++) {
        MCar& c = gCars[i];
        if (c.road < 0) { if (!placeCar(c, i, cam, anywhere ? 30.0f : rIn, rOut)) continue; }
        const RoadE* r = &gRoads[(size_t)c.road]; const int e1 = c.dir > 0 ? 1 : 0;
        V2 pos, d;
        if (c.turn) { const float u = c.bu, w = 1 - u; d = {2 * w * (c.bx[1] - c.bx[0]) + 2 * u * (c.bx[2] - c.bx[1]), 2 * w * (c.bz[1] - c.bz[0]) + 2 * u * (c.bz[2] - c.bz[1])}; const float l = std::max(1e-4f, std::hypot(d.x, d.z)); d = {d.x / l, d.z / l}; }
        else carAt(c, c.d, pos, d);
        float lim = c.vmax * (r->cls <= 1 ? 0.65f : 1.0f); bool byCar = false, held = false; int blk = -1;
        if (c.turn) lim = std::min(lim, c.vturn);
        else {
            const float endD = r->len - endGap(*r, e1);
            if (c.next == -1 && endD - c.d < 40.0f) pickNext(c);
            if (c.next >= 0 && c.vturn < 50.0f) lim = std::min(lim, std::sqrt(c.vturn * c.vturn + 5.0f * std::max(0.0f, endD - c.d)));
            auto light = [&](float stopD, int st, bool keep) {      // стоп-линия на пути stopD (для середины машины): красный - встать, жёлтый - встать, если успеваем
                const float gap = stopD - c.d; if (st == 0 || gap < -1.5f) return;
                if (st == 1 && c.v * c.v / 8.0f > gap + 0.5f) { if (keep && !c.pass) { c.pass = true; gCarStat.commit++; } return; }      // не успеть: едет дальше и уже не передумает
                lim = std::min(lim, gap < 0.3f ? 0.0f : std::sqrt(6.0f * gap));
            };
            if (r->ctl[e1] >= 0) { if (!c.pass) light(r->len - r->stop[e1] - c.hl - 0.6f, sigCar(r->ctl[e1], r->grp[e1], t), true); }
            else if (c.vctl >= 0 && !c.pass) light(r->len - std::max(r->hold[e1], r->gap[e1] + c.hl + 0.6f), sigCar(c.vctl, c.vgrp, t), true);
            for (const auto& x : r->xs) {
                const float dc = c.dir > 0 ? x.first : r->len - x.first; int st = sigCar(x.second, 0, t);
                // шаг 5.80: не въезжать на «зебру», если за ней нет места - иначе хвост затора стоит на переходе, когда людям зелёный
                if (st == 0 && c.d < dc - 3.2f - c.hl + 0.5f) for (const MCar& o : gCars) if (&o != &c && o.road == c.road && o.dir == c.dir && !o.turn && o.lane == c.lane && o.v < 2.5f && o.d > c.d && o.d < dc + 6.0f + 2.0f * c.hl + o.hl) { st = 2; break; }
                light(dc - 3.2f - c.hl, st, false);
            }
            for (const Cross& x : r->cx) {                  // пересечение с другой дорогой без узла: пропустить машины, которые к нему подъезжают
                const float dc = (c.dir > 0 ? x.s : r->len - x.s), stopD = dc - x.back - c.hl, gap = stopD - c.d;
                if (gap < -1.5f || gap > c.v * c.v / 6.0f + 8.0f) continue;
                const RoadE& q = gRoads[(size_t)x.other]; bool busy = false;
                for (const MCar& o : gCars) {
                    if (o.road >= 0 && o.turn && o.next == x.other) { if ((o.ndir > 0 ? x.so : q.len - x.so) < 30.0f) { busy = true; break; } continue; }      // сворачивает на ту дорогу у самого пересечения
                    if (o.road != x.other || o.turn) continue;
                    const float oa = o.dir > 0 ? o.d : q.len - o.d, go = o.dir > 0 ? x.so - oa : oa - x.so;
                    if (go > -7.0f && go < 10.0f + 2.5f * o.v) { busy = true; break; }
                }
                if (busy) lim = std::min(lim, gap < 0.3f ? 0.0f : std::sqrt(6.0f * gap));
            }
            // въезд на перекрёсток: ждать, если дуга пересекается с дугой машины, которая уже на перекрёстке или подъедет к нему раньше
            const float gapE = endD - c.d;
            float holdD = r->len - std::max(r->hold[e1], r->gap[e1] + c.hl + 0.6f);      // ждёт так, чтобы капот не торчал на перекрёсток
            // шаг 5.80: у светофора ждёт перед стоп-линией, а не на «зебре» за ней - по зебре теперь ходят люди (кто уже проехал линию - ждёт, где раньше)
            if (r->ctl[e1] >= 0) { const float hs = r->len - r->stop[e1] - c.hl - 0.6f; if (c.d <= hs + 1.0f) holdD = std::min(holdD, hs); }
            // шаг 5.82: «зебра» остаётся свободной. Машина не въезжает на переход, если за ним нет места (впереди стоит или еле едет другая),
            // и ждёт своей очереди на перекрёстке перед переходом, а не на нём
            {
                const int ne = e1; float farStop = r->len - std::max(std::max(r->stop[ne], r->hold[ne]), r->gap[ne]) - 0.6f;       // где встанет первая машина очереди (её капот)
                const bool farRed = r->ctl[ne] < 0 || sigCar(r->ctl[ne], r->grp[ne], t) != 0 || sigCar(r->ctl[ne], r->grp[ne], t + 6.0f) != 0;      // очередь у конца дороги может встать: без светофора - всегда, со светофором - если красный горит или скоро загорится
                for (const auto& x : r->xs) { const float dc = c.dir > 0 ? x.first : r->len - x.first; if (dc - 3.2f > c.d + c.hl) farStop = std::min(farStop, dc - 3.2f); }
                for (const auto& z : r->zx[c.dir > 0 ? 0 : 1]) {
                    const float z0 = c.dir > 0 ? z.first : r->len - z.second, z1 = c.dir > 0 ? z.second : r->len - z.first, stopZ = z0 - c.hl - 0.5f;
                    if (c.d > stopZ + 1.0f || stopZ - c.d > c.v * c.v / 6.0f + 12.0f) continue;      // уже на переходе или ещё далеко
                    if (holdD + c.hl > z0 && holdD - c.hl < z1) holdD = std::min(holdD, stopZ);
                    const float need = z1 + 2.0f * c.hl + 1.2f; bool full = false; float tail = farStop;
                    for (const MCar& o : gCars) {
                        if (&o == &c || o.road != c.road || o.dir != c.dir || o.lane != c.lane) continue;
                        if (!o.turn && o.d > c.d && o.d < farStop + o.hl + 1.0f) tail -= 2.0f * o.hl + 1.8f;      // стоит (или встанет) в очереди до стоп-линии
                        if (o.v >= 2.5f) continue;
                        if (!o.turn) { if (o.d > c.d && o.d - o.hl < need) { full = true; break; } }
                        else if (endD + o.bu * o.bl - o.hl < need) { full = true; break; }          // стоит на дуге поворота сразу за переходом
                    }
                    const Seg& g = gSeg[(size_t)z.xi]; const bool sigZ = g.ctl >= 0;
                    const bool soon = sigZ && (crossCars(g, t) != 0 || crossCars(g, t + 10.0f) != 0);       // людям горит зелёный или вот-вот загорится
                    if (!full && soon && farRed && z1 < farStop - 0.5f && tail - 2.0f * c.hl < z1 + 0.5f) full = true;    // если очередь встанет, хвост окажется на «зебре» как раз к зелёному для людей
                    // переход регулируемого перекрёстка на подъезде, который сам светофором не управляется (петля, съезд): стоп-линия перед «зеброй» по её же светофору
                    if (sigZ && gSig[(size_t)g.ctl].kind == 0 && r->ctl[e1] != g.ctl && z0 > r->len * 0.5f) light(stopZ, crossCars(g, t), false);
                    if (full) { const float gz = stopZ - c.d; lim = std::min(lim, gz < 0.3f ? 0.0f : std::sqrt(6.0f * gz)); if (c.v < 0.3f && gz < 1.0f && test) gCarStat.keep++; }
                }
            }
            if (c.next >= 0 && holdD - c.d < c.v * c.v / 6.0f + 6.0f) {
                const float eta = gapE / std::max(c.v, 2.5f);
                for (size_t k = 0; k < gCars.size() && !held; k++) {
                    const MCar& o = gCars[k]; if (k == i || o.road < 0) continue;
                    if (!o.turn && o.lastNode == c.node) {                              // только что съехала с этого перекрёстка и ещё стоит у его края
                        for (int q = 0; q < 12 && !held; q++) { const float u = (float)q / 11.0f, w = 1 - u; if (std::hypot(w * w * c.bx[0] + 2 * w * u * c.bx[1] + u * u * c.bx[2] - o.x, w * w * c.bz[0] + 2 * w * u * c.bz[1] + u * u * c.bz[2] - o.z) < 3.4f) held = true; }
                        continue;
                    }
                    if (o.next < 0 || o.node != c.node) continue;
                    if (o.road == c.road && o.dir == c.dir && o.lane == c.lane) continue;      // едет впереди по той же полосе: за ней просто держим расстояние
                    if (o.turn) { if (o.blk != (int)i && curveGap(c, 0.0f, o, std::max(0.0f, o.bu - (o.hl + 1.0f) / o.bl)) < 3.0f) held = true; continue; }      // если она сама ждёт эту машину - уезжаем с её пути
                    const RoadE& q = gRoads[(size_t)o.road]; const int oe = o.dir > 0 ? 1 : 0; const float og = q.len - endGap(q, oe) - o.d, oeta = og / std::max(o.v, 2.5f);
                    if (oeta > 4.0f || oeta > eta || (oeta == eta && k > i)) continue;
                    if (o.v < 0.3f && o.blk >= 0) continue;                             // она сама стоит за другой машиной (может быть, за этой) - не едет
                    if (q.ctl[oe] >= 0 && !o.pass && sigCar(q.ctl[oe], q.grp[oe], t) != 0 && o.d < q.len - q.stop[oe] - o.hl + 0.9f) continue;      // она стоит на красный
                    if (curveGap(c, 0.0f, o, 0.0f) < 3.0f) held = true;
                }
                bool offZ = true;                                   // машина, ждущая в точке holdD, не стоит на «зебре» своей дороги
                for (const auto& z : r->zx[c.dir > 0 ? 0 : 1]) { const float z0 = c.dir > 0 ? z.first : r->len - z.second, z1 = c.dir > 0 ? z.second : r->len - z.first; if (holdD + c.hl > z0 && holdD - c.hl < z1) offZ = false; }
                if (!held && offZ) {      // шаг 5.82: за «зеброй» на выезде должно быть место, иначе машина встанет на ней. Решает там, где ждать можно не на переходе: проехавшая стоп-линию уже не ждёт
                    const RoadE& nr = gRoads[(size_t)c.next]; const int ne = c.ndir > 0 ? 1 : 0;
                    float farStop = nr.len - std::max(std::max(nr.stop[ne], nr.hold[ne]), nr.gap[ne]) - 0.6f;
                    for (const auto& x : nr.xs) farStop = std::min(farStop, (c.ndir > 0 ? x.first : nr.len - x.first) - 3.2f);
                    const bool farRed = nr.ctl[ne] < 0 || sigCar(nr.ctl[ne], nr.grp[ne], t) != 0 || sigCar(nr.ctl[ne], nr.grp[ne], t + 8.0f) != 0;
                    for (const auto& z : nr.zx[c.ndir > 0 ? 0 : 1]) {
                        const float z0 = c.ndir > 0 ? z.first : nr.len - z.second, z1 = c.ndir > 0 ? z.second : nr.len - z.first;
                        if (z0 > 30.0f || z1 >= farStop - 0.5f) continue;
                        const float need = z1 + 2.0f * c.hl + 1.2f; float tail = farStop;
                        for (const MCar& o : gCars) {
                            if (&o == &c || o.road < 0) continue;
                            const bool onIt = !o.turn && o.road == c.next && o.dir == c.ndir && o.lane == c.nlane, toIt = o.turn && o.next == c.next && o.ndir == c.ndir && o.nlane == c.nlane;
                            if (!onIt && !toIt) continue;
                            if (toIt || o.d < farStop + o.hl + 1.0f) tail -= 2.0f * o.hl + 1.8f;
                            if (o.v >= 2.5f) continue;
                            if (onIt && o.d - o.hl < need && o.d + o.hl > z0 + 0.3f) { held = true; break; }
                            if (toIt && o.blk != (int)i) { held = true; break; }
                        }
                        const Seg& g = gSeg[(size_t)z.xi];
                        if (!held && farRed && g.ctl >= 0 && (crossCars(g, t) != 0 || crossCars(g, t + 10.0f) != 0) && tail - 2.0f * c.hl < z1 + 0.5f) held = true;       // если очередь на выезде встанет, хвост окажется на «зебре» к зелёному для людей
                        if (held) { if (c.v < 0.3f && test) gCarStat.keep++; break; }
                    }
                }
                if (held) { const float gapH = holdD - c.d; lim = std::min(lim, gapH < 0.4f ? 0.0f : std::sqrt(6.0f * gapH)); }
            }
        }
        // впереди машина (встречные не в счёт), игрок или прохожий
        const float fx = c.x + d.x * (c.hl + 1.0f), fz = c.z + d.z * (c.hl + 1.0f), toEnd = c.turn ? 0.0f : r->len - endGap(*r, e1) - c.d;
        for (size_t k = 0; k < gCars.size(); k++) {
            const MCar& o = gCars[k]; if (k == i || o.road < 0) continue;
            const float ox = o.x - c.x, oz = o.z - c.z; if (std::fabs(ox) > 60.0f || std::fabs(oz) > 60.0f) continue;
            const float pg = pathGap(c, o);
            if (pg >= 0) { const float w = std::max(0.0f, (pg - c.hl - o.hl - 1.8f) * 0.9f); if (w < lim) { lim = w; if (w < 0.5f) blk = (int)k; } continue; }
            if (std::fabs(ox) > 34.0f || std::fabs(oz) > 34.0f) continue;
            const float hd = std::sin(o.yaw) * d.x + std::cos(o.yaw) * d.z;
            const bool onc = hd < -0.5f;                                                // встречная: мешает, только если стоит прямо на дуге поворота
            if (onc && o.v > 2.0f) continue;
            if ((hd < 0.7f && c.free > 0) || (o.blk == (int)i && i < k)) continue;      // двое ждут друг друга: едет первый по номеру
            float w = 1e9f;
            if (!onc) { const float along = ox * d.x + oz * d.z, ahead = along - c.hl - 1.0f, side = std::fabs(-ox * d.z + oz * d.x);      // перед капотом; бок о бок - уступает вторая по номеру
              if (side <= 2.0f && ahead <= 9.0f + c.v && (along > 0.3f || (along > -0.3f && i > k))) w = std::max(0.0f, (ahead - 3.0f) * 0.9f); }
            if (c.next >= 0 && (c.turn || toEnd < 10.0f + c.v * 1.5f)) {                // на дуге поворота: путь кривой, смотрим вдоль него
                const float u0 = c.turn ? c.bu : 0.0f;
                for (int q = 1; q <= 10; q++) {
                    const float u = u0 + (1.0f - u0) * (float)q / 10.0f, m = 1 - u;
                    if (std::hypot(m * m * c.bx[0] + 2 * m * u * c.bx[1] + u * u * c.bx[2] - o.x, m * m * c.bz[0] + 2 * m * u * c.bz[1] + u * u * c.bz[2] - o.z) > (onc ? 2.1f : 2.5f)) continue;
                    w = std::min(w, std::max(0.0f, (toEnd + (u - u0) * c.bl - c.hl - 3.5f) * 0.9f)); break;
                }
            }
            if (w < lim) { lim = w; if (w < 0.5f) { blk = (int)k; byCar = hd < 0.7f; } }
        }
        { const float ox = pl.x - fx, oz = pl.z - fz, ahead = ox * d.x + oz * d.z, side = std::fabs(-ox * d.z + oz * d.x);
          if (ahead > -1.5f && ahead < 5.0f + c.v * 1.2f && side < 2.3f) lim = 0; }
        // шаг 5.80: на повороте машина смотрит не прямо, а вдоль своей дуги и дальше по выезду - там зебра, по которой идут люди
        V2 pth[24]; int pn = 0;
        if (c.turn && (!gWalkNear.empty() || !gWalkX.empty())) {
            const float look = c.hl + 1.0f + 4.0f + c.v * 1.3f; float u = c.bu, past = 0.5f; V2 last = {c.x, c.z};
            for (float sd = 0; sd <= look && pn < 24; sd += 1.0f) {
                if (u < 1.0f) { const float w = 1 - u; last = {w * w * c.bx[0] + 2 * w * u * c.bx[1] + u * u * c.bx[2], w * w * c.bz[0] + 2 * w * u * c.bz[1] + u * u * c.bz[2]}; u += 1.0f / std::max(c.bl, 1.0f); }
                else if (c.next >= 0) { const RoadE& nr = gRoads[(size_t)c.next]; MCar tc = c; tc.road = c.next; tc.dir = c.ndir; tc.off = laneOff(nr, c.nlane); V2 nd; carAt(tc, std::min(nr.len, endGap(nr, c.ndir > 0 ? 0 : 1) + past), last, nd); past += 1.0f; }      // шаг 5.81: дальше - по самой новой дороге (дуга бывает прямой хордой и смотрит мимо зебры)
                else { float ex = c.bx[2] - c.bx[1], ez = c.bz[2] - c.bz[1]; const float el = std::max(1e-4f, std::hypot(ex, ez)); last = {last.x + ex / el, last.z + ez / el}; }
                pth[pn++] = last;
            }
        }
        // шаг 5.84: крутой излом самой дороги (не перекрёсток): прямо по курсу зебры за изломом не видно - смотрим вдоль дороги.
        // Случай: дорога-«шпилька» у (178, 718) с переходом в 5 м за вершиной - машина касалась прохожего (набор 98765, места юга).
        else if (!c.turn && c.road >= 0 && (!gWalkNear.empty() || !gWalkX.empty())) {
            const RoadE& rr = gRoads[(size_t)c.road]; const float look = c.hl + 1.0f + 4.0f + c.v * 1.3f; float bend = 1.0f;
            for (float sd = 0; sd <= look && pn < 24; sd += 1.0f) { V2 pp, dd; carAt(c, std::min(rr.len, c.d + sd), pp, dd); pth[pn++] = pp; bend = std::min(bend, dd.x * d.x + dd.z * d.z); }
            if (bend > 0.87f) pn = 0;                       // излома больше 30 градусов впереди нет - всё как раньше, по прямой
        }
        const auto walkerBrake = [&](const V2& wk, float sideLim) {
            const float ox = wk.x - fx, oz = wk.z - fz; if (std::fabs(ox) > 22.0f || std::fabs(oz) > 22.0f) return;
            const float ahead = ox * d.x + oz * d.z, side = std::fabs(-ox * d.z + oz * d.x);
            if (ahead > -(2.0f * c.hl + 2.6f) && ahead <= -1.2f && side < 1.25f) { lim = 0; return; }      // шаг 5.86: пешеход, шагнувший с бордюра у заднего угла, тоже останавливает машину (раньше граница была на 2.4 м короче)      // человек вплотную к машине - стоять, пока не отойдёт
            if (pn > 0) {
                for (int q = 0; q < pn; q++) if (std::hypot(wk.x - pth[q].x, wk.z - pth[q].z) < sideLim) {
                    const float ah = (float)q - (c.hl + 1.0f); if (ah > -1.2f) { lim = std::min(lim, std::max(0.0f, (ah - 2.0f) * 0.9f)); break; }
                }
                return;
            }
            if (ahead > -1.2f && ahead < 4.0f + c.v * 1.3f && side < sideLim) lim = std::min(lim, std::max(0.0f, (ahead - 2.0f) * 0.9f));
        };
        for (const V2& wk : gWalkNear) walkerBrake(wk, 1.7f);
        for (size_t q = 0; q < gWalkX.size(); q++) walkerBrake(gWalkX[q], gWalkXBy[q] != (int)i ? 3.4f : 1.25f);      // идущего через дорогу видно заранее; того, кто ждёт у борта этой машины, она не ждёт
        c.blk = blk;
        if (byCar && c.v < 0.2f) {                          // затор, который сам не расходится: далеко от игрока машина пропадает, рядом - проезжает как может
            c.stuck += dt;
            if (c.stuck > 15.0f) { c.stuck = 0; gCarStat.jam++; if (test || std::hypot(c.x - cam.x, c.z - cam.z) > 70.0f) { c.road = -1; continue; } c.free = 4.0f; }
        } else c.stuck = std::max(0.0f, c.stuck - dt * 2.0f);
        if (c.free > 0) c.free -= dt;
        c.v += std::clamp(lim - c.v, -9.0f * dt, 2.4f * dt); c.v = std::max(0.0f, c.v);
        float step = c.v * dt;
        if (held && !c.turn && c.d + step > r->len - endGap(*r, e1) - 0.05f) { step = std::max(0.0f, r->len - endGap(*r, e1) - 0.05f - c.d); c.v = 0; gCarStat.held++; }
        c.spin += step / 0.32f;
        V2 tp;
        if (c.turn) {
            c.bu += step / c.bl;
            if (c.bu >= 1.0f) {                             // въехали на новую дорогу
                const float over = (c.bu - 1.0f) * c.bl; c.turn = false; c.road = c.next; c.dir = c.ndir; c.lane = c.nlane; r = &gRoads[(size_t)c.road];
                c.off = laneOff(*r, c.lane); c.d = endGap(*r, c.dir > 0 ? 0 : 1) + over; c.next = -1; c.lastNode = c.node; c.node = -1; c.vctl = -1; c.vturn = 99.0f; carAt(c, c.d, tp, d);
                { const int ne = c.dir > 0 ? 1 : 0; c.pass = r->ctl[ne] >= 0 && r->len - r->stop[ne] - c.hl - 0.6f - c.d < c.v * c.v / 12.0f; }      // короткий перегон: за стоп-линию уже не встать - проезжает
            } else { const float u = c.bu, w = 1 - u; tp = {w * w * c.bx[0] + 2 * w * u * c.bx[1] + u * u * c.bx[2], w * w * c.bz[0] + 2 * w * u * c.bz[1] + u * u * c.bz[2]}; }
        } else {
            const float line = r->len - r->stop[e1], d0 = c.d; c.d += step;
            if (c.lastNode >= 0 && c.d > endGap(*r, 1 - e1) + c.hl + 3.0f) c.lastNode = -1;
            if (test && r->ctl[e1] >= 0 && d0 + c.hl < line && c.d + c.hl >= line) { gCarStat.lines++; if (!c.pass && sigCar(r->ctl[e1], r->grp[e1], t) == 2) { gCarStat.red++; } }
            if (c.d >= r->len - endGap(*r, e1)) {
                if (c.next == -1) pickNext(c);
                if (c.next < 0) { c.road = -1; gCarStat.gone++; continue; }      // край города или тупик: машина уехала
                c.turn = true; c.bu = 0; gCarStat.turns++; tp = {c.bx[0], c.bz[0]};
            } else carAt(c, c.d, tp, d);
        }
        const float k = std::min(1.0f, dt * 10.0f);
        if (std::hypot(tp.x - c.x, tp.z - c.z) > 6.0f) { c.x = tp.x; c.z = tp.z; } else { c.x += (tp.x - c.x) * k; c.z += (tp.z - c.z) * k; }
        float dy = std::atan2(d.x, d.z) - c.yaw; while (dy > 3.14159f) dy -= 6.28318f; while (dy < -3.14159f) dy += 6.28318f;
        c.yaw += dy * std::min(1.0f, dt * 6.0f);
        if (std::hypot(c.x - cam.x, c.z - cam.z) > rGone) { c.road = -1; continue; }
        if (test) {
            gCarStat.samples++; gCarStat.vsum += c.v; gCarStat.stuckMax = std::max(gCarStat.stuckMax, c.stuck);
            if (floorY(CX + c.x, CZ + c.z) > 0.13f) gCarStat.off++;
            for (size_t j = 0; j < i; j++) if (gCars[j].road >= 0 && std::hypot(gCars[j].x - c.x, gCars[j].z - c.z) < 1.9f) gCarStat.overlap++;
            if (c.v < 0.3f) {                               // шаг 5.82: машина стоит на «зебре» (середина или точки ближе к бамперам - в полосе перехода)
                bool on = false, walk = false; const float sy = std::sin(c.yaw), cy = std::cos(c.yaw);
                for (int xi : gXIdx) {
                    const Seg& g = gSeg[(size_t)xi]; if (std::fabs(c.x - (g.x0 + g.x1) * 0.5f) > g.len * 0.5f + 4.0f || std::fabs(c.z - (g.z0 + g.z1) * 0.5f) > g.len * 0.5f + 4.0f) continue;
                    for (int q = -1; q <= 1; q++) {
                        const float px = c.x + sy * (float)q * 0.7f * c.hl - g.x0, pz = c.z + cy * (float)q * 0.7f * c.hl - g.z0, u = px * g.tx + pz * g.tz, lat = px * g.tz - pz * g.tx;
                        if (u > 0.3f && u < g.len - 0.3f && lat > -g.wl && lat < g.wr) { on = true; if (crossCars(g, t) == 2) walk = true; }
                    }
                }
                if (on) gCarStat.zeb++; if (walk) gCarStat.zebWalk++;
            }
            if (c.v > 1.0f) for (int wl = 0; wl < 2; wl++) for (const V2& wk : (wl ? gWalkX : gWalkNear)) {                // шаг 5.80: едущая машина наехала на прохожего
                const float ox = wk.x - c.x, oz = wk.z - c.z; if (std::fabs(ox) > 4.0f || std::fabs(oz) > 4.0f) continue;
                const float sy = std::sin(c.yaw), cy = std::cos(c.yaw); if (std::fabs(ox * sy + oz * cy) < c.hl + 0.15f && std::fabs(-ox * cy + oz * sy) < 0.85f) {
                    gCarStat.hit++;
                    if (getenv("CQDBG")) std::printf("CQHIT t=%.2f car %.1f %.1f v=%.2f yaw=%.2f road=%d walker %.1f %.1f on_crossing=%d\n", t, c.x, c.z, c.v, c.yaw, c.road, wk.x, wk.z, wl);      // шаг 5.84: для разбора наездов
                }
            }
        }
    }
}
int gSigId[5] = {-2, -2, -2, -2, -2};
void carTypes() {
    if (!gCarTypes.empty()) return;
    static const char* NM[] = {"v_sedan@white", "v_sedan@silver", "v_sedan@black", "v_sedan@blue", "v_hatch@white", "v_hatch@red", "v_suv@black", "v_suv@white", "v_suv@grey",
                               "v_wagon@silver", "v_wagon@blue", "v_compact@red", "v_compact@white", "v_compact@sky", "v_taxi", "v_van@white", "v_minivan@silver"};
    for (const char* n : NM) { const int t = traffic::typeByName(n); if (t >= 0) gCarTypes.push_back(t); }
    if (gCarTypes.empty()) gCarTypes.push_back(-1);
}
}

static void walkAll(V2 cam, float time, float dt);
void submit(Vector3 cam, float time, float dt, Vector3 player, float hour, bool cars) {      // кабины, машины и огни светофоров - после mdl::dynBegin()
    if (!gOk || !zone(cam.x, cam.z)) return;
    carTypes();
    const V2 cm = {cam.x - CX, cam.z - CZ};
    if (!gHeadV.empty() || !gHeadP.empty()) {              // шаг 5.79: горящие линзы светофоров (только те, что видны спереди и не дальше 140 м)
        static const char* SN[5] = {"cq_sig_g", "cq_sig_y", "cq_sig_r", "cq_sig_pg", "cq_sig_pr"};
        if (gSigId[0] == -2) for (int k = 0; k < 5; k++) gSigId[k] = mdl::item(SN[k]);
        const float far = perf::T.peopleFar < 110.0f ? 90.0f : 140.0f;
        if (gSigId[0] >= 0 && gSigId[1] >= 0 && gSigId[2] >= 0)
            for (const Head& h : gHeadV) {
                const float dx = cm.x - h.x, dz = cm.z - h.z; if (std::fabs(dx) > far || std::fabs(dz) > far || dx * h.fx + dz * h.fz < 0) continue;
                const int st = sigCar(h.ctl, h.grp, time);
                mdl::dynAddOut(gSigId[st], MatrixMultiply(MatrixRotateY(h.yaw), MatrixTranslate(CX + h.x, h.y + 0.38f * (float)st, CZ + h.z)), 0);
            }
        if (gSigId[3] >= 0 && gSigId[4] >= 0)
            for (const Head& h : gHeadP) {
                const float dx = cm.x - h.x, dz = cm.z - h.z; if (std::fabs(dx) > far * 0.6f || std::fabs(dz) > far * 0.6f || dx * h.fx + dz * h.fz < 0) continue;
                mdl::dynAddOut(gSigId[sigWalk(h.ctl, h.grp, time) ? 3 : 4], MatrixMultiply(MatrixRotateY(h.yaw), MatrixTranslate(CX + h.x, h.y, CZ + h.z)), 0);
            }
    }
    if (cars && !gRoads.empty() && gCarTypes[0] >= 0) {     // шаг 5.79: машины едут (движение - один раз за кадр, рисуются при каждом вызове)
        static float lastT = -1e9f; static V2 lastCam = {1e9f, 1e9f};
        if (time != lastT) {
            const bool jump = std::hypot(cm.x - lastCam.x, cm.z - lastCam.z) > 150.0f || time < lastT || time > lastT + 5.0f;
            lastT = time; lastCam = cm;
            // игрок перенёсся (прилетел, вернулся в город): улицы не должны быть пустыми - движение прокручивается на 20 секунд вперёд
            // шаг 5.80: вместе с машинами идут и прохожие - у переходов сразу стоят те, кто ждёт зелёного
            if (jump) for (int k = 0; k < 400; k++) { const float tk = time - (float)(400 - k) * 0.05f; walkAll(cm, tk, 0.05f); stepCars(cm, {player.x - CX, player.z - CZ}, tk, 0.05f, k < 12, false); }
            stepCars(cm, {player.x - CX, player.z - CZ}, time, std::min(dt, 0.1f), false, false);
        }
        const float far = perf::T.peopleFar < 110.0f ? 120.0f : 220.0f; const bool night = hour < 6.0f || hour > 19.5f;
        for (const MCar& c : gCars) if (c.road >= 0 && std::hypot(c.x - cm.x, c.z - cm.z) < far) traffic::ownSubmit(c.type, CX + c.x, CZ + c.z, c.yaw, c.spin, night);
    }
    else for (MCar& c : gCars) c.road = -1;                 // шаг 5.80: движение выключено - прохожим не надо ждать машин, которых не видно
    if (!gParked.empty()) {                                 // шаг 5.78: машины на стоянках - те же модели, что ездят по городу игрока (упрощаются вдали сами)
        if (gCarTypes[0] >= 0) {
            const float far = perf::T.peopleFar < 110.0f ? 110.0f : 170.0f;
            for (size_t i = 0; i < gParked.size(); i++) {
                const Parked& c = gParked[i];
                if (std::hypot(c.x - (cam.x - CX), c.z - (cam.z - CZ)) > far) continue;
                traffic::ownSubmit(gCarTypes[(i * 7 + 3) % gCarTypes.size()], CX + c.x, CZ + c.z, c.yaw, 0, false);
            }
        }
    }
    if (!gCab.ok) return;
    if (gCabId == -2) gCabId = mdl::item("cq_cabin");
    if (gCabId < 0) return;
    const float u0 = cabU0(gCabT), yawM = std::atan2(-(gCab.bz - gCab.az), gCab.bx - gCab.ax);
    for (int k = 0; k < 2; k++) { const Vector3 c = cabPos(k, k == 0 ? u0 : 1.0f - u0); mdl::dynAddOut(gCabId, MatrixMultiply(MatrixRotateY(yawM), MatrixTranslate(c.x, c.y, c.z)), 0); }
}
bool cabinModel() { if (gCabId == -2) gCabId = mdl::item("cq_cabin"); return gCabId >= 0; }
void debugRide(float u, bool ride) {                      // для снимков: кабина 0 на доле пути u и стоит; ride - игрок в ней
    if (!gCab.ok) return;
    gCabHold = true; if (!ride) { gCabT = u <= 0 ? 1.0f : 0; if (u <= 0) return; }
    float lo = CAB_DWELL, hi = CAB_DWELL + cabMove();
    for (int i = 0; i < 40; i++) { const float mid = (lo + hi) * 0.5f; if (cabU0(mid) < u) lo = mid; else hi = mid; }
    gCabT = lo; if (ride) { gRide = 0; gRideFar = false; }
}

bool hasFlight() { return gOk && !gExits.empty(); }
V2 arrival(float& yaw) { if (gExits.empty()) { float x, z; start(x, z, yaw); return {x, z}; } yaw = gArrYaw; return gExits[0]; }
const std::vector<V2>& exits() { return gExits; }
V2 nearestExit(float wx, float wz, float& dist) {
    V2 best{CX, CZ}; dist = 1e9f;
    for (V2 e : gExits) { const float d = std::hypot(e.x - wx, e.z - wz); if (d < dist) { dist = d; best = e; } }
    return best;
}
const std::string& prompt() { return gPrompt; }
int takeFly() { int f = gFly; gFly = 0; return f; }
void update(Shop& shop, Vector3 player, bool walk, bool act) {
    gPrompt.clear();
    if (!walk || !gOk || !zone(player.x, player.z)) return;
    if (gInc.ok) {                                                  // шаг 5.77: монастырь Лоханьсы (罗汉寺) - приветствие у ворот и курильница во дворе
        static bool greeted = false;
        const float lx = player.x - CX, lz = player.z - CZ;
        if (!greeted && std::hypot(lx - gInc.gx, lz - gInc.gz) < 3.0f) { greeted = true; shop.notify("Монастырь Лоханьсы. Главный зал открыт — можно войти. У курильницы во дворе — E", 7.0f); }
        if (std::hypot(lx - gInc.bx, lz - gInc.bz) <= 3.4f) {
            gPrompt = TextFormat("курильница монастыря Лоханьсы: поставить благовония, %d ₽", INCENSE_FARE);
            if (!act) return;
            if (shop.money < INCENSE_FARE) { shop.notify(TextFormat("Благовония стоят %d ₽ — не хватает денег", INCENSE_FARE), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
            shop.money -= INCENSE_FARE; snd::play(snd::COIN, 0.5f);
            shop.notify(TextFormat("Три палочки благовоний поставлены в курильницу: −%d ₽", INCENSE_FARE), 5.0f);
            return;
        }
    }
    float d = 0; nearestExit(player.x, player.z, d);
    if (d > 3.6f) return;
    gPrompt = isl::ticket() == 6 ? "автобус в аэропорт Цзянбэй: домой, в Самару (обратный билет у вас)" : TextFormat("автобус в аэропорт Цзянбэй: домой, в Самару (билет %d ₽)", TICKET);
    if (!act) return;
    if (isl::ticket() != 6) {                                       // попали сюда без билета (меню F3) - обратный билет продаётся на месте
        if (shop.money < TICKET) { shop.notify(TextFormat("Билет до Самары стоит %d ₽ — не хватает денег", TICKET), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
        shop.money -= TICKET; snd::play(snd::COIN, 0.6f);
        shop.notify(TextFormat("Билет до Самары куплен: −%d ₽", TICKET), 4.0f);
    }
    gFly = 6; snd::play(snd::BEEP, 0.4f); shop.save();
}

void clampFly(float& x, float& y, float& z) {
    x = std::clamp(x, CX + gPlay[0] - 250.0f, CX + gPlay[2] + 250.0f);
    z = std::clamp(z, CZ + gPlay[1] - 250.0f, CZ + gPlay[3] + 250.0f);
    y = std::clamp(y, 1.0f, 700.0f);
}

// один шаг всех прохожих; заодно списки для машин: кого пропускать (шаг 5.79) - кроме тех, кто сам ждёт у перехода (шаг 5.80)
static void walkAll(V2 cam, float time, float dt) {
    gWalkNear.clear(); gWalkX.clear(); gWalkXBy.clear();
    for (size_t i = 0; i < gWalkActive && i < gWalkers.size(); i++) {
        Walker& w = gWalkers[i]; stepWalker(w, dt, time, w.px, w.pz, w.pa);
        if (w.want >= 0 || std::hypot(w.px - cam.x, w.pz - cam.z) > 240.0f) continue;
        if (gSeg[(size_t)w.seg].ctl > -2) { gWalkX.push_back({w.px, w.pz}); gWalkXBy.push_back(w.held); } else gWalkNear.push_back({w.px, w.pz});
    }
}
// шаг 5.69: прохожие. Днём - все, ночью (после 23:30 и до 6:30) - четверть. На слабом ПК (малая дальность людей) их меньше.
void collect(std::vector<ppl::Inst>& out, Vector3 cam, float time, float dt, float hour) {
    if (!gOk || gSeg.empty() || !zone(cam.x, cam.z)) return;
    const bool few = perf::T.peopleFar < 110.0f;                    // один прохожий на 4,5 м дорожек (на слабом ПК - на 15 м); шаг 5.71: дорожек стало больше
    // шаг 5.73: город стал втрое больше - прохожих больше (рисуются только ближние, так что на скорость это не влияет)
    // шаг 5.80: дорожек стало ещё больше (тротуары малых улиц, переходы) - чтобы людей на улице было столько же, верхняя граница выше
    const size_t want = (size_t)std::clamp(gSegLen / (few ? 15.0f : 4.5f), few ? 60.0f : 200.0f, few ? 300.0f : 2400.0f);      // шаг 5.84: город снова вырос - людей до 2400 (в 5.83 было 1500), чтобы на улицах было так же людно
    if (gWalkers.size() != want) initWalkers(want);
    const float far = std::clamp(perf::T.peopleFar * 0.8f, 55.0f, 120.0f);
    const bool night = hour < 6.5f || hour > 23.5f;
    const size_t active = night ? gWalkers.size() / 4 : gWalkers.size();
    gWalkActive = active; walkAll({cam.x - CX, cam.z - CZ}, time, std::min(dt, 0.1f));
    for (size_t i = 0; i < active; i++) {
        const Walker& w = gWalkers[i]; const float x = w.px, z = w.pz, ang = w.pa;
        const float wd = std::hypot(CX + x - cam.x, CZ + z - cam.z);
        if (wd > far) continue;
        ppl::Inst I; I.pos = {CX + x, floorY(CX + x, CZ + z), CZ + z}; I.ang = ang; I.sex = w.sex; I.look = w.look; I.old = w.old;
        I.clip = w.stand ? ppl::CLIP_IDLE : ppl::CLIP_WALK; I.t = time * w.speed / 1.3f + (float)(w.look % 7);
        out.push_back(I);
    }
}

bool selfTest(Shop* shop) {
    float sx, sz, yw; start(sx, sz, yw);
    const bool startFree = !blocked(sx, sz, 0.35f);
    const bool monBlocked = blocked(CX + 2.0f, CZ + 1.0f, 0.35f);
    const bool top = std::fabs(floorY(CX + 7.0f, CZ) - PLAT_H) < 0.01f;
    const float ax = std::cos(ROT), az = std::sin(ROT);            // по оси лестницы: проход свободен и пол поднимается
    const bool stairFree = !blocked(CX + ax * 11.2f, CZ + az * 11.2f, 0.35f) && floorY(CX + ax * 11.2f, CZ + az * 11.2f) > 0.5f && floorY(CX + ax * 11.2f, CZ + az * 11.2f) < 1.3f;
    const float bx = std::cos(ROT + 0.7854f), bz = std::sin(ROT + 0.7854f);      // между лестницами - цветник
    const bool bedBlocked = blocked(CX + bx * 11.2f, CZ + bz * 11.2f, 0.35f);
    int inWall = 0;
    for (const Wall& w : gWalls) { float cx = 0, cz = 0; const size_t n = w.p.size() / 2; for (size_t i = 0; i < n; i++) { cx += w.p[i * 2]; cz += w.p[i * 2 + 1]; } if (blocked(CX + cx / n, CZ + cz / n, 0.3f)) inWall++; }
    float x = sx, z = sz; int steps = 0;                             // пройти от старта к памятнику: должны упереться в площадку или подняться по лестнице, но не пройти сквозь памятник
    for (; steps < 2000; steps++) {
        const float dx = CX - x, dz = CZ - z, d = std::hypot(dx, dz); if (d < 0.2f) break;
        float nx = x + dx / d * 0.1f, nz = z + dz / d * 0.1f; const float ox = x, oz = z; walk(ox, oz, nx, nz, 0.35f);
        if (nx == ox && nz == oz) break;
        x = nx; z = nz;
    }
    const bool stopped = std::hypot(x - CX, z - CZ) > 4.9f;
    int have = 0; for (const Mdl& m : gMdl) if (mdl::has(m.name.c_str())) have++;
    // шаг 5.68, улица 2: четыре здания-модели на месте, по оси 民族路 можно пройти от площади до конца улицы, в дома не войти
    int heroes = 0; for (const Mdl& m : gMdl) if (m.name.rfind("cq_h_", 0) == 0 && mdl::has(m.name.c_str())) heroes++;
    float wx = CX + 30.0f, wz = CZ - 40.5f; int w2 = 0;                // идём вдоль оси (18,-24) -> (202,-277)
    const float tx = 184.0f / 312.8f, tz = -253.0f / 312.8f;
    for (; w2 < 2850; w2++) { float nx = wx + tx * 0.1f, nz = wz + tz * 0.1f; const float ox = wx, oz = wz; walk(ox, oz, nx, nz, 0.35f); if (std::hypot(nx - ox, nz - oz) < 0.02f) break; wx = nx; wz = nz; }
    const float st2 = std::hypot(wx - (CX + 30.0f), wz - (CZ - 40.5f));
    const bool heroWall = blocked(CX + 81.3f, CZ - 200.0f, 0.3f) && blocked(CX + 157.0f, CZ - 147.0f, 0.3f) && blocked(CX + 98.2f, CZ - 69.9f, 0.3f) && blocked(CX + 0.2f, CZ - 101.0f, 0.3f);
    const bool street2 = heroes >= 4 && st2 > 270.0f && heroWall && gProps.size() >= 12;
    // шаг 5.69, улица 3: ещё четыре здания-модели, по оси 邹容路 можно пройти от площади на запад, в дома не войти
    float vx = CX - 53.5f, vz = CZ - 27.1f; int w3 = 0;                // вдоль оси (-27,-13) -> (-173,-91)
    const float ux = -146.0f / 165.5f, uz = -78.0f / 165.5f;
    for (; w3 < 1300; w3++) { float nx = vx + ux * 0.1f, nz = vz + uz * 0.1f; const float ox = vx, oz = vz; walk(ox, oz, nx, nz, 0.35f); if (std::hypot(nx - ox, nz - oz) < 0.02f) break; vx = nx; vz = nz; }
    const float st3 = std::hypot(vx - (CX - 53.5f), vz - (CZ - 27.1f));
    const bool heroWall3 = blocked(CX - 237.8f, CZ - 59.0f, 0.3f) && blocked(CX - 110.0f, CZ - 110.0f, 0.3f) && blocked(CX - 60.8f, CZ + 24.9f, 0.3f) && blocked(CX - 90.1f, CZ + 4.8f, 0.3f);
    const bool street3 = heroes >= 8 && st3 > 120.0f && heroWall3 && gProps.size() >= 60;
    // шаг 5.70, улица 4: ещё три здания-модели, по оси 民权路 можно пройти от площади на юго-запад, в дома и подиумы не войти
    float qx = CX - 27.6f, qz = CZ + 43.7f; int w4 = 0;                // вдоль оси (-16,25) -> (-103,166)
    const float px = -87.0f / 165.7f, pz = 141.0f / 165.7f;
    for (; w4 < 1350; w4++) { float nx = qx + px * 0.1f, nz = qz + pz * 0.1f; const float ox = qx, oz = qz; walk(ox, oz, nx, nz, 0.35f); if (std::hypot(nx - ox, nz - oz) < 0.02f) break; qx = nx; qz = nz; }
    const float st4 = std::hypot(qx - (CX - 27.6f), qz - (CZ + 43.7f));
    const bool heroWall4 = blocked(CX - 57.5f, CZ + 148.5f, 0.3f) && blocked(CX - 172.5f, CZ + 176.7f, 0.3f) && blocked(CX - 156.5f, CZ + 78.0f, 0.3f) && blocked(CX - 199.0f, CZ + 142.0f, 0.3f) && blocked(CX - 145.0f, CZ + 62.0f, 0.3f);
    const bool street4 = heroes >= 11 && st4 > 125.0f && heroWall4 && gProps.size() >= 70;
    // шаг 5.71, улица 5: ещё два здания-модели; на 邹容路 к востоку от площади асфальт ниже мостовой, тротуар выше, ограждение у борта не пускает
    // на дорогу, а на тротуар и на асфальт встать можно
    const float roadY = floorY(CX + 118.3f, CZ + 67.5f), walkY = floorY(CX + 121.2f, CZ + 62.3f), paveY = floorY(CX + 60.0f, CZ + 33.5f);
    const bool railBlock = blocked(CX + 120.36f, CZ + 63.78f, 0.3f) && !blocked(CX + 118.3f, CZ + 67.5f, 0.3f) && !blocked(CX + 121.2f, CZ + 62.3f, 0.3f);
    const bool heroWall5 = blocked(CX + 151.2f, CZ + 50.9f, 0.3f) && blocked(CX + 45.0f, CZ + 55.0f, 0.3f) && blocked(CX - 10.0f, CZ + 80.0f, 0.3f);
    const bool street5 = heroes >= 13 && gFw > 0 && std::fabs(roadY - 0.06f) < 0.005f && std::fabs(walkY - 0.20f) < 0.005f && std::fabs(paveY - 0.08f) < 0.005f && railBlock && heroWall5 && gLines.size() >= 50;
    // прохожие: ни одна дорожка (ось и оба края) не проходит сквозь преграду; за 60 с ходьбы никто не оказался в стене
    int segBad = 0;
    for (const Seg& g : gSeg) for (float s = 0; s <= g.len; s += 1.0f) for (int k = -1; k <= 1; k++) {
        const float o = k < 0 ? -g.wl : k > 0 ? g.wr : 0.0f;
        if (blocked(CX + g.x0 + g.tx * s + g.tz * o, CZ + g.z0 + g.tz * s - g.tx * o, 0.2f)) { segBad++; std::printf("CQTEST дорожка прохожих занята: %.1f %.1f (начало %.1f %.1f)\n", g.x0 + g.tx * s + g.tz * o, g.z0 + g.tz * s - g.tx * o, g.x0, g.z0); }
    }
    int walkBad = 0, shown = 0;
    if (!gSeg.empty()) {
        initWalkers(120);
        for (int f = 0; f < 600; f++) for (Walker& w : gWalkers) { float wx2, wz2, a2; stepWalker(w, 0.1f, (float)f * 0.1f, wx2, wz2, a2); if (f % 20 == 0 && blocked(CX + wx2, CZ + wz2, 0.15f)) walkBad++; }
        std::vector<ppl::Inst> tmp; Vector3 camT = {CX - 40.0f, 1.7f, CZ - 20.0f}; collect(tmp, camT, 0.0f, 0.016f, 13.0f); shown = (int)tmp.size();
    }
    const bool people = gSeg.size() >= 12 && segBad == 0 && walkBad == 0 && shown > 0;
    int exitBad = 0;                                // шаг 5.72: остановки автобуса в аэропорт стоят на свободном месте
    for (V2 e : gExits) if (blocked(e.x, e.z, 0.3f)) exitBad++;
    { float ay = 0; V2 a = arrival(ay); if (blocked(a.x, a.z, 0.3f)) exitBad++; }
    // шесть зданий шага 5.72: модели на месте, внутрь не войти
    const bool heroWall6 = heroes >= 19 && blocked(CX + 290.6f, CZ + 32.9f, 0.3f) && blocked(CX + 188.7f, CZ - 50.2f, 0.3f) && blocked(CX + 90.5f, CZ - 9.5f, 0.3f) && blocked(CX + 231.7f, CZ - 84.4f, 0.3f)
                          && blocked(CX + 61.3f, CZ - 10.7f, 0.3f) && blocked(CX - 140.7f, CZ - 44.6f, 0.3f);
    const bool flight = !gExits.empty() && exitBad == 0 && heroWall6;
    // шаг 5.73, новые районы (набережная 洪崖洞 и 小什字): площадка шире, шесть зданий-моделей на месте, внутрь не войти,
    // на набережной и на 新华路 можно стоять, в реку не выйти
    const bool heroWall7 = heroes >= 25 && blocked(CX + 191.6f, CZ - 547.5f, 0.3f) && blocked(CX + 12.2f, CZ - 306.2f, 0.3f) && blocked(CX + 511.4f, CZ - 304.5f, 0.3f)
                          && blocked(CX + 579.0f, CZ - 305.4f, 0.3f) && blocked(CX + 261.1f, CZ + 110.1f, 0.3f) && blocked(CX + 394.8f, CZ - 316.4f, 0.3f);
    float rz = -470.0f; while (rz > -545.0f && blocked(CX - 100.0f, CZ + rz, 0.35f)) rz -= 0.5f;       // свободное место у набережной, оттуда - на север, к воде
    float rx = CX - 100.0f, rzz = CZ + rz; const float rz0 = rz;
    for (int k = 0; k < 1500; k++) { float nx = rx, nz = rzz - 0.1f; const float ox = rx, oz = rzz; walk(ox, oz, nx, nz, 0.35f); if (std::hypot(nx - ox, nz - oz) < 0.02f) break; rx = nx; rzz = nz; }
    const float riverStop = rzz - CZ;                                 // парапет у воды - около z = -546
    // шаг 5.74: берег теперь по OpenStreetMap - парапет стоит по кромке суши (у x = -100 это около z = -530), дальше вода
    const bool district7 = heroWall7 && gMdl.size() >= 200 && rz0 > -545.0f && riverStop > -640.0f && riverStop < rz0 - 3.0f && !blocked(CX + 430.0f, CZ - 238.0f, 0.3f);
    // шаг 5.74, мыс 朝天门: шесть зданий-моделей (来福士 - с башнями), по тротуару моста 千厮门大桥 можно перейти Цзялин,
    // с моста в воду не сойти, по мосту 东水门大桥 можно выйти на Янцзы
    const bool heroWall8 = heroes >= 31 && blocked(CX + 980.0f, CZ - 846.4f, 0.3f) && blocked(CX + 990.9f, CZ - 746.6f, 0.3f) && blocked(CX + 736.0f, CZ - 707.3f, 0.3f)
                          && blocked(CX + 863.9f, CZ - 661.3f, 0.3f) && blocked(CX + 954.0f, CZ - 680.6f, 0.3f) && blocked(CX + 1088.5f, CZ - 508.6f, 0.3f);
    const float qtx = -0.36618f, qtz = -0.93055f, qrx = 0.93055f, qrz = -0.36618f;                    // ось моста 千厮门 (297,5 -585,5) -> (-16,5 -1383,5) и вправо от неё
    float bx8 = CX + 297.5f + qtx * 80.0f + qrx * 10.4f, bz8 = CZ - 585.5f + qtz * 80.0f + qrz * 10.4f; const float bx0 = bx8, bz0 = bz8; int k8 = 0;
    for (; k8 < 4700; k8++) { float nx = bx8 + qtx * 0.1f, nz = bz8 + qtz * 0.1f; const float ox = bx8, oz = bz8; walk(ox, oz, nx, nz, 0.35f); if (std::hypot(nx - ox, nz - oz) < 0.02f) break; bx8 = nx; bz8 = nz; }
    const float bridgeWalk = std::hypot(bx8 - bx0, bz8 - bz0);
    float sx8 = CX + 297.5f + qtx * 300.0f + qrx * 10.4f, sz8 = CZ - 585.5f + qtz * 300.0f + qrz * 10.4f; const float sx0 = sx8, sz0 = sz8;      // с середины моста - вбок, к воде
    const float bridgeY = floorY(sx8, sz8);
    for (int k = 0; k < 100; k++) { float nx = sx8 + qrx * 0.1f, nz = sz8 + qrz * 0.1f; const float ox = sx8, oz = sz8; walk(ox, oz, nx, nz, 0.35f); if (std::hypot(nx - ox, nz - oz) < 0.02f) break; sx8 = nx; sz8 = nz; }
    const float bridgeSide = std::hypot(sx8 - sx0, sz8 - sz0);
    const bool yangtze = !blocked(CX + 1005.0f + 0.95721f * 300.0f, CZ - 163.0f + 0.28940f * 300.0f, 0.35f);        // точка на оси 东水门大桥 над Янцзы
    const bool district8 = heroWall8 && gMdl.size() >= 330 && bridgeWalk > 440.0f && bridgeSide < 2.0f && bridgeY > 0.15f && bridgeY < 0.25f && yangtze;
    // шаг 5.75: канатная дорога (поездка туда и обратно с настоящей покупкой билета), четыре здания-модели, площадка шире на юг и запад
    const bool heroWall9 = heroes >= 35 && blocked(CX + 555.7f, CZ - 61.8f, 0.3f) && blocked(CX + 142.7f, CZ + 300.2f, 0.3f) && blocked(CX - 447.0f, CZ + 324.0f, 0.3f) && blocked(CX - 560.0f, CZ + 330.0f, 0.3f);
    bool rideOk = false, rideFar = false; float rideClear = 1e9f, rideTime = 0, rideBack = 1e9f, rideMax = 0, rideWait = 0; long long ridePaid = 0;
    if (gCab.ok && shop && !blocked(CX + gCab.ex, CZ + gCab.ez, 0.35f)) {
        const long long money0 = shop->money; shop->money = std::max<long long>(shop->money, 100000); const long long m1 = shop->money;
        const float t0 = gCabT; gCabT = CAB_DWELL + 5.0f;                    // кабины в пути: сначала придётся подождать
        Vector3 pl = {CX + gCab.ex, 1.7f, CZ + gCab.ez};
        for (int i = 0; i < 1200 && !riding(); i++) { gPrompt.clear(); cable(*shop, pl, 0.5f, true, true); rideWait += 0.5f; }
        ridePaid = m1 - shop->money;
        for (int i = 0; i < 4000 && riding(); i++) {
            gPrompt.clear(); cable(*shop, pl, 0.25f, true, false); rideTime += 0.25f;
            if (!riding()) break;
            rideClear = std::min(rideClear, pl.y - CAB_EYE + 14.0f); rideMax = std::max(rideMax, std::hypot(pl.x - CX - gCab.ax, pl.z - CZ - gCab.az)); if (gRideFar) rideFar = true;
        }
        rideBack = std::hypot(pl.x - CX - gCab.ex, pl.z - CZ - gCab.ez);
        rideOk = !riding() && rideFar && ridePaid == CABLE_FARE && rideBack < 0.5f && rideClear > 20.0f && rideMax > 1000.0f && rideTime > 120.0f && rideTime < 420.0f && rideWait > 10.0f && rideWait < 30.0f;
        gRide = -1; gRideFar = false; gRideMsg.clear(); gPrompt.clear(); gCabT = t0; shop->money = money0;
    }
    const bool district9 = heroWall9 && rideOk && cabinModel() && gPlay[0] < -550.0f && gPlay[3] > 470.0f && gMdl.size() >= 430;
    // шаг 5.76: пять зданий-моделей внутри готового города и храмовый зал 大雄宝殿 (своя модель вместо типового дома)
    const bool heroWall10 = heroes >= 40 && blocked(CX + 502.8f, CZ - 5.0f, 0.3f) && blocked(CX - 250.8f, CZ + 185.2f, 0.3f) && blocked(CX - 326.7f, CZ + 107.0f, 0.3f)
                           && blocked(CX - 276.3f, CZ + 70.0f, 0.3f) && blocked(CX + 1013.1f, CZ - 675.7f, 0.3f);
    bool temple = mdl::has("cq_b1309512032");               // шаг 5.78: зал переставлен и увеличен - занятость проверяется точками Q карты (ниже)

    // шаг 5.77: монастырь 罗汉寺 (ворота, двор, зал, в который можно войти) и четыре здания-модели: 地王广场 и три жилые башни
    const bool heroWall11 = heroes >= 44 && blocked(CX + 133.2f, CZ - 300.0f, 0.3f) && blocked(CX + 696.0f, CZ + 62.1f, 0.3f) && blocked(CX + 371.4f, CZ - 612.6f, 0.3f) && blocked(CX + 466.9f, CZ - 640.3f, 0.3f);
    // шаг 5.78: монастырь повёрнут к улице и увеличен; точки и путь проверки записывает генератор (строки Q и QW карты)
    int lhPts = 0, lhBad = 0; float hallY = 0, stairY = 0;
    for (const TestPt& t : gTestPts) {
        const float fy = floorY(CX + t.x, CZ + t.z); const bool bl = blocked(CX + t.x, CZ + t.z, 0.3f); lhPts++;
        const bool good = t.blocked ? bl : (!bl && fy >= t.y0 && fy <= t.y1);
        if (!good) { lhBad++; std::printf("CQTEST точка монастыря %s: занято %d, пол %.2f (ждали занято %d, пол %.2f..%.2f)\n", t.tag.c_str(), (int)bl, fy, t.blocked, t.y0, t.y1); }
        if (t.tag == "inside") hallY = fy;
        if (t.tag == "stair") stairY = fy;
    }
    const bool luohan = mdl::has("cq_luohan") && gInc.ok && lhPts >= 14 && lhBad == 0;
    temple = temple && luohan;
    const bool district10 = heroWall10 && temple;
    // путь пешком: от площади через ворота, вокруг курильницы, по ступеням в зал и вокруг алтаря (шаги по 0,1 м, как у игрока)
    float lhWalk = 0; bool lhIn = gTestWalk.size() >= 5;
    if (lhIn) {
        float px = CX + gTestWalk[0].x, pz = CZ + gTestWalk[0].y, want = 0;
        for (size_t i = 1; i < gTestWalk.size(); i++) want += std::hypot(gTestWalk[i].x - gTestWalk[i - 1].x, gTestWalk[i].y - gTestWalk[i - 1].y);
        for (size_t i = 1; i < gTestWalk.size() && lhIn; i++) {
            const float tx = CX + gTestWalk[i].x, tz = CZ + gTestWalk[i].y; int n = 0;
            for (; n < 900 && std::hypot(tx - px, tz - pz) > 0.25f; n++) {
                const float d = std::hypot(tx - px, tz - pz), ox = px, oz = pz; px += (tx - px) / d * 0.1f; pz += (tz - pz) / d * 0.1f; walk(ox, oz, px, pz, 0.3f); lhWalk += std::hypot(px - ox, pz - oz);
            }
            if (std::hypot(tx - px, tz - pz) > 0.25f) { lhIn = false; std::printf("CQTEST путь в монастырь: застрял перед точкой %d\n", (int)i); }
        }
        lhIn = lhIn && floorY(px, pz) > 1.5f && lhWalk > want * 0.95f && lhWalk < want * 1.15f;
    }
    // шаг 5.78: машины на стоянках стоят на земле и не висят в домах; скамеек, кустов и бамбука хватает
    int parkedBad = 0, benches = 0, plants = 0;
    for (const Parked& c : gParked) if (floorY(CX + c.x, CZ + c.z) > 0.12f) parkedBad++;
    for (const Prop& p : gProps) { if (p.kind == "bench") benches++; else if (p.kind != "tree" && p.kind != "bin" && mdl::has(p.kind.c_str())) plants++; }
    const bool district12 = gParked.size() >= 100 && parkedBad == 0 && benches >= 300 && plants >= 40;
    // шаг 5.79: дороги для машин лежат на асфальте, светофоры не дают зелёный двум направлениям сразу и пешеходам вместе с машинами;
    // машины шесть раз по две минуты ездят в разных концах города: не выезжают на тротуар, не стоят друг в друге, не едут на красный
    int roadBad = 0, roadOff = 0, roadPts = 0, sigBad = 0, sigClash = 0, sigEnds = 0;
    for (const RoadE& r : gRoads) {
        if (r.len < 0.5f || r.a < 0 || r.b < 0) roadBad++;
        for (int e = 0; e < 2; e++) { if (r.ctl[e] >= (int)gSig.size()) sigBad++; if (r.ctl[e] >= 0) sigEnds++; }
        for (const auto& xr : r.xs) if (xr.second < 0 || xr.second >= (int)gSig.size() || xr.first < 0 || xr.first > r.len) sigBad++;
        for (float q = 3.0f; q < r.len - 3.0f; q += 5.0f) { V2 t; const V2 pt = roadAt(r, q, t); roadPts++; if (floorY(CX + pt.x, CZ + pt.z) > 0.13f) roadOff++; }
    }
    for (const Head& hd : gHeadV) if (hd.ctl < 0 || hd.ctl >= (int)gSig.size()) sigBad++;
    for (const Head& hd : gHeadP) if (hd.ctl < 0 || hd.ctl >= (int)gSig.size()) sigBad++;
    for (size_t c = 0; c < gSig.size(); c++) for (float t = 0; t < 60.0f; t += 0.25f) {
        const int a0 = sigCar((int)c, 0, t), a1 = sigCar((int)c, 1, t);
        if (gSig[c].kind == 0) { if (a0 != 2 && a1 != 2) sigClash++; if ((sigWalk((int)c, 0, t) && a0 != 2) || (sigWalk((int)c, 1, t) && a1 != 2)) sigClash++; }
        else if (sigWalk((int)c, 0, t) && a0 != 2) sigClash++;
    }
    int laneCut = 0, gapLong = 0, crossN = 0; for (const RoadE& r : gRoads) { crossN += (int)r.cx.size(); if (r.lane0 > 0) laneCut++; if (r.hold[0] > 12.0f || r.hold[1] > 12.0f) gapLong++; }
    std::printf("CQTEST дороги: без левой полосы %d, с дальним местом ожидания у перекрёстка %d, пересечений без узла %d\n", laneCut, gapLong, crossN);
    carTypes(); gCarStat = CarStat(); int carsNow = 0; long xSamples = 0, xBlocked = 0; int xWaiting = 0, xOn = 0;
    if (const char* e = getenv("CQSEED")) gSeed = (unsigned)atoi(e);                // для отладки: другой набор случайных чисел
    if (!gRoads.empty() && gCarTypes[0] >= 0) {
        static const float SPOT_N[6][2] = {{0, 0}, {450, -200}, {-300, 200}, {800, -100}, {300, -600}, {900, -700}};
        static const float SPOT_S[6][2] = {{60, 700}, {-150, 880}, {-400, 900}, {450, 490}, {-100, 520}, {300, 620}};      // шаг 5.83: CQSPOTS=south - те же 12 минут в шести местах нового района
        static const float SPOT_W[6][2] = {{-981, -170}, {-666, 957}, {-1359, 668}, {-778, 377}, {-1351, -592}, {-1292, 183}};      // шаг 5.84: запад
        static const float SPOT_W2[6][2] = {{-2425, 718}, {-2366, 392}, {-2208, -781}, {-1990, -398}, {-1758, 136}, {-1516, 387}};      // шаг 5.85: новый запад
        static const float SPOT_W3[6][2] = {{-2650, -300}, {-2700, 600}, {-2550, 300}, {-2750, -600}, {-2600, 800}, {-2480, -150}};      // шаг 5.86: самая западная полоса x < -2450 м
        const char* spotEnv = getenv("CQSPOTS"); const bool spotSouth = spotEnv && std::string(spotEnv) == "south", spotWest = spotEnv && std::string(spotEnv) == "west", spotWest2 = spotEnv && std::string(spotEnv) == "west2", spotWest3 = spotEnv && std::string(spotEnv) == "west3";
        const float (*SPOT)[2] = spotSouth ? SPOT_S : spotWest3 ? SPOT_W3 : spotWest2 ? SPOT_W2 : spotWest ? SPOT_W : SPOT_N;
        if (spotSouth) std::printf("CQTEST места проверки движения: юг (CQSPOTS=south)\n");
        if (spotWest) std::printf("CQTEST места проверки движения: запад (CQSPOTS=west)\n");
        if (spotWest2) std::printf("CQTEST места проверки движения: новый запад (CQSPOTS=west2)\n");
        if (spotWest3) std::printf("CQTEST места проверки движения: самый запад (CQSPOTS=west3)\n");
        const std::vector<V2> keepWalk = gWalkNear; gWalkNear.clear(); gWalkX.clear(); gWalkXBy.clear(); float tt = 0;
        // шаг 5.80: прохожие идут вместе с машинами - переходят по зебрам и ждут зелёного; машины их пропускают
        initWalkers(2400); gWalkActive = gWalkers.size(); gWalkTest = true; gWalkStat = WalkStat(); gXUsed.assign(gSeg.size(), 0);
        for (int sp = 0; sp < 6; sp++) {
            gCars.clear();
            for (int st = 0; st < 2400; st++, tt += 0.05f) {
                gWalkNear.clear(); gWalkX.clear(); gWalkXBy.clear();
                for (Walker& w : gWalkers) {
                    float wx2, wz2, a2; stepWalker(w, 0.05f, tt, wx2, wz2, a2);
                    if (std::hypot(wx2 - SPOT[sp][0], wz2 - SPOT[sp][1]) < 240.0f && w.want < 0) { if (gSeg[(size_t)w.seg].ctl > -2) { gWalkX.push_back({wx2, wz2}); gWalkXBy.push_back(w.held); } else gWalkNear.push_back({wx2, wz2}); }
                    if (st % 40 == 0 && gSeg[(size_t)w.seg].ctl > -2) { xSamples++; if (blocked(CX + wx2, CZ + wz2, 0.15f)) xBlocked++; }
                }
                stepCars({SPOT[sp][0], SPOT[sp][1]}, {1e6f, 1e6f}, tt, 0.05f, st == 0, true);
            }
            for (const MCar& c : gCars) if (c.road >= 0) carsNow++;
        }
        for (const Walker& w : gWalkers) { if (w.want >= 0) xWaiting++; if (gSeg[(size_t)w.seg].ctl > -2) xOn++; }
        gWalkTest = false; gCars.clear(); gWalkNear = keepWalk; gWalkX.clear(); gWalkXBy.clear(); gWalkers.clear();
    }
    int sigModels = 0; for (const char* nm : {"cq_sig_g", "cq_sig_y", "cq_sig_r", "cq_sig_pg", "cq_sig_pr"}) if (mdl::item(nm) >= 0) sigModels++;
    const float carV = gCarStat.samples ? (float)(gCarStat.vsum / (double)gCarStat.samples) : 0.0f;
    const bool district13 = gRoads.size() >= 300 && roadBad == 0 && sigBad == 0 && sigClash == 0 && roadOff * 50 <= roadPts && gHeadV.size() >= 150 && gHeadP.size() >= 300 && sigModels == 5
                            && gCarStat.samples > 50000 && carV > 2.0f && gCarStat.off * 100 <= gCarStat.samples && gCarStat.overlap * 500 <= gCarStat.samples && gCarStat.red == 0 && gCarStat.turns > 200 && gCarStat.lines > 50;
    std::printf("CQTEST шаг 5.79: roads=%d road_m=%.0f road_bad=%d road_off=%d/%d signals=%d sig_ends=%d heads=%d+%d sig_bad=%d sig_clash=%d sig_models=%d car_samples=%ld car_v=%.1f car_off=%ld car_overlap=%ld stop_lines=%ld red_run=%ld turns=%ld yellow_go=%ld held=%ld jam=%ld gone=%ld placed=%ld stuck_max=%.0f cars_now=%d district13=%d\n",
                (int)gRoads.size(), gRoadLen, roadBad, roadOff, roadPts, (int)gSig.size(), sigEnds, (int)gHeadV.size(), (int)gHeadP.size(), sigBad, sigClash, sigModels, gCarStat.samples, carV, gCarStat.off, gCarStat.overlap, gCarStat.lines, gCarStat.red, gCarStat.turns, gCarStat.commit, gCarStat.held, gCarStat.jam, gCarStat.gone, gCarStat.placed, gCarStat.stuckMax, carsNow, (int)district13);
    int xN = 0, xSig = 0, xUsed = 0, xLoose = 0; float xLenMax = 0, xLen = 0;      // шаг 5.80: переходы для прохожих
    for (size_t i = 0; i < gSeg.size(); i++) {
        const Seg& g = gSeg[i]; if (g.ctl <= -2) continue;
        xN++; xSig += g.ctl >= 0; xLen += g.len; xLenMax = std::max(xLenMax, g.len); if (i < gXUsed.size() && gXUsed[i]) xUsed++;
        if (gAdj[(size_t)g.a].size() < 2 || gAdj[(size_t)g.b].size() < 2 || g.ctl >= (int)gSig.size()) { xLoose++; std::printf("CQTEST переход без продолжения: %.1f %.1f - %.1f %.1f\n", g.x0, g.z0, g.x1, g.z1); }
    }
    const bool district14 = district13 && xN >= 150 && xLoose == 0 && xBlocked == 0 && gWalkStat.enter >= 300 && gWalkStat.sig >= 150 && gWalkStat.red == 0 && gWalkStat.late * 1000 <= gWalkStat.steps && gCarStat.hit == 0
                            && gWalkStat.done + xOn >= gWalkStat.enter && xUsed * 2 >= xN;
    std::printf("CQTEST шаг 5.80: crossings=%d signalled=%d cross_m=%.0f cross_max=%.1f loose=%d used=%d entered=%ld on_signal=%ld on_red=%ld late=%ld/%ld finished=%ld on_now=%d waiting_now=%d gave_up=%ld waited=%ld wait_mean=%.1f wait_max=%.0f x_blocked=%ld/%ld car_hit=%ld district14=%d\n",
                xN, xSig, xLen, xLenMax, xLoose, xUsed, gWalkStat.enter, gWalkStat.sig, gWalkStat.red, gWalkStat.late, gWalkStat.steps, gWalkStat.done, xOn, xWaiting, gWalkStat.gaveUp, gWalkStat.waits, gWalkStat.waits ? (float)(gWalkStat.waitSum / (double)gWalkStat.waits) : 0.0f, gWalkStat.waitMax, xBlocked, xSamples, gCarStat.hit, (int)district14);
    // шаг 5.81: сеть дорожек - одно целое, а не сотни кусков; переходов больше; у «зебры» через две проезжие части машины останавливаются на обеих
    std::vector<int> par(gNode.size()); for (size_t i = 0; i < par.size(); i++) par[i] = (int)i;
    auto root = [&](int i) { while (par[(size_t)i] != i) { par[(size_t)i] = par[(size_t)par[(size_t)i]]; i = par[(size_t)i]; } return i; };
    for (const Seg& g : gSeg) par[(size_t)root(g.a)] = root(g.b);
    std::vector<float> partLen(gNode.size(), 0.0f); float netLen = 0, netMain = 0; int netParts = 0, deadEnds = 0, rxN = 0;
    for (const Seg& g : gSeg) { partLen[(size_t)root(g.a)] += g.len; netLen += g.len; }
    for (float v : partLen) if (v > 0) { netParts++; netMain = std::max(netMain, v); }
    for (const auto& a : gAdj) if (a.size() == 1) deadEnds++;
    for (const RoadE& r : gRoads) rxN += (int)r.xs.size();
    // шаг 5.84: предел числа отдельных частей сети растёт вместе с городом - 1,1 части на километр дорожек (это 80 при длине дорожек шага 5.83)
    const bool district15 = district14 && xN >= 250 && (float)netParts <= std::max(80.0f, netLen * 0.0011f) && netMain >= 0.7f * netLen && rxN >= 50 && gWalkStat.back * 4 <= gWalkStat.ends;
    std::printf("CQTEST шаг 5.81: crossings=%d path_m=%.0f net_parts=%d net_main=%.1f%% dead_ends=%d node_passes=%ld turned_back=%ld car_stops_at_crossings=%d district15=%d\n",
                xN, netLen, netParts, netLen > 0 ? 100.0f * netMain / netLen : 0.0f, deadEnds, gWalkStat.ends, gWalkStat.back, rxN, (int)district15);
    // шаг 5.82: машины не стоят на «зебре»
    int zxN = 0; for (const RoadE& r : gRoads) zxN += (int)(r.zx[0].size() + r.zx[1].size());
    const bool district16 = district15 && zxN >= 250 && gCarStat.keep > 0 && (double)gCarStat.zeb * 0.05 <= 450.0;      // без правил шага машины стояли на «зебрах» 688-908 с за прогон
    std::printf("CQTEST шаг 5.82: zebra_zones=%d on_zebra_s=%.0f on_zebra_walk_s=%.0f through_car=%ld kept_clear=%ld district16=%d\n",
                zxN, (double)gCarStat.zeb * 0.05, (double)gCarStat.zebWalk * 0.05, gWalkStat.thru, gCarStat.keep, (int)district16);
    // шаг 5.83: «весь остров» - юг полуострова до берега Янцзы; дальние берега только вид: с дальнего конца каждого моста
    // идём во все стороны по 60 м - за конец полотна и за ограждение выйти нельзя
    int southMdl = 0, southWalls = 0, southRoads = 0, southX = 0;
    for (const Mdl& m : gMdl) if (m.far <= 0 && m.z > 480.0f && m.name.rfind("cq_b", 0) == 0) southMdl++;
    for (const Wall& w : gWalls) if (w.p.size() >= 2 && w.p[1] > 480.0f) southWalls++;
    for (const RoadE& r : gRoads) if (r.p.size() >= 4 && r.p[(r.p.size() / 4) * 2 + 1] > 480.0f) southRoads++;
    for (const Seg& g : gSeg) if (g.ctl > -2 && (g.z0 + g.z1) * 0.5f > 480.0f) southX++;
    float farOver = -1e9f, farSide = -1e9f; int farWalks = 0;
    for (const BrEnd& b : gBrEnd) {
        for (int sd = -1; sd <= 1; sd += 2) {
            const float sx = CX + b.ax + b.tx * (b.s1 - 3.0f) - b.tz * (float)sd * (b.half - 1.6f), sz = CZ + b.az + b.tz * (b.s1 - 3.0f) + b.tx * (float)sd * (b.half - 1.6f);
            if (blocked(sx, sz, 0.35f)) { farOver = 1e9f; continue; }                    // до конца моста дойти можно
            for (int a = 0; a < 24; a++) {
                const float dx = std::cos((float)a * 0.2617994f) * 0.1f, dz = std::sin((float)a * 0.2617994f) * 0.1f; float x1 = sx, z1 = sz;
                for (int i = 0; i < 600; i++) {
                    float nx = x1 + dx, nz = z1 + dz; const float ox = x1, oz = z1; walk(ox, oz, nx, nz, 0.35f);
                    if (std::hypot(nx - ox, nz - oz) < 0.02f) break;
                    x1 = nx; z1 = nz;
                    const float rx1 = x1 - CX - b.ax, rz1 = z1 - CZ - b.az;
                    farOver = std::max(farOver, rx1 * b.tx + rz1 * b.tz - b.s1); farSide = std::max(farSide, std::fabs(-rx1 * b.tz + rz1 * b.tx) - b.half);
                }
                farWalks++;
            }
        }
    }
    const bool district17 = district16 && gPlay[3] > 1100.0f && southMdl >= 100 && southWalls >= 100 && southRoads >= 40 && southX >= 20
                            && (int)gBrEnd.size() == 2 && farWalks == 96 && farOver <= 0.0f && farSide <= 0.0f;
    std::printf("CQTEST шаг 5.83: play_south=%.0f south_models=%d south_walls=%d south_roads=%d south_crossings=%d bridge_ends=%d far_walks=%d far_over=%.2f far_side=%.2f district17=%d\n",
                gPlay[3], southMdl, southWalls, southRoads, southX, (int)gBrEnd.size(), farWalks, farOver, farSide, (int)district17);
    // шаг 5.84: «весь остров», запад - от прежней кромки x = -560 м до x = -1500 м; мосты 黄花园大桥 и 重庆长江大桥 только для вида:
    // от берега идём по оси моста и по четырём линиям рядом - по полосе полотна дальше 8 м за место, где ось пересекает берег,
    // пройти нельзя (берег подходит к мостам наискось: по краям полотна суша выступает на 4-6 м дальше, чем на оси)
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
            for (float back = 8.0f; back <= 40.0f; back += 1.0f) {                // с 8 м: ближе по краям полотна уже откос за парапетом
                float x1 = CX + b.ax + b.tx * (b.wa - back) - b.tz * off, z1 = CZ + b.az + b.tz * (b.wa - back) + b.tx * off;
                if (blocked(x1, z1, 0.35f)) continue;
                for (int i = 0; i < 800; i++) {
                    float nx = x1 + b.tx * 0.1f, nz = z1 + b.tz * 0.1f; const float ox = x1, oz = z1; walk(ox, oz, nx, nz, 0.35f);
                    if (std::hypot(nx - ox, nz - oz) < 0.02f) break;
                    x1 = nx; z1 = nz;
                    const float rx1 = x1 - CX - b.ax, rz1 = z1 - CZ - b.az;                 // считаются только точки в полосе полотна: вдоль берега в сторону идти можно
                    if (std::fabs(-rx1 * b.tz + rz1 * b.tx) <= b.half) vbOver = std::max(vbOver, rx1 * b.tx + rz1 * b.tz - b.wa);
                }
                got++; vbStarts++; break;
            }
        }
        if (got > 0) vbBridges++;
    }
    const bool district18 = district17 && gPlay[0] < -1450.0f && westMdl >= 150 && westWalls >= 150 && westRoads >= 60 && westX >= 30
                            && (int)gVBr.size() == 2 && vbBridges == 2 && vbOver <= 8.0f;
    std::printf("CQTEST шаг 5.84: play_west=%.0f west_models=%d west_walls=%d west_roads=%d west_crossings=%d view_bridges=%d shore_walks=%d onto_bridge=%.2f district18=%d\n",
                gPlay[0], westMdl, westWalls, westRoads, westX, (int)gVBr.size(), vbStarts, vbOver, (int)district18);
    // шаг 5.85: следующий западный район x=-1500..-2450 м; отдельные счётчики обеспечивают реальное покрытие новой кромки.
    int west2Mdl = 0, west2Walls = 0, west2Roads = 0, west2X = 0;
    for (const Mdl& m : gMdl) if (m.far <= 0 && m.x < -1500.0f && m.name.rfind("cq_b", 0) == 0) west2Mdl++;
    for (const Wall& w : gWalls) if (w.p.size() >= 2 && w.p[0] < -1500.0f) west2Walls++;
    for (const RoadE& r : gRoads) if (r.p.size() >= 4 && r.p[(r.p.size() / 4) * 2] < -1500.0f) west2Roads++;
    for (const Seg& g : gSeg) if (g.ctl > -2 && (g.x0 + g.x1) * 0.5f < -1500.0f) west2X++;
    const bool district19 = district18 && gPlay[0] < -2400.0f && west2Mdl >= 450 && west2Walls >= 800 && west2Roads >= 250 && west2X >= 130;
    int west3Mdl = 0, west3Walls = 0, west3Roads = 0, west3X = 0;
    for (const Mdl& m : gMdl) if (m.far <= 0 && m.x < -2450.0f && m.name.rfind("cq_b", 0) == 0) west3Mdl++;
    for (const Wall& w : gWalls) if (w.p.size() >= 2 && w.p[0] < -2450.0f) west3Walls++;
    for (const RoadE& r : gRoads) if (r.p.size() >= 4 && r.p[(r.p.size() / 4) * 2] < -2450.0f) west3Roads++;
    for (const Seg& g : gSeg) if (g.ctl > -2 && (g.x0 + g.x1) * 0.5f < -2450.0f) west3X++;
    // В полосе x < -2450 м нет зданий OSM (ни моделей, ни контуров): поэтому порог моделей не задан.
    const bool district20 = district19 && gPlay[0] < -2750.0f && west3Walls >= 50 && west3Roads >= 20 && west3X >= 10;
    std::printf("CQTEST шаг 5.86: play_west=%.0f west3_models=%d west3_walls=%d west3_roads=%d west3_crossings=%d district20=%d\n",
                gPlay[0], west3Mdl, west3Walls, west3Roads, west3X, (int)district20);
    std::printf("CQTEST шаг 5.85: play_west=%.0f west2_models=%d west2_walls=%d west2_roads=%d west2_crossings=%d district19=%d\n",
                gPlay[0], west2Mdl, west2Walls, west2Roads, west2X, (int)district19);
    long long incPaid = 0; bool incense = gInc.ok;
    if (shop && gInc.ok) {                                              // благовония: подсказка у курильницы и плата
        const long long money0 = (long long)shop->money; if (shop->money < 1000) shop->money = 1000; const long long m1 = (long long)shop->money;
        const Vector3 pl = {CX + gInc.bx + 2.2f, 1.7f, CZ + gInc.bz};
        update(*shop, pl, true, false); const bool hint = !gPrompt.empty();
        update(*shop, pl, true, true); incPaid = m1 - (long long)shop->money;
        update(*shop, {CX + gInc.bx + 12.0f, 1.7f, CZ + gInc.bz}, true, true); const bool farOk = m1 - (long long)shop->money == incPaid;
        incense = hint && farOk && incPaid == INCENSE_FARE && gFly == 0; gPrompt.clear(); shop->money = money0;
    }
    const bool district11 = heroWall11 && luohan && lhIn && incense;
    const bool pass = district20 && district19 && district18 && district17 && district16 && district15 && district14 && district13 && district12 && district11 && district10 && district9 && district8 && district7 && flight && gOk && startFree && monBlocked && top && stairFree && bedBlocked && stopped && inWall >= (int)gWalls.size() * 9 / 10 && have == (int)gMdl.size() && gMdl.size() >= 30 && street2 && street3 && street4 && street5 && people;
    std::printf("CQTEST models=%d/%d walls=%d in_wall=%d circles=%d start_free=%d mon_blocked=%d top=%d stair=%d bed=%d stop_at=%.1f heroes=%d street2_walk=%.0f hero_walls=%d street3_walk=%.0f hero_walls3=%d street4_walk=%.0f hero_walls4=%d road_y=%.2f walk_y=%.2f rails=%d rail_block=%d hero_walls5=%d props=%d paths=%d path_bad=%d walk_bad=%d people_near=%d exits=%d exit_bad=%d hero_walls6=%d hero_walls7=%d river_stop=%.1f district7=%d hero_walls8=%d bridge_walk=%.0f bridge_side=%.1f bridge_y=%.2f yangtze=%d district8=%d hero_walls9=%d ride_paid=%lld ride_wait=%.0f ride_time=%.0f ride_clear=%.1f ride_max=%.0f ride_back=%.2f ride=%d district9=%d hero_walls10=%d temple=%d district10=%d hero_walls11=%d hall_y=%.2f stair_y=%.2f luohan=%d luohan_walk=%.0f luohan_in=%d incense_paid=%lld incense=%d district11=%d luohan_pts=%d luohan_bad=%d parked=%d parked_bad=%d benches=%d plants=%d district12=%d %s\n",
                have, (int)gMdl.size(), (int)gWalls.size(), inWall, (int)gCirc.size(), (int)startFree, (int)monBlocked, (int)top, (int)stairFree, (int)bedBlocked, std::hypot(x - CX, z - CZ), heroes, st2, (int)heroWall, st3, (int)heroWall3, st4, (int)heroWall4, roadY, walkY, (int)gLines.size(), (int)railBlock, (int)heroWall5, (int)gProps.size(), (int)gSeg.size(), segBad, walkBad, shown, (int)gExits.size(), exitBad, (int)heroWall6, (int)heroWall7, riverStop, (int)district7, (int)heroWall8, bridgeWalk, bridgeSide, bridgeY, (int)yangtze, (int)district8, (int)heroWall9, ridePaid, rideWait, rideTime, rideClear, rideMax, rideBack, (int)rideOk, (int)district9, (int)heroWall10, (int)temple, (int)district10, (int)heroWall11, hallY, stairY, (int)luohan, lhWalk, (int)lhIn, incPaid, (int)incense, (int)district11, lhPts, lhBad, (int)gParked.size(), parkedBad, benches, plants, (int)district12, pass ? "PASS" : "FAIL");
    return pass;
}

}
