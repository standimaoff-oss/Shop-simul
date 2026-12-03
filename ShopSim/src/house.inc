// ShopSim - шаг 5.55: частные дома изнутри. Включается в hall.cpp внутрь безымянного пространства имён (после home.inc).
// Дом - это «квартира без подъезда»: те же пять комнат (прихожая, гостиная, кухня, санузел, спальня), тот же каталог мебели
// и отделки, но размеры комнат берутся из настоящего контура дома (homes::Home::iw/id), а обстановка - из его цены:
// tier 0 - простой дом (линолеум, старый телевизор, стенка), tier 1 - хороший (паркет, камин из кирпича, большой диван),
// tier 2 - богатый (мрамор, мраморный камин с телевизором над ним, угловой диван, аквариум, напольные часы, душевая кабина).
// Оси те же, что в подъезде: x вправо, z вглубь от стены с дверью; начало - середина передней стены прямоугольника комнат.
const int HB = 100000;                  // номера «подъездов» у домов: HB + номер дома (homes::get)
struct HouseDoor { bool xw; float fixed, a, b; int ra, rb; };   // xw: проём в стене x = fixed между комнатами ra (слева) и rb (справа); иначе в стене z = fixed (ra спереди, rb сзади)
struct HouseWin { int room, side; float a, b; };
struct HouseLay {
    int idx = -1, tier = 0, zone = 0, type = 0;       // type 0 - глубокий дом (спальня за кухней), 1 - вытянутый вдоль улицы (комнаты в ряд)
    float W = 9, D = 6, ch = 2.6f, hw = 4.5f, xd = 0, zt = 2.6f;
    HRoom rooms[5];
    std::vector<HouseDoor> doors;
    std::vector<HouseWin> wins;
    std::vector<HRect> keep;          // перед дверями ничего твёрдого
    std::vector<HRect> solids;        // встроенное (камин): сквозь него не пройти
    // шаг 5.62 (IDEAS 35): лестничная клетка сбоку от гостиной (два марша на этаж, поворот на промежуточной площадке),
    // второй этаж из двух комнат и подвал под гостиной. Высоты - от пола первого этажа.
    bool st = false;
    float sx0 = 0, sxm0 = 0, sxm1 = 0, sx1 = 0;       // клетка по x: марш A [sx0, sxm0], простенок, марш B [sxm1, sx1]
    float sz0 = 0, szf = 0, szb = 0, sz1 = 0;         // по z: [sz0, szf] промежуточные площадки, [szf, szb] марши, [szb, sz1] площадки этажей
    float da = 0, db = 0;                             // двери из клетки на каждом уровне: проём в стене x = hw по z
    float hU = 2.85f, hB = 2.65f, chU = 2.4f, chB = 2.4f;
    float ud0 = 0, ud1 = 0;                           // дверь между комнатами второго этажа (по z)
    HRoom up[2], base;                                // второй этаж: над гостиной и над остальным домом; подвал
    struct Fix { HItem it; int lv; };                 // обстановка второго этажа (lv 0) и подвала (lv 1): стоит на месте, в каталог не входит
    std::vector<Fix> fix;
    std::vector<HRect> blk[2];                        // что на этих уровнях не пройти насквозь
    HRect boiler{0, 0, 0, 0}, crates{0, 0, 0, 0};
    int fire = 0; float fc = 0;       // камин: 0 нет, 1 у задней стены гостиной (fc - его середина по x), 3 у боковой стены (fc - середина по z)
};
HouseLay gHL;

bool isHouse(int ent) { return ent >= HB && ent - HB < homes::count(); }
bool houseNow() { return gCur >= HB; }
Ent houseEnt(int i) {
    const homes::Home& h = homes::get(i);
    Ent e;
    e.x = h.ix; e.z = h.iz; e.ang = std::atan2(-h.nz, -h.nx) - PI; e.ox = h.x; e.oz = h.z;
    e.building = -1; e.levels = 1; e.ordinal = 0; e.seed = i * 7919 + 17;
    return e;
}
Ent entOf(int idx) { return idx >= HB ? houseEnt(idx - HB) : gEnts[(size_t)idx]; }
float flatX0() { return houseNow() ? 0.0f : AX; }
void houseLevels(int realLevels);

