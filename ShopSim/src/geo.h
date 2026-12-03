// ShopSim - сборка статической геометрии мира (пакеты треугольников по материалу/слою/ячейке карты)
#pragma once
#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <map>
#include <cmath>
#include <cstdint>

// ------------------------------------------------------------------ материалы
enum Mat {
    M_GROUND, M_GRASS, M_DIRT, M_SAND, M_RUBBER, M_PAVING, M_PAVERS, M_ASPHALT_YARD, M_ASPHALT,
    M_FAC_PANEL, M_FAC_BRICK_RED, M_FAC_BRICK_WHITE, M_FAC_PUBLIC, M_FAC_COMM, M_FAC_MODERN,
    M_CONCRETE, M_CONCRETE_DIRTY, M_BRICK_RED, M_BRICK_WHITE, M_PLASTER, M_PLASTER_GREY, M_ROOF,
    M_METAL_GRAY, M_PROFNASTIL, M_METAL_GREEN, M_METAL_BLUE, M_SHUTTER, M_METAL_RUST,
    M_BARK, M_WOOD, M_WOOD_GREEN, M_DOOR,
    M_WHITE,        // однотонный (цвет вершины), освещаемый
    M_EMISSIVE,     // светящийся (плафоны фонарей)
    M_LEAVES, M_SPRUCE, M_FENCE_BARS, M_FENCE_MESH, M_SIGN_CROSS,
    M_SIGNS,        // атлас вывесок (создаётся при загрузке)
    M_GLOW,         // пятна света от фонарей (аддитивно, только ночью)
    M_FAC_PAVILION, // фасад павильонов / киосков (сэндвич-панели и витрины)
    M_INT_FLOOR, M_INT_WALL, M_INT_CEIL, M_INT_CONCRETE, M_INT_WOOD,   // отделка помещений игрока
    M_INT_FLAT,     // однотонный интерьерный (рамы, двери, срез стен)
    M_INT_LIGHT,    // потолочные светильники
    M_GLASS,        // прозрачное стекло (рисуется после всего, со смешиванием)
    M_SHADOW,       // мягкая тень под предметами (прозрачность - в цвете вершин)
    M_FAC_HOUSE,    // стены частных домов (кирпич, брус, сайдинг, белый кирпич)
    M_INT_PARQUET, M_INT_GRANITE, M_INT_MARBLE, M_INT_OAK, M_INT_TERRAZZO,   // полы на выбор (шаг 5.5)
    M_SVC,          // шаг 5.14: атлас вывесок и табличек экстренных служб
    M_FENCE_YARD,   // низкий сварной заборчик палисадника
    M_FENCE_PO2,    // бетонная плита забора ПО-2
    M_ROAD_DECAL,   // люки, решётки, заплатки и трещины на асфальте
    M_INT_PAPER,    // шаг 5.15: обои с узором (цвет задаёт игрок)
    M_YARD,         // шаг 5.15: атлас балконов и подъездов (ограждения, остекление, бельё, двери, объявления)
    M_FAC_PANEL5,   // шаг 5.21: панельная пятиэтажка серии 1-464 (крашеные панели, тёмные швы)
    M_FAC_STAIR,    // шаг 5.21: столбец лестничной клетки над подъездом (4 вида: панель-9, панель-5, красный и силикатный кирпич)
    M_BANK,         // шаг 5.24: фасад банка (атлас bank_facade.jpg)
    M_AIRPORT, M_ISLAND, M_ISL_ROOF, M_ISL_WALL, M_ISL_SAND,      // шаг 5.27: вывески, табло и витрины аэропорта (атлас airport_atlas.jpg), светятся сами
    M_BER_FACA, M_BER_FACB, M_BER_REICH, M_BER_STONE, M_BER_WATER, M_BER_ATLAS, M_BER_FACC, M_BER_FACD,
    M_BJ_FAC, M_BJ_ROOF, M_BJ_ATLAS, M_BJ_PALACE,       // шаг 5.32: Пекин - фасады, черепица, вывески и флаги     // шаг 5.30: Берлин - фасады полосами по этажам, Рейхстаг, песчаник, вода Шпрее, вывески и флаги
    M_SW_WIN, M_SW_SHOP, M_SW_SIGN,     // шаг 5.46: Швейцария - окна шале и витрины (за стеклом комнаты), резные вывески
    M_SW_STONE, M_SW_DECO,              // шаг 5.47: бутовая кладка; балюстрады, цветы, поленницы и штакетник (с прозрачностью)
    M_SW_FALL,                          // шаг 5.53: вода водопада и горной реки (пена и струи рисует шейдер)
    M_ROCK,                             // шаг 5.57: валуны и камни (рельефная текстура скалы)
    M_SIGN58,                           // шаг 5.58: вывески и разметка (signs58.jpg, раскладка в signs58.h)
    M_WIRE,                             // шаг 5.64: провода между фонарными столбами (тёмная лента, видна с обеих сторон, тени не даёт)
    M_GRAFFITI,                         // шаг 5.64: надписи из баллончика (graffiti.png: 8 клеток, 2 столбца x 4 ряда; tools/make_graffiti.py)
    M_COUNT
};

