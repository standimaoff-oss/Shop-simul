// ShopSim - предметы в помещении (этап 3): каталог оборудования, ручная расстановка, правила, отрисовка
#include "shop_priv.h"
#include "snd.h"
#include "models.h"
#include "plat.h"
#include "rlgl.h"
#include <cstdio>
#include <fstream>
#include <sstream>

static const float RESALE = 0.7f;          // при продаже возвращается 70 % цены
static const float QUARTER = PI / 2;

static float wrapAngle(float a) {
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}

// ------------------------------------------------------------------ каталог
void Shop::loadCatalog(const std::string& file) {
    defs.clear(); cats.clear();
    std::string fileText;
    plat::readText(file, fileText);
    std::istringstream f(fileText);
    std::string line;
    while (f && std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() < 3 || line[0] == '#') continue;
        if (line[0] == 'I') {
            size_t b1 = line.find('|'), b2 = line.find('|', b1 == std::string::npos ? 0 : b1 + 1);
            if (b1 == std::string::npos || b2 == std::string::npos) continue;
            auto trim = [](std::string s) {
                size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
                return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
            };
            ItemDef d;
            std::istringstream ss(line.substr(1, b1 - 1));
            int solid = 0;
            ss >> d.id >> d.kind >> d.price >> d.w >> d.h >> d.d >> solid;
            if (ss.fail()) continue;
            int units = 0;
            if (ss >> units) d.units = std::max(0, units);
            if (d.units == 0 && d.price >= 1000) d.price = (int)std::lround(d.price * 0.7 / 100.0) * 100;      // шаг 5.36: оборудование дешевле на 30 %
            d.solid = solid != 0;
            d.name = trim(line.substr(b1 + 1, b2 - b1 - 1));
            size_t b3 = line.find('|', b2 + 1);
            d.cat = trim(b3 == std::string::npos ? line.substr(b2 + 1) : line.substr(b2 + 1, b3 - b2 - 1));
            if (b3 != std::string::npos) {               // свойства шага 5.3: grp= need= zone= tol=
                static const char* GRP[8] = {"base", "chem", "office", "dairy", "meat", "tech", "bakery", "clothes"};
                static const char* ZN[7] = {"", "cold", "frozen", "secure", "bakery", "hang", "hot"};
                std::istringstream as(line.substr(b3 + 1));
                std::string kv;
                while (as >> kv) {
                    size_t e = kv.find('=');
                    if (e == std::string::npos) continue;
                    std::string k = kv.substr(0, e), v = kv.substr(e + 1);
                    if (k == "grp") { for (int q = 0; q < 8; q++) if (v == GRP[q]) d.grp = q; }
                    else if (k == "need") { for (int q = 1; q < 7; q++) if (v == ZN[q]) d.need = q; }
                    else if (k == "zone") { for (int q = 1; q < 7; q++) if (v == ZN[q]) d.zone = q; }
                    else if (k == "bake") d.bakeId = v;
                    else if (k == "oven") d.oven = std::max(1, atoi(v.c_str()));
                    else if (k == "fresh") d.fresh = v != "0";
                    else if (k == "cook") d.cook = atoi(v.c_str());
                    else if (k == "ing") d.ing = atoi(v.c_str());
                    else if (k == "dish") d.dish = atoi(v.c_str());
                    else if (k == "mw") d.mw = v != "0";
                    else if (k == "heat") d.heat = (float)atof(v.c_str());
                    else if (k == "prop") d.prop = v != "0";
                    else if (k == "seats") d.seats = atoi(v.c_str());
                    else if (k == "seatx") d.seatx = (float)atof(v.c_str());
                    else if (k == "seatz") d.seatz = (float)atof(v.c_str());
                    else if (k == "stove") d.stove = v != "0";
                    else if (k == "tabley") d.tabley = (float)atof(v.c_str());
                    else if (k == "made") d.made = v != "0";
                    else if (k == "tol") d.tol = std::clamp((float)atof(v.c_str()), 0.05f, 3.0f);
                }
            }
            d.catIdx = -1;
            for (size_t k = 0; k < cats.size(); k++)
                if (cats[k] == d.cat) d.catIdx = (int)k;
            if (d.catIdx < 0) { d.catIdx = (int)cats.size(); cats.push_back(d.cat); }
            defs.push_back(d);
        } else if (line[0] == 'L' && !defs.empty()) {
            ItemLevel l{};
            std::istringstream ss(line.substr(1));
            ss >> l.y >> l.x0 >> l.z0 >> l.x1 >> l.z1 >> l.clear;
            if (!ss.fail()) defs.back().lv.push_back(l);
        }
    }
    for (ItemDef& d : defs)
        if (!d.bakeId.empty()) d.bake = defIndex(d.bakeId);
    TraceLog(LOG_INFO, "каталог предметов: %d, разделов %d", (int)defs.size(), (int)cats.size());
}

int Shop::defIndex(const std::string& id) const {
    for (size_t i = 0; i < defs.size(); i++)
        if (defs[i].id == id) return (int)i;
    return -1;
}

int Shop::modelOf(int def) {
    if (def < 0 || def >= (int)defs.size()) return -1;
    if (defs[def].model == -2) defs[def].model = mdl::item(defs[def].id.c_str());
    return defs[def].model;
}

int Shop::findItem(int id) const {
    if (cur < 0 || id <= 0) return -1;
    const std::vector<PlacedItem>& v = lots[cur].items;
    for (size_t i = 0; i < v.size(); i++)
        if (v[i].id == id) return (int)i;
    return -1;
}

long long Shop::resale(int def) const { return (long long)std::lround(defs[def].price * RESALE / 10.0) * 10; }

// ------------------------------------------------------------------ геометрия предметов
// оси предмета в осях помещения: u - вдоль ширины, v - "лицом" вперёд
static inline P2 axisU(float a) { return {std::cos(a), std::sin(a)}; }

Shop::Obb Shop::obbOf(const PlacedItem& it) const {
    const ItemDef& D = defs[it.def];
    Obb b;
    b.u = axisU(it.ang);
    P2 v = {-b.u.y * hand, b.u.x * hand};
    b.hu = D.w / 2; b.hv = D.d / 2;
    b.c = {it.x, it.y};
    if (D.kind == 2) { b.c.x += v.x * D.d / 2; b.c.y += v.y * D.d / 2; }
    if (D.kind == 3) { b.y0 = it.h - D.h; b.y1 = it.h; }
    else { b.y0 = it.h; b.y1 = it.h + D.h; }
    return b;
}

Matrix Shop::itemMatrix(const PlacedItem& it) const {
    P2 u = axisU(it.ang), v = {-u.y * hand, u.x * hand};
    V2 w = toW({it.x, it.y});
    Matrix m = MatrixIdentity();
    m.m0 = fr.ex.x * u.x + fr.ey.x * u.y; m.m1 = 0; m.m2 = fr.ex.z * u.x + fr.ey.z * u.y;
    m.m4 = 0; m.m5 = 1; m.m6 = 0;
    m.m8 = fr.ex.x * v.x + fr.ey.x * v.y; m.m9 = 0; m.m10 = fr.ex.z * v.x + fr.ey.z * v.y;
    m.m12 = w.x; m.m13 = FY + it.h; m.m14 = w.z;
    return m;
}

// пересекаются ли два прямоугольника на плане (с небольшим допуском на касание)
template <class O>
static bool obbHit(const O& a, const O& b, float slack = 0.003f) {
    P2 ax[4] = {a.u, {-a.u.y, a.u.x}, b.u, {-b.u.y, b.u.x}};
    for (const P2& n : ax) {
        float ra = a.hu * std::fabs(a.u.x * n.x + a.u.y * n.y) + a.hv * std::fabs(-a.u.y * n.x + a.u.x * n.y);
        float rb = b.hu * std::fabs(b.u.x * n.x + b.u.y * n.y) + b.hv * std::fabs(-b.u.y * n.x + b.u.x * n.y);
        float d = std::fabs((b.c.x - a.c.x) * n.x + (b.c.y - a.c.y) * n.y);
        if (d > ra + rb - slack) return false;
    }
    return true;
}

template <class O>
static float obbPointDist(const O& b, P2 p) {
    float dx = p.x - b.c.x, dy = p.y - b.c.y;
    float qu = std::max(0.0f, std::fabs(dx * b.u.x + dy * b.u.y) - b.hu), qv = std::max(0.0f, std::fabs(-dx * b.u.y + dy * b.u.x) - b.hv);
    return std::hypot(qu, qv);
}

// стена, на которой висит предмет (вид 2): номер или -1; sOut - место центра вдоль стены
int Shop::wallBehind(const PlacedItem& it, float* sOut) const {
    const Lot& lot = lots[cur];
    P2 u = axisU(it.ang), v = {-u.y * hand, u.x * hand};
    for (size_t i = 0; i < lot.walls.size(); i++) {
        const Wall& w = lot.walls[i];
        float L = w.len();
        if (L < 0.05f) continue;
        P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L}, n0 = {-d.y, d.x};
        if (std::fabs(u.x * d.y - u.y * d.x) > 0.02f) continue;                 // не вдоль стены
        float r = (it.x - w.ax) * n0.x + (it.y - w.ay) * n0.y, s = (it.x - w.ax) * d.x + (it.y - w.ay) * d.y;
        float side = v.x * n0.x + v.y * n0.y > 0 ? 1.0f : -1.0f;               // куда смотрит предмет
        float face;
        if (w.outer) { if (side != (float)w.side) continue; face = w.side * w.thick; }
        else face = side * w.thick / 2;
        if (std::fabs(r - face) > 0.03f) continue;
        if (s < -0.01f || s > L + 0.01f) continue;
        if (sOut) *sOut = s;
        return (int)i;
    }
    return -1;
}

// поставить предмет к стене wi: s - место центра вдоль стены, sideSign - с какой стороны (для перегородок),
// depth - на сколько центр отстоит от поверхности стены (для настенных 0)
bool Shop::poseAtWall(int wi, float s, float sideSign, float depth, PlacedItem& it) const {
    const Wall& w = lots[cur].walls[wi];
    float L = w.len();
    if (L < 0.05f) return false;
    P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L}, n0 = {-d.y, d.x};
    float side = w.outer ? (float)w.side : (sideSign >= 0 ? 1.0f : -1.0f);
    float face = w.outer ? side * w.thick : side * w.thick / 2;
    P2 nIn = {n0.x * side, n0.y * side};
    it.x = w.ax + d.x * s + n0.x * face + nIn.x * (depth + 0.004f);
    it.y = w.ay + d.y * s + n0.y * face + nIn.y * (depth + 0.004f);
    it.ang = std::atan2(-hand * nIn.x, hand * nIn.y);      // лицом от стены
    return true;
}

bool Shop::validItem(const PlacedItem& it, std::string& why) const {
    if (cur < 0) return false;
    const Lot& lot = lots[cur];
    const Premise& p = city->premises[cur];
    const ItemDef& D = defs[it.def];
    const float Hc = p.ceil - 0.012f - FY;
    Obb b = obbOf(it);
    if (D.kind == 3) {
        if (b.y0 < 1.75f) { why = "Потолок слишком низкий для этого предмета"; return false; }
    } else if (b.y1 > Hc - 0.01f) { why = "Не помещается по высоте"; return false; }

    if (it.host) {
        int hi = findItem(it.host);
        if (hi < 0) { why = "Нет подставки"; return false; }
        const PlacedItem& H = lot.items[hi];
        const ItemDef& HD = defs[H.def];
        P2 hu = axisU(H.ang), hv = {-hu.y * hand, hu.x * hand};
        float mx = (it.x - H.x) * hu.x + (it.y - H.y) * hu.y, mz = (it.x - H.x) * hv.x + (it.y - H.y) * hv.y;
        float rel = it.ang - H.ang;
        float ex = std::fabs(std::cos(rel)) * D.w / 2 + std::fabs(std::sin(rel)) * D.d / 2;
        float ez = std::fabs(std::sin(rel)) * D.w / 2 + std::fabs(std::cos(rel)) * D.d / 2;
        if (D.need && HD.zone != D.need && !(D.need == 1 && HD.zone == 1)) { why = needWhy(D.need); return false; }
        if (HD.zone == 5 && D.need != 5) { why = "На вешало вешают только одежду на плечиках"; return false; }
        if (HD.zone == 6 && D.need != 6) { why = "В тепловую витрину кладут только горячую выпечку"; return false; }
        bool ok = false;
        why.clear();
        for (const ItemLevel& l : HD.lv) {                  // полок на одной высоте может быть две (двусторонний стеллаж)
            if (std::fabs(H.h + l.y - it.h) > 0.012f) continue;
            if (D.h > l.clear) { why = "Не помещается по высоте между полками"; continue; }
            if (mx - ex < l.x0 - 0.012f || mx + ex > l.x1 + 0.012f || mz - ez < l.z0 - 0.012f || mz + ez > l.z1 + 0.012f) { why = "Не помещается на полке"; continue; }
            ok = true;
        }
        if (!ok) { if (why.empty()) why = "Здесь нет полки"; return false; }
        why.clear();
    } else {
        if (D.need) { why = needWhy(D.need); return false; }
        int own = -1;
        if (D.kind == 2) {
            float s = 0;
            own = wallBehind(it, &s);
            if (own < 0) { why = "Этот предмет вешается на стену"; return false; }
            const Wall& w = lot.walls[own];
            if (s - D.w / 2 < 0.02f || s + D.w / 2 > w.len() - 0.02f) { why = "Выходит за край стены"; return false; }
            if (b.y0 < 0.25f) { why = "Слишком низко"; return false; }
            for (const Opening& o : w.ops)
                if (std::fabs(s - o.pos) < (D.w + o.w) / 2 + 0.04f && b.y0 < o.sill + o.h + 0.06f && b.y1 > o.sill - 0.04f) { why = "Здесь проём"; return false; }
        } else {
            P2 v = {-b.u.y, b.u.x};
            for (int k = 0; k < 4; k++) {
                float su = (k & 1) ? b.hu : -b.hu, sv = (k & 2) ? b.hv : -b.hv;
                if (!insidePoly({b.c.x + b.u.x * su + v.x * sv, b.c.y + b.u.y * su + v.y * sv}, 0.012f)) { why = "Выходит за пределы помещения"; return false; }
            }
        }
        // стены
        for (size_t i = 0; i < lot.walls.size(); i++) {
            if ((int)i == own) continue;
            const Wall& w = lot.walls[i];
            float L = w.len();
            if (L < 0.05f) continue;
            P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L}, n0 = {-d.y, d.x};
            float off = w.outer ? w.side * w.thick / 2 : 0.0f;
            Obb wb{{(w.ax + w.bx) / 2 + n0.x * off, (w.ay + w.by) / 2 + n0.y * off}, d, L / 2 + (w.outer ? 0.0f : 0.0f), w.thick / 2, 0, 99};
            if (obbHit(b, wb)) { why = "Мешает стена"; return false; }
        }
        // проходы к дверям должны оставаться свободными (антикражные рамки как раз ставят в проходе: между стойками ходят)
        if (b.y0 < 2.0f && D.id != "antitheft_gate") {
            for (const Wall& w : lot.walls) {
                float L = w.len();
                if (L < 0.05f) continue;
                P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L}, n0 = {-d.y, d.x};
                for (const Opening& o : w.ops) {
                    if (o.kind == 1) continue;
                    for (int sgn = -1; sgn <= 1; sgn += 2) {
                        if (w.outer && sgn != w.side) continue;
                        float face = w.outer ? w.side * w.thick : sgn * w.thick / 2;
                        for (float dist : {0.3f, 0.75f}) {
                            P2 c = {w.ax + d.x * o.pos + n0.x * (face + sgn * dist), w.ay + d.y * o.pos + n0.y * (face + sgn * dist)};
                            if (obbPointDist(b, c) < std::min(0.42f, o.w / 2)) { why = o.kind == 2 ? "Перекрывает вход" : "Перекрывает проход к двери"; return false; }
                        }
                    }
                }
            }
        }
    }
    // другие предметы
    for (const PlacedItem& o : lot.items) {
        if (o.id == it.id || o.id == it.host || (it.id && o.host == it.id)) continue;
        Obb ob = obbOf(o);
        if (b.y0 >= ob.y1 - 0.004f || ob.y0 >= b.y1 - 0.004f) continue;
        {   // шаг 5.5: ковёр лежит под мебелью и никому не мешает
            const ItemDef& OD = defs[o.def];
            if ((OD.kind == 0 && !OD.solid && OD.h < 0.03f) != (D.kind == 0 && !D.solid && D.h < 0.03f)) continue;
        }
        // шаг 5.43: распроданная упаковка место не держит - на её место можно выложить другой товар
        if (!editor && D.units > 0 && defs[o.def].units > 0 && o.qty == 0 && o.def != it.def) continue;
        if (obbHit(b, ob)) { why = "Место занято: " + defs[o.def].name; return false; }
    }
    return true;
}

