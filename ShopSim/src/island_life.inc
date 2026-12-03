// Шаг 5.29: отель (лифт, покупка номеров на любом этаже, сон в своём номере) и прокат транспорта
// (электрокар, скутер, лодка, яхта - игрок сам ведёт). Включается в island.cpp перед update().

// ---------------------------------------------------------------- отель
int hotelFloor() { return gHFloor + 1; }
void setHotelFloor(int fl) { gHFloor = std::clamp(fl, 1, HT_FLOORS + 1) - 1; }
bool liftOpen() { return gLiftUI; }
void liftClose() { gLiftUI = false; }
void liftGo(int fl) {
    gLiftUI = false;
    fl = std::clamp(fl, 1, HT_FLOORS + 1);
    if (fl - 1 == gHFloor) return;
    gLiftTo = fl - 1; gLiftT = 0.8f;
    snd::play(snd::DOOR_CLOSE, 0.45f);
}
float liftFade() { return gLiftT > 0 ? std::clamp(1.0f - std::fabs(gLiftT - 0.4f) / 0.4f, 0.0f, 1.0f) : 0.0f; }
int roomNo(int fl, int n) { return fl * 100 + n; }
static bool roomOk(int fl, int n) { return fl >= 2 && fl <= HT_FLOORS + 1 && n >= 1 && n <= HT_ROOMS; }
bool roomOwned(int fl, int n) { return roomOk(fl, n) && (gRooms[(fl - 2) * HT_ROOMS + n - 1] || gRentUntil[(fl - 2) * HT_ROOMS + n - 1] > gNow); }
int roomsOwned() { int c = 0; for (int i = 0; i < HT_FLOORS * HT_ROOMS; i++) c += gRooms[i] || gRentUntil[i] > gNow; return c; }
long long roomUntil(int fl, int n) { return roomOk(fl, n) ? gRentUntil[(fl - 2) * HT_ROOMS + n - 1] : 0; }
int roomClass(int fl, int n) { int sd, j; roomSlot(n, sd, j); return sd < 0 ? 0 : fl >= HT_FLOORS + 1 ? 2 : 1; }
const char* roomClassName(int c) { return c == 0 ? "Эконом" : c == 1 ? "Бизнес" : "Президентский"; }
// цена: вид на море дороже, чем выше - тем дороже, угловые с окном в торце - ещё дороже
// цена за сутки: эконом - вид на остров, бизнес - балкон и море (чем выше, тем дороже, угловые ещё дороже), президентский - весь шестой этаж с видом на море
long long roomPrice(int fl, int n) {
    if (!roomOk(fl, n)) return 0;
    int sd, j; roomSlot(n, sd, j);
    const int c = roomClass(fl, n);
    double p = c == 0 ? 4200.0 + 300.0 * (fl - 2) : c == 1 ? 9500.0 + 700.0 * (fl - 2) : 36000.0;
    if (c >= 1 && (j == 0 || j == HT_ROW - 1)) p *= 1.15;
    return (long long)(p / 100.0 + 0.5) * 100LL;
}
static std::string dayClock(long long m) { return TextFormat("12:00, день %d", (int)(m / 1440)); }
bool rentRoom(Shop& shop, int fl, int n) {
    if (!roomOk(fl, n)) return false;
    const int idx = (fl - 2) * HT_ROOMS + n - 1;
    if (gRooms[idx]) { shop.notify(TextFormat("Номер %d выкуплен вами раньше и остаётся вашим", roomNo(fl, n)), 4.0f); return false; }
    const long long price = roomPrice(fl, n);
    if (shop.money < price) { shop.notify(TextFormat("Сутки в номере %d стоят %s ₽ — не хватает денег", roomNo(fl, n), money(price).c_str()), 5.0f); snd::play(snd::WRONG, 0.5f); return false; }
    const bool ext = gRentUntil[idx] > gNow;
    gRentUntil[idx] = ext ? gRentUntil[idx] + 1440 : (gNow / 1440 + 1) * 1440 + 720;      // выезд - в полдень
    shop.money -= price; snd::play(snd::COIN, 0.7f); shop.save();
    shop.notify(TextFormat(ext ? "Номер %d (%s) продлён: −%s ₽, выезд — в %s" : "Номер %d (%s) снят: −%s ₽, выезд — в %s. Дверь открыта, в номере можно спать",
                           roomNo(fl, n), roomClassName(roomClass(fl, n)), money(price).c_str(), dayClock(gRentUntil[idx]).c_str()), 8.0f);
    return true;
}
// подсказки в отеле: лифт, двери номеров, кровать в своём номере, стойка портье
static void hotelPrompt(const Layout& L, float hf, float hr, int& act, int& arg) {
    if (gLiftT > 0) return;
    if (std::fabs(hr - HT_LIFT_R) < 1.4f && hf > -HT_COR - 0.1f && hf < 1.0f && std::fabs(hf) < L.hotelHD) {
        act = 5; gPrompt = gLiftUI ? "лифт: выберите этаж" : TextFormat("лифт (вы на %d этаже): выбрать этаж", gHFloor + 1);
        return;
    }
    if (gHFloor == 0) {
        if (std::hypot(hf + 3.5f, hr + 9.0f) < 2.4f) { act = 8; gPrompt = "портье: узнать про номера"; }
        return;
    }
    const float cw = HT_COR + 0.16f;
    for (int n = 1; n <= HT_ROOMS; n++) {
        int sd, j; roomSlot(n, sd, j);
        const float r0 = -L.hotelHW + j * HT_SLOT;
        const bool mine = roomOwned(gHFloor + 1, n);
        if (!mine) {
            if (std::fabs(hf) < HT_COR && (hf >= 0) == (sd > 0) && std::fabs(hr - (r0 + 1.0f)) < 0.95f) {
                act = 6; arg = n;
                gPrompt = TextFormat("номер %d · %s, %s: снять на сутки за %s ₽", roomNo(gHFloor + 1, n), roomClassName(roomClass(gHFloor + 1, n)), sd > 0 ? "балкон и вид на море" : "вид на остров", money(roomPrice(gHFloor + 1, n)).c_str());
                return;
            }
        } else {
            if (!gRooms[gHFloor * HT_ROOMS - HT_ROOMS + n - 1] && std::fabs(hf) < HT_COR && (hf >= 0) == (sd > 0) && std::fabs(hr - (r0 + 1.0f)) < 0.95f) {
                act = 6; arg = n;
                gPrompt = TextFormat("номер %d ваш до %s · продлить на сутки за %s ₽", roomNo(gHFloor + 1, n), dayClock(roomUntil(gHFloor + 1, n)).c_str(), money(roomPrice(gHFloor + 1, n)).c_str());
                return;
            }
            const Furn& bed = HROOM[2];
            float bf = sd * (cw + (bed.f0 + bed.f1) * 0.5f), br = r0 + bed.r0 - 0.5f;
            if (std::hypot(hf - bf, hr - br) < 1.5f) { act = 7; arg = n; gPrompt = "лечь спать до утра"; return; }
        }
    }
}

