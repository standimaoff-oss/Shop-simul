// ShopSim - живые улицы (шаг 5.4): машины, пешеходы, припаркованные машины
#include "traffic.h"
#include "models.h"
#include "plat.h"
#include "raymath.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <queue>
#include <cstdarg>

namespace traffic {
namespace {

struct Rng {
    uint32_t s = 2463534242u;
    uint32_t u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (u() >> 8) * (1.0f / 16777216.0f); }
    float r(float a, float b) { return a + (b - a) * f(); }
};

inline V2 sub(V2 a, V2 b) { return {a.x - b.x, a.z - b.z}; }
inline V2 add(V2 a, V2 b) { return {a.x + b.x, a.z + b.z}; }
inline V2 mul(V2 a, float k) { return {a.x * k, a.z * k}; }
inline float dot(V2 a, V2 b) { return a.x * b.x + a.z * b.z; }
inline float crs(V2 a, V2 b) { return a.x * b.z - a.z * b.x; }
inline float len(V2 a) { return std::sqrt(a.x * a.x + a.z * a.z); }
inline V2 nrm(V2 a) { float l = len(a); return l > 1e-6f ? V2{a.x / l, a.z / l} : V2{0, 1}; }
inline V2 rightOf(V2 t) { return {-t.z, t.x}; }      // правая сторона по ходу движения (x - вправо, z - вниз на карте)

// ------------------------------------------------------------------ сеть дорог
struct Edge {
    int a = -1, b = -1, cls = 0, lanes = 1, oneway = 0;
    float w = 4, len = 0;
    bool link = false;              // добавленная связка между тупиками пешеходных дорожек
    std::vector<V2> p;
    std::vector<float> cum;
};
struct Occ { int car; V2 d; bool straight; };
struct Node {
    V2 p{0, 0};
    std::vector<int> e;             // ребро * 2 + (0 - узел в начале ребра, 1 - в конце)
    bool exit = false;              // дорога уходит за край карты
    float r = 3;                    // радиус перекрёстка
    std::vector<Occ> occ;           // кто сейчас проезжает перекрёсток
};
struct Graph {
    std::vector<Node> nodes;
    std::vector<Edge> edges;
    std::vector<float> wcum;        // накопленные веса рёбер для случайного выбора места
};

void finishEdge(Edge& e) {
    e.cum.assign(e.p.size(), 0.0f);
    for (size_t i = 1; i < e.p.size(); i++) e.cum[i] = e.cum[i - 1] + len(sub(e.p[i], e.p[i - 1]));
    e.len = e.cum.back();
}

template <class Pred>
void buildGraph(const City& city, Graph& g, Pred use) {
    auto key = [](V2 p) { return std::make_pair((int)std::lround(p.x * 2), (int)std::lround(p.z * 2)); };
    std::map<std::pair<int, int>, int> cnt, id;
    for (const Road& r : city.roads) {
        if (!use(r) || r.pts.size() < 2) continue;
        std::map<std::pair<int, int>, int> seen;
        for (V2 p : r.pts) if (!seen[key(p)]++) cnt[key(p)]++;
    }
    auto nodeAt = [&](V2 p) {
        auto k = key(p);
        auto it = id.find(k);
        if (it != id.end()) return it->second;
        Node n; n.p = p;
        g.nodes.push_back(n);
        return id[k] = (int)g.nodes.size() - 1;
    };
    for (const Road& r : city.roads) {
        if (!use(r) || r.pts.size() < 2) continue;
        size_t start = 0;
        for (size_t i = 1; i < r.pts.size(); i++) {
            bool isNode = i + 1 == r.pts.size() || cnt[key(r.pts[i])] > 1;
            if (!isNode) continue;
            Edge e;
            e.cls = r.cls; e.w = r.w; e.lanes = r.lanes; e.oneway = r.oneway;
            for (size_t k = start; k <= i; k++)
                if (e.p.empty() || len(sub(r.pts[k], e.p.back())) > 0.05f) e.p.push_back(r.pts[k]);
            start = i;
            if (e.p.size() < 2) continue;
            finishEdge(e);
            e.a = nodeAt(e.p.front()); e.b = nodeAt(e.p.back());
            if (e.a == e.b) continue;
            int ei = (int)g.edges.size();
            g.nodes[e.a].e.push_back(ei * 2);
            g.nodes[e.b].e.push_back(ei * 2 + 1);
            g.edges.push_back(std::move(e));
        }
    }
    for (Node& n : g.nodes) {
        bool atEdge = n.p.x < city.minx + 4 || n.p.x > city.maxx - 4 || n.p.z < city.minz + 4 || n.p.z > city.maxz - 4;
        n.exit = atEdge && n.e.size() == 1;
        float mw = 0;
        for (int c : n.e) mw = std::max(mw, g.edges[c / 2].w);
        n.r = n.e.size() <= 2 ? 2.0f : std::clamp(mw * 0.5f + 2.5f, 5.0f, 10.5f);
    }
}

// точка и направление на ребре: s - путь от начала по ходу движения (dir 1 - от конца к началу),
// off - смещение вправо по ходу. У изломов дороги направление сглаживается, чтобы полоса шла без скачков.
void evalEdge(const Edge& e, int dir, float s, float off, V2& pos, V2& tan) {
    float d = std::clamp(dir ? e.len - s : s, 0.0f, e.len);
    size_t n = e.p.size();
    size_t i = std::upper_bound(e.cum.begin(), e.cum.end(), d) - e.cum.begin();
    i = std::clamp<size_t>(i, 1, n - 1) - 1;
    V2 a = e.p[i], b = e.p[i + 1];
    float sl = e.cum[i + 1] - e.cum[i];
    float t = sl > 1e-5f ? (d - e.cum[i]) / sl : 0.0f;
    V2 dv = nrm(sub(b, a)), nv = dv;
    float h = std::min(4.0f, sl * 0.5f), da = d - e.cum[i], db = e.cum[i + 1] - d;
    if (da < h && i > 0) { V2 pd = nrm(sub(e.p[i], e.p[i - 1])); float k = 0.5f * (1 - da / h); nv = nrm(add(mul(dv, 1 - k), mul(pd, k))); }
    else if (db < h && i + 2 < n) { V2 nd = nrm(sub(e.p[i + 2], e.p[i + 1])); float k = 0.5f * (1 - db / h); nv = nrm(add(mul(dv, 1 - k), mul(nd, k))); }
    tan = dir ? mul(nv, -1) : nv;
    V2 c = add(a, mul(sub(b, a), t));
    pos = add(c, mul(rightOf(tan), off));
}

int lanesPerDir(const Edge& e) { return e.oneway ? std::max(1, e.lanes) : std::max(1, e.lanes / 2); }
float laneOff(const Edge& e, int lane) {
    int nl = lanesPerDir(e);
    lane = std::clamp(lane, 0, nl - 1);
    if (e.oneway) return (lane + 0.5f - nl * 0.5f) * (e.w / nl);
    return (lane + 0.5f) * (e.w / (2 * nl));
}

// ------------------------------------------------------------------ состояние
struct CarType { std::string name; int model = -2, weight = 1; float hl = 2.2f, hw = 0.9f, h = 1.5f, wr = 0.32f, wsx = 0.7f, wx = 0.63f, zf = 1.2f, zr = -1.1f, speed = 1;
                 std::string wheelN, wheelRN; int wheel = -1, wheelR = -1, model1 = -1, model2 = -1; float park = 1; };      // шаг 5.8: свои колёса, уровни детализации, вес на парковке

struct Car {
    bool alive = false;
    int type = 0, edge = 0, dir = 0, lane = 0;
    float s = 0, off = 0;
    int nEdge = -1, nDir = 0, nLane = 0;      // куда поедем после перекрёстка
    bool noNext = false, straight = true;
    float turnV = 20;
    bool turning = false;
    V2 b0{0, 0}, b1{0, 0}, b2{0, 0};
    float tLen = 1, tS = 0;
    V2 pos{0, 0}, f{0, 1};
    float v = 0, vk = 1, spin = 0;
    int lock = -1;
    float waitLock = 0, stuck = 0, ghost = 0;
    float dodge = 0, blockT = 0, pass = 0;   // объезд стоящей помехи (игрок, грузовик): сдвиг вбок, время ожидания, "еду сквозь"
    V2 bpos{0, 0};                          // положение на полосе без объезда
    int blocker = -1;               // какая машина мешает (впереди или на перекрёстке)
    bool bus = false;               // шаг 5.7: автобус - останавливается на остановках
    bool puppet = false;            // шаг 5.56: автобус другого игрока (сеть): его место задаёт пакет, сам он не едет
    unsigned pkey = 0; float pttl = 0;
    float dwell = 0, sinceStop = 99;
    float stopD = 1e9f;             // шаг 5.26: сколько метров до ближайшей остановки по ходу
    int lastStop = -1, stops = 0;
    unsigned seed = 0;
    int why = 0;                    // что сейчас сдерживает: 0 ничего, 1 поворот, 2 ждёт перекрёсток, 3 машина впереди, 4 человек или грузовик
    // ---- шаг 5.12: экстренные службы, аварии, нарушители
    int svc = -1;                   // экипаж службы: 0 полиция, 1 скорая помощь, 2 пожарные (-1 - обычная машина)
    int duty = 0;                   // 0 нет, 1 едет на вызов, 2 работает на месте, 3 погоня, 4 остановил нарушителя, 5 возвращается на станцию
    int station = -1;               // с какой станции выехала (-1 - патрульная из потока)
    int incident = -1;              // участвует в происшествии
    int wreck = 0;                  // 0 цела, 1 разбита, 2 горит, 3 сгорела
    bool held = false;              // стоит на месте и не едет (разбитая, экипаж на вызове, остановленный нарушитель)
    bool violator = false, pulled = false;
    int ram = -1;                   // не видит эту машину впереди (сейчас в неё врежется)
    int target = -1;                // полиция: кого преследует
    float lat = 0, latT = 0;        // боковой сдвиг: уступает дорогу, прижалась к обочине
    float yieldT = 0;               // сколько ещё уступает дорогу машине с сиреной
    float hardStop = 0;             // экстренное торможение, м/с2 (0 - нет)
    float slowT = 0;                // сколько секунд почти стоит (для экипажей)
    int yieldSide = 1;              // куда прижаться, пропуская экипаж: 1 вправо, -1 влево (левый ряд)
    std::vector<int> route;         // маршрут по рёбрам (ребро * 2 + направление), route[routeAt] - текущее
    int routeAt = 0;
    bool routeBad = false;          // съехала с маршрута - проложить заново
    float goalS = 0; int goalLane = 0;   // где остановиться на последнем ребре маршрута
    bool plow = false;              // шаг 5.13: снегоуборочная машина
    bool patient = false;           // шаг 5.42: скорая везёт пострадавшего - возвращается с маячками
};
inline bool rushing(const Car& c) { return c.duty == 1 || c.duty == 3; }
inline bool onGoalEdge(const Car& c) { return !c.route.empty() && c.routeAt == (int)c.route.size() - 1 && c.route.back() == c.edge * 2 + c.dir; }

struct Ped {
    bool alive = false;
    int edge = 0, dir = 0;
    float s = 0, off = 0, dodge = 0, speed = 1.3f, wait = 0;
    V2 pos{0, 0}, f{0, 1};
    ppl::Inst in;
};

struct Parked { float x, z, yaw; int type; int station = -1, slot = 0; };

const City* gCity = nullptr;
Graph gDrive, gWalk;
struct Stop { int edge = -1, dir = 0; float s = 0; V2 p{0, 0}; };
std::vector<Stop> gStops;           // остановки, привязанные к полосе движения
int gBusType = -1, gBusModel = -2, gBusOpen = -2, gHeld = -1;
int gLent = -1;                 // шаг 5.56: автобус, в котором остались другие игроки сети: не убирать, пока едут
std::string gBusExtName;          // шаг 5.8: модель автобуса снаружи (салон - bus.ssm)
CarType gBusExt;
float gLodK = 1.0f;               // множитель дальности подробных машин
int gWantBus = 2;
long gBusStopsMade = 0;
float gBusT = 0;
std::vector<CarType> gTypes;
int gTypeWeight = 0;
std::vector<Car> gCars;
std::vector<Ped> gPeds;
std::vector<Parked> gParked;
std::map<int, std::vector<int>> gParkGrid;      // клетки 16 м -> номера стоящих машин
int gWheel = -2, gLights = -1;
bool gDark = false;
Rng gRng;
int gMaxCars = 34, gMaxPeds = 60;
float gParkDist = 340;
float gHoldWait = 0;
bool gReady = false, gFilled = false;
V2 gFocus{0, 0};
float gHour = 12;
std::vector<Blocker> gBlock;
int gSvcType[3] = {-1, -1, -1};      // шаг 5.12: виды машин служб (полиция, скорая, пожарные)
// шаг 5.13: снегоуборка
int gPlowType = -1;
bool gPlowWork = false, gPlowCatch = false;
std::vector<unsigned char> gPlowed;  // ребро * 2 + направление: эта половина улицы уже убрана
std::vector<unsigned char> gPlowVirt; // улица целиком убрана "за кадром" (после машины - доделывает пропущенное)
bool gPlowDay = false;               // сегодня убирают
std::vector<float> gPlowAt;          // в котором часу улицу уберут, если игрока рядом нет
std::vector<PlowMark> gPlowMarks;
std::vector<PlowLine> gPlowLines;
float gPlowT = 3; int gPlowScan = 0, gPlowDone = 0, gPlowSpawned = 0;
std::vector<int> gStationOut;        // сколько экипажей станции сейчас на выезде
V2 gFwd{0, 1};
float gMaxStuck = 0;
int gWrongWay = 0; float gWrongSide = 0;      // диагностика: въезды против одностороннего движения, секунды на встречной полосе
std::vector<V2> gDriveSamples, gWalkSamples;       // точки вдоль дорог (вес - метры полос) для оценки, сколько улиц рядом
std::vector<float> gDriveW, gWalkW;
float gDensT = 0; int gCapCars = 0, gCapPeds = 0;

const float CAR_SPAWN_NEAR = 190, CAR_SPAWN_FAR = 290, CAR_KILL = 330;
const float PED_SPAWN_NEAR = 45, PED_SPAWN_FAR = 150, PED_KILL = 175;

float clsSpeed(int cls) { return cls <= 0 ? 15.0f : cls == 1 ? 13.0f : cls == 2 ? 11.5f : 8.5f; }

float ramp(float x, float a, float b) { return std::clamp((x - a) / (b - a), 0.0f, 1.0f); }
// шаг 5.36: поток меняется по часам. Утренний (около 8) и вечерний (около 18) час пик - машин больше всего, днём улицы
// свободнее; пешеходов в час пик средне (люди едут в автобусах), больше всего в обед и ранним вечером.
static float bumpH(float h, float c, float w) { float d = (h - c) / w; return std::exp(-d * d); }
float carFactor(float h) {
    float day = 0.12f + 0.50f * ramp(h, 5, 7.0f) - 0.34f * ramp(h, 20, 24);
    return std::clamp(day + 0.40f * bumpH(h, 8.2f, 1.1f) + 0.42f * bumpH(h, 18.2f, 1.4f), 0.08f, 1.0f);
}
float pedFactor(float h) {
    float day = 0.06f + 0.52f * ramp(h, 6, 8.5f) - 0.46f * ramp(h, 20, 23);
    return std::clamp(day + 0.12f * bumpH(h, 8.3f, 1.0f) + 0.30f * bumpH(h, 13.0f, 1.3f) + 0.40f * bumpH(h, 19.0f, 1.3f), 0.05f, 1.0f);
}
// пробка: в час пик на одной из улиц рядом машины еле ползут
static V2 gJam{0, 0}; static float gJamR = 0, gJamUntil = -1, gJamT = 0;
bool rushHour(float h) { return (h > 7.3f && h < 9.6f) || (h > 17.0f && h < 19.6f); }

void makeWeights(Graph& g, bool walk) {
    g.wcum.clear();
    float acc = 0;
    for (const Edge& e : g.edges) {
        float k;
        if (walk) k = e.link ? 0.0f : e.cls == 6 ? 1.0f : e.cls == 5 ? 1.5f : e.cls == 4 ? 0.12f : e.cls == 7 ? 0.5f : 0.25f;
        else k = (e.cls <= 1 ? 3.0f : e.cls == 2 ? 2.0f : 0.8f) * lanesPerDir(e) * (e.oneway ? 1.0f : 2.0f) * 0.5f;
        acc += e.len * k;
        g.wcum.push_back(acc);
    }
}

int pickEdge(const Graph& g) {
    if (g.wcum.empty() || g.wcum.back() <= 0) return -1;
    float x = gRng.f() * g.wcum.back();
    size_t i = std::lower_bound(g.wcum.begin(), g.wcum.end(), x) - g.wcum.begin();
    return (int)std::min(i, g.wcum.size() - 1);
}

int pickType() {
    int x = (int)(gRng.u() % (unsigned)std::max(1, gTypeWeight));
    for (size_t i = 0; i < gTypes.size(); i++) { x -= gTypes[i].weight; if (x < 0) return (int)i; }
    return 0;
}

// ------------------------------------------------------------------ машины
int endNode(const Edge& e, int dir) { return dir ? e.a : e.b; }
int startNode(const Edge& e, int dir) { return dir ? e.b : e.a; }
float nodeRadius(const Edge& e, int node) { return gDrive.nodes[node].exit ? 0.0f : std::min(gDrive.nodes[node].r, e.len * 0.45f); }

void releaseLock(int ci) {
    Car& c = gCars[ci];
    if (c.lock < 0) return;
    auto& oc = gDrive.nodes[c.lock].occ;
    for (size_t i = 0; i < oc.size(); i++) if (oc[i].car == ci) { oc.erase(oc.begin() + i); break; }
    c.lock = -1;
}

void killCar(int ci) { releaseLock(ci); gCars[ci].alive = false; }

void chooseNext(Car& c) {
    const Edge& e = gDrive.edges[c.edge];
    int nd = endNode(e, c.dir);
    const Node& N = gDrive.nodes[nd];
    c.nEdge = -1; c.noNext = false;
    if (N.exit && !c.bus) { c.noNext = true; return; }
    V2 p0, t0;
    evalEdge(e, c.dir, e.len, 0, p0, t0);
    int back = c.edge * 2 + (c.dir ? 0 : 1);
    int forced = -1;                    // шаг 5.12: экипаж едет по проложенному маршруту
    if (!c.route.empty()) {
        if (c.routeAt < (int)c.route.size() && c.route[c.routeAt] == c.edge * 2 + c.dir) {
            if (c.routeAt + 1 < (int)c.route.size()) {
                forced = c.route[c.routeAt + 1];
                bool okc = false;
                for (int code : N.e) if (code == forced) okc = true;
                if (!okc) { forced = -1; c.routeBad = true; }
            }
        } else c.routeBad = true;
    }
    float tot = 0;
    int cand[12]; float wt[12]; int nc = 0;
    for (int pass = 0; pass < 2 && nc == 0; pass++)
    for (int code : N.e) {
        if (pass == 1 && !c.bus) break;
        if (code == back || nc >= 12) continue;
        const Edge& o = gDrive.edges[code / 2];
        int od = code % 2;
        if (o.oneway && od == 1) continue;
        if (o.len < 6.0f && gDrive.nodes[endNode(o, od)].e.size() == 1) continue;     // огрызок
        if (c.bus) {                // автобус не уезжает за край игровой зоны, не суётся во дворы и тупики
            const Node& F = gDrive.nodes[endNode(o, od)];
            if (F.exit || F.e.size() == 1) continue;
            // второй проход: раньше автобус в таком месте разворачивался и ехал по односторонней улице навстречу потоку
            if (pass == 0 && (!gCity->inPlay(F.p.x, F.p.z, 25.0f) || o.cls > 2)) continue;
        }
        V2 p2, t2;
        evalEdge(o, od, 0, 0, p2, t2);
        float w = (o.cls <= 1 ? 4.0f : o.cls == 2 ? 3.0f : 1.2f) * (0.35f + 1.65f * std::max(0.0f, dot(t0, t2)));
        if (c.bus) for (const Stop& st : gStops) if (st.edge == code / 2 && st.dir == od) { w *= 4.0f; break; }     // маршрут тянется к остановкам
        if (c.plow) {               // шаг 5.13: снегоуборщик выбирает неубранную улицу, за край карты не торопится
            if (code < (int)gPlowed.size() && !gPlowed[code]) w *= 9.0f;
            if (gDrive.nodes[endNode(o, od)].exit) w *= 0.15f;
        }
        cand[nc] = code; wt[nc] = w; tot += w; nc++;
    }
    int code = forced;
    if (code >= 0) {
    } else if (nc > 0) {
        float x = gRng.f() * tot;
        for (int i = 0; i < nc; i++) { x -= wt[i]; code = cand[i]; if (x <= 0) break; }
    } else if (!e.oneway) code = back;                 // тупик: разворот
    if (code < 0 && c.bus && (!e.oneway || gHeld >= 0)) code = back;      // по односторонней назад нельзя: автобус уедет и появится заново
    if (code < 0) { c.noNext = true; return; }
    c.nEdge = code / 2; c.nDir = code % 2;
    const Edge& o = gDrive.edges[c.nEdge];
    c.nLane = std::min(c.lane, lanesPerDir(o) - 1);
    if (lanesPerDir(o) > lanesPerDir(e) && gRng.f() < 0.5f) c.nLane = (int)(gRng.u() % (unsigned)lanesPerDir(o));
    if (forced >= 0) c.nLane = (c.routeAt + 2 == (int)c.route.size()) ? std::min(c.goalLane, lanesPerDir(o) - 1) : 0;     // с сиреной - по левой полосе
    V2 p2, t2;
    evalEdge(o, c.nDir, 0, 0, p2, t2);
    float dd = dot(t0, t2);
    c.straight = dd > 0.94f;
    c.turnV = code == back ? 2.2f : dd > 0.94f ? 30.0f : dd > 0.6f ? 7.5f : 4.6f;
    if (N.e.size() <= 2 && code != back) c.turnV = dd > 0.8f ? 30.0f : 6.5f;
}

bool tryLock(int ci, int nd, V2 d, bool straight, bool force) {
    Node& N = gDrive.nodes[nd];
    if (!force)
        for (const Occ& o : N.occ)
            if (!(o.straight && straight && std::fabs(dot(o.d, d)) > 0.9f)) return false;
    N.occ.push_back({ci, d, straight});
    gCars[ci].lock = nd;
    return true;
}

float gDbgX = 0, gDbgZ = 0;
float gPtLat = 0; bool gPtNear = false;
// расстояние до помехи впереди (от переднего бампера), 1e9 - свободно. byCar - помеха машина
float gapAhead(int ci, float look, bool& byCar, int& who) {
    const Car& c = gCars[ci];
    const CarType& T = gTypes[c.type];
    float best = 1e9f;
    byCar = false; who = -1;
    V2 rt = rightOf(c.f);
    int heldIdx[24], nHeld = 0;
    if (c.ghost <= 0)
        for (size_t j = 0; j < gCars.size(); j++) {
            const Car& o = gCars[j];
            if (!o.alive || (int)j == ci || o.ghost > 0) continue;
            if ((int)j == c.ram) continue;                                      // сейчас врежется: «не заметил»
            if (o.held && !(c.target == (int)j || (c.duty != 0 && c.incident >= 0 && o.incident == c.incident))) {
                if (nHeld < 24) heldIdx[nHeld++] = (int)j;                       // стоящую помеху объезжают (см. ниже)
                continue;
            }
            V2 rel = sub(o.pos, c.pos);
            float ah = dot(rel, c.f);
            if (ah <= 0 || ah > look + 6) continue;
            float df = dot(c.f, o.f);
            if (df < -0.4f) continue;                   // встречные едут по своей полосе
            const CarType& O = gTypes[o.type];
            float adf = std::fabs(df);
            float ext = O.hl * adf + O.hw * (1 - adf);
            float lat = T.hw + (O.hw * adf + O.hl * (1 - adf)) * 0.9f + (rushing(c) && o.yieldT > 0 ? -0.05f : 0.3f);     // экипаж протискивается между рядами
            if (std::fabs(dot(rel, rt)) > lat) continue;
            float gap = ah - T.hl - ext;
            if (gap < best) { best = gap; byCar = true; who = (int)j; }
        }
    gPtNear = false;
    auto point = [&](float x, float z, float r, bool solid) {
        V2 rel = {x - c.pos.x, z - c.pos.z};
        float ah = dot(rel, c.f);
        float lt = dot(rel, rt);
        if (solid && ah > -T.hl - r - 1.5f && ah < look && std::fabs(lt + c.dodge) < T.hw + r + 0.9f) gPtNear = true;
        if (ah <= -T.hl * 0.3f || ah > look) return;
        if (std::fabs(lt) > T.hw + r + 0.35f) return;
        float gap = ah - T.hl - r;
        if (gap < best) { best = gap; byCar = false; who = -1; gDbgX = x; gDbgZ = z; gPtLat = solid ? lt : 99.0f; }
    };
    float pl = std::min(look, 18.0f);
    for (const Ped& p : gPeds) {
        if (!p.alive) continue;
        if (std::fabs(p.pos.x - c.pos.x) > pl + 3 || std::fabs(p.pos.z - c.pos.z) > pl + 3) continue;
        point(p.pos.x, p.pos.z, 0.3f, false);
    }
    if (c.pass <= 0) for (const Blocker& b : gBlock) point(b.x, b.z, b.r, true);
    if (c.pass <= 0) for (int k = 0; k < nHeld; k++) {         // разбитые машины и экипажи на вызове: объезжаем, как грузовик под разгрузкой
        const Car& o = gCars[heldIdx[k]];
        if (std::fabs(o.pos.x - c.pos.x) > look + 8 || std::fabs(o.pos.z - c.pos.z) > look + 8) continue;
        const CarType& O = gTypes[o.type];
        point(o.pos.x + o.f.x * O.hl * 0.5f, o.pos.z + o.f.z * O.hl * 0.5f, O.hw + 0.1f, true);
        point(o.pos.x - o.f.x * O.hl * 0.5f, o.pos.z - o.f.z * O.hl * 0.5f, O.hw + 0.1f, true);
    }
    return best;
}

void startTurn(Car& c) {
    const Edge& e = gDrive.edges[c.edge];
    const Edge& o = gDrive.edges[c.nEdge];
    int nd = endNode(e, c.dir);
    V2 p0, t0, p2, t2;
    evalEdge(e, c.dir, e.len - nodeRadius(e, nd), c.off, p0, t0);
    float nOff = laneOff(o, c.nLane);
    evalEdge(o, c.nDir, nodeRadius(o, nd), nOff, p2, t2);
    V2 d = sub(p2, p0);
    float det = crs(t0, t2);
    V2 mid = mul(add(p0, p2), 0.5f);
    bool uturn = c.nEdge == c.edge;
    if (uturn) c.b1 = add(mid, mul(t0, len(d) * 0.9f + 4.0f));
    else if (std::fabs(det) > 0.12f) {
        float u = crs(d, t2) / det, w = crs(t0, d) / det;
        c.b1 = (u > 0.3f && w > 0.3f && u < 40 && w < 40) ? add(p0, mul(t0, u)) : mid;
    } else c.b1 = mid;
    c.b0 = p0; c.b2 = p2;
    float L = 0; V2 prev = p0;
    for (int i = 1; i <= 8; i++) {
        float t = i / 8.0f;
        V2 q = add(add(mul(p0, (1 - t) * (1 - t)), mul(c.b1, 2 * t * (1 - t))), mul(p2, t * t));
        L += len(sub(q, prev)); prev = q;
    }
    c.tLen = std::max(L, 0.5f); c.tS = 0; c.turning = true;
}

void updateCar(int ci, float dt) {
    Car& c = gCars[ci];
    const CarType& T = gTypes[c.type];
    c.ghost = std::max(0.0f, c.ghost - dt);
    if (c.held) { c.v = 0; c.why = 0; c.blocker = -1; return; }      // шаг 5.12: стоит на месте происшествия
    float vmax, limit = 1e9f;
    c.why = 0; c.blocker = -1;
    V2 newPos = c.pos;
    const float BR = 2.4f;
    if (!c.turning) {
        const Edge& e = gDrive.edges[c.edge];
        int nd = endNode(e, c.dir);
        const Node& N = gDrive.nodes[nd];
        if (c.nEdge < 0 && !c.noNext) chooseNext(c);
        float rEnd = nodeRadius(e, nd);
        float dist = e.len - rEnd - c.s;
        vmax = clsSpeed(e.cls) * c.vk * T.speed;
        if (c.bus) {
            c.sinceStop += dt;
            c.stopD = 1e9f;
            if (c.dwell > 0) {
                c.dwell -= dt;
                if (gHeld == ci && c.dwell < 0.2f && gHoldWait > 0) c.dwell = 0.2f;      // игрок ещё выходит
                limit = 0;
                c.why = 5;
            } else {
                for (size_t k = 0; k < gStops.size(); k++) {
                    const Stop& st = gStops[k];
                    if (st.edge != c.edge || st.dir != c.dir || (int)k == c.lastStop) continue;
                    float d = st.s - c.s;
                    if (d < -1.5f || d > 70.0f) continue;
                    c.stopD = std::min(c.stopD, d);
                    limit = std::min(limit, std::sqrt(2 * 1.5f * std::max(d - 0.3f, 0.0f)));
                    if (d < 0.9f && c.v < 0.8f) {
                        c.dwell = gHeld == ci ? 14.0f : gRng.r(8.0f, 12.0f);
                        c.lastStop = (int)k; c.sinceStop = 0; c.stops++; gBusStopsMade++;
                    }
                }
            }
        }
        if (!c.noNext) {
            limit = std::min(limit, std::sqrt(c.turnV * c.turnV + 2 * BR * std::max(dist, 0.0f)));
            bool first = true;                   // проезд просит только первый в очереди к перекрёстку
            int ahead = -1;
            if (N.e.size() >= 3 && dist < 5.0f + c.v * c.v / (2 * BR))
                for (size_t j = 0; j < gCars.size() && first; j++) {
                    const Car& o = gCars[j];
                    if (o.alive && (int)j != ci && !o.turning && o.edge == c.edge && o.dir == c.dir && o.s > c.s && o.ghost <= 0) { first = false; ahead = (int)j; }
                }
            if (rushing(c) || c.violator) first = true;      // с сиреной (и нарушитель) в очереди не стоят
            if (!first && c.lock == nd) releaseLock(ci);
            if (!first) { limit = std::min(limit, std::sqrt(2 * BR * std::max(dist - 1.0f, 0.0f))); c.why = 2; c.blocker = ahead; }
            else if (N.e.size() >= 3 && c.lock != nd && dist < 5.0f + c.v * c.v / (2 * BR)) {
                V2 p0, t0;
                evalEdge(e, c.dir, e.len, 0, p0, t0);
                c.waitLock += dt;
                if (c.lock >= 0) releaseLock(ci);
                if (tryLock(ci, nd, t0, c.straight, c.ghost > 0 || c.waitLock > 40.0f || rushing(c) || c.violator)) c.waitLock = 0;
                else { limit = std::min(limit, std::sqrt(2 * BR * std::max(dist - 1.0f, 0.0f))); c.why = 2; c.blocker = N.occ.empty() ? -1 : N.occ[0].car; }
            }
        }
        if (onGoalEdge(c)) limit = std::min(limit, std::sqrt(2 * BR * std::max(c.goalS - c.s, 0.0f)));      // доехали до места вызова
    } else {
        vmax = std::min(clsSpeed(gDrive.edges[c.nEdge].cls) * c.vk * T.speed, c.turnV + 1.0f);
    }
    if (c.yieldT > 0) vmax = std::min(vmax, 6.0f);         // уступает дорогу сирене
    if (c.hardStop > 0) limit = 0;
    bool byCar = false; int who = -1;
    float gap = gapAhead(ci, 9.0f + c.v * 2.6f, byCar, who);
    if (gap < 1e8f) { float gl = gap <= 1.3f ? 0.0f : std::sqrt(2 * 3.0f * (gap - 1.3f)); if (gl < limit) { limit = gl; c.why = byCar ? 3 : 4; c.blocker = who; } }
    // стоящую помеху (игрок посреди дороги, грузовик под разгрузкой) объезжаем: иначе за ней встаёт весь район
    c.pass = std::max(0.0f, c.pass - dt);
    if (c.why == 4 && c.v < 0.3f && gPtLat < 50.0f) {
        c.blockT += dt;
        if (c.blockT > 2.5f && std::fabs(c.latT) < 0.1f && std::fabs(c.lat) < 0.1f) c.dodge += (gPtLat >= -0.2f ? -1.0f : 1.0f) * 1.1f * dt;      // перестраивающиеся (шаг 5.12) объезжают по соседней полосе
        // объезд - в пределах своей половины дороги и не по тротуару. На встречную выезжаем, только если помеха стоит давно
        // и встречная полоса свободна (как объезжают сломавшуюся машину), иначе ждём
        const Edge& de = gDrive.edges[c.edge];
        float half = de.w * 0.5f;
        float hiD = std::max(0.0f, half - c.off - T.hw + 0.25f);
        float loD = de.oneway ? -std::max(0.0f, half + c.off - T.hw) : -std::max(0.0f, c.off - T.hw - 0.15f);
        if (!de.oneway && c.blockT > 8.0f) {
            bool clear = true;
            V2 rt = rightOf(c.f);
            for (const Car& o : gCars) {
                if (!o.alive || &o == &c || dot(o.f, c.f) > -0.4f) continue;
                V2 rel = sub(o.pos, c.pos);
                float ah = dot(rel, c.f), lt = dot(rel, rt);
                if (ah > -6.0f && ah < 55.0f && lt > -half - c.off - 1.0f && lt < 1.0f) { clear = false; break; }
            }
            if (clear || c.dodge < loD - 0.05f) loD = -std::max(0.0f, half + c.off - T.hw);      // уже выехал - заканчиваем манёвр
        }
        if (c.blockT > 24.0f) { c.pass = 5.0f; c.blockT = 0; }
        c.dodge = std::max(loD, std::min(hiD, c.dodge));
    } else {
        c.blockT = std::max(0.0f, c.blockT - dt * 0.5f);
        if (!gPtNear && c.dodge != 0 && c.v > 0.8f) {
            float k = 1.3f * dt;
            c.dodge = c.dodge > 0 ? std::max(0.0f, c.dodge - k) : std::min(0.0f, c.dodge + k);
        }
    }
    if (c.dodge != 0) vmax = std::min(vmax, 4.5f);
    if (gJamR > 0 && !rushing(c)) { float jd = len(sub(c.pos, gJam)); if (jd < gJamR) vmax = std::min(vmax, 0.9f + 6.0f * jd / gJamR); }     // шаг 5.36: пробка
    float target = std::min(vmax, limit);
    if (target > c.v) c.v = std::min(target, c.v + (rushing(c) ? 3.0f : 1.9f) * dt);
    else c.v = std::max(target, c.v - (c.hardStop > 0 ? c.hardStop : 7.0f) * dt);
    if (c.lat != c.latT) { float k = 1.5f * dt; c.lat = c.lat < c.latT ? std::min(c.latT, c.lat + k) : std::max(c.latT, c.lat - k); }
    c.slowT = c.v < 0.8f ? c.slowT + dt : 0.0f;
    if (rushing(c) && c.slowT > 4.0f && !(onGoalEdge(c) && c.s > c.goalS - 12.0f)) { c.ghost = 3.0f; c.slowT = 0; }      // экипаж не должен застрять в пробке
    // затор: если машины ждут друг друга по кругу, одна из них проезжает "насквозь" - иначе встанут навсегда.
    // Очередь за тем, кто пропускает человека, затором не считается.
    if (c.v < 0.15f && (c.why == 2 || c.why == 3)) {
        c.stuck += dt;
        if (c.stuck > 7.0f) {
            bool cycle = false, legit = false;   // legit: в начале очереди кто-то пропускает человека или грузовик
            int j = c.blocker;
            for (int k = 0; k < 16 && j >= 0; k++) {
                const Car& o = gCars[j];
                if (j == ci) { cycle = true; break; }
                if (o.alive && o.why == 4) { legit = true; break; }
                if (!o.alive || o.v > 0.5f || (o.why != 2 && o.why != 3)) break;
                j = o.blocker;
            }
            if (cycle || (!legit && c.stuck > 26.0f)) { c.ghost = 3.5f; c.stuck = 0; }
        }
    } else if (c.v > 1.0f) c.stuck = 0;
    if (c.v < 0.15f) gMaxStuck = std::max(gMaxStuck, c.stuck);
    float step = c.v * dt;
    V2 tan = c.f;
    if (!c.turning) {
        const Edge& e = gDrive.edges[c.edge];
        int nd = endNode(e, c.dir);
        float rEnd = nodeRadius(e, nd);
        c.s += step;
        if (c.lock >= 0 && c.lock == startNode(e, c.dir) && c.s > nodeRadius(e, c.lock) + T.hl + 1.5f) releaseLock(ci);
        if (c.s >= e.len - rEnd) {
            if (c.noNext) { if ((c.incident >= 0 || c.duty != 0) && !c.violator && c.duty != 3) { c.v = 0; c.s = e.len - rEnd - 0.01f; c.routeBad = true; c.noNext = false; return; } killCar(ci); return; }
            startTurn(c);
        } else evalEdge(e, c.dir, c.s, c.off, newPos, tan);
        if (!e.oneway && c.off + c.dodge - T.hw < -0.3f) gWrongSide += dt;
    }
    if (c.turning) {
        c.tS += c.turning && step > 0 ? step : 0;
        float t = std::min(1.0f, c.tS / c.tLen);
        newPos = add(add(mul(c.b0, (1 - t) * (1 - t)), mul(c.b1, 2 * t * (1 - t))), mul(c.b2, t * t));
        if (t >= 1.0f) {
            int nd = endNode(gDrive.edges[c.edge], c.dir);
            c.edge = c.nEdge; c.dir = c.nDir; c.lane = c.nLane;
            const Edge& o = gDrive.edges[c.edge];
            c.off = laneOff(o, c.lane);
            c.s = nodeRadius(o, nd);
            c.turning = false; c.nEdge = -1; c.noNext = false;
            if (o.oneway && c.dir == 1) gWrongWay++;
            if (!c.route.empty()) {
                int code = c.edge * 2 + c.dir;
                if (c.routeAt < (int)c.route.size() && c.route[c.routeAt] == code) {}
                else if (c.routeAt + 1 < (int)c.route.size() && c.route[c.routeAt + 1] == code) c.routeAt++;
                else c.routeBad = true;
            }
        }
    }
    V2 mv = sub(newPos, c.bpos);
    float ml = len(mv);
    if (ml > 0.004f) {
        V2 d = mul(mv, 1 / ml);
        float k = std::min(1.0f, dt * 9.0f + ml * 0.6f);
        c.f = nrm(add(mul(c.f, 1 - k), mul(d, k)));
    }
    c.bpos = newPos;
    c.pos = (c.dodge != 0 || c.lat != 0) ? add(newPos, mul(rightOf(c.f), c.dodge + c.lat)) : newPos;
    c.spin += step / T.wr;
    if (c.spin > 6283.0f) c.spin -= 6283.0f;
}

bool spawnCar(float rmin, float rmax) {
    int ei = pickEdge(gDrive);
    if (ei < 0 || gTypes.empty()) return false;
    const Edge& e = gDrive.edges[ei];
    int dir = e.oneway ? 0 : (int)(gRng.u() & 1);
    float r0 = nodeRadius(e, startNode(e, dir)) + 4, r1 = e.len - nodeRadius(e, endNode(e, dir)) - 4;
    if (r1 <= r0) return false;
    Car c;
    c.edge = ei; c.dir = dir;
    c.lane = (int)(gRng.u() % (unsigned)lanesPerDir(e));
    c.off = laneOff(e, c.lane);
    c.s = gRng.r(r0, r1);
    V2 t;
    evalEdge(e, dir, c.s, c.off, c.pos, t);
    float d = len(sub(c.pos, gFocus));
    if (d < rmin || d > rmax) return false;
    for (const Car& o : gCars) if (o.alive && len(sub(o.pos, c.pos)) < 16.0f) return false;
    for (const Blocker& b : gBlock) if (len(sub(V2{b.x, b.z}, c.pos)) < 14.0f) return false;
    c.f = t; c.bpos = c.pos;
    c.type = pickType();
    c.vk = gRng.r(0.82f, 1.08f);
    c.v = clsSpeed(e.cls) * c.vk * 0.7f;
    c.spin = gRng.r(0, 6.0f);
    c.alive = true;
    for (Car& slot : gCars) if (!slot.alive) { slot = c; return true; }
    gCars.push_back(c);
    return true;
}

// ------------------------------------------------------------------ автобусы (шаг 5.7)
int buses_() { int n = 0; for (const Car& c : gCars) n += c.alive && c.bus; return n; }
int busStops_() { return (int)gStops.size(); }

// остановки из карты привязываем к ближайшей улице: по какой полосе мимо неё едут и где на ней остановиться
void makeStops(const City& city) {
    gStops.clear();
    for (const Obj& o : city.objs) {
        if (o.type != "busstop") continue;
        V2 q = {o.x, o.z};
        float best = 16.0f; Stop st;
        for (size_t ei = 0; ei < gDrive.edges.size(); ei++) {
            const Edge& e = gDrive.edges[ei];
            if (e.cls > 2 || e.len < 30.0f) continue;
            for (size_t i = 0; i + 1 < e.p.size(); i++) {
                V2 a = e.p[i], d = sub(e.p[i + 1], a);
                float l2 = dot(d, d);
                if (l2 < 1e-4f) continue;
                float t = std::clamp(dot(sub(q, a), d) / l2, 0.0f, 1.0f);
                V2 pr = add(a, mul(d, t));
                float dist = len(sub(q, pr));
                if (dist >= best) continue;
                float along = e.cum[i] + std::sqrt(l2) * t;
                float side = dot(sub(q, pr), rightOf(nrm(d)));
                best = dist;
                st.edge = (int)ei; st.dir = (side >= 0 || e.oneway) ? 0 : 1;
                st.s = st.dir ? e.len - along : along;
                st.p = q;
            }
        }
        if (st.edge < 0) continue;
        const Edge& e = gDrive.edges[st.edge];
        float r0 = nodeRadius(e, startNode(e, st.dir)) + 7.0f, r1 = e.len - nodeRadius(e, endNode(e, st.dir)) - 7.0f;
        if (r1 <= r0) continue;
        st.s = std::clamp(st.s, r0, r1);
        gStops.push_back(st);
    }
}

bool spawnBus(float rmin, float rmax) {
    if (gBusType < 0 || gDrive.edges.empty()) return false;
    int ei = (int)(gRng.u() % (unsigned)gDrive.edges.size());
    const Edge& e = gDrive.edges[ei];
    if (e.cls > 2 || e.len < 40.0f) return false;
    int dir = e.oneway ? 0 : (int)(gRng.u() & 1);
    const Node& A = gDrive.nodes[startNode(e, dir)];
    const Node& Bn = gDrive.nodes[endNode(e, dir)];
    if (A.exit || Bn.exit || !gCity->inPlay(A.p.x, A.p.z, 25.0f) || !gCity->inPlay(Bn.p.x, Bn.p.z, 25.0f)) return false;
    float r0 = nodeRadius(e, startNode(e, dir)) + 8, r1 = e.len - nodeRadius(e, endNode(e, dir)) - 8;
    if (r1 <= r0) return false;
    Car c;
    c.bus = true; c.type = gBusType;
    c.edge = ei; c.dir = dir;
    c.lane = lanesPerDir(e) - 1;                    // крайняя правая полоса
    c.off = laneOff(e, c.lane);
    c.s = gRng.r(r0, r1);
    V2 t;
    evalEdge(e, dir, c.s, c.off, c.pos, t);
    float d = len(sub(c.pos, gFocus));
    if (d < rmin || d > rmax) return false;
    for (const Car& o : gCars) if (o.alive && len(sub(o.pos, c.pos)) < (o.bus ? 120.0f : 22.0f)) return false;
    for (const Blocker& b : gBlock) if (len(sub(V2{b.x, b.z}, c.pos)) < 20.0f) return false;
    c.f = t; c.bpos = c.pos;
    c.vk = 1.0f;
    c.v = clsSpeed(e.cls) * 0.5f;
    c.seed = gRng.u();
    c.alive = true;
    for (size_t i = 0; i < gCars.size(); i++) if (!gCars[i].alive && (int)i != gHeld) { gCars[i] = c; return true; }
    gCars.push_back(c);
    return true;
}

BusState busState_(int id) {
    BusState b;
    if (id < 0 || id >= (int)gCars.size() || !gCars[id].alive || !gCars[id].bus) return b;
    const Car& c = gCars[id];
    b.ok = true; b.x = c.pos.x; b.z = c.pos.z; b.v = c.v;
    b.f = {c.f.x, 0, c.f.z};
    b.yaw = std::atan2(c.f.x, c.f.z);
    b.open = c.dwell > 0 && c.v < 0.05f;
    b.wait = c.dwell;
    b.tag = c.seed; b.puppet = c.puppet;
    return b;
}

Vector3 busPoint_(int id, float lx, float y, float lz) {
    if (id < 0 || id >= (int)gCars.size()) return {0, y, 0};
    const Car& c = gCars[id];
    V2 r = rightOf(c.f);
    return {c.pos.x + r.x * lx + c.f.x * lz, y, c.pos.z + r.z * lx + c.f.z * lz};
}

// шаг 5.26: машины твёрдые - сквозь стоящую или едущую машину пешком не пройти
const float DOOR_Z[3] = {4.1f, 0.0f, -3.95f};       // шаг 5.26: середины дверей автобуса вдоль салона и полуширина проёма
const float DOOR_HALF = 0.62f;
bool carHit_(float x, float z, float r) {
    auto hit = [&](float cx, float cz, float fx, float fz, float hw, float hl) {
        float dx = x - cx, dz = z - cz;
        if (std::fabs(dx) > hl + r + 1.0f || std::fabs(dz) > hl + r + 1.0f) return false;
        float lz = dx * fx + dz * fz, lx = dx * fz - dz * fx;
        float ez = std::max(std::fabs(lz) - hl, 0.0f), ex = std::max(std::fabs(lx) - hw, 0.0f);
        return ez * ez + ex * ex < r * r;
    };
    for (size_t i = 0; i < gCars.size(); i++) {
        const Car& c = gCars[i];
        if (!c.alive || (int)i == gHeld) continue;
        const CarType& T = gTypes[c.type];
        if (c.bus && c.dwell > 0 && c.v < 0.05f) {              // двери открыты: в проём можно войти
            float dx = x - c.pos.x, dz = z - c.pos.z;
            float lz = dx * c.f.x + dz * c.f.z, lx = dx * -c.f.z + dz * c.f.x;
            bool door = false;
            for (float d : DOOR_Z) door |= std::fabs(lz - d) < DOOR_HALF - 0.1f;
            if (door && lx > 0.5f) continue;
        }
        if (hit(c.pos.x, c.pos.z, c.f.x, c.f.z, c.bus ? 1.25f : T.hw, c.bus ? 5.6f : T.hl)) return true;
    }
    for (const Parked& p : gParked) {
        if (std::fabs(p.x - x) > 8.0f || std::fabs(p.z - z) > 8.0f) continue;
        if (p.station >= 0 && p.station < (int)gStationOut.size() && p.slot < gStationOut[p.station]) continue;
        const CarType& T = gTypes[p.type];
        if (hit(p.x, p.z, std::sin(p.yaw), std::cos(p.yaw), T.hw, T.hl)) return true;
    }
    return false;
}

int busAt_(float x, float z, float r) {
    for (size_t i = 0; i < gCars.size(); i++) {
        const Car& c = gCars[i];
        if (!c.alive || !c.bus || c.dwell <= 0 || c.v > 0.05f) continue;
        V2 rel = {x - c.pos.x, z - c.pos.z};
        float lz = dot(rel, c.f), lx = dot(rel, rightOf(c.f));
        if (lx > 0.6f && lx < 1.25f + r && lz > -5.2f && lz < 5.4f) return (int)i;     // стоим у правого борта, где двери
    }
    return -1;
}

// ---- шаг 5.56: игра по сети. Автобус, в котором едет другой игрок, у нас - «кукла»: стоит в общем списке машин (его
// обходят, в него входят, из него выходят обычным порядком), но положение каждый кадр приходит из сети.
int busPuppet_(unsigned key, float x, float z, float yaw, float v, bool open) {
    if (gBusType < 0) return -1;
    int at = -1;
    for (size_t i = 0; i < gCars.size(); i++) if (gCars[i].alive && gCars[i].puppet && gCars[i].pkey == key) { at = (int)i; break; }
    if (at < 0) {
        Car c;
        c.bus = true; c.type = gBusType; c.puppet = true; c.pkey = key; c.held = true;
        c.edge = 0; c.dir = 0; c.lane = 99; c.s = -1e6f;          // ни на какой полосе: по ней его никто не «видит», только по месту
        c.seed = key; c.alive = true; c.vk = 1.0f;
        c.pos = {x, z}; c.bpos = c.pos;
        for (size_t i = 0; i < gCars.size() && at < 0; i++) if (!gCars[i].alive && (int)i != gHeld && (int)i != gLent) { gCars[i] = c; at = (int)i; }
        if (at < 0) { gCars.push_back(c); at = (int)gCars.size() - 1; }
    }
    Car& c = gCars[at];
    c.pos = {x, z}; c.bpos = c.pos; c.f = {std::sin(yaw), std::cos(yaw)}; c.v = open ? 0.0f : v;
    c.dwell = open ? std::max(c.dwell, 3.0f) : 0.0f;
    c.stopD = open ? 0.0f : 1e9f;
    c.pttl = 2.5f;
    return at;
}
void busPuppetDrop_(unsigned key) {
    for (size_t i = 0; i < gCars.size(); i++) if (gCars[i].alive && gCars[i].puppet && gCars[i].pkey == key && (int)i != gHeld) killCar((int)i);
}

void busHold_(int id) {
    gHeld = id;
    if (id >= 0 && id < (int)gCars.size() && gCars[id].dwell > 0) gCars[id].dwell = std::max(gCars[id].dwell, 3.0f);
    gHoldWait = 2.0f;
}

std::string busInfo_() {
    std::string s = TextFormat("buses=%d stops=%d made=%ld", buses_(), (int)gStops.size(), gBusStopsMade);
    for (size_t i = 0; i < gCars.size(); i++) {
        const Car& c = gCars[i];
        if (c.alive && c.bus) s += TextFormat(" [#%d %.0f,%.0f v=%.1f dwell=%.1f stops=%d why=%d]", (int)i, c.pos.x, c.pos.z, c.v, c.dwell, c.stops, c.why);
    }
    return s;
}

// ------------------------------------------------------------------ пешеходы
float pedOffset(const Edge& e) {
    if (e.link) return 0.2f;
    if (e.cls == 4) return std::max(0.3f, e.w * 0.5f - gRng.r(0.25f, 0.5f));          // по краю проезда, у бордюра
    if (e.cls == 7 || e.cls == 8) return gRng.r(0.05f, 0.3f);
    return std::min(gRng.r(0.2f, 0.65f), e.w * 0.5f - 0.3f);
}

void pedNext(Ped& p) {
    const Edge& e = gWalk.edges[p.edge];
    int nd = p.dir ? e.a : e.b;
    const Node& N = gWalk.nodes[nd];
    int back = p.edge * 2 + (p.dir ? 0 : 1);
    int cand[12]; float wt[12]; int nc = 0; float tot = 0;
    bool wasLink = e.link;
    for (int code : N.e) {
        if (code == back || nc >= 12) continue;
        const Edge& o = gWalk.edges[code / 2];
        if (o.link && wasLink) continue;
        float w = o.link ? 0.5f : o.cls == 6 || o.cls == 5 ? 3.0f : o.cls == 4 ? 0.4f : 1.4f;
        cand[nc] = code; wt[nc] = w; tot += w; nc++;
    }
    int code = back;
    if (nc > 0 && !N.exit) {
        float x = gRng.f() * tot;
        for (int i = 0; i < nc; i++) { x -= wt[i]; code = cand[i]; if (x <= 0) break; }
    }
    p.edge = code / 2; p.dir = code % 2; p.s = 0;
    p.off = pedOffset(gWalk.edges[p.edge]);
}

void setClip(ppl::Inst& in, int clip) {
    if (in.clip2 == clip) return;
    in.clip = in.clip2; in.t = in.t2;
    in.clip2 = clip; in.t2 = 0; in.blend = 0;
}

struct OwnCar { bool on = false; V2 pos{0, 0}, f{0, 1}; float v = 0, hl = 2, hw = 0.9f; };
static OwnCar gOwn;
void updatePed(Ped& p, float dt) {
    const Edge& e = gWalk.edges[p.edge];
    V2 tgt, tan;
    evalEdge(e, p.dir, std::min(p.s + 0.7f, e.len), p.off + p.dodge, tgt, tan);
    V2 to = sub(tgt, p.pos);
    float dl = len(to);
    V2 head = dl > 0.05f ? mul(to, 1 / dl) : tan;
    // машина рядом и едет - пропускаем
    bool stop = false;
    V2 ahead = add(p.pos, mul(head, 1.1f));
    for (const Car& c : gCars) {
        if (!c.alive || c.v < 1.2f) continue;
        if (std::fabs(c.pos.x - p.pos.x) > 22 || std::fabs(c.pos.z - p.pos.z) > 22) continue;
        const CarType& T = gTypes[c.type];
        V2 rel = sub(ahead, c.pos);
        float lz = dot(rel, c.f), lx = dot(rel, rightOf(c.f));
        if (std::fabs(lx) < T.hw + 1.0f && lz > -T.hl - 0.6f && lz < T.hl + 1.2f + c.v * 0.9f) {
            // уже на полосе перед машиной - не замираем, а идём дальше (машина тормозит сама)
            V2 r2 = sub(p.pos, c.pos);
            if (std::fabs(dot(r2, rightOf(c.f))) < T.hw + 0.5f && dot(r2, c.f) > 0) continue;
            stop = true; break;
        }
    }
    if (!stop && gOwn.on && std::fabs(gOwn.v) > 1.2f && std::fabs(gOwn.pos.x - p.pos.x) < 22 && std::fabs(gOwn.pos.z - p.pos.z) < 22) {   // шаг 5.18: машина игрока
        V2 cf = gOwn.v > 0 ? gOwn.f : mul(gOwn.f, -1.0f);
        float sp = std::fabs(gOwn.v);
        V2 rel = sub(ahead, gOwn.pos);
        float lz = dot(rel, cf), lx = dot(rel, rightOf(cf));
        if (std::fabs(lx) < gOwn.hw + 1.0f && lz > -gOwn.hl - 0.6f && lz < gOwn.hl + 1.2f + sp * 0.9f) {
            V2 r2 = sub(p.pos, gOwn.pos);
            if (!(std::fabs(dot(r2, rightOf(cf))) < gOwn.hw + 0.5f && dot(r2, cf) > 0)) stop = true;
        }
    }
    // игрок на пути - обходим стороной
    float want = 0;
    for (const Blocker& b : gBlock) {
        if (b.r > 1.0f) continue;
        V2 rel = {b.x - p.pos.x, b.z - p.pos.z};
        float ah = dot(rel, head), lt = dot(rel, rightOf(head));
        if (ah > -0.3f && ah < 3.2f && std::fabs(lt) < 0.95f) want = lt > 0 ? -0.95f : 0.95f;
        if (ah > 0 && ah < 0.75f && std::fabs(lt) < 0.5f) stop = true;
    }
    p.dodge += std::clamp(want - p.dodge, -1.6f * dt, 1.6f * dt);
    if (stop) p.wait = 0.35f; else p.wait = std::max(0.0f, p.wait - dt);
    bool moving = p.wait <= 0;
    if (moving) {
        if (dl < 2.2f) p.s += p.speed * dt;
        float st = std::min(dl, p.speed * (dl > 1.2f ? 1.3f : 1.0f) * dt);
        p.pos = add(p.pos, mul(head, st));
        float k = std::min(1.0f, dt * 7.0f);
        p.f = nrm(add(mul(p.f, 1 - k), mul(head, k)));
        if (p.s >= e.len) pedNext(p);
    }
    ppl::Inst& in = p.in;
    setClip(in, moving ? ppl::CLIP_WALK : ppl::CLIP_IDLE);
    float ws = ppl::walkSpeed(in.sex);
    float rate = ws > 0.01f ? p.speed / ws : 1.0f;
    in.t += dt * (in.clip == ppl::CLIP_WALK ? rate : 1.0f);
    in.t2 += dt * (in.clip2 == ppl::CLIP_WALK ? rate : 1.0f);
    in.blend = std::min(1.0f, in.blend + dt / 0.25f);
    in.pos = {p.pos.x, 0.0f, p.pos.z};
    in.ang = std::atan2(p.f.x, p.f.z);
}

bool spawnPed(float rmin, float rmax, V2 fwd, bool hideFromView) {
    int ei = pickEdge(gWalk);
    if (ei < 0) return false;
    const Edge& e = gWalk.edges[ei];
    if (e.len < 3) return false;
    Ped p;
    p.edge = ei; p.dir = (int)(gRng.u() & 1);
    p.s = gRng.r(0.5f, e.len - 0.5f);
    p.off = pedOffset(e);
    V2 t;
    evalEdge(e, p.dir, p.s, p.off, p.pos, t);
    V2 rel = sub(p.pos, gFocus);
    float d = len(rel);
    if (d < rmin || d > rmax) return false;
    if (hideFromView && d < 115.0f && dot(rel, fwd) > 0.25f * d) return false;
    if (gCity->blocked(p.pos.x, p.pos.z, 0.35f)) return false;
    for (const Ped& o : gPeds) if (o.alive && len(sub(o.pos, p.pos)) < 2.5f) return false;
    p.f = t;
    p.in.sex = gRng.f() < 0.52f ? 1 : 0;
    p.in.look = gRng.u() | 1u;
    p.in.clip = p.in.clip2 = ppl::CLIP_WALK; p.in.blend = 1;
    p.in.t = p.in.t2 = gRng.f();
    p.in.bag = gRng.f() < 0.14f;
    p.in.inside = false;
    float ws = ppl::ready() ? ppl::walkSpeed(p.in.sex) : 1.35f;
    p.speed = ws * gRng.r(0.86f, 1.16f);
    p.in.pos = {p.pos.x, 0, p.pos.z};
    p.in.ang = std::atan2(t.x, t.z);
    p.alive = true;
    for (Ped& slot : gPeds) if (!slot.alive) { slot = p; return true; }
    gPeds.push_back(p);
    return true;
}

// ------------------------------------------------------------------ стоящие машины
// Шаг 5.8: машины стоят только на размеченных местах - на стоянках и в дворовых карманах (City::parkRows).
void makeParked(const City& city) {
    auto cell = [](float x, float z, float cs) { return ((int)std::floor(x / cs) + 4096) * 8192 + ((int)std::floor(z / cs) + 4096); };
    Rng rng; rng.s = 90210u;
    float total = 0;
    for (const CarType& t : gTypes) if (t.name != "bus" && t.hl <= 2.62f) total += t.weight * t.park;
    if (total <= 0) return;
    for (const ParkRow& r : city.parkRows) {
        float fill = r.pad ? 0.72f : 0.58f;
        fill += rng.r(-0.18f, 0.18f);
        for (int i = 0; i < r.n; i++) {
            if (rng.f() > fill) continue;
            float x = rng.f() * total;
            int ty = -1;
            for (size_t k = 0; k < gTypes.size(); k++) {
                const CarType& t = gTypes[k];
                if (t.name == "bus" || t.hl > 2.62f) continue;
                x -= t.weight * t.park;
                if (x < 0) { ty = (int)k; break; }
            }
            if (ty < 0) continue;
            const CarType& T = gTypes[ty];
            float al = (i + 0.5f) * r.bw + rng.r(-0.12f, 0.12f);
            float dp = std::max(T.hl + 0.25f, r.bd * 0.5f + rng.r(-0.15f, 0.25f));
            dp = std::min(dp, r.bd - T.hl + 0.35f);
            V2 c{r.o.x + r.along.x * al + r.deep.x * dp, r.o.z + r.along.z * al + r.deep.z * dp};
            bool nose = rng.f() < 0.7f;          // чаще заезжают носом
            V2 f = nose ? r.deep : V2{-r.deep.x, -r.deep.z};
            float yaw = std::atan2(f.x, f.z) + rng.r(-0.035f, 0.035f);
            gParkGrid[cell(c.x, c.z, 16.0f)].push_back((int)gParked.size());
            gParked.push_back({c.x, c.z, yaw, ty});
        }
    }
    // шаг 5.12: служебные машины на площадках станций
    int slot[16] = {0};
    for (const City::SvcSpot& sp : city.svcSpots) {
        if (sp.service < 0 || sp.service > 2 || gSvcType[sp.service] < 0 || sp.station < 0 || sp.station >= 16) continue;
        Parked p{sp.x, sp.z, sp.yaw, gSvcType[sp.service]};
        p.station = sp.station; p.slot = slot[sp.station]++;
        gParkGrid[cell(p.x, p.z, 16.0f)].push_back((int)gParked.size());
        gParked.push_back(p);
    }
}

// связки между тупиками дорожек: пешеход не топчется в конце тротуара, а переходит на соседний
// шаг 5.9: пешеходная сеть = дорожки из карты + тротуары вдоль улиц (плитку по бокам улиц кладёт worldgen).
// Раньше прохожие знали только дорожки и дворовые проезды, поэтому вдоль улиц шли по асфальту или не шли вовсе.
// Тротуар обрезается у чужой проезжей части и связывается с дорожками и другими тротуарами там, где они пересекаются.
void buildWalkRoads(const City& city, std::vector<Road>& rs) {
    rs.clear();
    for (const Road& r : city.roads) if (r.cls >= 4 && r.cls <= 8 && r.pts.size() >= 2) rs.push_back(r);
    struct Box { float x0, z0, x1, z1; };
    auto boxOf = [](const Road& r, float m) {
        Box b{1e9f, 1e9f, -1e9f, -1e9f};
        for (V2 p : r.pts) { b.x0 = std::min(b.x0, p.x - m); b.z0 = std::min(b.z0, p.z - m); b.x1 = std::max(b.x1, p.x + m); b.z1 = std::max(b.z1, p.z + m); }
        return b;
    };
    std::vector<Box> sb(city.roads.size());
    for (size_t i = 0; i < city.roads.size(); i++) sb[i] = boxOf(city.roads[i], city.roads[i].w * 0.5f + 0.5f);
    auto onCarriage = [&](V2 p, int skip) {
        for (size_t i = 0; i < city.roads.size(); i++) {
            const Road& o = city.roads[i];
            if ((int)i == skip || o.cls > 3 || o.dirt || o.pts.size() < 2) continue;
            if (p.x < sb[i].x0 || p.x > sb[i].x1 || p.z < sb[i].z0 || p.z > sb[i].z1) continue;
            for (size_t k = 0; k + 1 < o.pts.size(); k++)
                if (distPointSeg(p.x, p.z, o.pts[k], o.pts[k + 1]) < o.w * 0.5f + 0.2f) return true;
        }
        return false;
    };
    size_t nOsm = rs.size();
    for (size_t ri = 0; ri < city.roads.size(); ri++) {
        const Road& r = city.roads[ri];
        if (r.cls > 2 || r.dirt || r.pts.size() < 2) continue;
        float sw = r.cls <= 1 ? 2.8f : 2.2f, d = r.w * 0.5f + 0.25f + sw * 0.5f;
        for (int side = r.oneway ? 1 : -1; side <= 1; side += 2) {
            std::vector<V2> line;
            size_t n = r.pts.size();
            for (size_t i = 0; i < n; i++) {
                V2 a = nrm(sub(r.pts[std::min(i + 1, n - 1)], r.pts[i == n - 1 ? i - 1 : i]));
                V2 b = i > 0 ? nrm(sub(r.pts[i], r.pts[i - 1])) : a;
                V2 t = nrm(add(a, b));
                float c = std::max(0.5f, dot(t, a));
                line.push_back(add(r.pts[i], mul(rightOf(t), side * d / c)));
            }
            // концы, попавшие на чужую проезжую часть, срезаем до бордюра
            auto pointAt = [&](float s) {
                float acc = 0;
                for (size_t i = 0; i + 1 < line.size(); i++) {
                    float l = len(sub(line[i + 1], line[i]));
                    if (s <= acc + l || i + 2 == line.size()) return add(line[i], mul(sub(line[i + 1], line[i]), l > 1e-4f ? std::clamp((s - acc) / l, 0.0f, 1.0f) : 0.0f));
                    acc += l;
                }
                return line.back();
            };
            float L = 0;
            for (size_t i = 0; i + 1 < line.size(); i++) L += len(sub(line[i + 1], line[i]));
            float s0 = 0, s1 = L;
            while (s0 < L && onCarriage(pointAt(s0), (int)ri)) s0 += 1.0f;
            while (s1 > s0 && onCarriage(pointAt(s1), (int)ri)) s1 -= 1.0f;
            if (s1 - s0 < 8.0f) continue;
            Road w;
            w.cls = 6; w.w = sw; w.lanes = 0; w.oneway = 0; w.dirt = 0;
            w.pts.push_back(pointAt(s0));
            float acc = 0;
            for (size_t i = 0; i + 1 < line.size(); i++) {
                acc += len(sub(line[i + 1], line[i]));
                if (acc > s0 + 0.5f && acc < s1 - 0.5f) w.pts.push_back(line[i + 1]);
            }
            w.pts.push_back(pointAt(s1));
            rs.push_back(std::move(w));
        }
    }
    // общие точки там, где тротуар пересекает дорожку или другой тротуар
    struct Ins { int seg; float t; V2 p; };
    std::vector<std::vector<Ins>> ins(rs.size());
    std::vector<Box> wb(rs.size());
    for (size_t i = 0; i < rs.size(); i++) wb[i] = boxOf(rs[i], 0.5f);
    for (size_t i = nOsm; i < rs.size(); i++)
        for (size_t j = 0; j < i; j++) {
            if (wb[i].x0 > wb[j].x1 || wb[i].x1 < wb[j].x0 || wb[i].z0 > wb[j].z1 || wb[i].z1 < wb[j].z0) continue;
            for (size_t a = 0; a + 1 < rs[i].pts.size(); a++)
                for (size_t b = 0; b + 1 < rs[j].pts.size(); b++) {
                    V2 p = rs[i].pts[a], r = sub(rs[i].pts[a + 1], p), q = rs[j].pts[b], sgm = sub(rs[j].pts[b + 1], q);
                    float den = crs(r, sgm);
                    if (std::fabs(den) < 1e-5f) continue;
                    V2 qp = sub(q, p);
                    float t = crs(qp, sgm) / den, u = crs(qp, r) / den;
                    if (t < 0 || t > 1 || u < 0 || u > 1) continue;
                    V2 x = add(p, mul(r, t));
                    ins[i].push_back({(int)a, t, x});
                    ins[j].push_back({(int)b, u, x});
                }
        }
    for (size_t i = 0; i < rs.size(); i++) {
        if (ins[i].empty()) continue;
        std::sort(ins[i].begin(), ins[i].end(), [](const Ins& a, const Ins& b) { return a.seg != b.seg ? a.seg > b.seg : a.t > b.t; });
        for (const Ins& in : ins[i]) rs[i].pts.insert(rs[i].pts.begin() + in.seg + 1, in.p);
    }
}

void linkDeadEnds(const City& city, Graph& g) {
    size_t n0 = g.nodes.size();
    for (size_t i = 0; i < n0; i++) {
        if (g.nodes[i].e.size() != 1 || g.nodes[i].exit) continue;
        const Edge& own = g.edges[g.nodes[i].e[0] / 2];
        int other = own.a == (int)i ? own.b : own.a;
        int best = -1; float bd = 30.0f;
        for (size_t j = 0; j < n0; j++) {
            if (j == i || (int)j == other) continue;
            float d = len(sub(g.nodes[j].p, g.nodes[i].p));
            if (d < 2.5f || d >= bd) continue;
            bool clear = true;
            int steps = (int)(d / 1.2f) + 1;
            for (int k = 1; k < steps && clear; k++) {
                float t = (float)k / steps;
                clear = !city.blocked(g.nodes[i].p.x + (g.nodes[j].p.x - g.nodes[i].p.x) * t, g.nodes[i].p.z + (g.nodes[j].p.z - g.nodes[i].p.z) * t, 0.4f);
            }
            if (clear && gCity) {            // связка может пересечь улицу поперёк, но не идти вдоль проезжей части
                V2 A = g.nodes[i].p, B = g.nodes[j].p;
                float mnx = std::min(A.x, B.x) - 16, mxx = std::max(A.x, B.x) + 16, mnz = std::min(A.z, B.z) - 16, mxz = std::max(A.z, B.z) + 16;
                int on = 0, along = 0, ns = (int)(d / 0.5f) + 1; float wmax = 0; V2 ld = nrm(sub(B, A));
                for (int k = 0; k <= ns; k++) {
                    V2 p = add(A, mul(sub(B, A), (float)k / ns));
                    bool hit = false;
                    for (const Road& r : gCity->roads) {
                        if (r.cls > 3 || r.dirt || hit) continue;
                        for (size_t q = 0; q + 1 < r.pts.size(); q++) {
                            const V2 &a = r.pts[q], &c = r.pts[q + 1];
                            if (std::max(a.x, c.x) < mnx || std::min(a.x, c.x) > mxx || std::max(a.z, c.z) < mnz || std::min(a.z, c.z) > mxz) continue;
                            if (distPointSeg(p.x, p.z, a, c) < r.w * 0.5f) { hit = true; wmax = std::max(wmax, r.w); if (std::fabs(dot(ld, nrm(sub(c, a)))) > 0.6f) along++; break; }
                        }
                    }
                    on += hit;
                }
                if (on * 0.5f > wmax * 1.25f + 1.0f || along * 0.5f > 2.5f) clear = false;
            }
            if (clear) { bd = d; best = (int)j; }
        }
        if (best < 0) continue;
        Edge e;
        e.cls = 7; e.w = 1.2f; e.link = true;
        e.p = {g.nodes[i].p, g.nodes[best].p};
        finishEdge(e);
        e.a = (int)i; e.b = best;
        int ei = (int)g.edges.size();
        g.nodes[i].e.push_back(ei * 2);
        g.nodes[best].e.push_back(ei * 2 + 1);
        g.edges.push_back(std::move(e));
    }
}

// ------------------------------------------------------------------ шаг 5.12: экстренные службы
// Одно происшествие за раз: авария (две машины или одна, иногда с пожаром) или погоня полиции за нарушителем.
// На аварию со своих станций выезжают полиция, скорая и - если горит - пожарные; едут по кратчайшему пути с маячками,
// остальные машины прижимаются вправо и пропускают. Всё происходит недалеко от игрока, иначе он бы этого не увидел.
struct StationRt { int edge = -1; float s = 0; };       // ближайшее к воротам станции место проезжей части (s - от начала ребра)
std::vector<StationRt> gStationRt;
struct Incident {
    bool on = false;
    int kind = 0;                   // 0 авария, 1 погоня, 2 пожар в доме (шаг 5.42)
    int phase = 0;
    int a = -1, b = -1;             // авария: разбитые машины (b - вторая или -1); погоня: нарушитель и полицейская машина
    int unit[4] = {-1, -1, -1, -1};             // полиция, скорая, пожарные, вторая пожарная (только пожар в доме)
    bool sent[4] = {false, false, false, false}, arrived[4] = {false, false, false, false}, left[4] = {false, false, false, false};
    float arrT[4] = {0, 0, 0, 0}, sentT[4] = {0, 0, 0, 0};
    float fireY = 0, heat = 0, gap = 6; V2 wallN{0, 0}; bool patient = false, taken = false;       // шаг 5.42: окно, где горит; пострадавший
    float t = 0, phaseT = 0, dispatchAt = 0, fireAt = -1, fireOutT = -1, waterT = 0, farT = 0, replan = 0;
    bool wantFire = false, fire = false, fireOut = false, water = false, dispatched = false;
    V2 pos{0, 0};
    int code = -1, lane = 0;
    float goalS = 0;
    std::string street;
};
Incident gInc;
float gCrashIn = 210, gChaseIn = 95, gEmsClock = 0, gHouseIn = 700;
int gForce = 0;
bool gEmsLog = false;
std::string gNews;
struct Burnt { V2 pos, n; float y, left; };
std::vector<Burnt> gBurnt;                  // шаг 5.42: закопчённые стены после пожаров
int gEmsHouse = 0, gEmsPatients = 0;
int gEmsCrashes = 0, gEmsChases = 0, gEmsCleared = 0, gEmsFines = 0, gEmsArrived = 0, gEmsFires = 0, gEmsFiresOut = 0, gEmsLost = 0;

void emsPrint(const char* fmt, ...) {
    if (!gEmsLog) return;
    va_list ap; va_start(ap, fmt);
    printf("EMS t=%.1f ", gEmsClock); vprintf(fmt, ap); printf("\n");
    va_end(ap); fflush(stdout);
}

// кратчайший по времени путь от конца ребра from до начала ребра to (коды: ребро * 2 + направление)
bool findRoute(int from, int to, std::vector<int>& out) {
    out.clear();
    if (from < 0 || to < 0) return false;
    const Edge& fe = gDrive.edges[from / 2];
    const Edge& te = gDrive.edges[to / 2];
    if (te.oneway && (to % 2) == 1) return false;
    int sN = endNode(fe, from % 2), tN = startNode(te, to % 2);
    size_t n = gDrive.nodes.size();
    static std::vector<float> dist;
    static std::vector<int> prev;
    dist.assign(n, 1e30f); prev.assign(n, -1);
    typedef std::pair<float, int> QI;
    std::priority_queue<QI, std::vector<QI>, std::greater<QI>> pq;
    dist[sN] = 0; pq.push({0.0f, sN});
    int back = (from / 2) * 2 + (from % 2 ? 0 : 1);
    while (!pq.empty()) {
        QI top = pq.top(); pq.pop();
        float d = top.first; int u = top.second;
        if (d > dist[u]) continue;
        if (u == tN) break;
        for (int code : gDrive.nodes[u].e) {
            const Edge& e = gDrive.edges[code / 2];
            int dr = code % 2;
            if (e.oneway && dr == 1) continue;
            int v = endNode(e, dr);
            float w = e.len / clsSpeed(e.cls) + 1.5f;
            if (u == sN && code == back) w += 30.0f;                    // разворот - только если иначе никак
            if (d + w < dist[v]) { dist[v] = d + w; prev[v] = code; pq.push({d + w, v}); }
        }
    }
    if (dist[tN] > 1e29f) return false;
    std::vector<int> rev;
    for (int u = tN; u != sN;) {
        int code = prev[u];
        if (code < 0 || rev.size() > 4000) return false;
        rev.push_back(code);
        u = startNode(gDrive.edges[code / 2], code % 2);
    }
    out.push_back(from);
    for (auto it = rev.rbegin(); it != rev.rend(); ++it) out.push_back(*it);
    out.push_back(to);
    return true;
}

bool setRoute(Car& c, int to, float goalS, int lane) {
    int from = (c.turning && c.nEdge >= 0) ? c.nEdge * 2 + c.nDir : c.edge * 2 + c.dir;
    std::vector<int> r;
    if (from == to && (c.turning || c.s <= goalS + 1.0f)) r.push_back(from);
    else if (!findRoute(from, to, r)) return false;
    c.route.swap(r); c.routeAt = 0; c.routeBad = false; c.goalS = goalS; c.goalLane = lane;
    if (!c.turning) { c.nEdge = -1; c.noNext = false; }
    return true;
}

float routeLen(const Car& c) { float L = 0; for (int code : c.route) L += gDrive.edges[code / 2].len; return L; }

float roomRight(const Car& c, float want) {
    const Edge& e = gDrive.edges[c.edge];
    return std::min(want, std::max(0.0f, e.w * 0.5f - c.off - gTypes[c.type].hw + 0.4f));
}

int carSlot(const Car& c) {
    for (size_t i = 0; i < gCars.size(); i++) if (!gCars[i].alive) { gCars[i] = c; return (int)i; }
    gCars.push_back(c);
    return (int)gCars.size() - 1;
}

float clampS(const Edge& e, int dir, float s) {
    float r0 = nodeRadius(e, startNode(e, dir)) + 1.0f, r1 = e.len - nodeRadius(e, endNode(e, dir)) - 1.0f;
    return r1 > r0 ? std::clamp(s, r0, r1) : e.len * 0.5f;
}

// экипаж выезжает со станции на место происшествия
int spawnUnit(int svc, int toCode, float goalS, int lane) {
    int st = -1;
    for (size_t i = 0; i < gCity->stations.size() && i < gStationRt.size(); i++)
        if (gCity->stations[i].service == svc && gStationRt[i].edge >= 0) { st = (int)i; break; }
    if (st < 0 || gSvcType[svc] < 0) return -1;
    const Edge& e = gDrive.edges[gStationRt[st].edge];
    Car best; bool ok = false; float bestL = 0;
    for (int dir = 0; dir < (e.oneway ? 1 : 2); dir++) {
        Car c;
        c.edge = gStationRt[st].edge; c.dir = dir;
        c.s = clampS(e, dir, dir == 0 ? gStationRt[st].s : e.len - gStationRt[st].s);
        c.lane = 0; c.off = laneOff(e, 0);
        if (!setRoute(c, toCode, goalS, lane)) continue;
        if (c.route.size() == 1) { c.lane = std::clamp(lane, 0, lanesPerDir(e) - 1); c.off = laneOff(e, c.lane); }
        float L = routeLen(c);
        if (!ok || L < bestL) { best = c; bestL = L; ok = true; }
    }
    if (!ok) return -1;
    Car& c = best;
    V2 t;
    evalEdge(e, c.dir, c.s, c.off, c.pos, t);
    c.f = t; c.bpos = c.pos;
    c.type = gSvcType[svc]; c.vk = 1.6f; c.v = 0; c.alive = true;
    c.svc = svc; c.duty = 1; c.station = st; c.incident = 0; c.ghost = 2.5f; c.seed = gRng.u();
    gStationOut[st]++;
    int id = carSlot(c);
    emsPrint("dispatch svc=%d station=%d route=%.0f m edges=%d", svc, st, bestL, (int)gCars[id].route.size());
    return id;
}

void unitHome(int ci) {                     // экипаж вернулся (или отозван): машина снова стоит у станции
    Car& u = gCars[ci];
    if (u.station >= 0 && u.station < (int)gStationOut.size() && gStationOut[u.station] > 0) gStationOut[u.station]--;
    u.station = -1;
    killCar(ci);
}

void returnUnit(int ci) {
    Car& u = gCars[ci];
    if (!u.alive) return;
    u.held = false; u.duty = 5; u.incident = -1; u.vk = u.svc == 1 ? 1.25f : 1.0f; u.latT = 0; u.ghost = 2.0f; u.slowT = 0; u.target = -1;
    bool ok = false;
    if (u.station >= 0 && u.station < (int)gStationRt.size() && gStationRt[u.station].edge >= 0) {
        const StationRt& sr = gStationRt[u.station];
        const Edge& e = gDrive.edges[sr.edge];
        Car best = u; float bestL = 0;
        for (int dir = 0; dir < (e.oneway ? 1 : 2); dir++) {
            Car c = u;
            if (!setRoute(c, sr.edge * 2 + dir, clampS(e, dir, dir == 0 ? sr.s : e.len - sr.s), 0)) continue;
            float L = routeLen(c);
            if (!ok || L < bestL) { best = c; bestL = L; ok = true; }
        }
        if (ok) u = best;
    }
    if (!ok) { if (u.station >= 0 && gStationOut[u.station] > 0) gStationOut[u.station]--; u.station = -1; u.duty = 0; u.svc = -1; u.route.clear(); }
    emsPrint("leave svc=%d %s", u.svc, ok ? "to station" : "as traffic");
}

void makeWreck(int ci) {
    Car& c = gCars[ci];
    releaseLock(ci);
    c.wreck = 1; c.held = true; c.v = 0; c.hardStop = 0; c.ram = -1; c.yieldT = 0; c.latT = c.lat; c.route.clear();
}

void rotateCar(Car& c, float ang) {
    float cs = std::cos(ang), sn = std::sin(ang);
    c.f = nrm({c.f.x * cs - c.f.z * sn, c.f.x * sn + c.f.z * cs});
}

bool isSvcType(int type) { return type == gSvcType[0] || type == gSvcType[1] || type == gSvcType[2]; }

std::string streetAt(V2 p) {
    const Road* r = gCity->nearestNamedRoad(p.x, p.z, 40.0f);
    return r ? r->name : std::string();
}

bool startCrash(bool fire) {
    int best = -1; float bs = -1e9f;
    for (size_t i = 0; i < gCars.size(); i++) {
        const Car& c = gCars[i];
        if (!c.alive || c.bus || c.plow || c.held || c.turning || c.svc >= 0 || c.duty || c.violator || c.ghost > 0 || c.dodge != 0 || isSvcType(c.type) || c.v < 4.0f) continue;
        const Edge& e = gDrive.edges[c.edge];
        float r0 = nodeRadius(e, startNode(e, c.dir)), r1 = nodeRadius(e, endNode(e, c.dir));
        if (c.s < r0 + 42.0f || e.len - r1 - c.s < 24.0f) continue;
        V2 rel = sub(c.pos, gFocus);
        float d = len(rel);
        if (d < 35.0f || d > 150.0f || !gCity->inPlay(c.pos.x, c.pos.z, 30.0f)) continue;
        float sc = -std::fabs(d - 75.0f) + (dot(rel, gFwd) > 0.3f * d ? 40.0f : 0.0f) + gRng.r(0, 25.0f);
        if (lanesPerDir(e) < 2) sc -= 500.0f;          // на широкой улице место аварии можно объехать по соседней полосе
        if (sc > bs) { bs = sc; best = (int)i; }
    }
    if (best < 0) return false;
    Car& A = gCars[best];
    int fol = -1; float fd = 45.0f;
    for (size_t j = 0; j < gCars.size(); j++) {
        const Car& o = gCars[j];
        if (!o.alive || (int)j == best || o.bus || o.held || o.turning || o.duty || o.edge != A.edge || o.dir != A.dir || o.lane != A.lane) continue;
        float ds = A.s - o.s;
        if (ds > 5.0f && ds < fd) { fd = ds; fol = (int)j; }
    }
    gInc = Incident();
    gInc.on = true; gInc.kind = 0; gInc.a = best; gInc.b = fol;
    gInc.code = A.edge * 2 + A.dir; gInc.lane = A.lane;
    gInc.wantFire = fire || gRng.f() < 0.4f;
    gInc.patient = gRng.f() < 0.55f;
    A.incident = 0; A.hardStop = fol >= 0 ? 12.0f : 8.0f;
    if (fol < 0) A.latT = roomRight(A, 1.7f);
    else { Car& B = gCars[fol]; B.incident = 0; B.ram = best; B.vk = std::max(B.vk, 1.0f) * 1.1f; }
    emsPrint("crash begin car=%d follower=%d gap=%.0f at %.0f %.0f (%.0f m from player)", best, fol, fol >= 0 ? fd : 0.0f, A.pos.x, A.pos.z, len(sub(A.pos, gFocus)));
    return true;
}

bool startChase() {
    int best = -1; float bs = -1e9f;
    for (size_t i = 0; i < gCars.size(); i++) {
        const Car& c = gCars[i];
        if (!c.alive || c.bus || c.plow || c.held || c.turning || c.svc >= 0 || c.duty || c.ghost > 0 || c.dodge != 0 || isSvcType(c.type) || c.v < 4.0f) continue;
        const Edge& e = gDrive.edges[c.edge];
        float r0 = nodeRadius(e, startNode(e, c.dir));
        if (c.s < r0 + 40.0f) continue;
        V2 rel = sub(c.pos, gFocus);
        float d = len(rel);
        if (d < 50.0f || d > 180.0f) continue;
        float sc = -std::fabs(d - 110.0f) + (dot(c.f, rel) < 0 ? 50.0f : 0.0f) + gRng.r(0, 25.0f);      // лучше тот, кто едет к игроку
        if (sc > bs) { bs = sc; best = (int)i; }
    }
    if (best < 0 || gSvcType[0] < 0) return false;
    Car& V = gCars[best];
    int pi = -1; float pd = 160.0f;
    for (size_t j = 0; j < gCars.size(); j++) {
        const Car& o = gCars[j];
        if (!o.alive || o.type != gSvcType[0] || o.held || o.duty || o.svc >= 0 || o.turning) continue;
        if (o.edge != V.edge || o.dir != V.dir || o.s > V.s - 8.0f || o.s < V.s - 70.0f) continue;       // патрульная машина едет следом
        float d = len(sub(o.pos, V.pos));
        if (d < pd) { pd = d; pi = (int)j; }
    }
    if (pi < 0) {                           // патрульной машины рядом нет: она появляется позади нарушителя, вне поля зрения
        const Edge& e = gDrive.edges[V.edge];
        Car c;
        c.edge = V.edge; c.dir = V.dir; c.lane = V.lane; c.off = V.off;
        c.s = V.s - 34.0f;
        V2 t;
        evalEdge(e, c.dir, c.s, c.off, c.pos, t);
        V2 rel = sub(c.pos, gFocus);
        float d = len(rel);
        if (d < 100.0f && dot(rel, gFwd) > 0.25f * d) return false;
        for (const Car& o : gCars) if (o.alive && len(sub(o.pos, c.pos)) < 7.0f) return false;
        c.f = t; c.bpos = c.pos; c.type = gSvcType[0]; c.v = V.v; c.alive = true; c.seed = gRng.u(); c.spin = 0;
        pi = carSlot(c);
    }
    Car& Vv = gCars[best];                  // carSlot мог передвинуть массив
    Car& P = gCars[pi];
    gInc = Incident();
    gInc.on = true; gInc.kind = 1; gInc.a = best; gInc.b = pi;
    Vv.violator = true; Vv.vk = 1.5f; Vv.incident = 0;
    P.svc = 0; P.duty = 3; P.target = best; P.vk = 1.8f; P.incident = 0; P.station = -1;
    gEmsChases++;
    emsPrint("chase begin violator=%d police=%d dist=%.0f (%.0f m from player)", best, pi, len(sub(P.pos, Vv.pos)), len(sub(Vv.pos, gFocus)));
    return true;
}

void endIncident() { gInc = Incident(); }

void cancelIncident(const char* why) {
    if (!gInc.on) return;
    emsPrint("cancel: %s", why);
    for (size_t i = 0; i < gCars.size(); i++) {
        Car& c = gCars[i];
        if (!c.alive) continue;
        if (c.incident >= 0 || c.duty == 1 || c.duty == 2) {
            if (c.station >= 0) unitHome((int)i); else killCar((int)i);
        }
    }
    endIncident();
}

// где встаёт экипаж: пожарные ближе всех к машинам, за ними полиция, дальше скорая
float unitGoal(const Incident& I, int svc) {
    static const float BACK_FIRE[3] = {11.0f, 19.0f, 0.0f}, BACK[3] = {0.0f, 8.5f, 0.0f};
    float g = I.goalS - (I.wantFire ? BACK_FIRE[svc] : BACK[svc]);
    const Edge& e = gDrive.edges[I.code / 2];
    return std::max(g, nodeRadius(e, startNode(e, I.code % 2)) + 2.0f);
}

void stepCrash(float dt) {
    Incident& I = gInc;
    Car* A = I.a >= 0 && gCars[I.a].alive ? &gCars[I.a] : nullptr;
    Car* B = I.b >= 0 && gCars[I.b].alive ? &gCars[I.b] : nullptr;
    if (I.phase == 0) {                     // до удара
        if (!A) { emsPrint("crash aborted: car gone"); if (B) { B->ram = -1; B->incident = -1; } endIncident(); return; }
        bool hit = false;
        if (B) {
            if (B->turning || B->edge != A->edge || B->dir != A->dir || I.t > 12.0f) { B->ram = -1; B->incident = -1; I.b = -1; B = nullptr; A->latT = roomRight(*A, 1.7f); }
            else {
                float gap = dot(sub(A->pos, B->pos), B->f) - gTypes[A->type].hl - gTypes[B->type].hl;
                if (gap < 0.25f) hit = true;
            }
        }
        if (!B && A->v < 0.1f && I.t > 0.6f) hit = true;
        if (!hit) return;
        if (B) {
            A->pos = add(A->pos, mul(A->f, 0.7f));
            makeWreck(I.a); makeWreck(I.b);
            rotateCar(*A, 0.32f); rotateCar(*B, -0.2f);
        } else {
            makeWreck(I.a);
            rotateCar(*A, 0.45f);
        }
        const Car& rear = B ? *B : *A;
        const Edge& e = gDrive.edges[rear.edge];
        I.pos = A->pos;
        I.goalS = clampS(e, rear.dir, rear.s - gTypes[rear.type].hl - 8.5f);
        I.street = streetAt(I.pos);
        I.phase = 1; I.phaseT = 0; I.dispatchAt = I.t + 3.0f;
        if (I.wantFire) I.fireAt = I.t + gRng.r(5.0f, 9.0f);
        gEmsCrashes++;
        gNews = I.street.empty() ? std::string("ДТП неподалёку. Экстренные службы выехали") : "ДТП: " + I.street + ". Экстренные службы выехали";
        emsPrint("crash impact cars=%d street=%s fire=%d", B ? 2 : 1, I.street.c_str(), (int)I.wantFire);
        return;
    }
    if (I.phase == 1) {
        if (!A && !B) { emsPrint("wrecks gone"); I.phase = 2; I.phaseT = 0; return; }
        if (!I.dispatched && I.t >= I.dispatchAt) {
            I.dispatched = true;
            for (int k = 0; k < 2; k++) { I.unit[k] = spawnUnit(k, I.code, unitGoal(I, k), I.lane); I.sent[k] = true; I.sentT[k] = I.t; if (I.unit[k] < 0) emsPrint("no unit svc=%d", k); }
        }
        if (I.fireAt >= 0 && !I.fire && I.t >= I.fireAt && A) {
            I.fire = true; A->wreck = 2; gEmsFires++;
            I.unit[2] = spawnUnit(2, I.code, unitGoal(I, 2), I.lane); I.sent[2] = true; I.sentT[2] = I.t;
            if (I.unit[2] < 0) emsPrint("no unit svc=2");
            gNews = "Машина загорелась после аварии. Пожарные в пути";
            emsPrint("fire started");
        }
        for (int k = 0; k < 3; k++) {
            if (I.unit[k] < 0 || I.arrived[k]) continue;
            Car& u = gCars[I.unit[k]];
            if (!u.alive) { I.unit[k] = -1; continue; }
            if (u.routeBad && !setRoute(u, I.code, unitGoal(I, k), I.lane)) { emsPrint("svc=%d lost the way", k); unitHome(I.unit[k]); I.unit[k] = -1; continue; }
            bool here = onGoalEdge(u) && (u.s >= u.goalS - 1.2f || (u.slowT > 2.5f && u.s > u.goalS - 12.0f));
            if (here || I.t - I.sentT[k] > 300.0f) {
                releaseLock(I.unit[k]);
                u.duty = 2; u.held = true; u.v = 0; u.latT = u.lat;
                I.arrived[k] = true; I.arrT[k] = I.t; gEmsArrived++;
                emsPrint("arrive svc=%d after %.0f s%s", k, I.t - I.sentT[k], here ? "" : " (timeout)");
            }
        }
        // пожар: тушат 14 с после приезда; без пожарной части выгорает сам
        I.water = I.fire && !I.fireOut && I.arrived[2] && I.unit[2] >= 0;
        if (I.water) I.waterT += dt;
        if (I.fire && !I.fireOut && (I.waterT > 14.0f || (I.unit[2] < 0 && I.t - I.fireAt > 60.0f))) {
            I.fireOut = true; I.fireOutT = I.t; I.water = false; gEmsFiresOut++;
            if (A) A->wreck = 3;
            emsPrint("fire out");
        }
        if (I.unit[1] >= 0 && I.arrived[1] && !I.left[1] && I.t > I.arrT[1] + 28.0f) {
            returnUnit(I.unit[1]); I.left[1] = true;
            if (I.patient) { gCars[I.unit[1]].patient = true; I.taken = true; gEmsPatients++; gNews = "Пострадавшего в аварии увезли в больницу"; emsPrint("patient taken"); }
        }
        if (I.unit[2] >= 0 && I.arrived[2] && !I.left[2] && I.fireOut && I.t > I.fireOutT + 8.0f) { returnUnit(I.unit[2]); I.left[2] = true; }
        bool medDone = !I.dispatched ? false : (I.unit[1] < 0 || I.left[1]);
        bool fireDone = I.fireAt < 0 || (I.fireOut && I.t > I.fireOutT + 8.0f);
        bool polDone = !I.dispatched ? false : (I.unit[0] < 0 ? I.t > I.dispatchAt + 60.0f : (I.arrived[0] && I.t > I.arrT[0] + 30.0f));
        if (medDone && fireDone && polDone) { I.phase = 2; I.phaseT = 0; emsPrint("scene clearing"); }
        return;
    }
    // фаза 2: разбор места аварии. Целые машины уезжают сами, сгоревшую убирают, когда игрок не смотрит.
    bool busy = false;
    for (int k = 0; k < 2; k++) {
        int ci = k == 0 ? I.a : I.b;
        if (ci < 0 || !gCars[ci].alive || !gCars[ci].wreck) continue;
        Car& c = gCars[ci];
        if (c.wreck == 1) {
            if (k == 1 && A && A->wreck == 1 && I.phaseT < 3.0f) { busy = true; continue; }      // сначала передняя
            c.wreck = 0; c.held = false; c.incident = -1; c.hardStop = 0; c.ram = -1; c.latT = 0; c.vk = 0.6f; c.ghost = 3.0f;
        } else {
            V2 rel = sub(c.pos, gFocus);
            float d = len(rel);
            bool seen = d < 140.0f && dot(rel, gFwd) > 0.2f * d;
            if (!seen || I.phaseT > 45.0f) killCar(ci); else busy = true;
        }
    }
    if (busy) return;
    if (I.unit[0] >= 0 && gCars[I.unit[0]].alive && !I.left[0]) { returnUnit(I.unit[0]); I.left[0] = true; }
    for (int k = 1; k < 3; k++) if (I.unit[k] >= 0 && gCars[I.unit[k]].alive && !I.left[k]) { returnUnit(I.unit[k]); I.left[k] = true; }
    gEmsCleared++;
    emsPrint("crash cleared after %.0f s", I.t);
    endIncident();
}

// ------------------------------------------------------------------ шаг 5.42: пожар в доме
// Загорается квартира в жилом доме у проезжей части. Выезжают две пожарные машины, полиция и скорая; пожарные льют воду
// в окно из двух стволов, жильцы стоят на тротуаре. Потом на стене остаётся копоть.
static int houseAt(V2 p) {
    const std::vector<Building>& B = gCity->buildings;
    for (size_t i = 0; i < B.size(); i++) {
        const Building& b = B[i];
        if (p.x < b.minx || p.x > b.maxx || p.z < b.minz || p.z > b.maxz) continue;
        if (pointInPoly(b.poly, p.x, p.z)) return (int)i;
    }
    return -1;
}
float houseGoal(const Incident& I, int k) {
    static const float BACK[4] = {21.0f, 31.0f, -4.0f, 9.5f};
    const Edge& e = gDrive.edges[I.code / 2];
    return std::max(I.goalS - BACK[k], nodeRadius(e, startNode(e, I.code % 2)) + 2.0f);
}
bool startHouseFire() {
    if (gSvcType[2] < 0 || gDrive.edges.empty()) return false;
    float bs = -1e9f; int bestCode = -1; float bestS = 0, bestY = 0, bestGap = 6; V2 bestP{0, 0}, bestN{0, 0};
    for (int tries = 0; tries < 90; tries++) {
        int ei = (int)(gRng.u() % (unsigned)gDrive.edges.size());
        const Edge& e = gDrive.edges[ei];
        if (e.len < 95.0f || e.w < 5.0f) continue;
        int dir = e.oneway ? 0 : (int)(gRng.u() & 1);
        float s = gRng.r(52.0f, e.len - 24.0f);
        V2 pos, t;
        evalEdge(e, dir, s, 0, pos, t);
        V2 rel = sub(pos, gFocus);
        float d = len(rel);
        if (d < 45.0f || d > 190.0f || !gCity->inPlay(pos.x, pos.z, 30.0f)) continue;
        V2 rt = rightOf(t);
        float q0 = (e.oneway ? e.w * 0.5f : e.w * 0.5f) + 2.5f;
        if (houseAt(add(pos, mul(rt, q0))) >= 0) continue;
        int b = -1; float q = q0;
        for (; q < 30.0f; q += 1.5f) { b = houseAt(add(pos, mul(rt, q))); if (b >= 0) break; }
        if (b < 0) continue;
        const Building& B = gCity->buildings[b];
        if (!(B.kind <= 2 || B.kind == 7) || B.levels < 3 || B.height < 8.0f) continue;
        float lo = q - 1.5f, hi = q;
        for (int it = 0; it < 7; it++) { float m = (lo + hi) * 0.5f; if (houseAt(add(pos, mul(rt, m))) == b) hi = m; else lo = m; }
        // стена должна идти примерно вдоль дороги: в двух метрах в обе стороны дом на той же глубине
        if (houseAt(add(pos, add(mul(rt, hi + 0.8f), mul(t, 2.5f)))) != b || houseAt(add(pos, add(mul(rt, hi + 0.8f), mul(t, -2.5f)))) != b) continue;
        if (houseAt(add(pos, add(mul(rt, hi - 0.8f), mul(t, 2.5f)))) >= 0 || houseAt(add(pos, add(mul(rt, hi - 0.8f), mul(t, -2.5f)))) >= 0) continue;
        float sc = -std::fabs(d - 85.0f) + (dot(rel, gFwd) > 0.3f * d ? 40.0f : 0.0f) + gRng.r(0, 25.0f) - (lanesPerDir(e) < 2 ? 30.0f : 0.0f);
        if (sc <= bs) continue;
        int fl = 1 + (int)(gRng.u() % (unsigned)std::min(B.levels - 1, 5));
        bs = sc; bestCode = ei * 2 + dir; bestS = s; bestGap = hi - e.w * 0.5f; bestP = add(pos, mul(rt, hi)); bestN = mul(rt, -1.0f);
        bestY = std::min(1.6f + fl * (B.height / std::max(1, B.levels)), B.height - 1.6f);
    }
    if (bestCode < 0) return false;
    gInc = Incident();
    gInc.on = true; gInc.kind = 2; gInc.phase = 1;
    gInc.code = bestCode; gInc.lane = lanesPerDir(gDrive.edges[bestCode / 2]) - 1; gInc.goalS = bestS;
    gInc.pos = bestP; gInc.wallN = bestN; gInc.fireY = bestY; gInc.fire = true; gInc.gap = bestGap;
    gInc.patient = gRng.f() < 0.4f;
    gInc.street = streetAt(gInc.pos);
    gEmsFires++; gEmsHouse++;
    gNews = gInc.street.empty() ? std::string("Пожар в жилом доме. Пожарные расчёты выехали") : "Пожар в жилом доме: " + gInc.street + ". Пожарные расчёты выехали";
    emsPrint("house fire at %.0f %.0f y=%.1f street=%s (%.0f m from player)", bestP.x, bestP.z, bestY, gInc.street.c_str(), len(sub(bestP, gFocus)));
    return true;
}

void stepHouse(float dt) {
    Incident& I = gInc;
    static const int SVC[4] = {0, 1, 2, 2};
    static const float AT[4] = {7.0f, 9.0f, 4.0f, 11.0f};
    for (int k = 0; k < 4; k++) {
        if (!I.sent[k] && I.t >= AT[k]) {
            I.unit[k] = spawnUnit(SVC[k], I.code, houseGoal(I, k), I.lane); I.sent[k] = true; I.sentT[k] = I.t;
            if (I.unit[k] < 0) emsPrint("no unit svc=%d", SVC[k]);
        }
        if (I.unit[k] < 0 || I.arrived[k]) continue;
        Car& u = gCars[I.unit[k]];
        if (!u.alive) { I.unit[k] = -1; continue; }
        if (u.routeBad && !setRoute(u, I.code, houseGoal(I, k), I.lane)) { emsPrint("svc=%d lost the way", SVC[k]); unitHome(I.unit[k]); I.unit[k] = -1; continue; }
        bool here = onGoalEdge(u) && (u.s >= u.goalS - 1.2f || (u.slowT > 2.5f && u.s > u.goalS - 12.0f));
        if (here || I.t - I.sentT[k] > 300.0f) {
            releaseLock(I.unit[k]);
            u.duty = 2; u.held = true; u.v = 0; u.latT = u.lat;
            I.arrived[k] = true; I.arrT[k] = I.t; gEmsArrived++;
            emsPrint("arrive svc=%d after %.0f s%s", SVC[k], I.t - I.sentT[k], here ? "" : " (timeout)");
        }
    }
    int hoses = 0;
    for (int k = 2; k < 4; k++) if (I.unit[k] >= 0 && I.arrived[k] && I.t > I.arrT[k] + 6.0f) hoses++;
    if (!I.fireOut) {
        I.water = hoses > 0;
        I.waterT += dt * hoses;
        float want = 1.0f - 0.7f * std::min(1.0f, I.waterT / 70.0f);
        I.heat += std::clamp(want - I.heat, -dt * 0.25f, dt / 9.0f);
        bool noEngines = I.sent[2] && I.sent[3] && I.unit[2] < 0 && I.unit[3] < 0;
        if (I.waterT > 70.0f || (noEngines && I.t > 100.0f) || I.t > 420.0f) {
            I.fireOut = true; I.fireOutT = I.t; I.water = false; gEmsFiresOut++;
            gNews = "Пожар в жилом доме потушен";
            emsPrint("house fire out after %.0f s", I.t);
        }
        return;
    }
    I.heat = std::max(0.0f, I.heat - dt * 0.3f);
    float q = I.t - I.fireOutT;
    if (q > 7.0f && I.unit[1] >= 0 && gCars[I.unit[1]].alive && !I.left[1]) {
        returnUnit(I.unit[1]); I.left[1] = true;
        if (I.patient && I.arrived[1]) { gCars[I.unit[1]].patient = true; I.taken = true; gEmsPatients++; gNews = "Жильца, надышавшегося дымом, увезли в больницу"; emsPrint("patient taken"); }
    }
    for (int k = 2; k < 4; k++) if (q > 12.0f + (k - 2) * 4.0f && I.unit[k] >= 0 && gCars[I.unit[k]].alive && !I.left[k]) { returnUnit(I.unit[k]); I.left[k] = true; }
    if (q < 21.0f) return;
    for (int k = 0; k < 4; k++) if (I.unit[k] >= 0 && gCars[I.unit[k]].alive && !I.left[k]) { returnUnit(I.unit[k]); I.left[k] = true; }
    if (gBurnt.size() >= 6) gBurnt.erase(gBurnt.begin());
    gBurnt.push_back({I.pos, I.wallN, I.fireY, 1500.0f});
    gEmsCleared++;
    emsPrint("house fire cleared after %.0f s", I.t);
    endIncident();
}

void stepChase(float dt) {
    Incident& I = gInc;
    Car* V = I.a >= 0 && gCars[I.a].alive ? &gCars[I.a] : nullptr;
    Car* P = I.b >= 0 && gCars[I.b].alive ? &gCars[I.b] : nullptr;
    auto release = [&](const char* why) {
        if (V) { V->violator = false; V->pulled = false; V->held = false; V->hardStop = 0; V->latT = 0; V->vk = 0.9f; V->incident = -1; V->ghost = 1.0f; }
        if (P) { P->held = false; P->duty = 0; P->svc = -1; P->target = -1; P->latT = 0; P->vk = 1.0f; P->incident = -1; P->route.clear(); P->ghost = 1.0f; }
        emsPrint("chase end: %s after %.0f s", why, I.t);
        endIncident();
    };
    if (!V || !P) { gEmsLost++; release("car gone"); return; }
    if (I.phase == 0) {
        I.replan -= dt;
        if (I.replan <= 0 || P->routeBad) {
            I.replan = 0.6f;
            int code = (V->turning && V->nEdge >= 0) ? V->nEdge * 2 + V->nDir : V->edge * 2 + V->dir;
            if (!setRoute(*P, code, 1e9f, V->lane)) P->route.clear();
        }
        const Edge& e = gDrive.edges[V->edge];
        float left = e.len - nodeRadius(e, endNode(e, V->dir)) - V->s;
        bool close = !P->turning && !V->turning && P->edge == V->edge && P->dir == V->dir && V->s - P->s > 0 && V->s - P->s < 18.0f;
        // к обочине: из левого ряда - через правый, если рядом в нём никого нет
        int nl = lanesPerDir(e);
        float kerb = laneOff(e, nl - 1) - V->off;
        kerb += std::min(1.5f, std::max(0.0f, e.w * 0.5f - laneOff(e, nl - 1) - gTypes[V->type].hw + 0.4f));
        bool room = true;
        if (close && V->lane != nl - 1)
            for (const Car& o : gCars) {
                if (!o.alive || &o == V || &o == P || o.turning || o.edge != V->edge || o.dir != V->dir) continue;
                if (o.off + o.lat + o.dodge < V->off + 1.5f) continue;
                if (o.s > V->s - 12.0f && o.s < V->s + 45.0f) { room = false; break; }
            }
        if (close && room && left > 55.0f && gCity->inPlay(V->pos.x, V->pos.z, 25.0f) && I.t > 9.0f) {
            V->pulled = true; V->latT = kerb;
            P->duty = 4; P->vk = 1.0f; P->latT = kerb;
            I.phase = 1; I.phaseT = 0;
            emsPrint("violator pulled over after %.0f s", I.t);
        } else if (I.t > 75.0f) {
            emsPrint("chase lost: dist=%.0f sameEdge=%d ds=%.0f left=%.0f inPlay=%d route=%d Pv=%.1f Vv=%.1f Pturn=%d Vturn=%d Pghost=%.1f", len(sub(P->pos, V->pos)), (int)(P->edge == V->edge && P->dir == V->dir),
                     V->s - P->s, left, (int)gCity->inPlay(V->pos.x, V->pos.z, 25.0f), (int)P->route.size(), P->v, V->v, (int)P->turning, (int)V->turning, P->ghost);
            gEmsLost++; release("lost");
        }
        return;
    }
    if (I.phase == 1) {
        if (!V->held) {                     // сначала сворачивает к обочине, там тормозит
            bool atKerb = std::fabs(V->lat - V->latT) < 0.25f || I.phaseT > 7.0f;
            V->hardStop = atKerb ? 4.5f : 0.0f;
            if (!atKerb) V->yieldT = 0.3f;
            if (atKerb && V->v < 0.1f) { releaseLock(I.a); V->held = true; }
        }
        P->route.assign(1, P->edge * 2 + P->dir); P->routeAt = 0; P->routeBad = false;
        P->goalS = V->s - gTypes[V->type].hl - gTypes[P->type].hl - 3.5f; P->goalLane = P->lane;
        if ((V->held && P->v < 0.1f && I.phaseT > 1.0f) || I.phaseT > 15.0f) {
            releaseLock(I.b);
            P->held = true; P->v = 0;
            I.phase = 2; I.phaseT = 0; I.pos = V->pos; I.street = streetAt(I.pos);
            gEmsFines++;
            gNews = I.street.empty() ? std::string("Полиция остановила нарушителя") : "Полиция остановила нарушителя: " + I.street;
            emsPrint("fine: both stopped, gap=%.1f m street=%s", len(sub(V->pos, P->pos)), I.street.c_str());
        }
        return;
    }
    if (I.phaseT > 18.0f) release("fined");
}

void emsStep(float dt) {
    gEmsClock += dt;
    // уступить дорогу сирене
    bool anyRush = false;
    for (Car& c : gCars) { if (!c.alive) continue; c.yieldT = std::max(0.0f, c.yieldT - dt); anyRush |= rushing(c); }
    if (anyRush)
        for (Car& u : gCars) {
            if (!u.alive || !rushing(u)) continue;
            bool ahead = false;
            V2 rt = rightOf(u.f);
            for (Car& o : gCars) {
                if (!o.alive || &o == &u || o.held || rushing(o) || o.violator || o.incident >= 0) continue;
                V2 rel = sub(o.pos, u.pos);
                if (std::fabs(rel.x) > 70 || std::fabs(rel.z) > 70) continue;
                float ah = dot(rel, u.f), lt = dot(rel, rt), df = dot(o.f, u.f);
                if (df > 0.5f && ah > -4.0f && ah < 45.0f && std::fabs(lt) < 5.0f) { o.yieldT = 1.2f; o.yieldSide = lt < -1.2f ? -1 : 1; if (ah > 0 && ah < 32.0f) ahead = true; }
                else if (df < -0.5f && ah > 0 && ah < 60.0f && std::fabs(lt) < 8.0f) { o.yieldT = 1.0f; o.yieldSide = 1; }
            }
            u.latT = ahead && !(onGoalEdge(u) && u.s > u.goalS - 45.0f) ? -1.7f : 0.0f;
        }
    for (Car& c : gCars) {
        if (!c.alive || c.held) continue;
        if (c.incident < 0 && c.duty == 0 && !c.violator)
            c.latT = c.yieldT <= 0 ? 0.0f : c.yieldSide > 0 ? roomRight(c, 1.2f) : -std::min(1.0f, std::max(0.0f, c.off - gTypes[c.type].hw - 0.3f));
    }
    // полоса перед местом аварии закрыта: машины заранее перестраиваются в соседнюю (если она есть) и после аварии возвращаются
    if (gInc.on && gInc.kind != 1 && gInc.phase >= 1 && gInc.code >= 0) {
        int ei = gInc.code / 2, dir = gInc.code % 2;
        const Edge& e = gDrive.edges[ei];
        int nl = lanesPerDir(e);
        float z0 = 1e9f, z1 = -1e9f;
        for (const Car& c : gCars) if (c.alive && c.held && c.incident >= 0 && !c.turning && c.edge == ei && c.dir == dir) { z0 = std::min(z0, c.s); z1 = std::max(z1, c.s); }
        if (nl >= 2 && z1 >= z0) {
            z0 -= 65.0f; z1 += 9.0f;
            int L = std::clamp(gInc.lane, 0, nl - 1), tl = L > 0 ? L - 1 : L + 1;
            float shift = laneOff(e, tl) - laneOff(e, L);
            for (Car& c : gCars) {
                if (!c.alive || c.held || c.turning || c.edge != ei || c.dir != dir || c.lane != L || c.s < z0 || c.s > z1) continue;
                if (c.incident >= 0 || (c.duty != 0 && c.duty != 5) || c.violator) continue;
                bool free = true;
                float want = c.off + shift;
                for (const Car& o : gCars) {
                    if (!o.alive || &o == &c || o.turning || o.edge != ei || o.dir != dir) continue;
                    if (std::fabs(o.off + o.lat + o.dodge - want) > 1.7f) continue;
                    if (std::fabs(o.s - c.s) < gTypes[o.type].hl + gTypes[c.type].hl + 2.5f) { free = false; break; }
                }
                if (free || std::fabs(c.lat) > std::fabs(shift) * 0.4f) c.latT = shift;
                else { c.latT = c.lat; c.yieldT = std::max(c.yieldT, 0.2f); }
            }
        }
    }
    // экипажи, возвращающиеся на станцию
    for (size_t i = 0; i < gCars.size(); i++) {
        Car& u = gCars[i];
        if (!u.alive || u.duty != 5) continue;
        if (u.routeBad && !u.route.empty()) { int to = u.route.back(); if (!setRoute(u, to, u.goalS, 0)) { unitHome((int)i); continue; } }
        float d = len(sub(u.pos, gFocus));
        if ((onGoalEdge(u) && u.s >= u.goalS - 3.0f) || d > 520.0f) { emsPrint("home svc=%d", u.svc); unitHome((int)i); }
    }
    for (size_t i = 0; i < gBurnt.size();) { gBurnt[i].left -= dt; if (gBurnt[i].left <= 0) gBurnt.erase(gBurnt.begin() + i); else i++; }
    if (!gInc.on) {
        gCrashIn -= dt; gChaseIn -= dt; gHouseIn -= dt;
        if (gForce == 4 || (gHouseIn <= 0 && gForce == 0)) {
            if (startHouseFire()) { gHouseIn = gRng.r(900.0f, 1500.0f); gForce = 0; }
            else if (gHouseIn <= 0) gHouseIn = 20.0f;
            return;
        }
        if (gForce == 1 || gForce == 2 || gCrashIn <= 0) {
            if (startCrash(gForce == 2)) { gCrashIn = gRng.r(300.0f, 540.0f); gForce = 0; }
            else if (gCrashIn <= 0) gCrashIn = 4.0f;
        } else if (gForce == 3 || gChaseIn <= 0) {
            if (startChase()) { gChaseIn = gRng.r(200.0f, 380.0f); gForce = 0; }
            else if (gChaseIn <= 0) gChaseIn = 4.0f;
        }
        return;
    }
    gInc.t += dt; gInc.phaseT += dt;
    V2 ip = gInc.pos;
    if (gInc.kind == 1 || gInc.phase == 0) { int ci = gInc.a; if (ci >= 0 && gCars[ci].alive) ip = gCars[ci].pos; }
    gInc.farT = len(sub(ip, gFocus)) > 430.0f ? gInc.farT + dt : 0.0f;
    if (gInc.farT > 10.0f) { cancelIncident("player is far away"); return; }
    if (gInc.kind == 0) stepCrash(dt); else if (gInc.kind == 2) stepHouse(dt); else stepChase(dt);
}

bool emsKeep(const Car& c) { return c.incident >= 0 || c.duty != 0 || c.violator; }

void emsInit(const City& city) {
    for (int k = 0; k < 3; k++) gSvcType[k] = -1;
    for (size_t i = 0; i < gTypes.size(); i++) {
        const std::string& n = gTypes[i].name;
        if (n.compare(0, 8, "v_police") == 0 && gSvcType[0] < 0) gSvcType[0] = (int)i;
        else if (n.compare(0, 7, "v_ambul") == 0 && gSvcType[1] < 0) gSvcType[1] = (int)i;
        else if (n.compare(0, 6, "v_fire") == 0 && gSvcType[2] < 0) gSvcType[2] = (int)i;
    }
    gStationRt.assign(city.stations.size(), StationRt());
    gStationOut.assign(city.stations.size(), 0);
    for (size_t k = 0; k < city.stations.size(); k++) {
        V2 g = city.stations[k].gate;
        float bd = 30.0f;
        for (size_t ei = 0; ei < gDrive.edges.size(); ei++) {
            const Edge& e = gDrive.edges[ei];
            for (size_t i = 0; i + 1 < e.p.size(); i++) {
                float t;
                float d = distPointSeg(g.x, g.z, e.p[i], e.p[i + 1], &t);
                if (d < bd) { bd = d; gStationRt[k].edge = (int)ei; gStationRt[k].s = e.cum[i] + t * (e.cum[i + 1] - e.cum[i]); }
            }
        }
    }
    gInc = Incident();
    gCrashIn = gRng.r(150.0f, 300.0f); gChaseIn = gRng.r(60.0f, 140.0f); gHouseIn = gRng.r(500.0f, 900.0f); gBurnt.clear();
}

// ------------------------------------------------------------------ шаг 5.13: снегоуборочные машины
void plowInit() {
    gPlowType = -1;
    for (size_t i = 0; i < gTypes.size(); i++) if (gTypes[i].name.compare(0, 13, "v_dump@orange") == 0) { gPlowType = (int)i; break; }
    if (gPlowType < 0) for (size_t i = 0; i < gTypes.size(); i++) if (gTypes[i].name.compare(0, 6, "v_dump") == 0 || gTypes[i].name.compare(0, 7, "v_truck") == 0) { gPlowType = (int)i; break; }
    size_t ne = gDrive.edges.size();
    gPlowed.assign(ne * 2, 0); gPlowVirt.assign(ne, 0); gPlowDay = false;
    gPlowAt.assign(ne, 7.0f);
    for (size_t i = 0; i < ne; i++) {
        const Edge& e = gDrive.edges[i];
        unsigned h = (unsigned)i * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        float u = (h & 0xffff) / 65535.0f;
        gPlowAt[i] = (e.cls <= 1 ? 5.6f : e.cls == 2 ? 6.1f : 6.7f) + u * (e.cls <= 1 ? 1.4f : 2.6f);      // сначала магистрали, потом жилые улицы
    }
    gPlowWork = false; gPlowCatch = false; gPlowMarks.clear(); gPlowLines.clear(); gPlowDone = 0; gPlowSpawned = 0;
}

// улица убрана без машины (игрок далеко): вся ширина, валы по обеим сторонам; устья уже убранных соседних улиц прочищаем заново
void plowVirtual(int ei) {
    const Edge& e = gDrive.edges[ei];
    for (size_t i = 0; i + 1 < e.p.size(); i++) gPlowLines.push_back({e.p[i], e.p[i + 1], e.w, true});
    gPlowed[ei * 2] = gPlowed[ei * 2 + 1] = 1; gPlowVirt[ei] = 1;
    gPlowDone++;
    for (int nd : {e.a, e.b}) {
        if (nd < 0) continue;
        for (int code : gDrive.nodes[nd].e) {
            int oi = code / 2;
            if (oi == ei || !(gPlowed[oi * 2] || gPlowed[oi * 2 + 1])) continue;
            const Edge& o = gDrive.edges[oi];
            V2 p0, p1, tt;
            int dir = code % 2;                     // 0 - узел в начале ребра
            float L = std::min(o.len, e.w * 0.5f + 5.0f);
            evalEdge(o, dir, 0, 0, p0, tt); evalEdge(o, dir, L, 0, p1, tt);
            gPlowLines.push_back({p0, p1, o.w, false});
        }
    }
}

float edgeDist(const Edge& e, V2 p) {
    float d = 1e9f;
    for (size_t i = 0; i + 1 < e.p.size(); i++) d = std::min(d, distPointSeg(p.x, p.z, e.p[i], e.p[i + 1]));
    return d;
}

bool spawnPlow(float rmin, float rmax, bool anyEdge) {
    if (gPlowType < 0) return false;
    int ei, dir;
    if (anyEdge) {
        ei = pickEdge(gDrive);
        if (ei < 0) return false;
        dir = gDrive.edges[ei].oneway ? 0 : (int)(gRng.u() & 1);
    } else {                        // только на ещё не убранную половину улицы
        static std::vector<int> todo;
        todo.clear();
        for (size_t k = 0; k < gPlowed.size(); k++) if (!gPlowed[k] && !(gDrive.edges[k / 2].oneway && (k & 1))) todo.push_back((int)k);
        if (todo.empty()) return false;
        int code = todo[gRng.u() % todo.size()];
        ei = code / 2; dir = code % 2;
    }
    const Edge& e = gDrive.edges[ei];
    float r0 = nodeRadius(e, startNode(e, dir)) + 5, r1 = e.len - nodeRadius(e, endNode(e, dir)) - 5;
    if (r1 <= r0 + 6) return false;
    Car c;
    c.edge = ei; c.dir = dir;
    c.lane = lanesPerDir(e) - 1;
    c.off = laneOff(e, c.lane);
    c.s = gRng.r(r0, r1);
    V2 t;
    evalEdge(e, dir, c.s, c.off, c.pos, t);
    float d = len(sub(c.pos, gFocus));
    if (d < rmin || d > rmax) return false;
    for (const Car& o : gCars) if (o.alive && len(sub(o.pos, c.pos)) < 18.0f) return false;
    for (const Blocker& b : gBlock) if (len(sub(V2{b.x, b.z}, c.pos)) < 14.0f) return false;
    c.f = t; c.bpos = c.pos;
    c.type = gPlowType; c.plow = true;
    c.vk = 0.5f;
    c.v = 4.0f;
    c.seed = gRng.u();
    c.alive = true;
    gPlowSpawned++;
    for (Car& slot : gCars) if (!slot.alive) { slot = c; return true; }
    gCars.push_back(c);
    return true;
}

void plowStep(float dt) {
    if (gPlowed.empty()) return;
    int ne = (int)gDrive.edges.size();
    // улицы вдали от игрока убираются сами, по расписанию
    if (gPlowCatch) {
        for (int i = 0; i < ne; i++) if (!gPlowVirt[i] && gHour >= gPlowAt[i]) plowVirtual(i);
        gPlowCatch = false; gPlowDay = true;
    } else if (gPlowDay) {
        for (int k = 0; k < 6 && ne > 0; k++) {
            int i = gPlowScan++ % ne;
            if (gPlowVirt[i] || gHour < gPlowAt[i]) continue;
            float d = edgeDist(gDrive.edges[i], gFocus);
            if (d > (gHour > 10.5f ? 140.0f : 240.0f)) plowVirtual(i);
        }
    }
    // машины рядом с игроком
    int n = 0;
    for (Car& c : gCars) {
        if (!c.alive || !c.plow) continue;
        n++;
        const Edge& e = gDrive.edges[c.edge];
        const CarType& T = gTypes[c.type];
        if (c.v < 0.3f) continue;
        PlowMark m;
        m.x = c.pos.x + c.f.x * (T.hl + 0.6f); m.z = c.pos.z + c.f.z * (T.hl + 0.6f);
        m.fx = c.f.x; m.fz = c.f.z;
        m.back = 1.2f + c.v * dt; m.fwd = 0.5f;
        float r0 = nodeRadius(e, startNode(e, c.dir)), r1 = nodeRadius(e, endNode(e, c.dir));
        if (c.turning) { m.left = 1.9f; m.right = 1.9f; m.bank = false; }
        else {
            m.left = (e.oneway ? c.off + e.w * 0.5f : c.off) + 0.15f;
            m.right = e.w * 0.5f - c.off - 0.1f;
            m.bank = c.s > r0 + 3.0f && c.s < e.len - r1 - 3.0f;
            if (c.s > e.len * 0.5f) { int code = c.edge * 2 + c.dir; if (!gPlowed[code]) { gPlowed[code] = 1; gPlowDone++; } if (e.oneway) gPlowed[c.edge * 2 + 1] = 1; }
        }
        gPlowMarks.push_back(m);
    }
    gPlowT -= dt;
    if (gPlowWork && gPlowT <= 0 && n < 2 && gHour < 11.0f) {
        gPlowT = 4.0f;
        for (int k = 0; k < 120; k++) if (spawnPlow(CAR_SPAWN_NEAR - 70.0f, CAR_SPAWN_FAR, false)) break;
    }
}

}  // namespace

