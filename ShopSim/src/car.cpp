// ShopSim - шаг 5.16: машина игрока (см. car.h)
#include "car.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <vector>
#include "raymath.h"
#include "city.h"
#include "shop.h"
#include "plat.h"
#include "ui_theme.h"
#include "render.h"

namespace own {
namespace {

const City* gCity = nullptr;
Shop* gShop = nullptr;
std::string gPath;
std::vector<Car> gCars;
int gIn = -1;                 // в какой машине сидит игрок
float gV = 0, gSpin = 0, gSteer = 0;
int gNear = -1;
Rectangle gBtn = {0, 0, 0, 0};
float gBump = 0;
bool gFP = true;              // шаг 5.36: вид из салона
float gVmax = 19.0f;

struct Kind { const char* id; const char* title; int price, year; };
const Kind KINDS[] = {
    {"v_lada", "Седан «Классика»", 95000, 2004},        {"v_hatch80", "Хэтчбек «Спутник»", 70000, 1991},
    {"v_sedan90", "Седан «Десятка»", 165000, 2003},     {"v_hatch90", "Хэтчбек «Двенадцатая»", 150000, 2005},
    {"v_wagon90", "Универсал «Одиннадцатая»", 175000, 2004}, {"v_jeep", "Внедорожник", 640000, 2009},
    {"v_minivan", "Минивэн семейный", 560000, 2011},    {"v_sedan", "Седан городской", 890000, 2017},
    {"v_hatch", "Хэтчбек городской", 760000, 2018},     {"v_suv", "Кроссовер", 1650000, 2020},
    {"v_wagon", "Универсал", 820000, 2016},             {"v_compact", "Малолитражка", 430000, 2014},
    {"v_pickup", "Пикап", 980000, 2013},                {"v_van", "Фургон грузовой", 720000, 2012}};

const Kind* kindOf(const std::string& model) {
    std::string b = model.substr(0, model.find('@'));
    for (const Kind& k : KINDS) if (b == k.id) return &k;
    return nullptr;
}
unsigned hashOf(const traffic::SaleCar& c) {
    unsigned h = (unsigned)(c.parked + 17) * 2654435761u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    return h;
}
void save() {
    if (gPath.empty()) return;
    std::ostringstream f;
    f << "cars 1\n";
    for (const Car& c : gCars) f << "car " << c.model << " " << c.x << " " << c.z << " " << c.ang << " " << c.parked << " " << c.price << "\n";
    plat::writeText(gPath.c_str(), f.str());
}
bool freeAt(float x, float z, float r) { return gCity && gCity->inPlay(x, z, 2.0f) && !gCity->blocked(x, z, r); }

}  // namespace

const char* title(const std::string& model) { const Kind* k = kindOf(model); return k ? k->title : "Автомобиль"; }
int year(const traffic::SaleCar& c) { const Kind* k = kindOf(c.model); return (k ? k->year : 2010) - (int)(hashOf(c) % 4u); }
int mileage(const traffic::SaleCar& c) {
    const Kind* k = kindOf(c.model);
    int age = 2026 - (k ? k->year : 2010);
    return (age * 9000 + (int)(hashOf(c) / 7u % 60000u)) / 1000 * 1000;
}
long long price(const traffic::SaleCar& c) {
    const Kind* k = kindOf(c.model);
    long long p = k ? k->price : 300000;
    p = p * (86 + (int)(hashOf(c) / 3u % 29u)) / 100;          // торг и состояние: от -14 до +14 %
    return p / 1000 * 1000;
}

void init(const City* city, Shop* shop, bool newGame) {
    gCity = city; gShop = shop; gCars.clear(); gIn = -1; gV = 0; gNear = -1;
    size_t q = shop->savePath.find_last_of("/\\");
    gPath = (q == std::string::npos ? std::string() : shop->savePath.substr(0, q + 1)) + "shopsim_cars.txt";
    if (shop->savePath.empty()) gPath.clear();
    if (newGame) { if (!gPath.empty()) plat::writeText(gPath.c_str(), "cars 1\n"); return; }
    std::string text;
    if (gPath.empty() || !plat::readText(gPath.c_str(), text)) return;
    std::istringstream f(text);
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream l(line);
        std::string tag; Car c;
        l >> tag;
        if (tag != "car") continue;
        l >> c.model >> c.x >> c.z >> c.ang >> c.parked >> c.price;
        if (l.fail()) continue;
        c.type = traffic::typeByName(c.model);
        if (c.type < 0 || !city->inPlay(c.x, c.z)) continue;
        c.title = title(c.model);
        traffic::saleTake(c.parked);
        gCars.push_back(c);
    }
}
int count() { return (int)gCars.size(); }
const Car& car(int i) { return gCars[i]; }
bool driving() { return gIn >= 0; }
int current() { return gIn; }
float speedMs() { return gV; }
bool owns(int parked) { for (const Car& c : gCars) if (c.parked == parked) return true; return false; }
float speedKmh() { return std::fabs(gV) * 3.6f; }