// ---------------------------------------------------------------- прокат
// шаг 5.58: пятый вид - подводная лодка (ходит по поверхности и под водой до самого дна)
static const char* VEH_NAME[5] = {"электрокар", "скутер", "моторная лодка", "яхта", "подводная лодка"};
static const char* VEH_ACC[5] = {"электрокар", "скутер", "моторную лодку", "яхту", "подводную лодку"};
static const int VEH_PRICE[5] = {1500, 900, 3000, 15000, 25000};
static const float VEH_VMAX[5] = {8.5f, 12.5f, 10.0f, 7.5f, 6.0f}, VEH_ACCEL[5] = {3.5f, 5.0f, 2.6f, 1.3f, 1.5f}, VEH_TURN[5] = {1.5f, 1.9f, 0.95f, 0.45f, 0.6f};
static const float VEH_RAD[5] = {1.0f, 0.6f, 1.2f, 2.6f, 3.0f}, VEH_CAMD[5] = {5.5f, 4.6f, 8.5f, 20.0f, 24.0f}, VEH_CAMH[5] = {2.5f, 2.1f, 3.0f, 7.0f, 5.5f}, VEH_DRAFT[5] = {0, 0, 0.45f, 1.25f, 3.05f};
static const float SUB_TOP = SEA - 0.70f, SUB_KEEL = 2.10f;    // ось корпуса у поверхности; от оси до полозьев (шаг 5.59: лодка 16 м, по ней ходят)
static float gSubY = SUB_TOP, gSubVy = 0;
static bool gSubWalk = false; static V2 gSubL = {0, 0};        // игрок ходит по салону; где он (оси лодки: x вправо, z к носу)
static float subBob(float x, float z, float time) { return (waveH(x, z, time) - SEA) * 0.30f * std::clamp((gSubY - (SEA - 3.4f)) / 2.4f, 0.0f, 1.0f); }
const char* vehName(int kind) { return kind >= 0 && kind < 5 ? VEH_NAME[kind] : ""; }
int vehPrice(int kind) { return kind >= 0 && kind < 5 ? VEH_PRICE[kind] : 0; }
float subDepth() { return gRide >= 0 && gL.vehs[gRide].kind == VK_SUB ? std::max(0.0f, SUB_TOP - gSubY) : -1.0f; }
bool underwater(Vector3 cam, float t) { return zone(cam.x, cam.z) && cam.y < SEA + 0.8f && shore(cam.x - IX, cam.z - IZ) < 0.0f && cam.y < waveH(cam.x, cam.z, t) - 0.03f; }
// пловец ныряет: глубина глаз под водой, не глубже чем метр над дном; без команды медленно всплывает
static float gDive = 0;
float swimDive(float x, float z, float t, float dt, float move) {
    const float room = waveH(x, z, t) - ground(x - IX, z - IZ) - 1.0f;
    gDive += (move < -0.1f ? 1.6f : move > 0.1f ? -2.0f : -0.35f) * dt;
    gDive = std::clamp(gDive, 0.0f, std::max(0.0f, room));
    return gDive;
}
bool riding() { return gRide >= 0; }
// шаг 5.36: вид с места водителя. Модель остаётся (она открытая), камера - на сиденье, к ней добавляется руль
static bool gIslFP = true; static float gRideY = 0, gRideSteer = 0;
void setFirstPerson(bool on) { gIslFP = on; }
bool cabinState(cabin::State& o) {
    if (gRide < 0 || !gIslFP || (gSubWalk && gL.vehs[gRide].kind == VK_SUB)) return false;      // по салону подлодки ходят пешком: камера - сам игрок
    const VehS& s = gVS[gRide]; const int kind = gL.vehs[gRide].kind;
    // глаза - над сиденьем, на котором нарисован водитель (см. people(): SX, SY, SZ)
    static const float EX[5] = {-0.30f, 0.0f, BOAT_SX, YACHT_SX, 0.0f}, EY[5] = {1.30f, 1.52f, BOAT_SY + 0.74f, YACHT_SY + 0.74f, 0.34f}, EZ[5] = {0.05f, -0.42f, BOAT_SZ, YACHT_SZ, 5.60f};      // яхта: верхний мостик; подлодка: кресло в носовом куполе
    static const float WY[5] = {1.02f, 0, 0, 0, 0}, WZ[5] = {0.50f, 0, 0, 0, 0}, WR[5] = {0.16f, 0, 0, 0, 0};      // шаг 5.60: у готовых лодки и яхты руль свой - второй не рисуем
    o = cabin::State{};
    o.kind = cabin::OPEN; o.x = IX + s.u; o.y = gRideY; o.z = IZ + s.v; o.ang = s.ang;
    o.ex = EX[kind]; o.ey = EY[kind]; o.ez = EZ[kind]; o.wheelY = WY[kind]; o.wheelZ = WZ[kind]; o.wheelR = WR[kind];
    o.hw = (float)kind; o.steer = gRideSteer; o.speed = gSpd;
    return true;
}
int rideKind() { return gRide >= 0 ? gL.vehs[gRide].kind : -1; }
float rideKmh() { return gRide >= 0 ? std::fabs(gSpd) * 3.6f : 0.0f; }
int rented() { return gRent >= 0 ? gL.vehs[gRent].kind : -1; }

