// ShopSim - шаг 5.5: отделка помещения (краска стен, пол, плинтус) и страница "Персонал" на компьютере
#include "shop_priv.h"
#include "plat.h"

const PaintInfo PAINTS[12] = {
    {"белая", 246, 243, 236}, {"молочная", 240, 228, 204}, {"бежевая", 224, 204, 172}, {"персик", 244, 200, 168},
    {"жёлтая", 244, 222, 140}, {"оливковая", 182, 196, 150}, {"мята", 176, 220, 200}, {"голубая", 176, 208, 232},
    {"синяя", 96, 132, 180}, {"серая", 186, 190, 196}, {"графит", 92, 98, 108}, {"терракота", 198, 112, 84},
};
const FloorInfo FLOORS[8] = {
    {"Плитка светлая", M_INT_FLOOR, 2.4f, 900}, {"Бетон", M_INT_CONCRETE, 2.0f, 350}, {"Ламинат", M_INT_WOOD, 2.0f, 700},
    {"Паркет ёлочкой", M_INT_PARQUET, 2.2f, 1900}, {"Керамогранит", M_INT_GRANITE, 2.4f, 1500}, {"Мрамор бежевый", M_INT_MARBLE, 2.6f, 2400},
    {"Дубовая доска", M_INT_OAK, 2.0f, 1600}, {"Терраццо", M_INT_TERRAZZO, 2.4f, 1300},
};
const BaseInfo BASES[4] = {{"нет", 0, 0, 0, 0}, {"белый", 244, 244, 240, 220}, {"дуб", 176, 132, 84, 340}, {"тёмный", 58, 50, 46, 300}};

namespace {
struct FBtn { Rectangle r; int id; };          // 100+ краска, 200+ пол, 300+ плинтус, 90 - покрасить всё
std::vector<FBtn> finButtons() {
    std::vector<FBtn> b;
    const float x = 14, w = PANEL_W - 28;
    for (int k = 0; k < 12; k++) b.push_back({{x + (k % 6) * 46.0f, 190.0f + (k / 6) * 36.0f, 40, 30}, 100 + k});
    b.push_back({{x, 264, w, 30}, 90});
    for (int k = 0; k < 8; k++) b.push_back({{x + (k % 2) * (w / 2 + 2), 324.0f + (k / 2) * 34.0f, w / 2 - 2, 30}, 200 + k});
    for (int k = 0; k < 4; k++) b.push_back({{x + (k % 2) * (w / 2 + 2), 486.0f + (k / 2) * 34.0f, w / 2 - 2, 30}, 300 + k});
    b.push_back({{x, 558, w * 0.62f, 36}, 400});            // шаг 5.35: «Купить» и «Отмена» для примерки
    b.push_back({{x + w * 0.62f + 4, 558, w * 0.38f - 4, 36}, 401});
    return b;
}
long long round10(double v) { return (long long)std::lround(v / 10.0) * 10; }
int gFinHover = -1;
// шаг 5.35: примерка отделки. Нажатие на пол, плинтус или стену только показывает, как будет; деньги списываются по
// кнопке «Купить». Здесь лежит то, что было до примерки, - по «Отмене» (или если уйти из отделки) всё возвращается.
struct FinPrev { bool on = false; int lot = -1, floorKind = 0, base = 0; std::vector<int> paints; int seen = 0; } gPrev;
int gFinFrame = 0;
}  // namespace

long long Shop::finishCost() const {
    if (!gPrev.on || gPrev.lot < 0 || gPrev.lot >= (int)lots.size()) return 0;
    const Lot& lot = lots[gPrev.lot];
    const Premise& p = city->premises[gPrev.lot];
    long long cost = 0;
    for (size_t i = 0; i < lot.walls.size() && i < gPrev.paints.size(); i++)
        if (lot.walls[i].paint != gPrev.paints[i]) cost += round10(lot.walls[i].len() * p.ceil * PAINT_PRICE);
    if (lot.floorKind != gPrev.floorKind && lot.floorKind >= 0) cost += round10(p.area * FLOORS[lot.floorKind].price);
    if (lot.base != gPrev.base) {
        float len = 0;
        for (const Wall& w : lot.walls) len += w.len() * (w.outer ? 1.0f : 2.0f);
        cost += round10(len * BASES[lot.base].price);
    }
    return cost;
}
void Shop::finishRevert() {
    if (!gPrev.on) return;
    gPrev.on = false;
    if (gPrev.lot < 0 || gPrev.lot >= (int)lots.size()) return;
    Lot& lot = lots[gPrev.lot];
    lot.floorKind = gPrev.floorKind; lot.base = gPrev.base;
    for (size_t i = 0; i < lot.walls.size() && i < gPrev.paints.size(); i++) lot.walls[i].paint = gPrev.paints[i];
    if (gPrev.lot == cur) rebuild();
}
void Shop::finishTick() {
    gFinFrame++;
    if (gPrev.on && (gFinFrame - gPrev.seen > 3 || gPrev.lot != cur)) { finishRevert(); say("Примерка отменена — отделка осталась прежней", 3.0f); }
}

