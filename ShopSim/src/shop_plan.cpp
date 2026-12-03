// ShopSim - шаг 5.40: проект магазина.
// Игрок рисует чертёж в приложении «Проект» на компьютере: что где должно стоять - стеллажи, товар на них, декор.
// При этом ничего не покупается. Потом проект отдаётся в работу: управляющий (а если его нет - наёмная бригада)
// заказывает недостающее, приезжают грузовики, грузчики заносят коробки и ставят всё на места по чертежу.
// Сам планировку управляющий больше не придумывает. Компьютер при перестройке всегда остаётся в магазине.
#include <algorithm>
#include <map>
#include <fstream>
#include "shop_priv.h"
#include "plat.h"
#include "models.h"
#include "snd.h"
#include "ui_theme.h"

static const int P_TRUCK_MAX = 18;          // как в доставке: коробок в одном грузовике
static const float LOADER_SPEED = 2.5f;     // грузчики ходят быстрым шагом
static const int LOADERS = 3;

static bool sameSpot(const PlacedItem& a, const PlacedItem& b) {
    return a.def == b.def && std::fabs(a.x - b.x) < 0.03f && std::fabs(a.y - b.y) < 0.03f && std::fabs(a.h - b.h) < 0.03f && (a.host != 0) == (b.host != 0);
}

// что из стоящего остаётся (по виду предмета): сначала то, что и так на своём месте, потом любое такое же
static void matchPlan(const std::vector<PlacedItem>& real, const std::vector<PlacedItem>& blue, std::vector<char>& used, std::vector<int>& match) {
    used.assign(real.size(), 0);
    match.assign(blue.size(), -1);
    for (int pass = 0; pass < 2; pass++)
        for (size_t b = 0; b < blue.size(); b++) {
            if (match[b] >= 0) continue;
            for (size_t r = 0; r < real.size(); r++) {
                if (used[r] || real[r].def != blue[b].def) continue;
                if (pass == 0 && !sameSpot(real[r], blue[b])) continue;
                match[b] = (int)r; used[r] = 1;
                break;
            }
        }
}

// ------------------------------------------------------------------ смета
Shop::PlanSum Shop::planSummary(int li) const {
    PlanSum s;
    if (li < 0 || li >= (int)lots.size()) return s;
    const Lot& L = lots[li];
    const bool pm = planMode && li == cur;
    const std::vector<PlacedItem>& real = pm ? planKeep : L.items;
    const std::vector<PlacedItem>& blue = pm ? L.items : L.blue;
    std::vector<char> used; std::vector<int> match;
    matchPlan(real, blue, used, match);
    std::map<int, int> need;
    const int cd = defIndex("computer");
    for (size_t b = 0; b < blue.size(); b++) {
        s.items++;
        if (match[b] >= 0) { s.keep++; continue; }
        need[blue[b].def]++;
        s.buy += defs[blue[b].def].price;
        if (defs[blue[b].def].units > 0) s.newPacks++; else s.newEquip++;
    }
    for (const auto& kv : need) s.boxes += (int)boxesFor(kv.first, kv.second).size();
    for (size_t r = 0; r < real.size(); r++) {
        if (used[r] || real[r].def == cd) continue;
        const ItemDef& D = defs[real[r].def];
        const float part = D.units > 0 ? (float)qtyOf(real[r]) / D.units : 1.0f;      // начатые упаковки стоят меньше
        s.refund += (long long)std::lround(D.price * 0.7f * part / 10.0) * 10;
        s.sell++;
    }
    s.trucks = (s.boxes + P_TRUCK_MAX - 1) / P_TRUCK_MAX;
    s.fee = (s.buy * feePct() / 100) / 10 * 10;
    s.total = s.buy + s.fee - s.refund;
    return s;
}

// ------------------------------------------------------------------ чертёж: редактор предметов без денег
bool Shop::planOpen() {
    if (cur < 0 || !inside || lots[cur].state == 0 || planMode) return false;
    Lot& L = lots[cur];
    if (L.job) { say("Идёт стройка по проекту: чертёж откроется, когда грузчики закончат", 5.0f); return false; }
    simClear();                              // товар из корзин покупателей возвращается на полки до того, как предметы уберутся в сторону
    planKeep = L.items; planKeepNext = L.nextId;
    if (!L.blue.empty()) L.items = L.blue;
    const int cd = defIndex("computer");
    bool hasPc = false;
    for (const PlacedItem& it : L.items) hasPc = hasPc || it.def == cd;
    if (!hasPc && cd >= 0) {                 // компьютер и его стол есть в любом проекте
        int nid = 1;
        for (const PlacedItem& it : L.items) nid = std::max(nid, it.id + 1);
        for (const PlacedItem& c : planKeep) {
            if (c.def != cd) continue;
            int hostNew = 0;
            for (const PlacedItem& h : planKeep) if (h.id == c.host) { PlacedItem q = h; q.id = nid++; q.host = 0; hostNew = q.id; L.items.push_back(q); }
            PlacedItem q = c; q.id = nid++; q.host = hostNew; L.items.push_back(q);
            break;
        }
    }
    L.nextId = 1;
    for (const PlacedItem& it : L.items) L.nextId = std::max(L.nextId, it.id + 1);
    planMode = true;
    pc = 0;
    openEditor(false);
    if (!editor) { L.items = planKeep; L.nextId = planKeepNext; planKeep.clear(); planMode = false; return false; }
    itemsMode(0, "");
    rebuildItemFx();
    return true;
}

void Shop::planClose() {
    if (!planMode || cur < 0) { planMode = false; return; }
    Lot& L = lots[cur];
    L.blue = L.items;
    L.items = planKeep; L.nextId = planKeepNext;
    planKeep.clear();
    planMode = false;
    undo.clear();
    rebuildItemFx(); layoutStamp++;
    pc = 10;                                 // обратно в приложение: там смета и кнопка «Отдать в работу»
}

void Shop::planCopyCurrent(int li) {
    if (li < 0 || li >= (int)lots.size() || lots[li].job) return;
    lots[li].blue = lots[li].items;
    save();
}

void Shop::planClear(int li) {
    if (li < 0 || li >= (int)lots.size() || lots[li].job) return;
    Lot& L = lots[li];
    const int cd = defIndex("computer");
    std::vector<PlacedItem> keep;
    for (const PlacedItem& c : L.items) {
        if (c.def != cd) continue;
        for (const PlacedItem& h : L.items) if (h.id == c.host) keep.push_back(h);
        keep.push_back(c);
    }
    L.blue = keep;
    save();
}

