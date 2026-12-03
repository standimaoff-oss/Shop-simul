// ShopSim - рынок и доставка (шаг 5.2): заказ на компьютере, грузовик у входа, коробки в кузове,
// распаковка и расстановка от первого лица с полупрозрачным силуэтом
#include "shop_priv.h"
#include "models.h"
#include "plat.h"
#include <sstream>

static const float QUARTER = PI / 2;
static const int TRUCK_MAX = 18;            // коробок в кузове: 9 мест в два яруса
static const int PACKS_PER_BOX = 4;         // упаковок товара в одной коробке
static const float REACH = 3.0f;            // с какого расстояния можно взять коробку
static const float PLACE_REACH = 4.6f;      // как далеко от себя можно поставить предмет

struct Supplier { const char* name; const char* note; float mult; int fee; float eta; };
static const Supplier SUP[2] = {
    {"Оптовая база «Волга»", "цены по каталогу · доставка 600 ₽ · около минуты", 1.00f, 600, 55.0f},
    {"Экспресс-доставка", "+8 % к цене · доставка 1 500 ₽ · 15 секунд", 1.08f, 1500, 15.0f},
};

static bool dButton(Rectangle r, const char* label, Color base, float fs = 16, bool enabled = true) {
    Vector2 m = GetMousePosition();
    bool hot = enabled && !plat::touch && CheckCollisionPointRec(m, r);
    ui::face(r, base, hot, enabled);
    uiTextC(label, r.x + r.width / 2, r.y + r.height / 2, fs, enabled ? WHITE : Color{130, 138, 150, 255}, true);
    if (!enabled) return false;
    if (plat::touch) return plat::pressedIn({r.x - 3, r.y - 5, r.width + 6, r.height + 10});
    return plat::pressedIn(r);
}

// ------------------------------------------------------------------ коробки
float Shop::crateScale(int def) const {
    const ItemDef& D = defs[def];
    if (D.units > 0) return 1.15f;
    float vol = D.w * D.h * D.d;
    if (D.kind == 0 && vol > 0.30f) return 1.7f;
    if (vol > 0.05f) return 1.35f;
    return 1.0f;
}

Matrix Shop::crateMatrix(const Crate& c, float s) const {
    PlacedItem it;
    it.def = std::max(0, defIndex("box_cardboard"));
    it.x = c.x; it.y = c.y; it.ang = c.ang; it.h = c.h;
    return MatrixMultiply(MatrixScale(s, s, s), itemMatrix(it));
}

Matrix Shop::truckMatrix() const {
    Matrix m = MatrixIdentity();
    m.m0 = truck.hz; m.m2 = -truck.hx;
    m.m8 = truck.hx; m.m10 = truck.hz;
    m.m12 = truck.pos.x; m.m13 = 0.0f; m.m14 = truck.pos.z;
    return m;
}

// место коробки в кузове: 3 x 3 стопки, пол кузова на высоте 1,04 м
Vector3 Shop::truckBoxPos(const TBox& b) const {
    float lx = (b.col % 3 - 1) * 0.66f, lz = -2.28f + (b.col / 3) * 1.08f;
    return {truck.pos.x + truck.hz * lx + truck.hx * lz, 1.04f + b.y, truck.pos.z - truck.hx * lx + truck.hz * lz};
}

void Shop::loadTruck(const std::vector<Crate>& boxes) {
    truck.load.clear();
    std::vector<Crate> v = boxes;
    std::stable_sort(v.begin(), v.end(), [&](const Crate& a, const Crate& b) { return crateScale(a.def) > crateScale(b.def); });
    int bd = defIndex("box_cardboard");
    float bh = bd >= 0 ? defs[bd].h : 0.34f;
    for (size_t i = 0; i < v.size() && i < (size_t)TRUCK_MAX; i++) {
        TBox b;
        b.c = v[i]; b.col = (int)i % 9; b.lvl = (int)i / 9;
        if (b.lvl > 0) b.y = bh * crateScale(truck.load[b.col].c.def);
        truck.load.push_back(b);
    }
}

std::vector<Crate> Shop::boxesFor(int def, int count) const {
    std::vector<Crate> out;
    const ItemDef& D = defs[def];
    if (D.units > 0) {
        for (int left = count; left > 0; left -= PACKS_PER_BOX) {
            Crate c; c.def = def; c.n = std::min(left, PACKS_PER_BOX) * D.units;
            out.push_back(c);
        }
    } else {
        for (int k = 0; k < count; k++) { Crate c; c.def = def; c.n = 1; out.push_back(c); }
    }
    return out;
}

bool Shop::freeSpot(P2 want, P2& out) const {
    if (cur < 0) return false;
    const Lot& lot = lots[cur];
    for (int k = 0; k < 140; k++) {
        float r = 0.09f * k, a = 2.4f * k;
        P2 q = {want.x + std::cos(a) * r, want.y + std::sin(a) * r};
        bool ok = true;
        for (int c = 0; c < 4 && ok; c++) ok = insidePoly({q.x + ((c & 1) ? 0.3f : -0.3f), q.y + ((c & 2) ? 0.3f : -0.3f)}, 0.0f);
        if (!ok || collide(q, 0.34f)) continue;
        for (const Obb& b : itemCols) {
            P2 v = {-b.u.y, b.u.x};
            float du = (q.x - b.c.x) * b.u.x + (q.y - b.c.y) * b.u.y, dv = (q.x - b.c.x) * v.x + (q.y - b.c.y) * v.y;
            if (std::fabs(du) < b.hu + 0.32f && std::fabs(dv) < b.hv + 0.32f) { ok = false; break; }
        }
        for (const Crate& c : lot.crates)
            if (std::hypot(c.x - q.x, c.y - q.y) < 0.62f) { ok = false; break; }
        if (doorZone(q)) ok = false;
        if (ok) { out = q; return true; }
    }
    return false;
}

int Shop::cratesOf(int def) const {
    if (cur < 0) return 0;
    int n = 0;
    for (const Crate& c : lots[cur].crates)
        if (c.def == def) n += defs[def].units > 0 ? (c.n + defs[def].units - 1) / defs[def].units : c.n;
    return n;
}

bool Shop::takeFromCrates(int def, int& qty) {
    if (cur < 0) return false;
    std::vector<Crate>& v = lots[cur].crates;
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i].def != def || v[i].n <= 0) continue;
        int u = defs[def].units;
        if (u > 0) { int q = std::min(u, v[i].n); v[i].n -= q; qty = q == u ? -1 : q; }
        else { v[i].n--; qty = -1; }
        if (v[i].n <= 0) v.erase(v.begin() + i);
        return true;
    }
    return false;
}

std::vector<int> Shop::editorList() const {
    std::vector<int> list;
    if (planMode) {                         // чертёж: весь каталог, кроме того, что ещё закрыто (договор с поставщиком, уровень)
        for (size_t i = 0; i < defs.size(); i++) {
            const ItemDef& D = defs[i];
            if (D.catIdx != catSel || D.prop || D.made) continue;
            if (D.units > 0 && !groupOpen(D.grp)) continue;
            if (D.cat == "Ресторан" && level() < 6) continue;
            list.push_back((int)i);
        }
    } else if (freeBuy) {
        for (size_t i = 0; i < defs.size(); i++)
            if (defs[i].catIdx == catSel && !defs[i].prop) list.push_back((int)i);
    } else if (cur >= 0) {
        for (const Crate& c : lots[cur].crates)
            if (std::find(list.begin(), list.end(), c.def) == list.end()) list.push_back(c.def);
    }
    return list;
}

