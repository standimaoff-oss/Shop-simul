// ShopSim - покупатели (этап 4): карта проходов, поиск пути, выбор товара, очередь, касса, выручка
//
// Торговля идёт только в том магазине, где сейчас находится игрок: он единственный работник.
// Покупатель приходит с улицы со списком из 1-4 товаров, идёт к полкам, смотрит на цену (наценку),
// берёт или отказывается, встаёт в очередь к кассе, платит и уходит с пакетом.
#include "shop_priv.h"
#include "snd.h"
#include "models.h"
#include "plat.h"
#include "traffic.h"
#include <queue>
#include <map>
#include <string>

namespace {

const float CS = 0.2f;              // клетка карты проходов, м
const float RAD = 0.26f;            // "радиус" покупателя
const int INF = 1 << 29;

enum { ST_APPROACH, ST_ENTER, ST_GOTO, ST_LOOK, ST_TAKE, ST_WAITQ, ST_TOQUEUE, ST_QUEUE, ST_PAY, ST_LEAVE, ST_EXIT, ST_AWAY, ST_GONE,
       ST_KWALK, ST_KQUEUE, ST_KSERVE };     // киоск: идёт к окну, стоит в очереди на улице, его обслуживают

struct Got { int item; int n; int price; int cost; int def; };      // что лежит в корзине: номер предмета в списке, штук, розничная цена и себестоимость

struct Cust {
    int id = 0;
    ppl::Inst in;
    P2 p;                           // место в осях помещения
    int state = ST_APPROACH;
    std::vector<P2> path; size_t pi = 0;
    std::vector<int> wants; std::vector<int> wantN; size_t wi = 0;
    int target = -1;                // предмет, к которому идёт
    P2 face;                        // куда повернуться на месте
    bool facing = false;
    std::vector<Got> basket;
    long long total = 0;
    int got = 0;                    // сколько позиций списка удалось купить
    float timer = 0, wait = 0, life = 0, speed = 1, tol = 0.5f, patience = 80;
    bool took = false, abandoned = false;
    float mud = 0, stepAcc = 0; bool leftFoot = false;      // шаг 5.19: грязь на обуви - оставляет следы на полу
    int reg = -1, qIdx = -1;
    P2 awayTo;
    traffic::Walker wk;             // прохожий, которым он был до магазина (и снова станет после)
    bool out = false;               // покупатель киоска: всё время на улице
    bool priced = false, waitDish = false, extra = false;
    float serveT = 0;
    std::vector<int> dishLater;     // блюда, которые он спросит на кассе (обычный магазин)
    std::vector<P2> way;            // как он обошёл киоск по дороге к окну (обратно пойдёт так же)
    std::string say; float sayT = 0; Color sayC{255, 255, 255, 255};
    bool thief = false, theftRolled = false, gateDone = false, guardDone = false;      // шаг 5.24: несёт товар мимо кассы
    // шаг 5.59: задержание (held: 0 нет, 1 ждёт решения, 2 ждёт полицию, 3 полицейский рядом, 4 уводят) и след для записи камеры
    int held = 0, holdBy = 0, recId = 0; float holdT = 0, copT = 0, awayT = 0; long long holdWorth = 0; bool fineNo = false;
    std::vector<P2> tr; float trT = 0;
};

// kind: 0 - кассовый аппарат на прилавке, 1 - кассовый бокс с лентой, 2 - касса самообслуживания (шаг 5.22)
struct Reg { int item; P2 pos; std::vector<P2> spots; std::vector<int> queue; int serving = 0; float prog = 0; int kind = 0; P2 seat{0, 0}; bool seatOk = false; P2 look{0, 0}; bool front = false; float zs = 1, side = 1; };
struct Floater { P2 p; float h; std::string text; Color col; float t; };

unsigned hashU(unsigned x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }

}  // namespace

struct SimImpl {
    Shop& S;
    explicit SimImpl(Shop& s) : S(s) {}

    int lot = -1, stamp = -1;
    // шаг 5.7: свои оси помещения - магазин продолжает жить, когда игрок ушёл и "текущим" стало другое помещение
    Shop::LFrame fr{};
    float handK = 1;
    V2 toW(P2 q) const { return {fr.o.x + fr.ex.x * q.x + fr.ey.x * q.y, fr.o.z + fr.ex.z * q.x + fr.ey.z * q.y}; }
    P2 toL(float wx, float wz) const { float dx = wx - fr.o.x, dz = wz - fr.o.z; return {dx * fr.ex.x + dz * fr.ex.z, dx * fr.ey.x + dz * fr.ey.z}; }
    std::vector<int> ids;                   // номера предметов на момент построения карты (индексы после перестановки съезжают)
    bool hold = false;                      // перестройка без разгона покупателей
    // работник зала: сам носит товар из коробок и из кузова на полки
    struct Hand {
        bool on = false, moving = false, fromTruck = false;
        P2 p{0, 0}, stand{0, 0}, face{0, 0};
        float ang = 0, timer = 0, think = 0, t = 0;
        int st = 0;                         // 0 ищет работу, 1 идёт к коробке, 2 берёт, 3 несёт к полке, 4 выкладывает
        std::vector<P2> path; size_t pi = 0;
        int job = -1;                       // какой товар собирается взять
        int def = -1, n = 0;                // что несёт
        int fill = -1, need = 0;            // номер упаковки, которую пополняет (-1 = ставит новую), сколько штук нужно
        PlacedItem slot;
        int done = 0;
    } hw;
    // карта проходов
    float x0 = 0, y0 = 0; int gw = 0, gh = 0;
    std::vector<unsigned char> walk;
    std::vector<int> dd;                    // расстояние по проходам до входа (в десятых долях клетки)
    std::vector<int> g, par, mark; int markNo = 0;
    P2 doorIn{0, 0}, doorOut{0, 0};
    P2 guardAt{0, 0}, guardLook{0, 0};     // шаг 5.25: место охранника у входа
    // шаг 5.59: полицейский, который приходит за задержанным (st: 0 идёт к нему, 1 говорит, 2 уводит, 3 уходит один)
    struct Cop { bool on = false, moving = false; int cust = 0, st = 0; P2 p; std::vector<P2> path; size_t pi = 0; float t = 0, ang = 0, ph = 0; } cop;
    bool navOk = false;
    std::vector<Reg> regs;
    std::vector<char> reach;                // по предметам помещения: к товару можно подойти
    // люди
    std::vector<Cust> cu;
    std::vector<Floater> fl;
    int nextId = 1;
    unsigned seed = 12345;
    float spawnT = 1.5f, statT = 0, saveT = 0;
    bool playerAtReg = false;
    // шаг 5.16: ручная касса. Кассира нет, игрок в магазине - покупателя обслуживает он сам:
    // пробивает товар, принимает карту или наличные и отсчитывает сдачу.
    struct Till {
        int cust = 0, reg = -1, scanned = 0, phase = 0;      // phase: 0 пробиваем, 4 выбор оплаты, 2 наличные, 3 терминал думает
        bool card = false, snooze = false;
        long long given = 0, change = 0, out = 0;
        float t = 0, flash = 0, msgT = 0;
        int mistakes = 0;
        std::string msg;
    } till;
    bool manualTill = false;
    int seat = -1;                          // шаг 5.22: за какой кассой стоит игрок (-1 - не за кассой)
    int tillServed = 0, tillMistakes = 0;   // за эту смену за кассой
    Cust* custById(int id) { for (Cust& c : cu) if (c.id == id) return &c; return nullptr; }
    void addDishes(Cust& c) {
        for (int d : c.dishLater) {
            if (tooDear(c, d)) { S.noteSale(lot, d, 0, true); speak(c, "Дорого!", {255, 120, 110, 255}); continue; }
            if (!S.dishTake(lot, S.defs[d].dish)) { speak(c, "Нет: " + shortName(d), {255, 200, 120, 255}); continue; }
            int price = unitPrice(d);
            c.basket.push_back({-1, 1, price, unitCost(d), d});
            c.total += price; c.got++;
        }
        c.dishLater.clear();
    }
    void tillStep(float dt, P2 pl) {
        const Lot& L = S.lots[lot];
        manualTill = !(L.staff & 1u) && !kiosk && S.cur == lot && S.inside && !S.editor && !S.autoTill;
        till.flash = std::max(0.0f, till.flash - dt); till.msgT = std::max(0.0f, till.msgT - dt);
        if (seat >= (int)regs.size() || (seat >= 0 && (regs[seat].kind == 2 || !manualTill))) { seat = -1; till = Till{}; }
        if (till.cust) {
            Cust* c = custById(till.cust);
            if (!c || c->state != ST_PAY || seat < 0 || till.reg != seat) { till = Till{}; return; }
            if (till.phase == 3) {                                  // терминал: «одобрено»
                till.t -= dt;
                if (till.t <= 0) { Cust& cc = *c; till = Till{}; tillServed++; snd::play(snd::CASH, 0.6f); pay(cc); }
            }
            return;
        }
        if (seat < 0) return;
        Reg& R = regs[seat];
        if (!R.serving) return;
        Cust* c = custById(R.serving);
        if (!c || c->state != ST_PAY) return;
        addDishes(*c);
        if (c->total <= 0 || c->basket.empty()) { pay(*c); return; }
        till = Till{};
        till.cust = c->id; till.reg = seat;
        unsigned h = hashU((unsigned)c->id * 2246822519u + (unsigned)c->total);
        till.card = h % 100 < 58;
        if (!till.card) {
            long long t = c->total, opts[6]; int n = 0;
            for (long long m : {50LL, 100LL, 500LL, 1000LL, 5000LL}) {
                long long v = (t + m - 1) / m * m;
                if (v > t && (n == 0 || opts[n - 1] != v)) opts[n++] = v;
            }
            till.given = (h >> 8) % 6 == 0 || n == 0 ? t : opts[(h >> 12) % std::min(n, 3)];
            till.change = till.given - t;
        }
        speak(*c, "Здравствуйте!", {220, 230, 245, 255});
    }
    // действие игрока: act 0 - главная кнопка, 1..7 - купюра в сдачу, 8 - убрать сдачу, 9 - отойти от кассы,
    // 10 - оплата картой, 11 - оплата наличными, 100 + i - пробить строку i корзины
    void tillAct(int act) {
        if (act == 9) { till = Till{}; seat = -1; return; }
        Cust* c = custById(till.cust);
        if (!c) return;
        static const long long BILL[7] = {1000, 500, 100, 50, 10, 5, 1};
        if (act >= 1 && act <= 7 && till.phase == 2) { till.out += BILL[act - 1]; snd::play(snd::COIN, 0.5f); return; }
        if (act == 8 && till.phase == 2) { till.out = 0; return; }
        if (act >= 100 && till.phase == 0) {
            int i = act - 100;
            if (i < till.scanned || i >= (int)c->basket.size()) return;
            std::swap(c->basket[i], c->basket[till.scanned]);
            act = 0;
        }
        if ((act == 10 || act == 11) && till.phase == 4) {
            if ((act == 10) != till.card) {
                till.mistakes++; tillMistakes++; till.msg = till.card ? "Покупатель платит картой" : "Покупатель платит наличными"; till.msgT = 2.5f;
                speak(*c, till.card ? "Я же картой!" : "У меня наличные", {255, 160, 120, 255}); snd::play(snd::WRONG, 0.6f);
                return;
            }
            if (till.card) { till.phase = 3; till.t = 1.1f; snd::play(snd::BEEP, 0.5f); }
            else till.phase = 2;
            return;
        }
        if (act != 0) return;
        if (till.phase == 0) {
            if (till.scanned < (int)c->basket.size()) { till.scanned++; till.flash = 0.25f; snd::play(snd::BEEP, 0.7f); }
            if (till.scanned >= (int)c->basket.size()) {
                till.phase = 4;
                speak(*c, till.card ? "Картой, пожалуйста" : "Наличными", {220, 230, 245, 255});
            }
            return;
        }
        if (till.phase == 2) {
            if (till.out < till.change) {
                till.mistakes++; tillMistakes++; till.msg = TextFormat("Не хватает %s ₽", fmtMoney(till.change - till.out)); till.msgT = 2.5f;
                speak(*c, "А сдача?", {255, 160, 120, 255}); snd::play(snd::WRONG, 0.6f);
                return;
            }
            long long extra = till.out - till.change;
            Cust& cc = *c; P2 rp = regs[till.reg].pos;
            till = Till{};
            tillServed++;
            snd::play(snd::CASH, 0.7f);
            pay(cc);
            if (extra > 0) { tillMistakes++; S.money -= extra; fl.push_back({rp, 1.85f, TextFormat("лишняя сдача −%s ₽", fmtMoney(extra)), {255, 150, 120, 255}, 2.6f}); }
        }
    }
    // шаг 5.6: киоск - торговля через окно
    bool kiosk = false, playerAtWin = false, seller = false;
    ServeWin win;
    P2 winIn{0, 0};
    std::vector<int> kq;                    // очередь у окна: номера покупателей
    float pend = 0;                         // сколько секунд ждём подходящего прохожего
    int owed = 0;                           // сколько покупателей уже должны были подойти
    int menuN = 0;
    P2 sb{0, 0}, st{1, 0}, sn{0, -1};       // откуда приходят покупатели: точка на фасаде, вдоль фасада, наружу
    std::vector<P2> wayPts;                 // точки у углов помещения снаружи: через них обходят киоск
    // сводка для панели
    int packs = 0, packsLeft = 0, unitsLeft = 0, kinds = 0, noAccess = 0;
    float zshare = 1.0f;            // средняя доля рынка по тому, что сейчас лежит на полках
    long long restockCost = 0;
    std::string whyClosed;

    // ---------------------------------------------------------------- случайные числа
    float rnd() { seed = hashU(seed + 0x9e3779b9U); return (seed >> 8) / 16777216.0f; }
    int rndi(int n) { return n <= 1 ? 0 : (int)(rnd() * n) % n; }

    // ---------------------------------------------------------------- карта
    int cellOf(P2 p) const {
        int cx = (int)std::floor((p.x - x0) / CS), cy = (int)std::floor((p.y - y0) / CS);
        if (cx < 0 || cy < 0 || cx >= gw || cy >= gh) return -1;
        return cy * gw + cx;
    }
    P2 centre(int c) const { return {x0 + (c % gw + 0.5f) * CS, y0 + (c / gw + 0.5f) * CS}; }
    bool free(P2 p) const { int c = cellOf(p); return c >= 0 && walk[c]; }
    bool lineFree(P2 a, P2 b) const {
        float d = std::hypot(b.x - a.x, b.y - a.y);
        int n = std::max(1, (int)std::ceil(d / (CS * 0.5f)));
        for (int i = 0; i <= n; i++) {
            float t = (float)i / n;
            if (!free({a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t})) return false;
        }
        return true;
    }
    int nearestFree(P2 p, float maxd) const {
        int best = -1; float bd = maxd;
        int r = (int)std::ceil(maxd / CS) + 1, c0 = cellOf(p);
        if (c0 < 0) return -1;
        int cx = c0 % gw, cy = c0 / gw;
        for (int y = std::max(0, cy - r); y <= std::min(gh - 1, cy + r); y++)
            for (int x = std::max(0, cx - r); x <= std::min(gw - 1, cx + r); x++) {
                int c = y * gw + x;
                if (!walk[c]) continue;
                P2 q = centre(c);
                float d = std::hypot(q.x - p.x, q.y - p.y);
                if (d < bd) { bd = d; best = c; }
            }
        return best;
    }
    // отрезок проходит сквозь стену (не через дверной проём)?
    bool crossesWall(P2 a, P2 b) const {
        for (const Wall& w : S.lots[lot].walls) {
            float wx = w.bx - w.ax, wy = w.by - w.ay, l = std::hypot(wx, wy);
            if (l < 0.05f) continue;
            float dx = b.x - a.x, dy = b.y - a.y;
            float den = dx * wy - dy * wx;
            if (std::fabs(den) < 1e-6f) continue;
            float t = ((w.ax - a.x) * wy - (w.ay - a.y) * wx) / den;
            float u = ((w.ax - a.x) * dy - (w.ay - a.y) * dx) / den;
            if (t < 0 || t > 1 || u < 0 || u > 1) continue;
            float s = u * l;
            bool door = false;
            for (const Opening& o : w.ops)
                if (o.kind != 1 && std::fabs(s - o.pos) < o.w * 0.5f) door = true;
            if (!door) return true;
        }
        return false;
    }

    // перестройка карты проходов. Покупателей не разгоняем: тот же магазин, просто что-то переставили или выложили товар
    void build() {
        bool soft = lot == S.cur && lot >= 0 && navOk && !kiosk && !cu.empty();
        std::vector<int> oldIds = ids;
        std::vector<Reg> oldRegs;
        if (soft) { oldRegs = regs; hold = true; }
        build0();
        hold = false;
        ids.clear();
        if (lot >= 0) for (const PlacedItem& it : S.lots[lot].items) ids.push_back(it.id);
        if (!soft) return;
        if (!navOk || kiosk) { clear(); return; }
        resume(oldIds, oldRegs);
    }

    void resume(const std::vector<int>& oldIds, const std::vector<Reg>& oldRegs) {
        Lot& L = S.lots[lot];
        std::map<int, int> now;
        for (size_t i = 0; i < L.items.size(); i++) now[L.items[i].id] = (int)i;
        auto remap = [&](int idx) {
            if (idx < 0 || idx >= (int)oldIds.size()) return -1;
            auto f = now.find(oldIds[idx]);
            return f == now.end() ? -1 : f->second;
        };
        std::vector<int> regMap(oldRegs.size(), -1);
        for (size_t r = 0; r < oldRegs.size(); r++) {
            int ni = remap(oldRegs[r].item);
            for (size_t q = 0; q < regs.size(); q++)
                if (regs[q].item == ni) { regMap[r] = (int)q; regs[q].queue = oldRegs[r].queue; regs[q].serving = oldRegs[r].serving; regs[q].prog = oldRegs[r].prog; }
        }
        for (Cust& c : cu) {
            for (Got& gt : c.basket) gt.item = remap(gt.item);
            c.target = remap(c.target);
            if (c.out || c.state == ST_APPROACH || c.state == ST_EXIT || c.state == ST_AWAY || c.state == ST_GONE || c.state >= ST_KWALK) continue;
            if (c.state != ST_ENTER && !free(c.p)) { int n = nearestFree(c.p, 2.5f); if (n >= 0) c.p = centre(n); }
            if (c.reg >= 0) c.reg = c.reg < (int)regMap.size() ? regMap[c.reg] : -1;
            switch (c.state) {
            case ST_GOTO: case ST_LOOK: case ST_WAITQ: nextWant(c); break;
            case ST_TAKE: if (c.target < 0) nextWant(c); break;
            case ST_TOQUEUE: case ST_QUEUE: case ST_PAY:
                if (c.reg < 0) { c.qIdx = -1; nextWant(c); }
                else if (c.state != ST_PAY) { c.qIdx = -1; c.state = ST_TOQUEUE; }
                break;
            case ST_LEAVE: if (!findPath(c.p, doorIn, c.path)) c.path = {doorIn}; c.pi = 0; break;
            default: break;
            }
        }
        hw.st = 0; hw.path.clear(); hw.pi = 0;
        if (hw.on && !free(hw.p)) { int n = nearestFree(hw.p, 2.5f); if (n >= 0) hw.p = centre(n); }
    }

