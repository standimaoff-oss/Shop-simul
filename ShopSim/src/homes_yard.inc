// ShopSim, шаг 5.60: двор частного дома (IDEAS 36). Включается в homes.cpp внутрь namespace homes.
// Двор - палисадник перед стеной с дверью: забор с калиткой напротив двери (три вида на выбор), ящики с цветами у крыльца
// и клумбы у забора, стол со стулом, мангал, сбоку - площадка с навесом под машину. Всё покупается в каталоге дома
// (раздел «Двор») и ставится само: место считается при загрузке так, чтобы не залезть на дорогу, тротуар и в чужие стены.
// Оси двора: a - вдоль стены с дверью (вправо, если смотреть из дома), n - наружу; начало - точка у двери.
struct YPiece { int m; float x, z, y, ux, uz, sx; };     // m - модель (номер в YM), (ux, uz) - куда смотрит ось x модели, sx - растяжение вдоль неё
struct YSeg { float x0, z0, x1, z1, r; };                // твёрдое: отрезок с радиусом
struct Yard {
    bool ok = false, carOk = false, garOk = false;       // шаг 5.62: garOk - рядом хватает места и на гараж
    float d = 0, a0 = 0, a1 = 0, carA = 0;
    float dx = 0, dz = 0, ix = 0, iz = 0;               // гараж: середина ворот и середина пола (мир)
    float gx = 0, gz = 0;                                // мангал (мир)
    std::vector<YPiece> fence[3], beds, set, grill, car, gar, gdoor;
    std::vector<YSeg> sFence, sBeds, sSet, sGrill, sCar, sGar, sGate;
};
static std::vector<Yard> gYards;
static std::vector<unsigned> gYardBits;                  // биты 0-1: забор (0 нет, 1 штакетник, 2 металлический, 3 кованый); 4 клумбы, 8 стол, 16 мангал, 32 место для машины, 64 гараж
static std::vector<float> gGarOpen;                      // шаг 5.62: насколько подняты ворота гаража, 0..1
static bool gYardHook = false;                           // пока дворы считаются, сами они проходу не мешают
enum { YM_PICKET, YM_METAL, YM_ORNATE, YM_POST, YM_PLANTER, YM_BED, YM_SET, YM_MANGAL, YM_PAD, YM_CARPORT, YM_FLOWERS, YM_GARAGE, YM_GDOOR, YM_N };
static const char* YM_NAME[YM_N] = {"yard_picket", "fence_metal", "fence_ornate", "yard_post", "planter", "yard_bed", "yard_set", "yard_mangal", "yard_pad", "yard_carport", "yard_flowers", "yard_garage", "yard_gdoor"};
static int gYM[YM_N]; static bool gYMInit = false;
struct YOpt { const char* name; const char* sub; int price; unsigned bit; };
const int YN = 8;                                        // шаг 5.62: восьмая покупка - гараж
static const YOpt YOPT[YN] = {
    {"Забор: белый штакетник", "с калиткой напротив двери", 38000, 1}, {"Забор: металлический", "с калиткой напротив двери", 64000, 2},
    {"Забор: кованый с узором", "с калиткой напротив двери", 120000, 3}, {"Цветы: ящики у крыльца и клумбы", "у двери и вдоль забора", 12000, 4},
    {"Стол со стулом во двор", "стоит перед домом", 26000, 8}, {"Мангал", "у мангала E — пожарить шашлык", 9500, 16},
    {"Место для машины с навесом", "плитка и навес сбоку от двора", 85000, 32},
    {"Гараж", "кирпичный, на месте навеса; ворота поднимаются сами", 320000, 64}};
const int GRILL_PRICE = 300, GRILL_MIN = 45;