// ------------------------------------------------------------------ отдать проект в работу
bool Shop::planBuild(int li) {
    if (li < 0 || li >= (int)lots.size() || lots[li].state == 0 || planMode) return false;
    Lot& L = lots[li];
    if (L.job) { say("Здесь уже идёт стройка по проекту", 4.0f); return false; }
    if (L.blue.empty()) { say("Сначала нарисуйте чертёж: компьютер → «Проект» → «Открыть чертёж»", 5.0f); return false; }
    const PlanSum sum = planSummary(li);
    if (money < sum.total) { say(TextFormat("На проект «%s» нужно %s ₽ — не хватает денег", L.name.c_str(), fmtMoney(sum.total)), 5.0f); return false; }
    const int keepCur = cur;
    if (li == simLot() || li == cur) simClear();
    if (li != cur) { cur = li; setCurrent(li); }
    // проверка чертежа в нынешних стенах: стены могли перестроить после того, как он был нарисован
    std::vector<PlacedItem> real = L.items;
    L.items = L.blue;
    std::string why;
    const int bad = firstBadItem(&why);
    L.items = real;
    if (bad >= 0) {
        cur = keepCur; if (keepCur >= 0) setCurrent(keepCur);
        say(TextFormat("В чертеже ошибка: %s. Откройте чертёж и поправьте", why.c_str()), 7.0f);
        return false;
    }
    const std::vector<PlacedItem>& blue = L.blue;
    std::vector<char> used; std::vector<int> match;
    matchPlan(real, blue, used, match);
    std::vector<PlacedItem> now;
    std::vector<Lot::Todo> todo;
    std::map<int, int> idMap;                       // прежний номер предмета -> номер в проекте (печи и станции с начатой готовкой)
    for (size_t b = 0; b < blue.size(); b++) {
        if (match[b] >= 0) {
            PlacedItem it = blue[b];
            it.qty = real[match[b]].qty;
            idMap[real[match[b]].id] = it.id;
            now.push_back(it);
        } else { Lot::Todo t; t.it = blue[b]; t.it.qty = -1; t.st = 0; todo.push_back(t); }
    }
    for (bool again = true; again;) {               // своё, но стоит на том, чего ещё нет: подождёт в стороне
        again = false;
        for (size_t k = 0; k < now.size(); k++) {
            if (!now[k].host) continue;
            bool hostHere = false;
            for (const PlacedItem& h : now) hostHere = hostHere || h.id == now[k].host;
            if (hostHere) continue;
            Lot::Todo t; t.it = now[k]; t.st = 1;
            todo.push_back(t);
            now.erase(now.begin() + k);
            again = true;
            break;
        }
    }
    // лишнее продаётся (70 % цены); компьютер не продаётся никогда
    const int cd = defIndex("computer");
    bool pcIn = false;
    for (const PlacedItem& it : blue) pcIn = pcIn || it.def == cd;
    long long refund = 0; int sold = 0;
    for (size_t r = 0; r < real.size(); r++) {
        if (used[r]) continue;
        const ItemDef& D = defs[real[r].def];
        if (real[r].def == cd) continue;
        const float part = D.units > 0 ? (float)qtyOf(real[r]) / D.units : 1.0f;
        refund += (long long)std::lround(D.price * 0.7f * part / 10.0) * 10;
        sold++;
    }
    // заказ: сначала оборудование (крупное вперёд), потом товар коробками по видам
    Order o; o.lot = li; o.eta = manager ? 20.0f : 30.0f;
    std::vector<int> eq;
    std::map<int, int> packs;
    long long buy = 0;
    for (const Lot::Todo& t : todo) {
        if (t.st != 0) continue;
        buy += defs[t.it.def].price;
        if (defs[t.it.def].units > 0) packs[t.it.def]++; else eq.push_back(t.it.def);
    }
    std::stable_sort(eq.begin(), eq.end(), [&](int a, int b) {
        const ItemDef& A = defs[a]; const ItemDef& B = defs[b];
        if ((A.kind == 0) != (B.kind == 0)) return A.kind == 0;
        return A.w * A.h * A.d > B.w * B.h * B.d;
    });
    for (int d : eq) { Crate c; c.def = d; c.n = 1; o.boxes.push_back(c); }
    for (const auto& kv : packs) for (const Crate& c : boxesFor(kv.first, kv.second)) o.boxes.push_back(c);
    const long long fee = (buy * feePct() / 100) / 10 * 10;
    money -= buy + fee - refund;
    dayBuy += buy + fee;
    // печи и станции готовки переезжают вместе со своими предметами
    for (size_t k = L.ovens.size(); k-- > 0;) { auto f = idMap.find(L.ovens[k].item); if (f == idMap.end()) L.ovens.erase(L.ovens.begin() + k); else L.ovens[k].item = f->second; }
    for (size_t k = L.cooks.size(); k-- > 0;) { auto f = idMap.find(L.cooks[k].item); if (f == idMap.end()) L.cooks.erase(L.cooks.begin() + k); else L.cooks[k].item = f->second; }
    L.items = now;
    L.todo = todo;
    L.nextId = 1;
    for (const PlacedItem& it : blue) L.nextId = std::max(L.nextId, it.id + 1);
    L.job = 1; L.jobTotal = (int)todo.size(); L.jobOpen = L.open; L.jobIdle = 0;
    L.open = false;
    int trucks = o.boxes.empty() ? 0 : pushOrderSplit(o);
    planPlace(li);
    cur = keepCur; if (keepCur >= 0) setCurrent(keepCur);
    if (!pcIn) ensureComputer(li);                  // в проекте не оказалось компьютера - он всё равно остаётся в магазине
    if (cur >= 0) rebuildItemFx();                  // свет и витрины считаются для помещения, где стоит игрок
    layoutStamp++;
    const char* who = manager ? "Управляющий" : "Бригада";
    if (L.todo.empty()) {
        L.job = 0; L.open = L.jobOpen && li != cur;
        say(TextFormat("%s переставил «%s» по проекту: докупать ничего не пришлось%s", who, L.name.c_str(), sold ? TextFormat(", продано лишнего на %s ₽", fmtMoney(refund)) : ""), 7.0f);
    } else
        say(TextFormat("%s принял проект «%s»: заказано коробок %d, грузовиков %d, −%s ₽. Грузчики расставят всё сами", who, L.name.c_str(), (int)o.boxes.size(), trucks, fmtMoney(buy + fee - refund)), 8.0f);
    save();
    return true;
}

