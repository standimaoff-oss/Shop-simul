// ShopSim, шаг 5.45: Швейцария - маленькая горная деревня в долине (по мотивам Гриндельвальда).
// Лежит далеко в стороне от города (центр SX, SZ). Земля здесь не плоская: высоту даёт функция height(),
// по ней построены сетка рельефа, дорога, дома на цоколях и ходьба игрока.
// Местные оси: u - на восток, v - на юг (мир: x = SX + u, z = SZ + v). Река течёт с запада на восток,
// деревня стоит на обоих берегах (шаг 5.46), два моста; на севере за деревней - лесистое подножие и скальная стена.
// Шаг 5.47: река шириной 80 м в каменных набережных, Рыночная площадь с тремя помещениями под магазин,
// горы - лесистые холмы и обрывы плато по формуле рельефа из «Rainforest» Иниго Килеса (см. LICENSES.md).
#pragma once
#include "city.h"
#include "geo.h"
#include <string>

class Shop;
#include <vector>

namespace sw {

const float SX = 0.0f, SZ = 20000.0f;
const float PLAY_U = 310.0f, PLAY_N = 235.0f, PLAY_S = 345.0f;      // куда может дойти игрок: по u, к северу и к югу от реки
const int TICKET = 23000;                                            // билет в одну сторону; продаётся туда и обратно
const float RIVER_W = 40.0f;                                         // от середины реки до набережной: воды 80 м (шаг 5.47)
const float BRIDGE_U = 30.0f, BRIDGE2_U = -150.0f, BRIDGE_HW = 3.6f, BRIDGE_HL = RIVER_W + 1.5f;   // два моста через реку

// kind: 0 шале, 1 церковь, 2 гостиница, 3 сарай, 4 вокзал, 6 помещение под магазин (стены строит Shop, здесь - верх и крыша),
//       7 амбар на столбах, 8 крестьянский дом с сеновалом, 9 большой дом с квартирами
struct House { float x, z, ang, hw, hd, y, drop; int floors, kind, style; };

// шаг 5.47: помещения под магазин на Рыночной площади (как в Берлине: прямоугольник, ang - куда смотрит вход)
struct ShopDef {
    float u, v, ang, hw, hd, ceil; const char* type; const char* title; const char* addr; int rent; long long price; int traffic; float flow;
};
const int NSHOP = 3;
extern const ShopDef SHOPS[NSHOP];

// шаг 5.52: горы вокруг деревни берутся из карты высот (assets/textures/swiss_height.png, 1536 x 1536, 7,8 м на точку).
// Карта покрывает 12 x 12 км: u от TU0 до TU1, v от TV0 до TV1. Высота хранится с шагом T_STEP метров от T_OFF.
// Карту строит tools/make_terrain.py (размыв рельефа программой fastscapelib); в самой деревне земля прежняя, по формулам
const float TU0 = -6000.0f, TU1 = 6000.0f, TV0 = -4800.0f, TV1 = 7200.0f;
const float T_STEP = 0.5f, T_OFF = -2000.0f;
bool loadTerrain(const std::string& assets);    // прочитать карту высот; без неё горы считаются по старым формулам
bool hasTerrain();
bool dumpAnalytic(const char* path, int n);     // записать высоты по формулам (n x n чисел float) - исходник для make_terrain.py
Image terrainImage(int& n);                     // карта для шейдера: R, G - наклон, B - вогнутость (лощины), A - вес карты
inline bool zone(float x, float z) { (void)x; return z > SZ - 5000.0f; }
float riverV(float u);                          // где проходит середина реки
float waterY(float u);                          // уровень воды
float fallWater(float u, float v);          // шаг 5.53: уровень воды водопада или реки за деревней (-1e9 - воды нет)
float height(float u, float v);                 // высота земли (местные оси)
float floorY(float x, float z);                 // на чём стоит игрок (мир): земля, набережная или настил моста
bool blocked(float x, float z, float r);
V2 arrival(float& yaw);                         // куда попадает игрок
const std::vector<House>& houses();
void addSnowZone(float cell);              // шаг 5.54: карта снега деревни (сугробы, следы, расчистка - как в городах)
void addModels();                               // ели, деревья, фонари, скамейки (после mdl::init)
void build(MeshBuilder& mb);                    // рельеф, река, дороги, мост, дома
bool selfTest();
// шаг 5.58: горные туры на вертолёте (swiss_tour.inc). tour() зовётся каждый кадр после update(): подсказки у стоек и вертолёта,
// полёт (игрок сидит в кабине), спуск на лыжах. moved - игрока переставили: забрать player и yaw
struct TourIo { Vector3 player{0, 0, 0}; float yaw = 0, dt = 0, time = 0, moveF = 0, moveR = 0; bool walk = false, act = false, moved = false;
                float moveU = 0, pitch = 0; bool fp = true; };      // шаг 5.59: вверх и вниз (вертолёт), взгляд по высоте, вид из кабины
void tour(Shop& shop, TourIo& io);
bool tourPilot();                               // шаг 5.59: игрок сам ведёт вертолёт
bool tourBusy();                                // летим или едем на лыжах: обычная ходьба выключена
int tourState();                                // 0 - пешком, 1 - полёт, 2 - лыжи, 3 - сам за штурвалом
const std::string& tourHud();                   // строка внизу экрана (скорость, высота, время)
float tourSound(float& pitch);                  // громкость двигателя вертолёта
float camRoll();                               // шаг 5.61: наклон камеры на лыжах (в дугу), радианы
float skiWind();                                // свист ветра на лыжах, 0..1
float walkK(float x, float z);                  // множитель скорости шага (подъём с тросом, снег)
void skiZone(float out[4]);                     // круг ледника для шейдера: центр (u, v), радиус сплошного снега, радиус края
void submit(Vector3 cam, float time);           // вертолёт, лыжи и животные - каждый кадр
void debugTour(int kind, float t, Shop& shop, TourIo& io);      // проверка: 1, 2 - полёт на t-й секунде, 3 - лыжи через t секунд спуска
bool tourTest(Shop& shop);
V2 station();                                   // вокзал: отсюда улетают домой
void update(Shop& shop, Vector3 player, bool walk, bool act);      // подсказка у вокзала и посадка на обратный рейс
const std::string& prompt();
int takeFly();                                  // 8 - улетаем в Самару
void miniImage(int w, int h, float u0, float v0, float u1, float v1, std::vector<Color>& px);      // план долины для миникарты

}  // namespace sw
