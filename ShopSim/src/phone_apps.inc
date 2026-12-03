// ShopSim - шаг 5.16: телефон с приложениями. Главный экран, «Авто» (объявления о машинах со стоянок района),
// «Недвижимость» (квартиры и торговые помещения с адресом и снимком). Включается внутрь jobs.cpp.

int gApp = 0;                 // 0 главный экран, 1 подработка, 2 авто, 3 недвижимость
int gTab = 0, gSel = -1;      // вкладка приложения и открытая карточка
float gAScroll = 0, gConfirm = 0;
bool gMarkOn = false; Spot gMark{0, 0}; std::string gMarkName;

struct CarAd { traffic::SaleCar c; std::string addr; long long price = 0; int year = 0, km = 0; };
std::vector<CarAd> gAds; int gAdsKey = -1;
struct Estate { int kind = 0, id = -1; std::string title, addr, sub; long long price = 0; int rent = 0; Vector3 eye{0, 0, 0}, at{0, 0, 0}; Spot at2{0, 0}; };
std::vector<Estate> gEst; bool gEstReady = false;
std::map<int, RenderTexture2D> gPhotos;
int gPhotoWant = -1;          // ключ снимка, который нужен экрану
struct Shot { Vector3 eye, at; int type; float x, z, yaw; };
std::map<int, Shot> gCarShots; // снимки машин: ключ 200000 + номер места на стоянке

unsigned aHash(unsigned a) { a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16; return a; }

std::string addrAt(Spot s) {
    const Road* r = gCity ? gCity->nearestNamedRoad(s.x, s.z, 220.0f) : nullptr;
    unsigned h = aHash((unsigned)(int)(s.x * 0.05f) * 7919u + (unsigned)(int)(s.z * 0.05f) * 104729u);
    return r ? TextFormat("%s, %d", r->name.c_str(), 2 + (int)(h % 90u)) : std::string("двор без адреса");
}

void makeAds(int day) {
    int key = day / 3;                                   // объявления обновляются раз в три дня
    if (key == gAdsKey && !gAds.empty()) return;
    gAdsKey = key; gAds.clear();
    std::vector<traffic::SaleCar> all;
    traffic::saleCars(all);
    std::sort(all.begin(), all.end(), [&](const traffic::SaleCar& a, const traffic::SaleCar& b) {
        return aHash((unsigned)a.parked * 31u + (unsigned)key * 977u) < aHash((unsigned)b.parked * 31u + (unsigned)key * 977u); });
    std::map<std::string, int> per;
    for (const traffic::SaleCar& c : all) {
        if (gAds.size() >= 14) break;
        if (!gCity->inPlay(c.x, c.z, 20.0f)) continue;
        std::string base = c.model.substr(0, c.model.find('@'));
        if (per[base]++ >= 2) continue;
        CarAd a; a.c = c; a.addr = addrAt({c.x, c.z}); a.price = own::price(c); a.year = own::year(c); a.km = own::mileage(c);
        gAds.push_back(a);
    }
    std::sort(gAds.begin(), gAds.end(), [](const CarAd& a, const CarAd& b) { return a.price < b.price; });
}

void makeEstate(Shop& shop) {
    if (gEstReady) return;
    gEstReady = true; gEst.clear();
    auto camFor = [&](Estate& e, float ox, float oz, float nx, float nz, float back, float side, float eyeY, float atY) {
        float tx = -nz, tz = nx;
        for (float d = back; d >= 5.0f; d -= 3.0f) {
            e.eye = {ox + nx * d + tx * side, eyeY, oz + nz * d + tz * side};
            if (!gCity->insideBuilding(e.eye.x, e.eye.z)) break;
            side *= 0.6f;
        }
        e.at = {ox - nx * 1.5f, atY, oz - nz * 1.5f};
        e.at2 = {ox, oz};
    };
    std::vector<hall::FlatOffer> fl;
    hall::flatOffers(fl);
    std::sort(fl.begin(), fl.end(), [](const hall::FlatOffer& a, const hall::FlatOffer& b) { return aHash((unsigned)a.ent * 131u + 5u) < aHash((unsigned)b.ent * 131u + 5u); });
    int nFlat = 0;
    for (const hall::FlatOffer& f : fl) {
        if (!f.owned && (nFlat >= 12 || !gCity->inPlay(f.ox, f.oz, 30.0f))) continue;
        if (!f.owned) nFlat++;
        Estate e; e.kind = 0; e.id = f.ent; e.price = f.price;
        e.title = TextFormat("2-комн. квартира, %d/%d эт.", f.floor, f.levels);
        e.addr = TextFormat("%s, кв. %d", addrAt({f.ox, f.oz}).c_str(), f.apt);
        e.sub = TextFormat("48 м² · %s · с мебелью", f.lift ? "лифт" : "без лифта");
        camFor(e, f.ox, f.oz, f.nx, f.nz, 24.0f, 9.0f, 6.5f, std::min(f.levels * 1.45f, 9.0f));
        gEst.push_back(e);
    }
    for (size_t i = 0; i < gCity->premises.size(); i++) {
        const Premise& p = gCity->premises[i];
        Estate e; e.kind = 1; e.id = (int)i; e.price = p.price; e.rent = p.rent;
        e.title = p.title.empty() ? std::string("Помещение") : p.title;
        e.addr = p.addr.empty() ? addrAt({p.door.x, p.door.z}) : p.addr;
        e.sub = TextFormat("%.0f м² · потолок %.1f м · проходимость %d", p.area, p.ceil, p.traffic);
        bool small = p.type == "kiosk" || p.type == "pavilion";
        camFor(e, p.door.x, p.door.z, p.n.x, p.n.z, small ? 9.0f : 17.0f, small ? 3.5f : 7.0f, small ? 2.6f : 4.6f, small ? 1.5f : 2.6f);
        gEst.push_back(e);
    }
    // шаг 5.28: виллы на островах (kind 2) - снимок со стороны террасы
    for (int k = 0; k < isl::NVILLA; k++) {
        const isl::Villa& h = isl::layout().villas[k];
        float fx = std::cos(h.ang), fz = std::sin(h.ang), x = isl::IX + h.u, z = isl::IZ + h.v;
        Estate e; e.kind = 2; e.id = k; e.price = h.price;
        e.title = TextFormat("Вилла «%s» у моря", h.name);
        e.addr = k == 4 ? "остров Исла-Перла" : "остров Исла-Дорада, набережная";
        e.sub = TextFormat("%.0f м² · терраса на крыше · бассейн · с мебелью", 4 * h.hw * h.hd);
        e.eye = {x + fx * (h.hd + 17.0f) - fz * 9.0f, 4.2f, z + fz * (h.hd + 17.0f) + fx * 9.0f};
        e.at = {x, 2.6f, z}; e.at2 = {x, z};
        gEst.push_back(e);
    }
    // шаг 5.54: частные дома на всех картах (kind 3)
    for (int k = 0; k < homes::count(); k++) {
        const homes::Home& h = homes::get(k);
        Estate e; e.kind = 3; e.id = k; e.price = h.price;
        e.title = h.title; e.addr = h.addr; e.sub = h.sub;
        const float side = 7.0f;
        e.eye = {h.x + h.nx * 19.0f - h.nz * side, h.y + 5.5f, h.z + h.nz * 19.0f + h.nx * side};
        e.at = {h.cx, h.y + 3.0f, h.cz}; e.at2 = {h.x, h.z};
        gEst.push_back(e);
    }
    (void)shop;
}

static int estKey(const Estate& e) { return e.kind == 3 ? 400000 + e.id : e.kind == 2 ? 300000 + e.id : e.kind * 100000 + e.id; }
bool estMine(Shop& shop, const Estate& e) { return e.kind == 3 ? homes::owned(e.id) : e.kind == 2 ? isl::owned(e.id) : e.kind == 0 ? hall::homeEntrance() == e.id || !hall::entranceNote(e.id).empty() : shop.lots[e.id].state != 0; }

// ---- вызывается из main до рисования кадра: какой снимок сделать и куда его положить
bool photoWant(Vector3& eye, Vector3& at, int& key) {
    if (!gOpen || gPhotoWant < 0 || gPhotos.count(gPhotoWant)) return false;
    if (gPhotoWant >= 200000) {
        auto it = gCarShots.find(gPhotoWant);
        if (it == gCarShots.end()) { gPhotoWant = -1; return false; }
        eye = it->second.eye; at = it->second.at; key = gPhotoWant;
        return true;
    }
    for (const Estate& e : gEst) if (estKey(e) == gPhotoWant) { eye = e.eye; at = e.at; key = gPhotoWant; return true; }
    return false;
}
void photoSet(int key, RenderTexture2D rt) { gPhotos[key] = rt; gPhotoWant = -1; }
// машина для снимка может стоять далеко от игрока, а дальние стоянки не рисуются: на этот кадр ставим её сами
void photoPrep() {
    if (!gOpen || gPhotoWant < 200000 || gPhotos.count(gPhotoWant)) return;
    auto it = gCarShots.find(gPhotoWant);
    if (it != gCarShots.end() && std::hypot(it->second.x - gPlayer.x, it->second.z - gPlayer.z) > 60.0f)
        traffic::ownSubmit(it->second.type, it->second.x, it->second.z, it->second.yaw, 0.0f, false);
}
void textC(const char* t, float cx, float cy, float fs, Color c, bool bold) {      // по центру, без тени (для тёмного текста на светлом)
    Vector2 m = uiMeasure(t, fs, bold);
    uiText(t, cx - m.x * 0.5f, cy - m.y * 0.5f, fs, c, bold, false);
}
void setApp(int app) { gApp = std::clamp(app % 10, 0, 7); gTab = app / 10 % 10; gSel = app >= 100 ? app / 100 - 1 : -1; gAScroll = 0; gConfirm = 0; }

