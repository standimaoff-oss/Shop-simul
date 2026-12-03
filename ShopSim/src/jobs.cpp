// ShopSim - шаг 5.9: телефон и подработка
#include "jobs.h"
#include "city.h"
#include "shop.h"
#include "render.h"
#include "plat.h"
#include "ui_theme.h"
#include "traffic.h"
#include "car.h"
#include "hall.h"
#include "models.h"
#include "snd.h"
#include "env.h"
#include "island.h"
#include "berlin.h"
#include "beijing.h"
#include "swiss.h"
#include "homes.h"
#include "people.h"
#include "raymath.h"
#include <map>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <sstream>
#include <ctime>
#include <cstdio>

namespace jobs {

namespace {

enum { J_POSTER = 0, J_COURIER = 1, J_FLYER = 2, J_CLEAN = 3 };

struct Spot { float x, z; };
struct Job {
    int type = 0;
    std::string title, who, where;
    std::vector<Spot> pts;
    std::vector<char> done;
    int pay = 0;
    float minutes = 0;          // срок в игровых минутах
    float hold = 1.5f;          // сколько секунд держать действие на каждой точке
    int state = 0;              // 0 свободен, 1 выполняется, 2 сдан, 3 сорван
};

const City* gCity = nullptr;
std::vector<Spot> gEnt, gBins;
struct Pick { Spot s; std::string name; };
std::vector<Pick> gPick;

std::vector<Job> gOffers;
int gOffersDay = -1;
int gActive = -1;
double gDeadline = 0;           // день * 1440 + минуты
float gHold = 0;
int gNear = -1;                 // точка, у которой стоит игрок
bool gOpen = false;
float gRating = 3.0f;
int gDone = 0;
long long gEarned = 0;
float gScroll = 0;
Rectangle gActRect = {0, 0, 0, 0};
Vector3 gPlayer = {0, 0, 0};
float gYaw = 0;
float gBlink = 0;

struct Rnd {
    unsigned s;
    explicit Rnd(unsigned seed) : s(seed * 2654435761u + 12345u) {}
    unsigned u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (u() & 0xFFFFFF) / 16777216.0f; }
    int i(int a, int b) { return a + (int)(u() % (unsigned)(b - a + 1)); }
};

double nowMin(const Shop& shop) { return shop.day * 1440.0 + shop.clockMin; }
float dist(Spot a, Spot b) { return std::hypot(a.x - b.x, a.z - b.z); }

std::string streetAt(Spot s) {
    const Road* r = gCity ? gCity->nearestNamedRoad(s.x, s.z, 140.0f) : nullptr;
    return r ? r->name : std::string("во дворах");
}

float routeLen(const std::vector<Spot>& p) {            // длина обхода "к ближайшей"
    if (p.size() < 2) return 0;
    std::vector<char> used(p.size(), 0);
    size_t cur = 0; used[0] = 1;
    float len = 0;
    for (size_t n = 1; n < p.size(); n++) {
        float best = 1e9f; size_t bi = 0;
        for (size_t k = 0; k < p.size(); k++) if (!used[k]) { float d = dist(p[cur], p[k]); if (d < best) { best = d; bi = k; } }
        len += best; used[bi] = 1; cur = bi;
    }
    return len;
}

int round10(float v) { return (int)std::lround(v / 10.0f) * 10; }

// несколько точек из набора рядом с центром
bool pickCluster(const std::vector<Spot>& src, Rnd& r, int n, float radius, float minGap, std::vector<Spot>& out) {
    if (src.size() < (size_t)n) return false;
    for (int tryN = 0; tryN < 12; tryN++) {
        Spot c = src[r.u() % src.size()];
        std::vector<Spot> near;
        for (const Spot& s : src) if (dist(s, c) < radius) near.push_back(s);
        for (size_t k = near.size(); k > 1; k--) std::swap(near[k - 1], near[r.u() % k]);
        out.clear();
        for (const Spot& s : near) {
            bool ok = true;
            for (const Spot& o : out) if (dist(s, o) < minGap) { ok = false; break; }
            if (ok) out.push_back(s);
            if ((int)out.size() >= n) return true;
        }
        if ((int)out.size() >= std::max(4, n * 2 / 3)) return true;
    }
    return false;
}

void makeOffers(int day) {
    gOffers.clear();
    gOffersDay = day;
    gScroll = 0;
    if (!gCity || gEnt.size() < 20) return;
    Rnd r((unsigned)day * 7919u + 17u);
    int count = gRating < 1.5f ? 2 : 4;           // с плохим рейтингом заказов меньше
    static const char* WHO_POST[] = {"Ремонт квартир", "Окна и балконы", "Интернет-провайдер", "Доставка воды", "Автошкола", "Компьютерный мастер"};
    static const char* WHO_FLY[] = {"Новая пиццерия", "Стоматология", "Фитнес-клуб", "Управляющая компания", "Кандидат в депутаты"};
    for (int k = 0; k < count; k++) {
        Job j;
        int type = (k == 0) ? J_POSTER : (k == 1) ? J_COURIER : r.i(0, 3);
        if (type == J_CLEAN && gBins.size() < 12) type = J_FLYER;
        if (type == J_COURIER && gPick.empty()) type = J_POSTER;
        j.type = type;
        float mult = 0.80f + 0.08f * gRating;
        if (type == J_POSTER || type == J_FLYER || type == J_CLEAN) {
            int n = type == J_POSTER ? r.i(7, 11) : type == J_FLYER ? r.i(10, 16) : r.i(8, 12);
            const std::vector<Spot>& src = type == J_CLEAN ? gBins : gEnt;
            if (!pickCluster(src, r, n, type == J_FLYER ? 210.0f : 170.0f, type == J_CLEAN ? 9.0f : 12.0f, j.pts)) continue;
            Spot c{0, 0};
            for (const Spot& s : j.pts) { c.x += s.x / j.pts.size(); c.z += s.z / j.pts.size(); }
            j.where = streetAt(c);
            float len = routeLen(j.pts);
            j.hold = type == J_POSTER ? 1.8f : type == J_FLYER ? 0.9f : 1.4f;
            float per = type == J_POSTER ? 120.0f + 40.0f * r.f() : type == J_FLYER ? 70.0f + 25.0f * r.f() : 95.0f + 30.0f * r.f();
            j.pay = round10((per * j.pts.size() + len * 0.55f) * mult);
            j.minutes = std::ceil(((len / 3.0f + j.pts.size() * (j.hold + 3.0f)) / 0.6f * 1.25f + 120.0f) / 10.0f) * 10.0f;
            if (type == J_POSTER) { j.title = "Расклейка объявлений"; j.who = WHO_POST[r.u() % 6]; }
            else if (type == J_FLYER) { j.title = "Листовки по подъездам"; j.who = WHO_FLY[r.u() % 5]; }
            else { j.title = "Уборка: мусор у урн"; j.who = "Управляющая компания"; }
        } else {
            const Pick& p = gPick[r.u() % gPick.size()];
            Spot to{0, 0}; bool ok = false;
            for (int t = 0; t < 40 && !ok; t++) {
                to = gEnt[r.u() % gEnt.size()];
                float d = dist(to, p.s);
                ok = d > 260.0f && d < 720.0f;
            }
            if (!ok) continue;
            float d = dist(to, p.s);
            j.pts = {p.s, to};
            j.hold = 1.2f;
            j.title = "Курьерская доставка"; j.who = "«" + p.name + "»";
            j.where = streetAt(to);
            j.pay = round10((320.0f + d * 1.25f * 1.3f) * mult);
            j.minutes = std::ceil((d * 1.3f / 3.0f / 0.6f * 1.3f + 130.0f) / 10.0f) * 10.0f;
        }
        j.done.assign(j.pts.size(), 0);
        gOffers.push_back(j);
    }
}

int doneCount(const Job& j) { int n = 0; for (char c : j.done) n += c ? 1 : 0; return n; }

// какие точки сейчас нужны: курьер идёт строго по порядку
bool wanted(const Job& j, int i) {
    if (j.done[i]) return false;
    if (j.type == J_COURIER) return i == 0 || j.done[i - 1];
    return true;
}

const char* verb(const Job& j, int i) {
    switch (j.type) {
        case J_POSTER: return "клеить объявление";
        case J_FLYER: return "разложить листовки";
        case J_CLEAN: return "собрать мусор";
        default: return i == 0 ? "забрать заказ" : "отдать заказ";
    }
}

std::string durText(float minutes) {
    int m = std::max(0, (int)std::lround(minutes));
    if (m >= 60) return TextFormat(m % 60 ? "%d ч %d мин" : "%d ч", m / 60, m % 60);
    return TextFormat("%d мин", m);
}

std::string progText(const Job& j) {
    if (j.type == J_COURIER) return j.done[0] ? "заказ у вас — отнесите по адресу" : "заберите заказ";
    return TextFormat("%d из %d", doneCount(j), (int)j.pts.size());
}

void finish(Shop& shop, bool late) {
    Job& j = gOffers[gActive];
    int pay = late ? j.pay / 2 : j.pay;
    shop.money += pay;
    gEarned += pay; gDone++;
    gRating = std::clamp(gRating + (late ? -0.25f : 0.15f), 0.0f, 5.0f);
    j.state = 2;
    shop.notify(late ? TextFormat("Заказ сдан с опозданием: +%s ₽ (половина оплаты)", fmtMoney(pay)) : TextFormat("Заказ выполнен: +%s ₽", fmtMoney(pay)), 5.0f);
    gActive = -1; gHold = 0; gNear = -1;
}

void fail(Shop& shop, bool byPlayer) {
    Job& j = gOffers[gActive];
    int n = doneCount(j), pay = 0;
    if (!byPlayer && j.type != J_COURIER && n > 0) pay = round10(j.pay * 0.6f * n / j.pts.size());      // за сделанную часть - по сниженной ставке
    shop.money += pay; gEarned += pay;
    gRating = std::clamp(gRating - (byPlayer ? 0.4f : 0.3f), 0.0f, 5.0f);
    j.state = 3;
    if (byPlayer) shop.notify("Вы отказались от заказа. Рейтинг исполнителя снижен", 4.5f);
    else shop.notify(pay > 0 ? TextFormat("Срок вышел. Заплатили только за сделанное: +%s ₽", fmtMoney(pay)) : "Срок вышел, заказ сорван", 5.0f);
    gActive = -1; gHold = 0; gNear = -1;
}

float uiK(int SH) { return std::clamp(SH / 720.0f, 0.8f, 1.7f); }
Rectangle phoneRect(int SW, int SH) {
    float k = uiK(SH), w = 318 * k, h = std::min(SH - 24.0f, 590 * k);
    return {SW - w - 14 * k, (SH - h) * 0.5f + 6 * k, w, h};
}

#include "phone_apps.inc"

}  // namespace
NetState& net() { return gNetS; }

