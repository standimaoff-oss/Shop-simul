    // ======================= шаг 5.30: памятники Берлина, сделанные вручную (включается внутрь buildBerlin) =======================
    const Color sand = rgb(250, 244, 228), bronze = rgb(96, 122, 104), verdigris = rgb(96, 142, 122);
    // ---------------------------------------------------------------- Рейхстаг
    {
        const ber::Box& R = L.reichstag;
        Frame F(BX + R.x, BZ + R.z, R.ang);                 // f - на север, r - на восток
        const float G = 7.0f, M = 21.5f, A = 25.5f;
        const float e = 1.5f / 1024.0f;
        std::vector<Band> bands = {{0, G, 0.5f + e, 0.75f - e}, {G, M, e, 0.5f - e}, {M, A, 0.75f + e, 0.875f - e}};
        for (const ber::Bld& b : L.blds) {
            if (b.special != 1) continue;
            for (const auto& r : b.rings) walls(r, M_BER_REICH, WHITE, bands, 6.0f, 0);
            mb.set(L_3D, M_CONCRETE, rgb(204, 200, 190)); flat(b.rings, A, 4.0f);
        }
        // четыре угловые башни с флагами
        const V2 TW[4] = {{-43.3f, -55.4f}, {27.4f, -55.4f}, {-43.8f, 58.2f}, {27.4f, 58.6f}};
        std::vector<Band> tb = {{A - 0.6f, 39.0f, e, 0.5f - e}, {39.0f, 41.6f, 0.75f + e, 0.875f - e}};
        for (int k = 0; k < 4; k++) {
            const float hx = 7.3f; V2 c = TW[k];
            std::vector<V2> ring = {{c.x - hx, c.z - hx}, {c.x + hx, c.z - hx}, {c.x + hx, c.z + hx}, {c.x - hx, c.z + hx}};
            walls(ring, M_BER_REICH, WHITE, tb, 7.3f, A - 0.6f);
            mb.set(L_3D, M_CONCRETE, rgb(204, 200, 190)); flat({ring}, 41.6f, 4.0f);
            Frame Ft(BX + c.x, BZ + c.z, 0);
            bxF(Ft, -3.2f, -3.2f, 3.2f, 3.2f, 41.6f, 43.4f, M_BER_STONE, sand, 2.0f);
            mb.set(L_3D, M_GLASS, Color{170, 214, 236, 110}); mb.cyl(Ft, 0, 0, 43.4f, 44.6f, 3.0f, 0.4f, 8, 1.0f, false);
            for (float a : {-1.0f, 1.0f}) for (float bq : {-1.0f, 1.0f}) { mb.set(L_3D, M_BER_STONE, sand); mb.cyl(Ft, a * 6.6f, bq * 6.6f, 41.6f, 44.8f, 0.5f, 0.12f, 4, 1.0f, true); }
            mb.set(L_3D, M_WHITE, steel); mb.beam(Ft.at(0, 44.4f, 0), Ft.at(0, 52.5f, 0), 0.16f, 0.16f);
            float fa = 0.4f + k * 0.2f;
            aq(BT_FLAG_DE, Ft.at(0.1f * std::cos(fa), 49.4f, 0.1f * std::sin(fa)), Ft.at(4.6f * std::cos(fa), 49.4f, 4.6f * std::sin(fa)), 2.8f);
        }
        // стеклянный купол: 24 ребра, 12 поясов, внутри зеркальный конус и два спиральных пандуса
        {
            Frame Fd(BX - 6.0f, BZ + 1.0f, 0);
            const float Rd = 19.0f, Hd = 23.0f, Y0 = A + 0.9f; const int NS = 24, NR = 12;
            mb.set(L_3D, M_BER_STONE, sand); mb.cyl(Fd, 0, 0, A, Y0, Rd + 0.5f, Rd + 0.2f, 24, 2.0f, false);
            auto prof = [&](float t, float& r, float& y) { float a = t * 1.5708f; r = Rd * std::pow(std::cos(a), 0.82f); y = Y0 + Hd * std::sin(a); };
            auto pt = [&](int i, float t) { float r, y; prof(t, r, y); float a = 6.2831853f * i / NS; return Fd.at(std::cos(a) * r, y, std::sin(a) * r); };
            const float TMAX = 0.90f;
            for (int j = 0; j < NR; j++) {
                float t0 = TMAX * j / NR, t1 = TMAX * (j + 1) / NR;
                for (int i = 0; i < NS; i++) {
                    Vector3 a = pt(i, t0), b = pt(i + 1, t0), c = pt(i + 1, t1), d = pt(i, t1);
                    Vector3 n = Vector3Normalize({(a.x + b.x) * 0.5f - Fd.o.x, 6.0f * t0, (a.z + b.z) * 0.5f - Fd.o.z});
                    mb.set(L_3D, M_GLASS, Color{178, 220, 240, 64});
                    mb.quad(a, b, c, d, {0, 0}, {1, 0}, {1, 1}, {0, 1}, n);
                    mb.quad(a, b, c, d, {0, 0}, {1, 0}, {1, 1}, {0, 1}, Vector3Negate(n));
                    mb.set(L_3D, M_WHITE, rgb(226, 230, 234));
                    mb.beam(a, d, 0.16f, 0.16f);                    // ребро
                    if (j > 0) mb.beam(a, b, 0.09f, 0.09f);         // пояс
                }
            }
            mb.set(L_3D, M_WHITE, rgb(226, 230, 234));
            for (int i = 0; i < NS; i++) mb.beam(pt(i, TMAX), pt(i + 1, TMAX), 0.3f, 0.3f);
            { float rt, yt; prof(TMAX, rt, yt);
              mb.set(L_3D, M_WHITE, rgb(206, 220, 230)); mb.cyl(Fd, 0, 0, Y0 + 1.2f, yt + 0.4f, 1.3f, rt * 0.86f, 20, 2.0f, false);      // зеркальный конус
              mb.set(L_3D, M_WHITE, rgb(236, 238, 240)); mb.cyl(Fd, 0, 0, yt + 0.4f, yt + 0.9f, rt * 1.25f, rt * 1.25f, 20, 2.0f, true); }
            for (int h = 0; h < 2; h++) {                           // пандусы
                const int N = 56;
                for (int s = 0; s < N; s++) {
                    auto at = [&](int q, float inset) { float u = (float)q / N, t = 0.04f + 0.66f * u, r, y; prof(t, r, y); float a = h * 3.14159f + u * 6.2831853f * 1.6f; r -= inset; return Fd.at(std::cos(a) * r, y, std::sin(a) * r); };
                    Vector3 a = at(s, 0.5f), b = at(s, 2.2f), c = at(s + 1, 2.2f), d = at(s + 1, 0.5f);
                    mb.set(L_3D, M_WHITE, rgb(238, 240, 242));
                    mb.quad(a, b, c, d, {0, 0}, {1, 0}, {1, 1}, {0, 1}, UP); mb.quad(a, b, c, d, {0, 0}, {1, 0}, {1, 1}, {0, 1}, Vector3{0, -1, 0});
                }
            }
            mb.set(L_3D, M_WHITE, rgb(230, 232, 236)); mb.cyl(Fd, 0, 0, Y0 + 0.02f, Y0 + 0.1f, Rd - 0.3f, Rd - 0.3f, 24, 3.0f, true);      // пол под куполом
        }
        // шаг 5.87: подход к западному входу - модель ber_forecourt (addModels), полосы-коробки больше нет
        // западный портик: лестница, шесть колонн, антаблемент с надписью, фронтон
        {
            const float W0 = -R.hr;                             // плоскость выступа главного входа
            const float PY = 4.2f, CT = 19.4f;
            bxF(F, -18.5f, W0 - 3.6f, 18.5f, W0 + 0.2f, 0, PY, M_BER_STONE, sand, 2.4f);
            for (int k = 0; k < 10; k++) bxF(F, -17.0f, W0 - 3.6f - (10 - k) * 1.05f, 17.0f, W0 - 3.6f, 0, PY * (k + 1) / 10.0f - 0.01f, M_BER_STONE, rgb(240, 234, 220), 2.4f);
            for (float sg : {-1.0f, 1.0f}) bxF(F, sg > 0 ? 17.0f : -20.0f, W0 - 14.1f, sg > 0 ? 20.0f : -17.0f, W0 - 3.6f, 0, PY + 0.9f, M_BER_STONE, sand, 2.4f);
            for (float cf : {-14.0f, -8.4f, -2.8f, 2.8f, 8.4f, 14.0f}) {
                mb.set(L_3D, M_BER_STONE, sand);
                mb.cyl(F, cf, W0 - 1.9f, PY, PY + 0.7f, 1.25f, 1.1f, 12, 2.0f, false);
                mb.cyl(F, cf, W0 - 1.9f, PY + 0.7f, CT - 1.3f, 0.98f, 0.84f, 14, 2.0f, false);
                mb.cyl(F, cf, W0 - 1.9f, CT - 1.3f, CT - 0.3f, 0.86f, 1.25f, 12, 2.0f, false);                 // капитель
                bxF(F, cf - 1.3f, W0 - 3.2f, cf + 1.3f, W0 - 0.6f, CT - 0.3f, CT, M_BER_STONE, sand, 2.0f, true);
            }
            bxF(F, -17.6f, W0 - 3.4f, 17.6f, W0 + 0.1f, CT, CT + 2.3f, M_BER_STONE, sand, 2.4f, true);
            { Vector3 a = F.at(-13.5f, CT + 0.4f, W0 - 3.43f), b = F.at(13.5f, CT + 0.4f, W0 - 3.43f); aq(BT_DDV, b, a, 1.5f, false); }
            bxF(F, -18.2f, W0 - 3.9f, 18.2f, W0 + 0.1f, CT + 2.3f, CT + 2.8f, M_BER_STONE, sand, 2.4f, true);
            // фронтон
            { const float y0 = CT + 2.8f, y1 = CT + 9.6f, hf = 18.2f, r0 = W0 - 3.7f, r1 = W0 + 0.1f;
              mb.set(L_3D, M_BER_STONE, sand);
              for (float rr : {r0, r1}) mb.tri(F.at(-hf, y0, rr), F.at(hf, y0, rr), F.at(0, y1, rr), {0, 0}, {hf / 1.2f, 0}, {hf / 2.4f, 2.8f}, F.dir(0, 0, rr == r0 ? -1.0f : 1.0f));
              mb.set(L_3D, M_CONCRETE, rgb(176, 180, 176));
              for (float sg : {-1.0f, 1.0f}) mb.quad(F.at(sg * hf, y0, r0 - 0.3f), F.at(sg * hf, y0, r1), F.at(0, y1, r1), F.at(0, y1, r0 - 0.3f), {0, 0}, {1, 0}, {1, 4}, {0, 4}, F.dir(sg * 0.35f, 1, 0));
              for (float cf : {-hf, 0.0f, hf}) { mb.set(L_3D, M_BER_STONE, sand); float yb = cf == 0 ? y1 : y0; mb.cyl(F, cf * 0.97f, r0 + 0.6f, yb, yb + 2.6f, 0.5f, 0.12f, 5, 1.0f, true); } }
            { Vector3 a = F.at(-2.4f, PY, W0 + 0.16f - 0.4f), b = F.at(2.4f, PY, W0 + 0.16f - 0.4f); aq(BT_PORTAL, b, a, 8.2f, false); }
        }
        // восточный вход: низкая лестница и дверь
        { const float E0 = R.hr;
          bxF(F, -9.0f, E0, 9.0f, E0 + 2.4f, 0, 0.5f, M_BER_STONE, rgb(240, 234, 220), 2.4f);
          Vector3 a = F.at(-1.9f, 0.5f, E0 + 0.12f), b = F.at(1.9f, 0.5f, E0 + 0.12f); aq(BT_PORTAL, a, b, 6.2f, false); }
    }
    // ---------------------------------------------------------------- Бранденбургские ворота
    {
        const ber::Box& g = L.gate;
        Frame G(BX + g.x, BZ + g.z, g.ang);                 // f - вдоль проезда на восток, r - поперёк на юг
        const float CH = 13.5f, EH = 16.8f;
        const Color st = rgb(240, 230, 208);
        for (float sg : {-1.0f, 1.0f}) for (float c : {3.7f, 9.25f, 14.8f}) {
            bxF(G, -4.3f, sg * c - 0.62f, 4.3f, sg * c + 0.62f, 0, CH, M_BER_STONE, st, 2.4f);
            for (float t : {-5.0f, 5.0f}) {
                mb.set(L_3D, M_BER_STONE, st);
                mb.cyl(G, t, sg * c, 0, 0.5f, 1.05f, 0.95f, 12, 2.0f, false);
                mb.cyl(G, t, sg * c, 0.5f, CH - 0.5f, 0.88f, 0.72f, 14, 2.0f, false);
                bxF(G, t - 0.98f, sg * c - 0.98f, t + 0.98f, sg * c + 0.98f, CH - 0.5f, CH, M_BER_STONE, st, 2.0f, true);
            }
        }
        bxF(G, -5.9f, -16.3f, 5.9f, 16.3f, CH, EH - 0.5f, M_BER_STONE, st, 2.4f, true);
        bxF(G, -6.3f, -16.7f, 6.3f, 16.7f, EH - 0.5f, EH, M_BER_STONE, st, 2.4f, true);
        for (float s = -15.4f; s < 15.6f; s += 1.1f) for (float t : {-5.92f, 5.92f}) bxF(G, t - 0.03f, s - 0.3f, t + 0.03f, s + 0.3f, CH + 1.5f, EH - 0.7f, M_BER_STONE, rgb(214, 204, 184), 1.0f);       // триглифы
        bxF(G, -4.7f, -13.2f, 4.7f, 13.2f, EH, 19.6f, M_BER_STONE, st, 2.4f, true);
        bxF(G, -3.8f, -6.2f, 3.8f, 6.2f, 19.6f, 20.5f, M_BER_STONE, st, 2.4f, true);
        // квадрига: колесница, четыре коня, Виктория с жезлом; смотрит на восток, на Парижскую площадь
        {
            const float Y = 20.5f;
            auto q = [&](float f0, float r0, float f1, float r1, float y0, float y1) { bxF(G, f0, r0, f1, r1, Y + y0, Y + y1, M_WHITE, verdigris, 1.0f, true); };
            // кони - готовая модель ber_horse (ставит ber::submit)
            q(-2.6f, -1.25f, -0.5f, 1.25f, 0.7f, 1.7f); q(-2.6f, -1.25f, -2.4f, 1.25f, 1.7f, 2.3f);
            for (float wr : {-1.4f, 1.4f}) { mb.set(L_3D, M_WHITE, verdigris); Frame Gw(G.at(-1.5f, 0, wr).x, G.at(-1.5f, 0, wr).z, g.ang + 1.5708f, 1, 0); (void)Gw;
                for (int k = 0; k < 8; k++) { float a0 = k * 0.7854f, a1 = a0 + 0.7854f; mb.beam(G.at(-1.5f + std::cos(a0) * 0.75f, Y + 0.8f + std::sin(a0) * 0.75f, wr), G.at(-1.5f + std::cos(a1) * 0.75f, Y + 0.8f + std::sin(a1) * 0.75f, wr), 0.1f, 0.1f); } }
            q(-1.75f, -0.32f, -1.25f, 0.32f, 1.7f, 3.9f);                                         // Виктория
            q(-1.68f, -0.2f, -1.32f, 0.2f, 3.9f, 4.4f);
            mb.set(L_3D, M_WHITE, verdigris);
            for (float wr : {-1.0f, 1.0f}) mb.tri(G.at(-1.7f, Y + 3.7f, wr * 0.3f), G.at(-2.9f, Y + 4.9f, wr * 1.5f), G.at(-2.2f, Y + 2.5f, wr * 0.6f), {0, 0}, {1, 0}, {0, 1}, G.dir(-1, 0.3f, 0)),
                                           mb.tri(G.at(-1.7f, Y + 3.7f, wr * 0.3f), G.at(-2.9f, Y + 4.9f, wr * 1.5f), G.at(-2.2f, Y + 2.5f, wr * 0.6f), {0, 0}, {1, 0}, {0, 1}, G.dir(1, -0.3f, 0));
            mb.beam(G.at(-1.0f, Y + 2.6f, 0.45f), G.at(-0.8f, Y + 6.3f, 0.45f), 0.07f, 0.07f);      // жезл с венком и орлом
            for (int k = 0; k < 8; k++) { float a0 = k * 0.7854f, a1 = a0 + 0.7854f; mb.beam(G.at(-0.8f, Y + 6.7f + std::sin(a0) * 0.42f, 0.45f + std::cos(a0) * 0.42f), G.at(-0.8f, Y + 6.7f + std::sin(a1) * 0.42f, 0.45f + std::cos(a1) * 0.42f), 0.08f, 0.08f); }
            q(-0.86f, 0.15f, -0.74f, 0.75f, 7.1f, 7.3f); q(-0.86f, 0.39f, -0.74f, 0.51f, 6.5f, 6.9f);
        }
        // караульни по сторонам: залы с колоннадами под двускатной крышей
        for (float sg : {-1.0f, 1.0f}) {
            const float s0 = 19.2f, s1 = 31.2f, t0 = -5.0f, t1 = 20.0f, WH = 8.4f;
            bxF(G, t0, sg > 0 ? s0 : -s1, t1, sg > 0 ? s1 : -s0, 0, WH, M_BER_STONE, st, 2.4f);
            const float sm = sg * (s0 + s1) * 0.5f, hs = (s1 - s0) * 0.5f + 0.5f;
            mb.set(L_3D, M_CONCRETE, rgb(176, 180, 176));
            for (float e : {-1.0f, 1.0f}) mb.quad(G.at(t0 - 0.5f, WH, sm + e * hs), G.at(t1 + 0.5f, WH, sm + e * hs), G.at(t1 + 0.5f, WH + 2.9f, sm), G.at(t0 - 0.5f, WH + 2.9f, sm), {0, 0}, {6, 0}, {6, 2}, {0, 2}, G.dir(0, 1, e * 0.4f));
            mb.set(L_3D, M_BER_STONE, st);
            for (float t : {t0 - 0.02f, t1 + 0.02f}) mb.tri(G.at(t, WH, sm - hs), G.at(t, WH, sm + hs), G.at(t, WH + 2.9f, sm), {0, 0}, {5, 0}, {2.5f, 1.2f}, G.dir(t < 0 ? -1.0f : 1.0f, 0, 0));
            // колоннада между воротами и караульней и вдоль её стены к площади
            bxF(G, t0, sg > 0 ? 16.3f : -s0, 5.9f, sg > 0 ? s0 : -16.3f, 7.4f, WH, M_BER_STONE, st, 2.4f, true);
            for (float t = t0 + 0.8f; t < t1; t += 3.6f) { mb.set(L_3D, M_BER_STONE, st); mb.cyl(G, t, sg * (s0 - 0.75f), 0, 7.4f, 0.5f, 0.42f, 10, 2.0f, false); }
            for (float t = 9.0f; t < t1; t += 3.6f) bxF(G, t - 1.9f, sg > 0 ? s0 - 1.3f : -s0 + 0.0f, t + 1.9f, sg > 0 ? s0 : -s0 + 1.3f, 7.4f, WH, M_BER_STONE, st, 2.4f, true);
            for (float t : {t0 - 0.7f, t1 + 0.7f}) for (float s = s0 + 1.2f; s < s1; s += 3.2f) { mb.set(L_3D, M_BER_STONE, st); mb.cyl(G, t, sg * s, 0, 7.4f, 0.5f, 0.42f, 10, 2.0f, false); }
            for (float t : {t0 - 0.7f, t1 + 0.7f}) bxF(G, t - 0.7f, sg > 0 ? s0 : -s1, t + 0.7f, sg > 0 ? s1 : -s0, 7.4f, WH, M_BER_STONE, st, 2.4f, true);
        }
    }
    // ---------------------------------------------------------------- советский мемориал в Тиргартене
    {
        const ber::Box& m = L.soviet;
        Frame S(BX + m.x, BZ + m.z, m.ang);                 // f - к улице 17 Июня
        const Color gran = rgb(206, 202, 196), olive = rgb(74, 92, 64);
        mb.set(L_HARD, M_PAVING, rgb(240, 236, 228));
        { Vector3 a = S.at(-14, 0, -32), b = S.at(34, 0, -32), c = S.at(34, 0, 32), d = S.at(-14, 0, 32); mb.quad(a, b, c, d, {a.x / 3, a.z / 3}, {b.x / 3, b.z / 3}, {c.x / 3, c.z / 3}, {d.x / 3, d.z / 3}, UP); }
        std::vector<ber::SovPart> parts = ber::sovietParts();
        std::vector<ber::SovPart> pil;
        for (const ber::SovPart& q : parts) if (q.kind <= 1) pil.push_back(q);
        std::sort(pil.begin(), pil.end(), [](const ber::SovPart& a, const ber::SovPart& b) { return a.r < b.r; });
        for (const ber::SovPart& q : parts) {
            switch (q.kind) {
            case 0: bxF(S, q.f - q.hf, q.r - q.hr, q.f + q.hf, q.r + q.hr, 0, q.h, M_BER_STONE, gran, 2.0f); break;
            case 1: {
                bxF(S, q.f - q.hf, q.r - q.hr, q.f + q.hf, q.r + q.hr, 0, q.h, M_BER_STONE, gran, 2.0f);
                bxF(S, q.f - q.hf - 0.3f, q.r - q.hr - 0.3f, q.f + q.hf + 0.3f, q.r + q.hr + 0.3f, q.h, q.h + 0.5f, M_BER_STONE, gran, 2.0f, true);
                // бронзовый солдат - готовая модель ber_soldier (ставит ber::submit)
                break; }
            case 2:             // постамент; танк Т-34-85 - готовая модель ber_tank (ставит ber::submit)
                bxF(S, q.f - q.hf - 0.6f, q.r - q.hr - 0.5f, q.f + q.hf + 0.6f, q.r + q.hr + 0.5f, 0, 1.3f, M_BER_STONE, gran, 2.0f);
                bxF(S, q.f - q.hf - 0.9f, q.r - q.hr - 0.8f, q.f + q.hf + 0.9f, q.r + q.hr + 0.8f, 0, 0.35f, M_BER_STONE, rgb(190, 186, 180), 2.0f);
                break;
            default:            // постамент гаубицы (модель ber_howitzer)
                bxF(S, q.f - q.hf - 0.7f, q.r - q.hr - 0.6f, q.f + q.hf + 0.7f, q.r + q.hr + 0.6f, 0, 1.0f, M_BER_STONE, gran, 2.0f);
                break;
            }
        }
        for (size_t i = 0; i + 1 < pil.size(); i++) {       // перекрытие колоннады
            float ya = std::min(pil[i].h, 7.5f), yb = std::min(pil[i + 1].h, 7.5f);
            mb.set(L_3D, M_BER_STONE, gran);
            mb.beam(S.at(pil[i].f, ya + 0.6f, pil[i].r), S.at(pil[i + 1].f, yb + 0.6f, pil[i + 1].r), 2.0f, 1.2f);
        }
        { Vector3 a = S.at(-5.0f, 8.35f, -9.0f), b = S.at(-5.0f, 8.35f, 9.0f); aq(BT_SOVIET, b, a, 0.72f, false); }
    }
    // ---------------------------------------------------------------- три магазина: пояс под вывеску, козырёк, площадка перед входом
    for (int i = 0; i < ber::NSHOP && city.berBld0 >= 0; i++) {
        const ber::ShopDef& s = ber::SHOPS[i];
        Frame F(BX + s.x, BZ + s.z, s.ang);
        const float H = s.ceil;
        const Color belt = i == 1 ? rgb(52, 96, 70) : i == 0 ? rgb(66, 70, 78) : rgb(236, 228, 210);
        bxF(F, -s.hd - 0.3f, -s.hw - 0.3f, s.hd + 0.3f, s.hw + 0.3f, H + 0.005f, H + 1.05f, i == 2 ? M_BER_STONE : M_WHITE, belt, 2.4f, true);
        bxF(F, -s.hd - 0.45f, -s.hw - 0.45f, s.hd + (i == 1 ? 1.6f : 1.2f), s.hw + 0.45f, H + 1.0f, H + 1.14f, M_WHITE, i == 2 ? rgb(190, 186, 176) : rgb(40, 42, 48), 1.0f, true);
        for (float cf : {-s.hd, s.hd}) for (float cr : {-s.hw, s.hw}) bxF(F, cf - 0.32f, cr - 0.32f, cf + 0.32f, cr + 0.32f, 0, H + 0.01f, i == 2 ? M_BER_STONE : M_WHITE, belt, 2.4f);
        mb.set(L_HARD, M_PAVING, rgb(244, 238, 226));
        { Vector3 a = F.at(-s.hd - 1.0f, 0, -s.hw - 1.5f), b = F.at(s.hd + 6.0f, 0, -s.hw - 1.5f), c = F.at(s.hd + 6.0f, 0, s.hw + 1.5f), d = F.at(-s.hd - 1.0f, 0, s.hw + 1.5f);
          mb.quad(a, b, c, d, {a.x / 3, a.z / 3}, {b.x / 3, b.z / 3}, {c.x / 3, c.z / 3}, {d.x / 3, d.z / 3}, UP); }
        city.buildings[(size_t)city.berBld0 + i].height = H + 1.14f;
    }
    // ---------------------------------------------------------------- вдали: телебашня на Александерплац и колонна Победы
    {
        Frame T(BX + 2249.0f, BZ - 243.0f, 0);
        mb.set(L_3D, M_WHITE, rgb(206, 206, 204));
        mb.cyl(T, 0, 0, 0, 60, 16.0f, 9.0f, 16, 8.0f, false); mb.cyl(T, 0, 0, 60, 200, 9.0f, 5.5f, 16, 8.0f, false);
        mb.set(L_3D, M_WHITE, rgb(190, 196, 204));
        const float SR[8] = {5.5f, 12.0f, 15.2f, 16.0f, 15.2f, 12.0f, 7.0f, 4.0f}, SY[8] = {200, 204, 210, 216, 222, 228, 232, 236};
        for (int k = 0; k < 7; k++) mb.cyl(T, 0, 0, SY[k], SY[k + 1], SR[k], SR[k + 1], 18, 8.0f, false);
        for (int k = 0; k < 6; k++) { mb.set(L_3D, M_WHITE, k % 2 ? rgb(236, 236, 236) : rgb(206, 50, 44)); mb.cyl(T, 0, 0, 236.0f + k * 22.0f, 258.0f + k * 22.0f, 2.6f - k * 0.36f, 2.3f - k * 0.36f, 8, 8.0f, k == 5); }
        Frame V(BX - 1768.0f, BZ + 453.0f, 0);
        bxF(V, -12, -12, 12, 12, 0, 7.0f, M_BER_STONE, rgb(196, 150, 140), 4.0f);
        mb.set(L_3D, M_BER_STONE, rgb(226, 216, 196)); mb.cyl(V, 0, 0, 7, 21, 9.0f, 9.0f, 16, 4.0f, true);
        mb.cyl(V, 0, 0, 21, 51, 3.6f, 3.0f, 14, 4.0f, true); mb.cyl(V, 0, 0, 51, 54, 4.4f, 4.4f, 14, 4.0f, true);
        mb.set(L_3D, M_WHITE, rgb(236, 190, 60));
        mb.cyl(V, 0, 0, 54, 60.5f, 1.3f, 0.7f, 8, 2.0f, true); mb.cyl(V, 0, 0, 60.5f, 62.0f, 0.6f, 0.6f, 6, 2.0f, true);
        for (float wr : {-1.0f, 1.0f}) { mb.tri(V.at(0, 59.5f, wr * 0.5f), V.at(-1.4f, 62.5f, wr * 3.2f), V.at(0, 56.0f, wr * 1.2f), {0, 0}, {1, 0}, {0, 1}, {1, 0, 0}); mb.tri(V.at(0, 59.5f, wr * 0.5f), V.at(-1.4f, 62.5f, wr * 3.2f), V.at(0, 56.0f, wr * 1.2f), {0, 0}, {1, 0}, {0, 1}, {-1, 0, 0}); }
    }