void Shop::finishUpdate(Vector2 m, bool overUI, bool clicked, int SW, int SH) {
    (void)SW; (void)SH;
    if (cur < 0) return;
    Lot& lot = lots[cur];
    const Premise& p = city->premises[cur];
    auto pay = [&](long long cost, const char* what) {
        if (money < cost) { say(TextFormat("%s стоит %s ₽ — не хватает денег", what, fmtMoney(cost)), 3.5f); return false; }
        money -= cost; dayBuy += cost;
        return true;
    };
    auto wallCostP = [&](const Wall& w) { return round10(w.len() * p.ceil * PAINT_PRICE); };
    (void)wallCostP;
    auto begin = [&]() {                                  // начать примерку: запомнить, что было
        if (gPrev.on) return;
        gPrev.on = true; gPrev.lot = cur; gPrev.floorKind = lot.floorKind; gPrev.base = lot.base; gPrev.seen = gFinFrame;
        gPrev.paints.clear();
        for (const Wall& w : lot.walls) gPrev.paints.push_back(w.paint);
    };
    if (clicked)
        for (const FBtn& b : finButtons()) {
            if (!CheckCollisionPointRec(m, b.r)) continue;
            if (b.id >= 100 && b.id < 112) paintSel = b.id - 100;
            else if (b.id == 90) {
                bool any = false;
                for (const Wall& w : lot.walls) if (w.paint != paintSel) any = true;
                if (!any) say("Все стены уже этого цвета", 2.5f);
                else { begin(); for (Wall& w : lot.walls) w.paint = paintSel; rebuild(); }
            } else if (b.id >= 200 && b.id < 208) {
                int k = b.id - 200;
                if (lot.floorKind == k && !gPrev.on) say("Этот пол уже уложен", 2.5f);
                else { begin(); lot.floorKind = k; rebuild(); }
            } else if (b.id >= 300 && b.id < 304) {
                int k = b.id - 300;
                if (lot.base == k && !gPrev.on) say(k ? "Такой плинтус уже стоит" : "Плинтуса и так нет", 2.5f);
                else { begin(); lot.base = k; rebuild(); }
            } else if (b.id == 400 && gPrev.on) {         // «Купить»: списать деньги за всё, что примерено
                long long cost = finishCost();
                if (cost <= 0) { gPrev.on = false; say("Ничего не изменилось", 2.0f); }
                else if (pay(cost, "Отделка")) { gPrev.on = false; save(); say(TextFormat("Отделка оплачена: %s ₽", fmtMoney(cost)), 3.0f); }
            } else if (b.id == 401 && gPrev.on) finishRevert();
            return;
        }
    // стена под курсором
    gFinHover = -1;
    P2 c;
    if (overUI || !mouseFloor(m, c)) return;
    float best = 0.45f;
    for (size_t i = 0; i < lot.walls.size(); i++) {
        const Wall& w = lot.walls[i];
        float d = segDist(c, {w.ax, w.ay}, {w.bx, w.by});
        if (d < best) { best = d; gFinHover = (int)i; }
    }
    const bool act = plat::touch ? plat::released() : clicked;
    if (act && gFinHover >= 0) {
        Wall& w = lot.walls[gFinHover];
        if (w.paint == paintSel) say("Эта стена уже такого цвета", 2.0f);
        else { begin(); lot.walls[gFinHover].paint = paintSel; rebuild(); }
    }
}

