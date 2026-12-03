// ShopSim, шаги 5.45-5.46: Швейцария - горная деревня. См. swiss.h.
#include "swiss.h"
#include "snow.h"
#include "models.h"
#include "island.h"
#include "shop.h"
#include "snd.h"
#include "rocks.h"
#include "signs58.h"
#include "plat.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace sw {

// ------------------------------------------------------------------ шум (свой: решётка случайных чисел со сглаживанием)
static float hashI(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffffu) / 16777215.0f;
}
static float vnoise(float x, float y) {
    float fx = std::floor(x), fy = std::floor(y);
    int xi = (int)fx, yi = (int)fy;
    float tx = x - fx, ty = y - fy;
    tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
    float a = hashI(xi, yi), b = hashI(xi + 1, yi), c = hashI(xi, yi + 1), d = hashI(xi + 1, yi + 1);
    return a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty;
}
static float fbm(float x, float y, int oct) {
    float s = 0, a = 0.5f, n = 0;
    for (int i = 0; i < oct; i++) { s += a * vnoise(x, y); n += a; float nx = x * 1.6f + y * 1.2f + 17.3f; y = y * 1.6f - x * 1.2f + 5.1f; x = nx; a *= 0.5f; }
    return s / n;
}
// гребни: шум «складывается» пополам, острые линии становятся хребтами
static float ridged(float x, float y, int oct) {
    float s = 0, a = 0.5f, n = 0;
    for (int i = 0; i < oct; i++) {
        float r = 1.0f - std::fabs(2.0f * vnoise(x, y) - 1.0f);
        s += a * r * r; n += a;
        float nx = x * 1.7f + y * 1.1f + 9.7f; y = y * 1.7f - x * 1.1f + 3.3f; x = nx; a *= 0.5f;
    }
    return s / n;
}
static float sstep(float a, float b, float x) { float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f); return t * t * (3 - 2 * t); }
static float mixf(float a, float b, float t) { return a + (b - a) * t; }
static Color C(int r, int g, int b, int a = 255) { return {(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }

// шаг 5.48: горы считаются своим шумом (fbm выше: решётка случайных чисел, сглаживание, поворот от октавы к октаве).
// Функции, перенесённые из шейдера «Rainforest», удалены - в проекте их больше нет.
// Устройство гор то же, что видно на образце: пологие лесистые горы, а там, где склон переходит через «порог», -
// пояс обрывов (ступень). mE: -0.5..0.5, плавные хребты длиной 1-2 км с мелкими отрогами.
// обрывы не тянутся сплошной стеной: местами высокие, местами сходят на нет, и лес поднимается по склону без разрыва
static float cliffK(float u, float v) { return 0.12f + 0.88f * sstep(0.40f, 0.60f, fbm(u * 0.0019f + 21.0f, v * 0.0019f + 13.0f, 3)); }
// шаг 5.49: обрыв не гладкая ступень. Кромка изрезана (q сдвигается шумом), а на самой стене - контрфорсы и кулуары:
// гребневой шум высотой до 30 м там, где ступень в разгаре (s около 0,5)
static float cragQ(float u, float v) { return 0.045f * (ridged(u * 0.0085f + 2.0f, v * 0.0085f + 6.0f, 3) - 0.45f); }
static float crag(float u, float v, float s) {
    const float b = 4.0f * s * (1.0f - s);
    return b > 0.001f ? b * (22.0f * (ridged(u * 0.013f + 4.0f, v * 0.013f + 9.0f, 3) - 0.5f) + 7.0f * (ridged(u * 0.05f, v * 0.05f, 2) - 0.5f)) : 0.0f;
}
// шаг 5.51: «размытые» горы. Шум считается вместе с уклоном; каждая следующая октава ослабляется там, где уклон,
// накопленный предыдущими, уже велик. На крутых бортах мелкие бугры пропадают, на гребнях и в лощинах остаются -
// получаются длинные рёбра и промоины, как у настоящих гор после размыва. Приём общеизвестный (шум с производными),
// код написан здесь заново на своей решётке hashI: из шейдеров-образцов не взято ничего
static float vnoiseD(float x, float y, float& dx, float& dy) {
    const float fx = std::floor(x), fy = std::floor(y);
    const int xi = (int)fx, yi = (int)fy;
    const float tx = x - fx, ty = y - fy;
    const float ux = tx * tx * tx * (tx * (tx * 6.0f - 15.0f) + 10.0f), uy = ty * ty * ty * (ty * (ty * 6.0f - 15.0f) + 10.0f);
    const float wx = 30.0f * tx * tx * (tx * (tx - 2.0f) + 1.0f), wy = 30.0f * ty * ty * (ty * (ty - 2.0f) + 1.0f);
    const float a = hashI(xi, yi), b = hashI(xi + 1, yi), c = hashI(xi, yi + 1), d = hashI(xi + 1, yi + 1);
    const float k1 = b - a, k2 = c - a, k3 = a - b - c + d;
    dx = wx * (k1 + k3 * uy); dy = wy * (k2 + k3 * ux);
    return a + k1 * ux + k2 * uy + k3 * ux * uy;
}
static float eroded(float x, float y, int oct) {
    float s = 0, amp = 0.5f, n = 0, gx = 0, gy = 0;
    for (int i = 0; i < oct; i++) {
        float dx, dy; const float v = vnoiseD(x, y, dx, dy);
        gx += dx; gy += dy;
        s += amp * v / (1.0f + 0.85f * (gx * gx + gy * gy)); n += amp;
        const float nx = x * 1.78f + y * 0.97f + 13.1f; y = y * 1.78f - x * 0.97f + 7.9f; x = nx; amp *= 0.5f;
    }
    return s / n;
}
static float mE(float u, float v) {
    return fbm(u * 0.00105f + 3.7f, v * 0.00105f - 1.9f, 4) - 0.5f + 0.70f * (eroded(u * 0.0015f + 5.0f, v * 0.0015f + 2.0f, 9) - 0.30f)
         + 0.10f * (ridged(u * 0.0021f + 8.0f, v * 0.0021f + 2.0f, 4) - 0.45f);
}

// ------------------------------------------------------------------ рельеф
// шаг 5.47: река ещё в 2,7 раза шире (80 м воды), берега - каменные набережные; улицы и дома отодвинуты от воды
float riverV(float u) { return 28.0f * std::sin(u * 0.011f) + 12.0f * std::sin(u * 0.027f + 1.3f); }
static float baseY(float u) { return -0.012f * u; }                 // долина полого спускается на восток
float waterY(float u) { return baseY(u) - 0.5f; }
static float street(float u) { return 126.0f + 30.0f * std::sin(u * 0.013f + 0.6f); }     // главная улица: отступ от реки к югу
static float lane(float u) { return 214.0f + 18.0f * std::sin(u * 0.010f + 2.0f); }       // верхняя улица
static float nst(float u) { return -(120.0f + 14.0f * std::sin(u * 0.012f + 1.0f)); }     // улица на северном берегу
const float ST_U0 = -300.0f, ST_U1 = 300.0f, LN_U0 = -215.0f, LN_U1 = 225.0f, NS_U0 = -250.0f, NS_U1 = 250.0f;
const float OUT_U = 780.0f;                                         // докуда тянется дорога из деревни (за границей прогулки - декорация)
const float X_U[2] = {-150.0f, 160.0f};                             // переулки между улицами
const float BR_U[2] = {BRIDGE_U, BRIDGE2_U};                        // мосты
const float QUAY = 11.0f;                                           // ширина набережной от стенки до луга
const float SHIFT = 45.0f;                                          // на столько берега отодвинуты от середины реки (рельеф считается от кромки)
const float PZ_U0 = 92.0f, PZ_U1 = 140.0f, PZ_D = 97.0f;            // Рыночная площадь на южном берегу: ровная, на высоте 0 (пол магазинов)
const float FOUNT_U = 116.0f, FOUNT_D = 68.0f;                      // фонтан на площади

const ShopDef SHOPS[NSHOP] = {
    {100.5f, 105.0f, -1.5708f, 3.5f, 3.0f, 3.0f, "pavilion", "Лавка у реки", "Grindelwald, Marktplatz 1", 118000, 7600000LL, 84, 1.25f},
    {113.0f, 104.0f, -1.5708f, 5.0f, 4.0f, 3.2f, "store", "Магазин на Рыночной площади", "Grindelwald, Marktplatz 2", 342000, 25800000LL, 92, 1.50f},
    {126.0f, 104.5f, -1.5708f, 4.0f, 3.5f, 3.0f, "store", "Сырная лавка у моста", "Grindelwald, Marktplatz 3", 236000, 16900000LL, 88, 1.35f},
};

// площадь: 1 на самой площади, плавно сходит на нет вокруг (d - отступ от середины реки к югу)
// шаг 5.53: деревня больше не стоит на ровной полке. Река с набережными тянется только до +-RIV_U: на западе она падает
// в долину водопадом со стены, на востоке срывается с уступа вниз. Берега идут в гору круче и неодинаково вдоль долины
const float RIV_U = 900.0f;
static float bankS(float u, int side) {
    return side > 0 ? 0.135f + 0.115f * fbm(u * 0.0031f + 4.0f, 1.7f, 2) : 0.085f + 0.080f * fbm(u * 0.0027f + 9.0f, 5.3f, 2);
}
// отроги и лощины поперёк долины: чем дальше от реки, тем они выше и глубже (у воды их нет)
static float spur(float u, float x, int side) {
    return std::min(0.045f * x, 12.0f) * 2.0f * (fbm(u * 0.0031f + 13.0f, side * 2.7f + 0.0009f * x, 2) - 0.5f);
}
// прибавка к подъёму берега: первые 8 м от набережной её нет, к 40 м набирает полный уклон
static float ramp(float x) { if (x <= 8.0f) return 0.0f; if (x >= 40.0f) return 16.0f + (x - 40.0f); const float q = x - 8.0f; return q * q / 64.0f; }
static float plazaK(float u, float d) {
    if (d < 0) return 0;
    const float du = std::max(std::max(PZ_U0 - u, u - PZ_U1), 0.0f), dd = std::max(d - PZ_D, 0.0f);
    return (1.0f - sstep(0.0f, 26.0f, du)) * (1.0f - sstep(0.0f, 20.0f, dd));
}
// земля без русла и дорог: dIn - отступ от середины реки (к югу положительный)
static float rawH(float u, float dIn) {
    const float v = dIn + riverV(u);
    const float d = dIn > 0 ? std::max(dIn - SHIFT, 0.0f) : std::min(dIn + SHIFT, 0.0f);
    float h;
    if (dIn >= 0) {                                                 // южный берег: терраса с деревней, выше - лесистые холмы
        // шаг 5.50: деревня многоуровневая - склон круче и идёт уступами (полка, подъём, снова полка), вдоль долины - бугры и лощины
        const float dd = std::min(d, 280.0f);
        h = 1.4f + 0.082f * dd + (bankS(u, 1) - 0.082f) * ramp(dd) + 3.0f * std::sin(dd * 0.052f - 0.6f) * sstep(25.0f, 70.0f, dd) + spur(u, dd, 1);
        if (d > 280) { float q = d - 280; h += q * q * 0.0004f / (1.0f + q * 0.0011f); }
        h += (fbm(u * 0.012f, v * 0.012f, 3) - 0.5f) * 7.0f * sstep(20, 130, d) + (fbm(u * 0.0052f + 11.0f, v * 0.0052f + 4.0f, 2) - 0.5f) * 18.0f * sstep(30, 150, d);
        const float w = sstep(250, 800, d);
        if (w > 0) {
            // шаг 5.49: деревня стоит на полке посреди склона. К югу гора поднимается дальше - лес, два пояса обрывов, вершины
            const float e = mE(u, v), rise = sstep(280, 2100, d);
            const float q = rise * 0.95f + 1.25f * w * e + cragQ(u, v) * w;
            float hills = 840.0f * rise + 1040.0f * w * e * (0.35f + 0.65f * rise);
            const float s1 = sstep(0.50f, 0.56f, q), s2 = sstep(0.90f, 0.96f, q), ck = cliffK(u, v);
            hills += ck * (150.0f * s1 + 110.0f * s2) + ck * (crag(u, v, s1) + crag(u + 300.0f, v, s2));
            if (hills < 0) hills *= 0.15f;
            h += hills;
        }
    } else {                                                        // северный берег: деревня на пологом лугу, лесистое подножие, обрыв плато
        const float t = -d;
        const float tt = std::min(t, 220.0f);
        h = 1.4f + 0.035f * tt + (bankS(u, -1) - 0.035f) * ramp(tt) + spur(u, tt, -1);
        h += (fbm(u * 0.015f, v * 0.015f, 3) - 0.5f) * 4.0f * sstep(15, 80, t);
        // шаг 5.53: северный берег - не луг перед обрывом, а склон с буграми; за ним лесистый гребень 10-25 м, дальше земля
        // спускается в большую долину - на 380 м, а не на 900, и без отвесной стены
        h += (fbm(u * 0.0068f + 2.0f, v * 0.0068f + 8.0f, 2) - 0.5f) * 17.0f * sstep(25, 120, t)
           + (5.0f + 18.0f * fbm(u * 0.0041f + 6.0f, 3.1f, 2)) * sstep(150, 270, t) * (1.0f - sstep(300, 480, t));
        const float w = sstep(250, 700, t);
        if (w > 0) {
            const float e = mE(u, v);
            const float fall = sstep(330, 1250, t), far = sstep(1500, 3300, t);
            const float q = fall + 0.55f * w * e * (1.0f - far) + cragQ(u, v) * w;
            float dh = -380.0f * fall + 220.0f * w * e * (0.25f + 0.75f * fall) * (1.0f - 0.6f * far);
            const float s1 = sstep(0.17f, 0.23f, q), s2 = sstep(0.56f, 0.62f, q), ck = cliffK(u, v);
            dh -= ck * (60.0f * s1 + 45.0f * s2);
            dh += 0.5f * ck * (crag(u, v, s1) + crag(u + 300.0f, v, s2));
            if (far > 0) {
                const float qf = far * 1.0f + 1.1f * e * far + cragQ(u, v);
                const float f1 = sstep(0.36f, 0.42f, qf), f2 = sstep(0.78f, 0.84f, qf), cf = cliffK(u + 900.0f, v - 400.0f);
                dh += 1050.0f * far + 520.0f * e * far + cf * (140.0f * f1 + 110.0f * f2) + cf * (crag(u, v, f1) + crag(u + 300.0f, v, f2));
            }
            h += dh;
        }
    }
    // шаг 5.53: концы долины. На западе её замыкает стена в 450-950 м; в стене кулуар, по нему в долину падает река.
    // На востоке долина обрывается уступом: за ним земля уходит вниз, в большую долину (на те же 380 м, что и к северу)
    if (u < -RIV_U - 60.0f) {
        const float ww = sstep(RIV_U + 60.0f, RIV_U + 800.0f, -u);
        const float e2 = fbm(u * 0.0011f + 7.0f, v * 0.0011f + 3.0f, 6) - 0.5f;
        const float vc = riverV(-RIV_U) + 0.22f * (-u - RIV_U), g = (v - vc) / 110.0f;
        h += ww * (430.0f + 520.0f * std::max(e2 + 0.30f, 0.0f)) * (1.0f - 0.50f * std::exp(-g * g))
           + ww * (1.0f - ww) * 220.0f * (ridged(u * 0.004f + 5.0f, v * 0.004f + 1.0f, 3) - 0.4f);
    }
    if (u < -RIV_U - 40.0f) {                                       // уступ в 90 м у самого конца реки: с него вода падает отвесно
        const float wob = 90.0f * (fbm(v * 0.0045f + 3.0f, 1.3f, 3) - 0.5f);
        // отвесная стена - только амфитеатром вокруг водопада (шаг 5.53: сплошная стена поперёк долины выглядела плотиной);
        // по сторонам она сходит на нет и переходит в обычный склон горы
        const float side = std::fabs(v - (riverV(-RIV_U) + 0.22f * (-u - RIV_U)));
        h += (55.0f + 75.0f * fbm(v * 0.006f + 1.0f, 2.2f, 2)) * (0.12f + 0.88f * (1.0f - sstep(110.0f, 420.0f, side))) * sstep(RIV_U + 88.0f + wob, RIV_U + 128.0f + wob, -u);
    }
    if (u > RIV_U + 40.0f) {
        const float ee = sstep(RIV_U + 40.0f, RIV_U + 760.0f, u) * (1.0f - sstep(120.0f, 700.0f, dIn));
        const float fallN = dIn < 0 ? sstep(330.0f, 1250.0f, -d) : 0.0f;      // к северу земля уже опущена - дважды не опускаем
        h -= 380.0f * std::max(0.0f, ee - fallN);
    }
    return h;
}
static float heightA(float u, float v) {
    const float d = v - riverV(u), ad = std::fabs(d);
    float h = rawH(u, d);
    // под улицами земля выровнена поперёк (иначе дорога лежала бы с боковым уклоном)
    if (d > 60 && d < 290) {
        if (std::fabs(u) < OUT_U + 30) {
            const float k = (1.0f - sstep(6.0f, 11.0f, std::fabs(d - street(u)))) * (1.0f - sstep(OUT_U, OUT_U + 30, std::fabs(u)));
            if (k > 0) h = mixf(h, rawH(u, street(u)), k);
        }
        if (u > LN_U0 - 20 && u < LN_U1 + 20) {
            const float k = (1.0f - sstep(3.2f, 7.0f, std::fabs(d - lane(u)))) * sstep(LN_U0 - 20, LN_U0, u) * (1.0f - sstep(LN_U1, LN_U1 + 20, u));
            if (k > 0) h = mixf(h, rawH(u, lane(u)), k);
        }
    } else if (d < -90 && d > -160 && u > NS_U0 - 20 && u < NS_U1 + 20) {
        const float k = (1.0f - sstep(3.2f, 7.0f, std::fabs(d - nst(u)))) * sstep(NS_U0 - 20, NS_U0, u) * (1.0f - sstep(NS_U1, NS_U1 + 20, u));
        if (k > 0) h = mixf(h, rawH(u, nst(u)), k);
    }
    float y = baseY(u) + h;
    const float pk = plazaK(u, d);
    if (pk > 0) y = mixf(y, 0.0f, pk);                              // Рыночная площадь: ровно на высоте 0
    // русло: ровное дно, берег обрывается под набережной (сама стенка и настил - отдельной сеткой, точно по линии реки)
    if (ad < RIVER_W + 0.5f || std::fabs(u) > RIV_U) { const float o = std::fabs(u) > RIV_U ? 6.0f * sstep(RIV_U, RIV_U + 20.0f, std::fabs(u)) : 0.0f;
        // шаг 5.50: за 1500 м русло сходит на нет - иначе оно прорезало бы хребты, замыкающие долину, щелью до края мира
        y = mixf(y, mixf(baseY(u) - 3.2f, y, sstep(RIVER_W - 3.0f, RIVER_W + 0.5f + o, ad)), 1.0f - (u < 0 ? sstep(RIV_U + 15.0f, RIV_U + 110.0f, -u) : sstep(RIV_U + 15.0f, RIV_U + 50.0f, u))); }
    return y;
}
// ------------------------------------------------------------------ шаг 5.52: карта высот
// Горы больше не считаются формулой в каждой точке. Формулы (heightA) дают только исходную форму: её размывает программа
// fastscapelib (tools/make_terrain.py) - вода стекает по склонам, собирается в ручьи и прорезает лощины, между ними остаются
// острые гребни. Итог записан в карту 1536 x 1536 (7,8 м на точку, 12 x 12 км). В деревне и вдоль реки земля прежняя
// (улицы, набережные и дома рассчитаны на неё): там вес карты нулевой, вокруг - плавный переход
static std::vector<float> gTM;
static int gTN = 0;
static float villageW(float u, float v) {
    const float d = v - riverV(u), au = std::fabs(u);
    return (1.0f - sstep(RIV_U + 60.0f, RIV_U + 260.0f, au)) * sstep(-470.0f, -340.0f, d) * (1.0f - sstep(440.0f, 580.0f, d));
}
static inline float tmAt(int i, int j) { return gTM[(size_t)std::clamp(j, 0, gTN - 1) * gTN + std::clamp(i, 0, gTN - 1)]; }
static float mapH(float u, float v) {
    // плавная выборка по 16 соседним точкам (кривая Катмулла-Рома): между точками карты нет изломов
    const float x = (u - TU0) / (TU1 - TU0) * gTN - 0.5f, y = (v - TV0) / (TV1 - TV0) * gTN - 0.5f;
    const float fx = std::floor(x), fy = std::floor(y), tx = x - fx, ty = y - fy;
    const int i = (int)fx, j = (int)fy;
    auto wgt = [](float t, float* w) {
        const float t2 = t * t, t3 = t2 * t;
        w[0] = -0.5f * t3 + t2 - 0.5f * t; w[1] = 1.5f * t3 - 2.5f * t2 + 1.0f; w[2] = -1.5f * t3 + 2.0f * t2 + 0.5f * t; w[3] = 0.5f * t3 - 0.5f * t2;
    };
    float wx[4], wy[4]; wgt(tx, wx); wgt(ty, wy);
    float h = 0;
    for (int b = 0; b < 4; b++) {
        const float r = wx[0] * tmAt(i - 1, j - 1 + b) + wx[1] * tmAt(i, j - 1 + b) + wx[2] * tmAt(i + 1, j - 1 + b) + wx[3] * tmAt(i + 2, j - 1 + b);
        h += wy[b] * r;
    }
    return h;
}
static float height0(float u, float v) {
    if (!gTN) return heightA(u, v);
    const float w = villageW(u, v);
    if (w >= 1.0f) return heightA(u, v);
    const float m = mapH(u, v);
    return w <= 0.0f ? m : mixf(m, heightA(u, v), w);
}
// ------------------------------------------------------------------ шаг 5.53: водопад и река за деревней
// Два русла. Западное: с гор по кулуару в стене, с уступа - отвесно в чашу у начала набережных. Восточное: с уступа за
// деревней вниз, в большую долину, и по ней до края карты. Вдоль каждого русла уровень воды только понижается (иначе
// вода текла бы в гору): где земля мешает, русло прорезает её. Земля в height() опущена до дна русла
struct Chan { std::vector<Vector2> p; std::vector<float> ws, dep, hw, mg, rg, lk; std::vector<Vector4> box; };      // rg - бурность (0 - озеро), lk - доля озера
static Chan gCh[2];
static bool gChOk = false;
static void finishChan(Chan& c, float (*kEnd)(float u)) {
    const int n = (int)c.p.size();
    c.ws.resize((size_t)n); c.dep.resize((size_t)n); c.hw.resize((size_t)n); c.mg.resize((size_t)n); c.rg.assign((size_t)n, 1.0f); c.lk.resize((size_t)n, 0.0f);
    float run = 1e9f;
    for (int i = 0; i < n; i++) {
        const float u = c.p[(size_t)i].x, v = c.p[(size_t)i].y, k = kEnd(u), r = std::max(std::fabs(u), std::fabs(v));
        const float ds = i ? std::hypot(u - c.p[(size_t)i - 1].x, v - c.p[(size_t)i - 1].y) : 0.0f;
        run = std::min(run - 0.004f * ds, height0(u, v) - 0.3f + 3.0f * k);
        c.ws[(size_t)i] = run; c.dep[(size_t)i] = 1.2f + 1.5f * k;
        c.mg[(size_t)i] = mixf(6.0f, 13.0f, sstep(1700.0f, 1900.0f, r)) + 13.0f * sstep(3100.0f, 3300.0f, r);
    }
    for (int i = 0; i < n; i += 16) {
        Vector4 b = {1e9f, 1e9f, -1e9f, -1e9f};
        for (int k = i; k < std::min(n, i + 17); k++) {
            const float e = c.hw[(size_t)k] + c.mg[(size_t)k] + 90.0f;
            b.x = std::min(b.x, c.p[(size_t)k].x - e); b.y = std::min(b.y, c.p[(size_t)k].y - e); b.z = std::max(b.z, c.p[(size_t)k].x + e); b.w = std::max(b.w, c.p[(size_t)k].y + e);
        }
        c.box.push_back(b);
    }
}
static float westV(float u) { return u < -RIV_U ? riverV(-RIV_U) + 0.22f * (-u - RIV_U) : riverV(u); }
static void initChan() {
    gChOk = true;
    for (Chan& c : gCh) { c.p.clear(); c.box.clear(); }
    {   Chan& c = gCh[0];
        for (float u = -2500.0f; u <= -RIV_U - 11.9f; u += 6.0f) c.p.push_back({u, westV(u)});
        c.hw.resize(c.p.size());
        for (size_t i = 0; i < c.p.size(); i++) c.hw[i] = mixf(15.0f, RIVER_W, sstep(-RIV_U - 105.0f, -RIV_U - 30.0f, c.p[i].x));
        std::vector<float> hw = c.hw;
        finishChan(c, [](float u) { return sstep(-RIV_U - 110.0f, -RIV_U - 60.0f, u); });
        c.hw = hw;
    }
    {   Chan& c = gCh[1];
        std::vector<Vector2> q;
        for (float u = RIV_U + 12.0f; u < 1200.0f; u += 24.0f) q.push_back({u, riverV(u)});
        const Vector2 ctl[] = {{1200, riverV(1200.0f)}, {1500, -20}, {1760, -260}, {2050, -900}, {2270, -1900}, {2300, -2600}, {2500, -3600}, {3500, -4200}, {5000, -4300}, {5960, -4020}};
        for (const Vector2& t : ctl) q.push_back(t);
        for (int it = 0; it < 3; it++) {                             // скругление углов ломаной
            std::vector<Vector2> r; r.push_back(q.front());
            for (size_t i = 0; i + 1 < q.size(); i++) {
                r.push_back({mixf(q[i].x, q[i + 1].x, 0.25f), mixf(q[i].y, q[i + 1].y, 0.25f)});
                r.push_back({mixf(q[i].x, q[i + 1].x, 0.75f), mixf(q[i].y, q[i + 1].y, 0.75f)});
            }
            r.push_back(q.back()); q.swap(r);
        }
        float left = 0;                                              // точки через 8 м
        c.p.push_back(q[0]);
        for (size_t i = 0; i + 1 < q.size(); i++) {
            const float L = std::hypot(q[i + 1].x - q[i].x, q[i + 1].y - q[i].y);
            float t = 8.0f - left;
            while (t <= L) { c.p.push_back({mixf(q[i].x, q[i + 1].x, t / L), mixf(q[i].y, q[i + 1].y, t / L)}); t += 8.0f; }
            left = L - (t - 8.0f);
        }
        std::vector<float> hw(c.p.size());
        for (size_t i = 0; i < c.p.size(); i++) {
            const float u = c.p[i].x, r = std::max(std::fabs(u), std::fabs(c.p[i].y));
            hw[i] = mixf(RIVER_W, 22.0f, sstep(RIV_U + 30.0f, RIV_U + 190.0f, u)) + 8.0f * sstep(1750.0f, 1950.0f, r) + 16.0f * sstep(3050.0f, 3300.0f, r);
        }
        // шаг 5.54: озеро в большой долине под восточным уступом (его видно от края деревни): на 1,2 км русло расходится
        // до 280 м, вода стоит ровно (уровень нижнего конца), река впадает в озеро порогом
        c.lk.assign(c.p.size(), 0.0f);
        for (size_t i = 0; i < c.p.size(); i++) {
            const float t = ((float)i - 150.0f) / 160.0f;
            if (t <= 0.0f || t >= 1.0f) continue;
            c.lk[i] = sstep(0.0f, 0.16f, t) * (1.0f - sstep(0.78f, 1.0f, t));
            hw[i] += 118.0f * c.lk[i] * (0.80f + 0.20f * std::sin(t * 9.0f + 0.8f));
        }
        c.hw = hw;
        finishChan(c, [](float u) { return 1.0f - sstep(RIV_U + 15.0f, RIV_U + 50.0f, u); });
        c.hw = hw;
        {   int i0 = -1, i1 = -1;
            for (int i = 0; i < (int)c.p.size(); i++) if (c.lk[(size_t)i] > 0.03f) { if (i0 < 0) i0 = i; i1 = i; }
            if (i0 >= 0) {
                for (int i = i0; i <= i1; i++) c.ws[(size_t)i] = c.ws[(size_t)i1];
                for (size_t i = 0; i < c.p.size(); i++) { c.dep[i] += 5.0f * c.lk[i]; c.rg[i] = 1.0f - c.lk[i]; }
                printf("SWISS lake: %d точек, уровень %.0f м, врезка у верхнего конца %.0f м\n", i1 - i0 + 1, c.ws[(size_t)i1], c.ws[(size_t)std::max(i0 - 1, 0)] - c.ws[(size_t)i1]);
            }
        }
    }
    printf("SWISS falls: запад %d точек, %.0f -> %.0f м; восток %d точек, %.0f -> %.0f м\n", (int)gCh[0].p.size(), gCh[0].ws.front(), gCh[0].ws.back(),
           (int)gCh[1].p.size(), gCh[1].ws.front(), gCh[1].ws.back());
}
// расстояние до оси русла; out - уровень воды, глубина, полуширина и запас ровного дна в ближайшей точке оси
static bool chanAt(const Chan& c, float u, float v, float& dist, float& ws, float& dep, float& hw, float& mg) {
    bool hit = false; float best = 1e18f;
    for (size_t b = 0; b < c.box.size(); b++) {
        const Vector4& bx = c.box[b];
        if (u < bx.x || u > bx.z || v < bx.y || v > bx.w) continue;
        const int i0 = (int)b * 16, i1 = std::min((int)c.p.size() - 1, i0 + 16);
        for (int i = i0; i < i1; i++) {
            const Vector2 a = c.p[(size_t)i], e = c.p[(size_t)i + 1];
            const float ex = e.x - a.x, ey = e.y - a.y, l2 = ex * ex + ey * ey;
            const float t = std::clamp(((u - a.x) * ex + (v - a.y) * ey) / l2, 0.0f, 1.0f);
            const float dx = u - a.x - t * ex, dy = v - a.y - t * ey, d2 = dx * dx + dy * dy;
            if (d2 < best) {
                best = d2; hit = true;
                ws = mixf(c.ws[(size_t)i], c.ws[(size_t)i + 1], t); dep = mixf(c.dep[(size_t)i], c.dep[(size_t)i + 1], t);
                hw = mixf(c.hw[(size_t)i], c.hw[(size_t)i + 1], t); mg = mixf(c.mg[(size_t)i], c.mg[(size_t)i + 1], t);
            }
        }
    }
    dist = std::sqrt(best);
    return hit;
}
// вода водопада или реки за деревней в этой точке: уровень воды (иначе -1e9)
float fallWater(float u, float v) {
    if (std::fabs(u) < RIV_U + 11.0f) return -1e9f;
    if (!gChOk) initChan();
    float d, ws, dep, hw, mg;
    for (const Chan& c : gCh) if (chanAt(c, u, v, d, ws, dep, hw, mg) && d < hw + 2.0f) return ws;
    return -1e9f;
}
// шаг 5.55: площадки под домами. Дом стоит полом на уровне земли у своего входа; там, где склон за домом выше пола, земля
// срезана (дом врезан в склон, как в настоящих горных деревнях), а где ниже - остаётся каменный цоколь.
struct Pad { float u, v, c, s, hw, hd, y; };
static std::vector<Pad> gPads;
static bool gPadsOn = false;
static const float PAD_M = 2.0f, PAD_SK = 4.5f, PAD_CELL = 24.0f;
static float gPadU0 = 0, gPadV0 = 0; static int gPadW = 0, gPadH = 0;
static std::vector<std::vector<unsigned short>> gPadGrid;
static void place();
static bool tourCorridor(int k, float x, float* u, float* v);      // шаг 5.61: точка на трассе полёта вертолёта (доля пути x)
static float heightRaw(float u, float v);
static float padCut(float u, float v, float h) {
    const int i = (int)std::floor((u - gPadU0) / PAD_CELL), j = (int)std::floor((v - gPadV0) / PAD_CELL);
    if (i < 0 || j < 0 || i >= gPadW || j >= gPadH) return h;
    for (unsigned short k : gPadGrid[(size_t)j * gPadW + i]) {
        const Pad& p = gPads[k];
        const float t = p.y - 0.06f;
        if (h <= t) continue;
        const float du = u - p.u, dv = v - p.v, lf = du * p.c + dv * p.s, lr = -du * p.s + dv * p.c;
        const float dx = std::max(std::fabs(lf) - p.hd - PAD_M, 0.0f), dz = std::max(std::fabs(lr) - p.hw - PAD_M, 0.0f), d = std::hypot(dx, dz);
        if (d >= PAD_SK) continue;
        const float q = d / PAD_SK, w = 1.0f - q * q * (3.0f - 2.0f * q);
        h = t + (h - t) * (1.0f - w);
    }
    return h;
}
static void padGrid() {
    gPadGrid.clear(); gPadW = gPadH = 0;
    if (gPads.empty()) return;
    float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
    for (const Pad& p : gPads) { const float R = std::hypot(p.hw, p.hd) + PAD_M + PAD_SK; u0 = std::min(u0, p.u - R); u1 = std::max(u1, p.u + R); v0 = std::min(v0, p.v - R); v1 = std::max(v1, p.v + R); }
    gPadU0 = u0; gPadV0 = v0; gPadW = (int)((u1 - u0) / PAD_CELL) + 1; gPadH = (int)((v1 - v0) / PAD_CELL) + 1;
    gPadGrid.assign((size_t)gPadW * gPadH, {});
    for (size_t k = 0; k < gPads.size(); k++) {
        const Pad& p = gPads[k]; const float R = std::hypot(p.hw, p.hd) + PAD_M + PAD_SK;
        for (int j = (int)((p.v - R - v0) / PAD_CELL); j <= (int)((p.v + R - v0) / PAD_CELL); j++)
            for (int i = (int)((p.u - R - u0) / PAD_CELL); i <= (int)((p.u + R - u0) / PAD_CELL); i++)
                if (i >= 0 && j >= 0 && i < gPadW && j < gPadH) gPadGrid[(size_t)j * gPadW + i].push_back((unsigned short)k);
    }
}
static bool gPlacedFwd();
// ------------------------------------------------------------------ шаг 5.58: горные туры - трассы, вырезанные в склонах
// Склоны вокруг деревни круты (в среднем 45 градусов): ни сесть вертолёту, ни проехать на лыжах. Поэтому две трассы
// (лыжный спуск и тропа к вершине) вырезаны в рельефе полками: вдоль оси высота задана, поперёк - ровно, по краям полка
// за TOUR_MG метров сходит в природный склон. Точки трасс - в swiss_tour_paths.h (их строит tools/make_tour_paths.py).
struct TP { float u, v, h, hw; };
#include "swiss_tour_paths.h"
static const int SKI_N = (int)(sizeof(SKI_P) / sizeof(TP)), HIKE_N = (int)(sizeof(HIKE_P) / sizeof(TP));
static const float TOUR_MG = 24.0f;
static bool gTourOff = false;                                        // SW_NOTOUR=1: рельеф без трасс (для tools/make_tour_paths.py)
struct TNear { float d, h, hw, s; int seg; float t; };               // до оси, высота полотна, половина ширины, путь вдоль оси, отрезок и доля на нём
struct TPath { const TP* p; int n; float bb[4]; std::vector<float> run; };
static TPath gTP[2];
static void tourInit() {
    if (gTP[0].p) return;
    gTourOff = std::getenv("SW_NOTOUR") != nullptr;
    gTP[0].p = SKI_P; gTP[0].n = SKI_N; gTP[1].p = HIKE_P; gTP[1].n = HIKE_N;
    for (TPath& t : gTP) {
        t.bb[0] = t.bb[1] = 1e9f; t.bb[2] = t.bb[3] = -1e9f; t.run.assign((size_t)t.n, 0.0f);
        for (int i = 0; i < t.n; i++) {
            t.bb[0] = std::min(t.bb[0], t.p[i].u); t.bb[1] = std::min(t.bb[1], t.p[i].v); t.bb[2] = std::max(t.bb[2], t.p[i].u); t.bb[3] = std::max(t.bb[3], t.p[i].v);
            if (i) t.run[(size_t)i] = t.run[(size_t)i - 1] + std::hypot(t.p[i].u - t.p[i - 1].u, t.p[i].v - t.p[i - 1].v);
        }
    }
}
static bool tourNear(int k, float u, float v, float reach, TNear& o) {
    tourInit();
    const TPath& t = gTP[k];
    if (u < t.bb[0] - reach || u > t.bb[2] + reach || v < t.bb[1] - reach || v > t.bb[3] + reach) return false;
    float best = reach * reach; bool ok = false;
    for (int i = 0; i + 1 < t.n; i++) {
        const TP& a = t.p[i]; const TP& b = t.p[i + 1];
        const float eu = b.u - a.u, ev = b.v - a.v, l2 = eu * eu + ev * ev;
        const float q = std::clamp(((u - a.u) * eu + (v - a.v) * ev) / l2, 0.0f, 1.0f), du = u - a.u - eu * q, dv = v - a.v - ev * q, d2 = du * du + dv * dv;
        if (d2 >= best) continue;
        best = d2; ok = true; o.seg = i; o.t = q; o.h = a.h + (b.h - a.h) * q; o.hw = a.hw + (b.hw - a.hw) * q; o.s = t.run[(size_t)i] + std::sqrt(l2) * q;
    }
    if (ok) o.d = std::sqrt(best);
    return ok;
}
// доля трассы в точке: 1 - на полотне, 0 - природный склон
static float tourW(float u, float v) {
    if (v < 800.0f || gTourOff) return 0.0f;
    float w = 0; TNear o;
    for (int k = 0; k < 2; k++) if (tourNear(k, u, v, 17.0f + TOUR_MG, o)) w = std::max(w, 1.0f - sstep(o.hw, o.hw + TOUR_MG, o.d));
    return w;
}
static float tourCut(float u, float v, float h) {
    if (v < 800.0f) return h;
    TNear o;
    for (int k = 0; k < 2; k++) if (tourNear(k, u, v, 17.0f + TOUR_MG, o)) h = mixf(h, o.h, 1.0f - sstep(o.hw, o.hw + TOUR_MG, o.d));
    return h;
}
float height(float u, float v) {
    if (!gPlacedFwd()) place();
    tourInit();
    const float h0 = heightRaw(u, v), h = gPadsOn ? padCut(u, v, h0) : h0;
    return gTourOff ? h : tourCut(u, v, h);
}
static float heightRaw(float u, float v) {
    float h = height0(u, v);
    if (std::fabs(u) < RIV_U + 11.0f) return h;
    if (!gChOk) initChan();
    float d, ws, dep, hw, mg;
    for (const Chan& c : gCh) if (chanAt(c, u, v, d, ws, dep, hw, mg)) h = std::min(h, ws - dep + std::max(0.0f, d - hw - mg) * 0.9f);
    return h;
}
bool hasTerrain() { return gTN > 0; }
bool loadTerrain(const std::string& assets) {
    if (gTN) return true;
    const std::string path = assets + "textures/swiss_height.png";
    Image im = LoadImage(path.c_str());
    if (!im.data || im.width != im.height || im.width < 64) { if (im.data) UnloadImage(im); printf("SWISS terrain: нет карты высот (%s), горы по формулам\n", path.c_str()); return false; }
    ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    const int n = im.width;
    const Color* px = (const Color*)im.data;
    // в файле лежит не сама высота, а её отличие от предсказания по трём соседям (так файл в несколько раз меньше);
    // числа 16-разрядные: R - младший байт, G - старший
    std::vector<unsigned short> q((size_t)n * n);
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        const Color c = px[(size_t)j * n + i];
        unsigned short r = (unsigned short)(c.r | (c.g << 8));
        const unsigned short a = i ? q[(size_t)j * n + i - 1] : 0, b = j ? q[(size_t)(j - 1) * n + i] : 0, d = (i && j) ? q[(size_t)(j - 1) * n + i - 1] : 0;
        q[(size_t)j * n + i] = (unsigned short)(r + a + b - d);
    }
    UnloadImage(im);
    gTM.resize((size_t)n * n);
    float lo = 1e9f, hi = -1e9f;
    for (size_t k = 0; k < q.size(); k++) { gTM[k] = T_OFF + T_STEP * q[k]; lo = std::min(lo, gTM[k]); hi = std::max(hi, gTM[k]); }
    gTN = n; gChOk = false;
    printf("SWISS terrain: карта высот %d x %d, %.2f м на точку, высоты %.0f..%.0f м\n", n, n, (TU1 - TU0) / n, lo, hi);
    return true;
}
bool dumpAnalytic(const char* path, int n) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    std::vector<float> row((size_t)n);
    for (int j = 0; j < n; j++) {
        const float v = TV0 + (j + 0.5f) * (TV1 - TV0) / n;
        for (int i = 0; i < n; i++) row[(size_t)i] = heightA(TU0 + (i + 0.5f) * (TU1 - TU0) / n, v);
        fwrite(row.data(), sizeof(float), (size_t)n, f);
    }
    fclose(f);
    printf("SWISS dump: %d x %d -> %s\n", n, n, path);
    return true;
}
Image terrainImage(int& n) {
    n = gTN;
    Image im = {0};
    if (!gTN) return im;
    im = GenImageColor(n, n, BLACK);
    Color* px = (Color*)im.data;
    const float cell = (TU1 - TU0) / n;
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        const float u = TU0 + (i + 0.5f) * cell, v = TV0 + (j + 0.5f) * cell;
        const float h = tmAt(i, j), gx = (tmAt(i + 1, j) - tmAt(i - 1, j)) / (2 * cell), gz = (tmAt(i, j + 1) - tmAt(i, j - 1)) / (2 * cell);
        const float il = 1.0f / std::sqrt(1.0f + gx * gx + gz * gz);
        // вогнутость в двух размерах: узкие промоины (соседние точки) и лощины шириной 30-50 м
        const float c1 = (tmAt(i + 1, j) + tmAt(i - 1, j) + tmAt(i, j + 1) + tmAt(i, j - 1) - 4 * h) / cell;
        const float c4 = (tmAt(i + 4, j) + tmAt(i - 4, j) + tmAt(i, j + 4) + tmAt(i, j - 4) - 4 * h) / (4 * cell);
        const float cv = 0.55f * c1 + 0.75f * c4;
        Color& c = px[(size_t)j * n + i];
        c.r = (unsigned char)std::clamp(127.5f - 127.5f * gx * il, 0.0f, 255.0f);
        c.g = (unsigned char)std::clamp(127.5f - 127.5f * gz * il, 0.0f, 255.0f);
        c.b = (unsigned char)std::clamp(127.5f + 127.5f * cv, 0.0f, 255.0f);
        c.a = (unsigned char)std::clamp(255.0f * (1.0f - villageW(u, v)) * (1.0f - tourW(u, v)), 0.0f, 255.0f);      // шаг 5.58: на трассах наклон - по сетке (полка ровная)
    }
    return im;
}
// подробная сетка (клетка 5 м): квадрат с деревней и полосы вдоль реки до края воды; дальше клетка 20 м.
// Крайние узлы подробной сетки лежат на грубой (иначе между сетками были бы щели): 1 - край идёт вдоль v, 2 - вдоль u
static bool fineAt(float u, float v) { return (std::fabs(u) < 600.0f && std::fabs(v) < 600.0f) || (std::fabs(u) < RIV_U && std::fabs(v) < 120.0f); }
static int fineEdge(float u, float v) {
    const float au = std::fabs(u), av = std::fabs(v), e = 0.01f;
    if (std::fabs(av - 600.0f) < e && au < 600.0f + e) return 2;
    if (std::fabs(au - 600.0f) < e && av > 120.0f - e && av < 600.0f + e) return 1;
    if (std::fabs(av - 120.0f) < e && au > 600.0f - e && au < RIV_U + e) return 2;
    if (std::fabs(au - RIV_U) < e && av < 120.0f + e) return 1;
    return 0;
}
static float snapH(float u, float v, int edge, float snap) {
    if (edge == 1) { const float a = std::floor(v / snap) * snap; return mixf(height(u, a), height(u, a + snap), (v - a) / snap); }
    const float a = std::floor(u / snap) * snap; return mixf(height(a, v), height(a + snap, v), (u - a) / snap);
}
static float nodeH(float u, float v, float G) {
    if (G < 10) { const int e = fineEdge(u, v); return e ? snapH(u, v, e, 10.0f) : height(u, v); }
    // шаг 5.52: три кольца - 10 м до 1800, 20 м до 3200, дальше 40 м; крайние узлы мелкой сетки лежат на более крупной
    const float edge = G < 15 ? 1800.0f : 3200.0f, snap = G < 15 ? 20.0f : 40.0f;
    if (std::fabs(std::fabs(u) - edge) < 0.01f) return snapH(u, v, 1, snap);
    if (std::fabs(std::fabs(v) - edge) < 0.01f) return snapH(u, v, 2, snap);
    return height(u, v);
}
// высота по самой сетке (та же диагональ, что у треугольников): дороги и игрок опираются на сетку,
// а не на гладкую функцию - иначе полотно местами уходило бы под землю
static float meshH(float u, float v) {
    const float G = fineAt(u, v) ? 5.0f : 10.0f;
    const float iu = std::floor(u / G), iv = std::floor(v / G), fu = u / G - iu, fv = v / G - iv;
    const float u0 = iu * G, v0 = iv * G, h00 = nodeH(u0, v0, G), h11 = nodeH(u0 + G, v0 + G, G);
    if (fv >= fu) { const float h01 = nodeH(u0, v0 + G, G); return h00 + (h11 - h01) * fu + (h01 - h00) * fv; }
    const float h10 = nodeH(u0 + G, v0, G); return h00 + (h10 - h00) * fu + (h11 - h10) * fv;
}
static int bridgeAt(float u, float d, float pad) {
    for (int i = 0; i < 2; i++) if (std::fabs(u - BR_U[i]) < BRIDGE_HW + pad && std::fabs(d) < BRIDGE_HL + pad) return i;
    return -1;
}
static bool onBridge(float u, float d, float pad) { return bridgeAt(u, d, pad) >= 0; }
// верх набережной: на 1,9 м выше воды; у Рыночной площади - вровень с ней
static float quayTop(float u, float d) { return mixf(baseY(u) + 1.4f, 0.0f, d > 0 ? plazaK(u, RIVER_W + 1.0f) : 0.0f); }
static float deckY(int i) { return baseY(BR_U[i]) + 1.4f + 0.12f; }
// поверхность, по которой ходят и на которой стоят вещи: сетка рельефа, у реки - настил набережной
static float surfY(float u, float v) {
    float y = std::fabs(u) < 1790.0f && std::fabs(v) < 1790.0f ? meshH(u, v) : height(u, v);
    const float d = v - riverV(u), s = std::fabs(d) - RIVER_W;
    if (s > -0.6f && s < QUAY && std::fabs(u) < RIV_U) y = std::max(y, mixf(quayTop(u, d), height(u, v), sstep(6.0f, QUAY, std::max(s, 0.5f))) + 0.05f);
    return y;
}
float floorY(float x, float z) {
    const float u = x - SX, v = z - SZ, d = v - riverV(u);
    float y = surfY(u, v);
    const int b = bridgeAt(u, d, 0.0f);
    if (b >= 0) y = std::max(y, deckY(b));
    return y;
}

