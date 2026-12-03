// ShopSim - шаг 5.15: своя квартира - управление, каталог, рисование. Включается в hall.cpp (пространство имён hall).
namespace {

// шаг 5.63: гости (home_guests.inc)
std::string guestsToggle(Home& H);
bool guestsDebug(const std::string& cmd, Home& H);
void guestsTick(float dt, float lx, float lz, bool here);
bool guestsHere();
Rectangle hGuestBtn = {0, 0, 0, 0};

struct HLay { Rectangle panel, list, close, up, dn; float rowH, k; int rows; };
HLay hLayout(int SW, int SH) {
    HLay L; L.k = std::clamp(SH / 720.0f, 0.8f, 1.7f);
    float w = std::min(SW - 24.0f, 860 * L.k), h = std::min(SH - 40.0f, 520 * L.k);
    L.panel = {(SW - w) * 0.5f, (SH - h) * 0.5f, w, h};
    float lw = 196 * L.k;
    L.list = {L.panel.x + lw + 10 * L.k, L.panel.y + 46 * L.k, w - lw - 20 * L.k - 40 * L.k, h - 46 * L.k - 40 * L.k};
    L.rowH = 62 * L.k;
    L.rows = std::max(1, (int)(L.list.height / L.rowH));
    L.close = {L.panel.x + w - 40 * L.k, L.panel.y + 8 * L.k, 30 * L.k, 30 * L.k};
    L.up = {L.list.x + L.list.width + 6 * L.k, L.list.y, 30 * L.k, 44 * L.k};
    L.dn = {L.list.x + L.list.width + 6 * L.k, L.list.y + L.list.height - 44 * L.k, 30 * L.k, 44 * L.k};
    return L;
}
Rectangle hCatRect(const HLay& L, int i) { return {L.panel.x + 10 * L.k, L.panel.y + 46 * L.k + i * 38 * L.k, 186 * L.k, 34 * L.k}; }
Rectangle hRowRect(const HLay& L, int r) { return {L.list.x, L.list.y + r * L.rowH, L.list.width, L.rowH - 4 * L.k}; }
Rectangle hBuyRect(const HLay& L, int r) { Rectangle q = hRowRect(L, r); return {q.x + q.width - 112 * L.k, q.y + (q.height - 32 * L.k) * 0.5f, 104 * L.k, 32 * L.k}; }
int hFinishCount() { return NPAPER + NFLOOR; }
bool hIsBed(const ItemDef& d) { return d.id.rfind("bed", 0) == 0 || d.id == "daybed" || d.id.rfind("sofa", 0) == 0; }
void hToast(const std::string& s, float t = 3.4f) { gToast = s; gToastT = t; }
// шаг 5.60: бытовые действия. F у предмета: 1 - готовить на плите, 2 - телевизор, 3 - душ или ванна, 4 - лампа; K - верхний свет комнаты
const int COOK_PRICE = 120, COOK_MIN = 30, SHOWER_MIN = 15;
int hAction(const ItemDef& d) {
    const std::string& s = d.id;
    if (s == "stove") return 1;
    if (s == "tv_crt" || s == "tv_small" || s == "tv_flat" || s == "tv_wall") return 2;
    if (s == "bath" || s == "shower_cabin") return 3;
    if (s == "lamp_floor" || s == "lamp_table" || s == "sconce" || s == "chandelier" || s == "lantern_chandelier") return 4;
    return 0;
}
bool hIsOff(const Home& H, int id) { return std::find(H.off.begin(), H.off.end(), id) != H.off.end(); }
Rectangle hLightBtn = {0, 0, 0, 0};
std::string hActLabel;
void hPass(float minutes) { if (gShop->clockMin + minutes < 23 * 60 + 55) gShop->clockMin += minutes; }      // время идёт, но через полночь не перескакиваем
std::string hDo(Home& H, const HItem& A, int act) {
    static const char* SHOWS[5] = {"новости", "прогноз погоды", "футбол", "старое кино", "передача про путешествия"};
    if (act == 1) {
        if (gShop->money < COOK_PRICE) return TextFormat("На продукты нужно %d ₽", COOK_PRICE);
        gShop->money -= COOK_PRICE; hPass(COOK_MIN); gShop->save();
        return TextFormat("Вы приготовили еду: −%d ₽ на продукты, прошло %d минут", COOK_PRICE, COOK_MIN);
    }
    if (act == 2) {
        H.tv = H.tv == A.id ? 0 : A.id; homeSave();
        return H.tv ? std::string("Телевизор включён: идёт ") + SHOWS[(int)(gShop->clockMin / 30) % 5] : std::string("Телевизор выключен");
    }
    if (act == 3) { hPass(SHOWER_MIN); return TextFormat("Вы приняли душ: прошло %d минут", SHOWER_MIN); }
    if (act == 4) {
        auto it = std::find(H.off.begin(), H.off.end(), A.id);
        const bool was = it != H.off.end();
        if (was) H.off.erase(it); else H.off.push_back(A.id);
        homeSave();
        return was ? "Лампа включена" : "Лампа выключена";
    }
    return "";
}
std::string hSwitch(Home& H, int room) {
    H.sw ^= 1u << room; homeSave();
    return TextFormat("%s: верхний свет %s", HROOMS[room].name, (H.sw >> room) & 1 ? "выключен" : "включён");
}
bool hHasGuests(const Home& H, int id) { for (const HItem& o : H.items) if (o.host == id) return true; return false; }
const char* hKindNote(int kind) { return kind == 1 ? "мелочь: на пол, полку или стол" : kind == 2 ? "на стену" : kind == 3 ? "на потолок" : "на пол"; }
bool hPrevLocked = false;
bool hAutoPlace = false;

}  // namespace

void homeInit(Shop* shop, bool newGame) {
    gShop = shop; gHomes.clear(); gStarter = -1; hMode = 0; gHModel.clear(); hCats.clear();
    if (!shop) return;
    size_t q = shop->savePath.find_last_of("/\\");
    gHomePath = (q == std::string::npos ? std::string() : shop->savePath.substr(0, q + 1)) + "shopsim_home.txt";
    for (size_t i = 0; i < shop->cats.size(); i++) if (shop->cats[i].rfind("Дом:", 0) == 0) hCats.push_back((int)i);
    for (const char* nm : {"Мебель", "Техника", "Декор"})
        for (size_t i = 0; i < shop->cats.size(); i++) {
            std::string c = shop->cats[i];
            while (!c.empty() && c.back() == ' ') c.pop_back();
            if (c == nm) { hCats.push_back((int)i); break; }
        }
    hCats.push_back(-1);
    hCats.push_back(-2);                               // шаг 5.60: двор частного дома
    bool ok = !newGame && homeLoad();
    if (!ok || gStarter < 0 || gStarter >= (int)gEnts.size() || !homeOwned(gStarter)) {
        if (!ok) gHomes.clear();
        float tx = 0, tz = 0;
        if (shop->startLot >= 0 && shop->startLot < (int)shop->city->premises.size()) { tx = shop->city->premises[shop->startLot].door.x; tz = shop->city->premises[shop->startLot].door.z; }
        float best = 1e9f; int bi = -1;
        for (size_t i = 0; i < gEnts.size(); i++) {
            float sc = std::hypot(gEnts[i].ox - tx, gEnts[i].oz - tz) + (gEnts[i].levels > 5 ? 160.0f : 0.0f) + (gEnts[i].levels < 3 ? 400.0f : 0.0f);
            if (sc < best) { best = sc; bi = (int)i; }
        }
        gStarter = bi;
        if (bi >= 0) { Home& H = gHomes[bi]; H = Home(); H.owned = true; H.seeded = true; hPreset(H, 0); homeSave(); }
    }
}