int Shop::firstBadItem(std::string* why) const {
    if (cur < 0) return -1;
    const Lot& lot = lots[cur];
    for (size_t i = 0; i < lot.items.size(); i++) {
        std::string w;
        if (!validItem(lot.items[i], w)) {
            if (why) *why = defs[lot.items[i].def].name + " (" + w + ")";
            return (int)i;
        }
    }
    return -1;
}

int Shop::checkItems() const {
    if (cur < 0) return 0;
    int bad = 0;
    std::string w;
    for (const PlacedItem& it : lots[cur].items)
        if (!validItem(it, w)) { bad++; TraceLog(LOG_WARNING, "предмет %s #%d: %s", defs[it.def].id.c_str(), it.id, w.c_str()); }
    return bad;
}

// предмет child стоял на from; где он окажется, когда from переедет в to
PlacedItem Shop::carried(const PlacedItem& child, const PlacedItem& from, const PlacedItem& to) const {
    P2 u0 = axisU(from.ang), v0 = {-u0.y * hand, u0.x * hand};
    float mx = (child.x - from.x) * u0.x + (child.y - from.y) * u0.y, mz = (child.x - from.x) * v0.x + (child.y - from.y) * v0.y;
    P2 u1 = axisU(to.ang), v1 = {-u1.y * hand, u1.x * hand};
    PlacedItem r = child;
    r.x = to.x + u1.x * mx + v1.x * mz;
    r.y = to.y + u1.y * mx + v1.y * mz;
    r.h = child.h - from.h + to.h;
    r.ang = wrapAngle(child.ang - from.ang + to.ang);
    return r;
}

// луч из-под курсора в осях помещения: (x вдоль фасада, высота над полом, y вглубь)
static Vector4 xf(const Matrix& m, float x, float y, float z, float w) {
    return {m.m0 * x + m.m4 * y + m.m8 * z + m.m12 * w, m.m1 * x + m.m5 * y + m.m9 * z + m.m13 * w,
            m.m2 * x + m.m6 * y + m.m10 * z + m.m14 * w, m.m3 * x + m.m7 * y + m.m11 * z + m.m15 * w};
}

bool Shop::mouseRay(Vector2 m, Vector3& o, Vector3& d) const {
    if (fpRay) { o = fpO; d = fpD; return true; }       // расстановка из коробки: луч взгляда игрока
    float nx = 2.0f * m.x / edSW - 1.0f, ny = 1.0f - 2.0f * m.y / edSH;
    Vector4 a = xf(edInv, nx, ny, -1, 1), b = xf(edInv, nx, ny, 1, 1);
    if (std::fabs(a.w) < 1e-9f || std::fabs(b.w) < 1e-9f) return false;
    P2 la = toL(a.x / a.w, a.z / a.w), lb = toL(b.x / b.w, b.z / b.w);
    o = {la.x, a.y / a.w - FY, la.y};
    d = {lb.x - la.x, b.y / b.w - a.y / a.w, lb.y - la.y};
    float l = Vector3Length(d);
    if (l < 1e-6f) return false;
    d = Vector3Scale(d, 1.0f / l);
    return true;
}

int Shop::pickItem(Vector2 m) const {
    Vector3 ro, rd;
    if (cur < 0 || !mouseRay(m, ro, rd)) return 0;
    const Lot& lot = lots[cur];
    float bestT[2] = {1e9f, 1e9f};
    int best[2] = {0, 0};
    for (const PlacedItem& it : lot.items) {
        Obb b = obbOf(it);
        P2 v = {-b.u.y, b.u.x};
        // луч в осях предмета
        float ox = (ro.x - b.c.x) * b.u.x + (ro.z - b.c.y) * b.u.y, oz = (ro.x - b.c.x) * v.x + (ro.z - b.c.y) * v.y;
        float dx = rd.x * b.u.x + rd.z * b.u.y, dz = rd.x * v.x + rd.z * v.y;
        float pad = defs[it.def].kind == 1 ? 0.012f : 0.0f;
        float lo[3] = {-b.hu - pad, b.y0, -b.hv - pad}, hi[3] = {b.hu + pad, b.y1 + pad, b.hv + pad};
        float oo[3] = {ox, ro.y, oz}, dd[3] = {dx, rd.y, dz};
        float t0 = 0, t1 = 1e9f;
        bool hit = true;
        for (int k = 0; k < 3 && hit; k++) {
            if (std::fabs(dd[k]) < 1e-7f) { hit = oo[k] >= lo[k] && oo[k] <= hi[k]; continue; }
            float a = (lo[k] - oo[k]) / dd[k], c = (hi[k] - oo[k]) / dd[k];
            if (a > c) std::swap(a, c);
            t0 = std::max(t0, a); t1 = std::min(t1, c);
            hit = t0 <= t1;
        }
        if (!hit) continue;
        int grp = it.host ? 0 : 1;          // то, что стоит на полках, выбирается в первую очередь
        if (t0 < bestT[grp]) { bestT[grp] = t0; best[grp] = it.id; }
    }
    return best[0] ? best[0] : best[1];
}

// ------------------------------------------------------------------ куда встанет предмет под курсором
void Shop::computeGhost(int def, int moveId, Vector2 m, bool free) {
    ghost = Ghost();
    if (cur < 0 || def < 0) return;
    const Lot& lot = lots[cur];
    const Premise& p = city->premises[cur];
    const ItemDef& D = defs[def];
    const float Hc = p.ceil - 0.012f - FY;
    Vector3 ro, rd;
    if (!mouseRay(m, ro, rd)) return;
    bool onFloor = rd.y < -1e-5f;
    P2 fc{0, 0};
    if (onFloor) { float t = -ro.y / rd.y; fc = {ro.x + rd.x * t, ro.z + rd.z * t}; }
    if (fpRay) {
        if (!onFloor && D.kind == 3 && rd.y > 1e-5f) {              // потолочный предмет: игрок смотрит вверх
            float t = (Hc - ro.y) / rd.y;
            fc = {ro.x + rd.x * t, ro.z + rd.z * t}; onFloor = true;
        }
        float dx = fc.x - ro.x, dz = fc.y - ro.z, l = std::hypot(dx, dz);
        if (onFloor && l > 4.6f) fc = {ro.x + dx * 4.6f / l, ro.z + dz * 4.6f / l};     // дальше вытянутой руки не ставим
    }
    PlacedItem it;
    it.def = def; it.id = moveId; it.host = 0; it.ang = gAng; it.h = 0;
    auto grid = [&](float v, float step) { return free ? v : std::round(v / step) * step; };
    bool done = false;

    if (D.kind == 1) {
        // полки стеллажей, столешницы
        struct Hit { float t, h, mx, mz, rel; int host; };
        std::vector<Hit> hits;
        Hit misfit{1e9f, 0, 0, 0, 0, 0};          // полка под курсором есть, но предмет на неё не помещается
        for (const PlacedItem& H : lot.items) {
            const ItemDef& HD = defs[H.def];
            if (HD.lv.empty() || H.host || H.id == moveId) continue;
            P2 hu = axisU(H.ang), hv = {-hu.y * hand, hu.x * hand};
            float rel = snapQ * QUARTER;        // по умолчанию - лицом туда же, куда стеллаж
            bool odd = snapQ & 1;
            float ex = odd ? D.d / 2 : D.w / 2, ez = odd ? D.w / 2 : D.d / 2;
            for (const ItemLevel& l : HD.lv) {
                float ph = H.h + l.y;
                if (std::fabs(rd.y) < 1e-5f) continue;
                float t = (ph - ro.y) / rd.y;
                if (t <= 0) continue;
                float qx = ro.x + rd.x * t - H.x, qy = ro.z + rd.z * t - H.y;
                float mx = qx * hu.x + qy * hu.y, mz = qx * hv.x + qy * hv.y;
                if (mx < l.x0 - 0.04f || mx > l.x1 + 0.04f || mz < l.z0 - 0.04f || mz > l.z1 + 0.04f) continue;
                if (D.h > l.clear || 2 * ex > l.x1 - l.x0 + 0.02f || 2 * ez > l.z1 - l.z0 + 0.02f) {
                    if (t < misfit.t) misfit = {t, ph, mx, mz, rel, H.id};
                    continue;
                }
                mx = std::clamp(grid(mx, 0.01f), l.x0 + ex, std::max(l.x0 + ex, l.x1 - ex));
                if (2 * ez > 0.6f * (l.z1 - l.z0)) mz = (l.z0 + l.z1) / 2;       // крупное - по центру глубины
                else mz = std::clamp(grid(mz, 0.01f), l.z0 + ez, std::max(l.z0 + ez, l.z1 - ez));
                hits.push_back({t, ph, mx, mz, rel, H.id});
            }
        }
        if (fpRay && hits.empty()) {
            // от первого лица смотрят не на саму полку, а на заднюю стенку над ней или на ценник:
            // идём вдоль луча и берём первую полку, в чьё пространство он попал
            for (float t = 0.15f; t < 4.6f && hits.empty(); t += 0.025f) {
                float wx = ro.x + rd.x * t, wy = ro.y + rd.y * t, wz = ro.z + rd.z * t;
                for (const PlacedItem& H : lot.items) {
                    const ItemDef& HD = defs[H.def];
                    if (HD.lv.empty() || H.host || H.id == moveId) continue;
                    if (std::fabs(wx - H.x) + std::fabs(wz - H.y) > HD.w + HD.d + 0.2f) continue;
                    P2 hu = axisU(H.ang), hv = {-hu.y * hand, hu.x * hand};
                    float rel = snapQ * QUARTER;
                    bool odd = snapQ & 1;
                    float ex = odd ? D.d / 2 : D.w / 2, ez = odd ? D.w / 2 : D.d / 2;
                    float qx = wx - H.x, qy = wz - H.y;
                    float mx = qx * hu.x + qy * hu.y, mz = qx * hv.x + qy * hv.y;
                    for (const ItemLevel& l : HD.lv) {
                        float ph = H.h + l.y;
                        if (wy < ph - 0.05f || wy > ph + std::min(l.clear, 0.60f)) continue;
                        if (mx < l.x0 - 0.04f || mx > l.x1 + 0.04f || mz < l.z0 - 0.06f || mz > l.z1 + 0.06f) continue;
                        if (D.h > l.clear || 2 * ex > l.x1 - l.x0 + 0.02f || 2 * ez > l.z1 - l.z0 + 0.02f) {
                            if (t < misfit.t) misfit = {t, ph, mx, mz, rel, H.id};
                            continue;
                        }
                        float px = std::clamp(grid(mx, 0.01f), l.x0 + ex, std::max(l.x0 + ex, l.x1 - ex));
                        float pz = 2 * ez > 0.6f * (l.z1 - l.z0) ? (l.z0 + l.z1) / 2 : std::clamp(grid(mz, 0.01f), l.z0 + ez, std::max(l.z0 + ez, l.z1 - ez));
                        hits.push_back({t, ph, px, pz, rel, H.id});
                        break;
                    }
                    if (!hits.empty()) break;
                }
            }
        }
        if (hits.empty() && misfit.host) hits.push_back(misfit);
        if (!hits.empty()) {
            const Hit* best = &hits[0];
            if (view3d) {
                for (const Hit& h : hits)
                    if (h.t < best->t) best = &h;
            } else {
                // на плане луч идёт сверху вниз сквозь все полки: полку выбирают клавишами
                int host = hits[0].host;
                for (const Hit& h : hits)
                    if (h.t < best->t) { best = &h; host = h.host; }
                std::vector<const Hit*> col;
                for (const Hit& h : hits)
                    if (h.host == host) col.push_back(&h);
                std::sort(col.begin(), col.end(), [](const Hit* a, const Hit* b) { return a->h < b->h; });
                int k = std::clamp(levelSel, 0, (int)col.size() - 1);
                best = col[k];
                ghost.level = k; ghost.levels = (int)col.size();
            }
            int hi = findItem(best->host);
            const PlacedItem& H = lot.items[hi];
            P2 hu = axisU(H.ang), hv = {-hu.y * hand, hu.x * hand};
            it.x = H.x + hu.x * best->mx + hv.x * best->mz;
            it.y = H.y + hu.y * best->mx + hv.y * best->mz;
            it.h = best->h;
            it.ang = wrapAngle(H.ang + best->rel);
            it.host = H.id;
            done = true;
        }
    }

    if (!done && D.kind == 2) {
        // стена под курсором: в 3D - куда указывает луч, на плане - ближайшая
        int bw = -1; float bs = 0, bh = 0, bside = 1, bt = 1e9f;
        if (view3d) {
            for (size_t i = 0; i < lot.walls.size(); i++) {
                const Wall& w = lot.walls[i];
                float L = w.len();
                if (L < 0.05f) continue;
                P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L}, n0 = {-d.y, d.x};
                for (int sgn = -1; sgn <= 1; sgn += 2) {
                    if (w.outer && sgn != w.side) continue;
                    float face = w.outer ? w.side * w.thick : sgn * w.thick / 2;
                    float dn = rd.x * n0.x + rd.z * n0.y;
                    if (dn * sgn >= -1e-4f) continue;              // смотрим на эту сторону стены
                    float t = (face - ((ro.x - w.ax) * n0.x + (ro.z - w.ay) * n0.y)) / dn;
                    if (t <= 0 || t >= bt) continue;
                    float hx = ro.x + rd.x * t, hy = ro.z + rd.z * t, hh = ro.y + rd.y * t;
                    float s = (hx - w.ax) * d.x + (hy - w.ay) * d.y;
                    if (s < 0 || s > L || hh < 0 || hh > Hc) continue;
                    bt = t; bw = (int)i; bs = s; bh = hh; bside = (float)sgn;
                }
            }
        }
        bool byRay = bw >= 0;
        if (bw < 0 && onFloor) {
            float pos, dist;
            bw = nearestWall(fc, 2.5f, pos, dist);
            if (bw >= 0) {
                const Wall& w = lot.walls[bw];
                float L = w.len();
                P2 n0 = {-(w.by - w.ay) / L, (w.bx - w.ax) / L};
                bs = pos;
                bside = ((fc.x - w.ax) * n0.x + (fc.y - w.ay) * n0.y) >= 0 ? 1.0f : -1.0f;
            }
        }
        if (bw >= 0) {
            const Wall& w = lot.walls[bw];
            float L = w.len();
            float s = grid(bs, 0.05f);
            if (L > D.w + 0.06f) s = std::clamp(s, D.w / 2 + 0.025f, L - D.w / 2 - 0.025f);
            float base = D.id == "camera" ? Hc - D.h - 0.12f : 1.72f - D.h / 2;
            float h = byRay ? grid(bh - D.h / 2, 0.05f) : base + wallDh;
            it.h = std::clamp(h, 0.25f, std::max(0.25f, Hc - D.h - 0.03f));
            poseAtWall(bw, s, bside, 0.0f, it);
            ghost.onWall = true;
            done = true;
        } else if (onFloor) {
            it.x = fc.x; it.y = fc.y; it.h = 1.4f;
            done = true;        // покажем красным: нужна стена
        }
    }

    if (!done && D.kind == 3) {
        if (!onFloor) return;
        it.x = grid(fc.x, 0.05f); it.y = grid(fc.y, 0.05f); it.h = Hc;
        done = true;
    }

    if (!done) {
        // на полу
        if (!onFloor) return;
        it.x = grid(fc.x + grabOff.x, 0.05f); it.y = grid(fc.y + grabOff.y, 0.05f);
        it.h = 0;
        if (!free) {
            // у стены предмет сам встаёт вплотную, спиной к ней
            bool odd = snapQ & 1;
            float along = odd ? D.d : D.w, depth = odd ? D.w : D.d;
            float pos, dist;
            int wi = nearestWall({it.x, it.y}, depth / 2 + 0.28f, pos, dist);
            P2 wd{0, 0};
            bool snapped = false;
            if (wi >= 0) {
                const Wall& w = lot.walls[wi];
                float L = w.len();
                P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L}, n0 = {-d.y, d.x};
                float side = ((it.x - w.ax) * n0.x + (it.y - w.ay) * n0.y) >= 0 ? 1.0f : -1.0f;
                float s = std::round(pos / 0.05f) * 0.05f;
                if (L > along + 0.02f) s = std::clamp(s, along / 2 + 0.01f, L - along / 2 - 0.01f);
                PlacedItem q = it;
                if (poseAtWall(wi, s, side, depth / 2 + 0.008f, q)) {
                    it.x = q.x; it.y = q.y;
                    it.ang = wrapAngle(q.ang + snapQ * QUARTER);
                    wd = d; snapped = true;
                }
            }
            // рядом с соседом - встать вплотную и в одну линию
            Obb a = obbOf(it);
            float bestGap = 0.09f;
            P2 shift{0, 0};
            bool have = false;
            for (const PlacedItem& o : lot.items) {
                if (o.host || o.id == moveId || defs[o.def].kind > 1) continue;
                float rel = wrapAngle(it.ang - o.ang) / QUARTER;
                if (std::fabs(rel - std::round(rel)) > 0.02f) continue;
                bool od = ((int)std::lround(rel)) & 1;
                Obb b = obbOf(o);
                P2 bu = b.u, bv = {-b.u.y, b.u.x};
                float ahx = od ? a.hv : a.hu, ahz = od ? a.hu : a.hv;
                float ax = (a.c.x - b.c.x) * bu.x + (a.c.y - b.c.y) * bu.y, az = (a.c.x - b.c.x) * bv.x + (a.c.y - b.c.y) * bv.y;
                float gx = std::fabs(ax) - (ahx + b.hu), gz = std::fabs(az) - (ahz + b.hv);
                float nx = ax, nz = az;
                bool hit = false;
                if (std::fabs(gx) < bestGap && gz < -0.04f) {
                    nx = (ax >= 0 ? 1 : -1) * (ahx + b.hu + 0.004f);
                    if (std::fabs(az) < 0.10f && std::fabs(ahz - b.hv) < 0.02f) nz = 0;
                    bestGap = std::fabs(gx); hit = true;
                } else if (std::fabs(gz) < bestGap && gx < -0.04f) {
                    nz = (az >= 0 ? 1 : -1) * (ahz + b.hv + 0.004f);
                    if (std::fabs(ax) < 0.10f && std::fabs(ahx - b.hu) < 0.02f) nx = 0;
                    bestGap = std::fabs(gz); hit = true;
                }
                if (hit) { shift = {bu.x * (nx - ax) + bv.x * (nz - az), bu.y * (nx - ax) + bv.y * (nz - az)}; have = true; }
            }
            if (have) {
                if (snapped) { float k = shift.x * wd.x + shift.y * wd.y; shift = {wd.x * k, wd.y * k}; }   // у стены - только вдоль неё
                it.x += shift.x; it.y += shift.y;
            }
        }
    }

    ghost.it = it;
    ghost.on = true;
    ghost.ok = validItem(it, ghost.why);
    if (ghost.ok && !moveId && freeBuy && !fpRay && money < D.price) { ghost.ok = false; ghost.why = "Не хватает денег"; }
    if (ghost.ok && !moveId && D.cat == "Ресторан" && level() < 6) { ghost.ok = false; ghost.why = "Ресторанная мебель — с 6 уровня"; }
}

