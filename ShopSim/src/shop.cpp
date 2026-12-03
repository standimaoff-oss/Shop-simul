// ShopSim - помещения игрока: аренда / покупка, интерьер, редактор стен, сохранение
#include "homes.h"
#include "island.h"
#include "env.h"
#include "perf.h"
#include "jobs.h"
#include "traffic.h"
#include "snow.h"
#include "shop_priv.h"
#include "plat.h"
#include "rlgl.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>


// расценки (руб)
static int wallCost(float len) { return (int)std::lround(len * 3800.0f / 100.0f) * 100; }
static int doorCost(bool ext) { return ext ? 46000 : 14500; }
static int windowCost(float w, bool ext) { return (int)std::lround(w * (ext ? 28000.0f : 9500.0f) / 100.0f) * 100; }
static int demolishCost(float len) { return (int)std::lround(len * 900.0f / 100.0f) * 100; }
static const int FILL_COST = 3000;

static const char* stateName(int s) { return s == 2 ? "в собственности" : (s == 1 ? "арендовано" : "свободно"); }

// ------------------------------------------------------------------ геометрия в осях помещения
Shop::LFrame Shop::frameOf(int i) const {
    const Premise& p = city->premises[i];
    int n = (int)p.pts.size();
    V2 a = p.pts[p.doorEdge], b = p.pts[(p.doorEdge + 1) % n];
    float l = std::hypot(b.x - a.x, b.z - a.z);
    LFrame f;
    f.o = a;
    f.ex = {(b.x - a.x) / l, (b.z - a.z) / l};
    f.ey = {-p.n.x, -p.n.z};
    return f;
}

void Shop::setFrame(int i) {
    fr = frameOf(i);
    hand = (fr.ey.x * -fr.ex.z + fr.ey.z * fr.ex.x) >= 0 ? 1.0f : -1.0f;
}

void Shop::setCurrent(int i) {
    setFrame(i);
    lp.clear();
    for (const V2& q : city->premises[i].pts) lp.push_back(toL(q.x, q.z));
}

float Shop::lotDist(int i, float x, float z) const {
    const std::vector<V2>& q = city->premises[i].pts;
    size_t n = q.size();
    bool in = false;
    float best = 1e9f;
    for (size_t a = 0, b = n - 1; a < n; b = a++) {
        if (((q[a].z > z) != (q[b].z > z)) && (x < (q[b].x - q[a].x) * (z - q[a].z) / (q[b].z - q[a].z) + q[a].x)) in = !in;
        float dx = q[b].x - q[a].x, dz = q[b].z - q[a].z, l2 = dx * dx + dz * dz;
        float t = l2 > 1e-9f ? std::clamp(((x - q[a].x) * dx + (z - q[a].z) * dz) / l2, 0.0f, 1.0f) : 0.0f;
        best = std::min(best, std::hypot(x - q[a].x - dx * t, z - q[a].z - dz * t));
    }
    return in ? 0.0f : best;
}

int Shop::ownedLot() const {
    if (startLot >= 0 && lots[startLot].state != 0) return startLot;
    for (size_t i = 0; i < lots.size(); i++)
        if (lots[i].state != 0) return (int)i;
    return -1;
}


bool Shop::insidePoly(P2 p, float tol) const {
    bool in = false;
    size_t n = lp.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        if (((lp[i].y > p.y) != (lp[j].y > p.y)) && (p.x < (lp[j].x - lp[i].x) * (p.y - lp[i].y) / (lp[j].y - lp[i].y) + lp[i].x)) in = !in;
    }
    if (in) return true;
    for (size_t i = 0; i < n; i++)
        if (segDist(p, lp[i], lp[(i + 1) % n]) < tol) return true;
    return false;
}

// наружные стены помещения (по одной на сторону контура); defaults = поставить вход и витрины
void Shop::outerWalls(int i, std::vector<Wall>& out, bool defaults) const {
    const Premise& p = city->premises[i];
    LFrame f = frameOf(i);
    auto L = [&](V2 w) { float dx = w.x - f.o.x, dz = w.z - f.o.z; return P2{dx * f.ex.x + dz * f.ex.z, dx * f.ey.x + dz * f.ey.z}; };
    int n = (int)p.pts.size();
    float H = p.ceil;
    bool kiosk = p.type == "kiosk";
    bool big = p.type == "store" || p.type == "mall" || p.type == "building";
    for (int k = 0; k < n; k++) {
        P2 a = L(p.pts[k]), b = L(p.pts[(k + 1) % n]);
        Wall w;
        w.ax = a.x; w.ay = a.y; w.bx = b.x; w.by = b.y;
        w.outer = 1; w.ext = p.ext[k];
        w.thick = kiosk ? 0.12f : (w.ext ? 0.25f : 0.14f);
        float len = w.len();
        if (defaults && w.ext) {
            float sill = kiosk ? 0.9f : 0.35f, top = std::min(H - 0.3f, 2.5f);
            if (k == p.doorEdge) {
                Opening d;
                d.kind = 2; d.w = kiosk ? 0.9f : (big ? 1.5f : 1.0f);
                d.h = std::min(2.12f, H - 0.2f); d.sill = 0;
                d.pos = std::clamp(p.doorT * len, d.w / 2 + 0.3f, std::max(d.w / 2 + 0.3f, len - d.w / 2 - 0.3f));
                w.ops.push_back(d);
                auto fill = [&](float s0, float s1) {
                    float span = s1 - s0;
                    if (span < 0.8f) return;
                    int cnt = std::max(1, (int)std::ceil(span / 2.75f));
                    float ww = (span - (cnt - 1) * 0.35f) / cnt;
                    if (ww < 0.7f) return;
                    for (int c = 0; c < cnt; c++) {
                        Opening o;
                        o.kind = 1; o.w = ww; o.sill = sill; o.h = top - sill; o.pos = s0 + ww / 2 + c * (ww + 0.35f);
                        w.ops.push_back(o);
                    }
                };
                fill(0.5f, d.pos - d.w / 2 - 0.35f);
                fill(d.pos + d.w / 2 + 0.35f, len - 0.5f);
            } else {
                float along = std::fabs((b.x - a.x) / std::max(len, 0.01f));      // параллельна фасаду со входом -> задняя стена
                if (along < 0.5f && len > 2.6f) {
                    Opening o;
                    o.kind = 1; o.w = std::min(1.8f, len - 1.4f); o.sill = std::max(sill, 0.8f); o.h = top - o.sill; o.pos = len / 2;
                    w.ops.push_back(o);
                }
            }
        }
        out.push_back(w);
    }
}

void Shop::prepareWalls(std::vector<Wall>& walls) const {
    std::vector<P2> q;
    for (const Wall& w : walls)
        if (w.outer) q.push_back({w.ax, w.ay});
    int n = (int)q.size();
    double area = 0;
    for (int k = 0; k < n; k++) area += (double)q[k].x * q[(k + 1) % n].y - (double)q[(k + 1) % n].x * q[k].y;
    float orient = area > 0 ? 1.0f : -1.0f;
    for (int k = 0; k < (int)walls.size(); k++) {
        Wall& w = walls[k];
        if (k < n && w.outer) {
            w.side = orient > 0 ? 1 : -1;
            P2 p0 = q[(k + n - 1) % n], p1 = q[k], p2 = q[(k + 1) % n], p3 = q[(k + 2) % n];
            float c0 = (p1.x - p0.x) * (p2.y - p1.y) - (p1.y - p0.y) * (p2.x - p1.x);
            float c1 = (p2.x - p1.x) * (p3.y - p2.y) - (p2.y - p1.y) * (p3.x - p2.x);
            w.e0 = c0 * orient < -1e-4f ? w.thick : 0.0f;
            w.e1 = c1 * orient < -1e-4f ? w.thick : 0.0f;
        } else {
            w.side = 1;
            w.e0 = w.e1 = w.thick / 2;
        }
        std::sort(w.ops.begin(), w.ops.end(), [](const Opening& a, const Opening& b) { return a.pos < b.pos; });
    }
}

void Shop::initLot(int i) {
    Lot& lot = lots[i];
    if (lot.init) return;
    lot.walls.clear();
    outerWalls(i, lot.walls, true);
    prepareWalls(lot.walls);
    lot.init = true;
}

// ------------------------------------------------------------------ шаг 5.35: расширение магазина
// Помещение в доме можно расширить вглубь: задняя стена отодвигается шагами по 2 м, пока позади есть свободное место
// (до наружной стены дома остаётся не меньше 0.6 м, чужие помещения не задеваются). Площадь, аренда и цена растут пропорционально.
void Shop::applyExtend(int i, float D, bool fixWalls) {
    Premise& p = city->premises[i];
    if (p.pts.size() != 4 || D <= 0) return;
    const int e = p.doorEdge, k2 = (e + 2) % 4, k3 = (e + 3) % 4;
    LFrame f = frameOf(i);
    auto L = [&](V2 w) { float dx = w.x - f.o.x, dz = w.z - f.o.z; return P2{dx * f.ex.x + dz * f.ex.z, dx * f.ey.x + dz * f.ey.z}; };
    const P2 c2 = L(p.pts[k2]), c3 = L(p.pts[k3]);
    const float oldA = std::max(1.0f, p.area);
    for (int k : {k2, k3}) { p.pts[k].x -= p.n.x * D; p.pts[k].z -= p.n.z * D; }
    double a2 = 0;
    for (int k = 0; k < 4; k++) { const V2& a = p.pts[k]; const V2& b = p.pts[(k + 1) % 4]; a2 += (double)a.x * b.z - (double)b.x * a.z; }
    p.area = (float)std::fabs(a2 * 0.5);
    const float kA = p.area / oldA;
    p.rent = (int)std::lround(p.rent * kA / 100.0f) * 100;
    p.price = (int)std::lround(p.price * (double)kA / 1000.0) * 1000;
    Lot& lot = lots[i];
    if (fixWalls) {
        for (Wall& w : lot.walls) {
            if (!w.outer) continue;
            auto hit = [&](float x, float y) { return std::hypot(x - c2.x, y - c2.y) < 0.06f || std::hypot(x - c3.x, y - c3.y) < 0.06f; };
            bool ma = hit(w.ax, w.ay), mb2 = hit(w.bx, w.by);
            if (ma) w.ay += D;
            if (mb2) w.by += D;
            if (ma && !mb2) for (Opening& o : w.ops) o.pos += D;       // проёмы боковой стены остаются на прежнем месте
        }
        prepareWalls(lot.walls);
    }
    V2 c{0, 0};
    for (const V2& v : p.pts) { c.x += v.x / 4; c.z += v.z / 4; }
    float r = 0;
    for (const V2& v : p.pts) r = std::max(r, std::hypot(v.x - c.x, v.z - c.z));
    lot.c = c; lot.rad = r;
}

bool Shop::extendInfo(float& step, long long& cost, std::string& why) const {
    step = 2.0f; cost = 0; why.clear();
    if (cur < 0) { why = "Нет помещения"; return false; }
    const Premise& p = city->premises[cur];
    const Lot& lot = lots[cur];
    if (lot.state == 0) { why = "Сначала арендуйте помещение"; return false; }
    if (p.pts.size() != 4 || p.building < 0 || p.building >= (int)city->buildings.size() || p.type == "kiosk" || p.type == "pavilion" ||
        (city->islPrem0 >= 0 && cur >= city->islPrem0) || (city->berPrem0 >= 0 && cur >= city->berPrem0)) { why = "Это помещение расширить нельзя"; return false; }
    if (lot.extD + step > 8.01f) { why = "Достигнут предел расширения (8 м)"; return false; }
    const int e = p.doorEdge, k2 = (e + 2) % 4, k3 = (e + 3) % 4;
    const V2 in = {-p.n.x, -p.n.z};
    const V2 a = p.pts[k2], b = p.pts[k3];
    const float wlen = std::hypot(b.x - a.x, b.z - a.z);
    const V2 sd = {p.pts[k2].x - p.pts[(e + 1) % 4].x, p.pts[k2].z - p.pts[(e + 1) % 4].z};
    const float sl = std::hypot(sd.x, sd.z);
    if (wlen < 1.0f || sl < 0.5f || std::fabs(sd.x * in.z - sd.z * in.x) / sl > 0.06f) { why = "Форма помещения не позволяет расширение"; return false; }
    const Building& B = city->buildings[p.building];
    for (int ix = 0; ix <= 8; ix++)
        for (int iy = 1; iy <= 5; iy++) {
            float t = ix / 8.0f, d = (step + 0.6f) * iy / 5.0f;
            float x = a.x + (b.x - a.x) * t + in.x * d, z = a.z + (b.z - a.z) * t + in.z * d;
            if (!pointInPoly(B.poly, x, z)) { why = "Позади нет места: там наружная стена дома"; return false; }
            for (size_t q = 0; q < city->premises.size(); q++)
                if ((int)q != cur && city->premises[q].building == p.building && pointInRing(city->premises[q].pts, x, z)) { why = "Позади чужое помещение"; return false; }
        }
    cost = (long long)std::lround(wlen * step * (lot.state == 2 ? 12000.0 : 8000.0) / 1000.0) * 1000;
    return true;
}

void Shop::extendShop() {
    float step; long long cost; std::string why;
    if (!extendInfo(step, cost, why)) { say(why); return; }
    if (money < cost) { say(TextFormat("Не хватает денег: расширение стоит %s ₽", fmtMoney(cost))); return; }
    money -= cost;
    const float before = city->premises[cur].area;
    applyExtend(cur, step, true);
    lots[cur].extD += step;
    setCurrent(cur);
    rebuild();
    save();
    say(TextFormat("Магазин расширен: %.0f → %.0f м², −%s ₽. Аренда теперь %s ₽/мес", before, city->premises[cur].area, fmtMoney(cost), fmtMoney(city->premises[cur].rent)), 6.0f);
}