    void build0() {
        // очередь у окна киоска стоит на улице и от расстановки внутри не зависит: её при перестановке не разгоняем
        bool keep = kiosk && win.ok && lot == S.cur && lot >= 0;
        if (!keep && !hold) clear();        // товар из корзин - обратно на полки (ещё по старому помещению)
        lot = S.cur; stamp = S.layoutStamp;
        if (lot >= 0) { fr = S.frameOf(lot); handK = S.hand; }
        navOk = false; regs.clear(); reach.clear(); seat = -1; till = Till{};
        kiosk = false; win = ServeWin();
        if (lot < 0) return;
        Lot& L = S.lots[lot];
        kiosk = S.isKiosk(lot);
        if (kiosk) {
            S.serveWindow(lot, win);
            if (win.ok) { winIn = {win.c.x - win.n.x * 0.62f, win.c.y - win.n.y * 0.62f}; sb = win.c; st = win.t; sn = win.n; }
        }
        if (keep && !win.ok) clear();
        wayPts.clear();
        if (kiosk && win.ok) {               // углы киоска, отступив наружу: прохожий с другой стороны обойдёт его вокруг
            P2 cen{0, 0};
            for (P2 q : S.lp) { cen.x += q.x; cen.y += q.y; }
            cen.x /= std::max<size_t>(1, S.lp.size()); cen.y /= std::max<size_t>(1, S.lp.size());
            for (P2 q : S.lp) {
                float dx = q.x - cen.x, dy = q.y - cen.y, d = std::hypot(dx, dy);
                if (d < 0.1f) continue;
                P2 o = {q.x + dx / d * 1.25f, q.y + dy / d * 1.25f};
                V2 w = toW(o);
                if (!S.city->blocked(w.x, w.z, 0.3f)) wayPts.push_back(o);
            }
        }
        float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
        for (P2 q : S.lp) { minx = std::min(minx, q.x); maxx = std::max(maxx, q.x); miny = std::min(miny, q.y); maxy = std::max(maxy, q.y); }
        x0 = minx - 0.4f; y0 = miny - 0.4f;
        gw = (int)std::ceil((maxx - minx + 0.8f) / CS); gh = (int)std::ceil((maxy - miny + 0.8f) / CS);
        if (gw <= 2 || gh <= 2 || gw * gh > 400000) return;
        walk.assign((size_t)gw * gh, 0);
        // игрок перешагивает коробки и таблички на полу, а покупатели их обходят
        std::vector<Shop::Obb> low;
        for (const PlacedItem& it : L.items) {
            const ItemDef& D = S.defs[it.def];
            if (D.kind > 1 || D.solid || it.host || it.h > 0.05f || D.h < 0.2f || D.id == "antitheft_gate") continue;      // сквозь рамки проходят
            low.push_back(S.obbOf(it));
        }
        for (int c = 0; c < gw * gh; c++) {
            P2 q = centre(c);
            bool ok = S.insidePoly(q, 0.0f) && !S.collide(q, RAD);
            for (size_t k = 0; k < low.size() && ok; k++) {
                const Shop::Obb& o = low[k];
                float dx = q.x - o.c.x, dy = q.y - o.c.y;
                float qu = std::fabs(dx * o.u.x + dy * o.u.y) - o.hu, qv = std::fabs(-dx * o.u.y + dy * o.u.x) - o.hv;
                if (qu < 0.2f && qv < 0.2f) ok = false;
            }
            walk[c] = ok;
        }
        // вход
        const Premise& pr = S.city->premises[lot];
        const Wall& dw = L.walls[pr.doorEdge];
        float dpos = pr.doorT * dw.len();
        for (const Opening& o : dw.ops)
            if (o.kind == 2) dpos = o.pos;
        doorOut = {dpos, -1.0f};
        if (!kiosk) { sb = {dpos, 0}; st = {1, 0}; sn = {0, -1}; }
        int dc = nearestFree({dpos, 0.75f}, 1.6f);
        if (dc < 0) return;
        doorIn = centre(dc);
        guardAt = doorIn; guardLook = {dpos, 3.2f};              // шаг 5.25: охранник встаёт сбоку от двери, лицом в зал
        {
            bool found = false;
            for (float dep : {0.5f, 0.8f, 1.2f}) {
                for (float off : {1.3f, -1.3f, 1.7f, -1.7f, 2.2f, -2.2f}) {
                    P2 q = {dpos + off, dep};
                    if (free(q) && std::hypot(q.x - doorIn.x, q.y - doorIn.y) > 1.0f) { guardAt = q; found = true; break; }
                }
                if (found) break;
            }
            if (std::getenv("SHOPSIM_GUARDDBG")) printf("GUARD dpos=%.2f doorIn=%.2f %.2f at=%.2f %.2f found=%d\n", dpos, doorIn.x, doorIn.y, guardAt.x, guardAt.y, (int)found);
        }
        // расстояния до входа
        dd.assign((size_t)gw * gh, INF);
        typedef std::pair<int, int> QI;
        std::priority_queue<QI, std::vector<QI>, std::greater<QI>> pq;
        dd[dc] = 0; pq.push({0, dc});
        static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        while (!pq.empty()) {
            QI t = pq.top(); pq.pop();
            int c = t.second;
            if (t.first > dd[c]) continue;
            int cx = c % gw, cy = c / gw;
            for (int k = 0; k < 8; k++) {
                int nx = cx + DX[k], ny = cy + DY[k];
                if (nx < 0 || ny < 0 || nx >= gw || ny >= gh) continue;
                int n = ny * gw + nx;
                if (!walk[n]) continue;
                if (k >= 4 && (!walk[cy * gw + nx] || !walk[ny * gw + cx])) continue;      // углы не срезаем
                int nd = t.first + (k < 4 ? 10 : 14);
                if (nd < dd[n]) { dd[n] = nd; pq.push({nd, n}); }
            }
        }
        g.assign((size_t)gw * gh, 0); par.assign((size_t)gw * gh, -1); mark.assign((size_t)gw * gh, 0); markNo = 0;
        navOk = true;
        // кассы: место покупателя - свободная клетка рядом, ближайшая ко входу; очередь тянется от неё в сторону входа
        const int regDef = S.defIndex("cash_register"), beltDef = S.defIndex("checkout_belt"), selfDef = S.defIndex("self_checkout");
        for (size_t i = 0; i < L.items.size(); i++) {
            const PlacedItem& it = L.items[i];
            const int rkind = it.def == regDef ? 0 : it.def == beltDef && beltDef >= 0 ? 1 : it.def == selfDef && selfDef >= 0 ? 2 : -1;
            if (rkind < 0) continue;
            P2 rp = {it.x, it.y};
            const P2 iu = {std::cos(it.ang), std::sin(it.ang)}, iv = {-iu.y * S.hand, iu.x * S.hand};   // оси модели: ширина и «перед»
            int best = -1; float bs = 1e9f;
            if (rkind == 0) {
                int c0 = cellOf(rp);
                if (c0 < 0) continue;
                int cx = c0 % gw, cy = c0 / gw, r = 8;
                for (int y = std::max(0, cy - r); y <= std::min(gh - 1, cy + r); y++)
                    for (int x = std::max(0, cx - r); x <= std::min(gw - 1, cx + r); x++) {
                        int c = y * gw + x;
                        if (!walk[c] || dd[c] >= INF) continue;
                        P2 q = centre(c);
                        float d = std::hypot(q.x - rp.x, q.y - rp.y);
                        if (d < 0.5f || d > 1.45f || crossesWall(q, rp)) continue;
                        float sc = dd[c] * 0.02f + std::fabs(d - 0.8f) * 1.5f;
                        if (sc < bs) { bs = sc; best = c; }
                    }
            } else {
                // бокс с лентой: покупатель платит у терминала, перед зоной упаковки; самообслуживание - перед экраном
                const float ax = rkind == 1 ? 0.32f : 0.12f, az = rkind == 1 ? 0.45f + 0.42f : 0.30f + 0.45f;
                P2 tp = {rp.x + iu.x * ax + iv.x * az, rp.y + iu.y * ax + iv.y * az};
                for (int c = 0; c < gw * gh; c++) {
                    if (!walk[c] || dd[c] >= INF) continue;
                    P2 q = centre(c);
                    float d = std::hypot(q.x - tp.x, q.y - tp.y);
                    if (d > 0.7f || crossesWall(q, tp)) continue;
                    if (d < bs) { bs = d; best = c; }
                }
            }
            // шаг 5.35: прилавок - покупатель встаёт прямо напротив кассы (со стороны, обратной её клавишам), если эта
            // сторона ближе ко входу, чем сторона продавца; товар он выкладывает на стол
            bool frontSide = false; float frontZs = 1.0f, frontSd = 1.0f;
            if (rkind == 0) {
                auto nearCell = [&](P2 t) { int bc = -1; float bd = 0.42f;
                    for (int c = 0; c < gw * gh; c++) { if (!walk[c] || dd[c] >= INF) continue; P2 q = centre(c); float d = std::hypot(q.x - t.x, q.y - t.y);
                        if (d < bd && !crossesWall(q, t)) { bd = d; bc = c; } }
                    return bc; };
                int host = -1;
                for (size_t h2 = 0; h2 < L.items.size(); h2++) if (L.items[h2].id == it.host) host = (int)h2;
                float half = host >= 0 ? std::max(0.35f, S.defs[L.items[host].def].d * 0.5f) : 0.40f;
                for (float off : {half + 0.38f, half + 0.62f, 0.95f}) {
                    int cf = nearCell({rp.x - iv.x * off, rp.y - iv.y * off}), cb = nearCell({rp.x + iv.x * off, rp.y + iv.y * off});
                    if (cf < 0 && cb < 0) continue;
                    frontSide = true;
                    if (cf >= 0 && (cb < 0 || dd[cb] >= dd[cf])) { best = cf; frontZs = 1.0f; } else { best = cb; frontZs = -1.0f; }
                    // товар и покупатель - слева от кассы, если смотреть глазами продавца (справа на экране - панель кассы)
                    V2 w0 = S.toW(rp), wf = S.toW({rp.x - iv.x * frontZs, rp.y - iv.y * frontZs}), wu = S.toW({rp.x + iu.x, rp.y + iu.y});
                    float rx = -(wf.z - w0.z), rz = wf.x - w0.x;
                    frontSd = (wu.x - w0.x) * rx + (wu.z - w0.z) * rz > 0 ? -1.0f : 1.0f;
                    int cs = nearCell({rp.x - iv.x * off * frontZs + iu.x * frontSd * 0.45f, rp.y - iv.y * off * frontZs + iu.y * frontSd * 0.45f});
                    if (cs >= 0) best = cs; else frontSd *= 0.0001f;
                    break;
                }
            }
            if (best < 0) continue;
            Reg R;
            R.item = (int)i; R.pos = rp; R.kind = rkind; R.front = frontSide; R.zs = frontZs; R.side = frontSd >= 0 ? 1.0f : -1.0f;
            {   // где стоит кассир (или игрок за кассой) и куда он смотрит
                P2 sp0 = centre(best);
                float mx = rp.x - sp0.x, my = rp.y - sp0.y, ml = std::max(0.05f, std::hypot(mx, my));
                R.seat = rkind == 1 ? P2{rp.x - iu.x * 0.02f - iv.x * 0.86f, rp.y - iu.y * 0.02f - iv.y * 0.86f} : P2{rp.x + mx / ml * 0.75f, rp.y + my / ml * 0.75f};
                R.look = rkind == 1 ? P2{rp.x + iu.x * 0.10f + iv.x * 0.40f, rp.y + iu.y * 0.10f + iv.y * 0.40f} : P2{(rp.x + sp0.x * 2) / 3, (rp.y + sp0.y * 2) / 3};
                if (frontSide) {
                    float dc = std::hypot(sp0.x - rp.x, sp0.y - rp.y);
                    const float lat = std::fabs(frontSd) > 0.5f ? frontSd * 0.45f : 0.0f;
                    dc = std::max(0.75f, std::fabs((sp0.x - rp.x) * iv.x + (sp0.y - rp.y) * iv.y));
                    R.seat = {rp.x + iv.x * dc * frontZs + iu.x * lat, rp.y + iv.y * dc * frontZs + iu.y * lat};
                    R.look = {rp.x - iv.x * 0.20f * frontZs + iu.x * lat, rp.y - iv.y * 0.20f * frontZs + iu.y * lat};
                }
                int sc = cellOf(R.seat);
                R.seatOk = sc >= 0 && walk[sc] && !crossesWall(R.seat, rkind == 1 ? R.seat : rp);
                if (!R.seatOk && rkind == 0) {
                    // шаг 5.23: за прилавком занято - кассир встаёт сбоку от кассы, как можно дальше от покупателя
                    const float base = std::atan2(my, mx);
                    for (float da : {0.6f, -0.6f, 1.2f, -1.2f, 1.75f, -1.75f}) {
                        for (float rr : {0.8f, 1.0f}) {
                            P2 q = {rp.x + std::cos(base + da) * rr, rp.y + std::sin(base + da) * rr};
                            int qc = cellOf(q);
                            if (qc < 0 || !walk[qc] || crossesWall(q, rp)) continue;
                            if (std::hypot(q.x - sp0.x, q.y - sp0.y) < 0.9f) continue;
                            R.seat = q; R.seatOk = true; break;
                        }
                        if (R.seatOk) break;
                    }
                }
            }
            // очередь: от кассы в свободную сторону, с поворотами у препятствий, не перекрывая вход
            R.spots.push_back(centre(best));
            P2 prev = centre(best);
            float dx0 = prev.x - rp.x, dy0 = prev.y - rp.y, dl = std::hypot(dx0, dy0);
            float dir = std::atan2(dy0 / dl, dx0 / dl);
            if (rkind == 1) dir = std::atan2(-iu.y, -iu.x);              // очередь тянется вдоль ленты
            if (rkind == 2) dir = std::atan2(iv.y, iv.x);
            static const float TURN[7] = {0, 0.785f, -0.785f, 1.571f, -1.571f, 2.356f, -2.356f};
            while (R.spots.size() < 9) {
                bool found = false;
                for (int k = 0; k < 7 && !found; k++) {
                    float a = dir + TURN[k];
                    P2 q = {prev.x + std::cos(a) * 0.74f, prev.y + std::sin(a) * 0.74f};
                    int qc = cellOf(q);
                    if (qc < 0 || !walk[qc] || dd[qc] >= INF || !lineFree(prev, q)) continue;
                    if (std::hypot(q.x - doorIn.x, q.y - doorIn.y) < 1.0f) continue;
                    if (std::hypot(q.x - rp.x, q.y - rp.y) < 0.9f) continue;
                    bool near = false;
                    for (P2 o : R.spots) near = near || std::hypot(o.x - q.x, o.y - q.y) < 0.66f;
                    for (const Reg& o : regs)
                        for (P2 os : o.spots) near = near || std::hypot(os.x - q.x, os.y - q.y) < 0.66f;
                    if (near) continue;
                    R.spots.push_back(q); prev = q; dir = a; found = true;
                }
                if (!found) break;
            }
            regs.push_back(R);
        }
        // к какому товару можно подойти
        reach.assign(L.items.size(), 0);
        for (size_t i = 0; i < L.items.size(); i++) {
            if (!S.sellable(L.items[i].def)) continue;
            P2 sp;
            reach[i] = (kiosk || standFor((int)i, sp, -1)) ? 1 : 0;        // в киоске товар подаёт продавец: подход покупателю не нужен
        }
        stats();
    }

    // где встать, чтобы взять товар: свободная клетка рядом, не через стену, по возможности не занятая другим
    bool standFor(int item, P2& out, int self) const {
        const PlacedItem& it = S.lots[lot].items[item];
        return standAt({it.x, it.y}, out, self);
    }
    bool standAt(P2 ip, P2& out, int self) const {
        int c0 = cellOf(ip);
        if (c0 < 0) return false;
        int cx = c0 % gw, cy = c0 / gw, r = 7;
        float bs = 1e9f; bool ok = false;
        for (int y = std::max(0, cy - r); y <= std::min(gh - 1, cy + r); y++)
            for (int x = std::max(0, cx - r); x <= std::min(gw - 1, cx + r); x++) {
                int c = y * gw + x;
                if (!walk[c] || dd[c] >= INF) continue;
                P2 q = centre(c);
                float d = std::hypot(q.x - ip.x, q.y - ip.y);
                if (d > 1.3f) continue;
                float sc = d;
                for (const Cust& o : cu) {
                    if (o.id == self || o.state == ST_GONE) continue;
                    P2 op = (o.state == ST_GOTO && !o.path.empty()) ? o.path.back() : o.p;
                    if (std::hypot(op.x - q.x, op.y - q.y) < 0.5f) sc += 0.7f;
                }
                if (sc >= bs) continue;
                if (crossesWall(q, ip)) continue;
                bs = sc; out = q; ok = true;
            }
        return ok;
    }

    // путь по клеткам (A*), потом спрямление
    bool findPath(P2 from, P2 to, std::vector<P2>& out) {
        out.clear();
        if (!navOk) return false;
        int a = cellOf(from), b = cellOf(to);
        if (a < 0 || !walk[a]) a = nearestFree(from, 1.2f);
        if (b < 0 || !walk[b]) b = nearestFree(to, 0.8f);
        if (a < 0 || b < 0 || dd[a] >= INF || dd[b] >= INF) return false;
        markNo++;
        typedef std::pair<int, int> QI;
        std::priority_queue<QI, std::vector<QI>, std::greater<QI>> pq;
        int bx = b % gw, by = b / gw;
        auto h = [&](int c) { int dx = std::abs(c % gw - bx), dy = std::abs(c / gw - by); return 10 * std::max(dx, dy) + 4 * std::min(dx, dy); };
        g[a] = 0; par[a] = -1; mark[a] = markNo;
        pq.push({h(a), a});
        static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        bool found = false;
        while (!pq.empty()) {
            QI t = pq.top(); pq.pop();
            int c = t.second;
            if (c == b) { found = true; break; }
            if (t.first > g[c] + h(c)) continue;
            int cx = c % gw, cy = c / gw;
            for (int k = 0; k < 8; k++) {
                int nx = cx + DX[k], ny = cy + DY[k];
                if (nx < 0 || ny < 0 || nx >= gw || ny >= gh) continue;
                int n = ny * gw + nx;
                if (!walk[n]) continue;
                if (k >= 4 && (!walk[cy * gw + nx] || !walk[ny * gw + cx])) continue;
                int ng = g[c] + (k < 4 ? 10 : 14);
                if (mark[n] == markNo && ng >= g[n]) continue;
                mark[n] = markNo; g[n] = ng; par[n] = c;
                pq.push({ng + h(n), n});
            }
        }
        if (!found) return false;
        std::vector<P2> raw;
        for (int c = b; c >= 0; c = par[c]) { raw.push_back(centre(c)); if (c == a) break; }
        std::reverse(raw.begin(), raw.end());
        if (free(from) && lineFree(from, raw[0])) raw[0] = from;
        // спрямление: пропускаем точки, пока прямая свободна
        size_t i = 0;
        out.push_back(raw[0]);
        while (i + 1 < raw.size()) {
            size_t j = raw.size() - 1;
            while (j > i + 1 && !lineFree(raw[i], raw[j])) j--;
            out.push_back(raw[j]);
            i = j;
        }
        return true;
    }

    // ---------------------------------------------------------------- сводка
    void stats() {
        packs = packsLeft = unitsLeft = kinds = noAccess = 0; restockCost = 0;
        if (lot < 0) return;
        const Lot& L = S.lots[lot];
        std::vector<char> seen(S.defs.size(), 0);
        float zs = 0, zn = 0;
        for (size_t i = 0; i < L.items.size(); i++) {
            const PlacedItem& it = L.items[i];
            const ItemDef& D = S.defs[it.def];
            if (D.units <= 0) continue;
            packs++;
            int q = S.qtyOf(it);
            restockCost += (long long)std::lround((double)D.price * (D.units - q) / D.units);
            bool ok = i < reach.size() && reach[i];
            if (!ok) { noAccess++; continue; }
            if (q > 0) { packsLeft++; unitsLeft += q; if (!seen[it.def]) { seen[it.def] = 1; kinds++; zs += S.zoneShare(lot, zgrp(it.def)); zn += 1; } }
        }
        menuN = 0;
        for (int r = 0; r < 2; r++)
            if (S.hasStation(lot, r)) { menuN++; if (S.dishCan(lot, r)) { kinds += 2; zs += 2 * S.zoneShare(lot, 8); zn += 2; } }      // горячая еда привлекает сильнее полки с товаром
        zshare = zn > 0 ? zs / zn : 1.0f;
    }

    bool canOpen(std::string& why) {
        if (lot < 0) { why = "Вы не в магазине"; return false; }
        if (S.lots[lot].state == 0) { why = "Сначала арендуйте или купите помещение"; return false; }
        if (S.lots[lot].biz == 1) return restoCanOpen(why);
        if (kiosk) {
            if (!win.ok) { why = "Нужно окно выдачи: окно в наружной стене, перед которым на улице свободно"; return false; }
            if (packs == 0 && menuN == 0) { why = "Нечем торговать: поставьте товар на полки или станцию для шаурмы и хот-догов"; return false; }
            return true;
        }
        if (!navOk) { why = "Вход загорожен"; return false; }
        if (regs.empty()) {
            bool any = false;
            int regDef = S.defIndex("cash_register"), beltDef = S.defIndex("checkout_belt"), selfDef = S.defIndex("self_checkout");
            for (const PlacedItem& it : S.lots[lot].items) any = any || it.def == regDef || it.def == beltDef || it.def == selfDef;
            why = any ? "К кассе не подойти: освободите место перед ней" : "Нужна касса: редактор (F) → Предметы → Касса и прилавки";
            return false;
        }
        if (packs == 0 && menuN == 0) { why = "Нужен товар на полках: редактор (F) → Предметы → Товар"; return false; }
        if (packs > 0 && packs == noAccess) { why = "К товару не подойти: оставьте проходы шире 70 см"; return false; }
        return true;
    }

    // ---------------------------------------------------------------- покупатель
    std::string shortName(int def) const {
        const std::string& n = S.defs[def].name;
        size_t k = n.find_first_of(",:");
        return k == std::string::npos ? n : n.substr(0, k);
    }
    void speak(Cust& c, const std::string& s, Color col) { c.say = s; c.sayT = 2.4f; c.sayC = col; }
    void setClip(Cust& c, int clip) {
        ppl::Inst& in = c.in;
        if (in.clip2 == clip) return;
        if (in.blend >= 0.5f) { in.clip = in.clip2; in.t = in.t2; }
        in.clip2 = clip; in.t2 = 0; in.blend = 0;
    }

    // точка на улице сбоку от входа (у киоска - от окна); если там дом или забор - ближе
    P2 streetSpot(float side, float along, float out) const {
        for (int k = 0; k < 6; k++) {
            P2 q = {sb.x + st.x * side * along + sn.x * out, sb.y + st.y * side * along + sn.y * out};
            V2 w = toW(q);
            if (!S.city->blocked(w.x, w.z, 0.3f)) return q;
            along *= 0.65f; out = std::max(1.0f, out * 0.85f);
        }
        return {sb.x + st.x * side * 0.8f + sn.x * 1.2f, sb.y + st.y * side * 0.8f + sn.y * 1.2f};
    }
    // можно ли пройти по прямой от точки на улице до входа или окна
    bool clearWalk(float ax, float az, float bx, float bz) const {
        float d = std::hypot(bx - ax, bz - az);
        int n = std::max(1, (int)std::ceil(d / 0.45f));
        for (int i = 0; i <= n; i++) {
            float t = (float)i / n;
            if (S.city->blocked(ax + (bx - ax) * t, az + (bz - az) * t, 0.28f)) return false;
        }
        return true;
    }

    bool clearL(P2 a, P2 b) const { V2 wa = toW(a), wb = toW(b); return clearWalk(wa.x, wa.z, wb.x, wb.z); }
    // путь от точки на улице до цели: по прямой или в обход через углы киоска; out - точки пути вместе с целью
    bool routeFrom(P2 from, P2 goal, std::vector<P2>& out) const {
        out.clear();
        if (clearL(from, goal)) { out.push_back(goal); return true; }
        int n = (int)wayPts.size();
        if (!n) return false;
        std::vector<float> dist(n, 1e9f); std::vector<int> prev(n, -1); std::vector<char> done(n, 0);
        for (int i = 0; i < n; i++)
            if (clearL(from, wayPts[i])) dist[i] = std::hypot(wayPts[i].x - from.x, wayPts[i].y - from.y);
        int best = -1; float bd = 1e9f;
        for (int it = 0; it < n; it++) {
            int u = -1;
            for (int i = 0; i < n; i++) if (!done[i] && dist[i] < 1e8f && (u < 0 || dist[i] < dist[u])) u = i;
            if (u < 0) break;
            done[u] = 1;
            if (clearL(wayPts[u], goal)) {
                float d = dist[u] + std::hypot(goal.x - wayPts[u].x, goal.y - wayPts[u].y);
                if (d < bd) { bd = d; best = u; }
            }
            for (int v = 0; v < n; v++) {
                if (done[v]) continue;
                float d = dist[u] + std::hypot(wayPts[v].x - wayPts[u].x, wayPts[v].y - wayPts[u].y);
                if (d < dist[v] && clearL(wayPts[u], wayPts[v])) { dist[v] = d; prev[v] = u; }
            }
        }
        if (best < 0 || bd > 34.0f) return false;
        std::vector<P2> rev;
        for (int u = best; u >= 0; u = prev[u]) rev.push_back(wayPts[u]);
        out.assign(rev.rbegin(), rev.rend());
        out.push_back(goal);
        return true;
    }

    // Покупатель - это прохожий: из уличного потока забираем ближайшего пешехода, которому не надо переходить улицу.
    // Если рядом никого нет (force), человек выходит из-за угла, как раньше.
    bool spawn(bool force) {
        Lot& L = S.lots[lot];
        Cust c;
        P2 goal = kiosk ? win.spots[0] : doorOut;
        V2 gw = toW(goal);
        traffic::Walker wk;
        std::vector<P2> route;
        auto ok = [&](Vector3 from) { return routeFrom(toL(from.x, from.z), goal, route); };
        if (traffic::takePed({gw.x, 0, gw.z}, 2.0f, kiosk ? 16.0f : 30.0f, ok, wk)) {
            c.wk = wk; c.in = wk.in;
            S.flowTaken++;
            c.speed = wk.speed;
            c.p = toL(wk.from.x, wk.from.z);
            c.awayTo = c.p;
            routeFrom(c.p, goal, route);
            if (!route.empty()) route.pop_back();          // цель - место в очереди или дверь - задаётся отдельно
            c.way = route;
        } else {
            if (!force) return false;
            c.in.sex = rnd() < 0.55f ? 1 : 0;
            c.in.look = hashU(seed ^ (unsigned)(nextId * 7919));
            c.in.clip = c.in.clip2 = ppl::CLIP_WALK; c.in.blend = 1;
            c.in.t = c.in.t2 = rnd();
            c.speed = ppl::walkSpeed(c.in.sex) * (0.95f + 0.25f * rnd());
            float side = rnd() < 0.5f ? -1.0f : 1.0f;
            c.p = streetSpot(side, 5.0f + 4.0f * rnd(), 1.3f + 1.2f * rnd());
            c.awayTo = streetSpot(rnd() < 0.7f ? -side : side, 5.0f + 4.0f * rnd(), 1.3f + 1.2f * rnd());
        }
        c.id = nextId++;
        c.in.bag = false;
        // терпимость к наценке: большинство готово к 35-70 %
        float t = 0.55f + 0.22f * (rnd() + rnd() + rnd() - 1.5f) * 1.2f;
        c.tol = std::clamp(t, 0.12f, 1.3f);
        c.patience = 55 + 60 * rnd();
        std::vector<int> goods;
        if (kiosk) {
            // у окна спрашивают то, что видно на витрине, и горячее со станций; изредка - то, чего в киоске нет
            c.out = true;
            c.state = ST_KWALK;
            c.path = c.way; c.pi = 0;
            kq.push_back(c.id);
            std::vector<char> seen(S.defs.size(), 0);
            for (const PlacedItem& it : L.items)
                if (S.sellable(it.def) && S.defs[it.def].dish < 0 && S.qtyOf(it) > 0 && !seen[it.def]) { seen[it.def] = 1; goods.push_back(it.def); }
            int plain = (int)goods.size();
            for (int r = 0; r < 2; r++)
                if (S.hasStation(lot, r) && S.dishDef(r) >= 0)
                    for (int k = 0; k < std::max(2, plain / 2); k++) goods.push_back(S.dishDef(r));      // за горячим приходят чаще
            if (rnd() < 0.12f) {
                std::vector<int> all;
                for (size_t d = 0; d < S.defs.size(); d++)
                    if (S.sellable((int)d) && S.defs[d].dish < 0 && S.defs[d].grp == 0 && !seen[d]) all.push_back((int)d);
                if (!all.empty()) goods.push_back(all[rndi((int)all.size())]);
            }
            int n = 2 + (rnd() < 0.60f ? 1 : 0) + (rnd() < 0.30f ? 1 : 0);        // шаг 5.36: корзина крупнее - чек вырос примерно в полтора раза;        // к горячему обычно берут напиток
            for (int k = 0; k < n && !goods.empty(); k++) {
                int d = goods[rndi((int)goods.size())];
                c.wants.push_back(d);
                c.wantN.push_back(1 + (rnd() < (S.defs[d].dish >= 0 ? 0.30f : 0.50f) ? 1 : 0));
                goods.erase(std::remove(goods.begin(), goods.end(), d), goods.end());
            }
        } else {
            c.path = c.way; c.path.push_back(doorOut); c.pi = 0;
            c.state = ST_APPROACH;
            // список покупок: из всего, что вообще бывает в магазинах, а не только из того, что есть у нас
            for (size_t d = 0; d < S.defs.size(); d++)
                if (S.sellable((int)d) && S.groupOpen(S.defs[d].grp) && (S.defs[d].dish < 0 || S.hasStation(lot, S.defs[d].dish)))
                    goods.push_back((int)d);      // спрашивают то, чем магазин уже торгует по договорам
            int n = 1 + rndi(4);
            for (int k = 0; k < n && !goods.empty(); k++) {
                int j = rndi((int)goods.size());
                c.wants.push_back(goods[j]);
                c.wantN.push_back(S.defs[goods[j]].dish >= 0 ? 1 : 1 + (rnd() < 0.45f ? 1 : 0) + (rnd() < 0.15f ? 1 : 0));
                goods.erase(goods.begin() + j);
            }
        }
        cu.push_back(c);
        return true;
    }

