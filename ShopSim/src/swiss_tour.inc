// ShopSim, шаг 5.58: горные туры на вертолёте (часть swiss.cpp, namespace sw).
// В деревне - дом «HELI · ALPIN» с вертолётной площадкой. Два тура: ледник Вайсхорн (лыжный спуск 900 м) и гребень
// Ротхорн (тропа 680 м и крутой подъём с тросом к кресту на вершине). Туда летят около двух минут, сидя в кабине;
// обратно - бесплатно. Вертолёт ждёт там, где игрок: на лыжной трассе - сверху, а когда спуск пройден наполовину - внизу.
static const int SKI_PRICE = 38000, HIKE_PRICE = 26000, LIFT_PRICE = 5000;
static const float FLY_OUT = 112.0f, FLY_BACK = 84.0f, FLY_LIFT = 42.0f, FLY_V = 10.0f;      // секунды: туда, обратно, подъём к старту, взлёт и посадка
enum { TS_IDLE = 0, TS_FLY, TS_SKI, TS_PILOT };                      // шаг 5.59: TS_PILOT - игрок сам ведёт вертолёт
enum { AT_VILLAGE = 0, AT_SKI_TOP, AT_SKI_END, AT_HIKE, AT_PARK };   // AT_PARK - там, где игрок сам его посадил
static const bool PILOT_ON = false;                                  // шаг 5.60: игрок вертолётом не управляет - только готовые маршруты (код полёта оставлен выключенным)
static const int PILOT_RATE = 2000;                                  // ₽ за минуту в воздухе
static const Vector3 HELI_HUB = {0.0f, 3.04f, 0.90f}, HELI_CAB = {0.0f, 0.30f, 1.0f}, HELI_EYE = {0.42f, 1.90f, 1.94f};      // втулка винта; сдвиг кабины (вид изнутри); глаза в правом кресле
struct Spot { float u, v, y, a; };                                   // место вертолёта: a - куда смотрит нос (sin a, cos a)
static Spot gSpot[5];
struct Pilot { Vector3 pos{0, 0, 0}, vel{0, 0, 0}; float yaw = 0, roll = 0, pitch = 0, cost = 0, paid = 0, air = 0, warn = 0; bool ground = true, fp = true; };
static Pilot gPl;
static bool gSpotOk = false;
static V2 gBoard[2], gRack, gLift, gCross, gGate;
static float gGateA = 0;
static int gTS = TS_IDLE, gHeliAt = AT_VILLAGE;
static std::string gTourHud;
static float gRotor = 0, gRotSpd = 0;
static bool gSummit = false, gSkiAuto = false;
static float gSkiV = 0, gSkiT = 0, gSkiMax = 0, gSkiYaw = 0, gSkiSlope = 0; static bool gSkiDone = false;
static Vector3 gSkiPos = {0, 0, 0};
// шаг 5.61: скольжение, занос, падения, следы на снегу
static V2 gSkiVel = {0, 0};
static float gSkiRoll = 0, gSkiEye = 1.66f, gSkiFall = 0, gSkiOver = 0, gSkiSpray = 0, gSkiSndT = 0, gSkiPhT = 0, gSkiChk[3] = {0, 0, 0};
static bool gSkiSkid = false; static int gSkiFalls = 0, gSkiPhase = 0;
struct SkiSeg { float x0, z0, x1, z1, y0, y1, w, tilt, hx, hz; unsigned char kind; };       // отрезок следа: 0 - лыжня, 1 - полоса заноса (hx, hz - куда смотрели лыжи)
static std::vector<SkiSeg> gSkiSeg; static int gSkiSegAt[3] = {-1, -1, -1}; static V2 gSkiLast[3]; static bool gSkiLastOk[3] = {false, false, false};
struct SkiPuff { Vector3 p, v; float age, life, sz; };
static std::vector<SkiPuff> gSkiPuff;
struct Flight { std::vector<Vector3> p; std::vector<float> a; float dur = 0, t = 0, yaw = 0, roll = 0, pitch = 0; int from = 0, to = 0; Vector3 pos{0, 0, 0}; };
static Flight gFl;
struct Ani { float u, v, a, ph; int kind; };                         // 0 корова, 1 бык, 2 олениха, 3 олень, 4 лиса
static std::vector<Ani> gAni;

