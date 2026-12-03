// ShopSim - помещения игрока: аренда / покупка, вход внутрь, интерьер, редактор стен (2D и 3D), сохранение
#pragma once
#include "city.h"
#include "render.h"
#include "worldgen.h"
#include "people.h"
#include <string>
#include <vector>
#include <map>
#include <functional>

struct P2 { float x = 0, y = 0; };      // точка в осях помещения: x вдоль фасада со входом, y вглубь

struct Opening {
    int kind = 0;            // 0 дверь, 1 окно, 2 главный вход (нельзя убрать)
    float pos = 0;           // центр проёма вдоль стены от её начала, м
    float w = 0.9f, sill = 0, h = 2.05f;
    bool serve = false;      // окно выдачи киоска (не хранится: его выбирает serveWindow)
};

struct Wall {
    float ax = 0, ay = 0, bx = 0, by = 0;
    float thick = 0.12f;
    int outer = 0;           // 1 = стена самого здания (нельзя снести)
    int ext = 0;             // 1 = выходит на улицу (фасад)
    int paint = 0;           // шаг 5.5: номер краски (0 - белая штукатурка)
    std::vector<Opening> ops;
    // вычисляемое
    int side = 1;            // с какой стороны оси находится помещение (для наружных стен)
    float e0 = 0, e1 = 0;    // удлинение концов (чтобы углы были закрыты)
    float len() const { return std::hypot(bx - ax, by - ay); }
};

// --- предметы (этап 3)
struct ItemLevel { float y, x0, z0, x1, z1, clear; };     // полка: высота, прямоугольник в осях модели, просвет над ней
struct ItemDef {
    std::string id, name, cat;
    int kind = 0;            // 0 на полу, 1 мелкий (на полу или на полке), 2 на стене, 3 на потолке
    int price = 0, catIdx = 0;
    float w = 1, h = 1, d = 1;   // ширина, высота, глубина, м
    bool solid = false;      // игрок не может пройти сквозь
    std::vector<ItemLevel> lv;
    int model = -2;          // номер модели (-2 = ещё не запрашивали)
    int units = 0;           // товар: сколько штук в упаковке (0 = не товар). Цена упаковки - закупочная
    // шаг 5.3: группа товара (открывается договором с поставщиком), нужное оборудование и что даёт оборудование
    int grp = 0;             // 0 продукты, 1 химия, 2 канцтовары, 3 молочное, 4 мясо и заморозка, 5 электроника
    int need = 0, zone = 0;  // 0 ничего, 1 холод, 2 мороз, 3 витрина с замком
    float tol = 0.55f;       // наценка, которую средний покупатель ещё терпит
    // шаг 5.5: группы 6 выпечка, 7 одежда; зоны 4 хлебная витрина, 5 вешало
    int bake = -1;           // заготовка: какой товар получится в печи (-1 = обычный товар)
    int oven = 0;            // печь: сколько заготовок входит за раз
    bool fresh = false;      // свежая выпечка: к утру списывается
    bool made = false;       // делается в магазине, на рынке не продаётся
    std::string bakeId;
    // шаг 5.6: уличная еда
    int cook = -1;           // станция: номер рецепта блюда, которое на ней готовят
    int ing = -1;            // ингредиент: рецепт * 4 + место в рецепте
    int dish = -1;           // готовое блюдо: номер рецепта
    bool mw = false;         // микроволновка и то, что в ней разогревают
    float heat = 0;          // печь: минут на одну загрузку (0 = как у обычной печи)
    bool prop = false;       // служебная модель (лежит на станции во время готовки)
    int seats = 0; float seatx = 0, seatz = 0.62f, tabley = 0.765f; bool stove = false;     // шаг 5.38: стол с местами для гостей, ресторанная плита
};
struct PlacedItem {
    int def = 0;             // номер в каталоге
    int id = 0;              // свой номер в помещении
    int host = 0;            // номер предмета, на котором стоит (0 = сам по себе)
    float x = 0, y = 0;      // место в осях помещения
    float h = 0;             // высота низа над полом (для потолочных - высота потолка)
    float ang = 0;           // поворот, рад
    int qty = -1;            // товар: сколько штук осталось (-1 = упаковка полная)
};

// коробка с доставкой: стоит на полу помещения, в кузове грузовика или в руках у игрока
struct Crate {
    int def = 0;             // что внутри (номер в каталоге)
    int n = 1;               // сколько осталось: товар - штук, остальное - предметов
    float x = 0, y = 0, ang = 0;     // место на полу в осях помещения
    float h = 0;             // шаг 5.43: высота над полом (коробка на складском стеллаже)
};
struct Order {               // заказ на рынке: оплачен, едет
    int lot = -1;
    float eta = 0;           // секунд до приезда грузовика
    std::vector<Crate> boxes;
};