// ------------------------------------------------------------------ грузчики
// привезённая коробка: её содержимое помечается «на месте», лишнее остаётся коробкой на полу
void Shop::planDeliver(int li, const Crate& c, const P2* at) {
    if (li < 0 || li >= (int)lots.size()) return;
    Lot& L = lots[li];
    const int u = defs[c.def].units;
    int left = c.n;                                 // товар - штук, остальное - предметов
    for (Lot::Todo& t : L.todo) {
        if (left <= 0) break;
        if (t.st != 0 || t.it.def != c.def) continue;
        t.st = 1; left -= u > 0 ? u : 1;
    }
    left = std::max(left, 0);
    if (left > 0 && u > 0) fillPacks(li, c.def, left);      // обычный привоз: грузчики сразу досыпают начатые упаковки на полках
    if (left > 0 && u > 0) shelveNew(li, c.def, left);      // шаг 5.43: и ставят новые упаковки на свободные места полок
    if (left > 0) {                                 // остальное - коробкой на складской стеллаж, а если его нет - на пол
        Crate rest = c; rest.n = left; rest.h = 0;
        if (!rackSpot(li, rest)) {
            const int keep = cur;
            if (cur != li) setCurrent(li);
            const Premise& p = city->premises[li];
            P2 in = toL(p.door.x - p.n.x * 1.6f, p.door.z - p.n.z * 1.6f), q = in;
            if (at && li == keep) in = q = *at;         // там, куда грузчик её донёс
            const int kc = cur; cur = li;
            freeSpot(in, q);
            cur = kc;
            rest.x = q.x; rest.y = q.y; rest.ang = 0.3f * (float)L.crates.size();
            if (keep >= 0 && keep != li) setCurrent(keep);
        }
        L.crates.push_back(rest);
    }
    L.jobIdle = 0;
    planPlace(li);
}

// всё, что привезено и чьё основание уже стоит, встаёт на своё место
bool Shop::planPlace(int li) {
    Lot& L = lots[li];
    bool any = false;
    for (bool again = true; again;) {
        again = false;
        for (size_t k = 0; k < L.todo.size(); k++) {
            const Lot::Todo& t = L.todo[k];
            if (t.st != 1) continue;
            bool ok = t.it.host == 0;
            for (const PlacedItem& h : L.items) ok = ok || h.id == t.it.host;
            if (!ok) continue;
            L.items.push_back(t.it);
            L.todo.erase(L.todo.begin() + k);
            planPlaced++;
            any = again = true;
            break;
        }
    }
    if (any && li == cur && !planMode) { rebuildItemFx(); layoutStamp++; }
    return any;
}

static float segLen(const std::vector<V2>& p, int i) { return std::hypot(p[i + 1].x - p[i].x, p[i + 1].z - p[i].z); }

