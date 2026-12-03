    // ======================= шаг 5.34: Пекин подробнее - убранство площади, дорожные знаки, таблички улиц, указатели, растяжки на фонарях =======================
    {
        const Color white = rgb(244, 242, 236), gold = rgb(226, 186, 80);
        // ---- парадные фонари площади: столб на каменной тумбе, венец из девяти матовых шаров
        for (const bj::Pt& p : L.huadeng) {
            Frame F(JX + p.x, JZ + p.z, 0);
            mb.set(L_3D, M_BER_STONE, rgb(236, 232, 224)); mb.cyl(F, 0, 0, 0, 0.9f, 0.62f, 0.5f, 8, 1.5f, true);
            mb.set(L_3D, M_WHITE, rgb(92, 104, 96)); mb.cyl(F, 0, 0, 0.9f, 8.6f, 0.2f, 0.13f, 8, 2.0f, false);
            mb.set(L_3D, M_WHITE, gold); mb.cyl(F, 0, 0, 8.6f, 8.85f, 0.34f, 0.34f, 8, 1.0f, true);
            for (int k = 0; k < 8; k++) { float a = k * 0.7853982f, cx = std::cos(a) * 1.25f, cz = std::sin(a) * 1.25f;
                mb.set(L_3D, M_WHITE, rgb(92, 104, 96)); mb.beam(F.at(0, 8.7f, 0), F.at(cx, 9.0f, cz), 0.05f, 0.05f);
                mb.set(L_3D, M_EMISSIVE, rgb(255, 250, 236)); mb.cyl(F, cx, cz, 9.0f, 9.55f, 0.3f, 0.3f, 6, 1.0f, true); }
            mb.set(L_3D, M_EMISSIVE, rgb(255, 250, 236)); mb.cyl(F, 0, 0, 9.3f, 10.0f, 0.38f, 0.38f, 6, 1.0f, true);
            glow(mb, {JX + p.x, 0, JZ + p.z}, 13.0f, {JX + p.x, 9.4f, JZ + p.z}, 2.6f, rgb(255, 240, 214));
        }
        // ---- два больших экрана: рама на опорах, светящееся полотно с обеих сторон
        int sk = 0;
        for (const bj::Box& b : L.screens) {
            Frame F(JX + b.x, JZ + b.z, b.ang);
            bxF(F, -b.hf, -0.45f, b.hf, 0.45f, 0, 1.4f, M_BER_STONE, rgb(222, 218, 210), 2.0f);
            bxF(F, -b.hf, -0.32f, b.hf, 0.32f, 1.4f, 8.6f, M_WHITE, rgb(46, 48, 54), 2.0f);
            const BjUV& t = sk++ % 2 ? JT_LED2 : JT_LED1;
            aq(t, F.at(-b.hf + 0.3f, 1.7f, 0.34f), F.at(b.hf - 0.3f, 1.7f, 0.34f), 6.6f, false);
            aq(t, F.at(b.hf - 0.3f, 1.7f, -0.34f), F.at(-b.hf + 0.3f, 1.7f, -0.34f), 6.6f, false);
            for (float sg : {-1.0f, 1.0f}) { Vector3 g = F.at(0, 0, sg * 9.0f), l = F.at(0, 5.0f, sg * 0.6f); glow(mb, g, 12.0f, l, 6.0f, rgb(255, 120, 90)); }
        }
        // ---- клумба с цветочной корзиной: кольца цветов, плетёная корзина, шары-цветы
        if (L.basket.k) {
            Frame F(JX + L.basket.x, JZ + L.basket.z, 0);
            const float R = L.basket.a;
            static const Color RC[5] = {{232, 60, 50, 255}, {248, 200, 50, 255}, {236, 110, 160, 255}, {250, 244, 236, 255}, {80, 150, 70, 255}};
            mb.set(L_3D, M_BER_STONE, rgb(236, 232, 224)); mb.cyl(F, 0, 0, 0, 0.35f, R, R, 28, 2.0f, true);
            for (int k = 0; k < 5; k++) { float r0 = R - 0.25f - k * 0.9f; mb.set(L_3D, M_GRASS, RC[k]); mb.cyl(F, 0, 0, 0.35f, 0.5f + k * 0.16f, r0, r0 - 0.15f, 28, 1.0f, true); }
            mb.set(L_3D, M_WOOD, rgb(196, 150, 90)); mb.cyl(F, 0, 0, 1.1f, 4.2f, 1.9f, 3.3f, 16, 1.0f, false);
            mb.set(L_3D, M_WOOD, rgb(170, 124, 70)); mb.cyl(F, 0, 0, 4.2f, 4.5f, 3.45f, 3.45f, 16, 1.0f, true);
            RNG rb(881);
            for (int k = 0; k < 46; k++) { float a = rb.range(0, 6.28f), rr = rb.range(0, 3.1f), y = 4.4f + (3.2f - rr) * rb.range(0.3f, 1.1f);
                mb.set(L_3D, M_GRASS, RC[k % 4]); mb.cyl(F, std::cos(a) * rr, std::sin(a) * rr, y, y + 0.8f, 0.55f, 0.35f, 6, 1.0f, true); }
            mb.set(L_3D, M_GRASS, rgb(90, 150, 70)); mb.cyl(F, 0, 0, 4.3f, 5.0f, 3.3f, 2.6f, 14, 1.0f, true);
            for (float sg : {-1.0f, 1.0f}) { mb.set(L_3D, M_WOOD, rgb(196, 150, 90)); for (int k = 0; k < 8; k++) { float a0 = k * 0.3927f, a1 = a0 + 0.3927f;      // ручка корзины дугой
                mb.beam(F.at(std::cos(a0) * 3.3f, 4.4f + std::sin(a0) * 5.0f, sg * 0.25f), F.at(std::cos(a1) * 3.3f, 4.4f + std::sin(a1) * 5.0f, sg * 0.25f), 0.22f, 0.22f); } }
            mb.set(L_3D, M_WHITE, white);            // низкая оградка
            for (int k = 0; k < 28; k++) { float a0 = k * 0.2244f, a1 = a0 + 0.2244f; mb.beam(F.at(std::cos(a0) * (R + 0.35f), 0.55f, std::sin(a0) * (R + 0.35f)), F.at(std::cos(a1) * (R + 0.35f), 0.55f, std::sin(a1) * (R + 0.35f)), 0.04f, 0.05f);
                mb.beam(F.at(std::cos(a0) * (R + 0.35f), 0, std::sin(a0) * (R + 0.35f)), F.at(std::cos(a0) * (R + 0.35f), 0.6f, std::sin(a0) * (R + 0.35f)), 0.05f, 0.05f); }
        }
        // ---- знаки и таблички вдоль улиц
        auto inPlay = [&](V2 p, float m) { return p.x > L.px0 - m && p.x < L.px1 + m && p.z > L.pz0 - m && p.z < L.pz1 + m; };
        auto pole = [&](V2 p, float h) { mb.set(L_3D, M_WHITE, steel); mb.beam(P3(p, 0), P3(p, h), 0.07f, 0.07f); };
        // знак лицом против хода (к едущим): d - направление движения
        auto signAt = [&](const BjUV& t, V2 p, V2 d, float y, float sz) {
            V2 a = {p.x + d.z * sz * 0.5f, p.z - d.x * sz * 0.5f}, b = {p.x - d.z * sz * 0.5f, p.z + d.x * sz * 0.5f};
            aq(t, P3({a.x - d.x * 0.06f, a.z - d.z * 0.06f}, y), P3({b.x - d.x * 0.06f, b.z - d.z * 0.06f}, y), sz, false);
        };
        static const BjUV* PL[8] = {&JT_PLATE0, &JT_PLATE1, &JT_PLATE2, &JT_PLATE3, &JT_PLATE4, &JT_PLATE5, &JT_PLATE6, &JT_PLATE7};
        int rk = 0, nsign = 0, ngan = 0;
        for (const bj::Road& r : L.roads) {
            rk++;
            if (r.kind > 2 || r.bridge || r.pts.size() < 2 || r.len < 45.0f || r.lanes < 0) continue;
            auto at = [&](float s, V2& d) { for (size_t i = 0; i + 1 < r.pts.size(); i++) { float dx = r.pts[i + 1].x - r.pts[i].x, dz = r.pts[i + 1].z - r.pts[i].z, l = std::hypot(dx, dz);
                    if (s <= l || i + 2 == r.pts.size()) { float t = l > 1e-4f ? std::clamp(s / l, 0.0f, 1.0f) : 0; d = l > 1e-4f ? V2{dx / l, dz / l} : V2{1, 0}; return V2{r.pts[i].x + dx * t, r.pts[i].z + dz * t}; } s -= l; }
                d = {1, 0}; return r.pts.back(); };
            V2 d; V2 p = at(7.0f, d);
            const float off = r.w * 0.5f + 0.42f;
            V2 q = {p.x - d.z * off, p.z + d.x * off};          // справа по ходу
            if (inPlay(q, 0) && !bj::blocked(JX + q.x, JZ + q.z, 0.2f)) {
                const bool ew = std::fabs(d.x) > std::fabs(d.z);
                const BjUV& t = *PL[r.kind == 0 && ew ? 0 : r.kind == 2 ? 7 : 1 + rk % 6];
                pole(q, 2.9f);
                aq(t, P3({q.x - d.x * 0.7f, q.z - d.z * 0.7f}, 2.35f), P3({q.x + d.x * 0.7f, q.z + d.z * 0.7f}, 2.35f), 1.4f * 56.0f / 176.0f);
                nsign++;
            }
            if (r.kind <= 1 && r.len > 90.0f) {                 // ограничение скорости, «не гудеть»
                p = at(r.len * 0.45f, d); q = {p.x - d.z * off, p.z + d.x * off};
                if (inPlay(q, 0) && !bj::blocked(JX + q.x, JZ + q.z, 0.2f)) { pole(q, 3.1f); signAt(r.kind == 0 ? JT_SIGN_60 : JT_SIGN_40, q, d, 2.3f, 0.7f); if (rk % 2) signAt(JT_SIGN_NOHONK, q, d, 1.55f, 0.7f); nsign++; }
            }
            if (r.kind == 0 && r.len > 120.0f && r.lanes >= 3 && ngan < 10) {     // указатель над проспектом
                p = at(r.len * 0.6f, d);
                V2 a = {p.x - d.z * (r.w * 0.5f + 0.6f), p.z + d.x * (r.w * 0.5f + 0.6f)}, b = {p.x + d.z * (r.w * 0.5f + 0.6f), p.z - d.x * (r.w * 0.5f + 0.6f)};
                if (inPlay(a, 0) && inPlay(b, 0)) {
                    mb.set(L_3D, M_WHITE, steel);
                    mb.beam(P3(a, 0), P3(a, 6.9f), 0.26f, 0.26f); mb.beam(P3(b, 0), P3(b, 6.9f), 0.26f, 0.26f);
                    mb.beam(P3(a, 6.7f), P3(b, 6.7f), 0.22f, 0.3f); mb.beam(P3(a, 5.9f), P3(b, 5.9f), 0.16f, 0.16f);
                    const float bw = std::min(8.4f, r.w * 0.8f);
                    V2 c0 = {p.x + d.z * bw * 0.5f - d.x * 0.2f, p.z - d.x * bw * 0.5f - d.z * 0.2f}, c1 = {p.x - d.z * bw * 0.5f - d.x * 0.2f, p.z + d.x * bw * 0.5f - d.z * 0.2f};
                    aq(JT_GANTRY, P3(c0, 5.5f), P3(c1, 5.5f), bw * 0.25f, false);
                    mb.set(L_3D, M_WHITE, rgb(60, 64, 70)); mb.beam(P3({c0.x + d.x * 0.06f, c0.z + d.z * 0.06f}, 5.5f + bw * 0.125f), P3({c1.x + d.x * 0.06f, c1.z + d.z * 0.06f}, 5.5f + bw * 0.125f), 0.05f, bw * 0.25f);
                    ngan++;
                }
            }
        }
        // знаки пешеходного перехода по обе стороны «зебры»
        for (const bj::Pt& c : L.crossings) {
            if (!inPlay({c.x, c.z}, 0)) continue;
            float w = (float)(c.k / 2) / 10.0f, ux = std::cos(c.a), uz = std::sin(c.a);
            for (float sg : {-1.0f, 1.0f}) { V2 q = {c.x - uz * sg * (w * 0.5f + 0.7f) - ux * sg * 2.4f, c.z + ux * sg * (w * 0.5f + 0.7f) - uz * sg * 2.4f};
                if (bj::blocked(JX + q.x, JZ + q.z, 0.2f) || bj::nearStreet(q.x, q.z, 0.2f)) continue;
                pole(q, 3.0f); signAt(JT_SIGN_CROSS, q, {ux * sg, uz * sg}, 2.2f, 0.75f); nsign++; }
        }
        // растяжки и фонарики на уличных фонарях
        int lk = 0;
        for (const bj::Pt& p : L.lamps) {
            lk++;
            if (p.k != 0 || !inPlay({p.x, p.z}, 0)) continue;
            Frame F(JX + p.x, JZ + p.z, (float)((int)(p.x * 3 + p.z * 5) % 4) * 1.5707963f);
            if (lk % 3 == 0) { aq(lk % 2 ? JT_BANNER1 : JT_BANNER2, F.at(0.12f, 2.9f, 0), F.at(0.62f, 2.9f, 0), 2.1f); mb.set(L_3D, M_WHITE, steel); mb.beam(F.at(0, 5.02f, 0), F.at(0.66f, 5.02f, 0), 0.03f, 0.03f); }
            else if (lk % 3 == 1) { for (float e : {-0.34f, 0.34f}) { mb.set(L_3D, M_EMISSIVE, rgb(226, 44, 36)); mb.cyl(F, e, 0, 3.3f, 3.85f, 0.2f, 0.2f, 8, 1.0f, true);
                mb.set(L_3D, M_WHITE, gold); mb.cyl(F, e, 0, 3.22f, 3.3f, 0.09f, 0.09f, 6, 1.0f, true); mb.cyl(F, e, 0, 3.85f, 4.1f, 0.015f, 0.015f, 4, 1.0f, false); }
                mb.set(L_3D, M_WHITE, steel); mb.beam(F.at(-0.4f, 4.1f, 0), F.at(0.4f, 4.1f, 0), 0.03f, 0.03f); }
        }
        printf("BEIJING detail: signs %d gantries %d huadeng %d screens %d\n", nsign, ngan, (int)L.huadeng.size(), (int)L.screens.size());
    }