// шаг 5.6: станция уличной еды. stage - сколько шагов рецепта уже сделано, run - идёт шаг, ready - готовых блюд на тёплой полке
struct Cooker { int item = 0; int ing[3] = {0, 0, 0}; int stage = 0; bool run = false; float prog = 0; int ready = 0; float age = 0; };
// шаг 5.6: окно выдачи киоска. c - середина окна на оси стены, n - наружу, t - вдоль стены; spots - места очереди на улице
struct ServeWin { bool ok = false; int wall = -1, op = -1; P2 c{0, 0}, n{0, -1}, t{1, 0}; float w = 1; std::vector<P2> spots; };
struct OvenJob { int item = 0, def = -1, n = 0; float left = 0; };     // печь (id предмета), что печётся, сколько штук, минут до готовности
struct Lot {
    int state = 0;           // 0 свободно, 1 арендовано, 2 куплено
    unsigned peer = 0; std::string peerName;      // шаг 5.57: помещение занято другим игроком сети - обстановка и фасад приходят от него
    // шаг 5.5: отделка, печи, персонал
    int floorKind = -1;      // пол: -1 как при сдаче, иначе номер из списка полов
    // шаг 5.35: фасад - цвет вывески (0 = как раньше), маркиза (0 нет, 1..4), цвет облицовки (0 = как у дома), украшения (1 цветы, 2 фонари)
    int signStyle = 0, awning = 0, facColor = 0; unsigned deco = 0;
    std::vector<P2> dirt; float dirtAcc = 0;      // шаг 5.36: пятна грязи на полу (в осях помещения) и накопитель до следующего пятна
    int plan = 1;            // шаг 5.36: план обстановки для управляющего: 0 мало стеллажей, 1 средне, 2 много
    float extD = 0;          // шаг 5.35: на сколько метров помещение расширено вглубь дома
    int base = 0;            // плинтус: 0 нет, 1 белый, 2 дуб, 3 тёмный
    std::vector<OvenJob> ovens;
    std::vector<Cooker> cooks;
    int dishWant[2] = {0, 0};            // сколько покупателей сейчас ждут блюдо (считает торговля)
    unsigned staff = 0;      // биты: 1 кассир, 2 работник зала, 4 пекарь
    // шаг 5.43: в каждом магазине - до трёх человек на должность, у каждого свой уровень (0 новичок, 1 опытный, 2 мастер)
    unsigned char crewN[9] = {}, crewQ[9][3] = {};
    float staffT = 0;        // таймер работы персонала, игровые минуты
    bool init = false;
    std::vector<Wall> walls; // сначала наружные (по одной на сторону контура), потом перегородки игрока
    std::string name = "МОЙ МАГАЗИН";
    std::vector<PlacedItem> items;
    std::vector<Crate> crates;           // нераспакованные коробки на полу
    int nextId = 1;
    // торговля (этап 4)
    bool open = false;       // магазин открыт для покупателей
    float doorSnow = 0;      // шаг 5.13: глубина снега перед входом, м (считает main). По сугробам в магазин идут неохотно
    float markup = 0.30f;    // наценка к закупочной цене
    float rating = 0.60f;    // 0..1: довольны ли покупатели (ассортимент, цены, очередь)
    int adFly = 0, adRadio = 0;          // шаг 5.59: реклама - листовки и радио идут по этот день включительно
    int calmTill = 0;                    // шаг 5.59: после вызова полиции воры несколько дней обходят магазин стороной
    float adGot = 0;                     // сколько покупателей привела реклама (за всё время)
    long long revenue = 0, cogs = 0;     // выручка и закупочная стоимость проданного
    int checks = 0, lost = 0;            // чеков пробито; покупателей ушло ни с чем
    long long avgRev = 0, avgCogs = 0; int avgChecks = 0;     // шаг 5.31: средний день магазина (по дням, когда он торговал при игроке) - по нему считает управляющий
    // шаг 5.3: своя наценка на товар (меньше нуля - общая), продажи и отказы "дорого" за сегодня
    std::vector<float> mk;
    std::vector<int> sold, refused;
    long long dayRev = 0, dayCogs = 0;
    int dayChecks = 0;
    // геометрия помещения: строится для каждого помещения города, чтобы магазин был виден с улицы
    std::vector<DynChunk> mesh;
    V2 c{0, 0}; float rad = 0;           // центр и радиус описанного круга (для отбора по расстоянию)
    int biz = 0;                            // шаг 5.38: 0 магазин, 1 ресторан
    unsigned menu = 0x65;                   // какие блюда в меню ресторана
    int menuPr[8] = {0, 0, 0, 0, 0, 0, 0, 0};     // цена блюда: шаги по 10 % от базовой, -2..5
    int waiters = 1;                        // шаг 5.39: сколько официантов (1..3), если официант нанят
    // шаг 5.40: проект. blue - чертёж игрока (что где должно стоять; ничего не куплено). todo - идёт стройка:
    // st 0 - предмет заказан и ещё не привезён, st 1 - привезён (или свой) и ждёт, пока поставят то, на чём он стоит
    struct Todo { PlacedItem it; int st = 0; };
    std::vector<PlacedItem> blue;
    std::vector<Todo> todo;
    int job = 0, jobTotal = 0; bool jobOpen = false; float jobIdle = 0;
};

struct DishInfo { const char* name; const char* model; int cost, price; float time; int lvl; bool drink, bar; };
static const int DISH_N = 8;
extern const DishInfo DISHES[DISH_N];
static const int MAX_LEVEL = 10, STAFF_N = 9;      // шаг 5.43: девятый - грузчик
class Shop {
public:
    City* city = nullptr;
    const std::map<std::string, SignCell>* signCells = nullptr;
    // шаг 5.35: вывеска со своим названием: main.cpp рисует текст в запасную ячейку атласа вывесок и отдаёт её координаты
    std::function<SignCell(int slot, const std::string& text, int style)> signPaint;
    void facadeUpdate(Vector2 m, bool overUI, bool clicked, int SW, int SH);
    // шаг 5.35: расширение магазина вглубь дома (задняя стена отодвигается)
    bool extendInfo(float& step, long long& cost, std::string& why) const;
    void extendShop();
    void applyExtend(int i, float D, bool fixWalls);
    void facadePanel(int SW, int SH);
    bool nameEdit = false;               // идёт ввод названия магазина
    // шаг 5.57: игра по сети. Свои помещения рассылаются другим игрокам текстом (стены, отделка, фасад, предметы, коробки);
    // чужие приходят так же и ставятся в свободные помещения. Торговля, деньги и персонал не передаются.
    bool netNew = false; unsigned netSeed = 0;               // новая игра начата при включённой сети: капитал пополам, стартовое помещение у каждого своё
    std::string netLot(int i) const;
    bool netApply(int i, unsigned owner, const std::string& ownerName, const std::string& text);
    void netDrop(unsigned owner, int only = -1);             // игрок вышел (или освободил помещение only): оно снова свободно
    struct NetKeep { std::vector<Wall> walls; std::vector<PlacedItem> items; std::vector<Crate> crates; std::string name; int floorKind, base, signStyle, awning, facColor, biz, nextId; unsigned deco; };
    std::map<int, NetKeep> netKeep;                          // каким помещение было у нас до того, как его занял другой игрок
    mutable int meshAwning = 0; mutable unsigned meshDeco = 0;
    long long money = 400000;
    std::vector<Lot> lots;
    int cur = -1;                        // "активное" помещение: игрок внутри или рядом (его стены, касса и покупатели работают)
    bool inside = false;                 // игрок стоит внутри помещения cur
    int nearIdx = -1;                    // помещение, у входа в которое стоит игрок (снаружи)
    int startLot = -1;                   // стартовый магазин (арендован с начала игры)
    bool editor = false, view3d = false;
    std::vector<DynChunk> signs;         // вывески помещений игрока
    std::vector<DynChunk> itemFx;        // мягкие тени под предметами
    // шаг 5.19: в сырую погоду покупатели (и сам игрок) оставляют на полу следы, зимой у входа натекает лужа
    struct FloorMark { P2 p, d; float a; bool left; };
    std::vector<FloorMark> floorMarks;
    std::vector<DynChunk> floorFx;
    float floorPuddle = 0, floorT = 0;   // лужа у входа 0..1; время до следующей перестройки сетки
    int floorLot = -1, floorTotal = 0;   // чьё это помещение; сколько следов оставлено всего (автотест)
    bool floorDirty = false;
    float streetMud = 0, streetSlush = 0;   // задаёт игра: насколько на улице мокро (0..1) и сколько снега (0..1)
    void floorMark(P2 p, P2 dir, float a, bool left);
    void rebuildFloorFx(V2 o, V2 ex, V2 ey, P2 door);
    std::vector<ItemDef> defs;           // каталог предметов (assets/items.txt)
    std::vector<std::string> cats;       // разделы каталога
    std::string savePath;

