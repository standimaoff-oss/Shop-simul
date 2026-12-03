// Шаг 5.8: погода, времена года, плавное время суток. См. env.h
#include "env.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace env {

State S;
bool tropic = false;
bool alpine = false;

static const float LAT = 53.2f * DEG2RAD;       // Самара
static unsigned rnd() { S.seed = S.seed * 1664525u + 1013904223u; return S.seed >> 8; }
static float rf() { return (rnd() & 0xFFFF) / 65535.0f; }
static float lerp(float a, float b, float t) { return a + (b - a) * t; }
static Vector3 lerp3(Vector3 a, Vector3 b, float t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t)}; }
static float sat(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
static float ramp(float x, float a, float b) { return sat((x - a) / (b - a)); }

const char* kindName(int k) {
    static const char* N[KIND_COUNT] = {"ясно", "облачно", "пасмурно", "дождь", "гроза", "туман", "снег", "морось", "ливень", "метель", "дымка", "грибной дождь"};
    return N[std::clamp(k, 0, KIND_COUNT - 1)];
}
const char* seasonName(int s) {
    static const char* N[4] = {"Лето", "Осень", "Зима", "Весна"};
    return N[s & 3];
}
const char* monthName(int m) {
    static const char* N[12] = {"января", "февраля", "марта", "апреля", "мая", "июня", "июля", "августа", "сентября", "октября", "ноября", "декабря"};
    return N[((m % 12) + 12) % 12];
}

// средняя температура по дню года: январь около -11, июль около +21
static float meanTemp(float yd) { return 5.0f - 16.0f * std::cos((yd - 15.0f) / 360.0f * 2.0f * PI); }

// ключевые состояния неба по высоте солнца над горизонтом (градусы)
struct Key { float e; Vector3 sun, sky, gnd, zen, hor, cloud; float fog, night, emis, expo, disk; };
static const Key KEYS[] = {
    // глубокая ночь: светит луна
    {-12, {0.10f, 0.13f, 0.22f}, {0.035f, 0.045f, 0.085f}, {0.02f, 0.02f, 0.025f}, {0.016f, 0.027f, 0.068f}, {0.060f, 0.075f, 0.125f}, {0.09f, 0.10f, 0.14f}, 0.00095f, 1.0f, 4.0f, 1.25f, 2.5f},
    // сумерки: прямого света нет, небо ещё светится
    {-5, {0.0f, 0.0f, 0.0f}, {0.10f, 0.12f, 0.21f}, {0.045f, 0.045f, 0.055f}, {0.05f, 0.08f, 0.20f}, {0.36f, 0.27f, 0.30f}, {0.30f, 0.26f, 0.32f}, 0.00090f, 0.85f, 3.4f, 1.22f, 0.0f},
    // солнце на горизонте
    {0, {0.9f, 0.38f, 0.14f}, {0.20f, 0.21f, 0.33f}, {0.10f, 0.085f, 0.085f}, {0.15f, 0.22f, 0.46f}, {0.98f, 0.55f, 0.30f}, {1.0f, 0.66f, 0.50f}, 0.00088f, 0.6f, 2.8f, 1.12f, 0.75f},
    // низкое солнце (закат и рассвет)
    {7, {2.2f, 1.15f, 0.50f}, {0.26f, 0.28f, 0.42f}, {0.14f, 0.11f, 0.10f}, {0.22f, 0.30f, 0.55f}, {0.96f, 0.63f, 0.40f}, {1.0f, 0.78f, 0.62f}, 0.00085f, 0.30f, 2.0f, 1.05f, 0.6f},
    // «золотой час»
    {16, {2.5f, 1.85f, 1.25f}, {0.35f, 0.42f, 0.60f}, {0.18f, 0.16f, 0.14f}, {0.21f, 0.36f, 0.66f}, {0.86f, 0.78f, 0.70f}, {1.0f, 0.93f, 0.85f}, 0.00076f, 0.0f, 1.0f, 1.0f, 0.5f},
    // день
    {32, {2.45f, 2.30f, 2.05f}, {0.42f, 0.52f, 0.70f}, {0.20f, 0.19f, 0.17f}, {0.20f, 0.40f, 0.74f}, {0.73f, 0.81f, 0.89f}, {1.0f, 1.0f, 1.0f}, 0.00070f, 0.0f, 1.0f, 1.0f, 0.45f},
};
static const int NKEYS = (int)(sizeof(KEYS) / sizeof(KEYS[0]));

static Vector3 dirFrom(float elevDeg, float azimDeg) {       // азимут: 0 = с севера (-z), 90 = с востока (+x)
    float e = elevDeg * DEG2RAD, a = azimDeg * DEG2RAD;
    return Vector3Normalize({std::sin(a) * std::cos(e), std::sin(e), -std::cos(a) * std::cos(e)});
}

static void calendar(int day, float clockMin) {
    static const float START[4] = {193.0f, 261.0f, 8.0f, 96.0f};      // 15 июля, 23 сентября, 10 января, 8 апреля
    float yd = START[S.startSeason & 3] + (std::max(1, day) - 1) * 5.0f + clockMin / 1440.0f * 5.0f;      // игровой день = 5 календарных
    yd = std::fmod(yd, 360.0f);
    S.yearDay = yd;
    S.month = (int)(yd / 30.0f) % 12;
    S.dom = (int)std::fmod(yd, 30.0f) + 1;
    S.season = (S.month >= 5 && S.month <= 7) ? 0 : (S.month >= 8 && S.month <= 10) ? 1 : (S.month == 11 || S.month <= 1) ? 2 : 3;
    // листва: желтеет с начала сентября, облетает в октябре, распускается с конца апреля
    S.leafAutumn = (yd >= 240 && yd < 330) ? ramp(yd, 243, 282) : 0.0f;
    if (yd >= 272) S.leafFall = ramp(yd, 272, 304);
    else if (yd < 108) S.leafFall = 1.0f;
    else S.leafFall = 1.0f - ramp(yd, 108, 132);
    S.leafFresh = (yd >= 108 && yd < 160) ? 1.0f - ramp(yd, 125, 158) : 0.0f;
    // трава: летом зелёная, к осени желтеет, после зимы бурая, в мае ярко-зелёная
    Vector3 summer{1, 1, 1}, autumn{1.16f, 1.0f, 0.74f}, brown{1.08f, 0.90f, 0.66f}, fresh{0.92f, 1.10f, 0.86f};
    if (yd >= 160 && yd < 243) S.grass = summer;
    else if (yd >= 243 && yd < 300) S.grass = lerp3(summer, autumn, ramp(yd, 243, 285));
    else if (yd >= 300 || yd < 100) S.grass = lerp3(autumn, brown, yd >= 300 ? ramp(yd, 300, 330) : 1.0f);
    else if (yd < 130) S.grass = lerp3(brown, fresh, ramp(yd, 100, 128));
    else S.grass = lerp3(fresh, summer, ramp(yd, 130, 160));
}

static void pickWeather(float hour) {
    float t = S.tempC;
    bool frost = t < 0.5f;
    float w[KIND_COUNT];
    w[CLEAR] = 34; w[CLOUDY] = 26; w[OVERCAST] = 15;
    w[RAIN] = frost ? 0 : 13; w[STORM] = (!frost && t > 13) ? 5 : 0;
    w[FOG] = (hour < 9 || hour > 21) ? (S.season == 1 || S.season == 3 ? 9.0f : 4.0f) : 1.0f;
    w[SNOW] = frost ? 30 : 0;
    if (S.season == 1) { w[RAIN] *= 1.7f; w[OVERCAST] *= 1.5f; w[CLEAR] *= 0.7f; }
    if (S.season == 2) { w[CLEAR] *= 0.7f; w[OVERCAST] *= 1.4f; if (S.snow < 0.75f) w[SNOW] *= 2.5f; }
    if (S.kind == RAIN) w[STORM] *= 2.0f;
    // шаг 5.42: новые виды погоды
    const bool dayTime = hour > 7.5f && hour < 20.0f;
    w[DRIZZLE] = frost ? 0 : 6.0f * (S.season == 1 ? 1.8f : S.season == 3 ? 1.3f : 1.0f);
    w[DOWNPOUR] = (!frost && t > 10) ? 3.5f * (S.season == 0 ? 1.5f : 1.0f) * (S.kind == RAIN || S.kind == OVERCAST ? 1.6f : 1.0f) : 0;
    w[BLIZZARD] = frost ? 7.0f * (t < -6 ? 1.5f : 1.0f) : 0;
    w[HAZE] = (t > 15 && dayTime) ? 6.0f : 0;
    w[SUNSHOWER] = (!frost && t > 8 && dayTime) ? 4.0f : 0;
    w[S.kind] *= 0.35f;                          // одна и та же погода подряд - реже
    float sum = 0;
    for (float x : w) sum += x;
    float r = rf() * sum;
    int k = 0;
    for (; k < KIND_COUNT - 1; k++) { r -= w[k]; if (r < 0) break; }
    S.kind = k;
    S.left = k == STORM ? 50 + rf() * 70 : k == FOG ? 90 + rf() * 120 : k == RAIN || k == SNOW ? 100 + rf() * 220
           : k == DOWNPOUR ? 25 + rf() * 40 : k == SUNSHOWER ? 35 + rf() * 45 : k == BLIZZARD ? 80 + rf() * 130 : k == DRIZZLE ? 120 + rf() * 200 : 150 + rf() * 330;
}

static float gPrevClock = -1; static int gPrevDay = -1;
static float gSinceRain = 1e6f;                 // шаг 5.42: игровых минут после дождя (радуга держится около получаса)
static int gSunsetForce = -1;
// шаг 5.42: шесть видов зари. glow - зарево у горизонта; hor, zen, sun, cloud - во сколько раз меняются цвета горизонта,
// зенита, солнечного света и облаков; fog - дымка
struct Dawn { const char* name; Vector3 glow, hor, zen, sun, cloud; float fog; };
static const Dawn DAWNS[6] = {
    {"золотая",          {1.00f, 0.62f, 0.20f}, {1.00f, 1.00f, 1.00f}, {1.00f, 1.00f, 1.00f}, {1.00f, 1.00f, 1.00f}, {1.00f, 0.95f, 0.85f}, 1.0f},
    {"алая",             {1.00f, 0.25f, 0.10f}, {1.08f, 0.72f, 0.62f}, {0.90f, 0.85f, 1.00f}, {1.05f, 0.78f, 0.70f}, {1.05f, 0.70f, 0.62f}, 1.1f},
    {"розово-сиреневая", {1.00f, 0.42f, 0.62f}, {1.02f, 0.80f, 1.02f}, {1.05f, 0.88f, 1.25f}, {1.00f, 0.85f, 0.95f}, {1.05f, 0.78f, 0.95f}, 1.0f},
    {"лимонная",         {0.95f, 0.88f, 0.45f}, {0.95f, 1.05f, 0.85f}, {0.85f, 1.00f, 1.10f}, {1.00f, 1.02f, 0.90f}, {1.00f, 1.00f, 0.90f}, 0.8f},
    {"огненная",         {1.00f, 0.40f, 0.05f}, {1.10f, 0.80f, 0.55f}, {1.20f, 0.80f, 1.30f}, {1.10f, 0.85f, 0.60f}, {1.10f, 0.72f, 0.50f}, 1.0f},
    {"персиковая",       {0.95f, 0.62f, 0.48f}, {1.00f, 0.92f, 0.88f}, {1.00f, 0.95f, 1.00f}, {1.00f, 0.92f, 0.86f}, {1.00f, 0.88f, 0.82f}, 1.5f},
};
static float dayHash(int n) {
    unsigned h = (unsigned)n * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    return (h & 0xffffff) / 16777215.0f;
}
static Vector3 mul3(Vector3 a, Vector3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
void forceSunset(int n) { gSunsetForce = n < 0 ? -1 : n % 6; }
const char* sunsetName(int n) { return DAWNS[((n % 6) + 6) % 6].name; }
static float gBoltT = 4, gFlashT = 99;
static float gTempNoise = 0, gTempNoiseTarget = 0, gNoiseLeft = 0;

void reset(int startSeason, unsigned seed) {
    int forced = S.forced;
    S = State();
    S.forced = forced;
    S.startSeason = startSeason & 3;
    S.seed = seed * 2654435761u + 77u;
    gPrevClock = -1; gPrevDay = -1; gTempNoise = 0; gTempNoiseTarget = 0; gNoiseLeft = 0; gSinceRain = 1e6f;
    calendar(1, 9 * 60);
    S.tempC = meanTemp(S.yearDay);
    S.snow = S.tempC < -3.0f ? 1.0f : 0.0f;                  // зимой игра начинается уже со снегом
    S.wet = (S.startSeason == 3) ? 0.6f : 0.0f;              // ранней весной сыро
    S.kind = S.startSeason == 2 ? OVERCAST : CLEAR;
    S.left = 120 + rf() * 200;
    S.cloud = S.kind == OVERCAST ? 0.9f : 0.15f;
}

void force(int kind) { S.forced = kind; if (kind >= 0) { S.kind = std::min(kind, KIND_COUNT - 1); S.left = 1e9f; } }
void setSnow(float s) { S.snow = sat(s); }

std::string save() {
    std::ostringstream f;
    f << S.startSeason << " " << S.kind << " " << S.left << " " << S.cloud << " " << S.rain << " " << S.snowfall << " " << S.fog << " " << S.wet << " " << S.snow << " " << S.seed;
    return f.str();
}
void load(const std::string& line) {
    std::istringstream f(line);
    int ss = 0, k = 0; float left = 100, c = 0.2f, r = 0, sf = 0, fg = 0, wet = 0, sn = 0; unsigned seed = 1;
    if (!(f >> ss >> k >> left >> c >> r >> sf >> fg >> wet >> sn >> seed)) return;
    int forced = S.forced;
    S = State();
    S.forced = forced;
    S.startSeason = ss & 3; S.kind = std::clamp(k, 0, KIND_COUNT - 1); S.left = left;
    S.cloud = sat(c); S.rain = sat(r); S.snowfall = sat(sf); S.fog = sat(fg); S.wet = sat(wet); S.snow = sat(sn); S.seed = seed;
    gPrevClock = -1; gPrevDay = -1;
    if (S.forced >= 0) force(S.forced);
}

// шаг 5.47: времена года и погода теперь общие для всего мира. В горах на несколько градусов холоднее, чем в Самаре;
// на островах тепло круглый год (зимой там сезон дождей, а не снег)
float localTemp() { return alpine ? S.tempC - 4.0f : tropic ? std::clamp(27.0f + S.tempC * 0.2f, 22.0f, 33.0f) : S.tempC; }
std::string dateText() {
    int t = (int)std::lround(localTemp());
    return std::string(TextFormat("%d %s · %s%d°", S.dom, monthName(S.month), t > 0 ? "+" : "", t));
}

float flowK() {
    float k = 1.0f - 0.22f * S.rain - 0.16f * S.snowfall - 0.06f * S.fog;
    if (S.tempC < -15) k -= 0.08f;
    if (S.kind == CLEAR && S.tempC > 12) k += 0.04f;
    return std::clamp(k, 0.65f, 1.05f);
}

void update(float dtReal, int day, float clockMin, int fixedTime) {
    // --- сколько игровых минут прошло
    float gm = 0;
    if (gPrevClock >= 0) {
        gm = (day - gPrevDay) * 1440.0f + (clockMin - gPrevClock);
        if (gm < 0) gm = 0;
        if (gm > 720) gm = 720;
    }
    gPrevClock = clockMin; gPrevDay = day;
    calendar(day, clockMin);
    float hour = clockMin / 60.0f;

    // --- температура
    gNoiseLeft -= gm;
    if (gNoiseLeft <= 0) { gNoiseLeft = 300 + rf() * 500; gTempNoiseTarget = (rf() - 0.5f) * 11.0f; }
    gTempNoise += (gTempNoiseTarget - gTempNoise) * sat(gm / 240.0f);
    float daily = -4.0f * std::cos((hour - 3.5f) / 24.0f * 2.0f * PI) * (1.0f - 0.6f * S.cloud);
    S.tempC = meanTemp(S.yearDay) + daily + gTempNoise;

    // --- смена погоды
    if (S.forced < 0) {
        S.left -= gm;
        int guard = 0;
        while (S.left <= 0 && guard++ < 8) pickWeather(hour);
        if ((S.kind == SNOW || S.kind == BLIZZARD) && S.tempC > 1.5f) S.kind = RAIN;            // потеплело - снег переходит в дождь
        if ((S.kind == RAIN || S.kind == STORM || S.kind == DRIZZLE || S.kind == DOWNPOUR || S.kind == SUNSHOWER) && S.tempC < -0.5f) S.kind = SNOW;
        if (S.kind == HAZE && S.tempC < 8.0f) S.kind = CLEAR;
    }
    static const float TGT[KIND_COUNT][5] = {      // облачность, дождь, снегопад, туман, ветер
        {0.12f, 0, 0, 0, 0.2f}, {0.50f, 0, 0, 0, 0.35f}, {0.95f, 0, 0, 0.03f, 0.4f}, {1.0f, 0.72f, 0, 0.10f, 0.5f},
        {1.0f, 1.0f, 0, 0.16f, 0.9f}, {0.55f, 0, 0, 1.0f, 0.05f}, {0.95f, 0, 0.85f, 0.05f, 0.35f},
        // шаг 5.42: морось (тихо, сыро, видно недалеко), ливень (стена воды, но без грозы), метель (снег стеной и ветер),
        // дымка (ясно, но даль затянута), грибной дождь (солнце сквозь разрывы и дождь)
        {0.93f, 0.30f, 0, 0.22f, 0.15f}, {1.0f, 1.0f, 0, 0.30f, 0.6f}, {1.0f, 0, 1.0f, 0.33f, 1.0f}, {0.22f, 0, 0, 0.20f, 0.08f}, {0.48f, 0.50f, 0, 0.02f, 0.3f}};
    const float* tg = TGT[S.kind];
    // плавный переход: по игровому времени (около 15 минут), но и в реальном времени не быстрее пары секунд
    float k = std::min(sat(gm / 15.0f), sat(dtReal / 2.5f) + (gm > 20 ? 1.0f : 0.0f));
    if (S.forced >= 0) k = std::max(k, sat(dtReal / 1.2f));
    S.cloud += (tg[0] - S.cloud) * k;
    // осадки начинаются, когда небо уже затянуло
    float pk = S.cloud > std::min(0.7f, tg[0] * 0.75f) ? k : 0.0f;
    S.rain += (tg[1] - S.rain) * (tg[1] < S.rain ? k : pk);
    S.snowfall += (tg[2] - S.snowfall) * (tg[2] < S.snowfall ? k : pk);
    S.fog += (tg[3] - S.fog) * k;
    S.wind += (tg[4] - S.wind) * k;

    // --- земля: сырость и снег
    float melt = 0;
    if (S.snowfall > 0.05f && S.tempC < 1.0f) S.snow = sat(S.snow + S.snowfall * gm / 110.0f);
    if (S.tempC > 0.5f && S.snow > 0) {
        melt = (S.tempC - 0.5f) * (0.6f + 0.6f * (1.0f - S.cloud)) + S.rain * 6.0f;
        S.snow = sat(S.snow - melt * gm / 2600.0f);
    }
    if (S.rain > 0.05f) S.wet = sat(S.wet + S.rain * gm / 22.0f);
    else {
        float dry = (0.5f + 1.2f * (1.0f - S.cloud) * (S.sky.night < 0.5f ? 1.0f : 0.3f)) * (S.tempC > 2 ? 1.0f : 0.25f);
        S.wet = sat(S.wet - dry * gm / 260.0f);
    }
    if (S.snow > 0.02f && melt > 0) S.wet = std::max(S.wet, std::min(0.85f, 0.45f + melt * 0.08f));     // тает снег - слякоть и лужи
    if (S.snow > 0.5f && S.tempC < 0) S.wet = std::min(S.wet, 0.25f);

    if (S.rain > 0.08f) gSinceRain = 0; else gSinceRain = std::min(1e6f, gSinceRain + gm);
    // --- гроза
    S.flash = 0;
    if (S.kind == STORM && S.rain > 0.55f) {
        gBoltT -= dtReal;
        if (gBoltT <= 0) { gBoltT = 3.5f + rf() * 9.0f; gFlashT = 0; S.boltAz = rf() * 6.283f; S.boltSeed = rf() * 100.0f; }
    }
    if (gFlashT < 1.0f) {
        gFlashT += dtReal;
        float t = gFlashT;
        float f = std::exp(-t * 14.0f) + 0.75f * std::exp(-std::fabs(t - 0.16f) * 22.0f) + 0.35f * std::exp(-std::fabs(t - 0.34f) * 16.0f);
        S.flash = sat(f);
    }

    // --- солнце
    float dec = 23.44f * DEG2RAD * std::cos((S.yearDay - 172.0f) / 360.0f * 2.0f * PI);
    const float LAT = alpine ? 46.6f * DEG2RAD : tropic ? 24.0f * DEG2RAD : env::LAT;
    if (tropic) dec = 16.0f * DEG2RAD;                             // у экватора солнце весь год высоко; в Альпах - по календарю (шаг 5.47)
    float h = hour;
    if (fixedTime == 0) h = 13.0f; else if (fixedTime == 1) h = -1; else if (fixedTime == 2) h = 1.0f;
    float elev, azim;
    if (fixedTime == 1) { elev = 7.0f; azim = 285.0f; }            // закреплённый «вечер»
    else {
        float ha = (h - 12.6f) * 15.0f * DEG2RAD;                  // солнечный полдень в Самаре около 12:36
        float se = std::sin(LAT) * std::sin(dec) + std::cos(LAT) * std::cos(dec) * std::cos(ha);
        elev = std::asin(std::clamp(se, -1.0f, 1.0f)) * RAD2DEG;
        float ay = -std::sin(ha) * std::cos(dec), ax = std::sin(dec) * std::cos(LAT) - std::cos(dec) * std::sin(LAT) * std::cos(ha);
        azim = std::atan2(ay, ax) * RAD2DEG;                       // от севера по часовой
        if (azim < 0) azim += 360.0f;
        if (fixedTime == 2) elev = std::min(elev, -20.0f);
        if (fixedTime == 0) elev = std::max(elev, 34.0f);
    }
    Sky s;
    s.elev = elev;
    int i = 0;
    while (i < NKEYS - 2 && elev > KEYS[i + 1].e) i++;
    const Key& a = KEYS[i]; const Key& b = KEYS[i + 1];
    float t = sat((elev - a.e) / (b.e - a.e));
    s.sunCol = lerp3(a.sun, b.sun, t); s.skyCol = lerp3(a.sky, b.sky, t); s.gndCol = lerp3(a.gnd, b.gnd, t);
    s.zenith = lerp3(a.zen, b.zen, t); s.horizon = lerp3(a.hor, b.hor, t); s.cloudCol = lerp3(a.cloud, b.cloud, t);
    s.fogDensity = lerp(a.fog, b.fog, t); s.night = lerp(a.night, b.night, t); s.emissiveK = lerp(a.emis, b.emis, t);
    s.exposure = lerp(a.expo, b.expo, t); s.disk = lerp(a.disk, b.disk, t);
    s.sunDir = dirFrom(elev, azim);
    s.trueSun = s.sunDir;
    // свет: пока солнце выше -5 градусов, светит оно (но не ниже 7 градусов, иначе тени бесконечные), потом луна
    if (elev > -5.0f) s.lightDir = dirFrom(std::max(elev, 7.0f), azim);
    else s.lightDir = dirFrom(38.0f, 150.0f);
    if (elev <= -5.0f) s.sunDir = s.lightDir;                      // на ночном небе рисуем луну
    S.part = elev < -5.0f ? "Ночь" : (elev < 14.0f ? (hour < 12.6f ? "Утро" : "Вечер") : "День");
    if (fixedTime == 1) S.part = "Вечер";

    // --- шаг 5.42: заря и воздух дня. Каждое утро и каждый вечер - свой вид зари (по номеру дня), днём - свой воздух
    {
        const bool evening = hour >= 12.6f;
        const int half = std::max(1, day) * 2 + (evening ? 1 : 0) + 31 * S.startSeason;
        S.sunset = gSunsetForce >= 0 ? gSunsetForce : (int)(dayHash(half) * 5.999f);
        S.air = dayHash(std::max(1, day) * 7 + 3 + 13 * S.startSeason);
        const Dawn& D = DAWNS[S.sunset];
        const float power = gSunsetForce >= 0 ? 1.0f : 0.70f + 0.30f * dayHash(half * 5 + 1);
        float tw = ramp(elev, -9.0f, -3.0f) * (1.0f - ramp(elev, 9.0f, 20.0f)) * power;      // заря: солнце от -9 до 20 градусов
        if (tropic) tw *= 0.8f;
        s.horizon = lerp3(s.horizon, mul3(s.horizon, D.hor), tw); s.zenith = lerp3(s.zenith, mul3(s.zenith, D.zen), tw);
        s.sunCol = lerp3(s.sunCol, mul3(s.sunCol, D.sun), tw); s.cloudCol = lerp3(s.cloudCol, mul3(s.cloudCol, D.cloud), tw);
        s.skyCol = lerp3(s.skyCol, mul3(s.skyCol, lerp3(D.hor, D.zen, 0.5f)), tw * 0.7f);
        s.fogDensity *= 1.0f + (D.fog - 1.0f) * tw;
        s.glow = Vector3Scale(D.glow, tw * (0.55f + 0.45f * (1.0f - ramp(elev, 2.0f, 16.0f))));
        // полоса напротив солнца: розовая над серо-синей тенью Земли
        s.anti = {0.80f, 0.52f, 0.60f};
        s.antiK = ramp(elev, -8.0f, -3.0f) * (1.0f - ramp(elev, 2.0f, 8.0f)) * 0.55f;
        // воздух дня (только при высоком солнце)
        float dk = ramp(elev, 14.0f, 28.0f), a = S.air;
        Vector3 crispZ = {0.84f, 0.94f, 1.08f}, hazyZ = {1.10f, 1.04f, 0.96f};
        s.zenith = lerp3(s.zenith, mul3(s.zenith, lerp3(crispZ, hazyZ, a)), dk);
        s.horizon = lerp3(s.horizon, mul3(s.horizon, lerp3(Vector3{0.97f, 1.0f, 1.03f}, Vector3{1.05f, 1.02f, 0.97f}, a)), dk);
        s.sunCol = lerp3(s.sunCol, mul3(s.sunCol, lerp3(Vector3{1.07f, 1.05f, 1.04f}, Vector3{0.95f, 0.92f, 0.86f}, a)), dk);
        s.fogDensity *= 1.0f + (lerp(0.82f, 1.30f, a) - 1.0f) * dk;
    }

    // --- погода меняет свет
    float c = S.cloud, pr = std::max(S.rain, S.snowfall * 0.7f);
    float direct = 1.0f - 0.92f * ramp(c, 0.35f, 1.0f);
    float lumSky = s.skyCol.x * 0.3f + s.skyCol.y * 0.59f + s.skyCol.z * 0.11f;
    float nb = s.night;                                 // шаг 5.13: в сумерках и ночью пасмурное небо синее, а не серое
    Vector3 grey = {lumSky * (1.06f - 0.20f * nb), lumSky * 1.08f, lumSky * (1.12f + 0.34f * nb)};
    float ov = ramp(c, 0.4f, 1.0f);
    s.sunCol = Vector3Scale(s.sunCol, direct);
    s.skyCol = lerp3(s.skyCol, Vector3Scale(grey, 1.22f - 0.42f * pr), ov);
    float lz = s.zenith.x * 0.3f + s.zenith.y * 0.59f + s.zenith.z * 0.11f, lh = s.horizon.x * 0.3f + s.horizon.y * 0.59f + s.horizon.z * 0.11f;
    float dark = 1.0f - 0.45f * pr;
    s.zenith = lerp3(s.zenith, Vector3Scale({1.0f - 0.18f * nb, 1.03f, 1.08f + 0.30f * nb}, (lz * 0.9f + lh * 0.5f) * dark), ov);
    s.horizon = lerp3(s.horizon, Vector3Scale({1.0f - 0.14f * nb, 1.02f, 1.05f + 0.26f * nb}, lh * 0.92f * dark), ov);
    s.cloudCol = Vector3Scale(s.cloudCol, 1.0f - 0.55f * std::max(pr, ov * 0.35f));
    { float lc = s.cloudCol.x * 0.3f + s.cloudCol.y * 0.59f + s.cloudCol.z * 0.11f;      // сплошная облачность серая, без тёплого оттенка
      s.cloudCol = lerp3(s.cloudCol, Vector3{lc * 0.97f, lc * 1.0f, lc * 1.06f}, ov * 0.85f); }
    s.disk *= direct;
    s.glow = Vector3Scale(s.glow, 1.0f - 0.85f * ov); s.antiK *= 1.0f - ov;
    if (S.kind == HAZE || S.fog > 0.12f) {            // дымка: солнце мягче и теплее
        float hk = sat(S.fog * 3.0f) * (1.0f - nb);
        s.sunCol = mul3(s.sunCol, lerp3(Vector3{1, 1, 1}, Vector3{0.92f, 0.86f, 0.74f}, hk));
    }
    // радуга: дождь идёт или только что кончился, а солнце светит и стоит невысоко
    {
        float wetAir = std::max(ramp(S.rain, 0.05f, 0.30f), 1.0f - ramp(gSinceRain, 12.0f, 40.0f));
        s.rainbow = wetAir * (1.0f - ramp(c, 0.50f, 0.85f)) * ramp(elev, 2.0f, 6.0f) * (1.0f - ramp(elev, 36.0f, 42.0f));
    }
    if (alpine) s.fogDensity = std::min(s.fogDensity * 0.5f, 0.00016f);      // шаг 5.47: горный воздух прозрачен - стены долины видны за километры
    // туман и дымка от осадков; снег на земле делает ночь светлее
    s.fogDensity += (S.fog * 0.0125f + S.rain * 0.0020f + S.snowfall * 0.0024f) * (alpine ? 0.7f : 1.0f);
    if (S.fog > 0.05f) {
        float lf = std::max(lh, lz) * 1.0f + 0.02f;
        s.horizon = lerp3(s.horizon, {lf, lf * 1.01f, lf * 1.03f}, sat(S.fog * 0.85f));
    }
    if (S.snow > 0.3f) s.gndCol = lerp3(s.gndCol, Vector3Scale(s.skyCol, 0.75f), S.snow * 0.8f);
    if (S.snow > 0.3f && S.tempC < -3.0f) s.fogDensity += (alpine ? 0.00008f : 0.00045f) * S.snow;       // шаг 5.13: морозная дымка
    // молния освещает всё на мгновение
    if (S.flash > 0) {
        Vector3 fl = Vector3Scale({1.5f, 1.6f, 1.95f}, S.flash);
        s.skyCol = Vector3Add(s.skyCol, fl); s.gndCol = Vector3Add(s.gndCol, Vector3Scale(fl, 0.35f));
        s.zenith = Vector3Add(s.zenith, Vector3Scale(fl, 0.22f)); s.horizon = Vector3Add(s.horizon, Vector3Scale(fl, 0.30f));
        s.cloudCol = Vector3Add(s.cloudCol, Vector3Scale(fl, 0.5f));
    }
    S.sky = s;
}

}