void houseSetup(int i) {
    const homes::Home& h = homes::get(i);
    HouseLay& L = gHL;
    L = HouseLay(); L.idx = i; L.tier = std::clamp(h.tier, 0, 2); L.zone = h.zone;
    L.ch = 2.6f + 0.2f * L.tier;
    if (L.zone == 3) L.ch = 2.55f;                  // в шале этаж 2,75 м: выше - упрёмся в настоящее перекрытие дома
    const float Z0 = 0.3f;
    static const char* NM[5] = {"Прихожая", "Гостиная", "Кухня", "Санузел", "Спальня"};
    const bool row = h.id < 6.0f && h.iw >= 12.3f;
    L.type = row ? 1 : 0;
    float kx0, kx1, hx0, hx1, lx0, zm;
    if (!row) {
        const float wmax = L.tier == 0 ? 10.5f : L.tier == 1 ? 12.0f : 13.0f, dmax = L.tier == 0 ? 7.5f : L.tier == 1 ? 8.5f : 9.5f;
        L.W = std::clamp(h.iw, 9.0f, wmax); L.D = std::clamp(h.id, 6.0f, dmax); L.hw = L.W * 0.5f;
        const float kw = std::clamp(L.W * 0.32f, 2.8f, 4.0f);
        zm = Z0 + std::clamp((L.D - Z0) * 0.48f, 2.9f, 3.6f);
        kx0 = -L.hw; kx1 = kx0 + kw; hx0 = kx1 + 0.1f; hx1 = hx0 + 2.3f; lx0 = hx1 + 0.1f;
        L.xd = (hx0 + hx1) * 0.5f;
        L.rooms[0] = {hx0, Z0, hx1, zm, NM[0]}; L.rooms[1] = {lx0, Z0, L.hw, L.D, NM[1]}; L.rooms[2] = {kx0, Z0, kx1, zm, NM[2]};
        L.rooms[3] = {hx0, zm + 0.1f, hx1, std::min(L.D, zm + 0.1f + 2.7f), NM[3]}; L.rooms[4] = {kx0, zm + 0.1f, kx1, L.D, NM[4]};
        L.doors = {{true, kx1 + 0.05f, 1.5f, 2.4f, 2, 0}, {true, hx1 + 0.05f, 1.5f, 2.4f, 0, 1}, {false, zm + 0.05f, L.xd - 0.4f, L.xd + 0.4f, 0, 3},
                   {false, zm + 0.05f, kx1 - 1.3f, kx1 - 0.45f, 2, 4}};
        // окна: кухня - на фасад, спальня - вбок, гостиная - на фасад и назад
        const float kc = kx0 + kw * 0.5f + 0.25f, kh = kw >= 3.4f ? 1.0f : 0.8f;
        L.wins.push_back({2, 0, std::max(kx0 + 0.75f, kc - kh), std::min(kx1 - 0.2f, kc + kh)});
        const float bc = (zm + 0.1f + L.D) * 0.5f;
        if (L.D - zm > 2.3f) L.wins.push_back({4, 2, bc - 0.9f, bc + 0.9f});
    } else {
        L.W = std::clamp(h.iw, 12.3f, 13.0f); L.D = std::clamp(h.id, 4.6f, 5.9f); L.hw = L.W * 0.5f;
        const float bw = std::clamp(L.W - 9.7f, 2.6f, 3.3f);
        zm = Z0 + (L.D >= 5.0f ? 2.4f : 2.2f);
        const float bx1 = -L.hw + bw;
        kx0 = bx1 + 0.1f; kx1 = kx0 + 2.7f; hx0 = kx1 + 0.1f; hx1 = hx0 + 2.4f; lx0 = hx1 + 0.1f;
        L.xd = (hx0 + hx1) * 0.5f;
        L.rooms[0] = {hx0, Z0, hx1, zm, NM[0]}; L.rooms[1] = {lx0, Z0, L.hw, L.D, NM[1]}; L.rooms[2] = {kx0, Z0, kx1, L.D, NM[2]};
        L.rooms[3] = {hx0, zm + 0.1f, hx1, L.D, NM[3]}; L.rooms[4] = {-L.hw, Z0, bx1, L.D, NM[4]};
        L.doors = {{true, kx1 + 0.05f, 1.3f, 2.2f, 2, 0}, {true, hx1 + 0.05f, 1.3f, 2.2f, 0, 1}, {false, zm + 0.05f, L.xd - 0.4f, L.xd + 0.4f, 0, 3},
                   {true, bx1 + 0.05f, 1.3f, 2.2f, 4, 2}};
        const float kc = (kx0 + kx1) * 0.5f, bc = (-L.hw + bx1) * 0.5f;
        L.wins.push_back({2, 0, kc - 0.8f, kc + 0.8f});
        L.wins.push_back({4, 0, bc - 0.9f, bc + 0.9f});
    }
    {   // гостиная
        const HRoom& R = L.rooms[1];
        const float lw = R.x1 - R.x0, ld = R.z1 - R.z0;
        L.zt = Z0 + std::min(ld * 0.5f, 2.7f);
        if (lw >= 5.5f) { L.wins.push_back({1, 0, R.x0 + lw * 0.27f - 1.0f, R.x0 + lw * 0.27f + 1.0f}); L.wins.push_back({1, 0, R.x0 + lw * 0.73f - 1.0f, R.x0 + lw * 0.73f + 1.0f}); }
        else L.wins.push_back({1, 0, R.x0 + lw * 0.5f - 1.1f, R.x0 + lw * 0.5f + 1.1f});
        if (L.tier == 1) {
            L.fire = 1; L.fc = R.x0 + 1.05f;
            if (lw >= 4.2f) L.wins.push_back({1, 1, R.x1 - 2.3f, R.x1 - 0.7f});
        } else if (L.tier == 2) {
            L.fire = 3; L.fc = L.zt;
            L.wins.push_back({1, 1, R.x0 + lw * 0.5f - 1.0f, R.x0 + lw * 0.5f + 1.0f});
        }
        if (L.fire == 1) L.solids.push_back({L.fc - 0.85f, R.z1 - 0.52f, L.fc + 0.85f, R.z1});
        if (L.fire == 3) L.solids.push_back({R.x1 - 0.52f, L.fc - 0.85f, R.x1, L.fc + 0.85f});
    }
    L.keep.push_back({L.xd - 0.6f, Z0, L.xd + 0.6f, Z0 + 1.2f});
    for (const HouseDoor& d : L.doors) {
        if (d.xw) L.keep.push_back({d.fixed - 1.0f, d.a - 0.05f, d.fixed + 1.0f, d.b + 0.05f});
        else L.keep.push_back({d.a - 0.05f, d.fixed - 1.0f, d.b + 0.05f, d.fixed + 1.0f});
    }
    for (const HRect& s : L.solids) L.keep.push_back(s);
    houseLevels(h.levels);
}

