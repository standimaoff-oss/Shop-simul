// ShopSim, шаг 5.30: Берлин - загрузка карты квартала, проходимость, прохожие и машины, поездка в аэропорт
#include "curbs.h"
#include "snow.h"
#include "berlin.h"
#include "models.h"
#include "perf.h"
#include "plat.h"
#include "shop.h"
#include "snd.h"
#include "traffic.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace ber {

// три помещения под магазин. Стоят на участках, которые на карте отмечены как стройплощадки и пустыри, и на бульваре.
const ShopDef SHOPS[NSHOP] = {
    {-166.0f, 113.5f, -1.5708f, 5.5f, 3.5f, 3.2f, "pavilion", "Павильон у Рейхстага", "Berlin, Scheidemannstraße 1", 214000, 15400000LL, 97, 1.75f},
    {429.6f, 214.9f, 1.4640f, 2.4f, 1.7f, 2.8f, "kiosk", "Киоск на Унтер-ден-Линден", "Berlin, Unter den Linden, Mittelpromenade", 76000, 4900000LL, 94, 1.60f},
    {398.6f, 452.3f, 2.8350f, 9.0f, 6.0f, 4.0f, "store", "Магазин на Вильгельмштрассе", "Berlin, Wilhelmstraße 70", 468000, 47500000LL, 90, 1.55f},
};

static Layout gL;
static std::string gPrompt;
static int gFly = 0;

// ---------------------------------------------------------------- карта проходимости: клетка 25 см
static const float RES = 0.25f;
static float gX0 = 0, gZ0 = 0;
static int gW = 0, gH = 0;
static std::vector<unsigned char> gBits;
static inline bool cellGet(int i, int j) { if (i < 0 || j < 0 || i >= gW || j >= gH) return true; size_t k = (size_t)j * gW + i; return gBits[k >> 3] >> (k & 7) & 1; }
static inline void cellSet(int i, int j, bool v) {
    if (i < 0 || j < 0 || i >= gW || j >= gH) return;
    size_t k = (size_t)j * gW + i;
    if (v) gBits[k >> 3] |= (unsigned char)(1u << (k & 7)); else gBits[k >> 3] &= (unsigned char)~(1u << (k & 7));
}
// закраска многоугольника с дырами по строкам (правило чёт-нечет); fn(i0, i1, j) получает отрезок клеток
template <class F> static void scan(const std::vector<std::vector<V2>>& rings, float x0, float z0, float res, int W, int H, F fn) {
    float zmin = 1e9f, zmax = -1e9f;
    for (const auto& r : rings) for (V2 p : r) { zmin = std::min(zmin, p.z); zmax = std::max(zmax, p.z); }
    int j0 = std::max(0, (int)std::floor((zmin - z0) / res)), j1 = std::min(H - 1, (int)std::floor((zmax - z0) / res));
    std::vector<float> xs;
    for (int j = j0; j <= j1; j++) {
        float z = z0 + (j + 0.5f) * res;
        xs.clear();
        for (const auto& r : rings) {
            size_t n = r.size();
            for (size_t i = 0; i < n; i++) {
                V2 a = r[i], b = r[(i + 1) % n];
                if ((a.z > z) != (b.z > z)) xs.push_back(a.x + (b.x - a.x) * (z - a.z) / (b.z - a.z));
            }
        }
        std::sort(xs.begin(), xs.end());
        for (size_t k = 0; k + 1 < xs.size(); k += 2) {
            int i0 = std::max(0, (int)std::ceil((xs[k] - x0) / res - 0.5f)), i1 = std::min(W - 1, (int)std::floor((xs[k + 1] - x0) / res - 0.5f));
            if (i1 >= i0) fn(i0, i1, j);
        }
    }
}
static std::vector<V2> boxRing(const Box& b, float grow = 0) {
    float c = std::cos(b.ang), s = std::sin(b.ang), f = b.hf + grow, r = b.hr + grow;
    return {{b.x + c * f - s * r, b.z + s * f + c * r}, {b.x - c * f - s * r, b.z - s * f + c * r}, {b.x - c * f + s * r, b.z - s * f - c * r}, {b.x + c * f + s * r, b.z + s * f - c * r}};
}
static std::vector<V2> circleRing(float x, float z, float r, int n = 10) {
    std::vector<V2> p;
    for (int i = 0; i < n; i++) p.push_back({x + std::cos(i * 6.2831853f / n) * r, z + std::sin(i * 6.2831853f / n) * r});
    return p;
}
static void thick(const std::vector<V2>& p, float hw, std::vector<std::vector<std::vector<V2>>>& out) {
    for (size_t i = 0; i + 1 < p.size(); i++) {
        float dx = p[i + 1].x - p[i].x, dz = p[i + 1].z - p[i].z, l = std::hypot(dx, dz);
        if (l < 1e-3f) continue;
        Box b{(p[i].x + p[i + 1].x) * 0.5f, (p[i].z + p[i + 1].z) * 0.5f, std::atan2(dz, dx), l * 0.5f + hw * 0.5f, hw};
        out.push_back({boxRing(b)});
    }
}
static void solid(const std::vector<std::vector<V2>>& rings, bool v = true) {
    scan(rings, gX0, gZ0, RES, gW, gH, [&](int i0, int i1, int j) { for (int i = i0; i <= i1; i++) cellSet(i, j, v); });
}

// оси Бранденбургских ворот: t - вдоль проезда (на восток, к Парижской площади), s - поперёк (на юг)
static V2 gatePt(float t, float s) {
    const Box& g = gL.gate;
    float c = std::cos(g.ang), sn = std::sin(g.ang);
    return {g.x + c * t - sn * s, g.z + sn * t + c * s};
}
V2 gatePoint(float t, float s) { return gatePt(t, s); }
V2 sovietPoint(float f, float r) { const Box& m = gL.soviet; float c = std::cos(m.ang), s = std::sin(m.ang); return {m.x + c * f - s * r, m.z + s * f + c * r}; }
// мемориал: вогнутая колоннада из шести пилонов, в середине высокий пилон с бронзовым солдатом; у входа два танка и две гаубицы
std::vector<SovPart> sovietParts() {
    std::vector<SovPart> v;
    v.push_back({-8.0f, 0.0f, 2.2f, 2.2f, 12.0f, 1});
    for (float sg : {-1.0f, 1.0f}) for (int k = 1; k <= 3; k++) { float r = sg * k * 9.0f; v.push_back({-8.0f + 15.0f * (r / 27.0f) * (r / 27.0f), r, 1.2f, 1.2f, 7.5f, 0}); }
    for (float sg : {-1.0f, 1.0f}) { v.push_back({24.0f, sg * 26.0f, 3.4f, 1.6f, 2.6f, 2}); v.push_back({24.0f, sg * 16.0f, 2.6f, 1.3f, 2.0f, 3}); }
    return v;
}
std::vector<Box> gateSolids() {
    std::vector<Box> v;
    const Box& g = gL.gate;
    for (float sg : {-1.0f, 1.0f}) {
        for (float c : {3.7f, 9.25f, 14.8f}) { V2 p = gatePt(0, sg * c); v.push_back({p.x, p.z, g.ang, 5.5f, 0.875f}); }      // стены между проездами
        V2 p = gatePt(7.5f, sg * 25.2f); v.push_back({p.x, p.z, g.ang, 12.5f, 6.0f});                                         // караульня и её зал
    }
    return v;
}