// ------------------------------------------------------------------ наружу
void plowSet(bool work, bool fresh) {
    gPlowWork = work;
    if (fresh) { std::fill(gPlowed.begin(), gPlowed.end(), 0); std::fill(gPlowVirt.begin(), gPlowVirt.end(), 0); gPlowDone = 0; gPlowDay = true; }
}
void plowCatchUp() { gPlowCatch = true; }
void plowTake(std::vector<PlowMark>& marks, std::vector<PlowLine>& lines) { marks.swap(gPlowMarks); lines.swap(gPlowLines); gPlowMarks.clear(); gPlowLines.clear(); }
bool plowForce() {
    for (int k = 0; k < 4000; k++) if (spawnPlow(28.0f, 70.0f, true)) return true;
    return false;
}
bool plowPos(float& x, float& z, float& fx, float& fz) {
    float bd = 1e9f; bool ok = false;
    for (const Car& c : gCars) {
        if (!c.alive || !c.plow) continue;
        float d = len(sub(c.pos, gFocus));
        if (d < bd) { bd = d; x = c.pos.x; z = c.pos.z; fx = c.f.x; fz = c.f.z; ok = true; }
    }
    return ok;
}
int plows() { int n = 0; for (const Car& c : gCars) n += c.alive && c.plow; return n; }
std::string plowInfo() {
    int left = 0;
    for (size_t i = 0; i < gPlowed.size(); i++) left += !gPlowed[i];
    int virt = 0;
    for (unsigned char v : gPlowVirt) virt += v;
    return TextFormat("plows=%d spawned=%d done=%d left=%d virt=%d/%d work=%d hour=%.2f", plows(), gPlowSpawned, gPlowDone, left, virt, (int)gPlowVirt.size(), (int)gPlowWork, gHour);
}