static void vehInit() {
    const Layout& L = layout();
    if (gVS.size() == L.vehs.size()) return;
    gVS.clear();
    for (const Veh& q : L.vehs) gVS.push_back({q.u, q.v, q.ang});
}
static long long nowMin(const Shop& shop) { return (long long)shop.day * 1440LL + (long long)shop.clockMin; }
static void rentEnd(Shop& shop, const char* why) {
    if (gRent < 0) return;
    vehInit();
    const Veh& h = gL.vehs[gRent];
    gVS[gRent] = {h.u, h.v, h.ang};
    gRent = -1; gRide = -1; gSpd = 0;
    if (why && *why) shop.notify(why, 6.0f);
}
static float deckDist(float u, float v) {
    float best = 1e9f;
    for (const Deck& d : gDecks) best = std::min(best, segDist(u, v, d.a, d.b) - d.hw);
    return best;
}
static V2 deckNearest(float u, float v) {
    float best = 1e9f; V2 q{u, v};
    for (const Deck& d : gDecks) {
        float dx = d.b.x - d.a.x, dz = d.b.z - d.a.z, l2 = dx * dx + dz * dz;
        float t = std::clamp(((u - d.a.x) * dx + (v - d.a.z) * dz) / l2, 0.0f, 1.0f);
        V2 p = {d.a.x + dx * t, d.a.z + dz * t};
        float dd = std::hypot(u - p.x, v - p.z);
        if (dd < best) { best = dd; float k = dd > 1e-3f ? std::min(1.0f, std::max(0.0f, d.hw - 0.5f) / dd) : 0.0f; q = {p.x + (u - p.x) * k, p.z + (v - p.z) * k}; }
    }
    return q;
}
static bool vehOk(const City& city, int idx, float u, float v) {
    struct Skip { Skip(int i) { gSkipVeh = i; } ~Skip() { gSkipVeh = -1; } } skip(idx);
    const Layout& L = gL;
    const int kind = L.vehs[idx].kind;
    for (size_t i = 0; i < gVS.size(); i++) {
        if ((int)i == idx) continue;
        if (std::hypot(gVS[i].u - u, gVS[i].v - v) < VEH_RAD[kind] + VEH_RAD[L.vehs[i].kind]) return false;
    }
    if (kind <= VK_SCOOTER) {
        float f, r;
        if (hotelLocal(IX + u, IZ + v, f, r) && std::fabs(f) < L.hotelHD + 0.5f) return false;
        if (std::fabs(u - TERM_U) < TERM_HU + 0.6f && std::fabs(v - TERM_V) < TERM_HV + 0.6f) return false;
        if (inVilla(IX + u, IZ + v)) return false;
        if (!onDeck(u, v) && ground(u, v) < -0.16f) return false;
        return !city.blocked(IX + u, IZ + v, VEH_RAD[kind]);
    }
    if (kind == VK_SUB) {                   // шаг 5.58: подлодке мешает дно под ней и вокруг, у поверхности - причалы и лодки
        if (u < -470.0f || u > 670.0f || v < -335.0f || v > 335.0f) return false;
        const float lim = gSubY - SUB_KEEL + 0.05f;
        if (ground(u, v) > lim) return false;
        for (int k = 0; k < 8; k++) { float a = k * 0.7854f; if (ground(u + std::cos(a) * 4.5f, v + std::sin(a) * 4.5f) > lim + 0.5f) return false; }
        if (gSubY < SEA - 3.2f) return true;
    } else {
    if (u < -400.0f || u > 620.0f || v < -300.0f || v > 300.0f) return false;
    if (ground(u, v) > SEA - VEH_DRAFT[kind]) return false;
    }
    if (deckDist(u, v) < (kind == VK_YACHT ? 2.2f : kind == VK_SUB ? 2.3f : 0.9f)) return false;
    for (const Floater& fl : L.floaters) if (std::hypot(fl.u - u, fl.v - v) < VEH_RAD[kind] + (fl.kind == 1 ? 3.0f : fl.kind == 0 ? 1.2f : 0.5f)) return false;
    return true;
}
static void rideCam(const City& city, In& in) {
    const VehS& s = gVS[gRide]; const int kind = gL.vehs[gRide].kind;
    float y = kind == VK_SUB ? gSubY + subBob(IX + s.u, IZ + s.v, in.time) : kind >= VK_BOAT ? SEA : floorY(IX + s.u, IZ + s.v);
    float d = VEH_CAMD[kind];
    { cabin::State cs; gRideY = y; if (cabinState(cs)) { in.player = cabin::eye(cs); in.moved = true; return; } }
    if (kind <= VK_SCOOTER) {               // камера не уходит в стену и под навес: подтягивается к машине
        struct Skip { Skip(int i) { gSkipVeh = i; } ~Skip() { gSkipVeh = -1; } } skip(gRide);
        static float dCur = 5.0f;
        float dOk = 1.6f;
        for (float t = 1.6f; t <= d + 0.01f; t += 0.4f) { if (city.blocked(IX + s.u - std::sin(in.yaw) * t, IZ + s.v + std::cos(in.yaw) * t, 1.2f)) break; dOk = t; }
        dCur += (dOk - dCur) * std::min(1.0f, in.dt * 6.0f);
        d = std::min(dCur, dOk + 0.4f);
    }
    in.player = {IX + s.u - std::sin(in.yaw) * d, y + VEH_CAMH[kind] * (0.6f + 0.4f * d / VEH_CAMD[kind]), IZ + s.v + std::cos(in.yaw) * d};
    if (kind == VK_SUB) in.player.y = std::max(in.player.y, ground(in.player.x - IX, in.player.z - IZ) + 0.7f);      // камера не уходит в дно
    in.moved = true;
}
// почасовая оплата: час оплачен вперёд, дальше списывается за каждый начатый час
static void rentTick(Shop& shop, In& in) {
    if (gRent < 0) return;
    const int kind = gL.vehs[gRent].kind;
    int guard = 0;
    while (gRent >= 0 && nowMin(shop) >= gPaidUntil && guard++ < 48) {
        if (shop.money < VEH_PRICE[kind]) {
            const bool was = gRide >= 0;
            const V2 desk = kind >= VK_BOAT ? gL.rentSea : gL.rentLand;
            rentEnd(shop, TextFormat("На следующий час проката не хватило денег: %s забрали на стоянку", VEH_ACC[kind]));
            if (was) { in.player = {IX + desk.x, 1.7f, IZ + desk.z}; in.moved = true; }
            return;
        }
        shop.money -= VEH_PRICE[kind]; gPaidUntil += 60;
        shop.notify(TextFormat("Прокат: ещё час, −%s ₽", money(VEH_PRICE[kind]).c_str()), 3.0f);
    }
}
static void rentPrompt(const Layout& L, float u, float v, int& act, int& arg) {
    vehInit();
    int best = -1; float bd = 1e9f;
    for (size_t i = 0; i < gVS.size(); i++) {
        const int kind = L.vehs[i].kind;
        float reach = kind == VK_YACHT ? 8.5f : kind == VK_SUB ? 7.0f : kind == VK_BOAT ? 4.2f : 2.4f;
        float d = std::hypot(gVS[i].u - u, gVS[i].v - v);
        if (kind == VK_SUB) d = std::hypot(gVS[i].u - std::sin(gVS[i].ang) * 5.2f - u, gVS[i].v - std::cos(gVS[i].ang) * 5.2f - v);      // шаг 5.59: в подлодку входят через люк в корме
        if (d < reach && d - reach < bd) { bd = d - reach; best = (int)i; }
    }
    if (best >= 0) {
        const int kind = L.vehs[best].kind;
        if (best == gRent) { act = 10; arg = best; gPrompt = TextFormat("сесть за руль: %s", VEH_NAME[kind]); return; }
        if (gRent < 0) { act = 9; arg = best; gPrompt = TextFormat("взять напрокат %s: %s ₽ за час", VEH_ACC[kind], money(VEH_PRICE[kind]).c_str()); return; }
    }
    if (gRent >= 0) {
        const V2 desk = L.vehs[gRent].kind >= VK_BOAT ? L.rentSea : L.rentLand;
        if (std::hypot(u - desk.x, v - desk.z) < 3.0f) { act = 11; gPrompt = TextFormat("прокат: сдать %s (заберут сами)", VEH_ACC[L.vehs[gRent].kind]); }
    } else {
        if (std::hypot(u - L.rentLand.x, v - L.rentLand.z) < 2.6f) { act = 12; gPrompt = "прокат: узнать цены"; }
        else if (std::hypot(u - L.rentSea.x, v - L.rentSea.z) < 2.6f) { act = 13; gPrompt = "морской прокат: узнать цены"; }
    }
}
static void lifeAct(const City& city, Shop& shop, In& in, int act, int arg) {
    const Layout& L = gL;
    switch (act) {
    case 5: gLiftUI = !gLiftUI; if (gLiftUI) snd::play(snd::BEEP, 0.3f); break;
    case 6: rentRoom(shop, gHFloor + 1, arg); break;
    case 7:
        if (shop.clockMin >= 20 * 60 || shop.clockMin < 7 * 60) { shop.skipNight(); shop.notify(TextFormat("Доброе утро! 7:00, номер %d. Завтрак в ресторане отеля на первом этаже", roomNo(gHFloor + 1, arg)), 5.0f); }
        else shop.notify("Спать ещё рано: ложитесь после 20:00", 4.0f);
        break;
    case 8:
        shop.notify(TextFormat("Портье: «Номера на этажах 2–6. Эконом — от %s ₽, бизнес с балконом и видом на море — от %s ₽, президентский на шестом этаже — %s ₽ за сутки. Поднимитесь на лифте и выберите любую свободную дверь»",
                               money(roomPrice(2, HT_ROW + 2)).c_str(), money(roomPrice(2, 2)).c_str(), money(roomPrice(HT_FLOORS + 1, 2)).c_str()), 10.0f);
        break;
    case 9: {
        const int kind = L.vehs[arg].kind;
        if (shop.money < VEH_PRICE[kind]) { shop.notify(TextFormat("Прокат: %s стоит %s ₽ за час — не хватает денег", VEH_NAME[kind], money(VEH_PRICE[kind]).c_str()), 4.0f); snd::play(snd::WRONG, 0.5f); break; }
        shop.money -= VEH_PRICE[kind]; gRent = arg; gPaidUntil = nowMin(shop) + 60; snd::play(snd::COIN, 0.6f);
        shop.notify(TextFormat("Напрокат: %s, −%s ₽ за первый час. %s", VEH_NAME[kind], money(VEH_PRICE[kind]).c_str(),
                               kind == VK_SUB ? (plat::touch ? "За рулём: погружение и всплытие — кнопки ▼ и ▲" : "За рулём: погружение — Ctrl или Q, всплытие — пробел") : kind >= VK_BOAT ? "Выйти можно у причала или на мелководье" : "Сдать — оставить на стоянке проката"), 7.0f);
    }   // и сразу за руль
    // fallthrough
    case 10:
        gRide = arg; gSpd = 0; gSubY = SUB_TOP; gSubVy = 0; in.yaw = 3.14159f - gVS[arg].ang; rideCam(city, in); snd::play(snd::CARDOOR, 0.6f);
        gSubWalk = L.vehs[arg].kind == VK_SUB; gSubL = {0.0f, -4.9f};      // шаг 5.59: в подлодку спускаются через люк в корме
        if (gSubWalk) shop.notify("Вы спустились в подводную лодку. Кресло рулевого — в носу, под стеклянным куполом", 7.0f);
        break;
    case 11: rentEnd(shop, "Прокат: транспорт сдан, спасибо!"); snd::play(snd::BEEP, 0.4f); break;
    case 12: shop.notify(TextFormat("Прокат: электрокар %s ₽/час, скутер %s ₽/час. Подойдите к машине на площадке", money(VEH_PRICE[0]).c_str(), money(VEH_PRICE[1]).c_str()), 6.0f); break;
    case 13: shop.notify(TextFormat("Морской прокат: моторная лодка %s ₽/час, яхта %s ₽/час, подводная лодка %s ₽/час. Все стоят у причала — подойдите и садитесь", money(VEH_PRICE[2]).c_str(), money(VEH_PRICE[3]).c_str(), money(VEH_PRICE[4]).c_str()), 8.0f); break;
    }
}
// за рулём: газ и руль - клавишами движения, выход - кнопкой действия
static void driveUpdate(const City& city, Shop& shop, In& in) {
    const Layout& L = gL;
    VehS& s = gVS[gRide];
    const Veh& home = L.vehs[gRide];
    const int kind = home.kind;
    const bool water = kind >= VK_BOAT;
    const float dt = std::min(in.dt, 0.05f);
    const bool afoot = kind == VK_SUB && gSubWalk;       // шаг 5.59: игрок ходит по салону - лодка стоит на месте и держит глубину
    const float mvF = afoot ? 0.0f : in.moveF, mvR = afoot ? 0.0f : in.moveR, mvU = afoot ? 0.0f : in.moveU;
    // скорость
    float target = mvF > 0.05f ? VEH_VMAX[kind] * std::min(1.0f, mvF) : mvF < -0.05f ? -VEH_VMAX[kind] * 0.3f : 0.0f;
    float acc = (target == 0.0f || target * gSpd < 0) ? VEH_ACCEL[kind] * (water ? 0.8f : 2.2f) : VEH_ACCEL[kind];
    if (gSpd < target) gSpd = std::min(target, gSpd + acc * dt); else gSpd = std::max(target, gSpd - acc * dt);
    // руль: поворот зависит от хода; назад - руль наоборот
    float grip = std::clamp(std::fabs(gSpd) / (water ? 2.5f : 2.0f), 0.0f, 1.0f) * (gSpd < 0 ? -1.0f : 1.0f);
    float dAng = -mvR * VEH_TURN[kind] * grip * dt;
    gRideSteer += (std::clamp(mvR, -1.0f, 1.0f) - gRideSteer) * std::min(1.0f, dt * 6.0f);
    s.ang += dAng; in.yaw -= dAng;
    if (kind == VK_SUB) {                   // шаг 5.58: глубина. Лодка не опускается ниже чем полозьями на дно и не поднимается выше поверхности
        gSubVy += (std::clamp(mvU, -1.0f, 1.0f) * 1.8f - gSubVy) * std::min(1.0f, dt * 2.5f);
        float lo = ground(s.u, s.v) + SUB_KEEL;
        for (int k = 0; k < 8; k++) { float a = k * 0.7854f; lo = std::max(lo, ground(s.u + std::cos(a) * 4.5f, s.v + std::sin(a) * 4.5f) + SUB_KEEL - 0.5f); }
        const float ny = std::clamp(gSubY + gSubVy * dt, std::min(lo, SUB_TOP), SUB_TOP);
        if (ny != gSubY + gSubVy * dt) gSubVy *= 0.5f;
        gSubY = ny;
    }
    float nu = s.u + std::sin(s.ang) * gSpd * dt, nv = s.v + std::cos(s.ang) * gSpd * dt;
    if (vehOk(city, gRide, nu, nv)) { s.u = nu; s.v = nv; }
    else if (vehOk(city, gRide, nu, s.v)) { s.u = nu; gSpd *= 0.9f; }
    else if (vehOk(city, gRide, s.u, nv)) { s.v = nv; gSpd *= 0.9f; }
    else gSpd *= -0.2f;
    rideCam(city, in);
    if (kind == VK_SUB) {                   // шаг 5.59: по лодке ходят. Кресло - в носу под куполом, трап к люку - в корме
        if (!gSubWalk) {
            gPrompt = "встать из кресла и пройти в салон";
            if (in.act) { gSubWalk = true; gSubL = {0.0f, 4.7f}; snd::play(snd::DOOR_CLOSE, 0.4f); }
            return;
        }
        const float ca = std::cos(s.ang), sa = std::sin(s.ang);
        const float wx = std::sin(in.yaw) * in.moveF + std::cos(in.yaw) * in.moveR, wz = -std::cos(in.yaw) * in.moveF + std::sin(in.yaw) * in.moveR;
        const float k = 1.7f * dt / std::max(1.0f, std::hypot(in.moveF, in.moveR));
        const float nx = gSubL.x + (wx * ca - wz * sa) * k, nz = gSubL.z + (wx * sa + wz * ca) * k;
        auto ok = [](float x, float z) { return (z >= -3.05f && z <= 4.95f && std::fabs(x) <= 0.60f) || (z >= -3.80f && z <= -3.0f && std::fabs(x) <= 0.22f) || (z >= -5.20f && z <= -3.75f && std::fabs(x) <= 0.27f); };
        if (ok(nx, nz)) gSubL = {nx, nz}; else if (ok(nx, gSubL.z)) gSubL.x = nx; else if (ok(gSubL.x, nz)) gSubL.z = nz;
        in.player = {IX + s.u + gSubL.x * ca + gSubL.z * sa, gSubY + subBob(IX + s.u, IZ + s.v, in.time) + 0.55f, IZ + s.v - gSubL.x * sa + gSubL.z * ca}; in.moved = true;
        if (gSubL.z > 4.2f) {
            gPrompt = "сесть в кресло и вести лодку";
            if (in.act) { gSubWalk = false; in.yaw = 3.14159f - s.ang; rideCam(city, in); snd::play(snd::DOOR_CLOSE, 0.4f); }
            return;
        }
        if (gSubL.z > -4.4f) return;        // выйти можно только по трапу в корме
    }
    V2 out{0, 0}; bool can = false;
    if (!water) {
        for (float sg : {-1.0f, 1.0f, 0.0f}) {
            float ou = sg == 0.0f ? s.u - std::sin(s.ang) * 2.0f : s.u + std::cos(s.ang) * sg * -1.4f, ov = sg == 0.0f ? s.v - std::cos(s.ang) * 2.0f : s.v - std::sin(s.ang) * sg * -1.4f;
            if (!city.blocked(IX + ou, IZ + ov, 0.3f)) { out = {ou, ov}; can = true; break; }
        }
    } else {
        float reach = kind == VK_SUB ? 9.5f : kind >= VK_YACHT ? 6.5f : 3.6f;
        if (kind == VK_SUB && gSubY < SUB_TOP - 0.4f) can = false;
        else if (deckDist(s.u, s.v) < reach) { out = deckNearest(s.u, s.v); can = true; }
        else if (kind == VK_BOAT && ground(s.u, s.v) > SEA - 0.95f) {             // лодка у берега: шаг в воду по колено
            for (float d = 1.0f; d < 9.0f && !can; d += 1.0f) for (int k = 0; k < 8 && !can; k++) { float a = k * 0.7854f, ou = s.u + std::cos(a) * d, ov = s.v + std::sin(a) * d;
                if (ground(ou, ov) > SEA - 0.5f && !city.blocked(IX + ou, IZ + ov, 0.3f)) { out = {ou, ov}; can = true; } }
        }
    }
    const bool nearHome = std::hypot(s.u - home.u, s.v - home.v) < (water ? 30.0f : 14.0f);
    gPrompt = !can ? (kind == VK_SUB ? (gSubY < SUB_TOP - 0.4f ? "трап к люку: чтобы выйти, всплывите и подойдите к пирсу" : "трап к люку: чтобы выйти, подойдите к пирсу") : "чтобы выйти, причальте к пирсу или подойдите к берегу") : nearHome ? TextFormat("выйти и сдать %s", VEH_ACC[kind]) : TextFormat("выйти (%s останется за вами)", VEH_NAME[kind]);
    if (in.act && std::fabs(gSpd) < 3.0f) {
        if (!can) { shop.notify(kind == VK_SUB ? "Подводной лодке нужен причал: всплывите и подойдите к пирсу" : kind == VK_YACHT ? "Яхте нужен причал: подойдите к пирсу" : "Здесь не выйти: подойдите к причалу или к берегу", 4.0f); return; }
        gRide = -1; gSpd = 0; gSubWalk = false;
        in.player = {IX + out.x, floorY(IX + out.x, IZ + out.z) + 1.7f, IZ + out.z}; in.moved = true;
        snd::play(snd::CARDOOR, 0.6f);
        if (nearHome) rentEnd(shop, TextFormat("Прокат: %s сдан", VEH_NAME[kind]));
        else shop.notify(TextFormat("%s ждёт вас здесь. Прокат идёт: %s ₽ за каждый час", kind == VK_SUB ? "Подводная лодка" : kind == VK_YACHT ? "Яхта" : kind == VK_BOAT ? "Лодка" : kind == VK_CART ? "Электрокар" : "Скутер", money(VEH_PRICE[kind]).c_str()), 6.0f);
    } else if (in.act) shop.notify("Сначала остановитесь", 2.5f);
}
void debugRide(int idx, Shop& shop) {
    vehInit();
    if (idx < 0 || idx >= (int)gVS.size()) return;
    gRent = idx; gRide = idx; gSpd = 0; gSubY = SUB_TOP; gSubVy = 0; gSubWalk = false; gPaidUntil = nowMin(shop) + 60;
}
void debugSubWalk(float x, float z) { gSubWalk = true; gSubL = {x, z}; }
bool subInside(float o[4]) {            // игрок внутри своей подлодки (вид из салона): где она и куда смотрит
    if (gRide < 0 || gL.vehs[gRide].kind != VK_SUB || !(gIslFP || gSubWalk)) return false;
    o[0] = IX + gVS[gRide].u; o[1] = IZ + gVS[gRide].v; o[2] = std::sin(gVS[gRide].ang); o[3] = std::cos(gVS[gRide].ang);
    return true;
}
void debugRidePos(float u, float v, float ang, float depth) { if (gRide < 0) return; gVS[gRide] = {u, v, ang}; if (depth > 0) gSubY = std::max(SUB_TOP - depth, ground(u, v) + SUB_KEEL); }
void debugRooms() { gRooms.set(); }
void debugLift() { gLiftUI = true; }