static void buildRaster() {
    Layout& L = gL;
    gX0 = L.px0 - 20.0f; gZ0 = L.pz0 - 20.0f;
    gW = (int)((L.px1 - L.px0 + 40.0f) / RES); gH = (int)((L.pz1 - L.pz0 + 40.0f) / RES);
    gBits.assign(((size_t)gW * gH + 7) / 8, 0);
    // вода, потом мосты поверх
    for (const Area& a : L.areas) if (a.kind == 2) solid(a.rings);
    for (const Area& a : L.areas) if (a.kind == 6) solid(a.rings, false);
    { std::vector<std::vector<std::vector<V2>>> q;
      for (const Road& r : L.roads) if (r.bridge) thick(r.pts, r.w * 0.5f + 1.2f, q);
      for (auto& rg : q) solid(rg, false); }
    for (const Bld& b : L.blds) if (b.minh < 2.5f) solid(b.rings);
    for (const Box& s : L.steles) solid({boxRing(s, -0.12f)});      // между стелами ходят: зазор 95 см
    for (const Box& s : gateSolids()) solid({boxRing(s)});
    for (const Pt& p : L.parked) { Box b{p.x, p.z, p.a, 2.2f, 0.95f}; solid({boxRing(b)}); }
    { Box rs = L.reichstag; rs.hr += 0.0f; (void)rs;                      // лестница и пандусы главного входа (запад)
      float c = std::cos(L.reichstag.ang), s = std::sin(L.reichstag.ang);
      Box st{L.reichstag.x + s * (L.reichstag.hr + 6.0f), L.reichstag.z - c * (L.reichstag.hr + 6.0f), L.reichstag.ang, 23.0f, 7.0f};
      solid({boxRing(st)}); }
    for (const SovPart& q : sovietParts()) { V2 p = sovietPoint(q.f, q.r); Box b{p.x, p.z, L.soviet.ang, q.hf + 0.3f, q.hr + 0.3f}; solid({boxRing(b)}); }
    std::vector<std::vector<std::vector<V2>>> q;
    for (const Line& l : L.lines) thick(l.pts, l.kind == 0 ? 0.45f : 0.18f, q);
    for (auto& rg : q) solid(rg);
    for (const Pt& p : L.trees) solid({circleRing(p.x, p.z, 0.32f, 8)});
    for (const Pt& p : L.lamps) if (p.k == 0) solid({circleRing(p.x, p.z, 0.16f, 6)});
    for (const Pt& p : L.bins) solid({circleRing(p.x, p.z, 0.26f, 6)});
    for (const Pt& p : L.bollards) solid({circleRing(p.x, p.z, p.k ? 0.4f : 0.16f, 6)});
    for (const Pt& p : L.flags) solid({circleRing(p.x, p.z, 0.16f, 6)});
    for (const Pt& p : L.signals) solid({circleRing(p.x, p.z, 0.16f, 6)});
    for (const Pt& p : L.posts) solid({circleRing(p.x, p.z, 0.3f, 6)});
    for (const Pt& p : L.info) solid({circleRing(p.x, p.z, 0.3f, 6)});
    for (const Pt& p : L.benches) { Box b{p.x, p.z, p.a, 0.9f, 0.3f}; solid({boxRing(b)}); }
    for (const Label& u : L.subway) { Box b{u.x, u.z, 0, 0.5f, 0.5f}; solid({boxRing(b)}); }
    // край: полоса шириной 20 м за игровой зоной закрыта
    for (int j = 0; j < gH; j++) for (int i = 0; i < gW; i++) {
        float x = gX0 + (i + 0.5f) * RES, z = gZ0 + (j + 0.5f) * RES;
        if (x < L.px0 || x > L.px1 || z < L.pz0 || z > L.pz1) cellSet(i, j, true);
    }
}
static bool cellAt(float x, float z) { return cellGet((int)std::floor((x - gX0) / RES), (int)std::floor((z - gZ0) / RES)); }
#include "streets.inc"
bool blocked(float wx, float wz, float r) {
    if (!gL.ok) return true;
    float x = wx - BX, z = wz - BZ;
    if (cellAt(x, z)) return true;
    for (int k = 0; k < 8; k++) { float a = k * 0.7853982f; if (cellAt(x + std::cos(a) * r, z + std::sin(a) * r)) return true; }
    return false;
}
bool onWater(float x, float z) {
    for (const Area& a : gL.areas) {
        if (a.kind != 2) continue;
        bool in = false;
        for (const auto& r : a.rings) { size_t n = r.size(); for (size_t i = 0; i < n; i++) { V2 p = r[i], q = r[(i + 1) % n]; if ((p.z > z) != (q.z > z) && x < p.x + (q.x - p.x) * (z - p.z) / (q.z - p.z)) in = !in; } }
        if (in) return true;
    }
    return false;
}

