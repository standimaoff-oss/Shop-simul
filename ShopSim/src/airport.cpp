// ShopSim, шаг 5.27: аэропорт - участок на карте, проходимость вокзала, рейсовый самолёт, работники и пассажиры.
// Сетку вокзала и лётного поля строит airport.inc (worldgen.cpp); размеры у обоих файлов общие - airport.h.
#include "island.h"
#include "airport.h"
#include "chongqing.h"
#include "perf.h"
#include "models.h"
#include "shop.h"
#include "snd.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

// ============================================================================ участок на карте
static bool airZone(float a, float d) {                    // всё, что занято аэропортом: отсюда убираются дороги и предметы
    if (d < 4.0f || d > air::BACK_D + 2.0f) return false;
    if (std::fabs(a) <= air::FENCE_A + 2.0f) return true;
    return a > 0 && d >= air::COR_D0;
}

void City::placeAirport() {
    hasAir = false; airBuilding = -1;
    // улица у южного края карты, вдоль которой свободная полоса: вокзал встаёт у неё, полоса уходит за край карты
    const V2 anchor = {-250.1f, 568.9f};
    float best = 30.0f; V2 bo{0, 0}, bn{1, 0};
    for (const Road& r : roads) {
        if (r.cls > 2) continue;
        for (size_t k = 0; k + 1 < r.pts.size(); k++) {
            float t = 0, dist = distPointSeg(anchor.x, anchor.z, r.pts[k], r.pts[k + 1], &t);
            if (dist >= best) continue;
            V2 a = r.pts[k], b = r.pts[k + 1];
            float len = std::hypot(b.x - a.x, b.z - a.z);
            if (len < 1.0f) continue;
            V2 tv = {(b.x - a.x) / len, (b.z - a.z) / len}, n = {-tv.z, tv.x};
            if (n.z < 0) n = {-n.x, -n.z};                 // вглубь - к южному краю карты
            best = dist; bn = n;
            bo = {a.x + (b.x - a.x) * t + n.x * r.w * 0.5f, a.z + (b.z - a.z) * t + n.z * r.w * 0.5f};
        }
    }
    if (best >= 30.0f) { printf("CITY airport: участок не найден\n"); return; }
    airO = bo; airN = bn; airT = {-bn.z, bn.x};
    hasAir = true;                                         // с этого места работает airLocal()
    auto zone = [&](V2 p) { float a, d; airLocal(p.x, p.z, a, d); return airZone(a, d); };
    // ---- дороги: всё, что попало на участок, вырезается; остаются куски снаружи (короткие обрубки выбрасываются)
    int cut = 0;
    airGateA = 121.0f;
    std::vector<Road> extra;
    for (size_t ri = 0; ri < roads.size(); ri++) {
        Road& r = roads[ri];
        if (r.pts.size() < 2) continue;
        struct Sm { V2 p; bool in, orig; };
        std::vector<Sm> sm;
        bool any = false;
        for (size_t k = 0; k + 1 < r.pts.size(); k++) {
            V2 a = r.pts[k], b = r.pts[k + 1];
            int n = std::max(1, (int)std::ceil(std::hypot(b.x - a.x, b.z - a.z) / 1.5f));
            for (int i = 0; i < n; i++) {
                V2 p = {a.x + (b.x - a.x) * i / n, a.z + (b.z - a.z) * i / n};
                sm.push_back({p, zone(p), i == 0});
                any = any || sm.back().in;
            }
        }
        sm.push_back({r.pts.back(), zone(r.pts.back()), true});
        any = any || sm.back().in;
        if (!any) continue;
        cut++;
        std::vector<std::vector<V2>> pieces;
        std::vector<V2> cur;
        auto flush = [&]() {
            float len = 0;
            for (size_t i = 0; i + 1 < cur.size(); i++) len += std::hypot(cur[i + 1].x - cur[i].x, cur[i + 1].z - cur[i].z);
            if (cur.size() >= 2 && len >= 14.0f) pieces.push_back(cur);
            cur.clear();
        };
        for (size_t i = 0; i < sm.size(); i++) {
            if (sm[i].in) { flush(); continue; }
            bool edge = i == 0 || i + 1 == sm.size() || sm[i - 1].in || sm[i + 1].in;
            if (sm[i].orig || edge) cur.push_back(sm[i].p);
        }
        flush();
        if (r.cls == 4) for (const auto& pc : pieces) for (V2 e : {pc.front(), pc.back()}) {     // дворовый проезд упёрся в ограждение справа: там ворота
            float a, d; airLocal(e.x, e.z, a, d);
            if (a > air::FENCE_A && a < 160.0f && std::fabs(d - air::COR_D0) < 3.0f) airGateA = a;
        }
        Road base = r;
        if (pieces.empty()) { r.pts.clear(); continue; }
        r.pts = pieces[0];
        for (size_t i = 1; i < pieces.size(); i++) { Road q = base; q.pts = pieces[i]; extra.push_back(std::move(q)); }
    }
    roads.erase(std::remove_if(roads.begin(), roads.end(), [](const Road& r) { return r.pts.size() < 2; }), roads.end());
    for (Road& q : extra) roads.push_back(std::move(q));
    // ---- всё остальное с участка
    for (Obj& o : objs) if (zone({o.x, o.z})) o.type = "none";
    auto anyIn = [&](const std::vector<V2>& v) { for (V2 p : v) if (zone(p)) return true; return false; };
    markings.erase(std::remove_if(markings.begin(), markings.end(), [&](const Marking& m) { return anyIn(m.pts); }), markings.end());
    fences.erase(std::remove_if(fences.begin(), fences.end(), [&](const Fence& f) { return anyIn(f.pts); }), fences.end());
    pois.erase(std::remove_if(pois.begin(), pois.end(), [&](const Poi& p) { return zone({p.x, p.z}); }), pois.end());
    signs.erase(std::remove_if(signs.begin(), signs.end(), [&](const Sign& s) { return zone({s.x, s.z}); }), signs.end());
    parkRows.erase(std::remove_if(parkRows.begin(), parkRows.end(), [&](const ParkRow& p) { return zone(p.o); }), parkRows.end());
    areas.erase(std::remove_if(areas.begin(), areas.end(), [&](const Area& ar) {
        if (ar.poly.rings.empty() || ar.poly.rings[0].empty()) return false;
        for (V2 p : ar.poly.rings[0]) if (!zone(p)) return false;
        return true; }), areas.end());
    int houses = 0;
    for (const Building& b : buildings) if (!b.poly.rings.empty() && anyIn(b.poly.rings[0])) houses++;
    // ---- здание вокзала
    Building b;
    b.kind = 10; b.levels = 2; b.h = 0; b.seed = 9778;
    std::vector<V2> ring = {airPt(-air::HW, air::DF), airPt(air::HW, air::DF), airPt(air::HW, air::DB), airPt(-air::HW, air::DB)};
    b.poly.rings.push_back(ring);
    b.minx = b.minz = 1e9f; b.maxx = b.maxz = -1e9f;
    for (V2 q : ring) { b.minx = std::min(b.minx, q.x); b.maxx = std::max(b.maxx, q.x); b.minz = std::min(b.minz, q.z); b.maxz = std::max(b.maxz, q.z); }
    airBuilding = (int)buildings.size();
    buildings.push_back(std::move(b));
    // ---- ограждение лётного поля: у вокзала и вдоль улицы - сетка (видно самолёты), с тыла - бетонные плиты
    auto fence = [&](int kind, float h, std::initializer_list<V2> ad) {
        Fence f; f.kind = kind; f.h = h;
        for (V2 q : ad) f.pts.push_back(airPt(q.x, q.z));
        fences.push_back(std::move(f));
    };
    const float FA = air::FENCE_A, FD = air::FENCE_D, CD = air::COR_D0, BD = air::BACK_D;
    fence(2, 2.6f, {{-air::HW, FD}, {-FA, FD}});
    fence(1, 2.5f, {{-FA, FD}, {-FA, BD}, {330.0f, BD}});
    fence(2, 2.6f, {{air::HW, FD}, {FA, FD}, {FA, CD}, {airGateA - 4.0f, CD}});
    fence(2, 2.6f, {{airGateA + 4.0f, CD}, {330.0f, CD}});
    // ---- стоянка слева от вокзала: два ряда мест, между ними проезд; въезд с улицы
    auto row = [&](float a0, float d0, float deep, int n) {
        ParkRow pr; pr.o = airPt(a0, d0); pr.along = airT; pr.deep = {airN.x * deep, airN.z * deep}; pr.n = n; pr.pad = false;
        parkRows.push_back(pr);
    };
    row(-108.0f, 12.0f, -1, 10); row(-73.0f, 12.0f, -1, 10); row(-108.0f, 18.5f, 1, 24);
    // ---- площадь: фонари, скамейки, урны, ели на газоне справа, остановка автобуса
    auto put = [&](const char* type, float a, float d, float ang, float param = 0) {
        V2 q = airPt(a, d);
        Obj o; o.type = type; o.x = q.x; o.z = q.z; o.ang = ang; o.param = param; o.gen = 1;
        objs.push_back(o);
    };
    const float toRoad = std::atan2(-airN.z, -airN.x), toHouse = std::atan2(airN.z, airN.x);
    for (Obj& o : objs) {                                  // у въезда на стоянку и перед входами ничего не растёт
        float a, d; airLocal(o.x, o.z, a, d);
        if (d > -0.5f && d < 4.0f && (std::fabs(a + 78.0f) < 6.0f || std::fabs(a) < 46.0f) && o.type != "lamp") o.type = "none";
    }
    for (float la : {-100.0f, -56.0f}) for (float ld : {15.2f}) put("lamp", la, ld, toRoad);
    for (float la : {-36.0f, -8.0f, 8.0f, 36.0f}) put("lamp", la, 4.4f, toHouse);
    for (float ba : {-27.0f, -5.0f, 5.0f, 27.0f}) { put("bench", ba, 8.9f, toRoad); put("bin", ba + 1.7f, 9.1f, 0); }
    for (float sa : {52.0f, 60.0f, 68.0f, 76.0f, 84.0f, 92.0f, 100.0f, 108.0f}) put("spruce", sa, 27.5f + (float)((int)sa % 3), 0, 1.0f + 0.07f * (float)((int)sa % 4));
    for (float sa : {56.0f, 72.0f, 88.0f, 104.0f}) put("tree", sa, 12.0f + (float)((int)sa % 5), sa, 1.05f);
    put("busstop", 31.0f, 2.6f, toRoad);
    buildGrid();
    V2 c = airPt(0, air::DF);
    printf("CITY airport at %.1f %.1f, terminal door %.1f %.1f, roads cut=%d, houses in zone=%d, gate a=%.1f\n", bo.x, bo.z, c.x, c.z, cut, houses, airGateA);
}