void init(const City* city) {
    gCity = city;
    gEnt.clear(); gBins.clear(); gPick.clear();
    gOffers.clear(); gOffersDay = -1; gActive = -1; gOpen = false; gHold = 0; gNear = -1;
    gRating = 3.0f; gDone = 0; gEarned = 0;
    if (!city) return;
    for (const Obj& o : city->objs) {
        if (!city->inPlay(o.x, o.z, 25.0f)) continue;
        if (o.type == "entrance" && o.param > 0.5f) {
            // точка перед дверью: с той стороны от стены, где нет здания
            float c = std::cos(o.ang), s = std::sin(o.ang);
            for (float d : {2.4f, -2.4f, 3.6f, -3.6f}) {
                float x = o.x + c * d, z = o.z + s * d;
                if (!city->insideBuilding(x, z) && !city->blocked(x, z, 0.35f)) { gEnt.push_back({x, z}); break; }
            }
        } else if (o.type == "bin" && !city->insideBuilding(o.x, o.z)) gBins.push_back({o.x, o.z});
    }
    for (const Poi& p : city->pois) {
        if (p.name.empty() || p.name.size() > 44) continue;
        bool food = p.kind == "amenity:fast_food" || p.kind == "amenity:cafe" || p.kind == "amenity:restaurant" || p.kind == "amenity:pharmacy" ||
                    p.kind == "shop:florist" || p.kind == "shop:bakery" || p.kind == "shop:supermarket" || p.kind == "shop:convenience" || p.kind == "shop:outpost";
        if (!food) continue;
        float best = 60.0f; int bi = -1;
        for (size_t i = 0; i < gEnt.size(); i++) { float d = std::hypot(gEnt[i].x - p.x, gEnt[i].z - p.z); if (d < best) { best = d; bi = (int)i; } }
        if (bi >= 0) gPick.push_back({gEnt[bi], p.name});
    }
}