// ------------------------------------------------------------------ грузовик
bool Shop::planTruck(int lot) {
    if (lot < 0 || lot >= (int)city->premises.size()) return false;
    const Premise& p = city->premises[lot];
    V2 D = p.door, n = p.n;
    truck.path.clear(); truck.pathOut.clear(); truck.revLen = 0;
    // 1) ближайшая проезжая дорога: грузовик приезжает по ней и встаёт у обочины со стороны входа
    const Road* br = nullptr;
    int bi = -1; float bt = 0, bd = 45.0f;
    for (const Road& r : city->roads) {
        if (r.cls > 4 || r.w < 3.0f) continue;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            float t;
            float d = segDist({D.x, D.z}, {r.pts[i].x, r.pts[i].z}, {r.pts[i + 1].x, r.pts[i + 1].z}, &t);
            if (d < bd) { bd = d; br = &r; bi = (int)i; bt = t; }
        }
    }
    auto norm = [](V2 a) { float l = std::hypot(a.x, a.z); return l > 1e-6f ? V2{a.x / l, a.z / l} : V2{0, 1}; };
    if (br) {
        const std::vector<V2>& q = br->pts;
        V2 a = q[bi], b = q[bi + 1];
        V2 Q = {a.x + (b.x - a.x) * bt, a.z + (b.z - a.z) * bt};
        V2 dir = norm({b.x - a.x, b.z - a.z});
        V2 rt = {-dir.z, dir.x};                                   // справа по ходу
        int sgn = ((D.x - Q.x) * rt.x + (D.z - Q.z) * rt.z) >= 0 ? 1 : -1;      // едем так, чтобы вход был справа
        float off = std::max(0.0f, br->w / 2 - 1.3f);              // у обочины
        auto shifted = [&](V2 pt, V2 d) { V2 r2 = {-d.z * sgn, d.x * sgn}; return V2{pt.x + r2.x * off, pt.z + r2.z * off}; };
        // назад по дороге - откуда приехал, вперёд - куда уедет
        auto walk = [&](int step, std::vector<V2>& out) {
            float left = 75.0f;
            V2 prev = Q;
            int i = step > 0 ? bi + 1 : bi;
            while (i >= 0 && i < (int)q.size() && left > 0) {
                V2 d = norm({q[i].x - prev.x, q[i].z - prev.z});
                float l = std::hypot(q[i].x - prev.x, q[i].z - prev.z);
                V2 pt = q[i];
                if (l > left) { pt = {prev.x + d.x * left, prev.z + d.z * left}; l = left; }
                V2 trav = step * sgn > 0 ? d : V2{-d.x, -d.z};        // направление движения грузовика на этом отрезке
                if (l > 0.05f) out.push_back(shifted(pt, trav));
                left -= l; prev = q[i]; i += step;
            }
        };
        std::vector<V2> back, fwd;
        walk(-sgn, back);
        walk(sgn, fwd);
        V2 trav = {dir.x * sgn, dir.z * sgn};
        V2 Qs = shifted(Q, trav);
        V2 Pk = shifted({Q.x + trav.x * 1.2f, Q.z + trav.z * 1.2f}, trav);
        if (std::hypot(Pk.x - D.x, Pk.z - D.z) < 4.2f) Pk = shifted({Q.x + trav.x * 6.2f, Q.z + trav.z * 6.2f}, trav);   // дорога у самого входа: проезжает чуть дальше, чтобы не загородить дверь
        if (!back.empty() && !fwd.empty()) {
            for (size_t i = back.size(); i-- > 0;) truck.path.push_back(back[i]);
            if (std::hypot(Pk.x - D.x, Pk.z - D.z) > 26.0f) {      // шаг 5.31: с дороги съезжает, только если до входа совсем далеко
                // до входа далеко: грузовик съезжает с дороги и встаёт у самого магазина, а уезжает задним ходом
                V2 t = {-n.z, n.x};
                V2 P = {0, 0};
                bool have = false;
                for (float dist : {6.5f, 8.0f, 5.2f, 10.0f}) {
                    V2 c = {D.x + n.x * dist, D.z + n.z * dist};
                    if (!city->blocked(c.x, c.z, 1.5f)) { P = c; have = true; break; }
                }
                V2 tf = ((P.x - Qs.x) * t.x + (P.z - Qs.z) * t.z) >= 0 ? t : V2{-t.x, -t.z};
                V2 Pa = {P.x - tf.x * 4.5f, P.z - tf.z * 4.5f}, Pe = {P.x + tf.x * 1.2f, P.z + tf.z * 1.2f};
                auto clearLine = [&](V2 a, V2 b, float skip) {
                    float l = std::hypot(b.x - a.x, b.z - a.z);
                    for (float k = skip; k <= l; k += 1.2f)
                        if (city->blocked(a.x + (b.x - a.x) * k / l, a.z + (b.z - a.z) * k / l, 1.15f)) return false;
                    return true;
                };
                if (have && clearLine(Qs, Pa, br->w / 2 + 0.5f) && clearLine(Pa, Pe, 0.0f)) {
                    truck.path.push_back(Qs); truck.path.push_back(Pa); truck.path.push_back(Pe);
                    truck.pathOut = {Pe, Pa, Qs};
                    truck.revLen = std::hypot(Pe.x - Pa.x, Pe.z - Pa.z) + std::hypot(Pa.x - Qs.x, Pa.z - Qs.z);
                    for (V2 f : fwd) truck.pathOut.push_back(f);
                    return true;
                }
            }
            truck.path.push_back(Pk);
            truck.pathOut.push_back(Pk);
            for (V2 f : fwd) truck.pathOut.push_back(f);
            return true;
        }
        truck.path.clear(); truck.pathOut.clear();
    }
    // 2) дороги рядом нет: подъезжает вдоль фасада и встаёт напротив входа
    V2 t = {-n.z, n.x};
    V2 P = {D.x + n.x * 6.5f, D.z + n.z * 6.5f};
    for (float dist : {6.5f, 8.0f, 10.0f, 5.2f, 12.0f}) {
        V2 c = {D.x + n.x * dist, D.z + n.z * dist};
        if (!city->blocked(c.x, c.z, 1.4f)) { P = c; break; }
    }
    int cnt[2] = {0, 0};
    for (int s = 0; s < 2; s++)
        for (float k = 3; k <= 45; k += 3) cnt[s] += city->blocked(P.x - t.x * (s ? -k : k), P.z - t.z * (s ? -k : k), 1.2f) ? 1 : 0;
    float sg = cnt[0] <= cnt[1] ? 1.0f : -1.0f;       // с какой стороны свободнее - оттуда и приезжает
    V2 trav = {t.x * sg, t.z * sg};
    P = {P.x + trav.x * 1.2f, P.z + trav.z * 1.2f};
    truck.path = {{P.x - trav.x * 45, P.z - trav.z * 45}, P};
    truck.pathOut = {P, {P.x + trav.x * 45, P.z + trav.z * 45}};
    return true;
}

static float pathLen(const std::vector<V2>& p) {
    float l = 0;
    for (size_t i = 0; i + 1 < p.size(); i++) l += std::hypot(p[i + 1].x - p[i].x, p[i + 1].z - p[i].z);
    return l;
}

static void pathAt(const std::vector<V2>& p, float s, V2& pos, V2& dir) {
    for (size_t i = 0; i + 1 < p.size(); i++) {
        float l = std::hypot(p[i + 1].x - p[i].x, p[i + 1].z - p[i].z);
        if (l < 1e-4f) continue;
        dir = {(p[i + 1].x - p[i].x) / l, (p[i + 1].z - p[i].z) / l};
        if (s <= l || i + 2 == p.size()) { float k = std::min(s, l); pos = {p[i].x + dir.x * k, p[i].z + dir.z * k}; return; }
        s -= l;
    }
    pos = p.back();
}

void Shop::truckStep(float dt) {
    for (Order& o : orders) o.eta -= dt;
    if (truck.state == 0) {
        for (size_t i = 0; i < orders.size(); i++) {
            if (orders[i].eta > 0) continue;
            Order o = orders[i];
            orders.erase(orders.begin() + i);
            if (o.lot < 0 || o.lot >= (int)lots.size() || o.boxes.empty() || !planTruck(o.lot)) break;
            truck.lot = o.lot;
            loadTruck(o.boxes);
            truck.state = 1; truck.s = 0; truck.len = pathLen(truck.path); truck.speed = 5.0f; truck.wait = 0;
            V2 d{0, 1};
            pathAt(truck.path, 0, truck.pos, d);
            truck.hx = d.x; truck.hz = d.z;
            say("Грузовик с заказом подъезжает к магазину", 4.0f);
            break;
        }
        return;
    }
    if (truck.state == 2) {
        if (truck.load.empty()) {
            truck.wait += dt;
            if (truck.wait > 3.0f) { truck.state = 3; truck.s = 0; truck.len = pathLen(truck.pathOut); truck.speed = 0.5f; }
        }
        return;
    }
    const std::vector<V2>& path = truck.state == 1 ? truck.path : truck.pathOut;
    // шаг 5.31: водитель не лихачит - по улице не быстрее 23 км/ч, вне дороги и задним ходом ползёт, тормозит заранее и плавно,
    // перед человеком на пути останавливается
    const bool offRoad = city->roads.empty() || (truck.state == 1 ? truck.len - truck.s < truck.revLen : truck.s < truck.revLen);
    float vmax = offRoad ? 2.4f : 6.5f;
    {
        float px = lastPlayer.x - truck.pos.x, pz = lastPlayer.z - truck.pos.z;
        float fwd = (truck.state == 3 && truck.s < truck.revLen) ? -1.0f : 1.0f;
        float ahead = (px * truck.hx + pz * truck.hz) * fwd, side = std::fabs(-px * truck.hz + pz * truck.hx);
        if (ahead > 0.5f && ahead < 9.0f && side < 2.2f) vmax = 0.0f;
    }
    if (truck.state == 1) vmax = std::min(vmax, std::sqrt(2 * 1.5f * std::max(0.0f, truck.len - truck.s)) + 0.3f);
    truck.speed += std::clamp(vmax - truck.speed, -5.0f * dt, 1.3f * dt);
    truck.speed = std::max(truck.speed, 0.0f);
    truck.s += truck.speed * dt;
    V2 d{truck.hx, truck.hz};
    pathAt(path, std::min(truck.s, truck.len), truck.pos, d);
    if (truck.state == 3 && truck.s < truck.revLen) d = {-d.x, -d.z};       // от магазина к дороге - задним ходом
    float k = std::min(1.0f, dt * (1.2f + truck.speed * 0.5f));                 // поворачивает плавно и только на ходу
    float hx = truck.hx + (d.x - truck.hx) * k, hz = truck.hz + (d.z - truck.hz) * k, l = std::hypot(hx, hz);
    if (l > 1e-4f) { truck.hx = hx / l; truck.hz = hz / l; }
    if (truck.s >= truck.len) {
        if (truck.state == 1) {
            truck.state = 2; truck.wait = 0;
            truck.hx = d.x; truck.hz = d.z;
            if (truck.lot >= 0 && (lots[truck.lot].job || manager)) say(TextFormat("Грузовик приехал: в кузове коробок — %d. Грузчики сами занесут их и расставят", (int)truck.load.size()), 6.0f);
            else say(TextFormat("Грузовик приехал: в кузове коробок — %d. Заберите их и занесите в магазин", (int)truck.load.size()), 6.0f);
            save();
        } else {
            truck.state = 0; truck.lot = -1;
        }
    }
}