void homeFlush() { if (gShop) homeSave(); }
int homeEntrance() { return gStarter; }
bool homeUi() { return gCur >= 0 && hMode == 1; }
bool homeBusy() { return gCur >= 0 && hMode != 0; }
bool homeEsc() {
    if (gCur < 0 || hMode == 0) return false;
    hCloseUi();
    return true;
}
std::string entranceNote(int idx) {
    if (isHouse(idx)) {                                 // шаг 5.55: частный дом
        const homes::Home& h = homes::get(idx - HB);
        return homes::owned(idx - HB) ? TextFormat(" · %s · ваш дом", h.title.c_str()) : TextFormat(" · %s · продаётся за %s ₽", h.title.c_str(), fmtMoney(h.price));
    }
    if (idx < 0 || idx >= (int)gEnts.size() || !homeOwned(idx)) return "";
    int apt = 0, fl = flatFloorOf(gEnts[idx], &apt);
    return TextFormat(" · ваша квартира %d, этаж %d", apt, fl);
}
int flatOffers(std::vector<FlatOffer>& out) {
    out.clear();
    for (size_t i = 0; i < gEnts.size(); i++) {
        const Ent& e = gEnts[i];
        FlatOffer o; o.ent = (int)i; o.floor = flatFloorOf(e, &o.apt); o.levels = e.levels; o.building = e.building;
        o.price = flatPrice(e); o.ox = e.ox; o.oz = e.oz;
        float dx = e.ox - e.x, dz = e.oz - e.z, l = std::hypot(dx, dz);
        if (l > 1e-3f) { o.nx = dx / l; o.nz = dz / l; }
        o.owned = homeOwned((int)i); o.lift = e.levels >= 6;
        out.push_back(o);
    }
    return (int)out.size();
}
// ---- шаг 5.57: игра по сети. Своё жильё (квартиры и дома) - текстом для других игроков; чужое - в gNetHomes
bool netHomeText(int k, int& ent, std::string& out) {
    if (!gShop) return false;
    for (int i = 0; i < homes::count(); i++) if (homes::owned(i)) houseSync(HB + i);      // дом куплен с телефона, внутрь ещё не входили
    int n = 0;
    for (auto& kv : gHomes) {
        const Home& H = kv.second;
        if (!H.owned) continue;
        if (n++ != k) continue;
        ent = kv.first;
        char b[160];
        snprintf(b, sizeof b, "flat %d %d %d %d %d %d %d %d %d %d\n", H.paper[0], H.paper[1], H.paper[2], H.paper[3], H.paper[4], H.floor[0], H.floor[1], H.floor[2], H.floor[3], H.floor[4]);
        out = b;
        for (const HItem& it : H.items) {
            if (it.def < 0 || it.def >= (int)gShop->defs.size()) continue;
            snprintf(b, sizeof b, "it %s %d %d %.3f %.3f %.3f %.4f\n", gShop->defs[it.def].id.c_str(), it.id, it.host, it.x, it.z, it.y, it.ang);
            out += b;
        }
        return true;
    }
    return false;
}
bool netHomeApply(int ent, unsigned owner, const std::string& name, const std::string& text) {
    if (!gShop || !owner || ent < 0 || (ent >= (int)gEnts.size() && !(ent >= HB && ent < HB + homes::count()))) return false;
    auto old = gNetHomes.find(ent);
    if (old != gNetHomes.end() && old->second.owner != owner) return false;
    Home H; H.seeded = true; H.owned = false;
    bool head = false;
    size_t p = 0;
    while (p < text.size()) {
        size_t e = text.find('\n', p); if (e == std::string::npos) e = text.size();
        const std::string line = text.substr(p, e - p); p = e + 1;
        char id[128]; int a[10]; HItem it;
        if (sscanf(line.c_str(), "flat %d %d %d %d %d %d %d %d %d %d", a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, a + 8, a + 9) == 10) {
            for (int k = 0; k < 5; k++) { H.paper[k] = std::clamp(a[k], -1, NPAPER - 1); H.floor[k] = std::clamp(a[5 + k], -1, NFLOOR - 1); }
            head = true;
        } else if (sscanf(line.c_str(), "it %127s %d %d %f %f %f %f", id, &it.id, &it.host, &it.x, &it.z, &it.y, &it.ang) == 7) {
            it.def = hDef(id);
            if (it.def < 0 || H.items.size() >= 600 || std::fabs(it.x) > 60 || std::fabs(it.z) > 60 || it.y < -1 || it.y > 6) continue;
            H.items.push_back(it); H.nextId = std::max(H.nextId, it.id + 1);
        }
    }
    if (!head) return false;
    NetHome& N = gNetHomes[ent];
    N.owner = owner; N.name = name; N.h = H;
    return true;
}
void netHomeDrop(unsigned owner, int only) {
    for (auto it = gNetHomes.begin(); it != gNetHomes.end();) {
        if ((!owner || it->second.owner == owner) && (only < 0 || it->first == only)) it = gNetHomes.erase(it); else ++it;
    }
}
int netHomeCount() { return (int)gNetHomes.size(); }

bool flatBuy(int ent) {
    if (!gShop || ent < 0 || ent >= (int)gEnts.size() || homeOwned(ent)) return false;
    if (netHomeOf(ent)) return false;
    long long price = flatPrice(gEnts[ent]);
    if (gShop->money < price) return false;
    Home& H = homeOf(ent);
    gShop->money -= price; H.owned = true;
    homeSave(); gShop->save();
    return true;
}
bool homePos(Vector3& door) {
    if (gStarter < 0 || gStarter >= (int)gEnts.size()) return false;
    door = {gEnts[gStarter].ox, 0, gEnts[gStarter].oz};
    return true;
}