// ------------------------------------------------------------------ действия
void Shop::placeNew() {
    if (!ghost.on || !ghost.ok || cur < 0) return;
    Lot& lot = lots[cur];
    pushUndo();
    PlacedItem it = ghost.it;
    it.id = lot.nextId++;
    if (planMode) { }                       // чертёж: предмет только намечен, ничего не покупается
    else if (freeBuy) money -= defs[it.def].price;
    else {                                  // предмет берётся из коробки, привезённой с рынка
        int q = -1;
        if (!takeFromCrates(it.def, q)) { undo.pop_back(); pick = -1; say("В коробках этого больше нет — закажите на рынке (компьютер в подсобке)", 3.5f); return; }
        it.qty = q;
        if (cratesOf(it.def) <= 0) pick = -1;
    }
    lot.items.push_back(it);
    rebuildItemFx();
}

bool Shop::applyPose(int id, const PlacedItem& np, bool quiet) {
    int i = findItem(id);
    if (i < 0) return false;
    Lot& lot = lots[cur];
    PlacedItem cand = np;
    cand.id = id; cand.def = lot.items[i].def;
    std::string why;
    if (!validItem(cand, why)) { if (!quiet) say(why); return false; }
    pushUndo();
    PlacedItem old = lot.items[i];
    lot.items[i] = cand;
    for (PlacedItem& c : lot.items)
        if (c.host == id) c = carried(c, old, cand);
    rebuildItemFx();
    return true;
}

void Shop::commitMove() {
    if (!ghost.on || !ghost.ok) return;
    applyPose(selId, ghost.it, false);
}

void Shop::sellItem(int id, float rate, bool quiet) {
    int i = findItem(id);
    if (i < 0) return;
    Lot& lot = lots[cur];
    {                                       // шаг 5.40: компьютер из магазина не убирается - ни продажей, ни из чертежа
        const int cd = defIndex("computer");
        int all = 0, gone = 0;
        for (const PlacedItem& it : lot.items) if (it.def == cd) { all++; gone += (it.id == id || it.host == id); }
        if (gone > 0 && gone >= all) {
            say(planMode ? "Компьютер из проекта убрать нельзя: его можно только передвинуть" : "Компьютер остаётся в магазине: его можно только передвинуть", 4.0f);
            snd::play(snd::WRONG);
            return;
        }
    }
    if (planMode) { rate = 0; quiet = true; }       // из чертежа предмет просто убирается, денег за это нет
    pushUndo();
    long long sum = 0;
    int n = 0;
    for (size_t k = lot.items.size(); k-- > 0;) {
        const PlacedItem& it = lot.items[k];
        if (it.id != id && it.host != id) continue;
        float part = defs[it.def].units > 0 ? (float)qtyOf(it) / defs[it.def].units : 1.0f;    // начатая упаковка стоит меньше
        sum += (long long)std::lround(defs[it.def].price * rate * part / 10.0) * 10;
        n++;
        lot.items.erase(lot.items.begin() + k);
    }
    money += sum;
    if (selId == id) selId = 0;
    hoverId = 0;
    if (!quiet) say(n > 1 ? TextFormat("Продано предметов: %d, +%s ₽", n, fmtMoney(sum)) : TextFormat("Продано: +%s ₽", fmtMoney(sum)), 2.5f);
    rebuildItemFx();
}

void Shop::rotateSel(float da) {
    if (pick >= 0 || idrag) {
        gAng = wrapAngle(gAng + da);
        if (std::fabs(std::fabs(da) - QUARTER) < 0.01f) snapQ = (snapQ + (da > 0 ? 1 : 3)) % 4;
        return;
    }
    int i = findItem(selId);
    if (i < 0) return;
    const PlacedItem& it = lots[cur].items[i];
    const ItemDef& D = defs[it.def];
    if (D.kind == 2) { say("Настенный предмет поворачивать нельзя"); return; }
    if (it.host && std::fabs(std::fabs(da) - QUARTER) > 0.01f) da = da > 0 ? QUARTER : -QUARTER;
    PlacedItem np = it;
    np.ang = wrapAngle(it.ang + da);
    applyPose(selId, np, false);
}

void Shop::stepLevel(int dir) {
    int def = pick;
    int i = findItem(selId);
    if (def < 0 && i >= 0) def = lots[cur].items[i].def;
    if (def < 0) return;
    const ItemDef& D = defs[def];
    if (pick >= 0 || idrag) {
        if (D.kind == 2) wallDh = std::clamp(wallDh + dir * 0.05f, -1.5f, 2.5f);
        else if (D.kind == 1) levelSel = std::clamp((ghost.levels > 0 ? std::min(levelSel, ghost.levels - 1) : levelSel) + dir, 0, 12);
        return;
    }
    if (i < 0) return;
    const PlacedItem& it = lots[cur].items[i];
    if (D.kind == 2) {                      // висящий предмет - выше / ниже
        PlacedItem np = it;
        np.h = it.h + dir * 0.05f;
        applyPose(selId, np, false);
    } else if (it.host) {                   // стоящий на полке - на соседнюю полку
        int hi = findItem(it.host);
        if (hi < 0) return;
        const PlacedItem& H = lots[cur].items[hi];
        std::vector<float> ys;
        for (const ItemLevel& l : defs[H.def].lv) ys.push_back(H.h + l.y);
        std::sort(ys.begin(), ys.end());
        int k = 0;
        for (size_t q = 0; q < ys.size(); q++)
            if (std::fabs(ys[q] - it.h) < 0.012f) k = (int)q;
        int nk = k + dir;
        if (nk < 0 || nk >= (int)ys.size()) return;
        PlacedItem np = it;
        np.h = ys[nk];
        applyPose(selId, np, false);
    }
}

void Shop::itemsMode(int cat, const std::string& pickId) {
    emode = 1;
    if (cat >= 0 && cat < (int)cats.size()) { catSel = cat; listScroll = 0; }
    int d = defIndex(pickId);
    if (d >= 0) { pick = d; catSel = defs[d].catIdx; }
}

// ------------------------------------------------------------------ отрисовка
void Shop::submitItems(Vector3 cam) {
    mdl::dynBegin();
    // обстановка других помещений рядом: её видно с улицы через витрины
    if (!editor) {
        bool any = false;
        for (size_t i = 0; i < lots.size(); i++) {
            const Lot& L = lots[i];
            if ((int)i == cur || L.items.empty()) continue;
            if (std::hypot(cam.x - L.c.x, cam.z - L.c.z) - L.rad > 90.0f) continue;
            setFrame((int)i); any = true;
            for (const PlacedItem& it : L.items) {
                if (defs[it.def].units > 0 && it.qty == 0) continue;
                int md = modelOf(it.def);
                if (md >= 0) mdl::dynAdd(md, itemMatrix(it));
            }
        }
        if (any && cur >= 0) setFrame(cur);
    }
    submitDelivery(cam);
    if (!editor) { cookSubmit(); restoSubmit(); }
    if (!editor) tillSubmit();
    if (cur < 0) return;
    const Lot& lot = lots[cur];
    bool moving = editor && emode == 1 && idrag && ghost.on;
    int mi = moving ? findItem(selId) : -1;
    for (const PlacedItem& it : lot.items) {
        if (mi >= 0 && it.id == selId) continue;
        if (!editor && defs[it.def].units > 0 && it.qty == 0) continue;     // товар распродан: полка пустая
        int md = modelOf(it.def);
        if (md < 0) continue;
        if (mi >= 0 && it.host == selId) mdl::dynAdd(md, itemMatrix(carried(it, lot.items[mi], ghost.it)));
        else mdl::dynAdd(md, itemMatrix(it));
    }
    if (((editor && emode == 1) || (!editor && holding && boxOpen)) && ghost.on) {
        // силуэт предмета, который ставят: полупрозрачный, зелёный - можно, красный - нельзя
        int md = modelOf(ghost.it.def);
        if (md >= 0) mdl::dynGhost(md, itemMatrix(ghost.it), ghost.ok ? Color{60, 225, 110, 255} : Color{255, 60, 50, 255}, ghost.ok ? 0.42f : 0.55f);
    }
}