bool Shop::truckBlocks(float x, float z, float rad) const {
    if (truck.state != 2) return false;
    float dx = x - truck.pos.x, dz = z - truck.pos.z;
    float lx = dx * truck.hz - dz * truck.hx, lz = dx * truck.hx + dz * truck.hz;
    return std::fabs(lx) < 1.05f + rad && lz > -2.9f - rad && lz < 2.95f + rad;
}

// ------------------------------------------------------------------ заказы
long long Shop::restockPlan(std::vector<std::pair<int, int>>* lines) const { return restockPlanFor(cur, lines, nullptr); }

// шаг 5.43: то же для любого своего магазина (управляющий заказывает товар во все). soldOut - какого-то товара не осталось совсем
long long Shop::restockPlanFor(int li, std::vector<std::pair<int, int>>* lines, bool* soldOut) const {
    if (soldOut) *soldOut = false;
    if (li < 0 || li >= (int)lots.size()) return 0;
    const int cur = li;
    const Lot& L = lots[cur];
    std::vector<int> miss(defs.size(), 0), have(defs.size(), 0), packs0(defs.size(), 0);
    for (const PlacedItem& it : L.items) {
        const ItemDef& D = defs[it.def];
        if (D.units > 0) { miss[it.def] += D.units - qtyOf(it); have[it.def] += qtyOf(it); packs0[it.def]++; }
    }
    if (soldOut)
        for (size_t d = 0; d < defs.size(); d++) {
            if (!packs0[d] || defs[d].made) continue;
            int coming = 0;
            for (const Crate& c : L.crates) if (c.def == (int)d) coming += c.n;
            for (const Order& o : orders) if (o.lot == cur) for (const Crate& c : o.boxes) if (c.def == (int)d) coming += c.n;
            if (truck.state != 0 && truck.lot == cur) for (const TBox& b : truck.load) if (b.c.def == (int)d) coming += b.c.n;
            if (have[d] == 0 && coming == 0) *soldOut = true;
        }
    // то, что уже едет или лежит в коробках, второй раз не заказываем
    for (const Crate& c : L.crates) miss[c.def] -= c.n;
    if (holding && cur == this->cur) miss[hold.def] -= hold.n;
    for (const Order& o : orders)
        if (o.lot == cur) for (const Crate& c : o.boxes) miss[c.def] -= c.n;
    if (truck.state != 0 && truck.lot == cur)
        for (const TBox& b : truck.load) miss[b.c.def] -= b.c.n;
    long long cost = 0;
    for (size_t d = 0; d < defs.size(); d++) {
        if (defs[d].units <= 0 || defs[d].made || miss[d] <= 0) continue;
        int packs = (miss[d] + defs[d].units - 1) / defs[d].units;
        cost += (long long)packs * defs[d].price;
        if (lines) lines->push_back({(int)d, packs});
    }
    return cost;
}

// шаг 5.43: заказ недостающего товара в любой свой магазин (так заказывает управляющий)
bool Shop::orderFor(int li, bool quiet) {
    if (li < 0 || li >= (int)lots.size() || lots[li].state == 0) return false;
    std::vector<std::pair<int, int>> lines;
    restockPlanFor(li, &lines, nullptr);
    if (lines.empty()) return false;
    Order o;
    o.lot = li; o.eta = SUP[0].eta;
    long long sum = 0;
    for (auto& ln : lines)
        for (const Crate& c : boxesFor(ln.first, ln.second)) {
            o.boxes.push_back(c);
            sum += (long long)std::lround((double)defs[c.def].price * c.n / defs[c.def].units);
        }
    const long long total = sum + SUP[0].fee;
    if (money < total) {
        if (!quiet || mgrNoMoneyT <= 0) { say(TextFormat("Управляющий не смог заказать товар в «%s»: нужно %s ₽", lots[li].name.c_str(), fmtMoney(total)), 5.0f); mgrNoMoneyT = 90.0f; }
        return false;
    }
    money -= total; dayBuy += total;
    pushOrderSplit(o);
    say(TextFormat("Управляющий заказал товар в «%s» на %s ₽", lots[li].name.c_str(), fmtMoney(total)), 4.5f);
    save();
    return true;
}

// свободное место на складском стеллаже: по две коробки на полку
bool Shop::rackSpot(int li, Crate& c) const {
    if (li < 0 || li >= (int)lots.size()) return false;
    const Lot& L = lots[li];
    const int bd = defIndex("box_cardboard");
    const float s = crateScale(c.def), bh = (bd >= 0 ? defs[bd].h : 0.34f) * s;
    for (const PlacedItem& H : L.items) {
        const ItemDef& HD = defs[H.def];
        if (H.host || HD.lv.empty() || HD.id.compare(0, 5, "rack_") != 0) continue;
        bool used = false;                       // стеллаж с товаром - торговый, коробки туда не ставят
        for (const PlacedItem& o : L.items) if (o.host == H.id) { used = true; break; }
        if (used) continue;
        const P2 hu = {std::cos(H.ang), std::sin(H.ang)};
        for (const ItemLevel& l : HD.lv) {
            if (l.clear < bh + 0.02f || l.y > 1.6f) continue;
            for (int k = 0; k < 2; k++) {
                const float mx = (k ? 0.22f : -0.22f) * std::min(1.0f, (l.x1 - l.x0) / 0.9f);
                const P2 q = {H.x + hu.x * mx, H.y + hu.y * mx};
                const float hh = H.h + l.y;
                bool busy = false;
                for (const Crate& o : L.crates) if (std::fabs(o.h - hh) < 0.1f && std::hypot(o.x - q.x, o.y - q.y) < 0.3f) { busy = true; break; }
                if (busy) continue;
                c.x = q.x; c.y = q.y; c.h = hh; c.ang = H.ang;
                return true;
            }
        }
    }
    return false;
}

void Shop::quickOrder() {
    if (cur < 0 || lots[cur].state == 0) return;
    std::vector<std::pair<int, int>> lines;
    restockPlan(&lines);
    if (lines.empty()) { say("Заказывать нечего: полки полные или товар уже едет / лежит в коробках", 3.5f); return; }
    Order o;
    o.lot = cur; o.eta = SUP[0].eta;
    long long sum = 0;
    bool cut = false;
    for (auto& ln : lines) {
        for (const Crate& c : boxesFor(ln.first, ln.second)) {
            o.boxes.push_back(c);
            sum += (long long)std::lround((double)defs[c.def].price * c.n / defs[c.def].units);
        }
    }
    long long total = sum + SUP[0].fee;
    if (money < total) { say(TextFormat("Не хватает денег на заказ: нужно %s ₽ (товар и доставка)", fmtMoney(total)), 4.0f); return; }
    money -= total;
    dayBuy += total;
    cut = pushOrderSplit(o) > 1;
    say(TextFormat(cut ? "Заказано на %s ₽. Товара много: грузовики приедут один за другим" : "Товар заказан на %s ₽ с доставкой. Грузовик приедет примерно через минуту", fmtMoney(total)), 5.0f);
    save();
}

// шаг 5.36: большой заказ не отклоняется, а делится на несколько грузовиков (по TRUCK_MAX коробок); они приезжают один за другим
int Shop::pushOrderSplit(const Order& o) {
    int n = 0;
    for (size_t a = 0; a < o.boxes.size(); a += TRUCK_MAX, n++) {
        Order part; part.lot = o.lot; part.eta = o.eta + n * 4.0f;
        part.boxes.assign(o.boxes.begin() + a, o.boxes.begin() + std::min(o.boxes.size(), a + (size_t)TRUCK_MAX));
        orders.push_back(std::move(part));
    }
    return n;
}

bool Shop::placeCart() {
    if (cur < 0 || lots[cur].state == 0) return false;
    Order o;
    o.lot = shipTarget(); o.eta = SUP[supplier].eta;
    long long sum = 0;
    for (size_t d = 0; d < cart.size() && d < defs.size(); d++) {
        if (cart[d] <= 0) continue;
        for (const Crate& c : boxesFor((int)d, cart[d])) o.boxes.push_back(c);
        sum += (long long)std::lround((double)defs[d].price * cart[d] * SUP[supplier].mult);
    }
    if (o.boxes.empty()) { say("Корзина пуста"); return false; }
    long long total = sum + SUP[supplier].fee;
    if (money < total) { say(TextFormat("Не хватает денег: заказ стоит %s ₽", fmtMoney(total)), 4.0f); return false; }
    money -= total;
    dayBuy += total;
    int trucks = pushOrderSplit(o);
    std::fill(cart.begin(), cart.end(), 0);
    if (trucks > 1) say(TextFormat("Заказ оплачен: %s ₽. Товар привезут %d грузовика, один за другим — встречайте", fmtMoney(total), trucks), 6.0f);
    else say(TextFormat("Заказ оплачен: %s ₽. Грузовик приедет ко входу — встречайте", fmtMoney(total)), 5.0f);
    save();
    return true;
}

