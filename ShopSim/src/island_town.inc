// Шаг 5.29: городок на острове - расстановка. Аэровокзал-здание с вышкой, ангаром и пожарным депо, старый город вдоль
// главной улицы, церковь и рынок у площади, ресторан, прокат (электрокары и скутеры у вокзала, лодки и яхта у причала),
// жилые дома и бунгало у кольцевой аллеи, кафе у маяка; план отеля (стены, двери номеров, мебель) для проходимости.
// Сетку по этим данным строит island_bld.inc. Включается в island.cpp.

bool roomSlot(int n, int& side, int& j) {
    if (n < 1 || n > HT_ROOMS) { side = 1; j = 0; return false; }
    if (n <= HT_ROW) { side = 1; j = n - 1; return true; }
    int k = n - HT_ROW - 1;
    side = -1; j = k < HT_LIFT_SLOT ? k : k + 1;
    return true;
}
bool hotelLocal(float x, float z, float& f, float& r) {
    const Layout& L = gL;
    float du = x - IX - L.hotelU, dv = z - IZ - L.hotelV, fx = std::cos(L.hotelAng), fz = std::sin(L.hotelAng);
    f = du * fx + dv * fz; r = -du * fz + dv * fx;
    return std::fabs(r) < L.hotelHW + 0.3f && f > -L.hotelHD - 0.3f && f < HT_BALC + 0.3f;
}

static void townPaths(Layout& L) {
    // дорожки к бунгало и к кафе у маяка
    for (float th : {150.0f, 158.0f, 22.0f, 15.0f}) { V2 p = ringPt(th, 49); L.paths.push_back({backPath(th, p.x, p.z, snap45(th), 4.0f), 2.6f, 0}); }
    L.paths.push_back({{{C2U - 12.6f, C2V - 24.0f}, {C2U + 6.0f, C2V - 22.0f}}, 2.6f, 0});
    L.paths.push_back({{{PASEO_U, 22.0f}, {-112.0f, 22.0f}}, 5.0f, 0});                          // Calle del Sol
    L.paths.push_back({{{PASEO_U, 25.0f}, {114.0f, 25.0f}}, 5.0f, 0});                           // Calle de la Luna
    L.paths.push_back({{{PASEO_U, -12.0f}, {-112.0f, -12.0f}}, 4.5f, 0});                        // шаг 5.31: Calle del Mar
    L.paths.push_back({{{28.0f, -10.0f}, {128.0f, -10.0f}}, 4.5f, 0});                            // Calle del Puerto
    L.paths.push_back({{{-118.0f, 22.0f}, {-206.0f, 22.0f}}, 3.6f, 0});                           // к стадиону
    L.paths.push_back({{{120.0f, 25.0f}, {212.0f, 25.0f}}, 3.6f, 0});                             // к скверу
    L.paths.push_back({{{-25.0f, PLAZA_V}, {PASEO_U - PLAZA_R + 1.0f, PLAZA_V}}, 4.0f, 0});      // к церкви
    L.paths.push_back({{{PASEO_U + PLAZA_R - 1.0f, PLAZA_V + 1.0f}, {25.0f, PLAZA_V + 1.0f}}, 4.0f, 0});   // к рынку
}

