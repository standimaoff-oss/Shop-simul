// ShopSim - живые улицы (шаг 5.4): машины едут по дорогам, пешеходы идут по тротуарам и дворам,
// во дворах и вдоль улиц стоят припаркованные машины. Всё живёт вокруг игрока: вдали появляется, вдали исчезает.
#pragma once
#include "city.h"
#include "people.h"
#include <functional>
#include <string>
#include <vector>

namespace traffic {

struct Blocker { float x, z, r; };      // то, перед чем машины тормозят: игрок, грузовик доставки

// assets - папка с данными игры (с косой чертой на конце); читает models/cars.txt
bool init(const City& city, const std::string& assets, unsigned seed);
// сколько машин и пешеходов держать вокруг игрока и как далеко рисовать стоящие машины
void setQuality(int maxCars, int maxPeds, float parkedDist);
// focus - место игрока или камеры, fwd - куда смотрит камера, hour - час суток (0..24)
void update(float dt, Vector3 focus, Vector3 fwd, float hour, const Blocker* bl, int nbl);
void collect(std::vector<ppl::Inst>& out);          // пешеходы в общий список людей кадра
struct Mark { float x, z, yaw, len; };
void wheelMarks(Vector3 focus, float dt, std::vector<Mark>& out);    // шаг 5.8: где сейчас катятся колёса (следы на снегу)
void setDark(bool dark);                 // темно: машины едут с фарами
void submit(Vector3 cam);                           // машины в список моделей кадра (mdl::dynAddOut)
bool pushOut(float& x, float& z, float r);          // не дать игроку пройти сквозь машину
void clear();                                       // убрать всех (после переноса игрока появятся заново)
std::string info();                                 // строка для диагностики и автотестов
int cars();
int peds();
int parked();

// шаг 5.6: покупатели - это прохожие. Магазин забирает пешехода из потока, а после покупки возвращает его на то же место
// тротуара, и тот идёт дальше своей дорогой.
struct Walker {
    bool valid = false;
    ppl::Inst in;                 // внешность и поза - человек остаётся тем же самым
    float speed = 1.3f;
    int edge = 0, dir = 0;
    float s = 0, off = 0;
    Vector3 from{0, 0, 0};        // где он сошёл с тротуара
};
// ближайший к точке пешеход на расстоянии rMin..rMax, которому не надо переходить улицу; ok - можно ли дойти от него до точки
bool takePed(Vector3 to, float rMin, float rMax, const std::function<bool(Vector3)>& ok, Walker& out);
void givePed(const Walker& w);
std::string takeInfo();

// шаг 5.7: городские автобусы. Ездят по улицам среди машин, останавливаются на остановках и открывают двери.
// Игрок может войти в стоящий автобус, проехать и выйти на любой остановке.
struct BusState {
    bool ok = false;              // автобус существует
    float x = 0, z = 0, yaw = 0, v = 0;
    Vector3 f{0, 0, 1};           // куда едет
    bool open = false;            // стоит на остановке с открытыми дверями
    float wait = 0;               // сколько ещё простоит
    unsigned tag = 0;             // шаг 5.56: метка машины (место в списке могло достаться другому автобусу)
    bool puppet = false;          // автобус другого игрока из сети
};
bool carHit(float x, float z, float r);             // шаг 5.26: точка упирается в стоящую или едущую машину
int  busAt(float x, float z, float r);              // автобус с открытыми дверями, до двери которого ближе r (или -1)
BusState busState(int id);
void busHold(int id);                               // игрок едет в этом автобусе (-1 - вышел): автобус не исчезает и ждёт на остановке подольше
Vector3 busPoint(int id, float lx, float y, float lz);   // точка в автобусе: lx - к правому борту (к дверям), lz - вперёд
// шаг 5.56 (сеть): автобус другого игрока. key - кто его ведёт; вызывать каждый кадр, пока он есть в пакетах. Возвращает номер автобуса
int  busPuppet(unsigned key, float x, float z, float yaw, float v, bool open);
void busPuppetDrop(unsigned key);
void busLend(int id);                               // в этом автобусе едут другие игроки: не убирать его (-1 - никто)
int  busHeld();
// шаг 5.26: живой салон. busCabin - каждый кадр (место игрока); busDoorAt - игрок стоит в проёме двери открытого автобуса
void busCabin(float x, float z, float dt);
int  busDoorAt(float x, float z, float& lx, float& lz);
bool busDoorZone(float lz);                          // координата вдоль салона приходится на дверь
bool busRush();                                      // час пик (7:00-9:30, 17:00-19:30)
int  busSeatNear(float lx, float lz, float& sx, float& sy, float& sz);
void busSit(int seat);                               // игрок занял место (-1 - встал)
std::string busCabinInfo();
int  debugBusAtStop(int k, float dwell);             // автотест: автобус с открытыми дверями на остановке k
int  buses();
int  busStops();
bool busStopSpot(int k, float side, Vector3& out, Vector3& fwd);   // место у остановки k: side метров вправо от полосы автобуса
std::string busInfo();

// шаг 5.12: полиция, скорая и пожарные. Происшествия (авария, пожар после аварии, погоня за нарушителем) случаются сами
// недалеко от игрока; со станций выезжают экипажи с маячками, поток уступает им дорогу.
struct Alert { bool on = false; int kind = 0; float x = 0, z = 0; };    // kind: 0 авария, 1 пожар, 2 погоня / нарушитель
Alert alert();                                      // текущее происшествие (для отметки на мини-карте)
std::string takeNews();                             // сообщение игроку о новом происшествии (один раз) или пустая строка
void emsForce(int kind);                            // автотест: 1 авария, 2 авария с пожаром, 3 погоня, 4 пожар в доме
void emsLog(bool on);                               // печатать ход происшествий (строки "EMS ...")
bool emsBusy();
// шаг 5.18: машина игрока. Пешеходы пропускают её, как остальные машины; v - скорость вдоль (fx, fz), м/с
void setOwnCar(bool on, float x = 0, float z = 0, float fx = 0, float fz = 1, float v = 0, float hl = 2, float hw = 0.9f);
// расстояние вдоль (fx, fz) от точки до ближайшего пешехода в полосе шириной 2*hw (1e9 - никого ближе maxD)
float pedAhead(float x, float z, float fx, float fz, float hw, float maxD);
float sirenNear(Vector3 p, float* side = nullptr, float yaw = 0);   // шаг 5.18: расстояние до едущей на вызов машины (1e9 - нет); side: -1 слева .. 1 справа
int emsOut();                                       // сколько экипажей сейчас в пути или на месте
std::string emsInfo();

// шаг 5.13: снегоуборочные машины. Зимним утром выезжают на улицы (только проезжая часть: дворы и тротуары не трогают),
// едут в правом ряду, счищают снег со своей половины дороги и сгребают его валом к обочине.
struct PlowMark { float x, z, fx, fz, back, fwd, left, right; bool bank; };    // где сейчас отвал: полоса от left влево до right вправо
struct PlowLine { V2 a, b; float w; bool bank; };                             // улица вдали от игрока, убранная без машины
void plowSet(bool work, bool fresh);                // work - идёт уборка; fresh - начать заново (новое утро)
void plowCatchUp();                                 // игра началась посреди дня: всё, что должны были убрать к этому часу, уже убрано
void plowTake(std::vector<PlowMark>& marks, std::vector<PlowLine>& lines);
bool plowForce();                                   // автотест: поставить снегоуборщик недалеко от игрока
int plows();
bool plowPos(float& x, float& z, float& fx, float& fz);   // где ближайший снегоуборщик и куда он едет (для снимков)
std::string plowInfo();

// ---- шаг 5.16: машины на продажу и машина игрока
struct SaleCar { int parked = -1, type = -1; std::string model; float x = 0, z = 0, yaw = 0, hl = 2, hw = 0.9f, h = 1.4f, speed = 1; };
int  saleCars(std::vector<SaleCar>& out);              // припаркованные легковые (не служебные): их можно купить
bool saleTake(int parked);                             // убрать машину со стоянки (её купили)
int  typeByName(const std::string& model);             // тип по имени модели (с цветом), -1 - нет
bool typeInfo(int type, SaleCar& out);
int  typeModel(int type);                              // модель для картинки
void ownSubmit(int type, float x, float z, float yaw, float spin, bool lights);

void dirtStats(int out[3]);        // шаг 5.66: машин на стоянках по группам грязи (чистые, обычные, грязные)
}  // namespace traffic