// Слои. 0 = обычная объёмная геометрия. 1.. = плоские покрытия земли, рисуются по порядку
// "по-малярному" без теста глубины -> нет мерцания (z-fighting) между дорогой и газоном.
enum Layer {
    L_3D = 0,
    L_GROUND, L_GREEN, L_HARD, L_PATH, L_FOOT, L_YARD, L_KERB, L_ROAD, L_TRAM, L_MARK, L_ZEBRA,
    L_GLOW,         // пятна света фонарей на земле (ночью, аддитивно)
    L_COUNT
};

struct RNG {
    uint32_t s;
    explicit RNG(uint32_t seed) : s(seed * 747796405u + 2891336453u) { if (!s) s = 1; next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (next() >> 8) * (1.0f / 16777216.0f); }
    float range(float a, float b) { return a + (b - a) * f(); }
    int irange(int a, int b) { int v = a + (int)(f() * (b - a + 1)); return v > b ? b : v; }
};

struct Batch {
    std::vector<float> pos, uv, nrm;
    std::vector<unsigned char> col;
    Vector3 mn{1e9f, 1e9f, 1e9f}, mx{-1e9f, -1e9f, -1e9f};
};

struct BatchKey {
    int layer, mat, cell;
    bool operator<(const BatchKey& o) const {
        if (layer != o.layer) return layer < o.layer;
        if (mat != o.mat) return mat < o.mat;
        return cell < o.cell;
    }
};

// локальная система координат объекта: f - "вперёд" (куда смотрит), r - вправо, y - вверх
struct Frame {
    Vector3 o{0, 0, 0}, f{1, 0, 0}, r{0, 0, 1};
    float s = 1;
    Frame() {}
    Frame(float x, float z, float ang, float scale = 1, float y = 0) {
        o = {x, y, z};
        f = {std::cos(ang), 0, std::sin(ang)};
        r = {-std::sin(ang), 0, std::cos(ang)};
        s = scale;
    }
    Vector3 at(float lf, float ly, float lr) const {
        return {o.x + (f.x * lf + r.x * lr) * s, o.y + ly * s, o.z + (f.z * lf + r.z * lr) * s};
    }
    Vector3 dir(float lf, float ly, float lr) const {
        return {f.x * lf + r.x * lr, ly, f.z * lf + r.z * lr};
    }
};

class MeshBuilder {
public:
    float originX = 0, originZ = 0, cellSize = 200;
    int cellsX = 1, cellsZ = 1;
    std::map<BatchKey, Batch> batches;
    int layer = 0, mat = 0;
    Color color = WHITE;
    long triCount = 0;