    void init(City* c, const std::map<std::string, SignCell>* cells, const std::string& saveFile, bool newGame, bool starter = true);
    void save() const;
    // вывеска над входом: положение для city.signs
    Sign signFor(int i, const std::string& text) const;

    // --- прогулка
    void walkUpdate(Vector3& player, float& yaw, float dt, bool keys);
    void walkMove(Vector3& player, float nx, float nz);     // шаг пешком: стены города и помещений, вход - через дверной проём
    void track(Vector3 player);                             // какое помещение рядом и внутри ли игрок
    void enter(int i, Vector3& player, float& yaw);         // поставить игрока внутрь у входа (автотесты, выход из редактора)
    void collectDyn(std::vector<const std::vector<DynChunk>*>& out, Vector3 cam) const;   // геометрия помещений рядом с камерой
    int ownedLot() const;                                   // первое помещение игрока (-1 = нет)
    // --- шаг 5.3: игровое время, аренда по дням, уровень магазина, договоры с поставщиками, цены по товарам
    int day = 1;                         // номер дня
    float clockMin = 9 * 60;             // минут от полуночи
    int xp = 0;                          // обслужено покупателей за всю игру
    unsigned groups = 1;                 // какие группы товара открыты (бит на группу)
    long long dayBuy = 0;                // потрачено на закупки сегодня
    struct DayRec { int day = 0; long long rev = 0, cogs = 0, rent = 0, buy = 0; int checks = 0; long long loan = 0, theft = 0; };
    // --- шаг 5.24: кредит в банке. Долг - всё, что осталось выплатить (тело и проценты); платёж списывается в полночь.
    struct LoanOffer { const char* name; long long amount; int days; float rate; int needLevel; bool needHistory; };
    static const LoanOffer LOANS[4];
    struct Loan {
        long long debt = 0, pay = 0, amount = 0;     // осталось выплатить, платёж в день, сколько взяли
        int days = 0, term = 0, miss = 0;            // дней осталось, срок, просрочек подряд
        int repaid = 0, ban = 0;                     // закрыто кредитов без просрочек; сколько дней банк ещё не даёт новый
        bool late = false;                           // по текущему кредиту была просрочка
        long long paidToday = 0;                     // досрочное погашение за сегодня (для итогов дня)
    } loan;
    bool bankOpen = false;               // открыто окно банка
    std::string loanMsg;                 // важное сообщение банка после полуночи
    bool loanCan(int k, std::string& why) const;
    long long loanTotal(int k) const;                       // сколько придётся вернуть по предложению k
    bool loanTake(int k);
    long long loanPayoff() const;                           // сколько стоит закрыть кредит сегодня
    bool loanClose();
    bool bankHours() const { return clockMin >= 9 * 60 && clockMin < 20 * 60; }
    bool bankUi() const { return bankOpen; }
    void bankEsc() { bankOpen = false; }
    void drawBank(int SW, int SH, bool pointerFree, bool atDoor);
    void bankTest(int k, int days, bool broke);             // автотест: взять кредит и прожить несколько дней
    // --- шаг 5.59: реклама магазина (телефон, «Реклама»). Листовки по району: +30 % покупателей на 2 дня; радио: +60 % на 3 дня; вместе - вдвое
    // шаг 5.59: витрина и праздники. deco: 1 цветы, 2 фонари, 4 подсветка витрин, 8 новогоднее оформление, 16 оформление к 8 Марта
    int holiday = 0;                     // какой сейчас праздник по календарю (ставит main): 0 нет, 1 Новый год (15 декабря - 14 января), 2 8 Марта (26 февраля - 9 марта)
    float decoFlow(int lot) const {
        if (lot < 0 || lot >= (int)lots.size()) return 1.0f;
        const unsigned dc = lots[lot].deco; float k = 1.0f;
        if ((dc & 4u) && (clockMin >= 17 * 60 || clockMin < 9 * 60)) k *= 1.12f;        // освещённая витрина вечером и утром
        if ((holiday == 1 && (dc & 8u)) || (holiday == 2 && (dc & 16u))) k *= 1.15f;       // украшенный к празднику магазин
        return k;
    }
    enum { AD_FLY_PRICE = 4000, AD_RADIO_PRICE = 15000, AD_FLY_DAYS = 2, AD_RADIO_DAYS = 3 };
    float adFlow(int lot) const { if (lot < 0 || lot >= (int)lots.size()) return 1.0f; const Lot& l = lots[lot]; return (l.adFly >= day ? 1.30f : 1.0f) * (l.adRadio >= day ? 1.60f : 1.0f); }
    bool adBuy(int lot, int kind) {      // kind: 0 листовки, 1 радио. Повторный заказ продлевает срок
        if (lot < 0 || lot >= (int)lots.size() || lots[lot].state == 0) return false;
        const int price = kind ? AD_RADIO_PRICE : AD_FLY_PRICE;
        if (money < price) return false;
        money -= price; int& end = kind ? lots[lot].adRadio : lots[lot].adFly;
        end = std::max(end, day - 1) + (kind ? AD_RADIO_DAYS : AD_FLY_DAYS);
        return true;
    }
    // --- шаг 5.59: записи камер. Каждый случай с вором попадает в архив; если его путь видела камера, запись можно пересмотреть
    // kind: 0 вынес товар, 1 бросил у рамок, 2 задержал игрок, 3 работник зала, 4 охранник. res: 0 -, 1 отпущен, 2 заплатил штраф, 3 увела полиция, 4 сбежал
    struct CamRec { int id = 0, lot = 0, day = 0; float min = 0; int kind = 0, res = 0; long long worth = 0, fine = 0; unsigned look = 1; int sex = 0;
                    float cx = 0, cy = 0, cang = 0, ch = 2.4f; int seen = 0; std::vector<P2> tr; };
    std::vector<CamRec> camRecs;         // последние 16
    int camRecId = 0;
    int recPlay = -1; float recT = 0; bool recPause = false, recList = false; int recScroll = 0;
    static constexpr float REC_DT = 0.25f;
    // видно ли из точки a точку b: стены закрывают обзор, проёмы (двери, окна) - нет; мебель камере под потолком не мешает
    bool wallSight(int lot, P2 a, P2 b) const {
        if (lot < 0 || lot >= (int)lots.size()) return false;
        for (const Wall& w : lots[lot].walls) {
            const float rx = b.x - a.x, ry = b.y - a.y, sx = w.bx - w.ax, sy = w.by - w.ay, den = rx * sy - ry * sx;
            if (std::fabs(den) < 1e-6f) continue;
            const float t = ((w.ax - a.x) * sy - (w.ay - a.y) * sx) / den, u = ((w.ax - a.x) * ry - (w.ay - a.y) * rx) / den;
            if (t <= 0.02f || t >= 0.995f || u < 0 || u > 1) continue;
            const float s = u * std::hypot(sx, sy);
            bool open = false;
            for (const Opening& o : w.ops) if (std::fabs(s - o.pos) < o.w * 0.5f) open = true;
            if (!open) return false;
        }
        return true;
    }
    const CamRec* recNow() const { return pc == 3 && recPlay >= 0 && recPlay < (int)camRecs.size() && camRecs[recPlay].lot == cur ? &camRecs[recPlay] : nullptr; }
    // задержанный вор, который ждёт решения игрока (номер покупателя; 0 - никого)
    int holdId = 0, holdChoice = 0, holdBy = 0; long long holdWorth = 0, holdFine = 0; bool holdNoFine = false, holdGuard = false; float holdLeft = 0;
    int theftFined = 0, theftPolice = 0; long long fineTotal = 0;
    bool holdForce = false;              // автотест: штраф платят всегда
    int selfSkips = 0;                   // сколько раз на кассе самообслуживания «забыли» пробить товар
    void drawHold(int SW, int SH, bool pointerFree);
    void holdTest(int demo = 0);
    // --- шаг 5.24: кражи. Счёт за сегодня и за всю игру (по закупочной цене унесённого).
    long long dayTheft = 0, theftTotal = 0;
    int dayThefts = 0, dayCaught = 0, theftTried = 0, theftDone = 0, theftCaught = 0;
    float theftK = 1.0f;                 // множитель для автотеста (--theft k)
    std::vector<DayRec> hist;            // итоги прошедших дней (последние 14)
    bool panelOpen = false;              // панель торговли развёрнута (по умолчанию - одна строка)
    int level() const;
    int xpForLevel(int lv) const;
    bool groupOpen(int g) const { return freeBuy || ((groups >> g) & 1u); }
    bool unlockGroup(int g);
    // шаг 5.5
    int groupLevel(int g) const;
    bool sellable(int def) const { return defs[def].units > 0 && defs[def].bake < 0 && defs[def].ing < 0; }
    // шаг 5.6: готовка
    int deviceAimed(Vector3 player, Vector3 dir, int kind) const;   // id предмета под прицелом: kind 0 - печь, 1 - станция готовки
    Cooker* cooker(int lot, int item, bool create);
    bool cookLoad(int item);                                 // ингредиенты из коробки в руках - на станцию
    bool cookPress(int lot, int item, bool quiet);           // начать следующий шаг рецепта
    void cookStep(float dt, Vector3 player);
    void cookAge(float minutes);
    void cookSubmit();                                       // то, что лежит на станциях, - в список моделей кадра
    bool dishCan(int lot, int recipe) const;                 // блюдо есть или его можно приготовить
    bool dishTake(int lot, int recipe);                      // забрать готовое с тёплой полки
    int dishReady(int lot, int recipe) const;
    int dishDef(int recipe) const;
    bool hasStation(int lot, int recipe) const;
    bool cookHint(int item, std::string& l1, std::string& l2, int& tone, const char*& btn) const;
    int debugKiosk(int mode);
    int flowTaken = 0, flowBack = 0;                         // сколько прохожих стали покупателями и сколько вернулись в поток
    bool autoCook = false;                                   // автотест: за игрока готовит программа
    int aimCook = 0;                                         // станция под прицелом
    bool serveWindow(int lot, ServeWin& out) const;          // киоск: через какое окно торгуем
    bool isKiosk(int lot) const { return lot >= 0 && lot < (int)lots.size() && city->premises[lot].type == "kiosk"; }
    int ovenAimed(Vector3 player, Vector3 dir) const;       // id печи, на которую смотрит игрок (0 - нет)
    OvenJob* ovenJob(int lot, int item);
    bool ovenLoad(int item);                                 // заготовки из коробки в руках - в печь
    bool ovenTake(int item);                                 // готовая выпечка - в руки
    void bakeStep(float minutes);
    void staleBread();
    void staffStep(float minutes);
    long long wagesPerDay() const;
    bool hire(int lot, int who);
    // шаг 5.43: найм по заявкам. tier: 0 - дешёвый новичок, 1 - опытный, 2 - дорогой мастер; чем выше оклад, тем быстрее работа
    int crewCount(const Lot& L, int who) const;
    int crewTier(const Lot& L, int who, int i) const;
    int crewWage(int who, int tier) const;
    float crewSpeed(int tier) const;
    float crewSkill(int lot, int who) const;                 // сумма скоростей всех людей на должности (0 - никого)
    void crewFix(Lot& L);
    bool hireTier(int lot, int who, int tier);
    bool crewTiered(int who) const;
    int crewCap(int who) const;
    struct Cleaner { bool on = false, moving = false; int st = 0, lot = -1; P2 p{0, 0}, face{0, 1}, tgt{0, 0}; std::vector<P2> path; size_t pi = 0; float t = 0, wait = 0; } cl;
    int cleanedByWalk = 0, cleanFar = 0;
    bool fireOne(int lot, int who, int idx);
    int staffPick = -1;                                      // должность, по которой открыты заявки
    // грузчики и полки: путь в обход стен, место у полки, выкладка привезённого на свободные места
    bool navPath(int lot, P2 from, P2 to, std::vector<P2>& out);
    bool shelfSpot(int lot, int def, P2 near, P2& stand);
    int shelveNew(int lot, int def, int& n);
    long long restockPlanFor(int lot, std::vector<std::pair<int, int>>* lines, bool* soldOut) const;
    bool orderFor(int lot, bool quiet);
    bool rackSpot(int lot, Crate& c) const;                  // свободное место на складском стеллаже
    bool handBox(Vector3& pos, V2& dir, int& def) const;     // коробка в руках работника зала
    float mgrNoMoneyT = 0;
    int planNav = 0, planStraight = 0;                       // сколько ходок грузчики прошли по карте проходов и сколько - по прямой
    // --- шаг 5.31: управляющий сетью. Доступен, когда есть два своих магазина, в каждом из которых пробито не меньше 100 чеков.
    // Сам заказывает товар и принимает грузовик, держит на местах кассира и работника зала, а магазины, где игрока нет,
    // торгуют без него: за день приносят 85 % своего обычного дня.
    static constexpr long long MGR_PRICE = 120000, MGR_WAGE = 6000;
    static constexpr int MGR_CHECKS = 100;
    bool manager = false;
    float mgrT = 0;
    int mgrLots() const;                 // сколько своих магазинов уже обслужили 100 покупателей
    bool managerReady() const { return mgrLots() >= 2; }
    // шаг 5.36: управляющий обставляет магазин по плану (покупает оборудование и товар, нанимает людей); уборка
    bool mgrFurnish(int lot);
    // шаг 5.38: ресторан
    bool setBiz(int lot, int biz);
    int demoResto();
    int dishPrice(const Lot& L, int k) const;
    void restoSubmit();
    void restoHud(int SW, int SH);
    bool lotHas(int lot, const char* id) const;
    bool setWaiters(int lot, int n);
    void debugResto(int plan);
    bool restoTest();
    int restoAuto = 0;              // автотест: игрок сам принимает заказы и подаёт блюда

