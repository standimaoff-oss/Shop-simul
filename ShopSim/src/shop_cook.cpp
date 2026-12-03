// ShopSim - шаг 5.6: уличная еда. Блюдо нельзя купить и нельзя положить на полку: его готовят на станции по шагам.
// Ингредиенты приходят с рынка коробками, их загружают на станцию. Каждый шаг рецепта - отдельное нажатие E у станции;
// шаги "само" (обжарка) идут без игрока. Готовое лежит на тёплой полке (до 4 штук) и уходит покупателю в окно киоска
// или на кассе. Через 45 игровых минут готовое блюдо остывает и списывается.
#include "shop_priv.h"
#include "models.h"
#include "plat.h"
#include <string>

namespace {

struct Step { const char* doing; const char* label; float sec; bool self; };
struct Recipe {
    const char* dish;              // id блюда в каталоге
    const char* word;              // название для подсказок
    const char* ingName[3];
    int ns;
    Step st[5];
    const char* vis[5];            // что лежит на станции после k сделанных шагов (k = 1..ns-1)
    int at[5];                     // где лежит: 0 доска, 1 гриль
    Vector3 board, grill, ready;   // точки в осях модели станции (см. tools/items_extra.py)
    float readyDx;
};

const Recipe RECIPES[2] = {
    {"dish_shawarma", "Шаурма", {"мясо", "лаваш", "овощи и соус"}, 5,
     {{"Раскладываете лаваш", "разложить лаваш", 0.9f, false},
      {"Срезаете мясо с вертела", "срезать мясо с вертела", 1.8f, false},
      {"Кладёте овощи и соус", "положить овощи и соус", 1.4f, false},
      {"Заворачиваете", "завернуть", 1.1f, false},
      {"Шаурма обжаривается на гриле", "обжарить на гриле", 6.0f, true}},
     {nullptr, "prop_lavash", "prop_open", "prop_open", "dish_shawarma"}, {0, 0, 0, 0, 1},
     {-0.10f, 0.921f, 0.15f}, {-0.56f, 0.986f, 0.0f}, {-0.62f, 1.319f, -0.21f}, 0.22f},
    {"dish_hotdog", "Хот-дог", {"сосиски", "булочки", "кетчуп и горчица"}, 4,
     {{"Кладёте сосиску на ролики", "положить сосиску на гриль", 0.7f, false},
      {"Сосиска жарится", "обжарить сосиску", 5.0f, true},
      {"Разрезаете булочку", "разрезать булочку", 0.9f, false},
      {"Собираете хот-дог", "сосиску в булочку, полить соусом", 1.2f, false},
      {"", "", 0, false}},
     {nullptr, "prop_sausage", "prop_sausage", "prop_bun", nullptr}, {0, 1, 1, 0, 0},
     {0.20f, 0.916f, 0.14f}, {-0.25f, 1.036f, -0.02f}, {0.10f, 1.151f, -0.17f}, 0.12f},
};
const int READY_MAX = 4;
const float COLD_MIN = 45.0f;       // игровых минут, пока готовое блюдо можно продать

}  // namespace

int Shop::dishDef(int recipe) const { return recipe >= 0 && recipe < 2 ? defIndex(RECIPES[recipe].dish) : -1; }

Cooker* Shop::cooker(int lot, int item, bool create) {
    if (lot < 0 || lot >= (int)lots.size()) return nullptr;
    for (Cooker& c : lots[lot].cooks)
        if (c.item == item) return &c;
    if (!create) return nullptr;
    Cooker c; c.item = item;
    lots[lot].cooks.push_back(c);
    return &lots[lot].cooks.back();
}

static int recipeOf(const Shop& S, const Lot& L, int item) {
    for (const PlacedItem& it : L.items)
        if (it.id == item) return S.defs[it.def].cook;
    return -1;
}

