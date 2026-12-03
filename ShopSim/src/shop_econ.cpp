// ShopSim - шаг 5.3: игровое время, аренда, уровень магазина, договоры с поставщиками, цены по товарам
#include "island.h"
#include "swiss.h"
#include "berlin.h"
#include <algorithm>
#include "shop_priv.h"
#include "plat.h"
#include "models.h"
#include "snd.h"

struct GroupInfo { const char* name; int lvl; int cost; const char* note; };
static const GroupInfo GROUPS[8] = {
    {"Продукты и напитки", 1, 0, ""},
    {"Бытовая химия", 2, 15000, ""},
    {"Канцтовары", 3, 25000, ""},
    {"Молочное и колбасы", 4, 40000, "нужна холодильная горка"},
    {"Мясо и заморозка", 5, 60000, "нужны холодильная горка и морозильный ларь"},
    {"Электроника", 6, 120000, "нужна витрина с замком"},
    {"Выпечка и уличная еда", 2, 20000, "нужны печь или микроволновка и витрина; шаурму и хот-доги готовят на станции"},
    {"Одежда и обувь", 3, 35000, "для вещей на плечиках нужно вешало"},
};
const StaffInfo STAFF[STAFF_N] = {
    {"Кассир / продавец", "чеки пробиваются быстро и без вас; в киоске сам отпускает товар в окно", 1300, 2},
    {"Работник зала", "сам раскладывает товар из коробок по начатым упаковкам", 1100, 2},
    {"Пекарь", "сам печёт и разогревает заготовки из коробок, выкладывает выпечку", 1500, 3},
    {"Повар", "сам готовит шаурму и хот-доги, пока на станции есть ингредиенты", 1600, 3},
    {"Охранник", "стоит у входа: красть решаются редко, а решившихся останавливает у двери", 1200, 2},      // шаг 5.25
    {"Уборщик", "вытирает пятна на полу: в чистый магазин заходят чаще, оценка не падает", 800, 1},        // шаг 5.36
    {"Шеф-повар", "готовит заказы на ресторанной плите; без него готовить приходится вам, стоя у плиты", 2600, 6},      // шаг 5.38
    {"Официант", "принимает заказы и носит блюда; большому залу нужны двое-трое", 1500, 6},
    {"Грузчик", "разгружает грузовик, носит коробки в магазин в обход стен и выкладывает товар на полки", 1000, 1},      // шаг 5.43
};

// ------------------------------------------------------------------ шаг 5.43: люди на должностях
static const float TIER_PAY[3] = {0.7f, 1.0f, 1.5f}, TIER_SPD[3] = {0.65f, 1.0f, 1.45f};
int Shop::crewCount(const Lot& L, int who) const {
    if (who < 0 || who >= STAFF_N || !(L.staff & (1u << who))) return 0;
    if (who == 7) return std::clamp(L.waiters, 1, 3);
    return std::clamp((int)L.crewN[who], 1, 3);
}
int Shop::crewTier(const Lot& L, int who, int i) const { return (who >= 0 && who < STAFF_N && i >= 0 && i < (int)L.crewN[who] && i < 3) ? std::min((int)L.crewQ[who][i], 2) : 1; }
int Shop::crewWage(int who, int tier) const { return (int)std::lround(STAFF[std::clamp(who, 0, STAFF_N - 1)].wage * TIER_PAY[std::clamp(tier, 0, 2)] / 50.0) * 50; }
float Shop::crewSpeed(int tier) const { return TIER_SPD[std::clamp(tier, 0, 2)]; }
float Shop::crewSkill(int lot, int who) const {
    if (lot < 0 || lot >= (int)lots.size()) return 0;
    const Lot& L = lots[lot];
    float s = 0;
    for (int i = 0, n = crewCount(L, who); i < n; i++) s += TIER_SPD[crewTier(L, who, i)];
    return s;
}
void Shop::crewFix(Lot& L) {
    for (int k = 0; k < STAFF_N; k++) {
        if (!(L.staff & (1u << k))) { L.crewN[k] = 0; continue; }
        const int want = k == 7 ? std::clamp(L.waiters, 1, 3) : std::clamp((int)L.crewN[k], 1, 3);
        for (int i = L.crewN[k]; i < want; i++) L.crewQ[k][i] = 1;       // нанятые до этой версии - «опытные»
        L.crewN[k] = (unsigned char)want;
    }
}
// уровень влияет на темп у кассира, работника зала, уборщика и грузчика; этих (и официантов) может быть до трёх
bool Shop::crewTiered(int who) const { return who == 0 || who == 1 || who == 5 || who == 8; }
int Shop::crewCap(int who) const { return (crewTiered(who) || who == 7) ? 3 : 1; }
bool Shop::hireTier(int lot, int who, int tier) {
    if (lot < 0 || lot >= (int)lots.size() || who < 0 || who >= STAFF_N || lots[lot].state == 0) return false;
    Lot& L = lots[lot];
    tier = crewTiered(who) ? std::clamp(tier, 0, 2) : 1;
    crewFix(L);
    if (level() < STAFF[who].lvl) { say(TextFormat("%s: доступно с уровня %d", STAFF[who].name, STAFF[who].lvl), 4.0f); return false; }
    if ((int)L.crewN[who] >= crewCap(who)) { say(crewCap(who) > 1 ? "На этой должности уже трое — больше в один магазин не берут" : "На этой должности работает один человек", 4.0f); return false; }
    const int wage = crewWage(who, tier);
    if (money < wage) { say("Не хватает денег на первую зарплату", 4.0f); return false; }
    money -= wage; dayBuy += wage;           // первый день оплачивается сразу
    L.crewQ[who][L.crewN[who]] = (unsigned char)tier;
    L.crewN[who]++;
    L.staff |= 1u << who;
    if (who == 7) L.waiters = L.crewN[who];
    static const char* TN[3] = {"новичок", "опытный", "мастер"};
    say(TextFormat("%s (%s) принят на работу: %s ₽ в день", STAFF[who].name, TN[tier], fmtMoney(wage)), 5.0f);
    save();
    return true;
}
bool Shop::fireOne(int lot, int who, int idx) {
    if (lot < 0 || lot >= (int)lots.size() || who < 0 || who >= STAFF_N) return false;
    Lot& L = lots[lot];
    crewFix(L);
    if (idx < 0 || idx >= (int)L.crewN[who]) return false;
    for (int i = idx; i + 1 < (int)L.crewN[who]; i++) L.crewQ[who][i] = L.crewQ[who][i + 1];
    L.crewN[who]--;
    if (L.crewN[who] == 0) L.staff &= ~(1u << who);
    if (who == 7) L.waiters = std::max(1, (int)L.crewN[who]);
    say(TextFormat("%s уволен. Зарплата больше не начисляется", STAFF[who].name), 4.0f);
    save();
    return true;
}

// шаг 5.38: блюда ресторана. Продукты покупаются в момент готовки (себестоимость), склад для них не нужен.
const DishInfo DISHES[DISH_N] = {
    {"Борщ со сметаной", "resto_plate0", 90, 320, 14, 6, false, false},
    {"Стейк с картофелем", "resto_plate1", 260, 790, 22, 8, false, false},
    {"Салат овощной", "resto_plate2", 70, 290, 9, 6, false, false},
    {"Пицца «Маргарита»", "resto_plate3", 150, 560, 18, 7, false, false},
    {"Чизкейк", "resto_plate4", 80, 310, 6, 7, false, false},
    {"Кофе", "resto_plate5", 25, 170, 5, 6, true, false},
    {"Лимонад", "resto_plate6", 20, 150, 3, 6, true, false},                 // шаг 5.39
    {"Коктейль", "resto_plate7", 70, 390, 6, 7, true, true},                 // только с барной стойкой
};
int Shop::dishPrice(const Lot& L, int k) const { k = std::clamp(k, 0, DISH_N - 1); return (int)std::lround(DISHES[k].price * (1.0 + 0.1 * L.menuPr[k]) / 10.0) * 10; }
int Shop::groupLevel(int g) const { return GROUPS[std::clamp(g, 0, 7)].lvl; }

long long Shop::wagesPerDay() const {
    long long w = 0;
    for (const Lot& L : lots)
        if (L.state != 0)
        {
            for (int k = 0; k < STAFF_N; k++)          // шаг 5.43: у каждого человека свой оклад
                for (int i = 0, n = crewCount(L, k); i < n; i++) w += crewWage(k, crewTier(L, k, i));
        }
    if (manager) w += MGR_WAGE;
    return w;
}

// ------------------------------------------------------------------ шаг 5.31: управляющий сетью
int Shop::mgrLots() const {
    int n = 0;
    for (const Lot& L : lots) if (L.state != 0) n++;          // шаг 5.36: достаточно двух любых своих помещений
    return n;
}
bool Shop::hireManager() {
    if (manager) { manager = false; say("Управляющий уволен: закупки, приёмка товара и магазины без вас снова на вас", 6.0f); save(); return true; }
    if (!managerReady()) { say("Управляющий придёт, когда у вас будет два магазина (арендованных или купленных)", 6.0f); return false; }
    if (money < MGR_PRICE) { say(TextFormat("На управляющего не хватает денег: нужно %s ₽", fmtMoney(MGR_PRICE)), 4.0f); return false; }
    money -= MGR_PRICE; manager = true; mgrT = 0;
    say(TextFormat("Управляющий нанят: −%s ₽ и %s ₽ в день. Он нанимает людей, заказывает товар и строит магазины по вашим проектам («Проект» на компьютере)", fmtMoney(MGR_PRICE), fmtMoney(MGR_WAGE)), 8.0f);
    save();
    return true;
}
// Раз в несколько секунд управляющий смотрит на магазин, который сейчас работает: держит кассира и работника зала,
// дозаказывает товар, когда полки пустеют, и переносит коробки из приехавшего грузовика в магазин.
void Shop::managerStep(float dt) {
    if (!manager || editor) return;
    mgrT += dt;
    // шаг 5.40: привоз больше не оказывается в магазине сам - коробки из грузовика носят грузчики (planStep)
    if (mgrT < 6.0f) return;
    mgrT = 0;
    for (size_t i = 0; i < lots.size(); i++) {       // шаг 5.36: управляющий ведёт все магазины, а не только тот, где стоит игрок
        Lot& Li = lots[i];
        if (Li.state == 0 || Li.items.size() < 6) continue;
        for (int k : {0, 1, 5, 4, 6, 7}) {           // кассир, работник зала, уборщик, охранник; в ресторане - шеф-повар, официант, уборщик
            if (Li.biz == 1 ? (k != 5 && k != 6 && k != 7) : k > 5) continue;
            if (!(Li.staff & (1u << k)) && level() >= STAFF[k].lvl && money >= STAFF[k].wage * 4 + 20000) { hire((int)i, k); return; }
        }
        if ((int)i != cur && !Li.job) { if (Li.avgRev <= 0) mgrEstimate((int)i); Li.open = true; }    // на время стройки магазин закрыт
    }
    // шаг 5.43: товар заказывается в каждый магазин сети, а не только в тот, где стоит игрок: когда какой-то товар
    // кончился совсем или полки опустели на четверть. Один заказ за подход; на магазин - не больше одного заказа в пути
    mgrNoMoneyT = std::max(0.0f, mgrNoMoneyT - 6.0f);
    if (pc != 0) return;
    for (size_t i = 0; i < lots.size(); i++) {
        const Lot& Li = lots[i];
        if (Li.state == 0 || Li.job || Li.biz == 1 || Li.items.size() < 6) continue;
        bool pending = truck.state != 0 && truck.lot == (int)i;
        for (const Order& o : orders) pending = pending || o.lot == (int)i;
        if (pending) continue;
        bool soldOut = false;
        const long long need = restockPlanFor((int)i, nullptr, &soldOut);
        if (need <= 0) continue;
        long long full = 0;
        for (const PlacedItem& it : Li.items) if (defs[it.def].units > 0 && !defs[it.def].made) full += defs[it.def].price;
        if (!soldOut && need * 4 < full) continue;
        if (orderFor((int)i, true)) return;
    }
}

// шаг 5.36: оценка обычного дня для магазина, в котором игрок сам ещё не торговал (по проходимости и площади)
void Shop::mgrEstimate(int lot) {
    Lot& L = lots[lot];
    const Premise& pr = city->premises[lot];
    if (L.biz == 1) {                                // шаг 5.39: ресторан - по числу мест и меню (счёт на компанию, а не чек покупателя)
        int seats = 0, stoves = 0; bool bar = false;
        for (const PlacedItem& it : L.items) { const ItemDef& D = defs[it.def]; seats += D.seats; stoves += D.stove ? 1 : 0; bar = bar || D.id == "resto_bar"; if (D.id == "bar_stool") seats++; }
        float food = 0, foodC = 0, drink = 0, drinkC = 0; int nf = 0, nd = 0;
        const int lv = level();
        for (int k = 0; k < DISH_N; k++) {
            const DishInfo& D = DISHES[k];
            if (!((L.menu >> k) & 1u) || lv < D.lvl || (D.bar && !bar)) continue;
            if (!stoves && !(D.drink || k == 4)) continue;
            if (D.drink) { drink += dishPrice(L, k); drinkC += D.cost; nd++; } else { food += dishPrice(L, k); foodC += D.cost; nf++; }
        }
        if (nf) { food /= nf; foodC /= nf; }
        if (nd) { drink /= nd; drinkC /= nd; }
        float per = nf ? food + 0.5f * drink : drink, perC = nf ? foodC + 0.5f * drinkC : drinkC;      // на одного гостя
        int ch = (!seats || per <= 0 || (!stoves && !bar)) ? 0 : (int)std::clamp(seats * 1.7f * std::clamp(pr.traffic / 60.0f, 0.5f, 1.3f), 6.0f, 150.0f);   // компаний за день
        if (!(L.staff & 128u)) ch = ch * 7 / 10;     // без официанта зал обслуживается медленнее
        L.avgChecks = ch; L.avgRev = (long long)(ch * 2.3f * per); L.avgCogs = (long long)(ch * 2.3f * perC);
        return;
    }
    int ch = (int)std::clamp(40.0f + pr.traffic * 1.2f + std::min(pr.area, 300.0f) * 0.35f, 40.0f, 300.0f);
    ch = (int)(ch * std::min(1.0f, L.items.size() / 40.0f + 0.35f));
    L.avgChecks = ch; L.avgRev = (long long)ch * 620; L.avgCogs = L.avgRev * 72 / 100;
}