void Shop::planStep(float dt) {
    if (editor) return;                             // пока открыт редактор или чертёж, разгрузка ждёт: у редактора свой снимок предметов и коробок
    // грузовик с заказом по проекту стоит у магазина
    // грузчики работают на стройке по проекту и у управляющего (он принимает каждый привоз); без него игрок носит коробки сам
    // шаг 5.43: в обычном магазине разгружают нанятые грузчики (до трёх, у каждого своя скорость)
    const auto crew = [&](int li) { const Lot& Q = lots[li]; return std::max(crewCount(Q, 8), (Q.job || manager) ? LOADERS : 0); };
    const int tl = (truck.state == 2 && truck.lot >= 0 && truck.lot < (int)lots.size() && lots[truck.lot].state != 0 && crew(truck.lot) > 0) ? truck.lot : -1;
    const bool vis = tl >= 0 && tl == cur && !editor && !planMode;
    if (tl >= 0 && !vis) {                          // игрока рядом нет: коробка раз в секунду, без людей в кадре
        planT += dt;
        const float every = (lots[tl].job || manager) ? 1.0f : 3.0f / std::max(0.65f, crewSkill(tl, 8));
        if (planT > every && !truck.load.empty()) { planT = 0; Crate c = truck.load.back().c; truck.load.pop_back(); planDeliver(tl, c); }
    }
    // грузчики чужого или уже невидимого помещения доносят своё сразу
    for (size_t k = loaders.size(); k-- > 0;) {
        Loader& w = loaders[k];
        if (w.lot == cur && !editor && !planMode) continue;
        if (w.has) planDeliver(w.lot, w.box);
        loaders.erase(loaders.begin() + k);
    }
    if (vis) {
        int mine = 0;
        for (const Loader& w : loaders) mine += w.lot == tl;
        const V2 tail = {truck.pos.x - truck.hx * 4.0f, truck.pos.z - truck.hz * 4.0f};
        const int hired = crewCount(lots[tl], 8);
        for (; mine < crew(tl) && (int)truck.load.size() > mine; mine++) {
            Loader w; w.lot = tl; w.phase = 0; w.wait = 0.5f * mine;
            w.spd = mine < hired ? crewSpeed(crewTier(lots[tl], 8, mine)) : 1.0f;
            w.pos = {tail.x + truck.hz * 0.7f * (mine - 1), tail.z - truck.hx * 0.7f * (mine - 1)};
            w.dir = {truck.hx, truck.hz};
            w.in.sex = 0; w.in.look = 9001u + 613u * (unsigned)mine + 37u * (unsigned)tl; w.in.prop = 3;
            w.in.clip = w.in.clip2 = ppl::CLIP_IDLE; w.in.blend = 1;
            loaders.push_back(w);
        }
    }
    for (size_t k = loaders.size(); k-- > 0;) {
        Loader& w = loaders[k];
        const Premise& p = city->premises[w.lot];
        Lot& L = lots[w.lot];
        const bool truckHere = truck.state == 2 && truck.lot == w.lot;
        const V2 tail = {truck.pos.x - truck.hx * 4.0f, truck.pos.z - truck.hz * 4.0f};
        int clip = ppl::CLIP_IDLE; float rate = 1.0f;
        if (w.phase == 0) {                          // у кузова: взять следующую коробку
            w.wait -= dt;
            if (truckHere && !truck.load.empty() && w.wait <= 0) {
                w.box = truck.load.back().c; truck.load.pop_back(); w.has = true;
                P2 tgt = toL(p.door.x - p.n.x * 2.0f, p.door.z - p.n.z * 2.0f);
                bool found = false, haveStand = false;
                P2 stand = tgt;
                for (const Lot::Todo& t : L.todo) if (t.st == 0 && t.it.def == w.box.def) { tgt = {t.it.x, t.it.y}; found = true; break; }
                if (!found && !(planMode && w.lot == cur)) {
                    // шаг 5.43: товар несут к его полке, лишнее - на складской стеллаж
                    if (defs[w.box.def].units > 0 && shelfSpot(w.lot, w.box.def, tgt, stand)) { found = haveStand = true; }
                    else {
                        for (const PlacedItem& it : L.items) if (it.def == w.box.def && defs[it.def].units > 0 && qtyOf(it) < defs[it.def].units) { tgt = {it.x, it.y}; found = true; break; }
                        Crate probe = w.box;
                        if (!found && rackSpot(w.lot, probe)) { tgt = {probe.x, probe.y}; found = true; }
                    }
                }
                if (found && !haveStand) haveStand = shelfSpot(w.lot, -1, tgt, stand);
                const V2 dOut = {p.door.x + p.n.x * 1.1f, p.door.z + p.n.z * 1.1f}, dIn = {p.door.x - p.n.x * 1.1f, p.door.z - p.n.z * 1.1f};
                V2 tw = toW(tgt);
                const float dl = std::hypot(tw.x - dIn.x, tw.z - dIn.z);
                if (dl > 1.3f) { tw.x -= (tw.x - dIn.x) / dl * 0.75f; tw.z -= (tw.z - dIn.z) / dl * 0.75f; }     // встаёт перед местом, а не в нём
                w.path = {w.pos, dOut, dIn};
                std::vector<P2> nav;                 // по залу - в обход стен и мебели, а не по прямой
                if (navPath(w.lot, toL(dIn.x, dIn.z), haveStand ? stand : toL(tw.x, tw.z), nav)) { for (const P2& q : nav) w.path.push_back(toW(q)); planNav++; }
                else { w.path.push_back(tw); planStraight++; }
                w.seg = 0; w.s = 0; w.phase = 1;
            } else if (!truckHere || truck.load.empty()) {
                if (w.wait < -1.5f) { loaders.erase(loaders.begin() + k); continue; }      // работа кончилась: уезжают с грузовиком
            }
        } else if (w.phase == 1 || w.phase == 3) {    // идёт с коробкой / возвращается
            const float lsp = LOADER_SPEED * w.spd * (w.has ? 0.8f : 1.0f);      // с коробкой - медленнее
            clip = ppl::CLIP_WALK; rate = lsp / ppl::walkSpeed(0);
            float step = lsp * dt;
            while (step > 0 && w.seg + 1 < (int)w.path.size()) {
                const float len = std::max(0.01f, segLen(w.path, w.seg));
                const float left = len - w.s;
                if (step < left) { w.s += step; step = 0; }
                else { step -= left; w.seg++; w.s = 0; }
            }
            if (w.seg + 1 >= (int)w.path.size()) {
                w.pos = w.path.back();
                if (w.phase == 1) { w.phase = 2; w.wait = 0.7f; }
                else { w.phase = 0; w.wait = 0.3f; w.dir = {truck.hx, truck.hz}; }
            } else {
                const V2 a = w.path[w.seg], b = w.path[w.seg + 1];
                const float len = std::max(0.01f, segLen(w.path, w.seg)), f = w.s / len;
                w.pos = {a.x + (b.x - a.x) * f, a.z + (b.z - a.z) * f};
                w.dir = {(b.x - a.x) / len, (b.z - a.z) / len};
            }
        } else if (w.phase == 2) {                   // ставит на место
            clip = ppl::CLIP_TAKE;
            w.wait -= dt;
            if (w.wait <= 0) {
                if (w.has) {
                    const P2 here = toL(w.pos.x, w.pos.z);
                    planDeliver(w.lot, w.box, w.lot == cur ? &here : nullptr); w.has = false;
                    if (w.lot == cur && inside) snd::play(snd::DOOR_CLOSE, 0.25f);
                    bool more = truckHere && !truck.load.empty();
                    for (const Loader& o : loaders) more = more || o.has;
                    if (!more && !L.job) say("Грузчики занесли весь привоз в магазин", 4.0f);
                }
                std::vector<V2> back(w.path.rbegin(), w.path.rend());
                back.back() = truckHere ? V2{tail.x, tail.z} : back.back();
                w.path = back; w.seg = 0; w.s = 0; w.phase = 3;
            }
        }
        // анимация и место в кадре
        ppl::Inst& in = w.in;
        if (in.clip2 != clip) {
            if (in.blend >= 0.5f) { in.clip = in.clip2; in.t = in.t2; }
            in.clip2 = clip; in.t2 = 0; in.blend = 0;
        }
        in.t += dt * rate; in.t2 += dt * rate;
        in.blend = std::min(1.0f, in.blend + dt / 0.2f);
        w.in2 = w.lot == cur && insidePoly(toL(w.pos.x, w.pos.z), 0.0f);
        in.pos = {w.pos.x, w.in2 ? FY : 0.0f, w.pos.z};
        in.inside = w.in2;
        in.carry = w.has ? 1 : 0;                    // шаг 5.43: коробку держат на согнутых руках
        in.ang = std::atan2(w.dir.x, w.dir.z);
    }
    // конец стройки и запасной ход, если что-то не доехало
    for (size_t i = 0; i < lots.size(); i++) {
        Lot& L = lots[i];
        if (!L.job) continue;
        if (L.todo.empty()) {
            bool busy = false;
            for (const Loader& w : loaders) busy = busy || (w.lot == (int)i && w.has);
            if (busy) continue;
            L.job = 0;
            const bool here = (int)i == cur;
            if (!here && (L.jobOpen || manager)) L.open = true;
            say(TextFormat(here ? "Грузчики закончили: «%s» обставлен по проекту. Откройте магазин (O)" : "Грузчики закончили: «%s» обставлен по проекту", L.name.c_str()), 7.0f);
            save();
            continue;
        }
        bool pending = truck.lot == (int)i && truck.state != 0 && truck.state != 3;
        for (const Order& o : orders) pending = pending || o.lot == (int)i;
        for (const Loader& w : loaders) pending = pending || (w.lot == (int)i && w.has);
        if (pending) { L.jobIdle = 0; continue; }
        L.jobIdle += dt;
        if (L.jobIdle < 4.0f) continue;
        L.jobIdle = 0;
        // сначала коробки, которые уже лежат в магазине (игрок мог забрать их из кузова сам)
        bool took = false;
        for (size_t c = 0; c < L.crates.size() && !took; c++) {
            bool want = false;
            for (const Lot::Todo& t : L.todo) want = want || (t.st == 0 && t.it.def == L.crates[c].def);
            if (!want) continue;
            Crate cr = L.crates[c];
            L.crates.erase(L.crates.begin() + c);
            planDeliver((int)i, cr);
            took = true;
        }
        if (took) continue;
        Order o; o.lot = (int)i; o.eta = 6.0f;      // чего-то всё ещё нет: довозят без доплаты
        std::map<int, int> packs;
        for (const Lot::Todo& t : L.todo) {
            if (t.st != 0) continue;
            if (defs[t.it.def].units > 0) packs[t.it.def]++; else { Crate c; c.def = t.it.def; c.n = 1; o.boxes.push_back(c); }
        }
        for (const auto& kv : packs) for (const Crate& c : boxesFor(kv.first, kv.second)) o.boxes.push_back(c);
        if (o.boxes.empty()) {                       // всё привезено, но основания нет (его убрали вручную): ставим как есть
            for (Lot::Todo& t : L.todo) { t.it.host = 0; t.st = 1; }
            planPlace((int)i);
        } else { pushOrderSplit(o); say("По проекту не хватает коробок — их довезут", 4.0f); }
    }
}