bool Shop::hasStation(int lot, int recipe) const {
    if (lot < 0 || lot >= (int)lots.size()) return false;
    for (const PlacedItem& it : lots[lot].items)
        if (defs[it.def].cook == recipe) return true;
    return false;
}

int Shop::dishReady(int lot, int recipe) const {
    if (lot < 0 || lot >= (int)lots.size()) return 0;
    int n = 0;
    for (const Cooker& c : lots[lot].cooks)
        if (recipeOf(*this, lots[lot], c.item) == recipe) n += c.ready;
    return n;
}

bool Shop::dishCan(int lot, int recipe) const {
    if (lot < 0 || lot >= (int)lots.size()) return false;
    const Lot& L = lots[lot];
    for (const Cooker& c : L.cooks) {
        if (recipeOf(*this, L, c.item) != recipe) continue;
        if (c.ready > 0 || c.run || c.stage > 0 || (c.ing[0] > 0 && c.ing[1] > 0 && c.ing[2] > 0)) return true;
    }
    return false;
}

bool Shop::dishTake(int lot, int recipe) {
    if (lot < 0 || lot >= (int)lots.size()) return false;
    Lot& L = lots[lot];
    for (Cooker& c : L.cooks) {
        if (c.ready <= 0 || recipeOf(*this, L, c.item) != recipe) continue;
        c.ready--;
        if (c.ready == 0) c.age = 0;
        return true;
    }
    return false;
}

// Предмет под прицелом: kind 0 - печь или микроволновка, 1 - станция готовки. Широкую станцию проверяем в трёх точках.
int Shop::deviceAimed(Vector3 player, Vector3 dir, int kind) const {
    if (cur < 0 || !inside || lots[cur].state == 0) return 0;
    int best = 0;
    float bt = 3.0f;
    for (const PlacedItem& it : lots[cur].items) {
        const ItemDef& D = defs[it.def];
        if (kind == 0 ? D.oven <= 0 : D.cook < 0) continue;
        Matrix m = itemMatrix(it);
        int nx = D.w > 1.0f ? 3 : 1;
        for (int k = 0; k < nx; k++) {
            float lx = nx == 1 ? 0.0f : (k - 1) * D.w * 0.33f;
            for (float hy : {0.7f, 1.2f}) {
                Vector3 c = {m.m12 + m.m0 * lx, m.m13 + hy, m.m14 + m.m2 * lx};
                Vector3 oc = Vector3Subtract(c, player);
                float t = Vector3DotProduct(oc, dir);
                if (t < 0.15f || t > bt) continue;
                if (Vector3Distance(Vector3Add(player, Vector3Scale(dir, t)), c) > 0.5f) continue;
                bt = t; best = it.id;
            }
        }
    }
    return best;
}

bool Shop::cookLoad(int item) {
    if (!holding || cur < 0) return false;
    const ItemDef& D = defs[hold.def];
    int r = recipeOf(*this, lots[cur], item);
    if (D.ing < 0 || r < 0) return false;
    if (D.ing / 4 != r) { say(TextFormat("Это не для этой станции: %s", D.name.c_str()), 3.5f); return false; }
    Cooker* c = cooker(cur, item, true);
    int k = D.ing % 4;
    if (k > 2) return false;
    if (c->ing[k] >= 120) { say("На станции больше нет места для этого", 3.0f); return false; }
    c->ing[k] += hold.n;
    say(TextFormat("На станции: %s — %d", RECIPES[r].ingName[k], c->ing[k]), 3.5f);
    hold.n = 0; holding = false; boxOpen = false;
    save();
    return true;
}

