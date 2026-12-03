// ShopSim - шаг 5.56: игра по локальной сети (включается в main.cpp). Сеть - в net.cpp, здесь - что с пакетами делает игра:
// другие игроки стоят в мире как люди с именем над головой, их машины и автобусы ездят по нашим улицам, в их машину
// можно сесть пассажиром, в их автобус - войти на остановке. Город у всех одинаковый, поэтому передаются только координаты.
// Прохожие, поток машин, товар и мебель у каждого свои: по сети они не передаются.
namespace mp {

struct Peer {
    net::Packet p;
    double seen = 0;
    bool init = false;
    Vector3 pos{0, 0, 0}; float yaw = 0;             // сглаженное положение человека
    float cx = 0, cz = 0, cyaw = 0, spin = 0;        // машина
    float bx = 0, bz = 0, byaw = 0;                  // автобус
    float animT = 0;
    int puppet = -1;                                 // номер его автобуса среди наших машин
    struct PCar { std::string model; float x, z, ang; };
    std::vector<PCar> cars;                          // шаг 5.57: все его машины (те, что стоят)
};
static std::vector<Peer> gPeers;
static std::vector<std::string> gNews;               // сообщения игроку («Аня в игре»)
static bool gOn = false;
static double gSendT = 0;
static uint32_t gPaxHost = 0;                        // едем пассажиром в машине этого игрока
static bool gForcedWeather = false;
static std::string gName;
// шаг 5.57: что ещё общее - все машины игрока, вид его магазинов и жилья, переводы денег
struct Sent { unsigned hash = 0; double t = -100; int gone = 0; };
static std::map<int, Sent> gLotSent, gHomeSent;
static std::map<unsigned long long, unsigned> gGotHash;      // (от кого, вид и номер) -> хэш применённого текста
static std::vector<uint32_t> gGone;                   // игроки, которые вышли: их магазины и жильё освободить
struct Pay { uint32_t to = 0, tx = 0; long long amt = 0; double t0 = 0, last = 0; std::string name; };
static std::vector<Pay> gPays;
static std::vector<unsigned long long> gPayGot;       // уже зачисленные переводы (от кого, номер): повтор не зачисляется
static double gCarsT = 0, gStateT = 0;
static bool gResend = false;
static int gStat[6] = {0, 0, 0, 0, 0, 0};             // принято: машины, магазины, жильё, переводы, подтверждения; отправлено посылок
static unsigned fnv(const std::string& s) { unsigned h = 2166136261u; for (unsigned char c : s) { h ^= c; h *= 16777619u; } return h ? h : 1u; }

static const char* NAMES[] = {"Игрок", "Аня", "Борис", "Вера", "Гриша", "Даша", "Егор", "Женя", "Зоя", "Илья", "Катя", "Лёша", "Маша", "Никита", "Оля", "Паша",
                              "Рита", "Саша", "Таня", "Юра", "Яна", "Макс", "Соня", "Тимур"};
static const int NAME_COUNT = (int)(sizeof NAMES / sizeof NAMES[0]);

static bool on() { return gOn; }
static int count() { return (int)gPeers.size(); }
static int gVoiceIn = 0;
static std::string gVoiceWho; static double gVoiceT = -10;      // шаг 5.58: кто сейчас говорит в голосовом чате
static const char* voiceWho() { return GetTime() - gVoiceT < 0.6 ? gVoiceWho.c_str() : ""; }
static Peer* find(uint32_t id) { for (Peer& q : gPeers) if (q.p.id == id) return &q; return nullptr; }
static float angDiff(float a, float b) { float d = std::fmod(a - b + PI, 2 * PI); if (d < 0) d += 2 * PI; return d - PI; }

static bool start(const std::string& name, int port) {
    gName = name;
    gOn = net::start(name, port);
    gPeers.clear(); gPaxHost = 0; gSendT = 0;
    return gOn;
}
static void stop() {
    for (Peer& q : gPeers) if (q.puppet >= 0) traffic::busPuppetDrop(q.p.id);
    gPeers.clear(); gPaxHost = 0;
    traffic::busLend(-1);
    if (gForcedWeather) { env::force(-1); env::S.left = 20; gForcedWeather = false; }
    net::stop(); gOn = false;
}

// отправить свой пакет (15 раз в секунду), принять чужие, сгладить движение
static void tick(net::Packet& me, float dt) {
    if (!gOn) return;
    const double now = GetTime();
    if (now - gSendT > 1.0 / 15.0) { gSendT = now; net::send(me); }
    net::Packet in[64];
    const int n = net::poll(in, 64);
    for (int i = 0; i < n; i++) {
        Peer* q = find(in[i].id);
        if (!q) {
            if (gPeers.size() >= 15) continue;
            gPeers.push_back(Peer{}); q = &gPeers.back();
            gNews.push_back(std::string(in[i].name[0] ? in[i].name : "Игрок") + " в игре");
            gResend = true;                                   // новому игроку - сразу всё своё
        } else if ((int32_t)(in[i].seq - q->p.seq) <= 0 && in[i].seq + 1000 > q->p.seq) continue;      // старый или повторный пакет (одна рассылка приходит по двум адресам)
        q->p = in[i]; q->seen = now;
    }
    for (size_t i = 0; i < gPeers.size();) {
        Peer& q = gPeers[i];
        if (now - q.seen > 4.0) {
            gNews.push_back(std::string(q.p.name[0] ? q.p.name : "Игрок") + " вышел из игры");
            if (q.puppet >= 0) traffic::busPuppetDrop(q.p.id);
            if (gPaxHost == q.p.id) gPaxHost = 0;
            gGone.push_back(q.p.id);
            gPeers.erase(gPeers.begin() + (long)i);
            continue;
        }
        const float age = (float)std::min(0.25, now - q.seen);
        const Vector3 tp = {q.p.x, q.p.y, q.p.z};
        const float jump = Vector3Distance(tp, q.pos);
        if (!q.init || jump > 12.0f) { q.pos = tp; q.yaw = q.p.yaw; q.cx = q.p.cx; q.cz = q.p.cz; q.cyaw = q.p.cyaw; q.bx = q.p.bx; q.bz = q.p.bz; q.byaw = q.p.byaw; q.init = true; }
        const float k = std::min(1.0f, dt * 12.0f);
        q.pos = Vector3Lerp(q.pos, tp, k);
        q.yaw += angDiff(q.p.yaw, q.yaw) * k;
        if (q.p.carOn) {                               // машина: между пакетами едет вперёд с той же скоростью
            const float tx = q.p.cx + std::sin(q.p.cyaw) * q.p.cv * age, tz = q.p.cz + std::cos(q.p.cyaw) * q.p.cv * age;
            if (std::hypot(tx - q.cx, tz - q.cz) > 15.0f) { q.cx = tx; q.cz = tz; q.cyaw = q.p.cyaw; }
            q.cx += (tx - q.cx) * k; q.cz += (tz - q.cz) * k; q.cyaw += angDiff(q.p.cyaw, q.cyaw) * k;
            q.spin += q.p.cv * dt / 0.31f;
        }
        if (q.p.busOn) {
            const float tx = q.p.bx + std::sin(q.p.byaw) * q.p.bv * age, tz = q.p.bz + std::cos(q.p.byaw) * q.p.bv * age;
            if (std::hypot(tx - q.bx, tz - q.bz) > 20.0f) { q.bx = tx; q.bz = tz; q.byaw = q.p.byaw; }
            q.bx += (tx - q.bx) * k; q.bz += (tz - q.bz) * k; q.byaw += angDiff(q.p.byaw, q.byaw) * k;
        }
        q.animT += dt * (q.p.speed > 0.3f ? std::clamp(q.p.speed / 1.4f, 0.6f, 2.2f) : 1.0f);
        i++;
    }
}

// автобусы других игроков - в общий список машин; их можно ждать на остановке и входить
static void puppets() {
    for (Peer& q : gPeers) {
        if (q.p.busOn) q.puppet = traffic::busPuppet(q.p.id, q.bx, q.bz, q.byaw, q.p.bv, (q.p.flags & 1) != 0);
        else if (q.puppet >= 0) { traffic::busPuppetDrop(q.p.id); q.puppet = -1; }
    }
}
// чей это автобус (0 - не из сети или его хозяин пропал)
static uint32_t busOwner(int bus) { if (bus >= 0) for (const Peer& q : gPeers) if (q.puppet == bus && q.p.busOn) return q.p.id; return 0; }
// кто-то из сети едет в автобусе, который веду я
static bool ridersOf(uint32_t me) { for (const Peer& q : gPeers) if (q.p.veh == net::V_BUS && q.p.host == me) return true; return false; }

// люди: myBus - автобус, в котором еду я (или -1), busHost - кто его ведёт
// кто летит тем же рейсом (салон самолёта рисуется отдельным слоем поверх мира, людей в нём нет - поэтому только имена)
static std::string jetMates(int flight) {
    std::string s;
    for (const Peer& q : gPeers) if (q.p.veh == net::V_JET && q.p.place == flight) { if (!s.empty()) s += ", "; s += q.p.name; }
    return s;
}

static void collect(std::vector<ppl::Inst>& out, int myZone, int myPlace, int myBus, uint32_t busHost, Vector3 cam) {
    for (const Peer& q : gPeers) {
        const net::Packet& p = q.p;
        ppl::Inst in;
        if (p.veh == net::V_BUS) {
            if (myBus < 0 || p.host != busHost) continue;                    // снаружи пассажиров не видно: стёкла автобуса непрозрачные
            in.pos = traffic::busPoint(myBus, p.lx, p.ly, p.lz);
            const traffic::BusState b = traffic::busState(myBus);
            in.ang = p.sit ? b.yaw : q.yaw;
            in.clip = in.clip2 = p.sit ? ppl::CLIP_SIT : (p.speed > 0.3f ? ppl::CLIP_WALK : ppl::CLIP_IDLE);
            in.inside = false;
        } else if (p.veh != net::V_NONE) continue;                            // в машине, в самолёте, на прокатном транспорте
        else {
            if ((p.zone == net::Z_HALL || p.zone == net::Z_BANK || p.zone == net::Z_AIR) && !(myZone == p.zone && myPlace == p.place)) continue;
            if (Vector3Distance(q.pos, cam) > 220.0f) continue;
            in.pos = q.pos; in.ang = q.yaw;
            in.clip = in.clip2 = p.sit ? ppl::CLIP_SIT : (p.speed > 0.3f ? ppl::CLIP_WALK : ppl::CLIP_IDLE);
            in.inside = p.zone != net::Z_STREET;
        }
        in.sex = (p.look >> 3) & 1; in.look = p.look | 1u;
        if (p.look & 0x80000000u) { in.av = p.look; in.av2 = (unsigned)p.pad0 | ((unsigned)p.pad1 << 8); in.sex = (p.look >> 30) & 1; in.look = (p.id * 2654435761u) | 1u; }      // шаг 5.57: внешность из редактора
        in.t = in.t2 = q.animT; in.blend = 1;
        out.push_back(in);
    }
}

// машины других игроков
static void submitCars(bool dark) {
    for (const Peer& q : gPeers) {
        // шаг 5.57: все его машины, которые стоят (та, на которой он ездит, приходит в основном пакете - её здесь пропускаем)
        for (size_t j = 0; j < q.cars.size(); j++) {
            if (q.p.carOn && (int)j == (int)q.p.pad3 - 1) continue;
            const Peer::PCar& c = q.cars[j];
            bool mine = false;                                                // на этом же месте стоит моя машина (у всех новая игра начинается одинаково)
            for (int o = 0; o < own::count(); o++) if (std::hypot(own::car(o).x - c.x, own::car(o).z - c.z) < 1.6f) mine = true;
            if (!mine) traffic::ownSubmit(traffic::typeByName(c.model.c_str()), c.x, c.z, c.ang, 0.0f, false);
        }
        if (!q.p.carOn) continue;
        if (q.p.id == gPaxHost) continue;                                     // в ней сидим сами: вместо модели рисуется салон
        traffic::ownSubmit(traffic::typeByName(q.p.cmodel), q.cx, q.cz, q.cyaw, q.spin, dark || (q.p.flags & 2));
    }
}
static int blockers(traffic::Blocker* bl, int nb, int max) {
    for (const Peer& q : gPeers) {
        if (nb >= max) break;
        if (q.p.carOn) bl[nb++] = {q.cx, q.cz, 2.3f};
        for (size_t j = 0; j < q.cars.size() && nb < max - 1; j++) if (!(q.p.carOn && (int)j == (int)q.p.pad3 - 1)) bl[nb++] = {q.cars[j].x, q.cars[j].z, 2.3f};
        else if (q.p.veh == net::V_NONE && q.p.zone == net::Z_STREET) bl[nb++] = {q.pos.x, q.pos.z, 0.45f};
    }
    return nb;
}

// ---- пассажир в машине другого игрока
static Peer* nearCar(Vector3 player, float r) {
    Peer* best = nullptr; float bd = r;
    for (Peer& q : gPeers) {
        if (!q.p.carOn || q.p.veh != net::V_CAR || std::fabs(q.p.cv) > 1.5f) continue;
        const float d = std::hypot(q.cx - player.x, q.cz - player.z);
        if (d < bd) { bd = d; best = &q; }
    }
    return best;
}
static bool paxState(cabin::State& o) {
    Peer* q = gPaxHost ? find(gPaxHost) : nullptr;
    if (!q || !q->p.carOn) return false;
    traffic::SaleCar T;
    if (!traffic::typeInfo(traffic::typeByName(q->p.cmodel), T)) { T.hw = 0.9f; T.hl = 2.1f; T.h = 1.45f; }
    o = cabin::State{};
    o.kind = cabin::CAR; o.x = q->cx; o.y = 0; o.z = q->cz; o.ang = q->cyaw;
    o.hw = T.hw; o.hl = T.hl; o.h = std::max(1.25f, T.h);
    o.z0k = 0.03f; o.rear = 1.7f; o.side = -1.0f;
    o.speed = q->p.cv; o.vmax = 40;
    return true;
}
static bool paxOn() { Peer* q = gPaxHost ? find(gPaxHost) : nullptr; return q && q->p.carOn && q->p.veh == net::V_CAR; }
static void paxLeave(Vector3& player) {
    Peer* q = gPaxHost ? find(gPaxHost) : nullptr;
    if (q) { player.x = q->cx + std::cos(q->cyaw) * -1.7f; player.z = q->cz - std::sin(q->cyaw) * -1.7f; player.y = 1.7f; }     // выходим справа от машины
    gPaxHost = 0;
}

// время суток и погода: общие, их задаёт игрок с наименьшим id (у остальных часы плавно догоняют, назад не идут)
static bool master(uint32_t me, float& clockMin, int& weather) {
    const Peer* m = nullptr;
    for (const Peer& q : gPeers) if (q.p.id < me && (!m || q.p.id < m->p.id)) m = &q;
    if (!m) return false;
    clockMin = m->p.clockMin; weather = m->p.weather;
    return true;
}

// подписи над головами и над машинами
static void drawTags(const Matrix& vpm, Vector3 cam, int SW, int SH, int myZone, int myPlace, int myBus, uint32_t busHost) {
    for (const Peer& q : gPeers) {
        const net::Packet& p = q.p;
        Vector3 w;
        if (p.veh == net::V_BUS) {
            if (myBus >= 0 && p.host == busHost) { w = traffic::busPoint(myBus, p.lx, p.ly + (p.sit ? 1.45f : 1.95f), p.lz); }
            else if (p.busOn) w = {q.bx, 3.5f, q.bz};
            else continue;
        } else if (p.veh == net::V_CAR && p.carOn) { if (p.id == gPaxHost) continue; w = {q.cx, 1.9f, q.cz}; }
        else if (p.veh != net::V_NONE) continue;
        else {
            if ((p.zone == net::Z_HALL || p.zone == net::Z_BANK || p.zone == net::Z_AIR) && !(myZone == p.zone && myPlace == p.place)) continue;
            w = {q.pos.x, q.pos.y + (p.sit ? 1.45f : 1.95f), q.pos.z};
        }
        const float d = Vector3Distance(w, cam);
        if (d > 160.0f) continue;
        const float cx = vpm.m0 * w.x + vpm.m4 * w.y + vpm.m8 * w.z + vpm.m12, cy = vpm.m1 * w.x + vpm.m5 * w.y + vpm.m9 * w.z + vpm.m13, cw = vpm.m3 * w.x + vpm.m7 * w.y + vpm.m11 * w.z + vpm.m15;
        if (cw < 0.2f) continue;
        const float sx = (cx / cw * 0.5f + 0.5f) * SW, sy = (0.5f - cy / cw * 0.5f) * SH;
        const float fs = std::clamp(17.0f - d * 0.05f, 11.0f, 17.0f) * std::clamp(SH / 720.0f, 0.8f, 1.6f);
        const char* nm = p.name[0] ? p.name : "Игрок";
        const Vector2 sz = MeasureTextEx(gFontBold, nm, fs, 0);
        const Rectangle r = {sx - sz.x / 2 - 8, sy - sz.y - 6, sz.x + 16, sz.y + 6};
        if (r.x + r.width < 0 || r.x > SW || r.y + r.height < 0 || r.y > SH) continue;
        DrawRectangleRounded(r, 0.5f, 6, {16, 60, 110, 200});
        text(nm, r.x + 8, r.y + 3, fs, {255, 255, 255, 255}, true, false);
    }
}
static void drawMini(float x0, float y0, float size, float R, Vector3 c) {
    const float sc = size / (2 * R);
    for (const Peer& q : gPeers) {
        const float wx = q.p.carOn && q.p.veh == net::V_CAR ? q.cx : q.p.veh == net::V_BUS && q.p.busOn ? q.bx : q.pos.x, wz = q.p.carOn && q.p.veh == net::V_CAR ? q.cz : q.p.veh == net::V_BUS && q.p.busOn ? q.bz : q.pos.z;
        float dx = (wx - c.x) * sc, dy = (wz - c.z) * sc; const float lim = size * 0.5f - 5;
        if (std::fabs(dx) > lim || std::fabs(dy) > lim) { const float m = std::max(std::fabs(dx), std::fabs(dy)); dx *= lim / m; dy *= lim / m; }
        const Vector2 pt = {x0 + size * 0.5f + dx, y0 + size * 0.5f + dy};
        DrawCircleV(pt, 5.5f, {255, 255, 255, 255}); DrawCircleV(pt, 4.0f, {30, 120, 220, 255});
    }
}
static std::string info() {
    std::string s = net::info() + TextFormat(" peers=%d", (int)gPeers.size());
    for (const Peer& q : gPeers) s += TextFormat(" [%s zone=%d veh=%d at %.1f,%.1f,%.1f car=%d bus=%d puppet=%d]", q.p.name, q.p.zone, q.p.veh, q.pos.x, q.pos.y, q.pos.z, q.p.carOn, q.p.busOn, q.puppet);
    return s;
}


// ---- шаг 5.57: общий мир. Раз в секунду-две сверяем, что из своего изменилось, и рассылаем; принимаем чужое
static void pay(Shop& shop, uint32_t to, long long amt) {
    Peer* q = find(to);
    jobs::NetState& N = jobs::net();
    if (!gOn || !q || amt <= 0 || amt > shop.money) { N.status = "Перевод не отправлен: игрока нет в сети"; return; }
    Pay p; p.to = to; p.amt = amt; p.t0 = GetTime(); p.last = -1; p.name = q->p.name;
    p.tx = (uint32_t)(GetTime() * 1000.0) ^ ((uint32_t)GetRandomValue(1, 0x7FFFFFFF) << 1) ^ (uint32_t)gPays.size(); if (!p.tx) p.tx = 1;
    shop.money -= amt; gPays.push_back(p); N.sentCount++;
    N.status = std::string("Отправляю ") + fmtMoney(amt) + " ₽ игроку " + p.name + "…";
    shop.save();
}
static void sync(Shop& shop, int liveCar) {
    if (!gOn) return;
    const double now = GetTime();
    const uint32_t myId = net::myId();
    jobs::NetState& N = jobs::net();
    for (uint32_t id : gGone) {
        shop.netDrop(id); hall::netHomeDrop(id);
        for (auto it = gGotHash.begin(); it != gGotHash.end();) { if ((uint32_t)(it->first >> 32) == id) it = gGotHash.erase(it); else ++it; }
    }
    gGone.clear();
    if (gResend) { gResend = false; gCarsT = 0; for (auto& kv : gLotSent) kv.second.t = now - 5.4; for (auto& kv : gHomeSent) kv.second.t = now - 5.4; }
    if (!gPeers.empty()) {
        if (now - gCarsT > 2.0) {                               // машины
            gCarsT = now;
            std::string s;
            for (int i = 0; i < own::count() && i < 24; i++) { const own::Car& c = own::car(i); s += TextFormat("%s %.2f %.2f %.3f\n", c.model.c_str(), c.x, c.z, c.ang); }
            net::sendBlob(net::B_CARS, 0, (uint32_t)(liveCar + 1), s); gStat[5]++;
        }
        if (now - gStateT > 0.6) {                              // магазины и жильё: при изменении - сразу, иначе раз в 6 с
            gStateT = now;
            for (size_t i = 0; i < shop.lots.size(); i++) {
                if (shop.lots[i].state == 0) continue;
                const std::string t = shop.netLot((int)i);
                if (t.empty()) continue;
                Sent& S = gLotSent[(int)i]; S.gone = 0;
                const unsigned h = fnv(t);
                if ((h != S.hash && now - S.t > 1.0) || now - S.t > 6.0) { S.hash = h; S.t = now; net::sendBlob(net::B_LOT, 0, (uint32_t)i, t); gStat[5]++; }
            }
            for (auto it = gLotSent.begin(); it != gLotSent.end();) {       // помещение освободили: трижды говорим об этом
                if (it->first < (int)shop.lots.size() && shop.lots[it->first].state != 0) { ++it; continue; }
                net::sendBlob(net::B_LOTFREE, 0, (uint32_t)it->first, "free");
                if (++it->second.gone >= 3) it = gLotSent.erase(it); else ++it;
            }
            std::map<int, bool> have;
            for (int k = 0; k < 16; k++) {
                int ent = -1; std::string t;
                if (!hall::netHomeText(k, ent, t)) break;
                have[ent] = true;
                Sent& S = gHomeSent[ent]; S.gone = 0;
                const unsigned h = fnv(t);
                if ((h != S.hash && now - S.t > 1.0) || now - S.t > 6.0) { S.hash = h; S.t = now; net::sendBlob(net::B_HOME, 0, (uint32_t)ent, t); gStat[5]++; }
            }
            for (auto it = gHomeSent.begin(); it != gHomeSent.end();) {
                if (have.count(it->first)) { ++it; continue; }
                net::sendBlob(net::B_HOMEFREE, 0, (uint32_t)it->first, "free");
                if (++it->second.gone >= 3) it = gHomeSent.erase(it); else ++it;
            }
        }
    }
    // переводы: повторяем, пока получатель не подтвердит; через 5 с без ответа деньги возвращаются
    for (size_t i = 0; i < gPays.size();) {
        Pay& p = gPays[i];
        if (now - p.t0 > 5.0) {
            shop.money += p.amt;
            N.status = std::string("Игрок ") + p.name + " не ответил: " + fmtMoney(p.amt) + " ₽ вернулись";
            shop.notify(N.status, 5.0f); shop.save();
            gPays.erase(gPays.begin() + (long)i); continue;
        }
        if (now - p.last > 0.4) { p.last = now; net::sendBlob(net::B_PAY, p.to, p.tx, TextFormat("%lld", p.amt)); gStat[5]++; }
        i++;
    }
    net::Blob bl[32];
    const int n = net::pollBlob(bl, 32);
    for (int i = 0; i < n; i++) {
        const net::Blob& b = bl[i];
        Peer* q = find(b.from);
        const std::string who = q && q->p.name[0] ? q->p.name : "Игрок";
        if (b.type == net::B_VOICE) { voice::feed(b.from, b.data); gVoiceWho = who; gVoiceT = GetTime(); if (gVoiceIn++ < 3) { printf("NETVOICE from=%s bytes=%d\n", who.c_str(), (int)b.data.size()); fflush(stdout); } continue; }      // шаг 5.58: голос
        const unsigned long long hk = ((unsigned long long)b.from << 32) | ((unsigned long long)b.type << 24) | (b.key & 0xFFFFFFu);
        if (b.type == net::B_CARS) {
            if (!q) continue;
            q->cars.clear();
            std::istringstream ss(b.data); std::string m; float x, z, a;
            while (ss >> m >> x >> z >> a && q->cars.size() < 24) q->cars.push_back({m, x, z, a});
            gStat[0]++;
        } else if (b.type == net::B_LOT) {
            if (!q) continue;                                   // сначала должен прийти обычный пакет: из него имя
            const unsigned h = fnv(b.data + who);
            if (gGotHash[hk] == h) continue;
            if (shop.netApply((int)b.key, b.from, who, b.data)) { gGotHash[hk] = h; gStat[1]++; }
        } else if (b.type == net::B_LOTFREE) { shop.netDrop(b.from, (int)b.key); gGotHash.erase(((unsigned long long)b.from << 32) | ((unsigned long long)net::B_LOT << 24) | (b.key & 0xFFFFFFu)); }
        else if (b.type == net::B_HOME) {
            if (!q) continue;
            const unsigned h = fnv(b.data + who);
            if (gGotHash[hk] == h) continue;
            if (hall::netHomeApply((int)b.key, b.from, who, b.data)) { gGotHash[hk] = h; gStat[2]++; }
        } else if (b.type == net::B_HOMEFREE) { hall::netHomeDrop(b.from, (int)b.key); gGotHash.erase(((unsigned long long)b.from << 32) | ((unsigned long long)net::B_HOME << 24) | (b.key & 0xFFFFFFu)); }
        else if (b.type == net::B_PAY) {
            if (b.to != myId) continue;
            const unsigned long long id = ((unsigned long long)b.from << 32) | b.key;
            bool seen = false;
            for (unsigned long long g : gPayGot) seen = seen || g == id;
            const long long amt = atoll(b.data.c_str());
            if (!seen && amt > 0 && amt <= 2000000000LL) {
                gPayGot.push_back(id); if (gPayGot.size() > 400) gPayGot.erase(gPayGot.begin(), gPayGot.begin() + 200);
                shop.money += amt; gStat[3]++;
                N.status = std::string("Получено ") + fmtMoney(amt) + " ₽ от игрока " + who;
                shop.notify(who + " перевёл вам " + fmtMoney(amt) + " ₽", 6.0f);
                snd::play(snd::CASH, 0.7f); shop.save();
            }
            net::sendBlob(net::B_ACK, b.from, b.key, "ok");     // подтверждаем и повторный: первое подтверждение могло потеряться
        } else if (b.type == net::B_ACK) {
            for (size_t k = 0; k < gPays.size(); k++) if (gPays[k].to == b.from && gPays[k].tx == b.key) {
                N.status = std::string("Переведено ") + fmtMoney(gPays[k].amt) + " ₽ игроку " + gPays[k].name;
                shop.notify(N.status, 5.0f); snd::play(snd::CASH, 0.6f);
                gPays.erase(gPays.begin() + (long)k); gStat[4]++;
                break;
            }
        }
    }
    N.on = true; N.peers.clear();
    for (const Peer& q : gPeers) N.peers.push_back({q.p.id, q.p.name[0] ? q.p.name : "Игрок"});
}
static void syncStop(Shop& shop) {                             // сеть выключили: чужое убрать, неотправленные переводы вернуть
    shop.netDrop(0); hall::netHomeDrop(0);
    for (const Pay& p : gPays) shop.money += p.amt;
    gPays.clear(); gLotSent.clear(); gHomeSent.clear(); gGotHash.clear(); gGone.clear();
    jobs::NetState& N = jobs::net(); N.on = false; N.peers.clear();
}
}  // namespace mp