void Shop::planCollect(std::vector<ppl::Inst>& out) const {
    if (editor || planMode) return;
    for (const Loader& w : loaders) out.push_back(w.in);
}

void Shop::planSubmit() {
    if (editor || boxModel < 0) return;
    auto box = [&](Vector3 at, V2 dir, int def, bool in2) {
        const float s = std::min(crateScale(def), 1.25f) * 0.8f;
        Matrix m = MatrixScale(s, s, s);
        Matrix r = MatrixIdentity();
        r.m0 = dir.z; r.m2 = -dir.x; r.m8 = dir.x; r.m10 = dir.z;
        m = MatrixMultiply(m, r);
        m.m12 = at.x + dir.x * 0.43f; m.m13 = at.y + 0.99f; m.m14 = at.z + dir.z * 0.43f;
        if (in2) mdl::dynAdd(boxModel, m); else mdl::dynAddOut(boxModel, m);
    };
    for (const Loader& w : loaders)
        if (w.has) box({w.pos.x, w.in2 ? FY : 0.0f, w.pos.z}, w.dir, w.box.def, w.in2);
    Vector3 hp; V2 hd; int hdef = 0;                 // шаг 5.43: работник зала тоже несёт коробку в руках
    if (handBox(hp, hd, hdef)) box(hp, hd, hdef, true);
}

// ------------------------------------------------------------------ приложение «Проект» на компьютере
// маленький чертёж: контур помещения, стены, вход и предметы прямоугольниками
void Shop::planPreview(Rectangle r, int li) const {
    DrawRectangleRec(r, {16, 44, 82, 255});
    for (float gx = r.x + 20; gx < r.x + r.width; gx += 20) DrawLineEx({gx, r.y}, {gx, r.y + r.height}, 1, {255, 255, 255, (unsigned char)(((int)((gx - r.x) / 20) % 5 == 0) ? 22 : 9)});
    for (float gy = r.y + 20; gy < r.y + r.height; gy += 20) DrawLineEx({r.x, gy}, {r.x + r.width, gy}, 1, {255, 255, 255, (unsigned char)(((int)((gy - r.y) / 20) % 5 == 0) ? 22 : 9)});
    if (li != cur || lp.size() < 3) return;
    const Lot& L = lots[li];
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const P2& q : lp) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); }
    const float sx = (-fr.ex.x * fr.ey.z + fr.ex.z * fr.ey.x) >= 0 ? 1.0f : -1.0f;       // как в редакторе: ось ey вверх
    const float k = std::min((r.width - 36) / std::max(1.0f, x1 - x0), (r.height - 36) / std::max(1.0f, y1 - y0));
    const float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    auto S = [&](P2 q) { return Vector2{r.x + r.width / 2 + (q.x - cx) * k * sx, r.y + r.height / 2 - (q.y - cy) * k}; };
    // пол
    for (size_t i = 1; i + 1 < lp.size(); i++) {
        Vector2 a = S(lp[0]), b = S(lp[i]), c = S(lp[i + 1]);
        DrawTriangle(a, b, c, {30, 66, 116, 255}); DrawTriangle(a, c, b, {30, 66, 116, 255});
    }
    auto box = [&](const PlacedItem& it, Color fill, Color line, float th) {
        Obb b = obbOf(it);
        P2 v = {-b.u.y, b.u.x};
        Vector2 q[4];
        const float su[4] = {-1, 1, 1, -1}, sv[4] = {-1, -1, 1, 1};
        for (int c = 0; c < 4; c++) q[c] = S({b.c.x + b.u.x * b.hu * su[c] + v.x * b.hv * sv[c], b.c.y + b.u.y * b.hu * su[c] + v.y * b.hv * sv[c]});
        if (fill.a) { DrawTriangle(q[0], q[1], q[2], fill); DrawTriangle(q[0], q[2], q[1], fill); DrawTriangle(q[0], q[2], q[3], fill); DrawTriangle(q[0], q[3], q[2], fill); }
        quadLines(q[0], q[1], q[2], q[3], th, line);
    };
    auto drawItem = [&](const PlacedItem& it, bool ghost) {
        const ItemDef& D = defs[it.def];
        Color f, l;
        if (D.units > 0) { f = {90, 210, 130, 230}; l = {190, 255, 210, 255}; }
        else if (D.kind == 2) { f = {240, 170, 70, 220}; l = {255, 220, 160, 255}; }
        else if (D.kind == 3) { f = {0, 0, 0, 0}; l = {250, 235, 130, 200}; }
        else if (D.kind == 1) { f = {190, 130, 230, 220}; l = {235, 205, 255, 255}; }
        else { f = {96, 160, 230, 235}; l = {210, 232, 255, 255}; }
        if (ghost) { f.a = (unsigned char)(f.a / 4); l.a = 170; }
        box(it, f, l, D.units > 0 ? 1.0f : 1.6f);
    };
    const bool hasBlue = !L.blue.empty() || L.job;
    // сначала то, что на полу, потом мелкое и товар поверх
    for (int pass = 0; pass < 2; pass++) {
        if (L.job) {
            for (const PlacedItem& it : L.items) if ((defs[it.def].kind != 0) == (pass == 1)) drawItem(it, false);
            for (const Lot::Todo& t : L.todo) if ((defs[t.it.def].kind != 0) == (pass == 1)) drawItem(t.it, true);
        } else
            for (const PlacedItem& it : (hasBlue ? L.blue : L.items)) if ((defs[it.def].kind != 0) == (pass == 1)) drawItem(it, !hasBlue);
    }
    // стены и вход
    for (const Wall& w : L.walls) DrawLineEx(S({w.ax, w.ay}), S({w.bx, w.by}), w.outer ? 4.0f : 3.0f, {235, 244, 255, 255});
    const Premise& p = city->premises[li];
    P2 d = toL(p.door.x, p.door.z), dn = toL(p.door.x + p.n.x, p.door.z + p.n.z);
    Vector2 ds = S(d), dns = S(dn);
    Vector2 nd = {dns.x - ds.x, dns.y - ds.y};
    const float nl = std::max(0.001f, std::hypot(nd.x, nd.y));
    nd = {nd.x / nl, nd.y / nl};
    DrawLineEx({ds.x - nd.y * 0.55f * k, ds.y + nd.x * 0.55f * k}, {ds.x + nd.y * 0.55f * k, ds.y - nd.x * 0.55f * k}, 6.0f, {110, 235, 150, 255});
    uiTextC("вход", ds.x + nd.x * 14, ds.y + nd.y * 14, 11.5f, {150, 245, 180, 255}, true);
    // масштабная линейка
    DrawLineEx({r.x + 14, r.y + r.height - 14}, {r.x + 14 + k, r.y + r.height - 14}, 2.0f, {255, 255, 255, 200});
    uiText("1 м", r.x + 18 + k, r.y + r.height - 22, 11.5f, {220, 232, 245, 255});
}

