// ShopSim, шаг 5.13: карта снега (см. snow.h)
#include "snow.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace snow {
namespace {

// шаг 5.34: карт снега несколько - Самара, Берлин, Пекин. У каждой свой прямоугольник, клетка и текстура;
// M - карта, с которой сейчас работают функции, gView - карта, которую показывает шейдер (где камера).
struct Dig { float x, z, r, tx, tz; float at = 0; };
struct DRect { int x0, y0, x1, y1; };
struct Map {
    int W = 0, H = 0;
    float X0 = 0, Z0 = 0, CELL = 0.5f;
    std::vector<unsigned char> px;      // четыре байта на клетку: сколько снега ложится (0..2 -> 0..255), расстояние до середины полосы (колеи),
                                        // насколько дорога накатана, что со снегом сделали (128 - ничего, меньше - расчищено, больше - куча)
    Texture2D gTex = {};
    Texture2D hTex = {};                // шаг 5.54: высота земли (R32F), если карта лежит на склоне
    bool gReady = false;
    std::vector<DRect> gDirty;
    std::vector<unsigned char> gRowUsed;
    float gRefill = 0; int gRefillRow = 0, gRefillInc = 0;
    std::vector<Dig> gDigs;
    std::vector<unsigned char> keep;    // шаг 5.34: проходы от дверей к улице - сюда отвал вал не нагребает
};
const int NMAP = 4;
Map gMaps[NMAP];
Map* M = &gMaps[0];
int gView = 0, gCount = 1;
std::vector<unsigned char> gTmp;
float gRefillTotal = 0;                 // сколько всего намело с начала игры (в единицах карты)
inline bool mapReady(const Map& m) { return m.gReady; }
inline Texture2D mapTex(const Map& m) { return m.gTex; }
inline float mapCell(const Map& m) { return m.CELL; }
inline void mapRect(const Map& m, float out[4]) { out[0] = m.X0; out[1] = m.Z0; out[2] = 1.0f / (m.W * m.CELL); out[3] = 1.0f / (m.H * m.CELL); }
inline std::vector<Dig>& mapDigs(Map& m) { return m.gDigs; }
// на время вызова работаем с картой, в которую попадает точка; потом возвращаем ту, что была
struct Use {
    Map* prev; bool ok = false;
    Use(float x, float z) : prev(M) {
        for (int k = 0; k < gCount; k++) {
            Map& m = gMaps[k];
            if (m.gReady && x >= m.X0 && z >= m.Z0 && x < m.X0 + m.W * m.CELL && z < m.Z0 + m.H * m.CELL) { M = &m; ok = true; return; }
        }
    }
    ~Use() { M = prev; }
};

#define W (M->W)
#define H (M->H)
#define X0 (M->X0)
#define Z0 (M->Z0)
#define CELL (M->CELL)
#define px (M->px)
#define gTex (M->gTex)
#define gReady (M->gReady)
#define gDirty (M->gDirty)
#define gRowUsed (M->gRowUsed)
#define gRefill (M->gRefill)
#define gRefillRow (M->gRefillRow)
#define gRefillInc (M->gRefillInc)
#define gDigs (M->gDigs)

inline float hash2(int x, int z) {
    unsigned n = (unsigned)x * 374761393u + (unsigned)z * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return ((n ^ (n >> 16)) & 0xFFFFFF) / 16777216.0f;
}
float vnoise(float x, float z) {
    float fx = std::floor(x), fz = std::floor(z);
    int ix = (int)fx, iz = (int)fz;
    float tx = x - fx, tz = z - fz;
    tx = tx * tx * (3 - 2 * tx); tz = tz * tz * (3 - 2 * tz);
    float a = hash2(ix, iz), b = hash2(ix + 1, iz), c = hash2(ix, iz + 1), d = hash2(ix + 1, iz + 1);
    return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * tz;
}
inline int cx(float x) { return (int)std::floor((x - X0) / CELL); }
inline int cz(float z) { return (int)std::floor((z - Z0) / CELL); }
inline float wx(int i) { return X0 + (i + 0.5f) * CELL; }
inline float wz(int j) { return Z0 + (j + 0.5f) * CELL; }

void dirty(int x0, int y0, int x1, int y1) {
    x0 = std::max(0, x0); y0 = std::max(0, y0); x1 = std::min(W - 1, x1); y1 = std::min(H - 1, y1);
    if (x1 < x0 || y1 < y0) return;
    for (int y = y0; y <= y1; y++) gRowUsed[y] = 1;
    for (DRect& d : gDirty) {
        if (x0 <= d.x1 + 8 && x1 >= d.x0 - 8 && y0 <= d.y1 + 8 && y1 >= d.y0 - 8) {
            d.x0 = std::min(d.x0, x0); d.y0 = std::min(d.y0, y0); d.x1 = std::max(d.x1, x1); d.y1 = std::max(d.y1, y1);
            return;
        }
    }
    if (gDirty.size() < 48) gDirty.push_back({x0, y0, x1, y1});
    else { DRect& d = gDirty[0]; d.x0 = std::min(d.x0, x0); d.y0 = std::min(d.y0, y0); d.x1 = std::max(d.x1, x1); d.y1 = std::max(d.y1, y1); }
}

float gAlongT = 0;      // шаг 5.34: где на отрезке лежит основание перпендикуляра (0 и 1 - клетка за концом отрезка)
// все клетки ближе half к ломаной: fn(номер клетки, расстояние до оси, путь вдоль ломаной)
template <class F> void alongLine(const std::vector<V2>& p, float half, F fn) {
    float run = 0;
    for (size_t i = 0; i + 1 < p.size(); i++) {
        V2 a = p[i], b = p[i + 1];
        float sl = std::hypot(b.x - a.x, b.z - a.z);
        int x0 = std::max(0, cx(std::min(a.x, b.x) - half)), x1 = std::min(W - 1, cx(std::max(a.x, b.x) + half));
        int z0 = std::max(0, cz(std::min(a.z, b.z) - half)), z1 = std::min(H - 1, cz(std::max(a.z, b.z) + half));
        for (int j = z0; j <= z1; j++)
            for (int k = x0; k <= x1; k++) {
                float t;
                float d = distPointSeg(wx(k), wz(j), a, b, &t);
                if (d <= half) { gAlongT = t; fn(j * W + k, d, run + t * sl); }
            }
        run += sl;
    }
}

inline float bump(float x) { x = std::clamp(x, -1.0f, 1.0f); float k = 1 - x * x; return k * k; }

}  // namespace