    void mgrEstimate(int lot);
    // --- шаг 5.40: проект магазина. Игрок рисует чертёж в приложении «Проект» (ничего не покупая), управляющий или
    // бригада заказывают недостающее, грузовики привозят, грузчики расставляют по чертежу.
    bool planMode = false;                   // редактор открыт как чертёж: lots[cur].items - проект, настоящее лежит в planKeep
    std::vector<PlacedItem> planKeep; int planKeepNext = 1;
    struct PlanSum { int items = 0, newEquip = 0, newPacks = 0, sell = 0, keep = 0, boxes = 0, trucks = 0; long long buy = 0, fee = 0, refund = 0, total = 0; };
    PlanSum planSummary(int lot) const;
    bool planOpen();
    void planClose();
    bool planBuild(int lot);
    void planStep(float dt);
    void planDeliver(int lot, const Crate& c, const P2* at = nullptr);
    bool planPlace(int lot);
    void planCollect(std::vector<ppl::Inst>& out) const;
    void planSubmit();
    void drawPlanApp(int SW, int SH);
    void planPreview(Rectangle r, int lot) const;
    bool planTest(int mode);
    bool loadTest(float seconds, Vector3 player);            // шаг 5.43: грузчики, уборщик и управляющий в магазине, где стоит игрок
    void planCopyCurrent(int lot);
    void planClear(int lot);
    bool catalogMode() const { return freeBuy || planMode; }
    int feePct() const { return manager ? 8 : 15; }
    struct Loader { float spd = 1; int lot = -1, phase = 0, seg = 0; float s = 0, wait = 0; V2 pos{0, 0}, dir{0, 1}; Crate box; bool has = false, in2 = false; ppl::Inst in; std::vector<V2> path; int inFrom = 99; };
    std::vector<Loader> loaders;
    float planT = 0; int planPlaced = 0;
    float demoShelfK = 1.0f;
    static constexpr int DIRT_MAX = 30;
    float dirtK(int lot) const { return lot >= 0 && lot < (int)lots.size() ? std::min(1.0f, lots[lot].dirt.size() / (float)DIRT_MAX) : 0.0f; }
    void dirtAdd(int lot, float a);
    void dirtAway(int lot, int n);
    void cleanUpdate(float dt, Vector3 player, bool keys);
    void cleanDraw(int SW, int SH);
    int cleanNear = -1; float cleanerT = 0; bool dirtWarned = false, cleanTap = false;
    void drawPriceTags(const Matrix& vp, Vector3 cam, int SW, int SH);       // шаг 5.43: настоящие цены на полках
    int dropEmptyUnder(int lot, const PlacedItem& it);                        // шаг 5.43: убрать распроданные упаковки под новым товаром
    bool hireManager();
    void managerStep(float dt);
    bool ensureComputer(int lot);        // в каждом своём помещении стоит стол с компьютером (ставится при аренде и покупке)
    bool debugManager();                 // автотест: условие найма, найм, день магазина без игрока, компьютер в новом помещении
    int fillPacks(int lot, int def, int& n);                 // разложить n штук по начатым упаковкам, вернуть сколько ушло
    void finishUpdate(Vector2 m, bool overUI, bool clicked, int SW, int SH);
    void finishPanel(int SW, int SH);
    void drawStaff(float x, float y, float w, float h);
    bool staffUi(float x, float y, float w, float h);
    mutable int meshBase = 0;                                // плинтус помещения, которое сейчас строится
    int aimOven = 0;                                         // печь под прицелом
    int paintSel = 1, finTool = 0;                           // выбранная краска; 0 красим стену, которую нажали
    bool debugFinish(int floor, int base, int paint);
    int demoDept(int mode);
    void debugBake();
    void finishMode() { emode = 2; }
    void facadeMode() { emode = 3; }
    void debugFacade(int sign, int awn, int col, int deco) { if (cur < 0) return; Lot& l = lots[cur]; l.signStyle = sign; l.awning = awn; l.facColor = col; l.deco = (unsigned)deco & 31u; if (sign > 0) l.name = "ТЁПЛЫЙ ХЛЕБ"; rebuild(); rebuildSigns(); }
    void debugMgr(int plan) { if (cur < 0) return; manager = true; long long m0 = money; money = 50000000; lots[cur].plan = plan < 0 ? 0 : plan > 2 ? 2 : plan; bool ok = mgrFurnish(cur); printf("MGRFIT ok=%d items=%d cost=%lld staff=%u\n", (int)ok, (int)lots[cur].items.size(), 50000000 - money, lots[cur].staff); money = m0; }
    void debugDirt(int n) { if (cur < 0) return; for (int q = 0; q < n * 4 && (int)lots[cur].dirt.size() < n; q++) dirtAdd(cur, 1.0f); floorLot = cur; floorDirty = true; printf("DIRT spots=%d k=%.2f\n", (int)lots[cur].dirt.size(), dirtK(cur)); }
    void debugExtend(int n) { for (int q = 0; q < n; q++) { float st; long long c; std::string why; bool ok = extendInfo(st, c, why); printf("EXTEND %d ok=%d step=%.1f cost=%lld %s\n", q, (int)ok, st, c, why.c_str()); if (!ok) break; money += c; extendShop(); printf("EXTEND area=%.1f rent=%d\n", city->premises[cur].area, city->premises[cur].rent); } }
    void marketCat(int c) { mktCat = c; mktScroll = 0; }
    float markupOf(int lot, int def) const;
    void setItemMarkup(int def, float m);                   // m < 0 - вернуть общую наценку
    void noteSale(int lot, int def, int n, bool refusedPrice);
    void timeUpdate(float dt);                              // идёт время; в полночь - итоги дня и аренда
    void skipNight();                                       // закончить день: сразу утро
    float trafficNow() const;                               // сколько людей на улице в этот час (0 ночью)
    bool nightNow() const { return clockMin < 7 * 60 || clockMin >= 22 * 60; }
    std::string clockText() const;
    long long rentPerDay() const;
    // шаг 5.8: сложность (0 лёгкая, 1 обычная, 2 сложная), время года в начале игры, влияние погоды на поток людей
    int difficulty = 1, wantDifficulty = 1, wantSeason = 0;
    float weatherK = 1.0f;
    // шаг 5.9: зоны спроса. Считаются один раз по карте: сколько людей живёт вокруг помещения и сколько рядом
    // конкурентов по каждой группе товара. Игроку эти числа нигде не показываются - район надо изучать самому.
    enum { ZG = 9 };                    // 0..7 группы товара, 8 - горячая еда
    struct Zone { float flow = 1.0f, pop = 0; float comp[ZG] = {0}; };
    std::vector<Zone> zones;
    void buildZones();
    float zoneFlow(int lot) const { return lot >= 0 && lot < (int)zones.size() ? zones[lot].flow : 1.0f; }
    float zoneShare(int lot, int grp) const;    // доля покупателей, которая достаётся нам, а не соседям
    float zoneTol(int lot, int grp) const;      // терпимость к наценке: где купить больше негде - выше
    float diffTol() const { return difficulty == 0 ? 1.15f : difficulty == 2 ? 0.88f : 1.0f; }       // терпимость к наценке
    // шаг 5.35: начало игры - семь полных игровых дней без аренды, покупателей сначала мало, к восьмому дню поток полный
    static constexpr int GRACE_DAYS = 7;
    float startFlow() const { return day > GRACE_DAYS ? 1.0f : 0.40f + 0.60f * (float)(day - 1) / (float)GRACE_DAYS; }
    // шаг 5.36: часы пик - утром перед работой и вечером после неё покупателей больше, днём в будни затишье
    float rushFlow() const { float h = clockMin / 60.0f; auto bump = [&](float c, float w) { float d = (h - c) / w; return std::exp(-d * d); }; return 0.82f + 0.30f * bump(8.3f, 1.2f) + 0.55f * bump(18.3f, 1.6f) + 0.12f * bump(13.0f, 1.0f); }
    float diffFlow() const { return difficulty == 0 ? 1.18f : difficulty == 2 ? 0.88f : 1.0f; }      // поток покупателей
    float diffRent() const { return difficulty == 0 ? 0.8f : difficulty == 2 ? 1.25f : 1.0f; }       // аренда
    static long long startMoney(int d) { return d == 0 ? 650000 : d == 2 ? 260000 : 400000; }
    int timePreset() const;                                 // 0 день, 1 вечер, 2 ночь - для освещения
    bool uiHit(Vector2 p) const;                            // точка на панели интерфейса (не крутить камеру, не захватывать мышь)
    mutable std::vector<Rectangle> uiRects;                 // что нарисовано в этом кадре
    void uiBegin() { uiRects.clear(); finishTick(); }
    // шаг 5.35: примерка отделки (пол, плинтус, краска) до покупки
    long long finishCost() const;
    void finishRevert();
    void finishTick();
    void drawShopChip(int SW, int SH, bool pointerFree, float top);
    // шаг 5.16: ручная касса (кассира нет, игрок в магазине)
    bool autoTill = false;               // автотесты и настройка: покупатели рассчитываются сами, как раньше
    bool tillUi() const;
    bool tillEsc();
    void drawTill(int SW, int SH, bool pointerFree);
    // шаг 5.22: игрок встаёт за кассу (E у кассы): взгляд закреплён, товар пробивается по одному
    int tillNear(Vector3 player) const;
    bool tillSit(Vector3 player);
    bool tillPose(Vector3& player, float& yaw, float& pitch);
    float tillSide(int reg) const;       // шаг 5.35: с какой стороны кассы лежит непробитый товар
    void tillSubmit();                   // товар покупателя на ленте кассового бокса - в список моделей кадра
    Matrix tillView = MatrixIdentity(), tillProj = MatrixIdentity();
    Vector3 tillPlayer{0, 0, 0};
    void tillDebug(int n);               // автотест: n раз нажать главную кнопку
    bool tillBot = false; int tillStop = -1;     // автотест: «игрок» сам обслуживает; остановиться, когда касса дошла до этапа tillStop
    Vector3 tillSpot{0, 0, 0};
    void drawEcon(int SW, int SH);                          // экраны компьютера: цены, поставщики, отчёт
    int econScroll = 0;

