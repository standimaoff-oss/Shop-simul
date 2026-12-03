// ShopSim - шаг 5.15: своя квартира и её обстановка. Включается в hall.cpp внутрь безымянного пространства имён.
// Квартира в подъезде одна - та, что с открытой дверью. Она либо продаётся (тогда в ней стоит мебель прежних хозяев,
// трогать её нельзя), либо принадлежит игроку: предметы из каталога можно покупать, ставить, переставлять и продавать.
// Все координаты - в осях подъезда (x вправо от оси лестницы, z вглубь от фасада), высота - от пола квартиры.
struct HRoom { float x0, z0, x1, z1; const char* name; };
float FLAT_CH = 2.5f;                   // шаг 5.55: в домах потолки выше, размеры комнат свои - см. house.inc
const HRoom FLAT_ROOMS[5] = {
    {AX, 3.6f, AX + 1.5f, 6.0f, "Прихожая"}, {AX + 1.6f, 3.0f, AX + 7.4f, 6.0f, "Комната"}, {AX + 1.6f, 0.3f, AX + 4.4f, 2.9f, "Кухня"},
    {AX, 1.6f, AX + 1.5f, 3.5f, "Санузел"}, {AX + 4.5f, 0.3f, AX + 7.4f, 2.9f, "Спальня"}};
const HRoom* HROOMS = FLAT_ROOMS;
struct HRect { float x0, z0, x1, z1; };
bool houseNow();
float flatX0();
// шаг 5.43: встроенной мебели больше нет - обувница, кухня, холодильник и сантехника стали предметами (hFixtures)
// перед дверями ничего твёрдого ставить нельзя: иначе из комнаты не выйти
const HRect FLAT_DOORS[] = {{AX, ZL + 0.6f, AX + 0.9f, ZL + 1.7f}, {AX + 1.0f, 4.25f, AX + 2.25f, 5.05f}, {AX + 2.05f, 2.3f, AX + 2.85f, 3.6f},
                        {AX + 6.35f, 2.3f, AX + 7.15f, 3.6f}, {AX + 0.45f, 3.1f, AX + 1.15f, 4.0f}};

std::vector<HRect> gKeep(FLAT_DOORS, FLAT_DOORS + 5);     // перед дверями (в доме - свой список)
std::vector<HRect> gSolids;                               // встроенное в доме: камин

struct HItem { int def = -1, id = 0, host = 0; float x = 0, z = 0, y = 0, ang = 0; };
struct Home {
    bool owned = false, seeded = false;
    int paper[5] = {-1, -1, -1, -1, -1}, floor[5] = {-1, -1, -1, -1, -1};
    int nextId = 1;
    std::vector<HItem> items;
    // шаг 5.60: быт. sw - биты комнат, где выключен верхний свет; tv - номер включённого телевизора; off - выключенные лампы
    unsigned sw = 0; int tv = 0; std::vector<int> off;
    int parties = 0, partyDay = 0;       // шаг 5.63: сколько раз звали гостей и в какой день последний раз
};
struct HPaper { const char* name; Color c; bool pattern; int price; };
const HPaper HPAPERS[] = {
    {"Обои бежевые с узором", {226, 212, 186, 255}, true, 5200}, {"Обои зелёные с узором", {190, 212, 194, 255}, true, 5200},
    {"Обои розовые с узором", {226, 200, 204, 255}, true, 5200}, {"Обои голубые с узором", {196, 210, 228, 255}, true, 5200},
    {"Обои золотистые с узором", {226, 200, 140, 255}, true, 6400}, {"Обои серые с узором", {196, 196, 198, 255}, true, 5200},
    {"Краска белая", {240, 238, 232, 255}, false, 3800}, {"Краска песочная", {222, 206, 176, 255}, false, 3800},
    {"Краска оливковая", {168, 178, 140, 255}, false, 3800}, {"Краска графитовая", {110, 114, 122, 255}, false, 4200},
    {"Краска терракотовая", {196, 128, 98, 255}, false, 4200}, {"Краска небесная", {170, 198, 222, 255}, false, 3800},
    // шаг 5.43
    {"Обои сиреневые с узором", {206, 196, 222, 255}, true, 5600}, {"Обои мятные с узором", {188, 222, 208, 255}, true, 5600},
    {"Обои кофейные с узором", {176, 150, 128, 255}, true, 6400}, {"Обои тёмно-синие с узором", {84, 100, 138, 255}, true, 7200},
    {"Краска лимонная", {236, 226, 150, 255}, false, 3800}, {"Краска персиковая", {240, 204, 176, 255}, false, 3800},
    {"Краска бордовая", {138, 60, 66, 255}, false, 4600}, {"Краска изумрудная", {56, 122, 104, 255}, false, 4600},
    {"Краска светло-серая", {206, 208, 210, 255}, false, 3800}, {"Краска чёрная матовая", {52, 52, 56, 255}, false, 5200}};
