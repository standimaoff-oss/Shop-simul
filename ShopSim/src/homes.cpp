// ShopSim, шаг 5.54: частные дома на продажу (см. homes.h)
#include "homes.h"
#include "shop.h"
#include "berlin.h"
#include "beijing.h"
#include "swiss.h"
#include "snd.h"
#include "models.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace homes {

static std::vector<Home> gHomes;
static unsigned gOwned = 0;
static std::string gPrompt;
static const City* gCity = nullptr;
bool owned(int i);

static std::string money(long long v) {
    std::string s = std::to_string(v), o;
    for (size_t i = 0; i < s.size(); i++) { o += s[i]; if ((s.size() - 1 - i) % 3 == 0 && i + 1 < s.size()) o += ' '; }
    return o;
}
static float polyArea(const std::vector<V2>& p) {
    float a = 0;
    for (size_t i = 0; i < p.size(); i++) { const V2& u = p[i]; const V2& v = p[(i + 1) % p.size()]; a += u.x * v.z - v.x * u.z; }
    return a * 0.5f;
}

// кандидат: контур дома (мир), этажи; ищем стену с дверью - самую длинную из тех, к середине которых можно подойти
struct Cand { std::vector<V2> ring; int levels; float area; float score; Home h; float hgt = 0; };
template <class Blocked, class Good>
static bool doorFor(Cand& c, Blocked blocked, Good good) {
    const float sgn = polyArea(c.ring) > 0 ? 1.0f : -1.0f;
    float best = 0; bool ok = false;
    float cx = 0, cz = 0;
    for (const V2& p : c.ring) { cx += p.x; cz += p.z; }
    cx /= (float)c.ring.size(); cz /= (float)c.ring.size();
    for (size_t i = 0; i < c.ring.size(); i++) {
        const V2 a = c.ring[i], b = c.ring[(i + 1) % c.ring.size()];
        const float ex = b.x - a.x, ez = b.z - a.z, l = std::hypot(ex, ez);
        if (l < 4.5f) continue;
        float nx = ez / l * sgn, nz = -ex / l * sgn;                  // наружу
        const float mx = (a.x + b.x) * 0.5f, mz = (a.z + b.z) * 0.5f;
        if ((mx - cx) * nx + (mz - cz) * nz < 0) { nx = -nx; nz = -nz; }
        const float px = mx + nx * 1.5f, pz = mz + nz * 1.5f;
        if (blocked(px, pz, 0.40f) || blocked(mx + nx * 3.2f, mz + nz * 3.2f, 0.40f)) continue;
        const float g = good(px, pz);
        if (g <= 0) continue;
        if (l * g > best) { best = l * g; ok = true; c.h.x = px; c.h.z = pz; c.h.nx = nx; c.h.nz = nz; }
    }
    c.h.cx = cx; c.h.cz = cz; c.h.area = c.area; c.h.levels = c.levels;
    c.score = best;
    return ok;
}
// шаг 5.55: самый большой прямоугольник комнат, который помещается в контур дома за стеной с дверью
static bool inRing(const std::vector<V2>& r, float x, float z) {
    bool in = false;
    for (size_t i = 0, j = r.size() - 1; i < r.size(); j = i++)
        if ((r[i].z > z) != (r[j].z > z) && x < (r[j].x - r[i].x) * (z - r[i].z) / (r[j].z - r[i].z) + r[i].x) in = !in;
    return in;
}
static void fitInside(const std::vector<V2>& ring, Home& h) {
    const float mx = h.x - h.nx * 1.5f, mz = h.z - h.nz * 1.5f;     // середина стены с дверью
    const float rx = h.nz, rz = -h.nx;                              // вправо, если смотреть внутрь дома
    const float ST = 0.25f; const int NS = 37, ND = 46;             // +-9 м вдоль стены, 11.5 м вглубь
    int depth[2 * 37 + 1];
    for (int s = -NS; s <= NS; s++) {
        int d = 0;
        while (d < ND && inRing(ring, mx + rx * s * ST - h.nx * (d + 1) * ST, mz + rz * s * ST - h.nz * (d + 1) * ST)) d++;
        depth[s + NS] = d;
    }
    float best = 0; int ba = 0, bb = 0, bd = 0;
    for (int a = -NS; a <= 0; a++)
        for (int b = 0; b <= NS; b++) {
            int d = ND;
            for (int s = a; s <= b; s++) d = std::min(d, depth[s + NS]);
            const float w = std::min((b - a) * ST - 0.6f, 13.0f), dd = std::min(d * ST - 0.3f, 9.5f);
            if (w > 0 && dd > 0 && w * dd > best) { best = w * dd; ba = a; bb = b; bd = d; }
        }
    float w = (bb - ba) * ST - 0.6f, c = (ba + bb) * 0.5f * ST;
    if (w > 13.0f) { const float cut = (w - 13.0f) * 0.5f; c = std::clamp(0.0f, c - cut, c + cut); w = 13.0f; }   // лишнее срезаем так, чтобы дверь осталась ближе к середине
    h.iw = w; h.id = bd * ST - 0.3f;
    h.ba0 = h.bn0 = 1e9f; h.ba1 = h.bn1 = -1e9f;
    for (const V2& v : ring) {
        const float s = (v.x - mx) * rx + (v.z - mz) * rz, d = (v.x - mx) * h.nx + (v.z - mz) * h.nz;
        h.ba0 = std::min(h.ba0, s); h.ba1 = std::max(h.ba1, s); h.bn0 = std::min(h.bn0, d); h.bn1 = std::max(h.bn1, d);
    }
    h.ix = mx + rx * c; h.iz = mz + rz * c;
}
// из кандидатов берём два: подальше друг от друга, с лучшей оценкой
static void pickTwo(std::vector<Cand>& cs, int zone, const char* names[2], const char* addr, long long p0, long long p1, const char* extra) {
    std::sort(cs.begin(), cs.end(), [](const Cand& a, const Cand& b) { return a.score > b.score; });
    int n = 0; float fx = 0, fz = 0;
    for (int pass = 0; pass < 2 && n < 2; pass++)
        for (Cand& c : cs) {
            if (n >= 2) break;
            if (n == 1 && std::hypot(c.h.cx - fx, c.h.cz - fz) < (pass == 0 ? 90.0f : 25.0f)) continue;
            if (n == 1 && pass == 1 && std::hypot(c.h.cx - fx, c.h.cz - fz) < 1.0f) continue;
            Home h = c.h; h.zone = zone;
            h.price = (n == 0 ? p0 : p1) + (long long)(std::min(c.area, 400.0f) / 10.0f) * 10000LL;
            h.title = names[n]; h.addr = addr;
            h.sub = TextFormat("%.0f м² · %d эт. · %s", c.area * std::max(1, std::min(c.levels, 3)), std::max(1, c.levels), extra);
            if (n == 0) { fx = h.cx; fz = h.cz; }
            fitInside(c.ring, h);
            h.tier = h.price < 4000000 ? 0 : h.price < 7000000 ? 1 : 2;
            gHomes.push_back(h); n++;
        }
}