bool City::airLocal(float x, float z, float& a, float& d) const {
    if (!hasAir) return false;
    float dx = x - airO.x, dz = z - airO.z;
    d = dx * airN.x + dz * airN.z; a = dx * airT.x + dz * airT.z;
    return true;
}

bool City::airWalk(float x, float z) const {
    float a, d;
    if (!airLocal(x, z, a, d)) return false;
    if (std::fabs(a) > air::HW || d < air::DF || d > air::DB) return false;
    return air::hallWalk(a, d);
}

bool City::airInside(float x, float z) const {
    float a, d;
    return airLocal(x, z, a, d) && std::fabs(a) < air::HW && d > air::DF + 0.25f && d < air::DB;
}

bool City::airClosed(float x, float z) const {
    float a, d;
    if (!airLocal(x, z, a, d)) return false;
    if (d <= air::FENCE_D || d >= air::BACK_D || a <= -air::FENCE_A) return false;
    if (a < air::FENCE_A) return !(std::fabs(a) <= air::HW && d <= air::DB);     // сам вокзал - обычное здание
    return d >= air::COR_D0;
}

bool City::airPaved(float x, float z) const {
    float a, d;
    if (!airLocal(x, z, a, d)) return false;
    if (d < 3.6f || d > air::BACK_D + 1.0f) return false;
    if (std::fabs(a) <= air::FENCE_A + 1.0f) return !(a > 46.0f && d < air::FENCE_D - 1.0f);    // справа от вокзала - газон
    if (a < 0) return false;
    return std::fabs(d - air::RW_D) <= (a < air::RW_A0 ? air::TW_HW : air::RW_HW) + 1.5f;       // вдоль рулёжки и полосы трава растёт
}

