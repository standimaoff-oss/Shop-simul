// ShopSim - шаг 5.57: камни. Валун - икосфера, смятая шумом и срезанная несколькими плоскостями (сколы); грани плоские.
// Материал M_ROCK: снимок скалы (assets/textures/rock_boulder.jpg), рельеф по рисунку текстуры усилен в шейдере (pomSel 9).
// Большие валуны стоят в горах Швейцарии - в лесу и на склонах, далеко от домов и дорог; мелкие камни лежат в городе у деревьев.
#pragma once
#include "geo.h"
#include <cmath>
#include <vector>

namespace rock {

inline float hash3(float x, float y, float z, unsigned seed) {
    return std::sin(x * 2.31f + y * 1.73f + z * 2.97f + seed * 0.613f) * std::sin(x * -1.37f + y * 2.59f + z * 1.11f + seed * 1.271f + 1.9f);
}

// (cx, cy, cz) - точка на земле под серединой камня; r - средний радиус; flat - насколько камень приплюснут (0,5..0,9)
inline void boulder(MeshBuilder& mb, float cx, float cy, float cz, float r, unsigned seed, Color tint, float flat = 0.7f, int detail = 2) {
    static std::vector<Vector3> V[3]; static std::vector<int> T[3];
    detail = detail < 1 ? 1 : detail > 2 ? 2 : detail;
    if (V[1].empty()) {                       // икосфера: 20 граней, каждая делится на 4 (один или два раза)
        const float t = 1.618034f;
        std::vector<Vector3> v = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
        std::vector<int> f = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
        for (Vector3& p : v) p = Vector3Normalize(p);
        for (int lv = 1; lv <= 2; lv++) {
            std::vector<int> nf;
            for (size_t i = 0; i + 2 < f.size(); i += 3) {
                const int a = f[i], b = f[i + 1], c = f[i + 2];
                auto mid = [&](int p, int q) { v.push_back(Vector3Normalize(Vector3Add(v[p], v[q]))); return (int)v.size() - 1; };
                const int ab = mid(a, b), bc = mid(b, c), ca = mid(c, a);
                const int add[12] = {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca};
                nf.insert(nf.end(), add, add + 12);
            }
            f = nf; V[lv] = v; T[lv] = f;
        }
    }
    const std::vector<Vector3>& src = V[detail]; const std::vector<int>& tri = T[detail];
    // сколы: 5 плоскостей со случайными направлениями
    Vector3 pl[7]; float off[7];
    for (int k = 0; k < 7; k++) {
        const float a = hash3((float)k, 1.3f, 0.7f, seed) * 6.2832f, b = hash3(0.4f, (float)k, 2.1f, seed * 3u + 7u) * 0.9f;
        pl[k] = Vector3Normalize({std::cos(a) * std::cos(b), std::sin(b) * 0.8f + 0.25f, std::sin(a) * std::cos(b)});
        off[k] = 0.50f + 0.28f * (0.5f + 0.5f * hash3(2.2f, 0.9f, (float)k, seed * 5u + 3u));
    }
    const float sx = 1.0f + 0.28f * hash3(1, 2, 3, seed), sz = 1.0f + 0.28f * hash3(3, 1, 2, seed + 11u);
    std::vector<Vector3> p(src.size());
    for (size_t i = 0; i < src.size(); i++) {
        Vector3 d = src[i];
        float k = 1.12f + 0.26f * hash3(d.x * 1.4f, d.y * 1.4f, d.z * 1.4f, seed) + 0.10f * hash3(d.x * 3.7f, d.y * 3.7f, d.z * 3.7f, seed + 31u)
                  + 0.045f * hash3(d.x * 8.3f, d.y * 8.3f, d.z * 8.3f, seed + 77u);
        Vector3 q = Vector3Scale(d, k);
        for (int c = 0; c < 7; c++) { const float h = Vector3DotProduct(q, pl[c]); if (h > off[c]) q = Vector3Subtract(q, Vector3Scale(pl[c], h - off[c])); }
        q.x *= sx; q.z *= sz; q.y *= flat;
        if (q.y < -0.42f * flat) q.y = -0.42f * flat;                    // низ в земле: дальше грани не нужны
        p[i] = {cx + q.x * r, cy + (q.y + 0.30f * flat) * r, cz + q.z * r};
    }
    mb.set(L_3D, M_ROCK, tint);
    const float uvS = 1.0f / (r > 0.8f ? 2.4f : 0.9f);
    for (size_t i = 0; i + 2 < tri.size(); i += 3) {
        const Vector3 a = p[tri[i]], b = p[tri[i + 1]], c = p[tri[i + 2]];
        Vector3 n = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
        const float l = Vector3Length(n);
        if (l < 1e-9f) continue;
        n = Vector3Scale(n, 1.0f / l);
        const Vector3 ctr = {(a.x + b.x + c.x) / 3 - cx, (a.y + b.y + c.y) / 3 - cy, (a.z + b.z + c.z) / 3 - cz};
        if (Vector3DotProduct(n, ctr) < 0) n = Vector3Negate(n);
        if (n.y < -0.75f) continue;                                    // дно
        // текстура кладётся по той оси, вдоль которой смотрит грань (без растяжек на боках)
        const float ax = std::fabs(n.x), ay = std::fabs(n.y), az = std::fabs(n.z);
        auto uv = [&](Vector3 q) { return ay >= ax && ay >= az ? Vector2{q.x * uvS, q.z * uvS} : (ax >= az ? Vector2{q.z * uvS, -q.y * uvS} : Vector2{q.x * uvS, -q.y * uvS}); };
        mb.tri(a, b, c, uv(a), uv(b), uv(c), n);
    }
}

}