#include "homes_yard.inc"

void init(const City& city, bool (*busy)(float x, float z)) {
    gCity = &city;
    gHomes.clear();
    {   // Самара: небольшие кирпичные дома в игровой зоне
        std::vector<Cand> cs;
        for (int relax = 0; relax < 3 && cs.size() < 2; relax++) {
            cs.clear();
            const float amax = relax == 0 ? 320.0f : relax == 1 ? 700.0f : 1600.0f; const int lmax = relax == 0 ? 3 : relax == 1 ? 5 : 9;
            for (const Building& b : city.buildings) {
                if (b.kind > 2 || b.levels > lmax || b.levels < 1 || b.poly.rings.empty() || b.poly.rings[0].size() < 4) continue;
                Cand c; c.ring = b.poly.rings[0]; c.levels = b.levels; c.area = std::fabs(polyArea(c.ring));
                if (c.area < 60.0f || c.area > amax) continue;
                bool hasPremise = false;
                for (const Premise& p : city.premises) if (p.door.x > b.minx - 1 && p.door.x < b.maxx + 1 && p.door.z > b.minz - 1 && p.door.z < b.maxz + 1) hasPremise = true;
                if (hasPremise) continue;
                auto nearPremise = [&](float x, float z) { for (const Premise& p : city.premises) if (std::hypot(p.door.x - x, p.door.z - z) < 48.0f) return true; return false; };
                if (doorFor(c, [&](float x, float z, float r) { return city.blocked(x, z, r); },
                            [&](float x, float z) { return city.inPlay(x, z, 45.0f) && !(busy && busy(x, z)) && !nearPremise(x, z) ? 1.0f / (1.0f + 0.25f * (float)(b.levels - 1)) : 0.0f; })) cs.push_back(c);
            }
        }
        const char* nm[2] = {"Кирпичный дом с участком", "Дом в тихом дворе"};
        pickTwo(cs, 0, nm, "Самара", 1900000, 2300000, "печь, гараж");
    }
    if (ber::layout().ok) {
        std::vector<Cand> cs;
        const ber::Layout& L = ber::layout();
        for (int relax = 0; relax < 3 && cs.size() < 2; relax++) {
            cs.clear();
            const float amax = relax == 0 ? 260.0f : relax == 1 ? 520.0f : 4000.0f, hmax = relax == 0 ? 10.0f : relax == 1 ? 17.0f : 99.0f;
            for (const ber::Bld& b : L.blds) {
                if (b.special || b.rings.empty() || b.rings[0].size() < 4 || b.minh > 0.5f) continue;
                const float hh = b.h > 0.5f ? b.h : std::max(1, b.levels) * 3.3f;      // у многих домов на карте есть только высота
                if (hh > hmax || hh < 4.0f) continue;
                Cand c; c.levels = std::max(1, (int)std::lround(hh / 3.3f)); c.hgt = hh;
                for (const V2& p : b.rings[0]) c.ring.push_back({p.x + ber::BX, p.z + ber::BZ});
                c.area = std::fabs(polyArea(c.ring));
                if (c.area < 70.0f || c.area > amax) continue;
                if (doorFor(c, [&](float x, float z, float r) { return ber::blocked(x, z, r); },
                            [&](float x, float z) { const float lx = x - ber::BX, lz = z - ber::BZ;
                                if (lx < L.px0 + 25 || lx > L.px1 - 25 || lz < L.pz0 + 25 || lz > L.pz1 - 25) return 0.0f;
                                return ber::nearStreet(lx, lz, 18.0f) ? 1.0f : 0.45f; })) cs.push_back(c);
            }
        }
        const char* nm[2] = {"Таунхаус у Тиргартена", "Дом у Шпрее"};
        pickTwo(cs, 1, nm, "Берлин, Митте", 6200000, 7400000, "камин, сад");
    }
    if (bj::layout().ok) {
        std::vector<Cand> cs;
        const bj::Layout& L = bj::layout();
        for (int relax = 0; relax < 3 && cs.size() < 2; relax++) {
            cs.clear();
            const float amax = relax == 0 ? 300.0f : relax == 1 ? 600.0f : 4000.0f;
            for (const bj::Bld& b : L.blds) {
                if (b.special || b.rings.empty() || b.rings[0].size() < 4 || b.minh > 0.5f) continue;
                const float hh = b.h > 0.5f ? b.h : std::max(1, b.levels) * 3.3f;
                if (relax < 2 && b.style != 9) continue;                               // хутун: серый кирпич, серая черепица
                if (relax == 0 && hh > 8.0f) continue;
                Cand c; c.levels = std::max(1, (int)std::lround(hh / 3.3f)); c.hgt = hh;
                for (const V2& p : b.rings[0]) c.ring.push_back({p.x + bj::JX, p.z + bj::JZ});
                c.area = std::fabs(polyArea(c.ring));
                if (c.area < 60.0f || c.area > amax) continue;
                if (doorFor(c, [&](float x, float z, float r) { return bj::blocked(x, z, r); },
                            [&](float x, float z) { const float lx = x - bj::JX, lz = z - bj::JZ;
                                if (lx < L.px0 + 25 || lx > L.px1 - 25 || lz < L.pz0 + 25 || lz > L.pz1 - 25) return 0.0f;
                                return bj::nearStreet(lx, lz, 18.0f) ? 1.0f : 0.45f; })) cs.push_back(c);
            }
        }
        const char* nm[2] = {"Дом с двориком в хутуне", "Сыхэюань у Запретного города"};
        pickTwo(cs, 2, nm, "Пекин, Дунчэн", 5200000, 6600000, "внутренний двор");
    }
    {   // Швейцария: два шале у улиц деревни
        std::vector<Cand> cs;
        for (const sw::House& h : sw::houses()) {
            if (h.kind == 6 || h.hw < 3.5f || h.hw > 9.0f || h.floors > 3) continue;
            const float c0 = std::cos(h.ang), s0 = std::sin(h.ang);
            Cand c; c.levels = std::max(1, h.floors);
            auto P = [&](float lf, float lr) { return V2{h.x + lf * c0 - lr * s0, h.z + lf * s0 + lr * c0}; };
            c.ring = {P(-h.hd, -h.hw), P(h.hd, -h.hw), P(h.hd, h.hw), P(-h.hd, h.hw)};
            c.area = 4.0f * h.hw * h.hd;
            c.h.fy = h.y + 0.25f;
            if (doorFor(c, [&](float x, float z, float r) { return sw::blocked(x, z, r); },
                        [&](float x, float z) { const float u = x - sw::SX; return std::fabs(u) < sw::PLAY_U - 30.0f ? 1.0f + 0.5f * (float)(h.kind == 0) - 0.002f * std::fabs(u) : 0.0f; })) cs.push_back(c);
        }
        const char* nm[2] = {"Шале с видом на водопад", "Шале у реки"};
        pickTwo(cs, 3, nm, "Швейцария, деревня в долине", 7200000, 8600000, "камин, сауна");
        for (Home& h : gHomes) if (h.zone == 3) h.y = sw::floorY(h.x, h.z);
    }
    yardInit();
    printf("HOMES %d:", (int)gHomes.size());
    for (const Home& h : gHomes) printf(" [%d] %.0f,%.0f %.0f м² %lld in=%.1fx%.1f t%d", h.zone, h.x, h.z, h.area, h.price, h.iw, h.id, h.tier);
    printf("\n");
}