// шаг 5.19: следы на полу и лужа у входа
void Shop::floorMark(P2 p, P2 dir, float a, bool left) {
    float l = std::hypot(dir.x, dir.y);
    if (l < 1e-5f || a < 0.03f) return;
    // у двери все идут след в след: совпавшие отпечатки не копим (иначе сливаются в чёрную кляксу), а освежаем
    int over = 0;
    for (FloorMark& m : floorMarks)
        if (std::fabs(m.p.x - p.x) < 0.11f && std::fabs(m.p.y - p.y) < 0.11f) {
            if (m.left == left && std::fabs(m.p.x - p.x) < 0.05f && std::fabs(m.p.y - p.y) < 0.05f) { m.a = std::max(m.a, std::min(a, 1.0f)); m.d = {dir.x / l, dir.y / l}; floorDirty = true; return; }
            over++;
        }
    if (over >= 3) return;
    if (floorMarks.size() >= 700) floorMarks.erase(floorMarks.begin(), floorMarks.begin() + 100);
    floorMarks.push_back({p, {dir.x / l, dir.y / l}, std::min(a, 1.0f), left});
    floorTotal++; floorDirty = true;
}
void Shop::rebuildFloorFx(V2 o, V2 ex, V2 ey, P2 door) {
    rFree(floorFx);
    floorDirty = false;
    const std::vector<P2>* dirtSpots = (floorLot >= 0 && floorLot < (int)lots.size()) ? &lots[floorLot].dirt : nullptr;
    if (floorMarks.empty() && floorPuddle < 0.03f && (!dirtSpots || dirtSpots->empty())) return;
    MeshBuilder mb;
    mb.init(city->minx, city->minz, city->maxx, city->maxz, 4000.0f);
    mb.set(2, M_SHADOW, WHITE);
    const float y = FY + 0.005f;
    auto W = [&](P2 q) { return Vector3{o.x + ex.x * q.x + ey.x * q.y, y, o.z + ex.z * q.x + ey.z * q.y}; };
    auto quad = [&](P2 a, P2 b, P2 c, P2 d, float aa, float ab, float ac, float ad) {
        auto col = [](float v) { return Color{0, 0, 0, (unsigned char)(std::clamp(v, 0.0f, 1.0f) * 255)}; };
        mb.quadN(W(a), W(b), W(c), W(d), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UPV, UPV, UPV, UPV, col(aa), col(ab), col(ac), col(ad));
    };
    if (floorPuddle >= 0.03f) {                 // лужа: неровное пятно, темнее к середине, вокруг - брызги
        // вода: тёмное мокрое пятно с плотной кромкой и светлый отблеск дверного проёма поверх
        const int N = 28;
        const float pk = std::min(1.0f, floorPuddle * 2.2f);
        auto disc = [&](P2 c, float R, float sx, float sy, Color tint, const float* as, float ph) {
            auto rim = [&](int k, float q) {
                float a = (float)(k % N) / N * 2 * PI;
                float r = R * q * (0.80f + 0.13f * std::sin(a * 2.0f + ph) + 0.09f * std::sin(a * 3.0f + ph * 0.3f) + 0.05f * std::sin(a * 5.0f + ph * 1.7f));
                return W(P2{c.x + std::cos(a) * r * sx, c.y + std::sin(a) * r * sy});
            };
            auto col = [&](float v) { return Color{tint.r, tint.g, tint.b, (unsigned char)(std::clamp(v * pk, 0.0f, 1.0f) * 255)}; };
            const float qs[5] = {0.0f, 0.50f, 0.80f, 0.92f, 1.0f};
            for (int i = 0; i < N; i++)
                for (int k = 0; k < 4; k++) {
                    Vector3 a0 = k ? rim(i, qs[k]) : W(c), a1 = k ? rim(i + 1, qs[k]) : W(c);
                    mb.quadN(a1, rim(i + 1, qs[k + 1]), rim(i, qs[k + 1]), a0, {0, 0}, {1, 0}, {1, 1}, {0, 1}, UPV, UPV, UPV, UPV,
                             col(as[k]), col(as[k + 1]), col(as[k + 1]), col(as[k]));
                }
        };
        const float R = 0.26f + 0.36f * floorPuddle;
        const float aWet[5] = {0.24f, 0.26f, 0.34f, 0.44f, 0.0f};        // к кромке темнее - как у настоящей лужи
        const float aGloss[5] = {0.62f, 0.55f, 0.22f, 0.0f, 0.0f};
        disc({door.x, door.y + 0.12f}, R, 1.45f, 0.90f, Color{22, 20, 18, 255}, aWet, 1.3f);
        disc({door.x + 0.04f, door.y + 0.06f}, R * 0.60f, 1.30f, 0.62f, Color{214, 226, 240, 255}, aGloss, 2.1f);
        for (int i = 0; i < 16; i++) {          // капли и комки снега вокруг
            float a = i * 2.399f, r = (0.35f + 0.75f * floorPuddle) * (0.55f + 0.5f * std::fabs(std::sin(i * 12.9898f)));
            P2 c = {door.x + std::cos(a) * r * 1.2f, door.y + 0.10f + std::sin(a) * r * 0.8f};
            float s = 0.025f + 0.03f * std::fabs(std::sin(i * 4.7f)), al = 0.26f * std::min(1.0f, floorPuddle * 2.0f);
            quad({c.x - s, c.y}, {c.x, c.y - s}, {c.x + s, c.y}, {c.x, c.y + s}, al, al, al, al);
        }
    }
    if (dirtSpots)                              // шаг 5.36: пятна грязи - не сохнут, их вытирают
        for (size_t i = 0; i < dirtSpots->size(); i++) {
            const P2 c = (*dirtSpots)[i];
            for (int k = 0; k < 6; k++) {
                float a = i * 2.39f + k * 1.31f, rr = k == 0 ? 0.0f : 0.10f + 0.07f * std::fabs(std::sin(i * 3.1f + k * 1.7f));
                P2 q = {c.x + std::cos(a) * rr, c.y + std::sin(a) * rr};
                float sz = k == 0 ? 0.20f : 0.07f + 0.06f * std::fabs(std::sin(i * 1.3f + k * 2.9f)), al = k == 0 ? 0.36f : 0.30f;
                float ca = std::cos(a * 0.7f) * sz, sa = std::sin(a * 0.7f) * sz;
                quad({q.x - ca, q.y - sa}, {q.x + sa * 0.8f, q.y - ca * 0.8f}, {q.x + ca, q.y + sa}, {q.x - sa * 0.8f, q.y + ca * 0.8f}, al * 0.5f, al, al * 0.6f, al);
            }
        }
    for (const FloorMark& m : floorMarks) {     // след ботинка: подошва (шестиугольник) и каблук
        P2 f = m.d, r = {m.d.y, -m.d.x};
        float side = m.left ? -0.085f : 0.085f, al = 0.42f * m.a;
        P2 c = {m.p.x + r.x * side, m.p.y + r.y * side};
        auto at = [&](float fw, float rt) { return P2{c.x + f.x * fw + r.x * rt, c.y + f.y * fw + r.y * rt}; };
        quad(at(0.135f, -0.028f), at(0.135f, 0.028f), at(0.085f, 0.050f), at(0.085f, -0.050f), al, al, al, al);
        quad(at(0.085f, -0.050f), at(0.085f, 0.050f), at(-0.015f, 0.040f), at(-0.015f, -0.040f), al, al, al, al);
        quad(at(-0.050f, -0.036f), at(-0.050f, 0.036f), at(-0.125f, 0.032f), at(-0.125f, -0.032f), al, al, al, al);
    }
    rUpload(mb, floorFx);
}

// мягкие тени под предметами + список препятствий для игрока
void Shop::rebuildItemFx() {
    layoutStamp++;
    rFree(itemFx);
    itemCols.clear();
    if (cur < 0) return;
    const Lot& lot = lots[cur];
    if (lot.items.empty()) return;
    MeshBuilder mb;
    mb.init(city->minx, city->minz, city->maxx, city->maxz, 4000.0f);
    mb.set(2, M_SHADOW, WHITE);
    for (const PlacedItem& it : lot.items) {
        const ItemDef& D = defs[it.def];
        if (D.kind >= 2) continue;
        Obb b = obbOf(it);
        if (D.solid && !it.host) itemCols.push_back(b);
        bool onShelf = it.host != 0;
        float mg = onShelf ? 0.022f : std::clamp(0.05f + 0.05f * D.h, 0.06f, 0.15f);
        float alpha = onShelf ? 0.30f : 0.46f;
        float y = FY + it.h + (onShelf ? 0.003f : 0.006f);
        P2 v = {-b.u.y, b.u.x};
        float inU = std::min(0.07f, b.hu * 0.45f), inV = std::min(0.07f, b.hv * 0.45f);
        float su[4] = {-b.hu - mg, -b.hu + inU, b.hu - inU, b.hu + mg}, sv[4] = {-b.hv - mg, -b.hv + inV, b.hv - inV, b.hv + mg};
        Vector3 P[4][4];
        Color C[4][4];
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++) {
                V2 w = toW({b.c.x + b.u.x * su[i] + v.x * sv[j], b.c.y + b.u.y * su[i] + v.y * sv[j]});
                P[i][j] = {w.x, y, w.z};
                bool inner = i >= 1 && i <= 2 && j >= 1 && j <= 2;
                C[i][j] = {0, 0, 0, (unsigned char)(inner ? alpha * 255 : 0)};
            }
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 3; j++)
                mb.quadN(P[i][j], P[i + 1][j], P[i + 1][j + 1], P[i][j + 1], {0, 0}, {1, 0}, {1, 1}, {0, 1}, UPV, UPV, UPV, UPV, C[i][j], C[i + 1][j], C[i + 1][j + 1], C[i][j + 1]);
    }
    rUpload(mb, itemFx);
}

void Shop::drawBox(const Obb& b, float th, Color col) const {
    P2 v = {-b.u.y, b.u.x};
    Vector2 lo[4], hi[4];
    for (int k = 0; k < 4; k++) {
        float su = (k == 0 || k == 3) ? -b.hu : b.hu, sv = k < 2 ? -b.hv : b.hv;
        P2 q = {b.c.x + b.u.x * su + v.x * sv, b.c.y + b.u.y * su + v.y * sv};
        lo[k] = project(q, FY + b.y0);
        hi[k] = project(q, FY + b.y1);
    }
    quadLines(hi[0], hi[1], hi[2], hi[3], th, col);
    if (view3d) {
        quadLines(lo[0], lo[1], lo[2], lo[3], th, Fade(col, 0.75f));
        for (int k = 0; k < 4; k++) DrawLineEx(lo[k], hi[k], th, Fade(col, 0.75f));
    }
}

// ------------------------------------------------------------------ интерфейс
static const float CAT_Y = TAB_Y + 46, CAT_H = 28, ROW_H = 52;
static int gCatRows = 3;                 // строк кнопок разделов (в каталоге автотестов их больше трёх)
static float listTop() { return CAT_Y + gCatRows * (CAT_H + 4) + 8; }
static int hintLines(int SH) { return SH >= 860 ? 6 : (SH >= 600 ? 3 : 0); }     // на низком экране подсказки уступают место списку
static float hintH(int SH) { int n = hintLines(SH); return n ? 12.0f + n * 19.0f : 0.0f; }
static int listRows(int SH) { return std::max(1, (int)((SH - listTop() - hintH(SH) - 100) / ROW_H)); }

std::vector<Shop::IBtn> Shop::itemButtons(int SW, int SH) const {
    (void)SW;
    std::vector<IBtn> b;
    float x = 14, w = PANEL_W - 28;
    gCatRows = catalogMode() ? std::max(3, ((int)std::min<size_t>(cats.size(), 15) + 2) / 3) : 3;
    for (size_t i = 0; catalogMode() && i < cats.size() && i < 15; i++) {
        float bx = x + (i % 3) * (w / 3 + 1), by = CAT_Y + (float)(i / 3) * (CAT_H + 4);
        b.push_back({{bx, by, w / 3 - 2, CAT_H}, 130 + (int)i, cats[i]});
    }
    int rows = listRows(SH), n = (int)editorList().size();
    float y = listTop();
    for (int r = 0; r < rows && r + listScroll < n; r++) b.push_back({{x - 6, y + r * ROW_H, w + 12, ROW_H - 4}, 40 + r, ""});
    float yb = y + rows * ROW_H + 2;
    if (n > rows) {
        b.push_back({{x, yb, w / 2 - 3, 26}, 60, "▲"});
        b.push_back({{x + w / 2 + 3, yb, w / 2 - 3, 26}, 61, "▼"});
    }
    float ya = SH - 54.0f;
    float bw = (w - 3 * 6) / 4;
    b.push_back({{x, ya, bw, 40}, 70, "↻"});
    b.push_back({{x + (bw + 6), ya, bw, 40}, 72, "▲"});
    b.push_back({{x + 2 * (bw + 6), ya, bw, 40}, 73, "▼"});
    b.push_back({{x + 3 * (bw + 6), ya, bw, 40}, pick >= 0 ? 74 : 71, pick >= 0 ? "Отмена" : planMode ? "Убрать" : "Продать"});
    return b;
}

void Shop::itemsUpdate(Vector2 m, bool overUI, bool free, int SW, int SH) {
    Lot& lot = lots[cur];
    bool clicked = plat::pressed();
    static bool pressOnFloor = false;       // нажатие началось на плане, а не на панели
    if (clicked) pressOnFloor = !overUI;
    std::vector<int> list = editorList();
    if (pick >= 0 && std::find(list.begin(), list.end(), pick) == list.end()) pick = -1;
    int rows = listRows(SH);
    int maxScroll = std::max(0, (int)list.size() - rows);
    for (const IBtn& b : itemButtons(SW, SH)) {
        if (!CheckCollisionPointRec(m, b.r) || !clicked) continue;
        if (b.id >= 130 && b.id < 145) { catSel = b.id - 130; listScroll = 0; }
        else if (b.id >= 40 && b.id < 60) {
            int k = b.id - 40 + listScroll;
            if (k < (int)list.size()) {
                pick = pick == list[k] ? -1 : list[k];
                selId = 0; idrag = false; ipress = false;
                grabOff = {0, 0}; wallDh = 0; snapQ = 0; gAng = 0;
            }
        }
        else if (b.id == 60) listScroll = std::max(0, listScroll - 1);
        else if (b.id == 61) listScroll = std::min(maxScroll, listScroll + 1);
        else if (b.id == 70) rotateSel(QUARTER);
        else if (b.id == 72) stepLevel(1);
        else if (b.id == 73) stepLevel(-1);
        else if (b.id == 71) { if (selId) sellItem(selId, RESALE, false); else say("Сначала выберите предмет"); }
        else if (b.id == 74) pick = -1;
    }
    listScroll = std::clamp(listScroll, 0, maxScroll);
    float wheel = plat::wheel();
    if (wheel != 0 && m.x < PANEL_W) listScroll = std::clamp(listScroll - (wheel > 0 ? 1 : -1), 0, maxScroll);
    // картинки для видимых строк каталога
    for (int r = 0; r < rows && r + listScroll < (int)list.size(); r++) mdl::thumb(modelOf(list[r + listScroll]));

    // клавиши
    bool sh = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (IsKeyPressed(KEY_R)) rotateSel(sh ? -QUARTER : QUARTER);
    if (IsKeyPressed(KEY_Q)) rotateSel(-15 * DEG2RAD);
    if (IsKeyPressed(KEY_E)) rotateSel(15 * DEG2RAD);
    if (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) stepLevel(1);
    if (IsKeyPressed(KEY_PAGE_DOWN) || IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) stepLevel(-1);
    if ((IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_X)) && selId && pick < 0) { idrag = false; ipress = false; sellItem(selId, RESALE, false); }

    // правая кнопка без движения - отмена выбора
    if (plat::rpressed()) { rmbClick = true; rmbAt = m; }
    if (rmbClick && std::hypot(m.x - rmbAt.x, m.y - rmbAt.y) > 5) rmbClick = false;
    bool rmbDone = false;
    if (plat::rreleased()) { rmbDone = rmbClick; rmbClick = false; }
    if (plat::touch) rmbDone = false;       // на сенсорном экране жест двумя пальцами только двигает вид; отмена - кнопкой

    hoverId = 0;
    ghost.on = false;
    if (pick >= 0) {
        if (rmbDone) { pick = -1; return; }
        if (plat::touch) {
            // палец: пока он на экране, предмет виден "призраком" и ездит за пальцем; отпустили - поставили
            bool rel = plat::released();
            if (pressOnFloor && !overUI && (plat::down() || rel)) {
                computeGhost(pick, 0, m, free);
                if (rel && ghost.on) {
                    if (ghost.ok) placeNew();
                    else say(ghost.why, 2.0f);
                }
            }
            if (!plat::down()) pressOnFloor = false;
            return;
        }
        if (!overUI) {
            computeGhost(pick, 0, m, free);
            if (clicked && ghost.on) {
                if (ghost.ok) placeNew();
                else say(ghost.why, 2.0f);
            }
        }
        return;
    }
    if (idrag) {
        int i = findItem(selId);
        if (i < 0) { idrag = false; return; }
        computeGhost(lot.items[i].def, selId, m, free);
        if (rmbDone || plat::rpressed()) { idrag = false; ipress = false; ghost.on = false; return; }
        if (plat::released() || !plat::down()) {
            if (ghost.on && ghost.ok) commitMove();
            else if (ghost.on) say(ghost.why, 2.0f);
            idrag = false; ipress = false; ghost.on = false;
        }
        return;
    }
    if (rmbDone) selId = 0;
    if (!overUI) hoverId = pickItem(m);
    if (clicked && !overUI) {
        if (hoverId) {
            int hi = findItem(hoverId);
            int host = hi >= 0 ? lot.items[hi].host : 0;
            pressWasSel = selId == hoverId;
            if (!(selId && selId == host)) selId = hoverId;      // выбран стеллаж - тащим его, а не товар на нём
            else pressWasSel = false;
            ipress = true; pressAt = m;
        } else selId = 0;
    }
    if (ipress && plat::rdown()) ipress = false;        // второй палец - это уже жест камеры
    if (ipress && plat::down() && std::hypot(m.x - pressAt.x, m.y - pressAt.y) > (plat::touch ? 14 : 6)) {
        int i = findItem(selId);
        if (i >= 0) {
            const PlacedItem& it = lot.items[i];
            idrag = true;
            gAng = it.ang; snapQ = 0; wallDh = 0;
            if (it.host) {
                int hq = findItem(it.host);
                if (hq >= 0) snapQ = (((int)std::lround(wrapAngle(it.ang - lot.items[hq].ang) / QUARTER)) % 4 + 4) % 4;
            }
            grabOff = {0, 0};
            P2 fc;
            if (!it.host && defs[it.def].kind <= 1 && mouseFloor(pressAt, fc)) grabOff = {it.x - fc.x, it.y - fc.y};
            if (defs[it.def].kind == 2) wallDh = it.h - (defs[it.def].id == "camera" ? city->premises[cur].ceil - 0.012f - FY - defs[it.def].h - 0.12f : 1.72f - defs[it.def].h / 2);
            if (it.host) {      // номер полки, на которой стоял
                int hi = findItem(it.host);
                if (hi >= 0) {
                    int k = 0;
                    for (const ItemLevel& l : defs[lot.items[hi].def].lv)
                        if (lot.items[hi].h + l.y < it.h - 0.012f) k++;
                    levelSel = k;
                }
            }
        }
        ipress = false;
    }
    if (ipress && plat::released()) {
        ipress = false;
        // повторный щелчок по товару - выбрать стеллаж, на котором он стоит
        int i = findItem(selId);
        if (pressWasSel && i >= 0 && lot.items[i].host) selId = lot.items[i].host;
    }
}