// ------------------------------------------------------------------ дома
static std::vector<House> gHouses;
struct RockS { float u, v, r, flat; unsigned seed; int kind; };     // шаг 5.57: валуны (kind 0 - большой в горах, 1 - лесной)
static std::vector<RockS> gRocks;
static void rocksGen();
static void rocks(MeshBuilder& mb);
static bool gPlaced = false;
static bool gPlacedFwd() { return gPlaced; }
static V2 gStele = {0, 0};                 // синяя стела у вокзала (местные оси)
static std::string gPrompt;
static int gFly = 0;
static bool nearRoad(float u, float v, float pad) {
    const float d = v - riverV(u);
    if (std::fabs(u) < OUT_U + 5 && std::fabs(d - street(u)) < (std::fabs(u) < ST_U1 + 5 ? 5.6f : 3.4f) + pad) return true;
    if (u > LN_U0 - 5 && u < LN_U1 + 5 && std::fabs(d - lane(u)) < 2.6f + pad) return true;
    if (u > NS_U0 - 5 && u < NS_U1 + 5 && std::fabs(d - nst(u)) < 2.6f + pad) return true;
    for (float xu : X_U) if (std::fabs(u - xu) < 2.6f + pad && d > street(xu) - 2 && d < lane(xu) + 2) return true;
    for (float bu : BR_U) if (std::fabs(u - bu) < 3.4f + pad && d > nst(bu) - 2 && d < street(bu) + 2) return true;
    if (std::fabs(u - PZ_U1 + 3.0f) < 1.6f + pad && d > PZ_D - 6 && d < street(PZ_U1 - 3.0f) + 2) return true;      // дорожка с улицы на площадь
    return false;
}
static bool houseFits(float u, float v, float ang, float hw, float hd) {
    const float c = std::cos(ang), s = std::sin(ang);
    for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++) {
        const float lf = hd * i * 0.5f, lr = hw * j * 0.5f, pu = u + c * lf - s * lr, pv = v + s * lf + c * lr;
        if (nearRoad(pu, pv, 0.8f)) return false;
        if (std::fabs(pv - riverV(pu)) < RIVER_W + QUAY + 3.0f) return false;
        if (plazaK(pu, pv - riverV(pu)) > 0.02f) return false;      // площадь и откосы вокруг неё не застраиваются
    }
    for (const House& h : gHouses) if (std::hypot(h.x - SX - u, h.z - SZ - v) < std::hypot(h.hw, h.hd) + std::hypot(hw, hd) + 1.5f) return false;
    return true;
}
static void addHouse(float u, float v, float ang, float hw, float hd, int floors, int kind, int style, float maxDrop = 4.2f) {
    if (!houseFits(u, v, ang, hw, hd)) return;
    House h{SX + u, SZ + v, ang, hw, hd, 0, 0, floors, kind, style};
    const float c = std::cos(ang), s = std::sin(ang);
    float lo = 1e9f, hi = -1e9f;
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
        const float y = height(u + c * hd * i - s * hw * j, v + s * hd * i + c * hw * j);
        lo = std::min(lo, y); hi = std::max(hi, y);
    }
    h.y = hi; h.drop = hi - lo;
    if (h.drop > maxDrop) return;                                   // слишком крутое место: дом здесь не ставим
    // шаг 5.55: пол - на уровне земли у входа (перед серединой фасада), а не у самого высокого угла: дверь не висит над землёй
    h.y = std::clamp(height(u + c * (hd + 0.8f), v + s * (hd + 0.8f)), lo, hi); h.drop = h.y - lo;
    gPads.push_back({u, v, c, s, hw, hd, h.y});
    gHouses.push_back(h);
}
// шаг 5.58: дом «HELI · ALPIN» (вид 10) и вертолётная площадка (вид 11: дома нет, только ровная земля и разметка).
// Место ищется само: ровный луг в деревне, не на дороге и не у реки, поближе к мосту, куда привозит поезд
static void placeTour() {
    const float au = BRIDGE_U + 9.0f, ad = street(au);
    static const float EU[4] = {1, -1, 0, 0}, EV[4] = {0, 0, 1, -1};
    float best = 1e9f, bu = 0, bv = 0; int be = -1;
    auto drop = [](float u, float v, float R) { float lo = 1e9f, hi = -1e9f; for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++) { const float y = height(u + R * i * 0.5f, v + R * j * 0.5f); lo = std::min(lo, y); hi = std::max(hi, y); } return hi - lo; };
    auto inBox = [](float u, float v, float m) { const float d = v - riverV(u); return std::fabs(u) < PLAY_U - m && d > -PLAY_N + m && d < PLAY_S - m; };
    for (float u = -PLAY_U + 24.0f; u <= PLAY_U - 24.0f; u += 6.0f) for (float d = -PLAY_N + 24.0f; d <= PLAY_S - 24.0f; d += 6.0f) {
        const float v = riverV(u) + d;
        if (!houseFits(u, v, 0, 12.5f, 12.5f) || drop(u, v, 11.0f) > 1.9f) continue;
        for (int e = 0; e < 4; e++) {
            const float hu = u - EU[e] * 24.5f, hv = v - EV[e] * 24.5f;
            if (!inBox(hu, hv, 14.0f) || !houseFits(hu, hv, std::atan2(EV[e], EU[e]), 6.5f, 4.5f) || drop(hu, hv, 6.5f) > 3.0f) continue;
            const float sc = std::hypot(u - au, d - ad) + 0.4f * std::fabs(height(u, v) - height(hu, hv)) * 10.0f;
            if (sc < best) { best = sc; bu = u; bv = v; be = e; }
        }
    }
    if (be < 0) return;
    const float ang = std::atan2(EV[be], EU[be]);
    const size_t n0 = gHouses.size();
    addHouse(bu, bv, ang, 10.0f, 10.0f, 1, 11, 0, 2.6f);
    if (gHouses.size() == n0) return;
    addHouse(bu - EU[be] * 24.5f, bv - EV[be] * 24.5f, ang, 6.5f, 4.5f, 2, 10, 3, 4.0f);
}
static void place() {
    if (gPlaced) return;
    gPlaced = true;
    RNG rng(4517);
    auto facing = [](float u, float (*f)(float), int side) {       // куда смотрит фасад дома у улицы f: side +1 дом южнее улицы
        const float e = 1.0f, tv = (riverV(u + e) + f(u + e) - riverV(u - e) - f(u - e)) / (2 * e);
        float nu = tv, nv = -1.0f;                                  // перпендикуляр к улице, смотрит на север
        const float l = std::hypot(nu, nv); nu /= l; nv /= l;
        if (side < 0) { nu = -nu; nv = -nv; }
        return std::atan2(nv, nu);
    };
    // шаг 5.47: три помещения под магазин на Рыночной площади - первыми (пол на высоте 0, вход с площади)
    for (int i = 0; i < NSHOP; i++) gHouses.push_back(House{SX + SHOPS[i].u, SZ + SHOPS[i].v, SHOPS[i].ang, SHOPS[i].hw, SHOPS[i].hd, 0, 0, 2, 6, i});
    // вокзал у дороги к мосту, церковь и гостиница, остальное расставляется вокруг
    {   const float u = BRIDGE_U - 27.0f, ang = facing(u, street, -1), c = std::cos(ang), s = std::sin(ang);       // фасадом на юг, к улице
        addHouse(u - c * 14.0f, riverV(u) + street(u) - s * 14.0f, ang, 9.0f, 5.0f, 2, 4, 1, 6.0f);
        gStele = {u - c * 6.6f + s * 6.0f, riverV(u) + street(u) - s * 6.6f - c * 6.0f}; }
    { const float u = -62; addHouse(u, riverV(u) + street(u) + 26.0f, facing(u, street, 1), 4.6f, 10.0f, 2, 1, 0, 5.2f); }
    { const float u = 92; addHouse(u, riverV(u) + street(u) - 17.5f, facing(u, street, -1), 12.0f, 8.0f, 4, 2, 1); }
    for (int pass = 0; pass < 3; pass++) {
        float (*f)(float) = pass == 0 ? street : pass == 1 ? lane : nst;
        const float u0 = pass == 0 ? ST_U0 + 14 : pass == 1 ? LN_U0 + 10 : NS_U0 + 10, u1 = pass == 0 ? ST_U1 - 10 : pass == 1 ? LN_U1 - 10 : NS_U1 - 10;
        const float half = pass == 0 ? 3.25f + 2.6f : 2.25f + 1.6f;
        for (int side = -1; side <= 1; side += 2) {
            float u = u0 + rng.range(0, 8);
            while (u < u1) {
                // шаг 5.47: дома разные - обычные шале, большие дома с квартирами (вдоль улицы), крестьянские дома с сеновалом
                const float pick = rng.f();
                int kind = 0, floors = pass == 1 ? 2 : (rng.f() < 0.55f ? 3 : 2);
                float hw = rng.range(5.0f, 8.0f), hd = rng.range(4.6f, 6.2f);
                if (pick < 0.14f && pass != 1) { kind = 9; hw = rng.range(8.5f, 11.0f); hd = rng.range(5.4f, 6.4f); floors = rng.f() < 0.5f ? 4 : 3; }
                else if (pick < 0.30f) { kind = 8; hw = rng.range(6.5f, 8.5f); hd = rng.range(6.0f, 7.4f); floors = 2; }
                const float ang = facing(u, f, side), dist = half + hd + rng.range(0.3f, 2.2f);
                // дом стоит в сторону, обратную фасаду
                addHouse(u - std::cos(ang) * dist, riverV(u) + f(u) - std::sin(ang) * dist, ang, hw, hd, floors, kind, (int)rng.range(0, 59999.0f));
                u += hw * 2 + rng.range(4.0f, 11.0f);
            }
        }
    }
    // шаг 5.47: ряд домов вдоль каждой набережной, фасадами к реке (внизу лавки с навесами, наверху балконы)
    for (int side = -1; side <= 1; side += 2) {
        float u = -286.0f + rng.range(0, 6);
        while (u < 286.0f) {
            const float tv = (riverV(u + 1) - riverV(u - 1)) * 0.5f, l = std::hypot(1.0f, tv);
            const float ang = std::atan2(-side / l, side * tv / l);                 // фасад смотрит на реку
            const float pick = rng.f();
            int kind = 0, floors = rng.f() < 0.7f ? 3 : 2;
            float hw = rng.range(5.2f, 7.6f), hd = rng.range(4.6f, 5.8f);
            if (pick < 0.16f) { kind = 9; hw = rng.range(8.5f, 10.5f); hd = rng.range(5.4f, 6.2f); floors = rng.f() < 0.5f ? 4 : 3; }
            const float dist = (RIVER_W + QUAY + 3.4f) * l + hd + 0.45f * hw * std::fabs(tv) + rng.range(0.6f, 2.0f);
            addHouse(u - std::cos(ang) * dist, riverV(u) - std::sin(ang) * dist, ang, hw, hd, floors, kind, (int)rng.range(0, 59999.0f));
            u += hw * 2 + rng.range(3.0f, 9.0f);
        }
    }
    // одиночные шале на склонах по обе стороны долины, сараи и амбары на лугах
    for (int i = 0; i < 60; i++) {
        const float u = rng.range(-520, 520), d = rng.range(262, 515);
        addHouse(u, riverV(u) + d, -1.5708f + rng.range(-0.5f, 0.5f), rng.range(4.5f, 6.5f), rng.range(4.2f, 5.4f), 2, rng.f() < 0.2f ? 8 : 0, (int)rng.range(0, 59999.0f));
    }
    for (int i = 0; i < 110; i++) {
        const float u = rng.range(-560, 560), d = -rng.range(168, 405);
        addHouse(u, riverV(u) + d, 1.5708f + rng.range(-0.5f, 0.5f), rng.range(4.5f, 6.5f), rng.range(4.2f, 5.2f), 2, rng.f() < 0.2f ? 8 : 0, (int)rng.range(0, 59999.0f), 3.3f);
    }
    for (int i = 0; i < 26; i++) {
        const bool north = i % 2 == 0;
        const float u = rng.range(-520, 520) + (rng.range(0, 1) < 0.5f ? -1 : 1) * (north ? 0.0f : 300.0f), d = north ? -rng.range(176, 306) : rng.range(106, 246);
        const bool mazot = i % 3 == 0;
        if (mazot) addHouse(u, riverV(u) + d, (north ? 1.5708f : -1.5708f) + rng.range(-0.6f, 0.6f), rng.range(2.0f, 2.5f), rng.range(1.7f, 2.1f), 1, 7, (int)rng.range(0, 59999.0f), 2.2f);
        else addHouse(u, riverV(u) + d, (north ? 1.5708f : -1.5708f) + rng.range(-0.6f, 0.6f), rng.range(3.2f, 4.6f), rng.range(2.8f, 3.8f), 1, 3, (int)rng.range(0, 59999.0f), 3.6f);
    }
    // шаг 5.55: площадки готовы - дальше height() отдаёт землю со срезами. Соседний срез мог опустить землю у входа:
    // два прохода опускают пол следом, потом цоколь меряется по настоящей земле под домом
    placeTour();
    padGrid(); gPadsOn = true;
    for (int pass = 0; pass < 2; pass++)
        for (size_t k = 0; k < gPads.size(); k++) {
            Pad& p = gPads[k];
            const float yn = height(p.u + p.c * (p.hd + 0.8f), p.v + p.s * (p.hd + 0.8f));
            if (yn < p.y - 0.05f) { p.y = yn; gHouses[NSHOP + k].y = yn; }
        }
    for (size_t k = 0; k < gPads.size(); k++) {
        const Pad& p = gPads[k];
        float lo = 1e9f;
        for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++) lo = std::min(lo, height(p.u + p.c * p.hd * i * 0.5f - p.s * p.hw * j * 0.5f, p.v + p.s * p.hd * i * 0.5f + p.c * p.hw * j * 0.5f));
        gHouses[NSHOP + k].drop = std::max(0.0f, p.y - lo);
    }
    // дом, под которым соседний срез оставил цоколь выше 4,6 м, не строим (такой один)
    bool gone = false;
    for (size_t k = gPads.size(); k-- > 0;)
        if (gHouses[NSHOP + k].drop > 4.6f && gHouses[NSHOP + k].kind != 1 && gHouses[NSHOP + k].kind != 2 && gHouses[NSHOP + k].kind != 4 && gHouses[NSHOP + k].kind < 10) { gHouses.erase(gHouses.begin() + NSHOP + k); gPads.erase(gPads.begin() + k); gone = true; }
    if (gone) padGrid();
}
const std::vector<House>& houses() { place(); return gHouses; }