    void init(float minx, float minz, float maxx, float maxz, float cell) {
        originX = minx; originZ = minz; cellSize = cell;
        cellsX = (int)std::ceil((maxx - minx) / cell); if (cellsX < 1) cellsX = 1;
        cellsZ = (int)std::ceil((maxz - minz) / cell); if (cellsZ < 1) cellsZ = 1;
    }
    void set(int l, int m, Color c = WHITE) { layer = l; mat = m; color = c; }

    Batch& batchFor(const Vector3& p) {
        int cx = (int)std::floor((p.x - originX) / cellSize), cz = (int)std::floor((p.z - originZ) / cellSize);
        if (cx < 0) cx = 0; if (cx >= cellsX) cx = cellsX - 1;
        if (cz < 0) cz = 0; if (cz >= cellsZ) cz = cellsZ - 1;
        return batches[BatchKey{layer, mat, cz * cellsX + cx}];
    }
    static void put(Batch& b, const Vector3& p, const Vector3& n, const Vector2& t, Color c) {
        b.pos.push_back(p.x); b.pos.push_back(p.y); b.pos.push_back(p.z);
        b.nrm.push_back(n.x); b.nrm.push_back(n.y); b.nrm.push_back(n.z);
        b.uv.push_back(t.x); b.uv.push_back(t.y);
        b.col.push_back(c.r); b.col.push_back(c.g); b.col.push_back(c.b); b.col.push_back(c.a);
        if (p.x < b.mn.x) b.mn.x = p.x; if (p.y < b.mn.y) b.mn.y = p.y; if (p.z < b.mn.z) b.mn.z = p.z;
        if (p.x > b.mx.x) b.mx.x = p.x; if (p.y > b.mx.y) b.mx.y = p.y; if (p.z > b.mx.z) b.mx.z = p.z;
    }
    // треугольник с явными нормалями и цветами
    void triN(Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc,
              Vector2 ta, Vector2 tb, Vector2 tc, Color ca, Color cb, Color cc) {
        Batch& B = batchFor(a);
        if (layer != L_3D) {        // шаг 5.47: земля вдали от начала координат - координаты текстуры в тысячах, и точности float не хватает
            // (текстура шла ступеньками-"пикселями"). Сдвиг на целое число повторов картинку не меняет, а числа делает маленькими
            const float mu = std::min(ta.x, std::min(tb.x, tc.x)), mv = std::min(ta.y, std::min(tb.y, tc.y));
            // (шаг сдвига 125: шейдер ещё берёт ту же текстуру в масштабах 0,136 и 0,04 - для них 125 тоже целое число повторов)
            if (std::fabs(mu) > 125.0f) { const float f = std::floor(mu / 125.0f) * 125.0f; ta.x -= f; tb.x -= f; tc.x -= f; }
            if (std::fabs(mv) > 125.0f) { const float f = std::floor(mv / 125.0f) * 125.0f; ta.y -= f; tb.y -= f; tc.y -= f; }
        }
        put(B, a, na, ta, ca); put(B, b, nb, tb, cb); put(B, c, nc, tc, cc);
        triCount++;
    }
    // плоский треугольник; порядок вершин исправляется так, чтобы нормаль смотрела вдоль want
    void tri(Vector3 a, Vector3 b, Vector3 c, Vector2 ta, Vector2 tb, Vector2 tc, Vector3 want) {
        Vector3 n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
        float l = Vector3Length(n);
        if (l < 1e-9f) return;
        n = Vector3Scale(n, 1.0f / l);
        if (Vector3DotProduct(n, want) < 0) {
            std::swap(b, c); std::swap(tb, tc);
            n = Vector3Negate(n);
        }
        triN(a, b, c, n, n, n, ta, tb, tc, color, color, color);
    }
    // шаг 5.41: проёмы в стенах. Пока список cuts задан, каждая вертикальная стена (четырёхугольник: низ p0-p1, верх p3-p2
    // над теми же точками) режется там, где её пересекает проход: по сторонам проёма остаются куски стены, над ним - перемычка.
    // Проход: точка (cx, cz), направление (ux, uz), вдоль него от t0 до t1, половина ширины hw, по высоте от y0 до y1.
    struct WallCut { float cx, cz, ux, uz, t0, t1, hw, y0, y1; };
    const std::vector<WallCut>* cuts = nullptr;
    int cutCount = 0;
    void quad(Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Vector2 t0, Vector2 t1, Vector2 t2, Vector2 t3, Vector3 want) {
        if (cuts && !cuts->empty() && cutWall(p0, p1, p2, p3, t0, t1, t2, t3, want, 0)) return;
        tri(p0, p1, p2, t0, t1, t2, want);
        tri(p0, p2, p3, t0, t2, t3, want);
    }
    bool cutWall(Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Vector2 t0, Vector2 t1, Vector2 t2, Vector2 t3, Vector3 want, size_t from) {
        if (std::fabs(p0.x - p3.x) + std::fabs(p0.z - p3.z) > 1e-3f || std::fabs(p1.x - p2.x) + std::fabs(p1.z - p2.z) > 1e-3f || std::fabs(p0.y - p1.y) > 1e-3f) return false;
        if (p3.y <= p0.y + 1e-3f || p2.y <= p1.y + 1e-3f) return false;
        const float dx = p1.x - p0.x, dz = p1.z - p0.z, len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.02f) return false;
        auto L3 = [](Vector3 a, Vector3 b, float f) { return Vector3{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f}; };
        auto L2 = [](Vector2 a, Vector2 b, float f) { return Vector2{a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f}; };
        auto emit = [&](Vector3 q0, Vector3 q1, Vector3 q2, Vector3 q3, Vector2 u0, Vector2 u1, Vector2 u2, Vector2 u3, size_t next) {
            if (cutWall(q0, q1, q2, q3, u0, u1, u2, u3, want, next)) return;
            tri(q0, q1, q2, u0, u1, u2, want);
            tri(q0, q2, q3, u0, u2, u3, want);
        };
        for (size_t i = from; i < cuts->size(); i++) {
            const WallCut& c = (*cuts)[i];
            if (p0.y >= c.y1 - 0.01f || std::max(p2.y, p3.y) <= c.y0 + 0.01f) continue;
            const float ax = p0.x - c.cx, az = p0.z - c.cz, bx = p1.x - c.cx, bz = p1.z - c.cz;
            const float wA = -ax * c.uz + az * c.ux, wB = -bx * c.uz + bz * c.ux, tA = ax * c.ux + az * c.uz, tB = bx * c.ux + bz * c.uz;
            float lo = 0, hi = 1;
            auto clip = [&](float fa, float fb) {          // оставить часть отрезка, где линейная функция (fa в начале, fb в конце) не меньше нуля
                if (fa < 0 && fb < 0) { lo = 1; hi = 0; return; }
                if (fa >= 0 && fb >= 0) return;
                const float f = fa / (fa - fb);
                if (fa < 0) lo = std::max(lo, f); else hi = std::min(hi, f);
            };
            clip(wA + c.hw, wB + c.hw); clip(c.hw - wA, c.hw - wB); clip(tA - c.t0, tB - c.t0); clip(c.t1 - tA, c.t1 - tB);
            if ((hi - lo) * len < 0.03f) continue;
            const Vector3 bl = L3(p0, p1, lo), br = L3(p0, p1, hi), tl = L3(p3, p2, lo), tr = L3(p3, p2, hi);
            const Vector2 ubl = L2(t0, t1, lo), ubr = L2(t0, t1, hi), utl = L2(t3, t2, lo), utr = L2(t3, t2, hi);
            if (lo * len > 0.005f) emit(p0, bl, tl, p3, t0, ubl, utl, t3, i + 1);
            if (tl.y > c.y1 + 0.02f && tr.y > c.y1 + 0.02f) {          // перемычка над проёмом
                const float gl = (c.y1 - bl.y) / (tl.y - bl.y), gr = (c.y1 - br.y) / (tr.y - br.y);
                emit({bl.x, c.y1, bl.z}, {br.x, c.y1, br.z}, tr, tl, L2(ubl, utl, gl), L2(ubr, utr, gr), utr, utl, i + 1);
            }
            if ((1 - hi) * len > 0.005f) emit(br, p1, p2, tr, ubr, t1, t2, utr, i + 1);
            cutCount++;
            return true;
        }
        return false;
    }
    // четырёхугольник с общей заданной нормалью для освещения (листва, плафоны)
    void quadN(Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Vector2 t0, Vector2 t1, Vector2 t2, Vector2 t3,
               Vector3 n0, Vector3 n1, Vector3 n2, Vector3 n3, Color c0, Color c1, Color c2, Color c3) {
        triN(p0, p1, p2, n0, n1, n2, t0, t1, t2, c0, c1, c2);
        triN(p0, p2, p3, n0, n2, n3, t0, t2, t3, c0, c2, c3);
    }

    // прямоугольный брус в локальных координатах объекта; uvS - метров на одну плитку текстуры
    void box(const Frame& F, float f0, float y0, float r0, float f1, float y1, float r1, float uvS = 1.0f, bool bottom = false) {
        Vector3 c = F.at((f0 + f1) / 2, (y0 + y1) / 2, (r0 + r1) / 2);
        float k = F.s / uvS;
        auto P = [&](float lf, float ly, float lr) { return F.at(lf, ly, lr); };
        auto face = [&](Vector3 a, Vector3 b, Vector3 cc, Vector3 d, Vector2 ta, Vector2 tb, Vector2 tc, Vector2 td) {
            Vector3 m = Vector3Scale(Vector3Add(Vector3Add(a, b), Vector3Add(cc, d)), 0.25f);
            quad(a, b, cc, d, ta, tb, tc, td, Vector3Subtract(m, c));
        };
        // +f / -f
        face(P(f1, y0, r0), P(f1, y0, r1), P(f1, y1, r1), P(f1, y1, r0), {r0 * k, -y0 * k}, {r1 * k, -y0 * k}, {r1 * k, -y1 * k}, {r0 * k, -y1 * k});
        face(P(f0, y0, r0), P(f0, y0, r1), P(f0, y1, r1), P(f0, y1, r0), {r0 * k, -y0 * k}, {r1 * k, -y0 * k}, {r1 * k, -y1 * k}, {r0 * k, -y1 * k});
        // +r / -r
        face(P(f0, y0, r1), P(f1, y0, r1), P(f1, y1, r1), P(f0, y1, r1), {f0 * k, -y0 * k}, {f1 * k, -y0 * k}, {f1 * k, -y1 * k}, {f0 * k, -y1 * k});
        face(P(f0, y0, r0), P(f1, y0, r0), P(f1, y1, r0), P(f0, y1, r0), {f0 * k, -y0 * k}, {f1 * k, -y0 * k}, {f1 * k, -y1 * k}, {f0 * k, -y1 * k});
        // верх / низ
        face(P(f0, y1, r0), P(f1, y1, r0), P(f1, y1, r1), P(f0, y1, r1), {f0 * k, r0 * k}, {f1 * k, r0 * k}, {f1 * k, r1 * k}, {f0 * k, r1 * k});
        if (bottom)
            face(P(f0, y0, r0), P(f1, y0, r0), P(f1, y0, r1), P(f0, y0, r1), {f0 * k, r0 * k}, {f1 * k, r0 * k}, {f1 * k, r1 * k}, {f0 * k, r1 * k});
    }

    // брус между двумя точками мира (сечение w x h)
    void beam(Vector3 a, Vector3 b, float w, float h, float uvS = 1.0f) {
        Vector3 d = Vector3Subtract(b, a);
        float len = Vector3Length(d);
        if (len < 1e-5f) return;
        d = Vector3Scale(d, 1.0f / len);
        Vector3 up = std::fabs(d.y) > 0.95f ? Vector3{1, 0, 0} : Vector3{0, 1, 0};
        Vector3 side = Vector3Normalize(Vector3CrossProduct(d, up));
        Vector3 up2 = Vector3CrossProduct(side, d);
        Vector3 sw = Vector3Scale(side, w / 2), uh = Vector3Scale(up2, h / 2);
        Vector3 c[8];
        for (int i = 0; i < 2; i++) {
            Vector3 p = i ? b : a;
            c[i * 4 + 0] = Vector3Subtract(Vector3Subtract(p, sw), uh);
            c[i * 4 + 1] = Vector3Subtract(Vector3Add(p, sw), uh);
            c[i * 4 + 2] = Vector3Add(Vector3Add(p, sw), uh);
            c[i * 4 + 3] = Vector3Add(Vector3Subtract(p, sw), uh);
        }
        float L = len / uvS, W = w / uvS, H = h / uvS;
        quad(c[0], c[4], c[5], c[1], {0, 0}, {L, 0}, {L, W}, {0, W}, Vector3Negate(up2));
        quad(c[3], c[7], c[6], c[2], {0, 0}, {L, 0}, {L, W}, {0, W}, up2);
        quad(c[0], c[4], c[7], c[3], {0, 0}, {L, 0}, {L, H}, {0, H}, Vector3Negate(side));
        quad(c[1], c[5], c[6], c[2], {0, 0}, {L, 0}, {L, H}, {0, H}, side);
        quad(c[0], c[1], c[2], c[3], {0, 0}, {W, 0}, {W, H}, {0, H}, Vector3Negate(d));
        quad(c[4], c[5], c[6], c[7], {0, 0}, {W, 0}, {W, H}, {0, H}, d);
    }

    // вертикальный (усечённый) цилиндр в локальных координатах; гладкие нормали
    void cyl(const Frame& F, float lf, float lr, float y0, float y1, float rad0, float rad1, int sides,
             float uvS = 1.0f, bool capTop = true) {
        float circ = 2 * PI * std::max(rad0, rad1) * F.s / uvS;
        float vh = (y1 - y0) * F.s / uvS;
        for (int i = 0; i < sides; i++) {
            float a0 = 2 * PI * i / sides, a1 = 2 * PI * (i + 1) / sides;
            float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
            Vector3 p00 = F.at(lf + c0 * rad0, y0, lr + s0 * rad0), p10 = F.at(lf + c1 * rad0, y0, lr + s1 * rad0);
            Vector3 p01 = F.at(lf + c0 * rad1, y1, lr + s0 * rad1), p11 = F.at(lf + c1 * rad1, y1, lr + s1 * rad1);
            Vector3 n0 = Vector3Normalize(F.dir(c0, 0, s0)), n1 = Vector3Normalize(F.dir(c1, 0, s1));
            float u0 = circ * i / sides, u1 = circ * (i + 1) / sides;
            // порядок вершин: наружу
            Vector3 fn = Vector3CrossProduct(Vector3Subtract(p10, p00), Vector3Subtract(p01, p00));
            Vector3 mid = Vector3Scale(Vector3Add(n0, n1), 0.5f);
            if (Vector3DotProduct(fn, mid) >= 0) {
                triN(p00, p10, p11, n0, n1, n1, {u0, 0}, {u1, 0}, {u1, -vh}, color, color, color);
                triN(p00, p11, p01, n0, n1, n0, {u0, 0}, {u1, -vh}, {u0, -vh}, color, color, color);
            } else {
                triN(p00, p11, p10, n0, n1, n1, {u0, 0}, {u1, -vh}, {u1, 0}, color, color, color);
                triN(p00, p01, p11, n0, n0, n1, {u0, 0}, {u0, -vh}, {u1, -vh}, color, color, color);
            }
            if (capTop && rad1 > 1e-4f) {
                Vector3 ct = F.at(lf, y1, lr);
                tri(ct, p01, p11, {0.5f, 0.5f}, {0.5f + c0 * 0.5f, 0.5f + s0 * 0.5f}, {0.5f + c1 * 0.5f, 0.5f + s1 * 0.5f}, {0, 1, 0});
            }
        }
    }
};