void submitItems() {
    if (gCur < 0 || !gShop) return;
    if (houseNow()) {                                // шаг 5.62: обстановка второго этажа и подвала дома
        for (const HouseLay::Fix& f : gHL.fix) {
            const int md = hModel(f.it.def);
            if (md >= 0) mdl::dynAdd(md, MatrixMultiply(hMat(f.it), MatrixTranslate(0, f.lv == 0 ? gHL.hU : -gHL.hB, 0)));
        }
    } else if (std::fabs(gFeet - floorY(gOpenFloor)) > 3.3f) return;
    Home& H = homeOf(gCur);
    for (const HItem& it : H.items) {
        if (hMode == 2 && !hGhostNew && it.id == hGhost.id) continue;
        // шаг 5.43: в чужой квартире без окна в комнате шторы на глухой стене не вешаются
        if (!houseNow() && !gRoomWindow && !H.owned && it.z > 5.9f && it.def >= 0 && it.def < (int)gShop->defs.size() && gShop->defs[it.def].id.rfind("curtains", 0) == 0) continue;
        int md = hModel(it.def);
        if (md >= 0) mdl::dynAdd(md, hMat(it));
        // шаг 5.60: экран телевизора. Включён - светится картинка; плоский выключенный - тёмный (картинка нарисована на самой модели)
        const std::string& tid = gShop->defs[it.def].id;
        if (tid == "tv_crt" || tid == "tv_small" || tid == "tv_flat" || tid == "tv_wall") {
            static int idPic = -2, idDark = -1;
            if (idPic == -2) { idPic = mdl::item("tv_pic"); idDark = mdl::item("tv_dark"); }
            // прямоугольник экрана в модели: x0, x1, y0, y1, z; у плоских картинка нарисована на самой модели (у настенной - реклама магазина)
            static const float SCR[4][5] = {{-0.25f, 0.10f, 0.14f, 0.40f, 0.224f}, {-0.15f, 0.15f, 0.15f, 0.36f, 0.18f}, {-0.478f, 0.478f, 0.072f, 0.618f, 0.0245f}, {-0.548f, 0.548f, 0.012f, 0.638f, 0.0795f}};
            const int k = tid == "tv_crt" ? 0 : tid == "tv_small" ? 1 : tid == "tv_flat" ? 2 : 3;
            const bool on = H.tv == it.id;
            const int m2 = on ? (k == 2 ? -1 : idPic) : (k >= 2 ? idDark : -1);
            if (m2 >= 0) {
                const float x0 = SCR[k][0], x1 = SCR[k][1], y0 = SCR[k][2], y1 = SCR[k][3], z = SCR[k][4];
                mdl::dynAdd(m2, MatrixMultiply(MatrixMultiply(MatrixScale(x1 - x0, y1 - y0, 1.0f), MatrixTranslate((x0 + x1) * 0.5f, y0, z)), hMat(it)));
            }
        }
    }
    if (hMode == 2) {
        int md = hModel(hGhost.def);
        if (md >= 0) mdl::dynGhost(md, hMat(hGhost), hGhostOk ? Color{60, 225, 110, 255} : Color{255, 60, 50, 255}, hGhostOk ? 0.42f : 0.55f);
    }
}

