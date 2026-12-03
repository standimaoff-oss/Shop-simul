// ShopSim, шаг 5.67. Чунцин (重庆) - заменит Пекин; строится по улице за сообщение.
// Улица 1: площадь у памятника «Цзефанбэй» (人民解放纪念碑) и пешеходный крест 邹容路 / 民权路 / 民族路.
// Город стоит отдельно (севернее пекинской площадки), пока в нём нет магазинов и рейса; попасть: F3 -> «Чунцин» или --cq.
// Карта - assets/chongqing.txt (пишет tools/cq/make_street1.py): модели зданий, контуры стен, круглые преграды.
// Оси: x - восток, z - юг, метры; начало - памятник (29.56010 с. ш., 106.57336 в. д.).
#pragma once
#include "people.h"
#include "city.h"
#include <string>
#include <vector>

class Shop;

namespace cq {

const float CX = 0.0f, CZ = -26000.0f;          // памятник в координатах мира (в 6 км севернее пекинской площадки)
const float PLAT_R = 10.0f, PLAT_H = 1.6f;      // круглая площадка памятника (официальные размеры)

inline bool zone(float x, float z) { (void)x; return z < -23000.0f; }

bool load(const std::string& assets);
bool ok();
void addModels();                                // расставить модели (после загрузки моделей игры)
float floorY(float x, float z);                  // высота пола: мостовая, ступени и площадка памятника
bool blocked(float x, float z, float r);         // стена, фонарь, цветник или памятник
void walk(float ox, float oz, float& x, float& z, float r);       // шаг пешком: не пустить в преграду (скольжение вдоль стены)
void start(float& x, float& z, float& yaw);      // где появляется игрок
void clampFly(float& x, float& y, float& z);     // границы для дрона
void collect(std::vector<ppl::Inst>& out, Vector3 cam, float time, float dt, float hour);      // шаг 5.69: прохожие на пешеходных улицах
// шаг 5.72: Чунцин заменяет Пекин на рейсе VG 501. Автобус из аэропорта привозит на остановку на 邹容路 (первая строка X карты);
// домой - с любой остановки «机场大巴»: подойти и нажать E (обратный билет - часть билета, без него продаётся на месте).
const int TICKET = 29000;                        // билет в одну сторону (как был пекинский)
bool hasFlight();                                // в карте есть остановка автобуса в аэропорт
V2 arrival(float& yaw);                          // куда попадает игрок после рейса (мир)
const std::vector<V2>& exits();                  // остановки «в аэропорт» (мир)
V2 nearestExit(float wx, float wz, float& dist);
void update(Shop& shop, Vector3 player, bool walk, bool act);      // подсказка у остановки и посадка на обратный рейс
const std::string& prompt();
int takeFly();                                   // 6 - улетаем в Самару
// шаг 5.75: канатная дорога 长江索道 через Янцзы (строка K карты). Две кабины ходят навстречу; у входа (красная стойка у станции
// 新华路) - E: билет туда и обратно. На южном берегу выйти нельзя (он не построен): кабина стоит и идёт назад.
const int CABLE_FARE = 300;
const int INCENSE_FARE = 20;                     // шаг 5.77: благовония у курильницы монастыря 罗汉寺 (строка I карты); подсказка и плата - в update()
bool riding();                                   // игрок в кабине
bool cable(Shop& shop, Vector3& player, float dt, bool walk, bool act);      // каждый кадр: движение и отрисовка кабин; true - player поставлен в кабину или высажен
const std::string& rideText();                   // строка для игрока, пока он едет
// шаг 5.75: кабины канатной дороги (после mdl::dynBegin). Шаг 5.79: ещё машины, которые едут по дорогам (cars - включено ли движение),
// и горящие огни светофоров; time - время для светофоров, hour - час суток (ночью у машин горят фары)
void submit(Vector3 cam, float time, float dt, Vector3 player, float hour, bool cars);
void debugRide(float u, bool ride);              // для снимков: SHOPSIM_CQRIDE=доля пути (игрок в кабине), SHOPSIM_CQCAB=доля пути (только кабины); кабины стоят
bool selfTest(Shop* shop = nullptr);                                 // печатает CQTEST ... PASS|FAIL

}