bool buy(const traffic::SaleCar& s) {
    if (!gShop || s.type < 0 || owns(s.parked)) return false;
    long long p = price(s);
    if (gShop->money < p) return false;
    gShop->money -= p;
    Car c; c.model = s.model; c.title = title(s.model); c.type = s.type; c.parked = s.parked; c.x = s.x; c.z = s.z; c.ang = s.yaw; c.price = p;
    traffic::saleTake(s.parked);
    gCars.push_back(c);
    save(); gShop->save();
    return true;
}
bool sell(int i) {
    if (!gShop || i < 0 || i >= (int)gCars.size() || gIn == i) return false;
    gShop->money += gCars[i].price * 7 / 10;
    gCars.erase(gCars.begin() + i);
    if (gIn > i) gIn--;
    save(); gShop->save();
    return true;
}

bool debugGive(Vector3 near) {
    std::vector<traffic::SaleCar> all;
    traffic::saleCars(all);
    int bi = -1; float best = 1e9f;
    for (size_t i = 0; i < all.size(); i++) { float d = std::hypot(all[i].x - near.x, all[i].z - near.z); if (d < best) { best = d; bi = (int)i; } }
    if (bi < 0) return false;
    const traffic::SaleCar& s = all[bi];
    Car c; c.model = s.model; c.title = title(s.model); c.type = s.type; c.parked = s.parked; c.x = s.x; c.z = s.z; c.ang = s.yaw; c.price = price(s);
    traffic::saleTake(s.parked);
    gCars.push_back(c);
    return true;
}
bool debugDrive(int i, Vector3& player, float& yaw) {
    if (i < 0 || i >= (int)gCars.size()) return false;
    gIn = i; gV = 0;
    yaw = PI - gCars[i].ang;
    player = {gCars[i].x - std::sin(yaw) * 6.0f, 2.6f, gCars[i].z + std::cos(yaw) * 6.0f};
    return true;
}

static int gPedStops = 0;
static float gPedStop = 0;       // шаг 5.18: тормозим перед пешеходом
bool carPos(float& x, float& z) { if (gIn < 0) return false; x = gCars[gIn].x; z = gCars[gIn].z; return true; }