int count() { return (int)gHomes.size(); }
const Home& get(int i) { return gHomes[(size_t)i]; }
bool owned(int i) { return i >= 0 && i < 32 && (gOwned >> i) & 1u; }
void reset() { gOwned = 0; gYardBits.assign(gHomes.size(), 0); }
// шаг 5.60: после числа купленных домов идут биты дворов по одному на дом (старые сохранения читаются: дворов в них нет)
std::string save() { std::string s = std::to_string(gOwned); for (unsigned b : gYardBits) s += " " + std::to_string(b); return s; }
void load(const std::string& text) {
    std::istringstream ss(text); unsigned v = 0;
    if (ss >> v) gOwned = v;
    gYardBits.clear();                              // сохранение читается раньше, чем выбираются дома: длину выровняет yardInit
    while (ss >> v) gYardBits.push_back(v);
    if (!gHomes.empty()) gYardBits.resize(gHomes.size(), 0);
}
const std::string& prompt() { return gPrompt; }

void grant(int i) { if (i >= 0 && i < count()) gOwned |= 1u << i; }

bool buy(Shop& shop, int i) {
    if (i < 0 || i >= count() || owned(i)) return false;
    const Home& h = gHomes[(size_t)i];
    if (shop.money < h.price) { shop.notify(TextFormat("На дом не хватает %s ₽", money(h.price - shop.money).c_str()), 5.0f); snd::play(snd::WRONG, 0.5f); return false; }
    shop.money -= h.price; gOwned |= 1u << i; snd::play(snd::CASH, 0.7f); shop.save();
    shop.notify(TextFormat("%s теперь ваш: −%s ₽. Зайдите внутрь: мебель прежних хозяев остаётся вам", h.title.c_str(), money(h.price).c_str()), 8.0f);
    return true;
}