struct HFloor { const char* name; int mat; Color c; int price; };
const HFloor HFLOORS[] = {
    {"Паркет ёлочкой", M_INT_PARQUET, {255, 255, 255, 255}, 14500}, {"Доска дубовая", M_INT_OAK, {255, 255, 255, 255}, 12800},
    {"Линолеум светлый", M_INT_FLOOR, {255, 255, 255, 255}, 6400}, {"Линолеум голубой", M_INT_FLOOR, {210, 224, 232, 255}, 6400},
    {"Терраццо", M_INT_TERRAZZO, {255, 255, 255, 255}, 16800}, {"Мрамор", M_INT_MARBLE, {255, 255, 255, 255}, 24500},
    {"Доска тёмная", M_INT_OAK, {150, 120, 100, 255}, 13600},
    // шаг 5.43
    {"Паркет тёмный", M_INT_PARQUET, {150, 124, 104, 255}, 15800}, {"Доска серая", M_INT_OAK, {186, 188, 190, 255}, 13200},
    {"Линолеум зелёный", M_INT_FLOOR, {206, 226, 206, 255}, 6400}, {"Линолеум бежевый", M_INT_FLOOR, {236, 222, 196, 255}, 6400},
    {"Терраццо тёмное", M_INT_TERRAZZO, {150, 150, 156, 255}, 17600}, {"Мрамор чёрный", M_INT_MARBLE, {96, 96, 104, 255}, 27500},
    {"Мрамор розовый", M_INT_MARBLE, {255, 226, 222, 255}, 26000}};
const int NPAPER = (int)(sizeof(HPAPERS) / sizeof(HPAPERS[0])), NFLOOR = (int)(sizeof(HFLOORS) / sizeof(HFLOORS[0]));

std::map<int, Home> gHomes;             // по номеру подъезда
Shop* gShop = nullptr;
std::string gHomePath;
int gStarter = -1;
bool gNoHomeCollide = false;            // автотест подъездов ходит по пустой квартире
std::vector<int> gHModel;
// состояние интерфейса
int hMode = 0;                          // 0 ходим, 1 каталог, 2 ставим предмет
int hCat = 0, hScroll = 0, hAim = 0, hRot = 0, hRoomNow = 1;
HItem hGhost, hOld;
bool hGhostOk = false, hGhostNew = false, hHasOld = false;
float hBuyT = 0;
std::vector<int> hCats;                 // разделы каталога (номера в gShop->cats), последним идёт «Отделка» (-1)
std::vector<int> hList;
std::vector<Rectangle> hUi;
Rectangle hBtn[4] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}, hCatBtn = {0, 0, 0, 0};
std::string hHintText;

void build(const Ent& e);

int hDef(const char* id) {
    if (!gShop) return -1;
    for (size_t i = 0; i < gShop->defs.size(); i++) if (gShop->defs[i].id == id) return (int)i;
    return -1;
}
int hModel(int def) {
    if (def < 0 || !gShop) return -1;
    if (gHModel.size() != gShop->defs.size()) gHModel.assign(gShop->defs.size(), -2);
    if (gHModel[def] == -2) gHModel[def] = mdl::item(gShop->defs[def].id.c_str());
    return gHModel[def];
}
int flatFloorOf(const Ent& e, int* apt = nullptr) {
    int n = std::clamp(e.levels, 1, 30);
    int fl = n >= 2 ? 2 + (int)((unsigned)e.seed % (unsigned)std::min(n - 1, 8)) : 1;
    if (apt) *apt = e.ordinal * n * 4 + (fl - 1) * 4 + 4;
    return fl;
}
long long flatPrice(const Ent& e) {
    int n = std::clamp(e.levels, 1, 30), fl = flatFloorOf(e);
    long long p = 1280000 + (long long)std::min(n, 16) * 26000 + (long long)((unsigned)e.seed % 7u) * 45000;
    if (fl == 1 || fl == n) p = p * 92 / 100;
    return p / 10000 * 10000;
}