    // --- компьютер управляющего (стоит в подсобке): через него перестраивают магазин, смотрят камеры, торгуют
    int pc = 0;                          // 0 выключен, 1 рабочий стол, 2 цены и торговля, 3 камеры, 4 рынок, 5 поставщики, 6 отчёт
    bool nearPc = false;                 // игрок стоит у компьютера
    void pcUpdate();
    void drawPc(int SW, int SH);
    bool cctvView(Vector3& eye, Vector3& at) const;
    // --- рынок и доставка (шаг 5.2): заказ на компьютере, грузовик, коробки, расстановка из коробки от первого лица
    bool freeBuy = false;                // для автотестов: каталог редактора продаёт сразу, без доставки
    std::vector<Order> orders;
    int pushOrderSplit(const Order& o);      // шаг 5.36: делит большой заказ на несколько грузовиков
    struct CarryIn { bool keys = false, click = false, rclick = false; float wheel = 0; };
    void deliveryUpdate(float dt, Vector3 player, float yaw, float pitch, const CarryIn& in);   // грузовик едет всегда; коробки - когда игрок ходит
    void drawDelivery(int SW, int SH, bool walking);        // прицел, подсказки, кнопки для пальца
    bool deliveryUi(Vector2 p, int SW, int SH) const;       // точка на кнопке доставки (палец не должен крутить камеру)
    bool holdingBox() const { return holding; }
    bool holdingGoods() const { return holding && defs[hold.def].units > 0; }
    bool truckBlocks(float x, float z, float rad) const;    // стоящий грузовик - препятствие
    bool orderNow(const std::string& spec, float eta);      // "id:штук,id:штук" - заказ без денег (автотесты, снимки)
    bool debugHold(const std::string& id, bool open);       // взять в руки коробку с предметом (автотесты, снимки)
    std::string deliveryInfo() const;                       // сводка для автотестов
    bool debugAtTruck(Vector3& player, float& yaw) const;   // автотесты: встать за кузовом лицом к нему
    bool truckSpot(float& x, float& z) const { x = truck.pos.x; z = truck.pos.z; return truck.state != 0; }   // для уличного движения
    int truckState() const { return truck.state; }
    // шаг 5.54: фургон доставки в пути (едет к магазину или уезжает): место и направление - для следов на снегу
    bool truckMoving(V2& p, V2& h) const { if (truck.state != 1 && truck.state != 3) return false; p = truck.pos; h = {truck.hx, truck.hz}; return true; }
    int simTest = 0;                     // автотесты: см. simRun
    int simLot() const;                  // какой магазин сейчас считается "вживую" (покупатели, работник зала)          // 0 нет, 1 едет, 2 стоит у входа, 3 уезжает
    int debugTruck(int what);
    void debugTruckPlan();                                  // автотесты: печатает место стоянки грузовика у каждого помещения                               // автотесты: 1 - взять коробку из кузова и поставить в магазин, 2 - распаковать всё, что получится
    long long restockPlan(std::vector<std::pair<int, int>>* lines = nullptr) const;   // чего не хватает на полках: (товар, упаковок); возвращает цену
    int wantStart = -1;                  // автотесты: какое помещение сделать стартовым (-1 = выбрать самому)
    int makeStarter();                   // новая игра: арендованный магазин из трёх комнат; возвращает число предметов
    void teleportTo(int i, Vector3& player, float& yaw) const;
    void drawCard(int SW, int SH, bool pointerFree, Vector3& player, float& yaw);
    void drawToast(int SW, int SH, float dt);
    void notify(const std::string& s, float t = 3.5f) { toast = s; toastT = t; }      // сообщение игроку (всплывающая строка)
    bool rent(int i);
    bool buy(int i);
    bool release(int i);