// ------------------------------------------------------------------ запуск, сохранение
void Shop::init(City* c, const std::map<std::string, SignCell>* cells, const std::string& saveFile, bool newGame, bool starter) {
    city = c; signCells = cells; savePath = saveFile;
    lots.assign(city->premises.size(), Lot());
    orders.clear(); truck = Truck(); holding = false; boxOpen = false;
    buildZones();
    if (defs.empty()) loadCatalog(plat::isAndroid() ? "items.txt" : "assets/items.txt");
    bool fresh = newGame, sawProg = false, sawEnv = false;
    difficulty = 1;
    if (!newGame) {
        std::string fileText;
        plat::readText(savePath, fileText);
        std::istringstream f(fileText);
        std::string line;
        int curLot = -1, outerIdx = 0;
        Wall* lastWall = nullptr;
        bool ok = false;
        while (f && std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::istringstream ss(line);
            std::string tag;
            ss >> tag;
            if (tag == "SHOPSIM") { int ver = 0; ss >> ver; ok = ver >= 6; }      // старые сохранения не подходят: в шаге 5.4 помещения у края карты убраны, номера сдвинулись
            else if (!ok) break;
            else if (tag == "money") ss >> money;
            else if (tag == "start") { ss >> startLot; if (startLot >= (int)lots.size()) startLot = -1; }
            else if (tag == "clock") { ss >> day >> clockMin; day = std::max(1, day); clockMin = std::clamp(clockMin, 0.0f, 1439.0f); }
            else if (tag == "prog") { ss >> xp >> groups; groups |= 1u; sawProg = true; }
            else if (tag == "daybuy") ss >> dayBuy;
            else if (tag == "mgr") { int m = 0; ss >> m; manager = m != 0; }
            else if (tag == "mgravg") { int i = -1; long long r = 0, c = 0; int ch = 0; ss >> i >> r >> c >> ch; if (i >= 0 && i < (int)lots.size()) { lots[i].avgRev = r; lots[i].avgCogs = c; lots[i].avgChecks = ch; } }
            else if (tag == "diff") { ss >> difficulty; difficulty = std::clamp(difficulty, 0, 2); }
            else if (tag == "env") { std::string rest; std::getline(ss, rest); env::load(rest); sawEnv = true; }
            else if (tag == "jobs") { std::string rest; std::getline(ss, rest); jobs::load(rest); }
            else if (tag == "isl") { std::string rest; std::getline(ss, rest); isl::load(rest); }
            else if (tag == "homes") { std::string rest; std::getline(ss, rest); homes::load(rest); }      // шаг 5.54: купленные дома
            else if (tag == "snow") { std::string rest; std::getline(ss, rest); snow::load(rest); }      // шаг 5.13: что расчищено лопатой
            else if (tag == "hist") { DayRec r; ss >> r.day >> r.rev >> r.cogs >> r.rent >> r.buy >> r.checks; bool ok = !ss.fail(); ss >> r.loan >> r.theft; if (ss.fail()) { r.loan = 0; r.theft = 0; } if (ok) hist.push_back(r); }
            else if (tag == "loan") { int late = 0; ss >> loan.debt >> loan.pay >> loan.amount >> loan.days >> loan.term >> loan.miss >> loan.repaid >> loan.ban >> late >> loan.paidToday; loan.late = late != 0; if (ss.fail()) loan = Loan{}; }
            else if (tag == "crime") ss >> dayTheft >> dayThefts >> dayCaught >> theftTotal;
            else if (tag == "crime2") ss >> theftFined >> theftPolice >> fineTotal;
            else if (tag == "camrec") {       // шаг 5.59: запись камеры
                CamRec r; int n = 0;
                ss >> r.id >> r.lot >> r.day >> r.min >> r.kind >> r.res >> r.worth >> r.fine >> r.look >> r.sex >> r.cx >> r.cy >> r.cang >> r.ch >> r.seen >> n;
                if (!ss.fail() && n >= 0 && n <= 200) {
                    r.tr.resize((size_t)n);
                    for (P2& p : r.tr) ss >> p.x >> p.y;
                    if (!ss.fail() && camRecs.size() < 16) { camRecs.push_back(r); camRecId = std::max(camRecId, r.id); }
                }
            }
            else if (tag == "mk" && curLot >= 0) {
                std::string id; float m = -1;
                ss >> id >> m;
                int d = defIndex(id);
                if (!ss.fail() && d >= 0) { Lot& lot = lots[curLot]; lot.mk.resize(defs.size(), -1.0f); lot.mk[d] = std::clamp(m, 0.0f, 3.0f); }
            } else if (tag == "today" && curLot >= 0) ss >> lots[curLot].dayRev >> lots[curLot].dayCogs >> lots[curLot].dayChecks;
            else if (tag == "lot") {
                int idx = -1, st = 0;
                ss >> idx >> st;
                lastWall = nullptr;
                if (idx < 0 || idx >= (int)lots.size()) { curLot = -1; continue; }
                curLot = idx; outerIdx = 0;
                Lot& lot = lots[idx];
                lot.state = st;
                lot.walls.clear();
                outerWalls(idx, lot.walls, false);
                lot.init = true;
                std::string nm;
                std::getline(ss, nm);
                size_t a = nm.find_first_not_of(' ');
                if (a != std::string::npos) lot.name = nm.substr(a);
            } else if (tag == "wall" && curLot >= 0) {
                Wall w;
                ss >> w.ax >> w.ay >> w.bx >> w.by >> w.thick >> w.outer >> w.ext;
                int pt = 0;
                if (ss >> pt) w.paint = std::clamp(pt, 0, 11);
                Lot& lot = lots[curLot];
                if (w.outer) {
                    int nOuter = (int)city->premises[curLot].pts.size();
                    lastWall = outerIdx < nOuter ? &lot.walls[outerIdx] : nullptr;
                    if (lastWall) lastWall->paint = w.paint;
                    outerIdx++;
                } else {
                    lot.walls.push_back(w);
                    lastWall = &lot.walls.back();
                }
            } else if (tag == "finish" && curLot >= 0) {
                Lot& lot = lots[curLot];
                ss >> lot.floorKind >> lot.base >> lot.staff;
                lot.floorKind = std::clamp(lot.floorKind, -1, 7); lot.base = std::clamp(lot.base, 0, 3); lot.staff &= 511u;
            } else if (tag == "crew" && curLot >= 0) {           // шаг 5.43: сколько человек на должности и их уровни
                Lot& lot = lots[curLot];
                for (int k = 0; k < STAFF_N; k++) { int n = 0; ss >> n; lot.crewN[k] = (unsigned char)std::clamp(n, 0, 3); }
                for (int k = 0; k < STAFF_N; k++) for (int i = 0; i < 3; i++) { int q = 1; ss >> q; lot.crewQ[k][i] = (unsigned char)std::clamp(q, 0, 2); }
            } else if (tag == "dirt" && curLot >= 0) {
                P2 q; ss >> q.x >> q.y; if (!ss.fail() && (int)lots[curLot].dirt.size() < DIRT_MAX) lots[curLot].dirt.push_back(q);
            } else if (tag == "biz" && curLot >= 0) {
                Lot& Q = lots[curLot];
                ss >> Q.biz >> Q.menu; Q.biz = std::clamp(Q.biz, 0, 1); Q.menu &= 255u;
                for (int k = 0; k < 6; k++) { ss >> Q.menuPr[k]; Q.menuPr[k] = std::clamp(Q.menuPr[k], -2, 5); }
                int wn = 1, p6 = 0, p7 = 0;              // шаг 5.39: в конце строки - официанты и цены двух напитков (в старых сохранениях их нет)
                if (ss >> wn >> p6 >> p7) { Q.waiters = std::clamp(wn, 1, 3); Q.menuPr[6] = std::clamp(p6, -2, 5); Q.menuPr[7] = std::clamp(p7, -2, 5); }
            } else if ((tag == "bp" || tag == "todo") && curLot >= 0) {
                std::string id; PlacedItem it; int st = 0;
                if (tag == "todo") ss >> st;
                ss >> id >> it.id >> it.host >> it.x >> it.y >> it.h >> it.ang >> it.qty;
                it.def = defIndex(id);
                if (!ss.fail() && it.def >= 0 && it.id > 0) {
                    Lot& Q = lots[curLot];
                    if (tag == "bp") Q.blue.push_back(it);
                    else { Lot::Todo t; t.it = it; t.st = st ? 1 : 0; Q.todo.push_back(t); Q.nextId = std::max(Q.nextId, it.id + 1); }
                }
            } else if (tag == "job" && curLot >= 0) {
                int op = 0;
                ss >> lots[curLot].job >> lots[curLot].jobTotal >> op; lots[curLot].jobOpen = op != 0;
            } else if (tag == "plan" && curLot >= 0) {
                ss >> lots[curLot].plan; lots[curLot].plan = std::clamp(lots[curLot].plan, 0, 2);
            } else if (tag == "extend" && curLot >= 0) {
                ss >> lots[curLot].extD; lots[curLot].extD = std::clamp(lots[curLot].extD, 0.0f, 12.0f);
            } else if (tag == "facade" && curLot >= 0) {
                Lot& lot = lots[curLot];
                ss >> lot.signStyle >> lot.awning >> lot.facColor >> lot.deco;
                lot.signStyle = std::clamp(lot.signStyle, 0, 10); lot.awning = std::clamp(lot.awning, 0, 4); lot.facColor = std::clamp(lot.facColor, 0, 6); lot.deco &= 31u; if ((lot.deco & 24u) == 24u) lot.deco &= ~16u;
            } else if (tag == "cook" && curLot >= 0) {
                Cooker c;
                ss >> c.item >> c.ing[0] >> c.ing[1] >> c.ing[2] >> c.ready;
                if (!ss.fail()) lots[curLot].cooks.push_back(c);
            } else if (tag == "oven" && curLot >= 0) {
                OvenJob j; std::string id;
                ss >> j.item >> id >> j.n >> j.left;
                j.def = defIndex(id);
                if (!ss.fail() && j.def >= 0 && j.n > 0) lots[curLot].ovens.push_back(j);
            } else if (tag == "trade" && curLot >= 0) {
                Lot& lot = lots[curLot];
                int o = 0;
                ss >> o >> lot.markup >> lot.rating >> lot.revenue >> lot.cogs >> lot.checks >> lot.lost;
                lot.open = o != 0 && lot.state != 0;
                lot.markup = std::clamp(lot.markup, 0.0f, 3.0f); lot.rating = std::clamp(lot.rating, 0.0f, 1.0f);
            } else if (tag == "ads" && curLot >= 0) {      // шаг 5.59: реклама
                Lot& lot = lots[curLot];
                ss >> lot.adFly >> lot.adRadio >> lot.adGot;
                if (ss.fail()) { lot.adFly = lot.adRadio = 0; lot.adGot = 0; }
                else { ss >> lot.calmTill; if (ss.fail()) lot.calmTill = 0; }
            } else if (tag == "op" && lastWall) {
                Opening o;
                ss >> o.kind >> o.pos >> o.w >> o.sill >> o.h;
                if (o.w > 0.2f && o.pos > 0 && o.pos < lastWall->len()) lastWall->ops.push_back(o);
            } else if (tag == "crate" && curLot >= 0) {
                std::string id;
                Crate c;
                ss >> id >> c.n >> c.x >> c.y >> c.ang;
                if (!(ss >> c.h)) c.h = 0;
                c.h = std::clamp(c.h, 0.0f, 3.0f);
                c.def = defIndex(id);
                if (!ss.fail() && c.def >= 0 && c.n > 0) lots[curLot].crates.push_back(c);
            } else if (tag == "order") {
                Order o;
                int k = 0;
                ss >> o.lot >> o.eta >> k;
                for (int q = 0; q < k && ss; q++) {
                    std::string id;
                    Crate c;
                    ss >> id >> c.n;
                    c.def = defIndex(id);
                    if (!ss.fail() && c.def >= 0 && c.n > 0) o.boxes.push_back(c);
                }
                if (o.lot >= 0 && o.lot < (int)lots.size() && !o.boxes.empty()) orders.push_back(o);
            } else if (tag == "item" && curLot >= 0) {
                std::string id;
                PlacedItem it;
                ss >> id >> it.id >> it.host >> it.x >> it.y >> it.h >> it.ang;
                it.def = defIndex(id);
                bool okItem = !ss.fail();
                int q = -1;
                if (ss >> q) it.qty = q;             // в сохранениях этапа 3 остатка нет - упаковка полная
                if (okItem && it.def >= 0 && it.id > 0) {
                    Lot& lot = lots[curLot];
                    lot.items.push_back(it);
                    lot.nextId = std::max(lot.nextId, it.id + 1);
                }
            }
        }
        if (!ok) fresh = true;
        if (ok && !sawProg) groups |= 2u;            // сохранение до шага 5.3: бытовая химия там уже продавалась
        for (Lot& lot : lots) {
            if (lot.init) prepareWalls(lot.walls);
            // предмет без своей подставки (каталог изменился) - убираем
            for (size_t k = lot.items.size(); k-- > 0;) {
                int hst = lot.items[k].host;
                if (!hst) continue;
                bool found = false;
                for (const PlacedItem& o : lot.items) found = found || o.id == hst;
                if (!found) lot.items.erase(lot.items.begin() + k);
            }
        }
    }
    // геометрия всех помещений: магазины видны с улицы такими, какие они есть
    for (size_t i = 0; i < lots.size(); i++) {
        if (lots[i].extD > 0) { if (lots[i].init) applyExtend((int)i, lots[i].extD, false); else lots[i].extD = 0; }     // расширение из сохранения: стены уже записаны новыми
        initLot((int)i);
        setCurrent((int)i);
        buildMesh((int)i);
        const std::vector<V2>& q = city->premises[i].pts;
        V2 c{0, 0};
        for (const V2& v : q) { c.x += v.x / q.size(); c.z += v.z / q.size(); }
        float r = 0;
        for (const V2& v : q) r = std::max(r, std::hypot(v.x - c.x, v.z - c.z));
        lots[i].c = c; lots[i].rad = r;
    }
    lp.clear();
    cur = -1; inside = false;
    if (fresh) { difficulty = std::clamp(wantDifficulty, 0, 2); money = startMoney(difficulty); if (netNew) money /= 2;      // шаг 5.57: в игре по сети стартовый капитал делится пополам
        env::reset(wantSeason, (unsigned)GetTime() * 7919u + (unsigned)GetRandomValue(0, 1000000)); }
    else if (!sawEnv) env::reset(0, 4242u);            // старое сохранение: лето
    if (fresh && starter) {
        int n = makeStarter();
        TraceLog(LOG_INFO, "стартовый магазин: помещение %d, предметов %d", startLot, n);
    }
    for (size_t i = 0; i < lots.size(); i++) if (lots[i].state != 0) ensureComputer((int)i);      // шаг 5.31: компьютер есть в каждом своём помещении
    rebuildSigns();
}

void Shop::save() const {
    const_cast<Shop*>(this)->finishRevert();          // шаг 5.35: неоплаченная примерка отделки в сохранение не попадает
    if (savePath.empty()) return;
    std::ostringstream f;
    f << "SHOPSIM 6\n";
    f << "money " << money << "\n";
    f << "start " << startLot << "\n";
    f << "clock " << day << " " << clockMin << "\n";
    f << "prog " << xp << " " << groups << "\n";
    f << "daybuy " << dayBuy << "\n";
    f << "mgr " << (manager ? 1 : 0) << "\n";
    for (size_t i = 0; i < lots.size(); i++) if (lots[i].avgRev > 0) f << "mgravg " << i << " " << lots[i].avgRev << " " << lots[i].avgCogs << " " << lots[i].avgChecks << "\n";
    f << "diff " << difficulty << "\n";
    f << "env " << env::save() << "\n";
    f << "jobs " << jobs::save() << "\n";
    f << "isl " << isl::save() << "\n";
    f << "homes " << homes::save() << "\n";
    f << "snow " << snow::save() << "\n";
    for (const DayRec& r : hist) f << "hist " << r.day << " " << r.rev << " " << r.cogs << " " << r.rent << " " << r.buy << " " << r.checks << " " << r.loan << " " << r.theft << "\n";
    f << "loan " << loan.debt << " " << loan.pay << " " << loan.amount << " " << loan.days << " " << loan.term << " " << loan.miss << " " << loan.repaid << " " << loan.ban << " " << (int)loan.late << " " << loan.paidToday << "\n";
    f << "crime " << dayTheft << " " << dayThefts << " " << dayCaught << " " << theftTotal << "\n";
    f << "crime2 " << theftFined << " " << theftPolice << " " << fineTotal << "\n";
    for (const CamRec& r : camRecs) {
        f << "camrec " << r.id << " " << r.lot << " " << r.day << " " << r.min << " " << r.kind << " " << r.res << " " << r.worth << " " << r.fine << " " << r.look << " " << r.sex << " "
          << r.cx << " " << r.cy << " " << r.cang << " " << r.ch << " " << r.seen << " " << r.tr.size();
        for (const P2& p : r.tr) f << " " << std::round(p.x * 100) / 100 << " " << std::round(p.y * 100) / 100;
        f << "\n";
    }
    int heldLot = -1;
    if (holding) {
        heldLot = cur >= 0 && lots[cur].state != 0 ? cur : ownedLot();
        if (heldLot < 0) heldLot = startLot;
    }
    for (size_t i = 0; i < lots.size(); i++) {
        const Lot& lot = lots[i];
        if (!lot.init || (lot.state == 0 && lot.items.empty()) || lot.peer) continue;      // шаг 5.57: чужое помещение из сети в сохранение не идёт
        f << "lot " << i << " " << lot.state << " " << lot.name << "\n";
        f << "finish " << lot.floorKind << " " << lot.base << " " << lot.staff << "\n";
        if (lot.staff) {
            f << "crew";
            for (int k = 0; k < STAFF_N; k++) f << " " << (int)lot.crewN[k];
            for (int k = 0; k < STAFF_N; k++) for (int i = 0; i < 3; i++) f << " " << (int)lot.crewQ[k][i];
            f << "\n";
        }
        if (lot.signStyle || lot.awning || lot.facColor || lot.deco) f << "facade " << lot.signStyle << " " << lot.awning << " " << lot.facColor << " " << lot.deco << "\n";
        if (lot.extD > 0) f << "extend " << lot.extD << "\n";
        if (lot.plan != 1) f << "plan " << lot.plan << "\n";
        if (lot.biz != 0 || lot.menu != 0x65u) {
            f << "biz " << lot.biz << " " << lot.menu;
            for (int k = 0; k < 6; k++) f << " " << lot.menuPr[k];
            f << " " << lot.waiters << " " << lot.menuPr[6] << " " << lot.menuPr[7];
            f << "\n";
        }
        for (const P2& q : lot.dirt) f << "dirt " << q.x << " " << q.y << "\n";
        for (const Cooker& c : lot.cooks)
            f << "cook " << c.item << " " << c.ing[0] << " " << c.ing[1] << " " << c.ing[2] << " " << c.ready << "\n";
        for (const OvenJob& j : lot.ovens)
            if (j.def >= 0) f << "oven " << j.item << " " << defs[j.def].id << " " << j.n << " " << j.left << "\n";
        for (const Wall& w : lot.walls) {
            f << "wall " << w.ax << " " << w.ay << " " << w.bx << " " << w.by << " " << w.thick << " " << w.outer << " " << w.ext << " " << w.paint << "\n";
            for (const Opening& o : w.ops) f << "op " << o.kind << " " << o.pos << " " << o.w << " " << o.sill << " " << o.h << "\n";
        }
        f << "trade " << (lot.open ? 1 : 0) << " " << lot.markup << " " << lot.rating << " " << lot.revenue << " " << lot.cogs << " " << lot.checks << " " << lot.lost << "\n";
        f << "today " << lot.dayRev << " " << lot.dayCogs << " " << lot.dayChecks << "\n";
        if (lot.adFly || lot.adRadio || lot.adGot > 0 || lot.calmTill) f << "ads " << lot.adFly << " " << lot.adRadio << " " << lot.adGot << " " << lot.calmTill << "\n";
        for (size_t d = 0; d < lot.mk.size() && d < defs.size(); d++)
            if (lot.mk[d] >= 0) f << "mk " << defs[d].id << " " << lot.mk[d] << "\n";
        const bool pm = planMode && (int)i == cur;          // открыт чертёж: настоящие предметы лежат в planKeep, в lot.items - проект
        for (const PlacedItem& it : (pm ? planKeep : lot.items))
            f << "item " << defs[it.def].id << " " << it.id << " " << it.host << " " << it.x << " " << it.y << " " << it.h << " " << it.ang << " " << it.qty << "\n";
        for (const PlacedItem& it : (pm ? lot.items : lot.blue))
            f << "bp " << defs[it.def].id << " " << it.id << " " << it.host << " " << it.x << " " << it.y << " " << it.h << " " << it.ang << " " << it.qty << "\n";
        for (const Lot::Todo& t : lot.todo)
            f << "todo " << t.st << " " << defs[t.it.def].id << " " << t.it.id << " " << t.it.host << " " << t.it.x << " " << t.it.y << " " << t.it.h << " " << t.it.ang << " " << t.it.qty << "\n";
        if (lot.job) f << "job " << lot.job << " " << lot.jobTotal << " " << (lot.jobOpen ? 1 : 0) << "\n";
        for (const Crate& c : lot.crates)
            f << "crate " << defs[c.def].id << " " << c.n << " " << c.x << " " << c.y << " " << c.ang << " " << c.h << "\n";
        if (holding && (int)i == heldLot) {      // коробка в руках при выходе окажется на полу у входа
            const Premise& hp = city->premises[i];
            LFrame hf = frameOf((int)i);
            float wx = hp.door.x - hp.n.x * 1.4f, wz = hp.door.z - hp.n.z * 1.4f;
            f << "crate " << defs[hold.def].id << " " << hold.n << " " << (wx - hf.o.x) * hf.ex.x + (wz - hf.o.z) * hf.ex.z << " " << (wx - hf.o.x) * hf.ey.x + (wz - hf.o.z) * hf.ey.z << " 0\n";
        }
    }
    // заказы в пути; груз стоящего или едущего грузовика при загрузке приедет заново
    for (const Order& o : orders) {
        f << "order " << o.lot << " " << std::max(0.0f, o.eta) << " " << o.boxes.size();
        for (const Crate& c : o.boxes) f << " " << defs[c.def].id << " " << c.n;
        f << "\n";
    }
    if ((truck.state == 1 || truck.state == 2) && !truck.load.empty()) {
        f << "order " << truck.lot << " 0 " << truck.load.size();
        for (const TBox& b : truck.load) f << " " << defs[b.c.def].id << " " << b.c.n;
        f << "\n";
    }
    plat::writeText(savePath, f.str());
}

Sign Shop::signFor(int i, const std::string& text) const {
    const Premise& p = city->premises[i];
    Sign s;
    s.text = text; s.lv = 1;
    s.ang = std::atan2(p.n.z, p.n.x);
    s.x = p.door.x; s.z = p.door.z;
    const Building* b = (p.building >= 0 && p.building < (int)city->buildings.size()) ? &city->buildings[p.building] : nullptr;
    if (city->islPrem0 >= 0 && i >= city->islPrem0) {       // шаг 5.28: магазины на острове - вывеска на поясе над витринами
        s.x = p.door.x + p.n.x * 0.34f; s.z = p.door.z + p.n.z * 0.34f;
        s.y = p.ceil + 0.52f; s.h = 0.62f;
    } else if (b && b->kind == 8) {
        float cellH, fascia;
        pavilionDims(*b, cellH, fascia);
        int n = (int)p.pts.size();
        V2 a = p.pts[p.doorEdge], c = p.pts[(p.doorEdge + 1) % n];
        s.x = (a.x + c.x) / 2 + p.n.x * 0.05f; s.z = (a.z + c.z) / 2 + p.n.z * 0.05f;
        s.y = cellH + fascia / 2 - 0.02f; s.h = fascia - 0.22f;
    } else if (p.type == "unit") {
        s.y = 3.3f; s.h = 0.62f;
    } else {
        s.y = 3.45f; s.h = 0.8f;
    }
    return s;
}