// обстановка «от прежних хозяев»: три набора
// шаг 5.43: то, что раньше было встроено в стены: прихожая, кухня, санузел. Теперь это обычные предметы -
// их можно продать, переставить или заменить своими.
void hFixtures(Home& H, int variant) {
    auto add = [&](const char* id, float x, float z, float ang, float y = 0) {
        int d = hDef(id);
        if (d < 0) return;
        HItem it; it.def = d; it.id = H.nextId++; it.x = AX + x; it.z = z; it.ang = ang; it.y = y; it.host = 0;
        H.items.push_back(it);
    };
    const float HP = PI * 0.5f;
    // прихожая
    add("shoe_rack", 0.75f, 5.84f, PI);
    add("coat_rack", 0.75f, 5.995f, PI, 0.86f);
    add("hall_mirror", 1.495f, 5.5f, -HP, 0.35f);
    // кухня: ряд вдоль стены, над ним навесные шкафы и вытяжка, холодильник в углу у окна
    static const char* ROW[3][4] = {{"kitchen_drawers", "stove", "kitchen_base", "kitchen_sink"}, {"kitchen_base", "stove", "kitchen_drawers", "kitchen_sink"},
                                    {"kitchen_base", "stove", "kitchen_sink", nullptr}};
    const int v = std::clamp(variant, 0, 2);
    for (int k = 0; k < 4; k++) if (ROW[v][k]) add(ROW[v][k], 4.075f, 0.63f + k * 0.605f, -HP);
    add("hood", 4.395f, 0.63f + 0.605f, -HP, 1.45f);
    if (v != 2) { add("kitchen_wall", 4.395f, 0.63f, -HP, 1.45f); add("kitchen_wall", 4.395f, 0.63f + 2 * 0.605f, -HP, 1.45f); add("kitchen_wall", 4.395f, 0.63f + 3 * 0.605f, -HP, 1.45f); }
    add("fridge_home", 1.93f, 0.66f, 0);
    // санузел
    add("bath", 0.75f, 1.955f, 0);
    add("toilet", 0.35f, 2.86f, HP);
    add("sink_pedestal", 1.295f, 2.75f, -HP);
    add("bath_mirror", 1.495f, 2.75f, -HP, 1.05f);
    if (v != 2) add("towel_rail", 0.005f, 3.27f, HP, 0.75f);
}