static void buildTown(Layout& L) {
    auto bld = [&](float u, float v, float angDeg, float hw, float hd, int floors, int kind, int tint, int sign) {
        L.blds.push_back({u, v, angDeg * DEG, hw, hd, floors, kind, tint, sign});
        Villa h{u, v, angDeg * DEG, hw, hd, 0, ""};
        if (kind < BK_PITCH) L.boxes.push_back(mkBox(h, -hd, -hw, hd, hw));       // стадион и сквер - открытые площадки
        if (kind == BK_BOATHOUSE) gKeep.push_back(mkBox(h, -hd, -hw - 8.0f, hd + 18.0f, hw + 8.0f));     // вывеску пальмы не заслоняют
        gKeep.push_back(mkBox(h, -hd - 2.5f, -hw - 2.5f, hd + 3.5f, hw + 2.5f));
        const float fx = std::cos(h.ang), fz = std::sin(h.ang);
        auto circ = [&](float lf, float lr, float rad) { L.circles.push_back({u + fx * lf - fz * lr, v + fz * lf + fx * lr, rad}); };
        if (kind == BK_TOWN && (sign == 0 || sign == 4)) { circ(hd + 2.4f, -2.3f, 0.55f); circ(hd + 2.4f, 2.3f, 0.55f); }
        if (kind == BK_REST) { circ(hd + 2.5f, -(hw - 2.5f), 0.55f); circ(hd + 2.5f, hw - 2.5f, 0.55f); gKeep.push_back(mkBox(h, hd, -hw, hd + 5.0f, hw)); }
        if (kind == BK_MARKET) { for (float sr : {-5.5f, 5.5f}) L.boxes.push_back(mkBox(h, hd + 2.4f, sr - 1.3f, hd + 3.6f, sr + 1.3f)); gKeep.push_back(mkBox(h, hd, -hw, hd + 8.0f, hw)); }
        if (kind == BK_CHURCH) { L.boxes.push_back(mkBox(h, hd, -2.5f, hd + 0.5f, 2.5f)); gKeep.push_back(mkBox(h, hd, -hw, hd + 12.0f, hw)); }
        if (kind == BK_BUNGALOW) gKeep.push_back(mkBox(h, hd, -hw, hd + 7.0f, hw));
        if (kind == BK_HANGAR || kind == BK_GARAGE) gKeep.push_back(mkBox(h, hd, -hw, hd + 9.5f, hw));
        if (kind == BK_HOUSE) {             // садик с низкой оградой и проходом напротив двери
            gKeep.push_back(mkBox(h, hd, -hw - 1.0f, hd + 5.5f, hw + 1.0f));
            const float ds = (L.blds.size() - 1) % 2 ? -2.6f : 2.6f;
            L.boxes.push_back(mkBox(h, hd + 4.3f, -hw - 0.6f, hd + 4.5f, ds - 1.0f)); L.boxes.push_back(mkBox(h, hd + 4.3f, ds + 1.0f, hd + 4.5f, hw + 0.6f));
            for (float sr : {-hw - 0.6f, hw + 0.4f}) L.boxes.push_back(mkBox(h, hd, sr, hd + 4.5f, sr + 0.2f));
        }
        if (kind == BK_APART) for (float r : {-1.5f, 1.5f}) circ(hd + 1.3f, r, 0.16f);
    };
    // --- аэровокзал: стены с дверями к перрону и к улице, мебель зала
    {
        const float t = 0.3f;
        auto wall = [&](float u0, float v0, float u1, float v1) { L.boxes.push_back({TERM_U + (u0 + u1) * 0.5f, TERM_V + (v0 + v1) * 0.5f, 1, 0, (u1 - u0) * 0.5f, (v1 - v0) * 0.5f, -1}); };
        for (float sv : {-1.0f, 1.0f}) {
            float v0 = sv < 0 ? -TERM_HV : TERM_HV - t;
            wall(-TERM_HU, v0, -1.6f, v0 + t); wall(1.6f, v0, TERM_HU, v0 + t);
        }
        wall(-TERM_HU, -TERM_HV, -TERM_HU + t, TERM_HV); wall(TERM_HU - t, -TERM_HV, TERM_HU, TERM_HV);
        for (int i = 0; i < NTERMF; i++) wall(TERMF[i].f0, TERMF[i].r0, TERMF[i].f1, TERMF[i].r1);
        gKeep.push_back({TERM_U, TERM_V, 1, 0, TERM_HU + 3.0f, TERM_HV + 3.0f, -1});
    }
    bld(27.5f, -29.5f, 180, 2.4f, 2.4f, 4, BK_TOWER, 0, -1);
    bld(-53.0f, -48.0f, 0, 9.0f, 10.0f, 2, BK_HANGAR, 0, -1);
    bld(50.0f, -45.0f, 180, 6.0f, 5.0f, 1, BK_GARAGE, 0, 11);
    // --- старый город вдоль главной улицы: фасады вплотную друг к другу, первые этажи - лавки
    {
        const int SG[8] = {0, 1, 2, 3, 4, 5, 18, 17}, TN[8] = {1, 3, 0, 4, 2, 6, 5, 1}, FLS[8] = {3, 2, 3, 2, 2, 3, 2, 3};
        for (int k = 0; k < 4; k++) {
            float v = 62.8f + k * 10.0f;
            bld(PASEO_U + 13.5f, v, 180, 5.0f, 4.5f, FLS[k], BK_TOWN, TN[k], SG[k]);
            bld(PASEO_U - 13.5f, v, 0, 5.0f, 4.5f, FLS[4 + k], BK_TOWN, TN[4 + k], SG[4 + k]);
        }
    }
    bld(-36.0f, PLAZA_V, 0, 6.5f, 11.0f, 2, BK_CHURCH, 0, -1);
    bld(33.0f, PLAZA_V + 1.0f, 180, 9.0f, 8.0f, 2, BK_MARKET, 1, 7);
    bld(PASEO_U + 15.0f, 124.0f, 180, 7.0f, 6.0f, 2, BK_REST, 0, 6);
    // шаг 5.58: вместо будки лодочника - здание морского проката: лодки, яхты и подводные лодки
    { V2 p = ringPt(72.6f, 39.5f); const float fx = std::cos(74 * DEG), fz = std::sin(74 * DEG);
      bld(p.x, p.z, 74, 6.5f, 5.0f, 2, BK_BOATHOUSE, 3, -1);
      L.rentSea = {p.x + fx * 6.0f, p.z + fz * 6.0f};
      L.subSign = {p.x + fx * 1.6f - fz * 3.6f, p.z + fz * 1.6f + fx * 3.6f}; L.subSignAng = 74 * DEG; }
    bld(-14.5f, -9.0f, 0, 4.0f, 3.5f, 1, BK_OFFICE, 2, 8);
    L.rentLand = {-9.6f, -9.0f};
    gKeep.push_back({-7.2f, -8.0f, 1, 0, 3.8f, 6.4f, -1});
    // --- жилые дома с внутренней стороны кольцевой аллеи, бунгало у пляжа, кафе у маяка
    { const float TH[4] = {131, 139, 54, 38}; const int FL[4] = {4, 3, 3, 4}, TN[4] = {0, 2, 1, 5};
      for (int k = 0; k < 4; k++) { V2 p = ringPt(TH[k], 84); bld(p.x, p.z, snap45(TH[k]), 9.0f, 6.0f, FL[k], BK_APART, TN[k], k == 0 ? 19 : -1); } }
    { const float TH[4] = {150, 158, 22, 15}; const int TN[4] = {4, 6, 3, 0};
      for (int k = 0; k < 4; k++) { V2 p = ringPt(TH[k], 49); bld(p.x, p.z, snap45(TH[k]), 5.0f, 4.0f, 1, BK_BUNGALOW, TN[k], -1); } }
    bld(C2U - 16.0f, C2V - 24.0f, 0, 4.0f, 3.0f, 1, BK_REST, 3, 10);
    // --- две жилые улицы от главной: на запад (Calle del Sol) и на восток (Calle de la Luna), дома с садиками
    { int k = 0;
      for (float u : {-34.0f, -48.0f, -62.0f, -76.0f, -90.0f, -104.0f}) bld(u, 11.0f, 90, 5.0f, 4.0f, 2 - (k % 3 == 1), BK_HOUSE, (k++ * 3 + 1) % 7, -1);
      for (float u : {-62.0f, -76.0f, -90.0f, -104.0f}) bld(u, 33.5f, -90, 5.0f, 4.0f, 2 - (k % 3 == 0), BK_HOUSE, (k++ * 3 + 2) % 7, -1);
      for (float u : {50.0f, 64.0f, 78.0f, 92.0f, 106.0f}) bld(u, 14.0f, 90, 5.0f, 4.0f, 2 - (k % 3 == 2), BK_HOUSE, (k++ * 3) % 7, -1);
      for (float u : {56.0f, 70.0f, 84.0f, 98.0f}) bld(u, 36.5f, -90, 5.0f, 4.0f, 2 - (k % 3 == 1), BK_HOUSE, (k++ * 3 + 4) % 7, -1); }
    // --- шаг 5.31: остров застроен плотнее. Каждое новое здание ставится, только если место свободно:
    // не задевает уже стоящие дома, дорожки, полосу, перрон и берег.
    {
        auto freeAt = [&](float u, float v, float angDeg, float hw, float hd, float margin) {
            const float c = std::cos(angDeg * DEG), s = std::sin(angDeg * DEG);
            for (float f : {-1.0f, 0.0f, 1.0f}) for (float r : {-1.0f, 0.0f, 1.0f}) {
                float pu = u + c * f * (hd + margin) - s * r * (hw + margin), pv = v + s * f * (hd + margin) + c * r * (hw + margin);
                if (shore(pu, pv) < 30.0f) return false;
                for (const Box& b : gKeep) if (inBox(b, pu, pv, 0.5f)) return false;
                for (const Box& b : L.boxes) if (inBox(b, pu, pv, 0.5f)) return false;
                for (const ShopDef& sd : SHOPS) if (pu > sd.u0 - 4 && pu < sd.u1 + 4 && pv > sd.v0 - 4 && pv < sd.v1 + 4) return false;
                if (std::fabs(pv - RW_V) < RW_HW + 18.0f && pu > RW_U0 - 40.0f && pu < RW_U1 + 40.0f) return false;
                if (pu > AP_U0 - 8.0f && pu < AP_U1 + 8.0f && pv > AP_V0 - 4.0f && pv < TERM_V + TERM_HV + 5.0f) return false;
                if (std::hypot(pu - PASEO_U, pv - PLAZA_V) < PLAZA_R + 3.0f) return false;
            }
            for (const Path& p : L.paths) for (size_t j = 0; j + 1 < p.pts.size(); j++) if (segDist(u, v, p.pts[j], p.pts[j + 1]) < std::min(hw, hd) + p.w * 0.5f + 0.6f) return false;
            return true;
        };
        int added = 0;
        auto tryBld = [&](float u, float v, float angDeg, float hw, float hd, int floors, int kind, int tint, int sign) {
            if (!freeAt(u, v, angDeg, hw, hd, kind == BK_HOUSE ? 3.0f : 2.0f)) return false;
            bld(u, v, angDeg, hw, hd, floors, kind, tint, sign); added++;
            return true;
        };
        int k = 0;
        // две новые улицы ближе к аэродрому: Calle del Mar (запад) и Calle del Puerto (восток)
        for (float u = -34.0f; u > -112.0f; u -= 14.0f) { tryBld(u, -23.0f, 90, 5.0f, 4.0f, 1 + k % 2, BK_HOUSE, (k * 3 + 2) % 7, -1); k++; tryBld(u, -1.0f, -90, 5.0f, 4.0f, 2 - k % 2, BK_HOUSE, (k * 3 + 5) % 7, -1); k++; }
        for (float u = 50.0f; u < 112.0f; u += 14.0f) { tryBld(u + 14.0f, -21.0f, 90, 5.0f, 4.0f, 1 + k % 2, BK_HOUSE, (k * 3 + 1) % 7, -1); k++; tryBld(u, 1.0f, -90, 5.0f, 4.0f, 2 - k % 2, BK_HOUSE, (k * 3 + 4) % 7, -1); k++; }
        // жилые дома и бунгало по кольцевой аллее - там, где ещё свободно
        for (float th : {147.0f, 155.0f, 163.0f, 30.0f, 22.0f, 14.0f, 70.0f, 123.0f}) { V2 p = ringPt(th, 84); tryBld(p.x, p.z, snap45(th), 9.0f, 6.0f, 3 + k % 2, BK_APART, k % 7, -1); k++; }
        for (float th : {166.0f, 173.0f, 9.0f}) { V2 p = ringPt(th, 49); tryBld(p.x, p.z, snap45(th), 5.0f, 4.0f, 1, BK_BUNGALOW, k % 7, -1); k++; }
        // второй ряд домов за жилыми улицами, стадион на западе, сквер с беседкой на востоке
        for (float u = -126.0f; u > -200.0f; u -= 15.0f) for (float v : {8.0f, 26.0f, 44.0f}) { if (tryBld(u, v, (k % 2) ? 0.0f : 180.0f, 5.0f, 4.0f, 1 + k % 2, BK_HOUSE, k % 7, -1)) {} k++; }
        for (float u = 128.0f; u < 205.0f; u += 15.0f) for (float v : {6.0f, 24.0f, 42.0f}) { if (tryBld(u, v, (k % 2) ? 0.0f : 180.0f, 5.0f, 4.0f, 1 + k % 2, BK_HOUSE, k % 7, -1)) {} k++; }
        { bool put = false;      // стадион: первое свободное место на западной половине
          for (float v : {74.0f, 66.0f, 82.0f, 30.0f}) { for (float u : {-150.0f, -165.0f, -135.0f, -180.0f, -232.0f, -120.0f}) if (tryBld(u, v, 0, 21.0f, 32.0f, 0, BK_PITCH, 0, -1)) { put = true; break; } if (put) break; } }
        // дома между жилыми улицами и кольцевой аллеей
        for (float v : {58.0f, 76.0f}) {
            for (float u = -36.0f; u > -215.0f; u -= 15.0f) { tryBld(u, v, (k % 2) ? 90.0f : -90.0f, 5.0f, 4.0f, 1 + k % 2, BK_HOUSE, k % 7, -1); k++; }
            for (float u = 40.0f; u < 215.0f; u += 15.0f) { tryBld(u, v, (k % 2) ? 90.0f : -90.0f, 5.0f, 4.0f, 1 + k % 2, BK_HOUSE, k % 7, -1); k++; }
        }
        for (float u : {236.0f, 250.0f, 222.0f}) if (tryBld(u, 30.0f, 0, 15.0f, 15.0f, 0, BK_GARDEN, 0, -1)) break;
        printf("ISLAND town: +%d buildings (всего %d)\n", added, (int)L.blds.size());
    }
    // --- прокат: электрокары и скутеры на площадке у вокзала (лодки и яхту добавляет build())
    for (int k = 0; k < 3; k++) L.vehs.push_back({-5.4f, -12.6f + k * 2.6f, 1.5708f, VK_CART});
    for (int k = 0; k < 3; k++) L.vehs.push_back({-5.0f, -5.4f + k * 1.3f, 1.5708f, VK_SCOOTER});
    // --- подписи для большой карты
    L.places = {{TERM_U, TERM_V, "Аэропорт Исла-Дорада"}, {L.hotelU, L.hotelV, "Grand Hotel Dorada"}, {L.rentLand.x - 4.0f, L.rentLand.z, "Прокат: электрокары, скутеры"},
                {L.rentSea.x, L.rentSea.z, "Морской прокат: лодки, яхты, подлодки"}, {L.bar.x, L.bar.z, "Пляжный бар"}, {-36.0f, PLAZA_V, "Церковь"}, {33.0f, PLAZA_V + 1.0f, "Рынок"},
                {PASEO_U + 15.0f, 124.0f, "Ресторан La Perla"}, {L.light.x, L.light.z, "Маяк"}, {C2U - 16.0f, C2V - 24.0f, "Кафе у маяка"}, {PASEO_U, 78.0f, "Старый город"}, {-70.0f, 22.0f, "Calle del Sol"}, {80.0f, 25.0f, "Calle de la Luna"},
                {L.pier1.x, L.pier1.z, "Причал"}};
    for (const Villa& h : L.villas) L.places.push_back({h.u, h.v, h.name});

    // --- отель: первый этаж
    const float HW = L.hotelHW, HD = L.hotelHD;
    auto gb = [&](std::vector<HBox>& v, float f0, float r0, float f1, float r1, int room = 0) { v.push_back({std::min(f0, f1), std::min(r0, r1), std::max(f0, f1), std::max(r0, r1), room}); };
    gb(gHG, -HD, -HW, -HT_IN, -1.5f); gb(gHG, -HD, 1.5f, -HT_IN, HW);                    // стена к аллее с входом
    gb(gHG, HT_IN, -HW, HD, -1.5f); gb(gHG, HT_IN, 1.5f, HD, HW);                        // стена к морю с выходом в сад
    gb(gHG, -HD, -HW, HD, -HW + 0.3f); gb(gHG, -HD, HW - 0.3f, HD, HW);
    gb(gHG, -HT_IN, 6.0f, -HT_COR, 12.0f);                                              // служебный блок с лифтом
    gb(gHG, -HT_IN, -12.15f, 2.0f, -12.0f); gb(gHG, 5.0f, -12.15f, HT_IN, -12.0f);      // ресторан за перегородкой
    gb(gHG, -HT_COR, 12.0f, 2.0f, 12.15f); gb(gHG, 5.0f, 12.0f, HT_IN, 12.15f);         // лобби-бар
    for (int i = 0; i < NHGROUND; i++) {
        const Furn& q = HGROUND[i];
        float e = q.kind == 13 ? 0.38f : 0.0f;                                          // обеденный стол - вместе со стульями
        gb(gHG, q.f0 - e, q.r0 - e, q.f1 + e, q.r1 + e);
    }
    // --- отель: жилой этаж (один план на все пять)
    gb(gHU, -HD, -HW, -HT_IN, HW);
    gb(gHU, -HD, -HW, HT_BALC + 0.1f, -HW + 0.3f); gb(gHU, -HD, HW - 0.3f, HT_BALC + 0.1f, HW);
    gb(gHU, HT_BALC - 0.05f, -HW, HT_BALC + 0.1f, HW);                                  // ограждение балконов
    const float cw = HT_COR + 0.16f;                                                    // грань стены коридора со стороны номера
    for (int j = 0; j < HT_ROW; j++) {
        const float r0 = -HW + j * HT_SLOT;
        gb(gHU, HT_IN, r0, HD, r0 + 3.6f); gb(gHU, HT_IN, r0 + 5.0f, HD, r0 + HT_SLOT);      // стена к морю, проём на балкон
        if (j > 0) gb(gHU, HD, r0 - 0.06f, HT_BALC, r0 + 0.06f);
        for (int sd : {1, -1}) {
            if (sd < 0 && j == HT_LIFT_SLOT) { gb(gHU, -cw, r0, -HT_COR, r0 + HT_SLOT); continue; }
            const int n = sd > 0 ? j + 1 : HT_ROW + 1 + (j < HT_LIFT_SLOT ? j : j - 1);
            gb(gHU, sd * HT_COR, r0, sd * cw, r0 + 0.5f); gb(gHU, sd * HT_COR, r0 + 1.5f, sd * cw, r0 + HT_SLOT);
            gb(gHU, sd * HT_COR, r0 + 0.5f, sd * cw, r0 + 1.5f, n);                     // дверь номера
            if (j > 0) gb(gHU, sd * HT_COR, r0 - 0.08f, sd * HT_IN, r0 + 0.08f);
            for (int i = 0; i < NHROOM; i++) { const Furn& q = HROOM[i]; if (q.kind == 6) continue; gb(gHU, sd * (cw + q.f0), r0 + q.r0, sd * (cw + q.f1), r0 + q.r1); }
        }
    }
}