bool init(const City& city, const std::string& assets, unsigned seed) {
    gCity = &city;
    gRng.s = seed ? seed : 1u;
    gTypes.clear(); gTypeWeight = 0;
    std::string txt;
    if (plat::readText(assets + "models/cars.txt", txt)) {
        std::istringstream ss(txt);
        std::string line;
        while (std::getline(ss, line)) {
            std::istringstream ls(line);
            std::string tag;
            CarType t;
            if (!(ls >> tag)) continue;
            if (tag == "busext") { ls >> gBusExtName; continue; }
            if (tag != "car") continue;
            if (!(ls >> t.name >> t.weight >> t.hl >> t.hw >> t.h >> t.wr >> t.wsx >> t.wx >> t.zf >> t.zr >> t.speed)) continue;
            if (ls >> t.wheelN >> t.wheelRN) { if (!(ls >> t.park)) t.park = 1; } else { t.wheelN.clear(); t.wheelRN.clear(); }
            gTypeWeight += t.weight;
            gTypes.push_back(t);
        }
    }
    gDrive = Graph(); gWalk = Graph();
    buildGraph(city, gDrive, [](const Road& r) { return r.cls >= 0 && r.cls <= 3 && !r.dirt; });
    {
        City wc;                            // только границы и дороги: пешеходная сеть с тротуарами
        wc.minx = city.minx; wc.minz = city.minz; wc.maxx = city.maxx; wc.maxz = city.maxz;
        buildWalkRoads(city, wc.roads);
        buildGraph(wc, gWalk, [](const Road&) { return true; });
    }
    linkDeadEnds(city, gWalk);
    makeWeights(gDrive, false);
    makeWeights(gWalk, true);
    gDriveSamples.clear(); gDriveW.clear(); gWalkSamples.clear(); gWalkW.clear();
    for (int pass = 0; pass < 2; pass++) {
        const Graph& g = pass ? gWalk : gDrive;
        for (const Edge& e : g.edges) {
            if (e.link) continue;
            float k = pass ? (e.cls == 6 || e.cls == 5 ? 1.0f : e.cls == 4 ? 0.15f : 0.4f) : lanesPerDir(e) * (e.oneway ? 1.0f : 2.0f) * (e.cls <= 2 ? 1.0f : 0.6f);
            int n = std::max(1, (int)(e.len / 20.0f));
            for (int i = 0; i < n; i++) {
                V2 q, t;
                evalEdge(e, 0, (i + 0.5f) * e.len / n, 0, q, t);
                (pass ? gWalkSamples : gDriveSamples).push_back(q);
                (pass ? gWalkW : gDriveW).push_back(e.len / n * k);
            }
        }
    }
    gCars.clear(); gPeds.clear(); gParked.clear(); gParkGrid.clear();
    emsInit(city);
    plowInit();                      // шаг 5.12: службы - до расстановки стоящих машин
    if (!gTypes.empty()) makeParked(city);
    gBusType = -1; gHeld = -1;
    for (size_t i = 0; i < gTypes.size(); i++) if (gTypes[i].name == "bus") gBusType = (int)i;
    makeStops(city);
    gReady = true; gFilled = false;
    return true;
}