void hPreset(Home& H, int variant) {
    auto add = [&](const char* id, float x, float z, float ang, float y = 0, int host = 0) {
        int d = hDef(id);
        if (d < 0) return 0;
        HItem it; it.def = d; it.id = H.nextId++; it.x = AX + x; it.z = z; it.ang = ang; it.y = y; it.host = host;
        H.items.push_back(it);
        return it.id;
    };
    const float HP = PI * 0.5f;
    hFixtures(H, variant);
    if (variant == 0) {                 // «бабушкин ремонт»: стенка, ковры, диван
        int st = add("stenka", 4.6f, 3.29f, 0);
        add("tv_crt", 4.6f, 3.31f, 0, 0.55f, st);
        add("carpet_red", 4.3f, 4.75f, HP);
        add("sofa_two", 6.95f, 4.9f, -HP);
        add("carpet_wall", 7.395f, 4.9f, -HP, 0.82f);
        int ct = add("coffee_table", 5.85f, 4.9f, HP);
        add("vase_a", 5.85f, 4.9f, 0, 0.39f, ct);
        add("armchair", 2.35f, 5.35f, PI * 0.75f);
        add("lamp_shade", 7.05f, 3.85f, 0);
        add("chandelier", 4.5f, 4.5f, 0, FLAT_CH);
        add("curtains_beige", 4.2f, 5.995f, PI);
        add("wall_clock", 1.605f, 3.7f, HP, 1.75f);
        add("bed_double", 5.57f, 1.3f, HP);
        int ns = add("nightstand", 4.74f, 2.5f, HP);
        add("lamp_table", 4.74f, 2.5f, HP, 0.70f, ns);
        add("wardrobe_slide", 7.08f, 1.25f, -HP);
        add("curtains_blue", 6.0f, 0.305f, 0);
        add("chandelier", 5.9f, 1.6f, 0, FLAT_CH);
        int kt = add("table_kitchen", 2.96f, 0.74f, 0);
        add("kettle", 3.2f, 0.74f, 0.4f, 0.80f, kt);
        add("stool_wood", 2.7f, 1.45f, 0); add("stool_wood", 3.3f, 1.45f, 0);
        add("rug_round", 0.75f, 4.6f, 0);
    } else if (variant == 1) {          // «после ремонта»: светлая мебель, плоский телевизор
        int ts = add("tv_stand", 7.08f, 4.8f, -HP);
        add("tv_flat", 7.08f, 4.8f, -HP, 0.83f, ts);
        add("rug_grey", 5.55f, 4.8f, HP);
        add("sofa_two", 4.55f, 4.8f, HP);
        add("coffee_table_round", 5.85f, 4.8f, 0);
        int dk = add("desk", 3.7f, 3.33f, 0);
        add("laptop", 3.6f, 3.33f, 0, 0.75f, dk);
        add("chair_dining", 3.7f, 4.0f, PI);
        add("shelf_book", 5.45f, 3.32f, 0);
        add("lamp_floor", 7.1f, 5.7f, 0);
        add("picture_b", 3.7f, 3.005f, 0, 1.45f);
        add("plant_small", 1.95f, 5.65f, 0);
        add("curtains_green", 4.2f, 5.995f, PI);
        add("lamp_ceiling", 4.5f, 4.5f, 0, FLAT_CH);
        add("bed_single", 5.57f, 0.82f, HP);
        int ns = add("nightstand_painted", 4.78f, 1.62f, HP);
        add("alarm_clock", 4.78f, 1.62f, HP, 0.62f, ns);
        int cm = add("commode", 7.08f, 1.25f, -HP);
        add("vase_b", 7.08f, 1.25f, 0, 1.21f, cm);
        add("mirror_ornate", 7.395f, 1.25f, -HP, 1.45f);
        add("rug_round", 5.85f, 2.0f, 0);
        add("lamp_ceiling", 5.9f, 1.6f, 0, FLAT_CH);
        add("table_round", 2.95f, 0.78f, 0);
        add("chair_wood", 2.95f, 1.5f, PI);
    } else {                            // почти пустая: съехали и почти всё вывезли
        add("daybed", 4.6f, 3.45f, 0);
        add("stool_wood", 6.6f, 5.4f, 0);
        add("books_row", 6.9f, 5.7f, 0.5f);
        add("carpet_runner", 4.4f, 4.9f, HP);
        add("table_kitchen", 2.96f, 0.74f, 0);
    }
}

// шаг 5.57: квартиры и дома других игроков сети: обстановка и отделка приходят от хозяина
struct NetHome { unsigned owner = 0; std::string name; Home h; };
std::map<int, NetHome> gNetHomes;
Home* netHomeOf(int ent) {
    auto n = gNetHomes.find(ent);
    if (n == gNetHomes.end()) return nullptr;
    auto o = gHomes.find(ent);
    if (o != gHomes.end() && o->second.owned) return nullptr;       // это жильё у нас своё: каждый видит своё
    return &n->second.h;
}
Home& homeOf(int ent) {
    if (Home* nh = netHomeOf(ent)) return *nh;
    Home& H = gHomes[ent];
    if (!H.seeded && !H.owned) {
        H.seeded = true;
        if (ent >= 0 && ent < (int)gEnts.size()) hPreset(H, (int)((unsigned)gEnts[ent].seed % 3u));
    }
    return H;
}
bool homeOwned(int ent) { auto it = gHomes.find(ent); return it != gHomes.end() && it->second.owned; }