void Shop::itemsOverlay(int SW, int SH) {
    (void)SW; (void)SH;
    if (cur < 0) return;
    const Lot& lot = lots[cur];
    Vector2 ms = plat::pos();
    if (plat::touch) ms.y -= 86;            // подсказка над пальцем, а не под ним
    auto tip = [&](const std::string& s, Color c, float dy) {
        Vector2 tm = uiMeasure(s.c_str(), 17, true);
        float x = std::min(ms.x + 18, edSW - tm.x - 24.0f);
        ui::pill({x, ms.y + dy, tm.x + 16, tm.y + 10}, {14, 18, 26, 225});
        uiText(s.c_str(), x + 8, ms.y + dy + 5, 17, c, true);
    };
    if (hoverId && hoverId != selId && !ghost.on) {
        int i = findItem(hoverId);
        if (i >= 0) {
            drawBox(obbOf(lot.items[i]), 2, {255, 255, 255, 200});
            tip(defs[lot.items[i].def].name, WHITE, 16);
        }
    }
    if (selId && !(idrag && ghost.on)) {
        int i = findItem(selId);
        if (i >= 0) drawBox(obbOf(lot.items[i]), 3, {255, 214, 90, 255});
    }
    if (ghost.on) {
        Color col = ghost.ok ? Color{90, 230, 120, 255} : Color{255, 80, 70, 255};
        drawBox(obbOf(ghost.it), 3, col);
        const ItemDef& D = defs[ghost.it.def];
        std::string s;
        if (!ghost.ok) s = ghost.why;
        else if (pick >= 0) s = TextFormat("%s · %s ₽", D.name.c_str(), fmtMoney(D.price));
        else s = "Отпустите, чтобы поставить";
        tip(s, ghost.ok ? WHITE : Color{255, 150, 140, 255}, 16);
        if (ghost.ok && ghost.levels > 1) tip(TextFormat("полка %d из %d  ·  PgUp / PgDn", ghost.level + 1, ghost.levels), {190, 205, 225, 255}, 46);
        else if (ghost.ok && ghost.onWall) tip(TextFormat("высота %.2f м%s", ghost.it.h, view3d ? "" : "  ·  PgUp / PgDn"), {190, 205, 225, 255}, 46);
    }
}

// перенос длинного названия на две строки
static void wrap2(const std::string& s, float size, float maxW, std::string& a, std::string& b) {
    a = s; b.clear();
    if (uiMeasure(s.c_str(), size).x <= maxW) return;
    size_t best = std::string::npos;
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == ' ' && uiMeasure(s.substr(0, i).c_str(), size).x <= maxW) best = i;
    if (best == std::string::npos) return;
    a = s.substr(0, best); b = s.substr(best + 1);
    while (!b.empty() && uiMeasure(b.c_str(), size).x > maxW) {       // совсем длинное - обрезаем
        size_t cut = b.size() - 1;
        while (cut > 0 && (b[cut] & 0xC0) == 0x80) cut--;
        b = b.substr(0, cut);
        if (uiMeasure((b + "…").c_str(), size).x <= maxW) { b += "…"; break; }
    }
}

void Shop::itemsPanel(int SW, int SH) {
    Vector2 m = plat::touch ? Vector2{-1000, -1000} : plat::pos();     // на сенсорном экране кнопки под "курсором" не подсвечиваются
    std::vector<int> list = editorList();
    int rows = listRows(SH);
    if (!catalogMode()) {
        uiText("Из коробок", 14, CAT_Y + 2, 16, WHITE, true);
        uiText(list.empty() ? "Новых предметов нет." : "Выберите предмет и поставьте", 14, CAT_Y + 28, 13.5f, {170, 182, 196, 255});
        uiText(list.empty() ? "Заказ — на компьютере: «Рынок»." : "его на план. Заказ — «Рынок».", 14, CAT_Y + 46, 13.5f, {170, 182, 196, 255});
        uiText(list.empty() ? "Грузовик привезёт коробки ко входу." : "Уже стоящее можно двигать мышью.", 14, CAT_Y + 64, 13.5f, {170, 182, 196, 255});
    }
    const Lot& lot = lots[cur];
    int si = findItem(selId);
    for (const IBtn& b : itemButtons(SW, SH)) {
        bool hot = CheckCollisionPointRec(m, b.r);
        if (b.id >= 40 && b.id < 60) {
            int k = b.id - 40 + listScroll;
            if (k >= (int)list.size()) continue;
            int di = list[k];
            const ItemDef& D = defs[di];
            bool act = pick == di;
            Color c = act ? Color{46, 125, 70, 255} : (hot ? Color{58, 67, 83, 255} : Color{34, 40, 52, 255});
            ui::card(b.r, c);
            Rectangle tr = {b.r.x + 4, b.r.y + 3, ROW_H - 10, ROW_H - 10};
            DrawRectangleRounded(tr, 0.14f, 6, {226, 229, 234, 255});
            Texture2D t = mdl::thumb(modelOf(di));
            if (t.id) DrawTexturePro(t, {0, 0, (float)t.width, -(float)t.height}, {tr.x + 2, tr.y + 2, tr.width - 4, tr.height - 4}, {0, 0}, 0, WHITE);
            float tx = tr.x + tr.width + 8, tw = b.r.x + b.r.width - tx - 6;
            std::string l1, l2;
            wrap2(D.name, 14, tw, l1, l2);
            uiText(l1.c_str(), tx, b.r.y + 2, 13.5f, WHITE, false, false);
            if (!l2.empty()) uiText(l2.c_str(), tx, b.r.y + 16, 13.5f, WHITE, false, false);
            bool poor = money < D.price;
            if (planMode) uiText(TextFormat("%s ₽", fmtMoney(D.price)), tx, b.r.y + 31, 14.0f, Color{150, 205, 255, 255}, true, false);
            else if (freeBuy) uiText(TextFormat("%s ₽", fmtMoney(D.price)), tx, b.r.y + 31, 14.0f, poor ? Color{255, 140, 130, 255} : Color{140, 230, 150, 255}, true, false);
            else uiText(TextFormat("в коробках: %d", cratesOf(di)), tx, b.r.y + 31, 13.0f, Color{140, 230, 150, 255}, true, false);
            const char* dim = TextFormat("%.2f×%.2f×%.2f", D.w, D.d, D.h);
            Vector2 dm = uiMeasure(dim, 11.5f);
            uiText(dim, b.r.x + b.r.width - dm.x - 6, b.r.y + 34, 11.5f, {160, 170, 185, 255}, false, false);
            continue;
        }
        bool active = b.id >= 130 && b.id < 145 && b.id - 130 == catSel;
        bool dim = false;
        if (b.id == 71) dim = si < 0;
        if (b.id == 70) dim = si < 0 && pick < 0;
        if (b.id == 72 || b.id == 73) {
            int d = pick >= 0 ? pick : (si >= 0 ? lot.items[si].def : -1);
            dim = d < 0 || !(defs[d].kind == 2 || defs[d].kind == 1);
        }
        Color c = active ? Color{46, 125, 70, 255} : (b.id == 71 ? Color{132, 58, 52, 255} : Color{52, 60, 74, 255});
        if (dim) c = {40, 45, 55, 255};
        else if (hot) { c.r += 22; c.g += 22; c.b += 22; }
        ui::face(b.r, c);
        float fs = (b.id >= 130 && b.id < 145) ? 11.0f : (b.id >= 70 ? 13.0f : 15.0f);
        if (b.id == 70 || b.id == 72 || b.id == 73 || b.id == 60 || b.id == 61) fs = 19;
        else { const float tw = uiMeasure(b.label.c_str(), fs, true).x; if (tw > b.r.width - 8) fs = std::max(8.0f, fs * (b.r.width - 8) / tw); }   // длинная подпись ужимается под кнопку
        uiTextC(b.label.c_str(), b.r.x + b.r.width / 2, b.r.y + b.r.height / 2, fs, dim ? Color{120, 128, 140, 255} : WHITE, fs < 19);
    }
    if ((int)list.size() > rows) {
        // полоска прокрутки
        float y0 = listTop(), hh = rows * ROW_H - 4;
        float k0 = (float)listScroll / list.size(), k1 = (float)std::min((int)list.size(), listScroll + rows) / list.size();
        DrawRectangle((int)PANEL_W - 5, (int)(y0 + hh * k0), 3, (int)(hh * (k1 - k0)), {255, 255, 255, 90});
    }
    // подсказки (сколько строк помещается - зависит от высоты экрана)
    int nl = hintLines(SH);
    if (!nl) return;
    float y = SH - 60.0f - hintH(SH) + 4;
    Color g = {170, 182, 196, 255}, hl = {255, 225, 150, 255};
    std::vector<std::string> ln;
    if (pick >= 0) {
        const ItemDef& D = defs[pick];
        ln.push_back(D.name);
        ln.push_back(D.kind == 2 ? "Наведите на стену и нажмите ЛКМ" : (D.kind == 3 ? "Крепится к потолку. ЛКМ — поставить" : (D.kind == 1 ? "ЛКМ — на пол, полку или прилавок" : "ЛКМ — поставить, у стены встаёт вплотную")));
        ln.push_back(D.kind == 2 ? "PgUp / PgDn — выше, ниже · ПКМ — конец" : (D.kind == 1 ? "R — повернуть · PgUp / PgDn — полка" : "R — повернуть на 90°, Q / E — на 15°"));
        ln.push_back(D.kind == 1 || D.kind == 2 ? "Esc или ПКМ — закончить" : "Shift — без привязки к стенам и сетке");
        ln.push_back(D.kind == 1 || D.kind == 2 ? "Ctrl+Z — отменить действие" : "Esc или ПКМ — закончить");
    } else if (si >= 0) {
        const PlacedItem& it = lot.items[si];
        const ItemDef& D = defs[it.def];
        int kids = 0;
        long long sum = resale(it.def);
        for (const PlacedItem& o : lot.items)
            if (o.host == it.id) { kids++; sum += resale(o.def); }
        ln.push_back(D.name);
        if (planMode) ln.push_back(kids ? TextFormat("Del — убрать из проекта вместе с товаром (%d)", kids) : "Del — убрать из проекта");
        else ln.push_back(kids ? TextFormat("Del — продать с товаром (%d): +%s ₽", kids, fmtMoney(sum)) : TextFormat("Del — продать: +%s ₽", fmtMoney(sum)));
        ln.push_back(it.host ? "Тянуть — двигать · ещё щелчок — стеллаж" : (D.kind == 2 ? "Тянуть — двигать · PgUp / PgDn — высота" : "Тянуть — двигать · R, Q / E — повернуть"));
        ln.push_back(it.host ? "R — повернуть · PgUp / PgDn — другая полка" : "Ctrl+Z — отменить действие");
        ln.push_back("Esc — снять выбор");
    } else {
        ln.push_back("Выберите предмет в списке");
        ln.push_back("и поставьте его щелчком ЛКМ");
        ln.push_back("Щелчок — выбрать, тянуть — переставить");
        ln.push_back(planMode ? "Del — убрать из проекта · Ctrl+Z — отмена" : "Del — продать (70 % цены) · Ctrl+Z — отмена");
        ln.push_back(TextFormat(planMode ? "Предметов в проекте: %d" : "Предметов в помещении: %d", (int)lot.items.size()));
    }
    if (plat::touch) {      // те же подсказки для пальца
        std::string head = ln.empty() ? std::string() : ln[0];
        ln.clear();
        if (pick >= 0) ln = {head, "Ведите пальцем по полу и отпустите", "↻ — повернуть · ▲ ▼ — полка, высота", "«Отмена» — закончить"};
        else if (si >= 0) ln = {head, "Тянуть — переставить", planMode ? "«Убрать» — убрать из проекта" : "«Продать» — вернуть 70 % цены", "↻ — повернуть"};
        else ln = {"Выберите предмет в списке", "и ведите пальцем по полу", "Касание — выбрать, тянуть — двигать"};
        ln.push_back(view3d ? "Два пальца — вращать вид" : "Два пальца — двигать вид");
    } else
    ln.push_back(view3d ? "ПКМ — вращать вид · Tab — план" : "ПКМ — двигать вид · Tab — 3D");
    for (int i = 0; i < nl && i < (int)ln.size(); i++) {
        std::string s = ln[i], rest;
        if (i == 0) { wrap2(ln[i], 14.5f, PANEL_W - 24, s, rest); if (!rest.empty()) s += "…"; }
        uiText(s.c_str(), 14, y + i * 19.0f, i ? 13.0f : 14.5f, i ? g : hl, i == 0);
    }
}