    void refund(Cust& c) {
        Lot& L = S.lots[lot];
        for (const Got& gt : c.basket)
            if (gt.item >= 0 && gt.item < (int)L.items.size()) {
                PlacedItem& it = L.items[gt.item];
                it.qty = std::min(S.defs[it.def].units, S.qtyOf(it) + gt.n);
            }
        c.basket.clear(); c.total = 0;
    }

    void leaveQueue(Cust& c) {
        if (c.reg < 0 || c.reg >= (int)regs.size()) return;
        Reg& R = regs[c.reg];
        for (size_t k = 0; k < R.queue.size(); k++)
            if (R.queue[k] == c.id) { R.queue.erase(R.queue.begin() + k); break; }
        if (R.serving == c.id) { R.serving = 0; R.prog = 0; }
        c.reg = -1; c.qIdx = -1;
    }

    void goHome(Cust& c) {
        leaveQueue(c);
        if (!findPath(c.p, doorIn, c.path)) { c.state = ST_GONE; finish(c); return; }
        c.pi = 0; c.state = ST_LEAVE; c.facing = false;
    }

    // ---------------------------------------------------------------- шаг 5.24: кражи
    // Вор набирает товар как все, но у кассы сворачивает к выходу. Чем меньше за залом смотрят, тем чаще это случается:
    // камеры и рамки отпугивают, работник зала и человек за кассой - тоже. Задержать можно самому: просто встать на пути.
    int countDef(const char* id) const {
        int d = S.defIndex(id), n = 0;
        if (d < 0) return 0;
        for (const PlacedItem& it : S.lots[lot].items) n += it.def == d;
        return n;
    }
    float theftChance(const Cust& c) const {
        const Lot& L = S.lots[lot];
        float p = 0.025f * (S.difficulty == 0 ? 0.6f : S.difficulty == 2 ? 1.4f : 1.0f);
        int cams = countDef("camera");
        if (cams >= 2) p *= 0.55f; else if (cams == 1) p *= 0.72f;
        if (countDef("antitheft_gate") > 0) p *= 0.6f;
        if (S.day <= L.calmTill) p *= 0.4f;                                // шаг 5.59: недавно отсюда увели вора с полицией
        if (L.staff & 2) p *= 0.6f;                                        // работник зала на виду
        if ((L.staff & 16) && !S.nightNow()) p *= 0.35f;                   // охранник у входа
        bool atTill = (L.staff & 1) || seat >= 0 || playerAtReg;
        p *= atTill ? 0.85f : 1.6f;                                        // за кассой никого - бери что хочешь
        if (c.total > 1500) p *= 1.3f;                                     // дорогая корзина - больше соблазн
        return std::min(0.5f, p * S.theftK);
    }
    void startTheft(Cust& c) {
        c.thief = true;
        c.trT = 0;
        c.speed *= 1.22f;
        S.theftTried++;
        goHome(c);
    }
    // ---- шаг 5.59: записи камер. След вора (точки раз в четверть секунды) и камера, которая видела его лучше всех
    void trackStep(Cust& c, float dt) {
        if (c.out || c.state < ST_ENTER || c.state > ST_LEAVE) return;
        c.trT -= dt;
        if (c.trT > 0) return;
        c.trT += Shop::REC_DT;
        if (c.trT < 0) c.trT = Shop::REC_DT;
        c.tr.push_back(c.p);
        const size_t cap = c.thief ? 120 : 36;          // обычный покупатель: последние 9 секунд, вор - до полуминуты
        if (c.tr.size() > cap) c.tr.erase(c.tr.begin(), c.tr.begin() + (c.tr.size() - cap));
    }
    int recPush(Cust& c, int kind, long long worth) {
        Shop::CamRec r;
        r.id = ++S.camRecId; r.lot = lot; r.day = S.day; r.min = S.clockMin; r.kind = kind; r.worth = worth; r.look = c.in.look; r.sex = c.in.sex;
        const int cd = S.defIndex("camera");
        int best = -1;
        for (const PlacedItem& it : S.lots[lot].items) {
            if (it.def != cd) continue;
            P2 u = {std::cos(it.ang), std::sin(it.ang)}, v = {-u.y * S.hand, u.x * S.hand};
            P2 e = {it.x + v.x * 0.45f, it.y + v.y * 0.45f};
            int n = 0;
            for (const P2& p : c.tr) {
                float dx = p.x - e.x, dy = p.y - e.y, d = std::hypot(dx, dy);
                if (d > 0.6f && d < 16.0f && (dx * v.x + dy * v.y) / d > 0.62f && S.wallSight(lot, e, p)) n++;
            }
            const int seen = c.tr.empty() ? 0 : n * 100 / (int)c.tr.size();
            if (seen > best) { best = seen; r.cx = it.x; r.cy = it.y; r.cang = it.ang; r.ch = it.h; r.seen = seen; }
        }
        if (best >= 0) r.tr = c.tr;                     // камер нет - в архиве останется только строка
        S.camRecs.push_back(r);
        if (S.camRecs.size() > 16) S.camRecs.erase(S.camRecs.begin());
        if (S.recPlay >= 0) S.recPlay = -1;             // номера сдвинулись
        c.recId = r.id;
        return r.id;
    }
    void recRes(Cust& c, int res, long long fine = 0) {
        for (Shop::CamRec& r : S.camRecs) if (r.id == c.recId) { r.res = res; r.fine = fine; }
    }
    // ---- шаг 5.59: задержание. Пойманный вор стоит на месте, пока игрок (или охранник) не решит, что с ним делать
    long long fineOf(const Cust& c) const { return std::clamp((c.holdWorth / 2 + 49) / 50 * 50, 300LL, 5000LL); }
    bool guardOn() const { return (S.lots[lot].staff & 16u) && !S.nightNow(); }
    void holdEnd(Cust& c, int res) {            // 1 отпущен, 4 сбежал
        c.held = 0; recRes(c, res);
        c.speed = ppl::walkSpeed(c.in.sex) * (res == 4 ? 1.6f : 1.1f);
        if (cop.on && cop.cust == c.id && cop.st < 2) cop.st = 3;
        goHome(c);
    }
    void callPolice(Cust& c) {
        c.held = 2; c.holdT = 0; c.copT = 14.0f + 10.0f * rnd();
        speak(c, "Не надо полицию!", {255, 150, 130, 255});
        if (S.cur == lot) S.say("Полиция вызвана. Наряд будет через полминуты — не отходите от задержанного", 5.0f);
        printf("HOLD police called worth=%lld\n", c.holdWorth);
    }
    void holdStep(Cust& c, float dt, P2 player) {
        const bool here = S.inside && S.cur == lot, guard = guardOn();
        const float pd = here ? std::hypot(player.x - c.p.x, player.y - c.p.y) : 1e9f;
        const bool watched = guard || pd < 7.0f;
        c.holdT += dt;
        c.face = pd < 9.0f ? player : guardAt; c.facing = true;
        c.awayT = watched ? 0.0f : c.awayT + dt;
        if (c.held <= 2 && c.awayT > 3.5f) {           // никто не держит - убегает (товар уже на полках)
            if (S.cur == lot) S.say("Задержанный сбежал, пока за ним никто не смотрел", 4.0f);
            printf("HOLD escaped\n");
            holdEnd(c, 4); return;
        }
        if (c.held != 1) return;
        if (here && pd < 7.0f && (S.holdId == 0 || S.holdId == c.id)) {      // решает игрок
            S.holdId = c.id; S.holdWorth = c.holdWorth; S.holdFine = fineOf(c); S.holdNoFine = c.fineNo; S.holdBy = c.holdBy; S.holdGuard = guard;
            S.holdLeft = (guard ? 25.0f : 45.0f) - c.holdT;
            const int ch = S.holdChoice; S.holdChoice = 0;
            if (ch == 1) { speak(c, "Спасибо… больше не буду", {255, 210, 150, 255}); printf("HOLD released\n"); holdEnd(c, 1); return; }
            if (ch == 2 && !c.fineNo) {
                if (rnd() < (guard ? 0.85f : 0.62f) * (S.holdForce ? 100.0f : 1.0f)) {
                    const long long fine = fineOf(c);
                    S.money += fine; S.fineTotal += fine; S.theftFined++;
                    snd::play(snd::CASH, 0.7f);
                    speak(c, "Вот, возьмите…", {255, 210, 150, 255});
                    fl.push_back({c.p, 1.9f, TextFormat("+%s ₽", fmtMoney(fine)), {140, 235, 150, 255}, 2.4f});
                    S.say(TextFormat("Вор заплатил штраф %s ₽ и ушёл", fmtMoney(fine)), 4.5f);
                    printf("HOLD fined %lld\n", fine);
                    c.held = 0; recRes(c, 2, fine); c.speed = ppl::walkSpeed(c.in.sex) * 1.15f; goHome(c); return;
                }
                c.fineNo = true; c.holdT = std::min(c.holdT, 10.0f);
                speak(c, "Денег нет!", {255, 150, 130, 255});
                S.say("Платить он отказывается: остаётся отпустить или вызвать полицию", 4.0f);
            }
            if (ch == 3) { callPolice(c); return; }
        }
        if (guard && c.holdT > 25.0f) { callPolice(c); return; }       // охранник не ждёт вечно: сам вызывает наряд
        if (!guard && c.holdT > 45.0f) { printf("HOLD timeout\n"); holdEnd(c, 1); }
    }
    void copStep(float dt) {
        if (!cop.on) {
            for (Cust& c : cu) {
                if (c.held != 2) continue;
                c.copT -= dt;
                if (c.copT > 0) break;
                P2 d = {doorOut.x - doorIn.x, doorOut.y - doorIn.y};
                float dl = std::max(0.01f, std::hypot(d.x, d.y));
                cop = Cop{};
                cop.on = true; cop.cust = c.id; cop.p = {doorOut.x + d.x / dl * 4.0f, doorOut.y + d.y / dl * 4.0f};
                std::vector<P2> in;
                if (!findPath(doorIn, c.p, in)) in = {c.p};
                cop.path = {doorOut, doorIn};
                cop.path.insert(cop.path.end(), in.begin(), in.end());
                if (S.cur == lot) S.say("Наряд полиции у магазина", 3.0f);
                break;
            }
            return;
        }
        Cust* c = custById(cop.cust);
        if (cop.st < 2 && (!c || c->held < 2)) { cop.st = 3; cop.path.clear(); }
        P2 to = cop.p; float sp = 1.75f;
        cop.moving = false;
        auto walkTo = [&](P2 q, float stopAt) {
            float dx = q.x - cop.p.x, dy = q.y - cop.p.y, d = std::hypot(dx, dy);
            if (d > 0.02f) cop.ang = std::atan2(dy, dx);
            if (d <= stopAt) return true;
            float st = std::min(d - stopAt + 0.01f, sp * dt);
            cop.p.x += dx / d * st; cop.p.y += dy / d * st; cop.moving = true;
            return false;
        };
        (void)to;
        if (cop.st == 0) {
            if (std::hypot(c->p.x - cop.p.x, c->p.y - cop.p.y) < 1.25f) {
                cop.st = 1; cop.t = 2.4f; c->held = 3;
                fl.push_back({cop.p, 2.0f, "Полиция. Пройдёмте", {150, 200, 255, 255}, 2.4f});
            } else if (cop.pi < cop.path.size()) { if (walkTo(cop.path[cop.pi], 0.12f)) cop.pi++; }
            else walkTo(c->p, 1.1f);
        } else if (cop.st == 1) {
            walkTo(c->p, 5.0f);
            cop.t -= dt;
            if (cop.t <= 0) {
                Lot& L = S.lots[lot];
                cop.st = 2; cop.t = 0;
                c->held = 4; recRes(*c, 3);
                c->speed = ppl::walkSpeed(c->in.sex);
                speak(*c, "Иду, иду…", {255, 150, 130, 255});
                L.calmTill = S.day + 2; S.theftPolice++; S.xp += 3;
                if (S.cur == lot) S.say("Вора увела полиция. Слух разойдётся: пару дней воры будут обходить магазин стороной", 5.5f);
                printf("HOLD police took calmTill=%d\n", L.calmTill);
                goHome(*c);
            }
        } else if (cop.st == 2) {
            if (!c || c->state == ST_GONE) { cop.on = false; return; }
            sp = c->speed * 1.25f;
            walkTo(c->p, 0.85f);
            if (c->state >= ST_AWAY) { cop.t += dt; if (cop.t > 7.0f) cop.on = false; }
        } else {
            if (cop.path.empty()) { cop.path = {doorIn, doorOut}; cop.pi = 0; if (cop.p.y < 0.05f) cop.pi = 1; }
            if (cop.pi < cop.path.size()) { if (walkTo(cop.path[cop.pi], 0.12f)) cop.pi++; }
            else { cop.t += dt; P2 d = {doorOut.x - doorIn.x, doorOut.y - doorIn.y}; walkTo({cop.p.x + d.x * 3, cop.p.y + d.y * 3}, 0.0f); if (cop.t > 3.0f) cop.on = false; }
        }
        cop.ph += dt * (cop.moving ? sp / ppl::walkSpeed(0) : 1.0f);
    }
    void stopThief(Cust& c, int how) {          // 0 - задержал игрок, 1 - рамки запищали и он бросил товар, 2 - заметил работник зала, 3 - охранник
        long long worth = c.total;
        refund(c);
        S.dayCaught++; S.theftCaught++;
        recPush(c, how == 0 ? 2 : how == 1 ? 1 : how == 2 ? 3 : 4, worth);
        if (how != 1) {                          // шаг 5.59: пойманный не уходит сам - его задержали
            c.held = 1; c.holdBy = how; c.holdT = 0; c.awayT = 0; c.holdWorth = worth; c.fineNo = false;
            c.path.clear(); c.pi = 0;
        }
        static const char* SAY[4] = {"Ой… забыл оплатить", "Да не нужно мне это!", "Ладно, ладно, кладу", "Всё-всё, отдаю!"};
        speak(c, SAY[how], {255, 150, 130, 255});
        static const char* MSG[4] = {"Вор задержан: товар на %s ₽ вернулся на полки", "Рамки сработали: вор бросил товар на %s ₽", "Работник зала остановил вора: товар на %s ₽ на месте",
                                     "Охранник остановил вора: товар на %s ₽ на месте"};
        if (S.cur == lot) S.say(TextFormat(MSG[how], fmtMoney(worth)), 4.5f);
        fl.push_back({c.p, 1.9f, "Не вышло!", {255, 210, 120, 255}, 2.0f});
        printf("THEFT stopped how=%d worth=%lld\n", how, worth);
    }
    void thiefStep(Cust& c, P2 player) {        // пока вор идёт к двери
        if (c.basket.empty()) return;
        const Lot& L = S.lots[lot];
        if (S.inside && S.cur == lot && seat < 0 && std::hypot(player.x - c.p.x, player.y - c.p.y) < 1.5f) { stopThief(c, 0); return; }
        if ((L.staff & 16) && !S.nightNow() && !c.guardDone && std::hypot(guardAt.x - c.p.x, guardAt.y - c.p.y) < 2.6f) {      // охранник у двери
            c.guardDone = true;
            if (rnd() < 0.88f) { stopThief(c, 3); return; }
            speak(c, "…", {255, 150, 130, 255});
        }
        if (c.gateDone) return;
        int gd = S.defIndex("antitheft_gate");
        if (gd < 0) return;
        for (const PlacedItem& it : L.items) {
            if (it.def != gd || std::hypot(it.x - c.p.x, it.y - c.p.y) > 0.9f) continue;
            c.gateDone = true;
            snd::play(snd::WRONG, 0.8f);
            fl.push_back({P2{it.x, it.y}, 1.9f, "ПИ-ПИ-ПИ!", {255, 90, 80, 255}, 2.4f});
            float r = rnd();
            if ((L.staff & 2) && r < 0.85f) stopThief(c, 2);
            else if (r < 0.5f) stopThief(c, 1);
            else { c.speed *= 1.35f; speak(c, "…", {255, 150, 130, 255}); if (S.cur == lot) S.say("Сработали антикражные рамки — вор убегает!", 3.5f); }
            return;
        }
    }
    void theftDone(Cust& c) {                   // вышел за дверь с неоплаченным товаром
        long long cost = 0;
        for (const Got& gt : c.basket) cost += (long long)gt.cost * gt.n;
        S.dayTheft += cost; S.theftTotal += cost; S.dayThefts++; S.theftDone++;
        recPush(c, 0, cost);
        if (S.cur == lot) S.say(TextFormat("Кража! Из магазина вынесли товар на %s ₽", fmtMoney(cost)), 5.0f);
        fl.push_back({doorIn, 1.7f, TextFormat("−%s ₽", fmtMoney(cost)), {255, 100, 90, 255}, 2.6f});
        printf("THEFT done cost=%lld retail=%lld\n", cost, c.total);
        c.basket.clear(); c.total = 0; c.in.bag = true;
    }

    void finish(Cust& c) {              // ушёл: впечатление идёт в рейтинг
        Lot& L = S.lots[lot];
        if (c.thief) return;            // вор впечатлениями не делится
        float s = c.wants.empty() ? 0.5f : (float)c.got / c.wants.size();
        if (c.abandoned) s = 0;
        if (c.total == 0 && c.got == 0) L.lost++;
        s *= 1.0f - 0.30f * S.dirtK(lot);          // шаг 5.36: грязный пол портит впечатление
        L.rating = std::clamp(L.rating * 0.955f + s * 0.045f, 0.0f, 1.0f);
    }

    void nextWant(Cust& c) {
        Lot& L = S.lots[lot];
        while (c.wi < c.wants.size()) {
            int d = c.wants[c.wi];
            if (S.defs[d].dish >= 0) { c.dishLater.push_back(d); c.wi++; continue; }      // горячее спросит на кассе
            int best = -1; float bd = 1e9f; P2 bst{0, 0};
            for (size_t i = 0; i < L.items.size(); i++) {
                const PlacedItem& it = L.items[i];
                if (it.def != d || S.qtyOf(it) <= 0 || i >= reach.size() || !reach[i]) continue;
                float dist = std::hypot(it.x - c.p.x, it.y - c.p.y) + 1.5f * rnd();
                if (dist < bd) { bd = dist; best = (int)i; }
            }
            if (best >= 0 && standFor(best, bst, c.id) && findPath(c.p, bst, c.path)) {
                c.pi = 0; c.target = best; c.state = ST_GOTO; c.facing = false;
                return;
            }
            if (rnd() < 0.5f) speak(c, "Нет: " + shortName(d), {255, 200, 120, 255});
            c.wi++;
        }
        bool hot = false;
        for (int d : c.dishLater) hot = hot || S.dishReady(lot, S.defs[d].dish) > 0;
        if (c.basket.empty() && !hot) {
            if (!c.dishLater.empty() && c.sayT <= 0) speak(c, "Нет: " + shortName(c.dishLater[0]), {255, 200, 120, 255});
            goHome(c); return;
        }
        if (!kiosk && !c.theftRolled && !c.basket.empty()) {      // шаг 5.24: решает один раз - платить или вынести так
            c.theftRolled = true;
            if (rnd() < theftChance(c)) { startTheft(c); return; }
        }
        // в очередь к кассе, где людей меньше
        // шаг 5.22: с небольшой корзиной идут и на кассу самообслуживания; с большой - только к кассиру (если такие кассы есть).
        // Касса, за которой никого нет, привлекает меньше.
        int br = -1; size_t bl = 999; float bsc = 1e9f;
        {
            int unitsAll = 0; bool manned = false;
            for (const Got& gt : c.basket) unitsAll += gt.n;
            for (const Reg& R : regs) manned = manned || R.kind != 2;
            for (size_t r = 0; r < regs.size(); r++) {
                const Reg& R = regs[r];
                if (R.kind == 2 && manned && unitsAll > 10) continue;
                float sc = (float)R.queue.size() + (R.kind == 2 ? 0.4f : 0.0f);
                if (R.kind != 2 && manualTill && seat != (int)r) sc += 2.5f;
                if (R.queue.size() >= R.spots.size()) sc += 50.0f;
                if (sc < bsc) { bsc = sc; bl = R.queue.size(); br = (int)r; }
            }
        }
        if (br < 0) { refund(c); c.abandoned = true; goHome(c); return; }
        if (bl >= regs[br].spots.size()) {          // очередь не помещается: ждёт в зале, пока хватает терпения
            c.wait += 2.0f;
            if (c.wait > c.patience) {
                speak(c, "Очередь! Ухожу", {255, 120, 110, 255});
                refund(c); c.abandoned = true; goHome(c);
                return;
            }
            c.state = ST_WAITQ; c.timer = 2.0f; c.facing = false;
            return;
        }
        c.reg = br;
        regs[br].queue.push_back(c.id);
        c.qIdx = -1; c.state = ST_TOQUEUE; c.facing = false;
        c.path.clear(); c.pi = 0;
    }

    // шаг 5.19: следы мокрой обуви. Грязи хватает шагов на тридцать, с каждым следом её меньше.
    void trail(Cust& c, P2 from) {
        float dx = c.p.x - from.x, dy = c.p.y - from.y, d = std::hypot(dx, dy);
        if (c.mud < 0.04f || c.out || d < 1e-5f) return;
        if (c.state == ST_APPROACH || c.state == ST_EXIT || c.state == ST_AWAY || !S.insidePoly(c.p, -0.05f)) return;
        c.stepAcc += d;
        if (c.stepAcc < 0.37f) return;
        c.stepAcc = 0; c.leftFoot = !c.leftFoot;
        S.floorMark(c.p, {dx, dy}, c.mud, c.leftFoot);
        c.mud *= 0.915f;
    }
    void floorStep(float dt, P2 pl) {
        if (S.floorLot != lot) { S.floorLot = lot; S.floorMarks.clear(); S.floorPuddle = 0; S.floorDirty = true; plMud = 0; }
        // игрок тоже приносит грязь с улицы
        bool in = S.inside && S.cur == lot;
        if (in && !plIn) plMud = S.streetMud;
        if (in && plMud > 0.04f) {
            float d = std::hypot(pl.x - plPrev.x, pl.y - plPrev.y);
            if (d < 1.0f) plAcc += d;
            if (plAcc >= 0.40f && d > 1e-5f) {
                plAcc = 0; plLeft = !plLeft;
                S.floorMark(pl, {pl.x - plPrev.x, pl.y - plPrev.y}, plMud, plLeft);
                plMud *= 0.915f;
            }
        }
        plIn = in; plPrev = pl;
        // следы сохнут (минуты за три), лужа - дольше
        bool gone = false;
        for (Shop::FloorMark& m : S.floorMarks) { m.a -= dt * 0.0055f; if (m.a < 0.03f) gone = true; }
        if (gone) {
            S.floorMarks.erase(std::remove_if(S.floorMarks.begin(), S.floorMarks.end(), [](const Shop::FloorMark& m) { return m.a < 0.03f; }), S.floorMarks.end());
            S.floorDirty = true;
        }
        if (S.floorPuddle > 0) { S.floorPuddle = std::max(0.0f, S.floorPuddle - dt * 0.0016f); }
        S.floorT -= dt;
        if ((S.floorDirty && S.floorT <= 0) || S.floorT < -4.0f) {            // сетку перестраиваем не чаще трёх раз в секунду
            S.floorT = 0.33f;
            if (S.cur == lot) S.rebuildFloorFx(fr.o, fr.ex, fr.ey, doorIn);
        }
    }
    float plMud = 0, plAcc = 0; bool plIn = false, plLeft = false; P2 plPrev{0, 0};