void setQuality(int maxCars, int maxPeds, float parkedDist) { gMaxCars = maxCars; gMaxPeds = maxPeds; gParkDist = parkedDist; gLodK = std::clamp(parkedDist / 340.0f, 0.4f, 1.0f); }

void clear() {
    for (size_t i = 0; i < gCars.size(); i++) if (gCars[i].alive && (int)i != gHeld) killCar((int)i);
    for (Ped& p : gPeds) p.alive = false;
    for (Node& n : gDrive.nodes) n.occ.clear();
    gFilled = false;
    gInc = Incident();
    for (int& k : gStationOut) k = 0;
}

int cars() { int n = 0; for (const Car& c : gCars) n += c.alive; return n; }
int peds() { int n = 0; for (const Ped& p : gPeds) n += p.alive; return n; }
int parked() { return (int)gParked.size(); }
int buses() { return buses_(); }
int busStops() { return busStops_(); }
BusState busState(int id) { return busState_(id); }
Vector3 busPoint(int id, float lx, float y, float lz) { return busPoint_(id, lx, y, lz); }
int busPuppet(unsigned key, float x, float z, float yaw, float v, bool open) { return gReady ? busPuppet_(key, x, z, yaw, v, open) : -1; }
void busPuppetDrop(unsigned key) { if (gReady) busPuppetDrop_(key); }
void busLend(int id) { gLent = id; }
int busHeld() { return gHeld; }
int busAt(float x, float z, float r) { return busAt_(x, z, r); }
bool carHit(float x, float z, float r) { return gReady && carHit_(x, z, r); }
void busHold(int id) { busHold_(id); }
bool busStopSpot(int k, float side, Vector3& out, Vector3& fwd) {
    if (k < 0 || k >= (int)gStops.size()) return false;
    const Stop& st = gStops[k];
    const Edge& e = gDrive.edges[st.edge];
    V2 p, t;
    evalEdge(e, st.dir, st.s, laneOff(e, lanesPerDir(e) - 1), p, t);
    V2 r = rightOf(t);
    out = {p.x + r.x * side, 0, p.z + r.z * side};
    fwd = {t.x, 0, t.z};
    return true;
}
std::string busInfo() { return busInfo_(); }