void Shop::rebuildSigns() {
    rFree(signs);
    if (!signCells) return;
    MeshBuilder mb;
    mb.init(city->minx, city->minz, city->maxx, city->maxz, 4000.0f);
    bool any = false;
    int ownSlot = 0;
    for (size_t i = 0; i < lots.size(); i++) {
        if (lots[i].state == 0 && !lots[i].peer) continue;
        Sign s = signFor((int)i, lots[i].name);
        auto it = signCells->find(s.text);
        SignCell own{};
        bool custom = lots[i].signStyle != 0 || it == signCells->end() || (s.text != "МОЙ МАГАЗИН" && s.text != "АРЕНДА");
        if (custom && signPaint && ownSlot < 8) own = signPaint(ownSlot++, s.text, lots[i].signStyle);       // шаг 5.35: своё название и цвет
        else custom = false;
        if (!custom) {
            if (it == signCells->end()) it = signCells->find("МОЙ МАГАЗИН");
            if (it == signCells->end()) continue;
        }
        const SignCell& c = custom ? own : it->second;
        float h = s.h, w = std::min(8.5f, h * c.aspect);
        h = w / c.aspect;
        Frame F(s.x, s.z, s.ang);
        mb.set(L_3D, M_WHITE, rgb(40, 42, 46));
        mb.box(F, 0.0f, s.y - s.h / 2 - 0.06f, -w / 2 - 0.06f, 0.15f, s.y + s.h / 2 + 0.06f, w / 2 + 0.06f, 1.0f, true);
        mb.set(L_3D, M_SIGNS);
        mb.quad(F.at(0.165f, s.y - h / 2, w / 2), F.at(0.165f, s.y - h / 2, -w / 2), F.at(0.165f, s.y + h / 2, -w / 2), F.at(0.165f, s.y + h / 2, w / 2),
                {c.u0, c.v1}, {c.u1, c.v1}, {c.u1, c.v0}, {c.u0, c.v0}, F.dir(1, 0, 0));
        any = true;
    }
    if (any) rUpload(mb, signs);
}

// ------------------------------------------------------------------ геометрия интерьера
void Shop::meshWall(MeshBuilder& mb, const Wall& w, float H) const {
    float L = w.len();
    if (L < 0.02f) return;
    V2 wa = toW({w.ax, w.ay}), wb = toW({w.bx, w.by});
    P2 nl = {-(w.by - w.ay) / L, (w.bx - w.ax) / L};
    Frame F;
    F.o = {wa.x, FY, wa.z};
    F.f = {(wb.x - wa.x) / L, 0, (wb.z - wa.z) / L};
    F.r = {fr.ex.x * nl.x + fr.ey.x * nl.y, 0, fr.ex.z * nl.x + fr.ey.z * nl.y};
    F.s = 1;
    float r0, r1;
    if (w.outer) {
        if (w.side > 0) { r0 = 0.02f; r1 = w.thick; } else { r0 = -w.thick; r1 = -0.02f; }
    } else { r0 = -w.thick / 2; r1 = w.thick / 2; }
    float rc = (r0 + r1) / 2;
    float in = w.outer ? (float)w.side : 1.0f;      // в какую сторону открываются двери
    float Hh = H - FY;
    Color tint = w.outer ? rgb(246, 243, 236) : rgb(238, 240, 242);
    if (w.paint > 0 && w.paint < 12) tint = rgb(PAINTS[w.paint].r, PAINTS[w.paint].g, PAINTS[w.paint].b);
    // наружная отделка: её видно с улицы вместо фасада здания (в фасаде на этом месте вырез)
    Vector3 outN = Vector3Scale(F.r, w.outer ? -(float)w.side : 1.0f);
    auto skin = [&](float s0, float s1, float y0, float y1) {
        if (!w.outer || !w.ext) return;
        s0 = std::max(s0, 0.0f); s1 = std::min(s1, L);
        if (s1 - s0 < 0.004f || y1 - y0 < 0.004f) return;
        mb.set(0, skinMat, skinTint);
        float k = 1.0f / skinUv;
        mb.quad(F.at(s0, y0, 0), F.at(s1, y0, 0), F.at(s1, y1, 0), F.at(s0, y1, 0), {s0 * k, -y0 * k}, {s1 * k, -y0 * k}, {s1 * k, -y1 * k}, {s0 * k, -y1 * k}, outN);
    };
    auto solid = [&](float s0, float s1, float y0, float y1) {
        if (s1 - s0 < 0.004f || y1 - y0 < 0.004f) return;
        skin(s0, s1, y0 < 0.01f ? -FY : y0, y1);
        mb.set(0, M_INT_WALL, tint);
        // шаг 5.56: торец наружной стены на выпуклом углу лежал точно в плоскости облицовки соседней стены и просвечивал
        // сквозь неё белой рябой полосой (угол киоска, край витрины). Торец утоплен на 8 мм - изнутри он скрыт соседней стеной
        float b0 = s0, b1 = s1;
        if (w.outer) { if (w.e0 <= 0 && b0 < 0.008f) b0 = 0.008f; if (w.e1 <= 0 && b1 > L - 0.008f) b1 = L - 0.008f; }
        if (b1 - b0 > 0.004f) mb.box(F, b0, y0, r0, b1, y1, r1, 2.0f, y0 > 0.01f);
        if (y0 < 0.01f && meshBase > 0 && y1 > 0.12f) {          // плинтус вдоль пола со стороны помещения
            const BaseInfo& B = BASES[meshBase];
            mb.set(0, M_INT_FLAT, rgb(B.r, B.g, B.b));
            if (!w.outer || w.side > 0) mb.box(F, s0, 0, r1, s1, 0.085f, r1 + 0.014f, 1.0f);
            if (!w.outer || w.side < 0) mb.box(F, s0, 0, r0 - 0.014f, s1, 0.085f, r0, 1.0f);
        }
        if (y1 > Hh - 0.01f) {      // срез стены (виден в редакторе сверху)
            mb.set(0, M_INT_FLAT, w.outer ? rgb(52, 58, 70) : rgb(86, 96, 112));
            float y = y1 + 0.004f;
            mb.quad(F.at(s0, y, r0), F.at(s1, y, r0), F.at(s1, y, r1), F.at(s0, y, r1), {0, 0}, {1, 0}, {1, 1}, {0, 1}, UPV);
        }
    };
    auto flat = [&](float f0, float y0, float ra, float f1, float y1, float rb, Color c) {
        mb.set(0, M_INT_FLAT, c);
        mb.box(F, std::min(f0, f1), y0, std::min(ra, rb), std::max(f0, f1), y1, std::max(ra, rb), 1.0f, true);
    };
    auto glass = [&](Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 nrm) {
        mb.set(2, M_GLASS, rgb(150, 195, 220, 64));
        mb.quad(a, b, c, d, {0, 0}, {1, 0}, {1, 1}, {0, 1}, nrm);
    };
    // стеклянная створка, распахнутая внутрь: петля в точке sH, полотно уходит вдоль нормали
    auto glassLeaf = [&](float sH, float dir, float width, float h) {
        Color fc = rgb(52, 56, 62);
        float rA = in > 0 ? r1 : r0, rB = rA + in * width;
        float f0 = sH, f1 = sH + dir * 0.045f;
        flat(f0, 0.02f, rA, f1, 0.10f, rB, fc);
        flat(f0, h - 0.10f, rA, f1, h - 0.03f, rB, fc);
        flat(f0, 0.02f, rA, f1, h - 0.03f, rA + in * 0.06f, fc);
        flat(f0, 0.02f, rB - in * 0.06f, f1, h - 0.03f, rB, fc);
        float fm = (f0 + f1) / 2;
        glass(F.at(fm, 0.10f, rA), F.at(fm, 0.10f, rB), F.at(fm, h - 0.10f, rB), F.at(fm, h - 0.10f, rA), F.f);
        flat(fm - 0.05f, 0.95f, rB - in * 0.16f, fm + 0.05f, 1.35f, rB - in * 0.12f, rgb(220, 224, 228));
    };

    float cur = -w.e0;
    for (const Opening& o : w.ops) {
        float s0 = o.pos - o.w / 2, s1 = o.pos + o.w / 2, top = std::min(o.sill + o.h, Hh);
        solid(cur, s0, 0, Hh);
        if (o.sill > 0.01f) solid(s0, s1, 0, o.sill);
        solid(s0, s1, top, Hh);
        cur = s1;
        if (o.kind == 1) {              // окно: рама, импосты, стекло
            Color fc = w.ext ? rgb(56, 60, 66) : rgb(242, 242, 240);
            float d = 0.035f, b = 0.05f;
            flat(s0, o.sill, rc - d, s1, o.sill + b, rc + d, fc);
            flat(s0, top - b, rc - d, s1, top, rc + d, fc);
            flat(s0, o.sill, rc - d, s0 + b, top, rc + d, fc);
            flat(s1 - b, o.sill, rc - d, s1, top, rc + d, fc);
            int nm = (int)(o.w / 1.35f);
            for (int k = 1; k <= nm; k++) {
                float s = s0 + o.w * k / (nm + 1);
                flat(s - 0.022f, o.sill, rc - d, s + 0.022f, top, rc + d, fc);
            }
            if (o.serve) {              // окно выдачи: внизу открытый проём, над ним стекло, снаружи прилавок, сверху козырёк
                float hatch = std::min(top - 0.25f, o.sill + 0.62f);
                float h0 = std::max(s0 + b, o.pos - 0.55f), h1 = std::min(s1 - b, o.pos + 0.55f);
                flat(s0, hatch - 0.02f, rc - d, s1, hatch + 0.02f, rc + d, fc);
                glass(F.at(s0, hatch, rc), F.at(s1, hatch, rc), F.at(s1, top, rc), F.at(s0, top, rc), F.r);
                if (h0 - s0 > 0.12f) { flat(h0 - 0.022f, o.sill, rc - d, h0 + 0.022f, hatch, rc + d, fc); glass(F.at(s0, o.sill, rc), F.at(h0, o.sill, rc), F.at(h0, hatch, rc), F.at(s0, hatch, rc), F.r); }
                if (s1 - h1 > 0.12f) { flat(h1 - 0.022f, o.sill, rc - d, h1 + 0.022f, hatch, rc + d, fc); glass(F.at(h1, o.sill, rc), F.at(s1, o.sill, rc), F.at(s1, hatch, rc), F.at(h1, hatch, rc), F.r); }
                float ro = in > 0 ? r0 : r1, ri = in > 0 ? r1 : r0;
                flat(s0 - 0.06f, o.sill - 0.045f, ro - in * 0.30f, s1 + 0.06f, o.sill, ri + in * 0.20f, rgb(186, 190, 196));       // прилавок насквозь
                flat(s0 - 0.06f, o.sill - 0.30f, ro - in * 0.27f, s0 - 0.02f, o.sill - 0.045f, ro, rgb(70, 74, 80));              // кронштейны
                flat(s1 + 0.02f, o.sill - 0.30f, ro - in * 0.27f, s1 + 0.06f, o.sill - 0.045f, ro, rgb(70, 74, 80));
                flat(s0 - 0.12f, top + 0.05f, ro - in * 0.55f, s1 + 0.12f, top + 0.09f, ro, rgb(196, 62, 48));                     // козырёк
                flat(s0 - 0.12f, top - 0.03f, ro - in * 0.57f, s1 + 0.12f, top + 0.05f, ro - in * 0.55f, rgb(240, 236, 228));
            } else
            glass(F.at(s0, o.sill, rc), F.at(s1, o.sill, rc), F.at(s1, top, rc), F.at(s0, top, rc), F.r);
            if (w.ext && !o.serve) {                // подоконная доска
                float ra = in > 0 ? r1 : r0;
                flat(s0 - 0.03f, o.sill - 0.04f, ra - in * 0.02f, s1 + 0.03f, o.sill, ra + in * 0.14f, rgb(236, 236, 232));
            }
        } else {                        // дверь / вход: коробка и распахнутое полотно
            bool gl = (o.kind == 2) || w.ext;
            Color fc = gl ? rgb(52, 56, 62) : rgb(232, 228, 220);
            float b = 0.045f;
            flat(s0, 0, r0 - 0.012f, s0 + b, top, r1 + 0.012f, fc);
            flat(s1 - b, 0, r0 - 0.012f, s1, top, r1 + 0.012f, fc);
            flat(s0, top - b, r0 - 0.012f, s1, top, r1 + 0.012f, fc);
            float clear = o.w - 2 * b;
            if (gl) {
                if (o.w > 1.3f) { glassLeaf(s0 + b, 1, clear / 2 - 0.01f, top - b); glassLeaf(s1 - b, -1, clear / 2 - 0.01f, top - b); }
                else glassLeaf(s0 + b, 1, clear - 0.01f, top - b);
            } else {
                float rA = in > 0 ? r1 : r0, rB = rA + in * (clear - 0.01f);
                mb.set(0, M_INT_WOOD, rgb(250, 240, 225));
                mb.box(F, s0 + b, 0.012f, std::min(rA, rB), s0 + b + 0.04f, top - b - 0.01f, std::max(rA, rB), 1.2f, true);
                flat(s0 + b - 0.03f, 0.98f, rB - in * 0.14f, s0 + b + 0.07f, 1.02f, rB - in * 0.04f, rgb(190, 192, 196));
            }
        }
    }
    solid(cur, L + w.e1, 0, Hh);
    skin(0, L, Hh, Hh + PREMISE_LINTEL + 0.012f);       // перемычка над потолком до края выреза в фасаде
    if (w.outer && w.ext && (meshAwning || meshDeco)) {   // шаг 5.35: украшения фасада - маркизы над проёмами, цветы и фонари у дверей
        const float od = w.side > 0 ? -1.0f : 1.0f;      // наружу от стены (вдоль оси r)
        static const Color AWN[5] = {{0, 0, 0, 255}, {178, 40, 44, 255}, {34, 120, 70, 255}, {36, 78, 150, 255}, {196, 150, 40, 255}};
        for (const Opening& o : w.ops) {
            float top = std::min(o.sill + o.h + 0.10f, Hh - 0.36f);
            if (meshAwning > 0 && !o.serve) {
                float a0 = std::max(0.02f, o.pos - o.w / 2 - 0.22f), a1 = std::min(L - 0.02f, o.pos + o.w / 2 + 0.22f);
                int ns = std::max(1, (int)std::round((a1 - a0) / 0.32f));
                for (int k = 0; k < ns; k++) {
                    float b0 = a0 + (a1 - a0) * k / ns, b1 = a0 + (a1 - a0) * (k + 1) / ns;
                    Color c = (k % 2 == 1) ? rgb(244, 240, 230) : AWN[meshAwning];
                    mb.set(0, M_INT_FLAT, c);
                    Vector3 A = F.at(b0, top + 0.34f, od * 0.02f), B = F.at(b1, top + 0.34f, od * 0.02f), C = F.at(b1, top, od * 0.95f), D = F.at(b0, top, od * 0.95f);
                    Vector3 nu = Vector3Normalize({outN.x * 0.34f, 0.95f, outN.z * 0.34f});
                    mb.quad(A, B, C, D, {0, 0}, {1, 0}, {1, 1}, {0, 1}, nu);
                    mb.quad(A, B, C, D, {0, 0}, {1, 0}, {1, 1}, {0, 1}, Vector3Negate(nu));
                    Vector3 C2 = F.at(b1, top - 0.16f, od * 0.95f), D2 = F.at(b0, top - 0.16f, od * 0.95f);
                    mb.quad(D2, C2, C, D, {0, 0}, {1, 0}, {1, 1}, {0, 1}, outN);
                    mb.quad(D2, C2, C, D, {0, 0}, {1, 0}, {1, 1}, {0, 1}, Vector3Negate(outN));
                }
            }
            if (o.kind == 1) continue;
            for (float sg : {-1.0f, 1.0f}) {
                float sc = o.pos + sg * (o.w / 2 + 0.42f);
                if (sc < 0.3f || sc > L - 0.3f) continue;
                if (meshDeco & 1u) {                      // кадка с цветами
                    float ra = od * 0.14f, rb = od * 0.56f;
                    mb.set(0, M_INT_FLAT, rgb(120, 82, 56));
                    mb.box(F, sc - 0.24f, -FY, std::min(ra, rb), sc + 0.24f, 0.42f - FY, std::max(ra, rb), 1.0f, true);
                    mb.set(0, M_INT_FLAT, rgb(54, 128, 60));
                    mb.box(F, sc - 0.21f, 0.42f - FY, std::min(ra, rb) + 0.03f, sc + 0.21f, 0.66f - FY, std::max(ra, rb) - 0.03f, 1.0f, true);
                    static const Color FL[3] = {{236, 86, 110, 255}, {250, 214, 80, 255}, {244, 244, 250, 255}};
                    for (int q = 0; q < 5; q++) { float fs2 = sc - 0.16f + q * 0.08f, fr2 = od * (0.22f + (q * 37 % 5) * 0.06f);
                        mb.set(0, M_INT_FLAT, FL[q % 3]); mb.box(F, fs2 - 0.035f, 0.66f - FY, fr2 - 0.035f, fs2 + 0.035f, 0.73f - FY, fr2 + 0.035f, 1.0f, true); }
                }
                if (meshDeco & 2u) {                      // фонарь на стене
                    float sl = o.pos + sg * (o.w / 2 + 0.2f), ra = od * 0.02f, rb = od * 0.2f;
                    mb.set(0, M_INT_FLAT, rgb(40, 42, 46));
                    mb.box(F, sl - 0.03f, 2.02f, std::min(ra, rb), sl + 0.03f, 2.08f, std::max(ra, rb), 1.0f, true);
                    mb.box(F, sl - 0.09f, 2.08f, std::min(od * 0.09f, od * 0.27f), sl + 0.09f, 2.11f, std::max(od * 0.09f, od * 0.27f), 1.0f, true);
                    mb.box(F, sl - 0.09f, 2.33f, std::min(od * 0.09f, od * 0.27f), sl + 0.09f, 2.37f, std::max(od * 0.09f, od * 0.27f), 1.0f, true);
                    mb.set(0, M_INT_LIGHT, rgb(255, 236, 190));
                    mb.box(F, sl - 0.07f, 2.11f, std::min(od * 0.11f, od * 0.25f), sl + 0.07f, 2.33f, std::max(od * 0.11f, od * 0.25f), 1.0f, true);
                }
            }
        }
        // ---- шаг 5.59: подсветка витрин и праздничное оформление
        auto ob = [&](float s0, float y0, float ra, float s1, float y1, float rb) { mb.box(F, s0, y0, std::min(od * ra, od * rb), s1, y1, std::max(od * ra, od * rb), 1.0f, true); };
        if (meshDeco & 4u) {                      // светящийся контур вокруг каждой витрины и ряд ламп над ней
            for (const Opening& o : w.ops) {
                if (o.kind != 1 || o.serve) continue;
                const float a0 = o.pos - o.w / 2, a1 = o.pos + o.w / 2, y0 = o.sill, y1 = o.sill + o.h;
                mb.set(0, M_INT_FLAT, rgb(44, 46, 52));
                ob(a0 - 0.07f, y1 + 0.01f, 0.004f, a1 + 0.07f, y1 + 0.075f, 0.05f);
                ob(a0 - 0.07f, y0 - 0.01f, 0.004f, a0 - 0.01f, y1 + 0.01f, 0.05f);
                ob(a1 + 0.01f, y0 - 0.01f, 0.004f, a1 + 0.07f, y1 + 0.01f, 0.05f);
                mb.set(0, M_INT_LIGHT, rgb(255, 228, 170));
                ob(a0 - 0.055f, y1 + 0.022f, 0.05f, a1 + 0.055f, y1 + 0.062f, 0.062f);
                ob(a0 - 0.055f, y0, 0.05f, a0 - 0.022f, y1 + 0.02f, 0.062f);
                ob(a1 + 0.022f, y0, 0.05f, a1 + 0.055f, y1 + 0.02f, 0.062f);
                const int nl = std::max(1, (int)std::round(o.w / 0.8f));          // лампы-«гусаки» над витриной светят на стекло
                for (int k = 0; k < nl; k++) {
                    const float s = a0 + o.w * (k + 0.5f) / nl, ly = std::min(y1 + 0.34f, Hh - 0.06f);
                    mb.set(0, M_INT_FLAT, rgb(40, 42, 46));
                    ob(s - 0.015f, ly - 0.015f, 0.0f, s + 0.015f, ly + 0.015f, 0.30f);
                    ob(s - 0.06f, ly - 0.07f, 0.24f, s + 0.06f, ly - 0.015f, 0.36f);
                    mb.set(0, M_INT_LIGHT, rgb(255, 240, 200));
                    ob(s - 0.045f, ly - 0.085f, 0.255f, s + 0.045f, ly - 0.07f, 0.345f);
                }
            }
        }
        if (meshDeco & 24u) {                     // гирлянда вдоль всего фасада: в Новый год - цветные лампочки, к 8 Марта - цветы
            const bool ny = (meshDeco & 8u) != 0;
            const float gy = std::min(Hh - 0.10f, 2.92f);
            const int spans = std::max(1, (int)std::round(L / 1.5f));
            static const Color BULB[5] = {{255, 70, 60, 255}, {255, 214, 70, 255}, {80, 220, 110, 255}, {90, 150, 255, 255}, {250, 120, 220, 255}};
            static const Color PETAL[4] = {{244, 110, 150, 255}, {250, 246, 250, 255}, {250, 208, 90, 255}, {214, 120, 220, 255}};
            for (int sp = 0; sp < spans; sp++) {
                const float s0 = 0.06f + (L - 0.12f) * sp / spans, s1 = 0.06f + (L - 0.12f) * (sp + 1) / spans;
                const int nb = std::max(3, (int)std::round((s1 - s0) / (ny ? 0.17f : 0.24f)));
                mb.set(0, M_INT_FLAT, rgb(40, 44, 48));
                ob(s0 - 0.02f, gy - 0.02f, 0.0f, s0 + 0.02f, gy + 0.02f, 0.06f);          // крючок
                for (int k = 0; k < nb; k++) {
                    const float t0 = (float)k / nb, t1 = (float)(k + 1) / nb, tm = (t0 + t1) * 0.5f;
                    const float ya = gy - 0.26f * std::sin(PI * t0), yb = gy - 0.26f * std::sin(PI * t1), ym = gy - 0.26f * std::sin(PI * tm);
                    const float sa = s0 + (s1 - s0) * t0, sb = s0 + (s1 - s0) * t1, sm = (sa + sb) * 0.5f;
                    mb.set(0, M_INT_FLAT, ny ? rgb(30, 60, 34) : rgb(60, 130, 60));
                    ob(sa, std::min(ya, yb) - 0.012f, 0.03f, sb, std::max(ya, yb) + 0.012f, 0.05f);        // провод (или зелёная лента)
                    if (ny) { mb.set(0, M_INT_LIGHT, BULB[(sp * 3 + k) % 5]); ob(sm - 0.032f, ym - 0.085f, 0.022f, sm + 0.032f, ym - 0.015f, 0.082f); }
                    else {
                        mb.set(0, M_INT_FLAT, PETAL[(sp + k) % 4]); ob(sm - 0.07f, ym - 0.07f, 0.03f, sm + 0.07f, ym + 0.07f, 0.075f);
                        mb.set(0, M_INT_FLAT, rgb(250, 200, 60)); ob(sm - 0.025f, ym - 0.025f, 0.075f, sm + 0.025f, ym + 0.025f, 0.09f);
                    }
                }
            }
            for (const Opening& o : w.ops) {
                if (o.kind == 1) {                // на стёклах: снежинки или сердечки-наклейки по углам
                    for (int q = 0; q < 4; q++) {
                        const float s = o.pos + ((q & 1) ? 1.0f : -1.0f) * (o.w / 2 - 0.26f), y = (q & 2) ? o.sill + o.h - 0.26f : o.sill + 0.26f;
                        if (o.w < 0.9f && (q & 1)) continue;
                        if (ny) { mb.set(0, M_INT_FLAT, rgb(250, 252, 255)); ob(s - 0.13f, y - 0.018f, 0.012f, s + 0.13f, y + 0.018f, 0.02f); ob(s - 0.018f, y - 0.13f, 0.012f, s + 0.018f, y + 0.13f, 0.02f);
                                  ob(s - 0.07f, y - 0.07f, 0.012f, s + 0.07f, y + 0.07f, 0.018f); }
                        else { mb.set(0, M_INT_FLAT, PETAL[q % 4]); ob(s - 0.10f, y - 0.04f, 0.012f, s + 0.10f, y + 0.07f, 0.02f); ob(s - 0.06f, y - 0.10f, 0.012f, s + 0.06f, y - 0.04f, 0.02f); }
                    }
                    continue;
                }
                // у двери: ёлка с шарами и звездой или большая цифра 8 с тюльпанами
                float sg = o.pos + o.w / 2 + 1.25f < L - 0.4f ? 1.0f : -1.0f;
                float sc = o.pos + sg * (o.w / 2 + 1.05f);
                if (sc < 0.45f || sc > L - 0.45f) { sg = -sg; sc = o.pos + sg * (o.w / 2 + 1.05f); }
                if (sc < 0.45f || sc > L - 0.45f) continue;
                const float rr = od * 1.0f, g0 = -FY;
                if (ny) {
                    mb.set(0, M_INT_FLAT, rgb(150, 60, 50));
                    mb.cyl(F, sc, rr, g0, g0 + 0.26f, 0.17f, 0.21f, 10);
                    mb.set(0, M_INT_FLAT, rgb(92, 62, 40));
                    mb.cyl(F, sc, rr, g0 + 0.26f, g0 + 0.50f, 0.045f, 0.045f, 6);
                    for (int tier = 0; tier < 4; tier++) {
                        const float y0 = g0 + 0.42f + tier * 0.36f, rad = 0.50f - tier * 0.105f;
                        mb.set(0, M_INT_FLAT, tier % 2 ? rgb(34, 104, 54) : rgb(26, 90, 46));
                        mb.cyl(F, sc, rr, y0, y0 + 0.52f, rad, 0.04f, 12);
                        for (int q = 0; q < 6; q++) {     // шары по краю яруса
                            const float a = q * (2 * PI / 6) + tier * 0.5f, bs = sc + std::cos(a) * rad * 0.86f, br = rr + std::sin(a) * rad * 0.86f;
                            mb.set(0, M_INT_LIGHT, BULB[(q + tier) % 5]);
                            mb.box(F, bs - 0.035f, y0 + 0.02f, br - 0.035f, bs + 0.035f, y0 + 0.09f, br + 0.035f, 1.0f, true);
                        }
                    }
                    mb.set(0, M_INT_LIGHT, rgb(255, 226, 90));
                    mb.box(F, sc - 0.07f, g0 + 1.98f, rr - 0.025f, sc + 0.07f, g0 + 2.12f, rr + 0.025f, 1.0f, true);
                    mb.box(F, sc - 0.025f, g0 + 1.94f, rr - 0.07f, sc + 0.025f, g0 + 2.16f, rr + 0.07f, 1.0f, true);
                    mb.set(0, M_INT_FLAT, rgb(206, 40, 46));      // подарки под ёлкой
                    mb.box(F, sc + 0.30f, g0, rr - 0.16f, sc + 0.56f, g0 + 0.22f, rr + 0.10f, 1.0f, true);
                    mb.set(0, M_INT_FLAT, rgb(46, 110, 190));
                    mb.box(F, sc - 0.54f, g0, rr - 0.06f, sc - 0.32f, g0 + 0.17f, rr + 0.16f, 1.0f, true);
                    mb.set(0, M_INT_FLAT, rgb(250, 220, 90));
                    mb.box(F, sc + 0.41f, g0, rr - 0.165f, sc + 0.45f, g0 + 0.225f, rr + 0.105f, 1.0f, true);
                    mb.box(F, sc - 0.45f, g0, rr - 0.065f, sc - 0.41f, g0 + 0.175f, rr + 0.165f, 1.0f, true);
                } else {
                    const Color pk = rgb(236, 84, 130);
                    mb.set(0, M_INT_FLAT, rgb(250, 250, 252));
                    mb.box(F, sc - 0.34f, g0, rr - 0.20f, sc + 0.34f, g0 + 0.10f, rr + 0.20f, 1.0f, true);      // подставка
                    mb.set(0, M_INT_FLAT, pk);
                    auto ring = [&](float y0, float y1, float hw) {       // квадратное кольцо из четырёх брусков
                        const float t = 0.10f;
                        mb.box(F, sc - hw, y0, rr - 0.06f, sc + hw, y0 + t, rr + 0.06f, 1.0f, true);
                        mb.box(F, sc - hw, y1 - t, rr - 0.06f, sc + hw, y1, rr + 0.06f, 1.0f, true);
                        mb.box(F, sc - hw, y0 + t, rr - 0.06f, sc - hw + t, y1 - t, rr + 0.06f, 1.0f, true);
                        mb.box(F, sc + hw - t, y0 + t, rr - 0.06f, sc + hw, y1 - t, rr + 0.06f, 1.0f, true);
                    };
                    ring(g0 + 0.10f, g0 + 0.86f, 0.30f);
                    ring(g0 + 0.76f, g0 + 1.40f, 0.24f);
                    for (int q = 0; q < 7; q++) {                         // тюльпаны в ведёрках по бокам
                        const float side2 = q < 4 ? -1.0f : 1.0f, fs2 = sc + side2 * (0.50f + (q % 4) * 0.045f), fr2 = rr + ((q * 3) % 4 - 1.5f) * 0.05f;
                        mb.set(0, M_INT_FLAT, rgb(60, 140, 66)); mb.box(F, fs2 - 0.012f, g0 + 0.24f, fr2 - 0.012f, fs2 + 0.012f, g0 + 0.52f + (q % 3) * 0.04f, fr2 + 0.012f, 1.0f, true);
                        mb.set(0, M_INT_FLAT, PETAL[q % 4]); mb.box(F, fs2 - 0.04f, g0 + 0.52f + (q % 3) * 0.04f, fr2 - 0.04f, fs2 + 0.04f, g0 + 0.62f + (q % 3) * 0.04f, fr2 + 0.04f, 1.0f, true);
                    }
                    mb.set(0, M_INT_FLAT, rgb(196, 200, 206));
                    mb.cyl(F, sc - 0.56f, rr, g0, g0 + 0.26f, 0.10f, 0.13f, 10);
                    mb.cyl(F, sc + 0.56f, rr, g0, g0 + 0.26f, 0.10f, 0.13f, 10);
                }
            }
        }
    }
}