    // --- редактор
    void openEditor(bool as3d);
    void closeEditor(Vector3& player, float& yaw);
    ViewParams editorView(float aspect);
    void editorUpdate(float dt, int SW, int SH, Vector3& player, float& yaw);
    void editorDraw(int SW, int SH);
    void demoLayout();                   // для автотестов: поставить несколько перегородок
    // --- предметы
    void loadCatalog(const std::string& file);
    void submitItems(Vector3 cam);       // каждый кадр: передать копии моделей на отрисовку
    void itemsMode(int cat, const std::string& pickId);   // открыть в редакторе вкладку "Предметы"
    bool demoGate = false;               // шаг 5.24: demoItems ставит антикражные рамки у двери
    int demoTill = 0;                    // шаг 5.22: какие кассы ставит demoItems (0 прилавок, 1 бокс с лентой, 2 + самообслуживание)
    int accessTest(bool verbose);        // шаг 5.22: во все ли помещения можно войти и нормально ли стоят павильоны
    int demoItems();                     // для автотестов и снимков: обставить помещение; возвращает число предметов
    int checkItems() const;              // сколько предметов стоит с нарушением правил (должно быть 0)
    bool inCurLot(float x, float z) const { return cur >= 0 && lotDist(cur, x, z) < 0.02f; }      // шаг 5.56: точка внутри помещения, где игрок
    void localSpot(float lx, float ly, Vector3& player) const { V2 w = toW({lx, ly}); player.x = w.x; player.z = w.z; }
    // --- покупатели (этап 4): работают, пока игрок внутри своего открытого магазина
    void simUpdate(float dt, Vector3 player, bool keys);
    void simCollect(std::vector<ppl::Inst>& out) const;            // люди для отрисовки в этом кадре
    void simOverlay(const Matrix& viewProj, Vector3 cam, int SW, int SH);   // реплики и суммы над головами