// ---- диагностика ИИ (ключ --trafficsim): сколько времени машины едут по встречной и люди идут по проезжей части
double gDgCar = 0, gDgCarBad = 0, gDgPed = 0, gDgPedBad = 0, gDgPedCross = 0;
int gDgPrint = 0; double gDgCls[12] = {0};
static const bool gDiag = std::getenv("SHOPSIM_AIDIAG") != nullptr;
static void diagStep(float dt) {
    if (!gDiag || !gCity) return;
    auto probe = [&](V2 p, V2 f, bool car, float hw) {
        // ближайшая проезжая часть
        const Road* br = nullptr; float bd = 1e9f; V2 bdir{1, 0}; float lat = 0;
        int gx = 0; (void)gx;
        for (const Road& r : gCity->roads) {
            if (r.cls > 3 || r.dirt) continue;
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                V2 a{r.pts[i].x, r.pts[i].z}, b{r.pts[i + 1].x, r.pts[i + 1].z};
                if (std::min(a.x, b.x) - 12 > p.x || std::max(a.x, b.x) + 12 < p.x || std::min(a.z, b.z) - 12 > p.z || std::max(a.z, b.z) + 12 < p.z) continue;
                V2 d = sub(b, a); float L = len(d); if (L < 0.01f) continue;
                d = mul(d, 1 / L);
                float t = std::clamp(dot(sub(p, a), d), 0.0f, L);
                V2 q = add(a, mul(d, t));
                float dd = len(sub(p, q));
                if (dd - r.w * 0.5f < bd) { bd = dd - r.w * 0.5f; br = &r; bdir = d; lat = crs(d, sub(p, a)); }
            }
        }
        if (!br) return 0;
        float al = dot(bdir, f);
        if (car) {
            if (br->oneway || std::fabs(al) < 0.93f || bd > 0) return 0;
            // lat > 0 = слева от оси по направлению bdir? проверяем знаком rightOf
            float side = dot(rightOf(bdir), V2{1, 0}) * 0 + (crs(bdir, rightOf(bdir)) > 0 ? 1.0f : -1.0f) * (al > 0 ? lat : -lat);      // > 0 = правая сторона по ходу
            return side - hw < -0.35f ? 2 : 1;
        }
        if (bd > -0.4f) return 0;                       // не на проезжей части
        return std::fabs(al) > 0.75f ? 2 : 3;           // 2 = идёт вдоль дороги, 3 = переходит
    };
    for (const Car& c : gCars) {
        if (!c.alive || c.v < 1.0f) continue;
        const Edge& e = gDrive.edges[c.edge];
        int k = probe(c.pos, c.f, true, gTypes[c.type].hw);
        if (!k) continue;
        gDgCar += dt;
        if (k == 2) { gDgCarBad += dt; if (gDgPrint < 40) { gDgPrint++; float rs = c.dir ? e.len - c.s : c.s; fprintf(stderr, "DIAG car wrong side at %.1f %.1f f %.2f %.2f off %.2f dodge %.2f bus %d cls %d w %.1f lanes %d ow %d hw %.2f turning %d t %.2f tLen %.1f rs %.1f/%.1f ncls %d\n", c.pos.x, c.pos.z, c.f.x, c.f.z, c.off, c.dodge, (int)c.bus, e.cls, e.w, e.lanes, (int)e.oneway, gTypes[c.type].hw, (int)c.turning, c.turning ? c.tS / c.tLen : 0.0f, c.tLen, rs, e.len, c.nEdge >= 0 ? gDrive.edges[c.nEdge].cls : -1); } }
    }
    for (const Ped& q : gPeds) {
        if (!q.alive) continue;
        gDgPed += dt;
        int k = probe(q.pos, q.f, false, 0);
        if (k == 2) { gDgPedBad += dt; gDgCls[gWalk.edges[q.edge].link ? 11 : std::min(10, (int)gWalk.edges[q.edge].cls)] += dt; if (gDgPrint < 24) { gDgPrint++; const Edge& e = gWalk.edges[q.edge]; fprintf(stderr, "DIAG ped along road at %.1f %.1f edge cls %d link %d w %.1f off %.2f\n", q.pos.x, q.pos.z, e.cls, (int)e.link, e.w, q.off); } }
        else if (k == 3) gDgPedCross += dt;
    }
}