// шаг 5.54: снег в деревне настоящий - со своей картой, как в Самаре, Берлине и Пекине: сугробы у стен, валы вдоль улицы,
// следы, лопата. Земля здесь не плоская, поэтому вместе с картой снега идёт карта высот: сетка снега ложится по склону.
void addSnowZone(float cell) {
    place();
    snow::Zone z; z.cell = cell;
    float v0 = 1e9f, v1 = -1e9f;
    const float U = PLAY_U + 26.0f;
    for (float u = -U; u <= U; u += 10.0f) { v0 = std::min(v0, riverV(u) - PLAY_N - 26.0f); v1 = std::max(v1, riverV(u) + PLAY_S + 26.0f); }
    z.x0 = SX - U; z.x1 = SX + U; z.z0 = SZ + v0; z.z1 = SZ + v1;
    auto line = [&](float ua, float ub, float (*off)(float), float w, int cls) {
        snow::ZRoad r; r.w = w; r.cls = cls; r.lanes = 2;
        for (float u = std::max(ua, -U); u <= std::min(ub, U) + 0.01f; u += 4.0f) r.pts.push_back({SX + u, SZ + riverV(u) + off(u)});
        if (r.pts.size() >= 2) z.roads.push_back(std::move(r));
    };
    line(-OUT_U, OUT_U, street, 6.4f, 2);
    line(LN_U0, LN_U1, lane, 4.4f, 3);
    line(NS_U0, NS_U1, nst, 4.4f, 3);
    line(-U, U, [](float) { return RIVER_W + 4.5f; }, 7.0f, 3);          // набережные: утоптаны
    line(-U, U, [](float) { return -RIVER_W - 4.5f; }, 7.0f, 3);
    for (float xu : X_U) { snow::ZRoad r; r.w = 4.4f; r.cls = 3; r.pts = {{SX + xu, SZ + riverV(xu) + street(xu)}, {SX + xu, SZ + riverV(xu) + lane(xu)}}; z.roads.push_back(r); }
    for (float bu : BR_U) {
        snow::ZRoad r; r.w = 2.0f * BRIDGE_HW - 0.6f; r.cls = 3; r.bridge = true; r.pts = {{SX + bu, SZ + riverV(bu) - BRIDGE_HL}, {SX + bu, SZ + riverV(bu) + BRIDGE_HL}}; z.roads.push_back(r);
        snow::ZRoad a = r; a.bridge = false; a.w = 5.0f; a.pts = {{SX + bu, SZ + riverV(bu) + nst(bu)}, {SX + bu, SZ + riverV(bu) - BRIDGE_HL}}; z.roads.push_back(a);
        a.pts = {{SX + bu, SZ + riverV(bu) + BRIDGE_HL}, {SX + bu, SZ + riverV(bu) + street(bu)}}; z.roads.push_back(a);
    }
    for (const House& h : gHouses) {
        const float c = std::cos(h.ang), s = std::sin(h.ang);
        auto P = [&](float lf, float lr) { return V2{h.x + lf * c - lr * s, h.z + lf * s + lr * c}; };
        z.blds.push_back({{P(-h.hd, -h.hw), P(h.hd, -h.hw), P(h.hd, h.hw), P(-h.hd, h.hw)}});
    }
    {   // Рыночная площадь: утоптано
        const float pu = 116.0f, pd = RIVER_W + 26.0f, cv = SZ + riverV(pu) + pd;
        z.flat.push_back({{{SX + pu - 34, cv - 24}, {SX + pu + 34, cv - 24}, {SX + pu + 34, cv + 24}, {SX + pu - 34, cv + 24}}});
    }
    z.water = [](float x, float zz) { const float u = x - SX, d = zz - SZ - riverV(u); return std::fabs(d) < RIVER_W + 0.9f; };
    z.height = [](float x, float zz) {
        const float u = x - SX; float d = zz - SZ - riverV(u);
        if (std::fabs(d) < RIVER_W + 0.9f && !onBridge(u, d, 0.0f)) d = d < 0 ? -RIVER_W - 0.9f : RIVER_W + 0.9f;      // над водой - высота ближнего берега
        return floorY(x, SZ + riverV(u) + d);
    };
    snow::addZone(z);
}

static bool tubAt(float u, float v, float r);
static bool tourWalk(float u, float v, float r);
static bool tourSolid(float u, float v, float r);
bool blocked(float x, float z, float r) {
    place();
    const float u = x - SX, v = z - SZ, d = v - riverV(u);
    if (u < -PLAY_U || u > PLAY_U || d < -PLAY_N || d > PLAY_S) return !tourWalk(u, v, r);      // шаг 5.58: за деревней ходят только по трассам туров
    if (std::fabs(d) < RIVER_W + 0.5f + r && !onBridge(u, d, -r * 0.5f)) return true;          // река и парапет набережной: только по мостам
    for (float bu : BR_U) if (std::fabs(d) < BRIDGE_HL && std::fabs(std::fabs(u - bu) - BRIDGE_HW) < 0.25f + r) return true;     // перила
    if (std::hypot(u - gStele.x, v - gStele.z) < 0.45f + r) return true;                       // стела у вокзала
    if (tourSolid(u, v, r)) return true;                                                       // шаг 5.58: вертолёт и стойки туров
    if (std::hypot(u - FOUNT_U, d - FOUNT_D) < 2.3f + r) return true;                          // фонтан на площади
    if (tubAt(u, v, r)) return true;                                                           // тумбы с цветами
    rocksGen();
    for (const RockS& k : gRocks) if (std::fabs(u - k.u) < k.r + r && std::hypot(u - k.u, v - k.v) < k.r * 0.86f + r) return true;      // шаг 5.57: валуны
    for (const House& h : gHouses) {
        const float dx = x - h.x, dz = z - h.z, c = std::cos(h.ang), s = std::sin(h.ang);
        const float lf = dx * c + dz * s, lr = -dx * s + dz * c;
        if (h.kind == 6 || h.kind == 11) continue;                   // помещения под магазин: стены и дверь - у Shop (см. City::placeSwiss); 11 - вертолётная площадка
        const float pad = 0.25f;
        if (std::fabs(lf) < h.hd + pad + r && std::fabs(lr) < h.hw + pad + r) return true;
    }
    return false;
}
V2 arrival(float& yaw) {
    const float u = BRIDGE_U + 9.0f, v = riverV(u) + street(u);
    yaw = 0.35f;                                                    // лицом на север, к стене
    return {SX + u, SZ + v};
}