bool open() { return gOpen; }
void setOpen(bool on) { if (on && !gOpen) { gApp = 0; gSel = -1; gConfirm = 0; gCam = false; } gOpen = on; }
// шаг 5.58: камера телефона
bool camMode() { return gCam && !gOpen; }
void camClose() { gCam = false; }
bool camWant() { return gCam && gCamWant; }
void camShoot() { if (gCam) gCamWant = true; }
void camTake(Image im) { camTakeImage(im); }
float camFov(float base) { return camMode() ? 2.0f * std::atan(std::tan(base * 0.5f * DEG2RAD) / gCamZoom) * RAD2DEG : base; }
int photoCount() { picScan(); return (int)gPics.size(); }
void openApp(int app) { gOpen = true; setApp(app); }
bool wantPhoto(Vector3& eye, Vector3& at, int& key) { return photoWant(eye, at, key); }
void setPhoto(int key, RenderTexture2D rt) { photoSet(key, rt); }
void prepPhoto() { photoPrep(); }
// ключ --apptest: покупки из приложений без игрока
bool appTest(Shop& shop) {
    bool ok = true;
    makeAds(shop.day); makeEstate(shop);
    int flats = 0, prem = 0;
    int villas = 0;
    for (const Estate& e : gEst) (e.kind == 0 ? flats : e.kind == 2 ? villas : prem)++;
    printf("APPTEST ads=%d flats=%d premises=%d villas=%d money=%lld\n", (int)gAds.size(), flats, prem, villas, shop.money);
    if (gAds.empty() || !flats || !prem) ok = false;
    if (!gAds.empty()) {
        CarAd a = gAds[0];
        long long m0 = shop.money;
        bool b = own::buy(a.c);
        std::vector<traffic::SaleCar> all; traffic::saleCars(all);
        bool still = false;
        for (auto& c : all) if (c.parked == a.c.parked) still = true;
        bool again = own::buy(a.c);
        printf("APPTEST car '%s' %s price=%lld paid=%lld owned=%d on_lot=%d twice=%d addr='%s'\n", own::title(a.c.model), a.c.model.c_str(), a.price, m0 - shop.money, own::count(), (int)still, (int)again, a.addr.c_str());
        if (!b || m0 - shop.money != a.price || own::count() != 1 || still || again) ok = false;
        long long m1 = shop.money;
        if (!own::sell(0) || shop.money - m1 != a.price * 7 / 10 || own::count() != 0) { ok = false; printf("APPTEST sell failed\n"); }
    }
    for (const Estate& e : gEst) if (e.kind == 0 && !estMine(shop, e)) {
        bool poor = hall::flatBuy(e.id);                 // денег не хватает - отказ
        shop.money += e.price;
        long long m0 = shop.money;
        bool b = hall::flatBuy(e.id);
        printf("APPTEST flat ent=%d '%s' price=%lld poor=%d bought=%d paid=%lld mine=%d\n", e.id, e.addr.c_str(), e.price, (int)poor, (int)b, m0 - shop.money, (int)estMine(shop, e));
        if (poor || !b || m0 - shop.money != e.price || !estMine(shop, e)) ok = false;
        break;
    }
    for (const Estate& e : gEst) if (e.kind == 1 && !estMine(shop, e)) {
        shop.money += (long long)e.rent * 3;
        long long m0 = shop.money;
        bool b = shop.rent(e.id);
        printf("APPTEST premise %d '%s' rent=%d rented=%d paid=%lld mine=%d\n", e.id, e.addr.c_str(), e.rent, (int)b, m0 - shop.money, (int)estMine(shop, e));
        if (!b || !estMine(shop, e)) ok = false;
        break;
    }
    printf("APPTEST result=%s\n", ok ? "PASS" : "FAIL");
    return ok;
}
bool active() { return gActive >= 0; }
bool atTarget() { return gActive >= 0 && gNear >= 0; }