bool homeUpdate(const HomeIn& in) {
    hUi.clear(); hHintText.clear(); hAim = 0;
    for (Rectangle& b : hBtn) b = {0, 0, 0, 0};
    hCatBtn = {0, 0, 0, 0}; hLightBtn = {0, 0, 0, 0}; hGuestBtn = {0, 0, 0, 0};
    bool prevLocked = hPrevLocked;
    hPrevLocked = in.locked;
    if (gCur < 0 || !gShop) { hMode = 0; guestsTick(0, 0, 0, false); return false; }
    float lx, lz;
    toLocal(in.player, lx, lz);
    guestsTick(in.dt, lx, lz, inFlatNow(lx));
    if (!inFlatNow(lx)) { hMode = 0; return false; }
    Home& H = homeOf(gCur);
    hBuyT = std::max(0.0f, hBuyT - in.dt);
    int room = hRoomAt(lx, lz);
    if (room >= 0) hRoomNow = room;
    const int SW = in.SW, SH = in.SH;
    const float k = std::clamp(SH / 720.0f, 0.8f, 1.7f), bh = (in.touch ? 50.0f : 36.0f) * k;
    HRay r; r.ox = lx; r.oz = lz; r.oy = in.player.y - gF.o.y - floorY(gOpenFloor);
    Vector3 D = {std::sin(in.yaw) * std::cos(in.pitch), std::sin(in.pitch), -std::cos(in.yaw) * std::cos(in.pitch)};
    r.dx = D.x * gF.r.x + D.z * gF.r.z; r.dz = D.x * gF.f.x + D.z * gF.f.z; r.dy = D.y;

    if (!H.owned) {                                     // квартира продаётся
        hMode = 0;
        if (gHint != 0) return false;
        const bool hs = houseNow();
        long long price = hs ? homes::get(gCur - HB).price : flatPrice(gEnts[gCur]);
        {   // шаг 5.57: жильё другого игрока сети не продаётся
            auto nh = gNetHomes.find(gCur);
            if (nh != gNetHomes.end() && &nh->second.h == &H) {
                hBtn[0] = {SW * 0.5f - 190 * k, SH * 0.70f, 380 * k, bh};
                hHintText = TextFormat(hs ? "Дом игрока %s" : "Квартира игрока %s", nh->second.name.c_str());
                return false;
            }
        }
        hBtn[0] = {SW * 0.5f - 190 * k, SH * 0.70f, 380 * k, bh};
        hHintText = in.touch ? TextFormat(hs ? "Купить дом — %s ₽" : "Купить квартиру — %s ₽", fmtMoney(price)) : TextFormat(hs ? "E — купить дом за %s ₽" : "E — купить квартиру за %s ₽", fmtMoney(price));
        if (in.act || plat::pressedIn(hBtn[0])) {
            if (gShop->money < price) hToast(TextFormat(hs ? "Не хватает денег: дом стоит %s ₽" : "Не хватает денег: квартира стоит %s ₽", fmtMoney(price)));
            else if (hBuyT <= 0) { hBuyT = 6.0f; hToast("Нажмите ещё раз, чтобы подтвердить покупку (мебель остаётся вам)", 5.0f); }
            else {
                gShop->money -= price; H.owned = true; hBuyT = 0;
                if (hs) homes::grant(gCur - HB);
                homeSave(); gShop->save();
                if (hs) hToast(in.touch ? "Дом ваш! Кнопка «Мебель» — каталог" : "Дом ваш! B — каталог мебели и отделки, F у кровати — спать", 5.0f);
                else hToast(in.touch ? "Квартира ваша! Кнопка «Мебель» — каталог" : "Квартира ваша! B — каталог мебели и отделки", 5.0f);
            }
        }
        return false;
    }

    // шаг 5.60: в Берлине и Пекине подпись дома стоит строкой ниже (над ней «Домой»), кнопки уходят под неё
    hCatBtn = {SW * 0.5f - (hMode == 0 ? 181 : 62) * k, (houseNow() && (gHL.zone == 1 || gHL.zone == 2) ? 74 : 40) * k, 124 * k, (in.touch ? 40.0f : 26.0f) * k};
    if (hMode == 0) {
        if (IsKeyPressed(KEY_B) || plat::pressedIn(hCatBtn)) {
            if (guestsHere()) hToast("При гостях мебель не двигают: сначала проводите их (G)");
            else { hMode = 1; hScroll = 0; hCatList(); return true; }
        }
        hLightBtn = {hCatBtn.x + hCatBtn.width + 8 * k, hCatBtn.y, 104 * k, hCatBtn.height};       // шаг 5.60: выключатель комнаты
        if (hRoomNow >= 0 && (IsKeyPressed(KEY_K) || plat::pressedIn(hLightBtn))) hToast(hSwitch(H, hRoomNow));
        hGuestBtn = {hLightBtn.x + hLightBtn.width + 8 * k, hCatBtn.y, 118 * k, hCatBtn.height};       // шаг 5.63: позвать или проводить гостей
        if (IsKeyPressed(KEY_G) || plat::pressedIn(hGuestBtn)) hToast(guestsToggle(H), 4.5f);
        float bt = 3.0f;
        for (const HItem& it : H.items) { float t = hRayBox(r, hBox(it)); if (t >= 0 && t < bt) { bt = t; hAim = it.id; } }
        if (!hAim || gHint != 0) { hAim = gHint != 0 ? 0 : hAim; return false; }
        const HItem* A = nullptr;
        for (const HItem& it : H.items) if (it.id == hAim) A = &it;
        const ItemDef& d = gShop->defs[A->def];
        long long back = d.price / 2;
        bool bed = hIsBed(d);
        const int act = hAction(d);
        hActLabel = bed ? "Спать" : act == 1 ? "Готовить" : act == 2 ? (H.tv == A->id ? "Выключить" : "Включить") : act == 3 ? "Принять душ" : act == 4 ? (hIsOff(H, A->id) ? "Включить" : "Выключить") : "";
        if (in.touch) {
            float w = 150 * k, gap = 8 * k, n = bed || act ? 3 : 2, x0 = SW * 0.5f - (n * w + (n - 1) * gap) * 0.5f;
            for (int i = 0; i < (int)n; i++) hBtn[i] = {x0 + i * (w + gap), SH * 0.70f, w, bh};
            hHintText = d.name;
        } else hHintText = TextFormat("%s  ·  E — переставить  ·  X — продать за %s ₽%s", d.name.c_str(), fmtMoney(back), bed ? "  ·  F — спать" : act == 1 ? TextFormat("  ·  F — готовить (%d ₽)", COOK_PRICE) : act == 2 ? (H.tv == A->id ? "  ·  F — выключить" : "  ·  F — включить") : act == 3 ? "  ·  F — принять душ" : act == 4 ? (hIsOff(H, A->id) ? "  ·  F — включить" : "  ·  F — выключить") : "");
        bool mv = in.act || plat::pressedIn(hBtn[0]), sell = IsKeyPressed(KEY_X) || plat::pressedIn(hBtn[1]);
        bool sleep = bed && (IsKeyPressed(KEY_F) || plat::pressedIn(hBtn[2]));
        const bool chore = !bed && act && (IsKeyPressed(KEY_F) || plat::pressedIn(hBtn[2]));
        if (chore) { const HItem a = *A; hToast(hDo(H, a, act), 4.0f); }
        else if ((mv || sell || sleep) && guestsHere()) hToast(sleep ? "При гостях не спят: сначала проводите их (G)" : "При гостях мебель не двигают: сначала проводите их (G)");
        else if ((mv || sell) && hHasGuests(H, A->id)) hToast("Сначала уберите то, что на нём стоит");
        else if (mv) { hGhost = *A; hOld = *A; hHasOld = true; hGhostNew = false; hRot = 0; hGhostOk = false; hMode = 2; }
        else if (sell) {
            int id = A->id;
            std::string nm = d.name;
            H.items.erase(std::remove_if(H.items.begin(), H.items.end(), [&](const HItem& o) { return o.id == id; }), H.items.end());
            gShop->money += back;
            homeSave(); gShop->save();
            hToast(TextFormat("Продано: %s, +%s ₽", nm.c_str(), fmtMoney(back)));
        } else if (sleep) {
            if (gShop->clockMin >= 20 * 60 || gShop->clockMin < 7 * 60) { gShop->skipNight(); hToast("Доброе утро! На часах 7:00", 4.0f); }
            else hToast("Спать ещё рано: ложитесь после 20:00");
        }
        return false;
    }

    if (hMode == 1) {                                   // каталог
        HLay L = hLayout(SW, SH);
        hUi.push_back(L.panel);
        if (IsKeyPressed(KEY_B) || plat::pressedIn(L.close)) { hMode = 0; return false; }
        for (int i = 0; i < (int)hCats.size(); i++)
            if (plat::pressedIn(hCatRect(L, i))) { hCat = i; hScroll = 0; hCatList(); }
        const bool yard = hCats[std::clamp(hCat, 0, (int)hCats.size() - 1)] == -2;
        bool fin = hCats[std::clamp(hCat, 0, (int)hCats.size() - 1)] == -1;
        int total = yard ? (houseNow() ? homes::yardOptions() : 0) : fin ? hFinishCount() : (int)hList.size();
        if (in.wheel != 0) hScroll -= in.wheel > 0 ? 1 : -1;
        if (plat::pressedIn(L.up)) hScroll -= L.rows - 1;
        if (plat::pressedIn(L.dn)) hScroll += L.rows - 1;
        hScroll = std::clamp(hScroll, 0, std::max(0, total - L.rows));
        for (int rr = 0; rr < L.rows && rr + hScroll < total; rr++) {
            int idx = rr + hScroll;
            if (!fin && !yard) mdl::thumb(hModel(hList[idx]));
            if (!plat::pressedIn(hBuyRect(L, rr))) continue;
            if (yard) hToast(homes::yardBuy(*gShop, gCur - HB, idx), 5.0f);
            else if (fin) {
                bool wall = idx < NPAPER;
                int v = wall ? idx : idx - NPAPER;
                int price = wall ? HPAPERS[v].price : HFLOORS[v].price;
                int& cur = wall ? H.paper[hRoomNow] : H.floor[hRoomNow];
                if (cur == v) hToast("Уже сделано");
                else if (gShop->money < price) hToast("Не хватает денег");
                else {
                    gShop->money -= price; cur = v;
                    homeSave(); gShop->save(); hRebuild();
                    hToast(TextFormat("%s: %s", HROOMS[hRoomNow].name, wall ? HPAPERS[v].name : HFLOORS[v].name));
                }
            } else {
                const ItemDef& d = gShop->defs[hList[idx]];
                if (gShop->money < d.price) { hToast("Не хватает денег"); continue; }
                hGhost = HItem(); hGhost.def = hList[idx]; hGhost.id = H.nextId; hGhostNew = true; hHasOld = false; hRot = 0; hGhostOk = false;
                hMode = 2;
                return false;
            }
        }
        return true;
    }

    // hMode == 2: ставим предмет
    const ItemDef& d = gShop->defs[hGhost.def];
    {
        float w = 138 * k, gap = 8 * k, x0 = SW * 0.5f - (3 * w + 2 * gap) * 0.5f;
        for (int i = 0; i < 3; i++) hBtn[i] = {x0 + i * (w + gap), SH * 0.76f, w, bh};
    }
    if (d.kind != 2) {
        if (IsKeyPressed(KEY_R) || plat::pressedIn(hBtn[1])) hRot++;
        if (in.wheel > 0) hRot++;
        if (in.wheel < 0) hRot--;
        float base = hGhostNew ? std::round(std::atan2(-r.dx, -r.dz) / (PI * 0.5f)) * (PI * 0.5f) : hOld.ang;
        hGhost.ang = base + hRot * (PI / 12.0f);
    }
    std::string why;
    hGhostOk = hAimGhost(r, hGhost, lx, lz, H, why);
    hHintText = why;
    bool place = (in.click && prevLocked) || in.act || plat::pressedIn(hBtn[0]);
    if (hAutoPlace && hGhostOk) { place = true; hAutoPlace = false; }          // отладка: --home "place"
    bool cancel = in.rclick || plat::pressedIn(hBtn[2]);
    if (cancel) { hCloseUi(); return false; }
    if (place && !hGhostOk) hToast(why.empty() ? "Сюда поставить нельзя" : why, 2.4f);
    else if (place) {
        if (hGhostNew) {
            if (gShop->money < d.price) { hToast("Не хватает денег"); hCloseUi(); return false; }
            gShop->money -= d.price;
            hGhost.id = H.nextId++;
            H.items.push_back(hGhost);
            hToast(TextFormat("Куплено: %s, −%s ₽", d.name.c_str(), fmtMoney(d.price)), 2.6f);
        } else {
            for (HItem& o : H.items) if (o.id == hGhost.id) o = hGhost;
        }
        homeSave(); gShop->save();
        hCloseUi();
    }
    return false;
}