// Только для автотестов и снимков (в игре управляющий строит по чертежу игрока, см. shop_plan.cpp). Обстановка «под ключ»: стеллажи вдоль стен, касса, товар на полках; старое оборудование уходит за полцены.
bool Shop::mgrFurnish(int i) {
    if (!manager) { say("Сначала наймите управляющего", 4.0f); return false; }
    if (i < 0 || i >= (int)lots.size() || lots[i].state == 0 || cur < 0) return false;
    Lot& L = lots[i];
    auto worth = [&](const std::vector<PlacedItem>& v) {
        long long c = 0;
        for (const PlacedItem& it : v) { const ItemDef& D = defs[it.def]; c += D.units > 0 ? (long long)D.price * qtyOf(it) / D.units : D.price; }
        return c;
    };
    if (i == cur) simClear();
    std::vector<PlacedItem> old = L.items; int oldNext = L.nextId;
    long long refund = worth(old) / 2;
    static const float K[3] = {0.40f, 0.70f, 1.0f};
    int keep = cur;
    cur = i; setCurrent(i);
    demoShelfK = K[std::clamp(L.plan, 0, 2)];
    int n = L.biz == 1 ? demoResto() : demoItems();
    demoShelfK = 1.0f;
    long long cost = worth(L.items) * 108 / 100 - refund;        // 8 % - работа грузчиков
    cost = std::max(0LL, cost / 100 * 100);
    bool ok = n > 0 && money >= cost;
    if (!ok) { L.items = old; L.nextId = oldNext; }
    cur = keep; setCurrent(keep);
    rebuild();
    if (!ok) { say(n > 0 ? TextFormat("На обстановку «%s» нужно %s ₽ — не хватает денег", L.name.c_str(), fmtMoney(cost)) : "Обставить это помещение не получилось", 5.0f); return false; }
    money -= cost;
    std::string who;
    if (L.biz == 1) {
        for (int k : {6, 7, 5}) if (!(L.staff & (1u << k)) && level() >= STAFF[k].lvl) { L.staff |= 1u << k; who += (who.empty() ? "" : ", "); who += k == 6 ? "шеф-повар" : k == 7 ? "официант" : "уборщик"; }
    } else
    for (int k : {0, 1, 5}) if (!(L.staff & (1u << k)) && level() >= STAFF[k].lvl) { L.staff |= 1u << k; who += (who.empty() ? "" : ", "); who += k == 0 ? "продавец" : k == 1 ? "работник зала" : "уборщик"; }
    if (i != cur) { mgrEstimate(i); L.open = true; }
    save();
    say(TextFormat("Управляющий обставил «%s»: предметов %d, −%s ₽%s%s", L.name.c_str(), n, fmtMoney(cost), who.empty() ? "" : ". Наняты: ", who.c_str()), 7.0f);
    return true;
}

// ------------------------------------------------------------------ шаг 5.36: уборка магазина
// Покупатели приносят грязь: на полу появляются пятна (до 30). Чем их больше, тем реже заходят покупатели и тем ниже оценка.
// Пятно вытирается клавишей V (на телефоне - кнопкой), когда игрок стоит рядом; уборщик вытирает по пятну раз в несколько секунд.
void Shop::dirtAdd(int lot, float a) {
    if (lot < 0 || lot >= (int)lots.size() || lot != cur || lp.size() < 3) return;
    Lot& L = lots[lot];
    L.dirtAcc += a;
    if (L.dirtAcc < 1.0f) return;
    L.dirtAcc = 0;
    if ((int)L.dirt.size() >= DIRT_MAX) return;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const P2& q : lp) { x0 = std::min(x0, q.x); y0 = std::min(y0, q.y); x1 = std::max(x1, q.x); y1 = std::max(y1, q.y); }
    for (int t = 0; t < 30; t++) {
        P2 q = {x0 + (x1 - x0) * GetRandomValue(0, 1000) / 1000.0f, y0 + (y1 - y0) * GetRandomValue(0, 1000) / 1000.0f};
        if (!insidePoly(q, 0.0f) || collide(q, 0.32f)) continue;
        bool nearOther = false;
        for (const P2& d : L.dirt) nearOther = nearOther || std::hypot(d.x - q.x, d.y - q.y) < 0.7f;
        if (nearOther) continue;
        L.dirt.push_back(q); floorDirty = true;
        break;
    }
    if (!dirtWarned && L.dirt.size() >= 10) { dirtWarned = true; say(plat::touch ? "В магазине грязно — покупателей становится меньше. Подойдите к пятну и нажмите «Вытереть» или наймите уборщика" : "В магазине грязно — покупателей становится меньше. Подойдите к пятну и нажмите V или наймите уборщика", 7.0f); }
}

void Shop::cleanUpdate(float dt, Vector3 player, bool keys) {
    cleanNear = -1;
    if (cur < 0 || editor || lots[cur].state == 0) return;
    Lot& L = lots[cur];
    if (L.dirt.empty()) { dirtWarned = false; return; }
    if (L.staff & (1u << 5)) {
        // шаг 5.43: уборщика видно - он идёт к пятну в обход мебели и вытирает его; где карты проходов нет, работает по таймеру
        const float skill = std::clamp(crewSkill(cur, 5), 0.65f, 3.5f);
        Cleaner& C = cl;
        if (C.lot != cur) { C = Cleaner(); C.lot = cur; }
        bool walked = false;
        if (!nightNow() && simLot() == cur) {
            if (!C.on) {
                const Premise& pr = city->premises[cur];
                P2 q = toL(pr.door.x - pr.n.x * 1.4f, pr.door.z - pr.n.z * 1.4f), st;
                if (shelfSpot(cur, -1, q, st)) { C.on = true; C.p = st; C.face = {st.x, st.y + 1}; C.st = 0; }
            }
            if (C.on) {
                walked = true;
                C.t += dt; C.moving = false;
                if (C.st == 0) {
                    C.wait -= dt;
                    if (C.wait <= 0) {
                        C.wait = 0.5f;
                        size_t bi = 0; float bd = 1e9f;
                        for (size_t i = 0; i < L.dirt.size(); i++) { float d = std::hypot(L.dirt[i].x - C.p.x, L.dirt[i].y - C.p.y); if (d < bd) { bd = d; bi = i; } }
                        C.tgt = L.dirt[bi];
                        if (navPath(cur, C.p, C.tgt, C.path)) { C.pi = 0; C.st = 1; }
                        else { L.dirt.erase(L.dirt.begin() + bi); floorDirty = true; C.wait = 3.5f / skill; cleanFar++; }     // до пятна не дойти (закрытая подсобка) - вытирается по таймеру
                    }
                } else if (C.st == 1) {
                    float step = 1.25f * std::min(skill, 1.6f) * dt;
                    while (step > 0 && C.pi < C.path.size()) {
                        P2 t = C.path[C.pi];
                        float dx = t.x - C.p.x, dy = t.y - C.p.y, d = std::hypot(dx, dy);
                        if (d <= step) { C.p = t; step -= d; C.pi++; }
                        else { C.p.x += dx / d * step; C.p.y += dy / d * step; C.face = {C.p.x + dx / d, C.p.y + dy / d}; step = 0; }
                    }
                    C.moving = C.pi < C.path.size();
                    if (!C.moving) { C.st = 2; C.wait = 1.8f / skill; C.face = C.tgt; if (std::hypot(C.tgt.x - C.p.x, C.tgt.y - C.p.y) < 0.05f) C.face = {C.p.x, C.p.y + 1}; }
                } else {
                    C.wait -= dt;
                    if (C.wait <= 0) {
                        for (size_t i = 0; i < L.dirt.size(); i++)
                            if (std::hypot(L.dirt[i].x - C.tgt.x, L.dirt[i].y - C.tgt.y) < 0.05f) { L.dirt.erase(L.dirt.begin() + i); floorDirty = true; cleanedByWalk++; break; }
                        C.st = 0; C.wait = 0.3f;
                    }
                }
            }
        } else C.on = false;
        if (!walked) {
            cleanerT += dt;
            if (cleanerT > 3.5f / skill) { cleanerT = 0; L.dirt.erase(L.dirt.begin()); floorDirty = true; }
        }
        if (L.dirt.empty()) return;
    } else cl.on = false;
    if (!inside || pc != 0) return;
    P2 pl = toL(player.x, player.z);
    float best = 1.6f;
    for (size_t i = 0; i < L.dirt.size(); i++) { float d = std::hypot(L.dirt[i].x - pl.x, L.dirt[i].y - pl.y); if (d < best) { best = d; cleanNear = (int)i; } }
    if (cleanNear >= 0 && ((keys && IsKeyPressed(KEY_V)) || cleanTap)) {
        L.dirt.erase(L.dirt.begin() + cleanNear); cleanNear = -1; floorDirty = true;
        snd::play(snd::STEP_W, 0.8f);
        if (L.dirt.empty()) say("Пол чистый", 2.5f);
    }
    cleanTap = false;
}

void Shop::cleanDraw(int SW, int SH) {
    if (cleanNear < 0 || cur < 0 || pc != 0 || editor) return;
    const char* t = TextFormat(plat::touch ? "Вытереть пятно (осталось %d)" : "V — вытереть пятно (осталось %d)", (int)lots[cur].dirt.size());
    Vector2 sz = uiMeasure(t, 16, true);
    Rectangle r = {SW / 2.0f - sz.x / 2 - 16, SH * 0.66f, sz.x + 32, 36};
    ui::pill(r, {20, 26, 34, 215});
    uiTextC(t, r.x + r.width / 2, r.y + r.height / 2, 16, {255, 236, 190, 255}, true);
    if (plat::touch && plat::pressedIn(r)) cleanTap = true;
}

bool Shop::hire(int lot, int who) {
    if (lot < 0 || lot >= (int)lots.size() || who < 0 || who >= STAFF_N || lots[lot].state == 0) return false;
    Lot& L = lots[lot];
    if (L.staff & (1u << who)) {
        L.staff &= ~(1u << who);
        L.crewN[who] = 0;
        if (who == 7) L.waiters = 1;
        say(TextFormat("%s уволен. Зарплата больше не начисляется", STAFF[who].name), 4.0f);
    } else {
        if (level() < STAFF[who].lvl) { say(TextFormat("%s: доступно с уровня %d", STAFF[who].name, STAFF[who].lvl), 4.0f); return false; }
        if (money < STAFF[who].wage) { say("Не хватает денег на первую зарплату", 4.0f); return false; }
        money -= STAFF[who].wage;           // первый день оплачивается сразу
        dayBuy += STAFF[who].wage;
        L.staff |= 1u << who;
        L.crewN[who] = 1; L.crewQ[who][0] = 1;
        if (who == 7) L.waiters = 1;
        say(TextFormat("%s принят на работу: %s ₽ в день", STAFF[who].name, fmtMoney(STAFF[who].wage)), 5.0f);
    }
    save();
    return true;
}