Rectangle phoneBtn(int SW, int SH, float rightX) {
    (void)SW; (void)SH;
    return {rightX - 36, 8, 36, 30};
}

bool uiHit(Vector2 p, int SW, int SH) {
    if (gOpen && CheckCollisionPointRec(p, phoneRect(SW, SH))) return true;
    if (gCam && !gOpen) for (const Rectangle& r : gCamBtn) if (r.width > 0 && CheckCollisionPointRec(p, r)) return true;
    if (gActRect.width > 0 && CheckCollisionPointRec(p, gActRect)) return true;
    return false;
}

void update(Shop& shop, const In& in) {
    gPlayer = in.player; gYaw = in.yaw;
    gBlink += in.dt;
    if (gOffersDay != shop.day && gActive < 0) makeOffers(shop.day);
    gNear = -1;
    gActRect = {0, 0, 0, 0};
    if (gActive < 0) { gHold = 0; return; }
    Job& j = gOffers[gActive];
    if (nowMin(shop) > gDeadline + (j.type == J_COURIER ? 240.0 : 0.0)) { fail(shop, false); return; }       // курьера ждут ещё четыре часа, но платят половину
    if (!in.walk) { gHold = 0; return; }
    float best = 2.7f;
    for (size_t i = 0; i < j.pts.size(); i++) {
        if (!wanted(j, (int)i)) continue;
        float d = std::hypot(j.pts[i].x - in.player.x, j.pts[i].z - in.player.z);
        if (d < best) { best = d; gNear = (int)i; }
    }
    if (gNear < 0) { gHold = 0; return; }
    float k = uiK(in.SH);
    gActRect = {in.SW * 0.5f - 150 * k, in.SH * 0.70f, 300 * k, (in.touch ? 52.0f : 38.0f) * k};
    bool down = (!in.touch && IsKeyDown(KEY_E) && !shop.holdingBox()) || (plat::down() && CheckCollisionPointRec(plat::pos(), gActRect));
    if (!down) { gHold = std::max(0.0f, gHold - in.dt * 2.0f); return; }
    gHold += in.dt;
    if (gHold < j.hold) return;
    gHold = 0;
    j.done[gNear] = 1;
    bool all = doneCount(j) == (int)j.pts.size();
    if (all) finish(shop, nowMin(shop) > gDeadline);
    else if (j.type == J_COURIER) shop.notify("Заказ у вас. Адрес отмечен на карте", 3.5f);
}

