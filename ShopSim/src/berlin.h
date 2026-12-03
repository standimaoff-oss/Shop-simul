// ShopSim, шаг 5.30: Берлин - правительственный квартал вокруг Рейхстага, по собственной карте игры.
// Улицы, площади, набережные Шпрее, Тиргартен, здания по настоящим контурам и высотам, деревья, фонари и скамейки
// на своих местах (assets/berlin.txt). Рейхстаг, Бранденбургские ворота, советский мемориал,
// поле стел, телебашня и колонна Победы вдали сделаны вручную (berlin.inc). Квартал лежит далеко в стороне от Самары
// (центр Рейхстага - BX, BZ). Попасть сюда можно самолётом: стойка регистрации 4 в аэропорту «Самара».
// Местные оси: x - на восток, z - на юг, метры от середины Рейхстага.
#pragma once
#include "cabin.h"
#include "city.h"
#include "people.h"
#include <string>
#include <vector>

class Shop;

namespace ber {

const float BX = -9000.0f, BZ = 0.0f;
const int TICKET = 21000;                   // билет в одну сторону; продаётся туда и обратно
const float WATER_Y = -3.2f;                // уровень Шпрее под набережными

struct Bld {
    int special = 0, style = 0, levels = 0, seed = 0;      // special 1 - Рейхстаг (сетку строит berlin.inc)
    float h = 0, minh = 0;
    std::vector<std::vector<V2>> rings;                    // 0 - наружный контур, дальше дворы
    float minx = 0, minz = 0, maxx = 0, maxz = 0;
};
// kind: 0 магистраль, 1 улица, 2 проезд, 3 служебный, 4 пешеходная, 5 дорожка, 6 велодорожка, 7 тротуар, 8 переход, 9 грунтовая
// surf: 0 асфальт, 1 плитка, 2 брусчатка, 3 гравий
struct Road { int kind = 0, lanes = 0, oneway = 0, bridge = 0, surf = 0, steps = 0, a = 0, b = 0; float w = 3, len = 0; std::vector<V2> pts; };
// kind: 0 газон, 1 лес, 2 вода, 3 площадь, 4 стоянка, 5 цветник, 6 мост, 7 песок, 8 пустырь
struct Area { int kind = 0, surf = 0; std::vector<std::vector<V2>> rings; };
struct Pt { float x = 0, z = 0, a = 0; int k = 0; };
struct Line { int kind = 0; float h = 0; std::vector<V2> pts; };      // kind 0 изгородь, 1 ограда, 2 стена
struct Label { float x = 0, z = 0; std::string text; int cls = 0; };  // cls 0 улица, 1 здание, 2 место, 3 кафе
struct Box { float x = 0, z = 0, ang = 0, hf = 0, hr = 0; };          // прямоугольник: середина, поворот, половины вдоль и поперёк
struct ShopDef {
    float x, z, ang, hw, hd;                // середина, куда смотрит вход, половина ширины по фасаду и половина глубины
    float ceil; const char* type; const char* title; const char* addr; int rent; long long price; int traffic; float flow;
};
const int NSHOP = 3;
extern const ShopDef SHOPS[NSHOP];

struct GTile { int ix = 0, iz = 0; std::vector<std::vector<std::vector<V2>>> parts; };      // плитка земли у реки: куски суши (контур и дыры)
struct Layout {
    float px0 = 0, pz0 = 0, px1 = 0, pz1 = 0;              // куда может дойти игрок
    float gx0 = -760, gz0 = -680, gs = 40; int gnx = 39, gnz = 39;      // сетка плиток земли
    std::vector<GTile> gtiles;
    std::vector<Bld> blds;
    std::vector<Road> roads;
    std::vector<Area> areas;
    std::vector<Line> lines, rails;
    std::vector<Pt> trees, lamps, benches, bins, bollards, flags, signals, crossings, fountains, memorials, info, bikes, posts;
    std::vector<Box> steles;
    std::vector<Pt> parked;                 // стояночные места с машинами (a - направление)
    // шаг 5.31
    std::vector<V2> exits;                  // откуда можно уехать в аэропорт: станция Brandenburger Tor, входы на станцию Bundestag, остановки у Рейхстага
    std::vector<Pt> trucks;                 // фургоны с уличной едой (a - поворот)
    std::vector<Pt> terraces;               // столики кафе на улице (a - поворот)
    std::vector<Pt> basins;                 // чаши фонтанов (a - радиус)
    std::vector<Label> labels, subway, stops;
    Box reichstag, gate, soviet;            // оси памятников
    V2 station{0, 0}; float stationYaw = 0; // вход на станцию Brandenburger Tor: сюда приезжают из аэропорта и отсюда уезжают
    bool ok = false;
};
const Layout& layout();
std::vector<Box> gateSolids();           // стены ворот и караульни
V2 gatePoint(float t, float s);             // оси ворот: t - вдоль проезда на восток, s - поперёк на юг
struct SovPart { float f, r, hf, hr, h; int kind; };     // советский мемориал в его осях: 0 пилон, 1 средний пилон с солдатом, 2 танк, 3 гаубица
std::vector<SovPart> sovietParts();
V2 sovietPoint(float f, float r);
bool load(const std::string& assets);       // читает berlin.txt; false - файла нет, Берлина в игре не будет
inline bool zone(float x, float z) { (void)z; return x < BX + 1500.0f; }
bool blocked(float x, float z, float r);    // мир: здания, вода, стелы, деревья, ограды, край квартала
bool onWater(float x, float z);             // местные оси
// шаг 5.34: снег в квартале - описание для карты снега (snow::addZone) и следы колёс машин рядом с точкой (мир)
void addSnowZone(float cell);
bool nearStreet(float x, float z, float d);     // местные оси: ближе d к краю проезжей части
struct WheelMark { float x, z, yaw, len; };
void wheelMarks(Vector3 focus, float dt, std::vector<WheelMark>& out);

struct In {
    Vector3 player{0, 0, 0};
    float dt = 0, hour = 12, time = 0;
    bool walk = false, act = false;
    bool moved = false;                     // шаг 5.32: update переставил игрока (едет в автобусе, вышел) - player надо забрать
};
void update(const City& city, Shop& shop, In& in);
bool riding();
bool cabinState(cabin::State& out);        // шаг 5.36: верхняя палуба автобуса от первого лица
bool debugRide();                           // проверка: посадить игрока в первый автобус                              // игрок едет на верхней палубе автобуса
const std::string& prompt();
int takeFly();                              // 4 - игрок уезжает в аэропорт и летит в Самару
V2 nearestExit(float wx, float wz, float& dist);     // ближайшее место, откуда уезжают домой (мир), и расстояние до него
V2 arrival(float& yaw);                     // куда попадает игрок после рейса в Берлин (мир)
void collect(std::vector<ppl::Inst>& out, Vector3 cam, float time, float dt, float hour);
void submit(Vector3 cam, float time, float dt, Vector3 player);   // машины на улицах
void addModels();                           // деревья, фонари, скамейки, урны (после mdl::init)
void miniImage(int w, int h, float x0, float z0, float x1, float z1, std::vector<Color>& px);   // карта квартала для миникарты
bool selfTest(City& city);
std::string info();

}  // namespace ber