void update(float dt, Vector3 focus, Vector3 fwd, float hour, const Blocker* bl, int nbl) {
    if (!gReady) return;
    V2 nf = {focus.x, focus.z};
    if (gFilled && len(sub(nf, gFocus)) > 120.0f) clear();        // игрока перенесли - заселяем улицы заново
    gFocus = nf; gHour = hour;
    gJamT -= dt;                                   // шаг 5.36: иногда в час пик неподалёку собирается пробка (на час-полтора игрового времени)
    if (gJamR > 0 && (hour > gJamUntil || hour < gJamUntil - 3.0f || len(sub(gJam, gFocus)) > 420.0f)) gJamR = 0;
    if (gJamR <= 0 && gJamT <= 0) {
        gJamT = 20.0f;
        if (rushHour(hour) && GetRandomValue(0, 99) < 45) {
            int best = -1; float bd = 1e9f;
            for (size_t i = 0; i < gCars.size(); i++) {
                const Car& c = gCars[i];
                if (!c.alive || c.bus) continue;
                float d = len(sub(c.pos, gFocus));
                if (d > 70.0f && d < 230.0f && std::fabs(d - 130.0f) < bd) { bd = std::fabs(d - 130.0f); best = (int)i; }
            }
            if (best >= 0) { gJam = gCars[best].pos; gJamR = 60.0f; gJamUntil = hour + 1.3f; }
        }
    }
    gBlock.assign(bl, bl + nbl);
    V2 fw = nrm({fwd.x, fwd.z});
    gFwd = fw;
    gDensT -= dt;
    if (gDensT <= 0 || !gFilled) {             // сколько улиц вокруг: на окраине и машин, и людей меньше
        gDensT = 1.0f;
        float dl = 0, wl = 0;
        for (size_t i = 0; i < gDriveSamples.size(); i++) if (len(sub(gDriveSamples[i], gFocus)) < CAR_SPAWN_FAR) dl += gDriveW[i];
        for (size_t i = 0; i < gWalkSamples.size(); i++) if (len(sub(gWalkSamples[i], gFocus)) < PED_SPAWN_FAR) wl += gWalkW[i];
        gCapCars = (int)(dl / 85.0f); gCapPeds = (int)(wl / 26.0f);
    }
    int wantCars = gTypes.empty() ? 0 : (int)std::lround(std::min(gMaxCars, gCapCars) * carFactor(hour));
    int wantPeds = ppl::ready() ? (int)std::lround(std::min(gMaxPeds, gCapPeds) * pedFactor(hour)) : 0;
    int nc = cars(), np = peds();
    bool first = !gFilled;
    if (!gFilled) {
        for (int k = 0; k < 6000 && nc < wantCars; k++) nc += spawnCar(22.0f, CAR_SPAWN_FAR);
        for (int k = 0; k < 6000 && np < wantPeds; k++) np += spawnPed(5.0f, PED_SPAWN_FAR, fw, false);
        gFilled = true;
    } else {
        for (int k = 0; k < 40 && nc < wantCars; k++) if (spawnCar(CAR_SPAWN_NEAR, CAR_SPAWN_FAR)) { nc++; break; }
        for (int k = 0; k < 40 && np < wantPeds; k++) if (spawnPed(PED_SPAWN_NEAR, PED_SPAWN_FAR, fw, true)) { np++; break; }
    }
    for (size_t i = 0; i < gCars.size(); i++) {
        if (!gCars[i].alive) continue;
        if (gCars[i].puppet) {                 // шаг 5.56: автобус из сети - пропал из пакетов, значит убираем (кроме того, в котором едет игрок)
            Car& pc = gCars[i];
            pc.pttl -= dt; pc.spin += pc.v * dt / 0.48f;
            if (pc.pttl <= 0 && (int)i != gHeld) killCar((int)i);
            continue;
        }
        if (len(sub(gCars[i].pos, gFocus)) > CAR_KILL && (int)i != gHeld && (int)i != gLent && !emsKeep(gCars[i])) { killCar((int)i); continue; }
        updateCar((int)i, dt);
    }
    // автобусы: держим пару рядом с игроком
    gHoldWait = std::max(0.0f, gHoldWait - dt);
    gBusT -= dt;
    if (gBusType >= 0 && gBusT <= 0) {
        gBusT = 1.5f;
        if (buses_() < gWantBus) for (int k = 0; k < 60; k++) if (spawnBus(first ? 35.0f : 95.0f, CAR_SPAWN_FAR + 60.0f)) break;
    }
    for (Ped& p : gPeds) {
        if (!p.alive) continue;
        if (len(sub(p.pos, gFocus)) > PED_KILL) { p.alive = false; continue; }
        updatePed(p, dt);
    }
    if (!gTypes.empty()) emsStep(dt);
    plowStep(dt);
    diagStep(dt);
}

void setDark(bool dark) { gDark = dark; }

static int gTakeNear = 0, gTakeStreet = 0, gTakeWall = 0;      // для диагностики: сколько прохожих было рядом и почему их не взяли
std::string takeInfo() { return TextFormat("near=%d street=%d wall=%d", gTakeNear, gTakeStreet, gTakeWall); }
// отрезок a-b пересекает проезжую часть улицы (дворовые проезды не в счёт)
static bool crossesStreet(V2 a, V2 b) {
    V2 d = sub(b, a);
    for (const Edge& e : gDrive.edges) {
        if (e.w < 5.0f || e.p.size() < 2) continue;
        if (len(sub(e.p.front(), a)) > e.len + 40.0f) continue;
        for (size_t i = 0; i + 1 < e.p.size(); i++) {
            V2 p = e.p[i], q = sub(e.p[i + 1], e.p[i]);
            float den = d.x * q.z - d.z * q.x;
            if (std::fabs(den) < 1e-6f) continue;
            V2 ap = sub(p, a);
            float t = (ap.x * q.z - ap.z * q.x) / den, u = (ap.x * d.z - ap.z * d.x) / den;
            if (t >= 0 && t <= 1 && u >= 0 && u <= 1) return true;
        }
    }
    return false;
}

bool takePed(Vector3 to, float rMin, float rMax, const std::function<bool(Vector3)>& ok, Walker& out) {
    if (!gReady) return false;
    V2 t = {to.x, to.z};
    int best = -1; float bd = rMax;
    for (size_t i = 0; i < gPeds.size(); i++) {
        const Ped& p = gPeds[i];
        if (!p.alive) continue;
        float d = len(sub(p.pos, t));
        if (d < rMin || d >= bd) continue;
        gTakeNear++;
        if (crossesStreet(p.pos, t)) { gTakeStreet++; continue; }
        if (ok && !ok({p.pos.x, 0, p.pos.z})) { gTakeWall++; continue; }
        bd = d; best = (int)i;
    }
    if (best < 0) return false;
    Ped& p = gPeds[best];
    out.valid = true; out.in = p.in; out.speed = p.speed;
    out.edge = p.edge; out.dir = p.dir; out.s = p.s; out.off = p.off;
    out.from = {p.pos.x, 0, p.pos.z};
    p.alive = false;
    return true;
}

void givePed(const Walker& w) {
    if (!gReady || !w.valid || w.edge < 0 || w.edge >= (int)gWalk.edges.size()) return;
    Ped p;
    p.edge = w.edge; p.dir = w.dir; p.s = w.s; p.off = w.off;
    p.speed = w.speed;
    p.pos = {w.in.pos.x, w.in.pos.z};
    p.f = {std::sin(w.in.ang), std::cos(w.in.ang)};
    p.in = w.in;
    p.in.inside = false;
    p.in.pos.y = 0;
    p.alive = true;
    for (Ped& slot : gPeds) if (!slot.alive) { slot = p; return; }
    gPeds.push_back(p);
}

// места в салоне (как в tools/make_bus.py): x - к левому борту, z - вперёд, высота сиденья над полом
static const float BUS_SEATS[][3] = {
    {0.57f, 1.35f, 0.0f}, {0.98f, 0.55f, 0.0f}, {0.57f, -0.25f, 0.0f}, {0.98f, -1.05f, 0.0f}, {0.57f, -1.75f, 0.0f},
    {-0.98f, 1.35f, 0.0f}, {-0.57f, -1.45f, 0.0f}, {0.98f, 2.6f, 0.24f}, {-0.98f, 2.6f, 0.24f}, {0.6f, -2.65f, 0.24f},
    {-0.7f, -5.0f, 0.40f}, {0.0f, -5.0f, 0.40f}, {0.75f, -5.0f, 0.40f}, {0.98f, -3.75f, 0.0f},
};
static unsigned hashB(unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }

// ------------------------------------------------------------------ шаг 5.26: живой салон автобуса
// Пассажиры того автобуса, в котором едет игрок или к открытым дверям которого он подошёл. В час пик заняты почти все
// места и люди стоят в проходе; перед остановкой часть пассажиров встаёт и идёт к двери, на остановке выходит, входят новые.
// Оси салона: x - к левому борту (двери справа, x < 0), z - вперёд.
struct Pax {
    int st = 0;                 // 0 сидит, 1 стоит, 2 идёт к двери, 3 ждёт у двери, 4 выходит, 5 ушёл по улице, 6 входит, 7 идёт на место
    int seat = -1, door = 1;
    float x = 0, z = 0, tx = 0, tz = 0, face = 0, t = 0, life = 0;
    unsigned look = 0; bool old = false, gone = false;
    V2 w{0, 0}, wd{0, 0};
};
struct Cabin {
    int bus = -1; bool show = false, wasOpen = false, called = false;
    std::vector<Pax> pax;
    float boardT = 0; int toBoard = 0, playerSeat = -1, exited = 0, boarded = 0;
    unsigned rnd = 1;
} gCab;
static unsigned cabRnd() { gCab.rnd = gCab.rnd * 1664525u + 1013904223u; return gCab.rnd >> 8; }
static float cabF() { return (cabRnd() & 0xffff) / 65535.0f; }
bool rushHour_() { return (gHour >= 7.0f && gHour < 9.5f) || (gHour >= 17.0f && gHour < 19.5f); }
const int NSEATS = (int)(sizeof(BUS_SEATS) / sizeof(BUS_SEATS[0]));

bool cabSeatFree(int k) {
    if (k == gCab.playerSeat) return false;
    for (const Pax& p : gCab.pax) if (!p.gone && p.seat == k && (p.st == 0 || p.st == 7)) return false;
    return true;
}

void cabinSetup(int id) {
    gCab = Cabin();
    gCab.bus = id;
    if (id < 0) return;
    const Car& c = gCars[id];
    gCab.rnd = hashB(c.seed * 31u + (unsigned)c.stops * 7919u) | 1u;
    const bool rush = rushHour_(), night = gHour >= 22.5f || gHour < 5.5f;
    const float occ = rush ? 0.93f : night ? 0.14f : 0.45f;
    for (int k = 0; k < NSEATS; k++) {
        if (cabF() > occ) continue;
        Pax p; p.st = 0; p.seat = k; p.x = BUS_SEATS[k][0]; p.z = BUS_SEATS[k][1] - 0.02f;
        p.look = cabRnd() * 2654435761u; p.old = (cabRnd() % 4) == 0;
        gCab.pax.push_back(p);
    }
    int stand = rush ? 9 + (int)(cabRnd() % 5) : night ? 0 : (int)(cabRnd() % 3);
    for (int k = 0; k < stand; k++) {
        Pax p; p.st = 1;
        p.z = -3.1f + 6.3f * (k + cabF() * 0.7f) / std::max(1, stand);
        p.x = (k % 2 ? 0.17f : -0.17f) + (cabF() - 0.5f) * 0.1f;
        p.face = (k % 2 ? 1.5708f : -1.5708f) + (cabF() - 0.5f) * 0.8f;        // держатся за поручень, лицом к окну
        p.look = cabRnd() * 2654435761u; p.old = false;
        gCab.pax.push_back(p);
    }
}

// точка салона -> мир
static V2 cabWorld(const Car& c, float x, float z) { V2 lf = mul(rightOf(c.f), -1); return add(c.pos, add(mul(lf, x), mul(c.f, z))); }

void cabinUpdate(float dt) {
    if (gCab.bus < 0) return;
    if (gCab.bus >= (int)gCars.size() || !gCars[gCab.bus].alive || !gCars[gCab.bus].bus) { cabinSetup(-1); return; }
    Car& c = gCars[gCab.bus];
    const bool open = c.dwell > 0 && c.v < 0.05f, rush = rushHour_();
    if (!open && !gCab.called && c.stopD < 48.0f && c.dwell <= 0) {          // скоро остановка: кто-то встаёт и идёт к двери
        gCab.called = true;
        int want = rush ? 3 + (int)(cabRnd() % 3) : 1 + (int)(cabRnd() % 2);
        for (int tries = 0; tries < 40 && want > 0 && !gCab.pax.empty(); tries++) {
            Pax& p = gCab.pax[cabRnd() % gCab.pax.size()];
            if (p.gone || p.st > 1) continue;
            int best = 0;
            for (int d = 1; d < 3; d++) if (std::fabs(DOOR_Z[d] - p.z) < std::fabs(DOOR_Z[best] - p.z)) best = d;
            p.door = best; p.st = 2; p.seat = -1; p.t = cabF() * 2.5f;                // встают не все разом
            p.tz = DOOR_Z[best] + (cabF() - 0.5f) * 0.7f;
            want--;
        }
    }
    if (open && !gCab.wasOpen) {
        int cap = 0;
        for (int k = 0; k < NSEATS; k++) cap += cabSeatFree(k);
        int standing = 0;
        for (const Pax& p : gCab.pax) standing += !p.gone && p.st == 1;
        cap += std::max(0, 13 - standing);
        gCab.toBoard = std::min(cap, rush ? 3 + (int)(cabRnd() % 4) : (int)(cabRnd() % 3));
        gCab.boardT = 1.6f;
    }
    if (!open && gCab.wasOpen) {
        gCab.called = false; gCab.toBoard = 0;
        for (Pax& p : gCab.pax) if (p.st == 6 && p.x < -1.3f) p.gone = true;      // не успел
    }
    gCab.wasOpen = open;
    if (open && gCab.toBoard > 0 && c.dwell > 2.5f) {
        gCab.boardT -= dt;
        if (gCab.boardT <= 0) {
            gCab.boardT = 0.9f + cabF() * 0.6f; gCab.toBoard--;
            Pax p; p.st = 6; p.door = (int)(cabRnd() % 3);
            p.x = -2.7f - cabF() * 0.5f; p.z = DOOR_Z[p.door] + (cabF() - 0.5f) * 0.5f;
            p.look = cabRnd() * 2654435761u; p.old = (cabRnd() % 5) == 0;
            gCab.pax.push_back(p); gCab.boarded++;
        }
    }
    bool busy = false;
    auto step = [&](float& v, float to, float sp) { float d = to - v; if (std::fabs(d) <= sp * dt) { v = to; return true; } v += (d > 0 ? sp : -sp) * dt; return false; };
    for (Pax& p : gCab.pax) {
        if (p.gone) continue;
        switch (p.st) {
        case 2:
            if (p.t > 0) { p.t -= dt; break; }
            if (std::fabs(p.x) > 0.05f && std::fabs(p.z - p.tz) > 0.05f) { step(p.x, 0, 0.8f); p.face = p.x > 0 ? -1.5708f : 1.5708f; break; }
            p.face = p.tz > p.z ? 0.0f : 3.1416f;
            if (step(p.z, p.tz, 0.95f)) { p.st = 3; p.face = -1.5708f; }
            break;
        case 3:
            step(p.x, -0.62f, 0.7f);
            p.face = -1.5708f;
            if (open) { p.st = 4; p.t = cabF() * 1.2f; }
            break;
        case 4:
            busy = true;
            if (p.t > 0) { p.t -= dt; break; }
            p.face = -1.5708f;
            if (step(p.x, -2.5f, 1.05f)) {
                p.st = 5; p.w = cabWorld(c, p.x, p.z);
                float dir = (cabRnd() & 1) ? 1.0f : -1.0f;
                p.wd = nrm(add(mul(c.f, dir), mul(rightOf(c.f), 0.22f)));
                p.life = 16.0f; gCab.exited++;
            }
            break;
        case 5:
            p.w = add(p.w, mul(p.wd, 1.25f * dt));
            p.life -= dt;
            if (p.life <= 0 || len(sub(p.w, gFocus)) > 30.0f) p.gone = true;
            break;
        case 6:
            busy = true;
            p.face = 1.5708f;
            if (step(p.x, 0.0f, 1.0f)) {
                int best = -1; float bd = 1e9f;
                for (int k = 0; k < NSEATS; k++) if (cabSeatFree(k)) { float d = std::fabs(BUS_SEATS[k][1] - p.z) + cabF() * 1.5f; if (d < bd) { bd = d; best = k; } }
                if (best >= 0 && cabF() < 0.85f) { p.seat = best; p.tx = BUS_SEATS[best][0]; p.tz = BUS_SEATS[best][1] - 0.02f; }
                else { p.seat = -1; p.tx = (cabRnd() & 1 ? 0.17f : -0.17f); p.tz = std::clamp(p.z + (cabF() - 0.5f) * 4.0f, -3.1f, 3.2f); }
                p.st = 7;
            }
            break;
        case 7:
            if (std::fabs(p.z - p.tz) > 0.02f) { p.face = p.tz > p.z ? 0.0f : 3.1416f; step(p.z, p.tz, 0.95f); break; }
            p.face = p.tx > p.x ? 1.5708f : -1.5708f;
            if (step(p.x, p.tx, 0.7f)) { p.st = p.seat >= 0 ? 0 : 1; p.face = p.seat >= 0 ? 0.0f : (p.x > 0 ? 1.5708f : -1.5708f); }
            break;
        default: break;
        }
    }
    if (busy && open && c.dwell < 1.2f && c.sinceStop < 30.0f) c.dwell = 1.2f;       // пока в дверях люди, автобус не трогается
    if (gCab.pax.size() > 80) gCab.pax.erase(std::remove_if(gCab.pax.begin(), gCab.pax.end(), [](const Pax& p) { return p.gone; }), gCab.pax.end());
}

void cabinCollect(const Car& c, std::vector<ppl::Inst>& out) {
    const bool inside = gHeld >= 0 && gHeld == gCab.bus;      // шаг 5.56: салон виден только тому, кто едет; снаружи автобус закрытый
    for (const Pax& p : gCab.pax) {
        if (p.gone) continue;
        if (!inside && p.st != 5 && p.x > -1.25f) continue;   // пассажир ещё в салоне: за непрозрачными стёклами его не видно
        ppl::Inst in;
        if (p.st == 5) {
            in.pos = {p.w.x, 0, p.w.z};
            in.ang = std::atan2(p.wd.x, p.wd.z);
            in.clip = in.clip2 = ppl::CLIP_WALK;
        } else {
            V2 w = cabWorld(c, p.x, p.z);
            float y = p.x < -1.3f ? 0.0f : 0.42f + (p.st == 0 && p.seat >= 0 ? BUS_SEATS[p.seat][2] : 0.0f);
            in.pos = {w.x, y, w.z};
            float fa = p.st == 0 ? 0.0f : p.face;                 // 0 - лицом вперёд, +90° - к левому борту, -90° - к дверям
            V2 lf = mul(rightOf(c.f), -1);
            V2 dir = add(mul(lf, std::sin(fa)), mul(c.f, std::cos(fa)));
            in.ang = std::atan2(dir.x, dir.z);
            bool walking = (p.st == 2 && p.t <= 0) || (p.st == 4 && p.t <= 0) || p.st == 6 || p.st == 7;
            in.clip = in.clip2 = p.st == 0 ? ppl::CLIP_SIT : walking ? ppl::CLIP_WALK : ppl::CLIP_IDLE;
        }
        in.sex = (p.look >> 3) & 1; in.look = p.look | 1u; in.old = p.old;
        in.blend = 1;
        in.t = in.t2 = (p.look % 97) * 0.1f + (float)GetTime();
        in.inside = false;
        out.push_back(in);
    }
}

// какой автобус показывать с салоном: тот, где игрок, либо стоящий с открытыми дверями рядом
void cabinFocus(float x, float z, float dt) {
    int want = gHeld;
    if (want < 0) {
        float best = 16.0f;
        for (size_t i = 0; i < gCars.size(); i++) {
            const Car& c = gCars[i];
            if (!c.alive || !c.bus || c.dwell <= 0 || c.v > 0.05f) continue;
            float d = len(sub(c.pos, V2{x, z}));
            if (d < best) { best = d; want = (int)i; }
        }
        if (want < 0 && gCab.bus >= 0 && gCab.bus < (int)gCars.size() && gCars[gCab.bus].alive) {      // двери закрылись: провожаем вышедших
            bool out = false;
            for (const Pax& p : gCab.pax) out |= !p.gone && p.st == 5;
            if (out && len(sub(gCars[gCab.bus].pos, V2{x, z})) < 60.0f) want = gCab.bus;
        }
    }
    if (want != gCab.bus) cabinSetup(want);
    gCab.show = gCab.bus >= 0 && (gCab.bus == gHeld || (gCars[gCab.bus].dwell > 0 && gCars[gCab.bus].v < 0.05f));
    cabinUpdate(dt);
}