void Shop::finishPanel(int SW, int SH) {
    (void)SW;
    if (cur < 0) return;
    const Lot& lot = lots[cur];
    const Premise& p = city->premises[cur];
    const Color dim = {150, 160, 175, 255};
    Vector2 m = plat::pos();
    if (gFinHover >= 0 && gFinHover < (int)lot.walls.size()) {           // подсветка стены, которую покрасит нажатие
        const Wall& w = lot.walls[gFinHover];
        const PaintInfo& P = PAINTS[paintSel];
        for (float y : {FY + 0.05f, p.ceil - 0.05f})
            DrawLineEx(project({w.ax, w.ay}, y), project({w.bx, w.by}, y), 4, {P.r, P.g, P.b, 255});
        Vector2 s = project({(w.ax + w.bx) / 2, (w.ay + w.by) / 2}, p.ceil * 0.5f);
        const char* t = w.paint == paintSel ? "уже этого цвета" : TextFormat("примерить · %s ₽", fmtMoney(round10(w.len() * p.ceil * PAINT_PRICE)));
        float tw = uiMeasure(t, 14, true).x + 16;
        ui::pill({s.x - tw / 2, s.y - 12, tw, 24}, {10, 14, 22, 200});
        uiTextC(t, s.x, s.y, 14, WHITE, true);
    }
    uiText(TextFormat("Краска стен · %d ₽/м² · %s", PAINT_PRICE, PAINTS[paintSel].name), 14, 166, 14, dim);
    uiText("Пол · цена за м²", 14, 302, 14, dim);
    uiText("Плинтус · цена за метр", 14, 464, 14, dim);
    long long all = 0;
    for (const Wall& w : lot.walls) if (w.paint != paintSel) all += round10(w.len() * p.ceil * PAINT_PRICE);
    int curFloor = lot.floorKind >= 0 ? lot.floorKind : (p.type == "kiosk" ? 1 : (p.type == "unit" ? 2 : 0));
    if (gPrev.on) gPrev.seen = gFinFrame;
    const long long prevCost = finishCost();
    for (const FBtn& b : finButtons()) {
        bool hot = !plat::touch && CheckCollisionPointRec(m, b.r);
        if (b.id >= 400) {
            if (!gPrev.on) continue;
            Color c = b.id == 400 ? (money >= prevCost ? Color{38, 150, 78, 255} : Color{120, 96, 60, 255}) : Color{120, 60, 60, 255};
            if (hot) { c.r += 22; c.g += 22; c.b += 22; }
            ui::face(b.r, c);
            uiTextC(b.id == 400 ? TextFormat("КУПИТЬ · %s ₽", fmtMoney(prevCost)) : "Отмена", b.r.x + b.r.width / 2, b.r.y + b.r.height / 2, 14, WHITE, true);
            continue;
        }
        if (b.id >= 100 && b.id < 112) {
            const PaintInfo& P = PAINTS[b.id - 100];
            DrawRectangleRounded(b.r, 0.2f, 6, {P.r, P.g, P.b, 255});
            if (b.id - 100 == paintSel) DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 3, {60, 200, 110, 255});
            else if (hot) DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 2, WHITE);
            continue;
        }
        bool on = (b.id >= 200 && b.id < 208 && b.id - 200 == curFloor) || (b.id >= 300 && b.id < 304 && b.id - 300 == lot.base);
        Color c = on ? Color{46, 125, 70, 255} : (b.id == 90 ? Color{40, 100, 170, 255} : Color{52, 60, 74, 255});
        if (hot) { c.r += 22; c.g += 22; c.b += 22; }
        ui::face(b.r, c);
        float cx = b.r.x + b.r.width / 2, cy = b.r.y + b.r.height / 2;
        if (b.id == 90) uiTextC(all ? TextFormat("Примерить на все стены · %s ₽", fmtMoney(all)) : "Все стены этого цвета", cx, cy, 14, WHITE, true);
        else if (b.id >= 300) uiTextC(b.id == 300 ? "без плинтуса" : TextFormat("%s · %d ₽", BASES[b.id - 300].name, BASES[b.id - 300].price), cx, cy, 13, WHITE, true);
        else {
            const FloorInfo& F = FLOORS[b.id - 200];
            uiTextC(F.name, cx, cy - 6, 12.5f, WHITE, true);
            uiTextC(TextFormat("%s ₽", fmtMoney(F.price)), cx, cy + 8, 11.5f, {200, 210, 222, 255});
        }
    }
    if (SH > 690) {
        const char* help[] = {"Выберите краску и нажмите на стену —", "она перекрасится с обеих сторон.", "Пол и плинтус меняются сразу во всём", "помещении, в аренде тоже можно."};
        for (int i = 0; i < 4; i++) uiText(help[i], 14, 604.0f + i * 18, 13.5f, {170, 182, 196, 255});
    }
}