// персонал работает раз в несколько игровых минут: работник зала раскладывает товар, пекарь печёт
void Shop::staffStep(float minutes) {
    for (size_t li = 0; li < lots.size(); li++) {
        Lot& L = lots[li];
        if (L.state == 0 || !L.staff) continue;
        L.staffT += minutes;
        if (L.staffT < 6.0f) continue;
        L.staffT = 0;
        bool changed = false;
        if ((L.staff & 2u) && (int)li != simLot()) {      // работник зала в магазине, который сейчас не показывается: одна коробка за подход
            for (size_t c = 0; c < L.crates.size(); c++) {
                Crate& cr = L.crates[c];
                if (!sellable(cr.def) || defs[cr.def].made) continue;
                if (fillPacks((int)li, cr.def, cr.n) > 0) {
                    if (cr.n <= 0) L.crates.erase(L.crates.begin() + c);
                    changed = true;
                    break;
                }
            }
        }
        if (L.staff & 4u) {                 // пекарь: вынимает готовое на витрину, загружает новую партию
            for (size_t k = 0; k < L.ovens.size(); k++) {
                OvenJob& j = L.ovens[k];
                if (j.left > 0) continue;
                fillPacks((int)li, j.def, j.n);
                if (j.n > 0) {              // на витрине нет места: остаток в коробку рядом с печью
                    int oi = -1;
                    for (size_t q = 0; q < L.items.size(); q++) if (L.items[q].id == j.item) oi = (int)q;
                    Crate c; c.def = j.def; c.n = j.n;
                    if (oi >= 0) { c.x = L.items[oi].x + 0.9f * std::cos(L.items[oi].ang + 1.5708f); c.y = L.items[oi].y + 0.9f * std::sin(L.items[oi].ang + 1.5708f); }
                    L.crates.push_back(c);
                }
                L.ovens.erase(L.ovens.begin() + k);
                changed = true;
                break;
            }
            for (const PlacedItem& it : L.items) {
                if (defs[it.def].oven <= 0) continue;
                bool busy = false;
                for (const OvenJob& j : L.ovens) busy = busy || j.item == it.id;
                if (busy) continue;
                for (size_t c = 0; c < L.crates.size(); c++) {
                    Crate& cr = L.crates[c];
                    if (defs[cr.def].bake < 0 || defs[cr.def].mw != defs[it.def].mw) continue;
                    // печём только то, чего на витрине не хватает
                    int have = 0, room = 0;
                    for (const PlacedItem& q : L.items) if (q.def == defs[cr.def].bake) { have += qtyOf(q); room += defs[q.def].units; }
                    if (room > 0 && have * 2 > room) continue;
                    OvenJob j;
                    j.item = it.id; j.def = defs[cr.def].bake; j.n = std::min(defs[it.def].oven, cr.n); j.left = defs[it.def].heat > 0 ? defs[it.def].heat : 25.0f;
                    cr.n -= j.n;
                    if (cr.n <= 0) L.crates.erase(L.crates.begin() + c);
                    L.ovens.push_back(j);
                    changed = true;
                    break;
                }
            }
        }
        (void)changed;
    }
}
static const int XP_LV[12] = {0, 0, 15, 45, 100, 190, 320, 480, 680, 930, 1250, 1000000};      // шаг 5.38: уровней 10
static const float DAY_SEC_PER_MIN = 0.6f;        // днём игровая минута идёт 0,6 с: с 7 до 22 - девять минут
static const float NIGHT_SPEED = 10.0f;           // ночь пролетает в десять раз быстрее

int Shop::xpForLevel(int lv) const { return XP_LV[std::clamp(lv, 0, 11)]; }

int Shop::level() const {
    int lv = 1;
    while (lv < MAX_LEVEL && xp >= XP_LV[lv + 1]) lv++;
    return lv;
}

bool Shop::unlockGroup(int g) {
    if (g < 0 || g > 7 || ((groups >> g) & 1u)) return false;
    if (level() < GROUPS[g].lvl) { say(TextFormat("Нужен уровень %d: обслуживайте покупателей", GROUPS[g].lvl), 4.0f); return false; }
    if (money < GROUPS[g].cost) { say(TextFormat("Договор стоит %s ₽ — не хватает денег", fmtMoney(GROUPS[g].cost)), 4.0f); return false; }
    money -= GROUPS[g].cost;
    dayBuy += GROUPS[g].cost;
    groups |= 1u << g;
    say(TextFormat("Договор заключён: «%s» теперь есть на рынке", GROUPS[g].name), 5.0f);
    save();
    return true;
}

float Shop::markupOf(int lot, int def) const {
    const Lot& L = lots[lot];
    if (def >= 0 && def < (int)L.mk.size() && L.mk[def] >= 0) return L.mk[def];
    // шаг 5.6: в цене горячей еды - работа, а не только продукты. Пока игрок не задал свою цену, наценка на неё выше общей
    if (def >= 0 && (defs[def].dish >= 0 || defs[def].need == 6)) return std::max(L.markup, std::round(defs[def].tol * 0.6f * 20.0f) / 20.0f);
    return L.markup;
}

void Shop::setItemMarkup(int def, float m) {
    if (cur < 0 || def < 0 || def >= (int)defs.size()) return;
    Lot& L = lots[cur];
    L.mk.resize(defs.size(), -1.0f);
    L.mk[def] = m < 0 ? -1.0f : std::clamp(std::round(m * 20.0f) / 20.0f, 0.0f, 3.0f);
}

void Shop::noteSale(int lot, int def, int n, bool refusedPrice) {
    Lot& L = lots[lot];
    if (def < 0 || def >= (int)defs.size()) return;
    L.sold.resize(defs.size(), 0); L.refused.resize(defs.size(), 0);
    if (refusedPrice) L.refused[def]++;
    else L.sold[def] += n;
}

long long Shop::rentPerDay() const {
    if (day <= GRACE_DAYS) return 0;                 // шаг 5.35: первые семь игровых дней аренда не берётся
    long long r = 0;
    for (size_t i = 0; i < lots.size(); i++)
        if (lots[i].state == 1) r += (long long)((city->premises[i].rent + 15) / 30 * diffRent());
    return r;
}

std::string Shop::clockText() const {
    int m = (int)clockMin;
    return TextFormat("День %d · %02d:%02d", day, m / 60, m % 60);
}

int Shop::timePreset() const {
    float h = clockMin / 60.0f;
    return h >= 6.5f && h < 18.5f ? 0 : (h >= 18.5f && h < 21.5f ? 1 : 2);
}

// ------------------------------------------------------------------ зоны спроса (шаг 5.9)
// Вокруг многоэтажек людей много, но там же и сетевые супермаркеты: покупателей приходится делить, и к ценам
// они придирчивее. В частном секторе людей мало, зато до ближайшего магазина далеко - переплатят охотнее.
// Подсказок нет: ни цифр, ни карты зон игрок не видит.
void Shop::buildZones() {
    zones.assign(city ? city->premises.size() : 0, Zone());
    if (!city) return;
    struct Res { float x, z, n; };
    std::vector<Res> res;
    for (const Building& b : city->buildings) {
        if (b.poly.rings.empty() || b.kind >= 3) {
            if (b.kind != 7) continue;          // современная высотка - тоже жильё
        }
        const auto& r = b.poly.rings[0];
        float ar = 0;
        for (size_t k = 0, j = r.size() - 1; k < r.size(); j = k++) ar += r[j].x * r[k].z - r[k].x * r[j].z;
        ar = std::fabs(ar) * 0.5f;
        if (ar < 25.0f) continue;
        float n = (b.levels <= 2 && ar < 260.0f) ? 3.2f : ar * std::max(1, b.levels) * 0.72f / 24.0f;      // 24 м² на жильца
        res.push_back({(b.minx + b.maxx) * 0.5f, (b.minz + b.maxz) * 0.5f, n});
    }
    struct Rival { float x, z; float w[ZG]; };
    std::vector<Rival> riv;
    auto add = [&](const Poi& p, std::initializer_list<std::pair<int, float>> g) {
        Rival r{p.x, p.z, {0}};
        for (auto& q : g) r.w[q.first] = q.second;
        riv.push_back(r);
    };
    for (const Poi& p : city->pois) {
        const std::string& k = p.kind;
        if (k == "shop:supermarket") add(p, {{0, 3.0f}, {3, 3.0f}, {4, 3.0f}, {1, 2.0f}, {6, 2.0f}, {2, 0.6f}});
        else if (k == "shop:convenience" || k == "shop:outpost") add(p, {{0, 1.4f}, {3, 1.2f}, {4, 0.6f}, {6, 0.6f}, {1, 0.5f}});
        else if (k == "shop:bakery" || k == "shop:pastry" || k == "shop:confectionery") add(p, {{6, 2.2f}, {0, 0.3f}});
        else if (k == "shop:butcher" || k == "shop:seafood") add(p, {{4, 2.2f}});
        else if (k == "shop:greengrocer" || k == "shop:beverages" || k == "shop:alcohol") add(p, {{0, 0.8f}});
        else if (k == "shop:chemist" || k == "shop:houseware" || k == "shop:hardware" || k == "shop:doityourself") add(p, {{1, 1.8f}});
        else if (k == "shop:stationery" || k == "shop:newsagent" || k == "shop:copyshop" || k == "shop:books") add(p, {{2, 1.8f}});
        else if (k == "shop:electronics" || k == "shop:mobile_phone" || k == "shop:computer") add(p, {{5, 2.2f}});
        else if (k == "shop:clothes" || k == "shop:shoes" || k == "shop:fabric") add(p, {{7, 2.0f}});
        else if (k == "shop:mall" || k == "shop:department_store") add(p, {{7, 2.5f}, {5, 1.8f}, {1, 1.0f}, {2, 1.0f}, {8, 1.5f}});
        else if (k == "amenity:fast_food" || k == "amenity:cafe" || k == "amenity:restaurant") add(p, {{8, 2.2f}, {6, 0.5f}});
    }
    std::vector<float> pops;
    for (size_t i = 0; i < zones.size(); i++) {
        const Premise& pr = city->premises[i];
        Zone& z = zones[i];
        for (const Res& r : res) {
            float d = std::hypot(r.x - pr.door.x, r.z - pr.door.z);
            if (d < 330.0f) z.pop += r.n * (d < 90.0f ? 1.0f : (330.0f - d) / 240.0f);
        }
        for (const Rival& r : riv) {
            float d = std::hypot(r.x - pr.door.x, r.z - pr.door.z);
            if (d < 12.0f || d > 320.0f) continue;          // вплотную - это, скорее всего, вывеска самого помещения
            float w = d < 70.0f ? 1.0f : (320.0f - d) / 250.0f;
            for (int g = 0; g < ZG; g++) z.comp[g] += r.w[g] * w;
        }
        pops.push_back(z.pop);
    }
    if (pops.empty()) return;
    std::sort(pops.begin(), pops.end());
    float med = std::max(50.0f, pops[pops.size() / 2]);
    for (Zone& z : zones) z.flow = std::clamp(std::pow(std::max(z.pop, 1.0f) / med, 0.65f), 0.40f, 1.65f);
    // шаг 5.28: на острове жильцов нет - покупателей дают туристы: поток задан прямо, конкурентов нет
    if (city->islPrem0 >= 0)
        for (int i = 0; i < isl::NSHOP && city->islPrem0 + i < (int)zones.size(); i++) zones[city->islPrem0 + i].flow = isl::SHOPS[i].flow;
    if (city->berPrem0 >= 0)        // шаг 5.30: Берлин - туристический центр, поток задан прямо
        for (int i = 0; i < ber::NSHOP && city->berPrem0 + i < (int)zones.size(); i++) zones[city->berPrem0 + i].flow = ber::SHOPS[i].flow;
    if (city->swPrem0 >= 0)         // шаг 5.47: Швейцария - горный курорт, поток туристов задан прямо
        for (int i = 0; i < sw::NSHOP && city->swPrem0 + i < (int)zones.size(); i++) zones[city->swPrem0 + i].flow = sw::SHOPS[i].flow;
    // конкуренцию меряем относительно "обычного" места в этом районе: 1.0 = как у среднего помещения
    for (int g = 0; g < ZG; g++) {
        std::vector<float> v;
        for (const Zone& z : zones) v.push_back(z.comp[g]);
        std::sort(v.begin(), v.end());
        float ref = std::max(1.5f, v[v.size() / 2]);
        for (Zone& z : zones) z.comp[g] /= ref;
    }
}

float Shop::zoneShare(int lot, int grp) const {
    if (lot < 0 || lot >= (int)zones.size() || grp < 0 || grp >= ZG) return 1.0f;
    return 1.35f / (1.0f + 0.55f * zones[lot].comp[grp]);          // без соседей +35 %, в обычном месте -13 %, в самой гуще - около половины
}

float Shop::zoneTol(int lot, int grp) const {
    if (lot < 0 || lot >= (int)zones.size() || grp < 0 || grp >= ZG) return 1.0f;
    return std::clamp(1.20f - 0.22f * zones[lot].comp[grp], 0.80f, 1.20f);
}

float Shop::trafficNow() const {
    float h = clockMin / 60.0f;
    if (h < 7 || h >= 22) return 0.0f;
    if (h < 9) return 0.6f;
    if (h < 12) return 0.9f;
    if (h < 14) return 1.25f;
    if (h < 17) return 0.9f;
    if (h < 20) return 1.35f;
    return 0.7f;
}