// ------------------------------------------------------------------ шаг 5.31: компьютер в каждом своём помещении
// Стол ставится у стены, самой дальней от входа, где он помещается; на стол - компьютер. Если компьютер уже есть, ничего не делает.
bool Shop::ensureComputer(int i) {
    if (i < 0 || i >= (int)lots.size() || defs.empty() || !lots[i].init) return false;
    const int cd = defIndex("computer"), dd = defIndex("counter_metal");
    if (cd < 0 || dd < 0) return false;
    for (const PlacedItem& it : lots[i].items) if (it.def == cd) return true;
    const int keep = cur;
    cur = i; setCurrent(i);                  // validItem и poseAtWall работают в осях текущего помещения
    Lot& lot = lots[i];
    const Premise& p = city->premises[i];
    const ItemDef& DD = defs[dd];
    std::vector<std::pair<float, int>> order;                 // стены: сначала дальние от двери
    const Wall& dw = lot.walls[p.doorEdge];
    const float dx = (dw.ax + dw.bx) * 0.5f, dy = (dw.ay + dw.by) * 0.5f;
    for (int w = 0; w < (int)lot.walls.size(); w++) {
        if (w == p.doorEdge) continue;
        const Wall& ww = lot.walls[w];
        order.push_back({-std::hypot((ww.ax + ww.bx) * 0.5f - dx, (ww.ay + ww.by) * 0.5f - dy), w});
    }
    std::sort(order.begin(), order.end());
    bool done = false;
    std::string why;
    for (size_t oi = 0; oi < order.size() && !done; oi++) {
        const int wi = order[oi].second;
        const float len = lot.walls[wi].len();
        for (float sg : {1.0f, -1.0f}) {
            for (float s = 0.9f; s < len - 0.9f && !done; s += 0.35f) {
                PlacedItem it; it.def = dd; it.h = 0; it.id = 0;
                if (!poseAtWall(wi, s, sg, DD.d / 2 + 0.008f, it) || !validItem(it, why)) continue;
                it.id = lot.nextId++;
                lot.items.push_back(it);
                if (!DD.lv.empty()) {
                    const ItemLevel& l = DD.lv.back();
                    P2 hu = axisU(it.ang), hv = {-hu.y * hand, hu.x * hand};
                    const float mx = (l.x0 + l.x1) / 2, mz = (l.z0 + l.z1) / 2 + 0.05f;
                    PlacedItem c; c.def = cd; c.host = it.id; c.id = 0;
                    c.x = it.x + hu.x * mx + hv.x * mz; c.y = it.y + hu.y * mx + hv.y * mz; c.h = it.h + l.y; c.ang = it.ang;
                    if (validItem(c, why)) { c.id = lot.nextId++; lot.items.push_back(c); done = true; }
                }
                if (!done) { lot.items.pop_back(); lot.nextId--; }
            }
            if (done || lot.walls[wi].outer) break;
        }
    }
    // шаг 5.40: у стен места нет (всё заставлено) - стол с компьютером встаёт на любое свободное место в зале
    if (!done && lp.size() >= 3 && !DD.lv.empty()) {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (const P2& q : lp) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); }
        const ItemLevel& l = DD.lv.back();
        for (float yy = y1 - 0.6f; yy > y0 + 0.5f && !done; yy -= 0.3f)
            for (float xx = x0 + 0.6f; xx < x1 - 0.5f && !done; xx += 0.3f)
                for (float ang : {0.0f, 1.5708f}) {
                    PlacedItem it; it.def = dd; it.h = 0; it.id = 0; it.x = xx; it.y = yy; it.ang = ang;
                    if (!validItem(it, why)) continue;
                    it.id = lot.nextId++;
                    lot.items.push_back(it);
                    P2 hu = axisU(it.ang), hv = {-hu.y * hand, hu.x * hand};
                    const float mx = (l.x0 + l.x1) / 2, mz = (l.z0 + l.z1) / 2;
                    PlacedItem c; c.def = cd; c.host = it.id; c.id = 0;
                    c.x = it.x + hu.x * mx + hv.x * mz; c.y = it.y + hu.y * mx + hv.y * mz; c.h = it.h + l.y; c.ang = it.ang;
                    if (validItem(c, why)) { c.id = lot.nextId++; lot.items.push_back(c); done = true; break; }
                    lot.items.pop_back(); lot.nextId--;
                }
    }
    if (done) { rebuildItemFx(); layoutStamp++; }
    cur = keep;
    if (keep >= 0) setCurrent(keep);
    return done;
}

// ------------------------------------------------------------------ готовая обстановка (для автотестов и снимков)
int Shop::demoItems() {
    if (cur < 0 || defs.empty()) return 0;
    Lot& lot = lots[cur];
    const Premise& p = city->premises[cur];
    lot.items.clear(); lot.nextId = 1;
    const float Hc = p.ceil - 0.012f - FY;
    RNG rng(1000 + (uint32_t)cur * 31);
    auto add = [&](PlacedItem it) -> int {
        if (it.def < 0) return 0;
        it.id = 0;
        std::string why;
        if (!validItem(it, why)) return 0;
        it.id = lot.nextId++;
        lot.items.push_back(it);
        return it.id;
    };
    auto D = [&](const char* id) { return defIndex(id); };
    auto atWall = [&](int def, int wi, float s, float side, float h) -> int {
        if (def < 0) return 0;
        PlacedItem it; it.def = def; it.h = h;
        bool wallItem = defs[def].kind == 2;
        if (!poseAtWall(wi, s, side, wallItem ? 0.0f : defs[def].d / 2 + 0.008f, it)) return 0;
        return add(it);
    };
    auto onLevel = [&](int def, int hostId, int li, float mx, float mz, float rel) -> int {
        int hi = findItem(hostId);
        if (hi < 0 || def < 0) return 0;
        const PlacedItem H = lot.items[hi];
        const ItemDef& HD = defs[H.def];
        if (li < 0 || li >= (int)HD.lv.size()) return 0;
        P2 hu = axisU(H.ang), hv = {-hu.y * hand, hu.x * hand};
        PlacedItem it; it.def = def; it.host = hostId;
        it.x = H.x + hu.x * mx + hv.x * mz; it.y = H.y + hu.y * mx + hv.y * mz;
        it.h = H.h + HD.lv[li].y; it.ang = wrapAngle(H.ang + rel);
        return add(it);
    };
    // вход
    const Wall& dw = lot.walls[p.doorEdge];
    float dpos = p.doorT * dw.len();
    for (const Opening& o : dw.ops)
        if (o.kind == 2) dpos = o.pos;

    if (demoGate && D("antitheft_gate") >= 0) {      // шаг 5.24 (ключ --demogate): антикражные рамки сразу за дверью
        PlacedItem it; it.def = D("antitheft_gate");
        it.x = dpos; it.y = 1.0f; it.ang = 0;
        if (!add(it)) printf("DEMO gate not placed\n");
    }
    // шаг 5.22 (ключ --demotill): 1 - кассовый бокс с лентой вместо прилавка, 2 - ещё и две кассы самообслуживания
    bool beltPlaced = false;
    if (demoTill >= 1 && D("checkout_belt") >= 0) {
        const int def = D("checkout_belt"), probe = D("basket_stack"), selfDef = D("self_checkout");
        float sUsed = 1;
        for (int k = 0; k < 14 && !beltPlaced; k++) {
            float sgn = (k % 2) ? hand : -hand;          // сначала так, чтобы зона упаковки была ближе к выходу
            float off = 1.45f + 0.3f * (float)(k / 2) + defs[def].d / 2;
            if (off > 5.0f) break;
            PlacedItem it; it.def = def;
            P2 want = {-sgn, 0};
            it.x = dpos + sgn * off;
            it.ang = std::atan2(-hand * want.x, hand * want.y);
            for (float y0 : {hand * sgn > 0 ? 1.7f : 0.9f, 0.9f}) {                  // начало ленты смотрит на витрину: оставляем место очереди
                it.y = y0 + defs[def].w / 2;
                PlacedItem pr; pr.def = probe; pr.x = it.x + sgn * (defs[def].d / 2 + 0.5f); pr.y = it.y;       // место кассира свободно?
                std::string why;
                if (probe >= 0 && !validItem(pr, why)) continue;
                beltPlaced = add(it) != 0; sUsed = sgn;
                if (beltPlaced) break;
            }
        }
        if (beltPlaced && demoTill >= 2 && selfDef >= 0)
            for (int n = 0, made = 0; n < 8 && made < 2; n++) {
                PlacedItem it; it.def = selfDef;
                it.x = dpos - sUsed * (1.75f + defs[selfDef].d / 2); it.y = 1.3f + 1.25f * n;
                P2 want = {sUsed, 0};
                it.ang = std::atan2(-hand * want.x, hand * want.y);
                if (add(it)) made++;
            }
    }
    // 1. касса сбоку от входа
    int counter = 0;
    const char* counters[] = {"counter_metal", "drawers", "cabinet"};
    for (int c = 0; c < 3 && !counter && !beltPlaced; c++) {
        int def = D(counters[c]);
        if (def < 0) continue;
        for (int k = 0; k < 14 && !counter; k++) {
            float sgn = (k % 2) ? -1.0f : 1.0f;
            float off = 1.35f + 0.3f * (float)(k / 2) + defs[def].d / 2;
            if (off > 4.5f) break;
            PlacedItem it; it.def = def;
            it.x = dpos + sgn * off; it.y = 0.75f + defs[def].w / 2;
            // вдоль прохода, лицом к входящим
            P2 want = {-sgn, 0};
            it.ang = std::atan2(-hand * want.x, hand * want.y);
            counter = add(it);
        }
    }
    // тесный киоск: тумба под кассу в любом свободном месте у стены, не ближе метра ко входу
    for (int c = 0; c < 2 && !counter && !beltPlaced; c++) {
        int def = D(counters[c == 0 ? 1 : 0]);
        if (def < 0 || defs[def].lv.empty()) continue;
        float bx0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
        for (P2 q : lp) { bx0 = std::min(bx0, q.x); bx1 = std::max(bx1, q.x); by1 = std::max(by1, q.y); }
        for (float y = 0.3f; y < by1 && !counter; y += 0.15f)
            for (float x = bx0; x < bx1 && !counter; x += 0.15f) {
                if (std::hypot(x - dpos, y - 0.75f) < 1.15f || std::fabs(x - dpos) < 0.75f) continue;
                for (int a4 = 0; a4 < 4 && !counter; a4++) {
                    PlacedItem it; it.def = def; it.x = x; it.y = y; it.ang = a4 * PI / 2;
                    counter = add(it);
                }
            }
    }
    if (counter) {
        int ci = findItem(counter);
        const ItemDef& CD = defs[lot.items[ci].def];
        if (!CD.lv.empty()) {
            const ItemLevel& l = CD.lv.back();
            int li = (int)CD.lv.size() - 1;
            onLevel(D("cash_register"), counter, li, l.x0 + 0.42f, (l.z0 + l.z1) / 2, PI);
            if (l.x1 - l.x0 > 1.5f) onLevel(D("goods_cheese"), counter, li, l.x1 - 0.48f, (l.z0 + l.z1) / 2 + 0.1f, 0);
        }
        PlacedItem ch; ch.def = D("chair_wood");
        const PlacedItem C = lot.items[ci];
        P2 u = axisU(C.ang), v = {-u.y * hand, u.x * hand};
        ch.x = C.x - v.x * (CD.d / 2 + 0.45f) - u.x * 0.3f; ch.y = C.y - v.y * (CD.d / 2 + 0.45f) - u.y * 0.3f; ch.ang = C.ang;
        add(ch);
    }

    // 2. телевизор и часы на стене напротив входа, камера у входа
    {
        int bestW = -1; float bestY = -1e9f;
        for (size_t i = 0; i < lot.walls.size(); i++) {
            const Wall& w = lot.walls[i];
            if (w.len() < 2.2f || !w.ops.empty()) continue;
            float my = (w.ay + w.by) / 2;
            if (my > bestY) { bestY = my; bestW = (int)i; }
        }
        if (bestW >= 0) {
            float L = lot.walls[bestW].len();
            float th = std::min(1.5f, Hc - 0.75f);
            if (!atWall(D("tv_wall"), bestW, L / 2, 1, th)) atWall(D("tv_wall"), bestW, L / 2, -1, th);
            if (L > 3.4f && !atWall(D("wall_clock"), bestW, L / 2 + 1.1f, 1, std::min(1.75f, Hc - 0.5f))) atWall(D("wall_clock"), bestW, L / 2 + 1.1f, -1, std::min(1.75f, Hc - 0.5f));
        }
        int cam = D("camera");
        if (cam >= 0) {
            float L = dw.len();
            bool camOk = false;
            for (float s : {dpos + 1.3f, dpos - 1.3f, L - 0.4f, 0.4f})
                if (s > 0.3f && s < L - 0.3f && atWall(cam, p.doorEdge, s, 1, Hc - defs[cam].h - 0.12f)) { camOk = true; break; }
            // шаг 5.59: у входа не поместилась - вешаем на любую стену, сначала на дальнюю от входа (оттуда виден путь к двери)
            for (int pass = 0; pass < 3 && !camOk; pass++)
                for (size_t i = 0; i < lot.walls.size() && !camOk; i++) {
                    const Wall& w = lot.walls[i];
                    const float need = pass < 2 ? 0.84f : 0.5f;      // вход должен быть почти по центру кадра
                    if (w.len() < 1.2f || (pass == 0 && (int)i != bestW)) continue;
                    for (float side : {1.0f, -1.0f}) {
                        for (float k : {0.5f, 0.25f, 0.75f, 0.12f, 0.88f}) {
                            PlacedItem it; it.def = cam; it.h = Hc - defs[cam].h - 0.12f;
                            if (!poseAtWall((int)i, w.len() * k, side, 0.0f, it)) continue;
                            P2 u = axisU(it.ang), v = {-u.y * hand, u.x * hand};
                            if (!wallSight(cur, {it.x + v.x * 0.45f, it.y + v.y * 0.45f}, {dpos, 1.0f})) continue;      // из подсобки вход не виден
                            { float qx = dpos - it.x, qy = 1.0f - it.y, ql = std::max(0.1f, std::hypot(qx, qy)); if ((qx * v.x + qy * v.y) / ql < need || ql < 2.0f) continue; }
                            if (add(it)) { camOk = true; break; }
                        }
                        if (camOk) break;
                    }
                }
        }
    }

    // 3. стеллажи вдоль стен
    const char* shelfTypes[] = {"shelf_steel_wide", "rack_metal", "shelf_wood", "shelf_book", "shelf_display", "shelf_steel", "shelf_steel_drawers"};
    std::vector<int> shelves;
    int maxShelves = std::clamp((int)(p.area / 3.0f * demoShelfK), 2, 42);
    int wallNo = 0;
    for (size_t i = 0; i < lot.walls.size() && (int)shelves.size() < maxShelves; i++) {
        const Wall w = lot.walls[i];
        float L = w.len();
        if (L < 1.3f) continue;
        for (int sd = 0; sd < (w.outer ? 1 : 2) && (int)shelves.size() < maxShelves; sd++) {
            float side = w.outer ? (float)w.side : (sd ? -1.0f : 1.0f);
            int def = D(shelfTypes[(wallNo++ + cur) % 7]);
            if (def < 0) continue;
            if (defs[def].h > Hc - 0.05f) def = D("shelf_display");
            if (def < 0) continue;
            float sw = defs[def].w;
            float s = 0.30f;
            while (s + sw <= L - 0.25f && (int)shelves.size() < maxShelves) {
                bool blocked = false;       // витрины и двери не заставляем
                for (const Opening& o : w.ops)
                    if (s < o.pos + o.w / 2 + 0.2f && s + sw > o.pos - o.w / 2 - 0.2f) blocked = true;
                int id = blocked ? 0 : atWall(def, (int)i, s + sw / 2, side, 0);
                if (id) { shelves.push_back(id); s += sw + 0.012f; }
                else s += 0.2f;
            }
        }
    }
    // островной ряд посередине большого зала
    if (p.area > 60) {
        float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
        for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
        int def = D("shelf_steel_wide");
        if (def >= 0) {
            float sw = defs[def].w, sd = defs[def].d;
            for (float ry = miny + 3.6f; ry < maxy - 2.6f && (int)shelves.size() < maxShelves + 14; ry += 3.4f)
                for (float x = minx + 3.2f; x + sw < maxx - 3.0f && (int)shelves.size() < maxShelves + 14; x += sw + 0.012f)
                    for (int back = 0; back < 2; back++) {
                        PlacedItem it; it.def = def;
                        it.x = x + sw / 2; it.y = ry + (back ? sd / 2 + 0.006f : -sd / 2 - 0.006f);
                        P2 want = {0, back ? 1.0f : -1.0f};
                        it.ang = std::atan2(-hand * want.x, hand * want.y);
                        int id = add(it);
                        if (id) shelves.push_back(id);
                    }
        }
    }

    // 4. товар на полках
    const char* goods[] = {"goods_grocery", "goods_condensed", "goods_bleach", "goods_cheese", "goods_water", "goods_fish", "goods_cleaner", "goods_salt", "goods_spray", "goods_apples", "box_cardboard", "crate_plastic"};
    const int NG = 12;
    int placed = 0, maxGoods = 460;
    auto doorDist = [&](int id) { int k = findItem(id); return k < 0 ? 1e9f : std::hypot(lot.items[k].x - dpos, lot.items[k].y); };
    std::sort(shelves.begin(), shelves.end(), [&](int a, int b) { return doorDist(a) < doorDist(b); });
    for (size_t si = 0; si < shelves.size() && placed < maxGoods; si++) {
        int hi = findItem(shelves[si]);
        if (hi < 0) continue;
        const ItemDef HD = defs[lot.items[hi].def];
        for (size_t li = 0; li < HD.lv.size() && placed < maxGoods; li++) {
            const ItemLevel l = HD.lv[li];
            if (l.y > 1.95f) continue;                           // на самый верх не ставим
            int g = D(goods[(si * 3 + li * 5 + (size_t)cur) % NG]);
            if (g < 0) continue;
            const ItemDef& G = defs[g];
            if (G.h > l.clear || G.d > l.z1 - l.z0) { g = D("goods_condensed"); if (g < 0) continue; }
            const ItemDef& G2 = defs[g];
            if (G2.h > l.clear || G2.d > l.z1 - l.z0) continue;
            float x = l.x0 + 0.03f + G2.w / 2;
            float mz = std::min(l.z1 - G2.d / 2 - 0.02f, (l.z0 + l.z1) / 2 + 0.06f);
            while (x + G2.w / 2 <= l.x1 - 0.02f && placed < maxGoods) {
                if (rng.f() > 0.14f && onLevel(g, shelves[si], (int)li, x, mz, 0)) placed++;
                x += G2.w + 0.035f;
            }
        }
    }

    // 5. мелочи: растение и табличка у входа, коробки, огнетушитель, светильник
    {
        PlacedItem it;
        it.def = D("plant_small"); it.x = dpos + 0.95f; it.y = 0.32f; it.ang = 0;
        if (!add(it)) { it.x = dpos - 0.95f; add(it); }
        it.def = D("wet_floor_sign"); it.x = dpos + 0.2f; it.y = 2.3f; it.ang = 0.4f;
        add(it);
        it.def = D("extinguisher"); it.x = dpos - 1.15f; it.y = 0.3f; it.ang = 0;
        if (!add(it)) { it.x = dpos + 1.4f; add(it); }
        float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
        for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
        int n = 0;
        for (int k = 0; k < 40 && n < 4 && p.area > 22; k++) {      // в киоске коробки посреди зала перекрыли бы проход покупателям
            it.def = D(k % 2 ? "crate_wood" : "box_cardboard");
            it.x = rng.range(minx + 0.6f, maxx - 0.6f); it.y = rng.range(miny + (maxy - miny) * 0.45f, maxy - 0.6f); it.ang = rng.range(-0.5f, 0.5f);
            if (add(it)) n++;
        }
        it.def = D(Hc > 2.9f ? "ceiling_fan" : "lamp_ceiling");
        it.h = Hc; it.ang = 0;
        it.x = (minx + maxx) / 2; it.y = (miny + maxy) / 2;
        if (it.def >= 0 && !add(it)) { it.y += 0.8f; add(it); }
    }
    // касса обязательна: если прилавок не поместился, ставим её на любую подходящую полку или стол
    {
        int reg = D("cash_register");
        bool have = false;
        for (const PlacedItem& q : lot.items) have = have || q.def == reg || beltPlaced;
        for (size_t i = 0; i < lot.items.size() && !have && reg >= 0; i++) {
            const PlacedItem H = lot.items[i];
            if (H.host) continue;
            const ItemDef& HD = defs[H.def];
            for (int li = 0; li < (int)HD.lv.size() && !have; li++) {
                const ItemLevel& l = HD.lv[li];
                if (l.y < 0.55f || l.y > 1.25f) continue;
                for (int tries = 0; tries < 2 && !have; tries++) {
                    // место может быть занято товаром: со второй попытки освобождаем уровень
                    if (tries == 1)
                        for (size_t j = lot.items.size(); j-- > 0;)
                            if (lot.items[j].host == H.id && std::fabs(lot.items[j].h - (H.h + l.y)) < 0.02f) lot.items.erase(lot.items.begin() + j);
                    for (int a4 = 0; a4 < 4 && !have; a4++)
                        have = onLevel(reg, H.id, li, (l.x0 + l.x1) / 2, (l.z0 + l.z1) / 2, a4 * PI / 2) != 0;
                }
            }
        }
    }
    ensureComputer(cur);                 // шаг 5.41: демо-расстановка стирала компьютер, поставленный при аренде; в своём помещении он есть всегда
    rebuildItemFx();
    return (int)lots[cur].items.size();
}