bool Shop::debugFinish(int floor, int base, int paint) {
    if (cur < 0) return false;
    Lot& lot = lots[cur];
    if (floor >= 0 && floor < 8) lot.floorKind = floor;
    if (base >= 0 && base < 4) lot.base = base;
    if (paint >= 0 && paint < 12) for (size_t i = 0; i < lot.walls.size(); i++) lot.walls[i].paint = (i % 3 == 2) ? (paint + 3) % 12 : paint;
    rebuild();
    return true;
}

// ------------------------------------------------------------------ для снимков и автотестов
// Обставить текущее помещение новыми отделами: mode 1 - пекарня и мясо, 2 - одежда, 3 - стеллажи и декор.
// Предметы ставятся рядами у длинных стен; на подходящие полки кладётся товар.
int Shop::demoDept(int mode) {
    if (cur < 0) return 0;
    Lot& lot = lots[cur];
    if (lot.state == 0) lot.state = 1;
    lot.items.clear(); lot.crates.clear(); lot.ovens.clear(); lot.nextId = 1;
    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (P2 q : lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
    auto put = [&](const char* id, float x, float y, float ang) -> int {
        int d = defIndex(id);
        if (d < 0) { printf("DEPT нет предмета %s\n", id); return 0; }
        PlacedItem it;
        it.def = d; it.x = x; it.y = y; it.ang = ang; it.id = lot.nextId;
        if (defs[d].kind == 3) it.h = city->premises[cur].ceil - 0.012f - FY - defs[d].h;
        std::string why;
        if (defs[d].kind != 2 && !validItem(it, why)) { printf("DEPT %s не встал: %s\n", id, why.c_str()); return 0; }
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
            float x = l.x0;
            for (int guard = 0; guard < 8 && !goods.empty(); guard++) {
                int d = defIndex(goods[g % goods.size()]);
                if (d < 0) break;
                const ItemDef& D = defs[d];
                if (x + D.w > l.x1 + 0.005f) break;
                PlacedItem it;
                it.def = d; it.host = host; it.ang = H.ang; it.h = H.h + l.y; it.id = lot.nextId;
                float mx = x + D.w / 2, mz = std::max(l.z0 + D.d / 2, std::min(l.z1 - D.d / 2, l.z1 - D.d / 2 - 0.01f));
                it.x = H.x + hu.x * mx + hv.x * mz; it.y = H.y + hu.y * mx + hv.y * mz;
                std::string why;
                if (validItem(it, why)) { lot.items.push_back(it); lot.nextId++; g++; x += D.w + 0.03f; }
                else { printf("DEPT товар %s на %s: %s\n", D.id.c_str(), HD.id.c_str(), why.c_str()); x += 0.12f; }
            }
        }
    };
    // ряд у дальней стены (спиной к ней) и ряд посередине
    float yBack = maxy - 0.55f, x = minx + 0.9f;
    const float A = PI;                  // перед предмета смотрит ко входу (в сторону меньших y)
    auto row = [&](const char* id, std::vector<const char*> goods, float gap = 0.12f) {
        int d = defIndex(id);
        if (d < 0) return 0;
        float w = defs[d].w, dd = defs[d].d;
        int h = put(id, x + w / 2, yBack - dd / 2 + 0.25f, A);
        x += w + gap;
        if (h && !goods.empty()) fill(h, goods);
        return h;
    };
    if (mode == 1) {
        row("oven_bakery", {});
        row("bakery_counter", {"bread_baguette", "bread_loaf", "bread_bun"});
        row("bakery_case", {"bread_croissant", "bread_bun"});
        row("meat_counter", {"goods_meat", "goods_chicken", "goods_mince"});
        row("fridge_open", {"goods_chicken", "goods_mince", "goods_sausage"});
        put("sign_bakery", minx + 2.6f, yBack - 1.2f, A);
        put("sign_meat", minx + 6.0f, yBack - 1.2f, A);
        put("board_chalk", minx + 1.0f, miny + 2.2f, A);
        int o = lot.items.empty() ? 0 : lot.items[0].id;
        if (o) { OvenJob j; j.item = o; j.def = defIndex("bread_baguette"); j.n = 12; j.left = 9; lot.ovens.push_back(j); }
        Crate c; c.def = defIndex("dough_croissant"); c.n = 16; c.x = minx + 1.2f; c.y = yBack - 1.5f;
        if (c.def >= 0) lot.crates.push_back(c);
    } else if (mode == 2) {
        row("rail_single", {"goods_tshirts"});
        row("rail_loft", {"goods_jackets", "goods_tshirts"});
        row("rack_scandi", {"goods_jeans", "goods_shoes"});
        row("mannequin", {});
        row("fitting_room", {});
        row("mirror_floor", {});
        put("sign_clothes", minx + 3.0f, yBack - 1.3f, A);
        put("rug", (minx + maxx) / 2, (miny + maxy) / 2 - 0.3f, 0);
        put("bench_soft", (minx + maxx) / 2, (miny + maxy) / 2 - 0.3f, 0);
    } else {
        row("rack_loft", {"goods_grocery", "goods_water"});
        row("rack_scandi", {"goods_condensed", "goods_salt"});
        row("rack_classic", {"goods_cheese", "goods_grocery"});
        row("rack_cube", {"goods_salt"});
        row("rack_wire", {"goods_water"});
        x = minx + 0.9f; yBack = (miny + maxy) / 2 + 0.3f;
        row("table_promo", {"goods_apples", "goods_condensed"}, 0.5f);
        row("bin_dump", {"goods_grocery"}, 0.5f);
        row("crate_stand", {"goods_apples"}, 0.5f);
        row("basket_stack", {}, 0.5f);
        row("banner_rollup", {}, 0.4f);
        row("lamp_floor", {}, 0.4f);
        row("screen_divider", {});
    }
    rebuildItemFx();
    layoutStamp++;
    printf("DEPT mode=%d items=%d bad=%d\n", mode, (int)lot.items.size(), checkItems());
    return (int)lot.items.size();
}