static void closeDay(Shop& S) {
    Shop::DayRec r;
    r.day = S.day;
    long long mgrProfit = 0; int mgrShops = 0;
    const bool grace = S.day <= Shop::GRACE_DAYS;
    for (size_t li = 0; li < S.lots.size(); li++) {
        Lot& L = S.lots[li];
        if (L.state != 0 && L.dayChecks > 0) {          // шаг 5.31: средний день магазина - по нему работает управляющий
            L.avgRev = L.avgRev > 0 ? (L.avgRev * 6 + L.dayRev * 4) / 10 : L.dayRev;
            L.avgCogs = L.avgCogs > 0 ? (L.avgCogs * 6 + L.dayCogs * 4) / 10 : L.dayCogs;
            L.avgChecks = L.avgChecks > 0 ? (L.avgChecks * 6 + L.dayChecks * 4) / 10 : L.dayChecks;
        } else if (S.manager && L.state != 0 && L.open && L.avgRev > 0 && (L.biz != 1 || (L.staff & (64u | 128u)))) {      // игрока здесь сегодня не было: магазин вёл управляющий (ресторану нужен шеф или официант)
            // шаг 5.39: грязь копится и без хозяина: с уборщиком пол чистый, без него покупателей с каждым днём меньше
            if (L.staff & 32u) L.dirt.clear();
            const int k = (int)std::lround(85.0f * (1.0f - 0.35f * S.dirtK((int)li)));
            long long rev = L.avgRev * k / 100, cg = L.avgCogs * k / 100; int ch = L.avgChecks * k / 100;
            if (!(L.staff & 32u)) S.dirtAway((int)li, std::clamp(ch / 8, 1, 8));
            S.money += rev - cg; L.revenue += rev; L.cogs += cg; L.checks += ch;
            r.rev += rev; r.cogs += cg; r.checks += ch;
            mgrProfit += rev - cg; mgrShops++;
        }
        r.rev += L.dayRev; r.cogs += L.dayCogs; r.checks += L.dayChecks;
        L.dayRev = L.dayCogs = 0; L.dayChecks = 0;
        std::fill(L.sold.begin(), L.sold.end(), 0);
        std::fill(L.refused.begin(), L.refused.end(), 0);
    }
    long long wages = S.wagesPerDay();
    if (grace) wages /= 2;                   // шаг 5.39: в льготный период аренды нет, зарплаты - вполовину, платежи по кредиту отложены
    r.rent = S.rentPerDay() + wages;         // постоянные расходы дня: аренда и зарплаты
    r.buy = S.dayBuy;
    S.money -= r.rent;
    S.dayBuy = 0;
    // шаг 5.24: кражи за день и платёж по кредиту
    r.theft = S.dayTheft;
    S.dayTheft = 0; S.dayThefts = 0; S.dayCaught = 0;
    std::string tail;
    Shop::Loan& Ln = S.loan;
    r.loan = Ln.paidToday; Ln.paidToday = 0;
    if (Ln.debt > 0 && grace) {
        tail = " · платёж по кредиту отложен до конца льготного периода";
    } else if (Ln.debt > 0) {
        long long pay = std::min(Ln.pay, Ln.debt);
        if (S.money >= pay) {
            S.money -= pay; Ln.debt -= pay; r.loan += pay; Ln.miss = 0;
            if (Ln.days > 0) Ln.days--;
        } else {                                    // денег на платёж нет: штраф, платёж остаётся в долге
            long long fine = std::max(500LL, pay / 10);
            Ln.debt += fine; Ln.miss++; Ln.late = true;
            if (Ln.miss >= 3) {                     // три просрочки подряд: банк списывает всё разом, пусть и в минус
                S.money -= Ln.debt; r.loan += Ln.debt; Ln.debt = 0; Ln.ban = 20;
                tail = " · банк взыскал весь долг";
                S.loanMsg = TextFormat("Три просрочки подряд: банк списал весь долг — −%s ₽. Новых кредитов не будет 20 дней", fmtMoney(r.loan));
            }
        }
        if (Ln.debt <= 0) {
            if (Ln.late) Ln.ban = std::max(Ln.ban, 10); else Ln.repaid++;
            if (tail.empty()) tail = " · кредит закрыт";
            int rep = Ln.repaid, ban = Ln.ban;
            Ln = Shop::Loan{}; Ln.repaid = rep; Ln.ban = ban;
        }
    } else if (Ln.ban > 0) Ln.ban--;
    if (r.theft) tail = std::string(TextFormat(" · кражи −%s ₽", fmtMoney(r.theft))) + tail;
    if (r.loan) tail = std::string(TextFormat(" · кредит −%s ₽", fmtMoney(r.loan))) + tail;
    S.hist.push_back(r);
    if (S.hist.size() > 14) S.hist.erase(S.hist.begin());
    long long net = r.rev - r.cogs - r.rent - r.theft;        // прибыль дня: наценка с проданного минус аренда и украденное
    for (const Lot& al : S.lots) if (al.state != 0 && (al.adFly == r.day || al.adRadio == r.day)) { tail += " · реклама закончилась"; break; }      // шаг 5.59
    std::string sRev = fmtMoney(r.rev), sRent = fmtMoney(r.rent);
    if (mgrShops) tail += TextFormat(" · управляющий: магазинов без вас %d, +%s ₽", mgrShops, fmtMoney(mgrProfit));
    S.notify(std::string(TextFormat(wages ? "День %d: выручка %s ₽ · аренда и зарплаты −%s ₽ · прибыль %s%s ₽" : "День %d: выручка %s ₽ · аренда −%s ₽ · прибыль %s%s ₽",
                        r.day, sRev.c_str(), sRent.c_str(), net >= 0 ? "+" : "−", fmtMoney(net < 0 ? -net : net))) + tail
             + (r.day < Shop::GRACE_DAYS ? std::string(TextFormat(" · льготный период: аренды и платежей по кредиту нет, зарплаты вполовину ещё %d дн.", Shop::GRACE_DAYS - r.day)) : r.day == Shop::GRACE_DAYS ? std::string(" · льготный период закончился: с завтрашнего дня аренда, полные зарплаты и платежи по кредиту") : std::string()), 7.0f);
    S.staleBread();
    S.day++;
}

void Shop::timeUpdate(float dt) {
    float before = clockMin;
    clockMin += dt / DAY_SEC_PER_MIN * (nightNow() ? NIGHT_SPEED : 1.0f);
    bakeStep(clockMin - before);
    if (!nightNow()) staffStep(clockMin - before);
    if (before < 22 * 60 && clockMin >= 22 * 60) {
        bool anyOpen = false;
        for (const Lot& L : lots) anyOpen = anyOpen || L.open;
        if (anyOpen) say("22:00 — на улице пусто, покупателей до утра не будет", 4.0f);
    }
    if (clockMin >= 1440) {
        clockMin -= 1440;
        closeDay(*this);
        if (!loanMsg.empty()) { say(loanMsg, 9.0f); loanMsg.clear(); }
        else if (loan.miss > 0) say(TextFormat("Просрочка по кредиту (%d из 3): на платёж не хватило денег, начислен штраф. Долг банку %s ₽", loan.miss, fmtMoney(loan.debt)), 8.0f);
        else if (money < 0) say(TextFormat("Аренда списана в долг: на счёте −%s ₽. Заказы недоступны, пока не выйдете в плюс", fmtMoney(-money)), 7.0f);
        save();
    }
}

void Shop::skipNight() {
    bakeStep(600);                       // за ночь всё, что стояло в печах, допеклось
    if (clockMin >= 7 * 60) closeDay(*this);
    clockMin = 7 * 60;
    for (Lot& L : lots) L.open = false;
    simClear();
    save();
}

bool Shop::uiHit(Vector2 p) const {
    for (const Rectangle& r : uiRects)
        if (CheckCollisionPointRec(p, {r.x - 4, r.y - 4, r.width + 8, r.height + 8})) return true;
    return false;
}

// автотест управляющего (ключ --mgrtest): два помещения, по 100 чеков, найм, сутки без игрока
bool Shop::debugManager() {
    int bad = 0;
    auto chk = [&](bool ok, const char* what) { if (!ok) { bad++; printf("MGRTEST bad: %s\n", what); } };
    std::vector<int> mine;
    for (size_t i = 0; i < lots.size(); i++) if (lots[i].state != 0) mine.push_back((int)i);
    money = 50000000;
    for (size_t i = 0; i < lots.size() && mine.size() < 2; i++) if (lots[i].state == 0 && city->premises[i].type != "kiosk") { if (rent((int)i)) mine.push_back((int)i); }
    chk(mine.size() >= 2, "два помещения");
    if (mine.size() < 2) { printf("MGRTEST bad=%d FAIL\n", bad); return false; }
    int pcs = 0, cd = defIndex("computer");
    for (int m : mine) for (const PlacedItem& it : lots[m].items) if (it.def == cd) { pcs++; break; }
    chk(pcs == (int)mine.size(), "компьютер в каждом своём помещении");
    manager = false;
    chk(managerReady(), "два любых помещения - управляющий доступен");
    money = MGR_PRICE - 1; chk(managerReady() && !hireManager() && !manager, "не хватает денег");
    money = 5000000; chk(hireManager() && manager && money == 5000000 - MGR_PRICE, "найм управляющего");
    long long w0 = wagesPerDay();
    // сутки: в первом магазине игрок был (свои продажи), второй ведёт управляющий
    Lot& A = lots[mine[0]]; Lot& B = lots[mine[1]];
    A.dayRev = 90000; A.dayCogs = 60000; A.dayChecks = 80; A.avgRev = 0;
    B.dayRev = 0; B.dayCogs = 0; B.dayChecks = 0; B.avgRev = 100000; B.avgCogs = 70000; B.avgChecks = 100; B.open = true;
    long long m0 = money; int c0 = B.checks;
    day = GRACE_DAYS + 1;                    // обычный день, без льгот
    B.dirt.clear(); const bool bClean = B.staff & 32u;
    closeDay(*this);
    chk(bClean ? B.dirt.empty() : !B.dirt.empty(), "без уборщика в магазине без игрока появляется грязь");
    chk(A.avgRev == 90000 && A.avgChecks == 80, "средний день своего магазина");
    chk(B.checks == c0 + 85, "чеки магазина без игрока");
    chk(money == m0 + (85000 - 59500) - rentPerDay() - w0, "деньги за день: магазин без игрока, аренда, зарплаты");
    chk(w0 >= MGR_WAGE, "зарплата управляющего в расходах");
    {   // шаг 5.39: второй день без уборщика - грязи больше, чеков меньше; с уборщиком пол чистый
        int d0 = (int)B.dirt.size(), cc = B.checks;
        B.staff &= ~32u; closeDay(*this);
        int got = B.checks - cc;
        chk((int)B.dirt.size() > d0 && got < 85 + (bClean ? 1 : 0), "грязь копится и отнимает чеки");
        B.staff |= 32u; closeDay(*this);
        chk(B.dirt.empty(), "уборщик убирает магазин без игрока");
        printf("MGRTEST dirt: spots after day %d, checks %d of 85\n", d0, got);
    }
    {   // шаг 5.39: льготный период - аренды нет, зарплаты вполовину, платёж по кредиту отложен
        day = 2; B.avgRev = 0; A.dayChecks = 0; A.avgRev = 0;
        Loan keepLoan = loan; loan.debt = 10000; loan.pay = 1000; loan.days = 10;
        long long w = wagesPerDay(), m1 = money;
        closeDay(*this);
        chk(money == m1 - w / 2 && loan.debt == 10000 && loan.days == 10, "льготный день: только половина зарплат");
        day = GRACE_DAYS + 1; m1 = money; w = wagesPerDay(); long long rn = rentPerDay();
        closeDay(*this);
        chk(money == m1 - w - rn - 1000 && loan.debt == 9000, "обычный день: аренда, зарплаты и платёж по кредиту");
        loan = keepLoan;
    }
    {   // шаг 5.39: ресторан без игрока - оценка дня по местам и меню, доход только при шефе или официанте
        std::vector<PlacedItem> keepItems = B.items; unsigned keepStaff = B.staff;
        int t4 = defIndex("resto_table4"), sv = defIndex("resto_stove");
        B.items.clear(); B.biz = 1; B.menu = 0x65u; B.staff = 64u | 128u | 32u; B.open = true; B.dirt.clear();
        for (int k = 0; k < 4 && t4 >= 0; k++) { PlacedItem it; it.def = t4; B.items.push_back(it); }
        if (sv >= 0) { PlacedItem it; it.def = sv; B.items.push_back(it); }
        xp = std::max(xp, XP_LV[6]);
        mgrEstimate(mine[1]);
        long long bill = B.avgChecks ? B.avgRev / B.avgChecks : 0;
        chk(B.avgChecks >= 6 && bill > 400 && bill < 3000 && B.avgCogs * 2 < B.avgRev, "оценка дня ресторана");
        int cc = B.checks; long long m1 = money, fix = wagesPerDay() + rentPerDay();
        closeDay(*this);
        chk(B.checks == cc + B.avgChecks * 85 / 100 && money == m1 + B.avgRev * 85 / 100 - B.avgCogs * 85 / 100 - fix, "день ресторана без игрока");
        B.staff = 32u; cc = B.checks;
        closeDay(*this);
        chk(B.checks == cc, "ресторан без шефа и официанта без игрока не работает");
        printf("MGRTEST resto: checks/day %d, bill %lld, revenue %lld, cogs %lld\n", B.avgChecks, bill, B.avgRev, B.avgCogs);
        B.items = keepItems; B.staff = keepStaff; B.biz = 0; B.avgRev = 0;
    }
    { std::string sp = savePath; save(); bool m = manager; manager = false; (void)m; (void)sp; }
    manager = true;
    printf("MGRTEST lots=%d,%d pcs=%d wages=%lld bad=%d %s\n", mine[0], mine[1], pcs, w0, bad, bad ? "FAIL" : "PASS");
    return bad == 0;
}

// ------------------------------------------------------------------ экраны компьютера
static bool eButton(Rectangle r, const char* label, Color base, float fs = 14, bool enabled = true) {
    Vector2 m = GetMousePosition();
    bool hot = enabled && !plat::touch && CheckCollisionPointRec(m, r);
    ui::face(r, base, hot, enabled);
    uiTextC(label, r.x + r.width / 2, r.y + r.height / 2, fs, enabled ? WHITE : Color{150, 158, 170, 255}, true);
    if (!enabled) return false;
    if (plat::touch) return plat::pressedIn({r.x - 3, r.y - 4, r.width + 6, r.height + 8});
    return plat::pressedIn(r);
}

static std::string clip(std::string s, float maxW, float fs) {
    if (uiMeasure(s.c_str(), fs).x <= maxW) return s;
    while (s.size() > 4 && uiMeasure((s + "…").c_str(), fs).x > maxW) {
        size_t cut = s.size() - 1;
        while (cut > 0 && (s[cut] & 0xC0) == 0x80) cut--;
        s = s.substr(0, cut);
    }
    return s + "…";
}