// ---------------- шаг 5.57: приложение «Сеть» - перевод денег другому игроку, имя и внешность
NetState gNetS;
unsigned gPaySel = 0; long long gPayAmt = 0;
bool gNickEdit = false; int gKbLang = 0; bool gKbUp = true;
void popUtf8s(std::string& s) { while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back(); if (!s.empty()) s.pop_back(); }
const char* partRu(const char* nm) {
    struct T { const char* en; const char* ru; };
    static const T TT[] = {{"Casual_Hoodie", "худи"}, {"Casual_2", "повседневный 2"}, {"Casual", "повседневный"}, {"Suit", "костюм"}, {"Formal", "деловой"},
                           {"Worker", "рабочий"}, {"Punk", "панк"}, {"Farmer", "фермер"}};
    for (const T& t : TT) if (strstr(nm, t.en)) return t.ru;
    return nm;
}
void drawNetApp(Shop& shop, const In& in, Rectangle sc, float k, float y) {
    (void)in;
    const Color ink = {30, 34, 44, 255}, dim = {96, 104, 120, 255}, head = {92, 84, 176, 255};
    NetState& N = gNetS;
    DrawRectangleRec({sc.x, y, sc.width, 40 * k}, head);
    Rectangle bk = {sc.x + 6 * k, y + 6 * k, 28 * k, 28 * k};
    DrawRectangleRounded(bk, 0.3f, 6, {255, 255, 255, 40});
    uiTextC("←", bk.x + bk.width * 0.5f, bk.y + bk.height * 0.5f, 18 * k, WHITE, true);
    uiText("Сеть", sc.x + 42 * k, y + 9 * k, 18 * k, WHITE, true, false);
    if (plat::pressedIn(bk)) { if (gNickEdit) gNickEdit = false; else gApp = 0; N.preview = false; return; }
    y += 40 * k;
    const char* TABS[] = {"Перевод", "Профиль"};
    for (int i = 0; i < 2; i++) {
        Rectangle r = {sc.x + sc.width * 0.5f * i, y, sc.width * 0.5f, 30 * k};
        DrawRectangleRec(r, gTab == i ? Color{255, 255, 255, 255} : Color{222, 226, 234, 255});
        if (gTab == i) DrawRectangleRec({r.x, r.y + r.height - 3 * k, r.width, 3 * k}, head);
        uiTextC(TABS[i], r.x + r.width * 0.5f, r.y + r.height * 0.5f, 13 * k, gTab == i ? ink : dim, gTab == i);
        if (plat::pressedIn(r)) { gTab = i; gNickEdit = false; }
    }
    y += 36 * k;
    N.preview = gTab == 1;
    auto btn = [&](Rectangle r, const char* label, Color bg, float fs = 13.0f) {
        ui::face(r, bg);
        uiTextC(label, r.x + r.width * 0.5f, r.y + r.height * 0.5f, fs * k, WHITE, true);
        return plat::pressedIn(r);
    };
    const float x0 = sc.x + 12 * k, W = sc.width - 24 * k;
    if (gTab == 0) {
        if (!N.on) {
            uiText("Игра по сети выключена.", x0, y + 6 * k, 14 * k, ink, true, false);
            uiText("Включите её в настройках (Esc):", x0, y + 30 * k, 12.5f * k, dim, false, false);
            uiText("«Игра по сети (Wi-Fi)».", x0, y + 48 * k, 12.5f * k, dim, false, false);
            return;
        }
        uiText("Кому", x0, y, 12 * k, dim, false, false); y += 18 * k;
        if (N.peers.empty()) { uiText("Других игроков в сети пока нет", x0, y + 4 * k, 13 * k, ink, false, false); y += 30 * k; }
        bool selOk = false;
        for (size_t i = 0; i < N.peers.size() && i < 6; i++) {
            Rectangle r = {x0, y, W, 30 * k};
            const bool sel = N.peers[i].id == gPaySel; selOk = selOk || sel;
            DrawRectangleRounded(r, 0.25f, 6, sel ? Color{92, 84, 176, 255} : Color{255, 255, 255, 255});
            uiText(N.peers[i].name.c_str(), r.x + 12 * k, r.y + 7 * k, 14 * k, sel ? WHITE : ink, true, false);
            if (plat::pressedIn(r)) gPaySel = N.peers[i].id;
            y += 34 * k;
        }
        if (!selOk) { gPaySel = N.peers.size() == 1 ? N.peers[0].id : 0; selOk = gPaySel != 0; }
        y += 6 * k;
        uiText("Сумма", x0, y, 12 * k, dim, false, false); y += 18 * k;
        DrawRectangleRounded({x0, y, W, 44 * k}, 0.2f, 6, WHITE);
        uiTextC(TextFormat("%s ₽", fmtMoney(gPayAmt)), x0 + W * 0.5f, y + 22 * k, 22 * k, gPayAmt > shop.money ? Color{190, 60, 50, 255} : ink, true);
        y += 52 * k;
        const long long ADD[3] = {1000, 10000, 100000}; const char* ADDN[3] = {"+1 000", "+10 000", "+100 000"};
        const float bw = (W - 12 * k) / 3.0f;
        for (int i = 0; i < 3; i++) if (btn({x0 + (bw + 6 * k) * i, y, bw, 32 * k}, ADDN[i], {70, 110, 170, 255}, 12.5f)) gPayAmt = std::min(shop.money, gPayAmt + ADD[i]);
        y += 38 * k;
        if (btn({x0, y, bw, 32 * k}, "Сброс", {120, 126, 140, 255}, 12.5f)) gPayAmt = 0;
        if (btn({x0 + bw + 6 * k, y, bw, 32 * k}, "Половина", {70, 110, 170, 255}, 12.5f)) gPayAmt = std::max(0LL, shop.money / 2);
        if (btn({x0 + (bw + 6 * k) * 2, y, bw, 32 * k}, "Всё", {70, 110, 170, 255}, 12.5f)) gPayAmt = std::max(0LL, shop.money);
        y += 44 * k;
        const bool can = selOk && gPayAmt > 0 && gPayAmt <= shop.money && N.payTo == 0;
        if (btn({x0, y, W, 40 * k}, "Перевести", can ? Color{40, 150, 108, 255} : Color{160, 166, 176, 255}, 15.0f)) {
            if (can) { N.payTo = gPaySel; N.payAmt = gPayAmt; gPayAmt = 0; }
            else shop.notify(!selOk ? "Выберите, кому перевести" : gPayAmt <= 0 ? "Укажите сумму" : "На счету столько нет", 3.0f);
        }
        y += 50 * k;
        if (!N.status.empty()) {
            std::string s = N.status; float fs = 12.0f * k;
            while (uiMeasure(s.c_str(), fs, false).x > W && fs > 8.5f * k) fs -= 0.5f * k;
            uiText(s.c_str(), x0, y, fs, ink, false, false);
        }
        uiText("Деньги списываются сразу; если получатель", x0, sc.y + sc.height - 44 * k, 10.5f * k, dim, false, false);
        uiText("не ответил за 5 секунд, они возвращаются.", x0, sc.y + sc.height - 30 * k, 10.5f * k, dim, false, false);
        return;
    }
    // ---- профиль: имя и внешность
    ppl::Avatar A = ppl::avUnpack(N.av, N.av2);
    const ppl::Avatar A0 = A;
    {
        Rectangle r = {x0, y, W, 32 * k};
        DrawRectangleRounded(r, 0.22f, 6, WHITE);
        if (gNickEdit) DrawRectangleRoundedLines(r, 0.22f, 6, head);
        const bool blink = gNickEdit && std::fmod(GetTime(), 1.0) < 0.5;
        uiText((N.nick + (blink ? "|" : "")).c_str(), r.x + 10 * k, r.y + 7 * k, 15 * k, ink, true, false);
        uiText(gNickEdit ? "готово" : "изменить", r.x + r.width - 62 * k, r.y + 9 * k, 11.5f * k, head, false, false);
        if (plat::pressedIn(r)) { gNickEdit = !gNickEdit; if (!gNickEdit && N.nick.empty()) N.nick = "Игрок"; N.dirty = true; }
        y += 38 * k;
    }
    if (gNickEdit) {                              // клавиатура на экране: работает и на телефоне, и не мешает клавишам игры
        static const char* RU[3] = {"ЙЦУКЕНГШЩЗХ", "ФЫВАПРОЛДЖЭ", "ЯЧСМИТЬБЮЁЪ"}, *RUL[3] = {"йцукенгшщзх", "фывапролджэ", "ячсмитьбюёъ"};
        static const char* EN[3] = {"QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"}, *ENL[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
        const char* DIG = "1234567890";
        auto addCh = [&](const std::string& ch) { if (N.nick.size() + ch.size() <= 22) { N.nick += ch; N.dirty = true; } };
        auto row = [&](const char* s, int cols) {
            const float cw = W / cols; int i = 0;
            for (const char* p = s; *p; i++) {
                int n = ((unsigned char)*p & 0xE0) == 0xC0 ? 2 : ((unsigned char)*p & 0xF0) == 0xE0 ? 3 : 1;
                std::string ch(p, (size_t)n); p += n;
                Rectangle r = {x0 + cw * i + 1 * k, y, cw - 2 * k, 32 * k};
                DrawRectangleRounded(r, 0.25f, 4, WHITE);
                uiTextC(ch.c_str(), r.x + r.width * 0.5f, r.y + r.height * 0.5f, 14 * k, ink, true);
                if (plat::pressedIn(r)) addCh(ch);
            }
            y += 36 * k;
        };
        row(DIG, 10);
        for (int i = 0; i < 3; i++) row(gKbLang == 0 ? (gKbUp ? RU[i] : RUL[i]) : (gKbUp ? EN[i] : ENL[i]), gKbLang == 0 ? 11 : 10);
        const float bw = (W - 18 * k) / 4.0f;
        if (btn({x0, y, bw, 32 * k}, gKbLang == 0 ? "ABC" : "АБВ", {70, 110, 170, 255}, 12.5f)) gKbLang ^= 1;
        if (btn({x0 + (bw + 6 * k), y, bw, 32 * k}, gKbUp ? "а" : "А", {70, 110, 170, 255}, 12.5f)) gKbUp = !gKbUp;
        if (btn({x0 + (bw + 6 * k) * 2, y, bw, 32 * k}, "пробел", {120, 126, 140, 255}, 11.5f)) { if (!N.nick.empty() && N.nick.back() != ' ') addCh(" "); }
        if (btn({x0 + (bw + 6 * k) * 3, y, bw, 32 * k}, "стереть", {170, 80, 70, 255}, 11.5f)) { popUtf8s(N.nick); N.dirty = true; }
        y += 44 * k;
        if (btn({x0, y, W, 36 * k}, "Готово", {40, 150, 108, 255}, 14.0f)) { gNickEdit = false; while (!N.nick.empty() && N.nick.back() == ' ') N.nick.pop_back(); if (N.nick.empty()) N.nick = "Игрок"; N.dirty = true; }
        uiText("Имя видно другим игрокам над головой.", x0, y + 46 * k, 11 * k, dim, false, false);
        return;
    }
    struct Row { const char* name; int* v; int n; int col; int kind; };
    const int nP[4] = {std::max(1, ppl::partCount(A.sex, 0)), std::max(1, ppl::partCount(A.sex, 1)), std::max(1, ppl::partCount(A.sex, 2)), std::max(1, ppl::partCount(A.sex, 3))};
    Row rows[] = {{"Персонаж", &A.sex, 2, -1, -2}, {"Лицо и причёска", &A.part[2], nP[2], -1, 2}, {"Одежда", &A.part[0], nP[0], -1, 0}, {"Брюки", &A.part[3], nP[3], -1, 3},
                  {"Обувь", &A.part[1], nP[1], -1, 1}, {"Кожа", &A.skin, ppl::AV_SKIN, 0, -1}, {"Волосы", &A.hair, ppl::AV_HAIR, 1, -1}, {"Цвет одежды", &A.top, ppl::AV_TOP, 2, -1},
                  {"Второй цвет", &A.top2, ppl::AV_TOP, 2, -1}, {"Цвет брюк", &A.leg, ppl::AV_LEG, 3, -1}, {"Цвет обуви", &A.shoe, ppl::AV_SHOE, 4, -1},
                  {"Рост", &A.height, ppl::AV_HEIGHT, -1, -3}, {"Шапка", &A.hat, ppl::AV_HAT, -1, -4}};
    static const char* HATS[6] = {"по погоде", "без шапки", "кепка", "вязаная", "ушанка", "капюшон"};
    const float rh = std::min(27 * k, (sc.y + sc.height - 44 * k - y) / 13.0f);
    for (const Row& r : rows) {
        Rectangle rr = {x0, y, W, rh - 3 * k};
        DrawRectangleRounded(rr, 0.25f, 4, WHITE);
        uiText(r.name, rr.x + 8 * k, rr.y + rr.height * 0.5f - 7 * k, 12 * k, ink, false, false);
        Rectangle bl = {rr.x + W - 138 * k, rr.y + 1 * k, 26 * k, rr.height - 2 * k}, br = {rr.x + W - 28 * k, rr.y + 1 * k, 26 * k, rr.height - 2 * k};
        DrawRectangleRounded(bl, 0.3f, 4, {92, 84, 176, 255}); DrawRectangleRounded(br, 0.3f, 4, {92, 84, 176, 255});
        uiTextC("<", bl.x + bl.width * 0.5f, bl.y + bl.height * 0.5f - 1 * k, 17 * k, WHITE, true);
        uiTextC(">", br.x + br.width * 0.5f, br.y + br.height * 0.5f - 1 * k, 17 * k, WHITE, true);
        const float cx = (bl.x + bl.width + br.x) * 0.5f, cy = rr.y + rr.height * 0.5f;
        if (r.col >= 0) {
            float c[3]; ppl::avColor(r.col, *r.v, c);
            DrawRectangleRounded({cx - 26 * k, cy - 8 * k, 52 * k, 16 * k}, 0.4f, 4, {(unsigned char)(c[0] * 255), (unsigned char)(c[1] * 255), (unsigned char)(c[2] * 255), 255});
            DrawRectangleRoundedLines({cx - 26 * k, cy - 8 * k, 52 * k, 16 * k}, 0.4f, 4, {120, 126, 140, 255});
        } else {
            const char* t = r.kind == -2 ? (*r.v ? "женщина" : "мужчина") : r.kind == -3 ? TextFormat("%d см", 164 + *r.v * 4 - (A.sex ? 8 : 0)) : r.kind == -4 ? HATS[*r.v % 6]
                            : r.kind == 2 ? TextFormat("%d из %d", *r.v % r.n + 1, r.n) : partRu(ppl::partName(A.sex, r.kind, *r.v));
            float fs = 11.5f * k;
            while (uiMeasure(t, fs, false).x > 80 * k && fs > 8 * k) fs -= 0.5f * k;
            uiTextC(t, cx, cy, fs, ink, false);
        }
        if (plat::pressedIn(bl)) *r.v = (*r.v % r.n + r.n - 1) % r.n;
        if (plat::pressedIn(br)) *r.v = (*r.v % r.n + 1) % r.n;
        y += rh;
    }
    if (btn({x0, sc.y + sc.height - 40 * k, W, 32 * k}, "Случайная внешность", {70, 110, 170, 255}, 12.5f)) {
        A.sex = GetRandomValue(0, 1);
        for (int q = 0; q < 4; q++) A.part[q] = GetRandomValue(0, 15);
        A.skin = GetRandomValue(0, 5); A.hair = GetRandomValue(0, 7); A.top = GetRandomValue(0, 15); A.top2 = GetRandomValue(0, 15); A.leg = GetRandomValue(0, 6); A.shoe = GetRandomValue(0, 5);
        A.height = GetRandomValue(1, 6); A.hat = 0;
    }
    if (A.sex != A0.sex) for (int q = 0; q < 4; q++) A.part[q] %= std::max(1, ppl::partCount(A.sex, q));
    unsigned av, av2; ppl::avPack(A, av, av2);
    if (av != N.av || av2 != N.av2) { N.av = av; N.av2 = av2; N.dirty = true; }
}

// ---------------------------------------------------------------- шаг 5.58: «Камера» и «Фото»
// Камера: телефон убирается, на экране - видоискатель (сама игра). Снимок - кадр без надписей и кнопок: main.cpp забирает
// его до рисования интерфейса (camWant / camTake). Снимки пишутся в PNG (папка photos, на Android - папка игры),
// список файлов - в индексе; «Фото» показывает их сеткой, снимок можно открыть и удалить.
struct Pic { std::string path; Texture2D tex{}; bool tried = false; };
std::vector<Pic> gPics;
bool gPicsScan = false, gCam = false, gCamWant = false;
int gPicSel = -1, gPicPage = 0, gCamCount = 0;
float gCamZoom = 1.0f, gCamFlash = 0, gCamMsgT = 0;
std::string gCamMsg;
Rectangle gCamBtn[5] = {};
#if defined(__ANDROID__)
static const char* PIC_DIR = ""; static const char* PIC_INDEX = "shopsim_photos.txt";
#else
static const char* PIC_DIR = "photos/"; static const char* PIC_INDEX = "photos/index.txt";
#endif
void picScan() {
    if (gPicsScan) return;
    gPicsScan = true;
    if (!FileExists(PIC_INDEX)) return;
    char* txt = LoadFileText(PIC_INDEX);
    if (!txt) return;
    std::istringstream is(txt); std::string ln;
    while (std::getline(is, ln)) { while (!ln.empty() && (ln.back() == '\r' || ln.back() == ' ')) ln.pop_back(); if (!ln.empty() && gPics.size() < 60) gPics.push_back(Pic{ln}); }
    UnloadFileText(txt);
}
void picSaveIndex() {
    std::string s;
    for (const Pic& p : gPics) s += p.path + "\n";
    if (*PIC_DIR) MakeDirectory("photos");
    SaveFileText(PIC_INDEX, (char*)s.c_str());
}
void picLoad(Pic& p) {
    p.tried = true;
    Image im = LoadImage(p.path.c_str());
    if (!im.data) return;
    ImageResize(&im, 480, std::max(1, 480 * im.height / std::max(1, im.width)));
    p.tex = LoadTextureFromImage(im); UnloadImage(im);
    if (p.tex.id) SetTextureFilter(p.tex, TEXTURE_FILTER_BILINEAR);
}
void camTakeImage(Image im) {
    gCamWant = false;
    if (!im.data) return;
    picScan();
    if (im.width > 1280) ImageResize(&im, 1280, im.height * 1280 / im.width);
    ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8);            // без прозрачности: файл меньше и открывается везде одинаково
    time_t t = time(nullptr); char nm[48]; strftime(nm, sizeof nm, "photo_%Y%m%d_%H%M%S", localtime(&t));
    const std::string path = std::string(PIC_DIR) + nm + TextFormat("_%02d.png", gCamCount % 100);
    if (*PIC_DIR) MakeDirectory("photos");
    const bool ok = ExportImage(im, path.c_str());
    Image th = ImageCopy(im); ImageResize(&th, 480, std::max(1, 480 * im.height / std::max(1, im.width)));
    Pic p; p.path = path; p.tried = true; p.tex = LoadTextureFromImage(th);
    if (p.tex.id) SetTextureFilter(p.tex, TEXTURE_FILTER_BILINEAR);
    UnloadImage(th); UnloadImage(im);
    gPics.insert(gPics.begin(), p);
    while (gPics.size() > 60) { if (gPics.back().tex.id) UnloadTexture(gPics.back().tex); gPics.pop_back(); }
    if (ok) picSaveIndex();
    gCamFlash = 0.35f; gCamCount++; gCamMsgT = 4.5f;
    gCamMsg = ok ? "Снимок сохранён: " + path : "Снимок в галерее, но файл записать не удалось";
    snd::play(snd::BEEP, 0.45f);
    printf("CAMSHOT %s ok=%d pics=%d\n", path.c_str(), (int)ok, (int)gPics.size()); fflush(stdout);
}
// видоискатель поверх игры: уголки кадра, подсказка, на телефоне - кнопки
void drawCam(const In& in, float k) {
    const float SW = (float)in.SW, SH = (float)in.SH, mx = SW * 0.07f, my = SH * 0.09f, L = 34 * k, T = 3 * k;
    const Color wc = {255, 255, 255, 220};
    for (int i = 0; i < 4; i++) {
        const float x = i % 2 ? SW - mx : mx, y = i / 2 ? SH - my : my, sx = i % 2 ? -1.0f : 1.0f, sy = i / 2 ? -1.0f : 1.0f;
        DrawRectangleRec({sx > 0 ? x : x - L, sy > 0 ? y : y - T, L, T}, wc); DrawRectangleRec({sx > 0 ? x : x - T, sy > 0 ? y : y - L, T, L}, wc);
    }
    DrawRectangleRec({SW * 0.5f - 9 * k, SH * 0.5f - 1, 18 * k, 2}, {255, 255, 255, 150}); DrawRectangleRec({SW * 0.5f - 1, SH * 0.5f - 9 * k, 2, 18 * k}, {255, 255, 255, 150});
    DrawCircleV({mx + 12 * k, my + 22 * k}, 5 * k, {230, 60, 50, 255});
    uiText(TextFormat("КАМЕРА  ×%.1f", gCamZoom), mx + 24 * k, my + 13 * k, 15 * k, WHITE, true);
    gCamZoom = std::clamp(gCamZoom * (1.0f + 0.12f * plat::wheel()), 1.0f, 6.0f);
    bool shot = false, gal = false, close = false;
    if (in.touch) {
        const float r = 34 * k, cy = SH - my - r - 6 * k;
        gCamBtn[0] = {SW * 0.5f - r, cy - r, 2 * r, 2 * r};
        gCamBtn[1] = {SW * 0.5f - r - 110 * k, cy - 20 * k, 88 * k, 40 * k}; gCamBtn[2] = {SW * 0.5f + r + 22 * k, cy - 20 * k, 88 * k, 40 * k};
        gCamBtn[3] = {SW - mx - 52 * k, SH * 0.5f - 56 * k, 46 * k, 46 * k}; gCamBtn[4] = {SW - mx - 52 * k, SH * 0.5f + 10 * k, 46 * k, 46 * k};
        DrawCircleV({SW * 0.5f, cy}, r, {255, 255, 255, 235}); DrawCircleV({SW * 0.5f, cy}, r - 5 * k, {20, 22, 28, 255}); DrawCircleV({SW * 0.5f, cy}, r - 9 * k, {255, 255, 255, 235});
        ui::pill(gCamBtn[1], {12, 16, 24, 205}); uiTextC("Фото", gCamBtn[1].x + gCamBtn[1].width * 0.5f, gCamBtn[1].y + gCamBtn[1].height * 0.5f, 14 * k, WHITE, true);
        ui::pill(gCamBtn[2], {12, 16, 24, 205}); uiTextC("Закрыть", gCamBtn[2].x + gCamBtn[2].width * 0.5f, gCamBtn[2].y + gCamBtn[2].height * 0.5f, 14 * k, WHITE, true);
        ui::pill(gCamBtn[3], {12, 16, 24, 205}); uiTextC("+", gCamBtn[3].x + gCamBtn[3].width * 0.5f, gCamBtn[3].y + gCamBtn[3].height * 0.5f, 22 * k, WHITE, true);
        ui::pill(gCamBtn[4], {12, 16, 24, 205}); uiTextC("−", gCamBtn[4].x + gCamBtn[4].width * 0.5f, gCamBtn[4].y + gCamBtn[4].height * 0.5f, 22 * k, WHITE, true);
        shot = plat::pressedIn(gCamBtn[0]); gal = plat::pressedIn(gCamBtn[1]); close = plat::pressedIn(gCamBtn[2]);
        if (plat::pressedIn(gCamBtn[3])) gCamZoom = std::min(gCamZoom * 1.5f, 6.0f);
        if (plat::pressedIn(gCamBtn[4])) gCamZoom = std::max(gCamZoom / 1.5f, 1.0f);
    } else {
        for (Rectangle& r : gCamBtn) r = {0, 0, 0, 0};
        const char* h = "Пробел или левая кнопка мыши — снимок · колесо — приближение · G — «Фото» · Esc — закрыть";
        Vector2 m = uiMeasure(h, 13.5f * k, false);
        ui::pill({SW * 0.5f - m.x * 0.5f - 14 * k, SH - my - 34 * k, m.x + 28 * k, 26 * k}, {10, 14, 20, 170});
        uiTextC(h, SW * 0.5f, SH - my - 21 * k, 13.5f * k, WHITE, false);
        shot = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        gal = IsKeyPressed(KEY_G);
    }
    if (shot && gCamFlash <= 0.05f) gCamWant = true;
    if (gal) { gCam = false; gOpen = true; gApp = 6; gPicSel = -1; gPicPage = 0; }
    if (close) gCam = false;
    if (gCamMsgT > 0) {
        gCamMsgT -= in.dt;
        Vector2 m = uiMeasure(gCamMsg.c_str(), 14 * k, true);
        ui::pill({SW * 0.5f - m.x * 0.5f - 14 * k, my + 8 * k, m.x + 28 * k, 28 * k}, {10, 14, 20, 190});
        uiTextC(gCamMsg.c_str(), SW * 0.5f, my + 22 * k, 14 * k, WHITE, true);
    }
    if (gCamFlash > 0) { DrawRectangle(0, 0, in.SW, in.SH, {255, 255, 255, (unsigned char)(255 * std::min(1.0f, gCamFlash / 0.3f))}); gCamFlash -= in.dt; }
}
// ------------------------------------------------------------------ шаг 5.59: «Реклама» - листовки и радио для своих магазинов
static int gAdPage = 0;
void drawAdApp(Shop& shop, const In& in, Rectangle sc, float k, float y) {
    (void)in;
    const Color ink = {30, 34, 44, 255}, dim = {96, 104, 120, 255}, head = {196, 62, 96, 255}, good = {30, 140, 84, 255};
    DrawRectangleRec({sc.x, y, sc.width, 40 * k}, head);
    Rectangle bk = {sc.x + 6 * k, y + 6 * k, 28 * k, 28 * k};
    DrawRectangleRounded(bk, 0.3f, 6, {255, 255, 255, 40});
    uiTextC("←", bk.x + bk.width * 0.5f, bk.y + bk.height * 0.5f, 18 * k, WHITE, true);
    uiText("Реклама", sc.x + 42 * k, y + 9 * k, 18 * k, WHITE, true, false);
    if (plat::pressedIn(bk)) { gApp = 0; return; }
    y += 48 * k;
    const float x0 = sc.x + 12 * k, W = sc.width - 24 * k;
    std::vector<int> mine;
    for (int i = 0; i < (int)shop.lots.size(); i++) if (shop.lots[i].state != 0) mine.push_back(i);
    if (mine.empty()) {
        uiTextC("Своих магазинов пока нет", sc.x + sc.width * 0.5f, y + 60 * k, 14 * k, ink, true);
        uiTextC("Арендуйте помещение — и здесь", sc.x + sc.width * 0.5f, y + 86 * k, 12 * k, dim, false);
        uiTextC("можно будет заказать рекламу", sc.x + sc.width * 0.5f, y + 102 * k, 12 * k, dim, false);
        return;
    }
    const int per = 2, pages = ((int)mine.size() + per - 1) / per;
    gAdPage = std::clamp(gAdPage, 0, pages - 1);
    auto btn = [&](Rectangle r, const char* label, Color bg) { ui::face(r, bg); uiTextC(label, r.x + r.width * 0.5f, r.y + r.height * 0.5f, 11.5f * k, WHITE, true); return plat::pressedIn(r); };
    for (int q = 0; q < per && gAdPage * per + q < (int)mine.size(); q++) {
        const int li = mine[(size_t)(gAdPage * per + q)]; Lot& L = shop.lots[li];
        Rectangle r = {x0, y, W, 176 * k};
        DrawRectangleRounded(r, 0.08f, 6, {255, 255, 255, 255});
        uiText(L.name.c_str(), r.x + 10 * k, r.y + 8 * k, 14 * k, ink, true, false);
        const float flow = shop.adFlow(li);
        uiText(flow > 1.01f ? TextFormat("покупателей сейчас: +%d %%", (int)std::lround((flow - 1) * 100)) : "реклама не идёт", r.x + 10 * k, r.y + 28 * k, 11.5f * k, flow > 1.01f ? good : dim, false, false);
        uiText(TextFormat("реклама привела: %d чел.", (int)L.adGot), r.x + 10 * k, r.y + 44 * k, 11.5f * k, dim, false, false);
        for (int kind = 0; kind < 2; kind++) {
            const int end = kind ? L.adRadio : L.adFly, price = kind ? Shop::AD_RADIO_PRICE : Shop::AD_FLY_PRICE, days = kind ? Shop::AD_RADIO_DAYS : Shop::AD_FLY_DAYS;
            const float yy = r.y + 64 * k + kind * 54 * k;
            uiText(kind ? "Радио: ролик в эфире, +60 %" : "Листовки по району, +30 %", r.x + 10 * k, yy, 12 * k, ink, true, false);
            uiText(end >= shop.day ? TextFormat("идёт по день %d включительно", end) : "не заказано", r.x + 10 * k, yy + 15 * k, 10.5f * k, end >= shop.day ? good : dim, false, false);
            const bool can = shop.money >= price;
            if (btn({r.x + 10 * k, yy + 29 * k, W - 20 * k, 22 * k}, TextFormat("%s на %d дня — %d %03d ₽", end >= shop.day ? "Продлить" : "Заказать", days, price / 1000, price % 1000), can ? head : Color{150, 154, 164, 255})) {
                if (shop.adBuy(li, kind)) { snd::play(snd::COIN, 0.6f); shop.notify(kind ? "Ролик пошёл в эфир: покупателей станет заметно больше" : "Листовки разнесут по домам вокруг магазина уже сегодня", 5.0f); }
                else { snd::play(snd::WRONG, 0.5f); shop.notify("На рекламу не хватает денег", 3.0f); }
            }
        }
        y += 184 * k;
    }
    if (pages > 1) {
        const float by = sc.y + sc.height - 40 * k;
        if (btn({x0, by, 60 * k, 26 * k}, "‹", {120, 126, 140, 255})) gAdPage = std::max(0, gAdPage - 1);
        uiTextC(TextFormat("%d / %d", gAdPage + 1, pages), sc.x + sc.width * 0.5f, by + 13 * k, 12 * k, ink, false);
        if (btn({x0 + W - 60 * k, by, 60 * k, 26 * k}, "›", {120, 126, 140, 255})) gAdPage = std::min(pages - 1, gAdPage + 1);
    }
}
void drawPhotoApp(Shop& shop, const In& in, Rectangle sc, float k, float y) {
    (void)shop; (void)in;
    const Color ink = {30, 34, 44, 255}, dim = {96, 104, 120, 255}, head = {190, 96, 40, 255};
    picScan();
    DrawRectangleRec({sc.x, y, sc.width, 40 * k}, head);
    Rectangle bk = {sc.x + 6 * k, y + 6 * k, 28 * k, 28 * k};
    DrawRectangleRounded(bk, 0.3f, 6, {255, 255, 255, 40});
    uiTextC("←", bk.x + bk.width * 0.5f, bk.y + bk.height * 0.5f, 18 * k, WHITE, true);
    uiText(TextFormat("Фото · %d", (int)gPics.size()), sc.x + 42 * k, y + 9 * k, 18 * k, WHITE, true, false);
    Rectangle cb = {sc.x + sc.width - 84 * k, y + 7 * k, 76 * k, 26 * k};
    DrawRectangleRounded(cb, 0.4f, 6, {255, 255, 255, 46}); uiTextC("Камера", cb.x + cb.width * 0.5f, cb.y + cb.height * 0.5f, 12.5f * k, WHITE, true);
    if (plat::pressedIn(bk)) { if (gPicSel >= 0) gPicSel = -1; else gApp = 0; return; }
    if (plat::pressedIn(cb)) { gCam = true; gOpen = false; gApp = 0; return; }
    y += 48 * k;
    auto show = [&](Pic& p, Rectangle r) {
        if (!p.tried) picLoad(p);
        DrawRectangleRec(r, {40, 44, 54, 255});
        if (p.tex.id) {
            const float a = (float)p.tex.width / p.tex.height, ra = r.width / r.height;
            Rectangle d = a > ra ? Rectangle{r.x, r.y + (r.height - r.width / a) * 0.5f, r.width, r.width / a} : Rectangle{r.x + (r.width - r.height * a) * 0.5f, r.y, r.height * a, r.height};
            DrawTexturePro(p.tex, {0, 0, (float)p.tex.width, (float)p.tex.height}, d, {0, 0}, 0, WHITE);
        } else uiTextC(p.tried ? "файл не найден" : "…", r.x + r.width * 0.5f, r.y + r.height * 0.5f, 11 * k, {200, 204, 214, 255}, false);
    };
    if (gPics.empty()) {
        uiTextC("Снимков пока нет", sc.x + sc.width * 0.5f, y + 60 * k, 15 * k, ink, true);
        uiTextC("Откройте «Камеру» и снимите что-нибудь:", sc.x + sc.width * 0.5f, y + 86 * k, 11.5f * k, dim, false);
        uiTextC("горы, море, свой магазин или машину", sc.x + sc.width * 0.5f, y + 102 * k, 11.5f * k, dim, false);
        return;
    }
    if (gPicSel >= (int)gPics.size()) gPicSel = -1;
    if (gPicSel >= 0) {
        Pic& p = gPics[(size_t)gPicSel];
        const float w = sc.width - 12 * k, h = w * 9.0f / 16.0f;
        show(p, {sc.x + 6 * k, y, w, h});
        uiTextC(TextFormat("%d из %d", gPicSel + 1, (int)gPics.size()), sc.x + sc.width * 0.5f, y + h + 16 * k, 12.5f * k, ink, true);
        std::string nm = p.path;
        while (uiMeasure(nm.c_str(), 10.5f * k, false).x > sc.width - 20 * k && nm.size() > 8) nm.erase(0, 1);
        uiTextC(nm.c_str(), sc.x + sc.width * 0.5f, y + h + 34 * k, 10.5f * k, dim, false);
        const float bw = (sc.width - 36 * k) / 3.0f, byy = y + h + 52 * k;
        auto btn = [&](int i, const char* t, Color c) { Rectangle r = {sc.x + 12 * k + i * (bw + 6 * k), byy, bw, 30 * k}; ui::face(r, c); uiTextC(t, r.x + r.width * 0.5f, r.y + r.height * 0.5f, 12.5f * k, WHITE, true); return plat::pressedIn(r); };
        if (btn(0, "‹ Раньше", {70, 110, 170, 255}) && gPicSel + 1 < (int)gPics.size()) gPicSel++;
        else if (btn(1, "Позже ›", {70, 110, 170, 255}) && gPicSel > 0) gPicSel--;
        else if (btn(2, "Удалить", {170, 70, 60, 255})) {
            if (gConfirm > 0) { if (p.tex.id) UnloadTexture(p.tex); remove(p.path.c_str()); gPics.erase(gPics.begin() + gPicSel); picSaveIndex(); gPicSel = -1; gConfirm = 0; }
            else gConfirm = 3.0f;
        }
        if (gConfirm > 0) uiTextC("Нажмите «Удалить» ещё раз — снимок сотрётся с диска", sc.x + sc.width * 0.5f, byy + 44 * k, 10.5f * k, {170, 70, 60, 255}, false);
        return;
    }
    const float cw = (sc.width - 18 * k) * 0.5f, ch = cw * 9.0f / 16.0f, gap = 6 * k;
    const int rows = std::max(1, (int)((sc.y + sc.height - 40 * k - y) / (ch + gap))), per = rows * 2, pages = ((int)gPics.size() + per - 1) / per;
    gPicPage = std::clamp(gPicPage, 0, pages - 1);
    for (int i = 0; i < per; i++) {
        const int n = gPicPage * per + i;
        if (n >= (int)gPics.size()) break;
        Rectangle r = {sc.x + 6 * k + (i % 2) * (cw + gap), y + (i / 2) * (ch + gap), cw, ch};
        show(gPics[(size_t)n], r);
        if (plat::pressedIn(r)) { gPicSel = n; gConfirm = 0; }
    }
    if (pages > 1) {
        const float py = sc.y + sc.height - 32 * k;
        Rectangle a = {sc.x + 12 * k, py, 44 * k, 26 * k}, b = {sc.x + sc.width - 56 * k, py, 44 * k, 26 * k};
        ui::face(a, {70, 110, 170, 255}); uiTextC("‹", a.x + a.width * 0.5f, a.y + a.height * 0.5f, 18 * k, WHITE, true);
        ui::face(b, {70, 110, 170, 255}); uiTextC("›", b.x + b.width * 0.5f, b.y + b.height * 0.5f, 18 * k, WHITE, true);
        uiTextC(TextFormat("страница %d из %d", gPicPage + 1, pages), sc.x + sc.width * 0.5f, py + 13 * k, 12 * k, ink, false);
        if (plat::pressedIn(a)) gPicPage--;
        if (plat::pressedIn(b)) gPicPage++;
    }
}