static float wrapA(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
// точка трассы k на расстоянии s от начала, side - вбок (вправо по ходу); tan - направление хода
static V2 tpAt(int k, float s, float side, V2* tan = nullptr, float* grade = nullptr) {
    tourInit();
    const TPath& t = gTP[k];
    int i = 0;
    while (i + 2 < t.n && t.run[(size_t)i + 1] < s) i++;
    const TP& a = t.p[i]; const TP& b = t.p[i + 1];
    const float l = t.run[(size_t)i + 1] - t.run[(size_t)i], q = std::clamp((s - t.run[(size_t)i]) / l, 0.0f, 1.0f), tu = (b.u - a.u) / l, tv = (b.v - a.v) / l;
    if (tan) *tan = {tu, tv};
    if (grade) *grade = (a.h - b.h) / l;
    return {a.u + (b.u - a.u) * q - tv * side, a.v + (b.v - a.v) * q + tu * side};
}
static float tpLen(int k) { tourInit(); return gTP[k].run.back(); }
// то, что стоит на пути: вертолёт в деревне, стойки туров, стойка с лыжами, столб подъёма, крест
static bool tourSolid(float u, float v, float r) {
    if (!gSpotOk) return false;
    if (v < 800.0f) {
        if (gTS == TS_IDLE && (gHeliAt == AT_VILLAGE || gHeliAt == AT_PARK) && std::hypot(u - gSpot[gHeliAt].u, v - gSpot[gHeliAt].v) < 2.3f + r) return true;
        for (const V2& b : gBoard) if (std::hypot(u - b.x, v - b.z) < 0.3f + r) return true;
        return false;
    }
    return std::hypot(u - gRack.x, v - gRack.z) < 1.0f + r || std::hypot(u - gLift.x, v - gLift.z) < 0.4f + r || std::hypot(u - gCross.x, v - gCross.z) < 0.8f + r;
}
static bool tourWalk(float u, float v, float r) {
    if (v < 800.0f || gTourOff) return false;
    TNear o;
    if (tourSolid(u, v, r)) return false;
    for (int k = 0; k < 2; k++) if (tourNear(k, u, v, 24.0f, o) && o.d < o.hw - 0.8f - r) {
        for (int s = 1; s < 5; s++) if (gSpotOk && gTS == TS_IDLE && gHeliAt == s && std::hypot(u - gSpot[s].u, v - gSpot[s].v) < 2.3f + r) return false;      // сквозь вертолёт не ходим
        return true;
    }
    return false;
}
static void spots() {
    static bool done = false;
    if (done) return;
    done = true;
    place(); tourInit();
    if (gTourOff) return;
    const House* pad = nullptr;
    for (const House& h : gHouses) if (h.kind == 11) pad = &h;
    if (!pad) return;
    {   // деревня: вертолёт стоит поперёк площадки, две стойки с турами - на краю со стороны дома
        const float c = std::cos(pad->ang), s = std::sin(pad->ang), u = pad->x - SX, v = pad->z - SZ;
        gSpot[AT_VILLAGE] = {u, v, pad->y, std::atan2(-s, c)};
        gBoard[0] = {u - c * 11.6f + s * 3.4f, v - s * 11.6f - c * 3.4f};
        gBoard[1] = {u - c * 11.6f - s * 3.4f, v - s * 11.6f + c * 3.4f};
    }
    auto spot = [](int k, float s) { V2 t; const V2 q = tpAt(k, s, 0, &t); return Spot{q.x, q.z, surfY(q.x, q.z), std::atan2(t.x, t.z)}; };
    const float LS = tpLen(0);
    gSpot[AT_SKI_TOP] = spot(0, 15.0f); gSpot[AT_SKI_END] = spot(0, LS - 18.0f); gSpot[AT_HIKE] = spot(1, 15.0f);
    gRack = tpAt(0, 37.0f, 10.5f); gLift = tpAt(0, LS - 38.0f, -11.0f);
    { V2 t; gGate = tpAt(0, 52.0f, 0, &t); gGateA = std::atan2(t.z, t.x); }
    gCross = tpAt(1, tpLen(1) - 3.0f, 0);
    gSpotOk = true;
    // шаг 5.58: живность. Коровы пасутся стадами на лугах в деревне, олени - у тропы и на опушках, лисы - у леса
    RNG rng(5858);
    auto freeAt = [](float u, float v) {
        const float d = v - riverV(u);
        if (std::fabs(u) > PLAY_U - 12 || d < -PLAY_N + 12 || d > PLAY_S - 12) return false;
        if (blocked(SX + u, SZ + v, 2.2f) || nearRoad(u, v, 3.5f) || plazaK(u, d) > 0.05f) return false;
        return std::fabs(height(u + 3, v) - height(u - 3, v)) + std::fabs(height(u, v + 3) - height(u, v - 3)) < 2.4f;
    };
    int herds = 0;
    for (int i = 0; i < 4000 && herds < 4; i++) {
        const float u = rng.range(-PLAY_U + 30, PLAY_U - 30), v = riverV(u) + (rng.f() < 0.5f ? rng.range(-PLAY_N + 30, -60) : rng.range(150, PLAY_S - 30));
        if (!freeAt(u, v) || std::hypot(u - gSpot[0].u, v - gSpot[0].v) < 45.0f) continue;
        bool far = true;
        for (const Ani& a : gAni) if (std::hypot(a.u - u, a.v - v) < 110.0f) far = false;
        if (!far) continue;
        int n = 0;
        for (int j = 0; j < 60 && n < 6; j++) {
            const float cu = u + rng.range(-15, 15), cv = v + rng.range(-15, 15);
            bool ok = freeAt(cu, cv);
            for (const Ani& a : gAni) if (std::hypot(a.u - cu, a.v - cv) < 3.4f) ok = false;
            if (ok) { gAni.push_back({cu, cv, rng.range(0, 6.28f), rng.range(0, 60.0f), n == 5 && herds % 2 == 0 ? 1 : 0}); n++; }
        }
        if (n) herds++;
    }
    for (int i = 0; i < 3000 && gAni.size() < 34; i++) {                 // опушки: олени по двое-трое
        const float u = rng.range(-PLAY_U + 16, PLAY_U - 16), v = riverV(u) + (rng.f() < 0.5f ? rng.range(-PLAY_N + 14, -PLAY_N + 50) : rng.range(PLAY_S - 60, PLAY_S - 14));
        if (!freeAt(u, v)) continue;
        bool far = true;
        for (const Ani& a : gAni) if (std::hypot(a.u - u, a.v - v) < 60.0f) far = false;
        if (!far) continue;
        const int n = 2 + (int)(rng.f() * 2);
        for (int j = 0; j < n; j++) gAni.push_back({u + rng.range(-5, 5), v + rng.range(-5, 5), rng.range(0, 6.28f), rng.range(0, 60.0f), j == 0 && i % 2 ? 3 : 2});
    }
    static const float HS[7][3] = {{120, 10.5f, 2}, {150, -11.0f, 2}, {156, -10.0f, 3}, {330, 11.0f, 2}, {470, -10.5f, 4}, {560, 10.5f, 3}, {604, 11.0f, 2}};      // у тропы: путь, вбок, вид
    for (const auto& q : HS) { const V2 p = tpAt(1, q[0], q[1]); gAni.push_back({p.x, p.z, rng.range(0, 6.28f), rng.range(0, 60.0f), (int)q[2]}); }
    { const V2 p = tpAt(0, LS - 120.0f, 21.0f); gAni.push_back({p.x, p.z, 2.0f, 7.0f, 4}); }      // лиса у лыжной трассы
    { int seen = 0; for (const Ani& a : gAni) if (!(seen & (1 << a.kind))) { seen |= 1 << a.kind; printf("SWISS animal kind=%d at %.0f %.0f\n", a.kind, a.u, a.v); } printf("SWISS tour: pad %.0f %.0f, animals %d\n", gSpot[0].u, gSpot[0].v, (int)gAni.size()); }
}

// ------------------------------------------------------------------ полёт
// Путь в плане - дуга (вид на долину), высота - над рельефом с запасом. Взлёт и посадка отвесные: площадки врезаны в крутой склон.
// шаг 5.61: точка на оси трассы полёта (та же дуга, что строит flightBuild): 0 - деревня - ледник, 1 - деревня - гребень, 2 - деревня - финиш лыж
static bool tourCorridor(int k, float x, float* u, float* v) {
    spots();
    if (!gSpotOk) return false;
    const int hi = k == 0 ? AT_SKI_TOP : k == 1 ? AT_HIKE : AT_SKI_END;
    const Spot A = gSpot[AT_VILLAGE], B = gSpot[hi];
    const float du = B.u - A.u, dv = B.v - A.v, L = std::hypot(du, dv), bul = hi == AT_HIKE ? 0.72f : 0.40f;
    float pu = -dv / L, pv = du / L;
    if (pu < 0) { pu = -pu; pv = -pv; }
    const float cu = (A.u + B.u) * 0.5f + pu * bul * L, cv = (A.v + B.v) * 0.5f + pv * bul * L, k0 = (1 - x) * (1 - x), k1 = 2 * x * (1 - x), k2 = x * x;
    *u = k0 * A.u + k1 * cu + k2 * B.u; *v = k0 * A.v + k1 * cv + k2 * B.v;
    return true;
}
static void flightBuild(int from, int to, float dur) {
    spots();
    const int lo = std::min(from, to), hi = std::max(from, to);
    const Spot A = gSpot[lo], B = gSpot[hi];
    const float du = B.u - A.u, dv = B.v - A.v, L = std::hypot(du, dv);
    const float bul = (lo == AT_SKI_TOP && hi == AT_SKI_END) ? 0.30f : hi == AT_HIKE ? 0.72f : 0.40f;
    float pu = -dv / L, pv = du / L;
    if (pu < 0) { pu = -pu; pv = -pv; }                              // дуга - в сторону востока, над долиной
    const float cu = (A.u + B.u) * 0.5f + pu * bul * L, cv = (A.v + B.v) * 0.5f + pv * bul * L;
    const int N = 120;
    std::vector<Vector3> p((size_t)N + 1); std::vector<float> a((size_t)N + 1), g((size_t)N + 1);
    for (int i = 0; i <= N; i++) {
        const float x = (float)i / N, k0 = (1 - x) * (1 - x), k1 = 2 * x * (1 - x), k2 = x * x;
        const float u = k0 * A.u + k1 * cu + k2 * B.u, v = k0 * A.v + k1 * cv + k2 * B.v;
        const float tu = 2 * (1 - x) * (cu - A.u) + 2 * x * (B.u - cu), tv = 2 * (1 - x) * (cv - A.v) + 2 * x * (B.v - cv);
        float gy = height(u, v);
        for (int k = 0; k < 8; k++) { const float an = k * 0.7854f; gy = std::max(gy, height(u + std::cos(an) * 34.0f, v + std::sin(an) * 34.0f)); }
        g[(size_t)i] = gy; p[(size_t)i] = {u, gy + 48.0f, v}; a[(size_t)i] = std::atan2(tu, tv);
    }
    for (int pass = 0; pass < 10; pass++) {
        std::vector<float> y((size_t)N + 1);
        for (int i = 0; i <= N; i++) { float s = 0; for (int k = -3; k <= 3; k++) s += p[(size_t)std::clamp(i + k, 0, N)].y; y[(size_t)i] = std::max(s / 7.0f, g[(size_t)i] + 30.0f); }
        for (int i = 0; i <= N; i++) p[(size_t)i].y = y[(size_t)i];
    }
    if (from > to) { std::reverse(p.begin(), p.end()); std::reverse(a.begin(), a.end()); for (float& q : a) q = wrapA(q + PI); }
    gFl = Flight(); gFl.p = p; gFl.a = a; gFl.dur = dur; gFl.from = from; gFl.to = to; gFl.yaw = gSpot[from].a; gFl.pos = {gSpot[from].u, gSpot[from].y, gSpot[from].v};
}
// где вертолёт в момент t (местные оси), yawT - куда ему смотреть, spd - доля крейсерской скорости
static Vector3 flightAt(const Flight& f, float t, float& yawT, float& spd) {
    const int N = (int)f.p.size() - 1;
    const Spot& A = gSpot[f.from]; const Spot& B = gSpot[f.to];
    auto ease = [](float x) { x = std::clamp(x, 0.0f, 1.0f); return x * x * (3 - 2 * x); };
    spd = 0;
    if (t < FLY_V) { yawT = f.a[0]; return {A.u, mixf(A.y, f.p[0].y, ease(t / FLY_V)), A.v}; }
    if (t > f.dur - FLY_V) { yawT = B.a; return {B.u, mixf(B.y, f.p[(size_t)N].y, ease((f.dur - t) / FLY_V)), B.v}; }
    const float sg = (t - FLY_V) / (f.dur - 2 * FLY_V), s = ease(sg) * N;
    const int i = std::min((int)s, N - 1); const float q = s - i;
    spd = 4.0f * sg * (1 - sg);
    yawT = f.a[(size_t)i] + wrapA(f.a[(size_t)i + 1] - f.a[(size_t)i]) * q;
    const Vector3& a = f.p[(size_t)i]; const Vector3& b = f.p[(size_t)i + 1];
    return {a.x + (b.x - a.x) * q, a.y + (b.y - a.y) * q, a.z + (b.z - a.z) * q};
}
static Matrix heliM(Vector3 pos, float a, float roll, float pitch) {
    return MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixRotateZ(roll), MatrixRotateX(pitch)), MatrixRotateY(a)), MatrixTranslate(SX + pos.x, pos.y, SZ + pos.z));
}
static const char* money58(int v) { return v >= 1000 ? TextFormat("%d %03d", v / 1000, v % 1000) : TextFormat("%d", v); }
static int altM(float y) { return (int)std::lround((1620.0f + 1.72f * y) / 10.0f) * 10; }      // высота над морем: деревня на 1 620 м
static void flightStart(Shop& shop, TourIo& io, int from, int to, float dur) {
    flightBuild(from, to, dur);
    gTS = TS_FLY; gHeliAt = from; gSkiV = 0;
    io.yaw = PI - gFl.yaw; io.moved = true;
    const Vector3 e = Vector3Transform(HELI_EYE, heliM(gFl.pos, gFl.yaw, 0, 0));
    io.player = e;
    (void)shop;
}
// след: линия lane (0, 1 - лыжи, 2 - полоса заноса) дошла до точки (x, z). Прямые куски срастаются в отрезки до 2 м
static void skiTrackPt(int lane, float x, float z, float w, int kind, bool on, float hx = 0, float hz = 0) {
    if (!on) { gSkiLastOk[lane] = false; gSkiSegAt[lane] = -1; return; }
    if (!gSkiLastOk[lane]) { gSkiLast[lane] = {x, z}; gSkiLastOk[lane] = true; gSkiSegAt[lane] = -1; return; }
    const float dx = x - gSkiLast[lane].x, dz = z - gSkiLast[lane].z, d = std::hypot(dx, dz);
    if (d < (kind ? 0.34f : 0.22f)) return;
    auto fin = [](SkiSeg& s) {
        s.y0 = floorY(s.x0, s.z0) + 0.04f; s.y1 = floorY(s.x1, s.z1) + 0.04f; s.tilt = 0;
        if (s.kind == 1) {                                           // полоса заноса: поперёк неё - сама лыжа (hx, hz), ложится по уклону
            const float mx = (s.x0 + s.x1) * 0.5f, mz = (s.z0 + s.z1) * 0.5f;
            s.tilt = floorY(mx + s.hx * 0.5f, mz + s.hz * 0.5f) - floorY(mx - s.hx * 0.5f, mz - s.hz * 0.5f);
        }
    };
    const int k = gSkiSegAt[lane];
    if (k >= 0 && k < (int)gSkiSeg.size()) {
        SkiSeg& s = gSkiSeg[k]; const float ex = s.x1 - s.x0, ez = s.z1 - s.z0, el = std::hypot(ex, ez);
        if (!s.kind && el + d < 2.0f && std::fabs(ex * dz - ez * dx) < 0.03f * el * d && ex * dx + ez * dz > 0 && std::fabs(w - s.w) < 0.10f) { s.x1 = x; s.z1 = z; fin(s); gSkiLast[lane] = {x, z}; return; }
    }
    if (gSkiSeg.size() >= 9000) { gSkiSeg.erase(gSkiSeg.begin(), gSkiSeg.begin() + 1500); for (int& a : gSkiSegAt) a = a >= 1500 ? a - 1500 : -1; }
    SkiSeg s{gSkiLast[lane].x, gSkiLast[lane].z, x, z, 0, 0, w, 0, hx, hz, (unsigned char)kind}; fin(s);
    gSkiSeg.push_back(s); gSkiSegAt[lane] = (int)gSkiSeg.size() - 1; gSkiLast[lane] = {x, z};
}
static void skiStart(TourIo& io) {
    gTS = TS_SKI; gSkiV = 0; gSkiT = 0; gSkiMax = 0; gSkiDone = false;
    gSkiVel = {0, 0}; gSkiRoll = 0; gSkiEye = 1.66f; gSkiFall = 0; gSkiOver = 0; gSkiSkid = false; gSkiFalls = 0; gSkiPhase = 0; gSkiChk[0] = gSkiChk[1] = gSkiChk[2] = 0;
    for (int k = 0; k < 3; k++) { gSkiLastOk[k] = false; gSkiSegAt[k] = -1; }
    gSkiYaw = PI * 0.5f + gGateA;                                    // взгляд игрока вдоль трассы: (sin yaw, -cos yaw) = (cos a, sin a)
    gSkiPos = {SX + gGate.x, 0, SZ + gGate.z};
    io.player = {gSkiPos.x, floorY(gSkiPos.x, gSkiPos.z) + 1.7f, gSkiPos.z}; io.yaw = gSkiYaw; io.moved = true;
}
// ------------------------------------------------------------------ шаг 5.59: игрок сам за штурвалом
// W / S - вперёд и назад, A / D - разворот, пробел - вверх, Ctrl или Q - вниз. Садиться можно там, где ровно; выйти - там,
// где можно ходить (площадки, трасса, тропа, деревня). В воздухе идёт счётчик: PILOT_RATE рублей в минуту.
static float heliGround(float u, float v, float a, float* tilt = nullptr) {
    float lo = 1e9f, hi = -1e9f;
    for (int k = 0; k < 5; k++) {
        const float x = k == 4 ? 0.0f : (k & 1 ? 1.1f : -1.1f), z = k == 4 ? 0.0f : (k & 2 ? 1.7f : -1.5f);
        const float h = floorY(SX + u + x * std::cos(a) + z * std::sin(a), SZ + v - x * std::sin(a) + z * std::cos(a));
        lo = std::min(lo, h); hi = std::max(hi, h);
    }
    if (tilt) *tilt = hi - lo;
    return hi;
}
static bool heliStand(float u, float v) {
    if (blocked(SX + u, SZ + v, 0.3f)) return false;
    const float d = v - riverV(u);
    if (std::fabs(u) <= PLAY_U && d >= -PLAY_N && d <= PLAY_S) return true;
    TNear o;
    for (int k = 0; k < 2; k++) if (tourNear(k, u, v, 24.0f, o) && o.d < o.hw - 1.0f) return true;
    return false;
}
static void pilotStart(Shop& shop, TourIo& io, int from) {
    if (!PILOT_ON) return;
    if (shop.money < PILOT_RATE * 2) { shop.notify(TextFormat("На полёт нужно хотя бы %s ₽", money58(PILOT_RATE * 2)), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
    const Spot& S = gSpot[from];
    gPl = Pilot(); gPl.pos = {S.u, from == AT_PARK ? S.y : surfY(S.u, S.v) + 0.04f, S.v}; gPl.yaw = S.a; gPl.fp = io.fp;
    gTS = TS_PILOT; gHeliAt = from; gSkiV = 0;
    io.yaw = PI - gPl.yaw; io.moved = true;
    io.player = Vector3Transform(HELI_EYE, heliM(gPl.pos, gPl.yaw, 0, 0));
    snd::play(snd::CARDOOR, 0.5f);
    shop.notify(plat::touch ? "Вы за штурвалом. Кнопка ▲ — взлёт, ▼ — вниз; стик — вперёд и разворот" : "Вы за штурвалом. Пробел — вверх, Ctrl или Q — вниз, W / S — вперёд и назад, A / D — разворот, V — вид снаружи", 9.0f);
}
static void pilotUpdate(Shop& shop, TourIo& io) {
    Pilot& P = gPl;
    const float dt = std::min(io.dt, 0.05f);
    const bool lift = gRotSpd > 30.0f;
    P.fp = io.fp;
    float tilt = 0;
    const float thr = std::clamp(io.moveF, -1.0f, 1.0f), turn = std::clamp(io.moveR, -1.0f, 1.0f), up = lift ? std::clamp(io.moveU, -1.0f, 1.0f) : 0.0f;
    float da = 0;
    if (P.ground) {
        if (up > 0.2f) { P.ground = false; P.vel = {0, 1.2f, 0}; }
    } else {
        da = -turn * 0.85f * dt;
        P.yaw = wrapA(P.yaw + da);
        const float vf = thr > 0 ? 52.0f * thr : 12.0f * thr, k = std::min(1.0f, dt * 0.55f);
        P.vel.x += (std::sin(P.yaw) * vf - P.vel.x) * k; P.vel.z += (std::cos(P.yaw) * vf - P.vel.z) * k;
        P.vel.y += ((up > 0 ? 10.0f : 8.0f) * up - P.vel.y) * std::min(1.0f, dt * 1.8f);
        P.pos.x += P.vel.x * dt; P.pos.y += P.vel.y * dt; P.pos.z += P.vel.z * dt;
        if (P.pos.x < -1700.0f || P.pos.x > 1700.0f || P.pos.z < -1700.0f || P.pos.z > 1720.0f) {      // край района полётов
            P.pos.x = std::clamp(P.pos.x, -1700.0f, 1700.0f); P.pos.z = std::clamp(P.pos.z, -1700.0f, 1720.0f); P.vel.x *= 0.5f; P.vel.z *= 0.5f;
            if (io.time - P.warn > 8.0f) { P.warn = io.time; shop.notify("Дальше — граница района полётов, разворачивайтесь", 4.0f); }
        }
        P.pos.y = std::min(P.pos.y, 1150.0f);
        const float gy = heliGround(P.pos.x, P.pos.z, P.yaw, &tilt) + 0.04f, hs = std::hypot(P.vel.x, P.vel.z);
        if (P.pos.y <= gy) {
            P.pos.y = gy;
            if (hs < 6.0f && tilt < 0.75f && up <= 0.2f) {           // сели: ровно и без хода
                if (P.vel.y < -5.0f) { shop.notify("Жёсткая посадка! Снижайтесь у земли плавнее", 4.0f); snd::play(snd::WRONG, 0.5f); }
                P.ground = true; P.vel = {0, 0, 0};
            } else {                                                 // задели склон: скользим вдоль него и теряем ход
                P.vel.y = std::max(P.vel.y, 1.5f); P.vel.x *= std::max(0.0f, 1.0f - 2.5f * dt); P.vel.z *= std::max(0.0f, 1.0f - 2.5f * dt);
                if (tilt >= 0.75f && hs < 6.0f && io.time - P.warn > 6.0f) { P.warn = io.time; shop.notify("Здесь слишком круто — не сесть. Ищите ровное место: площадку, трассу, луг", 4.0f); }
            }
        }
        P.air += dt; P.cost += dt * PILOT_RATE / 60.0f;
        while (P.cost - P.paid >= 100.0f) { P.paid += 100.0f; shop.money = std::max<long long>(0, (long long)shop.money - 100); }
    }
    const float fwd = P.vel.x * std::sin(P.yaw) + P.vel.z * std::cos(P.yaw);
    P.pitch += ((P.ground ? 0.0f : std::clamp(fwd / 52.0f * 0.16f + thr * 0.05f, -0.10f, 0.22f)) - P.pitch) * std::min(1.0f, dt * 2.0f);
    P.roll += ((P.ground ? 0.0f : std::clamp(-turn * 0.22f * std::min(std::fabs(fwd) / 20.0f, 1.0f), -0.25f, 0.25f)) - P.roll) * std::min(1.0f, dt * 2.0f);
    io.yaw -= da; io.moved = true;
    const Matrix M = heliM(P.pos, P.yaw, P.roll, P.pitch);
    if (P.fp) io.player = Vector3Transform(HELI_EYE, M);
    else {                                                           // вид снаружи: камера кружит вокруг вертолёта
        const float cp = std::cos(io.pitch), d = 13.5f;
        io.player = {SX + P.pos.x - std::sin(io.yaw) * cp * d, P.pos.y + 2.4f - std::sin(io.pitch) * d, SZ + P.pos.z + std::cos(io.yaw) * cp * d};
        io.player.y = std::max(io.player.y, floorY(io.player.x, io.player.z) + 1.0f);
    }
    const float agl = P.pos.y - heliGround(P.pos.x, P.pos.z, P.yaw);
    gTourHud = TextFormat("Вертолёт · %d км/ч · высота %s м · до земли %d м · полёт %s ₽", (int)std::lround(std::hypot(P.vel.x, P.vel.z) * 3.6f), money58(altM(P.pos.y)), (int)std::lround(std::max(0.0f, agl)), money58((int)P.paid));
    if (!P.ground) return;
    // на земле: выйти там, где можно стоять
    V2 out{0, 0}; bool can = false;
    for (float sg : {1.0f, -1.0f}) { const float ou = P.pos.x + std::cos(P.yaw) * 3.3f * sg, ov = P.pos.z - std::sin(P.yaw) * 3.3f * sg; if (!can && heliStand(ou, ov)) { out = {ou, ov}; can = true; } }
    gPrompt = !lift ? "двигатель раскручивается…" : can ? "выйти из вертолёта (пробел — взлёт)" : "здесь не выйти: сядьте на площадку, трассу, тропу или луг в деревне";
    if (io.act && can) {
        int at = AT_PARK;
        for (int k = 0; k < 4; k++) if (std::hypot(P.pos.x - gSpot[k].u, P.pos.z - gSpot[k].v) < 14.0f) at = k;      // сели на площадку - вертолёт встаёт на разметку
        gSpot[AT_PARK] = {P.pos.x, P.pos.z, P.pos.y, P.yaw};
        gTS = TS_IDLE; gHeliAt = at;
        io.player = {SX + out.x, floorY(SX + out.x, SZ + out.z) + 1.7f, SZ + out.z}; io.moved = true;
        snd::play(snd::CARDOOR, 0.5f);
        shop.notify(P.paid > 0 ? TextFormat("Полёт %d:%02d, списано %s ₽. Вертолёт ждёт вас здесь", (int)P.air / 60, (int)P.air % 60, money58((int)P.paid)) : "Вы вышли из вертолёта", 6.0f);
    } else if (io.act) { shop.notify("Здесь не выйти: нужен ровный участок, где можно ходить", 4.0f); snd::play(snd::WRONG, 0.4f); }
}
bool tourBusy() { return gTS != TS_IDLE; }
bool tourPilot() { return gTS == TS_PILOT; }
int tourState() { return gTS; }
const std::string& tourHud() { return gTourHud; }
float tourSound(float& pitch) { pitch = 0.9f + 0.9f * std::min(gRotSpd / 36.0f, 1.0f); return gRotSpd > 1.0f && (gTS == TS_FLY || gTS == TS_PILOT) ? 0.55f * std::min(gRotSpd / 30.0f, 1.0f) : 0.0f; }
float camRoll() { return gTS == TS_SKI ? gSkiRoll : 0.0f; }
float skiWind() { return gTS == TS_SKI ? std::min(gSkiV / 24.0f, 1.0f) : 0.0f; }
void skiZone(float out[4]) { tourInit(); out[0] = -1125.0f; out[1] = 1255.0f; out[2] = gTourOff ? 0.0f : 420.0f; out[3] = 640.0f; }
float walkK(float x, float z) {
    const float u = x - SX, v = z - SZ;
    if (v < 800.0f) return 1.0f;
    TNear o;
    if (tourNear(1, u, v, 12.0f, o) && o.seg >= HIKE_CLIMB0 && o.seg < HIKE_N - 2) return 0.40f;      // крутой подъём: идём, держась за трос
    if (tourNear(0, u, v, 20.0f, o)) return 0.80f;                                                    // по снегу
    return 1.0f;
}
void debugTour(int kind, float t, Shop& shop, TourIo& io) {
    spots();
    if (!gSpotOk) return;
    if (kind == 4) { shop.money += 50000; pilotStart(shop, io, AT_VILLAGE); gRotSpd = 36.0f; gPl.ground = false; gPl.pos.y += t; gPl.vel = {std::sin(gPl.yaw) * 20.0f, 0, std::cos(gPl.yaw) * 20.0f}; }
    else if (kind == 1 || kind == 2) { flightStart(shop, io, AT_VILLAGE, kind == 1 ? AT_SKI_TOP : AT_HIKE, FLY_OUT); gFl.t = t; gRotSpd = 36.0f; }
    else if (kind == 3 || kind == 5 || kind == 6) {                  // 3 - спуск t секунд; 5 - то же и лыжи поперёк (занос в кадре); 6 - то же, остановка и взгляд назад на следы
        skiStart(io); gSkiAuto = true; gSkiT = 0;
        auto run = [&](float dur, bool autoOn, float turn) {
            gSkiAuto = autoOn; io.yaw += turn;
            for (float s = 0; s < dur && gTS == TS_SKI; s += 0.05f) { TourIo q = io; q.dt = 0.05f; q.walk = true; q.act = false; tour(shop, q); io.player = q.player; io.yaw = q.yaw; }
        };
        run(t, true, 0); gSkiPuff.clear();                          // в проверке кадры не рисуются, и пыль не успевает осесть
        if (kind == 5) { gSkiPhase = 2; run(0.25f, false, 1.15f); }
        if (kind == 6) { run(0.5f, false, 1.3f); run(4.0f, false, 0.25f); gSkiVel = {0, 0}; io.yaw += 2.6f; }
        gSkiAuto = false; io.moved = true;
    }
}

void tour(Shop& shop, TourIo& io) {
    gTourHud.clear();
    spots();
    if (!gSpotOk) return;
    const float dt = io.dt;
    const bool rot = gTS == TS_FLY || gTS == TS_PILOT;
    gRotSpd += ((rot ? 36.0f : 0.0f) - gRotSpd) * std::min(1.0f, dt * (rot ? 1.2f : 0.5f));
    gRotor = std::fmod(gRotor + gRotSpd * dt, 2 * PI);
    if (gTS == TS_PILOT) { pilotUpdate(shop, io); return; }
    if (gTS == TS_FLY) {
        gFl.t += dt;
        float yawT = 0, spd = 0;
        gFl.pos = flightAt(gFl, std::min(gFl.t, gFl.dur), yawT, spd);
        const float dy = wrapA(yawT - gFl.yaw) * std::min(1.0f, dt * 1.6f);
        gFl.yaw = wrapA(gFl.yaw + dy);
        gFl.roll += (std::clamp(dy / std::max(dt, 1e-3f) * 0.55f, -0.20f, 0.20f) - gFl.roll) * std::min(1.0f, dt * 2.0f);
        gFl.pitch += (0.075f * spd - gFl.pitch) * std::min(1.0f, dt * 1.5f);
        io.player = Vector3Transform(HELI_EYE, heliM(gFl.pos, gFl.yaw, gFl.roll, gFl.pitch));
        io.yaw -= dy; io.moved = true;
        const int left = (int)std::ceil(std::max(gFl.dur - gFl.t, 0.0f));
        static const char* NAME[4] = {"деревня", "ледник Вайсхорн", "финиш трассы", "гребень Ротхорн"};
        gTourHud = TextFormat("Вертолёт · %s · осталось %d:%02d · высота %s м", NAME[gFl.to], left / 60, left % 60, money58(altM(gFl.pos.y)));
        if (gFl.t >= gFl.dur) {
            gTS = TS_IDLE; gHeliAt = gFl.to;
            const Spot& B = gSpot[gFl.to];
            const float ox = std::cos(B.a) * 3.3f, oz = -std::sin(B.a) * 3.3f;      // выходим влево от носа
            io.player.x = SX + B.u + ox; io.player.z = SZ + B.v + oz; io.player.y = floorY(io.player.x, io.player.z) + 1.7f;
            snd::play(snd::CARDOOR, 0.5f);
            if (gFl.to == AT_SKI_TOP) shop.notify("Ледник Вайсхорн, 2 880 м. Лыжи — на стойке у старта; вертолёт подождёт", 7.0f);
            else if (gFl.to == AT_HIKE) shop.notify("Гребень Ротхорн. Тропа ведёт к кресту на вершине: 680 м и крутой подъём с тросом", 7.0f);
            else if (gFl.to == AT_VILLAGE) shop.notify("Вернулись в деревню", 4.0f);
        }
        return;
    }
    if (!io.walk || !zone(io.player.x, io.player.z)) return;
    float u = io.player.x - SX, v = io.player.z - SZ;
    if (gTS == TS_SKI) {
        // шаг 5.61: лыжи со скольжением. Скорость - вектор, отдельный от направления лыж: лыжи доворачивают туда, куда смотрим,
        // а кант держит боком не больше, чем позволяет снег. Резкий поворот на скорости - занос (лыжи идут боком, летит снег),
        // лыжи поперёк склона - торможение. W - стойка (быстрее), S - плуг (слабый тормоз), на большой скорости поперёк - падение
        TNear o; V2 tn = {0, 1}; float grade = 0;
        if (!tourNear(0, u, v, 60.0f, o)) { gTS = TS_IDLE; return; }
        tpAt(0, o.s, 0, &tn, &grade);
        const bool fallen = gSkiFall > 0;
        const float spd0 = std::hypot(gSkiVel.x, gSkiVel.z);
        if (gSkiAuto) {                                              // проверка: едем сами, держась середины; один раз ставим лыжи поперёк
            const V2 cq = tpAt(0, o.s, 0); const float e = (u - cq.x) * -tn.z + (v - cq.z) * tn.x, ph = -std::clamp(e * 0.06f, -0.6f, 0.6f);
            float want = std::atan2(tn.x * std::cos(ph) - tn.z * std::sin(ph), -(tn.z * std::cos(ph) + tn.x * std::sin(ph)));
            if (gSkiPhase == 0 && o.s > 40.0f && spd0 > 12.5f) { gSkiPhase = 1; gSkiPhT = 0; gSkiChk[0] = spd0; }
            if (gSkiPhase == 1) {
                want += 1.25f; gSkiPhT += dt; if (gSkiSkid) gSkiChk[2] = 1;
                if (gSkiPhT > 1.3f) { gSkiPhase = 2; gSkiChk[1] = spd0; }
            }
            io.yaw = want;
        }
        else if (!fallen) io.yaw += io.moveR * 1.35f / (1.0f + spd0 / 14.0f) * dt;      // клавиши: чем быстрее едем, тем плавнее дуга
        if (!fallen) { const float rate = (3.6f - 1.7f * std::min(spd0 / 24.0f, 1.0f)) * dt; gSkiYaw += std::clamp(wrapA(io.yaw - gSkiYaw), -rate, rate); }
        const float fx = std::sin(gSkiYaw), fz = -std::cos(gSkiYaw), sx = std::cos(gSkiYaw), sz = std::sin(gSkiYaw);      // вдоль лыж и вправо
        const bool tuck = io.moveF > 0.3f && !fallen, plough = (io.moveF < -0.3f || gSkiDone) && !fallen;
        const float vf = gSkiVel.x * fx + gSkiVel.z * fz, vs = gSkiVel.x * sx + gSkiVel.z * sz;
        const float gA = 9.81f * grade * 0.93f, gf = gA * (fx * tn.x + fz * tn.z), gs = gA * (sx * tn.x + sz * tn.z);
        // вдоль лыж: склон, воздух, трение скольжения; плуг и финиш тормозят
        float nvf = vf + (gf - (tuck ? 0.0030f : 0.0054f) * vf * std::fabs(vf) + (tuck && spd0 < 4.0f ? 1.7f : 0.0f)) * dt;
        { const float d = (0.38f + (plough ? 2.3f + 0.035f * std::fabs(vf) : 0.0f) + (gSkiDone ? 4.2f : 0.0f) + (fallen ? 7.0f : 0.0f)) * dt; nvf = std::fabs(nvf) <= d ? 0.0f : nvf - std::copysign(d, nvf); }
        // поперёк: кант. Пока держит - лыжи режут дугу; сорвался - скользят боком с меньшим сцеплением
        if (!gSkiSkid && std::fabs(vs) > 2.2f) gSkiSkid = true; else if (gSkiSkid && std::fabs(vs) < 0.7f) gSkiSkid = false;
        const float lim = fallen ? 7.0f : gSkiSkid ? 7.8f + (plough ? 2.0f : 0.0f) : 11.0f;
        const float ae = std::clamp(-vs * 0.35f / std::max(dt, 0.02f) - gs, -lim, lim);
        const float nvs = vs + (gs + ae) * dt;
        gSkiVel = {fx * nvf + sx * nvs, fz * nvf + sz * nvs};
        float spd = std::hypot(gSkiVel.x, gSkiVel.z);
        if (spd > 34.0f) { gSkiVel.x *= 34.0f / spd; gSkiVel.z *= 34.0f / spd; spd = 34.0f; }
        u += gSkiVel.x * dt; v += gSkiVel.z * dt;
        TNear n2 = o;
        if (tourNear(0, u, v, 60.0f, n2) && n2.d > n2.hw - 1.6f) {   // край трассы: рыхлый снег тормозит и не пускает дальше
            V2 q = tpAt(0, n2.s, 0); const float k = (n2.hw - 1.6f) / n2.d, damp = std::max(0.0f, 1.0f - 2.2f * dt);
            u = q.x + (u - q.x) * k; v = q.z + (v - q.z) * k; gSkiVel.x *= damp; gSkiVel.z *= damp; spd *= damp;
        }
        gSkiV = spd;
        if (!fallen && !gSkiDone) {                                  // падение: лыжи поперёк на большой скорости или едем задом
            const bool over = (gSkiSkid && spd > 17.0f && std::fabs(nvs) > 0.62f * spd) || (nvf < -4.0f && spd > 6.0f);
            gSkiOver = over ? gSkiOver + dt : std::max(0.0f, gSkiOver - 2.0f * dt);
            if (gSkiOver > 0.40f) {
                gSkiFall = 2.8f; gSkiFalls++; gSkiOver = 0; snd::play(snd::WRONG, 0.5f);
                shop.notify("Упал! На такой скорости лыжи поперёк не поставить: гаси скорость дугами заранее", 5.0f);
            }
        }
        if (fallen) { gSkiFall -= dt; if (gSkiFall <= 0) { gSkiFall = 0; gSkiSkid = false; } }
        if (spd > 0.3f && !gSkiDone) gSkiT += dt;
        gSkiMax = std::max(gSkiMax, spd); gSkiSlope = grade * (fx * tn.x + fz * tn.z);
        {   // наклон камеры в дугу и высота глаз (стойка ниже, упал - лежим)
            const float rollT = fallen ? 0.85f : std::clamp(ae * 0.024f, -0.24f, 0.24f), eyeT = fallen ? 0.55f : tuck ? 1.38f : plough ? 1.56f : 1.66f;
            gSkiRoll += (rollT - gSkiRoll) * std::min(1.0f, 6.0f * dt); gSkiEye += (eyeT - gSkiEye) * std::min(1.0f, 7.0f * dt);
        }
        io.player.x = SX + u; io.player.z = SZ + v; io.player.y = floorY(io.player.x, io.player.z) + gSkiEye; io.moved = true;
        gSkiPos = io.player;
        {   // следы: две лыжни, в заносе и при падении - широкая полоса сбитого снега
            const float px = io.player.x, pz = io.player.z; const bool go = spd > 0.4f;
            if (gSkiSkid || fallen) skiTrackPt(2, px, pz, 1.75f, 1, go, fx * 1.75f, fz * 1.75f);      // лыжи идут боком: сметают полосу во всю свою длину
            else skiTrackPt(2, 0, 0, 0, 0, false);
            if (fallen) { skiTrackPt(0, 0, 0, 0, 0, false); skiTrackPt(1, 0, 0, 0, 0, false); }
            else for (int k = 0; k < 2; k++) { const float o2 = k ? 0.16f : -0.16f; skiTrackPt(k, px + sx * o2, pz + sz * o2, plough ? 0.17f : 0.09f, 0, go); }
            // снег из-под кантов
            const float kick = gSkiSkid ? std::fabs(nvs) : plough ? spd * 0.25f : 0.0f;
            gSkiSpray += std::min(kick, 12.0f) * 20.0f * dt;
            while (gSkiSpray >= 1.0f) {
                gSkiSpray -= 1.0f;
                if (gSkiPuff.size() >= 240) continue;
                // снег летит из-под лыж в сторону хода; лыжи в кадре стоят на 0,75 м впереди игрока - оттуда и пыль
                const float al = 0.75f + GetRandomValue(10, 115) * 0.01f, side = nvs >= 0 ? 1.0f : -1.0f, r1 = GetRandomValue(0, 100) * 0.01f, r2 = GetRandomValue(0, 100) * 0.01f;
                SkiPuff q; q.p = {px + fx * al + sx * side * 0.22f, 0, pz + fz * al + sz * side * 0.22f}; q.p.y = floorY(q.p.x, q.p.z) + 0.06f;
                q.v = {gSkiVel.x * 0.75f + sx * side * (0.8f + 2.2f * r1) + fx * (r2 - 0.5f), 0.7f + 2.0f * r2, gSkiVel.z * 0.75f + sz * side * (0.8f + 2.2f * r1) + fz * (r2 - 0.5f)};
                q.age = 0; q.life = 0.5f + 0.5f * r1; q.sz = 0.018f + 0.032f * r2; gSkiPuff.push_back(q);
            }
            if (gSkiSkid && spd > 3.0f) { gSkiSndT -= dt; if (gSkiSndT <= 0) { gSkiSndT = 0.12f; snd::play(snd::STEP_S, std::min(0.22f + spd * 0.02f, 0.6f)); } }
        }
        const float LS = tpLen(0), left = std::max(LS - 56.0f - n2.s, 0.0f);
        gTourHud = TextFormat("Лыжи · %d км/ч%s · до финиша %d м · %d:%02d · высота %s м", (int)std::lround(spd * 3.6f), fallen ? " · упал" : gSkiSkid ? " · занос" : plough ? " · плуг" : "",
                              (int)left, (int)gSkiT / 60, (int)gSkiT % 60, money58(altM(io.player.y - gSkiEye)));
        if (!gSkiDone && n2.s >= LS - 56.0f) {
            gSkiDone = true; snd::play(snd::CASH, 0.6f);
            shop.notify(TextFormat("Финиш! Спуск за %d:%02d, максимум %d км/ч%s. Вертолёт ждёт рядом", (int)gSkiT / 60, (int)gSkiT % 60, (int)std::lround(gSkiMax * 3.6f),
                                   gSkiFalls ? TextFormat(", падений: %d", gSkiFalls) : ", без падений"), 8.0f);
        }
        if (gSkiDone && spd < 0.4f) { gTS = TS_IDLE; gSkiAuto = false; gSkiRoll = 0; }
        else if (!gSkiDone && spd < 1.2f && !fallen) {
            if (gPrompt.empty()) gPrompt = "снять лыжи";
            if (io.act) { gTS = TS_IDLE; gSkiAuto = false; gSkiRoll = 0; shop.notify("Лыжи сняты. Надеть их снова можно у старта", 4.0f); }
        }
        return;
    }
    // пешком: где игрок - там и вертолёт
    TNear o; int on = -1; float os = 0;
    for (int k = 0; k < 2; k++) if (tourNear(k, u, v, 24.0f, o) && o.d < o.hw + 1.0f) { on = k; os = o.s; }
    const float d = v - riverV(u);
    const bool inVillage = std::fabs(u) <= PLAY_U + 1.0f && d >= -PLAY_N - 1.0f && d <= PLAY_S + 1.0f;
    if (!inVillage && on < 0 && v > 500.0f) {                        // загрузились в воздухе или сошли с трассы: возвращаем в деревню
        const Spot& B = gSpot[AT_VILLAGE];
        io.player.x = SX + B.u + std::cos(B.a) * 3.3f; io.player.z = SZ + B.v - std::sin(B.a) * 3.3f; io.player.y = floorY(io.player.x, io.player.z) + 1.7f; io.moved = true;
        gHeliAt = AT_VILLAGE;
        return;
    }
    const int was = gHeliAt;
    if (gHeliAt == AT_PARK && PILOT_ON) {                            // вертолёт там, где игрок его посадил; ушёл далеко - пилот фирмы перегоняет его к игроку
        const Spot& H = gSpot[AT_PARK];
        if (std::hypot(u - H.u, v - H.v) < 130.0f) {
            if (gPrompt.empty() && std::hypot(u - H.u, v - H.v) < 5.6f) { gPrompt = TextFormat("вертолёт: сесть за штурвал — %s ₽ за минуту в воздухе", money58(PILOT_RATE)); if (io.act) pilotStart(shop, io, AT_PARK); }
            return;
        }
        shop.notify("Вы далеко ушли от вертолёта: пилот фирмы перегнал его на площадку", 5.0f);
    }
    gHeliAt = on == 0 ? (os > tpLen(0) * 0.5f ? AT_SKI_END : AT_SKI_TOP) : on == 1 ? AT_HIKE : AT_VILLAGE;
    if (was == AT_SKI_TOP && gHeliAt == AT_SKI_END) shop.notify("Вертолёт перелетел вниз и ждёт у финиша", 5.0f);
    if (on >= 0) gTourHud = TextFormat("%s · высота %s м", on == 0 ? "Ледник Вайсхорн" : "Гребень Ротхорн", money58(altM(io.player.y - 1.7f)));
    if (!gPrompt.empty()) return;
    auto nearP = [&](V2 q, float r) { return std::hypot(u - q.x, v - q.z) < r; };
    auto buy = [&](int price, int to, float dur) {
        if (shop.money < price) { shop.notify(TextFormat("Тур стоит %s ₽ — не хватает денег", money58(price)), 5.0f); snd::play(snd::WRONG, 0.5f); return; }
        shop.money -= price; snd::play(snd::COIN, 0.6f);
        shop.notify(TextFormat("Тур оплачен: −%s ₽. Лететь около двух минут, обратно — бесплатно", money58(price)), 6.0f);
        flightStart(shop, io, gHeliAt, to, dur);
    };
    if (gHeliAt == AT_VILLAGE) {
        if (nearP(gBoard[0], 2.5f)) { gPrompt = TextFormat("вертолёт: ледник Вайсхорн, спуск на лыжах — %s ₽", money58(SKI_PRICE)); if (io.act) buy(SKI_PRICE, AT_SKI_TOP, FLY_OUT); }
        else if (nearP(gBoard[1], 2.5f)) { gPrompt = TextFormat("вертолёт: гребень Ротхорн, тропа и скалы — %s ₽", money58(HIKE_PRICE)); if (io.act) buy(HIKE_PRICE, AT_HIKE, FLY_OUT); }
        else if (PILOT_ON && nearP({gSpot[0].u, gSpot[0].v}, 5.6f)) { gPrompt = TextFormat("вертолёт: сесть за штурвал и лететь самому — %s ₽ за минуту в воздухе", money58(PILOT_RATE)); if (io.act) pilotStart(shop, io, AT_VILLAGE); }
        return;
    }
    const Spot& H = gSpot[gHeliAt];
    if (PILOT_ON && nearP({H.u, H.v}, 5.6f) && (u - H.u) * std::cos(H.a) - (v - H.v) * std::sin(H.a) < 0) {      // с другого борта - место пилота
        gPrompt = TextFormat("вертолёт: сесть за штурвал — %s ₽ за минуту (с другого борта — пассажиром в деревню)", money58(PILOT_RATE));
        if (io.act) pilotStart(shop, io, gHeliAt);
    } else if (nearP({H.u, H.v}, 5.6f)) {
        gPrompt = "вертолёт: вернуться в деревню пассажиром — бесплатно";
        if (io.act) { snd::play(snd::CARDOOR, 0.5f); flightStart(shop, io, gHeliAt, AT_VILLAGE, FLY_BACK); }
    } else if (gHeliAt == AT_SKI_TOP && nearP(gRack, 2.8f)) {
        gPrompt = "надеть лыжи: спуск 900 м";
        if (io.act) { skiStart(io); shop.notify(plat::touch ? "Лыжи поворачивают туда, куда смотришь. Резкий поворот на скорости — занос; лыжи поперёк склона — торможение. Стик вперёд — стойка, назад — плуг" : "Лыжи поворачивают туда, куда смотришь (мышь или A / D). Резкий поворот на скорости — занос; лыжи поперёк склона — торможение. W — стойка, S — плуг", 11.0f); }
    } else if (gHeliAt == AT_SKI_END && nearP(gLift, 2.6f)) {
        gPrompt = TextFormat("вертолёт: подняться к старту ещё раз — %s ₽", money58(LIFT_PRICE));
        if (io.act) {
            if (shop.money < LIFT_PRICE) { shop.notify("Не хватает денег на подъём", 4.0f); snd::play(snd::WRONG, 0.5f); }
            else { shop.money -= LIFT_PRICE; snd::play(snd::COIN, 0.6f); flightStart(shop, io, AT_SKI_END, AT_SKI_TOP, FLY_LIFT); }
        }
    } else if (gHeliAt == AT_HIKE && !gSummit && nearP(gCross, 4.5f)) {
        gSummit = true; snd::play(snd::CASH, 0.6f);
        shop.notify("Вершина Ротхорн, 2 350 м! Вся долина как на ладони. Вертолёт ждёт внизу, на площадке", 9.0f);
    }
}

// ------------------------------------------------------------------ что стоит на местах
static void padMark(MeshBuilder& mb, float u, float v, float y, float ang, float R) {
    const float c = std::cos(ang), s = std::sin(ang);
    auto P = [&](float a, float b) { return Vector3{SX + u + c * a - s * b, y, SZ + v + s * a + c * b}; };
    mb.set(L_3D, M_SIGN58, WHITE);
    mb.quad(P(-R, -R), P(R, -R), P(R, R), P(-R, R), {s58::PAD.u0, s58::PAD.v1}, {s58::PAD.u1, s58::PAD.v1}, {s58::PAD.u1, s58::PAD.v0}, {s58::PAD.u0, s58::PAD.v0}, {0, 1, 0});
}
static void tPost(MeshBuilder& mb, float u, float v, float w, float y0, float y1, Color c) {
    const Frame F(SX + u, SZ + v, 0, 1, surfY(u, v));
    mb.set(L_3D, M_WHITE, c); mb.box(F, -w, y0, -w, w, y1, w, 1.0f);
}
// табличка на двух сторонах стойки: лицом по углу ang (в плане), сзади - гладкая доска
static void tSign(MeshBuilder& mb, float u, float v, float ang, float yc, float w, float h, const s58::UV& uv, Color back) {
    const Frame F(SX + u, SZ + v, ang, 1, surfY(u, v));
    mb.set(L_3D, M_WHITE, back); mb.box(F, -0.03f, yc - h / 2 - 0.03f, -w / 2 - 0.03f, 0.03f, yc + h / 2 + 0.03f, w / 2 + 0.03f, 1.0f);
    texPanel(mb, F, 0.03f, yc, 0, 1, 0, w, h, 0.012f, M_SIGN58, WHITE, uv.u0, uv.v0, uv.u1, uv.v1);
}
static void windsock(MeshBuilder& mb, float u, float v, float ang) {
    tPost(mb, u, v, 0.06f, 0, 5.2f, C(236, 236, 240));
    const Frame F(SX + u, SZ + v, ang, 1, surfY(u, v));
    for (int k = 0; k < 2; k++) texPanel(mb, F, 0.9f, 4.85f, 0, 0, k ? 1.0f : -1.0f, 1.7f, 0.55f, 0.02f, M_SIGN58, WHITE, s58::SOCK.u0, s58::SOCK.v0, s58::SOCK.u1, s58::SOCK.v1);
}
static void tourBuild(MeshBuilder& mb) {
    spots();
    if (!gSpotOk) return;
    const Color wood = C(112, 78, 50), steel = C(150, 156, 164), red = C(208, 44, 40), blue = C(40, 84, 190), white = C(244, 244, 240);
    {   // деревня: стойки двух туров и доска между ними, ветроуказатель
        const Spot& V = gSpot[AT_VILLAGE];
        const float mu = (gBoard[0].x + gBoard[1].x) * 0.5f, mv = (gBoard[0].z + gBoard[1].z) * 0.5f, fa = std::atan2(V.v - mv, V.u - mu);
        for (int k = 0; k < 2; k++) {
            tPost(mb, gBoard[k].x, gBoard[k].z, 0.20f, 0, 1.5f, k == 0 ? C(60, 130, 210) : C(170, 80, 50));
            tPost(mb, gBoard[k].x, gBoard[k].z, 0.22f, 1.5f, 1.8f, white);
            tPost(mb, gBoard[k].x, gBoard[k].z, 0.22f, 1.8f, 2.1f, k == 0 ? white : red);
        }
        tSign(mb, mu, mv, fa + PI, 1.75f, 2.6f, 1.3f, s58::TOURS, wood);
        tPost(mb, mu - std::sin(fa) * 1.25f, mv + std::cos(fa) * 1.25f, 0.05f, 0, 1.1f, wood); tPost(mb, mu + std::sin(fa) * 1.25f, mv - std::cos(fa) * 1.25f, 0.05f, 0, 1.1f, wood);
        windsock(mb, V.u + std::cos(fa) * 8.0f - std::sin(fa) * 9.0f, V.v + std::sin(fa) * 8.0f + std::cos(fa) * 9.0f, 0.6f);
    }
    for (int s = 1; s < 4; s++) {                                    // площадки в горах
        const Spot& P = gSpot[s];
        padMark(mb, P.u, P.v, P.y + 0.05f, 1.5708f - P.a, 6.5f);
        windsock(mb, P.u + std::cos(P.a) * 9.5f + std::sin(P.a) * 5.0f, P.v - std::sin(P.a) * 9.5f + std::cos(P.a) * 5.0f, 0.9f);
    }
    {   // лыжная трасса: вешки по краям (слева красные, справа синие), ворота старта, финиш, стойка с лыжами
        const float LS = tpLen(0);
        for (float s = 60.0f; s < LS - 60.0f; s += 20.0f) for (int side = -1; side <= 1; side += 2) {
            TNear o; const V2 c = tpAt(0, s, 0); tourNear(0, c.x, c.z, 5.0f, o);
            const V2 p = tpAt(0, s, side * (o.hw - 0.9f));
            tPost(mb, p.x, p.z, 0.035f, 0, 1.45f, side < 0 ? red : blue); tPost(mb, p.x, p.z, 0.05f, 1.45f, 1.7f, C(250, 150, 30));
        }
        for (int g = 0; g < 2; g++) {
            const float s = g == 0 ? 52.0f : LS - 56.0f, half = g == 0 ? 3.0f : 9.0f;
            V2 t; const V2 c = tpAt(0, s, 0, &t); const float ga = std::atan2(t.z, t.x);
            for (int side = -1; side <= 1; side += 2) { const V2 p = tpAt(0, s, side * half); tPost(mb, p.x, p.z, 0.09f, 0, 4.4f, red); }
            const Frame F(SX + c.x, SZ + c.z, ga, 1, surfY(c.x, c.z));
            mb.set(L_3D, M_WHITE, red); mb.box(F, -0.05f, 3.3f, -half, 0.05f, g == 0 ? 4.4f : 4.1f, half, 1.0f);
            texPanel(mb, F, -0.05f, g == 0 ? 3.85f : 3.7f, 0, -1, 0, g == 0 ? 2.0f : 1.6f, g == 0 ? 1.0f : 0.8f, 0.015f, M_SIGN58, WHITE, s58::PEAK_SKI.u0, s58::PEAK_SKI.v0, s58::PEAK_SKI.u1, s58::PEAK_SKI.v1);
            if (g == 1) for (int k = 0; k < 18; k++) { mb.set(L_3D, M_WHITE, k % 2 ? C(20, 20, 24) : white); mb.box(F, -0.07f, 3.3f, -half + k * 1.0f, 0.07f, 3.48f, -half + k * 1.0f + 1.0f, 1.0f); }
        }
        {   // стойка с лыжами
            const Frame F(SX + gRack.x, SZ + gRack.z, gGateA, 1, surfY(gRack.x, gRack.z));
            mb.set(L_3D, M_WHITE, wood);
            mb.box(F, -1.4f, 0, -0.08f, -1.25f, 1.5f, 0.08f, 1.0f); mb.box(F, 1.25f, 0, -0.08f, 1.4f, 1.5f, 0.08f, 1.0f); mb.box(F, -1.4f, 1.38f, -0.06f, 1.4f, 1.5f, 0.06f, 1.0f);
            static const Color SK[5] = {C(220, 50, 40), C(250, 200, 40), C(40, 110, 220), C(40, 170, 90), C(240, 240, 244)};
            for (int k = 0; k < 5; k++) for (int j = 0; j < 2; j++) { mb.set(L_3D, M_WHITE, SK[k]); mb.box(F, -1.05f + k * 0.5f + j * 0.12f, 0.02f, 0.08f, -0.97f + k * 0.5f + j * 0.12f, 1.82f, 0.10f, 1.0f); }
        }
        tPost(mb, gLift.x, gLift.z, 0.30f, 0, 2.2f, blue); tPost(mb, gLift.x, gLift.z, 0.32f, 2.2f, 2.5f, C(250, 206, 60)); tPost(mb, gLift.x, gLift.z, 0.30f, 2.5f, 2.9f, blue);
    }
    {   // тропа: полотно из щебня, бело-красные вешки, указатели, трос и ступени на подъёме, крест и плита на вершине
        const TPath& T = gTP[1];
        std::vector<V2> pts;
        const float s0 = T.run[1] - 8.0f, s1 = T.run[(size_t)HIKE_CLIMB0], LH = tpLen(1);
        for (float s = s0; s <= s1 + 0.01f; s += 2.5f) pts.push_back(tpAt(1, s, 0));
        ribbon(mb, pts, 1.2f, M_DIRT, C(176, 164, 146), 0.06f, 2.0f);
        for (float s = T.run[1] + 30.0f; s < s1 - 10.0f; s += 55.0f) {
            const V2 p = tpAt(1, s, 2.0f);
            tPost(mb, p.x, p.z, 0.06f, 0, 0.9f, wood); tPost(mb, p.x, p.z, 0.065f, 0.9f, 1.0f, white); tPost(mb, p.x, p.z, 0.065f, 1.0f, 1.1f, red); tPost(mb, p.x, p.z, 0.065f, 1.1f, 1.2f, white);
        }
        auto guide = [&](float s, float side, int a, int b, bool back) {
            V2 t; const V2 p = tpAt(1, s, side, &t); const float fa = std::atan2(t.z, t.x) + (back ? 0.0f : PI);
            tPost(mb, p.x, p.z, 0.05f, 0, 2.5f, steel);
            tSign(mb, p.x, p.z, fa, 2.3f, 1.5f, 0.19f, s58::TRAIL[a], C(246, 206, 40));
            if (b >= 0) tSign(mb, p.x, p.z, fa, 2.05f, 1.5f, 0.19f, s58::TRAIL[b], C(246, 206, 40));
        };
        guide(T.run[1] + 4.0f, -2.6f, 0, 1, false);
        guide(T.run[21] + 2.0f, 3.0f, 3, 0, false);
        guide(s1 - 3.0f, -2.6f, 1, -1, false);
        guide(LH - 8.0f, 3.2f, 2, -1, true);
        { V2 t; const V2 p = tpAt(1, T.run[21], -3.4f, &t); const Frame F(SX + p.x, SZ + p.z, std::atan2(t.z, t.x), 1, surfY(p.x, p.z));      // скамья на повороте
          mb.set(L_3D, M_WHITE, wood); mb.box(F, -0.9f, 0.40f, -0.22f, 0.9f, 0.47f, 0.22f, 1.0f); mb.box(F, -0.8f, 0, -0.18f, -0.7f, 0.40f, 0.18f, 1.0f); mb.box(F, 0.7f, 0, -0.18f, 0.8f, 0.40f, 0.18f, 1.0f); }
        Vector3 prev = {0, 0, 0}; bool has = false;
        for (float s = s1; s <= T.run[(size_t)HIKE_N - 2] + 0.01f; s += 4.0f) {       // подъём: стойки с тросом справа
            const V2 p = tpAt(1, s, 2.6f);
            tPost(mb, p.x, p.z, 0.04f, 0, 1.1f, steel);
            const Vector3 top = {SX + p.x, surfY(p.x, p.z) + 1.05f, SZ + p.z};
            if (has) { mb.set(L_3D, M_WHITE, C(70, 74, 80)); const Vector3 a = prev, b = top; for (int k = 0; k < 2; k++) mb.quad({a.x, a.y - 0.025f, a.z}, {b.x, b.y - 0.025f, b.z}, {b.x, b.y + 0.025f, b.z}, {a.x, a.y + 0.025f, a.z}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {k ? 1.0f : -1.0f, 0, 0}); }
            prev = top; has = true;
        }
        for (float s = s1 + 1.0f; s <= T.run[(size_t)HIKE_N - 2]; s += 1.3f) {       // ступени
            V2 t; const V2 p = tpAt(1, s, 0, &t); const Frame F(SX + p.x, SZ + p.z, std::atan2(t.z, t.x), 1, surfY(p.x, p.z));
            mb.set(L_3D, M_WHITE, C(128, 96, 66)); mb.box(F, -0.16f, -0.60f, -1.1f, 0.16f, 0.07f, 1.1f, 1.0f);
        }
        {   // вершина: крест, плита с названием, скамья, пирамида из камней
            V2 t; tpAt(1, LH - 3.0f, 0, &t);
            const float fa = std::atan2(-t.z, -t.x);
            const Frame F(SX + gCross.x, SZ + gCross.z, fa, 1, surfY(gCross.x, gCross.z));
            mb.set(L_3D, M_WHITE, C(92, 62, 40)); mb.box(F, -0.13f, 0, -0.13f, 0.13f, 4.6f, 0.13f, 1.0f); mb.box(F, -0.11f, 3.3f, -1.25f, 0.11f, 3.55f, 1.25f, 1.0f);
            texPanel(mb, F, 0.13f, 1.55f, 0, 1, 0, 1.3f, 0.65f, 0.02f, M_SIGN58, WHITE, s58::PEAK_HIKE.u0, s58::PEAK_HIKE.v0, s58::PEAK_HIKE.u1, s58::PEAK_HIKE.v1);
            mb.set(L_3D, M_SW_STONE, C(190, 186, 180));
            for (int k = 0; k < 4; k++) mb.box(F, -0.75f + 0.14f * k, 0.28f * k, -0.75f + 0.14f * k, 0.75f - 0.14f * k, 0.28f * (k + 1), 0.75f - 0.14f * k, 1.0f);
            mb.set(L_3D, M_WHITE, wood); mb.box(F, 2.0f, 0.40f, -3.4f, 2.44f, 0.47f, -1.6f, 1.0f); mb.box(F, 2.05f, 0, -3.3f, 2.4f, 0.40f, -3.2f, 1.0f); mb.box(F, 2.05f, 0, -1.8f, 2.4f, 0.40f, -1.7f, 1.0f);
        }
    }
}

// каждый кадр: вертолёт (стоит или летит), лыжи под ногами, животные
void submit(Vector3 cam, float time) {
    spots();
    if (!gSpotOk || !zone(cam.x, cam.z)) return;
    static int idH = -2, idR, idC, idSki, idA[7];
    if (idH == -2) {
        idH = mdl::item("heli"); idR = mdl::item("heli_rotor"); idC = mdl::item("heli_cabin"); idSki = mdl::item("alp_ski");
        static const char* AN[7] = {"alp_cow", "alp_cow_eat", "alp_bull", "alp_deer", "alp_deer_eat", "alp_stag", "alp_fox"};
        for (int k = 0; k < 7; k++) idA[k] = mdl::item(AN[k]);
        if (idC >= 0) mdl::setShadowProxy(idC, -2);
    }
    Matrix M;
    const bool fly = gTS == TS_FLY, pilot = gTS == TS_PILOT;
    if (fly) M = heliM(gFl.pos, gFl.yaw, gFl.roll, gFl.pitch);
    else if (pilot) M = heliM(gPl.pos, gPl.yaw, gPl.roll, gPl.pitch);
    else { const Spot& P = gSpot[gHeliAt]; M = heliM({P.u, gHeliAt == AT_PARK ? P.y : surfY(P.u, P.v) + 0.04f, P.v}, P.a, 0, 0); }
    if ((fly || (pilot && gPl.fp)) && idC >= 0) mdl::dynAddOut(idC, MatrixMultiply(MatrixTranslate(HELI_CAB.x, HELI_CAB.y, HELI_CAB.z), M)); else if (idH >= 0) mdl::dynAddOut(idH, M);
    if (idR >= 0) mdl::dynAddOut(idR, MatrixMultiply(MatrixMultiply(MatrixRotateY(gRotor), MatrixTranslate(HELI_HUB.x, HELI_HUB.y, HELI_HUB.z)), M));
    if (gTS == TS_SKI && idSki >= 0) {
        const float dx = std::sin(gSkiYaw), dz = -std::cos(gSkiYaw), x = gSkiPos.x + dx * 0.75f, z = gSkiPos.z + dz * 0.75f;
        const float e = 0.9f, sl = std::atan2(floorY(x - dx * e, z - dz * e) - floorY(x + dx * e, z + dz * e), 2 * e);
        const float yb = floorY(gSkiPos.x, gSkiPos.z);
        // лыжи стоят под игроком (начало модели - в 0,75 м впереди него: так носки лыж видны в кадре), в дуге кантуются
        mdl::dynAddOut(idSki, MatrixMultiply(MatrixMultiply(MatrixMultiply(MatrixRotateZ(-gSkiRoll * 0.8f), MatrixRotateX(sl)), MatrixRotateY(std::atan2(dx, dz))), MatrixTranslate(x, yb + (floorY(x, z) - yb) * 0.5f + 0.04f, z)));
    }
    {   // шаг 5.61: следы на снегу и снежная пыль
        static int idTr = -2, idSc = -1, idPf = -1;
        if (idTr == -2) { idTr = mdl::item("ski_track"); idSc = mdl::item("ski_scrape"); idPf = mdl::item("ski_puff"); for (int id : {idTr, idSc, idPf, idSki}) if (id >= 0) mdl::setShadowProxy(id, -2); }
        for (const SkiSeg& s : gSkiSeg) {
            if (std::fabs(s.x0 - cam.x) > 240.0f || std::fabs(s.z0 - cam.z) > 240.0f) continue;
            const Vector3 D = {s.x1 - s.x0, s.y1 - s.y0, s.z1 - s.z0}; const float hl = std::hypot(D.x, D.z);
            if (hl < 1e-3f) continue;
            Vector3 X = s.kind ? Vector3{s.hx, s.tilt, s.hz} : Vector3{D.z / hl * s.w, 0, -D.x / hl * s.w}, N = Vector3CrossProduct(D, X);
            if (Vector3Length(N) < 0.02f * hl) continue;             // лыжи почти вдоль хода: полосы нет
            N = Vector3Normalize(N);
            if (N.y < 0) { X = Vector3Negate(X); N = Vector3Negate(N); }
            const Matrix M = {X.x, N.x, D.x, s.x0,  X.y, N.y, D.y, s.y0,  X.z, N.z, D.z, s.z0,  0, 0, 0, 1};
            const int id = s.kind ? idSc : idTr;
            if (id >= 0) mdl::dynAddOut(id, M);
        }
        static float lastT = 0; const float pdt = std::clamp(time - lastT, 0.0f, 0.05f); lastT = time;
        for (size_t i = 0; i < gSkiPuff.size();) {
            SkiPuff& q = gSkiPuff[i];
            q.age += pdt; q.v.y -= 7.5f * pdt; q.v.x *= 1.0f - 1.6f * pdt; q.v.z *= 1.0f - 1.6f * pdt;
            q.p = Vector3Add(q.p, Vector3Scale(q.v, pdt));
            if (q.age >= q.life) { q = gSkiPuff.back(); gSkiPuff.pop_back(); continue; }
            const float k = q.age / q.life, sc = q.sz * (0.6f + 1.8f * k) * (k > 0.7f ? (1.0f - k) / 0.3f : 1.0f);
            if (idPf >= 0) mdl::dynAddOut(idPf, MatrixMultiply(MatrixScale(sc, sc, sc), MatrixTranslate(q.p.x, q.p.y, q.p.z)));
            i++;
        }
    }
    for (const Ani& a : gAni) {
        const float x = SX + a.u, z = SZ + a.v;
        if (std::fabs(x - cam.x) > 420.0f || std::fabs(z - cam.z) > 420.0f) continue;
        const bool eat = std::sin(time * 0.11f + a.ph) > -0.25f;
        const int id = a.kind == 0 ? idA[eat ? 1 : 0] : a.kind == 1 ? idA[2] : a.kind == 2 ? idA[eat ? 4 : 3] : a.kind == 3 ? idA[5] : idA[6];
        if (id < 0) continue;
        const float ya = a.a + 0.35f * std::sin(time * 0.05f + a.ph * 1.7f);
        mdl::dynAddOut(id, MatrixMultiply(MatrixRotateY(ya), MatrixTranslate(x, surfY(a.u, a.v) - 0.03f, z)));
    }
}

bool tourTest(Shop& shop) {
    spots();
    if (gTourOff) return true;
    const auto money0 = shop.money;
    int bad = 0;
    if (!gSpotOk) { printf("SWTEST tour: no helipad\n"); return false; }
    float worst = 0;
    for (int k = 0; k < 2; k++) for (int i = 0; i < gTP[k].n; i++) {            // полотно лежит по заданным высотам, по нему можно идти, русла рек его не режут
        const TP& p = gTP[k].p[i];
        worst = std::max(worst, std::fabs(surfY(p.u, p.v) - p.h));
        if (blocked(SX + p.u, SZ + p.v, 0.3f) && std::hypot(p.u - gSpot[k == 0 ? 1 : 3].u, p.v - gSpot[k == 0 ? 1 : 3].v) > 4.0f && std::hypot(p.u - gSpot[2].u, p.v - gSpot[2].v) > 4.0f) { bad++; printf("SWTEST tour: path %d point %d blocked\n", k, i); }
        float cd, ws, dep, hw, mg;
        if (!gChOk) initChan();
        for (const Chan& c : gCh) if (chanAt(c, p.u, p.v, cd, ws, dep, hw, mg) && cd < hw + mg + p.hw) { bad++; printf("SWTEST tour: path %d point %d in a river channel\n", k, i); }
    }
    if (worst > 4.5f) { bad++; printf("SWTEST tour: path height off by %.1f\n", worst); }
    if (!blocked(SX - 700.0f, SZ + 1200.0f, 0.3f) || !blocked(SX + 500.0f, SZ + 1200.0f, 0.3f)) { bad++; printf("SWTEST tour: slope outside the paths is open\n"); }
    if (blocked(SX + gBoard[0].x + 0.9f, SZ + gBoard[0].z, 0.3f) && blocked(SX + gBoard[0].x - 0.9f, SZ + gBoard[0].z, 0.3f)) { bad++; printf("SWTEST tour: ticket post unreachable\n"); }
    float clear = 1e9f;
    static const int RT[4][2] = {{0, 1}, {0, 3}, {2, 0}, {2, 1}};
    for (const auto& r : RT) {                                         // вертолёт нигде не задевает склон
        flightBuild(r[0], r[1], FLY_OUT);
        for (float t = FLY_V; t <= FLY_OUT - FLY_V; t += 0.5f) { float yw, sp; const Vector3 q = flightAt(gFl, t, yw, sp); clear = std::min(clear, q.y - height(q.x, q.z)); }
    }
    if (clear < 18.0f) { bad++; printf("SWTEST tour: flight clearance %.1f m\n", clear); }
    // поездка целиком: оплата, полёт, спуск на лыжах, возврат
    shop.money = 100000;
    TourIo io; io.walk = true; io.dt = 0.25f; io.player = {SX + gBoard[0].x + 1.0f, 0, SZ + gBoard[0].z};
    gTS = TS_IDLE; gHeliAt = AT_VILLAGE; gPrompt.clear();
    tour(shop, io); const bool prm = !gPrompt.empty();
    gPrompt.clear(); io.act = true; tour(shop, io); io.act = false;
    const bool paid = shop.money == 100000 - SKI_PRICE && gTS == TS_FLY;
    float ft = 0; while (gTS == TS_FLY && ft < 400.0f) { gPrompt.clear(); tour(shop, io); ft += io.dt; }
    const bool landed = gHeliAt == AT_SKI_TOP && !blocked(io.player.x, io.player.z, 0.3f) && std::fabs(ft - FLY_OUT) < 2.0f;
    skiStart(io); gSkiAuto = true; io.dt = 0.05f;
    float st = 0; while (gTS == TS_SKI && st < 400.0f) { gPrompt.clear(); tour(shop, io); st += io.dt; }
    const float runT = gSkiT, vmax = gSkiMax * 3.6f; const int segs = (int)gSkiSeg.size(); int scr = 0; for (const SkiSeg& q : gSkiSeg) scr += q.kind;
    const bool skidOk = gSkiChk[2] > 0 && gSkiChk[1] < gSkiChk[0] - 2.5f && gSkiFalls == 0 && segs > 300 && scr > 3;      // шаг 5.61: лыжи поперёк - занос, скорость упала, следы остались
    printf("SWTEST ski skid: %.0f -> %.0f km/h за 1.3 с, занос=%d, падений=%d, отрезков следа=%d (из них заноса %d) %s\n", gSkiChk[0] * 3.6f, gSkiChk[1] * 3.6f, (int)gSkiChk[2], gSkiFalls, segs, scr, skidOk ? "PASS" : "FAIL");
    if (!skidOk) bad++;
    gPrompt.clear(); tour(shop, io);
    const bool skied = gSkiDone && gHeliAt == AT_SKI_END && runT > 35.0f && runT < 150.0f && vmax > 40.0f && vmax < 115.0f && !blocked(io.player.x, io.player.z, 0.3f);
    io.player = {SX + gSpot[AT_SKI_END].u + std::cos(gSpot[AT_SKI_END].a) * 3.3f, 0, SZ + gSpot[AT_SKI_END].v - std::sin(gSpot[AT_SKI_END].a) * 3.3f}; io.dt = 0.25f;      // с борта пассажира
    gPrompt.clear(); io.act = true; tour(shop, io); io.act = false;
    const bool back0 = gTS == TS_FLY && shop.money == 100000 - SKI_PRICE;
    ft = 0; while (gTS == TS_FLY && ft < 400.0f) { gPrompt.clear(); tour(shop, io); ft += io.dt; }
    const bool back = back0 && gHeliAt == AT_VILLAGE && !blocked(io.player.x, io.player.z, 0.3f);
    shop.money = 100; io.player = {SX + gBoard[1].x + 1.0f, 0, SZ + gBoard[1].z};
    gPrompt.clear(); io.act = true; tour(shop, io); io.act = false;
    const bool poor = gTS == TS_IDLE && shop.money == 100;
    // шаг 5.59: сам за штурвалом - взлёт, разгон, посадка на площадку у ледника, выход; счётчик списал деньги
    shop.money = 100000; gTS = TS_IDLE; gHeliAt = AT_VILLAGE; gPrompt.clear();
    io = TourIo(); io.walk = true; io.dt = 0.05f; io.player = {SX + gSpot[0].u - std::cos(gSpot[0].a) * 3.3f, 0, SZ + gSpot[0].v + std::sin(gSpot[0].a) * 3.3f};
    io.act = true; tour(shop, io); io.act = false;
    const bool pOn = gTS == TS_PILOT;
    float pt = 0, pAlt = 0, pV = 0; bool pTouch = false;
    auto step = [&](float f, float r, float up) { io.moveF = f; io.moveR = r; io.moveU = up; gPrompt.clear(); tour(shop, io); pt += io.dt; io.time = pt; };
    const Spot T = gSpot[AT_SKI_TOP];
    while (pOn && pt < 600.0f && gTS == TS_PILOT) {                  // простой автопилот: набрать высоту, довернуть на цель, у цели зависнуть и сесть
        const float du = T.u - gPl.pos.x, dv = T.v - gPl.pos.z, dist = std::hypot(du, dv), want = std::atan2(du, dv), err = wrapA(want - gPl.yaw);
        const float safe = T.y + 60.0f, hs = std::hypot(gPl.vel.x, gPl.vel.z);
        pAlt = std::max(pAlt, gPl.pos.y - gSpot[0].y); pV = std::max(pV, hs);
        if (gPl.ground && pTouch) break;
        if (dist > 6.0f) { const float vWant = std::clamp(dist * 0.12f, 1.5f, 52.0f); step(gPl.pos.y < safe - 25.0f ? 0.0f : std::fabs(err) > 0.5f ? 0.0f : hs < vWant ? std::min(1.0f, vWant / 52.0f + 0.05f) : -0.3f, std::clamp(-err * 2.0f, -1.0f, 1.0f), gPl.pos.y < safe ? 1.0f : 0.0f); }
        else { pTouch = true; step(hs > 1.0f ? -0.4f : 0.0f, 0, gPl.pos.y - T.y > 6.0f ? -1.0f : -0.35f); }
    }
    const bool pLand = pOn && gPl.ground && pTouch && std::hypot(gPl.pos.x - T.u, gPl.pos.z - T.v) < 14.0f;
    gPrompt.clear(); io.act = true; io.moveF = io.moveU = 0; tour(shop, io); io.act = false;
    const bool pOut = pLand && gTS == TS_IDLE && gHeliAt == AT_SKI_TOP && !blocked(io.player.x, io.player.z, 0.3f) && shop.money < 100000 && shop.money > 100000 - 40000;
    const long long pPaid = 100000 - shop.money;
    gPrompt.clear(); gTS = TS_IDLE; gHeliAt = AT_VILLAGE; gSkiAuto = false; gSkiDone = false; gSummit = false; shop.money = money0;
    if (!PILOT_ON) { if (pOn) bad++; printf("SWTEST pilot off: игрок не управляет, только готовые маршруты; seat=%d %s\n", (int)pOn, pOn ? "FAIL" : "PASS"); }
    else {
    if (!pOut || pAlt < 100.0f || pV < 30.0f) bad++;
    printf("SWTEST pilot seat=%d climb=%.0f m speed=%.0f km/h flight=%.0f s landed=%d out=%d paid=%lld %s\n", (int)pOn, pAlt, pV * 3.6f, pt, (int)pLand, (int)pOut, pPaid, (!pOut || pAlt < 100.0f || pV < 30.0f) ? "FAIL" : "PASS");
    }
    if (!prm || !paid || !landed || !skied || !back || !poor) bad++;
    printf("SWTEST tour pad=%.0f,%.0f paths=%d+%d fit=%.1f clear=%.0f prompt=%d paid=%d landed=%d ski=%d (%.0f s, %.0f km/h) back=%d poor=%d animals=%d %s\n",
           gSpot[0].u, gSpot[0].v, SKI_N, HIKE_N, worst, clear, (int)prm, (int)paid, (int)landed, (int)skied, runT, vmax, (int)back, (int)poor, (int)gAni.size(), bad ? "FAIL" : "PASS");
    return bad == 0;
}