// ------------------------------------------------------------------ постройка сетки
static Vector3 add3(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
static Vector3 mul3(Vector3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }

// плоская накладка на стену в местных осях дома: середина (lf, y, lr), нормаль (nf, nr), ширина w, высота h
static void panel(MeshBuilder& mb, const Frame& F, float lf, float y, float lr, float nf, float nr, float w, float h, float off, int mat, Color c) {
    const Vector3 n = F.dir(nf, 0, nr), t = F.dir(-nr, 0, nf), o = F.at(lf + nf * off, y, lr + nr * off);
    const Vector3 a = add3(o, add3(mul3(t, -w / 2), {0, -h / 2, 0})), b = add3(o, add3(mul3(t, w / 2), {0, -h / 2, 0}));
    mb.set(L_3D, mat, c);
    mb.quad(a, b, {b.x, b.y + h, b.z}, {a.x, a.y + h, a.z}, {0, 1}, {w / 2, 1}, {w / 2, 1 - h / 2}, {0, 1 - h / 2}, n);
}
// то же с заданным куском текстуры: (u0, v0) - левый верхний угол, если смотреть снаружи, (u1, v1) - правый нижний
static void texPanel(MeshBuilder& mb, const Frame& F, float lf, float y, float lr, float nf, float nr, float w, float h, float off, int mat, Color c,
                     float u0, float v0, float u1, float v1) {
    const Vector3 n = F.dir(nf, 0, nr), t = F.dir(-nr, 0, nf), o = F.at(lf + nf * off, y, lr + nr * off);
    const Vector3 L = add3(o, add3(mul3(t, w / 2), {0, -h / 2, 0})), Rr = add3(o, add3(mul3(t, -w / 2), {0, -h / 2, 0}));     // t смотрит влево от зрителя
    mb.set(L_3D, mat, c);
    mb.quad(L, Rr, {Rr.x, Rr.y + h, Rr.z}, {L.x, L.y + h, L.z}, {u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}, n);
}
// окно или витрина, за стеклом которых шейдер рисует комнату. Текстура разбита на клетки 3,2 x 3,0 м (комната);
// yFloor - высота середины вставки над полом комнаты, x0 - где вставка начинается в клетке (метры); id - номер окна (у каждого своя комната)
static void glassPanel(MeshBuilder& mb, const Frame& F, float lf, float y, float lr, float nf, float nr, float w, float h, float off, int mat, int id,
                       float yFloor, float x0) {
    const int cu = (id * 7 + 3) % 64, cv = (id * 13 + id / 5) % 64;
    const float u0 = (cu + x0 / 3.2f) / 4.0f, u1 = (cu + (x0 + w) / 3.2f) / 4.0f;
    const float v0 = (cv + 1.0f - (yFloor + h / 2) / 3.0f) / 4.0f, v1 = (cv + 1.0f - (yFloor - h / 2) / 3.0f) / 4.0f;
    texPanel(mb, F, lf, y, lr, nf, nr, w, h, off, mat, C(255 - id % 5, 255 - (id / 5) % 5, 255 - (id / 25) % 5), u0, v0, u1, v1);
}
// шаг 5.47: кусок текстуры с прозрачностью (swiss_deco.png): полоса row между точками a и b (у земли), по высоте от yA до yB
static const float DECO_V[4][2] = {{6.0f, 250.0f}, {266.0f, 504.0f}, {516.0f, 764.0f}, {776.0f, 1020.0f}};
static void decoQuad(MeshBuilder& mb, Vector3 a, Vector3 b, float yA, float yB, int row, float u0, float u1, Vector3 n, Color c = WHITE) {
    mb.set(L_3D, M_SW_DECO, c);
    const float v0 = DECO_V[row][0] / 1024.0f, v1 = DECO_V[row][1] / 1024.0f;
    mb.quad({a.x, a.y + yA, a.z}, {b.x, b.y + yA, b.z}, {b.x, b.y + yB, b.z}, {a.x, a.y + yB, a.z}, {u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}, n);
}
// цветы в ящике между точками a и b: n - наружу, dep - глубина ящика (в сторону -n); type 0 красная герань, 1 петунии.
// Шаг 5.47: не плоская картинка, а объём - тёмная зелень внутри, три ряда цветов разной высоты (передний свисает наружу,
// задний наклонён к стене) и поперечные «кустики»; сверху и сбоку видно пышную шапку
static void flowerRow(MeshBuilder& mb, Vector3 a, Vector3 b, float yBase, float h, int type, Vector3 n, float dep) {
    const float L = std::hypot(b.x - a.x, b.z - a.z);
    if (L < 0.15f) return;
    const Vector3 t = {(b.x - a.x) / L, 0, (b.z - a.z) / L};
    const float uA = type * 0.5f + 0.004f, uSpan = 0.492f;
    auto slice = [&](float off, float lean, float y0, float y1, float uShift) {       // ряд вдоль ящика: низ сдвинут на off, верх - ещё на lean
        const int k = std::max(1, (int)std::ceil(L / 1.6f));
        for (int i = 0; i < k; i++) {
            const float t0 = (float)i / k, t1 = (float)(i + 1) / k, len = L / k;
            const Vector3 pa = {a.x + (b.x - a.x) * t0 + n.x * off, a.y, a.z + (b.z - a.z) * t0 + n.z * off}, pb = {a.x + (b.x - a.x) * t1 + n.x * off, a.y, a.z + (b.z - a.z) * t1 + n.z * off};
            const float w = len / 4.0f, u0 = uA + std::fmod(uShift + 0.13f * i, uSpan - w), u1 = u0 + w;       // 4 м на всю ширину текстуры: цветы не растянуты
            const float v0 = DECO_V[1][0] / 1024.0f, v1 = DECO_V[1][1] / 1024.0f;
            mb.set(L_3D, M_SW_DECO, WHITE);
            mb.quad({pa.x, pa.y + y0, pa.z}, {pb.x, pb.y + y0, pb.z}, {pb.x + n.x * lean, pb.y + y1, pb.z + n.z * lean}, {pa.x + n.x * lean, pa.y + y1, pa.z + n.z * lean},
                    {u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}, n);
        }
    };
    if (dep < 0.02f) { slice(0, 0, yBase, yBase + h, 0.0f); return; }
    // зелёная масса внутри (сквозь цветы не видно ящик и стену)
    mb.set(L_3D, M_WHITE, C(44, 86, 36));
    const Vector3 c0 = {a.x - n.x * dep * 0.92f, a.y, a.z - n.z * dep * 0.92f}, c1 = {b.x - n.x * dep * 0.92f, b.y, b.z - n.z * dep * 0.92f};
    const float yg = yBase + h * 0.56f;
    mb.quad({a.x - n.x * 0.04f, a.y + yg, a.z - n.z * 0.04f}, {b.x - n.x * 0.04f, b.y + yg, b.z - n.z * 0.04f}, {c1.x, c1.y + yg, c1.z}, {c0.x, c0.y + yg, c0.z}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 1, 0});
    slice(0.02f, 0.10f, yBase, yBase + h, 0.0f);                    // передний ряд свисает наружу
    slice(-dep * 0.50f, 0.03f, yBase + h * 0.22f, yBase + h * 1.24f, 0.21f);
    slice(-dep * 0.96f, -0.05f, yBase + h * 0.12f, yBase + h * 1.10f, 0.37f);
    // поперечные кустики через 0,3 м: с торца и сверху ряд тоже пышный
    const int m = std::max(2, (int)std::lround(L / 0.30f));
    const float v0 = DECO_V[1][0] / 1024.0f, v1 = (DECO_V[1][0] + 0.60f * (DECO_V[1][1] - DECO_V[1][0])) / 1024.0f;
    mb.set(L_3D, M_SW_DECO, WHITE);
    for (int i = 0; i <= m; i++) {
        const float q = (float)i / m, sk = ((i * 7) % 5 - 2) * 0.035f;      // чуть вразнобой
        const Vector3 p = {a.x + (b.x - a.x) * q, a.y, a.z + (b.z - a.z) * q};
        const float cw = (dep + 0.10f) / 4.0f, u0 = uA + std::fmod(0.071f * i + 0.05f, uSpan - cw), u1 = u0 + cw, yt = yBase + h * (1.02f + 0.18f * ((i * 3) % 4) / 3.0f);
        const Vector3 f0 = {p.x + n.x * 0.10f + t.x * sk, p.y, p.z + n.z * 0.10f + t.z * sk}, f1 = {p.x - n.x * dep - t.x * sk, p.y, p.z - n.z * dep - t.z * sk};
        mb.quad({f0.x, f0.y + yBase + h * 0.30f, f0.z}, {f1.x, f1.y + yBase + h * 0.30f, f1.z}, {f1.x, f1.y + yt, f1.z}, {f0.x, f0.y + yt, f0.z}, {u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}, t);
    }
}
// двускатная крыша: конёк вдоль lf, свесы; y2 - верх стен, k - уклон. rich - с коньковой доской, ветровыми досками и торцами балок под свесом
static float gable(MeshBuilder& mb, const Frame& F, float hd, float hw, float y2, float k, float ov, float og, Color roof, Color wood, bool rich = false) {
    const float yr = y2 + hw * k, ye = y2 - ov * k, f0 = -hd - og, f1 = hd + og;
    for (int s = -1; s <= 1; s += 2) {
        const float r = s * (hw + ov);
        const Vector3 a = F.at(f0, ye, r), b = F.at(f1, ye, r), c = F.at(f1, yr, 0), d = F.at(f0, yr, 0);
        const Vector3 up = Vector3Normalize(F.dir(0, 1, s * k));
        mb.set(L_3D, M_ROOF, roof);
        mb.quad(a, b, c, d, {0, 0}, {(f1 - f0) / 3, 0}, {(f1 - f0) / 3, (hw + ov) / 3}, {0, (hw + ov) / 3}, up);
        mb.set(L_3D, M_WOOD, wood);                                   // подшивка свеса снизу
        const Vector3 lo = {0, -0.16f, 0};
        mb.quad(add3(a, lo), add3(b, lo), add3(c, lo), add3(d, lo), {0, 0}, {4, 0}, {4, 2}, {0, 2}, Vector3Negate(up));
        mb.quad(a, b, add3(b, lo), add3(a, lo), {0, 0}, {4, 0}, {4, 0.1f}, {0, 0.1f}, F.dir(0, 0, (float)s));       // доска по краю свеса
        if (rich) for (int e = -1; e <= 1; e += 2) {                 // ветровая доска по краю фронтона
            const float lf = e > 0 ? f1 : f0;
            const Vector3 p = F.at(lf, ye, r), q = F.at(lf, yr, 0), dn = {0, -0.26f, 0};
            mb.set(L_3D, M_WOOD, C(std::min(255, wood.r + 70), std::min(255, wood.g + 62), std::min(255, wood.b + 50)));
            mb.quad(p, q, add3(q, dn), add3(p, dn), {0, 0}, {2, 0}, {2, 0.15f}, {0, 0.15f}, F.dir((float)e, 0, 0));
        }
    }
    for (int s = -1; s <= 1; s += 2) {                               // фронтоны
        const float lf = s * (hd + 0.12f);
        mb.set(L_3D, M_WOOD, wood);
        mb.tri(F.at(lf, y2, -hw - 0.12f), F.at(lf, y2, hw + 0.12f), F.at(lf, y2 + (hw + 0.12f) * k, 0), {0, 0}, {hw, 0}, {hw / 2, hw * k / 2}, F.dir((float)s, 0, 0));
        if (rich && og > 0.5f) {                                      // торцы балок (прогонов) под свесом: у конька и у стен
            const float a0 = s > 0 ? hd : -hd - og + 0.12f, a1 = s > 0 ? hd + og - 0.12f : -hd;
            mb.set(L_3D, M_WOOD, C(wood.r * 4 / 5, wood.g * 4 / 5, wood.b * 4 / 5));
            mb.box(F, a0, yr - 0.46f, -0.10f, a1, yr - 0.24f, 0.10f, 1.5f, true);
            for (int e = -1; e <= 1; e += 2) mb.box(F, a0, y2 - 0.34f, e * (hw - 0.02f) - 0.09f, a1, y2 - 0.14f, e * (hw - 0.02f) + 0.09f, 1.5f, true);
        }
    }
    if (rich) { mb.set(L_3D, M_ROOF, C(roof.r * 3 / 4, roof.g * 3 / 4, roof.b * 3 / 4)); mb.box(F, f0, yr - 0.05f, -0.16f, f1, yr + 0.07f, 0.16f, 2.0f); }      // конёк
    return yr;
}