static float yGround(const Home& h, float x, float z) { return h.zone == 3 ? sw::floorY(x, z) : h.y; }
static int gYRelax = 0;                                  // 1 - у дома тесно: тропинки не считаем, к проезжей части подходим ближе
static bool yFree(const Home& h, float x, float z, float r = 0.4f) {
    if (!gCity || gCity->blocked(x, z, r)) return false;
    if (h.zone == 0) {
        if (gCity->propHit(x, z, r + 0.2f)) return false;
        for (const Road& rd : gCity->roads) {
            const bool car = rd.cls <= 4 || rd.cls == 10;
            if (gYRelax && !car) continue;
            const float m = (car ? rd.w * 0.5f + (gYRelax ? 0.3f : 1.2f) : rd.w * 0.5f + 0.5f) + r;
            for (size_t i = 0; i + 1 < rd.pts.size(); i++) {
                const V2 p = rd.pts[i], q = rd.pts[i + 1];
                if (x < std::min(p.x, q.x) - m || x > std::max(p.x, q.x) + m || z < std::min(p.z, q.z) - m || z > std::max(p.z, q.z) + m) continue;
                const float dx = q.x - p.x, dz = q.z - p.z, l2 = dx * dx + dz * dz;
                const float t = l2 > 1e-6f ? std::clamp(((x - p.x) * dx + (z - p.z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
                if (std::hypot(x - p.x - dx * t, z - p.z - dz * t) < m) return false;
            }
        }
    }
    if (h.zone == 1 && ber::nearStreet(x - ber::BX, z - ber::BZ, (gYRelax ? 0.8f : 3.0f) + r)) return false;
    if (h.zone == 2 && bj::nearStreet(x - bj::JX, z - bj::JZ, (gYRelax ? 0.8f : 3.0f) + r)) return false;
    return true;
}

static void yardBuild(const Home& h, Yard& Y) {
    Y = Yard();
    const float rx = h.nz, rz = -h.nx;
    auto P = [&](float a, float n) { return V2{h.x + rx * a + h.nx * n, h.z + rz * a + h.nz * n}; };
    auto fr = [&](float a, float n) { const V2 p = P(a, n); return yFree(h, p.x, p.z); };
    for (float d = 5.0f; d >= 1.99f && !Y.ok; d -= 0.5f) {
        bool ok = true;
        for (float n = 0.6f; n <= d + 0.61f && ok; n += 0.6f) ok = fr(0, n);
        if (ok) { Y.ok = true; Y.d = d; }
    }
    if (!Y.ok) return;
    auto col = [&](float a) { for (float n = 0.8f; n <= Y.d + 0.31f; n += 0.7f) if (!fr(a, n)) return false; return true; };
    for (float a = 0.5f; a <= 5.01f && col(a); a += 0.5f) Y.a1 = a;
    for (float a = -0.5f; a >= -5.01f && col(a); a -= 0.5f) Y.a0 = a;
    if (Y.a1 - Y.a0 < 3.0f) { Y.ok = false; return; }
    Y.a1 = std::max(Y.a1, 1.5f); Y.a0 = std::min(Y.a0, -1.5f);
    auto piece = [&](std::vector<YPiece>& v, int m, float a, float n, float ua, float un, float sx = 1.0f) {
        const V2 p = P(a, n);
        v.push_back({m, p.x, p.z, yGround(h, p.x, p.z), rx * ua + h.nx * un, rz * ua + h.nz * un, sx});
    };
    auto seg = [&](std::vector<YSeg>& v, float a0, float n0, float a1, float n1, float r) { const V2 p = P(a0, n0), q = P(a1, n1); v.push_back({p.x, p.z, q.x, q.z, r}); };
    // забор: передняя сторона с проёмом калитки и две боковые
    static const float SEC[3] = {2.0f, 0.84f, 1.0f};
    const float G = 0.8f;
    for (int st = 0; st < 3; st++) {
        auto run = [&](float a0, float n0, float a1, float n1, float ua, float un) {       // секции от (a0, n0) до (a1, n1); ось x модели смотрит по (ua, un)
            const float len = std::hypot(a1 - a0, n1 - n0);
            if (len < 0.5f) return;
            const int cnt = std::max(1, (int)std::lround(len / SEC[st]));
            for (int i = 0; i < cnt; i++) {
                const float t = (i + 0.5f) / cnt;
                piece(Y.fence[st], YM_PICKET + st, a0 + (a1 - a0) * t, n0 + (n1 - n0) * t, ua, un, len / (cnt * SEC[st]));
            }
        };
        run(Y.a0, Y.d, -G, Y.d, 1, 0); run(G, Y.d, Y.a1, Y.d, 1, 0);
        run(Y.a1, 0.2f, Y.a1, Y.d, 0, -1); run(Y.a0, 0.2f, Y.a0, Y.d, 0, 1);
        piece(Y.fence[st], YM_POST, -G, Y.d, 1, 0); piece(Y.fence[st], YM_POST, G, Y.d, 1, 0);
        piece(Y.fence[st], YM_POST, Y.a0, Y.d, 1, 0); piece(Y.fence[st], YM_POST, Y.a1, Y.d, 1, 0);
    }
    seg(Y.sFence, Y.a0, Y.d, -G, Y.d, 0.08f); seg(Y.sFence, G, Y.d, Y.a1, Y.d, 0.08f);
    seg(Y.sFence, Y.a1, 0.2f, Y.a1, Y.d, 0.08f); seg(Y.sFence, Y.a0, 0.2f, Y.a0, Y.d, 0.08f);
    // цветы: ящики по сторонам двери, клумбы у забора изнутри
    for (int s = -1; s <= 1; s += 2) {
        const float ext = s > 0 ? Y.a1 : -Y.a0;
        if (ext >= 2.2f) { piece(Y.beds, YM_PLANTER, s * 1.45f, 0.5f, 1, 0); piece(Y.beds, YM_FLOWERS, s * 1.45f, 0.5f, 1, 0); seg(Y.sBeds, s * 0.95f, 0.5f, s * 1.95f, 0.5f, 0.3f); }
        if (ext >= 3.2f) { const float c = s * (G + ext) * 0.5f; piece(Y.beds, YM_BED, c, Y.d - 0.55f, 1, 0); seg(Y.sBeds, c - 0.6f, Y.d - 0.55f, c + 0.6f, Y.d - 0.55f, 0.3f); }
    }
    // стол - на широкой стороне, мангал - на другой (если она узкая, то рядом со столом, ближе к забору)
    const int big = Y.a1 >= -Y.a0 ? 1 : -1;
    const float eb = big > 0 ? Y.a1 : -Y.a0, es = big > 0 ? -Y.a0 : Y.a1;
    const float mid = std::max(1.5f, Y.d * 0.5f);
    {
        const float a = big * std::min(eb - 1.1f, G + (eb - G) * 0.5f + 0.2f);
        piece(Y.set, YM_SET, a, mid, 0, 1); seg(Y.sSet, a - 0.5f, mid, a + 0.5f, mid, 0.42f);
    }
    {
        float a = -big * std::max(1.3f, es * 0.6f), n = mid;
        if (es < 2.0f) { a = big * (eb - 0.9f); n = Y.d - 0.7f; }
        piece(Y.grill, YM_MANGAL, a, n, 1, 0); seg(Y.sGrill, a - 0.25f, n, a + 0.25f, n, 0.3f);
        const V2 g = P(a, n); Y.gx = g.x; Y.gz = g.z;
    }
    // место для машины: площадка 3,0 x 5,4 м сбоку от двора, длинной стороной от дома
    // шаг 5.63: в Швейцарии (zone 3) машин нет - ни навеса, ни гаража там не предлагаем
    for (int s = 1; s >= -1 && !Y.carOk && h.zone != 3; s -= 2) {
        const float ca = s > 0 ? Y.a1 + 1.9f : Y.a0 - 1.9f;
        bool ok = true;
        for (float a = -1.3f; a <= 1.31f && ok; a += 0.65f) for (float n = 0.9f; n <= 5.91f && ok; n += 0.7f) ok = fr(ca + a, n);
        if (!ok) continue;
        Y.carOk = true; Y.carA = ca;
        piece(Y.car, YM_PAD, ca, 3.2f, 1, 0); piece(Y.car, YM_CARPORT, ca, 3.2f, 1, 0);
        for (float a : {-1.42f, 1.42f}) for (float n : {0.7f, 5.7f}) seg(Y.sCar, ca + a, n, ca + a, n, 0.1f);
        // шаг 5.62: гараж 3,5 x 6,0 м на том же месте (если рядом свободно чуть больше): стены, ворота наружу от дома, верстак у задней стены
        bool gok = true;
        for (float a = -1.8f; a <= 1.81f && gok; a += 0.6f) for (float n = 0.5f; n <= 6.51f && gok; n += 0.6f) gok = fr(ca + a, n);
        if (gok) {
            Y.garOk = true;
            piece(Y.gar, YM_GARAGE, ca, 3.4f, 1, 0); piece(Y.gdoor, YM_GDOOR, ca, 6.3f, 1, 0);
            const float w = 1.68f, n0 = 0.48f, n1 = 6.32f, dw = 1.25f;
            seg(Y.sGar, ca - w, n0, ca - w, n1, 0.09f); seg(Y.sGar, ca + w, n0, ca + w, n1, 0.09f); seg(Y.sGar, ca - w, n0, ca + w, n0, 0.09f);
            seg(Y.sGar, ca - w, n1, ca - dw, n1, 0.09f); seg(Y.sGar, ca + dw, n1, ca + w, n1, 0.09f);
            seg(Y.sGar, ca - 1.25f, 0.92f, ca + 0.45f, 0.92f, 0.30f);                       // верстак
            seg(Y.sGate, ca - dw, n1, ca + dw, n1, 0.06f);
            const V2 d = P(ca, n1), c = P(ca, 3.6f); Y.dx = d.x; Y.dz = d.z; Y.ix = c.x; Y.iz = c.z;
        }
    }
}

static bool yardNoGrass(float x, float z);
static long long gYardRefund = 0;
static void yardInit() {
    gYardHook = false;
    gYards.assign(gHomes.size(), Yard());
    gYardBits.resize(gHomes.size(), 0); gGarOpen.assign(gHomes.size(), 0.0f);
    for (size_t i = 0; i < gHomes.size(); i++) for (gYRelax = 0; gYRelax < 2 && !gYards[i].ok; gYRelax++) yardBuild(gHomes[i], gYards[i]);
    gYRelax = 0;
    // шаг 5.63: в сохранении мог остаться навес или гараж там, где их больше нет (Швейцария): убрать и вернуть деньги
    gYardRefund = 0;
    for (size_t i = 0; i < gHomes.size(); i++) {
        unsigned& b = gYardBits[i];
        if ((b & 32u) && !gYards[i].carOk) { b &= ~32u; gYardRefund += YOPT[6].price; }
        if ((b & 64u) && !gYards[i].garOk) { b &= ~64u; gYardRefund += YOPT[7].price; }
    }
    gYardHook = true;
    mdl::grassSkip = yardNoGrass;
    printf("YARDS");
    for (const Yard& y : gYards) printf(" %s%.1fx%.1f%s", y.ok ? "" : "-", y.a1 - y.a0, y.d, y.garOk ? "+garage" : y.carOk ? "+car" : "");
    printf("\n");
}

int yardOptions() { return YN; }
bool garagePoint(int i, float& dx, float& dz, float& ix, float& iz) {      // шаг 5.62, для снимков: середина ворот и середина пола гаража
    if (i < 0 || i >= (int)gYards.size() || !gYards[(size_t)i].garOk) return false;
    const Yard& Y = gYards[(size_t)i]; dx = Y.dx; dz = Y.dz; ix = Y.ix; iz = Y.iz;
    return true;
}
void yardSet(int i, unsigned bits) { if (i >= 0 && i < (int)gYardBits.size()) { gYardBits[(size_t)i] = bits; gOwned |= 1u << i; } }     // для снимков: --homeyard
const char* yardName(int k) { return YOPT[std::clamp(k, 0, YN - 1)].name; }
const char* yardSub(int k) { return YOPT[std::clamp(k, 0, YN - 1)].sub; }
int yardPrice(int k) { return YOPT[std::clamp(k, 0, YN - 1)].price; }
bool yardHas(int i, int k) {
    if (i < 0 || i >= (int)gYardBits.size() || k < 0 || k >= YN) return false;
    return k < 3 ? (gYardBits[(size_t)i] & 3u) == YOPT[k].bit : (gYardBits[(size_t)i] & YOPT[k].bit) != 0;
}
bool yardCan(int i, int k) { return i >= 0 && i < (int)gYards.size() && k >= 0 && k < YN && gYards[(size_t)i].ok && (k != 6 || gYards[(size_t)i].carOk) && (k != 7 || gYards[(size_t)i].garOk); }
std::string yardBuy(Shop& shop, int i, int k) {
    if (i < 0 || i >= count() || k < 0 || k >= YN) return "";
    if (!owned(i)) return "Сначала купите дом";
    if (!gYards[(size_t)i].ok) return "Перед этим домом нет места для двора: рядом улица";
    if (k == 6 && !gYards[(size_t)i].carOk) return "Рядом с двором нет места для машины";
    if (k == 7 && !gYards[(size_t)i].garOk) return "Рядом с двором нет места для гаража";
    if (yardHas(i, k)) return "Уже сделано";
    if (shop.money < YOPT[k].price) return "Не хватает денег";
    shop.money -= YOPT[k].price;
    unsigned& b = gYardBits[(size_t)i];
    if (k < 3) b = (b & ~3u) | YOPT[k].bit; else b |= YOPT[k].bit;
    snd::play(snd::CASH, 0.6f); shop.save();
    return std::string(YOPT[k].name) + ": готово, выйдите во двор посмотреть";
}

static bool ySegHit(const std::vector<YSeg>& v, float x, float z, float r) {
    for (const YSeg& s : v) {
        const float dx = s.x1 - s.x0, dz = s.z1 - s.z0, l2 = dx * dx + dz * dz;
        const float t = l2 > 1e-6f ? std::clamp(((x - s.x0) * dx + (z - s.z0) * dz) / l2, 0.0f, 1.0f) : 0.0f;
        if (std::hypot(x - s.x0 - dx * t, z - s.z0 - dz * t) < s.r + r) return true;
    }
    return false;
}
bool yardBlocked(float x, float z, float r) {
    if (!gYardHook) return false;
    for (size_t i = 0; i < gYards.size() && i < gYardBits.size(); i++) {
        const unsigned b = gYardBits[i];
        if (!b || !gYards[i].ok || !owned((int)i)) continue;
        const Home& h = gHomes[i];
        if (std::fabs(x - h.x) > 14.0f || std::fabs(z - h.z) > 14.0f) continue;
        const Yard& Y = gYards[i];
        if ((b & 3u) && ySegHit(Y.sFence, x, z, r)) return true;
        if ((b & 4u) && ySegHit(Y.sBeds, x, z, r)) return true;
        if ((b & 8u) && ySegHit(Y.sSet, x, z, r)) return true;
        if ((b & 16u) && ySegHit(Y.sGrill, x, z, r)) return true;
        if ((b & 64u) && Y.garOk) {                               // гараж стоит на месте навеса; ворота не пускают, пока не поднялись
            if (ySegHit(Y.sGar, x, z, r) || (gGarOpen[i] < 0.8f && ySegHit(Y.sGate, x, z, r))) return true;
        } else if ((b & 32u) && ySegHit(Y.sCar, x, z, r)) return true;
    }
    return false;
}

// шаг 5.62: на площадке под машину и в гараже трава не растёт
static bool yardNoGrass(float x, float z) {
    for (size_t i = 0; i < gYards.size() && i < gYardBits.size(); i++) {
        const unsigned b = gYardBits[i];
        if (!(b & 96u) || !gYards[i].carOk || !owned((int)i)) continue;
        const Home& h = gHomes[i];
        const float dx = x - h.x, dz = z - h.z;
        if (std::fabs(dx) > 16.0f || std::fabs(dz) > 16.0f) continue;
        const float a = dx * h.nz - dz * h.nx - gYards[i].carA, n = dx * h.nx + dz * h.nz;
        const bool gar = (b & 64u) && gYards[i].garOk;
        if (std::fabs(a) < (gar ? 2.8f : 2.2f) && n > 0.1f && n < (gar ? 8.1f : 6.6f)) return true;      // шаг 5.63: с запасом в полметра - пучки у края ложились на бетон въезда
    }
    return false;
}

void submit(Vector3 cam) {
    if (!gYMInit) { for (int i = 0; i < YM_N; i++) gYM[i] = mdl::item(YM_NAME[i]); gYMInit = true; }
    for (size_t i = 0; i < gYards.size() && i < gYardBits.size(); i++) {
        const unsigned b = gYardBits[i];
        if (!b || !gYards[i].ok || !owned((int)i)) continue;
        const Home& h = gHomes[i];
        if (std::hypot(cam.x - h.x, cam.z - h.z) > 110.0f) continue;
        const Yard& Y = gYards[i];
        auto put = [&](const std::vector<YPiece>& v) {
            for (const YPiece& p : v) {
                Matrix m = MatrixIdentity();          // ось x модели -> (ux, uz), ось z -> (-uz, ux)
                m.m0 = p.ux * p.sx; m.m2 = p.uz * p.sx; m.m8 = -p.uz; m.m10 = p.ux; m.m12 = p.x; m.m13 = p.y; m.m14 = p.z;
                mdl::dynAddOut(gYM[p.m], m);
            }
        };
        if (b & 3u) put(Y.fence[(b & 3u) - 1]);
        if (b & 4u) put(Y.beds);
        if (b & 8u) put(Y.set);
        if (b & 16u) put(Y.grill);
        if ((b & 64u) && Y.garOk) {
            // ворота-рольставни: хозяин подошёл или подъехал - полотно сматывается вверх, отошёл - опускается
            const bool nearG = std::hypot(cam.x - Y.dx, cam.z - Y.dz) < 5.2f || std::hypot(cam.x - Y.ix, cam.z - Y.iz) < 3.4f;
            const float step = std::min(GetFrameTime(), 0.05f) * 0.75f;
            gGarOpen[i] = std::clamp(gGarOpen[i] + (nearG ? step : -step), 0.0f, 1.0f);
            put(Y.gar);
            for (const YPiece& p : Y.gdoor) {
                const float sy = 1.0f - 0.93f * gGarOpen[i];
                Matrix m = MatrixIdentity();
                m.m0 = p.ux; m.m2 = p.uz; m.m8 = -p.uz; m.m10 = p.ux; m.m5 = sy; m.m12 = p.x; m.m13 = p.y + 2.12f * (1.0f - sy); m.m14 = p.z;
                mdl::dynAddOut(gYM[p.m], m);
            }
        } else if (b & 32u) put(Y.car);
    }
}

// мангал: подойти и нажать E
static bool yardGrill(Shop& shop, Vector3 player, bool act) {
    for (size_t i = 0; i < gYards.size() && i < gYardBits.size(); i++) {
        if (!(gYardBits[i] & 16u) || !gYards[i].ok || !owned((int)i)) continue;
        if (std::hypot(player.x - gYards[i].gx, player.z - gYards[i].gz) > 1.7f) continue;
        gPrompt = TextFormat("E — пожарить шашлык: %d ₽ на мясо и угли, %d минут", GRILL_PRICE, GRILL_MIN);
        if (act) {
            if (shop.money < GRILL_PRICE) { shop.notify(TextFormat("На мясо и угли нужно %d ₽", GRILL_PRICE), 4.0f); snd::play(snd::WRONG, 0.5f); }
            else {
                shop.money -= GRILL_PRICE;
                if (shop.clockMin + GRILL_MIN < 23 * 60 + 55) shop.clockMin += GRILL_MIN;
                snd::play(snd::CASH, 0.5f); shop.save();
                shop.notify(TextFormat("Шашлык готов: −%d ₽, прошло %d минут. Во дворе пахнет дымком", GRILL_PRICE, GRILL_MIN), 6.0f);
            }
        }
        return true;
    }
    return false;
}

bool yardTest(Shop& shop) {
    const long long keepMoney = shop.money; const float keepClock = shop.clockMin; const unsigned keepOwned = gOwned; const std::vector<unsigned> keepBits = gYardBits;
    int bad = 0, yards = 0, cars = 0, gars = 0, pieces = 0; std::string why;
    for (int i = 0; i < count(); i++) {
        const Home& h = gHomes[(size_t)i]; const Yard& Y = gYards[(size_t)i];
        if (!Y.ok) continue;
        yards++; if (Y.carOk) cars++;
        gOwned = 0; gYardBits[(size_t)i] = 0; shop.money = 1000;
        if (yardBuy(shop, i, 0) != "Сначала купите дом") { bad++; why += " notowned"; }
        gOwned = 1u << i;
        if (yardBuy(shop, i, 0) != "Не хватает денег" || gYardBits[(size_t)i]) { bad++; why += " poor"; }
        shop.money = 1000000;
        for (int k = 0; k < YN; k++) if (yardCan(i, k)) yardBuy(shop, i, k);
        const long long spent = 1000000 - shop.money, want = 38000 + 64000 + 120000 + 12000 + 26000 + 9500 + (Y.carOk ? 85000 : 0) + (Y.garOk ? 320000 : 0);
        if (spent != want) { bad++; why += " price"; }
        if (!yardHas(i, 2) || yardHas(i, 0) || !yardHas(i, 3) || !yardHas(i, 4) || !yardHas(i, 5) || yardHas(i, 6) != Y.carOk || yardHas(i, 7) != Y.garOk) { bad++; why += " bits"; }
        if (yardBuy(shop, i, 5) != "Уже сделано") { bad++; why += " twice"; }
        pieces += (int)(Y.fence[2].size() + Y.beds.size() + Y.set.size() + Y.grill.size() + Y.car.size());
        if (Y.fence[0].size() < 6 || Y.set.empty() || Y.grill.empty()) { bad++; why += " empty"; }
        // от двери через калитку можно выйти; сквозь забор - нельзя
        for (float n = 0.0f; n <= Y.d + 1.0f; n += 0.25f) if (yardBlocked(h.x + h.nx * n, h.z + h.nz * n, 0.3f)) { bad++; why += " gate"; break; }
        const float rx = h.nz, rz = -h.nx, am = (Y.a1 + 0.8f) * 0.5f;
        if (!yardBlocked(h.x + rx * am + h.nx * Y.d, h.z + rz * am + h.nz * Y.d, 0.3f)) { bad++; why += " fence"; }
        if (gCity && !gCity->blocked(h.x + rx * am + h.nx * Y.d, h.z + rz * am + h.nz * Y.d, 0.3f)) { bad++; why += " hook"; }
        if (Y.garOk) {                                               // шаг 5.62: гараж - стены твёрдые, внутри свободно, ворота пускают только поднятые
            gars++;
            const float cax = Y.ix - h.nx * 3.6f, caz = Y.iz - h.nz * 3.6f;          // точка у стены дома на оси гаража
            gGarOpen[(size_t)i] = 0;
            const bool wall = yardBlocked(cax + rx * 1.68f + h.nx * 3.0f, caz + rz * 1.68f + h.nz * 3.0f, 0.3f), in = !yardBlocked(Y.ix, Y.iz, 0.3f), shut = yardBlocked(Y.dx, Y.dz, 0.3f);
            gGarOpen[(size_t)i] = 1;
            const bool open = !yardBlocked(Y.dx, Y.dz, 0.3f);
            gGarOpen[(size_t)i] = 0;
            if (!wall || !in || !shut || !open) { bad++; why += " garage"; }
        }
        // мангал
        shop.money = 1000; shop.clockMin = 15 * 60; gPrompt.clear();
        if (!yardGrill(shop, {Y.gx + 0.9f, 1.7f, Y.gz}, true) || shop.money != 1000 - GRILL_PRICE || std::fabs(shop.clockMin - 15 * 60 - GRILL_MIN) > 0.01f) { bad++; why += " grill"; }
        // сохранение
        const std::string s = save(); const unsigned bits = gYardBits[(size_t)i];
        gOwned = 0; gYardBits.assign(gHomes.size(), 0); load(s);
        if (!owned(i) || gYardBits[(size_t)i] != bits) { bad++; why += " save"; }
        gYardBits[(size_t)i] = 0;
        if (yardBlocked(h.x + rx * am + h.nx * Y.d, h.z + rz * am + h.nz * Y.d, 0.3f)) { bad++; why += " ghost"; }
    }
    if (yards < 4) { bad++; why += " few"; }
    gOwned = keepOwned; gYardBits = keepBits; shop.money = keepMoney; shop.clockMin = keepClock; gPrompt.clear();
    printf("YARDTEST homes=%d yards=%d car_places=%d garages=%d pieces=%d bad=%d%s %s\n", count(), yards, cars, gars, pieces, bad, why.c_str(), bad ? "FAIL" : "PASS");
    fflush(stdout);
    return bad == 0;
}
