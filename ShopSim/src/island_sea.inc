// ShopSim, шаг 5.58: жизнь моря у островов. Включается в island.cpp перед submit().
// На дне - кораллы, губки, водоросли, морские звёзды, якоря, сундуки и затонувший корабль; в воде - стаи рыб трёх пород,
// дельфины, акулы, скаты и кит. Модели - готовые (Quaternius, CC0) и свои, см. tools/make_sea.py и LICENSES.md.
// Движение считается от времени, без состояния: стая ходит по кругу над своим местом, крупные звери - по большим петлям.
namespace sea {
struct Prop { float u, y, v, ang, sc; int kind; };
enum { P_CORAL_A, P_CORAL_B, P_CORAL_C, P_WEED, P_STAR, P_ANCHOR, P_CHEST, P_WRECK, P_N };
static const char* PROP_MODEL[P_N] = {"sea_coral_a", "sea_coral_b", "sea_coral_c", "sea_weed", "sea_star", "sea_anchor", "sea_chest", "sea_wreck"};
enum { C_FISH1, C_FISH2, C_FISH3, C_DOLPHIN, C_SHARK, C_WHALE, C_MANTA, C_N };
static const char* CR_MODEL[C_N] = {"sea_fish1", "sea_fish2", "sea_fish3", "sea_dolphin", "sea_shark", "sea_whale", "sea_manta"};
struct School { float u, v, rad, ph, y; int kind, n; };
static std::vector<Prop> gProps;
static std::vector<School> gSchools;
static int idProp[P_N], idCr[C_N], idSub = -1, idSubCab = -1;
static bool gInit = false;
static V2 gWreck{0, 0};
static int gShown = 0;
static bool gShow = false; static float gShowYaw = 0;       // проверка: все звери в ряд перед камерой
static const float HEAD = 0.0f;              // модели рыб смотрят носом в +z

static unsigned hsh(unsigned a) { a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; a *= 0x846ca68bu; a ^= a >> 16; return a; }
static float rnd(unsigned& s) { s = hsh(s + 0x9e3779b9u); return (s & 0xffffff) / 16777215.0f; }

static void init() {
    if (gInit) return;
    gInit = true;
    for (int k = 0; k < P_N; k++) { idProp[k] = mdl::item(PROP_MODEL[k]); mdl::setShadowProxy(idProp[k], -2); }
    for (int k = 0; k < C_N; k++) { idCr[k] = mdl::item(CR_MODEL[k]); mdl::setShadowProxy(idCr[k], -2); }
    idSub = mdl::item("sea_sub"); idSubCab = mdl::item("sea_sub_in"); mdl::setShadowProxy(idSubCab, -2);
    unsigned s = 5801;
    // затонувший корабль: на глубине к юго-западу от причала, лежит на борту
    for (float off = 70.0f; off < 130.0f; off += 4.0f) { V2 p = ringPt(118.0f, -off); gWreck = p; if (ground(p.x, p.z) < -15.0f) break; }
    gProps.push_back({gWreck.x, ground(gWreck.x, gWreck.z) - 0.5f, gWreck.z, 0.6f, 1.0f, P_WRECK});
    for (int k = 0; k < 3; k++) { float a = 1.0f + k * 2.2f, u = gWreck.x + std::cos(a) * (7.0f + k), v = gWreck.z + std::sin(a) * (7.0f + k);
        gProps.push_back({u, ground(u, v), v, a, 1.0f, k == 0 ? P_CHEST : P_ANCHOR}); }
    // россыпь на дне: гуще на рифах (тёмный камень), на голом песке редкая
    for (int n = 0; n < 90000 && gProps.size() < 6500; n++) {
        float u = -495.0f + rnd(s) * 1190.0f, v = -355.0f + rnd(s) * 710.0f, r1 = rnd(s), r2 = rnd(s), r3 = rnd(s), r4 = rnd(s);
        float g = ground(u, v);
        if (g > -2.6f) continue;
        if (std::hypot(u - gWreck.x, v - gWreck.z) < 9.0f) continue;
        const float reef = reefK(u, v), want = g > -5.0f ? 0.08f : 0.035f + std::clamp((reef - 0.50f) * 4.5f, 0.0f, 0.95f);
        if (r1 > want) continue;
        int kind = r2 < 0.24f ? P_CORAL_A : r2 < 0.44f ? P_CORAL_B : r2 < 0.62f ? P_CORAL_C : r2 < 0.90f ? P_WEED : r2 < 0.985f ? P_STAR : r2 < 0.995f ? P_ANCHOR : P_CHEST;
        float sc = kind == P_WEED ? 0.7f + r3 * 1.3f : kind == P_STAR ? 0.8f + r3 * 0.8f : kind >= P_ANCHOR ? 1.0f : 1.0f + r3 * r3 * 2.8f;
        gProps.push_back({u, g - (kind == P_ANCHOR ? 0.05f : 0.02f), v, r4 * 6.283f, sc, kind});
    }
    // стаи: над рифами, от мелководья у буйков до глубины
    for (int n = 0; n < 4000 && gSchools.size() < 46; n++) {
        float u = -470.0f + rnd(s) * 1140.0f, v = -335.0f + rnd(s) * 670.0f;
        float g = ground(u, v);
        if (g > -3.4f) continue;
        bool close = false;
        for (const School& q : gSchools) if (std::hypot(q.u - u, q.v - v) < 46.0f) close = true;
        if (close) continue;
        School q; q.u = u; q.v = v; q.rad = 5.0f + rnd(s) * 9.0f; q.ph = rnd(s) * 6.283f; q.kind = (int)gSchools.size() % 3;
        q.n = 9 + (int)(rnd(s) * 12.0f); q.y = std::min(g + 1.3f + rnd(s) * std::min(5.0f, -g - 2.4f), SEA - 1.1f);
        gSchools.push_back(q);
    }
    printf("SEA props=%d schools=%d wreck=%.0f %.0f depth=%.1f school0=%.0f %.0f y=%.1f\n", (int)gProps.size(), (int)gSchools.size(), gWreck.x, gWreck.z, ground(gWreck.x, gWreck.z), gSchools.empty() ? 0.0f : gSchools[0].u, gSchools.empty() ? 0.0f : gSchools[0].v, gSchools.empty() ? 0.0f : gSchools[0].y);
}
static void put(int id, float u, float y, float v, float yaw, float pitch, float roll, float sc) {
    if (id < 0) return;
    {   // шаг 5.59: в подлодку, по которой ходит игрок, рыбы не заплывают
        float o[4];
        if (subInside(o)) {
            const float dx = IX + u - o[0], dz = IZ + v - o[1], lz = dx * o[2] + dz * o[3], lx = dx * o[3] - dz * o[2];
            if (std::fabs(lx) < 2.3f && lz > -8.8f && lz < 8.2f && std::fabs(y - gSubY) < 2.4f) return;
        }
    }
    Matrix M = MatrixMultiply(MatrixMultiply(MatrixRotateZ(roll), MatrixRotateX(pitch)), MatrixRotateY(yaw + HEAD));
    if (sc != 1.0f) M = MatrixMultiply(MatrixScale(sc, sc, sc), M);
    mdl::dynAddOut(id, MatrixMultiply(M, MatrixTranslate(IX + u, y, IZ + v)));
    gShown++;
}
// большая петля вокруг обоих островов: эллипс с центром между ними
static V2 loop(float th, float a, float b) { return {70.0f + std::cos(th) * a, std::sin(th) * b}; }
// зверь на петле: скорость м/с, высота над дном (или у поверхности, если top), покачивание
static void cruiser(int kind, float t, float a, float b, float speed, float ph, float sc, int mode, Vector3 cam, float far) {
    const float w = speed / ((a + b) * 0.5f);
    auto at = [&](float tt) { V2 p = loop(ph + tt * w, a, b); return p; };
    V2 p = at(t), q = at(t + 0.5f);
    if (std::hypot(IX + p.x - cam.x, IZ + p.z - cam.z) > far) return;
    const float yaw = std::atan2(q.x - p.x, q.z - p.z);
    float y, pitch = 0, roll = 0, wig = 0;
    if (mode == 0) {                        // дельфин: идёт у поверхности и раз в девять секунд выпрыгивает из воды
        const float cyc = std::fmod(t + ph * 5.0f, 9.0f), s = cyc / 1.5f;
        y = SEA - 0.75f + 0.18f * std::sin(t * 1.9f + ph);
        if (s < 1.0f) { y += 2.3f * std::sin(s * 3.14159f); pitch = -0.75f * std::cos(s * 3.14159f); }
        wig = 0.05f * std::sin(t * 6.0f + ph);
    } else if (mode == 1) {                 // кит: спина время от времени показывается над водой
        y = SEA - 3.3f + 1.5f * std::sin(t * 0.21f + ph); wig = 0.03f * std::sin(t * 0.9f);
    } else {                                // акулы и скаты: над дном
        const float g = std::max(ground(p.x, p.z), ground(q.x, q.z));
        y = std::min(g + (mode == 2 ? 3.0f : 2.2f) + 0.6f * std::sin(t * 0.3f + ph), SEA - 1.6f);
        if (mode == 2) wig = 0.10f * std::sin(t * 2.2f + ph); else roll = 0.22f * std::sin(t * 1.3f + ph);
    }
    put(idCr[kind], p.x, y, p.z, yaw + wig, pitch, roll, sc);
}
static void submit(Vector3 cam, float t, bool under) {
    init();
    gShown = 0;
    // сверху сквозь воду видно только мелкое и близкое; под водой видимость - метров шестьдесят
    const float far = under ? 75.0f : 55.0f;
    for (const Prop& p : gProps) {
        const float dx = IX + p.u - cam.x, dz = IZ + p.v - cam.z, lim = p.kind == P_WRECK ? far + 30.0f : p.kind == P_STAR ? 22.0f : far;
        if (dx * dx + dz * dz > lim * lim) continue;
        if (!under && p.y < SEA - 7.0f && p.kind != P_WRECK) continue;
        Matrix M = MatrixRotateY(p.ang);
        if (p.kind == P_WRECK) M = MatrixMultiply(MatrixRotateZ(0.34f), M);
        if (p.sc != 1.0f) M = MatrixMultiply(MatrixScale(p.sc, p.sc, p.sc), M);
        mdl::dynAddOut(idProp[p.kind], MatrixMultiply(M, MatrixTranslate(IX + p.u, p.y, IZ + p.v)));
    }
    for (size_t i = 0; i < gSchools.size(); i++) {
        const School& q = gSchools[i];
        const float dx = IX + q.u - cam.x, dz = IZ + q.v - cam.z;
        if (dx * dx + dz * dz > (far + 14.0f) * (far + 14.0f)) continue;
        if (!under && q.y < SEA - 5.0f) continue;
        const float dir = i % 2 ? 1.0f : -1.0f, w = dir * 1.25f / q.rad, a = q.ph + t * w;
        const float cu = q.u + std::cos(a) * q.rad, cv = q.v + std::sin(a) * q.rad;
        const float yaw = std::atan2(-std::sin(a) * dir, std::cos(a) * dir);
        const float cy = q.y + 0.5f * std::sin(t * 0.23f + q.ph);
        unsigned s = 977u + (unsigned)i * 131u;
        for (int j = 0; j < q.n; j++) {
            const float r = 0.5f + rnd(s) * 2.6f, b = rnd(s) * 6.283f + t * 0.35f * dir, oy = (rnd(s) - 0.5f) * 1.8f, sc = 0.8f + rnd(s) * 0.9f, ph = rnd(s) * 6.283f;
            const float u = cu + std::cos(b) * r, v = cv + std::sin(b) * r * 0.6f;
            const float y = std::clamp(cy + oy + 0.12f * std::sin(t * 1.4f + ph), ground(u, v) + 0.4f, SEA - 0.5f);
            put(idCr[q.kind], u, y, v, yaw + 0.16f * std::sin(t * 7.0f + ph), 0.05f * std::sin(t * 1.1f + ph), 0, sc);
        }
    }
    if (gShow) {                            // звери смотрят вправо от камеры
        const float fx = std::sin(gShowYaw), fz = -std::cos(gShowYaw), rx = -fz, rz = fx;
        static const float D[C_N] = {1.6f, 1.6f, 1.6f, 5.0f, 6.0f, 26.0f, 7.0f}, R[C_N] = {-1.0f, 0.0f, 1.0f, -3.6f, 0.5f, 0.0f, 5.0f}, H[C_N] = {-0.5f, -0.5f, -0.5f, 0.5f, -1.6f, 5.0f, 1.0f};
        for (int k = 0; k < C_N; k++) put(idCr[k], cam.x - IX + fx * D[k] + rx * R[k], cam.y + H[k], cam.z - IZ + fz * D[k] + rz * R[k], std::atan2(rx, rz), 0, 0, 1.0f);
    }
    if (!under && idSub >= 0) {             // вывеска морского проката: жёлтая подлодка на террасе
        const Layout& L = layout();
        if (std::hypot(IX + L.subSign.x - cam.x, IZ + L.subSign.z - cam.z) < 260.0f)
            mdl::dynAddOut(idSub, MatrixMultiply(MatrixMultiply(MatrixScale(0.52f, 0.52f, 0.52f), MatrixRotateY(std::atan2(std::cos(L.subSignAng), std::sin(L.subSignAng)) + 1.5708f)), MatrixTranslate(IX + L.subSign.x, 5.32f, IZ + L.subSign.z)));
    }
    const float big = under ? 110.0f : 420.0f;
    for (int k = 0; k < 5; k++) cruiser(C_DOLPHIN, t + k * 1.3f, 505.0f + (k % 2) * 6.0f, 290.0f + (k % 3) * 4.0f, 5.2f, 0.4f + (k / 3) * 3.1f, 1.0f, 0, cam, big);
    cruiser(C_WHALE, t, 820.0f, 560.0f, 2.6f, 2.0f, 1.0f, 1, cam, 900.0f);
    for (int k = 0; k < 3; k++) cruiser(C_SHARK, t, 440.0f + k * 22.0f, 262.0f + k * 14.0f, 2.4f + k * 0.3f, 1.0f + k * 2.1f, 1.0f, 2, cam, big);
    for (int k = 0; k < 3; k++) cruiser(C_MANTA, -t, 462.0f + k * 15.0f, 280.0f - k * 9.0f, 1.9f, 0.3f + k * 2.0f, 1.0f, 3, cam, big);
    {   // акула кружит над затонувшим кораблём
        const float a = t * 0.16f, u = gWreck.x + std::cos(a) * 15.0f, v = gWreck.z + std::sin(a) * 15.0f;
        if (std::hypot(IX + u - cam.x, IZ + v - cam.z) < big) put(idCr[C_SHARK], u, ground(gWreck.x, gWreck.z) + 5.0f, v, std::atan2(-std::sin(a), std::cos(a)) + 0.10f * std::sin(t * 2.0f), 0, 0, 1.15f);
    }
}
}  // namespace sea
void seaShow(float yaw) { sea::gShow = true; sea::gShowYaw = yaw; }
int seaCount(int what) { sea::init(); return what == 0 ? (int)sea::gProps.size() : what == 1 ? (int)sea::gSchools.size() : sea::gShown; }