// ================================================================================ шаг 5.24: банк и кредит
// Ставка - простая, в день от взятой суммы; долг считается сразу весь (тело + проценты) и гасится равными платежами.
const Shop::LoanOffer Shop::LOANS[4] = {
    {"Микрозаём «До выручки»", 60000, 5, 0.0200f, 1, false},
    {"Потребительский кредит", 250000, 14, 0.0090f, 1, false},
    {"Кредит на развитие бизнеса", 800000, 30, 0.0060f, 3, false},
    {"Инвестиционный кредит", 2500000, 60, 0.0045f, 5, true},
};

long long Shop::loanTotal(int k) const {
    const LoanOffer& o = LOANS[k];
    float dk = difficulty == 0 ? 0.8f : difficulty == 2 ? 1.25f : 1.0f;
    long long t = (long long)(o.amount * (1.0 + (double)o.rate * dk * o.days));
    return (t + 99) / 100 * 100;
}

bool Shop::loanCan(int k, std::string& why) const {
    const LoanOffer& o = LOANS[k];
    if (loan.debt > 0) { why = "сначала закройте текущий кредит"; return false; }
    if (loan.ban > 0) { why = TextFormat("отказ из-за просрочек, ещё %d дн.", loan.ban); return false; }
    if (level() < o.needLevel) { why = TextFormat("с уровня %d", o.needLevel); return false; }
    if (o.needHistory && loan.repaid == 0) { why = "нужен один кредит, закрытый без просрочек"; return false; }
    if (k >= 2) {                                   // крупные суммы - только под подтверждённую выручку
        long long sum = 0; int n = 0;
        for (int i = (int)hist.size() - 1; i >= 0 && n < 5; i--, n++) sum += hist[i].rev;
        long long need = loanTotal(k) / o.days * 2;
        if (n == 0 || sum / n < need) { why = TextFormat("нужна выручка от %s ₽ в день", fmtMoney(need)); return false; }
    }
    return true;
}

bool Shop::loanTake(int k) {
    std::string why;
    if (k < 0 || k > 3 || !loanCan(k, why)) return false;
    const LoanOffer& o = LOANS[k];
    int rep = loan.repaid;
    loan = Loan{};
    loan.repaid = rep;
    loan.amount = o.amount; loan.term = loan.days = o.days;
    loan.debt = loanTotal(k);
    loan.pay = (loan.debt + o.days - 1) / o.days;
    money += o.amount;
    say(TextFormat("Кредит оформлен: +%s ₽. Платёж %s ₽ каждый день в полночь, %d дн.", fmtMoney(o.amount), fmtMoney(loan.pay), o.days), 6.0f);
    save();
    return true;
}

long long Shop::loanPayoff() const {
    if (loan.debt <= 0) return 0;
    if (loan.late || loan.term <= 0) return loan.debt;
    long long body = loan.amount * loan.days / loan.term;
    long long interest = std::max(0LL, loan.debt - body);
    return std::min(loan.debt, body + interest * 3 / 10);          // досрочно: тело и 30% оставшихся процентов
}

bool Shop::loanClose() {
    long long p = loanPayoff();
    if (p <= 0 || money < p) return false;
    money -= p;
    int rep = loan.repaid + (loan.late ? 0 : 1), ban = loan.late ? std::max(loan.ban, 10) : loan.ban;
    long long paid = loan.paidToday + p;
    loan = Loan{};
    loan.repaid = rep; loan.ban = ban; loan.paidToday = paid;
    say(TextFormat("Кредит закрыт досрочно: −%s ₽", fmtMoney(p)), 5.0f);
    save();
    return true;
}

void Shop::bankTest(int k, int days, bool broke) {
    std::string why;
    long long m0 = money;
    bool can = loanCan(k, why), ok = loanTake(k);
    printf("BANKTEST offer=%d can=%d taken=%d why='%s' money %lld -> %lld debt=%lld pay=%lld days=%d payoff=%lld\n", k, (int)can, (int)ok, why.c_str(), m0, money, loan.debt, loan.pay, loan.days, loanPayoff());
    if (broke) money = 100;
    for (int d = 0; d < days; d++) {
        if (broke && money > 100 && loan.debt > 0) money = 100;
        clockMin = 1439.5f;
        timeUpdate(DAY_SEC_PER_MIN * 2.0f);
        printf("BANKTEST day=%d money=%lld debt=%lld left=%d miss=%d repaid=%d ban=%d paid=%lld\n", day, money, loan.debt, loan.days, loan.miss, loan.repaid, loan.ban, hist.empty() ? 0LL : hist.back().loan);
    }
    printf("BANKTEST result=%s\n", ok ? "DONE" : "REFUSED");
}

// шаг 5.35: договор - лист бумаги на столе кредитного отдела. Всё написано на листе; подпись - кнопкой или нажатием на строку подписи.
static int gLoanDoc = -1;
static float gLoanSign = -1.0f;
void Shop::drawBank(int SW, int SH, bool pointerFree, bool atDoor) {
    (void)pointerFree;
    const float k = std::clamp(SH / 720.0f, 0.8f, 1.7f);
    if (!bankOpen) { gLoanDoc = -1; gLoanSign = -1.0f; }
    { static bool once = false; if (!once) { once = true; if (const char* e = getenv("SHOPSIM_LOANDOC")) { gLoanDoc = std::clamp(atoi(e), 0, 3); if (getenv("SHOPSIM_LOANSIGN")) gLoanSign = 0.75f; } } }
    if (bankOpen && atDoor && gLoanDoc >= 0) {
        const LoanOffer& o = LOANS[gLoanDoc];
        const long long tot = loanTotal(gLoanDoc), pay = (tot + o.days - 1) / o.days;
        const Color cn = {58, 66, 82, 245}, cg = {46, 135, 76, 245};
        uiRects.push_back({0, 0, (float)SW, (float)SH});
        // стол: тёмное дерево, доски, блик лампы
        DrawRectangleGradientV(0, 0, SW, SH, {96, 62, 38, 255}, {70, 44, 26, 255});
        for (int i = 0; i < 9; i++) { float yy = SH * (i + 0.5f) / 9.0f; DrawRectangle(0, (int)yy, SW, std::max(1, (int)(2 * k)), {52, 32, 18, 120}); }
        for (int i = 0; i < 60; i++) { unsigned h = (unsigned)i * 2654435761u; float gx = (h % 1000) / 1000.0f * SW, gy = ((h >> 10) % 1000) / 1000.0f * SH, gl = (40 + (h >> 20) % 160) * k; DrawRectangle((int)gx, (int)gy, (int)gl, 1, {120, 84, 54, 70}); }
        DrawCircleGradient((int)(SW * 0.5f), (int)(SH * 0.40f), SH * 0.75f, {255, 236, 190, 46}, {255, 236, 190, 0});
        // лист
        const float ph = std::min(SH - 96 * k, 640 * k), pw = std::min(SW - 240 * k, ph * 0.86f);
        const float px = SW * 0.5f - pw * 0.5f, py = 16 * k;
        const float u = ph / 640.0f * 1.22f;                         // масштаб текста на листе
        // вещи на столе: табличка, штемпельная подушка, ручка, чашка
        DrawRectangleRounded({px - 196 * k, py + 26 * k, 170 * k, 46 * k}, 0.2f, 6, {40, 30, 24, 255});
        DrawRectangleRounded({px - 192 * k, py + 30 * k, 162 * k, 38 * k}, 0.2f, 6, {196, 164, 84, 255});
        uiTextC("КРЕДИТНЫЙ ОТДЕЛ", px - 111 * k, py + 49 * k, 12.5f * k, {50, 36, 16, 255}, true);
        DrawRectangleRounded({px - 150 * k, py + ph * 0.55f, 96 * k, 64 * k}, 0.15f, 6, {36, 40, 60, 255});
        DrawRectangleRounded({px - 142 * k, py + ph * 0.55f + 8 * k, 80 * k, 48 * k}, 0.1f, 6, {44, 60, 150, 255});
        DrawCircle((int)(px + pw + 96 * k), (int)(py + 84 * k), 44 * k, {226, 226, 232, 255});
        DrawCircle((int)(px + pw + 96 * k), (int)(py + 84 * k), 34 * k, {58, 36, 22, 255});
        DrawRing({px + pw + 146 * k, py + 84 * k}, 12 * k, 19 * k, -80, 80, 16, {226, 226, 232, 255});
        DrawRectanglePro({px + pw + 60 * k, py + ph * 0.72f, 150 * k, 10 * k}, {0, 0}, -32.0f, {24, 28, 60, 255});
        DrawRectanglePro({px + pw + 60 * k, py + ph * 0.72f, 26 * k, 10 * k}, {0, 0}, -32.0f, {200, 170, 80, 255});
        // тень и бумага
        DrawRectangle((int)(px + 7 * k), (int)(py + 9 * k), (int)pw, (int)ph, {20, 12, 6, 110});
        DrawRectangle((int)px, (int)py, (int)pw, (int)ph, {250, 247, 238, 255});
        DrawRectangleLinesEx({px, py, pw, ph}, 1, {206, 200, 186, 255});
        const Color ink = {34, 36, 46, 255}, inkDim = {96, 98, 110, 255}, blue = {28, 52, 150, 255};
        const float mx = px + 34 * u, tw = pw - 68 * u;
        float y = py + 26 * u;
        uiTextC("БАНК", px + pw * 0.5f, y + 8 * u, 21 * u, ink, true); y += 26 * u;
        uiTextC(TextFormat("КРЕДИТНЫЙ ДОГОВОР № %05d", 1000 + day * 37 + gLoanDoc * 11 + loan.repaid), px + pw * 0.5f, y + 8 * u, 15 * u, ink, true); y += 22 * u;
        uiTextC(TextFormat("день %d", day), px + pw * 0.5f, y + 6 * u, 11.5f * u, inkDim, false); y += 20 * u;
        DrawRectangle((int)mx, (int)y, (int)tw, std::max(1, (int)(1.5f * u)), ink); y += 12 * u;
        auto row = [&](const char* a, const char* b, bool bold = false) {
            uiText(a, mx, y, 13 * u, inkDim, false);
            uiText(b, mx + tw - uiMeasure(b, 13.5f * u, true).x, y, 13.5f * u, bold ? blue : ink, true);
            DrawRectangle((int)mx, (int)(y + 19 * u), (int)tw, 1, {214, 208, 194, 255});
            y += 25 * u;
        };
        row("Заёмщик", TextFormat("владелец магазина «%s»", (startLot >= 0 && startLot < (int)lots.size() ? lots[startLot].name : std::string("МОЙ МАГАЗИН")).c_str()));
        row("Вид кредита", o.name);
        row("Сумма кредита (зачисляется сразу)", TextFormat("%s ₽", fmtMoney(o.amount)), true);
        row("Срок", TextFormat("%d дн.", o.days));
        row("Ставка", TextFormat("%.2f %% в день", (tot - o.amount) * 100.0 / o.amount / o.days));
        row("Переплата", TextFormat("%s ₽", fmtMoney(tot - o.amount)));
        row("Вернуть всего", TextFormat("%s ₽", fmtMoney(tot)), true);
        row("Платёж каждый день в полночь", TextFormat("%s ₽", fmtMoney(pay)), true);
        row("Последний платёж", TextFormat("день %d", day + o.days - 1));
        y += 4 * u;
        uiText("Условия", mx, y, 13.5f * u, ink, true); y += 20 * u;
        static const char* TERMS[] = {
            "1. Платёж списывается со счёта магазина в полночь без напоминаний.",
            "2. Не хватило денег на платёж — штраф 10 % платежа, срок не продлевается.",
            "3. Три просрочки подряд — банк списывает весь остаток долга сразу.",
            "4. Досрочно: тело долга и 30 % оставшихся процентов.",
            "5. Новый кредит — только после закрытия этого.",
        };
        for (const char* t : TERMS) { uiText(t, mx, y, 11.5f * u, ink, false); y += 17 * u; }
        // подписи
        const float sy = py + ph - 62 * u;
        uiText("Банк", mx, sy, 12 * u, inkDim, false);
        DrawRectangle((int)mx, (int)(sy + 30 * u), (int)(tw * 0.40f), 1, ink);
        DrawRing({mx + tw * 0.25f, sy + 8 * u}, 22 * u, 25 * u, 0, 360, 28, {40, 60, 160, 150});
        uiTextC("ОДОБРЕНО", mx + tw * 0.25f, sy + 8 * u, 9.5f * u, {40, 60, 160, 170}, true);
        const float sx = mx + tw * 0.56f, sw = tw * 0.44f;
        uiText("Заёмщик (подпись)", sx, sy, 12 * u, inkDim, false);
        DrawRectangle((int)sx, (int)(sy + 30 * u), (int)sw, 1, ink);
        Rectangle signR = {sx - 6 * u, sy - 6 * u, sw + 12 * u, 46 * u};
        if (gLoanSign >= 0) {                       // подпись выводится росчерком
            const int N = 46; int upto = (int)(std::min(1.0f, gLoanSign / 0.7f) * N);
            Vector2 prev = {sx + 6 * u, sy + 24 * u};
            for (int i = 1; i <= upto; i++) {
                float t = (float)i / N;
                Vector2 q = {sx + 6 * u + t * (sw - 16 * u), sy + 22 * u - std::sin(t * 21.0f) * 9 * u * (1 - t * 0.6f) - std::sin(t * 5.0f) * 5 * u};
                DrawLineEx(prev, q, std::max(1.5f, 2.0f * u), blue); prev = q;
            }
            gLoanSign += GetFrameTime();
            if (gLoanSign > 1.15f) { int kk = gLoanDoc; gLoanDoc = -1; gLoanSign = -1.0f; loanTake(kk); }
        } else {
            bool hov = CheckCollisionPointRec(GetMousePosition(), signR);
            DrawRectangleRounded(signR, 0.2f, 6, hov ? Color{255, 226, 120, 110} : Color{255, 236, 150, 60});
            uiTextC(plat::touch ? "нажмите, чтобы подписать" : "нажмите сюда, чтобы подписать", sx + sw * 0.5f, sy + 20 * u, 10.5f * u, {150, 120, 40, 255}, false);
            if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) gLoanSign = 0.0f;
        }
        // кнопки на столе
        const float bw = 230 * k, bh = 42 * k, by = SH - 56 * k;
        if (gLoanSign < 0) {
            if (eButton({SW * 0.5f + 10 * k, by, bw, bh}, plat::touch ? "Подписать договор" : "E · Подписать договор", cg, 15 * k) || (!plat::touch && IsKeyPressed(KEY_E))) gLoanSign = 0.0f;
            if (eButton({SW * 0.5f - 10 * k - bw, by, bw, bh}, "Отказаться", cn, 15 * k)) gLoanDoc = -1;
        } else uiTextC("Вы подписываете договор…", SW * 0.5f, by + bh * 0.5f, 15 * k, {250, 240, 220, 255}, true);
        return;
    }
    const Color dim = {150, 160, 176, 255}, good = {130, 232, 150, 255}, warn = {255, 196, 110, 255}, bad = {255, 120, 110, 255};
    const Color cb = {36, 104, 178, 245}, cn = {58, 66, 82, 245}, cg = {46, 135, 76, 245};
    if (!bankOpen) {
        if (!atDoor) return;
        bool hrs = bankHours();
        const char* t = !hrs ? "Банк работает с 9:00 до 20:00" : plat::touch ? "Кредитный отдел" : "E · Кредитный отдел";
        float w = uiMeasure(t, 15 * k, true).x + 40 * k;
        Rectangle r = {SW * 0.5f - w * 0.5f, SH * 0.60f, w, 38 * k};
        uiRects.push_back(r);
        if (!hrs) { DrawRectangleRounded(r, 0.25f, 6, {30, 34, 44, 220}); uiTextC(t, r.x + r.width / 2, r.y + r.height / 2, 15 * k, dim, true); return; }
        if (eButton(r, t, cb, 15 * k) || (!plat::touch && IsKeyPressed(KEY_E))) bankOpen = true;
        return;
    }
    if (!atDoor) { bankOpen = false; return; }
    const float w = std::min((float)SW - 20 * k, 780 * k), h = std::min((float)SH - 20 * k, 560 * k);
    Rectangle p = {SW * 0.5f - w * 0.5f, SH * 0.5f - h * 0.5f, w, h};
    uiRects.push_back(p);
    DrawRectangle(0, 0, SW, SH, {8, 10, 16, 150});
    ui::windowK(p, nullptr, nullptr, {150, 120, 52, 255}, k * 46.0f / 42.0f, 0);
    const float pad = 18 * k, x = p.x + pad, iw = w - pad * 2;
    uiText("БАНК · кредитный отдел", x, p.y + 12 * k, 19 * k, WHITE, true);
    const char* ms = TextFormat("на счёте %s%s ₽", money < 0 ? "−" : "", fmtMoney(money < 0 ? -money : money));
    uiText(ms, p.x + w - pad - uiMeasure(ms, 15 * k, true).x, p.y + 15 * k, 15 * k, WHITE, true);
    float y = p.y + 60 * k;
    // --- текущий кредит
    ui::card({x, y, iw, 82 * k}, {26, 32, 44, 255});
    if (loan.debt > 0) {
        long long pay = std::min(loan.pay, loan.debt), off = loanPayoff();
        uiText(TextFormat("Ваш долг: %s ₽", fmtMoney(loan.debt)), x + 14 * k, y + 10 * k, 18 * k, WHITE, true);
        uiText(TextFormat("Платёж %s ₽ в день, спишется в полночь · осталось %d дн.", fmtMoney(pay), std::max(1, loan.days)), x + 14 * k, y + 36 * k, 13.5f * k, dim);
        if (loan.miss > 0) uiText(TextFormat("Просрочек подряд: %d из 3 — после третьей банк спишет весь долг", loan.miss), x + 14 * k, y + 56 * k, 13.5f * k, bad, true);
        else uiText(loan.late ? "Была просрочка: досрочно — без скидки" : "Досрочно: тело долга и 30% оставшихся процентов", x + 14 * k, y + 56 * k, 13.5f * k, loan.late ? warn : dim);
        Rectangle br = {x + iw - 250 * k, y + 20 * k, 236 * k, 42 * k};
        if (eButton(br, TextFormat("Погасить · %s ₽", fmtMoney(off)), cg, 15 * k, money >= off)) loanClose();
    } else {
        uiText("Долгов нет", x + 14 * k, y + 12 * k, 18 * k, good, true);
        const char* hs = loan.ban > 0 ? TextFormat("Кредитная история испорчена: новые кредиты через %d дн.", loan.ban)
                       : loan.repaid > 0 ? TextFormat("Кредитная история: закрыто без просрочек — %d", loan.repaid) : "Кредитной истории пока нет";
        uiText(hs, x + 14 * k, y + 42 * k, 13.5f * k, loan.ban > 0 ? bad : dim);
    }
    y += 96 * k;
    uiText("Предложения", x, y, 16 * k, WHITE, true);
    y += 26 * k;
    const float rh = 66 * k;
    for (int i = 0; i < 4; i++) {
        const LoanOffer& o = LOANS[i];
        long long tot = loanTotal(i), pay = (tot + o.days - 1) / o.days;
        Rectangle rr = {x, y, iw, rh - 6 * k};
        ui::card(rr, {26, 32, 44, 255});
        uiText(o.name, x + 14 * k, y + 8 * k, 15.5f * k, WHITE, true);
        uiText(TextFormat("%s ₽", fmtMoney(o.amount)), x + 300 * k, y + 8 * k, 15.5f * k, good, true);
        uiText(TextFormat("на %d дн. · %.2f%% в день · вернуть %s ₽ · платёж %s ₽ в день", o.days, (tot - o.amount) * 100.0 / o.amount / o.days, fmtMoney(tot), fmtMoney(pay)),
               x + 14 * k, y + 34 * k, 12.5f * k, dim);
        std::string why;
        bool ok = loanCan(i, why);
        Rectangle br = {x + iw - 166 * k, y + 11 * k, 152 * k, 38 * k};
        if (ok) { if (eButton(br, "Договор", cb, 15 * k)) { gLoanDoc = i; gLoanSign = -1.0f; } }
        else {
            float tw = uiMeasure(why.c_str(), 12.5f * k, false).x;
            uiText(why.c_str(), x + iw - 14 * k - tw, y + 9 * k, 12.5f * k, warn);
        }
        y += rh;
    }
    uiText("Не хватило денег на платёж — штраф 10% платежа. Три просрочки подряд — банк спишет весь долг сразу.", x, y + 2 * k, 12 * k, dim);
    Rectangle er = {p.x + w - pad - 190 * k, p.y + h - 48 * k, 190 * k, 36 * k};
    if (eButton(er, plat::touch ? "Выйти из банка" : "Esc · Выйти из банка", cn, 14 * k)) bankOpen = false;
}