// автотест цепочки пекарни и персонала (флаг --baketest после --dept 1)
void Shop::debugBake() {
    if (cur < 0) return;
    Lot& L = lots[cur];
    auto bread = [&]() { int n = 0; for (const PlacedItem& it : L.items) if (defs[it.def].fresh) n += qtyOf(it); return n; };
    printf("BAKE start ovens=%d crates=%d bread=%d\n", (int)L.ovens.size(), (int)L.crates.size(), bread());
    if (L.ovens.empty()) return;
    int oven = L.ovens[0].item;
    printf("BAKE take-early=%d\n", (int)ovenTake(oven));
    bakeStep(10);
    bool t = ovenTake(oven);
    printf("BAKE take=%d holding=%d def=%s n=%d ovens=%d\n", (int)t, (int)holding, holding ? defs[hold.def].id.c_str() : "-", holding ? hold.n : 0, (int)L.ovens.size());
    for (PlacedItem& it : L.items) if (defs[it.def].fresh) it.qty = 1;          // витрина почти пуста
    int b0 = bread();
    if (holding) { int n = hold.n; int moved = fillPacks(cur, hold.def, n); hold.n = n; printf("BAKE fill moved=%d left=%d bread %d->%d\n", moved, n, b0, bread()); holding = false; }
    // пекарь: тесто из коробки -> печь -> витрина
    for (PlacedItem& it : L.items) if (defs[it.def].fresh) it.qty = 1;
    L.staff = 4; L.staffT = 0;
    staffStep(6.5f);
    printf("BAKE baker loaded ovens=%d crates=%d", (int)L.ovens.size(), (int)L.crates.size());
    if (!L.ovens.empty()) printf(" job=%s n=%d left=%.0f", defs[L.ovens[0].def].id.c_str(), L.ovens[0].n, L.ovens[0].left);
    printf("\n");
    bakeStep(26);
    b0 = bread();
    staffStep(6.5f);
    printf("BAKE baker unloaded ovens=%d crates=%d bread %d->%d\n", (int)L.ovens.size(), (int)L.crates.size(), b0, bread());
    long long m0 = money;
    L.staff = 7;
    printf("BAKE wages/day=%lld\n", (long long)wagesPerDay());
    skipNight();
    printf("BAKE night money %lld -> %lld bread=%d\n", m0, money, bread());
}