void homeSave() {
    if (gHomePath.empty()) return;
    FILE* f = fopen(gHomePath.c_str(), "w");
    if (!f) return;
    fprintf(f, "HOME 2\nstarter %d\n", gStarter);
    for (auto& kv : gHomes) {
        const Home& H = kv.second;
        if (!H.owned) continue;
        fprintf(f, "flat %d %d %d %d %d %d %d %d %d %d %d %d\n", kv.first, H.paper[0], H.paper[1], H.paper[2], H.paper[3], H.paper[4],
                H.floor[0], H.floor[1], H.floor[2], H.floor[3], H.floor[4], H.nextId);
        for (const HItem& it : H.items)
            fprintf(f, "it %d %s %d %d %.3f %.3f %.3f %.4f\n", kv.first, gShop->defs[it.def].id.c_str(), it.id, it.host, it.x, it.z, it.y, it.ang);
        if (H.sw || H.tv || !H.off.empty()) {
            fprintf(f, "sw %d %u %d", kv.first, H.sw, H.tv);
            for (int id : H.off) fprintf(f, " %d", id);
            fprintf(f, "\n");
        }
        if (H.parties) fprintf(f, "party %d %d %d\n", kv.first, H.parties, H.partyDay);
    }
    fclose(f);
}
bool homeLoad() {
    FILE* f = fopen(gHomePath.c_str(), "r");
    if (!f) return false;
    char line[512]; bool head = false; int ver = 1;
    while (fgets(line, sizeof line, f)) {
        char id[128]; int e, a[11]; HItem it;
        if (!strncmp(line, "HOME", 4)) { head = true; sscanf(line + 4, "%d", &ver); }
        else if (sscanf(line, "starter %d", &e) == 1) gStarter = e;
        else if (sscanf(line, "flat %d %d %d %d %d %d %d %d %d %d %d %d", &e, a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, a + 8, a + 9, a + 10) == 12) {
            if (e < 0 || (e >= (int)gEnts.size() && !(e >= 100000 && e < 100064))) continue;      // 100000+ - частные дома (шаг 5.55)
            Home& H = gHomes[e]; H.owned = true; H.seeded = true; H.items.clear();
            for (int k = 0; k < 5; k++) { H.paper[k] = std::clamp(a[k], -1, NPAPER - 1); H.floor[k] = std::clamp(a[5 + k], -1, NFLOOR - 1); }
            H.nextId = std::max(1, a[10]);
        } else if (!strncmp(line, "party ", 6)) {
            int n = 0, d = 0;
            if (sscanf(line, "party %d %d %d", &e, &n, &d) != 3) continue;
            auto h = gHomes.find(e);
            if (h != gHomes.end() && h->second.owned) { h->second.parties = std::max(0, n); h->second.partyDay = d; }
        } else if (!strncmp(line, "sw ", 3)) {
            unsigned bits = 0; int tv = 0, n = 0, id = 0;
            if (sscanf(line, "sw %d %u %d%n", &e, &bits, &tv, &n) != 3) continue;
            auto h = gHomes.find(e);
            if (h == gHomes.end() || !h->second.owned) continue;
            h->second.sw = bits & 31u; h->second.tv = tv; h->second.off.clear();
            for (const char* p = line + n; sscanf(p, "%d%n", &id, &n) == 1 && h->second.off.size() < 64; p += n) h->second.off.push_back(id);
        } else if (sscanf(line, "it %d %127s %d %d %f %f %f %f", &e, id, &it.id, &it.host, &it.x, &it.z, &it.y, &it.ang) == 8) {
            auto h = gHomes.find(e);
            it.def = hDef(id);
            if (h == gHomes.end() || !h->second.owned || it.def < 0) continue;
            h->second.items.push_back(it);
            h->second.nextId = std::max(h->second.nextId, it.id + 1);
        }
    }
    fclose(f);
    // шаг 5.43: в сохранениях до этой версии кухня и сантехника были частью стен - ставим их предметами, чтобы квартира не опустела
    if (head && ver < 2) for (auto& kv : gHomes) if (kv.second.owned) hFixtures(kv.second, 0);
    return head;
}

