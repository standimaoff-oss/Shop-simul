// ShopSim, шаг 5.28: туристические острова - форма, волны, проходимость, расстановка, жизнь. См. island.h.
#include "island.h"
#include "airport.h"
#include "berlin.h"
#include "beijing.h"
#include "chongqing.h"
#include "swiss.h"
#include "models.h"
#include "perf.h"
#include "plat.h"
#include "shop.h"
#include "snd.h"
#include "raymath.h"
#include <algorithm>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <unordered_map>

namespace isl {

const Wave WAVES[NWAVE] = {     // направление, длина, высота (половина размаха); зыбь идёт с юго-запада
    {0.72f, -0.69f, 44.0f, 0.34f}, {0.95f, -0.31f, 25.0f, 0.20f}, {0.35f, -0.94f, 14.0f, 0.11f}, {-0.45f, -0.89f, 7.6f, 0.06f}, {0.88f, 0.47f, 4.1f, 0.03f}};      // шаг 5.33: волны в полтора раза выше и длиннее

const ShopDef SHOPS[NSHOP] = {
    {-13.25f, 125.5f, -6.75f, 130.5f, 0, 3.0f, "pavilion", "Лавка у пляжа", "Исла-Дорада, Paseo del Mar, 12", 96000, 5800000LL, 78, 1.15f},
    {-16.0f, 1.5f, -7.0f, 14.5f, 0, 3.6f, "store", "Бутик на главной улице", "Исла-Дорада, Paseo del Mar, 3", 318000, 31800000LL, 88, 1.40f},
    {11.0f, -8.0f, 28.0f, 18.0f, 1, 4.2f, "mall", "Большой магазин у площади", "Исла-Дорада, Plaza Mayor, 1", 795000, 86000000LL, 96, 1.65f},
};

const Furn FURN[] = {
    {-4.5f, 4.3f, -2.5f, 6.5f, 0.55f, 0}, {0.6f, -1.6f, 1.5f, 1.6f, 0.80f, 1}, {2.3f, -0.7f, 3.0f, 0.7f, 0.42f, 2},
    {-4.5f, -6.6f, 0.5f, -5.95f, 0.92f, 3}, {-1.6f, -4.4f, -0.4f, -2.6f, 0.76f, 2}, {-4.62f, 2.4f, -4.0f, 4.0f, 2.1f, 4},
};
const int NFURN = (int)(sizeof(FURN) / sizeof(FURN[0]));
// шаг 5.29: гостиничный номер (lf - от стены коридора к окну, lr - от начала пролёта)
const Furn HROOM[] = {
    {0.0f, 1.9f, 2.2f, 5.92f, 2.9f, 5}, {2.2f, 2.2f, 2.8f, 3.8f, 2.1f, 3}, {3.3f, 3.72f, 5.2f, 5.84f, 0.55f, 0},
    {2.84f, 5.42f, 3.26f, 5.84f, 0.5f, 1}, {5.24f, 5.42f, 5.66f, 5.84f, 0.5f, 1}, {3.5f, 0.08f, 5.1f, 0.63f, 0.76f, 2},
    {4.1f, 0.72f, 4.55f, 1.17f, 0.46f, 7}, {3.8f, 0.08f, 4.8f, 0.13f, 1.7f, 6}, {5.5f, 0.3f, 6.2f, 1.0f, 0.8f, 4},
};
const int NHROOM = (int)(sizeof(HROOM) / sizeof(HROOM[0]));
// первый этаж отеля в осях здания: лобби (стойка, диваны, кадки), ресторан (r < -12), лобби-бар (r > 12)
const Furn HGROUND[] = {
    {-6.0f, -10.6f, -1.0f, -9.8f, 1.1f, 10},
    {3.0f, -7.0f, 3.9f, -4.6f, 0.8f, 11}, {5.6f, -7.0f, 6.5f, -4.6f, 0.8f, 11}, {4.3f, -6.4f, 5.2f, -5.2f, 0.42f, 12},
    {3.0f, 2.0f, 3.9f, 4.4f, 0.8f, 11}, {5.6f, 2.0f, 6.5f, 4.4f, 0.8f, 11}, {4.3f, 2.6f, 5.2f, 3.8f, 0.42f, 12},
    {-6.9f, -2.7f, -6.3f, -2.1f, 0.6f, 16}, {-6.9f, 2.1f, -6.3f, 2.7f, 0.6f, 16}, {6.3f, -2.7f, 6.9f, -2.1f, 0.6f, 16}, {6.3f, 2.1f, 6.9f, 2.7f, 0.6f, 16},
    {-4.95f, -27.45f, -4.05f, -26.55f, 0.76f, 13}, {-0.45f, -27.45f, 0.45f, -26.55f, 0.76f, 13}, {4.05f, -27.45f, 4.95f, -26.55f, 0.76f, 13}, {-4.95f, -23.95f, -4.05f, -23.05f, 0.76f, 13}, {-0.45f, -23.95f, 0.45f, -23.05f, 0.76f, 13}, {4.05f, -23.95f, 4.95f, -23.05f, 0.76f, 13},
    {-4.95f, -20.45f, -4.05f, -19.55f, 0.76f, 13}, {-0.45f, -20.45f, 0.45f, -19.55f, 0.76f, 13}, {4.05f, -20.45f, 4.95f, -19.55f, 0.76f, 13}, {-4.95f, -16.95f, -4.05f, -16.05f, 0.76f, 13}, {-0.45f, -16.95f, 0.45f, -16.05f, 0.76f, 13}, {4.05f, -16.95f, 4.95f, -16.05f, 0.76f, 13},
    {-5.0f, -29.6f, 5.0f, -28.95f, 0.9f, 15}, {-6.3f, 15.0f, -5.5f, 24.0f, 1.1f, 14}, {-7.65f, 15.0f, -7.3f, 24.0f, 2.2f, 17},
    {2.5f, 15.0f, 3.4f, 17.4f, 0.8f, 11}, {5.2f, 15.0f, 6.1f, 17.4f, 0.8f, 11}, {3.85f, 15.6f, 4.75f, 16.8f, 0.42f, 12}, {2.5f, 20.0f, 3.4f, 22.4f, 0.8f, 11}, {5.2f, 20.0f, 6.1f, 22.4f, 0.8f, 11}, {3.85f, 20.6f, 4.75f, 21.8f, 0.42f, 12}, {2.5f, 25.0f, 3.4f, 27.4f, 0.8f, 11}, {5.2f, 25.0f, 6.1f, 27.4f, 0.8f, 11}, {3.85f, 25.6f, 4.75f, 26.8f, 0.42f, 12},
};
const int NHGROUND = (int)(sizeof(HGROUND) / sizeof(HGROUND[0]));
// аэровокзал, от середины здания (u - на восток, v - на юг)
const Furn TERMF[] = {
    {5.0f, -2.5f, 5.8f, 2.5f, 1.1f, 20}, {7.4f, -3.2f, 7.6f, 3.2f, 3.3f, 21}, {-15.0f, -4.6f, -8.0f, -2.6f, 0.5f, 22},
    {-14.0f, 1.2f, -7.0f, 1.75f, 0.45f, 23}, {-14.0f, 3.4f, -7.0f, 3.95f, 0.45f, 23}, {16.2f, -4.0f, 17.0f, 4.0f, 1.1f, 24},
    {11.0f, -3.9f, 11.9f, -3.0f, 0.75f, 25}, {11.0f, -0.45f, 11.9f, 0.45f, 0.75f, 25}, {11.0f, 3.0f, 11.9f, 3.9f, 0.75f, 25},
};
const int NTERMF = (int)(sizeof(TERMF) / sizeof(TERMF[0]));

static const float DEG = 0.01745329f;
static float ell(float th) { float c = std::cos(th), s = std::sin(th); return 330.0f * 190.0f / std::sqrt(190.0f * 190.0f * c * c + 330.0f * 330.0f * s * s); }
float rMain(float th) { return ell(th) * (1.0f + 0.07f * std::sin(3 * th + 0.6f) + 0.04f * std::sin(5 * th + 2.1f) + 0.02f * std::sin(9 * th + 4.0f)); }
float rIslet(float th) { return 82.0f * (1.0f + 0.08f * std::sin(2 * th + 1.0f) + 0.05f * std::sin(4 * th + 0.3f)); }
// шаг 5.36: дома вдоль кольцевой аллеи раньше смотрели каждый под своим углом (сосед повёрнут на 8 градусов) и вместе
// выглядели криво. Теперь угол дома - ближайший из шестнадцати направлений (через 22.5 градуса): соседи по два-три
// стоят параллельно, а дорожка от аллеи подходит точно к двери (backPath).
static float snap45(float deg) { return std::round(deg / 22.5f) * 22.5f; }
static std::vector<V2> backPath(float th, float u, float v, float angDeg, float hd) {
    const float fx = std::cos(angDeg * DEG), fz = std::sin(angDeg * DEG);
    return {ringPt(th, 70), {u - fx * (hd + 4.0f), v - fz * (hd + 4.0f)}, {u - fx * (hd + 0.3f), v - fz * (hd + 0.3f)}};
}
V2 ringPt(float thDeg, float din) { float th = thDeg * DEG, r = rMain(th) - din; return {std::cos(th) * r, std::sin(th) * r}; }
static V2 isletPt(float thDeg, float din) { float th = thDeg * DEG, r = rIslet(th) - din; return {C2U + std::cos(th) * r, C2V + std::sin(th) * r}; }

float shore(float u, float v) {
    float d1 = rMain(std::atan2(v, u)) - std::hypot(u, v);
    float du = u - C2U, dv = v - C2V;
    if (du * du + dv * dv > 200.0f * 200.0f) return d1;
    return std::max(d1, rIslet(std::atan2(dv, du)) - std::hypot(du, dv));
}
// шаг 5.58: у моря настоящее дно. До буйков (45 м от берега) оно прежнее - пологий песок; дальше склон уходит на 20-26 м,
// на нём рифы и ложбины. Раньше дно обрывалось на семи метрах: сетки глубже не было вовсе, под водой была пустота.
static float seaNoise(float x, float z) {
    const float xi = std::floor(x), zi = std::floor(z); float fx = x - xi, fz = z - zi;
    fx = fx * fx * (3.0f - 2.0f * fx); fz = fz * fz * (3.0f - 2.0f * fz);
    auto hs = [](int a, int b) { unsigned h = (unsigned)a * 73856093u ^ (unsigned)b * 19349663u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xffff) / 65535.0f; };
    const int a = (int)xi, b = (int)zi;
    const float p = hs(a, b) + (hs(a + 1, b) - hs(a, b)) * fx, q = hs(a, b + 1) + (hs(a + 1, b + 1) - hs(a, b + 1)) * fx;
    return p + (q - p) * fz;
}
float reefK(float u, float v) { return seaNoise(u / 15.0f + 7.3f, v / 15.0f - 2.1f); }
float ground(float u, float v) {
    float d = shore(u, v);
    if (d >= 10.0f) return 0.0f;
    if (d >= 0.0f) return SEA * (1.0f - d / 10.0f);
    const float h = SEA + d * 0.085f;
    if (d > -45.0f) return h;
    float k = std::clamp((-d - 48.0f) / 40.0f, 0.0f, 1.0f); k = k * k * (3.0f - 2.0f * k);
    const float deep = std::max(h - (-45.0f - d) * 0.22f, -23.0f);
    const float reef = (seaNoise(u / 46.0f, v / 46.0f) - 0.45f) * 9.0f + (reefK(u, v) - 0.5f) * 3.2f + (seaNoise(u / 5.0f - 3.0f, v / 5.0f + 9.0f) - 0.5f) * 0.9f;
    return std::clamp(deep + reef * k, -27.0f, -2.2f);
}