void Shop::drawEcon(int SW, int SH) {
    Lot& L = lots[cur];
    const Color dim = {176, 188, 202, 255}, good = {140, 235, 160, 255}, warn = {255, 205, 130, 255}, bad = {255, 140, 130, 255};
    const Color cn = {70, 78, 92, 255}, cg = {46, 125, 70, 255}, cb = {40, 100, 170, 255};
    DrawRectangle(0, 0, SW, SH, {6, 10, 18, 200});
    float w = std::min(900.0f, SW - 24.0f), h = std::min(560.0f, SH - 24.0f), x = (SW - w) / 2, y = (SH - h) / 2;
    Color head = pc == 2 ? Color{150, 52, 48, 255} : pc == 5 ? Color{44, 96, 150, 255} : pc == 7 ? Color{50, 104, 124, 255} : pc == 8 ? Color{40, 110, 90, 255} : pc == 9 ? Color{150, 84, 40, 255} : Color{92, 72, 150, 255};
    ui::window({x, y, w, h}, nullptr, nullptr, head);
    uiText(pc == 2 ? "Цены и торговля" : pc == 5 ? "Поставщики" : pc == 7 ? "Персонал" : pc == 8 ? "Управляющий: стройка по проектам" : pc == 9 ? "Вид бизнеса и меню" : "Отчёт", x + 12, y + 9, 19, WHITE, true);
    const char* mt = TextFormat("%s ₽ · %s", fmtMoney(money), clockText().c_str());
    uiText(mt, x + w - 128 - uiMeasure(mt, 15, true).x, y + 11, 15, {235, 245, 235, 255}, true);
    if (eButton({x + w - 116, y + 5, 108, 28}, "Назад (Esc)", {20, 24, 32, 255}, 13)) { pc = 1; save(); return; }
    float cx = x + 14, cy = y + 50, cw = w - 28;

    if (pc == 9) {                      // шаг 5.38: вид бизнеса (магазин или ресторан) и меню ресторана
        int lv = level();
        bool kiosk = isKiosk(cur);
        uiText("С 6 уровня помещение можно превратить в ресторан: гости садятся за столы, заказывают по меню, едят и платят по счёту.", cx, cy, 13.5f, dim);
        uiText("Ресторану нужны столы, плита и шеф-повар. Кафе-бару хватит барной стойки с барными стульями: без плиты подают напитки и чизкейк. Всё — на Рынке, «Ресторан».", cx, cy + 18, 13.5f, dim);
        cy += 46;
        for (int b = 0; b < 2; b++) {
            Rectangle r = {cx + b * (cw / 2 + 6), cy, cw / 2 - 6, 58};
            bool on = L.biz == b;
            ui::card(r, on ? Color{38, 60, 52, 255} : Color{40, 47, 60, 255});
            uiText(b == 0 ? "Магазин" : "Ресторан", r.x + 14, r.y + 6, 18, WHITE, true, false);
            uiText(b == 0 ? "полки, касса, товар от поставщиков" : "столы, кухня, меню, официанты", r.x + 14, r.y + 32, 13, dim, false, false);
            Rectangle br = {r.x + r.width - 172, r.y + 13, 160, 32};
            if (on) uiTextC("сейчас", br.x + br.width / 2, br.y + 16, 15, good, true);
            else if (b == 1 && lv < 6) uiTextC("с уровня 6", br.x + br.width / 2, br.y + 16, 14, dim, true);
            else if (b == 1 && kiosk) uiTextC("киоск мал", br.x + br.width / 2, br.y + 16, 14, dim, true);
            else if (eButton(br, "Переделать", cb, 14, !L.open)) { setBiz(cur, b); return; }
        }
        cy += 66;
        if (L.open && lv >= 6) { uiText("Заведение открыто: закройте его (клавиша O в зале), чтобы сменить вид бизнеса.", cx, cy, 13, warn); cy += 18; }
        uiText(L.biz == 1 ? "Меню ресторана" : "Меню ресторана (заработает после переделки в ресторан)", cx, cy, 16, WHITE, true);
        cy += 24;
        const bool bar = lotHas(cur, "resto_bar");
        for (int k = 0; k < DISH_N; k++) {
            const DishInfo& D = DISHES[k];
            float ry = cy + k * 39.0f;
            bool on = (L.menu >> k) & 1u, can = lv >= D.lvl;
            ui::card({cx, ry, cw, 36}, on && can ? Color{38, 60, 52, 255} : Color{40, 47, 60, 255});
            uiText(D.name, cx + 14, ry + 1, 15.5f, can ? WHITE : dim, true, false);
            uiText(TextFormat("%s · продукты %d ₽ · готовится %d с · базовая цена %d ₽", D.drink ? (D.bar ? "напиток, нужна барная стойка" : "напиток") : k == 4 ? "десерт" : "блюдо", D.cost, (int)D.time, D.price), cx + 14, ry + 20, 12, dim, false, false);
            if (!can) { uiTextC(TextFormat("с уровня %d", D.lvl), cx + cw - 110, ry + 18, 14, dim, true); continue; }
            if (D.bar && !bar) { uiTextC("нужна барная стойка", cx + cw - 110, ry + 18, 13, warn, true); continue; }
            int pr = dishPrice(L, k);
            uiTextC(TextFormat("%d ₽", pr), cx + cw - 318, ry + 18, 16, L.menuPr[k] > 2 ? warn : WHITE, true);
            if (eButton({cx + cw - 400, ry + 4, 34, 28}, "−", cn, 17, L.menuPr[k] > -2)) { L.menuPr[k]--; save(); }
            if (eButton({cx + cw - 270, ry + 4, 34, 28}, "+", cn, 17, L.menuPr[k] < 5)) { L.menuPr[k]++; save(); }
            if (eButton({cx + cw - 212, ry + 4, 200, 28}, on ? "В меню · убрать" : "Добавить в меню", on ? cg : cn, 13.5f)) { L.menu ^= 1u << k; save(); }
        }
        cy += DISH_N * 39.0f + 4;
        uiText("Дорогое заказывают реже. За барной стойкой берут напитки и десерт. С 9 уровня — чаевые 10 %, на 10 уровне гостей на четверть больше.", cx, cy, 13, dim);
    } else if (pc == 8) {                      // шаг 5.36: управляющий - план обстановки каждого магазина
        uiText("Управляющий не придумывает обстановку сам: он строит по вашему проекту. Чертёж рисуется на компьютере магазина,", cx, cy, 13.5f, dim);
        uiText("в приложении «Проект»: что где стоит. Потом он заказывает недостающее, грузовики привозят, грузчики расставляют.", cx, cy + 18, 13.5f, dim);
        cy += 46;
        int row = 0;
        for (size_t i = 0; i < lots.size() && row < 7; i++) {
            Lot& Q = lots[i];
            if (Q.state == 0) continue;
            const Premise& pr = city->premises[i];
            float ry = cy + row * 58.0f; row++;
            ui::card({cx, ry, cw, 52}, (int)i == cur ? Color{38, 60, 52, 255} : Color{40, 47, 60, 255});
            uiText(TextFormat("%s%s", Q.name.c_str(), (int)i == cur ? " · вы здесь" : ""), cx + 14, ry + 4, 16, WHITE, true, false);
            int st = 0; for (int k = 0; k < STAFF_N; k++) st += (Q.staff >> k) & 1u;
            const PlanSum ps = planSummary((int)i);
            const char* pj = Q.job ? TextFormat("идёт стройка: осталось поставить %d из %d", (int)Q.todo.size(), Q.jobTotal)
                           : Q.blue.empty() ? "чертежа нет" : TextFormat("в проекте %d предм. · докупить на %s ₽", ps.items, fmtMoney(ps.buy + ps.fee));
            uiText(TextFormat("%.0f м² · предметов %d · сотрудников %d · %s · %s", pr.area, (int)Q.items.size(), st, Q.open ? "открыт" : "закрыт", pj), cx + 14, ry + 28, 12.5f, Q.job ? warn : dim, false, false);
            Rectangle b2 = {cx + cw - 212, ry + 10, 200, 32};
            if (Q.job) uiTextC("грузчики работают", b2.x + 100, b2.y + 16, 13.5f, warn, true);
            else if ((int)i == cur && Q.blue.empty()) { if (eButton(b2, "Открыть «Проект»", cb, 13.5f)) { pc = 10; return; } }
            else if (eButton(b2, "Строить по проекту", cb, 13.5f, !Q.blue.empty())) { planBuild((int)i); return; }
        }
        float by = cy + std::max(row, 1) * 58.0f + 8;
        uiText(manager ? TextFormat("Управляющий работает: %s ₽ в день. Он сам нанимает людей во все магазины и заказывает товар.", fmtMoney(MGR_WAGE))
                       : "Управляющий не нанят: откройте «Персонал» и наймите его.", cx, by, 14, manager ? good : warn, true);
        if (manager && eButton({cx + cw - 212, by + 26, 200, 30}, "Уволить управляющего", cn, 13)) hireManager();
        if (eButton({cx, by + 26, 200, 30}, "Назад: персонал", cn, 13)) pc = 7;
    } else if (pc == 7) {                      // шаг 5.5: персонал этого магазина
        int lv = level();
        uiText("Сотрудники работают в этом магазине каждый день с 7 до 22. Зарплата списывается в полночь вместе с арендой.", cx, cy, 13.5f, dim);
        cy += 30;
        // шаг 5.43: на должность приходят три заявки - дешёвый новичок, опытный и дорогой мастер; на одной должности до трёх человек
        static const int SHOP_ST[7] = {0, 1, 8, 2, 3, 4, 5}, REST_ST[7] = {6, 7, 8, 4, 5, -1, -1};
        static const char* TN[3] = {"Новичок", "Опытный", "Мастер"};
        crewFix(L);
        if (staffPick >= 0 && staffPick < STAFF_N) {
            const int k = staffPick;
            const StaffInfo& T = STAFF[k];
            const bool tiered = crewTiered(k);
            const int cap = crewCap(k);
            uiText(TextFormat("%s: заявки на должность", T.name), cx, cy - 4, 18, WHITE, true);
            if (eButton({cx + cw - 200, cy - 8, 200, 30}, "Назад к должностям", cn, 13)) { staffPick = -1; return; }
            uiText(T.what, cx, cy + 22, 13, dim);
            cy += 48;
            static const char* TW[3] = {"оклад ниже, работает медленно", "обычный оклад, обычный темп", "оклад выше, работает быстро"};
            for (int t = 0; t < 3; t++) {
                Rectangle r = {cx + t * (cw / 3.0f), cy, cw / 3.0f - 8, 122};
                const bool offered = tiered || t == 1;
                ui::card(r, offered ? Color{40, 47, 60, 255} : Color{34, 38, 46, 255});
                uiText(TN[t], r.x + 12, r.y + 6, 17, offered ? WHITE : dim, true, false);
                if (!offered) { uiText("на эту должность таких заявок нет", r.x + 12, r.y + 32, 12, dim, false, false); continue; }
                uiText(TW[t], r.x + 12, r.y + 30, 12, dim, false, false);
                uiText(tiered ? TextFormat("скорость работы %d %%", (int)std::lround(crewSpeed(t) * 100)) : "скорость обычная", r.x + 12, r.y + 48, 13, t == 2 ? good : t == 0 ? warn : WHITE, false, false);
                uiText(TextFormat("%s ₽ в день", fmtMoney(crewWage(k, t))), r.x + 12, r.y + 66, 13.5f, warn, false, false);
                const bool can = lv >= T.lvl && (int)L.crewN[k] < cap && money >= crewWage(k, t);
                const char* lbl = lv < T.lvl ? TextFormat("с уровня %d", T.lvl) : (int)L.crewN[k] >= cap ? "мест больше нет" : money < crewWage(k, t) ? "не хватает денег" : "Нанять";
                if (eButton({r.x + 12, r.y + 88, r.width - 24, 26}, lbl, cb, 13.5f, can)) { hireTier(cur, k, t); return; }
            }
            cy += 134;
            uiText(TextFormat("Работают сейчас: %d из %d", (int)L.crewN[k], cap), cx, cy, 15, WHITE, true);
            cy += 24;
            for (int i = 0; i < (int)L.crewN[k]; i++) {
                const float ry = cy + i * 40.0f;
                const int t = crewTier(L, k, i);
                ui::card({cx, ry, cw, 36}, {38, 60, 52, 255});
                uiText(TextFormat("%s №%d · %s · %s ₽ в день", T.name, i + 1, TN[t], fmtMoney(crewWage(k, t))), cx + 14, ry + 8, 14, WHITE, false, false);
                if (eButton({cx + cw - 132, ry + 4, 120, 28}, "Уволить", cn, 13)) { fireOne(cur, k, i); return; }
            }
            if (!L.crewN[k]) uiText("Пока никого. Выберите заявку выше.", cx + 4, cy + 8, 13.5f, dim);
            cy += 3 * 40.0f + 6;
            uiText(k == 0 ? "Скорость кассиров складывается: двое пробивают чеки быстрее одного, мастер — быстрее новичка."
                 : k == 1 ? "Работники зала выкладывают товар из коробок; чем их больше и чем они опытнее, тем быстрее пустые места заполняются."
                 : k == 5 ? "Уборщик ходит по залу и вытирает пятна; скорость людей складывается."
                 : k == 8 ? "Грузчики выходят к грузовику, несут коробки в обход стен и мебели, выкладывают товар; лишнее ставят на складской стеллаж."
                 : k == 7 ? "Большому залу нужны двое-трое официантов." : "На этой должности работает один человек.", cx, cy, 13, dim);
            return;
        }
        for (int row = 0; row < 7; row++) {
            int k = L.biz == 1 ? REST_ST[row] : SHOP_ST[row];
            if (k < 0) {
                if (row == 5) uiText("В ресторане работают шеф-повар, официанты, грузчики, охранник и уборщик. Кассир, пекарь и работник зала нужны магазину.", cx + 4, cy + row * 48.0f + 12, 13, dim);
                continue;
            }
            const StaffInfo& T = STAFF[k];
            const int n = crewCount(L, k);
            float ry = cy + row * 48.0f;
            ui::card({cx, ry, cw, 44}, n ? Color{38, 60, 52, 255} : Color{40, 47, 60, 255});
            uiText(T.name, cx + 14, ry + 2, 15.5f, WHITE, true, false);
            uiText(T.what, cx + 14, ry + 22, 12.0f, dim, false, false);
            Rectangle br = {cx + cw - 172, ry + 7, 160, 30};
            if (lv < T.lvl && !n) { uiTextC(TextFormat("с уровня %d", T.lvl), br.x + br.width / 2, br.y + 15, 14, dim, true); continue; }
            long long w = 0;
            for (int i = 0; i < n; i++) w += crewWage(k, crewTier(L, k, i));
            if (n) uiTextC(TextFormat("%d чел. · %s ₽/день", n, fmtMoney(w)), br.x - 96, br.y + 15, 13.5f, good, true);
            else uiTextC(TextFormat("никого · от %s ₽/день", fmtMoney(crewWage(k, crewTiered(k) ? 0 : 1))), br.x - 96, br.y + 15, 13, warn, false);
            if (eButton(br, n ? "Люди и заявки" : "Заявки", n ? cg : cb, 14)) { staffPick = k; return; }
        }
        cy += 7 * 48.0f + 2;
        uiText(TextFormat("Зарплаты по всем магазинам: %s ₽ в день · аренда: %s ₽ в день", fmtMoney(wagesPerDay()), fmtMoney(rentPerDay())), cx, cy, 14.5f, WHITE, true);
        uiText("Без кассира и без вас у кассы чеки пробиваются медленно, а в киоске покупателей в окно никто не обслужит.", cx, cy + 24, 13, dim);
        {   // шаг 5.31: управляющий сетью
            float ry = cy + 50;
            ui::card({cx, ry, cw, 63}, manager ? Color{38, 60, 52, 255} : Color{40, 47, 60, 255});
            uiText("Управляющий сетью", cx + 14, ry + 6, 17, WHITE, true, false);
            uiText("Нанимает людей, заказывает товар, строит магазины по вашим проектам; без вас — 85 % обычного дня", cx + 14, ry + 27, 13.0f, dim, false, false);
            uiText(TextFormat("%s ₽ сразу и %s ₽ в день · своих магазинов: %d (нужно 2)", fmtMoney(MGR_PRICE), fmtMoney(MGR_WAGE), mgrLots()), cx + 14, ry + 44, 13.0f, warn, false, false);
            Rectangle br = {cx + cw - 222, ry + 16, 210, 32};
            if (manager) { if (eButton(br, "Планы магазинов", cg, 14)) { pc = 8; return; } }
            else if (!managerReady()) uiTextC("нужен второй магазин", br.x + br.width / 2, br.y + 16, 13, dim, true);
            else if (eButton(br, TextFormat("Нанять · %s ₽", fmtMoney(MGR_PRICE)), cb, 14, money >= MGR_PRICE)) hireManager();
        }
    } else if (pc == 2) {
        // общая наценка, открытие
        uiText(L.open ? "Магазин открыт" : "Магазин закрыт", cx, cy + 4, 16, L.open ? good : warn, true);
        if (eButton({cx + 170, cy, 110, 28}, L.open ? "Закрыть" : "Открыть", L.open ? cn : cg, 13)) setOpen(!L.open);
        uiText(TextFormat("Общая наценка %d %%", (int)std::lround(L.markup * 100)), cx + 310, cy + 5, 15, WHITE, true);
        if (eButton({cx + 496, cy, 34, 28}, "−", cn, 17)) L.markup = std::clamp(std::round((L.markup - 0.05f) * 20) / 20, 0.0f, 2.0f);
        if (eButton({cx + 536, cy, 34, 28}, "+", cn, 17)) L.markup = std::clamp(std::round((L.markup + 0.05f) * 20) / 20, 0.0f, 2.0f);
        uiText(TextFormat("оценка %.1f из 5", L.rating * 5.0f), cx + 590, cy + 6, 14, L.rating > 0.66f ? good : L.rating > 0.4f ? warn : bad);
        cy += 40;
        // товары, которые есть в магазине (на полках и в коробках)
        std::vector<int> list;
        std::vector<int> stock(defs.size(), 0);
        for (const PlacedItem& it : L.items)
            if (defs[it.def].units > 0) stock[it.def] += qtyOf(it);
        std::vector<char> menu(defs.size(), 0);         // шаг 5.6: блюда, которые готовят на станциях этого магазина
        for (size_t d = 0; d < defs.size(); d++)
            if (defs[d].dish >= 0 && hasStation(cur, defs[d].dish)) { menu[d] = 1; stock[d] = dishReady(cur, defs[d].dish); }
        for (size_t d = 0; d < defs.size(); d++)
            if (defs[d].units > 0 && (stock[d] > 0 || menu[d] || (d < L.mk.size() && L.mk[d] >= 0) || (d < L.sold.size() && L.sold[d] + L.refused[d] > 0))) list.push_back((int)d);
        const float RH = 36;
        float c1 = cx, c2 = cx + cw * 0.36f, c3 = cx + cw * 0.46f, c4 = cx + cw * 0.63f, c5 = cx + cw * 0.74f;
        uiText("Товар", c1 + 44, cy, 12.5f, dim); uiText("Закупка", c2, cy, 12.5f, dim); uiText("Наценка", c3 + 40, cy, 12.5f, dim);
        uiText("Цена", c4, cy, 12.5f, dim); uiText("Сегодня: взяли / «дорого» · остаток", c5, cy, 12.5f, dim);
        cy += 20;
        int rows = std::max(1, (int)((y + h - 46 - cy) / RH));
        int maxScroll = std::max(0, (int)list.size() - rows);
        econScroll = std::clamp(econScroll, 0, maxScroll);
        if (list.empty()) uiText("На полках нет товара. Закажите его на «Рынке» и расставьте из коробок.", cx, cy + 10, 15, warn);
        for (int r = 0; r < rows && r + econScroll < (int)list.size(); r++) {
            int d = list[r + econScroll];
            const ItemDef& D = defs[d];
            float ry = cy + r * RH;
            ui::card({cx, ry, cw, RH - 4}, {40, 47, 60, 255});
            Rectangle tr = {cx + 3, ry + 2, RH - 8, RH - 8};
            ui::card(tr, {226, 229, 234, 255});
            Texture2D t = mdl::thumb(modelOf(d));
            if (t.id) DrawTexturePro(t, {0, 0, (float)t.width, -(float)t.height}, {tr.x + 1, tr.y + 1, tr.width - 2, tr.height - 2}, {0, 0}, 0, WHITE);
            uiText(clip(D.name, c2 - c1 - 52, 14).c_str(), c1 + 44, ry + 8, 14, WHITE, false, false);
            float cost = (float)D.price / D.units;
            float m = markupOf(cur, d);
            bool own = d < (int)L.mk.size() && L.mk[d] >= 0;
            uiText(TextFormat("%.0f ₽", cost), c2, ry + 8, 14, dim, false, false);
            if (eButton({c3, ry + 3, 30, RH - 10}, "−", cn, 16)) setItemMarkup(d, m - 0.05f);
            uiTextC(TextFormat("%d %%", (int)std::lround(m * 100)), c3 + 62, ry + RH / 2 - 2, 14, own ? WHITE : dim, true);
            if (eButton({c3 + 94, ry + 3, 30, RH - 10}, "+", cn, 16)) setItemMarkup(d, m + 0.05f);
            uiText(TextFormat("%d ₽", std::max(1, (int)std::lround(cost * (1 + m)))), c4, ry + 8, 14, good, true, false);
            int sd = d < (int)L.sold.size() ? L.sold[d] : 0, rf = d < (int)L.refused.size() ? L.refused[d] : 0;
            Color sc = rf > sd && rf > 1 ? bad : (m > D.tol ? warn : dim);
            const char* note = m > D.tol * 1.35f ? "почти никто не берёт" : m > D.tol ? "многим дорого" : m < D.tol * 0.45f ? "можно дороже" : "";
            uiText(TextFormat("%d / %d · %d шт.  %s", sd, rf, stock[d], note), c5, ry + 8, 13.5f, sc, false, false);
            if (own && eButton({cx + cw - 30, ry + 3, 26, RH - 10}, "×", cn, 15)) setItemMarkup(d, -1);
        }
        float by = y + h - 40;
        if (maxScroll > 0) {
            if (eButton({cx, by, 60, 30}, "▲", cn, 14, econScroll > 0)) econScroll--;
            if (eButton({cx + 66, by, 60, 30}, "▼", cn, 14, econScroll < maxScroll)) econScroll++;
        }
        uiText("Наценка у каждого товара своя: «×» возвращает общую. Дешёвое берут чаще, дорогую технику — только с малой наценкой.", cx + (maxScroll > 0 ? 140 : 0), by + 8, 12.5f, dim);
    } else if (pc == 5) {
        int lv = level();
        uiText(TextFormat("Уровень магазина %d", lv), cx, cy, 18, WHITE, true);
        if (lv < 6) {
            int a = XP_LV[lv], b = XP_LV[lv + 1];
            float k = std::clamp((float)(xp - a) / (b - a), 0.0f, 1.0f);
            DrawRectangleRounded({cx + 230, cy + 5, 260, 14}, 0.5f, 6, {20, 24, 32, 255});
            if (k > 0.02f) DrawRectangleRounded({cx + 230, cy + 5, 260 * k, 14}, 0.5f, 6, {230, 180, 70, 255});
            uiText(TextFormat("обслужено покупателей %d · до уровня %d ещё %d", xp, lv + 1, b - xp), cx + 504, cy + 3, 13.5f, dim);
        } else uiText(TextFormat("обслужено покупателей %d · высший уровень", xp), cx + 230, cy + 3, 13.5f, dim);
        cy += 34;
        float RH = std::min(74.0f, (y + h - 12 - cy) / 8);
        for (int g = 0; g < 8; g++) {
            const GroupInfo& G = GROUPS[g];
            float ry = cy + g * RH;
            bool has = (groups >> g) & 1u;
            ui::card({cx, ry, cw, RH - 6}, has ? Color{38, 60, 52, 255} : Color{40, 47, 60, 255});
            uiText(G.name, cx + 12, ry + 6, 16, WHITE, true, false);
            std::string names;
            for (const ItemDef& D : defs)
                if (D.units > 0 && D.grp == g && !D.made) { std::string n = D.name; size_t c = n.find(','); if (c != std::string::npos) n = n.substr(0, c); names += (names.empty() ? "" : ", ") + n; }
            if (G.note[0] && RH <= 62) names = std::string(G.note) + " · " + names;
            uiText(clip(names, cw - 250, 12.5f).c_str(), cx + 12, ry + 28, 12.5f, dim, false, false);
            if (G.note[0] && RH > 62) uiText(TextFormat("Особое оборудование: %s («Рынок» → «Холод и витрины»)", G.note), cx + 12, ry + 45, 12.5f, warn, false, false);
            Rectangle br = {cx + cw - 222, ry + (RH - 6 - 32) / 2, 210, 32};
            if (has) uiTextC("договор есть", br.x + br.width / 2, br.y + 16, 14, good, true);
            else if (lv < G.lvl) uiTextC(TextFormat("с уровня %d", G.lvl), br.x + br.width / 2, br.y + 16, 14, dim, true);
            else if (eButton(br, TextFormat("Договор · %s ₽", fmtMoney(G.cost)), cb, 14, money >= G.cost)) unlockGroup(g);
        }
    } else {
        long long rev = 0, cogs = 0; int checks = 0;
        for (const Lot& l : lots) { rev += l.dayRev; cogs += l.dayCogs; checks += l.dayChecks; }
        long long rentD = rentPerDay();
        uiText(TextFormat("Сегодня, день %d", day), cx, cy, 18, WHITE, true);
        cy += 30;
        auto row = [&](const char* name, long long v, Color c, bool sign) {
            uiText(name, cx, cy, 15, dim);
            const char* s = sign ? TextFormat("%s%s ₽", v < 0 ? "−" : "+", fmtMoney(v < 0 ? -v : v)) : TextFormat("%s ₽", fmtMoney(v));
            uiText(s, cx + 330 - uiMeasure(s, 15, true).x, cy, 15, c, true);
            cy += 23;
        };
        row(TextFormat("Выручка (чеков %d)", checks), rev, WHITE, false);
        row("Прибыль с продаж (наценка)", rev - cogs, rev - cogs > 0 ? good : dim, true);
        row("Потрачено на закупки и договоры", -dayBuy, dayBuy ? warn : dim, true);
        row("Аренда — спишется в полночь", -rentD, warn, true);
        if (wagesPerDay()) row("Зарплаты — спишутся в полночь", -wagesPerDay(), warn, true);
        if (dayThefts || dayCaught) row(TextFormat("Кражи: унесли %d, остановлено %d", dayThefts, dayCaught), -dayTheft, dayTheft ? bad : dim, true);
        if (loan.debt > 0) {
            row("Кредит — платёж в полночь", -std::min(loan.pay, loan.debt), warn, true);
            row(TextFormat("Долг банку (ещё %d дн.)", std::max(1, loan.days)), loan.debt, dim, false);
        }
        cy += 4;
        uiText("Аренда берётся каждый день: месячная плата, делённая на 30. Своё помещение аренды не требует.", cx, cy, 12.5f, dim);
        cy += 18;
        uiText("Покупатели ходят с 7:00 до 22:00, больше всего — в обед и с 17 до 20 часов. Ночь проходит быстро.", cx, cy, 12.5f, dim);
        // прошедшие дни
        float tx = cx + 380, ty = y + 50;
        uiText("Прошедшие дни", tx, ty, 18, WHITE, true);
        ty += 30;
        const float col[6] = {0, 56, 146, 236, 316, 396};
        const char* hn[6] = {"День", "Выручка", "С продаж", "Аренда", "Кражи", "Прибыль"};
        for (int k = 0; k < 6; k++) uiText(hn[k], tx + col[k], ty, 12.5f, dim);
        ty += 20;
        if (hist.empty()) uiText("Первый день ещё не закончился.", tx, ty, 14, dim);
        int from = std::max(0, (int)hist.size() - 9);
        for (int k = (int)hist.size() - 1; k >= from; k--) {
            const DayRec& r = hist[k];
            long long net = r.rev - r.cogs - r.rent - r.theft;
            uiText(TextFormat("%d", r.day), tx + col[0], ty, 14, WHITE);
            uiText(fmtMoney(r.rev), tx + col[1], ty, 14, WHITE);
            uiText(fmtMoney(r.rev - r.cogs), tx + col[2], ty, 14, dim);
            uiText(fmtMoney(r.rent), tx + col[3], ty, 14, dim);
            uiText(r.theft ? fmtMoney(r.theft) : "—", tx + col[4], ty, 14, r.theft ? bad : dim);
            uiText(TextFormat("%s%s", net < 0 ? "−" : "+", fmtMoney(net < 0 ? -net : net)), tx + col[5], ty, 14, net >= 0 ? good : bad, true);
            ty += 22;
        }
        float by = y + h - 46;
        if (eButton({cx, by, 300, 34}, "Закончить день — сразу 7:00 утра", cb, 14)) {
            skipNight();
            say(TextFormat("Утро, день %d. Магазин закрыт — откройте его (O)", day), 5.0f);
            pc = 0;
            return;
        }
        uiText("Магазин закроется, аренда за день спишется.", cx + 314, by + 9, 12.5f, dim);
    }
}