// шаг 5.56: точка внутри комнат квартиры или дома (для дождя и снега за окном: внутри капли не рисуются)
bool roomPoint(float x, float y, float z) {
    if (gCur < 0) return false;
    const float fy = floorY(gOpenFloor) + gF.o.y;
    const bool st = houseNow() && gHL.st;
    if (y < fy - 0.4f - (st ? gHL.hB : 0.0f) || y > fy + FLAT_CH + 0.5f + (st ? gHL.chU + 0.25f : 0.0f)) return false;
    const Vector3 o = toWorld(0, 0, 0), ux = toWorld(1, 0, 0), vz = toWorld(0, 0, 1);
    const float dx = x - o.x, dz = z - o.z;
    const float lx = dx * (ux.x - o.x) + dz * (ux.z - o.z), lz = dx * (vz.x - o.x) + dz * (vz.z - o.z);
    if (st && lx > gHL.hw - 0.1f && lx < gHL.sx1 + 0.25f && lz > gHL.sz0 - 0.25f && lz < gHL.sz1 + 0.25f) return true;       // шаг 5.62: лестничная клетка
    for (int r = 0; r < 5; r++) if (lx > HROOMS[r].x0 - 0.25f && lx < HROOMS[r].x1 + 0.25f && lz > HROOMS[r].z0 - 0.25f && lz < HROOMS[r].z1 + 0.25f) return true;
    return false;
}

// шаг 5.43: свет квартиры. Днём комнаты освещают окна (ярче у окна, темнее в глубине), вечером - плафоны
// и купленные лампы: торшер, люстра, бра, настольная лампа. У каждой комнаты свой свет.
void roomLights(RoomLights& L, float night, float timeSec) {
    L.n = 0;
    if (gCur < 0) return;
    (void)timeSec;
    const float y = floorY(gOpenFloor), ch = FLAT_CH;
    Vector3 o = toWorld(0, 0, 0), ux = toWorld(1, 0, 0), vz = toWorld(0, 0, 1);
    L.o[0] = o.x; L.o[1] = o.z; L.o[2] = y + gF.o.y; L.o[3] = y + ch + gF.o.y;
    L.u[0] = ux.x - o.x; L.u[1] = ux.z - o.z; L.u[2] = vz.x - o.x; L.u[3] = vz.z - o.z;
    for (int r = 0; r < 5; r++) { L.box[r][0] = HROOMS[r].x0; L.box[r][1] = HROOMS[r].z0; L.box[r][2] = HROOMS[r].x1; L.box[r][3] = HROOMS[r].z1; }
    L.box[5][0] = L.box[5][1] = 9000; L.box[5][2] = L.box[5][3] = 9001;
    auto add = [&](float lx, float ly, float lz, int room, Vector3 c, float k, float range) {
        if (L.n >= 16 || k <= 0.01f) return;
        Vector3 w = toWorld(lx, ly, lz);
        float* p = L.lamp[L.n]; p[0] = w.x; p[1] = w.y; p[2] = w.z; p[3] = (float)room;
        float* q = L.col[L.n]; q[0] = c.x * k; q[1] = c.y * k; q[2] = c.z * k; q[3] = range;
        L.n++;
    };
    const float day = 1.0f - std::clamp(night * 1.25f, 0.0f, 1.0f);
    const Vector3 warm = {1.0f, 0.82f, 0.58f}, sky = {0.92f, 0.97f, 1.06f};
    const bool hs = houseNow();
    if (hs) {                                           // шаг 5.55: дом - свет из своих окон и от камина
        for (const HouseWin& w : gHL.wins) {
            const HRoom& R = gHL.rooms[w.room];
            const float c = (w.a + w.b) * 0.5f, k = (w.b - w.a) * 2.4f * day;
            if (w.side == 0) add(c, y + 1.5f, R.z0 + 0.15f, w.room, sky, k, 7.5f);
            else if (w.side == 1) add(c, y + 1.5f, R.z1 - 0.15f, w.room, sky, k, 7.5f);
            else if (w.side == 2) add(R.x0 + 0.15f, y + 1.5f, c, w.room, sky, k, 7.5f);
            else add(R.x1 - 0.15f, y + 1.5f, c, w.room, sky, k, 7.5f);
        }
        if (gHL.fire) {
            const HRoom& R = gHL.rooms[1];
            const float fl = 1.5f + 0.35f * std::sin(timeSec * 9.0f) + 0.25f * std::sin(timeSec * 23.0f + 1.3f);
            if (gHL.fire == 1) add(gHL.fc, y + 0.45f, R.z1 - 0.75f, 1, {1.0f, 0.55f, 0.22f}, fl, 4.5f);
            else add(R.x1 - 0.75f, y + 0.45f, gHL.fc, 1, {1.0f, 0.55f, 0.22f}, fl, 4.5f);
        }
    }
    // площадка и лестница: по лампе на этаж рядом с игроком
    const int kf = std::clamp((int)std::lround((gFeet - Y1) / H) + 1, 1, gN);
    if (!hs) for (int k = std::max(1, kf - 1); k <= std::min(gN, kf + 1); k++) add(0, floorY(k) + 2.3f, ZL + 0.9f, -1, {1.0f, 0.93f, 0.80f}, 3.4f, 9.0f);
    if (!hs) add(0, 2.2f, 0.9f, -1, {1.0f, 0.93f, 0.80f}, 2.6f, 7.0f);
    if (std::fabs(gFeet - y) > 3.3f) return;
    // окна: кухня и спальня на фасаде, комната - если её окно выходит наружу
    if (!hs) add(AX + 3.0f, y + 1.5f, 0.45f, 2, sky, 4.6f * day, 6.5f);
    if (!hs) add(AX + 5.95f, y + 1.5f, 0.45f, 4, sky, 4.6f * day, 6.5f);
    if (!hs && gRoomWindow) add(AX + 4.2f, y + 1.5f, 5.85f, 1, sky, 5.2f * day, 8.0f);
    // плафоны: вечером горят в полную силу, днём почти не заметны
    Home& Hm = homeOf(gCur);
    const float lampK = 0.55f + 2.6f * (1.0f - day);
    for (int r = 0; r < 5; r++) {
        const float boost = r == 0 || r == 3 || (r == 1 && !gRoomWindow) ? 1.9f : 0.0f;      // без окна свет горит и днём
        if (hs && L.n >= 13) break;                     // место под лампы хозяев
        if ((Hm.sw >> r) & 1) continue;                 // шаг 5.60: выключателем
        add((HROOMS[r].x0 + HROOMS[r].x1) * 0.5f, y + ch - 0.25f, (HROOMS[r].z0 + HROOMS[r].z1) * 0.5f, r, warm, std::max(lampK, boost), 6.0f);
    }
    // лампы игрока
    for (const HItem& it : Hm.items) {
        const std::string& id = gShop->defs[it.def].id;
        if (Hm.tv == it.id && hAction(gShop->defs[it.def]) == 2) {      // шаг 5.60: включённый телевизор мерцает голубым
            int room = 1;
            for (int r = 0; r < 5; r++) if (it.x > HROOMS[r].x0 - 0.05f && it.x < HROOMS[r].x1 + 0.05f && it.z > HROOMS[r].z0 - 0.05f && it.z < HROOMS[r].z1 + 0.05f) room = r;
            const float fl = 1.5f + 0.45f * std::sin(timeSec * 2.3f) + 0.30f * std::sin(timeSec * 7.1f + 0.7f) + 0.2f * std::sin(timeSec * 13.0f);
            add(it.x + std::sin(it.ang) * 0.35f, y + it.y + 0.3f, it.z + std::cos(it.ang) * 0.35f, room, {0.55f, 0.72f, 1.0f}, fl, 4.2f);
            continue;
        }
        if (hIsOff(Hm, it.id)) continue;
        float hy = -1, k = 0, range = 4;
        if (id == "lamp_floor") { hy = 1.45f; k = 2.6f; range = 4.5f; }
        else if (id == "lamp_table") { hy = 0.38f; k = 1.7f; range = 3.0f; }
        else if (id == "sconce") { hy = 0.1f; k = 1.8f; range = 3.2f; }
        else if (id == "chandelier" || id == "lantern_chandelier") { hy = -0.35f; k = 3.2f; range = 6.0f; }
        else if (id == "bath_mirror") { hy = 0.85f; k = 1.2f; range = 2.4f; }
        else if (id == "aquarium") { hy = 1.0f; k = 0.9f; range = 2.2f; }
        else continue;
        int room = 1;
        for (int r = 0; r < 5; r++) if (it.x > HROOMS[r].x0 - 0.05f && it.x < HROOMS[r].x1 + 0.05f && it.z > HROOMS[r].z0 - 0.05f && it.z < HROOMS[r].z1 + 0.05f) room = r;
        const Vector3 c = id == "aquarium" ? Vector3{0.55f, 0.9f, 1.0f} : id == "bath_mirror" ? Vector3{1.0f, 0.98f, 0.92f} : warm;
        float lx = it.x, lz = it.z;
        if (id == "sconce" || id == "bath_mirror") { lx += std::sin(it.ang) * 0.25f; lz += std::cos(it.ang) * 0.25f; }
        add(lx, y + it.y + hy, lz, room, c, k * (id == "aquarium" ? 1.0f : 0.45f + 0.55f * (1.0f - day)), range);
    }
}