void Shop::drawPlanApp(int SW, int SH) {
    using namespace ui;
    Lot& L = lots[cur];
    DrawRectangle(0, 0, SW, SH, {6, 10, 18, 200});
    float w = std::min(940.0f, SW - 24.0f), h = std::min(580.0f, SH - 24.0f), x = (SW - w) / 2, y = (SH - h) / 2;
    window({x, y, w, h}, "Проект магазина", TextFormat("%s · %s ₽ · %s", L.name.c_str(), fmtMoney(money), clockText().c_str()), {30, 96, 168, 255});
    if (btn({x + w - 124, y + 6, 116, 30}, "Назад (Esc)", C_DARK, 13)) { pc = 1; save(); return; }
    const float pw = std::min(430.0f, w * 0.47f);
    Rectangle pr = {x + 14, y + 54, pw, h - 54 - 54};
    card({pr.x - 2, pr.y - 2, pr.width + 4, pr.height + 4}, {10, 26, 50, 255});
    planPreview(pr, cur);
    const bool hasBlue = !L.blue.empty();
    uiText(L.job ? "Идёт стройка: бледным — то, что ещё везут" : hasBlue ? "Чертёж проекта" : "Чертежа пока нет — показано, что стоит сейчас", pr.x + 10, pr.y + 8, 13.5f, {200, 226, 255, 255}, true);
    // легенда
    {
        struct Lg { const char* t; Color c; };
        const Lg lg[4] = {{"оборудование", {96, 160, 230, 255}}, {"товар", {90, 210, 130, 255}}, {"декор", {190, 130, 230, 255}}, {"на стене", {240, 170, 70, 255}}};
        float lx = pr.x + 2;
        for (const Lg& g : lg) {
            DrawRectangleRounded({lx, pr.y + pr.height + 14, 14, 14}, 0.3f, 4, g.c);
            uiText(g.t, lx + 20, pr.y + pr.height + 13, 12.5f, C_DIM);
            lx += 30 + uiMeasure(g.t, 12.5f).x + 8;
        }
    }
    float cx = pr.x + pr.width + 18, cy = y + 54, cw = x + w - 14 - cx;
    const PlanSum s = planSummary(cur);
    if (L.job) {
        const int done = L.jobTotal - (int)L.todo.size();
        card({cx, cy, cw, 150}, C_CARD);
        uiText("Стройка по проекту", cx + 14, cy + 10, 18, WHITE, true);
        int ord = 0, boxes = 0;
        for (const Order& o : orders) if (o.lot == cur) { ord++; boxes += (int)o.boxes.size(); }
        const bool tr = truck.lot == cur && truck.state != 0;
        uiText(TextFormat("Поставлено %d из %d", done, L.jobTotal), cx + 14, cy + 40, 15, C_GOOD, true);
        progress({cx + 14, cy + 66, cw - 28, 14}, L.jobTotal ? (float)done / L.jobTotal : 1.0f, {90, 200, 130, 255});
        uiText(tr ? (truck.state == 2 ? TextFormat("Грузовик у входа: в кузове коробок %d — грузчики носят", (int)truck.load.size()) : truck.state == 1 ? "Грузовик подъезжает к магазину" : "Грузовик уезжает")
                  : ord ? "Заказ оплачен: грузовик в пути" : "Грузчики заканчивают", cx + 14, cy + 92, 13.5f, C_WARN);
        uiText(ord ? TextFormat("Ещё в пути: грузовиков %d, коробок %d", ord, boxes) : "Больше грузовиков не ждём", cx + 14, cy + 114, 13, C_DIM);
        cy += 166;
        uiText("Пока идёт стройка, чертёж закрыт. Магазин закрыт для покупателей:", cx, cy, 13, C_DIM);
        uiText("когда грузчики закончат, откройте его клавишей O.", cx, cy + 18, 13, C_DIM);
    } else {
        card({cx, cy, cw, 208}, C_CARD);
        uiText("Смета", cx + 14, cy + 10, 18, WHITE, true);
        const float rx = cx + cw - 14;
        auto row = [&](float yy, const char* a, const char* b, Color c, bool bold = false) {
            uiText(a, cx + 14, yy, 14, bold ? WHITE : C_DIM, bold);
            uiText(b, rx - uiMeasure(b, 14, true).x, yy, 14, c, true);
        };
        if (!hasBlue) {
            uiText("Чертежа ещё нет. Откройте чертёж и наметьте,", cx + 14, cy + 44, 14, C_DIM);
            uiText("что где будет стоять: стеллажи, товар на них,", cx + 14, cy + 64, 14, C_DIM);
            uiText("холодильники, касса, декор. Денег это не стоит.", cx + 14, cy + 84, 14, C_DIM);
        } else {
            row(cy + 42, TextFormat("В проекте предметов: %d · уже есть %d", s.items, s.keep), "", C_DIM);
            row(cy + 66, TextFormat("Докупить: оборудование %d, упаковок товара %d", s.newEquip, s.newPacks), TextFormat("%s ₽", fmtMoney(s.buy)), WHITE);
            row(cy + 90, TextFormat(manager ? "Работа управляющего и грузчиков, %d %%" : "Наёмная бригада и грузчики, %d %%", feePct()), TextFormat("%s ₽", fmtMoney(s.fee)), WHITE);
            row(cy + 114, TextFormat("Лишнее продаётся за 70 %%: предметов %d", s.sell), TextFormat("+%s ₽", fmtMoney(s.refund)), C_GOOD);
            DrawRectangle((int)cx + 14, (int)cy + 140, (int)cw - 28, 1, {255, 255, 255, 40});
            row(cy + 148, "Итого", TextFormat("%s%s ₽", s.total < 0 ? "+" : "", fmtMoney(s.total < 0 ? -s.total : s.total)), s.total > money ? C_BAD : C_GOOD, true);
            row(cy + 174, TextFormat("Коробок %d · грузовиков %d", s.boxes, s.trucks), s.total > money ? "не хватает денег" : "", C_BAD);
        }
        cy += 222;
        const float bw = (cw - 10) / 2;
        if (btn({cx, cy, cw, 44}, hasBlue ? "Открыть чертёж" : "Нарисовать чертёж", C_BLUE, 17)) { planOpen(); return; }
        cy += 54;
        if (btn({cx, cy, bw, 34}, "Взять то, что стоит сейчас", C_NEUTRAL, 13)) { planCopyCurrent(cur); say("В чертёж скопирована нынешняя обстановка", 3.5f); }
        if (btn({cx + bw + 10, cy, bw, 34}, "Очистить чертёж", C_NEUTRAL, 13, hasBlue)) { planClear(cur); say("Чертёж очищен: в нём остался только компьютер", 3.5f); }
        cy += 46;
        if (btn({cx, cy, cw, 48}, manager ? "Отдать управляющему в работу" : "Отдать бригаде в работу", C_GREEN, 17, hasBlue && s.total <= money)) { if (planBuild(cur)) return; }
        cy += 60;
    }
    // как это работает
    const float hy = y + h - 104;
    if (cy < hy) {
        uiText("Как это работает", cx, hy, 14, WHITE, true);
        uiText("1. Чертёж: ставите предметы на план — ничего не покупается.", cx, hy + 22, 12.5f, C_DIM);
        uiText("2. Отдаёте в работу: недостающее заказывается и оплачивается.", cx, hy + 40, 12.5f, C_DIM);
        uiText("3. Приезжают грузовики, грузчики расставляют всё по чертежу.", cx, hy + 58, 12.5f, C_DIM);
        uiText("Компьютер остаётся в магазине при любой перестройке.", cx, hy + 76, 12.5f, {150, 205, 255, 255});
    }
}