// ---------------------------------------------------------------- чтение berlin.txt
static std::vector<std::vector<V2>> readRings(std::istringstream& ss, int n) {
    std::vector<std::vector<V2>> rs;
    for (int i = 0; i < n; i++) { int m = 0; ss >> m; std::vector<V2> r((size_t)std::max(0, m)); for (V2& p : r) ss >> p.x >> p.z; rs.push_back(std::move(r)); }
    return rs;
}
static std::string rest(std::istringstream& ss) { std::string s; std::getline(ss, s); size_t a = s.find_first_not_of(' '); return a == std::string::npos ? "" : s.substr(a); }
static bool nearShop(float x, float z, float m) {
    for (const ShopDef& s : SHOPS) {
        float c = std::cos(s.ang), sn = std::sin(s.ang), dx = x - s.x, dz = z - s.z;
        float f = dx * c + dz * sn, r = -dx * sn + dz * c;
        if (f > -s.hd - m && f < s.hd + m + 4.0f && std::fabs(r) < s.hw + m) return true;
    }
    return false;
}
bool load(const std::string& assets) {
    Layout& L = gL;
    std::string fileText;
    if (!plat::readText((assets + "berlin.txt").c_str(), fileText)) return false;      // на телефоне файл лежит внутри APK
    std::istringstream f(fileText);
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        std::string t; ss >> t;
        if (t == "PLAY") ss >> L.px0 >> L.pz0 >> L.px1 >> L.pz1;
        else if (t == "B") {
            Bld b; int n = 0; ss >> b.special >> b.style >> b.h >> b.minh >> b.levels >> b.seed >> n; b.rings = readRings(ss, n);
            if (b.rings.empty() || b.rings[0].size() < 3) continue;
            b.minx = b.minz = 1e9f; b.maxx = b.maxz = -1e9f;
            for (V2 p : b.rings[0]) { b.minx = std::min(b.minx, p.x); b.maxx = std::max(b.maxx, p.x); b.minz = std::min(b.minz, p.z); b.maxz = std::max(b.maxz, p.z); }
            L.blds.push_back(std::move(b));
        } else if (t == "BN") { Label l; ss >> l.x >> l.z; l.text = rest(ss); l.cls = 1; L.labels.push_back(l); }
        else if (t == "R") {
            Road r; int n = 0; ss >> r.kind >> r.w >> r.lanes >> r.oneway >> r.bridge >> r.surf >> r.steps >> r.a >> r.b >> n;
            r.pts.resize((size_t)std::max(0, n)); for (V2& p : r.pts) ss >> p.x >> p.z;
            for (size_t i = 0; i + 1 < r.pts.size(); i++) r.len += std::hypot(r.pts[i + 1].x - r.pts[i].x, r.pts[i + 1].z - r.pts[i].z);
            if (r.pts.size() >= 2 && r.len > 0.05f) L.roads.push_back(std::move(r));
        } else if (t == "RN") { Label l; ss >> l.x >> l.z; l.text = rest(ss); l.cls = 0; L.labels.push_back(l); }
        else if (t == "GRID") ss >> L.gx0 >> L.gz0 >> L.gs >> L.gnx >> L.gnz;
        else if (t == "GT") { GTile g; int n = 0; ss >> g.ix >> g.iz >> n; L.gtiles.push_back(g); }
        else if (t == "GP") { int n = 0; ss >> n; if (!L.gtiles.empty()) L.gtiles.back().parts.push_back(readRings(ss, n)); }
        else if (t == "A") { Area a; int n = 0; ss >> a.kind >> a.surf >> n; a.rings = readRings(ss, n); if (!a.rings.empty() && a.rings[0].size() >= 3) L.areas.push_back(std::move(a)); }
        else if (t == "G") { Line l; int n = 0; ss >> l.kind >> l.h >> n; l.pts.resize((size_t)std::max(0, n)); for (V2& p : l.pts) ss >> p.x >> p.z; L.lines.push_back(std::move(l)); }
        else if (t == "RL") { Line l; int n = 0; ss >> n; l.pts.resize((size_t)std::max(0, n)); for (V2& p : l.pts) ss >> p.x >> p.z; L.rails.push_back(std::move(l)); }
        else if (t == "LM") { std::string nm; Box b; ss >> nm >> b.x >> b.z >> b.ang >> b.hf >> b.hr; if (nm == "reichstag") L.reichstag = b; else if (nm == "gate") L.gate = b; }
        else if (t == "PK") { Pt p; ss >> p.x >> p.z >> p.a; p.k = (int)L.parked.size(); if ((p.k * 7 + 3) % 10 < 7) L.parked.push_back(p); }      // занято семь мест из десяти
        else if (t == "Y") { Box b; ss >> b.x >> b.z >> b.ang >> b.hf >> b.hr; L.steles.push_back(b); }
        else if (t == "T") { Pt p; ss >> p.x >> p.z >> p.k >> p.a; if (!nearShop(p.x, p.z, 2.0f)) L.trees.push_back(p); }
        else if (t == "L") { Pt p; ss >> p.x >> p.z >> p.k; if (!nearShop(p.x, p.z, 1.0f)) L.lamps.push_back(p); }
        else if (t == "E") { Pt p; float deg = -1; ss >> p.x >> p.z >> deg; p.k = deg >= 0 ? 1 : 0; p.a = deg >= 0 ? (deg - 90.0f) * 0.01745329f : 0.0f; if (!nearShop(p.x, p.z, 1.0f)) L.benches.push_back(p); }
        else if (t == "W") { Pt p; ss >> p.x >> p.z; if (!nearShop(p.x, p.z, 1.0f)) L.bins.push_back(p); }
        else if (t == "K") { Pt p; ss >> p.x >> p.z >> p.k; if (!nearShop(p.x, p.z, 1.0f)) L.bollards.push_back(p); }
        else if (t == "F") { Pt p; ss >> p.x >> p.z >> p.k; L.flags.push_back(p); }
        else if (t == "S") { Pt p; ss >> p.x >> p.z; L.signals.push_back(p); }
        else if (t == "X") { Pt p; float dx = 1, dz = 0, w = 6; ss >> p.x >> p.z >> dx >> dz >> w >> p.k; p.a = std::atan2(dz, dx); p.k = (int)(w * 10.0f) * 2 + (p.k ? 1 : 0); L.crossings.push_back(p); }
        else if (t == "U") { Label l; ss >> l.x >> l.z; l.text = rest(ss); l.cls = 2; L.subway.push_back(l); }
        else if (t == "Q") { Label l; ss >> l.x >> l.z; l.text = rest(ss); l.cls = 2; L.stops.push_back(l); }
        else if (t == "M") { Pt p; ss >> p.k >> p.x >> p.z; std::string nm = rest(ss); if (p.k == 0) L.fountains.push_back(p); else L.memorials.push_back(p);
                             if (p.k == 2 && nm != "-" && nm.size() < 60) L.labels.push_back({p.x, p.z, nm, 2}); }
        else if (t == "I") { Pt p; ss >> p.x >> p.z; L.info.push_back(p); }
        else if (t == "V") { Pt p; ss >> p.x >> p.z; L.bikes.push_back(p); }
        else if (t == "PB" || t == "C") { Pt p; ss >> p.x >> p.z; p.k = t == "C"; L.posts.push_back(p); }
        else if (t == "P") { Label l; int k = 0; ss >> k >> l.x >> l.z; l.text = rest(ss); l.cls = k == 0 ? 3 : 2; L.labels.push_back(l); }
    }
    if (L.blds.empty() || L.roads.empty()) return false;
    // здания у участков под магазины не трогаем; скамейки без направления поворачиваем к ближайшей дорожке
    for (Pt& b : L.benches) {
        if (b.k) continue;
        float best = 1e9f; V2 dir{1, 0}, to{0, 0};
        for (const Road& r : L.roads) {
            if (r.kind < 4 || r.kind == 8) continue;
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                V2 p = r.pts[i], q = r.pts[i + 1];
                float dx = q.x - p.x, dz = q.z - p.z, l2 = dx * dx + dz * dz; if (l2 < 1e-4f) continue;
                float tt = std::clamp(((b.x - p.x) * dx + (b.z - p.z) * dz) / l2, 0.0f, 1.0f), cx = p.x + dx * tt, cz = p.z + dz * tt, d = std::hypot(b.x - cx, b.z - cz);
                if (d < best) { best = d; dir = {dx, dz}; to = {cx - b.x, cz - b.z}; }
            }
        }
        b.a = std::atan2(dir.z, dir.x);
        if (best < 30.0f && (-std::sin(b.a) * to.x + std::cos(b.a) * to.z) < 0) b.a += 3.14159265f;       // лицом к дорожке
    }
    L.soviet = {-289.0f, 222.0f, 1.5708f, 30.0f, 40.0f};
    for (Bld& b : L.blds) if (std::hypot((b.minx + b.maxx) * 0.5f - L.soviet.x, (b.minz + b.maxz) * 0.5f - L.soviet.z) < 30.0f) b.special = 2;      // колоннаду мемориала строим сами
    L.gate.ang += 1.5707963f;                // в данных - длинная ось (поперёк проезда); нужна ось проезда, на восток
    while (L.gate.ang > 1.5708f) L.gate.ang -= 3.14159265f;
    while (L.gate.ang < -1.5708f) L.gate.ang += 3.14159265f;
    // станция: вход S+U Brandenburger Tor на бульваре
    L.station = {409.4f, 223.7f};
    float bd = 1e9f;
    for (const Label& u : L.subway) { float d = std::hypot(u.x - 409.4f, u.z - 223.7f); if (d < bd) { bd = d; L.station = {u.x, u.z}; } }
    L.labels.push_back({L.gate.x, L.gate.z, "Brandenburger Tor", 1});
    L.labels.push_back({L.station.x, L.station.z + 6.0f, "S+U Brandenburger Tor — в аэропорт", 2});
    for (const ShopDef& s : SHOPS) { (void)s; }
    L.ok = true;
    streetsPre(L);           // шаг 5.34: дорожки и уличная мелочь - прочь с проезжей части
    buildRaster();
    streetsPost(L);          // и тротуары вдоль улиц, где их нет на карте
    // точка прибытия: ближайшее свободное место на дорожке у входа на станцию (не на лестнице и не за её ограждением)
    { V2 best = L.station; float bd2 = 1e9f;
      for (const Road& r : L.roads) {
          if ((r.kind != 4 && r.kind != 5) || r.steps) continue;
          for (size_t i = 0; i + 1 < r.pts.size(); i++) {
              V2 p = r.pts[i], q = r.pts[i + 1]; float len = std::hypot(q.x - p.x, q.z - p.z);
              for (float t = 0; t <= len; t += 0.8f) { float x = p.x + (q.x - p.x) * t / std::max(len, 0.01f), z = p.z + (q.z - p.z) * t / std::max(len, 0.01f), d = std::hypot(x - L.station.x, z - L.station.z);
                  if (d > 3.0f && d < bd2 && !blocked(BX + x, BZ + z, 0.7f)) { bd2 = d; best = {x, z}; } }
          }
      }
      L.station = best; L.stationYaw = std::atan2(L.gate.x - best.x, -(L.gate.z - best.z)); }
    // ---- шаг 5.31: то, что ставится по свободным местам уже готовой карты проходимости
    auto freeNear = [&](float x, float z, float rmin, float rmax, float clear, V2& out) {
        for (float rr = rmin; rr <= rmax; rr += 0.7f) for (int k = 0; k < 16; k++) { float a = k * 0.3927f + rr, qx = x + std::cos(a) * rr, qz = z + std::sin(a) * rr;
            if (qx > L.px0 + 3 && qx < L.px1 - 3 && qz > L.pz0 + 3 && qz < L.pz1 - 3 && !blocked(BX + qx, BZ + qz, clear)) { out = {qx, qz}; return true; } }
        return false;
    };
    L.exits.push_back(L.station);
    for (const Label& u : L.subway) if (u.text.find("Bundestag") != std::string::npos) { V2 q; if (freeNear(u.x, u.z, 2.2f, 9.0f, 0.7f, q)) L.exits.push_back(q); }
    for (const Label& u : L.stops) if (u.text.find("Reichstag") != std::string::npos) { V2 q; if (freeNear(u.x, u.z, 1.5f, 8.0f, 0.7f, q)) L.exits.push_back(q); }
    { int moved = 0; for (size_t e = 1; e < L.exits.size(); e++) moved += snapToSidewalk(L, L.exits[e], 40.0f); printf("BERLIN exits on sidewalks: %d of %d\n", moved, (int)L.exits.size() - 1); }
    for (const Area& a : L.areas) {            // чаши фонтанов
        if (a.kind != 2 || a.surf == 9 || a.rings[0].size() < 8) continue;
        float cx = 0, cz = 0, r = 0; for (V2 p : a.rings[0]) { cx += p.x; cz += p.z; } cx /= a.rings[0].size(); cz /= a.rings[0].size();
        for (V2 p : a.rings[0]) r = std::max(r, std::hypot(p.x - cx, p.z - cz));
        if (r < 9.0f) L.basins.push_back({cx, cz, r, 0});
    }
    {   // фургоны с едой у главных мест
        const float WANT[6][2] = {{-108.0f, 76.0f}, {58.0f, 270.0f}, {-250.0f, 268.0f}, {258.0f, 452.0f}, {352.0f, 226.0f}, {-40.0f, -96.0f}};
        for (auto& w : WANT) { V2 q; if (!freeNear(w[0], w[1], 0.0f, 16.0f, 3.4f, q)) continue;
            Pt t{q.x, q.z, 0.0f, (int)L.trucks.size()}; L.trucks.push_back(t); Box b{q.x, q.z, 1.5708f, 3.1f, 1.7f}; solid({boxRing(b)}); }
    }
    for (const Label& l : L.labels) {          // столики у кафе и ресторанов
        if (l.cls != 3 || L.terraces.size() >= 44 || l.x < L.px0 + 6 || l.x > L.px1 - 6 || l.z < L.pz0 + 6 || l.z > L.pz1 - 6) continue;
        V2 q; if (!freeNear(l.x, l.z, 1.0f, 14.0f, 2.2f, q)) continue;
        bool close = false; for (const Pt& t : L.terraces) if (std::hypot(t.x - q.x, t.z - q.z) < 5.0f) close = true;
        if (close) continue;
        L.terraces.push_back({q.x, q.z, (float)((int)L.terraces.size() % 4) * 0.7854f, (int)L.terraces.size()});
        for (float e : {-1.2f, 1.2f}) solid({circleRing(q.x + std::cos(L.terraces.back().a) * e, q.z + std::sin(L.terraces.back().a) * e, 0.62f, 8)});
    }
    for (const Area& a : L.areas) {            // стоянки: машины рядами
        if (a.kind != 4 || L.parked.size() > 230) continue;
        const std::vector<V2>& r = a.rings[0];
        float bl = 0, ang = 0;
        for (size_t i = 0; i < r.size(); i++) { V2 p = r[i], q = r[(i + 1) % r.size()]; float l = std::hypot(q.x - p.x, q.z - p.z); if (l > bl) { bl = l; ang = std::atan2(q.z - p.z, q.x - p.x); } }
        if (bl < 9.0f) continue;
        float c = std::cos(ang), sn = std::sin(ang), f0 = 1e9f, f1 = -1e9f, r0 = 1e9f, r1 = -1e9f;
        for (V2 p : r) { float f = p.x * c + p.z * sn, rr = -p.x * sn + p.z * c; f0 = std::min(f0, f); f1 = std::max(f1, f); r0 = std::min(r0, rr); r1 = std::max(r1, rr); }
        auto in = [&](float x, float z) { bool ins = false; size_t n = r.size(); for (size_t i = 0; i < n; i++) { V2 p = r[i], q = r[(i + 1) % n]; if ((p.z > z) != (q.z > z) && x < p.x + (q.x - p.x) * (z - p.z) / (q.z - p.z)) ins = !ins; } return ins; };
        int k = 0;
        for (float rr = r0 + 2.8f; rr < r1 - 2.6f; rr += 11.5f) for (int row = 0; row < 2; row++) for (float f = f0 + 1.6f; f < f1 - 1.4f; f += 2.7f, k++) {
            float lr = rr + row * 5.3f; if (lr > r1 - 2.6f) continue;
            float x = f * c - lr * sn, z = f * sn + lr * c;
            if ((k * 7 + (int)L.parked.size()) % 10 >= 6) continue;
            Box b{x, z, ang + 1.5708f, 2.3f, 1.0f};
            bool ok = x > L.px0 - 15 && x < L.px1 + 15 && z > L.pz0 - 15 && z < L.pz1 + 15;
            for (V2 q : boxRing(b)) ok = ok && in(q.x, q.z) && !cellAt(q.x, q.z);
            if (!ok) continue;
            L.parked.push_back({x, z, ang + 1.5708f, (int)L.parked.size()});
            solid({boxRing(b)});
        }
    }
    printf("BERLIN: buildings %d, roads %d, areas %d, trees %d, lamps %d, benches %d, steles %d, labels %d, grid %dx%d\n", (int)L.blds.size(), (int)L.roads.size(), (int)L.areas.size(),
           (int)L.trees.size(), (int)L.lamps.size(), (int)L.benches.size(), (int)L.steles.size(), (int)L.labels.size(), gW, gH);
    return true;
}
const Layout& layout() { return gL; }
V2 nearestExit(float wx, float wz, float& dist) {
    V2 best = gL.station; dist = 1e9f;
    for (V2 e : gL.exits) { float d = std::hypot(BX + e.x - wx, BZ + e.z - wz); if (d < dist) { dist = d; best = e; } }
    return {BX + best.x, BZ + best.z};
}
V2 arrival(float& yaw) { yaw = gL.stationYaw; return {BX + gL.station.x, BZ + gL.station.z}; }
int takeFly() { int f = gFly; gFly = 0; return f; }
const std::string& prompt() { return gPrompt; }