void drawWorld(const Matrix& vp, Vector3 cam, int SW, int SH) {
    if (gActive < 0) return;
    const Job& j = gOffers[gActive];
    float k = uiK(SH);
    for (size_t i = 0; i < j.pts.size(); i++) {
        if (!wanted(j, (int)i)) continue;
        Vector3 w = {j.pts[i].x, 2.3f, j.pts[i].z};
        float x = vp.m0 * w.x + vp.m4 * w.y + vp.m8 * w.z + vp.m12;
        float y = vp.m1 * w.x + vp.m5 * w.y + vp.m9 * w.z + vp.m13;
        float ww = vp.m3 * w.x + vp.m7 * w.y + vp.m11 * w.z + vp.m15;
        if (ww < 0.3f) continue;
        Vector2 sp = {(x / ww * 0.5f + 0.5f) * SW, (1 - (y / ww * 0.5f + 0.5f)) * SH};
        if (sp.x < -40 || sp.x > SW + 40 || sp.y < -40 || sp.y > SH + 40) continue;
        float d = std::hypot(w.x - cam.x, w.z - cam.z);
        if (d > 450.0f) continue;
        float a = d < 6.0f ? 0.55f : std::clamp(1.15f - d / 450.0f, 0.35f, 1.0f);
        float r = std::clamp(11.0f * 30.0f / std::max(12.0f, d), 5.0f, 11.0f) * k;
        Color col = j.type == J_COURIER && i > 0 ? Color{110, 210, 255, 255} : Color{255, 205, 70, 255};
        DrawPoly(sp, 4, r + 2.5f * k, 0, Fade({12, 14, 20, 255}, 0.75f * a));
        DrawPoly(sp, 4, r, 0, Fade(col, a));
        if (d > 9.0f) uiTextC(TextFormat("%d м", (int)std::lround(d)), sp.x, sp.y + r + 9 * k, 12 * k, Fade(WHITE, a), true);
    }
}

void drawMini(float x0, float y0, float size, float R, Vector3 c) {
    if (gMarkOn) {                                       // метка из приложений «Авто» и «Недвижимость»
        float sc = size / (2 * R), dx = (gMark.x - c.x) * sc, dy = (gMark.z - c.z) * sc, lim = size * 0.5f - 4;
        if (std::hypot(gMark.x - c.x, gMark.z - c.z) < 6.0f) gMarkOn = false;
        bool far = std::fabs(dx) > lim || std::fabs(dy) > lim;
        if (far) { float m = std::max(std::fabs(dx), std::fabs(dy)); dx *= lim / m; dy *= lim / m; }
        Vector2 p = {x0 + size * 0.5f + dx, y0 + size * 0.5f + dy};
        DrawCircleV(p, far ? 4.0f : 5.5f, {12, 14, 20, 230});
        DrawCircleV(p, far ? 2.8f : 4.2f, {255, 96, 96, 255});
        DrawCircleV(p, 1.4f, WHITE);
    }
    if (gActive < 0) return;
    const Job& j = gOffers[gActive];
    float sc = size / (2 * R);
    for (size_t i = 0; i < j.pts.size(); i++) {
        if (!wanted(j, (int)i)) continue;
        float dx = (j.pts[i].x - c.x) * sc, dy = (j.pts[i].z - c.z) * sc;
        float lim = size * 0.5f - 4;
        bool far = std::fabs(dx) > lim || std::fabs(dy) > lim;
        if (far) { float m = std::max(std::fabs(dx), std::fabs(dy)); dx *= lim / m; dy *= lim / m; }
        Color col = j.type == J_COURIER && i > 0 ? Color{110, 210, 255, 255} : Color{255, 205, 70, 255};
        Vector2 p = {x0 + size * 0.5f + dx, y0 + size * 0.5f + dy};
        DrawCircleV(p, far ? 3.5f : 4.5f, {12, 14, 20, 230});
        DrawCircleV(p, far ? 2.3f : 3.3f, col);
    }
}