static void padMark(MeshBuilder& mb, float u, float v, float y, float ang, float R);
static void chalet(MeshBuilder& mb, const House& H, int hid) {
    if (H.kind == 11) { padMark(mb, H.x - SX, H.z - SZ, H.y + 0.03f, H.ang, 8.5f); return; }      // шаг 5.58: вертолётная площадка - только разметка
    const Frame F(H.x, H.z, H.ang, 1, H.y);
    const float hw = H.hw, hd = H.hd, FH = 2.75f, y0 = 0.25f;
    const float uH = H.x - SX, vH = H.z - SZ, dH = vH - riverV(uH);
    const bool rich = std::fabs(uH) < PLAY_U + 50 && dH > -PLAY_N - 70 && dH < PLAY_S + 70;       // вдали от прогулки - без мелочей
    const int st = H.style;
    // тёмное бурое дерево, серый сланец и терракота - как в Гриндельвальде
    static const Color WOODS[8] = {C(118, 80, 50), C(100, 66, 42), C(136, 96, 60), C(92, 62, 42), C(126, 86, 50), C(108, 76, 54), C(150, 110, 72), C(84, 58, 44)};
    static const Color ROOFS[7] = {C(120, 110, 104), C(196, 104, 72), C(104, 96, 96), C(178, 92, 64), C(136, 122, 110), C(150, 84, 62), C(96, 78, 66)};
    static const Color SHUT[7] = {C(206, 160, 70), C(72, 124, 76), C(168, 56, 48), C(214, 170, 80), C(70, 104, 140), C(132, 90, 58), C(224, 222, 214)};
    const Color wood = H.kind == 3 || H.kind == 7 ? C(104 + st % 20, 74 + st % 14, 50) : WOODS[st % 8], roof = H.kind == 1 ? C(132, 70, 56) : ROOFS[(st / 8) % 7];
    const Color plaster = H.kind == 1 ? C(244, 240, 230) : H.kind == 4 ? C(236, 214, 170) : ((st / 56) % 3 == 0 ? C(240, 232, 214) : (st / 56) % 3 == 1 ? C(248, 246, 240) : C(232, 224, 200));
    const Color shut = SHUT[(st / 168) % 7], stoneC = C(236, 232, 226), dark = C(wood.r * 3 / 4, wood.g * 3 / 4, wood.b * 3 / 4);
    const int flowerType = (st / 5) % 2;
    int wi = hid * 31;                                              // номер окна: у каждого своя комната за стеклом
    // стороны дома: 0 фасад (+lf), 1 зад, 2 правая (+lr), 3 левая; t - вдоль стены, out - наружу от неё
    auto fp = [&](int side, float t, float out, float& lf, float& lr) {
        switch (side) { case 0: lf = hd + out; lr = t; break; case 1: lf = -hd - out; lr = -t; break; case 2: lf = -t; lr = hw + out; break; default: lf = t; lr = -hw - out; }
    };
    auto nrm = [](int side, float& nf, float& nr) { nf = side == 0 ? 1.0f : side == 1 ? -1.0f : 0.0f; nr = side == 2 ? 1.0f : side == 3 ? -1.0f : 0.0f; };
    auto at = [&](int side, float t, float out, float y) { float lf, lr; fp(side, t, out, lf, lr); return F.at(lf, y, lr); };
    auto half = [&](int side) { return side < 2 ? hw : hd; };
    auto fbox = [&](int side, float t0, float t1, float o0, float o1, float ya, float yb, float uvS, bool bottom) {
        float a, b, c, d; fp(side, t0, o0, a, b); fp(side, t1, o1, c, d);
        mb.box(F, std::min(a, c), ya, std::min(b, d), std::max(a, c), yb, std::max(b, d), uvS, bottom);
    };
    auto ground = [&](int side, float t, float out) {               // высота земли у стены (в осях дома)
        const Vector3 p = at(side, t, out, 0); return surfY(p.x - SX, p.z - SZ) - H.y;
    };
    auto normal = [&](int side) { float nf, nr; nrm(side, nf, nr); return F.dir(nf, 0, nr); };
    // окно шале: рама, переплёт и стекло - один кусок текстуры, за стеклом комната; по бокам ставни с ламелями, под окном ящик с цветами
    auto window = [&](int side, float t, float y, float e, bool sh, bool flowers) {
        float lf, lr, nf, nr; fp(side, t, e, lf, lr); nrm(side, nf, nr);
        glassPanel(mb, F, lf, y, lr, nf, nr, 1.24f, 1.38f, 0.07f, M_SW_WIN, wi++, 1.45f, 1.6f - 0.62f);
        if (sh) for (int s = -1; s <= 1; s += 2) panel(mb, F, lf - nr * s * 0.86f, y, lr + nf * s * 0.86f, nf, nr, 0.42f, 1.38f, 0.07f, M_SHUTTER, shut);
        if (rich) {                                                 // шаг 5.55: окно объёмное - наличник выступает перед стеклом, снизу подоконная доска
            mb.set(L_3D, M_WOOD, dark);
            fbox(side, t - 0.685f, t - 0.615f, e, e + 0.125f, y - 0.69f, y + 0.69f, 1.0f, false);
            fbox(side, t + 0.615f, t + 0.685f, e, e + 0.125f, y - 0.69f, y + 0.69f, 1.0f, false);
            fbox(side, t - 0.72f, t + 0.72f, e, e + 0.15f, y + 0.69f, y + 0.775f, 1.0f, true);
            mb.set(L_3D, M_WOOD, C(std::min(255, dark.r + 46), std::min(255, dark.g + 40), std::min(255, dark.b + 34)));
            fbox(side, t - 0.74f, t + 0.74f, e, e + 0.19f, y - 0.75f, y - 0.69f, 1.0f, true);
        }
        if (flowers && rich) {
            const float yb = y - 0.69f;
            mb.set(L_3D, M_WOOD, C(84, 58, 40)); fbox(side, t - 0.62f, t + 0.62f, e + 0.04f, e + 0.26f, yb - 0.20f, yb - 0.02f, 1.0f, true);
            flowerRow(mb, at(side, t - 0.66f, e + 0.28f, 0), at(side, t + 0.66f, e + 0.28f, 0), yb - 0.22f, 0.50f, flowerType, normal(side), 0.24f);
        }
    };
    // балкон вдоль стены: настил, резная балюстрада, перила, цветы
    auto balcony = [&](int side, float t0, float t1, float yb, float dep, float e, bool flowers) {
        mb.set(L_3D, M_WOOD, wood); fbox(side, t0, t1, e, e + dep, yb - 0.14f, yb, 1.5f, true);
        const Vector3 n = normal(side), a = at(side, t0, e + dep - 0.04f, 0), b = at(side, t1, e + dep - 0.04f, 0);
        const Color bc = C(std::min(255, wood.r * 2 + 10), std::min(255, wood.g * 2 + 26), std::min(255, wood.b * 2 + 40));
        decoQuad(mb, a, b, yb, yb + 1.0f, 0, 0.0f, (t1 - t0) / 4.0f, n, bc);
        decoQuad(mb, at(side, t0 + 0.03f, e, 0), a, yb, yb + 1.0f, 0, 0.0f, dep / 4.0f, Vector3Negate(mul3(Vector3Subtract(b, a), 1.0f / std::max(0.01f, t1 - t0))), bc);
        decoQuad(mb, at(side, t1 - 0.03f, e, 0), b, yb, yb + 1.0f, 0, 0.0f, dep / 4.0f, mul3(Vector3Subtract(b, a), 1.0f / std::max(0.01f, t1 - t0)), bc);
        if (!rich) return;
        mb.set(L_3D, M_WOOD, dark);
        fbox(side, t0, t1, e + dep - 0.10f, e + dep + 0.02f, yb + 0.97f, yb + 1.05f, 1.5f, true);
        for (float t : {t0 + 0.05f, t1 - 0.05f}) fbox(side, t - 0.05f, t + 0.05f, e + dep - 0.10f, e + dep, yb, yb + 0.97f, 1.5f, false);
        if (flowers) flowerRow(mb, at(side, t0 + 0.25f, e + dep + 0.10f, 0), at(side, t1 - 0.25f, e + dep + 0.10f, 0), yb + 0.66f, 0.52f, flowerType, n, 0.22f);
    };
    auto awning = [&](float f, float yTop, float r0, float r1, Color aw) {
        const Vector3 a = F.at(f, yTop, r0), b = F.at(f, yTop, r1), c = F.at(f + 1.7f, yTop - 0.5f, r1), d = F.at(f + 1.7f, yTop - 0.5f, r0);
        mb.set(L_3D, M_WHITE, aw);
        mb.quad(a, b, c, d, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 1, 0}); mb.quad(a, b, c, d, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
        const Vector3 lo = {0, -0.22f, 0};                           // оборка по переднему краю
        mb.quad(d, c, add3(c, lo), add3(d, lo), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0));
    };
    auto firewood = [&](int side, float t0, float t1) {             // поленница под свесом крыши
        const float g = std::min(ground(side, t0, 0.3f), ground(side, t1, 0.3f)) - 0.05f, top = std::max(g + 1.0f, y0 + 1.15f);
        mb.set(L_3D, M_WOOD, C(70, 50, 36)); fbox(side, t0, t1, 0.0f, 0.44f, g, top, 1.0f, false);
        decoQuad(mb, at(side, t0, 0.455f, 0), at(side, t1, 0.455f, 0), g, top, 2, 0.0f, (t1 - t0) / 4.0f, normal(side));
    };
    auto steps = [&](int side, float t, float w) {                  // крыльцо: две каменные ступени до земли
        const float g = ground(side, t, 1.0f) - 0.3f;
        mb.set(L_3D, M_SW_STONE, stoneC);
        fbox(side, t - w, t + w, 0.0f, 0.75f, g, y0, 1.6f, false);
        fbox(side, t - w - 0.15f, t + w + 0.15f, 0.75f, 1.25f, g, std::max(g + 0.05f, y0 - 0.19f), 1.6f, false);
    };

    if (H.kind == 6) {
        // шаг 5.47: помещение под магазин. Стены первого этажа с дверью и витринами строит Shop (их можно менять),
        // здесь - всё, что выше потолка: пояс под вывеску, мансарда из тёмного дерева, крыша, балкон с цветами
        const ShopDef& S = SHOPS[st % NSHOP];
        const float yc = S.ceil, yb = yc + 0.92f;
        mb.set(L_3D, M_WOOD, C(92, 62, 42)); mb.box(F, -hd - 0.10f, yc, -hw - 0.10f, hd + 0.10f, yb, hw + 0.10f, 1.5f, true);
        mb.set(L_3D, M_WHITE, C(238, 232, 220)); mb.box(F, -hd - 0.16f, yb - 0.10f, -hw - 0.16f, hd + 0.16f, yb + 0.04f, hw + 0.16f, 1.0f, true);     // светлый карниз
        const Color w2 = WOODS[(st * 3 + 1) % 8], r2 = ROOFS[(st * 2 + 1) % 7], d2 = C(w2.r * 3 / 4, w2.g * 3 / 4, w2.b * 3 / 4);
        if (st % NSHOP == 0) {                                       // лавка: низкая крыша с большим свесом над входом
            gable(mb, F, hd, hw, yb, 0.46f, 0.9f, 1.9f, r2, d2, true);
            panel(mb, F, hd + 0.12f, yb + 0.85f, 0, 1, 0, 0.9f, 0.9f, 0.06f, M_WHITE, C(240, 236, 226));
            panel(mb, F, hd + 0.12f, yb + 0.85f, 0, 1, 0, 0.66f, 0.66f, 0.09f, M_WHITE, C(52, 62, 78));
        } else {
            const float y2 = yb + 2.6f;
            mb.set(L_3D, M_WOOD, w2); mb.box(F, -hd - 0.12f, yb, -hw - 0.12f, hd + 0.12f, y2, hw + 0.12f, 1.5f);
            const bool across = st % NSHOP == 2;
            if (!across) gable(mb, F, hd, hw, y2, 0.42f, 1.3f, 1.7f, r2, d2, true);
            else { const Frame F2(H.x, H.z, H.ang + 1.5708f, 1, H.y); gable(mb, F2, hw, hd, y2, 0.50f, 1.5f, 1.1f, r2, d2, true); }
            const int nw = std::max(2, (int)(2 * hw / 2.9f));
            for (int i = 0; i < nw; i++) { const float t = -hw + (i + 0.5f) * (2 * hw / nw); window(0, t, yb + 1.45f, 0.12f, true, false); window(1, t, yb + 1.45f, 0.12f, true, true); }
            for (int s2 = 2; s2 <= 3; s2++) window(s2, 0, yb + 1.45f, 0.12f, true, true);
            balcony(0, -hw - 0.1f, hw + 0.1f, yb + 0.02f, 1.05f, 0.12f, true);
            mb.set(L_3D, M_PLASTER, C(226, 220, 208)); mb.box(F, -hd * 0.4f - 0.35f, y2, hw * 0.4f, -hd * 0.4f + 0.35f, y2 + hw * 0.42f + 0.6f, hw * 0.4f + 0.7f, 2.0f);
        }
        return;
    }
    mb.set(L_3D, M_SW_STONE, stoneC); mb.box(F, -hd - 0.1f, -H.drop - 0.6f, -hw - 0.1f, hd + 0.1f, y0, hw + 0.1f, 1.6f);       // цоколь из камня до земли
    if (H.kind == 3) {                                              // сарай: сруб, крыша с камнями, ворота и люк сеновала
        mb.set(L_3D, M_WOOD, wood); mb.box(F, -hd, y0, -hw, hd, y0 + 2.4f, hw, 1.5f);
        const float yr = gable(mb, F, hd, hw, y0 + 2.4f, 0.5f, 0.7f, 0.7f, C(112, 104, 100), wood, rich);
        panel(mb, F, hd, y0 + 1.0f, 0, 1, 0, 1.6f, 2.0f, 0.07f, M_WOOD, C(80, 56, 40));
        panel(mb, F, hd + 0.12f, y0 + 2.4f + (yr - y0 - 2.4f) * 0.42f, 0, 1, 0, 0.8f, 0.7f, 0.06f, M_WOOD, C(64, 46, 34));
        if (rich) { firewood(st % 2 ? 2 : 3, -hd * 0.7f, hd * 0.5f);
            mb.set(L_3D, M_SW_STONE, C(200, 196, 190));              // камни прижимают дранку
            for (int i = 0; i < 6; i++) { const float lf = -hd + (i / 2 + 0.6f) * (2 * hd / 3.0f), r = (i % 2 ? 1 : -1) * hw * 0.55f, y = y0 + 2.4f + (hw - std::fabs(r)) * 0.5f;
                mb.box(F, lf - 0.22f, y - 0.05f, r - 0.2f, lf + 0.22f, y + 0.22f, r + 0.2f, 0.8f); } }
        return;
    }
    if (H.kind == 7) {                                              // амбар на каменных столбах с плоскими плитами (от мышей)
        const float yp = y0 + 0.75f;
        for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2) {
            mb.set(L_3D, M_SW_STONE, C(214, 210, 204)); mb.box(F, a * (hd - 0.3f) - 0.18f, y0, b * (hw - 0.3f) - 0.18f, a * (hd - 0.3f) + 0.18f, yp - 0.1f, b * (hw - 0.3f) + 0.18f, 0.8f);
            mb.box(F, a * (hd - 0.3f) - 0.42f, yp - 0.1f, b * (hw - 0.3f) - 0.42f, a * (hd - 0.3f) + 0.42f, yp, b * (hw - 0.3f) + 0.42f, 0.8f, true);
        }
        mb.set(L_3D, M_WOOD, C(wood.r * 4 / 5, wood.g * 4 / 5, wood.b * 4 / 5)); mb.box(F, -hd, yp, -hw, hd, yp + 2.2f, hw, 1.2f, true);
        gable(mb, F, hd, hw, yp + 2.2f, 0.42f, 0.6f, 0.8f, C(108, 100, 98), dark, rich);
        panel(mb, F, hd, yp + 0.95f, 0, 1, 0, 0.9f, 1.7f, 0.06f, M_WOOD, C(70, 50, 36));
        mb.set(L_3D, M_WOOD, dark); mb.box(F, hd + 0.05f, y0 - 0.1f, -0.5f, hd + 0.75f, yp - 0.35f, 0.5f, 1.0f); mb.box(F, hd + 0.05f, yp - 0.35f, -0.5f, hd + 0.40f, yp, 0.5f, 1.0f);    // ступени
        return;
    }
    if (H.kind == 1) {                                              // церковь: белый неф, колокольня со шпилем
        mb.set(L_3D, M_SW_STONE, stoneC); mb.box(F, -hd - 0.1f, -H.drop - 0.6f, -hw - 0.1f, hd + 2.0f * 2.3f - 0.5f, y0, hw + 0.1f, 1.6f);       // шаг 5.55: цоколь до земли
        mb.set(L_3D, M_PLASTER, plaster); mb.box(F, -hd, y0, -hw, hd, y0 + 6.5f, hw, 2.0f);
        gable(mb, F, hd, hw, y0 + 6.5f, 1.0f, 0.5f, 0.3f, roof, C(120, 86, 60), true);
        mb.set(L_3D, M_PLASTER, plaster); mb.tri(F.at(hd, y0 + 6.5f, -hw), F.at(hd, y0 + 6.5f, hw), F.at(hd, y0 + 6.5f + hw, 0), {0, 0}, {2, 0}, {1, 2}, F.dir(1, 0, 0));
        mb.tri(F.at(-hd, y0 + 6.5f, -hw), F.at(-hd, y0 + 6.5f, hw), F.at(-hd, y0 + 6.5f + hw, 0), {0, 0}, {2, 0}, {1, 2}, F.dir(-1, 0, 0));
        const float tw = 2.3f, tf = hd + tw - 0.6f, th = 17.0f;
        mb.set(L_3D, M_PLASTER, plaster); mb.box(F, tf - tw, y0, -tw, tf + tw, y0 + th, tw, 2.0f);
        mb.set(L_3D, M_SW_STONE, stoneC); mb.box(F, tf - tw - 0.08f, y0, -tw - 0.08f, tf + tw + 0.08f, y0 + 1.5f, tw + 0.08f, 1.6f);                     // каменный низ башни
        mb.set(L_3D, M_WHITE, C(224, 216, 200)); mb.box(F, tf - tw - 0.12f, y0 + th - 4.0f, -tw - 0.12f, tf + tw + 0.12f, y0 + th - 3.8f, tw + 0.12f, 1.0f, true);   // карниз под звонницей
        mb.set(L_3D, M_ROOF, roof);
        const Vector3 top = F.at(tf, y0 + th + 9.5f, 0);
        const float e = tw + 0.35f;
        const float cf[5] = {-e, e, e, -e, -e}, cr[5] = {-e, -e, e, e, -e};
        for (int i = 0; i < 4; i++) {
            const Vector3 a = F.at(tf + cf[i], y0 + th, cr[i]), b = F.at(tf + cf[i + 1], y0 + th, cr[i + 1]);
            mb.tri(a, b, top, {0, 0}, {1, 0}, {0.5f, 3}, F.dir((cf[i] + cf[i + 1]) * 0.5f, 0.3f, (cr[i] + cr[i + 1]) * 0.5f));
        }
        mb.set(L_3D, M_WHITE, C(214, 180, 90)); mb.box(F, tf - 0.05f, y0 + th + 9.4f, -0.05f, tf + 0.05f, y0 + th + 10.9f, 0.05f, 1.0f); mb.box(F, tf - 0.05f, y0 + th + 10.2f, -0.4f, tf + 0.05f, y0 + th + 10.32f, 0.4f, 1.0f);   // крест
        for (int s = -1; s <= 1; s += 2) {                           // проёмы звонницы и часы
            panel(mb, F, tf, y0 + th - 2.2f, s * tw, 0, (float)s, 1.1f, 2.2f, 0.07f, M_WHITE, C(40, 44, 50));
            panel(mb, F, tf, y0 + th - 5.6f, s * tw, 0, (float)s, 1.5f, 1.5f, 0.07f, M_WHITE, C(34, 44, 66));
            panel(mb, F, tf, y0 + th - 5.6f, s * tw, 0, (float)s, 1.24f, 1.24f, 0.09f, M_WHITE, C(244, 240, 228));
            panel(mb, F, tf, y0 + th - 5.38f, s * tw, 0, (float)s, 0.07f, 0.50f, 0.11f, M_WHITE, C(30, 30, 34));
            panel(mb, F, tf + 0.17f, y0 + th - 5.6f, s * tw, 0, (float)s, 0.40f, 0.07f, 0.11f, M_WHITE, C(30, 30, 34));
        }
        panel(mb, F, tf + tw, y0 + th - 2.2f, 0, 1, 0, 1.1f, 2.2f, 0.07f, M_WHITE, C(40, 44, 50));
        panel(mb, F, tf + tw, y0 + th - 5.6f, 0, 1, 0, 1.5f, 1.5f, 0.07f, M_WHITE, C(34, 44, 66));
        panel(mb, F, tf + tw, y0 + th - 5.6f, 0, 1, 0, 1.24f, 1.24f, 0.09f, M_WHITE, C(244, 240, 228));
        panel(mb, F, tf + tw, y0 + th - 5.38f, 0, 1, 0, 0.07f, 0.50f, 0.11f, M_WHITE, C(30, 30, 34));
        panel(mb, F, tf + tw, y0 + th - 5.6f, 0.17f, 1, 0, 0.40f, 0.07f, 0.11f, M_WHITE, C(30, 30, 34));
        // шаг 5.55: вход. Раньше дверь закрывал каменный низ башни - теперь это портал: каменная рама, тёмная дубовая дверь
        // из двух створок с ручками, над ней круглое окно, перед входом две ступени
        panel(mb, F, tf + tw, y0 + 1.50f, 0, 1, 0, 2.3f, 3.0f, 0.13f, M_WHITE, C(206, 198, 182));
        panel(mb, F, tf + tw, y0 + 1.30f, 0, 1, 0, 1.7f, 2.6f, 0.17f, M_WOOD, C(92, 60, 38));
        panel(mb, F, tf + tw, y0 + 1.30f, 0, 1, 0, 0.05f, 2.6f, 0.19f, M_WHITE, C(40, 28, 20));
        for (int s = -1; s <= 1; s += 2) panel(mb, F, tf + tw, y0 + 1.15f, s * 0.16f, 1, 0, 0.05f, 0.26f, 0.21f, M_WHITE, C(190, 160, 84));
        panel(mb, F, tf + tw, y0 + 4.6f, 0, 1, 0, 1.3f, 1.3f, 0.07f, M_WHITE, C(206, 198, 182));
        panel(mb, F, tf + tw, y0 + 4.6f, 0, 1, 0, 0.95f, 0.95f, 0.10f, M_WHITE, C(34, 44, 66));
        panel(mb, F, tf + tw, y0 + 4.6f, 0, 1, 0, 0.07f, 0.95f, 0.125f, M_WHITE, C(206, 198, 182));
        panel(mb, F, tf + tw, y0 + 4.6f, 0, 1, 0, 0.95f, 0.07f, 0.125f, M_WHITE, C(206, 198, 182));
        panel(mb, F, tf + tw, y0 + 3.88f, 0, 1, 0, 1.5f, 0.12f, 0.16f, M_WHITE, C(214, 206, 190));
        mb.set(L_3D, M_SW_STONE, stoneC);
        mb.box(F, tf + tw, y0 - 0.9f, -1.7f, tf + tw + 1.0f, y0 - 0.02f, 1.7f, 1.6f);
        mb.box(F, tf + tw + 1.0f, y0 - 0.9f, -2.0f, tf + tw + 1.45f, y0 - 0.14f, 2.0f, 1.6f);
        for (int i = 0; i < 4; i++) for (int s = -1; s <= 1; s += 2)
            {   // окна нефа: тёмное стекло в каменной раме с переплётом и отливом (были плоские синие прямоугольники)
                const float wf = -hd + 2.5f + i * 4.2f;
                panel(mb, F, wf, y0 + 3.4f, s * hw, 0, (float)s, 1.34f, 3.44f, 0.05f, M_WHITE, C(210, 202, 186));
                panel(mb, F, wf, y0 + 3.4f, s * hw, 0, (float)s, 1.1f, 3.2f, 0.035f, M_WHITE, C(40, 52, 78));
                panel(mb, F, wf, y0 + 3.4f, s * hw, 0, (float)s, 0.06f, 3.2f, 0.07f, M_WHITE, C(210, 202, 186));
                for (float dy : {-0.8f, 0.8f}) panel(mb, F, wf, y0 + 3.4f + dy, s * hw, 0, (float)s, 1.1f, 0.06f, 0.07f, M_WHITE, C(210, 202, 186));
                panel(mb, F, wf, y0 + 1.72f, s * hw, 0, (float)s, 1.5f, 0.1f, 0.16f, M_WHITE, C(214, 206, 190));
            }
        return;
    }
    // ---- жилые дома: шале, большой дом, крестьянский дом, гостиница, вокзал
    const int fl = H.floors;
    const bool across = H.kind == 9 || H.kind == 2 || H.kind == 4 || H.kind == 10 || (H.kind == 0 && hw > hd * 1.12f && (st / 3) % 3 == 0);      // конёк вдоль улицы
    const int base = H.kind == 8 ? 2 : H.kind == 2 || H.kind == 4 || H.kind == 10 ? 0 : (st / 7) % 5;        // низ: 0, 1 штукатурка, 2 камень, 3 дерево, 4 штукатурка до верхнего этажа
    const int plasterFl = base == 4 || H.kind == 9 || H.kind == 2 ? std::max(1, fl - 1) : base == 3 ? 0 : 1;
    const float pitch = H.kind == 8 ? 0.34f : across ? 0.46f + 0.06f * (st % 3) : 0.36f + 0.05f * (st % 4);
    const float ov = H.kind == 8 ? 1.9f : 1.25f + 0.15f * (st % 4), og = H.kind == 8 ? 2.1f : across ? 1.0f : 1.5f + 0.2f * (st % 3);
    const float y1 = y0 + plasterFl * FH, y2 = y0 + fl * FH;
    if (plasterFl > 0) {
        if (base == 2) { mb.set(L_3D, M_SW_STONE, C(250, 246, 240)); mb.box(F, -hd, y0, -hw, hd, y1, hw, 1.6f); }
        else { mb.set(L_3D, M_PLASTER, plaster); mb.box(F, -hd, y0, -hw, hd, y1, hw, 2.0f); }
    }
    if (plasterFl < fl) { mb.set(L_3D, M_WOOD, wood); mb.box(F, -hd - 0.12f, y1, -hw - 0.12f, hd + 0.12f, y2, hw + 0.12f, 1.5f, true); }
    if (rich && plasterFl > 0 && plasterFl < fl) {                  // резной пояс между камнем и деревом
        mb.set(L_3D, M_WHITE, (st / 11) % 2 ? C(236, 230, 214) : dark); mb.box(F, -hd - 0.16f, y1 - 0.07f, -hw - 0.16f, hd + 0.16f, y1 + 0.09f, hw + 0.16f, 1.0f, true);
    }
    float yr;
    const Frame F2(H.x, H.z, H.ang + 1.5708f, 1, H.y);
    if (!across) yr = gable(mb, F, hd, hw, y2, pitch, ov, og, roof, dark, rich);
    else yr = gable(mb, F2, hw, hd, y2, pitch, ov, og, roof, dark, rich);
    {   // труба с колпаком
        const float cf = across ? hd * 0.25f : -hd * 0.4f, cr = across ? -hw * 0.45f : hw * 0.4f;
        mb.set(L_3D, M_PLASTER, C(226, 220, 208)); mb.box(F, cf - 0.35f, y2, cr - 0.35f, cf + 0.35f, yr + 0.55f, cr + 0.35f, 2.0f);
        if (rich) { mb.set(L_3D, M_ROOF, C(90, 84, 82)); mb.box(F, cf - 0.46f, yr + 0.55f, cr - 0.46f, cf + 0.46f, yr + 0.64f, cr + 0.46f, 1.0f, true); }
    }
    const bool shop = H.kind == 0 && fl >= 3 && st % 3 != 0 && !across;
    const bool flw = (st / 2) % 3 != 0;                             // у двух домов из трёх - цветы под окнами
    const bool allBalc = H.kind == 2 || H.kind == 9;                // балконы на каждом этаже
    const float doorT = H.kind == 2 || H.kind == 4 || H.kind == 10 ? 0.0f : (st % 2 ? 1 : -1) * std::min(hw - 1.3f, hw * 0.45f);
    for (int k = 0; k < fl; k++) {
        const float e = k < plasterFl ? 0.0f : 0.12f, yc = y0 + k * FH + 1.45f;
        const bool balc = k > 0 && (k == fl - 1 || allBalc);
        for (int side = 0; side < 4; side++) {
            const float L = half(side);
            const int n = std::max(side < 2 ? 2 : 1, (int)(2 * L / (H.kind == 9 || H.kind == 2 ? 2.7f : 3.1f)));
            if (H.kind == 8 && side != 0 && k > 0 && side != 3) continue;                   // сеновал: наверху окна только на фасаде и слева
            for (int i = 0; i < n; i++) {
                const float t = -L + (i + 0.5f) * (2 * L / n);
                if (side == 0 && k == 0) {
                    if (shop) { if (i == 0) glassPanel(mb, F, hd, y0 + 1.25f, 0, 1, 0, 2 * hw - 1.2f, 2.1f, 0.07f, M_SW_SHOP, wi++, 1.25f, 0.0f); continue; }      // витрина
                    if (std::fabs(t - doorT) < L / n) {                                    // дверь вместо ближайшего окна
                        if (i == (int)std::floor((doorT + L) / (2 * L / n))) { texPanel(mb, F, hd, y0 + 1.05f, doorT, 1, 0, 1.0f, 2.1f, 0.07f, M_DOOR, C(190, 160, 124), 0, 0, 1, 1); if (rich) steps(0, doorT, 0.8f); }
                        if (std::fabs(t - doorT) < 1.25f) continue;
                    }
                }
                window(side, t, yc, e, k > 0 || base == 3, flw && k > 0 && !(balc && side == 0) && (side != 1 || rich));
            }
        }
        if (balc) balcony(0, -hw - 0.1f, hw + 0.1f, y0 + k * FH, 1.12f, e, true);
        if (rich && k == fl - 1 && k > 0 && H.kind == 0 && (st / 13) % 3 == 0) balcony(2, -hd * 0.75f, hd * 0.75f, y0 + k * FH, 0.95f, e, false);      // галерея сбоку
    }
    if (shop) awning(hd, y0 + 2.55f, -hw + 0.4f, hw - 0.4f, st % 2 ? C(236, 190, 64) : C(190, 56, 48));      // навес над витриной
    if (!across && hw * pitch > 1.7f) {                             // слуховое окно во фронтоне
        panel(mb, F, hd + 0.12f, y2 + 0.85f, 0, 1, 0, 0.92f, 1.0f, 0.06f, M_WHITE, C(240, 236, 226));
        panel(mb, F, hd + 0.12f, y2 + 0.85f, 0, 1, 0, 0.70f, 0.78f, 0.09f, M_WHITE, C(52, 62, 78));
    }
    if (across) {                                                   // слуховые окна-домики на скате крыши, обращённом к улице
        const int nd = H.kind == 2 ? 0 : H.kind == 9 ? 2 : 1;
        for (int i = 0; i < nd; i++) {
            const float t = nd == 1 ? (st % 2 ? 1 : -1) * hw * 0.35f : (i ? 1 : -1) * hw * 0.5f, f1 = hd * 0.62f, dw = 0.95f;
            const Frame Fd(F.at(0, 0, t).x, F.at(0, 0, t).z, H.ang, 1, H.y);
            mb.set(L_3D, M_WOOD, wood); mb.box(Fd, -0.3f, y2, -dw, f1, y2 + 1.35f, dw, 1.5f);
            gable(mb, Fd, (f1 + 0.3f) * 0.5f, dw, y2 + 1.35f, 0.5f, 0.3f, 0.25f, roof, dark, false);
            panel(mb, Fd, f1, y2 + 0.75f, 0, 1, 0, 0.9f, 0.9f, 0.05f, M_WHITE, C(240, 236, 226));
            panel(mb, Fd, f1, y2 + 0.75f, 0, 1, 0, 0.68f, 0.68f, 0.08f, M_WHITE, C(52, 62, 78));
        }
        if (H.kind == 2) {                                           // у гостиницы посередине - поперечный фронтон
            const float gw = 3.4f;
            mb.set(L_3D, M_WOOD, wood); mb.box(F, 0, y2, -gw, hd + 0.12f, y2 + 1.2f, gw, 1.5f);
            const Frame Fg(F.at(hd * 0.5f, 0, 0).x, F.at(hd * 0.5f, 0, 0).z, H.ang, 1, H.y);
            gable(mb, Fg, hd * 0.5f, gw, y2 + 1.2f, 0.52f, 0.5f, 1.2f, roof, dark, true);
            window(0, 0, y2 + 0.2f + 1.45f - 0.75f, 0.12f, true, false);
        }
    }
    if (rich && H.kind != 2 && H.kind != 4 && (st / 17) % 2 == 0) firewood(st % 2 ? 3 : 2, -half(2) * 0.8f, half(2) * 0.1f);
    if (H.kind == 8) {                                              // крестьянский дом: ворота сеновала с правой стороны и пандус к ним
        panel(mb, F, -hd * 0.35f, y1 + 1.15f, hw + 0.12f, 0, 1, 2.4f, 2.3f, 0.06f, M_WOOD, C(70, 50, 36));
        panel(mb, F, -hd - 0.12f, y1 + 1.15f, 0, -1, 0, 2.2f, 2.2f, 0.06f, M_WOOD, C(74, 52, 38));
    }
    if (H.kind == 10) {                                             // шаг 5.58: дом вертолётных туров - вывеска над входом и доска с турами у двери
        texPanel(mb, F, hd, y0 + 2.62f, 0, 1, 0, 4.2f, 1.31f, 0.10f, M_SIGN58, WHITE, s58::HELI.u0, s58::HELI.v0, s58::HELI.u1, s58::HELI.v1);
        texPanel(mb, F, hd, y0 + 1.40f, hw * 0.62f, 1, 0, 2.2f, 1.1f, 0.08f, M_SIGN58, WHITE, s58::TOURS.u0, s58::TOURS.v0, s58::TOURS.u1, s58::TOURS.v1);
    }
    if (H.kind == 2 || H.kind == 4) {                               // вывески гостиницы и вокзала - над входом
        const float sw_ = H.kind == 2 ? 5.6f : 3.6f;
        texPanel(mb, F, hd, y0 + 2.46f, 0, 1, 0, sw_, sw_ / 8.0f, 0.09f, M_SW_SIGN, WHITE, 0.0f, H.kind == 2 ? 0.5f : 0.75f, 1.0f, H.kind == 2 ? 0.75f : 1.0f);
        if (H.kind == 4) { panel(mb, F, hd + 0.12f, y2 - 0.75f, 0, 1, 0, 1.2f, 1.2f, 0.06f, M_WHITE, C(246, 244, 236)); panel(mb, F, hd + 0.12f, y2 - 0.75f, 0, 1, 0, 0.06f, 0.5f, 0.09f, M_WHITE, C(30, 30, 34)); }   // часы
    }
}