bool ready() { return mapReady(gMaps[gView]); }
Texture2D tex() { return mapTex(gMaps[gView]); }
Texture2D hgtTex() { return gMaps[gView].hTex; }
float cell() { return mapCell(gMaps[gView]); }
void rect(float out[4]) { mapRect(gMaps[gView], out); }
void select(float x, float z) {
    Use u(x, z);
    if (u.ok) gView = (int)(M - gMaps);
}
bool covered(float x, float z) { Use u(x, z); return u.ok; }

void init(const City& city, float cellSize) {
    M = &gMaps[0];
    CELL = cellSize;
    float mx = std::max(std::fabs(city.px0), std::fabs(city.px1)) + 28.0f, mz = std::max(std::fabs(city.pz0), std::fabs(city.pz1)) + 28.0f;
    W = ((int)std::ceil(2 * mx / CELL) + 3) & ~3; H = ((int)std::ceil(2 * mz / CELL) + 3) & ~3;
    X0 = -W * CELL * 0.5f; Z0 = -H * CELL * 0.5f;
    std::vector<float> B((size_t)W * H);
    // 1. целина: где глубже, где мельче, местами длинные намёты поперёк ветра
    for (int j = 0; j < H; j++) {
        float z = wz(j);
        for (int i = 0; i < W; i++) {
            float x = wx(i);
            float n1 = vnoise(x * 0.045f, z * 0.045f), n2 = vnoise(x * 0.19f + 7, z * 0.19f + 3), n3 = vnoise(x * 0.62f + 31, z * 0.62f + 17);
            float rg = 1.0f - std::fabs(2.0f * vnoise(x * 0.085f + z * 0.03f + 50, z * 0.26f - x * 0.05f + 20) - 1.0f);
            B[(size_t)j * W + i] = 0.74f + 0.40f * n1 + 0.24f * (n2 - 0.5f) + 0.12f * (n3 - 0.5f) + 0.42f * rg * rg * rg * (0.3f + n1);
        }
    }
    auto noiseAt = [&](int idx, float f, float o) { int i = idx % W, j = idx / W; return vnoise(wx(i) * f + o, wz(j) * f + o * 0.7f); };
    // 2. стоянки: снег примят машинами
    for (const ParkRow& r : city.parkRows) {
        float len = r.n * r.bw;
        V2 c[4] = {r.o, {r.o.x + r.along.x * len, r.o.z + r.along.z * len},
                   {r.o.x + r.along.x * len + r.deep.x * r.bd, r.o.z + r.along.z * len + r.deep.z * r.bd}, {r.o.x + r.deep.x * r.bd, r.o.z + r.deep.z * r.bd}};
        float ax = 1e9f, az = 1e9f, bx = -1e9f, bz = -1e9f;
        for (V2 q : c) { ax = std::min(ax, q.x); az = std::min(az, q.z); bx = std::max(bx, q.x); bz = std::max(bz, q.z); }
        for (int j = std::max(0, cz(az)); j <= std::min(H - 1, cz(bz)); j++)
            for (int i = std::max(0, cx(ax)); i <= std::min(W - 1, cx(bx)); i++) {
                float dx = wx(i) - r.o.x, dz = wz(j) - r.o.z;
                float u = dx * r.along.x + dz * r.along.z, v = dx * r.deep.x + dz * r.deep.z;
                if (u < -0.3f || u > len + 0.3f || v < -0.3f || v > r.bd + 0.3f) continue;
                float& b = B[(size_t)j * W + i];
                b = std::min(b, 0.46f + 0.14f * hash2(i / 3, j / 3));
            }
    }
    // 3. валы по краям: у улиц их нагребает отвал, у дворовых проездов и дорожек - дворник
    for (const Road& r : city.roads) {
        if (r.pts.size() < 2 || r.cls == 10 || r.dirt) continue;
        float hw = r.w * 0.5f;
        if (r.cls <= 3) {
            float hb = r.cls <= 2 ? 1.30f : 1.05f, mid = hw + 0.25f;
            alongLine(r.pts, mid + 1.0f, [&](int idx, float d, float) {
                float k = bump((d - mid) / 1.0f);
                if (k <= 0) return;
                float v = 0.30f + hb * k * (0.45f + 0.85f * noiseAt(idx, 0.33f, 11) + 0.40f * noiseAt(idx, 1.3f, 5));
                B[idx] = std::max(B[idx], v);
            });
        } else if (r.cls == 4) {
            float mid = hw + 0.35f;
            alongLine(r.pts, mid + 0.8f, [&](int idx, float d, float) {
                float k = bump((d - mid) / 0.8f);
                if (k > 0) B[idx] = std::max(B[idx], 0.35f + 1.05f * k * (0.35f + 0.9f * noiseAt(idx, 0.4f, 23) + 0.3f * noiseAt(idx, 1.4f, 3)));
            });
        } else if (r.cls == 5 || r.cls == 6) {
            float mid = hw + 0.3f;
            alongLine(r.pts, mid + 0.6f, [&](int idx, float d, float) {
                float k = bump((d - mid) / 0.6f);
                if (k > 0) B[idx] = std::max(B[idx], B[idx] * (1 - k) + k * (1.0f + 0.8f * noiseAt(idx, 0.5f, 41)));
            });
        }
    }
    // 4. тротуары и дорожки утоптаны, дворовые проезды накатаны, проезжая часть - тонкий плотный слой
    for (const Road& r : city.roads) {
        if (r.pts.size() < 2 || r.cls == 10) continue;
        float hw = r.w * 0.5f;
        if (r.cls >= 5 && r.cls <= 8) {
            float base = r.cls == 7 ? 0.34f : 0.25f;
            alongLine(r.pts, hw, [&](int idx, float d, float) {
                float q = d / std::max(hw, 0.3f);
                B[idx] = std::min(B[idx], base + 0.12f * q * q);
            });
        } else if (r.cls <= 2 && !r.dirt) {         // тротуары вдоль улицы
            float sw = r.cls <= 1 ? 2.8f : 2.2f, mid = hw + 0.25f + sw * 0.5f + 0.35f, hs = sw * 0.5f - 0.3f;
            alongLine(r.pts, mid + hs, [&](int idx, float d, float) {
                float q = std::fabs(d - mid) / hs;
                if (q <= 1) B[idx] = std::min(B[idx], 0.25f + 0.13f * q * q);
            });
        }
    }
    for (const Road& r : city.roads) {
        if (r.pts.size() < 2 || r.cls != 4) continue;
        float hw = r.w * 0.5f - 0.1f;
        alongLine(r.pts, hw, [&](int idx, float d, float) {
            float rut = r.w >= 3.2f ? bump((d - 0.78f) / 0.45f) : 0.0f;
            B[idx] = std::min(B[idx], (r.dirt ? 0.42f : 0.36f) - 0.07f * rut);
        });
    }
    for (const Road& r : city.roads) {
        if (r.pts.size() < 2 || r.cls > 3) continue;
        float hw = r.w * 0.5f - 0.15f;
        float base = r.dirt ? 0.34f : 0.20f;
        alongLine(r.pts, hw, [&](int idx, float, float) { B[idx] = std::min(B[idx], base); });
    }
    // 5. у входов в помещения снег расчищен
    for (const Premise& p : city.premises) {
        float qx = p.door.x + p.n.x * 1.3f, qz = p.door.z + p.n.z * 1.3f, R = 2.2f;
        for (int j = std::max(0, cz(qz - R)); j <= std::min(H - 1, cz(qz + R)); j++)
            for (int i = std::max(0, cx(qx - R)); i <= std::min(W - 1, cx(qx + R)); i++) {
                float d = std::hypot(wx(i) - qx, wz(j) - qz);
                if (d < R) { float& b = B[(size_t)j * W + i]; b = std::min(b, 0.24f + (b - 0.24f) * (1 - bump(d / R))); }
            }
        if (M->keep.size() != (size_t)W * H) M->keep.assign((size_t)W * H, 0);
        // шаг 5.34: от двери к улице в отвале прокопан проход (иначе у входа стоял вал выше пояса)
        for (float t = 1.0f; t < 17.0f; t += CELL * 0.6f) {
            float ax = p.door.x + p.n.x * t, az = p.door.z + p.n.z * t, R2 = 1.7f;
            for (int j = std::max(0, cz(az - R2)); j <= std::min(H - 1, cz(az + R2)); j++)
                for (int i = std::max(0, cx(ax - R2)); i <= std::min(W - 1, cx(ax + R2)); i++) {
                    float d = std::hypot(wx(i) - ax, wz(j) - az);
                    if (d < R2) { float& b = B[(size_t)j * W + i]; if (b > 0.26f) b = std::min(b, 0.24f + (b - 0.24f) * (1 - bump(d / R2))); if (d < 1.4f) M->keep[(size_t)j * W + i] = 1; }
                }
        }
    }
    // сглаживание: дважды усредняем по соседям
    {
        std::vector<float> T(B.size());
        for (int pass = 0; pass < 2; pass++) {
            for (int j = 0; j < H; j++)
                for (int i = 0; i < W; i++) {
                    int i0 = std::max(0, i - 1), i1 = std::min(W - 1, i + 1);
                    T[(size_t)j * W + i] = (B[(size_t)j * W + i0] + 2 * B[(size_t)j * W + i] + B[(size_t)j * W + i1]) * 0.25f;
                }
            for (int j = 0; j < H; j++) {
                int j0 = std::max(0, j - 1), j1 = std::min(H - 1, j + 1);
                for (int i = 0; i < W; i++) B[(size_t)j * W + i] = (T[(size_t)j0 * W + i] + 2 * T[(size_t)j * W + i] + T[(size_t)j1 * W + i]) * 0.25f;
            }
            break;
        }
    }
    // шаг 5.35: на реке снега нет (мосты - как улицы)
    if (!city.rivers.empty())
        for (int j = std::max(0, cz(city.rvz0)); j <= std::min(H - 1, cz(city.rvz1)); j++)
            for (int i = std::max(0, cx(city.rvx0)); i <= std::min(W - 1, cx(city.rvx1)); i++)
                if (city.onRiver(wx(i), wz(j)) && !city.onBridge(wx(i), wz(j))) B[(size_t)j * W + i] = 0.0f;
    // 6. дома: внутри снега нет, у стен намёты
    for (const Building& b : city.buildings) {
        if (b.poly.rings.empty()) continue;
        const float MRG = 2.8f;
        for (int j = std::max(0, cz(b.minz - MRG)); j <= std::min(H - 1, cz(b.maxz + MRG)); j++)
            for (int i = std::max(0, cx(b.minx - MRG)); i <= std::min(W - 1, cx(b.maxx + MRG)); i++) {
                float x = wx(i), z = wz(j);
                float d = 1e9f;
                for (const auto& ring : b.poly.rings)
                    for (size_t k = 0, n = ring.size(); k < n; k++) d = std::min(d, distPointSeg(x, z, ring[k], ring[(k + 1) % n]));
                float& v = B[(size_t)j * W + i];
                if (d < CELL * 0.72f + 0.05f || pointInPoly(b.poly, x, z)) { v = 0; continue; }
                if (d > MRG) continue;
                if (v > 0.62f) v += 0.55f * bump((d - 1.35f) / 1.25f) * vnoise(x * 0.27f + 90, z * 0.27f + 60);
            }
    }
    px.assign((size_t)W * H * 4, 0);
    for (size_t i = 0; i < B.size(); i++) { px[i * 4] = (unsigned char)std::clamp(B[i] * 127.5f, 0.0f, 255.0f); px[i * 4 + 3] = 128; }
    // 7. колеи: на проезжей части запоминаем расстояние до середины ближайшей полосы и насколько улица накатана
    for (int pass = 0; pass < 2; pass++)
        for (const Road& r : city.roads) {
            if (r.pts.size() < 2 || r.dirt) continue;
            if (pass == 0 ? r.cls != 4 : r.cls > 3) continue;
            if (r.cls == 4 && r.w < 3.0f) continue;
            float hw = r.w * 0.5f - 0.1f;
            int nl = r.cls == 4 ? 1 : r.oneway ? std::max(1, r.lanes) : std::max(1, r.lanes / 2);
            bool sym = r.cls == 4 || r.oneway;
            float lw = sym ? r.w / nl : r.w / (2 * nl);
            unsigned char wear = (unsigned char)(r.cls <= 1 ? 255 : r.cls == 2 ? 225 : r.cls == 3 ? 170 : 120);
            alongLine(r.pts, hw, [&](int idx, float d, float) {
                float best = 1e9f;
                for (int k = 0; k < nl; k++) best = std::min(best, std::fabs(d - std::fabs(sym ? (k + 0.5f - nl * 0.5f) * lw : (k + 0.5f) * lw)));
                if (px[(size_t)idx * 4] == 0) return;
                px[(size_t)idx * 4 + 1] = (unsigned char)std::min(255.0f, best * 127.5f);
                px[(size_t)idx * 4 + 2] = wear;
            });
        }
    gRowUsed.assign(H, 0);
    gDirty.clear(); gDigs.clear();
    if (gTex.id) UnloadTexture(gTex);
    Image im = {};
    im.data = px.data(); im.width = W; im.height = H; im.mipmaps = 1; im.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    gTex = LoadTextureFromImage(im);
    SetTextureFilter(gTex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(gTex, TEXTURE_WRAP_CLAMP);
    gReady = gTex.id != 0;
}

static void resetOne() {
    if (!gReady) return;
    bool any = false;
    for (int j = 0; j < H; j++) {
        if (!gRowUsed[j]) continue;
        for (int i = 0; i < W; i++) px[((size_t)j * W + i) * 4 + 3] = 128;
        gRowUsed[j] = 0; any = true;
    }
    gDirty.clear(); gDigs.clear();
    if (any) UpdateTexture(gTex, px.data());
}

void resetDyn() { Map* keep = M; for (int k = 0; k < gCount; k++) { M = &gMaps[k]; resetOne(); } M = keep; }

static void flushOne() {
    if (!gReady) return;
    for (const DRect& d : gDirty) {
        int w = d.x1 - d.x0 + 1, h = d.y1 - d.y0 + 1;
        if (w == W) { UpdateTextureRec(gTex, {0, (float)d.y0, (float)W, (float)h}, px.data() + (size_t)d.y0 * W * 4); continue; }
        gTmp.resize((size_t)w * h * 4);
        for (int y = 0; y < h; y++) std::memcpy(gTmp.data() + (size_t)y * w * 4, px.data() + ((size_t)(d.y0 + y) * W + d.x0) * 4, (size_t)w * 4);
        UpdateTextureRec(gTex, {(float)d.x0, (float)d.y0, (float)w, (float)h}, gTmp.data());
    }
    gDirty.clear();
}

void flush() { Map* keep = M; for (int k = 0; k < gCount; k++) { M = &gMaps[k]; flushOne(); } M = keep; }

static void updateOne(float add) {
    if (!gReady) return;
    gRefill += add;
    const int STEP = 48;
    if (gRefillRow == 0) {
        gRefillInc = (int)gRefill;
        gRefill -= gRefillInc;
    }
    if (gRefillInc > 0) {
        int y1 = std::min(H, gRefillRow + STEP);
        int d0 = -1, d1 = -1;
        for (int j = gRefillRow; j < y1; j++) {
            if (!gRowUsed[j]) continue;
            bool left = false, ch = false;
            unsigned char* p = px.data() + (size_t)j * W * 4 + 3;
            for (int i = 0; i < W; i++, p += 4) {
                if (*p < 128) { *p = (unsigned char)std::min(128, *p + gRefillInc); ch = true; }
                if (*p != 128) left = true;
            }
            if (!left) gRowUsed[j] = 0;
            if (ch) { if (d0 < 0) d0 = j; d1 = j; }
        }
        if (d0 >= 0) {
            bool used = gRowUsed[d0];
            gDirty.push_back({0, d0, W - 1, d1});
            (void)used;
        }
    }
    gRefillRow += STEP;
    if (gRefillRow >= H) gRefillRow = 0;
}

void update(float gameMin, float snowfall, float cover) {
    float add = 0;
    if (snowfall > 0.04f) add += gameMin * snowfall * (128.0f / 260.0f);          // расчищенное до земли заметает за несколько часов снегопада
    if (cover > 0.1f) add += gameMin * 0.085f;                                    // и без снегопада - за сутки: переметает ветром, накатывают колёса
    gRefillTotal += add;
    Map* keep = M;
    for (int k = 0; k < gCount; k++) { M = &gMaps[k]; updateOne(add); }
    M = keep;
}

void plowStrip(float pxw, float pzw, float fx, float fz, float back, float fwd, float left, float right, bool bank) {
    Use u(pxw, pzw);
    if (!u.ok) return;
    float rx = -fz, rz = fx;                // вправо по ходу
    float R = std::max(back, fwd) + std::max(left, right) + 1.6f;
    int x0 = cx(pxw - R), x1 = cx(pxw + R), z0 = cz(pzw - R), z1 = cz(pzw + R);
    x0 = std::max(0, x0); z0 = std::max(0, z0); x1 = std::min(W - 1, x1); z1 = std::min(H - 1, z1);
    for (int j = z0; j <= z1; j++)
        for (int i = x0; i <= x1; i++) {
            float dx = wx(i) - pxw, dz = wz(j) - pzw;
            float al = dx * fx + dz * fz, lt = dx * rx + dz * rz;
            if (al < -back || al > fwd) continue;
            unsigned char& d = px[((size_t)j * W + i) * 4 + 3];
            if (lt >= -left && lt <= right - 0.25f) { if (d > 30) d = 30; }
            else if (bank && lt > right - 0.25f && lt < right + 1.15f && !(M->keep.size() && M->keep[(size_t)j * W + i])) {
                int v = 128 + (int)(40.0f * bump((lt - right - 0.45f) / 0.7f) * (0.55f + 0.9f * vnoise(wx(i) * 0.83f + 7.0f, wz(j) * 0.83f + 3.0f)));
                if (v > d) d = (unsigned char)v;
            }
        }
    dirty(x0, z0, x1, z1);
}

void plowLine(V2 a, V2 b, float w, bool bank) {
    Use u(a.x, a.z);
    if (!u.ok) return;
    float hw = w * 0.5f, half = hw + 1.2f;
    int x0 = std::max(0, cx(std::min(a.x, b.x) - half)), x1 = std::min(W - 1, cx(std::max(a.x, b.x) + half));
    int z0 = std::max(0, cz(std::min(a.z, b.z) - half)), z1 = std::min(H - 1, cz(std::max(a.z, b.z) + half));
    for (int j = z0; j <= z1; j++)
        for (int i = x0; i <= x1; i++) {
            float t;
            float d = distPointSeg(wx(i), wz(j), a, b, &t);
            unsigned char& v = px[((size_t)j * W + i) * 4 + 3];
            if (d <= hw - 0.25f) { if (v > 30) v = 30; }
            else if (bank && d < hw + 1.15f && t > 0.0f && t < 1.0f && !(M->keep.size() && M->keep[(size_t)j * W + i])) {
                int nv = 128 + (int)(40.0f * bump((d - hw - 0.45f) / 0.7f) * (0.55f + 0.9f * vnoise(wx(i) * 0.83f + 7.0f, wz(j) * 0.83f + 3.0f)));
                if (nv > v) v = (unsigned char)nv;
            }
        }
    dirty(x0, z0, x1, z1);
}

static float heightOf(size_t idx, float cover) {
    float base = px[idx * 4] / 127.5f, dyn = px[idx * 4 + 3] / 255.0f;
    return DEPTH * cover * base * std::min(dyn * 2.0f, 1.0f) + PILE * std::min(1.0f, cover * 2.5f) * std::max(dyn * 2.0f - 1.0f, 0.0f);
}

float depthAt(float x, float z, float cover) {
    Use u(x, z);
    if (!u.ok) return 0;
    int i = cx(x), j = cz(z);
    if (i < 0 || j < 0 || i >= W || j >= H) return 0;
    return heightOf((size_t)j * W + i, cover);
}

bool press(float x, float z, float yaw, float halfW, float len, float maxH, float cover) {
    Use u(x, z);
    if (!u.ok || cover < 0.04f) return false;
    const float fx = std::sin(yaw), fz = std::cos(yaw), R = len * 0.5f + halfW + CELL;
    const int x0 = std::max(0, cx(x - R)), x1 = std::min(W - 1, cx(x + R)), z0 = std::max(0, cz(z - R)), z1 = std::min(H - 1, cz(z + R));
    bool ch = false;
    for (int j = z0; j <= z1; j++)
        for (int i = x0; i <= x1; i++) {
            const float dx = wx(i) - x, dz = wz(j) - z;
            if (std::fabs(dx * fx + dz * fz) > len * 0.5f + CELL * 0.5f || std::fabs(dx * fz - dz * fx) > halfW + CELL * 0.35f) continue;
            const size_t idx = (size_t)j * W + i;
            if (px[idx * 4] == 0 || heightOf(idx, cover) <= maxH) continue;
            const float full = DEPTH * cover * (px[idx * 4] / 127.5f);
            const int nd = (int)(255.0f * std::clamp(full > 1e-4f ? maxH / full * 0.5f : 0.5f, 0.03f, 0.5f));
            if (nd < px[idx * 4 + 3]) { px[idx * 4 + 3] = (unsigned char)nd; ch = true; }
        }
    if (ch) dirty(x0, z0, x1, z1);
    return ch;
}

static float takeRaw(float x, float z, float r, float cover) {
    float removed = 0;
    float R = r + CELL;
    int x0 = std::max(0, cx(x - R)), x1 = std::min(W - 1, cx(x + R)), z0 = std::max(0, cz(z - R)), z1 = std::min(H - 1, cz(z + R));
    for (int j = z0; j <= z1; j++)
        for (int i = x0; i <= x1; i++) {
            float d = std::hypot(wx(i) - x, wz(j) - z);
            if (d > R) continue;
            size_t idx = (size_t)j * W + i;
            if (px[idx * 4] == 0) continue;
            float before = heightOf(idx, cover);
            float k = bump(d / R * 0.8f);
            float cur = px[idx * 4 + 3];
            if (cur > 2.0f) px[idx * 4 + 3] = (unsigned char)(cur - (cur - 2.0f) * std::min(1.0f, 1.5f * k));
            removed += (before - heightOf(idx, cover)) * CELL * CELL;
        }
    dirty(x0, z0, x1, z1);
    return std::max(0.0f, removed);
}

static void putRaw(float tx, float tz, float removed) {
    int x0, x1, z0, z1;
    // убранный снег ложится кучей рядом (не внутри домов)
    float PR = 1.25f;
    x0 = std::max(0, cx(tx - PR)); x1 = std::min(W - 1, cx(tx + PR)); z0 = std::max(0, cz(tz - PR)); z1 = std::min(H - 1, cz(tz + PR));
    float add = std::min(60.0f, 26.0f + removed * 160.0f);
    for (int j = z0; j <= z1; j++)
        for (int i = x0; i <= x1; i++) {
            float d = std::hypot(wx(i) - tx, wz(j) - tz);
            size_t idx = (size_t)j * W + i;
            if (d > PR || px[idx * 4] == 0) continue;
            int cur = std::max<int>(px[idx * 4 + 3], 128);
            px[idx * 4 + 3] = (unsigned char)(cur + (235 - cur) * std::min(1.0f, add / 110.0f * bump(d / PR)));
        }
    dirty(x0, z0, x1, z1);
}

static float digRaw(float x, float z, float r, float tx, float tz, float cover) {
    float removed = takeRaw(x, z, r, cover);
    putRaw(tx, tz, removed);
    return removed;
}

// шаг 5.36: лопата в два приёма - сначала снег зачерпывается, потом бросается туда, куда смотрит игрок
float scoop(float x, float z, float r, float cover) {
    Use u(x, z);
    if (!u.ok) return 0;
    return takeRaw(x, z, r, cover);
}
void toss(float x, float z, float r, float tx, float tz, float vol) {
    Use u(x, z);
    if (!u.ok) return;
    if (gDigs.size() >= 6000) gDigs.erase(gDigs.begin(), gDigs.begin() + 1000);
    gDigs.push_back({x, z, r, tx, tz, gRefillTotal});
    putRaw(tx, tz, vol);
}

float dig(float x, float z, float r, float tx, float tz, float cover, bool record) {
    Use u(x, z);
    if (!u.ok) return 0;
    if (!record) return digRaw(x, z, r, tx, tz, cover);
    if (gDigs.size() >= 6000) gDigs.erase(gDigs.begin(), gDigs.begin() + 1000);
    gDigs.push_back({x, z, r, tx, tz, gRefillTotal});
    return digRaw(x, z, r, tx, tz, cover);
}

std::string save() {
    std::ostringstream o;
    size_t n = 0;
    for (int k = 0; k < gCount; k++) for (const Dig& d : mapDigs(gMaps[k])) n += gRefillTotal - d.at < 110.0f;                 // давно заметённое не записываем
    o << n;
    char buf[96];
    for (int k = 0; k < gCount; k++)
        for (const Dig& d : mapDigs(gMaps[k])) if (gRefillTotal - d.at < 110.0f) { snprintf(buf, sizeof(buf), " %.2f %.2f %.2f %.2f %.2f", d.x, d.z, d.r, d.tx, d.tz); o << buf; }
    return o.str();
}

void load(const std::string& text) {
    std::istringstream in(text);
    size_t n = 0;
    if (!(in >> n) || n > 6000) return;
    for (int k = 0; k < gCount; k++) mapDigs(gMaps[k]).clear();
    for (size_t i = 0; i < n; i++) {
        Dig d;
        if (!(in >> d.x >> d.z >> d.r >> d.tx >> d.tz)) break;
        d.at = gRefillTotal;
        Use u(d.x, d.z);
        if (!u.ok) continue;
        gDigs.push_back(d);
        digRaw(d.x, d.z, d.r, d.tx, d.tz, 1.0f);
    }
}

// ------------------------------------------------------------------ шаг 5.34: карта снега для квартала (Берлин, Пекин)
// То же, что у Самары, но по простому описанию: проезжая часть - тонкий накатанный слой с колеями и валами по краям,
// тротуары и площади утоптаны, на газонах целина, на воде и в домах снега нет, у стен намёты, у входов расчищено.
namespace {
// клетки внутри многоугольника с дырами (чёт-нечет по строкам)
template <class F> void fillPoly(const std::vector<std::vector<V2>>& rings, F fn) {
    float az = 1e9f, bz = -1e9f;
    for (const auto& r : rings) for (V2 q : r) { az = std::min(az, q.z); bz = std::max(bz, q.z); }
    std::vector<float> xs;
    for (int j = std::max(0, cz(az)); j <= std::min(H - 1, cz(bz)); j++) {
        float z = wz(j);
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
            int i0 = std::max(0, (int)std::ceil((xs[k] - X0) / CELL - 0.5f)), i1 = std::min(W - 1, (int)std::floor((xs[k + 1] - X0) / CELL - 0.5f));
            for (int i = i0; i <= i1; i++) fn(j * W + i);
        }
    }
}
}  // namespace