namespace air {

// ============================================================================ зал: что где стоит
const std::vector<Box>& solids() {
    static std::vector<Box> S;
    if (S.empty()) {
        S.push_back({-28.4f, DESK_D, -11.6f, P0});                         // стойки регистрации и лента за ними
        S.push_back({-6.0f, 13.0f, -3.0f, 15.2f});                         // справочная
        S.push_back({-11.0f, IN_D0, -3.0f, 11.35f});                       // кресла у витража
        S.push_back({3.0f, IN_D0, 11.0f, 11.35f});
        S.push_back({1.9f, 23.6f, 3.1f, 27.6f});                           // интроскоп с рольгангами
        S.push_back({3.1f, 25.0f, 4.4f, P0});                              // пост оператора
        S.push_back({-5.9f, 25.8f, -3.9f, P0});                            // торговые автоматы
        S.push_back({4.8f, 26.0f, 6.6f, P0});                              // банкоматы
        S.push_back({8.0f, 22.6f, 13.0f, P0});                             // киоск прессы
        S.push_back({23.0f, 20.6f, IN_A, P0});                             // кафе: прилавок и кухня
        for (float ta : {25.0f, 29.5f, 34.0f}) for (float td : {13.2f, 17.0f}) S.push_back({ta - 1.2f, td - 0.5f, ta + 1.2f, td + 0.5f});
        S.push_back({-IN_A, 11.5f, -37.0f, 17.5f});                        // авиакасса
        for (float c : CLUSTER_A) { S.push_back({c - 3.65f, 29.0f, c + 3.65f, 30.4f}); S.push_back({c - 3.65f, 31.7f, c + 3.65f, 33.1f}); }
        for (float g : GATE_A) S.push_back({g + 1.1f, 34.2f, g + 2.6f, IN_D1});                  // стойки у выходов
        S.push_back({34.6f, 28.2f, IN_A, 34.2f});                          // duty free
        S.push_back({-IN_A, 28.0f, -38.7f, 30.0f});                        // автоматы в зале ожидания
    }
    return S;
}

bool hallWalk(float a, float d) {
    bool in = false;
    if (std::fabs(a) < IN_A) {
        if (d > IN_D0 && d < P0) in = true;
        else if (d > P1 && d < IN_D1) in = true;
        else if (d >= P0 && d <= P1) in = (a > SEC_A0 && a < SEC_A1) || (a > ARR_A0 && a < ARR_A1);
        else if (d >= DF - 0.01f && d <= IN_D0) in = std::fabs(std::fabs(a) - DOOR_A) < DOOR_HW;
    }
    if (!in) return false;
    for (const Box& b : solids()) if (a > b.a0 && a < b.a1 && d > b.d0 && d < b.d1) return false;
    return true;
}

// ============================================================================ рейс: посадка, руление, стоянка, взлёт
struct Pose { float a = 0, d = RW_D, y = 0, ha = -1, hd = 0, pitch = 0, thrust = 0; bool on = false; };
static const float CYCLE = 560.0f, FDT = 0.1f;
static const float T_PARK = 114.5f, T_OUT0 = 132.0f, T_OUT1 = 200.0f, T_BOARD0 = 250.0f, T_BOARD1 = 392.0f, T_PUSH = 400.0f;
static std::vector<Pose> gFl;
static float gT = 180.0f;               // время цикла: игра начинается, когда борт стоит у выхода 2
static const float STOP_D = NOSE_D + 15.0f, ARC_D = RW_D - 14.0f;

static void buildFlight() {
    gFl.assign((size_t)(CYCLE / FDT) + 2, Pose{});
    float a = 0, d = RW_D, y = 0, v = 0, vy = 0;
    for (size_t i = 0; i < gFl.size(); i++) {
        float t = i * FDT;
        Pose p; p.on = true; p.d = RW_D;
        if (t < 40.0f) {                                   // заход и выравнивание
            p.a = 1410.0f + (40.0f - t) * 68.0f; p.ha = -1; p.hd = 0;
            p.y = t < 36.0f ? (40.0f - t) * 3.6f : 14.4f * (40.0f - t) * (40.0f - t) / 16.0f;
            p.pitch = 0.04f + 0.07f * std::clamp((t - 30.0f) / 10.0f, 0.0f, 1.0f); p.thrust = 0.55f;
        } else if (t < 68.0f) {                            // пробег с реверсом
            float u = t - 40.0f;
            p.a = 1410.0f - (68.0f * u - 59.0f / 28.0f * u * u * 0.5f);
            p.pitch = 0.11f * std::clamp(1.0f - u / 4.0f, 0.0f, 1.0f); p.thrust = u < 14.0f ? 0.95f : 0.35f;
        } else if (t < 103.33f) { p.a = 332.0f - (t - 68.0f) * 9.0f; p.thrust = 0.30f; }
        else if (t < 107.0f) {                             // поворот к вокзалу
            float f = (t - 103.33f) / 3.67f * 1.5708f;
            p.a = 14.0f - 14.0f * std::sin(f); p.d = ARC_D + 14.0f * std::cos(f); p.ha = -std::cos(f); p.hd = -std::sin(f); p.thrust = 0.28f;
        } else if (t < T_PARK) {                           // на стоянку
            float u = 1.0f - (t - 107.0f) / (T_PARK - 107.0f);
            p.a = 0; p.d = STOP_D + (ARC_D - STOP_D) * u * u; p.ha = 0; p.hd = -1; p.thrust = 0.2f;
        } else if (t < T_PUSH) { p.a = 0; p.d = STOP_D; p.ha = 0; p.hd = -1; p.thrust = t < 124.0f ? 0.12f : t > 386.0f ? 0.18f : 0.0f; }
        else if (t < 412.0f) { p.a = 0; p.d = STOP_D + (ARC_D - STOP_D) * (t - 400.0f) / 12.0f; p.ha = 0; p.hd = -1; p.thrust = 0.18f; }     // буксировка хвостом вперёд
        else if (t < 425.75f) {
            float f = (t - 412.0f) / 13.75f * 1.5708f;
            p.a = -14.0f + 14.0f * std::cos(f); p.d = ARC_D + 14.0f * std::sin(f); p.ha = std::sin(f); p.hd = -std::cos(f); p.thrust = 0.18f;
        } else if (t < 432.0f) { p.a = -14.0f; p.ha = 1; p.hd = 0; p.thrust = 0.22f; a = -14.0f; v = 0; y = 0; vy = 0; d = RW_D; }
        else if (t < 540.0f) {                             // руление, разбег, набор высоты
            float acc = a < 400.0f ? (v < 9.0f ? 1.5f : 0.0f) : (v < 70.0f ? 2.6f : 0.0f);
            v += acc * FDT; a += v * FDT;
            bool air = a >= 400.0f && v >= 69.9f;
            if (air) { vy = std::min(11.0f, vy + 3.0f * FDT); y += vy * FDT; }
            p.a = a; p.y = y; p.ha = 1; p.hd = 0;
            p.pitch = air ? std::min(0.17f, 0.02f + vy * 0.02f) : (v > 62.0f ? (v - 62.0f) / 8.0f * 0.06f : 0.0f);
            p.thrust = a < 400.0f ? 0.32f : 1.0f;
        } else p.on = false;
        gFl[i] = p;
    }
}

static Pose flightAt(float t) {
    if (gFl.empty()) buildFlight();
    t = std::fmod(std::max(0.0f, t), CYCLE);
    float f = t / FDT; size_t i = (size_t)f; float k = f - (float)i;
    if (i + 1 >= gFl.size()) return gFl.back();
    const Pose &p = gFl[i], &q = gFl[i + 1];
    if (!p.on || !q.on) return p;
    Pose r = p;
    r.a += (q.a - p.a) * k; r.d += (q.d - p.d) * k; r.y += (q.y - p.y) * k; r.ha += (q.ha - p.ha) * k; r.hd += (q.hd - p.hd) * k;
    r.pitch += (q.pitch - p.pitch) * k; r.thrust += (q.thrust - p.thrust) * k;
    return r;
}

static const char* flightState(float t) {
    if (t < 40.0f) return "рейс VG 100 из Москвы заходит на посадку";
    if (t < T_PARK) return "рейс VG 100 из Москвы приземлился и рулит к выходу 2";
    if (t < T_OUT1) return "рейс VG 100 из Москвы прибыл, пассажиры выходят через выход 2";
    if (t < T_BOARD0) return "рейс VG 101 в Москву: регистрация на стойке 1; посадка скоро начнётся";
    if (t < T_BOARD1) return "рейс VG 101 в Москву: идёт посадка, выход 2";
    if (t < 432.0f) return "рейс VG 101 в Москву: посадка закончена";
    if (t < 505.0f) return "рейс VG 101 в Москву выруливает на взлёт";
    return "рейс VG 101 в Москву вылетел; следующий борт из Москвы ожидается";
}

// ============================================================================ люди
struct Rnd { unsigned s; unsigned u() { s = s * 1664525u + 1013904223u; return s >> 8; } float f() { return (u() & 0xffff) / 65535.0f; } float f(float a, float b) { return a + (b - a) * f(); } int n(int k) { return (int)(u() % (unsigned)k); } };
static Rnd gR{20261111u};

enum { S_TO_CK, S_Q_CK, S_TO_SEC, S_Q_SEC, S_TO_SEAT, S_SIT, S_TO_GATE, S_Q_GATE, S_BOARD, S_ARR, S_STAY };
struct Pax {
    float a = 0, d = 0, ha = 0, hd = 1;
    std::vector<V2> path; size_t pi = 0;
    int st = S_TO_CK, q = -1, seat = -1, sex = 0, bag = -1, prop = 0;
    unsigned look = 1; bool old = false, moving = false, gone = false;
    float wait = 0, animT = 0, speed = 1.3f, rise = 0;
};
struct Queue { V2 head{0, 0}, dir{0, -1}; std::vector<Pax*> ids; float serve = 0; bool serving = false; };
static const int Q_SEC = NDESK, Q_GATE = NDESK + 1, NQ = NDESK + 2;
static std::vector<std::unique_ptr<Pax>> gPax;
static Queue gQ[NQ];
static bool gSeat[4 * 4 * ROW_N] = {};
static bool gInit = false;
static float gSpawnT = 0, gArrT = 0, gRiseT = 0, gTime = 0;
static int gArrLeft = 0, gBoarded = 0, gLeft = 0, gOff = 0, gCycle = 0;
static std::string gPrompt;
static bool gTestMode = false;

static V2 seatPos(int s) { int c = s / (4 * ROW_N), r = (s / ROW_N) % 4, k = s % ROW_N; return {CLUSTER_A[c] - 3.3f + k * SEAT_W, ROW_D[r]}; }
static float seatAisle(int s) { int r = (s / ROW_N) % 4; return r == 0 ? COR : r == 3 ? GLA : MID; }
static float seatFace(int s) { return ROW_FACE[(s / ROW_N) % 4]; }

// путь по залу ожидания: вдоль своего прохода до поперечного, по нему до нужного прохода, дальше вдоль него
static void routeW(std::vector<V2>& out, float a0, float d0, float a1, float d1) {
    if (std::fabs(d0 - d1) > 0.2f) {
        float bv = VA[0], bc = 1e9f;
        for (float v : VA) { float c = std::fabs(a0 - v) + std::fabs(a1 - v); if (c < bc) { bc = c; bv = v; } }
        out.push_back({bv, d0}); out.push_back({bv, d1});
    }
    out.push_back({a1, d1});
}

static V2 queueSlot(const Queue& q, size_t k) { return {q.head.x + q.dir.x * 0.8f * k, q.head.z + q.dir.z * 0.8f * k}; }

static void initQueues() {
    for (int i = 0; i < NDESK; i++) { gQ[i].head = {DESK_A[i], DESK_D - 0.5f}; gQ[i].dir = {0, -1}; }
    gQ[Q_SEC].head = {SEC_A, 25.4f}; gQ[Q_SEC].dir = {0, -1};
    gQ[Q_GATE].head = {GATE_A[1] - 0.2f, 34.25f}; gQ[Q_GATE].dir = {-1, 0};
}

static Pax* newPax(float a, float d) {
    gPax.push_back(std::make_unique<Pax>());
    Pax* p = gPax.back().get();
    p->a = a; p->d = d; p->sex = gR.n(2); p->look = 7000u + (gR.u() % 9000u); p->old = gR.f() < 0.16f;
    p->speed = gR.f(1.15f, 1.45f) * (p->old ? 0.85f : 1.0f); p->animT = gR.f(0, 5);
    p->bag = gR.f() < 0.8f ? gR.n(4) : -1;
    return p;
}

static void goSeatOrGate(Pax* p) {                         // из прохода у перегородки - к свободному креслу или сразу на посадку
    p->path.clear(); p->pi = 0;
    bool boarding = gT >= T_BOARD0 && gT < T_BOARD1 - 25.0f;
    if (boarding && gQ[Q_GATE].ids.size() < 16) {
        V2 tail = queueSlot(gQ[Q_GATE], gQ[Q_GATE].ids.size());
        routeW(p->path, p->a, COR, tail.x - 0.6f, GLA);
        p->st = S_TO_GATE;
        return;
    }
    int s = -1;
    for (int k = 0; k < 40 && s < 0; k++) { int c = gR.n(4 * 4 * ROW_N); if (!gSeat[c] && !gSeat[c ^ 1]) s = c; }
    for (int k = 0; k < 4 * 4 * ROW_N && s < 0; k++) if (!gSeat[k]) s = k;
    if (s < 0) { p->path.push_back({gR.f(-30, 30), COR}); p->st = S_STAY; p->wait = 1e9f; return; }
    gSeat[s] = true; p->seat = s;
    V2 sp = seatPos(s);
    routeW(p->path, p->a, COR, sp.x, seatAisle(s));
    p->path.push_back(sp);
    p->st = S_TO_SEAT;
}

static void spawnDeparting() {
    float door = gR.f() < 0.5f ? -DOOR_A : DOOR_A;
    bool lot = door < 0 && gR.f() < 0.5f;                  // со стоянки или с тротуара
    Pax* p = newPax(lot ? -47.0f : door + gR.f(-9, 9), lot ? gR.f(6.5f, 9.0f) : 1.6f);
    int best = -1; size_t bl = 99;
    for (int i = 0; i < NDESK; i++) if (DESK_OPEN[i]) { size_t l = gQ[i].ids.size() + (size_t)gR.n(2); if (l < bl) { bl = l; best = i; } }
    p->q = best;
    float lane = door + gR.f(-0.9f, 0.9f);
    p->path = {{lane, 8.6f}, {lane, 12.5f}, {lane, AISLE + gR.f(-0.5f, 0.5f)}, {DESK_A[best], AISLE + gR.f(-0.3f, 0.6f)}, queueSlot(gQ[best], gQ[best].ids.size() + 1)};
    p->st = S_TO_CK;
}

static void spawnArriving(bool crew) {
    Pax* p = newPax(GATE_A[1], IN_D1 + 0.9f);
    if (crew) { p->prop = 4; p->old = false; p->bag = 0; }
    else if (p->bag < 0 && gR.f() < 0.6f) p->bag = gR.n(4);
    p->path = {{GATE_A[1], 35.0f}, {GATE_A[1] - 1.0f - gR.f(0, 0.6f), GLA}};
    float xa = (ARR_A0 + ARR_A1) * 0.5f + gR.f(-0.4f, 0.4f);
    routeW(p->path, p->path.back().x, GLA, xa, COR);
    float door = gR.f() < 0.5f ? -DOOR_A : DOOR_A, lane = door + gR.f(-0.9f, 0.9f);
    p->path.push_back({xa, 25.6f}); p->path.push_back({xa, AISLE + gR.f(-0.6f, 0.6f)}); p->path.push_back({lane, AISLE - 1.0f});
    p->path.push_back({lane, 12.0f}); p->path.push_back({lane, 8.4f});
    if (door < 0 && gR.f() < 0.55f) p->path.push_back({-47.0f, gR.f(6.5f, 9.0f)});          // к машине на стоянке
    else { float sa = lane + gR.f(-8, 8); p->path.push_back({sa, 2.0f}); p->path.push_back({sa + (gR.f() < 0.5f ? -14.0f : 14.0f), 1.6f}); }
    p->st = S_ARR;
}

static void populate() {                                   // начало игры: зал уже живёт
    gPax.clear();
    for (Queue& q : gQ) { q.ids.clear(); q.serve = 0; q.serving = false; }
    std::fill(std::begin(gSeat), std::end(gSeat), false);
    initQueues();
    auto inQueue = [&](int qi, int n, int st) {
        for (int k = 0; k < n; k++) {
            V2 s = queueSlot(gQ[qi], gQ[qi].ids.size());
            Pax* p = newPax(s.x, s.z);
            p->st = st; p->q = qi; p->ha = -gQ[qi].dir.x; p->hd = -gQ[qi].dir.z; p->wait = gR.f(6, 11);
            if (qi >= NDESK) p->bag = -1;
            gQ[qi].ids.push_back(p);
        }
    };
    for (int i = 0; i < NDESK; i++) if (DESK_OPEN[i]) inQueue(i, 2 + gR.n(2), S_Q_CK);
    inQueue(Q_SEC, 3, S_Q_SEC);
    int seated = gT >= T_BOARD0 && gT < T_PUSH ? 8 : 26;
    for (int k = 0; k < seated; k++) {
        int s = gR.n(4 * 4 * ROW_N);
        if (gSeat[s]) continue;
        gSeat[s] = true;
        V2 sp = seatPos(s);
        Pax* p = newPax(sp.x, sp.z);
        p->st = S_SIT; p->seat = s; p->ha = 0; p->hd = seatFace(s); p->bag = gR.f() < 0.35f ? gR.n(4) : -1; p->rise = gR.f(0, 110);
    }
    gArrLeft = gT >= T_OUT0 && gT < T_OUT1 ? (int)((T_OUT1 - gT) / 2.3f) : 0;
    gSpawnT = 2.0f; gArrT = 0; gRiseT = 0;
}

static void arrive(Pax* p) {                               // путь пройден: что дальше
    switch (p->st) {
    case S_TO_CK: p->st = S_Q_CK; p->wait = gR.f(6.5f, 11.0f); gQ[p->q].ids.push_back(p); break;
    case S_TO_SEC: p->st = S_Q_SEC; p->q = Q_SEC; p->wait = gR.f(2.6f, 4.2f); gQ[Q_SEC].ids.push_back(p); break;
    case S_TO_SEAT: p->st = S_SIT; p->ha = 0; p->hd = seatFace(p->seat); p->rise = gR.f(0, 110); break;
    case S_TO_GATE: p->st = S_Q_GATE; p->q = Q_GATE; p->wait = gR.f(1.6f, 2.6f); gQ[Q_GATE].ids.push_back(p); break;
    case S_BOARD: p->gone = true; gBoarded++; break;
    case S_ARR: p->gone = true; gLeft++; break;
    default: break;
    }
}

static void served(Pax* p) {                               // очередь пройдена
    p->path.clear(); p->pi = 0;
    if (p->st == S_Q_CK) {
        if (gR.f() < 0.78f) p->bag = -1;                   // чемодан уехал по ленте
        float side = DESK_A[p->q] + 1.25f;
        V2 tail = queueSlot(gQ[Q_SEC], gQ[Q_SEC].ids.size() + 1);
        p->path = {{side, DESK_D - 0.7f}, {side, AISLE + gR.f(-0.2f, 0.7f)}, {SEC_A - 1.6f, AISLE + gR.f(0.0f, 0.8f)}, {SEC_A, std::max(tail.z, AISLE + 0.9f)}};
        p->st = S_TO_SEC;
    } else if (p->st == S_Q_SEC) {
        p->path = {{SEC_A, COR}};
        p->st = S_TO_SEAT;                                 // куда именно - решится на выходе из рамки
        p->seat = -2;
    } else if (p->st == S_Q_GATE) {
        p->path = {{GATE_A[1], 35.0f}, {GATE_A[1], IN_D1 + 1.0f}};
        p->st = S_BOARD;
    }
}

static void step(float dt) {
    gTime += dt;
    float t0 = gT;
    gT += dt;
    if (gT >= CYCLE) { gT -= CYCLE; gCycle++; }
    if (t0 < T_OUT0 && gT >= T_OUT0) gArrLeft = 28;
    // ---- новые пассажиры
    gSpawnT -= dt;
    bool timeLeft = gT < T_BOARD1 - 150.0f || gT > T_PUSH;
    if (gSpawnT <= 0) {
        gSpawnT = gR.f(7.0f, 12.0f);
        if (timeLeft && gPax.size() < 64) spawnDeparting();
    }
    if (gArrLeft > 0 && gT >= T_OUT0) {
        gArrT -= dt;
        if (gArrT <= 0) { gArrT = gR.f(1.7f, 2.9f); gArrLeft--; spawnArriving(gArrLeft < 4); }
    }
    // ---- посадка: сидящие по одному встают и идут к выходу 2
    if (gT >= T_BOARD0 && gT < T_BOARD1 - 20.0f) {
        gRiseT -= dt;
        if (gRiseT <= 0 && gQ[Q_GATE].ids.size() < 12) {
            gRiseT = gR.f(1.2f, 2.6f);
            Pax* bestP = nullptr;
            for (auto& up : gPax) if (up->st == S_SIT && (!bestP || up->rise < bestP->rise)) bestP = up.get();
            if (bestP) {
                Pax* p = bestP;
                gSeat[p->seat] = false;
                float al = seatAisle(p->seat);
                V2 tail = queueSlot(gQ[Q_GATE], gQ[Q_GATE].ids.size() + 1);
                p->path.clear(); p->pi = 0;
                p->path.push_back({p->a, al});
                routeW(p->path, p->a, al, tail.x - 0.5f, GLA);
                p->seat = -1; p->st = S_TO_GATE;
            }
        }
    }
    // ---- очереди
    for (int qi = 0; qi < NQ; qi++) {
        Queue& q = gQ[qi];
        q.serving = false;
        bool open = qi < NDESK ? DESK_OPEN[qi] : qi == Q_GATE ? (gT >= T_BOARD0 && gT < T_BOARD1) : true;
        for (size_t k = 0; k < q.ids.size(); k++) {
            Pax* p = q.ids[k];
            V2 s = queueSlot(q, k);
            float dx = s.x - p->a, dz = s.z - p->d, l = std::hypot(dx, dz);
            p->moving = l > 0.06f;
            if (p->moving) {
                float m = std::min(l, p->speed * 0.8f * dt);
                p->a += dx / l * m; p->d += dz / l * m; p->ha = dx / l; p->hd = dz / l; p->animT += dt;
            } else { p->ha = -q.dir.x; p->hd = -q.dir.z; }
            if (k == 0 && !p->moving && open) {
                q.serving = true; q.serve += dt;
                if (q.serve >= p->wait) { q.serve = 0; q.ids.erase(q.ids.begin()); served(p); break; }
            }
        }
    }
    // ---- ходьба по пути
    for (auto& up : gPax) {
        Pax* p = up.get();
        if (p->st == S_Q_CK || p->st == S_Q_SEC || p->st == S_Q_GATE || p->st == S_SIT) continue;
        if (p->st == S_STAY) { p->moving = false; continue; }
        if (p->pi >= p->path.size()) {
            p->moving = false;
            if (p->st == S_TO_SEAT && p->seat == -2) { p->seat = -1; goSeatOrGate(p); }
            else arrive(p);
            continue;
        }
        V2 tg = p->path[p->pi];
        float dx = tg.x - p->a, dz = tg.z - p->d, l = std::hypot(dx, dz), m = p->speed * dt;
        p->moving = true; p->animT += dt;
        if (l <= m) { p->a = tg.x; p->d = tg.z; p->pi++; }
        else {
            p->a += dx / l * m; p->d += dz / l * m;
            float k = std::min(1.0f, dt * 9.0f);            // плавный поворот
            p->ha += (dx / l - p->ha) * k; p->hd += (dz / l - p->hd) * k;
        }
        if (gTestMode && std::fabs(p->a) < HW && p->d > DF && p->d < DB && !hallWalk(p->a, p->d)) {
            bool seatStep = p->st == S_TO_SEAT || (p->st == S_TO_GATE && p->pi <= 1);      // шаг к креслу и от него
            bool door = p->d > IN_D1 - 0.05f;                                           // выход на посадку
            if (!seatStep && !door) gOff++;
        }
    }
    gPax.erase(std::remove_if(gPax.begin(), gPax.end(), [](const std::unique_ptr<Pax>& p) { return p->gone; }), gPax.end());
}

// ---- работники: где стоят и чем заняты
enum { W_CK, W_INFO, W_FRAME, W_XRAY, W_CAFE, W_PRESS, W_TICKET, W_DUTY, W_GATE, W_MARSHAL, W_LOADER, W_BOOTH };
struct Worker { int kind, idx; float a, d, fa, fd; int sex; unsigned look; int prop; };
static const Worker WORKERS[] = {
    {W_CK, 0, DESK_A[0], 24.0f, 0, -1, 1, 6101, 4}, {W_CK, 2, DESK_A[2], 24.0f, 0, -1, 1, 6102, 4}, {W_CK, 3, DESK_A[3], 24.0f, 0, -1, 0, 6103, 4}, {W_CK, 1, DESK_A[1], 24.0f, 0, -1, 1, 6131, 4}, {W_CK, 4, DESK_A[4], 24.0f, 0, -1, 0, 6132, 4},
    {W_INFO, 0, -4.5f, 14.65f, 0, -1, 1, 6104, 4},
    {W_FRAME, 0, -0.75f, 27.75f, 1, 0, 0, 6105, 5}, {W_XRAY, 0, 3.75f, 25.75f, -1, 0, 1, 6106, 5},
    {W_CAFE, 0, 29.0f, 22.3f, 0, -1, 1, 6107, 6}, {W_CAFE, 1, 34.5f, 23.6f, -1, 0, 0, 6108, 6},
    {W_PRESS, 0, 10.5f, 24.3f, 0, -1, 1, 6109, 0}, {W_TICKET, 0, -38.3f, 14.5f, 1, 0, 1, 6110, 4}, {W_DUTY, 0, 36.6f, 31.2f, -1, 0, 1, 6111, 4},
    {W_GATE, 0, GATE_A[0] + 2.15f, 34.9f, -1, 0, 1, 6112, 4}, {W_GATE, 1, GATE_A[1] + 2.15f, 34.9f, -1, 0, 0, 6113, 4}, {W_GATE, 2, GATE_A[2] + 2.15f, 34.9f, -1, 0, 1, 6114, 4},
    {W_MARSHAL, 0, -4.5f, 40.6f, 0.3f, 1, 0, 6115, 3}, {W_LOADER, 0, -36.6f, 53.0f, 1, 0.2f, 0, 6116, 3}, {W_LOADER, 1, -35.9f, 55.3f, 1, -0.4f, 0, 6117, 3},
    {W_BOOTH, 0, 0, 0, 0, -1, 0, 6118, 5},
};
// обходы: уборщица в общем зале, наряд охраны по двум залам, техник у борта на стоянке 3
struct Walker { std::vector<V2> loop; float speed; int sex; unsigned look; int prop; float pause; };
static const Walker WALKERS[] = {
    {{{-33.0f, 20.0f}, {-33.0f, 12.6f}, {-13.0f, 12.2f}, {-2.0f, 16.4f}, {12.0f, 12.4f}, {20.0f, 12.4f}, {20.0f, 19.4f}, {6.0f, 21.2f}, {-9.0f, 19.6f}}, 0.75f, 1, 6201, 6, 5.0f},
    {{{-30.0f, 16.2f}, {19.0f, 16.2f}, {19.0f, 19.2f}, {-8.0f, 19.2f}, {-8.0f, COR}, {-16.5f, COR}, {-16.5f, GLA}, {16.5f, GLA}, {16.5f, COR}, {-8.0f, COR}, {-8.0f, 19.2f}, {-30.0f, 19.2f}}, 1.0f, 0, 6202, 5, 2.5f},
    {{{23.0f, 42.0f}, {23.0f, 58.0f}, {26.5f, 58.0f}, {26.5f, 42.0f}}, 1.05f, 0, 6203, 3, 6.0f},
};

static ppl::Inst makeInst(const City& city, float a, float d, float ha, float hd, int sex, unsigned look, int prop, int clip, float t, bool old = false) {
    V2 q = city.airPt(a, d);
    bool in = std::fabs(a) < HW && d > DF && d < DB;
    ppl::Inst I;
    I.pos = {q.x, in ? FLOOR + 0.012f : d > DB ? 0.05f : 0.0f, q.z};
    float vx = city.airT.x * ha + city.airN.x * hd, vz = city.airT.z * ha + city.airN.z * hd;
    I.ang = std::atan2(vx, vz);
    I.sex = sex; I.look = look; I.prop = prop; I.clip = clip; I.t = t; I.inside = in; I.old = old;
    return I;
}

static void walkerAt(const Walker& w, float time, float& a, float& d, float& ha, float& hd, bool& moving) {
    const size_t n = w.loop.size();
    float total = 0;
    std::vector<float> seg(n);
    for (size_t i = 0; i < n; i++) { V2 p = w.loop[i], q = w.loop[(i + 1) % n]; seg[i] = std::hypot(q.x - p.x, q.z - p.z) / w.speed + w.pause; total += seg[i]; }
    float t = std::fmod(time, total);
    for (size_t i = 0; i < n; i++) {
        if (t >= seg[i]) { t -= seg[i]; continue; }
        V2 p = w.loop[i], q = w.loop[(i + 1) % n];
        float mv = seg[i] - w.pause, l = std::hypot(q.x - p.x, q.z - p.z);
        float k = std::min(1.0f, t / std::max(0.01f, mv));
        a = p.x + (q.x - p.x) * k; d = p.z + (q.z - p.z) * k; ha = (q.x - p.x) / l; hd = (q.z - p.z) / l; moving = t < mv;
        return;
    }
    a = w.loop[0].x; d = w.loop[0].z; ha = 0; hd = 1; moving = false;
}

void collect(const City& city, std::vector<ppl::Inst>& out, Vector3 cam) {
    if (!city.hasAir || !gInit) return;
    float ca, cd;
    city.airLocal(cam.x, cam.z, ca, cd);
    if (std::fabs(ca) > 190.0f || cd < -120.0f || cd > 150.0f) return;
    const size_t first = out.size();
    for (const Worker& w : WORKERS) {
        int clip = ppl::CLIP_IDLE; float t = gTime + w.look % 7;
        float a = w.a, d = w.d;
        switch (w.kind) {
        case W_CK: if (gQ[w.idx].serving) clip = ppl::CLIP_TAKE; break;
        case W_FRAME: if (gQ[Q_SEC].serving && std::fmod(gTime, 9.0f) < 2.4f) clip = ppl::CLIP_WAVE; break;
        case W_XRAY: clip = ppl::CLIP_SIT; break;
        case W_GATE: if (w.idx == 1 && gQ[Q_GATE].serving) clip = ppl::CLIP_TAKE; break;
        case W_CAFE: case W_PRESS: case W_DUTY: case W_TICKET: case W_INFO: case W_LOADER:
            if (std::fmod(gTime + w.look * 1.7f, 11.0f) < 2.2f) { clip = ppl::CLIP_TAKE; t = std::fmod(gTime + w.look * 1.7f, 11.0f); } break;
        case W_MARSHAL: if (gT > 99.0f && gT < T_PARK + 1.0f) clip = ppl::CLIP_WAVE; break;
        case W_BOOTH: a = city.airGateA + 5.4f; d = COR_D0 - 1.6f; break;
        }
        if (clip == ppl::CLIP_TAKE && w.kind != W_CAFE && w.kind != W_PRESS && w.kind != W_DUTY && w.kind != W_TICKET && w.kind != W_INFO && w.kind != W_LOADER) t = std::fmod(gTime, 2.2f);
        out.push_back(makeInst(city, a, d, w.fa, w.fd, w.sex, w.look, w.prop, clip, t));
    }
    for (const Walker& w : WALKERS) {
        float a, d, ha, hd; bool mv;
        walkerAt(w, gTime, a, d, ha, hd, mv);
        out.push_back(makeInst(city, a, d, ha, hd, w.sex, w.look, w.prop, mv ? ppl::CLIP_WALK : ppl::CLIP_IDLE, gTime * (mv ? w.speed / 1.3f : 1.0f)));
    }
    for (auto& up : gPax) {
        const Pax* p = up.get();
        int clip = p->st == S_SIT ? ppl::CLIP_SIT : p->moving ? ppl::CLIP_WALK : ppl::CLIP_IDLE;
        float l = std::hypot(p->ha, p->hd);
        out.push_back(makeInst(city, p->a, p->d, l > 1e-3f ? p->ha / l : 0, l > 1e-3f ? p->hd / l : 1, p->sex, p->look, p->prop, clip, p->animT + (clip == ppl::CLIP_SIT ? gTime : 0), p->old));
    }
    // сидящие в кафе и на креслах общего зала - постоянные «посетители»
    struct Sit { float a, d, fa, fd; int sex; unsigned look; bool old; };
    static const Sit SITS[] = {{24.2f, 13.2f, 1, 0, 1, 6301, false}, {25.8f, 13.2f, -1, 0, 0, 6302, false}, {33.2f, 17.0f, 1, 0, 0, 6303, true}, {29.5f - 0.8f, 17.0f, 1, 0, 1, 6304, false},
                                {-9.6f, 10.95f, 0, 1, 1, 6305, true}, {-5.4f, 10.95f, 0, 1, 0, 6306, false}, {4.2f, 10.95f, 0, 1, 1, 6307, false}, {9.0f, 10.95f, 0, 1, 0, 6308, true}, {9.6f, 10.95f, 0, 1, 1, 6309, true}};
    for (const Sit& s : SITS) out.push_back(makeInst(city, s.a, s.d, s.fa, s.fd, s.sex, s.look, 0, ppl::CLIP_SIT, gTime + s.look % 5, s.old));
    // далёких людей не рисуем: в зале их около сотни, на слабых устройствах это заметная нагрузка
    const float far = std::clamp(perf::T.peopleFar * 0.55f, 40.0f, 90.0f);
    size_t k = first;
    for (size_t i = first; i < out.size(); i++) {
        float dx = out[i].pos.x - cam.x, dz = out[i].pos.z - cam.z;
        if (dx * dx + dz * dz <= far * far) out[k++] = out[i];
    }
    out.resize(k);
}

// ============================================================================ самолёты и багаж
static Matrix planeMatrix(const City& city, const Pose& p) {
    V2 q = city.airPt(p.a, p.d);
    float vx = city.airT.x * p.ha + city.airN.x * p.hd, vz = city.airT.z * p.ha + city.airN.z * p.hd;
    Matrix M = MatrixMultiply(MatrixRotateX(-p.pitch), MatrixRotateY(std::atan2(vx, vz)));
    return MatrixMultiply(M, MatrixTranslate(q.x, p.y + 0.02f, q.z));
}

void submit(const City& city, Vector3 cam) {
    if (!city.hasAir) return;
    static int idPlane[3] = {-2, -2, -2}, idBag[4] = {-2, -2, -2, -2};
    if (idPlane[0] == -2) {
        idPlane[0] = mdl::item("air_plane_a"); idPlane[1] = mdl::item("air_plane_b"); idPlane[2] = mdl::item("air_plane_c");
        for (int k = 0; k < 4; k++) idBag[k] = mdl::item(TextFormat("air_bag_%d", k));
    }
    float ca, cd;
    city.airLocal(cam.x, cam.z, ca, cd);
    bool nearField = std::fabs(ca) < 900.0f && cd > -700.0f && cd < 500.0f;
    if (nearField) {                                       // борта на стоянках 1 и 3 стоят всегда
        Pose s; s.ha = 0; s.hd = -1; s.d = STOP_D;
        s.a = GATE_A[0]; mdl::dynAddOut(idPlane[1], planeMatrix(city, s));
        s.a = GATE_A[2]; mdl::dynAddOut(idPlane[2], planeMatrix(city, s));
    }
    Pose p = flightAt(gT);
    if (p.on) mdl::dynAddOut(idPlane[0], planeMatrix(city, p));
    if (!gInit || std::fabs(ca) > 120.0f || cd < -60.0f || cd > 100.0f) return;
    for (auto& up : gPax) {
        const Pax* x = up.get();
        if (x->bag < 0 || idBag[x->bag] < 0) continue;
        float l = std::hypot(x->ha, x->hd), ha = l > 1e-3f ? x->ha / l : 0, hd = l > 1e-3f ? x->hd / l : 1;
        float a = x->a, d = x->d;
        // шаг 5.29: чемодан там, где он бывает на самом деле: у идущего - катится сзади у правой руки, наклонён ручкой к хозяину;
        // у стоящего - стоит рядом справа; у сидящего - у ног сбоку (правая сторона в осях вокзала: (hd, -ha))
        const float ra = hd, rd = -ha;
        float tilt = 0.0f;
        if (x->st == S_SIT) { a += ha * 0.52f + ra * 0.38f; d += hd * 0.52f + rd * 0.38f; }
        else if (x->moving) { a += -ha * 0.70f + ra * 0.27f; d += -hd * 0.70f + rd * 0.27f; tilt = 0.58f; }
        else { a += ha * 0.04f + ra * 0.42f; d += hd * 0.04f + rd * 0.42f; }
        V2 q = city.airPt(a, d);
        bool in = std::fabs(a) < HW && d > DF && d < DB;
        float vx = city.airT.x * ha + city.airN.x * hd, vz = city.airT.z * ha + city.airN.z * hd;
        Matrix M = MatrixMultiply(MatrixRotateX(tilt), MatrixRotateY(std::atan2(vx, vz)));
        mdl::dynAdd(idBag[x->bag], MatrixMultiply(M, MatrixTranslate(q.x, in ? FLOOR + 0.012f : 0.01f, q.z)));
    }
}

float jetSound(const City& city, Vector3 listener, float& pitch) {
    pitch = 1.0f;
    if (!city.hasAir) return 0;
    Pose p = flightAt(gT);
    if (!p.on || p.thrust <= 0.001f) return 0;
    V2 q = city.airPt(p.a, p.d);
    float dist = std::sqrt((q.x - listener.x) * (q.x - listener.x) + (q.z - listener.z) * (q.z - listener.z) + (p.y - listener.y) * (p.y - listener.y));
    float range = 500.0f + 1900.0f * p.thrust;
    float k = std::clamp(1.0f - dist / range, 0.0f, 1.0f);
    pitch = 0.72f + 0.42f * p.thrust;
    return std::min(1.0f, k * k * (0.25f + 0.85f * p.thrust));
}

// ============================================================================ игрок на вокзале
const std::string& prompt() { return gPrompt; }

void update(const City& city, Shop& shop, const In& in) {
    gPrompt.clear();
    if (!city.hasAir) return;
    if (!gInit) { gInit = true; if (gFl.empty()) buildFlight(); populate(); }
    float t0 = gT;
    float dt = std::min(in.dt, 0.1f);
    step(dt);
    float a = 0, d = 0;
    city.airLocal(in.player.x, in.player.z, a, d);
    static float prevD = 0; static bool prevIn = false;
    const bool here = in.walk && std::fabs(a) < 60.0f && d > -6.0f && d < DB;       // игрок у вокзала или внутри
    const bool inside = in.walk && std::fabs(a) < HW && d > DF && d < DB;
    if (here) {                                            // объявления по громкой связи
        auto crossed = [&](float tm) { return t0 < tm && gT >= tm; };
        if (crossed(40.5f)) shop.notify("Объявление: совершил посадку рейс VG 100 из Москвы", 5.0f);
        if (crossed(T_BOARD0)) { shop.notify("Объявление: начинается посадка на рейс VG 101 в Москву, выход 2", 5.5f); snd::play(snd::BEEP, 0.35f); }
        if (crossed(T_BOARD1 - 40.0f)) shop.notify("Объявление: заканчивается посадка на рейс VG 101 в Москву, выход 2", 5.0f);
    }
    if (inside && prevIn && prevD < DP && d >= DP && a > SEC_A0 - 0.3f && a < SEC_A1 + 0.3f) {
        snd::play(snd::BEEP, 0.5f);
        shop.notify("Досмотр пройден. Зал ожидания, выходы на посадку 1–3", 4.0f);
    }
    prevD = d; prevIn = inside;
    if (!inside) return;
    struct Spot { float a, d, r; const char* text; int id; };
    static const Spot SPOTS[] = {
        {-4.5f, 12.3f, 1.7f, "справочная", 0}, {29.0f, 19.9f, 5.5f, "кофе в кафе «Взлёт», 180 ₽", 1}, {10.5f, 21.9f, 2.4f, "газета в дорогу, 60 ₽", 2},
        {-4.9f, 25.1f, 1.5f, "вода из автомата, 90 ₽", 3}, {-36.2f, 14.5f, 2.6f, "авиакасса: где купить билет", 4}, {33.9f, 31.2f, 2.6f, "сувенир в Duty Free, 450 ₽", 5},
        {GATE_A[1] - 0.2f, 34.6f, 1.5f, "выход 2: посадка на рейс", 6}, {GATE_A[0], 34.6f, 1.5f, "выход 1", 7}, {GATE_A[2], 34.6f, 1.5f, "выход 3", 7},
        {DESK_A[1], DESK_D - 1.1f, 1.4f, "стойка 2 · Исла-Дорада, рейс VG 205: билет туда и обратно, 37 000 ₽", 8},
        {DESK_A[2], DESK_D - 1.1f, 1.4f, "стойка 3 · Швейцария, рейс VG 401: билет туда и обратно, 46 000 ₽", 11},
        {DESK_A[3], DESK_D - 1.1f, 1.4f, "стойка 4 · Берлин, рейс VG 301: билет туда и обратно, 42 000 ₽", 9},
        {DESK_A[4], DESK_D - 1.1f, 1.4f, "стойка 5 · Чунцин, рейс VG 501: билет туда и обратно, 58 000 ₽", 10},
    };
    const Spot* sp = nullptr;
    for (const Spot& s : SPOTS) {
        float dd = s.id == 1 ? std::max(std::fabs(a - s.a) - 4.5f, 0.0f) + std::fabs(d - s.d) : std::hypot(a - s.a, d - s.d);
        if (dd < (s.id == 1 ? 1.2f : s.r)) { sp = &s; break; }
    }
    if (!sp) return;
    gPrompt = sp->text;
    if (!in.act) return;
    auto buy = [&](long long price, const char* ok) {
        if (shop.money < price) { shop.notify("Не хватает денег", 3.0f); snd::play(snd::WRONG, 0.5f); return; }
        shop.money -= price; snd::play(snd::COIN, 0.6f); shop.notify(ok, 4.0f);
    };
    switch (sp->id) {
    case 0: shop.notify(TextFormat("Справочная: %s", flightState(gT)), 6.0f); break;
    case 1: buy(180, "Американо в кафе «Взлёт»: −180 ₽"); break;
    case 2: buy(60, "Свежая газета: −60 ₽"); break;
    case 3: buy(90, "Бутылка воды из автомата: −90 ₽"); break;
    case 4: shop.notify(cq::hasFlight() ? "Авиакасса: билеты на международные рейсы оформляют прямо на стойках регистрации — 2 (Исла-Дорада), 3 (Швейцария), 4 (Берлин), 5 (Чунцин)"      // шаг 5.73: был Пекин
                                           : "Авиакасса: билеты на международные рейсы оформляют прямо на стойках регистрации — 2 (Исла-Дорада), 3 (Швейцария), 4 (Берлин), 5 (Пекин)", 8.0f); break;
    case 8: isl::deskSamara(shop); break;
    case 9: isl::deskBerlin(shop); break;
    case 10: isl::deskBeijing(shop); break;
    case 11: isl::deskSwiss(shop); break;
    case 5: buy(450, "Сувенирный магнит из Duty Free: −450 ₽"); break;
    case 6: if (isl::gateSamara(shop)) break;
            shop.notify(gT >= T_BOARD0 && gT < T_BOARD1 ? "Сотрудница: «Ваш посадочный талон, пожалуйста». Билета у вас нет" : TextFormat("Выход 2: %s", flightState(gT)), 5.0f); break;
    default: shop.notify("Выход закрыт: посадка на этот рейс ещё не объявлена", 4.0f); break;
    }
}

std::string info() {
    int n[11] = {};
    for (auto& p : gPax) n[std::clamp(p->st, 0, 10)]++;
    Pose p = flightAt(gT);
    return TextFormat("t=%.0f plane(a=%.0f d=%.0f y=%.0f on=%d) pax=%d [toCk %d qCk %d toSec %d qSec %d toSeat %d sit %d toGate %d qGate %d board %d arr %d] boarded=%d left=%d",
                      gT, p.a, p.d, p.y, (int)p.on, (int)gPax.size(), n[0], n[1], n[2], n[3], n[4], n[5], n[6], n[7], n[8], n[9], gBoarded, gLeft);
}

void debugPhase(float t) { gT = std::fmod(std::max(0.0f, t), CYCLE); if (gFl.empty()) buildFlight(); gInit = true; populate(); }

// автотест: вход только через двери, стены и мебель не пропускают, лётное поле закрыто, а пассажиры за два рейса
// проходят весь путь (регистрация - досмотр - кресло - выход на посадку; прилетевшие - в город) и не ходят сквозь стены
bool selfTest(const City& city) {
    if (!city.hasAir) { printf("AIRTEST no airport\n"); return false; }
    int bad = 0;
    auto W = [&](float a, float d) { V2 q = city.airPt(a, d); return !city.blocked(q.x, q.z, 0.3f); };
    auto expect = [&](bool v, bool want, const char* what) { if (v != want) { bad++; printf("AIRTEST bad: %s\n", what); } };
    expect(W(-DOOR_A, DF + 0.2f), true, "левая дверь"); expect(W(DOOR_A, DF + 0.2f), true, "правая дверь");
    expect(W(0, DF + 0.2f), false, "витраж между дверями"); expect(W(-30, DF + 0.2f), false, "витраж слева");
    expect(W(0, 8.0f), true, "площадь"); expect(W(DOOR_A, 17.5f), true, "общий зал"); expect(W(-20, 24.0f), false, "за стойками регистрации");
    expect(W(SEC_A, DP), true, "рамка досмотра"); expect(W(-3.0f, DP), false, "перегородка"); expect(W(-8.0f, DP), true, "дверь выхода в город");
    expect(W(SEC_A, COR), true, "зал ожидания"); expect(W(CLUSTER_A[1], 29.6f), false, "кресла"); expect(W(0, GLA), true, "проход у стекла");
    expect(W(0, DB + 0.3f), false, "выход на перрон"); expect(W(0, 60.0f), false, "перрон"); expect(W(-80.0f, 60.0f), false, "перрон слева");
    expect(W(150.0f, 90.0f), false, "рулёжная дорожка"); expect(W(-60.0f, 14.0f), true, "стоянка машин"); expect(W(70.0f, 20.0f), true, "газон справа");
    // игрок идёт с улицы через дверь, зал и рамку до стекла зала ожидания
    {
        V2 q = city.airPt(DOOR_A, 2.0f); float x = q.x, z = q.z; int stuck = 0;
        const V2 way[] = {{DOOR_A, 12.5f}, {DOOR_A, AISLE}, {SEC_A, AISLE}, {SEC_A, COR}, {-3.0f, COR}, {-3.0f, GLA}, {GATE_A[1] - 0.2f, GLA + 0.6f}};
        for (V2 w : way) {
            V2 tg = city.airPt(w.x, w.z);
            for (int i = 0; i < 4000; i++) {
                float dx = tg.x - x, dz = tg.z - z, l = std::hypot(dx, dz);
                if (l < 0.08f) break;
                float nx = x + dx / l * 0.05f, nz = z + dz / l * 0.05f;
                if (city.blocked(nx, nz, 0.3f)) { stuck++; break; }
                x = nx; z = nz;
            }
        }
        float a, d; city.airLocal(x, z, a, d);
        expect(stuck == 0 && d > GLA, true, "путь игрока от улицы до выхода 2");
        printf("AIRTEST player walk: stuck=%d end a=%.1f d=%.1f\n", stuck, a, d);
    }
    gTestMode = true; gOff = 0; gBoarded = 0; gLeft = 0;
    debugPhase(120.0f);
    int maxPax = 0;
    for (int i = 0; i < (int)(CYCLE * 2.0f / 0.1f); i++) { step(0.1f); maxPax = std::max(maxPax, (int)gPax.size()); }
    gTestMode = false;
    printf("AIRTEST %s\n", info().c_str());
    bool ok = bad == 0 && gOff == 0 && gBoarded >= 30 && gLeft >= 40;
    printf("AIRTEST walls bad=%d offpath=%d boarded=%d left=%d maxpax=%d workers=%d %s\n", bad, gOff, gBoarded, gLeft, maxPax,
           (int)(sizeof(WORKERS) / sizeof(WORKERS[0]) + sizeof(WALKERS) / sizeof(WALKERS[0])), ok ? "PASS" : "FAIL");
    debugPhase(180.0f);
    return ok;
}

}  // namespace air