// ------------------------------------------------------------------ рельеф
// узел сетки рельефа. В цвете - маски для шейдера: R лес, G затенение складок (1 = 0,8), B галька у реки (там, где нет набережной)
struct TV { float y; Vector3 n; Color c; };
// вокруг каждого дома в лесу - поляна (иначе полог леса нарисован прямо под стенами)
static float houseClear(float u, float v) {
    float k = 1.0f;
    const float x = SX + u, z = SZ + v;
    for (const House& H : gHouses) {
        const float dx = H.x - x, dz = H.z - z;
        if (std::fabs(dx) > 40.0f || std::fabs(dz) > 40.0f) continue;
        k = std::min(k, sstep(4.0f, 14.0f, std::hypot(dx, dz) - std::hypot(H.hw, H.hd)));
    }
    return k;
}
static float forestK(float u, float v, float rel, float grad) {
    if (std::fabs(u) > RIV_U) {                                     // шаг 5.53: в русле водопада и реки за деревней лес не растёт
        if (!gChOk) initChan();
        float cd, ws, dep, hw, mg;
        for (const Chan& c : gCh) if (chanAt(c, u, v, cd, ws, dep, hw, mg) && cd < hw + 7.0f) return 0.0f;
    }
    if (tourW(u, v) > 0.02f) return 0.0f;                           // шаг 5.58: на лыжной трассе и тропе лес не растёт
    const float d = v - riverV(u), big = fbm(u * 0.0045f + 3, v * 0.0045f + 9, 3);
    // в деревне леса нет; на лугах вокруг неё - перелески; дальше склоны заросли целиком, голые только обрывы
    const float vk = (1.0f - sstep(330, 380, std::fabs(u))) * sstep(-215, -190, d) * (1.0f - sstep(240, 265, d));
    // шаг 5.50: лес подходит к деревне вплотную - луг только в самой деревне и узкой каймой вокруг
    const float meadow = (1.0f - sstep(430, 520, std::fabs(u))) * sstep(-330, -270, d) * (1.0f - sstep(330, 400, d));
    const float patch = mixf(1.0f, sstep(0.37f, 0.45f, big), meadow);
    return patch * std::max(sstep(10, 22, rel), sstep(8, 20, -rel)) * sstep(0.03f, 0.10f, grad + (1.0f - meadow)) * (1.0f - sstep(1.05f, 1.45f, grad)) * (1.0f - vk) * houseClear(u, v);
}
static bool plazaCore(float u, float d) { return u > PZ_U0 + 6.0f && u < PZ_U1 - 6.0f && d > RIVER_W + 8.0f && d < PZ_D - 6.0f; }
static TV sample(float u, float v, float e, float y) {
    TV t;
    const float h0 = height(u, v), hxp = height(u + e, v), hxm = height(u - e, v), hzp = height(u, v + e), hzm = height(u, v - e);
    t.y = y;
    t.n = Vector3Normalize({-(hxp - hxm), 2 * e, -(hzp - hzm)});
    const float d = v - riverV(u), rel = h0 - baseY(u), grad = std::hypot(hxp - hxm, hzp - hzm) / (2 * e);
    // вогнутые места (кулуары, складки) темнее, выпуклые (рёбра) светлее - так читается объём
    const float cv = (hxp + hxm + hzp + hzm - 4.0f * h0) / e;
    const float ao = std::clamp(1.0f - cv * 0.85f, 0.50f, 1.16f);
    const float grav = (1.0f - sstep(RIVER_W - 1.0f, RIVER_W + 7.0f, std::fabs(d))) * sstep(RIV_U, RIV_U + 20.0f, std::fabs(u)) * (1.0f - sstep(RIV_U + 120.0f, RIV_U + 260.0f, std::fabs(u)));
    t.c = C((int)(255 * forestK(u, v, rel, grad)), (int)(255 * ao / 1.25f), (int)(255 * grav));
    return t;
}
// прямоугольная сетка рельефа с клеткой step; cell(u0, v0) - рисовать ли клетку. Высоты узлов - nodeH (края подробной сетки лежат на грубой)
template <class Cell>
static void terrain(MeshBuilder& mb, float u0, float u1, float v0, float v1, float step, Cell cell) {
    const int n = (int)std::lround((u1 - u0) / step), m = (int)std::lround((v1 - v0) / step);
    std::vector<TV> g((size_t)(n + 1) * (m + 1));
    std::vector<unsigned char> need((size_t)(n + 1) * (m + 1), 0), draw((size_t)n * m, 0);
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) if (cell(u0 + i * step, v0 + j * step)) {
        draw[(size_t)j * n + i] = 1;
        need[(size_t)j * (n + 1) + i] = need[(size_t)j * (n + 1) + i + 1] = need[(size_t)(j + 1) * (n + 1) + i] = need[(size_t)(j + 1) * (n + 1) + i + 1] = 1;
    }
    for (int j = 0; j <= m; j++) for (int i = 0; i <= n; i++) if (need[(size_t)j * (n + 1) + i]) {
        const float u = u0 + i * step, v = v0 + j * step;
        float y = step < 30.0f ? nodeH(u, v, step) : height(u, v);
        if (step < 10.0f && plazaCore(u, v - riverV(u))) y -= 0.6f;            // под плиткой площади земля утоплена: не мерцает сквозь мощение
        g[(size_t)j * (n + 1) + i] = sample(u, v, std::max(1.5f, step * 0.5f), y);
    }
    mb.set(L_GROUND, M_GRASS);
    for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) {
        if (!draw[(size_t)j * n + i]) continue;
        const float u = u0 + i * step, v = v0 + j * step;
        const TV& a = g[(size_t)j * (n + 1) + i]; const TV& b = g[(size_t)j * (n + 1) + i + 1];
        const TV& c = g[(size_t)(j + 1) * (n + 1) + i + 1]; const TV& d = g[(size_t)(j + 1) * (n + 1) + i];
        const Vector3 pa = {SX + u, a.y, SZ + v}, pb = {SX + u + step, b.y, SZ + v}, pc = {SX + u + step, c.y, SZ + v + step}, pd = {SX + u, d.y, SZ + v + step};
        auto uv = [&](const Vector3& p) { return Vector2{p.x / 4.0f, p.z / 4.0f}; };
        mb.triN(pa, pd, pc, a.n, d.n, c.n, uv(pa), uv(pd), uv(pc), a.c, d.c, c.c);
        mb.triN(pa, pc, pb, a.n, c.n, b.n, uv(pa), uv(pc), uv(pb), a.c, c.c, b.c);
    }
}
// лента дороги по земле: pts в местных осях, hw - половина ширины
static void ribbon(MeshBuilder& mb, const std::vector<V2>& pts, float hw, int mat, Color c, float lift, float uvS) {
    if (pts.size() < 2) return;
    mb.set(L_3D, mat, c);
    float run = 0, prun = 0;
    const int NS = std::max(1, (int)std::ceil(2 * hw / 1.15f));      // полотно режется на узкие полосы и ложится по сетке рельефа
    std::vector<Vector3> prev((size_t)NS + 1), cur((size_t)NS + 1);
    for (size_t i = 0; i < pts.size(); i++) {
        const V2 a = pts[i > 0 ? i - 1 : 0], b = pts[i + 1 < pts.size() ? i + 1 : i];
        float tx = b.x - a.x, tz = b.z - a.z; const float l = std::hypot(tx, tz); tx /= l; tz /= l;
        if (i > 0) run += std::hypot(pts[i].x - pts[i - 1].x, pts[i].z - pts[i - 1].z);
        for (int k = 0; k <= NS; k++) {
            const float s = -hw + 2 * hw * k / NS, u = pts[i].x - tz * s, v = pts[i].z + tx * s;
            float y = surfY(u, v) + lift + 0.7f * sstep(330.0f, 800.0f, std::fabs(u));      // вдали полотно приподнято: иначе на большом расстоянии оно мерцает с землёй
            const int br = bridgeAt(u, v - riverV(u), 0.3f);
            if (br >= 0) y = std::max(y, deckY(br) + 0.03f);
            cur[(size_t)k] = {SX + u, y, SZ + v};
        }
        if (i > 0) for (int k = 0; k < NS; k++) {
            const float s0 = 2 * hw * k / NS / uvS, s1 = 2 * hw * (k + 1) / NS / uvS;
            mb.quad(prev[(size_t)k], prev[(size_t)k + 1], cur[(size_t)k + 1], cur[(size_t)k], {s0, prun / uvS}, {s1, prun / uvS}, {s1, run / uvS}, {s0, run / uvS}, {0, 1, 0});
        }
        prev = cur; prun = run;
    }
}
// шаг 5.55: бортовой камень вдоль полотна. Лежит по тем же точкам рельефа, что и край ленты (ribbon), поэтому не висит
// и не тонет на склоне. s0..s1 - полоса камня поперёк оси (знак - сторона), lift - низ, top - верх над землёй;
// skip(u, сторона) - здесь бордюр опущен: перекрёсток, съезд на мост, дорожка
template <class Skip>
static int kerbRibbon(MeshBuilder& mb, const std::vector<V2>& pts, float s0, float s1, float lift, float top, Skip skip) {
    if (pts.size() < 2) return 0;
    int made = 0;
    Vector3 pa[4], pb[4]; bool have = false; float run = 0;
    const float sg = s0 + s1 > 0 ? 1.0f : -1.0f;
    for (size_t i = 0; i < pts.size(); i++) {
        const V2 a = pts[i > 0 ? i - 1 : 0], b = pts[i + 1 < pts.size() ? i + 1 : i];
        float tx = b.x - a.x, tz = b.z - a.z; const float l = std::hypot(tx, tz); tx /= l; tz /= l;
        const float seg = i > 0 ? std::hypot(pts[i].x - pts[i - 1].x, pts[i].z - pts[i - 1].z) : 0.0f;
        int k = 0;
        for (float s : {s0, s1}) {
            const float u = pts[i].x - tz * s, v = pts[i].z + tx * s;
            float y = surfY(u, v);
            const int br = bridgeAt(u, v - riverV(u), 0.3f);
            if (br >= 0) y = std::max(y, deckY(br) - 0.04f);
            pb[k] = {SX + u, y + lift, SZ + v}; pb[k + 2] = {SX + u, y + top, SZ + v}; k++;
        }
        const bool gap = skip(pts[i].x, sg) || std::fabs(pts[i].x) > 330.0f;
        if (have && !gap && i > 0 && !skip(pts[i - 1].x, sg)) {
            const float u0 = run / 0.9f, u1 = (run + seg) / 0.9f;
            const Vector3 nIn = {tz * sg, 0, -tx * sg}, nOut = {-tz * sg, 0, tx * sg};
            mb.quad(pa[2], pa[3], pb[3], pb[2], {u0, 0}, {u0, 0.2f}, {u1, 0.2f}, {u1, 0}, {0, 1, 0});            // верх
            mb.quad(pa[0], pa[2], pb[2], pb[0], {u0, 0.3f}, {u0, 0.45f}, {u1, 0.45f}, {u1, 0.3f}, nIn);          // грань к дороге
            mb.quad(pa[1], pa[3], pb[3], pb[1], {u0, 0.5f}, {u0, 0.65f}, {u1, 0.65f}, {u1, 0.5f}, nOut);         // наружная грань
            made++;
        }
        for (int q = 0; q < 4; q++) pa[q] = pb[q];
        have = true; run += seg;
    }
    return made;
}
static std::vector<V2> curve(float (*f)(float), float u0, float u1, float off) {
    std::vector<V2> p;
    for (float u = u0; u <= u1 + 0.01f; u += 1.0f) {
        const float tv = (riverV(u + 1) + f(u + 1) - riverV(u - 1) - f(u - 1)) * 0.5f, l = std::hypot(1.0f, tv);
        p.push_back({u - tv / l * off, riverV(u) + f(u) + off / l});
    }
    return p;
}