bool Shop::orderNow(const std::string& spec, float eta) {
    int lot = cur >= 0 && lots[cur].state != 0 ? cur : ownedLot();
    if (lot < 0) return false;
    Order o;
    o.lot = lot; o.eta = std::max(0.0f, eta);
    std::string s = spec;
    for (char& ch : s) if (ch == ',') ch = ' ';
    std::istringstream ss(s);
    std::string tok;
    while (ss >> tok) {
        int cnt = 1;
        size_t c = tok.find(':');
        if (c != std::string::npos) { cnt = std::max(1, atoi(tok.c_str() + c + 1)); tok = tok.substr(0, c); }
        int d = defIndex(tok);
        if (d < 0) { TraceLog(LOG_WARNING, "заказ: нет предмета %s", tok.c_str()); continue; }
        for (const Crate& b : boxesFor(d, cnt)) if ((int)o.boxes.size() < TRUCK_MAX) o.boxes.push_back(b);
    }
    if (o.boxes.empty()) return false;
    if (eta < 0 && truck.state == 0 && planTruck(lot)) {       // сразу у входа (для снимков)
        truck.lot = lot;
        loadTruck(o.boxes);
        truck.state = 2; truck.wait = 0;
        V2 d{0, 1};
        truck.len = pathLen(truck.path);
        pathAt(truck.path, truck.len, truck.pos, d);
        truck.hx = d.x; truck.hz = d.z;
        return true;
    }
    orders.push_back(o);
    return true;
}

// автотесты: куда встанет грузовик у каждого помещения
void Shop::debugTruckPlan() {
    for (int i = 0; i < (int)city->premises.size(); i++) {
        planTruck(i);
        const Premise& p = city->premises[i];
        V2 e = truck.path.back();
        V2 a = truck.path[truck.path.size() - 2];
        float dl = std::max(1e-4f, std::hypot(e.x - a.x, e.z - a.z));
        V2 d = {(e.x - a.x) / dl, (e.z - a.z) / dl};
        int hit = 0;
        for (float k = -2.8f; k <= 2.8f; k += 0.7f) hit += city->blocked(e.x + d.x * k, e.z + d.z * k, 1.1f) ? 1 : 0;
        float side = (p.door.x - e.x) * (-d.z) + (p.door.z - e.z) * d.x;       // > 0: вход справа по ходу
        printf("TRUCKPLAN %2d %-8s dist=%5.1f pts=%d rev=%4.1f blocked=%d side=%+.1f len=%.0f\n", i, p.type.c_str(), std::hypot(e.x - p.door.x, e.z - p.door.z),
               (int)truck.path.size(), truck.revLen, hit, side, pathLen(truck.path));
    }
    truck.path.clear(); truck.pathOut.clear(); truck.revLen = 0;
}

// автотесты: место в 1,5 м за откинутым бортом и направление взгляда на кузов
bool Shop::debugAtTruck(Vector3& player, float& yaw) const {
    if (truck.state != 2) return false;
    player.x = truck.pos.x - truck.hx * 4.6f; player.z = truck.pos.z - truck.hz * 4.6f;
    yaw = std::atan2(truck.hx, -truck.hz);
    return true;
}

bool Shop::debugHold(const std::string& id, bool open) {
    int d = defIndex(id);
    if (d < 0) return false;
    hold = Crate();
    hold.def = d; hold.n = defs[d].units > 0 ? defs[d].units * PACKS_PER_BOX : 1;
    holding = true; boxOpen = open;
    gAng = 0; snapQ = 0; wallDh = 0; grabOff = {0, 0};
    return true;
}

std::string Shop::deliveryInfo() const {
    int crates = 0;
    for (const Lot& l : lots) crates += (int)l.crates.size();
    V2 door{0, 0};
    if (truck.lot >= 0) door = city->premises[truck.lot].door;
    return TextFormat("orders=%d truck=%d load=%d crates=%d hold=%d open=%d ghost=%d/%d pos=%.1f,%.1f head=%.2f,%.2f door=%.1f,%.1f dist=%.1f", (int)orders.size(), truck.state, (int)truck.load.size(), crates,
                      holding ? 1 : 0, boxOpen ? 1 : 0, ghost.on ? 1 : 0, ghost.ok ? 1 : 0, truck.pos.x, truck.pos.z, truck.hx, truck.hz, door.x, door.z,
                      std::hypot(truck.pos.x - door.x, truck.pos.z - door.z));
}

// автотесты: 1 - перенести верхнюю коробку из кузова на пол магазина; 2 - распаковать коробки в редакторе нельзя, только вручную
int Shop::debugTruck(int what) {
    if (what == 1 && truck.state == 2 && !truck.load.empty() && truck.lot >= 0) {
        int keep = cur;
        if (cur != truck.lot) setCurrent(truck.lot);
        const Premise& p = city->premises[truck.lot];
        P2 in = toL(p.door.x - p.n.x * 1.6f, p.door.z - p.n.z * 1.6f), q;
        if (freeSpot(in, q)) {
            Crate c = truck.load.back().c;
            truck.load.pop_back();
            c.x = q.x; c.y = q.y; c.ang = 0.3f * (float)lots[cur].crates.size();
            lots[cur].crates.push_back(c);
        }
        if (keep >= 0 && keep != cur) setCurrent(keep);
    }
    return (int)truck.load.size();
}

// ------------------------------------------------------------------ коробка в руках
static Rectangle dBtnRect(int k, int SW, int SH) {
    float w = 118, h = 38;
    return {SW - w - 10, SH - 60.0f - (2 - k) * (h + 8) - h, w, h};
}

bool Shop::deliveryUi(Vector2 p, int SW, int SH) const {
    if (!plat::touch) return false;
    for (int k = 0; k < 3; k++) {
        if (!(holding || (aimKind && k == 2))) continue;
        Rectangle r = dBtnRect(k, SW, SH);
        if (CheckCollisionPointRec(p, {r.x - 4, r.y - 5, r.width + 8, r.height + 10})) return true;
    }
    return false;
}

bool Shop::fpGhost(Vector3 player, float yaw, float pitch) {
    ghost = Ghost();
    if (cur < 0 || !inside || lots[cur].state == 0) return false;
    Vector3 f = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    P2 l = toL(player.x, player.z);
    fpO = {l.x, player.y - FY, l.y};
    fpD = {f.x * fr.ex.x + f.z * fr.ex.z, f.y, f.x * fr.ey.x + f.z * fr.ey.z};
    bool v3 = view3d;
    view3d = true; fpRay = true;
    computeGhost(hold.def, 0, {0, 0}, false);
    fpRay = false; view3d = v3;
    if (!ghost.on) return false;
    const ItemDef& D = defs[hold.def];
    if (ghost.ok && std::hypot(ghost.it.x - l.x, ghost.it.y - l.y) > PLACE_REACH + 0.4f) { ghost.ok = false; ghost.why = "Слишком далеко — подойдите ближе"; }
    if (ghost.ok && D.solid && !ghost.it.host) {
        Obb b = obbOf(ghost.it);
        P2 v = {-b.u.y, b.u.x};
        float du = (l.x - b.c.x) * b.u.x + (l.y - b.c.y) * b.u.y, dv = (l.x - b.c.x) * v.x + (l.y - b.c.y) * v.y;
        if (std::fabs(du) < b.hu + 0.3f && std::fabs(dv) < b.hv + 0.3f) { ghost.ok = false; ghost.why = "Отойдите: вы стоите на этом месте"; }
    }
    return true;
}

void Shop::placeFromBox() {
    if (!holding || !boxOpen || cur < 0) return;
    if (!ghost.on) { say("Наведите прицел на пол, полку или стену", 2.5f); return; }
    if (!ghost.ok) { say(ghost.why, 2.5f); return; }
    Lot& lot = lots[cur];
    const ItemDef& D = defs[hold.def];
    PlacedItem it = ghost.it;
    it.id = lot.nextId++;
    if (D.units > 0) { int q = std::min(D.units, hold.n); it.qty = q == D.units ? -1 : q; hold.n -= q; }
    else hold.n--;
    if (D.units > 0) dropEmptyUnder(cur, it);       // шаг 5.43: новый товар встал на место распроданного - пустые упаковки под ним убираются
    lot.items.push_back(it);
    rebuildItemFx();
    if (hold.n <= 0) { holding = false; boxOpen = false; ghost.on = false; say(TextFormat("%s — на месте. Коробка пуста", D.name.c_str()), 2.5f); }
    save();
}

void Shop::spreadGoods() {
    if (!holding || cur < 0 || !inside || lots[cur].state == 0) return;
    const ItemDef& D = defs[hold.def];
    if (D.units <= 0) { say("В этой коробке не товар: откройте её и поставьте предмет на место", 3.0f); return; }
    int moved = 0;
    for (PlacedItem& it : lots[cur].items) {
        if (it.def != hold.def || hold.n <= 0) continue;
        int q = qtyOf(it), miss = D.units - q;
        if (miss <= 0) continue;
        int take = std::min(miss, hold.n);
        it.qty = q + take;
        if (it.qty >= D.units) it.qty = -1;
        hold.n -= take; moved += take;
    }
    if (!moved) { say("На полках нет начатых упаковок этого товара. Откройте коробку и выложите товар на полку", 4.0f); return; }
    if (hold.n <= 0) { holding = false; boxOpen = false; ghost.on = false; say(TextFormat("Разложено по полкам: %d шт. Коробка пуста", moved), 3.0f); }
    else say(TextFormat("Разложено по полкам: %d шт. В коробке осталось %d", moved, hold.n), 3.0f);
    save();
}