// сквозь мебель второго этажа и подвала не пройти (y - высота пола под ногами в осях подъезда)
bool houseLvlBlocked(float x, float z, float y) {
    if (!houseNow() || !gHL.st) return false;
    const float g = floorY(gOpenFloor);
    const int lv = std::fabs(y - (g + gHL.hU)) < 0.15f ? 0 : std::fabs(y - (g - gHL.hB)) < 0.15f ? 1 : -1;
    if (lv < 0) return false;
    for (const HRect& s : gHL.blk[lv]) if (x > s.x0 - 0.2f && x < s.x1 + 0.2f && z > s.z0 - 0.2f && z < s.z1 + 0.2f) return true;
    return false;
}
const char* houseWhere(float lx) {
    if (!houseNow()) return "";
    const float d = gFeet - floorY(gOpenFloor);
    if (!gHL.st || std::fabs(d) < 0.15f) return HROOMS[std::clamp(hRoomNow, 0, 4)].name;
    if (lx > gHL.hw + 0.05f) return "Лестница";
    if (d < -1.0f) return "Подвал";
    return lx < gHL.up[1].x1 + 0.05f ? "Второй этаж · детская" : "Второй этаж · кабинет";
}
// на каком уровне дома стоит игрок: 0 первый этаж, 1 второй, -1 подвал, 2 лестница
int houseLevelNow() {
    if (!houseNow() || !gHL.st) return 0;
    const float d = gFeet - floorY(gOpenFloor);
    return std::fabs(d) < 0.15f ? 0 : std::fabs(d - gHL.hU) < 0.15f ? 1 : std::fabs(d + gHL.hB) < 0.15f ? -1 : 2;
}