// ------------------------------------------------------------------ геометрия предметов
struct HBox { float cx, cz, ux, uz, vx, vz, hw, hd, y0, y1; };
HBox hBox(const HItem& it) {
    const ItemDef& d = gShop->defs[it.def];
    float s = std::sin(it.ang), c = std::cos(it.ang);
    HBox b; b.vx = s; b.vz = c; b.ux = -c; b.uz = s; b.hw = d.w * 0.5f; b.hd = d.d * 0.5f;
    b.cx = it.x; b.cz = it.z; b.y0 = it.y; b.y1 = it.y + d.h;
    if (d.kind == 2) { b.cx += b.vx * b.hd; b.cz += b.vz * b.hd; }
    if (d.kind == 3) { b.y0 = it.y - d.h; b.y1 = it.y; }
    return b;
}
Matrix hMat(const HItem& it) {
    float s = std::sin(it.ang), c = std::cos(it.ang);
    Vector3 V = {gF.r.x * s + gF.f.x * c, 0, gF.r.z * s + gF.f.z * c};
    Vector3 p = toWorld(it.x, floorY(gOpenFloor) + it.y, it.z);
    Matrix m = MatrixIdentity();
    m.m0 = V.z; m.m1 = 0; m.m2 = -V.x; m.m4 = 0; m.m5 = 1; m.m6 = 0; m.m8 = V.x; m.m9 = 0; m.m10 = V.z;
    m.m12 = p.x; m.m13 = p.y; m.m14 = p.z;
    return m;
}
void hExtent(const HBox& b, float& ex, float& ez) { ex = std::fabs(b.ux) * b.hw + std::fabs(b.vx) * b.hd; ez = std::fabs(b.uz) * b.hw + std::fabs(b.vz) * b.hd; }
bool hOverlap(const HBox& a, const HBox& b) {
    float dx = b.cx - a.cx, dz = b.cz - a.cz;
    const float ax[4][2] = {{a.ux, a.uz}, {a.vx, a.vz}, {b.ux, b.uz}, {b.vx, b.vz}};
    for (auto& n : ax) {
        float ra = std::fabs(a.ux * n[0] + a.uz * n[1]) * a.hw + std::fabs(a.vx * n[0] + a.vz * n[1]) * a.hd;
        float rb = std::fabs(b.ux * n[0] + b.uz * n[1]) * b.hw + std::fabs(b.vx * n[0] + b.vz * n[1]) * b.hd;
        if (std::fabs(dx * n[0] + dz * n[1]) > ra + rb - 0.004f) return false;
    }
    return true;
}
HBox hRectBox(const HRect& r) { return {(r.x0 + r.x1) * 0.5f, (r.z0 + r.z1) * 0.5f, 1, 0, 0, 1, (r.x1 - r.x0) * 0.5f, (r.z1 - r.z0) * 0.5f, 0, 1}; }
bool hPointIn(const HBox& b, float x, float z, float pad) {
    float dx = x - b.cx, dz = z - b.cz;
    return std::fabs(dx * b.ux + dz * b.uz) < b.hw + pad && std::fabs(dx * b.vx + dz * b.vz) < b.hd + pad;
}
int hRoomAt(float x, float z) {
    for (int i = 0; i < 5; i++) if (x >= HROOMS[i].x0 && x <= HROOMS[i].x1 && z >= HROOMS[i].z0 && z <= HROOMS[i].z1) return i;
    return -1;
}
bool hSolid(const HItem& it) { const ItemDef& d = gShop->defs[it.def]; return d.kind == 0 && d.solid; }
bool inFlatNow(float lx) { return gCur >= 0 && (houseNow() || lx > AX - 0.04f) && std::fabs(gFeet - floorY(gOpenFloor)) < 0.15f; }

bool homeBlocked(float x, float z) {
    if (gCur < 0 || (!houseNow() && x < AX) || std::fabs(gFeet - floorY(gOpenFloor)) > 0.15f) return false;
    if (houseNow()) for (const HRect& s : gSolids) if (x > s.x0 - 0.2f && x < s.x1 + 0.2f && z > s.z0 - 0.2f && z < s.z1 + 0.2f) return true;
    if (gNoHomeCollide || !gShop) return false;
    auto h = gHomes.find(gCur);
    if (h == gHomes.end()) return false;
    for (const HItem& it : h->second.items) {
        if (!hSolid(it)) continue;
        if (hMode == 2 && !hGhostNew && it.id == hGhost.id) continue;
        if (hPointIn(hBox(it), x, z, 0.2f)) return true;
    }
    return false;
}