void drawApps(Shop& shop, const In& in, Rectangle sc, float k) {
    const Color ink = {30, 34, 44, 255}, dim = {96, 104, 120, 255};
    float y = sc.y + 22 * k;
    auto fit = [&](std::string s, float fs, bool bold, float maxW) {
        if (uiMeasure(s.c_str(), fs, bold).x <= maxW) return s;
        while (s.size() > 4 && uiMeasure((s + "…").c_str(), fs, bold).x > maxW) {
            while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();
            if (!s.empty()) s.pop_back();
        }
        return s + "…";
    };
    auto btn = [&](Rectangle r, const char* label, Color bg, float fs = 13.5f) {
        ui::face(r, bg);
        uiTextC(label, r.x + r.width * 0.5f, r.y + r.height * 0.5f, fs * k, WHITE, true);
        return plat::pressedIn(r);
    };
    gConfirm = std::max(0.0f, gConfirm - in.dt);
    // ---------------- главный экран
    if (gApp == 0) {
        DrawRectangleGradientV((int)sc.x, (int)y, (int)sc.width, (int)(sc.y + sc.height - y), {58, 84, 132, 255}, {26, 34, 58, 255});
        uiTextC(shop.clockText().c_str(), sc.x + sc.width * 0.5f, y + 44 * k, 30 * k, WHITE, true);
        uiTextC(TextFormat("%+d° за окном", (int)std::lround(env::S.tempC)), sc.x + sc.width * 0.5f, y + 74 * k, 12.5f * k, {210, 222, 240, 255}, false);
        struct Ic { const char* name; const char* sign; Color c; int app; };
        const Ic ICONS[] = {{"Подработка", "₽", {44, 98, 190, 255}, 1}, {"Авто", "А", {214, 92, 52, 255}, 2}, {"Недвижимость", "Н", {40, 150, 108, 255}, 3}, {"Сеть", "С", {92, 84, 176, 255}, 4},
                            {"Камера", "", {60, 66, 80, 255}, 5}, {"Фото", "", {190, 96, 40, 255}, 6}, {"Реклама", "Р", {196, 62, 96, 255}, 7}};      // шаг 5.58: камера и снимки
        float cw = sc.width / 4.0f, s = 52 * k, iy = y + 118 * k;       // шаг 5.57: четвёртый значок - «Сеть»
        for (int i = 0; i < 7; i++) {
            Rectangle r = {sc.x + cw * (i % 4) + (cw - s) * 0.5f, iy + (i / 4) * (s + 28 * k), s, s};
            DrawRectangleRounded(r, 0.32f, 8, ICONS[i].c);
            DrawRectangleRounded({r.x, r.y, r.width, r.height * 0.5f}, 0.32f, 8, {255, 255, 255, 26});
            if (i == 1) {                                 // значок машины
                DrawRectangleRounded({r.x + s * 0.16f, r.y + s * 0.46f, s * 0.68f, s * 0.22f}, 0.5f, 6, WHITE);
                DrawRectangleRounded({r.x + s * 0.28f, r.y + s * 0.28f, s * 0.44f, s * 0.24f}, 0.4f, 6, WHITE);
                DrawCircleV({r.x + s * 0.32f, r.y + s * 0.70f}, s * 0.085f, {40, 44, 52, 255});
                DrawCircleV({r.x + s * 0.68f, r.y + s * 0.70f}, s * 0.085f, {40, 44, 52, 255});
            } else if (i == 2) {                          // значок дома
                DrawTriangle({r.x + s * 0.5f, r.y + s * 0.2f}, {r.x + s * 0.18f, r.y + s * 0.48f}, {r.x + s * 0.82f, r.y + s * 0.48f}, WHITE);
                DrawRectangleRec({r.x + s * 0.27f, r.y + s * 0.46f, s * 0.46f, s * 0.32f}, WHITE);
                DrawRectangleRec({r.x + s * 0.44f, r.y + s * 0.58f, s * 0.12f, s * 0.20f}, ICONS[i].c);
            } else if (i == 4) {                          // значок камеры
                DrawRectangleRounded({r.x + s * 0.16f, r.y + s * 0.32f, s * 0.68f, s * 0.44f}, 0.25f, 6, WHITE);
                DrawRectangleRec({r.x + s * 0.36f, r.y + s * 0.24f, s * 0.28f, s * 0.10f}, WHITE);
                DrawCircleV({r.x + s * 0.5f, r.y + s * 0.54f}, s * 0.15f, ICONS[i].c); DrawCircleV({r.x + s * 0.5f, r.y + s * 0.54f}, s * 0.08f, {120, 190, 240, 255});
            } else if (i == 5) {                          // значок снимка: горы и солнце
                DrawRectangleRounded({r.x + s * 0.16f, r.y + s * 0.24f, s * 0.68f, s * 0.52f}, 0.16f, 6, WHITE);
                DrawTriangle({r.x + s * 0.40f, r.y + s * 0.40f}, {r.x + s * 0.20f, r.y + s * 0.72f}, {r.x + s * 0.60f, r.y + s * 0.72f}, ICONS[i].c);
                DrawTriangle({r.x + s * 0.62f, r.y + s * 0.50f}, {r.x + s * 0.46f, r.y + s * 0.72f}, {r.x + s * 0.80f, r.y + s * 0.72f}, {120, 70, 40, 255});
                DrawCircleV({r.x + s * 0.68f, r.y + s * 0.36f}, s * 0.06f, {250, 190, 40, 255});
            } else uiTextC(ICONS[i].sign, r.x + s * 0.5f, r.y + s * 0.5f, 30 * k, WHITE, true);
            uiTextC(ICONS[i].name, r.x + s * 0.5f, r.y + s + 11 * k, 10.0f * k, WHITE, false);
            if (plat::pressedIn({r.x - 6 * k, r.y - 4 * k, s + 12 * k, s + 26 * k})) { gApp = ICONS[i].app; gTab = 0; gSel = -1; gAScroll = 0; gPicSel = -1; }
        }
        float by = iy + 2 * s + 68 * k;
        DrawRectangleRounded({sc.x + 12 * k, by, sc.width - 24 * k, 78 * k}, 0.16f, 6, {255, 255, 255, 28});
        uiText("Кошелёк", sc.x + 24 * k, by + 9 * k, 11.5f * k, {200, 214, 236, 255}, false, false);
        uiText(TextFormat("%s ₽", fmtMoney(shop.money)), sc.x + 24 * k, by + 25 * k, 21 * k, WHITE, true, false);
        uiText(fit(TextFormat("Машин: %d · %s", own::count(), gActive >= 0 ? "есть заказ в работе" : "заказов в работе нет"), 11.5f * k, false, sc.width - 48 * k).c_str(), sc.x + 24 * k, by + 54 * k, 11.5f * k, {200, 214, 236, 255}, false, false);
        if (gMarkOn) {
            Rectangle r = {sc.x + 12 * k, by + 88 * k, sc.width - 24 * k, 34 * k};
            DrawRectangleRounded(r, 0.3f, 6, {255, 255, 255, 28});
            uiText(fit("Метка: " + gMarkName, 11.5f * k, false, r.width - 86 * k).c_str(), r.x + 10 * k, r.y + 10 * k, 11.5f * k, WHITE, false, false);
            if (btn({r.x + r.width - 70 * k, r.y + 5 * k, 64 * k, 24 * k}, "Убрать", {150, 70, 60, 255}, 11.5f)) gMarkOn = false;
        }
        if (shop.city && shop.city->hasBank) {            // шаг 5.24: долг перед банком и где этот банк находится
            Rectangle r = {sc.x + 12 * k, by + (gMarkOn ? 130 : 88) * k, sc.width - 24 * k, 46 * k};
            DrawRectangleRounded(r, 0.24f, 6, {255, 255, 255, 28});
            const Shop::Loan& ln = shop.loan;
            uiText(ln.debt > 0 ? TextFormat("Банк: долг %s ₽", fmtMoney(ln.debt)) : "Банк: долгов нет", r.x + 10 * k, r.y + 7 * k, 12.5f * k, WHITE, true, false);
            const char* s2 = ln.debt > 0 ? TextFormat("платёж %s ₽ в полночь", fmtMoney(std::min(ln.pay, ln.debt))) : "кредит оформляют в отделении, 9–20";
            uiText(fit(s2, 11.0f * k, false, r.width - 96 * k).c_str(), r.x + 10 * k, r.y + 26 * k, 11.0f * k, {200, 214, 236, 255}, false, false);
            if (btn({r.x + r.width - 78 * k, r.y + 10 * k, 70 * k, 26 * k}, "На карте", {70, 110, 170, 255}, 11.5f)) {
                gMarkOn = true; gMark = {shop.city->bankDoor.x, shop.city->bankDoor.z}; gMarkName = "Банк";
                shop.notify("Метка банка поставлена на мини-карту", 3.0f);
            }
        }
        return;
    }
    if (gApp == 4) { drawNetApp(shop, in, sc, k, y); return; }
    if (gApp == 5) { gCam = true; gOpen = false; gApp = 0; return; }      // шаг 5.58: камера - телефон убирается, остаётся видоискатель
    if (gApp == 6) { gNetS.preview = false; drawPhotoApp(shop, in, sc, k, y); return; }
    if (gApp == 7) { gNetS.preview = false; drawAdApp(shop, in, sc, k, y); return; }      // шаг 5.59: реклама магазинов
    gNetS.preview = false;
    // ---------------- заголовок приложения с кнопкой «назад» и вкладками
    bool cars = gApp == 2;
    Color head = cars ? Color{214, 92, 52, 255} : Color{40, 150, 108, 255};
    DrawRectangleRec({sc.x, y, sc.width, 40 * k}, head);
    Rectangle bk = {sc.x + 6 * k, y + 6 * k, 28 * k, 28 * k};
    DrawRectangleRounded(bk, 0.3f, 6, {255, 255, 255, 40});
    uiTextC("←", bk.x + bk.width * 0.5f, bk.y + bk.height * 0.5f, 18 * k, WHITE, true);
    uiText(cars ? "Авто" : "Недвижимость", sc.x + 42 * k, y + 9 * k, 18 * k, WHITE, true, false);
    if (plat::pressedIn(bk)) { if (gSel >= 0) gSel = -1; else gApp = 0; gConfirm = 0; return; }
    y += 40 * k;
    if (cars) makeAds(shop.day); else makeEstate(shop);
    const char* TABS_C[] = {"Объявления", "Мои машины"};
    const char* TABS_E[] = {"Квартиры", "Помещения", "Моё"};
    int nTab = cars ? 2 : 3;
    if (gSel < 0) {
        float tw = sc.width / nTab;
        for (int i = 0; i < nTab; i++) {
            Rectangle r = {sc.x + tw * i, y, tw, 28 * k};
            DrawRectangleRec(r, i == gTab ? Color{255, 255, 255, 255} : Color{222, 226, 233, 255});
            if (i == gTab) DrawRectangleRec({r.x, r.y + r.height - 3 * k, r.width, 3 * k}, head);
            textC(cars ? TABS_C[i] : TABS_E[i], r.x + tw * 0.5f, r.y + r.height * 0.5f - 1 * k, 12.5f * k, i == gTab ? ink : dim, i == gTab);
            if (plat::pressedIn(r)) { gTab = i; gAScroll = 0; }
        }
        y += 28 * k;
    }
    Rectangle body = {sc.x, y, sc.width, sc.y + sc.height - y};
    // список карточек, который сейчас показываем: индексы в gAds / own / gEst
    std::vector<int> rows;
    if (cars) { int n = gTab == 0 ? (int)gAds.size() : own::count(); for (int i = 0; i < n; i++) if (gTab == 1 || !own::owns(gAds[i].c.parked)) rows.push_back(i); }
    else for (size_t i = 0; i < gEst.size(); i++) {
        bool mine = estMine(shop, gEst[i]);
        if ((gTab == 2 && mine) || (gTab == 0 && gEst[i].kind != 1 && !mine) || (gTab == 1 && gEst[i].kind == 1 && !mine)) rows.push_back((int)i);
    }
    auto showPhoto = [&](Rectangle r, int key) {
        auto it = gPhotos.find(key);
        if (it == gPhotos.end()) { if (gPhotoWant < 0) gPhotoWant = key; textC("снимок…", r.x + r.width * 0.5f, r.y + r.height * 0.5f, 10.5f * k, dim, false); return; }
        Texture2D t = it->second.texture;
        float ta = (float)t.width / t.height, ra = r.width / r.height, sw = t.width, sh = t.height;
        if (ta > ra) sw = t.height * ra; else sh = t.width / ra;
        DrawTexturePro(t, {(t.width - sw) * 0.5f, (t.height - sh) * 0.5f, sw, -sh}, r, {0, 0}, 0, WHITE);
    };
    auto picture = [&](Rectangle r, int kind, int id) {            // недвижимость: id - индекс gEst
        DrawRectangleRec(r, {206, 212, 222, 255});
        (void)kind;
        showPhoto(r, estKey(gEst[id]));
    };
    auto carPic = [&](Rectangle r, int parked, int type, float x, float z, float yaw) {     // машину снимаем там, где она стоит
        DrawRectangleRec(r, {206, 212, 222, 255});
        int key = 200000 + std::max(0, parked);
        if (!gPhotos.count(key) && !gCarShots.count(key)) {
            float fx = std::sin(yaw), fz = std::cos(yaw);
            Shot sh; sh.type = type; sh.x = x; sh.z = z; sh.yaw = yaw; sh.at = {x, 0.6f, z};
            for (int side = 1; side >= -1; side -= 2) {
                sh.eye = {x + fx * 4.4f + fz * 3.5f * side, 1.9f, z + fz * 4.4f - fx * 3.5f * side};
                if (!gCity->insideBuilding(sh.eye.x, sh.eye.z)) break;
            }
            gCarShots[key] = sh;
        }
        showPhoto(r, key);
    };
    auto line = [&](float& yy, const char* a, const std::string& b) {
        uiText(a, sc.x + 12 * k, yy, 12 * k, dim, false, false);
        std::string t = fit(b, 12 * k, true, sc.width - 34 * k - uiMeasure(a, 12 * k, false).x);
        uiText(t.c_str(), sc.x + sc.width - 12 * k - uiMeasure(t.c_str(), 12 * k, true).x, yy, 12 * k, ink, true, false);
        yy += 19 * k;
    };
    auto distTo = [&](Spot s) { return (int)std::lround(std::hypot(s.x - gPlayer.x, s.z - gPlayer.z) / 10.0f) * 10; };
    // ---------------- карточка
    if (gSel >= 0) {
        bool valid = cars ? (gTab == 0 ? gSel < (int)gAds.size() : gSel < own::count()) : gSel < (int)gEst.size();
        if (!valid) { gSel = -1; return; }
        float yy = y + 8 * k;
        Rectangle pic = {sc.x + 8 * k, yy, sc.width - 16 * k, 150 * k};
        float bh = 36 * k, by = sc.y + sc.height - bh - 10 * k;
        Rectangle b1 = {sc.x + 8 * k, by, sc.width - 16 * k, bh}, b0 = {sc.x + 8 * k, by - bh - 6 * k, sc.width - 16 * k, bh};
        if (cars && gTab == 0) {
            const CarAd& a = gAds[gSel];
            carPic(pic, a.c.parked, a.c.type, a.c.x, a.c.z, a.c.yaw); yy += 158 * k;
            uiText(fit(TextFormat("%s, %d", own::title(a.c.model), a.year), 16 * k, true, sc.width - 24 * k).c_str(), sc.x + 12 * k, yy, 16 * k, ink, true, false); yy += 22 * k;
            uiText(TextFormat("%s ₽", fmtMoney(a.price)), sc.x + 12 * k, yy, 20 * k, {26, 120, 70, 255}, true, false); yy += 30 * k;
            line(yy, "Пробег", TextFormat("%s км", fmtMoney(a.km)));
            line(yy, "Скорость", TextFormat("до %d км/ч", (int)std::lround(19.0f * std::clamp(a.c.speed, 0.8f, 1.4f) * 3.6f)));
            line(yy, "Длина", TextFormat("%.1f м", a.c.hl * 2));
            line(yy, "Где стоит", a.addr);
            line(yy, "До машины", TextFormat("%d м", distTo({a.c.x, a.c.z})));
            if (btn(b0, "Показать на карте", {70, 110, 170, 255})) { gMarkOn = true; gMark = {a.c.x, a.c.z}; gMarkName = a.addr; shop.notify("Метка поставлена на мини-карте", 2.5f); }
            bool can = shop.money >= a.price;
            if (btn(b1, gConfirm > 0 ? "Подтвердить покупку" : can ? "Купить" : "Не хватает денег", can ? Color{40, 140, 84, 255} : Color{150, 154, 162, 255}) && can) {
                if (gConfirm <= 0) gConfirm = 5.0f;
                else {
                    CarAd ad = a;
                    if (own::buy(ad.c)) {
                        snd::play(snd::CASH, 0.7f);
                        gMarkOn = true; gMark = {ad.c.x, ad.c.z}; gMarkName = ad.addr;
                        shop.notify(TextFormat("Машина ваша! Она стоит по адресу %s — метка на мини-карте", ad.addr.c_str()), 6.0f);
                        gSel = -1; gTab = 1; gConfirm = 0;
                    }
                }
            }
        } else if (cars) {
            const own::Car& c = own::car(gSel);
            carPic(pic, c.parked, c.type, c.x, c.z, c.ang); yy += 158 * k;
            uiText(fit(c.title, 16 * k, true, sc.width - 24 * k).c_str(), sc.x + 12 * k, yy, 16 * k, ink, true, false); yy += 26 * k;
            line(yy, "Куплена за", TextFormat("%s ₽", fmtMoney(c.price)));
            line(yy, "Где стоит", addrAt({c.x, c.z}));
            line(yy, "До машины", TextFormat("%d м", distTo({c.x, c.z})));
            if (btn(b0, "Показать на карте", {70, 110, 170, 255})) { gMarkOn = true; gMark = {c.x, c.z}; gMarkName = addrAt({c.x, c.z}); shop.notify("Метка поставлена на мини-карте", 2.5f); }
            if (btn(b1, gConfirm > 0 ? "Подтвердить продажу" : TextFormat("Продать за %s ₽", fmtMoney(c.price * 7 / 10)), {170, 90, 60, 255})) {
                if (gConfirm <= 0) gConfirm = 5.0f;
                else if (own::sell(gSel)) { snd::play(snd::CASH, 0.7f); shop.notify("Машина продана", 3.0f); gSel = -1; gConfirm = 0; }
                else shop.notify("Сначала выйдите из машины", 3.0f);
            }
        } else {
            const Estate& e = gEst[gSel];
            bool mine = estMine(shop, e);
            picture(pic, 1, gSel); yy += 158 * k;
            uiText(fit(e.title, 16 * k, true, sc.width - 24 * k).c_str(), sc.x + 12 * k, yy, 16 * k, ink, true, false); yy += 22 * k;
            uiText(TextFormat("%s ₽", fmtMoney(e.price)), sc.x + 12 * k, yy, 20 * k, {26, 120, 70, 255}, true, false); yy += 30 * k;
            line(yy, "Адрес", e.addr);
            if (e.kind == 1) line(yy, "Аренда", TextFormat("%s ₽ в месяц", fmtMoney(e.rent)));
            uiText(fit(e.sub, 12 * k, false, sc.width - 24 * k).c_str(), sc.x + 12 * k, yy, 12 * k, dim, false, false); yy += 19 * k;
            const bool far = (isl::zone(e.at2.x, e.at2.z) && !isl::zone(gPlayer.x, gPlayer.z)) || (ber::zone(e.at2.x, e.at2.z) && !ber::zone(gPlayer.x, gPlayer.z))
                           || (bj::zone(e.at2.x, e.at2.z) && !bj::zone(gPlayer.x, gPlayer.z)) || (sw::zone(e.at2.x, e.at2.z) && !sw::zone(gPlayer.x, gPlayer.z));
            if (far) line(yy, "Как добраться", "самолётом из аэропорта");
            else line(yy, "Расстояние", TextFormat("%d м", distTo(e.at2)));
            if (mine) line(yy, "Состояние", e.kind == 3 ? "ваш дом" : e.kind == 2 ? "ваша вилла" : e.kind == 0 ? "ваша квартира" : shop.lots[e.id].state == 2 ? "в собственности" : "арендуете");
            Rectangle bm = {sc.x + 8 * k, b0.y - bh - 6 * k, sc.width - 16 * k, bh};
            bool two = e.kind == 1 && !(mine && shop.lots[e.id].state == 2);
            if (btn(two ? bm : b0, "Показать на карте", {70, 110, 170, 255})) { gMarkOn = true; gMark = e.at2; gMarkName = e.addr; shop.notify("Метка поставлена на мини-карте", 2.5f); }
            if (e.kind == 0 && !mine) {
                bool can = shop.money >= e.price;
                if (btn(b1, gConfirm > 0 ? "Подтвердить покупку" : can ? "Купить квартиру" : "Не хватает денег", can ? Color{40, 140, 84, 255} : Color{150, 154, 162, 255}) && can) {
                    if (gConfirm <= 0) gConfirm = 5.0f;
                    else if (hall::flatBuy(e.id)) { snd::play(snd::CASH, 0.7f); gMarkOn = true; gMark = e.at2; gMarkName = e.addr; shop.notify(TextFormat("Квартира ваша: %s", e.addr.c_str()), 6.0f); gConfirm = 0; gSel = -1; gTab = 2; }
                }
            } else if (e.kind == 3 && !mine) {
                bool can = shop.money >= e.price;
                if (btn(b1, gConfirm > 0 ? "Подтвердить покупку" : can ? "Купить дом" : "Не хватает денег", can ? Color{40, 140, 84, 255} : Color{150, 154, 162, 255}) && can) {
                    if (gConfirm <= 0) gConfirm = 5.0f;
                    else { if (homes::buy(shop, e.id)) { gMarkOn = true; gMark = e.at2; gMarkName = e.addr; } gConfirm = 0; }
                }
            } else if (e.kind == 2 && !mine) {
                bool can = shop.money >= e.price;
                if (btn(b1, gConfirm > 0 ? "Подтвердить покупку" : can ? "Купить виллу" : "Не хватает денег", can ? Color{40, 140, 84, 255} : Color{150, 154, 162, 255}) && can) {
                    if (gConfirm <= 0) gConfirm = 5.0f;
                    else { isl::buyVilla(shop, e.id); gConfirm = 0; }
                }
            } else if (e.kind == 1) {
                int st = shop.lots[e.id].state;
                if (st == 0 && btn(b0, TextFormat("Арендовать · %s ₽ сразу", fmtMoney((long long)e.rent * 3)), {60, 120, 170, 255})) { if (shop.rent(e.id)) snd::play(snd::CASH, 0.7f); }
                if (st != 2 && btn(b1, gConfirm > 0 ? "Подтвердить покупку" : "Купить помещение", {40, 140, 84, 255})) {
                    if (gConfirm <= 0) gConfirm = 5.0f;
                    else { if (shop.buy(e.id)) snd::play(snd::CASH, 0.7f); gConfirm = 0; }
                }
            }
        }
        return;
    }
    // ---------------- список
    float rh = 84 * k, total = rows.size() * rh + 8 * k;
    float maxS = std::max(0.0f, total - body.height);
    if (CheckCollisionPointRec(plat::pos(), body)) {
        gAScroll -= plat::wheel() * 46 * k;
        if (in.touch && plat::down()) gAScroll -= plat::delta().y;
    }
    gAScroll = std::clamp(gAScroll, 0.0f, maxS);
    if (rows.empty()) {
        textC(cars ? (gTab == 1 ? "Машин пока нет" : "Объявлений сегодня нет") : (gTab == 2 ? "Пока ничего нет" : "Предложений нет"), sc.x + sc.width * 0.5f, body.y + 60 * k, 13 * k, dim, false);
        return;
    }
    static Vector2 downAt = {0, 0};
    if (plat::pressed()) downAt = plat::pos();
    BeginScissorMode((int)body.x, (int)body.y, (int)body.width, (int)body.height);
    for (size_t n = 0; n < rows.size(); n++) {
        float ry = body.y + 6 * k + n * rh - gAScroll;
        if (ry + rh < body.y || ry > body.y + body.height) continue;
        Rectangle r = {sc.x + 6 * k, ry, sc.width - 12 * k, rh - 6 * k};
        DrawRectangleRounded(r, 0.1f, 6, WHITE);
        Rectangle pic = {r.x + 5 * k, r.y + 5 * k, 104 * k, r.height - 10 * k};
        float tx = pic.x + pic.width + 8 * k, tw = r.x + r.width - tx - 6 * k;
        int i = rows[n];
        std::string t1, t2, t3, t4;
        if (cars && gTab == 0) { const CarAd& a = gAds[i]; carPic(pic, a.c.parked, a.c.type, a.c.x, a.c.z, a.c.yaw); t1 = TextFormat("%s, %d", own::title(a.c.model), a.year); t2 = TextFormat("%s ₽", fmtMoney(a.price)); t3 = TextFormat("%s км", fmtMoney(a.km)); t4 = a.addr; }
        else if (cars) { const own::Car& c = own::car(i); carPic(pic, c.parked, c.type, c.x, c.z, c.ang); t1 = c.title; t2 = "ваша машина"; t3 = TextFormat("%d м от вас", distTo({c.x, c.z})); t4 = addrAt({c.x, c.z}); }
        else { const Estate& e = gEst[i]; picture(pic, 1, i); t1 = e.title; t2 = TextFormat("%s ₽", fmtMoney(e.price)); t3 = e.kind == 1 ? TextFormat("аренда %s ₽/мес · %.0f м²", fmtMoney(e.rent), gCity->premises[e.id].area) : e.sub; t4 = e.addr; }
        uiText(fit(t1, 12.5f * k, true, tw).c_str(), tx, r.y + 6 * k, 12.5f * k, ink, true, false);
        uiText(fit(t2, 14.5f * k, true, tw).c_str(), tx, r.y + 23 * k, 14.5f * k, {26, 120, 70, 255}, true, false);
        uiText(fit(t3, 11 * k, false, tw).c_str(), tx, r.y + 43 * k, 11 * k, dim, false, false);
        uiText(fit(t4, 11 * k, false, tw).c_str(), tx, r.y + 58 * k, 11 * k, dim, false, false);
        bool tap = in.touch ? (plat::released() && Vector2Distance(downAt, plat::pos()) < 10 * k && CheckCollisionPointRec(plat::pos(), r)) : plat::pressedIn(r);
        if (tap && CheckCollisionPointRec(plat::pos(), body)) { gSel = i; gConfirm = 0; }
    }
    EndScissorMode();
    if (maxS > 0) DrawRectangleRounded({sc.x + sc.width - 4 * k, body.y + 4 * k + (body.height - 8 * k) * (gAScroll / total), 3 * k, (body.height - 8 * k) * (body.height / total)}, 0.5f, 4, {0, 0, 0, 70});
}