void Shop::dropBox(Vector3 player, float yaw) {
    if (!holding) return;
    if (cur < 0 || !inside || lots[cur].state == 0) { say("Коробку можно поставить только в своём магазине — занесите её внутрь", 3.0f); return; }
    P2 want = toL(player.x + std::sin(yaw) * 0.95f, player.z - std::cos(yaw) * 0.95f), q;
    if (!freeSpot(want, q) || std::hypot(q.x - want.x, q.y - want.y) > 2.5f) { say("Здесь нет места для коробки", 2.5f); return; }
    Crate c = hold;
    c.x = q.x; c.y = q.y; c.h = 0;
    c.ang = std::round(std::atan2(fr.ey.x * std::sin(yaw) - fr.ey.z * std::cos(yaw), fr.ex.x * std::sin(yaw) - fr.ex.z * std::cos(yaw)) / 0.2618f) * 0.2618f;
    lots[cur].crates.push_back(c);
    holding = false; boxOpen = false; ghost.on = false;
    save();
}

void Shop::deliveryUpdate(float dt, Vector3 player, float yaw, float pitch, const CarryIn& in) {
    const bool keyE = IsKeyPressed(KEY_E) && !tillUi();      // шаг 5.16: пока открыта касса, E пробивает товар, а не берёт коробки
    truckStep(std::min(dt, 0.1f));
    planStep(std::min(dt, 0.1f));          // шаг 5.40: грузчики несут привезённое и ставят по проекту
    lastPlayer = player; lastYaw = yaw; lastPitch = pitch;
    aimKind = 0; aimIdx = -1; aimCook = 0;
    if (!in.keys || editor || pc) { if (!editor) ghost.on = false; return; }
    const int SW = GetScreenWidth(), SH = GetScreenHeight();
    Vector3 f = {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    int bd = defIndex("box_cardboard");
    float bh = bd >= 0 ? defs[bd].h : 0.34f;
    bool tap[3] = {false, false, false};
    if (plat::touch) for (int k = 0; k < 3; k++) tap[k] = plat::pressedIn(dBtnRect(k, SW, SH));

    if (!holding) {
        // на какую коробку смотрит игрок
        float best = REACH;
        auto test = [&](Vector3 c, float r, int kind, int idx) {
            Vector3 oc = Vector3Subtract(c, player);
            float t = Vector3DotProduct(oc, f);
            if (t < 0.15f || t > best) return;
            Vector3 q = Vector3Add(player, Vector3Scale(f, t));
            if (Vector3Distance(q, c) > r) return;
            best = t; aimKind = kind; aimIdx = idx;
        };
        if (truck.state == 2)
            for (size_t i = 0; i < truck.load.size(); i++) {
                float s = crateScale(truck.load[i].c.def);
                Vector3 c = truckBoxPos(truck.load[i]);
                c.y += bh * s / 2;
                test(c, 0.34f * s, 1, (int)i);
            }
        if (cur >= 0 && lots[cur].state != 0)
            for (size_t i = 0; i < lots[cur].crates.size(); i++) {
                const Crate& c = lots[cur].crates[i];
                float s = crateScale(c.def);
                V2 w = toW({c.x, c.y});
                test({w.x, FY + c.h + bh * s / 2, w.z}, 0.34f * s, 2, (int)i);
            }
        if (aimKind == 1) {                 // из стопки берётся верхняя коробка
            for (size_t i = 0; i < truck.load.size(); i++)
                if (truck.load[i].col == truck.load[aimIdx].col && truck.load[i].lvl > truck.load[aimIdx].lvl) aimIdx = (int)i;
        }
        aimOven = aimKind ? 0 : ovenAimed(player, f);
        if (aimOven && (keyE || tap[2] || (in.click && !nearPc))) { ovenTake(aimOven); ghost.on = false; return; }
        aimCook = (aimKind || aimOven) ? 0 : deviceAimed(player, f, 1);          // шаг 5.6: станция готовки - следующий шаг рецепта
        if (aimCook && (keyE || tap[2] || (in.click && !nearPc))) { cookPress(cur, aimCook, false); ghost.on = false; return; }
        if (aimKind && (keyE || tap[2] || (in.click && !nearPc))) {
            if (aimKind == 1) { hold = truck.load[aimIdx].c; truck.load.erase(truck.load.begin() + aimIdx); }
            else { hold = lots[cur].crates[aimIdx]; lots[cur].crates.erase(lots[cur].crates.begin() + aimIdx); }
            holding = true; boxOpen = false; aimKind = 0; aimIdx = -1;
            gAng = 0; snapQ = 0; wallDh = 0; grabOff = {0, 0};
        }
        ghost.on = false;
        return;
    }
    bool own = cur >= 0 && inside && lots[cur].state != 0;
    aimCook = (own && !boxOpen && defs[hold.def].ing >= 0) ? deviceAimed(player, f, 1) : 0;
    if (aimCook) {                      // в руках ингредиенты, перед игроком станция
        ghost.on = false;
        if (keyE || in.click || tap[2]) cookLoad(aimCook);
        else if (tap[1]) dropBox(player, yaw);
        return;
    }
    aimOven = (own && !boxOpen && defs[hold.def].bake >= 0) ? ovenAimed(player, f) : 0;
    if (aimOven) {                      // в руках заготовки, перед игроком печь
        ghost.on = false;
        if (keyE || in.click || tap[2]) ovenLoad(aimOven);
        else if (tap[1]) dropBox(player, yaw);
        return;
    }
    if (!boxOpen) {
        ghost.on = false;
        if (keyE || tap[1]) dropBox(player, yaw);
        else if (in.click || IsKeyPressed(KEY_Q) || tap[2]) {
            if (!own) say("Коробки распаковывают в своём магазине — занесите её внутрь", 3.0f);
            else if (defs[hold.def].bake >= 0) say(defs[hold.def].mw ? "Заморозку на полки не кладут: донесите коробку до микроволновки и нажмите E" : "Заготовки на полки не кладут: донесите коробку до печи и нажмите E", 4.0f);
            else if (defs[hold.def].ing >= 0) say("Ингредиенты на полки не кладут: донесите коробку до станции готовки и нажмите E", 4.0f);
            else { boxOpen = true; gAng = 0; snapQ = 0; wallDh = 0; grabOff = {0, 0}; }
        } else if (tap[0]) spreadGoods();
        return;
    }
    if (!own) { boxOpen = false; ghost.on = false; return; }
    // коробка открыта: силуэт предмета там, куда смотрит игрок
    if (IsKeyPressed(KEY_R) || tap[1]) { gAng += QUARTER; if (gAng > PI) gAng -= 2 * PI; snapQ = (snapQ + 1) % 4; }
    if (in.wheel != 0) { gAng += (in.wheel > 0 ? 1 : -1) * 15 * DEG2RAD; if (gAng > PI) gAng -= 2 * PI; if (gAng < -PI) gAng += 2 * PI; }
    fpGhost(player, yaw, pitch);
    if (in.rclick || IsKeyPressed(KEY_Q) || tap[0]) { boxOpen = false; ghost.on = false; return; }
    if (in.click || keyE || tap[2]) {
        placeFromBox();
        if (holding && boxOpen) fpGhost(player, yaw, pitch);
    }
}

void Shop::drawDelivery(int SW, int SH, bool walking) {
    if (!walking || editor || pc) return;
    const Color good = {150, 235, 165, 255}, warn = {255, 205, 130, 255}, bad = {255, 140, 130, 255};
    // плашка доставки: где грузовик и сколько коробок в кузове
    {
        std::string st; Color sc = warn;
        if (truck.state == 1) st = "Грузовик подъезжает";
        else if (truck.state == 2 && !truck.load.empty()) { st = TextFormat("Грузовик у входа · коробок: %d", (int)truck.load.size()); sc = good; }
        else if (truck.state == 2 || truck.state == 3) { st = "Грузовик уезжает"; sc = {200, 208, 222, 255}; }
        else if (!orders.empty()) {
            float e = 1e9f;
            for (const Order& o : orders) e = std::min(e, o.eta);
            st = TextFormat("Доставка через %d с", (int)std::ceil(std::max(0.0f, e)));
        }
        if (!st.empty()) {
            float w = uiMeasure(st.c_str(), 13, true).x + 22;
            ui::pill({SW / 2.0f - w / 2, 8, w, 24}, {10, 14, 22, 140});
            uiTextC(st.c_str(), SW / 2.0f, 20, 13, sc, true);
        }
    }
    bool own = cur >= 0 && inside && lots[cur].state != 0;
    std::string l1, l2;
    Color c1 = WHITE;
    const char* btn[3] = {nullptr, nullptr, nullptr};
    int cookTone = 0; const char* cookBtn = nullptr;
    if (aimCook && cur >= 0 && cookHint(aimCook, l1, l2, cookTone, cookBtn)) {      // шаг 5.6: подсказка у станции готовки
        c1 = cookTone == 1 ? good : cookTone == 2 ? warn : WHITE;
        if (cookBtn) btn[2] = cookBtn;
        if (holding) btn[1] = "На пол";
    } else if (aimOven && cur >= 0) {            // шаг 5.5: подсказка у печи
        const OvenJob* j = const_cast<Shop*>(this)->ovenJob(cur, aimOven);
        int oi = findItem(aimOven);
        const bool mwv = oi >= 0 && defs[lots[cur].items[oi].def].mw;        // микроволновка: те же действия, другие слова
        const char* on = mwv ? "Микроволновка" : "Печь";
        if (holding) {
            l1 = j ? std::string(TextFormat("%s занята", on)) : std::string(TextFormat("%s свободна · в коробке %d шт.", on, hold.n));
            l2 = plat::touch ? "" : (j ? "дождитесь выпечки и заберите её" : mwv ? "E или ЛКМ — поставить греться" : "E или ЛКМ — загрузить в печь");
            if (!j) btn[2] = mwv ? "Греть" : "В печь"; else c1 = warn;
            btn[1] = "На пол";
        } else if (j && j->left > 0) {
            l1 = TextFormat(mwv ? "Греется: %s — %d шт. · ещё %d мин" : "В печи: %s — %d шт. · ещё %d мин", defs[j->def].name.c_str(), j->n, (int)std::ceil(j->left));
            c1 = warn;
        } else if (j) {
            l1 = TextFormat("Готово: %s — %d шт.", defs[j->def].name.c_str(), j->n);
            l2 = plat::touch ? "" : (defs[j->def].need == 6 ? "E или ЛКМ — забрать и отнести в тепловую витрину" : "E или ЛКМ — забрать и отнести на хлебную витрину");
            btn[2] = "Забрать"; c1 = good;
        } else {
            l1 = TextFormat("%s пуста", on);
            l2 = mwv ? "принесите коробку замороженной выпечки (рынок → Уличная еда)" : "принесите коробку замороженных заготовок (рынок → Товар)";
        }
    } else if (!holding) {
        if (!aimKind) {
            // грузовик стоит, а игрок далеко - напоминание
            return;
        }
        const Crate& c = aimKind == 1 ? truck.load[aimIdx].c : lots[cur].crates[aimIdx];
        const ItemDef& D = defs[c.def];
        l1 = D.units > 0 ? std::string(TextFormat("Коробка: %s — %d шт.", D.name.c_str(), c.n)) : "Коробка: " + D.name;
        l2 = plat::touch ? "" : "E или ЛКМ — взять коробку";
        btn[2] = "Взять";
    } else {
        const ItemDef& D = defs[hold.def];
        std::string what = D.units > 0 ? std::string(TextFormat("%s — в коробке %d шт.", D.name.c_str(), hold.n)) : D.name;
        if (!boxOpen) {
            l1 = "В руках коробка: " + what;
            if (own) {
                l2 = plat::touch ? "" : (D.units > 0 ? "ЛКМ — открыть · E — поставить на пол · G — разложить по начатым упаковкам" : "ЛКМ — открыть коробку · E — поставить на пол");
                btn[2] = "Открыть"; btn[1] = "На пол"; if (D.units > 0) btn[0] = "Разложить";
            } else { l2 = "Занесите коробку в свой магазин"; c1 = warn; }
        } else {
            l1 = what;
            if (ghost.on && !ghost.ok) { l1 += " · " + ghost.why; c1 = bad; }
            else if (!ghost.on) { l1 += D.kind == 2 ? " · наведите на стену" : D.kind == 3 ? " · наведите на потолок или пол" : D.kind == 1 ? " · наведите на полку или пол" : " · наведите на пол"; c1 = warn; }
            else c1 = good;
            l2 = plat::touch ? "" : "ЛКМ — поставить · R — повернуть на 90° · колесо — точнее · ПКМ — закрыть коробку";
            btn[2] = "Поставить"; btn[1] = "Повернуть"; btn[0] = "Закрыть";
        }
    }
    // прицел
    float cx = SW / 2.0f, cy = SH / 2.0f;
    DrawCircle((int)cx, (int)cy, 4.5f, {0, 0, 0, 120});
    DrawCircle((int)cx, (int)cy, 2.5f, boxOpen && holding ? (ghost.on && ghost.ok ? good : bad) : Color{255, 255, 255, 235});
    // подсказка
    float w1 = uiMeasure(l1.c_str(), 14, true).x, w2 = l2.empty() ? 0 : uiMeasure(l2.c_str(), 12).x;
    float bw = std::max(w1, w2) + 24, bh = l2.empty() ? 28.0f : 46.0f;
    float by = cy + SH * 0.09f;
    if (by + bh > SH - 100.0f) by = SH - 100.0f - bh;
    ui::pill({cx - bw / 2, by, bw, bh}, {10, 14, 22, 150});
    uiTextC(l1.c_str(), cx, by + 14, 14, c1, true);
    if (!l2.empty()) uiTextC(l2.c_str(), cx, by + 33, 12, {215, 222, 232, 255});
    if (plat::touch) {
        const Color cg = {46, 125, 70, 235}, cn = {60, 70, 88, 235}, cb = {40, 100, 170, 235};
        for (int k = 0; k < 3; k++) {
            if (!btn[k]) continue;
            Rectangle r = dBtnRect(k, SW, SH);
            ui::face(r, k == 2 ? cg : (k == 1 ? cb : cn));
            uiTextC(btn[k], r.x + r.width / 2, r.y + r.height / 2, 15, WHITE, true);
        }
    }
}

// ------------------------------------------------------------------ отрисовка: грузовик, коробки
void Shop::submitDelivery(Vector3 cam) {
    if (boxModel == -2) { int bd = defIndex("box_cardboard"); boxModel = bd >= 0 ? modelOf(bd) : -1; }
    if (truckModel == -2) truckModel = mdl::item("truck");
    int bd = defIndex("box_cardboard");
    float bh = bd >= 0 ? defs[bd].h : 0.34f;
    (void)bh;
    if (truck.state != 0 && truckModel >= 0 && !editor && std::hypot(cam.x - truck.pos.x, cam.z - truck.pos.z) < 400.0f) {
        Matrix tm = truckMatrix();
        mdl::dynAddOut(truckModel, tm);
        if (boxModel >= 0)
            for (const TBox& b : truck.load) {
                float s = crateScale(b.c.def);
                Vector3 p = truckBoxPos(b);
                Matrix m = MatrixMultiply(MatrixScale(s, s, s), tm);
                m.m12 = p.x; m.m13 = p.y; m.m14 = p.z;
                mdl::dynAddOut(boxModel, m);
            }
    }
    if (boxModel < 0) return;
    planSubmit();
    // коробки на полу: в активном помещении и в соседних (их видно через витрины)
    bool moved = false;
    for (size_t i = 0; i < lots.size(); i++) {
        const Lot& L = lots[i];
        if (L.crates.empty()) continue;
        if ((int)i != cur) {
            if (editor || std::hypot(cam.x - L.c.x, cam.z - L.c.z) - L.rad > 60.0f) continue;
            setFrame((int)i); moved = true;
        }
        for (const Crate& c : L.crates) mdl::dynAdd(boxModel, crateMatrix(c, crateScale(c.def)));
        if ((int)i != cur && cur >= 0) { setFrame(cur); moved = false; }
    }
    if (moved && cur >= 0) setFrame(cur);
    // коробка в руках: перед игроком, внизу кадра
    if (holding && !boxOpen && !editor && !pc) {
        float s = std::min(crateScale(hold.def), 1.25f) * 0.8f;
        float fx = std::sin(lastYaw), fz = -std::cos(lastYaw);
        Matrix m = MatrixScale(s, s, s);
        Matrix r = MatrixIdentity();
        r.m0 = fz; r.m2 = -fx; r.m8 = fx; r.m10 = fz;
        m = MatrixMultiply(m, r);
        m.m12 = lastPlayer.x + fx * 0.78f; m.m13 = lastPlayer.y - 0.36f - 0.34f * s; m.m14 = lastPlayer.z + fz * 0.78f;
        if (inside) mdl::dynAdd(boxModel, m); else mdl::dynAddOut(boxModel, m);
    }
}

// ------------------------------------------------------------------ рынок на компьютере
static const float MK_ROW = 58;
static int gMktPending = -1;        // раздел, на который нажали: переключается перед следующим кадром (картинки готовятся вне рисования)
struct MkLayout { float x, y, w, h, lx, lw, rx, rw, top; int rows; };
static MkLayout mkLayout(int SW, int SH) {
    MkLayout L;
    L.w = std::min(1120.0f, SW - 24.0f); L.h = std::min(660.0f, SH - 24.0f);
    L.x = (SW - L.w) / 2; L.y = (SH - L.h) / 2;
    L.rw = std::clamp(L.w * 0.30f, 270.0f, 330.0f);
    L.rx = L.x + L.w - L.rw - 10;
    L.lx = L.x + 176; L.lw = L.rx - L.lx - 12;
    L.top = L.y + 52;
    L.rows = std::max(1, (int)((L.h - 52 - 46) / MK_ROW));
    return L;
}

void Shop::pcMarketUpdate(int SW, int SH) {
    if (cart.size() != defs.size()) cart.assign(defs.size(), 0);
    MkLayout L = mkLayout(SW, SH);
    if (gMktPending >= 0) { mktCat = gMktPending; mktScroll = 0; gMktPending = -1; }
    std::vector<int> list;
    for (size_t i = 0; i < defs.size(); i++)
        if (defs[i].catIdx == mktCat && !defs[i].made) list.push_back((int)i);
    int maxScroll = std::max(0, (int)list.size() - L.rows);
    float wheel = plat::wheel();
    if (wheel != 0) mktScroll -= wheel > 0 ? 1 : -1;
    if (IsKeyPressed(KEY_DOWN)) mktScroll++;
    if (IsKeyPressed(KEY_UP)) mktScroll--;
    mktScroll = std::clamp(mktScroll, 0, maxScroll);
    for (int r = -1; r <= L.rows && r + mktScroll < (int)list.size(); r++)
        if (r + mktScroll >= 0) mdl::thumb(modelOf(list[r + mktScroll]));   // картинки готовятся вне рисования кадра (с запасом на прокрутку)
}

void Shop::drawMarket(int SW, int SH) {
    if (cart.size() != defs.size()) cart.assign(defs.size(), 0);
    MkLayout L = mkLayout(SW, SH);
    const Color dim = {176, 186, 200, 255}, good = {140, 232, 156, 255}, warn = {255, 205, 130, 255}, bad = {255, 140, 130, 255};
    const Color cg = {46, 125, 70, 255}, cn = {62, 70, 86, 255};
    DrawRectangle(0, 0, SW, SH, {6, 10, 18, 200});
    ui::window({L.x, L.y, L.w, L.h}, nullptr, nullptr, {24, 100, 66, 255});
    uiText("РЫНОК · оптовые поставщики", L.x + 14, L.y + 10, 20, WHITE, true);
    const char* mt = TextFormat("Деньги: %s ₽", fmtMoney(money));
    uiText(mt, L.x + L.w - uiMeasure(mt, 18, true).x - 14, L.y + 11, 18, {190, 250, 200, 255}, true);

    // --- разделы
    float cy = L.top;
    const float cstep = std::min(46.0f, (L.h - 52 - 52) / std::max<size_t>(1, cats.size()));
    for (size_t i = 0; i < cats.size() && i < 14; i++) {
        Rectangle r = {L.x + 10, cy, 156, cstep - 6};
        int inCart = 0;
        for (size_t d = 0; d < defs.size(); d++) if (defs[d].catIdx == (int)i) inCart += cart[d];
        if (dButton(r, cats[i].c_str(), (int)i == mktCat ? cg : cn, 14)) gMktPending = (int)i;
        if (inCart) {
            DrawCircle((int)(r.x + r.width - 6), (int)(r.y + 6), 10, {220, 150, 40, 255});
            uiTextC(TextFormat("%d", inCart), r.x + r.width - 6, r.y + 6, 12, WHITE, true);
        }
        cy += cstep;
    }
    if (dButton({L.x + 10, L.y + L.h - 44, 156, 34}, "Назад (Esc)", cn, 14)) { pc = 1; return; }

    // --- товары раздела
    std::vector<int> list;
    for (size_t i = 0; i < defs.size(); i++)
        if (defs[i].catIdx == mktCat && !defs[i].made) list.push_back((int)i);
    int maxScroll = std::max(0, (int)list.size() - L.rows);
    mktScroll = std::clamp(mktScroll, 0, maxScroll);
    for (int r = 0; r < L.rows && r + mktScroll < (int)list.size(); r++) {
        int di = list[r + mktScroll];
        const ItemDef& D = defs[di];
        Rectangle row = {L.lx, L.top + r * MK_ROW, L.lw, MK_ROW - 5};
        ui::card(row, cart[di] ? Color{40, 62, 54, 255} : Color{40, 47, 60, 255});
        Rectangle tr = {row.x + 4, row.y + 3, MK_ROW - 11, MK_ROW - 11};
        ui::card(tr, {226, 229, 234, 255});
        Texture2D t = mdl::thumb(modelOf(di));
        if (t.id) DrawTexturePro(t, {0, 0, (float)t.width, -(float)t.height}, {tr.x + 2, tr.y + 2, tr.width - 4, tr.height - 4}, {0, 0}, 0, WHITE);
        float tx = tr.x + tr.width + 10;
        float bx = row.x + row.width - 136;
        std::string nm = D.name;
        while (nm.size() > 4 && uiMeasure(nm.c_str(), 15).x > bx - tx - 8) {         // длинное название обрезаем по буквам UTF-8
            size_t cut = nm.size() - 1;
            while (cut > 0 && (nm[cut] & 0xC0) == 0x80) cut--;
            nm = nm.substr(0, cut);
        }
        if (nm.size() != D.name.size()) nm += "…";
        uiText(nm.c_str(), tx, row.y + 6, 15, WHITE, false, false);
        uiText(TextFormat("%s ₽", fmtMoney((long long)std::lround(D.price * SUP[supplier].mult))), tx, row.y + 28, 15, good, true, false);
        const char* info = D.units > 0 ? TextFormat("упаковка %d шт. · %.0f ₽ за штуку", D.units, D.price * SUP[supplier].mult / D.units)
                                       : TextFormat("%.2f × %.2f × %.2f м%s", D.w, D.d, D.h, D.kind == 2 ? " · на стену" : D.kind == 3 ? " · на потолок" : D.kind == 1 ? " · на полку" : "");
        uiText(info, tx + 92, row.y + 30, 12.5f, dim, false, false);
        float by = row.y + (row.height - 38) / 2;
        if (D.cat == "Ресторан" && level() < 6 && !freeBuy) {      // шаг 5.39: ресторанная мебель - с 6 уровня
            cart[di] = 0;
            ui::card(row, {20, 24, 32, 150});
            uiTextC("с уровня 6", bx + 62, by + 20, 13, {255, 214, 150, 255}, true);
            continue;
        }
        if (D.units > 0 && !groupOpen(D.grp)) {       // шаг 5.3: нужен договор с поставщиком
            cart[di] = 0;
            ui::card(row, {20, 24, 32, 150});
            uiTextC(level() >= groupLevel(D.grp) ? "нужен договор" : TextFormat("с уровня %d", groupLevel(D.grp)), bx + 62, by + 12, 13, {255, 214, 150, 255}, true);
            uiTextC("«Поставщики»", bx + 62, by + 29, 11.5f, dim);
            continue;
        }
        if (dButton({bx, by, 38, 38}, "−", cn, 20, cart[di] > 0)) cart[di]--;
        uiTextC(TextFormat("%d", cart[di]), bx + 38 + 24, by + 19, 18, cart[di] ? WHITE : dim, true);
        if (dButton({bx + 38 + 48, by, 38, 38}, "+", cg, 20)) cart[di]++;
    }
    if (maxScroll > 0) {
        float yb = L.top + L.rows * MK_ROW + 2;
        if (dButton({L.lx, yb, L.lw / 2 - 4, 30}, "▲", cn, 15, mktScroll > 0)) mktScroll--;
        if (dButton({L.lx + L.lw / 2 + 4, yb, L.lw / 2 - 4, 30}, "▼", cn, 15, mktScroll < maxScroll)) mktScroll++;
    }

    // --- корзина
    float x = L.rx, y = L.top, w = L.rw;
    ui::card({x, y, w, L.h - 62}, {27, 33, 46, 255});
    x += 12; w -= 24; y += 10;
    uiText("Корзина", x, y, 18, WHITE, true, false);
    y += 28;
    long long sum = 0;
    int boxes = 0, linesN = 0, shown = 0;
    const int maxLines = std::max(2, (int)((L.h - 62 - 330) / 18));
    for (size_t d = 0; d < defs.size(); d++) {
        if (cart[d] <= 0) continue;
        long long ls = (long long)std::lround((double)defs[d].price * cart[d] * SUP[supplier].mult);
        sum += ls;
        boxes += (int)boxesFor((int)d, cart[d]).size();
        linesN++;
        if (shown >= maxLines) continue;
        std::string nm = defs[d].name;
        const char* tail = TextFormat("×%d  %s", cart[d], fmtMoney(ls));
        float tw = uiMeasure(tail, 13).x;
        while (nm.size() > 4 && uiMeasure(nm.c_str(), 13).x > w - tw - 12) {
            size_t cut = nm.size() - 1;
            while (cut > 0 && (nm[cut] & 0xC0) == 0x80) cut--;
            nm = nm.substr(0, cut);
        }
        uiText(nm.c_str(), x, y, 13, {225, 230, 238, 255}, false, false);
        uiText(tail, x + w - tw, y, 13, {225, 230, 238, 255}, false, false);
        y += 18; shown++;
    }
    if (!linesN) { uiText("Пусто. Нажимайте «+» у нужных товаров.", x, y, 13, dim, false, false); y += 18; }
    else if (linesN > shown) { uiText(TextFormat("…и ещё позиций: %d", linesN - shown), x, y, 13, dim, false, false); y += 18; }
    y += 8;
    uiText("Поставщик", x, y, 14, dim, false, false);
    y += 20;
    for (int s = 0; s < 2; s++) {
        Rectangle r = {x, y, w, 46};
        bool act = supplier == s;
        ui::face(r, act ? Color{36, 84, 130, 255} : Color{40, 47, 60, 255});
        DrawCircleLines((int)(r.x + 16), (int)(r.y + 23), 7, WHITE);
        if (act) DrawCircle((int)(r.x + 16), (int)(r.y + 23), 4, WHITE);
        uiText(SUP[s].name, r.x + 32, r.y + 5, 14.5f, WHITE, true, false);
        uiText(SUP[s].note, r.x + 32, r.y + 26, 11.5f, {205, 214, 226, 255}, false, false);
        if (plat::pressedIn(r)) supplier = s;
        y += 52;
    }
    {   // адрес доставки: если помещений несколько, заказ можно отправить в любое своё
        std::vector<int> mine;
        for (int i = 0; i < (int)lots.size(); i++) if (lots[i].state != 0) mine.push_back(i);
        if (mine.size() > 1) {
            int tgt = shipTarget();
            const Premise& tp = city->premises[tgt];
            Rectangle r = {x, y, w, 40};
            ui::face(r, {40, 47, 60, 255});
            uiText(tgt == cur ? "Куда везти: сюда" : "Куда везти: в другое помещение", r.x + 10, r.y + 4, 13.5f, WHITE, true, false);
            std::string a = tp.title + " · " + tp.addr;
            while (a.size() > 6 && uiMeasure(a.c_str(), 11.5f).x > w - 46) { a.pop_back(); while (!a.empty() && ((unsigned char)a.back() & 0xC0) == 0x80) a.pop_back(); }
            uiText(a.c_str(), r.x + 10, r.y + 22, 11.5f, {205, 214, 226, 255}, false, false);
            uiText("»", r.x + w - 22, r.y + 9, 18, WHITE, true, false);
            if (plat::pressedIn(r)) {
                size_t k = 0;
                while (k < mine.size() && mine[k] != tgt) k++;
                shipLot = mine[(k + 1) % mine.size()];
            }
            y += 46;
        }
    }
    y += 4;
    long long total = sum + (linesN ? SUP[supplier].fee : 0);
    uiText("Товары", x, y, 14, dim, false, false);
    { const char* s = TextFormat("%s ₽", fmtMoney(sum)); uiText(s, x + w - uiMeasure(s, 14).x, y, 14, WHITE, false, false); }
    y += 19;
    uiText("Доставка", x, y, 14, dim, false, false);
    { const char* s = TextFormat("%s ₽", fmtMoney(linesN ? SUP[supplier].fee : 0)); uiText(s, x + w - uiMeasure(s, 14).x, y, 14, WHITE, false, false); }
    y += 19;
    uiText("Коробок в кузове", x, y, 14, dim, false, false);
    { const char* s = boxes > TRUCK_MAX ? TextFormat("%d · грузовиков: %d", boxes, (boxes + TRUCK_MAX - 1) / TRUCK_MAX) : TextFormat("%d из %d", boxes, TRUCK_MAX); uiText(s, x + w - uiMeasure(s, 14).x, y, 14, WHITE, false, false); }
    y += 24;
    bool can = linesN > 0 && money >= total;
    if (dButton({x, y, w, 44}, linesN ? TextFormat("Заказать · %s ₽", fmtMoney(total)) : "Заказать", cg, 17, can)) placeCart();
    y += 50;
    if (linesN && money < total) { uiText("Не хватает денег", x, y, 13.5f, bad, false, false); y += 18; }
    else if (boxes > TRUCK_MAX) { uiText(TextFormat("Привезут %d грузовика, один за другим", (boxes + TRUCK_MAX - 1) / TRUCK_MAX), x, y, 13.5f, good, false, false); y += 18; }
    if (linesN && dButton({x + w - 120, y, 120, 26}, "Очистить", cn, 13)) std::fill(cart.begin(), cart.end(), 0);
    // --- что уже едет
    float sy = L.y + L.h - 10 - 60;
    DrawRectangle((int)x, (int)sy - 6, (int)w, 1, {70, 78, 92, 255});
    int waiting = 0; float soon = 1e9f;
    for (const Order& o : orders) { waiting++; soon = std::min(soon, o.eta); }
    if (truck.state == 2) uiText(TextFormat("Грузовик у входа: в кузове %d кор.", (int)truck.load.size()), x, sy, 13.5f, good, false, false);
    else if (truck.state == 1) uiText("Грузовик подъезжает к магазину", x, sy, 13.5f, good, false, false);
    else if (truck.state == 3) uiText("Грузовик разгружен и уезжает", x, sy, 13.5f, dim, false, false);
    else if (!waiting) uiText("Заказов в пути нет", x, sy, 13.5f, dim, false, false);
    if (waiting) uiText(soon > 1 ? TextFormat("Заказов в пути: %d · ближайший через %d с", waiting, (int)std::ceil(soon)) : TextFormat("Заказов в пути: %d · ждёт, пока уедет грузовик", waiting),
                        x, sy + (truck.state ? 19 : 0), 13.5f, warn, false, false);
    uiText("Коробки заберите из кузова сами.", x, sy + 38, 12.5f, dim, false, false);
}


// ------------------------------------------------------------------ шаг 5.5: пекарня
// Выпечку нельзя купить готовой: на рынке берут замороженные заготовки, пекут их в печи и только потом
// выкладывают на хлебную витрину. К утру непроданная выпечка списывается.
static const float BAKE_MIN = 25.0f;          // игровых минут на одну загрузку печи

OvenJob* Shop::ovenJob(int lot, int item) {
    if (lot < 0 || lot >= (int)lots.size()) return nullptr;
    for (OvenJob& j : lots[lot].ovens)
        if (j.item == item) return &j;
    return nullptr;
}

int Shop::ovenAimed(Vector3 player, Vector3 dir) const {
    if (cur < 0 || !inside || lots[cur].state == 0) return 0;
    int best = 0;
    float bt = REACH;
    for (const PlacedItem& it : lots[cur].items) {
        const ItemDef& D = defs[it.def];
        if (D.oven <= 0) continue;
        V2 w = toW({it.x, it.y});
        for (float hy : {0.7f, 1.25f}) {
            Vector3 c = {w.x, FY + it.h + hy, w.z};
            Vector3 oc = Vector3Subtract(c, player);
            float t = Vector3DotProduct(oc, dir);
            if (t < 0.15f || t > bt) continue;
            if (Vector3Distance(Vector3Add(player, Vector3Scale(dir, t)), c) > 0.55f) continue;
            bt = t; best = it.id;
        }
    }
    return best;
}

bool Shop::ovenLoad(int item) {
    if (!holding || cur < 0) return false;
    const ItemDef& D = defs[hold.def];
    int oi = findItem(item);
    if (D.bake < 0 || oi < 0) return false;
    const ItemDef& OD = defs[lots[cur].items[oi].def];
    if (OD.mw != D.mw) { say(D.mw ? "Это разогревают в микроволновке, а не в печи" : "Это пекут в печи, микроволновка не подойдёт", 3.5f); return false; }
    if (ovenJob(cur, item)) { say("Печь занята: дождитесь выпечки и заберите её", 3.0f); return false; }
    int cap = defs[lots[cur].items[oi].def].oven;
    OvenJob j;
    j.item = item; j.def = D.bake; j.n = std::min(cap, hold.n); j.left = OD.heat > 0 ? OD.heat : BAKE_MIN;
    lots[cur].ovens.push_back(j);
    hold.n -= j.n;
    if (hold.n <= 0) { holding = false; boxOpen = false; }
    say(TextFormat(OD.mw ? "Греется %d шт. Будет готово через %d минуты игрового времени" : "В печи %d шт. Будет готово через %d минут игрового времени", j.n, (int)std::lround(j.left)), 4.0f);
    save();
    return true;
}

bool Shop::ovenTake(int item) {
    OvenJob* j = ovenJob(cur, item);
    if (!j) { say("Печь пуста: принесите коробку замороженных заготовок", 3.0f); return false; }
    if (j->left > 0) { say(TextFormat("Ещё печётся: осталось %d мин", (int)std::ceil(j->left)), 2.5f); return false; }
    if (holding) return false;
    hold = Crate();
    hold.def = j->def; hold.n = j->n;
    holding = true; boxOpen = false;
    gAng = 0; snapQ = 0; wallDh = 0; grabOff = {0, 0};
    Lot& L = lots[cur];
    for (size_t k = 0; k < L.ovens.size(); k++)
        if (L.ovens[k].item == item) { L.ovens.erase(L.ovens.begin() + k); break; }
    say(defs[hold.def].need == 6 ? "Горячая выпечка в руках: «Разложить» (G) — по начатым упаковкам, ЛКМ — открыть и выложить в тепловую витрину"
                                 : "Выпечка в руках: «Разложить» (G) — по начатым упаковкам, ЛКМ — открыть и выложить на хлебную витрину", 5.0f);
    save();
    return true;
}

int Shop::fillPacks(int lot, int def, int& n) {
    if (planMode && lot == cur) return 0;      // открыт чертёж: в lots[cur].items лежит проект, товар туда не выкладывают
    int moved = 0;
    for (PlacedItem& it : lots[lot].items) {
        if (it.def != def || n <= 0) continue;
        int q = qtyOf(it), miss = defs[def].units - q;
        if (miss <= 0) continue;
        int take = std::min(miss, n);
        it.qty = q + take;
        if (it.qty >= defs[def].units) it.qty = -1;
        n -= take; moved += take;
    }
    return moved;
}

void Shop::bakeStep(float minutes) {
    cookAge(minutes);
    for (size_t li = 0; li < lots.size(); li++)
        for (OvenJob& j : lots[li].ovens) {
            if (j.left <= 0) continue;
            j.left -= minutes;
            if (j.left <= 0) { j.left = 0; notify(TextFormat("Готово: %s, %d шт. Заберите и выложите на витрину", defs[j.def].name.c_str(), j.n), 5.0f); }
        }
}

void Shop::staleBread() {
    int lost = 0;
    for (Lot& L : lots)
        for (PlacedItem& it : L.items)
            if (defs[it.def].fresh && it.qty != 0) { lost += qtyOf(it); it.qty = 0; }
    for (Lot& L : lots)
        for (Cooker& c : L.cooks) { lost += c.ready; c.ready = 0; c.age = 0; }
    if (lost) { notify(TextFormat("Вчерашняя выпечка и готовая еда списаны: %d шт. Свежее нужно готовить каждый день", lost), 6.0f); }
}