    bool follow(Cust& c, float dt) {     // true = дошёл до конца пути
        if (c.pi >= c.path.size()) return true;
        P2 from = c.p;
        bool done = follow0(c, dt);
        trail(c, from);
        return done;
    }
    bool follow0(Cust& c, float dt) {
        if (c.pi >= c.path.size()) return true;
        float step = c.speed * dt;
        while (step > 0 && c.pi < c.path.size()) {
            P2 t = c.path[c.pi];
            float dx = t.x - c.p.x, dy = t.y - c.p.y, d = std::hypot(dx, dy);
            if (d <= step) { c.p = t; step -= d; c.pi++; }
            else {
                c.p.x += dx / d * step; c.p.y += dy / d * step;
                turn(c, dx, dy, dt);
                step = 0;
            }
        }
        return c.pi >= c.path.size();
    }
    void turn(Cust& c, float dx, float dy, float dt) {
        if (dx * dx + dy * dy < 1e-8f) return;
        float wx = S.fr.ex.x * dx + S.fr.ey.x * dy, wz = S.fr.ex.z * dx + S.fr.ey.z * dy;
        float want = std::atan2(wx, wz), diff = want - c.in.ang;
        while (diff > PI) diff -= 2 * PI;
        while (diff < -PI) diff += 2 * PI;
        float lim = 8.0f * dt;
        c.in.ang += std::clamp(diff, -lim, lim);
    }

    void levelUp(int before) {
        int lv = S.level();
        if (lv <= before) return;
        static const char* NEWS[11] = {"", "", "", "", "", "",
            "можно открыть ресторан: компьютер → «Бизнес». Доступны шеф-повар и официант",
            "в меню ресторана — пицца и чизкейк", "в меню ресторана — стейк", "гости ресторана оставляют чаевые 10 %", "высший уровень: гостей в ресторане на четверть больше"};
        if (lv >= 6) S.say(TextFormat("Уровень %d! Теперь %s", lv, NEWS[std::min(lv, 10)]), 8.0f);
        else S.say(TextFormat("Уровень магазина %d! В компьютере → «Поставщики» доступен новый договор", lv), 7.0f);
    }
    int unitCost(int def) const { const ItemDef& D = S.defs[def]; return (int)std::lround((double)D.price / std::max(1, D.units)); }
    int unitPrice(int def) const { return std::max(1, (int)std::lround(unitCost(def) * (1.0 + S.markupOf(lot, def)))); }
    int zgrp(int def) const { return S.defs[def].dish >= 0 ? 8 : std::clamp(S.defs[def].grp, 0, 7); }
    bool tooDear(const Cust& c, int def) { return S.markupOf(lot, def) > S.defs[def].tol * S.diffTol() * S.zoneTol(lot, zgrp(def)) * (c.tol / 0.55f) + 0.12f * (rnd() - 0.5f); }

    void pay(Cust& c) {
        Lot& L = S.lots[lot];
        addDishes(c);       // горячее с тёплой полки станции: спрашивает у кассы, готовить при нём не будут
        long long cost = 0;
        for (const Got& gt : c.basket) {
            cost += (long long)gt.cost * gt.n;
            S.noteSale(lot, gt.def, gt.n, false);
        }
        Reg& R = regs[c.reg];
        // шаг 5.59: на кассе самообслуживания без присмотра часть товара «забывают» пробить. Камеры, работник зала и охранник это почти прекращают
        if (R.kind == 2 && c.basket.size() >= 2 && c.total > 0) {
            float p = 0.12f * (S.difficulty == 0 ? 0.6f : S.difficulty == 2 ? 1.4f : 1.0f) * std::min(3.0f, S.theftK);
            if (countDef("camera") > 0) p *= 0.5f;
            if (L.staff & 2u) p *= 0.35f;
            if (guardOn()) p *= 0.5f;
            if (rnd() < p) {
                Got& gt = c.basket[(size_t)(rnd() * 0.999f * c.basket.size())];
                if (gt.price > 0 && gt.price < c.total) {
                    c.total -= gt.price; cost -= gt.cost;
                    S.dayTheft += gt.cost; S.theftTotal += gt.cost; S.selfSkips++;
                    if (S.cur == lot) fl.push_back({R.pos, 1.8f, TextFormat("не пробил товар: −%s ₽", fmtMoney(gt.cost)), {255, 120, 100, 255}, 2.6f});
                    printf("SELFSKIP cost=%d\n", gt.cost);
                }
            }
        }
        if (c.total > 0) {
            S.money += c.total;
            L.revenue += c.total; L.cogs += cost; L.checks++;
            L.dayRev += c.total; L.dayCogs += cost; L.dayChecks++;
            int lvBefore = S.level();
            S.xp++;
            levelUp(lvBefore);
            fl.push_back({R.pos, 1.55f, TextFormat("+%s ₽", fmtMoney(c.total)), {130, 240, 150, 255}, 2.2f});
            c.in.bag = true;
        }
        c.basket.clear();
        goHome(c);
    }

    // ---------------------------------------------------------------- киоск: окно выдачи
    int kIndex(const Cust& c) const {
        for (size_t k = 0; k < kq.size(); k++) if (kq[k] == c.id) return (int)k;
        return -1;
    }
    void kLeave(Cust& c) {
        for (size_t k = 0; k < kq.size(); k++) if (kq[k] == c.id) { kq.erase(kq.begin() + k); break; }
        c.state = ST_AWAY; c.path.assign(c.way.rbegin(), c.way.rend()); c.path.push_back(c.awayTo); c.pi = 0; c.facing = false;
        statT = 0;
    }
    void kDone(Cust& c) {
        Lot& L = S.lots[lot];
        if (c.total > 0) {
            L.checks++; L.dayChecks++;
            int lvBefore = S.level();
            S.xp++;
            levelUp(lvBefore);
            fl.push_back({win.c, 1.75f, TextFormat("+%s ₽", fmtMoney(c.total)), {130, 240, 150, 255}, 2.2f});
            c.in.bag = true;
        }
        kLeave(c);
    }
    std::string orderText(const Cust& c) const {
        std::string o;
        for (size_t k = c.wi; k < c.wants.size(); k++) {
            if (!o.empty()) o += " · ";
            o += shortName(c.wants[k]);
            if (c.wantN[k] > 1) o += TextFormat(" ×%d", c.wantN[k]);
        }
        return o;
    }
    // Покупатель у окна: называет заказ по одной позиции. Товар с полки ему подают сразу (если у окна игрок или продавец),
    // а блюда на тёплой полке может не быть - тогда он ждёт, пока приготовят.
    void kServe(Cust& c, float dt) {
        Lot& L = S.lots[lot];
        c.face = winIn; c.facing = true;
        c.wait += dt;
        if (c.timer > 0) { c.timer -= dt; return; }
        if (c.wi >= c.wants.size()) { kDone(c); return; }
        int d = c.wants[c.wi];
        const ItemDef& D = S.defs[d];
        if (!c.priced) {
            c.priced = true;
            if (tooDear(c, d)) {
                S.noteSale(lot, d, 0, true);
                speak(c, "Дорого: " + shortName(d), {255, 120, 110, 255});
                c.wi++; c.priced = false; c.timer = 1.0f;
                return;
            }
        }
        int have = -1; bool ready = false, later = false;
        if (D.dish >= 0) { ready = S.dishReady(lot, D.dish) > 0; later = !ready && S.dishCan(lot, D.dish); }
        else
            for (size_t i = 0; i < L.items.size(); i++)
                if (L.items[i].def == d && S.qtyOf(L.items[i]) > 0) { have = (int)i; break; }
        if (later)                           // блюдо ещё готовят: пока берёт то, что можно подать сразу
            for (size_t k = c.wi + 1; k < c.wants.size(); k++) {
                int d2 = c.wants[k];
                bool now = S.defs[d2].dish >= 0 ? S.dishReady(lot, S.defs[d2].dish) > 0 : false;
                for (size_t i = 0; i < L.items.size() && !now && S.defs[d2].dish < 0; i++) now = L.items[i].def == d2 && S.qtyOf(L.items[i]) > 0;
                if (!now) continue;
                std::swap(c.wants[c.wi], c.wants[k]); std::swap(c.wantN[c.wi], c.wantN[k]);
                c.priced = false;
                return;
            }
        if (have < 0 && !ready && !later) {
            speak(c, "Нет: " + shortName(d), {255, 200, 120, 255});
            c.wi++; c.priced = false; c.timer = 1.0f;
            return;
        }
        if (c.wait > c.patience) {
            speak(c, "Долго! Ухожу", {255, 120, 110, 255});
            if (c.total == 0) c.abandoned = true;
            kDone(c);
            return;
        }
        c.waitDish = later;
        c.say = later ? "Жду: " + orderText(c) : orderText(c);
        c.sayC = later ? Color{255, 220, 150, 255} : Color{255, 255, 255, 255};
        c.sayT = 0.6f;
        if (later) {                         // ждёт, пока приготовят: терпения на это хватает дольше
            if (!c.extra) { c.extra = true; c.patience = c.wait + 40.0f; }       // с момента заказа ждёт 40 секунд
            return;
        }
        if (!playerAtWin && !seller) return;
        c.serveT += dt;
        if (c.serveT < (playerAtWin ? 1.0f : 1.3f)) return;
        c.serveT = 0;
        int n = c.wantN[c.wi], sold = 0;
        int cost = unitCost(d), price = unitPrice(d);
        if (D.dish >= 0) {
            while (sold < n && S.dishTake(lot, D.dish)) sold++;
        } else {
            PlacedItem& it = L.items[have];
            int q = S.qtyOf(it);
            sold = std::min(q, n);
            it.qty = q - sold;
            if (it.qty == 0) {
                bool more = false;
                for (const PlacedItem& o : L.items) more = more || (o.def == d && S.qtyOf(o) > 0);
                if (!more) S.say(TextFormat("Закончилось: %s", shortName(d).c_str()), 3.5f);
                statT = 0;
            }
        }
        if (sold > 0) {
            long long sum = (long long)price * sold;
            S.money += sum;
            L.revenue += sum; L.cogs += (long long)cost * sold;
            L.dayRev += sum; L.dayCogs += (long long)cost * sold;
            S.noteSale(lot, d, sold, false);
            c.total += sum;
        }
        if (D.dish >= 0 && sold < n && S.dishCan(lot, D.dish)) { c.wantN[c.wi] = n - sold; return; }     // вторую порцию подождёт
        if (sold > 0) c.got++;
        c.wi++; c.priced = false; c.timer = 0.25f;
    }

    void update(Cust& c, float dt, P2 player) {
        Lot& L = S.lots[lot];
        c.life += dt;
        if (c.sayT > 0) c.sayT -= dt;
        bool moving = false;
        switch (c.state) {
        case ST_APPROACH:
            moving = true;
            if (follow(c, dt)) {
                c.path = {doorIn}; c.pi = 0; c.state = ST_ENTER;
                c.mud = S.streetMud * (0.75f + 0.25f * ((hashU((unsigned)c.id * 131u) & 255) / 255.0f));      // шаг 5.19: что на улице, то и на обуви
                if (S.streetSlush > 0.2f && c.mud > 0.2f) { S.floorPuddle = std::min(1.0f, S.floorPuddle + 0.11f); S.floorDirty = true; }      // зимой с обуви натекает лужа
            }
            break;
        case ST_ENTER:
            moving = true;
            if (follow(c, dt)) {
                if (!L.open) { goHome(c); break; }
                nextWant(c);
            }
            break;
        case ST_GOTO:
            moving = true;
            if (follow(c, dt)) {
                c.state = ST_LOOK; c.timer = 0.5f + 0.9f * rnd();
                if (c.target >= 0 && c.target < (int)L.items.size()) { c.face = {L.items[c.target].x, L.items[c.target].y}; c.facing = true; }
            }
            break;
        case ST_LOOK:
            c.timer -= dt;
            if (c.timer <= 0) {
                bool have = c.target >= 0 && c.target < (int)L.items.size() && S.qtyOf(L.items[c.target]) > 0;
                if (!have) { c.wi++; nextWant(c); break; }
                int td = L.items[c.target].def;
                // у каждого товара своя терпимая наценка (хлеб и молоко - малая, мелочь - большая); покупатель её сдвигает
                if (S.markupOf(lot, td) > S.defs[td].tol * S.diffTol() * S.zoneTol(lot, zgrp(td)) * (c.tol / 0.55f) + 0.12f * (rnd() - 0.5f)) {
                    S.noteSale(lot, td, 0, true);
                    speak(c, "Дорого!", {255, 120, 110, 255});
                    c.wi++; nextWant(c);
                    break;
                }
                c.state = ST_TAKE; c.took = false;
                c.timer = ppl::clipLen(c.in.sex, ppl::CLIP_TAKE);
                setClip(c, ppl::CLIP_TAKE);
            }
            break;
        case ST_TAKE:
            c.timer -= dt;
            if (!c.took && c.timer < ppl::clipLen(c.in.sex, ppl::CLIP_TAKE) * 0.45f) {
                c.took = true;
                if (c.target >= 0 && c.target < (int)L.items.size()) {
                    PlacedItem& it = L.items[c.target];
                    const ItemDef& D = S.defs[it.def];
                    int q = S.qtyOf(it), n = std::min(q, c.wantN[c.wi]);
                    if (n > 0) {
                        it.qty = q - n;
                        int cost = (int)std::lround((double)D.price / D.units);
                        int price = std::max(1, (int)std::lround(cost * (1.0 + S.markupOf(lot, it.def))));
                        c.basket.push_back({c.target, n, price, cost, it.def});
                        c.total += (long long)price * n;
                        c.got++;
                        if (it.qty == 0) {       // сообщаем, только когда этого товара не осталось совсем
                            bool more = false;
                            for (size_t k = 0; k < L.items.size(); k++)
                                more = more || (L.items[k].def == it.def && S.qtyOf(L.items[k]) > 0 && k < reach.size() && reach[k]);
                            if (!more) S.say(TextFormat("Закончилось: %s. G - докупить", shortName(it.def).c_str()), 3.5f);
                            statT = 0;
                        }
                    }
                }
            }
            if (c.timer <= 0) { c.wi++; nextWant(c); }
            break;
        case ST_WAITQ:
            c.timer -= dt;
            if (c.timer <= 0) nextWant(c);
            break;
        case ST_TOQUEUE:
        case ST_QUEUE: {
            Reg& R = regs[c.reg];
            int idx = 0;
            for (size_t k = 0; k < R.queue.size(); k++)
                if (R.queue[k] == c.id) idx = (int)k;
            if (idx != c.qIdx) {
                c.qIdx = idx;
                P2 spot = R.spots[std::min((size_t)idx, R.spots.size() - 1)];
                if (!findPath(c.p, spot, c.path)) c.path = {spot};
                c.pi = 0;
            }
            bool arrived = follow(c, dt);
            moving = !arrived;
            if (arrived) {
                c.state = ST_QUEUE;
                c.face = (idx > 0 && (size_t)idx < R.spots.size()) ? R.spots[idx - 1] : R.pos;
                c.facing = true;
                if (idx == 0 && R.serving == 0) { R.serving = c.id; R.prog = 0; c.state = ST_PAY; }
            }
            c.wait += dt;
            if (c.state != ST_PAY && c.wait > c.patience) {
                speak(c, "Долго! Ухожу", {255, 120, 110, 255});
                refund(c); c.abandoned = true; statT = 0;
                goHome(c);
            }
            break;
        }
        case ST_PAY: {
            Reg& R = regs[c.reg];
            int units = 0;
            for (const Got& gt : c.basket) units += gt.n;
            const bool cashier = S.lots[lot].staff & 1u;                 // шаг 5.5: кассир работает так же быстро, как сам игрок
            if (R.kind == 2) {                                            // шаг 5.22: касса самообслуживания - пробивает сам, но не быстро
                R.prog += dt / (5.0f + 1.5f * units);
                c.face = R.pos; c.facing = true;
                if (R.prog >= 1) pay(c);
                break;
            }
            if (manualTill) {                                             // шаг 5.16: ждёт, пока игрок сам пробьёт товар
                c.face = R.pos; c.facing = true;
                if (till.cust != c.id) {
                    c.wait += dt;
                    if (c.wait > 14 && c.sayT <= 0 && ((int)(c.wait * 2) % 24) == 0) speak(c, "Можно расплатиться?", {255, 220, 150, 255});
                    if (c.wait > c.patience + 30) {
                        speak(c, "Касса не работает! Ухожу", {255, 120, 110, 255});
                        refund(c); c.abandoned = true; statT = 0;
                        goHome(c);
                    }
                }
                break;
            }
            float T = (playerAtReg || cashier) ? (R.kind == 1 ? 1.2f + 0.26f * units : 1.6f + 0.35f * units) : 4.5f + 0.9f * units;
            if (cashier && !playerAtReg) T /= std::clamp(S.crewSkill(lot, 0), 0.65f, 2.2f);       // шаг 5.43: новичок пробивает медленнее, мастер и второй кассир - быстрее
            R.prog += dt / T;
            c.face = R.pos; c.facing = true;
            if (R.prog >= 1) pay(c);
            break;
        }
        case ST_LEAVE:
            if (c.held >= 1 && c.held <= 3) { moving = false; holdStep(c, dt, player); break; }      // шаг 5.59: задержан
            moving = true;
            if (c.thief) thiefStep(c, player);
            if (c.held >= 1 && c.held <= 3) { moving = false; break; }
            if (follow(c, dt)) {
                if (c.thief && !c.basket.empty()) theftDone(c);
                c.path = {doorOut}; c.pi = 0; c.state = ST_EXIT;
            }
            break;
        case ST_EXIT:
            moving = true;
            if (follow(c, dt)) { c.path.assign(c.way.rbegin(), c.way.rend()); c.path.push_back(c.awayTo); c.pi = 0; c.state = ST_AWAY; }
            break;
        case ST_AWAY:
            moving = true;
            if (follow(c, dt)) {
                c.state = ST_GONE; finish(c);
                if (c.wk.valid) {            // вернулся на тротуар - дальше идёт как обычный прохожий
                    V2 w = toW(c.p);
                    c.wk.in = c.in; c.wk.in.pos = {w.x, 0, w.z};
                    traffic::givePed(c.wk);
                    S.flowBack++;
                }
            }
            break;
        case ST_KWALK:
        case ST_KQUEUE: {
            int idx = kIndex(c);
            if (idx < 0 || !win.ok) { kLeave(c); break; }
            if (c.state == ST_KWALK && c.pi < c.path.size()) { follow(c, dt); moving = true; break; }      // сначала обходит киоск
            P2 spot = win.spots[std::min((size_t)idx, win.spots.size() - 1)];
            if (std::hypot(spot.x - c.p.x, spot.y - c.p.y) > 0.05f) {
                c.path = {spot}; c.pi = 0; c.state = ST_KQUEUE;
                follow(c, dt);
                moving = true;
                break;
            }
            c.state = ST_KQUEUE;
            c.face = idx > 0 ? win.spots[std::min((size_t)idx, win.spots.size()) - 1] : winIn;
            c.facing = true;
            c.wait += dt;
            if (!L.open) { kLeave(c); break; }
            if (idx == 0) { c.state = ST_KSERVE; c.serveT = 0; c.timer = 0.3f; break; }
            if (c.wait > c.patience) {
                speak(c, "Долго! Ухожу", {255, 120, 110, 255});
                c.abandoned = true;
                kLeave(c);
            }
            break;
        }
        case ST_KSERVE:
            if (!win.ok || kIndex(c) != 0) { kLeave(c); break; }
            kServe(c, dt);
            break;
        default: break;
        }
        if (c.state == ST_GONE) return;
        trackStep(c, dt);
        if (c.life > 420 && c.state < ST_LEAVE) { refund(c); c.abandoned = true; goHome(c); }
        if (c.life > 420 && c.state > ST_GONE) { if (c.total == 0) c.abandoned = true; kDone(c); }
        (void)player;
        if (!moving && c.facing) turn(c, c.face.x - c.p.x, c.face.y - c.p.y, dt);
        if (c.state != ST_TAKE) setClip(c, moving ? ppl::CLIP_WALK : ppl::CLIP_IDLE);
        ppl::Inst& in = c.in;
        in.basket = (!c.out && c.state >= ST_GOTO && c.state <= ST_PAY) ? (c.basket.empty() ? 1 : 2) : 0;     // в зале - с корзиной
        float rate = in.clip == ppl::CLIP_WALK ? c.speed / ppl::walkSpeed(in.sex) : 1.0f;
        float rate2 = in.clip2 == ppl::CLIP_WALK ? c.speed / ppl::walkSpeed(in.sex) : 1.0f;
        in.t += dt * rate; in.t2 += dt * rate2;
        in.blend = std::min(1.0f, in.blend + dt / 0.22f);
        V2 w = toW(c.p);
        bool indoor = !c.out && c.p.y > 0;
        in.pos = {w.x, indoor ? FY : 0.0f, w.z};
        in.inside = !c.out && c.p.y > 0.05f;
    }

    void separate(float dt, P2 pl) {     // идущие немного расходятся, чтобы не шагать друг в друге, и обходят игрока
        for (size_t i = 0; i < cu.size(); i++) {
            Cust& a = cu[i];
            bool walkA = a.state == ST_GOTO || a.state == ST_LEAVE || a.state == ST_TOQUEUE;
            if (!walkA) continue;
            if (a.pi < a.path.size()) {     // игрока обходят боком: только поперёк своего пути, иначе у двери получился бы затор
                float dx = a.p.x - pl.x, dy = a.p.y - pl.y, d = std::hypot(dx, dy);
                P2 t = a.path[a.pi];
                float fx = t.x - a.p.x, fy = t.y - a.p.y, fl2 = std::hypot(fx, fy);
                if (d < 0.6f && d > 1e-4f && fl2 > 0.05f) {
                    fx /= fl2; fy /= fl2;
                    float nx = dx / d, ny = dy / d, along = nx * fx + ny * fy;
                    nx -= fx * along; ny -= fy * along;
                    float nl = std::hypot(nx, ny);
                    if (nl < 0.15f) { nx = (a.id & 1) ? -fy : fy; ny = (a.id & 1) ? fx : -fx; nl = 1; }
                    float push = std::min(0.8f, (0.6f - d) * 5.0f) * dt;
                    P2 n = {a.p.x + nx / nl * push, a.p.y + ny / nl * push};
                    if (free(n)) a.p = n;
                }
            }
            for (size_t j = 0; j < cu.size(); j++) {
                if (i == j) continue;
                const Cust& b = cu[j];
                float dx = a.p.x - b.p.x, dy = a.p.y - b.p.y, d = std::hypot(dx, dy);
                if (d > 0.55f || d < 1e-4f) continue;
                P2 n = {a.p.x + dx / d * 0.55f * dt, a.p.y + dy / d * 0.55f * dt};
                if (free(n)) a.p = n;
            }
        }
    }