void drawUI(Shop& shop, const In& in) {
    int SW = in.SW, SH = in.SH;
    float k = uiK(SH);
    // ---- строка задания сверху по центру и кнопка действия
    if (gActive >= 0) {
        const Job& j = gOffers[gActive];
        float left = (float)(gDeadline - nowMin(shop));
        int ni = -1; float nd = 1e9f;
        for (size_t i = 0; i < j.pts.size(); i++) {
            if (!wanted(j, (int)i)) continue;
            float d = std::hypot(j.pts[i].x - gPlayer.x, j.pts[i].z - gPlayer.z);
            if (d < nd) { nd = d; ni = (int)i; }
        }
        static const char* SHORT[] = {"Расклейка", "Курьер", "Листовки", "Уборка"};
        std::string s = TextFormat("%s: %s · %s", SHORT[j.type], progText(j).c_str(), left >= 0 ? TextFormat("осталось %s", durText(left).c_str()) : "срок вышел — половина оплаты");
        if (ni >= 0) s += TextFormat(" · %d м", (int)std::lround(nd));
        float fs = 13 * k;
        Vector2 m = uiMeasure(s.c_str(), fs, true);
        float w = m.x + 46 * k, h = 26 * k, x = SW * 0.5f - w * 0.5f, y = 8;
        ui::pill({x, y, w, h}, {10, 14, 20, 150});
        if (ni >= 0) {      // стрелка на ближайшую точку относительно взгляда
            float ang = std::atan2(j.pts[ni].x - gPlayer.x, -(j.pts[ni].z - gPlayer.z)) - gYaw;
            Vector2 c = {x + 16 * k, y + h * 0.5f}, d = {std::sin(ang), -std::cos(ang)}, r = {-d.y, d.x};
            float a = 7 * k;
            DrawTriangle({c.x + d.x * a, c.y + d.y * a}, {c.x - d.x * a * 0.7f - r.x * a * 0.7f, c.y - d.y * a * 0.7f - r.y * a * 0.7f},
                         {c.x - d.x * a * 0.7f + r.x * a * 0.7f, c.y - d.y * a * 0.7f + r.y * a * 0.7f}, {255, 205, 70, 255});
        }
        uiText(s.c_str(), x + 32 * k, y + (h - m.y) * 0.5f, fs, left >= 0 ? Color{236, 240, 246, 255} : Color{255, 170, 150, 255}, true);
        if (gNear >= 0 && gActRect.width > 0 && !gOpen) {
            Rectangle r = gActRect;
            ui::pill(r, {12, 16, 24, 205});
            float f = std::clamp(gHold / std::max(0.1f, j.hold), 0.0f, 1.0f);
            if (f > 0) DrawRectangleRounded({r.x, r.y, r.width * f, r.height}, 0.35f, 6, {70, 150, 90, 235});
            DrawRectangleRoundedLines(r, 0.35f, 6, {255, 255, 255, 60});
            std::string t = in.touch ? TextFormat("Удерживайте: %s", verb(j, gNear)) : TextFormat("Удерживайте E — %s", verb(j, gNear));
            uiTextC(t.c_str(), r.x + r.width * 0.5f, r.y + r.height * 0.5f, 15 * k, WHITE, true);
        }
    }
    if (gCam && !gOpen) { drawCam(in, k); return; }
    if (!gOpen) return;
    // ---- телефон
    Rectangle ph = phoneRect(SW, SH);
    DrawRectangleRounded({ph.x - 3 * k, ph.y - 3 * k, ph.width + 6 * k, ph.height + 6 * k}, 0.09f, 10, {70, 76, 88, 255});
    DrawRectangleRounded(ph, 0.085f, 10, {16, 18, 24, 255});
    Rectangle sc = {ph.x + 9 * k, ph.y + 26 * k, ph.width - 18 * k, ph.height - 52 * k};
    DrawRectangleRec(sc, {238, 240, 244, 255});
    DrawCircleV({ph.x + ph.width * 0.5f, ph.y + 13 * k}, 3 * k, {50, 54, 64, 255});
    DrawRectangleRounded({ph.x + ph.width * 0.5f - 34 * k, ph.y + ph.height - 15 * k, 68 * k, 4 * k}, 0.5f, 4, {90, 96, 108, 255});
    // статусная строка
    DrawRectangleRec({sc.x, sc.y, sc.width, 22 * k}, {32, 44, 66, 255});
    uiText(shop.clockText().c_str(), sc.x + 8 * k, sc.y + 4 * k, 12 * k, {225, 232, 242, 255}, false, false);
    std::string sm = TextFormat("%s ₽", fmtMoney(shop.money));
    uiText(sm.c_str(), sc.x + sc.width - uiMeasure(sm.c_str(), 12 * k).x - 8 * k, sc.y + 4 * k, 12 * k, {170, 235, 180, 255}, false, false);
    {   // полоска внизу - на главный экран
        Rectangle hb = {ph.x + ph.width * 0.5f - 50 * k, ph.y + ph.height - 24 * k, 100 * k, 22 * k};
        if (plat::pressedIn(hb)) { gApp = 0; gSel = -1; }
    }
    if (gApp != 1) { drawApps(shop, in, sc, k); return; }
    // заголовок приложения
    float y = sc.y + 22 * k;
    DrawRectangleRec({sc.x, y, sc.width, 46 * k}, {44, 98, 190, 255});
    uiText("Подработка", sc.x + 10 * k, y + 5 * k, 18 * k, WHITE, true, false);
    uiText(TextFormat("Рейтинг %.1f из 5 · выполнено %d · %s ₽", gRating, gDone, fmtMoney(gEarned)), sc.x + 10 * k, y + 27 * k, 11.5f * k, {214, 228, 250, 255}, false, false);
    Rectangle xb = {sc.x + sc.width - 34 * k, y + 6 * k, 28 * k, 28 * k};
    DrawRectangleRounded(xb, 0.3f, 6, {255, 255, 255, 40});
    uiTextC("←", xb.x + xb.width * 0.5f, xb.y + xb.height * 0.5f, 18 * k, WHITE, true);
    if (plat::pressedIn(xb)) { gApp = 0; return; }
    y += 46 * k + 8 * k;
    const Color ink = {30, 34, 44, 255}, dim = {96, 104, 120, 255};
    auto btn = [&](Rectangle r, const char* label, Color bg) {
        ui::face(r, bg);
        uiTextC(label, r.x + r.width * 0.5f, r.y + r.height * 0.5f, 13.5f * k, WHITE, true);
        return plat::pressedIn(r);
    };
    auto fit = [&](std::string s, float fs, bool bold, float maxW) {        // обрезать длинную строку с многоточием
        if (uiMeasure(s.c_str(), fs, bold).x <= maxW) return s;
        while (s.size() > 4 && uiMeasure((s + "…").c_str(), fs, bold).x > maxW) {
            while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80) s.pop_back();
            if (!s.empty()) s.pop_back();
        }
        return s + "…";
    };
    float cw = sc.width - 16 * k, cx = sc.x + 8 * k;
    if (gActive >= 0) {
        Job& j = gOffers[gActive];
        float left = (float)(gDeadline - nowMin(shop));
        Rectangle c = {cx, y, cw, 150 * k};
        DrawRectangleRounded(c, 0.08f, 6, WHITE);
        DrawRectangleRounded({c.x, c.y, 5 * k, c.height}, 0.5f, 4, {70, 160, 96, 255});
        uiText("ВЫ ВЫПОЛНЯЕТЕ", c.x + 14 * k, c.y + 8 * k, 10.5f * k, {70, 150, 90, 255}, true, false);
        uiText(j.title.c_str(), c.x + 14 * k, c.y + 24 * k, 14 * k, ink, true, false);
        uiText(fit(j.who + " · " + j.where, 12 * k, false, cw - 24 * k).c_str(), c.x + 14 * k, c.y + 45 * k, 12 * k, dim, false, false);
        uiText(TextFormat(j.type == J_COURIER ? "Сейчас: %s" : "Сделано: %s", progText(j).c_str()), c.x + 14 * k, c.y + 63 * k, 12.5f * k, ink, false, false);
        uiText(left >= 0 ? TextFormat("Осталось: %s", durText(left).c_str()) : "Срок вышел: заплатят половину", c.x + 14 * k, c.y + 81 * k, 12.5f * k, left >= 0 ? ink : Color{200, 70, 50, 255}, false, false);
        uiText(TextFormat("Оплата: %s ₽", fmtMoney(j.pay)), c.x + 14 * k, c.y + 99 * k, 12.5f * k, {40, 130, 70, 255}, true, false);
        if (btn({c.x + c.width - 118 * k, c.y + c.height - 36 * k, 108 * k, 28 * k}, "Отказаться", {190, 76, 64, 255})) fail(shop, true);
        y += c.height + 8 * k;
        uiText("Точки отмечены на миникарте и на улице.", cx + 4 * k, y, 11.5f * k, dim, false, false);
        uiText("Подойдите и удерживайте действие.", cx + 4 * k, y + 15 * k, 11.5f * k, dim, false, false);
        return;
    }
    float hNow = shop.clockMin / 60.0f;
    bool hours = hNow >= 8.0f && hNow < 20.0f;
    if (!hours) {
        uiText("Заказы принимают с 8:00 до 20:00.", cx + 4 * k, y + 4 * k, 12.5f * k, dim, false, false);
        y += 26 * k;
    }
    if (gOffers.empty()) uiText("На сегодня заказов нет.", cx + 4 * k, y + 4 * k, 12.5f * k, dim, false, false);
    float ch = 103 * k;
    float bottom = sc.y + sc.height - 4 * k;
    for (size_t i = 0; i < gOffers.size(); i++) {
        Job& j = gOffers[i];
        if (y + ch > bottom) break;
        Rectangle c = {cx, y, cw, ch};
        DrawRectangleRounded(c, 0.1f, 6, j.state ? Color{226, 228, 233, 255} : WHITE);
        static const Color TC[] = {{232, 150, 40, 255}, {60, 150, 220, 255}, {150, 110, 210, 255}, {90, 170, 110, 255}};
        DrawRectangleRounded({c.x, c.y, 5 * k, c.height}, 0.5f, 4, j.state ? Color{170, 174, 182, 255} : TC[j.type]);
        uiText(j.title.c_str(), c.x + 14 * k, c.y + 6 * k, 13.5f * k, j.state ? dim : ink, true, false);
        float d0 = std::hypot(j.pts[0].x - gPlayer.x, j.pts[0].z - gPlayer.z);
        std::string l1 = (j.type == J_COURIER ? "Забрать: " : "Заказчик: ") + j.who;
        std::string l2 = j.type == J_COURIER ? TextFormat("Отнести: %s · %d м", j.where.c_str(), (int)std::lround(dist(j.pts[0], j.pts[1]) * 1.3f / 10) * 10)
                                             : TextFormat("%d точек · %s", (int)j.pts.size(), j.where.c_str());
        uiText(fit(l1, 11.5f * k, false, cw - 24 * k).c_str(), c.x + 14 * k, c.y + 25 * k, 11.5f * k, dim, false, false);
        uiText(fit(l2, 11.5f * k, false, cw - 24 * k).c_str(), c.x + 14 * k, c.y + 40 * k, 11.5f * k, dim, false, false);
        uiText(TextFormat("Срок %s · до места %d м", durText(j.minutes).c_str(), (int)std::lround(d0 / 10) * 10), c.x + 14 * k, c.y + 55 * k, 11.5f * k, dim, false, false);
        uiText(TextFormat("%s ₽", fmtMoney(j.pay)), c.x + 14 * k, c.y + 76 * k, 15.5f * k, j.state ? dim : Color{40, 130, 70, 255}, true, false);
        Rectangle b = {c.x + c.width - 96 * k, c.y + c.height - 34 * k, 86 * k, 27 * k};
        if (j.state == 2) uiText("выполнен", b.x + 8 * k, b.y + 6 * k, 12.5f * k, {70, 140, 90, 255}, true, false);
        else if (j.state == 3) uiText("сорван", b.x + 20 * k, b.y + 6 * k, 12.5f * k, {180, 80, 70, 255}, true, false);
        else if (hours) {
            if (btn(b, "Взять", {44, 120, 200, 255})) {
                gActive = (int)i; j.state = 1; gHold = 0;
                gDeadline = nowMin(shop) + j.minutes;
                shop.notify(j.type == J_COURIER ? "Заказ принят: сначала заберите его, точка отмечена на карте" : "Заказ принят: точки отмечены на карте", 4.5f);
                gOpen = false;
                return;
            }
        }
        y += ch + 6 * k;
    }
}

