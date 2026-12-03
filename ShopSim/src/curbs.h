// ShopSim, шаг 5.55: бордюры и поребрики. До этого шага край дороги был плоской полосой другого цвета. Теперь вдоль проезжей
// части стоит бортовой камень (13 см над асфальтом), вдоль мощёных дорожек - низкий поребрик (6 см). Камень разорван там,
// где его пересекает другая дорога или дорожка: на перекрёстках, съездах и переходах бордюр опущен, как на настоящей улице.
#pragma once
#include "city.h"
#include "geo.h"
#include <vector>
#include <unordered_map>
#include <cmath>
#include <algorithm>

namespace curb {

struct Seg { V2 a, b; float hw; int id; };

struct Index {
    std::vector<Seg> segs;
    std::unordered_map<long long, std::vector<int>> cells;
    static constexpr float CELL = 24.0f;
    static long long key(int i, int j) { return ((long long)i << 32) ^ (unsigned int)j; }
    void add(const std::vector<V2>& pts, float hw, int id) {
        for (size_t i = 0; i + 1 < pts.size(); i++) {
            const V2 a = pts[i], b = pts[i + 1];
            const int n = (int)segs.size(); segs.push_back({a, b, hw, id});
            const float R = hw + 1.5f;
            const int i0 = (int)std::floor((std::min(a.x, b.x) - R) / CELL), i1 = (int)std::floor((std::max(a.x, b.x) + R) / CELL);
            const int j0 = (int)std::floor((std::min(a.z, b.z) - R) / CELL), j1 = (int)std::floor((std::max(a.z, b.z) + R) / CELL);
            for (int j = j0; j <= j1; j++) for (int ii = i0; ii <= i1; ii++) cells[key(ii, j)].push_back(n);
        }
    }
    // точка лежит на чужой дороге (ближе её полуширины + pad)
    bool hit(V2 p, int self, float pad) const {
        auto it = cells.find(key((int)std::floor(p.x / CELL), (int)std::floor(p.z / CELL)));
        if (it == cells.end()) return false;
        for (int n : it->second) {
            const Seg& s = segs[n];
            if (s.id == self) continue;
            const float dx = s.b.x - s.a.x, dz = s.b.z - s.a.z, l2 = dx * dx + dz * dz;
            const float t = l2 > 1e-8f ? std::clamp(((p.x - s.a.x) * dx + (p.z - s.a.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
            if (std::hypot(p.x - s.a.x - dx * t, p.z - s.a.z - dz * t) < s.hw + pad) return true;
        }
        return false;
    }
};

// камень по обе стороны ломаной: inner - от оси до внутренней грани, width - ширина камня, h - высота; материал и цвет ставит вызывающий
inline int emit(MeshBuilder& mb, const std::vector<V2>& pts, float inner, float width, float h, const Index& ix, int self, float pad, float y0 = 0.0f) {
    int made = 0;
    const size_t n = pts.size();
    if (n < 2) return 0;
    std::vector<V2> nr(n);
    for (size_t i = 0; i < n; i++) {             // нормаль в вершине - средняя от соседних отрезков, длина 1 / cos половины угла
        V2 d0 = {0, 0}, d1 = {0, 0};
        if (i > 0) { const float l = std::hypot(pts[i].x - pts[i - 1].x, pts[i].z - pts[i - 1].z); if (l > 1e-4f) d0 = {(pts[i].x - pts[i - 1].x) / l, (pts[i].z - pts[i - 1].z) / l}; }
        if (i + 1 < n) { const float l = std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].z - pts[i].z); if (l > 1e-4f) d1 = {(pts[i + 1].x - pts[i].x) / l, (pts[i + 1].z - pts[i].z) / l}; }
        if (d0.x == 0 && d0.z == 0) d0 = d1;
        if (d1.x == 0 && d1.z == 0) d1 = d0;
        V2 m = {-(d0.z + d1.z) * 0.5f, (d0.x + d1.x) * 0.5f};
        const float ml = std::hypot(m.x, m.z), c = std::max(ml, 0.5f);
        nr[i] = ml > 1e-4f ? V2{m.x / ml / c, m.z / ml / c} : V2{-d0.z, d0.x};
    }
    const Vector3 UPV = {0, 1, 0};
    for (int sg = -1; sg <= 1; sg += 2)
        for (size_t i = 0; i + 1 < n; i++) {
            const float len = std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].z - pts[i].z);
            if (len < 0.05f) continue;
            const V2 A0 = {pts[i].x + nr[i].x * sg * inner, pts[i].z + nr[i].z * sg * inner}, A1 = {pts[i + 1].x + nr[i + 1].x * sg * inner, pts[i + 1].z + nr[i + 1].z * sg * inner};
            const V2 B0 = {pts[i].x + nr[i].x * sg * (inner + width), pts[i].z + nr[i].z * sg * (inner + width)}, B1 = {pts[i + 1].x + nr[i + 1].x * sg * (inner + width), pts[i + 1].z + nr[i + 1].z * sg * (inner + width)};
            const int steps = std::max(1, (int)std::ceil(len / 0.8f));
            const V2 dn = {-(pts[i + 1].z - pts[i].z) / len * sg, (pts[i + 1].x - pts[i].x) / len * sg};      // наружу от оси
            int run = -1;
            for (int k = 0; k <= steps; k++) {
                bool free = false;
                if (k < steps) {
                    const float t = (k + 0.5f) / steps;
                    const V2 m = {(A0.x + (A1.x - A0.x) * t + B0.x + (B1.x - B0.x) * t) * 0.5f, (A0.z + (A1.z - A0.z) * t + B0.z + (B1.z - B0.z) * t) * 0.5f};
                    free = !ix.hit(m, self, pad);
                }
                if (free && run < 0) run = k;
                if (!free && run >= 0) {
                    const float t0 = (float)run / steps, t1 = (float)k / steps;
                    auto P = [&](const V2& a, const V2& b, float t, float y) { return Vector3{a.x + (b.x - a.x) * t, y0 + y, a.z + (b.z - a.z) * t}; };
                    const float u0 = t0 * len / 0.9f, u1 = t1 * len / 0.9f;
                    mb.quad(P(A0, A1, t0, h), P(B0, B1, t0, h), P(B0, B1, t1, h), P(A0, A1, t1, h), {u0, 0}, {u0, 0.2f}, {u1, 0.2f}, {u1, 0}, UPV);
                    mb.quad(P(A0, A1, t0, 0), P(A0, A1, t0, h), P(A0, A1, t1, h), P(A0, A1, t1, 0), {u0, 0.3f}, {u0, 0.45f}, {u1, 0.45f}, {u1, 0.3f}, {-dn.x, 0, -dn.z});
                    mb.quad(P(B0, B1, t0, 0), P(B0, B1, t0, h), P(B0, B1, t1, h), P(B0, B1, t1, 0), {u0, 0.5f}, {u0, 0.65f}, {u1, 0.65f}, {u1, 0.5f}, {dn.x, 0, dn.z});
                    const Vector3 along = {(pts[i + 1].x - pts[i].x) / len, 0, (pts[i + 1].z - pts[i].z) / len};
                    if (run > 0 || i == 0) mb.quad(P(A0, A1, t0, 0), P(A0, A1, t0, h), P(B0, B1, t0, h), P(B0, B1, t0, 0), {0, 0}, {0, 0.15f}, {0.2f, 0.15f}, {0.2f, 0}, {-along.x, 0, -along.z});
                    if (k < steps || i + 2 == n) mb.quad(P(A0, A1, t1, 0), P(A0, A1, t1, h), P(B0, B1, t1, h), P(B0, B1, t1, 0), {0, 0}, {0, 0.15f}, {0.2f, 0.15f}, {0.2f, 0}, along);
                    made++; run = -1;
                }
            }
        }
    return made;
}