    bool setOpen(bool on);
    void restock();                      // докупить весь проданный товар
    void setMarkup(float m);
    const std::string& toastText() const { return toast; }
    std::string simInfo();               // сводка для автотестов
    int simRun(float seconds, Vector3 player);     // для автотестов: прокрутить торговлю вперёд; возвращает число чеков
    void simClear();                     // убрать покупателей (товар из корзин возвращается на полки)
    int qtyOf(const PlacedItem& it) const { int u = defs[it.def].units; return u <= 0 ? 0 : (it.qty < 0 ? u : std::min(it.qty, u)); }
    ~Shop();

private:
    friend struct SimImpl;
    struct SimImpl* sim = nullptr;
    int camSel = 0;                      // какая камера на экране
    int layoutStamp = 0;                 // растёт при любой перестановке: покупателям нужна новая карта проходов
    struct LFrame { V2 o, ex, ey; };
    struct Collider { P2 a, d, n; float rc, half, s0, s1; };
    struct Snapshot { std::vector<Wall> walls; std::vector<PlacedItem> items; int nextId; long long money; std::vector<Crate> crates; };
    struct Obb { P2 c, u; float hu, hv, y0, y1; };          // габарит предмета: центр, ось, полуразмеры, низ и верх
    struct Ghost { bool on = false, ok = false; PlacedItem it; std::string why; int level = -1, levels = 0; bool onWall = false; };
    struct IBtn { Rectangle r; int id; std::string label; };
    LFrame fr{};
    std::vector<P2> lp;                  // контур текущего помещения в его осях
    std::vector<Collider> cols;
    std::vector<Snapshot> undo;
    std::string toast; float toastT = 0;
    float confirmT = 0;
    // редактор
    int tool = 0;                        // 0 стена, 1 дверь, 2 окно, 3 снос
    bool dragging = false, panning = false;
    P2 dragA, dragB, cursor;
    bool cursorOk = false;
    float doorW = 0.9f, winW = 1.6f;
    float camX = 0, camY = 0, zoom = 6, orbYaw = 0.6f, orbPitch = 0.75f, orbDist = 14;
    Matrix edVP{}, edInv{};
    int edSW = 1, edSH = 1;
    int hWall = -1, hOp = -1; float hPos = 0; bool hOk = false; std::string hWhy;
    std::string dragWhy; bool dragOk = false;