bool homeDebug(const std::string& cmd, Vector3& player, float& yaw) {
    // отладка и снимки: "cat N" - открыть каталог на разделе N; "room N" - встать в комнату; "ghost id" - держать предмет
    if (gCur < 0 || !gShop) return false;
    Home& H = homeOf(gCur);
    if (cmd.rfind("cat", 0) == 0) {
        int c = 0, sc = 0; sscanf(cmd.c_str() + 3, "%d %d", &c, &sc);
        hMode = 1; hCat = std::clamp(c, 0, (int)hCats.size() - 1); hCatList(); hScroll = std::max(0, sc);
        return true;
    }
    if (cmd.rfind("own", 0) == 0) { H.owned = true; if (houseNow()) homes::grant(gCur - HB); return true; }
    if (cmd == "few") { if (H.items.size() > 4) H.items.resize(H.items.size() / 3); return true; }      // шаг 5.57: оставить треть мебели (проверка обмена по сети)
    if (cmd == "place") { hAutoPlace = true; return true; }
    if (cmd == "tvcam") {                              // шаг 5.60: встать перед первым телевизором лицом к экрану
        for (const HItem& it : H.items) if (hAction(gShop->defs[it.def]) == 2) {
            gFeet = floorY(gOpenFloor);
            const float s = std::sin(it.ang), c = std::cos(it.ang);
            player = toWorld(it.x + s * 1.9f, gFeet + EYE, it.z + c * 1.9f);
            Vector3 p2 = toWorld(it.x, gFeet + EYE, it.z);
            yaw = std::atan2(p2.x - player.x, -(p2.z - player.z));
            return true;
        }
        return true;
    }
    if (cmd.rfind("tv", 0) == 0 || cmd.rfind("dark", 0) == 0) {      // шаг 5.60: для снимков - включить телевизор; выключить верхний свет и лампы
        const bool tv = cmd[0] == 't';
        for (const HItem& it : H.items) { const int a = hAction(gShop->defs[it.def]); if (tv && a == 2) H.tv = it.id; if (!tv && a == 4 && !hIsOff(H, it.id)) H.off.push_back(it.id); }
        if (!tv) H.sw = 31;
        return true;
    }
    if (cmd == "party" || cmd == "guests") return guestsDebug(cmd, H);      // шаг 5.63
    if (cmd == "chores") {                             // шаг 5.60: проверка бытовых действий
        H.owned = true; H.sw = 0; H.tv = 0; H.off.clear(); gFeet = floorY(gOpenFloor);
        RoomLights L0, L1; roomLights(L0, 1.0f, 0.0f);
        int n[5] = {0, 0, 0, 0, 0}; const HItem* first[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
        for (const HItem& it : H.items) { const int a = hAction(gShop->defs[it.def]); if (a) { n[a]++; if (!first[a]) first[a] = &it; } }
        const long long m0 = gShop->money = 5000; const float c0 = gShop->clockMin = 18 * 60;
        bool ok = true; std::string why;
        if (first[1]) { const HItem a = *first[1]; hDo(H, a, 1); if (gShop->money != m0 - COOK_PRICE || std::fabs(gShop->clockMin - c0 - COOK_MIN) > 0.01f) { ok = false; why += " cook"; } } else { ok = false; why += " no-stove"; }
        const float c1 = gShop->clockMin;
        if (first[3]) { const HItem a = *first[3]; hDo(H, a, 3); if (std::fabs(gShop->clockMin - c1 - SHOWER_MIN) > 0.01f) { ok = false; why += " shower"; } } else { ok = false; why += " no-bath"; }
        int lit0 = L0.n, litSw = 0, litTv = 0, litLamp = 0;
        hSwitch(H, 1); roomLights(L1, 1.0f, 0.0f); litSw = L1.n; if (litSw != lit0 - 1) { ok = false; why += " switch"; }
        if (first[2]) { const HItem a = *first[2]; hDo(H, a, 2); roomLights(L1, 1.0f, 0.0f); litTv = L1.n; if (litTv != litSw + 1 || H.tv != a.id) { ok = false; why += " tv"; } } else litTv = litSw;
        if (first[4]) { const HItem a = *first[4]; hDo(H, a, 4); roomLights(L1, 1.0f, 0.0f); litLamp = L1.n; if (litLamp != litTv - 1) { ok = false; why += " lamp"; } }
        gShop->money = 10; if (first[1]) { const HItem a = *first[1]; hDo(H, a, 1); if (gShop->money != 10) { ok = false; why += " poor"; } }
        const unsigned sw = H.sw; const int tv = H.tv; const size_t off = H.off.size();
        homeSave(); H.sw = 0; H.tv = 0; H.off.clear(); const int cur = gCur; homeLoad(); gCur = cur;
        Home& H2 = homeOf(gCur);
        if (H2.sw != sw || H2.tv != tv || H2.off.size() != off) { ok = false; why += " save"; }
        printf("CHORETEST stove=%d tv=%d bath=%d lamps=%d lights=%d switch=%d tv_on=%d lamp_off=%d saved=%u/%d/%d%s %s\n", n[1], n[2], n[3], n[4], lit0, litSw, litTv, litLamp, H2.sw, H2.tv, (int)H2.off.size(), why.c_str(), ok ? "PASS" : "FAIL");
        fflush(stdout);
        return ok;
    }
    if (cmd.rfind("ghost ", 0) == 0) {
        int df = hDef(cmd.c_str() + 6);
        if (df < 0) return false;
        hGhost = HItem(); hGhost.def = df; hGhost.id = H.nextId; hGhostNew = true; hRot = 0; hMode = 2;
        return true;
    }
    if (cmd.rfind("at ", 0) == 0) {                   // шаг 5.43: "at x z yawDeg" - встать в точку квартиры (для снимков)
        float x = 3, z = 4, a = 0, up = 0; sscanf(cmd.c_str() + 3, "%f %f %f %f", &x, &z, &a, &up);
        gFeet = floorY(gOpenFloor) + up;             // шаг 5.62: четвёртое число - высота пола над первым этажом (лестница, второй этаж, подвал)
        player = toWorld(flatX0() + x, gFeet + EYE, z);
        const float lr = a * DEG2RAD;                 // 0 - смотреть вглубь дома (+z), 90 - вправо (+x)
        Vector3 p2 = toWorld(flatX0() + x + std::sin(lr), gFeet + EYE, z + std::cos(lr));
        yaw = std::atan2(p2.x - player.x, -(p2.z - player.z));
        return true;
    }
    return false;
}

namespace {

void homeDraw(int SW, int SH, bool touch) {
    if (gCur < 0 || !gShop) return;
    const float k = std::clamp(SH / 720.0f, 0.8f, 1.7f);
    auto button = [&](Rectangle r, const char* t, Color bg, float fs = 15.0f) {
        if (r.width <= 0) return;
        ui::face(r, bg);
        uiTextC(t, r.x + r.width * 0.5f, r.y + r.height * 0.5f, fs * k, WHITE, true);
        hUi.push_back(r);
    };
    const Color dark = {12, 16, 24, 205};
    auto hintLine = [&](const std::string& s, float y) {
        if (s.empty()) return;
        Vector2 ms = uiMeasure(s.c_str(), 15 * k, true);
        DrawRectangleRounded({SW * 0.5f - ms.x * 0.5f - 14 * k, y, ms.x + 28 * k, 32 * k}, 0.4f, 6, dark);
        uiTextC(s.c_str(), SW * 0.5f, y + 16 * k, 15 * k, WHITE, true);
    };
    auto hm = gHomes.find(gCur);
    if (hm == gHomes.end()) return;
    const Home& H = hm->second;
    if (!H.owned) {
        if (hBtn[0].width > 0) button(hBtn[0], hHintText.c_str(), hBuyT > 0 ? Color{40, 120, 70, 230} : dark);
        return;
    }
    if (hCatBtn.width > 0 && hMode == 0) button(hCatBtn, touch ? "Мебель" : "B — мебель", {10, 14, 20, 150}, 13.0f);
    if (hLightBtn.width > 0 && hMode == 0) button(hLightBtn, touch ? "Свет" : "K — свет", {10, 14, 20, 150}, 13.0f);
    if (hGuestBtn.width > 0 && hMode == 0) button(hGuestBtn, guestsHere() ? (touch ? "Проводить" : "G — проводить") : (touch ? "Гости" : "G — гости"), guestsHere() ? Color{40, 110, 70, 190} : Color{10, 14, 20, 150}, 13.0f);
    if (hMode == 0 && hAim) {
        if (touch) {
            hintLine(hHintText, SH * 0.70f - 40 * k);
            button(hBtn[0], "Переставить", dark);
            for (const HItem& it : H.items) if (it.id == hAim) button(hBtn[1], TextFormat("Продать %s ₽", fmtMoney(gShop->defs[it.def].price / 2)), dark, 14.0f);
            if (hBtn[2].width > 0) button(hBtn[2], hActLabel.c_str(), dark);
        } else hintLine(hHintText, SH * 0.70f);
        DrawCircleLines(SW / 2, SH / 2, 5 * k, {255, 255, 255, 200});
    }
    if (hMode == 2) {
        const ItemDef& d = gShop->defs[hGhost.def];
        std::string t = d.name + (hGhostNew ? TextFormat("  ·  %s ₽", fmtMoney(d.price)) : "");
        hintLine(t, SH * 0.76f - 78 * k);
        if (!hHintText.empty()) {
            Vector2 ms = uiMeasure(hHintText.c_str(), 14 * k, true);
            DrawRectangleRounded({SW * 0.5f - ms.x * 0.5f - 12 * k, SH * 0.76f - 40 * k, ms.x + 24 * k, 30 * k}, 0.4f, 6, {120, 30, 26, 220});
            uiTextC(hHintText.c_str(), SW * 0.5f, SH * 0.76f - 25 * k, 14 * k, WHITE, true);
        }
        button(hBtn[0], touch ? "Поставить" : "ЛКМ / E — поставить", hGhostOk ? Color{36, 120, 66, 230} : Color{70, 74, 82, 220}, 13.0f);
        button(hBtn[1], d.kind == 2 ? "—" : touch ? "Повернуть" : "R, колесо — поворот", dark, 13.0f);
        button(hBtn[2], touch ? "Отмена" : "ПКМ / Esc — отмена", dark, 13.0f);
        DrawCircleLines(SW / 2, SH / 2, 5 * k, {255, 255, 255, 200});
    }
    if (hMode != 1) return;
    HLay L = hLayout(SW, SH);
    DrawRectangle(0, 0, SW, SH, {0, 0, 0, 110});
    ui::pill(L.panel, {20, 24, 32, 246});
    DrawRectangleRoundedLines(L.panel, 0.03f, 8, {255, 255, 255, 50});
    uiText("Обстановка квартиры", L.panel.x + 14 * k, L.panel.y + 11 * k, 19 * k, WHITE, true, false);
    {
        std::string m = TextFormat("Денег: %s ₽", fmtMoney(gShop->money));
        Vector2 ms = uiMeasure(m.c_str(), 15 * k, true);
        uiText(m.c_str(), L.close.x - ms.x - 16 * k, L.panel.y + 14 * k, 15 * k, {150, 230, 160, 255}, true, false);
    }
    DrawRectangleRounded(L.close, 0.3f, 6, {70, 40, 40, 255});
    uiTextC("×", L.close.x + L.close.width * 0.5f, L.close.y + L.close.height * 0.5f, 20 * k, WHITE, true);
    Vector2 mp = plat::pos();
    for (int i = 0; i < (int)hCats.size(); i++) {
        Rectangle q = hCatRect(L, i);
        std::string nm = hCats[i] == -2 ? "Двор дома" : hCats[i] < 0 ? "Отделка: стены и пол" : gShop->cats[hCats[i]];
        if (nm.rfind("Дом: ", 0) == 0) nm = nm.substr(strlen("Дом: "));
        else if (hCats[i] >= 0) nm = nm == "Мебель" ? "Ещё мебель" : nm == "Техника" ? "Ещё техника" : nm == "Декор" ? "Ещё декор" : nm;
        if (!nm.empty()) { // первая буква раздела - заглавная (кириллица в UTF-8: два байта)
            unsigned char a = (unsigned char)nm[0], b = nm.size() > 1 ? (unsigned char)nm[1] : 0;
            if (a == 0xD0 && b >= 0xB0 && b <= 0xBF) nm[1] = (char)(b - 0x20);
            else if (a == 0xD1 && b >= 0x80 && b <= 0x8F) { nm[0] = (char)0xD0; nm[1] = (char)(b + 0x20); }
        }
        bool act = i == hCat, hot = CheckCollisionPointRec(mp, q);
        DrawRectangleRounded(q, 0.25f, 6, act ? Color{46, 125, 70, 255} : hot ? Color{58, 67, 83, 255} : Color{34, 40, 52, 255});
        uiText(nm.c_str(), q.x + 10 * k, q.y + 8 * k, 14 * k, WHITE, act, false);
    }
    const bool yard = hCats[std::clamp(hCat, 0, (int)hCats.size() - 1)] == -2;
    bool fin = hCats[std::clamp(hCat, 0, (int)hCats.size() - 1)] == -1;
    int total = yard ? (houseNow() ? homes::yardOptions() : 0) : fin ? hFinishCount() : (int)hList.size();
    if (yard) uiText(!houseNow() ? "Двор есть только у частного дома" : homes::yardCan(gCur - HB, 0) ? "Ставится само перед домом; забор можно сменить" : "Перед этим домом нет места для двора: рядом улица",
                     L.list.x + 40 * k, L.panel.y + 24 * k, 13 * k, {200, 206, 216, 255}, false, false);
    if (fin) uiText(TextFormat("Комната, где вы стоите: %s", HROOMS[hRoomNow].name), L.list.x, L.panel.y + 24 * k, 13 * k, {200, 206, 216, 255}, false, false);
    for (int rr = 0; rr < L.rows && rr + hScroll < total; rr++) {
        int idx = rr + hScroll;
        Rectangle q = hRowRect(L, rr), bq = hBuyRect(L, rr);
        DrawRectangleRounded(q, 0.12f, 6, CheckCollisionPointRec(mp, q) ? Color{44, 52, 66, 255} : Color{32, 38, 50, 255});
        Rectangle tr = {q.x + 4 * k, q.y + 3 * k, q.height - 6 * k, q.height - 6 * k};
        std::string name, sub; int price = 0; bool have = false, noroom = false;
        if (yard) {
            static const Color YC[7] = {{236, 232, 222, 255}, {70, 74, 82, 255}, {40, 42, 48, 255}, {226, 96, 150, 255}, {150, 110, 76, 255}, {230, 110, 40, 255}, {150, 148, 142, 255}};
            DrawRectangleRounded(tr, 0.14f, 6, {88, 148, 78, 255});
            DrawRectangleRounded({tr.x + tr.width * 0.2f, tr.y + tr.height * 0.3f, tr.width * 0.6f, tr.height * 0.4f}, 0.2f, 4, YC[idx % 7]);
            name = homes::yardName(idx); sub = homes::yardSub(idx); price = homes::yardPrice(idx);
            have = homes::yardHas(gCur - HB, idx); noroom = !homes::yardCan(gCur - HB, idx);
        } else if (fin) {
            bool wall = idx < NPAPER;
            int v = wall ? idx : idx - NPAPER;
            Color c = wall ? HPAPERS[v].c : HFLOORS[v].c;
            if (!wall) { static const Color FC[] = {{176, 132, 88, 255}, {190, 150, 100, 255}, {214, 208, 196, 255}, {186, 204, 214, 255}, {196, 192, 184, 255}, {232, 230, 226, 255}, {110, 84, 62, 255}}; c = FC[v % 7]; }
            DrawRectangleRounded(tr, 0.14f, 6, c);
            if (wall && HPAPERS[v].pattern) for (int s = 1; s < 4; s++) DrawRectangle((int)(tr.x + tr.width * s / 4.0f - 1), (int)tr.y + 3, 2, (int)tr.height - 6, Fade(BLACK, 0.12f));
            name = wall ? HPAPERS[v].name : HFLOORS[v].name;
            sub = wall ? "стены этой комнаты" : "пол этой комнаты";
            price = wall ? HPAPERS[v].price : HFLOORS[v].price;
            have = (wall ? H.paper[hRoomNow] : H.floor[hRoomNow]) == v;
        } else {
            const ItemDef& d = gShop->defs[hList[idx]];
            DrawRectangleRounded(tr, 0.14f, 6, {226, 229, 234, 255});
            Texture2D t = mdl::thumb(hModel(hList[idx]));
            if (t.id) DrawTexturePro(t, {0, 0, (float)t.width, -(float)t.height}, {tr.x + 2, tr.y + 2, tr.width - 4, tr.height - 4}, {0, 0}, 0, WHITE);
            name = d.name;
            sub = TextFormat("%.2f × %.2f × %.2f м · %s", d.w, d.d, d.h, hKindNote(d.kind));
            price = d.price;
        }
        float tx = tr.x + tr.width + 10 * k;
        uiText(name.c_str(), tx, q.y + 8 * k, 15 * k, WHITE, true, false);
        uiText(sub.c_str(), tx, q.y + 30 * k, 12.5f * k, {170, 178, 190, 255}, false, false);
        bool can = gShop->money >= price && !have && !noroom;
        DrawRectangleRounded(bq, 0.3f, 6, have ? Color{50, 56, 66, 255} : can ? Color{40, 120, 70, 255} : Color{96, 60, 56, 255});
        uiTextC(have ? "выбрано" : noroom ? "нет места" : TextFormat("%s ₽", fmtMoney(price)), bq.x + bq.width * 0.5f, bq.y + bq.height * 0.5f, 14 * k, WHITE, true);
    }
    if (total > L.rows) {
        DrawRectangleRounded(L.up, 0.3f, 6, {44, 52, 66, 255}); uiTextC("▲", L.up.x + L.up.width * 0.5f, L.up.y + L.up.height * 0.5f, 14 * k, WHITE, true);
        DrawRectangleRounded(L.dn, 0.3f, 6, {44, 52, 66, 255}); uiTextC("▼", L.dn.x + L.dn.width * 0.5f, L.dn.y + L.dn.height * 0.5f, 14 * k, WHITE, true);
        float tr0 = L.up.y + L.up.height + 4, trh = L.dn.y - 4 - tr0, fh = trh * L.rows / total;
        DrawRectangleRounded({L.up.x + 11 * k, tr0 + (trh - fh) * hScroll / std::max(1, total - L.rows), 8 * k, fh}, 0.5f, 4, {120, 130, 146, 255});
    }
    uiText(touch ? "Выберите предмет, наведите прицел на место и нажмите «Поставить»" : "Нажмите на цену, затем наведите прицел на место: ЛКМ — поставить, R и колесо — поворот, ПКМ — отмена",
           L.panel.x + 14 * k, L.panel.y + L.panel.height - 28 * k, 12.5f * k, {170, 178, 190, 255}, false, false);
}

}  // namespace