// шаг 5.62: клетка, второй этаж, подвал и то, что в них стоит
void houseLevels(int realLevels) {
    HouseLay& L = gHL;
    const float Z0 = 0.3f, HP = PI * 0.5f;
    const HRoom& R = L.rooms[1];
    L.st = true;
    L.sx0 = L.hw + 0.1f; L.sxm0 = L.sx0 + 1.0f; L.sxm1 = L.sxm0 + 0.1f; L.sx1 = L.sxm1 + 1.0f;
    L.sz1 = L.D; L.sz0 = L.D - std::min(L.D - Z0, 5.2f); L.szf = L.sz0 + 1.0f; L.szb = L.D - 1.35f;
    L.da = L.D - 1.3f; L.db = L.D - 0.4f;
    L.hU = L.ch + 0.25f; L.hB = 2.65f; L.chU = realLevels >= 2 ? 2.5f : 2.4f; L.chB = 2.4f;
    L.ud0 = Z0 + 1.0f; L.ud1 = Z0 + 1.9f;
    L.up[0] = {R.x0, Z0, L.hw, L.D, "Кабинет"}; L.up[1] = {-L.hw, Z0, R.x0 - 0.1f, L.D, "Детская"};
    L.base = {R.x0, Z0, L.hw, L.D, "Подвал"};
    L.keep.push_back({L.hw - 0.6f, L.da - 0.05f, L.hw + 0.3f, L.db + 0.05f});
    L.fix.clear(); L.blk[0].clear(); L.blk[1].clear();
    if (!gShop) return;
    auto add = [&](int lv, const char* id, float x, float z, float ang, float y = 0) {
        const int d = hDef(id);
        if (d < 0) return;
        HouseLay::Fix f; f.lv = lv; f.it.def = d; f.it.id = -1; f.it.x = x; f.it.z = z; f.it.ang = ang; f.it.y = y;
        L.fix.push_back(f);
        const ItemDef& df = gShop->defs[(size_t)d];
        if (df.kind != 0 || !df.solid) return;
        const HBox b = hBox(f.it);
        float ex, ez; hExtent(b, ex, ez);
        L.blk[lv].push_back({b.cx - ex, b.cz - ez, b.cx + ex, b.cz + ez});
    };
    const int t = L.tier;
    {   // кабинет над гостиной: стол у стены, книжные шкафы, диван у задней стены
        const HRoom& A = L.up[0];
        const float lw = A.x1 - A.x0, cx = (A.x0 + A.x1) * 0.5f, cz = (A.z0 + A.z1) * 0.5f;
        add(0, "desk", A.x1 - 0.33f, A.z0 + 1.5f, -HP); add(0, "laptop", A.x1 - 0.33f, A.z0 + 1.5f, -HP, 0.75f);
        add(0, "lamp_table", A.x1 - 0.28f, A.z0 + 1.0f, -HP, 0.75f);
        add(0, t == 0 ? "stool_wood" : "chair_dining", A.x1 - 1.0f, A.z0 + 1.5f, HP);
        for (int k = 0; k < (t == 0 ? 1 : 2); k++) add(0, "bookcase", A.x0 + 0.16f, L.ud1 + 0.75f + k * 0.95f, HP);
        add(0, t == 2 ? "daybed" : "sofa_two", A.x0 + std::min(lw * 0.42f, lw - 1.75f), A.z1 - 0.44f, PI);
        add(0, t == 0 ? "carpet_brown" : "rug_grey", cx - 0.2f, cz + 0.2f, 0);
        add(0, "picture_b", cx - 0.3f, A.z1 - 0.005f, PI, 1.5f);
        add(0, "chandelier", cx, cz, 0, L.chU);
    }
    {   // детская над кухней, прихожей и спальней: две кровати, шкаф, стол у окна, комод, диван
        const HRoom& B = L.up[1];
        const float cx = (B.x0 + B.x1) * 0.5f, cz = (B.z0 + B.z1) * 0.5f;
        add(0, "bed_single", B.x0 + 0.85f, B.z1 - 1.07f, PI); add(0, "bed_single", B.x0 + 2.75f, B.z1 - 1.07f, PI);
        add(0, t == 0 ? "nightstand_painted" : "nightstand", B.x0 + 1.8f, B.z1 - 0.27f, PI); add(0, "alarm_clock", B.x0 + 1.8f, B.z1 - 0.27f, PI, t == 0 ? 0.616f : 0.70f);
        add(0, t == 0 ? "wardrobe_slide" : "wardrobe_white", B.x0 + 0.32f, B.z0 + 1.15f, HP);
        add(0, "desk", B.x0 + 3.4f, B.z0 + 0.33f, 0); add(0, "stool_wood", B.x0 + 3.4f, B.z0 + 0.95f, PI);
        add(0, "commode", B.x1 - 1.3f, B.z1 - 0.31f, PI); add(0, "vase_a", B.x1 - 1.3f, B.z1 - 0.31f, 0, 1.212f);
        if (B.z1 - L.ud1 > 2.3f) add(0, "sofa_two", B.x1 - 0.43f, std::min(L.ud1 + 1.35f, B.z1 - 0.95f), -HP);
        add(0, "rug_round", cx + 0.4f, cz, 0);
        add(0, "chandelier", cx, cz, 0, L.chU);
        if (B.x1 - B.x0 > 7.0f) add(0, "chandelier", B.x0 + 1.8f, cz, 0, L.chU);
    }
    {   // подвал: стиральная машина, стеллажи, котёл и коробки (последние два собраны в самой сетке дома: hall.cpp)
        const HRoom& C = L.base;
        add(1, "washer", C.x0 + 0.55f, C.z0 + 0.27f, 0);
        add(1, "rack_metal", C.x0 + 0.32f, C.z0 + 1.55f, HP); add(1, "rack_metal", C.x0 + 0.32f, C.z0 + 2.55f, HP);
        add(1, "shelf_wood", C.x0 + 1.9f, C.z0 + 0.15f, 0);
        L.boiler = {C.x1 - 0.85f, C.z0 + 0.1f, C.x1 - 0.2f, C.z0 + 0.75f};
        L.crates = {C.x0 + 0.1f, C.z1 - 1.0f, C.x0 + 1.9f, C.z1 - 0.1f};
        L.blk[1].push_back(L.boiler); L.blk[1].push_back(L.crates);
    }
}