// ------------------------------------------------------------------ шаг 5.38: вид бизнеса
bool Shop::setBiz(int lot, int biz) {
    if (lot < 0 || lot >= (int)lots.size() || lots[lot].state == 0) return false;
    Lot& L = lots[lot];
    biz = std::clamp(biz, 0, 1);
    if (L.biz == biz) return true;
    if (biz == 1 && level() < 6) { say("Ресторан можно открыть с 6 уровня", 4.0f); return false; }
    if (biz == 1 && isKiosk(lot)) { say("Киоск слишком мал для ресторана", 4.0f); return false; }
    if (L.open) { say("Сначала закройте заведение", 4.0f); return false; }
    if (lot == cur) simClear();
    L.biz = biz;
    L.avgRev = 0; L.avgCogs = 0; L.avgChecks = 0;
    // люди другого вида бизнеса уходят: зарплата им больше не нужна
    unsigned keep = biz == 1 ? ((1u << 4) | (1u << 5) | (1u << 6) | (1u << 7)) : 63u;
    L.staff &= keep;
    layoutStamp++;
    save();
    say(biz == 1 ? "Теперь это ресторан: поставьте столы и плиту (Рынок → «Ресторан»), наймите шеф-повара и официанта"
                 : "Теперь это снова магазин: нужны касса, полки и товар", 7.0f);
    return true;
}

