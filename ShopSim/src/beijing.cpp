// ShopSim, шаг 5.32: Пекин - загрузка карты, проходимость (в том числе проезды ворот), прохожие, машины, автобус, дорога в аэропорт.
// Основа та же, что у Берлина (berlin.cpp); здесь - части зданий с крышами и свои места.
#include "curbs.h"
#include "snow.h"
#include "beijing.h"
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

namespace bj {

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

// шаг 5.36: точка внутри контура реки или рва
bool inRiver(const Layout& L, float x, float z) {
    for (const Area& a : L.areas) {
        if (a.kind != 2 || a.surf != 9 || a.rings.empty()) continue;
        const auto& r = a.rings[0]; bool in = false; const size_t n = r.size();
        for (size_t i = 0; i < n; i++) { V2 p = r[i], q = r[(i + 1) % n]; if ((p.z > z) != (q.z > z) && x < p.x + (q.x - p.x) * (z - p.z) / (q.z - p.z)) in = !in; }
        if (in) return true;
    }
    return false;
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
    for (const Bld& b : L.blds) if (b.minh < 2.5f * SC) solid(b.rings);
    for (const Part& p : L.parts) if (p.minh < 2.5f * SC && p.h > 1.5f * SC) solid({p.ring});
    for (const Box& s : L.steles) solid({boxRing(s, -0.12f)});      // между стелами ходят: зазор 95 см
    for (const Pt& p : L.parked) { Box b{p.x, p.z, p.a, 2.2f, 0.95f}; solid({boxRing(b)}); }
    std::vector<std::vector<std::vector<V2>>> q;
    for (const Line& l : L.lines) if (l.kind < 3) thick(l.pts, l.kind == 0 ? 0.45f : 0.18f, q);       // 3 - ворота двора: проход открыт
    for (const Pt& p : L.huadeng) solid({circleRing(p.x, p.z, 0.45f, 8)});
    for (const Box& b : L.screens) solid({boxRing(b)});
    if (L.basket.k) solid({circleRing(L.basket.x, L.basket.z, L.basket.a, 16)});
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
    { std::vector<std::vector<std::vector<V2>>> q2;          // проходы сквозь здания (проезды ворот): в них ходят
      for (const Road& r : L.roads) if (r.bridge == 2) thick(r.pts, std::max(r.w * 0.5f, 1.5f), q2);
      for (auto& rg : q2) solid(rg, false); }
    { std::vector<std::vector<std::vector<V2>>> q3;          // шаг 5.36: проходы, пробитые в глухих стенах
      for (const auto& ps : L.passes) thick(ps, 0.75f, q3);
      for (auto& rg : q3) solid(rg, false); }
    // край: полоса шириной 20 м за игровой зоной закрыта
    for (int j = 0; j < gH; j++) for (int i = 0; i < gW; i++) {
        float x = gX0 + (i + 0.5f) * RES, z = gZ0 + (j + 0.5f) * RES;
        if (x < L.px0 || x > L.px1 || z < L.pz0 || z > L.pz1) cellSet(i, j, true);
    }
}
// шаг 5.36-5.37: проходы в стенах. Список проходов посчитан заранее и лежит в assets/beijing_gates.txt (по строке
// «x0 z0 x1 z1» в местных осях: отрезок сквозь преграду от одной свободной стороны до другой); при загрузке он только
// применяется (applyPass): стена или ограда поперёк прохода разрезается и получает ворота (высокая стена) или просвет
// со столбиками (низкая), а если преграда - постройка, на обе её стороны ставится портал ворот и между ними тёмный коридор.
// Сам список строит findPasses (запуск с BJ_BAKE=файл либо когда файла нет):
//   1) закрытые места - куда от метро не дойти вовсе: самая тонкая преграда до открытой земли (не через воду);
//   2) длинные обходы - по обе стороны тонкой преграды (до 4 м) земля открыта, но идти от одной стороны до другой
//      больше 90 м. Так у каждой длинной стены появляются ворота примерно через каждые 70-90 м.
struct Pass { V2 a, b; };
static void applyPass(Layout& L, const Pass& ps, std::vector<Line>& add) {
    const V2 pi = ps.a, po = ps.b;
    const float len = std::hypot(po.x - pi.x, po.z - pi.z);
    if (len < 0.4f) return;
    const float ux = (po.x - pi.x) / len, uz = (po.z - pi.z) / len, nx = -uz, nz = ux;
    int kindOut = 1;
    bool gate = false;
    // шаг 5.41: линии стен и оград режутся не в одной точке на оси прохода, а по всей его полосе: из каждой линии убирается
    // всё, что лежит внутри прямоугольника прохода (иначе стена, идущая под углом, или вторая стена того же угла двора
    // оставалась поперёк прохода). Ворота ставятся поперёк прохода в месте пересечения.
    std::vector<float> gateT;            // где вдоль прохода уже стоят ворота или просвет
    const float CW = 1.0f, CT0 = -0.8f, CT1 = len + 0.8f;
    const size_t nl = L.lines.size();
    for (size_t li = 0; li < nl; li++) {
        if (L.lines[li].kind >= 3) continue;
        const Line src = L.lines[li];
        std::vector<std::vector<V2>> pieces(1);
        float cutLen = 0, tSum = 0, axisT = 1e9f;
        for (size_t k = 0; k + 1 < src.pts.size(); k++) {
            const V2 a = src.pts[k], b = src.pts[k + 1];
            const float ex = b.x - a.x, ez = b.z - a.z, sl = std::hypot(ex, ez);
            if (pieces.back().empty()) pieces.back().push_back(a);
            if (sl < 1e-4f) continue;
            const float wA = (a.x - pi.x) * nx + (a.z - pi.z) * nz, wB = (b.x - pi.x) * nx + (b.z - pi.z) * nz;
            const float tA = (a.x - pi.x) * ux + (a.z - pi.z) * uz, tB = (b.x - pi.x) * ux + (b.z - pi.z) * uz;
            float lo = 0, hi = 1;
            auto clip = [&](float fa, float fb) {
                if (fa < 0 && fb < 0) { lo = 1; hi = 0; return; }
                if (fa >= 0 && fb >= 0) return;
                const float f = fa / (fa - fb);
                if (fa < 0) lo = std::max(lo, f); else hi = std::min(hi, f);
            };
            clip(wA + CW, wB + CW); clip(CW - wA, CW - wB); clip(tA - CT0, tB - CT0); clip(CT1 - tA, CT1 - tB);
            if (hi - lo <= 0 || (hi - lo) * sl < 0.05f) { pieces.back().push_back(b); continue; }
            // часть отрезка от lo до hi внутри полосы прохода: убираем
            if (lo * sl > 0.02f) pieces.back().push_back({a.x + ex * lo, a.z + ez * lo});
            pieces.emplace_back();
            if ((1 - hi) * sl > 0.02f) { pieces.back().push_back({a.x + ex * hi, a.z + ez * hi}); pieces.back().push_back(b); }
            const float c = (hi - lo) * sl; cutLen += c; tSum += (tA + (tB - tA) * (lo + hi) * 0.5f) * c;
            if (wA * wB <= 0 && std::fabs(wA - wB) > 1e-5f) { const float f = wA / (wA - wB); if (f >= lo && f <= hi) axisT = tA + (tB - tA) * f; }      // где линия пересекает саму ось прохода
        }
        if (cutLen < 0.05f) continue;
        bool first = true;
        for (auto& pc : pieces) {
            float pl = 0; for (size_t k = 0; k + 1 < pc.size(); k++) pl += std::hypot(pc[k + 1].x - pc[k].x, pc[k + 1].z - pc[k].z);
            if (pc.size() < 2 || pl < 0.12f) continue;
            Line l = src; l.pts = pc;
            if (first) { L.lines[li] = l; first = false; } else add.push_back(l);
        }
        if (first) { L.lines[li].pts.clear(); }                   // линия целиком внутри прохода
        const int srcKind = src.kind;
        float gt = axisT < 1e8f ? axisT : tSum / cutLen; gt = std::max(-0.3f, std::min(len + 0.3f, gt));
        if (srcKind == 2) kindOut = 0; else if (!gate) kindOut = 2;
        gate = true;
        bool dup = false; for (float o : gateT) dup = dup || std::fabs(o - gt) < 1.0f;
        gateT.push_back(gt);
        if (dup || cutLen < 0.6f) continue;                       // тут ворота уже стоят (двойная линия, угол двора) или задет только краешек
        Line g = src;
        if (srcKind == 2) { g.kind = 3; g.h = 2.6f; }             // стена любой высоты - ворота под козырьком: их видно издалека
        else { g.kind = 4; g.h = 1.0f; }                          // ограда, изгородь - просвет со столбиками
        const V2 c{pi.x + ux * gt, pi.z + uz * gt};
        g.pts = {{c.x - nx * CW, c.z - nz * CW}, {c.x + nx * CW, c.z + nz * CW}};
        add.push_back(g);
    }
    if (getenv("BJ_WALLDBG")) {
        auto dump = [&](const std::vector<V2>& r, const char* what, float h, int style) {
            const size_t n = r.size();
            for (size_t k = 0; k < n; k++) {
                const V2 a = r[k], b = r[(k + 1) % n]; const float ex = b.x - a.x, ez = b.z - a.z, den = ux * ez - uz * ex;
                if (std::fabs(den) < 1e-5f) continue;
                for (float w : {0.0f, -0.6f, 0.6f}) {
                    const float ox = pi.x + nx * w, oz = pi.z + nz * w;
                    const float t = ((a.x - ox) * ez - (a.z - oz) * ex) / den, u = ((a.x - ox) * uz - (a.z - oz) * ux) / den;
                    if (t > -1.5f && t < len + 1.5f && u >= 0 && u <= 1) printf("BJXING pass %.1f %.1f len %.1f: %s h=%.1f style=%d w=%.1f t=%.2f\n", pi.x, pi.z, len, what, h, style, w, t);
                }
            }
        };
        for (const Bld& b : L.blds) if (b.minh < 2.5f * SC) for (const auto& r : b.rings) dump(r, b.special ? "special" : "bld", b.h, b.style);
        for (const Part& p : L.parts) if (p.minh < 2.5f * SC && p.h > 1.5f * SC) dump(p.ring, "part", p.h, -1);
    }
    std::vector<V2> hole;
    if (len > 0.3f) {                   // преграда - постройка: порталы ворот на обеих её сторонах (шаг 5.41: и когда проход заодно пересёк линию стены)
        // шаг 5.41: точные места, где проход пересекает стены построек (контуры зданий и их частей): там в стенах
        // прорезается настоящий проём (сетку режет MeshBuilder::quad), а между крайними стенами строится коридор
        // Берётся всё, что попадает в полосу прохода (ширина 1.8 м, по длине - докуда доходит игрок): и стены поперёк,
        // и концы стен соседних домов, которые идут вдоль прохода и заходят в него сбоку.
        float tmin = 1e9f, tmax = -1e9f, amin = 1e9f, amax = -1e9f, cosMin = 1.0f, lowTop = 1e9f; int nx_ = 0;
        const float HWc = 0.9f, HT0 = -0.35f, HT1 = len + 0.35f;
        auto ringHit = [&](const std::vector<V2>& r, float top) {
            const size_t n = r.size();
            for (size_t k = 0; k < n; k++) {
                const V2 a = r[k], b = r[(k + 1) % n];
                const float ex = b.x - a.x, ez = b.z - a.z, sl = std::hypot(ex, ez);
                if (sl < 0.03f) continue;
                const float wA = (a.x - pi.x) * nx + (a.z - pi.z) * nz, wB = (b.x - pi.x) * nx + (b.z - pi.z) * nz;
                const float tA = (a.x - pi.x) * ux + (a.z - pi.z) * uz, tB = (b.x - pi.x) * ux + (b.z - pi.z) * uz;
                float lo = 0, hi = 1;
                auto clip = [&](float fa, float fb) {
                    if (fa < 0 && fb < 0) { lo = 1; hi = 0; return; }
                    if (fa >= 0 && fb >= 0) return;
                    const float f = fa / (fa - fb);
                    if (fa < 0) lo = std::max(lo, f); else hi = std::min(hi, f);
                };
                clip(wA + HWc, wB + HWc); clip(HWc - wA, HWc - wB); clip(tA - HT0, tB - HT0); clip(HT1 - tA, HT1 - tB);
                if (hi < lo || (hi - lo) * sl < 0.02f) continue;
                const float t0 = tA + (tB - tA) * lo, t1 = tA + (tB - tA) * hi;
                tmin = std::min(tmin, std::min(t0, t1)); tmax = std::max(tmax, std::max(t0, t1)); nx_++;
                if (wA * wB <= 0 && std::fabs(wA - wB) > 1e-5f) { const float f = wA / (wA - wB); if (f >= lo && f <= hi) { const float ta = tA + (tB - tA) * f; amin = std::min(amin, ta); amax = std::max(amax, ta); } }
                cosMin = std::min(cosMin, std::fabs(ux * ez - uz * ex) / sl);
                lowTop = std::min(lowTop, top);
            }
        };
        for (const Bld& b : L.blds) if (b.minh < 2.5f * SC && !b.special) for (const auto& r : b.rings) ringHit(r, std::max(2.6f, b.h));
        for (const Part& p : L.parts) if (p.minh < 2.5f * SC && p.h > 1.5f * SC) ringHit(p.ring, p.h);
        const bool exact = nx_ >= 1 && tmax - tmin > 0.05f;
        if (exact) hole = {{pi.x + ux * tmin, pi.z + uz * tmin}, {pi.x + ux * tmax, pi.z + uz * tmax}};
        if (amin > 1e8f) { amin = tmin; amax = tmax; }       // ось прохода стен не пересекает (срезан угол дома): ворота по краям проёма
        for (int side = 0; side < 2 && (exact || (!gate && len > 0.9f)); side++) {
            V2 p = side ? po : pi; const float dx = side ? -ux : ux, dz = side ? -uz : uz;
            if (exact) { bool near = false; for (float gt : gateT) near = near || std::fabs(gt - (side ? amax : amin)) < 0.7f; if (near) continue; }      // рядом уже ворота в стене двора: вторые не ставим
            if (exact) { const float t = side ? amax + 0.16f : amin - 0.16f; p = {pi.x + ux * t, pi.z + uz * t}; }      // ворота вплотную перед стеной
            else {
                for (float t = 0; t < len; t += 0.05f) { if (cellGet((int)std::floor((p.x + dx * 0.05f - gX0) / RES), (int)std::floor((p.z + dz * 0.05f - gZ0) / RES))) break; p.x += dx * 0.05f; p.z += dz * 0.05f; }
                p.x -= dx * 0.16f; p.z -= dz * 0.16f;       // ворота чуть перед стеной: столбы и перекладина не тонут в ней
            }
            Line g; g.kind = 3; g.h = exact ? -2.0f : -1.0f;          // h < 0: портал; -1 - тёмный проём (стену не разрезать), -2 - сквозной проём
            g.pts = side ? std::vector<V2>{{p.x + nx * 1.0f, p.z + nz * 1.0f}, {p.x - nx * 1.0f, p.z - nz * 1.0f}} : std::vector<V2>{{p.x - nx * 1.0f, p.z - nz * 1.0f}, {p.x + nx * 1.0f, p.z + nz * 1.0f}};
            add.push_back(g);
        }
        if (getenv("BJ_WALLDBG") && !exact) {
            const float mx = (pi.x + po.x) * 0.5f, mz = (pi.z + po.z) * 0.5f;
            for (const Bld& b : L.blds) if (mx > b.minx - 3 && mx < b.maxx + 3 && mz > b.minz - 3 && mz < b.maxz + 3) printf("BJHOLE near bld style=%d special=%d h=%.1f minh=%.1f rings=%d bbox %.1f %.1f %.1f %.1f\n", b.style, b.special, b.h, b.minh, (int)b.rings.size(), b.minx, b.minz, b.maxx, b.maxz);
            for (const Part& q : L.parts) for (V2 v : q.ring) if (std::hypot(v.x - mx, v.z - mz) < 6) { printf("BJHOLE near part h=%.1f minh=%.1f\n", q.h, q.minh); break; }
            for (const Line& l : L.lines) for (V2 v : l.pts) if (std::hypot(v.x - mx, v.z - mz) < 6) { printf("BJHOLE near line kind=%d h=%.1f n=%d\n", l.kind, l.h, (int)l.pts.size()); break; }
            for (const Road& r : L.roads) if (r.bridge) for (V2 v : r.pts) if (std::hypot(v.x - mx, v.z - mz) < 8) { printf("BJHOLE near bridge road kind=%d bridge=%d w=%.1f\n", r.kind, r.bridge, r.w); break; }
        }
        if (getenv("BJ_WALLDBG")) printf("BJHOLE at %.1f %.1f exact=%d walls=%d depth=%.2f cos=%.2f lowtop=%.1f passlen=%.1f\n", pi.x, pi.z, (int)exact, nx_, exact ? tmax - tmin : 0.0f, cosMin, lowTop > 1e8f ? -1.0f : lowTop, len);
    }
    L.passHole.push_back(hole);
    L.passes.push_back({{pi.x - ux * 0.6f, pi.z - uz * 0.6f}, {po.x + ux * 0.6f, po.z + uz * 0.6f}});
    L.passKind.push_back(gate ? kindOut : 1);
    if (getenv("BJ_WALLDBG")) printf("BJGATE %s at %.1f %.1f dir %.2f %.2f len %.1f\n", gate ? (kindOut == 0 ? "wall" : "gap") : "portal", pi.x, pi.z, ux, uz, len);
}
static int findPasses(Layout& L, std::vector<Pass>& out, int& left, bool deep) {
    const int W = gW / 2, H = gH / 2; const float R2 = RES * 2;
    if (W < 8 || H < 8) return 0;
    std::vector<unsigned char> st((size_t)W * H, 0);              // 0 занято, 1 свободно, 2 дошли, 3 закрытое (разобрано), 4 закрытое (текущее), 5 вода
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++)
        st[(size_t)j * W + i] = !(cellGet(2 * i, 2 * j) || cellGet(2 * i + 1, 2 * j) || cellGet(2 * i, 2 * j + 1) || cellGet(2 * i + 1, 2 * j + 1));
    for (const Area& a : L.areas) if (a.kind == 2)
        scan(a.rings, gX0, gZ0, R2, W, H, [&](int i0, int i1, int j) { for (int i = std::max(0, i0 - 1); i <= std::min(W - 1, i1 + 1); i++) if (!st[(size_t)j * W + i]) st[(size_t)j * W + i] = 5; });
    {   // проезжая часть: ворота на неё не открываются (иначе ограда посреди проспекта получила бы калитки)
        std::vector<std::vector<std::vector<V2>>> q;
        for (const Road& r : L.roads) if (r.kind <= 3 && !r.bridge) thick(r.pts, std::max(1.0f, r.w * 0.5f - 3.0f), q);
        for (auto& rg : q) scan(rg, gX0, gZ0, R2, W, H, [&](int i0, int i1, int j) { for (int i = std::max(0, i0); i <= std::min(W - 1, i1); i++) st[(size_t)j * W + i] |= 64; });
    }
    auto idx = [&](float x, float z, int& i, int& j) { i = (int)std::floor((x - gX0) / R2); j = (int)std::floor((z - gZ0) / R2); return i >= 0 && j >= 0 && i < W && j < H; };
    auto cen = [&](int c) { return V2{gX0 + (c % W + 0.5f) * R2, gZ0 + (c / W + 0.5f) * R2}; };
    auto S = [&](int c) { return (unsigned char)(st[(size_t)c] & 63); };
    auto setS = [&](int c, unsigned char v) { st[(size_t)c] = (unsigned char)((st[(size_t)c] & 64) | v); };
    std::vector<int> q;
    std::vector<int> dist((size_t)W * H, -1);
    auto flood = [&](int start, unsigned char from, unsigned char to, bool withDist) {
        size_t head = q.size(); q.push_back(start); setS(start, to); size_t cnt = 0;
        if (withDist) dist[(size_t)start] = 0;
        while (head < q.size()) {
            int c = q[head++], ci = c % W, cj = c / W; cnt++;
            const int nb[4] = {ci > 0 ? c - 1 : -1, ci < W - 1 ? c + 1 : -1, cj > 0 ? c - W : -1, cj < H - 1 ? c + W : -1};
            for (int n : nb) if (n >= 0 && S(n) == from) { setS(n, to); if (withDist) dist[(size_t)n] = dist[(size_t)c] + 1; q.push_back(n); }
        }
        return cnt;
    };
    {   // от метро: ближайшая свободная клетка
        int si, sj, seed = -1; idx(L.station.x, L.station.z, si, sj);
        for (int r = 0; r < 80 && seed < 0; r++) for (int dj = -r; dj <= r && seed < 0; dj++) for (int di = -r; di <= r; di++) {
            int i = si + di, j = sj + dj;
            if (i >= 0 && j >= 0 && i < W && j < H && S(j * W + i) == 1) { seed = j * W + i; break; }
        }
        if (seed < 0) return 0;
        flood(seed, 1, 2, true); q.clear();
    }
    const size_t out0 = out.size();
    left = 0;
    // ---- 1. закрытые места
    std::vector<int> par((size_t)W * H, -2);                       // тоннель: откуда пришли (-2 не были)
    std::vector<int> tq, touched;
    for (int c0 = 0; c0 < W * H; c0++) {
        if (S(c0) != 1) continue;
        q.clear();
        const size_t cells = flood(c0, 1, 4, false);
        const float area = cells * R2 * R2;
        bool done = area < 20.0f;
        const int DEPTH = area >= 150.0f ? 24 : 8;                 // большой двор открывается и сквозь постройку толщиной до 12 м
        if (!done) {
            tq.clear(); touched.clear();
            std::vector<int> depth;
            for (int c : q) { par[(size_t)c] = -1; touched.push_back(c); tq.push_back(c); }
            depth.assign(tq.size(), 0);
            int hit = -1;
            for (size_t head = 0; head < tq.size() && hit < 0; head++) {
                const int c = tq[head], ci = c % W, cj = c / W, d = depth[head];
                const int nb[4] = {ci > 0 ? c - 1 : -1, ci < W - 1 ? c + 1 : -1, cj > 0 ? c - W : -1, cj < H - 1 ? c + W : -1};
                for (int n : nb) {
                    if (n < 0 || par[(size_t)n] != -2) continue;
                    const unsigned char s = S(n);
                    if (s == 2 && d > 0) { par[(size_t)n] = c; touched.push_back(n); hit = n; break; }
                    if (s != 0 || d >= DEPTH) continue;
                    par[(size_t)n] = c; touched.push_back(n); tq.push_back(n); depth.push_back(d + 1);
                }
            }
            if (hit >= 0) {
                int in = hit; while (par[(size_t)in] >= 0 && S(in) != 4) in = par[(size_t)in];
                V2 po = cen(hit), pi = cen(in);
                auto edge = [&](V2 p) { return p.x < L.px0 + 3.0f || p.x > L.px1 - 3.0f || p.z < L.pz0 + 3.0f || p.z > L.pz1 - 3.0f; };
                if (std::hypot(po.x - pi.x, po.z - pi.z) > 0.4f && !edge(pi) && !edge(po)) { out.push_back({pi, po}); done = true; }
            }
            for (int c : touched) par[(size_t)c] = -2;
            if (!done) { left++; if (getenv("BJ_WALLDBG")) { V2 p = cen(c0); printf("BJCLOSED at %.0f %.0f area=%.0f\n", p.x, p.z, area); } }
        }
        for (int c : q) setS(c, 3);
    }
    // ---- 2. длинные обходы вокруг тонких преград (только при подготовке списка: это долго)
    struct Cand { int a, b, k; };
    std::vector<Cand> cands;
    if (deep) {
        const int T = 8, DET = (int)(80.0f / R2);
        const int DI[4] = {1, -1, 0, 0}, DJ[4] = {0, 0, 1, -1};
        auto roomy = [&](int c, int d) {          // по бокам от клетки тоже свободно: проход не упирается в щель
            const int ci = c % W, cj = c / W;
            for (int sd = -2; sd <= 2; sd++) { int i = ci + DJ[d] * sd, j = cj + DI[d] * sd; if (i < 0 || j < 0 || i >= W || j >= H) return false; const unsigned char v = st[(size_t)j * W + i]; if ((v & 63) != 2) return false; }
            return true;
        };
        std::vector<int> stamp((size_t)W * H, 0), bq, bd;
        int stampNo = 0;
        auto reach = [&](int from, int to) {      // можно ли дойти от from до to короче, чем за DET клеток
            stampNo++; bq.clear(); bd.clear(); bq.push_back(from); bd.push_back(0); stamp[(size_t)from] = stampNo;
            for (size_t head = 0; head < bq.size(); head++) {
                const int c = bq[head], dd = bd[head], ci = c % W, cj = c / W;
                if (c == to) return true;
                if (dd >= DET) continue;
                const int nb[4] = {ci > 0 ? c - 1 : -1, ci < W - 1 ? c + 1 : -1, cj > 0 ? c - W : -1, cj < H - 1 ? c + W : -1};
                for (int n : nb) if (n >= 0 && stamp[(size_t)n] != stampNo && S(n) == 2) { stamp[(size_t)n] = stampNo; bq.push_back(n); bd.push_back(dd + 1); }
            }
            return false;
        };
        if (const char* pe = getenv("BJ_PROBE")) {       // отладка: состояние клеток по вертикали через точку "x z"
            float px = 0, pz = 0; sscanf(pe, "%f %f", &px, &pz); int pi, pj; idx(px, pz, pi, pj);
            for (int dj = -14; dj <= 14; dj++) { int c = (pj + dj) * W + pi; printf("BJPROBE z=%.2f st=%d road=%d dist=%d\n", gZ0 + (pj + dj + 0.5f) * R2, (int)S(c), (st[(size_t)c] & 64) ? 1 : 0, dist[(size_t)c]); }
        }
        for (int j = 2; j < H - 2; j++) for (int i = 2; i < W - 2; i++) {
            const int c = j * W + i;
            if (S(c) != 2) continue;
            for (int d = 0; d < 4; d += 2) {                           // вправо и вниз: пара найдётся с одной из сторон
                if (d == 0 ? (j % 6 != 0) : (i % 6 != 0)) continue;    // проба через каждые 3 м вдоль преграды
                int n = c + DI[d] + DJ[d] * W;
                if (S(n) != 0) continue;
                int b = -1, kk = 0;
                for (int k = 2; k <= T + 1; k++) {
                    const int ii = i + DI[d] * k, jj = j + DJ[d] * k;
                    if (ii < 2 || jj < 2 || ii >= W - 2 || jj >= H - 2) break;
                    const int m = jj * W + ii; const unsigned char sv = S(m);
                    if (sv == 0) continue;
                    if (sv == 2) { b = m; kk = k; }
                    break;
                }
                if (b < 0 || !roomy(c, d) || !roomy(b, d)) continue;
                if ((st[(size_t)c] & 64) && (st[(size_t)b] & 64)) continue;      // по обе стороны проезжая часть: ограда посреди проспекта остаётся целой
                if (reach(c, b)) continue;
                cands.push_back({c, b, kk});
            }
        }
        std::sort(cands.begin(), cands.end(), [](const Cand& x, const Cand& y) { return x.k != y.k ? x.k < y.k : x.a < y.a; });
        std::vector<V2> chosen;
        for (const Cand& cd : cands) {
            V2 pa = cen(cd.a), pb = cen(cd.b);
            bool far = true;
            for (V2 o : chosen) if (std::hypot(o.x - pa.x, o.z - pa.z) < 60.0f) { far = false; break; }
            if (!far) continue;
            chosen.push_back(pa);
            out.push_back({pa, pb});
        }
    }
    if (getenv("BJ_WALLDBG")) printf("BJFIND closed-left %d, detour candidates %d, new passes %d\n", left, (int)cands.size(), (int)(out.size() - out0));
    return (int)(out.size() - out0);
}
// отладка (BJ_DUMP=файл.ppm): карта проходимости, 1 м на точку - куда можно дойти от метро, стены и ворота
static void dumpRaster(const Layout& L, const char* path) {
    const int W = gW / 4, H = gH / 4;
    std::vector<unsigned char> st((size_t)W * H, 0), px((size_t)W * H * 3, 0);
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { int n = 0; for (int a = 0; a < 4; a++) for (int b = 0; b < 4; b++) n += cellGet(4 * i + a, 4 * j + b); st[(size_t)j * W + i] = n <= 4; }
    std::vector<int> q;
    int si = (int)((L.station.x - gX0) / 1.0f), sj = (int)((L.station.z - gZ0) / 1.0f), seed = -1;
    for (int r = 0; r < 40 && seed < 0; r++) for (int dj = -r; dj <= r && seed < 0; dj++) for (int di = -r; di <= r; di++) { int i = si + di, j = sj + dj; if (i >= 0 && j >= 0 && i < W && j < H && st[(size_t)j * W + i] == 1) { seed = j * W + i; break; } }
    if (seed >= 0) { q.push_back(seed); st[(size_t)seed] = 2;
        for (size_t h = 0; h < q.size(); h++) { int c = q[h], ci = c % W, cj = c / W; const int nb[4] = {ci > 0 ? c - 1 : -1, ci < W - 1 ? c + 1 : -1, cj > 0 ? c - W : -1, cj < H - 1 ? c + W : -1};
            for (int n : nb) if (n >= 0 && st[(size_t)n] == 1) { st[(size_t)n] = 2; q.push_back(n); } } }
    auto set = [&](int i, int j, int r, int g, int b) { if (i < 0 || j < 0 || i >= W || j >= H) return; unsigned char* p = &px[((size_t)j * W + i) * 3]; p[0] = (unsigned char)r; p[1] = (unsigned char)g; p[2] = (unsigned char)b; };
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { unsigned char s = st[(size_t)j * W + i]; if (s == 2) set(i, j, 235, 235, 235); else if (s == 1) set(i, j, 230, 90, 90); else set(i, j, 70, 70, 76); }
    for (const Area& a : L.areas) if (a.kind == 2) scan(a.rings, gX0, gZ0, 1.0f, W, H, [&](int i0, int i1, int j) { for (int i = std::max(0, i0); i <= std::min(W - 1, i1); i++) if (st[(size_t)j * W + i] == 0) set(i, j, 90, 140, 220); });
    for (const Line& l : L.lines) for (size_t k = 0; k + 1 < l.pts.size(); k++) {
        V2 a = l.pts[k], b = l.pts[k + 1]; float len = std::hypot(b.x - a.x, b.z - a.z); int n = std::max(1, (int)(len * 2));
        for (int t = 0; t <= n; t++) { float x = a.x + (b.x - a.x) * t / n, z = a.z + (b.z - a.z) * t / n; int i = (int)(x - gX0), j = (int)(z - gZ0);
            if (l.kind >= 3) { for (int d = -1; d <= 1; d++) for (int e = -1; e <= 1; e++) set(i + d, j + e, l.kind == 4 ? 200 : 0, l.kind == 4 ? 0 : 200, l.kind == 4 ? 220 : 0); } else if (l.kind == 2) set(i, j, 240, 140, 0); else set(i, j, 200, 200, 0); }
    }
    FILE* f = fopen(path, "wb"); if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", W, H); fwrite(px.data(), 1, px.size(), f); fclose(f);
    printf("BJDUMP %s %dx%d origin %.0f %.0f\n", path, W, H, gX0, gZ0);
}
static bool cellAt(float x, float z) { return cellGet((int)std::floor((x - gX0) / RES), (int)std::floor((z - gZ0) / RES)); }
#include "streets.inc"
bool blocked(float wx, float wz, float r) {
    if (!gL.ok) return true;
    float x = wx - JX, z = wz - JZ;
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

static std::vector<unsigned char> lawnGrid(float& x0, float& z0, int& w, int& h);
// ---------------------------------------------------------------- чтение beijing.txt
static std::vector<std::vector<V2>> readRings(std::istringstream& ss, int n) {
    std::vector<std::vector<V2>> rs;
    for (int i = 0; i < n; i++) { int m = 0; ss >> m; std::vector<V2> r((size_t)std::max(0, m)); for (V2& p : r) ss >> p.x >> p.z; rs.push_back(std::move(r)); }
    return rs;
}
static std::string rest(std::istringstream& ss) { std::string s; std::getline(ss, s); size_t a = s.find_first_not_of(' '); return a == std::string::npos ? "" : s.substr(a); }
static bool nearShop(float, float, float) { return false; }
bool load(const std::string& assets) {
    Layout& L = gL;
    std::string fileText;
    if (!plat::readText((assets + "beijing.txt").c_str(), fileText)) return false;      // на телефоне файл лежит внутри APK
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
        else if (t == "BP") { Part p; int n = 0, c[6] = {200, 200, 200, 150, 150, 150}; ss >> p.h >> p.minh >> p.shape >> p.rh >> p.dir >> p.along >> c[0] >> c[1] >> c[2] >> c[3] >> c[4] >> c[5] >> n;
                              p.wall = {(unsigned char)c[0], (unsigned char)c[1], (unsigned char)c[2], 255}; p.roof = {(unsigned char)c[3], (unsigned char)c[4], (unsigned char)c[5], 255};
                              p.ring.resize((size_t)std::max(0, n)); for (V2& q : p.ring) ss >> q.x >> q.z; if (p.ring.size() >= 3) L.parts.push_back(std::move(p)); }
        else if (t == "HC") { Pt p; ss >> p.x >> p.z; L.columns.push_back(p); }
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
    // фонарей на карте мало: ставим их вдоль проезжих улиц через 38 м по обеим сторонам
    if (L.lamps.size() < 400) {
        int k = 0;
        for (const Road& r : L.roads) {
            if (r.kind > 2 || r.bridge) continue;
            float acc = 19.0f;
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                V2 p = r.pts[i], q = r.pts[i + 1]; float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz); if (len < 0.5f) continue;
                for (; acc < len; acc += 38.0f, k++) { float sg = k % 2 ? 1.0f : -1.0f, off = r.w * 0.5f + 0.5f;
                    L.lamps.push_back({p.x + dx * acc / len - dz / len * off * sg, p.z + dz * acc / len + dx / len * off * sg, 0, 0}); }
                acc -= len;
            }
        }
    }
    // станция: выход A станции «Тяньаньмэнь-Восток»
    L.station = {210.0f * SC, -286.0f * SC};
    float bd = 1e9f;
    for (const Label& u : L.subway) { float d = std::hypot(u.x - 210.0f * SC, u.z + 286.0f * SC); if (d < bd) { bd = d; L.station = {u.x, u.z}; } }
    static const struct { float x, z; const char* t; } NAMES[] = {
        {0, -40, "Площадь Тяньаньмэнь"}, {-9, -367, "Ворота Тяньаньмэнь"}, {-9, -560, "Ворота Дуаньмэнь"}, {-9, -940, "Ворота Умэнь · Запретный город"},
        {-240, 20, "Дом народных собраний"}, {250, 30, "Национальный музей Китая"}, {0, 250, "Мавзолей Мао Цзэдуна"}, {0, 90, "Памятник народным героям"},
        {0, 520, "Ворота Чжэнъянмэнь"}, {0, 700, "Башня Цяньмэнь"}, {-230, -480, "Парк Чжуншань"}, {230, -560, "Храм предков · Дворец культуры трудящихся"},
        {-640, 60, "Большой национальный театр"}, {0, -245, "Проспект Чанъаньцзе"},
    };
    for (auto& nm : NAMES) L.labels.push_back({nm.x * SC, nm.z * SC, nm.t, 1});
    L.labels.push_back({L.station.x, L.station.z + 8.0f, "Метро «Тяньаньмэнь-Восток» — в аэропорт", 2});
    {   // шаг 5.33: подпись бамбуковой рощи - у самого большого её участка
        float best = 0; V2 bp{0, 0};
        for (const Area& a : L.areas) {
            if (a.kind != 1 || a.rings.empty()) continue;
            float cx = 0, cz = 0, ar = 0; const auto& r = a.rings[0];
            for (size_t i = 0; i < r.size(); i++) { cx += r[i].x; cz += r[i].z; ar += r[i].x * r[(i + 1) % r.size()].z - r[(i + 1) % r.size()].x * r[i].z; }
            cx /= r.size(); cz /= r.size(); ar = std::fabs(ar) * 0.5f;
            if (cx > BAMBOO_X0 && cx < BAMBOO_X1 && cz > BAMBOO_Z0 && cz < BAMBOO_Z1 && ar > best) { best = ar; bp = {cx, cz}; }
        }
        if (best > 0) { L.labels.push_back({bp.x, bp.z, "Бамбуковая роща", 2}); L.bamboo = bp; }
    }
    // шаг 5.37: «старая торговая улочка» (чужая модель целого квартала) убрана, на её месте снова газон
    {   // шаг 5.34: убранство площади - парадные фонари рядами, два экрана, клумба с корзиной
        streetSegs(L);
        auto freeSpot = [&](float x, float z, float r) {
            if (nearStreet(x, z, r)) return false;
            for (const Bld& b : L.blds) if (x > b.minx - r && x < b.maxx + r && z > b.minz - r && z < b.maxz + r) return false;
            for (const Part& p : L.parts) for (V2 q : p.ring) if (std::hypot(q.x - x, q.z - z) < r + 3.0f) return false;
            return true;
        };
        for (float sx : {-1.0f, 1.0f}) for (float z = -118.0f; z <= 122.0f; z += 24.0f) { float x = sx * 82.0f; if (freeSpot(x, z, 2.0f)) L.huadeng.push_back({x, z, 0, 0}); }
        for (float sx : {-1.0f, 1.0f}) for (float z = -100.0f; z <= 20.0f; z += 40.0f) { float x = sx * 30.0f; if (freeSpot(x, z, 2.0f)) L.huadeng.push_back({x, z, 0, 0}); }
        for (float sx : {-1.0f, 1.0f}) { Box b{sx * 56.0f, -34.0f, 1.5707963f, 11.0f, 0.7f}; if (freeSpot(b.x, b.z, 12.0f)) L.screens.push_back(b); }
        if (freeSpot(0.0f, -62.0f, 9.0f)) L.basket = {0.0f, -62.0f, 7.5f, 1};
        for (float sx : {-1.0f, 1.0f}) for (float z = -106.0f; z <= 14.0f; z += 20.0f) { float x = sx * 68.0f; if (freeSpot(x, z, 1.5f)) L.flags.push_back({x, z, 0, 1}); }      // ряды флагов по сторонам площади
        auto prune = [&](std::vector<Pt>& v) { v.erase(std::remove_if(v.begin(), v.end(), [&](const Pt& p) { if (L.basket.k && std::hypot(p.x - L.basket.x, p.z - L.basket.z) < 9.0f) return true;
            for (const Box& b : L.screens) if (std::fabs(p.x - b.x) < 2.0f && std::fabs(p.z - b.z) < 12.5f) return true; return false; }), v.end()); };
        prune(L.trees); prune(L.lamps);
    }
    L.ok = true;
    streetsPre(L);           // шаг 5.34: дорожки и уличная мелочь - прочь с проезжей части
    buildRaster();
    {   // шаг 5.36-5.37: проходы в стенах - готовый список из beijing_gates.txt (или расчёт, если файла нет)
        std::vector<Pass> list; int left = 0; bool baked = false;
        const char* bake = getenv("BJ_BAKE");
        std::string gt;
        if (!bake && plat::readText((assets + "beijing_gates.txt").c_str(), gt)) {
            std::istringstream gs(gt); Pass ps;
            while (gs >> ps.a.x >> ps.a.z >> ps.b.x >> ps.b.z) list.push_back(ps);
            baked = !list.empty();
        }
        if (baked) {
            std::vector<Line> add;
            for (const Pass& ps : list) { applyPass(L, ps, add); for (Line& l : add) L.lines.push_back(std::move(l)); add.clear(); }
            buildRaster();
        } else {
            for (int pass = 0; pass < 16; pass++) {
                std::vector<Pass> found;
                if (!findPasses(L, found, left, bake != nullptr)) break;
                std::vector<Line> add;
                for (const Pass& ps : found) { applyPass(L, ps, add); list.push_back(ps); for (Line& l : add) L.lines.push_back(std::move(l)); add.clear(); }
                buildRaster();
            }
            if (bake) { FILE* f = fopen(bake, "w"); if (f) { for (const Pass& ps : list) fprintf(f, "%.2f %.2f %.2f %.2f\n", ps.a.x, ps.a.z, ps.b.x, ps.b.z); fclose(f); } }
        }
        int kinds[3] = {0, 0, 0}; for (int k : L.passKind) if (k >= 0 && k < 3) kinds[k]++;
        printf("BEIJING walls: passes %d (gates %d, portals %d, gaps %d)%s, closed places left %d\n", (int)L.passes.size(), kinds[0], kinds[1], kinds[2], baked ? " from file" : " computed", left);
        // шаг 5.41: в проходе ничего не стоит: дерево, фонарь, урна или скамья, оказавшиеся в полосе прохода, убираются
        // (раньше они оставались на виду, а столкновение с ними проход снимал)
        { int gone = 0;
          auto clearPts = [&](std::vector<Pt>& v, float r) {
              for (size_t i = 0; i < v.size();) {
                  bool in = false;
                  for (const auto& ps : L.passes) {
                      if (ps.size() < 2) continue;
                      const float dx = ps[1].x - ps[0].x, dz = ps[1].z - ps[0].z, len = std::hypot(dx, dz); if (len < 0.1f) continue;
                      const float t = ((v[i].x - ps[0].x) * dx + (v[i].z - ps[0].z) * dz) / len, w = (-(v[i].x - ps[0].x) * dz + (v[i].z - ps[0].z) * dx) / len;
                      if (t > -r && t < len + r && std::fabs(w) < 0.75f + r) { in = true; break; }
                  }
                  if (in) { v.erase(v.begin() + (long)i); gone++; } else i++;
              }
          };
          clearPts(L.trees, 0.32f); clearPts(L.lamps, 0.16f); clearPts(L.bins, 0.26f); clearPts(L.bollards, 0.4f); clearPts(L.flags, 0.16f);
          clearPts(L.signals, 0.16f); clearPts(L.posts, 0.3f); clearPts(L.info, 0.3f); clearPts(L.benches, 0.6f);
          if (gone) { printf("BEIJING walls: objects removed from passes %d\n", gone); buildRaster(); } }
        if (const char* dp = getenv("BJ_DUMP")) dumpRaster(L, dp);
    }
    streetsPost(L);          // и тротуары вдоль улиц, где их нет на карте
    // точка прибытия: ближайшее свободное место на дорожке у входа на станцию (не на лестнице и не за её ограждением)
    { V2 best = L.station; float bd2 = 1e9f;
      for (const Road& r : L.roads) {
          if ((r.kind != 4 && r.kind != 5) || r.steps) continue;
          for (size_t i = 0; i + 1 < r.pts.size(); i++) {
              V2 p = r.pts[i], q = r.pts[i + 1]; float len = std::hypot(q.x - p.x, q.z - p.z);
              for (float t = 0; t <= len; t += 0.8f) { float x = p.x + (q.x - p.x) * t / std::max(len, 0.01f), z = p.z + (q.z - p.z) * t / std::max(len, 0.01f), d = std::hypot(x - L.station.x, z - L.station.z);
                  if (d > 3.0f && d < bd2 && !blocked(JX + x, JZ + z, 0.7f)) { bd2 = d; best = {x, z}; } }
          }
      }
      L.station = best; L.stationYaw = std::atan2(-9.0f * SC - best.x, -(-340.0f * SC - best.z)); }
    // ---- шаг 5.31: то, что ставится по свободным местам уже готовой карты проходимости
    auto freeNear = [&](float x, float z, float rmin, float rmax, float clear, V2& out) {
        for (float rr = rmin; rr <= rmax; rr += 0.7f) for (int k = 0; k < 16; k++) { float a = k * 0.3927f + rr, qx = x + std::cos(a) * rr, qz = z + std::sin(a) * rr;
            if (qx > L.px0 + 3 && qx < L.px1 - 3 && qz > L.pz0 + 3 && qz < L.pz1 - 3 && !blocked(JX + qx, JZ + qz, clear)) { out = {qx, qz}; return true; } }
        return false;
    };
    L.exits.push_back(L.station);
    for (const Label& u : L.subway) {           // у каждого входа в метро в игровой зоне - свой выезд в аэропорт
        if (L.exits.size() >= 9 || u.x < L.px0 + 8 || u.x > L.px1 - 8 || u.z < L.pz0 + 8 || u.z > L.pz1 - 8) continue;
        bool close = false; for (V2 e : L.exits) if (std::hypot(e.x - u.x, e.z - u.z) < 80.0f) close = true;
        V2 q; if (!close && freeNear(u.x, u.z, 2.2f, 9.0f, 0.7f, q)) L.exits.push_back(q);
    }
    { int moved = 0; for (size_t e = 1; e < L.exits.size(); e++) moved += snapToSidewalk(L, L.exits[e], 40.0f); printf("BEIJING exits on sidewalks: %d of %d\n", moved, (int)L.exits.size() - 1); }
    for (const Area& a : L.areas) {            // чаши фонтанов
        if (a.kind != 2 || a.surf == 9 || a.rings[0].size() < 8) continue;
        float cx = 0, cz = 0, r = 0; for (V2 p : a.rings[0]) { cx += p.x; cz += p.z; } cx /= a.rings[0].size(); cz /= a.rings[0].size();
        for (V2 p : a.rings[0]) r = std::max(r, std::hypot(p.x - cx, p.z - cz));
        if (r < 9.0f) { Pt b{cx, cz, r, 0}; b.k = inRiver(L, cx, cz) ? 1 : 0; L.basins.push_back(b); }      // k = 1: фонтан бьёт прямо из реки, чаши нет
    }
    { int nw = 0; for (const Pt& b : L.basins) { nw += b.k; if (getenv("BJ_WALLDBG")) printf("BJBASIN %.1f %.1f r=%.1f river=%d\n", b.x, b.z, b.a, b.k); } printf("BEIJING fountains: %d, in the river %d\n", (int)L.basins.size(), nw); }
    {   // фургоны с едой у главных мест
        const float WANT[6][2] = {{-150.0f, -210.0f}, {150.0f, -210.0f}, {-150.0f, 330.0f}, {150.0f, 330.0f}, {60.0f, 600.0f}, {-120.0f, -330.0f}};
        for (auto& w : WANT) { V2 q; if (!freeNear(w[0] * SC, w[1] * SC, 0.0f, 16.0f, 3.4f, q)) continue;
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
    printf("BEIJING: buildings %d, roads %d, areas %d, trees %d, lamps %d, benches %d, parts %d, labels %d, grid %dx%d\n", (int)L.blds.size(), (int)L.roads.size(), (int)L.areas.size(),
           (int)L.trees.size(), (int)L.lamps.size(), (int)L.benches.size(), (int)L.parts.size(), (int)L.labels.size(), gW, gH);
    return true;
}
const Layout& layout() { return gL; }
V2 nearestExit(float wx, float wz, float& dist) {
    V2 best = gL.station; dist = 1e9f;
    for (V2 e : gL.exits) { float d = std::hypot(JX + e.x - wx, JZ + e.z - wz); if (d < dist) { dist = d; best = e; } }
    return {JX + best.x, JZ + best.z};
}
V2 arrival(float& yaw) { yaw = gL.stationYaw; return {JX + gL.station.x, JZ + gL.station.z}; }
int takeFly() { int f = gFly; gFly = 0; return f; }
const std::string& prompt() { return gPrompt; }


// шаг 5.33: карта травы - газоны и лес без дорожек, площадей, домов и воды (клетка 1 м)
static std::vector<unsigned char> lawnGrid(float& x0, float& z0, int& w, int& h) {
    const Layout& L = gL;
    x0 = L.px0 - 170.0f; z0 = L.pz0 - 170.0f;
    w = (int)(L.px1 - L.px0 + 340.0f); h = (int)(L.pz1 - L.pz0 + 340.0f);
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
    if (L.basket.k) fill({circleRing(L.basket.x, L.basket.z, L.basket.a + 1.0f, 16)}, 0);
    for (const Pt& p : L.benches) fill({circleRing(p.x, p.z, 1.6f, 8)}, 0);
    for (const Pt& p : L.basins) fill({circleRing(p.x, p.z, p.a + 1.5f, 12)}, 0);
    for (const Pt& p : L.fountains) fill({circleRing(p.x, p.z, 3.0f, 10)}, 0);
    return c;
}
static void buildLawn() {
    float x0, z0; int w, h;
    std::vector<unsigned char> c = lawnGrid(x0, z0, w, h);
    int n = 0; for (unsigned char v : c) n += v;
    printf("%s grass cells=%d\n", "BEIJING", n);
    mdl::grassZoneMap(JX + x0, JZ + z0, w, h, 0, std::move(c));
}
// ---------------------------------------------------------------- деревья, фонари, скамейки, урны - готовыми моделями
void addModels() {
    const Layout& L = gL;
    if (!L.ok) return;
    buildLawn();
    static const char* TREE[6] = {"tree_b", "tree_e", "tree_b", "tree_e", "tree_c", "tree_a"};      // липа, клён, дуб и бук (как липа), платан (как клён), прочие, берёза
    uint32_t k = 0;
    for (const Pt& p : L.trees) {
        RNG rng(++k * 2654435761u);
        const char* nm = TREE[std::clamp(p.k, 0, 5)];
        if (!mdl::has(nm)) nm = "tree_a";
        if (!mdl::has(nm)) break;
        mdl::add(nm, JX + p.x, JZ + p.z, rng.range(0, 6.28f), p.a * rng.range(0.95f, 1.25f), rng.range(0.95f, 1.2f));
    }
    // лес Тиргартена: деревья внутри лесных участков, которых нет на карте поштучно (сетка 11 м со сдвигом)
    int extra = 0;
    for (const Area& a : L.areas) {
        if (a.kind != 1) continue;
        scan(a.rings, -760.0f, -900.0f, 11.0f, 140, 146, [&](int i0, int i1, int j) {
            for (int i = i0; i <= i1; i++) {
                RNG rng((uint32_t)(i * 7349 + j * 9151 + 17));
                float x = -760.0f + (i + 0.5f) * 11.0f + rng.range(-4.0f, 4.0f), z = -900.0f + (j + 0.5f) * 11.0f + rng.range(-4.0f, 4.0f);
                bool road = false;
                for (const Road& r : L.roads) { if (road) break; for (size_t q = 0; q + 1 < r.pts.size(); q++) { V2 p0 = r.pts[q], p1 = r.pts[q + 1];
                    float dx = p1.x - p0.x, dz = p1.z - p0.z, l2 = dx * dx + dz * dz, t = l2 > 1e-4f ? std::clamp(((x - p0.x) * dx + (z - p0.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
                    if (std::hypot(x - p0.x - dx * t, z - p0.z - dz * t) < r.w * 0.5f + 2.0f) { road = true; break; } } }
                if (road) continue;
                const char* nm = TREE[rng.irange(0, 4)];
                if (!mdl::has(nm)) continue;
                mdl::add(nm, JX + x, JZ + z, rng.range(0, 6.28f), rng.range(0.9f, 1.4f), rng.range(1.0f, 1.3f));
                if (x > L.px0 && x < L.px1 && z > L.pz0 && z < L.pz1) solid({circleRing(x, z, 0.32f, 8)});
                extra++;
            }
        });
    }
    // шаг 5.33: бамбуковая роща в парке у Запретного города (восточнее ворот Тяньаньмэнь): лесные участки парка
    // засажены бамбуком (модели из Free Bamboo Set), сетка 4 м со сдвигом; между стеблями можно ходить
    int bamboo = 0;
    if (mdl::has("bamboo_a") && mdl::has("bamboo_b") && mdl::has("bamboo_c")) {
        static const char* BN[3] = {"bamboo_a", "bamboo_b", "bamboo_c"};
        for (const Area& a : L.areas) {
            if (a.kind != 1 || a.rings.empty()) continue;
            float cx = 0, cz = 0; for (V2 p : a.rings[0]) { cx += p.x; cz += p.z; }
            cx /= a.rings[0].size(); cz /= a.rings[0].size();
            if (!(cx > BAMBOO_X0 && cx < BAMBOO_X1 && cz > BAMBOO_Z0 && cz < BAMBOO_Z1)) continue;
            scan(a.rings, BAMBOO_X0 - 20.0f, BAMBOO_Z0 - 20.0f, 4.0f, 120, 150, [&](int i0, int i1, int j) {
                for (int i = i0; i <= i1; i++) {
                    RNG rng((uint32_t)(i * 4513 + j * 7907 + 91));
                    float x = BAMBOO_X0 - 20.0f + (i + 0.5f) * 4.0f + rng.range(-1.5f, 1.5f), z = BAMBOO_Z0 - 20.0f + (j + 0.5f) * 4.0f + rng.range(-1.5f, 1.5f);
                    bool road = false;
                    for (const Road& r : L.roads) { if (road) break; for (size_t q = 0; q + 1 < r.pts.size(); q++) { V2 p0 = r.pts[q], p1 = r.pts[q + 1];
                        float dx = p1.x - p0.x, dz = p1.z - p0.z, l2 = dx * dx + dz * dz, t = l2 > 1e-4f ? std::clamp(((x - p0.x) * dx + (z - p0.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
                        if (std::hypot(x - p0.x - dx * t, z - p0.z - dz * t) < r.w * 0.5f + 1.2f) { road = true; break; } } }
                    if (road) continue;
                    mdl::add(BN[rng.irange(0, 2)], JX + x, JZ + z, rng.range(0, 6.28f), rng.range(0.8f, 1.25f), rng.range(0.9f, 1.2f));
                    if (x > L.px0 && x < L.px1 && z > L.pz0 && z < L.pz1) solid({circleRing(x, z, 0.2f, 6)});
                    if (mdl::has("bamboo_bush") && rng.f() < 0.22f) mdl::add("bamboo_bush", JX + x + rng.range(1.2f, 2.0f), JZ + z + rng.range(-2.0f, 2.0f), rng.range(0, 6.28f), rng.range(0.6f, 1.0f));
                    bamboo++;
                }
            });
        }
    }
    printf("BEIJING bamboo stalks=%d\n", bamboo);
    int outer = 0;
    const float HP = 1.5707963f;
    if (mdl::has("lamp_street")) for (const Pt& p : L.lamps) if (p.k == 0) mdl::add("lamp_street", JX + p.x, JZ + p.z, (float)((int)(p.x * 3 + p.z * 5) % 4) * HP, 0.9f);
    if (mdl::has("bench_street")) for (const Pt& p : L.benches) mdl::add("bench_street", JX + p.x, JZ + p.z, -p.a, 1.0f);
    if (mdl::has("bin_street")) for (const Pt& p : L.bins) mdl::add("bin_street", JX + p.x, JZ + p.z, 0, 0.7f);
    if (mdl::has("tlight")) for (const Pt& p : L.signals) mdl::add("tlight", JX + p.x, JZ + p.z, (float)((int)(p.x + p.z) % 4) * HP, 1.0f);
    // шаг 5.31: готовые модели - фонтаны, фургоны с едой, велосипеды у стоек
    if (mdl::has("ber_fountain")) {
        for (const Pt& p : L.basins) if (!p.k) mdl::add("ber_fountain", JX + p.x, JZ + p.z, 0, std::clamp(p.a / 3.4f, 0.7f, 1.5f));
        for (const Pt& p : L.fountains) mdl::add("ber_fountain", JX + p.x, JZ + p.z, 0, 0.55f);
    }
    if (mdl::has("ber_foodtruck")) for (const Pt& p : L.trucks) mdl::add("ber_foodtruck", JX + p.x, JZ + p.z, 0, 1.0f);
    if (mdl::has("ber_bike")) { int k = 0; for (const Pt& p : L.bikes) { k++; if (k % 5 == 4) continue; mdl::add("ber_bike", JX + p.x + 0.4f, JZ + p.z, (k % 2) * 3.14159f + 1.5708f, 1.0f); if (k % 3 == 0) mdl::add("ber_bike", JX + p.x - 0.4f, JZ + p.z, 1.5708f, 1.0f); } }
    printf("BEIJING models: trees %d + forest %d + outer %d, trucks %d, terraces %d, parked %d, exits %d\n", (int)L.trees.size(), extra, outer, (int)L.trucks.size(), (int)L.terraces.size(), (int)L.parked.size(), (int)L.exits.size());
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
    // туристы стоят и фотографируют: перед воротами Тяньаньмэнь, у флага, у памятника, у мавзолея
    auto group = [&](float x, float z, float lookX, float lookZ, int n, float spread) {
        for (int i = 0; i < n; i++) {
            float px = x + gRng.range(-spread, spread), pz = z + gRng.range(-spread, spread);
            if (blocked(JX + px, JZ + pz, 0.4f)) continue;
            gStand.push_back({px, pz, std::atan2(lookX - px, lookZ - pz) + gRng.range(-0.3f, 0.3f), gRng.f() < 0.5f ? 1 : 0, 54000u + (unsigned)gStand.size() * 61u, gRng.f() < 0.4f ? ppl::CLIP_TAKE : ppl::CLIP_IDLE});
        }
    };
    group(-9.0f * SC, -300.0f * SC, -9.0f * SC, -367.0f * SC, 14, 22.0f * SC); group(0.0f * SC, -150.0f * SC, 0.0f * SC, -174.0f * SC, 10, 14.0f * SC);
    group(0.0f * SC, 40.0f * SC, 0.0f * SC, 90.0f * SC, 10, 16.0f * SC); group(0.0f * SC, 190.0f * SC, 0.0f * SC, 250.0f * SC, 8, 14.0f * SC); group(0.0f * SC, 470.0f * SC, 0.0f * SC, 520.0f * SC, 8, 12.0f * SC);
    group(-9.0f * SC, -880.0f * SC, -9.0f * SC, -940.0f * SC, 8, 14.0f * SC);
    const Layout& L = gL;
    for (const Pt& t : L.trucks) {
        gStand.push_back({t.x + 2.3f, t.z + 0.4f, -1.5708f, 1, 55000u + (unsigned)t.k, ppl::CLIP_IDLE});
        gStand.push_back({t.x + 3.2f, t.z - 0.3f, -1.5708f, 0, 55100u + (unsigned)t.k * 7u, ppl::CLIP_IDLE});
    }
}
void addSnowZone(float cell) { if (gL.ok) snow::addZone(snowZone(gL, JX, JZ, cell)); }
void collect(std::vector<ppl::Inst>& out, Vector3 cam, float time, float dt, float hour) {
    const Layout& L = gL;
    if (!L.ok || !zone(cam.x, cam.z)) return;
    if (!gGraph) { buildGraph(); initPeople(); }
    V2 c = {cam.x - JX, cam.z - JZ};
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
        ppl::Inst I; I.pos = {JX + x, 0, JZ + z}; I.ang = std::atan2(d.x * w.fwd, d.z * w.fwd); I.sex = w.sex; I.look = w.look; I.old = w.old;
        I.clip = ppl::CLIP_WALK; I.t = time * w.speed / 1.3f + (float)(w.look % 7);
        out.push_back(I);
    }
    first = false;
    if (!night)
        for (const Stander& s : gStand) {
            if (std::hypot(s.x - c.x, s.z - c.z) > far) continue;
            ppl::Inst I; I.pos = {JX + s.x, 0, JZ + s.z}; I.ang = s.ang; I.sex = s.sex; I.look = s.look;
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
        if (std::hypot(p.x - (cam.x - JX), p.z - (cam.z - JZ)) > 170.0f) continue;
        traffic::ownSubmit(gCarTypes[(size_t)(p.k * 5 + 1) % gCarTypes.size()], JX + p.x, JZ + p.z, 1.5708f - p.a + ((p.k & 1) ? 3.14159f : 0.0f), 0, false);
    }
    static float lastT = -1; if (time == lastT) return; lastT = time;       // движение - один раз за кадр
    V2 cm = {cam.x - JX, cam.z - JZ}, pl = {player.x - JX, player.z - JZ};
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
        if (c.type == -2 && !(gRideBus >= 0 && &c == &gCars[(size_t)gRideBus])) mdl::dynAddOut(gBusId, MatrixMultiply(MatrixRotateY(c.yaw), MatrixTranslate(JX + c.x, 0, JZ + c.z)));
        else traffic::ownSubmit(c.type, JX + c.x, JZ + c.z, c.yaw, c.spin, false);
    }
    first = false;
}
bool debugRide() { for (size_t k = 0; k < gCars.size(); k++) if (gCars[k].type == -2 && gCars[k].road >= 0) { gRideBus = (int)k; return true; } return false; }
// шаг 5.36: салон верхней палубы автобуса, в котором едет игрок
bool cabinState(cabin::State& o) {
    if (gRideBus < 0 || gRideBus >= (int)gCars.size()) return false;
    const Car& b = gCars[(size_t)gRideBus];
    o = cabin::State{};
    o.kind = cabin::DECK; o.x = JX + b.x; o.y = 0; o.z = JZ + b.z; o.ang = b.yaw; o.hw = 1.56f; o.hl = 4.51f; o.h = 4.40f; o.speed = b.v;
    o.seat = Color{150, 44, 40, 255};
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
        gPrompt = stopped ? "выйти из автобуса" : b.req ? "автобус останавливается…" : *next ? TextFormat("автобус 1 · впереди «%s» · попросить остановку", next) : "автобус 1 · попросить остановку";
        if (in.act) {
            if (!stopped) { b.req = true; shop.notify("Водитель остановит автобус у обочины", 3.0f); return; }
            V2 out = {b.x - fz * 2.7f, b.z + fx * 2.7f};
            for (float rr = 0; rr < 8.0f; rr += 0.6f) { bool ok = false; for (int k = 0; k < 12 && !ok; k++) { float a = k * 0.5236f, qx = b.x - fz * 2.7f + std::cos(a) * rr, qz = b.z + fx * 2.7f + std::sin(a) * rr;
                if (!city.blocked(JX + qx, JZ + qz, 0.4f) && std::hypot(qx - b.x, qz - b.z) > 2.2f) { out = {qx, qz}; ok = true; } } if (ok) break; }
            in.player = {JX + out.x, 1.7f, JZ + out.z}; in.moved = true;
            gRideBus = -1; snd::play(snd::DOOR_CLOSE, 0.5f);
        }
        return;
    }
    float x = in.player.x - JX, z = in.player.z - JZ;
    struct Spot { float x, z, r; const char* text; const char* say; };
    const Spot SP[] = {
        {-9.0f * SC, -318.0f * SC, 7.0f, "Ворота Тяньаньмэнь: прочитать табличку", "Тяньаньмэнь — «Врата небесного спокойствия», 1420 год, главный вход в Императорский город. Через пять проездов можно пройти к Запретному городу"},
        {0.0f * SC, 62.0f * SC, 7.0f, "Памятник народным героям: прочитать табличку", "Памятник народным героям, 1958 год: гранитный обелиск высотой 38 метров в середине площади"},
        {0.0f * SC, 196.0f * SC, 7.0f, "Мавзолей: прочитать табличку", "Мавзолей Мао Цзэдуна, 1977 год. Стоит на главной оси города, между памятником и воротами Чжэнъянмэнь"},
        {-9.0f * SC, -905.0f * SC, 8.0f, "Ворота Умэнь: прочитать табличку", "Умэнь — Полуденные ворота, южный вход в Запретный город, 1420 год. Дальше — дворец-музей Гугун"},
    };
    int act = -1;
    for (size_t e = 0; e < L.exits.size() && act < 0; e++)
        if (std::hypot(x - L.exits[e].x, z - L.exits[e].z) < 3.4f) { act = 100; gPrompt = e == 0 ? "метро «Тяньаньмэнь-Восток»: в аэропорт и домой, в Самару (обратный билет у вас)" : "в аэропорт и домой, в Самару (обратный билет у вас)"; }
    for (size_t t = 0; t < L.trucks.size() && act < 0; t++)
        if (std::hypot(x - (L.trucks[t].x + 2.6f), z - L.trucks[t].z) < 2.6f) { act = 101; gPrompt = "уличная еда: цзяньбин и чай, 350 ₽"; }
    int busAt = -1;
    for (size_t k = 0; k < gCars.size() && act < 0; k++) { const Car& b = gCars[k];
        if (b.type == -2 && b.road >= 0 && b.wait > 0 && b.v < 0.3f && std::hypot(x - b.x, z - b.z) < 7.0f) { act = 102; busAt = (int)k; gPrompt = TextFormat("сесть в автобус 1, верхняя палуба · %d ₽", (int)BUS_FARE); } }
    for (int i = 0; act < 0 && i < 4; i++) if (std::hypot(x - SP[i].x, z - SP[i].z) < SP[i].r) { act = i; gPrompt = SP[i].text; }
    if (act < 0 || !in.act) return;
    if (act == 100) { gFly = 6; snd::play(snd::BEEP, 0.4f); shop.save(); return; }
    if (act == 102) {
        if (shop.money < (long long)BUS_FARE) { shop.notify("Не хватает денег на билет", 3.0f); snd::play(snd::WRONG, 0.5f); return; }
        shop.money -= (long long)BUS_FARE; gRideBus = busAt; gCars[(size_t)busAt].wait = std::max(gCars[(size_t)busAt].wait, 2.5f); gCars[(size_t)busAt].req = false;
        snd::play(snd::BEEP, 0.6f);
        shop.notify(TextFormat("Автобус 1, билет %d ₽. Вы на открытой верхней палубе. E — попросить остановку или выйти на остановке", (int)BUS_FARE), 7.0f);
        return;
    }
    if (act == 101) {
        if (shop.money < 350) { shop.notify("Не хватает денег", 3.0f); snd::play(snd::WRONG, 0.5f); return; }
        shop.money -= 350; snd::play(snd::COIN, 0.6f); shop.notify("Блинчик цзяньбин и жасминовый чай: −350 ₽. Вкусно!", 4.0f); return;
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
    for (const Bld& b : L.blds) fill(b.rings, b.style == 8 ? Color{200, 84, 64, 255} : b.style == 9 ? Color{164, 166, 172, 255} : Color{222, 204, 170, 255});
    for (const Part& p : L.parts) if (p.minh < 2.5f * SC) fill({p.ring}, Color{214, 96, 70, 255});
    // шаг 5.37: стены дворов и проходы в них - на карте видно, где можно пройти (зелёная метка)
    auto dot = [&](float x, float z, int r, Color c) { int ci = (int)((x - x0) / res), cj = (int)((z - z0) / res); for (int j = cj - r; j <= cj + r; j++) for (int i = ci - r; i <= ci + r; i++) if (i >= 0 && j >= 0 && i < w && j < h) px[(size_t)j * w + i] = c; };
    for (const Line& l : L.lines) if (l.kind == 2 && l.h >= 1.0f) for (size_t i = 0; i + 1 < l.pts.size(); i++) {
        const float len = std::hypot(l.pts[i + 1].x - l.pts[i].x, l.pts[i + 1].z - l.pts[i].z); const int n = std::max(1, (int)(len / (res * 0.7f)));
        for (int k = 0; k <= n; k++) dot(l.pts[i].x + (l.pts[i + 1].x - l.pts[i].x) * k / n, l.pts[i].z + (l.pts[i + 1].z - l.pts[i].z) * k / n, 0, Color{150, 70, 56, 255});
    }
    const int gr = res < 1.2f ? 1 : 0;
    for (const auto& ps : L.passes) if (ps.size() >= 2) dot((ps[0].x + ps[1].x) * 0.5f, (ps[0].z + ps[1].z) * 0.5f, gr, Color{30, 170, 70, 255});
}

std::string info() { return TextFormat("walkers=%d cars=%d", (int)gWalkers.size(), (int)gCars.size()); }

// ---------------------------------------------------------------- автотест: до всех главных мест можно дойти пешком
bool selfTest(City& city) {
    const Layout& L = gL;
    if (!L.ok) { printf("BJTEST no data\n"); return false; }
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
              if (city.blocked(JX + L.px0 + (nx + 0.5f) * ST, JZ + L.pz0 + (nz + 0.5f) * ST, 0.3f)) continue;
              seen[(size_t)nz * W + nx] = 1; q.push_back(nz * W + nx);
          }
      } }
    auto want = [&](float x, float z, bool reach, const char* what) {
        checks++;
        bool got = false;
        for (int dj = -1; dj <= 1 && !got; dj++) for (int di = -1; di <= 1 && !got; di++) { int i, j; if (cellOf(x + di * ST, z + dj * ST, i, j) && seen[(size_t)j * W + i] == 1) got = true; }
        if (!reach) { int i, j; got = cellOf(x, z, i, j) && seen[(size_t)j * W + i] == 1; }
        if (got != reach) { bad++; printf("BJTEST bad: %s (%.0f, %.0f) %s\n", what, x, z, reach ? "не дойти" : "проходимо"); }
    };
    want(0.0f * SC, -40.0f * SC, true, "площадь Тяньаньмэнь");
    want(-9.0f * SC, -300.0f * SC, true, "перед воротами Тяньаньмэнь");
    want(-8.0f * SC, -370.0f * SC, true, "средний проезд ворот Тяньаньмэнь");
    want(-9.0f * SC, -460.0f * SC, true, "двор между Тяньаньмэнь и Дуаньмэнь");
    want(-6.0f, -578.0f, true, "площадь перед воротами Умэнь");
    want(0.0f, 30.0f, true, "у памятника народным героям");
    want(0.0f * SC, 470.0f * SC, true, "перед воротами Чжэнъянмэнь");
    want(-9.0f * SC, -376.0f * SC, true, "под сводом ворот");
    want(-60.0f * SC, -372.0f * SC, false, "стена ворот Тяньаньмэнь");
    if (L.bamboo.x != 0 || L.bamboo.z != 0) {            // шаг 5.33: в бамбуковую рощу можно зайти
        checks++; bool got = false;
        for (float dz = -8; dz <= 8 && !got; dz += ST) for (float dx = -8; dx <= 8 && !got; dx += ST) { int i, j; if (cellOf(L.bamboo.x + dx, L.bamboo.z + dz, i, j) && seen[(size_t)j * W + i] == 1) got = true; }
        if (!got) { bad++; printf("BJTEST bad: бамбуковая роща (%.0f, %.0f) не дойти\n", L.bamboo.x, L.bamboo.z); }
    }
    // мост через Шпрее проходим, если он есть в игровой зоне
    int bridges = 0;
    for (const Road& r : L.roads) if (r.bridge && r.kind <= 5 && inPlay(r.pts.front(), 6.0f) && inPlay(r.pts.back(), 6.0f) && r.len > 20.0f && onWater((r.pts.front().x + r.pts.back().x) * 0.5f, (r.pts.front().z + r.pts.back().z) * 0.5f)) {
        V2 d; V2 p = along(r, r.len * 0.5f, d); want(p.x, p.z, true, "мост"); bridges++; }
    if (!gGraph) { buildGraph(); initPeople(); }
    int freeCells = 0; for (unsigned char v : seen) freeCells += v == 1;
    if (getenv("SHOPSIM_BJDUMP")) for (float dx = -12; dx <= 12; dx += 2) printf("BJDBG x=%.1f z=%.1f ber=%d city=%d inb=%d\n", L.station.x + dx, L.station.z, (int)blocked(JX + L.station.x + dx, JZ + L.station.z, 0.3f), (int)city.blocked(JX + L.station.x + dx, JZ + L.station.z, 0.3f), (int)city.insideBuilding(JX + L.station.x + dx, JZ + L.station.z));
    if (const char* dump = getenv("SHOPSIM_BJDUMP")) {          // карта проходимости картинкой: 1 точка = 0,5 м; белое - куда дошла волна
        FILE* f = fopen(dump, "wb");
        if (f) { fprintf(f, "P5\n%d %d\n255\n", W, H);
            for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { unsigned char v = seen[(size_t)j * W + i] == 1 ? 255 : cellAt(L.px0 + (i + 0.5f) * ST, L.pz0 + (j + 0.5f) * ST) ? 0 : 120; fputc(v, f); }
            fclose(f); }
    }
    {   // шаг 5.37: каждый проход в стене проходим пешком от конца до конца (игрок - круг радиусом 0,3 м)
        int walk = 0;
        for (const auto& ps : L.passes) {
            if (ps.size() < 2) continue;
            bool ok = true; const float len = std::hypot(ps[1].x - ps[0].x, ps[1].z - ps[0].z);
            for (float t = 0.6f; t <= len - 0.6f; t += 0.1f) if (blocked(JX + ps[0].x + (ps[1].x - ps[0].x) * t / len, JZ + ps[0].z + (ps[1].z - ps[0].z) * t / len, 0.25f)) { ok = false; break; }
            checks++; if (ok) walk++; else { bad++; printf("BJTEST bad: проход в стене (%.1f, %.1f)-(%.1f, %.1f) не пройти\n", ps[0].x, ps[0].z, ps[1].x, ps[1].z); }
            if (!ok && getenv("BJ_WALLDBG")) for (float dz = -1.5f; dz <= 1.5f; dz += 0.25f) { std::string row; for (float dx = -1.5f; dx <= 1.5f; dx += 0.25f) row += cellAt((ps[0].x + ps[1].x) * 0.5f + dx, (ps[0].z + ps[1].z) * 0.5f + dz) ? '#' : '.'; printf("BJCELL %s\n", row.c_str()); }
        }
        printf("BJTEST passes walkable %d/%d\n", walk, (int)L.passes.size());
        // шаг 5.41: проход - настоящая дыра: в готовой сетке ничто не перекрывает лучи вдоль прохода
        if (gPassClear >= 0) {
            checks++; printf("BJTEST passes seen through %d/%d\n", gPassClear, gPassTotal);
            if (gPassClear != gPassTotal) { bad++; printf("BJTEST bad: в %d проходах сетка стены не прорезана\n", gPassTotal - gPassClear); }
        }
        // шаг 5.41: в проходе не стоит ничего, с чего проход снял бы столкновение (дерево, фонарь, урна, столбик, скамья)
        { int ghosts = 0;
          auto inPass = [&](float x, float z, float r, const char* what) {
              for (const auto& ps : L.passes) {
                  if (ps.size() < 2) continue;
                  const float dx = ps[1].x - ps[0].x, dz = ps[1].z - ps[0].z, len = std::hypot(dx, dz); if (len < 0.1f) continue;
                  const float t = ((x - ps[0].x) * dx + (z - ps[0].z) * dz) / len, w = (-(x - ps[0].x) * dz + (z - ps[0].z) * dx) / len;
                  if (t > -r && t < len + r && std::fabs(w) < 0.75f + r) { ghosts++; printf("BJTEST bad: %s (%.1f, %.1f) стоит в проходе\n", what, x, z); return; }
              }
          };
          for (const Pt& p : L.trees) inPass(p.x, p.z, 0.32f, "дерево");
          for (const Pt& p : L.lamps) if (p.k == 0) inPass(p.x, p.z, 0.16f, "фонарь");
          for (const Pt& p : L.bins) inPass(p.x, p.z, 0.26f, "урна");
          for (const Pt& p : L.bollards) inPass(p.x, p.z, p.k ? 0.4f : 0.16f, "столбик");
          for (const Pt& p : L.flags) inPass(p.x, p.z, 0.16f, "флагшток");
          for (const Pt& p : L.signals) inPass(p.x, p.z, 0.16f, "светофор");
          for (const Pt& p : L.posts) inPass(p.x, p.z, 0.3f, "столб");
          for (const Pt& p : L.info) inPass(p.x, p.z, 0.3f, "стенд");
          for (const Pt& p : L.benches) inPass(p.x, p.z, 0.6f, "скамья");
          for (const Pt& p : L.huadeng) inPass(p.x, p.z, 0.45f, "парадный фонарь");
          for (const Pt& p : L.parked) inPass(p.x, p.z, 1.5f, "машина");
          checks++; bad += ghosts; printf("BJTEST objects standing in passes %d\n", ghosts); }
        if (L.passes.size() < 60) { bad++; printf("BJTEST bad: проходов в стенах мало (%d)\n", (int)L.passes.size()); }
    }
    printf("BJTEST checks=%d bad=%d walkroads=%d carroads=%d bridges=%d reach=%.0f m2 standers=%d %s\n", checks, bad, (int)gWalkRoads.size(), (int)gCarRoads.size(), bridges, freeCells * ST * ST, (int)gStand.size(), bad ? "FAIL" : "PASS");
    (void)carNear;
    return bad == 0;
}

void wheelMarks(Vector3 focus, float dt, std::vector<WheelMark>& out) {
    for (const Car& c : gCars) {
        if (c.road < 0 || c.v < 0.4f) continue;
        float x = JX + c.x, z = JZ + c.z;
        if (std::fabs(x - focus.x) > 26 || std::fabs(z - focus.z) > 26) continue;
        float fx = std::sin(c.yaw), fz = std::cos(c.yaw), wx = c.type == -2 ? 1.05f : 0.74f, len = std::max(0.35f, c.v * dt * 1.3f);
        for (int sgn = -1; sgn <= 1; sgn += 2) out.push_back({x + fz * wx * sgn - fx * 0.6f, z - fx * wx * sgn - fz * 0.6f, c.yaw, len});
    }
}
}  // namespace bj
