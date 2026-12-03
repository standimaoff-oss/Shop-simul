// Шаг 5.24: здание банка. Образец - фотография здания Банка России: жёлтые стены с белым декором, рустованный первый
// этаж, высокие арочные окна второго этажа, шесть колонн на выступающем подиуме, карниз с сухариками, аттик с надписью
// золотом и флаг на крыше. Фасад - атлас bank_facade.jpg (tools/make_bank.py). Оси: a - вдоль улицы, d - вглубь участка.
static void buildBank(const City& city, MeshBuilder& mb) {
    if (!city.hasBank) return;
    Frame F(city.bankO.x, city.bankO.z, std::atan2(city.bankN.z, city.bankN.x));
    const float dP = 5.0f, dU = 6.2f, dW = 7.4f, dB = 18.6f, HW = 13.5f, CW = 7.5f;
    const float yP = 0.45f, yG = 4.65f, yU = 9.65f, yE = 10.95f, yA = 12.55f;
    const Color white = rgb(246, 242, 232), stone = rgb(150, 146, 140);
    auto P = [&](float a, float y, float d) { return F.at(d, y, a); };
    // стена от A (слева от зрителя) до B (справа): nb секций, у каждой свой кусок атласа
    auto wall = [&](float aA, float dA, float aB, float dB2, float y0, float y1, int nb, const int* tiles, int tile, int holes = 0, float holeHW = 0.61f) {
        Vector3 pa = P(aA, 0, dA), pb = P(aB, 0, dB2);
        Vector3 nrm = Vector3Normalize({-(pb.z - pa.z), 0, pb.x - pa.x});
        mb.set(L_3D, M_BANK, WHITE);
        for (int k = 0; k < nb; k++) {
            float t0 = (float)k / nb, t1 = (float)(k + 1) / nb;
            Vector3 q0 = {pa.x + (pb.x - pa.x) * t0, 0, pa.z + (pb.z - pa.z) * t0}, q1 = {pa.x + (pb.x - pa.x) * t1, 0, pa.z + (pb.z - pa.z) * t1};
            int tl = tiles ? tiles[k] : tile;
            float u0, u1, v0, v1;
            if (tl < 4) { u0 = tl * 0.25f + 0.003f; u1 = tl * 0.25f + 0.247f; v0 = 0.003f; v1 = 0.497f; }
            else if (tl == 4) { u0 = 0.004f; u1 = 0.496f; v0 = 0.816f; v1 = 0.996f; }            // руст без окон
            else { u0 = 0.504f; u1 = 0.996f; v0 = 0.816f; v1 = 0.996f; }                          // гладкая штукатурка
            if (holes & (1 << k)) {                 /* шаг 5.35: окно настоящее - в стене проём, в нём стекло, за ним виден зал */
                const float tw = std::hypot(q1.x - q0.x, q1.z - q0.z), f0 = 0.5f - holeHW / tw, f1 = 0.5f + holeHW / tw, hy0 = yP + 0.85f, hy1 = yP + 2.85f;
                auto at = [&](float f, float y) { return Vector3{q0.x + (q1.x - q0.x) * f, y, q0.z + (q1.z - q0.z) * f}; };
                auto uv = [&](float f, float y) { return Vector2{u0 + (u1 - u0) * f, v1 + (v0 - v1) * (y - y0) / (y1 - y0)}; };
                auto piece = [&](float fa, float fb, float ya, float yb) { mb.quad(at(fa, ya), at(fb, ya), at(fb, yb), at(fa, yb), uv(fa, ya), uv(fb, ya), uv(fb, yb), uv(fa, yb), nrm); };
                piece(0, f0, y0, y1); piece(f1, 1, y0, y1); piece(f0, f1, y0, hy0); piece(f0, f1, hy1, y1);
                auto in = [&](Vector3 v, float dd) { return Vector3{v.x - nrm.x * dd, v.y, v.z - nrm.z * dd}; };
                mb.set(L_3D, M_WHITE, rgb(240, 236, 226));              /* откосы на толщину стены */
                for (int e = 0; e < 4; e++) {
                    Vector3 c0 = e == 0 ? at(f0, hy0) : e == 1 ? at(f1, hy0) : e == 2 ? at(f0, hy0) : at(f0, hy1);
                    Vector3 c1 = e == 0 ? at(f0, hy1) : e == 1 ? at(f1, hy1) : e == 2 ? at(f1, hy0) : at(f1, hy1);
                    Vector3 en = e == 0 ? Vector3Normalize(Vector3Subtract(at(1, 0), at(0, 0))) : e == 1 ? Vector3Normalize(Vector3Subtract(at(0, 0), at(1, 0))) : e == 2 ? Vector3{0, 1, 0} : Vector3{0, -1, 0};
                    mb.quad(c0, c1, in(c1, 0.42f), in(c0, 0.42f), {0, 0}, {1, 0}, {1, 0.3f}, {0, 0.3f}, en);
                    mb.quad(c0, c1, in(c1, 0.42f), in(c0, 0.42f), {0, 0}, {1, 0}, {1, 0.3f}, {0, 0.3f}, Vector3Negate(en));
                }
                mb.set(L_3D, M_WHITE, rgb(60, 62, 66));                 /* решётка и переплёт */
                mb.beam(in(at(0.5f, hy0), 0.2f), in(at(0.5f, hy1), 0.2f), 0.05f, 0.05f);
                for (float gy : {0.33f, 0.66f}) mb.beam(in(at(f0, hy0 + (hy1 - hy0) * gy), 0.2f), in(at(f1, hy0 + (hy1 - hy0) * gy), 0.2f), 0.05f, 0.05f);
                mb.set(L_3D, M_GLASS, {170, 205, 220, 46});
                mb.quad(in(at(f0, hy0), 0.2f), in(at(f1, hy0), 0.2f), in(at(f1, hy1), 0.2f), in(at(f0, hy1), 0.2f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, nrm);
                mb.set(L_3D, M_BANK, WHITE);
                continue;
            }
            mb.quad({q0.x, y0, q0.z}, {q1.x, y0, q1.z}, {q1.x, y1, q1.z}, {q0.x, y1, q0.z}, {u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}, nrm);
        }
    };
    // лента карниза: рисунок повторяется каждые 8 м
    auto cornice = [&](float aA, float dA, float aB, float dB2, float y0, float y1) {
        Vector3 pa = P(aA, 0, dA), pb = P(aB, 0, dB2);
        Vector3 nrm = Vector3Normalize({-(pb.z - pa.z), 0, pb.x - pa.x});
        float u = std::hypot(pb.x - pa.x, pb.z - pa.z) / 8.0f;
        mb.set(L_3D, M_BANK, WHITE);
        mb.quad({pa.x, y0, pa.z}, {pb.x, y0, pb.z}, {pb.x, y1, pb.z}, {pa.x, y1, pa.z}, {0, 0.810f}, {u, 0.810f}, {u, 0.690f}, {0, 0.690f}, nrm);
    };
    auto flat = [&](float a0, float d0, float a1, float d1, float y, bool up, int mat, Color c, int layer = L_3D) {
        mb.set(layer, mat, c);
        mb.quad(P(a0, y, d0), P(a1, y, d0), P(a1, y, d1), P(a0, y, d1), {a0 / 2, d0 / 2}, {a1 / 2, d0 / 2}, {a1 / 2, d1 / 2}, {a0 / 2, d1 / 2}, {0, up ? 1.0f : -1.0f, 0});
    };
    // ---- площадка перед банком, цоколь, ступени
    flat(-HW - 1.5f, 0.4f, HW + 1.5f, dW, 0.05f, true, M_PAVERS, WHITE);
    mb.set(L_3D, M_CONCRETE, stone);
    mb.box(F, dW - 0.08f, 0, -HW - 0.08f, dB + 0.08f, yP, HW + 0.08f, 2.0f);
    mb.box(F, dP - 0.08f, 0, -CW - 0.08f, dW, yP, CW + 0.08f, 2.0f);
    for (int i = 0; i < 3; i++) mb.box(F, dP - 0.08f - 0.36f * (3 - i), 0, -2.7f, dP - 0.08f - 0.36f * (2 - i), yP * (i + 1) / 3.0f, 2.7f, 2.0f);
    // ---- первый этаж: руст, окна с решётками, по центру вход
    // шаг 5.25: дверь настоящая - в средней секции прорезан проём, створки рисует buildBankDoors()
    const float DW = 0.82f, yD = yP + 2.97f;
    wall(-CW, dP, -1.5f, dP, yP, yG, 2, nullptr, 1, 3);
    wall(1.5f, dP, CW, dP, yP, yG, 2, nullptr, 1, 3);
    {
        auto du = [&](float a) { return std::clamp(0.5f + (a + 1.5f) / 3.0f * 0.25f, 0.503f, 0.747f); };
        auto dv = [&](float y) { return std::clamp((yG - y) / (yG - yP) * 0.5f, 0.003f, 0.497f); };
        auto piece = [&](float a0, float a1, float y0, float y1) {
            mb.set(L_3D, M_BANK, WHITE);
            mb.quad(P(a0, y0, dP), P(a1, y0, dP), P(a1, y1, dP), P(a0, y1, dP), {du(a0), dv(y0)}, {du(a1), dv(y0)}, {du(a1), dv(y1)}, {du(a0), dv(y1)}, F.dir(-1, 0, 0));
        };
        piece(-1.5f, -DW, yP, yG); piece(DW, 1.5f, yP, yG); piece(-DW, DW, yD, yG);
    }
    wall(-CW, dW, -CW, dP, yP, yG, 1, nullptr, 4);
    wall(CW, dP, CW, dW, yP, yG, 1, nullptr, 4);
    wall(-HW, dW, -CW, dW, yP, yG, 2, nullptr, 1, 3);
    wall(CW, dW, HW, dW, yP, yG, 2, nullptr, 1, 3);
    wall(HW, dW, HW, dB, yP, yG, 4, nullptr, 1, 3, 0.57f);
    wall(-HW, dB, -HW, dW, yP, yG, 4, nullptr, 1, 12, 0.57f);
    wall(HW, dB, -HW, dB, yP, yG, 9, nullptr, 1);
    // ---- второй этаж: арочные окна
    wall(-CW, dU, CW, dU, yG, yU, 5, nullptr, 0);
    wall(-CW, dW, -CW, dU, yG, yU, 1, nullptr, 5);
    wall(CW, dU, CW, dW, yG, yU, 1, nullptr, 5);
    wall(-HW, dW, -CW, dW, yG, yU, 2, nullptr, 0);
    wall(CW, dW, HW, dW, yG, yU, 2, nullptr, 0);
    wall(HW, dW, HW, dB, yG, yU, 4, nullptr, 0);
    wall(-HW, dB, -HW, dW, yG, yU, 4, nullptr, 0);
    static const int BK[9] = {0, 3, 0, 0, 3, 0, 0, 3, 0};
    wall(HW, dB, -HW, dB, yG, yU, 9, BK, 0);
    // ---- подиум под колоннами: плита с тягой
    flat(-CW, dP, CW, dU, yG, true, M_WHITE, white);
    mb.set(L_3D, M_WHITE, white);
    mb.box(F, dP - 0.16f, yG - 0.22f, -CW - 0.16f, dP, yG + 0.06f, CW + 0.16f, 1.0f, true);
    // ---- колонны: восьмигранный ствол, база и капитель
    const float dC = dP + 0.52f, cr = 0.33f, cy0 = yG + 0.34f, cy1 = yU - 0.42f;
    for (float ca : {-7.02f, -4.5f, -1.5f, 1.5f, 4.5f, 7.02f}) {
        mb.set(L_3D, M_WHITE, white);
        mb.box(F, dC - 0.46f, yG, ca - 0.46f, dC + 0.46f, cy0, ca + 0.46f, 1.0f);
        mb.box(F, dC - 0.48f, cy1, ca - 0.48f, dC + 0.48f, yU, ca + 0.48f, 1.0f, true);
        mb.box(F, dC - 0.40f, cy1 - 0.12f, ca - 0.40f, dC + 0.40f, cy1, ca + 0.40f, 1.0f, true);
        for (int s = 0; s < 8; s++) {
            float a0 = s * 0.7853982f, a1 = (s + 1) * 0.7853982f, am = (a0 + a1) * 0.5f;
            float r1 = cr * 0.86f;                                            // ствол сужается кверху
            Vector3 b0 = P(ca + std::cos(a0) * cr, cy0, dC + std::sin(a0) * cr), b1 = P(ca + std::cos(a1) * cr, cy0, dC + std::sin(a1) * cr);
            Vector3 t0 = P(ca + std::cos(a0) * r1, cy1 - 0.12f, dC + std::sin(a0) * r1), t1 = P(ca + std::cos(a1) * r1, cy1 - 0.12f, dC + std::sin(a1) * r1);
            Vector3 nr = F.dir(std::sin(am), 0, std::cos(am));
            float sh = 0.86f + 0.14f * std::cos(am - 2.3f);                   // лёгкая «каннелюра»: грани разной яркости
            mb.set(L_3D, M_WHITE, mul(white, sh));
            mb.quad(b0, b1, t1, t0, {0, 0}, {1, 0}, {1, 1}, {0, 1}, nr);
        }
    }
    // ---- антаблемент: карниз с сухариками вокруг всего здания, над колоннами вынесен вперёд
    const float ov = 0.38f;
    cornice(-CW - ov, dP - ov, CW + ov, dP - ov, yU, yE);
    cornice(-CW - ov, dW - ov, -CW - ov, dP - ov, yU, yE);
    cornice(CW + ov, dP - ov, CW + ov, dW - ov, yU, yE);
    cornice(-HW - ov, dW - ov, -CW - ov, dW - ov, yU, yE);
    cornice(CW + ov, dW - ov, HW + ov, dW - ov, yU, yE);
    cornice(HW + ov, dW - ov, HW + ov, dB + ov, yU, yE);
    cornice(-HW - ov, dB + ov, -HW - ov, dW - ov, yU, yE);
    cornice(HW + ov, dB + ov, -HW - ov, dB + ov, yU, yE);
    flat(-CW - ov, dP - ov, CW + ov, dW, yU, false, M_WHITE, mul(white, 0.9f));         // потолок портика и свесы
    flat(-HW - ov, dW - ov, -CW - ov, dW, yU, false, M_WHITE, mul(white, 0.9f));
    flat(CW + ov, dW - ov, HW + ov, dW, yU, false, M_WHITE, mul(white, 0.9f));
    flat(-HW - ov, dW - ov, HW + ov, dB + ov, yE, true, M_METAL_GRAY, rgb(128, 134, 128));   // кровля
    flat(-CW - ov, dP - ov, CW + ov, dW - ov, yE, true, M_METAL_GRAY, rgb(128, 134, 128));
    mb.set(L_3D, M_WHITE, white);                                                        // парапет над крыльями
    mb.box(F, dW - 0.30f, yE, -HW - 0.30f, dW - 0.05f, yE + 0.55f, -CW, 1.0f);
    mb.box(F, dW - 0.30f, yE, CW, dW - 0.05f, yE + 0.55f, HW + 0.30f, 1.0f);
    // ---- аттик с надписью
    {
        const float d0 = dP - 0.10f, d1 = dP + 1.5f;
        Vector3 nrm = F.dir(-1, 0, 0);
        mb.set(L_3D, M_BANK, WHITE);
        mb.quad(P(-CW, yE, d0), P(CW, yE, d0), P(CW, yA, d0), P(-CW, yA, d0), {0.002f, 0.686f}, {0.998f, 0.686f}, {0.998f, 0.502f}, {0.002f, 0.502f}, nrm);
        wall(-CW, d1, -CW, d0, yE, yA, 1, nullptr, 5);
        wall(CW, d0, CW, d1, yE, yA, 1, nullptr, 5);
        wall(CW, d1, -CW, d1, yE, yA, 3, nullptr, 5);
        mb.set(L_3D, M_WHITE, white);
        mb.box(F, d0 - 0.12f, yA, -CW - 0.12f, d1 + 0.12f, yA + 0.16f, CW + 0.12f, 1.0f, true);
        for (float ca : {-CW + 0.25f, CW - 0.25f}) mb.box(F, d0 + 0.1f, yA + 0.16f, ca - 0.3f, d0 + 0.7f, yA + 0.9f, ca + 0.3f, 1.0f);    // тумбы по краям
        // флагшток и флаг
        mb.set(L_3D, M_METAL_GRAY, rgb(200, 202, 206));
        mb.beam(P(0, yA + 0.16f, d0 + 0.7f), P(0, yA + 6.2f, d0 + 0.7f), 0.07f, 0.07f);
        static const Color FLAG[3] = {{250, 250, 250, 255}, {24, 70, 170, 255}, {212, 44, 34, 255}};
        for (int s = 0; s < 3; s++) {
            float fy1 = yA + 6.1f - s * 0.5f, fy0 = fy1 - 0.5f;
            Vector3 q0 = P(0.04f, fy0, d0 + 0.7f), q1 = P(2.3f, fy0 - 0.12f, d0 + 1.0f), q2 = P(2.3f, fy1 - 0.12f, d0 + 1.0f), q3 = P(0.04f, fy1, d0 + 0.7f);
            mb.set(L_3D, M_WHITE, FLAG[s]);
            mb.quad(q0, q1, q2, q3, {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-1, 0, 0));
            mb.quad(q0, q1, q2, q3, {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0));
        }
    }
    // ================================================================ шаг 5.25: операционный зал
    // Зал в форме буквы Т на весь первый этаж до стойки; за стойкой - служебная часть. Размеры повторяет City::bankWalk().
    {
        const float yF = yP + 0.012f, yC = yP + 3.9f, dS = 14.0f;       // пол, потолок, задняя стена зала
        const Color cream = rgb(238, 230, 210), oak = rgb(170, 128, 92), dark = rgb(70, 50, 38), stoneC = rgb(236, 232, 224);
        // панель стены: A слева, B справа для того, кто смотрит из зала; off - отступ от стены в зал
        auto ipanel = [&](float aA, float dA, float aB, float dB2, float y0, float y1, float off, int mat, Color c, float uvS = 2.0f) {
            Vector3 pa = P(aA, 0, dA), pb = P(aB, 0, dB2);
            Vector3 n = Vector3Normalize({-(pb.z - pa.z), 0, pb.x - pa.x});
            pa.x += n.x * off; pa.z += n.z * off; pb.x += n.x * off; pb.z += n.z * off;
            float u = std::hypot(pb.x - pa.x, pb.z - pa.z) / uvS;
            mb.set(L_3D, mat, c);
            mb.quad({pa.x, y0, pa.z}, {pb.x, y0, pb.z}, {pb.x, y1, pb.z}, {pa.x, y1, pa.z}, {0, y1 / uvS}, {u, y1 / uvS}, {u, y0 / uvS}, {0, y0 / uvS}, n);
        };
        auto iwall = [&](float aA, float dA, float aB, float dB2, float w1 = -1.0f, float w2 = -1.0f, float whw = 0.61f) {      // стена с дубовой панелью понизу; w1, w2 - середины окон (метры от A)
            ipanel(aA, dA, aB, dB2, yP, yP + 0.80f, 0, M_INT_OAK, oak, 1.6f);
            if (w1 > 0) {                             /* шаг 5.35: в стене проёмы под настоящие окна */
                const float l = std::hypot(aB - aA, dB2 - dA), ua = (aB - aA) / l, ud = (dB2 - dA) / l;
                auto seg = [&](float s0, float s1, float y0, float y1) { if (s1 - s0 > 0.01f) ipanel(aA + ua * s0, dA + ud * s0, aA + ua * s1, dA + ud * s1, y0, y1, 0, M_INT_WALL, cream); };
                float lo = std::min(w1, w2), hi = std::max(w1, w2);
                seg(0, lo - whw, yP + 0.80f, yC); seg(lo + whw, hi - whw, yP + 0.80f, yC); seg(hi + whw, l, yP + 0.80f, yC);
                for (float w : {lo, hi}) { seg(w - whw, w + whw, yP + 0.80f, yP + 0.85f); seg(w - whw, w + whw, yP + 2.85f, yC); }
            }
            else
            ipanel(aA, dA, aB, dB2, yP + 0.80f, yC, 0, M_INT_WALL, cream);
            ipanel(aA, dA, aB, dB2, yP + 0.78f, yP + 0.85f, 0.012f, M_INT_FLAT, dark);
            ipanel(aA, dA, aB, dB2, yC - 0.14f, yC, 0.012f, M_INT_FLAT, rgb(250, 248, 242));
        };
        auto iwindow = [&](float aA, float dA, float aB, float dB2) {    // окно изнутри: белый откос, матовое стекло, переплёт
            float l = std::hypot(aB - aA, dB2 - dA), ua = (aB - aA) / l, ud = (dB2 - dA) / l;
            /* шаг 5.35: наличник рамкой, стекло прозрачное (оно в проёме наружной стены) */
            ipanel(aA - ua * 0.11f, dA - ud * 0.11f, aA, dA, yP + 0.74f, yP + 2.96f, 0.016f, M_INT_FLAT, rgb(250, 248, 244));
            ipanel(aB, dB2, aB + ua * 0.11f, dB2 + ud * 0.11f, yP + 0.74f, yP + 2.96f, 0.016f, M_INT_FLAT, rgb(250, 248, 244));
            ipanel(aA, dA, aB, dB2, yP + 0.74f, yP + 0.85f, 0.016f, M_INT_FLAT, rgb(250, 248, 244));
            ipanel(aA, dA, aB, dB2, yP + 2.85f, yP + 2.96f, 0.016f, M_INT_FLAT, rgb(250, 248, 244));
            ipanel(aA - ua * 0.16f, dA - ud * 0.16f, aB + ua * 0.16f, dB2 + ud * 0.16f, yP + 0.68f, yP + 0.74f, 0.07f, M_INT_FLAT, rgb(250, 248, 244));     // подоконник
        };
        // пол и потолок
        flat(-7.1f, dP, 7.1f, 7.8f, yF, true, M_INT_MARBLE, WHITE);
        flat(-13.1f, 7.8f, 13.1f, dS, yF, true, M_INT_MARBLE, WHITE);
        flat(-7.1f, dP, 7.1f, 7.8f, yC, false, M_INT_CEIL, WHITE);
        flat(-13.1f, 7.8f, 13.1f, dS, yC, false, M_INT_CEIL, WHITE);
        flat(-0.9f, 5.5f, 0.9f, 11.5f, yF + 0.004f, true, M_INT_FLAT, rgb(132, 30, 40));             // ковровая дорожка от двери к стойке
        flat(-0.9f, 5.5f, -0.78f, 11.5f, yF + 0.006f, true, M_INT_FLAT, rgb(200, 168, 84));
        flat(0.78f, 5.5f, 0.9f, 11.5f, yF + 0.006f, true, M_INT_FLAT, rgb(200, 168, 84));
        for (float la : {-10.5f, -7.0f, -3.5f, 0.0f, 3.5f, 7.0f, 10.5f})
            for (float ld : {9.1f, 11.2f, 13.0f}) flat(la - 0.6f, ld - 0.3f, la + 0.6f, ld + 0.3f, yC - 0.008f, false, M_INT_LIGHT, WHITE);
        for (float la : {-4.0f, 0.0f, 4.0f}) flat(la - 0.6f, 6.3f, la + 0.6f, 6.9f, yC - 0.008f, false, M_INT_LIGHT, WHITE);
        // стены: передняя с дверью, бока выступа, передние и боковые стены крыльев, задняя
        const float dI = dP + 0.4f, dWi = dW + 0.4f, aI = CW - 0.4f, aW = HW - 0.4f;
        iwall(aI, dI, DW, dI, aI - 6.0f, aI - 3.0f); iwall(-DW, dI, -aI, dI, 3.0f - DW, 6.0f - DW);
        ipanel(DW, dI, -DW, dI, yD, yC, 0, M_INT_WALL, cream);
        iwall(aI, dWi, aI, dI); iwall(-aI, dI, -aI, dWi);
        iwall(aW, dWi, aI, dWi, aW - 12.0f, aW - 9.0f); iwall(-aI, dWi, -aW, dWi, 9.0f - aI, 12.0f - aI);
        iwall(aW, dS, aW, dWi, dS - 11.6f, dS - 8.8f, 0.57f); iwall(-aW, dWi, -aW, dS, 8.8f - dWi, 11.6f - dWi, 0.57f);
        iwall(-aW, dS, aW, dS);
        for (float wa : {3.0f, 6.0f}) { iwindow(wa + 0.61f, dI, wa - 0.61f, dI); iwindow(-wa + 0.61f, dI, -wa - 0.61f, dI); }
        for (float wa : {9.0f, 12.0f}) { iwindow(wa + 0.61f, dWi, wa - 0.61f, dWi); iwindow(-wa + 0.61f, dWi, -wa - 0.61f, dWi); }
        for (float wd : {8.8f, 11.6f}) { iwindow(aW, wd + 0.57f, aW, wd - 0.57f); iwindow(-aW, wd - 0.57f, -aW, wd + 0.57f); }
        // откосы двери (толщина стены 0,4 м)
        mb.set(L_3D, M_INT_FLAT, rgb(246, 242, 232));
        mb.quad(P(-DW, yP, dP), P(-DW, yP, dI), P(-DW, yD, dI), P(-DW, yD, dP), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, 1));
        mb.quad(P(DW, yP, dP), P(DW, yP, dI), P(DW, yD, dI), P(DW, yD, dP), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, -1));
        mb.quad(P(-DW, yD, dP), P(DW, yD, dP), P(DW, yD, dI), P(-DW, yD, dI), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, -1, 0));
        // служебные двери и герб банка на задней стене
        for (float sa : {-10.2f, 10.2f}) {
            ipanel(sa - 0.5f, dS, sa + 0.5f, dS, yP, yP + 2.15f, 0.02f, M_INT_FLAT, rgb(250, 248, 242));
            ipanel(sa - 0.43f, dS, sa + 0.43f, dS, yP, yP + 2.08f, 0.03f, M_INT_OAK, rgb(120, 86, 60), 1.2f);
        }
        ipanel(-2.4f, dS, 2.4f, dS, yP + 2.55f, yP + 3.45f, 0.02f, M_INT_FLAT, rgb(196, 164, 84));
        ipanel(-2.3f, dS, 2.3f, dS, yP + 2.63f, yP + 3.37f, 0.03f, M_INT_FLAT, rgb(40, 74, 62));
        for (int k = 0; k < 9; k++) ipanel(-1.9f + k * 0.44f, dS, -1.9f + k * 0.44f + 0.28f, dS, yP + 2.88f, yP + 3.12f, 0.04f, M_INT_FLAT, rgb(214, 182, 96));
        // стойка с пятью окнами: дуб, гранитная столешница, стойки перегородки, табло над окнами
        const float dK = 11.6f;
        mb.set(L_3D, M_INT_OAK, oak);
        mb.box(F, dK, yP, -11.5f, dK + 0.7f, yP + 0.98f, 11.5f, 1.5f);
        mb.box(F, dK + 0.7f, yP, -11.5f, dS, yP + 0.98f, -11.1f, 1.5f);
        mb.box(F, dK + 0.7f, yP, 11.1f, dS, yP + 0.98f, 11.5f, 1.5f);
        mb.set(L_3D, M_INT_GRANITE, WHITE);
        mb.box(F, dK - 0.08f, yP + 0.98f, -11.56f, dK + 0.76f, yP + 1.03f, 11.56f, 1.5f);
        mb.set(L_3D, M_INT_FLAT, dark);
        mb.box(F, dK - 0.02f, yP, -11.52f, dK, yP + 0.12f, 11.52f, 1.0f);
        for (float pa : {-11.4f, -10.0f, -6.0f, -2.0f, 2.0f, 6.0f, 10.0f, 11.4f}) mb.box(F, dK + 0.30f, yP + 1.03f, pa - 0.04f, dK + 0.38f, yP + 2.34f, pa + 0.04f, 1.0f);
        mb.set(L_3D, M_INT_OAK, rgb(130, 96, 68));
        mb.box(F, dK + 0.26f, yP + 2.34f, -11.5f, dK + 0.42f, yP + 2.68f, 11.5f, 1.5f, true);
        for (int k = 0; k < 5; k++) {
            float ca = -8.0f + k * 4.0f;
            bool on = k % 2 == 0;                                       // работают окна 1, 3 и 5
            ipanel(ca - 0.55f, dK + 0.26f, ca + 0.55f, dK + 0.26f, yP + 2.41f, yP + 2.61f, 0.012f, M_INT_LIGHT, on ? rgb(70, 214, 120) : rgb(150, 44, 40));
            mb.set(L_3D, M_INT_FLAT, rgb(34, 36, 40));                  // монитор и клавиатура сотрудника
            mb.box(F, dK + 0.44f, yP + 1.03f, ca + 0.45f, dK + 0.50f, yP + 1.42f, ca + 1.0f, 1.0f);
            mb.box(F, dK + 0.52f, yP + 1.03f, ca - 0.25f, dK + 0.68f, yP + 1.05f, ca + 0.25f, 1.0f);
            mb.set(L_3D, M_INT_FLAT, rgb(232, 232, 228));               // лоток для документов
            mb.box(F, dK + 0.04f, yP + 1.03f, ca - 0.22f, dK + 0.30f, yP + 1.06f, ca + 0.22f, 1.0f);
        }
        // колонны в зале
        for (float ca : {-4.5f, 4.5f}) {
            mb.set(L_3D, M_INT_MARBLE, rgb(250, 240, 226));
            mb.box(F, 8.65f, yP + 0.25f, ca - 0.25f, 9.15f, yC - 0.3f, ca + 0.25f, 1.2f);
            mb.set(L_3D, M_INT_FLAT, stoneC);
            mb.box(F, 8.58f, yP, ca - 0.32f, 9.22f, yP + 0.25f, ca + 0.32f, 1.0f);
            mb.box(F, 8.58f, yC - 0.3f, ca - 0.32f, 9.22f, yC, ca + 0.32f, 1.0f, true);
        }
        // скамьи под окнами крыльев
        for (float ba : {-10.4f, 10.4f}) {
            mb.set(L_3D, M_INT_OAK, rgb(150, 110, 78));
            mb.box(F, dWi + 0.06f, yP + 0.40f, ba - 1.5f, dWi + 0.56f, yP + 0.47f, ba + 1.5f, 1.2f, true);
            mb.set(L_3D, M_INT_FLAT, rgb(40, 40, 44));
            for (float lg : {-1.35f, 0.0f, 1.35f}) mb.box(F, dWi + 0.10f, yP, ba + lg - 0.04f, dWi + 0.52f, yP + 0.40f, ba + lg + 0.04f, 1.0f);
        }
        // банкоматы у правой стены выступа
        for (float ad : {6.45f, 7.3f}) {
            mb.set(L_3D, M_INT_FLAT, rgb(28, 96, 66));
            mb.box(F, ad - 0.38f, yP, aI - 0.6f, ad + 0.38f, yP + 1.95f, aI, 1.0f);
            ipanel(aI - 0.61f, ad + 0.26f, aI - 0.61f, ad - 0.26f, yP + 1.18f, yP + 1.56f, 0, M_INT_LIGHT, rgb(130, 196, 236));
            ipanel(aI - 0.61f, ad + 0.26f, aI - 0.61f, ad - 0.26f, yP + 0.86f, yP + 0.98f, 0, M_INT_FLAT, rgb(190, 192, 196));
            ipanel(aI - 0.61f, ad + 0.34f, aI - 0.61f, ad - 0.34f, yP + 1.70f, yP + 1.90f, 0, M_INT_LIGHT, rgb(90, 220, 140));
        }
        // доска объявлений у левой стены выступа
        ipanel(-aI, 5.9f, -aI, 7.4f, yP + 1.05f, yP + 2.25f, 0.02f, M_INT_OAK, rgb(120, 86, 60), 1.0f);
        ipanel(-aI, 5.97f, -aI, 7.33f, yP + 1.12f, yP + 2.18f, 0.03f, M_INT_FLAT, rgb(52, 92, 76));
        for (int k = 0; k < 4; k++) ipanel(-aI, 6.05f + k * 0.32f, -aI, 6.29f + k * 0.32f, yP + (k % 2 ? 1.30f : 1.55f), yP + (k % 2 ? 1.62f : 1.95f), 0.04f, M_INT_FLAT, rgb(244, 242, 234));
        // терминал электронной очереди
        mb.set(L_3D, M_INT_FLAT, rgb(222, 224, 228));
        mb.box(F, 6.42f, yP, 2.42f, 6.78f, yP + 1.32f, 2.78f, 1.0f);
        ipanel(2.46f, 6.415f, 2.74f, 6.415f, yP + 0.92f, yP + 1.26f, 0, M_INT_LIGHT, rgb(110, 180, 236));
    }
    // ---- фонари у входа и табличка
    for (float la : {-3.6f, 3.6f}) {
        mb.set(L_3D, M_METAL_GRAY, rgb(40, 42, 46));
        mb.beam(P(la, 0, dP - 1.6f), P(la, 3.0f, dP - 1.6f), 0.10f, 0.10f);
        mb.box(F, dP - 1.78f, 0, la - 0.18f, dP - 1.42f, 0.5f, la + 0.18f, 1.0f);
        mb.set(L_3D, M_EMISSIVE, rgb(255, 236, 190));
        mb.box(F, dP - 1.78f, 3.0f, la - 0.18f, dP - 1.42f, 3.42f, la + 0.18f, 1.0f, true);
    }
    mb.set(L_3D, M_WHITE, rgb(196, 160, 70));
    mb.quad(P(2.05f, 1.5f, dP - 0.02f), P(2.6f, 1.5f, dP - 0.02f), P(2.6f, 1.9f, dP - 0.02f), P(2.05f, 1.9f, dP - 0.02f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-1, 0, 0));
}