void addZone(const Zone& z) {
    if (gCount >= NMAP) return;
    Map* keep = M;
    M = &gMaps[gCount++];
    CELL = z.cell;
    W = ((int)std::ceil((z.x1 - z.x0) / CELL) + 3) & ~3; H = ((int)std::ceil((z.z1 - z.z0) / CELL) + 3) & ~3;
    X0 = z.x0; Z0 = z.z0;
    std::vector<float> B((size_t)W * H);
    std::vector<unsigned char> lock((size_t)W * H, 0);          // 1 - вода, 2 - дом
    for (int j = 0; j < H; j++) {
        float zz = wz(j);
        for (int i = 0; i < W; i++) {
            float x = wx(i);
            float n1 = vnoise(x * 0.045f, zz * 0.045f), n2 = vnoise(x * 0.19f + 7, zz * 0.19f + 3), n3 = vnoise(x * 0.62f + 31, zz * 0.62f + 17);
            float rg = 1.0f - std::fabs(2.0f * vnoise(x * 0.085f + zz * 0.03f + 50, zz * 0.26f - x * 0.05f + 20) - 1.0f);
            B[(size_t)j * W + i] = 0.74f + 0.40f * n1 + 0.24f * (n2 - 0.5f) + 0.12f * (n3 - 0.5f) + 0.42f * rg * rg * rg * (0.3f + n1);
        }
    }
    auto noiseAt = [&](int idx, float f, float o) { int i = idx % W, j = idx / W; return vnoise(wx(i) * f + o, wz(j) * f + o * 0.7f); };
    // площади и стоянки: снег утоптан, местами плотнее
    for (const auto& poly : z.flat)
        fillPoly(poly, [&](int idx) { B[idx] = std::min(B[idx], 0.27f + 0.10f * noiseAt(idx, 0.21f, 13) + 0.05f * noiseAt(idx, 0.9f, 4)); });
    // валы по краям улиц
    for (const ZRoad& r : z.roads) {
        if (r.pts.size() < 2 || r.cls > 2 || r.bridge) continue;
        float hw = r.w * 0.5f, hb = r.cls == 0 ? 1.25f : r.cls == 1 ? 1.0f : 0.6f, mid = hw + 0.45f;
        alongLine(r.pts, mid + 1.1f, [&](int idx, float d, float) {
            float k = bump((d - mid) / 1.1f);
            if (k <= 0) return;
            B[idx] = std::max(B[idx], 0.30f + hb * k * (0.40f + 0.85f * noiseAt(idx, 0.33f, 11) + 0.40f * noiseAt(idx, 1.1f, 5)));
        });
    }
    // тротуары и дорожки утоптаны; грунтовые - чуть глубже
    for (const ZRoad& r : z.roads) {
        if (r.pts.size() < 2 || r.cls < 3) continue;
        float hw = std::max(r.w * 0.5f, CELL * 0.75f), base = r.cls == 4 ? 0.38f : 0.25f;
        alongLine(r.pts, hw, [&](int idx, float d, float) { float q = d / hw; B[idx] = std::min(B[idx], base + 0.12f * q * q); });
    }
    // проезжая часть: тонкий плотный слой
    for (const ZRoad& r : z.roads) {
        if (r.pts.size() < 2 || r.cls > 2) continue;
        float hw = r.w * 0.5f - 0.1f, base = r.cls == 2 ? 0.30f : 0.20f;
        alongLine(r.pts, hw, [&](int idx, float, float) { B[idx] = std::min(B[idx], base); });
    }
    // у входов расчищено
    for (const Vector3& d : z.doors) {
        float R = d.y;
        for (int j = std::max(0, cz(d.z - R)); j <= std::min(H - 1, cz(d.z + R)); j++)
            for (int i = std::max(0, cx(d.x - R)); i <= std::min(W - 1, cx(d.x + R)); i++) {
                float q = std::hypot(wx(i) - d.x, wz(j) - d.z);
                if (q < R) { float& b = B[(size_t)j * W + i]; b = std::min(b, 0.22f + (b - 0.22f) * (1 - bump(q / R))); }
            }
    }
    {   // сглаживание
        std::vector<float> T(B.size());
        for (int j = 0; j < H; j++)
            for (int i = 0; i < W; i++) {
                int i0 = std::max(0, i - 1), i1 = std::min(W - 1, i + 1);
                T[(size_t)j * W + i] = (B[(size_t)j * W + i0] + 2 * B[(size_t)j * W + i] + B[(size_t)j * W + i1]) * 0.25f;
            }
        for (int j = 0; j < H; j++) {
            int j0 = std::max(0, j - 1), j1 = std::min(H - 1, j + 1);
            for (int i = 0; i < W; i++) B[(size_t)j * W + i] = (T[(size_t)j0 * W + i] + 2 * T[(size_t)j * W + i] + T[(size_t)j1 * W + i]) * 0.25f;
        }
    }
    // вода: снега нет (на мостах - есть)
    for (const auto& poly : z.bare) fillPoly(poly, [&](int idx) { lock[idx] = 1; });
    if (z.water)
        for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) if (z.water(wx(i), wz(j))) lock[(size_t)j * W + i] = 1;
    for (const ZRoad& r : z.roads)
        if (r.bridge && r.pts.size() >= 2) alongLine(r.pts, r.w * 0.5f, [&](int idx, float, float) { lock[idx] = 0; });
    // дома: внутри снега нет, у стен намёты
    std::vector<float> D(B.size(), 0.0f);
    for (const auto& poly : z.blds) {
        fillPoly(poly, [&](int idx) { lock[idx] = 2; });
        for (const auto& ring : poly) {
            if (ring.size() < 3) continue;
            std::vector<V2> loop = ring; loop.push_back(ring[0]);
            alongLine(loop, 2.7f, [&](int idx, float d, float) {
                if (d < CELL * 0.72f + 0.05f) { lock[idx] = 2; return; }
                D[idx] = std::max(D[idx], 0.55f * bump((d - 1.45f) / 1.25f) * noiseAt(idx, 0.27f, 90));
            });
        }
    }
    px.assign((size_t)W * H * 4, 0);
    for (size_t i = 0; i < B.size(); i++) {
        float v = lock[i] ? 0.0f : B[i] > 0.62f ? B[i] + D[i] : B[i];
        px[i * 4] = (unsigned char)std::clamp(v * 127.5f, 0.0f, 255.0f); px[i * 4 + 3] = 128;
    }
    // колеи
    for (const ZRoad& r : z.roads) {
        if (r.pts.size() < 2 || r.cls > 2 || r.w < 3.0f) continue;
        float hw = r.w * 0.5f - 0.1f;
        int nl = r.oneway ? std::max(1, r.lanes) : std::max(1, r.lanes / 2);
        bool sym = r.oneway || r.lanes < 2;
        float lw = sym ? r.w / nl : r.w / (2 * nl);
        unsigned char wear = (unsigned char)(r.cls == 0 ? 255 : r.cls == 1 ? 215 : 140);
        alongLine(r.pts, hw, [&](int idx, float d, float) {
            float best = 1e9f;
            for (int k = 0; k < nl; k++) best = std::min(best, std::fabs(d - std::fabs(sym ? (k + 0.5f - nl * 0.5f) * lw : (k + 0.5f) * lw)));
            if (px[(size_t)idx * 4] == 0) return;
            if (gAlongT <= 0.0f || gAlongT >= 1.0f) return;         // за концом отрезка колеи не закругляются петлёй
            px[(size_t)idx * 4 + 1] = (unsigned char)std::min(255.0f, best * 127.5f);
            px[(size_t)idx * 4 + 2] = wear;
        });
    }
    gRowUsed.assign(H, 0);
    gDirty.clear(); gDigs.clear();
    Image im = {};
    im.data = px.data(); im.width = W; im.height = H; im.mipmaps = 1; im.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    gTex = LoadTextureFromImage(im);
    SetTextureFilter(gTex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(gTex, TEXTURE_WRAP_CLAMP);
    gReady = gTex.id != 0;
    if (z.height) {                     // шаг 5.54: земля не плоская - высоты клеток уходят в отдельную текстуру
        std::vector<float> hg((size_t)W * H);
        for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) hg[(size_t)j * W + i] = z.height(wx(i), wz(j));
        Image hi = {};
        hi.data = hg.data(); hi.width = W; hi.height = H; hi.mipmaps = 1; hi.format = PIXELFORMAT_UNCOMPRESSED_R32;
        M->hTex = LoadTextureFromImage(hi);
        SetTextureFilter(M->hTex, TEXTURE_FILTER_POINT);
        SetTextureWrap(M->hTex, TEXTURE_WRAP_CLAMP);
        if (!M->hTex.id) gReady = false;
    }
    M = keep;
}

}  // namespace snow
