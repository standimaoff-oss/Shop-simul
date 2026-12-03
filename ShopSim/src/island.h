// ShopSim, шаг 5.28: туристические острова Исла-Дорада (большой) и Исла-Перла (малый, за мостом).
// Острова лежат далеко в стороне от города (центр большого - IX, IZ), попасть туда можно только самолётом из аэропорта.
// Здесь: форма берега и дна, волны (одна и та же формула в шейдере воды и в расчёте качки лодок),
// проходимость, расстановка всего, что стоит на островах, и «жизнь»: туристы, лодки на волнах, покупка вилл, перелёты.
// Местные оси: u - на восток, v - на юг (мир: x = IX + u, z = IZ + v). Сетку строит island.inc.
#pragma once
#include "cabin.h"
#include "city.h"
#include "people.h"
#include <string>
#include <vector>

class Shop;

namespace isl {

const float IX = 6400.0f, IZ = 0.0f;
const float SEA = -0.5f;                    // уровень спокойной воды (земля острова - 0)
const float DECK = 0.10f;                   // настил моста и причала
const float FLOOR = 0.05f;                  // пол в виллах
const float C2U = 468.0f, C2V = 64.0f;      // центр малого острова
const float RW_V = -70.0f, RW_U0 = -240.0f, RW_U1 = 200.0f, RW_HW = 10.0f;      // взлётная полоса
const float AP_U0 = -34.0f, AP_U1 = 38.0f, AP_V0 = -60.0f, AP_V1 = -36.0f;      // перрон
const float TERM_U = 2.0f, TERM_V = -29.5f, TERM_HU = 18.0f, TERM_HV = 6.5f;     // аэровокзал (шаг 5.29: здание со стеклянными стенами)
const float TERM_H = 5.0f;                  // потолок аэровокзала
const float PASEO_U = 2.0f, PLAZA_V = 40.0f, PLAZA_R = 15.0f;                    // главная улица и площадь с фонтаном
const float SWIM = -40.0f;                  // дальше этой отметки берега (shore) не заплыть
const float VILLA_H = 2.9f;                 // потолок виллы
const int NVILLA = 5, NSHOP = 3, NWAVE = 5;
const long long TICKET = 18500;
// шаг 5.29: отель. Оси здания: f - от аллеи к морю, r - вдоль фасада. Этажи 2-6 жилые: коридор по оси, номера по обе стороны.
const int HT_FLOORS = 5, HT_ROW = 10, HT_ROOMS = 19;        // жилых этажей; номеров в ряду со стороны моря; номеров на этаже
const float HT_G = 4.0f, HT_FL = 3.2f;                      // высота первого этажа и жилого
const float HT_SLOT = 6.0f, HT_COR = 1.1f, HT_IN = 7.7f, HT_BALC = 9.3f;    // ширина номера, полуширина коридора, внутр. грань наружной стены, край балкона
const int HT_LIFT_SLOT = 6;                                 // со стороны аллеи в этом пролёте вместо номера лифт
const float HT_LIFT_R = 10.0f;                              // лифт: середина двери вдоль фасада
const float HT_CLEAR = 2.9f;                                // потолок жилого этажа над полом

struct Wave { float dx, dz, len, amp; };
extern const Wave WAVES[NWAVE];

struct Villa { float u, v, ang, hw, hd; long long price; const char* name; };   // ang - куда смотрит терраса (к морю)
struct ShopDef {
    float u0, v0, u1, v1; int door;         // door: сторона входа 0 восток, 1 запад
    float ceil; const char* type; const char* title; const char* addr; int rent; long long price; int traffic; float flow;
};
extern const ShopDef SHOPS[NSHOP];
struct Path { std::vector<V2> pts; float w; int kind; };       // kind 0 - плитка на земле, 1 - деревянный настил (мост, причал)
struct Palm { float u, v, h, lean, dir; unsigned seed; };
struct Box { float u, v, fx, fz, hf, hr; int door; };          // door >= 0: заслон двери непроданной виллы
struct Circle { float u, v, r; };
struct Lounger { float u, v, ang; int para; };                 // para: 0-2 - цвет зонта над парой лежаков, -1 - зонта нет
struct Floater { float u, v, ang; int kind; };                 // 0 лодка, 1 яхта, 2 буй
struct Furn { float f0, r0, f1, r1, h; int kind; };            // мебель виллы в осях дома: 0 кровать, 1 диван, 2 стол, 3 кухня, 4 шкаф
// шаг 5.29: декоративные дома (front - куда смотрит фасад), прокатный транспорт, подписи для карты
enum { BK_TOWN, BK_CHURCH, BK_MARKET, BK_REST, BK_OFFICE, BK_APART, BK_BUNGALOW, BK_TOWER, BK_HANGAR, BK_GARAGE, BK_HOUSE, BK_BOATHOUSE, BK_PITCH, BK_GARDEN };      // шаг 5.58: BK_BOATHOUSE - морской прокат у причала
struct Bld { float u, v, ang, hw, hd; int floors, kind, tint, sign; };      // hw - половина фасада, hd - половина глубины
enum { VK_CART, VK_SCOOTER, VK_BOAT, VK_YACHT, VK_SUB };       // шаг 5.58: подводная лодка
struct Veh { float u, v, ang; int kind; };                      // ang - курс (нос модели +z)
struct Place { float u, v; const char* name; };
// мебель: гостиничный номер (lf - от стены коридора к окну, lr - от начала пролёта), первый этаж отеля (оси здания), аэровокзал (от середины)
// номер: 0 кровать, 1 тумбочка, 2 стол, 3 шкаф, 4 кресло, 5 санузел, 6 телевизор, 7 стул
// первый этаж: 10 стойка, 11 диван, 12 столик, 13 обеденный стол со стульями, 14 бар, 15 буфет, 16 кадка
// вокзал: 20 стойка кассы, 21 стена за кассой, 22 лента багажа, 23 ряд кресел, 24 прилавок кафе, 25 столик кафе
extern const Furn HROOM[]; extern const int NHROOM;
extern const Furn HGROUND[]; extern const int NHGROUND;
extern const Furn TERMF[]; extern const int NTERMF;
extern const Furn FURN[];
extern const int NFURN;

struct Layout {
    std::vector<Villa> villas;
    std::vector<Path> paths;
    std::vector<Palm> palms;
    bool palmModels = true;                     // шаг 5.33: пальмы - модели palm_a..d, а не часть сетки острова
    std::vector<Box> boxes;
    std::vector<Circle> circles;
    std::vector<Lounger> loungers;
    std::vector<Floater> floaters;
    std::vector<V2> lamps;
    std::vector<Bld> blds;
    std::vector<Veh> vehs;                      // где стоит прокатный транспорт, пока его не взяли
    std::vector<Place> places;
    V2 subSign{0, 0}; float subSignAng = 0;     // шаг 5.58: жёлтая подлодка-вывеска на террасе морского проката
    V2 rentLand, rentSea;                       // стойки проката: у аэровокзала и у причала
    V2 bridgeA, bridgeB, pier0, pier1, bar, light, fountain;
    float hotelU, hotelV, hotelAng, hotelHW, hotelHD;
    float promV;                                // где главная улица выходит на набережную
};
const Layout& layout();

inline bool zone(float x, float z) { (void)z; return x > IX - 1500.0f; }
float rMain(float th);
float rIslet(float th);
V2 ringPt(float thDeg, float din);              // точка большого острова: направление от центра и отступ от берега вглубь
float shore(float u, float v);                  // «глубина суши»: > 0 на берегу (метров до воды), < 0 в море
float ground(float u, float v);                 // высота земли или дна
float reefK(float u, float v);                  // шаг 5.58: 0..1 - насколько здесь риф (камень, кораллы), а не песок
bool onDeck(float u, float v);
float floorY(float x, float z);                 // на чём стоит игрок (мир): земля, дно или настил
float waveH(float x, float z, float t);         // высота воды в точке мира
bool blocked(float x, float z, float r);
void addModels();                               // шаг 5.33: пальмы готовыми моделями и карта травы (после mdl::init)
bool inVilla(float x, float z, int* which = nullptr);
void heightMap(int w, int h, float u0, float v0, float u1, float v1, std::vector<unsigned char>& rgba);

struct In {
    Vector3 player{0, 0, 0};
    float dt = 0, hour = 12, time = 0;
    bool walk = false, act = false;
    float moveF = 0, moveR = 0, yaw = 0;        // шаг 5.29: управление прокатным транспортом; yaw - куда смотрит игрок
    float moveU = 0;                            // шаг 5.58: всплытие (+1) и погружение (-1) подводной лодки
    bool moved = false;                         // update переставил игрока (сел за руль, едет, вышел): player и yaw надо забрать
};
void update(const City& city, Shop& shop, In& in);
void debugRidePos(float u, float v, float ang, float depth);       // шаг 5.58: проверка - прокатный транспорт под игроком в точке острова
void debugRide(int idx, Shop& shop);          // проверка: сразу за рулём прокатного транспорта idx
void debugLift();                             // проверка: открыть панель лифта
void debugRooms();                            // проверка: все номера отеля - свои
// --- шаг 5.29: отель и прокат
bool hotelLocal(float x, float z, float& f, float& r);     // точка мира в осях отеля; true - в пределах здания с балконами
int hotelFloor();                               // на каком этаже игрок: 1 - лобби, 2-6 - жилые
void setHotelFloor(int fl);
bool liftOpen();                                // открыт выбор этажа
void liftClose();
void liftGo(int fl);
float liftFade();                               // затемнение при поездке на лифте, 0..1
int roomNo(int fl, int n);                      // номер комнаты: этаж 2-6, n = 1..HT_ROOMS
long long roomPrice(int fl, int n);          // цена за сутки
bool roomOwned(int fl, int n);
bool rentRoom(Shop& shop, int fl, int n);    // шаг 5.31: номер снимают на сутки (до 12:00 следующего дня), повторно - продлевают
int roomClass(int fl, int n);               // 0 эконом (вид на остров), 1 бизнес (балкон, море), 2 президентский (6 этаж, море)
const char* roomClassName(int c);
long long roomUntil(int fl, int n);         // до какой минуты игры снят номер (0 - не снят)
int roomsOwned();
bool furnModels();                          // шаг 5.36: мебель острова - модели (иначе прежние коробки)
extern int gFurnShown;
bool roomSlot(int n, int& side, int& j);        // сторона (+1 море, -1 аллея) и пролёт номера n
bool riding();
void setFirstPerson(bool on);                   // шаг 5.36: вид с места водителя прокатного транспорта
bool cabinState(cabin::State& out);                                  // игрок за рулём прокатного транспорта
int rideKind();
float rideKmh();
int rented();                                   // вид арендованного транспорта или -1
// шаг 5.58: море с глубиной. Подводная лодка, ныряние, жизнь под водой
bool underwater(Vector3 cam, float t);          // камера под водой у островов (ниже волны над ней)
bool subInside(float o[4]);                     // шаг 5.59: игрок внутри подлодки - её место (x, z) и курс (sin, cos)
void debugSubWalk(float x, float z);
float subDepth();                               // на какой глубине идёт подводная лодка, м (0 - на поверхности); -1 - игрок не в ней
float swimDive(float x, float z, float t, float dt, float move);     // пловец ныряет: move -1 вниз, +1 вверх; ответ - насколько глаза ниже воды
void seaShow(float yaw);                        // проверка: поставить всех морских зверей в ряд перед камерой
int seaCount(int what);                         // 0 - кораллы и прочее на дне, 1 - рыбы и звери
const char* vehName(int kind);
int vehPrice(int kind);                         // руб. за час игрового времени
void collect(std::vector<ppl::Inst>& out, Vector3 cam, float time);
void submit(Vector3 cam, float time);           // лодки, яхты, буи, самолёт на перроне, щиты «продаётся»
const std::string& prompt();
void setTicket(int t);                      // шаг 5.30: 0 нет, 1 остров, 2 талон с острова, 3 Берлин, 4 обратная часть берлинского билета
void deskBerlin(Shop& shop);
void deskSwiss(Shop& shop);                 // шаг 5.45: стойка 3 - Швейцария (билет 7, обратная часть 8)
void deskBeijing(Shop& shop);               // шаг 5.32: стойка 5 - Пекин (билет 5, обратная часть 6)                // стойка 4 в Самаре: билет в Берлин и обратно
int ticket();                                   // 0 нет, 1 билет на остров, 2 билет в Самару
void deskSamara(Shop& shop);                    // авиакасса в Самаре
bool gateSamara(Shop& shop);                    // выход 2 в Самаре: true - улетаем
int takeFly();                                  // 1 - летим на остров, 2 - в Самару (запрос снимается)
V2 arrival(int dest, const City& city, float& yaw);
bool owned(int k);
bool flowTest(const City& city, Shop& shop);        // автотест: билет, перелёт, покупка виллы, сон, бар, обратный рейс
bool buyVilla(Shop& shop, int k);                  // покупка виллы (у двери или из телефона); false - нет денег или уже куплена
void setOwned(int k, bool v);
std::string save();
void load(const std::string& s);
bool selfTest(City& city);

}  // namespace isl