    void step(float dt, Vector3 player) {
        if (S.editor) return;                   // идёт перестановка: все замерли
        // свой магазин живёт и без игрока: считаем помещение, где игрок сейчас, а когда он ушёл - последнее своё
        if (S.cur >= 0 && S.cur != lot && (lot < 0 || S.lots[S.cur].state != 0 || S.lots[lot].state == 0)) build();
        else if (S.cur == lot && S.layoutStamp != stamp) build();
        if (lot < 0) return;
        if (S.lots[lot].state == 0 && S.cur != lot) { clear(); lot = -1; navOk = false; return; }
        if (S.cur != lot) syncItems();
        Lot& L = S.lots[lot];
        statT -= dt;
        if (statT <= 0) { stats(); statT = 0.5f; }
        P2 pl = toL(player.x, player.z);
        if (L.biz == 1) { restoStep(dt, pl); return; }             // шаг 5.38: ресторан живёт по своим правилам
        playerAtReg = false;
        for (const Reg& R : regs)
            if (std::hypot(pl.x - R.pos.x, pl.y - R.pos.y) < 2.2f) playerAtReg = true;
        tillStep(dt, pl);
        floorStep(dt, pl);
        if (L.open) {
            std::string why;
            if (!canOpen(why)) { L.open = false; whyClosed = why; S.say("Магазин закрыт: " + why, 4.5f); }
        }
        // киоск: обслуживает тот, кто стоит у окна внутри
        seller = kiosk && (L.staff & 1u) && !S.nightNow();
        playerAtWin = kiosk && win.ok && S.inside && S.cur == lot && std::hypot(pl.x - winIn.x, pl.y - winIn.y) < 2.6f;
        L.dishWant[0] = L.dishWant[1] = 0;
        for (const Cust& c : cu) {
            if (c.state == ST_GONE || c.state == ST_AWAY) continue;
            for (size_t k = c.wi; k < c.wants.size(); k++) {
                int r = S.defs[c.wants[k]].dish;
                if (r >= 0 && r < 2) L.dishWant[r] += c.out ? c.wantN[k] : 0;
            }
            for (int d : c.dishLater) { int r = S.defs[d].dish; if (r >= 0 && r < 2) L.dishWant[r]++; }
        }
        // новые покупатели
        bool ready = kiosk ? win.ok : (navOk && !regs.empty());
        if (L.open && ready && kinds > 0 && S.trafficNow() > 0) {
            spawnT -= dt;
            if (spawnT <= 0) {
                const Premise& pr = S.city->premises[lot];
                int cap = kiosk ? (int)win.spots.size() : (int)std::clamp(pr.area / 4.5f, 2.0f, 26.0f);
                int inside = 0;
                for (const Cust& c : cu) inside += kiosk ? (c.state > ST_GONE) : (c.state < ST_LEAVE);
                if (inside + owed < cap) owed++;
                float perMin = 1.35f * S.rushFlow() * (2.0f + pr.traffic * 0.08f) * (0.35f + 0.65f * std::min(1.8f, kinds / (kiosk ? 5.0f : 7.0f))) * (0.45f + 0.9f * L.rating) * S.trafficNow() * S.diffFlow() * S.startFlow() * S.weatherK
                              * (1.0f - 0.30f * std::clamp((L.doorSnow - 0.09f) / 0.20f, 0.0f, 1.0f));       // шаг 5.13: вход завален снегом
                if (kiosk) perMin *= 0.55f;          // у окна останавливается не каждый, кто зашёл бы в магазин
                perMin *= S.zoneFlow(lot) * zshare;      // шаг 5.9: зона спроса и соседи-конкуренты (игроку не показывается)
                perMin *= 1.0f - 0.45f * S.dirtK(lot);     // шаг 5.36: в грязный магазин заходят реже
                perMin *= S.adFlow(lot) * S.decoFlow(lot); // шаг 5.59: листовки и реклама на радио; подсветка витрин и праздничное оформление
                S.dirtAdd(lot, 0.20f + 0.5f * std::max(S.streetMud, S.streetSlush));
                spawnT = -std::log(std::max(1e-4f, rnd())) * 60.0f / std::max(0.3f, perMin);
                spawnT = std::clamp(spawnT, 1.2f, 60.0f);
            }
            // очередной покупатель: пару секунд ждём, не пройдёт ли мимо подходящий прохожий, иначе человек выходит из-за угла
            if (owed > 0) {
                pend += dt;
                if (spawn(pend > 2.5f)) { owed--; pend = 0; L.adGot += 1.0f - 1.0f / S.adFlow(lot); }
            }
        } else { owed = 0; pend = 0; }
        S.holdId = 0;
        for (Cust& c : cu) { if (S.cur == lot && S.layoutStamp != stamp) build(); update(c, dt, pl); }
        if (S.holdId == 0) S.holdChoice = 0;
        copStep(dt);
        separate(dt, pl);
        handStep(dt * std::clamp(S.crewSkill(lot, 1), 0.65f, 3.0f));     // шаг 5.43: чем сильнее работники зала, тем быстрее выкладка
        for (size_t i = cu.size(); i-- > 0;)
            if (cu[i].state == ST_GONE) cu.erase(cu.begin() + i);
        for (size_t i = fl.size(); i-- > 0;) {
            fl[i].t -= dt; fl[i].h += 0.35f * dt;
            if (fl[i].t <= 0) fl.erase(fl.begin() + i);
        }
    }

    // ---------------------------------------------------------------- работник зала
    // пока игрока нет в магазине, карта не перестраивается: новые упаковки просто дописываются в списки
    void syncItems() {
        Lot& L = S.lots[lot];
        while (ids.size() < L.items.size()) {
            size_t i = ids.size();
            ids.push_back(L.items[i].id);
            P2 sp;
            reach.push_back(S.sellable(L.items[i].def) && standFor((int)i, sp, -1) ? 1 : 0);
        }
    }

    // свободное место на полке под новую упаковку
    bool findSlot(int def, PlacedItem& out) const {
        const Lot& L = S.lots[lot];
        const ItemDef& D = S.defs[def];
        for (size_t hi = 0; hi < L.items.size(); hi++) {
            const PlacedItem& H = L.items[hi];
            const ItemDef& HD = S.defs[H.def];
            if (HD.lv.empty() || H.host || HD.zone != D.need) continue;
            P2 hu = {std::cos(H.ang), std::sin(H.ang)}, hv = {-hu.y * handK, hu.x * handK};
            for (const ItemLevel& l : HD.lv) {
                if (D.h > l.clear || D.d > (l.z1 - l.z0) + 0.01f || D.w > (l.x1 - l.x0) + 0.01f) continue;
                std::vector<std::pair<float, float>> occ;
                for (const PlacedItem& o : L.items) {
                    if (o.host != H.id || std::fabs(o.h - (H.h + l.y)) > 0.02f) continue;
                    float mx = (o.x - H.x) * hu.x + (o.y - H.y) * hu.y, mz = (o.x - H.x) * hv.x + (o.y - H.y) * hv.y;
                    if (mz < l.z0 - 0.02f || mz > l.z1 + 0.02f) continue;
                    const ItemDef& OD = S.defs[o.def];
                    float rel = o.ang - H.ang;
                    float ex = std::fabs(std::cos(rel)) * OD.w / 2 + std::fabs(std::sin(rel)) * OD.d / 2;
                    occ.push_back({mx - ex, mx + ex});
                }
                std::sort(occ.begin(), occ.end());
                float x = l.x0 + 0.01f;
                for (size_t k = 0; k <= occ.size(); k++) {
                    float end = k < occ.size() ? occ[k].first : l.x1 - 0.01f;
                    if (end - x >= D.w + 0.02f) {
                        float mx = x + D.w / 2 + 0.01f, mz = std::max(l.z0 + D.d / 2, l.z1 - D.d / 2 - 0.01f);
                        out = PlacedItem();
                        out.def = def; out.host = H.id; out.ang = H.ang; out.h = H.h + l.y;
                        out.x = H.x + hu.x * mx + hv.x * mz; out.y = H.y + hu.y * mx + hv.y * mz;
                        P2 sp;
                        if (standAt({out.x, out.y}, sp, -2)) return true;
                    }
                    if (k < occ.size()) x = std::max(x, occ[k].second + 0.03f);
                }
            }
        }
        return false;
    }

    // куда нести товар: в начатую (или пустую) упаковку, иначе на свободное место полки
    bool handPlan(int def) {
        Lot& L = S.lots[lot];
        const ItemDef& D = S.defs[def];
        for (size_t i = 0; i < L.items.size(); i++) {
            const PlacedItem& it = L.items[i];
            if (it.def != def || S.qtyOf(it) >= D.units) continue;
            P2 sp;
            if (!standFor((int)i, sp, -2)) continue;
            hw.fill = it.id; hw.need = D.units - S.qtyOf(it); hw.stand = sp; hw.face = {it.x, it.y};
            return true;
        }
        PlacedItem sl;
        if (!findSlot(def, sl)) return false;
        P2 sp;
        if (!standAt({sl.x, sl.y}, sp, -2)) return false;
        hw.fill = -1; hw.need = D.units; hw.slot = sl; hw.stand = sp; hw.face = {sl.x, sl.y};
        return true;
    }

    bool handGo(float dt) {
        float step = 1.25f * dt;
        while (step > 0 && hw.pi < hw.path.size()) {
            P2 t = hw.path[hw.pi];
            float dx = t.x - hw.p.x, dy = t.y - hw.p.y, d = std::hypot(dx, dy);
            if (d <= step) { hw.p = t; step -= d; hw.pi++; }
            else {
                hw.p.x += dx / d * step; hw.p.y += dy / d * step;
                hw.face = {hw.p.x + dx / d, hw.p.y + dy / d};
                step = 0;
            }
        }
        hw.moving = hw.pi < hw.path.size();
        return !hw.moving;
    }

    void handStep(float dt) {
        Lot& L = S.lots[lot];
        bool work = (L.staff & 2u) && !S.nightNow() && navOk && !kiosk && L.state != 0;
        if (!work) {
            if (hw.on && hw.n > 0) { Crate c; c.def = hw.def; c.n = hw.n; c.x = hw.p.x; c.y = hw.p.y; L.crates.push_back(c); hw.n = 0; }
            hw.on = false; hw.st = 0;
            return;
        }
        if (!hw.on) { hw = Hand(); hw.on = true; hw.p = doorIn; hw.face = {doorIn.x, doorIn.y + 1}; hw.think = 1.0f; }
        hw.t += dt; hw.moving = false;
        auto walkTo = [&](P2 to) { if (!findPath(hw.p, to, hw.path)) hw.path = {to}; hw.pi = 0; };
        switch (hw.st) {
        case 0: {
            hw.think -= dt;
            if (hw.think > 0) break;
            hw.think = 1.5f;
            for (const Crate& cr : L.crates) {
                if (cr.n <= 0 || !S.sellable(cr.def) || S.defs[cr.def].made || !handPlan(cr.def)) continue;
                int c = nearestFree({cr.x, cr.y}, 1.6f);
                if (c < 0 || dd[c] >= INF) continue;
                hw.job = cr.def; hw.fromTruck = false; hw.st = 1;
                walkTo(centre(c)); hw.face = {cr.x, cr.y};
                return;
            }
            if (S.truck.state == 2 && S.truck.lot == lot)
                for (const Shop::TBox& b : S.truck.load) {
                    if (b.c.n <= 0 || !S.sellable(b.c.def) || S.defs[b.c.def].made || !handPlan(b.c.def)) continue;
                    hw.job = b.c.def; hw.fromTruck = true; hw.st = 1;
                    walkTo(doorIn);
                    return;
                }
            break;
        }
        case 1:
            if (handGo(dt)) { hw.st = 2; hw.timer = hw.fromTruck ? 3.5f : 0.9f; }
            break;
        case 2: {
            hw.timer -= dt;
            if (hw.timer > 0) break;
            hw.st = 0; hw.think = 0.5f;
            if (!handPlan(hw.job)) break;
            int take = 0;
            if (hw.fromTruck) {
                if (S.truck.state != 2 || S.truck.lot != lot) break;
                for (size_t k = 0; k < S.truck.load.size(); k++) {
                    Crate& cr = S.truck.load[k].c;
                    if (cr.def != hw.job || cr.n <= 0) continue;
                    take = std::min(cr.n, hw.need); cr.n -= take;
                    if (cr.n <= 0) S.truck.load.erase(S.truck.load.begin() + k);
                    break;
                }
            } else {
                for (size_t k = 0; k < L.crates.size(); k++) {
                    Crate& cr = L.crates[k];
                    if (cr.def != hw.job || cr.n <= 0 || std::hypot(cr.x - hw.p.x, cr.y - hw.p.y) > 2.6f) continue;
                    take = std::min(cr.n, hw.need); cr.n -= take;
                    if (cr.n <= 0) L.crates.erase(L.crates.begin() + k);
                    break;
                }
            }
            if (take <= 0) break;
            hw.def = hw.job; hw.n = take; hw.st = 3;
            P2 keep = hw.face;
            walkTo(hw.stand); hw.face = keep;
            break;
        }
        case 3:
            if (handGo(dt)) {
                hw.st = 4; hw.timer = 1.5f;
                if (hw.fill < 0) hw.face = {hw.slot.x, hw.slot.y};
                else for (const PlacedItem& it : L.items) if (it.id == hw.fill) hw.face = {it.x, it.y};
            }
            break;
        case 4: {
            hw.timer -= dt;
            if (hw.timer > 0) break;
            const ItemDef& D = S.defs[hw.def];
            bool put = false;
            if (hw.fill >= 0) {
                for (PlacedItem& it : L.items) {
                    if (it.id != hw.fill || it.def != hw.def) continue;
                    int q = S.qtyOf(it), take = std::min(D.units - q, hw.n);
                    it.qty = q + take; if (it.qty >= D.units) it.qty = -1;
                    hw.n -= take; put = true;
                    break;
                }
            } else {
                PlacedItem sl;
                if (findSlot(hw.def, sl)) {
                    sl.id = L.nextId++;
                    int take = std::min(D.units, hw.n);
                    sl.qty = take >= D.units ? -1 : take;
                    hw.n -= take; put = true;
                    L.items.push_back(sl);
                    if (S.cur == lot) S.rebuildItemFx(); else syncItems();
                }
            }
            if (hw.n > 0) {                 // не влезло: остаток - в коробку на пол рядом
                Crate c; c.def = hw.def; c.n = hw.n; c.x = hw.p.x; c.y = hw.p.y;
                L.crates.push_back(c);
            }
            if (put) hw.done++;
            hw.n = 0; hw.st = 0; hw.think = put ? 0.6f : 6.0f; statT = 0;
            break;
        }
        }
    }

    void clear() {
        if (lot >= 0 && lot < (int)S.lots.size())
            for (Cust& c : cu) {
                refund(c);
                // кто был на улице, остаётся прохожим
                if (c.wk.valid && (c.out || c.state == ST_APPROACH || c.state == ST_EXIT || c.state == ST_AWAY)) { c.wk.in = c.in; c.wk.in.pos.y = 0; traffic::givePed(c.wk); }
            }
        cu.clear(); fl.clear(); kq.clear(); pend = 0; owed = 0;
        rParties.clear(); rOrders.clear(); rws.clear(); rCarry = 0; rAct = 0;
        for (RTable& T : rTables) T.party = -1;
        hw.on = false; hw.st = 0; hw.n = 0;
        for (Reg& R : regs) { R.queue.clear(); R.serving = 0; R.prog = 0; }
        spawnT = 1.5f;
    }
#include "shop_resto.inc"
};

// ------------------------------------------------------------------ интерфейс Shop
Shop::~Shop() { delete sim; }

void Shop::simClear() { if (sim) sim->clear(); }

// ------------------------------------------------------------------ шаг 5.43: то, что нужно грузчикам
// путь по карте проходов помещения (в обход стен и мебели); работает в магазине, который сейчас считается
bool Shop::navPath(int lot, P2 from, P2 to, std::vector<P2>& out) {
    out.clear();
    if (!sim || sim->lot != lot || !sim->navOk || sim->kiosk) return false;
    return sim->findPath(from, to, out) && !out.empty();
}
// где встать с товаром def: у начатой (или пустой) упаковки, иначе у свободного места на полке. def < 0 - просто рядом с точкой near
bool Shop::shelfSpot(int lot, int def, P2 near, P2& stand) {
    if (!sim || sim->lot != lot || !sim->navOk || sim->kiosk) return false;
    if (def < 0) return sim->standAt(near, stand, -2);
    const Lot& L = lots[lot];
    const ItemDef& D = defs[def];
    if (D.units <= 0) return false;
    for (size_t i = 0; i < L.items.size(); i++) {
        const PlacedItem& it = L.items[i];
        if (it.def != def || qtyOf(it) >= D.units) continue;
        if (sim->standFor((int)i, stand, -2)) return true;
    }
    PlacedItem sl;
    return sim->findSlot(def, sl) && sim->standAt({sl.x, sl.y}, stand, -2);
}
// привезённое, которому не нашлось начатых упаковок, встаёт новыми упаковками на свободные места полок
int Shop::shelveNew(int lot, int def, int& n) {
    if (!sim || sim->lot != lot || !sim->navOk || sim->kiosk || (planMode && lot == cur)) return 0;
    const ItemDef& D = defs[def];
    if (D.units <= 0 || D.made || !sellable(def)) return 0;
    Lot& L = lots[lot];
    int packs = 0;
    while (n > 0 && packs < 64) {
        PlacedItem sl;
        if (!sim->findSlot(def, sl)) break;
        sl.id = L.nextId++;
        const int take = std::min(D.units, n);
        sl.qty = take >= D.units ? -1 : take;
        n -= take; packs++;
        L.items.push_back(sl);
        sim->syncItems();
    }
    if (packs && cur == lot) rebuildItemFx();
    return packs;
}
// автотест шага 5.43: в магазине, где стоит игрок, нанять грузчиков и уборщика, привезти товар и прогнать время.
// Проверяется: каждая ходка по залу идёт по карте проходов, никто не оказывается внутри стены или мебели,
// привоз попадает на полки, лишнее - на складской стеллаж, пятна вытирает уборщик, который до них дошёл.
bool Shop::loadTest(float seconds, Vector3 player) {
    if (!sim) sim = new SimImpl(*this);
    if (cur < 0 || lots[cur].state == 0) { printf("LOADTEST no lot FAIL\n"); return false; }
    Lot& L = lots[cur];
    L.staff |= (1u << 8) | (1u << 5) | 2u;
    L.crewN[1] = 1; L.crewQ[1][0] = 2;
    L.crewN[8] = 2; L.crewQ[8][0] = 0; L.crewQ[8][1] = 2;
    L.crewN[5] = 1; L.crewQ[5][0] = 1;
    crewFix(L);
    const bool mgr0 = manager; manager = false;
    for (int q = 0; q < 40 && (int)L.dirt.size() < 6; q++) dirtAdd(cur, 1.0f);
    const int dirt0 = (int)L.dirt.size();
    // на половине товаров - пустые упаковки, заказ считает управляющий
    int emptied = 0, k = 0;
    for (PlacedItem& it : L.items) if (defs[it.def].units > 0 && !defs[it.def].made && (k++ % 2) == 0) { it.qty = 0; emptied++; }
    // один складской стеллаж освобождается: на него должны встать коробки, которым не нашлось места на полках
    int rackId = -1;
    for (const PlacedItem& it : L.items) if (!it.host && defs[it.def].id == "rack_metal") { rackId = it.id; break; }
    if (rackId >= 0) { for (size_t i = L.items.size(); i-- > 0;) if (L.items[i].host == rackId) L.items.erase(L.items.begin() + i); rebuildItemFx(); }
    layoutStamp++;
    sim->step(0.05f, player);
    long long money0 = money; money = std::max<long long>(money, 2000000);
    const long long m1 = money;
    const bool ordered = orderFor(cur, false);
    const long long paid = m1 - money;
    orderNow("plant_small:2,crate_plastic:1", 3.0f);        // не товар: такие коробки - на склад
    int boxes = 0; for (const Order& o : orders) if (o.lot == cur) boxes += (int)o.boxes.size();
    int units0 = 0; for (const PlacedItem& it : L.items) if (defs[it.def].units > 0) units0 += qtyOf(it);
    int thru = 0, steps = 0, maxLoaders = 0, carried = 0, seenClean = 0;
    const int nav0 = planNav, str0 = planStraight, cw0 = cleanedByWalk;
    const float dt = 0.1f;
    for (; steps < (int)(seconds / dt); steps++) {
        truckStep(dt); planStep(dt);
        cleanUpdate(dt, player, false);
        sim->step(dt, player);
        maxLoaders = std::max(maxLoaders, (int)loaders.size());
        for (const Loader& w : loaders) {
            carried += w.has && w.in.carry == 1;
            if (!w.in2) continue;
            const P2 q = toL(w.pos.x, w.pos.z);
            if (!sim->free(q) && sim->nearestFree(q, 0.36f) < 0) thru++;
        }
        if (cl.on) { seenClean++; if (!sim->free(cl.p) && sim->nearestFree(cl.p, 0.36f) < 0) thru++; }
        bool busy = truck.state != 0 || !orders.empty() || !loaders.empty();
        if (!busy && L.dirt.empty() && steps > 100) break;
    }
    int units1 = 0, empty1 = 0; for (const PlacedItem& it : L.items) if (defs[it.def].units > 0) { units1 += qtyOf(it); empty1 += qtyOf(it) == 0 && !defs[it.def].made; }
    int onRack = 0; for (const Crate& c : L.crates) onRack += c.h > 0.05f;
    const int nav = planNav - nav0, str = planStraight - str0;
    const bool ok = ordered && boxes > 0 && maxLoaders == 2 && nav > 0 && str == 0 && thru == 0 && units1 > units0 && empty1 == 0 && carried > 0 && (rackId < 0 || onRack >= 2)
                    && truck.load.empty() && (dirt0 == 0 || (cleanedByWalk - cw0) > 0) && L.dirt.empty();
    printf("LOADTEST lot=%d ordered=%d paid=%lld boxes=%d loaders=%d trips_nav=%d trips_straight=%d inside_obstacle=%d carried_steps=%d units %d->%d empty_packs %d->%d crates=%d on_rack=%d dirt %d->%d cleaned_on_foot=%d seconds=%.0f %s\n",
           cur, (int)ordered, paid, boxes, maxLoaders, nav, str, thru, carried, units0, units1, emptied, empty1, (int)L.crates.size(), onRack, dirt0, (int)L.dirt.size(), cleanedByWalk - cw0, steps * dt, ok ? "PASS" : "FAIL");
    manager = mgr0; money = money0 - 0;
    return ok;
}
bool Shop::handBox(Vector3& pos, V2& dir, int& def) const {
    if (!sim || sim->lot != cur || !sim->hw.on || sim->hw.n <= 0) return false;
    const SimImpl::Hand& h = sim->hw;
    V2 w = toW(h.p), c = toW(h.face);
    float dx = c.x - w.x, dz = c.z - w.z, d = std::hypot(dx, dz);
    if (d < 1e-4f) { dx = 0; dz = 1; d = 1; }
    pos = {w.x, FY, w.z}; dir = {dx / d, dz / d}; def = h.def;
    return true;
}
int Shop::simLot() const { return sim ? sim->lot : -1; }

void Shop::simUpdate(float dt, Vector3 player, bool keys) {
    if (!sim) sim = new SimImpl(*this);
    cleanUpdate(dt, player, keys);
    if (keys && cur >= 0 && inside && !editor && lots[cur].state != 0) {
        if (IsKeyPressed(KEY_O)) setOpen(!lots[cur].open);
        if (IsKeyPressed(KEY_G)) restock();       // с товарной коробкой в руках - разложить по полкам, иначе - заказать недостающее
        if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) setMarkup(lots[cur].markup - 0.05f);
        if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) setMarkup(lots[cur].markup + 0.05f);
        if (IsKeyPressed(KEY_I)) panelOpen = !panelOpen;
        if (IsKeyPressed(KEY_Y) && sim && lots[cur].biz == 1) sim->rTrig = true;       // шаг 5.39: принять заказ, взять и подать блюда
    }
    if (!editor) timeUpdate(std::min(dt, 0.1f));      // пока идёт перестановка, время стоит
    if (!editor) cookStep(std::min(dt, 0.1f), player);
    sim->step(std::min(dt, 0.1f), player);
    // автосохранение раз в полминуты торговли
    if (cur >= 0 && lots[cur].open && !editor) {
        sim->saveT += dt;
        if (sim->saveT > 30) { sim->saveT = 0; save(); }
    }
}