    // редактор: предметы
    int emode = 0;                       // вкладка: 0 стены, 1 предметы, 2 отделка, 3 фасад
    float hand = 1;                      // ориентация осей помещения (чтобы модели не оказались зеркальными)
    int catSel = 0, listScroll = 0;
    int pick = -1;                       // предмет из каталога, который сейчас ставим
    int selId = 0, hoverId = 0;          // выбранный / под курсором
    bool idrag = false, ipress = false, pressWasSel = false, rmbClick = false;
    Vector2 pressAt{0, 0}, rmbAt{0, 0};
    P2 grabOff;
    float gAng = 0; int snapQ = 0;       // поворот "призрака": свободный и четвертями у стены
    int levelSel = 2; float wallDh = 0;  // номер полки (на плане), поправка высоты на стене
    Ghost ghost;
    std::vector<Obb> itemCols;
    // доставка
    struct TBox { Crate c; int col = 0, lvl = 0; float y = 0; };
    struct Truck {
        int state = 0;                   // 0 нет, 1 едет к магазину, 2 стоит, 3 уезжает
        int lot = -1;
        std::vector<TBox> load;
        std::vector<V2> path, pathOut;
        float s = 0, len = 0, wait = 0, speed = 0, revLen = 0;      // revLen - сколько метров пути отъезда проходится задним ходом
        V2 pos{0, 0}; float hx = 0, hz = 1;      // место и направление (единичный вектор)
    } truck;
    bool holding = false, boxOpen = false;
    Crate hold;
    int aimKind = 0, aimIdx = -1;        // на что смотрит игрок: 1 коробка в кузове, 2 коробка на полу
    bool fpRay = false; Vector3 fpO{0, 0, 0}, fpD{0, 0, 1};     // луч взгляда в осях помещения (расстановка от первого лица)
    std::vector<int> cart;               // корзина рынка: штук по каждому предмету каталога
    int supplier = 0, mktCat = 0, mktScroll = 0;
    int shipLot = -1;                    // куда везти заказ с рынка (-1 - в помещение, где стоит компьютер)
    int shipTarget() const { return cur; }      // шаг 5.31: заказ едет в тот магазин, с чьего компьютера он сделан
    int boxModel = -2, truckModel = -2;
    Vector3 lastPlayer{0, 0, 0}; float lastYaw = 0, lastPitch = 0;
    float crateScale(int def) const;
    Matrix crateMatrix(const Crate& c, float s) const;      // коробка на полу текущих осей
    Matrix truckMatrix() const;
    Vector3 truckBoxPos(const TBox& b) const;
    bool planTruck(int lot);
    void truckStep(float dt);
    void loadTruck(const std::vector<Crate>& boxes);
    std::vector<Crate> boxesFor(int def, int count) const;
    bool freeSpot(P2 want, P2& out) const;                  // свободное место на полу для коробки
    int cratesOf(int def) const;                            // сколько предметов этого вида лежит в коробках помещения
    bool takeFromCrates(int def, int& qty);
    std::vector<int> editorList() const;                    // что показывает список редактора: каталог (автотесты) или содержимое коробок
    bool fpGhost(Vector3 player, float yaw, float pitch);   // силуэт предмета из открытой коробки
    void placeFromBox();
    void spreadGoods();                                     // разложить товар из коробки по начатым упаковкам на полках
    void dropBox(Vector3 player, float yaw);
    void submitDelivery(Vector3 cam);
    void pcMarketUpdate(int SW, int SH);
    void drawMarket(int SW, int SH);
    bool placeCart();
    void quickOrder();           // предметы, сквозь которые нельзя пройти

    int findItem(int id) const;
    int defIndex(const std::string& id) const;
    int modelOf(int def);
    Obb obbOf(const PlacedItem& it) const;
    Matrix itemMatrix(const PlacedItem& it) const;
    bool validItem(const PlacedItem& it, std::string& why) const;
    int wallBehind(const PlacedItem& it, float* sOut = nullptr) const;
    bool poseAtWall(int wi, float s, float sideSign, float depth, PlacedItem& it) const;
    PlacedItem carried(const PlacedItem& child, const PlacedItem& from, const PlacedItem& to) const;
    bool mouseRay(Vector2 m, Vector3& o, Vector3& d) const;
    void computeGhost(int def, int moveId, Vector2 m, bool free);
    int pickItem(Vector2 m) const;
    void placeNew();
    void commitMove();
    bool applyPose(int id, const PlacedItem& np, bool quiet);
    void sellItem(int id, float rate, bool quiet);
    long long resale(int def) const;
    void rotateSel(float da);
    void stepLevel(int dir);
    void rebuildItemFx();
    int firstBadItem(std::string* why = nullptr) const;
    std::vector<IBtn> itemButtons(int SW, int SH) const;
    void itemsUpdate(Vector2 m, bool overUI, bool free, int SW, int SH);
    void itemsOverlay(int SW, int SH);
    void itemsPanel(int SW, int SH);
    void drawBox(const Obb& b, float th, Color col) const;

    LFrame frameOf(int i) const;
    V2 toW(P2 p) const { return {fr.o.x + fr.ex.x * p.x + fr.ey.x * p.y, fr.o.z + fr.ex.z * p.x + fr.ey.z * p.y}; }
    P2 toL(float wx, float wz) const { float dx = wx - fr.o.x, dz = wz - fr.o.z; return {dx * fr.ex.x + dz * fr.ex.z, dx * fr.ey.x + dz * fr.ey.z}; }
    void setCurrent(int i);
    void setFrame(int i);                // только оси (для отрисовки предметов чужого помещения)
    void buildMesh(int i);               // геометрия помещения i (оси должны быть уже его)
    void buildCols();                    // стены активного помещения как препятствия
    bool doorZone(P2 p) const;           // точка в наружном дверном проёме активного помещения
    float lotDist(int i, float x, float z) const;   // расстояние до контура помещения (0 = внутри)
    int skinMat = 0; Color skinTint{255, 255, 255, 255}; float skinUv = 2.0f;      // наружная отделка стен помещения
    void initLot(int i);
    void outerWalls(int i, std::vector<Wall>& out, bool defaults) const;
    void prepareWalls(std::vector<Wall>& walls) const;
    void rebuild();
    void rebuildSigns();
    void meshWall(MeshBuilder& mb, const Wall& w, float H) const;
    bool collide(P2 p, float rad) const;
    bool insidePoly(P2 p, float tol) const;
    void say(const std::string& s, float t = 3.5f) { toast = s; toastT = t; }
    void pushUndo();
    void doUndo();
    P2 snap(P2 p, bool grid) const;
    bool mouseFloor(Vector2 m, P2& out) const;
    Vector2 project(P2 p, float y) const;
    bool validateWall(P2 a, P2 b, std::string& why) const;
    void hoverOpening(P2 c);
    bool placeOpening();
    void removeHover();
    int nearestWall(P2 c, float maxd, float& pos, float& dist) const;
};
