// Шаг 5.27: аэропорт. Аэровокзал со стеклянными фасадами (общий зал с регистрацией, досмотром, кафе, киоском и кассой;
// зал ожидания с креслами, выходами на посадку и duty free), площадь со стоянкой, перрон с телетрапами, вышка, ангар,
// рулёжная дорожка и взлётная полоса за краем карты. Размеры - airport.h, проходимость - airport.cpp.
// Вывески, табло, витрины - атлас airport_atlas.jpg (tools/make_airport.py). Оси: a - вдоль улицы, d - вглубь участка.
static void buildAirport(const City& city, MeshBuilder& mb) {
    if (!city.hasAir) return;
    using namespace air;
    Frame F(city.airO.x, city.airO.z, std::atan2(city.airN.z, city.airN.x));
    auto P = [&](float a, float y, float d) { return F.at(d, y, a); };
    const Color white = rgb(236, 238, 240), steel = rgb(150, 156, 164), dark = rgb(44, 48, 56), blue = rgb(22, 66, 140), navy = rgb(26, 34, 62);
    const Color cWall = rgb(238, 240, 242), yellow = rgb(240, 196, 40), cGlass = {150, 196, 222, 58};
    const float yF = FLOOR;
    // ---- помощники
    auto gnd = [&](int layer, int mat, Color c, float a0, float d0, float a1, float d1, float uvS) {      // покрытие на земле (слой без теста глубины)
        mb.set(layer, mat, c);
        for (float x = a0; x < a1 - 0.01f; x += 100.0f) {
            float x1 = std::min(a1, x + 100.0f);
            Vector3 p0 = P(x, 0, d0), p1 = P(x1, 0, d0), p2 = P(x1, 0, d1), p3 = P(x, 0, d1);
            mb.quad(p0, p1, p2, p3, {p0.x / uvS, p0.z / uvS}, {p1.x / uvS, p1.z / uvS}, {p2.x / uvS, p2.z / uvS}, {p3.x / uvS, p3.z / uvS}, UP);
        }
    };
    auto line = [&](float a0, float d0, float a1, float d1, float w, Color c) {                          // полоса разметки
        float l = std::hypot(a1 - a0, d1 - d0);
        if (l < 1e-3f) return;
        float na = -(d1 - d0) / l * w * 0.5f, nd = (a1 - a0) / l * w * 0.5f;
        mb.set(L_MARK, M_WHITE, c);
        mb.quad(P(a0 - na, 0, d0 - nd), P(a1 - na, 0, d1 - nd), P(a1 + na, 0, d1 + nd), P(a0 + na, 0, d0 + nd), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP);
    };
    auto flat = [&](float a0, float d0, float a1, float d1, float y, bool up, int mat, Color c, float uvS = 2.0f) {
        mb.set(L_3D, mat, c);
        mb.quad(P(a0, y, d0), P(a1, y, d0), P(a1, y, d1), P(a0, y, d1), {a0 / uvS, d0 / uvS}, {a1 / uvS, d0 / uvS}, {a1 / uvS, d1 / uvS}, {a0 / uvS, d1 / uvS}, {0, up ? 1.0f : -1.0f, 0});
    };
    auto bx = [&](float a0, float d0, float a1, float d1, float y0, float y1, int mat, Color c, float uvS = 1.5f, bool bottom = false) {
        mb.set(L_3D, mat, c);
        mb.box(F, d0, y0, a0, d1, y1, a1, uvS, bottom);
    };
    // панель: A слева, B справа для того, кто на неё смотрит; off - отступ к зрителю
    auto panelN = [&](float aA, float dA, float aB, float dB2, float off, Vector3& pa, Vector3& pb) {
        pa = P(aA, 0, dA); pb = P(aB, 0, dB2);
        Vector3 n = Vector3Normalize({-(pb.z - pa.z), 0, pb.x - pa.x});
        pa.x += n.x * off; pa.z += n.z * off; pb.x += n.x * off; pb.z += n.z * off;
        return n;
    };
    auto pan = [&](float aA, float dA, float aB, float dB2, float y0, float y1, float off, int mat, Color c, float uvS = 2.0f) {
        Vector3 pa, pb, n = panelN(aA, dA, aB, dB2, off, pa, pb);
        float u = std::hypot(pb.x - pa.x, pb.z - pa.z) / uvS;
        mb.set(L_3D, mat, c);
        mb.quad({pa.x, y0, pa.z}, {pb.x, y0, pb.z}, {pb.x, y1, pb.z}, {pa.x, y1, pa.z}, {0, y1 / uvS}, {u, y1 / uvS}, {u, y0 / uvS}, {0, y0 / uvS}, n);
    };
    auto tex = [&](float aA, float dA, float aB, float dB2, float y0, float y1, float off, const AirUV& t) {      // кусок атласа
        Vector3 pa, pb, n = panelN(aA, dA, aB, dB2, off, pa, pb);
        mb.set(L_3D, M_AIRPORT, WHITE);
        mb.quad({pa.x, y0, pa.z}, {pb.x, y0, pb.z}, {pb.x, y1, pb.z}, {pa.x, y1, pa.z}, {t.u0, t.v1}, {t.u1, t.v1}, {t.u1, t.v0}, {t.u0, t.v0}, n);
    };
    auto glass = [&](float aA, float dA, float aB, float dB2, float y0, float y1) {
        Vector3 pa, pb, n = panelN(aA, dA, aB, dB2, 0, pa, pb);
        mb.set(L_3D, M_GLASS, cGlass);
        mb.quad({pa.x, y0, pa.z}, {pb.x, y0, pb.z}, {pb.x, y1, pb.z}, {pa.x, y1, pa.z}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, n);
    };
    auto beam = [&](float a0, float y0, float d0, float a1, float y1, float d1, float w, float h, int mat, Color c) {
        mb.set(L_3D, mat, c);
        mb.beam(P(a0, y0, d0), P(a1, y1, d1), w, h);
    };
    auto cyl = [&](float a, float d, float y0, float y1, float r0, float r1, int sides, int mat, Color c) {
        mb.set(L_3D, mat, c);
        mb.cyl(F, d, a, y0, y1, r0, r1, sides, 1.5f, true);
    };
    // вывеска на подвесах под потолком, видна с двух сторон: front - лицо к улице, back - лицо к перрону
    auto hang = [&](float a0, float a1, float d, float y0, float y1, const AirUV& front, const AirUV& back) {
        bx(a0 - 0.04f, d - 0.03f, a1 + 0.04f, d + 0.03f, y0 - 0.04f, y1 + 0.04f, M_INT_FLAT, dark, 1.0f, true);
        tex(a0, d, a1, d, y0, y1, 0.035f, front);
        tex(a1, d, a0, d, y0, y1, 0.035f, back);
        for (float ra : {a0 + 0.25f, a1 - 0.25f}) beam(ra, y1, d, ra, CEIL, d, 0.025f, 0.025f, M_INT_FLAT, steel);
    };
    // ряд кресел: n мест от a0 вправо, сидящий на линии d смотрит в сторону face (+1 к перрону, -1 к улице)
    auto seats = [&](float a0, int n, float d, float face, Color cs) {
        float a1 = a0 + n * SEAT_W;
        bx(a0 + 0.1f, d - 0.06f, a1 - 0.1f, d + 0.06f, yF + 0.30f, yF + 0.38f, M_INT_FLAT, steel, 1.0f);                // балка
        for (float la : {a0 + 0.35f, (a0 + a1) * 0.5f, a1 - 0.35f}) {
            bx(la - 0.04f, d - 0.05f, la + 0.04f, d + 0.05f, yF, yF + 0.30f, M_INT_FLAT, steel, 1.0f);
            bx(la - 0.05f, d - 0.26f, la + 0.05f, d + 0.26f, yF, yF + 0.03f, M_INT_FLAT, steel, 1.0f);
        }
        for (int k = 0; k < n; k++) {
            float ca = a0 + (k + 0.5f) * SEAT_W, pd = d + face * 0.02f, bd = d - face * 0.27f;
            bx(ca - 0.26f, pd - 0.24f, ca + 0.26f, pd + 0.24f, yF + 0.38f, yF + 0.44f, M_INT_FLAT, cs, 1.0f, true);     // сиденье
            bx(ca - 0.26f, std::min(bd, bd + face * 0.05f), ca + 0.26f, std::max(bd, bd + face * 0.05f), yF + 0.44f, yF + 0.92f, M_INT_FLAT, cs, 1.0f);   // спинка
        }
        for (int k = 0; k <= n; k += (n >= 8 ? 4 : n))                                                                 // подлокотники по краям секций
            bx(a0 + k * SEAT_W - 0.025f, d - 0.24f, a0 + k * SEAT_W + 0.025f, d + 0.22f, yF + 0.44f, yF + 0.62f, M_INT_FLAT, steel, 1.0f);
    };
    auto stanchion = [&](float a, float d0, float d1, int n) {                                           // столбики с лентой
        for (int k = 0; k < n; k++) {
            float d = d0 + (d1 - d0) * k / (n - 1);
            cyl(a, d, yF, yF + 0.95f, 0.03f, 0.03f, 6, M_INT_FLAT, steel);
            cyl(a, d, yF, yF + 0.03f, 0.16f, 0.16f, 8, M_INT_FLAT, dark);
        }
        pan(a, d0, a, d1, yF + 0.84f, yF + 0.92f, 0, M_INT_FLAT, blue);
        pan(a, d1, a, d0, yF + 0.84f, yF + 0.92f, 0, M_INT_FLAT, blue);
    };

    // ================================================================ земля: площадь, стоянка, перрон, рулёжка, полоса
    gnd(L_HARD, M_PAVERS, WHITE, -46.0f, 3.4f, 46.0f, DF + 0.2f, 2.0f);
    gnd(L_HARD, M_CONCRETE, rgb(188, 196, 212), -FENCE_A, FENCE_D, FENCE_A, AP_D, 6.0f);                 // перрон: бетонные плиты
    gnd(L_KERB, M_CONCRETE, rgb(215, 212, 205), -110.4f, 4.6f, -45.6f, 25.9f, 3.0f);
    gnd(L_ROAD, M_ASPHALT_YARD, rgb(226, 226, 226), -110.0f, 5.0f, -46.0f, 25.5f, 5.0f);                 // стоянка
    gnd(L_ROAD, M_ASPHALT_YARD, rgb(226, 226, 226), -81.5f, -0.4f, -74.5f, 5.2f, 5.0f);                  // въезд с улицы
    gnd(L_ROAD, M_ASPHALT, rgb(236, 236, 236), FENCE_A, RW_D - TW_HW, RW_A0, RW_D + TW_HW, 6.0f);        // рулёжная дорожка
    gnd(L_ROAD, M_ASPHALT, rgb(214, 214, 214), RW_A0, RW_D - RW_HW, RW_A1, RW_D + RW_HW, 6.0f);          // взлётная полоса
    gnd(L_ROAD, M_ASPHALT_YARD, rgb(226, 226, 226), city.airGateA - 3.0f, COR_D0 - 0.5f, city.airGateA + 3.0f, RW_D - TW_HW, 5.0f);    // от служебных ворот к рулёжке
    {
        const Color wl = rgb(232, 232, 226), yl = rgb(236, 196, 50);
        for (int i = 0; i <= 10; i++) { line(-108.0f + i * 2.5f, 7.0f, -108.0f + i * 2.5f, 12.0f, 0.12f, wl); line(-73.0f + i * 2.5f, 7.0f, -73.0f + i * 2.5f, 12.0f, 0.12f, wl); }
        for (int i = 0; i <= 24; i++) line(-108.0f + i * 2.5f, 18.5f, -108.0f + i * 2.5f, 23.5f, 0.12f, wl);
        // перрон: оси стоянок, стоп-линии, ось руления, площадки техники
        for (int g = 0; g < 3; g++) {
            float ga = GATE_A[g];
            line(ga, NOSE_D + 2.0f, ga, RW_D - 12.0f, 0.3f, yl);
            line(ga, RW_D - 12.0f, ga + 12.0f, RW_D, 0.3f, yl);
            line(ga - 1.6f, NOSE_D + 4.4f, ga + 1.6f, NOSE_D + 4.4f, 0.4f, yl);
            float e0 = ga - 14.6f, e1 = ga - 6.0f;                                                       // место для тележек и тягача
            line(e0, 38.5f, e1, 38.5f, 0.15f, wl); line(e0, 44.5f, e1, 44.5f, 0.15f, wl); line(e0, 38.5f, e0, 44.5f, 0.15f, wl); line(e1, 38.5f, e1, 44.5f, 0.15f, wl);
            for (int k = 0; k < 5; k++) line(e0 + 0.6f + k * 1.7f, 38.6f, e0 + 2.0f + k * 1.7f, 44.4f, 0.12f, wl);
        }
        line(-44.0f, RW_D, RW_A0 + 60.0f, RW_D, 0.3f, yl);
        for (float ed : {RW_D - TW_HW + 0.6f, RW_D + TW_HW - 0.6f}) line(FENCE_A, ed, RW_A0, ed, 0.25f, yl);
        line(-FENCE_A + 4.0f, 37.4f, FENCE_A - 4.0f, 37.4f, 0.2f, rgb(200, 60, 50));                      // красная линия вдоль вокзала
        // взлётная полоса: края, осевая, пороги, зоны приземления
        for (float ed : {RW_D - RW_HW + 1.5f, RW_D + RW_HW - 1.5f}) for (float x = RW_A0; x < RW_A1; x += 100.0f) line(x, ed, std::min(RW_A1, x + 100.0f), ed, 0.9f, wl);
        for (float x = RW_A0 + 70.0f; x < RW_A1 - 70.0f; x += 50.0f) line(x, RW_D, x + 30.0f, RW_D, 0.9f, wl);
        for (float end : {RW_A0 + 8.0f, RW_A1 - 38.0f})
            for (int k = 0; k < 6; k++) for (float sg : {-1.0f, 1.0f}) line(end, RW_D + sg * (3.0f + k * 3.2f), end + 30.0f, RW_D + sg * (3.0f + k * 3.2f), 1.8f, wl);
        for (float tz : {RW_A0 + 160.0f, RW_A0 + 310.0f, RW_A1 - 190.0f, RW_A1 - 340.0f}) {
            bool aim = std::fabs(tz - RW_A0 - 310.0f) < 1.0f || std::fabs(tz - RW_A1 + 340.0f) < 1.0f;
            for (float sg : {-1.0f, 1.0f}) line(tz, RW_D + sg * 9.0f, tz + (aim ? 45.0f : 22.0f), RW_D + sg * 9.0f, aim ? 6.0f : 3.0f, wl);
        }
    }

    // ================================================================ вокзал снаружи
    const float yG0 = 0.38f, yG1 = 5.7f;                    // остекление: от цоколя до пояса под кровлей
    // цоколь, торцы, пояс над стеклом
    for (float sg : {-1.0f, 1.0f}) {
        float e0 = sg < 0 ? -HW : HW - 1.0f, e1 = e0 + 1.0f;
        bx(e0, DF, e1, DF + WT, 0, WALL_H, M_WHITE, white, 2.0f);                                         // пилоны по краям фасада
        bx(e0, DB - WT, e1, DB, 0, WALL_H, M_WHITE, white, 2.0f);
        float w0 = sg < 0 ? -HW : HW - WT;
        bx(w0, DF + WT, w0 + WT, DB - WT, 0, WALL_H, M_WHITE, white, 2.0f);                               // торцевые стены
        float fa = sg < 0 ? -HW - 0.012f : HW + 0.012f;
        if (sg < 0) { pan(fa, DB, fa, DF, 6.25f, 6.7f, 0, M_WHITE, blue); pan(fa, DB, fa, DF, 0, 0.5f, 0, M_WHITE, rgb(96, 100, 108)); }
        else { pan(fa, DF, fa, DB, 6.25f, 6.7f, 0, M_WHITE, blue); pan(fa, DF, fa, DB, 0, 0.5f, 0, M_WHITE, rgb(96, 100, 108)); }
    }
    bx(-HW + 1.0f, DF, HW - 1.0f, DF + WT, yG1, WALL_H, M_WHITE, white, 2.0f, true);
    bx(-HW + 1.0f, DB - WT, HW - 1.0f, DB, yG1, WALL_H, M_WHITE, white, 2.0f, true);
    // фасад к улице: цоколь с проёмами дверей, витраж, импосты
    {
        const float d0 = DF + 0.12f;
        float edges[] = {-HW + 1.0f, -DOOR_A - DOOR_HW, -DOOR_A + DOOR_HW, DOOR_A - DOOR_HW, DOOR_A + DOOR_HW, HW - 1.0f};
        for (int k = 0; k < 5; k += 2) {
            bx(edges[k], DF + 0.04f, edges[k + 1], DF + 0.30f, 0, yG0, M_WHITE, rgb(96, 100, 108), 2.0f);
            glass(edges[k], d0, edges[k + 1], d0, yG0, yG1);
        }
        for (float da : {-DOOR_A, DOOR_A}) {
            glass(da - DOOR_HW, d0, da + DOOR_HW, d0, 2.7f, yG1);                                         // над дверью стекло продолжается
            bx(da - DOOR_HW - 0.12f, DF - 0.06f, da - DOOR_HW, DF + WT, 0, 2.82f, M_WHITE, dark, 1.0f);    // портал
            bx(da + DOOR_HW, DF - 0.06f, da + DOOR_HW + 0.12f, DF + WT, 0, 2.82f, M_WHITE, dark, 1.0f);
            bx(da - DOOR_HW - 0.12f, DF - 0.06f, da + DOOR_HW + 0.12f, DF + WT, 2.7f, 2.82f, M_WHITE, dark, 1.0f, true);
            for (float sg : {-1.0f, 1.0f}) glass(da + sg * DOOR_HW, DF + 0.2f, da + sg * (DOOR_HW + 1.35f), DF + 0.2f, yG0, 2.6f);     // створки, уехавшие в стороны
            flat(da - DOOR_HW, DF - 0.6f, da + DOOR_HW, DF + 1.6f, yF + 0.006f, true, M_INT_FLAT, rgb(52, 54, 58));                   // грязезащитный ковёр
        }
        tex(-DOOR_A - 1.3f, DF, -DOOR_A + 1.3f, DF, 2.95f, 3.75f, 0.09f, AT_S_DEPART);
        tex(DOOR_A - 1.3f, DF, DOOR_A + 1.3f, DF, 2.95f, 3.75f, 0.09f, AT_S_ARRIVE);
        for (float ma = -HW + 1.0f; ma <= HW - 0.99f; ma += 2.0f) {
            bool inDoor = std::fabs(std::fabs(ma) - DOOR_A) < DOOR_HW - 0.01f;
            bx(ma - 0.04f, DF + 0.02f, ma + 0.04f, DF + 0.16f, inDoor ? 2.82f : yG0, yG1, M_WHITE, steel, 1.0f);
        }
        bx(-HW + 1.0f, DF + 0.04f, HW - 1.0f, DF + 0.16f, 2.95f, 3.03f, M_WHITE, steel, 1.0f);
        // перронный фасад: витраж, двери выходов с порталами
        const float b0 = DB - 0.12f;
        float prev = -HW + 1.0f;
        for (int g = 0; g <= 3; g++) {
            float e = g < 3 ? GATE_A[g] - 0.9f : HW - 1.0f;
            bx(prev, DB - 0.30f, e, DB - 0.04f, 0, yG0, M_WHITE, rgb(96, 100, 108), 2.0f);
            glass(e, b0, prev, b0, yG0, yG1);
            if (g < 3) {
                float ga = GATE_A[g];
                glass(ga + 0.9f, b0, ga - 0.9f, b0, 2.5f, yG1);
                bx(ga - 0.98f, DB - WT, ga - 0.9f, DB + 0.04f, 0, 2.5f, M_WHITE, dark, 1.0f);
                bx(ga + 0.9f, DB - WT, ga + 0.98f, DB + 0.04f, 0, 2.5f, M_WHITE, dark, 1.0f);
                bx(ga - 0.98f, DB - WT, ga + 0.98f, DB + 0.04f, 2.42f, 2.5f, M_WHITE, dark, 1.0f, true);
                prev = ga + 0.9f;
            }
        }
        for (float ma = -HW + 1.0f; ma <= HW - 0.99f; ma += 2.0f) bx(ma - 0.04f, DB - 0.16f, ma + 0.04f, DB - 0.02f, yG0, yG1, M_WHITE, steel, 1.0f);
        bx(-HW + 1.0f, DB - 0.16f, HW - 1.0f, DB - 0.04f, 2.95f, 3.03f, M_WHITE, steel, 1.0f);
    }
    // кровля, козырёк над площадью на колоннах, фонарь верхнего света, вентиляция
    flat(-HW - 0.5f, DF - 0.4f, HW + 0.5f, DB + 0.5f, WALL_H + 0.02f, true, M_METAL_GRAY, rgb(168, 172, 176), 3.0f);
    bx(-HW - 0.5f, DF - 0.4f, HW + 0.5f, DB + 0.5f, WALL_H - 0.3f, WALL_H, M_WHITE, white, 2.0f, true);
    bx(-HW - 0.5f, 5.2f, HW + 0.5f, DF - 0.4f, 6.5f, 6.9f, M_WHITE, white, 2.0f, true);
    pan(-HW - 0.5f, 5.19f, HW + 0.5f, 5.19f, 6.5f, 6.9f, 0, M_WHITE, blue);
    for (float ca : {-36.0f, -24.0f, -12.0f, 0.0f, 12.0f, 24.0f, 36.0f}) {
        cyl(ca, 6.0f, 0, 6.5f, 0.2f, 0.2f, 10, M_WHITE, rgb(206, 210, 216));
        cyl(ca, 6.0f, 0, 0.12f, 0.34f, 0.34f, 10, M_CONCRETE, rgb(150, 150, 146));
        flat(ca - 1.6f, 6.6f, ca + 1.6f, 7.2f, 6.495f, false, M_EMISSIVE, rgb(255, 244, 220));           // светильники под козырьком
    }
    bx(-28.0f, 16.5f, 28.0f, 20.5f, WALL_H, WALL_H + 1.1f, M_WHITE, rgb(132, 170, 200), 2.0f);
    flat(-28.2f, 16.3f, 28.2f, 20.7f, WALL_H + 1.1f, true, M_METAL_GRAY, rgb(190, 194, 198), 3.0f);
    for (float va : {-34.0f, -12.0f, 14.0f, 34.0f}) { bx(va - 1.2f, 28.0f, va + 1.2f, 30.4f, WALL_H, WALL_H + 1.0f, M_METAL_GRAY, rgb(186, 190, 194), 2.0f); bx(va - 0.9f, 31.0f, va + 0.9f, 32.4f, WALL_H, WALL_H + 0.6f, M_METAL_GRAY, rgb(150, 154, 158), 2.0f); }
    // название на кровле: буквы на раме лицом к улице
    {
        const float sw = 17.6f, sh = 1.9f, sd = 6.2f, sy = 7.15f;
        tex(-sw / 2, sd, sw / 2, sd, sy, sy + sh, 0, AT_NAME);
        pan(sw / 2, sd + 0.1f, -sw / 2, sd + 0.1f, sy, sy + sh, 0, M_WHITE, rgb(70, 74, 82));
        bx(-sw / 2, sd, sw / 2, sd + 0.1f, sy - 0.06f, sy, M_WHITE, dark, 1.0f, true);
        for (float fa = -sw / 2 + 0.6f; fa <= sw / 2; fa += 4.1f) { beam(fa, 6.9f, sd + 0.05f, fa, sy, sd + 0.05f, 0.1f, 0.1f, M_METAL_GRAY, dark); beam(fa, 6.9f, sd + 1.4f, fa, sy + sh * 0.8f, sd + 0.1f, 0.07f, 0.07f, M_METAL_GRAY, dark); }
    }
    // флаги, указатели «такси» и «парковка»
    static const Color FLAGS[3][3] = {{{250, 250, 250, 255}, {24, 70, 170, 255}, {212, 44, 34, 255}}, {{212, 44, 34, 255}, {250, 250, 250, 255}, {40, 110, 200, 255}}, {{250, 250, 250, 255}, {22, 66, 140, 255}, {250, 250, 250, 255}}};
    for (int k = 0; k < 3; k++) {
        float fa = 42.5f + k * 2.0f, fd = 6.2f;
        cyl(fa, fd, 0, 9.0f, 0.06f, 0.04f, 6, M_METAL_GRAY, rgb(210, 212, 216));
        for (int s = 0; s < 3; s++) {
            float y1 = 8.9f - s * 0.42f, y0 = y1 - 0.42f;
            Vector3 q0 = P(fa + 0.05f, y0, fd), q1 = P(fa + 2.0f, y0 - 0.1f, fd + 0.25f), q2 = P(fa + 2.0f, y1 - 0.1f, fd + 0.25f), q3 = P(fa + 0.05f, y1, fd);
            mb.set(L_3D, M_WHITE, FLAGS[k][s]);
            mb.quad(q0, q1, q2, q3, {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(-1, 0, 0));
            mb.quad(q0, q1, q2, q3, {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0));
        }
    }
    auto roadSign = [&](float a, float d, float w, float h, const AirUV& t) {
        cyl(a, d, 0, 2.3f + h, 0.045f, 0.045f, 6, M_METAL_GRAY, steel);
        tex(a - w / 2, d - 0.05f, a + w / 2, d - 0.05f, 2.3f, 2.3f + h, 0, t);
        tex(a + w / 2, d + 0.05f, a - w / 2, d + 0.05f, 2.3f, 2.3f + h, 0, t);
    };
    roadSign(10.0f, 3.9f, 1.6f, 0.62f, AT_S_TAXI);
    roadSign(-72.6f, 4.3f, 1.9f, 0.53f, AT_S_PARK);

    // ================================================================ интерьер: полы, потолки, стены
    flat(-IN_A, DF, IN_A, P0, yF, true, M_INT_GRANITE, rgb(255, 252, 246), 3.0f);
    flat(-IN_A, P0, IN_A, DB, yF, true, M_INT_GRANITE, rgb(226, 230, 240), 3.0f);
    flat(-IN_A, DF + 0.1f, IN_A, DB - 0.1f, CEIL, false, M_INT_FLAT, rgb(232, 234, 238), 2.4f);
    for (float ca = -36.0f; ca <= 36.1f; ca += 6.0f) bx(ca - 3.06f, DF + 0.4f, ca - 2.94f, DB - 0.4f, CEIL - 0.25f, CEIL, M_INT_FLAT, rgb(206, 210, 216), 1.0f, true);     // балки перекрытия
    for (float la = -36.0f; la <= 36.1f; la += 6.0f)
        for (float ld : {13.4f, 18.4f, 23.4f, 29.8f, 33.4f}) flat(la - 1.5f, ld - 0.22f, la + 1.5f, ld + 0.22f, CEIL - 0.01f, false, M_INT_LIGHT, WHITE);
    flat(-IN_A, AISLE - 0.9f, 22.0f, AISLE - 0.75f, yF + 0.004f, true, M_INT_FLAT, rgb(196, 200, 206));      // направляющие полосы на полу
    flat(-IN_A, AISLE + 0.75f, 22.0f, AISLE + 0.9f, yF + 0.004f, true, M_INT_FLAT, rgb(196, 200, 206));
    // торцевые стены изнутри, пояс над витражами
    for (float sg : {-1.0f, 1.0f}) {
        float wa = sg * IN_A;
        if (sg < 0) { pan(wa, DF + WT, wa, DB - WT, yF, CEIL, 0, M_INT_WALL, cWall); pan(wa, DF + WT, wa, DB - WT, yF, yF + 0.12f, 0.01f, M_INT_FLAT, dark); pan(wa, DF + WT, wa, DB - WT, 3.6f, 3.9f, 0.01f, M_INT_FLAT, blue); }
        else { pan(wa, DB - WT, wa, DF + WT, yF, CEIL, 0, M_INT_WALL, cWall); pan(wa, DB - WT, wa, DF + WT, yF, yF + 0.12f, 0.01f, M_INT_FLAT, dark); pan(wa, DB - WT, wa, DF + WT, 3.6f, 3.9f, 0.01f, M_INT_FLAT, blue); }
    }
    pan(IN_A, IN_D0, -IN_A, IN_D0, yG1, CEIL, 0, M_INT_WALL, cWall);
    pan(-IN_A, IN_D1, IN_A, IN_D1, yG1, CEIL, 0, M_INT_WALL, cWall);
    // перегородка между залами: проёмы досмотра (с интроскопом) и двери «выход в город»
    {
        const float o0 = SEC_A0 - 0.12f, o1 = 3.2f, yO = 2.5f, yA = 2.4f;
        auto part = [&](float a0, float a1, float y0, float y1) {
            pan(a0, P0, a1, P0, y0, y1, 0, M_INT_WALL, cWall);                                             // сторона общего зала
            pan(a1, P1, a0, P1, y0, y1, 0, M_INT_WALL, cWall);                                             // сторона зала ожидания
        };
        part(-IN_A, ARR_A0, yF, CEIL); part(ARR_A1, o0, yF, CEIL); part(o1, IN_A, yF, CEIL);
        part(ARR_A0, ARR_A1, yA, CEIL); part(o0, o1, yO, CEIL);
        for (float ja : {ARR_A0, ARR_A1, o0, o1}) {
            bool left = ja == ARR_A0 || ja == o0;
            float top = (ja == ARR_A0 || ja == ARR_A1) ? yA : yO;
            if (left) pan(ja, P0, ja, P1, yF, top, 0, M_INT_FLAT, rgb(210, 214, 220)); else pan(ja, P1, ja, P0, yF, top, 0, M_INT_FLAT, rgb(210, 214, 220));
        }
        flat(ARR_A0, P0, ARR_A1, P1, yA, false, M_INT_FLAT, rgb(210, 214, 220));
        flat(o0, P0, o1, P1, yO, false, M_INT_FLAT, rgb(210, 214, 220));
        for (float y : {yF, 3.6f}) {                        // плинтус и синий пояс на перегородке
            float h = y == yF ? 0.12f : 0.3f; Color c = y == yF ? dark : blue;
            for (int k = 0; k < 3; k++) {
                float a0 = k == 0 ? -IN_A : k == 1 ? ARR_A1 : o1, a1 = k == 0 ? ARR_A0 : k == 1 ? o0 : IN_A;
                pan(a0, P0, a1, P0, y, y + h, 0.01f, M_INT_FLAT, c); pan(a1, P1, a0, P1, y, y + h, 0.01f, M_INT_FLAT, c);
            }
        }
        // вывески над проёмами
        tex(o0 + 0.1f, P0, o0 + 2.95f, P0, 2.62f, 3.32f, 0.02f, AT_S_SECURITY);
        tex(ARR_A0 - 0.05f, P0, ARR_A1 + 0.05f, P0, 2.5f, 3.14f, 0.02f, AT_S_ARRIVE);
        tex(ARR_A1 + 0.2f, P1, ARR_A0 - 0.2f, P1, 2.5f, 3.09f, 0.02f, AT_S_EXIT);
        // табло
        tex(-6.7f, P0, -0.7f, P0, 3.45f, 6.44f, 0.065f, AT_BOARD_DEP);
        bx(-6.8f, P0 - 0.05f, -0.6f, P0, 3.37f, 6.52f, M_INT_FLAT, rgb(24, 26, 30), 1.0f, true);
        tex(3.7f, P0, 8.7f, P0, 3.7f, 6.19f, 0.065f, AT_BOARD_ARR);
        bx(3.6f, P0 - 0.05f, 8.8f, P0, 3.62f, 6.27f, M_INT_FLAT, rgb(24, 26, 30), 1.0f, true);
        tex(9.5f, P1, 3.5f, P1, 3.3f, 6.29f, 0.065f, AT_BOARD_DEP);
        bx(3.4f, P1, 9.6f, P1 + 0.05f, 3.22f, 6.37f, M_INT_FLAT, rgb(24, 26, 30), 1.0f, true);
        // рамка металлоискателя в проёме
        for (float fa : {SEC_A0 - 0.1f, SEC_A1}) bx(fa, DP - 0.3f, fa + 0.1f, DP + 0.3f, yF, 2.2f, M_INT_FLAT, rgb(222, 224, 228), 1.0f);
        bx(SEC_A0 - 0.1f, DP - 0.3f, SEC_A1 + 0.1f, DP + 0.3f, 2.1f, 2.26f, M_INT_FLAT, rgb(222, 224, 228), 1.0f, true);
        pan(SEC_A0, DP - 0.305f, SEC_A1, DP - 0.305f, 2.13f, 2.23f, 0, M_INT_LIGHT, rgb(80, 220, 120));
        for (float fa : {SEC_A0, SEC_A1}) { float e = fa == SEC_A0 ? 0.004f : -0.004f; mb.set(L_3D, M_INT_LIGHT, rgb(90, 200, 130)); mb.quad(P(fa + e, 1.2f, DP - 0.28f), P(fa + e, 1.2f, DP + 0.28f), P(fa + e, 1.9f, DP + 0.28f), P(fa + e, 1.9f, DP - 0.28f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(0, 0, fa == SEC_A0 ? 1.0f : -1.0f)); }
        // интроскоп: кожух, тоннель, рольганги на входе и выходе
        bx(1.95f, 24.6f, 3.05f, 27.3f, yF + 0.62f, yF + 1.5f, M_INT_FLAT, rgb(228, 230, 234), 1.0f, true);
        bx(2.02f, 24.6f, 2.98f, 27.3f, yF, yF + 0.62f, M_INT_FLAT, rgb(120, 126, 134), 1.0f);
        pan(2.1f, 24.59f, 2.9f, 24.59f, yF + 0.72f, yF + 1.22f, 0, M_INT_FLAT, rgb(22, 24, 28));
        pan(2.9f, 27.31f, 2.1f, 27.31f, yF + 0.72f, yF + 1.22f, 0, M_INT_FLAT, rgb(22, 24, 28));
        pan(1.95f, 24.58f, 3.05f, 24.58f, yF + 1.26f, yF + 1.44f, 0, M_INT_FLAT, blue);
        for (float r0 : {23.6f, 27.3f}) {
            float r1 = r0 == 23.6f ? 24.6f : 27.6f;
            bx(2.08f, r0, 2.92f, r1, yF + 0.66f, yF + 0.72f, M_INT_FLAT, rgb(176, 180, 186), 1.0f, true);
            for (float lg : {2.1f, 2.86f}) bx(lg, r0 + 0.02f, lg + 0.05f, r0 + 0.07f, yF, yF + 0.66f, M_INT_FLAT, steel, 1.0f);
        }
        bx(2.2f, 23.75f, 2.8f, 24.2f, yF + 0.72f, yF + 0.80f, M_INT_FLAT, rgb(96, 100, 110), 1.0f);        // лоток для вещей
        // пост оператора: стол с монитором, стул
        bx(3.12f, 25.1f, 3.4f, 26.4f, yF, yF + 0.78f, M_INT_FLAT, rgb(206, 210, 216), 1.0f);
        bx(3.14f, 25.45f, 3.2f, 26.05f, yF + 0.85f, yF + 1.30f, M_INT_FLAT, rgb(28, 30, 34), 1.0f);
        tex(3.205f, 25.5f, 3.205f, 26.0f, yF + 0.89f, yF + 1.26f, 0, AT_XRAY);
        bx(3.5f, 25.5f, 4.0f, 26.0f, yF + 0.40f, yF + 0.46f, M_INT_FLAT, rgb(40, 44, 52), 1.0f, true);
        bx(3.96f, 25.5f, 4.02f, 26.0f, yF + 0.46f, yF + 0.95f, M_INT_FLAT, rgb(40, 44, 52), 1.0f);
        cyl(3.75f, 25.75f, yF, yF + 0.40f, 0.04f, 0.04f, 6, M_INT_FLAT, steel);
        stanchion(-0.35f, 19.0f, 25.2f, 4); stanchion(1.75f, 19.0f, 23.4f, 3);
    }

    // ================================================================ общий зал
    // ---- регистрация: пять стоек с весами-транспортёрами, сборная лента у стены, экраны над стойками
    {
        static const AirUV* CK[NDESK] = {&AT_CK_A, &AT_CK_D, &AT_CK_B, &AT_CK_E, &AT_CK_F};      // стойки 2-5: острова, Швейцария, Берлин, Чунцин (шаг 5.73: на экранах были Санкт-Петербург и Пекин)
        static const AirUV* NUM[NDESK] = {&AT_DESK1, &AT_DESK2, &AT_DESK3, &AT_DESK4, &AT_DESK5};
        for (int i = 0; i < NDESK; i++) {
            float ca = DESK_A[i];
            bx(ca - 0.75f, DESK_D, ca + 0.75f, DESK_D + 0.7f, yF, yF + 1.05f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);
            pan(ca - 0.75f, DESK_D - 0.004f, ca + 0.75f, DESK_D - 0.004f, yF + 0.1f, yF + 0.95f, 0, M_INT_FLAT, blue);
            bx(ca - 0.8f, DESK_D - 0.05f, ca + 0.8f, DESK_D + 0.75f, yF + 1.05f, yF + 1.09f, M_INT_FLAT, rgb(60, 64, 72), 1.0f, true);
            tex(ca - 0.2f, DESK_D - 0.008f, ca + 0.2f, DESK_D - 0.008f, yF + 0.32f, yF + 0.72f, 0, *NUM[i]);
            bx(ca - 0.5f, DESK_D + 0.42f, ca - 0.05f, DESK_D + 0.47f, yF + 1.09f, yF + 1.42f, M_INT_FLAT, rgb(30, 32, 36), 1.0f);      // монитор сотрудника
            bx(ca + 0.8f, DESK_D + 0.05f, ca + 1.5f, 25.5f, yF, yF + 0.30f, M_INT_FLAT, rgb(150, 156, 164), 1.0f);                     // весы и транспортёр
            flat(ca + 0.86f, DESK_D + 0.1f, ca + 1.44f, 25.5f, yF + 0.305f, true, M_INT_FLAT, rgb(36, 38, 42));
            bx(ca + 0.8f, DESK_D + 0.05f, ca + 0.86f, DESK_D + 1.0f, yF + 0.30f, yF + 0.8f, M_INT_FLAT, rgb(190, 194, 200), 1.0f);     // бортик у весов
            // экран над стойкой
            if (CK[i]) tex(ca - 0.8f, 23.3f, ca + 0.8f, 23.3f, 2.62f, 3.25f, 0.06f, *CK[i]);
            else pan(ca - 0.8f, 23.3f, ca + 0.8f, 23.3f, 2.62f, 3.25f, 0.06f, M_INT_FLAT, rgb(18, 20, 24));
            stanchion(ca - 0.9f, 18.6f, 21.8f, 3);
        }
        bx(-28.3f, 23.25f, -11.7f, 23.35f, 2.55f, 3.32f, M_INT_FLAT, rgb(34, 36, 42), 1.5f, true);                                    // ферма с экранами
        for (float pa : {-28.3f, -21.75f, -18.25f, -11.8f}) bx(pa, 23.25f, pa + 0.1f, 23.35f, yF, 2.55f, M_INT_FLAT, steel, 1.0f);
        bx(-28.2f, 25.5f, -11.8f, 26.4f, yF, yF + 0.30f, M_INT_FLAT, rgb(150, 156, 164), 1.0f);                                        // сборная лента
        flat(-28.1f, 25.58f, -11.9f, 26.32f, yF + 0.305f, true, M_INT_FLAT, rgb(36, 38, 42));
        static const Color BAGC[4] = {{34, 40, 60, 255}, {170, 38, 44, 255}, {40, 120, 150, 255}, {120, 124, 130, 255}};
        for (int k = 0; k < 6; k++) { float ba = -27.0f + k * 2.7f; bx(ba, 25.7f, ba + 0.62f, 26.14f, yF + 0.31f, yF + 0.55f, M_INT_FLAT, BAGC[k % 4], 1.0f, true); }
        bx(-28.4f, DESK_D + 0.7f, -28.3f, P0, yF, yF + 1.05f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);                                    // бортики по краям зоны
        bx(-11.7f, DESK_D + 0.7f, -11.6f, P0, yF, yF + 1.05f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);
        tex(-27.6f, P0, -26.1f, P0, 1.3f, 3.4f, 0.02f, AT_POSTER1); tex(-14.0f, P0, -12.5f, P0, 1.3f, 3.4f, 0.02f, AT_POSTER2); tex(-20.8f, P0, -19.3f, P0, 1.3f, 3.4f, 0.02f, AT_POSTER3);
        hang(-21.6f, -18.4f, 21.2f, 3.7f, 4.49f, AT_S_CHECKIN, AT_S_EXIT);
    }
    // ---- справочная
    bx(-6.0f, 13.0f, -3.0f, 13.7f, yF, yF + 1.1f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);
    pan(-6.0f, 12.996f, -3.0f, 12.996f, yF + 0.1f, yF + 1.0f, 0, M_INT_FLAT, blue);
    bx(-6.05f, 12.95f, -2.95f, 13.75f, yF + 1.1f, yF + 1.14f, M_INT_FLAT, rgb(60, 64, 72), 1.0f, true);
    for (float sa : {-6.0f, -3.1f}) bx(sa, 13.7f, sa + 0.1f, 15.2f, yF, yF + 1.1f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);
    bx(-6.0f, 15.1f, -3.0f, 15.2f, yF, yF + 2.5f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);
    tex(-5.9f, 15.1f, -3.1f, 15.1f, yF + 1.72f, yF + 2.41f, 0.01f, AT_S_INFO);
    bx(-4.2f, 13.3f, -3.75f, 13.35f, yF + 1.14f, yF + 1.46f, M_INT_FLAT, rgb(30, 32, 36), 1.0f);
    // ---- кресла у витража, указатели под потолком
    seats(-10.8f, 12, 10.95f, 1, rgb(40, 60, 110)); seats(3.6f, 12, 10.95f, 1, rgb(40, 60, 110));
    hang(-17.6f, -14.4f, 14.6f, 3.6f, 4.39f, AT_S_CHECKIN, AT_S_EXIT);
    hang(14.4f, 17.6f, 14.6f, 3.6f, 4.39f, AT_S_GATES, AT_S_EXIT);
    hang(-0.9f, 2.3f, 20.4f, 3.6f, 4.39f, AT_S_GATES, AT_S_BAGGAGE);
    // ---- автоматы с напитками и банкоматы у перегородки
    for (float va : {-5.85f, -4.85f}) { bx(va, 25.85f, va + 0.9f, P0, yF, yF + 1.95f, M_INT_FLAT, rgb(176, 30, 36), 1.0f); tex(va, 25.85f, va + 0.9f, 25.85f, yF + 0.08f, yF + 1.9f, 0.006f, AT_VENDING); }
    for (float va : {4.85f, 5.75f}) { bx(va, 26.05f, va + 0.8f, P0, yF, yF + 1.9f, M_INT_FLAT, rgb(28, 96, 66), 1.0f); tex(va, 26.05f, va + 0.8f, 26.05f, yF + 0.45f, yF + 1.83f, 0.006f, AT_ATM); }
    // ---- киоск «Пресса, сувениры»
    bx(8.0f, 22.6f, 13.0f, 23.25f, yF, yF + 1.0f, M_INT_FLAT, rgb(244, 244, 240), 1.0f);
    pan(8.0f, 22.596f, 13.0f, 22.596f, yF + 0.55f, yF + 0.8f, 0, M_INT_FLAT, rgb(170, 38, 44));
    bx(7.95f, 22.55f, 13.05f, 23.3f, yF + 1.0f, yF + 1.04f, M_INT_FLAT, rgb(70, 50, 38), 1.0f, true);
    for (float sa : {8.0f, 12.92f}) { bx(sa, 23.25f, sa + 0.08f, P0, yF, yF + 2.45f, M_INT_FLAT, rgb(244, 244, 240), 1.0f); bx(sa, 22.6f, sa + 0.08f, 22.68f, yF + 1.04f, yF + 2.45f, M_INT_FLAT, steel, 1.0f); }
    bx(8.0f, 22.6f, 13.0f, 22.72f, yF + 2.45f, yF + 3.2f, M_INT_FLAT, rgb(150, 30, 36), 1.0f, true);
    tex(8.7f, 22.6f, 12.3f, 22.6f, yF + 2.48f, yF + 3.18f, 0.01f, AT_S_PRESS);
    tex(8.2f, P0, 12.8f, P0, yF + 0.2f, yF + 2.95f, 0.03f, AT_SHELF_PRESS);
    for (int k = 0; k < 5; k++) bx(8.4f + k * 0.9f, 22.7f, 8.4f + k * 0.9f + 0.6f, 23.1f, yF + 1.04f, yF + 1.10f, M_INT_FLAT, k % 2 ? rgb(232, 226, 200) : rgb(214, 220, 232), 1.0f);     // стопки газет
    // ---- туалеты: две двери и указатель
    for (float da : {14.6f, 17.0f}) { pan(da - 0.08f, P0, da + 1.08f, P0, yF, yF + 2.2f, 0.012f, M_INT_FLAT, rgb(120, 126, 134)); pan(da, P0, da + 1.0f, P0, yF, yF + 2.12f, 0.02f, M_INT_FLAT, rgb(236, 238, 240)); pan(da + 0.82f, P0, da + 0.9f, P0, yF + 0.95f, yF + 1.15f, 0.03f, M_INT_FLAT, steel); }
    tex(15.3f, P0, 17.3f, P0, yF + 2.32f, yF + 2.94f, 0.02f, AT_S_WC);
    // ---- кафе «Взлёт»: прилавок с витриной, кофемашина, полки и меню на стене, столики
    bx(23.0f, 20.6f, IN_A, 21.4f, yF, yF + 1.08f, M_INT_OAK, rgb(170, 128, 92), 1.5f);
    bx(22.95f, 20.55f, IN_A, 21.45f, yF + 1.08f, yF + 1.12f, M_INT_FLAT, rgb(40, 36, 34), 1.0f, true);
    bx(23.0f, 21.4f, 23.1f, P0, yF, yF + 1.08f, M_INT_OAK, rgb(170, 128, 92), 1.5f);
    bx(24.0f, 20.7f, 28.0f, 21.3f, yF + 1.12f, yF + 1.16f, M_INT_FLAT, rgb(232, 232, 228), 1.0f);
    for (int k = 0; k < 7; k++) bx(24.2f + k * 0.52f, 20.82f, 24.2f + k * 0.52f + 0.34f, 21.16f, yF + 1.16f, yF + 1.24f, M_INT_FLAT, k % 3 == 0 ? rgb(214, 170, 96) : k % 3 == 1 ? rgb(170, 110, 60) : rgb(236, 214, 170), 1.0f);     // выпечка
    mb.set(L_3D, M_GLASS, {200, 222, 235, 46});
    mb.box(F, 20.68f, yF + 1.12f, 23.98f, 21.32f, yF + 1.52f, 28.02f, 1.0f);
    bx(30.6f, 20.75f, 31.3f, 21.3f, yF + 1.12f, yF + 1.72f, M_INT_FLAT, rgb(186, 190, 196), 1.0f);            // кофемашина
    bx(30.7f, 20.74f, 31.2f, 20.76f, yF + 1.3f, yF + 1.5f, M_INT_FLAT, rgb(30, 32, 36), 1.0f);
    bx(33.0f, 20.8f, 33.5f, 21.2f, yF + 1.12f, yF + 1.42f, M_INT_FLAT, rgb(34, 36, 40), 1.0f);                // касса
    for (float pa : {23.0f, 31.25f, IN_A - 0.12f}) bx(pa, 20.6f, pa + 0.12f, 20.72f, yF + 1.12f, yF + 2.7f, M_INT_FLAT, rgb(70, 50, 38), 1.0f);
    bx(23.0f, 20.6f, IN_A, 20.74f, yF + 2.7f, yF + 3.6f, M_INT_OAK, rgb(120, 86, 60), 1.5f, true);
    tex(29.4f, 20.6f, 33.2f, 20.6f, yF + 2.72f, yF + 3.58f, 0.01f, AT_S_CAFE);
    tex(24.0f, P0, 29.0f, P0, yF + 0.9f, yF + 3.4f, 0.03f, AT_SHELF_CAFE);
    tex(33.6f, P0, 38.6f, P0, yF + 0.9f, yF + 3.4f, 0.03f, AT_SHELF_CAFE);
    tex(29.6f, P0, 33.0f, P0, yF + 1.7f, yF + 3.4f, 0.03f, AT_MENU);
    bx(23.2f, 25.9f, IN_A, P0, yF, yF + 0.9f, M_INT_OAK, rgb(140, 100, 72), 1.5f);                           // рабочий стол у стены
    for (float ta : {25.0f, 29.5f, 34.0f}) for (float td : {13.2f, 17.0f}) {
        cyl(ta, td, yF, yF + 0.72f, 0.05f, 0.05f, 6, M_INT_FLAT, steel);
        cyl(ta, td, yF, yF + 0.03f, 0.24f, 0.24f, 8, M_INT_FLAT, steel);
        cyl(ta, td, yF + 0.72f, yF + 0.76f, 0.42f, 0.42f, 10, M_INT_OAK, rgb(200, 160, 120));
        for (float sg : {-1.0f, 1.0f}) {
            float ca = ta + sg * 0.8f;
            bx(ca - 0.21f, td - 0.21f, ca + 0.21f, td + 0.21f, yF + 0.40f, yF + 0.45f, M_INT_FLAT, rgb(180, 60, 48), 1.0f, true);
            bx(std::min(ca + sg * 0.17f, ca + sg * 0.21f), td - 0.21f, std::max(ca + sg * 0.17f, ca + sg * 0.21f), td + 0.21f, yF + 0.45f, yF + 0.88f, M_INT_FLAT, rgb(180, 60, 48), 1.0f);
            for (float lx : {-0.18f, 0.15f}) for (float lz : {-0.18f, 0.15f}) bx(ca + lx, td + lz, ca + lx + 0.03f, td + lz + 0.03f, yF, yF + 0.40f, M_INT_FLAT, steel, 1.0f);
        }
    }
    // ---- авиакасса у левой стены: прилавок, стекло, вывеска
    bx(-37.7f, 11.5f, -37.0f, 17.5f, yF, yF + 1.1f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);
    pan(-36.996f, 11.5f, -36.996f, 17.5f, yF + 0.1f, yF + 1.0f, 0, M_INT_FLAT, blue);
    bx(-37.75f, 11.45f, -36.95f, 17.55f, yF + 1.1f, yF + 1.14f, M_INT_FLAT, rgb(60, 64, 72), 1.0f, true);
    glass(-37.3f, 17.5f, -37.3f, 11.5f, yF + 1.34f, yF + 2.4f);
    for (float pd : {11.5f, 13.5f, 15.5f, 17.42f}) bx(-37.34f, pd, -37.26f, pd + 0.08f, yF + 1.14f, yF + 2.4f, M_INT_FLAT, steel, 1.0f);
    for (float sd : {11.42f, 17.5f}) bx(-IN_A, sd, -37.0f, sd + 0.08f, yF, yF + 2.4f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);
    bx(-IN_A, 11.42f, -36.9f, 17.58f, yF + 2.4f, yF + 3.3f, M_INT_FLAT, rgb(34, 60, 120), 1.0f, true);
    tex(-36.9f, 13.2f, -36.9f, 15.8f, yF + 2.45f, yF + 3.25f, 0.01f, AT_S_TICKETS);
    bx(-38.2f, 14.0f, -38.14f, 14.5f, yF + 1.14f, yF + 1.5f, M_INT_FLAT, rgb(30, 32, 36), 1.0f);
    // ---- левая и правая стены: плакаты, служебная дверь
    tex(-IN_A, 18.6f, -IN_A, 20.1f, 1.2f, 3.3f, 0.02f, AT_POSTER1); tex(-IN_A, 20.6f, -IN_A, 22.1f, 1.2f, 3.3f, 0.02f, AT_POSTER2);
    pan(-IN_A, 23.9f, -IN_A, 25.0f, yF, yF + 2.15f, 0.012f, M_INT_FLAT, rgb(120, 126, 134)); pan(-IN_A, 23.98f, -IN_A, 24.92f, yF, yF + 2.08f, 0.02f, M_INT_FLAT, rgb(196, 200, 206));
    tex(-IN_A, 23.95f, -IN_A, 24.95f, yF + 2.2f, yF + 2.45f, 0.02f, AT_S_STAFF);
    tex(IN_A, 14.5f, IN_A, 13.0f, 1.2f, 3.3f, 0.02f, AT_POSTER3); tex(IN_A, 18.0f, IN_A, 16.5f, 1.2f, 3.3f, 0.02f, AT_POSTER1);

    // ================================================================ зал ожидания
    for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) seats(CLUSTER_A[c] - ROW_N * SEAT_W * 0.5f, ROW_N, ROW_D[r], ROW_FACE[r], (c + r / 2) % 2 ? rgb(40, 60, 110) : rgb(56, 62, 76));
    {
        static const AirUV* GT[3] = {&AT_GATE1, &AT_GATE2, &AT_GATE3};
        static const AirUV* FL[3] = {&AT_CK_A, &AT_CK_B, &AT_CK_C};      // шаг 5.73: у выхода 2 (отсюда улетает игрок) - рейс в Швейцарию
        for (int g = 0; g < 3; g++) {
            float ga = GATE_A[g];
            // двери выхода: закрытые створки с окошками, табло над ними, стойка контроля
            pan(ga - 0.9f, IN_D1 + 0.1f, ga + 0.9f, IN_D1 + 0.1f, yF, 2.42f, 0, M_INT_FLAT, rgb(120, 130, 144));
            for (float sg : {-1.0f, 1.0f}) pan(ga + sg * 0.45f - 0.22f, IN_D1 + 0.1f, ga + sg * 0.45f + 0.22f, IN_D1 + 0.1f, 1.2f, 2.0f, 0.01f, M_INT_FLAT, rgb(70, 110, 150));
            pan(ga - 0.015f, IN_D1 + 0.1f, ga + 0.015f, IN_D1 + 0.1f, yF, 2.42f, 0.012f, M_INT_FLAT, dark);
            pan(ga + 0.9f, DB + 0.02f, ga - 0.9f, DB + 0.02f, 0, 2.42f, 0, M_WHITE, rgb(120, 130, 144));        // те же двери со стороны перрона
            bx(ga - 1.0f, IN_D1 - 0.06f, ga + 2.3f, IN_D1, 2.5f, 3.4f, M_INT_FLAT, rgb(24, 26, 30), 1.0f, true);
            tex(ga - 0.95f, IN_D1 - 0.06f, ga + 0.95f, IN_D1 - 0.06f, 2.56f, 3.34f, 0.006f, *GT[g]);
            tex(ga + 1.02f, IN_D1 - 0.06f, ga + 2.25f, IN_D1 - 0.06f, 2.7f, 3.18f, 0.006f, *FL[g]);
            bx(ga + 1.1f, 34.2f, ga + 1.7f, IN_D1 - 0.1f, yF, yF + 1.08f, M_INT_FLAT, rgb(240, 242, 244), 1.0f);
            pan(ga + 1.096f, IN_D1 - 0.1f, ga + 1.096f, 34.2f, yF + 0.1f, yF + 0.98f, 0, M_INT_FLAT, blue);
            bx(ga + 1.05f, 34.15f, ga + 1.75f, IN_D1 - 0.05f, yF + 1.08f, yF + 1.12f, M_INT_FLAT, rgb(60, 64, 72), 1.0f, true);
            bx(ga + 1.45f, 34.6f, ga + 1.5f, 35.1f, yF + 1.12f, yF + 1.44f, M_INT_FLAT, rgb(30, 32, 36), 1.0f);
            stanchion(ga - 1.0f, 34.6f, 35.4f, 2);
        }
    }
    // ---- duty free в правом торце: прилавок, стеллажи, вывеска
    bx(34.6f, 28.2f, 35.3f, 34.2f, yF, yF + 1.0f, M_INT_FLAT, rgb(246, 244, 238), 1.0f);
    pan(34.596f, 34.2f, 34.596f, 28.2f, yF + 0.72f, yF + 0.9f, 0, M_INT_FLAT, rgb(200, 164, 84));
    bx(34.55f, 28.15f, 35.35f, 34.25f, yF + 1.0f, yF + 1.04f, M_INT_FLAT, rgb(34, 30, 28), 1.0f, true);
    for (float sd : {28.2f, 34.12f}) bx(35.3f, sd, IN_A, sd + 0.08f, yF, yF + 2.6f, M_INT_FLAT, rgb(246, 244, 238), 1.0f);
    tex(IN_A, 33.7f, IN_A, 28.7f, yF + 0.2f, yF + 3.2f, 0.03f, AT_SHELF_DUTY);
    tex(39.3f, 28.28f, 35.5f, 28.28f, yF + 0.3f, yF + 2.5f, 0.01f, AT_SHELF_DUTY);
    tex(35.5f, 34.12f, 39.3f, 34.12f, yF + 0.3f, yF + 2.5f, 0.01f, AT_SHELF_DUTY);
    bx(34.6f, 28.2f, 34.74f, 34.2f, yF + 2.6f, yF + 3.45f, M_INT_FLAT, rgb(28, 26, 26), 1.0f, true);
    tex(34.6f, 32.8f, 34.6f, 29.6f, yF + 2.63f, yF + 3.42f, 0.01f, AT_S_DUTY);
    for (float pd : {28.2f, 34.08f}) bx(34.6f, pd, 34.72f, pd + 0.12f, yF + 1.04f, yF + 2.6f, M_INT_FLAT, rgb(200, 164, 84), 1.0f);
    for (int k = 0; k < 6; k++) bx(34.75f, 28.6f + k * 0.9f, 35.15f, 28.6f + k * 0.9f + 0.4f, yF + 1.04f, yF + 1.04f + 0.18f + 0.05f * (k % 3), M_INT_FLAT, k % 2 ? rgb(200, 164, 84) : rgb(150, 40, 60), 1.0f);
    // ---- левый торец: автоматы, туалеты, плакат
    for (float vd : {28.1f, 29.05f}) { bx(-IN_A, vd, -38.75f, vd + 0.9f, yF, yF + 1.95f, M_INT_FLAT, rgb(176, 30, 36), 1.0f); tex(-38.75f, vd, -38.75f, vd + 0.9f, yF + 0.08f, yF + 1.9f, 0.006f, AT_VENDING); }
    for (float dd : {31.0f, 33.0f}) { pan(-IN_A, dd - 0.08f, -IN_A, dd + 1.08f, yF, yF + 2.2f, 0.012f, M_INT_FLAT, rgb(120, 126, 134)); pan(-IN_A, dd, -IN_A, dd + 1.0f, yF, yF + 2.12f, 0.02f, M_INT_FLAT, rgb(236, 238, 240)); }
    tex(-IN_A, 31.5f, -IN_A, 33.5f, yF + 2.32f, yF + 2.94f, 0.02f, AT_S_WC);
    tex(-33.0f, P1, -34.5f, P1, 1.2f, 3.3f, 0.02f, AT_POSTER2); tex(-20.0f, P1, -21.5f, P1, 1.2f, 3.3f, 0.02f, AT_POSTER3); tex(22.0f, P1, 20.5f, P1, 1.2f, 3.3f, 0.02f, AT_POSTER1);
    hang(-10.6f, -7.4f, 28.6f, 3.3f, 4.09f, AT_S_GATES, AT_S_EXIT);

    // ================================================================ перрон
    // ---- телетрапы: ротонда у стены, наклонная галерея, кабина у двери самолёта на опоре с колёсами
    for (int g = 0; g < 3; g++) {
        float ga = GATE_A[g];
        const Color body = rgb(226, 230, 234);
        bx(ga - 1.2f, DB + 0.02f, ga + 2.1f, DB + 2.3f, 0, 3.3f, M_WHITE, body, 2.0f, true);
        flat(ga - 1.3f, DB, ga + 2.2f, DB + 2.4f, 3.32f, true, M_METAL_GRAY, rgb(160, 164, 170), 2.0f);
        const float doorD = NOSE_D + 3.8f, y1 = 2.5f;
        beam(ga + 1.3f, 1.55f, DB + 1.6f, ga + 4.3f, y1 + 1.2f, doorD - 1.4f, 2.3f, 2.5f, M_WHITE, body);
        beam(ga + 1.3f, 1.75f, DB + 1.6f, ga + 4.3f, y1 + 1.4f, doorD - 1.4f, 2.36f, 0.7f, M_WHITE, rgb(60, 84, 120));     // лента окон
        bx(ga + 1.86f, doorD - 1.6f, ga + 5.2f, doorD + 1.5f, y1, y1 + 2.6f, M_WHITE, body, 2.0f, true);
        pan(ga + 1.855f, doorD + 1.3f, ga + 1.855f, doorD - 1.3f, y1 + 0.2f, y1 + 2.4f, 0, M_WHITE, rgb(40, 44, 52));       // гармошка у борта
        pan(ga + 5.21f, doorD - 1.6f, ga + 5.21f, doorD + 1.5f, y1 + 1.0f, y1 + 1.9f, 0, M_WHITE, rgb(60, 84, 120));
        bx(ga + 4.0f, doorD - 0.25f, ga + 4.5f, doorD + 0.25f, 0.5f, y1, M_METAL_GRAY, rgb(120, 126, 134), 1.0f);            // опора
        bx(ga + 3.5f, doorD - 0.9f, ga + 5.0f, doorD + 0.9f, 0.3f, 0.62f, M_METAL_GRAY, rgb(236, 196, 50), 1.0f, true);
        for (float wd : {-0.75f, 0.75f}) for (float wa : {3.6f, 4.9f}) bx(ga + wa - 0.14f, doorD + wd - 0.3f, ga + wa + 0.14f, doorD + wd + 0.3f, 0, 0.6f, M_WHITE, rgb(26, 26, 28), 1.0f);
        bx(ga - 0.9f, DB + 2.3f, ga + 2.0f, DB + 2.4f, 2.0f, 3.0f, M_WHITE, rgb(240, 196, 40), 1.0f);
        tex(ga + 1.1f, DB + 2.41f, ga + 0.1f, DB + 2.41f, 2.05f, 2.95f, 0, g == 0 ? AT_STAND1 : g == 1 ? AT_STAND2 : AT_STAND3);
    }
    // ---- вышка управления с пристройкой
    {
        const float ta = 62.0f, td = 46.0f;
        bx(ta - 8.0f, td - 6.0f, ta + 8.0f, td + 6.0f, 0, 4.2f, M_WHITE, white, 2.0f, true);
        flat(ta - 8.2f, td - 6.2f, ta + 8.2f, td + 6.2f, 4.22f, true, M_METAL_GRAY, rgb(160, 164, 170), 3.0f);
        pan(ta - 8.0f, td - 6.01f, ta + 8.0f, td - 6.01f, 1.4f, 2.6f, 0, M_WHITE, rgb(60, 84, 120));
        pan(ta - 8.0f, td - 6.01f, ta + 8.0f, td - 6.01f, 3.7f, 4.1f, 0, M_WHITE, blue);
        tex(ta - 3.0f, td - 6.0f, ta + 3.0f, td - 6.0f, 2.75f, 4.2f, 0.03f, AT_TOWER);
        cyl(ta, td, 4.2f, 22.0f, 3.0f, 2.5f, 8, M_CONCRETE, rgb(232, 232, 228));
        cyl(ta, td, 22.0f, 22.6f, 2.6f, 4.9f, 8, M_WHITE, white);
        cyl(ta, td, 22.6f, 25.4f, 4.7f, 5.5f, 8, M_WHITE, rgb(46, 70, 96));                              // остекление кабины диспетчеров
        cyl(ta, td, 25.4f, 25.9f, 5.9f, 5.7f, 8, M_WHITE, white);
        cyl(ta, td, 25.9f, 26.6f, 1.6f, 1.4f, 8, M_METAL_GRAY, rgb(170, 174, 180));
        cyl(ta, td, 26.6f, 33.0f, 0.09f, 0.05f, 5, M_METAL_GRAY, rgb(200, 60, 50));
        bx(ta - 0.2f, td - 0.2f, ta + 0.2f, td + 0.2f, 33.0f, 33.4f, M_EMISSIVE, rgb(255, 60, 40), 1.0f, true);
        for (int k = 0; k < 8; k++) { float an = k * 0.7853982f + 0.3927f; cyl(ta + std::cos(an) * 5.05f, td + std::sin(an) * 5.05f, 22.6f, 25.4f, 0.08f, 0.09f, 4, M_WHITE, white); }
    }
    // ---- ангар слева и топливные ёмкости
    {
        const float h0 = -106.0f, h1 = -76.0f, d0 = 64.0f, d1 = 104.0f, hh = 9.5f, hr = 13.5f, hm = (h0 + h1) * 0.5f;
        const Color wallC = rgb(214, 220, 226), roofC = rgb(130, 150, 176);
        bx(h0, d0, h1, d1, 0, hh, M_METAL_GRAY, wallC, 3.0f);
        mb.set(L_3D, M_METAL_GRAY, roofC);
        mb.quad(P(h0 - 0.5f, hh, d0 - 0.5f), P(h0 - 0.5f, hh, d1 + 0.5f), P(hm, hr, d1 + 0.5f), P(hm, hr, d0 - 0.5f), {0, 0}, {14, 0}, {14, 5}, {0, 5}, UP);
        mb.quad(P(hm, hr, d0 - 0.5f), P(hm, hr, d1 + 0.5f), P(h1 + 0.5f, hh, d1 + 0.5f), P(h1 + 0.5f, hh, d0 - 0.5f), {0, 0}, {14, 0}, {14, 5}, {0, 5}, UP);
        mb.set(L_3D, M_METAL_GRAY, wallC);
        mb.tri(P(h0, hh, d0), P(h1, hh, d0), P(hm, hr, d0), {0, 0}, {10, 0}, {5, 1.3f}, F.dir(-1, 0, 0));
        mb.tri(P(h1, hh, d1), P(h0, hh, d1), P(hm, hr, d1), {0, 0}, {10, 0}, {5, 1.3f}, F.dir(1, 0, 0));
        pan(h1 + 0.02f, d0 + 4.0f, h1 + 0.02f, d1 - 4.0f, 0, 8.4f, 0, M_WHITE, rgb(150, 160, 172));       // ворота к перрону
        pan(h1 + 0.03f, d0 + 16.0f, h1 + 0.03f, d1 - 16.0f, 0, 8.2f, 0, M_WHITE, rgb(30, 34, 40));         // приоткрыты: внутри темно
        for (float gd = d0 + 4.0f; gd <= d1 - 3.9f; gd += 4.0f) pan(h1 + 0.04f, gd - 0.06f, h1 + 0.04f, gd + 0.06f, 0, 8.4f, 0, M_WHITE, rgb(110, 118, 128));
        pan(h1 + 0.03f, d0, h1 + 0.03f, d1, 8.5f, 9.3f, 0, M_WHITE, blue);
        for (float fa : {-100.0f, -91.0f}) {
            cyl(fa, 46.0f, 0, 6.4f, 3.4f, 3.4f, 14, M_WHITE, rgb(238, 238, 234));
            cyl(fa, 46.0f, 6.4f, 7.0f, 3.4f, 0.4f, 14, M_WHITE, rgb(220, 220, 216));
            pan(fa - 1.2f, 46.0f - 3.42f, fa + 1.2f, 46.0f - 3.42f, 2.6f, 3.4f, 0, M_WHITE, rgb(200, 60, 50));
        }
        beam(-100.0f, 0.4f, 46.0f, -91.0f, 0.4f, 46.0f, 0.25f, 0.25f, M_METAL_GRAY, steel);
    }
    // ---- мачты освещения перрона
    for (float ma : {-74.0f, -15.0f, 15.0f, 92.0f}) {
        const float md = 38.6f;
        cyl(ma, md, 0, 19.0f, 0.3f, 0.16f, 8, M_METAL_GRAY, rgb(176, 180, 186));
        bx(ma - 1.5f, md - 0.2f, ma + 1.5f, md + 0.5f, 19.0f, 19.8f, M_METAL_GRAY, rgb(70, 74, 82), 1.0f, true);
        mb.set(L_3D, M_EMISSIVE, rgb(255, 246, 224));
        mb.quad(P(ma - 1.4f, 19.05f, md + 0.52f), P(ma + 1.4f, 19.05f, md + 0.52f), P(ma + 1.4f, 19.75f, md + 0.52f), P(ma - 1.4f, 19.75f, md + 0.52f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(1, 0, 0));
    }
    // ---- техника: тягач с багажными тележками, ленточный погрузчик, буксировщик, заправщик, самоходный трап, конусы
    auto wheels = [&](float a0, float d0, float a1, float d1, float r) {      // четыре колеса по углам прямоугольника
        for (float wa : {a0, a1}) for (float wd : {d0, d1}) bx(wa - 0.12f, wd - r, wa + 0.12f, wd + r, 0, r * 2, M_WHITE, rgb(24, 24, 26), 1.0f);
    };
    {
        static const Color BAGC[5] = {{34, 40, 60, 255}, {170, 38, 44, 255}, {40, 120, 150, 255}, {120, 124, 130, 255}, {60, 90, 50, 255}};
        const float ca = -38.6f;                              // у правого борта самолёта на стоянке 1
        bx(ca - 0.75f, 49.0f, ca + 0.75f, 51.6f, 0.3f, 1.0f, M_WHITE, rgb(240, 196, 40), 1.0f, true);       // тягач
        bx(ca - 0.7f, 50.4f, ca + 0.7f, 51.4f, 1.0f, 1.9f, M_WHITE, rgb(60, 70, 84), 1.0f);
        flat(ca - 0.78f, 50.3f, ca + 0.78f, 51.5f, 1.92f, true, M_WHITE, rgb(240, 196, 40));
        wheels(ca - 0.7f, 49.4f, ca + 0.7f, 51.2f, 0.3f);
        for (int k = 0; k < 3; k++) {
            float c0 = 52.4f + k * 3.0f;
            bx(ca - 0.7f, c0, ca + 0.7f, c0 + 2.5f, 0.42f, 0.55f, M_WHITE, rgb(150, 156, 164), 1.0f, true);
            wheels(ca - 0.62f, c0 + 0.4f, ca + 0.62f, c0 + 2.1f, 0.21f);
            for (float pd : {c0 + 0.03f, c0 + 2.41f}) bx(ca - 0.7f, pd, ca + 0.7f, pd + 0.06f, 0.55f, 1.45f, M_WHITE, rgb(150, 156, 164), 1.0f);
            for (int b = 0; b < 5; b++) { float ba = ca - 0.62f + (b % 2) * 0.66f, bd = c0 + 0.15f + (b / 2) * 0.76f; bx(ba, bd, ba + 0.58f, bd + 0.68f, 0.55f, 0.85f + 0.12f * ((b + k) % 3), M_WHITE, BAGC[(b + k * 2) % 5], 1.0f, true); }
            beam(ca, 0.48f, c0 - 0.5f, ca, 0.48f, c0, 0.06f, 0.06f, M_METAL_GRAY, steel);
        }
        // ленточный погрузчик у багажного люка
        bx(-35.4f, 51.8f, -33.2f, 53.2f, 0.3f, 0.9f, M_WHITE, rgb(236, 238, 240), 1.0f, true);
        wheels(-35.1f, 52.0f, -33.5f, 53.0f, 0.3f);
        beam(-35.6f, 0.95f, 52.5f, -31.9f, 2.0f, 52.5f, 0.9f, 0.16f, M_WHITE, rgb(40, 42, 48));
    }
    bx(4.2f, 40.2f, 6.4f, 44.6f, 0.25f, 0.95f, M_WHITE, rgb(236, 238, 240), 1.0f, true);                      // буксировщик у стоянки 2
    bx(4.5f, 40.5f, 6.1f, 41.9f, 0.95f, 1.55f, M_WHITE, rgb(60, 70, 84), 1.0f);
    pan(4.2f, 40.19f, 6.4f, 40.19f, 0.3f, 0.6f, 0, M_WHITE, rgb(240, 196, 40));
    wheels(4.3f, 41.0f, 6.3f, 43.8f, 0.42f);
    {
        const float fa = 39.0f;                               // заправщик у крыла борта на стоянке 3
        bx(fa - 1.2f, 58.0f, fa + 1.2f, 60.2f, 0.5f, 2.6f, M_WHITE, blue, 1.0f, true);
        pan(fa - 1.0f, 57.99f, fa + 1.0f, 57.99f, 1.5f, 2.4f, 0, M_WHITE, rgb(60, 84, 120));
        bx(fa - 1.15f, 60.3f, fa + 1.15f, 67.0f, 0.9f, 2.9f, M_WHITE, rgb(240, 240, 236), 1.5f, true);
        pan(fa - 1.16f, 67.0f, fa - 1.16f, 60.3f, 1.6f, 2.2f, 0, M_WHITE, rgb(240, 120, 30));
        pan(fa + 1.16f, 60.3f, fa + 1.16f, 67.0f, 1.6f, 2.2f, 0, M_WHITE, rgb(240, 120, 30));
        bx(fa - 0.5f, 58.2f, fa + 0.5f, 67.0f, 0.5f, 0.9f, M_METAL_GRAY, rgb(60, 62, 68), 1.0f);
        wheels(fa - 1.05f, 58.9f, fa + 1.05f, 62.5f, 0.5f); wheels(fa - 1.05f, 64.6f, fa + 1.05f, 66.0f, 0.5f);
    }
    {
        const float sa = 15.0f;                               // самоходный трап между стоянками 2 и 3
        bx(sa - 1.1f, 40.0f, sa + 1.1f, 45.6f, 0.4f, 1.0f, M_WHITE, rgb(236, 238, 240), 1.0f, true);
        bx(sa - 1.0f, 40.2f, sa + 1.0f, 41.6f, 1.0f, 1.9f, M_WHITE, rgb(60, 70, 84), 1.0f);
        wheels(sa - 1.0f, 40.9f, sa + 1.0f, 44.8f, 0.4f);
        beam(sa, 1.2f, 41.8f, sa, 3.3f, 46.6f, 1.5f, 0.25f, M_WHITE, rgb(210, 214, 220));
        for (float ra : {sa - 0.78f, sa + 0.78f}) beam(ra, 2.1f, 41.8f, ra, 4.2f, 46.6f, 0.05f, 0.05f, M_WHITE, blue);
        bx(sa - 0.8f, 46.5f, sa + 0.8f, 47.7f, 3.25f, 3.4f, M_WHITE, rgb(210, 214, 220), 1.0f, true);
        for (float ra : {sa - 0.78f, sa + 0.78f}) beam(ra, 4.3f, 46.6f, ra, 4.3f, 47.7f, 0.05f, 0.05f, M_WHITE, blue);
        for (float pa : {sa - 0.6f, sa + 0.6f}) beam(pa, 1.0f, 44.6f, pa, 3.25f, 46.9f, 0.1f, 0.1f, M_METAL_GRAY, steel);
    }
    for (int g = 0; g < 3; g++) for (float sg : {-1.0f, 1.0f}) {                                              // конусы у законцовок крыла и у носа
        float ca = GATE_A[g] + sg * 13.2f, cd = NOSE_D + 20.6f;
        cyl(ca, cd, 0, 0.55f, 0.16f, 0.03f, 6, M_WHITE, rgb(240, 110, 30));
        cyl(GATE_A[g] + sg * 2.4f, NOSE_D - 1.2f, 0, 0.55f, 0.16f, 0.03f, 6, M_WHITE, rgb(240, 110, 30));
    }
    // ---- служебные ворота с будкой охраны и шлагбаумом
    {
        const float ga = city.airGateA, gd = COR_D0;
        for (float pa : {ga - 4.0f, ga + 4.0f}) bx(pa - 0.15f, gd - 0.15f, pa + 0.15f, gd + 0.15f, 0, 2.9f, M_WHITE, rgb(60, 64, 72), 1.0f);
        bx(ga - 4.0f, gd - 0.05f, ga + 4.0f, gd + 0.05f, 0.25f, 2.3f, M_METAL_GRAY, rgb(120, 150, 190), 2.0f, true);
        bx(ga - 4.0f, gd - 0.08f, ga + 4.0f, gd + 0.08f, 2.3f, 2.42f, M_WHITE, rgb(60, 64, 72), 1.0f, true);
        bx(ga + 6.2f, gd - 3.4f, ga + 8.6f, gd - 0.6f, 0, 2.7f, M_WHITE, white, 2.0f, true);                  // будка охраны справа от проезда
        flat(ga + 5.9f, gd - 3.7f, ga + 8.9f, gd - 0.3f, 2.72f, true, M_METAL_GRAY, rgb(96, 100, 108), 2.0f);
        pan(ga + 6.19f, gd - 0.9f, ga + 6.19f, gd - 3.1f, 1.1f, 2.2f, 0, M_WHITE, rgb(60, 84, 120));
        pan(ga + 6.5f, gd - 3.41f, ga + 8.3f, gd - 3.41f, 1.1f, 2.2f, 0, M_WHITE, rgb(60, 84, 120));
        cyl(ga + 5.0f, gd - 5.0f, 0, 1.1f, 0.09f, 0.09f, 6, M_WHITE, rgb(236, 238, 240));
        for (int k = 0; k < 8; k++) beam(ga + 5.0f - k * 1.0f, 1.05f, gd - 5.0f, ga + 4.0f - k * 1.0f, 1.05f, gd - 5.0f, 0.08f, 0.1f, M_WHITE, k % 2 ? rgb(236, 238, 240) : rgb(210, 44, 36));
        tex(ga - 1.9f, gd - 0.06f, ga + 1.9f, gd - 0.06f, 1.2f, 2.15f, 0, AT_S_STAFF);
    }
    // ---- ветроуказатель, огни рулёжки и полосы
    cyl(150.0f, 72.0f, 0, 6.0f, 0.07f, 0.05f, 6, M_WHITE, rgb(236, 238, 240));
    for (int k = 0; k < 4; k++) {
        float a0 = 150.0f + k * 0.55f, a1 = a0 + 0.55f, r0 = 0.42f - k * 0.07f, r1 = r0 - 0.07f, yc = 5.6f - k * 0.1f;
        mb.set(L_3D, M_WHITE, k % 2 ? rgb(244, 244, 240) : rgb(236, 100, 30));
        for (float sd : {-1.0f, 1.0f}) mb.quad(P(a0, yc - r0, 72.0f + sd * r0 * 0.6f), P(a1, yc - 0.1f - r1, 72.0f + sd * r1 * 0.6f), P(a1, yc - 0.1f + r1, 72.0f + sd * r1 * 0.6f), P(a0, yc + r0, 72.0f + sd * r0 * 0.6f), {0, 0}, {1, 0}, {1, 1}, {0, 1}, F.dir(sd, 0, 0));
    }
    auto lamp = [&](float a, float d, Color c, float s = 0.16f) { bx(a - s, d - s, a + s, d + s, 0.12f, 0.12f + s * 2, M_EMISSIVE, c, 1.0f, true); bx(a - 0.04f, d - 0.04f, a + 0.04f, d + 0.04f, 0, 0.12f, M_METAL_GRAY, steel, 1.0f); };
    for (float x = FENCE_A + 10.0f; x < RW_A0; x += 30.0f) for (float ed : {RW_D - TW_HW - 0.8f, RW_D + TW_HW + 0.8f}) lamp(x, ed, rgb(60, 110, 255));
    for (float x = RW_A0; x <= RW_A1 + 0.1f; x += 60.0f) for (float ed : {RW_D - RW_HW - 1.0f, RW_D + RW_HW + 1.0f}) lamp(x, ed, rgb(255, 250, 230), 0.22f);
    for (int k = 0; k < 8; k++) { float ed = RW_D - RW_HW + 2.0f + k * (RW_HW * 2 - 4.0f) / 7.0f; lamp(RW_A0 - 2.0f, ed, rgb(60, 255, 110), 0.22f); lamp(RW_A1 + 2.0f, ed, rgb(255, 50, 40), 0.22f); }
    for (int k = 1; k <= 8; k++) for (float sd : {-4.0f, 0.0f, 4.0f}) lamp(RW_A1 + 2.0f + k * 45.0f, RW_D + sd, rgb(255, 250, 230), 0.25f);      // огни приближения
    for (int k = 0; k < 4; k++) lamp(RW_A1 - 300.0f, RW_D - RW_HW - 6.0f - k * 2.0f, k < 2 ? rgb(255, 50, 40) : rgb(255, 250, 230), 0.3f);         // глиссадные огни
}
