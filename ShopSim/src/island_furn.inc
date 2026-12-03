// ShopSim - шаг 5.36: мебель на острове (виллы, номера и первый этаж отеля) - готовые модели вместо коробок.
// Модели те же, что в квартире и в магазине мебели (assets/models/*.ssm). Копии задаются каждый кадр только для
// тех комнат, что рядом с камерой, поэтому на телефоне это стоит мало. Столкновения остались прежними (L.boxes, gHG, gHU).
static int furnId(const char* name) {
    static std::unordered_map<std::string, int> ids;
    auto it = ids.find(name);
    if (it != ids.end()) return it->second;
    int id = mdl::item(name);
    ids[name] = id;
    return id;
}
// есть ли все нужные модели: если нет, строятся прежние коробки
bool furnModels() {
    static int ok = -1;
    if (ok < 0) {
        ok = 1;
        for (const char* n : {"bed_double", "bed_single", "bed_gothic", "sofa_big", "coffee_table", "table_dining", "chair_dining", "chair_wood", "wardrobe_slide",
                              "nightstand", "lamp_table", "desk", "tv_flat", "armchair", "table_round", "plant_tall", "rug", "lamp_floor"})
            if (furnId(n) < 0) { ok = 0; printf("ISLAND furniture: нет модели %s, мебель остаётся из коробок\n", n); break; }
        if (ok) printf("ISLAND furniture: models\n");
    }
    return ok == 1;
}
// поставить модель в осях здания: (f, r) - место, y - высота, (df, dr) - куда смотрит лицевая сторона модели (+z)
static void furnPut(const Frame& F, const char* name, float f, float y, float r, float df, float dr, float sc = 1.0f, float ysc = 1.0f) {
    int id = furnId(name);
    if (id < 0) return;
    Vector3 p = F.at(f, y, r), d = F.dir(df, 0, dr);
    Matrix M = MatrixMultiply(MatrixMultiply(MatrixScale(sc, sc * ysc, sc), MatrixRotateY(std::atan2(d.x, d.z))), MatrixTranslate(p.x, p.y, p.z));
    mdl::dynAdd(id, M);
}
int gFurnShown = 0;      // сколько моделей мебели задано в кадре (для --isltest)
static void furnSubmit(Vector3 cam) {
    gFurnShown = 0;
    if (!furnModels()) return;
    const Layout& L = layout();
    auto put = [&](const Frame& F, const char* name, float f, float y, float r, float df, float dr, float sc = 1.0f, float ysc = 1.0f) { furnPut(F, name, f, y, r, df, dr, sc, ysc); gFurnShown++; };
    // --- виллы
    for (const Villa& h : L.villas) {
        const float dx = IX + h.u - cam.x, dz = IZ + h.v - cam.z;
        if (dx * dx + dz * dz > 45.0f * 45.0f) continue;
        Frame F(IX + h.u, IZ + h.v, h.ang);
        const float y = FLOOR;
        put(F, "bed_double", -3.48f, y, 5.4f, 1, 0, 1.05f);                    // изголовье у задней стены
        put(F, "nightstand", -4.2f, y, 6.72f - 0.42f, 1, 0, 0.9f);
        put(F, "wardrobe_slide", -4.3f, y, 3.2f, 1, 0, 0.98f, 0.92f);
        put(F, "sofa_big", 1.05f, y, 0.0f, 1, 0, 1.05f, 0.85f);                // диван смотрит на море
        put(F, "rug", 2.5f, y + 0.005f, 0.0f, 1, 0, 1.25f);
        put(F, "coffee_table", 2.65f, y, 0.0f, 1, 0, 1.0f);
        put(F, "lamp_floor", 0.9f, y, 2.1f, 1, 0, 1.0f);
        put(F, "table_dining", -1.0f, y, -3.5f, 1, 0, 0.94f, 1.04f);
        for (float sf : {-1.0f, 1.0f}) for (float sr : {-0.42f, 0.42f}) put(F, "chair_dining", -1.0f + sf * 0.86f, y, -3.5f + sr, -sf, 0, 0.78f);
        put(F, "plant_tall", 3.9f, y, 5.9f, 1, 0, 1.3f);
    }
    // --- отель
    Frame F(IX + L.hotelU, IZ + L.hotelV, L.hotelAng);
    const float hx = cam.x - (IX + L.hotelU), hz = cam.z - (IZ + L.hotelV);
    if (hx * hx + hz * hz > 75.0f * 75.0f) return;
    const float cf = hx * F.f.x + hz * F.f.z, cr = hx * F.r.x + hz * F.r.z;
    if (gHFloor == 0) {                 // первый этаж: диваны и столики лобби, пальмы в кадках, столики ресторана
        for (int i = 0; i < NHGROUND; i++) {
            const Furn& q = HGROUND[i];
            const float mf = (q.f0 + q.f1) * 0.5f, mr = (q.r0 + q.r1) * 0.5f, y = FLOOR;
            if (std::fabs(mr - cr) > 30.0f) continue;
            if (q.kind == 11) put(F, "sofa_big", mf, y, mr, q.f0 < 4.5f ? 1.0f : -1.0f, 0, 0.86f, 0.84f);
            else if (q.kind == 12) put(F, "coffee_table", mf, y, mr, 1, 0, 0.95f, 1.08f);
            else if (q.kind == 16) put(F, "plant_tall", mf, y, mr, std::cos(i * 1.3f), std::sin(i * 1.3f), 1.5f);
            else if (q.kind == 13) {
                put(F, "table_round", mf, y, mr, 1, 0, 1.12f);
                for (int k = 0; k < 4; k++) { float a = k * 1.5708f + 0.785f; put(F, "chair_wood", mf + std::cos(a) * 0.72f, y, mr + std::sin(a) * 0.72f, -std::cos(a), -std::sin(a), 1.0f); }
            }
        }
        return;
    }
    // жилой этаж: номера рядом с камерой
    const float cw = HT_COR + 0.16f, y = HT_G + (gHFloor - 1) * HT_FL;
    (void)cf;
    for (int n = 1; n <= HT_ROOMS; n++) {
        int sd, j; roomSlot(n, sd, j);
        const float r0 = -L.hotelHW + j * HT_SLOT, s = (float)sd;
        if (std::fabs(r0 + HT_SLOT * 0.5f - cr) > 13.0f) continue;
        const int cls = roomClass(gHFloor + 1, n);
        auto rp = [&](const char* name, float lf, float lr, float yy, float dlf, float dlr, float sc = 1.0f, float ysc = 1.0f) { put(F, name, s * (cw + lf), y + yy, r0 + lr, s * dlf, dlr, sc, ysc); };
        rp("wardrobe_slide", 2.5f, 3.0f, 0, 1, 0, 0.98f, 0.9f);
        if (cls == 0) rp("bed_single", 4.4f, 4.78f, 0, 0, -1, 1.02f);
        else if (cls == 1) rp("bed_double", 4.25f, 4.78f, 0, 0, -1, 1.02f);
        else rp("bed_gothic", 4.25f, 4.78f, 0, 0, -1, 1.18f, 1.0f);
        rp("nightstand", cls == 0 ? 3.55f : 3.05f, 5.62f, 0, 0, -1, 0.75f);
        rp("lamp_table", cls == 0 ? 3.55f : 3.05f, 5.62f, 0.525f, 0, -1, 0.9f);
        if (cls > 0) { rp("nightstand", 5.45f, 5.62f, 0, 0, -1, 0.75f); rp("lamp_table", 5.45f, 5.62f, 0.525f, 0, -1, 0.9f); }
        rp("desk", 4.3f, 0.4f, 0, 0, 1, 1.3f, 0.78f);
        rp("chair_wood", 4.33f, 1.02f, 0, 0, -1, 1.0f);
        rp("tv_flat", 4.75f, 0.3f, 0.76f, 0, 1, cls == 2 ? 1.25f : cls == 1 ? 1.0f : 0.8f);
        if (cls > 0) rp("armchair", 5.85f, 0.75f, 0, -0.5f, 1, 0.92f, 0.85f);
        if (cls == 2) rp("lamp_floor", 5.9f, 1.7f, 0, 0, 1, 1.0f);
    }
}