int Shop::simRun(float seconds, Vector3 player) {
    if (!sim) sim = new SimImpl(*this);
    if (cur < 0) return 0;
    const int L0 = cur;
    int before = lots[L0].checks;
    // автотесты шага 5.7: 1 - каждые 15 с "переставляем" предмет (покупатели должны остаться), 2 - через треть времени игрок уходит
    int bumps = 0, was = 0, kept = 0, awayChecks = -1, cr0 = (int)lots[L0].crates.size(), it0 = (int)lots[L0].items.size();
    float bumpT = 15.0f;
    float botT = 0; int botOk = 0, botCash = 0;
    for (float t = 0; t < seconds; t += 0.05f) {
        if (tillBot && cur == L0 && !sim->regs.empty()) {             // шаг 5.16: автотест ручной кассы - «игрок» стоит у кассы и жмёт кнопки
            int r0 = 0;
            for (size_t r = 0; r < sim->regs.size(); r++) if (sim->regs[r].kind != 2) { r0 = (int)r; break; }
            V2 w = sim->toW(sim->regs[r0].pos);
            player.x = w.x; player.z = w.z;
            if (sim->manualTill && sim->regs[r0].kind != 2) sim->seat = r0;
            if (sim->till.cust && (botT -= 0.05f) <= 0) {
                botT = 0.3f;
                SimImpl::Till& T = sim->till;
                if (T.phase == tillStop && (T.phase != 0 || T.scanned >= 2)) { tillSpot = {w.x, 0, w.z}; break; }
                long long before2 = money, due = 0;
                if (Cust* c = sim->custById(T.cust)) due = c->total;
                if (T.phase == 4) sim->tillAct(T.card ? 10 : 11);
                else if (T.phase == 2 && T.out < T.change) {
                    static const long long BILL[7] = {1000, 500, 100, 50, 10, 5, 1};
                    for (int i = 0; i < 7; i++) if (T.out + BILL[i] <= T.change) { sim->tillAct(1 + i); break; }
                } else {
                    bool cash = T.phase == 2;
                    sim->tillAct(0);
                    if (cash && !sim->till.cust) { botCash++; if (money - before2 == due) botOk++; }
                }
            }
        }
        if ((simTest & 1) && cur == L0 && (bumpT -= 0.05f) <= 0) {
            bumpT = 15.0f; bumps++;
            int a = 0, b = 0;
            for (const Cust& c : sim->cu) a += c.state >= ST_ENTER && c.state <= ST_LEAVE;
            rebuildItemFx();
            sim->step(0.0f, player);
            for (const Cust& c : sim->cu) b += c.state >= ST_ENTER && c.state <= ST_LEAVE;
            was += a; kept += b;
        }
        if ((simTest & 2) && cur == L0 && t > seconds / 3) { awayChecks = lots[L0].checks; cur = -1; inside = false; lp.clear(); player = {player.x + 300, player.y, player.z}; }
        timeUpdate(0.05f);
        if (autoCook)                       // автотест: "игрок" готовит то, что заказали, и держит одну порцию про запас
            for (const PlacedItem& it : lots[L0].items) {
                if (cur != L0) break;
                int r = defs[it.def].cook;
                if (r < 0 || r > 1) continue;
                Cooker* c = cooker(cur, it.id, true);
                if (!c->run && (c->stage > 0 || c->ready < lots[cur].dishWant[r] + 1)) cookPress(cur, it.id, true);
            }
        if (cur >= 0) cookStep(0.05f, player);
        sim->step(0.05f, player);
    }
    if (seconds > 0) toastT = 0;
    if (simTest & 1) printf("SIMTEST bump n=%d customers kept=%d of %d\n", bumps, kept, was);
    if (simTest & 2) { printf("SIMTEST away: checks before leaving=%d, while away=%d\n", awayChecks - before, lots[L0].checks - awayChecks); cur = L0; setCurrent(L0); buildCols(); rebuildItemFx(); }
    if (tillBot) printf("TILLTEST checks=%d cash=%d exact_money=%d open=%d result=%s\n", lots[L0].checks - before, botCash, botOk, (int)(sim->till.cust != 0), (lots[L0].checks - before > 0 && botOk == botCash) ? "PASS" : "FAIL");
    if (lots[L0].staff & 2u) printf("HAND done=%d crates %d->%d items %d->%d state=%d\n", sim->hw.done, cr0, (int)lots[L0].crates.size(), it0, (int)lots[L0].items.size(), sim->hw.st);
    return lots[L0].checks - before;
}

std::string Shop::simInfo() {
    if (!sim || cur < 0) return "-";
    sim->stats();
    printf("FLOOR marks=%d total=%d puddle=%.2f mud=%.2f slush=%.2f door=%.1f,%.1f\n", (int)floorMarks.size(), floorTotal, floorPuddle, streetMud, streetSlush, sim->doorIn.x, sim->doorIn.y);
    int inside = 0;
    for (const Cust& c : sim->cu) inside += c.state < ST_LEAVE;
    std::string st;
    for (const Cust& c : sim->cu) if (c.sayT > 0.8f) st += " SAY";
    for (const Cust& c : sim->cu) st += TextFormat(" [%d st%d life%.0f wait%.0f q%d path%d/%d got%d]", c.id, c.state, c.life, c.wait, c.qIdx, (int)c.pi, (int)c.path.size(), c.got);
    int flow = 0;
    for (const Cust& c : sim->cu) flow += c.wk.valid;
    std::string ks = sim->kiosk ? std::string(TextFormat(" kiosk win=%d wall=%d spots=%d queue=%d atwin=%d seller=%d", (int)sim->win.ok, sim->win.wall, (int)sim->win.spots.size(), (int)sim->kq.size(), (int)sim->playerAtWin, (int)sim->seller)) : "";
    return std::string(TextFormat("regs=%d packs=%d noaccess=%d kinds=%d units=%d people=%d inside=%d nav=%d nextId=%d flow=%d taken=%d back=%d", (int)sim->regs.size(), sim->packs, sim->noAccess, sim->kinds,
                      sim->unitsLeft, (int)sim->cu.size(), inside, (int)sim->navOk, sim->nextId, flow, flowTaken, flowBack)) + ks + st;
}

void Shop::simCollect(std::vector<ppl::Inst>& out) const {
    if (!sim || sim->lot < 0 || editor) return;
    // когда игрок далеко от своего магазина, зал не рисуется: тех, кто внутри, не показываем
    const bool here = sim->lot == cur;
    if (const CamRec* r = recNow()) {            // шаг 5.59: идёт запись камеры - в зале только тот, кого она сняла
        if (r->tr.size() >= 2) {
            const float f = std::clamp(recT / REC_DT, 0.0f, (float)r->tr.size() - 1.001f);
            const size_t i = (size_t)f;
            const P2 a = r->tr[i], b = r->tr[i + 1];
            const P2 p = {a.x + (b.x - a.x) * (f - i), a.y + (b.y - a.y) * (f - i)};
            size_t j = i; float dx = b.x - a.x, dy = b.y - a.y;
            while (std::hypot(dx, dy) < 0.03f && j > 0) { j--; dx = r->tr[j + 1].x - r->tr[j].x; dy = r->tr[j + 1].y - r->tr[j].y; }
            const bool walk = std::hypot(b.x - a.x, b.y - a.y) > 0.05f;
            V2 w = toW(p), w2 = toW({p.x + dx, p.y + dy});
            ppl::Inst in;
            in.pos = {w.x, FY, w.z};
            in.ang = std::atan2(w2.x - w.x, w2.z - w.z);
            in.sex = r->sex; in.look = r->look;
            in.clip = in.clip2 = walk ? ppl::CLIP_WALK : ppl::CLIP_IDLE; in.t = in.t2 = recT * 1.15f;
            in.inside = true; in.basket = r->kind == 0 || f < (float)r->tr.size() - 3 ? 2 : 1;
            out.push_back(in);
        }
        return;
    }
    for (const Cust& c : sim->cu) {
        if (!here && !c.out && c.state >= ST_ENTER && c.state <= ST_LEAVE) continue;
        out.push_back(c.in);
    }
    if (sim->cop.on && (here || sim->cop.p.y < 0.05f)) {      // шаг 5.59: полицейский
        const SimImpl::Cop& k = sim->cop;
        V2 w = toW(k.p), w2 = toW({k.p.x + std::cos(k.ang), k.p.y + std::sin(k.ang)});
        ppl::Inst in;
        in.pos = {w.x, k.p.y > 0 ? FY : 0.0f, w.z};
        in.ang = std::atan2(w2.x - w.x, w2.z - w.z);
        in.sex = 0; in.look = 90210u; in.prop = 7;
        in.clip = in.clip2 = k.moving ? ppl::CLIP_WALK : ppl::CLIP_IDLE; in.t = in.t2 = k.ph;
        in.inside = k.p.y > 0.05f;
        out.push_back(in);
    }
    if (lots[sim->lot].biz == 1) {                               // шаг 5.38: гости ресторана, официант, шеф-повар
        for (const SimImpl::RParty& P : sim->rParties)
            for (const SimImpl::RGuest& g : P.g) {
                if (g.st == 3 || (!here && g.in.inside)) continue;
                out.push_back(g.in);
            }
        if (here) for (const SimImpl::RWaiter& w : sim->rws) out.push_back(w.in);
        if (here && (lots[cur].staff & 64u) && !sim->rStoveAt.empty()) {
            // шеф стоит у той плиты, где сейчас готовится заказ (или у первой)
            V2 w = toW(sim->rStoveAt[0]), c = toW(sim->rStoveLook[0]);
            ppl::Inst in;
            in.pos = {w.x, FY, w.z};
            in.ang = std::atan2(c.x - w.x, c.z - w.z);
            in.sex = 0; in.look = 30517u + (unsigned)cur * 7u; in.prop = 6;
            bool busy = false;
            for (const SimImpl::ROrder& o : sim->rOrders) busy = busy || o.cooking;
            in.clip = in.clip2 = busy ? ppl::CLIP_TAKE : ppl::CLIP_IDLE; in.t = in.t2 = (float)GetTime();
            in.inside = true;
            out.push_back(in);
        }
    }
    if (!here) return;
    if (sim->hw.on) {                                            // работник зала с коробкой
        const SimImpl::Hand& h = sim->hw;
        V2 w = toW(h.p), c = toW(h.face);
        ppl::Inst in;
        in.pos = {w.x, FY, w.z};
        in.ang = std::atan2(c.x - w.x, c.z - w.z);
        in.sex = 0; in.look = 40993u + (unsigned)cur * 7u;
        in.clip = in.clip2 = h.moving ? ppl::CLIP_WALK : ((h.st == 2 || h.st == 4) ? ppl::CLIP_TAKE : ppl::CLIP_IDLE);
        in.t = in.t2 = h.t;
        in.carry = h.n > 0 ? 1 : 0;          // шаг 5.43: товар несёт в руках перед собой
        in.inside = true;
        out.push_back(in);
    }
    auto worker = [&](P2 at, P2 look, unsigned who, int sex) {
        V2 w = toW(at), c = toW(look);
        ppl::Inst in;
        in.pos = {w.x, FY, w.z};
        in.ang = std::atan2(c.x - w.x, c.z - w.z);
        in.sex = sex; in.look = who + (unsigned)cur * 7u;
        in.clip = in.clip2 = ppl::CLIP_IDLE; in.t = in.t2 = (float)GetTime() + who * 0.37f;
        in.inside = true;
        out.push_back(in);
    };
    if (sim->lot == cur && !nightNow()) {
        const Lot& L = lots[cur];
        if (sim->kiosk && sim->win.ok && (L.staff & 1u))         // продавец киоска стоит у окна выдачи
            worker({sim->win.c.x - sim->win.n.x * 0.55f, sim->win.c.y - sim->win.n.y * 0.55f}, {sim->win.c.x + sim->win.n.x, sim->win.c.y + sim->win.n.y}, 20261u, 1);
        if (!sim->kiosk && (L.staff & 16u)) worker(sim->guardAt, sim->guardLook, 51777u, 0);      // шаг 5.25: охранник у входа
        if ((L.staff & 32u) && cl.on && cl.lot == cur) {         // шаг 5.43: уборщик ходит по залу
            V2 w = toW(cl.p), c = toW(cl.face);
            ppl::Inst in;
            in.pos = {w.x, FY, w.z};
            in.ang = std::atan2(c.x - w.x, c.z - w.z);
            in.sex = 1; in.look = 61231u + (unsigned)cur * 7u;
            in.clip = in.clip2 = cl.moving ? ppl::CLIP_WALK : cl.st == 2 ? ppl::CLIP_TAKE : ppl::CLIP_IDLE;
            in.t = in.t2 = cl.t;
            in.inside = true;
            out.push_back(in);
        }
        if (L.staff & 8u)                                        // повар - у первой станции
            for (const PlacedItem& it : L.items) {
                if (defs[it.def].cook < 0) continue;
                P2 u = {std::cos(it.ang), std::sin(it.ang)}, v = {-u.y * hand, u.x * hand};
                float d = defs[it.def].d * 0.5f + 0.38f;
                worker({it.x + v.x * d, it.y + v.y * d}, {it.x, it.y}, 30517u, 0);
                break;
            }
    }
    if (sim->lot == cur && (lots[cur].staff & 1u) && !sim->kiosk)             // кассир стоит за кассой, лицом к покупателю
        for (const Reg& R : sim->regs) {
            if (R.item < 0 || R.item >= (int)lots[cur].items.size() || R.kind == 2) continue;
            V2 w = toW(R.seat), c = toW(R.look);
            ppl::Inst in;
            in.pos = {w.x, FY, w.z};
            in.ang = std::atan2(c.x - w.x, c.z - w.z);
            in.sex = 1; in.look = 20261u + (unsigned)cur * 7u;
            in.clip = in.clip2 = ppl::CLIP_IDLE; in.t = in.t2 = (float)GetTime();
            in.inside = true;
            out.push_back(in);
            break;
        }
}

bool Shop::setOpen(bool on) {
    if (cur < 0) return false;
    if (!sim) sim = new SimImpl(*this);
    if (sim->lot != cur || sim->stamp != layoutStamp) sim->build();
    Lot& L = lots[cur];
    if (!on) {
        L.open = false;
        say("Магазин закрыт. Покупатели в зале закончат покупки", 3.0f);
        save();
        return true;
    }
    std::string why;
    sim->stats();
    if (!sim->canOpen(why)) { say(why, 5.0f); return false; }
    L.open = true;
    sim->spawnT = 0.5f;
    if (L.biz == 1 && sim->rStoveAt.empty()) say((L.staff & (64u | 128u)) ? "Кафе-бар открыт! Гости уже идут" : "Кафе-бар открыт. Сотрудников нет: напитки готовятся, пока вы стоите за стойкой", 4.5f);
    else if (L.biz == 1) say((L.staff & 64u) ? "Ресторан открыт! Гости уже идут" : "Ресторан открыт. Шеф-повара нет: заказы готовятся, пока вы стоите у плиты", 4.5f);
    else say(sim->kinds == 0 ? "Открыто, но товар распродан: нажмите G, чтобы докупить" : "Магазин открыт! Покупатели уже идут", 3.5f);
    save();
    return true;
}

void Shop::setMarkup(float m) {
    if (cur < 0) return;
    Lot& L = lots[cur];
    L.markup = std::clamp(std::round(m * 20.0f) / 20.0f, 0.0f, 2.0f);
    say(TextFormat("Общая наценка %d %%", (int)std::lround(L.markup * 100)), 2.0f);
}

void Shop::restock() {
    if (cur < 0 || lots[cur].state == 0) return;
    // товар больше не появляется на полках сам: с коробкой в руках - раскладываем её, иначе - заказываем недостающее на рынке
    if (holding) spreadGoods();
    else quickOrder();
    if (sim) sim->stats();
}

// надписи над головами: реплики покупателей и суммы чеков
void Shop::simOverlay(const Matrix& vp, Vector3 cam, int SW, int SH) {
    if (!sim || cur < 0 || editor || sim->lot != cur) return;
    if (recNow()) return;                   // шаг 5.59: на записи камеры живых подписей нет
    restoHud(SW, SH);
    auto proj = [&](Vector3 w, Vector2& out) {
        float x = vp.m0 * w.x + vp.m4 * w.y + vp.m8 * w.z + vp.m12;
        float y = vp.m1 * w.x + vp.m5 * w.y + vp.m9 * w.z + vp.m13;
        float ww = vp.m3 * w.x + vp.m7 * w.y + vp.m11 * w.z + vp.m15;
        if (ww < 0.2f) return false;
        out = {(x / ww * 0.5f + 0.5f) * SW, (1 - (y / ww * 0.5f + 0.5f)) * SH};
        return out.x > -200 && out.x < SW + 200 && out.y > -100 && out.y < SH + 100;
    };
    auto label = [&](Vector3 w, const std::string& s, Color col, float a, float size) {
        Vector2 sp;
        float d = Vector3Distance(w, cam);
        if (d > 30 || !proj(w, sp)) return;
        float fs = std::clamp(size * 7.0f / std::max(3.0f, d), 12.0f, size);
        Vector2 m = uiMeasure(s.c_str(), fs, true);
        DrawRectangleRounded({sp.x - m.x / 2 - 8, sp.y - m.y / 2 - 4, m.x + 16, m.y + 8}, 0.5f, 6, Fade({15, 18, 26, 255}, 0.78f * a));
        uiTextC(s.c_str(), sp.x, sp.y, fs, Fade(col, a), true);
    };
    for (const Cust& c : sim->cu) {
        if (c.sayT <= 0) continue;
        label({c.in.pos.x, c.in.pos.y + 2.02f, c.in.pos.z}, c.say, c.sayC, std::clamp(c.sayT / 0.4f, 0.0f, 1.0f), 19);
    }
    for (const Floater& f : sim->fl) {
        V2 w = toW(f.p);
        label({w.x, FY + f.h, w.z}, f.text, f.col, std::clamp(f.t / 0.5f, 0.0f, 1.0f), 22);
    }
    if (lots[cur].biz == 1 && inside)                            // шаг 5.39: что нужно столам, которыми никто не занят
        for (const SimImpl::RParty& P : sim->rParties) {
            if (P.table < 0 || P.table >= (int)sim->rTables.size()) continue;
            const PlacedItem& it = lots[cur].items[sim->rTables[P.table].item];
            V2 w = toW({it.x, it.y});
            if (P.id == sim->rCarry) label({w.x, FY + 1.75f, w.z}, "Сюда: блюда", {140, 240, 160, 255}, 1.0f, 20);
            else if (P.claimed) continue;
            else if (P.state == 1 && P.t > 6.0f) label({w.x, FY + 1.75f, w.z}, "Ждут заказ", {255, 220, 130, 255}, 1.0f, 20);
            else if (P.state == 3 && P.t > 6.0f) label({w.x, FY + 1.75f, w.z}, "Блюда готовы", {255, 190, 120, 255}, 1.0f, 20);
        }
    // полоска обслуживания над кассой
    for (const Reg& R : sim->regs) {
        if (!R.serving) continue;
        V2 w = toW(R.pos);
        Vector2 sp;
        Vector3 wp = {w.x, FY + 1.42f, w.z};
        if (Vector3Distance(wp, cam) > 25 || !proj(wp, sp)) continue;
        DrawRectangleRounded({sp.x - 36, sp.y - 5, 72, 10}, 0.5f, 4, Fade({15, 18, 26, 255}, 0.8f));
        DrawRectangleRounded({sp.x - 34, sp.y - 3, 68 * std::clamp(R.prog, 0.0f, 1.0f), 6}, 0.5f, 4, {130, 240, 150, 255});
    }
}

static bool simButton(Rectangle r, const char* label, bool pointerFree, Color base, float fs = 15) {
    Vector2 m = GetMousePosition();
    bool hot = pointerFree && CheckCollisionPointRec(m, r);
    ui::face(r, base, hot);
    uiTextC(label, r.x + r.width / 2, r.y + r.height / 2, fs, WHITE, true);
    if (!pointerFree) return false;
    if (plat::touch) return plat::pressedIn({r.x - 2, r.y - 7, r.width + 4, r.height + 14});    // пальцем попасть труднее - зона чуть шире
    return hot && plat::pressedIn(r);
}

void Shop::tillDebug(int n) { for (int i = 0; i < n && tillUi(); i++) sim->tillAct(0); }
// шаг 5.16: ручная касса - небольшая панель справа: чек, оплата, сдача
bool Shop::tillUi() const { return sim && sim->seat >= 0 && !editor; }
bool Shop::tillEsc() { if (!tillUi()) return false; sim->tillAct(9); return true; }

// шаг 5.22: можно ли встать за кассу - кассира нет, игрок рядом с обычной кассой и руки свободны
int Shop::tillNear(Vector3 player) const {
    if (!sim || editor || !sim->manualTill || sim->seat >= 0 || holding || sim->lot != cur) return -1;
    P2 pl = toL(player.x, player.z);
    int best = -1; float bd = 1e9f;
    for (size_t r = 0; r < sim->regs.size(); r++) {
        const Reg& R = sim->regs[r];
        if (R.kind == 2) continue;
        float d = std::min(std::hypot(pl.x - R.seat.x, pl.y - R.seat.y), std::hypot(pl.x - R.pos.x, pl.y - R.pos.y) - (R.kind == 1 ? 0.5f : 0.0f));
        if (d < 1.7f && d < bd) { bd = d; best = (int)r; }
    }
    return best;
}
bool Shop::tillSit(Vector3 player) {
    int r = tillNear(player);
    if (r < 0) return false;
    sim->seat = r; sim->till = SimImpl::Till{};
    return true;
}
// пока игрок за кассой, он стоит на месте кассира и смотрит на ленту и покупателя
bool Shop::tillPose(Vector3& player, float& yaw, float& pitch) {
    if (!tillUi() || sim->seat >= (int)sim->regs.size()) return false;
    const Reg& R = sim->regs[sim->seat];
    if (R.seatOk) { V2 w = toW(R.seat); player.x = w.x; player.z = w.z; }
    V2 t = toW(R.look);
    float dx = t.x - player.x, dz = t.z - player.z, d = std::max(0.3f, std::hypot(dx, dz));
    float wantYaw = std::atan2(dx, -dz), wantPitch = std::atan2((R.kind == 1 ? 1.02f : R.front ? 1.02f : 1.25f) - 1.66f, d);
    float dy = std::remainder(wantYaw - yaw, 2.0f * PI);
    yaw += dy * 0.25f; pitch += (wantPitch - pitch) * 0.25f;
    return true;
}
// товар покупателя лежит на ленте кассового бокса; пробитый - в зоне упаковки
static bool tillGoodsPos(int i, int scanned, Vector3& p) {
    static const float BX[4] = {0.47f, 0.67f, 0.93f, 1.13f};
    if (i < scanned) { int k = i; if (k >= 8) return false; p = {BX[k % 4], 0.862f, 0.04f + 0.21f * (k / 4)}; return true; }
    int jn = i - scanned;
    if (jn >= 5) return false;
    p = {-0.30f - 0.21f * jn, 0.877f, 0.13f};
    return true;
}
// шаг 5.35: прилавок с кассой - покупатель выкладывает товар на стол сбоку от кассы (side = +1/-1), пробитый товар
// продавец откладывает по другую сторону. Оси кассы: x - вдоль прилавка, z - к продавцу.
static bool tillGoodsPos0(int i, int scanned, float side, float zs, Vector3& p) {
    if (i < scanned) { int k = scanned - 1 - i; if (k >= 2) return false; p = {side * (0.46f + 0.20f * k), 0.004f, zs * 0.36f}; return true; }   // пробитое - ближе к продавцу, дальше оно уходит в пакет
    int jn = i - scanned;
    if (jn >= 6) return false;
    p = {side * (0.46f + 0.20f * (jn % 2)), 0.004f, zs * (-0.34f + 0.21f * (jn / 2))};
    return true;
}
float Shop::tillSide(int reg) const { return sim && reg >= 0 && reg < (int)sim->regs.size() ? sim->regs[reg].side : 1.0f; }
void Shop::tillSubmit() {
    if (!sim || cur < 0 || sim->lot != cur || editor) return;
    const Lot& L = lots[cur];
    for (size_t r = 0; r < sim->regs.size(); r++) {
        const Reg& R = sim->regs[r];
        if (R.kind > 1 || !R.serving || R.item < 0 || R.item >= (int)L.items.size()) continue;
        const float side0 = R.kind == 0 ? tillSide((int)r) : 1.0f, zs0 = R.zs;
        Cust* c = sim->custById(R.serving);
        if (!c || c->state != ST_PAY) continue;
        const int n = (int)c->basket.size();
        int scanned = sim->till.cust == c->id ? (sim->till.phase == 0 ? sim->till.scanned : n) : sim->manualTill ? 0 : (int)(R.prog * (n + 0.5f));
        Matrix base = itemMatrix(L.items[R.item]);
        for (int i = 0; i < n; i++) {
            Vector3 q;
            int d = c->basket[i].def;
            if (d < 0 || d >= (int)defs.size() || !(R.kind == 0 ? tillGoodsPos0(i, scanned, side0, zs0, q) : tillGoodsPos(i, scanned, q))) continue;
            int md = modelOf(d);
            if (md < 0) continue;
            const ItemDef& D = defs[d];
            float sc = std::min(1.0f, std::min(0.19f / std::max(0.01f, std::max(D.w, D.d)), 0.24f / std::max(0.01f, D.h)));
            mdl::dynAdd(md, MatrixMultiply(MatrixMultiply(MatrixScale(sc, sc, sc), MatrixTranslate(q.x, q.y, q.z)), base));
        }
    }
}