void Shop::rebuild() {
    if (cur >= 0) buildMesh(cur);
    buildCols();
    rebuildItemFx();
}

void Shop::buildMesh(int li) {
    const Premise& p = city->premises[li];
    Lot& lot = lots[li];
    rFree(lot.mesh);
    {   // наружная отделка: павильоны и киоски - светлые сэндвич-панели, первые этажи домов - тёмная облицовка
        const Building* b = (p.building >= 0 && p.building < (int)city->buildings.size()) ? &city->buildings[p.building] : nullptr;
        if (city->swPrem0 >= 0 && li >= city->swPrem0) { skinMat = M_PLASTER; skinTint = rgb(250, 244, 230); skinUv = 2.0f; }      // шаг 5.47: Швейцария - тёплая светлая штукатурка
        else if (city->islPrem0 >= 0 && li >= city->islPrem0) { skinMat = M_ISL_WALL; skinTint = rgb(255, 252, 244); skinUv = 3.0f; }      // остров: белая штукатурка
        else if (b && b->kind == 8) { skinMat = M_METAL_GRAY; skinTint = rgb(232, 235, 238); skinUv = 2.5f; }
        else if (p.type == "unit") { skinMat = M_PLASTER_GREY; skinTint = rgb(150, 146, 140); skinUv = 3.0f; }
        else { skinMat = M_CONCRETE; skinTint = rgb(196, 192, 186); skinUv = 3.0f; }
        static const Color FACC[7] = {{0, 0, 0, 255}, {236, 228, 210, 255}, {214, 150, 120, 255}, {150, 178, 150, 255}, {140, 166, 200, 255}, {232, 200, 110, 255}, {86, 88, 96, 255}};
        if (lot.facColor > 0 && lot.facColor < 7) skinTint = FACC[lot.facColor];        // шаг 5.35: свой цвет облицовки
        meshAwning = lot.awning; meshDeco = lot.deco;
    }
    MeshBuilder mb;
    mb.init(city->minx, city->minz, city->maxx, city->maxz, 4000.0f);
    float H = p.ceil;
    std::vector<V2> v;
    std::vector<unsigned> idx;
    triangulateRing(p.pts, v, idx);
    int floorMat = p.type == "kiosk" ? M_INT_CONCRETE : (p.type == "unit" ? M_INT_WOOD : M_INT_FLOOR);
    float fs = floorMat == M_INT_FLOOR ? 2.4f : 2.0f;
    if (lot.floorKind >= 0 && lot.floorKind < 8) { floorMat = FLOORS[lot.floorKind].mat; fs = FLOORS[lot.floorKind].scale; }
    meshBase = lot.base;
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        V2 a = v[idx[i]], b = v[idx[i + 1]], c = v[idx[i + 2]];
        P2 la = toL(a.x, a.z), lb = toL(b.x, b.z), lc = toL(c.x, c.z);
        mb.set(0, floorMat);
        mb.tri({a.x, FY, a.z}, {b.x, FY, b.z}, {c.x, FY, c.z}, {la.x / fs, la.y / fs}, {lb.x / fs, lb.y / fs}, {lc.x / fs, lc.y / fs}, UPV);
        mb.set(1, M_INT_CEIL);
        mb.tri({a.x, H, a.z}, {b.x, H, b.z}, {c.x, H, c.z}, {la.x / 2.4f, la.y / 2.4f}, {lb.x / 2.4f, lb.y / 2.4f}, {lc.x / 2.4f, lc.y / 2.4f}, {0, -1, 0});
    }
    // потолочные светильники по сетке
    {
        float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
        for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
        float step = 2.4f, half = p.type == "kiosk" ? 0.22f : 0.3f;
        int nx = std::max(1, (int)std::lround((maxx - minx) / step)), ny = std::max(1, (int)std::lround((maxy - miny) / step));
        mb.set(1, M_INT_LIGHT, rgb(255, 252, 244));
        for (int ix = 0; ix < nx; ix++)
            for (int iy = 0; iy < ny; iy++) {
                P2 c = {minx + (maxx - minx) * (ix + 0.5f) / nx, miny + (maxy - miny) * (iy + 0.5f) / ny};
                bool ok = true;
                for (int k = 0; k < 4 && ok; k++) {
                    P2 q = {c.x + (k % 2 ? half : -half), c.y + (k / 2 ? half : -half)};
                    bool in = false;
                    size_t n = lp.size();
                    for (size_t i = 0, j = n - 1; i < n; j = i++)
                        if (((lp[i].y > q.y) != (lp[j].y > q.y)) && (q.x < (lp[j].x - lp[i].x) * (q.y - lp[i].y) / (lp[j].y - lp[i].y) + lp[i].x)) in = !in;
                    ok = in;
                }
                if (!ok) continue;
                V2 q0 = toW({c.x - half, c.y - half}), q1 = toW({c.x + half, c.y - half}), q2 = toW({c.x + half, c.y + half}), q3 = toW({c.x - half, c.y + half});
                float y = H - 0.012f;
                mb.quad({q0.x, y, q0.z}, {q1.x, y, q1.z}, {q2.x, y, q2.z}, {q3.x, y, q3.z}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, -1, 0});
            }
    }
    {   // шаг 5.6: окно выдачи киоска рисуется по-своему
        ServeWin sw;
        serveWindow(li, sw);
        for (size_t wi = 0; wi < lot.walls.size(); wi++)
            for (size_t oi = 0; oi < lot.walls[wi].ops.size(); oi++)
                lot.walls[wi].ops[oi].serve = sw.ok && (int)wi == sw.wall && (int)oi == sw.op;
    }
    for (const Wall& w : lot.walls) meshWall(mb, w, H);
    rUpload(mb, lot.mesh);
}

void Shop::buildCols() {
    cols.clear();
    if (cur < 0) return;
    for (const Wall& w : lots[cur].walls) {
        // столкновения: сплошные участки на уровне человека (двери - проход)
        float L = w.len();
        if (L < 0.02f) continue;
        Collider c;
        c.a = {w.ax, w.ay};
        c.d = {(w.bx - w.ax) / L, (w.by - w.ay) / L};
        c.n = {-c.d.y, c.d.x};
        c.half = w.thick / 2;
        c.rc = w.outer ? w.side * (w.thick / 2 + 0.01f) : 0.0f;
        float s = -w.e0;
        for (const Opening& o : w.ops) {
            if (o.kind == 1) continue;
            c.s0 = s; c.s1 = o.pos - o.w / 2 + 0.045f;
            if (c.s1 > c.s0) cols.push_back(c);
            s = o.pos + o.w / 2 - 0.045f;
        }
        c.s0 = s; c.s1 = L + w.e1;
        if (c.s1 > c.s0) cols.push_back(c);
    }
}

bool Shop::doorZone(P2 p) const {
    if (cur < 0) return false;
    for (const Wall& w : lots[cur].walls) {
        if (!w.outer || !w.ext) continue;
        float L = w.len();
        if (L < 0.02f) continue;
        P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L};
        float s = (p.x - w.ax) * d.x + (p.y - w.ay) * d.y, r = -(p.x - w.ax) * d.y + (p.y - w.ay) * d.x;
        if (std::fabs(r) > 0.8f) continue;
        for (const Opening& o : w.ops)
            if (o.kind != 1 && std::fabs(s - o.pos) < o.w / 2) return true;
    }
    return false;
}

