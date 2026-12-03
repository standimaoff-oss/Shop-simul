// Шаг 5.28: туристические острова Исла-Дорада и Исла-Перла - сетка. Берег, дно, пляж, полоса и аэровокзал-навес,
// главная улица с площадью и фонтаном, набережная, три магазина (стены с проёмами строит Shop, здесь - пояс, карниз,
// маркизы), отель, пять вилл с террасами и бассейнами, пляжный бар, причал, мост на малый остров, маяк, пальмы, лежаки.
// Размеры и расстановка - island.h / island.cpp. Вывески, окна, листья пальм - атлас island_atlas.png (tools/make_island.py).
void buildIsland(City& city, MeshBuilder& mb) {
    using namespace isl;
    if (city.islBld0 < 0) return;
    const Layout& L = layout();
    const Frame F0(IX, IZ, 0);
    const Color stucco = rgb(250, 246, 236), cream = rgb(240, 228, 204), stone = rgb(226, 214, 192), wood = rgb(176, 132, 84), darkWood = rgb(112, 78, 48);
    const Color terra = rgb(255, 255, 255), black = rgb(34, 36, 40), cGlass = {150, 204, 226, 62}, cWater = {96, 200, 226, 96};
    auto W = [&](float u, float y, float v) { return Vector3{IX + u, y, IZ + v}; };
    // кусок атласа на вертикальной плоскости: c - середина, face - куда смотрит (угол), w x h
    auto sgF = [&](const IslUV& t, const Frame& F, float lf, float y, float lr, float faceF, float faceR, float w, float h) {
        Vector3 n = Vector3Normalize(F.dir(faceF, 0, faceR)), c = F.at(lf, y, lr);
        Vector3 r = {n.z, 0, -n.x};
        Vector3 a = {c.x - r.x * w / 2, c.y - h / 2, c.z - r.z * w / 2}, b = {c.x + r.x * w / 2, c.y - h / 2, c.z + r.z * w / 2};
        mb.set(L_3D, M_ISLAND, WHITE);
        mb.quad(a, b, {b.x, b.y + h, b.z}, {a.x, a.y + h, a.z}, {t.u0, t.v1}, {t.u1, t.v1}, {t.u1, t.v0}, {t.u0, t.v0}, n);
    };
    auto bxF = [&](const Frame& F, float f0, float r0, float f1, float r1, float y0, float y1, int mat, Color c, float uvS = 2.0f, bool bottom = false) {
        mb.set(L_3D, mat, c);
        mb.box(F, f0, y0, r0, f1, y1, r1, uvS, bottom);
    };
    auto flatF = [&](const Frame& F, int layer, int mat, Color c, float f0, float r0, float f1, float r1, float y, float uvS, bool up = true) {
        mb.set(layer, mat, c);
        Vector3 p0 = F.at(f0, y, r0), p1 = F.at(f1, y, r0), p2 = F.at(f1, y, r1), p3 = F.at(f0, y, r1);
        mb.quad(p0, p1, p2, p3, {p0.x / uvS, p0.z / uvS}, {p1.x / uvS, p1.z / uvS}, {p2.x / uvS, p2.z / uvS}, {p3.x / uvS, p3.z / uvS}, {0, up ? 1.0f : -1.0f, 0});
    };
    auto atlasFlat = [&](const IslUV& t, const Frame& F, float f0, float r0, float f1, float r1, float y) {
        mb.set(L_3D, M_ISLAND, WHITE);
        mb.quad(F.at(f0, y, r0), F.at(f1, y, r0), F.at(f1, y, r1), F.at(f0, y, r1), {t.u0, t.v0}, {t.u1, t.v0}, {t.u1, t.v1}, {t.u0, t.v1}, UP);
    };
    auto cone = [&](const IslUV& t, Vector3 apex, float rimY, float rad, int n, float rot = 0) {     // зонт или соломенная крыша
        mb.set(L_3D, M_ISLAND, WHITE);
        for (int i = 0; i < n; i++) {
            float a0 = rot + 6.2831853f * i / n, a1 = rot + 6.2831853f * (i + 1) / n;
            Vector3 p0 = {apex.x + std::cos(a0) * rad, rimY, apex.z + std::sin(a0) * rad}, p1 = {apex.x + std::cos(a1) * rad, rimY, apex.z + std::sin(a1) * rad};
            mb.tri(p0, p1, apex, {t.u0, t.v1}, {t.u1, t.v1}, {(t.u0 + t.u1) * 0.5f, t.v0}, UP);
        }
    };
    // четырёхскатная крыша из черепицы: карниз y0 по прямоугольнику, конёк вдоль длинной стороны r
    auto hip = [&](const Frame& F, float f0, float r0, float f1, float r1, float y0, float rise) {
        float in = (f1 - f0) * 0.5f, fm = (f0 + f1) * 0.5f;
        Vector3 a = F.at(f0, y0, r0), b = F.at(f1, y0, r0), c = F.at(f1, y0, r1), d = F.at(f0, y0, r1);
        Vector3 e = F.at(fm, y0 + rise, r0 + in), g = F.at(fm, y0 + rise, r1 - in);
        const float s = 1.6f; float sl = std::hypot(in, rise) / s, len = (r1 - r0) / s;
        mb.set(L_3D, M_ISL_ROOF, terra);
        mb.quad(d, a, e, g, {len, 0}, {0, 0}, {in / s, sl}, {len - in / s, sl}, UP);
        mb.quad(b, c, g, e, {0, 0}, {len, 0}, {len - in / s, sl}, {in / s, sl}, UP);
        mb.tri(a, b, e, {0, 0}, {2 * in / s, 0}, {in / s, sl}, UP);
        mb.tri(c, d, g, {0, 0}, {2 * in / s, 0}, {in / s, sl}, UP);
    };
    RNG rng(52801);

    // ---- земля: пляж, дно, трава
    {
        const float CS = 4.0f, U0 = -500, V0 = -360; const int NX = 300, NZ = 180;        // шаг 5.58: дно шире и без дыр на глубине
        std::vector<float> hh((size_t)(NX + 1) * (NZ + 1));
        for (int j = 0; j <= NZ; j++) for (int i = 0; i <= NX; i++) hh[(size_t)j * (NX + 1) + i] = ground(U0 + i * CS, V0 + j * CS);
        auto Hc = [&](int i, int j) { return hh[(size_t)std::clamp(j, 0, NZ) * (NX + 1) + std::clamp(i, 0, NX)]; };
        auto col = [&](float h) {
            if (h > -0.08f) return rgb(244, 232, 196);
            if (h > -0.42f) { float k = (h + 0.42f) / 0.34f; return rgb((int)(206 + 38 * k), (int)(188 + 44 * k), (int)(148 + 48 * k)); }
            if (h > -1.6f) return rgb(206, 188, 148);
            if (h > -6.0f) return rgb(188, 180, 150);
            { float k = std::min(1.0f, (-h - 6.0f) / 14.0f); return rgb((int)(188 - 46 * k), (int)(180 - 26 * k), (int)(150 - 6 * k)); }
        };
        auto nrm = [&](int i, int j) { return Vector3Normalize({(Hc(i - 1, j) - Hc(i + 1, j)) / (2 * CS), 1.0f, (Hc(i, j - 1) - Hc(i, j + 1)) / (2 * CS)}); };
        mb.set(L_GROUND, M_ISL_SAND, WHITE);
        for (int j = 0; j < NZ; j++)
            for (int i = 0; i < NX; i++) {
                float h00 = Hc(i, j), h10 = Hc(i + 1, j), h01 = Hc(i, j + 1), h11 = Hc(i + 1, j + 1);
                float u0 = U0 + i * CS, v0 = V0 + j * CS, u1 = u0 + CS, v1 = v0 + CS;
                Vector3 A = W(u0, h00, v0), B = W(u0, h01, v1), C = W(u1, h11, v1), D = W(u1, h10, v0);
                Vector2 ta = {u0 / 3, v0 / 3}, tb = {u0 / 3, v1 / 3}, tc = {u1 / 3, v1 / 3}, td = {u1 / 3, v0 / 3};
                Vector3 na = nrm(i, j), nb = nrm(i, j + 1), nc = nrm(i + 1, j + 1), nd = nrm(i + 1, j);
                // шаг 5.58: на рифах песок сменяется тёмным камнем
                auto colR = [&](float h, float u, float v) { Color c = col(h); if (h > -5.0f) return c; float r = std::clamp((isl::reefK(u, v) - 0.56f) * 6.0f, 0.0f, 1.0f);
                    return rgb((int)(c.r + (104 - c.r) * r), (int)(c.g + (110 - c.g) * r), (int)(c.b + (104 - c.b) * r)); };
                const Color c00 = colR(h00, u0, v0), c01 = colR(h01, u0, v1), c11 = colR(h11, u1, v1), c10 = colR(h10, u1, v0);
                mb.triN(A, B, C, na, nb, nc, ta, tb, tc, c00, c01, c11);
                mb.triN(A, C, D, na, nc, nd, ta, tc, td, c00, c11, c10);
            }
        mb.set(L_GREEN, M_GRASS, rgb(236, 250, 226));
        for (int k = 0; k < 180; k++) {
            V2 a = ringPt(k * 2.0f, 22), b = ringPt(k * 2.0f + 2.0f, 22);
            mb.tri(W(0, 0, 0), W(a.x, 0, a.z), W(b.x, 0, b.z), {0, 0}, {a.x / 4, a.z / 4}, {b.x / 4, b.z / 4}, UP);
            float t0 = k * 2.0f * 0.01745329f, t1 = (k + 1) * 2.0f * 0.01745329f, r0 = rIslet(t0) - 20, r1 = rIslet(t1) - 20;
            Vector2 p = {C2U + std::cos(t0) * r0, C2V + std::sin(t0) * r0}, q = {C2U + std::cos(t1) * r1, C2V + std::sin(t1) * r1};
            mb.tri(W(C2U, 0, C2V), W(p.x, 0, p.y), W(q.x, 0, q.y), {C2U / 4, C2V / 4}, {p.x / 4, p.y / 4}, {q.x / 4, q.y / 4}, UP);
        }
    }
    // ---- взлётная полоса и перрон
    flatF(F0, L_ROAD, M_ASPHALT, rgb(206, 206, 210), RW_U0, RW_V - RW_HW, RW_U1, RW_V + RW_HW, 0, 5.0f);
    flatF(F0, L_ROAD, M_ASPHALT, rgb(222, 220, 216), AP_U0, AP_V0, AP_U1, AP_V1, 0, 5.0f);
    mb.set(L_MARK, M_WHITE, rgb(240, 240, 236));
    for (float u = RW_U0 + 40; u < RW_U1 - 40; u += 24) mb.quad(W(u, 0, RW_V - 0.25f), W(u + 12, 0, RW_V - 0.25f), W(u + 12, 0, RW_V + 0.25f), W(u, 0, RW_V + 0.25f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
    for (float e : {RW_U0 + 6.0f, RW_U1 - 18.0f}) for (int k = 0; k < 6; k++) { float v = RW_V - 7.5f + k * 2.7f; mb.quad(W(e, 0, v), W(e + 12, 0, v), W(e + 12, 0, v + 1.2f), W(e, 0, v + 1.2f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); }
    for (float v : {RW_V - RW_HW + 0.4f, RW_V + RW_HW - 0.6f}) mb.quad(W(RW_U0, 0, v), W(RW_U1, 0, v), W(RW_U1, 0, v + 0.2f), W(RW_U0, 0, v + 0.2f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
    mb.set(L_MARK, M_WHITE, rgb(240, 196, 40));
    mb.quad(W(TERM_U - 0.1f, 0, AP_V0), W(TERM_U + 0.1f, 0, AP_V0), W(TERM_U + 0.1f, 0, AP_V1 - 6), W(TERM_U - 0.1f, 0, AP_V1 - 6), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
    {   // ветроуказатель
        bxF(F0, 60.0f, -52.1f, 60.1f, -52.0f, 0, 6.0f, M_WHITE, rgb(230, 230, 230));
        mb.set(L_3D, M_WHITE, rgb(240, 120, 30));
        for (int i = 0; i < 6; i++) { float a0 = i * 1.0472f, a1 = a0 + 1.0472f;
            mb.quad(W(60.1f, 5.6f + std::sin(a0) * 0.3f, -52.05f + std::cos(a0) * 0.3f), W(60.1f, 5.6f + std::sin(a1) * 0.3f, -52.05f + std::cos(a1) * 0.3f),
                    W(62.0f, 5.5f + std::sin(a1) * 0.14f, -52.05f + std::cos(a1) * 0.14f), W(62.0f, 5.5f + std::sin(a0) * 0.14f, -52.05f + std::cos(a0) * 0.14f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, std::sin(a0 + 0.5f), std::cos(a0 + 0.5f)}); }
    }
    // ---- дорожки и настилы
    for (size_t pi = 0; pi < L.paths.size(); pi++) {
        const Path& p = L.paths[pi];
        std::vector<V2> w; for (V2 q : p.pts) w.push_back({IX + q.x, IZ + q.z});
        if (p.kind == 0) {
            mb.set(L_HARD, M_CONCRETE, rgb(214, 204, 186)); strip(mb, w, p.w + 0.5f, 3.0f, true);
            mb.set(L_PATH, M_PAVERS, pi == 0 ? rgb(250, 238, 220) : rgb(240, 226, 206)); strip(mb, w, p.w, 2.5f, true);
            continue;
        }
        const bool bridge = std::fabs(p.pts[0].x - L.bridgeA.x) < 0.1f;
        for (size_t i = 0; i + 1 < w.size(); i++) {
            float dx = w[i + 1].x - w[i].x, dz = w[i + 1].z - w[i].z, len = std::hypot(dx, dz), hw = p.w * 0.5f;
            Frame F(w[i].x, w[i].z, std::atan2(dz, dx));
            bxF(F, -0.4f, -hw, len + 0.4f, hw, DECK - 0.12f, DECK, M_WOOD, wood, 1.2f, true);
            for (float s = 1.0f; s < len; s += 4.5f)
                for (float side : {-1.0f, 1.0f}) {
                    Vector3 q = F.at(s, 0, side * (hw - 0.1f));
                    float g = ground(q.x - IX, q.z - IZ);
                    mb.set(L_3D, M_WOOD, darkWood);
                    mb.cyl(F, s, side * (hw - 0.1f), std::min(g, DECK - 0.5f) - 0.3f, bridge ? DECK + 1.0f : DECK + (std::fmod(s, 9.0f) < 4.5f ? 0.55f : 0.0f), 0.11f, 0.11f, 6, 1.0f, true);
                }
            if (bridge) for (float side : {-1.0f, 1.0f}) for (float y : {0.55f, 1.0f}) { mb.set(L_3D, M_WOOD, darkWood); mb.beam(F.at(0, DECK + y, side * (hw - 0.1f)), F.at(len, DECK + y, side * (hw - 0.1f)), 0.07f, 0.07f); }
        }
    }
    // площадь с фонтаном
    mb.set(L_FOOT, M_PAVING, rgb(246, 234, 214));
    for (int k = 0; k < 36; k++) { float a0 = k * 0.174533f, a1 = a0 + 0.174533f; Vector3 c = W(PASEO_U, 0, PLAZA_V), p = W(PASEO_U + std::cos(a0) * PLAZA_R, 0, PLAZA_V + std::sin(a0) * PLAZA_R), q = W(PASEO_U + std::cos(a1) * PLAZA_R, 0, PLAZA_V + std::sin(a1) * PLAZA_R);
        mb.tri(c, p, q, {c.x / 2.5f, c.z / 2.5f}, {p.x / 2.5f, p.z / 2.5f}, {q.x / 2.5f, q.z / 2.5f}, UP); }
    {
        Frame F(IX + L.fountain.x, IZ + L.fountain.z, 0);
        mb.set(L_3D, M_ISL_WALL, stone); mb.cyl(F, 0, 0, 0, 0.55f, 3.3f, 3.3f, 20, 2.0f, true);
        mb.set(L_3D, M_ISLAND, WHITE);
        for (int k = 0; k < 20; k++) { float a0 = k * 0.314159f, a1 = a0 + 0.314159f; float uc = (IT_POOL.u0 + IT_POOL.u1) * 0.5f, vc = (IT_POOL.v0 + IT_POOL.v1) * 0.5f, ur = (IT_POOL.u1 - IT_POOL.u0) * 0.5f, vr = (IT_POOL.v1 - IT_POOL.v0) * 0.5f;
            mb.tri(F.at(0, 0.56f, 0), F.at(std::cos(a0) * 2.95f, 0.56f, std::sin(a0) * 2.95f), F.at(std::cos(a1) * 2.95f, 0.56f, std::sin(a1) * 2.95f), {uc, vc}, {uc + std::cos(a0) * ur, vc + std::sin(a0) * vr}, {uc + std::cos(a1) * ur, vc + std::sin(a1) * vr}, UP); }
        mb.set(L_3D, M_ISL_WALL, rgb(246, 238, 222));
        mb.cyl(F, 0, 0, 0.55f, 1.7f, 0.42f, 0.32f, 10, 1.0f, true); mb.cyl(F, 0, 0, 1.7f, 1.95f, 0.4f, 1.5f, 14, 1.0f, true);
        mb.cyl(F, 0, 0, 1.95f, 2.9f, 0.24f, 0.18f, 8, 1.0f, true); mb.cyl(F, 0, 0, 2.9f, 3.08f, 0.22f, 0.75f, 12, 1.0f, true);
        mb.set(L_3D, M_GLASS, cWater);
        for (int k = 0; k < 8; k++) { float a = k * 0.7854f; Vector3 top = F.at(std::cos(a) * 1.45f, 1.93f, std::sin(a) * 1.45f), bot = F.at(std::cos(a) * 2.2f, 0.58f, std::sin(a) * 2.2f); Vector3 s = F.dir(-std::sin(a) * 0.12f, 0, std::cos(a) * 0.12f);
            mb.quad({top.x - s.x, top.y, top.z - s.z}, {top.x + s.x, top.y, top.z + s.z}, {bot.x + s.x, bot.y, bot.z + s.z}, {bot.x - s.x, bot.y, bot.z - s.z}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); }
    }
    // ---- магазины: пояс под вывеску, карниз, маркиза над входом, кадки с цветами
    for (int i = 0; i < NSHOP; i++) {
        const ShopDef& s = SHOPS[i];
        const float H = s.ceil;
        bxF(F0, s.u0 - 0.3f, s.v0 - 0.3f, s.u1 + 0.3f, s.v1 + 0.3f, H + 0.005f, H + 1.05f, M_ISL_WALL, stucco, 3.0f, true);
        bxF(F0, s.u0 - 0.42f, s.v0 - 0.42f, s.u1 + 0.42f, s.v1 + 0.42f, H + 0.98f, H + 1.14f, M_ISL_ROOF, terra, 1.6f, true);
        for (float cu : {s.u0, s.u1}) for (float cv : {s.v0, s.v1}) bxF(F0, cu - 0.34f, cv - 0.34f, cu + 0.34f, cv + 0.34f, 0, H + 0.01f, M_ISL_WALL, cream, 3.0f);
        const float ue = s.door == 0 ? s.u1 : s.u0, sg = s.door == 0 ? 1.0f : -1.0f;
        const IslUV& aw = i == 0 ? IT_AWN1 : i == 1 ? IT_AWN0 : IT_AWN2;
        mb.set(L_3D, M_ISLAND, WHITE);
        int n = std::max(1, (int)std::lround((s.v1 - s.v0) / 4.5f));
        for (int k = 0; k < n; k++) {
            float v0 = s.v0 + (s.v1 - s.v0) * k / n, v1 = s.v0 + (s.v1 - s.v0) * (k + 1) / n;
            mb.quad(W(ue + sg * 0.3f, H - 0.02f, v0), W(ue + sg * 0.3f, H - 0.02f, v1), W(ue + sg * 1.7f, H - 0.62f, v1), W(ue + sg * 1.7f, H - 0.62f, v0), {aw.u0, aw.v0}, {aw.u1, aw.v0}, {aw.u1, aw.v1}, {aw.u0, aw.v1}, UP);
            mb.quad(W(ue + sg * 1.7f, H - 0.62f, v0), W(ue + sg * 1.7f, H - 0.62f, v1), W(ue + sg * 1.7f, H - 0.86f, v1), W(ue + sg * 1.7f, H - 0.86f, v0), {aw.u0, aw.v0}, {aw.u1, aw.v0}, {aw.u1, aw.v1}, {aw.u0, aw.v1}, {sg, 0, 0});
        }
        for (float pv : {s.v0 + 0.5f, s.v1 - 0.5f}) {
            Frame Fp(IX + ue + sg * 0.9f, IZ + pv, 0);
            bxF(Fp, -0.3f, -0.3f, 0.3f, 0.3f, 0, 0.5f, M_CONCRETE, stone, 1.0f);
            mb.set(L_3D, M_WHITE, WHITE);
            for (int k = 0; k < 5; k++) flowerTuft(mb, Fp, rng.range(-0.2f, 0.2f), rng.range(-0.2f, 0.2f), 0.5f, rng.range(0.3f, 0.5f), rgb(50, 120, 50), k % 2 ? rgb(230, 60, 120) : rgb(250, 200, 60));
        }
        city.buildings[city.islBld0 + i].height = H + 1.14f;
    }
    // ---- виллы
    auto lounger = [&](float u, float v, float ang, Color cushion) {
        float g = std::max(0.0f, ground(u, v));
        Frame F(IX + u, IZ + v, ang, 1, g);
        bxF(F, -0.95f, -0.32f, 0.45f, 0.32f, 0.2f, 0.28f, M_WOOD, wood, 1.0f, true);
        bxF(F, -0.95f, -0.3f, 0.45f, 0.3f, 0.28f, 0.36f, M_WHITE, cushion, 1.0f);
        mb.set(L_3D, M_WHITE, cushion);
        mb.quad(F.at(-0.95f, 0.36f, -0.3f), F.at(-0.95f, 0.36f, 0.3f), F.at(-1.5f, 0.82f, 0.3f), F.at(-1.5f, 0.82f, -0.3f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0.6f, 0.8f, 0));
        mb.set(L_3D, M_WOOD, wood);
        mb.quad(F.at(-0.95f, 0.28f, 0.3f), F.at(-0.95f, 0.28f, -0.3f), F.at(-1.53f, 0.76f, -0.3f), F.at(-1.53f, 0.76f, 0.3f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-0.6f, -0.8f, 0));
        for (float lf : {-0.85f, 0.35f}) for (float lr : {-0.28f, 0.28f}) bxF(F, lf - 0.03f, lr - 0.03f, lf + 0.03f, lr + 0.03f, 0, 0.2f, M_WOOD, darkWood, 1.0f);
    };
    auto parasol = [&](float u, float v, int kind) {
        float g = std::max(0.0f, ground(u, v));
        Frame F(IX + u, IZ + v, 0, 1, g);
        mb.set(L_3D, M_WHITE, rgb(236, 236, 232)); mb.cyl(F, 0, 0, 0, 2.5f, 0.035f, 0.035f, 6, 1.0f, false);
        cone(kind == 0 ? IT_PARA0 : kind == 1 ? IT_PARA1 : IT_PARA2, {IX + u, g + 2.62f, IZ + v}, g + 2.12f, 1.55f, 8, u);
    };
    auto pool = [&](const Frame& F, float f0, float r0, float f1, float r1) {
        bxF(F, f0, r0, f1, r1, 0, 0.32f, M_ISL_WALL, stucco, 2.0f);
        atlasFlat(IT_POOL, F, f0 + 0.3f, r0 + 0.3f, f1 - 0.3f, r1 - 0.3f, 0.325f);
        mb.set(L_3D, M_GLASS, cWater);
        mb.quad(F.at(f0 + 0.3f, 0.34f, r0 + 0.3f), F.at(f1 - 0.3f, 0.34f, r0 + 0.3f), F.at(f1 - 0.3f, 0.34f, r1 - 0.3f), F.at(f0 + 0.3f, 0.34f, r1 - 0.3f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
    };
    static const IslUV* VNAME[NVILLA] = {&IT_VILLA0, &IT_VILLA1, &IT_VILLA2, &IT_VILLA3, &IT_VILLA4};
    for (int k = 0; k < NVILLA; k++) {
        const Villa& h = L.villas[k];
        Frame F(IX + h.u, IZ + h.v, h.ang);
        const float hd = h.hd, hw = h.hw, w = 0.3f, H = 3.1f;
        const Color inner = rgb(248, 242, 230);
        // стены первого этажа
        bxF(F, -hd, -hw, hd, -hw + w, 0, H, M_ISL_WALL, stucco, 3.0f);
        bxF(F, -hd, hw - w, hd, hw, 0, H, M_ISL_WALL, stucco, 3.0f);
        bxF(F, -hd, -hw + w, -hd + w, -0.7f, 0, H, M_ISL_WALL, stucco, 3.0f);
        bxF(F, -hd, 0.7f, -hd + w, hw - w, 0, H, M_ISL_WALL, stucco, 3.0f);
        bxF(F, -hd, -0.7f, -hd + w, 0.7f, 2.2f, H, M_ISL_WALL, stucco, 3.0f, true);
        // сторона к морю: стекло между простенками
        bxF(F, hd - w, -hw + w, hd, hw - w, 2.5f, H, M_ISL_WALL, stucco, 3.0f, true);
        bxF(F, hd - w, -hw + w, hd, hw - w, 0, 0.1f, M_ISL_WALL, stucco, 3.0f);
        int nb = (int)std::lround((2 * hw - 2 * w) / 3.3f);
        for (int j = 0; j <= nb; j++) {
            float r = -hw + w + (2 * hw - 2 * w) * j / nb;
            if (j > 0 && j < nb) bxF(F, hd - w, r - 0.12f, hd, r + 0.12f, 0.1f, 2.5f, M_ISL_WALL, stucco, 3.0f);
            if (j < nb) { float r1 = -hw + w + (2 * hw - 2 * w) * (j + 1) / nb; mb.set(L_3D, M_GLASS, cGlass);
                mb.quad(F.at(hd - 0.15f, 0.1f, r), F.at(hd - 0.15f, 0.1f, r1), F.at(hd - 0.15f, 2.5f, r1), F.at(hd - 0.15f, 2.5f, r), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0)); }
        }
        // внутренняя отделка (светлая, под лампами), пол, потолок
        auto in = [&](float f0, float r0, float f1, float r1, float y0, float y1, float nf, float nr) {
            mb.set(L_3D, M_INT_FLAT, inner);
            if ((f1 - f0) * nr - (r1 - r0) * nf < 0) { std::swap(f0, f1); std::swap(r0, r1); }       // лицом в комнату (отступ 3 см: у буфера глубины телефонов мало точности)
            mb.quad(F.at(f0, y0, r0), F.at(f1, y0, r1), F.at(f1, y1, r1), F.at(f0, y1, r0), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(nf, 0, nr));
        };
        in(-hd + w, -hw + w + 0.03f, hd - w, -hw + w + 0.03f, 0, 2.9f, 0, 1); in(-hd + w, hw - w - 0.03f, hd - w, hw - w - 0.03f, 0, 2.9f, 0, -1);
        in(-hd + w + 0.03f, -hw + w, -hd + w + 0.03f, -0.7f, 0, 2.9f, 1, 0); in(-hd + w + 0.03f, 0.7f, -hd + w + 0.03f, hw - w, 0, 2.9f, 1, 0);
        in(-hd + w + 0.03f, -0.7f, -hd + w + 0.03f, 0.7f, 2.2f, 2.9f, 1, 0); in(hd - w - 0.03f, -hw + w, hd - w - 0.03f, hw - w, 2.5f, 2.9f, -1, 0);
        flatF(F, L_3D, M_INT_PARQUET, WHITE, -hd + 0.02f, -hw + w, hd - w, hw - w, FLOOR, 1.6f);
        flatF(F, L_3D, M_INT_FLAT, rgb(252, 250, 244), -hd + w, -hw + w, hd - w, hw - w, 2.9f, 2.0f, false);
        for (float lr : {-hw * 0.45f, hw * 0.45f}) bxF(F, -0.3f, lr - 0.3f, 0.3f, lr + 0.3f, 2.86f, 2.9f, M_INT_LIGHT, WHITE, 1.0f, true);
        // мебель
        for (int i = 0; i < NFURN; i++) {
            const Furn& q = FURN[i];
            if (q.kind != 3 && furnModels()) continue;          // шаг 5.36: кровать, диван, столы и шкаф - модели (island_furn.inc)
            switch (q.kind) {
            case 0: bxF(F, q.f0, q.r0, q.f1, q.r1, FLOOR, 0.32f, M_INT_WOOD, WHITE, 1.0f); bxF(F, q.f0 + 0.05f, q.r0 + 0.05f, q.f1 - 0.05f, q.r1 - 0.05f, 0.32f, q.h, M_INT_FLAT, rgb(250, 250, 250), 1.0f);
                    bxF(F, q.f0 + 0.1f, q.r0 + 0.2f, q.f0 + 0.55f, q.r1 - 0.2f, q.h, q.h + 0.12f, M_INT_FLAT, rgb(120, 190, 210), 1.0f);
                    bxF(F, q.f0 - 0.06f, q.r0, q.f0 + 0.02f, q.r1, FLOOR, 1.1f, M_INT_WOOD, WHITE, 1.0f); break;
            case 1: bxF(F, q.f0, q.r0, q.f1, q.r1, FLOOR, 0.42f, M_INT_FLAT, rgb(214, 204, 186), 1.0f); bxF(F, q.f0, q.r0, q.f0 + 0.22f, q.r1, 0.42f, q.h, M_INT_FLAT, rgb(204, 194, 176), 1.0f);
                    for (float e : {q.r0, q.r1 - 0.2f}) bxF(F, q.f0, e, q.f1, e + 0.2f, 0.42f, 0.62f, M_INT_FLAT, rgb(204, 194, 176), 1.0f);
                    bxF(F, q.f0 + 0.3f, -0.3f, q.f1 - 0.1f, 0.3f, 0.42f, 0.52f, M_INT_FLAT, rgb(40, 120, 150), 1.0f); break;
            case 2: bxF(F, q.f0, q.r0, q.f1, q.r1, q.h - 0.05f, q.h, M_INT_WOOD, WHITE, 1.0f, true);
                    for (float lf : {q.f0 + 0.06f, q.f1 - 0.06f}) for (float lr : {q.r0 + 0.06f, q.r1 - 0.06f}) bxF(F, lf - 0.03f, lr - 0.03f, lf + 0.03f, lr + 0.03f, FLOOR, q.h - 0.05f, M_INT_FLAT, rgb(60, 60, 64), 1.0f); break;
            case 3: bxF(F, q.f0, q.r0, q.f1, q.r1, FLOOR, q.h - 0.04f, M_INT_FLAT, rgb(246, 246, 244), 1.0f); bxF(F, q.f0, q.r0, q.f1, q.r1 + 0.03f, q.h - 0.04f, q.h, M_INT_FLAT, rgb(50, 52, 58), 1.0f);
                    bxF(F, q.f0 + 0.4f, q.r0, q.f1 - 0.4f, q.r0 + 0.34f, 1.5f, 2.2f, M_INT_FLAT, rgb(246, 246, 244), 1.0f, true); break;
            default: bxF(F, q.f0, q.r0, q.f1, q.r1, FLOOR, q.h, M_INT_WOOD, WHITE, 1.0f); break;
            }
        }
        // перекрытие, второй этаж с черепичной крышей, терраса на крыше
        bxF(F, -hd - 0.5f, -hw - 0.5f, hd + 0.5f, hw + 0.5f, H, H + 0.2f, M_ISL_WALL, stucco, 3.0f, true);
        const float uf1 = hd - 3.6f, ur = hw - 2.6f, y2 = H + 0.2f, y3 = y2 + 2.8f;
        bxF(F, -hd, -ur, uf1, ur, y2, y3, M_ISL_WALL, stucco, 3.0f);
        hip(F, -hd - 0.6f, -ur - 0.6f, uf1 + 0.6f, ur + 0.6f, y3, 1.5f);
        flatF(F, L_3D, M_ISL_WALL, cream, -hd - 0.6f, -ur - 0.6f, uf1 + 0.6f, ur + 0.6f, y3, 3.0f, false);
        for (float e : {-hw - 0.45f, hw + 0.35f}) bxF(F, uf1, e, hd + 0.45f, e + 0.1f, y2, y2 + 0.9f, M_ISL_WALL, stucco, 3.0f);
        mb.set(L_3D, M_GLASS, cGlass);
        mb.quad(F.at(hd + 0.42f, y2, -hw - 0.4f), F.at(hd + 0.42f, y2, hw + 0.4f), F.at(hd + 0.42f, y2 + 0.95f, hw + 0.4f), F.at(hd + 0.42f, y2 + 0.95f, -hw - 0.4f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0));
        for (float r : {-ur * 0.5f, ur * 0.5f}) { sgF(IT_WIN, F, uf1 + 0.012f, y2 + 1.4f, r, 1, 0, 1.5f, 2.1f); sgF(IT_WIN, F, -hd - 0.012f, y2 + 1.4f, r, -1, 0, 1.5f, 2.1f); }
        for (float sr : {-1.0f, 1.0f}) { sgF(IT_WIN, F, (uf1 - hd) * 0.5f, y2 + 1.4f, sr * (ur + 0.012f), 0, sr, 1.5f, 2.1f); sgF(IT_WIN, F, 0.5f, 1.5f, sr * (hw + 0.012f), 0, sr, 1.5f, 2.1f); }
        // фасад со стороны входа: окна со ставнями, дверная рама, табличка, козырёк
        for (float r : {-hw * 0.56f, hw * 0.56f}) sgF(IT_WIN, F, -hd - 0.012f, 1.5f, r, -1, 0, 1.5f, 2.1f);
        sgF(*VNAME[k], F, -hd - 0.015f, 1.75f, 1.75f, -1, 0, 1.3f, 0.33f);
        mb.set(L_3D, M_ISL_ROOF, terra);
        mb.quad(F.at(-hd - 1.3f, 2.4f, -1.5f), F.at(-hd - 1.3f, 2.4f, 1.5f), F.at(-hd, 2.95f, 1.5f), F.at(-hd, 2.95f, -1.5f), {0, 0}, {1.9f, 0}, {1.9f, 0.9f}, {0, 0.9f}, UP);
        for (float r : {-1.4f, 1.4f}) { mb.set(L_3D, M_WOOD, darkWood); mb.beam(F.at(-hd - 1.2f, 2.38f, r), F.at(-hd, 1.9f, r), 0.06f, 0.06f); }
        // терраса, бассейн, лежаки, зонт
        flatF(F, L_FOOT, M_PAVING, rgb(240, 226, 204), hd, -hw - 0.5f, hd + 8.0f, hw + 0.5f, 0, 2.0f);
        pool(F, hd + 2.2f, -4.0f, hd + 6.2f, 4.0f);
        for (float r : {-5.6f, 5.6f}) { Vector3 q = F.at(hd + 4.4f, 0, r); lounger(q.x - IX, q.z - IZ, h.ang, rgb(250, 250, 246)); }
        { Vector3 q = F.at(hd + 3.2f, 0, hw - 1.0f); parasol(q.x - IX, q.z - IZ, k % 3); }
    }
#include "island_bld.inc"
    // ---- пляжный бар под соломенной крышей
    {
        Frame F(IX + L.bar.x, IZ + L.bar.z, 97 * 0.01745329f);
        mb.set(L_3D, M_WOOD, wood); mb.cyl(F, 0, 0, 0, 1.1f, 2.2f, 2.2f, 14, 1.2f, true);
        mb.set(L_3D, M_WOOD, darkWood); mb.cyl(F, 0, 0, 1.1f, 1.16f, 2.4f, 2.4f, 14, 1.2f, true);
        for (int k = 0; k < 6; k++) { float a = k * 1.0472f + 0.52f; mb.set(L_3D, M_WOOD, darkWood); mb.cyl(F, std::cos(a) * 2.05f, std::sin(a) * 2.05f, 1.16f, 2.75f, 0.07f, 0.07f, 6, 1.0f, false);
            float sa = k * 1.0472f; mb.set(L_3D, M_WOOD, wood); mb.cyl(F, std::cos(sa) * 3.0f, std::sin(sa) * 3.0f, 0, 0.74f, 0.05f, 0.05f, 6, 1.0f, false); mb.cyl(F, std::cos(sa) * 3.0f, std::sin(sa) * 3.0f, 0.74f, 0.8f, 0.2f, 0.2f, 8, 1.0f, true); }
        cone(IT_THATCH, {IX + L.bar.x, 4.5f, IZ + L.bar.z}, 2.55f, 3.7f, 14);
        bxF(F, -2.47f, -1.5f, -2.41f, 1.5f, 1.75f, 2.5f, M_WOOD, darkWood, 1.0f, true);
        sgF(IT_BAR, F, -2.48f, 2.12f, 0, -1, 0, 2.9f, 0.72f);
        for (int k = 0; k < 5; k++) { float a = k * 1.2566f; bxF(F, std::cos(a) * 1.9f - 0.05f, std::sin(a) * 1.9f - 0.05f, std::cos(a) * 1.9f + 0.05f, std::sin(a) * 1.9f + 0.05f, 1.16f, 1.38f, M_WHITE, k % 2 ? rgb(240, 150, 40) : rgb(220, 60, 90), 1.0f); }
    }
    // ---- маяк на малом острове
    {
        Frame F(IX + L.light.x, IZ + L.light.z, 0);
        const float ys[5] = {0, 4, 8, 12, 16}; const float rs[5] = {2.7f, 2.45f, 2.2f, 1.95f, 1.75f};
        for (int k = 0; k < 4; k++) { mb.set(L_3D, M_ISL_WALL, k % 2 ? rgb(206, 52, 46) : stucco); mb.cyl(F, 0, 0, ys[k], ys[k + 1], rs[k], rs[k + 1], 14, 3.0f, false); }
        mb.set(L_3D, M_WHITE, black); mb.cyl(F, 0, 0, 16.0f, 16.2f, 2.5f, 2.5f, 14, 1.0f, true);
        mb.set(L_3D, M_GLASS, cGlass); mb.cyl(F, 0, 0, 16.2f, 18.0f, 1.3f, 1.3f, 10, 1.0f, false);
        bxF(F, -0.3f, -0.3f, 0.3f, 0.3f, 16.2f, 17.6f, M_EMISSIVE, rgb(255, 244, 200), 1.0f);
        mb.set(L_3D, M_ISL_WALL, rgb(206, 52, 46)); mb.cyl(F, 0, 0, 18.0f, 19.3f, 1.5f, 0.1f, 10, 1.0f, true);
        sgF(IT_DOOR, F, 0, 1.1f, 2.72f, 0, 1, 1.1f, 2.2f);
        glow(mb, {IX + L.light.x, 0, IZ + L.light.z}, 14.0f, {IX + L.light.x, 17.0f, IZ + L.light.z}, 3.2f, {255, 240, 190, 255});
    }
    // ---- причал: вывеска марины, кнехты
    {
        float th = 78 * 0.01745329f;
        Frame F(IX + L.pier0.x, IZ + L.pier0.z, th);
        for (float r : {-2.3f, 2.3f}) { mb.set(L_3D, M_WOOD, darkWood); mb.cyl(F, 1.0f, r, 0, 3.4f, 0.1f, 0.1f, 6, 1.0f, true); }
        bxF(F, 0.96f, -2.3f, 1.04f, 2.3f, 2.5f, 3.4f, M_WOOD, darkWood, 1.0f, true);
        sgF(IT_MARINA, F, 0.95f, 2.95f, 0, -1, 0, 3.2f, 0.9f); sgF(IT_MARINA, F, 1.05f, 2.95f, 0, 1, 0, 3.2f, 0.9f);
    }
    // ---- фонари
    for (V2 p : L.lamps) {
        Frame F(IX + p.x, IZ + p.z, 0);
        mb.set(L_3D, M_WHITE, black); mb.cyl(F, 0, 0, 0, 0.5f, 0.11f, 0.07f, 8, 1.0f, false); mb.cyl(F, 0, 0, 0.5f, 3.5f, 0.055f, 0.045f, 6, 1.0f, false); mb.cyl(F, 0, 0, 3.5f, 3.58f, 0.2f, 0.2f, 8, 1.0f, true);
        mb.set(L_3D, M_EMISSIVE, rgb(255, 246, 220)); mb.cyl(F, 0, 0, 3.58f, 3.98f, 0.17f, 0.21f, 8, 1.0f, true);
        mb.set(L_3D, M_WHITE, black); mb.cyl(F, 0, 0, 3.98f, 4.12f, 0.24f, 0.03f, 8, 1.0f, true);
        glow(mb, {IX + p.x, 0, IZ + p.z}, 6.5f, {IX + p.x, 3.78f, IZ + p.z}, 0.85f, {255, 226, 170, 255});
    }
    // ---- лежаки и зонты на пляже
    static const Color TOWEL[4] = {{250, 250, 246, 255}, {64, 156, 190, 255}, {240, 190, 60, 255}, {226, 96, 80, 255}};
    for (size_t i = 0; i < L.loungers.size(); i++) {
        const Lounger& g = L.loungers[i];
        lounger(g.u, g.v, g.ang, TOWEL[(i / 2) % 4]);
        if (g.para >= 0) { float tx = -std::sin(g.ang), tz = std::cos(g.ang); parasol(g.u + tx * 0.85f, g.v + tz * 0.85f, g.para); }
    }
    // ---- пальмы
    if (!L.palmModels) for (const Palm& p : L.palms) {      // шаг 5.33: пальмы теперь готовые модели (isl::addModels); это - запасной вариант
        RNG r(p.seed);
        const int NS = 6; const float dx = std::cos(p.dir), dz = std::sin(p.dir);
        Vector3 prev = W(p.u, -0.1f, p.v); float pr = 0.26f;
        mb.set(L_3D, M_BARK, rgb(206, 188, 160));
        for (int s = 1; s <= NS; s++) {
            float t = (float)s / NS, off = p.lean * std::pow(t, 1.7f), rad = 0.24f - 0.11f * t;
            Vector3 cur = W(p.u + dx * off, p.h * t, p.v + dz * off);
            for (int k = 0; k < 6; k++) {
                float a0 = k * 1.0472f, a1 = a0 + 1.0472f;
                Vector3 n0 = {std::cos(a0), 0, std::sin(a0)}, n1 = {std::cos(a1), 0, std::sin(a1)};
                mb.quadN({prev.x + n0.x * pr, prev.y, prev.z + n0.z * pr}, {cur.x + n0.x * rad, cur.y, cur.z + n0.z * rad}, {cur.x + n1.x * rad, cur.y, cur.z + n1.z * rad}, {prev.x + n1.x * pr, prev.y, prev.z + n1.z * pr},
                         {k / 6.0f, prev.y / 1.5f}, {k / 6.0f, cur.y / 1.5f}, {(k + 1) / 6.0f, cur.y / 1.5f}, {(k + 1) / 6.0f, prev.y / 1.5f}, n0, n0, n1, n1, mb.color, mb.color, mb.color, mb.color);
            }
            prev = cur; pr = rad;
        }
        Vector3 crown = prev;
        const int NFR = 13;
        mb.set(L_3D, M_ISLAND, WHITE);
        for (int i = 0; i < NFR; i++) {
            float az = i * 2.39996f + r.range(-0.2f, 0.2f), e0 = i < 4 ? r.range(0.75f, 1.15f) : i < 9 ? r.range(0.25f, 0.6f) : r.range(-0.25f, 0.15f);
            float len = r.range(3.1f, 4.0f) * (0.8f + p.h * 0.03f), hwid = len * 0.18f;
            Vector3 d = {std::cos(az), 0, std::sin(az)}, sd = {-d.z, 0, d.x};
            unsigned char sh = (unsigned char)r.irange(205, 255); Color c = {sh, sh, (unsigned char)(sh - 20), 255};
            Vector3 pos = crown; float e = e0;
            const int SEG = 4;
            for (int s = 0; s < SEG; s++) {
                float e1 = e0 - 1.75f * std::pow((s + 1.0f) / SEG, 1.25f), em = (e + e1) * 0.5f;
                Vector3 nx = {pos.x + d.x * std::cos(em) * len / SEG, pos.y + std::sin(em) * len / SEG, pos.z + d.z * std::cos(em) * len / SEG};
                float v0 = IT_FROND.v1 + (IT_FROND.v0 - IT_FROND.v1) * s / SEG, v1 = IT_FROND.v1 + (IT_FROND.v0 - IT_FROND.v1) * (s + 1) / SEG, um = (IT_FROND.u0 + IT_FROND.u1) * 0.5f;
                Vector3 nn = Vector3Normalize({d.x * 0.25f, 1.0f, d.z * 0.25f});
                for (float side : {-1.0f, 1.0f}) {
                    Vector3 a = pos, b = nx;
                    Vector3 a2 = {pos.x + sd.x * hwid * side, pos.y + hwid * 0.3f, pos.z + sd.z * hwid * side}, b2 = {nx.x + sd.x * hwid * side, nx.y + hwid * 0.3f, nx.z + sd.z * hwid * side};
                    float ue = side < 0 ? IT_FROND.u0 : IT_FROND.u1;
                    mb.quadN(a, a2, b2, b, {um, v0}, {ue, v0}, {ue, v1}, {um, v1}, nn, nn, nn, nn, c, c, c, c);
                }
                pos = nx; e = e1;
            }
        }
        mb.set(L_3D, M_WHITE, rgb(110, 84, 40));
        for (int k = 0; k < 3; k++) { float a = k * 2.1f + p.dir; Frame Fc(crown.x + std::cos(a) * 0.22f, crown.z + std::sin(a) * 0.22f, 0, 1, crown.y - 0.32f); mb.cyl(Fc, 0, 0, 0, 0.26f, 0.13f, 0.13f, 6, 1.0f, true); }
    }
    printf("ISLAND mesh: palms %d, lamps %d, loungers %d\n", (int)L.palms.size(), (int)L.lamps.size(), (int)L.loungers.size());
}