// ---------------------------------------------------------------- расстановка
struct Deck { V2 a, b; float hw; };
static Layout gL;
static std::vector<Deck> gDecks;
static std::vector<Box> gKeep;          // где не сажать пальмы
static bool gReady = false;
static int gTicket = 0, gFly = 0;
static unsigned gOwned = 0;
static std::string gPrompt;
// шаг 5.60: готовые модели лодки и яхты. Где сидит рулевой (в координатах модели: x вправо, y от ватерлинии, z к носу)
static const float BOAT_SX = -0.26f, BOAT_SY = 0.44f, BOAT_SZ = -1.17f, YACHT_SX = -0.72f, YACHT_SY = 1.92f, YACHT_SZ = -0.60f;
static int idBoat2 = -1;
static int idBoat = -2, idYacht = -1, idBuoy = -1, idSale = -1, idPlane = -1, idCart = -1, idScooter = -1, idDoor = -1;
// шаг 5.29: отель - стены и мебель в осях здания (этаж 1 и общий план жилых этажей), купленные номера, лифт
struct HBox { float f0, r0, f1, r1; int room; };            // room > 0: заслон двери номера (пока не куплен)
static std::vector<HBox> gHG, gHU;
static std::bitset<HT_FLOORS * HT_ROOMS> gRooms;             // выкупленные в прежних версиях номера остаются за игроком
static long long gRentUntil[HT_FLOORS * HT_ROOMS] = {0};     // шаг 5.31: аренда - до какой минуты игры снят номер
static long long gNow = 0;                                    // текущая минута игры (день * 1440 + часы)
static int gInRoom = 0;                                       // в каком номере на своём этаже стоит игрок (0 - в коридоре)
static int gHFloor = 0;                                     // 0 - первый этаж или вне отеля, 1..5 - жилые (этаж = +1)
static bool gLiftUI = false; static float gLiftT = 0; static int gLiftTo = -1;
static float gDoorA[HT_ROOMS + 1] = {0};
// прокат
struct VehS { float u, v, ang; };
static std::vector<VehS> gVS;
static int gRide = -1, gRent = -1, gSkipVeh = -1; static float gSpd = 0; static long long gPaidUntil = 0;