// шаг 5.33: карта травы - газоны и лес без дорожек, площадей, домов и воды (клетка 1 м)
static void buildLawn() {
    const Layout& L = gL;
    const float x0 = L.px0 - 170.0f, z0 = L.pz0 - 170.0f;
    const int w = (int)(L.px1 - L.px0 + 340.0f), h = (int)(L.pz1 - L.pz0 + 340.0f);
    std::vector<unsigned char> c((size_t)w * h, 0);
    auto fill = [&](const std::vector<std::vector<V2>>& rings, unsigned char v) { scan(rings, x0, z0, 1.0f, w, h, [&](int i0, int i1, int j) { for (int i = i0; i <= i1; i++) c[(size_t)j * w + i] = v; }); };
    for (const Area& a : L.areas) if (a.kind == 0 || a.kind == 1) fill(a.rings, 1);
    for (const Area& a : L.areas) if (a.kind >= 2) fill(a.rings, 0);
    for (const Road& r : L.roads) {
        std::vector<std::vector<std::vector<V2>>> q;
        thick(r.pts, r.w * 0.5f + (r.kind <= 3 ? 2.6f : 0.7f), q);
        for (auto& rg : q) fill(rg, 0);
    }
    for (const Bld& b : L.blds) {
        fill(b.rings, 0);
        if (!b.rings.empty()) { std::vector<std::vector<std::vector<V2>>> q; std::vector<V2> loop = b.rings[0]; loop.push_back(loop[0]); thick(loop, 1.3f, q); for (auto& rg : q) fill(rg, 0); }
    }
    { std::vector<std::vector<std::vector<V2>>> q; for (const Line& l : L.lines) thick(l.pts, 0.9f, q); for (auto& rg : q) fill(rg, 0); }
    for (const Pt& p : L.benches) fill({circleRing(p.x, p.z, 1.6f, 8)}, 0);
    for (const Pt& p : L.basins) fill({circleRing(p.x, p.z, p.a + 1.5f, 12)}, 0);
    for (const Pt& p : L.fountains) fill({circleRing(p.x, p.z, 3.0f, 10)}, 0);
    int n = 0; for (unsigned char v : c) n += v;
    printf("%s grass cells=%d\n", "BERLIN", n);
    mdl::grassZoneMap(BX + x0, BZ + z0, w, h, 0, std::move(c));
}
// ---------------------------------------------------------------- деревья, фонари, скамейки, урны - готовыми моделями
void addModels() {
    const Layout& L = gL;
    if (!L.ok) return;
    buildLawn();
    // шаг 5.87: мощёный подход к западному входу Рейхстага - модель из Blender (tools/ber/make_ber_forecourt.py), оси фрейма Рейхстага
    mdl::add("ber_forecourt", BX + L.reichstag.x, BZ + L.reichstag.z, L.reichstag.ang, 1.0f);
    static const char* TREE[6] = {"tree_b", "tree_e", "tree_b", "tree_e", "tree_c", "tree_a"};      // липа, клён, дуб и бук (как липа), платан (как клён), прочие, берёза
    uint32_t k = 0;
    for (const Pt& p : L.trees) {
        RNG rng(++k * 2654435761u);
        const char* nm = TREE[std::clamp(p.k, 0, 5)];
        if (!mdl::has(nm)) nm = "tree_a";
        if (!mdl::has(nm)) break;
        mdl::add(nm, BX + p.x, BZ + p.z, rng.range(0, 6.28f), p.a * rng.range(0.95f, 1.25f), rng.range(0.95f, 1.2f));
    }
    // лес Тиргартена: деревья внутри лесных участков, которых нет на карте поштучно (сетка 11 м со сдвигом)
    int extra = 0;
    for (const Area& a : L.areas) {
        if (a.kind != 1) continue;
        scan(a.rings, -700.0f, -620.0f, 11.0f, 130, 130, [&](int i0, int i1, int j) {
            for (int i = i0; i <= i1; i++) {
                RNG rng((uint32_t)(i * 7349 + j * 9151 + 17));
                float x = -700.0f + (i + 0.5f) * 11.0f + rng.range(-4.0f, 4.0f), z = -620.0f + (j + 0.5f) * 11.0f + rng.range(-4.0f, 4.0f);
                bool road = false;
                for (const Road& r : L.roads) { if (road) break; for (size_t q = 0; q + 1 < r.pts.size(); q++) { V2 p0 = r.pts[q], p1 = r.pts[q + 1];
                    float dx = p1.x - p0.x, dz = p1.z - p0.z, l2 = dx * dx + dz * dz, t = l2 > 1e-4f ? std::clamp(((x - p0.x) * dx + (z - p0.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
                    if (std::hypot(x - p0.x - dx * t, z - p0.z - dz * t) < r.w * 0.5f + 2.0f) { road = true; break; } } }
                if (road) continue;
                const char* nm = TREE[rng.irange(0, 4)];
                if (!mdl::has(nm)) continue;
                mdl::add(nm, BX + x, BZ + z, rng.range(0, 6.28f), rng.range(0.9f, 1.4f), rng.range(1.0f, 1.3f));
                if (x > L.px0 && x < L.px1 && z > L.pz0 && z < L.pz1) solid({circleRing(x, z, 0.32f, 8)});
                extra++;
            }
        });
    }
    // за краем карты Тиргартен продолжается на запад и юго-запад: редкий лес до самого горизонта
    int outer = 0;
    for (int j = 0; j < 60; j++) for (int i = 0; i < 60; i++) {
        RNG rng((uint32_t)(i * 9973 + j * 7919 + 5));
        float x = -1900.0f + i * 22.0f + rng.range(-8.0f, 8.0f), z = -100.0f + j * 22.0f + rng.range(-8.0f, 8.0f);
        bool west = x < -700.0f && z > -60.0f && z < 1150.0f, south = x >= -700.0f && x < 40.0f && z > 810.0f && z < 1150.0f;
        if (!west && !south) continue;
        if (std::fabs(z - (285.0f + (x + 300.0f) * -0.095f)) < 30.0f) continue;      // просека улицы 17 Июня
        const char* nm = TREE[rng.irange(0, 4)];
        if (!mdl::has(nm)) continue;
        mdl::add(nm, BX + x, BZ + z, rng.range(0, 6.28f), rng.range(1.0f, 1.5f), rng.range(1.0f, 1.3f));
        outer++;
    }
    const float HP = 1.5707963f;
    if (mdl::has("lamp_street")) for (const Pt& p : L.lamps) if (p.k == 0) mdl::add("lamp_street", BX + p.x, BZ + p.z, (float)((int)(p.x * 3 + p.z * 5) % 4) * HP, 0.9f);
    if (mdl::has("bench_street")) for (const Pt& p : L.benches) mdl::add("bench_street", BX + p.x, BZ + p.z, -p.a, 1.0f);
    if (mdl::has("bin_street")) for (const Pt& p : L.bins) mdl::add("bin_street", BX + p.x, BZ + p.z, 0, 0.7f);
    if (mdl::has("tlight")) for (const Pt& p : L.signals) mdl::add("tlight", BX + p.x, BZ + p.z, (float)((int)(p.x + p.z) % 4) * HP, 1.0f);
    // шаг 5.31: готовые модели - фонтаны, фургоны с едой, велосипеды у стоек
    if (mdl::has("ber_fountain")) {
        for (const Pt& p : L.basins) mdl::add("ber_fountain", BX + p.x, BZ + p.z, 0, std::clamp(p.a / 3.4f, 0.7f, 1.5f));
        for (const Pt& p : L.fountains) mdl::add("ber_fountain", BX + p.x, BZ + p.z, 0, 0.55f);
    }
    if (mdl::has("ber_foodtruck")) for (const Pt& p : L.trucks) mdl::add("ber_foodtruck", BX + p.x, BZ + p.z, 0, 1.0f);
    if (mdl::has("ber_bike")) { int k = 0; for (const Pt& p : L.bikes) { k++; if (k % 5 == 4) continue; mdl::add("ber_bike", BX + p.x + 0.4f, BZ + p.z, (k % 2) * 3.14159f + 1.5708f, 1.0f); if (k % 3 == 0) mdl::add("ber_bike", BX + p.x - 0.4f, BZ + p.z, 1.5708f, 1.0f); } }
    printf("BERLIN models: trees %d + forest %d + outer %d, trucks %d, terraces %d, parked %d, exits %d\n", (int)L.trees.size(), extra, outer, (int)L.trucks.size(), (int)L.terraces.size(), (int)L.parked.size(), (int)L.exits.size());
}

// ---------------------------------------------------------------- граф дорожек и улиц
struct Edge { int road, a, b; };
static std::vector<std::vector<int>> gAdjWalk, gAdjCar;     // по узлу: номера дорог
static std::vector<int> gWalkRoads, gCarRoads;
static bool gGraph = false;
static bool inPlay(V2 p, float m) { return p.x > gL.px0 + m && p.x < gL.px1 - m && p.z > gL.pz0 + m && p.z < gL.pz1 - m; }
static void buildGraph() {
    gGraph = true;
    const Layout& L = gL;
    int nn = 0;
    for (const Road& r : L.roads) nn = std::max(nn, std::max(r.a, r.b) + 1);
    gAdjWalk.assign((size_t)nn, {}); gAdjCar.assign((size_t)nn, {});
    for (size_t i = 0; i < L.roads.size(); i++) {
        const Road& r = L.roads[i];
        if (!inPlay(r.pts.front(), 4.0f) || !inPlay(r.pts.back(), 4.0f)) continue;
        if ((r.kind == 4 || r.kind == 5 || r.kind == 7 || r.kind == 8) && !r.steps) {
            bool free = true;
            for (V2 p : r.pts) if (cellAt(p.x, p.z)) { free = false; break; }
            if (free) { gWalkRoads.push_back((int)i); gAdjWalk[(size_t)r.a].push_back((int)i); gAdjWalk[(size_t)r.b].push_back((int)i); }
        }
        if (r.kind <= 2 && r.len > 1.0f) { gCarRoads.push_back((int)i); gAdjCar[(size_t)r.a].push_back((int)i); if (!r.oneway) gAdjCar[(size_t)r.b].push_back((int)i); }
    }
}
static V2 along(const Road& r, float s, V2& dir) {
    for (size_t i = 0; i + 1 < r.pts.size(); i++) {
        float dx = r.pts[i + 1].x - r.pts[i].x, dz = r.pts[i + 1].z - r.pts[i].z, l = std::hypot(dx, dz);
        if (s <= l || i + 2 == r.pts.size()) { float t = l > 1e-4f ? std::clamp(s / l, 0.0f, 1.0f) : 0.0f; dir = l > 1e-4f ? V2{dx / l, dz / l} : V2{1, 0}; return {r.pts[i].x + dx * t, r.pts[i].z + dz * t}; }
        s -= l;
    }
    dir = {1, 0}; return r.pts.back();
}

// ---------------------------------------------------------------- прохожие и туристы
struct Walker { int road = -1; float s = 0; int fwd = 1; float speed = 1.3f, side = 0; int sex = 0; unsigned look = 1; bool old = false; int group = 0; };
static std::vector<Walker> gWalkers;
struct Stander { float x, z, ang; int sex; unsigned look; int clip; };
static std::vector<Stander> gStand;
static RNG gRng(5301);
static void placeWalker(Walker& w, V2 cam, bool anywhere) {
    if (gWalkRoads.empty()) { w.road = -1; return; }
    for (int tries = 0; tries < 40; tries++) {
        int ri = gWalkRoads[(size_t)gRng.irange(0, (int)gWalkRoads.size() - 1)];
        const Road& r = gL.roads[(size_t)ri];
        float s = gRng.range(0, r.len); V2 d; V2 p = along(r, s, d);
        float dist = std::hypot(p.x - cam.x, p.z - cam.z);
        if (dist > 150.0f || (!anywhere && dist < 55.0f)) continue;
        w.road = ri; w.s = s; w.fwd = gRng.f() < 0.5f ? 1 : -1;
        return;
    }
    w.road = -1;
}
static void initPeople() {
    gWalkers.resize(perf::T.peopleFar < 110.0f ? 36 : 56);
    unsigned k = 0;
    for (Walker& w : gWalkers) {
        w.sex = gRng.f() < 0.5f ? 1 : 0; w.look = 53000u + 37u * ++k; w.old = gRng.f() < 0.14f;
        w.speed = (w.old ? 0.95f : 1.25f) * gRng.range(0.85f, 1.15f); w.side = gRng.range(-0.7f, 0.7f); w.road = -1;
    }
    // туристы стоят и фотографируют: у Рейхстага, у ворот, у мемориала
    const Layout& L = gL;
    auto group = [&](float x, float z, float lookX, float lookZ, int n, float spread) {
        for (int i = 0; i < n; i++) {
            float px = x + gRng.range(-spread, spread), pz = z + gRng.range(-spread, spread);
            if (blocked(BX + px, BZ + pz, 0.4f)) continue;
            gStand.push_back({px, pz, std::atan2(lookX - px, lookZ - pz) + gRng.range(-0.3f, 0.3f), gRng.f() < 0.5f ? 1 : 0, 54000u + (unsigned)gStand.size() * 61u, gRng.f() < 0.4f ? ppl::CLIP_TAKE : ppl::CLIP_IDLE});
        }
    };
    float rc = std::cos(L.reichstag.ang), rs = std::sin(L.reichstag.ang);
    V2 west = {L.reichstag.x + rs * (L.reichstag.hr + 38.0f), L.reichstag.z - rc * (L.reichstag.hr + 38.0f)};
    group(west.x, west.z, L.reichstag.x, L.reichstag.z, 10, 16.0f);
    V2 ge = gatePt(26.0f, 0), gw = gatePt(-24.0f, 0);
    group(ge.x, ge.z, L.gate.x, L.gate.z, 10, 11.0f); group(gw.x, gw.z, L.gate.x, L.gate.z, 6, 9.0f);
    group(L.soviet.x, L.soviet.z + 32.0f, L.soviet.x, L.soviet.z, 6, 6.0f);
    group(192.0f, 470.0f, 192.0f, 520.0f, 6, 8.0f);
    for (const Pt& t : L.trucks) {              // продавец у окна фургона и очередь из двух человек
        gStand.push_back({t.x + 2.3f, t.z + 0.4f, -1.5708f, 1, 55000u + (unsigned)t.k, ppl::CLIP_IDLE});
        gStand.push_back({t.x + 3.2f, t.z - 0.3f, -1.5708f, 0, 55100u + (unsigned)t.k * 7u, ppl::CLIP_IDLE});
    }
}
void addSnowZone(float cell) { if (gL.ok) snow::addZone(snowZone(gL, BX, BZ, cell)); }
void collect(std::vector<ppl::Inst>& out, Vector3 cam, float time, float dt, float hour) {
    const Layout& L = gL;
    if (!L.ok || !zone(cam.x, cam.z)) return;
    if (!gGraph) { buildGraph(); initPeople(); }
    V2 c = {cam.x - BX, cam.z - BZ};
    const float far = std::clamp(perf::T.peopleFar * 0.8f, 55.0f, 120.0f);
    const bool night = hour < 6.5f || hour > 22.5f;
    size_t active = night ? gWalkers.size() / 5 : gWalkers.size();
    dt = std::min(dt, 0.1f);
    static bool first = true;
    gWalkPos.clear();
    for (size_t i = 0; i < active; i++) {
        Walker& w = gWalkers[i];
        if (w.road < 0) { placeWalker(w, c, first); if (w.road < 0) continue; }
        const Road* r = &L.roads[(size_t)w.road];
        w.s += w.fwd * w.speed * dt;
        if (w.s < 0 || w.s > r->len) {              // конец отрезка: выбираем продолжение, назад - только из тупика
            int node = w.s < 0 ? r->a : r->b;
            const std::vector<int>& adj = gAdjWalk[(size_t)node];
            int pick = w.road;
            if (adj.size() > 1) { for (int t = 0; t < 4; t++) { pick = adj[(size_t)gRng.irange(0, (int)adj.size() - 1)]; if (pick != w.road) break; } }
            const Road& nr = L.roads[(size_t)pick];
            bool fromA = pick == w.road ? w.s > 0 ? false : true : nr.a == node;
            if (pick == w.road) { w.fwd = -w.fwd; w.s = std::clamp(w.s, 0.0f, r->len); }
            else { w.road = pick; w.fwd = fromA ? 1 : -1; w.s = fromA ? 0.0f : nr.len; }
            r = &L.roads[(size_t)w.road];
        }
        V2 d; V2 p = along(*r, w.s, d);
        float off = w.side * std::min(1.0f, r->w * 0.3f);
        float x = p.x - d.z * off, z = p.z + d.x * off;
        float dist = std::hypot(x - c.x, z - c.z);
        if (dist > 165.0f) { w.road = -1; continue; }
        gWalkPos.push_back({x, z});
        if (dist > far) continue;
        ppl::Inst I; I.pos = {BX + x, 0, BZ + z}; I.ang = std::atan2(d.x * w.fwd, d.z * w.fwd); I.sex = w.sex; I.look = w.look; I.old = w.old;
        I.clip = ppl::CLIP_WALK; I.t = time * w.speed / 1.3f + (float)(w.look % 7);
        out.push_back(I);
    }
    first = false;
    if (!night)
        for (const Stander& s : gStand) {
            if (std::hypot(s.x - c.x, s.z - c.z) > far) continue;
            ppl::Inst I; I.pos = {BX + s.x, 0, BZ + s.z}; I.ang = s.ang; I.sex = s.sex; I.look = s.look;
            bool photo = s.clip == ppl::CLIP_TAKE && std::fmod(time + (float)(s.look % 11), 9.0f) < 2.4f;
            I.clip = photo ? ppl::CLIP_TAKE : ppl::CLIP_IDLE; I.t = photo ? std::fmod(time + (float)(s.look % 11), 9.0f) : time + (float)(s.look % 5);
            out.push_back(I);
        }
}

// ---------------------------------------------------------------- машины: едут по своим полосам, уступают игроку и друг другу
struct Car { int road = -1; float s = 0; int fwd = 1; float v = 0, vmax = 10; int type = -1; float x = 0, z = 0, yaw = 0, spin = 0; float hl = 2.2f;
             float wait = 0; int lastStop = -1; bool req = false; };      // автобус: стоит на остановке, последняя остановка, просьба остановиться
static int gRideBus = -1;                    // шаг 5.32: в каком автобусе едет игрок
const float BUS_FARE = 300;
bool riding() { return gRideBus >= 0; }

bool debugRide();
static std::vector<Car> gCars;
static std::vector<int> gCarTypes;
static int gBusId = -1, gHorseId = -1, gSoldierId = -1, gTankId = -1, gHowId = -1;
static void placeCar(Car& c, V2 cam, bool anywhere) {
    c.road = -1;
    if (gCarRoads.empty()) return;
    for (int tries = 0; tries < 30; tries++) {
        int ri = gCarRoads[(size_t)gRng.irange(0, (int)gCarRoads.size() - 1)];
        const Road& r = gL.roads[(size_t)ri];
        if (c.type == -2 && (r.kind > 1 || r.w < 9.0f)) continue;        // автобус - только по широким улицам
        float s = gRng.range(0, r.len); V2 d; V2 p = along(r, s, d);
        float dist = std::hypot(p.x - cam.x, p.z - cam.z);
        if (dist > 330.0f || (!anywhere && dist < 110.0f)) continue;
        bool busy = false;
        for (const Car& o : gCars) if (&o != &c && o.road >= 0 && std::hypot(o.x - p.x, o.z - p.z) < 14.0f) { busy = true; break; }
        if (busy) continue;
        c.road = ri; c.s = s; c.fwd = r.oneway ? 1 : (gRng.f() < 0.5f ? 1 : -1); c.v = c.vmax * 0.7f; c.x = p.x; c.z = p.z;
        return;
    }
}
void submit(Vector3 cam, float time, float dt, Vector3 player) {
    const Layout& L = gL;
    if (!L.ok || !zone(cam.x, cam.z)) return;
    if (!gGraph) { buildGraph(); initPeople(); }
    if (gCarTypes.empty()) {
        static const char* NM[] = {"v_sedan@white", "v_sedan@silver", "v_sedan@black", "v_sedan@blue", "v_hatch@white", "v_hatch@red", "v_suv@black", "v_suv@white", "v_suv@grey",
                                   "v_wagon@silver", "v_wagon@blue", "v_compact@red", "v_compact@white", "v_compact@sky", "v_taxi", "v_taxi", "v_van@white", "v_minivan@silver"};
        for (const char* n : NM) { int t = traffic::typeByName(n); if (t >= 0) gCarTypes.push_back(t); }
        if (gCarTypes.empty()) gCarTypes.push_back(-1);
        gCars.resize(perf::T.peopleFar < 110.0f ? 14 : 26);
        for (Car& c : gCars) { c.type = gCarTypes[(size_t)gRng.irange(0, (int)gCarTypes.size() - 1)]; c.vmax = gRng.range(8.0f, 12.5f);
            traffic::SaleCar info; if (traffic::typeInfo(c.type, info)) c.hl = info.hl; }
        gBusId = mdl::item("ber_bus"); gHorseId = mdl::item("ber_horse"); gSoldierId = mdl::item("ber_soldier"); gTankId = mdl::item("ber_tank"); gHowId = mdl::item("ber_howitzer");
        if (gBusId >= 0) for (size_t k = gCars.size() - 2; k < gCars.size(); k++) { gCars[k].type = -2; gCars[k].vmax = 8.0f; gCars[k].hl = 4.6f; }      // шаг 5.31: двухэтажные автобусы
    }
    if (gCarTypes[0] < 0) return;
    for (const Pt& p : L.parked) {              // машины на стоянках
        if (std::hypot(p.x - (cam.x - BX), p.z - (cam.z - BZ)) > 170.0f) continue;
        traffic::ownSubmit(gCarTypes[(size_t)(p.k * 5 + 1) % gCarTypes.size()], BX + p.x, BZ + p.z, 1.5708f - p.a + ((p.k & 1) ? 3.14159f : 0.0f), 0, false);
    }
    // шаг 5.31: бронзовый солдат на пилоне мемориала и четыре коня квадриги - готовые модели
    if (gSoldierId >= 0 && std::hypot(L.soviet.x - (cam.x - BX), L.soviet.z - (cam.z - BZ)) < 420.0f) {
        V2 p = sovietPoint(-8.0f, 0.0f);
        mdl::dynAddOut(gSoldierId, MatrixMultiply(MatrixRotateY(1.5707963f - L.soviet.ang), MatrixTranslate(BX + p.x, 12.5f, BZ + p.z)));
    }
    if (std::hypot(L.soviet.x - (cam.x - BX), L.soviet.z - (cam.z - BZ)) < 300.0f)          // шаг 5.32: танки Т-34-85 и гаубицы на постаментах - готовые модели
        for (const SovPart& q : sovietParts()) {
            if (q.kind < 2) continue;
            const int id = q.kind == 2 ? gTankId : gHowId;
            if (id < 0) continue;
            V2 p = sovietPoint(q.f, q.r);
            mdl::dynAddOut(id, MatrixMultiply(MatrixRotateY(1.5707963f - L.soviet.ang), MatrixTranslate(BX + p.x, q.kind == 2 ? 1.3f : 1.0f, BZ + p.z)));
        }
    if (gHorseId >= 0 && std::hypot(L.gate.x - (cam.x - BX), L.gate.z - (cam.z - BZ)) < 420.0f)
        for (float hs : {-2.55f, -0.85f, 0.85f, 2.55f}) { V2 p = gatePt(1.5f, hs);
            mdl::dynAddOut(gHorseId, MatrixMultiply(MatrixRotateY(1.5707963f - L.gate.ang), MatrixTranslate(BX + p.x, 20.5f, BZ + p.z))); }
    static float lastT = -1; if (time == lastT) return; lastT = time;       // движение - один раз за кадр
    V2 cm = {cam.x - BX, cam.z - BZ}, pl = {player.x - BX, player.z - BZ};
    dt = std::min(dt, 0.1f);
    static bool first = true;
    for (Car& c : gCars) {
        if (c.road < 0) { placeCar(c, cm, first); if (c.road < 0) continue; }
        const Road* r = &L.roads[(size_t)c.road];
        V2 d; V2 p = along(*r, c.s, d);
        d = {d.x * c.fwd, d.z * c.fwd};
        // цель по скорости: впереди машина, игрок или перекрёсток с другой машиной
        float want = c.vmax * (r->kind == 2 ? 0.7f : 1.0f);
        float fx = c.x + d.x * (c.hl + 1.0f), fz = c.z + d.z * (c.hl + 1.0f);
        for (const Car& o : gCars) {
            if (&o == &c || o.road < 0) continue;
            float ox = o.x - fx, oz = o.z - fz, ahead = ox * d.x + oz * d.z, side = std::fabs(-ox * d.z + oz * d.x);
            if (ahead > -1.0f && ahead < 9.0f + c.v && side < 2.4f) want = std::min(want, std::max(0.0f, (ahead - 3.0f) * 0.9f));
        }
        { float ox = pl.x - fx, oz = pl.z - fz, ahead = ox * d.x + oz * d.z, side = std::fabs(-ox * d.z + oz * d.x);
          if (ahead > -1.5f && ahead < 11.0f && side < 2.6f) want = 0; }
        want = carYield(fx, fz, d, c.v, want);      // шаг 5.34: пропускают прохожих
        if (c.type == -2) {                    // шаг 5.32: автобус стоит на остановках и останавливается по просьбе пассажира
            const bool mine = gRideBus >= 0 && &c == &gCars[(size_t)gRideBus];
            if (c.wait > 0) { c.wait -= dt; want = 0; }
            else {
                for (size_t si = 0; si < L.stops.size(); si++) if ((int)si != c.lastStop && std::hypot(L.stops[si].x - c.x, L.stops[si].z - c.z) < 11.0f) { c.wait = mine ? 12.0f : 9.0f; c.lastStop = (int)si; }
                if (c.req) { want = 0; if (c.v < 0.25f) { c.req = false; c.wait = 10.0f; } }
            }
        }
        c.v += std::clamp(want - c.v, -9.0f * dt, 2.6f * dt);
        c.s += c.fwd * c.v * dt; c.spin += c.v * dt / 0.32f;
        if (c.s < 0 || c.s > r->len) {
            int node = c.s < 0 ? r->a : r->b;
            const std::vector<int>& adj = gAdjCar[(size_t)node];
            int pick = -1;
            V2 din = d;
            float bestScore = -2;
            for (int cand : adj) {                   // едем прямо, где можно; разворот - только в тупике
                if (cand == c.road) continue;
                const Road& nr = L.roads[(size_t)cand];
                bool fromA = nr.a == node;
                if (nr.oneway && !fromA) continue;
                if (c.type == -2 && nr.kind > 1) continue;
                V2 dd; along(nr, fromA ? 0.5f : nr.len - 0.5f, dd); if (!fromA) dd = {-dd.x, -dd.z};
                float sc = dd.x * din.x + dd.z * din.z + gRng.range(-0.35f, 0.35f);
                if (sc > bestScore) { bestScore = sc; pick = cand; }
            }
            if ((pick < 0 || bestScore < -0.6f) && gRideBus >= 0 && &c == &gCars[(size_t)gRideBus]) {      // автобус с игроком не исчезает: в тупике разворачивается
                c.fwd = -c.fwd; c.s = std::clamp(c.s, 0.0f, r->len); p = along(*r, c.s, d); d = {d.x * c.fwd, d.z * c.fwd}; pick = c.road; bestScore = 1;
                if (r->oneway) { c.x = p.x; c.z = p.z; }
            } else
            if (pick < 0 || bestScore < -0.6f) { c.road = -1; continue; }      // тупик или край квартала: машина уехала
            if (pick != c.road) {
            const Road& nr = L.roads[(size_t)pick];
            bool fromA = nr.a == node;
            c.road = pick; c.fwd = fromA ? 1 : -1; c.s = fromA ? 0.0f : nr.len;
            r = &L.roads[(size_t)c.road];
            p = along(*r, c.s, d); d = {d.x * c.fwd, d.z * c.fwd};
            }
        } else { p = along(*r, c.s, d); d = {d.x * c.fwd, d.z * c.fwd}; }
        // своя полоса: на двусторонней улице - правее оси
        float off = r->oneway ? 0.0f : std::min(r->w * 0.25f, 2.6f);
        float tx = p.x - d.z * off, tz = p.z + d.x * off;
        float k = std::min(1.0f, dt * 6.0f);
        if (std::hypot(tx - c.x, tz - c.z) > 6.0f) { c.x = tx; c.z = tz; } else { c.x += (tx - c.x) * k; c.z += (tz - c.z) * k; }
        float ty = std::atan2(d.x, d.z), dy = ty - c.yaw;
        while (dy > 3.14159f) dy -= 6.28318f; while (dy < -3.14159f) dy += 6.28318f;
        c.yaw += dy * std::min(1.0f, dt * 5.0f);
        float dist = std::hypot(c.x - cm.x, c.z - cm.z);
        if (dist > 360.0f && !(gRideBus >= 0 && &c == &gCars[(size_t)gRideBus])) { c.road = -1; continue; }
        if (c.type == -2 && !(gRideBus >= 0 && &c == &gCars[(size_t)gRideBus])) mdl::dynAddOut(gBusId, MatrixMultiply(MatrixRotateY(c.yaw), MatrixTranslate(BX + c.x, 0, BZ + c.z)));
        else traffic::ownSubmit(c.type, BX + c.x, BZ + c.z, c.yaw, c.spin, false);
    }
    first = false;
}
bool debugRide() { for (size_t k = 0; k < gCars.size(); k++) if (gCars[k].type == -2 && gCars[k].road >= 0) { gRideBus = (int)k; return true; } return false; }
// шаг 5.36: салон верхней палубы автобуса, в котором едет игрок
bool cabinState(cabin::State& o) {
    if (gRideBus < 0 || gRideBus >= (int)gCars.size()) return false;
    const Car& b = gCars[(size_t)gRideBus];
    o = cabin::State{};
    o.kind = cabin::DECK; o.x = BX + b.x; o.y = 0; o.z = BZ + b.z; o.ang = b.yaw; o.hw = 1.56f; o.hl = 4.51f; o.h = 4.40f; o.speed = b.v;
    o.seat = Color{44, 62, 118, 255};
    return true;
}
// машины - препятствие для пешехода
static bool carNear(float x, float z, float r) {
    for (const Car& c : gCars) if (c.road >= 0 && std::hypot(c.x - x, c.z - z) < 1.6f + r) return true;
    return false;
}

// ---------------------------------------------------------------- действия игрока
static std::string money(long long v) {
    std::string s = std::to_string(v < 0 ? -v : v), o;
    for (size_t i = 0; i < s.size(); i++) { if (i && (s.size() - i) % 3 == 0) o += ' '; o += s[i]; }
    return v < 0 ? "−" + o : o;
}
void update(const City& city, Shop& shop, In& in) {
    (void)money;
    gPrompt.clear();
    const Layout& L = gL;
    if (!L.ok || !in.walk || !zone(in.player.x, in.player.z)) { gRideBus = -1; return; }
    if (gRideBus >= 0 && gRideBus < (int)gCars.size()) {       // шаг 5.32: игрок на открытой верхней палубе автобуса
        Car& b = gCars[(size_t)gRideBus];
        const float fx = std::sin(b.yaw), fz = std::cos(b.yaw);
        const bool stopped = b.wait > 0 && b.v < 0.3f;
        if (b.road < 0) { gRideBus = -1; return; }
        { cabin::State cs; cabinState(cs); in.player = cabin::eye(cs); } in.moved = true;      // шаг 5.36: место в первом ряду верхней палубы
        const char* next = "";
        { float bd = 1e9f; for (size_t si = 0; si < L.stops.size(); si++) { if ((int)si == b.lastStop) continue; float dx = L.stops[si].x - b.x, dz = L.stops[si].z - b.z, d = std::hypot(dx, dz); if (dx * fx + dz * fz > 0 && d < bd) { bd = d; next = L.stops[si].text.c_str(); } } }
        gPrompt = stopped ? "выйти из автобуса" : b.req ? "автобус останавливается…" : *next ? TextFormat("автобус 100 · впереди «%s» · попросить остановку", next) : "автобус 100 · попросить остановку";
        if (in.act) {
            if (!stopped) { b.req = true; shop.notify("Водитель остановит автобус у обочины", 3.0f); return; }
            V2 out = {b.x - fz * 2.7f, b.z + fx * 2.7f};
            for (float rr = 0; rr < 8.0f; rr += 0.6f) { bool ok = false; for (int k = 0; k < 12 && !ok; k++) { float a = k * 0.5236f, qx = b.x - fz * 2.7f + std::cos(a) * rr, qz = b.z + fx * 2.7f + std::sin(a) * rr;
                if (!city.blocked(BX + qx, BZ + qz, 0.4f) && std::hypot(qx - b.x, qz - b.z) > 2.2f) { out = {qx, qz}; ok = true; } } if (ok) break; }
            in.player = {BX + out.x, 1.7f, BZ + out.z}; in.moved = true;
            gRideBus = -1; snd::play(snd::DOOR_CLOSE, 0.5f);
        }
        return;
    }
    float x = in.player.x - BX, z = in.player.z - BZ;
    struct Spot { float x, z, r; const char* text; const char* say; };
    float rc = std::cos(L.reichstag.ang), rs = std::sin(L.reichstag.ang);
    V2 rw = {L.reichstag.x + rs * (L.reichstag.hr + 16.5f), L.reichstag.z - rc * (L.reichstag.hr + 16.5f)};
    V2 ge = gatePt(13.0f, 0);
    const Spot SP[] = {
        {rw.x, rw.z, 5.0f, "Рейхстаг: прочитать табличку", "Рейхстаг, 1894. Здесь заседает бундестаг. Стеклянный купол Нормана Фостера открыт для посетителей — по записи"},
        {ge.x, ge.z, 4.0f, "Бранденбургские ворота: прочитать табличку", "Бранденбургские ворота, 1791, архитектор Карл Готтгард Лангганс. Наверху — квадрига с богиней победы"},
        {L.soviet.x, L.soviet.z + 20.0f, 4.5f, "Советский мемориал: прочитать табличку", "Мемориал павшим советским воинам в Тиргартене, 1945. Здесь похоронены около 2000 солдат, погибших в боях за Берлин"},
        {239.8f, 548.0f, 6.0f, "Мемориал: прочитать табличку", "Мемориал убитым евреям Европы, 2005. Поле из 2711 бетонных стел, архитектор Питер Айзенман"},
    };
    int act = -1;
    for (size_t e = 0; e < L.exits.size() && act < 0; e++)
        if (std::hypot(x - L.exits[e].x, z - L.exits[e].z) < 3.4f) { act = 100; gPrompt = e == 0 ? "станция Brandenburger Tor: в аэропорт и домой, в Самару (обратный билет у вас)" : "в аэропорт и домой, в Самару (обратный билет у вас)"; }
    for (size_t t = 0; t < L.trucks.size() && act < 0; t++)
        if (std::hypot(x - (L.trucks[t].x + 2.6f), z - L.trucks[t].z) < 2.6f) { act = 101; gPrompt = "уличная еда: карривурст и кофе, 450 ₽"; }
    int busAt = -1;
    for (size_t k = 0; k < gCars.size() && act < 0; k++) { const Car& b = gCars[k];
        if (b.type == -2 && b.road >= 0 && b.wait > 0 && b.v < 0.3f && std::hypot(x - b.x, z - b.z) < 7.0f) { act = 102; busAt = (int)k; gPrompt = TextFormat("сесть в автобус 100, верхняя палуба · %d ₽", (int)BUS_FARE); } }
    for (int i = 0; act < 0 && i < 4; i++) if (std::hypot(x - SP[i].x, z - SP[i].z) < SP[i].r) { act = i; gPrompt = SP[i].text; }
    if (act < 0 || !in.act) return;
    if (act == 100) { gFly = 4; snd::play(snd::BEEP, 0.4f); shop.save(); return; }
    if (act == 102) {
        if (shop.money < (long long)BUS_FARE) { shop.notify("Не хватает денег на билет", 3.0f); snd::play(snd::WRONG, 0.5f); return; }
        shop.money -= (long long)BUS_FARE; gRideBus = busAt; gCars[(size_t)busAt].wait = std::max(gCars[(size_t)busAt].wait, 2.5f); gCars[(size_t)busAt].req = false;
        snd::play(snd::BEEP, 0.6f);
        shop.notify(TextFormat("Автобус 100, билет %d ₽. Вы на открытой верхней палубе. E — попросить остановку или выйти на остановке", (int)BUS_FARE), 7.0f);
        return;
    }
    if (act == 101) {
        if (shop.money < 450) { shop.notify("Не хватает денег", 3.0f); snd::play(snd::WRONG, 0.5f); return; }
        shop.money -= 450; snd::play(snd::COIN, 0.6f); shop.notify("Карривурст с картошкой и кофе: −450 ₽. Вкусно!", 4.0f); return;
    }
    shop.notify(SP[act].say, 9.0f);
}

// ---------------------------------------------------------------- карта квартала для миникарты
void miniImage(int w, int h, float x0, float z0, float x1, float z1, std::vector<Color>& px) {
    const Layout& L = gL;
    px.assign((size_t)w * h, Color{214, 208, 198, 255});
    if (!L.ok) return;
    const float res = (x1 - x0) / w;
    (void)z1;
    auto fill = [&](const std::vector<std::vector<V2>>& rings, Color c) { scan(rings, x0, z0, res, w, h, [&](int i0, int i1, int j) { for (int i = i0; i <= i1; i++) px[(size_t)j * w + i] = c; }); };
    static const Color AC[9] = {{150, 190, 110, 255}, {96, 146, 84, 255}, {96, 150, 206, 255}, {228, 222, 208, 255}, {160, 160, 164, 255}, {220, 130, 160, 255}, {176, 176, 182, 255}, {222, 204, 156, 255}, {176, 160, 130, 255}};
    for (int order : {0, 1, 7, 8, 4, 3, 5, 2, 6}) for (const Area& a : L.areas) if (a.kind == order) fill(a.rings, AC[order]);
    static const Color RC[10] = {{96, 96, 104, 255}, {112, 112, 120, 255}, {130, 130, 138, 255}, {160, 160, 166, 255}, {238, 228, 204, 255}, {240, 232, 214, 255}, {200, 130, 120, 255}, {214, 208, 198, 255}, {214, 208, 198, 255}, {196, 176, 136, 255}};
    for (int order : {9, 5, 6, 4, 3, 2, 1, 0}) for (const Road& r : L.roads) if (r.kind == order) { std::vector<std::vector<std::vector<V2>>> q; thick(r.pts, std::max(r.w * 0.5f, res * 0.8f), q); for (auto& rg : q) fill(rg, RC[order]); }
    for (const Bld& b : L.blds) fill(b.rings, b.special ? Color{236, 150, 70, 255} : b.style == 4 || b.style == 7 ? Color{196, 202, 210, 255} : Color{218, 196, 160, 255});
    for (const Box& s : gateSolids()) fill({boxRing(s)}, Color{236, 150, 70, 255});
    for (const ShopDef& s : SHOPS) { Box b{s.x, s.z, s.ang, s.hd, s.hw}; fill({boxRing(b)}, Color{246, 190, 60, 255}); }
}

std::string info() { return TextFormat("walkers=%d cars=%d", (int)gWalkers.size(), (int)gCars.size()); }

// ---------------------------------------------------------------- автотест: до всех главных мест можно дойти пешком
bool selfTest(City& city) {
    const Layout& L = gL;
    if (!L.ok) { printf("BERTEST no data\n"); return false; }
    int bad = 0, checks = 0;
    // волна от станции по клеткам 0,5 м
    const float ST = 0.5f; const int W = (int)((L.px1 - L.px0) / ST), H = (int)((L.pz1 - L.pz0) / ST);
    std::vector<unsigned char> seen((size_t)W * H, 0);
    auto cellOf = [&](float x, float z, int& i, int& j) { i = (int)((x - L.px0) / ST); j = (int)((z - L.pz0) / ST); return i >= 0 && j >= 0 && i < W && j < H; };
    { int si, sj; cellOf(L.station.x, L.station.z, si, sj);
      std::vector<int> q{sj * W + si}; seen[(size_t)q[0]] = 1;
      for (size_t qi = 0; qi < q.size(); qi++) {
          int c = q[qi], cx = c % W, cz = c / W;
          const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
          for (int k = 0; k < 4; k++) {
              int nx = cx + dx[k], nz = cz + dz[k];
              if (nx < 0 || nz < 0 || nx >= W || nz >= H || seen[(size_t)nz * W + nx]) continue;
              seen[(size_t)nz * W + nx] = 2;
              if (city.blocked(BX + L.px0 + (nx + 0.5f) * ST, BZ + L.pz0 + (nz + 0.5f) * ST, 0.3f)) continue;
              seen[(size_t)nz * W + nx] = 1; q.push_back(nz * W + nx);
          }
      } }
    auto want = [&](float x, float z, bool reach, const char* what) {
        checks++;
        bool got = false;
        for (int dj = -1; dj <= 1 && !got; dj++) for (int di = -1; di <= 1 && !got; di++) { int i, j; if (cellOf(x + di * ST, z + dj * ST, i, j) && seen[(size_t)j * W + i] == 1) got = true; }
        if (!reach) { int i, j; got = cellOf(x, z, i, j) && seen[(size_t)j * W + i] == 1; }
        if (got != reach) { bad++; printf("BERTEST bad: %s (%.0f, %.0f) %s\n", what, x, z, reach ? "не дойти" : "проходимо"); }
    };
    float rc = std::cos(L.reichstag.ang), rs = std::sin(L.reichstag.ang);
    want(L.reichstag.x + rs * (L.reichstag.hr + 20.0f), L.reichstag.z - rc * (L.reichstag.hr + 20.0f), true, "площадь перед Рейхстагом");
    want(L.reichstag.x, L.reichstag.z, false, "внутри Рейхстага");
    want(L.reichstag.x - rs * (L.reichstag.hr + 10.0f), L.reichstag.z + rc * (L.reichstag.hr + 10.0f), true, "восточная сторона Рейхстага");
    { V2 p = gatePt(0, 0); want(p.x, p.z, true, "средний проезд ворот"); p = gatePt(0, 6.4f); want(p.x, p.z, true, "боковой проезд ворот"); p = gatePt(0, 3.7f); want(p.x, p.z, false, "стена ворот");
      p = gatePt(30.0f, 0); want(p.x, p.z, true, "Парижская площадь"); p = gatePt(-30.0f, 0); want(p.x, p.z, true, "площадь 18 Марта"); }
    want(L.soviet.x, L.soviet.z + 20.0f, true, "советский мемориал");
    want(-250.0f, 30.0f, true, "газон площади Республики");
    want(192.0f, 440.0f, true, "у поля стел"); want(175.0f, 520.0f, true, "между стелами");
    want(300.0f, 240.0f, true, "Унтер-ден-Линден");
    want(60.0f, -150.0f, false, "Шпрее");
    for (int i = 0; i < NSHOP; i++) { const ShopDef& s = SHOPS[i]; float c = std::cos(s.ang), sn = std::sin(s.ang);
        want(s.x + c * (s.hd + 1.6f), s.z + sn * (s.hd + 1.6f), true, "вход в магазин"); }
    // мост через Шпрее проходим, если он есть в игровой зоне
    int bridges = 0;
    for (const Road& r : L.roads) if (r.bridge && r.kind <= 5 && inPlay(r.pts.front(), 6.0f) && inPlay(r.pts.back(), 6.0f) && r.len > 20.0f && onWater((r.pts.front().x + r.pts.back().x) * 0.5f, (r.pts.front().z + r.pts.back().z) * 0.5f)) {
        V2 d; V2 p = along(r, r.len * 0.5f, d); want(p.x, p.z, true, "мост"); bridges++; }
    if (!gGraph) { buildGraph(); initPeople(); }
    int freeCells = 0; for (unsigned char v : seen) freeCells += v == 1;
    if (getenv("SHOPSIM_BERDUMP")) for (float dx = -12; dx <= 12; dx += 2) printf("BERDBG x=%.1f z=%.1f ber=%d city=%d inb=%d\n", L.station.x + dx, L.station.z, (int)blocked(BX + L.station.x + dx, BZ + L.station.z, 0.3f), (int)city.blocked(BX + L.station.x + dx, BZ + L.station.z, 0.3f), (int)city.insideBuilding(BX + L.station.x + dx, BZ + L.station.z));
    if (const char* dump = getenv("SHOPSIM_BERDUMP")) {          // карта проходимости картинкой: 1 точка = 0,5 м; белое - куда дошла волна
        FILE* f = fopen(dump, "wb");
        if (f) { fprintf(f, "P5\n%d %d\n255\n", W, H);
            for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { unsigned char v = seen[(size_t)j * W + i] == 1 ? 255 : cellAt(L.px0 + (i + 0.5f) * ST, L.pz0 + (j + 0.5f) * ST) ? 0 : 120; fputc(v, f); }
            fclose(f); }
    }
    printf("BERTEST checks=%d bad=%d walkroads=%d carroads=%d bridges=%d reach=%.0f m2 standers=%d %s\n", checks, bad, (int)gWalkRoads.size(), (int)gCarRoads.size(), bridges, freeCells * ST * ST, (int)gStand.size(), bad ? "FAIL" : "PASS");
    (void)carNear;
    return bad == 0;
}

void wheelMarks(Vector3 focus, float dt, std::vector<WheelMark>& out) {
    for (const Car& c : gCars) {
        if (c.road < 0 || c.v < 0.4f) continue;
        float x = BX + c.x, z = BZ + c.z;
        if (std::fabs(x - focus.x) > 26 || std::fabs(z - focus.z) > 26) continue;
        float fx = std::sin(c.yaw), fz = std::cos(c.yaw), wx = c.type == -2 ? 1.05f : 0.74f, len = std::max(0.35f, c.v * dt * 1.3f);
        for (int sgn = -1; sgn <= 1; sgn += 2) out.push_back({x + fz * wx * sgn - fx * 0.6f, z - fx * wx * sgn - fz * 0.6f, c.yaw, len});
    }
}
}  // namespace ber
