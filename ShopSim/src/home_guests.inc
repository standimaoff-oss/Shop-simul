// ShopSim - шаг 5.63 (IDEAS 38): гости в своём жилье. Включается в hall.cpp (пространство имён hall) после home_api.inc.
// Хозяин зовёт соседей (G или кнопка «Гости»): они по одному входят в дверь, проходят в большую комнату, встают кружком,
// машут, поворачиваются к хозяину, когда тот рядом, а через полтора игровых часа (или по второму нажатию) уходят.
// Первый раз в каждом жилье - новоселье: каждый гость приносит конверт. Гости живут только пока игрок в этом жилье,
// в сохранение идёт лишь счёт вечеров и день последнего (строка party в файле квартир).
// Все координаты - в осях подъезда, как у мебели.
namespace {

const float GUEST_CELL = 0.12f, GUEST_PAD = 0.28f;
const int GUEST_TREAT = 700;                         // угощение на одного гостя, ₽
const float GUEST_STAY_MIN = 90.0f;                  // сколько гости сидят, игровых минут

struct Guest {
    int sex = 0, phase = 0;                          // phase: 0 ждёт за дверью, 1 идёт к месту, 2 стоит, 3 идёт к двери, 4 ушёл
    unsigned look = 1; bool old = false;
    float wait = 0, x = 0, z = 0, ang = 0, t = 0, wave = 0, sx = 0, sz = 0, fx = 0, fz = 0;      // fx, fz - куда смотрит, стоя на месте
    long long gift = 0;
    std::vector<float> px, pz; size_t seg = 0;       // путь от двери к месту (точки поворота)
};
struct Party {
    bool on = false, leaving = false, first = false, told = false;
    int home = -1, day = 0;
    float endMin = 0, ex = 0, ez = 0, cx = 0, cz = 0, plx = 0, plz = 0; bool plNear = false;
    long long gifts = 0;
    std::vector<Guest> g;
} gParty;

struct GuestGrid {
    float x0 = 0, z0 = 0; int w = 0, h = 0;
    std::vector<unsigned char> ok; std::vector<int> par;
    int cell(float x, float z) const {
        const int i = (int)std::floor((x - x0) / GUEST_CELL), j = (int)std::floor((z - z0) / GUEST_CELL);
        return i < 0 || j < 0 || i >= w || j >= h ? -1 : j * w + i;
    }
    float cx(int c) const { return x0 + (c % w + 0.5f) * GUEST_CELL; }
    float cz(int c) const { return z0 + (c / w + 0.5f) * GUEST_CELL; }
    bool at(float x, float z) const { const int c = cell(x, z); return c >= 0 && ok[(size_t)c]; }
    bool reach(int c) const { return c >= 0 && par[(size_t)c] >= 0; }
} gGG;

// можно ли гостю стоять в точке: внутри комнаты не ближе 28 см к стене, либо в дверном проходе; не в мебели и не в камине
bool guestWalkable(const Home& H, float x, float z) {
    bool in = false;
    for (int i = 0; i < 5 && !in; i++) {
        const HRoom& r = HROOMS[i];
        in = x > r.x0 + GUEST_PAD && x < r.x1 - GUEST_PAD && z > r.z0 + GUEST_PAD && z < r.z1 - GUEST_PAD;
    }
    for (size_t i = 0; i < gKeep.size() && !in; i++) {           // проходы в дверях: по ширине проёма - только середина
        HRect k = gKeep[i];
        const float w = k.x1 - k.x0, d = k.z1 - k.z0;
        if (w < d) { const float s = std::clamp(w * 0.5f - 0.13f, 0.0f, 0.22f); k.x0 += s; k.x1 -= s; }
        else { const float s = std::clamp(d * 0.5f - 0.13f, 0.0f, 0.22f); k.z0 += s; k.z1 -= s; }
        in = x > k.x0 && x < k.x1 && z > k.z0 && z < k.z1;
    }
    if (!in) return false;
    if (houseNow()) for (const HRect& s : gSolids) if (x > s.x0 - GUEST_PAD && x < s.x1 + GUEST_PAD && z > s.z0 - GUEST_PAD && z < s.z1 + GUEST_PAD) return false;
    for (const HItem& it : H.items) if (hSolid(it) && hPointIn(hBox(it), x, z, GUEST_PAD)) return false;
    return true;
}

// сетка проходимости первого этажа жилья и поиск в ширину от входной двери
bool guestGrid(const Home& H, float& ex, float& ez) {
    GuestGrid& G = gGG;
    float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    for (int i = 0; i < 5; i++) { x0 = std::min(x0, HROOMS[i].x0); z0 = std::min(z0, HROOMS[i].z0); x1 = std::max(x1, HROOMS[i].x1); z1 = std::max(z1, HROOMS[i].z1); }
    for (const HRect& k : gKeep) { x0 = std::min(x0, k.x0); z0 = std::min(z0, k.z0); x1 = std::max(x1, k.x1); z1 = std::max(z1, k.z1); }
    G.x0 = x0; G.z0 = z0; G.w = std::max(1, (int)std::ceil((x1 - x0) / GUEST_CELL)); G.h = std::max(1, (int)std::ceil((z1 - z0) / GUEST_CELL));
    G.ok.assign((size_t)G.w * G.h, 0); G.par.assign((size_t)G.w * G.h, -1);
    for (int c = 0; c < G.w * G.h; c++) G.ok[(size_t)c] = guestWalkable(H, G.cx(c), G.cz(c));
    if (gKeep.empty()) return false;
    // вход: свободная клетка, ближайшая к середине площадки перед входной дверью
    const float kx = (gKeep[0].x0 + gKeep[0].x1) * 0.5f, kz = (gKeep[0].z0 + gKeep[0].z1) * 0.5f;
    int start = -1; float bd = 1.5f * 1.5f;
    for (int c = 0; c < G.w * G.h; c++) if (G.ok[(size_t)c]) {
        const float dx = G.cx(c) - kx, dz = G.cz(c) - kz, d = dx * dx + dz * dz;
        if (d < bd) { bd = d; start = c; }
    }
    if (start < 0) return false;
    ex = G.cx(start); ez = G.cz(start);
    std::vector<int> q; q.push_back(start); G.par[(size_t)start] = start;
    for (size_t qi = 0; qi < q.size(); qi++) {
        const int c = q[qi], ci = c % G.w, cj = c / G.w;
        static const int DI[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DJ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        for (int d = 0; d < 8; d++) {
            const int i = ci + DI[d], j = cj + DJ[d];
            if (i < 0 || j < 0 || i >= G.w || j >= G.h) continue;
            const int n = j * G.w + i;
            if (!G.ok[(size_t)n] || G.par[(size_t)n] >= 0) continue;
            if (d >= 4 && (!G.ok[(size_t)(cj * G.w + i)] || !G.ok[(size_t)(j * G.w + ci)])) continue;      // наискось - только если оба соседа свободны
            G.par[(size_t)n] = c; q.push_back(n);
        }
    }
    return true;
}
bool guestLine(float ax, float az, float bx, float bz) {
    const float len = std::hypot(bx - ax, bz - az);
    const int n = std::max(1, (int)std::ceil(len / 0.02f));
    const float ox = len > 1e-5f ? -(bz - az) / len * 0.03f : 0, oz = len > 1e-5f ? (bx - ax) / len * 0.03f : 0;      // полоса шириной 6 см: путь не задевает угол занятой клетки
    for (int i = 0; i <= n; i++) {
        const float t = (float)i / n, x = ax + (bx - ax) * t, z = az + (bz - az) * t;
        if (!gGG.at(x, z) || !gGG.at(x + ox, z + oz) || !gGG.at(x - ox, z - oz)) return false;
    }
    return true;
}
// путь от входа к клетке: цепочка клеток поиска, из которой оставлены только точки поворота
bool guestPath(int cell, std::vector<float>& px, std::vector<float>& pz) {
    px.clear(); pz.clear();
    if (!gGG.reach(cell)) return false;
    std::vector<int> chain;
    for (int c = cell, guard = 0; guard < 100000; guard++) { chain.push_back(c); if (gGG.par[(size_t)c] == c) break; c = gGG.par[(size_t)c]; }
    std::reverse(chain.begin(), chain.end());
    size_t a = 0;
    px.push_back(gGG.cx(chain[0])); pz.push_back(gGG.cz(chain[0]));
    while (a + 1 < chain.size()) {
        size_t b = chain.size() - 1;
        while (b > a + 1 && !guestLine(gGG.cx(chain[a]), gGG.cz(chain[a]), gGG.cx(chain[b]), gGG.cz(chain[b]))) b--;
        px.push_back(gGG.cx(chain[b])); pz.push_back(gGG.cz(chain[b]));
        a = b;
    }
    return true;
}

int gGuestCand = 0;
int guestCount() { return !houseNow() ? 3 : gHL.tier >= 2 ? 5 : 4; }
bool guestsHere() { return gParty.on && gParty.home == gCur; }

void guestsLeave() {
    Party& P = gParty;
    if (!P.on || P.leaving) return;
    P.leaving = true;
    // первым уходит тот, кто ближе к двери
    std::vector<int> ord;
    for (int i = 0; i < (int)P.g.size(); i++) ord.push_back(i);
    std::sort(ord.begin(), ord.end(), [&](int a, int b) { return std::hypot(P.g[(size_t)a].x - P.ex, P.g[(size_t)a].z - P.ez) < std::hypot(P.g[(size_t)b].x - P.ex, P.g[(size_t)b].z - P.ez); });
    for (size_t k = 0; k < ord.size(); k++) {
        Guest& g = P.g[(size_t)ord[k]];
        if (g.phase == 0) { g.phase = 4; continue; }             // ещё не вошёл - не придёт
        if (g.phase == 1) {                                        // шёл к месту - разворачивается с того отрезка, где был
            g.seg = g.seg > 0 ? g.seg - 1 : 0; g.phase = 3; g.wait = 0.4f * k; g.t = 0;
            continue;
        }
        g.phase = 3; g.seg = g.px.empty() ? 0 : g.px.size() - 1; g.wait = 0.6f + 1.9f * k; g.t = 0;
    }
}

// позвать гостей; пустая строка - всё в порядке, иначе причина отказа
std::string guestsStart(Home& H, std::string& hello) {
    Party& P = gParty;
    if (!gShop || gCur < 0) return "Гостей можно позвать только к себе домой";
    if (P.on) return "Гости уже здесь";
    const float m = gShop->clockMin;
    if (m < 10 * 60 || m > 21 * 60) return "Гостей зовут с 10:00 до 21:00";
    if (H.partyDay == gShop->day) return "Сегодня гости уже были — позовите завтра";
    const int n = guestCount();
    const long long cost = (long long)GUEST_TREAT * n;
    if (gShop->money < cost) return TextFormat("На угощение для %d гостей нужно %s ₽", n, fmtMoney(cost));
    float ex = 0, ez = 0;
    if (!guestGrid(H, ex, ez)) return "Гостям не войти: освободите место у входной двери";
    // места: свободные клетки большой комнаты с запасом в одну клетку, не в дверных проходах; первое - ближе к середине, остальные - кружком
    // Если в большой комнате тесно, остальные встают на кухне и в прихожей (cand2).
    const HRoom& R = HROOMS[1];
    std::vector<int> cand, cand2;
    for (int c = 0; c < gGG.w * gGG.h; c++) {
        if (!gGG.reach(c)) continue;
        const float x = gGG.cx(c), z = gGG.cz(c);
        int room = -1;
        for (int i = 0; i < 3 && room < 0; i++) { const HRoom& q = HROOMS[i]; if (x > q.x0 + 0.45f && x < q.x1 - 0.45f && z > q.z0 + 0.45f && z < q.z1 - 0.45f) room = i; }
        if (room < 0) continue;
        bool free = true;
        for (int dj = -1; dj <= 1 && free; dj++) for (int di = -1; di <= 1 && free; di++) free = gGG.at(x + di * GUEST_CELL, z + dj * GUEST_CELL);
        for (size_t k = 0; k < gKeep.size() && free; k++) free = !(x > gKeep[k].x0 - 0.15f && x < gKeep[k].x1 + 0.15f && z > gKeep[k].z0 - 0.15f && z < gKeep[k].z1 + 0.15f);
        if (free) (room == 1 ? cand : cand2).push_back(c);
    }
    gGuestCand = (int)cand.size();
    if (cand.empty()) return "Гостям негде встать: освободите место в большой комнате";
    // середина кружка: свободная клетка, вокруг которой больше всего свободного места (ближе к середине комнаты - при равенстве)
    const float rcx = (R.x0 + R.x1) * 0.5f, rcz = (R.z0 + R.z1) * 0.5f;
    int best = cand[0]; float bs = -1e9f;
    for (int c : cand) {
        const float x = gGG.cx(c), z = gGG.cz(c);
        int room = 0;
        for (int k = 0; k < 12; k++) { const float a = k * (2 * PI / 12); if (gGG.at(x + std::sin(a) * 0.85f, z + std::cos(a) * 0.85f)) room++; }
        const float s = room * 1.0f - std::hypot(x - rcx, z - rcz) * 0.6f;
        if (s > bs) { bs = s; best = c; }
    }
    const float ccx = gGG.cx(best), ccz = gGG.cz(best);
    std::vector<int> spots;
    unsigned rnd = (unsigned)gCur * 2654435761u + (unsigned)gShop->day * 40503u + 17u;
    auto rn = [&]() { rnd = rnd * 1664525u + 1013904223u; return (rnd >> 8) & 0xFFFFu; };
    for (int pass = 0; pass < 3 && (int)spots.size() < n; pass++) {
        const float rmin = pass == 0 ? 0.55f : pass == 1 ? 0.35f : 0.0f, rmax = pass == 0 ? 1.15f : pass == 1 ? 1.9f : 99.0f, gap = pass == 2 ? 0.7f : 0.85f;
        for (int tries = 0; tries < 400 && (int)spots.size() < n; tries++) {
            const int c = cand[rn() % cand.size()];
            const float x = gGG.cx(c), z = gGG.cz(c), d = std::hypot(x - ccx, z - ccz);
            if (d < rmin || d > rmax) continue;
            bool far = true;
            for (int s : spots) if (std::hypot(gGG.cx(s) - x, gGG.cz(s) - z) < gap) far = false;
            if (far) spots.push_back(c);
        }
    }
    for (int tries = 0; tries < 600 && (int)spots.size() < n && !cand2.empty(); tries++) {         // кому не хватило места - на кухню и в прихожую
        const int c = cand2[rn() % cand2.size()];
        bool far = true;
        for (int s2 : spots) if (std::hypot(gGG.cx(s2) - gGG.cx(c), gGG.cz(s2) - gGG.cz(c)) < 0.85f) far = false;
        if (far) spots.push_back(c);
    }
    if ((int)spots.size() < std::min(n, 2)) return "Гостям негде встать: освободите место в большой комнате";
    P = Party();
    P.on = true; P.home = gCur; P.day = gShop->day; P.endMin = m + GUEST_STAY_MIN; P.ex = ex; P.ez = ez; P.cx = ccx; P.cz = ccz;
    P.first = H.parties == 0;
    for (size_t k = 0; k < spots.size(); k++) {
        Guest g;
        g.sex = (int)(rn() & 1u); g.look = 9000u + (unsigned)gCur * 31u + (unsigned)k * 977u + (rn() & 255u); g.old = rn() % 5 == 0;
        g.wait = 1.2f + 2.3f * k; g.x = ex; g.z = ez; g.sx = gGG.cx(spots[k]); g.sz = gGG.cz(spots[k]);
        g.gift = P.first ? 1500 + 500 * (long long)(rn() % 5) : 0;
        if (!guestPath(spots[k], g.px, g.pz)) continue;
        // стоя смотрит: в большой комнате - в середину кружка; на кухне и в прихожей - на ближайшего соседа, а если он далеко - в середину своей комнаты
        g.fx = ccx; g.fz = ccz;
        if (hRoomAt(g.sx, g.sz) != 1) {
            const int r = std::max(0, hRoomAt(g.sx, g.sz));
            g.fx = (HROOMS[r].x0 + HROOMS[r].x1) * 0.5f; g.fz = (HROOMS[r].z0 + HROOMS[r].z1) * 0.5f;
            float bd = 2.2f;
            for (size_t j = 0; j < spots.size(); j++) if (j != k) { const float d = std::hypot(gGG.cx(spots[j]) - g.sx, gGG.cz(spots[j]) - g.sz); if (d < bd) { bd = d; g.fx = gGG.cx(spots[j]); g.fz = gGG.cz(spots[j]); } }
        }
        P.g.push_back(g);
    }
    if (P.g.empty()) { P = Party(); return "Гостям негде встать: освободите место в большой комнате"; }
    gShop->money -= (long long)GUEST_TREAT * (long long)P.g.size();
    H.parties++; H.partyDay = gShop->day;
    homeSave(); gShop->save();
    hello = P.first ? TextFormat("Новоселье! Соседи уже идут: %d человек, угощение %s ₽", (int)P.g.size(), fmtMoney((long long)GUEST_TREAT * (long long)P.g.size()))
                    : TextFormat("Гости уже идут: %d человек, угощение %s ₽", (int)P.g.size(), fmtMoney((long long)GUEST_TREAT * (long long)P.g.size()));
    return "";
}

std::string guestsToggle(Home& H) {
    if (gParty.on && gParty.home == gCur) {
        if (gParty.leaving) return "Гости уже уходят";
        guestsLeave();
        return "Вы проводили гостей";
    }
    std::string hello;
    const std::string why = guestsStart(H, hello);
    return why.empty() ? hello : why;
}

float guestTurn(float from, float to, float maxStep) {
    float d = to - from;
    while (d > PI) d -= 2 * PI;
    while (d < -PI) d += 2 * PI;
    return from + std::clamp(d, -maxStep, maxStep);
}

// шаг гостей; lx, lz - где стоит игрок (в осях подъезда), here - игрок на этом этаже жилья
void guestsTick(float dt, float lx, float lz, bool here) {
    Party& P = gParty;
    if (!P.on) return;
    if (gCur != P.home || !gShop) { P = Party(); return; }                     // игрок вышел из жилья - вечер кончился
    P.plx = lx; P.plz = lz; P.plNear = here;
    if (!P.leaving && (gShop->day != P.day || gShop->clockMin >= P.endMin)) { guestsLeave(); hToast("Гости расходятся: спасибо за вечер!", 4.0f); }
    int standing = 0, gone = 0;
    for (Guest& g : P.g) {
        g.t += dt;
        const float sp = ppl::walkSpeed(g.sex);
        if (g.phase == 0) {
            g.wait -= dt;
            if (g.wait <= 0) { g.phase = 1; g.seg = 1; g.x = P.ex; g.z = P.ez; g.t = 0; if (g.px.size() > 1) g.ang = std::atan2(g.px[1] - g.x, g.pz[1] - g.z); }
        } else if (g.phase == 1 || g.phase == 3) {
            if (g.phase == 3 && g.wait > 0) { g.wait -= dt; if (g.wait <= 0) g.t = 0; continue; }
            float left = sp * dt;
            for (int guard = 0; guard < 64 && left > 0; guard++) {
                const bool fwd = g.phase == 1;
                if (fwd ? g.seg >= g.px.size() : false) break;
                const float tx = g.px[g.seg], tz = g.pz[g.seg], d = std::hypot(tx - g.x, tz - g.z);
                if (d > 1e-4f) g.ang = guestTurn(g.ang, std::atan2(tx - g.x, tz - g.z), 7.0f * dt);
                if (d > left) { g.x += (tx - g.x) / d * left; g.z += (tz - g.z) / d * left; left = 0; break; }
                g.x = tx; g.z = tz; left -= d;
                if (fwd) { g.seg++; if (g.seg >= g.px.size()) break; }
                else { if (g.seg == 0) { g.phase = 4; break; } g.seg--; }
            }
            if (g.phase == 1 && g.seg >= g.px.size()) {
                g.phase = 2; g.t = 0; g.wave = ppl::clipLen(g.sex, ppl::CLIP_WAVE);
                if (g.gift > 0) { gShop->money += g.gift; P.gifts += g.gift; }
            }
        } else if (g.phase == 2) {
            standing++;
            if (g.wave > 0) g.wave -= dt;
            // лицом к середине кружка; к хозяину - когда он рядом
            float tx = g.fx, tz = g.fz;
            if (P.plNear && std::hypot(P.plx - g.x, P.plz - g.z) < 2.4f) { tx = P.plx; tz = P.plz; }
            if (std::hypot(tx - g.x, tz - g.z) > 0.15f) g.ang = guestTurn(g.ang, std::atan2(tx - g.x, tz - g.z), 2.6f * dt);
        } else gone++;
    }
    if (!P.told && !P.leaving && standing == (int)P.g.size()) {
        P.told = true;
        if (P.first && P.gifts > 0) { hToast(TextFormat("Гости в сборе. На новоселье подарили конверты: +%s ₽", fmtMoney(P.gifts)), 5.5f); gShop->save(); }
        else hToast("Гости в сборе. G — проводить", 4.0f);
    }
    if (gone == (int)P.g.size()) P = Party();
}

// отладка: "guests" - позвать гостей и дождаться, пока встанут (для снимков); "party" - самопроверка GUESTTEST
bool guestsDebug(const std::string& cmd, Home& H) {
    H.owned = true; H.parties = 0; H.partyDay = -1; gFeet = floorY(gOpenFloor);
    gParty = Party();
    const long long m0 = gShop->money = 100000;
    gShop->clockMin = 12 * 60;
    std::string hello, h2;
    const std::string why = guestsStart(H, hello);
    if (cmd == "guests") {
        for (int i = 0; i < 1600 && gParty.on; i++) guestsTick(0.05f, -100, -100, false);
        for (Guest& g : gParty.g) g.wave = 0.0f;
        if (!why.empty()) printf("GUESTS: %s\n", why.c_str());
        return true;
    }
    const int n = (int)gParty.g.size();
    int arrived = 0, inRoom = 0, clash = 0, cPath = 0, cWalk = 0, cNear = 0, left = 0, again = 0, sameDay = 0;
    const int cand = gGuestCand;
    long long gifts = 0;
    float tIn = 0, tOut = 0;
    std::string bad = why.empty() ? "" : " " + why;
    if (why.empty()) {
        for (const Guest& g : gParty.g) for (size_t k = 1; k < g.px.size(); k++) if (!guestLine(g.px[k - 1], g.pz[k - 1], g.px[k], g.pz[k])) cPath++;      // путь не идёт сквозь стены и мебель
        for (int i = 0; i < 2400 && gParty.on; i++) {
            guestsTick(0.05f, -100, -100, false); tIn += 0.05f;
            bool all = true;
            for (const Guest& g : gParty.g) { if (g.phase != 2) all = false; if ((g.phase == 1 || g.phase == 2) && !gGG.at(g.x, g.z)) cWalk++; }      // каждый шаг - по свободному месту
            if (all) break;
        }
        for (size_t a = 0; a < gParty.g.size(); a++) {
            const Guest& g = gParty.g[a];
            if (g.phase == 2) arrived++;
            { const int r = hRoomAt(g.x, g.z); if (r >= 0 && r <= 2) inRoom++; }
            for (size_t b = a + 1; b < gParty.g.size(); b++) if (std::hypot(g.x - gParty.g[b].x, g.z - gParty.g[b].z) < 0.6f) cNear++;                   // никто не стоит вплотную
        }
        gifts = gParty.gifts;
        if (gShop->money != m0 - (long long)GUEST_TREAT * n + gifts) bad += " money";
        if (gifts < 1500LL * n) bad += " gifts";
        again = !guestsStart(H, h2).empty();                           // пока гости здесь, вторых не позвать
        guestsLeave();
        for (int i = 0; i < 2400 && gParty.on; i++) {
            guestsTick(0.05f, -100, -100, false); tOut += 0.05f;
            for (const Guest& g : gParty.g) if (g.phase == 3 && !gGG.at(g.x, g.z)) cWalk++;
        }
        left = gParty.on ? 0 : n;
        sameDay = !guestsStart(H, h2).empty() && !gParty.on;           // в тот же день второй раз не зовут
        H.partyDay = -1;
        if (!guestsStart(H, h2).empty() || gParty.first) bad += " second";      // на другой день - можно, но уже без подарков
        gParty = Party();
        homeSave(); if (!homeLoad() || homeOf(gCur).parties != 2) bad += " save";
    }
    clash = cPath + cWalk + cNear;
    const bool ok = bad.empty() && n >= 2 && arrived == n && inRoom == n && clash == 0 && left == n && again && sameDay;
    printf("GUESTTEST home=%d guests=%d of %d (places %d) arrived=%d in_room=%d gifts=%lld clash=%d/%d/%d left=%d again=%d same_day=%d (%.0f s in, %.0f s out)%s %s\n",
           gCur, n, guestCount(), cand, arrived, inRoom, gifts, cPath, cWalk, cNear, left, again, sameDay, tIn, tOut, bad.c_str(), ok ? "PASS" : "FAIL");
    return true;
}

}  // namespace

// люди этого кадра: гости в открытом жилье
void guestsCollect(std::vector<ppl::Inst>& out) {
    const Party& P = gParty;
    if (!P.on || P.home != gCur || gCur < 0) return;
    for (const Guest& g : P.g) {
        if (g.phase == 0 || g.phase == 4) continue;
        ppl::Inst in;
        in.pos = toWorld(g.x, floorY(gOpenFloor), g.z);
        const float dx = std::sin(g.ang), dz = std::cos(g.ang);                // куда смотрит - из осей подъезда в мировые
        in.ang = std::atan2(gF.r.x * dx + gF.f.x * dz, gF.r.z * dx + gF.f.z * dz);
        in.sex = g.sex; in.look = g.look; in.old = g.old; in.inside = true;
        const bool walk = g.phase == 1 || (g.phase == 3 && g.wait <= 0);
        in.clip = in.clip2 = walk ? ppl::CLIP_WALK : (g.phase == 2 && g.wave > 0) ? ppl::CLIP_WAVE : ppl::CLIP_IDLE;
        in.t = in.t2 = g.t + (walk ? 0.0f : (float)(g.look % 7u) * 0.37f); in.blend = 1;
        out.push_back(in);
    }
}
int guestsCount() { return gParty.on && gParty.home == gCur ? (int)gParty.g.size() : 0; }