// шаг 5.66: полоса асфальта вдоль бортового камня - под песок и листья у бордюра. Лежит поверх дороги с теми же координатами
// текстуры (uvS - как у дороги), поэтому сама не видна; в прозрачности вершин записано расстояние до камня: 0 у камня,
// 1 - в width метрах от него. Шейдер по этому числу насыпает песок и сгребает листья. Полоса рвётся там же, где камень
// (перекрёстки, съезды), и у разрывов сходит на нет на двух метрах. outer - от оси дороги до камня
inline int emitBand(MeshBuilder& mb, const std::vector<V2>& pts, float outer, float width, const Index& ix, int self, float pad, float uvS, float kerbMid) {
    int made = 0;
    const size_t n = pts.size();
    if (n < 2) return 0;
    std::vector<V2> nr(n);
    for (size_t i = 0; i < n; i++) {
        V2 d0 = {0, 0}, d1 = {0, 0};
        if (i > 0) { const float l = std::hypot(pts[i].x - pts[i - 1].x, pts[i].z - pts[i - 1].z); if (l > 1e-4f) d0 = {(pts[i].x - pts[i - 1].x) / l, (pts[i].z - pts[i - 1].z) / l}; }
        if (i + 1 < n) { const float l = std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].z - pts[i].z); if (l > 1e-4f) d1 = {(pts[i + 1].x - pts[i].x) / l, (pts[i + 1].z - pts[i].z) / l}; }
        if (d0.x == 0 && d0.z == 0) d0 = d1;
        if (d1.x == 0 && d1.z == 0) d1 = d0;
        V2 m = {-(d0.z + d1.z) * 0.5f, (d0.x + d1.x) * 0.5f};
        const float ml = std::hypot(m.x, m.z), c = std::max(ml, 0.5f);
        nr[i] = ml > 1e-4f ? V2{m.x / ml / c, m.z / ml / c} : V2{-d0.z, d0.x};
    }
    const Vector3 UPV = {0, 1, 0};
    auto quadA = [&](Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, float a0, float a1, float a2, float a3) {     // обход - нормалью вверх
        auto T = [&](Vector3 v) { return Vector2{v.x / uvS, v.z / uvS}; };
        auto C = [&](float a) { return Color{mb.color.r, mb.color.g, mb.color.b, (unsigned char)(std::clamp(a, 0.0f, 1.0f) * 255.0f)}; };
        const float cy = (p1.z - p0.z) * (p2.x - p0.x) - (p1.x - p0.x) * (p2.z - p0.z);
        if (cy >= 0) mb.quadN(p0, p1, p2, p3, T(p0), T(p1), T(p2), T(p3), UPV, UPV, UPV, UPV, C(a0), C(a1), C(a2), C(a3));
        else mb.quadN(p0, p3, p2, p1, T(p0), T(p3), T(p2), T(p1), UPV, UPV, UPV, UPV, C(a0), C(a3), C(a2), C(a1));
    };
    for (int sg = -1; sg <= 1; sg += 2)
        for (size_t i = 0; i + 1 < n; i++) {
            const float len = std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].z - pts[i].z);
            if (len < 0.05f) continue;
            auto off = [&](size_t k, float d) { return V2{pts[k].x + nr[k].x * sg * d, pts[k].z + nr[k].z * sg * d}; };
            const V2 A0 = off(i, outer - width), A1 = off(i + 1, outer - width), B0 = off(i, outer), B1 = off(i + 1, outer), M0 = off(i, kerbMid), M1 = off(i + 1, kerbMid);
            const int steps = std::max(1, (int)std::ceil(len / 0.8f));
            int run = -1;
            for (int k = 0; k <= steps; k++) {
                bool free = false;
                if (k < steps) { const float t = (k + 0.5f) / steps; free = !ix.hit(V2{M0.x + (M1.x - M0.x) * t, M0.z + (M1.z - M0.z) * t}, self, pad); }
                if (free && run < 0) run = k;
                if (!free && run >= 0) {
                    const float t0 = (float)run / steps, t1 = (float)k / steps, rl = (t1 - t0) * len;
                    const bool tapA = run > 0 || i == 0, tapB = k < steps || i + 2 == n;          // у разрыва камня песок сходит на нет
                    const float tp = std::min(2.0f, rl * 0.5f) / len;
                    auto P = [&](const V2& a, const V2& b, float t) { return Vector3{a.x + (b.x - a.x) * t, 0, a.z + (b.z - a.z) * t}; };
                    float ta = t0, tb = t1;
                    if (tapA) { quadA(P(A0, A1, t0), P(B0, B1, t0), P(B0, B1, t0 + tp), P(A0, A1, t0 + tp), 1, 1, 0, 1); ta = t0 + tp; made++; }
                    if (tapB) { quadA(P(A0, A1, t1 - tp), P(B0, B1, t1 - tp), P(B0, B1, t1), P(A0, A1, t1), 1, 0, 1, 1); tb = t1 - tp; made++; }
                    if (tb - ta > 1e-4f) { quadA(P(A0, A1, ta), P(B0, B1, ta), P(B0, B1, tb), P(A0, A1, tb), 1, 0, 0, 1); made++; }
                    run = -1;
                }
            }
        }
    return made;
}

}  // namespace curb