// ================================================================================ шаг 5.35: фасад магазина
// Вкладка «Фасад» редактора: название и цвет вывески, маркизы над окнами и дверями, цвет облицовки, цветы и фонари у входа.
// Окна и двери на фасаде ставит и убирает вкладка «Стены» (теперь и в арендованном помещении).
namespace {
const int FAC_SIGN = 2500, FAC_AWN = 9000, FAC_COLOR = 12000, FAC_FLOWERS = 3500, FAC_LAMPS = 4200;
const int FAC_GLOW = 6000, FAC_NY = 5000, FAC_M8 = 4000;       // шаг 5.59: подсветка витрин, новогоднее оформление, оформление к 8 Марта
const char* FAC_NAMES[] = {"МОЙ МАГАЗИН", "У ДОМА", "ЛАВКА", "ПРОДУКТЫ 24", "ВСЁ ДЛЯ ДОМА", "УДАЧНЫЙ", "СВЕЖЕСТЬ", "КОРЗИНКА", "ТЁПЛЫЙ ХЛЕБ", "ДОБРЫЙ ДЕНЬ", "МАРКЕТ", "ГАСТРОНОМ"};
const Color FAC_SIGNC[11] = {{24, 132, 84, 255}, {196, 30, 40, 255}, {24, 120, 60, 255}, {20, 80, 170, 255}, {235, 235, 230, 255}, {240, 170, 20, 255}, {60, 60, 66, 255},
                             {120, 40, 140, 255}, {0, 140, 150, 255}, {214, 90, 30, 255}, {150, 30, 60, 255}};
const Color FAC_AWNC[5] = {{70, 78, 92, 255}, {178, 40, 44, 255}, {34, 120, 70, 255}, {36, 78, 150, 255}, {196, 150, 40, 255}};
const Color FAC_WALLC[7] = {{120, 124, 130, 255}, {236, 228, 210, 255}, {214, 150, 120, 255}, {150, 178, 150, 255}, {140, 166, 200, 255}, {232, 200, 110, 255}, {86, 88, 96, 255}};
std::string gNameBuf;
struct FacBtn { Rectangle r; int id; };     // 500 название, 501 другое название, 510+ цвет вывески, 530+ маркиза, 540+ облицовка, 550 цветы, 551 фонари
std::vector<FacBtn> facButtons() {
    std::vector<FacBtn> b;
    const float x = 14, w = PANEL_W - 28;
    b.push_back({{x, 190, w, 40}, 500});
    b.push_back({{x, 236, w, 32}, 501});
    for (int i = 0; i < 11; i++) b.push_back({{x + i * (w / 11), 300, w / 11 - 3, 30}, 510 + i});
    for (int i = 0; i < 5; i++) b.push_back({{x + i * (w / 5), 364, w / 5 - 4, 34}, 530 + i});
    for (int i = 0; i < 7; i++) b.push_back({{x + i * (w / 7), 430, w / 7 - 4, 34}, 540 + i});
    b.push_back({{x, 482, w / 2 - 3, 34}, 550});
    b.push_back({{x + w / 2 + 3, 482, w / 2 - 3, 34}, 551});
    b.push_back({{x, 522, w, 34}, 552});            // шаг 5.59: подсветка витрин
    b.push_back({{x, 562, w / 2 - 3, 34}, 553});    // новогоднее оформление
    b.push_back({{x + w / 2 + 3, 562, w / 2 - 3, 34}, 554});      // к 8 Марта
    b.push_back({{x, 624, w, 38}, 560});           // расширение магазина
    return b;
}
void popUtf8(std::string& s) { while (!s.empty()) { unsigned char c = (unsigned char)s.back(); s.pop_back(); if ((c & 0xC0) != 0x80) break; } }
int lenUtf8(const std::string& s) { int n = 0; for (unsigned char c : s) if ((c & 0xC0) != 0x80) n++; return n; }
}

