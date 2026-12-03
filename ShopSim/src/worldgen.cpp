// ShopSim - генерация геометрии города: земля, дороги, здания, заборы, декор
#include "curbs.h"
#include "worldgen.h"
#include "plat.h"
#include "rocks.h"
#include "earcut.hpp"
#include <array>
#include <algorithm>
#include <set>

static const Vector3 UP = {0, 1, 0};

static Color mul(Color c, float k) {
    auto f = [&](unsigned char v) { float r = v * k; return (unsigned char)(r > 255 ? 255 : (r < 0 ? 0 : r)); };
    return {f(c.r), f(c.g), f(c.b), c.a};
}
static Color rgb(int r, int g, int b) { return {(unsigned char)r, (unsigned char)g, (unsigned char)b, 255}; }

// =============================================================================== полосы (дороги)
static std::vector<V2> cleanLine(const std::vector<V2>& p) {
    std::vector<V2> o;
    for (auto& q : p)
        if (o.empty() || std::hypot(q.x - o.back().x, q.z - o.back().z) > 0.02f) o.push_back(q);
    return o;
}

// полоса шириной w вдоль ломаной, off - смещение оси влево; текстура кладётся по мировым координатам
static void strip(MeshBuilder& mb, const std::vector<V2>& raw, float w, float uvS, bool caps, float off = 0) {
    std::vector<V2> p = cleanLine(raw);
    int n = (int)p.size();
    if (n < 2) return;
    std::vector<V2> L(n), R(n);
    for (int i = 0; i < n; i++) {
        V2 d0 = {0, 0}, d1 = {0, 0};
        if (i > 0) { d0 = {p[i].x - p[i - 1].x, p[i].z - p[i - 1].z}; float l = std::hypot(d0.x, d0.z); d0.x /= l; d0.z /= l; }
        if (i < n - 1) { d1 = {p[i + 1].x - p[i].x, p[i + 1].z - p[i].z}; float l = std::hypot(d1.x, d1.z); d1.x /= l; d1.z /= l; }
        if (i == 0) d0 = d1;
        if (i == n - 1) d1 = d0;
        V2 t = {d0.x + d1.x, d0.z + d1.z};
        float tl = std::hypot(t.x, t.z);
        if (tl < 1e-4f) t = d1; else { t.x /= tl; t.z /= tl; }
        V2 nn = {-t.z, t.x};
        float c = nn.x * (-d1.z) + nn.z * d1.x;      // cos между нормалью стыка и нормалью сегмента
        float m = 1.0f / std::max(0.45f, c);
        L[i] = {p[i].x + nn.x * m * (off + w / 2), p[i].z + nn.z * m * (off + w / 2)};
        R[i] = {p[i].x + nn.x * m * (off - w / 2), p[i].z + nn.z * m * (off - w / 2)};
    }
    auto P = [](V2 v) { return Vector3{v.x, 0, v.z}; };
    auto T = [&](V2 v) { return Vector2{v.x / uvS, v.z / uvS}; };
    for (int i = 0; i + 1 < n; i++)
        mb.quad(P(L[i]), P(R[i]), P(R[i + 1]), P(L[i + 1]), T(L[i]), T(R[i]), T(R[i + 1]), T(L[i + 1]), UP);
    if (caps) {
        for (int e = 0; e < 2; e++) {
            V2 c = e ? p[n - 1] : p[0];
            const int S = 10;
            for (int k = 0; k < S; k++) {
                float a0 = 2 * PI * k / S, a1 = 2 * PI * (k + 1) / S;
                V2 q0 = {c.x + std::cos(a0) * w / 2, c.z + std::sin(a0) * w / 2};
                V2 q1 = {c.x + std::cos(a1) * w / 2, c.z + std::sin(a1) * w / 2};
                mb.tri(P(c), P(q0), P(q1), T(c), T(q0), T(q1), UP);
            }
        }
    }
}