bool Shop::lotHas(int lot, const char* id) const {
    if (lot < 0 || lot >= (int)lots.size()) return false;
    int d = defIndex(id);
    if (d < 0) return false;
    for (const PlacedItem& it : lots[lot].items) if (it.def == d) return true;
    return false;
}

bool Shop::setWaiters(int lot, int n) {
    if (lot < 0 || lot >= (int)lots.size() || lots[lot].state == 0) return false;
    Lot& L = lots[lot];
    if (!(L.staff & 128u)) return false;
    n = std::clamp(n, 1, 3);
    if (n > L.waiters) {
        long long pay = (long long)STAFF[7].wage * (n - L.waiters);
        if (money < pay) { say("Не хватает денег на первую зарплату", 4.0f); return false; }
        money -= pay; dayBuy += pay;
        say(TextFormat("Официантов теперь %d: %s ₽ в день каждому", n, fmtMoney(STAFF[7].wage)), 4.0f);
    } else if (n < L.waiters) say(TextFormat("Официантов теперь %d", n), 3.0f);
    L.waiters = n;
    crewFix(L);
    save();
    return true;
}

// шаг 5.39: грязь в магазине, где игрока нет (пятна появляются за день работы без уборщика)
void Shop::dirtAway(int lot, int n) {
    if (lot < 0 || lot >= (int)lots.size() || lot == cur || !city) return;
    Lot& L = lots[lot];
    int keep = cur;
    setCurrent(lot);
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const P2& q : lp) { x0 = std::min(x0, q.x); y0 = std::min(y0, q.y); x1 = std::max(x1, q.x); y1 = std::max(y1, q.y); }
    for (int t = 0; t < n * 30 && n > 0 && (int)L.dirt.size() < DIRT_MAX && lp.size() >= 3; t++) {
        P2 q = {x0 + (x1 - x0) * GetRandomValue(0, 1000) / 1000.0f, y0 + (y1 - y0) * GetRandomValue(0, 1000) / 1000.0f};
        if (!insidePoly(q, 0.35f)) continue;
        bool nearOther = false;
        for (const P2& d : L.dirt) nearOther = nearOther || std::hypot(d.x - q.x, d.y - q.y) < 0.7f;
        if (nearOther) continue;
        L.dirt.push_back(q); n--;
    }
    if (keep >= 0) setCurrent(keep);
}