void Shop::drawTill(int SW, int SH, bool pointerFree) {
    if (!sim || editor) return;
    SimImpl& M = *sim;
    const float k = std::clamp(SH / 720.0f, 0.8f, 1.7f);
    if (M.seat < 0) {                                       // подсказка: встать за кассу
        if (tillNear(tillPlayer) < 0) return;
        const char* t = plat::touch ? "Встать за кассу" : "E · Встать за кассу";
        float w = uiMeasure(t, 15 * k, true).x + 40 * k;
        Rectangle r = {SW * 0.5f - w * 0.5f, SH * 0.60f, w, 38 * k};
        uiRects.push_back(r);
        if (simButton(r, t, pointerFree || plat::touch, {40, 100, 170, 240}, 15 * k) || (!plat::touch && IsKeyPressed(KEY_E))) tillSit(tillPlayer);
        return;
    }
    if (M.seat >= (int)M.regs.size()) return;
    const Reg& R = M.regs[M.seat];
    SimImpl::Till& T = M.till;
    Cust* c = M.custById(T.cust);
    const float w = 336 * k, lh = 19 * k, fs = 13 * k, pad = 12 * k;
    const float bh = (plat::touch ? 36.0f : 30.0f) * k;
    const Color cg = {46, 135, 76, 245}, cn = {58, 66, 82, 245}, cb = {36, 104, 178, 245}, cr = {150, 60, 60, 245};
    Rectangle p = {R.kind == 1 ? 14 * k : SW - w - 14 * k, 78 * k, w, std::min(SH - 78 * k - 14 * k, 610 * k)};      // у бокса лента справа - панель слева
    uiRects.push_back(p);
    ui::windowK(p, nullptr, nullptr, {28, 92, 164, 255}, k * 34.0f / 42.0f, 0);
    uiText(R.kind == 1 ? "КАССА · бокс с лентой" : "КАССА", p.x + pad, p.y + 8 * k, 15 * k, WHITE, true);
    const char* st = TextFormat("чеков %d · ошибок %d", M.tillServed, M.tillMistakes);
    uiText(st, p.x + w - pad - uiMeasure(st, 12 * k, false).x, p.y + 11 * k, 12 * k, {214, 228, 246, 255});
    float x = p.x + pad, y = p.y + 44 * k, iw = w - 2 * pad;
    int act = -1;
    const bool key = !plat::touch && (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_ENTER));
    const float yLeave = p.y + p.height - bh - 10 * k;
    if (simButton({x, yLeave, iw, bh}, plat::touch ? "Отойти от кассы" : "Esc · Отойти от кассы", pointerFree, cn, fs)) act = 9;
    if (!c) {
        int q = (int)R.queue.size();
        uiText("Свободная касса", x, y, 17 * k, {130, 240, 150, 255}, true); y += 28 * k;
        uiText(q > 0 ? TextFormat("В очереди: %d — покупатель подходит", q) : "Ждём покупателя…", x, y, fs, {190, 198, 212, 255}); y += lh * 1.6f;
        uiText("Как работать:", x, y, fs, WHITE, true); y += lh;
        static const char* HOW[4] = {"1. Покупатель выкладывает товар на стол —", "    нажмите на каждый товар (или клавиша E).", "2. Он протягивает карту или деньги — нажмите на них.", "3. Наличные: отсчитайте сдачу из ящика."};
        for (const char* hl : HOW) { uiText(hl, x, y, 12 * k, {170, 180, 196, 255}); y += lh * 0.95f; }
        if (act >= 0) M.tillAct(act);
        return;
    }
    // чек
    const int nl = (int)c->basket.size(), show = std::min(nl, T.phase == 2 ? 5 : 7);
    DrawRectangleRounded({x - 4 * k, y - 4 * k, iw + 8 * k, show * lh + (nl > show ? lh : 0) + 40 * k}, 0.04f, 4, {232, 236, 242, 255});
    const Color ink = {30, 36, 46, 255}, pale = {150, 156, 168, 255};
    int first = std::clamp(T.scanned - show + 1, 0, std::max(0, nl - show));
    long long sum = 0;
    for (int i = 0; i < nl; i++) {
        const Got& g = c->basket[i];
        bool done = i < T.scanned || T.phase != 0;
        if (done) sum += (long long)g.price * g.n;
        if (i < first || i >= first + show) continue;
        if (done && i == T.scanned - 1 && T.flash > 0 && T.phase == 0) DrawRectangle((int)(x - 2 * k), (int)(y - 1 * k), (int)(iw + 4 * k), (int)lh, Fade({70, 200, 110, 255}, 0.5f * T.flash / 0.25f));
        std::string nm = M.shortName(g.def);
        if (g.n > 1) nm += TextFormat(" ×%d", g.n);
        uiText(nm.c_str(), x, y, fs, done ? ink : pale, false, false);
        const char* pr = done ? TextFormat("%s ₽", fmtMoney((long long)g.price * g.n)) : "· · ·";
        uiText(pr, x + iw - uiMeasure(pr, fs, false).x, y, fs, done ? ink : pale, false, false);
        y += lh;
    }
    if (nl > show) { uiText(TextFormat("… всего позиций: %d", nl), x, y, 12 * k, pale, false, false); y += lh; }
    DrawRectangle((int)x, (int)(y + 3 * k), (int)iw, 1, {150, 156, 168, 255});
    y += 9 * k;
    uiText("ИТОГО", x, y, 16 * k, ink, true, false);
    const char* tot = TextFormat("%s ₽", fmtMoney(T.phase == 0 ? sum : c->total));
    uiText(tot, x + iw - uiMeasure(tot, 16 * k, true).x, y, 16 * k, ink, true, false);
    y += 36 * k;
    if (T.phase == 0) {
        // товары на ленте: кнопка на каждую непробитую строку
        uiText(TextFormat("На ленте: %d из %d", nl - T.scanned, nl), x, y, fs, {190, 198, 212, 255}); y += lh + 2 * k;
        const float tw = (iw - 6 * k) / 2, th = bh;
        int shown = 0;
        const bool onTable = R.kind <= 1;               // шаг 5.35: товар лежит на столе - нажимают прямо на него
        if (onTable) { uiText(plat::touch ? "Нажимайте на товар на столе." : "Нажимайте на товар на столе (или E).", x, y, 12 * k, {170, 180, 196, 255}); y += lh; }
        for (int i = T.scanned; i < nl && shown < 6 && !onTable; i++, shown++) {
            const Got& g = c->basket[i];
            std::string nm = M.shortName(g.def);
            if (g.n > 1) nm += TextFormat(" ×%d", g.n);
            while (nm.size() > 4 && uiMeasure(nm.c_str(), 12 * k, false).x > tw - 12 * k) { nm.pop_back(); while (!nm.empty() && ((unsigned char)nm.back() & 0xC0) == 0x80) nm.pop_back(); }
            Rectangle tr = {x + (shown % 2) * (tw + 6 * k), y + (shown / 2) * (th + 5 * k), tw, th};
            if (simButton(tr, nm.c_str(), pointerFree, cn, 12 * k)) act = 100 + i;
        }
        y += ((shown + 1) / 2) * (th + 5 * k) + 4 * k;
        if (simButton({x, y, iw, bh}, plat::touch ? "Пробить следующий" : "E · Пробить следующий", pointerFree, cb, fs) || key) act = 0;
        // те же товары прямо на ленте: кружок над каждым, по нему можно нажать
        if (R.kind <= 1 && R.item >= 0 && R.item < (int)lots[cur].items.size()) {
            Matrix base = itemMatrix(lots[cur].items[R.item]), vpm = MatrixMultiply(tillView, tillProj);
            Vector2 mp = plat::pos();
            const float side0 = R.kind == 0 ? tillSide(M.seat) : 1.0f, zs0 = R.zs;
            for (int i = T.scanned; i < nl; i++) {
                Vector3 q;
                if (!(R.kind == 0 ? tillGoodsPos0(i, T.scanned, side0, zs0, q) : tillGoodsPos(i, T.scanned, q))) break;
                Vector3 wq = Vector3Transform({q.x, q.y + 0.10f, q.z}, base);
                Quaternion cl = QuaternionTransform({wq.x, wq.y, wq.z, 1.0f}, vpm);
                if (cl.w < 0.05f) continue;
                Vector2 sp = {(cl.x / cl.w * 0.5f + 0.5f) * SW, (1.0f - (cl.y / cl.w * 0.5f + 0.5f)) * SH};
                if (sp.x > p.x - 10 * k && sp.x < p.x + p.width + 10 * k) continue;
                float rad = std::clamp(150.0f * k / cl.w * 0.24f, 16.0f * k, 46.0f * k);
                bool hov = (pointerFree || plat::touch) && CheckCollisionPointCircle(mp, sp, rad);
                DrawRing(sp, rad - 2.5f * k, rad, 0, 360, 32, hov ? Color{120, 240, 150, 255} : Color{255, 255, 255, (unsigned char)(i == T.scanned ? 200 : 90)});
                if (hov && plat::pressed()) act = 100 + i;
            }
        }
    } else if (T.phase == 4) {
        // шаг 5.35: покупатель протягивает карту или деньги - нажмите на то, что он даёт
        uiText(T.card ? "Покупатель протягивает карту —" : "Покупатель протягивает деньги —", x, y, fs, WHITE); y += lh;
        uiText(plat::touch ? "нажмите на неё." : "нажмите на неё (или клавиша E).", x, y, fs, {190, 198, 212, 255}); y += lh + 4 * k;
        bool drawn = false;
        if (R.item >= 0 && R.item < (int)lots[cur].items.size()) {
            Matrix base = itemMatrix(lots[cur].items[R.item]), vpm = MatrixMultiply(tillView, tillProj);
            const float side0 = R.kind == 0 ? tillSide(M.seat) : 1.0f, zs0 = R.zs;
            Vector3 hq = R.kind == 0 ? Vector3{side0 * 0.40f, 0.24f, zs0 * -0.22f} : Vector3{0.36f, 1.12f, 0.52f};
            Vector3 wq = Vector3Transform(hq, base);
            Quaternion cl = QuaternionTransform({wq.x, wq.y, wq.z, 1.0f}, vpm);
            if (cl.w > 0.05f) {
                Vector2 sp = {(cl.x / cl.w * 0.5f + 0.5f) * SW, (1.0f - (cl.y / cl.w * 0.5f + 0.5f)) * SH};
                sp.x = std::clamp(sp.x, 70.0f * k, SW - 70.0f * k); sp.y = std::clamp(sp.y, 90.0f * k, SH - 70.0f * k);
                if (sp.x > p.x - 60 * k && sp.x < p.x + p.width + 60 * k) sp.x = R.kind == 1 ? p.x + p.width + 80 * k : p.x - 80 * k;
                float u = std::clamp(120.0f * k / cl.w, 46.0f * k, 96.0f * k), bob = std::sin((float)GetTime() * 3.0f) * 3.0f * k;
                Rectangle cr2 = T.card ? Rectangle{sp.x - u * 0.5f, sp.y - u * 0.32f + bob, u, u * 0.63f} : Rectangle{sp.x - u * 0.55f, sp.y - u * 0.26f + bob, u * 1.1f, u * 0.5f};
                Vector2 mp = plat::pos();
                bool hov = (pointerFree || plat::touch) && CheckCollisionPointRec(mp, {cr2.x - 10 * k, cr2.y - 10 * k, cr2.width + 20 * k, cr2.height + 20 * k});
                // рука покупателя
                DrawRectangleRounded({cr2.x + cr2.width * 0.30f, cr2.y - cr2.height * 0.62f, cr2.width * 0.40f, cr2.height * 0.80f}, 0.5f, 6, {232, 190, 160, 255});
                if (T.card) {
                    DrawRectangleRounded(cr2, 0.14f, 6, {36, 84, 170, 255});
                    DrawRectangle((int)cr2.x, (int)(cr2.y + cr2.height * 0.18f), (int)cr2.width, (int)(cr2.height * 0.16f), {16, 24, 40, 255});
                    DrawRectangleRounded({cr2.x + cr2.width * 0.10f, cr2.y + cr2.height * 0.48f, cr2.width * 0.20f, cr2.height * 0.24f}, 0.3f, 4, {226, 196, 110, 255});
                    uiText("•••• 4821", cr2.x + cr2.width * 0.36f, cr2.y + cr2.height * 0.62f, std::max(9.0f, u * 0.13f), WHITE, false, false);
                } else {
                    for (int b2 = 2; b2 >= 0; b2--) {
                        Rectangle br = {cr2.x + b2 * 5 * k, cr2.y - b2 * 4 * k, cr2.width, cr2.height};
                        DrawRectangleRounded(br, 0.08f, 4, b2 == 0 ? Color{120, 176, 132, 255} : Color{98, 150, 112, 255});
                        DrawRectangleRoundedLinesEx(br, 0.08f, 4, 1.5f, {60, 104, 74, 255});
                    }
                    DrawCircle((int)(cr2.x + cr2.width * 0.5f), (int)(cr2.y + cr2.height * 0.5f), cr2.height * 0.26f, {150, 200, 160, 255});
                    uiTextC("₽", cr2.x + cr2.width * 0.5f, cr2.y + cr2.height * 0.5f, std::max(11.0f, u * 0.2f), {40, 84, 54, 255}, true);
                }
                DrawRectangleRoundedLinesEx({cr2.x - 6 * k, cr2.y - 6 * k, cr2.width + 12 * k, cr2.height + 12 * k}, 0.2f, 6, hov ? 3.5f : 2.0f, hov ? Color{120, 240, 150, 255} : Color{255, 255, 255, 190});
                drawn = true;
                if (hov && plat::pressed()) act = T.card ? 10 : 11;
            }
        }
        if (key) act = T.card ? 10 : 11;
        if (!drawn && simButton({x, y, iw, bh * 1.25f}, T.card ? "Взять карту" : "Взять деньги", pointerFree, T.card ? cb : cg, 14 * k)) act = T.card ? 10 : 11;
    } else if (T.phase == 3) {
        DrawRectangleRounded({x, y, iw, bh}, 0.25f, 6, cn);
        uiTextC("Терминал: обработка…", x + iw / 2, y + bh / 2, fs, WHITE, true);
    } else {
        uiText(TextFormat("Получено: %s ₽", fmtMoney(T.given)), x, y, 14 * k, WHITE, true);
        y += lh + 2 * k;
        if (T.change > 0) {
            uiText(TextFormat("Сдача: %s ₽", fmtMoney(T.change)), x, y, 14 * k, {255, 220, 150, 255}, true);
            const char* outS = TextFormat("отсчитано: %s ₽", fmtMoney(T.out));
            uiText(outS, x + iw - uiMeasure(outS, fs, false).x, y + 1 * k, fs, T.out == T.change ? Color{130, 240, 150, 255} : T.out > T.change ? Color{255, 150, 120, 255} : Color{200, 206, 218, 255});
            y += lh + 6 * k;
            // денежный ящик: купюры сверху, монеты снизу
            DrawRectangleRounded({x - 4 * k, y - 4 * k, iw + 8 * k, 2 * bh + 13 * k}, 0.08f, 4, {34, 38, 46, 255});
            static const char* BL[7] = {"1000", "500", "100", "50", "10", "5", "1"};
            static const Color BC[7] = {{60, 130, 150, 255}, {150, 70, 110, 255}, {150, 120, 70, 255}, {70, 110, 150, 255}, {150, 150, 156, 255}, {150, 150, 156, 255}, {150, 150, 156, 255}};
            float bw4 = (iw - 3 * 5 * k) / 4, bw3 = (iw - 2 * 5 * k) / 3;
            for (int i = 0; i < 4; i++) if (simButton({x + i * (bw4 + 5 * k), y, bw4, bh}, BL[i], pointerFree, BC[i], 13 * k)) act = 1 + i;
            y += bh + 5 * k;
            for (int i = 4; i < 7; i++) if (simButton({x + (i - 4) * (bw3 + 5 * k), y, bw3, bh}, BL[i], pointerFree, BC[i], 13 * k)) act = 1 + i;
            y += bh + 12 * k;
            if (simButton({x, y, iw * 0.30f, bh}, "Сброс", pointerFree, cr, fs)) act = 8;
            if (simButton({x + iw * 0.32f, y, iw * 0.68f, bh}, plat::touch ? "Отдать сдачу" : "E · Отдать сдачу", pointerFree, cg, fs) || key) act = 0;
        } else {
            uiText("Без сдачи", x, y, 14 * k, {130, 240, 150, 255}, true);
            y += lh + 6 * k;
            if (simButton({x, y, iw, bh}, plat::touch ? "Принять деньги" : "E · Принять деньги", pointerFree, cg, fs) || key) act = 0;
        }
    }
    if (T.msgT > 0) {
        DrawRectangleRounded({x - 4 * k, yLeave - 30 * k, iw + 8 * k, 24 * k}, 0.3f, 4, {120, 40, 36, 240});
        uiTextC(T.msg.c_str(), x + iw / 2, yLeave - 18 * k, fs, WHITE, true);
    }
    if (act >= 0) M.tillAct(act);
}

// торговля в одну строку под сводкой; по нажатию (или клавише I) раскрывается небольшая панель
// шаг 5.59: автотест задержания. «Игрок» ловит воров сам и по очереди берёт штраф, зовёт полицию, отпускает; потом воров ловит охранник.
// demo > 0 - не тест, а сцена для снимка: 1 - вор задержан и ждёт решения, 2 - пришёл полицейский, 3 - идёт запись камеры, 4 - архив записей
void Shop::holdTest(int demo) {
    if (!sim || cur < 0 || sim->lot != cur) { printf("HOLDTEST FAIL: магазин не открыт\n"); return; }
    SimImpl& M = *sim; Lot& L = lots[cur];
    const unsigned staff0 = L.staff; const float k0 = theftK; const long long m0 = money;
    const int fined0 = theftFined, pol0 = theftPolice, rec0 = camRecId;
    theftK = 60; holdForce = true; inside = true;
    L.staff &= ~16u;
    static const int CH[3] = {2, 3, 1};
    int ci = 0, lastId = 0, chNow = 0, stage = 0, polStage = 0, released = 0, seen = 0, recs = 0;
    const P2 far = {M.doorIn.x, M.doorIn.y + 40.0f};
    P2 pp = far, thiefAt = far;
    float t = 0;
    for (; t < 2400; t += 0.05f) {
        clockMin = 12 * 60;
        pp = far;
        if (stage == 0)
            for (const Cust& c : M.cu)
                if ((c.thief && !c.basket.empty() && c.state == ST_LEAVE) || (c.held >= 1 && c.held <= 3)) {
                    P2 d = {M.doorIn.x - c.p.x, M.doorIn.y - c.p.y}; float dl = std::max(0.3f, std::hypot(d.x, d.y));
                    const float gap = demo ? (c.held ? 2.3f : 1.2f) : 0.9f;
                    pp = {c.p.x + d.x / dl * gap, c.p.y + d.y / dl * gap}; thiefAt = c.p; break;
                }
        if (holdId && stage == 0) {
            if (demo == 1) break;
            if (holdId != lastId) { lastId = holdId; chNow = demo == 2 ? 3 : CH[ci++ % 3]; }
            holdChoice = chNow;
        }
        if (demo == 2 && M.cop.on && M.cop.st == 1 && M.cop.t < 1.6f) break;
        V2 w = toW(pp);
        M.step(0.05f, {w.x, 0, w.z});
        released = seen = recs = 0;
        for (const CamRec& r : camRecs) if (r.id > rec0) { recs++; released += r.res == 1; seen += r.seen >= 20 && r.tr.size() >= 4; }
        if (demo >= 3 && seen >= 1 && recs >= (demo == 4 ? 5 : 1)) break;
        if (stage == 0 && theftFined > fined0 && theftPolice > pol0 && released >= 1 && !M.cop.on && !holdId) { stage = 1; polStage = theftPolice; L.staff |= 16u; }
        if (stage == 1 && theftPolice > polStage && !M.cop.on) break;
    }
    if (demo) {
        V2 w = toW(pp), th = toW(thiefAt);
        tillSpot = {w.x, std::atan2(th.x - w.x, -(th.z - w.z)), w.z};      // y - куда смотреть
        if (demo >= 3) {
            pc = 3; recList = demo == 4;
            if (demo == 3) for (int i = (int)camRecs.size() - 1; i >= 0; i--) if (camRecs[(size_t)i].seen >= 20 && camRecs[(size_t)i].tr.size() >= 4) { recPlay = i; recT = ((float)camRecs[(size_t)i].tr.size() - 1) * REC_DT * 0.62f; recPause = true; break; }
        }
        printf("HOLDDEMO %d t=%.0f hold=%d cop=%d/%d recs=%d seen=%d play=%d\n", demo, t, holdId, (int)M.cop.on, M.cop.st, recs, seen, recPlay);
        theftK = 0; holdForce = false;
        return;
    }
    const int fined = theftFined - fined0, police = theftPolice - pol0;
    const bool calm = L.calmTill == day + 2;
    const bool pass = fined >= 1 && money - m0 >= 300 && police >= 2 && released >= 1 && recs >= 4 && seen >= 1 && calm;
    printf("HOLDTEST time=%.0f s fined=%d (+%lld ₽) police=%d (guard %d) released=%d records=%d watchable=%d calm=%d %s\n", t, fined, fineTotal, police, theftPolice - polStage, released, recs, seen, (int)calm,
           pass ? "PASS" : "FAIL");
    L.staff = staff0; theftK = k0; holdForce = false;
}

// шаг 5.59: вор задержан - что с ним делать. Клавиши 1-3 (когда игрок не за кассой), на телефоне и с открытым курсором - кнопки
void Shop::drawHold(int SW, int SH, bool pointerFree) {
    if (!holdId || !sim || cur < 0 || !inside || editor || pc) return;
    static const char* WHO[4] = {"Вы задержали вора", "", "Работник зала задержал вора", "Охранник задержал вора"};
    const float w = 640, h = 104, x = SW * 0.5f - w * 0.5f, y = SH - 232.0f;
    Rectangle box = {x, y, w, h};
    DrawRectangleRounded(box, 0.14f, 8, {22, 26, 34, 236});
    DrawRectangleRoundedLines(box, 0.14f, 8, {235, 120, 100, 255});
    uiRects.push_back(box);
    uiText(TextFormat("%s: товар на %s ₽ вернулся на полки", WHO[std::clamp(holdBy, 0, 3)], fmtMoney(holdWorth)), x + 16, y + 10, 17, {255, 226, 170, 255}, true);
    uiText(holdGuard ? TextFormat("Через %d с охранник сам вызовет полицию", std::max(0, (int)holdLeft)) : TextFormat("Не отходите: без присмотра он сбежит · отпустят через %d с", std::max(0, (int)holdLeft)),
           x + 16, y + 34, 13, {190, 198, 212, 255}, false);
    const bool keys = !tillUi();
    const char* L1 = keys && !plat::touch ? "1 · Отпустить" : "Отпустить";
    std::string l2 = holdNoFine ? std::string("Платить не будет") : std::string(keys && !plat::touch ? "2 · " : "") + TextFormat("Штраф %s ₽", fmtMoney(holdFine));
    const char* L3 = keys && !plat::touch ? "3 · Полиция" : "Полиция";
    const float bw = (w - 32 - 16) / 3.0f, by = y + 58;
    auto hb = [&](int i, const char* t, Color c, int key) {
        Rectangle r = {x + 16 + i * (bw + 8), by, bw, 34};
        ui::face(r, c);
        uiTextC(t, r.x + r.width * 0.5f, r.y + r.height * 0.5f, 15, WHITE, true);
        return ((pointerFree || plat::touch) && plat::pressedIn(r)) || (keys && IsKeyPressed(key));
    };
    if (hb(0, L1, {70, 78, 92, 255}, KEY_ONE)) holdChoice = 1;
    if (hb(1, l2.c_str(), holdNoFine ? Color{96, 100, 110, 255} : Color{46, 125, 70, 255}, KEY_TWO) && !holdNoFine) holdChoice = 2;
    if (hb(2, L3, {40, 100, 170, 255}, KEY_THREE)) holdChoice = 3;
}