// ------------------------------------------------------------------ стартовый магазин
// Новая игра начинается в уже арендованном помещении на первом этаже жилого дома. Три комнаты:
// торговый зал, подсобка с компьютером и мониторами видеонаблюдения, склад.
int Shop::makeStarter() {
    int pickLot = wantStart >= 0 && wantStart < (int)city->premises.size() ? wantStart : -1;
    if (pickLot < 0 && netNew) {            // шаг 5.57: игра по сети - у каждого игрока своё стартовое помещение (выбор по случайному числу)
        std::vector<int> c;
        const int lim = city->islPrem0 >= 0 ? city->islPrem0 : (int)city->premises.size();
        for (int i = 0; i < lim && i < (int)city->premises.size(); i++) {
            const Premise& q = city->premises[i];
            if (q.type == "unit" && q.area >= 50 && q.area <= 68 && q.pts.size() == 4) c.push_back(i);
        }
        if (!c.empty()) pickLot = c[netSeed % c.size()];
    }
    for (size_t i = 0; i < city->premises.size() && pickLot < 0; i++) {
        const Premise& q = city->premises[i];
        if (q.type == "unit" && q.area >= 55 && q.area <= 62 && q.pts.size() == 4) pickLot = (int)i;
    }
    for (size_t i = 0; i < city->premises.size() && pickLot < 0; i++)
        if (city->premises[i].type == "unit") pickLot = (int)i;
    if (pickLot < 0) return 0;
    startLot = pickLot;
    const Premise& p = city->premises[pickLot];
    Lot& lot = lots[pickLot];
    lot.state = 1;
    lot.items.clear(); lot.nextId = 1;
    cur = pickLot;
    setCurrent(pickLot);
    int n = (int)p.pts.size();
    lot.walls.resize(n);
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
    float yb = std::round((miny + (maxy - miny) * 0.60f) * 10) / 10, xm = std::round((minx + maxx) * 5) / 10;
    const float doorL = minx + 0.95f, doorR = maxx - 0.95f;       // двери в подсобку и на склад - у боковых стен
    {
        Wall a;
        a.ax = minx; a.ay = yb; a.bx = maxx; a.by = yb;
        Opening d; d.kind = 0; d.w = 0.9f; d.h = 2.05f;
        d.pos = doorL - minx; a.ops.push_back(d);
        d.pos = doorR - minx; a.ops.push_back(d);
        lot.walls.push_back(a);
        Wall b;
        b.ax = xm; b.ay = yb; b.bx = xm; b.by = maxy;
        lot.walls.push_back(b);
    }
    prepareWalls(lot.walls);
    rebuild();
    const int WA = n, WB = n + 1;
    const float Hc = p.ceil - 0.012f - FY;
    int wLeft = -1, wRight = -1, wBack = -1;
    for (int k = 0; k < n; k++) {
        const Wall& w = lot.walls[k];
        float mx = (w.ax + w.bx) / 2, my = (w.ay + w.by) / 2;
        if (std::fabs(mx - minx) < 0.3f) wLeft = k;
        if (std::fabs(mx - maxx) < 0.3f) wRight = k;
        if (std::fabs(my - maxy) < 0.3f) wBack = k;
    }
    auto D = [&](const char* id) { return defIndex(id); };
    auto add = [&](PlacedItem it) -> int {
        if (it.def < 0) return 0;
        it.id = 0;
        std::string why;
        if (!validItem(it, why)) { TraceLog(LOG_DEBUG, "стартовый магазин: %s не встал (%s)", defs[it.def].id.c_str(), why.c_str()); return 0; }
        it.id = lot.nextId++;
        lot.items.push_back(it);
        return it.id;
    };
    // место вдоль стены wi, ближайшее к точке (x, y)
    auto sAt = [&](int wi, float x, float y) {
        const Wall& w = lot.walls[wi];
        float L = w.len();
        return ((x - w.ax) * (w.bx - w.ax) + (y - w.ay) * (w.by - w.ay)) / L;
    };
    auto atWall = [&](int def, int wi, float x, float y, float side, float h) -> int {
        if (def < 0 || wi < 0) return 0;
        PlacedItem it; it.def = def; it.h = h;
        if (!poseAtWall(wi, sAt(wi, x, y), side, defs[def].kind == 2 ? 0.0f : defs[def].d / 2 + 0.008f, it)) return 0;
        return add(it);
    };
    auto onLevel = [&](int def, int hostId, int li, float mx, float mz, float rel) -> int {
        int hi = findItem(hostId);
        if (hi < 0 || def < 0) return 0;
        const PlacedItem H = lot.items[hi];
        const ItemDef& HD = defs[H.def];
        if (li < 0) li += (int)HD.lv.size();
        if (li < 0 || li >= (int)HD.lv.size()) return 0;
        P2 hu = axisU(H.ang), hv = {-hu.y * hand, hu.x * hand};
        PlacedItem it; it.def = def; it.host = hostId;
        it.x = H.x + hu.x * mx + hv.x * mz; it.y = H.y + hu.y * mx + hv.y * mz;
        it.h = H.h + HD.lv[li].y; it.ang = wrapAngle(H.ang + rel);
        return add(it);
    };
    auto freeAt = [&](int def, float x, float y, P2 want) -> int {
        if (def < 0) return 0;
        PlacedItem it; it.def = def; it.x = x; it.y = y;
        it.ang = std::atan2(-hand * want.x, hand * want.y);
        return add(it);
    };

    // --- торговый зал: стеллажи у боковых стен и у перегородки, прилавок с кассой, камера
    std::vector<int> shelves;
    {
        auto row = [&](int wi, float x, const char* t0, const char* t1) {
            float y = miny + 0.55f;
            for (const char* t : {t0, t1}) {
                int def = D(t);
                if (def < 0) continue;
                if (defs[def].h > Hc - 0.05f) def = D("shelf_display");
                float sw = defs[def].w;
                if (y + sw > yb - 1.25f) break;
                int id = atWall(def, wi, x, y + sw / 2, 1, 0);
                if (id) shelves.push_back(id);
                y += sw + 0.03f;
            }
        };
        row(wLeft, minx, "shelf_steel_wide", "shelf_steel_wide");
        row(wRight, maxx, "shelf_steel_wide", "shelf_display");
        float x = doorL + 0.85f;
        for (int k = 0; k < 3; k++) {
            int def = D("shelf_steel");
            if (def < 0) break;
            if (defs[def].h > Hc - 0.05f) def = D("shelf_wood");
            float sw = defs[def].w;
            int id = atWall(def, WA, x + sw / 2, yb, -1, 0);
            if (id) shelves.push_back(id);
            x += sw + 0.03f;
        }
    }
    const float cashX = std::min(xm + 1.6f, doorR - 2.0f);
    int counter = 0;
    {
        int cdef = D("drawers");
        if (cdef >= 0) counter = freeAt(cdef, cashX, yb - 0.06f - 1.05f - defs[cdef].d / 2, {0, 1});      /* шаг 5.35: ящики и касса смотрят на продавца, а не на покупателя */
        if (counter) {
            const ItemDef& CD = defs[cdef];
            if (!CD.lv.empty()) {
                const ItemLevel& l = CD.lv.back();
                onLevel(D("cash_register"), counter, -1, (l.x0 + l.x1) / 2, (l.z0 + l.z1) / 2, PI);
            }
            freeAt(D("chair_wood"), cashX, yb - 0.06f - 0.5f, {0, -1});
        }
    }
    atWall(D("camera"), WA, cashX, yb, -1, Hc - 0.286f - 0.12f);       // камера над прилавком смотрит на зал и вход
    // --- товар: шесть видов (весь стартовый ассортимент)
    {
        const char* goods[6] = {"goods_grocery", "goods_water", "goods_condensed", "goods_cheese", "goods_salt", "goods_apples"};
        int placed = 0, have[6] = {0, 0, 0, 0, 0, 0};
        for (int sid : shelves) {
            int hi = findItem(sid);
            if (hi < 0) continue;
            const PlacedItem H = lot.items[hi];
            const ItemDef HD = defs[H.def];
            for (int li = (int)HD.lv.size() - 1; li >= 0 && placed < 30; li--) {
                const ItemLevel& l = HD.lv[li];
                if (l.y > 1.75f || l.y < 0.3f) continue;
                bool done = false;
                for (int tr = 0; tr < 6 && !done; tr++) {
                    int gi = -1;                                // из подходящих по размеру - тот вид, которого пока меньше всего
                    for (int k = 0; k < 6; k++) {
                        int dk = D(goods[k]);
                        if (dk < 0 || have[k] >= 1000 || defs[dk].h > l.clear - 0.01f || defs[dk].d > (l.z1 - l.z0) - 0.01f) continue;
                        if (gi < 0 || have[k] < have[gi] || (have[k] == have[gi] && defs[dk].d > defs[D(goods[gi])].d)) gi = k;
                    }
                    if (gi < 0) break;
                    int def = D(goods[gi]);
                    float wd = defs[def].w, room = l.x1 - l.x0;
                    int cnt = room > 2 * wd + 0.12f ? 2 : 1;
                    bool any = false;
                    for (int q = 0; q < cnt; q++) {
                        float mx = cnt == 2 ? (q ? l.x1 - wd / 2 - 0.04f : l.x0 + wd / 2 + 0.04f) : (l.x0 + l.x1) / 2;
                        if (onLevel(def, sid, li, mx, (l.z0 + l.z1) / 2, 0)) { placed++; any = true; have[gi]++; }
                    }
                    if (any) done = true; else have[gi] += 1000;      // не встал - пробуем другой вид
                }
                for (int k = 0; k < 6; k++) if (have[k] >= 1000) have[k] -= 1000;
            }
        }
    }
    // --- подсобка (слева за залом): стол с компьютером и мониторами камер, стул, часы, шкаф
    {
        float cx = (doorL + 0.75f + xm) / 2;
        int desk = atWall(D("counter_metal"), wBack, cx, maxy, 1, 0);
        if (desk) {
            const ItemDef& DD = defs[D("counter_metal")];
            if (!DD.lv.empty()) {
                const ItemLevel& l = DD.lv.back();
                float mz = (l.z0 + l.z1) / 2;
                onLevel(D("computer"), desk, -1, (l.x0 + l.x1) / 2, mz + 0.05f, 0);
                onLevel(D("tv_small"), desk, -1, l.x0 + 0.30f, mz, 0.25f);
                onLevel(D("tv_small"), desk, -1, l.x1 - 0.30f, mz, -0.25f);
            }
            freeAt(D("chair_wood"), cx, maxy - 0.14f - DD.d - 0.5f, {0, 1});
        }
        atWall(D("wall_clock"), WB, xm, (yb + maxy) / 2, 1, std::min(1.8f, Hc - 0.5f));
    }
    // --- склад (справа за залом): складские стеллажи, коробки, ящики
    {
        int rk = D("rack_metal");
        std::vector<int> racks;
        if (rk >= 0) {
            float sw = defs[rk].w, x = xm + 0.06f + 0.2f;
            for (int k = 0; k < 2 && x + sw < maxx - 0.3f; k++, x += sw + 0.03f) {
                int id = atWall(rk, wBack, x + sw / 2, maxy, 1, 0);
                if (id) racks.push_back(id);
            }
        }
        const char* stuff[4] = {"box_cardboard", "crate_plastic", "box_cardboard", "box_cardboard"};
        int k = 0;
        for (int rid : racks) {
            int hi = findItem(rid);
            const ItemDef HD = defs[lot.items[hi].def];
            for (int li = 0; li < (int)HD.lv.size() && li < 3; li++, k++) {
                const ItemLevel& l = HD.lv[li];
                int def = D(stuff[k % 4]);
                if (def < 0 || defs[def].h > l.clear - 0.01f || l.y > 1.5f) continue;
                onLevel(def, rid, li, (l.x0 + l.x1) / 2, (l.z0 + l.z1) / 2, 0);
            }
        }
        atWall(D("crate_wood"), wRight, maxx, maxy - 0.9f, 1, 0);
    }
    // --- три нераспакованные коробки на складе: вода, цветок и часы (чтобы сразу попробовать расстановку из коробки)
    {
        rebuildItemFx();
        lot.crates.clear();
        const char* ids[3] = {"goods_water", "plant_small", "wall_clock"};
        for (int k = 0; k < 3; k++) {
            int d = D(ids[k]);
            P2 q;
            if (d < 0 || !freeSpot({(xm + maxx) / 2 + 0.2f, yb + 1.1f + 0.2f * k}, q)) continue;
            Crate c; c.def = d; c.n = defs[d].units > 0 ? defs[d].units * 4 : 1; c.x = q.x; c.y = q.y; c.ang = 0.35f * k;
            lot.crates.push_back(c);
        }
    }
    lot.open = false;
    int count = (int)lot.items.size();
    cur = -1; inside = false;
    lp.clear();
    buildCols();
    rebuildItemFx();
    return count;
}