static float segDist(float u, float v, V2 a, V2 b) {
    float dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz;
    float t = l2 > 1e-6f ? std::clamp(((u - a.x) * dx + (v - a.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
    return std::hypot(u - a.x - dx * t, v - a.z - dz * t);
}
static bool inBox(const Box& b, float u, float v, float r) {
    float du = u - b.u, dv = v - b.v;
    return std::fabs(du * b.fx + dv * b.fz) < b.hf + r && std::fabs(-du * b.fz + dv * b.fx) < b.hr + r;
}
static Box mkBox(const Villa& h, float f0, float r0, float f1, float r1, int door = -1) {
    float fx = std::cos(h.ang), fz = std::sin(h.ang), cf = (f0 + f1) * 0.5f, cr = (r0 + r1) * 0.5f;
    return {h.u + fx * cf - fz * cr, h.v + fz * cf + fx * cr, fx, fz, std::fabs(f1 - f0) * 0.5f, std::fabs(r1 - r0) * 0.5f, door};
}

static void buildTown(Layout& L);
static void townPaths(Layout& L);
static void build() {
    gReady = true;
    Layout& L = gL;
    struct VD { float th, din, hw, hd; long long price; const char* name; };
    static const VD V[4] = {{62, 49, 7, 5, 2900000LL, "Villa Azul"}, {46, 49, 7, 5, 3500000LL, "Villa Coral"}, {30, 49, 7, 5, 4400000LL, "Villa Palma"}, {142, 49, 7, 5, 3900000LL, "Villa Sol"}};
    for (const VD& d : V) { V2 p = ringPt(d.th, d.din); L.villas.push_back({p.x, p.z, snap45(d.th) * DEG, d.hw, d.hd, d.price, d.name}); }
    L.villas.push_back({C2U + 7.0f, C2V + 7.0f, 45 * DEG, 9, 6, 5600000LL, "Villa Perla"});
    { V2 p = ringPt(116, 50); L.hotelU = p.x; L.hotelV = p.z; L.hotelAng = snap45(116) * DEG; L.hotelHW = 30; L.hotelHD = 8; }
    L.bridgeA = ringPt(7.5f, 13);
    { float ph = std::atan2(L.bridgeA.z - C2V, L.bridgeA.x - C2U) / DEG; L.bridgeB = isletPt(ph, 13); }
    L.pier0 = ringPt(78, 27); L.pier1 = ringPt(78, -34);
    L.bar = ringPt(97, 15); L.light = isletPt(-55, 17); L.fountain = {PASEO_U, PLAZA_V};
    { float a = 100, b = 172; for (int i = 0; i < 40; i++) { float m = (a + b) * 0.5f; if (shore(PASEO_U, m) > 27.0f) a = m; else b = m; } L.promV = a; }
    // --- дорожки
    auto ringArc = [&](float t0, float t1, float st, float din) { std::vector<V2> p; for (float t = t0; t <= t1 + 0.01f; t += st) p.push_back(ringPt(t, din)); return p; };
    L.paths.push_back({{{PASEO_U, TERM_V + TERM_HV}, {PASEO_U, L.promV}}, 8.0f, 0});          // 0 главная улица
    L.paths.push_back({ringArc(15, 165, 3, 27), 5.0f, 0});                                    // 1 набережная
    L.paths.push_back({ringArc(8, 172, 4, 70), 5.0f, 0});                                     // 2 кольцевая аллея
    for (int k = 0; k < 4; k++) L.paths.push_back({backPath(V[k].th, L.villas[k].u, L.villas[k].v, snap45(V[k].th), V[k].hd), 2.6f, 0});
    L.paths.push_back({{ringPt(116, 70), ringPt(116, 58.3f)}, 5.0f, 0});
    L.paths.push_back({{ringPt(8, 70), L.bridgeA}, 4.0f, 0});
    L.paths.push_back({{L.bridgeA, L.bridgeB}, 4.0f, 1});
    { const Villa& h = L.villas[4]; float fx = std::cos(h.ang), fz = std::sin(h.ang);
      V2 door = {h.u - fx * (h.hd + 0.3f), h.v - fz * (h.hd + 0.3f)}, mid = {h.u - fx * (h.hd + 8.0f), h.v - fz * (h.hd + 8.0f)};
      L.paths.push_back({{L.bridgeB, mid, door}, 3.0f, 0});
      L.paths.push_back({{mid, {C2U + 6.0f, C2V - 22.0f}, L.light}, 2.6f, 0}); }
    L.paths.push_back({{L.pier0, L.pier1}, 3.5f, 1});
    { float th = 78 * DEG; V2 t = {-std::sin(th), std::cos(th)};
      L.paths.push_back({{{L.pier1.x - t.x * 10, L.pier1.z - t.z * 10}, {L.pier1.x + t.x * 10, L.pier1.z + t.z * 10}}, 3.0f, 1}); }
    townPaths(L);
    for (const ShopDef& s : SHOPS) { float v = (s.v0 + s.v1) * 0.5f; L.paths.push_back({{{s.door == 0 ? s.u1 : s.u0, v}, {PASEO_U, v}}, 5.0f, 0}); }
    L.paths.push_back({{ringPt(97, 27), ringPt(97, 18.5f)}, 2.6f, 0});
    for (const Path& p : L.paths) if (p.kind == 1) for (size_t i = 0; i + 1 < p.pts.size(); i++) gDecks.push_back({p.pts[i], p.pts[i + 1], p.w * 0.5f});
    // --- виллы: стены, мебель, бассейн
    for (int k = 0; k < NVILLA; k++) {
        const Villa& h = L.villas[k];
        const float w = 0.3f;
        L.boxes.push_back(mkBox(h, h.hd - w, -h.hw, h.hd, h.hw));
        L.boxes.push_back(mkBox(h, -h.hd, -h.hw, h.hd, -h.hw + w));
        L.boxes.push_back(mkBox(h, -h.hd, h.hw - w, h.hd, h.hw));
        L.boxes.push_back(mkBox(h, -h.hd, -h.hw, -h.hd + w, -0.7f));
        L.boxes.push_back(mkBox(h, -h.hd, 0.7f, -h.hd + w, h.hw));
        L.boxes.push_back(mkBox(h, -h.hd - 0.05f, -0.7f, -h.hd + w, 0.7f, k));
        for (int i = 0; i < NFURN; i++) L.boxes.push_back(mkBox(h, FURN[i].f0, FURN[i].r0, FURN[i].f1, FURN[i].r1));
        L.boxes.push_back(mkBox(h, h.hd + 2.2f, -4.0f, h.hd + 6.2f, 4.0f));
        gKeep.push_back(mkBox(h, -h.hd - 2.0f, -h.hw - 2.0f, h.hd + 8.5f, h.hw + 2.0f));
    }
    { Villa hv{L.hotelU, L.hotelV, L.hotelAng, L.hotelHW, L.hotelHD, 0, ""};
      L.boxes.push_back(mkBox(hv, L.hotelHD + 5.0f, -9.0f, L.hotelHD + 11.0f, 9.0f));            // бассейн отеля
      gKeep.push_back(mkBox(hv, -L.hotelHD - 3.0f, -L.hotelHW - 3.0f, L.hotelHD + 13.0f, L.hotelHW + 3.0f)); }
    buildTown(L);
    L.circles.push_back({L.bar.x, L.bar.z, 2.35f});
    L.circles.push_back({L.fountain.x, L.fountain.z, 3.4f});
    L.circles.push_back({L.light.x, L.light.z, 3.1f});
    // --- фонари
    auto along = [&](const std::vector<V2>& p, float step, float off, float start, auto fn) {
        float acc = start;
        for (size_t i = 0; i + 1 < p.size(); i++) {
            float dx = p[i + 1].x - p[i].x, dz = p[i + 1].z - p[i].z, l = std::hypot(dx, dz);
            if (l < 1e-3f) continue;
            for (; acc < l; acc += step) fn(p[i].x + dx / l * acc - dz / l * off, p[i].z + dz / l * acc + dx / l * off, std::atan2(dz, dx));
            acc -= l;
        }
    };
    auto clearOf = [&](float u, float v, float r) {
        for (const Box& b : L.boxes) if (inBox(b, u, v, r)) return false;
        {   // шаг 5.36: не внутри отеля и вилл (их стены - отдельные тонкие коробки, середина зала раньше считалась свободной)
            Villa hv{L.hotelU, L.hotelV, L.hotelAng, L.hotelHW, L.hotelHD, 0, ""};
            if (inBox(mkBox(hv, -L.hotelHD - 1.0f, -L.hotelHW - 1.0f, L.hotelHD + 3.0f, L.hotelHW + 1.0f), u, v, r)) return false;
            for (const Villa& h : L.villas) if (inBox(mkBox(h, -h.hd - 1.0f, -h.hw - 1.0f, h.hd + 3.0f, h.hw + 1.0f), u, v, r)) return false;
        }
        for (const ShopDef& s : SHOPS) if (u > s.u0 - r && u < s.u1 + r && v > s.v0 - r && v < s.v1 + r) return false;
        for (size_t i = 3; i < L.paths.size(); i++) for (size_t j = 0; j + 1 < L.paths[i].pts.size(); j++)
            if (segDist(u, v, L.paths[i].pts[j], L.paths[i].pts[j + 1]) < L.paths[i].w * 0.5f + r) return false;
        if (std::hypot(u - PASEO_U, v - PLAZA_V) < PLAZA_R + r) return false;
        return true;
    };
    along(L.paths[1].pts, 22.0f, -3.0f, 6.0f, [&](float u, float v, float) { if (clearOf(u, v, 0.6f) && std::fabs(u - PASEO_U) > 5.0f) L.lamps.push_back({u, v}); });
    along(L.paths[0].pts, 17.0f, 4.6f, 5.0f, [&](float u, float v, float) { if (clearOf(u, v, 0.6f)) L.lamps.push_back({u, v}); });
    along(L.paths[0].pts, 17.0f, -4.6f, 13.5f, [&](float u, float v, float) { if (clearOf(u, v, 0.6f)) L.lamps.push_back({u, v}); });
    along(L.paths[2].pts, 30.0f, 3.1f, 10.0f, [&](float u, float v, float) { if (clearOf(u, v, 0.6f) && std::fabs(u - PASEO_U) > 5.0f) L.lamps.push_back({u, v}); });
    for (int i = 0; i < 6; i++) { float a = i * 1.0472f + 0.52f; L.lamps.push_back({PASEO_U + std::cos(a) * (PLAZA_R - 1.2f), PLAZA_V + std::sin(a) * (PLAZA_R - 1.2f)}); }
    for (V2 p : L.lamps) L.circles.push_back({p.x, p.z, 0.16f});
    // --- пальмы
    RNG rng(5281);
    auto farFromPalms = [&](float u, float v, float d) { for (const Palm& p : L.palms) if (std::hypot(p.u - u, p.v - v) < d) return false; return true; };
    auto keepOut = [&](float u, float v, float r) {
        for (const Box& b : gKeep) if (inBox(b, u, v, r)) return true;
        for (const Path& p : L.paths) for (size_t j = 0; j + 1 < p.pts.size(); j++) if (segDist(u, v, p.pts[j], p.pts[j + 1]) < p.w * 0.5f + r) return true;
        if (std::fabs(v - RW_V) < RW_HW + 16.0f && u > RW_U0 - 40.0f && u < RW_U1 + 40.0f) return true;
        if (u > AP_U0 - 6.0f && u < AP_U1 + 6.0f && v > AP_V0 - 4.0f && v < TERM_V + TERM_HV + 3.0f) return true;
        if (std::hypot(u - PASEO_U, v - PLAZA_V) < PLAZA_R + r) return true;
        for (const ShopDef& s : SHOPS) if (u > s.u0 - 3.0f - r && u < s.u1 + 3.0f + r && v > s.v0 - 3.0f - r && v < s.v1 + 3.0f + r) return true;
        for (const Circle& c : L.circles) if (std::hypot(u - c.u, v - c.v) < c.r + r + 0.6f) return true;
        return false;
    };
    auto addPalm = [&](float u, float v, float hMin, float hMax) {
        if (shore(u, v) < 12.5f || !farFromPalms(u, v, 3.2f)) return;
        L.palms.push_back({u, v, rng.range(hMin, hMax), rng.range(0.4f, 2.2f), rng.range(0, 6.283f), rng.next()});
    };
    along(L.paths[1].pts, 11.0f, 3.6f, 2.0f, [&](float u, float v, float) { if (clearOf(u, v, 0.8f) && std::fabs(u - PASEO_U) > 5.5f) addPalm(u, v, 7.0f, 9.5f); });
    along(L.paths[0].pts, 12.0f, 5.4f, 9.0f, [&](float u, float v, float) { if (clearOf(u, v, 0.8f)) addPalm(u, v, 7.5f, 9.0f); });
    along(L.paths[0].pts, 12.0f, -5.4f, 3.0f, [&](float u, float v, float) { if (clearOf(u, v, 0.8f)) addPalm(u, v, 7.5f, 9.0f); });
    for (int i = 0; i < 8; i++) { float a = i * 0.7854f + 0.39f; float u = PASEO_U + std::cos(a) * (PLAZA_R + 2.6f), v = PLAZA_V + std::sin(a) * (PLAZA_R + 2.6f); if (std::fabs(u - PASEO_U) > 5.5f && clearOf(u, v, 0.8f)) addPalm(u, v, 8.0f, 10.0f); }
    for (int i = 0; i < 4000 && L.palms.size() < 340; i++) {      // шаг 5.31: пальм больше - пустых лужаек меньше
        float u = rng.range(-340, 560), v = rng.range(-215, 205);
        float d = shore(u, v);
        if (d < 13.0f || keepOut(u, v, 1.6f)) continue;
        if (d > 60.0f && rng.f() < 0.45f) continue;            // у берега пальм больше
        addPalm(u, v, 5.5f, 10.5f);
    }
    L.palms.erase(std::remove_if(L.palms.begin(), L.palms.end(), [&](const Palm& p) { return std::hypot(p.u - L.rentSea.x, p.v - L.rentSea.z) < 11.0f; }), L.palms.end());      // шаг 5.58: вывеску проката пальмы не заслоняют
    for (const Palm& p : L.palms) L.circles.push_back({p.u, p.v, 0.3f});
    // --- лежаки на пляже: пары под зонтом
    for (float th = 38; th < 153; ) {
        float r = rMain(th * DEG);
        if (std::fabs(th - 78) > 3.5f && std::fabs(th - 97) > 4.5f) {
            for (float din : {14.0f, 18.5f}) {
                V2 c = ringPt(th + (din > 15 ? 1.4f : 0.0f), din);
                float tx = -std::sin(th * DEG), tz = std::cos(th * DEG);
                int para = (int)(rng.f() * 3.99f) - 1;
                L.loungers.push_back({c.x - tx * 0.85f, c.z - tz * 0.85f, th * DEG, para});
                L.loungers.push_back({c.x + tx * 0.85f, c.z + tz * 0.85f, th * DEG, -2});          // -2: второй лежак пары, зонт уже есть
                if (para >= 0) L.circles.push_back({c.x, c.z, 0.12f});
            }
        }
        th += 13.0f / r / DEG;
    }
    // --- на воде: лодки у причала, яхты, буи
    { float th = 78 * DEG; V2 d = {std::cos(th), std::sin(th)}, t = {-std::sin(th), std::cos(th)};
      float head = std::atan2(d.x, d.z);
      for (int i = 0; i < 4; i++) { float s = 36.0f + (i / 2) * 9.0f, side = i % 2 ? 1.0f : -1.0f; V2 p = ringPt(78, 27.0f - s);
          L.vehs.push_back({p.x + t.x * side * 3.3f, p.z + t.z * side * 3.3f, head + (i % 2 ? 0.08f : 3.2f), VK_BOAT}); }
      L.vehs.push_back({L.pier1.x + d.x * 5.2f + t.x * 2.0f, L.pier1.z + d.z * 5.2f + t.z * 2.0f, head + 1.5708f, VK_YACHT});
      // шаг 5.58: подводная лодка - у того же причала, с берега от его поперечины
      // шаг 5.59: лодка стала 16 м - стоит у торца поперечины носом в море, люк в корме - у самого настила
      // шаг 5.60: новый корпус 17 м, корма на метр длиннее - лодка стоит на метр дальше в море
      L.vehs.push_back({L.pier1.x + d.x * 8.5f - t.x * 14.6f, L.pier1.z + d.z * 8.5f - t.z * 14.6f, head, VK_SUB}); }
    { V2 p = ringPt(52, -52); L.floaters.push_back({p.x, p.z, 2.2f, 1}); }
    { V2 p = ringPt(108, -30); L.floaters.push_back({p.x, p.z, 0.6f, 0}); }
    { V2 p = isletPt(120, -24); L.floaters.push_back({p.x, p.z, 4.0f, 0}); }
    for (float th = 30; th <= 152; th += 7.5f) { V2 p = ringPt(th, SWIM + 1.0f); if (segDist(p.x, p.z, L.pier0, L.pier1) > 14.0f) L.floaters.push_back({p.x, p.z, th, 2}); }
}
#include "island_town.inc"
const Layout& layout() { if (!gReady) build(); return gL; }

// шаг 5.33: пальмы - модели (tools/make_sketchfab.py), на газонах острова - трава и широколистные растения
void addModels() {
    const Layout& L = layout();
    static const char* NM[4] = {"palm_a", "palm_b", "palm_c", "palm_d"};
    static const float HM[4] = {7.8f, 8.5f, 9.5f, 10.6f};
    if (mdl::has("palm_a") && mdl::has("palm_b") && mdl::has("palm_c") && mdl::has("palm_d"))
        for (const Palm& p : L.palms) {
            int k = (int)(p.seed % 9u); k = k < 3 ? 0 : k < 6 ? 1 : k < 8 ? 2 : 3;
            float s = std::clamp(p.h / HM[k], 0.62f, 1.25f);
            mdl::add(NM[k], IX + p.u, IZ + p.v, p.dir, s, 1.0f);
        }
    // карта травы: суша дальше песка, кроме дорожек, площадок, домов, полосы и перрона
    const int U0 = -440, V0 = -280, W = 1090, H = 560;
    std::vector<unsigned char> c((size_t)W * H, 0);
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++) {
            float u = U0 + i + 0.5f, v = V0 + j + 0.5f;
            if (shore(u, v) < 23.5f) continue;
            if (std::fabs(v - RW_V) < RW_HW + 2.0f && u > RW_U0 - 3.0f && u < RW_U1 + 3.0f) continue;
            if (u > AP_U0 - 2.0f && u < AP_U1 + 2.0f && v > AP_V0 - 2.0f && v < TERM_V + TERM_HV + 3.0f) continue;
            if (std::hypot(u - PASEO_U, v - PLAZA_V) < PLAZA_R + 1.0f) continue;
            c[(size_t)j * W + i] = 1;
        }
    auto stamp = [&](float u0, float v0, float u1, float v1) {
        for (int j = std::max(0, (int)std::floor(v0 - V0)); j <= std::min(H - 1, (int)std::floor(v1 - V0)); j++)
            for (int i = std::max(0, (int)std::floor(u0 - U0)); i <= std::min(W - 1, (int)std::floor(u1 - U0)); i++) c[(size_t)j * W + i] = 0;
    };
    for (const Box& b : gKeep) {                 // дома с их площадками
        float ex = std::fabs(b.fx) * b.hf + std::fabs(b.fz) * b.hr + 1.0f, ez = std::fabs(b.fz) * b.hf + std::fabs(b.fx) * b.hr + 1.0f;
        for (int j = std::max(0, (int)std::floor(b.v - ez - V0)); j <= std::min(H - 1, (int)std::floor(b.v + ez - V0)); j++)
            for (int i = std::max(0, (int)std::floor(b.u - ex - U0)); i <= std::min(W - 1, (int)std::floor(b.u + ex - U0)); i++)
                if (inBox(b, U0 + i + 0.5f, V0 + j + 0.5f, 0.8f)) c[(size_t)j * W + i] = 0;
    }
    for (const Box& b : L.boxes) stamp(b.u - 2.0f, b.v - 2.0f, b.u + 2.0f, b.v + 2.0f);
    for (const ShopDef& s : SHOPS) stamp(s.u0 - 3.5f, s.v0 - 3.5f, s.u1 + 3.5f, s.v1 + 3.5f);
    for (const Path& p : L.paths)
        for (size_t q = 0; q + 1 < p.pts.size(); q++) {
            V2 a = p.pts[q], b = p.pts[q + 1]; float r = p.w * 0.5f + 0.8f;
            for (int j = std::max(0, (int)std::floor(std::min(a.z, b.z) - r - V0)); j <= std::min(H - 1, (int)std::floor(std::max(a.z, b.z) + r - V0)); j++)
                for (int i = std::max(0, (int)std::floor(std::min(a.x, b.x) - r - U0)); i <= std::min(W - 1, (int)std::floor(std::max(a.x, b.x) + r - U0)); i++)
                    if (segDist(U0 + i + 0.5f, V0 + j + 0.5f, a, b) < r) c[(size_t)j * W + i] = 0;
        }
    for (const Circle& q : L.circles) if (q.r > 0.5f) stamp(q.u - q.r - 0.8f, q.v - q.r - 0.8f, q.u + q.r + 0.8f, q.v + q.r + 0.8f);
    for (const Lounger& g : L.loungers) stamp(g.u - 1.5f, g.v - 1.5f, g.u + 1.5f, g.v + 1.5f);
    int n = 0; for (unsigned char v : c) n += v;
    printf("ISLAND grass cells=%d\n", n);
    mdl::grassZoneMap(IX + U0, IZ + V0, W, H, 1, std::move(c));
}

bool onDeck(float u, float v) {
    layout();
    for (const Deck& d : gDecks) {
        float dx = d.b.x - d.a.x, dz = d.b.z - d.a.z, l = std::hypot(dx, dz);
        float t = ((u - d.a.x) * dx + (v - d.a.z) * dz) / l, s = std::fabs(-(u - d.a.x) * dz + (v - d.a.z) * dx) / l;
        if (t > -0.4f && t < l + 0.4f && s < d.hw) return true;
    }
    return false;
}
bool inVilla(float x, float z, int* which) {
    const Layout& L = layout();
    float u = x - IX, v = z - IZ;
    for (int k = 0; k < NVILLA; k++) {
        const Villa& h = L.villas[k];
        float fx = std::cos(h.ang), fz = std::sin(h.ang), du = u - h.u, dv = v - h.v;
        if (std::fabs(du * fx + dv * fz) < h.hd && std::fabs(-du * fz + dv * fx) < h.hw) { if (which) *which = k; return true; }
    }
    return false;
}
float floorY(float x, float z) {
    float u = x - IX, v = z - IZ;
    if (onDeck(u, v)) return DECK;
    if (inVilla(x, z)) return FLOOR;
    float hf, hr;
    if (hotelLocal(x, z, hf, hr)) {             // шаг 5.29: отель - пол этажа, на котором игрок
        if (gHFloor > 0) return HT_G + (gHFloor - 1) * HT_FL + 0.05f;
        if (std::fabs(hf) < gL.hotelHD) return FLOOR;
    }
    return ground(u, v);
}
// шаг 5.42: высота воды считается так же, как в шейдере моря (SEA_GLSL и VS_WATER в main.cpp, собственные волны игры):
// шесть бегущих волн формы exp(sin x - 1) со сносом точки по наклону. Лодки и буи качаются на тех же волнах, что нарисованы.
float waveH(float x, float z, float t) {
    x -= IX; z -= IZ;                           // местные оси, как в шейдере воды
    float depth = SEA - ground(x, z);
    float k = std::clamp((depth - 0.2f) / 3.0f, 0.0f, 1.0f), att = 0.12f + 0.88f * k * k * (3.0f - 2.0f * k);
    t = std::fmod(t, 7200.0f);
    float f = 0.21f, w = 1.0f, h = 0, hm = 0, qx = x, qy = z;
    for (int i = 0; i < 6; i++) {
        float fr = i * 0.618034f; fr -= std::floor(fr);
        float a = 0.35f + 1.15f * (fr * 2.0f - 1.0f), dx = std::cos(a), dy = std::sin(a);
        float ph = (dx * qx + dy * qy) * f + t * std::sqrt(9.8f * f) * 0.8f + i * 1.7f;
        float wave = std::exp(std::sin(ph) - 1.0f), d = wave * std::cos(ph) * w * 0.38f / f;
        h += wave * w; hm += 0.4669f * w;
        qx += dx * d; qy += dy * d;
        w *= 0.87f; f *= 1.20f;
    }
    return SEA + (h - hm) * att * 0.38f;
}
bool owned(int k) { return k >= 0 && k < NVILLA && (gOwned >> k & 1u); }
void setOwned(int k, bool v) { if (k >= 0 && k < NVILLA) { if (v) gOwned |= 1u << k; else gOwned &= ~(1u << k); } }

bool blocked(float x, float z, float r) {
    const Layout& L = layout();
    float u = x - IX, v = z - IZ;
    if (shore(u, v) < SWIM && !onDeck(u, v)) return true;
    float hf, hr;
    if (hotelLocal(x, z, hf, hr) || gHFloor > 0) {
        if (gHFloor > 0 && (std::fabs(hr) > L.hotelHW || hf < -L.hotelHD || hf > HT_BALC + 0.1f)) return true;
        for (const HBox& b : gHFloor > 0 ? gHU : gHG) {
            if (b.room > 0 && (roomOwned(gHFloor + 1, b.room) || b.room == gInRoom)) continue;      // из номера, срок которого истёк, выйти можно
            if (hf > b.f0 - r * 0.7f && hf < b.f1 + r * 0.7f && hr > b.r0 - r * 0.7f && hr < b.r1 + r * 0.7f) return true;
        }
        if (gHFloor > 0) return false;
    }
    for (size_t i = 0; i < gVS.size(); i++) {      // шаг 5.29: прокатный транспорт на суше - препятствие
        if ((int)i == gSkipVeh || (int)i == gRide || L.vehs[i].kind > VK_SCOOTER) continue;
        if (std::hypot(gVS[i].u - u, gVS[i].v - v) < (L.vehs[i].kind == VK_CART ? 0.8f : 0.42f) + r * 0.7f) return true;
    }
    for (const Box& b : L.boxes) {
        if (b.door >= 0 && owned(b.door)) continue;
        if (inBox(b, u, v, r * 0.7f)) return true;
    }
    for (const Circle& c : L.circles) { float du = u - c.u, dv = v - c.v, rr = c.r + r * 0.7f; if (du * du + dv * dv < rr * rr) return true; }
    return false;
}

void heightMap(int w, int h, float u0, float v0, float u1, float v1, std::vector<unsigned char>& px) {
    px.assign((size_t)w * h * 4, 255);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            float g = ground(u0 + (u1 - u0) * (i + 0.5f) / w, v0 + (v1 - v0) * (j + 0.5f) / h), d = SEA - g;
            unsigned char* p = &px[((size_t)j * w + i) * 4];
            p[0] = (unsigned char)std::lround(std::clamp(d / 1.5f, 0.0f, 1.0f) * 255.0f);
            p[1] = (unsigned char)std::lround(std::clamp(d / 8.0f, 0.0f, 1.0f) * 255.0f);
            p[2] = g > SEA ? 255 : 0;
        }
}

// ---------------------------------------------------------------- жизнь
static std::string money(long long v) {
    std::string s = std::to_string(v), o;
    for (size_t i = 0; i < s.size(); i++) { o += s[i]; size_t left = s.size() - 1 - i; if (left && left % 3 == 0) o += ' '; }
    return o;
}
const std::string& prompt() { return gPrompt; }
// покупка виллы: у двери или через объявление в телефоне
bool buyVilla(Shop& shop, int k) {
    if (k < 0 || k >= NVILLA || owned(k)) return false;
    const Villa& h = layout().villas[k];
    if (shop.money < h.price) { shop.notify(TextFormat("На виллу «%s» не хватает %s ₽", h.name, money(h.price - shop.money).c_str()), 5.0f); snd::play(snd::WRONG, 0.5f); return false; }
    shop.money -= h.price; setOwned(k, true); snd::play(snd::COIN, 0.7f); shop.save();
    shop.notify(TextFormat("Вилла «%s» теперь ваша: −%s ₽. Дверь открыта, в доме можно спать", h.name, money(h.price).c_str()), 8.0f);
    return true;
}
int ticket() { return gTicket; }
int takeFly() { int f = gFly; gFly = 0; return f; }

void deskSamara(Shop& shop) {
    if (gTicket == 1) { shop.notify("Стойка 2: «Билет на Исла-Дораду у вас уже есть. Посадка — выход 2»", 5.0f); return; }
    if (gTicket == 3 || gTicket == 5 || gTicket == 7) { shop.notify("Стойка 2: «У вас уже есть билет на другой рейс. Сначала слетайте по нему»", 5.0f); return; }
    // билет сразу туда и обратно: на острове нельзя остаться без денег на дорогу домой
    if (shop.money < TICKET * 2) { shop.notify(TextFormat("Билет на остров Исла-Дорада и обратно стоит %s ₽ — не хватает денег", money(TICKET * 2).c_str()), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
    shop.money -= TICKET * 2; gTicket = 1; snd::play(snd::COIN, 0.6f); shop.save();
    shop.notify(TextFormat("Билет Самара — Исла-Дорада и обратно куплен: −%s ₽. Пройдите досмотр, посадка — выход 2", money(TICKET * 2).c_str()), 7.0f);
}
bool gateSamara(Shop& shop) {
    if (gTicket != 1 && gTicket != 3 && gTicket != 5 && gTicket != 7) return false;
    gFly = gTicket; gTicket = 0; shop.save();        // 1 - на острова, 3 - в Берлин, 5 - в Пекин, 7 - в Швейцарию
    return true;
}
void setTicket(int t) { gTicket = t; }
// шаг 5.45: стойка 3 - Швейцария. Билет сразу туда и обратно; обратная часть действует от вокзала в деревне
void deskSwiss(Shop& shop) {
    if (gTicket == 7) { shop.notify("Стойка 3: «Билет в Швейцарию у вас уже есть. Посадка — выход 2»", 5.0f); return; }
    if (gTicket == 1 || gTicket == 3 || gTicket == 5) { shop.notify("Стойка 3: «У вас уже есть билет на другой рейс. Сначала слетайте по нему»", 5.0f); return; }
    const long long price = sw::TICKET * 2;
    if (shop.money < price) { shop.notify(TextFormat("Билет в Швейцарию и обратно стоит %s ₽ — не хватает денег", money(price).c_str()), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
    shop.money -= price; gTicket = 7; snd::play(snd::COIN, 0.6f); shop.save();
    shop.notify(TextFormat("Билет Самара — Швейцария и обратно куплен: −%s ₽. Пройдите досмотр, посадка — выход 2", money(price).c_str()), 7.0f);
}
void deskBeijing(Shop& shop) {
    const bool toCq = cq::hasFlight();                              // шаг 5.72: рейс VG 501 теперь летит в Чунцин (Пекин остаётся запасным, если карты Чунцина нет)
    const char* cn = toCq ? "Чунцин" : "Пекин";
    if (!toCq && !bj::layout().ok) { shop.notify("Стойка 5: «Рейсов в Китай сегодня нет»", 4.0f); return; }
    if (gTicket == 5) { shop.notify(TextFormat("Стойка 5: «Билет в %s у вас уже есть. Посадка — выход 2»", cn), 5.0f); return; }
    if (gTicket == 1 || gTicket == 3 || gTicket == 7) { shop.notify("Стойка 5: «У вас уже есть билет на другой рейс. Сначала слетайте по нему»", 5.0f); return; }
    const long long price = bj::TICKET * 2;
    if (shop.money < price) { shop.notify(TextFormat("Билет в %s и обратно стоит %s ₽ — не хватает денег", cn, money(price).c_str()), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
    shop.money -= price; gTicket = 5; snd::play(snd::COIN, 0.6f); shop.save();
    shop.notify(TextFormat("Билет Самара — %s и обратно куплен: −%s ₽. Пройдите досмотр, посадка — выход 2", cn, money(price).c_str()), 7.0f);
}
// шаг 5.30: стойка 4 - Берлин. Билет сразу туда и обратно; обратная часть действует со станции Brandenburger Tor
void deskBerlin(Shop& shop) {
    if (!ber::layout().ok) { shop.notify("Стойка 4: «Рейсов в Берлин сегодня нет»", 4.0f); return; }
    if (gTicket == 3) { shop.notify("Стойка 4: «Билет в Берлин у вас уже есть. Посадка — выход 2»", 5.0f); return; }
    if (gTicket == 1 || gTicket == 5 || gTicket == 7) { shop.notify("Стойка 4: «У вас уже есть билет на другой рейс. Сначала слетайте по нему»", 5.0f); return; }
    const long long price = ber::TICKET * 2;
    if (shop.money < price) { shop.notify(TextFormat("Билет в Берлин и обратно стоит %s ₽ — не хватает денег", money(price).c_str()), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
    shop.money -= price; gTicket = 3; snd::play(snd::COIN, 0.6f); shop.save();
    shop.notify(TextFormat("Билет Самара — Берлин и обратно куплен: −%s ₽. Пройдите досмотр, посадка — выход 2", money(price).c_str()), 7.0f);
}
V2 arrival(int dest, const City& city, float& yaw) {
    if (dest == 1) { yaw = 3.14159f; return {IX + TERM_U, IZ + AP_V1 - 2.0f}; }
    V2 q = city.airPt(air::GATE_A[1], 33.2f);
    yaw = std::atan2(-city.airN.x, city.airN.z);
    return q;
}

#include "island_life.inc"
void update(const City& city, Shop& shop, In& in) {
    gPrompt.clear();
    if (gLiftT > 0) { float t0 = gLiftT; gLiftT -= in.dt; if (t0 > 0.4f && gLiftT <= 0.4f && gLiftTo >= 0) { gHFloor = gLiftTo; gLiftTo = -1; snd::play(snd::BEEP, 0.35f); } }
    if (!in.walk || !zone(in.player.x, in.player.z)) { gLiftUI = false; return; }
    const Layout& L = layout();
    rentTick(shop, in);
    if (gRide >= 0) { driveUpdate(city, shop, in); return; }
    float u = in.player.x - IX, v = in.player.z - IZ;
    int act = -1, arg = 0;
    float hf = 0, hr = 0;
    const bool inHotel = hotelLocal(in.player.x, in.player.z, hf, hr);
    gNow = nowMin(shop);
    gInRoom = 0;
    if (inHotel && gHFloor > 0 && std::fabs(hf) > HT_COR + 0.16f)
        for (int n = 1; n <= HT_ROOMS; n++) { int sd, j; roomSlot(n, sd, j); float r0 = -L.hotelHW + j * HT_SLOT; if ((hf > 0) == (sd > 0) && hr > r0 && hr < r0 + HT_SLOT) gInRoom = n; }
    for (int i = 0; i < HT_FLOORS * HT_ROOMS; i++)                 // срок аренды вышел
        if (gRentUntil[i] > 0 && gNow >= gRentUntil[i]) { gRentUntil[i] = 0; shop.notify(TextFormat("Grand Hotel Dorada: срок аренды номера %d истёк", roomNo(i / HT_ROOMS + 2, i % HT_ROOMS + 1)), 6.0f); }
    if (!inHotel && gHFloor > 0) gHFloor = 0;
    if (gLiftUI && (!inHotel || std::fabs(hr - HT_LIFT_R) > 2.2f || hf > 1.6f)) gLiftUI = false;
    for (int n = 1; n <= HT_ROOMS; n++) {       // двери своих номеров открываются навстречу
        int sd, j; roomSlot(n, sd, j);
        bool open = inHotel && gHFloor > 0 && roomOwned(gHFloor + 1, n) && std::hypot(hf - sd * 1.2f, hr - (-L.hotelHW + j * HT_SLOT + 1.0f)) < 2.6f;
        gDoorA[n] += ((open ? 1.45f : 0.0f) - gDoorA[n]) * std::min(1.0f, in.dt * 5.0f);
    }
    if (inHotel) hotelPrompt(L, hf, hr, act, arg);
    if (act < 0 && !inHotel) rentPrompt(L, u, v, act, arg);
    for (int k = 0; k < NVILLA && act < 0; k++) {
        const Villa& h = L.villas[k];
        float fx = std::cos(h.ang), fz = std::sin(h.ang);
        if (!owned(k)) {
            if (std::hypot(u - (h.u - fx * (h.hd + 1.0f)), v - (h.v - fz * (h.hd + 1.0f))) < 2.2f) {
                act = 0; arg = k; gPrompt = TextFormat("купить виллу «%s» за %s ₽", h.name, money(h.price).c_str());
            }
        } else {
            float bf = (FURN[0].f0 + FURN[0].f1) * 0.5f, br = (FURN[0].r0 + FURN[0].r1) * 0.5f;
            if (std::hypot(u - (h.u + fx * bf - fz * br), v - (h.v + fz * bf + fx * br)) < 2.3f) { act = 1; arg = k; gPrompt = "лечь спать до утра"; }
        }
    }
    if (act < 0 && std::hypot(u - (TERM_U + 3.6f), v - TERM_V) < 2.4f) { act = 2; gPrompt = gTicket == 2 ? "касса: посадочный талон уже у вас" : "касса: регистрация на обратный рейс в Самару"; }
    if (act < 0 && std::fabs(u - TERM_U) < 5.0f && v > AP_V1 - 3.0f && v < AP_V1 + 1.2f) { act = 3; gPrompt = "выход на посадку: рейс в Самару"; }
    if (act < 0 && std::hypot(u - L.bar.x, v - L.bar.z) < 4.2f) { act = 4; gPrompt = "коктейль в пляжном баре, 650 ₽"; }
    if (act < 0 || !in.act) return;
    if (act >= 5) { lifeAct(city, shop, in, act, arg); return; }
    switch (act) {
    case 0: {
        buyVilla(shop, arg);
    } break;
    case 1:
        if (shop.clockMin >= 20 * 60 || shop.clockMin < 7 * 60) { shop.skipNight(); shop.notify("Доброе утро! На часах 7:00, за окном шумит море", 5.0f); }
        else shop.notify("Спать ещё рано: ложитесь после 20:00", 4.0f);
        break;
    case 2:
        if (gTicket == 2) { shop.notify("Кассир: «Your ticket is ready. Выход на посадку — со стороны перрона»", 5.0f); break; }
        gTicket = 2; snd::play(snd::BEEP, 0.5f); shop.save();
        shop.notify("Кассир: «Обратный билет оплачен, вот посадочный талон». Выход на посадку — со стороны перрона", 7.0f);
        break;
    case 3:
        if (gTicket != 2) { shop.notify("Сначала получите посадочный талон в кассе аэровокзала", 4.0f); break; }
        gTicket = 0; gFly = 2; rentEnd(shop, "Прокат завершён: транспорт вернули на стоянку"); shop.save();
        break;
    case 4:
        if (shop.money < 650) { shop.notify("Не хватает денег", 3.0f); snd::play(snd::WRONG, 0.5f); break; }
        shop.money -= 650; snd::play(snd::COIN, 0.6f); shop.notify("Бармен: «Piña colada, por favor!» −650 ₽", 4.0f);
        break;
    }
}

struct Walker { int path; float s0, speed; int sex; unsigned look; bool old; };
static std::vector<Walker> gWalk;
static std::vector<float> gPathLen;
static void pathAt(const Path& p, float s, float& u, float& v, float& du, float& dv) {
    for (size_t i = 0; i + 1 < p.pts.size(); i++) {
        float dx = p.pts[i + 1].x - p.pts[i].x, dz = p.pts[i + 1].z - p.pts[i].z, l = std::hypot(dx, dz);
        if (s <= l || i + 2 == p.pts.size()) { float k = std::min(s, l); u = p.pts[i].x + dx / l * k; v = p.pts[i].z + dz / l * k; du = dx / l; dv = dz / l; return; }
        s -= l;
    }
}
void collect(std::vector<ppl::Inst>& out, Vector3 cam, float time) {
    if (!zone(cam.x, cam.z)) return;
    const Layout& L = layout();
    if (gWalk.empty()) {
        RNG r(7741);
        for (const Path& p : L.paths) { float l = 0; for (size_t i = 0; i + 1 < p.pts.size(); i++) l += std::hypot(p.pts[i + 1].x - p.pts[i].x, p.pts[i + 1].z - p.pts[i].z); gPathLen.push_back(l); }
        const int cnt[3] = {16, 22, 9};
        for (int pi = 0; pi < 3; pi++) for (int i = 0; i < cnt[pi]; i++) gWalk.push_back({pi, r.range(0, 2 * gPathLen[pi]), r.range(0.9f, 1.45f), r.f() < 0.55f ? 1 : 0, 9000u + r.next() % 5000u, r.f() < 0.2f});
    }
    const size_t first = out.size();
    for (const Walker& w : gWalk) {
        const float len = gPathLen[w.path] - 3.0f;
        float s = std::fmod(w.s0 + w.speed * time, 2 * len); bool back = s > len; if (back) s = 2 * len - s;
        float u, v, du, dv; pathAt(L.paths[w.path], s + 1.5f, u, v, du, dv);
        float side = (back ? -1.0f : 1.0f) * (0.7f + (w.look % 5) * 0.28f);
        if (back) { du = -du; dv = -dv; }
        ppl::Inst I; I.pos = {IX + u - dv * side, 0, IZ + v + du * side}; I.ang = std::atan2(du, dv); I.sex = w.sex; I.look = w.look; I.old = w.old;
        I.clip = ppl::CLIP_WALK; I.t = time * w.speed / 1.3f + w.look % 7;
        out.push_back(I);
    }
    for (size_t i = 0; i < L.loungers.size(); i++) {             // загорающие
        if (i % 3 == 2 || (i * 7 + 3) % 11 < 3) continue;
        const Lounger& g = L.loungers[i];
        ppl::Inst I; I.pos = {IX + g.u - std::cos(g.ang) * 0.25f, ground(g.u, g.v) - 0.10f, IZ + g.v - std::sin(g.ang) * 0.25f}; I.ang = std::atan2(std::cos(g.ang), std::sin(g.ang));
        I.sex = (int)(i % 2); I.look = 9600u + (unsigned)i * 37u; I.clip = ppl::CLIP_SIT; I.t = time + i;
        out.push_back(I);
    }
    { ppl::Inst I; I.pos = {IX + TERM_U + 6.4f, 0, IZ + TERM_V}; I.ang = -1.5708f; I.sex = 1; I.look = 9911; I.prop = 4; I.inside = true;
      float ph = std::fmod(time + 3.0f, 11.0f); I.clip = ph < 2.2f ? ppl::CLIP_TAKE : ppl::CLIP_IDLE; I.t = ph < 2.2f ? ph : time; out.push_back(I); }
    { float a = 97 * DEG; ppl::Inst I; I.pos = {IX + L.bar.x + std::cos(a) * 0.5f, 0, IZ + L.bar.z + std::sin(a) * 0.5f}; I.ang = std::atan2(-std::cos(a), -std::sin(a)); I.sex = 0; I.look = 9912; I.prop = 6;
      float ph = std::fmod(time, 9.0f); I.clip = ph < 2.2f ? ppl::CLIP_TAKE : ppl::CLIP_IDLE; I.t = ph < 2.2f ? ph : time; out.push_back(I); }
    {   // шаг 5.29: отель - портье, бармен, гости в лобби и ресторане (видны, когда игрок не на жилом этаже); прокатчики
        const float fx = std::cos(L.hotelAng), fz = std::sin(L.hotelAng);
        auto hp = [&](float f, float r, float face, int sex, unsigned look, int clip, int prop) {      // face: 0 - лицом к морю (+f), 1 +r, 2 -f, 3 -r
            ppl::Inst I; I.pos = {IX + L.hotelU + fx * f - fz * r, FLOOR, IZ + L.hotelV + fz * f + fx * r};
            float dx = face == 0 ? fx : face == 1 ? -fz : face == 2 ? -fx : fz, dz = face == 0 ? fz : face == 1 ? fx : face == 2 ? -fz : -fx;
            I.ang = std::atan2(dx, dz); I.sex = sex; I.look = look; I.prop = prop; I.clip = clip; I.t = time + look % 9; I.inside = true;
            if (clip == ppl::CLIP_SIT) I.pos.y = FLOOR - 0.08f;
            out.push_back(I);
        };
        if (gHFloor == 0) {
            hp(-3.5f, -11.3f, 1, 1, 9921, std::fmod(time, 13.0f) < 2.2f ? ppl::CLIP_TAKE : ppl::CLIP_IDLE, 4);
            hp(-6.8f, 19.5f, 0, 0, 9922, std::fmod(time + 4.0f, 10.0f) < 2.2f ? ppl::CLIP_TAKE : ppl::CLIP_IDLE, 6);
            hp(3.55f, -5.8f, 0, 0, 9930, ppl::CLIP_SIT, 0); hp(6.0f, 3.2f, 2, 1, 9931, ppl::CLIP_SIT, 0); hp(3.05f, 21.2f, 0, 1, 9932, ppl::CLIP_SIT, 0); hp(5.6f, 26.2f, 2, 0, 9933, ppl::CLIP_SIT, 0);
            const float hour = std::fmod(time / 60.0f, 24.0f); (void)hour;
            for (int i = 0; i < 7; i++) { int ti = (i * 5 + 1) % 12; float fc = -4.5f + (ti % 3) * 4.5f, rc = -27.0f + (ti / 3) * 3.5f; bool a = i % 2 == 0; hp(fc + (a ? -0.78f : 0.78f), rc, a ? 0 : 2, i % 2, 9940u + i * 13u, ppl::CLIP_SIT, 0); }
        }
        auto clerk = [&](V2 desk, float du, float dv, unsigned look) {
            ppl::Inst I; I.pos = {IX + desk.x + du, 0, IZ + desk.z + dv}; I.ang = std::atan2(-du, -dv); I.sex = look % 2; I.look = look; I.prop = 6; I.clip = ppl::CLIP_IDLE; I.t = time + look; out.push_back(I);
        };
        clerk(L.rentLand, -0.9f, 0.0f, 9951);
        clerk(L.rentSea, -std::cos(74 * DEG) * 0.9f, -std::sin(74 * DEG) * 0.9f, 9952);
    }
    if (gRide >= 0 && gRide < (int)gVS.size() && !gIslFP) {        // игрок за рулём прокатного транспорта (от первого лица себя не видно)
        const VehS& q = gVS[gRide]; const int kind = L.vehs[gRide].kind;
        static const float SX[5] = {-0.3f, 0.0f, BOAT_SX, YACHT_SX, 0.0f}, SY[5] = {0.60f, 0.82f, BOAT_SY, YACHT_SY, 0.0f}, SZ[5] = {0.05f, -0.45f, BOAT_SZ, YACHT_SZ, 0.0f};      // шаг 5.60: лодка и яхта - готовые модели, места - по их креслам
        if (kind == VK_SUB) goto noDriver;          // в подлодке водителя снаружи не видно
        { const float sn = std::sin(q.ang), cs = std::cos(q.ang);
        const float x = IX + q.u + cs * SX[kind] + sn * SZ[kind], z = IZ + q.v - sn * SX[kind] + cs * SZ[kind];
        ppl::Inst I; I.pos = {x, (kind >= VK_BOAT ? waveH(IX + q.u, IZ + q.v, time) : floorY(IX + q.u, IZ + q.v)) + SY[kind] - 0.5f, z};
        I.ang = q.ang; I.sex = 0; I.look = 4242; I.clip = ppl::CLIP_SIT; I.t = time; I.inside = false;
        out.push_back(I); }
        noDriver:;
    }
    const float far = std::clamp(perf::T.peopleFar * 0.8f, 60.0f, 160.0f);
    size_t k = first;
    for (size_t i = first; i < out.size(); i++) { float dx = out[i].pos.x - cam.x, dz = out[i].pos.z - cam.z; if (dx * dx + dz * dz <= far * far) out[k++] = out[i]; }
    out.resize(k);
}

#include "island_furn.inc"
#include "island_sea.inc"
void submit(Vector3 cam, float time) {
    if (!zone(cam.x, cam.z)) return;
    sea::submit(cam, time, underwater(cam, time));       // шаг 5.58: дно и жизнь моря
    furnSubmit(cam);       // шаг 5.36: мебель - модели
    const Layout& L = layout();
    if (idBoat == -2) { idBoat = mdl::item("isl_boat"); idBoat2 = mdl::item("isl_boat2"); if (idBoat2 < 0) idBoat2 = idBoat; idYacht = mdl::item("isl_yacht"); idBuoy = mdl::item("isl_buoy"); idSale = mdl::item("isl_sale"); idPlane = mdl::item("air_plane_b");
        idCart = mdl::item("isl_cart"); idScooter = mdl::item("isl_scooter"); idDoor = mdl::item("isl_door"); }
    if (idPlane >= 0) mdl::dynAddOut(idPlane, MatrixMultiply(MatrixRotateY(-1.5708f), MatrixTranslate(IX + TERM_U + 2.0f, 0, IZ + AP_V0 + 6.0f)));
    for (size_t i = 0; i < L.floaters.size(); i++) {
        const Floater& f = L.floaters[i];
        float x = IX + f.u, z = IZ + f.v;
        if ((x - cam.x) * (x - cam.x) + (z - cam.z) * (z - cam.z) > 900.0f * 900.0f) continue;
        int id = f.kind == 0 ? idBoat : f.kind == 1 ? idYacht : idBuoy;
        if (id < 0) continue;
        float len = f.kind == 0 ? 1.8f : f.kind == 1 ? 5.5f : 0.4f, beam = f.kind == 0 ? 0.7f : f.kind == 1 ? 1.7f : 0.4f;
        float yaw = f.ang + (f.kind == 2 ? 0.0f : 0.05f * std::sin(time * 0.31f + i * 2.1f));
        float sx = std::sin(yaw), sz = std::cos(yaw);
        float hb = waveH(x + sx * len, z + sz * len, time), hs = waveH(x - sx * len, z - sz * len, time);
        float hp = waveH(x + sz * beam, z - sx * beam, time), hq = waveH(x - sz * beam, z + sx * beam, time);
        float y = (hb + hs + hp + hq) * 0.25f, pitch = std::atan2(hb - hs, 2 * len), roll = std::atan2(hp - hq, 2 * beam);
        if (f.kind == 2) { pitch *= 0.6f; roll *= 0.6f; }
        Matrix M = MatrixMultiply(MatrixMultiply(MatrixRotateZ(-roll), MatrixRotateX(-pitch)), MatrixRotateY(yaw));
        mdl::dynAddOut(id, MatrixMultiply(M, MatrixTranslate(x, y, z)));
    }
    // шаг 5.29: прокатный транспорт (стоит на стоянке, едет под игроком или ждёт там, где его оставили)
    vehInit();
    for (size_t i = 0; i < gVS.size(); i++) {
        const VehS& q = gVS[i]; const int kind = L.vehs[i].kind;
        const float x = IX + q.u, z = IZ + q.v;
        int id = kind == VK_CART ? idCart : kind == VK_SCOOTER ? idScooter : kind == VK_BOAT ? (i % 2 ? idBoat2 : idBoat) : kind == VK_SUB ? sea::idSub : idYacht;
        if (id < 0) continue;
        if (kind == VK_SUB) {               // шаг 5.58: подлодка - на своей глубине; у поверхности её слегка качает
            const bool mine = (int)i == gRide;
            const float yy = mine ? gSubY : SUB_TOP;
            const float bob = mine ? subBob(x, z, time) : (waveH(x, z, time) - SEA) * 0.30f;
            const bool inside = mine && (gIslFP || gSubWalk);       // шаг 5.59: изнутри рисуем салон, снаружи - корпус
            Matrix M = MatrixRotateY(q.ang);
            M = MatrixMultiply(M, MatrixTranslate(x, yy + bob, z));
            if (inside && sea::idSubCab >= 0) mdl::dynAddOut(sea::idSubCab, M); else mdl::dynAddOut(id, M);
            continue;
        }
        if (kind <= VK_SCOOTER) {
            float lean = (int)i == gRide && kind == VK_SCOOTER ? std::clamp(-gSpd * 0.02f, -0.3f, 0.3f) * 0.0f : 0.0f;
            mdl::dynAddOut(id, MatrixMultiply(MatrixMultiply(MatrixRotateZ(lean), MatrixRotateY(q.ang)), MatrixTranslate(x, floorY(x, z), z)));
            continue;
        }
        float len = kind == VK_BOAT ? 2.6f : 5.5f, beam = kind == VK_BOAT ? 1.0f : 1.7f;
        float yaw = q.ang + ((int)i == gRide ? 0.0f : 0.05f * std::sin(time * 0.31f + i * 2.1f));
        float sx = std::sin(yaw), sz = std::cos(yaw);
        float hb = waveH(x + sx * len, z + sz * len, time), hs = waveH(x - sx * len, z - sz * len, time);
        float hp = waveH(x + sz * beam, z - sx * beam, time), hq = waveH(x - sz * beam, z + sx * beam, time);
        float y = (hb + hs + hp + hq) * 0.25f, pitch = std::atan2(hb - hs, 2 * len), roll = std::atan2(hp - hq, 2 * beam);
        if ((int)i == gRide) pitch += std::clamp(gSpd / VEH_VMAX[kind], 0.0f, 1.0f) * (kind == VK_BOAT ? 0.10f : 0.03f);      // на ходу нос приподнят
        Matrix M = MatrixMultiply(MatrixMultiply(MatrixRotateZ(-roll), MatrixRotateX(-pitch)), MatrixRotateY(yaw));
        mdl::dynAddOut(id, MatrixMultiply(M, MatrixTranslate(x, y, z)));
    }
    // двери номеров на этаже, где стоит игрок: свои открываются навстречу
    if (idDoor >= 0 && gHFloor > 0) {
        const float fx = std::cos(L.hotelAng), fz = std::sin(L.hotelAng), y = HT_G + (gHFloor - 1) * HT_FL + 0.05f;
        for (int n = 1; n <= HT_ROOMS; n++) {
            int sd, j; roomSlot(n, sd, j);
            const float r0 = -L.hotelHW + j * HT_SLOT, hf = sd * (HT_COR + 0.08f), hr = sd > 0 ? r0 + 0.54f : r0 + 1.46f;
            const float phi = sd > 0 ? std::atan2(-fx, -fz) : std::atan2(fx, fz);
            mdl::dynAdd(idDoor, MatrixMultiply(MatrixRotateY(phi + gDoorA[n]), MatrixTranslate(IX + L.hotelU + fx * hf - fz * hr, y, IZ + L.hotelV + fz * hf + fx * hr)));
        }
    }
    if (idSale >= 0)
        for (int k = 0; k < NVILLA; k++) {
            if (owned(k)) continue;
            const Villa& h = L.villas[k];
            float fx = std::cos(h.ang), fz = std::sin(h.ang);
            mdl::dynAddOut(idSale, MatrixMultiply(MatrixRotateY(std::atan2(-fx, -fz)), MatrixTranslate(IX + h.u - fx * (h.hd + 0.25f), 0.0f, IZ + h.v - fz * (h.hd + 0.25f))));
        }
}

std::string save() {
    std::string s = TextFormat("%d %u %d", gTicket, gOwned, (int)gRooms.count());
    for (int i = 0; i < HT_FLOORS * HT_ROOMS; i++) if (gRooms[i]) s += TextFormat(" %d", roomNo(i / HT_ROOMS + 2, i % HT_ROOMS + 1));
    int nr = 0; for (long long u : gRentUntil) nr += u > 0;
    s += TextFormat(" %d", nr);
    for (int i = 0; i < HT_FLOORS * HT_ROOMS; i++) if (gRentUntil[i] > 0) s += TextFormat(" %d %lld", roomNo(i / HT_ROOMS + 2, i % HT_ROOMS + 1), gRentUntil[i]);
    return s;
}
void load(const std::string& s) {
    std::istringstream f(s); gTicket = 0; gOwned = 0; gFly = 0; gRooms.reset(); gHFloor = 0; gRide = -1; gRent = -1;
    for (long long& u : gRentUntil) u = 0;
    int n = 0; f >> gTicket >> gOwned >> n;
    { int nr = 0; if (f >> nr) for (int i = 0; i < nr; i++) { int no = 0; long long u = 0; if (!(f >> no >> u)) break; int fl = no / 100, k = no % 100; if (fl >= 2 && fl <= HT_FLOORS + 1 && k >= 1 && k <= HT_ROOMS) gRentUntil[(fl - 2) * HT_ROOMS + k - 1] = u; } }
    if (gTicket == 4 || gTicket == 6 || gTicket == 8) gTicket = 0;           // игра начинается в Самаре: обратная часть берлинского билета уже не нужна
    for (int i = 0; i < n; i++) { int no = 0; if (!(f >> no)) break; int fl = no / 100, k = no % 100; if (fl >= 2 && fl <= HT_FLOORS + 1 && k >= 1 && k <= HT_ROOMS) gRooms[(fl - 2) * HT_ROOMS + k - 1] = true; }
}

// автотест: с перрона посуху можно дойти до всех магазинов, вилл, причала, бара и по мосту на малый остров;
// непроданная вилла закрыта, купленная открыта; в открытое море не уплыть; волны в разумных пределах.
bool selfTest(City& city) {
    const Layout& L = layout();
    int bad = 0;
    struct FloorKeep { int f = gHFloor; FloorKeep() { gHFloor = 0; } ~FloorKeep() { gHFloor = f; } } floorKeep;      // проверяем с первого этажа, потом возвращаем этаж игрока
    const float U0 = -400, V0 = -260, ST = 1.0f / 3.0f; const int W = 3000, H = 1560;      // шаг сетки 33 см: тоньше любой стены
    auto flood = [&](std::vector<unsigned char>& seen) {
        seen.assign((size_t)W * H, 0);
        float yaw; V2 s = arrival(1, city, yaw);
        int sx = (int)((s.x - IX - U0) / ST), sz = (int)((s.z - IZ - V0) / ST);
        std::vector<int> q{sz * W + sx}; seen[q[0]] = 1;
        for (size_t qi = 0; qi < q.size(); qi++) {
            int c = q[qi], cx = c % W, cz = c / W;
            const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
            for (int k = 0; k < 4; k++) {
                int nx = cx + dx[k], nz = cz + dz[k];
                if (nx < 0 || nz < 0 || nx >= W || nz >= H || seen[(size_t)nz * W + nx]) continue;
                float x = IX + U0 + (nx + 0.5f) * ST, z = IZ + V0 + (nz + 0.5f) * ST;
                seen[(size_t)nz * W + nx] = 2;
                if (floorY(x, z) < SEA - 0.2f || city.blocked(x, z, 0.3f)) continue;
                seen[(size_t)nz * W + nx] = 1; q.push_back(nz * W + nx);
            }
        }
    };
    auto at = [&](const std::vector<unsigned char>& seen, float u, float v) {
        for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
            int ix = (int)((u - U0) / ST) + dx, iz = (int)((v - V0) / ST) + dz;
            if (ix >= 0 && iz >= 0 && ix < W && iz < H && seen[(size_t)iz * W + ix] == 1) return true;
        }
        return false;
    };
    std::vector<unsigned char> seen;
    unsigned keep = gOwned; gOwned = 0;
    flood(seen);
    int reach = 0, total = 0;
    auto want = [&](float u, float v, bool yes, const char* what, int k = -1) {
        total++;
        if (at(seen, u, v) == yes) reach++; else { bad++; printf("ISLTEST bad: %s %d (u %.1f v %.1f) %s\n", what, k, u, v, yes ? "не дойти" : "открыто"); }
    };
    for (int i = 0; i < NSHOP; i++) {
        if (city.islPrem0 < 0) { bad++; break; }
        const Premise& p = city.premises[city.islPrem0 + i];
        want(p.door.x + p.n.x * 2.0f - IX, p.door.z + p.n.z * 2.0f - IZ, true, "магазин", i);
        want((SHOPS[i].u0 + SHOPS[i].u1) * 0.5f, SHOPS[i].v0 + 1.5f, false, "стена магазина", i);
    }
    for (int k = 0; k < NVILLA; k++) {
        const Villa& h = L.villas[k]; float fx = std::cos(h.ang), fz = std::sin(h.ang);
        want(h.u - fx * (h.hd + 1.5f), h.v - fz * (h.hd + 1.5f), true, "дверь виллы", k);
        want(h.u - fx * (h.hd - 1.5f), h.v - fz * (h.hd - 1.5f), false, "закрытая вилла", k);
        want(h.u + fx * (h.hd + 1.0f), h.v + fz * (h.hd + 1.0f), true, "терраса виллы", k);
    }
    want(L.bridgeB.x, L.bridgeB.z, true, "мост");
    want((L.bridgeA.x + L.bridgeB.x) * 0.5f, (L.bridgeA.z + L.bridgeB.z) * 0.5f, true, "середина моста");
    want(L.pier1.x, L.pier1.z, true, "причал");
    { V2 p = ringPt(97, 19.5f); want(p.x, p.z, true, "бар"); }
    want(PASEO_U, L.promV, true, "набережная");
    want(L.light.x - 5.0f, L.light.z + 3.0f, true, "маяк");
    { V2 p = ringPt(90, 16); want(p.x, p.z, true, "пляж"); }
    want(L.hotelU, L.hotelV, true, "лобби отеля");
    { const float fx = std::cos(L.hotelAng), fz = std::sin(L.hotelAng);
      auto hpt = [&](float f, float r) { return V2{L.hotelU + fx * f - fz * r, L.hotelV + fz * f + fx * r}; };
      V2 q = hpt(-0.3f, HT_LIFT_R); want(q.x, q.z, true, "лифт");
      q = hpt(2.25f, -18.25f); want(q.x, q.z, true, "ресторан отеля"); q = hpt(3, 20); want(q.x, q.z, true, "лобби-бар");
      q = hpt(L.hotelHD + 3.0f, 0); want(q.x, q.z, true, "сад отеля"); q = hpt(-4, 9); want(q.x, q.z, false, "служебный блок"); }
    want(TERM_U - 10.0f, TERM_V + 5.0f, true, "зал аэровокзала"); want(TERM_U, TERM_V + TERM_HV + 2.0f, true, "выход из вокзала в город");
    want(TERM_U - TERM_HU + 0.15f, TERM_V, false, "стена вокзала");
    want(L.rentLand.x + 0.8f, L.rentLand.z, true, "прокат у вокзала"); want(L.rentSea.x + 0.5f, L.rentSea.z + 1.0f, true, "прокат у причала");
    for (size_t i = 0; i < L.blds.size(); i++) { const Bld& b = L.blds[i]; if (b.kind < BK_PITCH) want(b.u, b.v, false, "дом", (int)i);
        want(b.u + std::cos(b.ang) * (b.hd + 1.5f), b.v + std::sin(b.ang) * (b.hd + 1.5f), true, "подход к дому", (int)i); }
    for (size_t i = 0; i < L.blds.size(); i++) for (size_t j = i + 1; j < L.blds.size(); j++) {      // дома не наезжают друг на друга
        const Bld& a = L.blds[i]; const Bld& b = L.blds[j];
        if (std::hypot(a.u - b.u, a.v - b.v) < std::min(a.hw, a.hd) + std::min(b.hw, b.hd)) { bad++; printf("ISLTEST bad: дома %d и %d пересекаются\n", (int)i, (int)j); }
    }
    gOwned = (1u << NVILLA) - 1;
    flood(seen);
    for (int k = 0; k < NVILLA; k++) {
        const Villa& h = L.villas[k]; float fx = std::cos(h.ang), fz = std::sin(h.ang);
        want(h.u - fx * (h.hd - 1.5f), h.v - fz * (h.hd - 1.5f), true, "купленная вилла", k);
        float bf = FURN[0].f1 + 0.6f, br = (FURN[0].r0 + FURN[0].r1) * 0.5f;
        want(h.u + fx * bf - fz * br, h.v + fz * bf + fx * br, true, "кровать", k);
    }
    gOwned = keep;
    // шаг 5.29: жилой этаж отеля - от лифта по коридору; чужой номер закрыт, свой открыт до кровати и балкона
    {
        const float fx = std::cos(L.hotelAng), fz = std::sin(L.hotelAng), cw = HT_COR + 0.16f;
        auto hpt = [&](float f, float r) { return V2{L.hotelU + fx * f - fz * r, L.hotelV + fz * f + fx * r}; };
        auto floodH = [&](std::vector<unsigned char>& sn) {
            sn.assign((size_t)W * H, 0);
            V2 s0 = hpt(-0.3f, HT_LIFT_R);
            int sx = (int)((s0.x - U0) / ST), sz = (int)((s0.z - V0) / ST);
            std::vector<int> q{sz * W + sx}; sn[q[0]] = 1;
            for (size_t qi = 0; qi < q.size(); qi++) {
                int c = q[qi], cx = c % W, cz = c / W;
                const int dx[4] = {1, -1, 0, 0}, dz[4] = {0, 0, 1, -1};
                for (int k = 0; k < 4; k++) {
                    int nx = cx + dx[k], nz = cz + dz[k];
                    if (nx < 0 || nz < 0 || nx >= W || nz >= H || sn[(size_t)nz * W + nx]) continue;
                    sn[(size_t)nz * W + nx] = 2;
                    if (city.blocked(IX + U0 + (nx + 0.5f) * ST, IZ + V0 + (nz + 0.5f) * ST, 0.3f)) continue;
                    sn[(size_t)nz * W + nx] = 1; q.push_back(nz * W + nx);
                }
            }
        };
        auto keepRooms = gRooms; const int keepFl = gHFloor;
        gRooms.reset(); gHFloor = 3;
        floodH(seen);
        V2 q = hpt(0, -28.0f); want(q.x, q.z, true, "коридор, западный конец"); q = hpt(0, 28.0f); want(q.x, q.z, true, "коридор, восточный конец");
        for (int n = 1; n <= HT_ROOMS; n++) { int sd, j; roomSlot(n, sd, j); q = hpt(sd * (cw + 2.9f), -L.hotelHW + j * HT_SLOT + 1.0f); want(q.x, q.z, false, "чужой номер", n); }
        q = hpt(-10.0f, 0); want(q.x, q.z, false, "за стеной этажа");
        gRooms.set();
        floodH(seen);
        for (int n = 1; n <= HT_ROOMS; n++) {
            int sd, j; roomSlot(n, sd, j); const float r0 = -L.hotelHW + j * HT_SLOT;
            q = hpt(sd * (cw + HROOM[2].f0 + 0.9f), r0 + HROOM[2].r0 - 0.5f); want(q.x, q.z, true, "кровать в номере", n);
            if (sd > 0) { q = hpt(L.hotelHD + 0.7f, r0 + 4.3f); want(q.x, q.z, true, "балкон", n); }
        }
        q = hpt(HT_BALC + 1.0f, 0); want(q.x, q.z, false, "за ограждением балкона");
        gRooms = keepRooms; gHFloor = keepFl;
    }
    int seaBad = 0;
    for (float th = 0; th < 360; th += 5) { V2 p = ringPt(th, SWIM - 12.0f); if (shore(p.x, p.z) < SWIM - 4.0f && !city.blocked(IX + p.x, IZ + p.z, 0.3f)) seaBad++; }
    float wmin = 1e9f, wmax = -1e9f;
    for (int i = 0; i < 4000; i++) { float h = waveH(IX + 100.0f + i * 0.37f, IZ + 260.0f + i * 0.11f, i * 0.05f); wmin = std::min(wmin, h); wmax = std::max(wmax, h); }
    if (wmin < SEA - 0.95f || wmax > SEA + 0.95f || wmax - wmin < 0.5f) bad++;
    bad += seaBad;
    printf("ISLPTS bar %.0f %.0f pier %.0f %.0f - %.0f %.0f hotel %.0f %.0f bridge %.0f %.0f - %.0f %.0f light %.0f %.0f villas", L.bar.x, L.bar.z, L.pier0.x, L.pier0.z, L.pier1.x, L.pier1.z,
           L.hotelU, L.hotelV, L.bridgeA.x, L.bridgeA.z, L.bridgeB.x, L.bridgeB.z, L.light.x, L.light.z);
    for (const Villa& h : L.villas) printf(" %.0f %.0f", h.u, h.v);
    printf("\n");
    printf("ISLTEST checks=%d/%d palms=%d loungers=%d floaters=%d lamps=%d boxes=%d sea_open=%d wave=%.2f..%.2f bad=%d %s\n", reach, total, (int)L.palms.size(), (int)L.loungers.size(),
           (int)L.floaters.size(), (int)L.lamps.size(), (int)L.boxes.size(), seaBad, wmin - SEA, wmax - SEA, bad, bad ? "FAIL" : "PASS");
    return bad == 0;
}

// автотест «как игрок»: билет в Самаре -> выход 2 -> остров -> вилла -> бар -> талон -> перрон -> Самара; сохранение
bool flowTest(const City& city, Shop& shop) {
    const long long keepMoney = shop.money; const unsigned keepOwned = gOwned; const int keepTicket = gTicket; const float keepClock = shop.clockMin;
    int bad = 0;
    const int keepFloor0 = gHFloor; gHFloor = 0;
    auto chk = [&](bool ok, const char* what) { if (!ok) { bad++; printf("ISLTEST flow bad: %s\n", what); } };
    const Layout& L = layout();
    gTicket = 0; gOwned = 0; gFly = 0;
    shop.money = TICKET * 2 - 1; deskSamara(shop); chk(gTicket == 0 && shop.money == TICKET * 2 - 1, "билет без денег");
    chk(!gateSamara(shop), "выход без билета");
    shop.money = 200000; deskSamara(shop); chk(gTicket == 1 && shop.money == 200000 - TICKET * 2, "покупка билета");
    chk(gateSamara(shop) && takeFly() == 1 && gTicket == 0, "посадка в Самаре");
    float yaw = 0; V2 a = arrival(1, city, yaw);
    chk(zone(a.x, a.z) && !city.blocked(a.x, a.z, 0.3f) && floorY(a.x, a.z) > SEA, "прилёт на остров");
    In in; in.dt = 0.016f; in.hour = 12; in.walk = true; in.act = true;
    auto actAt = [&](float u, float v) { in.player = {IX + u, 1.7f, IZ + v}; update(city, shop, in); };
    // вилла 0: у двери
    const Villa& h = L.villas[0]; const float fx = std::cos(h.ang), fz = std::sin(h.ang);
    const float du = h.u - fx * (h.hd + 0.9f), dv = h.v - fz * (h.hd + 0.9f), iu = h.u - fx * (h.hd - 0.15f), iv = h.v - fz * (h.hd - 0.15f);
    chk(city.blocked(IX + iu, IZ + iv, 0.3f), "дверь чужой виллы закрыта");
    shop.money = h.price - 1; actAt(du, dv); chk(!owned(0) && shop.money == h.price - 1, "вилла без денег");
    shop.money = h.price + 5000; actAt(du, dv); chk(owned(0) && shop.money == 5000, "покупка виллы");
    chk(!city.blocked(IX + iu, IZ + iv, 0.3f), "дверь своей виллы открыта");
    chk(!buyVilla(shop, 0), "вторая покупка той же виллы");
    { std::string s = save(); gOwned = 0; gTicket = 0; load(s); chk(owned(0) && !owned(1), "сохранение"); }
    // сон в своей вилле
    { float bf = (FURN[0].f0 + FURN[0].f1) * 0.5f + 1.2f, br = (FURN[0].r0 + FURN[0].r1) * 0.5f; int d0 = shop.day; shop.clockMin = 21 * 60;
      actAt(h.u + fx * bf - fz * br, h.v + fz * bf + fx * br); chk(shop.day == d0 + 1 || shop.clockMin < 12 * 60, "сон до утра"); }
    { shop.money = 5000; actAt(L.bar.x + 3.0f, L.bar.z); chk(shop.money == 5000 - 650, "бар"); }
    actAt(TERM_U, AP_V1 - 1.0f); chk(takeFly() == 0, "перрон без талона");
    actAt(TERM_U + 3.6f, TERM_V + 1.0f); chk(gTicket == 2, "посадочный талон");
    actAt(TERM_U, AP_V1 - 1.0f); chk(takeFly() == 2 && gTicket == 0, "посадка на острове");
    a = arrival(2, city, yaw);
    chk(!zone(a.x, a.z) && city.hasAir && !city.blocked(a.x, a.z, 0.3f), "прилёт в Самару");
    in.act = false; actAt(du, dv); chk(prompt().empty(), "подсказка у своей двери");
    in.act = true;
    {   // шаг 5.29: отель - лифт, покупка номера 407, сон; сохранение
        const float hx = std::cos(L.hotelAng), hz = std::sin(L.hotelAng), cw = HT_COR + 0.16f;
        auto hAt = [&](float f, float r) { actAt(L.hotelU + hx * f - hz * r, L.hotelV + hz * f + hx * r); };
        auto keepRooms = gRooms; gRooms.reset(); gHFloor = 0; gLiftUI = false;
        hAt(-0.3f, HT_LIFT_R); chk(liftOpen(), "лифт: выбор этажа");
        liftGo(4); in.dt = 0.5f; in.act = false; hAt(-0.3f, HT_LIFT_R); hAt(-0.3f, HT_LIFT_R); in.dt = 0.016f; in.act = true;
        chk(hotelFloor() == 4 && std::fabs(floorY(in.player.x, in.player.z) - (HT_G + 2 * HT_FL + 0.05f)) < 0.01f, "лифт: приехали на 4 этаж");
        int sd, j; roomSlot(7, sd, j); const float r0 = -L.hotelHW + j * HT_SLOT;
        const long long pr = roomPrice(4, 7);
        for (long long& u : gRentUntil) u = 0;
        chk(roomClass(4, 7) == 1 && roomClass(4, 17) == 0 && roomClass(6, 3) == 2 && roomClass(6, 15) == 0, "классы номеров: эконом, бизнес, президентский");
        chk(pr > roomPrice(2, 7) && pr > roomPrice(4, 17) * 2 && roomPrice(6, 3) > pr * 3, "цены за сутки по классам");
        shop.money = pr - 1; hAt(0.4f, r0 + 1.0f); chk(!roomOwned(4, 7) && shop.money == pr - 1, "номер без денег");
        { float fq = cw + 1.0f; chk(city.blocked(IX + L.hotelU + hx * 1.18f - hz * (r0 + 1.0f), IZ + L.hotelV + hz * 1.18f + hx * (r0 + 1.0f), 0.3f), "дверь чужого номера закрыта"); (void)fq; }
        shop.money = pr + 700; hAt(0.4f, r0 + 1.0f); chk(roomOwned(4, 7) && shop.money == 700 && roomsOwned() == 1 && roomUntil(4, 7) > gNow, "аренда номера 407 на сутки");
        chk(!city.blocked(IX + L.hotelU + hx * 1.18f - hz * (r0 + 1.0f), IZ + L.hotelV + hz * 1.18f + hx * (r0 + 1.0f), 0.3f), "дверь своего номера открыта");
        chk(!roomOwned(5, 7) && !roomOwned(4, 8), "соседние номера чужие");
        { std::string sv = save(); gRooms.reset(); load(sv); chk(roomOwned(4, 7) && roomsOwned() == 1, "сохранение аренды"); gHFloor = 3; }
        { int d0 = shop.day; shop.clockMin = 22 * 60; hAt(cw + (HROOM[2].f0 + HROOM[2].f1) * 0.5f, r0 + HROOM[2].r0 - 0.6f); chk(shop.day == d0 + 1 || shop.clockMin < 12 * 60, "сон в номере"); }
        { long long u0 = roomUntil(4, 7); shop.money = pr; in.act = true; hAt(0.4f, r0 + 1.0f); chk(roomUntil(4, 7) == u0 + 1440 && shop.money == 0, "продление на сутки");
          int d0 = shop.day; shop.day += 3; in.act = false; hAt(0.4f, r0 + 1.0f); chk(!roomOwned(4, 7) && roomsOwned() == 0, "срок аренды истёк"); shop.day = d0; in.act = true; }
        for (long long& u : gRentUntil) u = 0;
        gRooms = keepRooms; gHFloor = 0; gLiftUI = false; gLiftT = 0; gLiftTo = -1;
    }
    {   // прокат: электрокар - взять, проехать по главной улице, оставить, вернуться и сдать; лодка - отойти от причала и вернуться
        vehInit();
        const int keepDay = shop.day;
        shop.money = 100; actAt(L.vehs[0].u + 1.6f, L.vehs[0].v); chk(!riding() && rented() < 0 && shop.money == 100, "прокат без денег");
        shop.money = 50000; actAt(L.vehs[0].u + 1.6f, L.vehs[0].v); chk(riding() && rented() == VK_CART && shop.money == 50000 - vehPrice(VK_CART), "аренда электрокара");
        in.act = false; in.moveF = 1; in.dt = 0.033f;
        float u0 = gVS[0].u; for (int i = 0; i < 90; i++) update(city, shop, in);
        chk(gVS[0].u > u0 + 3.0f && rideKmh() > 5.0f, "электрокар едет");
        in.moveF = 0; in.moveR = 0; for (int i = 0; i < 200; i++) update(city, shop, in);
        chk(rideKmh() < 1.0f, "электрокар остановился");
        shop.clockMin += 130; update(city, shop, in); chk(shop.money == 50000 - 3 * vehPrice(VK_CART), "почасовая оплата проката");
        in.act = true; update(city, shop, in); in.act = false;
        chk(!riding() && !city.blocked(in.player.x, in.player.z, 0.3f), "выход из электрокара");
        if (rented() == VK_CART) { in.act = true; actAt(L.rentLand.x + 1.0f, L.rentLand.z); in.act = false; }
        chk(rented() < 0 && std::fabs(gVS[0].u - L.vehs[0].u) < 0.01f, "электрокар сдан и вернулся на стоянку");
        int bi = -1, yi = -1, nbt = 0; for (size_t i = 0; i < L.vehs.size(); i++) { if (L.vehs[i].kind == VK_BOAT && nbt++ == 1) bi = (int)i; if (L.vehs[i].kind == VK_YACHT) yi = (int)i; }
        chk(bi >= 0 && yi >= 0, "лодки и яхта в прокате");
        if (bi >= 0) {
            V2 dk = deckNearest(L.vehs[bi].u, L.vehs[bi].v);
            in.act = true; actAt(dk.x, dk.z); in.act = false;
            chk(riding() && rented() == VK_BOAT, "аренда лодки с причала");
            in.moveF = 1; float d0 = 0; for (int i = 0; i < 400; i++) { update(city, shop, in); d0 = std::max(d0, std::hypot(gVS[bi].u - L.vehs[bi].u, gVS[bi].v - L.vehs[bi].v)); }
            chk(d0 > 6.0f && ground(gVS[bi].u, gVS[bi].v) < SEA - 0.4f, "лодка идёт по воде");
            in.moveF = 0; for (int i = 0; i < 300; i++) update(city, shop, in);
            rentEnd(shop, ""); chk(rented() < 0 && !riding(), "лодка возвращена");
        }
        if (yi >= 0) { V2 dk = deckNearest(L.vehs[yi].u, L.vehs[yi].v); in.act = false; actAt(dk.x, dk.z); chk(prompt().find("яхту") != std::string::npos, "яхта: подсказка проката у причала"); }
        in.moveF = 0; in.moveR = 0; in.dt = 0.016f; in.act = true; shop.day = keepDay;
    }
    gOwned = keepOwned; gTicket = keepTicket; gFly = 0; shop.money = keepMoney; shop.clockMin = keepClock;
    gHFloor = keepFloor0;
    printf("ISLTEST flow bad=%d %s\n", bad, bad ? "FAIL" : "PASS");
    return bad == 0;
}

}  // namespace isl