// ------------------------------------------------------------------ автотест
// 1 - без игрока рядом (коробки заносятся по таймеру), 2 - с грузчиками в кадре, 3 - оставить стройку идти (для снимков)
bool Shop::planTest(int mode) {
    int bad = 0;
    auto chk = [&](bool ok, const char* what) { if (!ok) { bad++; printf("PLANTEST bad: %s\n", what); } };
    if (mode == 4) { ensureComputer(cur); const bool ok = planOpen(); printf("PLANTEST open=%d items=%d\n", (int)ok, cur >= 0 ? (int)lots[cur].items.size() : 0); return ok; }   // для снимка: открыть чертёж
    if (mode >= 5) manager = true;
    if (mode == 8) {                                 // после загрузки сохранения, сделанного посреди стройки (--plantest 3)
        int lj = -1;
        for (size_t i = 0; i < lots.size(); i++) if (lots[i].job) lj = (int)i;
        if (lj < 0) { printf("PLANTEST load: no job in save FAIL\n"); return false; }
        Lot& J = lots[lj];
        const int todo0 = (int)J.todo.size(), blue0 = (int)J.blue.size(), items0 = (int)J.items.size(), ord0 = (int)orders.size();
        cur = lj; setCurrent(lj);
        int steps = 0;
        for (; steps < 30000 && J.job; steps++) { truckStep(0.1f); planStep(0.1f); }
        std::string why;
        const bool ok = !J.job && J.todo.empty() && todo0 > 0 && blue0 == items0 + todo0 && (int)J.items.size() == blue0 && firstBadItem(&why) < 0;
        printf("PLANTEST load lot=%d blue=%d items=%d todo=%d orders=%d -> items=%d seconds=%.0f %s\n", lj, blue0, items0, todo0, ord0, (int)J.items.size(), steps * 0.1f, ok ? "PASS" : "FAIL");
        return ok;
    }
    int li = startLot >= 0 ? startLot : ownedLot();
    if (li < 0) { printf("PLANTEST no lot FAIL\n"); return false; }
    Lot& L = lots[li];
    const int keepCur = cur;
    cur = li; setCurrent(li);
    const int cd = defIndex("computer");
    auto countPc = [&](const std::vector<PlacedItem>& v) { int n = 0; for (const PlacedItem& it : v) n += it.def == cd; return n; };
    ensureComputer(li);
    cur = li; setCurrent(li);
    const std::vector<PlacedItem> orig = L.items;
    chk(countPc(orig) == 1, "в магазине есть компьютер");
    {                                               // компьютер нельзя продать и в обычном редакторе
        int pcId = 0, deskId = 0;
        for (const PlacedItem& it : L.items) if (it.def == cd) { pcId = it.id; deskId = it.host; }
        sellItem(pcId, 0.7f, true); if (deskId) sellItem(deskId, 0.7f, true);
        chk(L.items.size() == orig.size(), "компьютер и его стол не продаются");
        undo.clear();
    }
    money = 5000000;
    // чертёж = нынешняя обстановка; из самого магазина убираем два стеллажа с товаром и пару мелочей - их придётся довезти
    L.blue = orig;
    int removed = 0, shelves = 0;
    for (size_t k = 0; k < L.items.size() && shelves < 2;) {
        const PlacedItem it = L.items[k];
        const ItemDef& D = defs[it.def];
        bool kids = false;
        for (const PlacedItem& o : L.items) kids = kids || o.host == it.id;
        if (D.kind == 0 && kids && it.def != cd && !countPc({it})) {
            bool pcOn = false;
            for (const PlacedItem& o : L.items) pcOn = pcOn || (o.host == it.id && o.def == cd);
            if (pcOn) { k++; continue; }
            for (size_t q = L.items.size(); q-- > 0;) if (L.items[q].id == it.id || L.items[q].host == it.id) { L.items.erase(L.items.begin() + q); removed++; }
            shelves++;
            k = 0;
            continue;
        }
        k++;
    }
    chk(removed >= 3, "из магазина убрано оборудование с товаром");
    const PlanSum s0 = planSummary(li);
    chk(s0.items == (int)orig.size() && s0.newEquip + s0.newPacks == removed && s0.sell == 0 && s0.buy > 0, "смета: докупить ровно убранное");
    if (mode == 7) { money = 400000; printf("PLANTEST estimate buy=%lld fee=%lld boxes=%d\n", s0.buy, s0.fee, s0.boxes); return true; }   // для снимка сметы
    const long long m0 = money; const size_t ord0 = orders.size();
    if (mode == 1) cur = -1;                         // проект запускают, стоя не в этом магазине (экран управляющего)
    chk(planBuild(li), "проект принят в работу");
    chk(money == m0 - s0.total && s0.total == s0.buy + s0.fee, "списано по смете");
    chk(L.job == 1 && (int)L.todo.size() == removed && orders.size() > ord0, "заказ создан, товар ещё не появился");
    chk((int)L.items.size() == (int)orig.size() - removed, "до приезда грузовика в магазине только старое");
    chk(!L.open, "на время стройки магазин закрыт");
    save();
    {
        std::ifstream f(savePath); std::string ln; int nb = 0, nt = 0, nj = 0;
        while (std::getline(f, ln)) { nb += ln.rfind("bp ", 0) == 0; nt += ln.rfind("todo ", 0) == 0; nj += ln.rfind("job ", 0) == 0; }
        chk(nb == (int)orig.size() && nt == removed && nj == 1, "чертёж и стройка записаны в сохранение");
    }
    if (mode == 3 || mode == 5) {                    // для снимков: грузовик уже у входа, дальше всё идёт в игре
        for (int q = 0; q < 6000 && truck.state != 2; q++) truckStep(0.1f);
        printf("PLANTEST live truck=%d load=%d todo=%d\n", truck.state, (int)truck.load.size(), (int)L.todo.size());
        cur = keepCur >= 0 ? keepCur : li; setCurrent(cur);
        return true;
    }
    if (mode == 1) cur = -1;                         // игрока рядом нет
    int steps = 0, maxLoaders = 0, seenTruck = 0;
    for (; steps < 30000 && L.job; steps++) {
        truckStep(0.1f); planStep(0.1f);
        maxLoaders = std::max(maxLoaders, (int)loaders.size());
        seenTruck += truck.state == 2;
    }
    cur = li; setCurrent(li);
    chk(L.job == 0 && L.todo.empty(), "стройка закончена");
    chk(seenTruck > 0, "товар приехал на грузовике");
    chk(mode == 1 ? maxLoaders == 0 : maxLoaders >= 2, mode == 1 ? "без игрока грузчиков в кадре нет" : "грузчики носили коробки");
    chk(L.items.size() == orig.size(), "после стройки предметов столько же, сколько в чертеже");
    std::string why;
    chk(firstBadItem(&why) < 0, "все предметы стоят правильно");
    bool same = L.items.size() == orig.size();
    for (const PlacedItem& b : orig) {
        bool f = false;
        for (const PlacedItem& it : L.items) f = f || (it.id == b.id && it.def == b.def && it.host == b.host && std::fabs(it.x - b.x) < 1e-3f && std::fabs(it.y - b.y) < 1e-3f);
        same = same && f;
    }
    chk(same, "каждый предмет на своём месте по чертежу");
    chk(countPc(L.items) == 1, "компьютер на месте");
    const float secs = steps * 0.1f;
    // второй проект: чертёж почти пустой - лишнее продаётся, компьютер остаётся
    const long long m1 = money;
    planClear(li);
    const PlanSum s1 = planSummary(li);
    chk(s1.newEquip + s1.newPacks == 0 && s1.sell == (int)L.items.size() - (int)L.blue.size() && s1.refund > 0, "смета пустого проекта: только продажа");
    chk(planBuild(li) && L.job == 0, "пустой проект выполняется сразу");
    chk(money == m1 + s1.refund, "деньги за проданное возвращены");
    chk(countPc(L.items) == 1 && L.items.size() == L.blue.size(), "после перестройки компьютер остался");
    // чертёж в редакторе: предмет убирается из проекта без денег, настоящий магазин при этом не меняется
    {
        const std::vector<PlacedItem> realNow = L.items;
        L.blue = orig;
        const long long mA = money;
        inside = true;
        const bool opened = planOpen();
        chk(opened && planMode && editor && L.items.size() == orig.size() && planKeep.size() == realNow.size(), "чертёж открыт в редакторе");
        int goodsId = 0;
        for (const PlacedItem& it : L.items) if (defs[it.def].units > 0) { goodsId = it.id; break; }
        if (opened && goodsId) sellItem(goodsId, 0.7f, true);
        const PlanSum sp = planSummary(li);
        chk(sp.items == (int)orig.size() - 1, "смета видна прямо в редакторе чертежа");
        save();
        {
            std::ifstream f(savePath); std::string ln; int nb = 0, ni = 0;
            while (std::getline(f, ln)) { nb += ln.rfind("bp ", 0) == 0; ni += ln.rfind("item ", 0) == 0; }
            int realAll = 0; for (size_t q = 0; q < lots.size(); q++) realAll += (int)q == li ? (int)realNow.size() : (int)lots[q].items.size();
            chk(nb == (int)orig.size() - 1 && ni == realAll, "сохранение при открытом чертеже: настоящие предметы и чертёж не перепутаны");
        }
        const Premise& pp = city->premises[li];
        Vector3 pl = {pp.door.x - pp.n.x * 1.2f, 1.7f, pp.door.z - pp.n.z * 1.2f}; float yw = 0;
        if (opened) closeEditor(pl, yw);
        chk(!planMode && !editor && L.blue.size() == orig.size() - 1 && L.items.size() == realNow.size() && money == mA && pc == 10, "чертёж сохранён, магазин и деньги не тронуты");
        pc = 0;
    }
    // чертёж с ошибкой не принимается
    L.blue = orig;
    if (!L.blue.empty()) { for (PlacedItem& it : L.blue) if (defs[it.def].kind == 0 && it.def != cd && !it.host) { it.x += 500.0f; break; } }
    const long long m2 = money;
    chk(!planBuild(li) && money == m2 && L.job == 0, "чертёж с предметом вне помещения не принимается");
    printf("PLANTEST mode=%d lot=%d items=%d removed=%d boxes=%d trucks=%d cost=%lld seconds=%.0f loaders=%d refund=%lld bad=%d %s\n",
           mode, li, (int)orig.size(), removed, s0.boxes, s0.trucks, s0.total, secs, maxLoaders, s1.refund, bad, bad ? "FAIL" : "PASS");
    cur = keepCur; if (keepCur >= 0) setCurrent(keepCur);
    return bad == 0;
}