void Shop::collectDyn(std::vector<const std::vector<DynChunk>*>& out, Vector3 cam) const {
    if (editor) { if (cur >= 0) { out.push_back(&itemFx); out.push_back(&lots[cur].mesh); } return; }
    if (cur >= 0) out.push_back(&itemFx);
    if (cur >= 0 && floorLot == cur && !floorFx.empty()) out.push_back(&floorFx);      // шаг 5.19: следы на полу
    for (size_t i = 0; i < lots.size(); i++) {
        const Lot& L = lots[i];
        if (L.mesh.empty()) continue;
        if ((int)i != cur && std::hypot(cam.x - L.c.x, cam.z - L.c.z) - L.rad > perf::T.lotFar) continue;
        out.push_back(&L.mesh);
    }
}

bool Shop::collide(P2 p, float rad) const {
    for (const Collider& c : cols) {
        float dx = p.x - c.a.x, dy = p.y - c.a.y;
        float s = dx * c.d.x + dy * c.d.y, r = dx * c.n.x + dy * c.n.y - c.rc;
        if (s > c.s0 - 0.10f && s < c.s1 + 0.10f && std::fabs(r) < c.half + rad) return true;
    }
    for (const Obb& b : itemCols) {      // стеллажи, прилавки и прочее крупное
        float dx = p.x - b.c.x, dy = p.y - b.c.y;
        float qu = std::fabs(dx * b.u.x + dy * b.u.y) - b.hu, qv = std::fabs(-dx * b.u.y + dy * b.u.x) - b.hv;
        if (qu < rad && qv < rad && (qu <= 0 || qv <= 0 || qu * qu + qv * qv < rad * rad)) return true;
    }
    return false;
}

// ------------------------------------------------------------------ прогулка: вход, выход, сделки
void Shop::teleportTo(int i, Vector3& player, float& yaw) const {
    const Premise& p = city->premises[i];
    float d = 3.1f;
    for (int k = 0; k < 8 && city->blocked(p.door.x + p.n.x * d, p.door.z + p.n.z * d, 0.4f); k++) d += 0.5f;
    player.x = p.door.x + p.n.x * d; player.z = p.door.z + p.n.z * d;
    yaw = std::atan2(-p.n.x, p.n.z);
}

void Shop::enter(int i, Vector3& player, float& yaw) {
    if (i < 0 || i >= (int)lots.size()) return;
    if (cur >= 0 && cur != i) simClear();
    cur = i;
    setCurrent(i);
    rebuild();
    const Premise& p = city->premises[i];
    const Wall& dw = lots[i].walls[p.doorEdge];
    float dpos = p.doorT * dw.len();
    for (const Opening& o : dw.ops)
        if (o.kind == 2) dpos = o.pos;
    V2 w = toW({dpos, 0.95f});
    player.x = w.x; player.z = w.z;
    yaw = std::atan2(-p.n.x, p.n.z);
    confirmT = 0;
    inside = true;
}

// какое помещение сейчас "активно": то, в котором стоит игрок, иначе ближайшее в нескольких метрах
void Shop::track(Vector3 player) {
    if (editor) return;
    int best = -1;
    float bd = 7.0f;
    for (size_t i = 0; i < lots.size(); i++) {
        const Lot& L = lots[i];
        if (std::hypot(player.x - L.c.x, player.z - L.c.z) - L.rad > bd) continue;
        float d = lotDist((int)i, player.x, player.z);
        if (d < bd) { bd = d; best = (int)i; }
    }
    // не дёргаемся между соседями. Шаг 5.47: на Рыночной площади в Швейцарии три помещения стоят в 4 м друг от друга - там прежнее
    // правило «держим старое, пока до него меньше 10 м» не давало войти в соседнее (его дверь оставалась стеной).
    // Для них переключаемся, как только другое помещение ближе на 1,5 м.
    if (cur >= 0 && best != cur && bd > 0.001f) {
        const float dc = lotDist(cur, player.x, player.z);
        const bool tight = city->swPrem0 >= 0 && best >= city->swPrem0 && cur >= city->swPrem0;
        if (tight ? dc < bd + 1.5f : dc < 10.0f) best = cur;
    }
    if (best != cur) {
        if (cur >= 0) {
            if (lots[cur].state == 0) simClear();        // свой магазин продолжает работать и без игрока (шаг 5.7)
            else save();
        }
        cur = best;
        if (cur >= 0) setCurrent(cur); else lp.clear();
        buildCols();
        rebuildItemFx();
        confirmT = 0;
    }
    inside = cur >= 0 && insidePoly(toL(player.x, player.z), 0.0f);
}

// шаг пешком. В помещение входят и выходят ногами: через дверной проём (телепорта нет)
void Shop::walkMove(Vector3& player, float nx, float nz) {
    auto blockedAt = [&](float x, float z) {
        if (truckBlocks(x, z, 0.3f)) return true;          // грузовик доставки у входа
        bool own = false;
        if (cur >= 0) {
            P2 q = toL(x, z);
            own = insidePoly(q, 0.0f) || doorZone(q);
            if (collide(q, 0.27f)) return true;
        }
        if (own) return false;
        return city->blocked(x, z, 0.4f) || city->propHit(x, z, 0.3f) || traffic::carHit(x, z, 0.3f);      // шаг 5.26: предметы и машины тоже твёрдые
    };
    float ax = nx, az = player.z, bx = player.x, bz = nz;       // запасные шаги: скольжение вдоль стены
    if (cur >= 0) {                                             // рядом с помещением скользим вдоль его стен, а не вдоль осей мира
        P2 o = toL(player.x, player.z), t = toL(nx, nz);
        V2 a = toW({t.x, o.y}), b = toW({o.x, t.y});
        ax = a.x; az = a.z; bx = b.x; bz = b.z;
    }
    if (!blockedAt(nx, nz)) { player.x = nx; player.z = nz; }
    else if (!blockedAt(ax, az)) { player.x = ax; player.z = az; }
    else if (!blockedAt(bx, bz)) { player.x = bx; player.z = bz; }
    else if (blockedAt(player.x, player.z)) { player.x = nx; player.z = nz; }      // застряли внутри препятствия - выпускаем
    track(player);
}

// шаг 5.22: автотест доступности. Для каждого помещения: (1) перед входом есть свободное место, (2) оттуда можно пешком
// пройти через дверь внутрь, (3) отдельно стоящий павильон или киоск не залез на чужое здание и не стоит на проезжей части.
int Shop::accessTest(bool verbose) {
    int bad = 0;
    const int saveCur = cur; const bool saveIn = inside;
    for (size_t i = 0; i < city->premises.size(); i++) {
        const Premise& p = city->premises[i];
        std::string why;
        Vector3 pl = {0, 1.7f, 0}; bool placed = false;
        for (float d : {5.0f, 4.0f, 3.0f, 2.2f, 1.6f}) {
            float x = p.door.x + p.n.x * d, z = p.door.z + p.n.z * d;
            if (city->blocked(x, z, 0.4f)) continue;
            pl.x = x; pl.z = z; placed = true; break;
        }
        if (!placed) {
            why = "перед входом нет свободного места";
            if (verbose)
                for (float d : {1.6f, 3.0f, 5.0f}) {
                    float x = p.door.x + p.n.x * d, z = p.door.z + p.n.z * d;
                    for (size_t j = 0; j < city->buildings.size(); j++) {
                        const Building& b = city->buildings[j];
                        if (x < b.minx - 0.4f || x > b.maxx + 0.4f || z < b.minz - 0.4f || z > b.maxz + 0.4f) continue;
                        bool hit = pointInPoly(b.poly, x, z);
                        for (int q = 0; q < 8 && !hit; q++) hit = pointInPoly(b.poly, x + std::cos(q * 0.785f) * 0.4f, z + std::sin(q * 0.785f) * 0.4f);
                        if (hit) printf("SHOPTEST   d=%.1f: здание %d (вид %d, этажей %d)%s\n", d, (int)j, b.kind, b.levels, (int)j == p.building ? " - своё" : "");
                    }
                    for (const City::Solid& q : city->solids) if (std::hypot(x - q.p.x, z - q.p.z) < q.r + 0.4f) printf("SHOPTEST   d=%.1f: препятствие r=%.2f в %.1f %.1f\n", d, q.r, q.p.x, q.p.z);
                }
        }
        else {
            track(pl);
            const float tx = p.door.x - p.n.x * 1.3f, tz = p.door.z - p.n.z * 1.3f;
            bool in = false;
            for (int st = 0; st < 500 && !in; st++) {
                float dx = tx - pl.x, dz = tz - pl.z, d = std::hypot(dx, dz);
                if (d < 0.12f) break;
                walkMove(pl, pl.x + dx / d * 0.06f, pl.z + dz / d * 0.06f);
                in = cur == (int)i && inside;
            }
            if (!in) { why = "через дверь не пройти"; printf("SHOPTEST   стоит в %.2f %.2f, цель %.2f %.2f, помещение %d, внутри %d\n", pl.x, pl.z, tx, tz, cur, inside ? 1 : 0); }
        }
        if (why.empty() && p.building >= 0 && (p.type == "kiosk" || p.type == "pavilion")) {
            const Building& own = city->buildings[p.building];
            std::vector<V2> probe = own.poly.rings[0];
            V2 c = {0, 0};
            for (V2 q : own.poly.rings[0]) { c.x += q.x; c.z += q.z; }
            c.x /= (float)own.poly.rings[0].size(); c.z /= (float)own.poly.rings[0].size();
            for (V2& q : probe) { q.x = c.x + (q.x - c.x) * 0.92f; q.z = c.z + (q.z - c.z) * 0.92f; }
            probe.push_back(c);
            for (V2 q : probe) {
                for (size_t j = 0; j < city->buildings.size() && why.empty(); j++) {
                    const Building& b = city->buildings[j];
                    if ((int)j == p.building || q.x < b.minx || q.x > b.maxx || q.z < b.minz || q.z > b.maxz) continue;
                    if (pointInPoly(b.poly, q.x, q.z)) why = "стоит внутри другого здания";
                }
                for (const Road& r : city->roads) {
                    if (r.cls > 4 || !why.empty()) continue;
                    for (size_t k = 0; k + 1 < r.pts.size(); k++)
                        if (distPointSeg(q.x, q.z, r.pts[k], r.pts[k + 1]) < r.w * 0.5f - 0.2f) { why = "стоит на проезжей части"; break; }
                }
            }
        }
        if (!why.empty()) {
            bad++;
            if (verbose) printf("SHOPTEST bad premise %d %s '%s' door %.1f %.1f: %s\n", (int)i, p.type.c_str(), p.title.c_str(), p.door.x, p.door.z, why.c_str());
        }
    }
    cur = saveCur; inside = saveIn;
    if (cur >= 0) setCurrent(cur);
    printf("SHOPTEST premises=%d bad=%d result=%s\n", (int)city->premises.size(), bad, bad == 0 ? "PASS" : "FAIL");
    {   // шаг 5.23: заборы частного сектора - сквозь забор не пройти, а в двух шагах от него свободно
        int through = 0, tight = 0;
        for (const City::WallSeg& w : city->walls) {
            float mx = (w.a.x + w.b.x) * 0.5f, mz = (w.a.z + w.b.z) * 0.5f, l = std::max(0.01f, std::hypot(w.b.x - w.a.x, w.b.z - w.a.z));
            float nx = (w.b.z - w.a.z) / l, nz = -(w.b.x - w.a.x) / l;
            if (!city->blocked(mx, mz, 0.4f)) through++;
            if (city->wallNear(mx + nx * 0.6f, mz + nz * 0.6f, 0.22f) && city->wallNear(mx - nx * 0.6f, mz - nz * 0.6f, 0.22f)) tight++;
        }
        printf("FENCETEST segments=%d passable=%d squeezed=%d result=%s\n", (int)city->walls.size(), through, tight, through == 0 && tight == 0 ? "PASS" : "FAIL");
    }
    return bad;
}

bool Shop::rent(int i) {
    if (i < 0) return false;
    const Premise& p = city->premises[i];
    Lot& lot = lots[i];
    if (lot.state == 1) { say("Это помещение уже арендовано вами"); return false; }
    if (lot.state == 2) { say("Это помещение уже ваше"); return false; }
    if (lot.peer) { say("Это помещение занято игроком " + lot.peerName); return false; }
    long long need = (long long)p.rent * 3;
    if (money < need) { say(TextFormat("Не хватает денег: нужно %s ₽ (первый месяц + залог за 2 месяца)", fmtMoney(need))); return false; }
    money -= need;
    initLot(i);
    lot.state = 1;
    ensureComputer(i);
    say(TextFormat("Арендовано! Списано %s ₽ (месяц + залог). Внутри уже стоит компьютер; F - редактор планировки", fmtMoney(need)), 5.0f);
    rebuildSigns();
    save();
    return true;
}

bool Shop::buy(int i) {
    if (i < 0) return false;
    const Premise& p = city->premises[i];
    Lot& lot = lots[i];
    if (lot.state == 2) { say("Это помещение уже ваше"); return false; }
    if (lot.peer) { say("Это помещение занято игроком " + lot.peerName); return false; }
    long long refund = lot.state == 1 ? (long long)p.rent * 2 : 0;
    if (money + refund < p.price) { say(TextFormat("Не хватает денег: нужно %s ₽", fmtMoney(p.price))); return false; }
    money += refund - p.price;
    initLot(i);
    lot.state = 2;
    ensureComputer(i);
    say(TextFormat("Куплено за %s ₽! Внутри стоит компьютер: заказ с него привезут сюда. Теперь можно менять и фасад", fmtMoney(p.price)), 6.0f);
    rebuildSigns();
    save();
    return true;
}

bool Shop::release(int i) {
    if (i < 0) return false;
    const Premise& p = city->premises[i];
    Lot& lot = lots[i];
    if (lot.state == 0) return false;
    if (confirmT <= 0) {
        confirmT = 4.0f;
        say(lot.state == 1 ? TextFormat("Расторгнуть аренду? Вернётся залог %s ₽. Нажмите X ещё раз", fmtMoney((long long)p.rent * 2))
                           : TextFormat("Продать помещение за %s ₽ (85%%)? Нажмите X ещё раз", fmtMoney((long long)(p.price * 0.85))), 4.0f);
        return false;
    }
    confirmT = 0;
    long long goods = 0;
    for (const PlacedItem& it : lot.items) goods += resale(it.def);
    // нераспакованные коробки, товар в кузове и ещё не приехавшие заказы возвращаются поставщику по тем же 70 %
    auto boxValue = [&](const Crate& c) { return defs[c.def].units > 0 ? (long long)((double)resale(c.def) * c.n / defs[c.def].units) : (long long)resale(c.def) * c.n; };
    for (const Crate& c : lot.crates) goods += boxValue(c);
    lot.crates.clear();
    for (size_t k = orders.size(); k-- > 0;)
        if (orders[k].lot == i) { for (const Crate& c : orders[k].boxes) goods += boxValue(c); orders.erase(orders.begin() + k); }
    if (truck.lot == i && (truck.state == 1 || truck.state == 2)) {
        for (const TBox& b : truck.load) goods += boxValue(b.c);
        truck.load.clear();
        if (truck.state == 1) { truck.state = 0; truck.lot = -1; }
    }
    if (shipLot == i) shipLot = -1;
    lot.items.clear();
    lot.open = false;
    if (cur == i) simClear();
    money += goods;
    std::string tail = goods > 0 ? TextFormat(". Оборудование распродано: +%s ₽", fmtMoney(goods)) : "";
    if (lot.state == 1) { money += (long long)p.rent * 2; say("Аренда расторгнута, залог возвращён" + tail, 5.0f); }
    else { money += (long long)(p.price * 0.85); say("Помещение продано" + tail, 5.0f); }
    lot.state = 0;
    if (cur == i) rebuildItemFx();
    rebuildSigns();
    save();
    return true;
}

void Shop::walkUpdate(Vector3& player, float& yaw, float dt, bool keys) {
    if (confirmT > 0) confirmT -= dt;
    nearIdx = -1;
    if (!inside) {
        float best = 2.7f;
        for (size_t i = 0; i < city->premises.size(); i++) {
            const Premise& p = city->premises[i];
            float d = std::hypot(player.x - (p.door.x + p.n.x * 0.9f), player.z - (p.door.z + p.n.z * 0.9f));
            if (d < best) { best = d; nearIdx = (int)i; }
        }
    }
    // компьютер управляющего рядом?
    nearPc = false;
    if (inside && lots[cur].state != 0) {
        int cd = defIndex("computer");
        for (const PlacedItem& it : lots[cur].items) {
            if (it.def != cd) continue;
            V2 w = toW({it.x, it.y});
            if (std::hypot(player.x - w.x, player.z - w.z) < 1.8f) nearPc = true;
        }
    }
    if (!keys) return;
    int idx = inside ? cur : nearIdx;
    (void)yaw;
    if (holding) return;                 // с коробкой в руках клавиши заняты распаковкой
    if (idx >= 0) {
        if (IsKeyPressed(KEY_R)) rent(idx);
        if (IsKeyPressed(KEY_B)) buy(idx);
        if (IsKeyPressed(KEY_X)) release(idx);
    }
    if (inside && IsKeyPressed(KEY_F)) openEditor(false);
    if (nearPc && aimKind == 0 && IsKeyPressed(KEY_E)) pc = 1;
    managerStep(GetFrameTime());
}

static bool button(Rectangle r, const char* label, bool pointerFree, Color base, float fs = 17) {
    Vector2 m = GetMousePosition();
    bool hot = pointerFree && CheckCollisionPointRec(m, r);
    ui::face(r, base, hot);
    uiTextC(label, r.x + r.width / 2, r.y + r.height / 2, fs, WHITE, true);
    if (!pointerFree) return false;
    if (plat::touch) return plat::pressedIn({r.x - 3, r.y - 7, r.width + 6, r.height + 14});    // пальцем попасть труднее - зона чуть шире
    return hot && plat::pressedIn(r);
}