bool Shop::cookPress(int lot, int item, bool quiet) {
    if (lot < 0 || lot >= (int)lots.size()) return false;
    int r = recipeOf(*this, lots[lot], item);
    if (r < 0 || r > 1) return false;
    const Recipe& R = RECIPES[r];
    Cooker* c = cooker(lot, item, true);
    if (c->run) return false;
    if (c->stage == 0) {
        if (c->ready >= READY_MAX) { if (!quiet) say("Тёплая полка заполнена: сначала продайте готовое", 3.5f); return false; }
        std::string miss;
        for (int k = 0; k < 3; k++)
            if (c->ing[k] <= 0) miss += (miss.empty() ? "" : ", ") + std::string(R.ingName[k]);
        if (!miss.empty()) { if (!quiet) say("Не хватает: " + miss + ". Закажите на рынке и принесите коробку к станции", 4.5f); return false; }
        for (int k = 0; k < 3; k++) c->ing[k]--;
    }
    c->run = true; c->prog = 0;
    return true;
}

// Ход готовки. Ручной шаг идёт, пока игрок стоит у станции (или пока работает повар), шаг "само" - всегда.
void Shop::cookStep(float dt, Vector3 player) {
    for (size_t li = 0; li < lots.size(); li++) {
        Lot& L = lots[li];
        if (L.cooks.empty() && !(L.staff & 8u)) continue;
        if (L.state == 0) continue;
        const bool chef = (L.staff & 8u) && !nightNow();
        if (chef)                               // повар сам заводит станции, даже если к ним ещё не подходили
            for (const PlacedItem& it : L.items)
                if (defs[it.def].cook >= 0) cooker((int)li, it.id, true);
        for (size_t k = L.cooks.size(); k-- > 0;) {
            int r = recipeOf(*this, L, L.cooks[k].item);
            if (r < 0 || r > 1) { L.cooks.erase(L.cooks.begin() + k); continue; }
            Cooker& c = L.cooks[k];
            const Recipe& R = RECIPES[r];
            if (chef && !c.run) {
                bool need = c.stage > 0 || c.ready < 2 || L.dishWant[r] > c.ready;
                if (need) cookPress((int)li, c.item, true);
            }
            if (!c.run) continue;
            const Step& st = R.st[c.stage];
            bool go = st.self || chef;
            if (!go && (int)li == cur && inside) {
                P2 pl = toL(player.x, player.z);
                for (const PlacedItem& it : L.items)
                    if (it.id == c.item) go = std::hypot(it.x - pl.x, it.y - pl.y) < 2.3f;
            }
            if (!go) continue;
            c.prog += dt;
            if (c.prog < st.sec) continue;
            c.prog = 0; c.run = false; c.stage++;
            if (c.stage >= R.ns) {
                c.stage = 0;
                if (c.ready == 0) c.age = 0;
                c.ready++;
                if ((int)li == cur && !chef) say(TextFormat("Готово: %s — на тёплой полке %d шт.", R.word, c.ready), 2.5f);
            } else if (R.st[c.stage].self) c.run = true;
        }
    }
}

void Shop::cookAge(float minutes) {
    for (Lot& L : lots)
        for (Cooker& c : L.cooks) {
            if (c.ready <= 0) { c.age = 0; continue; }
            c.age += minutes;
            if (c.age < COLD_MIN) continue;
            c.age = 0; c.ready--;
            int r = recipeOf(*this, L, c.item);
            if (r >= 0 && r < 2) notify(TextFormat("Остыло и списано: %s. Готовьте столько, сколько берут", RECIPES[r].word), 4.5f);
        }
}

void Shop::cookSubmit() {
    if (cur < 0) return;
    Lot& L = lots[cur];
    for (const Cooker& c : L.cooks) {
        int ii = findItem(c.item);
        if (ii < 0) continue;
        int r = defs[L.items[ii].def].cook;
        if (r < 0 || r > 1) continue;
        const Recipe& R = RECIPES[r];
        Matrix base = itemMatrix(L.items[ii]);
        auto put = [&](const char* id, Vector3 p) {
            int d = defIndex(id);
            int md = d >= 0 ? modelOf(d) : -1;
            if (md >= 0) mdl::dynAdd(md, MatrixMultiply(MatrixTranslate(p.x, p.y, p.z), base));
        };
        if (c.stage > 0 && c.stage < 5 && R.vis[c.stage]) put(R.vis[c.stage], R.at[c.stage] ? R.grill : R.board);
        for (int k = 0; k < c.ready && k < READY_MAX; k++) put(R.dish, {R.ready.x + R.readyDx * k, R.ready.y, R.ready.z});
    }
}