// ------------------------------------------------------------------ шаг 5.38: ресторан «под ключ»
// Кухня у дальней стены (плиты и раздаточный стол), в зале - ряды столов; у стен кабинки, в большом зале ещё барная стойка.
int Shop::demoResto() {
    if (cur < 0 || defs.empty() || lp.size() < 3) return 0;
    Lot& lot = lots[cur];
    const Premise& p = city->premises[cur];
    lot.items.clear(); lot.nextId = 1;
    const bool dbg = getenv("RESTO_DBG") != nullptr;
    auto add = [&](PlacedItem it) -> int {
        if (it.def < 0) return 0;
        it.id = 0;
        std::string why;
        if (!validItem(it, why)) { if (dbg) printf("RESTO skip %s at %.2f,%.2f: %s\n", defs[it.def].id.c_str(), it.x, it.y, why.c_str()); return 0; }
        it.id = lot.nextId++;
        lot.items.push_back(it);
        return it.id;
    };
    auto face = [&](P2 f) { return std::atan2(-hand * f.x, hand * f.y); };      // угол, при котором перед предмета смотрит в сторону f
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const P2& q : lp) { x0 = std::min(x0, q.x); y0 = std::min(y0, q.y); x1 = std::max(x1, q.x); y1 = std::max(y1, q.y); }
    const Wall& dw = lot.walls[p.doorEdge];
    float dpos = p.doorT * dw.len();
    for (const Opening& o : dw.ops)
        if (o.kind == 2) dpos = o.pos;
    if (dbg) printf("RESTO room x %.2f..%.2f y %.2f..%.2f area %.1f door %.2f hand %.0f\n", x0, x1, y0, y1, p.area, dpos, hand);
    const int dStove = defIndex("resto_stove"), dPass = defIndex("resto_pass"), dT2 = defIndex("resto_table2"), dT4 = defIndex("resto_table4"),
              dBooth = defIndex("resto_booth"), dBar = defIndex("resto_bar"), dStool = defIndex("bar_stool");
    if (dStove < 0 || dT2 < 0 || dT4 < 0) return 0;
    // 1. кухня: плиты у дальней стены, лицом к залу
    int nSt = (int)std::clamp(p.area / 45.0f, 1.0f, 3.0f), made = 0;
    float kitY = y1, xm = (x0 + x1) / 2;
    std::vector<float> stX;
    for (int k = 0; k < 40 && made < nSt; k++) {
        float x = dpos < xm ? x1 - 0.72f - 0.45f * k : x0 + 0.72f + 0.45f * k;       // кухня - в дальнем от двери углу
        if (x < x0 + 0.7f || x > x1 - 0.7f) continue;
        bool clash = false;
        for (float q : stX) clash = clash || std::fabs(q - x) < defs[dStove].w + 0.12f;
        if (clash) continue;
        for (float y = y1 - defs[dStove].d / 2 - 0.04f; y > y1 - 3.0f; y -= 0.15f) {
            PlacedItem it; it.def = dStove; it.x = x; it.y = y; it.ang = face({0, -1});
            if (add(it)) { made++; stX.push_back(x); kitY = std::min(kitY, y); break; }
        }
    }
    if (!made) { lot.items.clear(); return 0; }
    // зал - та часть помещения, из которой видна входная дверь (за перегородкой остаётся кухня)
    const P2 doorP = {dpos, 0.6f};
    auto sameRoom = [&](P2 q) {
        for (const Wall& w : lot.walls) {
            if (w.outer || w.len() < 0.05f) continue;
            P2 a = {w.ax, w.ay}, b = {w.bx, w.by};
            float d1 = (b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x), d2 = (b.x - a.x) * (doorP.y - a.y) - (b.y - a.y) * (doorP.x - a.x);
            float d3 = (doorP.x - q.x) * (a.y - q.y) - (doorP.y - q.y) * (a.x - q.x), d4 = (doorP.x - q.x) * (b.y - q.y) - (doorP.y - q.y) * (b.x - q.x);
            if (d1 * d2 < 0 && d3 * d4 < 0) return false;
        }
        return true;
    };
    std::vector<P2> kit;                                  // места у плит и раздачи: рядом столы не ставим
    for (const PlacedItem& it : lot.items) kit.push_back({it.x, it.y - defs[dStove].d / 2 - 0.4f});
    float passY = kitY - defs[dStove].d / 2 - 1.25f;
    if (dPass >= 0 && passY > 3.5f && sameRoom({stX[0], kitY}))
        for (float dx : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f}) {
            PlacedItem it; it.def = dPass; it.x = stX[0] + dx; it.y = passY; it.ang = face({0, -1});
            if (add(it)) { kit.push_back({it.x, it.y - 0.6f}); break; }
        }
    auto nearKitchen = [&](P2 q, float r) { for (const P2& k : kit) if (std::hypot(k.x - q.x, k.y - q.y) < r) return true; return false; };
    // 2. бар у боковой стены в большом зале
    float barX = 1e9f;
    float barX0 = 1e9f, barX1 = -1e9f, barY0 = 0, barY1 = 0;      // полоса бара со стульями: столы сюда не ставим
    if (dBar >= 0 && p.area >= 45.0f && demoShelfK > 0.5f) {
        bool done = false;
        const bool rightFirst = dpos >= xm;                      // кухня в дальнем от двери углу, бар - у другой боковой стены
        for (int side = 0; side < 2 && !done; side++) {
            const bool right = (side == 0) == rightFirst;
            const float sg = right ? -1.0f : 1.0f;               // куда смотрит стойка
            for (float inset = 0.05f; inset < 2.0f && !done; inset += 0.3f)
                for (float y = y1 - 2.4f; y > 2.9f && !done; y -= 0.4f) {
                    PlacedItem it; it.def = dBar; it.ang = face({sg, 0});
                    it.x = right ? x1 - defs[dBar].d / 2 - inset : x0 + defs[dBar].d / 2 + inset; it.y = y;
                    float front = it.x + sg * defs[dBar].d / 2;
                    if (!sameRoom({front + sg * 0.9f, y}) || nearKitchen({it.x, y}, 2.3f) || !add(it)) continue;
                    done = true;
                    barX = front;
                    barX0 = std::min(it.x - sg * defs[dBar].d / 2, front + sg * 1.5f); barX1 = std::max(it.x - sg * defs[dBar].d / 2, front + sg * 1.5f);
                    barY0 = y - 1.5f; barY1 = y + 1.5f;
                    for (int k = -1; k <= 1 && dStool >= 0; k++) { PlacedItem s; s.def = dStool; s.x = front + sg * 0.42f; s.y = y + k * 0.6f; add(s); }
                }
        }
    }
    // 3. столы рядами; первый столбец у стены - кабинки
    const bool small = p.area < 60.0f;                       // в маленьком зале столы ставим плотнее и чаще на двоих
    const float thin = small ? 0.35f : 1.0f;
    const float pitchX = (small ? 2.05f : 2.45f) + (1.0f - demoShelfK) * 1.6f * thin, pitchY = (small ? 2.6f : 2.75f) + (1.0f - demoShelfK) * 1.0f * thin;
    float xEnd = x1 - 0.2f;
    int cell = 0;
    std::vector<P2> placed;
    for (float y = small ? 1.45f : 1.6f; y + 0.9f < y1; y += 0.25f)
        for (float x = x0 + 0.95f; x < xEnd - 0.6f; x += 0.25f) {
            bool close = false;
            for (const P2& q : placed) close = close || (std::fabs(q.x - x) < pitchX - 0.01f && std::fabs(q.y - y) < pitchY - 0.01f);
            if (close || !sameRoom({x, y}) || nearKitchen({x, y}, small ? 1.75f : 2.2f)) continue;
            if (std::fabs(x - dpos) < 1.3f && y < 2.7f) continue;            // проход от двери
            if (x > barX0 - 0.75f && x < barX1 + 0.75f && y > barY0 - 0.6f && y < barY1 + 0.6f) continue;     // место у стойки
            int want = small ? ((cell % 3) == 0 ? dT4 : dT2) : x < x0 + 1.2f && dBooth >= 0 ? dBooth : ((cell % 3) == 1 ? dT2 : dT4);
            for (int def : {want, dT4, dT2}) {
                PlacedItem it; it.def = def; it.x = x; it.y = y + (def == dBooth ? 0.2f : 0.0f); it.ang = face({0, 1});
                if (def == dBooth && it.y + 1.1f > y1) continue;
                if (add(it)) { placed.push_back({x, y}); cell++; break; }
            }
        }
    (void)cell;
    return (int)lot.items.size();
}


// шаг 5.43: ценники. На полосе полки раньше были нарисованы случайные числа; теперь над краем полки под каждым
// товаром пишется его настоящая цена за штуку - та же, что пробивается на кассе.
void Shop::drawPriceTags(const Matrix& vp, Vector3 cam, int SW, int SH) {
    if (cur < 0 || !inside || editor || lots[cur].state == 0) return;
    const Lot& lot = lots[cur];
    const float k = std::clamp(SH / 720.0f, 0.8f, 1.7f);
    P2 cl = toL(cam.x, cam.z);
    struct Tag { float x, y, d; int price; bool empty; };
    std::vector<Tag> tags;
    for (const PlacedItem& it : lot.items) {
        const ItemDef& D = defs[it.def];
        if (D.units <= 0 || !it.host) continue;
        float dd = std::hypot(it.x - cl.x, it.y - cl.y);
        if (dd > 5.5f) continue;
        Matrix m = itemMatrix(it);
        Vector3 fw = {m.m8, 0, m.m10};
        Vector3 w = {m.m12 + fw.x * (D.d * 0.5f + 0.015f), m.m13 - 0.022f, m.m14 + fw.z * (D.d * 0.5f + 0.015f)};
        Vector3 to = {cam.x - w.x, cam.y - w.y, cam.z - w.z};
        float dist = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
        if (dist > 5.0f || dist < 0.25f || (to.x * fw.x + to.z * fw.z) < 0.2f * dist) continue;      // ценник смотрит вперёд от полки
        float cx = vp.m0 * w.x + vp.m4 * w.y + vp.m8 * w.z + vp.m12, cy = vp.m1 * w.x + vp.m5 * w.y + vp.m9 * w.z + vp.m13;
        float cw = vp.m3 * w.x + vp.m7 * w.y + vp.m11 * w.z + vp.m15;
        if (cw < 0.2f) continue;
        float sx = (cx / cw * 0.5f + 0.5f) * SW, sy = (1 - (cy / cw * 0.5f + 0.5f)) * SH;
        if (sx < -20 || sx > SW + 20 || sy < -10 || sy > SH + 10) continue;
        // не видно сквозь другие стеллажи
        bool hid = false;
        P2 tl = toL(w.x, w.z);
        for (const PlacedItem& o : lot.items) {
            if (hid) break;
            if (o.host || o.id == it.host || !defs[o.def].solid || defs[o.def].kind != 0) continue;
            Obb ob = obbOf(o);
            if (std::hypot(ob.c.x - cl.x, ob.c.y - cl.y) > 7.0f) continue;
            P2 v = {-ob.u.y, ob.u.x};
            for (int q = 1; q < 10 && !hid; q++) {
                float t = q / 10.0f, px = tl.x + (cl.x - tl.x) * t, py = tl.y + (cl.y - tl.y) * t, ph = (w.y - FY) + (cam.y - w.y) * t;
                float du = (px - ob.c.x) * ob.u.x + (py - ob.c.y) * ob.u.y, dv = (px - ob.c.x) * v.x + (py - ob.c.y) * v.y;
                if (std::fabs(du) < ob.hu - 0.02f && std::fabs(dv) < ob.hv - 0.02f && ph > ob.y0 && ph < ob.y1) hid = true;
            }
        }
        for (const Wall& wl : lot.walls) {           // и сквозь стены (в проём - видно)
            if (hid) break;
            float ax = wl.ax, ay = wl.ay, bx = wl.bx, by = wl.by, L = wl.len();
            if (L < 0.05f) continue;
            float rx = cl.x - tl.x, ry = cl.y - tl.y, sx2 = bx - ax, sy2 = by - ay;
            float den = rx * sy2 - ry * sx2;
            if (std::fabs(den) < 1e-6f) continue;
            float t = ((ax - tl.x) * sy2 - (ay - tl.y) * sx2) / den, u = ((ax - tl.x) * ry - (ay - tl.y) * rx) / den;
            if (t < 0.03f || t > 0.97f || u < 0 || u > 1) continue;
            bool open = false;
            for (const Opening& op : wl.ops) if (std::fabs(u * L - op.pos) < op.w * 0.5f) open = true;
            if (!open) hid = true;
        }
        if (hid) continue;
        int price = std::max(1, (int)std::lround((double)D.price / std::max(1, D.units) * (1.0 + markupOf(cur, it.def))));
        tags.push_back({sx, sy, dist, price, qtyOf(it) == 0});
    }
    std::sort(tags.begin(), tags.end(), [](const Tag& a, const Tag& b) { return a.d > b.d; });
    for (const Tag& t : tags) {
        float s = std::clamp(1.7f / t.d, 0.4f, 1.3f) * k;
        float fs = 15.0f * s;
        const char* txt = TextFormat("%s ₽", fmtMoney(t.price));
        Vector2 ms = fs >= 6.5f ? uiMeasure(txt, fs, true) : Vector2{22 * s, 10 * s};
        Rectangle r = {t.x - ms.x * 0.5f - 4 * s, t.y - ms.y * 0.5f - 2 * s, ms.x + 8 * s, ms.y + 4 * s};
        DrawRectangleRec(r, t.empty ? Color{214, 214, 210, 235} : Color{255, 236, 110, 245});
        DrawRectangleLinesEx(r, std::max(1.0f, s), {110, 100, 60, 230});
        if (fs >= 6.5f) uiTextC(txt, t.x, t.y, fs, t.empty ? Color{120, 120, 120, 255} : Color{30, 28, 20, 255}, true);
    }
}

int Shop::dropEmptyUnder(int li, const PlacedItem& it) {
    Lot& lot = lots[li];
    Obb nb = obbOf(it);
    int n = 0;
    for (size_t q = 0; q < lot.items.size();) {
        const PlacedItem& o = lot.items[q];
        Obb ob = obbOf(o);
        if (defs[o.def].units > 0 && o.qty == 0 && o.def != it.def && o.id != it.id && !(nb.y0 >= ob.y1 - 0.004f || ob.y0 >= nb.y1 - 0.004f) && obbHit(nb, ob)) { lot.items.erase(lot.items.begin() + q); n++; }
        else q++;
    }
    return n;
}