std::string save() {
    std::ostringstream f;
    f << gRating << " " << gDone << " " << gEarned << " " << gOffersDay << " " << gOffers.size();
    for (const Job& j : gOffers) f << " " << (j.state == 1 ? 0 : j.state);        // начатый заказ после загрузки снова свободен
    return f.str();
}

void load(const std::string& s) {
    std::istringstream f(s);
    int day = -1; size_t n = 0;
    f >> gRating >> gDone >> gEarned >> day >> n;
    if (f.fail()) { gRating = 3.0f; gDone = 0; gEarned = 0; return; }
    gRating = std::clamp(gRating, 0.0f, 5.0f);
    gActive = -1;
    if (day >= 0) {
        makeOffers(day);
        for (size_t i = 0; i < n; i++) { int st = 0; f >> st; if (!f.fail() && i < gOffers.size()) gOffers[i].state = st == 2 || st == 3 ? st : 0; }
    }
}

void debugTake(Shop& shop, int idx, Vector3& player, float& yaw) {
    makeOffers(shop.day);
    if (idx < 0 || idx >= (int)gOffers.size()) return;
    Job& j = gOffers[idx];
    gActive = idx; j.state = 1; gDeadline = nowMin(shop) + j.minutes;
    float dx = 0.3f, dz = 1.0f;
    for (int a = 0; a < 16; a++) {          // встать в двух метрах от первой точки, где свободно
        float an = a * 0.3927f, x = j.pts[0].x + std::cos(an) * 2.2f, z = j.pts[0].z + std::sin(an) * 2.2f;
        if (!gCity->insideBuilding(x, z) && !gCity->blocked(x, z, 0.4f)) { dx = std::cos(an); dz = std::sin(an); break; }
    }
    player = {j.pts[0].x + dx * 2.2f, 1.7f, j.pts[0].z + dz * 2.2f};
    yaw = std::atan2(-dx, dz);
    printf("JOBTAKE %d at %.1f %.1f\n", idx, player.x, player.z);
}