void Shop::drawCard(int SW, int SH, bool pointerFree, Vector3& player, float& yaw) {
    int idx = inside ? cur : nearIdx;
    if (idx < 0) return;
    (void)player; (void)yaw;
    const Premise& p = city->premises[idx];
    const Lot& lot = lots[idx];
    // одна узкая строка у нижнего края: что за помещение и что с ним можно сделать. В своём магазине - только нужные кнопки
    const bool touch = plat::touch;
    const float bh = touch ? 34.0f : 26.0f, fs = 13;
    const Color cg = {46, 125, 70, 235}, cb = {40, 100, 170, 235}, co = {150, 96, 30, 235};
    struct Bt { const char* label; int act; Color c; };
    Bt bt[3]; int nb = 0;
    std::string info;
    if (lot.state == 0) {
        info = TextFormat("%s · %.0f м² · проходимость %d · аренда %s ₽/мес · цена %s ₽", p.title.c_str(), p.area, p.traffic, fmtMoney(p.rent), fmtMoney(p.price));
        bt[nb++] = {touch ? "Аренда" : "R · Аренда", 1, cb};
        bt[nb++] = {touch ? "Купить" : "B · Купить", 2, cb};
    } else if (inside) {
        if (nearPc) bt[nb++] = {touch ? "Компьютер" : "E · Компьютер", 3, co};
        if (touch) bt[nb++] = {"Редактор", 4, cg};
    } else return;
    if (!nb && info.empty()) return;
    float iw = info.empty() ? 0 : uiMeasure(info.c_str(), fs).x, bwSum = 0, bws[3];
    for (int k = 0; k < nb; k++) { bws[k] = uiMeasure(bt[k].label, fs, true).x + 22; bwSum += bws[k] + 6; }
    bool two = iw + bwSum + 28 > SW - 16;            // на узком экране - в две строки
    float w = two ? std::max(iw, bwSum) + 20 : iw + bwSum + (iw > 0 ? 22 : 8), h = two ? bh + 26 : bh + 8;
    if (w > SW - 16) w = SW - 16.0f;
    float x = (SW - w) / 2, y = SH - h - 8;
    Rectangle r = {x, y, w, h};
    if (iw > 0) ui::pill(r, {10, 14, 20, 150});
    uiRects.push_back(r);
    float bx = two ? x + (w - bwSum + 6) / 2 : x + (iw > 0 ? iw + 18 : 4), by = two ? y + 22 : y + 4;
    if (iw > 0) uiText(info.c_str(), x + 10, two ? y + 5 : y + (h - fs) / 2 - 1, fs, {235, 240, 246, 255});
    for (int k = 0; k < nb; k++) {
        bool hit = button({bx, by, bws[k], bh}, bt[k].label, pointerFree, bt[k].c, fs);
        bx += bws[k] + 6;
        if (!hit) continue;
        if (bt[k].act == 1) rent(idx);
        else if (bt[k].act == 2) buy(idx);
        else if (bt[k].act == 3) { pc = 1; return; }
        else if (bt[k].act == 4) { openEditor(false); return; }
    }
}

void Shop::drawToast(int SW, int SH, float dt) {
    if (toastT <= 0) return;
    toastT -= dt;
    const float fs = 14;
    Vector2 m = uiMeasure(toast.c_str(), fs, true);
    float a = std::clamp(toastT / 0.4f, 0.0f, 1.0f);
    float x = (SW - m.x) / 2, y = editor ? 64.0f : SH - 84.0f;
    DrawRectangleRounded({x - 12, y - 6, m.x + 24, m.y + 12}, 0.45f, 6, Fade({20, 24, 32, 255}, 0.8f * a));
    uiText(toast.c_str(), x, y, fs, Fade({255, 236, 170, 255}, a), true);
}

// ------------------------------------------------------------------ редактор
void Shop::pushUndo() {
    undo.push_back({lots[cur].walls, lots[cur].items, lots[cur].nextId, money, lots[cur].crates});
    if (undo.size() > 100) undo.erase(undo.begin());
}

void Shop::doUndo() {
    if (undo.empty()) { say("Отменять нечего"); return; }
    lots[cur].walls = undo.back().walls;
    lots[cur].items = undo.back().items;
    lots[cur].nextId = undo.back().nextId;
    lots[cur].crates = undo.back().crates;
    money = undo.back().money;
    selId = 0; hoverId = 0; idrag = false; ipress = false; ghost.on = false;
    undo.pop_back();
    rebuild();
}

void Shop::openEditor(bool as3d) {
    if (cur < 0 || !inside) return;
    if (lots[cur].state == 0) { say("Сначала арендуйте (R) или купите (B) помещение - чужое перестраивать нельзя"); return; }
    if (lots[cur].job) { say("Идёт стройка по проекту: редактор откроется, когда грузчики закончат", 5.0f); return; }
    simClear();                          // на время перестановки покупателей нет
    editor = true; view3d = as3d;
    dragging = false; panning = false;
    pick = -1; selId = 0; hoverId = 0; idrag = false; ipress = false; ghost.on = false;
    undo.clear();
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
    camX = (minx + maxx) / 2; camY = (miny + maxy) / 2;
    float ext = std::max(maxx - minx, (maxy - miny) * 1.5f);
    zoom = std::max(2.5f, ext * 0.5f + 1.2f);
    orbDist = std::max(7.0f, ext * 1.35f + 4.0f);
    orbYaw = 0.55f; orbPitch = 0.72f;
}

void Shop::closeEditor(Vector3& player, float& yaw) {
    if (!editor) return;
    if (planMode) planClose();           // чертёж убирается в проект, на место возвращаются настоящие предметы
    editor = false;
    dragging = false;
    pick = -1; selId = 0; hoverId = 0; idrag = false; ipress = false; ghost.on = false;
    save();
    // игрок мог оказаться в новой стене - ставим его у входа
    P2 o = toL(player.x, player.z);
    if (collide(o, 0.27f) || !insidePoly(o, 0.0f)) {
        int keep = cur;
        enter(keep, player, yaw);
    }
}

ViewParams Shop::editorView(float aspect) {
    ViewParams vp;
    vp.fog = false; vp.shadows = false;
    V2 c = toW({camX, camY});
    if (!view3d) {
        Vector3 eye = {c.x, 40, c.z};          // ближе 45 м: дальше мелкие предметы (товар, коробки) не рисуются
        vp.view = MatrixLookAt(eye, {c.x, 0, c.z}, {fr.ey.x, 0, fr.ey.z});
        vp.proj = MatrixOrtho(-zoom * aspect, zoom * aspect, -zoom, zoom, 1, 200);
        vp.camPos = eye;
    } else {
        P2 hd = {std::sin(orbYaw), -std::cos(orbYaw)};
        Vector3 d = {fr.ex.x * hd.x + fr.ey.x * hd.y, 0, fr.ex.z * hd.x + fr.ey.z * hd.y};
        float cp = std::cos(orbPitch), sp = std::sin(orbPitch);
        Vector3 target = {c.x, 0.9f, c.z};
        Vector3 eye = {target.x + d.x * cp * orbDist, target.y + sp * orbDist, target.z + d.z * cp * orbDist};
        vp.view = MatrixLookAt(eye, target, {0, 1, 0});
        vp.proj = MatrixPerspective(42 * DEG2RAD, aspect, 0.2, 600.0);
        vp.camPos = eye;
    }
    vp.shadowFocus = {c.x, 0, c.z};
    edVP = MatrixMultiply(vp.view, vp.proj);
    edInv = MatrixInvert(edVP);
    return vp;
}

static Vector4 xform(const Matrix& m, float x, float y, float z, float w) {
    return {m.m0 * x + m.m4 * y + m.m8 * z + m.m12 * w, m.m1 * x + m.m5 * y + m.m9 * z + m.m13 * w,
            m.m2 * x + m.m6 * y + m.m10 * z + m.m14 * w, m.m3 * x + m.m7 * y + m.m11 * z + m.m15 * w};
}

bool Shop::mouseFloor(Vector2 m, P2& out) const {
    float nx = 2.0f * m.x / edSW - 1.0f, ny = 1.0f - 2.0f * m.y / edSH;
    Vector4 a = xform(edInv, nx, ny, -1, 1), b = xform(edInv, nx, ny, 1, 1);
    if (std::fabs(a.w) < 1e-9f || std::fabs(b.w) < 1e-9f) return false;
    Vector3 p0 = {a.x / a.w, a.y / a.w, a.z / a.w}, p1 = {b.x / b.w, b.y / b.w, b.z / b.w};
    float dy = p1.y - p0.y;
    if (std::fabs(dy) < 1e-6f) return false;
    float t = (FY - p0.y) / dy;
    if (t < 0) return false;
    out = toL(p0.x + (p1.x - p0.x) * t, p0.z + (p1.z - p0.z) * t);
    return true;
}

Vector2 Shop::project(P2 p, float y) const {
    V2 w = toW(p);
    Vector4 c = xform(edVP, w.x, y, w.z, 1);
    if (c.w < 1e-4f) return {-9999, -9999};
    return {(c.x / c.w * 0.5f + 0.5f) * edSW, (1.0f - (c.y / c.w * 0.5f + 0.5f)) * edSH};
}

P2 Shop::snap(P2 p, bool grid) const {
    const Lot& lot = lots[cur];
    // к концам уже стоящих перегородок
    for (const Wall& w : lot.walls) {
        if (w.outer) continue;
        if (std::hypot(p.x - w.ax, p.y - w.ay) < 0.22f) return {w.ax, w.ay};
        if (std::hypot(p.x - w.bx, p.y - w.by) < 0.22f) return {w.bx, w.by};
    }
    if (grid) { p.x = std::round(p.x * 10) / 10; p.y = std::round(p.y * 10) / 10; }
    // к наружной стене: перегородка должна примыкать вплотную
    for (const Wall& w : lot.walls) {
        if (!w.outer) continue;
        float t;
        float d = segDist(p, {w.ax, w.ay}, {w.bx, w.by}, &t);
        if (d < 0.32f) return {w.ax + (w.bx - w.ax) * t, w.ay + (w.by - w.ay) * t};
    }
    return p;
}

bool Shop::validateWall(P2 a, P2 b, std::string& why) const {
    float len = std::hypot(b.x - a.x, b.y - a.y);
    if (len < 0.4f) { why = "Слишком короткая стена"; return false; }
    int n = std::max(2, (int)(len / 0.1f));
    for (int i = 0; i <= n; i++) {
        P2 q = {a.x + (b.x - a.x) * i / n, a.y + (b.y - a.y) * i / n};
        if (!insidePoly(q, 0.06f)) { why = "Стена выходит за пределы помещения"; return false; }
    }
    const Lot& lot = lots[cur];
    for (const Wall& w : lot.walls) {
        if (!w.outer) continue;
        float L = w.len();
        if (L < 0.01f) continue;
        P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L}, nl = {-d.y * w.side, d.x * w.side};
        for (const Opening& o : w.ops) {
            if (o.kind == 1) continue;
            P2 c = {w.ax + d.x * o.pos + nl.x * 0.7f, w.ay + d.y * o.pos + nl.y * 0.7f};
            if (segDist(c, a, b) < 0.55f) { why = "Стена перекрывает вход"; return false; }
        }
    }
    for (const Wall& w : lot.walls) {
        if (w.outer) continue;
        if ((std::hypot(a.x - w.ax, a.y - w.ay) < 0.05f && std::hypot(b.x - w.bx, b.y - w.by) < 0.05f) ||
            (std::hypot(a.x - w.bx, a.y - w.by) < 0.05f && std::hypot(b.x - w.ax, b.y - w.ay) < 0.05f)) { why = "Здесь уже есть стена"; return false; }
    }
    if (money < wallCost(len)) { why = "Не хватает денег"; return false; }
    {   // стена не должна проходить сквозь расставленные предметы
        P2 d = {(b.x - a.x) / len, (b.y - a.y) / len};
        Obb wb{{(a.x + b.x) / 2, (a.y + b.y) / 2}, d, len / 2, 0.06f, 0, 99};
        for (const PlacedItem& it : lot.items) {
            if (it.host) continue;
            Obb o = obbOf(it);
            P2 ax[2] = {wb.u, o.u};
            bool sep = false;
            for (int k = 0; k < 2 && !sep; k++)
                for (int q = 0; q < 2 && !sep; q++) {
                    P2 n = q ? P2{-ax[k].y, ax[k].x} : ax[k];
                    auto rad = [&](const Obb& B) { return B.hu * std::fabs(B.u.x * n.x + B.u.y * n.y) + B.hv * std::fabs(-B.u.y * n.x + B.u.x * n.y); };
                    float dist = std::fabs((o.c.x - wb.c.x) * n.x + (o.c.y - wb.c.y) * n.y);
                    if (dist > rad(wb) + rad(o) - 0.004f) sep = true;
                }
            if (!sep) { why = "Мешает предмет: " + defs[it.def].name; return false; }
        }
    }
    return true;
}

int Shop::nearestWall(P2 c, float maxd, float& pos, float& dist) const {
    const Lot& lot = lots[cur];
    int best = -1;
    dist = maxd;
    for (size_t i = 0; i < lot.walls.size(); i++) {
        const Wall& w = lot.walls[i];
        float L = w.len();
        if (L < 0.01f) continue;
        P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L};
        float off = w.outer ? w.side * w.thick / 2 : 0.0f;
        P2 a = {w.ax - d.y * off, w.ay + d.x * off}, b = {w.bx - d.y * off, w.by + d.x * off};
        float t;
        float dd = segDist(c, a, b, &t);
        if (dd < dist) { dist = dd; best = (int)i; pos = t * L; }
    }
    return best;
}

void Shop::hoverOpening(P2 c) {
    Lot& lot = lots[cur];
    const Premise& p = city->premises[cur];
    float pos, dist;
    hOp = -1; hOk = false; hWhy.clear();
    hWall = nearestWall(c, 0.6f, pos, dist);
    if (hWall < 0) return;
    Wall& w = lot.walls[hWall];
    float L = w.len();
    if (tool == 3) {                    // снос
        for (size_t k = 0; k < w.ops.size(); k++)
            if (std::fabs(pos - w.ops[k].pos) < w.ops[k].w / 2) hOp = (int)k;
        if (hOp >= 0) {
            const Opening& o = w.ops[hOp];
            hPos = o.pos;
            if (o.kind == 2) hWhy = "Главный вход убрать нельзя";
            else if (w.outer && lot.state != 2) hWhy = "Фасад можно менять только в купленном помещении";
            else if (money < FILL_COST) hWhy = "Не хватает денег";
            else hOk = true;
        } else {
            hPos = L / 2;
            if (w.outer) hWhy = "Наружные стены здания сносить нельзя";
            else if (money < demolishCost(L)) hWhy = "Не хватает денег";
            else hOk = true;
        }
        return;
    }
    bool door = tool == 1;
    float width = door ? doorW : winW;
    hPos = std::round(pos * 20) / 20;
    if (L < width + 0.3f) { hWhy = "Стена слишком короткая для такого проёма"; hPos = L / 2; return; }
    hPos = std::clamp(hPos, width / 2 + 0.15f, L - width / 2 - 0.15f);
    if (w.outer && !w.ext) { hWhy = "За этой стеной соседнее помещение"; return; }
    for (const Opening& o : w.ops)
        if (std::fabs(hPos - o.pos) < (width + o.w) / 2 + 0.12f) { hWhy = "Мешает соседний проём"; return; }
    int cost = door ? doorCost(w.ext) : windowCost(width, w.ext);
    if (money < cost) { hWhy = "Не хватает денег"; return; }
    (void)p;
    hOk = true;
}

bool Shop::placeOpening() {
    if (hWall < 0 || !hOk) return false;
    Lot& lot = lots[cur];
    const Premise& p = city->premises[cur];
    Wall& w = lot.walls[hWall];
    float Hh = p.ceil - FY;
    pushUndo();
    Opening o;
    o.pos = hPos;
    if (tool == 1) {
        o.kind = 0; o.w = doorW; o.sill = 0; o.h = std::min(2.05f, Hh - 0.2f);
        money -= doorCost(w.ext);
    } else {
        o.kind = 1; o.w = winW;
        if (w.ext) { o.sill = p.type == "kiosk" ? 0.9f : 0.35f; o.h = std::min(Hh - 0.3f, 2.5f) - o.sill; }
        else { o.sill = 0.9f; o.h = std::min(1.25f, Hh - 1.2f); }
        money -= windowCost(winW, w.ext);
    }
    w.ops.push_back(o);
    prepareWalls(lot.walls);
    std::string bad;
    if (firstBadItem(&bad) >= 0) {        // проём пришёлся на предмет (телевизор на стене, стеллаж у двери)
        doUndo();
        say("Сначала уберите предмет: " + bad);
        return false;
    }
    rebuild();
    return true;
}

void Shop::removeHover() {
    if (hWall < 0 || !hOk) return;
    Lot& lot = lots[cur];
    pushUndo();
    Wall& w = lot.walls[hWall];
    if (hOp >= 0) { w.ops.erase(w.ops.begin() + hOp); money -= FILL_COST; }
    else { money -= demolishCost(w.len()); lot.walls.erase(lot.walls.begin() + hWall); }
    hWall = -1; hOp = -1;
    prepareWalls(lot.walls);
    // то, что висело на снесённой стене, возвращается за полную цену
    long long back = 0;
    for (size_t k = lot.items.size(); k-- > 0;) {
        const PlacedItem& it = lot.items[k];
        if (defs[it.def].kind == 2 && wallBehind(it) < 0) { back += defs[it.def].price; lot.items.erase(lot.items.begin() + k); }
    }
    if (back > 0) { money += back; say(TextFormat("Предметы со снесённой стены возвращены: +%s ₽", fmtMoney(back))); }
    rebuild();
}

namespace {
struct Btn { Rectangle r; int id; const char* label; };
}

static const float TOOLS_Y = 184;

static bool gPlanEd = false;             // редактор открыт как чертёж проекта: только предметы, без вкладок
static std::vector<Btn> editorButtons(int SW, int SH, bool view3d, int emode) {
    std::vector<Btn> b;
    float x = 14, y = TOOLS_Y, w = PANEL_W - 28, h = 40;
    if (!gPlanEd) {
    b.push_back({{x, TAB_Y, w / 4 - 3, 34}, 20, "Стены"});
    b.push_back({{x + w / 4, TAB_Y, w / 4 + 6, 34}, 21, "Предметы"});
    b.push_back({{x + 2 * w / 4 + 9, TAB_Y, w / 4 - 3, 34}, 22, "Отделка"});
    b.push_back({{x + 3 * w / 4 + 9, TAB_Y, w / 4 - 9, 34}, 23, "Фасад"});
    }
    if (emode == 0) {
        const char* names[4] = {"1 · Стена", "2 · Дверь", "3 · Окно", "4 · Снос"};
        for (int i = 0; i < 4; i++) b.push_back({{x, y + i * (h + 6), w, h}, i, names[i]});
        float y2 = y + 4 * (h + 6) + 34;
        b.push_back({{x, y2, 44, 34}, 13, "-"});
        b.push_back({{x + w - 44, y2, 44, 34}, 14, "+"});
    }
    float tx = SW - 14.0f;
    const float dw = gPlanEd ? 210.0f : 130.0f;
    b.push_back({{tx - dw, 14, dw, 40}, 12, gPlanEd ? "Сохранить чертёж" : "Готово"});
    b.push_back({{tx - dw - 10 - 150, 14, 150, 40}, 11, "Отменить"});
    b.push_back({{tx - dw - 10 - 150 - 10 - 110, 14, 110, 40}, 10, view3d ? "Вид: 3D" : "Вид: 2D"});
    b.push_back({{tx - 44, SH - 60.0f, 44, 44}, 16, "+"});
    b.push_back({{tx - 44 - 8 - 44, SH - 60.0f, 44, 44}, 15, "-"});
    if (plat::touch) b.push_back({{tx - 44 - 8 - 44 - 8 - 110, SH - 60.0f, 110, 44}, 17, "Сдвиг"});
    return b;
}