void Shop::facadeUpdate(Vector2 m, bool overUI, bool clicked, int SW, int SH) {
    (void)overUI; (void)SW; (void)SH;
    if (cur < 0) return;
    Lot& lot = lots[cur];
    auto pay = [&](int cost, const char* what) {
        if (money < cost) { say(TextFormat("Не хватает денег: нужно %s ₽", fmtMoney(cost))); return false; }
        money -= cost; say(TextFormat("%s: −%s ₽", what, fmtMoney(cost)));
        return true;
    };
    auto applyName = [&](const std::string& nm) {
        if (nm.empty() || nm == lot.name) return;
        if (!pay(FAC_SIGN, "Новая вывеска")) return;
        lot.name = nm; rebuildSigns(); save();
    };
    if (nameEdit) {
        for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) {
            if (c < 32 || c == 127 || lenUtf8(gNameBuf) >= 22) continue;
            int n = 0; const char* u8 = CodepointToUTF8(c, &n);
            gNameBuf.append(u8, (size_t)n);
        }
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) popUtf8(gNameBuf);
        bool done = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER), cancel = plat::back();
        if (clicked) { bool onField = false; for (const FacBtn& b : facButtons()) if (b.id == 500 && CheckCollisionPointRec(m, b.r)) onField = true; if (!onField) done = true; }
        if (cancel) nameEdit = false;
        else if (done) {
            nameEdit = false;
            size_t a = gNameBuf.find_first_not_of(' '), z = gNameBuf.find_last_not_of(' ');
            if (a != std::string::npos) applyName(gNameBuf.substr(a, z - a + 1));
        }
        return;
    }
    if (!clicked) return;
    for (const FacBtn& b : facButtons()) {
        if (!CheckCollisionPointRec(m, b.r)) continue;
        if (b.id == 500) { if (!plat::touch) { nameEdit = true; gNameBuf = lot.name; } else say("На телефоне название выбирается кнопкой ниже"); }
        else if (b.id == 501) {
            int k = 0; const int n = (int)(sizeof(FAC_NAMES) / sizeof(FAC_NAMES[0]));
            for (int i = 0; i < n; i++) if (lot.name == FAC_NAMES[i]) k = i + 1;
            applyName(FAC_NAMES[k % n]);
        }
        else if (b.id >= 510 && b.id < 521) { int v = b.id - 510; if (v != lot.signStyle && pay(FAC_SIGN, "Вывеска перекрашена")) { lot.signStyle = v; rebuildSigns(); save(); } }
        else if (b.id >= 530 && b.id < 535) { int v = b.id - 530; if (v != lot.awning && (v == 0 || pay(FAC_AWN, "Маркизы"))) { lot.awning = v; rebuild(); save(); } }
        else if (b.id >= 540 && b.id < 547) { int v = b.id - 540; if (v != lot.facColor && (v == 0 || pay(FAC_COLOR, "Облицовка фасада"))) { lot.facColor = v; rebuild(); save(); } }
        else if (b.id == 550) { if ((lot.deco & 1u) || pay(FAC_FLOWERS, "Цветы у входа")) { lot.deco ^= 1u; rebuild(); save(); } }
        else if (b.id == 551) { if ((lot.deco & 2u) || pay(FAC_LAMPS, "Фонари у входа")) { lot.deco ^= 2u; rebuild(); save(); } }
        else if (b.id == 552) { if ((lot.deco & 4u) || pay(FAC_GLOW, "Подсветка витрин")) { lot.deco ^= 4u; rebuild(); save(); } }
        else if (b.id == 553) { if ((lot.deco & 8u) || pay(FAC_NY, "Новогоднее оформление")) { lot.deco ^= 8u; lot.deco &= ~16u; rebuild(); save(); } }
        else if (b.id == 554) { if ((lot.deco & 16u) || pay(FAC_M8, "Оформление к 8 Марта")) { lot.deco ^= 16u; lot.deco &= ~8u; rebuild(); save(); } }
        else if (b.id == 560) extendShop();
        break;
    }
}