void Shop::drawShopChip(int SW, int SH, bool pointerFree, float top) {
    (void)SW; (void)SH;
    if (cur < 0 || !inside || editor || lots[cur].state == 0) return;
    if (!sim) sim = new SimImpl(*this);
    if (sim->lot != cur || sim->stamp != layoutStamp) sim->build();
    Lot& L = lots[cur];
    SimImpl& M = *sim;
    const Color dim = {200, 208, 220, 255}, good = {130, 235, 150, 255}, warn = {255, 200, 120, 255}, bad = {255, 130, 120, 255};
    const Color cg = {46, 125, 70, 235}, cn = {70, 78, 92, 235}, cb = {40, 100, 170, 235}, cr = {150, 62, 54, 235};
    std::string why;
    bool can = M.canOpen(why);
    std::string s = L.open ? (nightNow() ? "Открыто · ночь" : "Открыто") : "Закрыто";
    const bool resto = L.biz == 1;
    if (resto) { int busy = 0; for (const SimImpl::RTable& T : M.rTables) busy += T.party >= 0; s += TextFormat(" · счетов %d · оценка %.1f · столов занято %d/%d", L.dayChecks, L.rating * 5.0f, busy, (int)M.rTables.size()); }
    else s += TextFormat(" · чеков %d · оценка %.1f · товар %d/%d", L.dayChecks, L.rating * 5.0f, M.packsLeft, M.packs - M.noAccess);
    if (adFlow(cur) > 1.01f) s += TextFormat(" · реклама +%d %%", (int)std::lround((adFlow(cur) - 1.0f) * 100));      // шаг 5.59
    if (decoFlow(cur) > 1.01f) s += TextFormat(" · витрина +%d %%", (int)std::lround((decoFlow(cur) - 1.0f) * 100));
    float fs = 13, cw = uiMeasure(s.c_str(), fs, true).x + 44, chh = plat::touch ? 28.0f : 24.0f;
    Rectangle chip = {8, top, cw, chh};
    ui::pill(chip, {10, 14, 20, 140});
    DrawCircle((int)chip.x + 12, (int)(chip.y + chh / 2), 4.5f, L.open ? (nightNow() ? warn : good) : bad);
    uiText(s.c_str(), chip.x + 22, chip.y + (chh - fs) / 2 - 1, fs, (M.packsLeft || resto) ? WHITE : warn, true);
    {   // стрелка "развернуть"
        float ax = chip.x + cw - 13, ay = chip.y + chh / 2;
        if (panelOpen) DrawTriangle({ax - 5, ay + 3}, {ax + 5, ay + 3}, {ax, ay - 3}, dim);
        else DrawTriangle({ax - 5, ay - 3}, {ax, ay + 3}, {ax + 5, ay - 3}, dim);
    }
    uiRects.push_back(chip);
    if (pointerFree && plat::pressedIn({chip.x, chip.y - 3, chip.width, chip.height + 6})) { panelOpen = !panelOpen; return; }
    if (!panelOpen) {
        // закрытый магазин или пустые полки - короткая подсказка рядом, пока панель свёрнута
        const char* hint = !can ? why.c_str() : !L.open ? (plat::touch ? "нажмите, чтобы открыть магазин" : "O — открыть магазин · I — подробнее") : (M.packsLeft == 0 && !resto ? "товар распродан" : "");
        // киоск: заказ того, кто стоит у окна, виден и тогда, когда игрок отвернулся к станции
        std::string ord; bool hurry = false;
        if (M.kiosk && L.open)
            for (const Cust& c : M.cu)
                if (c.state == ST_KSERVE && c.wi < c.wants.size()) { ord = "Заказ: " + M.orderText(c); hurry = c.waitDish; }
        if (!ord.empty()) {
            if (hurry) ord += " — ждёт, готовьте";
            else if (!M.playerAtWin && !M.seller) ord += " — подойдите к окну";
            if (M.kq.size() > 1) ord += TextFormat(" · в очереди ещё %d", (int)M.kq.size() - 1);
            float ow = uiMeasure(ord.c_str(), 13, true).x + 20;
            Rectangle orc = {chip.x + cw + 8, chip.y, ow, chh};
            ui::pill(orc, {10, 14, 20, 150});
            uiText(ord.c_str(), orc.x + 10, orc.y + (chh - 13) / 2 - 1, 13, hurry || (!M.playerAtWin && !M.seller) ? warn : WHITE, true);
        } else if (hint[0]) uiText(hint, chip.x + cw + 8, chip.y + (chh - 12) / 2, 12, can ? dim : warn);
        return;
    }
    const float bh = plat::touch ? 32.0f : 26.0f;
    float x = 8, y = top + chh + 4, w = 316, h = 3 * (bh + 6) + 4 * 18 + 16;
    Rectangle pr = {x, y, w, h};
    ui::pill(pr, {12, 16, 24, 205});
    uiRects.push_back(pr);
    float tx = x + 10, ty = y + 8;
    if (simButton({tx, ty, 118, bh}, plat::touch ? (L.open ? "Закрыть" : "Открыть") : (L.open ? "O · Закрыть" : "O · Открыть"), pointerFree, L.open ? cn : cg, 13)) setOpen(!L.open);
    long long plan = resto ? 0 : restockPlan();
    if (resto) uiText("меню: компьютер → «Бизнес»", tx + 132, ty + (bh - 13) / 2, 12.5f, dim);
    else if (holdingGoods()) { if (simButton({tx + 124, ty, w - 144, bh}, plat::touch ? "Разложить по полкам" : "G · Разложить по полкам", pointerFree, cb, 13)) restock(); }
    else if (plan > 0) { if (simButton({tx + 124, ty, w - 144, bh}, TextFormat(plat::touch ? "Дозаказать: %s ₽" : "G · Дозаказать: %s ₽", fmtMoney(plan)), pointerFree, cb, 13)) restock(); }
    else uiText(M.restockCost > 0 ? "товар уже заказан" : "полки полные", tx + 132, ty + (bh - 13) / 2, 12.5f, dim);
    ty += bh + 8;
    int inHall = 0, inQueue = 0;
    for (const Cust& c : M.cu) { inHall += c.state >= ST_ENTER && c.state <= ST_LEAVE; inQueue += c.state == ST_QUEUE || c.state == ST_TOQUEUE || c.state == ST_PAY || c.state == ST_WAITQ; }
    uiText(TextFormat("Сегодня: выручка %s ₽ · прибыль %s ₽", fmtMoney(L.dayRev), fmtMoney(L.dayRev - L.dayCogs)), tx, ty, 13, L.dayRev - L.dayCogs > 0 ? good : dim);
    ty += 18;
    if (resto) {
        int g = 0;
        for (const SimImpl::RParty& P : M.rParties) if (P.state < 5) g += (int)P.g.size();
        uiText(TextFormat("Гостей %d · блюд на кухне %d · не дождались %d", g, (int)M.rOrders.size(), L.lost), tx, ty, 13, dim);
    } else if (M.kiosk) uiText(TextFormat("У окна %d · ждут горячее %d · ушли ни с чем %d", (int)M.kq.size(), L.dishWant[0] + L.dishWant[1], L.lost), tx, ty, 13, dim);
    else uiText(TextFormat("В зале %d · в очереди %d · ушли ни с чем %d", inHall, inQueue, L.lost), tx, ty, 13, dim);
    ty += 18;
    if (level() < MAX_LEVEL) uiText(TextFormat("Аренда %s ₽ в день · уровень %d (до %d-го: %d)", fmtMoney(L.state == 1 ? (city->premises[cur].rent + 15) / 30 : 0), level(), level() + 1, std::max(0, xpForLevel(level() + 1) - xp)), tx, ty, 13, dim);
    else uiText(TextFormat("Аренда %s ₽ в день · уровень %d (высший)", fmtMoney(L.state == 1 ? (city->premises[cur].rent + 15) / 30 : 0), level()), tx, ty, 13, dim);
    ty += 18;
    if (M.noAccess > 0 && !resto) uiText(TextFormat("Нет подхода к товару: %d упак.", M.noAccess), tx, ty, 13, warn);
    else if (!can) uiText(why.c_str(), tx, ty, 13, warn);
    else if (resto && L.open && nightNow()) uiText("Ночь: гости придут с 7:00", tx, ty, 13, warn);
    else if (resto && L.open && M.rStoveAt.empty()) uiText((L.staff & (64u | 128u)) ? "Кафе-бар: напитки наливают за стойкой" : M.rPlayerBar ? "Вы за стойкой: напитки готовятся" : "За стойкой никого: встаньте за неё", tx, ty, 13, (L.staff & (64u | 128u)) || M.rPlayerBar ? good : warn);
    else if (resto && L.open) uiText((L.staff & 64u) ? ((L.staff & 128u) ? "На кухне шеф-повар, в зале официант" : "Шеф-повар готовит; официанта нет — гости ждут дольше") : M.rPlayerCook ? "Вы у плиты: заказы готовятся" : "Шеф-повара нет: встаньте к плите", tx, ty, 13, (L.staff & 64u) || M.rPlayerCook ? good : warn);
    else if (resto) uiText("Ресторан закрыт", tx, ty, 13, dim);
    else if (L.open && nightNow()) uiText("Ночь: покупатели придут с 7:00", tx, ty, 13, warn);
    else if (L.open && M.kiosk) uiText(M.seller ? "У окна продавец" : M.playerAtWin ? "Вы у окна: покупателей обслуживают" : "Подойдите к окну: покупатели ждут", tx, ty, 13, M.seller || M.playerAtWin ? good : warn);
    else if (L.open) uiText((L.staff & 1u) ? "За кассой кассир" : M.manualTill ? (M.seat >= 0 ? "Вы за кассой" : "Кассира нет: встаньте за кассу сами") : M.playerAtReg ? "Вы за кассой: чеки быстрее" : "Вы далеко от кассы: чеки медленнее", tx, ty, 13, M.playerAtReg ? good : dim);
    else uiText("Магазин закрыт", tx, ty, 13, dim);
    ty += 22;
    if (!resto) {
        uiText(TextFormat("Наценка %d %%", (int)std::lround(L.markup * 100)), tx, ty + (bh - 14) / 2, 13.5f, WHITE, true);
        if (simButton({tx + 112, ty, 34, bh}, "-", pointerFree, cn, 17)) setMarkup(L.markup - 0.05f);
        if (simButton({tx + 150, ty, 34, bh}, "+", pointerFree, cn, 17)) setMarkup(L.markup + 0.05f);
        uiText("по товарам — в ПК", tx + 194, ty + (bh - 12) / 2, 12, dim);
    } else uiText(M.rAct || M.rCarry ? "Y — обслужить стол самому" : "Цены блюд: компьютер → «Бизнес»", tx, ty + (bh - 13) / 2, 13, dim);
    ty += bh + 6;
    float bw = (w - 20 - 12) / 3;
    if (simButton({tx, ty, bw, bh}, plat::touch ? "Редактор" : "F · Редактор", pointerFree, cg, 12.5f)) { openEditor(false); return; }
    if (L.state == 1) {
        if (simButton({tx + bw + 6, ty, bw, bh}, plat::touch ? "Выкупить" : "B · Выкупить", pointerFree, cb, 12.5f)) buy(cur);
        if (simButton({tx + 2 * (bw + 6), ty, bw, bh}, plat::touch ? "Съехать" : "X · Съехать", pointerFree, cr, 12.5f)) release(cur);
    } else if (simButton({tx + bw + 6, ty, bw, bh}, plat::touch ? "Продать" : "X · Продать", pointerFree, cr, 12.5f)) release(cur);
}

// ------------------------------------------------------------------ шаг 5.6: окно выдачи киоска
// Торговать можно через любое окно в наружной стене, перед которым на улице свободно. Из нескольких берём то, у которого
// помещается самая длинная очередь (при равенстве - на фасаде со входом). Очередь стоит вдоль стены и не перекрывает дверь.
bool Shop::serveWindow(int li, ServeWin& out) const {
    out = ServeWin();
    if (!isKiosk(li) || lots[li].walls.empty()) return false;
    const Lot& L = lots[li];
    const Premise& pr = city->premises[li];
    LFrame f = frameOf(li);
    auto W = [&](P2 p) { return V2{f.o.x + f.ex.x * p.x + f.ey.x * p.y, f.o.z + f.ex.z * p.x + f.ey.z * p.y}; };
    P2 cen{0, 0}; int nc = 0;
    for (const Wall& w : L.walls) if (w.outer) { cen.x += w.ax + w.bx; cen.y += w.ay + w.by; nc += 2; }
    if (!nc) return false;
    cen.x /= nc; cen.y /= nc;
    float best = -1;
    for (size_t wi = 0; wi < L.walls.size(); wi++) {
        const Wall& w = L.walls[wi];
        float len = w.len();
        if (!w.outer || !w.ext || len < 0.6f) continue;
        P2 t = {(w.bx - w.ax) / len, (w.by - w.ay) / len}, n = {-t.y, t.x};
        P2 mid = {(w.ax + w.bx) * 0.5f, (w.ay + w.by) * 0.5f};
        if ((cen.x - mid.x) * n.x + (cen.y - mid.y) * n.y > 0) { n.x = -n.x; n.y = -n.y; }       // n смотрит на улицу
        for (size_t oi = 0; oi < w.ops.size(); oi++) {
            const Opening& o = w.ops[oi];
            if (o.kind != 1 || o.sill < 0.55f || o.sill > 1.35f || o.w < 0.6f) continue;
            P2 c = {w.ax + t.x * o.pos, w.ay + t.y * o.pos};
            P2 q0 = {c.x + n.x * 0.78f, c.y + n.y * 0.78f};
            V2 w0 = W(q0);
            if (city->blocked(w0.x, w0.z, 0.26f)) continue;
            std::vector<P2> sp[2];
            for (int d = 0; d < 2; d++) {
                float sg = d ? -1.0f : 1.0f;
                sp[d].push_back(q0);
                for (int k = 1; k < 6; k++) {
                    float s = o.pos + sg * 0.72f * k;
                    P2 q = {w.ax + t.x * s + n.x * 0.92f, w.ay + t.y * s + n.y * 0.92f};
                    bool bad = false;
                    for (const Opening& dr : w.ops)
                        if (dr.kind != 1 && std::fabs(s - dr.pos) < dr.w * 0.5f + 0.4f) bad = true;      // перед дверью не стоят
                    V2 ww = W(q);
                    if (bad || city->blocked(ww.x, ww.z, 0.26f)) break;
                    sp[d].push_back(q);
                }
            }
            int d = sp[1].size() > sp[0].size() ? 1 : 0;
            float score = (float)sp[d].size() + ((int)wi == pr.doorEdge ? 0.6f : 0.0f) + o.w * 0.2f;
            if (score <= best) continue;
            best = score;
            out.ok = true; out.wall = (int)wi; out.op = (int)oi;
            out.c = c; out.n = n; out.t = t; out.w = o.w; out.spots = sp[d];
        }
    }
    return out.ok;
}

// ------------------------------------------------------------------ шаг 5.38: ресторан - тарелки на столах, подсказка, отладка
void Shop::restoSubmit() {
    if (!sim || cur < 0 || sim->lot != cur || lots[cur].biz != 1) return;
    for (const SimImpl::RWaiter& w : sim->rws) {                 // официант несёт блюдо к столу
        if (w.task != 3) continue;
        const SimImpl::RParty* P = sim->restoParty(w.party);
        if (!P || P->g.empty()) continue;
        int d = defIndex(DISHES[P->g[0].dish].model);
        int md = d >= 0 ? modelOf(d) : -1;
        if (md >= 0) mdl::dynAdd(md, MatrixTranslate(w.in.pos.x + std::sin(w.in.ang) * 0.34f, FY + 1.10f, w.in.pos.z + std::cos(w.in.ang) * 0.34f));
    }
    for (const SimImpl::RParty& P : sim->rParties) {
        if (P.state != 4) continue;
        for (const SimImpl::RGuest& g : P.g) {
            if (g.seat < 0 || g.seat >= (int)sim->rSeats.size()) continue;
            const SimImpl::RSeat& st = sim->rSeats[g.seat];
            auto put = [&](int dish, P2 q) {
                int d = defIndex(DISHES[dish].model);
                int md = d >= 0 ? modelOf(d) : -1;
                V2 w = toW(q);
                if (md >= 0) mdl::dynAdd(md, MatrixTranslate(w.x, FY + st.topY, w.z));
            };
            put(g.dish, st.plate);
            if (g.drink >= 0) {
                P2 d = {st.look.x - st.p.x, st.look.y - st.p.y};
                float l = std::max(0.01f, std::hypot(d.x, d.y));
                put(g.drink, {st.plate.x - d.y / l * 0.20f + d.x / l * 0.05f, st.plate.y + d.x / l * 0.20f + d.y / l * 0.05f});
            }
        }
    }
}

void Shop::restoHud(int SW, int SH) {
    if (!sim || cur < 0 || sim->lot != cur || lots[cur].biz != 1 || !inside || editor || pc != 0) return;
    const Lot& L = lots[cur];
    int guests = 0, waitOrder = 0, cooking = 0, eat = 0;
    for (const SimImpl::RParty& P : sim->rParties) {
        if (P.state >= 5) continue;
        guests += (int)P.g.size();
        waitOrder += P.state == 1; eat += P.state == 4;
    }
    cooking = (int)sim->rOrders.size();
    const bool cafe = sim->rStoveAt.empty() && sim->rHasBar;
    std::string t = TextFormat("%s %s · гостей %d · ждут заказ: %d · готовится: %d · едят столов: %d", cafe ? "Кафе-бар" : "Ресторан", L.open ? "открыт" : "закрыт", guests, waitOrder, cooking, eat);
    Color c = {225, 232, 240, 255};
    if (L.open && cafe && !(L.staff & (64u | 128u))) {
        t += sim->rPlayerBar ? " · вы за стойкой" : " · за стойкой никого: встаньте за неё";
        if (!sim->rPlayerBar && cooking > 0) c = {255, 205, 130, 255};
    } else if (L.open && !cafe && !(L.staff & 64u)) {
        t += sim->rPlayerCook ? " · вы готовите" : " · шеф-повара нет: встаньте к плите";
        if (!sim->rPlayerCook && cooking > 0) c = {255, 205, 130, 255};
    }
    float w = uiMeasure(t.c_str(), 13, true).x + 22;
    ui::pill({SW / 2.0f - w / 2, 36, w, 24}, {10, 14, 22, 150});
    uiTextC(t.c_str(), SW / 2.0f, 48, 13, c, true);
    const char* a = sim->rAct == 1 ? "принять заказ" : sim->rAct == 2 ? "взять готовые блюда" : sim->rAct == 3 ? "подать блюда" : nullptr;
    if (a) {
        const char* at = plat::touch ? (sim->rAct == 1 ? "Принять заказ" : sim->rAct == 2 ? "Взять готовые блюда" : "Подать блюда") : TextFormat("Y — %s", a);
        const float fs = plat::touch ? 19.0f : 16.0f;
        Vector2 sz = uiMeasure(at, fs, true);
        Rectangle r = {SW / 2.0f - sz.x / 2 - (plat::touch ? 28 : 16), SH * 0.58f, sz.x + (plat::touch ? 56 : 32), plat::touch ? 54.0f : 36.0f};
        DrawRectangleRounded(r, 0.4f, 8, {20, 40, 30, 220});
        uiTextC(at, r.x + r.width / 2, r.y + r.height / 2, fs, {190, 255, 200, 255}, true);
        if (plat::touch && plat::pressedIn(r)) sim->rTrig = true;
    } else if (sim->rCarry) {
        const char* at = "Вы несёте блюда: стол отмечен «Сюда»";
        Vector2 sz = uiMeasure(at, 14, true);
        ui::pill({SW / 2.0f - sz.x / 2 - 14, SH * 0.58f, sz.x + 28, 30}, {20, 26, 34, 200});
        uiTextC(at, SW / 2.0f, SH * 0.58f + 15, 14, {255, 236, 190, 255}, true);
    }
}

void Shop::debugResto(int plan) {
    if (cur < 0) return;
    Lot& L = lots[cur];
    xp = std::max(xp, xpForLevel(plan >= 10 ? 10 : 6));
    L.open = false;
    bool ok = setBiz(cur, 1);
    demoShelfK = plan % 10 <= 0 ? 0.45f : plan % 10 == 1 ? 0.7f : 1.0f;
    int n = ok ? demoResto() : 0;
    demoShelfK = 1.0f;
    L.staff |= 64u | 128u | 32u;
    L.menu = 255u;
    if (plan / 10 == 2) { manager = true; money = std::max(money, 5000000LL); L.staff &= ~(64u | 128u | 32u); L.plan = 2; bool m = mgrFurnish(cur); printf("RESTOMGR ok=%d staff=%u items=%d\n", (int)m, L.staff, (int)L.items.size()); L.staff |= 64u | 128u | 32u; }
    if (plan % 10 >= 3) L.waiters = plan % 10 - 1;
    if (plan / 10 == 4 || plan / 10 == 5) { L.staff &= ~128u; restoAuto = plan / 10 == 4 ? 1 : 2; }  // игрок за официанта
    if (plan / 10 == 3) {                                        // кафе-бар: без плиты и раздачи, без шефа
        for (size_t i = L.items.size(); i-- > 0;) if (defs[L.items[i].def].stove || defs[L.items[i].def].id == "resto_pass") L.items.erase(L.items.begin() + i);
        L.staff &= ~64u;
    }
    rebuild();
    if (!sim) sim = new SimImpl(*this);
    sim->build(); sim->restoBuild();
    int seats = 0;
    for (const SimImpl::RTable& T : sim->rTables) seats += (int)T.seats.size();
    printf("RESTODEMO ok=%d items=%d tables=%d/%d seats=%d stoves=%d level=%d\n", (int)ok, n, (int)sim->rTables.size(), sim->rTablesAll, seats, (int)sim->rStoveAt.size(), level());
}

bool Shop::restoTest() {
    if (!sim || cur < 0) return false;
    const Lot& L = lots[cur];
    int in = 0, st[7] = {0, 0, 0, 0, 0, 0, 0};
    for (const SimImpl::RParty& P : sim->rParties) { in += (int)P.g.size(); st[std::clamp(P.state, 0, 6)]++; }
    bool pass = L.biz == 1 && sim->rServed > 0 && L.checks > 0 && L.revenue > L.cogs && sim->rServed >= sim->rAngry * 3;
    if (restoAuto == 1) pass = pass && sim->rByPlayer >= sim->rServed;
    {   // оценка дня без хозяина (для управляющего) рядом с тем, что дала симуляция
        Lot& Q = lots[cur];
        long long r0 = Q.avgRev, c0 = Q.avgCogs; int n0 = Q.avgChecks;
        mgrEstimate(cur);
        printf("RESTOEST day_checks=%d day_revenue=%lld day_cogs=%lld waiters=%d by_player=%d bar=%d\n", Q.avgChecks, Q.avgRev, Q.avgCogs, (int)sim->rws.size(), sim->rByPlayer, (int)sim->rHasBar);
        Q.avgRev = r0; Q.avgCogs = c0; Q.avgChecks = n0;
    }
    printf("RESTOTEST parties=%d guests_now=%d states=%d/%d/%d/%d/%d/%d served=%d angry=%d guests_total=%d checks=%d revenue=%lld cogs=%lld rating=%.2f xp=%d level=%d %s\n",
           (int)sim->rParties.size(), in, st[0], st[1], st[2], st[3], st[4], st[5], sim->rServed, sim->rAngry, sim->rGuests, L.checks, L.revenue, L.cogs, L.rating, xp, level(), pass ? "PASS" : "FAIL");
    return pass;
}