bool update(const In& in, Vector3& player, float& yaw) {
    gBtn = {0, 0, 0, 0};
    float k = std::clamp(in.SH / 720.0f, 0.8f, 1.7f);
    Rectangle btn = {in.SW * 0.5f - 150 * k, in.SH * 0.70f, 300 * k, 40 * k};
    if (gIn < 0) {
        gNear = -1;
        traffic::setOwnCar(false);
        if (!in.walk) return false;
        float best = 3.0f;
        for (size_t i = 0; i < gCars.size(); i++) {
            float d = std::hypot(gCars[i].x - player.x, gCars[i].z - player.z);
            if (d < best) { best = d; gNear = (int)i; }
        }
        if (gNear < 0) return false;
        gBtn = btn;
        if (in.act || plat::pressedIn(btn)) {
            gIn = gNear; gV = 0; gSteer = 0;
            yaw = PI - gCars[gIn].ang;
            return true;
        }
        return false;
    }
    Car& c = gCars[gIn];
    traffic::SaleCar T;
    traffic::typeInfo(c.type, T);
    float fx = std::sin(c.ang), fz = std::cos(c.ang);
    if (in.act || (in.touch && plat::pressedIn(btn))) {              // выйти: слева от машины, если там свободно
        if (std::fabs(gV) < 2.5f) {
            float side[4][2] = {{fz, -fx}, {-fz, fx}, {-fx, -fz}, {fx, fz}};
            float dist[4] = {T.hw + 0.8f, T.hw + 0.8f, T.hl + 0.8f, T.hl + 0.8f};
            for (int s = 0; s < 4; s++) {
                float x = c.x + side[s][0] * dist[s], z = c.z + side[s][1] * dist[s];
                if (!freeAt(x, z, 0.35f)) continue;
                player = {x, 1.7f, z};
                gIn = -1; gV = 0;
                save();
                return true;
            }
        }
        gBump = 1.5f;
        return true;
    }
    if (in.touch) gBtn = btn;
    // ---- езда
    float vmax = 19.0f * std::clamp(T.speed, 0.8f, 1.4f), dt = std::min(in.dt, 0.1f);
    float thr = std::clamp(in.moveF, -1.0f, 1.0f);
    if (in.brake) gV -= std::clamp(gV, -1.0f, 1.0f) * 14.0f * dt;
    else if (thr > 0.05f) gV += (gV < 0 ? 9.0f : 4.2f * (1.0f - gV / vmax)) * thr * dt;
    else if (thr < -0.05f) gV += (gV > 0 ? 9.0f : 3.0f * (1.0f + gV / 5.5f)) * thr * dt;
    else gV -= std::clamp(gV, -1.0f, 1.0f) * 1.3f * dt;
    if (in.brake && std::fabs(gV) < 0.15f) gV = 0;
    gV = std::clamp(gV, -5.5f, vmax);
    {   // шаг 5.18: пешеход перед капотом - водитель тормозит сам, наехать нельзя
        float sg = gV >= 0 ? 1.0f : -1.0f, sp = std::fabs(gV);
        float pd = traffic::pedAhead(c.x, c.z, fx * sg, fz * sg, T.hw + 0.35f, T.hl + 1.0f + sp * 1.1f + 2.0f);
        if (pd < 1e8f && gPedStop <= 0 && sp > 0.5f) gPedStops++;
        if (pd < T.hl + 0.7f) { gV = 0; gPedStop = 0.8f; }
        else if (pd < T.hl + 1.0f + sp * 1.1f && sp > 0.5f) { gV -= sg * std::min(sp, 16.0f * dt); gPedStop = 0.8f; }
        gPedStop = std::max(0.0f, gPedStop - dt);
    }
    traffic::setOwnCar(true, c.x, c.z, fx, fz, gV, T.hl, T.hw);
    gSteer += (std::clamp(in.moveR, -1.0f, 1.0f) - gSteer) * std::min(1.0f, dt * 6.0f);
    float turn = -gSteer * std::clamp(gV / 3.5f, -1.0f, 1.0f) * (1.15f - 0.55f * std::fabs(gV) / vmax) * dt;
    float na = c.ang + turn, nfx = std::sin(na), nfz = std::cos(na);
    float nx = c.x + nfx * gV * dt, nz = c.z + nfz * gV * dt;
    bool ok = true;
    for (int s = -1; s <= 1 && ok; s++) ok = freeAt(nx + nfx * T.hl * 0.75f * s, nz + nfz * T.hl * 0.75f * s, T.hw + 0.05f);
    if (ok) {
        float px = nx, pz = nz;
        if (traffic::pushOut(px, pz, T.hw + 0.5f)) { ok = false; }
    }
    if (ok) { c.x = nx; c.z = nz; yaw -= na - c.ang; c.ang = na; gSpin += gV * dt / 0.3f; }
    else { if (std::fabs(gV) > 4.0f) gBump = 0.6f; gV = -gV * 0.2f; }
    gBump = std::max(0.0f, gBump - dt);
    gVmax = vmax;
    cabin::State cs;
    if (cabinState(cs)) { player = cabin::eye(cs); return false; }        // шаг 5.36: глаза водителя
    float cx = std::sin(yaw), cz = -std::cos(yaw);
    player = {c.x - cx * 6.2f, 2.7f, c.z - cz * 6.2f};
    return false;
}

void submit(bool dark) {
    for (size_t i = 0; i < gCars.size(); i++) {
        const Car& c = gCars[i];
        if ((int)i == gIn && gFP) continue;                 // шаг 5.36: изнутри вместо модели рисуется салон
        traffic::ownSubmit(c.type, c.x, c.z, c.ang, (int)i == gIn ? gSpin : 0.0f, dark && (int)i == gIn);
    }
}

Rectangle actBtn() { return gBtn; }