bool selfTest(Shop& shop) {
    makeOffers(shop.day);
    printf("JOBTEST entrances=%d bins=%d pickups=%d offers=%d\n", (int)gEnt.size(), (int)gBins.size(), (int)gPick.size(), (int)gOffers.size());
    bool okAll = !gOffers.empty();
    for (size_t i = 0; i < gOffers.size(); i++) {
        Job& j = gOffers[i];
        long long before = shop.money;
        printf("JOBTEST %d type=%d pts=%d pay=%d minutes=%.0f route=%.0f title=%s | %s\n", (int)i, j.type, (int)j.pts.size(), j.pay, j.minutes, routeLen(j.pts), j.title.c_str(), j.where.c_str());
        gActive = (int)i; j.state = 1; gDeadline = nowMin(shop) + j.minutes;
        In in; in.walk = true; in.dt = 0.1f; in.SW = 1280; in.SH = 720;
        int guard = 0;
        while (gActive >= 0 && guard++ < 400) {
            int t = -1;
            for (size_t q = 0; q < j.pts.size(); q++) if (wanted(j, (int)q)) { t = (int)q; break; }
            if (t < 0) break;
            in.player = {j.pts[t].x + 0.8f, 1.7f, j.pts[t].z};
            update(shop, in);
            if (gNear != t) { printf("JOBTEST %d: point %d not reachable\n", (int)i, t); okAll = false; break; }
            gHold = j.hold;                 // "додержали" действие
            j.done[t] = 1;
            if (doneCount(j) == (int)j.pts.size()) finish(shop, false);
        }
        bool ok = j.state == 2 && shop.money - before == j.pay;
        printf("JOBTEST %d %s paid=%lld rating=%.2f\n", (int)i, ok ? "OK" : "FAIL", shop.money - before, gRating);
        okAll = okAll && ok;
        if (gActive >= 0) { gActive = -1; j.state = 0; }
    }
    // точки не должны быть внутри домов
    int bad = 0;
    for (const Spot& s : gEnt) if (gCity->insideBuilding(s.x, s.z) || gCity->blocked(s.x, s.z, 0.3f)) bad++;
    printf("JOBTEST blocked entrances=%d result=%s\n", bad, okAll && bad == 0 ? "PASS" : "FAIL");
    makeOffers(shop.day);
    return okAll;
}

}  // namespace jobs