static std::string gNear;
void update(Shop& shop, Vector3 player, bool walk, bool act) {
    gPrompt.clear(); gNear.clear();
    if (gYardRefund > 0) {                             // шаг 5.63: см. yardInit
        shop.money += gYardRefund;
        shop.notify(TextFormat("В Швейцарии машин нет: навес и гараж у шале убраны, возвращено %s ₽", fmtMoney(gYardRefund)), 7.0f);
        gYardRefund = 0; shop.save();
    }
    if (!walk) return;
    if (yardGrill(shop, player, act)) return;
    for (int i = 0; i < count(); i++) {
        const Home& h = gHomes[(size_t)i];
        if (std::fabs(player.x - h.x) > 3.0f || std::hypot(player.x - h.x, player.z - h.z) > 2.3f) continue;
        // шаг 5.55: у двери теперь кнопка «войти в дом» (hall::nearEntrance) - и покупка, и сон происходят внутри.
        // Здесь остаётся только текст для проверки (gNear): что видит игрок у двери.
        (void)act; (void)shop;
        gNear = owned(i) ? "ваш дом: войти" : TextFormat("войти и осмотреть: дом продаётся за %s ₽ (%s)", money(h.price).c_str(), h.title.c_str());
        return;
    }
}

bool selfTest(Shop& shop) {
    int bad = 0, per[4] = {0, 0, 0, 0}, reach = 0;
    for (const Home& h : gHomes) {
        per[std::clamp(h.zone, 0, 3)]++;
        bool blk = h.zone == 0 ? (gCity && gCity->blocked(h.x, h.z, 0.35f)) : h.zone == 1 ? ber::blocked(h.x, h.z, 0.35f) : h.zone == 2 ? bj::blocked(h.x, h.z, 0.35f) : sw::blocked(h.x, h.z, 0.35f);
        if (blk) bad++; else reach++;
    }
    for (int z = 0; z < 4; z++) if (per[z] < 2) bad++;
    // покупка: без денег - отказ, с деньгами - дом ваш, подсказка у двери меняется, ночью можно спать
    const long long keepMoney = shop.money; const float keepClock = shop.clockMin; const unsigned keepOwned = gOwned;
    int flow = 0;
    if (!gHomes.empty()) {
        const int k = (int)gHomes.size() - 1; const Home& h = gHomes[(size_t)k];
        gOwned = 0; shop.money = 1000;
        if (!buy(shop, k) && !owned(k)) flow++;
        update(shop, {h.x, 1.7f, h.z}, true, false);
        if (gNear.find("продаётся") != std::string::npos) flow++;
        shop.money = h.price + 5000;
        if (buy(shop, k) && owned(k) && shop.money == 5000) flow++;
        shop.clockMin = 22 * 60;
        update(shop, {h.x, 1.7f, h.z}, true, false);
        if (gNear.find("ваш дом") != std::string::npos) flow++;
        const std::string s = save(); gOwned = 0; load(s);
        if (owned(k)) flow++;
    }
    if (flow != 5) bad++;
    gOwned = keepOwned; shop.money = keepMoney; shop.clockMin = keepClock; gPrompt.clear();
    printf("HOMETEST homes=%d samara=%d berlin=%d beijing=%d swiss=%d reachable=%d flow=%d/5 bad=%d %s\n", (int)gHomes.size(), per[0], per[1], per[2], per[3], reach, flow, bad, bad ? "FAIL" : "PASS");
    fflush(stdout);
    return bad == 0;
}

}  // namespace homes