// обстановка от прежних хозяев: чем дороже дом, тем дороже вещи
void housePreset(Home& H) {
    const HouseLay& L = gHL;
    const int t = L.tier;
    auto add = [&](const char* id, float x, float z, float ang, float y = 0, int host = 0) {
        int d = hDef(id);
        if (d < 0) return 0;
        HItem it; it.def = d; it.id = H.nextId++; it.x = x; it.z = z; it.ang = ang; it.y = y; it.host = host;
        H.items.push_back(it);
        return it.id;
    };
    const float HP = PI * 0.5f;
    const HRoom &RH = L.rooms[0], &RL = L.rooms[1], &RK = L.rooms[2], &RB = L.rooms[3], &RS = L.rooms[4];
    const char* ceil = t == 0 || L.ch < 2.75f ? "chandelier" : t == 1 ? "lamp_ceiling" : "lantern_chandelier";     // под низким потолком шале длинный фонарь висел бы на уровне глаз
    // ---- прихожая
    {
        const float cx = (RH.x0 + RH.x1) * 0.5f, cz = (RH.z0 + RH.z1) * 0.5f;
        add("shoe_rack", RH.x0 + 0.16f, RH.z0 + 0.46f, HP);
        add("coat_rack", RH.x0 + 0.005f, RH.z0 + 0.46f, HP, 0.86f);
        add("hall_mirror", RH.x1 - 0.005f, RH.z0 + 0.5f, -HP, 0.35f);
        add(t >= 1 && RH.z1 - RH.z0 >= 2.9f ? "carpet_runner" : "rug_round", cx, cz, 0);
        if (t >= 1) add(ceil, cx, cz, 0, L.ch);
    }
    // ---- кухня
    {
        const char* ROW[4] = {t == 0 ? "kitchen_base" : "kitchen_drawers", "stove", "kitchen_sink", "kitchen_base"};
        float tx, tz;
        if (L.type == 0) {
            const int n = std::clamp((int)((RK.z1 - RK.z0 - 0.73f) / 0.605f), 2, t == 0 ? 3 : 4);
            for (int k = 0; k < n; k++) add(ROW[k], RK.x0 + 0.325f, RK.z1 - 0.33f - k * 0.605f, HP);
            add("hood", RK.x0 + 0.005f, RK.z1 - 0.33f - 0.605f, HP, 1.45f);
            if (t >= 1) for (int k = 0; k < n; k++) if (k != 1) add("kitchen_wall", RK.x0 + 0.005f, RK.z1 - 0.33f - k * 0.605f, HP, 1.45f);
            add("fridge_home", RK.x0 + 0.35f, RK.z0 + 0.33f, HP);
            tx = (RK.x0 + 0.7f + RK.x1) * 0.5f + 0.2f; tz = RK.z0 + 0.46f;
        } else {
            for (int k = 0; k < 3; k++) add(ROW[k], RK.x0 + 0.33f + k * 0.605f, RK.z1 - 0.325f, PI);
            add("hood", RK.x0 + 0.33f + 0.605f, RK.z1 - 0.005f, PI, 1.45f);
            if (t >= 1) { add("kitchen_wall", RK.x0 + 0.33f, RK.z1 - 0.005f, PI, 1.45f); add("kitchen_wall", RK.x0 + 0.33f + 1.21f, RK.z1 - 0.005f, PI, 1.45f); }
            add("fridge_home", RK.x1 - 0.33f, RK.z1 - 0.36f, PI);
            tx = (RK.x0 + RK.x1) * 0.5f; tz = RK.z0 + 0.52f;
        }
        const char* seat = t == 0 ? "stool_wood" : t == 1 ? "chair_wood" : "chair_dining";
        const float so = t == 0 ? 0.82f : t == 1 ? 0.72f : 0.78f, sh2 = t == 0 ? 0.2f : t == 1 ? 0.27f : 0.33f;      // стулья по бокам стола: середина прохода между дверями свободна
        tx = std::min(tx, RK.x1 - so - sh2 - 0.05f);
        int kt = add(t == 0 ? "table_kitchen" : "table_round", tx, tz, 0);
        add(t == 0 ? "kettle" : "vase_b", tx + 0.12f, tz, 0.4f, t == 0 ? 0.80f : 0.746f, kt);
        add(seat, tx - so, tz, HP); add(seat, tx + so, tz, -HP);
        if (t >= 1) add(ceil, (RK.x0 + RK.x1) * 0.5f, (RK.z0 + RK.z1) * 0.5f, 0, L.ch);
    }
    // ---- санузел
    {
        const float bd = RB.z1 - RB.z0;
        if (bd >= 2.45f) {
            add("bath", RB.x0 + 0.36f, RB.z1 - 0.75f, HP);
            add("toilet", RB.x1 - 0.35f, RB.z0 + 1.42f, -HP);
            add("sink_pedestal", RB.x1 - 0.205f, RB.z0 + 0.72f, -HP);
            add("bath_mirror", RB.x1 - 0.005f, RB.z0 + 0.72f, -HP, 1.05f);
            if (t >= 1) add("washer", RB.x0 + 0.27f, RB.z0 + 0.62f, HP);
            add("towel_rail", RB.x0 + 0.005f, RB.z0 + 0.62f, HP, t >= 1 ? 1.05f : 0.75f);
            if (t == 2 && bd >= 2.6f) add("shower_cabin", RB.x1 - 0.49f, RB.z1 - 0.49f, PI);
        } else {
            add("bath", RB.x0 + 0.75f, RB.z1 - 0.36f, PI);
            add("toilet", RB.x1 - 0.35f, RB.z1 - 0.5f, -HP);
            add("sink_pedestal", RB.x1 - 0.205f, RB.z0 + 0.32f, -HP);
            add("bath_mirror", RB.x1 - 0.005f, RB.z0 + 0.32f, -HP, 1.05f);
            if (t >= 1) add("washer", RB.x0 + 0.27f, RB.z0 + 0.34f, HP);
            add("towel_rail", RB.x0 + 0.005f, RB.z0 + 0.34f, HP, t >= 1 ? 1.05f : 0.75f);
        }
    }
    // ---- гостиная: телевизор (или камин с телевизором) у боковой стены, диван напротив
    {
        const float lw = RL.x1 - RL.x0, ld = RL.z1 - RL.z0, zt = L.zt, xr = RL.x1;
        const bool corner = t == 2 && lw >= 5.2f;
        const bool two = t == 0 || (t == 1 && ld < 5.5f);                             // в неглубокой гостиной большой диван перегородил бы комнату
        const char* sofa = two ? "sofa_two" : corner ? "sofa_corner" : "sofa_big";
        const float sd = two ? 0.818f : corner ? 1.73f : 0.925f, sh = two ? 0.9f : corner ? 1.23f : 1.37f;
        const float face = xr - (L.fire == 3 ? 0.55f : 0.6f);                         // передний край тумбы или камина
        const float sx = std::max(face - 2.0f - sd * 0.5f, RL.x0 + 1.1f + sd * 0.5f);
        add(sofa, sx, zt, HP);
        if (t >= 1) add("pillows", sx, zt + sh * 0.45f, HP, 0.42f);
        if (t == 0) { int ts = add("tv_stand", xr - 0.3f, zt, -HP); add("tv_crt", xr - 0.3f, zt, -HP, 0.83f, ts); }
        else if (t == 1) { int ts = add("tv_stand", xr - 0.3f, zt, -HP); add("tv_flat", xr - 0.3f, zt - 0.1f, -HP, 0.83f, ts); add("game_console", xr - 0.3f, zt + 0.42f, -HP, 0.83f, ts); }
        else add("tv_wall", xr - 0.305f, zt, -HP, 1.42f);
        const float gap = face - (sx + sd * 0.5f), cx = (face + sx + sd * 0.5f) * 0.5f;
        add(t == 0 ? "carpet_brown" : t == 1 ? "rug_grey" : "carpet_red", cx, zt, 0);
        if (gap >= 1.5f) {
            int ct = add(t == 0 ? "coffee_table" : "coffee_table_round", cx, zt, HP);
            add(t == 2 ? "vase_tall" : "vase_a", cx, zt, 0, t == 0 ? 0.39f : 0.344f, ct);
        }
        if (zt - 0.75f > RL.z0 + 1.45f) add(t == 0 ? "armchair" : t == 1 ? "armchair_modern" : "lounge_chair", xr - 0.85f, RL.z0 + 0.85f, -PI * 0.25f);
        add(t == 0 ? "lamp_shade" : "lamp_floor", sx - 0.05f, zt - sh - 0.38f, 0);
        add(ceil, cx, zt, 0, L.ch);
        // стена с дверью из прихожей: за дверью - книги, аквариум, часы
        const float db = L.doors[1].b;
        if (t == 0) add("wall_clock", RL.x0 + 0.005f, db + 0.6f, HP, 1.75f);
        if (t == 1) for (int k = 0; k < 2; k++) { const float z = db + 0.62f + k * 0.95f; if (z + 0.45f < RL.z1 - (L.fire == 1 ? 0.6f : 0.2f)) add("bookcase", RL.x0 + 0.16f, z, HP); }
        if (t == 2 && db + 1.25f < RL.z1 - 0.3f) add("aquarium", RL.x0 + 0.2f, db + 0.8f, HP);
        if (t == 2 && db + 2.2f < RL.z1 - 0.3f) add("picture_a", RL.x0 + 0.005f, db + 1.8f, HP, 1.35f);
        // задняя стена
        if (t == 0 && lw >= 3.4f) add("stenka", RL.x0 + lw * 0.5f, RL.z1 - 0.29f, PI);
        if (t == 1 && ld >= 6.0f && L.fire == 1) add("rocking_chair", L.fc + 0.25f, RL.z1 - 1.25f, PI * 0.9f);
        if (t == 2) {
            int sb = add("sideboard", RL.x0 + lw * 0.5f, RL.z1 - 0.27f, PI);
            add("vase_b", RL.x0 + lw * 0.5f - 0.7f, RL.z1 - 0.27f, 0, 0.674f, sb);
            add("photo_frame", RL.x0 + lw * 0.5f + 0.6f, RL.z1 - 0.27f, PI, 0.674f, sb);
            add("clock_floor", RL.x0 + 0.45f, RL.z1 - 0.23f, PI);
        }
        if (L.zone == 3 && L.fire == 3) add("rocking_chair", xr - 1.35f, zt + 1.55f, -PI * 0.7f);
        // глубокая гостиная: обеденный стол в задней половине
        if (ld >= 6.5f) {
            const float xc = RL.x0 + lw * 0.5f, zd = RL.z1 - 2.25f;
            int dt = add("table_dining", xc, zd, 0);
            add("vase_a", xc, zd, 0, 0.714f, dt);
            const char* ch = t == 0 ? "chair_wood" : "chair_dining";
            add(ch, xc - 0.45f, zd - 0.95f, 0); add(ch, xc + 0.45f, zd - 0.95f, 0);
            add(ch, xc - 0.45f, zd + 0.95f, PI); add(ch, xc + 0.45f, zd + 0.95f, PI);
            if (t >= 1) add(ceil, xc, zd, 0, L.ch);
        }
    }
    // ---- спальня
    {
        const float sw = RS.x1 - RS.x0, sdp = RS.z1 - RS.z0;
        const char* bed = t == 2 ? "bed_gothic" : "bed_double";
        const float bw = t == 2 ? 1.494f : 1.6f;
        const char* ns = t == 0 ? "nightstand_painted" : "nightstand";
        const float nh = t == 0 ? 0.616f : 0.70f;
        const char* wr = t == 0 ? "wardrobe_slide" : t == 1 ? "wardrobe_white" : "wardrobe";
        const float wd = t == 2 ? 0.47f : 0.32f;
        if (L.type == 0) {
            const bool roomy = sw >= 3.4f;
            const float bx = RS.x0 + bw * 0.5f + (roomy ? 0.75f : 0.3f);
            add(bed, bx, RS.z1 - 1.07f, PI);
            if (roomy) { int n = add(ns, RS.x0 + 0.36f, RS.z1 - 0.27f, PI); add("lamp_table", RS.x0 + 0.36f, RS.z1 - 0.27f, PI, nh, n); }
            add(wr, RS.x1 - wd, RS.z1 - 0.9f, -HP);
            if (t >= 1) add(t == 1 ? "rug_grey" : "carpet_brown", bx, RS.z1 - 2.6f, HP);
            if (t == 2 && sdp >= 3.6f) { add("dresser_white", RS.x0 + 0.62f, RS.z0 + 0.25f, 0); add("mirror_ornate", RS.x0 + 0.62f, RS.z0 + 0.005f, 0, 1.25f); }
            add(ceil, (RS.x0 + RS.x1) * 0.5f, RS.z1 - 1.6f, 0, L.ch);
        } else {
            add(bed, RS.x0 + 1.07f, RS.z1 - 1.05f, HP);
            const float nz = RS.z1 - 1.05f - bw * 0.5f - 0.34f;
            int n = add(ns, RS.x0 + 0.27f, nz, HP); add("lamp_table", RS.x0 + 0.27f, nz, HP, nh, n);
            add(wr, RS.x1 - wd, RS.z1 - 0.9f, -HP);
            add(ceil, (RS.x0 + RS.x1) * 0.5f, (RS.z0 + RS.z1) * 0.5f + 0.3f, 0, L.ch);
        }
    }
    // ---- шторы на больших окнах гостиной и спальни (над комодом у задней стены богатого дома их нет)
    static const char* CUR[3] = {"curtains_beige", "curtains_green", "curtains_blue"};
    for (const HouseWin& w : L.wins) {
        if ((w.room != 1 && w.room != 4) || w.b - w.a < 1.7f) continue;
        if (t == 2 && w.room == 1 && w.side == 1) continue;
        const HRoom& R = L.rooms[w.room];
        const float c = (w.a + w.b) * 0.5f;
        const char* cu = CUR[(L.idx + w.room) % 3];
        if (w.side == 0) add(cu, c, R.z0 + 0.005f, 0);
        else if (w.side == 1) add(cu, c, R.z1 - 0.005f, PI);
        else if (w.side == 2) add(cu, R.x0 + 0.005f, c, HP);
        else add(cu, R.x1 - 0.005f, c, -HP);
    }
}

// состояние «чей дом» хранит homes; обстановка и отделка - здесь, как у квартир
Home& houseSync(int ent) {
    if (!homes::owned(ent - HB)) { auto n = gNetHomes.find(ent); if (n != gNetHomes.end()) return n->second.h; }      // шаг 5.57: дом другого игрока
    Home& H = gHomes[ent];
    const bool own = homes::owned(ent - HB);
    if (H.owned && !own) H = Home();                 // записи о покупке нет - показываем дом как на продажу
    if (!H.seeded) { H.seeded = true; H.items.clear(); H.nextId = 1; housePreset(H); }
    if (own && !H.owned) { H.owned = true; }         // куплен с телефона: мебель прежних хозяев остаётся
    return H;
}