// шаг 5.25: створки двери банка - отдельная сетка: днём распахнуты внутрь и прижаты к стене, после закрытия стоят в проёме
void buildBankDoors(const City& city, MeshBuilder& mb, bool open) {
    if (!city.hasBank) return;
    Frame F(city.bankO.x, city.bankO.z, std::atan2(city.bankN.z, city.bankN.x));
    auto P = [&](float a, float y, float d) { return F.at(d, y, a); };
    const float dP = 5.0f, yP = 0.45f, yD = yP + 2.97f, DW = 0.82f;
    const Color wood = rgb(128, 88, 58), wood2 = rgb(96, 64, 42), gold = rgb(214, 176, 80);
    auto leaf = [&](float a0, float a1, float d, float nd) {         // створка изнутри: дубовая с филёнками
        Vector3 n = F.dir(nd, 0, 0);
        float e = nd * 0.006f;
        mb.set(L_3D, M_INT_OAK, wood);
        mb.quad(P(a0, yP, d), P(a1, yP, d), P(a1, yD, d), P(a0, yD, d), {0, 0}, {0.5f, 0}, {0.5f, 1.6f}, {0, 1.6f}, n);
        mb.set(L_3D, M_INT_FLAT, wood2);
        float m0 = std::min(a0, a1) + 0.12f, m1 = std::max(a0, a1) - 0.12f;
        mb.quad(P(m0, yP + 0.18f, d + e), P(m1, yP + 0.18f, d + e), P(m1, yP + 1.25f, d + e), P(m0, yP + 1.25f, d + e), {0, 0}, {1, 0}, {1, 1}, {0, 1}, n);
        mb.quad(P(m0, yP + 1.45f, d + e), P(m1, yP + 1.45f, d + e), P(m1, yP + 2.75f, d + e), P(m0, yP + 2.75f, d + e), {0, 0}, {1, 0}, {1, 1}, {0, 1}, n);
    };
    if (open) {
        leaf(-DW - 0.82f, -DW, dP + 0.43f, 1);
        leaf(DW, DW + 0.82f, dP + 0.43f, 1);
        mb.set(L_3D, M_INT_FLAT, gold);
        for (float ha : {-DW - 0.74f, DW + 0.70f}) mb.quad(P(ha, yP + 1.0f, dP + 0.44f), P(ha + 0.04f, yP + 1.0f, dP + 0.44f), P(ha + 0.04f, yP + 1.4f, dP + 0.44f), P(ha, yP + 1.4f, dP + 0.44f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0));
        return;
    }
    // закрыто: снаружи - дверь с фасадного атласа, изнутри - дуб
    mb.set(L_3D, M_BANK, WHITE);
    const float u0 = (512 + 58) / 1024.0f, u1 = (512 + 198) / 1024.0f, v0 = 150 / 1024.0f, v1 = 0.4985f;
    mb.quad(P(-DW, yP, dP + 0.06f), P(DW, yP, dP + 0.06f), P(DW, yD, dP + 0.06f), P(-DW, yD, dP + 0.06f), {u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}, F.dir(-1, 0, 0));
    leaf(-DW, 0, dP + 0.12f, 1);
    leaf(0, DW, dP + 0.12f, 1);
}