// дверь открытого автобуса, в которую игрок входит с тротуара: lx - метров вправо от оси автобуса, lz - вперёд
int busDoorAt_(float x, float z, float& lx, float& lz) {
    for (size_t i = 0; i < gCars.size(); i++) {
        const Car& c = gCars[i];
        if (!c.alive || !c.bus || c.dwell <= 0 || c.v > 0.05f) continue;
        V2 rel = {x - c.pos.x, z - c.pos.z};
        lz = dot(rel, c.f); lx = dot(rel, rightOf(c.f));
        if (lx < 0.5f || lx > 1.32f) continue;
        for (float dz : DOOR_Z) if (std::fabs(lz - dz) < DOOR_HALF) return (int)i;
    }
    return -1;
}

// отладка и автотесты: поставить автобус с открытыми дверями на остановку k
int debugBusAtStop_(int k, float dwell) {
    if (gBusType < 0 || gStops.empty()) return -1;
    const Stop& st = gStops[((k % (int)gStops.size()) + (int)gStops.size()) % (int)gStops.size()];
    const Edge& e = gDrive.edges[st.edge];
    Car c;
    c.bus = true; c.type = gBusType;
    c.edge = st.edge; c.dir = st.dir;
    c.lane = lanesPerDir(e) - 1;
    c.off = laneOff(e, c.lane);
    c.s = st.s;
    V2 t;
    evalEdge(e, st.dir, c.s, c.off, c.pos, t);
    c.f = t; c.bpos = c.pos; c.vk = 1.0f; c.v = 0;
    c.dwell = dwell; c.lastStop = (int)(&st - &gStops[0]); c.sinceStop = 0; c.stops = 1;
    c.seed = gRng.u();
    c.alive = true;
    for (size_t i = 0; i < gCars.size(); i++) {                // машины на этом месте убираем
        Car& o = gCars[i];
        if (o.alive && (int)i != gHeld && len(sub(o.pos, c.pos)) < 14.0f) o.alive = false;
    }
    for (size_t i = 0; i < gCars.size(); i++) if (!gCars[i].alive && (int)i != gHeld) { gCars[i] = c; return (int)i; }
    gCars.push_back(c);
    return (int)gCars.size() - 1;
}

void busCabin(float x, float z, float dt) { if (gReady) cabinFocus(x, z, dt); }
int busDoorAt(float x, float z, float& lx, float& lz) { return gReady ? busDoorAt_(x, z, lx, lz) : -1; }
bool busDoorZone(float lz) { for (float dz : DOOR_Z) if (std::fabs(lz - dz) < DOOR_HALF) return true; return false; }
bool busRush() { return rushHour_(); }
int debugBusAtStop(int k, float dwell) { return gReady ? debugBusAtStop_(k, dwell) : -1; }
// свободное место рядом с точкой салона (lx - вправо, к дверям; lz - вперёд): номер места и где сидеть, или -1
int busSeatNear(float lx, float lz, float& sx, float& sy, float& sz) {
    int best = -1; float bd = 1.05f;
    for (int k = 0; k < NSEATS; k++) {
        if (!cabSeatFree(k)) continue;
        float d = std::hypot(-BUS_SEATS[k][0] - lx, BUS_SEATS[k][1] - lz);
        if (d < bd) { bd = d; best = k; }
    }
    if (best >= 0) { sx = -BUS_SEATS[best][0]; sy = 0.42f + BUS_SEATS[best][2]; sz = BUS_SEATS[best][1] - 0.02f; }
    return best;
}
void busSit(int seat) { gCab.playerSeat = seat; }
std::string busCabinInfo() {
    int sit = 0, stand = 0, move = 0;
    for (const Pax& p : gCab.pax) { if (p.gone) continue; sit += p.st == 0; stand += p.st == 1; move += p.st >= 2 && p.st != 5; }
    return TextFormat("bus=%d show=%d rush=%d sit=%d stand=%d moving=%d exited=%d boarded=%d", gCab.bus, (int)gCab.show, (int)rushHour_(), sit, stand, move, gCab.exited, gCab.boarded);
}

void collect(std::vector<ppl::Inst>& out) {
    for (const Ped& p : gPeds) if (p.alive) out.push_back(p.in);
    if (!ppl::ready()) return;
    if (gInc.on && len(sub(gInc.pos, gFocus)) < 140.0f) {       // шаг 5.12: люди на месте происшествия - водители и экипажи
        auto stand = [&](V2 p, V2 lookAt, unsigned look, int clip, int prop = 0) {
            ppl::Inst in;
            in.prop = prop;
            in.pos = {p.x, 0, p.z};
            in.ang = std::atan2(lookAt.x - p.x, lookAt.z - p.z);
            in.sex = (look >> 3) & 1; in.look = look | 1u; in.old = false;
            in.clip = in.clip2 = clip; in.blend = 1;
            in.t = in.t2 = (look % 97) * 0.1f + (float)GetTime();
            in.inside = false;
            out.push_back(in);
        };
        auto beside = [&](const Car& c, float side, float along) {
            V2 r = rightOf(c.f);
            const CarType& T = gTypes[c.type];
            return add(c.pos, add(mul(r, side * (T.hw + 0.75f)), mul(c.f, along * T.hl)));
        };
        // член экипажа: через полторы секунды после приезда выходит из машины (from), идёт на место (to) и работает; перед отъездом идёт назад
        auto crew = [&](V2 from, V2 to, V2 lookAt, float since, float leave, unsigned look, int clip, int prop) {
            float T = std::max(0.2f, len(sub(to, from)) / 1.5f), a = (since - 1.5f) / T, b = (leave - 0.3f) / T;
            if (a < 0 || leave < 0) return;
            float k = std::min(a, std::max(0.0f, b));
            if (k >= 1.0f) { stand(to, lookAt, look, clip, prop); return; }
            stand(add(from, mul(sub(to, from), k)), b < a ? from : to, look, ppl::CLIP_WALK, prop);
        };
        const Incident& I = gInc;
        if (I.kind == 0 && I.phase >= 1) {
            for (int k = 0; k < 2; k++) {
                int ci = k == 0 ? I.a : I.b;
                if (ci < 0 || !gCars[ci].alive || !gCars[ci].wreck || I.t < I.dispatchAt - 0.5f) continue;
                const Car& c = gCars[ci];
                V2 p = beside(c, 1.0f, c.wreck >= 2 ? -2.3f : -0.4f + 0.5f * k);              // водитель вышел на обочину
                stand(p, c.wreck >= 2 ? c.pos : add(c.pos, mul(c.f, 3.0f)), hashB(c.seed + 11), (k == 0 && std::fmod(I.t, 9.0f) < 2.5f ? ppl::CLIP_WAVE : ppl::CLIP_IDLE));
            }
            // шаг 5.42: экипажи в форме (полиция в синем, врачи в белом, пожарные в жилетах), выходят из машин, идут к месту и обратно
            float endT = I.arrived[0] ? I.arrT[0] + 30.0f : 1e9f;
            if (I.fireAt >= 0) endT = std::max(endT, I.fireOut ? I.fireOutT + 8.0f : 1e9f);
            if (I.unit[1] >= 0 && !I.left[1]) endT = std::max(endT, I.arrived[1] ? I.arrT[1] + 28.0f : 1e9f);
            const Car* wa = I.a >= 0 && gCars[I.a].alive ? &gCars[I.a] : nullptr;
            V2 victim = wa ? add(beside(*wa, 1.0f, 0.15f), mul(rightOf(wa->f), 1.1f)) : I.pos;
            const bool ambHere = I.unit[1] >= 0 && I.arrived[1] && !I.left[1] && gCars[I.unit[1]].alive;
            if (I.patient && !I.taken && wa && wa->wreck && I.t > I.dispatchAt) {          // пострадавший пассажир: врач уводит его в машину
                if (ambHere) { const Car& u = gCars[I.unit[1]]; crew(add(u.pos, mul(u.f, -gTypes[u.type].hl - 0.7f)), victim, wa->pos, 1e3f, I.arrT[1] + 28.0f - I.t, hashB(wa->seed + 21), ppl::CLIP_IDLE, 0); }
                else stand(victim, wa->pos, hashB(wa->seed + 21), ppl::CLIP_IDLE);
            }
            for (int k = 0; k < 3; k++) {
                if (I.unit[k] < 0 || !I.arrived[k] || I.left[k] || !gCars[I.unit[k]].alive) continue;
                const Car& u = gCars[I.unit[k]];
                const CarType& TU = gTypes[u.type];
                const Car* w = I.b >= 0 && gCars[I.b].alive && k != 2 ? &gCars[I.b] : wa;
                const float since = I.t - I.arrT[k];
                const V2 door = beside(u, -1.0f, 0.25f), rear = add(u.pos, mul(u.f, -TU.hl - 0.7f));
                if (k == 2) {                           // пожарный со стволом у кабины и второй у насоса
                    const float leave = I.fireOut ? I.fireOutT + 8.0f - I.t : 1e9f;
                    crew(beside(u, 1.0f, 0.3f), beside(u, -1.0f, 0.9f), w ? w->pos : u.pos, since, leave, hashB(u.seed + 3) & ~8u, ppl::CLIP_IDLE, 3);
                    crew(beside(u, 1.0f, 0.3f), beside(u, 1.0f, -0.3f), u.pos, since - 0.8f, leave, hashB(u.seed + 4) & ~8u, ppl::CLIP_TAKE, 3);
                } else if (k == 0) {                    // один инспектор оформляет аварию, второй машет потоку - объезжайте
                    const float leave = I.phase >= 2 ? -1.0f : endT - I.t;
                    if (w) {
                        V2 p = add(beside(*w, 1.0f, -0.9f), mul(rightOf(w->f), 0.5f));
                        crew(door, p, w->pos, since, leave, hashB(u.seed + 5) & ~8u, std::fmod(I.t, 8.0f) < 3.0f ? ppl::CLIP_TAKE : ppl::CLIP_IDLE, 4);
                    }
                    V2 flag = add(u.pos, add(mul(u.f, -TU.hl - 2.4f), mul(rightOf(u.f), -0.4f)));
                    crew(beside(u, 1.0f, 0.25f), flag, add(flag, mul(u.f, -20.0f)), since - 0.6f, leave, hashB(u.seed + 6), ppl::CLIP_WAVE, 4);
                } else {                                // врач осматривает людей, фельдшер ждёт у задних дверей
                    const float leave = I.arrT[1] + 28.0f - I.t;
                    V2 p = I.patient && wa ? add(victim, mul(wa->f, -0.9f)) : w ? add(beside(*w, 1.0f, 0.2f), mul(rightOf(w->f), 0.9f)) : rear;
                    crew(rear, p, I.patient && wa ? victim : w ? w->pos : u.pos, since, leave, hashB(u.seed + 7), ppl::CLIP_TAKE, 6);
                    crew(door, add(rear, mul(rightOf(u.f), 0.9f)), p, since - 0.5f, leave - 1.0f, hashB(u.seed + 8), ppl::CLIP_IDLE, 6);
                }
            }
        } else if (I.kind == 2) {                       // шаг 5.42: пожар в доме - расчёты со стволами, полиция, врачи и жильцы на тротуаре
            const V2 n = I.wallN, al = {-n.z, n.x};
            const float nd = std::clamp(I.gap - 0.8f, 2.2f, 7.0f), rd = std::clamp(I.gap - 1.6f, 1.4f, 4.2f);
            const V2 crowd = add(I.pos, add(mul(n, rd), mul(al, -9.5f)));
            for (int k = 0; k < 4; k++) {
                if (I.unit[k] < 0 || !I.arrived[k] || I.left[k] || !gCars[I.unit[k]].alive) continue;
                const Car& u = gCars[I.unit[k]];
                const CarType& TU = gTypes[u.type];
                const float since = I.t - I.arrT[k];
                const V2 door = beside(u, 1.0f, 0.3f), rear = add(u.pos, mul(u.f, -TU.hl - 0.7f));
                if (k >= 2) {
                    const float leave = I.fireOut ? I.fireOutT + 12.0f + (k - 2) * 4.0f - I.t : 1e9f;
                    V2 np = add(I.pos, add(mul(n, nd), mul(al, k == 2 ? -2.2f : 2.6f)));
                    crew(door, np, I.pos, since, leave, hashB(u.seed + 3) & ~8u, ppl::CLIP_IDLE, 3);
                    crew(door, add(np, add(mul(n, 0.9f), mul(al, k == 2 ? -0.6f : 0.6f))), I.pos, since - 1.0f, leave, hashB(u.seed + 4) & ~8u, ppl::CLIP_IDLE, 3);
                    crew(door, beside(u, 1.0f, -0.4f), u.pos, since - 1.6f, leave - 0.5f, hashB(u.seed + 9) & ~8u, ppl::CLIP_TAKE, 3);
                } else if (k == 0) {
                    const float leave = I.fireOut ? I.fireOutT + 21.0f - I.t : 1e9f;
                    V2 flag = add(u.pos, add(mul(u.f, -TU.hl - 2.4f), mul(rightOf(u.f), -0.4f)));
                    crew(beside(u, -1.0f, 0.25f), flag, add(flag, mul(u.f, -20.0f)), since, leave, hashB(u.seed + 6), ppl::CLIP_WAVE, 4);
                    crew(door, add(crowd, add(mul(n, 1.4f), mul(al, 1.5f))), crowd, since - 0.6f, leave, hashB(u.seed + 5) & ~8u, ppl::CLIP_IDLE, 4);
                } else {
                    const float leave = I.fireOut ? I.fireOutT + 7.0f - I.t : 1e9f;
                    crew(rear, add(crowd, mul(n, 0.9f)), crowd, since, leave, hashB(u.seed + 7), ppl::CLIP_TAKE, 6);
                    crew(door, add(rear, mul(rightOf(u.f), 0.9f)), crowd, since - 0.5f, leave - 1.0f, hashB(u.seed + 8), ppl::CLIP_IDLE, 6);
                }
            }
            if (I.t > 9.0f)                              // жильцы вышли из подъезда и смотрят на окно
                for (int i = 0; i < 6; i++) {
                    if (i == 0 && I.taken) continue;
                    unsigned h = hashB(4711u + i * 17 + (unsigned)(I.pos.x * 7.0f));
                    V2 p = add(crowd, add(mul(n, ((h >> 4) & 15) / 15.0f * 1.3f - 0.4f), mul(al, -i * 1.15f)));
                    if (i == 0) p = crowd;
                    stand(p, I.pos, h, i == 2 && std::fmod(I.t, 9.0f) < 2.5f ? ppl::CLIP_WAVE : ppl::CLIP_IDLE);
                }
        } else if (I.kind == 1 && I.phase == 2 && I.a >= 0 && I.b >= 0 && gCars[I.a].alive && gCars[I.b].alive && I.phaseT > 3.0f && I.phaseT < 16.0f) {
            const Car& v = gCars[I.a];
            stand(beside(v, -1.0f, 0.1f), v.pos, hashB(gCars[I.b].seed + 9) & ~8u, ppl::CLIP_IDLE);     // инспектор у двери водителя
        }
    }
    for (size_t i = 0; i < gCars.size(); i++) {         // водитель и пассажиры автобусов
        const Car& c = gCars[i];
        if (!c.alive || !c.bus || len(sub(c.pos, gFocus)) > 90.0f) continue;
        const bool cab = (int)i == gCab.bus;
        if (cab) cabinCollect(c, out);                            // шаг 5.26: живой салон
        if (gBusExt.wheel >= 0 && (int)i != gHeld) continue;      // снаружи стёкла непрозрачные: людей видно только из салона
        V2 lf = mul(rightOf(c.f), -1);                  // левый борт
        float ang = std::atan2(c.f.x, c.f.z);
        auto put = [&](float lx, float lz, float y, unsigned look, bool old) {
            ppl::Inst in;
            in.pos = {c.pos.x + lf.x * lx + c.f.x * lz, y, c.pos.z + lf.z * lx + c.f.z * lz};
            in.ang = ang;
            in.sex = (look >> 3) & 1; in.look = look | 1u; in.old = old;
            in.clip = in.clip2 = ppl::CLIP_SIT; in.blend = 1;
            in.t = in.t2 = (look % 97) * 0.1f + (float)GetTime();
            in.inside = false;
            out.push_back(in);
        };
        put(0.77f, 4.15f, 0.42f + 0.10f, hashB(c.seed + 5), false);     // водитель
        if (cab) continue;
        int n = (int)(sizeof(BUS_SEATS) / sizeof(BUS_SEATS[0]));
        for (int k = 0; k < n; k++) {
            unsigned h = hashB(c.seed * 31u + (unsigned)k * 977u + (unsigned)c.stops / 3u * 7919u);
            if (h % 100 >= 42) continue;                // занята примерно половина мест; состав меняется раз в несколько остановок
            put(BUS_SEATS[k][0], BUS_SEATS[k][1] - 0.02f, 0.42f + BUS_SEATS[k][2], h, (h >> 9) % 4 == 0);
        }
    }
}

void wheelMarks(Vector3 focus, float dt, std::vector<Mark>& out) {
    for (const Car& c : gCars) {
        if (!c.alive || c.v < 0.4f) continue;
        if (std::fabs(c.pos.x - focus.x) > 26 || std::fabs(c.pos.z - focus.z) > 26) continue;
        const CarType& T = gTypes[c.type];
        float yaw = std::atan2(c.f.x, c.f.z);
        float len = std::max(0.35f, c.v * dt * 1.3f);
        for (int sgn = -1; sgn <= 1; sgn += 2)
            out.push_back({c.pos.x + c.f.z * T.wx * sgn - c.f.x * 0.6f, c.pos.z - c.f.x * T.wx * sgn - c.f.z * 0.6f, yaw, len});
    }
}

// имя модели уровня детализации: v_lada@white -> v_lada_l1@white
static std::string lodName(const std::string& n, const char* suffix) {
    size_t at = n.find('@');
    return at == std::string::npos ? n + suffix : n.substr(0, at) + suffix + n.substr(at);
}
static void resolveType(CarType& t) {
    t.model = mdl::item(t.name.c_str());
    // шаг 5.64: у каждой модели машины своя степень запылённости (по имени: одни ухоженные, другие давно не мытые)
    unsigned dh = 2166136261u; for (char ch : t.name) dh = (dh ^ (unsigned char)ch) * 16777619u;
    const float dirtK = 0.42f + 0.58f * ((dh >> 8) & 255) / 255.0f;
    mdl::setDirt(t.model, dirtK);
    if (t.wheelN.empty()) return;
    t.wheel = mdl::item(t.wheelN.c_str());
    t.wheelR = t.wheelRN.empty() ? t.wheel : mdl::item(t.wheelRN.c_str());
    t.model1 = mdl::item(lodName(t.name, "_l1").c_str());
    t.model2 = mdl::item(lodName(t.name, "_l2").c_str());
    if (t.model1 >= 0) mdl::setShadowProxy(t.model, t.model1);       // в карту теней - упрощённая сетка
    if (t.model2 >= 0) mdl::setShadowProxy(t.model2, -2);            // дальние - без тени
    mdl::setShadowProxy(t.wheel, -2); mdl::setShadowProxy(t.wheelR, -2);
    mdl::setDirt(t.model1, dirtK); mdl::setDirt(t.model2, dirtK);
    mdl::setDirt(t.wheel, -0.8f); mdl::setDirt(t.wheelR, -0.8f);
}

// d - расстояние до камеры. Рядом - полная модель с крутящимися колёсами, дальше - упрощённые (колёса вшиты в кузов).
// шаг 5.65: степень грязи - у каждой машины своя (а не одна на модель): 0 чистая, 1 обычная, 2 давно не мытая
static int gDirtB = 1;
static int dirtBucket(unsigned h) {
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; h ^= h >> 15;
    const unsigned r = h % 100u;
    return r < 28u ? 0 : r < 74u ? 1 : 2;
}
static void submitCar(const CarType& T, float x, float z, float yaw, float spin, float d) {
    Matrix body = MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(x, 0, z));
    if (T.wheel < 0) {                  // старый вид: одна модель и общее колесо
        mdl::dynAddOut(T.model, body, gDirtB);
        if (d > 260.0f || gWheel < 0) return;
        float s = T.wr / 0.30f;
        Matrix sc = MatrixScale(T.wsx, s, s);
        Matrix l = MatrixMultiply(sc, MatrixRotateX(spin));
        Matrix r = MatrixMultiply(MatrixMultiply(sc, MatrixRotateX(-spin)), MatrixRotateY(PI));
        const float zs[2] = {T.zf, T.zr};
        for (int k = 0; k < 2; k++) {
            mdl::dynAddOut(gWheel, MatrixMultiply(MatrixMultiply(l, MatrixTranslate(T.wx, T.wr, zs[k])), body), gDirtB);
            mdl::dynAddOut(gWheel, MatrixMultiply(MatrixMultiply(r, MatrixTranslate(-T.wx, T.wr, zs[k])), body), gDirtB);
        }
        return;
    }
    static const float envK = std::getenv("SHOPSIM_CARLOD") ? (float)std::atof(std::getenv("SHOPSIM_CARLOD")) : 1.0f;      // отладка уровней детализации
    float nearD = (T.hl > 3.0f ? 95.0f : 75.0f) * gLodK * envK, midD = (T.hl > 3.0f ? 290.0f : 240.0f) * gLodK * envK;      // шаг 5.18: было 20-30 м и 80-120 м
    if (d > midD && T.model2 >= 0) { mdl::dynAddOut(T.model2, body, gDirtB); return; }
    if (d > nearD && T.model1 >= 0) { mdl::dynAddOut(T.model1, body, gDirtB); return; }
    mdl::dynAddOut(T.model, body, gDirtB);
    Matrix l = MatrixRotateX(spin);
    Matrix r = MatrixMultiply(MatrixRotateX(-spin), MatrixRotateY(PI));
    const float zs[2] = {T.zf, T.zr};
    const int wm[2] = {T.wheel, T.wheelR};
    for (int k = 0; k < 2; k++) {
        mdl::dynAddOut(wm[k], MatrixMultiply(MatrixMultiply(l, MatrixTranslate(T.wx, T.wr, zs[k])), body), gDirtB);
        mdl::dynAddOut(wm[k], MatrixMultiply(MatrixMultiply(r, MatrixTranslate(-T.wx, T.wr, zs[k])), body), gDirtB);
    }
}