struct HRay { float ox, oy, oz, dx, dy, dz; };
float hRayBox(const HRay& r, const HBox& b) {
    float px = r.ox - b.cx, pz = r.oz - b.cz;
    float o[3] = {px * b.ux + pz * b.uz, r.oy, px * b.vx + pz * b.vz};
    float d[3] = {r.dx * b.ux + r.dz * b.uz, r.dy, r.dx * b.vx + r.dz * b.vz};
    float lo[3] = {-std::max(b.hw, 0.04f), b.y0, -std::max(b.hd, 0.04f)}, hi[3] = {std::max(b.hw, 0.04f), std::max(b.y1, b.y0 + 0.05f), std::max(b.hd, 0.04f)};
    float t0 = 0, t1 = 1e9f;
    for (int k = 0; k < 3; k++) {
        if (std::fabs(d[k]) < 1e-6f) { if (o[k] < lo[k] || o[k] > hi[k]) return -1; continue; }
        float a = (lo[k] - o[k]) / d[k], c = (hi[k] - o[k]) / d[k];
        if (a > c) std::swap(a, c);
        t0 = std::max(t0, a); t1 = std::min(t1, c);
        if (t0 > t1) return -1;
    }
    return t0;
}

// куда встанет предмет, на который смотрит игрок. Возвращает false, если поставить нельзя (g при этом показывает место)
bool hAimGhost(const HRay& r, HItem& g, float plx, float plz, Home& H, std::string& why) {
    const ItemDef& d = gShop->defs[g.def];
    why.clear();
    float hl = std::hypot(r.dx, r.dz);
    float fx, fz, tf = 1e9f;
    if (r.dy < -0.04f) { tf = -r.oy / r.dy; if (tf * hl > 4.2f) tf = 4.2f / std::max(hl, 1e-3f); }
    if (tf < 1e8f) { fx = r.ox + r.dx * tf; fz = r.oz + r.dz * tf; }
    else { float q = hl > 1e-4f ? 2.4f / hl : 0; fx = r.ox + r.dx * q; fz = r.oz + r.dz * q; tf = 1e9f; }
    int proom = hRoomAt(plx, plz);
    if (proom < 0) proom = 1;
    g.host = 0;
    if (d.kind == 2) {                                  // на стену комнаты, в которой стоим
        const HRoom& R = HROOMS[proom];
        float best = 1e9f; int side = -1;
        const float wt[4] = {R.z0, R.z1, R.x0, R.x1};
        for (int s = 0; s < 4; s++) {
            float den = s < 2 ? r.dz : r.dx, org = s < 2 ? r.oz : r.ox;
            if (std::fabs(den) < 1e-5f) continue;
            float t = (wt[s] - org) / den;
            if (t <= 0.05f || t >= best) continue;
            float along = s < 2 ? r.ox + r.dx * t : r.oz + r.dz * t, yy = r.oy + r.dy * t;
            float lo = s < 2 ? R.x0 : R.z0, hi = s < 2 ? R.x1 : R.z1;
            if (along < lo - 0.05f || along > hi + 0.05f || yy < -0.2f || yy > FLAT_CH + 0.2f) continue;
            best = t; side = s;
        }
        if (side < 0) { why = "Наведите на стену"; return false; }
        float lo = side < 2 ? R.x0 : R.z0, hi = side < 2 ? R.x1 : R.z1;
        if (hi - lo < d.w + 0.04f) { why = "Стена слишком короткая"; return false; }
        if (d.h > FLAT_CH - 0.02f) { why = "Слишком высокий предмет"; return false; }
        float along = std::clamp(side < 2 ? r.ox + r.dx * best : r.oz + r.dz * best, lo + d.w * 0.5f + 0.02f, hi - d.w * 0.5f - 0.02f);
        float yy = std::clamp(r.oy + r.dy * best - d.h * 0.5f, 0.02f, FLAT_CH - d.h - 0.02f);
        if (d.id.rfind("curtains", 0) == 0) yy = 0;
        const float off = 0.006f;
        if (side == 0) { g.x = along; g.z = R.z0 + off; g.ang = 0; }
        else if (side == 1) { g.x = along; g.z = R.z1 - off; g.ang = PI; }
        else if (side == 2) { g.x = R.x0 + off; g.z = along; g.ang = PI * 0.5f; }
        else { g.x = R.x1 - off; g.z = along; g.ang = -PI * 0.5f; }
        g.y = yy;
        return true;
    }
    if (d.kind == 3 && r.dy > 0.04f) {                  // на потолок: можно смотреть прямо на него
        float t = (FLAT_CH - r.oy) / r.dy;
        if (t * hl < 4.5f) { fx = r.ox + r.dx * t; fz = r.oz + r.dz * t; }
    }
    if (d.kind == 1) {                                  // мелочь: сначала ищем полку или столешницу под прицелом
        float bt = tf; int bh = 0; float by = 0, bx = fx, bz = fz;
        for (const HItem& j : H.items) {
            const ItemDef& dj = gShop->defs[j.def];
            if (dj.lv.empty() || j.id == g.id) continue;
            HBox b = hBox(j);
            for (const ItemLevel& lv : dj.lv) {
                if (lv.clear < d.h && lv.clear < 8.0f) continue;
                float yl = j.y + lv.y;
                if (std::fabs(r.dy) < 1e-4f) continue;
                float t = (yl - r.oy) / r.dy;
                if (t <= 0.05f || t >= bt || t * hl > 3.2f) continue;
                float px = r.ox + r.dx * t, pz = r.oz + r.dz * t;
                float qx = px - j.x, qz = pz - j.z;
                float mx = qx * b.ux + qz * b.uz, mz = qx * b.vx + qz * b.vz;
                if (mx < lv.x0 - 0.02f || mx > lv.x1 + 0.02f || mz < lv.z0 - 0.02f || mz > lv.z1 + 0.02f) continue;
                bt = t; bh = j.id; by = yl; bx = px; bz = pz;
            }
        }
        if (bh) {
            g.x = bx; g.z = bz; g.y = by; g.host = bh;
            float rg = std::min(d.w, d.d) * 0.5f;
            for (const HItem& o : H.items) {
                if (o.host != bh || o.id == g.id || std::fabs(o.y - by) > 0.03f) continue;
                const ItemDef& od = gShop->defs[o.def];
                if (std::hypot(o.x - g.x, o.z - g.z) < (rg + std::min(od.w, od.d) * 0.5f) * 0.8f) { why = "Здесь уже что-то стоит"; return false; }
            }
            return true;
        }
    }
    int room = hRoomAt(fx, fz);
    if (room < 0) room = proom;
    const HRoom& R = HROOMS[room];
    g.x = fx; g.z = fz; g.y = d.kind == 3 ? FLAT_CH : 0;
    HBox b = hBox(g);
    float ex, ez; hExtent(b, ex, ez);
    if (R.x1 - R.x0 < 2 * ex + 0.03f || R.z1 - R.z0 < 2 * ez + 0.03f) { why = "Здесь не помещается: поверните или выберите другую комнату"; return false; }
    g.x = std::clamp(g.x, R.x0 + ex + 0.012f, R.x1 - ex - 0.012f);
    g.z = std::clamp(g.z, R.z0 + ez + 0.012f, R.z1 - ez - 0.012f);
    if (d.h > FLAT_CH - 0.02f) { why = "Не проходит по высоте"; return false; }
    if (d.kind != 0 || !d.solid) return true;
    b = hBox(g);
    for (const HRect& q : gKeep) if (hOverlap(b, hRectBox(q))) { why = houseNow() ? "Здесь проход или камин: поставьте в стороне" : "Нельзя загораживать дверь"; return false; }
    for (const HItem& o : H.items) {
        if (o.id == g.id || !hSolid(o)) continue;
        if (hOverlap(b, hBox(o))) { why = "Место занято"; return false; }
    }
    if (hPointIn(b, plx, plz, 0.3f)) { why = "Отойдите: вы стоите на этом месте"; return false; }
    return true;
}

void hCatList() {
    hList.clear();
    if (!gShop || hCats.empty()) return;
    int c = hCats[std::clamp(hCat, 0, (int)hCats.size() - 1)];
    if (c < 0) return;
    for (size_t i = 0; i < gShop->defs.size(); i++) {
        const ItemDef& d = gShop->defs[i];
        if (d.catIdx == c && d.units == 0 && !d.made && !d.prop) hList.push_back((int)i);
    }
}
void hCloseUi() { hMode = 0; hHasOld = false; }
void buildDoors();
Ent entOf(int idx);
void hRebuild() {                       // после смены отделки или времени суток: стены строятся заново, двери лифта - тоже
    if (gCur < 0) return;
    bool seen = gFlatSeen;
    build(entOf(gCur));
    gFlatSeen = seen; gLastDoor = -1;
    buildDoors();
}