// ------------------------------------------------------------------ шаг 5.47: набережные, мосты, площадь
static const float PARAPET = 0.45f, PARAPET_H = 0.78f;
static bool parapetGap(float u) { for (float bu : BR_U) if (std::fabs(u - bu) < BRIDGE_HW + 0.45f) return true; return false; }
// каменная стенка от дна до верха, парапет и мощёный настил по обоим берегам; дно реки и вода
static void quay(MeshBuilder& mb) {
    const Color stoneC = C(226, 222, 216), capC = C(246, 242, 236), pav = C(236, 232, 224);
    const float U0 = -RIV_U, U1 = RIV_U;
    static const float SS[6] = {PARAPET, 2.5f, 5.0f, 7.0f, 9.0f, QUAY};
    for (int side = -1; side <= 1; side += 2) {
        float u = U0, run = 0;
        while (u < U1 - 0.01f) {
            const float st = (u >= -420.0f && u < 420.0f) ? 2.5f : 10.0f, u2 = u + st;
            const float len = std::hypot(st, riverV(u2) - riverV(u)), r0 = run / 2.0f, r1 = (run + len) / 2.0f;
            run += len;
            auto P = [&](float uu, float s, float y) { return Vector3{SX + uu, y, SZ + riverV(uu) + side * (RIVER_W + s)}; };
            const float ta = quayTop(u, (float)side), tb = quayTop(u2, (float)side), ba = baseY(u) - 3.2f, bb = baseY(u2) - 3.2f;
            const Vector3 nOut = {0, 0, (float)-side};               // к реке
            mb.set(L_3D, M_SW_STONE, stoneC);                         // стенка
            mb.quad(P(u, 0, ba), P(u2, 0, bb), P(u2, 0, tb), P(u, 0, ta), {r0, (ta - ba) / 2.0f}, {r1, (tb - bb) / 2.0f}, {r1, 0}, {r0, 0}, nOut);
            const bool gapA = parapetGap(u + st * 0.5f);
            if (!gapA) {                                              // парапет: две стороны и светлая плита сверху
                const float h = PARAPET_H;
                mb.quad(P(u, 0, ta), P(u2, 0, tb), P(u2, 0, tb + h), P(u, 0, ta + h), {r0, h / 2}, {r1, h / 2}, {r1, 0}, {r0, 0}, nOut);
                mb.quad(P(u, PARAPET, ta), P(u2, PARAPET, tb), P(u2, PARAPET, tb + h), P(u, PARAPET, ta + h), {r0, h / 2}, {r1, h / 2}, {r1, 0}, {r0, 0}, Vector3Negate(nOut));
                mb.set(L_3D, M_CONCRETE, capC);
                mb.quad(P(u, -0.06f, ta + h), P(u2, -0.06f, tb + h), P(u2, PARAPET + 0.06f, tb + h), P(u, PARAPET + 0.06f, ta + h), {r0, 0}, {r1, 0}, {r1, 0.3f}, {r0, 0.3f}, {0, 1, 0});
                mb.quad(P(u, -0.06f, ta + h - 0.10f), P(u2, -0.06f, tb + h - 0.10f), P(u2, -0.06f, tb + h), P(u, -0.06f, ta + h), {r0, 0.1f}, {r1, 0.1f}, {r1, 0}, {r0, 0}, nOut);
                mb.quad(P(u, PARAPET + 0.06f, ta + h - 0.10f), P(u2, PARAPET + 0.06f, tb + h - 0.10f), P(u2, PARAPET + 0.06f, tb + h), P(u, PARAPET + 0.06f, ta + h), {r0, 0.1f}, {r1, 0.1f}, {r1, 0}, {r0, 0}, Vector3Negate(nOut));
            }
            // настил: у стенки ровный, дальше плавно сходится с лугом; край утоплен в землю
            mb.set(L_3D, M_PAVERS, pav);
            auto qy = [&](float uu, float s) { const float vv = riverV(uu) + side * (RIVER_W + s); return std::max(mixf(quayTop(uu, (float)side), height(uu, vv), sstep(6.0f, QUAY, s)), std::fabs(uu) < RIV_U - 20.0f ? meshH(uu, vv) : -1e9f) + 0.05f; };
            float sPrev = gapA ? 0.0f : PARAPET; float ya = gapA ? ta + 0.05f : qy(u, sPrev), yb = gapA ? tb + 0.05f : qy(u2, sPrev);
            for (int k = gapA ? 0 : 1; k < 6; k++) {
                const float s = SS[k]; if (s <= sPrev) continue;
                const float na = qy(u, s), nb = qy(u2, s);
                mb.quad(P(u, sPrev, ya), P(u2, sPrev, yb), P(u2, s, nb), P(u, s, na), {r0, sPrev / 2}, {r1, sPrev / 2}, {r1, s / 2}, {r0, s / 2}, {0, 1, 0});
                sPrev = s; ya = na; yb = nb;
            }
            mb.set(L_3D, M_SW_STONE, stoneC);                         // бортик по внешнему краю настила
            mb.quad(P(u, QUAY, ya - 0.45f), P(u2, QUAY, yb - 0.45f), P(u2, QUAY, yb), P(u, QUAY, ya), {r0, 0.22f}, {r1, 0.22f}, {r1, 0}, {r0, 0}, Vector3Negate(nOut));
            u = u2;
        }
    }
    // дно и вода (тот же шейдер воды, что у рек в городах)
    for (float u = -RIV_U - 10.0f; u < RIV_U + 10.0f; u += 10.0f) {      // шаг 5.53: вода от подножия западного водопада до уступа на востоке
        const float u2 = u + 10.0f, hwid = RIVER_W + 0.6f;
        if (std::fabs(u + 5.0f) < RIV_U) {
            mb.set(L_GROUND, M_GRASS, C(0, 150, 255));
            const Vector3 a = {SX + u, baseY(u) - 3.2f, SZ + riverV(u) - hwid}, b = {SX + u, baseY(u) - 3.2f, SZ + riverV(u) + hwid};
            const Vector3 c = {SX + u2, baseY(u2) - 3.2f, SZ + riverV(u2) + hwid}, d = {SX + u2, baseY(u2) - 3.2f, SZ + riverV(u2) - hwid};
            mb.quad(a, b, c, d, {0, 0}, {20, 0}, {20, 2.5f}, {0, 2.5f}, {0, 1, 0});
        }
    }
    // шаг 5.53: водопад на западе и река за восточным уступом - ленты воды по руслам (объёмная геометрия: пена, струи в шейдере)
    if (!gChOk) initChan();
    // шаг 5.54: река в деревне - такая же лента, как водопад и река за деревней (один шейдер воды): цвет вершины несёт
    // полуширину русла (R * 200 м) и бурность (G), координаты текстуры - метры поперёк и вдоль течения
    Chan rv;
    for (int k = 0; k <= 305; k++) {
        const float u = -RIV_U - 16.0f + (2.0f * RIV_U + 28.0f) * (float)k / 305.0f;
        rv.p.push_back({u, riverV(u)}); rv.ws.push_back(waterY(u)); rv.hw.push_back(RIVER_W - 1.2f); rv.rg.push_back(0.24f); rv.dep.push_back(2.7f);
    }
    const Chan* all[3] = {&rv, &gCh[0], &gCh[1]};
    for (int ci = 0; ci < 3; ci++) {
        const Chan& c = *all[ci];
        const int n = (int)c.p.size();
        float along = 0;
        Vector3 pl{}, pr{}; float pa = 0, pw = 0;
        for (int i = 0; i < n; i++) {
            const Vector2 a = c.p[(size_t)std::max(i - 1, 0)], e = c.p[(size_t)std::min(i + 1, n - 1)];
            float tx = e.x - a.x, ty = e.y - a.y; const float l = std::hypot(tx, ty); tx /= l; ty /= l;
            if (i) along += std::hypot(c.p[(size_t)i].x - c.p[(size_t)i - 1].x, c.p[(size_t)i].y - c.p[(size_t)i - 1].y);
            const float w = c.hw[(size_t)i] + 1.5f, y = c.ws[(size_t)i];
            const Vector3 L = {SX + c.p[(size_t)i].x + ty * w, y, SZ + c.p[(size_t)i].y - tx * w}, R = {SX + c.p[(size_t)i].x - ty * w, y, SZ + c.p[(size_t)i].y + tx * w};
            if (i) {
                const float dy = y - pl.y, ds = along - pa, il = 1.0f / std::hypot(dy, ds);
                const Vector3 nn = {-dy * il * tx, ds * il, -dy * il * ty};                 // нормаль ленты: вверх и вниз по течению
                mb.set(L_3D, M_SW_FALL, C((int)std::min(255.0f, (w + pw) * 0.5f / 200.0f * 255.0f), (int)(255.0f * 0.5f * (c.rg[(size_t)i] + c.rg[(size_t)i - 1])),
                                          (int)std::min(255.0f, c.dep[(size_t)i] / 8.0f * 255.0f)));
                mb.quad(pl, pr, R, L, {-pw, pa}, {pw, pa}, {w, along}, {-w, along}, nn);
            }
            pl = L; pr = R; pa = along; pw = w;
        }
    }
}
// мост: каменные быки с ледорезами, плита, каменный пояс, деревянные перила с резной балюстрадой и ящиками цветов
static void bridge(MeshBuilder& mb, int bi) {
    const float bu = BR_U[bi], y = deckY(bi), bed = baseY(bu) - 3.2f, HL = BRIDGE_HL, HW = BRIDGE_HW;
    const Frame F(SX + bu, SZ + riverV(bu), 0, 1, 0);                 // lf - вдоль u, lr - вдоль v (по мосту)
    const Color stoneC = C(226, 222, 216);
    mb.set(L_3D, M_CONCRETE, C(214, 210, 204)); mb.box(F, -HW - 0.25f, y - 0.40f, -HL, HW + 0.25f, y, HL, 2.0f, true);
    mb.set(L_3D, M_SW_STONE, stoneC);
    for (int s = -1; s <= 1; s += 2) mb.box(F, s * (HW + 0.25f) - 0.18f, y - 1.15f, -HL, s * (HW + 0.25f) + 0.18f, y + 0.12f, HL, 1.6f, true);      // каменный пояс по бокам
    for (int k = 0; k < 5; k++) {                                     // быки через 16 м
        const float r = (k - 2) * 16.0f;
        mb.set(L_3D, M_SW_STONE, stoneC); mb.box(F, -HW - 0.1f, bed, r - 1.1f, HW + 0.1f, y - 0.40f, r + 1.1f, 1.6f);
        for (int s = -1; s <= 1; s += 2) {                           // ледорез: треугольный выступ навстречу течению и по течению
            const Vector3 a = F.at(s * (HW + 0.1f), bed, r - 1.1f), b = F.at(s * (HW + 0.1f), bed, r + 1.1f), c = F.at(s * (HW + 1.5f), bed, r);
            const float h = y - 1.15f - bed;
            const Vector3 up = {0, h, 0};
            mb.quad(a, c, add3(c, up), add3(a, up), {0, h / 1.6f}, {1, h / 1.6f}, {1, 0}, {0, 0}, F.dir((float)s, 0, -1));
            mb.quad(c, b, add3(b, up), add3(c, up), {0, h / 1.6f}, {1, h / 1.6f}, {1, 0}, {0, 0}, F.dir((float)s, 0, 1));
            mb.tri(add3(a, up), add3(b, up), add3(c, up), {0, 0}, {1, 0}, {0.5f, 0.6f}, {0, 1, 0});
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        const float f = s * HW;
        mb.set(L_3D, M_WOOD, C(128, 90, 58)); mb.box(F, f - 0.08f, y + 0.94f, -HL, f + 0.08f, y + 1.06f, HL, 1.5f, true);
        for (float r = -HL; r <= HL + 0.01f; r += 4.15f) mb.box(F, f - 0.07f, y, r - 0.07f, f + 0.07f, y + 0.94f, r + 0.07f, 1.5f);
        const Vector3 a = F.at(f, y + 0.02f, -HL), b = F.at(f, y + 0.02f, HL);
        decoQuad(mb, a, b, 0.0f, 0.94f, 0, 0.0f, 2 * HL / 4.0f, F.dir((float)s, 0, 0), C(236, 200, 160));
        for (float r = -HL + 2.0f; r < HL - 3.0f; r += 8.3f) {       // ящики с цветами снаружи перил
            mb.set(L_3D, M_WOOD, C(84, 58, 40)); mb.box(F, f + s * 0.20f - 0.13f, y + 0.66f, r, f + s * 0.20f + 0.13f, y + 0.86f, r + 4.0f, 1.0f, true);
            flowerRow(mb, F.at(f + s * 0.34f, y, r - 0.1f), F.at(f + s * 0.34f, y, r + 4.1f), 0.62f, 0.52f, ((int)(r + 100) / 8 + bi) % 2, F.dir((float)s, 0, 0), 0.28f);
        }
    }
}
// Рыночная площадь: мощение, фонтан, каменные тумбы с цветами
static void plaza(MeshBuilder& mb) {
    const Color pav = C(244, 238, 226), band = C(206, 198, 188);
    const float d0 = RIVER_W + QUAY - 0.5f, d1 = PZ_D, G = 2.0f;
    for (float u = PZ_U0; u < PZ_U1 - 0.01f; u += G) for (float d = d0; d < d1 - 0.01f; d += G) {
        const float u2 = u + G, e = std::min(d + G, d1);
        auto P = [&](float uu, float dd) { const float vv = riverV(uu) + dd; return Vector3{SX + uu, std::max(surfY(uu, vv), 0.0f) + 0.02f, SZ + vv}; };
        const bool edge = u < PZ_U0 + 1 || u2 > PZ_U1 - 1 || e > d1 - 1 || (((int)std::lround((u - PZ_U0) / G)) % 6 == 0) || (((int)std::lround((d - d0) / G)) % 6 == 0);
        mb.set(L_3D, M_PAVERS, edge ? band : pav);
        mb.quad(P(u, d), P(u2, d), P(u2, e), P(u, e), {u / 2, d / 2}, {u2 / 2, d / 2}, {u2 / 2, e / 2}, {u / 2, e / 2}, {0, 1, 0});
    }
    // фонтан: восьмигранная каменная чаша, вода, столб с малой чашей и цветами
    const float fu = FOUNT_U, fv = riverV(fu) + FOUNT_D, y0 = 0.02f;
    const Color stoneC = C(240, 236, 230);
    for (int i = 0; i < 8; i++) {
        const float a = i * 0.7853982f;
        const Frame F(SX + fu, SZ + fv, a, 1, y0);
        mb.set(L_3D, M_SW_STONE, stoneC); mb.box(F, 1.75f, 0, -0.84f, 2.10f, 0.62f, 0.84f, 1.2f);
        mb.set(L_3D, M_CONCRETE, C(246, 242, 236)); mb.box(F, 1.68f, 0.62f, -0.88f, 2.18f, 0.72f, 0.88f, 1.0f, true);
        mb.set(L_3D, M_WHITE, C(96, 150, 176));
        mb.tri(F.at(0, 0.50f, 0), F.at(1.76f, 0.50f, -0.74f), F.at(1.76f, 0.50f, 0.74f), {0, 0}, {1, 0}, {1, 1}, {0, 1, 0});
    }
    const Frame F(SX + fu, SZ + fv, 0, 1, y0);
    mb.set(L_3D, M_SW_STONE, stoneC); mb.box(F, -0.28f, 0, -0.28f, 0.28f, 1.75f, 0.28f, 1.2f);
    mb.set(L_3D, M_CONCRETE, C(246, 242, 236)); mb.box(F, -0.62f, 1.75f, -0.62f, 0.62f, 1.92f, 0.62f, 1.0f, true);
    mb.set(L_3D, M_WOOD, C(84, 58, 40)); mb.box(F, -0.50f, 1.92f, -0.50f, 0.50f, 2.10f, 0.50f, 1.0f);
    for (int i = 0; i < 4; i++) {
        const float a = i * 1.5708f; const Frame Fa(SX + fu, SZ + fv, a, 1, y0);
        flowerRow(mb, Fa.at(0.56f, 0, -0.62f), Fa.at(0.56f, 0, 0.62f), 1.86f, 0.55f, i % 2, Fa.dir(1, 0, 0), 0.5f);
        mb.set(L_3D, M_WHITE, C(150, 190, 210));                     // струи
        mb.box(Fa, 0.26f, 1.30f, -0.03f, 0.95f, 1.36f, 0.03f, 1.0f); mb.box(Fa, 0.92f, 0.50f, -0.03f, 0.98f, 1.36f, 0.03f, 1.0f);
    }
    // тумбы с цветами по краю площади у набережной и по сторонам
    for (int i = 0; i < 7; i++) {
        const float u = PZ_U0 + 3.0f + i * 7.0f, v = riverV(u) + RIVER_W + QUAY + 1.2f;
        const Frame Ft(SX + u, SZ + v, 0, 1, std::max(surfY(u, v), 0.0f));
        mb.set(L_3D, M_SW_STONE, stoneC); mb.box(Ft, -0.9f, 0, -0.35f, 0.9f, 0.5f, 0.35f, 1.2f);
        flowerRow(mb, Ft.at(-0.95f, 0, -0.37f), Ft.at(0.95f, 0, -0.37f), 0.36f, 0.5f, i % 2, {0, 0, -1}, 0.37f);
        flowerRow(mb, Ft.at(-0.95f, 0, 0.37f), Ft.at(0.95f, 0, 0.37f), 0.36f, 0.5f, i % 2, {0, 0, 1}, 0.37f);
    }
}
static bool tubAt(float u, float v, float r) {
    for (int i = 0; i < 7; i++) { const float tu = PZ_U0 + 3.0f + i * 7.0f, tv = riverV(tu) + RIVER_W + QUAY + 1.2f; if (std::fabs(u - tu) < 0.9f + r && std::fabs(v - tv) < 0.35f + r) return true; }
    return false;
}
// штакетник вокруг палисадника перед домом
static void fences(MeshBuilder& mb) {
    for (size_t i = 0; i < gHouses.size(); i++) {
        const House& H = gHouses[i];
        if ((H.kind != 0 && H.kind != 8) || H.style % 3 != 1) continue;
        const float uH = H.x - SX, dH = H.z - SZ - riverV(uH);
        if (std::fabs(uH) > PLAY_U + 30 || dH < -PLAY_N - 40 || dH > PLAY_S + 40) continue;
        const Frame F(H.x, H.z, H.ang, 1, 0);
        const float f0 = H.hd + 0.3f, f1 = H.hd + 2.3f, w = H.hw + 0.6f;
        // забор стоит только там, где он не выходит на дорогу
        bool ok = true;
        for (float t = -w; t <= w + 0.01f && ok; t += w / 3) { const Vector3 p = F.at(f1 + 0.4f, 0, t); if (nearRoad(p.x - SX, p.z - SZ, 0.2f)) ok = false; }
        if (!ok) continue;
        auto run = [&](float fa, float ra, float fb, float rb, Vector3 n) {
            const float L = std::hypot(fb - fa, rb - ra); const int k = std::max(1, (int)std::ceil(L / 2.0f));
            for (int j = 0; j < k; j++) {
                const float t0 = (float)j / k, t1 = (float)(j + 1) / k;
                Vector3 a = F.at(fa + (fb - fa) * t0, 0, ra + (rb - ra) * t0), b = F.at(fa + (fb - fa) * t1, 0, ra + (rb - ra) * t1);
                a.y = surfY(a.x - SX, a.z - SZ) - 0.05f; b.y = surfY(b.x - SX, b.z - SZ) - 0.05f;
                decoQuad(mb, a, b, 0.0f, 1.0f, 3, 0.0f, L / k / 4.0f, n);
            }
        };
        const float gate = (H.style % 2 ? 1 : -1) * std::min(H.hw - 1.3f, H.hw * 0.45f);      // напротив двери - калитка (проём)
        run(f1, -w, f1, gate - 0.8f, F.dir(1, 0, 0)); run(f1, gate + 0.8f, f1, w, F.dir(1, 0, 0));
        run(f0, -w, f1, -w, F.dir(0, 0, -1)); run(f0, w, f1, w, F.dir(0, 0, 1));
    }
}

// шаг 5.50: огороды за домами. Три грядки (капуста, зелень, фасоль на жердях), штакетник с трёх сторон, бочка, пугало
struct Plot { float x, z, ang, hf, hr; };
static std::vector<Plot> gPlots;
static bool inPlot(float x, float z, float pad) {
    for (const Plot& P : gPlots) {
        const float dx = x - P.x, dz = z - P.z, c = std::cos(P.ang), s = std::sin(P.ang);
        if (std::fabs(dx * c + dz * s) < P.hf + pad && std::fabs(-dx * s + dz * c) < P.hr + pad) return true;
    }
    return false;
}
static void gardens(MeshBuilder& mb) {
    gPlots.clear();
    for (size_t i = 0; i < gHouses.size(); i++) {
        const House& H = gHouses[i];
        if ((H.kind != 0 && H.kind != 8) || H.style % 3 == 1) continue;          // у домов с палисадником огорода нет
        if ((i * 7 + (size_t)H.style) % 5 >= 3) continue;
        const float uH = H.x - SX, dH = H.z - SZ - riverV(uH);
        if (std::fabs(uH) > PLAY_U + 30 || dH < -PLAY_N - 40 || dH > PLAY_S + 40) continue;
        const Frame F(H.x, H.z, H.ang, 1, 0);
        const float hr = std::min(H.hw, 4.2f), hf = 3.3f, f0 = -(H.hd + 1.3f), f1 = f0 - 2.0f * hf, fc = (f0 + f1) * 0.5f;
        bool ok = true; float ymin = 1e9f, ymax = -1e9f;
        for (int a = -1; a <= 1 && ok; a++) for (int b = -1; b <= 1 && ok; b++) {
            const Vector3 p = F.at(fc + a * (hf + 0.7f), 0, b * (hr + 0.7f));
            const float u = p.x - SX, v = p.z - SZ, d = v - riverV(u);
            if (nearRoad(u, v, 1.0f) || std::fabs(d) < RIVER_W + QUAY + 2.0f || (u > PZ_U0 - 3 && u < PZ_U1 + 3 && d > 0 && d < PZ_D + 3)) ok = false;
            const float y = surfY(u, v); ymin = std::min(ymin, y); ymax = std::max(ymax, y);
        }
        if (!ok || ymax - ymin > 1.2f) continue;
        const Vector3 pc = F.at(fc, 0, 0);
        for (size_t j = 0; j < gHouses.size() && ok; j++) if (j != i) { const House& G = gHouses[j]; if (std::hypot(G.x - pc.x, G.z - pc.z) < std::hypot(G.hw, G.hd) + 5.2f) ok = false; }
        if (!ok || inPlot(pc.x, pc.z, 5.0f)) continue;
        gPlots.push_back({pc.x, pc.z, H.ang, hf + 0.5f, hr + 0.5f});
        auto Y = [&](float f, float r) { const Vector3 p = F.at(f, 0, r); return surfY(p.x - SX, p.z - SZ); };
        for (int b = 0; b < 3; b++) {
            const float bf = f0 - 0.6f - b * 2.0f, y = Y(bf - 0.65f, 0.0f), r0 = -hr + 0.45f, r1 = hr - 0.45f;
            mb.set(L_3D, M_DIRT, C(132, 96, 68));
            mb.box(F, bf - 1.3f, y - 0.6f, r0, bf, y + 0.20f, r1, 1.0f);
            const int kind = (b + H.style) % 3;
            if (kind == 0) {                                                     // капуста
                mb.set(L_3D, M_GRASS, C(170, 215, 170));
                for (int row = 0; row < 2; row++) for (float r = r0 + 0.35f; r < r1 - 0.2f; r += 0.62f) {
                    const float f = bf - 0.35f - row * 0.6f;
                    mb.cyl(F, f, r, y + 0.19f, y + 0.31f, 0.10f, 0.25f, 6);
                    mb.cyl(F, f, r, y + 0.31f, y + 0.46f, 0.25f, 0.06f, 6);
                }
            } else if (kind == 1) {                                              // зелень и морковь: три частых ряда
                mb.set(L_3D, M_GRASS, C(150, 235, 110));
                for (int row = 0; row < 3; row++) for (float r = r0 + 0.25f; r < r1 - 0.15f; r += 0.36f)
                    mb.cyl(F, bf - 0.25f - row * 0.4f, r + 0.1f * (row & 1), y + 0.19f, y + 0.46f + 0.08f * (row & 1), 0.14f, 0.01f, 5);
            } else {                                                             // фасоль на жердях
                for (float r = r0 + 0.5f; r < r1 - 0.3f; r += 0.95f) {
                    mb.set(L_3D, M_WOOD, C(150, 120, 86));
                    mb.cyl(F, bf - 0.65f, r, y + 0.15f, y + 2.0f, 0.03f, 0.025f, 4);
                    mb.set(L_3D, M_GRASS, C(120, 190, 96));
                    mb.cyl(F, bf - 0.65f, r, y + 0.25f, y + 1.1f, 0.30f, 0.24f, 6);
                    mb.cyl(F, bf - 0.65f, r, y + 1.1f, y + 1.75f, 0.24f, 0.05f, 6);
                }
            }
        }
        // штакетник: сзади и с боков, со стороны дома - открыто
        auto run = [&](float fa, float ra, float fb, float rb, Vector3 n) {
            const float L = std::hypot(fb - fa, rb - ra); const int k = std::max(1, (int)std::ceil(L / 2.0f));
            for (int j = 0; j < k; j++) {
                const float t0 = (float)j / k, t1 = (float)(j + 1) / k;
                Vector3 a = F.at(fa + (fb - fa) * t0, 0, ra + (rb - ra) * t0), b2 = F.at(fa + (fb - fa) * t1, 0, ra + (rb - ra) * t1);
                a.y = surfY(a.x - SX, a.z - SZ) - 0.05f; b2.y = surfY(b2.x - SX, b2.z - SZ) - 0.05f;
                decoQuad(mb, a, b2, 0.0f, 0.9f, 3, 0.0f, L / k / 4.0f, n);
            }
        };
        const float fb = f1 - 0.35f, w = hr + 0.3f;
        run(fb, -w, fb, w, F.dir(-1, 0, 0)); run(f0 + 0.2f, -w, fb, -w, F.dir(0, 0, -1)); run(f0 + 0.2f, w, fb, w, F.dir(0, 0, 1));
        {   // бочка с водой у ближнего угла
            const float y = Y(f0 - 0.1f, hr - 0.1f);
            mb.set(L_3D, M_WOOD, C(128, 98, 70));
            mb.cyl(F, f0 - 0.1f, hr - 0.1f, y - 0.1f, y + 0.85f, 0.34f, 0.37f, 10);
        }
        if (H.style % 4 == 0) {                                                  // пугало
            const float f = f0 - 2.6f, y = Y(f, 0.0f);
            mb.set(L_3D, M_WOOD, C(140, 112, 80));
            mb.cyl(F, f, 0.0f, y, y + 1.9f, 0.04f, 0.04f, 4);
            mb.box(F, f - 0.03f, y + 1.35f, -0.65f, f + 0.03f, y + 1.42f, 0.65f, 1.0f, true);
            mb.set(L_3D, M_WOOD, C(214, 190, 120));
            mb.cyl(F, f, 0.0f, y + 1.55f, y + 1.85f, 0.14f, 0.12f, 8);
            mb.cyl(F, f, 0.0f, y + 1.85f, y + 1.90f, 0.30f, 0.28f, 8);
            mb.cyl(F, f, 0.0f, y + 1.90f, y + 2.08f, 0.15f, 0.10f, 8);
        }
    }
    printf("SWISS gardens=%d\n", (int)gPlots.size());
}
// шаг 5.50: трава и цветы на лугах деревни. Карта клеток 1 x 1 м: где растёт трава и на какой высоте земля
static void lawn() {
    const int U0 = -(int)PLAY_U - 40, U1 = (int)PLAY_U + 40, V0 = -(int)PLAY_N - 90, V1 = (int)PLAY_S + 90, W = U1 - U0, Hh = V1 - V0;
    if (W < 8 || Hh < 8) return;
    const int W2 = W / 2 + 2, H2 = Hh / 2 + 2;
    std::vector<float> y2((size_t)W2 * H2);
    for (int j = 0; j < H2; j++) for (int i = 0; i < W2; i++) y2[(size_t)j * W2 + i] = surfY(U0 + i * 2.0f, V0 + j * 2.0f);
    std::vector<unsigned char> c((size_t)W * Hh, 0); std::vector<float> ys((size_t)W * Hh, 0.0f);
    int n = 0;
    for (int j = 0; j < Hh; j++) for (int i = 0; i < W; i++) {
        const float u = U0 + i + 0.5f, v = V0 + j + 0.5f, d = v - riverV(u);
        const float fx = (u - U0) * 0.5f, fz = (v - V0) * 0.5f; const int ix = (int)fx, iz = (int)fz; const float tx = fx - ix, tz = fz - iz;
        const float* p = &y2[(size_t)iz * W2 + ix];
        const float y = (p[0] * (1 - tx) + p[1] * tx) * (1 - tz) + (p[W2] * (1 - tx) + p[W2 + 1] * tx) * tz;
        ys[(size_t)j * W + i] = y - 0.03f;
        if (std::fabs(d) < RIVER_W + QUAY + 1.0f || nearRoad(u, v, 0.7f)) continue;
        if (u > PZ_U0 - 2 && u < PZ_U1 + 2 && d > 0 && d < PZ_D + 2) continue;
        const float grad = std::hypot(p[1] - p[0], p[W2] - p[0]) * 0.5f;
        if (forestK(u, v, y - baseY(u), grad) > 0.35f || grad > 0.6f) continue;
        if (inPlot(SX + u, SZ + v, 0.4f)) continue;
        c[(size_t)j * W + i] = 1; n++;
    }
    for (const House& H : gHouses) {                                             // под домами и у стен травы нет
        const float cs = std::cos(H.ang), sn = std::sin(H.ang), rad = std::hypot(H.hw, H.hd) + 1.5f;
        for (int j = std::max(0, (int)(H.z - SZ - rad - V0)); j <= std::min(Hh - 1, (int)(H.z - SZ + rad - V0)); j++)
            for (int i = std::max(0, (int)(H.x - SX - rad - U0)); i <= std::min(W - 1, (int)(H.x - SX + rad - U0)); i++) {
                const float dx = U0 + i + 0.5f - (H.x - SX), dz = V0 + j + 0.5f - (H.z - SZ);
                if (std::fabs(dx * cs + dz * sn) < H.hd + 0.9f && std::fabs(-dx * sn + dz * cs) < H.hw + 0.9f) c[(size_t)j * W + i] = 0;
            }
    }
    printf("SWISS grass cells=%d of %d\n", n, W * Hh);
    mdl::grassZoneMapH(SX + U0, SZ + V0, W, Hh, 2, std::move(c), std::move(ys));
}

#include "swiss_tour.inc"

void build(MeshBuilder& mb) {
    place();
    tourBuild(mb);
    // рельеф: клетка 5 м в деревне и вдоль реки, 20 м на склонах, 80 м на дальних плато. Вдоль набережных земля не рисуется:
    // там каменная стенка и настил (иначе берег - лесенка из клеток)
    auto riverCell = [](float u, float v, float G) {
        if (u < -RIV_U - 0.01f || u + G > RIV_U + 0.01f) return false;
        for (int k = 0; k < 4; k++) { const float cu = u + (k & 1) * G, cv = v + (k >> 1) * G; if (std::fabs(cv - riverV(cu)) < RIVER_W + 1.0f) return true; }
        return false;
    };
    terrain(mb, -RIV_U, RIV_U, -600, 600, 5.0f, [&](float u, float v) { return fineAt(u + 2.5f, v + 2.5f) && !riverCell(u, v, 5.0f); });
    terrain(mb, -1800, 1800, -1800, 1800, 10.0f, [&](float u, float v) { return !fineAt(u + 5.0f, v + 5.0f); });      // шаг 5.49: 10 м вместо 20
    // шаг 5.52: карта 12 x 12 км вместо 7,2 x 7,2. Среднее кольцо - клетка 20 м (было 40), дальнее - 40 м
    terrain(mb, -3200, 3200, -3200, 3200, 20.0f, [&](float u, float v) { return !(std::fabs(u + 10.0f) < 1800.0f && std::fabs(v + 10.0f) < 1800.0f); });
    terrain(mb, TU0, TU1, TV0, TV1, 40.0f, [&](float u, float v) { return !(std::fabs(u + 20.0f) < 3200.0f && std::fabs(v + 20.0f) < 3200.0f); });
    quay(mb);
    // улицы: асфальт, вдоль главной - тротуары из плитки
    const Color asph = C(232, 232, 236), pav = C(236, 232, 224);
    ribbon(mb, curve(street, ST_U0, ST_U1, 0), 3.25f, M_ASPHALT, asph, 0.07f, 4.0f);
    ribbon(mb, curve(street, ST_U0, ST_U1, 4.3f), 1.05f, M_PAVERS, pav, 0.13f, 2.0f);
    ribbon(mb, curve(street, ST_U0, ST_U1, -4.3f), 1.05f, M_PAVERS, pav, 0.13f, 2.0f);
    // дорога из деревни в обе стороны долины - декорация, туда не дойти
    ribbon(mb, curve(street, -OUT_U, ST_U0 + 3, 0), 3.0f, M_ASPHALT, asph, 0.05f, 4.0f);
    ribbon(mb, curve(street, ST_U1 - 3, OUT_U, 0), 3.0f, M_ASPHALT, asph, 0.05f, 4.0f);
    ribbon(mb, curve(lane, LN_U0, LN_U1, 0), 2.25f, M_ASPHALT, asph, 0.07f, 4.0f);
    ribbon(mb, curve(nst, NS_U0, NS_U1, 0), 2.25f, M_ASPHALT, asph, 0.07f, 4.0f);
    for (float xu : X_U) {
        std::vector<V2> p;
        for (float d = street(xu) + 3.0f; d <= lane(xu) - 2.0f; d += 1.0f) p.push_back({xu, riverV(xu) + d});
        ribbon(mb, p, 2.25f, M_ASPHALT, asph, 0.09f, 4.0f);
    }
    {   // дорожка с главной улицы вниз на Рыночную площадь
        const float pu = PZ_U1 - 3.0f;
        std::vector<V2> p;
        for (float d = PZ_D - 0.5f; d <= street(pu) - 5.2f; d += 1.0f) p.push_back({pu, riverV(pu) + d});
        ribbon(mb, p, 1.5f, M_PAVERS, pav, 0.08f, 2.0f);
    }
    for (int bi = 0; bi < 2; bi++) {   // дороги через мосты: от главной улицы до улицы на северном берегу
        const float bu = BR_U[bi];
        std::vector<V2> p;
        for (float d = street(bu) - 3.0f; d >= nst(bu) + 2.0f; d -= 1.0f) p.push_back({bu, riverV(bu) + d});
        ribbon(mb, p, 2.9f, M_ASPHALT, asph, 0.09f, 4.0f);
        bridge(mb, bi);
    }
    {   // шаг 5.55: бортовой камень вдоль улиц, поребрик у тротуара и у мощёной дорожки
        int made = 0;
        const Color kc = C(206, 202, 194), ec = C(182, 178, 170);
        auto nearAny = [](float u, const float* arr, int n, float r) { for (int i = 0; i < n; i++) if (std::fabs(u - arr[i]) < r) return true; return false; };
        const float pu = PZ_U1 - 3.0f;
        const std::vector<V2> st = curve(street, ST_U0, ST_U1, 0), ln = curve(lane, LN_U0, LN_U1, 0), ns = curve(nst, NS_U0, NS_U1, 0);
        auto stSkip = [&](float u, float sg) { return sg > 0 ? nearAny(u, X_U, 2, 3.4f) : (nearAny(u, BR_U, 2, 4.0f) || std::fabs(u - pu) < 2.3f); };
        mb.set(L_3D, M_CONCRETE, kc);
        for (float sg : {-1.0f, 1.0f}) {
            made += kerbRibbon(mb, st, sg * 3.19f, sg * 3.37f, 0.02f, 0.20f, stSkip);                    // между асфальтом и тротуаром
            made += kerbRibbon(mb, ln, sg * 2.21f, sg * 2.37f, 0.0f, 0.16f, [&](float u, float s) { return s < 0 && nearAny(u, X_U, 2, 3.2f); });
            made += kerbRibbon(mb, ns, sg * 2.21f, sg * 2.37f, 0.0f, 0.16f, [&](float u, float s) { return s > 0 && nearAny(u, BR_U, 2, 3.8f); });
        }
        mb.set(L_3D, M_CONCRETE, ec);
        for (float sg : {-1.0f, 1.0f}) made += kerbRibbon(mb, st, sg * 5.31f, sg * 5.43f, 0.02f, 0.18f, stSkip);     // наружный край тротуара
        for (float xu : X_U) {
            std::vector<V2> p;
            for (float d = street(xu) + 5.6f; d <= lane(xu) - 2.6f; d += 1.0f) p.push_back({xu, riverV(xu) + d});
            mb.set(L_3D, M_CONCRETE, kc);
            for (float sg : {-1.0f, 1.0f}) made += kerbRibbon(mb, p, sg * 2.21f, sg * 2.37f, 0.0f, 0.17f, [](float, float) { return false; });
        }
        {
            std::vector<V2> p;
            for (float d = PZ_D - 0.5f; d <= street(pu) - 5.6f; d += 1.0f) p.push_back({pu, riverV(pu) + d});
            mb.set(L_3D, M_CONCRETE, ec);
            for (float sg : {-1.0f, 1.0f}) made += kerbRibbon(mb, p, sg * 1.47f, sg * 1.59f, 0.0f, 0.15f, [](float, float) { return false; });
        }
        printf("CURBS swiss: %d pieces\n", made);
    }
    plaza(mb);
    for (size_t i = 0; i < gHouses.size(); i++) chalet(mb, gHouses[i], (int)i);
    rocks(mb);
    fences(mb);
    gardens(mb);
    lawn();
    {   // стела «домой»: синий столб с жёлтой полосой, как в Берлине и Пекине
        const Frame F(SX + gStele.x, SZ + gStele.z, 0, 1, surfY(gStele.x, gStele.z));
        mb.set(L_3D, M_WHITE, C(28, 78, 170)); mb.box(F, -0.32f, 0, -0.32f, 0.32f, 2.9f, 0.32f, 1.0f);
        mb.set(L_3D, M_WHITE, C(250, 206, 60)); mb.box(F, -0.34f, 2.2f, -0.34f, 0.34f, 2.5f, 0.34f, 1.0f);
        mb.set(L_3D, M_WHITE, C(246, 246, 250)); mb.box(F, -0.34f, 1.5f, -0.34f, 0.34f, 2.0f, 0.34f, 1.0f);
    }
}

V2 station() { place(); return {SX + gStele.x, SZ + gStele.z}; }
const std::string& prompt() { return gPrompt; }
int takeFly() { int f = gFly; gFly = 0; return f; }
void update(Shop& shop, Vector3 player, bool walk, bool act) {
    gPrompt.clear();
    if (!walk || !zone(player.x, player.z)) return;
    place();
    if (std::hypot(player.x - SX - gStele.x, player.z - SZ - gStele.z) > 3.2f) return;
    gPrompt = "вокзал: вернуться в Самару";
    if (!act) return;
    if (isl::ticket() != 8) {                                       // попали сюда без билета (меню администратора) - обратный билет продаётся на месте
        if (shop.money < TICKET) { shop.notify(TextFormat("Обратный билет стоит %d ₽ — не хватает денег", TICKET), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
        shop.money -= TICKET; snd::play(snd::COIN, 0.6f);
        shop.notify(TextFormat("Обратный билет куплен: −%d ₽", TICKET), 4.0f);
    }
    gFly = 8;
}

// план долины: луг, лес, скалы, река, дороги, дома; за пределами прогулки - темнее
void miniImage(int w, int h, float u0, float v0, float u1, float v1, std::vector<Color>& px) {
    place();
    px.assign((size_t)w * h, C(0, 0, 0));
    const float du = (u1 - u0) / w, dv = (v1 - v0) / h;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        const float u = u0 + (i + 0.5f) * du, v = v0 + (j + 0.5f) * dv, d = v - riverV(u);
        const float y = height(u, v), gx = (height(u + 3, v) - y) / 3.0f, gz = (height(u, v + 3) - y) / 3.0f, slope = std::hypot(gx, gz), rel = y - baseY(u);
        const float light = std::clamp(1.0f - (gx * 0.7f + gz * 0.5f) * 1.6f, 0.62f, 1.3f);       // свет с северо-запада: склоны читаются
        float r = 122, g = 160, b = 84;
        if (slope > 1.2f) { r = 150; g = 148; b = 150; }
        else if (forestK(u, v, rel, slope) > 0.5f) { r = 70; g = 110; b = 68; }
        r *= light; g *= light; b *= light;
        const float ad = std::fabs(d);
        if (ad < RIVER_W + QUAY - 3.0f) { r = 214; g = 208; b = 196; }                             // набережная
        if (plazaK(u, d) > 0.98f && d < PZ_D) { r = 226; g = 218; b = 200; }                       // площадь
        if (ad < RIVER_W) { r = 92; g = 164; b = 206; }
        if (nearRoad(u, v, 0.0f)) { r = 236; g = 232; b = 222; }
        if (onBridge(u, d, 0.0f)) { r = 200; g = 170; b = 130; }
        if (u < -PLAY_U || u > PLAY_U || d < -PLAY_N || d > PLAY_S) { r *= 0.62f; g *= 0.62f; b *= 0.66f; }
        px[(size_t)j * w + i] = C((int)std::min(r, 255.0f), (int)std::min(g, 255.0f), (int)std::min(b, 255.0f));
    }
    for (const House& H : gHouses) {                                // дома - поверх
        const float c = std::cos(H.ang), s = std::sin(H.ang), rad = std::hypot(H.hw, H.hd);
        const int i0 = std::max(0, (int)((H.x - SX - rad - u0) / du)), i1 = std::min(w - 1, (int)((H.x - SX + rad - u0) / du) + 1);
        const int j0 = std::max(0, (int)((H.z - SZ - rad - v0) / dv)), j1 = std::min(h - 1, (int)((H.z - SZ + rad - v0) / dv) + 1);
        for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
            const float dx = u0 + (i + 0.5f) * du - (H.x - SX), dz = v0 + (j + 0.5f) * dv - (H.z - SZ);
            if (std::fabs(dx * c + dz * s) < H.hd && std::fabs(-dx * s + dz * c) < H.hw)
                px[(size_t)j * w + i] = H.kind == 1 ? C(230, 226, 214) : H.kind == 4 ? C(70, 110, 190) : H.kind == 6 ? C(236, 190, 64) : H.kind == 3 || H.kind == 7 ? C(104, 80, 60) : C(150, 92, 66);
        }
    }
}

// шаг 5.57: валуны. В горах - большие и редкие (высоко на склонах и у обрывов), в лесу - средние и помельче, гнёздами;
// у домов, дорог, реки и на площади камней нет. Места считаются один раз: по ним идут и сетка, и столкновения, и ели.
static void rocksGen() {
    static bool done = false;
    if (done) return;
    done = true;
    place();
    RNG rng(5571);
    auto clear = [&](float u, float v, float pad, float housePad) {
        const float d = v - riverV(u);
        if (std::fabs(u) > RIV_U - 20.0f) return false;                                      // русло водопада и горной реки
        if (tourW(u, v) > 0.0f) return false;                                                // шаг 5.58: и не на трассах туров
        if (nearRoad(u, v, pad) || std::fabs(d) < RIVER_W + QUAY + 3.0f + pad || plazaK(u, d) > 0.2f) return false;
        for (const House& h : gHouses) if (std::hypot(h.x - SX - u, h.z - SZ - v) < std::hypot(h.hw, h.hd) + housePad) return false;
        for (const RockS& k : gRocks) if (std::hypot(k.u - u, k.v - v) < (k.r + pad) * 1.6f) return false;
        return true;
    };
    auto slope = [&](float u, float v) { const float e = 2.0f; return std::hypot(height(u + e, v) - height(u - e, v), height(u, v + e) - height(u, v - e)) / (2 * e); };
    int big = 0, mid = 0;
    for (int i = 0; i < 60000 && big < 46; i++) {                 // горы: редко, крупно
        const float u = rng.range(-620, 620), v = rng.range(-460, 540);
        const float rel = height(u, v) - baseY(u), g = slope(u, v);
        if (rel < 16.0f || g > 0.85f || g < 0.12f) continue;
        const float r = rng.range(2.4f, 5.6f);
        if (!clear(u, v, r, 38.0f)) continue;
        gRocks.push_back({u, v, r, rng.range(0.62f, 0.95f), rng.next(), 0}); big++;
    }
    for (int i = 0; i < 90000 && mid < 190; i++) {                // лес: средние, часто по два-три рядом
        const float u = rng.range(-420, 420), v = rng.range(-300, 360);
        const float rel = height(u, v) - baseY(u), g = slope(u, v);
        if (forestK(u, v, rel, g) < 0.5f || g > 0.7f) continue;
        const float r = rng.range(0.55f, 1.7f);
        if (!clear(u, v, r, 15.0f)) continue;
        gRocks.push_back({u, v, r, rng.range(0.55f, 0.85f), rng.next(), 1}); mid++;
        const int more = rng.irange(0, 2);
        for (int k = 0; k < more; k++) {
            const float a = rng.range(0, 6.28f), rr = r * rng.range(0.3f, 0.6f), dd = (r + rr) * rng.range(0.95f, 1.5f);
            const float u2 = u + std::cos(a) * dd, v2 = v + std::sin(a) * dd;
            if (nearRoad(u2, v2, rr + 0.5f)) continue;
            gRocks.push_back({u2, v2, rr, rng.range(0.55f, 0.8f), rng.next(), 1});
        }
    }
    printf("ROCKS swiss: big=%d forest=%d total=%d\n", big, mid, (int)gRocks.size());
    {   // ближайшие к деревне: для снимков и проверки
        std::vector<const RockS*> o; for (const RockS& k : gRocks) o.push_back(&k);
        std::sort(o.begin(), o.end(), [](const RockS* a, const RockS* b) { return std::hypot(a->u, a->v) < std::hypot(b->u, b->v); });
        int nb = 0, nf = 0;
        for (const RockS* k : o) {
            const bool inPlay = !(k->u < -PLAY_U || k->u > PLAY_U || k->v - riverV(k->u) < -PLAY_N || k->v - riverV(k->u) > PLAY_S);
            if ((k->kind == 0 && nb++ < 4) || (k->kind == 1 && k->r > 1.1f && nf++ < 4)) printf("ROCK kind=%d u=%.0f v=%.0f r=%.1f walk=%d\n", k->kind, k->u, k->v, k->r, (int)inPlay);
        }
    }
}
static void rocks(MeshBuilder& mb) {
    rocksGen();
    for (const RockS& k : gRocks) {
        const int sh = (int)(k.seed % 28);
        const Color c = C(236 - sh, 234 - sh, 230 - sh);
        // на склоне камень сидит по нижнему краю: берём самую низкую точку земли под ним и утапливаем
        float y = surfY(k.u, k.v);
        for (int a = 0; a < 6; a++) y = std::min(y, surfY(k.u + std::cos(a * 1.047f) * k.r * 0.8f, k.v + std::sin(a * 1.047f) * k.r * 0.8f));
        rock::boulder(mb, SX + k.u, y - k.r * 0.06f, SZ + k.v, k.r, k.seed, c, k.flat, k.r > 0.5f ? 2 : 1);
    }
}

void addModels() {
    place();
    rocksGen();
    RNG rng(9131);
    auto freeSpot = [&](float u, float v, float pad) {
        const float d = v - riverV(u);
        for (const RockS& k : gRocks) if (std::fabs(k.u - u) < k.r + pad && std::hypot(k.u - u, k.v - v) < k.r + pad * 0.6f) return false;       // шаг 5.57: не в валуне
        if (nearRoad(u, v, pad) || std::fabs(d) < RIVER_W + QUAY + 2.0f + pad || plazaK(u, d) > 0.35f) return false;
        if (tourW(u, v) > 0.0f) return false;                           // шаг 5.58: трассы туров
        for (const House& h : gHouses) if (h.kind == 11 && std::hypot(h.x - SX - u, h.z - SZ - v) < 22.0f + pad) return false;      // у вертолётной площадки деревьев нет
        for (const House& h : gHouses) if (std::hypot(h.x - SX - u, h.z - SZ - v) < std::hypot(h.hw, h.hd) + pad + 1.0f) return false;
        return true;
    };
    int spruce = 0, trees = 0, lamps = 0, benches = 0;
    const char* SP[2] = {"spruce", "spruce_b"};
    if (mdl::has("spruce")) for (int i = 0; i < 110000 && spruce < 8200; i++) {      // ельники на склонах вокруг долины: ближние - гуще
        const bool nearBand = i % 3 != 0;
        const float u = nearBand ? rng.range(-640, 640) : rng.range(-1300, 1300), v = nearBand ? rng.range(-470, 560) : rng.range(-1000, 1250);
        const float y = height(u, v), rel = y - baseY(u), e = 2.0f;
        const float grad = std::hypot(height(u + e, v) - height(u - e, v), height(u, v + e) - height(u, v - e)) / (2 * e);
        if (forestK(u, v, rel, grad) < 0.5f || !freeSpot(u, v, 2.0f)) continue;
        const char* nm = (i % 14 == 0 && mdl::has(SP[1])) ? SP[1] : "spruce";      // голубая ель - редко
        mdl::addAt(nm, SX + u, surfY(u, v) - 0.3f, SZ + v, rng.range(0, 6.28f), rng.range(1.25f, 2.1f), rng.range(1.0f, 1.4f));
        spruce++;
    }
    if (mdl::has("spruce")) {                                        // шаг 5.61: ельники под трассами вертолёта - с воздуха лес стоит, а не нарисован
        const int want = plat::isAndroid() ? 2600 : 6500; int got = 0;
        for (int i = 0; i < 200000 && got < want; i++) {
            float cu = 0, cv = 0;
            if (!tourCorridor(i % 3, rng.range(0.02f, 0.98f), &cu, &cv)) break;
            const float off = rng.range(0.15f, 1.0f) * rng.range(0.3f, 1.0f) * 330.0f, an = rng.range(0, 6.28f);
            const float u = cu + std::cos(an) * off, v = cv + std::sin(an) * off;
            if (std::fabs(u) > 2900.0f || std::fabs(v) > 2900.0f || (std::fabs(u) < 640.0f && v > -470.0f && v < 560.0f && i % 4)) continue;
            const float y = height(u, v), rel = y - baseY(u), e = 2.0f;
            if (rel > 740.0f) continue;                              // выше границы леса
            const float grad = std::hypot(height(u + e, v) - height(u - e, v), height(u, v + e) - height(u, v - e)) / (2 * e);
            if (forestK(u, v, rel, grad) < 0.5f || !freeSpot(u, v, 2.0f)) continue;
            mdl::addAt((i % 14 == 0 && mdl::has(SP[1])) ? SP[1] : "spruce", SX + u, surfY(u, v) - 0.3f, SZ + v, rng.range(0, 6.28f), rng.range(1.3f, 2.3f), rng.range(1.0f, 1.45f));
            got++;
        }
        spruce += got;
    }
    const char* TR[6] = {"tree_a", "tree_b", "tree_c", "spruce", "bush_a", "bush_c"};
    for (int i = 0; i < 1400 && trees < 260; i++) {                   // деревья и кусты в самой деревне и на лугах
        const float u = rng.range(-340, 340), d = rng.range(-230, 330), v = riverV(u) + d;
        const char* nm = TR[i % 6];
        if (!mdl::has(nm) || !freeSpot(u, v, 2.5f)) continue;
        mdl::addAt(nm, SX + u, surfY(u, v) - 0.1f, SZ + v, rng.range(0, 6.28f), rng.range(0.8f, 1.25f), rng.range(0.95f, 1.2f));
        trees++;
    }
    if (mdl::has("lamp_street")) {
        for (float u = ST_U0 + 12; u < ST_U1; u += 30.0f) {
            const std::vector<V2> p = curve(street, u, u, 5.6f);
            if (p.empty()) continue;
            mdl::addAt("lamp_street", SX + p[0].x, surfY(p[0].x, p[0].z), SZ + p[0].z, 1.5708f, 0.85f);
            lamps++;
        }
        for (float u = NS_U0 + 20; u < NS_U1; u += 40.0f) {
            const std::vector<V2> p = curve(nst, u, u, 3.4f);
            if (p.empty() || nearRoad(p[0].x, p[0].z, 0.2f)) continue;
            mdl::addAt("lamp_street", SX + p[0].x, surfY(p[0].x, p[0].z), SZ + p[0].z, 1.5708f, 0.85f);
            lamps++;
        }
        for (int side = -1; side <= 1; side += 2) for (float u = -280.0f; u <= 280.0f; u += 35.0f) {      // фонари вдоль набережных
            if (parapetGap(u) || std::fabs(u - BR_U[0]) < 8 || std::fabs(u - BR_U[1]) < 8) continue;
            const float v = riverV(u) + side * (RIVER_W + QUAY - 1.6f);
            mdl::addAt("lamp_street", SX + u, surfY(u, v), SZ + v, side > 0 ? 3.1416f : 0.0f, 0.8f);
            lamps++;
        }
    }
    if (mdl::has("bench_wood")) {
        for (int side = -1; side <= 1; side += 2) for (float u = -262.0f; u <= 280.0f; u += 35.0f) {      // скамейки на набережных, лицом к реке
            if (std::fabs(u - BR_U[0]) < 9 || std::fabs(u - BR_U[1]) < 9) continue;
            const float v = riverV(u) + side * (RIVER_W + 3.2f);
            mdl::addAt("bench_wood", SX + u, surfY(u, v), SZ + v, side > 0 ? 3.1416f : 0.0f, 1.0f);
            benches++;
        }
        for (int i = 0; i < 4; i++) {                                  // и вокруг фонтана
            const float a = 0.7854f + i * 1.5708f, u = FOUNT_U + std::cos(a) * 5.2f, v = riverV(FOUNT_U) + FOUNT_D + std::sin(a) * 5.2f;
            mdl::addAt("bench_wood", SX + u, std::max(surfY(u, v), 0.0f) + 0.02f, SZ + v, 1.5708f - a + 3.1416f, 1.0f);
            benches++;
        }
    }
    printf("SWISS houses=%d spruce=%d trees=%d lamps=%d benches=%d\n", (int)gHouses.size(), spruce, trees, lamps, benches);
}

// шаг 5.58: высоты по сетке 10 м на 3,6 x 3,6 км (для выбора мест высадки вертолётных туров)
bool dumpHeights(const char* path) {
    place();
    FILE* f = fopen(path, "wb"); if (!f) return false;
    for (int j = 0; j <= 350; j++) for (int i = 0; i <= 350; i++) { float h = height(-1750.0f + i * 10.0f, -1750.0f + j * 10.0f); fwrite(&h, 4, 1, f); }
    fclose(f); return true;
}
bool selfTest() {
    if (getenv("SW_DUMP")) dumpHeights(getenv("SW_DUMP"));
    place();
    int bad = 0, checks = 0;
    float yw = 0; const V2 a = arrival(yw);
    checks++; if (blocked(a.x, a.z, 0.3f)) { bad++; printf("SWTEST arrival blocked\n"); }
    // по улицам на обоих берегах и по обоим мостам можно пройти, в реку и сквозь дома - нельзя
    for (float u = ST_U0 + 6; u < ST_U1 - 6; u += 3.0f) { checks++; if (blocked(SX + u, SZ + riverV(u) + street(u), 0.3f)) { bad++; printf("SWTEST street blocked u=%.0f\n", u); } }
    for (float u = NS_U0 + 6; u < NS_U1 - 6; u += 3.0f) { checks++; if (blocked(SX + u, SZ + riverV(u) + nst(u), 0.3f)) { bad++; printf("SWTEST north street blocked u=%.0f\n", u); } }
    for (float bu : BR_U) for (float d = street(bu); d > nst(bu); d -= 1.0f) { checks++; if (blocked(SX + bu, SZ + riverV(bu) + d, 0.3f)) { bad++; printf("SWTEST bridge road blocked u=%.0f d=%.0f\n", bu, d); } }
    for (float u = -300; u < 300; u += 10.0f) if (std::fabs(u - BR_U[0]) > 6 && std::fabs(u - BR_U[1]) > 6) for (float d = -RIVER_W; d <= RIVER_W; d += 10) {
        checks++; if (!blocked(SX + u, SZ + riverV(u) + d, 0.3f)) { bad++; printf("SWTEST river open u=%.0f\n", u); } }
    // вода закрывает дно, а берег у самой воды выше неё; настил мостов вровень с набережной
    for (float u = -300; u <= 300; u += 25.0f) {
        checks++; if (height(u, riverV(u)) > waterY(u) - 0.5f) { bad++; printf("SWTEST river bed above water u=%.0f\n", u); }
        checks++; if (height(u, riverV(u) + RIVER_W + 1.0f) < waterY(u) || height(u, riverV(u) - RIVER_W - 1.0f) < waterY(u)) { bad++; printf("SWTEST bank under water u=%.0f\n", u); }
    }
    for (int i = 0; i < 2; i++) for (int s = -1; s <= 1; s += 2) {
        const float g = floorY(SX + BR_U[i], SZ + riverV(BR_U[i]) + s * (BRIDGE_HL + 0.3f));
        checks++; if (std::fabs(g - deckY(i)) > 0.25f) { bad++; printf("SWTEST bridge %d end step: ground %.2f deck %.2f\n", i, g, deckY(i)); }
    }
    // шаг 5.47: по набережным можно гулять вдоль всей деревни, пол под ногами без ступенек
    float maxStep = 0;
    for (int s = -1; s <= 1; s += 2) for (float u = -290; u <= 290; u += 2.0f) {
        checks++; if (blocked(SX + u, SZ + riverV(u) + s * (RIVER_W + 3.0f), 0.3f)) { bad++; printf("SWTEST quay blocked u=%.0f side=%d\n", u, s); }
        float prev = floorY(SX + u, SZ + riverV(u) + s * (RIVER_W + 0.6f));
        for (float q = 1.0f; q <= 24.0f; q += 0.4f) { const float y = floorY(SX + u, SZ + riverV(u) + s * (RIVER_W + q)); maxStep = std::max(maxStep, std::fabs(y - prev)); prev = y; }
    }
    checks++; if (maxStep > 0.30f) { bad++; printf("SWTEST quay step %.2f\n", maxStep); }
    // Рыночная площадь: ровная, на высоте пола магазинов; ко входу каждого помещения можно подойти, с улицы на площадь ведёт дорожка
    for (int i = 0; i < NSHOP; i++) {
        const ShopDef& S = SHOPS[i];
        const float c = std::cos(S.ang), s = std::sin(S.ang);
        for (int k = -1; k <= 1; k++) for (int j = -1; j <= 1; j++) {
            const float y = height(S.u + c * S.hd * k - s * S.hw * j, S.v + s * S.hd * k + c * S.hw * j);
            checks++; if (std::fabs(y) > 0.01f) { bad++; printf("SWTEST shop %d floor %.3f\n", i, y); }
        }
        const float du = S.u + c * (S.hd + 1.0f), dv = S.v + s * (S.hd + 1.0f);
        checks++; if (blocked(SX + du, SZ + dv, 0.3f)) { bad++; printf("SWTEST shop %d door blocked\n", i); }
        checks++; if (std::fabs(floorY(SX + du, SZ + dv)) > 0.08f) { bad++; printf("SWTEST shop %d doorstep %.2f\n", i, floorY(SX + du, SZ + dv)); }
        checks++; if (blocked(SX + S.u, SZ + S.v, 0.3f)) { bad++; printf("SWTEST shop %d inside blocked by sw::blocked\n", i); }
    }
    { const float pu = PZ_U1 - 3.0f; float prev = floorY(SX + pu, SZ + riverV(pu) + PZ_D - 2.0f), st = 0;
      for (float d = PZ_D - 2.0f; d <= street(pu); d += 0.5f) {
          checks++; if (blocked(SX + pu, SZ + riverV(pu) + d, 0.3f)) { bad++; printf("SWTEST plaza path blocked d=%.0f\n", d); }
          const float y = floorY(SX + pu, SZ + riverV(pu) + d); st = std::max(st, std::fabs(y - prev)); prev = y; }
      checks++; if (st > 0.30f) { bad++; printf("SWTEST plaza path step %.2f\n", st); } }
    checks++; if (!blocked(SX + FOUNT_U, SZ + riverV(FOUNT_U) + FOUNT_D, 0.3f)) { bad++; printf("SWTEST fountain open\n"); }
    int north = 0, south = 0, shops = 0, kinds[10] = {0};
    for (const House& h : gHouses) {
        checks++; if (h.kind != 6 && h.kind != 11 && !blocked(h.x, h.z, 0.3f) && std::fabs(h.x - SX) < PLAY_U) { bad++; printf("SWTEST house open\n"); }
        const float u = h.x - SX, d = h.z - SZ - riverV(u);
        if (std::fabs(u) < PLAY_U && d > -PLAY_N && d < PLAY_S && h.kind != 3 && h.kind != 7) (d < 0 ? north : south)++;
        if (h.kind == 6) shops++;
        if (h.kind >= 0 && h.kind < 10) kinds[h.kind]++;
    }
    checks++; if (north < 12 || south < 30) { bad++; printf("SWTEST village: north=%d south=%d\n", north, south); }
    checks++; if (shops != NSHOP) { bad++; printf("SWTEST shops=%d\n", shops); }
    checks++; if (kinds[1] != 1 || kinds[2] != 1 || kinds[4] != 1) { bad++; printf("SWTEST landmarks: church=%d hotel=%d station=%d\n", kinds[1], kinds[2], kinds[4]); }
    checks++; if (kinds[7] < 2 || kinds[8] < 6 || kinds[9] < 3) { bad++; printf("SWTEST house kinds: mazot=%d farm=%d big=%d\n", kinds[7], kinds[8], kinds[9]); }
    // дома стоят на земле: цоколь не выше 3,5 м там, где ходит игрок
    float maxDrop = 0, maxSlope = 0, top = -1e9f;
    for (const House& h : gHouses) {
        const float u = h.x - SX, d = h.z - SZ - riverV(u);
        if (std::fabs(u) > PLAY_U || d > PLAY_S || d < -PLAY_N) continue;
        maxDrop = std::max(maxDrop, h.drop); checks++; if (h.drop > 5.3f) { bad++; printf("SWTEST plinth %.1f m\n", h.drop); }
    }
    for (float u = ST_U0; u < ST_U1; u += 2.0f) maxSlope = std::max(maxSlope, std::fabs(height(u + 2, riverV(u + 2) + street(u + 2)) - height(u, riverV(u) + street(u))) / 2.0f);
    float drop = 0;      // шаг 5.49: деревня на полке посреди склона - к югу гора выше деревни, к северу земля уходит далеко вниз
    for (float u = -1500; u <= 1500; u += 50) for (float v = 0; v <= 2500; v += 50) top = std::max(top, height(u, v));
    for (float u = -1200; u <= 1200; u += 50) for (float v = -2000; v <= 0; v += 50) drop = std::min(drop, height(u, v));
    checks++; if (drop > -150) { bad++; printf("SWTEST valley below the village is too shallow %.0f\n", drop); }
    checks++; if (maxSlope > 0.16f) { bad++; printf("SWTEST street too steep %.2f\n", maxSlope); }
    checks++; if (top < 900) { bad++; printf("SWTEST wall too low %.0f\n", top); }
    printf("SWTEST checks=%d bad=%d houses=%d north=%d south=%d shops=%d mazot=%d farm=%d big=%d max_plinth=%.1f street_slope=%.3f quay_step=%.2f wall_top=%.0f drop=%.0f %s\n", checks, bad, (int)gHouses.size(), north, south, shops,
           kinds[7], kinds[8], kinds[9], maxDrop, maxSlope, maxStep, top, drop, bad ? "FAIL" : "PASS");
    return bad == 0;
}

}  // namespace sw