void Shop::editorUpdate(float dt, int SW, int SH, Vector3& player, float& yaw) {
    if (cur < 0) { editor = false; return; }
    edSW = SW; edSH = SH;
    Lot& lot = lots[cur];
    Vector2 m = plat::pos();        // мышь или палец
    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);

    if (nameEdit) {                         // шаг 5.35: ввод названия магазина - клавиши идут только в строку
        facadeUpdate(m, true, plat::pressed(), SW, SH);
        return;
    }
    auto setMode = [&](int md) {
        if (md == emode) return;
        emode = md;
        dragging = false; pick = -1; selId = 0; hoverId = 0; idrag = false; ipress = false; ghost.on = false;
    };
    gPlanEd = planMode;
    if (planMode) emode = 1;
    if (!planMode) {
    if (IsKeyPressed(KEY_ONE)) { setMode(0); tool = 0; }
    if (IsKeyPressed(KEY_TWO)) { setMode(0); tool = 1; }
    if (IsKeyPressed(KEY_THREE)) { setMode(0); tool = 2; }
    if (IsKeyPressed(KEY_FOUR)) { setMode(0); tool = 3; }
    if (IsKeyPressed(KEY_FIVE)) setMode(1);
    }
    if (IsKeyPressed(KEY_TAB)) view3d = !view3d;
    if (ctrl && IsKeyPressed(KEY_Z)) doUndo();
    auto adjust = [&](float d) {
        if (tool == 1) doorW = std::clamp(std::round((doorW + d) * 10) / 10, 0.7f, 1.6f);
        else winW = std::clamp(std::round((winW + d) * 10) / 10, 0.6f, 4.0f);
    };
    if (emode == 0 && (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_LEFT_BRACKET))) adjust(-0.1f);
    if (emode == 0 && (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_RIGHT_BRACKET))) adjust(0.1f);
    if (plat::back()) {             // Esc или системная кнопка "назад"
        if (dragging) dragging = false;
        else if (emode == 1 && (pick >= 0 || idrag || selId)) { pick = -1; idrag = false; ipress = false; selId = 0; ghost.on = false; }
        else { closeEditor(player, yaw); return; }
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_F)) { closeEditor(player, yaw); return; }

    // кнопки
    bool overUI = m.x < PANEL_W;
    bool clicked = plat::pressed();
    static bool pressOnFloor = false;       // нажатие началось на плане, а не на кнопке
    for (const Btn& b : editorButtons(SW, SH, view3d, emode)) {
        if (!CheckCollisionPointRec(m, b.r)) continue;
        overUI = true;
        if (!clicked) continue;
        if (b.id < 4) tool = b.id;
        else if (b.id == 20) setMode(0);
        else if (b.id == 21) setMode(1);
        else if (b.id == 22) setMode(2);
        else if (b.id == 23) setMode(3);
        else if (b.id == 10) view3d = !view3d;
        else if (b.id == 11) doUndo();
        else if (b.id == 12) { closeEditor(player, yaw); return; }
        else if (b.id == 13) adjust(-0.1f);
        else if (b.id == 14) adjust(0.1f);
        else if (b.id == 15) { zoom = std::min(60.0f, zoom * 1.2f); orbDist = std::min(120.0f, orbDist * 1.2f); }
        else if (b.id == 16) { zoom = std::max(1.5f, zoom / 1.2f); orbDist = std::max(3.0f, orbDist / 1.2f); }
        else if (b.id == 17) { plat::panMode = !plat::panMode; dragging = false; }
    }
    if (clicked) pressOnFloor = !overUI;

    // камера
    float wheel = plat::wheel();
    if (wheel != 0 && !overUI) {
        float k = wheel > 0 ? 1 / 1.15f : 1.15f;
        zoom = std::clamp(zoom * k, 1.5f, 60.0f);
        orbDist = std::clamp(orbDist * k, 3.0f, 120.0f);
    }
    if (plat::pinch() != 1.0f) {            // щипок двумя пальцами - масштаб
        zoom = std::clamp(zoom / plat::pinch(), 1.5f, 60.0f);
        orbDist = std::clamp(orbDist / plat::pinch(), 3.0f, 120.0f);
    }
    Vector2 md = plat::delta();
    bool rmb = plat::rdown(), mmb = plat::mdown();
    // сенсорный экран: два пальца = правая кнопка (план - сдвиг, 3D - вращение);
    // кнопка "Сдвиг" - один палец двигает вид вместо строительства
    const bool panDrag = plat::touch && plat::panMode && plat::down() && pressOnFloor && !clicked;
    if (panDrag) mmb = true;
    if ((rmb && !view3d) || mmb) {
        P2 a, b;
        if (mouseFloor({m.x - md.x, m.y - md.y}, a) && mouseFloor(m, b)) { camX -= b.x - a.x; camY -= b.y - a.y; }
    } else if (rmb && view3d) {
        orbYaw += md.x * 0.006f;
        orbPitch = std::clamp(orbPitch + md.y * 0.005f, 0.12f, 1.5f);
    }
    float px = 0, py = 0;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) px -= 1;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) px += 1;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) py += 1;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) py -= 1;
    if (px != 0 || py != 0) {
        // сдвиг вдоль осей экрана: находим их через точки пола под центром экрана
        P2 c0, c1, c2;
        if (mouseFloor({SW / 2.0f, SH / 2.0f}, c0) && mouseFloor({SW / 2.0f + 50, SH / 2.0f}, c1) && mouseFloor({SW / 2.0f, SH / 2.0f - 50}, c2)) {
            auto nrm = [](P2 v) { float l = std::hypot(v.x, v.y); return l > 1e-6f ? P2{v.x / l, v.y / l} : P2{0, 0}; };
            P2 rx = nrm({c1.x - c0.x, c1.y - c0.y}), ry = nrm({c2.x - c0.x, c2.y - c0.y});
            float sp = (view3d ? orbDist * 0.6f : zoom * 1.2f) * dt;
            camX += (rx.x * px + ry.x * py) * sp; camY += (rx.y * px + ry.y * py) * sp;
        }
    }

    // курсор на полу
    P2 c;
    cursorOk = !overUI && mouseFloor(m, c);
    hWall = -1; hOp = -1; hOk = false; hWhy.clear();
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (plat::touch && plat::panMode) {     // в режиме сдвига ничего не строим и не выбираем
        cursorOk = false; dragging = false; idrag = false; ipress = false; ghost.on = false; hoverId = 0;
        return;
    }
    if (emode == 1) {
        cursorOk = false;
        itemsUpdate(m, overUI, shift, SW, SH);
        return;
    }
    if (emode == 2) {                       // шаг 5.5: краска, пол, плинтус
        cursorOk = false; dragging = false;
        finishUpdate(m, overUI, clicked, SW, SH);
        return;
    }
    if (emode == 3) {                       // шаг 5.35: фасад - название, вывеска, маркиза, цвет, украшения
        cursorOk = false; dragging = false;
        facadeUpdate(m, overUI, clicked, SW, SH);
        return;
    }
    if (tool == 0) {
        if (cursorOk) cursor = snap(c, !shift);
        if (clicked && cursorOk && !dragging) { dragging = true; dragA = cursor; dragB = cursor; }
        if (dragging) {
            if (cursorOk) {
                P2 e = cursor;
                if (!shift) {       // стены по умолчанию строго вдоль осей помещения
                    float dx = std::fabs(e.x - dragA.x), dy = std::fabs(e.y - dragA.y);
                    if (dx < 0.18f * dy || dx < 0.06f) e.x = dragA.x;
                    else if (dy < 0.18f * dx || dy < 0.06f) e.y = dragA.y;
                }
                dragB = e;
            }
            dragWhy.clear();
            dragOk = validateWall(dragA, dragB, dragWhy);
            if (plat::rpressed()) dragging = false;
            else if (plat::touch && !plat::down() && !plat::released()) dragging = false;      // жест двумя пальцами - стена не строится
            else if (plat::released()) {
                dragging = false;
                if (dragOk) {
                    pushUndo();
                    Wall w;
                    w.ax = dragA.x; w.ay = dragA.y; w.bx = dragB.x; w.by = dragB.y; w.thick = 0.12f;
                    money -= wallCost(w.len());
                    lot.walls.push_back(w);
                    prepareWalls(lot.walls);
                    rebuild();
                } else if (std::hypot(dragB.x - dragA.x, dragB.y - dragA.y) > 0.25f) say(dragWhy);
            }
        }
    } else {
        dragging = false;
        // мышь: подсветка под курсором, щелчок - действие. Палец: подсветка, пока палец на экране, действие - когда отпустили
        // (можно прицелиться и увидеть цену, а не ставить дверь вслепую)
        const bool act = plat::touch ? (plat::released() && pressOnFloor) : clicked;
        const bool track = !plat::touch || (pressOnFloor && (plat::down() || act));
        if (cursorOk && track) {
            cursor = c;
            hoverOpening(c);
            if (act && hWall >= 0) {
                if (!hOk) say(hWhy);
                else if (tool == 3) removeHover();
                else placeOpening();
            }
        }
    }
}


void Shop::editorDraw(int SW, int SH) {
    if (cur < 0) return;
    edSW = SW; edSH = SH;
    const Premise& p = city->premises[cur];
    const Lot& lot = lots[cur];
    float H = p.ceil;

    // сетка 1 м (только на плане)
    if (!view3d) {
        float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
        for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
        float step = zoom > 14 ? 5.0f : 1.0f;
        for (float x = std::floor(minx / step) * step; x <= maxx + 0.01f; x += step)
            DrawLineEx(project({x, miny}, FY), project({x, maxy}, FY), 1, {255, 255, 255, 34});
        for (float y = std::floor(miny / step) * step; y <= maxy + 0.01f; y += step)
            DrawLineEx(project({minx, y}, FY), project({maxx, y}, FY), 1, {255, 255, 255, 34});
    }
    // размеры стен
    for (const Wall& w : lot.walls) {
        float L = w.len();
        if (L < 0.6f) continue;
        P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L};
        float off = w.outer ? -w.side * 0.55f : 0.42f;
        P2 mid = {(w.ax + w.bx) / 2 - d.y * off, (w.ay + w.by) / 2 + d.x * off};
        Vector2 s = project(mid, view3d ? (w.outer ? FY : H) : H);
        if (s.x < PANEL_W + 20 || s.x > SW || s.y < 60 || s.y > SH) continue;
        uiTextC(TextFormat("%.2f", L), s.x, s.y, w.outer ? 15.0f : 16.0f, w.outer ? Color{190, 205, 225, 255} : Color{255, 236, 170, 255}, !w.outer);
    }
    if (emode == 1) itemsOverlay(SW, SH);
    // подсветка проёма / стены под курсором
    if (emode == 0 && tool != 0 && hWall >= 0 && hWall < (int)lot.walls.size()) {
        const Wall& w = lot.walls[hWall];
        float L = w.len();
        P2 d = {(w.bx - w.ax) / L, (w.by - w.ay) / L}, n = {-d.y, d.x};
        float r0 = w.outer ? (w.side > 0 ? 0.0f : -w.thick) : -w.thick / 2, r1 = r0 + w.thick;
        float s0, s1, y0 = FY, y1 = H;
        if (tool == 3) {
            if (hOp >= 0) { const Opening& o = w.ops[hOp]; s0 = o.pos - o.w / 2; s1 = o.pos + o.w / 2; y0 = FY + o.sill; y1 = FY + o.sill + o.h; }
            else { s0 = 0; s1 = L; }
        } else {
            float width = tool == 1 ? doorW : winW;
            s0 = hPos - width / 2; s1 = hPos + width / 2;
            if (tool == 2) { y0 = FY + (w.ext ? 0.35f : 0.9f); y1 = std::min(H - 0.3f, w.ext ? 2.5f : 2.15f); }
            else y1 = std::min(2.08f, H - 0.2f);
        }
        Color col = hOk ? (tool == 3 ? Color{255, 120, 80, 255} : Color{90, 230, 120, 255}) : Color{255, 70, 70, 255};
        auto P = [&](float s, float r) { return P2{w.ax + d.x * s + n.x * r, w.ay + d.y * s + n.y * r}; };
        quadLines(project(P(s0, r0), y1), project(P(s1, r0), y1), project(P(s1, r1), y1), project(P(s0, r1), y1), 3, col);
        if (view3d) {
            quadLines(project(P(s0, r0), y0), project(P(s1, r0), y0), project(P(s1, r1), y0), project(P(s0, r1), y0), 3, col);
            DrawLineEx(project(P(s0, r0), y0), project(P(s0, r0), y1), 3, col);
            DrawLineEx(project(P(s1, r0), y0), project(P(s1, r0), y1), 3, col);
            DrawLineEx(project(P(s0, r1), y0), project(P(s0, r1), y1), 3, col);
            DrawLineEx(project(P(s1, r1), y0), project(P(s1, r1), y1), 3, col);
        }
        Vector2 ms = plat::pos();
        if (plat::touch) ms.y -= 70;        // подпись над пальцем, а не под ним
        std::string label;
        if (!hOk) label = hWhy;
        else if (tool == 3) label = hOp >= 0 ? TextFormat("Заделать проём: %s ₽", fmtMoney(FILL_COST)) : TextFormat("Снести стену %.2f м: %s ₽", L, fmtMoney(demolishCost(L)));
        else if (tool == 1) label = TextFormat("Дверь %.1f м: %s ₽", doorW, fmtMoney(doorCost(w.ext)));
        else label = TextFormat("Окно %.1f м: %s ₽", winW, fmtMoney(windowCost(winW, w.ext)));
        Vector2 tm = uiMeasure(label.c_str(), 17, true);
        ui::pill({ms.x + 16, ms.y + 14, tm.x + 16, tm.y + 10}, {14, 18, 26, 220});
        uiText(label.c_str(), ms.x + 24, ms.y + 19, 17, hOk ? WHITE : Color{255, 150, 140, 255}, true);
    }
    // новая стена
    if (emode == 0 && tool == 0) {
        if (dragging) {
            float len = std::hypot(dragB.x - dragA.x, dragB.y - dragA.y);
            Color col = dragOk ? Color{90, 230, 120, 255} : Color{255, 80, 70, 255};
            if (len > 0.01f) {
                P2 d = {(dragB.x - dragA.x) / len, (dragB.y - dragA.y) / len}, n = {-d.y * 0.06f, d.x * 0.06f};
                auto C = [&](P2 q, float sgn) { return P2{q.x + n.x * sgn, q.y + n.y * sgn}; };
                float yy = view3d ? H : FY;
                quadLines(project(C(dragA, 1), yy), project(C(dragB, 1), yy), project(C(dragB, -1), yy), project(C(dragA, -1), yy), 3, col);
                if (view3d) {
                    quadLines(project(C(dragA, 1), FY), project(C(dragB, 1), FY), project(C(dragB, -1), FY), project(C(dragA, -1), FY), 2, Fade(col, 0.7f));
                    DrawLineEx(project(dragA, FY), project(dragA, H), 2, col);
                    DrawLineEx(project(dragB, FY), project(dragB, H), 2, col);
                }
            }
            Vector2 ms = project({(dragA.x + dragB.x) / 2, (dragA.y + dragB.y) / 2}, view3d ? H : FY);
            std::string label = (dragOk || len < 0.25f) ? TextFormat("%.2f м  ·  %s ₽", len, fmtMoney(wallCost(len))) : TextFormat("%.2f м  ·  %s", len, dragWhy.c_str());
            Vector2 tm = uiMeasure(label.c_str(), 18, true);
            ui::pill({ms.x - tm.x / 2 - 9, ms.y - 38, tm.x + 18, tm.y + 10}, {14, 18, 26, 225});
            uiText(label.c_str(), ms.x - tm.x / 2, ms.y - 33, 18, dragOk ? WHITE : Color{255, 150, 140, 255}, true);
        } else if (cursorOk) {
            Vector2 s = project(cursor, FY);
            DrawCircleLines((int)s.x, (int)s.y, 7, {120, 240, 150, 255});
            DrawLineEx({s.x - 12, s.y}, {s.x + 12, s.y}, 1.5f, {120, 240, 150, 255});
            DrawLineEx({s.x, s.y - 12}, {s.x, s.y + 12}, 1.5f, {120, 240, 150, 255});
        }
    }

    // --- панель слева
    ui::sidePanel(PANEL_W, (float)SH);
    gPlanEd = planMode;
    if (planMode) {                         // шаг 5.40: чертёж проекта - ничего не покупается, слева смета
        DrawRectangle(0, 0, (int)PANEL_W, 4, {64, 150, 235, 255});
        uiText("Проект: чертёж", 14, 12, 21, {150, 205, 255, 255}, true);
        uiText(lot.name.c_str(), 14, 40, 16, {255, 225, 150, 255});
        const PlanSum ps = planSummary(cur);
        uiText(TextFormat("%.0f м² · в проекте предметов: %d", p.area, ps.items), 14, 60, 14, {190, 200, 212, 255});
        uiText(TextFormat("Смета: %s ₽", fmtMoney(ps.buy + ps.fee)), 14, 80, 19, ps.buy + ps.fee - ps.refund > money ? Color{255, 170, 150, 255} : Color{140, 230, 150, 255}, true);
        uiText(TextFormat("докупить %d · грузовиков %d · пока ничего не покупается", ps.newEquip + ps.newPacks, ps.trucks), 14, TAB_Y + 6, 11.5f, {150, 205, 255, 255});
    } else {
    uiText(emode == 3 ? "Фасад магазина" : emode == 2 ? "Отделка помещения" : emode ? "Расстановка предметов" : "Редактор планировки", 14, 12, 21, WHITE, true);
    uiText(p.title.c_str(), 14, 40, 16, {255, 225, 150, 255});
    uiText(TextFormat("%.0f м² · потолок %.2f м · %s", p.area, p.ceil, lot.peer ? ("магазин игрока " + lot.peerName).c_str() : stateName(lot.state)), 14, 60, 14, {190, 200, 212, 255});
    uiText(TextFormat("Деньги: %s ₽", fmtMoney(money)), 14, 86, 19, {140, 230, 150, 255}, true);
    }
    Vector2 m = plat::pos();
    for (const Btn& b : editorButtons(SW, SH, view3d, emode)) {
        bool active = (b.id < 4 && b.id == tool) || (b.id == 20 && emode == 0) || (b.id == 21 && emode == 1) || (b.id == 22 && emode == 2) || (b.id == 23 && emode == 3) || (b.id == 17 && plat::panMode);
        bool hot = !plat::touch && CheckCollisionPointRec(m, b.r);
        Color c = active ? Color{46, 125, 70, 255} : (b.id == 12 ? Color{40, 100, 170, 255} : Color{52, 60, 74, 255});
        if (hot) { c.r += 22; c.g += 22; c.b += 22; }
        if ((b.id == 13 || b.id == 14) && (tool == 0 || tool == 3)) continue;
        ui::face(b.r, c);
        float bfs = b.id >= 20 && b.id <= 23 ? 15.0f : 18.0f;
        { const float tw = uiMeasure(b.label, bfs, true).x; if (tw > b.r.width - 8) bfs = std::max(8.0f, bfs * (b.r.width - 8) / tw); }
        uiTextC(b.label, b.r.x + b.r.width / 2, b.r.y + b.r.height / 2, bfs, WHITE, true);
    }
    if (emode == 1) { itemsPanel(SW, SH); return; }
    if (emode == 2) { finishPanel(SW, SH); return; }
    if (emode == 3) { facadePanel(SW, SH); return; }
    uiText("Инструмент", 14, TOOLS_Y - 22, 14, {150, 160, 175, 255});
    float y2 = TOOLS_Y + 4 * 46;
    if (tool == 1 || tool == 2) {
        uiText(tool == 1 ? "Ширина двери (Q / E)" : "Ширина окна (Q / E)", 14, y2 + 12, 14, {150, 160, 175, 255});
        uiTextC(TextFormat("%.1f м", tool == 1 ? doorW : winW), PANEL_W / 2, y2 + 51, 20, WHITE, true);
    }
    float y3 = y2 + 92;
    const char* price[] = {
        "Расценки",
        "перегородка — 3 800 ₽ за метр",
        "дверь — 14 500 ₽ (на фасаде 46 000)",
        "окно — 9 500 ₽/м (витрина 28 000)",
        "снос — 900 ₽/м, заделка — 3 000 ₽",
    };
    for (int i = 0; i < 5; i++) uiText(price[i], 14, y3 + i * 19, i ? 13.5f : 14.0f, i ? Color{205, 212, 222, 255} : Color{150, 160, 175, 255});
    float y4 = y3 + 5 * 19 + 14;
    const char* help0[] = {"Стена: зажми ЛКМ и тяни.", "Привязка 10 см и к осям,", "Shift — свободно.", "ПКМ — отменить стену."};
    const char* help1[] = {"Наведи на стену и нажми ЛКМ.", "Окна и двери ставятся и на фасад:", "и в аренде, и в своём помещении.", ""};
    const char* help3[] = {"Нажми на перегородку или проём.", "Наружные стены и главный", "вход убрать нельзя.", ""};
    // то же для пальца
    const char* thelp0[] = {"Стена: веди пальцем по плану.", "Привязка 10 см и к осям.", "Второй палец — отменить.", ""};
    const char* thelp1[] = {"Палец на стену, подвинь и", "отпусти — проём встанет.", "Проёмы ставятся и на фасад:", "и в аренде, и в своём."};
    const char* thelp3[] = {"Палец на перегородку или", "проём — и отпусти.", "Наружные стены и главный", "вход убрать нельзя."};
    const char** hp = tool == 0 ? help0 : (tool == 3 ? help3 : help1);
    if (plat::touch) hp = tool == 0 ? thelp0 : (tool == 3 ? thelp3 : thelp1);
    for (int i = 0; i < 4; i++) uiText(hp[i], 14, y4 + i * 18, 13.5f, {170, 182, 196, 255});
    float y5 = SH - 92.0f;
    if (y5 > y4 + 80 && plat::touch) {
        uiText(view3d ? "Два пальца — вращать вид" : "Два пальца — двигать вид", 14, y5, 13.5f, {150, 160, 175, 255});
        uiText("Щипок — масштаб", 14, y5 + 18, 13.5f, {150, 160, 175, 255});
        uiText("«Сдвиг» — двигать одним пальцем", 14, y5 + 36, 13.5f, {150, 160, 175, 255});
    } else if (y5 > y4 + 80) {
        uiText(view3d ? "ПКМ — вращать · колесо — масштаб" : "ПКМ — двигать · колесо — масштаб", 14, y5, 13.5f, {150, 160, 175, 255});
        uiText("Tab — 2D / 3D · Ctrl+Z — отмена", 14, y5 + 18, 13.5f, {150, 160, 175, 255});
        uiText("Enter / Esc — готово", 14, y5 + 36, 13.5f, {150, 160, 175, 255});
    }
}