// прерывистая линия разметки
static void dashes(MeshBuilder& mb, const std::vector<V2>& raw, float w, float dash, float gap) {
    std::vector<V2> p = cleanLine(raw);
    float pos = 0;      // позиция в периоде
    float period = dash + gap;
    for (size_t i = 0; i + 1 < p.size(); i++) {
        V2 a = p[i], b = p[i + 1];
        float len = std::hypot(b.x - a.x, b.z - a.z);
        V2 d = {(b.x - a.x) / len, (b.z - a.z) / len};
        V2 nn = {-d.z * w / 2, d.x * w / 2};
        float s = 0;
        while (s < len) {
            float inP = std::fmod(pos, period);
            if (inP < dash) {
                float e = std::min(len, s + (dash - inP));
                Vector3 p0 = {a.x + d.x * s + nn.x, 0, a.z + d.z * s + nn.z}, p1 = {a.x + d.x * s - nn.x, 0, a.z + d.z * s - nn.z};
                Vector3 p2 = {a.x + d.x * e - nn.x, 0, a.z + d.z * e - nn.z}, p3 = {a.x + d.x * e + nn.x, 0, a.z + d.z * e + nn.z};
                mb.quad(p0, p1, p2, p3, {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
                pos += e - s; s = e;
            } else {
                float e = std::min(len, s + (period - inP));
                pos += e - s; s = e;
            }
        }
    }
}

int gKerbBandN = 0;          // шаг 5.66: сколько кусков полосы у бордюра (песок, листья)
int gTrackN = 0;             // шаг 5.65: сколько отрезков колеи положено (для проверки)
static void buildRoads(const City& city, MeshBuilder& mb) {
    for (const Road& r : city.roads) {
        switch (r.cls) {
        case 0: case 1: case 2: case 3:
            if (r.dirt) { mb.set(L_PATH, M_DIRT); strip(mb, r.pts, r.w, 4.0f, true); break; }
            if (r.cls <= 2) {       // шаг 5.7: тротуар по обе стороны улицы - плитка, а за ней узкая полоса бордюра у газона
                mb.set(L_PATH, M_CONCRETE, rgb(190, 188, 182)); strip(mb, r.pts, r.w + 0.5f + 2 * (r.cls <= 1 ? 2.8f : 2.2f) + 0.3f, 3.0f, true);
                mb.set(L_FOOT, M_PAVING, rgb(236, 234, 230)); strip(mb, r.pts, r.w + 0.5f + 2 * (r.cls <= 1 ? 2.8f : 2.2f), 2.5f, true);
            }
            mb.set(L_KERB, M_CONCRETE, rgb(215, 212, 205)); strip(mb, r.pts, r.w + 0.5f, 3.0f, true);
            mb.set(L_ROAD, M_ASPHALT); strip(mb, r.pts, r.w, 6.0f, true);
            break;
        case 4:
            if (r.dirt) { mb.set(L_PATH, M_DIRT); strip(mb, r.pts, r.w, 4.0f, true); }
            else { mb.set(L_YARD, M_ASPHALT_YARD); strip(mb, r.pts, r.w, 5.0f, true); }
            break;
        case 5: mb.set(L_FOOT, M_PAVERS); strip(mb, r.pts, r.w, 2.0f, true); break;
        case 6:
            if (r.dirt) { mb.set(L_PATH, M_DIRT, rgb(235, 225, 210)); strip(mb, r.pts, r.w, 3.0f, true); }
            else { mb.set(L_FOOT, M_PAVING); strip(mb, r.pts, r.w, 2.5f, true); }
            break;
        case 7: mb.set(L_PATH, M_DIRT, rgb(235, 225, 210)); strip(mb, r.pts, r.w, 3.0f, true); break;
        case 8: mb.set(L_FOOT, M_CONCRETE, rgb(200, 200, 200)); strip(mb, r.pts, r.w, 2.0f, true); break;
        case 10:
            mb.set(L_TRAM, M_PAVERS, rgb(170, 165, 160)); strip(mb, r.pts, r.w, 2.0f, false);
            mb.set(L_MARK, M_WHITE, rgb(70, 66, 62));
            strip(mb, r.pts, 0.09f, 1.0f, false, 0.76f);
            strip(mb, r.pts, 0.09f, 1.0f, false, -0.76f);
            break;
        }
    }
    {   // шаг 5.65: накатанные колеи. По каждой полосе улицы лежит прозрачная тёмная лента шириной 3,2 м; сами две колеи
        // (в 0,78 м от оси полосы) рисует шейдер по координате поперёк ленты: u от 2 до 3 (у теней под стенами u не больше 1).
        // Сила - в прозрачности вершин; у каждой улицы она своя
        const Vector3 U = {0, 1, 0};
        mb.set(L_MARK, M_SHADOW, WHITE);
        for (size_t ri = 0; ri < city.roads.size(); ri++) {
            const Road& r = city.roads[ri];
            if (r.cls > 3 || r.dirt || r.w < 5.0f) continue;
            const std::vector<V2> p = cleanLine(r.pts);
            const int n = (int)p.size();
            if (n < 2) continue;
            std::vector<V2> N(n); std::vector<float> S(n, 0.0f);
            for (int i = 0; i < n; i++) {
                V2 d0 = {0, 0}, d1 = {0, 0};
                if (i > 0) { d0 = {p[i].x - p[i - 1].x, p[i].z - p[i - 1].z}; float l = std::hypot(d0.x, d0.z); d0.x /= l; d0.z /= l; S[i] = S[i - 1] + l; }
                if (i < n - 1) { d1 = {p[i + 1].x - p[i].x, p[i + 1].z - p[i].z}; float l = std::hypot(d1.x, d1.z); d1.x /= l; d1.z /= l; }
                if (i == 0) d0 = d1;
                if (i == n - 1) d1 = d0;
                V2 t = {d0.x + d1.x, d0.z + d1.z};
                const float tl = std::hypot(t.x, t.z);
                if (tl < 1e-4f) t = d1; else { t.x /= tl; t.z /= tl; }
                const V2 nn = {-t.z, t.x};
                const float m = 1.0f / std::max(0.45f, nn.x * (-d1.z) + nn.z * d1.x);
                N[i] = {nn.x * m, nn.z * m};
            }
            const int nl = r.oneway ? std::max(1, r.lanes) : std::max(1, r.lanes / 2);
            std::vector<float> offs;
            for (int l = 0; l < nl; l++) {
                if (r.oneway) offs.push_back((l + 0.5f - nl * 0.5f) * (r.w / nl));
                else { const float o = (l + 0.5f) * (r.w / (2 * nl)); offs.push_back(o); offs.push_back(-o); }
            }
            unsigned h = (unsigned)ri * 2654435761u + 12345u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            const float k = (r.cls <= 1 ? 0.46f : r.cls == 2 ? 0.38f : 0.29f) * (0.75f + 0.25f * (h & 255) / 255.0f);     // на магистрали накатано сильнее
            const Color c = {0, 0, 0, (unsigned char)(std::min(1.0f, k) * 255.0f)};
            const float hw = 1.6f;
            for (float off : offs) {
                if (std::fabs(off) + 0.9f > r.w * 0.5f) continue;       // колея не помещается на асфальте
                for (int i = 0; i + 1 < n; i++) {
                    const Vector3 L0 = {p[i].x + N[i].x * (off + hw), 0, p[i].z + N[i].z * (off + hw)}, R0 = {p[i].x + N[i].x * (off - hw), 0, p[i].z + N[i].z * (off - hw)};
                    const Vector3 L1 = {p[i + 1].x + N[i + 1].x * (off + hw), 0, p[i + 1].z + N[i + 1].z * (off + hw)}, R1 = {p[i + 1].x + N[i + 1].x * (off - hw), 0, p[i + 1].z + N[i + 1].z * (off - hw)};
                    mb.quadN(L0, L1, R1, R0, {2, S[i] / 8.0f}, {2, S[i + 1] / 8.0f}, {3, S[i + 1] / 8.0f}, {3, S[i] / 8.0f}, U, U, U, U, c, c, c, c);      // обход - как у полос под стенами
                    gTrackN++;
                }
            }
        }
        mb.set(L_3D, M_WHITE, WHITE);
    }
    {   // шаг 5.55: бортовой камень вдоль улиц и поребрик вдоль мощёных дорожек (curbs.h)
        curb::Index ix;
        for (size_t i = 0; i < city.roads.size(); i++) if (city.roads[i].cls != 10) ix.add(city.roads[i].pts, city.roads[i].w * 0.5f, (int)i);
        for (const ParkRow& r : city.parkRows) {
            if (!r.pad) continue;
            V2 a{r.o.x + r.deep.x * (r.bd * 0.5f - 0.1f), r.o.z + r.deep.z * (r.bd * 0.5f - 0.1f)};
            ix.add({a, V2{a.x + r.along.x * r.n * r.bw, a.z + r.along.z * r.n * r.bw}}, r.bd * 0.5f + 0.25f, -2);
        }
        int made = 0;
        for (size_t i = 0; i < city.roads.size(); i++) {
            const Road& r = city.roads[i];
            if (r.dirt) continue;
            if (r.cls <= 3) {
                mb.set(L_3D, M_CONCRETE, rgb(204, 201, 194)); made += curb::emit(mb, r.pts, r.w * 0.5f + 0.03f, 0.19f, 0.13f, ix, (int)i, 0.35f);
                // шаг 5.66: полоса вдоль камня - песок после зимы и листья у бордюра (рисует шейдер по прозрачности вершин)
                if (r.w >= 5.0f) { mb.set(L_ROAD, M_ASPHALT); gKerbBandN += curb::emitBand(mb, r.pts, r.w * 0.5f + 0.03f, 1.50f, ix, (int)i, 0.35f, 6.0f, r.w * 0.5f + 0.125f); }
            }
            else if (r.cls == 5 || r.cls == 6) { mb.set(L_3D, M_CONCRETE, rgb(178, 174, 166)); made += curb::emit(mb, r.pts, r.w * 0.5f - 0.03f, 0.09f, 0.06f, ix, (int)i, 0.12f); }
        }
        printf("CURBS samara: %d pieces\n", made);
    }
    // шаг 5.8: парковочные карманы у дворовых проездов (асфальт + бортик) и разметка мест на всех стоянках
    for (const ParkRow& r : city.parkRows) {
        if (!r.pad) continue;
        float len = r.n * r.bw;
        V2 a{r.o.x + r.deep.x * (r.bd * 0.5f - 0.1f), r.o.z + r.deep.z * (r.bd * 0.5f - 0.1f)};
        V2 b{a.x + r.along.x * len, a.z + r.along.z * len};
        V2 a2{a.x - r.along.x * 0.18f + r.deep.x * 0.09f, a.z - r.along.z * 0.18f + r.deep.z * 0.09f}, b2{b.x + r.along.x * 0.18f + r.deep.x * 0.09f, b.z + r.along.z * 0.18f + r.deep.z * 0.09f};
        mb.set(L_KERB, M_CONCRETE, rgb(215, 212, 205)); strip(mb, {a2, b2}, r.bd + 0.38f, 3.0f, false);
        mb.set(L_ROAD, M_ASPHALT_YARD, rgb(232, 232, 232)); strip(mb, {a, b}, r.bd + 0.2f, 5.0f, false);
    }
    mb.set(L_MARK, M_WHITE, rgb(215, 215, 210));
    for (const ParkRow& r : city.parkRows) {
        for (int i = 0; i <= r.n; i++) {
            V2 a{r.o.x + r.along.x * i * r.bw + r.deep.x * 0.25f, r.o.z + r.along.z * i * r.bw + r.deep.z * 0.25f};
            V2 b{a.x + r.deep.x * (r.bd - 0.45f), a.z + r.deep.z * (r.bd - 0.45f)};
            strip(mb, {a, b}, 0.11f, 1.0f, false);
        }
    }
    // шаг 5.14: следы жизни на асфальте - люки, решётки ливнёвки у бордюра, заплатки и трещины (одна текстура с вырезом)
    {
        mb.set(L_MARK, M_ROAD_DECAL, rgb(255, 255, 255));
        int ri = 0;
        for (const Road& r : city.roads) {
            ri++;
            if (r.cls > 4 || r.dirt || r.pts.size() < 2) continue;
            RNG rng((uint32_t)ri * 2246822519u + 77u);
            float total = 0;
            for (size_t i = 0; i + 1 < r.pts.size(); i++) total += std::hypot(r.pts[i + 1].x - r.pts[i].x, r.pts[i + 1].z - r.pts[i].z);
            if (total < 16.0f) continue;
            float next = rng.range(5.0f, 14.0f), dist = 0;
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                V2 a = r.pts[i], b = r.pts[i + 1];
                float len = std::hypot(b.x - a.x, b.z - a.z);
                if (len < 0.05f) continue;
                V2 t{(b.x - a.x) / len, (b.z - a.z) / len}, n{-t.z, t.x};
                while (next < dist + len) {
                    float s = next - dist;
                    next += r.cls == 4 ? rng.range(9.0f, 20.0f) : rng.range(7.0f, 16.0f);
                    if (dist + s < 5.0f || dist + s > total - 5.0f) continue;
                    int kind = rng.irange(0, 10);                       // 0-1 люк, 2 решётка, 3-5 заплатка, 6-8 трещины, 9-10 чисто
                    if (kind >= 9) continue;
                    float hw = r.w * 0.5f, off, la, lb, u0, v0, u1, v1;
                    if (kind <= 1) { off = (r.cls == 4 ? rng.range(-0.3f, 0.3f) : (rng.f() < 0.5f ? -1 : 1) * rng.range(0.2f, 0.55f)) * hw; la = lb = 0.48f; u0 = 0.02f; v0 = 0.02f; u1 = 0.48f; v1 = 0.48f; }
                    else if (kind == 2) {
                        if (r.cls == 4) continue;
                        off = (rng.f() < 0.5f ? -1 : 1) * (hw - 0.32f); la = 0.38f; lb = 0.24f; u0 = 0.53f; v0 = 0.107f; u1 = 0.97f; v1 = 0.393f;
                    } else if (kind <= 5) { la = rng.range(0.9f, 2.2f); lb = rng.range(0.6f, std::min(1.4f, hw * 0.45f)); off = rng.range(-1.0f, 1.0f) * (hw - lb - 0.3f); u0 = 0.02f; v0 = 0.52f; u1 = 0.48f; v1 = 0.98f; }
                    else { la = rng.range(1.2f, 2.4f); lb = rng.range(0.9f, std::min(1.8f, hw * 0.6f)); off = rng.range(-1.0f, 1.0f) * (hw - lb - 0.2f); u0 = 0.52f; v0 = 0.52f; u1 = 0.98f; v1 = 0.98f; }
                    if (kind > 2 && rng.f() < 0.5f) std::swap(u0, u1);
                    V2 c{a.x + t.x * s + n.x * off, a.z + t.z * s + n.z * off};
                    auto Q = [&](float x, float y) { return Vector3{c.x + t.x * x + n.x * y, 0, c.z + t.z * x + n.z * y}; };
                    float sh = kind <= 2 ? 1.0f : rng.range(0.82f, 1.0f);
                    mb.color = rgb((int)(255 * sh), (int)(255 * sh), (int)(255 * sh));
                    mb.quad(Q(-la, -lb), Q(la, -lb), Q(la, lb), Q(-la, lb), {u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}, UP);
                }
                dist += len;
            }
        }
    }
    // шаг 5.12 / 5.14: площадки перед станциями экстренных служб - асфальт от дороги до здания, слева газон в бордюре, разметка
    for (const City::Station& st : city.stations) {
        V2 rr{-st.n.z, st.n.x};                                         // «вправо», если смотреть с улицы (как у Frame)
        auto P = [&](float d, float a) { return V2{st.o.x + st.n.x * d + rr.x * a, st.o.z + st.n.z * d + rr.z * a}; };
        const float A = City::SVC_APRON, HW = City::SVC_W * 0.5f;
        mb.set(L_KERB, M_CONCRETE, rgb(215, 212, 205)); strip(mb, {P(0.6f, 0), P(A + 0.4f, 0)}, HW * 2 + 0.5f, 3.0f, false);
        mb.set(L_ROAD, M_ASPHALT_YARD, rgb(226, 226, 226)); strip(mb, {P(-0.3f, 1.7f), P(A + 0.4f, 1.7f)}, HW * 2 - 3.4f, 5.0f, false);
        mb.set(L_ROAD, M_ASPHALT_YARD, rgb(226, 226, 226)); strip(mb, {P(A + 0.3f, 0), P(City::SVC_DEPTH + 1.2f, 0)}, HW * 2, 5.0f, false);
        mb.set(L_ROAD, M_GRASS, rgb(236, 240, 232)); strip(mb, {P(0.9f, -HW + 1.55f), P(A - 0.25f, -HW + 1.55f)}, 2.9f, 4.0f, false);
        mb.set(L_MARK, M_WHITE, st.service == 2 ? rgb(236, 200, 50) : rgb(232, 232, 226));
        for (int k = 0; k < 4; k++) strip(mb, {P(3.8f, -9.0f + k * 6.0f), P(10.2f, -9.0f + k * 6.0f)}, 0.14f, 1.0f, false);
        strip(mb, {P(3.8f, -9.07f), P(3.8f, 9.07f)}, 0.14f, 1.0f, false);
        if (st.service == 2) {                                           // жёлтая «вафля» перед выездом: не занимать
            for (int k = -2; k <= 2; k++) {
                strip(mb, {P(3.8f, k * 1.2f - 1.6f), P(10.2f, k * 1.2f + 1.6f)}, 0.1f, 1.0f, false);
                strip(mb, {P(3.8f, k * 1.2f + 1.6f), P(10.2f, k * 1.2f - 1.6f)}, 0.1f, 1.0f, false);
            }
        }
    }
    mb.set(L_MARK, M_WHITE, rgb(225, 225, 220));
    for (const Marking& m : city.markings) {
        if (m.type == 0) dashes(mb, m.pts, 0.15f, 3.0f, 6.0f);
        else if (m.type == 1) strip(mb, m.pts, 0.15f, 1.0f, false);
        else { strip(mb, m.pts, 0.13f, 1.0f, false, 0.16f); strip(mb, m.pts, 0.13f, 1.0f, false, -0.16f); }
    }
}

// =============================================================================== полигоны
struct Tris {
    std::vector<V2> v;
    std::vector<uint32_t> idx;
};

static Tris triangulate(const Poly& poly) {
    Tris t;
    std::vector<std::vector<std::array<float, 2>>> pg;
    for (auto& ring : poly.rings) {
        std::vector<std::array<float, 2>> r;
        for (auto& p : ring) { r.push_back({p.x, p.z}); t.v.push_back(p); }
        pg.push_back(std::move(r));
    }
    t.idx = mapbox::earcut<uint32_t>(pg);
    return t;
}

static void flatPoly(MeshBuilder& mb, const Poly& poly, float y, float uvS) {
    Tris t = triangulate(poly);
    for (size_t i = 0; i + 2 < t.idx.size(); i += 3) {
        V2 a = t.v[t.idx[i]], b = t.v[t.idx[i + 1]], c = t.v[t.idx[i + 2]];
        mb.tri({a.x, y, a.z}, {b.x, y, b.z}, {c.x, y, c.z}, {a.x / uvS, a.z / uvS}, {b.x / uvS, b.z / uvS}, {c.x / uvS, c.z / uvS}, UP);
    }
}

static void buildGround(const City& city, MeshBuilder& mb) {
    // земля района + поля вокруг (за границей карты всё уходит в дымку)
    const float E = 2500.0f, S = 6.0f, step = 400.0f;
    mb.set(L_GROUND, M_GROUND);
    for (float z = city.minz - E; z < city.maxz + E; z += step)
        for (float x = city.minx - E; x < city.maxx + E; x += step) {
            float x1 = x + step, z1 = z + step;
            bool hole = false; for (V2 h : city.groundHoles) if (std::fabs(h.x - x) < 1.0f && std::fabs(h.z - z) < 1.0f) hole = true;
            if (hole) continue;                                   // шаг 5.35: плитка с руслом реки - отдельными многоугольниками ниже
            mb.quad({x, 0, z}, {x1, 0, z}, {x1, 0, z1}, {x, 0, z1}, {x / S, z / S}, {x1 / S, z / S}, {x1 / S, z1 / S}, {x / S, z1 / S}, UP);
        }
    for (const Poly& gp : city.groundPolys) flatPoly(mb, gp, 0, S);
    // ---- шаг 5.35: река - вода ниже набережной, каменные стенки, перила, мосты
    const float WY = -1.5f;
    for (const Poly& rv : city.rivers) {
        mb.set(L_GROUND, M_BER_WATER, rgb(255, 255, 255));
        flatPoly(mb, rv, WY, 9.0f);
        for (const auto& r : rv.rings) {
            size_t n = r.size();
            for (size_t i = 0; i < n; i++) {
                V2 p = r[i], q = r[(i + 1) % n];
                float dx = q.x - p.x, dz = q.z - p.z, len = std::hypot(dx, dz);
                // шаг 5.58: стенка строится по всей длине берега. Раньше проверялась середина отрезка, а прямые берега реки -
                // это два отрезка по 3,3 км с серединой далеко за городом: у них не было ни стенки, ни перил, под набережной зияла пустота
                if (len < 0.05f) continue;
                Vector3 nrm = {-dz / len, 0, dx / len};
                Vector3 A = {p.x, WY - 0.4f, p.z}, B = {q.x, WY - 0.4f, q.z}, C = {q.x, 0.02f, q.z}, D = {p.x, 0.02f, p.z};
                mb.set(L_3D, M_BER_STONE, rgb(206, 202, 196));
                mb.quad(A, B, C, D, {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 0.8f}, {0, 0.8f}, nrm);
                mb.quad(A, B, C, D, {0, 0}, {len / 2.4f, 0}, {len / 2.4f, 0.8f}, {0, 0.8f}, Vector3Negate(nrm));
                int np = std::max(1, (int)std::ceil(len / 1.3f));
                for (int k = 0; k < np; k++) {
                    V2 m0 = {p.x + dx * k / np, p.z + dz * k / np}, m1 = {p.x + dx * (k + 1) / np, p.z + dz * (k + 1) / np};
                    if (!city.inPlay((m0.x + m1.x) * 0.5f, (m0.z + m1.z) * 0.5f, -60.0f)) continue;         // перила - только там, куда доходит игрок
                    if (city.onBridge((m0.x + m1.x) * 0.5f, (m0.z + m1.z) * 0.5f, 0.2f)) continue;
                    mb.set(L_3D, M_BER_STONE, rgb(214, 210, 204));                        // каменный бортик
                    mb.beam({m0.x, 0.12f, m0.z}, {m1.x, 0.12f, m1.z}, 0.34f, 0.24f);
                    mb.set(L_3D, M_WHITE, rgb(44, 48, 52));                                // чугунные перила
                    mb.beam({m0.x, 1.05f, m0.z}, {m1.x, 1.05f, m1.z}, 0.07f, 0.07f); mb.beam({m0.x, 0.62f, m0.z}, {m1.x, 0.62f, m1.z}, 0.04f, 0.04f);
                    if (k % 2 == 0) mb.beam({m0.x, 0.2f, m0.z}, {m0.x, 1.05f, m0.z}, 0.07f, 0.07f);
                }
            }
        }
    }
    for (const City::BridgeSeg& b : city.bridges) {
        float dx = b.b.x - b.a.x, dz = b.b.z - b.a.z, len = std::hypot(dx, dz); if (len < 0.05f) continue;
        float nx = -dz / len * b.hw, nz = dx / len * b.hw;
        mb.set(L_GROUND, M_CONCRETE, rgb(214, 212, 206));        // настил пишет глубину: стенки и вода под ним не просвечивают
        mb.quad({b.a.x + nx, 0.03f, b.a.z + nz}, {b.a.x - nx, 0.03f, b.a.z - nz}, {b.b.x - nx, 0.03f, b.b.z - nz}, {b.b.x + nx, 0.03f, b.b.z + nz}, {0, 0}, {2 * b.hw / 3, 0}, {2 * b.hw / 3, len / 3}, {0, len / 3}, UP);
        for (float sg : {-1.0f, 1.0f}) {
            Vector3 a0 = {b.a.x + nx * sg, 0, b.a.z + nz * sg}, b0 = {b.b.x + nx * sg, 0, b.b.z + nz * sg};
            mb.set(L_3D, M_BER_STONE, rgb(206, 202, 196));
            mb.beam({a0.x, 0.5f, a0.z}, {b0.x, 0.5f, b0.z}, 0.3f, 1.0f);
            mb.beam({a0.x, -0.6f, a0.z}, {b0.x, -0.6f, b0.z}, 0.4f, 1.2f);
            if (b.cls <= 4) continue;
            mb.set(L_3D, M_WHITE, rgb(44, 48, 52));              // пешеходный мост: фонари на парапете
            for (float t : {0.25f, 0.75f}) { Vector3 q = {a0.x + (b0.x - a0.x) * t, 0, a0.z + (b0.z - a0.z) * t}; mb.beam({q.x, 1.0f, q.z}, {q.x, 3.2f, q.z}, 0.09f, 0.09f); mb.set(L_3D, M_WHITE, rgb(250, 240, 210)); mb.beam({q.x, 3.2f, q.z}, {q.x, 3.5f, q.z}, 0.3f, 0.3f); mb.set(L_3D, M_WHITE, rgb(44, 48, 52)); }
        }
    }
    mb.set(L_GROUND, M_GROUND);
    for (const Area& a : city.areas) {
        switch (a.type) {
        case 0: mb.set(L_GREEN, M_GRASS); flatPoly(mb, a.poly, 0, 4.0f); break;
        case 1: mb.set(L_GREEN, M_GRASS, rgb(235, 255, 225)); flatPoly(mb, a.poly, 0, 4.0f); break;
        case 2: mb.set(L_GREEN, M_GRASS, rgb(190, 215, 180)); flatPoly(mb, a.poly, 0, 4.0f); break;
        case 3:
            if (a.sport == 1) mb.set(L_HARD, M_GRASS, rgb(200, 255, 190));
            else if (a.sport == 2 || a.sport == 3) mb.set(L_HARD, M_RUBBER);
            else if (a.sport == 4) mb.set(L_HARD, M_CONCRETE, rgb(225, 232, 240));
            else mb.set(L_HARD, M_RUBBER, rgb(150, 215, 160));
            flatPoly(mb, a.poly, 0, 3.0f);
            break;
        case 4: mb.set(L_HARD, M_SAND); flatPoly(mb, a.poly, 0, 3.0f); break;
        case 5: mb.set(L_HARD, M_ASPHALT_YARD, rgb(225, 225, 225)); flatPoly(mb, a.poly, 0, 5.0f); break;
        case 6: mb.set(L_HARD, M_WHITE, rgb(70, 98, 112)); flatPoly(mb, a.poly, 0, 5.0f); break;
        case 7: mb.set(L_HARD, M_SAND, rgb(255, 245, 225)); flatPoly(mb, a.poly, 0, 3.0f); break;
        case 8: mb.set(L_GREEN, M_DIRT, rgb(170, 168, 166)); flatPoly(mb, a.poly, 0, 5.0f); break;
        case 9: mb.set(L_HARD, M_PAVERS); flatPoly(mb, a.poly, 0, 2.0f); break;
        }
    }
}

// =============================================================================== здания
struct KindInfo { int facade, plain; float plainS; bool windows; };
static const KindInfo KINDS[8] = {
    {M_FAC_PANEL, M_CONCRETE, 4.0f, true},
    {M_FAC_BRICK_RED, M_BRICK_RED, 1.6f, true},
    {M_FAC_BRICK_WHITE, M_BRICK_WHITE, 1.6f, true},
    {M_FAC_COMM, M_PLASTER_GREY, 4.0f, true},
    {M_FAC_PUBLIC, M_PLASTER, 4.0f, true},
    {M_METAL_RUST, M_METAL_RUST, 2.5f, false},
    {M_CONCRETE_DIRTY, M_CONCRETE_DIRTY, 3.0f, false},
    {M_FAC_MODERN, M_PLASTER, 4.0f, true},
};

static Color buildingTint(const Building& b, RNG& rng) {
    static const Color panel[] = {{255, 255, 255, 255}, {245, 238, 222, 255}, {228, 238, 250, 255}, {250, 244, 215, 255}, {232, 248, 236, 255}, {236, 232, 228, 255},
                                  {240, 220, 196, 255}, {208, 224, 240, 255}, {244, 232, 190, 255}, {214, 234, 214, 255}, {240, 214, 206, 255}, {216, 216, 222, 255}};
    static const Color brick[] = {{255, 255, 255, 255}, {255, 236, 220, 255}, {232, 222, 218, 255}};
    static const Color white[] = {{255, 255, 255, 255}, {255, 248, 232, 255}, {240, 242, 248, 255}};
    static const Color pub[] = {{255, 240, 196, 255}, {255, 255, 255, 255}, {250, 224, 214, 255}, {226, 244, 222, 255}, {255, 232, 170, 255}, {222, 236, 250, 255}};
    static const Color comm[] = {{255, 255, 255, 255}, {235, 240, 250, 255}, {250, 244, 232, 255}, {214, 222, 232, 255}};
    static const Color gar[] = {{255, 255, 255, 255}, {200, 205, 210, 255}, {180, 200, 185, 255}, {215, 190, 170, 255}};
    Color c;
    switch (b.kind) {
    case 0: c = panel[rng.irange(0, 11)];        // шаг 5.21: оттенки панелей сдержаннее - цвет даёт сама фототекстура
            c = Color{(unsigned char)((c.r + 255 * 2) / 3), (unsigned char)((c.g + 255 * 2) / 3), (unsigned char)((c.b + 255 * 2) / 3), 255}; break;
    case 1: c = brick[rng.irange(0, 2)]; break;
    case 2: c = white[rng.irange(0, 2)]; break;
    case 3: c = comm[rng.irange(0, 3)]; break;
    case 4: c = pub[rng.irange(0, 5)]; break;
    case 5: c = gar[rng.irange(0, 3)]; break;
    case 7: c = white[rng.irange(0, 2)]; break;
    default: c = WHITE;
    }
    return mul(c, rng.range(0.9f, 1.0f));
}

// высоты павильона / киоска: витринная часть и вывесочный пояс над ней
void pavilionDims(const Building& b, float& cellH, float& fascia) {
    float h = b.h > 2.0f ? b.h : 3.0f;
    cellH = std::min(h, 3.2f);
    fascia = h < 2.9f ? 0.6f : (h < 3.6f ? 0.8f : 1.05f);
}

// павильон / киоск / отдельный магазин из сэндвич-панелей: витрины на стороне входа, глухие панели сзади
static void buildPavilion(City& city, Building& b, int bi, MeshBuilder& mb, RNG& rng) {
    const Premise* pr = nullptr;
    for (const Premise& p : city.premises)
        if (p.building == bi) { pr = &p; break; }
    float cellH, fascia;
    pavilionDims(b, cellH, fascia);
    float top = cellH + fascia;
    b.height = top;
    static const Color bands[] = {{168, 36, 40, 255}, {30, 110, 62, 255}, {32, 78, 150, 255}, {214, 120, 28, 255}, {58, 62, 70, 255}, {110, 44, 120, 255}, {20, 120, 128, 255}};
    Color band = bands[rng.irange(0, 6)];
    Color tint = mul(rgb(255, 255, 255), rng.range(0.9f, 1.0f));
    int row = rng.irange(0, 3);
    const auto& ring = b.poly.rings[0];
    size_t n = ring.size();
    for (size_t i = 0; i < n; i++) {
        V2 a = ring[i], c = ring[(i + 1) % n];
        float len = std::hypot(c.x - a.x, c.z - a.z);
        if (len < 0.01f) continue;
        Vector3 nrm = {(c.z - a.z) / len, 0, -(c.x - a.x) / len};
        bool front = pr && (nrm.x * pr->n.x + nrm.z * pr->n.z) > 0.7f;
        bool back = pr && (nrm.x * pr->n.x + nrm.z * pr->n.z) < -0.7f;
        int nb = pr ? 0 : std::max(1, (int)std::lround(len / 3.2f));     // у торговых помещений стены с проёмами строит Shop
        for (int k = 0; k < nb; k++) {
            float t0 = (float)k / nb, t1 = (float)(k + 1) / nb;
            Vector3 p0 = {a.x + (c.x - a.x) * t0, 0, a.z + (c.z - a.z) * t0}, p1 = {a.x + (c.x - a.x) * t1, 0, a.z + (c.z - a.z) * t1};
            int col;
            if (front) col = k % 2;
            else if (back) col = 3;
            else col = rng.f() < 0.45f ? 2 : 3;
            float u0 = col * 0.25f + 0.0015f, u1 = col * 0.25f + 0.2485f, v0 = row * 0.25f + 0.2485f, v1 = row * 0.25f + 0.0015f;
            mb.set(L_3D, M_FAC_PAVILION, tint);
            mb.quad(p0, p1, {p1.x, cellH, p1.z}, {p0.x, cellH, p0.z}, {u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}, nrm);
        }
        // вывесочный пояс
        mb.set(L_3D, M_WHITE, front ? band : mul(band, 0.82f));
        Vector3 o = Vector3Scale(nrm, 0.05f);
        mb.quad({a.x + o.x, cellH - 0.04f, a.z + o.z}, {c.x + o.x, cellH - 0.04f, c.z + o.z}, {c.x + o.x, top, c.z + o.z}, {a.x + o.x, top, a.z + o.z},
                {0, 0}, {1, 0}, {1, 1}, {0, 1}, nrm);
        mb.quad({a.x, cellH - 0.04f, a.z}, {c.x, cellH - 0.04f, c.z}, {c.x + o.x, cellH - 0.04f, c.z + o.z}, {a.x + o.x, cellH - 0.04f, a.z + o.z},
                {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
        if (front && len > 5.0f) {      // козырёк над витринами
            Frame F((a.x + c.x) / 2, (a.z + c.z) / 2, std::atan2(nrm.z, nrm.x));
            mb.set(L_3D, M_METAL_GRAY, rgb(96, 100, 106));
            mb.box(F, 0.05f, cellH - 0.16f, -len / 2, 0.95f, cellH - 0.06f, len / 2, 2.0f, true);
        }
    }
    Tris t = triangulate(b.poly);
    mb.set(L_3D, M_METAL_GRAY, mul(rgb(205, 208, 212), rng.range(0.8f, 1.0f)));
    for (size_t i = 0; i + 2 < t.idx.size(); i += 3) {
        V2 a = t.v[t.idx[i]], c = t.v[t.idx[i + 1]], d = t.v[t.idx[i + 2]];
        mb.tri({a.x, top - 0.12f, a.z}, {c.x, top - 0.12f, c.z}, {d.x, top - 0.12f, d.z}, {a.x / 3, a.z / 3}, {c.x / 3, c.z / 3}, {d.x / 3, d.z / 3}, UP);
    }
}

// Частный дом (вид 9): стены по контуру, двускатная крыша с коньком вдоль длинной стороны.
// Высота крыши в любой точке зависит только от расстояния до конька, поэтому подходит и Г-образный контур:
// стены сами поднимаются до ската и образуют фронтоны.
static void buildHouse(const City& city, Building& b, MeshBuilder& mb, RNG& rng) {
    const auto& ring = b.poly.rings[0];
    size_t n = ring.size();
    if (n < 3) return;
    float bl = 0, ang = 0;
    for (size_t i = 0; i < n; i++) {
        V2 p = ring[i], q = ring[(i + 1) % n];
        float l = std::hypot(q.x - p.x, q.z - p.z);
        if (l > bl) { bl = l; ang = std::atan2(q.z - p.z, q.x - p.x); }
    }
    V2 ax = {std::cos(ang), std::sin(ang)}, ay = {-ax.z, ax.x};
    float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
    for (V2 p : ring) {
        float u = p.x * ax.x + p.z * ax.z, v = p.x * ay.x + p.z * ay.z;
        u0 = std::min(u0, u); u1 = std::max(u1, u); v0 = std::min(v0, v); v1 = std::max(v1, v);
    }
    if (v1 - v0 > u1 - u0) { std::swap(ax, ay); std::swap(u0, v0); std::swap(u1, v1); }
    const float vc = (v0 + v1) / 2, halfW = std::max(0.5f, (v1 - v0) / 2);
    const float LV = 2.7f, CW = 3.0f, plinth = 0.45f;
    const float eave = plinth + b.levels * LV;
    const float rise = std::min(3.4f, halfW * std::tan(rng.range(30.0f, 42.0f) * DEG2RAD));
    auto vOf = [&](V2 p) { return p.x * ay.x + p.z * ay.z - vc; };
    auto roofY = [&](V2 p) { return eave + rise * (1.0f - std::min(1.0f, std::fabs(vOf(p)) / halfW)); };
    b.height = eave + rise;

    static const Color wallTint[4][3] = {
        {{255, 255, 255, 255}, {255, 232, 214, 255}, {226, 214, 210, 255}},           // красный кирпич
        {{214, 180, 140, 255}, {150, 178, 150, 255}, {176, 190, 214, 255}},           // брус: бурый, зелёный, голубой
        {{255, 255, 255, 255}, {226, 238, 250, 255}, {250, 232, 214, 255}},           // сайдинг
        {{255, 255, 255, 255}, {255, 246, 226, 255}, {236, 240, 246, 255}},           // белый кирпич
    };
    static const Color roofTint[6] = {{128, 168, 118, 255}, {116, 142, 186, 255}, {186, 132, 104, 255}, {206, 210, 214, 255}, {150, 152, 156, 255}, {200, 110, 90, 255}};
    static const Color gableTint[4] = {{196, 170, 138, 255}, {150, 170, 146, 255}, {226, 222, 212, 255}, {170, 150, 128, 255}};
    const int row = rng.irange(0, 3);
    const Color tint = mul(wallTint[row][rng.irange(0, 2)], rng.range(0.9f, 1.0f));
    const int roofKind = rng.irange(0, 9);          // 0-5 крашеное железо, 6-8 красный профнастил, 9 рубероид
    const Color roofC = mul(roofKind < 6 ? roofTint[roofKind] : WHITE, rng.range(0.85f, 1.0f));
    const Color gab = row == 1 ? mul(tint, 0.92f) : gableTint[rng.irange(0, 3)];
    const int roofMat = roofKind < 6 ? M_METAL_GRAY : (roofKind < 9 ? M_PROFNASTIL : M_ROOF);
    const float slopeLen = std::hypot(halfW, rise), ny = halfW / slopeLen, nh = rise / slopeLen;

    // шаг 5.22: дом «обжит» - крыльцо или сени с дверью, свесы и ветровые доски на фронтонах, чердачное окно,
    // жёлтая газовая труба по фасаду, лавочка, палисадник. Своя случайность (от seed дома): общий rng не трогаем.
    RNG hr((uint32_t)b.seed * 7919u + 101u);
    struct Spot { V2 a, c; Vector3 nrm; float len, s0, s1; bool eaveSide; };
    std::vector<Spot> blank, longWalls;
    auto freeAt = [&](V2 p, float road) {
        if (city.insideBuilding(p.x, p.z)) return false;
        for (const Road& r : city.roads) {
            if (r.cls > 4) continue;
            for (size_t k = 0; k + 1 < r.pts.size(); k++)
                if (distPointSeg(p.x, p.z, r.pts[k], r.pts[k + 1]) < r.w * 0.5f + road) return false;
        }
        return true;
    };
    float perim = 0;
    for (size_t i = 0; i < n; i++) {
        V2 a = ring[i], c = ring[(i + 1) % n];
        float len = std::hypot(c.x - a.x, c.z - a.z);
        if (len < 0.01f) continue;
        Vector3 nrm = {(c.z - a.z) / len, 0, -(c.x - a.x) / len};
        {   // контур может идти в любую сторону: нормаль - наружу
            V2 m = {(a.x + c.x) * 0.5f + nrm.x * 0.2f, (a.z + c.z) * 0.5f + nrm.z * 0.2f};
            if (pointInPoly(b.poly, m.x, m.z)) nrm = Vector3Negate(nrm);
        }
        auto at = [&](float s) { return V2{a.x + (c.x - a.x) * s, a.z + (c.z - a.z) * s}; };
        auto quadS = [&](float s0, float s1, float y0, float y1, Vector2 t0, Vector2 t1) {
            V2 A = at(s0), B = at(s1);
            mb.quad({A.x, y0, A.z}, {B.x, y0, B.z}, {B.x, y1, B.z}, {A.x, y1, A.z}, {t0.x, t0.y}, {t1.x, t0.y}, {t1.x, t1.y}, {t0.x, t1.y}, nrm);
        };
        mb.set(L_3D, M_CONCRETE_DIRTY, rgb(150, 148, 144));
        quadS(0, 1, 0, plinth, {perim / 3.0f, 0}, {(perim + len) / 3.0f, -plinth / 3.0f});
        // стены: окна через секцию 3 м; короткие стены - глухие
        mb.set(L_3D, M_FAC_HOUSE, tint);
        int nb = std::max(1, (int)std::lround(len / CW));
        int c0 = rng.irange(0, 3);
        for (int lv = 0; lv < b.levels; lv++) {
            float y0 = plinth + lv * LV, y1 = y0 + LV;
            float vt = row * 0.25f + 0.002f, vb = row * 0.25f + 0.248f;
            if (len < 2.3f) quadS(0, 1, y0, y1, {0.52f, vb}, {0.52f + 0.21f * std::min(1.0f, len / CW), vt});
            else for (int k = 0; k < nb; k++) {
                int col = (c0 + k) % 4;
                quadS((float)k / nb, (float)(k + 1) / nb, y0, y1, {col * 0.25f + 0.001f, vb}, {col * 0.25f + 0.249f, vt});
                if (lv == 0 && col == 2) blank.push_back({a, c, nrm, len, (float)k / nb, (float)(k + 1) / nb, false});
            }
            if (lv == 0 && len < 2.3f && len > 1.5f) blank.push_back({a, c, nrm, len, 0.0f, 1.0f, false});
        }
        // фронтон: от карниза до ската (если стена пересекает конёк - с вершиной посередине)
        float va = vOf(a), vcn = vOf(c);
        std::vector<float> ss = {0.0f};
        if (va * vcn < 0) ss.push_back(va / (va - vcn));
        ss.push_back(1.0f);
        mb.set(L_3D, M_WOOD, gab);
        for (size_t k = 0; k + 1 < ss.size(); k++) {
            V2 A = at(ss[k]), B = at(ss[k + 1]);
            float ya = roofY(A), yb = roofY(B);
            if (ya - eave < 0.02f && yb - eave < 0.02f) continue;
            float ua = (perim + len * ss[k]) / 2.0f, ub = (perim + len * ss[k + 1]) / 2.0f;
            mb.quad({A.x, eave, A.z}, {B.x, eave, B.z}, {B.x, yb, B.z}, {A.x, ya, A.z}, {ua, 0}, {ub, 0}, {ub, -(yb - eave) / 2.0f}, {ua, -(ya - eave) / 2.0f}, nrm);
        }
        // свес кровли вдоль стен, параллельных коньку
        float along = std::fabs(((c.x - a.x) * ax.x + (c.z - a.z) * ax.z) / len);
        if (len > 4.5f) longWalls.push_back({a, c, nrm, len, 0.0f, 1.0f, along > 0.75f});
        for (Spot& q : blank) if (q.a.x == a.x && q.a.z == a.z && q.c.x == c.x && q.c.z == c.z) q.eaveSide = along > 0.75f;
        if (along < 0.35f) {                        // фронтон: свес кровли 0,35 м с ветровой доской и чердачное окно
            const float ov = 0.35f;
            for (size_t k = 0; k + 1 < ss.size(); k++) {
                V2 A = at(ss[k]), B = at(ss[k + 1]);
                float ya = roofY(A) + 0.03f, yb = roofY(B) + 0.03f;
                if (ya - eave < 0.06f && yb - eave < 0.06f) continue;
                float sg = vOf(A) + vOf(B) > 0 ? 1.0f : -1.0f;
                Vector3 rn = {ay.x * sg * nh, ny, ay.z * sg * nh};
                Vector3 p0 = {A.x, ya, A.z}, p1 = {B.x, yb, B.z}, p2 = {B.x + nrm.x * ov, yb, B.z + nrm.z * ov}, p3 = {A.x + nrm.x * ov, ya, A.z + nrm.z * ov};
                float ta = std::fabs(vOf(A)) / halfW * slopeLen / 2.5f, tb = std::fabs(vOf(B)) / halfW * slopeLen / 2.5f;
                mb.set(L_3D, roofMat, roofC);
                mb.quad(p0, p1, p2, p3, {0, ta}, {0, tb}, {0.14f, tb}, {0.14f, ta}, rn);
                mb.set(L_3D, M_WOOD, mul(gab, 0.74f));
                mb.quad(p0, p1, p2, p3, {0, ta}, {0, tb}, {0.14f, tb}, {0.14f, ta}, Vector3Negate(rn));
                mb.set(L_3D, M_WHITE, row == 1 ? rgb(232, 232, 226) : mul(roofC, 0.8f));
                mb.quad({p3.x, p3.y - 0.17f, p3.z}, {p2.x, p2.y - 0.17f, p2.z}, {p2.x, p2.y + 0.02f, p2.z}, {p3.x, p3.y + 0.02f, p3.z}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, nrm);
            }
            if (ss.size() == 3 && rise > 1.7f && len > 4.0f) {
                Frame W; W.o = {a.x, 0, a.z}; W.f = nrm; W.r = {(c.x - a.x) / len, 0, (c.z - a.z) / len}; W.s = 1;
                const float sm = ss[1] * len, wy = eave + rise * 0.22f, wh = std::min(0.8f, rise * 0.34f);
                mb.set(L_3D, M_WHITE, rgb(236, 236, 230));
                mb.box(W, 0.0f, wy - 0.05f, sm - 0.42f, 0.05f, wy + wh + 0.05f, sm + 0.42f);
                mb.set(L_3D, M_WHITE, rgb(44, 58, 78));
                mb.quad(W.at(0.056f, wy, sm - 0.36f), W.at(0.056f, wy, sm + 0.36f), W.at(0.056f, wy + wh, sm + 0.36f), W.at(0.056f, wy + wh, sm - 0.36f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, nrm);
                mb.set(L_3D, M_WHITE, rgb(236, 236, 230));
                mb.quad(W.at(0.058f, wy, sm - 0.02f), W.at(0.058f, wy, sm + 0.02f), W.at(0.058f, wy + wh, sm + 0.02f), W.at(0.058f, wy + wh, sm - 0.02f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, nrm);
            }
        }
        if (along > 0.75f && std::fabs(va) > halfW * 0.6f && std::fabs(vcn) > halfW * 0.6f) {
            const float ov = 0.45f, drop = ov * rise / halfW;
            V2 A = at(0), B = at(1);
            float ya = roofY(A) + 0.03f, yb = roofY(B) + 0.03f;
            Vector3 p0 = {A.x, ya, A.z}, p1 = {B.x, yb, B.z}, p2 = {B.x + nrm.x * ov, yb - drop, B.z + nrm.z * ov}, p3 = {A.x + nrm.x * ov, ya - drop, A.z + nrm.z * ov};
            float sg = va > 0 ? 1.0f : -1.0f;
            Vector3 rn = {ay.x * sg * nh, ny, ay.z * sg * nh};
            mb.set(L_3D, roofMat, roofC);
            float ta = perim / 2.5f, tb = (perim + len) / 2.5f;
            mb.quad(p0, p1, p2, p3, {ta, 0}, {tb, 0}, {tb, 0.2f}, {ta, 0.2f}, rn);
            mb.quad(p1, p0, p3, p2, {tb, 0}, {ta, 0}, {ta, 0.2f}, {tb, 0.2f}, rn);
            mb.set(L_3D, M_WOOD, mul(gab, 0.8f));
            mb.quad({p3.x, p3.y - 0.14f, p3.z}, {p2.x, p2.y - 0.14f, p2.z}, p2, p3, {ta, 0}, {tb, 0}, {tb, 0.07f}, {ta, 0.07f}, nrm);
        }
        perim += len;
    }
    // скаты: контур режется по линии конька, каждая половина - плоскость
    mb.set(L_3D, roofMat, roofC);
    for (int side = 0; side < 2; side++) {
        float sg = side ? -1.0f : 1.0f;
        std::vector<V2> half;
        for (size_t i = 0; i < n; i++) {
            V2 p = ring[i], q = ring[(i + 1) % n];
            float dp = vOf(p) * sg, dq = vOf(q) * sg;
            if (dp >= 0) half.push_back(p);
            if ((dp > 0 && dq < 0) || (dp < 0 && dq > 0)) { float t = dp / (dp - dq); half.push_back({p.x + (q.x - p.x) * t, p.z + (q.z - p.z) * t}); }
        }
        if (half.size() < 3) continue;
        Poly hp;
        hp.rings.push_back(half);
        Tris t = triangulate(hp);
        Vector3 rn = {ay.x * sg * nh, ny, ay.z * sg * nh};
        auto P3 = [&](V2 p) { return Vector3{p.x, roofY(p) + 0.03f, p.z}; };
        auto UV = [&](V2 p) { return Vector2{(p.x * ax.x + p.z * ax.z) / 2.5f, std::fabs(vOf(p)) / halfW * slopeLen / 2.5f}; };
        for (size_t i = 0; i + 2 < t.idx.size(); i += 3) {
            V2 a = t.v[t.idx[i]], c = t.v[t.idx[i + 1]], d = t.v[t.idx[i + 2]];
            mb.tri(P3(a), P3(c), P3(d), UV(a), UV(c), UV(d), rn);
        }
    }
    // печная труба у конька, если эта точка внутри дома
    {
        float uc = u0 + (u1 - u0) * rng.range(0.3f, 0.7f), vv = vc + halfW * 0.25f * (rng.irange(0, 1) ? 1.0f : -1.0f);
        V2 c = {ax.x * uc + ay.x * vv, ax.z * uc + ay.z * vv};
        bool in = false;
        for (size_t i = 0, j = n - 1; i < n; j = i++)
            if (((ring[i].z > c.z) != (ring[j].z > c.z)) && (c.x < (ring[j].x - ring[i].x) * (c.z - ring[i].z) / (ring[j].z - ring[i].z) + ring[i].x)) in = !in;
        if (in) {
            Frame F(c.x, c.z, ang, 1.0f, roofY(c) - 0.3f);
            mb.set(L_3D, M_BRICK_RED, rgb(214, 200, 196));
            mb.box(F, -0.28f, 0, -0.28f, 0.28f, rise * 0.25f + 1.0f, 0.28f, 1.6f);
        }
    }
    // ---- шаг 5.22: вход. Дверь ставится в глухую секцию стены; перед ней должно быть свободно (не дом и не проезд)
    static const Color doorTint[5] = {{150, 96, 64, 255}, {96, 120, 150, 255}, {110, 136, 104, 255}, {210, 206, 196, 255}, {120, 70, 60, 255}};
    const Color trim = row == 1 ? rgb(236, 236, 230) : rgb(214, 210, 200);
    int doorWall = -1;
    for (size_t pass = 0; pass < 2 && doorWall < 0; pass++)
        for (size_t q = 0; q < blank.size() && doorWall < 0; q++) {
            const Spot& sp = blank[q];
            if ((pass == 0) != sp.eaveSide) continue;                 // сначала стены вдоль конька: там навесу есть куда примкнуть
            float sm = (sp.s0 + sp.s1) * 0.5f;
            V2 m = {sp.a.x + (sp.c.x - sp.a.x) * sm, sp.a.z + (sp.c.z - sp.a.z) * sm};
            bool ok = true;
            for (float d : {0.8f, 1.7f, 2.8f}) ok = ok && freeAt({m.x + sp.nrm.x * d, m.z + sp.nrm.z * d}, 0.6f);
            if (ok) doorWall = (int)q;
        }
    V2 doorA{0, 0}, doorC{0, 0};
    if (doorWall >= 0) {
        const Spot& sp = blank[doorWall];
        doorA = sp.a; doorC = sp.c;
        Frame W; W.o = {sp.a.x, 0, sp.a.z}; W.f = sp.nrm; W.r = {(sp.c.x - sp.a.x) / sp.len, 0, (sp.c.z - sp.a.z) / sp.len}; W.s = 1;
        const float sm = (sp.s0 + sp.s1) * 0.5f * sp.len, bayW = (sp.s1 - sp.s0) * sp.len;
        const Color dc = doorTint[hr.irange(0, 4)];
        const bool veranda = bayW > 2.5f && hr.f() < 0.45f;
        const float py = plinth, out = veranda ? 1.9f : 1.25f, hw = veranda ? 1.2f : 0.85f;
        auto door = [&](const Frame& F, float o, float cs) {
            mb.set(L_3D, M_WHITE, trim);
            mb.box(F, o, py, cs - 0.53f, o + 0.05f, py + 2.12f, cs + 0.53f);
            mb.set(L_3D, M_DOOR, dc);
            mb.quad(F.at(o + 0.06f, py, cs - 0.45f), F.at(o + 0.06f, py, cs + 0.45f), F.at(o + 0.06f, py + 2.02f, cs + 0.45f), F.at(o + 0.06f, py + 2.02f, cs - 0.45f),
                    {0, 1}, {1, 1}, {1, 0}, {0, 0}, F.dir(1, 0, 0));
        };
        // площадка и две ступени
        mb.set(L_3D, M_CONCRETE_DIRTY, rgb(176, 172, 164));
        mb.box(W, 0.0f, 0.0f, sm - hw, out, py, sm + hw, 2.0f);
        mb.box(W, out, 0.0f, sm - 0.6f, out + 0.3f, py * 0.66f, sm + 0.6f, 2.0f);
        mb.box(W, out + 0.3f, 0.0f, sm - 0.6f, out + 0.6f, py * 0.33f, sm + 0.6f, 2.0f);
        const float ry0 = py + 2.62f, ry1 = py + 2.25f, rout = out + 0.3f, rhw = hw + 0.2f;
        if (veranda) {
            // сени: дощатые стенки до подоконника, выше - остекление в мелкую расстекловку, дверь спереди
            const float sill = py + 0.95f, topW = py + 2.2f;
            mb.set(L_3D, M_WOOD, gab);
            mb.box(W, 0.0f, py, sm - hw, out, sill, sm + hw, 1.6f);
            mb.box(W, 0.0f, topW - 0.14f, sm - hw, out, topW + 0.42f, sm + hw, 1.6f);
            mb.set(L_3D, M_WHITE, trim);
            for (float cs : {-hw, hw}) {
                mb.box(W, out - 0.09f, sill, sm + cs - 0.045f, out, topW - 0.14f, sm + cs + 0.045f);
            }
            mb.box(W, out - 0.07f, sill, sm - 0.56f, out, topW - 0.14f, sm - 0.50f);
            mb.set(L_3D, M_WHITE, rgb(52, 66, 84));
            mb.quad(W.at(out - 0.03f, sill, sm - hw), W.at(out - 0.03f, sill, sm - 0.5f), W.at(out - 0.03f, topW - 0.14f, sm - 0.5f), W.at(out - 0.03f, topW - 0.14f, sm - hw), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.f);
            mb.quad(W.at(out - 0.03f, sill, sm + 0.5f), W.at(out - 0.03f, sill, sm + hw), W.at(out - 0.03f, topW - 0.14f, sm + hw), W.at(out - 0.03f, topW - 0.14f, sm + 0.5f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.f);
            for (float sd : {-1.0f, 1.0f})
                mb.quad(W.at(0.05f, sill, sm + sd * (hw - 0.03f)), W.at(out - 0.05f, sill, sm + sd * (hw - 0.03f)), W.at(out - 0.05f, topW - 0.14f, sm + sd * (hw - 0.03f)), W.at(0.05f, topW - 0.14f, sm + sd * (hw - 0.03f)),
                        {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.dir(0, 0, sd));
            mb.set(L_3D, M_WHITE, trim);                                   // переплёты остекления
            for (float cs : {-0.85f, 0.85f}) mb.quad(W.at(out - 0.02f, sill, sm + cs - 0.02f), W.at(out - 0.02f, sill, sm + cs + 0.02f), W.at(out - 0.02f, topW - 0.14f, sm + cs + 0.02f), W.at(out - 0.02f, topW - 0.14f, sm + cs - 0.02f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.f);
            mb.set(L_3D, M_WOOD, gab);
            mb.box(W, out - 0.06f, py, sm - 0.5f, out, topW - 0.14f, sm + 0.5f, 1.6f);
            door(W, out, sm);
        } else {
            door(W, 0.0f, sm);
            mb.set(L_3D, M_WOOD, mul(gab, 0.85f));                         // столбики навеса и перильца
            for (float cs : {-hw + 0.06f, hw - 0.06f}) {
                mb.box(W, out - 0.14f, py, sm + cs - 0.05f, out - 0.04f, ry1 + 0.06f, sm + cs + 0.05f, 2.0f);
                mb.beam(W.at(0.05f, py + 0.9f, sm + cs), W.at(out - 0.09f, py + 0.9f, sm + cs), 0.05f, 0.06f);
            }
        }
        // односкатный навес (или крыша сеней)
        Vector3 q0 = W.at(0.0f, ry0, sm - rhw), q1 = W.at(0.0f, ry0, sm + rhw), q2 = W.at(rout, ry1, sm + rhw), q3 = W.at(rout, ry1, sm - rhw);
        Vector3 rn2 = Vector3Normalize({sp.nrm.x * (ry0 - ry1), rout, sp.nrm.z * (ry0 - ry1)});
        mb.set(L_3D, roofMat, roofC);
        mb.quad(q0, q1, q2, q3, {0, 0}, {rhw * 0.8f, 0}, {rhw * 0.8f, rout / 2.5f}, {0, rout / 2.5f}, rn2);
        mb.set(L_3D, M_WOOD, mul(gab, 0.72f));
        mb.quad(q0, q1, q2, q3, {0, 0}, {rhw, 0}, {rhw, rout / 2}, {0, rout / 2}, Vector3Negate(rn2));
        mb.quad({q3.x, q3.y - 0.12f, q3.z}, {q2.x, q2.y - 0.12f, q2.z}, q2, q3, {0, 0}, {1, 0}, {1, 0.06f}, {0, 0.06f}, W.f);
        // лавочка у стены рядом с входом
        if (hr.f() < 0.55f && bayW * 0.5f + 1.9f < sp.len * (1.0f - (sp.s0 + sp.s1) * 0.5f) + 0.01f) {
            const float bs = sm + hw + 0.35f;
            V2 bp = {sp.a.x + W.r.x * (bs + 0.7f) + sp.nrm.x * 0.5f, sp.a.z + W.r.z * (bs + 0.7f) + sp.nrm.z * 0.5f};
            if (freeAt(bp, 0.5f)) {
                mb.set(L_3D, M_WOOD, rgb(150, 126, 96));
                mb.box(W, 0.12f, 0.40f, bs, 0.47f, 0.45f, bs + 1.4f, 2.0f);
                mb.box(W, 0.16f, 0.0f, bs + 0.1f, 0.43f, 0.40f, bs + 0.18f, 2.0f);
                mb.box(W, 0.16f, 0.0f, bs + 1.22f, 0.43f, 0.40f, bs + 1.30f, 2.0f);
            }
        }
    }
    // жёлтая газовая труба по самой длинной стене и палисадник перед ней
    int lw = -1;
    for (size_t q = 0; q < longWalls.size(); q++) {
        const Spot& sp = longWalls[q];
        if (!sp.eaveSide || (doorWall >= 0 && sp.a.x == doorA.x && sp.a.z == doorA.z && sp.c.x == doorC.x && sp.c.z == doorC.z)) continue;
        if (lw < 0 || sp.len > longWalls[lw].len) lw = (int)q;
    }
    if (lw >= 0) {
        const Spot& sp = longWalls[lw];
        Frame W; W.o = {sp.a.x, 0, sp.a.z}; W.f = sp.nrm; W.r = {(sp.c.x - sp.a.x) / sp.len, 0, (sp.c.z - sp.a.z) / sp.len}; W.s = 1;
        if (hr.f() < 0.7f) {
            const float y = plinth + 2.36f, o = 0.09f, r = 0.022f, s0 = 0.25f, s1 = sp.len - 0.25f;
            mb.set(L_3D, M_WHITE, rgb(228, 186, 44));
            mb.quad(W.at(o + r, y - r, s0), W.at(o + r, y - r, s1), W.at(o + r, y + r, s1), W.at(o + r, y + r, s0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.f);
            mb.quad(W.at(o - r, y + r, s0), W.at(o - r, y + r, s1), W.at(o + r, y + r, s1), W.at(o + r, y + r, s0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 1, 0});
            mb.quad(W.at(o - r, y - r, s0), W.at(o - r, y - r, s1), W.at(o + r, y - r, s1), W.at(o + r, y - r, s0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
            mb.box(W, o - r, 0.0f, s0 - r, o + r, y + r, s0 + r);        // стояк от земли
        }
        // палисадник: низкий штакетник в 1,8 м от стены
        bool ok = hr.f() < 0.6f;
        const float d = 1.8f;
        for (float t : {0.0f, 0.5f, 1.0f}) {
            V2 m = {sp.a.x + (sp.c.x - sp.a.x) * t, sp.a.z + (sp.c.z - sp.a.z) * t};
            ok = ok && freeAt({m.x + sp.nrm.x * d, m.z + sp.nrm.z * d}, 0.4f) && freeAt({m.x + sp.nrm.x * d * 0.5f, m.z + sp.nrm.z * d * 0.5f}, 0.4f);
        }
        if (ok) {
            const float fh = 0.95f;
            mb.set(L_3D, M_FENCE_YARD);
            auto seg = [&](float o0, float s0, float o1, float s1) {
                float L = std::hypot(o1 - o0, s1 - s0);
                int secs = std::max(1, (int)std::lround(L / 2.0f));
                Vector3 p0 = W.at(o0, 0, s0), p1 = W.at(o1, 0, s1);
                mb.quad(p0, p1, {p1.x, fh, p1.z}, {p0.x, fh, p0.z}, {0, 1}, {(float)secs, 1}, {(float)secs, 0.297f}, {0, 0.297f}, o0 == o1 ? W.f : W.r);
            };
            seg(0.0f, 0.0f, d, 0.0f); seg(d, 0.0f, d, sp.len); seg(d, sp.len, 0.0f, sp.len);
        }
    }
}

// шаг 5.14: «обжитой» фасад хрущёвки - жёлтая газовая труба со стояками, наружные блоки кондиционеров, спутниковые
// шаг 5.56: наружные стены торговых помещений текущего дома (x0, z0, x1, z1). Там первый этаж - витрины и дверь, и детали
// жилого фасада (продух подвала - чёрный «квадрат» у двери, газовая труба, водосток) на них не ставятся.
static std::vector<std::array<float, 4>> gShopFronts;
static bool shopFrontAt(float x, float z, float r = 0.45f) {
    for (const auto& s : gShopFronts) {
        const float dx = s[2] - s[0], dz = s[3] - s[1], l2 = dx * dx + dz * dz;
        const float t = l2 > 1e-6f ? std::clamp(((x - s[0]) * dx + (z - s[1]) * dz) / l2, 0.0f, 1.0f) : 0.0f;
        if (std::hypot(x - (s[0] + dx * t), z - (s[1] + dz * t)) < r) return true;
    }
    return false;
}

// шаг 5.64: надпись из баллончика на стене. c - середина надписи (уже отодвинута от стены на пару сантиметров), n - нормаль
// стены, w и h - размер, cell - клетка картинки graffiti.png (0..7). «Вправо» считается от нормали, поэтому текст не зеркалится
static void graffitiQuad(MeshBuilder& mb, Vector3 c, Vector3 n, float w, float h, int cell, int fade = 0) {
    const Vector3 rt = {n.z * w * 0.5f, 0, -n.x * w * 0.5f};
    const float e = 0.004f, u0 = (cell % 2) * 0.5f + e, u1 = u0 + 0.5f - 2 * e, v0 = ((cell / 2) % 4) * 0.25f + e, v1 = v0 + 0.25f - 2 * e;
    const int g = 255 - (fade % 4) * 14;                       // старые надписи бледнее
    const int layer0 = mb.layer, mat0 = mb.mat; const Color col0 = mb.color;
    mb.set(L_3D, M_GRAFFITI, rgb(g, g, g));
    mb.quad({c.x - rt.x, c.y - h * 0.5f, c.z - rt.z}, {c.x + rt.x, c.y - h * 0.5f, c.z + rt.z}, {c.x + rt.x, c.y + h * 0.5f, c.z + rt.z}, {c.x - rt.x, c.y + h * 0.5f, c.z - rt.z},
            {u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}, n);
    mb.set(layer0, mat0, col0);
}
int gGraffitiN = 0;             // сколько надписей поставлено (для проверки)

// тарелки, водосточные трубы, продухи в цоколе. Геометрии немного: труба - три грани, тарелка - веер из 8 треугольников.
static void facadeDetails(MeshBuilder& mb, const Building& b, V2 a, V2 c, Vector3 nrm, float len, int nb, float plinth, float FLOOR,
                          int wallIdx, int fcol, int logCol, float top) {
    Frame W; W.o = {a.x, 0, a.z}; W.f = nrm; W.r = {(c.x - a.x) / len, 0, (c.z - a.z) / len}; W.s = 1;
    const float bw = len / nb;
    auto hashOf = [&](int k, int lv) {
        unsigned h = (unsigned)(b.seed * 73 + wallIdx * 1013 + k * 151 + lv * 7919 + 5);
        h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; h *= 0x27d4eb2du; h ^= h >> 13;
        return h;
    };
    auto isLog = [&](int k) { return logCol >= 0 && k >= 0 && k < nb && (fcol + k) % 4 == logCol; };
    // труба: три видимые грани (перед, верх, низ) без торцов
    auto pipeH = [&](float s0, float s1, float y, float out, float r) {
        mb.quad(W.at(out + r, y - r, s0), W.at(out + r, y - r, s1), W.at(out + r, y + r, s1), W.at(out + r, y + r, s0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.f);
        mb.quad(W.at(out - r, y + r, s0), W.at(out - r, y + r, s1), W.at(out + r, y + r, s1), W.at(out + r, y + r, s0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 1, 0});
        mb.quad(W.at(out - r, y - r, s0), W.at(out - r, y - r, s1), W.at(out + r, y - r, s1), W.at(out + r, y - r, s0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
    };
    auto pipeV = [&](float s, float y0, float y1, float out, float r) {
        mb.quad(W.at(out + r, y0, s - r), W.at(out + r, y0, s + r), W.at(out + r, y1, s + r), W.at(out + r, y1, s - r), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.f);
        mb.quad(W.at(out - r, y0, s - r), W.at(out + r, y0, s - r), W.at(out + r, y1, s - r), W.at(out - r, y1, s - r), {0, 0}, {1, 0}, {1, 1}, {0, 1}, Vector3Negate(W.r));
        mb.quad(W.at(out - r, y0, s + r), W.at(out + r, y0, s + r), W.at(out + r, y1, s + r), W.at(out - r, y1, s + r), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.r);
    };
    auto shopAt = [&](float s) { const Vector3 q = W.at(0, 0, s); return shopFrontAt(q.x, q.z); };
    bool anyShop = false;
    if (!gShopFronts.empty()) for (float s = 0.0f; s <= len && !anyShop; s += 0.5f) anyShop = shopAt(s);
    const bool khr = b.levels >= 3 && b.levels <= 5;
    if (khr && len >= 9.0f && (hashOf(-1, 0) % 3) != 0 && !anyShop) {
        const float gy = plinth + 2.78f;
        mb.set(L_3D, M_WHITE, rgb(244, 200, 40));
        pipeH(0.45f, len - 0.45f, gy, 0.12f, 0.042f);
        pipeV(0.45f, 0.0f, gy, 0.12f, 0.042f);                                       // ввод из земли
        for (int k = 1; k < nb; k += 2) {
            if (isLog(k - 1) || isLog(k)) continue;
            pipeV(k * bw, gy, plinth + (b.levels - 1) * FLOOR + 1.3f, 0.08f, 0.028f);
        }
        mb.set(L_3D, M_WHITE, rgb(190, 60, 44));                                     // кран на вводе
        mb.box(W, 0.06f, 1.35f, 0.39f, 0.2f, 1.5f, 0.51f, 1.0f, true);
    }
    if (len >= 10.0f) {                                                              // водосточные трубы по краям
        mb.set(L_3D, M_METAL_GRAY, rgb(120, 124, 128));
        if (!shopAt(0.22f)) pipeV(0.22f, 0.25f, top - 0.5f, 0.09f, 0.05f);
        if (len >= 24.0f && !shopAt(len - 0.22f)) pipeV(len - 0.22f, 0.25f, top - 0.5f, 0.09f, 0.05f);
    }
    // шаг 5.64: надписи из баллончика на простенках первого этажа (не на витринах и не на лоджиях)
    for (int k = 1; k < nb; k++) {
        const unsigned h = hashOf(k, 97);
        if (h % 9 != 0 || isLog(k - 1) || isLog(k)) continue;
        const float s = k * bw;
        if (anyShop && (shopAt(s) || shopAt(s - 0.9f) || shopAt(s + 0.9f))) continue;
        const float w = 1.25f + 0.5f * ((h >> 8) & 255) / 255.0f;
        graffitiQuad(mb, W.at(0.02f, 0.62f + 0.75f * ((h >> 16) & 255) / 255.0f, s), W.f, w, w * 0.25f, (int)((h >> 24) % 8), (int)(h >> 4));
        gGraffitiN++;
    }
    for (int k = 0; k < nb; k++) {
        if (plinth > 0.3f && k % 3 == 1 && !(anyShop && (shopAt((k + 0.5f) * bw) || shopAt((k + 0.5f) * bw - 0.3f) || shopAt((k + 0.5f) * bw + 0.3f)))) {      // продух подвала
            float sc = (k + 0.5f) * bw;
            mb.set(L_3D, M_WHITE, rgb(34, 34, 36));
            mb.quad(W.at(0.012f, 0.16f, sc - 0.28f), W.at(0.012f, 0.16f, sc + 0.28f), W.at(0.012f, 0.42f, sc + 0.28f), W.at(0.012f, 0.42f, sc - 0.28f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.f);
        }
        if (isLog(k)) continue;
        for (int lv = 0; lv < b.levels; lv++) {
            unsigned h = hashOf(k, lv);
            int roll = h % 100;
            float sc = (k + 0.5f) * bw, wb = plinth + lv * FLOOR + 0.92f;
            if (roll < 6 && lv > 0) {                                                // кондиционер под окном
                float s0 = sc + ((h >> 8) & 1 ? 0.05f : -0.85f);
                mb.set(L_3D, M_WHITE, (h >> 9) % 4 == 0 ? rgb(198, 196, 186) : rgb(228, 228, 222));
                mb.box(W, 0.02f, wb - 0.66f, s0, 0.31f, wb - 0.12f, s0 + 0.8f, 1.0f, true);
                mb.set(L_3D, M_WHITE, rgb(66, 70, 74));
                mb.quad(W.at(0.315f, wb - 0.6f, s0 + 0.08f), W.at(0.315f, wb - 0.6f, s0 + 0.5f), W.at(0.315f, wb - 0.18f, s0 + 0.5f), W.at(0.315f, wb - 0.18f, s0 + 0.08f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, W.f);
            } else if (roll >= 6 && roll < 9 && lv > 0) {                            // спутниковая тарелка сбоку от окна
                float sgn = (h >> 8) & 1 ? 1.0f : -1.0f;
                Vector3 ctr = W.at(0.42f, wb + 0.5f, sc + sgn * 0.98f);
                Vector3 d = Vector3Normalize(Vector3Add(Vector3Add(Vector3Scale(W.f, 0.8f), Vector3{0, 0.45f, 0}), Vector3Scale(W.r, 0.35f * (((h >> 10) & 1) ? 1.0f : -1.0f))));
                Vector3 u = Vector3Normalize(Vector3CrossProduct(d, {0, 1, 0})), v = Vector3CrossProduct(u, d);
                const float R = 0.33f;
                mb.set(L_3D, M_WHITE, (h >> 12) % 3 == 0 ? rgb(150, 152, 156) : rgb(232, 232, 228));
                Vector3 hub = Vector3Subtract(ctr, Vector3Scale(d, 0.07f));
                for (int q = 0; q < 8; q++) {
                    float a0 = q * 0.7853982f, a1 = (q + 1) * 0.7853982f;
                    Vector3 p0 = Vector3Add(ctr, Vector3Add(Vector3Scale(u, std::cos(a0) * R), Vector3Scale(v, std::sin(a0) * R)));
                    Vector3 p1 = Vector3Add(ctr, Vector3Add(Vector3Scale(u, std::cos(a1) * R), Vector3Scale(v, std::sin(a1) * R)));
                    mb.tri(hub, p0, p1, {0, 0}, {1, 0}, {1, 1}, d);
                    mb.tri(hub, p0, p1, {0, 0}, {1, 0}, {1, 1}, Vector3Negate(d));
                }
                mb.set(L_3D, M_WHITE, rgb(90, 92, 96));
                mb.beam(W.at(0.0f, wb + 0.3f, sc + sgn * 0.98f), hub, 0.035f, 0.035f);
            }
        }
    }
}

// шаг 5.15: атлас yard_atlas.png (tools/make_home_tex.py): ограждения и остекление балконов, бельё, цветочные ящики,
// двери подъездов, доска объявлений, таблички. Клетки заданы в пикселях атласа 1024 x 1024.
struct YCell { float x, y, w, h; };
static const YCell YC_RAIL[8] = {{0, 0, 256, 128}, {256, 0, 256, 128}, {512, 0, 256, 128}, {768, 0, 256, 128}, {0, 128, 256, 128}, {256, 128, 256, 128}, {512, 128, 256, 128}, {768, 128, 256, 128}};
static const YCell YC_GLAZE[4] = {{0, 256, 256, 160}, {256, 256, 256, 160}, {512, 256, 256, 160}, {768, 256, 256, 160}};
static const YCell YC_LAUNDRY[4] = {{0, 420, 256, 96}, {256, 420, 256, 96}, {512, 420, 256, 96}, {768, 420, 256, 96}};
static const YCell YC_FLOWERS[2] = {{0, 520, 256, 72}, {256, 520, 256, 72}};
static const YCell YC_RUG = {532, 524, 130, 66}, YC_BOARD = {512, 608, 256, 200}, YC_NOTICE = {768, 608, 256, 60}, YC_GRAFFITI = {768, 676, 256, 120}, YC_ADS = {768, 804, 256, 116};
static const YCell YC_DOOR[2] = {{0, 608, 256, 416}, {256, 608, 256, 416}};
// четырёхугольник с клеткой атласа: вершины - низ слева, низ справа, верх справа, верх слева (если смотреть на лицо)
static void yardQuad(MeshBuilder& mb, const YCell& c, Vector3 bl, Vector3 br, Vector3 tr, Vector3 tl, Vector3 n) {
    const float A = 1024.0f, e = 1.5f;
    mb.quad(bl, br, tr, tl, {(c.x + e) / A, (c.y + c.h - e) / A}, {(c.x + c.w - e) / A, (c.y + c.h - e) / A}, {(c.x + c.w - e) / A, (c.y + e) / A}, {(c.x + e) / A, (c.y + e) / A}, n);
}

// шаг 5.64: тень в стыке стены и земли. Вдоль каждой стены на земле лежит полоса шириной чуть больше метра: у самой стены
// темнее, к краю сходит на нет (прозрачность - в цвете вершин, материал M_SHADOW). На внешних углах - веер. Без неё дом
// выглядит поставленным на землю, как коробка на стол
int gSkirtN = 0;
static void contactSkirt(MeshBuilder& mb, const Poly& poly) {
    const float W1 = 0.32f, W2 = 1.15f, A0 = 0.36f, A1 = 0.17f;
    auto col = [](float v) { return Color{0, 0, 0, (unsigned char)(v * 255.0f)}; };
    const Vector3 U = {0, 1, 0};
    const int layer0 = mb.layer, mat0 = mb.mat; const Color col0 = mb.color;
    mb.set(L_MARK, M_SHADOW, WHITE);
    auto band = [&](Vector3 a0, Vector3 a1, Vector3 b0, Vector3 b1, float ca, float cb) {     // a - ближе к стене, b - дальше
        mb.quadN(a0, a1, b1, b0, {0, 0}, {1, 0}, {1, 1}, {0, 1}, U, U, U, U, col(ca), col(ca), col(cb), col(cb));
    };
    for (const auto& ring : poly.rings) {
        const size_t n = ring.size();
        if (n < 3) continue;
        for (size_t i = 0; i < n; i++) {
            const V2 a = ring[i], c = ring[(i + 1) % n], d = ring[(i + 2) % n];
            const float len = std::hypot(c.x - a.x, c.z - a.z);
            if (len < 0.05f) continue;
            const float dx = (c.x - a.x) / len, dz = (c.z - a.z) / len, nx = dz, nz = -dx;
            const Vector3 A = {a.x, 0, a.z}, C = {c.x, 0, c.z};
            band(A, C, {a.x + nx * W1, 0, a.z + nz * W1}, {c.x + nx * W1, 0, c.z + nz * W1}, A0, A1);
            band({a.x + nx * W1, 0, a.z + nz * W1}, {c.x + nx * W1, 0, c.z + nz * W1}, {a.x + nx * W2, 0, a.z + nz * W2}, {c.x + nx * W2, 0, c.z + nz * W2}, A1, 0.0f);
            gSkirtN++;
            const float l2 = std::hypot(d.x - c.x, d.z - c.z);
            if (l2 < 0.05f) continue;
            const float ex = (d.x - c.x) / l2, ez = (d.z - c.z) / l2, mx = ez, mz = -ex;
            if ((nx * ex + nz * ez) >= -0.02f) continue;        // угол внутренний (или стена прямая): полосы и так сходятся
            const int fan = 3;
            for (int k = 0; k < fan; k++) {
                auto dirAt = [&](float t) { float x = nx + (mx - nx) * t, z = nz + (mz - nz) * t, l = std::hypot(x, z); return V2{x / l, z / l}; };
                const V2 p = dirAt((float)k / fan), q = dirAt((float)(k + 1) / fan);
                const Vector3 P1 = {c.x + p.x * W1, 0, c.z + p.z * W1}, Q1 = {c.x + q.x * W1, 0, c.z + q.z * W1};
                mb.triN(C, P1, Q1, U, U, U, {0, 0}, {1, 0}, {1, 1}, col(A0), col(A1), col(A1));
                band(P1, Q1, {c.x + p.x * W2, 0, c.z + p.z * W2}, {c.x + q.x * W2, 0, c.z + q.z * W2}, A1, 0.0f);
            }
        }
    }
    mb.set(layer0, mat0, col0);
}

static void buildBuildings(City& city, MeshBuilder& mb) {
    const float FLOOR = 3.0f, BAY = 3.2f;
    int bindex = -1;
    std::vector<const Obj*> entr;           // шаг 5.21: подъезды - над ними на фасаде столбец лестничной клетки
    for (const Obj& o : city.objs) if (o.type == "entrance" && o.param >= 0.5f) entr.push_back(&o);
    for (Building& b : city.buildings) {
        bindex++;
        RNG rng((uint32_t)b.seed * 2654435761u + 17u);
        if (b.kind != 10) contactSkirt(mb, b.poly);
        if (b.kind == 8) { buildPavilion(city, b, bindex, mb, rng); continue; }
        if (b.kind == 9) { buildHouse(city, b, mb, rng); continue; }
        if (b.kind == 10) { b.height = bindex == city.bankBuilding ? 12.6f : bindex == city.airBuilding ? 7.4f : 7.3f; continue; }               // станции служб строит propStation (stations.inc)
        if (b.model > 0) { b.height = 2.4f + 3.0f * b.levels; continue; }   // шаг 5.20: дом стоит готовой 3D-моделью (main.cpp, mdl::addBuilding)
        std::vector<int> premOf;
        for (size_t pi = 0; pi < city.premises.size(); pi++)
            if (city.premises[pi].building == bindex) premOf.push_back((int)pi);
        gShopFronts.clear();
        for (int pi : premOf) {
            const Premise& P = city.premises[pi];
            for (size_t k = 0; k < P.pts.size(); k++) {
                if (k < P.ext.size() && !P.ext[k]) continue;
                const V2 p0 = P.pts[k], p1 = P.pts[(k + 1) % P.pts.size()];
                gShopFronts.push_back({p0.x, p0.z, p1.x, p1.z});
            }
        }
        KindInfo K = KINDS[b.kind < 0 || b.kind > 7 ? 6 : b.kind];
        int facadeMat = K.facade, plainMat = K.plain;
        if (b.kind == 0 && b.levels <= 5) facadeMat = M_FAC_PANEL5;      // шаг 5.21: панельная пятиэтажка - свой фасад (серия 1-464)
        float plainS = K.plainS;
        if (b.kind == 5) {      // гаражи: ржавый металл / кирпич / серый металл
            int v = rng.irange(0, 2);
            plainMat = v == 0 ? M_METAL_RUST : (v == 1 ? M_BRICK_RED : M_METAL_GRAY);
            plainS = v == 1 ? 1.6f : 2.5f;
        } else if (b.kind == 6) {
            int v = rng.irange(0, 2);
            plainMat = v == 0 ? M_CONCRETE_DIRTY : (v == 1 ? M_BRICK_WHITE : M_BRICK_RED);
            plainS = v == 0 ? 3.0f : 1.6f;
        }
        Color tint = buildingTint(b, rng);
        float plinth = K.windows ? 0.6f : 0.0f;
        float parapet = K.windows ? 0.5f : 0.25f;
        float wallH;
        if (K.windows) wallH = b.levels * FLOOR;
        else wallH = b.kind == 5 ? 2.5f * b.levels : 3.2f * b.levels;
        if (b.h > 2.0f && !K.windows) wallH = b.h - parapet;
        float top = plinth + wallH + parapet;
        b.height = top;
        int rowOff = rng.irange(0, 3);

        for (size_t ri = 0; ri < b.poly.rings.size(); ri++) {
            const auto& ring = b.poly.rings[ri];
            size_t n = ring.size();
            float perim = 0;
            for (size_t i = 0; i < n; i++) {
                V2 a = ring[i], c = ring[(i + 1) % n];
                float len = std::hypot(c.x - a.x, c.z - a.z);
                if (len < 0.01f) continue;
                Vector3 nrm = {(c.z - a.z) / len, 0, -(c.x - a.x) / len};
                // вырезы под торговые помещения: там фасад первого этажа - настоящие стены с витринами (их строит Shop)
                std::vector<std::pair<float, float>> cuts;
                float cutH = 0;
                for (int pi : premOf) {
                    const Premise& P = city.premises[pi];
                    size_t pn = P.pts.size();
                    for (size_t k = 0; k < pn; k++) {
                        if (k < P.ext.size() && !P.ext[k]) continue;
                        V2 p0 = P.pts[k], p1 = P.pts[(k + 1) % pn];
                        float dx = (c.x - a.x) / len, dz = (c.z - a.z) / len;
                        float s0 = (p0.x - a.x) * dx + (p0.z - a.z) * dz, s1 = (p1.x - a.x) * dx + (p1.z - a.z) * dz;
                        float r0 = std::fabs((p0.x - a.x) * dz - (p0.z - a.z) * dx), r1 = std::fabs((p1.x - a.x) * dz - (p1.z - a.z) * dx);
                        if (r0 > 0.35f || r1 > 0.35f) continue;
                        if (s0 > s1) std::swap(s0, s1);
                        s0 = std::max(0.0f, s0); s1 = std::min(len, s1);
                        if (s1 - s0 < 0.2f) continue;
                        cuts.push_back({s0 / len, s1 / len});
                        cutH = std::max(cutH, P.ceil + PREMISE_LINTEL);
                    }
                }
                std::sort(cuts.begin(), cuts.end());
                auto wall = [&](float y0, float y1, Vector2 t0, Vector2 t1, float sa = 0.0f, float sb = 1.0f) {
                    // t0 = uv нижнего левого (у точки a), t1 = uv верхнего правого (у точки c)
                    auto piece = [&](float s0, float s1, float ya, float yb) {
                        if (s1 - s0 < 1e-4f || yb - ya < 1e-3f) return;
                        auto U = [&](float s) { return t0.x + (t1.x - t0.x) * s; };
                        auto V = [&](float y) { return t0.y + (t1.y - t0.y) * (y - y0) / (y1 - y0); };
                        Vector3 A = {a.x + (c.x - a.x) * s0, 0, a.z + (c.z - a.z) * s0}, B = {a.x + (c.x - a.x) * s1, 0, a.z + (c.z - a.z) * s1};
                        mb.quad({A.x, ya, A.z}, {B.x, ya, B.z}, {B.x, yb, B.z}, {A.x, yb, A.z},
                                {U(s0), V(ya)}, {U(s1), V(ya)}, {U(s1), V(yb)}, {U(s0), V(yb)}, nrm);
                    };
                    if (cuts.empty() || y0 >= cutH) { piece(sa, sb, y0, y1); return; }
                    float ym = std::min(y1, cutH), s = sa;
                    for (auto& ct : cuts) { piece(s, std::min(sb, ct.first), y0, ym); s = std::max(s, std::min(sb, ct.second)); }
                    piece(s, sb, y0, ym);
                    piece(sa, sb, ym, y1);
                };
                float u0 = perim / plainS, u1 = (perim + len) / plainS;
                if (plinth > 0) {
                    mb.set(L_3D, M_CONCRETE_DIRTY, rgb(170, 168, 165));
                    wall(0, plinth, {perim / 3.0f, 0}, {(perim + len) / 3.0f, -plinth / 3.0f});
                }
                if (K.windows && len >= 2.4f) {
                    // шаг 5.21: стена делится на участки. Над каждым подъездом - столбец лестничной клетки шириной в один
                    // шаг окон (узкие окна между этажами), его ось совпадает с дверью; между столбцами - обычные пролёты.
                    const int fcolSeg = rng.irange(0, 3);
                    struct Span { float lo, hi; float su; bool st; };
                    std::vector<Span> spans;
                    if (b.kind <= 2 && cuts.empty() && b.levels >= 3) {
                        const float dx = (c.x - a.x) / len, dz = (c.z - a.z) / len, HS = BAY * 0.5f;
                        std::vector<float> es;
                        for (const Obj* e : entr) {
                            if (e->x < b.minx - 2 || e->x > b.maxx + 2 || e->z < b.minz - 2 || e->z > b.maxz + 2) continue;
                            float s = (e->x - a.x) * dx + (e->z - a.z) * dz, r = std::fabs((e->x - a.x) * dz - (e->z - a.z) * dx);
                            if (r > 1.0f || s < -0.05f || s > len + 0.05f) continue;
                            if (std::cos(e->ang) * nrm.x + std::sin(e->ang) * nrm.z < 0.7f) continue;       // подъезд на другой стене угла
                            es.push_back(s);
                        }
                        std::sort(es.begin(), es.end());
                        float cur = 0;
                        for (float s : es) {
                            float lo = std::max(cur, s - HS), hi = std::min(len, s + HS);
                            if (hi - lo < 0.05f) continue;
                            if (lo - cur > 0.02f) spans.push_back({cur, lo, 0, false});
                            spans.push_back({lo, hi, (lo - (s - HS)) / BAY, true});
                            cur = hi;
                        }
                        if (len - cur > 0.02f) spans.push_back({cur, len, 0, false});
                    } else spans.push_back({0, len, 0, false});
                    const V2 aSeg = a, cSeg = c; const float lenSeg = len;
                    auto& wallSeg = wall;
                    int spanNo = -1;
                    for (const Span& sp : spans) {
                    spanNo++;
                    const float f0 = sp.lo / lenSeg, f1 = sp.hi / lenSeg;
                    auto wall = [&](float y0, float y1, Vector2 t0, Vector2 t1, float sa = 0.0f, float sb = 1.0f) {
                        // uv заданы для участка; пересчитываем их на всю стену и рисуем нужный кусок
                        float m = (t1.x - t0.x) / (f1 - f0);
                        wallSeg(y0, y1, {t0.x - m * f0, t0.y}, {t0.x - m * f0 + m, t1.y}, f0 + (f1 - f0) * sa, f0 + (f1 - f0) * sb);
                    };
                    if (sp.st) {
                        const float sv = (facadeMat == M_FAC_PANEL ? 0 : facadeMat == M_FAC_PANEL5 ? 1 : facadeMat == M_FAC_BRICK_RED ? 2 : 3) * 0.25f;
                        mb.set(L_3D, M_FAC_STAIR, tint);
                        wall(plinth, plinth + wallH, {sv + 0.25f * sp.su, b.levels * 0.25f}, {sv + 0.25f * (sp.su + (sp.hi - sp.lo) / BAY), 0.0f});
                        continue;
                    }
                    const V2 a = {aSeg.x + (cSeg.x - aSeg.x) * f0, aSeg.z + (cSeg.z - aSeg.z) * f0}, c = {aSeg.x + (cSeg.x - aSeg.x) * f1, aSeg.z + (cSeg.z - aSeg.z) * f1};
                    const float len = sp.hi - sp.lo;
                    if (len < 1.5f) {                                   // узкий простенок - без окон
                        mb.set(L_3D, plainMat, mul(tint, 0.94f));
                        wall(plinth, plinth + wallH, {u0, -plinth / plainS}, {u0 + len / plainS, -(plinth + wallH) / plainS});
                        continue;
                    }
                    int nb = std::max(1, (int)std::lround(len / BAY));
                    int fcol = (fcolSeg + spanNo * 3) & 3;
                    float fu0 = fcol * 0.25f;
                    std::vector<char> stair(nb, 0); const bool anyStair = false;
                    // шаг 5.7: настоящие балконы. На текстуре фасада один столбец из четырёх - лоджии; перед ними ставим
                    // плиту и ограждение, часть балконов застеклена, у части свой цвет обшивки.
                    int logCol = (facadeMat == M_FAC_PANEL || facadeMat == M_FAC_PANEL5) ? 1 : (facadeMat == M_FAC_BRICK_RED || facadeMat == M_FAC_BRICK_WHITE) ? 2 : -1;
                    if (logCol >= 0 && b.levels >= 2 && len / nb > 2.6f) {
                        float bw = len / nb;
                        float ang = std::atan2(nrm.z, nrm.x);
                        static const Color skins[] = {{176, 190, 200, 255}, {150, 168, 150, 255}, {196, 186, 160, 255}, {120, 140, 165, 255}, {205, 205, 200, 255}, {160, 120, 96, 255}};
                        Color house = skins[rng.irange(0, 5)]; (void)house;
                        const int houseRail = (int)(((unsigned)b.seed * 2654435761u >> 9) % 8u);
                        for (int k = 0; k < nb; k++) {
                            if ((fcol + k) % 4 != logCol || stair[k]) continue;
                            float sc = (k + 0.5f) / nb;
                            Frame F(a.x + (c.x - a.x) * sc, a.z + (c.z - a.z) * sc, ang);
                            float hw = std::min(bw * 0.5f - 0.28f, 1.45f), dp = 0.92f;
                            // геометрии немного: балконов в районе тысячи. Боковые стенки - общие на весь столбец (как у лоджий
                            // панельных домов), на каждый этаж - плита (верх, низ, торец) и ограждение (снаружи и изнутри).
                            float yb = plinth + FLOOR - 0.06f, yt = plinth + b.levels * FLOOR - 0.35f;
                            mb.set(L_3D, M_CONCRETE, mul(tint, 0.9f));
                            for (int sgn = -1; sgn <= 1; sgn += 2) {
                                float lr = sgn * hw;
                                Vector3 q0 = F.at(0, yb, lr), q1 = F.at(dp, yb, lr), q2 = F.at(dp, yt, lr), q3 = F.at(0, yt, lr);
                                mb.quad(q0, q1, q2, q3, {0, 0}, {0.4f, 0}, {0.4f, (yt - yb) / 2.5f}, {0, (yt - yb) / 2.5f}, F.dir(0, 0, (float)sgn));
                                mb.quad(q0, q1, q2, q3, {0, 0}, {0.4f, 0}, {0.4f, (yt - yb) / 2.5f}, {0, (yt - yb) / 2.5f}, F.dir(0, 0, (float)-sgn));
                            }
                            for (int lv = 1; lv < b.levels; lv++) {
                                float y = plinth + lv * FLOOR;
                                unsigned hh = (unsigned)(b.seed * 31 + k * 131 + lv * 977 + (int)i * 7 + spanNo * 53);
                                hh ^= hh >> 13; hh *= 0x5bd1e995u; hh ^= hh >> 15;
                                mb.set(L_3D, M_CONCRETE, rgb(188, 186, 180));
                                Vector2 u0 = {0, 0}, u1 = {1, 0}, u2 = {1, 0.4f}, u3 = {0, 0.4f};
                                mb.quad(F.at(0, y + 0.08f, -hw), F.at(dp, y + 0.08f, -hw), F.at(dp, y + 0.08f, hw), F.at(0, y + 0.08f, hw), u0, u1, u2, u3, UP);
                                mb.quad(F.at(0, y - 0.06f, -hw), F.at(dp, y - 0.06f, -hw), F.at(dp, y - 0.06f, hw), F.at(0, y - 0.06f, hw), u0, u1, u2, u3, {0, -1, 0});
                                // шаг 5.15: у балконов своё лицо. Ограждение - из атласа (бетонный экран, крашеный лист, профлист,
                                // вагонка, сайдинг, решётка): у дома есть «родное», но треть жильцов обшила по-своему. Почти половина
                                // застеклена, на остальных сушится бельё, стоят ящики с цветами или висит коврик.
                                int rk = hh % 10 < 3 ? (int)((hh >> 4) % 8) : houseRail;
                                const float rh = 1.02f;
                                unsigned char sh = (unsigned char)(214 + (hh >> 20) % 40);
                                Vector3 r0 = F.at(dp, y - 0.06f, hw), r1 = F.at(dp, y - 0.06f, -hw), r2 = F.at(dp, y + rh, -hw), r3 = F.at(dp, y + rh, hw);
                                mb.set(L_3D, M_YARD, rgb(sh, sh, sh));
                                yardQuad(mb, YC_RAIL[rk], r0, r1, r2, r3, F.dir(1, 0, 0));
                                yardQuad(mb, YC_RAIL[rk], r0, r1, r2, r3, F.dir(-1, 0, 0));
                                if ((hh >> 11) % 100 < 45) {                                 // застеклённый: рама от ограждения до плиты сверху
                                    float ytop = y + FLOOR - 0.06f;
                                    yardQuad(mb, YC_GLAZE[(hh >> 18) % 4], r3, r2, F.at(dp, ytop, -hw), F.at(dp, ytop, hw), F.dir(1, 0, 0));
                                } else {
                                    unsigned q = (hh >> 22) % 100;
                                    if (q < 36) {                                            // бельё на верёвке
                                        float w2 = hw * 0.94f, d2 = dp - 0.2f;
                                        mb.set(L_3D, M_YARD, WHITE);
                                        yardQuad(mb, YC_LAUNDRY[(hh >> 5) % 4], F.at(d2, y + 1.12f, w2), F.at(d2, y + 1.12f, -w2), F.at(d2, y + 1.12f + w2 * 0.75f, -w2), F.at(d2, y + 1.12f + w2 * 0.75f, w2), F.dir(1, 0, 0));
                                    } else if (q < 54) {                                     // ящик с цветами на перилах
                                        float off = (((hh >> 5) % 5) - 2.0f) * 0.12f;
                                        mb.set(L_3D, M_YARD, WHITE);
                                        yardQuad(mb, YC_FLOWERS[(hh >> 9) % 2], F.at(dp + 0.03f, y + rh - 0.16f, off + 0.6f), F.at(dp + 0.03f, y + rh - 0.16f, off - 0.6f),
                                                 F.at(dp + 0.03f, y + rh + 0.18f, off - 0.6f), F.at(dp + 0.03f, y + rh + 0.18f, off + 0.6f), F.dir(1, 0, 0));
                                    } else if (q < 62) {                                     // коврик проветривается
                                        float off = (((hh >> 5) % 5) - 2.0f) * 0.15f;
                                        mb.set(L_3D, M_YARD, WHITE);
                                        yardQuad(mb, YC_RUG, F.at(dp + 0.03f, y + rh - 0.52f, off + 0.5f), F.at(dp + 0.03f, y + rh - 0.52f, off - 0.5f),
                                                 F.at(dp + 0.03f, y + rh + 0.01f, off - 0.5f), F.at(dp + 0.03f, y + rh + 0.01f, off + 0.5f), F.dir(1, 0, 0));
                                    }
                                }
                            }
                        }
                    }
                    mb.set(L_3D, facadeMat, tint);
                    if (cuts.empty() && !anyStair) wall(plinth, plinth + wallH, {fu0, rowOff * 0.25f + b.levels * 0.25f}, {fu0 + nb * 0.25f, rowOff * 0.25f});
                    else if (cuts.empty()) {
                        // стена кусками: обычные пролёты и столбцы лестничных клеток над подъездами
                        const float sv = (facadeMat == M_FAC_PANEL ? 0 : facadeMat == M_FAC_PANEL5 ? 1 : facadeMat == M_FAC_BRICK_RED ? 2 : 3) * 0.25f;
                        int k0 = 0;
                        for (int k = 0; k <= nb; k++) {
                            if (k < nb && !stair[k]) continue;
                            if (k > k0) {
                                mb.set(L_3D, facadeMat, tint);
                                wall(plinth, plinth + wallH, {fu0, rowOff * 0.25f + b.levels * 0.25f}, {fu0 + nb * 0.25f, rowOff * 0.25f}, (float)k0 / nb, (float)k / nb);
                            }
                            if (k < nb) {
                                mb.set(L_3D, M_FAC_STAIR, tint);
                                wall(plinth, plinth + wallH, {sv - k * 0.25f, b.levels * 0.25f}, {sv - k * 0.25f + nb * 0.25f, 0.0f}, (float)k / nb, (float)(k + 1) / nb);
                            }
                            k0 = k + 1;
                        }
                    } else {
                        // Над витринами магазина и рядом с ними окна первого этажа не рисуем: иначе от них остаются
                        // обрезки над вывеской и половинки сбоку. Секции, которые задевает вырез, получают гладкий пояс.
                        std::vector<char> blank(nb, 0);
                        for (auto& ct : cuts)
                            for (int k = 0; k < nb; k++)
                                if (ct.second * nb > k + 0.02f && ct.first * nb < k + 0.98f) blank[k] = 1;
                        float yg = plinth + FLOOR, vg = rowOff * 0.25f + (b.levels - 1) * 0.25f;
                        if (b.levels > 1) wall(yg, plinth + wallH, {fu0, vg}, {fu0 + nb * 0.25f, rowOff * 0.25f});
                        for (int k = 0; k < nb; k++) {
                            float sa = (float)k / nb, sb = (float)(k + 1) / nb;
                            if (!blank[k]) { mb.set(L_3D, facadeMat, tint); wall(plinth, yg, {fu0, vg + 0.25f}, {fu0 + nb * 0.25f, vg}, sa, sb); }
                            else { mb.set(L_3D, plainMat, mul(tint, 0.86f)); wall(plinth, yg, {u0, -plinth / plainS}, {u1, -yg / plainS}, sa, sb); }
                        }
                    }
                    {   // шаг 5.55: под каждым окном - настоящий отлив (жестяной подоконник): выступает из стены на 9 см,
                        // бросает тень и виден сбоку. Окна в текстуре стоят на известных местах (середина пролёта, низ на 0,78 м от пола)
                        const char* cols = facadeMat == M_FAC_PANEL ? "wlnn" : facadeMat == M_FAC_PANEL5 ? "nbnn" : (facadeMat == M_FAC_BRICK_RED || facadeMat == M_FAC_BRICK_WHITE) ? "nnbn" : nullptr;
                        if (cols && b.kind <= 2) {
                            const float bw = len / nb, angS = std::atan2(nrm.z, nrm.x);
                            const int topS = std::min(b.levels, 5);
                            const Vector2 z0 = {0, 0};
                            for (int k = 0; k < nb; k++) {
                                const char kd = cols[(fcol + k) % 4];
                                if (stair[k] || kd == 'l' || kd == 'b') continue;
                                const float hw2 = (kd == 'n' ? 1.32f : 1.95f) * bw / 3.2f * 0.5f + 0.06f, sc = (k + 0.5f) / nb;
                                Frame F(a.x + (c.x - a.x) * sc, a.z + (c.z - a.z) * sc, angS);
                                for (int lv = cuts.empty() ? 0 : 1; lv < topS; lv++) {
                                    const float y = plinth + lv * FLOOR + 0.26f * FLOOR, o = 0.09f, y1 = y - 0.030f, y2 = y - 0.058f;
                                    mb.set(L_3D, M_WHITE, rgb(202, 205, 208));
                                    mb.quad(F.at(0, y, -hw2), F.at(o, y1, -hw2), F.at(o, y1, hw2), F.at(0, y, hw2), z0, z0, z0, z0, F.dir(0.3f, 0.95f, 0));
                                    mb.quad(F.at(o, y1, -hw2), F.at(o, y2, -hw2), F.at(o, y2, hw2), F.at(o, y1, hw2), z0, z0, z0, z0, F.dir(1, 0, 0));
                                    mb.set(L_3D, M_WHITE, rgb(150, 152, 156));
                                    mb.quad(F.at(0, y2, -hw2), F.at(o, y2, -hw2), F.at(o, y2, hw2), F.at(0, y2, hw2), z0, z0, z0, z0, {0, -1, 0});
                                    for (int sg = -1; sg <= 1; sg += 2)
                                        mb.quad(F.at(0, y, sg * hw2), F.at(o, y1, sg * hw2), F.at(o, y2, sg * hw2), F.at(0, y2, sg * hw2), z0, z0, z0, z0, F.dir(0, 0, (float)sg));
                                }
                            }
                        }
                    }
                    if (b.kind <= 2) facadeDetails(mb, b, a, c, nrm, len, nb, plinth, FLOOR, (int)i + spanNo * 17, fcol, cuts.empty() ? logCol : 99, top);
                    }   // участки стены
                    if (b.kind <= 2 && b.levels >= 5 && b.levels <= 9 && ri == 0) {       // ограждение кровли
                        mb.set(L_3D, M_FENCE_BARS, rgb(150, 150, 150));
                        int secs = std::max(1, (int)std::lround(len / 3.0f));
                        for (int q = 0; q < secs; q++) {
                            float t0 = (float)q / secs, t1 = (float)(q + 1) / secs;
                            Vector3 p0 = {a.x + (c.x - a.x) * t0 - nrm.x * 0.12f, top, a.z + (c.z - a.z) * t0 - nrm.z * 0.12f};
                            Vector3 p1 = {a.x + (c.x - a.x) * t1 - nrm.x * 0.12f, top, a.z + (c.z - a.z) * t1 - nrm.z * 0.12f};
                            mb.quad(p0, p1, {p1.x, top + 0.62f, p1.z}, {p0.x, top + 0.62f, p0.z}, {0, 1}, {1, 1}, {1, 0.35f}, {0, 0.35f}, nrm);
                        }
                    }
                } else {
                    mb.set(L_3D, plainMat, tint);
                    wall(plinth, plinth + wallH, {u0, -plinth / plainS}, {u1, -(plinth + wallH) / plainS});
                    if (!K.windows && len >= 2.6f && wallH >= 1.9f) {       // шаг 5.64: гаражи и глухие стены - любимое место для надписей
                        unsigned gh = (unsigned)(b.seed * 97 + (int)i * 131 + 11); gh ^= gh >> 13; gh *= 0x5bd1e995u; gh ^= gh >> 15;
                        if (gh % 4 == 0) {
                            const float gw = std::min(len - 0.6f, 1.5f + 0.7f * ((gh >> 8) & 255) / 255.0f), gs = 0.3f + gw * 0.5f + (len - 0.6f - gw) * (((gh >> 16) & 255) / 255.0f);
                            const float gy = plinth + 0.85f + 0.5f * ((gh >> 20) & 15) / 15.0f;
                            graffitiQuad(mb, {a.x + (c.x - a.x) * gs / len + nrm.x * 0.02f, gy, a.z + (c.z - a.z) * gs / len + nrm.z * 0.02f}, nrm, gw, gw * 0.25f, (int)((gh >> 24) % 8), (int)(gh >> 4));
                            gGraffitiN++;
                        }
                    }
                }
                // парапет
                mb.set(L_3D, K.windows ? M_CONCRETE : plainMat, K.windows ? mul(tint, 0.82f) : mul(tint, 0.8f));
                wall(plinth + wallH, top, {perim / 3.0f, 0}, {(perim + len) / 3.0f, -parapet / 3.0f});
                // шаг 5.21: карниз. У пятиэтажек (серии 1-464, 1-447) плита кровли выступает за стену почти на полметра,
                // у высоких домов - узкий отлив по верху парапета. Три грани на стену: низ, торец, верх.
                if (b.kind <= 2 && b.levels >= 3 && ri == 0) {
                    const bool low = b.levels <= 5;
                    const float ov = low ? 0.46f : 0.13f, cy0 = low ? plinth + wallH + 0.10f : top - 0.10f, cy1 = cy0 + (low ? 0.20f : 0.13f);
                    const float dx = (c.x - a.x) / len, dz = (c.z - a.z) / len;
                    Vector3 w0 = {a.x - dx * ov, cy0, a.z - dz * ov}, w1 = {c.x + dx * ov, cy0, c.z + dz * ov};
                    Vector3 o0 = {w0.x + nrm.x * ov, cy0, w0.z + nrm.z * ov}, o1 = {w1.x + nrm.x * ov, cy0, w1.z + nrm.z * ov};
                    float ul = (len + 2 * ov) / 2.5f;
                    mb.set(L_3D, M_CONCRETE, low ? rgb(196, 193, 186) : rgb(150, 150, 150));
                    mb.quad(w0, w1, o1, o0, {0, 0}, {ul, 0}, {ul, 0.2f}, {0, 0.2f}, {0, -1, 0});
                    mb.quad(o0, o1, {o1.x, cy1, o1.z}, {o0.x, cy1, o0.z}, {0, 0}, {ul, 0}, {ul, 0.1f}, {0, 0.1f}, nrm);
                    mb.set(L_3D, low ? M_ROOF : M_CONCRETE, low ? rgb(120, 120, 122) : rgb(150, 150, 150));
                    mb.quad({o0.x, cy1, o0.z}, {o1.x, cy1, o1.z}, {w1.x, cy1 + (low ? 0.06f : 0.0f), w1.z}, {w0.x, cy1 + (low ? 0.06f : 0.0f), w0.z}, {0, 0}, {ul, 0}, {ul, 0.2f}, {0, 0.2f}, UP);
                }
                perim += len;
            }
        }
        // крыша
        Tris t = triangulate(b.poly);
        bool metalRoof = (b.kind == 5);
        mb.set(L_3D, metalRoof ? M_METAL_GRAY : M_ROOF, metalRoof ? mul(rgb(200, 205, 210), rng.range(0.75f, 1.0f)) : mul(WHITE, rng.range(0.8f, 1.0f)));
        float rs = metalRoof ? 3.0f : 6.0f;
        std::vector<std::pair<float, V2>> big;
        for (size_t i = 0; i + 2 < t.idx.size(); i += 3) {
            V2 a = t.v[t.idx[i]], c = t.v[t.idx[i + 1]], d = t.v[t.idx[i + 2]];
            mb.tri({a.x, top, a.z}, {c.x, top, c.z}, {d.x, top, d.z}, {a.x / rs, a.z / rs}, {c.x / rs, c.z / rs}, {d.x / rs, d.z / rs}, UP);
            float area = std::fabs((c.x - a.x) * (d.z - a.z) - (d.x - a.x) * (c.z - a.z)) * 0.5f;
            if (area > 30) big.push_back({area, V2{(a.x + c.x + d.x) / 3, (a.z + c.z + d.z) / 3}});
        }
        // шаг 5.14: телеантенны на крышах пятиэтажек - мачта с растяжкой и «гребёнкой»
        if (b.kind <= 2 && b.levels >= 3 && b.levels <= 5 && !big.empty()) {
            int placed = 0;
            for (size_t k = 0; k < big.size() && placed < 3; k += 2) {
                unsigned h = (unsigned)(b.seed * 131 + (int)k * 977); h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
                if (h % 3 == 0) continue;
                V2 q = big[k].second;
                float H = 2.2f + (h >> 4) % 10 * 0.12f, ang = (h >> 9) % 628 * 0.01f;
                Frame F(q.x, q.z, ang, 1.0f, top);
                mb.set(L_3D, M_METAL_GRAY, rgb(150, 152, 156));
                mb.beam(F.at(0, 0, 0), F.at(0, H, 0), 0.04f, 0.04f);
                mb.beam(F.at(-0.7f, H - 0.15f, 0), F.at(0.7f, H - 0.15f, 0), 0.025f, 0.025f);
                for (int j = -2; j <= 2; j++)
                    mb.quad(F.at(j * 0.3f, H - 0.16f, -0.4f + std::fabs(j) * 0.06f), F.at(j * 0.3f + 0.02f, H - 0.16f, -0.4f + std::fabs(j) * 0.06f),
                            F.at(j * 0.3f + 0.02f, H - 0.16f, 0.4f - std::fabs(j) * 0.06f), F.at(j * 0.3f, H - 0.16f, 0.4f - std::fabs(j) * 0.06f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 1, 0});
                placed++;
            }
        }
        // надстройки на крыше (машинные отделения лифтов, вентшахты)
        if (K.windows && b.levels >= 5 && !big.empty()) {
            std::sort(big.begin(), big.end(), [](auto& x, auto& y) { return x.first > y.first; });
            int want = std::min((int)big.size(), b.levels >= 9 ? 4 : 2);
            int placed = 0;
            for (size_t k = 0; k < big.size() && placed < want; k++) {
                V2 c = big[k].second;
                float dmin = 1e9f;
                for (auto& ring : b.poly.rings)
                    for (size_t i = 0; i < ring.size(); i++)
                        dmin = std::min(dmin, distPointSeg(c.x, c.z, ring[i], ring[(i + 1) % ring.size()]));
                if (dmin < 3.2f) continue;
                // ориентируем вдоль самой длинной стены
                const auto& ring = b.poly.rings[0];
                float bl = 0, ang = 0;
                for (size_t i = 0; i < ring.size(); i++) {
                    V2 p = ring[i], q = ring[(i + 1) % ring.size()];
                    float l = std::hypot(q.x - p.x, q.z - p.z);
                    if (l > bl) { bl = l; ang = std::atan2(q.z - p.z, q.x - p.x); }
                }
                Frame F(c.x, c.z, ang, 1.0f, top);
                bool lift = (b.levels >= 9 && placed % 2 == 0);
                if (lift) {
                    mb.set(L_3D, b.kind == 1 ? M_BRICK_RED : M_CONCRETE, mul(tint, 0.9f));
                    mb.box(F, -2.2f, 0, -1.6f, 2.2f, 2.6f, 1.6f, 3.0f);
                } else {
                    mb.set(L_3D, M_CONCRETE_DIRTY, rgb(200, 200, 200));
                    mb.box(F, -0.7f, 0, -0.7f, 0.7f, 1.3f, 0.7f, 2.0f);
                    mb.set(L_3D, M_METAL_GRAY, rgb(170, 170, 170));
                    mb.box(F, -0.9f, 1.3f, -0.9f, 0.9f, 1.4f, 0.9f, 2.0f, true);
                }
                placed++;
            }
        }
    }
}

#include "bank.inc"
#include "airport.h"
#include "airport_atlas.h"
#include "airport.inc"

// =============================================================================== заборы
static void buildFences(const City& city, MeshBuilder& mb) {
    for (const Fence& f : city.fences) {
        float dist = 0, nextPost = 0;
        for (size_t i = 0; i + 1 < f.pts.size(); i++) {
            V2 a = f.pts[i], b = f.pts[i + 1];
            float len = std::hypot(b.x - a.x, b.z - a.z);
            if (len < 0.05f) continue;
            // шаг 5.64: забор стоит не по линейке - каждый столб чуть наклонён и просел по-своему (по месту столба, поэтому
            // соседние секции сходятся); бетонные плиты ПО-2 жёсткие - каждая наклонена целиком, верхние кромки соседних не совпадают
            const Vector3 fnr = {(b.z - a.z) / len, 0, -(b.x - a.x) / len};
            const float famt = f.kind == 5 ? 0.045f : f.kind == 3 ? 0.060f : f.kind == 6 ? 0.030f : (f.kind == 1 || f.kind == 4) ? 0.025f : 0.020f;
            auto ft = [&](Vector3 p, float up = 0.0f, const Vector3* key = nullptr) {
                const Vector3 kp = key ? *key : p;
                unsigned k = (unsigned)(int)std::lround(kp.x * 10.0f) * 73856093u ^ (unsigned)(int)std::lround(kp.z * 10.0f) * 19349663u;
                k ^= k >> 13; k *= 0x5bd1e995u; k ^= k >> 15;
                const float lean = (((k & 1023) / 1023.0f) - 0.5f) * 2.0f * famt, dh = ((((k >> 10) & 1023) / 1023.0f) - 0.5f) * famt * 1.2f;
                const float h = f.h + up;
                return Vector3{p.x + fnr.x * lean * h, h + dh, p.z + fnr.z * lean * h};
            };
            if (f.kind == 5 || f.kind == 6) {
                // шаг 5.23: заборы частного сектора - дощатый (5) и крашеный профлист (6) на столбах
                static const Color WOODC[6] = {{168, 140, 108, 255}, {120, 96, 72, 255}, {96, 120, 92, 255}, {150, 150, 146, 255}, {134, 88, 66, 255}, {92, 108, 132, 255}};
                static const Color PROFC[6] = {{150, 88, 68, 255}, {84, 132, 98, 255}, {120, 130, 144, 255}, {176, 70, 62, 255}, {92, 114, 160, 255}, {146, 118, 84, 255}};
                Vector3 nrm = {(b.z - a.z) / len, 0, -(b.x - a.x) / len};
                int secs = std::max(1, (int)std::lround(len / 2.5f));
                const Color col = f.kind == 5 ? WOODC[f.tint % 6] : PROFC[f.tint % 6];
                for (int s = 0; s < secs; s++) {
                    float t0 = (float)s / secs, t1 = (float)(s + 1) / secs;
                    Vector3 p0 = {a.x + (b.x - a.x) * t0, 0, a.z + (b.z - a.z) * t0}, p1 = {a.x + (b.x - a.x) * t1, 0, a.z + (b.z - a.z) * t1};
                    float sl = std::hypot(p1.x - p0.x, p1.z - p0.z);
                    Vector3 q0 = {p0.x, 0.06f, p0.z}, q1 = {p1.x, 0.06f, p1.z};
                    if (f.kind == 5) {
                        mb.set(L_3D, M_WOOD, col);
                        float v = sl / 1.2f, u = f.h / 1.2f;
                        mb.quad(q0, q1, ft(p1), ft(p0), {0, 0}, {0, v}, {u, v}, {u, 0}, nrm);
                        mb.quad(q0, q1, ft(p1), ft(p0), {0, 0}, {0, v}, {u, v}, {u, 0}, Vector3Negate(nrm));
                        mb.set(L_3D, M_WOOD, mul(col, 0.8f));
                    } else {
                        mb.set(L_3D, M_SHUTTER, col);
                        float u = f.h / 1.6f, v = sl / 1.6f;
                        mb.quad(q0, q1, ft(p1), ft(p0), {0, 0}, {0, v}, {u, v}, {u, 0}, nrm);
                        mb.quad(q0, q1, ft(p1), ft(p0), {0, 0}, {0, v}, {u, v}, {u, 0}, Vector3Negate(nrm));
                        mb.set(L_3D, M_METAL_GRAY, rgb(88, 90, 96));
                    }
                    mb.beam({p0.x, 0, p0.z}, ft(p0, 0.08f), 0.09f, 0.09f);
                    if (s == secs - 1) mb.beam({p1.x, 0, p1.z}, ft(p1, 0.08f), 0.09f, 0.09f);
                }
            } else if (f.kind == 1 || f.kind == 3 || f.kind == 4) {
                // шаг 5.14: бетонные плиты ПО-2 с «ромбиками» на стаканах, низкий дворовый заборчик, профлист на столбах
                Vector3 nrm = {(b.z - a.z) / len, 0, -(b.x - a.x) / len};
                const float tile = f.kind == 1 ? 2.5f : f.kind == 3 ? 2.0f : 2.5f;
                int secs = std::max(1, (int)std::lround(len / tile));
                for (int s = 0; s < secs; s++) {
                    float t0 = (float)s / secs, t1 = (float)(s + 1) / secs;
                    Vector3 p0 = {a.x + (b.x - a.x) * t0, 0, a.z + (b.z - a.z) * t0}, p1 = {a.x + (b.x - a.x) * t1, 0, a.z + (b.z - a.z) * t1};
                    if (f.kind == 1) {
                        const Vector3 mid = {(p0.x + p1.x) * 0.5f, 0, (p0.z + p1.z) * 0.5f};
                        float tone = 0.9f + 0.1f * (float)((s * 37 + (int)i * 11 + (int)(a.x * 3)) % 7) / 6.0f;
                        mb.set(L_3D, M_FENCE_PO2, rgb((int)(255 * tone), (int)(255 * tone), (int)(252 * tone)));
                        for (int sd = -1; sd <= 1; sd += 2) {
                            Vector3 o = Vector3Scale(nrm, 0.07f * sd);
                            mb.quad(Vector3Add(p0, o), Vector3Add(p1, o), Vector3Add(ft(p1, 0.0f, &mid), o), Vector3Add(ft(p0, 0.0f, &mid), o),
                                    {0, 1}, {1, 1}, {1, 0}, {0, 0}, Vector3Scale(nrm, (float)sd));
                        }
                        mb.set(L_3D, M_CONCRETE, rgb(200, 198, 192));
                        Vector3 o = Vector3Scale(nrm, 0.07f);
                        mb.quad(Vector3Subtract(ft(p0, 0.0f, &mid), o), Vector3Subtract(ft(p1, 0.0f, &mid), o), Vector3Add(ft(p1, 0.0f, &mid), o), Vector3Add(ft(p0, 0.0f, &mid), o),
                                {0, 0}, {1, 0}, {1, 0.06f}, {0, 0.06f}, {0, 1, 0});
                        mb.beam({p0.x, 0.16f, p0.z}, {p0.x + (p1.x - p0.x) * 0.12f, 0.16f, p0.z + (p1.z - p0.z) * 0.12f}, 0.34f, 0.32f, 2.0f);   // стакан
                        {   // шаг 5.64: на каждой седьмой-восьмой плите - надпись из баллончика
                            unsigned gh = (unsigned)(int)std::lround(mid.x * 7.0f) * 73856093u ^ (unsigned)(int)std::lround(mid.z * 7.0f) * 19349663u; gh ^= gh >> 13; gh *= 0x5bd1e995u; gh ^= gh >> 15;
                            const float sl = std::hypot(p1.x - p0.x, p1.z - p0.z);
                            if (gh % 7 == 0 && sl > 1.9f && f.h > 1.5f) {
                                const float sd = (gh >> 8) & 1 ? 1.0f : -1.0f, gw = std::min(sl - 0.3f, 1.7f);
                                graffitiQuad(mb, {mid.x + nrm.x * 0.095f * sd, f.h * 0.52f, mid.z + nrm.z * 0.095f * sd}, Vector3Scale(nrm, sd), gw, gw * 0.25f, (int)((gh >> 24) % 8), (int)(gh >> 4));
                                gGraffitiN++;
                            }
                        }
                    } else if (f.kind == 3) {
                        mb.set(L_3D, M_FENCE_YARD);
                        mb.quad(p0, p1, ft(p1), ft(p0), {0, 1}, {1, 1}, {1, 0.297f}, {0, 0.297f}, nrm);
                    } else {
                        mb.set(L_3D, M_SHUTTER, rgb(176, 184, 196));
                        float u = f.h / 1.6f, v = std::hypot(p1.x - p0.x, p1.z - p0.z) / 1.6f;
                        Vector3 q0 = {p0.x, 0.08f, p0.z}, q1 = {p1.x, 0.08f, p1.z};
                        mb.quad(q0, q1, ft(p1), ft(p0), {0, 0}, {0, v}, {u, v}, {u, 0}, nrm);
                        mb.quad(q0, q1, ft(p1), ft(p0), {0, 0}, {0, v}, {u, v}, {u, 0}, Vector3Negate(nrm));
                        mb.set(L_3D, M_METAL_GRAY, rgb(96, 100, 108));
                        mb.beam({p0.x, 0, p0.z}, ft(p0, 0.06f), 0.08f, 0.08f);
                        if (s == secs - 1) mb.beam({p1.x, 0, p1.z}, ft(p1, 0.06f), 0.08f, 0.08f);
                        mb.beam(ft(p0), ft(p1), 0.05f, 0.04f);
                    }
                }
            } else {
                float tile = f.kind == 2 ? 3.0f : 2.5f;
                mb.set(L_3D, f.kind == 2 ? M_FENCE_MESH : M_FENCE_BARS);
                Vector3 nrm = {(b.z - a.z) / len, 0, -(b.x - a.x) / len};
                // делим на секции, чтобы рамка текстуры не растягивалась
                int secs = std::max(1, (int)std::lround(len / tile));
                for (int s = 0; s < secs; s++) {
                    float t0 = (float)s / secs, t1 = (float)(s + 1) / secs;
                    Vector3 p0 = {a.x + (b.x - a.x) * t0, 0, a.z + (b.z - a.z) * t0}, p1 = {a.x + (b.x - a.x) * t1, 0, a.z + (b.z - a.z) * t1};
                    mb.quad(p0, p1, ft(p1), ft(p0), {0, 1}, {1, 1}, {1, 0}, {0, 0}, nrm);
                }
                if (f.kind == 2) {      // стойки "коробки"
                    mb.set(L_3D, M_WHITE, rgb(70, 96, 120));
                    while (nextPost <= dist + len) {
                        float t = (nextPost - dist) / len;
                        float x = a.x + (b.x - a.x) * t, z = a.z + (b.z - a.z) * t;
                        mb.beam({x, 0, z}, ft({x, 0, z}), 0.07f, 0.07f);
                        nextPost += 3.0f;
                    }
                    // деревянный борт внизу
                    mb.set(L_3D, M_WOOD, rgb(215, 220, 230));
                    mb.beam({a.x, 0.45f, a.z}, {b.x, 0.45f, b.z}, 0.05f, 0.9f, 1.5f);
                }
            }
            dist += len;
        }
    }
}

// =============================================================================== декор
// шар листвы из "карточек" с фото-текстурой листьев
static void leafBall(MeshBuilder& mb, Vector3 C, float R, float ry, int N, RNG& rng, Color tint, float cardK = 0.55f) {
    for (int i = 0; i < N; i++) {
        // случайное направление
        float z = rng.range(-0.55f, 1.0f), a = rng.range(0, 2 * PI);
        float rr = std::sqrt(std::max(0.0f, 1 - z * z));
        Vector3 d = {rr * std::cos(a), z, rr * std::sin(a)};
        float k = rng.range(0.30f, 0.82f);
        Vector3 pc = {C.x + d.x * R * k, C.y + d.y * ry * k, C.z + d.z * R * k};
        Vector3 nd = Vector3Normalize(Vector3{d.x + rng.range(-0.7f, 0.7f), d.y + rng.range(-0.5f, 0.7f), d.z + rng.range(-0.7f, 0.7f)});
        Vector3 ref = std::fabs(nd.y) > 0.9f ? Vector3{1, 0, 0} : UP;
        Vector3 u = Vector3Normalize(Vector3CrossProduct(nd, ref));
        Vector3 v = Vector3CrossProduct(nd, u);
        float hs = R * rng.range(cardK * 0.8f, cardK * 1.15f);
        float rot = rng.range(0, 2 * PI);
        Vector3 u2 = Vector3Add(Vector3Scale(u, std::cos(rot) * hs), Vector3Scale(v, std::sin(rot) * hs));
        Vector3 v2 = Vector3Add(Vector3Scale(u, -std::sin(rot) * hs), Vector3Scale(v, std::cos(rot) * hs));
        Vector3 p[4] = {Vector3Subtract(Vector3Subtract(pc, u2), v2), Vector3Subtract(Vector3Add(pc, u2), v2),
                        Vector3Add(Vector3Add(pc, u2), v2), Vector3Add(Vector3Subtract(pc, u2), v2)};
        Vector3 nn[4];
        Color cc[4];
        float cardB = rng.range(0.82f, 1.08f);
        for (int j = 0; j < 4; j++) {
            Vector3 o = {(p[j].x - C.x) / R, (p[j].y - C.y) / ry, (p[j].z - C.z) / R};
            nn[j] = Vector3Normalize(Vector3{o.x, o.y + 0.35f, o.z});
            float hrel = std::clamp((p[j].y - (C.y - ry)) / (2 * ry), 0.0f, 1.0f);
            float depth = std::clamp(Vector3Length(o), 0.0f, 1.0f);
            float ao = (0.50f + 0.50f * hrel) * (0.62f + 0.38f * depth);
            cc[j] = mul(tint, cardB * ao);
        }
        mb.quadN(p[0], p[1], p[2], p[3], {0, 1}, {1, 1}, {1, 0}, {0, 0}, nn[0], nn[1], nn[2], nn[3], cc[0], cc[1], cc[2], cc[3]);
    }
}

static void propTree(MeshBuilder& mb, const Obj& o, RNG& rng) {
    float size = o.param > 0.1f ? o.param : 1.0f;
    Frame F(o.x, o.z, o.ang);
    float hT = size * rng.range(3.0f, 4.6f);
    float r0 = 0.14f + 0.10f * size;
    float R = size * rng.range(2.8f, 3.7f);
    float ry = R * rng.range(0.85f, 1.2f);
    Vector3 C = {o.x + rng.range(-0.3f, 0.3f), hT + ry * 0.72f, o.z + rng.range(-0.3f, 0.3f)};
    mb.set(L_3D, M_BARK, mul(rgb(225, 215, 205), rng.range(0.75f, 1.0f)));
    mb.cyl(F, 0, 0, 0, hT, r0, r0 * 0.62f, 6, 1.2f, false);
    mb.beam({o.x, hT, o.z}, {C.x, C.y + ry * 0.2f, C.z}, r0 * 0.9f, r0 * 0.9f, 1.2f);
    int nb = rng.irange(2, 3);
    for (int i = 0; i < nb; i++) {
        float a = rng.range(0, 2 * PI), y0 = hT * rng.range(0.75f, 1.0f);
        Vector3 e = {C.x + std::cos(a) * R * 0.55f, C.y + rng.range(-0.2f, 0.3f) * ry, C.z + std::sin(a) * R * 0.55f};
        mb.beam({o.x, y0, o.z}, e, r0 * 0.5f, r0 * 0.5f, 1.2f);
    }
    static const Color greens[] = {{215, 255, 200, 255}, {255, 255, 205, 255}, {225, 240, 185, 255}, {200, 235, 200, 255}, {245, 250, 190, 255}};
    Color tint = mul(greens[rng.irange(0, 4)], rng.range(0.82f, 1.0f));
    mb.set(L_3D, M_LEAVES);
    leafBall(mb, C, R, ry, 30, rng, tint);
}

// шаг 5.57: в городе камни мелкие - у каждого четвёртого куста лежит один-три булыжника (куст может быть и моделью)
static void propPebbles(MeshBuilder& mb, const Obj& o) {
    const float size = o.param > 0.1f ? o.param : 1.0f, R = 0.85f * size;
    const unsigned hs = (unsigned)(std::fabs(o.x) * 131.0f) * 2654435761u ^ (unsigned)(std::fabs(o.z) * 97.0f) * 40503u;
    static const bool allBushes = getenv("SS_ROCKS_ALL") != nullptr;       // проверка: камни у каждого куста
    if (!(hs % 4 == 0 || allBushes)) return;
    const int n = 1 + (int)((hs >> 5) % 3);
    for (int i = 0; i < n; i++) {
        const float a = ((hs >> (7 + i * 4)) % 64) * 0.0982f, rr = 0.14f + ((hs >> (9 + i * 3)) % 8) * 0.026f, d = R * 1.05f + rr + i * 0.14f;
        const int sh = (int)((hs >> (3 + i)) % 24);
        rock::boulder(mb, o.x + std::cos(a) * d, 0.0f, o.z + std::sin(a) * d, rr, hs + i * 17u, Color{(unsigned char)(232 - sh), (unsigned char)(230 - sh), (unsigned char)(226 - sh), 255}, 0.62f, 1);
    }
}

static void propBush(MeshBuilder& mb, const Obj& o, RNG& rng) {
    float size = o.param > 0.1f ? o.param : 1.0f;
    float R = 0.85f * size;
    static const Color greens[] = {{205, 245, 190, 255}, {235, 250, 195, 255}, {190, 225, 185, 255}};
    mb.set(L_3D, M_LEAVES);
    leafBall(mb, {o.x, R * 0.7f, o.z}, R, R * 0.8f, 8, rng, mul(greens[rng.irange(0, 2)], rng.range(0.8f, 1.0f)), 0.8f);
}

static void propSpruce(MeshBuilder& mb, const Obj& o, RNG& rng) {
    float size = o.param > 0.1f ? o.param : 1.0f;
    float h = size * rng.range(6.5f, 9.5f);
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_BARK, rgb(170, 150, 135));
    mb.cyl(F, 0, 0, 0, h * 0.92f, 0.10f + 0.05f * size, 0.02f, 5, 1.2f, false);
    mb.set(L_3D, M_SPRUCE);
    Color tint = mul(rgb(225, 245, 225), rng.range(0.8f, 1.0f));
    const int tiers = 8;
    for (int i = 0; i < tiers; i++) {
        float t = (float)i / (tiers - 1);
        float y = h * (0.10f + 0.78f * t);
        float rad = (1.0f - t * 0.86f) * h * 0.27f;
        int nb = i < 5 ? 6 : 5;
        float a0 = rng.range(0, 2 * PI);
        for (int k = 0; k < nb; k++) {
            float a = a0 + 2 * PI * k / nb + rng.range(-0.15f, 0.15f);
            Vector3 d = {std::cos(a), 0, std::sin(a)}, s = {-std::sin(a), 0, std::cos(a)};
            float hw = rad * 0.52f, droop = rad * rng.range(0.22f, 0.40f);
            Vector3 base = {o.x, y + rad * 0.12f, o.z};
            Vector3 tip = {o.x + d.x * rad, y - droop, o.z + d.z * rad};
            Vector3 p0 = Vector3Subtract(base, Vector3Scale(s, hw)), p1 = Vector3Add(base, Vector3Scale(s, hw));
            Vector3 p2 = Vector3Add(tip, Vector3Scale(s, hw)), p3 = Vector3Subtract(tip, Vector3Scale(s, hw));
            Vector3 nIn = Vector3Normalize(Vector3{d.x * 0.2f, 1, d.z * 0.2f}), nOut = Vector3Normalize(Vector3{d.x, 0.55f, d.z});
            Color cIn = mul(tint, 0.55f), cOut = mul(tint, 0.85f + 0.15f * t);
            mb.quadN(p0, p1, p2, p3, {0, 1}, {0, 0}, {1, 0}, {1, 1}, nIn, nIn, nOut, nOut, cIn, cIn, cOut, cOut);
        }
    }
    // верхушка: две скрещённые карточки
    for (int k = 0; k < 2; k++) {
        float a = k * PI / 2 + 0.4f;
        Vector3 s = {std::cos(a), 0, std::sin(a)};
        float hw = h * 0.07f, y0 = h * 0.80f, y1 = h * 1.0f;
        Vector3 p0 = {o.x - s.x * hw, y0, o.z - s.z * hw}, p1 = {o.x + s.x * hw, y0, o.z + s.z * hw};
        Vector3 p2 = {o.x + s.x * hw, y1, o.z + s.z * hw}, p3 = {o.x - s.x * hw, y1, o.z - s.z * hw};
        Vector3 n = {0, 1, 0};
        mb.quadN(p0, p1, p2, p3, {0, 1}, {0, 0}, {1, 0}, {1, 1}, n, n, n, n, tint, tint, tint, tint);
    }
}

// пятно света на земле + ореол у плафона (видны только ночью)
static void glow(MeshBuilder& mb, Vector3 ground, float radius, Vector3 head, float halo, Color c) {
    mb.set(L_GLOW, M_GLOW, c);
    mb.quad({ground.x - radius, 0, ground.z - radius}, {ground.x + radius, 0, ground.z - radius},
            {ground.x + radius, 0, ground.z + radius}, {ground.x - radius, 0, ground.z + radius},
            {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
    mb.set(L_3D, M_GLOW, c);
    for (int k = 0; k < 2; k++) {
        Vector3 s = k ? Vector3{1, 0, 0} : Vector3{0, 0, 1};
        mb.quad({head.x - s.x * halo, head.y - halo, head.z - s.z * halo}, {head.x + s.x * halo, head.y - halo, head.z + s.z * halo},
                {head.x + s.x * halo, head.y + halo, head.z + s.z * halo}, {head.x - s.x * halo, head.y + halo, head.z - s.z * halo},
                {0, 1}, {1, 1}, {1, 0}, {0, 0}, k ? Vector3{0, 0, 1} : Vector3{1, 0, 0});
    }
    mb.quad({head.x - halo, head.y, head.z - halo}, {head.x + halo, head.y, head.z - halo},
            {head.x + halo, head.y, head.z + halo}, {head.x - halo, head.y, head.z + halo}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
}

static void propLamp(MeshBuilder& mb, const Obj& o, int type, RNG& rng) {
    Frame F(o.x, o.z, o.ang);
    const Color warm = rgb(255, 196, 120), cold = rgb(215, 232, 255);
    if (type == 0) {            // уличный: 8.5 м, консоль в сторону дороги
        mb.set(L_3D, M_METAL_GRAY, rgb(170, 172, 172));
        mb.cyl(F, 0, 0, 0, 8.5f, 0.11f, 0.065f, 6, 1.5f, true);
        mb.cyl(F, 0, 0, 0, 0.5f, 0.16f, 0.14f, 6, 1.5f, true);
        mb.beam(F.at(0, 8.4f, 0), F.at(1.9f, 8.9f, 0), 0.07f, 0.07f);
        mb.set(L_3D, M_METAL_GRAY, rgb(120, 122, 124));
        mb.box(F, 1.7f, 8.84f, -0.14f, 2.5f, 8.97f, 0.14f, 1.0f);
        mb.set(L_3D, M_EMISSIVE, warm);
        mb.quad(F.at(1.8f, 8.83f, -0.11f), F.at(2.45f, 8.83f, -0.11f), F.at(2.45f, 8.83f, 0.11f), F.at(1.8f, 8.83f, 0.11f),
                {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
        glow(mb, F.at(2.6f, 0, 0), 13.0f, F.at(2.1f, 8.8f, 0), 1.3f, warm);
    } else if (type == 1) {     // дворовый: 6 м
        mb.set(L_3D, M_METAL_GRAY, rgb(150, 152, 150));
        mb.cyl(F, 0, 0, 0, 6.0f, 0.085f, 0.05f, 6, 1.5f, true);
        mb.beam(F.at(0, 5.9f, 0), F.at(0.8f, 6.15f, 0), 0.05f, 0.05f);
        mb.set(L_3D, M_METAL_GRAY, rgb(110, 112, 114));
        mb.box(F, 0.65f, 6.10f, -0.11f, 1.25f, 6.2f, 0.11f, 1.0f);
        mb.set(L_3D, M_EMISSIVE, cold);
        mb.quad(F.at(0.72f, 6.09f, -0.08f), F.at(1.2f, 6.09f, -0.08f), F.at(1.2f, 6.09f, 0.08f), F.at(0.72f, 6.09f, 0.08f),
                {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
        glow(mb, F.at(1.2f, 0, 0), 9.5f, F.at(0.95f, 6.05f, 0), 1.0f, cold);
    } else {                    // парковый: 3.5 м с плафоном
        mb.set(L_3D, M_WHITE, rgb(38, 44, 40));
        mb.cyl(F, 0, 0, 0, 3.4f, 0.06f, 0.045f, 6, 1.0f, false);
        mb.cyl(F, 0, 0, 0, 0.35f, 0.10f, 0.08f, 6, 1.0f, true);
        mb.cyl(F, 0, 0, 3.78f, 3.9f, 0.26f, 0.03f, 8, 1.0f, true);
        mb.set(L_3D, M_EMISSIVE, warm);
        mb.cyl(F, 0, 0, 3.4f, 3.78f, 0.14f, 0.2f, 8, 1.0f, false);
        glow(mb, F.at(0, 0, 0), 6.5f, F.at(0, 3.6f, 0), 0.9f, warm);
    }
    (void)rng;
}

static void propBin(MeshBuilder& mb, const Obj& o, RNG& rng) {
    Frame F(o.x, o.z, rng.range(0, 6.28f));
    if (rng.f() < 0.45f) {      // бетонная урна-"вазон"
        mb.set(L_3D, M_CONCRETE, rgb(205, 200, 192));
        mb.cyl(F, 0, 0, 0, 0.62f, 0.17f, 0.27f, 8, 1.0f, false);
    } else {                    // металлическая на стойке
        mb.set(L_3D, M_WHITE, rgb(40, 44, 42));
        mb.cyl(F, 0, 0, 0, 0.14f, 0.05f, 0.05f, 5, 1.0f, false);
        mb.set(L_3D, M_METAL_GREEN, mul(rgb(200, 215, 200), rng.range(0.7f, 1.0f)));
        mb.cyl(F, 0, 0, 0.14f, 0.72f, 0.17f, 0.22f, 8, 0.8f, false);
    }
    mb.set(L_3D, M_WHITE, rgb(22, 22, 22));
    mb.cyl(F, 0, 0, 0.5f, 0.56f, 0.15f, 0.19f, 8, 1.0f, true);
}

static void propBench(MeshBuilder& mb, const Obj& o, RNG& rng) {
    Frame F(o.x, o.z, o.ang);
    bool green = rng.f() < 0.5f;
    mb.set(L_3D, M_CONCRETE, rgb(200, 198, 192));
    for (int s = -1; s <= 1; s += 2) {
        float r0 = s * 0.78f - 0.04f, r1 = s * 0.78f + 0.04f;
        mb.box(F, -0.10f, 0, r0, 0.36f, 0.42f, r1, 1.0f);
        mb.box(F, -0.16f, 0.42f, r0, -0.08f, 0.88f, r1, 1.0f);
    }
    mb.set(L_3D, green ? M_WOOD_GREEN : M_WOOD, green ? WHITE : rgb(215, 190, 160));
    for (int k = 0; k < 3; k++) mb.box(F, -0.06f + k * 0.145f, 0.42f, -0.95f, 0.065f + k * 0.145f, 0.465f, 0.95f, 0.8f, true);
    mb.box(F, -0.115f, 0.56f, -0.95f, -0.075f, 0.69f, 0.95f, 0.8f);
    mb.box(F, -0.135f, 0.73f, -0.95f, -0.095f, 0.86f, 0.95f, 0.8f);
}

static void propContainers(MeshBuilder& mb, const Obj& o, RNG& rng) {
    Frame F(o.x, o.z, o.ang);
    int n = std::clamp((int)o.param, 2, 5);
    float W = n * 1.45f + 0.9f;
    mb.set(L_3D, M_CONCRETE_DIRTY, rgb(190, 188, 184));
    mb.box(F, -1.5f, 0, -W / 2, 1.6f, 0.07f, W / 2, 2.5f);
    Color fc = rng.f() < 0.5f ? rgb(255, 255, 255) : rgb(150, 190, 160);
    mb.set(L_3D, M_PROFNASTIL, fc);
    mb.box(F, -1.5f, 0.07f, -W / 2, -1.44f, 1.95f, W / 2, 1.2f);
    mb.box(F, -1.5f, 0.07f, -W / 2, 1.1f, 1.95f, -W / 2 + 0.06f, 1.2f);
    mb.box(F, -1.5f, 0.07f, W / 2 - 0.06f, 1.1f, 1.95f, W / 2, 1.2f);
    mb.set(L_3D, M_WHITE, rgb(60, 62, 64));
    for (int s = -1; s <= 1; s += 2) {
        mb.box(F, 1.04f, 0.07f, s * (W / 2 - 0.03f) - 0.04f, 1.12f, 2.0f, s * (W / 2 - 0.03f) + 0.04f, 1.0f);
        mb.box(F, -1.5f, 0.07f, s * (W / 2 - 0.03f) - 0.04f, -1.42f, 2.0f, s * (W / 2 - 0.03f) + 0.04f, 1.0f);
    }
    for (int i = 0; i < n; i++) {
        float c = -W / 2 + 0.45f + 0.725f + i * 1.45f + rng.range(-0.06f, 0.06f);
        float fo = rng.range(-0.15f, 0.2f);
        bool blue = rng.f() < 0.25f;
        mb.set(L_3D, blue ? M_METAL_BLUE : M_METAL_GREEN, mul(WHITE, rng.range(0.8f, 1.0f)));
        mb.box(F, -1.05f + fo, 0.16f, c - 0.6f, 0.0f + fo, 1.18f, c + 0.6f, 1.2f, true);
        mb.set(L_3D, blue ? M_METAL_BLUE : M_METAL_GREEN, rgb(150, 150, 150));
        mb.box(F, -1.09f + fo, 1.18f, c - 0.64f, 0.05f + fo, 1.25f, c + 0.64f, 1.2f, true);
        mb.set(L_3D, M_WHITE, rgb(25, 25, 25));
        for (int a = -1; a <= 1; a += 2)
            for (int b = -1; b <= 1; b += 2)
                mb.box(F, -0.52f + fo + a * 0.42f - 0.05f, 0.07f, c + b * 0.48f - 0.04f, -0.52f + fo + a * 0.42f + 0.05f, 0.16f, c + b * 0.48f + 0.04f, 1.0f);
    }
}

static void propBusStop(MeshBuilder& mb, const Obj& o, RNG& rng) {
    // шаг 5.7: павильон остановки - рама, стеклянные стенки, скамья, рекламный щит, табличка "А" с маршрутами, площадка из плитки
    Frame F(o.x, o.z, o.ang);
    mb.set(L_FOOT, M_PAVERS, rgb(225, 222, 216));
    mb.quad(F.at(-1.5f, 0, -3.4f), F.at(1.3f, 0, -3.4f), F.at(1.3f, 0, 3.8f), F.at(-1.5f, 0, 3.8f), {0, 0}, {1.4f, 0}, {1.4f, 3.6f}, {0, 3.6f}, UP);
    const Color frame = rgb(52, 58, 66);
    mb.set(L_3D, M_WHITE, frame);
    for (int a2 = 0; a2 < 2; a2++)
        for (int b2 = -1; b2 <= 1; b2 += 2) {
            float lf = a2 ? 0.45f : -0.95f;
            mb.box(F, lf - 0.04f, 0, b2 * 2.0f - 0.04f, lf + 0.04f, 2.42f, b2 * 2.0f + 0.04f, 1.0f);
        }
    mb.box(F, -0.99f, 0, -0.04f, -0.91f, 2.42f, 0.04f, 1.0f);                                  // средняя стойка задней стенки
    mb.box(F, -0.97f, 0.22f, -2.0f, -0.93f, 0.30f, 2.0f, 1.0f, true);                          // нижний и верхний пояс
    mb.box(F, -0.97f, 2.22f, -2.0f, -0.93f, 2.30f, 2.0f, 1.0f, true);
    // стекло: задняя стенка (половина) и боковые
    mb.set(L_3D, M_GLASS, {150, 190, 205, 70});
    mb.quad(F.at(-0.95f, 0.30f, -1.96f), F.at(-0.95f, 0.30f, -0.04f), F.at(-0.95f, 2.22f, -0.04f), F.at(-0.95f, 2.22f, -1.96f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0));
    mb.quad(F.at(-0.95f, 0.30f, -0.04f), F.at(-0.95f, 0.30f, -1.96f), F.at(-0.95f, 2.22f, -1.96f), F.at(-0.95f, 2.22f, -0.04f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-1, 0, 0));
    for (int b2 = -1; b2 <= 1; b2 += 2) {
        mb.quad(F.at(-0.91f, 0.30f, b2 * 2.0f), F.at(0.41f, 0.30f, b2 * 2.0f), F.at(0.41f, 2.22f, b2 * 2.0f), F.at(-0.91f, 2.22f, b2 * 2.0f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, 1));
        mb.quad(F.at(0.41f, 0.30f, b2 * 2.0f), F.at(-0.91f, 0.30f, b2 * 2.0f), F.at(-0.91f, 2.22f, b2 * 2.0f), F.at(0.41f, 2.22f, b2 * 2.0f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, -1));
    }
    // рекламный щит во второй половине задней стенки: рамка и цветное поле
    static const Color ads[] = {{214, 60, 52, 255}, {40, 120, 200, 255}, {245, 190, 40, 255}, {46, 150, 96, 255}, {150, 70, 170, 255}};
    Color ad = ads[rng.irange(0, 4)];
    mb.set(L_3D, M_WHITE, rgb(236, 236, 232));
    mb.box(F, -0.98f, 0.34f, 0.08f, -0.92f, 2.18f, 1.92f, 1.0f, true);
    mb.set(L_3D, M_WHITE, ad);
    mb.box(F, -0.915f, 1.25f, 0.2f, -0.905f, 2.05f, 1.8f, 1.0f, true);
    mb.set(L_3D, M_WHITE, mul(ad, 0.55f));
    mb.box(F, -0.915f, 0.5f, 0.2f, -0.905f, 1.15f, 1.8f, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(250, 250, 246));
    for (int q = 0; q < 3; q++) mb.box(F, -0.905f, 0.62f + q * 0.16f, 0.35f, -0.9f, 0.70f + q * 0.16f, 1.2f + (q % 2) * 0.4f, 1.0f, true);
    // крыша: тёмная кромка и светлый лист
    mb.set(L_3D, M_WHITE, frame);
    mb.box(F, -1.15f, 2.42f, -2.25f, 0.85f, 2.50f, 2.25f, 2.0f, true);
    mb.set(L_3D, M_METAL_GRAY, rgb(190, 196, 202));
    mb.box(F, -1.1f, 2.50f, -2.2f, 0.8f, 2.53f, 2.2f, 2.0f);
    // скамья: деревянные рейки на металлических ножках
    mb.set(L_3D, M_WOOD, rgb(205, 180, 150));
    for (int q = 0; q < 3; q++) mb.box(F, -0.82f + q * 0.14f, 0.43f, -1.6f, -0.71f + q * 0.14f, 0.47f, 1.6f, 0.8f, true);
    mb.set(L_3D, M_WHITE, frame);
    for (float lr : {-1.35f, 0.0f, 1.35f}) mb.box(F, -0.8f, 0, lr - 0.03f, -0.44f, 0.43f, lr + 0.03f, 1.0f);
    // табличка остановки: жёлтый щит с буквой "А" и белый лист расписания
    mb.set(L_3D, M_METAL_GRAY, rgb(170, 170, 170));
    mb.cyl(F, 0.5f, 2.9f, 0, 2.9f, 0.035f, 0.035f, 5, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(244, 196, 40));
    mb.box(F, 0.47f, 2.25f, 2.62f, 0.53f, 2.85f, 3.18f, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(24, 24, 26));
    for (int sd = -1; sd <= 1; sd += 2) {                       // буква "А" из трёх брусков с обеих сторон
        float lf = 0.5f + sd * 0.034f;
        mb.beam(F.at(lf, 2.36f, 2.74f), F.at(lf, 2.76f, 2.9f), 0.012f, 0.06f);
        mb.beam(F.at(lf, 2.36f, 3.06f), F.at(lf, 2.76f, 2.9f), 0.012f, 0.06f);
        mb.beam(F.at(lf, 2.50f, 2.80f), F.at(lf, 2.50f, 3.00f), 0.012f, 0.05f);
    }
    mb.set(L_3D, M_WHITE, rgb(240, 240, 235));
    mb.box(F, 0.47f, 1.45f, 2.68f, 0.53f, 2.15f, 3.12f, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(40, 82, 160));
    mb.box(F, 0.465f, 1.98f, 2.72f, 0.535f, 2.10f, 3.08f, 1.0f, true);
    // урна у павильона
    mb.set(L_3D, M_METAL_GREEN, rgb(190, 205, 190));
    mb.cyl(F, 0.3f, -2.45f, 0.1f, 0.68f, 0.15f, 0.19f, 8, 0.8f, false);
    mb.set(L_3D, M_WHITE, rgb(30, 30, 32));
    mb.cyl(F, 0.3f, -2.45f, 0, 0.1f, 0.05f, 0.05f, 5, 1.0f, false);
}

static void propTrafficLight(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_METAL_GRAY, rgb(150, 150, 150));
    mb.cyl(F, 0, 0, 0, 3.5f, 0.06f, 0.05f, 6, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(24, 24, 24));
    mb.box(F, -0.14f, 2.5f, -0.17f, 0.14f, 3.45f, 0.17f, 1.0f, true);
    const Color cols[3] = {rgb(120, 22, 22), rgb(120, 100, 20), rgb(60, 255, 110)};
    for (int i = 0; i < 3; i++) {
        float y = 3.2f - i * 0.28f;
        mb.set(L_3D, M_EMISSIVE, cols[i]);
        mb.quad(F.at(-0.145f, y - 0.1f, 0.1f), F.at(-0.145f, y - 0.1f, -0.1f), F.at(-0.145f, y + 0.1f, -0.1f), F.at(-0.145f, y + 0.1f, 0.1f),
                {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-1, 0, 0));
    }
}

static void propSignCross(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_METAL_GRAY, rgb(170, 170, 170));
    mb.cyl(F, 0, 0, 0, 2.95f, 0.03f, 0.03f, 5, 1.0f, true);
    mb.set(L_3D, M_SIGN_CROSS);
    // лицевая сторона смотрит назад (-f), навстречу движению
    mb.quad(F.at(-0.045f, 2.2f, -0.35f), F.at(-0.045f, 2.2f, 0.35f), F.at(-0.045f, 2.9f, 0.35f), F.at(-0.045f, 2.9f, -0.35f),
            {0, 1}, {1, 1}, {1, 0}, {0, 0}, F.dir(-1, 0, 0));
    mb.set(L_3D, M_WHITE, rgb(150, 152, 155));
    mb.quad(F.at(-0.04f, 2.2f, -0.35f), F.at(-0.04f, 2.2f, 0.35f), F.at(-0.04f, 2.9f, 0.35f), F.at(-0.04f, 2.9f, -0.35f),
            {0, 1}, {1, 1}, {1, 0}, {0, 0}, F.dir(1, 0, 0));
}

static void propZebra(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    float w = o.param > 2 ? o.param : 6.0f;
    mb.set(L_ZEBRA, M_WHITE, rgb(228, 228, 222));
    for (float lr = -w / 2 + 0.35f; lr + 0.5f <= w / 2 - 0.2f; lr += 1.0f)
        mb.quad(F.at(-2.0f, 0, lr), F.at(2.0f, 0, lr), F.at(2.0f, 0, lr + 0.5f), F.at(-2.0f, 0, lr + 0.5f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
}

static void propEntrance(MeshBuilder& mb, const Obj& o, RNG& rng) {
    Frame F(o.x, o.z, o.ang);
    Color wallC = mul(rgb(215, 212, 205), rng.range(0.85f, 1.0f));
    static const Color doorTints[] = {{255, 255, 255, 255}, {200, 215, 235, 255}, {235, 205, 185, 255}, {200, 225, 205, 255}};
    Color dc = doorTints[rng.irange(0, 3)];
    if (o.param > 0.5f) {       // подъезд жилого дома: тамбур + козырёк + ступенька
        mb.set(L_3D, M_CONCRETE, wallC);
        mb.box(F, -0.1f, 0, -1.35f, 1.3f, 2.5f, 1.35f, 3.0f);
        mb.set(L_3D, M_CONCRETE_DIRTY, rgb(175, 172, 168));
        mb.box(F, -0.1f, 2.5f, -1.7f, 2.1f, 2.66f, 1.7f, 2.5f, true);
        mb.box(F, 1.3f, 0, -1.0f, 2.0f, 0.12f, 1.0f, 2.5f);
        // шаг 5.15: дверь, доска объявлений и таблички - из атласа yard_atlas.png; у двери урна
        unsigned eh = (unsigned)((int)(o.x * 13.0f) * 73856093) ^ (unsigned)((int)(o.z * 13.0f) * 19349663);
        eh ^= eh >> 13; eh *= 0x5bd1e995u; eh ^= eh >> 15;
        static float lastX = 1e9f, lastZ = 1e9f, lastA = 99; static int entNo = 0;
        if (std::fabs(o.ang - lastA) < 0.02f && std::hypot(o.x - lastX, o.z - lastZ) < 70.0f) entNo++; else entNo = 0;
        lastX = o.x; lastZ = o.z; lastA = o.ang;
        const Vector3 FN = F.dir(1, 0, 0);
        auto front = [&](const YCell& c, float lrL, float lrR, float y0, float y1, float lf = 1.312f) {
            yardQuad(mb, c, F.at(lf, y0, lrL), F.at(lf, y0, lrR), F.at(lf, y1, lrR), F.at(lf, y1, lrL), FN);
        };
        mb.set(L_3D, M_YARD, Color{(unsigned char)(200 + dc.r * 55 / 255), (unsigned char)(200 + dc.g * 55 / 255), (unsigned char)(200 + dc.b * 55 / 255), 255});
        front(YC_DOOR[eh % 2], 0.6f, -0.6f, 0.12f, 2.2f);
        mb.set(L_3D, M_YARD, WHITE);
        front(YC_BOARD, -0.68f, -1.30f, 1.33f, 1.815f);
        front(YCell{512, 816.0f + (float)(std::min(entNo, 5) * 34), 256, 32}, 1.30f, 0.70f, 2.27f, 2.345f);
        if ((eh >> 4) % 10 < 6) front(YC_NOTICE, -0.70f, -1.28f, 1.02f, 1.156f);
        if ((eh >> 8) % 10 < 7) front(YC_ADS, 1.28f, 0.72f, 1.2f, 1.454f);
        if ((eh >> 12) % 10 < 3) {                                                           // на боку тамбура кто-то расписался
            float sg = (eh >> 16) & 1 ? 1.0f : -1.0f;
            yardQuad(mb, YC_GRAFFITI, F.at(sg > 0 ? 1.2f : 0.1f, 0.85f, sg * 1.353f), F.at(sg > 0 ? 0.1f : 1.2f, 0.85f, sg * 1.353f),
                     F.at(sg > 0 ? 0.1f : 1.2f, 1.37f, sg * 1.353f), F.at(sg > 0 ? 1.2f : 0.1f, 1.37f, sg * 1.353f), F.dir(0, 0, sg));
        }
        if (entNo == 0) {                                                                    // номер дома - на стене у первого подъезда
            float px = 768.0f + (float)((eh >> 20) % 3) * 84.0f;
            front(YCell{px, 928, 80, 92}, 2.42f, 2.02f, 2.3f, 2.76f, 0.03f);
        }
        mb.set(L_3D, M_CONCRETE, rgb(196, 192, 184));                                        // урна
        mb.cyl(F, 1.55f, -1.02f, 0, 0.5f, 0.13f, 0.2f, 7, 1.0f, false);
        mb.set(L_3D, M_WHITE, rgb(36, 36, 38));
        mb.quad(F.at(1.35f, 0.47f, -0.82f), F.at(1.75f, 0.47f, -0.82f), F.at(1.75f, 0.47f, -1.22f), F.at(1.35f, 0.47f, -1.22f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
        mb.set(L_3D, M_METAL_GRAY, rgb(70, 72, 76));                                         // решётка для обуви
        mb.box(F, 2.02f, 0.06f, -0.4f, 2.32f, 0.075f, 0.4f, 0.3f);
        mb.set(L_3D, M_PROFNASTIL, mul(wallC, 0.62f));                                       // фартук козырька из профлиста
        mb.quad(F.at(2.105f, 2.36f, 1.7f), F.at(2.105f, 2.36f, -1.7f), F.at(2.105f, 2.66f, -1.7f), F.at(2.105f, 2.66f, 1.7f), {0, 0.3f}, {3.4f, 0.3f}, {3.4f, 0}, {0, 0}, FN);
        // светильник над дверью
        mb.set(L_3D, M_EMISSIVE, rgb(255, 225, 170));
        mb.box(F, 1.3f, 2.25f, -0.12f, 1.38f, 2.35f, 0.12f, 1.0f, true);
        // шаг 5.7: подъезд подробнее - стойки козырька, вторая ступенька, домофон, табличка с номером, доска объявлений,
        // а по бокам низкий крашеный заборчик палисадника
        mb.set(L_3D, M_METAL_GRAY, rgb(120, 124, 128));
        for (int sgn = -1; sgn <= 1; sgn += 2) mb.cyl(F, 2.0f, sgn * 1.6f, 0, 2.5f, 0.035f, 0.035f, 5, 1.0f, false);
        mb.set(L_3D, M_CONCRETE_DIRTY, rgb(165, 162, 158));
        mb.box(F, 2.0f, 0, -1.2f, 2.35f, 0.06f, 1.2f, 2.5f);
        for (int q = 0; q < 9; q++) rng.f();                                                 // (раньше здесь были листки на доске: порядок случайных чисел сохраняем)
        {
            static const Color paint[] = {{60, 132, 84, 255}, {52, 108, 172, 255}, {214, 178, 50, 255}, {150, 60, 52, 255}, {120, 124, 128, 255}};
            Color pc = paint[rng.irange(0, 4)];
            float fl = rng.range(3.2f, 5.2f), fx = 2.3f, hgt = 0.62f;
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                float z0 = sgn * 1.95f, z1 = sgn * (1.95f + fl);
                mb.set(L_3D, M_WHITE, pc);
                int np = std::max(2, (int)std::lround(fl / 1.3f)) + 1;
                for (int q = 0; q < np; q++) {
                    float lr = z0 + (z1 - z0) * q / (np - 1);
                    mb.box(F, fx - 0.03f, 0, lr - 0.03f, fx + 0.03f, hgt + 0.05f, lr + 0.03f, 1.0f);
                }
                for (float ry : {hgt, hgt * 0.5f})
                    mb.beam(F.at(fx, ry, z0), F.at(fx, ry, z1), 0.04f, 0.04f);
                mb.beam(F.at(0.05f, hgt, z1), F.at(fx, hgt, z1), 0.04f, 0.04f);              // возврат к стене
                mb.beam(F.at(0.05f, hgt * 0.5f, z1), F.at(fx, hgt * 0.5f, z1), 0.04f, 0.04f);
            }
        }
    } else {
        mb.set(L_3D, M_DOOR, dc);
        mb.quad(F.at(0.03f, 0.0f, 0.55f), F.at(0.03f, 0.0f, -0.55f), F.at(0.03f, 2.1f, -0.55f), F.at(0.03f, 2.1f, 0.55f),
                {0, 1}, {1, 1}, {1, 0}, {0, 0}, F.dir(1, 0, 0));
        mb.set(L_3D, M_METAL_GRAY, rgb(130, 132, 135));
        mb.box(F, 0, 2.3f, -0.9f, 0.9f, 2.38f, 0.9f, 2.0f, true);
    }
}

// вход в помещение, которое можно снять / купить: порог, а у помещений в жилых домах - ещё козырёк и свет.
// Саму дверь (раму, створки, стекло) строит Shop: проём настоящий, в него входят пешком.
static void propShopDoor(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    int type = (int)(o.param + 0.5f);
    float w = type == 0 ? 0.9f : (type == 2 ? 1.5f : 1.0f);
    if (type == 3) {
        mb.set(L_3D, M_METAL_GRAY, rgb(88, 92, 98));
        mb.box(F, 0.0f, 2.84f, -w / 2 - 0.8f, 1.25f, 2.94f, w / 2 + 0.8f, 2.0f, true);
        // шаг 5.56: вместо светлой плиты-«квадрата» на земле - невысокая серая ступень с тёмной кромкой
        mb.set(L_3D, M_CONCRETE, rgb(150, 150, 152));
        mb.box(F, 0.0f, 0, -w / 2 - 0.35f, 0.62f, 0.06f, w / 2 + 0.35f, 1.0f);
        mb.set(L_3D, M_METAL_GRAY, rgb(70, 72, 76));
        mb.box(F, 0.58f, 0.045f, -w / 2 - 0.35f, 0.63f, 0.066f, w / 2 + 0.35f, 1.0f, true);
        mb.set(L_3D, M_EMISSIVE, rgb(255, 236, 200));
        mb.box(F, 0.3f, 2.79f, -0.3f, 0.7f, 2.84f, 0.3f, 1.0f, true);
    } else {
        mb.set(L_3D, M_CONCRETE, rgb(146, 146, 148));           // шаг 5.56: узкий серый порог (была светлая плита 55 см, издали - «квадрат»)
        mb.box(F, 0.0f, 0, -w / 2 - 0.08f, 0.26f, 0.05f, w / 2 + 0.08f, 1.0f);
        mb.set(L_3D, M_METAL_GRAY, rgb(70, 72, 76));
        mb.box(F, 0.225f, 0.035f, -w / 2 - 0.08f, 0.265f, 0.056f, w / 2 + 0.08f, 1.0f, true);
    }
}

static const Color PLAY[] = {{214, 48, 49, 255}, {253, 203, 60, 255}, {40, 116, 200, 255}, {40, 160, 90, 255}, {235, 120, 40, 255}};

static void propSwing(MeshBuilder& mb, const Obj& o, RNG& rng) {
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_WHITE, PLAY[rng.irange(0, 4)]);
    for (int s = -1; s <= 1; s += 2) {
        mb.beam(F.at(-0.7f, 0, s * 1.3f), F.at(0, 2.15f, s * 1.2f), 0.06f, 0.06f);
        mb.beam(F.at(0.7f, 0, s * 1.3f), F.at(0, 2.15f, s * 1.2f), 0.06f, 0.06f);
    }
    mb.beam(F.at(0, 2.15f, -1.25f), F.at(0, 2.15f, 1.25f), 0.07f, 0.07f);
    for (int k = -1; k <= 1; k += 2) {
        float c = k * 0.55f;
        mb.set(L_3D, M_WHITE, rgb(60, 60, 62));
        mb.beam(F.at(0, 2.12f, c - 0.2f), F.at(0, 0.5f, c - 0.2f), 0.02f, 0.02f);
        mb.beam(F.at(0, 2.12f, c + 0.2f), F.at(0, 0.5f, c + 0.2f), 0.02f, 0.02f);
        mb.set(L_3D, M_WOOD, rgb(220, 190, 150));
        mb.box(F, -0.11f, 0.46f, c - 0.23f, 0.11f, 0.5f, c + 0.23f, 0.6f, true);
    }
}

static void propSlide(MeshBuilder& mb, const Obj& o, RNG& rng) {
    Frame F(o.x, o.z, o.ang);
    Color c1 = PLAY[rng.irange(0, 4)], c2 = PLAY[rng.irange(0, 4)];
    mb.set(L_3D, M_WHITE, c1);
    for (int a = -1; a <= 1; a += 2)
        for (int b = -1; b <= 1; b += 2) mb.beam(F.at(a * 0.5f, 0, b * 0.45f), F.at(a * 0.5f, 2.2f, b * 0.45f), 0.07f, 0.07f);
    mb.box(F, -0.55f, 1.3f, -0.5f, 0.55f, 1.37f, 0.5f, 1.0f, true);
    mb.beam(F.at(-0.5f, 2.15f, -0.45f), F.at(0.5f, 2.15f, -0.45f), 0.05f, 0.05f);
    mb.beam(F.at(-0.5f, 2.15f, 0.45f), F.at(0.5f, 2.15f, 0.45f), 0.05f, 0.05f);
    mb.set(L_3D, M_METAL_GRAY, rgb(210, 212, 215));
    mb.beam(F.at(0.55f, 1.33f, 0), F.at(3.0f, 0.12f, 0), 0.8f, 0.04f);
    mb.set(L_3D, M_WHITE, c2);
    mb.beam(F.at(0.55f, 1.5f, -0.42f), F.at(3.0f, 0.28f, -0.42f), 0.04f, 0.3f);
    mb.beam(F.at(0.55f, 1.5f, 0.42f), F.at(3.0f, 0.28f, 0.42f), 0.04f, 0.3f);
    // лесенка
    mb.beam(F.at(-0.55f, 1.33f, -0.3f), F.at(-1.3f, 0, -0.3f), 0.05f, 0.05f);
    mb.beam(F.at(-0.55f, 1.33f, 0.3f), F.at(-1.3f, 0, 0.3f), 0.05f, 0.05f);
    for (int i = 1; i <= 4; i++) {
        float t = i / 5.0f;
        mb.beam(F.at(-0.55f - 0.75f * (1 - t), 1.33f * t, -0.3f), F.at(-0.55f - 0.75f * (1 - t), 1.33f * t, 0.3f), 0.04f, 0.04f);
    }
}

static void propSandbox(MeshBuilder& mb, const Obj& o, RNG& rng) {
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_SAND, rgb(255, 248, 230));
    mb.box(F, -1.2f, 0, -1.2f, 1.2f, 0.12f, 1.2f, 2.0f);
    mb.set(L_3D, M_WHITE, PLAY[rng.irange(0, 4)]);
    mb.box(F, -1.35f, 0, -1.35f, 1.35f, 0.28f, -1.2f, 1.0f);
    mb.box(F, -1.35f, 0, 1.2f, 1.35f, 0.28f, 1.35f, 1.0f);
    mb.box(F, -1.35f, 0, -1.2f, -1.2f, 0.28f, 1.2f, 1.0f);
    mb.box(F, 1.2f, 0, -1.2f, 1.35f, 0.28f, 1.2f, 1.0f);
}

static void propCarousel(MeshBuilder& mb, const Obj& o, RNG& rng) {
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_WHITE, PLAY[rng.irange(0, 4)]);
    mb.cyl(F, 0, 0, 0.28f, 0.36f, 1.15f, 1.15f, 12, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(60, 62, 66));
    mb.cyl(F, 0, 0, 0, 1.0f, 0.07f, 0.07f, 6, 1.0f, true);
    mb.set(L_3D, M_WHITE, PLAY[rng.irange(0, 4)]);
    for (int i = 0; i < 4; i++) {
        float a = i * PI / 2;
        mb.beam(F.at(0, 0.95f, 0), F.at(std::cos(a) * 1.0f, 0.95f, std::sin(a) * 1.0f), 0.04f, 0.04f);
        mb.beam(F.at(std::cos(a) * 1.0f, 0.95f, std::sin(a) * 1.0f), F.at(std::cos(a) * 1.0f, 0.36f, std::sin(a) * 1.0f), 0.04f, 0.04f);
    }
}

static void propGoal(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_WHITE, rgb(238, 238, 235));
    for (int s = -1; s <= 1; s += 2) {
        mb.beam(F.at(0, 0, s * 1.5f), F.at(0, 2.0f, s * 1.5f), 0.08f, 0.08f);
        mb.beam(F.at(0, 2.0f, s * 1.5f), F.at(-1.0f, 0, s * 1.5f), 0.05f, 0.05f);
    }
    mb.beam(F.at(0, 2.0f, -1.54f), F.at(0, 2.0f, 1.54f), 0.08f, 0.08f);
    mb.beam(F.at(-1.0f, 0.03f, -1.5f), F.at(-1.0f, 0.03f, 1.5f), 0.05f, 0.05f);
    // шаг 5.42: сетка - тонкие шнуры по задней наклонной стенке и по бокам
    mb.set(L_3D, M_WHITE, rgb(214, 218, 222));
    for (int i = 1; i < 8; i++) { float r = -1.5f + i * 0.375f; mb.beam(F.at(0, 2.0f, r), F.at(-1.0f, 0.03f, r), 0.014f, 0.014f); }
    for (int j = 1; j < 5; j++) { float t = j / 5.0f; mb.beam(F.at(-t, 2.0f - 1.97f * t, -1.5f), F.at(-t, 2.0f - 1.97f * t, 1.5f), 0.014f, 0.014f); }
    for (int s = -1; s <= 1; s += 2) for (int j = 1; j < 4; j++) { float y = j * 0.5f; mb.beam(F.at(0, y, s * 1.5f), F.at(-1.0f + y * 0.5f, y, s * 1.5f), 0.014f, 0.014f); }
}

// ---- шаг 5.42: спортивные площадки и парки
// мачта с прожекторами: param - высота; смотрит (ось f) на поле
static void propFloodlight(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    const float h = o.param > 4.0f ? o.param : 12.0f;
    const Color cold = rgb(226, 238, 255);
    mb.set(L_3D, M_METAL_GRAY, rgb(150, 154, 158));
    mb.cyl(F, 0, 0, 0, h, 0.16f, 0.08f, 8, 1.5f, true);
    mb.cyl(F, 0, 0, 0, 0.6f, 0.24f, 0.2f, 8, 1.5f, true);
    const int n = h > 12.0f ? 4 : 2;
    const float span = n == 4 ? 1.5f : 0.8f;
    mb.beam(F.at(0, h - 0.25f, -span), F.at(0, h - 0.25f, span), 0.08f, 0.08f);
    if (n == 4) mb.beam(F.at(0, h - 1.05f, -span), F.at(0, h - 1.05f, span), 0.08f, 0.08f);
    for (int row = 0; row < (n == 4 ? 2 : 1); row++)
        for (int k = 0; k < (n == 4 ? 3 : 2); k++) {
            const float r = n == 4 ? (k - 1) * 1.1f : (k - 0.5f) * 1.0f, y = h - 0.25f - row * 0.8f;
            mb.set(L_3D, M_METAL_GRAY, rgb(70, 74, 80));
            mb.box(F, 0.02f, y - 0.26f, r - 0.36f, 0.34f, y + 0.26f, r + 0.36f, 1.0f, true);
            mb.set(L_3D, M_EMISSIVE, cold);
            mb.quad(F.at(0.345f, y - 0.22f, r - 0.32f), F.at(0.345f, y - 0.22f, r + 0.32f), F.at(0.345f, y + 0.22f, r + 0.32f), F.at(0.345f, y + 0.22f, r - 0.32f),
                    {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0));
        }
    glow(mb, F.at(h * 0.95f, 0, 0), h * 1.55f, F.at(0.3f, h - 0.5f, 0), n == 4 ? 2.6f : 1.7f, cold);
}
// трибуна в три ряда: param - длина; зрители смотрят вдоль оси f
static void propStand(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    const float len = o.param > 4.0f ? o.param : 16.0f, hl = len * 0.5f;
    static const Color seat[3] = {{58, 110, 190, 255}, {214, 180, 52, 255}, {196, 62, 54, 255}};
    for (int i = 0; i < 3; i++) {
        const float f1 = 0.3f - i * 0.85f, f0 = f1 - 0.85f, y = 0.35f + i * 0.42f;
        mb.set(L_3D, M_CONCRETE, rgb(196, 196, 192));
        mb.box(F, f0, 0, -hl, f1, y, hl, 2.0f);
        mb.set(L_3D, M_WHITE, seat[i]);
        const int ns = std::max(2, (int)(len / 0.6f));
        for (int k = 0; k < ns; k++) {
            const float r = -hl + (k + 0.5f) * len / ns;
            if (std::fabs(std::fmod(r + 100.0f, 6.0f) - 3.0f) > 2.6f) continue;         // проходы между секциями
            mb.box(F, f0 + 0.22f, y, r - 0.22f, f0 + 0.66f, y + 0.07f, r + 0.22f, 1.0f);
            mb.box(F, f0 + 0.18f, y, r - 0.22f, f0 + 0.24f, y + 0.36f, r + 0.22f, 1.0f);
        }
    }
    mb.set(L_3D, M_METAL_GRAY, rgb(120, 124, 128));
    for (float r = -hl; r <= hl + 0.01f; r += len / std::max(2.0f, std::floor(len / 3.0f))) mb.beam(F.at(-2.3f, 1.19f, r), F.at(-2.3f, 2.25f, r), 0.05f, 0.05f);
    mb.beam(F.at(-2.3f, 2.22f, -hl), F.at(-2.3f, 2.22f, hl), 0.05f, 0.05f);
    mb.beam(F.at(-2.3f, 1.75f, -hl), F.at(-2.3f, 1.75f, hl), 0.04f, 0.04f);
}
// баскетбольный щит: стойка за лицевой линией, кольцо смотрит вдоль оси f
static void propHoop(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_METAL_GRAY, rgb(70, 96, 150));
    mb.cyl(F, -0.9f, 0, 0, 3.3f, 0.07f, 0.06f, 6, 1.0f, true);
    mb.beam(F.at(-0.9f, 3.25f, 0), F.at(0.18f, 3.45f, 0), 0.06f, 0.06f);
    mb.set(L_3D, M_WHITE, rgb(240, 240, 238));
    mb.box(F, 0.18f, 2.9f, -0.9f, 0.22f, 3.95f, 0.9f, 1.0f, true);
    mb.set(L_3D, M_WHITE, rgb(214, 70, 40));
    mb.box(F, 0.221f, 3.05f, -0.3f, 0.226f, 3.50f, -0.26f, 1.0f); mb.box(F, 0.221f, 3.05f, 0.26f, 0.226f, 3.50f, 0.3f, 1.0f);
    mb.box(F, 0.221f, 3.46f, -0.3f, 0.226f, 3.50f, 0.3f, 1.0f); mb.box(F, 0.221f, 3.05f, -0.3f, 0.226f, 3.09f, 0.3f, 1.0f);
    for (int i = 0; i < 10; i++) {              // кольцо и сетка под ним
        const float a0 = i * 0.6283185f, a1 = (i + 1) * 0.6283185f;
        mb.set(L_3D, M_WHITE, rgb(224, 84, 40));
        mb.beam(F.at(0.47f + std::cos(a0) * 0.23f, 3.05f, std::sin(a0) * 0.23f), F.at(0.47f + std::cos(a1) * 0.23f, 3.05f, std::sin(a1) * 0.23f), 0.025f, 0.025f);
        mb.set(L_3D, M_WHITE, rgb(236, 236, 232));
        mb.beam(F.at(0.47f + std::cos(a0) * 0.23f, 3.05f, std::sin(a0) * 0.23f), F.at(0.47f + std::cos(a1) * 0.14f, 2.65f, std::sin(a1) * 0.14f), 0.012f, 0.012f);
    }
}
// фонтан: каменная чаша с водой (вода живая - шейдером моря), в середине тумба с верхней чашей и струи
static void propFountain(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    const Color stone = rgb(196, 190, 180), stone2 = rgb(170, 164, 154);
    mb.set(L_3D, M_CONCRETE, stone);
    const int N = 20; const float R = 3.2f, RI = 2.85f, H = 0.55f;
    for (int i = 0; i < N; i++) {
        const float a0 = i * 6.2831853f / N, a1 = (i + 1) * 6.2831853f / N;
        const Vector3 o0 = F.at(std::cos(a0) * R, 0, std::sin(a0) * R), o1 = F.at(std::cos(a1) * R, 0, std::sin(a1) * R);
        const Vector3 t0 = F.at(std::cos(a0) * R, H, std::sin(a0) * R), t1 = F.at(std::cos(a1) * R, H, std::sin(a1) * R);
        const Vector3 i0 = F.at(std::cos(a0) * RI, H, std::sin(a0) * RI), i1 = F.at(std::cos(a1) * RI, H, std::sin(a1) * RI);
        const Vector3 b0 = F.at(std::cos(a0) * RI, 0.3f, std::sin(a0) * RI), b1 = F.at(std::cos(a1) * RI, 0.3f, std::sin(a1) * RI);
        const float am = (a0 + a1) * 0.5f;
        mb.quad(o0, o1, t1, t0, {0, 0}, {1, 0}, {1, 0.5f}, {0, 0.5f}, F.dir(std::cos(am), 0, std::sin(am)));
        mb.quad(t0, t1, i1, i0, {0, 0}, {1, 0}, {1, 0.3f}, {0, 0.3f}, {0, 1, 0});
        mb.quad(i0, i1, b1, b0, {0, 0}, {1, 0}, {1, 0.3f}, {0, 0.3f}, F.dir(-std::cos(am), 0, -std::sin(am)));
    }
    mb.set(L_HARD, M_BER_WATER, rgb(200, 232, 246));
    for (int i = 0; i < N; i++) {
        const float a0 = i * 6.2831853f / N, a1 = (i + 1) * 6.2831853f / N;
        mb.tri(F.at(0, 0.42f, 0), F.at(std::cos(a0) * RI, 0.42f, std::sin(a0) * RI), F.at(std::cos(a1) * RI, 0.42f, std::sin(a1) * RI), {0.5f, 0.5f}, {0, 0}, {1, 0}, {0, 1, 0});
    }
    mb.set(L_3D, M_CONCRETE, stone2);
    mb.cyl(F, 0, 0, 0.3f, 1.5f, 0.42f, 0.26f, 10, 1.0f, true);
    mb.cyl(F, 0, 0, 1.5f, 1.72f, 0.3f, 1.25f, 12, 1.0f, false);
    mb.cyl(F, 0, 0, 1.72f, 1.80f, 1.25f, 1.25f, 12, 1.0f, true);
    mb.cyl(F, 0, 0, 1.8f, 2.5f, 0.2f, 0.12f, 8, 1.0f, true);
    // струи: из верхушки вверх и восемь дуг из верхней чаши в нижнюю
    mb.set(L_3D, M_GLASS, rgb(215, 235, 250));
    mb.cyl(F, 0, 0, 2.5f, 3.7f, 0.07f, 0.02f, 6, 1.0f, false);
    for (int i = 0; i < 8; i++) {
        const float a = i * 0.7853982f + 0.39f, c = std::cos(a), sn = std::sin(a);
        Vector3 prev = F.at(c * 1.15f, 1.82f, sn * 1.15f);
        for (int k = 1; k <= 5; k++) {
            const float t = k / 5.0f, rr = 1.15f + t * 1.15f, y = 1.82f + 0.55f * 4.0f * t * (1.0f - t) * 0.5f - (1.82f - 0.45f) * t * t;
            Vector3 cur = F.at(c * rr, y, sn * rr);
            mb.beam(prev, cur, 0.05f, 0.05f);
            prev = cur;
        }
    }
}
// беседка: шестигранная, деревянная, с лавками внутри; вход со стороны оси f
static void propGazebo(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    const float R = 2.6f;
    const Color wood = rgb(150, 112, 78), dark = rgb(104, 76, 54), roof = rgb(110, 60, 48);
    mb.set(L_3D, M_WOOD, rgb(176, 150, 118));
    mb.cyl(F, 0, 0, 0, 0.16f, R + 0.25f, R + 0.25f, 6, 1.5f, true);
    Vector3 top[6];
    for (int i = 0; i < 6; i++) {
        const float a = (i + 0.5f) * 1.0471976f;
        mb.set(L_3D, M_WOOD, dark);
        mb.cyl(F, std::cos(a) * R, std::sin(a) * R, 0.16f, 2.5f, 0.09f, 0.09f, 6, 1.0f, false);
        top[i] = F.at(std::cos(a) * (R + 0.45f), 2.45f, std::sin(a) * (R + 0.45f));
    }
    for (int i = 0; i < 6; i++) {
        const int j = (i + 1) % 6;
        const float a0 = (i + 0.5f) * 1.0471976f, a1 = (j + 0.5f) * 1.0471976f, am = (i + 1) * 1.0471976f;
        // крыша - шесть треугольных скатов
        mb.set(L_3D, M_ROOF, roof);
        Vector3 apex = F.at(0, 3.75f, 0);
        mb.tri(top[i], top[j], apex, {0, 0}, {1, 0}, {0.5f, 1}, F.dir(std::cos(am), 0.9f, std::sin(am)));
        mb.set(L_3D, M_WOOD, dark);
        mb.tri(top[j], top[i], apex, {0, 0}, {1, 0}, {0.5f, 1}, F.dir(-std::cos(am), -0.9f, -std::sin(am)));
        mb.beam(F.at(std::cos(a0) * R, 2.42f, std::sin(a0) * R), F.at(std::cos(a1) * R, 2.42f, std::sin(a1) * R), 0.08f, 0.1f);
        if (std::cos(am) > 0.8f) continue;                  // вход: без перил и лавки
        mb.set(L_3D, M_WOOD, wood);
        mb.beam(F.at(std::cos(a0) * R, 1.0f, std::sin(a0) * R), F.at(std::cos(a1) * R, 1.0f, std::sin(a1) * R), 0.06f, 0.08f);
        for (int k = 1; k < 6; k++) {
            const float t = k / 6.0f;
            const float x = std::cos(a0) * R + (std::cos(a1) * R - std::cos(a0) * R) * t, z = std::sin(a0) * R + (std::sin(a1) * R - std::sin(a0) * R) * t;
            mb.beam(F.at(x, 0.16f, z), F.at(x, 1.0f, z), 0.035f, 0.035f);
        }
        const float k2 = 0.82f;                               // лавка вдоль стенки
        mb.beam(F.at(std::cos(a0) * R * k2, 0.6f, std::sin(a0) * R * k2), F.at(std::cos(a1) * R * k2, 0.6f, std::sin(a1) * R * k2), 0.34f, 0.05f);
    }
    mb.set(L_3D, M_WOOD, dark);
    mb.cyl(F, 0, 0, 3.7f, 4.05f, 0.07f, 0.02f, 6, 1.0f, true);
}

// ---- шаг 5.10: дворовые мелочи
static void flowerTuft(MeshBuilder& mb, const Frame& F, float lf, float lr, float y, float h, Color leaf, Color bloom) {
    for (int k = 0; k < 2; k++) {       // два скрещённых листа зелени и цветной верх
        float dx = k == 0 ? 0.16f : 0.0f, dz = k == 0 ? 0.0f : 0.16f;
        Vector3 a = F.at(lf - dx, y, lr - dz), b = F.at(lf + dx, y, lr + dz), c = F.at(lf + dx * 1.3f, y + h, lr + dz * 1.3f), d = F.at(lf - dx * 1.3f, y + h, lr - dz * 1.3f);
        Vector3 nn = {0, 1, 0};
        mb.quadN(a, b, c, d, {0, 0}, {0, 0}, {0, 0}, {0, 0}, nn, nn, nn, nn, leaf, leaf, bloom, bloom);
        mb.quadN(b, a, d, c, {0, 0}, {0, 0}, {0, 0}, {0, 0}, nn, nn, nn, nn, leaf, leaf, bloom, bloom);
    }
}

// шаг 5.14: клумба в палисаднике - вскопанная грядка в побелённом кирпичном бордюре и ряды цветов
static void propFlowerbed(MeshBuilder& mb, const Obj& o) {
    RNG rng((unsigned)o.param * 613u + 29u);
    Frame F(o.x, o.z, o.ang);
    static const Color bloom[] = {{232, 96, 60, 255}, {236, 200, 60, 255}, {214, 90, 160, 255}, {240, 240, 236, 255}, {150, 90, 200, 255}, {230, 60, 70, 255}};
    const float hf = rng.range(0.55f, 0.8f), hr = rng.range(1.0f, 1.5f);
    mb.set(L_3D, M_DIRT, rgb(120, 100, 84));
    mb.quad(F.at(-hf, 0.05f, -hr), F.at(-hf, 0.05f, hr), F.at(hf, 0.05f, hr), F.at(hf, 0.05f, -hr), {0, 0}, {0, hr}, {hf, hr}, {hf, 0}, {0, 1, 0});
    mb.set(L_3D, M_WHITE, rgb(228, 226, 218));                                   // бордюр из кирпичей «зубчиками»
    mb.box(F, -hf - 0.07f, 0, -hr - 0.07f, -hf, 0.13f, hr + 0.07f, 1.0f);
    mb.box(F, hf, 0, -hr - 0.07f, hf + 0.07f, 0.13f, hr + 0.07f, 1.0f);
    mb.box(F, -hf, 0, -hr - 0.07f, hf, 0.13f, -hr, 1.0f);
    mb.box(F, -hf, 0, hr, hf, 0.13f, hr + 0.07f, 1.0f);
    mb.set(L_3D, M_WHITE, WHITE);
    Color b0 = bloom[rng.irange(0, 5)], b1 = bloom[rng.irange(0, 5)];
    int rows = 2, cols = (int)(hr * 2 / 0.42f);
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++) {
            if (rng.f() < 0.15f) continue;
            float lf = (r - 0.5f) * hf * 0.9f + rng.range(-0.08f, 0.08f), lr = -hr + 0.22f + c * 0.42f + rng.range(-0.06f, 0.06f);
            flowerTuft(mb, F, lf, lr, 0.05f, rng.range(0.26f, 0.48f), rgb(70 + rng.irange(0, 20), 122, 56), (r + c) % 2 ? b0 : b1);
        }
}

// клумба из крашеных шин: две-три шины, вкопанные наполовину, внутри земля и цветы
static void propTyreBed(MeshBuilder& mb, const Obj& o) {
    RNG rng((unsigned)o.param * 977u + 13u);
    Frame F(o.x, o.z, o.ang);
    static const Color paint[] = {{236, 236, 230, 255}, {70, 120, 190, 255}, {214, 180, 50, 255}, {190, 66, 56, 255}, {60, 150, 90, 255}, {40, 40, 42, 255}};
    static const Color bloom[] = {{232, 96, 60, 255}, {236, 200, 60, 255}, {214, 90, 160, 255}, {240, 240, 236, 255}, {150, 90, 200, 255}};
    int n = rng.irange(2, 3);
    Color pc = paint[rng.irange(0, 5)];
    bool same = rng.f() < 0.5f;
    for (int i = 0; i < n; i++) {
        float lr = (i - (n - 1) * 0.5f) * 0.82f, lf = rng.range(-0.12f, 0.12f);
        Color c = same ? pc : paint[rng.irange(0, 5)];
        mb.set(L_3D, M_WHITE, c);
        mb.cyl(F, lf, lr, 0, 0.19f, 0.36f, 0.33f, 10, 1.0f, false);
        mb.set(L_3D, M_WHITE, mul(c, 0.8f));
        for (int k = 0; k < 10; k++) {              // верхнее кольцо шины
            float a0 = k * 0.6283185f, a1 = (k + 1) * 0.6283185f;
            mb.quad(F.at(lf + std::cos(a0) * 0.33f, 0.19f, lr + std::sin(a0) * 0.33f), F.at(lf + std::cos(a0) * 0.21f, 0.19f, lr + std::sin(a0) * 0.21f),
                    F.at(lf + std::cos(a1) * 0.21f, 0.19f, lr + std::sin(a1) * 0.21f), F.at(lf + std::cos(a1) * 0.33f, 0.19f, lr + std::sin(a1) * 0.33f),
                    {0, 0}, {0, 1}, {1, 1}, {1, 0}, {0, 1, 0});
        }
        mb.set(L_3D, M_DIRT, rgb(150, 130, 110));
        mb.quad(F.at(lf - 0.21f, 0.15f, lr - 0.21f), F.at(lf - 0.21f, 0.15f, lr + 0.21f), F.at(lf + 0.21f, 0.15f, lr + 0.21f), F.at(lf + 0.21f, 0.15f, lr - 0.21f),
                {0, 0}, {0, 0.4f}, {0.4f, 0.4f}, {0.4f, 0}, {0, 1, 0});
        mb.set(L_3D, M_WHITE, WHITE);
        Color b = bloom[rng.irange(0, 4)];
        flowerTuft(mb, F, lf, lr, 0.15f, rng.range(0.28f, 0.42f), rgb(70, 120, 56), b);
        flowerTuft(mb, F, lf + 0.09f, lr - 0.07f, 0.15f, rng.range(0.2f, 0.3f), rgb(84, 132, 60), b);
    }
}

// палисадник: низкий крашеный заборчик вокруг грядки с цветами под окнами
static void propPalisade(MeshBuilder& mb, const Obj& o) {
    RNG rng((unsigned)o.param * 613u + 7u);
    Frame F(o.x, o.z, o.ang);
    static const Color paint[] = {{60, 130, 80, 255}, {70, 110, 170, 255}, {226, 226, 220, 255}, {150, 96, 60, 255}, {206, 176, 60, 255}};
    static const Color bloom[] = {{232, 96, 60, 255}, {236, 200, 60, 255}, {214, 90, 160, 255}, {240, 240, 236, 255}, {150, 90, 200, 255}};
    Color pc = paint[rng.irange(0, 4)];
    const float hf = 0.7f, hr = 1.5f, hh = 0.5f;
    mb.set(L_3D, M_DIRT, rgb(132, 112, 96));
    mb.quad(F.at(-hf, 0.03f, -hr), F.at(-hf, 0.03f, hr), F.at(hf, 0.03f, hr), F.at(hf, 0.03f, -hr), {0, 0}, {0, 3}, {1.4f, 3}, {1.4f, 0}, {0, 1, 0});
    mb.set(L_3D, M_WHITE, pc);
    const float cf[5] = {-hf, -hf, hf, hf, -hf}, cr[5] = {-hr, hr, hr, -hr, -hr};
    for (int k = 0; k < 4; k++) {
        if (k == 3) continue;                       // сторона у стены дома открыта
        Vector3 a = F.at(cf[k], 0, cr[k]), b = F.at(cf[k + 1], 0, cr[k + 1]);
        mb.beam({a.x, hh, a.z}, {b.x, hh, b.z}, 0.05f, 0.04f);
        mb.beam({a.x, hh * 0.45f, a.z}, {b.x, hh * 0.45f, b.z}, 0.04f, 0.03f);
        int np = (int)(std::hypot(b.x - a.x, b.z - a.z) / 0.5f);
        for (int j = 0; j <= np; j++) {
            float t = (float)j / np;
            Vector3 p = {a.x + (b.x - a.x) * t, 0, a.z + (b.z - a.z) * t};
            mb.beam(p, {p.x, hh + 0.06f, p.z}, 0.045f, 0.045f);
        }
    }
    mb.set(L_3D, M_WHITE, WHITE);
    for (int j = 0; j < 9; j++) {
        Color b = bloom[rng.irange(0, 4)];
        flowerTuft(mb, F, rng.range(-hf + 0.2f, hf - 0.2f), rng.range(-hr + 0.2f, hr - 0.2f), 0.03f, rng.range(0.3f, 0.6f), rgb(66, 116, 54), b);
    }
}

// сушилка для белья: две Т-образные стойки, верёвки и пара простыней
static void propClothesline(MeshBuilder& mb, const Obj& o) {
    RNG rng((unsigned)o.param * 331u + 3u);
    Frame F(o.x, o.z, o.ang);
    const float L = 2.6f, H = 1.9f;
    mb.set(L_3D, M_METAL_GRAY, rgb(120, 140, 150));
    for (int s = -1; s <= 1; s += 2) {
        mb.beam(F.at(0, 0, s * L), F.at(0, H, s * L), 0.07f, 0.07f);
        mb.beam(F.at(-0.6f, H, s * L), F.at(0.6f, H, s * L), 0.05f, 0.05f);
    }
    mb.set(L_3D, M_WHITE, rgb(60, 60, 60));
    for (int k = -1; k <= 1; k++) mb.beam(F.at(k * 0.5f, H - 0.02f, -L), F.at(k * 0.5f, H - 0.02f, L), 0.012f, 0.012f);
    static const Color cloth[] = {{240, 240, 236, 255}, {214, 226, 240, 255}, {240, 220, 200, 255}, {200, 90, 80, 255}, {90, 120, 170, 255}, {236, 214, 110, 255}};
    int n = rng.irange(0, 4);
    for (int j = 0; j < n; j++) {
        float lf = (rng.irange(0, 2) - 1) * 0.5f, r0 = rng.range(-L + 0.3f, L - 1.3f), w = rng.range(0.5f, 1.2f), h = rng.range(0.6f, 1.25f);
        Color c = cloth[rng.irange(0, 5)], c2 = mul(c, 0.86f);
        Vector3 a = F.at(lf, H - 0.03f, r0), b = F.at(lf, H - 0.03f, r0 + w), c3 = F.at(lf + 0.05f, H - 0.03f - h, r0 + w), d = F.at(lf + 0.05f, H - 0.03f - h, r0);
        Vector3 nn = {0, 1, 0};
        mb.quadN(a, b, c3, d, {0, 0}, {0, 0}, {0, 0}, {0, 0}, nn, nn, nn, nn, c, c, c2, c2);
        mb.quadN(b, a, d, c3, {0, 0}, {0, 0}, {0, 0}, {0, 0}, nn, nn, nn, nn, c, c, c2, c2);
    }
}

// дворовый стол с двумя лавками (домино, шахматы)
static void propYardTable(MeshBuilder& mb, const Obj& o) {
    RNG rng((unsigned)o.param * 197u + 5u);
    Frame F(o.x, o.z, o.ang);
    static const Color paint[] = {{255, 255, 255, 255}, {150, 190, 160, 255}, {160, 180, 220, 255}, {220, 190, 150, 255}};
    Color c = paint[rng.irange(0, 3)];
    mb.set(L_3D, M_WOOD, c);
    mb.box(F, -0.4f, 0.72f, -0.75f, 0.4f, 0.77f, 0.75f, 1.0f, true);
    for (int s = -1; s <= 1; s += 2) mb.box(F, s * 0.72f - 0.14f, 0.42f, -0.75f, s * 0.72f + 0.14f, 0.46f, 0.75f, 1.0f, true);
    mb.set(L_3D, M_METAL_GRAY, rgb(90, 96, 100));
    for (int s = -1; s <= 1; s += 2) {
        mb.beam(F.at(0, 0, s * 0.55f), F.at(0, 0.72f, s * 0.55f), 0.06f, 0.06f);
        mb.beam(F.at(-0.72f, 0.4f, s * 0.55f), F.at(0.72f, 0.4f, s * 0.55f), 0.05f, 0.04f);
        for (int t = -1; t <= 1; t += 2) mb.beam(F.at(t * 0.72f, 0, s * 0.55f), F.at(t * 0.72f, 0.42f, s * 0.55f), 0.05f, 0.05f);
    }
}

// турник для выбивания ковров
static void propCarpetBar(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    mb.set(L_3D, M_METAL_GRAY, rgb(96, 120, 140));
    for (int s = -1; s <= 1; s += 2) mb.beam(F.at(0, 0, s * 1.2f), F.at(0, 2.1f, s * 1.2f), 0.07f, 0.07f);
    mb.beam(F.at(0, 2.1f, -1.24f), F.at(0, 2.1f, 1.24f), 0.06f, 0.06f);
    mb.beam(F.at(0, 1.45f, -1.2f), F.at(0, 1.45f, 1.2f), 0.045f, 0.045f);
}

// шаг 5.15: ещё предметы двора
// гараж-«ракушка»: гнутый металлический каркас, обшитый листом; передняя часть откидывается
static void propShellGarage(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    int sd = (int)o.param;
    static const Color cols[] = {{150, 156, 160, 255}, {96, 120, 104, 255}, {128, 104, 86, 255}, {110, 122, 140, 255}, {168, 164, 150, 255}};
    Color c = cols[sd % 5];
    const float hw = 1.25f, h = 1.85f, f0 = -2.3f, f1 = 1.1f, f2 = 2.3f;
    mb.set(L_3D, M_WHITE, c);
    for (int sg = -1; sg <= 1; sg += 2) {                                                    // борта
        mb.quad(F.at(f0, 0, sg * hw), F.at(f1, 0, sg * hw), F.at(f1, h, sg * hw), F.at(f0, h, sg * hw), {0, 0.9f}, {1.7f, 0.9f}, {1.7f, 0}, {0, 0}, F.dir(0, 0, (float)sg));
        mb.tri(F.at(f1, 0, sg * hw), F.at(f2, 0, sg * hw), F.at(f1, h, sg * hw), {1.7f, 0.9f}, {2.3f, 0.9f}, {1.7f, 0}, F.dir(0, 0, (float)sg));
    }
    mb.quad(F.at(f0, 0, hw), F.at(f0, 0, -hw), F.at(f0, h, -hw), F.at(f0, h, hw), {0, 0.9f}, {1.25f, 0.9f}, {1.25f, 0}, {0, 0}, F.dir(-1, 0, 0));
    mb.set(L_3D, M_WHITE, mul(c, 0.9f));
    mb.quad(F.at(f0, h, -hw), F.at(f1, h, -hw), F.at(f1, h, hw), F.at(f0, h, hw), {0, 0}, {1.7f, 0}, {1.7f, 1.25f}, {0, 1.25f}, UP);
    Vector3 sl = F.dir(h, 0, 0); sl.y = f2 - f1;
    mb.quad(F.at(f2, 0, hw), F.at(f2, 0, -hw), F.at(f1, h, -hw), F.at(f1, h, hw), {0, 1.1f}, {1.25f, 1.1f}, {1.25f, 0}, {0, 0}, sl);
    mb.set(L_3D, M_METAL_GRAY, mul(c, 0.55f));                                               // рёбра каркаса и замок
    for (float f : {f0, -0.6f, f1}) for (int sg = -1; sg <= 1; sg += 2) mb.beam(F.at(f, 0, sg * (hw + 0.01f)), F.at(f, h, sg * (hw + 0.01f)), 0.05f, 0.05f);
    for (int sg = -1; sg <= 1; sg += 2) mb.beam(F.at(f1, h, sg * (hw + 0.01f)), F.at(f2, 0.02f, sg * (hw + 0.01f)), 0.05f, 0.05f);
    for (int sg = -1; sg <= 1; sg += 2) for (float y : {0.62f, 1.24f}) mb.beam(F.at(f0, y, sg * (hw + 0.008f)), F.at(f1, y, sg * (hw + 0.008f)), 0.025f, 0.03f);     // стыки листов
    mb.beam(F.at(f1, h + 0.01f, -hw), F.at(f1, h + 0.01f, hw), 0.06f, 0.05f);                // петля откидной части
    mb.set(L_3D, M_WHITE, rgb(122, 74, 48));                                                 // ржавчина по низу
    for (int sg = -1; sg <= 1; sg += 2)
        mb.quad(F.at(f0, 0, sg * (hw + 0.006f)), F.at(f1, 0, sg * (hw + 0.006f)), F.at(f1, 0.16f + (sd % 3) * 0.05f, sg * (hw + 0.006f)), F.at(f0, 0.1f, sg * (hw + 0.006f)), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, (float)sg));
    mb.quad(F.at(f0 - 0.006f, 0, hw), F.at(f0 - 0.006f, 0, -hw), F.at(f0 - 0.006f, 0.12f + (sd % 4) * 0.04f, -hw), F.at(f0 - 0.006f, 0.2f, hw), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-1, 0, 0));
    mb.quad(F.at(f0 - 0.006f, 0.9f, -0.2f - (sd % 3) * 0.2f), F.at(f0 - 0.006f, 0.9f, -0.55f - (sd % 3) * 0.2f), F.at(f0 - 0.006f, 1.24f, -0.5f - (sd % 3) * 0.2f), F.at(f0 - 0.006f, 1.24f, -0.26f - (sd % 3) * 0.2f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-1, 0, 0));   // потёк от стыка
    mb.set(L_3D, M_METAL_GRAY, mul(c, 0.55f));                                               // задняя стенка: стыки листов и стойка
    for (float y : {0.62f, 1.24f}) mb.beam(F.at(f0 - 0.008f, y, -hw), F.at(f0 - 0.008f, y, hw), 0.025f, 0.03f);
    mb.beam(F.at(f0 - 0.01f, 0, 0), F.at(f0 - 0.01f, h, 0), 0.05f, 0.04f);
    mb.beam(F.at(f0, h + 0.01f, -hw - 0.03f), F.at(f0, h + 0.01f, hw + 0.03f), 0.06f, 0.04f);  // отлив крыши
    mb.set(L_3D, M_WHITE, mul(c, 0.8f));                                                     // закрашенная заплатка
    mb.quad(F.at(f0 - 0.007f, 0.7f, 0.35f), F.at(f0 - 0.007f, 0.7f, 0.95f), F.at(f0 - 0.007f, 1.15f, 0.95f), F.at(f0 - 0.007f, 1.15f, 0.35f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-1, 0, 0));
    mb.set(L_3D, M_WHITE, rgb(40, 40, 44));
    mb.box(F, f2 - 0.1f, 0.25f, -0.09f, f2 - 0.02f, 0.4f, 0.09f, 1.0f);
}

// вкопанные наполовину крашеные покрышки: ограждение площадки, по ним ходят и прыгают дети
static void propTyreRow(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    int sd = (int)o.param, n = 5 + sd % 3;
    static const Color cols[] = {{214, 48, 49, 255}, {253, 203, 60, 255}, {40, 116, 200, 255}, {40, 160, 90, 255}, {235, 235, 230, 255}, {34, 34, 36, 255}};
    mb.set(L_3D, M_WHITE, WHITE);
    for (int k = 0; k < n; k++) {
        mb.set(L_3D, M_WHITE, cols[(sd / 3 + k * (1 + sd % 2)) % ((sd >> 3) % 4 == 0 ? 6 : 5)]);
        float c0 = (k - (n - 1) * 0.5f) * 0.66f;
        Vector3 prev = F.at(0, -0.05f, c0 - 0.3f);
        for (int q = 1; q <= 5; q++) {
            float a = PI * q / 5.0f;
            Vector3 cur = F.at(0, std::sin(a) * 0.34f - 0.05f, c0 - std::cos(a) * 0.3f);
            mb.beam(prev, cur, 0.19f, 0.13f);
            prev = cur;
        }
    }
}

// лазалка-«ракета»
static void propRocket(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    const float R0 = 0.95f, R1 = 0.16f, H1 = 3.1f;
    auto ring = [&](float y) { float t = y / H1; return R0 + (R1 - R0) * t; };
    mb.set(L_3D, M_WHITE, rgb(40, 116, 200));
    for (int k = 0; k < 6; k++) {
        float a = k * PI / 3.0f;
        mb.beam(F.at(std::cos(a) * R0, 0, std::sin(a) * R0), F.at(std::cos(a) * R1, H1, std::sin(a) * R1), 0.05f, 0.05f);
    }
    static const Color rc[] = {{253, 203, 60, 255}, {214, 48, 49, 255}, {253, 203, 60, 255}, {214, 48, 49, 255}};
    int q = 0;
    for (float y : {0.7f, 1.35f, 2.0f, 2.6f}) {
        mb.set(L_3D, M_WHITE, rc[q++]);
        float r = ring(y);
        for (int k = 0; k < 6; k++) {
            if (y < 1.0f && k == 0) continue;                                                // лаз внизу
            float a0 = k * PI / 3.0f, a1 = (k + 1) * PI / 3.0f;
            mb.beam(F.at(std::cos(a0) * r, y, std::sin(a0) * r), F.at(std::cos(a1) * r, y, std::sin(a1) * r), 0.04f, 0.04f);
        }
    }
    mb.set(L_3D, M_WHITE, rgb(214, 48, 49));                                                 // нос
    mb.cyl(F, 0, 0, H1, H1 + 0.75f, R1 + 0.03f, 0.01f, 6, 1.0f, false);
}

// качели-балансир
static void propSeesaw(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    int sd = (int)o.param;
    mb.set(L_3D, M_METAL_GRAY, rgb(90, 96, 104));
    for (int sg = -1; sg <= 1; sg += 2) mb.beam(F.at(0, 0, sg * 0.14f), F.at(0, 0.55f, sg * 0.14f), 0.06f, 0.06f);
    mb.beam(F.at(0, 0.55f, -0.18f), F.at(0, 0.55f, 0.18f), 0.05f, 0.05f);
    float tilt = sd % 2 ? 0.26f : -0.26f;
    mb.set(L_3D, M_WHITE, PLAY[sd % 5]);
    mb.beam(F.at(-1.5f, 0.6f - tilt, 0), F.at(1.5f, 0.6f + tilt, 0), 0.2f, 0.05f);
    mb.set(L_3D, M_WHITE, PLAY[(sd + 2) % 5]);
    for (int sg = -1; sg <= 1; sg += 2) {
        float f = sg * 1.05f, y = 0.6f + tilt * sg * 0.7f;
        mb.beam(F.at(f, y, -0.15f), F.at(f, y + 0.3f, -0.15f), 0.03f, 0.03f);
        mb.beam(F.at(f, y, 0.15f), F.at(f, y + 0.3f, 0.15f), 0.03f, 0.03f);
        mb.beam(F.at(f, y + 0.3f, -0.17f), F.at(f, y + 0.3f, 0.17f), 0.03f, 0.03f);
    }
}

// песочница с «грибком»
static void propMushroom(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    int sd = (int)o.param;
    mb.set(L_3D, M_SAND, rgb(255, 248, 230));
    mb.box(F, -1.05f, 0, -1.05f, 1.05f, 0.1f, 1.05f, 2.0f);
    mb.set(L_3D, M_WHITE, PLAY[sd % 5]);
    mb.box(F, -1.2f, 0, -1.2f, 1.2f, 0.26f, -1.05f, 1.0f);
    mb.box(F, -1.2f, 0, 1.05f, 1.2f, 0.26f, 1.2f, 1.0f);
    mb.box(F, -1.2f, 0, -1.05f, -1.05f, 0.26f, 1.05f, 1.0f);
    mb.box(F, 1.05f, 0, -1.05f, 1.2f, 0.26f, 1.05f, 1.0f);
    mb.set(L_3D, M_WHITE, rgb(236, 232, 220));
    mb.cyl(F, 0, 0, 0, 2.0f, 0.08f, 0.06f, 6, 1.0f, false);
    mb.set(L_3D, M_WHITE, rgb(206, 44, 40));                                                 // шляпка
    mb.cyl(F, 0, 0, 1.92f, 2.45f, 1.15f, 0.04f, 10, 1.0f, false);
    mb.set(L_3D, M_WHITE, rgb(150, 34, 30));
    mb.cyl(F, 0, 0, 1.9f, 1.92f, 1.15f, 1.15f, 10, 1.0f, false);
    mb.set(L_3D, M_WHITE, rgb(244, 244, 240));                                               // белые пятна
    for (int k = 0; k < 6; k++) {
        float a = k * PI / 3.0f + 0.3f, r = k % 2 ? 0.45f : 0.78f, y = 1.92f + (1.15f - r) / 1.11f * 0.53f + 0.012f;
        Vector3 c = F.at(std::cos(a) * r, y, std::sin(a) * r), u = F.dir(std::cos(a), 0, std::sin(a)), v = F.dir(-std::sin(a), 0, std::cos(a));
        const float q = 0.11f, sl = 0.46f;
        Vector3 p0 = {c.x - u.x * q - v.x * q, c.y + q * sl, c.z - u.z * q - v.z * q}, p1 = {c.x + u.x * q - v.x * q, c.y - q * sl, c.z + u.z * q - v.z * q};
        Vector3 p2 = {c.x + u.x * q + v.x * q, c.y - q * sl, c.z + u.z * q + v.z * q}, p3 = {c.x - u.x * q + v.x * q, c.y + q * sl, c.z - u.z * q + v.z * q};
        mb.quad(p0, p1, p2, p3, {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
    }
}

// шаг 5.12: станция экстренной службы - стена с воротами перед зданием, ограждение площадки, флагшток, свет.
// param: 0 полиция, 1 скорая помощь, 2 пожарная часть. Система координат: f - вглубь участка от дороги, r - вдоль дороги.
#include "stations.inc"
#include "island.h"
#include "signs58.h"
#include "island_atlas.h"
#include "island.inc"
#include "berlin.h"
#include "berlin_atlas.h"
#include "berlin.inc"
#include "beijing.h"
#include "beijing_atlas.h"
#include "beijing.inc"

// шаг 5.9: памятник в парке - гранитная стела со звездой на ступенчатом постаменте и Вечный огонь перед ней
static void propMonument(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, o.ang);
    const Color granite = rgb(150, 128, 124), dark = rgb(74, 70, 72), bronze = rgb(176, 132, 62);
    mb.set(L_3D, M_CONCRETE, granite);
    mb.box(F, -3.4f, 0, -3.4f, 3.4f, 0.18f, 3.4f, 1.6f);
    mb.box(F, -2.7f, 0.18f, -2.7f, 2.7f, 0.36f, 2.7f, 1.6f);
    mb.box(F, -2.0f, 0.36f, -2.0f, 2.0f, 0.54f, 2.0f, 1.6f);
    mb.set(L_3D, M_CONCRETE, dark);
    mb.box(F, -1.25f, 0.54f, -1.25f, 1.25f, 1.5f, 1.25f, 1.6f);
    // стела: четырёхгранная, сужается кверху, с пирамидкой
    mb.set(L_3D, M_CONCRETE, rgb(168, 150, 146));
    auto frustum = [&](float y0, float y1, float h0, float h1) {
        for (int k = 0; k < 4; k++) {
            float sx[4] = {1, -1, -1, 1}, sz[4] = {1, 1, -1, -1};
            int a = k, b = (k + 1) % 4;
            Vector3 p0 = F.at(sx[a] * h0, y0, sz[a] * h0), p1 = F.at(sx[b] * h0, y0, sz[b] * h0);
            Vector3 p2 = F.at(sx[b] * h1, y1, sz[b] * h1), p3 = F.at(sx[a] * h1, y1, sz[a] * h1);
            Vector3 mid = Vector3Scale(Vector3Add(Vector3Add(p0, p1), Vector3Add(p2, p3)), 0.25f);
            Vector3 want = Vector3Subtract(mid, F.at(0, (y0 + y1) * 0.5f, 0));
            want.y = std::max(want.y, 0.0f) + (h1 < 0.01f ? 0.3f : 0.0f);
            float L = 2 * h0 / 1.6f, V = (y1 - y0) / 1.6f;
            mb.quad(p0, p1, p2, p3, {0, 0}, {L, 0}, {L, -V}, {0, -V}, want);
        }
    };
    frustum(1.5f, 10.2f, 0.72f, 0.42f);
    frustum(10.2f, 11.0f, 0.42f, 0.0f);
    // звезда на лицевой грани и плита с надписью
    mb.set(L_3D, M_WHITE, bronze);
    auto star = [&](float cf, float cy, float cr, float rad, bool flat) {
        Vector3 c = flat ? F.at(cf, cy, cr) : F.at(cf, cy, cr);
        for (int i = 0; i < 10; i++) {
            float a0 = i * 0.6283185f + 1.5707963f, a1 = (i + 1) * 0.6283185f + 1.5707963f;
            float r0 = (i % 2 == 0) ? rad : rad * 0.4f, r1 = (i % 2 == 0) ? rad * 0.4f : rad;
            Vector3 p0, p1, want;
            if (flat) { p0 = F.at(cf + std::sin(a0) * r0, cy, cr + std::cos(a0) * r0); p1 = F.at(cf + std::sin(a1) * r1, cy, cr + std::cos(a1) * r1); want = {0, 1, 0}; }
            else { p0 = F.at(cf, cy + std::sin(a0) * r0, cr + std::cos(a0) * r0); p1 = F.at(cf, cy + std::sin(a1) * r1, cr + std::cos(a1) * r1); want = F.dir(1, 0, 0); }
            mb.tri(c, p0, p1, {0.5f, 0.5f}, {0, 0}, {1, 0}, want);
        }
    };
    star(0.66f, 7.2f, 0, 0.42f, false);
    mb.set(L_3D, M_WHITE, rgb(52, 50, 52));
    mb.box(F, 1.25f, 0.72f, -0.8f, 1.29f, 1.32f, 0.8f, 1.0f);
    mb.set(L_3D, M_WHITE, bronze);
    for (int k = 0; k < 4; k++) mb.box(F, 1.29f, 0.84f + k * 0.11f, -0.62f + (k == 3 ? 0.25f : 0.0f), 1.30f, 0.89f + k * 0.11f, 0.62f - (k == 3 ? 0.25f : 0.0f), 1.0f);
    // Вечный огонь: тёмная плита, бронзовая звезда, чаша и пламя
    mb.set(L_3D, M_CONCRETE, dark);
    mb.box(F, 3.5f, 0, -1.3f, 5.5f, 0.14f, 1.3f, 1.6f);
    mb.set(L_3D, M_WHITE, bronze);
    star(4.5f, 0.16f, 0, 0.95f, true);
    Frame G(F.at(4.5f, 0, 0).x, F.at(4.5f, 0, 0).z, o.ang);
    mb.cyl(G, 0, 0, 0.16f, 0.30f, 0.22f, 0.30f, 10, 1.0f, false);
    mb.set(L_3D, M_EMISSIVE, rgb(255, 150, 40));
    mb.cyl(G, 0, 0, 0.26f, 0.62f, 0.20f, 0.03f, 8, 1.0f, false);
    mb.set(L_3D, M_WHITE, rgb(255, 170, 50));
    mb.cyl(G, 0.03f, 0.02f, 0.28f, 0.50f, 0.12f, 0.02f, 6, 1.0f, false);
    // цветники по бокам постамента
    for (int s = -1; s <= 1; s += 2) {
        mb.set(L_3D, M_CONCRETE, rgb(190, 186, 180));
        mb.box(F, 2.3f, 0, s * 4.6f - 1.5f, 3.3f, 0.22f, s * 4.6f + 1.5f, 1.2f);
        mb.set(L_3D, M_DIRT, rgb(120, 100, 85));
        mb.box(F, 2.38f, 0.22f, s * 4.6f - 1.42f, 3.22f, 0.25f, s * 4.6f + 1.42f, 1.0f);
        RNG fr((uint32_t)(o.x * 7 + s * 13 + 99));
        for (int i = 0; i < 46; i++) {              // бархатцы и петунии: низкие цветные кочки
            float lf = fr.range(2.45f, 3.15f), lr = s * 4.6f + fr.range(-1.35f, 1.35f), rr = fr.range(0.07f, 0.12f);
            int c = fr.irange(0, 3);
            mb.set(L_3D, M_WHITE, c == 0 ? rgb(226, 60, 44) : c == 1 ? rgb(240, 170, 30) : c == 2 ? rgb(200, 70, 150) : rgb(70, 120, 50));
            Frame H(F.at(lf, 0, lr).x, F.at(lf, 0, lr).z, fr.range(0, 3.0f));
            mb.cyl(H, 0, 0, 0.25f, 0.25f + rr * 1.6f, rr, rr * 0.35f, 5, 1.0f, true);
        }
    }
}

static void propBollard(MeshBuilder& mb, const Obj& o) {
    Frame F(o.x, o.z, 0);
    mb.set(L_3D, M_WHITE, rgb(230, 230, 228));
    mb.cyl(F, 0, 0, 0, 0.55f, 0.07f, 0.07f, 6, 1.0f, false);
    mb.set(L_3D, M_WHITE, rgb(200, 40, 40));
    mb.cyl(F, 0, 0, 0.55f, 0.8f, 0.07f, 0.07f, 6, 1.0f, true);
}

static void buildSigns(const City& city, MeshBuilder& mb, const std::map<std::string, SignCell>& cells) {
    for (const Sign& s : city.signs) {
        auto it = cells.find(s.text);
        if (it == cells.end()) continue;
        const SignCell& c = it->second;
        float h = s.h > 0 ? s.h : 0.95f;
        float w = std::min(8.5f, h * c.aspect);
        h = w / c.aspect;
        float yc = s.y > 0 ? s.y : (s.lv >= 2 ? 3.62f : 3.45f);
        Frame F(s.x, s.z, s.ang);
        mb.set(L_3D, M_WHITE, rgb(40, 42, 46));
        mb.box(F, 0.0f, yc - h / 2 - 0.04f, -w / 2 - 0.04f, 0.12f, yc + h / 2 + 0.04f, w / 2 + 0.04f, 1.0f, true);
        mb.set(L_3D, M_SIGNS);
        // смотрим на стену снаружи: слева у зрителя сторона +r
        mb.quad(F.at(0.135f, yc - h / 2, w / 2), F.at(0.135f, yc - h / 2, -w / 2), F.at(0.135f, yc + h / 2, -w / 2), F.at(0.135f, yc + h / 2, w / 2),
                {c.u0, c.v1}, {c.u1, c.v1}, {c.u1, c.v0}, {c.u0, c.v0}, F.dir(1, 0, 0));
    }
}

static void buildProps(const City& city, MeshBuilder& mb, const std::set<std::string>& asModels) {
    uint32_t i = 0;
    for (const Obj& o : city.objs) {
        RNG rng(++i * 7919u + (uint32_t)(std::fabs(o.x) * 13.0f) + (uint32_t)(std::fabs(o.z) * 7.0f));
        const std::string& t = o.type;
        if (t == "bush") propPebbles(mb, o);
        if (asModels.count(t)) {        // этот вид объектов рисуется настоящими 3D-моделями (models.cpp)
            if (t == "lamp_park") {     // от фонаря остаётся только свет
                Frame F(o.x, o.z, o.ang);
                glow(mb, F.at(0, 0, 0), 6.5f, F.at(0, 3.45f, 0), 0.9f, rgb(255, 196, 120));
            } else if (t == "lamp") {
                Frame F(o.x, o.z, o.ang);
                glow(mb, F.at(3.3f, 0, 0), 13.0f, F.at(3.3f, 8.0f, 0), 1.3f, rgb(255, 196, 120));
            } else if (t == "lamp_yard") {
                Frame F(o.x, o.z, o.ang);
                glow(mb, F.at(2.3f, 0, 0), 9.5f, F.at(2.3f, 5.7f, 0), 1.0f, rgb(215, 232, 255));
            }
            continue;
        }
        if (t == "tree") propTree(mb, o, rng);
        else if (t == "spruce") propSpruce(mb, o, rng);
        else if (t == "bush") propBush(mb, o, rng);
        else if (t == "lamp") propLamp(mb, o, 0, rng);
        else if (t == "lamp_yard") propLamp(mb, o, 1, rng);
        else if (t == "lamp_park") propLamp(mb, o, 2, rng);
        else if (t == "bin") propBin(mb, o, rng);
        else if (t == "bench") propBench(mb, o, rng);
        else if (t == "shopdoor") propShopDoor(mb, o);
        else if (t == "containers") propContainers(mb, o, rng);
        else if (t == "busstop") propBusStop(mb, o, rng);
        else if (t == "tlight") propTrafficLight(mb, o);
        else if (t == "sign_cross") propSignCross(mb, o);
        else if (t == "zebra") propZebra(mb, o);
        else if (t == "entrance") propEntrance(mb, o, rng);
        else if (t == "swing") propSwing(mb, o, rng);
        else if (t == "slide") propSlide(mb, o, rng);
        else if (t == "sandbox") propSandbox(mb, o, rng);
        else if (t == "carousel") propCarousel(mb, o, rng);
        else if (t == "goal") propGoal(mb, o);
        else if (t == "floodlight") propFloodlight(mb, o);
        else if (t == "stand") propStand(mb, o);
        else if (t == "hoop") propHoop(mb, o);
        else if (t == "fountain") propFountain(mb, o);
        else if (t == "gazebo") propGazebo(mb, o);
        else if (t == "bollard") propBollard(mb, o);
        else if (t == "monument") propMonument(mb, o);
        else if (t == "svc_station") propStation(mb, o);
        else if (t == "tyre_bed") propTyreBed(mb, o);
        else if (t == "flowerbed") propFlowerbed(mb, o);
        else if (t == "palisade") propPalisade(mb, o);
        else if (t == "clothesline") propClothesline(mb, o);
        else if (t == "yard_table") propYardTable(mb, o);
        else if (t == "carpet_bar") propCarpetBar(mb, o);
        else if (t == "shell_garage") propShellGarage(mb, o);
        else if (t == "tyre_row") propTyreRow(mb, o);
        else if (t == "rocket") propRocket(mb, o);
        else if (t == "seesaw") propSeesaw(mb, o);
        else if (t == "mushroom") propMushroom(mb, o);
    }
}

// шаг 5.64: провода между уличными фонарями. Каждый столб тянет провод к ближайшему соседу вдоль улицы (в обе стороны);
// провод провисает, у каждого пролёта своя стрела. Столбы в игре чуть наклонены (models.cpp, mdl::add) - точка крепления
// считается тем же способом, поэтому провод приходит точно на столб. Через дома провода не идут
int gWireN = 0, gWireTreeCut = 0;
static const float gWireTreeR = getenv("SHOPSIM_WIRETREE") ? (float)atof(getenv("SHOPSIM_WIRETREE")) : 1.6f;
static void buildWires(const City& city, MeshBuilder& mb, const std::set<std::string>& asModels) {
    if (!asModels.count("lamp")) return;
    struct LP { float x, z; V2 f; Vector3 top; };
    std::vector<LP> L;
    for (const Obj& o : city.objs) {
        if (o.type != "lamp") continue;
        Frame F(o.x, o.z, o.ang);
        const Vector3 p0 = F.at(0, 0, 0), p1 = F.at(1, 0, 0);
        unsigned h = (unsigned)(int)std::lround(o.x * 10.0f) * 73856093u ^ (unsigned)(int)std::lround(o.z * 10.0f) * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        const float tilt = 1.3f, tx = (((h & 1023) / 1023.0f) - 0.5f) * 2.0f * tilt * DEG2RAD, tz = ((((h >> 10) & 1023) / 1023.0f) - 0.5f) * 2.0f * tilt * DEG2RAD;
        const Vector3 t = Vector3Transform({0, 6.95f, 0}, MatrixRotateXYZ({tx, 0, tz}));
        L.push_back({o.x, o.z, {p1.x - p0.x, p1.z - p0.z}, {o.x + t.x, t.y, o.z + t.z}});
    }
    std::vector<V2> trees;                  // шаг 5.65: провод не идёт сквозь ствол и середину кроны
    for (const Obj& o : city.objs) if (o.type == "tree") trees.push_back({o.x, o.z});
    std::set<std::pair<int, int>> done;
    const Vector3 U = {0, 1, 0};
    mb.set(L_3D, M_WIRE, rgb(26, 26, 28));
    for (int i = 0; i < (int)L.size(); i++) {
        int best[2] = {-1, -1}; float bd[2] = {46.0f, 46.0f};
        for (int j = 0; j < (int)L.size(); j++) {
            if (j == i) continue;
            const float dx = L[j].x - L[i].x, dz = L[j].z - L[i].z, d = std::hypot(dx, dz);
            if (d < 12.0f || d > 46.0f) continue;
            const float along = (dx * -L[i].f.z + dz * L[i].f.x) / d, across = (dx * L[i].f.x + dz * L[i].f.z) / d;
            if (std::fabs(across) > 0.30f) continue;            // сосед должен стоять вдоль улицы, а не через дорогу
            if (std::fabs(L[i].f.x * L[j].f.x + L[i].f.z * L[j].f.z) < 0.8f) continue;       // и смотреть туда же (или навстречу)
            const int side = along > 0 ? 1 : 0;
            if (d < bd[side]) { bd[side] = d; best[side] = j; }
        }
        for (int side = 0; side < 2; side++) {
            const int j = best[side];
            if (j < 0 || !done.insert({std::min(i, j), std::max(i, j)}).second) continue;
            const Vector3 A = L[i].top, B = L[j].top;
            bool blocked = false;
            for (int k = 1; k < 8 && !blocked; k++) {
                const float x = A.x + (B.x - A.x) * k / 8.0f, z = A.z + (B.z - A.z) * k / 8.0f;
                for (const Building& b : city.buildings) {
                    if (b.poly.rings.empty()) continue;
                    if (pointInPoly(b.poly, x, z)) { blocked = true; break; }
                }
            }
            const float len = std::hypot(B.x - A.x, B.z - A.z);
            for (size_t q = 0; q < trees.size() && !blocked; q++) {
                const float tt = std::clamp(((trees[q].x - A.x) * (B.x - A.x) + (trees[q].z - A.z) * (B.z - A.z)) / (len * len), 0.0f, 1.0f);
                if (std::hypot(A.x + (B.x - A.x) * tt - trees[q].x, A.z + (B.z - A.z) * tt - trees[q].z) < gWireTreeR) { blocked = true; gWireTreeCut++; }
            }
            if (blocked) continue;
            unsigned h = (unsigned)(i * 7919 + j * 104729); h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            const int segs = std::max(4, (int)std::ceil(len / 4.2f));
            const Vector3 sd = {-(B.z - A.z) / len, 0, (B.x - A.x) / len};
            for (int w = 0; w < 2; w++) {                       // два провода: верхний натянут сильнее
                const float sag = len * (w ? 0.040f : 0.022f) + (((h >> (w * 8)) & 255) / 255.0f) * (w ? 0.55f : 0.25f), y0 = w ? -0.42f : 0.0f, hw = 0.022f;
                const Vector3 o1 = {sd.x * hw * 0.7f, hw * 0.7f, sd.z * hw * 0.7f};            // лента под 45 градусов: видна и снизу, и сбоку
                Vector3 prev = {A.x, A.y + y0, A.z};
                for (int k = 1; k <= segs; k++) {
                    const float t = (float)k / segs;
                    const Vector3 cur = {A.x + (B.x - A.x) * t, A.y + (B.y - A.y) * t + y0 - sag * 4.0f * t * (1.0f - t), A.z + (B.z - A.z) * t};
                    mb.quadN(Vector3Subtract(prev, o1), Vector3Subtract(cur, o1), Vector3Add(cur, o1), Vector3Add(prev, o1), {0, 0}, {1, 0}, {1, 1}, {0, 1}, U, U, U, U,
                             mb.color, mb.color, mb.color, mb.color);
                    prev = cur;
                }
            }
            gWireN++;
        }
    }
}

void buildWorld(City& city, MeshBuilder& mb, const std::map<std::string, SignCell>& signCells, const std::set<std::string>& asModels) {
    buildGround(city, mb); plat::tick();
    buildRoads(city, mb); plat::tick();
    buildBuildings(city, mb); plat::tick();
    buildFences(city, mb); plat::tick();
    buildWires(city, mb, asModels);         // шаг 5.64
    buildBank(city, mb);
    buildAirport(city, mb);                 // шаг 5.27
    buildProps(city, mb, asModels); plat::tick();
    buildSigns(city, mb, signCells);
    printf("WEAR samara: %d graffiti, %d wire spans (%d cut by trees), %d wall shadow strips, %d track quads, %d kerb bands\n", gGraffitiN, gWireN, gWireTreeCut, gSkirtN, gTrackN, gKerbBandN);
}

void triangulateRing(const std::vector<V2>& ring, std::vector<V2>& outVerts, std::vector<unsigned>& outIdx) {
    Poly p;
    p.rings.push_back(ring);
    Tris t = triangulate(p);
    outVerts = t.v;
    outIdx.assign(t.idx.begin(), t.idx.end());
}