// шаг 5.12: маячки, огонь, дым, вода из ствола
static int gFxBeacon[2] = {-2, -2}, gFxFlame = -1, gFxPuff = -1, gFxSoot = -1, gFxDrop = -1;
static int gFxBlade = -1, gFxBeaconO = -1, gFxSnow = -1;
static float fxHash(unsigned a) { return (hashB(a) & 0xffff) / 65535.0f; }
static void fxPut(int id, float x, float y, float z, float sx, float sy, float sz, float yaw = 0) {
    if (id < 0) return;
    mdl::dynAddOut(id, MatrixMultiply(MatrixMultiply(MatrixScale(sx, sy, sz), MatrixRotateY(yaw)), MatrixTranslate(x, y, z)));
}
// столб дыма: n клубов поднимаются на высоту top, растут, светлеют и в конце тают. dark: 0 - светлый пар, 1 - чёрный дым от огня
static int gFxPuff2 = -1;
static void fxSmoke(float x, float y, float z, int n, float top, float size, float tm, unsigned seed, int dark) {
    for (int k = 0; k < n; k++) {
        float ph = std::fmod(tm * (1.9f / top) + (float)k / n + fxHash(seed + k) * 0.6f / n, 1.0f);
        float grow = std::min(1.0f, ph * 6.0f) * (ph > 0.75f ? (1.0f - ph) * 4.0f : 1.0f);
        float sc = size * (0.7f + 2.6f * ph) * grow;
        float wob = std::sin(tm * 0.9f + k * 2.1f) * 0.22f * size * (0.3f + ph * 2.5f);
        float px = x + ph * ph * top * 0.45f + wob, pz = z + ph * ph * top * 0.22f + std::cos(tm * 0.7f + k * 1.3f) * 0.2f * size * (0.3f + ph * 2.5f);
        int id = !dark ? gFxPuff : ph < 0.38f ? gFxSoot : ph < 0.7f ? gFxPuff2 : gFxPuff;
        fxPut(id, px, y + ph * top, pz, sc, sc * 0.92f, sc, k * 1.7f + tm * 0.25f);
    }
}
static void submitFx(Vector3 cam) {
    if (gFxBeacon[0] == -2) {
        gFxBeacon[0] = mdl::item("beacon_r"); gFxBeacon[1] = mdl::item("beacon_b");
        gFxFlame = mdl::item("fx_flame"); gFxPuff = mdl::item("fx_puff"); gFxSoot = mdl::item("fx_soot"); gFxDrop = mdl::item("fx_drop"); gFxPuff2 = mdl::item("fx_puff2");
        const int all[7] = {gFxBeacon[0], gFxBeacon[1], gFxFlame, gFxPuff, gFxSoot, gFxDrop, gFxPuff2};
        for (int id : all) if (id >= 0) mdl::setShadowProxy(id, -2);
        gFxBlade = mdl::item("plow_blade"); gFxBeaconO = mdl::item("beacon_o"); gFxSnow = mdl::item("fx_snow");
        if (gFxBeaconO >= 0) mdl::setShadowProxy(gFxBeaconO, -2);
        if (gFxSnow >= 0) mdl::setShadowProxy(gFxSnow, -2);
    }
    float tm = (float)GetTime();
    for (size_t ci = 0; ci < gCars.size(); ci++) {
        const Car& c = gCars[ci];
        if (!c.alive) continue;
        float d = std::hypot(c.pos.x - cam.x, c.pos.z - cam.z);
        if (d > 320.0f) continue;
        const CarType& T = gTypes[c.type];
        V2 rt = rightOf(c.f);
        float yaw = std::atan2(c.f.x, c.f.z);
        if (c.svc >= 0 && ((c.duty >= 1 && c.duty <= 4) || (c.duty == 5 && c.patient))) {        // проблесковые маячки: красный и синий по очереди, двойной вспышкой
            float ph = std::fmod(tm * 1.7f + (c.seed % 16) * 0.11f, 1.0f);
            int side = ph < 0.5f ? 0 : 1;
            float sub = std::fmod(ph * 2.0f, 1.0f);
            bool lit = sub < 0.3f || (sub > 0.45f && sub < 0.75f);
            float bz = c.svc == 0 ? -0.06f * T.hl : c.svc == 1 ? 0.33f * T.hl : 0.52f * T.hl;
            float bw = c.svc == 0 ? 0.36f : 0.42f;
            if (lit) {
                float lx = (side ? 1.0f : -1.0f) * T.hw * (c.svc == 0 ? 0.36f : 0.5f);
                float px = c.pos.x + rt.x * lx + c.f.x * bz, pz = c.pos.z + rt.z * lx + c.f.z * bz;
                fxPut(gFxBeacon[side], px, T.h + 0.03f, pz, bw, 0.13f, 0.17f, yaw);
            }
        }
        if (c.plow) {               // шаг 5.13: отвал, оранжевый маячок и снег, летящий из-под отвала вправо
            if (gFxBlade >= 0) mdl::dynAddOut(gFxBlade, MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(c.pos.x + c.f.x * (T.hl - 0.05f), 0, c.pos.z + c.f.z * (T.hl - 0.05f))));
            float ph = std::fmod(tm * 1.5f + (c.seed % 16) * 0.13f, 1.0f);
            if (ph < 0.5f) {
                float bz = 0.42f * T.hl;
                fxPut(gFxBeaconO, c.pos.x + c.f.x * bz, T.h + 0.05f, c.pos.z + c.f.z * bz, 0.20f, 0.14f, 0.20f, yaw + ph * 12.0f);
            }
            if (c.v > 1.0f && d < 160.0f) {
                float bx = c.pos.x + c.f.x * (T.hl + 0.2f) + rt.x * 1.75f, bz2 = c.pos.z + c.f.z * (T.hl + 0.2f) + rt.z * 1.75f;
                for (int k = 0; k < 7; k++) {
                    float p = std::fmod(tm * 1.6f + k / 7.0f + fxHash(c.seed + k) * 0.1f, 1.0f);
                    float out = p * (1.3f + 0.6f * fxHash(c.seed + k * 7)), up = 0.25f + 1.1f * p * (1.0f - p) * 2.0f;
                    float sc = 0.22f + 0.50f * p * (1.0f - p * 0.5f);
                    fxPut(gFxSnow, bx + rt.x * out - c.f.x * p * 1.2f, up, bz2 + rt.z * out - c.f.z * p * 1.2f, sc, sc * 0.7f, sc, k * 1.3f + tm);
                }
            }
        }
        if (!c.wreck || d > 260.0f) continue;
        float fx = c.pos.x + c.f.x * T.hl * 0.6f, fz = c.pos.z + c.f.z * T.hl * 0.6f, fy = std::min(T.h * 0.6f, 0.95f);
        if (c.wreck == 1) fxSmoke(fx, fy, fz, 6, 3.0f, 0.3f, tm, c.seed, 0);                   // пар из-под капота
        else if (c.wreck == 2) {
            for (int k = 0; k < 9; k++) {
                float a = fxHash(c.seed + k * 13) * 6.28f, r = fxHash(c.seed + k * 29) * T.hw * 0.75f;
                float fl = 0.75f + 0.25f * std::sin(tm * (9.0f + k * 1.7f) + k) + 0.15f * std::sin(tm * 23.0f + k * 3.0f);
                float back = (k % 3) * T.hl * 0.3f;
                fxPut(gFxFlame, fx + std::cos(a) * r - c.f.x * back, fy - 0.25f, fz + std::sin(a) * r - c.f.z * back,
                      1.2f + 0.4f * fl, (1.7f + 1.2f * fxHash(c.seed + k)) * fl, 1.2f + 0.4f * fl, tm * 0.6f + k * 1.1f);
            }
            fxSmoke(fx, fy + 0.8f, fz, 26, 17.0f, 1.0f, tm, c.seed, 1);
        } else {
            fxPut(gFxSoot, fx - c.f.x * T.hl * 0.25f, fy * 0.9f, fz - c.f.z * T.hl * 0.25f, T.hw * 2.15f, T.h * 0.75f, T.hl * 1.0f, yaw);    // выгоревший передок
            fxSmoke(fx, fy, fz, 8, 6.0f, 0.4f, tm, c.seed, 0);
        }
    }
    auto stream = [&](Vector3 p0, Vector3 p1, unsigned sd0) {          // струя воды дугой из ствола
        float L = std::hypot(p1.x - p0.x, p1.z - p0.z);
        V2 sd = nrm({-(p1.z - p0.z), p1.x - p0.x});
        const int N = 34;
        for (int k = 0; k < N; k++) {
            float uu = std::fmod((float)k / N + tm * 1.3f, 1.0f);
            float sp = uu * 0.35f * (fxHash(k * 7 + sd0) - 0.5f);
            float sz = 0.12f + 0.16f * uu;
            fxPut(gFxDrop, p0.x + (p1.x - p0.x) * uu + sd.x * sp, p0.y + (p1.y - p0.y) * uu + 4.0f * uu * (1.0f - uu) * (0.8f + L * 0.06f) + sp * 0.5f,
                  p0.z + (p1.z - p0.z) * uu + sd.z * sp, sz, sz, sz * 1.8f, std::atan2(p1.x - p0.x, p1.z - p0.z));
        }
    };
    for (const Burnt& b : gBurnt)
        fxPut(gFxSoot, b.pos.x + b.n.x * 0.02f, b.y + 0.7f, b.pos.z + b.n.z * 0.02f, 2.6f, 2.4f, 0.12f, std::atan2(b.n.x, b.n.z));
    if (gInc.on && gInc.kind == 2) {                        // шаг 5.42: горит квартира
        const Incident& I = gInc;
        V2 n = I.wallN, al = {-n.z, n.x};
        float h = I.heat, wy = std::atan2(n.x, n.z);
        fxPut(gFxSoot, I.pos.x + n.x * 0.02f, I.fireY + 0.7f, I.pos.z + n.z * 0.02f, 0.8f + 1.8f * std::min(1.0f, I.t / 40.0f), 0.7f + 1.7f * std::min(1.0f, I.t / 40.0f), 0.12f, wy);
        if (h > 0.03f) {
            for (int k = 0; k < 12; k++) {
                float u = (fxHash(k * 13 + 5) - 0.5f) * 2.4f, v = fxHash(k * 29 + 3);
                float fl = 0.75f + 0.25f * std::sin(tm * (9.0f + k * 1.7f) + k) + 0.15f * std::sin(tm * 23.0f + k * 3.0f);
                fxPut(gFxFlame, I.pos.x + n.x * (0.25f + 0.3f * v) + al.x * u, I.fireY - 0.7f + v * 0.6f, I.pos.z + n.z * (0.25f + 0.3f * v) + al.z * u,
                      (0.9f + 0.4f * fl) * h, (1.5f + 1.3f * fxHash(k + 41)) * fl * h, (0.9f + 0.4f * fl) * h, tm * 0.6f + k * 1.1f);
            }
            fxSmoke(I.pos.x + n.x * 0.7f, I.fireY + 0.9f, I.pos.z + n.z * 0.7f, 10 + (int)(20 * h), 24.0f, 0.5f + 0.8f * h, tm, 4711, 1);
        } else fxSmoke(I.pos.x + n.x * 0.6f, I.fireY + 0.6f, I.pos.z + n.z * 0.6f, 8, 8.0f, 0.5f, tm, 4711, 0);
        if (I.water)
            for (int k = 2; k < 4; k++) {
                if (I.unit[k] < 0 || !I.arrived[k] || I.left[k] || !gCars[I.unit[k]].alive || I.t < I.arrT[k] + 6.0f) continue;
                V2 np = add(I.pos, add(mul(n, std::clamp(I.gap - 0.8f, 2.2f, 7.0f)), mul(al, k == 2 ? -2.2f : 2.6f)));         // ствольщик на тротуаре
                stream({np.x, 1.25f, np.z}, {I.pos.x + n.x * 0.3f + al.x * (k == 2 ? -0.5f : 0.5f), I.fireY, I.pos.z + n.z * 0.3f + al.z * (k == 2 ? -0.5f : 0.5f)}, k * 31);
            }
        if (I.water) fxSmoke(I.pos.x + n.x * 0.9f, I.fireY - 0.3f, I.pos.z + n.z * 0.9f, 8, 6.0f, 0.6f, tm + 3.0f, 1234, 0);
    }
    if (gInc.on && gInc.kind == 0 && gInc.water && gInc.unit[2] >= 0 && gInc.a >= 0 && gCars[gInc.unit[2]].alive && gCars[gInc.a].alive) {
        const Car& u = gCars[gInc.unit[2]];
        const Car& a = gCars[gInc.a];
        const CarType& TU = gTypes[u.type];
        const CarType& TA = gTypes[a.type];
        Vector3 p0 = {u.pos.x + u.f.x * TU.hl * 0.75f, TU.h * 0.8f, u.pos.z + u.f.z * TU.hl * 0.75f};
        Vector3 p1 = {a.pos.x + a.f.x * TA.hl * 0.5f, 0.8f, a.pos.z + a.f.z * TA.hl * 0.5f};
        float L = std::hypot(p1.x - p0.x, p1.z - p0.z);
        V2 sd = nrm({-(p1.z - p0.z), p1.x - p0.x});
        const int N = 30;
        for (int k = 0; k < N; k++) {
            float uu = std::fmod((float)k / N + tm * 1.3f, 1.0f);
            float sp = uu * 0.35f * (fxHash(k * 7 + 1) - 0.5f);
            float sz = 0.12f + 0.16f * uu;
            fxPut(gFxDrop, p0.x + (p1.x - p0.x) * uu + sd.x * sp, p0.y + (p1.y - p0.y) * uu + 4.0f * uu * (1.0f - uu) * (1.2f + L * 0.08f) + sp * 0.5f,
                  p0.z + (p1.z - p0.z) * uu + sd.z * sp, sz, sz, sz * 1.8f, std::atan2(p1.x - p0.x, p1.z - p0.z));
        }
        fxSmoke(p1.x, 0.9f, p1.z, 10, 7.0f, 0.6f, tm + 3.0f, a.seed + 77, 0);                    // пар от воды
    }
}

void setOwnCar(bool on, float x, float z, float fx, float fz, float v, float hl, float hw) {
    gOwn.on = on; gOwn.pos = {x, z}; gOwn.f = {fx, fz}; gOwn.v = v; gOwn.hl = hl; gOwn.hw = hw;
}
float pedAhead(float x, float z, float fx, float fz, float hw, float maxD) {
    float best = 1e9f;
    for (const Ped& p : gPeds) {
        if (!p.alive) continue;
        float rx = p.pos.x - x, rz = p.pos.z - z;
        float ah = rx * fx + rz * fz, lt = rx * fz - rz * fx;
        if (ah > 0 && ah < maxD && std::fabs(lt) < hw && ah < best) best = ah;
    }
    return best;
}

float sirenNear(Vector3 p, float* side, float yaw) {
    float best = 1e9f;
    for (const Car& c : gCars) {
        if (!c.alive || c.svc < 0 || c.duty < 1 || c.duty > 4 || c.v < 1.5f) continue;
        float dx = c.pos.x - p.x, dz = c.pos.z - p.z, d = std::hypot(dx, dz);
        if (d < best) { best = d; if (side) *side = d > 0.5f ? (dx * std::cos(yaw) + dz * std::sin(yaw)) / d : 0.0f; }
    }
    return best;
}

static bool saleKind(const std::string& n) {
    static const char* OK[] = {"v_lada", "v_hatch80", "v_sedan90", "v_hatch90", "v_wagon90", "v_jeep", "v_minivan", "v_sedan", "v_hatch", "v_suv", "v_wagon", "v_compact", "v_pickup", "v_van"};
    std::string b = n.substr(0, n.find('@'));
    for (const char* o : OK) if (b == o) return true;
    return false;
}
static void fillSale(int ty, SaleCar& o) {
    const CarType& T = gTypes[ty];
    o.type = ty; o.model = T.name; o.hl = T.hl; o.hw = T.hw; o.h = T.h; o.speed = T.speed;
}
int saleCars(std::vector<SaleCar>& out) {
    out.clear();
    for (size_t i = 0; i < gParked.size(); i++) {
        const Parked& p = gParked[i];
        if (p.station >= 0 || p.type < 0 || p.type >= (int)gTypes.size() || p.x > 1e6f || !saleKind(gTypes[p.type].name)) continue;
        SaleCar o; fillSale(p.type, o); o.parked = (int)i; o.x = p.x; o.z = p.z; o.yaw = p.yaw;
        out.push_back(o);
    }
    return (int)out.size();
}
bool saleTake(int parked) {
    if (parked < 0 || parked >= (int)gParked.size()) return false;
    gParked[parked].x = 1e7f;
    return true;
}
int typeByName(const std::string& model) {
    for (size_t i = 0; i < gTypes.size(); i++) if (gTypes[i].name == model) return (int)i;
    return -1;
}
bool typeInfo(int type, SaleCar& out) {
    if (type < 0 || type >= (int)gTypes.size()) return false;
    fillSale(type, out);
    return true;
}
int typeModel(int type) {
    if (type < 0 || type >= (int)gTypes.size()) return -1;
    if (gTypes[type].model == -2) resolveType(gTypes[type]);
    return gTypes[type].model1 >= 0 ? gTypes[type].model1 : gTypes[type].model;      // у упрощённой сетки колёса вшиты - картинка с колёсами
}
// шаг 5.66: сколько машин на стоянках в каждой группе грязи (для проверки weartest)
void dirtStats(int out[3]) {
    out[0] = out[1] = out[2] = 0;
    for (size_t i = 0; i < gParked.size(); i++) out[dirtBucket((unsigned)i * 40503u + 911u)]++;
}
void ownSubmit(int type, float x, float z, float yaw, float spin, bool lights) {
    if (type < 0 || type >= (int)gTypes.size()) return;
    CarType& T = gTypes[type];
    if (T.model == -2) resolveType(T);
    if (T.model < 0) return;
    submitCar(T, x, z, yaw, spin, 0.0f);
    if (lights && gLights >= 0)
        mdl::dynAddOut(gLights, MatrixMultiply(MatrixMultiply(MatrixScale(T.hw * 0.9f, 1, T.hl * 0.985f), MatrixTranslate(0, std::min(T.h * 0.43f, 0.95f), 0)),
                                               MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(x, 0, z))));
}

void submit(Vector3 cam) {
    if (!gReady || gTypes.empty()) return;
    if (gWheel == -2) {
        gWheel = -1;
        gLights = mdl::item("car_lights");
        for (CarType& t : gTypes) {
            if (t.name == "bus") continue;
            resolveType(t);
            if (t.wheel < 0 && gWheel == -1) { gWheel = mdl::item("car_wheel"); mdl::setDirt(gWheel, -0.8f); }
        }
        if (gBusType >= 0) {
            gBusModel = mdl::item("bus"); gBusOpen = -1;
            gTypes[gBusType].model = gBusModel;
            gBusExt = gTypes[gBusType];
            if (!gBusExtName.empty()) { gBusExt.name = gBusExtName; resolveType(gBusExt); }
            else { gBusExt.wheelN.clear(); gBusExt.wheel = -1; if (gWheel == -1) gWheel = mdl::item("car_wheel"); }
        }
    }
    for (size_t ci = 0; ci < gCars.size(); ci++) {
        const Car& c = gCars[ci];
        if (!c.alive) continue;
        const CarType& T = gTypes[c.type];
        if (T.model < 0) continue;
        float d = std::hypot(c.pos.x - cam.x, c.pos.z - cam.z);
        float yaw = std::atan2(c.f.x, c.f.z);
        if (c.bus) {
            if ((int)ci == gHeld || gBusExt.model < 0 || gBusExt.wheel < 0) {      // шаг 5.56: модель с салоном - только когда игрок внутри; на остановке автобус остаётся обычным
                int m = gBusModel;          // шаг 5.43: на остановке модель больше не подменяется на «автобус с открытыми дверями»
                mdl::dynAddOut(m, MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(c.pos.x, 0, c.pos.z)));
            } else submitCar(gBusExt, c.pos.x, c.pos.z, yaw, c.spin, d);
        } else { gDirtB = dirtBucket((unsigned)ci * 2654435761u + 77u); submitCar(T, c.pos.x, c.pos.z, yaw, c.spin, d); gDirtB = 1; }
        if (gLights >= 0 && gDark)      // в темноте едут с фарами
            mdl::dynAddOut(gLights, MatrixMultiply(MatrixMultiply(MatrixScale(T.hw * 0.9f, 1, T.hl * 0.985f), MatrixTranslate(0, std::min(T.h * 0.43f, 0.95f), 0)),
                                                   MatrixMultiply(MatrixRotateY(yaw), MatrixTranslate(c.pos.x, 0, c.pos.z))));
    }
    float far2 = gParkDist * gParkDist;
    for (const Parked& p : gParked) {
        float dx = p.x - cam.x, dz = p.z - cam.z, d2 = dx * dx + dz * dz;
        if (d2 > far2) continue;
        const CarType& T = gTypes[p.type];
        if (T.model < 0) continue;
        if (p.station >= 0 && p.station < (int)gStationOut.size() && p.slot < gStationOut[p.station]) continue;     // экипаж на выезде
        gDirtB = dirtBucket((unsigned)(&p - gParked.data()) * 40503u + 911u);
        submitCar(T, p.x, p.z, p.yaw, 0, std::sqrt(d2));
        gDirtB = 1;
    }
    submitFx(cam);
}

static bool pushBox(float& x, float& z, float r, float cx, float cz, V2 f, float hl, float hw) {
    V2 rel = {x - cx, z - cz};
    V2 rt = rightOf(f);
    float lz = dot(rel, f), lx = dot(rel, rt);
    float px = hw + r - std::fabs(lx), pz = hl + r - std::fabs(lz);
    if (px <= 0 || pz <= 0) return false;
    if (px < pz) { float k = lx >= 0 ? px : -px; x += rt.x * k; z += rt.z * k; }
    else { float k = lz >= 0 ? pz : -pz; x += f.x * k; z += f.z * k; }
    return true;
}


// ---- шаг 5.12: экстренные службы
Alert alert() {
    Alert a;
    if (!gInc.on) return a;
    if (gInc.kind == 0 && gInc.phase < 1) return a;
    if (gInc.kind == 1 && gInc.phase < 2) {
        if (gInc.a < 0 || !gCars[gInc.a].alive) return a;
        a.x = gCars[gInc.a].pos.x; a.z = gCars[gInc.a].pos.z;
    } else { a.x = gInc.pos.x; a.z = gInc.pos.z; }
    a.on = true; a.kind = gInc.kind == 1 ? 2 : (gInc.fire && !gInc.fireOut ? 1 : 0);
    if (gInc.kind == 2) a.kind = 1;
    return a;
}
std::string takeNews() { std::string s; s.swap(gNews); return s; }
void emsForce(int kind) { gForce = kind; }
void emsLog(bool on) { gEmsLog = on; }
bool emsBusy() { return gInc.on; }
int emsOut() { int n = 0; for (const Car& c : gCars) if (c.alive && c.svc >= 0 && c.duty) n++; return n; }
std::string emsInfo() {
    int st[3] = {0, 0, 0}, veh = 0, out = 0;
    if (gCity) for (const City::Station& s : gCity->stations) if (s.service >= 0 && s.service < 3) st[s.service]++;
    for (const Parked& p : gParked) if (p.station >= 0) veh++;
    for (int k : gStationOut) out += k;
    return TextFormat("stations=%d/%d/%d vehicles=%d out=%d crashes=%d fires=%d firesOut=%d arrived=%d cleared=%d chases=%d fines=%d lost=%d active=%d house=%d patients=%d",
                      st[0], st[1], st[2], veh, out, gEmsCrashes, gEmsFires, gEmsFiresOut, gEmsArrived, gEmsCleared, gEmsChases, gEmsFines, gEmsLost, (int)gInc.on, gEmsHouse, gEmsPatients);
}

bool pushOut(float& x, float& z, float r) {
    if (!gReady) return false;
    bool hit = false;
    for (const Car& c : gCars) {
        if (!c.alive || std::fabs(c.pos.x - x) > 5 || std::fabs(c.pos.z - z) > 5) continue;
        const CarType& T = gTypes[c.type];
        hit |= pushBox(x, z, r, c.pos.x, c.pos.z, c.f, T.hl, T.hw);
    }
    int cx = (int)std::floor(x / 16.0f), cz = (int)std::floor(z / 16.0f);
    for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) {
        auto it = gParkGrid.find((cx + dx + 4096) * 8192 + (cz + dz + 4096));
        if (it == gParkGrid.end()) continue;
        for (int i : it->second) {
            const Parked& p = gParked[i];
            const CarType& T = gTypes[p.type];
            if (p.station >= 0 && p.station < (int)gStationOut.size() && p.slot < gStationOut[p.station]) continue;
            hit |= pushBox(x, z, r, p.x, p.z, V2{std::sin(p.yaw), std::cos(p.yaw)}, T.hl, T.hw);
        }
    }
    return hit;
}

std::string info() {
    int nc = 0, stopped = 0, turning = 0;
    float vs = 0, minGap = 1e9f;
    for (size_t i = 0; i < gCars.size(); i++) {
        const Car& c = gCars[i];
        if (!c.alive) continue;
        nc++; vs += c.v; stopped += c.v < 0.2f; turning += c.turning;
        for (size_t j = i + 1; j < gCars.size(); j++) if (gCars[j].alive) minGap = std::min(minGap, len(sub(gCars[j].pos, c.pos)));
    }
    int locks = 0;
    for (const Node& n : gDrive.nodes) locks += (int)n.occ.size();
    if (getenv("SHOPSIM_TRAFFIC_DEBUG"))
        for (size_t i = 0; i < gCars.size(); i++) {
            const Car& c = gCars[i];
            if (!c.alive) continue;
            const Edge& e = gDrive.edges[c.edge];
            fprintf(stderr, "car %2d blk %2d f %5.2f %5.2f %-12s pos %7.1f %7.1f v %4.1f why %d edge %d dir %d s %.1f/%.1f cls %d lanes %d ow %d next %d turning %d lock %d wait %.1f stuck %.1f ghost %.1f nodeEnd %d(deg %d r %.1f)\n", (int)i, c.blocker, c.f.x, c.f.z, gTypes[c.type].name.c_str() + 4, c.pos.x, c.pos.z, c.v, c.why,
                    c.edge, c.dir, c.s, e.len, e.cls, e.lanes, e.oneway, c.nEdge, (int)c.turning, c.lock, c.waitLock, c.stuck, c.ghost, endNode(e, c.dir), (int)gDrive.nodes[endNode(e, c.dir)].e.size(), gDrive.nodes[endNode(e, c.dir)].r);
        }
    if (getenv("SHOPSIM_TRAFFIC_DEBUG"))
        for (const Car& c : gCars) {
            if (!c.alive || c.why != 4 || c.v > 0.2f) continue;
            fprintf(stderr, "  last point blocker %.1f %.1f; focus %.1f %.1f blockers %d\n", gDbgX, gDbgZ, gFocus.x, gFocus.z, (int)gBlock.size());
            for (const Ped& q : gPeds) {
                if (!q.alive || len(sub(q.pos, c.pos)) > 14) continue;
                const Edge& e = gWalk.edges[q.edge];
                fprintf(stderr, "  ped near %.1f %.1f: pos %.1f %.1f wait %.2f edge %d dir %d s %.1f/%.1f cls %d link %d off %.2f dodge %.2f speed %.2f f %.2f %.2f\n", c.pos.x, c.pos.z, q.pos.x, q.pos.z, q.wait, q.edge, q.dir, q.s, e.len, e.cls, (int)e.link, q.off, q.dodge, q.speed, q.f.x, q.f.z);
            }
        }
    char b[640];
    snprintf(b, sizeof b, "cap=%d/%d cars=%d stopped=%d turning=%d avgv=%.1f mindist=%.1f maxstuck=%.1f locks=%d peds=%d parked=%d types=%d drive=%d/%d walk=%d/%d hour=%.1f",
             gCapCars, gCapPeds, nc, stopped, turning, nc ? vs / nc : 0.0f, minGap > 1e8f ? -1.0f : minGap, gMaxStuck, locks, peds(), parked(), (int)gTypes.size(),
             (int)gDrive.nodes.size(), (int)gDrive.edges.size(), (int)gWalk.nodes.size(), (int)gWalk.edges.size(), gHour);
    { size_t l = strlen(b); snprintf(b + l, sizeof b - l, " wrongway=%d wrongside=%.0fs | diag car %.0fs bad %.1fs | ped %.0fs along-road %.1fs crossing %.1fs", gWrongWay, gWrongSide, gDgCar, gDgCarBad, gDgPed, gDgPedBad, gDgPedCross);
      for (int i = 0; i < 12; i++) if (gDgCls[i] > 0.5) { l = strlen(b); snprintf(b + l, sizeof b - l, " c%d=%.0f", i, gDgCls[i]); } }
    return b;
}

}  // namespace traffic