void Shop::demoLayout() {
    if (cur < 0) return;
    Lot& lot = lots[cur];
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
    float yb = std::round((miny + (maxy - miny) * 0.68f) * 10) / 10, xm = std::round((minx + (maxx - minx) * 0.62f) * 10) / 10;
    Wall a;
    a.ax = minx; a.ay = yb; a.bx = maxx; a.by = yb;
    Opening d; d.kind = 0; d.w = 0.9f; d.h = 2.05f; d.pos = (xm - minx) * 0.5f;
    a.ops.push_back(d);
    Opening w2; w2.kind = 1; w2.w = 1.4f; w2.sill = 0.9f; w2.h = 1.2f; w2.pos = (xm - minx) + (maxx - xm) * 0.5f;
    if (maxx - xm > 2.2f) a.ops.push_back(w2);
    lot.walls.push_back(a);
    Wall b;
    b.ax = xm; b.ay = yb; b.bx = xm; b.by = maxy;
    Opening d2 = d; d2.pos = (maxy - yb) * 0.5f;
    if (maxy - yb > 1.6f) b.ops.push_back(d2);
    lot.walls.push_back(b);
    prepareWalls(lot.walls);
    rebuild();
}

// ------------------------------------------------------------------ компьютер управляющего
void Shop::pcUpdate() {
    if (cur < 0 || !inside || lots[cur].state == 0) { pc = 0; return; }
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_E) || plat::back()) {
        if (pc == 3 && recPlay >= 0) { recPlay = -1; recList = true; return; }       // из записи - в архив, из архива - к камерам
        if (pc == 3 && recList) { recList = false; return; }
        if (pc == 2) save(); pc = pc == 1 ? 0 : 1; econScroll = 0;
    }
    if (pc != 3) { recPlay = -1; recList = false; }
    if (pc == 3 && recPlay < 0 && !recList && (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_SPACE))) camSel++;
    if (const CamRec* r = recNow()) {       // шаг 5.59: идёт запись
        if (IsKeyPressed(KEY_SPACE)) recPause = !recPause;
        const float len = std::max(0.5f, ((float)r->tr.size() - 1) * REC_DT);
        if (!recPause) recT = std::min(len, recT + GetFrameTime());
    }
    if (pc == 4) pcMarketUpdate(GetScreenWidth(), GetScreenHeight());
}

bool Shop::cctvView(Vector3& eye, Vector3& at) const {
    if (cur < 0) return false;
    if (const CamRec* r = recNow()) {       // шаг 5.59: запись смотрим с той камеры, что её сняла
        P2 u = {std::cos(r->cang), std::sin(r->cang)}, v = {-u.y * hand, u.x * hand};
        V2 w = toW({r->cx + v.x * 0.45f, r->cy + v.y * 0.45f}), t = toW({r->cx + v.x * 4.0f, r->cy + v.y * 4.0f});
        eye = {w.x, FY + r->ch + 0.05f, w.z};
        at = {t.x, 0.7f, t.z};
        return true;
    }
    int cd = defIndex("camera");
    std::vector<const PlacedItem*> cams;
    for (const PlacedItem& it : lots[cur].items)
        if (it.def == cd) cams.push_back(&it);
    if (cams.empty()) return false;
    const PlacedItem& it = *cams[(size_t)camSel % cams.size()];
    P2 u = {std::cos(it.ang), std::sin(it.ang)}, v = {-u.y * hand, u.x * hand};
    V2 w = toW({it.x + v.x * 0.45f, it.y + v.y * 0.45f}), t = toW({it.x + v.x * 4.0f, it.y + v.y * 4.0f});
    eye = {w.x, FY + it.h + 0.05f, w.z};
    at = {t.x, 0.7f, t.z};
    return true;
}

void Shop::drawPc(int SW, int SH) {
    if (!pc || cur < 0) return;
    const Lot& lot = lots[cur];
    if (pc == 3) {                      // видеонаблюдение: картинка с камеры уже на экране, сверху - служебные надписи
        Vector3 e, a;
        bool has = cctvView(e, a);
        DrawRectangle(0, 0, SW, 44, {0, 0, 0, 150});
        DrawRectangle(0, SH - 54, SW, 54, {0, 0, 0, 150});
        static const char* KIND[5] = {"Кража: товар вынесли", "Рамки: вор бросил товар", "Вора задержали вы", "Вора остановил работник зала", "Вора остановил охранник"};
        static const char* RES[5] = {"", " · отпущен", " · заплатил штраф", " · увела полиция", " · сбежал"};
        std::vector<int> mine;              // записи этого магазина, новые сверху
        for (int i = (int)camRecs.size() - 1; i >= 0; i--) if (camRecs[(size_t)i].lot == cur) mine.push_back(i);
        if (const CamRec* r = recNow()) {   // --- шаг 5.59: просмотр записи
            const float len = std::max(0.5f, ((float)r->tr.size() - 1) * REC_DT);
            const float tm = r->min * 60.0f - len + recT;          // время в кадре, секунд от полуночи
            for (int yy = 44; yy < SH - 54; yy += 4) DrawRectangle(0, yy, SW, 1, {0, 0, 0, 34});       // строки развёртки
            uiText(TextFormat("ЗАПИСЬ  ·  день %d  ·  %02d:%02d:%02d  ·  %s", r->day, (int)(tm / 3600) % 24, (int)(tm / 60) % 60, (int)tm % 60, lot.name.c_str()), 18, 11, 20, {235, 240, 245, 255}, true);
            uiText(recPause || recT >= len ? "ПАУЗА" : "PLAY", SW - 96, 11, 20, {255, 214, 120, 255}, true);
            std::string cap = std::string(KIND[std::clamp(r->kind, 0, 4)]) + TextFormat(" на %s ₽", fmtMoney(r->worth)) + RES[std::clamp(r->res, 0, 4)];
            if (r->res == 2) cap += TextFormat(" %s ₽", fmtMoney(r->fine));
            uiText(cap.c_str(), 18, (float)SH - 44, 18, {255, 226, 170, 255}, true);
            Rectangle bar = {18, (float)SH - 16, (float)SW - 36, 6};
            DrawRectangleRec(bar, {255, 255, 255, 60});
            DrawRectangleRec({bar.x, bar.y, bar.width * std::clamp(recT / len, 0.0f, 1.0f), bar.height}, {230, 70, 60, 255});
            if (plat::down() && CheckCollisionPointRec(plat::pos(), {bar.x, bar.y - 10, bar.width, 26})) recT = len * std::clamp((plat::pos().x - bar.x) / bar.width, 0.0f, 1.0f);
            if (button({(float)SW - 580, (float)SH - 50, 150, 30}, "Сначала", true, {40, 100, 170, 255}, 15)) { recT = 0; recPause = false; }
            if (button({(float)SW - 420, (float)SH - 50, 190, 30}, recPause ? "Дальше (пробел)" : "Пауза (пробел)", true, {70, 78, 92, 255}, 15)) recPause = !recPause;
            if (button({(float)SW - 220, (float)SH - 50, 200, 30}, "К архиву (Esc)", true, {70, 78, 92, 255}, 15)) { recPlay = -1; recList = true; }
            return;
        }
        if (recList) {                      // --- архив записей
            DrawRectangle(0, 44, SW, SH - 98, {10, 12, 16, 215});
            uiText(TextFormat("АРХИВ ЗАПИСЕЙ  ·  %s", lot.name.c_str()), 18, 11, 20, {235, 240, 245, 255}, true);
            const float lx = SW * 0.5f - 430, lw = 860; float ly = 64;
            if (mine.empty()) uiTextC("Записей пока нет. Камеры пишут каждый случай с вором: кражу, срабатывание рамок, задержание", SW / 2.0f, SH / 2.0f, 18, {235, 225, 190, 255}, true);
            const int rows = std::max(1, (int)((SH - 54 - 64 - 10) / 46.0f));
            recScroll = std::clamp(recScroll, 0, std::max(0, (int)mine.size() - rows));
            recScroll = std::clamp(recScroll - (int)GetMouseWheelMove(), 0, std::max(0, (int)mine.size() - rows));
            for (int q = recScroll; q < (int)mine.size() && q < recScroll + rows; q++) {
                const CamRec& r = camRecs[(size_t)mine[(size_t)q]];
                Rectangle row = {lx, ly, lw, 40};
                DrawRectangleRounded(row, 0.2f, 6, {34, 40, 52, 235});
                uiText(TextFormat("День %d, %02d:%02d", r.day, (int)(r.min / 60) % 24, (int)r.min % 60), lx + 12, ly + 10, 16, {200, 210, 226, 255}, true);
                std::string cap = std::string(KIND[std::clamp(r.kind, 0, 4)]) + TextFormat(" на %s ₽", fmtMoney(r.worth)) + RES[std::clamp(r.res, 0, 4)];
                if (r.res == 2) cap += TextFormat(" %s ₽", fmtMoney(r.fine));
                uiText(cap.c_str(), lx + 150, ly + 10, 16, r.kind == 0 ? Color{255, 150, 130, 255} : Color{170, 235, 180, 255}, false);
                if (r.seen >= 20 && r.tr.size() >= 4) {
                    if (button({lx + lw - 150, ly + 5, 140, 30}, "Смотреть", true, {40, 100, 170, 255}, 15)) { recPlay = mine[(size_t)q]; recT = 0; recPause = false; recList = false; }
                } else uiText(r.tr.empty() ? "камер не было" : "камера не видела", lx + lw - 150, ly + 11, 14, {150, 156, 170, 255}, false);
                ly += 46;
            }
            if (button({(float)SW - 196, (float)SH - 46, 180, 36}, "К камерам (Esc)", true, {70, 78, 92, 255})) recList = false;
            return;
        }
        if (button({18, (float)SH - 46, 230, 36}, TextFormat("Архив записей (%d)", (int)mine.size()), true, {150, 62, 54, 255})) { recList = true; recScroll = 0; }
        if (has) {
            int cd = defIndex("camera"), n = 0;
            for (const PlacedItem& it : lot.items) n += it.def == cd;
            uiText(TextFormat("КАМЕРА %d из %d  ·  %s", camSel % n + 1, n, lot.name.c_str()), 18, 11, 20, {235, 240, 245, 255}, true);
            if (std::fmod(GetTime(), 1.2) < 0.7) DrawCircle(SW - 96, 22, 7, {230, 50, 40, 255});
            uiText("REC", SW - 80, 11, 20, {235, 240, 245, 255}, true);
            if (n > 1 && button({(float)SW - 388, (float)SH - 46, 180, 36}, "Следующая камера", true, {40, 100, 170, 255})) camSel++;
        } else {
            DrawRectangle(0, 44, SW, SH - 98, {10, 12, 16, 235});
            uiTextC("Камер нет. Купите «Камеру наблюдения» и повесьте её на стену", SW / 2.0f, SH / 2.0f, 22, {235, 225, 190, 255}, true);
        }
        if (button({(float)SW - 196, (float)SH - 46, 180, 36}, "Назад (Esc)", true, {70, 78, 92, 255})) pc = 1;
        return;
    }
    if (pc == 4) { drawMarket(SW, SH); return; }
    if (pc == 10) { drawPlanApp(SW, SH); return; }
    if (pc == 2 || pc == 5 || pc == 6 || pc == 7 || pc == 8 || pc == 9) { drawEcon(SW, SH); return; }
    DrawRectangle(0, 0, SW, SH, {6, 10, 18, 185});
    float w = std::min(820.0f, SW - 40.0f), h = std::min(500.0f, SH - 40.0f), x = (SW - w) / 2, y = (SH - h) / 2;
    ui::window({x, y, w, h}, TextFormat("%s · управление", lot.name.c_str()), nullptr, {26, 40, 66, 255});
    DrawRectangleGradientV((int)x + 2, (int)y + 43, (int)w - 4, (int)h - 52, {24, 52, 100, 255}, {21, 26, 37, 255});
    const char* mt = TextFormat("%s ₽ · %s · уровень %d", fmtMoney(money), clockText().c_str(), level());
    uiText(mt, x + w - uiMeasure(mt, 16, true).x - 16, y + 12, 16, {160, 240, 170, 255}, true);
    struct Tile { const char* name; const char* sub; Color c; int act; };
    const Tile tiles[10] = {
        {"Рынок", "товар и оборудование", {36, 132, 96, 255}, 5},
        {"Поставщики", "новые группы товара", {44, 96, 150, 255}, 6},
        {"Цены", "наценка по товарам", {190, 64, 60, 255}, 3},
        {"Отчёт", "дни, аренда, итог", {92, 72, 150, 255}, 7},
        {"Планировка", "стены, двери, окна", {200, 130, 40, 255}, 1},
        {"Расстановка", "мебель и товар", {46, 120, 150, 255}, 2},
        {"Камеры", "наблюдение за залом", {150, 70, 160, 255}, 4},
        {"Персонал", "люди и управляющий", {70, 104, 124, 255}, 8},
        {"Бизнес", "ресторан и меню", {150, 84, 40, 255}, 9},
        {"Проект", "чертёж: что где стоит", {30, 96, 168, 255}, 10},
    };
    float gap = 12, tw = (w - 6 * gap) / 5, th = (h - 40 - 46 - 3 * gap) / 2;
    Vector2 m = GetMousePosition();
    for (int k = 0; k < 10; k++) {
        Rectangle r = {x + gap + (k % 5) * (tw + gap), y + 40 + gap + (k / 5) * (th + gap), tw, th};
        const Tile& T = tiles[k];
        bool hot = T.act && CheckCollisionPointRec(m, r) && !plat::touch;
        Color c = T.c;
        if (hot) { c.r = (unsigned char)std::min(255, c.r + 26); c.g = (unsigned char)std::min(255, c.g + 26); c.b = (unsigned char)std::min(255, c.b + 26); }
        ui::face(r, c, hot);
        uiTextC(T.name, r.x + r.width / 2, r.y + r.height * 0.40f, std::min(23.0f, th * 0.22f), WHITE, true);
        uiTextC(T.sub, r.x + r.width / 2, r.y + r.height * 0.66f, 13, {235, 240, 245, 230});
        if (!T.act) {
            ui::pill({r.x + r.width - 80, r.y + 6, 74, 20}, {20, 24, 32, 200});
            uiTextC("позже", r.x + r.width - 43, r.y + 16, 12, {255, 220, 150, 255});
            continue;
        }
        if (T.act == 6 && level() > 1) {             // есть договор, который уже можно заключить
            bool can = false;
            for (int g = 1; g < 8; g++) can = can || (!((groups >> g) & 1u) && level() >= groupLevel(g));
            if (can) { DrawRectangleRounded({r.x + r.width - 80, r.y + 6, 74, 20}, 0.4f, 6, {230, 180, 70, 255}); uiTextC("новое", r.x + r.width - 43, r.y + 16, 12, {30, 24, 10, 255}, true); }
        }
        if (!plat::pressedIn(r)) continue;
        if (T.act == 1) { pc = 0; openEditor(false); }
        else if (T.act == 2) { pc = 0; openEditor(false); itemsMode(0, ""); }
        else if (T.act == 3) pc = 2;
        else if (T.act == 6) pc = 5;
        else if (T.act == 7) pc = 6;
        else if (T.act == 8) pc = 7;
        else if (T.act == 9) pc = 9;
        else if (T.act == 10) pc = 10;
        else if (T.act == 4) pc = 3;
        else if (T.act == 5) { pc = 4; pcMarketUpdate(SW, SH); }
        return;
    }
    if (button({x + w - 214, y + h - 40, 200, 32}, "Выключить (Esc)", true, {70, 78, 92, 255}, 15)) pc = 0;
    uiText("Нажмите на плитку. Краска, пол и плинтус — «Планировка» → вкладка «Отделка».", x + 14, y + h - 32, 13, {225, 232, 240, 255});
}