void setFirstPerson(bool on) { gFP = on; }
bool cabinState(cabin::State& o) {
    if (gIn < 0 || !gFP) return false;
    const Car& c = gCars[gIn];
    traffic::SaleCar T;
    if (!traffic::typeInfo(c.type, T)) return false;
    o = cabin::State{};
    o.kind = cabin::CAR; o.x = c.x; o.y = 0; o.z = c.z; o.ang = c.ang;
    o.hw = T.hw; o.hl = T.hl; o.h = std::max(1.25f, T.h);
    const std::string base = c.model.substr(0, c.model.find('@')), col = c.model.find('@') == std::string::npos ? "" : c.model.substr(c.model.find('@') + 1);
    if (base == "v_van") { o.z0k = 0.40f; o.rear = 0.50f; }
    else if (base == "v_pickup") { o.z0k = 0.12f; o.rear = 0.55f; }
    else if (base == "v_minivan") { o.z0k = 0.16f; o.rear = 2.4f; }
    else if (base == "v_suv" || base == "v_jeep" || base == "v_wagon" || base == "v_wagon90") { o.z0k = 0.04f; o.rear = 2.0f; }
    else { o.z0k = 0.02f; o.rear = 1.7f; }
    o.body = col == "white" ? Color{226, 228, 230, 255} : col == "black" ? Color{30, 31, 34, 255} : col == "red" ? Color{168, 34, 30, 255} : col == "blue" ? Color{38, 66, 128, 255}
           : col == "sky" ? Color{92, 150, 200, 255} : col == "grey" ? Color{104, 108, 114, 255} : col == "silver" ? Color{178, 182, 188, 255} : Color{150, 154, 160, 255};
    o.steer = gSteer; o.speed = gV; o.vmax = gVmax;
    return true;
}

void drawUI(const In& in) {
    float k = std::clamp(in.SH / 720.0f, 0.8f, 1.7f);
    auto pill = [&](Rectangle r, const char* t) {
        ui::face(r, {12, 16, 24, 205});
        uiTextC(t, r.x + r.width * 0.5f, r.y + r.height * 0.5f, 15 * k, WHITE, true);
    };
    if (gIn < 0) {
        if (gNear >= 0 && gBtn.width > 0) pill(gBtn, in.touch ? "Сесть за руль" : "E — сесть за руль");
        return;
    }
    const Car& c = gCars[gIn];
    std::string s = TextFormat("%s  ·  %d км/ч", c.title.c_str(), (int)std::lround(speedKmh()));
    float fs = 14 * k;
    Vector2 m = uiMeasure(s.c_str(), fs, true);
    float w = m.x + 28 * k, h = 28 * k, x = in.SW * 0.5f - w * 0.5f, y = in.SH - h - 46 * k;
    ui::pill({x, y, w, h}, {10, 14, 20, 170});
    uiText(s.c_str(), x + 14 * k, y + (h - m.y) * 0.5f, fs, {236, 240, 246, 255}, true);
    const char* hint = gBump > 0.7f ? "Остановитесь и освободите место у двери, чтобы выйти"
                     : in.touch ? "Джойстик — газ и руль" : "W/S — газ и задний ход · A/D — руль · пробел — тормоз · V — вид · E — выйти";
    Vector2 hm = uiMeasure(hint, 12 * k, false);
    ui::pill({in.SW * 0.5f - hm.x * 0.5f - 10 * k, y + h + 4 * k, hm.x + 20 * k, 20 * k}, {10, 14, 20, 130});
    uiTextC(hint, in.SW * 0.5f, y + h + 14 * k, 12 * k, {232, 236, 244, 255}, false);
    if (in.touch && gBtn.width > 0) pill(gBtn, "Выйти из машины");
}

void drawMini(float x0, float y0, float size, float R, Vector3 c) {
    float sc = size / (2 * R);
    for (size_t i = 0; i < gCars.size(); i++) {
        if ((int)i == gIn) continue;
        float dx = (gCars[i].x - c.x) * sc, dy = (gCars[i].z - c.z) * sc, lim = size * 0.5f - 4;
        bool far = std::fabs(dx) > lim || std::fabs(dy) > lim;
        if (far) { float m = std::max(std::fabs(dx), std::fabs(dy)); dx *= lim / m; dy *= lim / m; }
        Vector2 p = {x0 + size * 0.5f + dx, y0 + size * 0.5f + dy};
        DrawRectangleRounded({p.x - 4.5f, p.y - 3.5f, 9, 7}, 0.5f, 4, {12, 14, 20, 230});
        DrawRectangleRounded({p.x - 3.5f, p.y - 2.5f, 7, 5}, 0.4f, 4, {120, 220, 150, 255});
    }
}

std::string info() {
    std::string s = TextFormat("cars=%d in=%d v=%.1f pedstops=%d", (int)gCars.size(), gIn, gV, gPedStops);
    if (gIn >= 0) s += TextFormat(" at=%.1f,%.1f", gCars[gIn].x, gCars[gIn].z);
    return s;
}

}  // namespace own