void Shop::facadePanel(int SW, int SH) {
    (void)SW;
    if (cur < 0) return;
    const Lot& lot = lots[cur];
    const Color dim = {150, 160, 175, 255};
    Vector2 m = plat::pos();
    uiText(TextFormat("Название · смена вывески %s ₽", fmtMoney(FAC_SIGN)), 14, 168, 14, dim);
    uiText(TextFormat("Цвет вывески · %s ₽", fmtMoney(FAC_SIGN)), 14, 278, 14, dim);
    uiText(TextFormat("Маркизы над окнами и дверями · %s ₽", fmtMoney(FAC_AWN)), 14, 342, 14, dim);
    uiText(TextFormat("Цвет облицовки фасада · %s ₽", fmtMoney(FAC_COLOR)), 14, 408, 14, dim);
    for (const FacBtn& b : facButtons()) {
        bool hot = !plat::touch && CheckCollisionPointRec(m, b.r);
        float cx = b.r.x + b.r.width / 2, cy = b.r.y + b.r.height / 2;
        if (b.id == 500) {
            DrawRectangleRounded(b.r, 0.2f, 6, nameEdit ? Color{250, 250, 244, 255} : Color{36, 42, 54, 255});
            DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 2, nameEdit ? Color{60, 200, 110, 255} : hot ? WHITE : Color{90, 100, 116, 255});
            std::string t = nameEdit ? gNameBuf + (((int)(GetTime() * 2) % 2) ? "|" : " ") : lot.name;
            uiTextC(t.c_str(), cx, cy, 17, nameEdit ? Color{20, 24, 30, 255} : WHITE, true);
            continue;
        }
        if (b.id >= 510 && b.id < 521) {
            DrawRectangleRounded(b.r, 0.2f, 6, FAC_SIGNC[b.id - 510]);
            if (b.id - 510 == lot.signStyle) DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 3, {60, 200, 110, 255}); else if (hot) DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 2, WHITE);
            continue;
        }
        if (b.id >= 530 && b.id < 535) {
            DrawRectangleRounded(b.r, 0.2f, 6, FAC_AWNC[b.id - 530]);
            if (b.id == 530) uiTextC("нет", cx, cy, 12.5f, WHITE, true);
            else for (int q = 1; q < 4; q += 2) DrawRectangle((int)(b.r.x + b.r.width * q / 4.0f), (int)b.r.y + 3, (int)(b.r.width / 4.0f), (int)b.r.height - 6, {244, 240, 230, 255});
            if (b.id - 530 == lot.awning) DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 3, {60, 200, 110, 255}); else if (hot) DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 2, WHITE);
            continue;
        }
        if (b.id >= 540 && b.id < 547) {
            DrawRectangleRounded(b.r, 0.2f, 6, FAC_WALLC[b.id - 540]);
            if (b.id == 540) uiTextC("дом", cx, cy, 12.0f, WHITE, true);
            if (b.id - 540 == lot.facColor) DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 3, {60, 200, 110, 255}); else if (hot) DrawRectangleRoundedLinesEx(b.r, 0.2f, 6, 2, WHITE);
            continue;
        }
        if (b.id == 560) {
            float st; long long cost; std::string why;
            bool ok = extendInfo(st, cost, why);
            Color c = ok ? Color{40, 104, 170, 255} : Color{52, 56, 64, 255};
            if (hot && ok) { c.r += 22; c.g += 22; c.b += 22; }
            ui::face(b.r, c);
            uiTextC(ok ? TextFormat("Расширить вглубь на %.0f м · %s ₽", st, fmtMoney(cost)) : "Расширение недоступно", cx, cy, 13.5f, ok ? WHITE : Color{150, 156, 166, 255}, true);
            uiText(ok ? TextFormat("Расширение магазина · уже +%.0f м из 8", lot.extD) : why.c_str(), 14, 604, 13.0f, dim);
            continue;
        }
        bool on = (b.id == 550 && (lot.deco & 1u)) || (b.id == 551 && (lot.deco & 2u)) || (b.id == 552 && (lot.deco & 4u)) || (b.id == 553 && (lot.deco & 8u)) || (b.id == 554 && (lot.deco & 16u));
        Color c = on ? Color{46, 125, 70, 255} : Color{52, 60, 74, 255};
        if (hot) { c.r += 22; c.g += 22; c.b += 22; }
        ui::face(b.r, c);
        if (b.id == 501) uiTextC("Другое название из списка", cx, cy, 13.5f, WHITE, true);
        else if (b.id == 550) uiTextC(on ? "Цветы: убрать" : TextFormat("Цветы у входа · %s ₽", fmtMoney(FAC_FLOWERS)), cx, cy, 12.5f, WHITE, true);
        else if (b.id == 551) uiTextC(on ? "Фонари: снять" : TextFormat("Фонари у входа · %s ₽", fmtMoney(FAC_LAMPS)), cx, cy, 12.5f, WHITE, true);
        else if (b.id == 552) uiTextC(on ? "Подсветка витрин: горит (снять)" : TextFormat("Подсветка витрин · %s ₽ · вечером +12 %% покупателей", fmtMoney(FAC_GLOW)), cx, cy, 12.5f, WHITE, true);
        else if (b.id == 553) uiTextC(on ? "Новый год: снять" : TextFormat("Новый год · %s ₽", fmtMoney(FAC_NY)), cx, cy, 12.5f, WHITE, true);
        else uiTextC(on ? "8 Марта: снять" : TextFormat("8 Марта · %s ₽", fmtMoney(FAC_M8)), cx, cy, 12.5f, WHITE, true);
    }
    uiText(holiday == 1 ? "Сейчас новогодние дни: украшенный магазин +15 % покупателей" : holiday == 2 ? "Скоро 8 Марта: украшенный магазин +15 % покупателей" : "Праздничное оформление даёт +15 % в свои дни", 14, 668, 11.5f, dim);
    if (SH > 760) {
        const char* help[] = {plat::touch ? "Название — кнопкой «из списка»." : "Нажмите на название и наберите своё,", plat::touch ? "" : "Enter — готово, Esc — отмена.",
                              "Окна и двери фасада — вкладка «Стены»:", "«Снос» убирает проём, «Дверь» и «Окно»", "ставят его на новое место."};
        for (int i = 0; i < 5; i++) uiText(help[i], 14, 688.0f + i * 16, 12.5f, {170, 182, 196, 255});
    }
}