// Подсказка у станции. tone: 0 обычная, 1 хорошо, 2 внимание
bool Shop::cookHint(int item, std::string& l1, std::string& l2, int& tone, const char*& btn) const {
    if (cur < 0) return false;
    const Lot& L = lots[cur];
    int r = recipeOf(*this, L, item);
    if (r < 0 || r > 1) return false;
    const Recipe& R = RECIPES[r];
    Cooker none;
    const Cooker* c = &none;
    for (const Cooker& q : L.cooks) if (q.item == item) c = &q;
    std::string stock = TextFormat("%s %d · %s %d · %s %d · готово %d", R.ingName[0], c->ing[0], R.ingName[1], c->ing[1], R.ingName[2], c->ing[2], c->ready);
    tone = 0; btn = nullptr;
    if (holding) {
        const ItemDef& D = defs[hold.def];
        if (D.ing >= 0 && D.ing / 4 == r) { l1 = TextFormat("%s: загрузить %s", R.word, RECIPES[r].ingName[D.ing % 4]); l2 = plat::touch ? stock : "E или ЛКМ — выложить на станцию · " + stock; btn = "Загрузить"; tone = 1; }
        else { l1 = "Эта коробка не для этой станции"; l2 = stock; tone = 2; }
        return true;
    }
    if (c->run) {
        const Step& st = R.st[c->stage];
        int pct = (int)std::lround(100.0f * std::min(1.0f, c->prog / std::max(0.1f, st.sec)));
        l1 = TextFormat("%s… %d %%  (шаг %d из %d)", st.doing, pct, c->stage + 1, R.ns);
        l2 = st.self ? "идёт само — можно отойти к окну" : "стойте у станции";
        tone = st.self ? 0 : 1;
        return true;
    }
    if (c->stage == 0 && c->ready >= READY_MAX) { l1 = TextFormat("%s: тёплая полка заполнена", R.word); l2 = stock; tone = 2; return true; }
    if (c->stage == 0 && (c->ing[0] <= 0 || c->ing[1] <= 0 || c->ing[2] <= 0)) {
        l1 = TextFormat("%s: не хватает ингредиентов", R.word);
        l2 = stock + " · принесите коробки с рынка";
        tone = 2;
        return true;
    }
    l1 = TextFormat("%s, шаг %d из %d: %s", R.word, c->stage + 1, R.ns, R.st[c->stage].label);
    l2 = plat::touch ? stock : "E или ЛКМ · " + stock;
    btn = c->stage == 0 ? "Готовить" : "Дальше";
    tone = 1;
    return true;
}

// ------------------------------------------------------------------ для снимков и автотестов
// Обставить киоск: станция шаурмы и гриль для хот-догов у задней стены, тепловая витрина слева, стеллаж с напитками
// и микроволновка справа. mode 2 - ещё и прогнать цепочку готовки.
int Shop::debugKiosk(int mode) {
    if (cur < 0) return 0;
    Lot& lot = lots[cur];
    if (lot.state == 0) lot.state = 1;
    lot.items.clear(); lot.crates.clear(); lot.ovens.clear(); lot.cooks.clear(); lot.nextId = 1;
    groups |= 1u << 6;                    // договор "Выпечка и уличная еда"
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
    printf("KIOSK size %.2f x %.2f hand=%.0f\n", maxx - minx, maxy - miny, hand);
    auto put = [&](const char* id, float x, float y, float ang) -> int {
        int d = defIndex(id);
        if (d < 0) { printf("KIOSK нет предмета %s\n", id); return 0; }
        PlacedItem it;
        it.def = d; it.x = x; it.y = y; it.ang = ang; it.id = lot.nextId;
        std::string why;
        if (!validItem(it, why)) { printf("KIOSK %s не встал: %s\n", id, why.c_str()); return 0; }
        lot.nextId++;
        lot.items.push_back(it);
        return it.id;
    };
    auto fill = [&](int host, std::vector<const char*> goods) {
        int hi = findItem(host);
        if (hi < 0) return;
        const PlacedItem H = lot.items[hi];
        const ItemDef& HD = defs[H.def];
        P2 hu = {std::cos(H.ang), std::sin(H.ang)}, hv = {-hu.y * hand, hu.x * hand};
        size_t g = 0;
        for (const ItemLevel& l : HD.lv) {
            float x = l.x0 + 0.01f;
            for (int guard = 0; guard < 10 && !goods.empty(); guard++) {
                int d = defIndex(goods[g % goods.size()]);
                if (d < 0) break;
                const ItemDef& D = defs[d];
                if (x + D.w > l.x1 + 0.005f) break;
                PlacedItem it;
                it.def = d; it.host = host; it.ang = H.ang; it.h = H.h + l.y; it.id = lot.nextId;
                float mx = x + D.w / 2, mz = l.z1 - D.d / 2 - 0.01f;
                it.x = H.x + hu.x * mx + hv.x * mz; it.y = H.y + hu.y * mx + hv.y * mz;
                std::string why;
                if (validItem(it, why)) { lot.items.push_back(it); lot.nextId++; g++; x += D.w + 0.03f; }
                else { printf("KIOSK товар %s на %s: %s\n", D.id.c_str(), HD.id.c_str(), why.c_str()); g++; x += 0.1f; }
            }
        }
    };
    auto dim = [&](const char* id, bool depth) { int d = defIndex(id); return d < 0 ? 0.5f : (depth ? defs[d].d : defs[d].w); };
    const float A = PI;                               // лицом ко входу
    const float AL = -PI / 2 * hand, AR = PI / 2 * hand;      // лицом от левой стены внутрь, от правой внутрь
    float wall = 0.15f;
    // задняя стена
    float x = minx + 0.78f, yb = maxy - wall;
    int st = put("shawarma_station", x + dim("shawarma_station", false) / 2, yb - dim("shawarma_station", true) / 2, A);
    x += dim("shawarma_station", false) + 0.08f;
    int hd = 0;
    if (x + dim("hotdog_grill", false) < maxx - 0.5f) hd = put("hotdog_grill", x + dim("hotdog_grill", false) / 2, yb - dim("hotdog_grill", true) / 2, A);
    // левая стена: тепловая витрина
    int hc = put("hot_case", minx + wall + dim("hot_case", true) / 2, yb - 0.80f - dim("hot_case", false) / 2, AL);
    // правая стена: стеллаж с напитками и микроволновка
    int rk = put("rack_wire", maxx - wall - dim("rack_wire", true) / 2, yb - 0.02f - dim("rack_wire", false) / 2, AR);
    int mw = put("microwave", maxx - wall - dim("microwave", true) / 2, yb - 0.12f - dim("rack_wire", false) - dim("microwave", false) / 2, AR);
    if (hc) fill(hc, {"hot_pie", "hot_samsa", "hot_sosiska"});
    if (rk) fill(rk, {"goods_soda", "goods_chips", "goods_choco"});
    for (int id : {st, hd}) {
        if (!id) continue;
        Cooker* c = cooker(cur, id, true);
        c->ing[0] = c->ing[1] = c->ing[2] = 30;
        c->ready = mode == 3 ? 3 : 0;
        if (mode == 3) c->stage = id == st ? 3 : 1;
    }
    if (mw) { OvenJob j; j.item = mw; j.def = defIndex("hot_samsa"); j.n = 5; j.left = mode == 3 ? 0 : 3; if (j.def >= 0) lot.ovens.push_back(j); }
    Crate c1; c1.def = defIndex("frz_pie"); c1.n = 12; c1.x = minx + 0.45f; c1.y = miny + 0.42f;
    if (c1.def >= 0) lot.crates.push_back(c1);
    Crate c2; c2.def = defIndex("ing_meat"); c2.n = 30; c2.x = minx + 0.45f; c2.y = miny + 0.85f;
    if (c2.def >= 0) lot.crates.push_back(c2);
    rebuildItemFx();
    layoutStamp++;
    ServeWin sw;
    serveWindow(cur, sw);
    printf("KIOSK items=%d bad=%d window=%d wall=%d spots=%d at %.2f %.2f n %.1f %.1f\n", (int)lot.items.size(), checkItems(), (int)sw.ok, sw.wall, (int)sw.spots.size(), sw.c.x, sw.c.y, sw.n.x, sw.n.y);
    if (mode != 2 || !st) return (int)lot.items.size();
    // цепочка готовки: пять шагов шаурмы, каждый - отдельное нажатие; последний (гриль) идёт сам
    Cooker* c = cooker(cur, st, true);
    Vector3 here = {0, 0, 0};
    { int ii = findItem(st); V2 w = toW({lot.items[ii].x, lot.items[ii].y - 0.8f}); here = {w.x, 0, w.z}; }
    bool was = inside; inside = true;
    int presses = 0; float secs = 0;
    while (c->ready < 1 && secs < 60) {
        if (!c->run) { if (!cookPress(cur, st, true)) break; presses++; }
        cookStep(0.05f, here); secs += 0.05f;
    }
    printf("COOK shawarma presses=%d seconds=%.1f ready=%d ing=%d/%d/%d\n", presses, secs, c->ready, c->ing[0], c->ing[1], c->ing[2]);
    // далеко от станции ручной шаг стоит на месте
    cookPress(cur, st, true);
    Vector3 far = {here.x + 30, 0, here.z};
    for (int k = 0; k < 100; k++) cookStep(0.05f, far);
    printf("COOK away stage=%d run=%d prog=%.2f (ждёт игрока)\n", c->stage, (int)c->run, c->prog);
    for (int k = 0; k < 400 && (c->run || c->stage > 0); k++) { if (!c->run) cookPress(cur, st, true); cookStep(0.05f, here); }
    printf("COOK back ready=%d\n", c->ready);
    c->ing[1] = 0;
    bool np = cookPress(cur, st, false);
    printf("COOK no-lavash press=%d say=%s\n", (int)np, toast.c_str());
    c->ing[1] = 30;
    bool tk = dishTake(cur, 0);
    printf("COOK take=%d left=%d dishCan=%d\n", (int)tk, dishReady(cur, 0), (int)dishCan(cur, 0));
    cookAge(50);
    printf("COOK after 50 min ready=%d (остыло)\n", dishReady(cur, 0));
    // микроволновка: заморозка -> 4 минуты -> в руки
    if (mw) {
        lot.ovens.clear();
        hold = Crate(); hold.def = defIndex("frz_pie"); hold.n = 12; holding = true; boxOpen = false;
        bool l = ovenLoad(mw);
        printf("MW load=%d in=%d left=%.0f box=%d\n", (int)l, lot.ovens.empty() ? 0 : lot.ovens[0].n, lot.ovens.empty() ? 0.0f : lot.ovens[0].left, holding ? hold.n : 0);
        holding = false;
        hold = Crate(); hold.def = defIndex("dough_croissant"); hold.n = 16; holding = true;
        lot.ovens.clear();
        bool dl = ovenLoad(mw);
        printf("MW dough=%d say=%s\n", (int)dl, toast.c_str());
        holding = false;
    }
    inside = was;
    return (int)lot.items.size();
}
